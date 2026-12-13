// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2021 Jesse Chappell

#include "OptionsView.h"
#include "TWTheme.h"
#include "TWVersion.h"  // SonobusTW build version

#if JUCE_ANDROID
#include "juce_core/native/juce_BasicNativeHeaders.h"
#include "juce_core/juce_core.h"
#include "juce_core/native/juce_JNIHelpers_android.h"
#endif

using namespace SonoAudio;

class SonobusOptionsTabbedComponent : public TabbedComponent
{
public:
    SonobusOptionsTabbedComponent(TabbedButtonBar::Orientation orientation, OptionsView & editor_) : TabbedComponent(orientation), editor(editor_) {

    }

    void currentTabChanged (int newCurrentTabIndex, const String& newCurrentTabName) override {

        editor.optionsTabChanged(newCurrentTabIndex);
    }

protected:
    OptionsView & editor;

};


enum {
    nameTextColourId = 0x1002830,
    selectedColourId = 0x1002840,
    separatorColourId = 0x1002850,
};


void OptionsView::initializeLanguages()
{
    // TODO smarter way of figuring out what languages are available
    languages.add(TRANS("System Default Language")); languagesNative.add(""); codes.add("");

    languages.add(TRANS("English")); languagesNative.add("English"); codes.add("en");
    languages.add(TRANS("Spanish")); languagesNative.add(CharPointer_UTF8 ("espa\xc3\xb1ol")); codes.add("es");
    languages.add(TRANS("French"));  languagesNative.add(CharPointer_UTF8 ("fran\xc3\xa7""ais")); codes.add("fr");
    languages.add(TRANS("Italian"));  languagesNative.add("italiano"); codes.add("it");
    languages.add(TRANS("German"));  languagesNative.add("Deutsch"); codes.add("de");
    languages.add(TRANS("Portuguese (Portugal)"));  languagesNative.add(CharPointer_UTF8 ("Portugu\xc3\xaas (Portugal)")); codes.add("pt-pt");
    languages.add(TRANS("Portuguese (Brazil)"));  languagesNative.add(CharPointer_UTF8 ("Portugu\xc3\xaas (Brasil)")); codes.add("pt-br");
    languages.add(TRANS("Dutch"));  languagesNative.add("Nederlands"); codes.add("nl");

    if (processor.getUseUniversalFont()) {
        languages.add(TRANS("Japanese")); languagesNative.add(CharPointer_UTF8 ("\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e")); codes.add("ja");
    } else {
        languages.add(TRANS("Japanese")); languagesNative.add("Japanese"); codes.add("ja"); // TODO fix and use above when we have a font that can display this all the time
    }

    if (processor.getUseUniversalFont()) {
        languages.add(TRANS("Korean")); languagesNative.add(juce::CharPointer_UTF8 ("\xed\x95\x9c\xea\xb5\xad\xec\x9d\xb8")); codes.add("ko");
    } else {
        languages.add(TRANS("Korean")); languagesNative.add("Korean"); codes.add("ko");
    }

    if (processor.getUseUniversalFont()) {
        languages.add(TRANS("Chinese (Simplified)")); languagesNative.add(CharPointer_UTF8 ("\xe4\xb8\xad\xe6\x96\x87\xef\xbc\x88\xe7\xae\x80\xe4\xbd\x93\xef\xbc\x89")); codes.add("zh-hans");
    }
    else {
        languages.add(TRANS("Chinese (Simplified)")); languagesNative.add("Chinese (Simplified)"); codes.add("zh-hans");
    }
    //languages.add(TRANS("Chinese (Traditional)")); languagesNative.add(CharPointer_UTF8 ("\xe4\xb8\xad\xe6\x96\x87\xef\xbc\x88\xe7\xb9\x81\xe9\xab\x94\xef\xbc\x89")); codes.add("zh-hant");

    languages.add(TRANS("Russian"));  languagesNative.add(juce::CharPointer_UTF8 ("p\xd1\x83\xd1\x81\xd1\x81\xd0\xba\xd0\xb8\xd0\xb9")); codes.add("ru");


    // TODO - parse any user files with localized_%s.txt in our settings folder and add as options if not existing already

}


OptionsView::OptionsView(SonobusAudioProcessor& proc, std::function<AudioDeviceManager*()> getaudiodevicemanager)
: Component(), getAudioDeviceManager(getaudiodevicemanager), processor(proc), smallLNF(14), sonoSliderLNF(13)
{
    setColour (nameTextColourId, Colour::fromFloatRGBA(1.0f, 1.0f, 1.0f, 0.9f));
    setColour (selectedColourId, Colour::fromFloatRGBA(0.0f, 0.4f, 0.8f, 0.5f));
    setColour (separatorColourId, Colour::fromFloatRGBA(0.3f, 0.3f, 0.3f, 0.3f));

    sonoSliderLNF.textJustification = Justification::centredRight;
    sonoSliderLNF.sliderTextJustification = Justification::centredRight;

    initializeLanguages();

    mRecOptionsComponent = std::make_unique<Component>();
    mOptionsComponent = std::make_unique<Component>();

    mSettingsTab = std::make_unique<TabbedComponent>(TabbedButtonBar::Orientation::TabsAtTop);
    mSettingsTab->setTabBarDepth(36);
    mSettingsTab->setOutline(0);
    mSettingsTab->getTabbedButtonBar().setMinimumTabScaleFactor(0.1f);
    //mSettingsTab->addComponentListener(this);

    mBufferTimeSlider    = std::make_unique<Slider>(Slider::LinearBar,  Slider::TextBoxRight);
    mBufferTimeSlider->setName("time");
    mBufferTimeSlider->setTitle(TRANS("Default Jitter Buffer"));
    mBufferTimeSlider->setSliderSnapsToMousePosition(false);
    mBufferTimeSlider->setChangeNotificationOnlyOnRelease(true);
    mBufferTimeSlider->setDoubleClickReturnValue(true, 15.0);
    mBufferTimeSlider->setTextBoxIsEditable(true);
    mBufferTimeSlider->setScrollWheelEnabled(false);
    mBufferTimeSlider->setColour(Slider::trackColourId, Colour::fromFloatRGBA(0.1, 0.4, 0.6, 0.3));
    mBufferTimeSlider->setWantsKeyboardFocus(true);

    mBufferTimeSlider->setTooltip(TRANS("This controls controls the default jitter buffer size to start with. When using the Auto modes, it is recommended to keep the value at the minimum so it starts from the lowest possible value. Generally you will only want to set this higher if you are using a Manual mode default which is not recommended."));

    mBufferTimeAttachment     = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.getValueTreeState(), SonobusAudioProcessor::paramDefaultNetbufMs, *mBufferTimeSlider);

    mOptionsAutosizeDefaultChoice = std::make_unique<SonoChoiceButton>();
    mOptionsAutosizeDefaultChoice->addChoiceListener(this);
    mOptionsAutosizeDefaultChoice->addItem(TRANS("Manual"), SonobusAudioProcessor::AutoNetBufferModeOff);
    mOptionsAutosizeDefaultChoice->addItem(TRANS("Auto Up"), SonobusAudioProcessor::AutoNetBufferModeAutoIncreaseOnly);
    mOptionsAutosizeDefaultChoice->addItem(TRANS("Auto"), SonobusAudioProcessor::AutoNetBufferModeAutoFull);
    mOptionsAutosizeDefaultChoice->addItem(TRANS("Initial Auto"), SonobusAudioProcessor::AutoNetBufferModeInitAuto);

    mOptionsAutosizeDefaultChoice->setTooltip(TRANS("This controls how the jitter buffers are automatically adjusted based on network conditions. The Auto mode is the recommended choice as it will adjust the jitter buffers up or down based on current conditions. The Auto-Up will only make the buffers larger. The Initial Auto will do an initial adjustment from the smallest value and once it stabilizes will no longer change, even if network conditions worsen. Manual will let you set the jitter buffer manually, leaving it up to you to deal with if network conditions change, but can be useful with known users."));

    mOptionsFormatChoiceDefaultChoice = std::make_unique<SonoChoiceButton>();
    mOptionsFormatChoiceDefaultChoice->setTitle(TRANS("Default Send Quality:"));

    mOptionsFormatChoiceDefaultChoice->addChoiceListener(this);
    int numformats = processor.getNumberAudioCodecFormats();
    for (int i=0; i < numformats; ++i) {
        SonobusAudioProcessor::AudioCodecFormatInfo finfo;
        processor.getAudioCodeFormatInfo(i, finfo);
        auto name = finfo.name;
        if (finfo.codec == SonobusAudioProcessor::AudioCodecFormatCodec::CodecOpus && finfo.bitrate < 96000) {
            name += String(" (*)");
        }
        mOptionsFormatChoiceDefaultChoice->addItem(name, i+1);
    }
    mOptionsFormatChoiceDefaultChoice->addItem("(*) " + TRANS("not recommended"), -2, true, true);

    mOptionsFormatChoiceDefaultChoice->setTooltip(TRANS("The default send quality will be used when you first connect with someone. The values specified with a kbps/ch are Opus compressed audio and use less network bandwidth at the expense of a little latency. It is not recommended to use less than 96 kpbs/ch, as that will increase latency more. The PCM 16bit (and above) use uncompressed audio data and will use the most network bandwidth, but have the least latency and CPU load. If you are connecting with a known small group who all have network service that can support it, using PCM 16 bit is recommended for the lowest latency. Otherwise 96 kbps/ch is a good default."));


    mOptionsAutosizeStaticLabel = std::make_unique<Label>("", TRANS("Default Jitter Buffer"));
    configLabel(mOptionsAutosizeStaticLabel.get(), false);
    mOptionsAutosizeStaticLabel->setJustificationType(Justification::centredLeft);
    mOptionsAutosizeStaticLabel->setAccessible(false);

    mOptionsFormatChoiceStaticLabel = std::make_unique<Label>("", TRANS("Default Send Quality:"));
    configLabel(mOptionsFormatChoiceStaticLabel.get(), false);
    mOptionsFormatChoiceStaticLabel->setJustificationType(Justification::centredRight);


    mOptionsLanguageChoice = std::make_unique<SonoChoiceButton>();
    mOptionsLanguageChoice->setTitle(TRANS("Language"));
    mOptionsLanguageChoice->addChoiceListener(this);
    auto overridelang = processor.getLanguageOverrideCode();
    int langsel = -1;
    for (int i=0; i < languages.size(); ++i) {
        String itemname;
        if (languagesNative[i] != languages[i] && !languagesNative[i].isEmpty()) {
            itemname = languagesNative[i] + " - " + languages[i];
        }
        else {
            itemname = languages[i];
        }
        mOptionsLanguageChoice->addItem(itemname, i);
        if (overridelang == codes[i]) {
            langsel = i;
        }
    }

    if (langsel >= 0) {
        mOptionsLanguageChoice->setSelectedId(langsel);
    }

    // SonobusTW: Theme (colours of your own screen only)
    mOptionsThemeChoice = std::make_unique<SonoChoiceButton>();
    mOptionsThemeChoice->setTitle(TRANS("Theme"));
    mOptionsThemeChoice->setTooltip(TRANS("Colours for SonobusTW on your screen. Other players don't see your theme. Level meters keep green / yellow / red in every theme."));
    mOptionsThemeChoice->addChoiceListener(this);
    {   // TW258: Classic first, then the rest in alphabetical order (each keeps its own id, so nothing saved changes)
        Array<int> order;
        for (int i = 1; i < TwTheme::count(); ++i) order.add(i);
        std::sort(order.begin(), order.end(), [] (int a, int b) {
            return TRANS(TwTheme::themes()[a].name).compareNatural(TRANS(TwTheme::themes()[b].name)) < 0; });
        order.insert(0, 0);
        for (int i : order) {
            mOptionsThemeChoice->addItem(TRANS(TwTheme::themes()[i].name), i + 1);
            if (SystemStats::getEnvironmentVariable("TW_THEME_ORDER", {}).isNotEmpty()) std::cout << "THEMEMENU " << TwTheme::themes()[i].name << std::endl;
        }
    }
    mOptionsThemeChoice->setSelectedId(TwTheme::indexOf(processor.getThemeId()) + 1);
    mOptionsThemeLabel = std::make_unique<Label>("", TRANS("Theme:"));
    configLabel(mOptionsThemeLabel.get(), false);
    mOptionsThemeLabel->setJustificationType(Justification::centredRight);

    mOptionsLanguageLabel = std::make_unique<Label>("", TRANS("Language:"));
    configLabel(mOptionsLanguageLabel.get(), false);
    mOptionsLanguageLabel->setJustificationType(Justification::centredRight);


    mOptionsUnivFontButton = std::make_unique<ToggleButton>(TRANS("Use Universal Font"));
    mOptionsUnivFontButton->setTooltip(TRANS("Use font that always supports Chinese, Japanese, and Korean characters. Can cause slowdowns on some systems, so only use it if you need it."));
    mOptionsUnivFontButton->setToggleState(processor.getUseUniversalFont(), dontSendNotification);
    mOptionsUnivFontButton->addListener(this);


    //mOptionsHearLatencyButton = std::make_unique<ToggleButton>(TRANS("Make Latency Test Audible"));
    //mOptionsHearLatencyButton->addListener(this);
    //mHearLatencyTestAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramHearLatencyTest, *mOptionsHearLatencyButton);

    mOptionsMetRecordedButton = std::make_unique<ToggleButton>(TRANS("Metronome output recorded in full mix"));
    mOptionsMetRecordedButton->addListener(this);
    mMetRecordedAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (processor.getValueTreeState(), SonobusAudioProcessor::paramMetIsRecorded, *mOptionsMetRecordedButton);

    mOptionsRecFinishOpenButton = std::make_unique<ToggleButton>(TRANS("Open finished recording for playback"));
    mOptionsRecFinishOpenButton->addListener(this);


    mOptionsRecFilesStaticLabel = std::make_unique<Label>("", TRANS("Record feature creates the following files:"));
    configLabel(mOptionsRecFilesStaticLabel.get(), false);
    mOptionsRecFilesStaticLabel->setJustificationType(Justification::centredLeft);

    mOptionsRecMixButton = std::make_unique<ToggleButton>(TRANS("Full Mix"));
    mOptionsRecMixButton->addListener(this);

    mOptionsRecMixMinusButton = std::make_unique<ToggleButton>(TRANS("Full Mix without yourself"));
    mOptionsRecMixMinusButton->addListener(this);

    mOptionsRecSelfButton = std::make_unique<ToggleButton>(TRANS("Yourself"));
    mOptionsRecSelfButton->addListener(this);

    mOptionsRecOthersButton = std::make_unique<ToggleButton>(TRANS("Each Connected User"));
    mOptionsRecOthersButton->addListener(this);

    mOptionsRecSelfPostFxButton = std::make_unique<ToggleButton>(TRANS("Record yourself including input FX"));
    mOptionsRecSelfPostFxButton->addListener(this);

    mOptionsRecSelfSilenceMutedButton = std::make_unique<ToggleButton>(TRANS("Silence self recording when input is muted"));
    mOptionsRecSelfSilenceMutedButton->addListener(this);


    mRecFormatChoice = std::make_unique<SonoChoiceButton>();
    mRecFormatChoice->addChoiceListener(this);
    mRecFormatChoice->addItem(TRANS("FLAC"), SonobusAudioProcessor::FileFormatFLAC);
    mRecFormatChoice->addItem(TRANS("WAV"), SonobusAudioProcessor::FileFormatWAV);
    mRecFormatChoice->addItem(TRANS("OGG"), SonobusAudioProcessor::FileFormatOGG);

    mRecBitsChoice = std::make_unique<SonoChoiceButton>();
    mRecBitsChoice->addChoiceListener(this);
    mRecBitsChoice->addItem(TRANS("16 bit"), 16);
    mRecBitsChoice->addItem(TRANS("24 bit"), 24);


    mRecFormatStaticLabel = std::make_unique<Label>("", TRANS("Audio File Format:"));
    configLabel(mRecFormatStaticLabel.get(), false);
    mRecFormatStaticLabel->setJustificationType(Justification::centredRight);


    mRecLocationStaticLabel = std::make_unique<Label>("", TRANS("Record Location:"));
    configLabel(mRecLocationStaticLabel.get(), false);
    mRecLocationStaticLabel->setJustificationType(Justification::centredRight);

    mRecLocationButton = std::make_unique<TextButton>("fileloc");
    mRecLocationButton->setButtonText("");
    mRecLocationButton->setLookAndFeel(&smallLNF);
    mRecLocationButton->addListener(this);




    mOptionsUseSpecificUdpPortButton = std::make_unique<ToggleButton>(TRANS("Use Specific UDP Port"));
    mOptionsUseSpecificUdpPortButton->addListener(this);

    mOptionsDynamicResamplingButton = std::make_unique<ToggleButton>(TRANS("Use Drift Correction (NOT RECOMMENDED)"));
    mDynamicResamplingAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (processor.getValueTreeState(), SonobusAudioProcessor::paramDynamicResampling, *mOptionsDynamicResamplingButton);

    mOptionsAutoReconnectButton = std::make_unique<ToggleButton>(TRANS("Auto-Reconnect to Last Group"));
    mAutoReconnectAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (processor.getValueTreeState(), SonobusAudioProcessor::paramAutoReconnectLast, *mOptionsAutoReconnectButton);

    mOptionsOverrideSamplerateButton = std::make_unique<ToggleButton>(TRANS("Override Device Sample Rate"));
    mOptionsOverrideSamplerateButton->addListener(this);

    mOptionsShouldCheckForUpdateButton = std::make_unique<ToggleButton>(TRANS("Automatically check for updates"));
    mOptionsShouldCheckForUpdateButton->addListener(this);

    mOptionsSliderSnapToMouseButton = std::make_unique<ToggleButton>(TRANS("Sliders Snap to Clicked Position"));
    mOptionsSliderSnapToMouseButton->addListener(this);

    mOptionsDisableShortcutButton = std::make_unique<ToggleButton>(TRANS("Disable keyboard shortcuts"));
    mOptionsDisableShortcutButton->addListener(this);

#if JUCE_IOS
    if (JUCEApplicationBase::isStandaloneApp()) {
        mOptionsAllowBluetoothInput = std::make_unique<ToggleButton>(TRANS("Allow Bluetooth Input"));
        mOptionsAllowBluetoothInput->addListener(this);
    }
#endif

    mOptionsInputLimiterButton = std::make_unique<ToggleButton>(TRANS("Use Input FX Limiter"));
    mOptionsInputLimiterButton->addListener(this);

    // TW268: Big rooms
    mOptionsBigRoomButton = std::make_unique<ToggleButton>(TRANS("Big rooms: send compressed sound when more than 6 others are here"));
    mOptionsBigRoomButton->addListener(this);
    mOptionsBigRoomButton->setLookAndFeel(&smallLNF);
    mOptionsBigRoomButton->setTooltip(TRANS("Every player gets their own copy of your sound. Uncompressed sound (PCM) uses a lot of internet data, and with many people playing it can be more than your connection can carry, so the room bogs down. When ticked and more than 6 others are here, what you send to each player switches to compressed sound (128 kbps/ch: about a tenth of the data, a few milliseconds more delay from when you play to when they hear you), and goes back to what it was when the room gets smaller. A quality you pick yourself for someone is left alone. Others need to tick it too for what they send you."));

    mOptionsChangeAllFormatButton = std::make_unique<ToggleButton>(TRANS("Change all connected"));
    mOptionsChangeAllFormatButton->addListener(this);
    mOptionsChangeAllFormatButton->setLookAndFeel(&smallLNF);

    mOptionsUdpPortEditor = std::make_unique<TextEditor>("udp");
    mOptionsUdpPortEditor->addListener(this);
    mOptionsUdpPortEditor->setFont(Font(16 * SonoLookAndFeel::getFontScale()));
    mOptionsUdpPortEditor->setText(""); // 100.36.128.246:11000
    mOptionsUdpPortEditor->setKeyboardType(TextEditor::numericKeyboard);
    mOptionsUdpPortEditor->setInputRestrictions(5, "0123456789");

    configEditor(mOptionsUdpPortEditor.get());


    mOptionsDefaultLevelSlider     = std::make_unique<Slider>(Slider::LinearHorizontal,  Slider::TextBoxAbove);
    mOptionsDefaultLevelSlider->setName("uservol");
    mOptionsDefaultLevelSlider->setTitle(TRANS("Default User Level"));
    mOptionsDefaultLevelSlider->setSliderSnapsToMousePosition(processor.getSlidersSnapToMousePosition());
    mOptionsDefaultLevelSlider->setScrollWheelEnabled(false);
    configLevelSlider(mOptionsDefaultLevelSlider.get());
    mOptionsDefaultLevelSlider->setTextBoxStyle(Slider::TextBoxAbove, true, 80, 18);
    mOptionsDefaultLevelSlider->setTextBoxIsEditable(true);
    //mOptionsDefaultLevelSlider->setSliderStyle(Slider::SliderStyle::LinearBar);
    mOptionsDefaultLevelSlider->setWantsKeyboardFocus(true);

    mDefaultLevelAttachment =  std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.getValueTreeState(), SonobusAudioProcessor::paramDefaultPeerLevel, *mOptionsDefaultLevelSlider);


    mOptionsDefaultLevelSliderLabel = std::make_unique<Label>("", TRANS("Default User Level"));
    mOptionsDefaultLevelSliderLabel->setAccessible(false);
    configLabel(mOptionsDefaultLevelSliderLabel.get(), false);
    mOptionsDefaultLevelSliderLabel->setJustificationType(Justification::centredLeft);

    auto autodropname = TRANS("Auto Adjust Drop Threshold");
    mOptionsAutoDropThreshSlider = std::make_unique<Slider>(Slider::LinearBar,  Slider::TextBoxRight);
    mOptionsAutoDropThreshSlider->setTitle(autodropname);
    mOptionsAutoDropThreshSlider->setRange(1.0, 20.0, 0.1);
    mOptionsAutoDropThreshSlider->setSkewFactor(0.5);
    mOptionsAutoDropThreshSlider->setName("dropthresh");
    mOptionsAutoDropThreshSlider->setTextValueSuffix(" " + TRANS("sec"));
    mOptionsAutoDropThreshSlider->setSliderSnapsToMousePosition(false);
    mOptionsAutoDropThreshSlider->setChangeNotificationOnlyOnRelease(true);
    mOptionsAutoDropThreshSlider->setDoubleClickReturnValue(true, 2.0);
    mOptionsAutoDropThreshSlider->setTextBoxIsEditable(false);
    mOptionsAutoDropThreshSlider->setScrollWheelEnabled(false);
    mOptionsAutoDropThreshSlider->setColour(Slider::trackColourId, Colour::fromFloatRGBA(0.1, 0.4, 0.6, 0.3));
    mOptionsAutoDropThreshSlider->setWantsKeyboardFocus(true);

    mOptionsAutoDropThreshSlider->onValueChange = [this]() {
        auto thresh = 1.0 / jmax(1.0, mOptionsAutoDropThreshSlider->getValue());
        processor.setAutoresizeBufferDropRateThreshold(thresh);
    };

    mOptionsAutoDropThreshSlider->setTooltip(TRANS("This controls how sensitive the auto-jitter buffer adjustment is when there are audio dropouts. The jitter buffer size will be increased if there are any dropouts within the number of seconds specified here. When this value is smaller it will be less likely to increase the jitter buffer size automatically."));


    mOptionsAutoDropThreshLabel = std::make_unique<Label>("", autodropname);
    mOptionsAutoDropThreshLabel->setAccessible(false);
    configLabel(mOptionsAutoDropThreshLabel.get(), false);
    mOptionsAutoDropThreshLabel->setJustificationType(Justification::centredLeft);

    mOptionsSavePluginDefaultButton = std::make_unique<TextButton>("saveopt");
    mOptionsSavePluginDefaultButton->setButtonText(TRANS("Save as default plugin options"));
    mOptionsSavePluginDefaultButton->setLookAndFeel(&smallLNF);
    mOptionsSavePluginDefaultButton->addListener(this);

    mOptionsResetPluginDefaultButton = std::make_unique<TextButton>("resetopt");
    mOptionsResetPluginDefaultButton->setButtonText(TRANS("Reset default plugin options"));
    mOptionsResetPluginDefaultButton->setLookAndFeel(&smallLNF);
    mOptionsResetPluginDefaultButton->addListener(this);

    

    mVersionLabel = std::make_unique<Label>("", TRANS("Version: ") + String(SONOBUSTW_VERSION) + " (" + String(SONOBUSTW_COMMIT) + ")");
    configLabel(mVersionLabel.get(), true);
    mVersionLabel->setJustificationType(Justification::centredRight);

    // SonobusTW: copy the setup (audio devices, inputs, name, ...) from regular SonoBus
    mCopySonoBusSetupButton = std::make_unique<TextButton>("copysbsetup");
    mCopySonoBusSetupButton->setButtonText(TRANS("Copy setup from SonoBus..."));
    mCopySonoBusSetupButton->setTooltip(TRANS("Use the setup from the regular SonoBus on this computer: audio devices, inputs and effects, your name, recent groups and default settings. Regular SonoBus isn't changed. You'll be asked first."));
    mCopySonoBusSetupButton->setLookAndFeel(&smallLNF);
    mCopySonoBusSetupButton->addListener(this);

    addAndMakeVisible(mSettingsTab.get());

    mOptionsComponent->addAndMakeVisible(mOptionsAutosizeStaticLabel.get());
    mOptionsComponent->addAndMakeVisible(mBufferTimeSlider.get());
    mOptionsComponent->addAndMakeVisible(mOptionsAutosizeDefaultChoice.get());
    mOptionsComponent->addAndMakeVisible(mOptionsFormatChoiceDefaultChoice.get());
    mOptionsComponent->addAndMakeVisible(mOptionsFormatChoiceStaticLabel.get());
    //mOptionsComponent->addAndMakeVisible(mOptionsHearLatencyButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsUdpPortEditor.get());
    mOptionsComponent->addAndMakeVisible(mOptionsUseSpecificUdpPortButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsDynamicResamplingButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsAutoReconnectButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsInputLimiterButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsDefaultLevelSlider.get());
    mOptionsComponent->addAndMakeVisible(mOptionsDefaultLevelSliderLabel.get());
    mOptionsComponent->addAndMakeVisible(mOptionsChangeAllFormatButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsBigRoomButton.get());

    // TW270: the players whose chat you've hidden
    mHiddenChatLabel = std::make_unique<Label>("hiddenchat", TRANS("Hidden chat:"));
    mHiddenChatLabel->setJustificationType(Justification::centredLeft);
    mHiddenChatLabel->setFont(Font(14 * SonoLookAndFeel::getFontScale()));
    mHiddenChatLabel->setTooltip(TRANS("Players whose chat messages you've hidden (tick Hide chat in a player's options). Click a name's x to show their chat again."));
    mOptionsComponent->addAndMakeVisible(mHiddenChatLabel.get());
    struct HiddenList : public Component {
        OwnedArray<TextButton> * buttons = nullptr;
        void resized() override {
            if (buttons) for (int i = 0; i < buttons->size(); ++i) (*buttons)[i]->setBounds(0, i * 26, jmin(getWidth(), 260), 24);
        }
    };
    auto hl = std::make_unique<HiddenList>();
    hl->buttons = &mHiddenChatButtons;
    mHiddenChatList = std::move(hl);
    mOptionsComponent->addAndMakeVisible(mHiddenChatList.get());
    mOptionsComponent->addAndMakeVisible(mVersionLabel.get());
    if (JUCEApplicationBase::isStandaloneApp()) mOptionsComponent->addAndMakeVisible(mCopySonoBusSetupButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsLanguageChoice.get());
    mOptionsComponent->addAndMakeVisible(mOptionsThemeChoice.get());
    mOptionsComponent->addAndMakeVisible(mOptionsThemeLabel.get());

    // TW169: Theme color: turns the theme's colours around the colour wheel
    mThemeHueLabel = std::make_unique<Label>("", TRANS("Theme color:"));
    configLabel(mThemeHueLabel.get(), false);
    mThemeHueLabel->setJustificationType(Justification::centredRight);
    mThemeHueSlider = std::make_unique<Slider>(Slider::LinearHorizontal, Slider::TextBoxRight);
    mThemeHueSlider->setRange(-180.0, 180.0, 1.0);
    mThemeHueSlider->setTextValueSuffix(String(CharPointer_UTF8("\xc2\xb0")));
    mThemeHueSlider->setTextBoxStyle(Slider::TextBoxRight, true, 50, 18);
    mThemeHueSlider->setValue(processor.getThemeHue(), dontSendNotification);
    mThemeHueSlider->setDoubleClickReturnValue(true, 0.0);
    mThemeHueSlider->setScrollWheelEnabled(false);
    mThemeHueSlider->setTooltip(TRANS("Turns the theme's colours around the colour wheel. 0 = the theme's own colours (Reset, or double-click, for 0). Each theme remembers its own. Level meters and warnings keep their colours. In Classic, its greys stay grey."));
    // TW238: Reset - back to the theme's own colours (exactly 0)
    mThemeHueResetButton = std::make_unique<TextButton>(TRANS("Reset"));
    mThemeHueResetButton->setTooltip(TRANS("Back to the theme's own colours (0)"));
    mThemeHueResetButton->onClick = [this] {
        mThemeHueSlider->setValue(0.0, sendNotificationSync);
        if (saveSettingsIfNeeded) saveSettingsIfNeeded();
    };
    mThemeHueSlider->onValueChange = [this] {
        processor.setThemeHue((float) mThemeHueSlider->getValue());
        if (themeChanged) themeChanged();
    };
    mThemeHueSlider->onDragEnd = [this] { if (saveSettingsIfNeeded) saveSettingsIfNeeded(); };
    // TW238: works in Classic too
    mOptionsComponent->addAndMakeVisible(mThemeHueLabel.get());
    mOptionsComponent->addAndMakeVisible(mThemeHueSlider.get());
    mOptionsComponent->addAndMakeVisible(mThemeHueResetButton.get());

    // TW168: Background picture: [Choose...] [Remove], and how see-through it is
    mBgPictureLabel = std::make_unique<Label>("", TRANS("Background picture:"));
    configLabel(mBgPictureLabel.get(), false);
    mBgPictureLabel->setJustificationType(Justification::centredRight);
    mBgPictureChooseButton = std::make_unique<TextButton>(TRANS("Choose..."));
    mBgPictureChooseButton->setTooltip(TRANS("Pick a picture on this computer to show behind the player list. Only you see it - it's never sent to anyone."));
    mBgPictureChooseButton->onClick = [this] {
        mBgPictureChooser = std::make_unique<FileChooser>(TRANS("Choose a background picture"),
                                                          File::getSpecialLocation(File::userPicturesDirectory),
                                                          "*.jpg;*.jpeg;*.png;*.gif");
        SafePointer<OptionsView> safeThis(this);
        mBgPictureChooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safeThis] (const FileChooser & fc) {
            if (!safeThis || fc.getResult() == File()) return;
            safeThis->processor.setBgPicture(fc.getResult().getFullPathName());
            safeThis->bgPictureChanged();
        });
    };
    mBgPictureRemoveButton = std::make_unique<TextButton>(TRANS("Remove"));
    mBgPictureRemoveButton->setTooltip(TRANS("Go back to the theme's own background."));
    mBgPictureRemoveButton->onClick = [this] { processor.setBgPicture({}); bgPictureChanged(); };
    mBgOpacityLabel = std::make_unique<Label>("", TRANS("Picture strength:"));
    configLabel(mBgOpacityLabel.get(), false);
    mBgOpacityLabel->setJustificationType(Justification::centredRight);
    mBgOpacitySlider = std::make_unique<Slider>(Slider::LinearHorizontal, Slider::TextBoxRight);
    mBgOpacitySlider->setRange(5.0, 100.0, 1.0);
    mBgOpacitySlider->setTextValueSuffix("%");
    mBgOpacitySlider->setTextBoxStyle(Slider::TextBoxRight, true, 50, 18);
    mBgOpacitySlider->setValue(processor.getBgPictureOpacity() * 100.0, dontSendNotification);
    mBgOpacitySlider->setScrollWheelEnabled(false);
    mBgOpacitySlider->setTooltip(TRANS("How strongly your background picture shows: low = faint (names easy to read), 100% = the picture at full strength."));
    mBgOpacitySlider->onValueChange = [this] {
        processor.setBgPictureOpacity((float) mBgOpacitySlider->getValue() / 100.0f);
        TwTheme::setUserPicture(processor.getBgPicture(), processor.getBgPictureOpacity(), processor.getBgPictureSize(), processor.getBgPictureBlur());
        if (auto * top = getTopLevelComponent()) top->repaint();
    };
    mBgOpacitySlider->onDragEnd = [this] { if (saveSettingsIfNeeded) saveSettingsIfNeeded(); };
    mOptionsComponent->addAndMakeVisible(mBgPictureLabel.get());
    mOptionsComponent->addAndMakeVisible(mBgPictureChooseButton.get());
    mOptionsComponent->addAndMakeVisible(mBgPictureRemoveButton.get());
    mOptionsComponent->addAndMakeVisible(mBgOpacityLabel.get());
    mOptionsComponent->addAndMakeVisible(mBgOpacitySlider.get());
    mBgSizeLabel = std::make_unique<Label>("", TRANS("Picture size:"));
    configLabel(mBgSizeLabel.get(), false);
    mBgSizeLabel->setJustificationType(Justification::centredRight);
    mBgSizeSlider = std::make_unique<Slider>(Slider::LinearHorizontal, Slider::TextBoxRight);
    mBgSizeSlider->setRange(25.0, 200.0, 1.0);
    mBgSizeSlider->setTextValueSuffix("%");
    mBgSizeSlider->setTextBoxStyle(Slider::TextBoxRight, true, 50, 18);
    mBgSizeSlider->setValue(processor.getBgPictureSize() * 100.0, dontSendNotification);
    mBgSizeSlider->setDoubleClickReturnValue(true, 100.0);
    mBgSizeSlider->setScrollWheelEnabled(false);
    mBgSizeSlider->setTooltip(TRANS("100% = the picture fills the background. Smaller: less is trimmed (at 25% the whole picture shows). Bigger: zooms in on the middle. Double-click for 100%."));
    mBgSizeSlider->onValueChange = [this] {
        processor.setBgPictureSize((float) mBgSizeSlider->getValue() / 100.0f);
        TwTheme::setUserPicture(processor.getBgPicture(), processor.getBgPictureOpacity(), processor.getBgPictureSize(), processor.getBgPictureBlur());
        if (auto * top = getTopLevelComponent()) top->repaint();
    };
    mBgSizeSlider->onDragEnd = [this] { if (saveSettingsIfNeeded) saveSettingsIfNeeded(); };
    mOptionsComponent->addAndMakeVisible(mBgSizeLabel.get());
    mOptionsComponent->addAndMakeVisible(mBgSizeSlider.get());
    mBgBlurLabel = std::make_unique<Label>("", TRANS("Picture blur:"));
    configLabel(mBgBlurLabel.get(), false);
    mBgBlurLabel->setJustificationType(Justification::centredRight);
    mBgBlurSlider = std::make_unique<Slider>(Slider::LinearHorizontal, Slider::TextBoxRight);
    mBgBlurSlider->setRange(0.0, 100.0, 1.0);
    mBgBlurSlider->setTextValueSuffix("%");
    mBgBlurSlider->setTextBoxStyle(Slider::TextBoxRight, true, 50, 18);
    mBgBlurSlider->setValue(processor.getBgPictureBlur() * 100.0, dontSendNotification);
    mBgBlurSlider->setDoubleClickReturnValue(true, 0.0);
    mBgBlurSlider->setScrollWheelEnabled(false);
    mBgBlurSlider->setTooltip(TRANS("0% = sharp. More blur makes the picture soft, so names and meters stand out. Double-click for 0%."));
    mBgBlurSlider->onValueChange = [this] {
        processor.setBgPictureBlur((float) mBgBlurSlider->getValue() / 100.0f);
        TwTheme::setUserPicture(processor.getBgPicture(), processor.getBgPictureOpacity(), processor.getBgPictureSize(), processor.getBgPictureBlur());
        if (auto * top = getTopLevelComponent()) top->repaint();
    };
    mBgBlurSlider->onDragEnd = [this] { if (saveSettingsIfNeeded) saveSettingsIfNeeded(); };
    mOptionsComponent->addAndMakeVisible(mBgBlurLabel.get());
    mOptionsComponent->addAndMakeVisible(mBgBlurSlider.get());
    updateBgPictureControls();
    mOptionsComponent->addAndMakeVisible(mOptionsUnivFontButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsLanguageLabel.get());
    mOptionsComponent->addAndMakeVisible(mOptionsAutoDropThreshSlider.get());
    mOptionsComponent->addAndMakeVisible(mOptionsAutoDropThreshLabel.get());

    if (!JUCEApplication::isStandaloneApp()) {
        mOptionsComponent->addAndMakeVisible(mOptionsSavePluginDefaultButton.get());
        mOptionsComponent->addAndMakeVisible(mOptionsResetPluginDefaultButton.get());
    }

    //mOptionsComponent->addAndMakeVisible(mTitleImage.get());

    if (JUCEApplicationBase::isStandaloneApp()) {
        mOptionsComponent->addAndMakeVisible(mOptionsOverrideSamplerateButton.get());
        mOptionsComponent->addAndMakeVisible(mOptionsShouldCheckForUpdateButton.get());
        if (mOptionsAllowBluetoothInput) {
            mOptionsComponent->addAndMakeVisible(mOptionsAllowBluetoothInput.get());
        }
    }
    mOptionsComponent->addAndMakeVisible(mOptionsSliderSnapToMouseButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsDisableShortcutButton.get());



    mRecOptionsComponent->addAndMakeVisible(mOptionsMetRecordedButton.get());
    mRecOptionsComponent->addAndMakeVisible(mOptionsRecFinishOpenButton.get());
    mRecOptionsComponent->addAndMakeVisible(mOptionsRecFilesStaticLabel.get());
    mRecOptionsComponent->addAndMakeVisible(mOptionsRecMixButton.get());
    mRecOptionsComponent->addAndMakeVisible(mOptionsRecSelfButton.get());
    mRecOptionsComponent->addAndMakeVisible(mOptionsRecMixMinusButton.get());
    mRecOptionsComponent->addAndMakeVisible(mOptionsRecOthersButton.get());
    mRecOptionsComponent->addAndMakeVisible(mOptionsRecSelfPostFxButton.get());
    mRecOptionsComponent->addAndMakeVisible(mOptionsRecSelfSilenceMutedButton.get());
    mRecOptionsComponent->addAndMakeVisible(mRecFormatChoice.get());
    mRecOptionsComponent->addAndMakeVisible(mRecBitsChoice.get());
    mRecOptionsComponent->addAndMakeVisible(mRecFormatStaticLabel.get());
    mRecOptionsComponent->addAndMakeVisible(mRecLocationButton.get());
    mRecOptionsComponent->addAndMakeVisible(mRecLocationStaticLabel.get());


    if (JUCEApplicationBase::isStandaloneApp() && getAudioDeviceManager && getAudioDeviceManager())
    {
        if (!mAudioDeviceSelector) {
            int minNumInputs  = std::numeric_limits<int>::max(), maxNumInputs  = 0,
            minNumOutputs = std::numeric_limits<int>::max(), maxNumOutputs = 0;

            auto updateMinAndMax = [] (int newValue, int& minValue, int& maxValue)
            {
                minValue = jmin (minValue, newValue);
                maxValue = jmax (maxValue, newValue);
            };

            /*
            if (channelConfiguration.size() > 0)
            {
                auto defaultConfig =  channelConfiguration.getReference (0);
                updateMinAndMax ((int) defaultConfig.numIns,  minNumInputs,  maxNumInputs);
                updateMinAndMax ((int) defaultConfig.numOuts, minNumOutputs, maxNumOutputs);
            }
             */

            if (auto* bus = processor.getBus (true, 0)) {
                auto maxsup = bus->getMaxSupportedChannels(128);
                updateMinAndMax (maxsup, minNumInputs, maxNumInputs);
                updateMinAndMax (bus->getDefaultLayout().size(), minNumInputs, maxNumInputs);
                if (bus->isNumberOfChannelsSupported(1)) {
                    updateMinAndMax (1, minNumInputs, maxNumInputs);
                }
                if (bus->isNumberOfChannelsSupported(0)) {
                    updateMinAndMax (0, minNumInputs, maxNumInputs);
                }
            }

            if (auto* bus = processor.getBus (false, 0)) {
                auto maxsup = bus->getMaxSupportedChannels(128);
                updateMinAndMax (maxsup, minNumOutputs, maxNumOutputs);
                updateMinAndMax (bus->getDefaultLayout().size(), minNumOutputs, maxNumOutputs);
                if (bus->isNumberOfChannelsSupported(1)) {
                    updateMinAndMax (1, minNumOutputs, maxNumOutputs);
                }
                if (bus->isNumberOfChannelsSupported(0)) {
                    updateMinAndMax (0, minNumOutputs, maxNumOutputs);
                }
            }


            minNumInputs  = jmin (minNumInputs,  maxNumInputs);
            minNumOutputs = jmin (minNumOutputs, maxNumOutputs);



            mAudioDeviceSelector = std::make_unique<AudioDeviceSelectorComponent>(*getAudioDeviceManager(),
                                                                                  minNumInputs, maxNumInputs,
                                                                                  minNumOutputs, maxNumOutputs,
                                                                                  false, // show MIDI input
                                                                                  false,
                                                                                  false, false);

#if JUCE_IOS || JUCE_ANDROID
            mAudioDeviceSelector->setItemHeight(44);
#endif

            mAudioOptionsViewport = std::make_unique<Viewport>();
            mAudioOptionsViewport->setViewedComponent(mAudioDeviceSelector.get(), false);


        }

        if (firsttime) {
            mSettingsTab->addTab(TRANS("AUDIO"), Colour::fromFloatRGBA(0.1, 0.1, 0.1, 1.0), mAudioOptionsViewport.get(), false);
        }

    }

    mOtherOptionsViewport = std::make_unique<Viewport>();
    mOtherOptionsViewport->setViewedComponent(mOptionsComponent.get(), false);

    mSettingsTab->addTab(TRANS("OPTIONS"),Colour::fromFloatRGBA(0.1, 0.1, 0.1, 1.0), mOtherOptionsViewport.get(), false);
   // mSettingsTab->addTab(TRANS("HELP"), Colour::fromFloatRGBA(0.1, 0.1, 0.1, 1.0), mHelpComponent.get(), false);

    mRecordOptionsViewport = std::make_unique<Viewport>();
    mRecordOptionsViewport->setViewedComponent(mRecOptionsComponent.get(), false);

    mSettingsTab->addTab(TRANS("RECORDING"),Colour::fromFloatRGBA(0.1, 0.1, 0.1, 1.0), mRecordOptionsViewport.get(), false);

    setFocusContainerType(FocusContainerType::keyboardFocusContainer);

    mSettingsTab->setFocusContainerType(FocusContainerType::none);
    mSettingsTab->getTabbedButtonBar().setFocusContainerType(FocusContainerType::none);
    mSettingsTab->getTabbedButtonBar().setWantsKeyboardFocus(true);
    mSettingsTab->setWantsKeyboardFocus(true);
    for (int i=0; i < mSettingsTab->getTabbedButtonBar().getNumTabs(); ++i) {
        if (auto tabbut = mSettingsTab->getTabbedButtonBar().getTabButton(i)) {
            tabbut->setRadioGroupId(3);
            tabbut->setWantsKeyboardFocus(true);
        }
        if (auto tabcomp = mSettingsTab->getTabContentComponent(i)) {
            tabcomp->setFocusContainerType(FocusContainerType::focusContainer);
        }
    }

    updateLayout();
}

OptionsView::~OptionsView() {}

juce::Rectangle<int> OptionsView::getMinimumContentBounds() const {
    int defWidth = 200;
    int defHeight = 100;
    return juce::Rectangle<int>(0,0,defWidth,defHeight);
}

juce::Rectangle<int> OptionsView::getPreferredContentBounds() const
{
    return juce::Rectangle<int> (0, 0, 300, prefHeight);
}


void OptionsView::timerCallback(int timerid)
{

}

void OptionsView::grabInitialFocus()
{
    if (auto * butt = mSettingsTab->getTabbedButtonBar().getTabButton(mSettingsTab->getCurrentTabIndex())) {
        butt->setWantsKeyboardFocus(true);
        butt->grabKeyboardFocus();
    }
}


void OptionsView::configLabel(Label *label, bool val)
{
    if (val) {
        label->setFont(12);
        label->setColour(Label::textColourId, Colour(0x90eeeeee));
        label->setJustificationType(Justification::centred);
    }
    else {
        label->setFont(14);
        //label->setColour(Label::textColourId, Colour(0xaaeeeeee));
        label->setJustificationType(Justification::centredLeft);
    }
}

void OptionsView::configLevelSlider(Slider * slider)
{
    //slider->setVelocityBasedMode(true);
    //slider->setVelocityModeParameters(2.5, 1, 0.05);
    //slider->setTextBoxStyle(Slider::NoTextBox, true, 40, 18);
    slider->setSliderStyle(Slider::SliderStyle::LinearHorizontal);
    slider->setTextBoxStyle(Slider::TextBoxAbove, true, 50, 14);
    slider->setMouseDragSensitivity(128);
    slider->setScrollWheelEnabled(false);
    //slider->setPopupDisplayEnabled(true, false, this);
    slider->setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    slider->setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    slider->setColour(Slider::textBoxTextColourId, Colour(0x90eeeeee));
    slider->setColour(TooltipWindow::textColourId, Colour(0xf0eeeeee));

    slider->setLookAndFeel(&sonoSliderLNF);
}

void OptionsView::configEditor(TextEditor *editor, bool passwd)
{
    editor->addListener(this);
    if (passwd)  {
        editor->setIndents(8, 6);
    } else {
        editor->setIndents(8, 8);
    }
}

void OptionsView::updateState(bool ignorecheck)
{
    // TW238: the theme and its own Theme color (it may have changed since this panel was made)
    mOptionsThemeChoice->setSelectedId(TwTheme::indexOf(processor.getThemeId()) + 1, dontSendNotification);
    mThemeHueSlider->setValue(processor.getThemeHue(), dontSendNotification);
    mOptionsFormatChoiceDefaultChoice->setSelectedItemIndex(processor.getDefaultAudioCodecFormat(), dontSendNotification);
    mOptionsAutosizeDefaultChoice->setSelectedId((int)processor.getDefaultAutoresizeBufferMode(), dontSendNotification);

    mOptionsChangeAllFormatButton->setToggleState(processor.getChangingDefaultAudioCodecSetsExisting(), dontSendNotification);
    mOptionsBigRoomButton->setToggleState(processor.getBigRoomCompress(), dontSendNotification);
    twRefreshHiddenChat();

    mOptionsAutoDropThreshSlider->setValue(1 / jmax(0.001f, processor.getAutoresizeBufferDropRateThreshold()), dontSendNotification);

    int port = processor.getUseSpecificUdpPort();
    if (port > 0) {
        mOptionsUdpPortEditor->setText(String::formatted("%d", port), dontSendNotification);
        mOptionsUdpPortEditor->setEnabled(true);
        mOptionsUdpPortEditor->setAlpha(1.0);
        if (!ignorecheck) {
            mOptionsUseSpecificUdpPortButton->setToggleState(true, dontSendNotification);
        }
    }
    else {
        port = processor.getUdpLocalPort();
        mOptionsUdpPortEditor->setEnabled(mOptionsUseSpecificUdpPortButton->getToggleState());
        mOptionsUdpPortEditor->setAlpha(mOptionsUseSpecificUdpPortButton->getToggleState() ? 1.0 : 0.6);
        mOptionsUdpPortEditor->setText(String::formatted("%d", port), dontSendNotification);
        if (!ignorecheck) {
            mOptionsUseSpecificUdpPortButton->setToggleState(false, dontSendNotification);
        }
    }


    if (JUCEApplication::isStandaloneApp()) {
        if (getShouldOverrideSampleRateValue) {
            Value * val = getShouldOverrideSampleRateValue();
            mOptionsOverrideSamplerateButton->setToggleState((bool)val->getValue(), dontSendNotification);
        }
        if (getShouldCheckForNewVersionValue) {
            Value * val = getShouldCheckForNewVersionValue();
            mOptionsShouldCheckForUpdateButton->setToggleState((bool)val->getValue(), dontSendNotification);
        }

        if (getAllowBluetoothInputValue && mOptionsAllowBluetoothInput) {
            Value * val = getAllowBluetoothInputValue();
            mOptionsAllowBluetoothInput->setToggleState((bool)val->getValue(), dontSendNotification);
        }

    }

    mOptionsUnivFontButton->setToggleState(processor.getUseUniversalFont(), dontSendNotification);

    mOptionsSliderSnapToMouseButton->setToggleState(processor.getSlidersSnapToMousePosition(), dontSendNotification);
    mOptionsDisableShortcutButton->setToggleState(processor.getDisableKeyboardShortcuts(), dontSendNotification);

    uint32 recmask = processor.getDefaultRecordingOptions();

    mOptionsRecOthersButton->setToggleState((recmask & SonobusAudioProcessor::RecordIndividualUsers) != 0, dontSendNotification);
    mOptionsRecMixButton->setToggleState((recmask & SonobusAudioProcessor::RecordMix) != 0, dontSendNotification);
    mOptionsRecMixMinusButton->setToggleState((recmask & SonobusAudioProcessor::RecordMixMinusSelf) != 0, dontSendNotification);
    mOptionsRecSelfButton->setToggleState((recmask & SonobusAudioProcessor::RecordSelf) != 0, dontSendNotification);

    mOptionsRecSelfPostFxButton->setToggleState(!processor.getSelfRecordingPreFX(), dontSendNotification);
    mOptionsRecSelfSilenceMutedButton->setToggleState(processor.getSelfRecordingSilenceWhenMuted(), dontSendNotification);

    mOptionsRecFinishOpenButton->setToggleState(processor.getRecordFinishOpens(), dontSendNotification);

    mRecFormatChoice->setSelectedId((int)processor.getDefaultRecordingFormat(), dontSendNotification);
    mRecBitsChoice->setSelectedId((int)processor.getDefaultRecordingBitsPerSample(), dontSendNotification);

    auto recdirurl = processor.getDefaultRecordingDirectory();
    String dispath = recdirurl.getFileName();
    if (recdirurl.isLocalFile()) {
        File recdir = recdirurl.getLocalFile();
        dispath = recdir.getRelativePathFrom(File::getSpecialLocation (File::userHomeDirectory));
        if (dispath.startsWith(".")) dispath = recdir.getFullPathName();
    }
    mRecLocationButton->setButtonText(dispath);

    CompressorParams limparams;
    processor.getInputLimiterParams(0, limparams);
    mOptionsInputLimiterButton->setToggleState(limparams.enabled, dontSendNotification);

    if (getShouldOverrideSampleRateValue) {
        Value * val = getShouldOverrideSampleRateValue();
        mOptionsOverrideSamplerateButton->setToggleState((bool)val->getValue(), dontSendNotification);
    }
    if (getShouldCheckForNewVersionValue) {
        Value * val = getShouldCheckForNewVersionValue();
        mOptionsShouldCheckForUpdateButton->setToggleState((bool)val->getValue(), dontSendNotification);
    }
    if (mOptionsAllowBluetoothInput && getAllowBluetoothInputValue) {
        Value * val = getAllowBluetoothInputValue();
        mOptionsAllowBluetoothInput->setToggleState((bool)val->getValue(), dontSendNotification);
    }
}


void OptionsView::updateLayout()
{
    int minKnobWidth = 50;
    int minSliderWidth = 50;
    int minPannerWidth = 40;
    int maxPannerWidth = 100;
    int minitemheight = 36;
    int knobitemheight = 80;
    int minpassheight = 30;
    int setitemheight = 36;
    int minButtonWidth = 90;
    int sliderheight = 44;
    int inmeterwidth = 22 ;
    int outmeterwidth = 22 ;
    int servLabelWidth = 72;
    int iconheight = 24;
    int iconwidth = iconheight;
    int knoblabelheight = 18;
    int panbuttwidth = 26;

#if JUCE_IOS || JUCE_ANDROID
    // make the button heights a bit more for touchscreen purposes
    minitemheight = 44;
    knobitemheight = 90;
    minpassheight = 38;
    panbuttwidth = 32;
#endif

    // options
    optionsNetbufBox.items.clear();
    optionsNetbufBox.flexDirection = FlexBox::Direction::row;
    optionsNetbufBox.items.add(FlexItem(12, 12));
    optionsNetbufBox.items.add(FlexItem(minButtonWidth, minitemheight, *mBufferTimeSlider).withMargin(0).withFlex(3));
    optionsNetbufBox.items.add(FlexItem(4, 12));
    optionsNetbufBox.items.add(FlexItem(80, minitemheight, *mOptionsAutosizeDefaultChoice).withMargin(0).withFlex(0));

    optionsSendQualBox.items.clear();
    optionsSendQualBox.flexDirection = FlexBox::Direction::row;
    optionsSendQualBox.items.add(FlexItem(minButtonWidth, minitemheight, *mOptionsFormatChoiceStaticLabel).withMargin(0).withFlex(1));
    optionsSendQualBox.items.add(FlexItem(minButtonWidth, minitemheight, *mOptionsFormatChoiceDefaultChoice).withMargin(0).withFlex(1));

    optionsLanguageBox.items.clear();
    optionsLanguageBox.flexDirection = FlexBox::Direction::row;
    optionsLanguageBox.items.add(FlexItem(minButtonWidth-10, minitemheight, *mOptionsLanguageLabel).withMargin(0).withFlex(0.5f));
    optionsLanguageBox.items.add(FlexItem(minButtonWidth, minitemheight, *mOptionsLanguageChoice).withMargin(0).withFlex(3));
    optionsLanguageBox.items.add(FlexItem(minButtonWidth-10, minitemheight, *mOptionsUnivFontButton).withMargin(0).withFlex(1.0));

    //optionsHearlatBox.items.clear();
    //optionsHearlatBox.flexDirection = FlexBox::Direction::row;
    //optionsHearlatBox.items.add(FlexItem(10, 12));
    //optionsHearlatBox.items.add(FlexItem(minButtonWidth, minitemheight, *mOptionsHearLatencyButton).withMargin(0).withFlex(1));

    optionsDefaultLevelBox.items.clear();
    optionsDefaultLevelBox.flexDirection = FlexBox::Direction::row;
    optionsDefaultLevelBox.items.add(FlexItem(12, 12));
    //optionsDefaultLevelBox.items.add(FlexItem(minButtonWidth, minitemheight, *mOptionsDefaultLevelSliderLabel).withMargin(0).withFlex(1));
    //optionsDefaultLevelBox.items.add(FlexItem(4, 12));
    optionsDefaultLevelBox.items.add(FlexItem(100, minitemheight, *mOptionsDefaultLevelSlider).withMargin(0).withFlex(1));

    optionsAutoDropThreshBox.items.clear();
    optionsAutoDropThreshBox.flexDirection = FlexBox::Direction::row;
    optionsAutoDropThreshBox.items.add(FlexItem(42, 12));
    optionsAutoDropThreshBox.items.add(FlexItem(100, minitemheight, *mOptionsAutoDropThreshSlider).withMargin(0).withFlex(1));


    optionsUdpBox.items.clear();
    optionsUdpBox.flexDirection = FlexBox::Direction::row;
    optionsUdpBox.items.add(FlexItem(10, 12));
    optionsUdpBox.items.add(FlexItem(minButtonWidth, minitemheight, *mOptionsUseSpecificUdpPortButton).withMargin(0).withFlex(1));
    optionsUdpBox.items.add(FlexItem(90, minitemheight, *mOptionsUdpPortEditor).withMargin(0).withFlex(0));

    optionsDynResampleBox.items.clear();
    optionsDynResampleBox.flexDirection = FlexBox::Direction::row;
    optionsDynResampleBox.items.add(FlexItem(10, 12).withFlex(0));
    optionsDynResampleBox.items.add(FlexItem(180, minpassheight, *mOptionsDynamicResamplingButton).withMargin(0).withFlex(1));

    optionsAutoReconnectBox.items.clear();
    optionsAutoReconnectBox.flexDirection = FlexBox::Direction::row;
    optionsAutoReconnectBox.items.add(FlexItem(10, 12).withFlex(0));
    optionsAutoReconnectBox.items.add(FlexItem(180, minpassheight, *mOptionsAutoReconnectButton).withMargin(0).withFlex(1));

    optionsOverrideSamplerateBox.items.clear();
    optionsOverrideSamplerateBox.flexDirection = FlexBox::Direction::row;
    optionsOverrideSamplerateBox.items.add(FlexItem(10, 12).withFlex(0));
    optionsOverrideSamplerateBox.items.add(FlexItem(180, minpassheight, *mOptionsOverrideSamplerateButton).withMargin(0).withFlex(1));

    optionsInputLimitBox.items.clear();
    optionsInputLimitBox.flexDirection = FlexBox::Direction::row;
    optionsInputLimitBox.items.add(FlexItem(10, 12).withFlex(0));
    optionsInputLimitBox.items.add(FlexItem(180, minpassheight, *mOptionsInputLimiterButton).withMargin(0).withFlex(1));

    optionsChangeAllQualBox.items.clear();
    optionsChangeAllQualBox.flexDirection = FlexBox::Direction::row;
    optionsChangeAllQualBox.items.add(FlexItem(10, 12).withFlex(1));
    optionsChangeAllQualBox.items.add(FlexItem(180, minpassheight, *mOptionsChangeAllFormatButton).withMargin(0).withFlex(0));

    optionsBigRoomBox.items.clear();
    optionsBigRoomBox.flexDirection = FlexBox::Direction::row;
    optionsBigRoomBox.items.add(FlexItem(10, 12));
    optionsBigRoomBox.items.add(FlexItem(180, minpassheight, *mOptionsBigRoomButton).withMargin(0).withFlex(1));

    optionsCheckForUpdateBox.items.clear();
    optionsCheckForUpdateBox.flexDirection = FlexBox::Direction::row;
    optionsCheckForUpdateBox.items.add(FlexItem(10, 12).withFlex(0));
    optionsCheckForUpdateBox.items.add(FlexItem(180, minpassheight, *mOptionsShouldCheckForUpdateButton).withMargin(0).withFlex(1));

    optionsSnapToMouseBox.items.clear();
    optionsSnapToMouseBox.flexDirection = FlexBox::Direction::row;
    optionsSnapToMouseBox.items.add(FlexItem(10, 12).withFlex(0));
    optionsSnapToMouseBox.items.add(FlexItem(180, minpassheight, *mOptionsSliderSnapToMouseButton).withMargin(0).withFlex(1));

    optionsDisableShortcutsBox.items.clear();
    optionsDisableShortcutsBox.flexDirection = FlexBox::Direction::row;
    optionsDisableShortcutsBox.items.add(FlexItem(10, 12).withFlex(0));
    optionsDisableShortcutsBox.items.add(FlexItem(180, minpassheight, *mOptionsDisableShortcutButton).withMargin(0).withFlex(1));


    optionsAllowBluetoothBox.items.clear();
    optionsAllowBluetoothBox.flexDirection = FlexBox::Direction::row;
    if (mOptionsAllowBluetoothInput) {
        optionsAllowBluetoothBox.items.add(FlexItem(10, 12).withFlex(0));
        optionsAllowBluetoothBox.items.add(FlexItem(180, minpassheight, *mOptionsAllowBluetoothInput).withMargin(0).withFlex(1));
    }

    optionsPluginDefaultBox.items.clear();
    optionsPluginDefaultBox.flexDirection = FlexBox::Direction::row;
    optionsPluginDefaultBox.items.add(FlexItem(10, 12).withFlex(0));
    optionsPluginDefaultBox.items.add(FlexItem(80, minpassheight, *mOptionsSavePluginDefaultButton).withMargin(0).withFlex(1));
    optionsPluginDefaultBox.items.add(FlexItem(6, 12).withFlex(0));
    optionsPluginDefaultBox.items.add(FlexItem(80, minpassheight, *mOptionsResetPluginDefaultButton).withMargin(0).withFlex(1));

    
    optionsBox.items.clear();
    optionsBox.flexDirection = FlexBox::Direction::column;
    optionsBox.items.add(FlexItem(4, 6));
    optionsBox.items.add(FlexItem(100, 15, *mVersionLabel).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(4, 4));
    if (JUCEApplicationBase::isStandaloneApp()) {
        optionsCopySetupBox.items.clear();
        optionsCopySetupBox.flexDirection = FlexBox::Direction::row;
        optionsCopySetupBox.items.add(FlexItem(10, 12).withFlex(0));
        optionsCopySetupBox.items.add(FlexItem(220, minitemheight, *mCopySonoBusSetupButton).withMargin(0).withFlex(0));
        optionsCopySetupBox.items.add(FlexItem(10, 12).withFlex(1));
        optionsBox.items.add(FlexItem(100, minitemheight, optionsCopySetupBox).withMargin(2).withFlex(0));
        optionsBox.items.add(FlexItem(4, 4));
    }
    optionsBox.items.add(FlexItem(100, minitemheight, optionsLanguageBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(4, 4));
    optionsThemeBox.items.clear();
    optionsThemeBox.flexDirection = FlexBox::Direction::row;
    optionsThemeBox.items.add(FlexItem(minButtonWidth-10, minitemheight, *mOptionsThemeLabel).withMargin(0).withFlex(0.5f));
    optionsThemeBox.items.add(FlexItem(minButtonWidth, minitemheight, *mOptionsThemeChoice).withMargin(0).withFlex(3));
    optionsThemeBox.items.add(FlexItem(minButtonWidth-10, minitemheight).withMargin(0).withFlex(1.0));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsThemeBox).withMargin(2).withFlex(0));
    optionsThemeHueBox.items.clear();
    optionsThemeHueBox.flexDirection = FlexBox::Direction::row;
    optionsThemeHueBox.items.add(FlexItem(minButtonWidth-10, minitemheight, *mThemeHueLabel).withMargin(0).withFlex(0.5f));
    optionsThemeHueBox.items.add(FlexItem(minButtonWidth, minitemheight, *mThemeHueSlider).withMargin(0).withFlex(3));
    optionsThemeHueBox.items.add(FlexItem(6, 6));
    optionsThemeHueBox.items.add(FlexItem(56, minitemheight, *mThemeHueResetButton).withMargin(0).withFlex(0));   // TW238
    optionsThemeHueBox.items.add(FlexItem(minButtonWidth-70, minitemheight).withMargin(0).withFlex(1.0));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsThemeHueBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(4, 4));
    // TW168: Background picture: [Choose...] [Remove] / Picture strength: ----o---- 35%
    optionsBgPictureBox.items.clear();
    optionsBgPictureBox.flexDirection = FlexBox::Direction::row;
    optionsBgPictureBox.items.add(FlexItem(minButtonWidth-10, minitemheight, *mBgPictureLabel).withMargin(0).withFlex(0.5f));
    optionsBgPictureBox.items.add(FlexItem(90, minitemheight, *mBgPictureChooseButton).withMargin(0).withFlex(1.5f));
    optionsBgPictureBox.items.add(FlexItem(6, 6));
    optionsBgPictureBox.items.add(FlexItem(80, minitemheight, *mBgPictureRemoveButton).withMargin(0).withFlex(1.0f));
    optionsBgPictureBox.items.add(FlexItem(minButtonWidth-10, minitemheight).withMargin(0).withFlex(1.0f));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsBgPictureBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(4, 2));
    optionsBgOpacityBox.items.clear();
    optionsBgOpacityBox.flexDirection = FlexBox::Direction::row;
    optionsBgOpacityBox.items.add(FlexItem(minButtonWidth-10, minitemheight, *mBgOpacityLabel).withMargin(0).withFlex(0.5f));
    optionsBgOpacityBox.items.add(FlexItem(minButtonWidth, minitemheight, *mBgOpacitySlider).withMargin(0).withFlex(3));
    optionsBgOpacityBox.items.add(FlexItem(minButtonWidth-10, minitemheight).withMargin(0).withFlex(1.0));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsBgOpacityBox).withMargin(2).withFlex(0));
    optionsBgSizeBox.items.clear();
    optionsBgSizeBox.flexDirection = FlexBox::Direction::row;
    optionsBgSizeBox.items.add(FlexItem(minButtonWidth-10, minitemheight, *mBgSizeLabel).withMargin(0).withFlex(0.5f));
    optionsBgSizeBox.items.add(FlexItem(minButtonWidth, minitemheight, *mBgSizeSlider).withMargin(0).withFlex(3));
    optionsBgSizeBox.items.add(FlexItem(minButtonWidth-10, minitemheight).withMargin(0).withFlex(1.0));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsBgSizeBox).withMargin(2).withFlex(0));
    optionsBgBlurBox.items.clear();
    optionsBgBlurBox.flexDirection = FlexBox::Direction::row;
    optionsBgBlurBox.items.add(FlexItem(minButtonWidth-10, minitemheight, *mBgBlurLabel).withMargin(0).withFlex(0.5f));
    optionsBgBlurBox.items.add(FlexItem(minButtonWidth, minitemheight, *mBgBlurSlider).withMargin(0).withFlex(3));
    optionsBgBlurBox.items.add(FlexItem(minButtonWidth-10, minitemheight).withMargin(0).withFlex(1.0));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsBgBlurBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(4, 4));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsSendQualBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(100, minitemheight - 10, optionsChangeAllQualBox).withMargin(1).withFlex(0));
    optionsBox.items.add(FlexItem(4, 4));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsNetbufBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(4, 3));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsAutoDropThreshBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(4, 10));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsDefaultLevelBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(4, 4));
    optionsBox.items.add(FlexItem(100, minpassheight, optionsBigRoomBox).withMargin(2).withFlex(0));   // TW268 (TW271: under Default User Level)
    optionsBox.items.add(FlexItem(4, 2));
    optionsBox.items.add(FlexItem(100, minpassheight, optionsInputLimitBox).withMargin(2).withFlex(0));
    //optionsBox.items.add(FlexItem(100, minpassheight, optionsHearlatBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(100, minpassheight, optionsSnapToMouseBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(100, minpassheight, optionsAutoReconnectBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(100, minitemheight, optionsUdpBox).withMargin(2).withFlex(0));
    if (JUCEApplicationBase::isStandaloneApp()) {
        optionsBox.items.add(FlexItem(100, minpassheight, optionsOverrideSamplerateBox).withMargin(2).withFlex(0));
        if (mOptionsAllowBluetoothInput) {
            optionsBox.items.add(FlexItem(100, minpassheight, optionsAllowBluetoothBox).withMargin(2).withFlex(0));
        }
        optionsBox.items.add(FlexItem(100, minpassheight, optionsCheckForUpdateBox).withMargin(2).withFlex(0));
    }
    optionsBox.items.add(FlexItem(100, minpassheight, optionsDisableShortcutsBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(100, minpassheight, optionsDynResampleBox).withMargin(2).withFlex(0));

    // TW270: Hidden chat - one line per hidden player (or "nobody")
    {
        const int rows = jmax(1, mHiddenChatButtons.size());
        optionsHiddenChatBox.items.clear();
        optionsHiddenChatBox.flexDirection = FlexBox::Direction::row;
        optionsHiddenChatBox.items.add(FlexItem(10, 12).withFlex(0));
        optionsHiddenChatBox.items.add(FlexItem(110, 24, *mHiddenChatLabel).withMargin(0).withFlex(0).withAlignSelf(FlexItem::AlignSelf::flexStart));
        optionsHiddenChatBox.items.add(FlexItem(100, rows * 26, *mHiddenChatList).withMargin(0).withFlex(1));
        optionsBox.items.add(FlexItem(4, 6));
        optionsBox.items.add(FlexItem(100, rows * 26, optionsHiddenChatBox).withMargin(2).withFlex(0));
    }

    if ( ! JUCEApplicationBase::isStandaloneApp()) {
        optionsBox.items.add(FlexItem(100, minitemheight, optionsPluginDefaultBox).withMargin(2).withFlex(0));
    }
    
    minOptionsHeight = 0;
    for (auto & item : optionsBox.items) {
        minOptionsHeight += item.minHeight + item.margin.top + item.margin.bottom;
    }

    // record options

    optionsMetRecordBox.items.clear();
    optionsMetRecordBox.flexDirection = FlexBox::Direction::row;
    optionsMetRecordBox.items.add(FlexItem(10, 12));

    optionsMetRecordBox.items.add(FlexItem(minButtonWidth, minitemheight, *mOptionsMetRecordedButton).withMargin(0).withFlex(1));

    int indentw = 40;

    optionsRecordDirBox.items.clear();
    optionsRecordDirBox.flexDirection = FlexBox::Direction::row;
    optionsRecordDirBox.items.add(FlexItem(115, minitemheight, *mRecLocationStaticLabel).withMargin(0).withFlex(0));
    optionsRecordDirBox.items.add(FlexItem(minButtonWidth, minitemheight, *mRecLocationButton).withMargin(0).withFlex(3));

    optionsRecordFormatBox.items.clear();
    optionsRecordFormatBox.flexDirection = FlexBox::Direction::row;
    optionsRecordFormatBox.items.add(FlexItem(115, minitemheight, *mRecFormatStaticLabel).withMargin(0).withFlex(0));
    optionsRecordFormatBox.items.add(FlexItem(minButtonWidth, minitemheight, *mRecFormatChoice).withMargin(0).withFlex(1));
    optionsRecordFormatBox.items.add(FlexItem(2, 4));
    optionsRecordFormatBox.items.add(FlexItem(80, minitemheight, *mRecBitsChoice).withMargin(0).withFlex(0.25));

    optionsRecMixBox.items.clear();
    optionsRecMixBox.flexDirection = FlexBox::Direction::row;
    optionsRecMixBox.items.add(FlexItem(indentw, 12));
    optionsRecMixBox.items.add(FlexItem(minButtonWidth, minpassheight, *mOptionsRecMixButton).withMargin(0).withFlex(1));

    optionsRecMixMinusBox.items.clear();
    optionsRecMixMinusBox.flexDirection = FlexBox::Direction::row;
    optionsRecMixMinusBox.items.add(FlexItem(indentw, 12));
    optionsRecMixMinusBox.items.add(FlexItem(minButtonWidth, minpassheight, *mOptionsRecMixMinusButton).withMargin(0).withFlex(1));

    optionsRecSelfBox.items.clear();
    optionsRecSelfBox.flexDirection = FlexBox::Direction::row;
    optionsRecSelfBox.items.add(FlexItem(indentw, 12));
    optionsRecSelfBox.items.add(FlexItem(minButtonWidth, minpassheight, *mOptionsRecSelfButton).withMargin(0).withFlex(1));

    optionsRecOthersBox.items.clear();
    optionsRecOthersBox.flexDirection = FlexBox::Direction::row;
    optionsRecOthersBox.items.add(FlexItem(indentw, 12));
    optionsRecOthersBox.items.add(FlexItem(minButtonWidth, minpassheight, *mOptionsRecOthersButton).withMargin(0).withFlex(1));

    optionsRecordSelfPostFxBox.items.clear();
    optionsRecordSelfPostFxBox.flexDirection = FlexBox::Direction::row;
    optionsRecordSelfPostFxBox.items.add(FlexItem(10, 12));
    optionsRecordSelfPostFxBox.items.add(FlexItem(minButtonWidth, minpassheight, *mOptionsRecSelfPostFxButton).withMargin(0).withFlex(1));

    optionsRecordSilentSelfMuteBox.items.clear();
    optionsRecordSilentSelfMuteBox.flexDirection = FlexBox::Direction::row;
    optionsRecordSilentSelfMuteBox.items.add(FlexItem(10, 12));
    optionsRecordSilentSelfMuteBox.items.add(FlexItem(minButtonWidth, minpassheight, *mOptionsRecSelfSilenceMutedButton).withMargin(0).withFlex(1));

    optionsRecordFinishBox.items.clear();
    optionsRecordFinishBox.flexDirection = FlexBox::Direction::row;
    optionsRecordFinishBox.items.add(FlexItem(10, 12));
    optionsRecordFinishBox.items.add(FlexItem(minButtonWidth, minpassheight, *mOptionsRecFinishOpenButton).withMargin(0).withFlex(1));


    recOptionsBox.items.clear();
    recOptionsBox.flexDirection = FlexBox::Direction::column;
    recOptionsBox.items.add(FlexItem(4, 6));
//#if !(JUCE_IOS || JUCE_ANDROID)
#if !(JUCE_IOS)
    recOptionsBox.items.add(FlexItem(100, minitemheight, optionsRecordDirBox).withMargin(2).withFlex(0));
#endif
    recOptionsBox.items.add(FlexItem(100, minitemheight, optionsRecordFormatBox).withMargin(2).withFlex(0));
    recOptionsBox.items.add(FlexItem(4, 4));
    recOptionsBox.items.add(FlexItem(100, minpassheight, *mOptionsRecFilesStaticLabel).withMargin(2).withFlex(0));
    recOptionsBox.items.add(FlexItem(100, minpassheight, optionsRecMixBox).withMargin(2).withFlex(0));
    recOptionsBox.items.add(FlexItem(100, minpassheight, optionsRecMixMinusBox).withMargin(2).withFlex(0));
    recOptionsBox.items.add(FlexItem(100, minpassheight, optionsRecSelfBox).withMargin(2).withFlex(0));
    recOptionsBox.items.add(FlexItem(100, minpassheight, optionsRecOthersBox).withMargin(2).withFlex(0));
    recOptionsBox.items.add(FlexItem(4, 4));
    recOptionsBox.items.add(FlexItem(100, minpassheight, optionsMetRecordBox).withMargin(2).withFlex(0));
    recOptionsBox.items.add(FlexItem(100, minpassheight, optionsRecordSelfPostFxBox).withMargin(2).withFlex(0));
    recOptionsBox.items.add(FlexItem(100, minpassheight, optionsRecordSilentSelfMuteBox).withMargin(2).withFlex(0));
    recOptionsBox.items.add(FlexItem(100, minpassheight, optionsRecordFinishBox).withMargin(2).withFlex(0));
    minRecOptionsHeight = 0;
    for (auto & item : recOptionsBox.items) {
        minRecOptionsHeight += item.minHeight + item.margin.top + item.margin.bottom;
    }


    mainBox.items.clear();
    mainBox.flexDirection = FlexBox::Direction::column;
    mainBox.items.add(FlexItem(100, minitemheight, *mSettingsTab).withMargin(0).withFlex(1));

    prefHeight = jmax(minOptionsHeight, minRecOptionsHeight) + mSettingsTab->getTabBarDepth();
}

void OptionsView::resized()  {

    mainBox.performLayout(getLocalBounds().reduced(2, 2));

    auto innerbounds = mSettingsTab->getLocalBounds();

    if (mAudioDeviceSelector) {
        mAudioDeviceSelector->setBounds(juce::Rectangle<int>(0,0,innerbounds.getWidth() - 10,mAudioDeviceSelector->getHeight()));
    }
    mOptionsComponent->setBounds(juce::Rectangle<int>(0,0,innerbounds.getWidth() - 10, minOptionsHeight));
    mRecOptionsComponent->setBounds(juce::Rectangle<int>(0,0,innerbounds.getWidth() - 10, minRecOptionsHeight));



    optionsBox.performLayout(mOptionsComponent->getLocalBounds());
    recOptionsBox.performLayout(mRecOptionsComponent->getLocalBounds());

    mOptionsAutosizeStaticLabel->setBounds(mBufferTimeSlider->getBounds().removeFromLeft(mBufferTimeSlider->getWidth()*0.75));

    auto deflabbounds = mOptionsDefaultLevelSlider->getBounds().removeFromLeft(mOptionsDefaultLevelSlider->getWidth()*0.75);
    deflabbounds.removeFromBottom(mOptionsDefaultLevelSlider->getHeight()*0.4);
    mOptionsDefaultLevelSliderLabel->setBounds(deflabbounds);
    mOptionsDefaultLevelSlider->setMouseDragSensitivity(jmax(128, mOptionsDefaultLevelSlider->getWidth()));

    mOptionsAutoDropThreshLabel->setBounds(mOptionsAutoDropThreshSlider->getBounds().removeFromLeft(mOptionsAutoDropThreshSlider->getWidth()*0.75));

}

void OptionsView::showAudioTab()
{
    if (mSettingsTab->getNumTabs() == 3) {
        mSettingsTab->setCurrentTabIndex(0);
    }
}

void OptionsView::showOptionsTab()
{
    mSettingsTab->setCurrentTabIndex(mSettingsTab->getNumTabs() == 3 ? 1 : 0);
}

void OptionsView::showRecordingTab()
{
    mSettingsTab->setCurrentTabIndex(mSettingsTab->getNumTabs() == 3 ? 2 : 1);
}


void OptionsView::optionsTabChanged (int newCurrentTabIndex)
{

}

void OptionsView::showWarnings()
{
#if JUCE_WINDOWS
    if (JUCEApplicationBase::isStandaloneApp() && getAudioDeviceManager())
    {
        // on windows, if current audio device type isn't ASIO, prompt them that it should be
        auto devtype = getAudioDeviceManager()->getCurrentAudioDeviceType();
        if (!devtype.equalsIgnoreCase("ASIO")) {
            auto mesg = String(TRANS("Using an ASIO audio device type is strongly recommended. If your audio interface did not come with one, please install ASIO4ALL (asio4all.org) and configure it first."));
            showPopTip(mesg, 0, mSettingsTab->getTabbedButtonBar().getTabButton(0), 320);
        }

    }
#endif
}

void OptionsView::textEditorReturnKeyPressed (TextEditor& ed)
{
    DBG("Return pressed");
    if (&ed == mOptionsUdpPortEditor.get()) {
        int port = mOptionsUdpPortEditor->getText().getIntValue();
        changeUdpPort(port);
    }
}

void OptionsView::textEditorEscapeKeyPressed (TextEditor& ed)
{
    DBG("escape pressed");
}

void OptionsView::textEditorTextChanged (TextEditor& ed)
{

}


void OptionsView::textEditorFocusLost (TextEditor& ed)
{
    // only one we care about live is udp port
    if (&ed == mOptionsUdpPortEditor.get()) {
        int port = mOptionsUdpPortEditor->getText().getIntValue();
        changeUdpPort(port);
    }
}

void OptionsView::changeUdpPort(int port)
{
    if (port >= 0) {
        DBG("changing udp port to: " << port);
        processor.setUseSpecificUdpPort(port);

        //updateState();
    }
    updateState(true);

}

void OptionsView::buttonClicked (Button* buttonThatWasClicked)
{
    if (buttonThatWasClicked == mCopySonoBusSetupButton.get()) {
        if (copySetupFromSonoBus) copySetupFromSonoBus();
        return;
    }
    if (buttonThatWasClicked == mRecLocationButton.get()) {
        // browse folder chooser
        SafePointer<OptionsView> safeThis (this);

#if JUCE_ANDROID
        if (getAndroidSDKVersion() < 29) {
            if (! RuntimePermissions::isGranted (RuntimePermissions::readExternalStorage))
            {
                RuntimePermissions::request (RuntimePermissions::readExternalStorage,
                                             [safeThis] (bool granted) mutable
                                             {
                    if (granted)
                        safeThis->buttonClicked (safeThis->mRecLocationButton.get());
                });
                return;
            }
        }
#endif
        
         
        chooseRecDirBrowser();
    }
    else if (buttonThatWasClicked == mOptionsInputLimiterButton.get()) {
        CompressorParams params;
        for (int j=0; j < processor.getInputGroupCount(); ++j) {
            processor.getInputLimiterParams(j, params);
            params.enabled = mOptionsInputLimiterButton->getToggleState();
            processor.setInputLimiterParams(j, params);
        }
    }
    else if (buttonThatWasClicked == mOptionsRecMixButton.get()
             || buttonThatWasClicked == mOptionsRecSelfButton.get()
             || buttonThatWasClicked == mOptionsRecOthersButton.get()
             || buttonThatWasClicked == mOptionsRecMixMinusButton.get()
             ) {
        uint32 recmask = 0;
        recmask |= (mOptionsRecMixButton->getToggleState() ? SonobusAudioProcessor::RecordMix : 0);
        recmask |= (mOptionsRecOthersButton->getToggleState() ? SonobusAudioProcessor::RecordIndividualUsers : 0);
        recmask |= (mOptionsRecSelfButton->getToggleState() ? SonobusAudioProcessor::RecordSelf : 0);
        recmask |= (mOptionsRecMixMinusButton->getToggleState() ? SonobusAudioProcessor::RecordMixMinusSelf : 0);

        // ensure at least one is selected
        if (recmask == 0) {
            recmask = SonobusAudioProcessor::RecordMix;
            mOptionsRecMixButton->setToggleState(true, dontSendNotification);
        }

        processor.setDefaultRecordingOptions(recmask);
    }
    else if (buttonThatWasClicked == mOptionsBigRoomButton.get()) {   // TW268
        processor.setBigRoomCompress(mOptionsBigRoomButton->getToggleState());
        std::cout << "BIGROOM setting: " << (processor.getBigRoomCompress() ? "on" : "off") << std::endl;
    }
    else if (buttonThatWasClicked == mOptionsChangeAllFormatButton.get()) {
        processor.setChangingDefaultAudioCodecSetsExisting(mOptionsChangeAllFormatButton->getToggleState());
    }
    else if (buttonThatWasClicked == mOptionsRecSelfPostFxButton.get()) {
        processor.setSelfRecordingPreFX(!mOptionsRecSelfPostFxButton->getToggleState());
    }
    else if (buttonThatWasClicked == mOptionsRecSelfSilenceMutedButton.get()) {
        processor.setSelfRecordingSilenceWhenMuted(mOptionsRecSelfSilenceMutedButton->getToggleState());
    }
    else if (buttonThatWasClicked == mOptionsRecFinishOpenButton.get()) {
        processor.setRecordFinishOpens(mOptionsRecFinishOpenButton->getToggleState());
    }
    else if (buttonThatWasClicked == mOptionsUseSpecificUdpPortButton.get()) {
        if (!mOptionsUseSpecificUdpPortButton->getToggleState()) {
            // toggled off, change back to use system chosen port
            changeUdpPort(0);
        } else {
            updateState(true);
        }
    }
    else if (buttonThatWasClicked == mOptionsOverrideSamplerateButton.get()) {

        if (JUCEApplicationBase::isStandaloneApp() && getShouldOverrideSampleRateValue) {
            Value * val = getShouldOverrideSampleRateValue();
            val->setValue((bool)mOptionsOverrideSamplerateButton->getToggleState());
        }
    }
    else if (buttonThatWasClicked == mOptionsAllowBluetoothInput.get()) {

        if (JUCEApplicationBase::isStandaloneApp() && getAllowBluetoothInputValue && getAudioDeviceManager) {
            Value * val = getAllowBluetoothInputValue();
            val->setValue((bool)mOptionsAllowBluetoothInput->getToggleState());
#if JUCE_IOS
            // get current audio device and change a setting if necessary
            if (auto device = dynamic_cast<iOSAudioIODevice*> (getAudioDeviceManager()->getCurrentAudioDevice())) {
                device->setAllowBluetoothInput((bool)val->getValue());
            }
#endif
        }
    }
    else if (buttonThatWasClicked == mOptionsShouldCheckForUpdateButton.get()) {

        if (JUCEApplicationBase::isStandaloneApp() && getShouldCheckForNewVersionValue) {
            Value * val = getShouldCheckForNewVersionValue();
            val->setValue((bool)mOptionsShouldCheckForUpdateButton->getToggleState());

            //if (mOptionsShouldCheckForUpdateButton->getToggleState()) {
            //    startTimer(CheckForNewVersionTimerId, 3000);
            //}
        }
    }
    else if (buttonThatWasClicked == mOptionsSliderSnapToMouseButton.get()) {
        bool newval = mOptionsSliderSnapToMouseButton->getToggleState();
        processor.setSlidersSnapToMousePosition(newval);

        mOptionsDefaultLevelSlider->setSliderSnapsToMousePosition(newval);
        
        if (updateSliderSnap) {
            updateSliderSnap();
        }
    }
    else if (buttonThatWasClicked == mOptionsDisableShortcutButton.get()) {
        bool newval = mOptionsDisableShortcutButton->getToggleState();
        processor.setDisableKeyboardShortcuts(newval);
        if (updateKeybindings) {
            updateKeybindings();
        }
    }
    else if (buttonThatWasClicked == mOptionsSavePluginDefaultButton.get()) {
        processor.saveCurrentAsDefaultPluginSettings();
    }
    else if (buttonThatWasClicked == mOptionsResetPluginDefaultButton.get()) {
        processor.resetDefaultPluginSettings();
    }

    else if (buttonThatWasClicked == mOptionsUnivFontButton.get()) {
        bool newval = mOptionsUnivFontButton->getToggleState();
        String message;
        String title;
        if (JUCEApplication::isStandaloneApp()) {
            message = TRANS("In order to change the universal font option, the application must be closed and restarted by you.");
            title = TRANS("App restart required");
        } else {
            message = TRANS("In order to change the universal font option, the plugin host must close the plugin view and reopen it.");
            title = TRANS("Host session reload required");
        }

        AlertWindow::showOkCancelBox(AlertWindow::WarningIcon,
                                     title,
                                     message,
                                     TRANS("Change and Close"),
                                     TRANS("Cancel"),
                                     this,
                                     ModalCallbackFunction::create( [this,newval](int result) {
            if (result) {

                processor.setUseUniversalFont(newval);

                if (JUCEApplication::isStandaloneApp()) {
                    if (saveSettingsIfNeeded) {
                        saveSettingsIfNeeded();
                    }
                    Timer::callAfterDelay(500, [] {
                        JUCEApplication::getInstance()->quit();
                    });
                }
            }
            else {
                mOptionsUnivFontButton->setToggleState(!newval, dontSendNotification);
            }
        }));


    }

}


// TW168: a picture chosen or removed: show it (or the theme's own background) right away
void OptionsView::bgPictureChanged()
{
    TwTheme::setUserPicture(processor.getBgPicture(), processor.getBgPictureOpacity(), processor.getBgPictureSize(), processor.getBgPictureBlur());
    if (processor.getBgPicture().isNotEmpty() && !TwTheme::hasUserPicture())
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon, TRANS("Background picture"),
                                         TRANS("That file couldn't be opened as a picture. Try a JPG or PNG."));
    updateBgPictureControls();
    if (themeChanged) themeChanged();
    if (saveSettingsIfNeeded) saveSettingsIfNeeded();
}

void OptionsView::updateBgPictureControls()
{
    const String path = processor.getBgPicture();
    mBgPictureChooseButton->setButtonText(path.isEmpty() ? TRANS("Choose...") : File(path).getFileName());
    mBgPictureRemoveButton->setEnabled(path.isNotEmpty());
    mBgOpacitySlider->setEnabled(path.isNotEmpty());
    mBgOpacityLabel->setEnabled(path.isNotEmpty());
    mBgSizeSlider->setEnabled(path.isNotEmpty());
    mBgSizeLabel->setEnabled(path.isNotEmpty());
    mBgBlurSlider->setEnabled(path.isNotEmpty());
    mBgBlurLabel->setEnabled(path.isNotEmpty());
}

void OptionsView::choiceButtonSelected(SonoChoiceButton *comp, int index, int ident)
{
    if (comp == mOptionsThemeChoice.get()) {
        const int idx = jlimit(0, TwTheme::count() - 1, ident - 1);
        processor.setThemeId(TwTheme::themes()[idx].id);
        mThemeHueSlider->setValue(processor.getThemeHue(), dontSendNotification);   // TW238: this theme's own setting
        if (themeChanged) themeChanged();
        if (saveSettingsIfNeeded) saveSettingsIfNeeded();
        return;
    }
    if (comp == mOptionsFormatChoiceDefaultChoice.get()) {
        processor.setDefaultAudioCodecFormat(index);
    }
    else if (comp == mOptionsAutosizeDefaultChoice.get()) {
        processor.setDefaultAutoresizeBufferMode((SonobusAudioProcessor::AutoNetBufferMode) ident);
    }
    else if (comp == mRecFormatChoice.get()) {
        processor.setDefaultRecordingFormat((SonobusAudioProcessor::RecordFileFormat) ident);
    }
    else if (comp == mRecBitsChoice.get()) {
        processor.setDefaultRecordingBitsPerSample(ident);
    }
    else if (comp == mOptionsLanguageChoice.get()) {
        String code = codes[ident];
        //app->mainConfig.languageOverrideCode =  codes[comp->getRowId()].toStdString();

        String message;
        String title;
        if (JUCEApplication::isStandaloneApp()) {
            message = TRANS("In order to change the language, the application must be closed and restarted by you.");
            title = TRANS("App restart required");
        } else {
            message = TRANS("In order to change the language, the plugin host must close the plugin view and reopen it.");
            title = TRANS("Host session reload required");
        }

        AlertWindow::showOkCancelBox(AlertWindow::WarningIcon,
                                     title,
                                     message,
                                     TRANS("Change and Close"),
                                     TRANS("Cancel"),
                                     this,
                                     ModalCallbackFunction::create( [this,code](int result) {
            if (result) {
                String langOverride = code;
                if (setupLocalisation == nullptr || !setupLocalisation(langOverride)) {
                    DBG("Error overriding language with " << langOverride);

                    langOverride = "";
                }

                processor.setLanguageOverrideCode(langOverride);

                if (JUCEApplication::isStandaloneApp()) {
                    if (saveSettingsIfNeeded) {
                        saveSettingsIfNeeded();
                    }
                    Timer::callAfterDelay(500, [] {
                        JUCEApplication::getInstance()->quit();
                    });
                }
            }
        }));
    }

}

void OptionsView::chooseRecDirBrowser()
{
    SafePointer<OptionsView> safeThis (this);

    File recdir;
    if (processor.getDefaultRecordingDirectory().isLocalFile()) {
        recdir = processor.getDefaultRecordingDirectory().getLocalFile();
    }

    mFileChooser.reset(new FileChooser(TRANS("Choose the folder for new recordings"),
                                       recdir,
                                       "",
                                       true, false, getTopLevelComponent()));


    int modes = FileBrowserComponent::canSelectDirectories | FileBrowserComponent::openMode;
    mFileChooser->launchAsync (modes,
                               [safeThis] (const FileChooser& chooser) mutable
                               {
        auto results = chooser.getURLResults();
        if (safeThis != nullptr && results.size() > 0)
        {
            auto url = results.getReference (0);

            DBG("Chose directory: " <<  url.toString(false));

#if JUCE_ANDROID
            auto docdir = AndroidDocument::fromTree(url);
            if (!docdir.hasValue()) {
                docdir = AndroidDocument::fromFile(url.getLocalFile());
            }
            
            if (docdir.hasValue()) {
                AndroidDocumentPermission::takePersistentReadWriteAccess(url);
                if (docdir.getInfo().isDirectory()) {
                    safeThis->processor.setDefaultRecordingDirectory(url);
                }
            }
#else
            if (url.isLocalFile()) {
                File lfile = url.getLocalFile();
                if (lfile.isDirectory()) {
                    safeThis->processor.setDefaultRecordingDirectory(url);
                } else {
                    auto parurl = URL(lfile.getParentDirectory());
                    safeThis->processor.setDefaultRecordingDirectory(parurl);
                }

            }
#endif

            safeThis->updateState();

        }

        if (safeThis) {
            safeThis->mFileChooser.reset();
        }

    }, nullptr);

}



void OptionsView::showPopTip(const String & message, int timeoutMs, Component * target, int maxwidth)
{
    popTip.reset(new BubbleMessageComponent());
    popTip->setAllowedPlacement(BubbleComponent::above);
    
    if (target) {
        if (auto * parent = target->findParentComponentOfClass<AudioProcessorEditor>()) {
            parent->addChildComponent (popTip.get());
        } else {
            addChildComponent(popTip.get());            
        }
    }
    else {
        addChildComponent(popTip.get());
    }
    
    AttributedString text(message);
    text.setJustification (Justification::centred);
    text.setColour (findColour (TextButton::textColourOffId));
    text.setFont(Font(12 * SonoLookAndFeel::getFontScale()));
    if (target) {
        popTip->showAt(target, text, timeoutMs);
    }
    else {
        juce::Rectangle<int> topbox(getWidth()/2 - maxwidth/2, 0, maxwidth, 2);
        popTip->showAt(topbox, text, timeoutMs);
    }
    popTip->toFront(false);
    //AccessibilityHandler::postAnnouncement(message, AccessibilityHandler::AnnouncementPriority::high);
}

void OptionsView::paint(Graphics & g)
{
    /*
    //g.fillAll (Colours::black);
    juce::Rectangle<int> bounds = getLocalBounds();

    bounds.reduce(1, 1);
    bounds.removeFromLeft(3);
    
    g.setColour(TwTheme::tint(bgColor));
    g.fillRoundedRectangle(bounds.toFloat(), 6.0f);
    g.setColour(outlineColor);
    g.drawRoundedRectangle(bounds.toFloat(), 6.0f, 0.5f);
*/
}



// TW270: the Hidden chat list in Options: one button per hidden player ("Name  x"); clicking it shows their chat again
void OptionsView::twRefreshHiddenChat()
{
    StringArray names = processor.getHiddenChatNames();
    names.removeEmptyStrings();
    if (names == mHiddenChatShown) return;
    const bool rowsChanged = jmax(1, names.size()) != jmax(1, mHiddenChatButtons.size()) || mHiddenChatShown == StringArray { "-" };
    mHiddenChatShown = names;
    mHiddenChatButtons.clear();
    if (names.isEmpty()) {
        auto * b = mHiddenChatButtons.add(new TextButton(TRANS("nobody")));
        b->setAlpha(0.6f);                            // (just words - a disabled button didn't show at all)
        b->setInterceptsMouseClicks(false, false);
        b->setLookAndFeel(&smallLNF);
        mHiddenChatList->addAndMakeVisible(b);
    }
    for (auto & n : names) {
        auto * b = mHiddenChatButtons.add(new TextButton(n + String(CharPointer_UTF8("   \xc3\x97"))));
        b->setTooltip(TRANS("Show chat from ") + n + TRANS(" again"));
        b->setLookAndFeel(&smallLNF);
        b->onClick = [this, n] { twTestUnhideChat(n); };
        mHiddenChatList->addAndMakeVisible(b);
    }
    std::cout << "HIDECHAT Options list: " << (names.isEmpty() ? String("nobody") : names.joinIntoString(", ")) << std::endl;
    if (rowsChanged) { updateLayout(); resized(); }
    mHiddenChatList->resized();   // (places the new buttons even when the list's size didn't change)
}

void OptionsView::twTestUnhideChat (const String & name)
{
    processor.setChatHidden(name, false);
    if (saveSettingsIfNeeded) saveSettingsIfNeeded();
    // (rebuilt after this click has finished - the button being clicked is one of those replaced)
    Component::SafePointer<OptionsView> safeThis (this);
    MessageManager::callAsync([safeThis] { if (safeThis) safeThis->twRefreshHiddenChat(); });
}
