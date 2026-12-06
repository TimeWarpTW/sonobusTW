// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW195): the Requests box at the top of the chat panel.
//
// Everyone in the room sees the same list of requested songs (the most asked first) and can add one:
// type a song and press Enter. The leader (whoever ticked "Take requests", else whoever called the last
// song) clicks a song to fill it into the Call a song window, then presses Play for everyone. The leader's
// x takes a song off everyone's list.

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "TWTheme.h"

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
            auto area = Rectangle<int>(0, 0, w, h);
            if (owner->amLeader) {   // the leader's x
                auto x = area.removeFromRight(26);
                g.setColour (TwTheme::fixText(Colours::lightgrey));
                g.setFont(Font(15.0f));
                g.drawText(String(CharPointer_UTF8("\xc3\x97")), x, Justification::centred);
            }
            area.removeFromLeft(8);
            area.removeFromRight(4);
            const int people = r.from.size();
            g.setColour (TwTheme::fixText(Colours::white));
            g.setFont(Font(14.0f, Font::bold));
            g.drawFittedText(r.song.title, area.removeFromTop(h / 2 + 1).withTrimmedTop(2), Justification::bottomLeft, 1);
            const String who = (people > 1 ? String(people) + TRANS(" people: ") : String()) + r.from.joinIntoString(", ");
            g.setColour(people > 1 ? Colour(0xffe8a33d) : TwTheme::fixText(Colours::lightgrey));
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
            if (owner->amLeader) return TRANS("Click to put it in Call a song, then press Play for everyone. x takes it off everyone's list.");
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


// the box above the chat: a title line (and who picks), the list, and "Request a song..."
class SongRequestBox : public Component, private Timer
{
public:
    explicit SongRequestBox (SonobusAudioProcessor & p) : proc(p), list(p)
    {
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
        startTimer(1000);
    }

    SongRequestList & getList() { return list; }

    void send()
    {
        const String t = input.getText().trim();
        if (t.isEmpty()) return;
        String error;
        if (proc.addSongRequest(t, error)) { input.clear(); list.refresh(); }
        else who.setText(error, dontSendNotification);
    }
    void twTestRequest (const String & t) { input.setText(t, false); send(); }   // test copies

    void resized() override
    {
        auto r = getLocalBounds().reduced(4, 2);
        auto top = r.removeFromTop(20);
        title.setBounds(top.removeFromLeft(130));
        who.setBounds(top);
        input.setBounds(r.removeFromBottom(26));
        r.removeFromBottom(3);
        list.setBounds(r);
    }
    void paint (Graphics & g) override
    {
        g.setColour(Colour(0xffe8a33d).withAlpha(0.35f));
        g.drawHorizontalLine(getHeight() - 1, 4.0f, (float) getWidth() - 4.0f);
    }

private:
    void timerCallback() override { updateWho(); }
    void updateWho()
    {
        const String l = proc.getRequestLeader();
        const String t = proc.amRequestLeader() ? TRANS("You pick: click a song")
                       : l.isNotEmpty() ? l + TRANS(" picks")
                       : String();
        if (who.getText() != t) who.setText(t, dontSendNotification);
    }

    SonobusAudioProcessor & proc;
    Label title, who;
    SongRequestList list;
    TextEditor input;
};
