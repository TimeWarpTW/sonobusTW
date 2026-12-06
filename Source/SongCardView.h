// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW "Now Playing": the song card at the top of the window, and the window
// for calling a song (with suggestions from songs called before, and tonight's list).

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "RealBook.h"
#include "TWTheme.h"
#include "LoungeSongsWindow.h"
#include "SongSearch.h"
#include "SongRequestBox.h"

// Ultimate Guitar's search page for a song title
inline URL songSearchUrl (const String & title)
{
    return URL("https://www.ultimate-guitar.com/search.php").withParameter("search_type", "title").withParameter("value", title.trim());
}

// Opens the chart for a song: its pasted link; for a jazz card the Real Book page in your key;
// otherwise a search on Ultimate Guitar.
inline void openSongChart (const SonobusAudioProcessor::SongCard & card, int key)
{
    // TW174: in your web browser or the SonobusTW Chart window (the setting)
    const String t = card.title;
    if (card.link.isNotEmpty()) ChartView::open(card.link, t);
    else if (card.jazz) RealBook::resolve(card.title, key, [t] (const String & url) { ChartView::open(url, t); });
    else if (card.title.isNotEmpty()) ChartView::open(songSearchUrl(card.title).toString(true), t);
}

// The card shown at the top of the window.
class SongBanner : public Component, public SettableTooltipClient
{
public:
    std::function<void()> onClick;
    std::function<void()> onClose;   // TW154: the x - hides the card (it shows again when a song is called)
    std::function<void()> onRequests;   // TW190: Requests (N) - the leader's request list
    SonobusAudioProcessor * proc = nullptr;

    SongBanner()
    {
        closeButton.setButtonText(String(CharPointer_UTF8("\xc3\x97")));   // x
        closeButton.setTooltip(TRANS("Hide the song card (it shows again when someone calls a song)"));
        closeButton.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible(closeButton);

        linkButton.setColour(TextButton::buttonColourId, Colour(0xffe8a33d));
        linkButton.setColour(TextButton::textColourOffId, Colours::black);
        linkButton.onClick = [this] { chartButtonClicked(); };
        addChildComponent(linkButton);

        callButton.setButtonText(TRANS("Call song"));
        callButton.setTooltip(TRANS("Type the song you're about to play - everyone in the room sees it."));
        callButton.onClick = [this] { if (onClick) onClick(); };
        callButton.setColour(TextButton::buttonColourId, Colour(0xff48f773).withAlpha(0.85f));   // green, like Jamulus Mode
        callButton.setColour(TextButton::textColourOffId, Colours::black);
        addAndMakeVisible(callButton);

        // TW190: song requests waiting (only the leader gets them)
        requestsButton.setColour(TextButton::buttonColourId, Colour(0xff5b8fd6));
        requestsButton.setColour(TextButton::textColourOffId, Colours::white);
        requestsButton.setTooltip(TRANS("Songs people have asked you to play - click to see them and call one."));
        requestsButton.onClick = [this] { if (onRequests) onRequests(); };
        addChildComponent(requestsButton);

        // Real Book key (your own): picking one opens the chart in that key
        for (int k = 0; k < 4; ++k) {
            auto * b = keyButtons.add(new TextButton(RealBook::keyLabel(k)));
            b->setClickingTogglesState(false);
            b->setColour(TextButton::buttonOnColourId, Colour(0xffe8a33d));
            b->setColour(TextButton::textColourOnId, Colours::black);
            b->setTooltip(TRANS("Real Book chart in ") + RealBook::keyLabel(k) + " (" + RealBook::keyHint(k) + ")");
            b->onClick = [this, k] {
                if (proc) proc->setSongJazzKey(k);
                updateKeyButtons();
                openChart();
            };
            addChildComponent(b);
        }
    }

    void openChart() { openSongChart(card, proc ? proc->getSongJazzKey() : 0); }

    // TW174: the orange button - with the SonobusTW Chart window open: Close Chart; after closing
    // it: Open Chart (the same page again); otherwise open/find the chart
    bool chartWindowShowsCard() const { return ChartView::last().title == card.title && card.title.isNotEmpty(); }
    void chartButtonClicked()
    {
        if (ChartView::isOpen()) { ChartView::close(); return; }
        if (ChartView::inApp() && chartWindowShowsCard() && ChartView::reshow()) return;
        openChart();
    }
    String chartButtonText() const { return linkButton.getButtonText(); }
    // TW190: how many song requests are waiting (0 hides the button)
    void setRequestCount (int n)
    {
        requestsButton.setButtonText(TRANS("Requests (") + String(n) + ")");
        requestsButton.setVisible(n > 0);
        resized();
        repaint();
    }
    String requestsButtonText() const { return requestsButton.isVisible() ? requestsButton.getButtonText() : String(); }
    Component * requestsButtonComponent() { return &requestsButton; }
    void updateChartButton()
    {
        const auto & c = card;
        if (ChartView::isOpen()) {
            linkButton.setButtonText(TRANS("Close Chart"));
            linkButton.setTooltip(TRANS("Close the SonobusTW Chart window"));
        }
        else if (ChartView::inApp() && chartWindowShowsCard()) {
            linkButton.setButtonText(TRANS("Open Chart"));
            linkButton.setTooltip(TRANS("Show the chart again in the SonobusTW Chart window"));
        }
        else {
            // a link: open it; jazz: the Real Book page; otherwise search Ultimate Guitar for the title
            linkButton.setButtonText(c.link.isNotEmpty() || c.jazz ? TRANS("Open Chart") : TRANS("Find Chart"));
            linkButton.setTooltip(c.link.isNotEmpty() ? c.link
                                  : c.jazz ? TRANS("The Real Book chart (realbook.site) in your key")
                                  : TRANS("Search Ultimate Guitar for \"") + c.title + "\"");
        }
    }

    void setCard (const SonobusAudioProcessor::SongCard & c)
    {
        card = c;
        setTooltip(c.isEmpty() ? TRANS("Click to call a song") : TRANS("Click to call the next song"));
        updateChartButton();
        linkButton.setVisible(!c.isEmpty());
        updateKeyButtons();
        resized();
        repaint();
    }

    void updateKeyButtons()
    {
        const bool show = card.jazz && card.link.isEmpty() && !card.isEmpty();
        const int key = proc ? proc->getSongJazzKey() : 0;
        for (int k = 0; k < keyButtons.size(); ++k) {
            keyButtons[k]->setVisible(show);
            keyButtons[k]->setToggleState(k == key, dontSendNotification);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8, 7);
        closeButton.setBounds(r.removeFromRight(24));
        r.removeFromRight(6);
        callButton.setBounds(r.removeFromRight(84));
        r.removeFromRight(6);
        linkButton.setBounds(r.removeFromRight(104));
        r.removeFromRight(6);
        if (requestsButton.isVisible()) { requestsButton.setBounds(r.removeFromRight(104)); r.removeFromRight(6); }   // TW190
        for (int k = keyButtons.size(); --k >= 0;) {
            keyButtons[k]->setBounds(r.removeFromRight(k == 3 ? 58 : 36));
            r.removeFromRight(2);
        }
    }

    void paint (Graphics & g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(TwTheme::tint(Colour(0xff22344a)));   // SonobusTW: follows the theme
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(Colour(0xffe8a33d));
        g.drawRoundedRectangle(r, 6.0f, 1.5f);

        auto area = getLocalBounds().reduced(12, 2);
        area.removeFromRight(callButton.getWidth() + 6 + closeButton.getWidth() + 6);
        if (linkButton.isVisible()) area.removeFromRight(linkButton.getWidth() + 8);
        if (requestsButton.isVisible()) area.removeFromRight(requestsButton.getWidth() + 6);   // TW190
        if (keyButtons[0]->isVisible()) area.removeFromRight(4 * 38 + 22 + 6);

        if (card.isEmpty()) {
            g.setFont(Font(15.0f));
            g.setColour (TwTheme::fixText(Colours::lightgrey));
            g.drawFittedText(String(CharPointer_UTF8("\xe2\x99\xab  ")) + TRANS("No song called yet - click here to call one"),
                             area, Justification::centredLeft, 1);
            return;
        }

        // right side: who called it, and when
        String who;
        who << TRANS("called by ") << card.by;
        if (card.at > 0) who << "  " << Time(card.at).toString(false, true, false, false);
        g.setFont(Font(12.0f));
        g.setColour (TwTheme::fixText(Colours::lightgrey));
        const int whoW = jmin(area.getWidth() / 3, g.getCurrentFont().getStringWidth(who) + 6);
        g.drawFittedText(who, area.removeFromRight(whoW), Justification::centredRight, 2);

        AttributedString as;
        as.setWordWrap(AttributedString::none);
        as.append(String(CharPointer_UTF8("\xe2\x99\xab  ")), Font(19.0f), Colour(0xffe8a33d));
        as.append(card.title, Font(19.0f, Font::bold), TwTheme::fixText(Colours::white));
        const String kt = card.keyTempoText();
        if (kt.isNotEmpty()) as.append("   " + kt, Font(17.0f, Font::bold), Colour(0xffe8a33d));
        if (card.notes.isNotEmpty()) as.append("   " + card.notes, Font(14.0f), TwTheme::fixText(Colours::lightgrey));
        as.setJustification(Justification::centredLeft);
        as.draw(g, area.toFloat());
    }

    void mouseUp (const MouseEvent & e) override
    {
        if (e.mouseWasClicked() && onClick) onClick();
    }

private:
    SonobusAudioProcessor::SongCard card;
    TextButton linkButton, callButton, closeButton;
    TextButton requestsButton;   // TW190
    OwnedArray<TextButton> keyButtons;
};


// TW190: the leader's song requests - the songs people asked for, most asked first.
// "Call it" calls the song for everyone (its chart pops up for them); x takes it off the list.
class SongRequestsPanel : public Component, private Timer
{
public:
    SongRequestsPanel (SonobusAudioProcessor & p, std::function<void()> called) : proc(p), onCalled(std::move(called))
    {
        title.setText(TRANS("Song requests"), dontSendNotification);
        title.setFont(Font(15.0f, Font::bold));
        addAndMakeVisible(title);
        help.setText(TRANS("Only you see these. Songs asked for by more people are at the top."), dontSendNotification);
        help.setFont(Font(13.0f));
        addAndMakeVisible(help);
        model.owner = this;
        list.setModel(&model);
        list.setRowHeight(40);
        list.setColour(ListBox::backgroundColourId, Colour(0x33000000));
        addAndMakeVisible(list);
        refresh();
        startTimer(1000);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(10);
        title.setBounds(r.removeFromTop(22));
        help.setBounds(r.removeFromTop(20));
        r.removeFromTop(6);
        list.setBounds(r);
    }

    void refresh()
    {
        requests = proc.getSongRequests();
        shownCount = proc.getSongRequestCount();
        list.updateContent();
        list.repaint();
        setSize(480, 74 + 40 * jlimit(2, 8, requests.size()));
    }

    void callRow (int row)
    {
        if (!isPositiveAndBelow(row, requests.size())) return;
        auto c = requests.getReference(row).song;
        c.openAll = true;   // its chart pops up for everyone
        std::cout << "REQUEST calling \"" << c.title << "\" (asked by " << requests.getReference(row).from.joinIntoString(", ") << ")" << std::endl;
        proc.callSong(c);   // (takes it off the list)
        if (onCalled) onCalled();
        openSongChart(proc.getNowPlaying(), proc.getSongJazzKey());   // and for you
        if (auto * box = findParentComponentOfClass<CallOutBox>()) box->dismiss();
    }
    void dismissRow (int row)
    {
        if (!isPositiveAndBelow(row, requests.size())) return;
        proc.dismissSongRequest(requests.getReference(row).song.title);
        refresh();
    }

private:
    void timerCallback() override
    {
        if (proc.getSongRequestCount() != shownCount || ++ticks % 30 == 0) refresh();   // (and the "ago" times)
    }

    static String ago (int64 at)
    {
        const int mins = (int) ((Time::currentTimeMillis() - at) / 60000);
        return mins < 1 ? TRANS("just now") : String(mins) + TRANS(" min ago");
    }

    struct Model : public ListBoxModel {
        SongRequestsPanel * owner = nullptr;
        int getNumRows() override { return jmax(1, owner->requests.size()); }
        void paintListBoxItem (int row, Graphics & g, int w, int h, bool) override
        {
            if (owner->requests.isEmpty()) {
                g.setColour (TwTheme::fixText(Colours::lightgrey));
                g.setFont(Font(14.0f));
                g.drawText(TRANS("No requests right now."), 8, 0, w - 16, h, Justification::centredLeft);
                return;
            }
            if (!isPositiveAndBelow(row, owner->requests.size())) return;
            const auto & r = owner->requests.getReference(row);
            // the buttons on the right: Call it, x
            auto area = Rectangle<int>(0, 0, w, h);
            auto x = area.removeFromRight(30).reduced(3, 9);
            area.removeFromRight(4);
            auto call = area.removeFromRight(74).reduced(0, 7);
            g.setColour(Colour(0xff48f773).withAlpha(0.85f));
            g.fillRoundedRectangle(call.toFloat(), 4.0f);
            g.setColour(Colours::black);
            g.setFont(Font(13.0f, Font::bold));
            g.drawText(TRANS("Call it"), call, Justification::centred);
            g.setColour (TwTheme::fixText(Colours::lightgrey));
            g.setFont(Font(16.0f));
            g.drawText(String(CharPointer_UTF8("\xc3\x97")), x, Justification::centred);
            area.removeFromRight(8);
            area.removeFromLeft(8);
            // the song, then who asked
            const int people = r.from.size();
            g.setColour (TwTheme::fixText(Colours::white));
            g.setFont(Font(15.0f, Font::bold));
            g.drawFittedText(r.song.title, area.removeFromTop(h / 2 + 2).withTrimmedTop(3), Justification::bottomLeft, 1);
            String who = (people > 1 ? String(people) + TRANS(" people: ") : String()) + r.from.joinIntoString(", ") + "  " + String(CharPointer_UTF8("\xc2\xb7")) + "  " + ago(r.firstAt);
            const String kt = r.song.keyTempoText();
            if (kt.isNotEmpty()) who << "  " << String(CharPointer_UTF8("\xc2\xb7")) << "  " << kt;
            g.setColour(people > 1 ? Colour(0xffe8a33d) : TwTheme::fixText(Colours::lightgrey));
            g.setFont(Font(12.5f));
            g.drawFittedText(who, area, Justification::topLeft, 1);
        }
        void listBoxItemClicked (int row, const MouseEvent & e) override
        {
            const int w = owner->list.getVisibleRowWidth();
            if (e.x >= w - 32) owner->dismissRow(row);
            else if (e.x >= w - 32 - 4 - 76) owner->callRow(row);
        }
    } model;

    SonobusAudioProcessor & proc;
    std::function<void()> onCalled;
    Array<SonobusAudioProcessor::SongRequest> requests;
    Label title, help;
    ListBox list;
    int shownCount = -1, ticks = 0;
};


// The window that opens from the Song button.
// the sites in the "Browse a list..." menu (name, web page)
// Sonobus Lounge Songs only works in a session called "Lounge" or "The Lounge" (any capitals) (TW135)
inline bool isLoungeSession (const String & group)
{
    const String g = group.trim();
    if (LoungeSongs::anyRoomIsLounge() && g.isNotEmpty()) return true;   // test copies
    return g.equalsIgnoreCase("lounge") || g.equalsIgnoreCase("the lounge");
}

inline const std::vector<std::pair<String, String>> & songSites()
{
    static const std::vector<std::pair<String, String>> sites {
        { "Sonobus Lounge Songs", "https://ricksepulveda.com/sonobus/Frankie/loungesongs.html" },
        { "305Keepers",           "https://305keepers.com/" },
        { "NJAMP",                "https://njamp.us/" },   // TW139: opens in your web browser
    };
    return sites;
}

class SongPanel : public Component, private TextEditor::Listener
{
public:
    SongPanel (SonobusAudioProcessor & p, std::function<void()> called) : proc(p), onCalled(std::move(called))
    {
        // songs called since the app opened, the most recent on top
        const auto log = proc.getSongLog();
        for (int i = log.size(); --i >= 0;) recent.add(log.getReference(i));

        title.setText(TRANS("Call a song"), dontSendNotification);
        title.setFont(Font(15.0f, Font::bold));
        addAndMakeVisible(title);
        help.setText(TRANS("Everyone sees it at the top of their window (regular SonoBus: as a chat line)."), dontSendNotification);
        help.setFont(Font(13.0f));
        help.setJustificationType(Justification::topLeft);
        addAndMakeVisible(help);

        setupEditor(titleEdit, TRANS("Song title (or just paste a link below)"));
        setupEditor(keyEdit, TRANS("Key (e.g. Cm)"));
        setupEditor(tempoEdit, TRANS("Tempo"));
        setupEditor(notesEdit, TRANS("Note (e.g. capo 3, start at the bridge)"));
        // TW165: the song title box is bigger and tinted so it stands out
        titleEdit.setFont(Font(20.0f));
        titleEdit.setIndents(8, 8);
        titleEdit.setColour(TextEditor::backgroundColourId, Colour(0xff23354f));
        titleEdit.setColour(TextEditor::outlineColourId, Colour(0xffe8a33d).withAlpha(0.7f));
        titleEdit.setColour(TextEditor::focusedOutlineColourId, Colour(0xffe8a33d));
        tempoEdit.setInputRestrictions(12);
        keyEdit.setInputRestrictions(20);
        titleEdit.setInputRestrictions(120);
        notesEdit.setInputRestrictions(200);
        setupEditor(linkEdit, String(CharPointer_UTF8("\xe2\x80\xa6")) + TRANS("or paste a chart or Google folder link"));
        linkEdit.setInputRestrictions(300);
        // TW165: two buttons instead of Find + a "Show everyone" tick box:
        // "Play for everyone" calls the song for the room (its chart pops up for everyone),
        // "Just show me" only opens the chart for you.
        findButton.setButtonText(String(CharPointer_UTF8("\xe2\x96\xb6 ")) + TRANS("Play for everyone"));
        findButton.onClick = [this] { go(true); };
        findButton.setColour(TextButton::buttonColourId, Colour(0xff48f773).withAlpha(0.85f));   // green, like Jamulus Mode
        findButton.setColour(TextButton::textColourOffId, Colours::black);
        findButton.setConnectedEdges(Button::ConnectedOnRight);
        addAndMakeVisible(findButton);
        // TW170: the arrow on Play for everyone: a menu with "Random pick"
        playArrow.setButtonText(String(CharPointer_UTF8("\xe2\x96\xbe")));
        playArrow.setTooltip(TRANS("More: Random pick"));
        playArrow.setColour(TextButton::buttonColourId, Colour(0xff48f773).withAlpha(0.85f));
        playArrow.setColour(TextButton::textColourOffId, Colours::black);
        playArrow.setConnectedEdges(Button::ConnectedOnLeft);
        playArrow.onClick = [this] { showPlayMenu(); };
        addAndMakeVisible(playArrow);
        previewButton.setButtonText(TRANS("Just show me"));
        previewButton.onClick = [this] { go(false); };
        addAndMakeVisible(previewButton);
        // TW190: Request - ask the leader for this song (only the leader gets it)
        requestButton.setButtonText(TRANS("Request"));
        requestButton.onClick = [this] { request(); };
        addAndMakeVisible(requestButton);
        // TW193: Take requests - you're running the jam: everyone's requests come to you
        takeRequestsToggle.setButtonText(TRANS("Take requests"));
        takeRequestsToggle.setTooltip(TRANS("Tick this if you're running the jam: everyone's song requests come to you. (Off when nobody ticks it: requests go to whoever called the last song.)"));
        takeRequestsToggle.setToggleState(proc.isTakingRequests(), dontSendNotification);
        takeRequestsToggle.onClick = [this] {
            proc.setTakingRequests(takeRequestsToggle.getToggleState());
            updateRequestButton();
            setStatus(takeRequestsToggle.getToggleState() ? TRANS("You're taking requests: everyone's requests come to you.")
                                                          : TRANS("You're not taking requests any more."));
        };
        addAndMakeVisible(takeRequestsToggle);
        updateRequestButton();
        browseButton.setButtonText(TRANS("Browse this Songlist"));
        browseButton.onClick = [this] { browseList(); };
        addAndMakeVisible(browseButton);

        // TW140: "Get Charts From" (was "Search in") - the song list a title is looked up in.
        // It stays on your choice while SonobusTW is open (Ultimate Guitar each time it starts).
        // Real Book (jazz): charts from realbook.site, everyone opens it in their own key.
        listLabel.setText(TRANS("Get Charts From:"), dontSendNotification);
        listLabel.setFont(Font(13.0f));
        addAndMakeVisible(listLabel);
        {   // TW182: the Google Drive folder you used last
            const String f = proc.getSongDriveFolder();
            if (f.isNotEmpty() && SongSearch::driveFolder().id.isEmpty())
                SongSearch::driveFolder() = { f.upToFirstOccurrenceOf("|", false, false), f.fromFirstOccurrenceOf("|", false, false), proc.getSongDriveFolderKey() };
        }
        for (int l = 0; l < SongSearch::numLists; ++l) {
            String name = SongSearch::listName(l);
            if (!listAllowed(l) && l != SongSearch::googleDrive) name << (l == SongSearch::keepers305 ? TRANS(" (only with John M in the room)") : TRANS(" (only in the Lounge)"));
            listChoice.addItem(name, l + 1);
            listChoice.setItemEnabled(l + 1, listAllowed(l));
        }
        {
            const int remembered = proc.getSongSearchList();
            // a list that can't be used here right now: Ultimate Guitar for now (your choice is kept)
            listChoice.setSelectedId((listAllowed(remembered) ? remembered : 0) + 1, dontSendNotification);
        }
        listChoice.setTooltip(TRANS("Where the song title is looked up for its chart. Stays on your choice until you change it (Ultimate Guitar each time SonobusTW starts)."));
        listChoice.onChange = [this] { proc.setSongSearchList(selectedList()); pendingNoChart.clear(); setStatus({}); updateJazzControls(); };
        addAndMakeVisible(listChoice);
        for (int k = 0; k < 4; ++k) {
            auto * b = keyButtons.add(new TextButton(RealBook::keyLabel(k)));
            b->setColour(TextButton::buttonOnColourId, Colour(0xffe8a33d));
            b->setColour(TextButton::textColourOnId, Colours::black);
            b->setTooltip(TRANS("Your key: ") + RealBook::keyLabel(k) + " (" + RealBook::keyHint(k) + ")");
            b->onClick = [this, k] { proc.setSongJazzKey(k); updateJazzControls(); };
            b->setConnectedEdges((k > 0 ? Button::ConnectedOnLeft : 0) | (k < 3 ? Button::ConnectedOnRight : 0));
            addChildComponent(b);
        }
        keyLabel.setText(TRANS("Your key:"), dontSendNotification);
        keyLabel.setFont(Font(13.0f));
        addChildComponent(keyLabel);
        autoToggle.setButtonText(TRANS("Open chart that was called"));
        autoToggle.setTooltip(TRANS("When someone calls a song, its chart opens by itself (in your key for Real Book songs)."));
        autoToggle.setToggleState(proc.getSongAutoCharts(), dontSendNotification);
        autoToggle.onClick = [this] { proc.setSongAutoCharts(autoToggle.getToggleState()); };
        addAndMakeVisible(autoToggle);
        // TW174: where charts show up
        chartWhereLabel.setText(TRANS("Show charts in:"), dontSendNotification);
        chartWhereLabel.setFont(Font(13.0f));
        addAndMakeVisible(chartWhereLabel);
        chartWhere.addItem(TRANS("My web browser"), 1);
        chartWhere.addItem(TRANS("A SonobusTW Chart window"), 2);
        chartWhere.setSelectedId(proc.getChartsInApp() ? 2 : 1, dontSendNotification);
        chartWhere.setTooltip(TRANS("Where song charts open: your normal web browser, or a SonobusTW window (its \"Open in web browser\" button moves it to your browser)."));
        chartWhere.onChange = [this] {
            const bool inApp = chartWhere.getSelectedId() == 2;
            proc.setChartsInApp(inApp);
            ChartView::inApp() = inApp;
            std::cout << "CHART setting: " << (inApp ? "SonobusTW Chart window" : "web browser") << std::endl;
            ChartView::changed();
        };
        addAndMakeVisible(chartWhere);
        updateJazzControls();

        // start from the song that's showing, so a small change (new key) is easy
        const auto now = proc.getNowPlaying();
        if (!now.isEmpty()) {
            titleEdit.setText(now.title, false);
            keyEdit.setText(now.key, false);
            tempoEdit.setText(now.tempo, false);
            notesEdit.setText(now.notes, false);
            linkEdit.setText(now.link, false);
            prefillTitle = now.title;
            prefillLink = now.link;
            titleEdit.selectAll();
        }


        clearButton.setButtonText(TRANS("Stop showing song"));
        clearButton.setTooltip(TRANS("Take the song card away for everyone (e.g. at the end of the jam)."));
        clearButton.onClick = [this] {
            proc.callSong(SonobusAudioProcessor::SongCard());
            if (onCalled) onCalled();
            close();
        };
        clearButton.setEnabled(!now.isEmpty());
        // TW172: no song showing because someone stopped it: bring that one back for everyone
        // (its card and chat line again, without popping its chart up again)
        if (now.isEmpty() && !proc.getLastStoppedSong().isEmpty()) {
            const auto last = proc.getLastStoppedSong();
            clearButton.setButtonText(TRANS("Show song again"));
            clearButton.setTooltip(TRANS("Bring back \"") + last.title + TRANS("\" for everyone (its chart doesn't pop up again)."));
            clearButton.setEnabled(true);
            clearButton.onClick = [this] {
                auto c = proc.getLastStoppedSong();
                if (c.isEmpty()) return;
                c.openAll = false;
                std::cout << "SONGSEARCH showing again: \"" << c.title << "\"" << std::endl;
                proc.callSong(c);
                if (onCalled) onCalled();
                close();
            };
        }
        addAndMakeVisible(clearButton);

        recentLabel.setText(recent.isEmpty() ? TRANS("Recent picks - songs called this session show up here.")
                                             : TRANS("Recent picks (this session, most recent on top) - click one to fill it in:"), dontSendNotification);
        recentLabel.setFont(Font(13.0f, Font::bold));
        addAndMakeVisible(recentLabel);
        recentModel.owner = this;   // (before setModel - the list asks it for rows right away)
        recentList.setModel(&recentModel);
        recentList.setRowHeight(24);
        recentList.setColour(ListBox::backgroundColourId, Colour(0x33000000));
        addAndMakeVisible(recentList);

        logButton.setButtonText(TRANS("Song history"));
        logButton.setTooltip(TRANS("Every song called, with the date and time - kept on this computer."));
        logButton.onClick = [this] {
            auto f = proc.getSongLogFile();
            if (f.existsAsFile()) f.revealToUser();
            else f.getParentDirectory().revealToUser();
        };
        addAndMakeVisible(logButton);

        // TW190: the leader's song requests
        requestsListButton.setColour(TextButton::buttonColourId, Colour(0xff5b8fd6));
        requestsListButton.setColour(TextButton::textColourOffId, Colours::white);
        requestsListButton.setTooltip(TRANS("Songs people have asked you to play - click to see them and call one."));
        requestsListButton.onClick = [this] {
            auto panel = std::make_unique<SongRequestsPanel>(proc, onCalled);
            CallOutBox::launchAsynchronously(std::move(panel), requestsListButton.getScreenBounds(), nullptr);
            close();
        };
        {
            const int n = proc.getSongRequests().size();
            requestsListButton.setButtonText(TRANS("Requests (") + String(n) + ")");
            addChildComponent(requestsListButton);
            requestsListButton.setVisible(n > 0);
        }

        // TW196: the request list (everyone sees it; the leader clicks one to put it in the song box)
        requestsLabel.setFont(Font(13.0f, Font::bold));
        requestsLabel.setColour(Label::textColourId, Colour(0xffe8a33d));
        addAndMakeVisible(requestsLabel);
        requestsView.onPick = [this] (const SonobusAudioProcessor::SongRequest & r) { fillFromRequest(r); };
        addAndMakeVisible(requestsView);
        updateRequestsLabel();

        setSize(480, 664);
    }

    void resized() override
    {
        // TW165, top to bottom in the order you use it: the song (title or a link), its details,
        // where its chords come from, then Play for everyone / Just show me
        auto r = getLocalBounds().reduced(10);
        title.setBounds(r.removeFromTop(22));
        help.setBounds(r.removeFromTop(20));
        r.removeFromTop(4);
        titleEdit.setBounds(r.removeFromTop(40));
        r.removeFromTop(4);
        linkEdit.setBounds(r.removeFromTop(26));
        r.removeFromTop(6);
        auto row = r.removeFromTop(28);
        keyEdit.setBounds(row.removeFromLeft(110));
        row.removeFromLeft(6);
        tempoEdit.setBounds(row.removeFromLeft(70));
        row.removeFromLeft(6);
        notesEdit.setBounds(row);
        r.removeFromTop(8);
        {
            auto lrow = r.removeFromTop(28);
            listLabel.setBounds(lrow.removeFromLeft(108));
            listChoice.setBounds(lrow.removeFromLeft(180).reduced(0, 2));
            lrow.removeFromLeft(8);
            browseButton.setBounds(lrow.reduced(0, 2));
        }
        {
            // Real Book only: your key
            auto krow = r.removeFromTop(26);
            krow.removeFromLeft(108);
            keyLabel.setBounds(krow.removeFromLeft(62));
            for (int k = 0; k < keyButtons.size(); ++k)
                keyButtons[k]->setBounds(krow.removeFromLeft(k == 3 ? 56 : 38).reduced(0, 2));
        }
        r.removeFromTop(6);
        {
            auto buttons = r.removeFromTop(36);
            auto play = buttons.removeFromLeft(250);
            playArrow.setBounds(play.removeFromRight(28));
            findButton.setBounds(play);
            buttons.removeFromLeft(8);
            previewButton.setBounds(buttons.removeFromLeft(104).reduced(0, 2));
            buttons.removeFromLeft(6);
            requestButton.setBounds(buttons.reduced(0, 2));   // TW190
        }
        r.removeFromTop(10);
        // the bottom: Open chart that was called, Song history, and Stop showing song (away from Play)
        auto bottom = r.removeFromBottom(28);
        {
            r.removeFromBottom(4);
            auto crow = r.removeFromBottom(28);
            chartWhereLabel.setBounds(crow.removeFromLeft(108));
            chartWhere.setBounds(crow.removeFromLeft(220).reduced(0, 2));
            crow.removeFromLeft(10);
            takeRequestsToggle.setBounds(crow);   // TW193
        }
        autoToggle.setBounds(bottom.removeFromLeft(210));
        clearButton.setBounds(bottom.removeFromRight(130).reduced(0, 2));
        bottom.removeFromRight(6);
        logButton.setBounds(bottom.removeFromRight(110).reduced(0, 2));
        r.removeFromBottom(8);
        requestsLabel.setBounds(r.removeFromTop(18));   // TW196
        requestsView.setBounds(r.removeFromTop(104).reduced(0, 2));
        r.removeFromTop(6);
        {
            auto lrow = r.removeFromTop(requestsListButton.isVisible() ? 24 : 18);
            if (requestsListButton.isVisible()) { requestsListButton.setBounds(lrow.removeFromRight(110)); lrow.removeFromRight(6); }   // TW190
            recentLabel.setBounds(lrow);
        }
        recentList.setBounds(r.reduced(0, 2));
    }

    // TW165: Browse this Songlist - opens the list chosen in "Get Charts From" (Lounge Songs and
    // 305Keepers in their own SonobusTW window, so a song picked there is called for everyone)
    void browseList()
    {
        const int list = selectedList();
        std::cout << "SONGSEARCH browse " << SongSearch::listName(list) << std::endl;
        if (list == SongSearch::loungeSongs) { LoungeSongs::open(proc, onCalled, LoungeSongs::lounge); close(); return; }
        if (list == SongSearch::keepers305) { LoungeSongs::open(proc, onCalled, LoungeSongs::keepers); close(); return; }
        if (list == SongSearch::googleDrive) { openDriveFolder(SongSearch::driveFolderUrl(SongSearch::driveFolder().id, SongSearch::driveFolder().key)); return; }   // TW182: its songs, right here
        LoungeSongs::openInBrowser(list == SongSearch::njamp ? String("https://njamp.us/")
                                   : list == SongSearch::realBook ? String("https://realbook.site/index/")
                                   : String("https://www.ultimate-guitar.com/explore"));
    }
    bool siteAllowed (const String & name) const
    {
        // TW155: Sonobus Lounge Songs and 305Keepers work in any room, with anyone
        // (before: Lounge Songs only in "Lounge" / "The Lounge", 305Keepers only with John M there)
        ignoreUnused(name);
        return true;
    }
    // TW182: read a Google Drive folder, make it the Google Drive song list (remembered), and show
    // its songs here - click one to call it for everyone
    void openDriveFolder (const String & link)
    {
        const String id = SongSearch::driveFolderId(link), key = SongSearch::driveResourceKey(link);   // TW185: and its key
        if (id.isEmpty() || readingDrive) return;
        readingDrive = true;
        std::cout << "DRIVE reading folder " << id << (key.isNotEmpty() ? " (with its resource key)" : "") << std::endl;
        setStatus(TRANS("Reading the Google Drive folder..."));
        SafePointer<SongPanel> safeThis(this);
        Thread::launch([safeThis, id, key] {
            const auto d = SongSearch::driveListing(id, key);
            MessageManager::callAsync([safeThis, id, key, d] { if (safeThis) safeThis->driveFolderRead(id, key, d); });
        });
    }
    void driveFolderRead (const String & id, const String & key, const SongSearch::DriveListing & d)
    {
        readingDrive = false;
        std::cout << "DRIVE folder \"" << d.name << "\": " << (d.ok ? String(d.files.size()) + " songs, " + String(d.folders.size()) + " folders" : String("couldn't read it")) << std::endl;
        if (!d.ok) {
            setStatus(TRANS("Couldn't read that Google Drive folder. It needs to be shared as \"Anyone with the link\"."));
            return;
        }
        SongSearch::driveFolder() = { id, d.name.isNotEmpty() ? d.name : TRANS("folder"), key };
        proc.setSongDriveFolder(id + "|" + SongSearch::driveFolder().name);
        proc.setSongDriveFolderKey(key);
        {
            auto & c = SongSearch::cacheFor(SongSearch::googleDrive);
            const ScopedLock sl(c.lock);
            c.items = d.files;
            c.at = Time::getMillisecondCounterHiRes();
            c.of = id;
        }
        listChoice.changeItemText(SongSearch::googleDrive + 1, SongSearch::listName(SongSearch::googleDrive));
        listChoice.setItemEnabled(SongSearch::googleDrive + 1, true);
        listChoice.setSelectedId(SongSearch::googleDrive + 1, dontSendNotification);
        proc.setSongSearchList(SongSearch::googleDrive);
        updateJazzControls();
        if (SongSearch::driveFolderId(linkEdit.getText()).isNotEmpty()) linkEdit.clear();
        // its folders first, then its songs
        matches.clear();
        for (auto & f : d.folders) matches.add({ TRANS("Folder: ") + f.title, f.url });
        matches.addArray(d.files);
        matchList = SongSearch::googleDrive;
        matchCard = {};
        matchCard.key = keyEdit.getText().trim();
        matchCard.tempo = tempoEdit.getText().trim();
        matchCard.notes = notesEdit.getText().trim();
        onlyFinding = false;
        showingMatches = true;
        setStatus(TRANS("Google Drive: ") + SongSearch::driveFolder().name + " - " + String(d.files.size()) + TRANS(" songs. Click one to call it for everyone:"));
        recentList.updateContent();
        recentList.repaint();
    }
    void twTestLink (const String & url) { titleEdit.clear(); linkEdit.setText(url, false); callNow(); }   // test copies: call a pasted link for everyone
    void twTestPaste (const String & text) { titleEdit.setText(text, true); }   // test copies: as if pasted in the title box
    void twTestBrowse (int list) { listChoice.setSelectedId(list + 1, sendNotification); browseButton.triggerClick(); }   // test copies

private:
    void setupEditor (TextEditor & e, const String & hint)
    {
        e.setTextToShowWhenEmpty(hint, Colours::grey);
        e.setFont(Font(15.0f));
        e.addListener(this);
        addAndMakeVisible(e);
    }

    void textEditorReturnKeyPressed (TextEditor &) override { go(true); }

    // TW170: Random pick (stays on while SonobusTW is open)
    static bool & randomPick() { static bool on = false; return on; }

    void showPlayMenu()
    {
        const bool canRandom = SongSearch::canPickRandom(selectedList());
        PopupMenu m;
        m.addItem(1, canRandom ? TRANS("Random pick") : TRANS("Random pick (only with Sonobus Lounge Songs, 305Keepers and Google Drive)"),
                  canRandom, randomPick() && canRandom);
        SafePointer<SongPanel> safeThis(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&playArrow).withMinimumWidth(200),
                        [safeThis] (int r) {
                            if (safeThis == nullptr || r != 1) return;
                            randomPick() = !randomPick();
                            safeThis->updateJazzControls();
                        });
    }

    // TW170: a random song from the whole list, called for everyone (one not called yet this session, if any)
    void pickRandom (int list)
    {
        if (searching) return;
        // TW171: Sonobus Lounge Songs: its Song Wheel picks, and everyone on SonobusTW sees it spin
        if (list == SongSearch::loungeSongs) { LoungeSongs::startWheel(proc, onCalled); close(); return; }
        searching = true;
        findButton.setEnabled(false);
        previewButton.setEnabled(false);
        setStatus(TRANS("Picking a random song from ") + SongSearch::listName(list) + "...");
        StringArray played;
        for (auto & s : recent) played.add(s.title.trim());
        SafePointer<SongPanel> safeThis(this);
        Thread::launch([safeThis, list, played] {
            const Array<SongSearch::Match> all = SongSearch::wholeList(list);
            MessageManager::callAsync([safeThis, list, played, all] {
                if (safeThis) safeThis->randomPicked(list, played, all);
            });
        });
    }
    void randomPicked (int list, const StringArray & played, const Array<SongSearch::Match> & all)
    {
        searching = false;
        findButton.setEnabled(true);
        previewButton.setEnabled(true);
        if (all.isEmpty()) { setStatus(TRANS("Couldn't reach ") + SongSearch::listName(list) + "."); return; }
        Array<SongSearch::Match> fresh;
        for (auto & m : all) if (!played.contains(m.title.trim(), true)) fresh.add(m);
        const auto & pool = fresh.isEmpty() ? all : fresh;
        const auto & m = pool.getReference(Random::getSystemRandom().nextInt(pool.size()));
        std::cout << "SONGSEARCH random pick from " << SongSearch::listName(list) << " (" << pool.size() << " of " << all.size() << " not called yet): \"" << m.title << "\"" << std::endl;
        titleEdit.setText(m.title, false);
        SonobusAudioProcessor::SongCard c;
        c.key = keyEdit.getText().trim();
        c.tempo = tempoEdit.getText().trim();
        c.notes = notesEdit.getText().trim();
        callMatch(list, c, m);
    }

    // TW165: Play for everyone (and Enter) calls it for everyone; Just show me shows it just to you
    void go (bool everyone)
    {
        const String t = titleEdit.getText().trim();
        const int list = selectedList();
        const bool link = linkEdit.getText().trim().isNotEmpty() && !(prefillLink.isNotEmpty() && linkEdit.getText().trim() == prefillLink && t != prefillTitle.trim());
        // TW170: Random pick - whatever is typed, a random song from the list is called for everyone
        if (everyone && randomPick() && SongSearch::canPickRandom(list)) { pickRandom(list); return; }
        if (t.isEmpty() && !link) {
            // nothing typed: the list's own page (Lounge Songs and 305Keepers in their SonobusTW window)
            if (list == SongSearch::loungeSongs) { LoungeSongs::open(proc, onCalled, LoungeSongs::lounge); close(); return; }
            if (list == SongSearch::keepers305) { LoungeSongs::open(proc, onCalled, LoungeSongs::keepers); close(); return; }
            if (list == SongSearch::njamp) { LoungeSongs::openInBrowser("https://njamp.us/"); return; }
            titleEdit.grabKeyboardFocus();
            return;
        }
        // TW182: a Google Drive folder link: show its songs to pick from
        if (link && SongSearch::driveFolderId(linkEdit.getText()).isNotEmpty()) { openDriveFolder(linkEdit.getText()); return; }
        if (everyone) { callNow(); return; }
        // just you: a pasted link opens; a title is looked up and its chart shown to you
        if (link) { LoungeSongs::openInBrowser(SonobusAudioProcessor::SongCard::cleanLink(linkEdit.getText().trim())); return; }
        findOnly(list, t);
    }
    void textEditorTextChanged (TextEditor & e) override
    {
        // a different song typed over the one showing: its link isn't this song's (TW140)
        if (&e == &titleEdit && prefillLink.isNotEmpty() && linkEdit.getText().trim() == prefillLink
            && titleEdit.getText().trim() != prefillTitle) {
            linkEdit.clear();
            prefillLink.clear();
        }
        if (&e == &titleEdit && (showingMatches || pendingNoChart.isNotEmpty())) {
            showingMatches = false;
            pendingNoChart.clear();
            setStatus({});
            recentList.updateContent();
            recentList.repaint();
        }
        // a link pasted into the title box goes to the link box
        if (&e == &titleEdit && titleEdit.getText().trim().startsWithIgnoreCase("http")) {
            linkEdit.setText(titleEdit.getText().trim(), false);
            titleEdit.clear();
            titleEdit.grabKeyboardFocus();
        }
        // TW182: a Google Drive folder link: its songs become a song list
        if (&e == &titleEdit || &e == &linkEdit) {
            const String id = SongSearch::driveFolderId(linkEdit.getText());
            if (id.isNotEmpty()) openDriveFolder(linkEdit.getText());
        }
    }
    void textEditorEscapeKeyPressed (TextEditor &) override { close(); }

    int selectedList() const { return jlimit(0, SongSearch::numLists - 1, listChoice.getSelectedId() - 1); }
    bool listAllowed (int list) const
    {
        if (list == SongSearch::loungeSongs) return siteAllowed("Sonobus Lounge Songs");
        if (list == SongSearch::keepers305) return siteAllowed("305Keepers");
        if (list == SongSearch::googleDrive) return SongSearch::driveFolder().id.isNotEmpty();   // TW182
        return true;
    }
    void setStatus (const String & text)
    {
        if (text.isEmpty()) { showRecentLabel(); return; }
        recentLabel.setText(text, dontSendNotification);
        recentLabel.setColour(Label::textColourId, Colour(0xffe8a33d));
    }
    void showRecentLabel()
    {
        recentLabel.setText(recent.isEmpty() ? TRANS("Recent picks - songs called this session show up here.")
                                             : TRANS("Recent picks (this session, most recent on top) - click one to fill it in:"), dontSendNotification);
        recentLabel.removeColour(Label::textColourId);
    }

    void updateJazzControls()
    {
        const bool jazz = selectedList() == SongSearch::realBook;
        const int key = proc.getSongJazzKey();
        for (int k = 0; k < keyButtons.size(); ++k) {
            keyButtons[k]->setVisible(jazz);
            keyButtons[k]->setToggleState(k == key, dontSendNotification);
        }
        keyLabel.setVisible(jazz);
        const int list = selectedList();
        // TW170: Random pick (only with a list that can be downloaded whole)
        const bool random = randomPick() && SongSearch::canPickRandom(list);
        findButton.setButtonText(String(CharPointer_UTF8("\xe2\x96\xb6 ")) + (random ? TRANS("Random song for everyone") : TRANS("Play for everyone")));
        playArrow.setTooltip(randomPick() && !random ? TRANS("Random pick is on, but only works with Sonobus Lounge Songs, 305Keepers and Google Drive")
                                                     : TRANS("More: Random pick"));
        browseButton.setTooltip(TRANS("Open the whole ") + SongSearch::listName(list) + TRANS(" list to look through it."));
        // TW186: which Google Drive folder is in use
        listChoice.setTooltip(list == SongSearch::googleDrive && SongSearch::driveFolder().id.isNotEmpty()
                              ? TRANS("Google Drive folder: ") + SongSearch::driveFolder().name + TRANS(". Paste another folder link to switch.")
                              : TRANS("Where the song title is looked up for its chart. Stays on your choice until you change it (Ultimate Guitar each time SonobusTW starts)."));
        findButton.setTooltip(TRANS("Looks the song up in ") + SongSearch::listName(list)
                              + TRANS(" and calls it for everyone in the room: they see it, and its chart pops up for them. With nothing typed, opens the list itself. (Enter does this too.)"));
        previewButton.setTooltip(TRANS("Looks the song up in ") + SongSearch::listName(list)
                                 + TRANS(" and opens its chart just for you. Nothing is sent to anyone."));
    }

    void pickRecent (int row)
    {
        if (!isPositiveAndBelow(row, recent.size())) return;
        const auto & s = recent.getReference(row);
        titleEdit.setText(s.title, false);
        keyEdit.setText(s.key, false);
        tempoEdit.setText(s.tempo, false);
        notesEdit.setText(s.notes, false);
        linkEdit.setText(s.link, false);
        titleEdit.grabKeyboardFocus();
        titleEdit.moveCaretToEnd();
    }

    void callNow()
    {
        SonobusAudioProcessor::SongCard c;
        c.title = titleEdit.getText().trim();
        // a different song typed over the one showing: its link isn't this song's (TW140)
        if (prefillLink.isNotEmpty() && linkEdit.getText().trim() == prefillLink && c.title != prefillTitle.trim()) {
            linkEdit.clear();
            prefillLink.clear();
        }
        c.link = linkEdit.getText().trim();
        if (linkEdit.getText().trim().isNotEmpty() && SonobusAudioProcessor::SongCard::cleanLink(c.link).isEmpty()) {
            linkEdit.setColour(TextEditor::outlineColourId, Colours::red);
            linkEdit.repaint();
            linkEdit.grabKeyboardFocus();
            return;
        }
        if (c.title.isEmpty() && c.link.isEmpty()) { titleEdit.grabKeyboardFocus(); return; }
        c.key = keyEdit.getText().trim();
        c.tempo = tempoEdit.getText().trim();
        c.notes = notesEdit.getText().trim();
        const int list = selectedList();

        // a link you pasted: called with it, and its chart pops up for everyone (TW140)
        if (c.link.isNotEmpty()) {
            c.openAll = true;
            proc.callSong(c);
            pickedDone();
            if (onCalled) onCalled();
            close();
            return;
        }

        // pressed again after "not found": call it without a chart (the chat gets a search link)
        if (pendingNoChart == c.title + "|" + String(list)) {
            proc.callSong(c);
            pickedDone();
            if (onCalled) onCalled();
            close();
            return;
        }

        // TW140: look the title up in the chosen list; its chart pops up for everyone
        if (searching) return;
        if (!listAllowed(list)) {
            setStatus(SongSearch::listName(list) + (list == SongSearch::keepers305 ? TRANS(" only works with John M in the room.") : TRANS(" only works in the Lounge.")));
            return;
        }
        searching = true;
        findButton.setEnabled(false);
        previewButton.setEnabled(false);
        setStatus(TRANS("Looking up \"") + c.title + TRANS("\" in ") + SongSearch::listName(list) + "...");
        SafePointer<SongPanel> safeThis(this);
        SongSearch::find(list, c.title, [safeThis, list, c] (const SongSearch::Result & r) {
            if (safeThis) safeThis->searchDone(list, c, r);
        }, historyMatches());
    }

    // the lookup's answer
    void searchDone (int list, SonobusAudioProcessor::SongCard c, const SongSearch::Result & r)
    {
        searching = false;
        findButton.setEnabled(true);
        previewButton.setEnabled(true);
        std::cout << "SONGSEARCH \"" << c.title << "\" in " << SongSearch::listName(list) << ": " << r.matches.size() << " found, "
                  << r.exact << " exact" << (r.closest ? " (the closest name)" : "") << (r.failed ? ", couldn't reach it" : "") << std::endl;
        for (auto & m : r.matches) std::cout << "SONGSEARCH   " << m.title << "  " << m.url << std::endl;
        if (r.matches.isEmpty() && requesting) { sendRequest(c); return; }   // TW190: no chart found - the title alone
        if (r.matches.isEmpty() && onlyFinding) {
            onlyFinding = false;
            setStatus(TRANS("Not found in ") + SongSearch::listName(list) + ".");
            return;
        }
        if (r.matches.isEmpty()) {
            pendingNoChart = c.title + "|" + String(list);
            setStatus((r.failed ? TRANS("Couldn't reach ") + SongSearch::listName(list) : TRANS("Not found in ") + SongSearch::listName(list))
                      + TRANS(". Pick another list, or press Play for everyone again to call it without a chart."));
            return;
        }
        if (r.clear()) { pickMatch(list, c, r.matches.getReference(0)); return; }
        // close names / several artists: you pick - in a pop-up (and the list below)
        matchList = list;
        matchCard = c;
        matches = r.matches;
        showingMatches = true;
        setStatus((r.exact > 1 ? TRANS("Several songs called that in ") : TRANS("Songs like that in ")) + SongSearch::listName(list)
                  + (onlyFinding ? TRANS(" - pick the one to see:") : requesting ? TRANS(" - pick the one to request:") : TRANS(" - pick the one to call:")));
        recentList.updateContent();
        recentList.repaint();
        showMatchesPopup(r);
    }

    // TW173: songs called before (any session), for spelling and Real Book suggestions
    Array<SongSearch::Match> historyMatches()
    {
        Array<SongSearch::Match> h;
        for (auto & c : proc.getSongHistory()) if (c.title.trim().isNotEmpty()) h.add({ c.title.trim(), c.link });
        return h;
    }
    // TW173: "Use what I typed": call the title as typed, without a chart (the chat gets a search link)
    void useTyped()
    {
        if (matchCard.title.trim().isEmpty()) return;
        if (requesting) { PopupMenu::dismissAllActiveMenus(); sendRequest(matchCard); return; }   // TW190
        std::cout << "SONGSEARCH using what was typed: \"" << matchCard.title << "\"" << std::endl;
        auto c = matchCard;
        if (matchList == SongSearch::realBook) {   // Real Book: everyone opens it in their own key
            c.jazz = true;
            RealBook::resolve(c.title, 0, [&c] (const String & url) { c.chartUrl = url; });
            c.openAll = true;
        }
        PopupMenu::dismissAllActiveMenus();
        proc.callSong(c);
        pickedDone();
        if (onCalled) onCalled();
        close();
    }

    // TW142: a pop-up offering the similar songs (the closest first); picking one calls it
    void showMatchesPopup (const SongSearch::Result & r)
    {
        PopupMenu m;
        m.addSectionHeader(r.exact > 1 ? TRANS("Which one?") : TRANS("Did you mean:"));
        for (int i = 0; i < matches.size() && i < 10; ++i)
            m.addItem(i + 1, matches.getReference(i).title + ((i == 0 && r.closest) ? TRANS("   (closest)") : String()));
        // TW173: or none of them
        m.addSeparator();
        if (!onlyFinding) m.addItem(900, TRANS("Use what I typed: \"") + matchCard.title + "\"");   // (Request: sent as typed)
        if (matchList == SongSearch::realBook) {
            const String slug = RealBook::slugFor(matchCard.title);
            m.addItem(901, TRANS("Open the Real Book list at \"") + (slug.isNotEmpty() ? slug.substring(0, 1).toUpperCase() : String("A")) + "\"");
        }
        std::cout << "SONGSEARCH pop-up offers:";
        for (int i = 0; i < matches.size() && i < 10; ++i) std::cout << (i ? " | " : " ") << matches.getReference(i).title << ((i == 0 && r.closest) ? " (closest)" : "");
        std::cout << std::endl;
        if (!isShowing()) return;   // (test copies: a Song window that isn't on screen)
        SafePointer<SongPanel> safeThis(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&findButton).withMinimumWidth(260),
                        [safeThis] (int picked) {
                            if (safeThis == nullptr) return;
                            if (picked == 900) { safeThis->useTyped(); return; }
                            if (picked == 901) { LoungeSongs::openInBrowser(RealBook::indexFor(RealBook::slugFor(safeThis->matchCard.title))); return; }
                            if (picked > 0) safeThis->twTestPickMatch(picked - 1);
                        });
    }

    // a found song picked: called for everyone - or, from the Find button, just shown to you
    void pickMatch (int list, const SonobusAudioProcessor::SongCard & c, const SongSearch::Match & m)
    {
        // TW182: a folder inside the Google Drive folder: show its songs
        if (list == SongSearch::googleDrive && SongSearch::driveFolderId(m.url).isNotEmpty()) { openDriveFolder(m.url); return; }
        if (requesting) {   // TW190: Request - the found song goes to the leader
            PopupMenu::dismissAllActiveMenus();
            auto r = c;
            r.title = m.title.substring(0, 120);
            if (list == SongSearch::realBook) { r.jazz = true; r.chartUrl = m.url; r.link = {}; }
            else r.link = m.url;
            sendRequest(r);
            return;
        }
        if (onlyFinding) {
            PopupMenu::dismissAllActiveMenus();
            onlyFinding = false;
            std::cout << "SONGSEARCH showing \"" << m.title << "\" (just to you) " << m.url << std::endl;
            showChart(list, m);
            linkEdit.setText(m.url, false);   // so Play for everyone calls this one
            titleEdit.setText(m.title, false);
            showingMatches = false;
            setStatus(TRANS("Showing \"") + m.title + TRANS("\" - press Play for everyone to call it."));
            recentList.updateContent();
            return;
        }
        callMatch(list, c, m);
    }

    void callMatch (int list, const SonobusAudioProcessor::SongCard & c, const SongSearch::Match & m)
    {
        PopupMenu::dismissAllActiveMenus();
        std::cout << "SONGSEARCH calling \"" << m.title << "\" " << m.url << std::endl;
        SongSearch::callFound(proc, list, m, c);
        pickedDone();
        if (onCalled) onCalled();
        // TW146: the chart pops up for you too (everyone else gets it from the call)
        showChart(list, m);
        close();
    }

    // the chart in your web browser or the Chart window (Real Book in your key)
    void showChart (int list, const SongSearch::Match & m)
    {
        const String t = m.title;
        if (list == SongSearch::realBook) RealBook::resolve(m.title, proc.getSongJazzKey(), [t] (const String & url) { ChartView::open(url, t); });
        else ChartView::open(m.url, t);
    }

    // TW194: Request - the song goes on everyone's request list
    void request()
    {
        const String link = linkEdit.getText().trim();
        const String text = titleEdit.getText().trim().isNotEmpty() ? titleEdit.getText().trim() : link;
        String error;
        if (!proc.addSongRequest(text, error)) { setStatus(error); return; }
        setStatus(TRANS("Requested \"") + text + TRANS("\" - everyone sees it in their Requests box."));
    }
    void sendRequest (const SonobusAudioProcessor::SongCard & c) { requesting = false; searching = false; String e; proc.addSongRequest(c.title, e); }
    void updateRequestButton()
    {
        requestButton.setTooltip(TRANS("Put this song on the request list - everyone sees it, and the leader can pick it."));
    }

    // the Find button with a title typed: look it up, show it just to you
    void findOnly (int list, const String & title)
    {
        if (searching) return;
        if (!listAllowed(list)) {
            setStatus(SongSearch::listName(list) + (list == SongSearch::keepers305 ? TRANS(" only works with John M in the room.") : TRANS(" only works in the Lounge.")));
            return;
        }
        searching = true;
        onlyFinding = true;
        setStatus(TRANS("Looking up \"") + title + TRANS("\" in ") + SongSearch::listName(list) + "...");
        SonobusAudioProcessor::SongCard c;
        c.title = title;
        SafePointer<SongPanel> safeThis(this);
        SongSearch::find(list, title, [safeThis, list, c] (const SongSearch::Result & r) {
            if (safeThis) safeThis->searchDone(list, c, r);
        }, historyMatches());
    }

public:
    // test copies: look a title up in a list and call it as the Song window would
    void twTestSearch (int list, const String & title)
    {
        listChoice.setSelectedId(list + 1, sendNotification);
        titleEdit.setText(title, true);   // as if typed
        findButton.triggerClick();         // Play for everyone
    }
    void twTestRandom (int list) { randomPick() = true; listChoice.setSelectedId(list + 1, sendNotification); findButton.triggerClick(); }
    void twTestStop() { clearButton.triggerClick(); }
    // TW196: click a request in this window, then Play for everyone
    void twTestPickAndPlay (int row)
    {
        requestsView.refresh();
        requestsView.pickRow(row);
        std::cout << "SONGSEARCH title box now: \"" << twTestTitle() << "\"" << std::endl;
        if (proc.amRequestLeader()) findButton.triggerClick();
    }
    String twTestTitle() const { return titleEdit.getText() + (linkEdit.getText().isNotEmpty() ? "  (link " + linkEdit.getText() + ")" : String()); }
    void updateRequestsLabel()
    {
        const String l = proc.getRequestLeader();
        requestsLabel.setText(String(CharPointer_UTF8("\xe2\x99\xab ")) + TRANS("Song requests")
                              + (proc.amRequestLeader() ? TRANS(" - click one to put it in the song box")
                                 : l.isNotEmpty() ? TRANS(" - ") + l + TRANS(" picks") : String()), dontSendNotification);
    }
    // the request the leader picked is off everyone's list once it's called (whatever the list calls it)
    void pickedDone()
    {
        if (pickedRequest.isEmpty()) return;
        proc.dismissSongRequest(pickedRequest);
        pickedRequest.clear();
    }
    // TW195: the leader picked a request: it goes in the song box; Play for everyone calls it
    void fillFromRequest (const SonobusAudioProcessor::SongRequest & r)
    {
        pickedRequest = r.song.title;
        titleEdit.setText(r.song.title, false);
        linkEdit.setText(r.song.link, false);
        keyEdit.clear();
        tempoEdit.clear();
        notesEdit.clear();
        prefillTitle.clear();
        prefillLink.clear();
        pendingNoChart.clear();
        showingMatches = false;
        recentList.updateContent();
        setStatus(TRANS("Requested by ") + r.from.joinIntoString(", ") + TRANS(" - press Play for everyone to call it."));
        titleEdit.grabKeyboardFocus();
        titleEdit.selectAll();
    }
    void twTestRequest (int list, const String & title)   // TW190: Request
    {
        listChoice.setSelectedId(list + 1, sendNotification);
        titleEdit.setText(title, true);
        requestButton.triggerClick();
    }   // TW172: Stop showing song / Show song again
    void twTestPickMatch (int row) { if (showingMatches && isPositiveAndBelow(row, matches.size())) pickMatch(matchList, matchCard, matches.getReference(row)); }
    void twTestFind (int list, const String & title)
    {
        listChoice.setSelectedId(list + 1, sendNotification);
        titleEdit.setText(title, true);
        previewButton.triggerClick();      // Just show me
    }
private:
    void close()
    {
        if (auto * box = findParentComponentOfClass<CallOutBox>()) box->dismiss();
    }

    struct RecentModel : public ListBoxModel {
        SongPanel * owner = nullptr;
        int getNumRows() override { return owner->showingMatches ? owner->matches.size() : owner->recent.size(); }
        void paintListBoxItem (int row, Graphics & g, int w, int h, bool selected) override
        {
            if (owner->showingMatches) {
                // TW140: songs found in the list - click one to call it
                if (!isPositiveAndBelow(row, owner->matches.size())) return;
                if (selected) g.fillAll(Colour(0x44e8a33d));
                g.setColour (TwTheme::fixText(Colours::white));
                g.setFont(Font(14.0f, Font::bold));
                g.drawFittedText(owner->matches.getReference(row).title, 8, 0, w - 16, h, Justification::centredLeft, 1);
                return;
            }
            if (!isPositiveAndBelow(row, owner->recent.size())) return;
            const auto & s = owner->recent.getReference(row);
            if (selected) g.fillAll(Colour(0x44e8a33d));
            const String when = Time(s.at > 0 ? s.at : Time::currentTimeMillis()).toString(false, true, false, false);
            g.setFont(Font(12.0f));
            g.setColour (TwTheme::fixText(Colours::lightgrey));
            g.drawFittedText(when, 6, 0, 62, h, Justification::centredLeft, 1);
            const String kt = s.keyTempoText();
            String right = kt;
            if (s.by.isNotEmpty()) right << (right.isEmpty() ? "" : "   ") << s.by;
            g.setFont(Font(13.0f));
            const int rightW = right.isEmpty() ? 0 : jmin(w / 2, g.getCurrentFont().getStringWidth(right) + 10);
            g.setColour (TwTheme::fixText(Colour(0xffe8a33d)));
            g.drawFittedText(right, w - rightW - 6, 0, rightW, h, Justification::centredRight, 1);
            g.setColour (TwTheme::fixText(Colours::white));
            g.setFont(Font(14.0f, Font::bold));
            g.drawFittedText(s.title, 72, 0, w - rightW - 84, h, Justification::centredLeft, 1);
        }
        void listBoxItemClicked (int row, const MouseEvent &) override
        {
            if (owner->showingMatches) owner->twTestPickMatch(row);   // (calls the one clicked)
            else owner->pickRecent(row);
        }
    } recentModel;

    SonobusAudioProcessor & proc;
    std::function<void()> onCalled;
    Array<SonobusAudioProcessor::SongCard> recent;

    Label title, help, recentLabel;
    TextEditor titleEdit, keyEdit, tempoEdit, notesEdit, linkEdit;
    ListBox recentList;
    TextButton clearButton, logButton, findButton;
    TextButton previewButton;    // TW165: Just show me (was Find with "Show everyone" unticked)
    TextButton playArrow;        // TW170: the arrow on Play for everyone (Random pick)
    TextButton browseButton;     // TW165: Browse a list... (was the small arrow next to Find)
    TextButton requestButton;    // TW190: Request (ask the leader for this song)
    TextButton requestsListButton;   // TW190: Requests (N) - the leader's list
    ToggleButton takeRequestsToggle; // TW193: Take requests
    Label requestsLabel;                                  // TW196
    SongRequestList requestsView { proc };                // TW196: the request list
    String pickedRequest;                                 // TW196: the request the leader put in the song box
    Label keyLabel;
    ToggleButton autoToggle;
    Label chartWhereLabel;
    ComboBox chartWhere;
    Label listLabel;
    ComboBox listChoice;
    bool searching = false;
    bool onlyFinding = false;               // the Find button's lookup: show the chart to you, don't call it
    bool requesting = false;                // TW190: the Request button's lookup: send it to the leader
    String prefillTitle, prefillLink;       // the song showing when the window opened
    String pendingNoChart;                  // "title|list" not found: pressing again calls it without a chart
    bool showingMatches = false;            // the list shows songs found (to pick from), not recent picks
    Array<SongSearch::Match> matches;
    int matchList = 0;
    bool readingDrive = false;   // TW182
    SonobusAudioProcessor::SongCard matchCard;
    OwnedArray<TextButton> keyButtons;
};
