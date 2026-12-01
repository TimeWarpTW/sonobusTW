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

namespace LoungeSongs
{
    inline const char * pageUrl() { return "https://ricksepulveda.com/sonobus/Frankie/loungesongs.html"; }

    // test copies: never open a real web browser, just say what would open
    inline bool & noBrowser() { static bool b = false; return b; }
    inline void openInBrowser (const String & url)
    {
        if (noBrowser()) { std::cout << "BROWSER would open: " << URL(url).toString(true) << std::endl; return; }   // (what launchInDefaultBrowser hands over)
        URL(url).launchInDefaultBrowser();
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
        Browser() : WebBrowserComponent(WebBrowserComponent::Options{}) {}

        bool pageAboutToLoad (const String & url) override
        {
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
        Content (SonobusAudioProcessor & p, std::function<void()> called) : proc(p), onCalled(std::move(called))
        {
            backButton.setButtonText(TRANS("Back to the song list"));
            backButton.onClick = [this] { browser.show(pageUrl()); };
            addAndMakeVisible(backButton);
            hint.setText(TRANS("Click a song name: everyone in the room sees it and its chart opens for everyone."), dontSendNotification);
            hint.setFont(Font(13.0f));
            hint.setColour(Label::textColourId, TwTheme::fixText(Colours::lightgrey));
            addAndMakeVisible(hint);
            browser.onChart = [this] (const String & url) { chartClicked(url); };
            addAndMakeVisible(browser);
            browser.show(pageUrl());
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

        Browser & getBrowser() { return browser; }

    private:
        SonobusAudioProcessor & proc;
        std::function<void()> onCalled;
        TextButton backButton;
        Label hint;
        String lastChart;
        double lastChartAt = 0.0;
        Browser browser;
    };

    class Window : public DocumentWindow
    {
    public:
        Window (SonobusAudioProcessor & p, std::function<void()> called)
            : DocumentWindow("Sonobus Lounge Songs", TwTheme::tint(Colour(0xff1c1c1c)), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(new Content(p, std::move(called)), true);
            setResizable(true, false);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }
        void closeButtonPressed() override;
        Content * content() { return dynamic_cast<Content*>(getContentComponent()); }
    };

    inline std::unique_ptr<Window> & window() { static std::unique_ptr<Window> w; return w; }
    inline void Window::closeButtonPressed() { MessageManager::callAsync([] { window().reset(); }); }

    // opens the window (or brings it to the front)
    inline void open (SonobusAudioProcessor & p, std::function<void()> called)
    {
        if (window() == nullptr) window() = std::make_unique<Window>(p, std::move(called));
        window()->toFront(true);
    }
    // the app is closing (or the editor going away): close it
    inline void close() { window().reset(); }
}
