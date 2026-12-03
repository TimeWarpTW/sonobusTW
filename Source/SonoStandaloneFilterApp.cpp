// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2020 Jesse Chappell

/*
  ==============================================================================

   This file is part of the JUCE library.
   Copyright (c) 2017 - ROLI Ltd.

   JUCE is an open source library subject to commercial or open-source
   licensing.

   By using JUCE, you agree to the terms of both the JUCE 5 End-User License
   Agreement and JUCE 5 Privacy Policy (both updated and effective as of the
   27th April 2017).

   End User License Agreement: www.juce.com/juce-5-licence
   Privacy Policy: www.juce.com/juce-5-privacy-policy

   Or: You may also use this code under the terms of the GPL v3 (see
   www.gnu.org/licenses).

   JUCE IS PROVIDED "AS IS" WITHOUT ANY WARRANTY, AND ALL WARRANTIES, WHETHER
   EXPRESSED OR IMPLIED, INCLUDING MERCHANTABILITY AND FITNESS FOR PURPOSE, ARE
   DISCLAIMED.

  ==============================================================================
*/

// needed for crappy windows
#define NOMINMAX


#include "GeoLocator.h"
#include "SessionsView.h"
#include "ConnectWhosHere.h"
#include "JuceHeader.h"
#include "TWVersion.h"  // SonobusTW build version
#include "PeekClient.h" // SonobusTW peek connection

#include "juce_core/system/juce_TargetPlatform.h"
#include "juce_audio_plugin_client/detail/juce_CheckSettingMacros.h"

#if !JUCE_LINUX
#include "juce_audio_plugin_client/detail/juce_IncludeSystemHeaders.h"
#include "juce_audio_plugin_client/detail/juce_IncludeModuleHeaders.h"
#include "juce_gui_basics/native/juce_WindowsHooks_windows.h"
#endif

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_utils/juce_audio_utils.h>


// You can set this flag in your build if you need to specify a different
// standalone JUCEApplication class for your app to use. If you don't
// set it then by default we'll just create a simple one as below.
//#if ! JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP

extern juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

#include "SonoStandaloneFilterWindow.h"
#include "SonoLookAndFeel.h"
#include "TWTheme.h"

#include "SonobusPluginEditor.h"

// sets an environment variable (test copies) - Windows has _putenv_s instead of setenv (TW309)
static void twSetEnv (const char * name, const char * value, int)
{
   #if JUCE_WINDOWS
    _putenv_s(name, value);
   #else
    setenv(name, value, 1);
   #endif
}
#include "SongCardView.h"
#include "PeersContainerView.h"
#include "TwAudioTest.h"

#if JUCE_ANDROID
#include "android/SonoBusActivity.h"

#if JUCE_USE_ANDROID_OPENSLES || JUCE_USE_ANDROID_OBOE
  #include "juce_audio_devices/native/juce_HighPerformanceAudioHelpers_android.h"
#endif

#endif

namespace juce
{

//==============================================================================
// SonobusTW test output: --test-log <file> sends the test lines straight to that file,
// because stdout redirected by "open --stdout" may only show up much later
static String gTwTestLogPath;

#ifdef TW_LOCK_UUID_STR
//==============================================================================
// SonobusTW locked to one Mac (cmake -DTW_LOCK_UUID=...): it only opens on the Mac whose
// Hardware UUID it was built for. Anywhere else it says so and closes.
namespace TwLock
{
    // the Mac's Hardware UUID (JUCE reads it from IOKit, without the dashes)
    inline String thisMacUuid() { return SystemStats::getUniqueDeviceID(); }
    inline bool rightMac()
    {
        const String mine = thisMacUuid();
        return mine.isNotEmpty() && mine.equalsIgnoreCase(String(TW_LOCK_UUID_STR).removeCharacters("-"));
    }
    inline void showWrongMacAndQuit()
    {
        AlertWindow::showAsync(MessageBoxOptions()
                                   .withIconType(MessageBoxIconType::WarningIcon)
                                   .withTitle(TRANS("SonobusTW can't open here"))
                                   .withMessage(TRANS("This copy of SonobusTW was made for one particular computer and only works on that computer."))
                                   .withButton(TRANS("Quit")),
                               [] (int) { JUCEApplication::quit(); });
        Timer::callAfterDelay(60000, [] { JUCEApplication::quit(); });
    }
}
#endif

#ifdef TW_EXPIRES_AT_SECS
//==============================================================================
// SonobusTWv<version>TM - a trial copy (TW_TRIAL_LENGTH, e.g. "2-day"). It stops working at TW_EXPIRES_AT_SECS (seconds since
// 1970, set when it was built): it won't open after that, and if it's open then, it warns
// 10 minutes before and closes at the deadline. It goes by the computer's clock; it also
// remembers the latest time it has seen, so setting the clock back doesn't bring it back.
namespace TwTrial
{
    inline int64 expiresMs() { return (int64) TW_EXPIRES_AT_SECS * 1000; }

    inline String expiresText()
    {
        return Time(expiresMs()).formatted("%a %b %d, %I:%M %p");
    }

    inline bool expired (PropertiesFile * props)
    {
        const int64 now = Time::currentTimeMillis();
        int64 lastSeen = 0;
        if (props) {
            lastSeen = props->getValue("twTrialLastSeen", "0").getLargeIntValue();
            if (now > lastSeen) { props->setValue("twTrialLastSeen", String(now)); props->saveIfNeeded(); }
        }
        return jmax(now, lastSeen) >= expiresMs();
    }

    inline void showExpiredAndQuit()
    {
        AlertWindow::showAsync(MessageBoxOptions()
                                   .withIconType(MessageBoxIconType::InfoIcon)
                                   .withTitle(TRANS("SonobusTW trial ended"))
                                   .withMessage(TRANS("This ") + String(TW_APP_DISPLAY_NAME) + TRANS(" test copy was a ") + String(TW_TRIAL_LENGTH) + TRANS(" trial and expired on ") + expiresText()
                                                + TRANS(".\n\nThanks for trying it!"))
                                   .withButton(TRANS("Quit")),
                               [] (int) { JUCEApplication::quit(); });
        // close anyway if nobody answers
        Timer::callAfterDelay(60000, [] { JUCEApplication::quit(); });
    }

    // checks every 15 s while the app is open
    struct Watch : public Timer
    {
        PropertiesFile * props = nullptr;
        bool warned = false, done = false;
        void timerCallback() override
        {
            if (done) return;
            if (expired(props)) { done = true; stopTimer(); showExpiredAndQuit(); return; }
            const int64 left = expiresMs() - Time::currentTimeMillis();
            if (!warned && left <= 10 * 60 * 1000) {
                warned = true;
                AlertWindow::showAsync(MessageBoxOptions()
                                           .withIconType(MessageBoxIconType::WarningIcon)
                                           .withTitle(TRANS("SonobusTW trial ending"))
                                           .withMessage(TRANS("This test copy stops working at ") + Time(expiresMs()).formatted("%I:%M %p")
                                                        + TRANS(" (in about ") + String(jmax((int64) 1, left / 60000)) + TRANS(" min). It will close then."))
                                           .withButton(TRANS("OK")),
                                       nullptr);
            }
        }
    };
}
#endif

class SonobusStandaloneFilterApp  : public JUCEApplication, public Timer
{
public:
    SonobusStandaloneFilterApp()
    {
        PluginHostType::jucePlugInClientCurrentWrapperType = AudioProcessor::wrapperType_Standalone;

        PropertiesFile::Options options;

        options.applicationName     = getApplicationName();
        // SonobusTW: copies started with a test option (--test-..., --peek...) keep their own
        // settings file ("SonobusTW-test.settings", first copied from yours), so testing never
        // changes your real settings, and they skip the crash check (several run at once).
        for (auto & a : getCommandLineParameterArray())
            if (a.startsWith("--test-") || a.startsWith("--peek")) twTestCopy = true;
        if (twTestCopy) options.applicationName = getApplicationName() + "-test";
        if (twTestCopy) LoungeSongs::noBrowser() = true;   // test copies never open your web browser
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support/SonoBus";
       #if JUCE_LINUX
        options.folderName          = "~/.config/sonobus";
       #else
        options.folderName          = "";
       #endif

        appProperties.setStorageParameters (options);
        // SonobusTW: on the very first start (no SonobusTW settings yet), start from the regular
        // SonoBus setup on this computer (audio devices, inputs, name, ...), if there is one.
        // SonoBus's own file is only read, never changed.
        auto copyIfFirstStart = [] (const File & mine, const File & regular) {
            if (mine.existsAsFile() || !regular.existsAsFile()) return false;
            mine.getParentDirectory().createDirectory();
            return regular.copyFileTo(mine);
        };
        auto sbOpts = options;
        sbOpts.applicationName = "SonoBus";
        if (!twTestCopy) copyIfFirstStart(appProperties.getStorageParameters().getDefaultFile(), sbOpts.getDefaultFile());
        // test: --test-first-start <folder> runs the same copy on <folder>/SonobusTW.settings from
        // <folder>/SonoBus.settings, writes <folder>/result.txt and quits
        {
            const auto params = getCommandLineParameterArray();
            const int at = params.indexOf("--test-first-start");
            if (at >= 0 && at + 1 < params.size()) {
                const File dir (params[at + 1]);
                const bool copied = copyIfFirstStart(dir.getChildFile("SonobusTW.settings"), dir.getChildFile("SonoBus.settings"));
                const bool again = copyIfFirstStart(dir.getChildFile("SonobusTW.settings"), dir.getChildFile("SonoBus.settings"));
                dir.getChildFile("result.txt").replaceWithText(String("first copy: ") + (copied ? "yes" : "no") + "\nsecond time (already there): " + (again ? "copied again" : "left alone")
                                                               + "\nregular SonoBus settings normally read from: " + sbOpts.getDefaultFile().getFullPathName()
                                                               + "\nSonobusTW settings normally: " + options.getDefaultFile().getFullPathName().replace("-test.settings", ".settings") + "\n");
                twTestFirstStartQuit = true;
            }
        }
        if (twTestCopy) {
            options.applicationName = getApplicationName();
            const File real = options.getDefaultFile();
            const File test = appProperties.getStorageParameters().getDefaultFile();
            if (!test.existsAsFile() && real.existsAsFile()) real.copyFileTo(test);
        }

#if JUCE_LINUX
        // we moved linux settings location in 1.3.19, one time change
        File oldsettings("~/.config/SonoBus.settings");
        if (oldsettings.exists()) {
            File newsettings = options.getDefaultFile();
            if (!newsettings.getParentDirectory().exists()) {
                newsettings.getParentDirectory().createDirectory();
                oldsettings.moveFileTo(newsettings);
            }
        }
#endif
    }

    ~SonobusStandaloneFilterApp()
    {
#if JUCE_ANDROID && JUCE_OPENGL
        detachGL();
#endif
    }

    const String getApplicationName() override              { return JucePlugin_Name; }
    const String getApplicationVersion() override           { return String(SONOBUSTW_VERSION) + " (" + SONOBUSTW_COMMIT + ")"; }
    bool moreThanOneInstanceAllowed() override              { return true; }

    SonoLookAndFeel  sonoLNF;

    AooServerConnectionInfo cmdlineConnInfo;

    bool copyInfo = false;
    bool doInitialConnect = false;
    String testRenameName;   // SonobusTW test option --test-rename <name>
    bool testJamulus = false; // SonobusTW test option --test-jamulus
    bool testJamStay = false; // SonobusTW test option --test-jam-stay (Jamulus Mode on after 15 s, stays on)
    String testJamChoose;     // SonobusTW test option --test-jam-choose custom:40 | person:<name> | auto
    float testJamVolunteer = 0.0f; // SonobusTW test option --test-jam-volunteer <ms>
    bool twTestFirstStartQuit = false;   // --test-first-start: quit right away
    bool twTestCopy = false;  // SonobusTW: started with a test option (own settings file, no crash check)
    String testAudioDevice;   // SonobusTW test option --test-audio <device name> (one device for in + out)
    String testLead;          // SonobusTW test option --test-lead <name> [--test-lead-max <ms>] [--test-lead-cover]
    float testLeadMax = -1.0f;
    bool testEar = false;     // --test-ear: Hear in sync on at 20 s, off at 45 s (log)
    String testLeadAdjust;    // --test-lead-adjust NAME:ms (change NAME's Send Delay by hand while following)
    bool testLeadCover = false;
    // TW123 leader groups: --test-lead-est <pct> --test-lead-match <pct> --test-lead-both --test-lead-prefer est|match
    float testLeadEst = -1.0f, testLeadMatch = -1.0f;
    bool testLeadBoth = false;
    String testLeadPrefer;
    float testBufferMs = -1.0f;  // --test-buffer <ms>: this copy keeps a fixed listening buffer for everyone (makes it "slower" to reach)
    bool testJamLat = false;     // --test-jam-lat: print Jamulus Mode's player latencies in the --test-jamulus dumps
    int testRoomLimit = -1;      // --test-room-limit <n>: this copy's room limit setting (0 = no limit)
    bool testRoomLog = false;    // --test-room-log: print the room limit state at 20, 30, 40 s
    StringArray testSongSearch;       // --test-song-search "list:title;list:title;...": looks each up like the Song window (list 0-4), then calls it (picks the first if several)
    String testCopyPeople;            // --test-copy-people <settings file>: Copy setup's per-person part, then reports a few people
    int testHeartbeatSec = 0;         // --test-heartbeat <sec>: a line from the main (window) thread every <sec> s - stops if the window freezes
    int testChatDumpMs = 0;           // --test-chat-dump <ms>: lists everything in the chat at that time
    bool testCharts = false;          // --test-charts: presses Charts, reports the song card as songs get called, then presses its x
    bool testSendPopup = false;       // --test-send-popup: opens the first person's Send options, reports if it stays open
    bool testKeepers = false;         // --test-keepers: opens the 305Keepers window, previews a song, then presses SHARE (its sharing to 305Keepers blocked)
    bool testLounge = false;          // --test-lounge: opens the Lounge Songs window and clicks a chart (with --test-lounge-any: any room is the Lounge)
    String testSongSites;             // --test-song-sites <folder> [theme]: pictures of the Song window and its song-sites menu, then quits
    bool testMet = false;             // --test-met: metronome on at 100 BPM, synced to host (there is none), checks the tempo stays put
    bool testChartOpenQuit = false;   // --test-chart-open-quit: opens the Chart card, saves and quits (the next start should have it closed)
    float testThemeHue = 0.0f;   // --test-theme-hue <degrees>: Theme color (TW169)
    String testBgPicture;        // --test-bg-picture <file> <strength %> [size %] [blur %]: use that background picture (TW168)
    String testWhosHerePic;      // --test-whoshere-pic <file.png> (TW234)
    String testSendDelay;        // --test-send-delay <dir> <ms>: pictures before/after setting Send Delay to everyone
    bool testTabletSearch = false;
    String testVoiceLang;   // --test-voice-lang <es|it|de|fr|nl>: the voice language for the other voice tests (TW318)   // --test-tablet-search: the tablet search, with what it does to the Wi-Fi (TW316)
    String testAddList;   // --test-add-list "add:<link>:yes;menu;x:<list>;paste:<link>:no;find:<list>:<title>" (TW315), one step every 7 s
    bool testListMenu = false;   // --test-list-menu: remembered list 305Keepers, then what the Songlist menu shows (TW314)
    String testVoiceClose;       // --test-voice-close <recording>: a chart in the Chart window, then the recording is heard (TW312)
    String testVoiceChoice;      // --test-voice-choice "<title>|<recording>": "Just show me" a Ultimate Guitar title with several matches, then the recording picks one (TW311)
    String testDriveChart;       // --test-drive-chart "<link>|<picture folder>": opens a Google Drive chart in the Chart window (TW310)
    String testStayOpen;         // --test-stay-open <0|1>: call two songs from Call a song, with Stay open off/on (TW307)
    String testSongPics;         // --test-song-pics <folder>: Call a song with More options open, top and bottom (TW307)
    String testVoiceFind;        // --test-voice-find <recording>: "find" listening hears that recording (TW304)
    String testVoice;            // --test-voice <recording>: Call a song's microphone, hearing that recording (TW304)
    String testConnectPics;      // --test-connect-pics <folder>: pictures of each Connect page tab (TW303)
    String testSnap;             // --test-snap <file.png> <seconds>: a picture of the main window after that many seconds
    String testThemeScreens;     // --test-theme-screens <folder> <id,id,...>: pictures of the main window, Settings and Leader in those themes
    String testThemes;           // --test-themes <folder>: shows every theme in turn and saves a picture of each (theme-<id>.png)
    struct TwRepeat : public Timer { std::function<void()> f; void timerCallback() override { if (f) f(); } };
    std::unique_ptr<TwRepeat> twTestRepeat;
    String testCountry;       // SonobusTW test option --test-country <CC | none | hide> (not saved by test copies)
    String testInstruments;   // SonobusTW test option --test-inst <first>[,<second>] (not saved by test copies killed with TERM)
    bool doImmediateQuit = false;
    bool doHeadless = false;
    String loadSetupFilename;
    String cmdlineArgUrl;

    virtual StandalonePluginHolder* createHeadlessPlugin ()
    {
#ifdef JucePlugin_PreferredChannelConfigurations
        StandalonePluginHolder::PluginInOuts channels[] = { JucePlugin_PreferredChannelConfigurations };
#endif

        AudioDeviceManager::AudioDeviceSetup setupOptions;
        setupOptions.sampleRate = 48000;
#if JUCE_MAC
        setupOptions.bufferSize = 128;
#elif JUCE_ANDROID
        setupOptions.bufferSize = 192;
        setupOptions.sampleRate = AndroidHighPerformanceAudioHelpers::getNativeSampleRate();
#else
        setupOptions.bufferSize = 256;
#endif

        File settingsFile = appProperties.getStorageParameters().getDefaultFile();
        // SonobusTW: its own crash marker ("SonobusTW.SENTINEL"), not the one regular SonoBus uses;
        // none for test copies
        File crashSentinelFile = twTestCopy ? File() : settingsFile.getSiblingFile(getApplicationName() + ".SENTINEL");
        if (crashSentinelFile != File() && crashSentinelFile.existsAsFile()) {
            DBG("CRASH SENTINEL STILL EXISTS, moving old settings away!");
            File oldfile = settingsFile.getSiblingFile(String("POSSIBLY_BAD_") + Time::getCurrentTime().formatted("%Y-%m-%d_%H.%M.%S"));
            settingsFile.moveFileTo(oldfile);
            Timer::callAfterDelay (800, []()
                                   {
                AlertWindow::showMessageBoxAsync (AlertWindow::WarningIcon,
                                                  TRANS("Crashed Last Time"),
                                                  TRANS("Looks like you crashed on launch last time, restoring default settings!"));
            });
        }
        else if (crashSentinelFile != File()) {
            crashSentinelFile.create();
        }

        String prefDevname;

        auto plugh = new StandalonePluginHolder (appProperties.getUserSettings(), false,
                                                 prefDevname, &setupOptions
#ifdef JucePlugin_PreferredChannelConfigurations
                                                 , juce::Array<StandalonePluginHolder::PluginInOuts> (channels, juce::numElementsInArray (channels))
#else
                                                 , {}
#endif
                                                 , false);


        // if we got here, we didn't crash on initialization!
        if (crashSentinelFile != File()) crashSentinelFile.deleteFile();

        return plugh;
    }

    virtual StandaloneFilterWindow* createWindow()
    {
       #ifdef JucePlugin_PreferredChannelConfigurations
        StandalonePluginHolder::PluginInOuts channels[] = { JucePlugin_PreferredChannelConfigurations };
       #endif

        AudioDeviceManager::AudioDeviceSetup setupOptions;
        setupOptions.sampleRate = 48000;
        if (testAudioDevice.isNotEmpty()) {
            setupOptions.inputDeviceName = testAudioDevice;
            setupOptions.outputDeviceName = testAudioDevice;
        }
#if JUCE_MAC
        setupOptions.bufferSize = 128;
#elif JUCE_ANDROID
        setupOptions.bufferSize = 192;
        setupOptions.sampleRate = AndroidHighPerformanceAudioHelpers::getNativeSampleRate();
#else
        setupOptions.bufferSize = 256;
#endif

        File settingsFile = appProperties.getStorageParameters().getDefaultFile();
        // SonobusTW: its own crash marker ("SonobusTW.SENTINEL"), not the one regular SonoBus uses;
        // none for test copies
        File crashSentinelFile = twTestCopy ? File() : settingsFile.getSiblingFile(getApplicationName() + ".SENTINEL");
        if (crashSentinelFile != File() && crashSentinelFile.existsAsFile()) {
            DBG("CRASH SENTINEL STILL EXISTS, moving old settings away!");
            File oldfile = settingsFile.getSiblingFile(String("POSSIBLY_BAD_") + Time::getCurrentTime().formatted("%Y-%m-%d_%H.%M.%S"));
            settingsFile.moveFileTo(oldfile);
            Timer::callAfterDelay (800, []()
            {
                AlertWindow::showMessageBoxAsync (AlertWindow::WarningIcon,
                                                  TRANS("Crashed Last Time"),
                                                  TRANS("Looks like you crashed on launch last time, restoring default settings!"));
            });
        }
        else if (crashSentinelFile != File()) {
            crashSentinelFile.create();
        }

        LookAndFeel::setDefaultLookAndFeel(&sonoLNF);

        auto wind = new StandaloneFilterWindow (getApplicationName(),
                                           LookAndFeel::getDefaultLookAndFeel().findColour (ResizableWindow::backgroundColourId),
                                           appProperties.getUserSettings(),
                                           false, {}, &setupOptions
                                          #ifdef JucePlugin_PreferredChannelConfigurations
                                           , juce::Array<StandalonePluginHolder::PluginInOuts> (channels, juce::numElementsInArray (channels))
                                          #else
                                           , {}
                                          #endif
                                          //#if JUCE_DONT_AUTO_OPEN_MIDI_DEVICES_ON_MOBILE
                                           , false
                                          //#endif
                                           );

        // if we got here, we didn't crash on initialization!
        if (crashSentinelFile != File()) crashSentinelFile.deleteFile();

        return wind;
    }

    void setupDefaultConnInfo() {
        String username;// = processor.getCurrentUsername();

        if (username.isEmpty()) {
#if JUCE_IOS
            //String username = SystemStats::getFullUserName(); //SystemStats::getLogonName();
            username = SystemStats::getComputerName(); //SystemStats::getLogonName();
#else
            username = SystemStats::getFullUserName(); //SystemStats::getLogonName();
            //if (username.length() > 0) username = username.replaceSection(0, 1, username.substring(0, 1).toUpperCase());
#endif
        }
        if (username.isEmpty()) { // fallback
            username = SystemStats::getComputerName();
        }

        cmdlineConnInfo.userName = username.trim();

        cmdlineConnInfo.serverHost = DEFAULT_SERVER_HOST;
        cmdlineConnInfo.serverPort = DEFAULT_SERVER_PORT;
    }

    static void printCommandDescription (const ArgumentList& args, const ConsoleApplication::Command& command,
                                         int descriptionIndent)
    {
        auto carg = command.argumentDescription;

        if (carg.length() > descriptionIndent)
            std::cout << "  " << carg << std::endl << String().paddedRight (' ', descriptionIndent);
        else
            std::cout << "  " << carg.paddedRight (' ', descriptionIndent);

        std::cout << command.shortDescription << std::endl;

        if (command.longDescription.isNotEmpty()) {
            std::cout << "     " << command.longDescription << std::endl;
        }
    }

    void printCommandList (ConsoleApplication & capp, const ArgumentList& args) const
    {
        int descriptionIndent = 4;
        auto commands = capp.getCommands();

        for (auto& c : commands)
            descriptionIndent = std::max (descriptionIndent, c.argumentDescription.length());

        descriptionIndent = std::min (descriptionIndent + 2, 40);

        for (auto& c : commands)
            printCommandDescription (args, c, descriptionIndent);

        std::cout << std::endl;
    }

    void handleCommandLine()
    {
        ConsoleApplication app;

        const String versionSpec("-v|--version");
        const String helpSpec("-h|--help");

        const String serverSpec("-c|--connectionserver");
        const String serverSpecDesc("-c|--connectionserver <address[:port]>");

        const String groupSpec("-g|--group");
        const String groupSpecDesc("-g|--group <groupname>");

        const String groupPassSpec("-p|--group-password");
        const String groupPassSpecDesc("-p|--group-password <password>");

        const String userNameSpec("-n|--username");
        const String userNameSpecDesc("-n|--username <username>");

        const String headlessSpec("-q|--headless");
        const String headlessSpecDesc("-q|--headless");

        const String loadSetupSpec("-l|--load-setup");
        const String loadSetupSpecDesc("-l|--load-setup <setup-filename>");

        

        app.addCommand ({ helpSpec, helpSpec, TRANS("Prints the list of commands"), {}, nullptr });
        app.addCommand ({ versionSpec, versionSpec, TRANS("Prints the current version number only"), {}, nullptr });


        auto params = getCommandLineParameterArray();
        ArgumentList arglist(getApplicationName(), params);

        app.addCommand ({ groupSpec, groupSpecDesc,
            TRANS("Specify the group name to immediately connect to upon launch"), {},
            nullptr
        });

        app.addCommand ({ userNameSpec, userNameSpecDesc,
            TRANS("Specify the displayed username for yourself when connecting to a group"), {},
            nullptr
        });

        app.addCommand ({ groupPassSpec, groupPassSpecDesc,
            TRANS("Specify the password to use for the group name to connect to (optional)"), {},
            nullptr
        });

        app.addCommand ({ serverSpec, serverSpecDesc,
            TRANS("Specify connection server to use when connecting to a group (optional)"), {},
            nullptr
        });

        app.addCommand ({ loadSetupSpec, loadSetupSpecDesc,
            TRANS("Specify the filename of a setup file to load."),
            TRANS("The setup file can be created using the Save Setup feature from the full application, and includes any device selection, input mixer setup, and all other options. If you don't specify a full or relative pathname it will look for a preset file by that name in the last used setup folder."),
            nullptr
        });

        app.addCommand ({ headlessSpec, headlessSpecDesc,
            TRANS("If specified, no GUI will be used and the application will be run headless."),
            TRANS("You'll need to use other command-line options to connect to a group... eventually there will be an OSC remote control interface."),
            nullptr
        });



        if (arglist.removeOptionIfFound(versionSpec)) {
            std::cout << getApplicationName() << TRANS(" version ") << getApplicationVersion() << std::endl;
            doImmediateQuit = true;
        }

        if (arglist.containsOption("-h|--help")) {
            std::cout << TRANS("Usage: ") << getApplicationName() << " [options...]  [connect_URL]" << std::endl;

            printCommandList(app, arglist);
            doImmediateQuit = true;
        }

        // SonobusTW test option: --peek <group> [-n <peek name>] [--peek-private]
        // (--peek-private is for testing against your own private test groups)
        // Peeks into a group with the separate peek connection, prints who is there, and quits.
        if (arglist.containsOption("--peek")) {
            String peekgroup = arglist.getValueForOption("--peek").trim();   // --peek=Group
            if (peekgroup.isEmpty()) {                                        // --peek Group
                const int idx = arglist.indexOfOption("--peek");
                if (idx >= 0 && idx + 1 < arglist.size()) peekgroup = arglist[idx + 1].text.trim();
            }
            String peekname = arglist.getValueForOption(userNameSpec).trim();
            if (peekname.isEmpty()) peekname = "SonobusTW test";
            if (arglist.containsOption("--test-guess-local")) {   // TW234: (so the peek's guesses use it too)
                const int gi = arglist.indexOfOption("--test-guess-local");
                if (gi >= 0 && gi + 1 < arglist.size()) GeoLocator::setTestLocalCountry(arglist[gi + 1].text.trim());
            }

            if (peekgroup.isEmpty()) {
                std::cout << "Usage: --peek <group name> [-n <peek name>]" << std::endl;
            } else {
                const bool peekpublic = !arglist.containsOption("--peek-private");
                auto res = PeekClient::peekAndWait(DEFAULT_SERVER_HOST, DEFAULT_SERVER_PORT, peekname, peekgroup, peekpublic);
                if (res.success) {
                    std::cout << "Peeked into \"" << res.group << "\" as \"" << res.nameUsed << "\": "
                              << res.users.size() << " other people" << std::endl;
                    for (auto & person : res.people) {
                        std::cout << "  - " << person.name;
                        if (person.pingMs >= 0.0f) std::cout << "  (ping " << (int) std::lround(person.pingMs) << " ms)";
                        else                       std::cout << "  (no ping reply)";
                        if (person.countryCode.isNotEmpty() || person.instrument.isNotEmpty())
                            std::cout << "  {country " << (person.countryCode.isNotEmpty() ? person.countryCode : String("-"))
                                      << ", instrument " << (person.instrument.isNotEmpty() ? person.instrument : String("-")) << "}";
                        if (person.region.isNotEmpty())
                            std::cout << "  {state/province " << person.region << " -> " << GeoLocator::shortRegion(person.countryCode, person.region) << "}";
                        if (person.remoteJitterMs >= 0.0f)
                            std::cout << "  [their in " << person.remoteInLatMs << " ms, out " << person.remoteOutLatMs
                                      << " ms, jitter buffer " << person.remoteJitterMs << " ms]";
                        else
                            std::cout << "  [no audio info]";
                        std::cout << std::endl;
                    }
                } else {
                    std::cout << "Peek failed: " << res.error << std::endl;
                }
            }
            doImmediateQuit = true;
        }

        // SonobusTW test option: --peek-message <group> --to <name> --text <message> [-n <peek name>] [--peek-private]
        // Sends one private chat message to someone in another group, prints the outcome, and quits.
        if (arglist.containsOption("--peek-message")) {
            auto optval = [&arglist](const char * opt) {
                String v = arglist.getValueForOption(opt).trim();
                const int idx = arglist.indexOfOption(opt);
                if (v.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) v = arglist[idx + 1].text.trim();
                return v;
            };
            const String mgroup = optval("--peek-message");
            const String mto    = optval("--to");
            const String mtext  = optval("--text");
            String mname = arglist.getValueForOption(userNameSpec).trim();
            if (mname.isEmpty()) mname = "SonobusTW test";

            if (mgroup.isEmpty() || mto.isEmpty() || mtext.isEmpty()) {
                std::cout << "Usage: --peek-message <group> --to <name> --text <message> [-n <name>] [--peek-private]" << std::endl;
            } else {
                const bool mpublic = !arglist.containsOption("--peek-private");
                auto res = PeekClient::messageAndWait(DEFAULT_SERVER_HOST, DEFAULT_SERVER_PORT, mname, mgroup, mto, mtext, mpublic);
                if (res.success && res.messageSent)
                    std::cout << "Message sent to \"" << mto << "\" in \"" << mgroup << "\" as \"" << res.nameUsed << "\"" << std::endl;
                else
                    std::cout << "Message failed: " << res.error << std::endl;
            }
            doImmediateQuit = true;
        }

        if (doImmediateQuit) {
            return;
        }

        setupDefaultConnInfo();

        auto connserv = arglist.removeValueForOption(serverSpec);
        if (connserv.isNotEmpty()) {
            cmdlineConnInfo.serverHost =  connserv.upToFirstOccurrenceOf(":", false, true);
            String portpart = connserv.fromFirstOccurrenceOf(":", false, false);
            int port = portpart.getIntValue();
            if (port > 0) {
                cmdlineConnInfo.serverPort = port;
            } else {
                cmdlineConnInfo.serverPort = DEFAULT_SERVER_PORT;
            }
            copyInfo = true;
        }

        auto groupname = arglist.removeValueForOption(groupSpec);
        if (groupname.isNotEmpty()) {
            cmdlineConnInfo.groupName = groupname.trim();
            doInitialConnect = true;
            copyInfo = true;
        }

        auto grouppass = arglist.removeValueForOption(groupPassSpec);
        if (grouppass.isNotEmpty()) {
            cmdlineConnInfo.groupPassword = grouppass;
            copyInfo = true;
        }

        auto username = arglist.removeValueForOption(userNameSpec);
        if (username.isNotEmpty()) {
            cmdlineConnInfo.userName = username.trim();
            copyInfo = true;
        }

        // SonobusTW test option: --test-jamulus  (Jamulus Mode on after 15 s, off after 30 s, printing what changed)
        if (arglist.containsOption("--test-jamulus")) {
            testJamulus = true;
        }
        if (arglist.containsOption("--test-jam-stay")) {
            testJamStay = true;
        }
        if (arglist.containsOption("--test-log")) {
            const int idx = arglist.indexOfOption("--test-log");
            String v = arglist.getValueForOption("--test-log").trim();
            if (v.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) v = arglist[idx + 1].text.trim();
            gTwTestLogPath = v;
            if (gTwTestLogPath.isNotEmpty() && std::freopen(gTwTestLogPath.toRawUTF8(), "a", stdout) != nullptr) {
                std::setvbuf(stdout, nullptr, _IONBF, 0);   // write each line right away
                std::cout << std::unitbuf;
            }
        }
        // SonobusTW test options: --locate <ip> prints the offline country guess and quits;
        // --test-guess-local <CC> or <CC|State> pretends local addresses are there (to see guessed flags)
        if (arglist.containsOption("--locate")) {
            const int idx = arglist.indexOfOption("--locate");
            String ip = arglist.getValueForOption("--locate").trim();
            if (ip.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) ip = arglist[idx + 1].text.trim();
            const auto loc = GeoLocator::lookup(ip);
            std::cout << ip << " -> country " << (loc.countryCode.isNotEmpty() ? loc.countryCode : String("?"))
                      << (loc.region.isNotEmpty() ? ", " + loc.region + " (" + GeoLocator::shortRegion(loc.countryCode, loc.region) + ")" : String())
                      << (loc.isLocal ? " (local network)" : "") << std::endl;
            doImmediateQuit = true;
        }
        if (arglist.containsOption("--test-country")) {
            const int idx = arglist.indexOfOption("--test-country");
            testCountry = arglist.getValueForOption("--test-country").trim();
            if (testCountry.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) testCountry = arglist[idx + 1].text.trim();
        }
        if (arglist.containsOption("--test-guess-local")) {
            const int idx = arglist.indexOfOption("--test-guess-local");
            String cc = arglist.getValueForOption("--test-guess-local").trim();
            if (cc.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) cc = arglist[idx + 1].text.trim();
            GeoLocator::setTestLocalCountry(cc);
        }
        if (arglist.containsOption("--test-lead")) {
            const int idx = arglist.indexOfOption("--test-lead");
            testLead = arglist.getValueForOption("--test-lead").trim();
            if (testLead.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) testLead = arglist[idx + 1].text.trim();
        }
        if (arglist.containsOption("--test-lead-max")) {
            const int idx = arglist.indexOfOption("--test-lead-max");
            String v = arglist.getValueForOption("--test-lead-max").trim();
            if (v.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) v = arglist[idx + 1].text.trim();
            testLeadMax = v.getFloatValue();
        }
        if (arglist.containsOption("--test-lead-cover")) testLeadCover = true;
        {
            auto optValue = [&arglist] (const String & opt) -> String {
                if (!arglist.containsOption(opt)) return {};
                const int idx = arglist.indexOfOption(opt);
                String v = arglist.getValueForOption(opt).trim();
                if (v.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) v = arglist[idx + 1].text.trim();
                return v;
            };
            if (arglist.containsOption("--test-lead-est"))   testLeadEst = optValue("--test-lead-est").getFloatValue();
            if (arglist.containsOption("--test-lead-match")) testLeadMatch = optValue("--test-lead-match").getFloatValue();
            if (arglist.containsOption("--test-lead-both"))  testLeadBoth = true;
            if (arglist.containsOption("--test-lead-prefer")) testLeadPrefer = optValue("--test-lead-prefer");
            if (arglist.containsOption("--test-buffer"))     testBufferMs = optValue("--test-buffer").getFloatValue();
            if (arglist.containsOption("--test-jam-lat"))    testJamLat = true;
            if (arglist.containsOption("--test-room-limit")) testRoomLimit = optValue("--test-room-limit").getIntValue();
            if (arglist.containsOption("--test-room-log"))   testRoomLog = true;
            if (arglist.containsOption("--test-chart-open-quit")) testChartOpenQuit = true;
            if (arglist.containsOption("--test-met")) testMet = true;
            if (arglist.containsOption("--test-lounge")) testLounge = true;
            if (arglist.containsOption("--test-keepers")) testKeepers = true;
            if (arglist.containsOption("--test-send-popup")) testSendPopup = true;
            if (arglist.containsOption("--test-charts")) testCharts = true;
            if (arglist.containsOption("--test-heartbeat")) testHeartbeatSec = optValue("--test-heartbeat").getIntValue();
            if (arglist.containsOption("--test-chat-dump")) testChatDumpMs = optValue("--test-chat-dump").getIntValue();
            if (arglist.containsOption("--test-copy-people")) testCopyPeople = arglist[arglist.indexOfOption("--test-copy-people") + 1].text;
            if (arglist.containsOption("--test-song-search")) {
                const int idx = arglist.indexOfOption("--test-song-search");
                testSongSearch = StringArray::fromTokens(arglist[idx + 1].text, ";", "");
            }
            if (arglist.containsOption("--test-lounge-any")) LoungeSongs::anyRoomIsLounge() = true;
            if (arglist.containsOption("--test-song-sites")) {
                const int idx = arglist.indexOfOption("--test-song-sites");
                testSongSites = arglist[idx + 1].text;
                if (idx + 2 < arglist.size() && !arglist[idx + 2].text.startsWith("-")) testSongSites << "|" << arglist[idx + 2].text;
            }
            if (arglist.containsOption("--test-theme-screens")) {
                const int idx = arglist.indexOfOption("--test-theme-screens");
                if (idx >= 0 && idx + 2 < arglist.size()) testThemeScreens = arglist[idx + 1].text.trim() + "|" + arglist[idx + 2].text.trim();
            }
            if (arglist.containsOption("--test-send-delay")) {
                const int idx = arglist.indexOfOption("--test-send-delay");
                if (idx >= 0 && idx + 2 < arglist.size()) testSendDelay = arglist[idx + 1].text.trim() + "|" + arglist[idx + 2].text.trim();
            }
            if (arglist.containsOption("--test-list-menu")) testListMenu = true;
            if (arglist.containsOption("--test-tablet-search")) testTabletSearch = true;
            if (arglist.containsOption("--test-voice-lang")) { const int idx = arglist.indexOfOption("--test-voice-lang"); if (idx >= 0 && idx + 1 < arglist.size()) testVoiceLang = arglist[idx + 1].text.trim(); }
            if (arglist.containsOption("--test-add-list")) {
                const int idx = arglist.indexOfOption("--test-add-list");
                if (idx >= 0 && idx + 1 < arglist.size()) testAddList = arglist[idx + 1].text.trim();
                std::cout << "ADDLIST test steps: " << testAddList << std::endl;
            }
            if (arglist.containsOption("--test-voice-close")) {
                const int idx = arglist.indexOfOption("--test-voice-close");
                if (idx >= 0 && idx + 1 < arglist.size()) testVoiceClose = arglist[idx + 1].text.trim();
            }
            if (arglist.containsOption("--test-voice-choice")) {
                const int idx = arglist.indexOfOption("--test-voice-choice");
                if (idx >= 0 && idx + 1 < arglist.size()) testVoiceChoice = arglist[idx + 1].text.trim();
            }
            if (arglist.containsOption("--test-drive-chart")) {
                const int idx = arglist.indexOfOption("--test-drive-chart");
                if (idx >= 0 && idx + 1 < arglist.size()) testDriveChart = arglist[idx + 1].text.trim();
            }
            if (arglist.containsOption("--test-stay-open")) {
                const int idx = arglist.indexOfOption("--test-stay-open");
                if (idx >= 0 && idx + 1 < arglist.size()) testStayOpen = arglist[idx + 1].text.trim();
            }
            if (arglist.containsOption("--test-song-pics")) {
                const int idx = arglist.indexOfOption("--test-song-pics");
                if (idx >= 0 && idx + 1 < arglist.size()) testSongPics = arglist[idx + 1].text.trim();
            }
            if (arglist.containsOption("--test-voice-find")) {
                const int idx = arglist.indexOfOption("--test-voice-find");
                if (idx >= 0 && idx + 1 < arglist.size()) testVoiceFind = arglist[idx + 1].text.trim();
            }
            if (arglist.containsOption("--test-voice")) {
                const int idx = arglist.indexOfOption("--test-voice");
                if (idx >= 0 && idx + 1 < arglist.size()) testVoice = arglist[idx + 1].text.trim();
            }
            if (arglist.containsOption("--test-connect-pics")) {
                const int idx = arglist.indexOfOption("--test-connect-pics");
                if (idx >= 0 && idx + 1 < arglist.size()) testConnectPics = arglist[idx + 1].text.trim();
            }
            if (arglist.containsOption("--test-snap")) {
                const int idx = arglist.indexOfOption("--test-snap");
                if (idx >= 0 && idx + 2 < arglist.size()) testSnap = arglist[idx + 1].text.trim() + "|" + arglist[idx + 2].text.trim();
            }
            if (arglist.containsOption("--test-themes"))     testThemes = optValue("--test-themes");
            if (arglist.containsOption("--test-theme-hue")) testThemeHue = optValue("--test-theme-hue").getFloatValue();
            if (arglist.containsOption("--test-bg-picture")) {
                const int idx = arglist.indexOfOption("--test-bg-picture");
                if (idx >= 0 && idx + 2 < arglist.size()) testBgPicture = arglist[idx + 1].text.trim() + "|" + arglist[idx + 2].text.trim();
                if (idx >= 0 && idx + 3 < arglist.size() && !arglist[idx + 3].text.startsWith("-")) testBgPicture << "|" << arglist[idx + 3].text.trim();
                if (idx >= 0 && idx + 4 < arglist.size() && !arglist[idx + 4].text.startsWith("-")) testBgPicture << "|" << arglist[idx + 4].text.trim();
            }
        }
        if (arglist.containsOption("--test-whoshere-pic")) {   // TW234: picture of the Who's here list with made-up people
            const int idx = arglist.indexOfOption("--test-whoshere-pic");
            if (idx >= 0 && idx + 1 < arglist.size()) testWhosHerePic = arglist[idx + 1].text.trim();
        }
        if (arglist.containsOption("--test-ear")) testEar = true;
        if (arglist.containsOption("--test-lead-adjust")) {
            const int idx = arglist.indexOfOption("--test-lead-adjust");
            testLeadAdjust = arglist.getValueForOption("--test-lead-adjust").trim();
            if (testLeadAdjust.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) testLeadAdjust = arglist[idx + 1].text.trim();
        }
        if (arglist.containsOption("--test-inst")) {
            const int idx = arglist.indexOfOption("--test-inst");
            testInstruments = arglist.getValueForOption("--test-inst").trim();
            if (testInstruments.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) testInstruments = arglist[idx + 1].text.trim();
        }
        if (arglist.containsOption("--test-audio")) {
            const int idx = arglist.indexOfOption("--test-audio");
            testAudioDevice = arglist.getValueForOption("--test-audio").trim();
            if (testAudioDevice.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) testAudioDevice = arglist[idx + 1].text.trim();
        }
        if (arglist.containsOption("--test-jam-volunteer")) {
            const int idx = arglist.indexOfOption("--test-jam-volunteer");
            String v = arglist.getValueForOption("--test-jam-volunteer").trim();
            if (v.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) v = arglist[idx + 1].text.trim();
            testJamVolunteer = v.getFloatValue();
        }
        if (arglist.containsOption("--test-jam-choose")) {
            const int idx = arglist.indexOfOption("--test-jam-choose");
            testJamChoose = arglist.getValueForOption("--test-jam-choose").trim();
            if (testJamChoose.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) testJamChoose = arglist[idx + 1].text.trim();
        }

        // SonobusTW test option: --public  (join the -g group as a public group)
        if (arglist.containsOption("--public")) {
            cmdlineConnInfo.groupIsPublic = true;
        }

        // SonobusTW test option: --test-rename <new name>
        // (renames you ~8 s after launch, while in the group given with -g)
        if (arglist.containsOption("--test-rename")) {
            const int idx = arglist.indexOfOption("--test-rename");
            testRenameName = arglist.getValueForOption("--test-rename").trim();
            if (testRenameName.isEmpty() && idx >= 0 && idx + 1 < arglist.size()) testRenameName = arglist[idx + 1].text.trim();
        }

        auto setupfile = arglist.removeValueForOption(loadSetupSpec);
        if (setupfile.isNotEmpty()) {
            loadSetupFilename = setupfile;
        }


        if (arglist.removeOptionIfFound(headlessSpec)) {

            doHeadless = true;

            if (!doInitialConnect) {
                std::cout << TRANS("Error: you need to specify a group to connect to for headless operation right now... eventually there will be an OSC interface.") << std::endl;
                doImmediateQuit = true;
            }
        }

        // what args remain? assume it's a URL
        if (arglist.arguments.size() > 0) {
            cmdlineArgUrl = arglist.arguments.getLast().text;
        }

    }

    //==============================================================================
    void initialise (const String&) override
    {

        handleCommandLine();
        if (twTestFirstStartQuit) { quit(); return; }

        if (doImmediateQuit) {
            quit();
            return;
        };

#ifdef TW_LOCK_UUID_STR
        // made for another Mac: say so and close (no window)
        if (!TwLock::rightMac()) {
            TwLock::showWrongMacAndQuit();
            return;
        }
#endif

#ifdef TW_EXPIRES_AT_SECS
        // the trial is over: say so and close (no window)
        if (TwTrial::expired(appProperties.getUserSettings())) {
            TwTrial::showExpiredAndQuit();
            return;
        }
        twTrialWatch.props = appProperties.getUserSettings();
        twTrialWatch.startTimer(15000);
        twTrialWatch.timerCallback();
#endif


        if (!doHeadless) {
            mainWindow.reset (createWindow());

#if JUCE_STANDALONE_FILTER_WINDOW_USE_KIOSK_MODE
            Desktop::getInstance().setKioskModeComponent (mainWindow.get(), false);
#endif

            mainWindow->setVisible (true);
#ifdef TW_EXPIRES_AT_SECS
            mainWindow->setName(getApplicationName() + TRANS(" - ") + String(TW_TRIAL_LENGTH) + TRANS(" test copy, stops working ") + TwTrial::expiresText());
#endif

            Desktop::getInstance().setScreenSaverEnabled(false);


            if (auto * sonoproc = dynamic_cast<SonobusAudioProcessor*>(mainWindow->pluginHolder->processor.get())) {
                if (testCountry.isNotEmpty())
                    sonoproc->setTwCountry(testCountry == "none" ? String() : testCountry == "hide" ? String("-") : testCountry);
                if (testInstruments.isNotEmpty()) {
                    const auto ids = StringArray::fromTokens(testInstruments, ",", "");
                    sonoproc->setTwInstrument(ids[0].trim());
                    sonoproc->setTwInstrument2(ids[1].trim());
                }
                if (sonoproc->hasEditor()) {
                    if (auto * sonoeditor = dynamic_cast<SonobusAudioProcessorEditor*>(sonoproc->createEditorIfNeeded())) {
                        sonoeditor->saveSettingsIfNeeded = [this]() {
                            mainWindow->pluginHolder->savePluginState();
                            mainWindow->pluginHolder->saveAudioDeviceState();
                            appProperties.saveIfNeeded();
                        };
                        SongSearch::saveSettingsNow() = [this]() { if (mainWindow && mainWindow->pluginHolder) mainWindow->pluginHolder->savePluginState(); };   // TW217

                        // apply command line connection stuff

                        if (doInitialConnect) {
                            DBG("CONNECTING INITIAL");
                            sonoeditor->connectWithInfo(cmdlineConnInfo, false, false);
                        } else if (copyInfo) {
                            // only copy info
                            DBG("COPYING INITIAL");
                            sonoeditor->connectWithInfo(cmdlineConnInfo, false, true);
                        }
                        else if (cmdlineArgUrl.isNotEmpty()) {
#if JUCE_LINUX
                            // Linux only, as this is handled through other means on other platforms
                            // handle the last arg as a connect URL
                            sonoeditor->handleURL(cmdlineArgUrl);
#endif
                        }

                        if (testJamStay) {
                            // keep trying every 5 s until someone is there to play with, then stay on
                            auto * proc = sonoproc;
                            const String stayChoose = testJamChoose;   // optional vote once it's on
                            auto tryStart = std::make_shared<std::function<void()>>();
                            *tryStart = [proc, tryStart, stayChoose] {
                                if (proc->isJamulusModeActive()) return;
                                String summary;
                                const bool ok = proc->startJamulusMode(summary);
                                std::cout << "Jamulus Mode " << (ok ? "ON: " : "not yet: ") << summary << std::endl;
                                if (!ok) { Timer::callAfterDelay(5000, [tryStart] { (*tryStart)(); }); return; }
                                if (stayChoose.startsWith("custom:"))
                                    proc->setJamulusSelection(SonobusAudioProcessor::JamSelCustom, {}, stayChoose.fromFirstOccurrenceOf(":", false, false).getFloatValue());
                                else if (stayChoose.startsWith("person:"))
                                    proc->setJamulusSelection(SonobusAudioProcessor::JamSelPerson, stayChoose.fromFirstOccurrenceOf(":", false, false), 0.0f);
                                else if (stayChoose.startsWith("hub:"))
                                    proc->setJamulusSelection(SonobusAudioProcessor::JamSelHub, stayChoose.fromFirstOccurrenceOf(":", false, false), 0.0f);
                                else if (stayChoose == "equal")
                                    proc->setJamulusSelection(SonobusAudioProcessor::JamSelEqual, {}, 0.0f);
                                else if (stayChoose == "virtual")
                                    proc->setJamulusSelection(SonobusAudioProcessor::JamSelVirtual, {}, 0.0f);
                            };
                            Timer::callAfterDelay(15000, [tryStart] { (*tryStart)(); });
                        }

                        if (testEar) {
                            auto * proc = sonoproc;
                            auto dumpEar = [proc](const char * when) {
                                const auto st = proc->getEarSyncStatus();
                                std::cout << "[ear " << when << "] on " << (int) proc->isEarSyncActive() << ", everyone at " << st.targetMs << " ms, people " << st.count << std::endl;
                                for (auto & p : st.people) std::cout << "   ear " << p.name << ": base " << p.baseMs << " + wait " << p.padMs << std::endl;
                                for (auto & m : st.notSynced) std::cout << "   not synced " << m.name << " short " << m.shortMs << std::endl;
                                for (int i = 0; i < proc->getNumberRemotePeers(); ++i) {
                                    bool init = false;
                                    SonobusAudioProcessor::LatencyInfo li; proc->getRemotePeerLatencyInfo(i, li);
                                    std::cout << "   " << proc->getRemotePeerUserName(i) << ": buffer " << proc->getRemotePeerBufferTime(i)
                                              << " (auto mode " << (int) proc->getRemotePeerAutoresizeBufferMode(i, init) << "), in " << li.incomingMs << std::endl;
                                }
                            };
                            Timer::callAfterDelay(15000, [proc] {   // make TestC slow (fixed 40 ms buffer) to see the padding
                                for (int i = 0; i < proc->getNumberRemotePeers(); ++i)
                                    if (proc->getRemotePeerUserName(i) == "TestC") {
                                        proc->setRemotePeerAutoresizeBufferMode(i, SonobusAudioProcessor::AutoNetBufferModeOff);
                                        proc->setRemotePeerBufferTime(i, 40.0f);
                                    }
                            });
                            Timer::callAfterDelay(20000, [proc, dumpEar] { dumpEar("before"); proc->startEarSync(); });
                            Timer::callAfterDelay(32000, [proc, dumpEar] { proc->updateEarSync(); dumpEar("12 s later"); });
                            Timer::callAfterDelay(45000, [proc, dumpEar] { proc->stopEarSync(); dumpEar("off again"); });
                        }

                        if (testLead.isNotEmpty()) {
                            auto * proc = sonoproc;
                            const String lead = testLead;
                            if (testLeadMax >= 0.0f) proc->setLeaderExtraMaxMs(testLeadMax);
                            proc->setLeaderEstPct(testLeadEst >= 0.0f ? testLeadEst : 0.0f);
                            proc->setLeaderMatchPct(testLeadMatch >= 0.0f ? testLeadMatch : 0.0f);
                            proc->setLeaderBothWays(testLeadBoth);
                            proc->setLeaderPreferMatch(testLeadPrefer != "est");
                            std::cout << "Leader settings: estimate " << proc->getLeaderEstPct() << "%, match " << proc->getLeaderMatchPct()
                                      << "%, " << (proc->getLeaderBothWays() ? "faster or slower" : "slower only") << ", both fit -> "
                                      << (proc->getLeaderPreferMatch() ? "match" : "estimate") << std::endl;
                            // TW123 self-check: is everyone in the right group, hearing you at the right time?
                            auto checkLead = [proc] (const char * when) {
                                const auto st = proc->getLeaderStatus();
                                if (!st.leaderHere) { std::cout << "CHECK [" << when << "] leader not here" << std::endl; return; }
                                const float L = st.leaderBaseMs;
                                int fails = 0;
                                for (auto & p : st.people) {
                                    if (p.manual) continue;
                                    const float pct = L > 0.01f ? 100.0f * (p.youToThemMs - L) / L : 0.0f;
                                    auto in = [&] (float lim, bool isMatch) {
                                        if (isMatch && lim >= 99.95f) return true;
                                        if (pct <= 0.0f) return st.bothWays ? (-pct <= lim + 1.0e-3f) : true;
                                        return pct <= lim + 1.0e-3f;
                                    };
                                    const bool e = in(st.estPct, false), m = in(st.matchPct, true);
                                    String want = p.isLeader ? "leader" : (e && m) ? (st.preferMatch ? "matched" : "estimated") : e ? "estimated" : m ? "matched" : "left alone";
                                    const String got = p.isLeader ? "leader" : p.overLimit ? "left alone" : p.estimated ? "estimated" : "matched";
                                    // an estimated player with no estimate becomes matched
                                    if (want == "estimated" && got == "matched" && p.leaderToThemMs < 0.0f) want = "matched";
                                    float wantHear = -1.0f;
                                    if (got == "leader" || got == "matched") wantHear = st.targetMs;
                                    else if (got == "estimated") wantHear = p.leaderToThemMs + st.targetMs;
                                    const bool hearOk = wantHear < 0.0f || p.sendDelayMs <= 0.01f || std::abs(p.hearsYouMs - p.adjustMs - wantHear) <= 5.5f;
                                    const bool ok = want == got && hearOk;
                                    if (!ok) ++fails;
                                    std::cout << "CHECK [" << when << "] " << (ok ? "PASS " : "FAIL ") << p.name << ": " << String(pct, 1) << "% -> " << got
                                              << (want != got ? " (expected " + want + ")" : String()) << ", hears you " << String(p.hearsYouMs, 1)
                                              << (wantHear >= 0.0f ? " (expected " + String(wantHear, 1) + ")" : String())
                                              << ", send delay " << String(p.sendDelayMs, 1) << ", pad " << String(p.padMs, 1) << std::endl;
                                }
                                SonoAudio::DelayParams d; proc->getInputMonitorDelayParams(0, d);
                                const double sr = proc->getSampleRate() > 0 ? proc->getSampleRate() : 48000.0;
                                const float blk = (float) (1e3 * proc->getCurrSamplesPerBlock() / sr);
                                const float wantMon = jmax(0.0f, st.selfMs - 2.0f * blk);
                                const bool monOk = d.enabled && std::abs(d.delayTimeMs - wantMon) <= 5.5f;
                                if (!monOk) ++fails;
                                std::cout << "CHECK [" << when << "] " << (monOk ? "PASS " : "FAIL ") << "monitor delay " << String(d.delayTimeMs, 1)
                                          << " (expected " << String(wantMon, 1) << "), leader hears you " << String(st.targetMs, 1) << ", you hear yourself " << String(st.selfMs, 1) << std::endl;
                                std::cout << "CHECK [" << when << "] " << (fails == 0 ? "ALL PASS" : String(fails) + " FAILED") << std::endl;
                            };
                            auto dumpLead = [proc](const char * when) {
                                const auto st = proc->getLeaderStatus();
                                SonoAudio::DelayParams d; proc->getInputMonitorDelayParams(0, d);
                                std::cout << "[" << when << "] lead " << proc->getLeaderName() << " here " << (int) st.leaderHere
                                          << ", leader->me " << st.leaderToYouMs << ", round trip " << st.roundTripMs << ", extra " << st.extraMs << " (needed " << st.extraNeededMs << ")"
                                          << ", I hear myself after " << st.selfMs << ", monitor delay " << (d.enabled ? String(d.delayTimeMs, 1) : String("off")) << std::endl;
                                for (auto & m : st.misses) std::cout << "   miss " << m.name << " late " << m.lateMs << (m.unknown ? " (unknown)" : "") << std::endl;
                                for (auto & p : st.people) std::cout << "   detail " << p.name << (p.isLeader ? " (leader)" : "") << ": you->them " << p.youToThemMs
                                          << " (their buf " << p.theirBufferMs << "), leader->them " << p.leaderToThemMs << " (from " << p.leaderPathFrom
                                          << "), send delay " << p.sendDelayMs << " adjust " << p.adjustMs << ", offset " << p.offsetMs << ", late " << p.lateMs << (p.unknown ? " unknown" : "") << std::endl;
                                for (int i = 0; i < proc->getNumberRemotePeers(); ++i) {
                                    const String n = proc->getRemotePeerUserName(i);
                                    SonobusAudioProcessor::LatencyInfo li; proc->getRemotePeerLatencyInfo(i, li);
                                    std::cout << "   " << n << ": buffer " << proc->getRemotePeerBufferTime(i) << ", send delay " << proc->getRemotePeerSendDelay(i)
                                              << ", in " << li.incomingMs << ", out " << li.outgoingMs
                                              << ", path me->them " << proc->getTwDirectedPath({}, n) << ", them->me " << proc->getTwDirectedPath(n, {}) << std::endl;
                                }
                            };
                            Timer::callAfterDelay(20000, [proc, lead, dumpLead] {
                                dumpLead("before");
                                String summary;
                                const bool ok = proc->startLeaderMode(lead, summary);
                                std::cout << "Leader mode " << (ok ? "ON: " : "not started: ") << summary << std::endl;
                            });
                            if (testLeadAdjust.containsChar(':')) {
                                const String who = testLeadAdjust.upToFirstOccurrenceOf(":", false, false);
                                const float by = testLeadAdjust.fromFirstOccurrenceOf(":", false, false).getFloatValue();
                                Timer::callAfterDelay(27000, [proc, who, by] {
                                    for (int i = 0; i < proc->getNumberRemotePeers(); ++i)
                                        if (proc->getRemotePeerUserName(i) == who) {
                                            const float was = proc->getRemotePeerSendDelay(i);
                                            proc->setRemotePeerSendDelay(i, jmax(0.0f, was + by));
                                            std::cout << "By hand: " << who << " Send Delay " << was << " -> " << proc->getRemotePeerSendDelay(i) << std::endl;
                                        }
                                });
                                Timer::callAfterDelay(45000, [proc, dumpLead] { proc->clearLeaderAdjustments(); dumpLead("after Clear my adjustments"); });
                            }
                            Timer::callAfterDelay(32000, [dumpLead, checkLead] { dumpLead("12 s later"); checkLead("12 s later"); });
                            Timer::callAfterDelay(42000, [dumpLead, checkLead] { dumpLead("22 s later"); checkLead("22 s later"); });
                            Timer::callAfterDelay(50000, [proc, dumpLead] { proc->stopLeaderMode(); dumpLead("off again"); });
                        }

                        std::cout << "SENDQ default at start: " << sonoproc->getAudioCodeFormatName(sonoproc->getDefaultAudioCodecFormat()) << std::endl;
                        {
                            auto * proc = sonoproc;
                            Timer::callAfterDelay(15000, [proc] {
                                for (int i = 0; i < proc->getNumberRemotePeers(); ++i)
                                    std::cout << "SENDQ to " << proc->getRemotePeerUserName(i) << ": " << proc->getAudioCodeFormatName(proc->getRemotePeerAudioCodecFormat(i)) << std::endl;
                            });
                        }
                        std::cout << "CHART card at start: " << (sonoproc->getSongCardShown() ? "open" : "closed") << std::endl;
                        if (!testSongSearch.isEmpty()) {
                            auto * proc = sonoproc;
                            // a Song window that isn't on screen (a pop-up closes when the app isn't in front)
                            auto panel = std::make_shared<std::unique_ptr<SongPanel>>();
                            int at = 8000;
                            for (auto & item : testSongSearch) {
                                const int list = item.upToFirstOccurrenceOf(":", false, false).getIntValue();
                                const String title = item.fromFirstOccurrenceOf(":", false, false);
                                Timer::callAfterDelay(at, [proc, panel, list, title] {
                                    std::cout << "SONGSEARCH test: \"" << title << "\" in " << SongSearch::listName(list) << std::endl;
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor()))
                                        *panel = std::make_unique<SongPanel>(*proc, ed->songCalledHere());
                                    // "find:" = Just show me, otherwise Play for everyone
                                    // TW174: "inapp" = charts in the SonobusTW Chart window ("browser" = in the web browser, TW179); "cardbutton" = press the card's orange button
                                    if (title == "screen:other" || title == "screen:this") { const bool o = title.endsWith("other"); proc->setChartOtherScreen(o); ChartView::otherScreen() = o; ChartView::forgetPlace(); std::cout << "CHART screen setting: " << (o ? "2nd screen" : "this screen") << std::endl; return; }   // TW254
                                    if (title.startsWith("chartmove:")) { if (auto & w = ChartView::window()) { const auto t = StringArray::fromTokens(title.substring(10), ",", ""); if (t.size() == 4) w->setBounds(t[0].getIntValue(), t[1].getIntValue(), t[2].getIntValue(), t[3].getIntValue()); std::cout << "CHARTWIN moved to " << w->getScreenBounds().toString() << std::endl; } return; }   // TW254
                                    if (title == "tablet:on" || title == "tablet:off") { const bool on = title.endsWith("on"); proc->setChartTablet(on); if (on) TabletChart::server().start(); else TabletChart::server().stop(); std::cout << "CHART tablet setting: " << (on ? "on " + TabletChart::server().address() : String("off")) << std::endl; return; }   // TW261
                                    if (title == "announce:on" || title == "announce:off") { ChartView::announceOnly() = title.endsWith("on"); std::cout << "SONGSEARCH test announce only: " << title.substring(9) << std::endl; return; }   // TW322
                                    if (title == "inapp") { proc->setChartsInApp(true); ChartView::inApp() = true; std::cout << "CHART setting: SonobusTW Chart window" << std::endl; return; }
                                    if (title.startsWith("chartfollow:")) {   // TW226 test copies: click the link going to this address on the Chart window's page
                                        if (ChartView::window() != nullptr) if (auto * c = ChartView::window()->content())
                                            std::cout << "CHART test follow " << title << ": " << (c->runJs("(function(){var a=[].filter.call(document.querySelectorAll('a'),function(x){return x.getAttribute('href')=='" + title.substring(12) + "'})[0];if(a)a.click();})();") ? "sent" : "FAILED") << std::endl;
                                        return;
                                    }
                                    if (title.startsWith("chartclick:")) {   // test copies: click the Nth chart (PDF) link on the Chart window's page
                                        if (ChartView::window() != nullptr) if (auto * c = ChartView::window()->content())
                                            std::cout << "CHART test click " << title << ": " << (c->runJs("(function(){var a=[].filter.call(document.querySelectorAll('a'),function(x){return /\\.pdf/i.test(x.href)})[" + String(title.substring(11).getIntValue()) + "];if(a)a.click();})();") ? "sent" : "FAILED") << std::endl;
                                        return;
                                    }
                                    // TW224: the Call a song window: open it (as the Charts button does), move it, close it
                                    if (title == "songwindow") {
                                        if (auto * e = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) e->twTestPressCharts();
                                        Timer::callAfterDelay(1500, [] {
                                            auto & w = SongWindow::window();
                                            std::cout << "SONGSEARCH Call a song window " << (w ? "open at " + String(w->getX()) + " " + String(w->getY()) + ", " + String(w->getWidth()) + "x" + String(w->getHeight()) + ", draggable title bar: " + (w->isUsingNativeTitleBar() ? "yes" : "no") : String("NOT open")) << std::endl;
                                            const String dir = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
                                            if (w && dir.isNotEmpty()) {
                                                const File f = File(dir).getChildFile("callasong-window-" + String(Time::getMillisecondCounter() / 1000) + ".png");
                                                FileOutputStream out(f);
                                                if (out.openedOk()) PNGImageFormat().writeImageToStream(w->createComponentSnapshot(w->getLocalBounds(), true, 1.0f), out);
                                            }
                                        });
                                        return;
                                    }
                                    if (title.startsWith("songwinmove:")) { if (auto & w = SongWindow::window()) { w->setTopLeftPosition(title.substring(12).upToFirstOccurrenceOf(",", false, false).getIntValue(), title.fromFirstOccurrenceOf(",", false, false).getIntValue()); std::cout << "SONGSEARCH Call a song window moved to " << w->getX() << " " << w->getY() << std::endl; } return; }
                                    if (title.startsWith("songwinlink:")) { if (auto & w = SongWindow::window()) if (auto * sp = w->panel()) sp->twTestLink(title.substring(12)); return; }   // TW224: call a link from the window
                                    if (title == "songwinclose") { if (SongWindow::window()) SongWindow::window()->closeButtonPressed(); return; }
                                    if (title == "chartclose") { ChartView::close(); return; }   // TW223: as if you closed the Chart window
                                    if (title.startsWith("chartshow:")) { ChartView::showInWindow(title.substring(10), "Test chart"); return; }   // TW249: a chart straight into the Chart window
                                    if (title.startsWith("chatfill:")) { if (auto * e = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) e->twTestChatFill(title.substring(9).getIntValue()); return; }   // TW249
                                    if (title.startsWith("chatsave:")) { if (auto * e = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) e->twTestChatSave(title.substring(9)); return; }   // TW249
                                    if (title == "chartreshow") { std::cout << "CHART reshow: " << (ChartView::reshow() ? "shown again as it was" : "not possible (load it again)") << std::endl; return; }   // TW249
                                    if (title == "browserback") { if (auto * e = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) e->twTestBackFromBrowser(); return; }   // TW223
                                    if (title == "chartpic") {   // test copies: a picture of what the Chart window's page shows
                                        const String dir = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
                                        if (dir.isNotEmpty() && ChartView::window() != nullptr)
                                            if (auto * c = ChartView::window()->content()) {
                                                const String f = File(dir).getChildFile("chart-" + String(Time::getMillisecondCounter() / 1000) + ".png").getFullPathName();
                                                std::cout << "CHART picture " << (c->snapshot(f) ? f : String("could not be taken")) << std::endl;
                                            }
                                        return;
                                    }
                                    if (title == "pages:scroll" || title == "pages:side") { const bool sc = title.endsWith("scroll"); proc->setChartScrollPages(sc); ChartView::scrollPages() = sc; std::cout << "CHART pages setting: " << (sc ? "one under another" : "side by side") << std::endl; return; }   // TW200
                                    if (title == "browser") { proc->setChartsInApp(false); ChartView::inApp() = false; std::cout << "CHART setting: web browser" << std::endl; return; }   // TW179
                                    if (title == "otherscreen:on" || title == "otherscreen:off") { proc->setChartOtherScreen(title.endsWith("on")); ChartView::otherScreen() = title.endsWith("on"); std::cout << "CHART setting: " << (title.endsWith("on") ? "2nd screen" : "this screen") << std::endl; return; }   // TW299
                                    if (title == "cardbutton") { if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->twTestChartButton(); return; }
                                    if (title == "wait") return;   // (just a pause)
                                    // TW195: the Requests box above the chat
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                        if (title.startsWith("boxreq:")) {
                                            ed->twTestBoxRequest(title.substring(7));
                                            Component::SafePointer<SonobusAudioProcessorEditor> sp(ed);   // TW199: is the warning still showing?
                                            for (int ms : { 3000, 8000 })
                                                Timer::callAfterDelay(ms, [sp, ms] { if (sp) std::cout << "REQUESTS note after " << ms / 1000 << " s: \"" << sp->twTestRequestNote() << "\"" << std::endl; });
                                            return;
                                        }
                                        if (title.startsWith("boxpick:")) { ed->twTestBoxPick(title.substring(8).getIntValue()); return; }
                                        // TW198: Song requests is its own panel, with its own button
                                        if (title == "reqlit") { std::cout << "REQUESTS button lit: " << (ed->twTestRequestsButtonLit() ? "yes" : "no") << std::endl; return; }
                                        if (title == "openreq" || title == "closereq") { ed->twTestShowRequests(title == "openreq"); std::cout << "REQUESTS panel " << (title == "openreq" ? "opened" : "closed") << std::endl; return; }
                                        if (title == "opensb" || title == "closesb") { ed->twTestShowSoundboard(title == "opensb"); std::cout << "SOUNDBOARD " << (title == "opensb" ? "opened" : "closed") << std::endl; return; }
                                        if (title.startsWith("split:")) { ed->twTestSetSplit(title.substring(6).getFloatValue()); std::cout << "REQUESTS split set to " << title.substring(6) << std::endl; return; }
                                        if (title.startsWith("shade:")) { TwTheme::milesShadow() = title.substring(6).getFloatValue(); ed->applyTheme(); std::cout << "THEME Miles shadow strength " << TwTheme::milesShadow() << std::endl; return; }   // TW212 test copies
                                        if (title.startsWith("myinst:") || title.startsWith("myinst2:")) { ed->twTestSetMyInstrument(title.startsWith("myinst2:"), title.fromFirstOccurrenceOf(":", false, false)); return; }   // TW276
                                        if (title == "recname") { std::cout << "RECORD name would be: " << ed->twTestRecordingName() << ".flac" << std::endl; return; }   // TW277
                                        if (title == "peerid") { for (int i = 0; i < proc->getNumberRemotePeers(); ++i) { String cc, inst; proc->getRemotePeerTwIdentity(i, cc, inst); std::cout << "IDENTITY " << proc->getRemotePeerUserName(i) << ": country \"" << cc << "\", instruments \"" << inst << "\"" << std::endl; } return; }   // TW276
                                        if (title.startsWith("theme:")) { proc->setThemeId(title.substring(6)); ed->applyTheme(); std::cout << "THEME now " << TwTheme::current().id << std::endl; return; }   // TW205
                                        if (title == "reqnote") { std::cout << "REQUESTS note: \"" << ed->twTestRequestNote() << "\"" << std::endl; return; }
                                        if (title == "layout") { std::cout << "LAYOUT " << ed->twTestLayout() << std::endl; return; }
                                        if (title.startsWith("chat:")) { ed->twTestChat(title.substring(5)); std::cout << "CHAT test sent: " << title.substring(5) << std::endl; return; }   // TW239
                                        if (title == "chatlit") { std::cout << "CHAT button lit: " << (ed->twTestChatButtonLit() ? "yes" : "no") << std::endl; return; }
                                        if (title == "reqto:leader" || title == "reqto:all") { ed->twTestRequestTo(title.endsWith("leader")); return; }   // TW253
                                        if (title == "chatrequest") { ed->twTestChatRequest(); Component::SafePointer<SonobusAudioProcessorEditor> se(ed);
                                            Timer::callAfterDelay(500, [se] { if (se) std::cout << "REQUESTS panel after the chat's Request a song: " << (se->twTestRequestsShown() ? "open" : "closed") << std::endl; }); return; }   // TW253
                                        if (title.startsWith("whocheck:")) { ed->twTestWhoCheck(title.substring(9)); return; }   // TW258
                                        if (title.startsWith("comingsh:")) { ed->twTestComingsHeight(title.substring(9).getIntValue()); return; }   // TW254
                                        if (title.startsWith("unhide:")) { ed->twTestUnhideChat(title.substring(7)); std::cout << "HIDECHAT test: clicked the x for " << title.substring(7) << " in Options" << std::endl; return; }   // TW270
                                        if (title == "optionspic") { const String dir = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {}); if (dir.isNotEmpty()) ed->twTestOptionsPicture(File(dir).getChildFile("options-" + String(Time::getMillisecondCounter() / 1000) + ".png")); return; }   // TW270
                                        if (title == "settings") { ed->twTestShowSettings(); ed->twTestSettingsTab(1); std::cout << "SETTINGS opened at Options" << std::endl; return; }   // TW268
                                        if (title == "inmixer:on" || title == "inmixer:off") { ed->twTestInputMixer(title.endsWith("on")); std::cout << "INPUT MIXER " << (title.endsWith("on") ? "shown" : "hidden") << std::endl; return; }   // TW280
                                        if (title == "openchat" || title == "closechat") { ed->twTestShowChat(title == "openchat"); std::cout << "CHAT panel " << (title == "openchat" ? "opened" : "closed") << std::endl; return; }
                                        if (title == "settingspic") {   // TW278: the whole Settings pop-up, as you see it
                                            const String dir = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
                                            auto * box = ed->twTestSettingsBox();
                                            if (dir.isEmpty() || box == nullptr || box->getLocalBounds().isEmpty()) { std::cout << "SETTINGS picture: not open" << std::endl; return; }
                                            File png = File(dir).getChildFile("settings-" + String(Time::getMillisecondCounter() / 1000) + ".png");
                                            if (FileOutputStream out(png); out.openedOk()) PNGImageFormat().writeImageToStream(box->createComponentSnapshot(box->getLocalBounds(), true, 1.0f), out);
                                            std::cout << "SETTINGS picture " << png.getFullPathName() << std::endl;
                                            return;
                                        }
                                        if (title == "cardx") { std::cout << "CARDX " << ed->twTestClickCardX() << std::endl; Timer::callAfterDelay(1500, [ed] { std::cout << "CARDX after 1.5 s: card " << (ed->twTestCardShown() ? "SHOWN" : "hidden") << std::endl; }); return; }
                                        if (title == "mainpic") {
                                            const String dir = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
                                            if (dir.isEmpty()) return;
                                            Image img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
                                            File png = File(dir).getChildFile("main-" + String(Time::getMillisecondCounter() / 1000) + ".png");
                                            FileOutputStream out(png);
                                            PNGImageFormat fmt;
                                            if (out.openedOk()) fmt.writeImageToStream(img, out);
                                            return;
                                        }
                                    }
                                    // TW252: chart leader tests
                                    if (title == "quit") { std::cout << "TEST quitting (saves settings)" << std::endl; MessageManager::callAsync([] { if (auto * app = JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); }); return; }   // TW254
                                    if (title.startsWith("wheelraw:")) { proc->sendSongWheel(title.substring(9)); return; }   // TW255 test: send wheel data as is
                                    if (title.startsWith("chartvote:")) { proc->toggleChartLeaderVote(title.substring(10)); return; }   // TW264: tick/untick like the menu
                                    if (title.startsWith("callsong:")) { SonobusAudioProcessor::SongCard c; c.title = title.substring(9).upToFirstOccurrenceOf("|", false, false); c.link = title.fromFirstOccurrenceOf("|", false, false); proc->callSong(c); return; }   // TW261: "callsong:Title|link"
                                    if (title == "nowcard") { const auto c = proc->getNowPlaying(); String w; const String l = proc->getChartLeader(&w);
                                        std::cout << "NOWCARD \"" << c.title << "\" by " << c.by << (c.localOnly ? " (just for me)" : "") << "; chart leader " << l << " (" << w << ")" << std::endl;
                                        if (*panel) std::cout << "NOWCARD panel line: " << (*panel)->twTestLeaderLine() << std::endl; return; }
                                    if (title.startsWith("takereq:")) { proc->setTakingRequests(title.endsWith("1")); std::cout << "REQUESTS test: Take requests " << (title.endsWith("1") ? "ticked" : "unticked") << std::endl; return; }   // TW193
                                    if (title == "requests") {   // TW194: the request list (everyone has it)
                                        const auto reqs = proc->getSongRequests();
                                        std::cout << "REQUEST list: " << reqs.size() << " song(s)" << std::endl;
                                        for (auto & r : reqs) std::cout << "REQUEST   \"" << r.song.title << "\" from " << r.from.joinIntoString(", ") << "  " << (r.song.link.isNotEmpty() ? r.song.link : r.song.chartUrl) << std::endl;
                                        return;
                                    }
                                    if (title.startsWith("dismissreq:")) {   // the leader's x (TW194: off everyone's list)
                                        const auto reqs = proc->getSongRequests();
                                        const int row = title.fromFirstOccurrenceOf(":", false, false).getIntValue();
                                        if (isPositiveAndBelow(row, reqs.size())) proc->dismissSongRequest(reqs.getReference(row).song.title);
                                        return;
                                    }
                                    // TW270: the set-list - "setadd:Title|key|link", "setlist:show|x0|up1|down0", "setnames", "next", "nexttext"
                                    if (*panel && title.startsWith("setadd:")) { const auto p3 = StringArray::fromTokens(title.substring(7), "|", ""); (*panel)->twTestAddSet(p3[0], p3[1], p3[2]); return; }
                                    if (title == "tabletadb:on" || title == "tabletadb:off") { proc->setTabletCloseUg(title.endsWith("on")); TabletAdb::enabled() = title.endsWith("on"); std::cout << "TABLETADB setting: " << (title.endsWith("on") ? "on" : "off") << std::endl; return; }   // TW294
                                    if (title == "ugsonglists:on" || title == "ugsonglists:off") { proc->setUgSonglists(title.endsWith("on")); SongSearch::ugSonglists() = title.endsWith("on"); std::cout << "UGPRO songlists setting: " << (title.endsWith("on") ? "on" : "off") << std::endl; return; }   // TW296
                                    if (title == "ugpro:on" || title == "ugpro:off") { proc->setUgPro(title.endsWith("on")); SongSearch::ugPro() = title.endsWith("on"); std::cout << "UGPRO setting: " << (title.endsWith("on") ? "on" : "off") << std::endl; return; }   // TW286
                                    if (*panel && title == "settabstays") { (*panel)->twTestSetTabStays(); return; }   // TW281
                                    if (*panel && title.startsWith("setlist:")) { (*panel)->twTestSetList(title.substring(8)); return; }
                                    if (title.startsWith("winsize:")) { if (auto * e = proc->getActiveEditor()) if (auto * t = e->getTopLevelComponent()) { t->setSize(title.substring(8).upToFirstOccurrenceOf("|", false, false).getIntValue(), title.fromFirstOccurrenceOf("|", false, false).getIntValue()); std::cout << "TEST window now " << t->getWidth() << "x" << t->getHeight() << std::endl; } return; }   // TW273
                                    if (title == "setnames") { StringArray n; for (auto & c : proc->getSetList()) n.add(c.title); std::cout << "SETLIST now (" << n.size() << "): " << n.joinIntoString(" | ") << std::endl; return; }
                                    if (title == "next" || title == "nexttext") { if (auto * e = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) { std::cout << "SETLIST card's Next button: \"" << e->twTestNextText() << "\"" << std::endl; if (title == "next") e->twTestNext(); } return; }
                                    if (*panel && title.startsWith("panelpick:")) { (*panel)->twTestPickAndPlay(title.substring(10).getIntValue()); return; }   // TW196
                                    if (title.startsWith("request:")) { String e; if (!proc->addSongRequest(title.substring(8), e)) std::cout << "REQUEST not added: " << e << std::endl; return; }   // TW194
                                    if (*panel && title.startsWith("more:")) (*panel)->setMoreOpen(title.endsWith("1"));   // TW274: More options open / closed
                                    else if (*panel && title == "stop") (*panel)->twTestStop();   // TW172: Stop showing song / Show song again
                                    else if (*panel && title == "random") {
                                        (*panel)->twTestRandom(list);   // TW170: Random pick
                                        // TW171: the Song Wheel: press its Open song once it has landed
                                        if (list == SongSearch::loungeSongs)
                                            Timer::callAfterDelay(16000, [] {
                                                if (LoungeSongs::window(LoungeSongs::lounge) != nullptr)
                                                    if (auto * c = LoungeSongs::window(LoungeSongs::lounge)->content()) {
                                                        std::cout << "WHEEL test: pressing Open song" << std::endl;
                                                        c->getBrowser().runJavascript("document.getElementById('playWinner').click();");
                                                    }
                                            });
                                    }
                                    else if (*panel && title == "forgetsites") (*panel)->twTestForgetSites();   // TW216
                                    else if (*panel && title.startsWith("removelist:")) (*panel)->twTestRemoveList(title.substring(11).getIntValue());   // TW217
                                    else if (*panel && title == "listpopup") { const String dir = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {}); if (dir.isNotEmpty()) (*panel)->twTestListPopup(File(dir).getChildFile("listmenu-" + String(Time::getMillisecondCounter() / 1000) + ".png").getFullPathName()); }
                                    else if (*panel && title == "custom") (*panel)->twTestCustom();   // TW218
                                    else if (*panel && title == "browse") (*panel)->twTestBrowse(list);   // TW233: choose the list, Browse this Songlist
                                    else if (*panel && title == "chooselist") (*panel)->twTestChooseList(list);   // TW233: choose the list in the menu
                                    else if (*panel && title.startsWith("removelisted:")) (*panel)->removeListed(title.substring(13).getIntValue());   // TW235: the x on a song
                                    else if (*panel && title == "removeall") (*panel)->removeAllListed();   // TW235: the x above the list
                                    else if (*panel && title.startsWith("xtest")) (*panel)->twTestXFlow(SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {}).isNotEmpty() ? File(SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {})).getChildFile("xtest.png") : File());   // TW235
                                    else if (*panel && title == "listed") std::cout << "SONGLIST listed: " << (*panel)->twTestListedCount() << " songs: " << (*panel)->twTestListedNames() << std::endl;   // TW235
                                    else if (*panel && title == "listmenu") std::cout << "SONGLIST menu: " << (*panel)->twTestListMenu() << std::endl;   // TW217
                                    else if (*panel && (title == "clear:title" || title == "clear:link")) (*panel)->twTestClear(title.endsWith("link"));   // TW221
                                    else if (*panel && (title.startsWith("pastelink:") || title.startsWith("pastetitle:"))) (*panel)->twTestPasteAfter(title.startsWith("pastelink:"), title.fromFirstOccurrenceOf(":", false, false));   // TW229
                                    else if (*panel && title.startsWith("showme:")) (*panel)->twTestShowMe(title.substring(7).upToFirstOccurrenceOf("|", false, false), title.fromFirstOccurrenceOf("|", false, false));   // TW228
                                    else if (*panel && title.startsWith("titlelink:")) (*panel)->twTestTitleLink(title.substring(10).upToFirstOccurrenceOf("|", false, false), title.fromFirstOccurrenceOf("|", false, false));   // TW227
                                    else if (*panel && title.startsWith("linkclosed:")) (*panel)->twTestLinkClosed(title.substring(11));   // TW220
                                    else if (*panel && title.startsWith("link:")) (*panel)->twTestLink(title.substring(5));   // TW184
                                    else if (*panel && title.startsWith("pastecall:")) (*panel)->twTestPasteCall(title.substring(10));   // TW278
                                    else if (*panel && (title.startsWith("dropcall:") || title.startsWith("dropshow:"))) (*panel)->twTestDrop(title.fromFirstOccurrenceOf(":", false, false), title.startsWith("dropcall:"));   // TW301
                                    else if (*panel && title.startsWith("paste:")) (*panel)->twTestPaste(title.substring(6));   // TW182: e.g. a Google Drive folder link
                                    else if (*panel && title.startsWith("find:")) (*panel)->twTestFind(list, title.substring(5));
                                    else if (*panel) (*panel)->twTestSearch(list, title);
                                });
                                Timer::callAfterDelay(at + 5500, [panel, at] {
                                    // a picture of the Song window (when SONGSEARCH_PICS is set to a folder)
                                    const String dir = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
                                    if (dir.isEmpty() || *panel == nullptr) return;
                                    Image img = (*panel)->createComponentSnapshot((*panel)->getLocalBounds(), true, 1.0f);
                                    File png = File(dir).getChildFile("song-window-" + String(at / 1000) + ".png");
                                    png.deleteFile();
                                    FileOutputStream out(png);
                                    PNGImageFormat fmt;
                                    if (out.openedOk()) fmt.writeImageToStream(img, out);
                                });
                                Timer::callAfterDelay(at + 6000, [proc, panel] {
                                    if (*panel) (*panel)->twTestPickMatch(0);   // several: the first one
                                    const auto c = proc->getNowPlaying();
                                    std::cout << "SONGSEARCH card now: \"" << c.title << "\", for everyone: " << (c.openAll ? "yes" : "no") << ", jazz: " << (c.jazz ? "yes" : "no")
                                              << ", link " << (c.link.isNotEmpty() ? c.link : c.chartUrl) << std::endl;
                                });
                                at += 9000;
                            }
                            Timer::callAfterDelay(at, [panel] { panel->reset(); });
                        }
                        // sound comparison test (only with --test-at-... options; same code as in the original 1.7.2 test build)
                        twAudioTestStart(sonoproc, &mainWindow->pluginHolder->deviceManager);
                        if (testCopyPeople.isNotEmpty()) {
                            auto * proc = sonoproc;
                            const File f(testCopyPeople);
                            Timer::callAfterDelay(3000, [proc, f] {
                                auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor());
                                if (!ed) return;
                                const StringArray who { "JB", "DavidG", "RoxC", "Fat Cat", "zygue", "Angelos" };
                                for (auto & n : who) std::cout << "PEOPLE before " << n << ": " << proc->twPeerCacheSummary(n) << std::endl;
                                std::cout << "PEOPLE copied: " << ed->copyPeopleFromSettingsFile(f) << std::endl;
                                for (auto & n : who) std::cout << "PEOPLE after  " << n << ": " << proc->twPeerCacheSummary(n) << std::endl;
                            });
                        }
                        if (testHeartbeatSec > 0) {
                            auto * proc = sonoproc;
                            const int sec = testHeartbeatSec;
                            const double started = Time::getMillisecondCounterHiRes();
                            auto beat = std::make_shared<std::function<void()>>();
                            *beat = [proc, sec, started, beat] {
                                std::cout << "HEARTBEAT " << String((Time::getMillisecondCounterHiRes() - started) / 60000.0, 1) << " min, "
                                          << proc->getNumberRemotePeers() << " others in the room" << std::endl;
                                Timer::callAfterDelay(sec * 1000, [beat] { (*beat)(); });
                            };
                            Timer::callAfterDelay(sec * 1000, [beat] { (*beat)(); });
                        }
                        if (testChatDumpMs > 0) {
                            auto * proc = sonoproc;
                            Timer::callAfterDelay(testChatDumpMs, [proc] {
                                auto & all = proc->getAllChatEvents();
                                std::cout << "CHATDUMP " << all.size() << " lines" << std::endl;
                                for (int i = 0; i < all.size(); ++i) {
                                    const auto e = all[i];
                                    std::cout << "CHATDUMP " << (e.type == SBChatEvent::SelfType ? "(me) " : "") << e.from << ": " << e.message << std::endl;
                                }
                            });
                        }
                        if (testCharts) {
                            auto * proc = sonoproc;
                            Timer::callAfterDelay(5000, [proc] {
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                    std::cout << "CHARTS card at start: " << (ed->twTestCardShown() ? "shown" : "hidden") << std::endl;
                                    ed->twTestPressCharts();
                                }
                            });
                            Timer::callAfterDelay(5120, [proc] {
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor()))
                                    std::cout << "CHARTS pressed: Call a song box " << (ed->twTestCallBoxOpen() ? "opened" : "did NOT open") << std::endl;
                            });
                            for (int t : { 20, 30, 42 })
                                Timer::callAfterDelay(t * 1000, [proc, t] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                        const auto c = proc->getNowPlaying();
                                        std::cout << "CHARTS at " << t << " s: card " << (ed->twTestCardShown() ? "shown" : "hidden") << ", song \"" << c.title << "\"" << std::endl;
                                        if (t == 30) { ed->twTestCloseCard(); std::cout << "CHARTS pressed the card's x: card " << (ed->twTestCardShown() ? "shown" : "hidden") << std::endl; }
                                    }
                                });
                        }
                        if (testSendPopup) {
                            auto * proc = sonoproc;
                            // --test-send-popup [name] [open at s] [watch until s]
                            const StringArray a = getCommandLineParameterArray();
                            const int at = a.indexOf("--test-send-popup");
                            const String who = (at >= 0 && at + 1 < a.size() && !a[at + 1].startsWith("-")) ? a[at + 1] : String();
                            const int openAt = (at >= 0 && at + 2 < a.size()) ? jmax(5, a[at + 2].getIntValue()) : 9;
                            const int until = (at >= 0 && at + 3 < a.size()) ? jmax(openAt + 5, a[at + 3].getIntValue()) : 40;
                            Timer::callAfterDelay(openAt * 1000, [proc, who] {
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor()))
                                    if (auto * pc = ed->twTestPeers()) {
                                        if (who.isNotEmpty()) pc->twTestOpenSendOptionsFor(who); else pc->twTestOpenSendOptions(0);
                                        std::cout << "POPUP opened: " << pc->twTestSendOptionsWho() << std::endl;
                                    }
                            });
                            for (int t = openAt + 1; t <= until; t += 2)
                                Timer::callAfterDelay(t * 1000, [proc, t] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor()))
                                        if (auto * pc = ed->twTestPeers())
                                            std::cout << "POPUP at " << t << " s: " << pc->twTestSendOptionsWho() << ", people " << proc->getNumberRemotePeers() << std::endl;
                                });
                        }
                        // TW317: TW_TEST_POPUPS="sec:step;sec:step" - (TW320) on, pick:<name>:yes|no, untick:<name>, off, call:Title|link,
                        // status, trust, cardopen
                        if (SystemStats::getEnvironmentVariable("TW_TEST_POPUPS", {}).isNotEmpty()) {
                            auto * proc = sonoproc;
                            for (auto st : StringArray::fromTokens(SystemStats::getEnvironmentVariable("TW_TEST_POPUPS", {}), ";", "")) {
                                const int sec = st.upToFirstOccurrenceOf(":", false, false).getIntValue();
                                const String step = st.fromFirstOccurrenceOf(":", false, false);
                                Timer::callAfterDelay(sec * 1000, [proc, step] {
                                    auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor());
                                    std::cout << "POPUPS step " << step << std::endl;
                                    // TW320: on = everyone here ticked; pick:<name>:yes|no = tick them, answering the warning; untick:<name>; off = nobody
                                    if (step == "on") proc->setSongAutoCharts(true);
                                    else if (step.startsWith("pick:")) {
                                        const String n = step.fromFirstOccurrenceOf("pick:", false, false).upToLastOccurrenceOf(":", false, false);
                                        popUpTestAnswers() = StringArray { step.fromLastOccurrenceOf(":", false, false) };
                                        askChartPopUpFrom(nullptr, StringArray { n }, [proc, n] (bool yes) { if (yes) { auto l = proc->getSongTrusted(); l.addIfNotAlreadyThere(n); proc->setPopUpFrom(l); } });
                                    }
                                    else if (step.startsWith("untick:")) { auto l = proc->getSongTrusted(); l.removeString(step.fromFirstOccurrenceOf("untick:", false, false)); proc->setPopUpFrom(l); }
                                    else if (step == "off") proc->setSongAutoCharts(false);
                                    else if (step.startsWith("call:")) {
                                        SonobusAudioProcessor::SongCard c;
                                        c.title = step.fromFirstOccurrenceOf("call:", false, false).upToFirstOccurrenceOf("|", false, false);
                                        c.link = step.fromFirstOccurrenceOf("|", false, false);
                                        proc->callSong(c);
                                    }
                                    else if (step == "trust" && ed) ed->twTestTrustNote();
                                    else if (step == "cardopen" && ed) ed->twTestChartButton();
                                    else if (step == "status") {
                                        const auto c = proc->getNowPlaying();
                                        std::cout << "POPUPS status: pop-ups " << (proc->getSongAutoCharts() ? "on" : "off") << ", trusted [" << proc->getSongTrusted().joinIntoString(", ")
                                                  << "], card \"" << c.title << "\" by " << c.by << ", note: " << (ed ? ed->twTestNoteText() : String("?"))
                                                  << ", Chart window " << (ChartView::isOpen() ? "open" : "closed") << std::endl;
                                    }
                                    std::cout << std::flush;
                                    Timer::callAfterDelay(1500, [] { std::cout << std::flush; });
                                });
                            }
                        }
                        if (SystemStats::getEnvironmentVariable("TW_TEST_PEERFX", {}).isNotEmpty()) {   // TW279: open the first player's FX panel at 12 s, watch it
                            auto * proc = sonoproc;
                            Timer::callAfterDelay(12000, [proc] {
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor()))
                                    if (auto * pc = ed->twTestPeers()) if (auto * g = pc->twTestGroups(0)) { g->twTestOpenEffects(); std::cout << "PEERFX opened" << std::endl; }
                            });
                            for (int t = 13; t <= 40; ++t)
                                Timer::callAfterDelay(t * 1000, [proc, t] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor()))
                                        if (auto * pc = ed->twTestPeers()) { auto * g = pc->twTestGroups(0); std::cout << "PEERFX at " << t << " s: " << (g == nullptr ? "no row" : g->twTestEffectsOpen() ? "open" : "closed") << std::endl; }
                                });
                        }
                        if (testKeepers) {
                            auto * proc = sonoproc;
                            for (auto n : { "John M", "john m", "JohnM", "John M.", "JOHN M (keys)", " John  M ", "John M [guitar]", "John Martin", "John Mc", "John M2", "John", "Johnny M", "Jon M", "M John", "" })
                                std::cout << "KEEPERS name \"" << n << "\": " << (LoungeSongs::isJohnM(n) ? "counts as John M" : "no") << std::endl;
                            Timer::callAfterDelay(15000, [proc] { std::cout << "KEEPERS John M in the room: " << (LoungeSongs::johnMHere(*proc) ? "yes" : "no") << std::endl; });
                            Timer::callAfterDelay(7000, [proc] {
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor()))
                                    LoungeSongs::open(*proc, ed->songCalledHere(), LoungeSongs::keepers);
                                std::cout << "KEEPERS window " << (LoungeSongs::window(LoungeSongs::keepers) ? "open" : "MISSING") << std::endl;
                            });
                            auto run = [] (const char * js, const char * what) {
                                if (auto & w = LoungeSongs::window(LoungeSongs::keepers)) if (auto * c = w->content())
                                    std::cout << "KEEPERS test: " << what << (c->getBrowser().runJavascript(js) ? "" : " (FAILED)") << std::endl;
                            };
                            Timer::callAfterDelay(18000, [run] {
                                // never really share into 305Keepers' own room from a test
                                run("(function(){const of=window.fetch;window.fetch=function(u,o){if(String(u).includes('broadcast.php'))return Promise.resolve(new Response('{}'));return of.apply(this,arguments);};})();", "blocked 305Keepers' own sharing");
                                // preview a song (click it in the list): should NOT call anything
                                run("renderSongs('AIR SUPPLY');document.querySelector('#list .row').click();", "previewed the first AIR SUPPLY song");
                            });
                            Timer::callAfterDelay(21000, [run] {
                                run("document.getElementById('pushBtn').click();", "pressed SHARE");
                            });
                            Timer::callAfterDelay(25000, [proc] {
                                const auto c = proc->getNowPlaying();
                                std::cout << "KEEPERS card now: \"" << c.title << "\" by " << c.by << ", for everyone: " << (c.openAll ? "yes" : "no") << ", link " << c.link << std::endl;
                            });
                        }
                        if (testLounge) {
                            auto * proc = sonoproc;
                            Timer::callAfterDelay(7000, [proc] {
                                std::cout << "LOUNGE room: \"" << proc->getCurrentJoinedGroup() << "\"" << std::endl;
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor()))
                                    LoungeSongs::open(*proc, ed->songCalledHere());
                                std::cout << "LOUNGE window " << (LoungeSongs::window() ? "open" : "MISSING") << std::endl;
                            });
                            Timer::callAfterDelay(17000, [] {
                                // like clicking "867-5309 - Tommy tutone" on the page (a new-tab link)
                                if (auto & w = LoungeSongs::window()) if (auto * c = w->content())
                                    c->getBrowser().newWindowAttemptingToLoad("https://ricksepulveda.com/sonobus/Frankie/pdfview.html?v=3&file=%2Fsonobus%2FFrankie%2FSongs%2F867-5309%2520-%2520Tommy%2520tutone.pdf");
                            });
                            Timer::callAfterDelay(18500, [] {
                                // a tricky name: "Rock & roll high school"
                                if (auto & w = LoungeSongs::window()) if (auto * c = w->content())
                                    c->getBrowser().newWindowAttemptingToLoad("https://ricksepulveda.com/sonobus/Frankie/pdfview.html?v=3&file=%2Fsonobus%2FFrankie%2FSongs%2FRock%2520%26%2520roll%2520high%2520school.pdf");
                            });
                            Timer::callAfterDelay(19000, [] {
                                // like clicking a YouTube link: opens in the web browser, calls nothing
                                if (auto & w = LoungeSongs::window()) if (auto * c = w->content())
                                    c->getBrowser().newWindowAttemptingToLoad("https://www.youtube.com/results?search_query=1979");
                            });
                            Timer::callAfterDelay(24000, [proc] {
                                const auto c = proc->getNowPlaying();
                                std::cout << "LOUNGE card now: \"" << c.title << "\" by " << c.by << ", for everyone: " << (c.openAll ? "yes" : "no") << ", link " << c.link << std::endl;
                            });
                        }
                        if (testSongSites.isNotEmpty()) {
                            for (auto n : { "lounge", "Lounge", "LOUNGE", "The Lounge", "the lounge", "THE LOUNGE", " The Lounge ", "Lounge 2", "Rick's Lounge", "thelounge", "jam", "" })
                                std::cout << "SITES name \"" << n << "\": " << (isLoungeSession(n) ? "Lounge Songs works" : "greyed out") << std::endl;
                            auto * proc = sonoproc;
                            const File dir(testSongSites.upToFirstOccurrenceOf("|", false, false));
                            const String theme = testSongSites.fromFirstOccurrenceOf("|", false, false);
                            dir.createDirectory();
                            auto snap = [] (Component * c, const File & png) {
                                if (c == nullptr) { std::cout << "SITES missing " << png.getFileName() << std::endl; return; }
                                Image img = c->createComponentSnapshot(c->getLocalBounds(), true, 1.0f);
                                png.deleteFile();
                                FileOutputStream out(png);
                                PNGImageFormat fmt;
                                std::cout << "SITES " << png.getFileName() << ((out.openedOk() && fmt.writeImageToStream(img, out)) ? " saved" : " FAILED") << std::endl;
                            };
                            Timer::callAfterDelay(4000, [proc, theme] {
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                    if (theme.isNotEmpty()) { proc->setThemeId(theme); ed->applyTheme(); }
                                    ed->twTestShowSongPanel();
                                }
                            });
                            Timer::callAfterDelay(6400, [proc] { std::cout << "SITES session: \"" << proc->getCurrentJoinedGroup() << "\"" << std::endl; });
                            Timer::callAfterDelay(6500, [dir, snap] {
                                auto & desk = Desktop::getInstance();
                                for (int i = desk.getNumComponents(); --i >= 0;)
                                    if (auto * cb = dynamic_cast<CallOutBox*>(desk.getComponent(i))) {
                                        snap(cb, dir.getChildFile("song-window.png"));
                                        for (auto * ch : cb->getChildren())
                                            if (auto * sp = dynamic_cast<SongPanel*>(ch)) {
                                                std::cout << "SITES (TW165: the sites menu is now Browse this Songlist)" << std::endl;
                                                for (auto & site : songSites())
                                                    std::cout << "SITES " << site.first << ": " << (sp->siteAllowed(site.first) ? "works" : "greyed out") << std::endl;
                                            }
                                        break;
                                    }
                            });
                            Timer::callAfterDelay(8000, [dir, snap] {
                                auto & desk = Desktop::getInstance();
                                snap(desk.getComponent(desk.getNumComponents() - 1), dir.getChildFile("sites-menu.png"));
                                std::cout << "SITES top window: " << desk.getComponent(desk.getNumComponents() - 1)->getName() << std::endl;
                                PopupMenu::dismissAllActiveMenus();
                            });
                            Timer::callAfterDelay(9500, [] { JUCEApplication::quit(); });
                        }
                        if (testMet) {
                            auto * proc = sonoproc;
                            auto setP = [proc] (const String & id, float v) {
                                if (auto * prm = proc->getValueTreeState().getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(v));
                            };
                            setP(SonobusAudioProcessor::paramMetTempo, 100.0f);
                            setP(SonobusAudioProcessor::paramSyncMetToHost, 1.0f);
                            setP(SonobusAudioProcessor::paramMetEnabled, 1.0f);
                            auto report = [proc] (const char * when) {
                                auto * t = proc->getValueTreeState().getRawParameterValue(SonobusAudioProcessor::paramMetTempo);
                                auto * e = proc->getValueTreeState().getRawParameterValue(SonobusAudioProcessor::paramMetEnabled);
                                std::cout << "MET " << when << ": tempo " << (t ? t->load() : -1.0f) << " BPM, metronome " << ((e && e->load() > 0.5f) ? "on" : "off")
                                          << ", sync to host " << (proc->getSyncMetToHost() ? "on" : "off") << std::endl;
                            };
                            Timer::callAfterDelay(2000, [report] { report("after 2 s"); });
                            Timer::callAfterDelay(12000, [report] { report("after 12 s"); });
                        }
                        if (testChartOpenQuit) {
                            auto * proc = sonoproc;
                            Timer::callAfterDelay(5000, [this, proc] {
                                proc->setSongCardShown(true);
                                std::cout << "CHART card opened: " << (proc->getSongCardShown() ? "open" : "closed") << ", saving and quitting" << std::endl;
                                if (mainWindow && mainWindow->pluginHolder) mainWindow->pluginHolder->savePluginState();
                                Timer::callAfterDelay(500, [] { JUCEApplication::quit(); });
                            });
                        }
                        if (testThemeHue != 0.0f) {
                            auto * proc = sonoproc;
                            const float deg = testThemeHue;
                            Timer::callAfterDelay(3000, [proc, deg] {
                                proc->setThemeHue(deg);
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->applyTheme();
                                std::cout << "THEMEHUE " << deg << " degrees" << std::endl;
                            });
                        }
                        if (testBgPicture.isNotEmpty()) {
                            auto * proc = sonoproc;
                            const String file = testBgPicture.upToFirstOccurrenceOf("|", false, false);
                            const StringArray bgParts = StringArray::fromTokens(testBgPicture, "|", "");
                            const float pct = bgParts[1].getFloatValue();
                            const float sizePct = bgParts.size() > 2 ? bgParts[2].getFloatValue() : 100.0f;
                            const float blurPct = bgParts.size() > 3 ? bgParts[3].getFloatValue() : 0.0f;
                            Timer::callAfterDelay(3000, [proc, file, pct, sizePct, blurPct] {
                                proc->setBgPicture(file);
                                proc->setBgPictureOpacity(pct / 100.0f);
                                proc->setBgPictureSize(sizePct / 100.0f);
                                proc->setBgPictureBlur(blurPct / 100.0f);
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->applyTheme();
                                std::cout << "BGPICTURE " << file << " at " << pct << "%: " << (TwTheme::hasUserPicture() ? "showing" : "NOT loaded") << std::endl;
                            });
                        }
                        if (testWhosHerePic.isNotEmpty()) {   // TW234
                            auto * proc = sonoproc;
                            const File png (testWhosHerePic);
                            Timer::callAfterDelay(3000, [proc, png] {
                                AooServerConnectionInfo info;
                                SessionsView view (*proc, info);
                                Array<PeekClient::Result::Person> people;
                                auto add = [&people] (const char * n, const char * cc, const char * region, const char * inst, float ping) {
                                    PeekClient::Result::Person p; p.name = n; p.countryCode = cc; p.region = region; p.instrument = inst; p.pingMs = ping; people.add(p); };
                                add("Bob", "US", "Ohio", "eguitar", 24.0f);
                                add("Alice", "ca", "Ontario", "", 41.0f);
                                add("Hans", "DE", "Bavaria", "drums", 112.0f);
                                add("Maria", "AU", "New South Wales", "", 190.0f);
                                add("Sam", "GB", "", "bass", 87.0f);
                                add("Kim", "", "", "", -1.0f);
                                view.setSize(420, 400);
                                const Image img = view.twTestPeoplePicture(people, 360, 6 * 44);
                                png.deleteFile();
                                FileOutputStream out(png);
                                PNGImageFormat fmt;
                                std::cout << "WHOSHERE picture " << png.getFullPathName() << ((out.openedOk() && fmt.writeImageToStream(img, out)) ? " saved" : " FAILED") << std::endl;
                                // TW237: the Connect tab's own Who's here list
                                ConnectWhosHere cw (*proc, [] { return StringArray { "Test room" }; }, [] { return String(DEFAULT_SERVER_HOST); }, [] { return DEFAULT_SERVER_PORT; });
                                const Image img2 = cw.twTestPicture("Test room", people, 420, 420);
                                const File png2 = png.getSiblingFile(png.getFileNameWithoutExtension() + "-connect.png");
                                png2.deleteFile();
                                FileOutputStream out2(png2);
                                std::cout << "WHOSHERE Connect tab picture " << png2.getFullPathName() << ((out2.openedOk() && fmt.writeImageToStream(img2, out2)) ? " saved" : " FAILED") << std::endl;
                            });
                        }
                        if (testSendDelay.isNotEmpty()) {
                            auto * proc = sonoproc;
                            const File dir(testSendDelay.upToFirstOccurrenceOf("|", false, false));
                            dir.createDirectory();
                            const float ms = testSendDelay.fromFirstOccurrenceOf("|", false, false).getFloatValue();
                            auto snapAndLog = [proc, dir] (const String & when) {
                                for (int i = 0; i < proc->getNumberRemotePeers(); ++i) {
                                    SonobusAudioProcessor::LatencyInfo li; proc->getRemotePeerLatencyInfo(i, li);
                                    std::cout << "SENDDELAY [" << when << "] " << proc->getRemotePeerUserName(i) << ": send delay " << proc->getRemotePeerSendDelay(i)
                                              << ", up (no delay) " << (int) lrintf(li.outgoingMs) << ", up shown should be " << (int) lrintf(li.outgoingMs + proc->getRemotePeerSendDelay(i))
                                              << ", down " << (int) lrintf(li.incomingMs) << std::endl;
                                }
                                auto * ed = proc->getActiveEditor();
                                Component * c = ed != nullptr ? ed->getTopLevelComponent() : nullptr;
                                if (c == nullptr) { std::cout << "SENDDELAY no window" << std::endl; return; }
                                Image img = c->createComponentSnapshot(c->getLocalBounds(), true, 1.0f);
                                const File png = dir.getChildFile("senddelay-" + when + ".png");
                                png.deleteFile();
                                FileOutputStream out(png);
                                PNGImageFormat fmt;
                                std::cout << "SENDDELAY picture " << png.getFullPathName() << ((out.openedOk() && fmt.writeImageToStream(img, out)) ? " saved" : " FAILED") << std::endl;
                            };
                            Timer::callAfterDelay(18000, [snapAndLog] { snapAndLog("before"); });
                            Timer::callAfterDelay(20000, [proc, ms] {
                                for (int i = 0; i < proc->getNumberRemotePeers(); ++i) proc->setRemotePeerSendDelay(i, ms);
                                std::cout << "SENDDELAY set to " << ms << " ms for everyone" << std::endl;
                            });
                            Timer::callAfterDelay(24000, [snapAndLog] { snapAndLog("after"); });
                        }
                        if (testTabletSearch) {   // TW316: what starts a search now; prints TABLETTEST lines
                            Timer::callAfterDelay(5000, [] {
                                std::cout << "TABLETTEST 1: a song call with the tablet option on (should not search)" << std::endl;
                                TabletAdb::enabled() = true;
                                TabletAdb::newChart("https://www.ultimate-guitar.com/tab/test-tw316");
                                TabletAdb::refreshStatus();
                            });
                            Timer::callAfterDelay(25000, [] {
                                std::cout << "TABLETTEST 2: Find tablet while in a room" << std::endl;
                                TabletAdb::inRoom() = true;
                                TabletAdb::searchNow([] (const String & m) { std::cout << "TABLETTEST 2 answer: " << m << std::endl; });
                                TabletAdb::inRoom() = false;
                            });
                            Timer::callAfterDelay(30000, [] {
                                std::cout << "TABLETTEST 3: Find tablet, not in a room" << std::endl;
                                const uint32 t0 = Time::getMillisecondCounter();
                                TabletAdb::searchNow([t0] (const String & m) { std::cout << "TABLETTEST 3 answer after " << (Time::getMillisecondCounter() - t0) << " ms: " << m << std::endl; });
                            });
                        }
                        if (testAddList.isNotEmpty()) {   // TW315
                            auto * proc = sonoproc;
                            const auto steps = StringArray::fromTokens(testAddList, ";", "");
                            Timer::callAfterDelay(4000, [proc] { if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->twTestShowSongPanel(); });
                            for (int i = 0; i < steps.size(); ++i) {
                                const String step = steps[i];
                                Timer::callAfterDelay(7000 + i * 7000, [step] {
                                    if (!SongWindow::isOpen() || SongWindow::window()->panel() == nullptr) { std::cout << "ADDLIST no Call a Song window for " << step << std::endl; return; }
                                    auto * pnl = SongWindow::window()->panel();
                                    const String kind = step.upToFirstOccurrenceOf(":", false, false), rest = step.fromFirstOccurrenceOf(":", false, false);
                                    std::cout << "ADDLIST step " << step << std::endl;
                                    if (kind == "add" || kind == "paste") {
                                        const String link = rest.upToLastOccurrenceOf(":", false, false), ans = rest.fromLastOccurrenceOf(":", false, false);
                                        twSetEnv("TW_SONGLIST_ANSWER", ans.toRawUTF8(), 1);
                                        if (kind == "add") { twSetEnv("TW_CUSTOM_LINK", link.toRawUTF8(), 1); pnl->twTestCustom(); }
                                        else pnl->twTestPasteLink(link);
                                    }
                                    else if (kind == "menu") std::cout << "ADDLIST menu: " << pnl->twTestListMenu() << std::endl;
                                    else if (kind == "x") pnl->twTestRemoveAdded(rest.getIntValue());
                                    else if (kind == "popup") pnl->twTestListPopup(File(SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {})).getChildFile("addlist-menu.png").getFullPathName());
                                    else if (kind == "find") pnl->twTestFind(rest.upToFirstOccurrenceOf(":", false, false).getIntValue(), rest.fromFirstOccurrenceOf(":", false, false));
                                });
                            }
                        }
                        if (testListMenu) {   // TW314
                            auto * proc = sonoproc;
                            Timer::callAfterDelay(4000, [proc] {
                                proc->setSongSearchList(SongSearch::keepers305);
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->twTestShowSongPanel();
                                if (SongWindow::isOpen() && SongWindow::window()->panel()) std::cout << "LISTMENU " << SongWindow::window()->panel()->twTestListMenu() << std::endl;
                            });
                        }
                        if (testVoiceClose.isNotEmpty()) {   // TW312
                            twSetEnv("TW_VOICE_FIND_FILE", testVoiceClose.toRawUTF8(), 1);
                            Timer::callAfterDelay(4000, [] { ChartView::inApp() = true; ChartView::open("https://example.com/", "Close test"); });
                            Timer::callAfterDelay(7000, [] { std::cout << "CLOSETEST before: Chart window " << (ChartView::isOpen() ? "open" : "closed") << ", Call a song " << (SongWindow::isOpen() ? "open" : "closed") << std::endl; TwVoice::setFindListening(true); });
                            Timer::callAfterDelay(20000, [] { std::cout << "CLOSETEST after: Chart window " << (ChartView::isOpen() ? "open" : "closed") << ", Call a song " << (SongWindow::isOpen() ? "open" : "closed") << std::endl; });
                        }
                        if (testVoiceLang.isNotEmpty()) TwVoice::setLanguage(testVoiceLang);   // TW318
                        if (testVoiceChoice.isNotEmpty()) {   // TW311
                            auto * proc = sonoproc;
                            const String title = testVoiceChoice.upToFirstOccurrenceOf("|", false, false);
                            twSetEnv("TW_VOICE_FIND_FILE", testVoiceChoice.fromFirstOccurrenceOf("|", false, false).toRawUTF8(), 1);
                            Timer::callAfterDelay(4000, [proc, title] {
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->twTestShowSongPanel();
                                SongPanel::twTestVoiceUsed();   // (as if "find ..." had been said)
                                if (SongWindow::isOpen() && SongWindow::window()->panel()) SongWindow::window()->panel()->twTestFind(SongSearch::ultimateGuitar, title);
                            });
                        }
                        if (testDriveChart.isNotEmpty()) {   // TW310
                            const String link = testDriveChart.upToFirstOccurrenceOf("|", false, false);
                            const File dir(testDriveChart.fromFirstOccurrenceOf("|", false, false));
                            dir.createDirectory();
                            Timer::callAfterDelay(4000, [link] { ChartView::inApp() = true; ChartView::open(link, "Drive test"); });
                            for (int t : { 14000, 26000 }) Timer::callAfterDelay(t, [dir, t] {
                                if (ChartView::window() != nullptr)
                                    if (auto * c = ChartView::window()->content()) {
                                        const String f = dir.getChildFile("drive-" + String(t / 1000) + "s.png").getFullPathName();
                                        std::cout << "DRIVETEST picture " << (c->snapshot(f) ? f : String("could not be taken")) << std::endl;
                                        return;
                                    }
                                std::cout << "DRIVETEST no Chart window" << std::endl;
                            });
                        }
                        if (testStayOpen.isNotEmpty()) {   // TW307
                            auto * proc = sonoproc;
                            const bool stay = testStayOpen == "1";
                            auto report = [] (const String & when) {
                                const bool open = SongWindow::isOpen() && SongWindow::window()->panel() != nullptr;
                                std::cout << "STAYTEST " << when << ": window " << (open ? "open, box \"" + SongWindow::window()->panel()->twTestBox() + "\", Stay open ticked: " + String(SongWindow::window()->panel()->twTestStayShown() ? "yes" : "no") : String("closed")) << std::endl;
                            };
                            Timer::callAfterDelay(5000, [proc, stay, report] {
                                proc->setSongStayOpen(stay);
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->twTestShowSongPanel();
                                report("opened");
                            });
                            Timer::callAfterDelay(7000, [] { if (SongWindow::isOpen() && SongWindow::window()->panel()) SongWindow::window()->panel()->twTestTitleLink("Stay Test One", "https://example.com/stay-test-one.pdf"); });
                            Timer::callAfterDelay(9500, [report] { report("after calling song 1"); });
                            Timer::callAfterDelay(10000, [] { if (SongWindow::isOpen() && SongWindow::window()->panel()) SongWindow::window()->panel()->twTestTitleLink("Stay Test Two", "https://example.com/stay-test-two.pdf"); });
                            Timer::callAfterDelay(12500, [report, proc] { report("after calling song 2"); std::cout << "STAYTEST now playing: \"" << proc->getNowPlaying().title << "\"" << std::endl; });
                        }
                        if (testSongPics.isNotEmpty()) {   // TW307
                            auto * proc = sonoproc;
                            const File dir(testSongPics);
                            dir.createDirectory();
                            auto pic = [dir] (const String & name) {
                                if (! SongWindow::isOpen()) return;
                                auto & w = *SongWindow::window();
                                Image img = w.createComponentSnapshot(w.getLocalBounds(), true, 1.0f);
                                const File png = dir.getChildFile(name + ".png");
                                png.deleteFile();
                                FileOutputStream out(png);
                                PNGImageFormat fmt;
                                const bool ok = out.openedOk() && fmt.writeImageToStream(img, out);
                                std::cout << "SONGPIC " << name << ": window " << w.getBounds().toString() << " " << (ok ? "saved" : "FAILED") << std::endl;
                            };
                            Timer::callAfterDelay(5000, [proc] {
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->twTestShowSongPanel();
                                if (SongWindow::isOpen() && SongWindow::window()->panel()) SongWindow::window()->panel()->twTestMore(true);
                                if (auto * d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) std::cout << "SONGPIC screen usable " << d->userArea.toString() << std::endl;
                            });
                            Timer::callAfterDelay(7000, [pic] { pic("top"); });
                            Timer::callAfterDelay(7500, [] { if (SongWindow::isOpen()) if (auto * sc = dynamic_cast<SongScroller*>(SongWindow::window()->getContentComponent())) sc->twTestScroll(true); });
                            Timer::callAfterDelay(8500, [pic] { pic("bottom"); });
                        }
                        if (testVoiceFind.isNotEmpty()) {   // TW304
                            twSetEnv("TW_VOICE_FIND_FILE", testVoiceFind.toRawUTF8(), 1);
                            Timer::callAfterDelay(6000, [] { std::cout << "VOICEFIND test: listening on" << std::endl; TwVoice::setFindListening(true); });
                            for (int t = 2; t <= 24; t += 2)
                                Timer::callAfterDelay(6000 + t * 1000, [t] {
                                    const bool open = SongWindow::isOpen() && SongWindow::window()->panel() != nullptr;
                                    std::cout << "VOICEFIND " << t << " s: status \"" << TwVoice::findStatus() << "\", Call a song " << (open ? "open, box \"" + SongWindow::window()->panel()->twTestBox() + "\"" : String("closed")) << std::endl;
                                });
                        }
                        if (testVoice.isNotEmpty()) {   // TW304
                            auto * proc = sonoproc;
                            // "file|viewfile": the second recording is heard afterwards, while "view" is listened for (TW305)
                            if (testVoice.contains("|")) twSetEnv("TW_VOICE_FIND_FILE", testVoice.fromFirstOccurrenceOf("|", false, false).toRawUTF8(), 1);
                            if (testVoice.upToFirstOccurrenceOf("|", false, false) != "mic") twSetEnv("TW_VOICE_TEST_FILE", testVoice.upToFirstOccurrenceOf("|", false, false).toRawUTF8(), 1);   // ("mic": the real microphone)
                            auto panel = std::make_shared<std::unique_ptr<SongPanel>>();
                            auto muted = [proc] { auto * m = proc->getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute); return m != nullptr && m->getValue() > 0.5f; };
                            Timer::callAfterDelay(6000, [proc, panel, muted] {
                                if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor()))
                                    *panel = std::make_unique<SongPanel>(*proc, ed->songCalledHere());
                                if (*panel == nullptr) { std::cout << "VOICETEST no window" << std::endl; return; }
                                (*panel)->setSize(480, 600);
                                std::cout << "VOICETEST sending muted before: " << (muted() ? "yes" : "no") << std::endl;
                                (*panel)->twTestVoice();
                            });
                            for (int t = 2; t <= 40; t += 2)
                                Timer::callAfterDelay(6000 + t * 1000, [panel, muted, t] {
                                    if (*panel) std::cout << "VOICETEST " << t << " s: box \"" << (*panel)->twTestBox() << "\", status \"" << (*panel)->twTestStatus() << "\", sending muted: " << (muted() ? "yes" : "no") << std::endl;
                                });
                        }
                        if (testConnectPics.isNotEmpty()) {   // TW303
                            auto * proc = sonoproc;
                            const File dir(testConnectPics);
                            dir.createDirectory();
                            for (int t = 0; t < 3; ++t) {
                                Timer::callAfterDelay(3000 + t * 1500, [proc, dir, t] {
                                    auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor());
                                    if (ed == nullptr) { std::cout << "CONNECTPIC no window" << std::endl; return; }
                                    ed->twTestConnectTab(t);
                                    Timer::callAfterDelay(700, [proc, dir, t] {
                                        auto * e = proc->getActiveEditor();
                                        Component * c = e != nullptr ? e->getTopLevelComponent() : nullptr;
                                        if (c == nullptr) return;
                                        const File png = dir.getChildFile("connect-tab" + String(t) + ".png");
                                        Image img = c->createComponentSnapshot(c->getLocalBounds(), true, 1.0f);
                                        png.deleteFile();
                                        FileOutputStream out(png);
                                        PNGImageFormat fmt;
                                        std::cout << "CONNECTPIC " << png.getFullPathName() << ((out.openedOk() && fmt.writeImageToStream(img, out)) ? " saved" : " FAILED") << std::endl;
                                    });
                                });
                            }
                        }
                        if (testSnap.isNotEmpty()) {
                            auto * proc = sonoproc;
                            const File png(testSnap.upToFirstOccurrenceOf("|", false, false));
                            const int secs = jmax(1, testSnap.fromFirstOccurrenceOf("|", false, false).getIntValue());
                            Timer::callAfterDelay(secs * 1000, [proc, png] {
                                auto * ed = proc->getActiveEditor();
                                Component * c = ed != nullptr ? ed->getTopLevelComponent() : nullptr;
                                if (c == nullptr) { std::cout << "SNAP no window" << std::endl; return; }
                                Image img = c->createComponentSnapshot(c->getLocalBounds(), true, 1.0f);
                                png.deleteFile();
                                FileOutputStream out(png);
                                PNGImageFormat fmt;
                                std::cout << "SNAP " << png.getFullPathName() << ((out.openedOk() && fmt.writeImageToStream(img, out)) ? " saved" : " FAILED") << std::endl;
                            });
                        }
                        if (testThemeScreens.isNotEmpty()) {
                            auto * proc = sonoproc;
                            const File dir(testThemeScreens.upToFirstOccurrenceOf("|", false, false));
                            dir.createDirectory();
                            const StringArray ids = StringArray::fromTokens(testThemeScreens.fromFirstOccurrenceOf("|", false, false), ",", "");
                            auto savePic = [] (Component * c, const File & png) {
                                if (c == nullptr) { std::cout << "SCREEN missing " << png.getFileName() << std::endl; return; }
                                Image img = c->createComponentSnapshot(c->getLocalBounds(), true, 1.0f);
                                png.deleteFile();
                                FileOutputStream out(png);
                                PNGImageFormat fmt;
                                const bool ok = out.openedOk() && fmt.writeImageToStream(img, out);
                                std::cout << "SCREEN " << png.getFileName() << (ok ? " saved " : " FAILED ") << img.getWidth() << "x" << img.getHeight() << std::endl;
                            };
                            auto topCallout = [] () -> Component * {
                                auto & desk = Desktop::getInstance();
                                for (int i = desk.getNumComponents(); --i >= 0;)
                                    if (auto * cb = dynamic_cast<CallOutBox*>(desk.getComponent(i))) return cb;
                                return nullptr;
                            };
                            for (int k = 0; k < ids.size(); ++k) {
                                const String id = ids[k];
                                const int t0 = 6000 + k * 13000;
                                Timer::callAfterDelay(t0, [proc, id] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) { proc->setThemeId(id); ed->applyTheme(); }
                                });
                                Timer::callAfterDelay(t0 + 800, [proc, dir, id, savePic] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                        savePic(ed, dir.getChildFile("main-" + id + ".png"));
                                        ed->twTestShowSettings();
                                    }
                                });
                                Timer::callAfterDelay(t0 + 3000, [proc, dir, id, savePic] {
                                    // Settings opens inside the main window
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                        savePic(ed, dir.getChildFile("settings-" + id + ".png"));
                                        ed->twTestShowSettings(false);
                                    }
                                });
                                Timer::callAfterDelay(t0 + 3600, [proc] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->twTestShowConnect(true);
                                });
                                Timer::callAfterDelay(t0 + 4300, [proc, dir, id, savePic] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                        savePic(ed, dir.getChildFile("connect-" + id + ".png"));
                                        ed->twTestShowConnect(false);
                                    }
                                });
                                Timer::callAfterDelay(t0 + 4500, [proc] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) ed->twTestShowLeader();
                                });
                                Timer::callAfterDelay(t0 + 6500, [dir, id, savePic, topCallout] {
                                    auto * cb = topCallout();
                                    savePic(cb, dir.getChildFile("leader-" + id + ".png"));
                                    if (auto * box = dynamic_cast<CallOutBox*>(cb)) box->dismiss();
                                });
                                // Settings > OPTIONS tab
                                Timer::callAfterDelay(t0 + 7500, [proc] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                        ed->twTestShowSettings(true);
                                        std::function<void(Component*)> find = [&find] (Component * c) {
                                            if (auto * tc = dynamic_cast<TabbedComponent*>(c))
                                                if (tc->getTabNames().contains(TRANS("OPTIONS"))) tc->setCurrentTabIndex(tc->getTabNames().indexOf(TRANS("OPTIONS")));
                                            for (auto * ch : c->getChildren()) find(ch);
                                        };
                                        find(ed);
                                    }
                                });
                                Timer::callAfterDelay(t0 + 9000, [proc, dir, id, savePic] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                        savePic(ed, dir.getChildFile("options-" + id + ".png"));
                                        ed->twTestShowSettings(false);
                                        ed->twTestShowPanels(true);
                                    }
                                });
                                Timer::callAfterDelay(t0 + 11000, [proc, dir, id, savePic] {
                                    if (auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor())) {
                                        savePic(ed, dir.getChildFile("panels-" + id + ".png"));
                                        ed->twTestShowPanels(false);
                                    }
                                });
                            }
                        }
                        if (testThemes.isNotEmpty()) {
                            // switch through every theme (as Options > Theme does) and save a picture of the window
                            auto * proc = sonoproc;
                            const File dir(testThemes);
                            dir.createDirectory();
                            const String startId = proc->getThemeId();
                            for (int i = 0; i <= TwTheme::count(); ++i)
                                Timer::callAfterDelay(6000 + i * 1500, [proc, dir, i, startId] {
                                    auto * ed = dynamic_cast<SonobusAudioProcessorEditor*>(proc->getActiveEditor());
                                    if (ed == nullptr) { std::cout << "THEME no window" << std::endl; return; }
                                    if (i == TwTheme::count()) {   // back to how it was
                                        proc->setThemeId(startId); ed->applyTheme();
                                        std::cout << "THEME back to " << startId << std::endl;
                                        return;
                                    }
                                    const auto & th = TwTheme::themes()[i];
                                    proc->setThemeId(th.id);
                                    ed->applyTheme();
                                    auto & lnf = LookAndFeel::getDefaultLookAndFeel();
                                    const File png = dir.getChildFile(String("theme-") + th.id + ".png");
                                    Timer::callAfterDelay(700, [ed = Component::SafePointer<SonobusAudioProcessorEditor>(ed), png, id = String(th.id), &lnf] {
                                        if (ed == nullptr) return;
                                        Image img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
                                        png.deleteFile();
                                        FileOutputStream out(png);
                                        PNGImageFormat fmt;
                                        const bool ok = out.openedOk() && fmt.writeImageToStream(img, out);
                                        std::cout << "THEME " << id << " current=" << TwTheme::current().id
                                                  << " buttonOn=" << lnf.findColour(TextButton::buttonOnColourId).toDisplayString(true)
                                                  << " thumb=" << lnf.findColour(Slider::thumbColourId).toDisplayString(true)
                                                  << " picture " << (ok ? "saved " : "FAILED ") << img.getWidth() << "x" << img.getHeight() << std::endl;
                                    });
                                });
                        }
                        if (testRoomLimit >= 0) {
                            sonoproc->setRoomLimitSetting(testRoomLimit);
                            std::cout << "Room limit setting: " << sonoproc->getRoomLimitSetting() << std::endl;
                        }
                        if (testRoomLog) {
                            auto * proc = sonoproc;
                            for (int t : { 20, 30, 40 })
                                Timer::callAfterDelay(t * 1000, [proc, t] {
                                    std::cout << "[room " << t << " s] limit in use " << proc->getRoomLimitInUse() << ", held: " << proc->getRoomLimitHeld().joinIntoString(", ")
                                              << ", me held " << (int) proc->isRoomLimitSelfHeld() << " (place " << proc->getRoomLimitSelfPos() << ")";
                                    for (int i = 0; i < proc->getNumberRemotePeers(); ++i) {
                                        const String n = proc->getRemotePeerUserName(i);
                                        std::cout << "; " << n << " place " << proc->getRoomLimitWaitPos(n);
                                    }
                                    std::cout << std::endl;
                                });
                        }
                        if (testBufferMs >= 0.0f) {
                            // keep a fixed listening buffer for everyone (others reach this copy later)
                            auto * proc = sonoproc;
                            const float ms = testBufferMs;
                            twTestRepeat = std::make_unique<TwRepeat>();
                            twTestRepeat->f = [proc, ms] {
                                for (int i = 0; i < proc->getNumberRemotePeers(); ++i) {
                                    bool init = false;
                                    if (proc->getRemotePeerAutoresizeBufferMode(i, init) != SonobusAudioProcessor::AutoNetBufferModeOff)
                                        proc->setRemotePeerAutoresizeBufferMode(i, SonobusAudioProcessor::AutoNetBufferModeOff);
                                    if (std::abs(proc->getRemotePeerBufferTime(i) - ms) > 0.5f) proc->setRemotePeerBufferTime(i, ms);
                                }
                            };
                            twTestRepeat->startTimer(2000);
                        }

                        if (testJamulus) {
                            auto * proc = sonoproc;
                            const bool jamLat = testJamLat;
                            auto dump = [proc, jamLat](const char * when) {
                                auto selText = [](const SonobusAudioProcessor::JamSelection & sel) {
                                    return sel.mode == 0 ? String("default") : sel.mode == 1 ? sel.who : sel.mode == 3 ? "hub " + sel.who
                                         : sel.mode == 4 ? String("equal") : sel.mode == 5 ? String("virtual") : String("custom ") + String(sel.ms); };
                                std::cout << "[" << when << "] T " << proc->getJamulusModeTargetMs() << " ms (in use: " << selText(proc->getJamulusEffectiveSelection())
                                          << ", my vote: " << selText(proc->getJamulusSelection()) << ", hub: " << proc->getJamulusHub() << ")"
                                          << ", I hear myself after " << proc->getJamulusSelfMs() << " ms, my volunteer " << proc->getJamulusVolunteerMs()
                                          << ", others reduced by " << proc->getJamulusOthersReductionMs()
                                          << ", my need " << proc->getJamulusMyNeedMs() << ", shared with " << proc->getJamulusModeSharedCount()
                                          << ", monitor level " << proc->getValueTreeState().getRawParameterValue(SonobusAudioProcessor::paramDry)->load();
                                std::cout << ", I joined " << proc->getTwJoinMs();
                                SonoAudio::DelayParams d; proc->getInputMonitorDelayParams(0, d);
                                std::cout << ", monitor delay " << (d.enabled ? String(d.delayTimeMs, 1) + " ms" : String("off")) << std::endl;
                                if (jamLat) {
                                    for (auto & r : proc->getJamulusLatencies())
                                        std::cout << "   LAT " << (r.isMe ? String("You") : r.name) << (r.isHub ? " #" : "") << (r.inJam ? "" : " *")
                                                  << ": them->you " << String(r.themToYouMs, 1) << ", you->them " << String(r.youToThemMs, 1)
                                                  << ", to server " << String(r.serverMs, 1) << (r.serverEstimated ? "e" : "")
                                                  << ", you hear " << String(r.youHearMs, 1) << ", hears you " << String(r.hearYouMs, 1)
                                                  << ", send delay " << String(r.sendDelayMs, 1) << ", pad " << String(r.padMs, 1) << std::endl;
                                }
                                for (int i = 0; i < proc->getNumberRemotePeers(); ++i) {
                                    bool init = false;
                                    SonobusAudioProcessor::LatencyInfo li; proc->getRemotePeerLatencyInfo(i, li);
                                    std::cout << "   " << proc->getRemotePeerUserName(i) << ": buffer " << proc->getRemotePeerBufferTime(i)
                                              << " ms (auto mode " << (int) proc->getRemotePeerAutoresizeBufferMode(i, init) << "), send delay "
                                              << proc->getRemotePeerSendDelay(i) << " ms, in " << li.incomingMs << " ms, out " << li.outgoingMs << " ms, their jam need "
                                              << proc->getRemotePeerJamNeed(i) << ", joined " << String(proc->getRemotePeerJoinMs(i), 0) << std::endl;
                                }
                            };
                            Timer::callAfterDelay(15000, [proc, dump] {
                                dump("before");
                                String summary;
                                const bool ok = proc->startJamulusMode(summary);
                                std::cout << "Jamulus Mode " << (ok ? "ON" : "not started") << ": " << summary << std::endl;
                                dump("on");
                            });
                            const String choose = testJamChoose;
                            if (choose.isNotEmpty()) {
                                Timer::callAfterDelay(20000, [proc, choose] {
                                    const String kind = choose.upToFirstOccurrenceOf(":", false, false);
                                    const String val  = choose.fromFirstOccurrenceOf(":", false, false);
                                    if (kind == "custom")      proc->setJamulusSelection(SonobusAudioProcessor::JamSelCustom, {}, val.getFloatValue());
                                    else if (kind == "person") proc->setJamulusSelection(SonobusAudioProcessor::JamSelPerson, val, 0.0f);
                                    else if (kind == "hub")    proc->setJamulusSelection(SonobusAudioProcessor::JamSelHub, val, 0.0f);
                                    else if (kind == "equal")  proc->setJamulusSelection(SonobusAudioProcessor::JamSelEqual, {}, 0.0f);
                                    else if (kind == "virtual") proc->setJamulusSelection(SonobusAudioProcessor::JamSelVirtual, {}, 0.0f);
                                    else                       proc->setJamulusSelection(SonobusAudioProcessor::JamSelAuto, {}, 0.0f);
                                    std::cout << "chose: " << choose << std::endl;
                                });
                            }
                            if (testJamVolunteer > 0.0f) {
                                const float vol = testJamVolunteer;
                                Timer::callAfterDelay(20000, [proc, vol] {
                                    proc->setJamulusVolunteerMs(vol);
                                    std::cout << "volunteered " << vol << " ms" << std::endl;
                                });
                            }
                            Timer::callAfterDelay(27000, [dump] { dump("12 s later"); });
                            Timer::callAfterDelay(36000, [dump] { dump("21 s later"); });
                            Timer::callAfterDelay(45000, [proc, dump] {
                                proc->stopJamulusMode();
                                dump("off again");
                            });
                        }

                        if (testRenameName.isNotEmpty()) {
                            Component::SafePointer<SonobusAudioProcessorEditor> safeed (sonoeditor);
                            const String nm = testRenameName;
                            // TW260: "first,second,..." renames again every 12 s (a second change in the same room)
                            const StringArray names = StringArray::fromTokens(nm, ",", "");
                            for (int i = 0; i < names.size(); ++i) {
                                const String one = names[i].trim();
                                const int gapMs = SystemStats::getEnvironmentVariable("TW_RENAME_GAP_MS", "12000").getIntValue();   // (test: how soon the next change comes)
                                Timer::callAfterDelay(8000 + i * gapMs, [safeed, one] {
                                    if (safeed) {
                                        const bool ok = safeed->changeNameInSession(one);
                                        std::cout << "test-rename to \"" << one << "\": " << (ok ? "started" : "not in a group") << std::endl;
                                    }
                                });
                            }
                        }

                        if (loadSetupFilename.isNotEmpty()) {
                            File setupfile = File::getCurrentWorkingDirectory().getChildFile(loadSetupFilename);
                            if (!setupfile.exists()) {
                                // try the default location
                                String recentsfolder = mainWindow->pluginHolder->getLastRecentsFolder();
                                if (recentsfolder.isNotEmpty()) {
                                    setupfile = File(recentsfolder).getChildFile(setupfile.getFileName());
                                }
                            }
                            if (setupfile.exists()) {
                                Thread::sleep(200); // just in case
                                const String nameBefore = sonoproc->getCurrentUsername();
                                const bool loadedOk = sonoeditor->loadSettingsFromFile(setupfile);
                                // test output: what the load changed (same code as Settings > "Copy setup from SonoBus...")
                                auto * dm = mainWindow->pluginHolder != nullptr ? &mainWindow->pluginHolder->deviceManager : nullptr;
                                std::cout << "Loaded setup " << setupfile.getFileName() << ": " << (loadedOk ? "ok" : "FAILED")
                                          << ", name " << nameBefore << " -> " << sonoproc->getCurrentUsername()
                                          << ", input groups " << sonoproc->getInputGroupCount()
                                          << ", audio device " << (dm && dm->getCurrentAudioDevice() ? dm->getCurrentAudioDevice()->getName() : String("none"))
                                          << ", buffer " << (dm && dm->getCurrentAudioDevice() ? dm->getCurrentAudioDevice()->getCurrentBufferSizeSamples() : 0) << std::endl;
                            }
                            else {
                                std::cerr << "Settings file does not exist: " << loadSetupFilename << std::endl;
                            }
                        }
                    }
                }
            }

#if JUCE_ANDROID && JUCE_OPENGL
            attachGL();
#endif


#if JUCE_ANDROID
            startTimer(500);
#endif
        }
        else {
            // headless mode

            pluginHolder.reset (createHeadlessPlugin());

            if (auto * sonoproc = dynamic_cast<SonobusAudioProcessor*>(pluginHolder->processor.get())) {

                // apply command line connection stuff

                if (loadSetupFilename.isNotEmpty()) {
                    File setupfile = File::getCurrentWorkingDirectory().getChildFile(loadSetupFilename);
                    if (!setupfile.exists()) {
                        // try the default location
                        String recentsfolder = pluginHolder->getLastRecentsFolder();
                        if (recentsfolder.isNotEmpty()) {
                            setupfile = File(recentsfolder).getChildFile(setupfile.getFileName());
                        }
                    }
                    if (setupfile.exists()) {
                        Thread::sleep(200); // just in case

                        if (loadSettingsFromFile(setupfile)) {
                            std::cerr << "Loaded Settings file: " << setupfile.getFullPathName() << std::endl;
                        }
                        else {
                            std::cerr << "Error loading settings file: " << setupfile.getFullPathName() << std::endl;
                        }
                    }
                    else {
                        std::cerr << "Settings file does not exist: " << loadSetupFilename << std::endl;
                    }
                }


                if (doInitialConnect) {
                    DBG("CONNECTING HEADLESS INITIAL");
                    sonoproc->connectToServer(cmdlineConnInfo.serverHost, cmdlineConnInfo.serverPort, cmdlineConnInfo.userName, cmdlineConnInfo.userPassword);

                    // HACK FOR NOW - todo add listener
                    Thread::sleep(500);

                    cmdlineConnInfo.timestamp = Time::getCurrentTime().toMilliseconds();
                    sonoproc->addRecentServerConnectionInfo(cmdlineConnInfo);

                    sonoproc->setWatchPublicGroups(false);

                    sonoproc->joinServerGroup(cmdlineConnInfo.groupName, cmdlineConnInfo.groupPassword, cmdlineConnInfo.groupIsPublic);
                }
            }

        }


#if JUCE_MAC
        disableAppNap();
#endif

    }


    bool loadSettingsFromFile(const File & file)
    {
        SonobusAudioProcessor * processor = nullptr;
        AudioDeviceManager * deviceManager = nullptr;
        StandalonePluginHolder * plugHolder = nullptr;

        if (mainWindow != nullptr && mainWindow->pluginHolder != nullptr) {
            processor = dynamic_cast<SonobusAudioProcessor*>(mainWindow->pluginHolder->processor.get());
            deviceManager = &mainWindow->getDeviceManager();
            plugHolder = mainWindow->pluginHolder.get();
        }
        else if (pluginHolder != nullptr) {
            processor = dynamic_cast<SonobusAudioProcessor*>(pluginHolder->processor.get());
            deviceManager = &pluginHolder->deviceManager;
            plugHolder = pluginHolder.get();
        }

        if (processor == nullptr || deviceManager == nullptr) return false;

        bool retval = true;

        PropertiesFile::Options opts;
        PropertiesFile propfile = PropertiesFile(file, opts);

        if (!propfile.isValidFile()) {
            std::cerr << "Error while loading setup, could not read from the specified file!" << std::endl;

            return false;
        }

        MemoryBlock data;

        if (propfile.containsKey("filterStateXML")) {
            String filtxml = propfile.getValue ("filterStateXML");
            data.replaceWith(filtxml.toUTF8(), filtxml.getNumBytesAsUTF8());
            if (data.getSize() > 0) {
                processor->setStateInformationWithOptions (data.getData(), (int) data.getSize(), false, true, true);
            }
            else {
                DBG("Empty XML filterstate");
                retval = false;
            }
        }
        else {
            if (data.fromBase64Encoding (propfile.getValue ("filterState")) && data.getSize() > 0) {
                processor->setStateInformationWithOptions (data.getData(), (int) data.getSize(), false, true);
            } else {
                retval = false;
            }
        }

        auto savedAudioState = propfile.getXmlValue ("audioSetup");

        if (savedAudioState.get()) {
            std::unique_ptr<AudioDeviceManager::AudioDeviceSetup> prefSetupOptions;
            String preferredDefaultDeviceName;

            // now remove samplerate from saved state if necessary
            // as well as preferredSetupOptions

            if (!((bool)plugHolder->getShouldOverrideSampleRateValue().getValue())) {
                DBG("NOT OVERRIDING SAMPLERATE");
                if (savedAudioState && savedAudioState->hasAttribute("audioDeviceRate")) {
                    savedAudioState->removeAttribute("audioDeviceRate");
                }
                if (prefSetupOptions) {
                    prefSetupOptions->sampleRate = 0;
                }
            }



            auto totalInChannels  = processor->getMainBusNumInputChannels();
            auto totalOutChannels = processor->getMainBusNumOutputChannels();

            deviceManager->initialise (totalInChannels,
                                       totalOutChannels,
                                       savedAudioState.get(),
                                       true,
                                       preferredDefaultDeviceName,
                                       prefSetupOptions.get());
        }

        if (!retval) {
            std::cerr << "Error while loading setup, invalid setup!" << std::endl;
        }

        return retval;
    }


#ifdef TW_EXPIRES_AT_SECS
    TwTrial::Watch twTrialWatch;
#endif

    void timerCallback() override
    {
#if JUCE_ANDROID
        DBG("setting foreground service active");
        setAndroidForegroundServiceActive(true);
        stopTimer();
#endif
    }

    void shutdown() override
    {
        //DBG("shutdown");
        if (mainWindow.get() != nullptr) {
            mainWindow->pluginHolder->savePluginState();
            mainWindow->pluginHolder->saveAudioDeviceState();
        }

#if JUCE_ANDROID
        setAndroidForegroundServiceActive(false);
  #if JUCE_OPENGL
        detachGL();
  #endif
#endif

        mainWindow = nullptr;

        pluginHolder = nullptr;

        appProperties.saveIfNeeded();

    }
    
    void urlOpened(const URL & url) override {
        DBG("Url opened: " << url.toString(true));
        
        if (mainWindow.get() != nullptr) {
            
            if (auto * sonoproc = dynamic_cast<SonobusAudioProcessor*>(mainWindow->pluginHolder->processor.get())) {
                if (sonoproc->hasEditor()) {
                    if (auto * sonoeditor = dynamic_cast<SonobusAudioProcessorEditor*>(sonoproc->createEditorIfNeeded())) {
                        sonoeditor->handleURL(url.toString(true));
                        mainWindow->toFront(true);
                    }
                }
            }
        }        
    }
    
    void anotherInstanceStarted (const String& url) override    {
        
        DBG("Url handled from another instance: " << url);
        
        if (mainWindow.get() != nullptr) {
            
            if (auto * sonoproc = dynamic_cast<SonobusAudioProcessor*>(mainWindow->pluginHolder->processor.get())) {
                if (sonoproc->hasEditor()) {
                    if (auto * sonoeditor = dynamic_cast<SonobusAudioProcessorEditor*>(sonoproc->createEditorIfNeeded())) {
                        sonoeditor->handleURL(url);
                        mainWindow->toFront(true);
                    }
                }
            }
        }
    }
        
    void suspended() override
    {
        DBG("suspended");
        if (mainWindow.get() != nullptr) {
            mainWindow->pluginHolder->savePluginState();
            mainWindow->pluginHolder->saveAudioDeviceState();

            if (auto * sonoproc = dynamic_cast<SonobusAudioProcessor*>(mainWindow->pluginHolder->processor.get())) {
                if (sonoproc->getNumberRemotePeers() == 0 && !mainWindow->pluginHolder->isInterAppAudioConnected()) {
                    // shutdown audio engine
                    DBG("no connections shutting down audio");
                    mainWindow->getDeviceManager().closeAudioDevice();
                    sonoproc->setPlayHead (nullptr);
#if JUCE_ANDROID
                    setAndroidForegroundServiceActive(false);
#endif
                }
                else {
#if JUCE_ANDROID
                    setAndroidForegroundServiceActive(true);
#endif
                }
            }

        }

        appProperties.saveIfNeeded();

        auto props = appProperties.getUserSettings()->getAllProperties();
        for (auto & prop : props.getAllKeys()) {
            DBG("save state key: " << prop );
        }
        
        Desktop::getInstance().setScreenSaverEnabled(true);        
    }

    void setAndroidForegroundServiceActive(bool flag)
    {
    #if JUCE_ANDROID
        LocalRef<jobject> activity (getMainActivity());

        if (activity != nullptr) {
            getEnv()->CallVoidMethod(activity.get(), SonoBusActivity.setForegroundServiceActive, flag);
        }
    #endif
    }


    void resumed() override
    {
        Desktop::getInstance().setScreenSaverEnabled(false);
        
#if JUCE_STANDALONE_FILTER_WINDOW_USE_KIOSK_MODE
        Desktop::getInstance().setKioskModeComponent (nullptr, false);
        Desktop::getInstance().setKioskModeComponent (mainWindow.get(), false);
#endif

        if (auto * dev = mainWindow->getDeviceManager().getCurrentAudioDevice()) {
            if (!dev->isPlaying()) {
                DBG("dev not playing, restarting");
                mainWindow->getDeviceManager().restartLastAudioDevice();
            }
        }
        else {
            DBG("was not active: restarting");
            mainWindow->getDeviceManager().restartLastAudioDevice();
        }

#if JUCE_ANDROID
        setAndroidForegroundServiceActive(true);
#endif

    }
    
    //==============================================================================
    void systemRequestedQuit() override
    {
        DBG("Requested quit");
        if (mainWindow.get() != nullptr) {
            mainWindow->pluginHolder->savePluginState();
            mainWindow->pluginHolder->saveAudioDeviceState();
        }

        appProperties.saveIfNeeded();

        
        if (mainWindow.get() != nullptr) {
            if (auto * editor = mainWindow->getEditor()) {
                if (auto * sonoeditor = dynamic_cast<SonobusAudioProcessorEditor*>(editor)) {
                    if (!sonoeditor->requestedQuit()) {
                        // they'll handle it
                        return;
                    }
                }
            }
        }
        
        if (ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            Timer::callAfterDelay (100, []()
            {
                if (auto app = JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
        }
        else
        {
            quit();
        }
    }

    void memoryWarningReceived()  override
    {
        DBG("Memory warning");
    }

    void attachGL()
    {
        if (mainWindow) {
#if JUCE_OPENGL  && JUCE_ANDROID
            DBG("activating GL context");
            openGLContext.makeActive();
            DBG("OPEN GL attaching to " << (long) mainWindow.get());
            openGLContext.attachTo (*mainWindow);
#endif
        }
    }

    void detachGL()
    {

    #if JUCE_OPENGL && JUCE_ANDROID
        DBG("About to detach opengl context");
        if (openGLContext.isAttached()) {
            openGLContext.detach();
            DBG("About to deactivate opengl context");
            openGLContext.deactivateCurrentContext();
            DBG("done detach opengl context");
        }
    #endif
    }

protected:

#if JUCE_OPENGL
    OpenGLContext openGLContext;
#endif

    ApplicationProperties appProperties;
    std::unique_ptr<StandaloneFilterWindow> mainWindow;

    // used only in headless mode
    std::unique_ptr<StandalonePluginHolder> pluginHolder;

};

} // namespace juce

#if JucePlugin_Build_Standalone && JUCE_IOS

using namespace juce;

bool JUCE_CALLTYPE juce_isInterAppAudioConnected()
{
    if (auto holder = StandalonePluginHolder::getInstance())
        return holder->isInterAppAudioConnected();

    return false;
}

void JUCE_CALLTYPE juce_switchToHostApplication()
{
    if (auto holder = StandalonePluginHolder::getInstance())
        holder->switchToHostApplication();
}

#if JUCE_MODULE_AVAILABLE_juce_gui_basics
Image JUCE_CALLTYPE juce_getIAAHostIcon (int size)
{
    if (auto holder = StandalonePluginHolder::getInstance())
        return holder->getIAAHostIcon (size);

    return Image();
}
#endif
#endif

START_JUCE_APPLICATION (SonobusStandaloneFilterApp);

//#endif
