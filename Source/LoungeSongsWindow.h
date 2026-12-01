// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW136): the Sonobus Lounge Songs page in its own SonobusTW window.
//
// Clicking a song name on the page (it opens that song's PDF chart) calls the song for
// everyone in the room, like "Show everyone" in the Song window, and the chart opens for
// everyone: here in this window for you, and in everyone else's web browser (SonobusTW
// TW136 or newer, even without "Open charts automatically"). Other links on the page
// (YouTube, Ultimate Guitar, ...) open in your normal web browser and call nothing.

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "TWTheme.h"
#include "CrossPlatformUtils.h"

namespace LoungeSongs
{
    // the sites that open in a SonobusTW window (TW137: 305Keepers too)
    enum Site { lounge = 0, keepers = 1 };
    inline const char * pageUrl (Site site = lounge)
    {
        return site == keepers ? "https://305keepers.com/" : "https://ricksepulveda.com/sonobus/Frankie/loungesongs.html";
    }
    inline const char * siteName (Site site) { return site == keepers ? "305Keepers" : "Sonobus Lounge Songs"; }

    // 305Keepers: a song you SHARE on the jukebox -> its chart (the PDF itself)
    inline String keepersChartUrl (const String & artist, const String & file)
    {
        return "https://305keepers.com/pdf.php?artist=" + URL::addEscapeChars(artist, true) + "&file=" + URL::addEscapeChars(file, true);
    }
    // "All Out of Love - Air Supply" from "All Out of Love  -  Air Supply.pdf"
    inline String keepersSongName (const String & file)
    {
        String n = file.trim();
        if (n.endsWithIgnoreCase(".pdf")) n = n.dropLastCharacters(4);
        while (n.contains("  ")) n = n.replace("  ", " ");
        return n.trim().substring(0, 120);
    }
    // added to the 305Keepers page in our window: when you press SHARE, it tells SonobusTW
    // (by asking a hidden frame to load "sonobustw://share?...", which never really loads)
    inline const char * keepersHook()
    {
        return R"JS((function(){
  if (window.__twHooked || typeof window.playSong !== 'function') return;
  window.__twHooked = true;
  const original = window.playSong;
  window.playSong = function() {
    try {
      if (selectedSong && currentArtist && currentArtist !== 'RECORDINGS') {
        const f = document.createElement('iframe');
        f.style.display = 'none';
        f.src = 'sonobustw://share?artist=' + encodeURIComponent(currentArtist) + '&file=' + encodeURIComponent(selectedSong);
        document.body.appendChild(f);
        setTimeout(() => f.remove(), 1000);
      }
    } catch (e) {}
    return original.apply(this, arguments);
  };
})();)JS";
    }

    // test copies: never open a real web browser, just say what would open
    inline bool & noBrowser() { static bool b = false; return b; }
    inline void openInBrowser (const String & url)
    {
        if (noBrowser()) { std::cout << "BROWSER would open: " << URL(url).toString(true) << std::endl; return; }   // (what launchInDefaultBrowser hands over)
        URL(url).launchInDefaultBrowser();
    }

    // 305Keepers only works with "John M" in the room (TW138: only John M himself): the name is
    // "John M" once capitals, spaces, punctuation and anything in brackets are left out
    // ("John M", "JohnM", "john m.", "John M (keys)" - not "John Martin")
    inline bool isJohnM (const String & name)
    {
        String letters;
        int depth = 0;
        for (auto ch : name.toLowerCase()) {
            if (ch == '(' || ch == '[') { ++depth; continue; }
            if (ch == ')' || ch == ']') { depth = jmax(0, depth - 1); continue; }
            if (depth == 0 && CharacterFunctions::isLetterOrDigit(ch)) letters << ch;
        }
        return letters == "johnm";
    }
    inline bool johnMHere (const SonobusAudioProcessor & proc)
    {
        if (!proc.isConnectedToServer() || proc.getCurrentJoinedGroup().isEmpty()) return false;
        if (isJohnM(proc.getCurrentUsername())) return true;
        for (int i = 0; i < proc.getNumberRemotePeers(); ++i)
            if (proc.getRemotePeerConnected(i) && isJohnM(proc.getRemotePeerUserName(i))) return true;
        return false;
    }

    // test copies: treat any room as the Lounge
    inline bool & anyRoomIsLounge() { static bool b = false; return b; }

    // the PDF a chart link opens ("" = not a chart link):
    // pdfview.html?v=3&file=/sonobus/Frankie/Songs/<name>.pdf, or a .pdf link itself
    inline String chartFile (const String & url)
    {
        const URL u(url);
        if (url.containsIgnoreCase("pdfview.html")) {
            const auto names = u.getParameterNames();
            const auto values = u.getParameterValues();
            for (int i = 0; i < names.size(); ++i)
                if (names[i] == "file" && values[i].endsWithIgnoreCase(".pdf")) return values[i];
            return {};
        }
        const String path = url.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
        return path.endsWithIgnoreCase(".pdf") ? path : String();
    }

    // "867-5309 - Tommy tutone" from ".../Songs/867-5309%20-%20Tommy%20tutone.pdf"
    inline String songName (const String & file)
    {
        String name = file.fromLastOccurrenceOf("/", false, false);
        name = URL::removeEscapeChars(name);
        if (name.endsWithIgnoreCase(".pdf")) name = name.dropLastCharacters(4);
        return name.replaceCharacter('_', ' ').trim().substring(0, 120);
    }

    class Browser : public WebBrowserComponent
    {
    public:
        std::function<void (const String & url)> onChart;
        std::function<void (const String & artist, const String & file)> onShare;   // 305Keepers SHARE
        Browser() : WebBrowserComponent(WebBrowserComponent::Options{}) {}

        // runs a script in the page (Mac); false if it couldn't
        bool runJavascript (const String & js)
        {
           #if JUCE_MAC
            for (auto * ch : getChildren())
                if (auto * nv = dynamic_cast<NSViewComponent*>(ch))
                    return twRunJavascript(nv->getView(), js.toRawUTF8());
           #endif
            ignoreUnused(js);
            return false;
        }

        bool pageAboutToLoad (const String & url) override
        {
            // 305Keepers: SHARE was pressed (from our hook)
            if (url.startsWithIgnoreCase("sonobustw://share")) {
                const URL u(url);
                const auto names = u.getParameterNames();
                const auto values = u.getParameterValues();
                String artist, file;
                for (int i = 0; i < names.size(); ++i) {
                    if (names[i] == "artist") artist = values[i];
                    if (names[i] == "file") file = values[i];
                }
                if (file.isNotEmpty() && onShare) onShare(artist, file);
                return false;
            }
            // a chart opened in this same window (no new tab)
            if (url.containsIgnoreCase("pdfview.html") && chartFile(url).isNotEmpty()) {
                if (mAllowChart) { mAllowChart = false; return true; }   // the chart we're opening ourselves
                if (onChart) onChart(url);
                return false;
            }
            return true;
        }
        void newWindowAttemptingToLoad (const String & url) override
        {
            // song names open in a new tab: that's a chart click
            if (chartFile(url).isNotEmpty() && onChart) onChart(url);
            else openInBrowser(url);
        }
        void pageFinishedLoading (const String & url) override
        {
            std::cout << "LOUNGE page loaded: " << url << std::endl;
            if (url.containsIgnoreCase("305keepers.com")) {
                const bool ok = runJavascript(keepersHook());
                std::cout << "KEEPERS SHARE hook " << (ok ? "added" : "could NOT be added") << std::endl;
            }
            if (onLoaded) onLoaded(url);
        }
        void show (const String & url)
        {
            if (chartFile(url).isEmpty()) { goToURL(url); return; }
            // a chart: JUCE re-escapes every "%" in an address it loads, which would break the
            // chart's address, so jump there from a tiny page instead (its text arrives unchanged)
            mAllowChart = true;
            goToURL("data:text/html,<script>location.replace(" + JSON::toString(var(url)) + ")</script>");
        }

        std::function<void (const String & url)> onLoaded;
    private:
        bool mAllowChart = false;
    };

    class Content : public Component
    {
    public:
        Content (SonobusAudioProcessor & p, std::function<void()> called, Site s) : proc(p), onCalled(std::move(called)), site(s)
        {
            backButton.setButtonText(site == keepers ? TRANS("Reload the jukebox") : TRANS("Back to the song list"));
            backButton.onClick = [this] { browser.show(pageUrl(site)); };
            addAndMakeVisible(backButton);
            hint.setText(site == keepers ? TRANS("Pick a song, then press the red SHARE button: everyone in the room sees it and its chart opens for everyone.")
                                         : TRANS("Click a song name: everyone in the room sees it and its chart opens for everyone."), dontSendNotification);
            hint.setFont(Font(13.0f));
            hint.setColour(Label::textColourId, TwTheme::fixText(Colours::lightgrey));
            addAndMakeVisible(hint);
            if (site == lounge) browser.onChart = [this] (const String & url) { chartClicked(url); };
            if (site == keepers) browser.onShare = [this] (const String & artist, const String & file) { keepersShared(artist, file); };
            addAndMakeVisible(browser);
            browser.show(pageUrl(site));
            setSize(1000, 760);
        }

        void paint (Graphics & g) override { g.fillAll(TwTheme::tint(Colour(0xff1c1c1c))); }
        void resized() override
        {
            auto r = getLocalBounds();
            auto top = r.removeFromTop(36).reduced(6, 4);
            backButton.setBounds(top.removeFromLeft(170));
            top.removeFromLeft(10);
            hint.setBounds(top);
            browser.setBounds(r);
        }

        // a song name was clicked
        void chartClicked (const String & url)
        {
            // the same chart again within 2 s (one click reported twice): once is enough
            const double now = Time::getMillisecondCounterHiRes();
            if (url == lastChart && now - lastChartAt < 2000.0) return;
            lastChart = url; lastChartAt = now;
            const String name = songName(chartFile(url));
            const String group = proc.getCurrentJoinedGroup();
            const bool lounge = proc.isConnectedToServer() && group.isNotEmpty()
                                && (anyRoomIsLounge() || group.trim().equalsIgnoreCase("lounge") || group.trim().equalsIgnoreCase("the lounge"));
            std::cout << "LOUNGE chart clicked: \"" << name << "\" " << url << (lounge ? " (calling it for everyone)" : " (not in the Lounge: just opening it)") << std::endl;
            if (lounge && name.isNotEmpty()) {
                SonobusAudioProcessor::SongCard c;
                c.title = name;
                c.link = url;
                c.openAll = true;
                proc.callSong(c);
                if (onCalled) onCalled();
            }
            // you see the chart here (after this click has finished)
            SafePointer<Content> safeThis(this);
            MessageManager::callAsync([safeThis, url] { if (safeThis) safeThis->browser.show(url); });
        }

        // 305Keepers: SHARE pressed on the jukebox (it shows the chart there for you, as usual)
        void keepersShared (const String & artist, const String & file)
        {
            const String url = keepersChartUrl(artist, file);
            const double now = Time::getMillisecondCounterHiRes();
            if (url == lastChart && now - lastChartAt < 2000.0) return;
            lastChart = url; lastChartAt = now;
            const String name = keepersSongName(file);
            const bool inRoom = johnMHere(proc);
            std::cout << "KEEPERS shared: \"" << name << "\" (" << artist << ") " << url << (inRoom ? " (John M is here: calling it for everyone)" : " (no John M in the room: nothing called)") << std::endl;
            if (!inRoom || name.isEmpty()) return;
            SonobusAudioProcessor::SongCard c;
            c.title = name;
            c.link = url;
            c.openAll = true;
            proc.callSong(c);
            if (onCalled) onCalled();
        }

        Browser & getBrowser() { return browser; }

    private:
        SonobusAudioProcessor & proc;
        std::function<void()> onCalled;
        Site site;
        TextButton backButton;
        Label hint;
        String lastChart;
        double lastChartAt = 0.0;
        Browser browser;
    };

    class Window : public DocumentWindow
    {
    public:
        Window (SonobusAudioProcessor & p, std::function<void()> called, Site s)
            : DocumentWindow(siteName(s), TwTheme::tint(Colour(0xff1c1c1c)), DocumentWindow::allButtons), site(s)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(new Content(p, std::move(called), s), true);
            setResizable(true, false);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }
        void closeButtonPressed() override;
        Content * content() { return dynamic_cast<Content*>(getContentComponent()); }
        const Site site;
    };

    inline std::unique_ptr<Window> & window (Site site = lounge)
    {
        static std::unique_ptr<Window> w[2];
        return w[site == keepers ? 1 : 0];
    }
    inline void Window::closeButtonPressed() { const Site s = site; MessageManager::callAsync([s] { window(s).reset(); }); }

    // opens the site's window (or brings it to the front)
    inline void open (SonobusAudioProcessor & p, std::function<void()> called, Site site = lounge)
    {
        if (window(site) == nullptr) window(site) = std::make_unique<Window>(p, std::move(called), site);
        window(site)->toFront(true);
    }
    // the app is closing (or the editor going away): close them
    inline void close() { window(lounge).reset(); window(keepers).reset(); }
}
