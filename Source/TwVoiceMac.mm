// SonobusTW (TW304): say a song's name - Apple's speech recognition from the Mac's default microphone.
// (This file is built without automatic memory management: every alloc has its release in finish().)

#import <Speech/Speech.h>
#import <AVFoundation/AVFoundation.h>
#include "TwVoice.h"

namespace TwVoice
{
    static SFSpeechRecognizer * recognizer = nil;
    static AVAudioEngine * engine = nil;
    static SFSpeechAudioBufferRecognitionRequest * request = nil;
    static SFSpeechRecognitionTask * task = nil;
    static SFSpeechURLRecognitionRequest * fileRequest = nil;   // (test copies)
    static int session = 0;          // each start() is a new session; late answers from an old one are ignored
    static bool active = false;
    static juce::String lastText;
    static juce::StringArray lastHints;
    static bool online = false;   // on-Mac recognition was refused (Dictation off): Apple's online recognition
    static std::function<void (const juce::String &, bool)> textCb;
    static std::function<void (const juce::String &)> endCb;

    // TW304 "find" listening (below): paused while the microphone button is in use
    static bool findWanted = false;
    static juce::uint32 viewUntil = 0;   // TW305: listening for "view" until then (0 = not)
    static bool viewOpen() { return viewUntil != 0 && (juce::int32) (viewUntil - juce::Time::getMillisecondCounter()) > 0; }
    static juce::uint32 choiceUntil = 0;   // TW311: listening for "third choice" ... until then (0 = not)
    static int choiceCount = 0;            // (how many songs the list offers)
    static bool choiceOpen() { return choiceUntil != 0 && (juce::int32) (choiceUntil - juce::Time::getMillisecondCounter()) > 0; }
    static bool wanted() { return findWanted || viewOpen() || choiceOpen(); }   // (the always-on listening is needed)
    static void findLetGo();
    static void findRestartSoon (int ms);

    bool available() { if (@available (macOS 10.15, *)) return true; return false; }   // (older Macs: no button)
    bool listening() { return active; }
    bool hearing() { return active && task != nil; }

    static void stopAudio()
    {
        if (engine != nil) {
            [engine stop];
            [[engine inputNode] removeTapOnBus: 0];
        }
        if (request != nil) [request endAudio];
    }

    static void letGo()
    {
        stopAudio();
        if (task != nil) { [task cancel]; [task release]; task = nil; }
        if (request != nil) { [request release]; request = nil; }
        if (fileRequest != nil) { [fileRequest release]; fileRequest = nil; }
        if (engine != nil) { [engine release]; engine = nil; }
        if (recognizer != nil) { [recognizer release]; recognizer = nil; }
    }

    // all done (or failed): everything let go, then onEnd
    static void finish (const juce::String & error)
    {
        if (! active) return;
        active = false;
        ++session;
        letGo();
        auto cb = endCb;
        textCb = nullptr; endCb = nullptr;
        std::cout << "VOICE " << (error.isEmpty() ? juce::String("finished: \"") + lastText + "\"" : "couldn't listen: " + error) << std::endl;
        if (cb) cb (error);
        if (wanted()) findRestartSoon (600);
    }

    // TW304: the microphone's sound for the recogniser: inputs 1 and 2 mixed into one channel (it expects one voice;
    // an interface like the MOTU M4 gives 8 - its inputs plus "loopback", the computer's own sound - which it can't use).
    // A private copy: what SonobusTW sends and plays is untouched.
    static void listenTo (AVAudioInputNode * input, AVAudioFormat * format, SFSpeechAudioBufferRecognitionRequest * req)
    {
        const AVAudioChannelCount used = juce::jmin ((AVAudioChannelCount) 2, format.channelCount);
        std::cout << "VOICE microphone: " << (int) format.channelCount << " channel(s) at " << (int) format.sampleRate << " Hz - listening to input"
                  << (used > 1 ? "s 1 and 2 mixed" : " 1") << std::endl;
        AVAudioFormat * mono = [[AVAudioFormat alloc] initStandardFormatWithSampleRate: format.sampleRate channels: 1];
        [input installTapOnBus: 0 bufferSize: 1024 format: format block: ^(AVAudioPCMBuffer * buffer, AVAudioTime *) {
            float * const * in = buffer.floatChannelData;
            const AVAudioFrameCount frames = buffer.frameLength;
            if (in == nullptr || frames == 0 || buffer.format.isInterleaved) { [req appendAudioPCMBuffer: buffer]; return; }
            AVAudioPCMBuffer * one = [[AVAudioPCMBuffer alloc] initWithPCMFormat: mono frameCapacity: frames];
            one.frameLength = frames;
            float * out = one.floatChannelData[0];
            const AVAudioChannelCount n = juce::jmin (used, buffer.format.channelCount);
            for (AVAudioFrameCount i = 0; i < frames; ++i) {
                float v = 0.0f;
                for (AVAudioChannelCount c = 0; c < n; ++c) v += in[c][i];
                out[i] = v;   // (summed, not averaged: a mic panned to one side keeps its full level)
            }
            [req appendAudioPCMBuffer: one];
            [one release];
        }];
        [mono release];   // (the block keeps it)
    }

    static void begin (const juce::StringArray & hints)
    {
        lastHints = hints;
        const int mine = session;
        recognizer = [[SFSpeechRecognizer alloc] init];   // (the Mac's language)
        if (recognizer == nil || ! [recognizer isAvailable]) { finish ("Speech recognition isn't available right now on this Mac."); return; }

        // test copies: a recording instead of the microphone (TW_VOICE_TEST_FILE, set by --test-voice)
        const juce::String testFile = juce::SystemStats::getEnvironmentVariable ("TW_VOICE_TEST_FILE", {});
        SFSpeechRecognitionRequest * any = nil;
        if (testFile.isNotEmpty()) {
            fileRequest = [[SFSpeechURLRecognitionRequest alloc] initWithURL: [NSURL fileURLWithPath: [NSString stringWithUTF8String: testFile.toRawUTF8()]]];
            any = fileRequest;
        }
        else {
            request = [[SFSpeechAudioBufferRecognitionRequest alloc] init];
            any = request;
        }
        any.shouldReportPartialResults = YES;
        if (@available (macOS 10.15, *))
            if (recognizer.supportsOnDeviceRecognition && ! online) any.requiresOnDeviceRecognition = YES;   // (stays on this Mac)
        if (hints.size() > 0) {
            NSMutableArray * words = [NSMutableArray array];
            for (int i = 0; i < juce::jmin (100, hints.size()); ++i)
                [words addObject: [NSString stringWithUTF8String: hints[i].toRawUTF8()]];
            any.contextualStrings = words;
        }

        if (request != nil) {
            engine = [[AVAudioEngine alloc] init];
            AVAudioInputNode * input = [engine inputNode];
            AVAudioFormat * format = [input outputFormatForBus: 0];
            if (format == nil || format.sampleRate <= 0 || format.channelCount == 0) { finish ("No microphone found (the Mac's sound input)."); return; }
            listenTo (input, format, request);
            [engine prepare];
            NSError * err = nil;
            if (! [engine startAndReturnError: &err]) {
                finish ("The microphone couldn't start" + (err != nil ? juce::String (": ") + [[err localizedDescription] UTF8String] : juce::String()) + ".");
                return;
            }
        }

        task = [[recognizer recognitionTaskWithRequest: any resultHandler: ^(SFSpeechRecognitionResult * result, NSError * error) {
            juce::String text;
            const bool last = (result != nil && result.isFinal) || error != nil;
            if (result != nil) text = [[[result bestTranscription] formattedString] UTF8String];
            juce::String problem;
            const bool dictationOff = error != nil && [[error domain] isEqualToString: @"kLSRErrorDomain"] && [error code] == 201 && text.isEmpty();
            if (error != nil) std::cout << "VOICE recognizer said: " << [[error domain] UTF8String] << " " << (int) [error code] << ": " << [[error localizedDescription] UTF8String] << std::endl;
            if (error != nil && text.isEmpty() && lastText.isEmpty())
                problem = "Nothing was heard - try again a little closer to the microphone. (Apple: " + juce::String ([[error localizedDescription] UTF8String]) + ")";
            if (dictationOff) problem = "Saying a song needs Dictation: turn it on in System Settings > Keyboard > Dictation.";
            juce::MessageManager::callAsync ([mine, text, last, problem, dictationOff] {
                if (mine != session || ! active) return;
                if (dictationOff && ! online) {   // on this Mac refused (Dictation off): once more with Apple's online recognition
                    std::cout << "VOICE on-Mac recognition needs Dictation on - trying Apple's online recognition" << std::endl;
                    online = true;
                    ++session;   // (the old attempt's last answers are ignored)
                    letGo();
                    begin (lastHints);
                    return;
                }
                if (text.isNotEmpty()) {
                    lastText = text;
                    if (textCb) textCb (text, last);
                }
                if (last) finish (problem);
            });
        }] retain];
        std::cout << "VOICE listening" << (any.requiresOnDeviceRecognition ? " (on this Mac)" : "") << (testFile.isNotEmpty() ? " to the test recording " + testFile : juce::String()) << std::endl;
    }

    void start (const juce::StringArray & hints,
                std::function<void (const juce::String &, bool)> onText,
                std::function<void (const juce::String &)> onEnd)
    {
        if (active) finish ({});
        if (wanted()) findLetGo();
        ++session;
        active = true;
        lastText.clear();
        textCb = std::move (onText);
        endCb = std::move (onEnd);
        const int mine = session;
        const juce::StringArray h (hints);
        [SFSpeechRecognizer requestAuthorization: ^(SFSpeechRecognizerAuthorizationStatus status) {
            juce::MessageManager::callAsync ([mine, status, h] {
                if (mine != session || ! active) return;
                if (status != SFSpeechRecognizerAuthorizationStatusAuthorized)
                    finish ("SonobusTW isn't allowed to use Speech Recognition. Turn it on in System Settings > Privacy & Security > Speech Recognition.");
                else begin (h);
            });
        }];
    }

    void stop()
    {
        if (! active) return;
        if (task == nil) { finish ("Speech Recognition has not been allowed yet - answer the macOS question, or turn it on in System Settings > Privacy & Security > Speech Recognition."); return; }   // (still asking for permission)
        stopAudio();   // the last words arrive as a final result, then finish()
        const int mine = session;
        juce::Timer::callAfterDelay (3000, [mine] { if (mine == session && active) finish ({}); });   // (in case no final result comes)
    }

    // ---- TW304: always listening for "find" + a song's name ----
    static int findGen = 0;
    static SFSpeechRecognizer * fRecognizer = nil;
    static AVAudioEngine * fEngine = nil;
    static SFSpeechAudioBufferRecognitionRequest * fRequest = nil;
    static SFSpeechURLRecognitionRequest * fFileRequest = nil;   // (test copies)
    static SFSpeechRecognitionTask * fTask = nil;
    static juce::String fStatus, fPending;
    static juce::uint32 fPendingMs = 0, fStartedMs = 0;
    static int fTestPlayed = 0;   // (test copies: how many recordings played)

    std::function<void (const juce::String &)> & onFind() { static std::function<void (const juce::String &)> f; return f; }
    std::function<juce::StringArray()> & findHints() { static std::function<juce::StringArray()> f; return f; }
    bool findListening() { return findWanted; }
    juce::String findStatus() { return fStatus; }

    static void findLetGo()
    {
        ++findGen;
        if (fEngine != nil) { [fEngine stop]; [[fEngine inputNode] removeTapOnBus: 0]; [fEngine release]; fEngine = nil; }
        if (fRequest != nil) { [fRequest endAudio]; [fRequest release]; fRequest = nil; }
        if (fFileRequest != nil) { [fFileRequest release]; fFileRequest = nil; }
        if (fTask != nil) { [fTask cancel]; [fTask release]; fTask = nil; }
        if (fRecognizer != nil) { [fRecognizer release]; fRecognizer = nil; }
        fPending.clear();
    }

    static void findBegin();

    static void findRestartSoon (int ms)
    {
        findLetGo();
        const int g = findGen;
        juce::Timer::callAfterDelay (ms, [g] { if (g == findGen && wanted() && ! active) findBegin(); });
    }

    // the song after the last "find" heard ("" = none yet)
    static juce::String songAfterFind (const juce::String & heard)
    {
        const juce::String low = heard.toLowerCase();
        int at = -1;
        for (int i = low.indexOf ("find"); i >= 0; i = low.indexOf (i + 1, "find")) {
            const bool startOk = i == 0 || ! juce::CharacterFunctions::isLetterOrDigit (low[i - 1]);
            const bool endOk = i + 4 >= low.length() || ! juce::CharacterFunctions::isLetterOrDigit (low[i + 4]);
            if (startOk && endOk) at = i;
        }
        if (at < 0) return {};
        return heard.substring (at + 4).trimCharactersAtStart (" ,.:;!?-").trimCharactersAtEnd (" .,!?").trim();
    }

    // TW305: "view" said on its own (a word: not "review", "interview")
    static bool saidView (const juce::String & heard)
    {
        const juce::String low = heard.toLowerCase();
        for (int i = low.indexOf ("view"); i >= 0; i = low.indexOf (i + 1, "view")) {
            const bool startOk = i == 0 || ! juce::CharacterFunctions::isLetterOrDigit (low[i - 1]);
            const bool endOk = i + 4 >= low.length() || ! juce::CharacterFunctions::isLetterOrDigit (low[i + 4]);
            if (startOk && endOk) return true;
        }
        return false;
    }

    // TW311: a choice said ("third choice", "number 3", "option three", "the third one", "3rd") -> 3; 0 = none.
    // Ordinals count on their own; plain numbers only after "number", "choice", "option" or "pick" (or said alone).
    static int saidChoice (const juce::String & heard)
    {
        static const char * ordinals[] = { "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth" };
        static const char * shortOrd[] = { "1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th", "9th", "10th" };
        static const char * numbers[]  = { "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten" };
        juce::StringArray w = juce::StringArray::fromTokens (heard.toLowerCase().replaceCharacters (".,!?:;-", "       "), " ", "");
        w.removeEmptyStrings();
        auto numberOf = [&] (const juce::String & t) -> int {
            for (int i = 0; i < 10; ++i) if (t == numbers[i] || t == juce::String (i + 1)) return i + 1;
            if (t == "won" || t == "to" || t == "too") return 0;   // (too easily misheard)
            return 0;
        };
        int found = 0;   // (the last one said counts)
        for (int k = 0; k < w.size(); ++k) {
            const juce::String t = w[k];
            for (int i = 0; i < 10; ++i) if (t == ordinals[i] || t == shortOrd[i]) found = i + 1;
            if (t == "number" || t == "choice" || t == "option" || t == "pick" || t == "#")
                if (k + 1 < w.size()) if (const int n = numberOf (w[k + 1])) found = n;
            if (w.size() == 1) if (const int n = numberOf (t)) found = n;   // just "three"
        }
        return found;
    }
    // TW312: "close chart" (or "close the chart", "close charts") said together
    static bool saidCloseChart (const juce::String & heard)
    {
        juce::StringArray w = juce::StringArray::fromTokens (heard.toLowerCase().replaceCharacters (".,!?:;-", "       "), " ", "");
        w.removeEmptyStrings();
        for (int k = 0; k + 1 < w.size(); ++k) {
            if (w[k] != "close") continue;
            const juce::String next = w[k + 1] == "the" && k + 2 < w.size() ? w[k + 2] : w[k + 1];
            if (next == "chart" || next == "charts") return true;
        }
        return false;
    }
    static int choicePending = 0;
    static juce::uint32 choicePendingMs = 0;
    static void choiceFire()
    {
        const int n = choicePending;
        choicePending = 0;
        if (n <= 0 || ! choiceOpen()) return;
        if (n > choiceCount) {
            std::cout << "VOICE heard choice " << n << " - the list has only " << choiceCount << ": ignored" << std::endl;
            findRestartSoon (300);   // (fresh: listening for another)
            return;
        }
        choiceUntil = 0;
        std::cout << "VOICE heard choice " << n << " of " << choiceCount << std::endl;
        findRestartSoon (400);
        if (auto & f = onChoice()) f (n);
    }

    static void viewFire()
    {
        viewUntil = 0;
        std::cout << "VOICE heard \"view\"" << std::endl;
        findRestartSoon (400);   // (find listening carries on; with it off, this stops - see FindTimer)
        if (auto & f = onView()) f();
    }

    static void findFire()
    {
        const juce::String song = fPending;
        fPending.clear();
        if (song.isEmpty()) return;
        juce::String title = song;
        bool andView = false;   // TW305: "find Mustang Sally ... view" in one go
        if (title.toLowerCase().endsWith (" view")) { title = title.dropLastCharacters (5).trim(); andView = title.isNotEmpty(); }
        std::cout << "VOICE heard \"find " << title << "\"" << (andView ? " then \"view\"" : "") << std::endl;
        findRestartSoon (400);   // (a fresh start: what was heard so far doesn't count again)
        if (auto & f = onFind()) f (title);
        if (andView) juce::Timer::callAfterDelay (600, [] { viewFire(); });
    }

    // checks now and then: a song after "find" and then a short pause = go; a fresh start before Apple's 1-minute limit
    struct FindTimer : public juce::Timer
    {
        void timerCallback() override
        {
            if (viewUntil != 0 && ! viewOpen()) { viewUntil = 0; std::cout << "VOICE \"view\" not heard in time" << std::endl; if (! findWanted) { findLetGo(); fStatus = "Off"; } }
            if (choiceUntil != 0 && ! choiceOpen()) { choiceUntil = 0; choicePending = 0; std::cout << "VOICE no choice heard in time" << std::endl; if (! wanted()) { findLetGo(); fStatus = findWanted ? fStatus : juce::String ("Off"); } }
            if (! wanted()) { stopTimer(); return; }
            const juce::uint32 t = juce::Time::getMillisecondCounter();
            if (choicePending > 0 && t - choicePendingMs > 900) { choiceFire(); return; }   // TW311 (a short pause: "third" isn't "thirty")
            if (fPending.isNotEmpty() && t - fPendingMs > 1500) { findFire(); return; }
            if (fTask != nil && fPending.isEmpty() && t - fStartedMs > 50000) findRestartSoon (100);
        }
    };
    static FindTimer & findTimer() { static FindTimer t; return t; }

    static void findBegin()
    {
        if (! wanted() || active) return;
        findLetGo();
        const int g = findGen;
        fStartedMs = juce::Time::getMillisecondCounter();
        fRecognizer = [[SFSpeechRecognizer alloc] init];
        if (fRecognizer == nil || ! [fRecognizer isAvailable]) {
            fStatus = "Speech recognition isn't available right now - trying again soon.";
            findRestartSoon (10000);
            return;
        }
        const juce::String testFile = juce::SystemStats::getEnvironmentVariable ("TW_VOICE_FIND_FILE", {});
        SFSpeechRecognitionRequest * any = nil;
        if (testFile.isNotEmpty()) {
            const juce::StringArray files = juce::StringArray::fromTokens (testFile, "|", "");   // (one per start)
            if (fTestPlayed >= files.size()) { fStatus = "Test recording heard."; return; }
            const juce::String file = files[fTestPlayed++];
            std::cout << "VOICE test recording: " << file << std::endl;
            fFileRequest = [[SFSpeechURLRecognitionRequest alloc] initWithURL: [NSURL fileURLWithPath: [NSString stringWithUTF8String: file.toRawUTF8()]]];
            any = fFileRequest;
        }
        else {
            fRequest = [[SFSpeechAudioBufferRecognitionRequest alloc] init];
            any = fRequest;
        }
        any.shouldReportPartialResults = YES;
        if (@available (macOS 10.15, *))
            if (fRecognizer.supportsOnDeviceRecognition && ! online) any.requiresOnDeviceRecognition = YES;
        NSMutableArray * words = [NSMutableArray arrayWithObject: @"find"];
        const juce::StringArray hints = findHints() ? findHints()() : juce::StringArray();
        for (int i = 0; i < juce::jmin (100, hints.size()); ++i)
            [words addObject: [NSString stringWithUTF8String: ("find " + hints[i]).toRawUTF8()]];
        any.contextualStrings = words;

        if (fRequest != nil) {
            fEngine = [[AVAudioEngine alloc] init];
            AVAudioInputNode * input = [fEngine inputNode];
            AVAudioFormat * format = [input outputFormatForBus: 0];
            if (format == nil || format.sampleRate <= 0 || format.channelCount == 0) { fStatus = "No microphone found - trying again soon."; findRestartSoon (10000); return; }
            listenTo (input, format, fRequest);
            [fEngine prepare];
            NSError * err = nil;
            if (! [fEngine startAndReturnError: &err]) { fStatus = "The microphone couldn't start - trying again soon."; findRestartSoon (10000); return; }
        }

        fTask = [[fRecognizer recognitionTaskWithRequest: any resultHandler: ^(SFSpeechRecognitionResult * result, NSError * error) {
            juce::String text;
            if (result != nil) text = [[[result bestTranscription] formattedString] UTF8String];
            const bool last = (result != nil && result.isFinal) || error != nil;
            const bool dictationOff = error != nil && [[error domain] isEqualToString: @"kLSRErrorDomain"] && [error code] == 201;
            juce::MessageManager::callAsync ([g, text, last, dictationOff] {
                if (g != findGen || ! wanted()) return;
                if (findWanted && saidCloseChart (text)) {   // TW312
                    std::cout << "VOICE heard \"close chart\"" << std::endl;
                    findRestartSoon (400);
                    if (auto & f = onCloseChart()) f();
                    return;
                }
                if (viewOpen() && saidView (text)) { viewFire(); return; }   // TW305
                if (choiceOpen()) {   // TW311
                    const int n = saidChoice (text);
                    if (n > 0 && n != choicePending) { choicePending = n; choicePendingMs = juce::Time::getMillisecondCounter(); }
                    if (last && choicePending > 0) { choiceFire(); return; }
                }
                const juce::String song = findWanted ? songAfterFind (text) : juce::String();
                if (song.isNotEmpty() && song != fPending) { fPending = song; fPendingMs = juce::Time::getMillisecondCounter(); }
                if (! last) return;
                if (fPending.isNotEmpty()) { findFire(); return; }
                if (dictationOff && ! online) { online = true; fTestPlayed = juce::jmax (0, fTestPlayed - 1); findRestartSoon (100); return; }
                // ended (a pause, or an error): start again - slower if it keeps ending at once
                const bool quick = juce::Time::getMillisecondCounter() - fStartedMs < 3000;
                findRestartSoon (quick ? 5000 : 300);
            });
        }] retain];
        fStatus = juce::String (findWanted ? "Listening for \"find\"" : choiceOpen() ? "Listening for a choice" : "Listening for \"view\"") + (viewOpen() && findWanted ? " and \"view\"" : "") + (choiceOpen() && findWanted ? " and a choice" : "")
                + (online ? " (Apple's online recognition)" : " (on this Mac)");
        std::cout << "VOICE " << fStatus << (testFile.isNotEmpty() ? " - test recording " + testFile : juce::String()) << std::endl;
    }

    void setFindListening (bool on)
    {
        if (on == findWanted) return;
        findWanted = on;
        if (! on) { viewUntil = 0; findLetGo(); findTimer().stopTimer(); fStatus = "Off"; std::cout << "VOICE find listening off" << std::endl; return; }
        fStatus = "Starting...";
        findTimer().startTimer (200);
        [SFSpeechRecognizer requestAuthorization: ^(SFSpeechRecognizerAuthorizationStatus status) {
            juce::MessageManager::callAsync ([status] {
                if (! findWanted) return;
                if (status != SFSpeechRecognizerAuthorizationStatusAuthorized) {
                    fStatus = "SonobusTW isn't allowed to use Speech Recognition (System Settings > Privacy & Security > Speech Recognition).";
                    std::cout << "VOICE find: " << fStatus << std::endl;
                    return;
                }
                if (! active) findBegin();
            });
        }];
    }

    std::function<void()> & onView() { static std::function<void()> f; return f; }

    void listenForView (int seconds)
    {
        viewUntil = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (1, seconds) * 1000;
        if (viewUntil == 0) viewUntil = 1;
        std::cout << "VOICE listening for \"view\" for " << seconds << " s" << std::endl;
        findTimer().startTimer (200);
        if (findWanted) return;   // (already listening: "view" is looked for too)
        [SFSpeechRecognizer requestAuthorization: ^(SFSpeechRecognizerAuthorizationStatus status) {
            juce::MessageManager::callAsync ([status] {
                if (status == SFSpeechRecognizerAuthorizationStatusAuthorized && viewOpen() && ! active) findRestartSoon (300);
            });
        }];
    }

    std::function<void (int)> & onChoice() { static std::function<void (int)> f; return f; }

    void listenForChoice (int count, int seconds)
    {
        choiceCount = juce::jlimit (0, 10, count);
        if (choiceCount <= 0) return;
        choicePending = 0;
        choiceUntil = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (1, seconds) * 1000;
        if (choiceUntil == 0) choiceUntil = 1;
        std::cout << "VOICE listening for a choice (1-" << choiceCount << ") for " << seconds << " s" << std::endl;
        findTimer().startTimer (200);
        if (findWanted && ! active) { findRestartSoon (300); return; }   // (fresh: what was said before doesn't count)
        [SFSpeechRecognizer requestAuthorization: ^(SFSpeechRecognizerAuthorizationStatus status) {
            juce::MessageManager::callAsync ([status] {
                if (status == SFSpeechRecognizerAuthorizationStatusAuthorized && choiceOpen() && ! active) findRestartSoon (300);
            });
        }];
    }

    void stopChoice()
    {
        if (choiceUntil == 0) return;
        choiceUntil = 0; choicePending = 0;
        std::cout << "VOICE choice listening ended (the list closed)" << std::endl;
    }

    std::function<void()> & onCloseChart() { static std::function<void()> f; return f; }
}
