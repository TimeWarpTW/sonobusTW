// SonobusTW (TW304): say a song's name instead of typing it (Call a song's microphone button).
// Mac only: Apple's own speech recognition (on this computer when it can), from the Mac's default microphone.
// Everything is called and answered on the message thread.
#pragma once

#include <JuceHeader.h>

namespace TwVoice
{
    // true on Macs (the button shows); false elsewhere
    bool available();

    // starts listening. onText: the words so far (final = the last, after stop()); onEnd: finished
    // (error empty) or couldn't listen (error says why, in plain words). hints: song titles it should expect.
    void start (const juce::StringArray & hints,
                std::function<void (const juce::String & text, bool final)> onText,
                std::function<void (const juce::String & error)> onEnd);

    // stops listening: the last words come as onText(..., true), then onEnd
    void stop();

    bool listening();

    // true once it is actually hearing (permission given, microphone on)
    bool hearing();

    // TW304: always listening for "find" + a song's name (the "Listen for find" setting). The microphone
    // button above takes over while it's in use, then this carries on.
    void setFindListening (bool on);
    bool findListening();
    std::function<void (const juce::String & song)> & onFind();   // heard "find <song>" (message thread)
    std::function<juce::StringArray()> & findHints();             // song titles to expect
    juce::String findStatus();                                     // what it's doing / why it can't (plain words)

    // TW305: for a while after a song lands in Call a song by voice, "view" presses its green button
    void listenForView (int seconds);
    std::function<void()> & onView();

    // TW311: while Call a song's "Which one?" list (count songs) is open after a voice call, "third choice",
    // "number 3", "option 3", "third" ... picks that one: onChoice(n), n counted from 1. stopChoice: the list closed
    void listenForChoice (int count, int seconds);
    void stopChoice();
    std::function<void (int n)> & onChoice();

    // TW318: the language listened for: "" or "en" English, "es" Spanish, "it" Italian, "de" German, "fr" French,
    // "nl" Dutch. The command words of all six are understood whichever is chosen (find/busca/cerca/such/cherche/zoek ...)
    void setLanguage (const juce::String & code);
    juce::String language();
    juce::StringArray languageCodes();               // the choices, in menu order
    juce::String languageName (const juce::String & code);   // in its own language ("Español")

    // TW312: while "Listen for find" is on, "close chart" said: onCloseChart() (it decides if there's a chart to close)
    std::function<void()> & onCloseChart();
}
