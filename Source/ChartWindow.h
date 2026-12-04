// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW174): where song charts show up - your web browser (as before), or a
// SonobusTW Chart window (with "Open in web browser" at the top). The song card's orange
// button closes the Chart window ("Close Chart") and opens it again ("Open Chart").

#pragma once

#include <JuceHeader.h>
#include "TWTheme.h"

namespace ChartView
{
    // test copies: never open a real web browser, just say what would open
    inline bool & noBrowser() { static bool b = false; return b; }
    inline void openInBrowser (const String & url)
    {
        if (noBrowser()) { std::cout << "BROWSER would open: " << URL(url).toString(true) << std::endl; return; }   // (what launchInDefaultBrowser hands over)
        URL(url).launchInDefaultBrowser();
    }

    // true = charts show in the SonobusTW Chart window (a setting, kept in step by the editor)
    inline bool & inApp() { static bool b = false; return b; }

    // the last chart shown in the Chart window: where it is now (after any clicks) and its song
    struct Last { String url, title; };
    inline Last & last() { static Last l; return l; }

    // called when the Chart window opens or closes (the song card's button follows it)
    inline std::function<void()> & onChanged() { static std::function<void()> f; return f; }
    inline void changed() { if (auto & f = onChanged()) f(); }

    class Browser : public WebBrowserComponent
    {
    public:
        Browser() : WebBrowserComponent(WebBrowserComponent::Options{}) {}
        void show (const String & url)
        {
            // JUCE re-escapes every "%" in an address it loads (that breaks some chart
            // addresses), so jump there from a tiny page instead (its text arrives unchanged)
            goToURL("data:text/html,<script>location.replace(" + JSON::toString(var(url)) + ")</script>");
        }
        void pageFinishedLoading (const String & url) override
        {
            if (url.startsWithIgnoreCase("http")) {
                last().url = url;   // "Open in web browser" opens what you're looking at
                std::cout << "CHART window loaded: " << url << std::endl;
            }
        }
        // links that want a new tab/window open in your web browser
        void newWindowAttemptingToLoad (const String & url) override { openInBrowser(url); }
    };

    class Content : public Component
    {
    public:
        Content()
        {
            title.setFont(Font(16.0f, Font::bold));
            title.setColour(Label::textColourId, Colour(0xffe8a33d));
            addAndMakeVisible(title);
            webButton.setButtonText(TRANS("Open in web browser"));
            webButton.setTooltip(TRANS("Show this chart in your normal web browser instead"));
            webButton.onClick = [] { if (last().url.isNotEmpty()) openInBrowser(last().url); };
            addAndMakeVisible(webButton);
            addAndMakeVisible(browser);
            setSize(900, 1000);
        }
        void show (const String & url, const String & songTitle)
        {
            title.setText(songTitle, dontSendNotification);
            browser.show(url);
        }
        void resized() override
        {
            auto r = getLocalBounds();
            auto top = r.removeFromTop(36).reduced(8, 4);
            webButton.setBounds(top.removeFromRight(160));
            top.removeFromRight(8);
            title.setBounds(top);
            browser.setBounds(r);
        }
        void paint (Graphics & g) override { g.fillAll(TwTheme::tint(Colour(0xff22344a))); }
    private:
        Label title;
        TextButton webButton;
        Browser browser;
    };

    class Window : public DocumentWindow
    {
    public:
        Window() : DocumentWindow(TRANS("SonobusTW Chart"), TwTheme::tint(Colour(0xff1c1c1c)), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(new Content(), true);
            setResizable(true, false);
            // fit the screen it opens on
            if (auto * d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
                const auto area = d->userArea;
                centreWithSize(jmin(getWidth(), area.getWidth() - 40), jmin(getHeight(), area.getHeight() - 40));
            }
            else centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }
        void closeButtonPressed() override;
        Content * content() { return dynamic_cast<Content*>(getContentComponent()); }
    };

    inline std::unique_ptr<Window> & window() { static std::unique_ptr<Window> w; return w; }
    inline bool isOpen() { return window() != nullptr; }

    inline void close()
    {
        if (!isOpen()) return;
        std::cout << "CHART window closed" << std::endl;
        MessageManager::callAsync([] { window().reset(); changed(); });
    }
    inline void Window::closeButtonPressed() { close(); }

    // shows a chart in the Chart window (opening it), whatever the setting
    inline void showInWindow (const String & url, const String & songTitle)
    {
        if (url.isEmpty()) return;
        std::cout << "CHART window shows \"" << songTitle << "\": " << url << std::endl;
        last().url = url;
        last().title = songTitle;
        const bool wasOpen = isOpen();
        if (!wasOpen) window() = std::make_unique<Window>();
        window()->setName(songTitle.isNotEmpty() ? TRANS("SonobusTW Chart") + " - " + songTitle : TRANS("SonobusTW Chart"));
        if (auto * c = window()->content()) c->show(url, songTitle);
        window()->toFront(true);
        if (!wasOpen) changed();
    }

    // opens a song's chart: in the Chart window or your web browser (the setting)
    inline void open (const String & url, const String & songTitle)
    {
        if (inApp()) showInWindow(url, songTitle);
        else openInBrowser(url);
    }
}
