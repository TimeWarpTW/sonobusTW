// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW195): the Song requests panel. TW198: its own panel with its own button; when the chat is open
// too, it sits above the chat with a divider you can drag.
//
// Everyone in the room sees the same list of requested songs (the most asked first) and can add one:
// type a song and press Enter. The leader (whoever ticked "Take requests", else whoever called the last
// song) clicks a song to fill it into the Call a song window, then presses Play for everyone. The leader's
// x takes a song off everyone's list.

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "TWTheme.h"
#include "SonoDrawableButton.h"

class SongRequestList : public Component, private Timer
{
public:
    // the leader clicked a request (in the chat panel or the Call a song window)
    std::function<void (const SonobusAudioProcessor::SongRequest &)> onPick;
    std::function<void()> onChanged;   // the list changed (the chat button's dot)

    explicit SongRequestList (SonobusAudioProcessor & p) : proc(p)
    {
        model.owner = this;
        list.setModel(&model);
        list.setRowHeight(34);
        list.setColour(ListBox::backgroundColourId, Colour(0x33000000));
        list.setOutlineThickness(0);
        addAndMakeVisible(list);
        refresh();
        startTimer(500);
    }

    void resized() override { list.setBounds(getLocalBounds()); }

    void refresh()
    {
        requests = proc.getSongRequests();
        shownCount = proc.getSongRequestCount();
        leader = proc.getRequestLeader();
        amLeader = proc.amRequestLeader();
        list.updateContent();
        list.repaint();
    }
    const Array<SonobusAudioProcessor::SongRequest> & getRequests() const { return requests; }
    String getLeader() const { return leader; }
    bool isLeader() const { return amLeader; }

    void pickRow (int row)
    {
        if (!isPositiveAndBelow(row, requests.size())) return;
        if (!proc.amRequestLeader()) {
            std::cout << "REQUEST click ignored (not the leader): \"" << requests.getReference(row).song.title << "\"" << std::endl;
            return;
        }
        std::cout << "REQUEST picked by the leader: \"" << requests.getReference(row).song.title << "\"" << std::endl;
        if (onPick) onPick(requests.getReference(row));
    }
    void dismissRow (int row)
    {
        if (!isPositiveAndBelow(row, requests.size()) || !proc.amRequestLeader()) return;
        proc.dismissSongRequest(requests.getReference(row).song.title);
        refresh();
    }

private:
    void timerCallback() override
    {
        const bool lead = proc.amRequestLeader();
        const String who = proc.getRequestLeader();
        if (proc.getSongRequestCount() != shownCount || lead != amLeader || who != leader) {
            const bool listChanged = proc.getSongRequestCount() != shownCount;
            refresh();
            if (listChanged && onChanged) onChanged();
        }
    }

    struct Model : public ListBoxModel {
        SongRequestList * owner = nullptr;
        int getNumRows() override { return jmax(1, owner->requests.size()); }
        void paintListBoxItem (int row, Graphics & g, int w, int h, bool) override
        {
            if (owner->requests.isEmpty()) {
                g.setColour (TwTheme::fixText(Colours::grey));
                g.setFont(Font(13.0f, Font::italic));
                g.drawText(TRANS("No requests yet."), 8, 0, w - 16, h, Justification::centredLeft);
                return;
            }
            if (!isPositiveAndBelow(row, owner->requests.size())) return;
            const auto & r = owner->requests.getReference(row);
            auto area = juce::Rectangle<int>(0, 0, w, h);
            if (owner->amLeader) {   // the leader's x
                auto x = area.removeFromRight(26);
                g.setColour (TwTheme::fixText(Colours::lightgrey));
                g.setFont(Font(15.0f));
                g.drawText(String(CharPointer_UTF8("\xc3\x97")), x, Justification::centred);
            }
            area.removeFromLeft(8);
            area.removeFromRight(4);
            const int people = r.from.size();
            g.setColour (TwTheme::rushTitle() ? TwTheme::rushBrightBlue() : TwTheme::fixText(Colours::white));   // TW239: Rush: "2112" blue
            g.setFont(Font(14.0f, Font::bold));
            g.drawFittedText(r.song.title, area.removeFromTop(h / 2 + 1).withTrimmedTop(2), Justification::bottomLeft, 1);
            const String who = (people > 1 ? String(people) + TRANS(" people: ") : String()) + r.from.joinIntoString(", ")
                             + (r.onlyLeader ? TRANS("  (just for the chart leader)") : String());   // TW253
            g.setColour(people > 1 ? Colour(0xffe8a33d) : TwTheme::rushTitle() ? TwTheme::rushPink() : TwTheme::fixText(Colours::lightgrey));
            g.setFont(Font(12.0f));
            g.drawFittedText(who, area, Justification::topLeft, 1);
        }
        void listBoxItemClicked (int row, const MouseEvent & e) override
        {
            if (owner->amLeader && e.x >= owner->list.getVisibleRowWidth() - 26) owner->dismissRow(row);
            else owner->pickRow(row);
        }
        String getTooltipForRow (int row) override
        {
            if (owner->requests.isEmpty()) return {};
            if (owner->amLeader) return TRANS("Click to put it in Call a song, then press View/Send Chart to Everyone. x takes it off everyone's list.");
            return owner->leader.isNotEmpty() ? owner->leader + TRANS(" (the leader) picks from these.") : String();
        }
    } model;

    SonobusAudioProcessor & proc;
    Array<SonobusAudioProcessor::SongRequest> requests;
    ListBox list;
    String leader;
    bool amLeader = false;
    int shownCount = -1;
};


// the Song requests panel: a title line (x to close, and who picks), the list, and "Request a song..."
class SongRequestBox : public Component, private Timer
{
public:
    explicit SongRequestBox (SonobusAudioProcessor & p) : proc(p), list(p)
    {
        closeButton = std::make_unique<SonoDrawableButton>("x", DrawableButton::ButtonStyle::ImageFitted);
        std::unique_ptr<Drawable> ximg(Drawable::createFromImageData(BinaryData::x_icon_svg, BinaryData::x_icon_svgSize));
        closeButton->setImages(ximg.get());
        closeButton->setTitle(TRANS("Close Song Requests"));
        closeButton->setTooltip(TRANS("Close Song Requests"));
        closeButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
        closeButton->onClick = [this] { setVisible(false); };
        addAndMakeVisible(closeButton.get());
        title.setText(String(CharPointer_UTF8("\xe2\x99\xab ")) + TRANS("Song requests"), dontSendNotification);
        title.setFont(Font(14.0f, Font::bold));
        title.setColour(Label::textColourId, Colour(0xffe8a33d));
        addAndMakeVisible(title);
        who.setFont(Font(12.0f));
        who.setJustificationType(Justification::centredRight);
        who.setColour(Label::textColourId, Colours::lightgrey);
        addAndMakeVisible(who);
        addAndMakeVisible(list);
        input.setTextToShowWhenEmpty(TRANS("Request a song... (press Enter)"), Colours::grey);
        input.setFont(Font(14.0f));
        input.setInputRestrictions(120);
        input.setIndents(6, 4);
        input.onReturnKey = [this] { send(); };
        addAndMakeVisible(input);
        updateWho();
        applyThemeText();   // TW239
        startTimer(1000);
    }

    SongRequestList & getList() { return list; }

    // TW259: the chat's "Request a song" row, shown along the bottom while this window is open (nullptr = none)
    void setBottomRow (Component * row)
    {
        bottomRow = row;
        if (row != nullptr) addAndMakeVisible(row);
        resized();
    }

    // TW239: the Rush theme's "2112" colours: the heading blue with a pink edge, names pink, typing blue
    void applyThemeText()
    {
        TwTheme::styleHeading(title, Colour(0xffe8a33d));
        if (errorUntil == 0) who.setColour(Label::textColourId, whoColour());
        input.setColour(TextEditor::textColourId, TwTheme::rushTitle() ? TwTheme::rushBrightBlue() : getLookAndFeel().findColour(TextEditor::textColourId));
        list.repaint();
    }
    static Colour whoColour() { return TwTheme::rushTitle() ? TwTheme::rushPink() : Colours::lightgrey; }

    void send()
    {
        const String t = input.getText().trim();
        if (t.isEmpty()) return;
        String error;
        if (proc.addSongRequest(t, error)) { input.clear(); list.refresh(); errorUntil = 0; updateWho(); }
        else {
            // TW199: the warning stays (in red) for 6 seconds, so you see why it didn't go
            std::cout << "REQUEST not sent: " << error << std::endl;
            errorUntil = Time::getMillisecondCounter() + 6000;
            who.setColour(Label::textColourId, Colour(0xffff5a5a));
            who.setText(error, dontSendNotification);
        }
    }
    String getNote() const { return who.getText(); }   // test copies
    void twTestRequest (const String & t) { input.setText(t, false); send(); }   // test copies

    void resized() override
    {
        auto r = getLocalBounds().reduced(4, 2);
        auto top = r.removeFromTop(32);
        closeButton->setBounds(top.removeFromLeft(32).reduced(5));
        top.removeFromLeft(2);
        title.setBounds(top.removeFromLeft(130));
        who.setBounds(top);
        if (bottomRow != nullptr && bottomRow->getParentComponent() == this) {   // TW259
            bottomRow->setBounds(r.removeFromBottom(32));
            r.removeFromBottom(4);
        }
        input.setBounds(r.removeFromBottom(26));
        r.removeFromBottom(3);
        r.removeFromTop(2);
        list.setBounds(r);
    }
    void paint (Graphics & g) override
    {
        g.fillAll (TwTheme::tint(Colour(0xff272727)));   // same as the chat panel
    }

private:
    Component::SafePointer<Component> bottomRow;   // TW259
    void timerCallback() override { updateWho(); }
    void updateWho()
    {
        if (errorUntil != 0) {
            if (Time::getMillisecondCounter() < errorUntil) return;   // the warning is still showing
            errorUntil = 0;
            who.setColour(Label::textColourId, whoColour());
        }
        const String l = proc.getRequestLeader();
        const String t = proc.amRequestLeader() ? TRANS("You pick: click a song")
                       : l.isNotEmpty() ? l + TRANS(" picks")
                       : String();
        if (who.getText() != t) who.setText(t, dontSendNotification);
        // TW253: where your requests go
        const String hint = proc.getRequestsOnlyLeader() && !proc.mySongsGoToAll()
                          ? TRANS("Request a song (only ") + proc.getChartLeader() + TRANS(" sees it)... press Enter")
                          : TRANS("Request a song... (press Enter)");
        if (input.getTextToShowWhenEmpty() != hint) { input.setTextToShowWhenEmpty(hint, Colours::grey); input.repaint(); }
    }

    SonobusAudioProcessor & proc;
    std::unique_ptr<SonoDrawableButton> closeButton;
    Label title, who;
    SongRequestList list;
    TextEditor input;
    uint32 errorUntil = 0;
};


// TW198: the bar between Song requests (above) and the chat (below). Drag it up or down; double-click puts it back to 40/60.
class RequestSplitBar : public Component, public SettableTooltipClient
{
public:
    std::function<void (int yInParent)> onDragTo;
    std::function<void()> onReset;

    RequestSplitBar()
    {
        setMouseCursor(MouseCursor::UpDownResizeCursor);
        setTooltip(TRANS("Drag to make Song requests or the chat bigger. Double-click to go back to 40/60."));
    }
    void paint (Graphics & g) override
    {
        g.fillAll(Colour(0xff141414));
        g.setColour(Colour(0xffe8a33d).withAlpha(isMouseOverOrDragging() ? 0.9f : 0.45f));
        const float cy = getHeight() * 0.5f, cx = getWidth() * 0.5f;
        g.fillRoundedRectangle(cx - 18.0f, cy - 1.5f, 36.0f, 3.0f, 1.5f);
    }
    void mouseEnter (const MouseEvent &) override { repaint(); }
    void mouseExit (const MouseEvent &) override { repaint(); }
    void mouseDown (const MouseEvent & e) override { grabOffset = e.y; }
    void mouseDrag (const MouseEvent & e) override
    {
        if (onDragTo && getParentComponent())
            onDragTo(e.getEventRelativeTo(getParentComponent()).y - grabOffset);
    }
    void mouseUp (const MouseEvent &) override { repaint(); }
    void mouseDoubleClick (const MouseEvent &) override { if (onReset) onReset(); }

private:
    int grabOffset = 0;
};
