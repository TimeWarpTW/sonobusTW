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
}
#endif
