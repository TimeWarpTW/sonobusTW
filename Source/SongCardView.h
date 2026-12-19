// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW "Now Playing": the song card at the top of the window, and the window
// for calling a song (with suggestions from songs called before, and tonight's list).

#pragma once
#include "TwVoice.h"

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "RealBook.h"
#include "TWTheme.h"
#include "LoungeSongsWindow.h"
#include "SongSearch.h"
#include "SongRequestBox.h"
#include "TabletChart.h"
#include "TwCharts.h"

// Ultimate Guitar's search page for a song title
inline URL songSearchUrl (const String & title)
{
    return URL("https://www.ultimate-guitar.com/search.php").withParameter("search_type", "title").withParameter("value", title.trim());
}

// Opens the chart for a song: its pasted link; for a jazz card the Real Book page in your key;
// otherwise a search on Ultimate Guitar.
inline void openSongChart (const SonobusAudioProcessor::SongCard & card, int key, bool onComputer = false)
{
    // TW174: in your web browser or the SonobusTW Chart window (the setting); TW285: onComputer - even with the tablet on
    const String t = card.title;
    // TW301: a chart from the caller's computer: shown view-only once it's here (it comes from the caller)
    if (TwCharts::isId(card.chartId)) {
        const String id = card.chartId;
        if (! TwCharts::store().has(id)) {
            // TW317: a file someone sent is fetched only now (or when it may pop up), not as soon as they call
            if (card.by.isNotEmpty()) TwCharts::store().want(id, card.by);
            std::cout << "CHART \"" << t << "\": waiting for its chart from " << card.by << std::endl;
        }
        TwCharts::store().whenReady(id, [id, t, onComputer] {
            const String u = TwCharts::store().viewerUrl(id, t);
            std::cout << "CHART \"" << t << "\" from a file, view-only: " << u << std::endl;
            ChartView::open(u, t, onComputer);
        });
        return;
    }
    if (card.link.isNotEmpty()) ChartView::open(card.link, t, onComputer);
    else if (card.jazz) RealBook::resolve(card.title, key, [t, onComputer] (const String & url) { ChartView::open(url, t, onComputer); });
    else if (card.title.isNotEmpty()) ChartView::open(songSearchUrl(card.title).toString(true), t, onComputer);
}

// TW261: a called song's chart goes to the tablet page, even when it doesn't open on this computer
inline void sendSongToTablet (const SonobusAudioProcessor::SongCard & card, int key)
{
    if (!TabletChart::server().running() || card.isEmpty()) return;
    const String t = card.title, info = card.keyTempoText();
    if (TwCharts::isId(card.chartId)) {   // TW301: a chart from a file (once it's here)
        const String id = card.chartId;
        TwCharts::store().whenReady(id, [id, t, info] { ChartView::toTabletNow(TwCharts::store().viewerUrl(id, t), t, info); });
        return;
    }
    if (card.link.isNotEmpty()) ChartView::toTablet(card.link, t, info);
    else if (card.jazz) RealBook::resolve(card.title, key, [t, info] (const String & url) { ChartView::toTablet(url, t, info); });
    else ChartView::toTablet(songSearchUrl(card.title).toString(true), t, info);
}

// The card shown at the top of the window.
inline bool usualChartSite (const SonobusAudioProcessor::SongCard & c);   // TW320 (below)
// TW320: "SonobusTW Chart Pop-ups.txt" in the settings folder: one name per line (test copies: one file per test name)
inline File popUpFromFile (const String & me)
{
    if (ChartView::supportDir() == File()) return {};
    return ChartView::supportDir().getChildFile(ChartView::noBrowser() ? "SonobusTW-test Chart Pop-ups " + File::createLegalFileName(me) + ".txt"
                                                                       : String("SonobusTW Chart Pop-ups.txt"));
}

class SongBanner : public Component, public SettableTooltipClient
{
public:
    std::function<void()> onClick;
    std::function<void()> onClose;   // TW154: the x - hides the card (it shows again when a song is called)
    std::function<void()> onNext;    // TW270: Next (the top song of your set-list)
    // TW270: the top song of your set-list ("" - no Next button)
    void setNext (const String & title, int howMany)
    {
        nextButton.setVisible(title.isNotEmpty());
        MessageManager::callAsync([sp = Component::SafePointer<SongBanner>(this)] { if (sp) sp->checkHeight(); });   // TW322
        nextButton.setButtonText(String(CharPointer_UTF8("\xe2\x96\xb6 ")) + TRANS("Next: ") + title);
        nextButton.setTooltip(TRANS("Call \"") + title + TRANS("\" for everyone - the top song of your set-list")
                              + (howMany > 1 ? " (" + String(howMany - 1) + TRANS(" more after it)") : String()));
        resized();
        repaint();
    }
    String nextText() const { return nextButton.isVisible() ? nextButton.getButtonText() : String(); }
    std::function<void(const SonobusAudioProcessor::SongCard &)> onTrust;   // TW317: Trust <name> on the note
    // TW317: a song called by someone you don't trust (pop-ups on): a line under the card; or, with pop-ups off and
    // someone else's song on the card, a hint that its chart didn't pop up. Either makes the card taller.
    void setNote (const SonobusAudioProcessor::SongCard & n, bool hint)
    {
        note = n;
        popUpHint = hint && n.isEmpty();
        noteOpen.setVisible(!n.isEmpty());
        noteTrust.setVisible(!n.isEmpty());
        noteTrust.setButtonText(TRANS("Trust ") + n.by.substring(0, 24));
        noteTrust.setTooltip(TRANS("Let ") + n.by + TRANS("'s charts pop up on your screen until they leave the room"));
        resized();
        repaint();
    }
    bool hasNoteRow() const { return !note.isEmpty() || popUpHint; }
    // TW322: the buttons' width; too little room left for the words: the buttons go on a row of their own
    int buttonsWidth() const
    {
        int w = 24 + 6 + 84 + 6;
        if (nextButton.isVisible()) w += jlimit(90, 190, const_cast<TextButton&>(nextButton).getBestWidthForHeight(28)) + 6;
        if (linkButton.isVisible()) w += 104 + 6;
        if (keyButtons.size() > 0 && keyButtons[0]->isVisible()) w += 3 * 38 + 60 + 6;
        return w;
    }
    bool stackedFor (int width) const { return width - 24 - buttonsWidth() < 340; }
    bool stacked() const { return stackedFor(getWidth()); }
    std::function<void()> onWantsHeight;   // TW322: the editor lays the window out again
    void checkHeight() { if (isVisible() && getWidth() > 0 && getHeight() != heightFor(getWidth()) && onWantsHeight) onWantsHeight(); }
    int heightFor (int width) const { return (stackedFor(width) ? 88 : 54) + (hasNoteRow() ? 28 : 0); }
    String noteText() const
    {
        if (!note.isEmpty()) {
            const String site = URL(SonobusAudioProcessor::SongCard::cleanLink(note.link)).getDomain();
            return note.by + TRANS(" called \"") + note.title + TRANS("\" - this may be the song now. Their charts don't pop up unless you trust them.")
                   + (site.isNotEmpty() ? TRANS("  Chart: ") + site : String());
        }
        if (popUpHint) {   // TW320: why it didn't pop up
            if (proc != nullptr && proc->isSongTrusted(card.by) && !usualChartSite(card))
                return TRANS("Click Open Chart to see it - it's from a site you don't usually use, so it didn't pop up");
            return TRANS("Click Open Chart to see it - ") + card.by + TRANS("'s charts don't pop up (Call a song: \"Charts pop up from\")");
        }
        return {};
    }
    SonobusAudioProcessor::SongCard getNote() const { return note; }
    void twTestTrust() { noteTrust.triggerClick(); }
    Button & twTestXButton() { return closeButton; }   // test copies: the x
    SonobusAudioProcessor * proc = nullptr;

    SongBanner()
    {
        // TW317: the note's buttons
        noteOpen.setButtonText(TRANS("Open Chart"));
        noteOpen.setTooltip(TRANS("Open this chart yourself"));
        noteOpen.onClick = [this] { openSongChart(note, proc ? proc->getSongJazzKey() : 0, true); };
        addChildComponent(noteOpen);
        noteTrust.onClick = [this] { if (onTrust) onTrust(note); };
        addChildComponent(noteTrust);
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

        // TW270: Next - calls the top song of your set-list for everyone
        nextButton.setColour(TextButton::buttonColourId, Colour(0xff48f773).withAlpha(0.85f));
        nextButton.setColour(TextButton::textColourOffId, Colours::black);
        nextButton.onClick = [this] { if (onNext) onNext(); };
        addChildComponent(nextButton);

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

    void openChart() { openSongChart(card, proc ? proc->getSongJazzKey() : 0, true); }   // TW285: you asked: on this computer too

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
            linkButton.setTooltip(c.link.isNotEmpty() ? TRANS("Opens ") + c.link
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
        MessageManager::callAsync([sp = Component::SafePointer<SongBanner>(this)] { if (sp) sp->checkHeight(); });   // TW322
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
        // TW322: a new width (the window resized) may move the buttons to their own row, or back
        MessageManager::callAsync([sp = Component::SafePointer<SongBanner>(this)] { if (sp) sp->checkHeight(); });
        auto r = getLocalBounds().reduced(8, 7);
        if (hasNoteRow()) {   // TW317: the note's row at the bottom
            auto nr = r.removeFromBottom(22);
            r.removeFromBottom(4);
            if (noteTrust.isVisible()) { noteTrust.setBounds(nr.removeFromRight(130)); nr.removeFromRight(6); noteOpen.setBounds(nr.removeFromRight(100)); }
        }
        if (stacked()) r = r.removeFromBottom(28);   // TW322: the buttons' own row, under the words
        else if (r.getHeight() > 28) r = r.withSizeKeepingCentre(r.getWidth(), 28);   // TW322: buttons stay their usual height
        closeButton.setBounds(r.removeFromRight(24));
        r.removeFromRight(6);
        callButton.setBounds(r.removeFromRight(84));
        r.removeFromRight(6);
        if (nextButton.isVisible()) {   // TW270
            nextButton.setBounds(r.removeFromRight(jlimit(90, 190, nextButton.getBestWidthForHeight(r.getHeight()))));
            r.removeFromRight(6);
        }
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
        // TW298: the outline in the theme's highlight colour (was orange); Classic: a brighter blue so it shows
        g.setColour(TwTheme::isClassic() ? Colour(0xff2f8fd8) : Colour(TwTheme::current().accent2));
        g.drawRoundedRectangle(r, 6.0f, 1.5f);

        auto area = getLocalBounds().reduced(12, 2);
        if (hasNoteRow()) {   // TW317
            auto nr = area.removeFromBottom(30).withTrimmedBottom(6);
            if (noteTrust.isVisible()) nr.removeFromRight(130 + 6 + 100 + 6);
            g.setFont(Font(12.5f));
            g.setColour(note.isEmpty() ? Colour(0xffe8a33d) : TwTheme::fixText(Colours::lightgrey));
            g.drawFittedText(noteText(), nr, Justification::centredLeft, 2);
        }
        if (stacked()) { area.removeFromBottom(28 + 5 + 4); area.removeFromTop(4); }   // TW322: the buttons are on the row below
        else {
            area.removeFromRight(callButton.getWidth() + 6 + closeButton.getWidth() + 6);
            if (nextButton.isVisible()) area.removeFromRight(nextButton.getWidth() + 6);   // TW270
            if (linkButton.isVisible()) area.removeFromRight(linkButton.getWidth() + 8);
            if (keyButtons[0]->isVisible()) area.removeFromRight(4 * 38 + 22 + 6);
        }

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
        // TW317: where its link goes, so you can see it before opening it
        const String site = card.link.isNotEmpty() ? URL(SonobusAudioProcessor::SongCard::cleanLink(card.link)).getDomain() : String();
        if (site.isNotEmpty()) who << "\n" << TRANS("chart: ") << site;
        g.setFont(Font(12.0f));
        g.setColour (TwTheme::fixText(Colours::lightgrey));
        // TW322: as wide as its longest line needs (up to 40% of the space), so it isn't squeezed
        int whoNeed = 0;
        for (auto & ln : StringArray::fromLines(who)) whoNeed = jmax(whoNeed, g.getCurrentFont().getStringWidth(ln));
        const int whoW = jmin((area.getWidth() * 2) / 5, whoNeed + 8);
        g.drawFittedText(who, area.removeFromRight(whoW), Justification::centredRight, 2, 0.9f);
        area.removeFromRight(8);

        // TW322: the title, key and notes fit: smaller letters first (down to 14), then onto a second line
        auto build = [this] (float sz, bool wrap) {
            AttributedString as;
            as.setWordWrap(wrap ? AttributedString::byWord : AttributedString::none);
            as.append(String(CharPointer_UTF8("\xe2\x99\xab  ")), Font(sz), Colour(0xffe8a33d));
            as.append(card.title, Font(sz, Font::bold), TwTheme::fixText(Colours::white));
            const String kt = card.keyTempoText();
            if (kt.isNotEmpty()) as.append("   " + kt, Font(sz - 2.0f, Font::bold), Colour(0xffe8a33d));
            if (card.notes.isNotEmpty()) as.append("   " + card.notes, Font(jmax(12.0f, sz - 5.0f)), TwTheme::fixText(Colours::lightgrey));
            as.setJustification(Justification::centredLeft);
            return as;
        };
        auto oneLineWidth = [] (const AttributedString & as) { TextLayout tl; tl.createLayout(as, 100000.0f); return tl.getWidth(); };
        const float w = (float) area.getWidth();
        float sz = 19.0f;
        while (sz > 14.0f && oneLineWidth(build(sz, false)) > w) sz -= 1.0f;
        if (oneLineWidth(build(sz, false)) <= w) { build(sz, false).draw(g, area.toFloat()); return; }
        // two lines (still too long: the end is cut off with "...")
        for (float s2 = 16.0f; s2 >= 12.0f; s2 -= 1.0f) {
            TextLayout tl; tl.createLayout(build(s2, true), w);
            if (tl.getHeight() <= (float) area.getHeight() || s2 <= 12.0f) {
                if (tl.getNumLines() <= 2 && tl.getHeight() <= (float) area.getHeight()) { tl.draw(g, area.toFloat().withSizeKeepingCentre(w, tl.getHeight())); return; }
                if (s2 <= 12.0f) break;
            }
        }
        g.setFont(Font(14.0f, Font::bold));
        g.setColour(TwTheme::fixText(Colours::white));
        g.drawFittedText(card.title + (card.keyTempoText().isNotEmpty() ? "   " + card.keyTempoText() : String()), area, Justification::centredLeft, 2, 1.0f);
    }

    void mouseUp (const MouseEvent & e) override
    {
        if (e.mouseWasClicked() && onClick) onClick();
    }

private:
    SonobusAudioProcessor::SongCard card;
    SonobusAudioProcessor::SongCard note;   // TW317
    bool popUpHint = false;                 // TW317
    TextButton noteOpen, noteTrust;         // TW317
    TextButton linkButton, callButton, closeButton;
    TextButton nextButton;   // TW270
    OwnedArray<TextButton> keyButtons;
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

// TW217: "Get Charts From" - like a normal drop-down, but each saved songlist (a web page) has an x on its
// right end: click the x to remove that songlist, click the name to choose it
class ListChoiceBox : public ComboBox
{
public:
    int firstRemovableId = 100;
    int customId = 99;   // TW218: "Custom..." (last line): opens a link box, never stays chosen
    std::function<void (int id)> onRemove;
    std::function<bool (int id)> canRemove;   // TW315: other lines with an x (songlists added back by their link)
    std::function<void()> onCustom;
    Component::SafePointer<Component> shownMenu;   // test copies: the open menu (for a picture)

    void showPopup() override
    {
        PopupMenu m;
        for (int i = 0; i < getNumItems(); ++i) {
            const int id = getItemId(i);
            if (id == customId) { m.addSeparator(); m.addItem(id, getItemText(i)); }
            else if (id >= firstRemovableId || (canRemove && canRemove(id))) m.addCustomItem(id, std::make_unique<Item>(*this, id, getItemText(i), id == getSelectedId()), nullptr, getItemText(i));
            else m.addItem(id, getItemText(i), isItemEnabled(id), id == getSelectedId());
        }
        Component::SafePointer<ListChoiceBox> safeThis(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMinimumWidth(jmax(getWidth(), 260))
                            .withItemThatMustBeVisible(getSelectedId()).withStandardItemHeight(24),
                        [safeThis] (int result) {
                            if (safeThis != nullptr) {
                                safeThis->hidePopup();
                                if (result == safeThis->customId) { if (safeThis->onCustom) safeThis->onCustom(); }
                                else if (result != 0) safeThis->setSelectedId(result);
                            }
                        });
    }

private:
    struct Item : public PopupMenu::CustomComponent
    {
        Item (ListChoiceBox & b, int i, const String & t, bool ticked) : CustomComponent(false), box(b), id(i), text(t), tick(ticked) {}
        void getIdealSize (int & w, int & h) override { w = 40 + getLookAndFeel().getPopupMenuFont().getStringWidth(text) + 50; h = 24; }
        juce::Rectangle<int> xArea() const { return getLocalBounds().removeFromRight(34); }
        void paint (Graphics & g) override
        {
            auto & lf = getLookAndFeel();
            const bool overX = isMouseOver(true) && xArea().contains(getMouseXYRelative());
            if (isItemHighlighted() && !overX) g.fillAll(lf.findColour(PopupMenu::highlightedBackgroundColourId));
            const Colour txt = lf.findColour(isItemHighlighted() && !overX ? PopupMenu::highlightedTextColourId : PopupMenu::textColourId);
            g.setColour(txt);
            g.setFont(lf.getPopupMenuFont());
            auto r = getLocalBounds();
            auto left = r.removeFromLeft(r.getHeight() + 4);
            if (tick) g.drawText(String(CharPointer_UTF8("\xe2\x9c\x93")), left, Justification::centred);
            g.drawText(text, r.withTrimmedRight(32), Justification::centredLeft, true);
            auto x = xArea();
            if (overX) { g.setColour(Colour(0xffc0392b)); g.fillRoundedRectangle(x.reduced(4, 3).toFloat(), 4.0f); g.setColour(Colours::white); }
            else g.setColour(txt.withAlpha(0.9f));
            g.setFont(Font(24.0f));
            g.drawText(String(CharPointer_UTF8("\xc3\x97")), x, Justification::centred);
        }
        void mouseMove (const MouseEvent &) override { repaint(); }
        void mouseExit (const MouseEvent &) override { repaint(); }
        void mouseUp (const MouseEvent & e) override
        {
            if (xArea().contains(e.getPosition())) {   // x: remove it (and close the menu without choosing anything)
                Component::SafePointer<ListChoiceBox> b(&box);
                const int i = id;
                PopupMenu::dismissAllActiveMenus();
                MessageManager::callAsync([b, i] { if (b != nullptr && b->onRemove) b->onRemove(i); });
                return;
            }
            triggerMenuItem();
        }
        ListChoiceBox & box;
        int id;
        String text;
        bool tick;
    };
};

// TW221: an x at the right end of a text box: click it to empty the box (shows only when there's something in it)
class ClearX : public Component, public SettableTooltipClient
{
public:
    explicit ClearX (TextEditor & e) : editor(e)
    {
        setMouseCursor(MouseCursor::PointingHandCursor);
        setTooltip(TRANS("Clear"));
        editor.addAndMakeVisible(this);
        editor.setBorder(BorderSize<int>(1, 1, 1, 26));   // (the text stops short of the x)
    }
    std::function<void()> onClear;
    std::function<bool()> hasText;   // TW274: (default: the box isn't empty)
    bool showing() const { return hasText ? hasText() : !editor.isEmpty(); }
    void place() { const int sz = jmin(22, editor.getHeight() - 4); setBounds(editor.getWidth() - sz - 4, (editor.getHeight() - sz) / 2, sz, sz); }
    bool hitTest (int, int) override { return showing(); }
    void paint (Graphics & g) override
    {
        if (!showing()) return;
        const auto txt = editor.findColour(TextEditor::textColourId);
        auto b = getLocalBounds().toFloat().reduced(1.0f);
        if (over) { g.setColour(txt.withAlpha(0.18f)); g.fillEllipse(b); }
        g.setColour(txt.withAlpha(over ? 1.0f : 0.6f));
        const float d = b.getWidth() * 0.28f;
        const auto c = b.getCentre();
        g.drawLine(c.x - d, c.y - d, c.x + d, c.y + d, 1.8f);
        g.drawLine(c.x - d, c.y + d, c.x + d, c.y - d, 1.8f);
    }
    void mouseEnter (const MouseEvent &) override { over = true; repaint(); }
    void mouseExit (const MouseEvent &) override { over = false; repaint(); }
    void mouseUp (const MouseEvent & e) override { if (contains(e.getPosition())) click(); }
    void click()
    {
        if (!showing()) return;
        editor.setText({}, true);   // (as if you deleted it yourself)
        editor.grabKeyboardFocus();
        over = false;
        repaint();
        if (onClear) onClear();
    }
private:
    TextEditor & editor;
    bool over = false;
};

// TW304: a microphone at the right end of the song title box (left of its x): click it and say a song's name;
// the words go into the box as you speak (so the search runs), and it stops by itself after a short pause
class VoiceMic : public Component, public SettableTooltipClient, private Timer
{
public:
    explicit VoiceMic (TextEditor & e) : editor(e)
    {
        setMouseCursor(MouseCursor::PointingHandCursor);
        setTooltip(TRANS("Say a song's name: click, then speak. Your sending is muted while it listens, so the room doesn't hear you."));
        editor.addAndMakeVisible(this);
        editor.setBorder(BorderSize<int>(1, 1, 1, 52));   // (room for the microphone and the x)
        setVisible(TwVoice::available());
    }
    ~VoiceMic() override { onEnd = nullptr; onWords = nullptr; onStart = nullptr; if (mine) TwVoice::stop(); }
    std::function<StringArray()> hints;               // song titles to expect
    std::function<void()> onStart;                    // (mute sending)
    std::function<void(const String &)> onWords;      // the words so far
    std::function<void(const String &)> onEnd;        // finished; the text says what went wrong, if anything
    bool isListening() const { return mine && TwVoice::listening(); }
    void place() { const int sz = jmin(22, editor.getHeight() - 4); setBounds(editor.getWidth() - sz * 2 - 8, (editor.getHeight() - sz) / 2, sz, sz); }
    void click()
    {
        if (isListening()) { TwVoice::stop(); return; }
        mine = true;
        heard = false;
        askedMs = startedMs = lastWordsMs = Time::getMillisecondCounter();
        if (onStart) onStart();
        Component::SafePointer<VoiceMic> safeThis(this);
        TwVoice::start(hints ? hints() : StringArray(),
            [safeThis] (const String & text, bool) {
                if (safeThis == nullptr) return;
                safeThis->heard = true;
                safeThis->lastWordsMs = Time::getMillisecondCounter();
                if (safeThis->onWords) safeThis->onWords(text);
            },
            [safeThis] (const String & error) {
                if (safeThis == nullptr) return;
                safeThis->mine = false;
                safeThis->stopTimer();
                safeThis->repaint();
                if (safeThis->onEnd) safeThis->onEnd(error);
            });
        startTimer(100);
        repaint();
    }
    void paint (Graphics & g) override
    {
        const bool on = isListening();
        auto b = getLocalBounds().toFloat().reduced(1.0f);
        const auto txt = editor.findColour(TextEditor::textColourId);
        if (on) {
            const float pulse = 0.55f + 0.45f * std::sin((float) (Time::getMillisecondCounter() % 1000) / 1000.0f * MathConstants<float>::twoPi);
            g.setColour(Colour(0xffe04040).withAlpha(0.35f + 0.4f * pulse));
            g.fillEllipse(b);
        }
        else if (over) { g.setColour(txt.withAlpha(0.18f)); g.fillEllipse(b); }
        // a microphone: rounded head, a cup under it, a stand
        const auto c = on ? Colours::white : txt.withAlpha(over ? 1.0f : 0.7f);
        g.setColour(c);
        const float w = b.getWidth(), x = b.getCentreX(), top = b.getY() + w * 0.18f;
        g.fillRoundedRectangle(x - w * 0.13f, top, w * 0.26f, w * 0.40f, w * 0.13f);
        Path cup;
        cup.addCentredArc(x, top + w * 0.30f, w * 0.22f, w * 0.22f, 0.0f, MathConstants<float>::halfPi, MathConstants<float>::pi * 1.5f, true);
        g.strokePath(cup, PathStrokeType(1.5f));
        g.drawLine(x, top + w * 0.52f, x, top + w * 0.64f, 1.5f);
        g.drawLine(x - w * 0.12f, top + w * 0.64f, x + w * 0.12f, top + w * 0.64f, 1.5f);
    }
    void mouseEnter (const MouseEvent &) override { over = true; repaint(); }
    void mouseExit (const MouseEvent &) override { over = false; repaint(); }
    void mouseUp (const MouseEvent & e) override { if (contains(e.getPosition())) click(); }
private:
    void timerCallback() override
    {
        repaint();   // (the pulse)
        if (! isListening()) return;
        const uint32 t = Time::getMillisecondCounter();
        if (! TwVoice::hearing()) {   // (still waiting for the macOS permission question: up to a minute)
            startedMs = lastWordsMs = t;
            if (t - askedMs > 60000) TwVoice::stop();
            return;
        }
        // done: a short pause after some words, or nothing said for 8 s, or 15 s in all
        if ((heard && t - lastWordsMs > 1500) || (! heard && t - startedMs > 8000) || t - startedMs > 15000) TwVoice::stop();
    }
    TextEditor & editor;
    bool over = false, mine = false, heard = false;
    uint32 askedMs = 0, startedMs = 0, lastWordsMs = 0;
};

// TW224: closes the Call a song window (set by SongWindow, below)
// TW235: a small x (draws itself; onClick when pressed) - the "clear the list" x above the songs list
class SmallX : public Component, public SettableTooltipClient
{
public:
    SmallX() { setMouseCursor(MouseCursor::PointingHandCursor); }
    std::function<void()> onClick;
    void paint (Graphics & g) override { paintX(g, getLocalBounds().toFloat().reduced(1.0f), findColour(Label::textColourId), over); }   // (the colour of the heading next to it)
    static void paintX (Graphics & g, juce::Rectangle<float> b, Colour c, bool hot)
    {
        if (hot) { g.setColour(c.withAlpha(0.18f)); g.fillEllipse(b); }
        g.setColour(c.withAlpha(hot ? 1.0f : 0.6f));
        const float d = b.getWidth() * 0.28f;
        const auto m = b.getCentre();
        g.drawLine(m.x - d, m.y - d, m.x + d, m.y + d, 1.8f);
        g.drawLine(m.x - d, m.y + d, m.x + d, m.y - d, 1.8f);
    }
    void mouseEnter (const MouseEvent &) override { over = true; repaint(); }
    void mouseExit (const MouseEvent &) override { over = false; repaint(); }
    void mouseUp (const MouseEvent & e) override { if (contains(e.getPosition()) && onClick) onClick(); }
private:
    bool over = false;
};

inline std::function<void()> & songWindowCloser() { static std::function<void()> f; return f; }
// TW307: puts a fresh Call a song (with this "called" callback) in the open window (set by SongWindow, below)
inline std::function<void(std::function<void()>)> & songWindowRefresher() { static std::function<void(std::function<void()>)> f; return f; }

// TW320: a chart from a site you usually use (so a trusted name's chart may pop up): the songlists' sites, the Real Book,
// Google Drive/Sheets, Chordie, your saved songlist pages, a file sent by the caller, or no link at all
inline bool usualChartSite (const SonobusAudioProcessor::SongCard & c)
{
    if (c.chartId.isNotEmpty() || c.link.trim().isEmpty()) return true;
    const String host = URL(SonobusAudioProcessor::SongCard::cleanLink(c.link)).getDomain().toLowerCase();
    if (host.isEmpty()) return false;
    auto under = [&host] (const String & d) { return host == d || host.endsWith("." + d); };
    for (auto d : { "ultimate-guitar.com", "ricksepulveda.com", "305keepers.com", "njamp.us", "realbook.site", "drive.google.com",
                    "docs.google.com", "chordie.com" })
        if (under(d)) return true;
    for (auto & pg : SongSearch::savedPages())
        if (under(URL(pg.url).getDomain().toLowerCase())) return true;
    return false;
}

inline StringArray & popUpTestAnswers() { static StringArray a; return a; }   // test copies: "yes"/"no" for each
// TW320: ticking someone in "Charts pop up from" (the first time after SonobusTW opens): one warning. done(true) = go ahead
inline void askChartPopUpFrom (Component * parent, const StringArray & names, std::function<void(bool)> done)
{
    if (! popUpTestAnswers().isEmpty()) {
        const bool yes = popUpTestAnswers()[0] == "yes";
        popUpTestAnswers().remove(0);
        std::cout << "SONG pop-up warning (test): " << (yes ? "yes" : "no") << std::endl;
        done(yes);
        return;
    }
    auto * w = new AlertWindow(TRANS("Let their charts pop up?"),
                               TRANS("Charts called by ") + names.joinIntoString(", ") + TRANS(" will open by themselves on your screen - in every session, until you untick them.") + "\n\n"
                               + TRANS("Only tick people you know. SonobusTW goes by the name, so someone else using the same name could do it too - "
                                       "but a chart from a site you don't usually use never pops up (you get Open Chart on the song card instead).") + "\n\n"
                               + TRANS("Never type a password or payment details into a page that popped up by itself."),
                               MessageBoxIconType::WarningIcon, parent);
    w->addButton(TRANS("Let them pop up"), 1);
    w->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));
    w->setAlwaysOnTop(true);
    w->enterModalState(true, ModalCallbackFunction::create([done] (int r) {
        std::cout << "SONG pop-up warning: " << (r == 1 ? "yes" : "cancelled") << std::endl;
        done(r == 1);
    }), true);
    w->toFront(true);
}

class SongPanel : public Component, public FileDragAndDropTarget, private TextEditor::Listener, private Timer
{
public:
    SongPanel (SonobusAudioProcessor & p, std::function<void()> called) : proc(p), onCalled(std::move(called))
    {
        openedAtChange = proc.getSongChangeCount();   // TW223: a song called from here = the count moves on
        // songs called since the app opened, the most recent on top
        const auto log = proc.getSongLog();
        for (int i = log.size(); --i >= 0;)
            if (!hiddenRecent().contains(recentKey(log.getReference(i)))) recent.add(log.getReference(i));   // TW235: (not the ones you removed)

        title.setText(TRANS("Call a song"), dontSendNotification);
        title.setFont(Font(15.0f, Font::bold));
        addAndMakeVisible(title);
        help.setText(TRANS("Everyone sees it at the top of their window (regular SonoBus: as a chat line)."), dontSendNotification);
        help.setFont(Font(13.0f));
        help.setJustificationType(Justification::topLeft);
        addAndMakeVisible(help);

        setupEditor(titleEdit, TRANS("Song title or paste a link"));   // TW274: links go here too (the link box is hidden)
        setupEditor(keyEdit, TRANS("Key (e.g. Cm)"));
        setupEditor(tempoEdit, TRANS("Tempo"));
        setupEditor(notesEdit, TRANS("Note (e.g. capo 3, start at the bridge)"));
        // TW165: the song title box is bigger and tinted so it stands out
        titleEdit.setFont(Font(20.0f));
        nameLine.setFont(Font(14.0f, Font::bold));
        nameLine.setColour(Label::textColourId, Colour(0xffa9c8e8));
        nameLine.setInterceptsMouseClicks(false, false);
        nameLine.setMinimumHorizontalScale(0.7f);
        addAndMakeVisible(nameLine);
        titleEdit.setIndents(8, 8);
        titleEdit.setColour(TextEditor::backgroundColourId, Colour(0xff23354f));
        titleEdit.setColour(TextEditor::outlineColourId, Colour(0xffe8a33d).withAlpha(0.7f));
        titleEdit.setColour(TextEditor::focusedOutlineColourId, Colour(0xffe8a33d));
        tempoEdit.setInputRestrictions(12);
        keyEdit.setInputRestrictions(20);
        titleEdit.setInputRestrictions(500);   // TW278: a pasted link stays in the box (long links too)
        notesEdit.setInputRestrictions(200);
        setupEditor(linkEdit, String(CharPointer_UTF8("\xe2\x80\xa6")) + TRANS("or paste a chart, webpage with charts or a Google folder link"));   // TW221
        linkEdit.setInputRestrictions(300);
        // TW274: simpler window: no Key / Tempo / Note boxes, and no link box (a link pasted in the title box
        // is kept here, out of sight). The title box's x clears both.
        for (auto * e : { &keyEdit, &tempoEdit, &notesEdit, &linkEdit }) e->setVisible(false);
        titleClear.hasText = [this] { return !titleEdit.isEmpty() || linkEdit.getText().trim().isNotEmpty(); };
        titleClear.onClear = [this] { linkEdit.clear(); lastLinkText.clear(); prefillLink.clear(); setStatus({}); };
        // TW304: say a song's name (the microphone in the title box)
        titleMic.hints = [this] {
            StringArray t;
            for (auto & c : recent) t.addIfNotAlreadyThere(c.title.upToFirstOccurrenceOf(" - ", false, false).trim());
            t.removeEmptyStrings();
            return t;
        };
        titleMic.onStart = [this] {
            setStatus(TRANS("Listening... say the song's name."));
            if (auto * m = proc.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute))
                if (m->getValue() < 0.5f) { m->setValueNotifyingHost(1.0f); voiceMuted = true; }
        };
        titleMic.onWords = [this] (const String & said) {
            // (a "find" said first, out of habit from "find" listening, isn't part of the song's name)
            String words = said.trim();
            if (words.toLowerCase().startsWith("find") && (words.length() == 4 || ! CharacterFunctions::isLetterOrDigit(words[4])))
                words = words.substring(4).trimCharactersAtStart(" ,.:;!?-").trim();
            linkEdit.clear(); lastLinkText.clear(); prefillLink.clear();
            titleEdit.setText(words, true);   // (as if typed: the search runs)
            titleEdit.moveCaretToEnd();
        };
        titleMic.onEnd = [this] (const String & error) {
            if (voiceMuted) {
                voiceMuted = false;
                if (auto * m = proc.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute)) m->setValueNotifyingHost(0.0f);
            }
            setStatus(error);
            titleEdit.grabKeyboardFocus();
            if (error.isEmpty() && titleEdit.getText().trim().isNotEmpty()) TwVoice::listenForView(30);   // TW305: then "view" opens it
        };
        // TW165: two buttons instead of Find + a "Show everyone" tick box:
        // "Play for everyone" calls the song for the room (its chart pops up for everyone),
        // "Just show me" only opens the chart for you.
        findButton.setButtonText(String(CharPointer_UTF8("\xe2\x96\xb6 ")) + TRANS("View/Send Chart to Everyone"));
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
        // TW193: Take requests - you're running the jam: everyone's requests come to you
        takeRequestsToggle.setButtonText(TRANS("Take requests"));
        takeRequestsToggle.setTooltip(TRANS("Tick this if you're running the jam: everyone's song requests come to you. (Off when nobody ticks it: requests go to whoever called the last song.)"));
        takeRequestsToggle.setToggleState(proc.isTakingRequests(), dontSendNotification);
        takeRequestsToggle.onClick = [this] {
            proc.setTakingRequests(takeRequestsToggle.getToggleState());
            updateRequestsLabel();
            setStatus(takeRequestsToggle.getToggleState() ? TRANS("You're taking requests: everyone's requests come to you.")
                                                          : TRANS("You're not taking requests any more."));
        };
        // TW252: the chart leader replaces Take requests (the toggle stays hidden)
        takeRequestsToggle.setVisible(false);
        leaderButton.setButtonText(TRANS("Vote for leader") + String(CharPointer_UTF8(" \xe2\x96\xbe")));   // TW274: next to "Chart leader:"
        leaderButton.setTooltip(TRANS("Vote for who the chart leader is: the one whose songs everyone sees (chat, the top of the window, charts opening for everyone, requests). Someone else becomes leader once at least 2 people pick them; otherwise it's whoever started the room."));
        leaderButton.onClick = [this] { showLeaderMenu(); };
        addAndMakeVisible(leaderButton);
        leaderLabel.setText(TRANS("Chart leader:"), dontSendNotification);   // TW274
        leaderLabel.setFont(Font(13.0f));
        addAndMakeVisible(leaderLabel);
        browseButton.setButtonText(TRANS("Browse this Songlist"));
        browseButton.onClick = [this] { browseList(); };
        addAndMakeVisible(browseButton);

        // TW140: "Get Charts From" (was "Search in") - the song list a title is looked up in.
        // It stays on your choice while SonobusTW is open (Ultimate Guitar each time it starts).
        // Real Book (jazz): charts from realbook.site, everyone opens it in their own key.
        // TW274: "Songlist Source", bigger, and its menu stands out more
        listLabel.setText(TRANS("Songlist Source") + String(CharPointer_UTF8(" \xe2\x80\x93 ")) + TRANS("Get Charts From:"), dontSendNotification);
        listLabel.setFont(Font(16.0f, Font::bold));
        listLabel.setColour(Label::textColourId, Colour(0xffe8a33d));
        listChoice.setColour(ComboBox::outlineColourId, Colour(0xffe8a33d));
        listChoice.setColour(ComboBox::backgroundColourId, Colour(0xff23354f));
        addAndMakeVisible(listLabel);
        {   // TW182: the Google Drive folder you used last
            const String f = proc.getSongDriveFolder();
            if (f.isNotEmpty() && SongSearch::driveFolder().id.isEmpty())
                SongSearch::driveFolder() = { f.upToFirstOccurrenceOf("|", false, false), f.fromFirstOccurrenceOf("|", false, false), proc.getSongDriveFolderKey() };
        }
        loadSavedPages();   // TW217
        fillListChoice();
        {
            const int remembered = proc.getSongSearchList();
            // a list that can't be used here right now: Ultimate Guitar for now (your choice is kept)
            listChoice.setSelectedId(idForList(listAllowed(remembered) ? remembered : 0), dontSendNotification);
        }
        lastListId = listChoice.getSelectedId();
        listChoice.setTooltip(TRANS("Where the song title is looked up for its chart. Stays on your choice until you change it (Ultimate Guitar each time SonobusTW starts)."));
        listChoice.onChange = [this] {
            if (listChoice.getSelectedId() == customId) {   // TW218: picked with the keyboard: back to the list it was on
                listChoice.setSelectedId(lastListId, dontSendNotification);
                askCustomLink();
                return;
            }
            lastListId = listChoice.getSelectedId();
            if (listChoice.getSelectedId() >= firstPageId) {   // TW217: a saved web page
                SongSearch::chosenPage() = listChoice.getSelectedId() - firstPageId;
                proc.setSongWebListChosen(SongSearch::chosenPage());
            }
            proc.setSongSearchList(selectedList()); pendingNoChart.clear(); setStatus({}); updateJazzControls();
            if (showingMatches || matches.size() > 0) {   // TW235: a new songlist: the songs listed from the last one go
                std::cout << "SONGLIST new songlist chosen: cleared " << matches.size() << " songs listed" << std::endl;
                matches.clear();
                showingMatches = false;
                recentList.deselectAllRows();
                recentList.updateContent(); updateClearListX();
                recentList.repaint();
            }
            if (selectedList() == SongSearch::googleDrive)   // TW233: the Google Drive line's folder: save it as its own songlist?
                offerSaveDrive(SongSearch::driveFolder().id, SongSearch::driveFolder().key);
        };
        listChoice.firstRemovableId = firstPageId;
        listChoice.onRemove = [this] (int id) { if (id >= firstPageId) removePage(id - firstPageId); else removeAddedList(id - 1); };
        listChoice.canRemove = [] (int id) { return specialListLink(id - 1).isNotEmpty() && listAdded(id - 1); };   // TW315
        listChoice.customId = customId;
        listChoice.onCustom = [this] { askCustomLink(); };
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
        // TW320: "Charts pop up from:" - tick the people whose charts may open by themselves (remembered by name)
        autoToggle.setTooltip(TRANS("Pick whose charts open by themselves on your screen when they call a song (tick as many as you like - remembered for next time). "
                                    "Anyone else: you see the song card and click Open Chart yourself. A chart from a site you don't usually use never pops up."));
        updatePopUpButton();
        popUpsSeen = proc.getPopUpChanges();
        autoToggle.onClick = [this] { showPopUpFromMenu(); };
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
        // TW254: which screen the Chart window opens on
        chartScreen.addItem(TRANS("2nd screen"), 1);
        chartScreen.addItem(TRANS("This screen"), 2);
        chartScreen.addItem(TRANS("Tablet"), 3);   // TW288: was its own "Show charts on a tablet" tick box
        chartScreen.setSelectedId(proc.getChartTablet() ? 3 : proc.getChartOtherScreen() ? 1 : 2, dontSendNotification);
        chartScreen.setTooltip(TRANS("Where charts show: the SonobusTW Chart window on a second screen (if you have one - the screen SonobusTW isn't on) or on this screen; or on a tablet (iPad or Android) on the same Wi-Fi instead of this computer - open the address shown below once in the tablet's web browser. With Tablet, the song card's Open Chart button still opens a chart here."));
        chartScreen.onChange = [this] {
            const bool tablet = chartScreen.getSelectedId() == 3;   // TW288
            if (tablet != proc.getChartTablet()) {
                proc.setChartTablet(tablet);
                if (tablet) TabletChart::server().start(); else TabletChart::server().stop();
                TabletAdb::enabled() = tablet && proc.getTabletCloseUg();   // TW294
                std::cout << "CHART tablet setting: " << (tablet ? "on" : "off") << std::endl;
                updateTabletAddress();
                if (moreOpen()) setMoreOpen(true);   // the address line comes or goes
            }
            if (tablet) return;
            const bool other = chartScreen.getSelectedId() == 1;
            proc.setChartOtherScreen(other);
            ChartView::otherScreen() = other;
            ChartView::forgetPlace();   // (your choice wins over where you last put it)
            std::cout << "CHART screen setting: " << (other ? "2nd screen" : "this screen") << std::endl;
        };
        addAndMakeVisible(chartScreen);
        // TW200: multi-page charts (Sonobus Lounge Songs): one page under another, or side by side
        pagesLabel.setText(TRANS("Chart pages:"), dontSendNotification);
        pagesLabel.setFont(Font(13.0f));
        addAndMakeVisible(pagesLabel);
        pagesChoice.addItem(TRANS("Vertical: one under another (scroll down)"), 1);
        pagesChoice.addItem(TRANS("Side by side (Lounge viewer)"), 2);
        pagesChoice.setSelectedId(proc.getChartScrollPages() ? 1 : 2, dontSendNotification);
        pagesChoice.setTooltip(TRANS("Charts with several pages (Sonobus Lounge Songs): show the pages one under another at a readable size and scroll down, or side by side in the Lounge's own viewer."));
        pagesChoice.onChange = [this] {
            const bool scroll = pagesChoice.getSelectedId() == 1;
            proc.setChartScrollPages(scroll);
            ChartView::scrollPages() = scroll;
            std::cout << "CHART pages setting: " << (scroll ? "one under another" : "side by side") << std::endl;
        };
        addAndMakeVisible(pagesChoice);
        // TW216: forget the websites whose "Not a secure page" answer you asked SonobusTW to remember
        sitesLabel.setText(TRANS("Not-secure sites:"), dontSendNotification);
        sitesLabel.setFont(Font(13.0f));
        addAndMakeVisible(sitesLabel);
        forgetSitesButton.setTooltip(TRANS("Websites whose \"Not a secure page\" answer you asked SonobusTW to remember (open or don't open). Click to forget them, so it asks again."));
        forgetSitesButton.onClick = [this] { ChartView::forgetRememberedSites(); updateForgetSites(); sitesLabel.setText(TRANS("Forgotten."), dontSendNotification); };
        addAndMakeVisible(forgetSitesButton);
        updateForgetSites();
        // TW294: an Android tablet's Ultimate Guitar app: closed and reopened on each new chart (adb, Wireless debugging)
        adbToggle.setButtonText(TRANS("Android tablet: close & reopen the Ultimate Guitar app for each song"));
        adbToggle.setTooltip(TRANS("The Ultimate Guitar app on an Android tablet ignores a new chart while it's open. With this on, this computer closes the app on the tablet and starts it on the new song's chart (using the tablet's Wireless debugging: turn it on in Developer options, and press Pair tablet once)."));
        adbToggle.setToggleState(proc.getTabletCloseUg(), dontSendNotification);
        adbToggle.onClick = [this] {
            const bool on = adbToggle.getToggleState();
            proc.setTabletCloseUg(on);
            TabletAdb::enabled() = on && proc.getChartTablet();
            std::cout << "TABLETADB setting: " << (on ? "on" : "off") << std::endl;
            if (on) TabletAdb::refreshStatus();
            if (moreOpen()) setMoreOpen(true);   // the status line comes or goes
        };
        addAndMakeVisible(adbToggle);
        pairButton.setButtonText(TRANS("Pair tablet..."));
        pairButton.setTooltip(TRANS("Once: on the tablet, Developer options > Wireless debugging > Pair device with pairing code - then type its code and address here."));
        pairButton.onClick = [this] { pairTablet(); };
        addAndMakeVisible(pairButton);
        findTabletButton.setButtonText(TRANS("Find tablet"));   // TW316
        findTabletButton.setTooltip(TRANS("Looks for the tablet on this Wi-Fi (takes a minute or two). Only works when you're not in a room, because looking slows the Wi-Fi."));
        findTabletButton.onClick = [this] {
            SafePointer<SongPanel> safeThis(this);
            TabletAdb::searchNow([safeThis] (const String & msg) { if (safeThis) safeThis->adbStatus.setText(msg, dontSendNotification); });
            adbStatus.setText(TabletAdb::inRoom() ? TRANS("Leave the room first: looking for the tablet slows the Wi-Fi and makes everyone's sound uneven.") : TabletAdb::status(), dontSendNotification);
        };
        addChildComponent(findTabletButton);
        adbStatus.setFont(Font(13.0f));
        adbStatus.setColour(Label::textColourId, Colour(0xffe8a33d));
        addAndMakeVisible(adbStatus);
        // TW261: charts on a tablet (a small web page on your Wi-Fi) - TW288: chosen in "Show charts in" (Tablet);
        // its address on its own line under that, bigger
        tabletAddress.setFont(Font(19.0f, Font::bold));
        tabletAddress.setColour(Label::textColourId, Colour(0xffe8a33d));
        tabletAddress.setTooltip(TRANS("Type this address into the tablet's web browser (the tablet must be on the same Wi-Fi as this computer)."));
        addAndMakeVisible(tabletAddress);
        // TW286: Ultimate Guitar Pro subscribers: your own charts as the "Official" version
        ugProLabel.setText(TRANS("Ultimate Guitar:"), dontSendNotification);
        ugProLabel.setFont(Font(13.0f));
        addAndMakeVisible(ugProLabel);
        ugProToggle.setButtonText(TRANS("I have Ultimate Guitar Pro (open the Official version for me)"));
        ugProToggle.setTooltip(TRANS("Tick this if you pay for Ultimate Guitar Pro: your Ultimate Guitar charts open as the song's Official version, with a track for each instrument (pick yours on the page). Everyone else in the room still gets the free chart. Songs with no Official version open as usual."));
        ugProToggle.setToggleState(proc.getUgPro(), dontSendNotification);
        ugProToggle.onClick = [this] {
            const bool on = ugProToggle.getToggleState();
            proc.setUgPro(on);
            SongSearch::ugPro() = on;
            std::cout << "UGPRO setting: " << (on ? "on" : "off") << std::endl;
        };
        addAndMakeVisible(ugProToggle);
        // TW296: Lounge / 305Keepers / NJAMP songs on Ultimate Guitar (its own tick box)
        ugListsToggle.setButtonText(TRANS("Open Lounge songs in Ultimate Guitar"));
        ugListsToggle.setTooltip(TRANS("Songs from Sonobus Lounge Songs open (for you) on Ultimate Guitar instead: the Official version if \"I have Ultimate Guitar Pro\" is ticked, otherwise (or if there's none) the most popular Chords chart. If Ultimate Guitar doesn't have the song, the songlist's own chart opens. Real Book and your own songlists don't change, and everyone else in the room still gets the usual chart."));
        ugListsToggle.setToggleState(proc.getUgSonglists(), dontSendNotification);
        ugListsToggle.onClick = [this] {
            const bool on = ugListsToggle.getToggleState();
            proc.setUgSonglists(on);
            SongSearch::ugSonglists() = on;
            std::cout << "UGPRO songlists setting: " << (on ? "on" : "off") << std::endl;
        };
        addAndMakeVisible(ugListsToggle);
        // TW304: always listening for "find" + a song's name
        voiceLabel.setText(TRANS("Voice:"), dontSendNotification);
        addAndMakeVisible(voiceLabel);
        voiceFindToggle.setButtonText(TRANS("Listen for \"find\" + a song name"));
        voiceFindToggle.setTooltip(TRANS("While this is on, SonobusTW listens all the time: say \"find\" and a song's name (\"find Mustang Sally\") and Call a song opens with it, ready to pick. Then \"view\" presses the green button, and if a list of songs pops up, \"third choice\" (or \"number 3\") picks that one. \"Close chart\" closes the chart and brings Call a song back. Only what follows \"find\" does anything. The room hears you say it (sending isn't muted). Uses a little more power while on. With Dictation on (System Settings > Keyboard > Dictation) it all stays on this Mac; otherwise Apple's online recognition hears it."));
        voiceFindToggle.setToggleState(proc.getVoiceFind(), dontSendNotification);
        voiceFindToggle.onClick = [this] {
            const bool on = voiceFindToggle.getToggleState();
            proc.setVoiceFind(on);
            TwVoice::setFindListening(on);
            std::cout << "VOICE find setting: " << (on ? "on" : "off") << std::endl;
            updateTabletAddress();
        };
        addAndMakeVisible(voiceFindToggle);
        // TW318: the language your voice is listened for in
        voiceLangLabel.setText(TRANS("Voice language:"), dontSendNotification);
        addAndMakeVisible(voiceLangLabel);
        {
            const auto codes = TwVoice::languageCodes();
            for (int i = 0; i < codes.size(); ++i) voiceLangChoice.addItem(TwVoice::languageName(codes[i]), i + 1);
            voiceLangChoice.setSelectedId(jmax(0, codes.indexOf(proc.getVoiceLanguage())) + 1, dontSendNotification);
        }
        voiceLangChoice.setTooltip(TRANS("The language your voice is listened for in (song titles and the words below). English words (find, view, close chart, third choice) always work too. Spanish: busca / ver / cierra la partitura / tercera. Italian: cerca / vedi / chiudi lo spartito / terza. German: such / zeig / schliess die Noten / dritte. French: cherche / voir / ferme la partition / troisieme. Dutch: zoek / toon / sluit de akkoorden / derde."));
        voiceLangChoice.onChange = [this] {
            const String code = TwVoice::languageCodes()[voiceLangChoice.getSelectedId() - 1];
            proc.setVoiceLanguage(code);
            TwVoice::setLanguage(code);
            std::cout << "VOICE language setting: " << code << std::endl;
        };
        addAndMakeVisible(voiceLangChoice);
        if (! TwVoice::available()) voiceLangChoice.setEnabled(false);
        voiceFindStatus.setFont(Font(12.0f));
        voiceFindStatus.setColour(Label::textColourId, Colour(0xffa9c8e8));
        addAndMakeVisible(voiceFindStatus);
        if (! TwVoice::available()) voiceFindToggle.setEnabled(false);
        updateTabletAddress();
        updateJazzControls();

        // start from the song that's showing, so a small change (new key) is easy
        const auto now = proc.getNowPlaying();
        const bool empty = startEmpty();   // TW307: reopened after a call with "Stay open": an empty box for the next song
        startEmpty() = false;
        if (!now.isEmpty() && !empty) {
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

        showRecentLabel();
        recentLabel.setFont(Font(13.0f, Font::bold));
        addAndMakeVisible(recentLabel);
        // TW235: x at the top right of the songs list: removes all the songs listed
        clearListX.setTooltip(TRANS("Remove all the songs listed"));
        clearListX.onClick = [this] { removeAllListed(); };
        addChildComponent(clearListX);
        recentModel.owner = this;   // (before setModel - the list asks it for rows right away)
        recentList.setModel(&recentModel);
        updateClearListX();   // TW235
        recentList.setRowHeight(24);
        recentList.setColour(ListBox::backgroundColourId, Colour(0x33000000));
        addAndMakeVisible(recentList);

        // TW270: your set-list (songs lined up to call next), in a tab next to Recent picks
        recentTab.setButtonText(TRANS("Recent picks"));
        recentTab.setTooltip(TRANS("Songs called this session"));
        recentTab.onClick = [this] { showSetTab(false); };
        recentTab.setConnectedEdges(Button::ConnectedOnRight);
        addAndMakeVisible(recentTab);
        setTab.setTooltip(TRANS("Your set-list: songs you've lined up to call next (only you see it; kept between sessions). The Next button on the main window calls the top one."));
        setTab.onClick = [this] { showSetTab(true); };
        setTab.setConnectedEdges(Button::ConnectedOnLeft);
        addAndMakeVisible(setTab);
        setModel.owner = this;
        setListView.setModel(&setModel);
        setListView.setRowHeight(24);
        setListView.setColour(ListBox::backgroundColourId, Colour(0x33000000));
        addChildComponent(setListView);
        addSetButton.setButtonText(TRANS("Add Song to Set-list"));
        addSetButton.setTooltip(TRANS("Put the song above at the end of your set-list (instead of playing it now)"));
        addSetButton.onClick = [this] { addCurrentToSetList(); };
        addAndMakeVisible(addSetButton);
        refreshSetList();
        showSetTab(setTabOn());

        logButton.setButtonText(TRANS("Song history"));
        logButton.setTooltip(TRANS("Every song called, with the date and time - kept on this computer."));
        logButton.onClick = [this] {
            auto f = proc.getSongLogFile();
            if (f.existsAsFile()) f.revealToUser();
            else f.getParentDirectory().revealToUser();
        };
        addAndMakeVisible(logButton);

        // TW196: the request list (everyone sees it; the leader clicks one to put it in the song box)
        requestsLabel.setFont(Font(13.0f, Font::bold));
        requestsLabel.setColour(Label::textColourId, Colour(0xffe8a33d));
        addAndMakeVisible(requestsLabel);
        requestsView.onPick = [this] (const SonobusAudioProcessor::SongRequest & r) { fillFromRequest(r); };
        addAndMakeVisible(requestsView);
        updateRequestsLabel();
        updateLeaderLine();
        startTimer(1000);   // TW252: keep the chart leader line current

        // TW274: More options - the settings at the bottom fold away (closed at first)
        moreButton.setTooltip(TRANS("Chart leader, Not-secure sites, Tablet, Chart pages, Show charts in, Open chart that was called, Song history and Stop showing song"));
        moreButton.onClick = [this] { setMoreOpen(!moreOpen()); };
        stayToggle.setButtonText(TRANS("Stay open"));
        stayToggle.setTooltip(TRANS("Keep this window open after a song is called - empty and ready for the next one. Off: it closes after each call."));
        stayToggle.setToggleState(proc.getSongStayOpen(), dontSendNotification);
        stayToggle.onClick = [this] {
            proc.setSongStayOpen(stayToggle.getToggleState());
            std::cout << "SONGSEARCH Stay open setting: " << (stayToggle.getToggleState() ? "on" : "off") << std::endl;
        };
        addAndMakeVisible(stayToggle);
        addAndMakeVisible(moreButton);
        setMoreOpen(moreOpen());
    }
    // TW274: open or close More options (the window grows or shrinks to fit)
    void setMoreOpen (bool open)
    {
        moreOpen() = open;
        moreButton.setButtonText((open ? String(CharPointer_UTF8("\xe2\x96\xbe  ")) : String(CharPointer_UTF8("\xe2\x96\xb8  "))) + TRANS("More options"));
        for (Component * c : std::initializer_list<Component*> { &leaderLabel, &leaderButton, &sitesLabel, &forgetSitesButton, &ugProLabel, &ugProToggle, &ugListsToggle, &voiceLabel, &voiceFindToggle, &voiceFindStatus, &voiceLangLabel, &voiceLangChoice,
                                                                 &pagesLabel, &pagesChoice, &chartWhereLabel, &chartWhere, &chartScreen, &logButton, &clearButton })   // (TW317: Let charts pop up always shows)
            c->setVisible(open);
        tabletAddress.setVisible(open && proc.getChartTablet());   // TW288
        adbToggle.setVisible(open && proc.getChartTablet());        // TW294
        pairButton.setVisible(open && proc.getChartTablet());
        adbStatus.setVisible(open && proc.getChartTablet() && proc.getTabletCloseUg());
        findTabletButton.setVisible(adbStatus.isVisible());   // TW316
        std::cout << "SONGSEARCH More options " << (open ? "opened" : "closed") << std::endl;
        if (getHeight() != (open ? closedHeight + moreH() : closedHeight)) setSize(480, open ? closedHeight + moreH() : closedHeight);
        else resized();
    }

    void resized() override
    {
        // TW165, top to bottom in the order you use it: the song (title or a link), its details,
        // where its chords come from, then Play for everyone / Just show me
        auto r = getLocalBounds().reduced(10);
        {
            auto trow = r.removeFromTop(22);
            title.setBounds(trow);   // (TW274: Chart leader moved to More options)
        }
        help.setBounds(r.removeFromTop(20));
        r.removeFromTop(4);
        titleEdit.setBounds(r.removeFromTop(40));
        titleClear.place();   // TW221
        titleMic.place();     // TW304
        nameLine.setBounds(r.removeFromTop(20).withTrimmedLeft(4));   // TW278: "Song name: ..." for a pasted link
        // TW274: no link box (a link goes in the title box) and no Key / Tempo / Note boxes
        linkEdit.setBounds(0, 0, 300, 26);
        r.removeFromTop(8);
        {
            listLabel.setBounds(r.removeFromTop(24));   // TW274: on its own line, bigger
            auto lrow = r.removeFromTop(34);
            listChoice.setBounds(lrow.removeFromLeft(270).reduced(0, 1));
            lrow.removeFromLeft(8);
            browseButton.setBounds(lrow.reduced(0, 3));
        }
        {
            // Real Book only: your key (TW274: no gap when it's not Real Book)
            auto krow = r.removeFromTop(keyLabel.isVisible() ? 26 : 0);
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
            previewButton.setBounds(buttons.removeFromLeft(112).reduced(0, 2));
        }
        r.removeFromTop(10);
        // TW274: the bottom: More options, and (when it's open) the settings under it, Chart leader first
        if (moreOpen()) {
            auto opts = r.removeFromBottom(moreH() - 6);
            auto row = [&opts] { auto x = opts.removeFromTop(28); opts.removeFromTop(2); return x; };
            {
                auto lrow = row();
                leaderLabel.setBounds(lrow.removeFromLeft(108));
                leaderButton.setBounds(lrow.removeFromLeft(150).reduced(0, 2));
            }
            {
                auto srow = row();   // TW216
                sitesLabel.setBounds(srow.removeFromLeft(108));
                forgetSitesButton.setBounds(srow.removeFromLeft(220).reduced(0, 2));
            }
            {
                auto urow = row();   // TW286
                ugProLabel.setBounds(urow.removeFromLeft(108));
                ugProToggle.setBounds(urow);
                ugListsToggle.setBounds(row().withTrimmedLeft(108));   // TW296
            }
            {
                auto vrow = row();   // TW304
                voiceLabel.setBounds(vrow.removeFromLeft(108));
                voiceFindToggle.setBounds(vrow);
                auto lrow = row();   // TW318
                voiceLangLabel.setBounds(lrow.removeFromLeft(108));
                voiceLangChoice.setBounds(lrow.removeFromLeft(130).reduced(0, 2));
                voiceFindStatus.setBounds(lrow.withTrimmedLeft(8));
            }
            {
                auto prow = row();   // TW200
                pagesLabel.setBounds(prow.removeFromLeft(108));
                pagesChoice.setBounds(prow.removeFromLeft(300).reduced(0, 2));
            }
            {
                auto crow = row();
                chartWhereLabel.setBounds(crow.removeFromLeft(108));
                chartWhere.setBounds(crow.removeFromLeft(220).reduced(0, 2));
                crow.removeFromLeft(12);
                chartScreen.setBounds(crow.reduced(0, 2));   // TW254
            }
            if (proc.getChartTablet()) {
                tabletAddress.setBounds(row().withTrimmedLeft(108));   // TW288: under "Show charts in"
                auto arow = row();   // TW294
                pairButton.setBounds(arow.removeFromRight(110).reduced(0, 2));
                adbToggle.setBounds(arow);
                if (proc.getTabletCloseUg()) { auto srow = row(); findTabletButton.setBounds(srow.removeFromRight(110).reduced(0, 2)); adbStatus.setBounds(srow.withTrimmedLeft(24)); }
            }
            {
                auto bottom = row();   // Song history, Stop showing song (TW317: Let charts pop up is next to Stay open)
                clearButton.setBounds(bottom.removeFromRight(130).reduced(0, 2));
                bottom.removeFromRight(6);
                logButton.setBounds(bottom.removeFromRight(110).reduced(0, 2));
            }
            r.removeFromBottom(4);
        }
        {
            auto mrow = r.removeFromBottom(28);
            moreButton.setBounds(mrow.removeFromLeft(160).reduced(0, 2));
            mrow.removeFromLeft(12);
            stayToggle.setBounds(mrow.removeFromLeft(120));   // TW307
            mrow.removeFromLeft(8);
            autoToggle.setBounds(mrow.reduced(0, 2));   // TW317 / TW320: Charts pop up from
        }
        r.removeFromBottom(8);
        requestsLabel.setBounds(r.removeFromTop(18));   // TW196
        requestsView.setBounds(r.removeFromTop(104).reduced(0, 2));
        r.removeFromTop(6);
        {
            auto tabs = r.removeFromTop(22);   // TW270: Recent picks | Set-list
            recentTab.setBounds(tabs.removeFromLeft(110));
            setTab.setBounds(tabs.removeFromLeft(110));
            tabs.removeFromLeft(10);
            addSetButton.setBounds(tabs.removeFromLeft(150));   // TW282: next to the Set-list tab (was by Just Show Me); TW283: "Add Song to Set-list"
            r.removeFromTop(2);
        }
        {
            auto lrow = r.removeFromTop(18);
            clearListX.setBounds(lrow.removeFromRight(20).withSizeKeepingCentre(18, 18));   // TW235
            lrow.removeFromRight(4);
            recentLabel.setBounds(lrow);
        }
        recentList.setBounds(r.reduced(0, 2));
        setListView.setBounds(r.reduced(0, 2));
    }

    // TW165: Browse this Songlist - opens the list chosen in "Get Charts From" (Lounge Songs and
    // 305Keepers in their own SonobusTW window, so a song picked there is called for everyone)
    void browseList()
    {
        const int list = selectedList();
        std::cout << "SONGSEARCH browse " << SongSearch::listName(list) << std::endl;
        if (list == SongSearch::loungeSongs) { LoungeSongs::open(proc, onCalled, LoungeSongs::lounge); close(); return; }
        if (list == SongSearch::keepers305) { LoungeSongs::open(proc, onCalled, LoungeSongs::keepers); close(); return; }
        if (list == SongSearch::googleDrive) { openDriveFolder(SongSearch::driveFolderUrl(SongSearch::driveFolder().id, SongSearch::driveFolder().key), true); return; }   // TW182: its songs, right here (TW233: save it as a songlist?)
        if (list == SongSearch::webPage && SongSearch::hasChosenPage()) { readPage(SongSearch::chosenPageUrl(), false); return; }   // TW217: its charts, right here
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
    // offerSave (TW231): a pasted folder link - ask to save it as its own songlist (once)
    void openDriveFolder (const String & link, bool offerSave = false)
    {
        const String id = SongSearch::driveFolderId(link), key = SongSearch::driveResourceKey(link);   // TW185: and its key
        if (id.isEmpty() || readingDrive) return;
        readingDrive = true;
        std::cout << "DRIVE reading folder " << id << (key.isNotEmpty() ? " (with its resource key)" : "") << std::endl;
        setStatus(TRANS("Reading the Google Drive folder..."));
        SafePointer<SongPanel> safeThis(this);
        Thread::launch([safeThis, id, key, offerSave] {
            const auto d = SongSearch::driveListing(id, key);
            MessageManager::callAsync([safeThis, id, key, d, offerSave] { if (safeThis) safeThis->driveFolderRead(id, key, d, offerSave); });
        });
    }
    // TW231/233: ask (once each time SonobusTW is open) to save a Google Drive folder as its own songlist,
    // with the charts in the folders inside it (TW232). d: the folder, if already read.
    void offerSaveDrive (const String & id, const String & key, const SongSearch::DriveListing * d = nullptr)
    {
        const String url = SongSearch::driveFolderUrl(id, key);
        for (auto & pg : SongSearch::savedPages()) if (SongSearch::driveFolderId(pg.url) == id) return;   // saved already
        if (id.isEmpty() || pagesAsked().contains(url)) return;
        pagesAsked().add(url);
        SafePointer<SongPanel> safeThis(this);
        SonobusAudioProcessor * pp = &proc;
        auto ask = [safeThis, pp, url] (const SongSearch::DriveListing & all, bool inside) {
            if (all.files.isEmpty()) return;
            SongSearch::PageListing l;
            l.ok = true;
            l.name = all.name.isNotEmpty() ? all.name : TRANS("Google Drive folder");
            l.files = all.files;
            l.insideFolders = inside;
            askSavePage(*pp, safeThis, url, l);
        };
        if (d != nullptr && d->folders.isEmpty()) { const auto copy = *d; MessageManager::callAsync([ask, copy] { ask(copy, false); }); return; }
        std::cout << "DRIVE reading folder " << id << " and the folders inside it (to offer it as a songlist)" << std::endl;
        Thread::launch([safeThis, ask, id, key] {
            const auto all = SongSearch::driveListingWithInside(id, key);
            MessageManager::callAsync([safeThis, ask, all] {
                std::cout << "DRIVE with the folders inside: " << all.files.size() << " charts" << std::endl;
                ask(all, true);
            });
        });
    }
    void driveFolderRead (const String & id, const String & key, const SongSearch::DriveListing & d, bool offerSave = false)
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
        if (offerSave && (d.files.size() >= 1 || d.folders.size() >= 1))   // TW231: save this folder as its own line in "Get Charts From"?
            offerSaveDrive(id, key, &d);
        matchList = SongSearch::googleDrive;
        matchCard = {};
        matchCard.key = keyEdit.getText().trim();
        matchCard.tempo = tempoEdit.getText().trim();
        matchCard.notes = notesEdit.getText().trim();
        onlyFinding = false;
        showingMatches = true;
        showFoundSongs();
        setStatus(TRANS("Google Drive: ") + SongSearch::driveFolder().name + " - " + String(d.files.size()) + TRANS(" songs. Click one to call it for everyone:"));
        recentList.updateContent(); updateClearListX();
        recentList.repaint();
    }
    // ---- TW217: web pages saved as songlists ----
    void loadSavedPages()
    {
        addedLists().clear();   // TW315
        addedLists().addTokens(proc.getSongAddedLists(), ",", {}); addedLists().removeEmptyStrings();
        std::cout << "SONGLIST added back by link: " << (addedLists().isEmpty() ? String("none") : addedLists().joinIntoString(",")) << std::endl;
        auto & pages = SongSearch::savedPages();
        pages.clear();
        StringArray lines; lines.addLines(proc.getSongWebLists()); lines.removeEmptyStrings();
        for (auto & l : lines)
            if (l.contains("|")) pages.add({ l.upToFirstOccurrenceOf("|", false, false), l.fromFirstOccurrenceOf("|", false, false) });
        SongSearch::chosenPage() = jlimit(0, jmax(0, pages.size() - 1), proc.getSongWebListChosen());
        std::cout << "SONGLIST saved web pages: " << pages.size() << std::endl;
    }
    void savePages() { storePages(proc); }
    static void storePages (SonobusAudioProcessor & p)
    {
        StringArray lines;
        for (auto & pg : SongSearch::savedPages()) lines.add(pg.name.replaceCharacter('|', '/') + "|" + pg.url);
        p.setSongWebLists(lines.joinIntoString("\n"));
        p.setSongWebListChosen(SongSearch::chosenPage());
        if (auto & f = SongSearch::saveSettingsNow()) f();   // kept even if SonobusTW doesn't quit normally
    }
    void fillListChoice()
    {
        const int was = listChoice.getSelectedId();
        listChoice.clear(dontSendNotification);
        for (int l = 0; l < SongSearch::webPage; ++l) {
            if (listHidden(l)) continue;   // TW314
            String name = SongSearch::listName(l);
            if (!listAllowed(l) && l != SongSearch::googleDrive) name << (l == SongSearch::keepers305 ? TRANS(" (only with John M in the room)") : TRANS(" (only in the Lounge)"));
            listChoice.addItem(name, l + 1);
            listChoice.setItemEnabled(l + 1, listAllowed(l));
        }
        const auto & pages = SongSearch::savedPages();
        for (int i = 0; i < pages.size(); ++i) listChoice.addItem(pages.getReference(i).name, firstPageId + i);
        listChoice.addItem(TRANS("Add New Songlist"), customId);   // TW218: always the last line
        if (was != 0 && was != customId) listChoice.setSelectedId(was, dontSendNotification);
    }
    static StringArray & pagesAsked() { static StringArray a; return a; }   // links already asked about (this session)
    void checkPastedPage()
    {
        const String link = SonobusAudioProcessor::SongCard::cleanLink(linkEdit.getText().trim());
        if (!link.startsWithIgnoreCase("http") || link.containsChar(' ')) return;
        if (link.upToFirstOccurrenceOf("?", false, false).endsWithIgnoreCase(".pdf")) return;   // a chart itself
        if (pagesAsked().contains(link)) return;
        for (auto & p : SongSearch::savedPages()) if (p.url == link) return;
        SafePointer<SongPanel> safeThis(this);
        if (const int special = specialListFor(link); special >= 0) {   // TW315: Lounge Songs / 305Keepers / NJAMP: save it?
            Timer::callAfterDelay(700, [safeThis, link, special] {
                if (safeThis && SonobusAudioProcessor::SongCard::cleanLink(safeThis->linkEdit.getText().trim()) == link) safeThis->askAddList(special);
            });
            return;
        }
        Timer::callAfterDelay(700, [safeThis, link] {   // (once the pasting/typing has stopped)
            if (safeThis && SonobusAudioProcessor::SongCard::cleanLink(safeThis->linkEdit.getText().trim()) == link && !pagesAsked().contains(link)) {
                pagesAsked().add(link);
                safeThis->readPage(link, true);
            }
        });
    }
    // reads a web page's chart PDFs: ask = it was just pasted (offer to save it if it has several charts);
    // otherwise it's a saved songlist: show its charts here, click one to call it for everyone
    void readPage (const String & url, bool ask)
    {
        std::cout << "SONGLIST reading web page " << url << std::endl;
        if (!ask) setStatus(TRANS("Reading the songlist page..."));
        SafePointer<SongPanel> safeThis(this);
        SonobusAudioProcessor * pp = &proc;
        Thread::launch([safeThis, pp, url, ask] {
            const auto l = SongSearch::pageListing(url);
            MessageManager::callAsync([safeThis, pp, url, ask, l] {
                if (safeThis) safeThis->pageRead(url, ask, l);
                else if (ask && l.ok && (l.files.size() >= 2 || l.searchSite)) askSavePage(*pp, nullptr, url, l);   // TW220: the song was called meanwhile (this window closed): ask anyway
            });
        });
    }
    void pageRead (const String & url, bool ask, const SongSearch::PageListing & l)
    {
        std::cout << "SONGLIST web page \"" << l.name << "\": " << (l.ok ? String(l.files.size()) + (l.songPages ? " song pages" : " charts") : String("couldn't read it")) << std::endl;
        if (!ask) {
            if (l.searchSite) { LoungeSongs::openInBrowser(url); return; }   // TW236: too big to list here: open the site
            if (!l.ok || l.files.isEmpty()) { setStatus(TRANS("Couldn't read the charts on that songlist page.")); return; }
            showPageSongs(l);
            return;
        }
        if (!l.ok || (l.files.size() < 2 && !l.searchSite)) return;   // not a page of charts: nothing to ask
        askSavePage(proc, this, url, l);
    }
    // TW219: a page link was called (maybe before the question came up): ask now - this window
    // may be gone by the time the page is read, so the question doesn't need it
    static void checkCalledPage (SonobusAudioProcessor & p, SafePointer<SongPanel> panel, const String & rawLink)
    {
        const String link = SonobusAudioProcessor::SongCard::cleanLink(rawLink.trim());
        if (!link.startsWithIgnoreCase("http") || link.containsChar(' ')) return;
        if (link.upToFirstOccurrenceOf("?", false, false).endsWithIgnoreCase(".pdf")) return;   // a chart itself
        if (SongSearch::driveFolderId(link).isNotEmpty()) return;
        if (pagesAsked().contains(link)) return;
        for (auto & pg : SongSearch::savedPages()) if (pg.url == link) return;
        pagesAsked().add(link);
        std::cout << "SONGLIST reading called web page " << link << std::endl;
        SonobusAudioProcessor * pp = &p;
        Thread::launch([pp, panel, link] {
            const auto l = SongSearch::pageListing(link);
            MessageManager::callAsync([pp, panel, link, l] {
                std::cout << "SONGLIST web page \"" << l.name << "\": " << (l.ok ? String(l.files.size()) + (l.songPages ? " song pages" : " charts") : String("couldn't read it")) << std::endl;
                if (l.ok && (l.files.size() >= 2 || l.searchSite)) askSavePage(*pp, panel, link, l);
            });
        });
    }
    // saves a page as a songlist without this window (TW219)
    static void addPage (SonobusAudioProcessor & p, const String & name, const String & url, const SongSearch::PageListing & l)
    {
        auto & pages = SongSearch::savedPages();
        pages.add({ name.substring(0, 60), url });
        SongSearch::chosenPage() = pages.size() - 1;
        storePages(p);
        {
            auto & c = SongSearch::cacheFor(SongSearch::webPage);
            const ScopedLock sl(c.lock);
            c.items = l.files;
            c.at = Time::getMillisecondCounterHiRes();
            c.of = url;
        }
        p.setSongSearchList(SongSearch::webPage);
        std::cout << "SONGLIST saved \"" << name << "\" (" << l.files.size() << " charts); lists now: " << pages.size() << std::endl;
    }
    static void askSavePage (SonobusAudioProcessor & p, SafePointer<SongPanel> panel, const String & url, const SongSearch::PageListing & l)
    {
        // TW220: "Name this songlist" - always in front (the Chart window opening at the same moment used to cover it)
        auto * aw = new AlertWindow(TRANS("Name this songlist"),
                                    (l.searchSite   // TW236: Chordie
                                         ? TRANS("Chordie has far too many songs to list here (over 100,000), so each song title you type is looked up with Chordie's own search.") + "\n\n"
                                           + TRANS("Give it a name for the \"Get Charts From\" menu.")
                                         : SongSearch::driveFolderId(url).isNotEmpty()   // TW231: a Google Drive folder
                                         ? TRANS("This Google Drive folder has ") + String(l.files.size()) + (l.insideFolders ? TRANS(" charts in it (including the folders inside it).") : TRANS(" charts in it.")) + "\n\n"
                                           + TRANS("Give this folder a name for the \"Get Charts From\" menu. Then type a song title and its chart is found in this folder.")
                                         : TRANS("This page has ") + String(l.files.size()) + (l.songPages ? TRANS(" songs on it (each song's chart is on its own page).") : TRANS(" charts (PDFs or pictures) on it.")) + "\n\n"
                                           + TRANS("Give this page of charts a name for the \"Get Charts From\" menu. Then type a song title and its chart is found on this page."))
                                    + "\n\n" + TRANS("Name:"),
                                    MessageBoxIconType::QuestionIcon, panel.getComponent());
        aw->addTextEditor("name", l.name);
        aw->addButton(TRANS("Save"), 1, KeyPress(KeyPress::returnKey));
        aw->addButton(TRANS("Don't save"), 0, KeyPress(KeyPress::escapeKey));
        aw->setAlwaysOnTop(true);
        Component::SafePointer<AlertWindow> safeAw(aw);
        SonobusAudioProcessor * pp = &p;
        auto answered = [panel, pp, safeAw, url, l] (int result) {
            const String name = safeAw != nullptr ? safeAw->getTextEditorContents("name").trim() : l.name;
            std::cout << "SONGLIST save \"" << name << "\"? " << (result == 1 ? "yes" : "no") << std::endl;
            if (result != 1) return;
            if (panel) panel->savePage(name.isNotEmpty() ? name : l.name, url, l);
            else addPage(*pp, name.isNotEmpty() ? name : l.name, url, l);
        };
        aw->enterModalState(true, ModalCallbackFunction::create([answered] (int r) { answered(r); }), true);
        aw->toFront(true);
        if (auto * te = aw->getTextEditor("name")) { te->grabKeyboardFocus(); te->selectAll(); }   // just start typing to rename it
        std::cout << "SONGLIST naming window shown" << (panel ? "" : " (Call a Song window closed)") << ", always in front: " << (aw->isAlwaysOnTop() ? "yes" : "no") << std::endl;
        const String test = SystemStats::getEnvironmentVariable("TW_SONGLIST_ANSWER", {});   // test copies: yes / no
        if (test.isNotEmpty()) {
            const String pics = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
            Timer::callAfterDelay(1500, [safeAw, test, pics] {
                if (safeAw == nullptr) return;
                if (pics.isNotEmpty()) {
                    const File f = File(pics).getChildFile("songlist-ask-" + String(Time::getMillisecondCounter() / 1000) + ".png");
                    FileOutputStream out(f);
                    if (out.openedOk()) { PNGImageFormat().writeImageToStream(safeAw->createComponentSnapshot(safeAw->getLocalBounds(), true, 2.0f), out); std::cout << "SONGLIST question picture " << f.getFullPathName() << std::endl; }
                }
                safeAw->exitModalState(test == "yes" ? 1 : 0);
            });
        }
    }
    // TW218: Get Charts From > Custom...: type or paste a link; it goes in the link box at the top,
    // just as if it was pasted there (a chart, a page of charts, or a Google Drive folder)
    void askCustomLink()
    {
        auto * aw = new AlertWindow(TRANS("Add New Songlist"),
                                    TRANS("Paste a link to a chart or a page of charts:"),
                                    MessageBoxIconType::NoIcon, this);
        aw->addTextEditor("link", {});
        if (auto * te = aw->getTextEditor("link")) { te->setTextToShowWhenEmpty("https://...", Colours::grey); te->setSize(jmax(te->getWidth(), 380), te->getHeight()); }
        aw->setAlwaysOnTop(true);   // TW224: (in front of the Call a song window)
        aw->addButton(TRANS("Use this link"), 1, KeyPress(KeyPress::returnKey));
        aw->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));
        SafePointer<SongPanel> safeThis(this);
        Component::SafePointer<AlertWindow> safeAw(aw);
        auto answered = [safeThis, safeAw] (int result) {
            const String link = safeAw != nullptr ? safeAw->getTextEditorContents("link").trim() : String();
            std::cout << "SONGLIST custom link: " << (result == 1 ? (link.isNotEmpty() ? link : String("(empty)")) : String("cancelled")) << std::endl;
            if (result == 1 && link.isNotEmpty() && safeThis && specialListFor(link) >= 0) { safeThis->askAddList(specialListFor(link)); return; }   // TW315
            if (result == 1 && link.isNotEmpty() && safeThis) {
                pagesAsked().removeString(SonobusAudioProcessor::SongCard::cleanLink(link));   // TW222: Add New Songlist always asks
                if (const String fid = SongSearch::driveFolderId(link); fid.isNotEmpty())   // TW231: (a Google Drive folder too)
                    pagesAsked().removeString(SongSearch::driveFolderUrl(fid, SongSearch::driveResourceKey(link)));
                auto & e = safeThis->linkEdit;
                e.setText(link, true);   // same as pasting it in the link box
                e.grabKeyboardFocus();
            }
        };
        aw->enterModalState(true, ModalCallbackFunction::create([answered] (int r) { answered(r); }), true);
        if (auto * te = aw->getTextEditor("link")) te->grabKeyboardFocus();
        const String test = SystemStats::getEnvironmentVariable("TW_CUSTOM_LINK", {});   // test copies: a link, or "cancel"
        if (test.isNotEmpty()) {
            const String pics = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
            Timer::callAfterDelay(1500, [safeAw, test, pics] {
                if (safeAw == nullptr) return;
                if (test != "cancel") safeAw->getTextEditor("link")->setText(test);
                if (pics.isNotEmpty()) {
                    const File f = File(pics).getChildFile("custom-" + String(Time::getMillisecondCounter() / 1000) + ".png");
                    FileOutputStream out(f);
                    if (out.openedOk()) { PNGImageFormat().writeImageToStream(safeAw->createComponentSnapshot(safeAw->getLocalBounds(), true, 2.0f), out); std::cout << "SONGLIST custom picture " << f.getFullPathName() << std::endl; }
                }
                safeAw->exitModalState(test == "cancel" ? 0 : 1);
            });
        }
    }
    void twTestCustom() { listChoice.onCustom(); }   // test copies: as if Custom... was clicked
    void savePage (const String & name, const String & url, const SongSearch::PageListing & l)
    {
        addPage(proc, name, url, l);
        fillListChoice();
        listChoice.setSelectedId(idForList(SongSearch::webPage), dontSendNotification);
        updateJazzControls();
        linkEdit.clear();
        if (l.searchSite) { setStatus(name + TRANS(" saved. Type a song title and it's looked up on ") + l.name + "."); return; }   // TW236
        showPageSongs(l);
    }
    void showPageSongs (const SongSearch::PageListing & l)
    {
        matches = l.files;
        matchList = SongSearch::webPage;
        matchCard = {};
        matchCard.key = keyEdit.getText().trim();
        matchCard.tempo = tempoEdit.getText().trim();
        matchCard.notes = notesEdit.getText().trim();
        onlyFinding = false;
        showingMatches = true;
        showFoundSongs();
        setStatus(SongSearch::listName(SongSearch::webPage) + " - " + String(l.files.size()) + TRANS(" songs. Click one to call it for everyone:"));
        recentList.updateContent(); updateClearListX();
        recentList.repaint();
    }
    void removePage (int index)   // TW217: the x on a saved songlist
    {
        auto & pages = SongSearch::savedPages();
        if (!isPositiveAndBelow(index, pages.size())) return;
        const String name = pages.getReference(index).name;
        pagesAsked().removeString(pages.getReference(index).url);   // TW222: adding it again asks again
        const bool wasChosen = listChoice.getSelectedId() == firstPageId + index;
        pages.remove(index);
        if (SongSearch::chosenPage() > index || SongSearch::chosenPage() >= pages.size()) SongSearch::chosenPage() = jmax(0, SongSearch::chosenPage() - 1);
        const int keep = wasChosen ? 0 : listChoice.getSelectedId() > firstPageId + index ? listChoice.getSelectedId() - 1 : listChoice.getSelectedId();
        savePages();
        fillListChoice();
        std::cout << "SONGLIST removed \"" << name << "\"; lists now: " << pages.size() << std::endl;
        if (wasChosen) {   // it was in use: back to Ultimate Guitar
            listChoice.setSelectedId(SongSearch::ultimateGuitar + 1, sendNotification);
            if (showingMatches && matchList == SongSearch::webPage) { showingMatches = false; recentList.updateContent(); updateClearListX(); recentList.repaint(); }
        }
        else if (keep != 0) listChoice.setSelectedId(keep, dontSendNotification);
        if (keep >= firstPageId) SongSearch::chosenPage() = keep - firstPageId;
        setStatus(TRANS("Removed the songlist \"") + name + "\".");
    }
    void twTestRemoveList (int index) { if (listChoice.onRemove) listChoice.onRemove(firstPageId + index); }   // test copies
    void twTestListPopup (const String & pngPath)   // test copies: open the menu and take its picture
    {
        listChoice.showPopup();
        Timer::callAfterDelay(800, [pngPath] {
            auto & d = Desktop::getInstance();
            for (int i = d.getNumComponents(); --i >= 0;)
                if (auto * c = d.getComponent(i))
                    if (c->getName().isEmpty() || c->getName() == "menu") {
                        const File f(pngPath);
                        FileOutputStream out(f);
                        if (out.openedOk()) { PNGImageFormat().writeImageToStream(c->createComponentSnapshot(c->getLocalBounds(), true, 2.0f), out); std::cout << "SONGLIST menu picture " << pngPath << std::endl; }
                        break;
                    }
            PopupMenu::dismissAllActiveMenus();
        });
    }
    String twTestListMenu() const   // test copies: what "Get Charts From" offers
    {
        StringArray items;
        for (int i = 0; i < listChoice.getNumItems(); ++i) items.add(listChoice.getItemText(i) + (listChoice.getItemId(i) == listChoice.getSelectedId() ? " [chosen]" : ""));
        return items.joinIntoString(" / ");
    }

    void twTestForgetSites() { forgetSitesButton.triggerClick(); }   // test copies (TW216)
    void visibilityChanged() override { if (isVisible()) updateForgetSites(); }   // TW216: the count is current when the window shows
    void updateForgetSites()
    {
        const int n = ChartView::rememberedSites();
        forgetSitesButton.setButtonText(n == 0 ? TRANS("No remembered websites") : TRANS("Forget remembered websites") + " (" + String(n) + ")");
        forgetSitesButton.setEnabled(n > 0);
    }
    // TW229 test copies: as if a song was showing (title + link filled in), then something pasted at the end of a box
    void twTestPasteAfter (bool intoLink, const String & text)
    {
        prefillTitle = "Themes"; prefillLink = "https://openjazzbook.com/themes";
        titleEdit.setText(prefillTitle, false); linkEdit.setText(prefillLink, false); lastLinkText = prefillLink;
        auto & e = intoLink ? linkEdit : titleEdit;
        e.moveCaretToEnd();
        e.insertTextAtCaret(text);
        SafePointer<SongPanel> safeThis(this);
        Timer::callAfterDelay(400, [safeThis] { if (safeThis) std::cout << "SONGSEARCH after pasting: title \"" << safeThis->titleEdit.getText() << "\", link \"" << safeThis->linkEdit.getText() << "\"" << std::endl; });
    }
    void twTestShowMe (const String & t, const String & url) { titleEdit.setText(t, false); linkEdit.setText(url, false); go(false); }   // TW228 test copies: Just show me
    void twTestTitleLink (const String & t, const String & url) { titleEdit.setText(t, false); linkEdit.setText(url, false); callNow(); }   // TW227 test copies: a title and a link, then Play for everyone
    void twTestLink (const String & url) { titleEdit.clear(); linkEdit.setText(url, false); callNow(); }
    // test copies (TW220): as if this window closed when the song was called (as it does for you)
    void twTestLinkClosed (const String & url) { twWindowGone = true; twTestLink(url); twWindowGone = false; }
    bool twWindowGone = false;   // test copies: call a pasted link for everyone
    void twTestClear (bool link)   // test copies (TW221): fill both boxes, take a picture, click a box's x
    {
        titleEdit.setText("Autumn Leaves", false);
        linkEdit.setText("https://example.com/charts/autumn-leaves.pdf", false);
        repaint();
        const String pics = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
        if (pics.isNotEmpty()) {
            const File f = File(pics).getChildFile(String("boxes-") + (link ? "link" : "title") + ".png");
            FileOutputStream out(f);
            if (out.openedOk()) { PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds().removeFromTop(140), true, 2.0f), out); std::cout << "SONGSEARCH boxes picture " << f.getFullPathName() << std::endl; }
        }
        std::cout << "SONGSEARCH before x: title \"" << titleEdit.getText() << "\", link \"" << linkEdit.getText() << "\"" << std::endl;
        (link ? linkClear : titleClear).click();
        std::cout << "SONGSEARCH after " << (link ? "link" : "title") << " x: title \"" << titleEdit.getText() << "\", link \"" << linkEdit.getText() << "\"" << std::endl;
    }
    void twTestPaste (const String & text) { titleEdit.setText(text, true); }
    // TW304: a song name said after "find": into the box, as if typed (the search runs)
    void sayTitle (const String & song) { lastVoiceMs() = Time::getMillisecondCounter(); linkEdit.clear(); lastLinkText.clear(); prefillLink.clear(); titleEdit.setText(song, true); titleEdit.moveCaretToEnd(); startEarlySearch(); }

    // TW318: a title heard by voice is looked up straight away, so "view" has the answer ready (or nearly)
    struct Early { String key; bool ready = false; SongSearch::Result r; std::function<void (const SongSearch::Result &)> waiting; };
    std::shared_ptr<Early> early;
    static String earlyKey (int list, const String & t) { return String(list) + "|" + t.trim().toLowerCase(); }
    void startEarlySearch()
    {
        early.reset();
        const String t = typedTitle();
        const int list = selectedList();
        if (t.isEmpty() || linkEdit.getText().trim().isNotEmpty() || randomPick() || !listAllowed(list) || list == SongSearch::webPage) return;
        auto e = std::make_shared<Early>();
        e->key = earlyKey(list, t);
        early = e;
        std::cout << "SONGSEARCH voice: looking up \"" << t << "\" early (before \"view\")" << std::endl;
        SongSearch::find(list, t, [e] (const SongSearch::Result & r) {
            e->ready = true; e->r = r;
            if (auto w = e->waiting) { e->waiting = nullptr; w(r); }
        }, historyMatches());
    }
    // the search for the green button: the early one if it's for the same song and list, else a new one
    void findMaybeEarly (int list, const String & title, std::function<void (const SongSearch::Result &)> cb)
    {
        if (early != nullptr && early->key == earlyKey(list, title)) {
            auto e = early;
            early.reset();
            std::cout << "SONGSEARCH using the early lookup (" << (e->ready ? "already there" : "still coming") << ")" << std::endl;
            if (e->ready) MessageManager::callAsync([cb, r = e->r] { cb(r); });
            else e->waiting = cb;
            return;
        }
        early.reset();
        SongSearch::find(list, title, cb, historyMatches());
    }
    // TW311: when you last used your voice here ("find ..." or "view"): a "Which one?" list soon after listens for "third choice"
    static uint32 & lastVoiceMs() { static uint32 t = 0; return t; }
    static bool voiceRecently() { return lastVoiceMs() != 0 && Time::getMillisecondCounter() - lastVoiceMs() < 90000; }
    // TW311: "third choice" said: the 3rd song in the list, as if you clicked it
    void sayChoice (int n)
    {
        if (! showingMatches || ! isPositiveAndBelow(n - 1, matches.size())) { std::cout << "SONGSEARCH voice: choice " << n << " - no such song in the list" << std::endl; return; }
        std::cout << "SONGSEARCH voice: choice " << n << " - \"" << matches.getReference(n - 1).title << "\"" << std::endl;
        PopupMenu::dismissAllActiveMenus();
        twTestPickMatch(n - 1);
    }
    // TW305: "view" said: as if you pressed the green button (to everyone, or just you if someone else is chart leader)
    void sayView()
    {
        const bool testing = (SystemStats::getEnvironmentVariable("TW_VOICE_TEST_FILE", {}).isNotEmpty() || SystemStats::getEnvironmentVariable("TW_VOICE_FIND_FILE", {}).isNotEmpty())
                             && SystemStats::getEnvironmentVariable("TW_VOICE_PRESS", {}).isEmpty();   // (TW318 test copies: TW_VOICE_PRESS=1 really presses it)
        lastVoiceMs() = Time::getMillisecondCounter();   // TW311
        std::cout << "SONGSEARCH voice: \"view\" - pressing " << findButton.getButtonText() << " for \"" << titleEdit.getText() << "\"" << (testing ? " (test copy: not really pressed)" : "") << std::endl;
        if (! testing) go(true);
    }
    void twTestMore (bool open) { setMoreOpen(open); }   // TW307 test copies
    static bool & startEmpty() { static bool b = false; return b; }   // TW307
    bool twTestStayShown() const { return stayToggle.isVisible() && stayToggle.getToggleState(); }
    static void twTestVoiceUsed() { lastVoiceMs() = Time::getMillisecondCounter(); }   // TW311 test copies
    void twTestVoice() { titleMic.click(); }   // TW304 test copies: as if you clicked the microphone
    String twTestBox() const { return titleEdit.getText(); }
    String twTestStatus() const { return recentLabel.getText(); }
    // TW278 test copies: paste in the title box, then (3 s later) show the box and the name line and call it for everyone
    // TW301 test copies: drop a file, then (2 s later) call it for everyone (or show it just to you)
    void twTestDrop (const String & path, bool everyone)
    {
        dropChartFile(File(path));
        Component::SafePointer<SongPanel> safeThis(this);
        Timer::callAfterDelay(2000, [safeThis, everyone] {
            if (!safeThis) return;
            std::cout << "SONGSEARCH box: \"" << safeThis->titleEdit.getText() << "\" / " << safeThis->nameLine.getText() << std::endl;
            safeThis->go(everyone);
        });
    }
    void twTestPasteCall (const String & text)
    {
        titleEdit.setText(text, true);
        Component::SafePointer<SongPanel> safeThis(this);
        Timer::callAfterDelay(3000, [safeThis] {
            if (!safeThis) return;
            std::cout << "SONGSEARCH box: \"" << safeThis->titleEdit.getText() << "\" / " << safeThis->nameLine.getText() << std::endl;
            safeThis->callNow();
            Timer::callAfterDelay(500, [safeThis] { if (safeThis) std::cout << "SONGSEARCH called: \"" << safeThis->proc.getNowPlaying().title << "\" " << safeThis->proc.getNowPlaying().link << std::endl; });
        });
    }   // test copies: as if pasted in the title box
    void twTestChooseList (int list) { listChoice.setSelectedId(idForList(list), sendNotification); }   // test copies
    void twTestBrowse (int list) { listChoice.setSelectedId(idForList(list), sendNotification); browseButton.triggerClick(); }   // test copies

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
    // TW322: "Announce only" - your call goes to the chat and everyone's song card, but your own chart doesn't open
    // (until SonobusTW closes; Open Chart on the card opens it)
    static bool & announceOnly() { return ChartView::announceOnly(); }
    static bool openMyChart (const String & what)
    {
        if (! announceOnly()) return true;
        std::cout << "SONGSEARCH announce only: your chart not opened (\"" << what << "\")" << std::endl;
        return false;
    }

    void showPlayMenu()
    {
        const bool canRandom = SongSearch::canPickRandom(selectedList());
        PopupMenu m;
        m.addItem(1, canRandom ? TRANS("Random pick") : TRANS("Random pick (only with Sonobus Lounge Songs)"),
                  canRandom, randomPick() && canRandom);
        m.addItem(2, TRANS("Announce only (don't open the chart for me)"), true, announceOnly());   // TW322
        SafePointer<SongPanel> safeThis(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&playArrow).withMinimumWidth(200),
                        [safeThis] (int r) {
                            if (safeThis == nullptr || (r != 1 && r != 2)) return;
                            if (r == 1) randomPick() = !randomPick();
                            if (r == 2) {
                                announceOnly() = !announceOnly();
                                std::cout << "SONGSEARCH announce only: " << (announceOnly() ? "on" : "off") << std::endl;
                                safeThis->setStatus(announceOnly() ? TRANS("Announce only: your calls go to the chat and the song card, but the chart doesn't open for you (Open Chart on the card opens it).")
                                                                   : TRANS("Your calls open the chart for you again."));
                            }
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
        const String t = typedTitle();   // TW278
        const int list = selectedList();
        const bool link = linkEdit.getText().trim().isNotEmpty() && !linkIsAnotherSongs(t);   // TW262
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
        if (link && !listHidden(SongSearch::googleDrive) && SongSearch::driveFolderId(linkEdit.getText()).isNotEmpty()) { openDriveFolder(linkEdit.getText(), true); return; }
        if (everyone) { callNow(); return; }
        if (dropActive()) {   // TW301: a dropped chart, just for you
            std::cout << "SONGSEARCH showing the dropped chart (just to you) \"" << t << "\"" << std::endl;
            ChartView::open(TwCharts::store().viewerUrl(dropId, t), t);
            return;
        }
        // just you: a pasted link opens; a title is looked up and its chart shown to you
        if (link) {
            const String clean = SonobusAudioProcessor::SongCard::cleanLink(linkEdit.getText().trim());
            if (clean.isEmpty()) { linkNotComplete(); return; }   // TW228: never hand an unreadable link on
            // TW228: a title + a songlist page: the song is looked up there and shown just to you
            if (t.isNotEmpty() && !nameFromLink() && looksLikeSongPage(clean)) {   // (TW278: not a name found from the link)
                SonobusAudioProcessor::SongCard c;
                c.title = t;
                onlyFinding = true;
                lookUpOnPage(c, clean);
                return;
            }
            std::cout << "SONGSEARCH showing the link (just to you) " << clean << std::endl;
            ChartView::open(clean, t);   // TW228: where your charts show (the Chart window, or your web browser)
            return;
        }
        findOnly(list, t);
    }
    // TW301: the dropped chart goes with what's in the title box (if you've only edited its name)
    bool dropActive() const { return dropId.isNotEmpty() && titleEdit.getText() == dropTitle && TwCharts::store().has(dropId); }
    void clearDrop() { dropId.clear(); dropType.clear(); dropFile.clear(); dropTitle.clear(); }
public:
    bool isInterestedInFileDrag (const StringArray & files) override
    {
        for (auto & f : files) if (TwCharts::isChartFile(File(f))) return true;
        return false;
    }
    void fileDragEnter (const StringArray &, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const StringArray &) override { dropHover = false; repaint(); }
    void filesDropped (const StringArray & files, int, int) override
    {
        dropHover = false; repaint();
        for (auto & path : files) {
            const File f(path);
            if (! TwCharts::isChartFile(f)) continue;
            dropChartFile(f);
            return;
        }
    }
    void dropChartFile (const File & f)
    {
        String error, name;
        const String id = TwCharts::store().addFile(f, error, name);
        if (id.isEmpty()) { setStatus(error); std::cout << "SONGSEARCH dropped file refused: " << error << std::endl; return; }
        dropId = id; dropType = TwCharts::store().typeOf(id); dropFile = f.getFileName();
        linkEdit.clear(); lastLinkText.clear(); lastTitleHadLink = false; foundName.clear(); foundNameLink.clear();
        prefillTitle.clear(); prefillLink.clear();
        titleEdit.setText(name, false);
        dropTitle = titleEdit.getText();
        keyEdit.clear(); tempoEdit.clear(); notesEdit.clear();
        updateNameLine();
        titleClear.repaint();
        setStatus(TRANS("Chart ready - press Just show me or View/Send Chart to Everyone (others can view it, not save it)."));
        titleEdit.grabKeyboardFocus();
        titleEdit.moveCaretToEnd();
        std::cout << "SONGSEARCH chart dropped: \"" << name << "\" from " << f.getFileName() << std::endl;
    }
    void paintOverChildren (Graphics & g) override
    {
        if (! dropHover) return;
        auto r = getLocalBounds().toFloat().reduced(6.0f);
        g.setColour(Colour(0xffe8a33d).withAlpha(0.18f));
        g.fillRoundedRectangle(r, 10.0f);
        g.setColour(Colour(0xffe8a33d));
        g.drawRoundedRectangle(r, 10.0f, 3.0f);
        g.setFont(Font(22.0f, Font::bold));
        g.drawText(TRANS("Drop a PDF or picture chart here"), r.toNearestInt(), Justification::centred);
    }
private:
    // TW278: the song's name: what's typed in the title box, or - when a link is in it - what's typed
    // before the link, else the name found from the link
    String typedTitle() const
    {
        const String tt = titleEdit.getText();
        const auto at = linkStarts(tt);
        if (at.isEmpty()) return tt.trim();
        const String rest = tt.substring(0, at.getFirst()).trim();
        return rest.isNotEmpty() ? rest : foundName;
    }
    // TW278: a link in the title box with nothing typed before it (its name, if any, came from the link)
    bool nameFromLink() const
    {
        const String tt = titleEdit.getText();
        const auto at = linkStarts(tt);
        return !at.isEmpty() && tt.substring(0, at.getFirst()).trim().isEmpty();
    }
    void updateNameLine()
    {
        if (dropActive()) {   // TW301
            nameLine.setText(TRANS("Chart from this computer:") + " " + dropFile + "  " + TRANS("(others can view it, not save it)"), dontSendNotification);
            return;
        }
        if (!lastTitleHadLink) { nameLine.setText({}, dontSendNotification); return; }
        const String n = typedTitle();
        String line = TRANS("Song name:") + " " + (n.isNotEmpty() ? n : TRANS("(type it before the link)"));
        if (n == TRANS("Google Drive chart") && nameFromLink())   // Google didn't give its name (yet)
            line << "  " << TRANS("(type the real name before the link)");
        nameLine.setText(line, dontSendNotification);
    }
    static String driveFileId (const String & l)
    {
        if (l.containsIgnoreCase("drive.google.com/file/d/") || l.containsIgnoreCase("docs.google.com/file/d/"))
            return l.fromFirstOccurrenceOf("/file/d/", false, true).upToFirstOccurrenceOf("/", false, false).upToFirstOccurrenceOf("?", false, false);
        if (l.containsIgnoreCase("drive.google.com/open?id=") || l.containsIgnoreCase("drive.google.com/uc?"))
            return l.fromFirstOccurrenceOf("id=", false, true).upToFirstOccurrenceOf("&", false, false);
        return {};
    }
    // TW278: the name for a pasted link. A Google Drive file's name comes from Google (its page's title), in the background
    void lookUpName (const String & link)
    {
        foundNameLink = link;
        const String id = driveFileId(link);
        if (id.isEmpty()) { foundName = nameForLink(link); return; }
        foundName = TRANS("Google Drive chart");
        Component::SafePointer<SongPanel> safeThis(this);
        Thread::launch([safeThis, id, link] {
            String page;
            if (auto in = URL("https://drive.google.com/file/d/" + id + "/view")
                              .createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress)
                                                     .withConnectionTimeoutMs(6000)
                                                     .withExtraHeaders("User-Agent: Mozilla/5.0 (Macintosh)")))
                page = in->readString();
            String n = page.fromFirstOccurrenceOf("<title>", false, true).upToFirstOccurrenceOf("</title>", false, true);
            n = n.containsIgnoreCase(" - Google Drive") ? n.upToLastOccurrenceOf(" - Google Drive", false, true) : String();
            n = n.replace("&#39;", "'").replace("&#x27;", "'").replace("&quot;", "\"").replace("&lt;", "<").replace("&gt;", ">").replace("&amp;", "&").trim();
            for (auto ext : { ".pdf", ".png", ".jpg", ".jpeg", ".txt", ".docx", ".doc" })
                if (n.endsWithIgnoreCase(ext)) n = n.dropLastCharacters((int) strlen(ext));
            while (n.contains("  ")) n = n.replace("  ", " ");
            n = n.trim().substring(0, 120);
            MessageManager::callAsync([safeThis, link, n] {
                if (safeThis == nullptr || safeThis->foundNameLink != link) return;
                std::cout << "SONGSEARCH Google Drive file name: \"" << n << "\"" << (n.isEmpty() ? " (not shared to anyone with the link, or no answer)" : "") << std::endl;
                if (n.isNotEmpty()) safeThis->foundName = n;
                safeThis->updateNameLine();
            });
        });
    }
    // TW274: a song's name from its link, for the title box ("" if it has none, or the link is a page of
    // charts or a Google Drive folder - those are looked up, not one song)
    String nameForLink (const String & link) const
    {
        const String clean = SonobusAudioProcessor::SongCard::cleanLink(link);
        if (clean.isEmpty() || SongSearch::driveFolderId(clean).isNotEmpty()) return {};
        // TW278: one song's page on a chord site: its name is in the link ("brandy-chords-4577009" -> "Brandy")
        for (auto site : { "ultimate-guitar.com/tab/", "ultimate-guitar.com/chords/", "chordify.net/chords/", "songsterr.com/a/wsa/",
                           "e-chords.com/chords/", "azchords.com/", "chordu.com/chords-tabs-", "guitaretab.com/" })
            if (clean.containsIgnoreCase(site)) return SonobusAudioProcessor::SongCard::titleFromLink(URL::removeEscapeChars(clean));
        if (!clean.containsIgnoreCase("305keepers.com/pdf.php") && looksLikeSongPage(clean)) return {};
        if (clean.containsIgnoreCase("305keepers.com/pdf.php")) {   // 305Keepers: its file= is the song's name
            const URL u(clean);
            const auto names = u.getParameterNames();
            const auto values = u.getParameterValues();
            for (int i = 0; i < names.size(); ++i)
                if (names[i] == "file") return LoungeSongs::keepersSongName(values[i]);
            return {};
        }
        const String pdf = LoungeSongs::chartFile(clean);   // a Lounge chart or any .pdf: its file's name
        if (pdf.isNotEmpty()) {
            String n = URL::removeEscapeChars(URL::removeEscapeChars(pdf.fromLastOccurrenceOf("/", false, false)));
            if (n.endsWithIgnoreCase(".pdf")) n = n.dropLastCharacters(4);
            while (n.contains("  ")) n = n.replace("  ", " ");
            return n.trim().substring(0, 120);
        }
        return SonobusAudioProcessor::SongCard::titleFromLink(URL::removeEscapeChars(clean));
    }
    // TW229: where each link (http:// or https://) starts in a text
    static Array<int> linkStarts (const String & t)
    {
        Array<int> at;
        const String low = t.toLowerCase();
        for (int i = 0; (i = low.indexOf(i, "http")) >= 0; ++i)
            if (low.substring(i).startsWith("http://") || low.substring(i).startsWith("https://")) at.add(i);
        return at;
    }
    String lastLinkText;   // TW229: the link box before this change
    void textEditorTextChanged (TextEditor & e) override
    {
        // TW229: a link pasted into the link box next to the one already there (the song that was showing):
        // keep just the one you pasted - the two run together otherwise ("...themeshttps://...")
        if (&e == &linkEdit) {
            const String now = linkEdit.getText(), before = lastLinkText;
            lastLinkText = now;
            const auto at = linkStarts(now);
            if (at.size() >= 2) {
                String keep;
                if (before.isNotEmpty() && now.startsWith(before)) keep = now.substring(before.length());
                else if (before.isNotEmpty() && now.endsWith(before)) keep = now.dropLastCharacters(before.length());
                if (linkStarts(keep).size() != 1) keep = now.substring(at.getLast());   // (otherwise: the last one)
                keep = keep.trim().upToFirstOccurrenceOf(" ", false, false);
                std::cout << "SONGSEARCH link box had two links: kept " << keep << std::endl;
                lastLinkText = keep;
                linkEdit.setText(keep, false);
                linkEdit.moveCaretToEnd();
            }
        }
        // TW274: a title typed: the hidden key / tempo / note of the song that was in the box don't go with it
        if (&e == &titleEdit) { keyEdit.clear(); tempoEdit.clear(); notesEdit.clear(); }
        // TW301: renaming the dropped chart keeps it; emptying the box or pasting a link drops it
        if (&e == &titleEdit && dropId.isNotEmpty()) {
            const String tt = titleEdit.getText();
            if (tt.trim().isEmpty() || !linkStarts(tt).isEmpty()) { std::cout << "SONGSEARCH dropped chart let go" << std::endl; clearDrop(); }
            else dropTitle = tt;
            updateNameLine();
        }
        // a different song typed over the one showing: its link isn't this song's (TW140)
        if (&e == &titleEdit) dropOtherSongsLink(typedTitle(), "new title typed");   // TW262: any song's link, not just the one showing
        if (&e == &titleEdit && (showingMatches || pendingNoChart.isNotEmpty())) {
            showingMatches = false;
            pendingNoChart.clear();
            setStatus({});
            recentList.updateContent(); updateClearListX();
            recentList.repaint();
        }
        // a link pasted into the title box: it's the song's link (TW229: also when pasted after a title -
        // the title stays, unless it was just the song that was showing). TW278: the link stays in the box,
        // and the song's name (typed before it, or found from the link) shows on the line under it
        if (&e == &titleEdit) {
            const String tt = titleEdit.getText();
            const auto at = linkStarts(tt);
            if (!at.isEmpty()) {
                const String link = tt.substring(at.getLast()).trim().upToFirstOccurrenceOf(" ", false, false);
                String rest = tt.substring(0, at.getFirst()).trim();
                if (rest.isNotEmpty() && rest == prefillTitle.trim()) {   // the song that was showing: not this one's name
                    titleEdit.setText(tt.substring(at.getFirst()).trim(), false);
                    rest.clear();
                }
                const bool fresh = !lastTitleHadLink || link != linkEdit.getText().trim();
                lastTitleHadLink = true;
                linkEdit.setText(link, false);
                lastLinkText = link;
                if (fresh) lookUpName(link);
                std::cout << "SONGSEARCH link pasted in the title box: link " << link << ", name \"" << typedTitle() << "\"" << std::endl;
                titleEdit.setColour(TextEditor::outlineColourId, Colour(0xffe8a33d).withAlpha(0.7f));
                if (fresh) setStatus(TRANS("Link ready - press Just show me or View/Send Chart to Everyone."));
                titleClear.repaint();
            }
            else if (lastTitleHadLink) {   // the link was deleted from the box
                lastTitleHadLink = false;
                linkEdit.clear(); lastLinkText.clear();
                foundName.clear(); foundNameLink.clear();
            }
            updateNameLine();
        }
        // TW182: a Google Drive folder link: its songs become a song list
        if (&e == &titleEdit || &e == &linkEdit) {
            const String id = SongSearch::driveFolderId(linkEdit.getText());
            if (id.isNotEmpty()) { if (!listHidden(SongSearch::googleDrive)) openDriveFolder(linkEdit.getText(), true); }   // (TW314: not while Google Drive is off the menu)   // TW231: and offer to save it as a songlist
            else checkPastedPage();   // TW217: a web page with several chart PDFs: save it as a songlist?
        }
    }
    void textEditorEscapeKeyPressed (TextEditor &) override { close(); }

    int selectedList() const
    {
        if (listChoice.getSelectedId() >= firstPageId) return SongSearch::webPage;   // TW217
        return jlimit(0, SongSearch::webPage - 1, listChoice.getSelectedId() - 1);
    }
    // TW217: the menu's item for a list (a saved web page: the chosen one)
    int idForList (int list) const { return list == SongSearch::webPage ? firstPageId + SongSearch::chosenPage() : list + 1; }
    static constexpr int firstPageId = 100;
    static constexpr int customId = 99;   // TW218
    int lastListId = 1;
    // TW314: lists taken off the Songlist menu (their code stays, for bringing back): 305Keepers, NJAMP, Google Drive
    // TW315: and Sonobus Lounge Songs; it, 305Keepers and NJAMP come back once their link is typed in Add New Songlist (and saved)
    static bool listHidden (int list)
    {
        if (list == SongSearch::googleDrive) return true;
        if (specialListLink(list).isNotEmpty()) return !listAdded(list);
        return false;
    }
    static StringArray & addedLists() { static StringArray a; return a; }
    static bool listAdded (int list) { return addedLists().contains(String(list)); }
    // TW315: the link that brings back each of these songlists
    static String specialListLink (int list)
    {
        if (list == SongSearch::loungeSongs) return "ricksepulveda.com/sonobus/frankie/loungesongs.html";
        if (list == SongSearch::keepers305) return "305keepers.com";
        if (list == SongSearch::njamp) return "njamp.us";
        return {};
    }
    // which of them a typed link is (with or without https:// or www., any capitals), or -1
    static int specialListFor (const String & typed)
    {
        String t = typed.trim().toLowerCase();
        if (t.startsWith("https://")) t = t.substring(8); else if (t.startsWith("http://")) t = t.substring(7);
        if (t.startsWith("www.")) t = t.substring(4);
        while (t.endsWithChar('/')) t = t.dropLastCharacters(1);
        for (int l : { (int) SongSearch::loungeSongs, (int) SongSearch::keepers305, (int) SongSearch::njamp })
            if (t == specialListLink(l)) return l;
        return -1;
    }
    void storeAddedLists() { proc.setSongAddedLists(addedLists().joinIntoString(",")); if (auto & f = SongSearch::saveSettingsNow()) f(); }
    // TW315: a typed link is one of these songlists: ask to save it (put it back on the menu)
    void askAddList (int list)
    {
        const String name = SongSearch::listName(list);
        linkEdit.clear();
        if (listAdded(list)) {   // already there: just choose it
            listChoice.setSelectedId(idForList(list), sendNotification);
            setStatus(name + TRANS(" is already on the Songlist menu."));
            std::cout << "SONGLIST " << name << " already added: chosen" << std::endl;
            return;
        }
        auto * aw = new AlertWindow(TRANS("Add New Songlist"),
                                    TRANS("That's the link for ") + name + ".\n\n" + TRANS("Save ") + name + TRANS(" as a songlist on the \"Get Charts From\" menu?"),
                                    MessageBoxIconType::QuestionIcon, this);
        aw->addButton(TRANS("Save"), 1, KeyPress(KeyPress::returnKey));
        aw->addButton(TRANS("Don't save"), 0, KeyPress(KeyPress::escapeKey));
        aw->setAlwaysOnTop(true);
        SafePointer<SongPanel> safeThis(this);
        Component::SafePointer<AlertWindow> safeAw(aw);
        aw->enterModalState(true, ModalCallbackFunction::create([safeThis, list, name] (int result) {
            std::cout << "SONGLIST add " << name << "? " << (result == 1 ? "yes" : "no") << std::endl;
            if (result != 1 || safeThis == nullptr) return;
            if (!listAdded(list)) addedLists().add(String(list));
            safeThis->storeAddedLists();
            safeThis->fillListChoice();
            safeThis->listChoice.setSelectedId(safeThis->idForList(list), sendNotification);
            safeThis->setStatus(name + TRANS(" saved as a songlist."));
        }), true);
        aw->toFront(true);
        std::cout << "SONGLIST asked to add " << name << std::endl;
        const String test = SystemStats::getEnvironmentVariable("TW_SONGLIST_ANSWER", {});   // test copies: yes / no
        if (test.isNotEmpty()) {
            const String pics = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
            Timer::callAfterDelay(1500, [safeAw, test, pics] {
                if (safeAw == nullptr) return;
                if (pics.isNotEmpty()) {
                    const File f = File(pics).getChildFile("addlist-ask-" + String(Time::getMillisecondCounter()) + ".png");
                    FileOutputStream out(f);
                    if (out.openedOk()) { PNGImageFormat().writeImageToStream(safeAw->createComponentSnapshot(safeAw->getLocalBounds(), true, 2.0f), out); std::cout << "SONGLIST question picture " << f.getFullPathName() << std::endl; }
                }
                safeAw->exitModalState(test == "yes" ? 1 : 0);
            });
        }
    }
    // TW315: the x on one of them: off the menu again (typing its link brings it back)
    void removeAddedList (int list)
    {
        if (!listAdded(list)) return;
        const bool wasChosen = selectedList() == list && listChoice.getSelectedId() < firstPageId;
        addedLists().removeString(String(list));
        storeAddedLists();
        const int keep = listChoice.getSelectedId();
        fillListChoice();
        if (wasChosen) listChoice.setSelectedId(SongSearch::ultimateGuitar + 1, sendNotification);
        else listChoice.setSelectedId(keep, dontSendNotification);
        std::cout << "SONGLIST removed " << SongSearch::listName(list) << std::endl;
        setStatus(TRANS("Removed the songlist \"") + SongSearch::listName(list) + "\".");
    }
public:
    void twTestPasteLink (const String & link) { linkEdit.setText(link, true); }   // test copies (TW315): as if pasted in the link box
    void twTestRemoveAdded (int list) { if (listChoice.onRemove) listChoice.onRemove(list + 1); }   // test copies
private:
    bool listAllowed (int list) const
    {
        if (listHidden(list)) return false;
        if (list == SongSearch::loungeSongs) return siteAllowed("Sonobus Lounge Songs");
        if (list == SongSearch::keepers305) return siteAllowed("305Keepers");
        if (list == SongSearch::googleDrive) return SongSearch::driveFolder().id.isNotEmpty();   // TW182
        if (list == SongSearch::webPage) return SongSearch::hasChosenPage();   // TW217
        return true;
    }
    // TW252: the chart leader line (under "Call a song") and the Play button's words
    void updateLeaderLine()
    {
        String why;
        const String leader = proc.getChartLeader(&why);
        const bool lead = proc.mySongsGoToAll();
        // TW263: no leader until 2 people choose one; until then anyone's song goes to everyone
        const StringArray leaders = proc.getChartLeaders();   // TW264: up to 3 leaders
        const int howMany = leaders.size();
        StringArray others(leaders); others.removeString(proc.getCurrentUsername());
        const String text = leader.isEmpty() ? TRANS("No chart leader yet: anyone's song goes to everyone. 2 votes choose a leader.")
                          : proc.amChartLeader() ? (howMany > 1 ? TRANS("You're a chart leader (with ") + others.joinIntoString(", ") + TRANS("): everyone sees the song you call.")
                                                                : TRANS("You're the chart leader: everyone sees the song you call."))
                          : howMany > 1 ? TRANS("Chart leaders: ") + leader + TRANS(" (2+ votes each). Songs you pick show only for you.")
                          : leader + TRANS(" is the chart leader (") + why + TRANS("). Songs you pick show only for you.");
        if (help.getText() != text) {
            help.setText(text, dontSendNotification);
            if (lead) help.removeColour(Label::textColourId);
            else help.setColour(Label::textColourId, Colour(0xffe8a33d));
        }
        if (lead != lastLead) { lastLead = lead; updateJazzControls(); }
    }
    void timerCallback() override
    {
        updateLeaderLine(); updateRequestsLabel(); if (++tabletTick % 2 == 0) updateTabletAddress();
        if (proc.getSetListChangeCount() != setListSeen) refreshSetList();   // TW270 (e.g. Next on the main window)
        if (proc.getPopUpChanges() != popUpsSeen) {   // TW317: e.g. off by itself on leaving the room
            popUpsSeen = proc.getPopUpChanges();
            updatePopUpButton();
        }
        if (peersSeen != proc.getNumberRemotePeers()) { peersSeen = proc.getNumberRemotePeers(); updatePopUpButton(); }   // (who's here changed)
    }
    int tabletTick = 0;
    int peersSeen = -1;   // TW320

    // TW320: the button's text: who's ticked (here now), or nobody
    void updatePopUpButton()
    {
        const StringArray on = proc.getSongTrusted(), here = proc.getTrustablePeers();
        StringArray shown;
        for (auto & n : on) if (here.contains(n)) shown.add(n);
        String t = TRANS("Charts pop up from: ");
        if (on.isEmpty()) t << TRANS("nobody");
        else if (shown.isEmpty()) t << TRANS("no one here");
        else t << shown.joinIntoString(", ");
        autoToggle.setButtonText(t + String(CharPointer_UTF8(" \xe2\x96\xbe")));
    }
    // TW320: the list: everyone here (ticked = their charts pop up), then remembered people not here now; Everyone here / Nobody
    static bool & popUpWarned() { static bool b = false; return b; }   // (the warning, once per launch)
    void showPopUpFromMenu()
    {
        const StringArray on = proc.getSongTrusted(), here = proc.getTrustablePeers();
        PopupMenu m;
        m.addSectionHeader(TRANS("Whose charts pop up on your screen?"));
        if (here.isEmpty()) m.addItem(-1, TRANS("(no one else is here)"), false, false);
        for (int i = 0; i < here.size(); ++i) m.addItem(i + 1, here[i], true, on.contains(here[i]));
        StringArray away;
        for (auto & n : on) if (!here.contains(n)) away.add(n);
        if (!away.isEmpty()) {
            m.addSectionHeader(TRANS("Remembered (not here now)"));
            for (int i = 0; i < away.size(); ++i) m.addItem(500 + i, away[i], true, true);
        }
        m.addSeparator();
        m.addItem(900, TRANS("Everyone here"), !here.isEmpty());
        m.addItem(901, TRANS("Nobody"), !on.isEmpty());
        SafePointer<SongPanel> safe(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&autoToggle).withMinimumWidth(240),
                        [safe, here, away] (int r) { if (safe) safe->popUpPicked(r, here, away); });
    }
    void popUpPicked (int r, const StringArray & here, const StringArray & away)
    {
        if (r <= 0) return;
        StringArray on = proc.getSongTrusted();
        StringArray add;
        if (r == 901) on.clear();
        else if (r == 900) add = here;
        else if (r >= 500 && r - 500 < away.size()) on.removeString(away[r - 500]);
        else if (isPositiveAndBelow(r - 1, here.size())) {
            const String n = here[r - 1];
            if (on.contains(n)) on.removeString(n); else add.add(n);
        }
        auto done = [this, on, add] (bool yes) mutable {
            if (yes) on.addArray(add);
            proc.setPopUpFrom(on);
            updatePopUpButton();
        };
        add.removeEmptyStrings();
        for (auto & n : on) add.removeString(n);
        if (add.isEmpty() || popUpWarned()) { done(true); if (r != 900 && r != 901) reopenPopUpMenu(); return; }
        SafePointer<SongPanel> safe(this);
        askChartPopUpFrom(this, add, [safe, done, r] (bool yes) mutable {
            if (!safe) return;
            if (yes) popUpWarned() = true;
            done(yes);
            if (yes && r != 900) safe->reopenPopUpMenu();
        });
    }
    void reopenPopUpMenu() { SafePointer<SongPanel> safe(this); MessageManager::callAsync([safe] { if (safe && safe->isShowing()) safe->showPopUpFromMenu(); }); }   // (tick another)
    int popUpsSeen = 0;   // TW317
    // TW262: kept current (every 2 s), so a new network (e.g. a phone's hotspot) shows its address
    int adbTick = 0;
    void updateTabletAddress()
    {
        if (adbStatus.isVisible()) {   // TW294: the Android tablet's connection, checked every 10 s while it shows
            if (adbTick++ % 5 == 0) TabletAdb::refreshStatus();
            const String st = TabletAdb::status();
            if (st.isNotEmpty() && st != adbStatus.getText()) adbStatus.setText(st, dontSendNotification);
        }
        {   // TW304: what "find" listening is doing
            const String vs = TwVoice::findListening() ? TwVoice::findStatus() : String();
            if (vs != voiceFindStatus.getText()) { voiceFindStatus.setText(vs, dontSendNotification); voiceFindStatus.setTooltip(vs); }
        }
        const auto & sv = TabletChart::server();
        const String t = sv.running() ? TRANS("On the tablet, open: ") + sv.address() : String();
        if (t == tabletAddress.getText()) return;
        tabletAddress.setText(t, dontSendNotification);
        std::cout << "TABLET address shown: " << (t.isEmpty() ? String("(none)") : sv.address()) << std::endl;
    }
    void showLeaderMenu()
    {
        const auto names = proc.getChartLeaderCandidates();
        const auto votes = proc.getChartLeaderVotes();
        const StringArray mine = proc.getChartLeaderVotesMine();   // TW264: up to 3
        const String me = proc.getCurrentUsername();
        const bool full = mine.size() >= SonobusAudioProcessor::maxChartLeaders;
        PopupMenu m;
        m.addSectionHeader(TRANS("Vote for chart leaders - pick up to 3 (2 votes makes a leader)"));
        for (int i = 0; i < names.size(); ++i) {
            int n = 0;
            for (auto & v : votes) if (v.who == names[i]) n = v.voters.size();
            String label = names[i] + (names[i] == me ? TRANS(" (you)") : String());
            if (n > 0) label += "  -  " + String(n) + (n == 1 ? TRANS(" vote") : TRANS(" votes"));
            const bool ticked = mine.contains(names[i]);
            m.addItem(i + 1, label, ticked || !full, ticked);   // (3 picked: untick one to pick another)
        }
        m.addSeparator();
        m.addItem(1000, TRANS("No votes (until 2 people choose a leader, anyone's song goes to everyone)"), !mine.isEmpty(), mine.isEmpty());
        Component::SafePointer<SongPanel> safeThis(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&leaderButton), [safeThis, names] (int result) {
            if (!safeThis || result == 0) return;
            if (result == 1000) safeThis->proc.setChartLeaderVote({});
            else safeThis->proc.toggleChartLeaderVote(names[result - 1]);   // TW264: tick / untick
            Timer::callAfterDelay(600, [safeThis] { if (safeThis) safeThis->updateLeaderLine(); });
        });
    }
public:
    void twTestVote (const String & who) { proc.toggleChartLeaderVote(who); updateLeaderLine(); }
    String twTestLeaderLine() const { return help.getText(); }
private:

    void setStatus (const String & text)
    {
        if (text.isEmpty()) { showRecentLabel(); return; }
        recentLabel.setText(text, dontSendNotification);
        recentLabel.setColour(Label::textColourId, Colour(0xffe8a33d));
    }
    void showRecentLabel()
    {
        if (setTabOn())   // TW270
            recentLabel.setText(setList.isEmpty() ? TRANS("Type a song above and press Add Song to Set-list to line it up.")
                                                  : TRANS("Next (main window) calls the top one. Click a song to fill it in."), dontSendNotification);
        else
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
        if (keyLabel.isVisible() != jazz) { keyLabel.setVisible(jazz); resized(); }   // TW274: (its row only takes room with Real Book)
        const int list = selectedList();
        // TW170: Random pick (only with a list that can be downloaded whole)
        const bool random = randomPick() && SongSearch::canPickRandom(list);
        // TW252: not the chart leader: the song is only for you (TW263: no leader yet: for everyone)
        const bool lead = proc.mySongsGoToAll();
        findButton.setButtonText(String(CharPointer_UTF8("\xe2\x96\xb6 ")) + (random ? (lead ? TRANS("Random song for everyone") : TRANS("Random song (just me)"))
                                                                                     : (lead ? (announceOnly() ? TRANS("Announce to Everyone") : TRANS("View/Send Chart to Everyone"))   // (TW322)
                                                                                             : TRANS("View Chart (just me)"))));
        playArrow.setTooltip(randomPick() && !random ? TRANS("Random pick is on, but only works with Sonobus Lounge Songs")
                                                     : TRANS("More: Random pick, Announce only"));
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
        prefillTitle = s.title; prefillLink = s.link;   // TW262: this link is this song's
        titleEdit.grabKeyboardFocus();
        titleEdit.moveCaretToEnd();
    }

    void callNow()
    {
        SonobusAudioProcessor::SongCard c;
        c.title = typedTitle();   // TW278
        // a different song typed over the one showing: its link isn't this song's (TW140)
        dropOtherSongsLink(c.title, "calling");   // TW262
        c.link = linkEdit.getText().trim();
        if (linkEdit.getText().trim().isNotEmpty() && SonobusAudioProcessor::SongCard::cleanLink(c.link).isEmpty()) {
            linkNotComplete();   // TW228: (now says why)
            return;
        }
        if (c.title.isEmpty() && c.link.isEmpty()) { titleEdit.grabKeyboardFocus(); return; }
        c.key = keyEdit.getText().trim();
        c.tempo = tempoEdit.getText().trim();
        c.notes = notesEdit.getText().trim();
        const int list = selectedList();

        // TW301: a chart dropped from a file: called with it; it pops up for everyone (they get it from you)
        if (dropActive()) {
            c.link.clear();
            c.chartId = dropId;
            c.chartType = dropType;
            c.openAll = true;
            proc.callSong(c);
            pickedDone();
            if (onCalled) onCalled();
            std::cout << "SONGSEARCH calling \"" << c.title << "\" with the dropped chart " << dropFile << std::endl;
            if (openMyChart(c.title)) ChartView::open(TwCharts::store().viewerUrl(dropId, c.title), c.title);
            close();
            return;
        }

        // TW227: a song title + a songlist page in the link box: the song is looked up on that page
        if (c.link.isNotEmpty() && c.title.isNotEmpty() && !pageLookupSkip && !nameFromLink() && looksLikeSongPage(c.link)
            && !(prefillLink.isNotEmpty() && c.link == prefillLink.trim() && c.title == prefillTitle.trim())) {
            onlyFinding = false;
            lookUpOnPage(c, SonobusAudioProcessor::SongCard::cleanLink(c.link));
            return;
        }
        // a link you pasted: called with it, and its chart pops up for everyone (TW140)
        if (c.link.isNotEmpty()) {
            c.openAll = true;
            checkCalledPage(proc, twWindowGone ? nullptr : this, c.link);   // TW219: a page of charts: "Save as a songlist?"
            proc.callSong(c);
            pickedDone();
            if (onCalled) onCalled();
            // TW201: and for you too (before, nothing opened for you - e.g. calling the song that was already showing)
            std::cout << "SONGSEARCH calling \"" << c.title << "\" with its link " << c.link << std::endl;
            if (openMyChart(c.title)) ChartView::open(SonobusAudioProcessor::SongCard::cleanLink(c.link), c.title);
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
        findMaybeEarly(list, c.title, [safeThis, list, c] (const SongSearch::Result & r) {   // (TW318: may already be looked up)
            if (safeThis) safeThis->searchDone(list, c, r);
        });
    }

    // TW227: a link that may be a page of songs (not a chart file, not a Google Drive folder)
    static bool looksLikeSongPage (const String & link)
    {
        const String l = SonobusAudioProcessor::SongCard::cleanLink(link.trim());
        if (!l.startsWithIgnoreCase("http") || SongSearch::driveFolderId(l).isNotEmpty()) return false;
        const String f = l.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
        for (auto ext : { ".pdf", ".png", ".jpg", ".jpeg", ".gif" }) if (f.endsWithIgnoreCase(ext)) return false;
        return true;
    }
    // TW227: read the songs on that page (then pageLookupDone)
    void lookUpOnPage (const SonobusAudioProcessor::SongCard & c, const String & page)
    {
        if (searching) return;
        searching = true;
        findButton.setEnabled(false);
        previewButton.setEnabled(false);
        setStatus(TRANS("Looking up \"") + c.title + TRANS("\" on that page..."));
        SafePointer<SongPanel> safeThis(this);
        Thread::launch([safeThis, page, c] {
            const auto l = SongSearch::cachedListing(page);
            MessageManager::callAsync([safeThis, page, c, l] { if (safeThis) safeThis->pageLookupDone(c, page, l); });
        });
    }
    // TW228: the link box has something that isn't a usable link
    void linkNotComplete()
    {
        std::cout << "SONGSEARCH link not usable: \"" << linkEdit.getText() << "\"" << std::endl;
        titleEdit.setColour(TextEditor::outlineColourId, Colours::red);   // TW274: (the link box is hidden)
        titleEdit.repaint();
        titleEdit.grabKeyboardFocus();
        setStatus(TRANS("That link isn't complete - check it starts with https:// and has no spaces."));
    }
    // TW227: the songs on the page in the link box were read: find the title there
    void pageLookupDone (const SonobusAudioProcessor::SongCard & c, const String & page, const SongSearch::PageListing & l)
    {
        searching = false;
        findButton.setEnabled(true);
        previewButton.setEnabled(true);
        if (!l.ok || l.files.size() < 2) {   // not a page of songs: called with that link, as before
            std::cout << "SONGSEARCH \"" << page << "\" isn't a songlist page: " << (onlyFinding ? "showing" : "calling") << " \"" << c.title << "\" with it" << std::endl;
            setStatus({});
            if (onlyFinding) { onlyFinding = false; ChartView::open(page, c.title); return; }   // TW228: Just show me
            pageLookupSkip = true;
            callNow();
            pageLookupSkip = false;
            return;
        }
        if (!onlyFinding) checkCalledPage(proc, this, page);   // (offered as a songlist, once)
        const auto r = SongSearch::matchNames(l.files, c.title);
        std::cout << "SONGSEARCH \"" << c.title << "\" on the page \"" << l.name << "\" (" << l.files.size() << " songs): " << r.matches.size() << " found, " << r.exact << " exact" << std::endl;
        if (r.matches.isEmpty()) {
            onlyFinding = false;
            setStatus(TRANS("\"") + c.title + TRANS("\" isn't on ") + l.name + TRANS(". Check the spelling, or clear the link to look it up in Get Charts From."));
            return;
        }
        lookupPageName = l.name;
        auto cc = c;
        cc.link = {};   // (the song's own page comes from the match)
        searchDone(SongSearch::webPage, cc, r);
    }
    bool pageLookupSkip = false;
    String lookupPageName;   // TW227: the page looked up (instead of the saved songlist's name)

    // the lookup's answer
    void searchDone (int list, SonobusAudioProcessor::SongCard c, const SongSearch::Result & r)
    {
        const String listTitle = (list == SongSearch::webPage && lookupPageName.isNotEmpty()) ? lookupPageName : SongSearch::listName(list);
        lookupPageName.clear();
        searching = false;
        findButton.setEnabled(true);
        previewButton.setEnabled(true);
        std::cout << "SONGSEARCH \"" << c.title << "\" in " << listTitle << ": " << r.matches.size() << " found, "
                  << r.exact << " exact" << (r.closest ? " (the closest name)" : "") << (r.failed ? ", couldn't reach it" : "") << std::endl;
        for (auto & m : r.matches) std::cout << "SONGSEARCH   " << m.title << "  " << m.url << std::endl;
        if (r.matches.isEmpty() && onlyFinding) {
            onlyFinding = false;
            setStatus(TRANS("Not found in ") + listTitle + ".");
            return;
        }
        if (r.matches.isEmpty()) {
            pendingNoChart = c.title + "|" + String(list);
            setStatus((r.failed ? TRANS("Couldn't reach ") + listTitle : TRANS("Not found in ") + listTitle)
                      + TRANS(". Pick another list, or press View/Send Chart to Everyone again to call it without a chart."));
            return;
        }
        if (r.clear()) { pickMatch(list, c, r.matches.getReference(0)); return; }
        // close names / several artists: you pick - in a pop-up (and the list below)
        matchList = list;
        matchCard = c;
        matches = r.matches;
        showingMatches = true;
        showFoundSongs();
        setStatus((r.exact > 1 ? TRANS("Several songs called that in ") : TRANS("Songs like that in ")) + listTitle
                  + (onlyFinding ? TRANS(" - pick the one to see:") : TRANS(" - pick the one to call:")));
        recentList.updateContent(); updateClearListX();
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
        // TW318: asked for by voice - no pop-up (a pop-up closes by itself as soon as another app is in front).
        // The songs stay listed in this window, numbered: "third choice" / "number 2" picks one, or click one.
        numberedByVoice = voiceRecently() && TwVoice::available();
        if (numberedByVoice) {
            std::cout << "SONGSEARCH voice: the songs are listed (numbered) in the Call a song window - no pop-up" << std::endl;
            setStatus(TRANS("Say \"first choice\", \"number 2\" ... or click one:"));
            recentList.updateContent(); recentList.repaint();
            if (auto * top = getTopLevelComponent()) top->toFront(false);   // (seen, without taking your typing)
            TwVoice::listenForChoice(jmin(10, matches.size()), 30);
            return;
        }
        if (!isShowing()) return;   // (test copies: a Song window that isn't on screen)
        SafePointer<SongPanel> safeThis(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&findButton).withMinimumWidth(260),
                        [safeThis] (int picked) {
                            TwVoice::stopChoice();   // TW311 (the list closed)
                            if (safeThis == nullptr) return;
                            if (picked == 900) { safeThis->useTyped(); return; }
                            if (picked == 901) { LoungeSongs::openInBrowser(RealBook::indexFor(RealBook::slugFor(safeThis->matchCard.title))); return; }
                            if (picked > 0) safeThis->twTestPickMatch(picked - 1);
                        });
        // TW311: asked for by voice: "third choice", "number 2" ... picks one
        if (voiceRecently() && TwVoice::available()) TwVoice::listenForChoice(jmin(10, matches.size()), 30);
    }

    // a found song picked: called for everyone - or, from the Find button, just shown to you
    void pickMatch (int list, const SonobusAudioProcessor::SongCard & c, const SongSearch::Match & m)
    {
        // TW182: a folder inside the Google Drive folder: show its songs
        if (list == SongSearch::googleDrive && SongSearch::driveFolderId(m.url).isNotEmpty()) { openDriveFolder(m.url); return; }
        if (onlyFinding) {
            PopupMenu::dismissAllActiveMenus();
            onlyFinding = false;
            std::cout << "SONGSEARCH showing \"" << m.title << "\" (just to you) " << m.url << std::endl;
            showChart(list, m);
            linkEdit.setText(m.url, false);   // so Play for everyone calls this one
            titleEdit.setText(m.title, false);
            prefillTitle = m.title; prefillLink = m.url;   // TW262
            showingMatches = false;
            setStatus(TRANS("Showing \"") + m.title + TRANS("\" - press View/Send Chart to Everyone to call it."));
            recentList.updateContent(); updateClearListX();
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
        // TW146: the chart pops up for you too (everyone else gets it from the call) - TW322: not with Announce only
        if (openMyChart(m.title)) showChart(list, m);
        close();
    }

    // the chart in your web browser or the Chart window (Real Book in your key)
    void showChart (int list, const SongSearch::Match & m)
    {
        const String t = m.title;
        if (list == SongSearch::realBook) RealBook::resolve(m.title, proc.getSongJazzKey(), [t] (const String & url) { ChartView::open(url, t); });
        else ChartView::open(m.url, t);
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
        findMaybeEarly(list, title, [safeThis, list, c] (const SongSearch::Result & r) {   // (TW318)
            if (safeThis) safeThis->searchDone(list, c, r);
        });
    }

public:
    // test copies: look a title up in a list and call it as the Song window would
    void twTestSearch (int list, const String & title)
    {
        listChoice.setSelectedId(idForList(list), sendNotification);
        titleEdit.setText(title, true);   // as if typed
        findButton.triggerClick();         // Play for everyone
    }
    void twTestRandom (int list) { randomPick() = true; listChoice.setSelectedId(idForList(list), sendNotification); findButton.triggerClick(); }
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
    // TW262: the link in the link box belongs to another song than the title typed: the song that was
    // showing, one filled in from a list, or any song called this session (a new title typed over it)
    bool linkIsAnotherSongs (const String & title) const
    {
        const String l = linkEdit.getText().trim(), t = title.trim();
        if (l.isEmpty() || t.isEmpty()) return false;
        if (prefillLink.isNotEmpty() && l == prefillLink.trim() && t != prefillTitle.trim()) return true;
        if (looksLikeSongPage(l)) return false;   // a songlist page: titles are looked up on it (TW227)
        const auto now = proc.getNowPlaying();
        if (now.link.trim() == l && now.title.trim() != t) return true;
        for (auto & c : proc.getSongLog())
            if (c.link.trim() == l && c.title.trim() != t) return true;
        return false;
    }
    void dropOtherSongsLink (const String & title, const char * why)
    {
        if (!linkIsAnotherSongs(title)) return;
        if (!linkStarts(titleEdit.getText()).isEmpty()) return;   // TW278: the link is in the title box: it's the one you pasted
        std::cout << "SONGSEARCH link box cleared (" << why << "): " << linkEdit.getText().trim() << " belongs to another song than \"" << title.trim() << "\"" << std::endl;
        linkEdit.clear();
        lastLinkText.clear();
        prefillLink.clear();
    }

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
        prefillTitle = r.song.title;   // TW262: this link is this song's
        prefillLink = r.song.link;
        pendingNoChart.clear();
        showingMatches = false;
        recentList.updateContent(); updateClearListX();
        setStatus(TRANS("Requested by ") + r.from.joinIntoString(", ") + TRANS(" - press View/Send Chart to Everyone to call it."));
        titleEdit.grabKeyboardFocus();
        titleEdit.selectAll();
    }
   // TW172: Stop showing song / Show song again
    void twTestPickMatch (int row) { if (showingMatches && isPositiveAndBelow(row, matches.size())) pickMatch(matchList, matchCard, matches.getReference(row)); }
    void twTestFind (int list, const String & title)
    {
        listChoice.setSelectedId(idForList(list), sendNotification);
        titleEdit.setText(title, true);
        previewButton.triggerClick();      // Just show me
    }
private:
    void close()
    {
        // TW307: "Stay open": after a song is called the window stays, fresh and empty for the next one
        if (proc.getSongStayOpen() && proc.getSongChangeCount() != openedAtChange && findParentComponentOfClass<DocumentWindow>() != nullptr) {
            std::cout << "SONGSEARCH stays open after the call: ready for the next song" << std::endl;
            auto cb = onCalled;
            MessageManager::callAsync([cb] { if (auto & f = songWindowRefresher()) f(cb); });
            return;
        }
        if (proc.getSongChangeCount() != openedAtChange) saveForResume();   // TW223: called a song: remember this window as it is
        if (auto * box = findParentComponentOfClass<CallOutBox>()) box->dismiss();
        else if (findParentComponentOfClass<DocumentWindow>() != nullptr) { if (auto & f = songWindowCloser()) f(); }   // TW224
    }
public:
    // TW223: the Call a song window as you left it when you called a song - it opens again like
    // that once you close the chart (or come back to SonobusTW from your web browser)
    struct Resume {
        bool valid = false;
        String title, key, tempo, notes, link, status;
        int listId = 1;
        bool showingMatches = false, onlyFinding = false;
        Array<SongSearch::Match> matches;
        int matchList = 0;
        SonobusAudioProcessor::SongCard matchCard;
    };
    static Resume & resumeState() { static Resume r; return r; }
    void saveForResume()
    {
        auto & r = resumeState();
        r.valid = true;
        r.title = titleEdit.getText(); r.key = keyEdit.getText(); r.tempo = tempoEdit.getText();
        r.notes = notesEdit.getText(); r.link = linkEdit.getText();
        r.listId = listChoice.getSelectedId();
        r.showingMatches = showingMatches; r.onlyFinding = onlyFinding;
        r.matches = matches; r.matchList = matchList; r.matchCard = matchCard;
        r.status = recentLabel.getText();
        std::cout << "SONGSEARCH Call a song window remembered: \"" << r.title << "\", " << (showingMatches ? String(matches.size()) + " songs listed" : String("recent picks")) << std::endl;
    }
    bool restoreFromResume()
    {
        auto & r = resumeState();
        if (!r.valid) return false;
        r.valid = false;
        if (r.listId != customId && listChoice.indexOfItemId(r.listId) >= 0 && listChoice.isItemEnabled(r.listId))
            listChoice.setSelectedId(r.listId, sendNotification);
        titleEdit.setText(r.title, false); keyEdit.setText(r.key, false); tempoEdit.setText(r.tempo, false);
        notesEdit.setText(r.notes, false); linkEdit.setText(r.link, false);
        prefillTitle.clear(); prefillLink.clear();
        lastTitleHadLink = !linkStarts(r.title).isEmpty();   // TW278: a pasted link: its name again
        if (lastTitleHadLink) lookUpName(r.link);
        updateNameLine();
        if (r.showingMatches) {
            matches = r.matches; matchList = r.matchList; matchCard = r.matchCard; onlyFinding = r.onlyFinding;
            showingMatches = true;
            setStatus(r.status);
            recentList.updateContent(); updateClearListX();
            recentList.repaint();
        }
        repaint();
        std::cout << "SONGSEARCH Call a song window opened again: title \"" << titleEdit.getText() << "\", link \"" << linkEdit.getText()
                  << "\", list " << listChoice.getText() << ", " << (showingMatches ? String(matches.size()) + " songs listed" : String("recent picks")) << std::endl;
        return true;
    }
private:
    int openedAtChange = 0;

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
                const String num = owner->numberedByVoice && row < 10 ? String(row + 1) + ".  " : String();   // TW318
                g.drawFittedText(num + owner->matches.getReference(row).title, 8, 0, w - 16 - xW, h, Justification::centredLeft, 1);
                paintRowX(g, w, h, row);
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
            g.drawFittedText(right, w - rightW - 6 - xW, 0, rightW, h, Justification::centredRight, 1);
            g.setColour (TwTheme::fixText(Colours::white));
            g.setFont(Font(14.0f, Font::bold));
            g.drawFittedText(s.title, 72, 0, w - rightW - 84 - xW, h, Justification::centredLeft, 1);
            paintRowX(g, w, h, row);
        }
        // TW235: the x at the right of each song removes it from the list
        static constexpr int xW = 24;
        int hotRow = -1;
        void paintRowX (Graphics & g, int w, int h, int row)
        {
            SmallX::paintX(g, juce::Rectangle<float>((float) (w - xW + 2), (h - 18) * 0.5f, 18.0f, 18.0f),
                           TwTheme::fixText(Colours::white), row == hotRow);
        }
        void listBoxItemClicked (int row, const MouseEvent & e) override
        {
            if (e.eventComponent != nullptr && e.x >= e.eventComponent->getWidth() - xW) { owner->removeListed(row); return; }
            if (owner->showingMatches) owner->twTestPickMatch(row);   // (calls the one clicked)
            else owner->pickRecent(row);
        }
    } recentModel;

    // TW270: the set-list rows: "1. Title    key, tempo   ^ v x"
    struct SetListModel : public ListBoxModel {
        SongPanel * owner = nullptr;
        static constexpr int bW = 22;
        int getNumRows() override { return owner->setList.size(); }
        void paintListBoxItem (int row, Graphics & g, int w, int h, bool selected) override
        {
            if (!isPositiveAndBelow(row, owner->setList.size())) return;
            const auto & s = owner->setList.getReference(row);
            if (selected) g.fillAll(Colour(0x44e8a33d));
            const int right = 3 * bW;
            const String kt = s.keyTempoText();
            g.setFont(Font(13.0f));
            const int ktW = kt.isEmpty() ? 0 : jmin(w / 3, g.getCurrentFont().getStringWidth(kt) + 10);
            g.setColour(TwTheme::fixText(Colour(0xffe8a33d)));
            g.drawFittedText(kt, w - right - ktW - 4, 0, ktW, h, Justification::centredRight, 1);
            g.setColour(TwTheme::fixText(Colours::white));
            g.setFont(Font(14.0f, Font::bold));
            g.drawFittedText(String(row + 1) + ".  " + s.title, 6, 0, w - right - ktW - 12, h, Justification::centredLeft, 1);
            g.setColour(TwTheme::fixText(Colours::white).withAlpha(row > 0 ? 0.9f : 0.25f));
            g.setFont(Font(12.0f));
            g.drawText(String(CharPointer_UTF8("\xe2\x96\xb2")), w - 3 * bW, 0, bW, h, Justification::centred);
            g.setColour(TwTheme::fixText(Colours::white).withAlpha(row < owner->setList.size() - 1 ? 0.9f : 0.25f));
            g.drawText(String(CharPointer_UTF8("\xe2\x96\xbc")), w - 2 * bW, 0, bW, h, Justification::centred);
            SmallX::paintX(g, juce::Rectangle<float>((float) (w - bW + 2), (h - 18) * 0.5f, 18.0f, 18.0f), TwTheme::fixText(Colours::white), false);
        }
        void listBoxItemClicked (int row, const MouseEvent & e) override
        {
            const int w = e.eventComponent != nullptr ? e.eventComponent->getWidth() : 0;
            if (e.x >= w - bW) owner->setListRemove(row);
            else if (e.x >= w - 2 * bW) owner->setListMove(row, 1);
            else if (e.x >= w - 3 * bW) owner->setListMove(row, -1);
            else owner->pickSet(row);
        }
    } setModel;
    TextButton addSetButton, recentTab, setTab;   // TW270
    ListBox setListView;
    Array<SonobusAudioProcessor::SongCard> setList;
    int setListSeen = -1;
    static bool & setTabOn() { static bool b = false; return b; }   // (the tab you were on, while SonobusTW is open)
    void refreshSetList()
    {
        setList = proc.getSetList();
        setListSeen = proc.getSetListChangeCount();
        setListView.updateContent();
        setListView.repaint();
        setTab.setButtonText(TRANS("Set-list") + (setList.isEmpty() ? String() : " (" + String(setList.size()) + ")"));
        if (setTabOn()) showRecentLabel();
    }
    // songs a search found show in Recent picks (TW281: only when a search lists them - before, a check every
    // second moved you off the Set-list whenever found songs were listed, e.g. right after + Set-list)
    void showFoundSongs() { if (setTabOn()) showSetTab(false); }
    void showSetTab (bool on)
    {
        setTabOn() = on;
        recentList.setVisible(!on);
        setListView.setVisible(on);
        const Colour active = Colour(0xffe8a33d).withAlpha(0.85f);
        recentTab.setColour(TextButton::buttonColourId, on ? Colour(0x33000000) : active);
        setTab.setColour(TextButton::buttonColourId, on ? active : Colour(0x33000000));
        recentTab.setColour(TextButton::textColourOffId, on ? Colours::white : Colours::black);
        setTab.setColour(TextButton::textColourOffId, on ? Colours::black : Colours::white);
        updateClearListX();
        showRecentLabel();
    }
    void setListRemove (int row) { proc.removeFromSetList(row); refreshSetList(); }
    void setListMove (int row, int delta) { proc.moveInSetList(row, delta); refreshSetList(); setListView.selectRow(jlimit(0, setList.size() - 1, row + delta)); }
    void pickSet (int row)
    {
        if (!isPositiveAndBelow(row, setList.size())) return;
        const auto & s = setList.getReference(row);
        titleEdit.setText(s.title, false);
        keyEdit.setText(s.key, false);
        tempoEdit.setText(s.tempo, false);
        notesEdit.setText(s.notes, false);
        linkEdit.setText(s.link, false);
        prefillTitle = s.title; prefillLink = s.link;
        titleEdit.grabKeyboardFocus();
        titleEdit.moveCaretToEnd();
    }
public:
    void addCurrentToSetList()
    {
        SonobusAudioProcessor::SongCard c;
        c.title = typedTitle();   // TW278
        dropOtherSongsLink(c.title, "adding to the set-list");
        c.link = linkEdit.getText().trim();
        if (c.title.isEmpty() && c.link.isEmpty()) { setStatus(TRANS("Type a song first, then press Add Song to Set-list.")); titleEdit.grabKeyboardFocus(); return; }
        if (c.link.isNotEmpty() && SonobusAudioProcessor::SongCard::cleanLink(c.link).isEmpty()) { linkNotComplete(); return; }
        c.key = keyEdit.getText().trim();
        c.tempo = tempoEdit.getText().trim();
        c.notes = notesEdit.getText().trim();
        c.jazz = selectedList() == SongSearch::realBook;
        proc.addToSetList(c);
        // ready for the next one
        titleEdit.clear(); keyEdit.clear(); tempoEdit.clear(); notesEdit.clear(); linkEdit.clear();
        prefillTitle.clear(); prefillLink.clear();
        refreshSetList();
        showSetTab(true);
        setListView.scrollToEnsureRowIsOnscreen(setList.size() - 1);
        titleEdit.grabKeyboardFocus();
    }
    // TW270: fill in a song and press View/Send Chart to Everyone (the Next button on the main window)
    void fillAndCall (const SonobusAudioProcessor::SongCard & s)
    {
        titleEdit.setText(s.title, false);
        keyEdit.setText(s.key, false);
        tempoEdit.setText(s.tempo, false);
        notesEdit.setText(s.notes, false);
        linkEdit.setText(s.link, false);
        prefillTitle = s.title; prefillLink = s.link;
        callNow();
    }
    // test copies (TW270)
    void twTestAddSet (const String & title, const String & key, const String & link) { titleEdit.setText(title, false); keyEdit.setText(key, false); linkEdit.setText(link, false); addCurrentToSetList(); }
    void twTestSetList (const String & what) { if (what == "show") showSetTab(true); else if (what.startsWith("x")) setListRemove(what.substring(1).getIntValue()); else if (what.startsWith("up")) setListMove(what.substring(2).getIntValue(), -1); else if (what.startsWith("down")) setListMove(what.substring(4).getIntValue(), 1); }
    String twTestSetNames() const { StringArray n; for (auto & c : setList) n.add(c.title); return n.joinIntoString(" | "); }
private:

    SonobusAudioProcessor & proc;
    std::function<void()> onCalled;
    Array<SonobusAudioProcessor::SongCard> recent;
    SmallX clearListX;   // TW235
    // TW235: recent picks you removed (until SonobusTW closes; the Song Log isn't changed)
    static StringArray & hiddenRecent() { static StringArray a; return a; }
    static String recentKey (const SonobusAudioProcessor::SongCard & c) { return c.title + "|" + String(c.at); }
public:
    // TW235: the x on a song / the x above the list
    void removeListed (int row)
    {
        if (showingMatches) {
            if (!isPositiveAndBelow(row, matches.size())) return;
            std::cout << "SONGLIST x: removed \"" << matches.getReference(row).title << "\" from the songs listed" << std::endl;
            matches.remove(row);
        } else {
            if (!isPositiveAndBelow(row, recent.size())) return;
            std::cout << "SONGLIST x: removed \"" << recent.getReference(row).title << "\" from recent picks" << std::endl;
            hiddenRecent().addIfNotAlreadyThere(recentKey(recent.getReference(row)));
            recent.remove(row);
            if (recent.isEmpty()) showRecentLabel();
        }
        recentList.deselectAllRows();
        recentList.updateContent(); updateClearListX();
        recentList.repaint();
        updateClearListX();
    }
    void removeAllListed()
    {
        std::cout << "SONGLIST x: removed all " << (showingMatches ? String(matches.size()) + " songs listed" : String(recent.size()) + " recent picks") << std::endl;
        if (showingMatches) matches.clear();
        else {
            for (auto & c : recent) hiddenRecent().addIfNotAlreadyThere(recentKey(c));
            recent.clear();
            showRecentLabel();
        }
        recentList.deselectAllRows();
        recentList.updateContent(); updateClearListX();
        recentList.repaint();
        updateClearListX();
    }
    void updateClearListX() { clearListX.setVisible(!setTabOn() && recentModel.getNumRows() > 0); }
    int twTestListedCount() { return recentModel.getNumRows(); }
    // test copies (TW235): the x buttons and choosing a new songlist, on a list of found songs, in one go
    void twTestXFlow (const File & pic)
    {
        auto fill = [this] {
            matches.clear();
            for (auto t : { "29 North (C)", "29 North (Bb)", "502 Blues (C)", "Acrobat, The (C)", "Acrobat, The (Bb)" }) matches.add({ t, "https://example.com/" + String(t).replaceCharacter(' ', '-') });
            matchList = SongSearch::webPage; showingMatches = true;
            recentList.updateContent(); updateClearListX(); recentList.repaint();
        };
        fill();
        std::cout << "XTEST shown: " << twTestListedNames() << " (clear-all x " << (clearListX.isVisible() ? "showing" : "hidden") << ")" << std::endl;
        if (pic != File()) {
            FileOutputStream out(pic);
            if (out.openedOk()) PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds(), true, 1.0f), out);
            std::cout << "XTEST picture " << pic.getFullPathName() << std::endl;
        }
        removeListed(1);
        std::cout << "XTEST after x on row 2: " << twTestListedNames() << std::endl;
        removeAllListed();
        std::cout << "XTEST after clear-all x: " << twTestListedCount() << " songs (clear-all x " << (clearListX.isVisible() ? "showing" : "hidden") << ")" << std::endl;
        fill();
        twTestChooseList(SongSearch::loungeSongs);   // (a different songlist from the one chosen)
        std::cout << "XTEST after choosing another songlist: " << twTestListedCount() << " songs listed, showing " << (showingMatches ? "found songs" : "recent picks") << std::endl;
    }
    // test copies (TW281): songs found are listed, then a song goes on the set-list - which tab shows 2 s later?
    void twTestSetTabStays()
    {
        matches.clear();
        for (auto t : { "29 North (C)", "502 Blues (C)", "Acrobat, The (C)" }) matches.add({ t, "https://example.com/" + String(t).replaceCharacter(' ', '-') });
        matchList = SongSearch::webPage; showingMatches = true;
        recentList.updateContent(); updateClearListX(); recentList.repaint();
        titleEdit.setText("Blue Bossa", false);
        addCurrentToSetList();
        std::cout << "SETTAB right after + Set-list: " << (setTabOn() ? "Set-list" : "Recent picks") << std::endl;
        SafePointer<SongPanel> sp(this);
        Timer::callAfterDelay(2000, [sp] {
            if (!sp) return;
            std::cout << "SETTAB 2 s later: " << (sp->setTabOn() ? "Set-list" : "Recent picks") << std::endl;
            // a new search coming up should still show its songs in Recent picks
            sp->matches.add({ "Autumn Leaves (C)", "https://example.com/Autumn-Leaves" });
            sp->showingMatches = true; sp->showFoundSongs(); sp->recentList.updateContent();
            Timer::callAfterDelay(1500, [sp] {
                if (!sp) return;
                std::cout << "SETTAB after a new search: " << (sp->setTabOn() ? "Set-list" : "Recent picks") << std::endl;
                // tidy up: nothing is left to be called, and the test song leaves the set-list
                sp->matches.clear(); sp->showingMatches = false; sp->recentList.updateContent();
                const auto l = sp->proc.getSetList();
                for (int i = l.size(); --i >= 0;) if (l.getReference(i).title == "Blue Bossa") sp->proc.removeFromSetList(i);
                sp->refreshSetList(); sp->showSetTab(false);
            });
        });
    }
    String twTestListedNames() { StringArray n; if (showingMatches) for (auto & m : matches) n.add(m.title); else for (auto & c : recent) n.add(c.title); return n.joinIntoString(" | "); }
private:

    Label title, help, recentLabel;
    Label nameLine;                       // TW278: the song name found for the link in the title box
    String foundName, foundNameLink;      // TW278: that name, and the link it's for
    bool lastTitleHadLink = false;        // TW278: the title box had a link in it (deleting it drops the link)
    // TW301: a chart dropped from a file: its id, kind and file name, and the title box's text that goes with it
    // (the box filled in some other way - a song picked from a list - means it's not this chart any more)
    String dropId, dropType, dropFile, dropTitle;
    bool dropHover = false;
    TextEditor titleEdit, keyEdit, tempoEdit, notesEdit, linkEdit;
    ClearX titleClear { titleEdit }, linkClear { linkEdit };   // TW221: the x that empties each box
    VoiceMic titleMic { titleEdit };   // TW304: say the song (after titleClear: it widens the box's right border)
    bool voiceMuted = false;           // TW304: sending was muted for listening (unmuted after)
    // TW304: the window closed while listening: unmute (the microphone's own "finished" doesn't come then)
    struct UnmuteOnClose { SongPanel & p; ~UnmuteOnClose() { if (p.voiceMuted) if (auto * m = p.proc.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute)) m->setValueNotifyingHost(0.0f); } };
    UnmuteOnClose unmuteOnClose { *this };
    ListBox recentList;
    TextButton clearButton, logButton, findButton;
    TextButton previewButton;    // TW165: Just show me (was Find with "Show everyone" unticked)
    TextButton playArrow;        // TW170: the arrow on Play for everyone (Random pick)
    TextButton browseButton;     // TW165: Browse a list... (was the small arrow next to Find)
    ToggleButton takeRequestsToggle; // TW193: Take requests (TW252: hidden - the chart leader takes requests)
    TextButton leaderButton;         // TW252: Chart leader vote
    Label leaderLabel;               // TW274: "Chart leader:" (in More options)
    TextButton moreButton;           // TW274: More options (opens / closes the settings at the bottom)
    static bool & moreOpen() { static bool b = false; return b; }   // TW274: (as you left it, while SonobusTW is open)
    static constexpr int closedHeight = 586, moreHeight = 306;   // (TW304: + Voice; TW318: + Voice language)
    int moreH() const { return moreHeight - (proc.getChartTablet() ? 0 : 30) + (proc.getChartTablet() ? 30 + (proc.getTabletCloseUg() ? 30 : 0) : 0); }   // TW294: + the Android tablet lines   // TW288: the tablet address line only with Tablet      // TW274: the window's height, and what More options adds
    ComboBox chartScreen;            // TW254: 2nd screen / This screen
    bool lastLead = true;
    Label requestsLabel;                                  // TW196
    SongRequestList requestsView { proc };                // TW196: the request list
    String pickedRequest;                                 // TW196: the request the leader put in the song box
    Label keyLabel;
    TextButton autoToggle;   // TW320: "Charts pop up from: ... v"
    Label chartWhereLabel;
    ComboBox chartWhere;
    Label pagesLabel;      // TW200
    ComboBox pagesChoice;
    Label sitesLabel;      // TW216
    TextButton forgetSitesButton;
    Label tabletAddress;
    ToggleButton adbToggle;     // TW294
    TextButton pairButton;
    Label adbStatus;
    TextButton findTabletButton;   // TW316
    // TW294: one-time pairing with the tablet's Wireless debugging
    void pairTablet()
    {
        auto * w = new AlertWindow(TRANS("Pair the Android tablet"),
                                   TRANS("On the tablet: Settings > Developer options > Wireless debugging (on) > Pair device with pairing code.\nType the code and the address it shows (like 192.168.1.40:37123). The last box is the \"IP address & Port\" on the Wireless debugging page (optional)."),
                                   MessageBoxIconType::NoIcon);
        w->addTextEditor("code", {}, TRANS("Pairing code:"));
        w->addTextEditor("pair", {}, TRANS("Pairing address (IP:port):"));
        w->addTextEditor("conn", proc.getTabletAdbAddress(), TRANS("IP address & Port (optional):"));
        w->addButton(TRANS("Pair"), 1, KeyPress(KeyPress::returnKey));
        w->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));
        SafePointer<SongPanel> safeThis(this);
        w->enterModalState(true, ModalCallbackFunction::create([safeThis, w] (int r) {
            if (r != 1 || safeThis == nullptr) return;
            const String code = w->getTextEditorContents("code").trim(), pairAddr = w->getTextEditorContents("pair").trim(), conn = w->getTextEditorContents("conn").trim();
            if (conn.isNotEmpty()) { safeThis->proc.setTabletAdbAddress(conn); const ScopedLock sl(TabletAdb::lock()); TabletAdb::savedAddress() = conn; }
            safeThis->adbStatus.setText(TRANS("Pairing..."), dontSendNotification);
            TabletAdb::pair(pairAddr, code, conn, [] (const String & msg) {
                AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, TRANS("Pair the Android tablet"), msg);
            });
        }), true);
    }
    Label ugProLabel;           // TW286
    ToggleButton ugProToggle;
    ToggleButton ugListsToggle; // TW296
    ToggleButton stayToggle;    // TW307: Stay open (next to More options)
    Label voiceLabel;           // TW304
    ToggleButton voiceFindToggle;
    Label voiceFindStatus;
    Label voiceLangLabel;        // TW318
    ComboBox voiceLangChoice;
    Label listLabel;
    ListChoiceBox listChoice;   // TW217: saved songlists have an x to remove them
    bool searching = false;
    bool onlyFinding = false;               // the Find button's lookup: show the chart to you, don't call it
    String prefillTitle, prefillLink;       // the song showing when the window opened
    String pendingNoChart;                  // "title|list" not found: pressing again calls it without a chart
    bool showingMatches = false;            // the list shows songs found (to pick from), not recent picks
    bool numberedByVoice = false;           // TW318: those songs came from your voice - numbered, no pop-up
    Array<SongSearch::Match> matches;
    int matchList = 0;
    bool readingDrive = false;   // TW182
    SonobusAudioProcessor::SongCard matchCard;
    OwnedArray<TextButton> keyButtons;
};

// TW224: Call a song in its own window - drag it by its title bar; it stays where you put it (also next time),
// stays open when you click elsewhere, and floats above SonobusTW while SonobusTW is the app in front
// TW307: Call a song's contents in a scrolling frame, as tall as the screen allows: on a small screen
// (with More options open) the bottom lines - the tablet's - used to fall off the screen
class SongScroller : public Component, private ComponentListener
{
public:
    explicit SongScroller (std::unique_ptr<SongPanel> p) : panel(std::move(p))
    {
        view.setViewedComponent(panel.get(), false);
        view.setScrollBarsShown(true, false);
        view.setScrollBarThickness(10);
        addAndMakeVisible(view);
        panel->addComponentListener(this);
        fit();
    }
    ~SongScroller() override { if (panel) panel->removeComponentListener(this); view.setViewedComponent(nullptr, false); }
    SongPanel * getPanel() const { return panel.get(); }
    void twTestScroll (bool bottom) { view.setViewPosition(0, bottom ? panel->getHeight() : 0); }   // TW307 test copies
    void resized() override { view.setBounds(getLocalBounds()); }
    // as big as the panel, but no taller than the screen it's on (then it scrolls)
    void fit()
    {
        int maxH = 4000;
        if (auto * d = Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds().isEmpty() ? juce::Rectangle<int>(0, 0, 10, 10) : getScreenBounds()))
            maxH = d->userArea.getHeight() - 40;   // (the window's title bar)
        const int h = jmin(panel->getHeight(), jmax(300, maxH));
        const bool scrolls = h < panel->getHeight();
        const int w = panel->getWidth() + (scrolls ? view.getScrollBarThickness() : 0);
        if (scrolls != lastScrolls || h != getHeight()) std::cout << "SONGSEARCH window " << w << " x " << h << (scrolls ? " (scrolls: " + String(panel->getHeight()) + " tall)" : String()) << std::endl;
        lastScrolls = scrolls;
        setSize(w, h);
    }
private:
    void componentMovedOrResized (Component &, bool, bool wasResized) override { if (wasResized) fit(); }
    std::unique_ptr<SongPanel> panel;
    Viewport view;
    bool lastScrolls = false;
};

class SongWindow : public DocumentWindow
{
public:
    SongWindow (SonobusAudioProcessor & p, std::unique_ptr<SongPanel> panel)
        : DocumentWindow(TRANS("Call a song"), TwTheme::tint(Colour(0xff22344a)), DocumentWindow::closeButton), proc(p)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(new SongScroller(std::move(panel)), true);   // TW307
        setResizable(false, false);
        const auto xy = StringArray::fromTokens(proc.getSongWindowPos(), " ", "");
        bool placed = false;
        if (xy.size() == 2) {
            const juce::Rectangle<int> r(xy[0].getIntValue(), xy[1].getIntValue(), getWidth(), getHeight());
            for (auto & d : Desktop::getInstance().getDisplays().displays)
                if (d.userArea.contains(r.getPosition().translated(40, 10))) { setTopLeftPosition(r.getPosition()); placed = true; break; }
        }
        if (!placed) centreWithSize(getWidth(), getHeight());
        if (auto * sc = dynamic_cast<SongScroller*>(getContentComponent())) sc->fit();   // TW307: (now it knows its screen)
        setAlwaysOnTop(Process::isForegroundProcess());
        setVisible(true);
        loaded = true;
    }
    ~SongWindow() override { savePos(); }
    void closeButtonPressed() override { closeLater(); }
    void moved() override { DocumentWindow::moved(); savePos(); }
    SongPanel * panel() { auto * sc = dynamic_cast<SongScroller*>(getContentComponent()); return sc != nullptr ? sc->getPanel() : nullptr; }
    // TW307: the whole window stays on its screen (moved up if it grew past the bottom)
    void childBoundsChanged (Component * c) override
    {
        DocumentWindow::childBoundsChanged(c);
        if (auto * d = Desktop::getInstance().getDisplays().getDisplayForRect(getBounds()))
            if (getBottom() > d->userArea.getBottom()) setTopLeftPosition(getX(), jmax(d->userArea.getY(), d->userArea.getBottom() - getHeight()));
    }

    static std::unique_ptr<SongWindow> & window() { static std::unique_ptr<SongWindow> w; return w; }
    static bool isOpen() { return window() != nullptr; }
    static void closeLater() { MessageManager::callAsync([] { if (window()) { std::cout << "SONGSEARCH Call a song window closed" << std::endl; window().reset(); } }); }
    // opens it with this panel (or puts this panel in the one already open)
    static void show (SonobusAudioProcessor & p, std::unique_ptr<SongPanel> panel)
    {
        if (window() != nullptr) window()->setContentOwned(new SongScroller(std::move(panel)), true);   // TW307
        else {
            window() = std::make_unique<SongWindow>(p, std::move(panel));
            songWindowCloser() = [] { closeLater(); };
            songWindowRefresher() = [&p] (std::function<void()> cb) {   // TW307
                if (! isOpen()) return;
                SongPanel::startEmpty() = true;
                show(p, std::make_unique<SongPanel>(p, cb));
            };
        }
        window()->toFront(true);
        std::cout << "SONGSEARCH Call a song window open at " << window()->getX() << " " << window()->getY() << std::endl;
    }
    static void front() { if (window()) window()->toFront(true); }
    // floats above SonobusTW only while SonobusTW is in front (not over your web browser)
    static void keepAbove (bool sonobusInFront) { if (window() && window()->isAlwaysOnTop() != sonobusInFront) window()->setAlwaysOnTop(sonobusInFront); }
private:
    void savePos() { if (loaded) proc.setSongWindowPos(String(getX()) + " " + String(getY())); }
    SonobusAudioProcessor & proc;
    bool loaded = false;
};
