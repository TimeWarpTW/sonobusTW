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

// Ultimate Guitar's search page for a song title
inline URL songSearchUrl (const String & title)
{
    return URL("https://www.ultimate-guitar.com/search.php").withParameter("search_type", "title").withParameter("value", title.trim());
}

// Opens the chart for a song: its pasted link; for a jazz card the Real Book page in your key;
// otherwise a search on Ultimate Guitar.
inline void openSongChart (const SonobusAudioProcessor::SongCard & card, int key)
{
    if (card.link.isNotEmpty()) LoungeSongs::openInBrowser(card.link);
    else if (card.jazz) RealBook::resolve(card.title, key, [] (const String & url) { LoungeSongs::openInBrowser(url); });
    else if (card.title.isNotEmpty()) LoungeSongs::openInBrowser(songSearchUrl(card.title).toString(true));
}

// The card shown at the top of the window.
class SongBanner : public Component, public SettableTooltipClient
{
public:
    std::function<void()> onClick;
    std::function<void()> onClose;   // TW154: the x - hides the card (it shows again when a song is called)
    SonobusAudioProcessor * proc = nullptr;

    SongBanner()
    {
        closeButton.setButtonText(String(CharPointer_UTF8("\xc3\x97")));   // x
        closeButton.setTooltip(TRANS("Hide the song card (it shows again when someone calls a song)"));
        closeButton.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible(closeButton);

        linkButton.setColour(TextButton::buttonColourId, Colour(0xffe8a33d));
        linkButton.setColour(TextButton::textColourOffId, Colours::black);
        linkButton.onClick = [this] { openChart(); };
        addChildComponent(linkButton);

        callButton.setButtonText(TRANS("Call song"));
        callButton.setTooltip(TRANS("Type the song you're about to play - everyone in the room sees it."));
        callButton.onClick = [this] { if (onClick) onClick(); };
        addAndMakeVisible(callButton);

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

    void setCard (const SonobusAudioProcessor::SongCard & c)
    {
        card = c;
        setTooltip(c.isEmpty() ? TRANS("Click to call a song") : TRANS("Click to call the next song"));
        // a link: open it; jazz: the Real Book page; otherwise search Ultimate Guitar for the title
        linkButton.setButtonText(c.link.isNotEmpty() || c.jazz ? TRANS("Open Chart") : TRANS("Find Chart"));
        linkButton.setTooltip(c.link.isNotEmpty() ? c.link
                              : c.jazz ? TRANS("The Real Book chart (realbook.site) in your key")
                              : TRANS("Search Ultimate Guitar for \"") + c.title + "\"");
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
    OwnedArray<TextButton> keyButtons;
};


// The window that opens from the Song button.
// SonobusTW (TW134): the small arrow next to "Find on Ultimate Guitar": a menu of other song sites
class SongSitesArrow : public TextButton
{
public:
    SongSitesArrow() { setTooltip(TRANS("More song sites")); }
    void paintButton (Graphics & g, bool over, bool down) override
    {
        getLookAndFeel().drawButtonBackground(g, *this, findColour(getToggleState() ? buttonOnColourId : buttonColourId), over, down);
        auto c = getLocalBounds().toFloat().getCentre();
        Path tri;
        tri.addTriangle(c.x - 5.0f, c.y - 2.5f, c.x + 5.0f, c.y - 2.5f, c.x, c.y + 3.5f);
        g.setColour(TwTheme::textOver(findColour(buttonColourId), findColour(textColourOffId)));
        g.fillPath(tri);
    }
};

// the sites in the arrow's menu (name, web page)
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
        help.setText(TRANS("Everyone in the room sees it at the top of their window. People on regular SonoBus see it as a chat line."), dontSendNotification);
        help.setFont(Font(13.0f));
        help.setJustificationType(Justification::topLeft);
        addAndMakeVisible(help);

        setupEditor(titleEdit, TRANS("Song title (or just paste a link below)"));
        setupEditor(keyEdit, TRANS("Key (e.g. Cm)"));
        setupEditor(tempoEdit, TRANS("Tempo"));
        setupEditor(notesEdit, TRANS("Note (e.g. capo 3, start at the bridge)"));
        titleEdit.setFont(Font(17.0f));
        tempoEdit.setInputRestrictions(12);
        keyEdit.setInputRestrictions(20);
        titleEdit.setInputRestrictions(120);
        notesEdit.setInputRestrictions(200);
        setupEditor(linkEdit, TRANS("Link to chart or chart list (Optional)"));
        linkEdit.setInputRestrictions(300);
        // TW156: Find is the main button. With "Show everyone" ticked it calls the song for everyone
        // (and its chart pops up for everyone); unticked it only shows you the chart.
        findButton.onClick = [this] { go(); };
        findButton.setColour(TextButton::buttonColourId, Colour(0xffe8a33d));
        findButton.setColour(TextButton::textColourOffId, Colours::black);
        sitesArrow.setColour(TextButton::buttonColourId, Colour(0xffe8a33d));
        sitesArrow.setColour(TextButton::textColourOffId, Colours::black);
        addAndMakeVisible(findButton);
        findButton.setConnectedEdges(Button::ConnectedOnRight);
        sitesArrow.setConnectedEdges(Button::ConnectedOnLeft);
        sitesArrow.onClick = [this] { showSitesMenu(); };
        addAndMakeVisible(sitesArrow);

        // TW140: "Search in" - the song list a title is looked up in when you press Find.
        // It stays on your choice while SonobusTW is open (Ultimate Guitar each time it starts).
        // Real Book (jazz): charts from realbook.site, everyone opens it in their own key.
        listLabel.setText(TRANS("Search in:"), dontSendNotification);
        listLabel.setFont(Font(13.0f));
        addAndMakeVisible(listLabel);
        for (int l = 0; l < SongSearch::numLists; ++l) {
            String name = SongSearch::listName(l);
            if (!listAllowed(l)) name << (l == SongSearch::keepers305 ? TRANS(" (only with John M in the room)") : TRANS(" (only in the Lounge)"));
            listChoice.addItem(name, l + 1);
            listChoice.setItemEnabled(l + 1, listAllowed(l));
        }
        {
            const int remembered = proc.getSongSearchList();
            // a list that can't be used here right now: Ultimate Guitar for now (your choice is kept)
            listChoice.setSelectedId((listAllowed(remembered) ? remembered : 0) + 1, dontSendNotification);
        }
        listChoice.setTooltip(TRANS("Where the song title is looked up when you press Find. Stays on your choice until you change it (Ultimate Guitar each time SonobusTW starts)."));
        listChoice.onChange = [this] { proc.setSongSearchList(selectedList()); pendingNoChart.clear(); setStatus({}); updateJazzControls(); };
        addAndMakeVisible(listChoice);
        for (int k = 0; k < 4; ++k) {
            auto * b = keyButtons.add(new TextButton(RealBook::keyLabel(k)));
            b->setColour(TextButton::buttonOnColourId, Colour(0xffe8a33d));
            b->setColour(TextButton::textColourOnId, Colours::black);
            b->setTooltip(TRANS("Your key: ") + RealBook::keyLabel(k) + " (" + RealBook::keyHint(k) + ")");
            b->onClick = [this, k] { proc.setSongJazzKey(k); updateJazzControls(); };
            addChildComponent(b);
        }
        autoToggle.setButtonText(TRANS("Open charts automatically"));
        autoToggle.setTooltip(TRANS("When someone calls a song, its chart opens in your web browser by itself (in your key for Real Book songs)."));
        autoToggle.setToggleState(proc.getSongAutoCharts(), dontSendNotification);
        autoToggle.onClick = [this] { proc.setSongAutoCharts(autoToggle.getToggleState()); };
        addAndMakeVisible(autoToggle);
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

        showEveryone.setButtonText(TRANS("Show everyone"));
        showEveryone.setTooltip(TRANS("Ticked: Find calls the song for everyone in the room (they see it, and its chart pops up for them). Unticked: Find only shows you the chart."));
        showEveryone.setToggleState(true, dontSendNotification);
        addAndMakeVisible(showEveryone);

        clearButton.setButtonText(TRANS("Clear Chart"));
        clearButton.setTooltip(TRANS("Take the song card away for everyone (e.g. at the end of the jam)."));
        clearButton.onClick = [this] {
            proc.callSong(SonobusAudioProcessor::SongCard());
            if (onCalled) onCalled();
            close();
        };
        clearButton.setEnabled(!now.isEmpty());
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

        logButton.setButtonText(TRANS("Open song log"));
        logButton.setTooltip(TRANS("Every song called, with the date and time - kept on this computer."));
        logButton.onClick = [this] {
            auto f = proc.getSongLogFile();
            if (f.existsAsFile()) f.revealToUser();
            else f.getParentDirectory().revealToUser();
        };
        addAndMakeVisible(logButton);

        setSize(480, 508);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(10);
        title.setBounds(r.removeFromTop(22));
        help.setBounds(r.removeFromTop(34));
        r.removeFromTop(4);
        titleEdit.setBounds(r.removeFromTop(30));
        r.removeFromTop(6);
        auto row = r.removeFromTop(28);
        keyEdit.setBounds(row.removeFromLeft(110));
        row.removeFromLeft(6);
        tempoEdit.setBounds(row.removeFromLeft(70));
        row.removeFromLeft(6);
        notesEdit.setBounds(row);
        r.removeFromTop(6);
        {
            auto jrow = r.removeFromTop(28);
            listLabel.setBounds(jrow.removeFromLeft(66));
            listChoice.setBounds(jrow.removeFromLeft(170).reduced(0, 2));
            jrow.removeFromLeft(6);
            for (int k = 0; k < keyButtons.size(); ++k) {
                keyButtons[k]->setBounds(jrow.removeFromLeft(k == 3 ? 56 : 36).reduced(0, 2));
                jrow.removeFromLeft(2);
            }
        }
        r.removeFromTop(8);
        auto buttons = r.removeFromTop(36);
        {
            auto f = buttons.removeFromLeft(196);
            sitesArrow.setBounds(f.removeFromRight(26));
            findButton.setBounds(f);
        }
        buttons.removeFromLeft(8);
        showEveryone.setBounds(buttons.removeFromLeft(130));
        buttons.removeFromLeft(4);
        clearButton.setBounds(buttons.removeFromRight(104).reduced(0, 3));
        r.removeFromTop(10);
        // the bottom: the link box (TW156), then Open charts automatically and the song log
        auto bottom = r.removeFromBottom(28);
        autoToggle.setBounds(bottom.removeFromLeft(220));
        logButton.setBounds(bottom.removeFromRight(130));
        r.removeFromBottom(6);
        linkEdit.setBounds(r.removeFromBottom(28));
        r.removeFromBottom(8);
        recentLabel.setBounds(r.removeFromTop(18));
        recentList.setBounds(r.reduced(0, 2));
    }

    // the arrow's menu: each site opens in your web browser
    void showSitesMenu()
    {
        PopupMenu m;
        int id = 1;
        for (auto & site : songSites()) {
            if (siteAllowed(site.first)) m.addItem(id, site.first);
            else m.addItem(id, site.first + (site.first == "305Keepers" ? TRANS(" (only with John M in the room)") : TRANS(" (only in the Lounge)")), false);
            ++id;
        }
        SafePointer<SongPanel> safeThis(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&sitesArrow).withMinimumWidth(180),
                        [safeThis] (int r) {
                            if (safeThis == nullptr || r <= 0 || r > (int) songSites().size()) return;
                            const auto & site = songSites()[(size_t) r - 1];
                            if (!safeThis->siteAllowed(site.first)) return;
                            if (site.first == "Sonobus Lounge Songs") {
                                // TW136: in its own SonobusTW window, so a song clicked there is called for everyone
                                LoungeSongs::open(safeThis->proc, safeThis->onCalled);
                                safeThis->close();
                            }
                            else if (site.first == "305Keepers") {
                                // TW137: also in its own window, so a song you SHARE there is called for everyone
                                LoungeSongs::open(safeThis->proc, safeThis->onCalled, LoungeSongs::keepers);
                                safeThis->close();
                            }
                            else LoungeSongs::openInBrowser(site.second);
                        });
    }
    bool siteAllowed (const String & name) const
    {
        // TW155: Sonobus Lounge Songs and 305Keepers work in any room, with anyone
        // (before: Lounge Songs only in "Lounge" / "The Lounge", 305Keepers only with John M there)
        ignoreUnused(name);
        return true;
    }
    void twTestShowSitesMenu() { showSitesMenu(); }   // test copies

private:
    void setupEditor (TextEditor & e, const String & hint)
    {
        e.setTextToShowWhenEmpty(hint, Colours::grey);
        e.setFont(Font(15.0f));
        e.addListener(this);
        addAndMakeVisible(e);
    }

    void textEditorReturnKeyPressed (TextEditor &) override { go(); }

    // TW156: the Find button (and Enter): call it for everyone, or show it just to you
    void go()
    {
        const String t = titleEdit.getText().trim();
        const int list = selectedList();
        const bool link = linkEdit.getText().trim().isNotEmpty() && !(prefillLink.isNotEmpty() && linkEdit.getText().trim() == prefillLink && t != prefillTitle.trim());
        if (t.isEmpty() && !link) {
            // nothing typed: the list's own page (Lounge Songs and 305Keepers in their SonobusTW window)
            if (list == SongSearch::loungeSongs) { LoungeSongs::open(proc, onCalled, LoungeSongs::lounge); close(); return; }
            if (list == SongSearch::keepers305) { LoungeSongs::open(proc, onCalled, LoungeSongs::keepers); close(); return; }
            if (list == SongSearch::njamp) { LoungeSongs::openInBrowser("https://njamp.us/"); return; }
            titleEdit.grabKeyboardFocus();
            return;
        }
        if (showEveryone.getToggleState()) { callNow(); return; }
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
    }
    void textEditorEscapeKeyPressed (TextEditor &) override { close(); }

    int selectedList() const { return jlimit(0, SongSearch::numLists - 1, listChoice.getSelectedId() - 1); }
    bool listAllowed (int list) const
    {
        if (list == SongSearch::loungeSongs) return siteAllowed("Sonobus Lounge Songs");
        if (list == SongSearch::keepers305) return siteAllowed("305Keepers");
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
        const int list = selectedList();
        findButton.setButtonText(list == SongSearch::realBook ? TRANS("Find on Real Book")
                                 : list == SongSearch::ultimateGuitar ? TRANS("Find on Ultimate Guitar")
                                 : TRANS("Find on ") + (list == SongSearch::loungeSongs ? String("Lounge Songs") : SongSearch::listName(list)));
        findButton.setTooltip(TRANS("Looks the song up in ") + SongSearch::listName(list)
                              + TRANS(". With Show everyone ticked, it's called for everyone and its chart pops up for everyone; unticked, only you see the chart. With nothing typed, opens the list itself."));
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
            if (onCalled) onCalled();
            close();
            return;
        }

        // pressed again after "not found": call it without a chart (the chat gets a search link)
        if (pendingNoChart == c.title + "|" + String(list)) {
            proc.callSong(c);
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
        setStatus(TRANS("Looking up \"") + c.title + TRANS("\" in ") + SongSearch::listName(list) + "...");
        SafePointer<SongPanel> safeThis(this);
        SongSearch::find(list, c.title, [safeThis, list, c] (const SongSearch::Result & r) {
            if (safeThis) safeThis->searchDone(list, c, r);
        });
    }

    // the lookup's answer
    void searchDone (int list, SonobusAudioProcessor::SongCard c, const SongSearch::Result & r)
    {
        searching = false;
        findButton.setEnabled(true);
        std::cout << "SONGSEARCH \"" << c.title << "\" in " << SongSearch::listName(list) << ": " << r.matches.size() << " found, "
                  << r.exact << " exact" << (r.closest ? " (the closest name)" : "") << (r.failed ? ", couldn't reach it" : "") << std::endl;
        for (auto & m : r.matches) std::cout << "SONGSEARCH   " << m.title << "  " << m.url << std::endl;
        if (r.matches.isEmpty() && onlyFinding) {
            onlyFinding = false;
            setStatus(TRANS("Not found in ") + SongSearch::listName(list) + ".");
            return;
        }
        if (r.matches.isEmpty()) {
            pendingNoChart = c.title + "|" + String(list);
            setStatus((r.failed ? TRANS("Couldn't reach ") + SongSearch::listName(list) : TRANS("Not found in ") + SongSearch::listName(list))
                      + TRANS(". Pick another list, or press Find again to call it without a chart."));
            return;
        }
        if (r.clear()) { pickMatch(list, c, r.matches.getReference(0)); return; }
        // close names / several artists: you pick - in a pop-up (and the list below)
        matchList = list;
        matchCard = c;
        matches = r.matches;
        showingMatches = true;
        setStatus((r.exact > 1 ? TRANS("Several songs called that in ") : TRANS("Songs like that in ")) + SongSearch::listName(list)
                  + (onlyFinding ? TRANS(" - pick the one to see:") : TRANS(" - pick the one to call:")));
        recentList.updateContent();
        recentList.repaint();
        showMatchesPopup(r);
    }

    // TW142: a pop-up offering the similar songs (the closest first); picking one calls it
    void showMatchesPopup (const SongSearch::Result & r)
    {
        PopupMenu m;
        m.addSectionHeader(r.exact > 1 ? TRANS("Which one?") : TRANS("Did you mean:"));
        for (int i = 0; i < matches.size() && i < 10; ++i)
            m.addItem(i + 1, matches.getReference(i).title + ((i == 0 && r.closest) ? TRANS("   (closest)") : String()));
        std::cout << "SONGSEARCH pop-up offers:";
        for (int i = 0; i < matches.size() && i < 10; ++i) std::cout << (i ? " | " : " ") << matches.getReference(i).title << ((i == 0 && r.closest) ? " (closest)" : "");
        std::cout << std::endl;
        if (!isShowing()) return;   // (test copies: a Song window that isn't on screen)
        SafePointer<SongPanel> safeThis(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&findButton).withMinimumWidth(260),
                        [safeThis] (int picked) {
                            if (safeThis && picked > 0) safeThis->twTestPickMatch(picked - 1);
                        });
    }

    // a found song picked: called for everyone - or, from the Find button, just shown to you
    void pickMatch (int list, const SonobusAudioProcessor::SongCard & c, const SongSearch::Match & m)
    {
        if (onlyFinding) {
            PopupMenu::dismissAllActiveMenus();
            onlyFinding = false;
            std::cout << "SONGSEARCH showing \"" << m.title << "\" (just to you) " << m.url << std::endl;
            showChart(list, m);
            linkEdit.setText(m.url, false);   // so Show everyone calls this one
            titleEdit.setText(m.title, false);
            showingMatches = false;
            setStatus(TRANS("Showing \"") + m.title + TRANS("\" - tick Show everyone and press Find to call it."));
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
        if (onCalled) onCalled();
        // TW146: the chart pops up for you too (everyone else gets it from the call)
        showChart(list, m);
        close();
    }

    // the chart in your web browser (Real Book in your key)
    void showChart (int list, const SongSearch::Match & m)
    {
        if (list == SongSearch::realBook) RealBook::resolve(m.title, proc.getSongJazzKey(), [] (const String & url) { LoungeSongs::openInBrowser(url); });
        else LoungeSongs::openInBrowser(m.url);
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
        });
    }

public:
    // test copies: look a title up in a list and call it as the Song window would
    void twTestSearch (int list, const String & title)
    {
        listChoice.setSelectedId(list + 1, sendNotification);
        titleEdit.setText(title, true);   // as if typed
        findButton.triggerClick();         // TW156: the Find button, Show everyone as it is (ticked at first)
    }
    void twTestPickMatch (int row) { if (showingMatches && isPositiveAndBelow(row, matches.size())) pickMatch(matchList, matchCard, matches.getReference(row)); }
    void twTestFind (int list, const String & title)
    {
        showEveryone.setToggleState(false, dontSendNotification);   // just you
        listChoice.setSelectedId(list + 1, sendNotification);
        titleEdit.setText(title, true);
        findButton.triggerClick();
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
    ToggleButton showEveryone;   // TW156: Find calls it for everyone (ticked, the default) or shows just you
    SongSitesArrow sitesArrow;
    ToggleButton autoToggle;
    Label listLabel;
    ComboBox listChoice;
    bool searching = false;
    bool onlyFinding = false;               // the Find button's lookup: show the chart to you, don't call it
    String prefillTitle, prefillLink;       // the song showing when the window opened
    String pendingNoChart;                  // "title|list" not found: pressing again calls it without a chart
    bool showingMatches = false;            // the list shows songs found (to pick from), not recent picks
    Array<SongSearch::Match> matches;
    int matchList = 0;
    SonobusAudioProcessor::SongCard matchCard;
    OwnedArray<TextButton> keyButtons;
};
