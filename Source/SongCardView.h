// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW "Now Playing": the song card at the top of the window, and the window
// for calling a song (with suggestions from songs called before, and tonight's list).

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"

// The card shown at the top of the window while a song is called.
class SongBanner : public Component, public SettableTooltipClient
{
public:
    std::function<void()> onClick;

    void setCard (const SonobusAudioProcessor::SongCard & c)
    {
        card = c;
        setTooltip(c.isEmpty() ? String() : TRANS("Click to call the next song"));
        repaint();
    }

    void paint (Graphics & g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(Colour(0xff22344a));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(Colour(0xffe8a33d));
        g.drawRoundedRectangle(r, 6.0f, 1.5f);

        auto area = getLocalBounds().reduced(12, 2);

        // right side: who called it, and when
        String who;
        who << TRANS("called by ") << card.by;
        if (card.at > 0) who << "  " << Time(card.at).toString(false, true, false, false);
        g.setFont(Font(12.0f));
        g.setColour(Colours::lightgrey);
        const int whoW = jmin(area.getWidth() / 3, g.getCurrentFont().getStringWidth(who) + 6);
        g.drawFittedText(who, area.removeFromRight(whoW), Justification::centredRight, 2);

        AttributedString as;
        as.setWordWrap(AttributedString::none);
        as.append(String(CharPointer_UTF8("\xe2\x99\xab  ")), Font(19.0f), Colour(0xffe8a33d));
        as.append(card.title, Font(19.0f, Font::bold), Colours::white);
        const String kt = card.keyTempoText();
        if (kt.isNotEmpty()) as.append("   " + kt, Font(17.0f, Font::bold), Colour(0xffe8a33d));
        if (card.notes.isNotEmpty()) as.append("   " + card.notes, Font(14.0f), Colours::lightgrey);
        as.setJustification(Justification::centredLeft);
        as.draw(g, area.toFloat());
    }

    void mouseUp (const MouseEvent & e) override
    {
        if (e.mouseWasClicked() && onClick) onClick();
    }

private:
    SonobusAudioProcessor::SongCard card;
};


// The window that opens from the Song button.
class SongPanel : public Component, private TextEditor::Listener
{
public:
    SongPanel (SonobusAudioProcessor & p, std::function<void()> called) : proc(p), onCalled(std::move(called))
    {
        history = proc.getSongHistory();

        title.setText(TRANS("Call a song"), dontSendNotification);
        title.setFont(Font(15.0f, Font::bold));
        addAndMakeVisible(title);
        help.setText(TRANS("Everyone in the room sees it at the top of their window. People on regular SonoBus see it as a chat line."), dontSendNotification);
        help.setFont(Font(13.0f));
        help.setJustificationType(Justification::topLeft);
        addAndMakeVisible(help);

        setupEditor(titleEdit, TRANS("Song title"));
        setupEditor(keyEdit, TRANS("Key (e.g. Cm)"));
        setupEditor(tempoEdit, TRANS("Tempo"));
        setupEditor(notesEdit, TRANS("Note (e.g. capo 3, start at the bridge)"));
        titleEdit.setFont(Font(17.0f));
        tempoEdit.setInputRestrictions(12);
        keyEdit.setInputRestrictions(20);
        titleEdit.setInputRestrictions(120);
        notesEdit.setInputRestrictions(200);

        // start from the song that's showing, so a small change (new key) is easy
        const auto now = proc.getNowPlaying();
        if (!now.isEmpty()) {
            titleEdit.setText(now.title, false);
            keyEdit.setText(now.key, false);
            tempoEdit.setText(now.tempo, false);
            notesEdit.setText(now.notes, false);
            titleEdit.selectAll();
        }

        suggestLabel.setFont(Font(12.0f));
        suggestLabel.setColour(Label::textColourId, Colours::lightgrey);
        addAndMakeVisible(suggestLabel);
        suggestList.setModel(&suggestModel);
        suggestList.setRowHeight(24);
        suggestList.setColour(ListBox::backgroundColourId, Colour(0x33000000));
        addAndMakeVisible(suggestList);
        suggestModel.owner = this;

        callButton.setButtonText(TRANS("Show everyone"));
        callButton.setColour(TextButton::buttonColourId, Colour(0xffe8a33d));
        callButton.setColour(TextButton::textColourOffId, Colours::black);
        callButton.onClick = [this] { callNow(); };
        addAndMakeVisible(callButton);

        clearButton.setButtonText(TRANS("Clear card"));
        clearButton.setTooltip(TRANS("Take the card away for everyone (e.g. at the end of the jam)."));
        clearButton.onClick = [this] {
            proc.callSong(SonobusAudioProcessor::SongCard());
            if (onCalled) onCalled();
            close();
        };
        clearButton.setEnabled(!now.isEmpty());
        addAndMakeVisible(clearButton);

        tonightLabel.setText(TRANS("Tonight"), dontSendNotification);
        tonightLabel.setFont(Font(13.0f, Font::bold));
        addAndMakeVisible(tonightLabel);
        tonight = proc.getSongLog();
        tonightList.setModel(&tonightModel);
        tonightList.setRowHeight(20);
        tonightList.setColour(ListBox::backgroundColourId, Colour(0x33000000));
        tonightModel.owner = this;
        addAndMakeVisible(tonightList);

        logButton.setButtonText(TRANS("Open song log"));
        logButton.setTooltip(TRANS("Every song called, with the date and time - kept on this computer."));
        logButton.onClick = [this] {
            auto f = proc.getSongLogFile();
            if (f.existsAsFile()) f.revealToUser();
            else f.getParentDirectory().revealToUser();
        };
        addAndMakeVisible(logButton);

        updateSuggestions();
        setSize(460, 470);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(10);
        title.setBounds(r.removeFromTop(22));
        help.setBounds(r.removeFromTop(34));
        r.removeFromTop(4);
        titleEdit.setBounds(r.removeFromTop(30));
        r.removeFromTop(2);
        suggestLabel.setBounds(r.removeFromTop(16));
        suggestList.setBounds(r.removeFromTop(24 * 4 + 2));
        r.removeFromTop(6);
        auto row = r.removeFromTop(28);
        keyEdit.setBounds(row.removeFromLeft(110));
        row.removeFromLeft(6);
        tempoEdit.setBounds(row.removeFromLeft(70));
        row.removeFromLeft(6);
        notesEdit.setBounds(row);
        r.removeFromTop(8);
        auto buttons = r.removeFromTop(36);
        callButton.setBounds(buttons.removeFromLeft(170));
        buttons.removeFromLeft(8);
        clearButton.setBounds(buttons.removeFromLeft(110).reduced(0, 3));
        r.removeFromTop(10);
        auto bottom = r.removeFromBottom(28);
        logButton.setBounds(bottom.removeFromRight(130));
        tonightLabel.setBounds(r.removeFromTop(18));
        tonightList.setBounds(r.reduced(0, 2));
    }

private:
    void setupEditor (TextEditor & e, const String & hint)
    {
        e.setTextToShowWhenEmpty(hint, Colours::grey);
        e.setFont(Font(15.0f));
        e.addListener(this);
        addAndMakeVisible(e);
    }

    void textEditorTextChanged (TextEditor & e) override { if (&e == &titleEdit) updateSuggestions(); }
    void textEditorReturnKeyPressed (TextEditor &) override { callNow(); }
    void textEditorEscapeKeyPressed (TextEditor &) override { close(); }

    void updateSuggestions()
    {
        const String typed = titleEdit.getText().trim();
        suggestions.clearQuick();
        if (typed.isEmpty()) {
            for (auto & h : history) { suggestions.add(h); if (suggestions.size() >= 30) break; }
            suggestLabel.setText(history.isEmpty() ? TRANS("Songs you call are remembered here for next time.")
                                                   : TRANS("Songs called before (most played first) - click one:"), dontSendNotification);
        }
        else {
            // starts-with matches first, then anywhere in the title
            for (auto & h : history) if (h.title.startsWithIgnoreCase(typed)) suggestions.add(h);
            for (auto & h : history) if (!h.title.startsWithIgnoreCase(typed) && h.title.containsIgnoreCase(typed)) suggestions.add(h);
            suggestLabel.setText(suggestions.isEmpty() ? TRANS("A new song - it'll be remembered for next time.")
                                                       : TRANS("Called before - click one to fill it in:"), dontSendNotification);
        }
        suggestList.updateContent();
        suggestList.repaint();
    }

    void pickSuggestion (int row)
    {
        if (!isPositiveAndBelow(row, suggestions.size())) return;
        const auto & s = suggestions.getReference(row);
        titleEdit.setText(s.title, false);
        keyEdit.setText(s.key, false);
        tempoEdit.setText(s.tempo, false);
        notesEdit.setText(s.notes, false);
        updateSuggestions();
        titleEdit.grabKeyboardFocus();
        titleEdit.moveCaretToEnd();
    }

    void callNow()
    {
        SonobusAudioProcessor::SongCard c;
        c.title = titleEdit.getText().trim();
        if (c.title.isEmpty()) { titleEdit.grabKeyboardFocus(); return; }
        c.key = keyEdit.getText().trim();
        c.tempo = tempoEdit.getText().trim();
        c.notes = notesEdit.getText().trim();
        proc.callSong(c);
        if (onCalled) onCalled();
        close();
    }

    void close()
    {
        if (auto * box = findParentComponentOfClass<CallOutBox>()) box->dismiss();
    }

    struct SuggestModel : public ListBoxModel {
        SongPanel * owner = nullptr;
        int getNumRows() override { return owner->suggestions.size(); }
        void paintListBoxItem (int row, Graphics & g, int w, int h, bool selected) override
        {
            if (!isPositiveAndBelow(row, owner->suggestions.size())) return;
            const auto & s = owner->suggestions.getReference(row);
            if (selected) g.fillAll(Colour(0x44e8a33d));
            g.setColour(Colours::white);
            g.setFont(Font(14.0f, Font::bold));
            const String kt = s.keyTempoText();
            const int ktW = kt.isEmpty() ? 0 : jmin(w / 3, g.getCurrentFont().getStringWidth(kt) + 70);
            g.drawFittedText(s.title, 6, 0, w - ktW - 12, h, Justification::centredLeft, 1);
            g.setColour(Colour(0xffe8a33d));
            g.setFont(Font(13.0f));
            String right = kt;
            if (s.count > 1) right << "   x" << s.count;
            g.drawFittedText(right, w - ktW - 6, 0, ktW, h, Justification::centredRight, 1);
        }
        void listBoxItemClicked (int row, const MouseEvent &) override { owner->pickSuggestion(row); }
    } suggestModel;

    struct TonightModel : public ListBoxModel {
        SongPanel * owner = nullptr;
        int getNumRows() override { return owner->tonight.size(); }
        void paintListBoxItem (int row, Graphics & g, int w, int h, bool) override
        {
            // newest first
            const int i = owner->tonight.size() - 1 - row;
            if (!isPositiveAndBelow(i, owner->tonight.size())) return;
            const auto & s = owner->tonight.getReference(i);
            String line;
            line << Time(s.at > 0 ? s.at : Time::currentTimeMillis()).toString(false, true, false, false) << "   " << s.title;
            const String kt = s.keyTempoText();
            if (kt.isNotEmpty()) line << " (" << kt << ")";
            line << "   - " << s.by;
            g.setColour(Colours::whitesmoke);
            g.setFont(Font(13.0f));
            g.drawFittedText(line, 6, 0, w - 12, h, Justification::centredLeft, 1);
        }
    } tonightModel;

    SonobusAudioProcessor & proc;
    std::function<void()> onCalled;
    Array<SonobusAudioProcessor::SongCard> history, suggestions, tonight;

    Label title, help, suggestLabel, tonightLabel;
    TextEditor titleEdit, keyEdit, tempoEdit, notesEdit;
    ListBox suggestList, tonightList;
    TextButton callButton, clearButton, logButton;
};
