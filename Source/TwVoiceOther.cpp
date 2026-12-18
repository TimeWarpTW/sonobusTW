// SonobusTW (TW304): no voice input on this platform (the Mac's is in TwVoiceMac.mm)
#include "TwVoice.h"

#if ! JUCE_MAC
namespace TwVoice
{
    bool available() { return false; }
    void start (const juce::StringArray &, std::function<void (const juce::String &, bool)>, std::function<void (const juce::String &)> onEnd)
    {
        if (onEnd) onEnd ("Saying a song's name works on a Mac only.");
    }
    void stop() {}
    bool listening() { return false; }
    bool hearing() { return false; }
    void setFindListening (bool) {}
    bool findListening() { return false; }
    std::function<void (const juce::String &)> & onFind() { static std::function<void (const juce::String &)> f; return f; }
    std::function<juce::StringArray()> & findHints() { static std::function<juce::StringArray()> f; return f; }
    juce::String findStatus() { return "Mac only"; }
    void listenForView (int) {}
    std::function<void()> & onView() { static std::function<void()> f; return f; }
    void listenForChoice (int, int) {}
    void stopChoice() {}
    std::function<void (int)> & onChoice() { static std::function<void (int)> f; return f; }
    std::function<void()> & onCloseChart() { static std::function<void()> f; return f; }
    static juce::String lang;
    void setLanguage (const juce::String & c) { lang = c; }
    juce::String language() { return lang; }
    juce::StringArray languageCodes() { return { "en", "es", "it", "de", "fr", "nl" }; }
    juce::String languageName (const juce::String & c) { return c == "es" ? juce::String (juce::CharPointer_UTF8 ("Espa\xc3\xb1ol")) : c == "it" ? juce::String ("Italiano") : c == "de" ? juce::String ("Deutsch") : c == "fr" ? juce::String (juce::CharPointer_UTF8 ("Fran\xc3\xa7" "ais")) : c == "nl" ? juce::String ("Nederlands") : juce::String ("English"); }
}
#endif
