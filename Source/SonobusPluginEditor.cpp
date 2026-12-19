// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2020 Jesse Chappell



#include "SonobusPluginProcessor.h"
#include "SonobusPluginEditor.h"
#include "Instruments.h"
#include "GeoLocator.h"
#include "TWTheme.h"

#include "BeatToggleGrid.h"

#include "PeersContainerView.h"
#include "WaveformTransportComponent.h"
#include "RandomSentenceGenerator.h"
#include "SonoUtility.h"
#include "SonobusTypes.h"
#include "ChannelGroupsView.h"
#include "MonitorDelayView.h"
#include "ChatView.h"
#include "SoundboardView.h"
#include "SessionsView.h"
#include "AutoUpdater.h"
#include "LatencyMatchView.h"
#include "SuggestNewGroupView.h"
#include "SonoCallOutBox.h"
#include "SongCardView.h"
#include "SongRequestBox.h"
#include <sstream>

#if JUCE_ANDROID
#include "juce_core/native/juce_BasicNativeHeaders.h"
#include "juce_core/juce_core.h"
#include "juce_core/native/juce_JNIHelpers_android.h"
#endif


enum {
    PeriodicUpdateTimerId = 0,
    CheckForNewVersionTimerId
};


enum {
    nameTextColourId = 0x1002830,
    selectedColourId = 0x1002840,
    separatorColourId = 0x1002850,
};

enum {
    PeerLayoutRadioGroupId = 1
};

#define SONOBUS_SCHEME "sonobus"

using namespace SonoAudio;

// TW243: the "SonobusTW" title. In the Rush theme it's drawn in two lines like the 2112 cover: "Sono" like "RUSH"
// (Ultra, turquoise with a white edge) and "busTW" like "2112" (Titan One, deep blue with a pale-pink edge).
class TwTitleLabel : public Label
{
public:
    using Label::Label;
    void paint (Graphics & g) override
    {
        if (TwTheme::jazzlabelTitle()) {   // TW257: in capitals, "SONOBUS" light blue and "TW" off-white, like the two-tone type on 1950s jazz covers
            AttributedString as;
            as.append("SONOBUS", getFont(), findColour(Label::textColourId));
            as.append("TW", getFont(), Colour(0xfff2efe6));
            as.setJustification(getJustificationType());
            as.draw(g, getBorderSize().subtractedFrom(getLocalBounds()).toFloat());
            return;
        }
        if (!TwTheme::rushTitle()) { Label::paint(g); return; }
        static Typeface::Ptr ultra = Typeface::createSystemTypefaceFor (BinaryData::UltraRegular_ttf, BinaryData::UltraRegular_ttfSize);
        static Typeface::Ptr titan = Typeface::createSystemTypefaceFor (BinaryData::TitanOneRegular_ttf, BinaryData::TitanOneRegular_ttfSize);
        // TW250: the letters fill the space: each line's letters are made as tall as its half of the title area
        // (and no wider than the area), the two lines close together
        auto area = getLocalBounds().toFloat().reduced(3.0f, 3.0f);
        const float gap = jmax(2.0f, area.getHeight() * 0.07f);
        const float lineH = (area.getHeight() - gap) * 0.5f;
        auto line = [&] (const String & text, Font f, juce::Rectangle<float> r, Colour fill, Colour edge) {
            GlyphArrangement ga;
            ga.addLineOfText(f.withHeight(40.0f), text, 0.0f, 0.0f);
            Path p; ga.createPath(p);
            const auto b = p.getBounds();
            if (b.isEmpty()) return;
            const float k = jmin(r.getHeight() / b.getHeight(), r.getWidth() / b.getWidth());
            p.applyTransform(AffineTransform::translation(-b.getX(), -b.getY()).scaled(k).translated(r.getX(), r.getCentreY() - b.getHeight() * k * 0.5f));
            g.setColour(edge); g.strokePath(p, PathStrokeType(2.2f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour(fill); g.fillPath(p);
        };
        line("Sono", Font(ultra), area.removeFromTop(lineH), Colour(0xff13b4d4), Colour(0xffe9f2f1));
        area.removeFromTop(gap);
        line("busTW", Font(titan), area, Colour(0xff203b98), Colour(0xffdcc6d3));
    }
};


class SonobusAudioProcessorEditor::PatchMatrixView : public Component, public BeatToggleGridDelegate
{
public:
    PatchMatrixView(SonobusAudioProcessor& p) : Component(), processor(p) {
        
        grid = std::make_unique<BeatToggleGrid>();
        grid->setDelegate(this);
        
        addAndMakeVisible(grid.get());
        
        updateGrid();
    }
    virtual ~PatchMatrixView() {
    }
    
    bool beatToggleGridPressed(BeatToggleGrid* grid, int index, const MouseEvent & event) override { 
        int count = processor.getNumberRemotePeers();
        if (count == 0) return false;
        
        int src = index/count;
        int dest = index % count;        
        bool currval = processor.getPatchMatrixValue(src, dest);
        valonpress = currval;
        
        processor.setPatchMatrixValue(src, dest, !currval);

        updateGrid();

        return true;
    }
    
    bool beatToggleGridMoved(BeatToggleGrid* grid, int fromIndex, int toIndex, const MouseEvent & event) override {
        int count = processor.getNumberRemotePeers();
        if (count == 0) return false;
        
        int tosrc = toIndex/count;
        int todest = toIndex % count;        
        bool currval = processor.getPatchMatrixValue(tosrc, todest);
        
        processor.setPatchMatrixValue(tosrc, todest, !valonpress);
        
        updateGrid();
        return true;
    }
    
    bool beatToggleGridReleased(BeatToggleGrid* grid, int index, const MouseEvent & event) override {
        return true;
    }
    
    void updateGrid()
    {
        int count = processor.getNumberRemotePeers();
        if ( count*count != grid->getItems()) {
            updateGridLayout();
        }
        
        for (int i=0; i < count; ++i) {
            for (int j=0; j < count; ++j) {
                int item = i*count + j;
                
                grid->setSelected(processor.getPatchMatrixValue(i, j), item);
                if (i == j) {
                    grid->setAccented(processor.getPatchMatrixValue(i, j), item);                    
                }
            }            
        }
        
        grid->refreshGrid(false);
        repaint();
    }
    
    juce::Rectangle<int> getPreferredBounds() const
    {
        int count = processor.getNumberRemotePeers();
        int labwidth = 30;
        int labheight= 18;
        int buttwidth = 60;
        int buttheight = 44;

        juce::Rectangle<int> prefsize;
        prefsize.setX(0);
        prefsize.setY(0);
        prefsize.setWidth(count * buttwidth + labwidth);
        prefsize.setHeight(count * buttheight + labheight);

        return prefsize;
    }

    
    void updateGridLayout() {

        int count = processor.getNumberRemotePeers();
        
        
        topbox.items.clear();
        topbox.flexDirection = FlexBox::Direction::row;    
        leftbox.items.clear();
        leftbox.flexDirection = FlexBox::Direction::column;    

        while (leftLabels.size() < count) {
            Label * leftlab = new Label("lab", String::formatted("%d", leftLabels.size() + 1));
            leftlab->setJustificationType(Justification::centred);
            leftLabels.add(leftlab);

            Label * toplab = new Label("lab", String::formatted("%d", topLabels.size() + 1));
            toplab->setJustificationType(Justification::centred);
            topLabels.add(toplab);

            addAndMakeVisible( leftLabels.getUnchecked(leftLabels.size()-1));
            addAndMakeVisible( topLabels.getUnchecked(topLabels.size()-1));
        }
        
        for (int i=0; i < leftLabels.size(); ++i) {
            leftLabels.getUnchecked(i)->setVisible(i < count);
            topLabels.getUnchecked(i)->setVisible(i < count);
        }
        
        int labwidth = 30;
        int labheight= 18;
        int buttheight = 36;
        
        topbox.items.add(FlexItem(labwidth, labheight));

        grid->setItems(count * count);
        grid->setSegments(count);
        
        for (int i=0; i < count; ++i) {
            grid->setSegmentSize(count, i);
        }
        
        grid->refreshGrid(true);
        
        for (int i=0; i < count; ++i) {

            for (int j=0; j < count; ++j) {
                int item = i*count + j;
                grid->setLabel(String::formatted("%d>%d", i+1, j+1), item);                
            }
            
            topbox.items.add(FlexItem(20, labheight, *topLabels.getUnchecked(i)).withMargin(2).withFlex(1));
            leftbox.items.add(FlexItem(20, labheight, *leftLabels.getUnchecked(i)).withMargin(2).withFlex(1));            
        }
        

        middlebox.items.clear();
        middlebox.flexDirection = FlexBox::Direction::row;    
        middlebox.items.add(FlexItem(labwidth, labheight, leftbox).withMargin(2).withFlex(0));
        middlebox.items.add(FlexItem(labwidth, buttheight, *grid).withMargin(2).withFlex(1));
        

        
        mainbox.items.clear();
        mainbox.flexDirection = FlexBox::Direction::column;    
        mainbox.items.add(FlexItem(labwidth*2, labheight, topbox).withMargin(2).withFlex(0).withMaxHeight(30));
        mainbox.items.add(FlexItem(labwidth*2, buttheight, middlebox).withMargin(2).withFlex(1));
        
        resized();
    }
    
    void paint (Graphics& g) override
    {

    }

    void resized() override
    {
        Component::resized();
        
        mainbox.performLayout(getLocalBounds());    
    }
    
    std::unique_ptr<BeatToggleGrid> grid;
    OwnedArray<Label> leftLabels;
    OwnedArray<Label> topLabels;

    FlexBox mainbox;
    FlexBox middlebox;
    FlexBox leftbox;
    FlexBox topbox;

    
    bool valonpress = false;
    
    SonobusAudioProcessor & processor;
};



static void configLabel(Label *label, bool val)
{
    if (val) {
        label->setFont(12);
        label->setColour(Label::textColourId, Colour(0x90eeeeee));
        label->setJustificationType(Justification::centred);        
    }
    else {
        label->setFont(14);
        //label->setColour(Label::textColourId, Colour(0xaaeeeeee));
        label->setJustificationType(Justification::centredLeft);
    }
}

static void configServerLabel(Label *label)
{
    label->setFont(14);
    label->setColour(Label::textColourId, Colour(0x90eeeeee));
    label->setJustificationType(Justification::centredRight);        
}

void SonobusAudioProcessorEditor::configEditor(TextEditor *editor, bool passwd)
{
    editor->addListener(this);
    if (passwd)  {
        editor->setIndents(8, 6);        
    } else {
        editor->setIndents(8, 8);
    }
}


//==============================================================================
namespace {
    // a red "*" in the top-right corner of its parent (the JAM button); clicks go through
    class JamVolunteerMark : public Component
    {
    public:
        JamVolunteerMark() { setInterceptsMouseClicks(false, false); setVisible(false); }
        void parentSizeChanged() override { place(); }
        void parentHierarchyChanged() override { place(); }
        void place() { if (auto * p = getParentComponent()) setBounds(p->getWidth() - 13, 0, 13, 13); }
        void paint (Graphics & g) override
        {
            g.setColour (TwTheme::fixText(Colour(0xffff3b30)));
            g.setFont(Font(17.0f, Font::bold));
            g.drawText("*", getLocalBounds().translated(0, 2), Justification::centred, false);
        }
    };
}

namespace {
    // The LEADER pop-up: pick who to follow; Estimate % / Match % sliders, which players count,
    // who wins when both fit; Max cushion and Guess; what's going on, and Stop following.
    class LeaderPanel : public Component, private Timer
    {
    public:
        LeaderPanel (SonobusAudioProcessor & p, std::function<void()> changed) : proc(p), onChanged(std::move(changed))
        {
            title.setText(TRANS("Follow a leader: stand right next to them"), dontSendNotification);
            title.setFont(Font(15.0f, Font::bold));
            addAndMakeVisible(title);
            help.setText(TRANS("Pick a person. Players are grouped by their latency (ms from the time you play until they hear you) compared with the leader's: "
                               "Estimate = they hear you when they hear the leader (their time to the leader is estimated); Match = they hear you at the same moment as the leader; "
                               "anyone outside both is far: they get your head start as Send Delay, so they hear you about when they hear the leader (a guess). 0% = no slower than the leader."), dontSendNotification);
            help.setFont(Font(13.0f));
            help.setJustificationType(Justification::topLeft);
            addAndMakeVisible(help);

            auto setupPct = [this] (Slider & s, Label & l, float value, std::function<void(float)> apply) {
                l.setFont(Font(13.0f));
                addAndMakeVisible(l);
                s.setSliderStyle(Slider::LinearHorizontal);
                s.setTextBoxStyle(Slider::TextBoxRight, false, 60, 20);
                s.setRange(0.0, 100.0, 1.0);
                s.setTextValueSuffix("%");
                s.setValue(value, dontSendNotification);
                // applied when you let go (dragging) or when you type a number
                s.onDragEnd = [this, &s, apply] { apply((float) s.getValue()); refresh(); };
                s.onValueChange = [this, &s, apply] { if (!s.isMouseButtonDown()) { apply((float) s.getValue()); refresh(); } };
                addAndMakeVisible(s);
            };
            setupPct(estSlider, estLabel, proc.getLeaderEstPct(), [this] (float v) { proc.setLeaderEstPct(v); });
            estSlider.setTooltip(TRANS("Players whose latency is up to this % above the leader's are estimated: SonobusTW works out how long the leader's sound takes to reach them (from SonobusTW users' reports, or a guess from where they are) and they hear you when they hear the leader. 0% = no slower than the leader."));
            setupPct(matchSlider, matchLabel, proc.getLeaderMatchPct(), [this] (float v) { proc.setLeaderMatchPct(v); });
            matchSlider.setTooltip(TRANS("Players whose latency is up to this % above the leader's are matched: they hear you at the same moment the leader does (faster ones get extra Send Delay). 0% = no slower than the leader, 100% = no limit (everyone)."));

            countLabel.setText(TRANS("Count players who are:"), dontSendNotification);
            countLabel.setFont(Font(13.0f));
            addAndMakeVisible(countLabel);
            countChoice.addItem(TRANS("Slower than the leader only"), 1);
            countChoice.addItem(TRANS("Faster or slower"), 2);
            countChoice.setSelectedId(proc.getLeaderBothWays() ? 2 : 1, dontSendNotification);
            countChoice.setTooltip(TRANS("Slower only: faster players always count. Faster or slower: the % works both ways (e.g. 10% with the leader at 40 ms = 36 to 44 ms)."));
            countChoice.onChange = [this] { proc.setLeaderBothWays(countChoice.getSelectedId() == 2); refresh(); };
            addAndMakeVisible(countChoice);

            preferLabel.setText(TRANS("When a player fits both:"), dontSendNotification);
            preferLabel.setFont(Font(13.0f));
            addAndMakeVisible(preferLabel);
            preferChoice.addItem(TRANS("Match"), 1);
            preferChoice.addItem(TRANS("Estimate"), 2);
            preferChoice.setSelectedId(proc.getLeaderPreferMatch() ? 1 : 2, dontSendNotification);
            preferChoice.onChange = [this] { proc.setLeaderPreferMatch(preferChoice.getSelectedId() == 1); refresh(); };
            addAndMakeVisible(preferChoice);

            maxLabel.setText(TRANS("Max cushion (estimated players only, used only if needed):"), dontSendNotification);
            maxLabel.setFont(Font(13.0f));
            addAndMakeVisible(maxLabel);
            maxSlider.setSliderStyle(Slider::LinearHorizontal);
            maxSlider.setTextBoxStyle(Slider::TextBoxRight, false, 60, 20);
            maxSlider.setRange(0.0, 200.0, 1.0);
            maxSlider.setTextValueSuffix(" ms");
            maxSlider.setValue(proc.getLeaderExtraMaxMs(), dontSendNotification);
            maxSlider.onDragEnd = [this] { proc.setLeaderExtraMaxMs((float) maxSlider.getValue()); refresh(); };
            maxSlider.onValueChange = [this] { if (!maxSlider.isMouseButtonDown()) { proc.setLeaderExtraMaxMs((float) maxSlider.getValue()); refresh(); } };
            addAndMakeVisible(maxSlider);

            guessToggle.setButtonText(TRANS("Guess for people without SonobusTW"));
            guessToggle.setTooltip(TRANS("For estimated players: when neither the leader nor that person runs SonobusTW, SonobusTW can't measure how long the leader's sound takes to reach them. On: make an educated guess from where they are and your own connections to both (can be 10-30 ms off; fine-tune by ear with their Send Delay). Off: they're matched instead."));
            guessToggle.setToggleState(proc.getLeaderGuessUnknown(), dontSendNotification);
            guessToggle.onClick = [this] { proc.setLeaderGuessUnknown(guessToggle.getToggleState()); refresh(); };
            addAndMakeVisible(guessToggle);

            status.setFont(Font(13.0f));
            status.setJustificationType(Justification::topLeft);
            status.setColour(Label::textColourId, Colours::whitesmoke);
            addAndMakeVisible(status);

            stopButton.setButtonText(TRANS("Stop following"));
            stopButton.setLookAndFeel(&boldLnf);
            stopButton.onClick = [this] { proc.stopLeaderMode(); lastSummary.clear(); refresh(); if (onChanged) onChanged(); };
            addAndMakeVisible(stopButton);

            detailsButton.setButtonText(TRANS("Show details"));
            detailsButton.onClick = [this] {
                showDetails = !showDetails;
                detailsButton.setButtonText(showDetails ? TRANS("Hide details") : TRANS("Show details"));
                details.setVisible(showDetails);
                updateSize();
                refresh();
            };
            addAndMakeVisible(detailsButton);
            clearAdjButton.setButtonText(TRANS("Clear my adjustments"));
            clearAdjButton.setTooltip(TRANS("While following, a Send Delay you change by hand (in a person's Send Quality popup) is kept on top of SonobusTW's. This puts them all back."));
            clearAdjButton.onClick = [this] { proc.clearLeaderAdjustments(); refresh(); };
            addAndMakeVisible(clearAdjButton);
            details.setFont(Font(Font::getDefaultMonospacedFontName(), 12.0f, Font::plain));
            details.setJustificationType(Justification::topLeft);
            details.setColour(Label::textColourId, Colours::whitesmoke);
            details.setColour(Label::backgroundColourId, Colour(0x33000000));
            addChildComponent(details);

            rebuildPeople();
            refresh();
            startTimer(700);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced(10);
            title.setBounds(r.removeFromTop(22));
            help.setBounds(r.removeFromTop(64));
            estLabel.setBounds(r.removeFromTop(20));
            estSlider.setBounds(r.removeFromTop(26));
            matchLabel.setBounds(r.removeFromTop(20));
            matchSlider.setBounds(r.removeFromTop(26));
            {
                auto row = r.removeFromTop(28).reduced(0, 2);
                countLabel.setBounds(row.removeFromLeft(150));
                countChoice.setBounds(row.removeFromLeft(200));
            }
            {
                auto row = r.removeFromTop(28).reduced(0, 2);
                preferLabel.setBounds(row.removeFromLeft(150));
                preferChoice.setBounds(row.removeFromLeft(120));
            }
            maxLabel.setBounds(r.removeFromTop(20));
            maxSlider.setBounds(r.removeFromTop(26));
            guessToggle.setBounds(r.removeFromTop(24));
            r.removeFromTop(4);
            for (int bi = 0; bi < peopleButtons.size(); ++bi) {
                auto row = r.removeFromTop(28).reduced(0, 2);
                if (bi < resetButtons.size()) {
                    auto * rb = resetButtons.getUnchecked(bi);
                    if (rb->isVisible()) { rb->setBounds(row.removeFromRight(64)); row.removeFromRight(4); }
                }
                peopleButtons.getUnchecked(bi)->setBounds(row);
            }
            if (peopleButtons.isEmpty()) r.removeFromTop(4);
            r.removeFromTop(6);
            auto bottom = r.removeFromBottom(40);
            stopButton.setBounds(bottom.removeFromRight(190).withSizeKeepingCentre(190, 36));
            bottom = bottom.withSizeKeepingCentre(bottom.getWidth(), 30);
            detailsButton.setBounds(bottom.removeFromLeft(110).reduced(0, 2));
            bottom.removeFromLeft(6);
            clearAdjButton.setBounds(bottom.removeFromLeft(160).reduced(0, 2));
            if (showDetails) { r.removeFromBottom(4); details.setBounds(r.removeFromBottom(detailsHeight())); }
            r.removeFromTop(4);
            status.setBounds(r);
        }

    private:
        StringArray currentPeople() const
        {
            StringArray names;
            for (int i = 0; i < proc.getNumberRemotePeers(); ++i) {
                const String n = proc.getRemotePeerUserName(i);
                if (n.isNotEmpty() && proc.getRemotePeerConnected(i) && !proc.isRemotePeerVisitor(i)) names.add(n);
            }
            return names;
        }
        void rebuildPeople()
        {
            peopleButtons.clear();
            resetButtons.clear();
            shownPeople = currentPeople();
            for (auto & n : shownPeople) {
                auto * rb = resetButtons.add(new TextButton(TRANS("Reset")));
                rb->onClick = [this, n] {
                    proc.setLeaderPersonManual(n, !proc.isLeaderPersonManual(n));
                    refresh();
                    if (onChanged) onChanged();
                };
                addChildComponent(rb);
                auto * b = peopleButtons.add(new TextButton(n));
                b->setClickingTogglesState(false);
                b->setColour(TextButton::buttonOnColourId, Colour(0xffe8a33d));
                b->setColour(TextButton::textColourOnId, Colours::black);
                b->onClick = [this, n] {
                    String summary;
                    proc.startLeaderMode(n, summary);
                    lastSummary = summary;
                    refresh();
                    if (onChanged) onChanged();
                };
                addAndMakeVisible(b);
            }
            if (shownPeople.isEmpty()) {
                auto * b = peopleButtons.add(new TextButton(TRANS("(nobody else in the room)")));
                b->setEnabled(false);
                addAndMakeVisible(b);
            }
            updateSize();
        }
        int detailsHeight() const { return 8 + 16 * (4 + jmax(1, shownPeople.size()) + 6); }
        static String pctText (float pct) { const int v = (int) std::lround(pct); return (v > 0 ? "+" : "") + String(v) + "%"; }
        static String mapMark (int from) { return from == 3 ? TRANS(" (map)") : from == 4 ? TRANS(" (line)") : String(); }
        // name button: before following, your own up / down to them; while following,
        // their group and ms from the time you play until they hear you: their own + Send Delay = total
        String personButtonText (const String & name, bool active, const String & leader, const SonobusAudioProcessor::LeadStatus & st) const
        {
            int idx = -1;
            for (int i = 0; i < proc.getNumberRemotePeers(); ++i) if (proc.getRemotePeerUserName(i) == name) { idx = i; break; }
            SonobusAudioProcessor::LatencyInfo li;
            const bool haveLi = idx >= 0 && proc.getRemotePeerLatencyInfo(idx, li) && li.isreal && !li.legacy && li.pingMs > 0.0f;
            if (!active || !st.leaderHere) {
                if (!haveLi) return name;
                return name + "  -  " + String((int) std::lround(li.outgoingMs)) + TRANS(" ms to them, ")
                       + String((int) std::lround(li.incomingMs)) + TRANS(" ms back to you");
            }
            for (auto & p : st.people) {
                if (p.name != name) continue;
                const int base = (int) std::lround(p.youToThemMs);
                const int sd = (int) std::lround(p.hearsYouMs - p.youToThemMs);
                const int tot = (int) std::lround(p.hearsYouMs);
                const String nums = String(base) + " +" + String(sd) + " = " + String(tot) + " ms";
                if (p.isLeader) return name + TRANS(" (leader)  ") + nums;
                if (p.manual) return name + TRANS(" (manual)  ") + nums;
                if (p.overLimit) return name + TRANS(" (far)  ") + nums;
                if (p.estimated) return name + TRANS(" (est.)  ") + nums + mapMark(p.leaderPathFrom);
                return name + TRANS(" (matched)  ") + nums;
            }
            return name + (name == leader ? TRANS(" (leader)") : String());
        }
        void updateSize()
        {
            setSize(showDetails ? 760 : 470, 10 + 22 + 64 + 20 + 26 + 20 + 26 + 28 + 28 + 20 + 26 + 24 + 4
                                             + jmax(1, peopleButtons.size()) * 28 + 6 + 4 + 120
                                             + (showDetails ? detailsHeight() + 4 : 0) + 40 + 10);
            resized();
        }
        static String ms (float v) { return v < 0.0f ? String("  ?") : String((int) std::lround(v)).paddedLeft(' ', 3); }
        // the ms range a % slider covers right now, e.g. "= up to 44 ms" or "= 36-44 ms"
        String rangeText (bool isMatch) const
        {
            if (!proc.isLeaderModeActive()) return {};
            const auto st = proc.getLeaderStatus();
            if (!st.leaderHere) return {};
            const float mx = isMatch ? st.matchMaxMs : st.estMaxMs;
            const float mn = isMatch ? st.matchMinMs : st.estMinMs;
            if (mx < 0.0f) return TRANS("  = everyone");
            if (st.bothWays) return "  = " + String((int) std::lround(mn)) + "-" + String((int) std::lround(mx)) + " ms";
            return TRANS("  = up to ") + String((int) std::lround(mx)) + " ms";
        }
        String detailsText() const
        {
            if (!proc.isLeaderModeActive()) return TRANS("Start following someone to see the numbers.");
            const auto st = proc.getLeaderStatus();
            if (!st.leaderHere) return TRANS("The leader isn't measured yet.");
            const String L = proc.getLeaderName();
            String t;
            t << TRANS("Your note reaches ") << L << " " << (int) std::lround(st.leaderBaseMs) << TRANS(" ms after you play it; you hear ")
              << L << " " << (int) std::lround(st.leaderToYouMs) << TRANS(" ms after ") << L << TRANS(" plays.") << "\n"
              << TRANS("You play each note ") << (int) std::lround(st.selfMs - st.leaderToYouMs) << TRANS(" ms before ") << L << TRANS(" plays it (")
              << (int) std::lround(st.selfMs) << TRANS(" ms before you hear ") << L << TRANS(" play it).") << "\n\n";
            t << String("Name").paddedRight(' ', 14) << " You->them    vs ldr  Group      " << (L.substring(0, 8) + "->them").paddedRight(' ', 15) << "SendDly  Hears you  Pad\n";
            for (auto & p : st.people) {
                const String name = p.name.substring(0, 13).paddedRight(' ', 14);
                const String grp = p.isLeader ? TRANS("leader") : p.manual ? TRANS("manual") : p.overLimit ? TRANS("far") : p.estimated ? TRANS("estimated") : TRANS("matched");
                String lead = p.estimated ? (ms(p.leaderToThemMs) + (p.leaderPathFrom == 1 ? " (ldr)" : p.leaderPathFrom == 2 ? " (thm)" : p.leaderPathFrom == 3 ? " (map)" : p.leaderPathFrom == 4 ? " (line)" : "")) : String("  -");
                const int adj = (int) std::lround(p.adjustMs);
                String sdText = String((int) std::lround(p.sendDelayMs));
                if (adj != 0) sdText << (adj > 0 ? "+" : "") << adj;
                t << name << "    " << ms(p.youToThemMs) << "    " << pctText(p.pct).paddedLeft(' ', 6) << "  " << grp.paddedRight(' ', 11)
                  << lead.paddedRight(' ', 15) << sdText.paddedLeft(' ', 7) << "  " << ms(p.hearsYouMs) << " ms  " << ms(p.padMs) << "\n";
            }
            t << "\n" << TRANS("You->them = ms from the time you play until they hear you, without Send Delay; vs ldr = compared with ") << L << "\n"
              << TRANS("Estimate: up to ") << (int) st.estPct << TRANS("%, Match: ") << (st.matchPct >= 99.95f ? TRANS("no limit") : TRANS("up to ") + String((int) st.matchPct) + "%")
              << (st.bothWays ? TRANS(" (faster or slower)") : TRANS(" (slower only)")) << TRANS("; fits both -> ") << (st.preferMatch ? TRANS("Match") : TRANS("Estimate")) << "\n"
              << L << TRANS("->them = estimated players only: ms from the time ") << L << TRANS(" plays until they hear it ((ldr)/(thm) = reported, (map)/(line) = guessed)") << "\n"
              << TRANS("SendDly = extra wait for them (35+5 = 35 from SonobusTW + 5 your own change); Pad = extra listening buffer for them") << "\n"
              << TRANS("Map guess: 1 ms per ") << (int) std::lround(st.mapKmPerMs) << " km "
              << (st.mapFrom.isEmpty() ? TRANS("(standard)") : TRANS("(from your connections to ") + st.mapFrom.joinIntoString(", ") + ")");
            return t;
        }
        void timerCallback() override
        {
            if (currentPeople() != shownPeople) rebuildPeople();
            refresh();
        }
        void refresh()
        {
            const bool active = proc.isLeaderModeActive();
            const String leader = proc.getLeaderName();
            estLabel.setText(TRANS("Estimate time to leader - players up to this % slower:") + rangeText(false), dontSendNotification);
            matchLabel.setText(TRANS("Match - players up to this % slower (100% = everyone):") + rangeText(true), dontSendNotification);
            {
                const auto stb = proc.getLeaderStatus();
                for (int bi = 0; bi < peopleButtons.size() && bi < shownPeople.size(); ++bi) {
                    auto * b = peopleButtons.getUnchecked(bi);
                    b->setToggleState(active && shownPeople[bi] == leader, dontSendNotification);
                    const String txt = personButtonText(shownPeople[bi], active, leader, stb);
                    if (b->getButtonText() != txt) b->setButtonText(txt);
                    if (bi < resetButtons.size()) {
                        auto * rb = resetButtons.getUnchecked(bi);
                        const bool show = active && stb.leaderHere && shownPeople[bi] != leader;
                        const bool manual = proc.isLeaderPersonManual(shownPeople[bi]);
                        const String rt = manual ? TRANS("Auto") : TRANS("Reset");
                        if (rb->getButtonText() != rt) rb->setButtonText(rt);
                        rb->setTooltip(manual ? TRANS("Hand them back to Follow the Leader.")
                                              : TRANS("Put their Send Delay and buffer back to the regular numbers (from before following) and leave them to you: Follow the Leader won't change them, only you do (their Send Delay / jitter buffer)."));
                        rb->setColour(TextButton::buttonColourId, manual ? Colour(0xff2b5a3a) : Colour(0xff3a3a3a));
                        if (rb->isVisible() != show) { rb->setVisible(show); layoutPending = true; }
                    }
                }
                if (layoutPending) { layoutPending = false; resized(); }
            }
            stopButton.setEnabled(active);
            stopButton.setColour(TextButton::buttonColourId, active ? Colour(0xffe0552b) : Colour(0xff3a3a3a));
            stopButton.setColour(TextButton::textColourOffId, active ? Colours::white : Colours::grey);
            stopButton.setAlpha(active ? 1.0f : 0.6f);
            String t;
            if (!active) {
                t = lastSummary.isNotEmpty() ? lastSummary : TRANS("Not following anyone.");
            } else {
                const auto st = proc.getLeaderStatus();
                if (!st.leaderHere) t << leader << TRANS(" isn't in the room right now - your settings stay as they are.");
                else {
                    StringArray est, match, over, man;
                    for (auto & p : st.people) {
                        if (p.isLeader) continue;
                        if (p.manual) man.add(p.name);
                        else if (p.overLimit) over.add(p.name);
                        else if (p.estimated) est.add(p.name);
                        else match.add(p.name);
                    }
                    t << TRANS("Following ") << leader << ". " << leader << TRANS(" hears you ") << (int) std::lround(st.targetMs) << TRANS(" ms after you play")
                      << (st.extraMs >= 0.5f ? " (" + leader + " +" + String((int) std::lround(st.extraMs)) + TRANS(" ms, to fit someone slower)") : String())
                      << ". " << TRANS("You hear yourself ") << (int) std::lround(st.selfMs) << TRANS(" ms after you play - line up with ") << leader << ".\n";
                    if (!match.isEmpty()) t << TRANS("Matched (hear you with ") << leader << "): " << match.joinIntoString(", ") << ". ";
                    if (!est.isEmpty()) t << TRANS("Estimated (hear you when they hear ") << leader << "): " << est.joinIntoString(", ") << ". ";
                    if (!over.isEmpty()) t << TRANS("Far (get your head start, hear you about with ") << leader << "): " << over.joinIntoString(", ") << ". ";
                    if (!man.isEmpty()) t << TRANS("Manual (yours to set): ") << man.joinIntoString(", ") << ". ";
                    if (!st.misses.isEmpty()) {
                        StringArray parts;
                        for (auto & m : st.misses) parts.add(m.name + " " + String((int) std::lround(m.lateMs)) + TRANS(" ms late") + (m.guessed ? TRANS(" (guess)") : String()));
                        t << "\n" << TRANS("Not fully in time (Max cushion too small): ") << parts.joinIntoString(", ") << ".";
                    }
                }
            }
            if (active) {
                const auto st2 = proc.getLeaderStatus();
                if (!st2.adjustments.isEmpty()) {
                    StringArray a;
                    for (auto & x : st2.adjustments) { const int v = (int) std::lround(x.ms); a.add(x.name + " " + (v > 0 ? "+" : "") + String(v) + " ms"); }
                    t << "\n" << TRANS("Your adjustments: ") << a.joinIntoString(", ");
                }
                clearAdjButton.setEnabled(!st2.adjustments.isEmpty());
            }
            else clearAdjButton.setEnabled(false);
            status.setText(t, dontSendNotification);
            if (showDetails) details.setText(detailsText(), dontSendNotification);
        }

        SonobusAudioProcessor & proc;
        std::function<void()> onChanged;
        Label title, help, estLabel, matchLabel, countLabel, preferLabel, maxLabel, status;
        Slider estSlider, matchSlider, maxSlider;
        ComboBox countChoice, preferChoice;
        struct BoldLnf : public LookAndFeel_V4 {
            Font getTextButtonFont (TextButton &, int h) override { return Font(jmin(17.0f, h * 0.55f), Font::bold); }
        } boldLnf;
        TextButton stopButton, detailsButton, clearAdjButton;
        ToggleButton guessToggle;
        Label details;
        bool showDetails = false;
        OwnedArray<TextButton> peopleButtons;
        OwnedArray<TextButton> resetButtons;   // Reset (manual) / Auto, next to each name
        bool layoutPending = false;
        StringArray shownPeople;
        String lastSummary;
    };
}

// SonobusTW (TW133): a theme's colour flag, shown under the Connect button (Canadian theme only)
struct TwThemeFlag : public Component
{
    TwThemeFlag() { setInterceptsMouseClicks(false, false); }
    void refresh()
    {
        const String svg = TwTheme::flagSvg();
        if (svg != mSvg) {
            mSvg = svg;
            mFlag.reset();
            if (svg.isNotEmpty()) if (auto xml = XmlDocument::parse(svg)) mFlag = Drawable::createFromSVG(*xml);
        }
        setVisible(mFlag != nullptr);
        repaint();
    }
    bool hasFlag() const { return mFlag != nullptr; }
    void paint (Graphics & g) override
    {
        if (!mFlag) return;
        // 4:3 like the artwork, as tall as the row, centred
        const float h = (float) getHeight() - 2.0f, w = h * 4.0f / 3.0f;
        auto r = juce::Rectangle<float>(w, h).withCentre(getLocalBounds().toFloat().getCentre());
        {
            Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(r.toNearestInt());
            mFlag->drawWithin(g, r, RectanglePlacement::stretchToFit, 1.0f);
        }
        g.setColour(Colour(0x55000000));
        g.drawRect(r, 1.0f);   // a thin edge, so the white shows on the white theme
    }
    String mSvg;
    std::unique_ptr<Drawable> mFlag;
};

SonobusAudioProcessorEditor::SonobusAudioProcessorEditor (SonobusAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p),  sonoLookAndFeel(p.getUseUniversalFont()), sonoSliderLNF(13), smallLNF(14), teensyLNF(11), panSliderLNF(12)
{
    if (p.getUseUniversalFont()) {
#if JUCE_ANDROID
        SonoLookAndFeel::setFontScale(1.0f);
#elif JUCE_WINDOWS
        SonoLookAndFeel::setFontScale(1.35f);
#else
        SonoLookAndFeel::setFontScale(1.25f);
#endif
    }
    else {
        SonoLookAndFeel::setFontScale(1.0f);
    }

    LookAndFeel::setDefaultLookAndFeel(&sonoLookAndFeel);
    // SonobusTW: your theme (Options > Theme)
    TwTheme::setCurrent(processor.getThemeId());
    TwTheme::syncRushFonts();   // TW205/TW209: Rush's text font
    TwTheme::hueShift() = processor.getThemeHue() / 360.0f;
    TwTheme::setUserPicture(processor.getBgPicture(), processor.getBgPictureOpacity(), processor.getBgPictureSize(), processor.getBgPictureBlur());
    SonoLookAndFeel::applyThemeToAll();
    
    sonoLookAndFeel.setUsingNativeAlertWindows(true);

    mSettingsFolder = processor.getSupportDir();

    setupLocalisation(processor.getLanguageOverrideCode());

    sonoLookAndFeel.setLanguageCode(mActiveLanguageCode, processor.getUseUniversalFont());
    sonoSliderLNF.setLanguageCode(mActiveLanguageCode, processor.getUseUniversalFont());
    smallLNF.setLanguageCode(mActiveLanguageCode, processor.getUseUniversalFont());
    teensyLNF.setLanguageCode(mActiveLanguageCode, processor.getUseUniversalFont());
    panSliderLNF.setLanguageCode(mActiveLanguageCode, processor.getUseUniversalFont());

    setColour (nameTextColourId, Colour::fromFloatRGBA(1.0f, 1.0f, 1.0f, 0.9f));
    setColour (selectedColourId, Colour::fromFloatRGBA(0.0f, 0.4f, 0.8f, 0.5f));
    setColour (separatorColourId, Colour::fromFloatRGBA(0.3f, 0.3f, 0.3f, 0.3f));

    mWorkPool = std::make_unique<ThreadPool>(1);
    
    sonoSliderLNF.textJustification = Justification::centredRight;
    sonoSliderLNF.sliderTextJustification = Justification::centredRight;
    
    
    Array<AooServerConnectionInfo> recents;
    processor.getRecentServerConnectionInfos(recents);
    if (recents.size() > 0) {
        currConnectionInfo = recents.getReference(0);
    }
    else {
        // defaults
        currConnectionInfo.groupName = "";
        String username = processor.getCurrentUsername();

        if (username.isEmpty()) {
#if JUCE_IOS
            //String username = SystemStats::getFullUserName(); //SystemStats::getLogonName();
            username = SystemStats::getComputerName(); //SystemStats::getLogonName();
#else
            username = SystemStats::getFullUserName(); //SystemStats::getLogonName();
            //if (username.length() > 0) username = username.replaceSection(0, 1, username.substring(0, 1).toUpperCase());
#endif
        }
        if (username.isEmpty()) { // fallback
            username = SystemStats::getComputerName();
        }
        
        currConnectionInfo.userName = username.trim();

        currConnectionInfo.serverHost = DEFAULT_SERVER_HOST;
        currConnectionInfo.serverPort = DEFAULT_SERVER_PORT;
    }

    String lastusername = processor.getCurrentUsername().trim();
    if (lastusername.isNotEmpty()) {
        currConnectionInfo.userName = lastusername;
    }

    mTitleLabel = std::make_unique<TwTitleLabel>("title", TRANS("SonobusTW"));
    twSetTitleFont();   // TW205 (Rush: Ultra)
    mTitleLabel->setAccessible(false);
    mTitleLabel->setColour(Label::textColourId, TwTheme::title()); // Classic: green, matches the SonobusTW icon
    mTitleLabel->setInterceptsMouseClicks(true, false);
    mTitleLabel->addMouseListener(this, false);

    mTitleImage = std::make_unique<ImageComponent>("title");
    mTitleImage->setImage(ImageCache::getFromMemory(BinaryData::sonobus_logo_96_png, BinaryData::sonobus_logo_96_pngSize));
    mTitleImage->setInterceptsMouseClicks(true, false);
    mTitleImage->addMouseListener(this, false);

    
    mMainGroupLabel = std::make_unique<Label>("group", "");
    mMainGroupLabel->setJustificationType(Justification::centredLeft);
    mMainGroupLabel->setFont(16);
    mMainGroupLabel->setEnabled(false);
    mMainGroupLabel->setTitle(TRANS("Group Name"));


    mMainUserLabel = std::make_unique<Label>("user", "");
    mMainUserLabel->setJustificationType(Justification::centredLeft);
    mMainUserLabel->setTitle(TRANS("Your Name"));
    mMainUserLabel->setFont(14);
    mMainUserLabel->setEnabled(false);
    // SonobusTW: click your name to change it while in a group
    mMainUserLabel->setTooltip(TRANS("Click to change your name"));
    mMainUserLabel->setMouseCursor(MouseCursor::PointingHandCursor);
    mMainUserLabel->addMouseListener(this, false);
    mMainUserLabel->setInterceptsMouseClicks(true, false);   // plain labels pass clicks through to the link button behind
    mMainUserBadge = std::make_unique<IdentityBadge>();
    mMainUserBadge->attachTo(*mMainUserLabel);   // filled in once you're in a group (updateState)

    mMainPeerLabel = std::make_unique<Label>("peers", "");
    mMainPeerLabel->setTitle(TRANS("User Count"));
    mMainPeerLabel->setJustificationType(Justification::centred);
    mMainPeerLabel->setFont(18);
    mMainPeerLabel->setEnabled(false);

    mMainMessageLabel = std::make_unique<Label>("mesg", "");
    mMainMessageLabel->setJustificationType(Justification::centred);
    mMainMessageLabel->setFont(20);

    mMainPersonImage = std::make_unique<ImageComponent>();
    mMainPersonImage->setImage(ImageCache::getFromMemory(BinaryData::person_png, BinaryData::person_pngSize));
    mMainGroupImage = std::make_unique<ImageComponent>();
    mMainGroupImage->setImage(ImageCache::getFromMemory(BinaryData::people_png, BinaryData::people_pngSize));
    mMainPersonImage->setInterceptsMouseClicks(false, false);
    mMainGroupImage->setInterceptsMouseClicks(false, false);
    mMainPersonImage->setAccessible(false);
    mMainGroupImage->setAccessible(false);


    mPeerLayoutFullButton = std::make_unique<SonoDrawableButton>("peerfull", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    std::unique_ptr<Drawable> fullimg(Drawable::createFromImageData(BinaryData::dispfull_svg, BinaryData::dispfull_svgSize));
    mPeerLayoutFullButton->setImages(fullimg.get());
    mPeerLayoutFullButton->addListener(this);
    mPeerLayoutFullButton->setClickingTogglesState(false);
    mPeerLayoutFullButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mPeerLayoutFullButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    mPeerLayoutFullButton->setColour(SonoTextButton::outlineColourId, Colours::transparentBlack);
    mPeerLayoutFullButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mPeerLayoutFullButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mPeerLayoutFullButton->setTitle(TRANS("Detailed View"));
    mPeerLayoutFullButton->setTooltip(TRANS("Shows full information for connected users"));
    mPeerLayoutFullButton->setConnectedEdges(Button::ConnectedOnLeft);
    mPeerLayoutFullButton->setRadioGroupId(PeerLayoutRadioGroupId);

    mPeerLayoutMinimalButton = std::make_unique<SonoDrawableButton>("peermin", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    std::unique_ptr<Drawable> minimg(Drawable::createFromImageData(BinaryData::dispminimal_svg, BinaryData::dispminimal_svgSize));
    mPeerLayoutMinimalButton->setImages(minimg.get());
    mPeerLayoutMinimalButton->addListener(this);
    mPeerLayoutMinimalButton->setClickingTogglesState(false);
    mPeerLayoutMinimalButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mPeerLayoutMinimalButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    mPeerLayoutMinimalButton->setColour(SonoTextButton::outlineColourId, Colours::transparentBlack);
    mPeerLayoutMinimalButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mPeerLayoutMinimalButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mPeerLayoutMinimalButton->setTooltip(TRANS("Shows minimal information for connected users"));
    mPeerLayoutMinimalButton->setTitle(TRANS("Minimal View"));
    mPeerLayoutMinimalButton->setConnectedEdges(Button::ConnectedOnRight);
    mPeerLayoutMinimalButton->setRadioGroupId(PeerLayoutRadioGroupId);


    mInGainSlider     = std::make_unique<Slider>(Slider::LinearHorizontal,  Slider::TextBoxAbove);
    mInGainSlider->setName("ingain");
    mInGainSlider->setTitle(TRANS("In Level"));
    mInGainSlider->setSliderSnapsToMousePosition(processor.getSlidersSnapToMousePosition());
    mInGainSlider->setTextBoxIsEditable(true);
    mInGainSlider->setScrollWheelEnabled(false);


    mInMixerButton = std::make_unique<TextButton>("mix");
    mInMixerButton->setButtonText(TRANS("INPUT MIXER"));
    mInMixerButton->setLookAndFeel(&smallLNF);
    mInMixerButton->addListener(this);
    mInMixerButton->setClickingTogglesState(true);
    mInMixerButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.1, 0.3, 0.4, 1.0));
    mInMixerButton->setTooltip(TRANS("This button shows/hides the Input Mixer where you can organize your audio input levels, panning, and effects before your signal is sent out. You can also control how you monitor yourself."));

    mInMuteButton = std::make_unique<TextButton>("mute");
    mInMuteButton->setButtonText(TRANS("MUTE"));
    mInMuteButton->setLookAndFeel(&smallLNF);
    mInMuteButton->addListener(this);
    mInMuteButton->setClickingTogglesState(true);
    mInMuteButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.6, 0.3, 0.1, 1.0));
    mInMuteButton->setTooltip(TRANS("Mutes your input preventing everyone from hearing you, without any indicator"));
    mInMonMuteAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMainInMute, *mInMuteButton);

    mInSoloButton = std::make_unique<TextButton>("solo");
    mInSoloButton->setButtonText(TRANS("SOLO"));
    mInSoloButton->setLookAndFeel(&smallLNF);
    mInSoloButton->addListener(this);
    mInSoloButton->setClickingTogglesState(true);
    mInSoloButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(1.0, 1.0, 0.6, 0.7f));
    mInSoloButton->setColour(TextButton::textColourOnId, Colours::darkblue);

    mInSoloButton->setTooltip(TRANS("Listen to only yourself, and other soloed users. Alt-click to exclusively solo yourself."));
    mInMonSoloAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMainMonitorSolo, *mInSoloButton);

    // SonobusTW: Jamulus Mode toggle
    mJamulusButton = std::make_unique<TextButton>("jamulus");
    mJamulusButton->setButtonText(TRANS("JAMUL"));   // TW251: shorter (was JAMULUS), so the button is narrower
    mJamulusButton->setTitle(TRANS("Jamulus Mode"));
    mJamulusButton->setLookAndFeel(&smallLNF);
    mJamulusButton->setColour(TextButton::buttonOnColourId, Colour(0xff48f773).withAlpha(0.85f));
    mJamulusButton->setColour(TextButton::textColourOnId, Colours::black);
    mJamulusButton->setTooltip(TRANS("Jamulus Mode: you hear everyone, including yourself, with the same delay, and everyone hears you with that delay too - like playing through a Jamulus server. Turn off your audio interface's direct monitoring while it's on."));
    mJamulusButton->onClick = [this]() { toggleJamulusMode(); };

    mLeaderButton = std::make_unique<TextButton>("leader");
    mLeaderButton->setButtonText(TRANS("FOL LDR"));   // TW251: shorter (was FLW Leader), so the button is narrower
    mLeaderButton->setTitle(TRANS("Leader mode"));
    mLeaderButton->setLookAndFeel(&smallLNF);
    mLeaderButton->setColour(TextButton::buttonOnColourId, Colour(0xffe8a33d));
    mLeaderButton->setColour(TextButton::textColourOnId, Colours::black);
    mLeaderButton->setTooltip(TRANS("Leader: pick someone to follow - you hear yourself as late as their sound reaches you (so you play ahead), and everyone else hears you right with them."));
    mLeaderButton->onClick = [this]() { showLeaderPanel(); };

    // the Chart card always starts closed (even if it was open when SonobusTW was last closed)
    processor.setSongCardShown(false);

    mSongButton = std::make_unique<TextButton>("song");
    mSongButton->setButtonText(String(CharPointer_UTF8("\xe2\x99\xab ")) + TRANS("Call Song"));
    mSongButton->setTitle(TRANS("Now Playing"));
    mSongButton->setLookAndFeel(&smallLNF);
    mSongButton->setTooltip(TRANS("Charts: call a song - look it up in a song list (Ultimate Guitar, Lounge Songs, 305Keepers...), everyone in the room sees it and its chart pops up for everyone."));
    mSongButton->setColour(TextButton::buttonOnColourId, Colour(0xffe8a33d));
    mSongButton->setColour(TextButton::textColourOnId, Colours::black);
    mSongButton->getProperties().set("twTextScale", 1.2);     // TW251: Charts stands out - bigger text
    mSongButton->getProperties().set("twBoldOutline", true);  //        and a stronger outline
    // TW154: Charts opens the Call a song box right away (the song card shows by itself when a
    // song is called; its x hides it)
    mSongButton->onClick = [this]() { showSongPanel(); };
    mSongBanner = std::make_unique<SongBanner>();
    mSongBanner->proc = &processor;
    mSongBanner->onClick = [this]() { showSongPanel(); };
    mSongBanner->onNext = [this]() { callNextFromSetList(); };   // TW270
    mSongBanner->onWantsHeight = [this] { updateLayout(); resized(); };   // TW322 (the card's height is set in updateLayout)
    mSongBanner->onTrust = [this] (const SonobusAudioProcessor::SongCard & n) { processor.trustSongCaller(n.by); };   // TW317
    mSongBanner->onClose = [this]() {
        processor.setSongCardShown(false);
        // TW297: the "Next" card (no song called, songs in your set-list) hides too - until a song is called or the set-list changes
        mNextHiddenAtSong = processor.getSongChangeCount();
        mNextHiddenAtSetList = processor.getSetListChangeCount();
        std::cout << "CHART card x pressed" << std::endl;
        mSongShownChange = -1;   // redo the card
        updateSongBanner();
    };
    // TW174: charts in your web browser or the SonobusTW Chart window; the card's button follows the window
    ChartView::inApp() = processor.getChartsInApp();
    ChartView::scrollPages() = processor.getChartScrollPages();   // TW200
    ChartView::supportDir() = processor.getSupportDir();   // TW216: where remembered not-secure websites are kept
    // TW320: whose charts pop up - remembered by name in their own file, saved the moment you tick someone
    mPopUpLoadedFor = processor.getCurrentUsername();
    processor.loadPopUpFrom(StringArray::fromLines(popUpFromFile(mPopUpLoadedFor).loadFileAsString()));
    processor.onPopUpFromChanged = [this] (const StringArray & names) {
        const File f = popUpFromFile(processor.getCurrentUsername());
        if (f != File()) f.replaceWithText(names.joinIntoString("\n"));
    };
    ChartView::otherScreen() = processor.getChartOtherScreen();   // TW254
    if (processor.getChartTablet()) TabletChart::server().start();   // TW261
    SongSearch::ugPro() = processor.getUgPro();   // TW286
    SongSearch::ugSonglists() = processor.getUgSonglists();   // TW296
    TabletAdb::enabled() = processor.getTabletCloseUg() && processor.getChartTablet();   // TW294
    { const ScopedLock sl(TabletAdb::lock()); TabletAdb::savedAddress() = processor.getTabletAdbAddress(); }
    TabletAdb::onFoundAddress() = [&proc = processor] (const String & a) { proc.setTabletAdbAddress(a); };   // TW300: remembered for next time
    ChartView::personalLink() = [] (const String & url, const String & title, std::function<void(const String &)> done) { SongSearch::personalLink(url, title, done); };
    // TW304: "find <song>" heard: Call a song opens with that song in the box (its search runs)
    TwVoice::onFind() = [this] (const String & song) {
        showSongPanel();
        if (SongWindow::isOpen() && SongWindow::window()->panel() != nullptr) { SongWindow::window()->panel()->sayTitle(song); TwVoice::listenForView(30); }
    };
    // TW305: "view" said soon after: Call a song's green button
    TwVoice::onView() = [] { if (SongWindow::isOpen() && SongWindow::window()->panel() != nullptr) SongWindow::window()->panel()->sayView(); };
    // TW312: "close chart" said: the called song's chart closes (Chart window, or its web browser tab) and
    // Call a song comes back (as you left it, if you called the song from there)
    TwVoice::onCloseChart() = [this] {
        const bool window = ChartView::isOpen();
        const bool browserTab = ! ChartView::inApp() && ChartView::lastBrowserChart().isNotEmpty();
        const bool tablet = TabletChart::server().running();
        if (! window && ! browserTab && ! tablet) { std::cout << "SONGSEARCH voice: \"close chart\" - no chart is showing" << std::endl; return; }
        std::cout << "SONGSEARCH voice: \"close chart\" - closing " << (window ? "the Chart window" : browserTab ? "its web browser tab" : "nothing (it's on the tablet)") << std::endl;
        if (window) ChartView::close();
        else if (browserTab) ChartView::replaceBrowserChart({});
        Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
        MessageManager::callAsync([safeThis] {   // (after the Chart window's own "closed": it may have brought Call a song back already)
            if (! safeThis) return;
            if (! SongWindow::isOpen() && safeThis->mSongResumePending) safeThis->resumeSongPanel();
            if (! SongWindow::isOpen()) safeThis->showSongPanel();
            else SongWindow::front();
        });
    };
    TwVoice::onChoice() = [] (int n) { if (SongWindow::isOpen() && SongWindow::window()->panel() != nullptr) SongWindow::window()->panel()->sayChoice(n); };   // TW311
    TwVoice::findHints() = [&proc = processor] {
        StringArray t;
        const auto log = proc.getSongLog();
        for (int i = log.size(); --i >= 0 && t.size() < 100;) t.addIfNotAlreadyThere(log.getReference(i).title.upToFirstOccurrenceOf(" - ", false, false).trim());
        t.removeEmptyStrings();
        return t;
    };
    TwVoice::setLanguage(processor.getVoiceLanguage());   // TW318
    if (processor.getVoiceFind()) TwVoice::setFindListening(true);
    ChartView::mainWindowArea() = [this]() { return getScreenBounds(); };
    ChartView::onChanged() = [this]() { if (mSongBanner) mSongBanner->updateChartButton(); };
    // TW219: a chart clicked on a web page in the Chart window: called for everyone, with its name in Now Playing
    // TW223: closing the chart of a song you called from Call a song opens that window again, as you left it
    ChartView::onClosed() = [this]() { if (mSongResumePending && mSongResumeInApp) resumeSongPanel(); };
    // TW226: a song clicked on a songlist page whose songs each have their own page (openjazzbook, realbook.site):
    // called for everyone, its name in Now Playing (the Chart window is already going there)
    ChartView::onFollowed() = [this] (const String & url, const String & from) {
        Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
        Thread::launch([safeThis, url, from] {
            const auto l = SongSearch::cachedListing(from);
            if (!l.songPages) return;
            String name;
            for (auto & m : l.files) if (ChartView::linkKey(m.url) == ChartView::linkKey(url)) { name = m.title; break; }
            if (name.isEmpty()) return;
            MessageManager::callAsync([safeThis, url, name] {
                if (!safeThis) return;
                SonobusAudioProcessor::SongCard c;
                c.title = name.substring(0, 120);
                c.link = url;
                c.openAll = true;
                safeThis->processor.callSong(c);
                ChartView::last().title = c.title;
                if (auto & w = ChartView::window()) w->setName(TRANS("SonobusTW Chart") + " - " + c.title);
                std::cout << "SONGSEARCH calling \"" << c.title << "\" clicked on the songlist page " << url << std::endl;
            });
        });
    };
    ChartView::onPick() = [this] (const String & title, const String & link) {
        SonobusAudioProcessor::SongCard c;
        c.title = title.isNotEmpty() ? title.substring(0, 120) : SonobusAudioProcessor::SongCard::titleFromLink(link);
        c.link = link;
        c.openAll = true;
        processor.callSong(c);
        std::cout << "SONGSEARCH calling \"" << c.title << "\" clicked on the chart page " << link << std::endl;
        ChartView::open(SonobusAudioProcessor::SongCard::cleanLink(link), c.title);
    };
    // TW179: lots of chart tabs piling up in the web browser: offer the Chart window (once a session)
    ChartView::onManyTabs() = [this]() {
        if (ChartView::inApp()) return;
        auto opts = MessageBoxOptions().withIconType(MessageBoxIconType::InfoIcon)
            .withTitle(TRANS("Lots of chart tabs"))
            .withMessage(TRANS("10 song charts have opened in your web browser this session - each one in its own tab, and they stay open until you close them. "
                               "Many open tabs can slow your computer down.\n\n"
                               "Close the old chart tabs, or switch to the SonobusTW Chart window: it shows each new chart in the same window, so nothing piles up. "
                               "(You can change this any time in the Song window: \"Show charts in\".)"))
            .withButton(TRANS("Use the Chart window"))
            .withButton(TRANS("Keep my web browser"))
            .withAssociatedComponent(this);
        Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
        AlertWindow::showAsync(opts, [safeThis] (int result) {
            std::cout << "CHART tabs reminder answered: " << (result == 1 ? "Use the Chart window" : "Keep my web browser") << std::endl;
            if (result != 1 || !safeThis) return;
            safeThis->processor.setChartsInApp(true);
            ChartView::inApp() = true;
            ChartView::changed();
        });
    };

    mJamulusMenuButton = std::make_unique<TextButton>(CharPointer_UTF8("\xe2\x96\xbe"));   // small down arrow
    mJamulusMenuButton->setTitle(TRANS("Jamulus Mode delay set by"));
    mJamulusMenuButton->setLookAndFeel(&smallLNF);
    mJamulusMenuButton->setTooltip(TRANS("Jamulus Mode choices: who is the server, or everyone equal - and taking extra delay so others have less."));
    mJamulusMenuButton->onClick = [this]() { showJamulusMenu(); };
    mJamVolunteerMark = std::make_unique<JamVolunteerMark>();
    mJamulusButton->addChildComponent(mJamVolunteerMark.get());


    mMonDelayButton = std::make_unique<TextButton>("mondel");
    mMonDelayButton->setButtonText(TRANS("MON DELAY"));
    mMonDelayButton->setLookAndFeel(&smallLNF);
    mMonDelayButton->addListener(this);
    mMonDelayButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.6, 1.0, 0.6, 0.7f));
    mMonDelayButton->setColour(TextButton::textColourOnId, Colours::darkblue);
    mMonDelayButton->setTooltip(TRANS("Control additional self-monitoring delay, which can help mitigate synchronization with others"));

    
    mMainMuteButton = std::make_unique<SonoDrawableButton>("sendmute", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> sendallowimg(Drawable::createFromImageData(BinaryData::mic_svg, BinaryData::mic_svgSize));
    std::unique_ptr<Drawable> senddisallowimg(Drawable::createFromImageData(BinaryData::mic_disabled_svg, BinaryData::mic_disabled_svgSize));
    mMainMuteButton->setTitle(TRANS("Send Mute"));
    mMainMuteButton->setImages(sendallowimg.get(), nullptr, nullptr, nullptr, senddisallowimg.get());
    mMainMuteButton->addListener(this);
    mMainMuteButton->setClickingTogglesState(true);
    mMainMuteButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mMainMuteButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    mMainMuteButton->setColour(SonoTextButton::outlineColourId, Colours::transparentBlack);
    mMainMuteButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mMainMuteButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mMainMuteButton->setTooltip(TRANS("Silences your Input, none of your audio (including file playback) will be sent to users and they will see a muted indicator"));

    mMainRecvMuteButton = std::make_unique<SonoDrawableButton>("recvmute", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> recvallowimg(Drawable::createFromImageData(BinaryData::hearothers_svg, BinaryData::hearothers_svgSize));
    std::unique_ptr<Drawable> recvdisallowimg(Drawable::createFromImageData(BinaryData::muteothers_svg, BinaryData::muteothers_svgSize));
    mMainRecvMuteButton->setImages(recvallowimg.get(), nullptr, nullptr, nullptr, recvdisallowimg.get());
    mMainRecvMuteButton->addListener(this);
    mMainRecvMuteButton->setClickingTogglesState(true);
    mMainRecvMuteButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mMainRecvMuteButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    mMainRecvMuteButton->setColour(SonoTextButton::outlineColourId, Colours::transparentBlack);
    mMainRecvMuteButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mMainRecvMuteButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mMainRecvMuteButton->setTooltip(TRANS("Mutes/Unmutes all users, no audio data will be received when users are muted"));
    mMainRecvMuteButton->setTitle(TRANS("Mute All Others"));

    mMainPushToTalkButton = std::make_unique<SonoDrawableButton>("ptt", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> pttimg(Drawable::createFromImageData(BinaryData::mic_pointing_svg, BinaryData::mic_pointing_svgSize));
    std::unique_ptr<Drawable> pttonimg(Drawable::createFromImageData(BinaryData::speaker_disabled_svg, BinaryData::speaker_disabled_svgSize));
    mMainPushToTalkButton->setImages(pttimg.get()/*, nullptr, pttonimg.get()*/);
    mMainPushToTalkButton->addMouseListener(this, false);
    mMainPushToTalkButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mMainPushToTalkButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    mMainPushToTalkButton->setColour(SonoTextButton::outlineColourId, Colours::transparentBlack);
    mMainPushToTalkButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mMainPushToTalkButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mMainPushToTalkButton->setTitle(TRANS("Push To Talk"));
    String pttmessage = TRANS("When pressed, mutes others and unmutes you momentarily (push to talk).");
#if !(JUCE_IOS || JUCE_ANDROID)
    pttmessage += TRANS(" Use the 'T' key as a shortcut.");
#endif
    mMainPushToTalkButton->setTooltip(pttmessage);
    
    mMetContainer = std::make_unique<Component>();
    mEffectsContainer = std::make_unique<Component>();

    
    
    mMetButtonBg = std::make_unique<DrawableRectangle>();
    mMetButtonBg->setCornerSize(Point<float>(8,8));
    mMetButtonBg->setFill (Colour::fromFloatRGBA(0.0, 0.0, 0.0, 1.0));
    mMetButtonBg->setStrokeFill (Colour::fromFloatRGBA(0.5, 0.5, 0.5, 0.25));
    mMetButtonBg->setStrokeThickness(0.5);
    TwTheme::registerBg(*mMetButtonBg);   // SonobusTW: follows the theme

    mDragDropBg = std::make_unique<DrawableRectangle>();
    mDragDropBg->setFill (Colour::fromFloatRGBA(0.5, 0.5, 0.5, 0.2));
    TwTheme::registerBg(*mDragDropBg);   // SonobusTW: follows the theme

    mFileAreaBg = std::make_unique<DrawableRectangle>();
    mFileAreaBg->setCornerSize(Point<float>(8,8));
    mFileAreaBg->setFill (Colour::fromFloatRGBA(0.04, 0.04, 0.04, 1.0));
    mFileAreaBg->setStrokeFill (Colour::fromFloatRGBA(0.5, 0.5, 0.5, 0.25));
    mFileAreaBg->setStrokeThickness(0.5);
    TwTheme::registerBg(*mFileAreaBg);   // SonobusTW: follows the theme
    
    
    mMetEnableButton = std::make_unique<SonoDrawableButton>("metenable", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> metimg(Drawable::createFromImageData(BinaryData::met_svg, BinaryData::met_svgSize));
    mMetEnableButton->setImages(metimg.get(), nullptr, nullptr, nullptr, nullptr);
    mMetEnableButton->addListener(this);
    mMetEnableButton->setClickingTogglesState(true);
    mMetEnableButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mMetEnableButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    mMetEnableButton->setTooltip(TRANS("Metronome On/Off"));
    mMetEnableButton->setTitle(TRANS("Metronome"));

    
    mMetConfigButton = std::make_unique<SonoDrawableButton>("metconf", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> metcfgimg(Drawable::createFromImageData(BinaryData::dots_svg, BinaryData::dots_svgSize));
    mMetConfigButton->setImages(metcfgimg.get(), nullptr, nullptr, nullptr, nullptr);
    mMetConfigButton->addListener(this);
    mMetConfigButton->setColour(TextButton::buttonOnColourId, Colours::transparentBlack);
    mMetConfigButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    auto metoptstr = TRANS("Metronome Options");
    mMetConfigButton->setTooltip(metoptstr);
    mMetConfigButton->setTitle(metoptstr);

    mMetTempoSlider     = std::make_unique<Slider>(Slider::RotaryHorizontalVerticalDrag,  Slider::TextBoxAbove);
    mMetTempoSlider->setName("mettempo");
    mMetTempoSlider->setTitle(TRANS("Tempo"));
    mMetTempoSlider->setSliderSnapsToMousePosition(false);
    mMetTempoSlider->setScrollWheelEnabled(false);
    configKnobSlider(mMetTempoSlider.get());
    mMetTempoSlider->setTextBoxStyle(Slider::TextBoxAbove, true, 80, 18);
    mMetTempoSlider->setTextBoxIsEditable(true);
    mMetTempoSlider->setWantsKeyboardFocus(true);

    
    mMetLevelSlider     = std::make_unique<Slider>(Slider::RotaryHorizontalVerticalDrag,  Slider::NoTextBox);
    mMetLevelSlider->setName("metvol");
    mMetLevelSlider->setTitle(TRANS("Metronome Level"));
    mMetLevelSlider->setSliderSnapsToMousePosition(false);
    mMetLevelSlider->setScrollWheelEnabled(false);
    configKnobSlider(mMetLevelSlider.get());
    mMetLevelSlider->setTextBoxStyle(Slider::TextBoxAbove, true, 80, 18);
    mMetLevelSlider->setTextBoxIsEditable(true);
    mMetLevelSlider->setWantsKeyboardFocus(true);

    mMetLevelSliderLabel = std::make_unique<Label>(SonobusAudioProcessor::paramDry, TRANS("Level"));
    configLabel(mMetLevelSliderLabel.get(), false);
    mMetLevelSliderLabel->setJustificationType(Justification::centred);
    mMetLevelSliderLabel->setAccessible(false);


    mMetTempoSliderLabel = std::make_unique<Label>(SonobusAudioProcessor::paramDry, TRANS("Tempo"));
    configLabel(mMetTempoSliderLabel.get(), false);
    mMetTempoSliderLabel->setJustificationType(Justification::centred);
    mMetTempoSliderLabel->setAccessible(false);

    mMetSendButton = std::make_unique<SonoDrawableButton>("sendmute", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    std::unique_ptr<Drawable> metsendimg(Drawable::createFromImageData(BinaryData::send_group_svg, BinaryData::send_group_svgSize));
    mMetSendButton->setImages(metsendimg.get(), nullptr, nullptr, nullptr, nullptr);
    mMetSendButton->addListener(this);
    mMetSendButton->setClickingTogglesState(true);
    mMetSendButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.2, 0.5, 0.7, 0.65));
    mMetSendButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    auto sendmetstr = TRANS("Send Metronome to All");
    mMetSendButton->setTooltip(sendmetstr);
    mMetSendButton->setTitle(sendmetstr);

    mMetSyncButton = std::make_unique<TextButton>("metsync");
    mMetSyncButton->setButtonText(TRANS("Sync to Host"));
    mMetSyncButton->setLookAndFeel(&smallLNF);
    mMetSyncButton->setClickingTogglesState(true);
    //mMetSyncButton->addListener(this);
    mMetSyncButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.6, 1.0, 0.6, 0.7f));
    mMetSyncButton->setColour(TextButton::textColourOnId, Colours::darkblue);
    mMetSyncButton->setTooltip(TRANS("Synchronize metronome tempo with plugin host"));

    mMetSyncFileButton = std::make_unique<TextButton>("metsync");
    mMetSyncFileButton->setButtonText(TRANS("Sync with File"));
    mMetSyncFileButton->setLookAndFeel(&smallLNF);
    mMetSyncFileButton->setClickingTogglesState(true);
    //mMetSyncButton->addListener(this);
    mMetSyncFileButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.6, 1.0, 0.6, 0.7f));
    mMetSyncFileButton->setColour(TextButton::textColourOnId, Colours::darkblue);
    mMetSyncFileButton->setTooltip(TRANS("Synchronize metronome start with file playback"));

    
    mDrySlider     = std::make_unique<Slider>(Slider::LinearHorizontal,  Slider::TextBoxAbove);
    mDrySlider->setName("dry");
    mDrySlider->setTitle(TRANS("Monitor"));
    mDrySlider->setSliderSnapsToMousePosition(processor.getSlidersSnapToMousePosition());
    mDrySlider->setScrollWheelEnabled(false);

    mOutGainSlider     = std::make_unique<Slider>(Slider::LinearHorizontal,  Slider::TextBoxRight);
    mOutGainSlider->setName("wet");
    mOutGainSlider->setTitle(TRANS("Out Level"));
    mOutGainSlider->setSliderSnapsToMousePosition(processor.getSlidersSnapToMousePosition());
    mOutGainSlider->setScrollWheelEnabled(false);

    configLevelSlider(mInGainSlider.get());
    configLevelSlider(mDrySlider.get());
    configLevelSlider(mOutGainSlider.get());

    mOutGainSlider->setTextBoxIsEditable(true);
    mDrySlider->setTextBoxIsEditable(true);
    //mInGainSlider->setTextBoxIsEditable(true);

    mDrySlider->setWantsKeyboardFocus(true);
    mOutGainSlider->setWantsKeyboardFocus(true);



    mInGainLabel = std::make_unique<Label>(SonobusAudioProcessor::paramDry, TRANS("In Level"));
    configLabel(mInGainLabel.get(), false);
    mInGainLabel->setJustificationType(Justification::topLeft);
    mInGainLabel->setTooltip(TRANS("This reduces or boosts the level of your own audio input, and it will affect the level of your audio being sent to others and your own monitoring"));
    mInGainLabel->setInterceptsMouseClicks(true, false);
    mInGainLabel->setAccessible(false);

    mDryLabel = std::make_unique<Label>(SonobusAudioProcessor::paramDry, TRANS("Monitor"));
    configLabel(mDryLabel.get(), false);
    mDryLabel->setJustificationType(Justification::topLeft);
    mDryLabel->setTooltip(TRANS("This adjusts the level of the monitoring of your input, that only you hear"));
    mDryLabel->setInterceptsMouseClicks(true, false);
    mDryLabel->setAccessible(false);

    mOutGainLabel = std::make_unique<Label>("outgain", TRANS("Out Level"));
    configLabel(mOutGainLabel.get(), false);
    mOutGainLabel->setJustificationType(Justification::topLeft);
    mOutGainLabel->setTooltip(TRANS("This is the main volume control which affects everything you hear"));
    mOutGainLabel->setInterceptsMouseClicks(true, false);
    mOutGainLabel->setAccessible(false);

    
    int largeEditorFontsize = 16;
    int smallerEditorFontsize = 14;

#if JUCE_IOS || JUCE_ANDROID
    largeEditorFontsize = 18;
    smallerEditorFontsize = 16;
#endif
    
    mInGainAttachment     = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramInGain, *mInGainSlider);
    mDryAttachment     = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramDry, *mDrySlider);
    mWetAttachment     = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramWet, *mOutGainSlider);
    mMainSendMuteAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMainSendMute, *mMainMuteButton);
    mMainRecvMuteAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMainRecvMute, *mMainRecvMuteButton);

    mMetEnableAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMetEnabled, *mMetEnableButton);
    mMetLevelAttachment     = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMetGain, *mMetLevelSlider);
    mMetTempoAttachment     = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMetTempo, *mMetTempoSlider);
    mMetSendAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramSendMetAudio, *mMetSendButton);
    mMetSyncAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramSyncMetToHost, *mMetSyncButton);
    mMetSyncFileAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramSyncMetToFilePlayback, *mMetSyncFileButton);

    
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramMainSendMute, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramMetEnabled, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramMainRecvMute, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramSendMetAudio, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramSendFileAudio, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramSendSoundboardAudio, this);
    //processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramHearLatencyTest, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramMetIsRecorded, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramMainReverbModel, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramMainReverbEnabled, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramSendChannels, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramInMonitorMonoPan, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramInMonitorPan1, this);
    processor.getValueTreeState().addParameterListener (SonobusAudioProcessor::paramInMonitorPan2, this);


    mConnectButton = std::make_unique<SonoTextButton>("directconnect");
    mConnectButton->setButtonText(TRANS("Connect..."));
    mConnectButton->addListener(this);
    mConnectButton->setColour(TextButton::buttonColourId, Colour::fromFloatRGBA(0.1, 0.4, 0.6, 0.6));
    mConnectButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.6, 0.4, 0.6, 0.6));
    mConnectButton->setColour(SonoTextButton::outlineColourId, Colour::fromFloatRGBA(0.5, 0.5, 0.5, 0.4));
    mConnectButton->setTextJustification(Justification::centred);


    mAltConnectButton = std::make_unique<SonoDrawableButton>("altconn", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    std::unique_ptr<Drawable> dotsimg(Drawable::createFromImageData(BinaryData::network_svg, BinaryData::network_svgSize));
    mAltConnectButton->setImages(dotsimg.get(), nullptr, nullptr, nullptr, nullptr);
    mAltConnectButton->addListener(this);
    //mAltConnectButton->setColour(TextButton::buttonOnColourId, Colours::transparentBlack);
    //mAltConnectButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    mAltConnectButton->setTooltip(TRANS("Show the connections page, while staying connected to current group"));
    mAltConnectButton->setTitle(TRANS("Connect to Other"));


    mVideoButton = std::make_unique<SonoDrawableButton>("vid", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    std::unique_ptr<Drawable> vidimg(Drawable::createFromImageData(BinaryData::videocamoutline_svg, BinaryData::videocamoutline_svgSize));
    mVideoButton->setImages(vidimg.get(), nullptr, nullptr, nullptr, nullptr);
    mVideoButton->addListener(this);
    mVideoButton->setTooltip(TRANS("Show the VDO.Ninja video chat link options"));
    mVideoButton->setTitle(TRANS("VDO.Ninja Link"));
    mVideoButton->onClick = [this] {
        showVDONinjaView(true);
    };

    mMainStatusLabel = std::make_unique<Label>("servstat", "");
    mMainStatusLabel->setJustificationType(Justification::centredRight);
    mMainStatusLabel->setFont(13);
    mMainStatusLabel->setColour(Label::textColourId, Colour(0x66ffffff));

    mConnectionTimeLabel = std::make_unique<Label>("conntime", "");
    mConnectionTimeLabel->setJustificationType(Justification::centredBottom);
    mConnectionTimeLabel->setFont(13);
    mConnectionTimeLabel->setColour(Label::textColourId, Colour(0x66ffffff));
    mConnectionTimeLabel->setEnabled(false);

    




    mPatchbayButton = std::make_unique<TextButton>("patch");
    mPatchbayButton->setButtonText(TRANS("Patchbay"));
    mPatchbayButton->addListener(this);

    mSetupAudioButton = std::make_unique<SonoTextButton>("directconnect");
    mSetupAudioButton->setButtonText(TRANS("Setup Audio"));
    mSetupAudioButton->addListener(this);
    mSetupAudioButton->setTextJustification(Justification::centred);

    
    auto flags = foleys::LevelMeter::Minimal; //|foleys::LevelMeter::MaxNumber;
    
    inputMeter = std::make_unique<foleys::LevelMeter>(flags);
    inputMeter->setLookAndFeel(&inMeterLnf);
    inputMeter->setRefreshRateHz(8);
    inputMeter->setMeterSource (&processor.getSendMeterSource());
    inputMeter->addMouseListener(this, false);
    
    outputMeter = std::make_unique<foleys::LevelMeter>(flags);
    outputMeter->setLookAndFeel(&outMeterLnf);
    outputMeter->setRefreshRateHz(8);
    outputMeter->setMeterSource (&processor.getOutputMeterSource());            
    outputMeter->addMouseListener(this, false);

    
    mSettingsButton = std::make_unique<SonoDrawableButton>("settings",  DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> setimg(Drawable::createFromImageData(BinaryData::settings_icon_svg, BinaryData::settings_icon_svgSize));
    mSettingsButton->setImages(setimg.get());
    mSettingsButton->setTitle(TRANS("Settings"));
    mSettingsButton->addListener(this);
    mSettingsButton->setAlpha(0.7);
    mSettingsButton->addMouseListener(this, false);

    mMainLinkButton = std::make_unique<SonoDrawableButton>("link",  DrawableButton::ButtonStyle::ImageOnButtonBackground);
    mMainLinkButton->setTitle(TRANS("Group Action Menu"));
    mMainLinkButton->addListener(this);
    mMainLinkButton->setTooltip(TRANS("Press for group action menu"));

    mMainLinkArrow = Drawable::createFromImageData(BinaryData::triangle_disclosure_svg, BinaryData::triangle_disclosure_svgSize);
    mMainLinkArrow->setInterceptsMouseClicks(false, false);
    mMainLinkArrow->setAlpha(0.7f);


    mPeerContainer = std::make_unique<PeersContainerView>(processor);
    mPeerContainer->addListener(this);
    mPeerContainer->setFocusContainerType(FocusContainerType::focusContainer);


    mTopLevelContainer = std::make_unique<Component>();


    mMainContainer = std::make_unique<Component>();

    mMainViewport = std::make_unique<Viewport>();
    mMainViewport->setViewedComponent(mMainContainer.get(), false);

    mMainContainer->addAndMakeVisible(mPeerContainer.get());

    mInputChannelsContainer = std::make_unique<ChannelGroupsView>(processor, false);
    mMainContainer->addChildComponent(mInputChannelsContainer.get());
    mInputChannelsContainer->addListener(this);

    //mInputChannelsViewport = std::make_unique<Viewport>();
    //mInputChannelsViewport->setViewedComponent(mInputChannelsContainer.get(), false);
    //mMainContainer->addChildComponent(mInputChannelsViewport.get());

    mChatView = std::make_unique<ChatView>(processor, currConnectionInfo);
    mChatView->setVisible(false);
    mChatView->addComponentListener(this);
    mChatView->onRequestSong = [this] { if (mRequestsButton) mRequestsButton->triggerClick(); };   // TW253
    // TW195/TW198: the Song requests panel (its own panel; above the chat when both are open)
    mSongRequestBox = std::make_unique<SongRequestBox>(processor);
    mSongRequestBox->setVisible(false);
    mSongRequestBox->addComponentListener(this);
    mSongRequestBox->getList().onPick = [this] (const SonobusAudioProcessor::SongRequest & r) { showSongPanelWithRequest(r); };
    mRequestSplitBar = std::make_unique<RequestSplitBar>();
    mRequestSplitBar->setVisible(false);
    mRequestSplitBar->onDragTo = [this] (int y) {
        if (mTwColumnArea.getHeight() <= 0) return;
        processor.setRequestsSplit((float) (y - mTwColumnArea.getY()) / (float) mTwColumnArea.getHeight());
        resized();
    };
    mRequestSplitBar->onReset = [this] { processor.setRequestsSplit(0.4f); resized(); };

    mChatButton = std::make_unique<SonoDrawableButton>("chat", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    std::unique_ptr<Drawable> chatdotsimg(Drawable::createFromImageData(BinaryData::chat_dots_svg, BinaryData::chat_dots_svgSize));
    std::unique_ptr<Drawable> chatimg(Drawable::createFromImageData(BinaryData::chat_svg, BinaryData::chat_svgSize));
    mChatButton->setImages(chatimg.get(), nullptr, nullptr, nullptr, chatdotsimg.get());
    mChatButton->onClick = [this]() {
        bool newshown = !mChatView->isVisible();
        // hide soundboard if shown, if the window is already small
        if (newshown && mSoundboardView->isVisible() && getWidth() < 800) {
            this->showSoundboardPanel(false, false);
        }
        this->showChatPanel(newshown);
        resized();
    };
    mChatButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mChatButton->setTooltip(TRANS("Show/Hide Chat"));

    // TW198: the Song requests button (a note with a "+"), right of the chat button
    mRequestsButton = std::make_unique<SonoDrawableButton>("requests", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    {
        Image img(Image::ARGB, 100, 100, true);
        {
            Graphics g(img);
            g.setColour(Colour(0xffe8a33d));
            g.setFont(Font(80.0f, Font::bold));
            g.drawText(String(CharPointer_UTF8("\xe2\x99\xab")), juce::Rectangle<int>(0, 6, 70, 94), Justification::centred);
            g.setFont(Font(52.0f, Font::bold));
            g.drawText("+", juce::Rectangle<int>(56, -4, 42, 56), Justification::centred);
        }
        DrawableImage d;
        d.setImage(img);
        mRequestsButton->setImages(&d);
    }
    mRequestsButton->onClick = [this]() {
        bool newshown = !mSongRequestBox->isVisible();
        if (newshown && mSoundboardView->isVisible() && getWidth() < 800) {
            this->showSoundboardPanel(false, false);
        }
        this->showRequestsPanel(newshown);
        resized();
    };
    mRequestsButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mRequestsButton->setTooltip(TRANS("Show/Hide Song Requests"));
    mRequestsButton->setTitle(TRANS("Song Requests"));

    // SonobusTW: open sessions side panel
    mSessionsView = std::make_unique<SessionsView>(processor, currConnectionInfo);
    mSessionsView->setVisible(false);
    mSessionsView->onCloseRequested = [this]() { showSessionsPanel(false); };
    mSessionsView->onMessageResult = [this] (const String & room, const String & to, const String & text, const PeekClient::Result & res) {
        noteSentMessage(room, to, text, res);
    };
    mSessionsView->onNeedServerConnection = [this]() {
        // Not in a session: connect to the server without joining a group, the
        // same way the Connect page's Public Groups tab does, so the public
        // list (and Who's here?) work. Closing the panel disconnects again.
        if (processor.isConnectedToServer()) return;

        AooServerConnectionInfo info = currConnectionInfo;
        info.groupName.clear();
        info.groupPassword.clear();
        info.groupIsPublic = true;
        if (info.serverHost.isEmpty() || info.serverPort <= 0) {
            info.serverHost = DEFAULT_SERVER_HOST;
            info.serverPort = DEFAULT_SERVER_PORT;
        }
        if (info.userName.trim().isEmpty()) {
            info.userName = processor.getCurrentUsername().trim();
        }
        if (info.userName.trim().isEmpty()) {
            info.userName = "SonobusTW user";
        }
        connectWithInfo(info, true);
    };

    mSessionsView->onJoinGroup = [this](const String & group) {
        // same steps as joining from the Connect page's Public Groups list
        if (!processor.isConnectedToServer()) return;

        currConnectionInfo.groupName = group;
        currConnectionInfo.groupPassword.clear();
        currConnectionInfo.groupIsPublic = true;
        currConnectionInfo.timestamp = Time::getCurrentTime().toMilliseconds();
        processor.addRecentServerConnectionInfo(currConnectionInfo);

        if (processor.getCurrentJoinedGroup().isNotEmpty()) {
            processor.leaveServerGroup(processor.getCurrentJoinedGroup());
        }
        processor.joinServerGroup(group, {}, true);
        updateState();
    };

    mSessionsButton = std::make_unique<SonoDrawableButton>("sessions", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    std::unique_ptr<Drawable> sessionsimg(Drawable::createFromImageData(BinaryData::people_svg, BinaryData::people_svgSize));
    mSessionsButton->setImages(sessionsimg.get());
    mSessionsButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mSessionsButton->setTooltip(TRANS("Show/Hide Open Sessions"));
    mSessionsButton->setTitle(TRANS("Open Sessions"));
    mSessionsButton->onClick = [this]() { showSessionsPanel(!mSessionsView->isVisible()); };



    mChatSizeConstrainer = std::make_unique<ComponentBoundsConstrainer>();
    mChatSizeConstrainer->setSizeLimits(180, 100, 1200, 10000);
    mChatEdgeResizer = std::make_unique<ResizableEdgeComponent>(mChatView.get(), mChatSizeConstrainer.get(), ResizableEdgeComponent::leftEdge);
    mRequestsEdgeResizer = std::make_unique<ResizableEdgeComponent>(mSongRequestBox.get(), mChatSizeConstrainer.get(), ResizableEdgeComponent::leftEdge);


    File supportDir = processor.getSupportDir();

    // Soundboard
    mSoundboardView = std::make_unique<SoundboardView>(processor, processor.getSoundboardProcessor(), supportDir);
    mSoundboardView->setVisible(false);
    mSoundboardView->addComponentListener(this);
    mSoundboardView->onOpenSample = [this](const SoundSample& sample) {
        if (!sample.getFileURL().isEmpty()) {
            URL audiourl = sample.getFileURL();
            loadAudioFromURL(audiourl);
            updateLayout();
            resized();
        }
    };

    mSoundboardButton = std::make_unique<SonoDrawableButton>("soundboard", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    std::unique_ptr<Drawable> soundboardimg(Drawable::createFromImageData(BinaryData::soundboard_svg, BinaryData::soundboard_svgSize));
    mSoundboardButton->setImages(soundboardimg.get());
    mSoundboardButton->onClick = [this]() {
        bool newshown = !mSoundboardView->isVisible();
        // hide chat (and Song requests) if shown, if the window is already small
        if (newshown && twColumnShown() && getWidth() < 800) {
            if (mSongRequestBox->isVisible()) this->showRequestsPanel(false, false);
            if (mChatView->isVisible()) this->showChatPanel(false, false);
        }
        this->showSoundboardPanel(newshown);
        resized();
    };
    mSoundboardButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mSoundboardButton->setTooltip(TRANS("Show/Hide Soundboard"));

    mSoundboardSizeConstrainer = std::make_unique<ComponentBoundsConstrainer>();
    mSoundboardSizeConstrainer->setSizeLimits(180, 100, 1200, 10000);
    mSoundboardEdgeResizer = std::make_unique<ResizableEdgeComponent>(mSoundboardView.get(), mSoundboardSizeConstrainer.get(), ResizableEdgeComponent::leftEdge);


    mConnectView = std::make_unique<ConnectView>(processor, currConnectionInfo);
    mConnectView->onMessageResult = [this] (const String & room, const String & to, const String & text, const PeekClient::Result & res) {
        noteSentMessage(room, to, text, res);
    };
    // SonobusTW: tell everyone right away when you change your country or instrument
    mConnectView->onIdentityChanged = [this]() {
        processor.sendTwIdentityToAll();
        if (mMainUserBadge && mMainUserLabel->getText().isNotEmpty())
            mMainUserBadge->setIdentity(processor.getTwCountry(), processor.getTwInstruments());
    };
    mConnectView->setWantsKeyboardFocus(true);
    mConnectView->updateServerFieldsFromConnectionInfo();
    mConnectView->addComponentListener(this);

    // effects
    
    mEffectsButton = std::make_unique<TextButton>("mainfx");
    mEffectsButton->setButtonText(TRANS("FX"));
    mEffectsButton->setTitle(TRANS("Main Effects"));
    mEffectsButton->setLookAndFeel(&smallLNF);
    mEffectsButton->addListener(this);
    mEffectsButton->setColour(TextButton::buttonOnColourId, Colour::fromFloatRGBA(0.2, 0.5, 0.7, 0.5));

    mBufferMinButton = std::make_unique<SonoDrawableButton>("", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> backimg(Drawable::createFromImageData(BinaryData::reset_buffer_icon_svg, BinaryData::reset_buffer_icon_svgSize));
    mBufferMinButton->setImages(backimg.get());
    mBufferMinButton->addListener(this);
    mBufferMinButton->setTooltip(TRANS("Resets jitter buffer to the minimum for all."));
    mBufferMinButton->setTitle(TRANS("Reset All Jitter Buffers"));
    mBufferMinButton->setAlpha(0.8f);

    // SonobusTW: ear = "Hear in sync" (everyone reaches your ears the same ms after they play)
    {
        auto earSvg = [] (const char * colour) {
            String svg = String("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\">"
                "<path d=\"M6.5 9.5a5.5 5.5 0 0 1 11 0c0 3.2-3.2 4.3-3.2 7.3a3.3 3.3 0 0 1-6.3 1.3\" fill=\"none\" stroke=\"C\" stroke-width=\"2\" stroke-linecap=\"round\"/>"
                "<path d=\"M9.6 9.8a2.4 2.4 0 0 1 4.8 0c0 1.6-2.1 2.1-2.1 3.8\" fill=\"none\" stroke=\"C\" stroke-width=\"1.8\" stroke-linecap=\"round\"/>"
                "</svg>").replace("C", colour);
            return Drawable::createFromSVG(*XmlDocument::parse(svg));
        };
        auto offImg = earSvg("#e6e6e6");
        auto onImg  = earSvg("#55dd77");
        mEarButton = std::make_unique<SonoDrawableButton>("", DrawableButton::ButtonStyle::ImageFitted);
        mEarButton->setImages(offImg.get(), nullptr, nullptr, nullptr, onImg.get());
        mEarButton->setClickingTogglesState(false);
        mEarButton->setTitle(TRANS("Hear in sync"));
        mEarButton->setTooltip(TRANS("Hear in sync: everyone's sound reaches your ears the same number of ms after they play it (faster ones wait a bit longer). Only what you hear changes. Click again to put everything back."));
        mEarButton->setAlpha(0.85f);
        mEarButton->onClick = [this] {
            if (processor.isEarSyncActive()) {
                processor.stopEarSync();
                showPopTip(TRANS("Hear in sync is off - everyone's receive buffer is back to what it was."), 3000, mEarButton.get());
            } else {
                processor.startEarSync();
                showPopTip(TRANS("Hear in sync is on: everyone reaches your ears the same number of ms after they play."), 3500, mEarButton.get());
            }
            updateEarButton();
            updateJamulusButton();
            updateLeaderButton();
        };
    }

    mSendChannelsChoice = std::make_unique<SonoChoiceButton>();
    mSendChannelsChoice->setTitle(TRANS("Send Channels"));
    mSendChannelsChoice->addChoiceListener(this);
    mSendChannelsChoice->addItem(TRANS("Send Mono"), 1);
    mSendChannelsChoice->addItem(TRANS("Send Stereo"), 2);
    mSendChannelsChoice->addItem(TRANS("Send Multichannel"), 0);
    mSendChannelsChoice->setLookAndFeel(&smallLNF);

    mSendChannelsChoice->setTooltip(TRANS("This controls how many channels of audio you send out to other connected users. Mono and Stereo send 1 or 2 channels respectively mixed from all of your inputs that you set up in the Input Mixer. If you choose Send Multichannel, it will send all of the inputs you specify in the Input Mixer separately to everyone connected, where they can mix all the channels themselves."));


    mSendChannelsLabel = std::make_unique<Label>("sendch", TRANS("# Send Channels"));
    configLabel(mSendChannelsLabel.get(), true);
    mSendChannelsLabel->setJustificationType(Justification::centred);


    
    mReverbHeaderBg = std::make_unique<DrawableRectangle>();
    mReverbHeaderBg->setCornerSize(Point<float>(6,6));
    mReverbHeaderBg->setFill (Colour::fromFloatRGBA(0.07, 0.07, 0.07, 1.0));
    mReverbHeaderBg->setStrokeFill (Colour::fromFloatRGBA(0.5, 0.5, 0.5, 0.25));
    mReverbHeaderBg->setStrokeThickness(0.5);
    TwTheme::registerBg(*mReverbHeaderBg);   // SonobusTW: follows the theme

    
    mReverbLevelLabel = std::make_unique<Label>(SonobusAudioProcessor::paramMainReverbLevel, TRANS("Level"));
    configLabel(mReverbLevelLabel.get(), false);
    mReverbLevelLabel->setJustificationType(Justification::centred);
    mReverbLevelLabel->setAccessible(false);

    mReverbSizeLabel = std::make_unique<Label>(SonobusAudioProcessor::paramMainReverbSize, TRANS("Size"));
    configLabel(mReverbSizeLabel.get(), false);
    mReverbSizeLabel->setJustificationType(Justification::centred);
    mReverbSizeLabel->setAccessible(false);

    mReverbDampingLabel = std::make_unique<Label>(SonobusAudioProcessor::paramMainReverbDamping, TRANS("Damping"));
    configLabel(mReverbDampingLabel.get(), false);
    mReverbDampingLabel->setJustificationType(Justification::centred);
    mReverbDampingLabel->setAccessible(false);

    mReverbPreDelayLabel = std::make_unique<Label>(SonobusAudioProcessor::paramMainReverbDamping, TRANS("Pre-Delay"));
    configLabel(mReverbPreDelayLabel.get(), false);
    mReverbPreDelayLabel->setJustificationType(Justification::centred);
    mReverbPreDelayLabel->setAccessible(false);


    mReverbTitleLabel = std::make_unique<Label>("revtitle", TRANS("Reverb"));
    mReverbTitleLabel->setJustificationType(Justification::centredLeft);
    mReverbTitleLabel->setInterceptsMouseClicks(true, false);
    mReverbTitleLabel->addMouseListener(this, false);
    mReverbTitleLabel->setAccessible(false);

    mReverbEnabledButton = std::make_unique<SonoDrawableButton>("reven", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> powerimg(Drawable::createFromImageData(BinaryData::power_svg, BinaryData::power_svgSize));
    std::unique_ptr<Drawable> powerselimg(Drawable::createFromImageData(BinaryData::power_sel_svg, BinaryData::power_sel_svgSize));
    mReverbEnabledButton->setImages(powerimg.get(), nullptr, nullptr, nullptr, powerselimg.get());
    mReverbEnabledButton->setClickingTogglesState(true);
    mReverbEnabledButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    mReverbEnabledButton->setColour(TextButton::buttonOnColourId, Colours::transparentBlack);
    mReverbEnabledButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mReverbEnabledButton->setColour(DrawableButton::backgroundOnColourId, Colours::transparentBlack);    
    mReverbEnabledButton->addListener(this);
    mReverbEnabledButton->setTitle(TRANS("Reverb Enabled"));
    mReverbEnableAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMainReverbEnabled, *mReverbEnabledButton);


    mReverbModelChoice = std::make_unique<SonoChoiceButton>();
    mReverbModelChoice->setTitle(TRANS("Reverb Style"));
    mReverbModelChoice->setColour(SonoTextButton::outlineColourId, Colour::fromFloatRGBA(0.6, 0.6, 0.6, 0.4));
    mReverbModelChoice->addChoiceListener(this);
    mReverbModelChoice->addItem(TRANS("Freeverb"), SonobusAudioProcessor::ReverbModelFreeverb);
    mReverbModelChoice->addItem(TRANS("MVerb"), SonobusAudioProcessor::ReverbModelMVerb);
    mReverbModelChoice->addItem(TRANS("Zita"), SonobusAudioProcessor::ReverbModelZita);

    
    mReverbSizeSlider     = std::make_unique<Slider>(Slider::RotaryHorizontalVerticalDrag,  Slider::NoTextBox);
    mReverbSizeSlider->setName("revsize");
    mReverbSizeSlider->setTitle(TRANS("Size"));
    mReverbSizeSlider->setSliderSnapsToMousePosition(false);
    mReverbSizeSlider->setScrollWheelEnabled(false);
    configKnobSlider(mReverbSizeSlider.get());
    mReverbSizeSlider->setTextBoxStyle(Slider::TextBoxAbove, true, 80, 18);
    mReverbSizeSlider->setTextBoxIsEditable(true);
    mReverbSizeSlider->setWantsKeyboardFocus(true);

    mReverbSizeAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMainReverbSize, *mReverbSizeSlider);

    mReverbLevelSlider     = std::make_unique<Slider>(Slider::RotaryHorizontalVerticalDrag,  Slider::NoTextBox);
    mReverbLevelSlider->setName("revlevel");
    mReverbLevelSlider->setTitle(TRANS("Level"));
    mReverbLevelSlider->setSliderSnapsToMousePosition(false);
    mReverbLevelSlider->setScrollWheelEnabled(false);
    configKnobSlider(mReverbLevelSlider.get());
    mReverbLevelSlider->setTextBoxStyle(Slider::TextBoxAbove, true, 80, 18);
    mReverbLevelSlider->setTextBoxIsEditable(true);
    mReverbLevelSlider->setWantsKeyboardFocus(true);

    mReverbLevelAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMainReverbLevel, *mReverbLevelSlider);

    mReverbDampingSlider     = std::make_unique<Slider>(Slider::RotaryHorizontalVerticalDrag,  Slider::NoTextBox);
    mReverbDampingSlider->setName("revdamp");
    mReverbDampingSlider->setTitle(TRANS("Damping"));
    mReverbDampingSlider->setSliderSnapsToMousePosition(false);
    mReverbDampingSlider->setScrollWheelEnabled(false);
    configKnobSlider(mReverbDampingSlider.get());
    mReverbDampingSlider->setTextBoxStyle(Slider::TextBoxAbove, true, 80, 18);
    mReverbDampingSlider->setTextBoxIsEditable(true);
    mReverbDampingSlider->setWantsKeyboardFocus(true);

    mReverbDampingAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMainReverbDamping, *mReverbDampingSlider);

    mReverbPreDelaySlider     = std::make_unique<Slider>(Slider::RotaryHorizontalVerticalDrag,  Slider::NoTextBox);
    mReverbPreDelaySlider->setName("revpredel");
    mReverbPreDelaySlider->setTitle(TRANS("Pre-Delay"));
    mReverbPreDelaySlider->setSliderSnapsToMousePosition(false);
    mReverbPreDelaySlider->setScrollWheelEnabled(false);
    configKnobSlider(mReverbPreDelaySlider.get());
    mReverbPreDelaySlider->setTextBoxStyle(Slider::TextBoxAbove, true, 80, 18);
    mReverbPreDelaySlider->setTextBoxIsEditable(true);
    mReverbPreDelaySlider->setWantsKeyboardFocus(true);

    mReverbPreDelayAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramMainReverbPreDelay, *mReverbPreDelaySlider);

    
    mIAAHostButton = std::make_unique<SonoDrawableButton>("iaa", DrawableButton::ButtonStyle::ImageFitted);
    mIAAHostButton->addListener(this);

    
    mPeerRecImage = Drawable::createFromImageData(BinaryData::rectape_svg, BinaryData::rectape_svgSize);
    mPeerRecImage->setInterceptsMouseClicks(false, false);

    {
        mRecordingButton = std::make_unique<SonoDrawableButton>("record", DrawableButton::ButtonStyle::ImageFitted);
        std::unique_ptr<Drawable> recimg(Drawable::createFromImageData(BinaryData::record_svg, BinaryData::record_svgSize));
        std::unique_ptr<Drawable> recselimg(Drawable::createFromImageData(BinaryData::record_active_alt_svg, BinaryData::record_active_alt_svgSize));
        mRecordingButton->setImages(recimg.get(), nullptr, nullptr, nullptr, recselimg.get());
        mRecordingButton->addListener(this);
        mRecordingButton->setColour(DrawableButton::backgroundOnColourId, Colours::transparentBlack);
        mRecordingButton->setTooltip(TRANS("Start/Stop recording audio to file"));
        mRecordingButton->setTitle(TRANS("Record"));
        mRecordingButton->setClickingTogglesState(true);

        mFileRecordingLabel = std::make_unique<Label>("rectime", "");
        mFileRecordingLabel->setJustificationType(Justification::centredBottom);
        mFileRecordingLabel->setFont(12);
        mFileRecordingLabel->setColour(Label::textColourId, Colour(0x88ffbbbb));
        mFileRecordingLabel->setAccessible(false);

        mFileBrowseButton = std::make_unique<SonoDrawableButton>("browse", DrawableButton::ButtonStyle::ImageFitted);
        std::unique_ptr<Drawable> folderimg(Drawable::createFromImageData(BinaryData::folder_icon_svg, BinaryData::folder_icon_svgSize));
        mFileBrowseButton->setImages(folderimg.get());
        mFileBrowseButton->addListener(this);
        mFileBrowseButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
        mFileBrowseButton->setTooltip(TRANS("Load audio file for playback"));
        mFileBrowseButton->setTitle(TRANS("Load File"));

        mPlayButton = std::make_unique<SonoDrawableButton>("play", DrawableButton::ButtonStyle::ImageFitted);
        std::unique_ptr<Drawable> playimg(Drawable::createFromImageData(BinaryData::play_icon_svg, BinaryData::play_icon_svgSize));
        std::unique_ptr<Drawable> pauseimg(Drawable::createFromImageData(BinaryData::pause_icon_svg, BinaryData::pause_icon_svgSize));
        mPlayButton->setImages(playimg.get(), nullptr, nullptr, nullptr, pauseimg.get());
        mPlayButton->setClickingTogglesState(true);
        mPlayButton->addListener(this);
        mPlayButton->setColour(DrawableButton::backgroundOnColourId, Colours::transparentBlack);
        mPlayButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
        mPlayButton->setTitle(TRANS("Play"));

        mSkipBackButton = std::make_unique<SonoDrawableButton>("skipb", DrawableButton::ButtonStyle::ImageFitted);
        std::unique_ptr<Drawable> skipbimg(Drawable::createFromImageData(BinaryData::skipback_icon_svg, BinaryData::skipback_icon_svgSize));
        mSkipBackButton->setImages(skipbimg.get(), nullptr, nullptr, nullptr, nullptr);
        mSkipBackButton->addListener(this);
        mSkipBackButton->setColour(DrawableButton::backgroundOnColourId, Colours::transparentBlack);
        mSkipBackButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
        auto retstartstr = TRANS("Return to start of file");
        mSkipBackButton->setTooltip(retstartstr);
        mSkipBackButton->setTitle(retstartstr);

        mLoopButton = std::make_unique<SonoDrawableButton>("loop", DrawableButton::ButtonStyle::ImageFitted);
        std::unique_ptr<Drawable> loopimg(Drawable::createFromImageData(BinaryData::loop_icon_svg, BinaryData::loop_icon_svgSize));
        mLoopButton->setImages(loopimg.get(), nullptr, nullptr, nullptr, nullptr);
        mLoopButton->setClickingTogglesState(true);
        mLoopButton->addListener(this);
        mLoopButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.6, 0.3, 0.6, 0.5));
        mLoopButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
        mLoopButton->setTooltip(TRANS("Toggle loop range"));
        mLoopButton->setTitle(TRANS("Loop Toggle"));

        mDismissTransportButton = std::make_unique<SonoDrawableButton>("x", DrawableButton::ButtonStyle::ImageFitted);
        std::unique_ptr<Drawable> ximg(Drawable::createFromImageData(BinaryData::x_icon_svg, BinaryData::x_icon_svgSize));
        mDismissTransportButton->setImages(ximg.get());
        mDismissTransportButton->addListener(this);
        mDismissTransportButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
        mDismissTransportButton->setTitle(TRANS("Dismiss File Playback"));

        mWaveformThumbnail.reset (new WaveformTransportComponent (processor.getFormatManager(), processor.getTransportSource(), commandManager));
        mWaveformThumbnail->addChangeListener (this);
        mWaveformThumbnail->setFollowsTransport(false);
        
        mPlaybackSlider     = std::make_unique<Slider>(Slider::RotaryHorizontalVerticalDrag,  Slider::TextBoxRight);
        mPlaybackSlider->setRange(0.0, 2.0, 0.0);
        mPlaybackSlider->setSkewFactor(0.5);
        mPlaybackSlider->setName("plevel");
        mPlaybackSlider->setTitle(TRANS("Playback Level"));
        mPlaybackSlider->setSliderSnapsToMousePosition(false);
        mPlaybackSlider->setDoubleClickReturnValue(true, 1.0);
        mPlaybackSlider->setTextBoxIsEditable(false);
        mPlaybackSlider->setScrollWheelEnabled(false);
        configKnobSlider(mPlaybackSlider.get());
        mPlaybackSlider->setMouseDragSensitivity(80);
        mPlaybackSlider->setTextBoxStyle(Slider::NoTextBox, true, 60, 14);
        mPlaybackSlider->setPopupDisplayEnabled(true, true, this);
        mPlaybackSlider->valueFromTextFunction = [](const String& s) -> float { return Decibels::decibelsToGain(s.getFloatValue()); };
        mPlaybackSlider->textFromValueFunction = [](float v) -> String { return Decibels::toString(Decibels::gainToDecibels(v), 1); };
        mPlaybackSlider->onValueChange = [this] { processor.setFilePlaybackGain(mPlaybackSlider->getValue()); };
        mPlaybackSlider->setWantsKeyboardFocus(true);

        mFileSendAudioButton = std::make_unique<SonoDrawableButton>("sendmute", DrawableButton::ButtonStyle::ImageFitted);
        std::unique_ptr<Drawable> filesendimg(Drawable::createFromImageData(BinaryData::send_group_small_svg, BinaryData::send_group_small_svgSize));
        mFileSendAudioButton->setImages(filesendimg.get(), nullptr, nullptr, nullptr, nullptr);
        mFileSendAudioButton->addListener(this);
        mFileSendAudioButton->setClickingTogglesState(true);
        mFileSendAudioButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.5, 0.7, 0.65));
        mFileSendAudioButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
        auto sendallstr = TRANS("Send File Playback to All");
        mFileSendAudioButton->setTooltip(sendallstr);
        mFileSendAudioButton->setTitle(sendallstr);

        mFileSendAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.getValueTreeState(), SonobusAudioProcessor::paramSendFileAudio, *mFileSendAudioButton);

        mFileMenuButton = std::make_unique<SonoDrawableButton>("filemen", DrawableButton::ButtonStyle::ImageFitted);
        std::unique_ptr<Drawable> fmenuimg(Drawable::createFromImageData(BinaryData::dots_svg, BinaryData::dots_svgSize));
        mFileMenuButton->setImages(fmenuimg.get(), nullptr, nullptr, nullptr, nullptr);
        mFileMenuButton->addListener(this);
        mFileMenuButton->setColour(TextButton::buttonOnColourId, Colours::transparentBlack);
        mFileMenuButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
        auto filemenstr = TRANS("Additional file commands");
        mFileMenuButton->setTooltip(filemenstr);
        mFileMenuButton->setTitle(filemenstr);

        
    }
    
#if JUCE_IOS || JUCE_ANDROID
    mMainViewport->setScrollOnDragEnabled(true);
    //mInputChannelsViewport->setScrollOnDragEnabled(true);
#endif
    


    
    mTopLevelContainer->addAndMakeVisible(mMainViewport.get());
    mTopLevelContainer->addAndMakeVisible(mTitleLabel.get());
    //addAndMakeVisible(mTitleImage.get());

    mTopLevelContainer->addAndMakeVisible(mMainLinkButton.get());
    mTopLevelContainer->addChildComponent(mMainLinkArrow.get());
    mTopLevelContainer->addAndMakeVisible(mMainGroupLabel.get());
    mTopLevelContainer->addAndMakeVisible(mMainPeerLabel.get());
    mTopLevelContainer->addAndMakeVisible(mMainMessageLabel.get());
    mTopLevelContainer->addAndMakeVisible(mMainUserLabel.get());
    mTopLevelContainer->addAndMakeVisible(mMainPersonImage.get());
    mTopLevelContainer->addAndMakeVisible(mMainGroupImage.get());
    mTopLevelContainer->addChildComponent(mPeerRecImage.get());
    mTopLevelContainer->addAndMakeVisible(mPeerLayoutFullButton.get());
    mTopLevelContainer->addAndMakeVisible(mPeerLayoutMinimalButton.get());


    mTopLevelContainer->addAndMakeVisible(mDrySlider.get());
    mTopLevelContainer->addAndMakeVisible(mOutGainSlider.get());
    //mTopLevelContainer->addAndMakeVisible(mInGainSlider.get());
    mTopLevelContainer->addAndMakeVisible(mMainMuteButton.get());
    mTopLevelContainer->addAndMakeVisible(mMainRecvMuteButton.get());
    mTopLevelContainer->addAndMakeVisible(mMainPushToTalkButton.get());
    mTopLevelContainer->addAndMakeVisible(mInMuteButton.get());
    mTopLevelContainer->addAndMakeVisible(mInSoloButton.get());
    mTopLevelContainer->addAndMakeVisible(mJamulusButton.get());
    mTopLevelContainer->addChildComponent(mJamulusMenuButton.get());
    mTopLevelContainer->addAndMakeVisible(mLeaderButton.get());
    mTopLevelContainer->addAndMakeVisible(mSongButton.get());
    mTopLevelContainer->addChildComponent(mSongBanner.get());
    //addAndMakeVisible(mMonDelayButton.get());

    mTopLevelContainer->addAndMakeVisible(mPatchbayButton.get());
    mTopLevelContainer->addAndMakeVisible (mSettingsButton.get());
    mTopLevelContainer->addAndMakeVisible(mConnectButton.get());
    mThemeFlag = std::make_unique<TwThemeFlag>();
    mTopLevelContainer->addChildComponent(mThemeFlag.get());
    static_cast<TwThemeFlag*>(mThemeFlag.get())->refresh();
    mTopLevelContainer->addChildComponent(mAltConnectButton.get());
    mTopLevelContainer->addChildComponent(mVideoButton.get());
    mTopLevelContainer->addAndMakeVisible(mMainStatusLabel.get());
    mTopLevelContainer->addAndMakeVisible(mConnectionTimeLabel.get());

    mTopLevelContainer->addChildComponent(mSetupAudioButton.get());

    
    mTopLevelContainer->addAndMakeVisible(mMetButtonBg.get());
    mTopLevelContainer->addAndMakeVisible(mFileAreaBg.get());
    mTopLevelContainer->addAndMakeVisible(mMetEnableButton.get());
    mTopLevelContainer->addAndMakeVisible(mMetConfigButton.get());
    mTopLevelContainer->addAndMakeVisible(mEffectsButton.get());
    mTopLevelContainer->addAndMakeVisible(mBufferMinButton.get());
    mTopLevelContainer->addAndMakeVisible(mEarButton.get());

    mMetContainer->addAndMakeVisible(mMetLevelSlider.get());
    mMetContainer->addAndMakeVisible(mMetTempoSlider.get());
    mMetContainer->addAndMakeVisible(mMetLevelSliderLabel.get());
    mMetContainer->addAndMakeVisible(mMetTempoSliderLabel.get());
    mMetContainer->addAndMakeVisible(mMetSendButton.get());
    mMetContainer->addAndMakeVisible(mMetSyncFileButton.get());

    if (!JUCEApplicationBase::isStandaloneApp()) {
        mMetContainer->addAndMakeVisible(mMetSyncButton.get());
    }

    mEffectsContainer->addAndMakeVisible(mReverbHeaderBg.get());
    {   // TW266: whole-mix EQ under the reverb
        mMainEqView = std::make_unique<TwGraphicEqView>(processor);
        mMainEqView->onChange = [this] { mEffectsButton->setToggleState(processor.getMainReverbEnabled() || processor.getMainEqEnabled(), dontSendNotification); };
        mMainEqView->onFold = [this] { processor.setMainEqSlidersShown(mMainEqView->isExpanded()); layoutEffectsPanel(); };
        // TW267: the country table (guessed flags) loads only when needed: redraw the player rows when it's ready
        GeoLocator::onTableLoaded() = [this] { if (mPeerContainer) mPeerContainer->updatePeerViews(); };
        // test copies only (TW268): TW_TEST_BIGROOM="secs,secs,..." prints everyone's send quality at those times;
        // TW_TEST_SETFORMAT="secs|name|formatIndex" picks a send quality for one player, as if by hand
        {
            const String dumps = SystemStats::getEnvironmentVariable("TW_TEST_BIGROOM", {});
            for (auto & t : StringArray::fromTokens(dumps, ",", ""))
                Timer::callAfterDelay(t.getIntValue() * 1000, [this, t] {
                    String line;
                    for (int i = 0; i < processor.getNumberRemotePeers(); ++i)
                        line << processor.getRemotePeerUserName(i) << "=" << processor.getAudioCodeFormatName(processor.getRemotePeerAudioCodecFormat(i)) << "  ";
                    std::cout << "BIGROOM at " << t << " s (" << processor.getNumberRemotePeers() << " others, big room " << (processor.isBigRoomActive() ? "on" : "off") << "): " << line << std::endl;
                });
            // TW269: TW_TEST_HIDECHAT="secs|name,secs|name" clicks Hide chat in that player's options at those times
            for (auto & hc : StringArray::fromTokens(SystemStats::getEnvironmentVariable("TW_TEST_HIDECHAT", {}), ",", "")) {
                const auto parts = StringArray::fromTokens(hc, "|", "");
                if (parts.size() >= 2)   // "secs|name|look" only opens the options and looks, without clicking
                    Timer::callAfterDelay(parts[0].getIntValue() * 1000, [this, parts] {
                        for (int i = 0; i < processor.getNumberRemotePeers(); ++i)
                            if (processor.getRemotePeerUserName(i) == parts[1]) {
                                std::cout << "HIDECHAT test: " << (parts[2] == "look" ? "looking at" : "clicking") << " Hide chat for " << parts[1] << std::endl;
                                mPeerContainer->twTestClickHideChat(i, parts[2] != "look");
                            }
                    });
            }
            const String pick = SystemStats::getEnvironmentVariable("TW_TEST_SETFORMAT", {});
            if (pick.isNotEmpty()) {
                const auto parts = StringArray::fromTokens(pick, "|", "");
                if (parts.size() == 3)
                    Timer::callAfterDelay(parts[0].getIntValue() * 1000, [this, parts] {
                        for (int i = 0; i < processor.getNumberRemotePeers(); ++i)
                            if (processor.getRemotePeerUserName(i) == parts[1]) {
                                processor.setRemotePeerAudioCodecFormat(i, parts[2].getIntValue());
                                std::cout << "BIGROOM test: picked " << processor.getAudioCodeFormatName(parts[2].getIntValue()) << " for " << parts[1] << " by hand" << std::endl;
                            }
                    });
            }
        }
        // test copies only: TW_TEST_GEO="ip,ip,..." looks them up at 3 s (table not loaded yet) and again at 6 s
        const String geoTest = SystemStats::getEnvironmentVariable("TW_TEST_GEO", {});
        if (geoTest.isNotEmpty()) {
            for (int when : { 3000, 6000 })
                Timer::callAfterDelay(when, [geoTest, when] {
                    for (auto & ip : StringArray::fromTokens(geoTest, ",", "")) {
                        GeoLocator::Location loc;
                        const bool ok = GeoLocator::tryLookup(ip, loc);
                        std::cout << "GEO test at " << when / 1000 << " s: " << ip << " -> " << (ok ? (loc.toShortText().isEmpty() ? String("(unknown)") : loc.toShortText()) : String("not ready yet (loading)")) << std::endl;
                    }
                });
        }
        mEffectsContainer->addAndMakeVisible(mMainEqView->getHeaderComponent());
        mEffectsContainer->addAndMakeVisible(mMainEqView.get());

        // test copies only: TW_TEST_MAINEQ=... (steps separated by ';', one every 3 s, starting at 3 s):
        //   panel = open the FX panel, met = metronome on, all:<dB> = every band to that, band:<n>:<dB>, level:<dB>,
        //   on / off, preset:<name>, save:<name>, response = print how much each band's tone is raised or lowered,
        //   unfold / fold = show or hide the sliders
        const String t = SystemStats::getEnvironmentVariable("TW_TEST_MAINEQ", {});
        if (t.isNotEmpty()) {
            std::cout << "MAINEQ at start: " << (processor.getMainEqEnabled() ? "on" : "off") << ", preset \"" << processor.getMainEqParams().preset << "\", your presets: " << processor.getMainEqPresetNames().joinIntoString(", ") << std::endl;
            Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
            const auto steps = StringArray::fromTokens(t, ";", "");
            for (int k = 0; k < steps.size(); ++k) {
                const String st = steps[k].trim();
                Timer::callAfterDelay(3000 * (k + 1), [safeThis, st] {
                    if (!safeThis) return;
                    auto & v = *safeThis->mMainEqView;
                    auto p = v.twParams();
                    std::cout << "MAINEQ test step: " << st << std::endl;
                    if (st == "panel") safeThis->showEffectsConfig(true);
                    else if (st == "close") safeThis->showEffectsConfig(false);
                    else if (st == "unfold" || st == "fold") {
                        v.setExpanded(st == "unfold");
                        if (auto * box = dynamic_cast<CallOutBox*>(safeThis->effectsCalloutBox.get())) std::cout << "MAINEQ panel size now " << box->getWidth() << " x " << box->getHeight() << std::endl;
                    }
                    else if (st == "pic") {   // TW278: a picture of the FX panel (SONGSEARCH_PICS folder)
                        const String dir = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
                        if (auto * box = safeThis->effectsCalloutBox.get(); box != nullptr && dir.isNotEmpty() && !box->getLocalBounds().isEmpty()) {
                            const File f = File(dir).getChildFile("fx-" + String(Time::getMillisecondCounter() / 1000) + ".png");
                            if (FileOutputStream out (f); out.openedOk()) PNGImageFormat().writeImageToStream(box->createComponentSnapshot(box->getLocalBounds(), true, 1.0f), out);
                            std::cout << "MAINEQ picture " << f.getFullPathName() << " (" << box->getWidth() << " x " << box->getHeight() << ")" << std::endl;
                        }
                    }
                    else if (st == "met") safeThis->processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMetEnabled)->setValueNotifyingHost(1.0f);
                    else if (st == "on" || st == "off") { p.enabled = st == "on"; v.twTestSet(p); }
                    else if (st.startsWith("all:")) { for (auto & gn : p.gains) gn = st.substring(4).getFloatValue(); p.preset = {}; v.twTestSet(p); }
                    else if (st.startsWith("band:")) { const auto a = StringArray::fromTokens(st, ":", ""); p.gains[jlimit(0, TwEq::numBands - 1, a[1].getIntValue())] = a[2].getFloatValue(); p.preset = {}; v.twTestSet(p); }
                    else if (st.startsWith("level:")) { p.level = st.substring(6).getFloatValue(); p.preset = {}; v.twTestSet(p); }
                    else if (st.startsWith("preset:")) v.twTestPreset(st.substring(7));
                    else if (st.startsWith("save:")) v.twTestSavePreset(st.substring(5));
                    else if (st == "response") {
                        String r;
                        for (double f : { 31.25, 62.5, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0, 700.0 })
                            r << String(f, 0) << " Hz " << String(TwEq::Engine::responseDb(p, 48000.0, f), 1) << " dB, ";
                        std::cout << "MAINEQ response: " << r << std::endl;
                    }
                });
            }
        }
    }
    mEffectsContainer->addAndMakeVisible(mReverbTitleLabel.get());
    mEffectsContainer->addAndMakeVisible(mReverbEnabledButton.get());
    mEffectsContainer->addAndMakeVisible(mReverbModelChoice.get());
    mEffectsContainer->addAndMakeVisible(mReverbLevelSlider.get());
    mEffectsContainer->addAndMakeVisible(mReverbSizeSlider.get());
    mEffectsContainer->addAndMakeVisible(mReverbLevelLabel.get());
    mEffectsContainer->addAndMakeVisible(mReverbSizeLabel.get());
    mEffectsContainer->addAndMakeVisible(mReverbDampingLabel.get());
    mEffectsContainer->addAndMakeVisible(mReverbDampingSlider.get());
    mEffectsContainer->addAndMakeVisible(mReverbPreDelayLabel.get());
    mEffectsContainer->addAndMakeVisible(mReverbPreDelaySlider.get());
    
    

    mTopLevelContainer->addAndMakeVisible(mChatButton.get());
    mTopLevelContainer->addAndMakeVisible(mRequestsButton.get());
    mTopLevelContainer->addAndMakeVisible(mSoundboardButton.get());
    mTopLevelContainer->addAndMakeVisible(mSessionsButton.get());

    

    mTopLevelContainer->addChildComponent(mIAAHostButton.get());


    if (mRecordingButton) {
        mTopLevelContainer->addAndMakeVisible(mRecordingButton.get());
        mTopLevelContainer->addAndMakeVisible(mFileBrowseButton.get());
        mTopLevelContainer->addAndMakeVisible(mFileRecordingLabel.get());
        mTopLevelContainer->addChildComponent(mPlayButton.get());
        mTopLevelContainer->addChildComponent(mSkipBackButton.get());
        mTopLevelContainer->addChildComponent(mLoopButton.get());
        mTopLevelContainer->addChildComponent(mDismissTransportButton.get());
        mTopLevelContainer->addChildComponent(mWaveformThumbnail.get());
        mTopLevelContainer->addChildComponent(mPlaybackSlider.get());
        mTopLevelContainer->addChildComponent(mFileSendAudioButton.get());
        mTopLevelContainer->addChildComponent(mFileMenuButton.get());
    }



    //mTopLevelContainer->addAndMakeVisible(mInGainLabel.get());
    mTopLevelContainer->addAndMakeVisible(mDryLabel.get());
    mTopLevelContainer->addAndMakeVisible(mOutGainLabel.get());
    mTopLevelContainer->addAndMakeVisible(inputMeter.get());
    mTopLevelContainer->addAndMakeVisible(outputMeter.get());
    mTopLevelContainer->addAndMakeVisible (mInMixerButton.get());


    mTopLevelContainer->addAndMakeVisible (mSendChannelsChoice.get());
    //addAndMakeVisible (mSendChannelsLabel.get());


    mTopLevelContainer->addChildComponent(mChatView.get());
    mChatView->addAndMakeVisible(mChatEdgeResizer.get());
    mTopLevelContainer->addChildComponent(mSongRequestBox.get());
    mSongRequestBox->addAndMakeVisible(mRequestsEdgeResizer.get());
    mTopLevelContainer->addChildComponent(mRequestSplitBar.get());

    mTopLevelContainer->addChildComponent(mSoundboardView.get());
    mSoundboardView->addAndMakeVisible(mSoundboardEdgeResizer.get());

    mTopLevelContainer->addChildComponent(mSessionsView.get()); // added last so it sits on top when overlaid


    addAndMakeVisible(mTopLevelContainer.get());

    addChildComponent(mConnectView.get());

    // over everything
    addChildComponent(mDragDropBg.get());


    //mSettingsButton->setExplicitFocusOrder(1);
    //mConnectButton->setExplicitFocusOrder(2);

    //mChatView->setFocusContainerType(FocusContainerType::keyboardFocusContainer);

    //setFocusContainerType(FocusContainerType::keyboardFocusContainer);

    //mPublicServerConnectViewport->setViewedComponent(mPublicServerConnectContainer.get());


    inChannels = processor.getTotalNumInputChannels(); // processor.getMainBusNumInputChannels();
    outChannels = processor.getMainBusNumOutputChannels();
    
    updateLayout();
    
    updateState();

    //updateServerFieldsFromConnectionInfo();

    // Make sure that before the constructor has finished, you've set the
    // editor's size to whatever you need it to be.

    auto defbounds = processor.getLastPluginBounds();

    setSize (defbounds.getWidth(), defbounds.getHeight());


    setResizeLimits(320, 340, 10000, 10000);

    commandManager.registerAllCommandsForTarget (this);

    if (JUCEApplicationBase::isStandaloneApp()) {
#if !(JUCE_IOS || JUCE_ANDROID)
        processor.startAooServer();
#endif
        setResizable(true, false);


        commandManager.registerAllCommandsForTarget (JUCEApplication::getInstance());

        menuBarModel = std::make_unique<SonobusMenuBarModel>(*this);

        menuBarModel->setApplicationCommandManagerToWatch(&commandManager);

        
#if JUCE_MAC
        auto extraAppleMenuItems = PopupMenu();
        extraAppleMenuItems.addCommandItem(&commandManager, SonobusCommands::ShowOptions);
        
        MenuBarModel::setMacMainMenu(menuBarModel.get(), &extraAppleMenuItems);
#endif

#if (JUCE_WINDOWS || JUCE_LINUX)
        mMenuBar = std::make_unique<MenuBarComponent>(menuBarModel.get());
        //mMenuBar->setFocusContainerType(FocusContainerType::keyboardFocusContainer);
        mMenuBar->setWantsKeyboardFocus(true);
        addAndMakeVisible(mMenuBar.get());
#endif

        // look for link in clipboard        
        if (mConnectView->attemptToPasteConnectionFromClipboard()) {
            // show connect immediately
            showConnectPopup(true);
            // switch to group page
            mConnectView->showPrivateGroupTab();

            updateServerStatusLabel(TRANS("Filled in Group information from clipboard! Press 'Connect to Group' to join..."), false);
        }
        
        
        // check for update!
        // LatestVersionCheckerAndUpdater::getInstance()->checkForNewVersion (false);
        
    } else  {
        setResizable(true, true);    
    }
    
    processor.addClientListener(this);
    processor.getTransportSource().addChangeListener (this);

    // handles registering commands
    updateUseKeybindings();
        
    commandManager.commandStatusChanged();
    
    setWantsKeyboardFocus(true);
    
    startTimer(PeriodicUpdateTimerId, 1000);
    mStartupCheckT0 = Time::getMillisecondCounterHiRes();

#if (JUCE_WINDOWS || JUCE_MAC)
    if (JUCEApplicationBase::isStandaloneApp()) {
        startTimer(CheckForNewVersionTimerId, 5000);
    }
#endif

   // Make sure that before the constructor has finished, you've set the
   // editor's size to whatever you need it to be.

    //auto defbounds = processor.getLastPluginBounds();

    //setSize (defbounds.getWidth(), defbounds.getHeight());


    // to make sure transport area is initialized with the current state
    if (updateTransportWithURL(processor.getCurrentLoadedTransportURL())) {
        processor.getTransportSource().sendChangeMessage();
    }

    // SonobusTW: fixed-colour lists and boxes made above follow the theme from the start
    TwTheme::applyBgTree(this);
}

SonobusAudioProcessorEditor::~SonobusAudioProcessorEditor()
{
    GeoLocator::onTableLoaded() = nullptr;   // TW267

    LoungeSongs::close();   // SonobusTW: the Lounge Songs window goes with it
    TabletChart::server().stop();   // TW261
    TwVoice::setFindListening(false);   // TW304
    TwVoice::onFind() = nullptr;
    processor.onPopUpFromChanged = nullptr;   // TW320
    TwVoice::onView() = nullptr;
    TwVoice::onChoice() = nullptr;
    TwVoice::onCloseChart() = nullptr;
    TwVoice::findHints() = nullptr;
    ChartView::onChanged() = nullptr;
    ChartView::onPick() = nullptr;   // TW219
    ChartView::onFollowed() = nullptr;   // TW226
    ChartView::onClosed() = nullptr;   // TW223
    SongWindow::window().reset();   // TW224
    songWindowCloser() = nullptr;
    ChartView::onManyTabs() = nullptr;
    ChartView::window().reset();   // TW174: and the Chart window
    if (menuBarModel) {
        menuBarModel->setApplicationCommandManagerToWatch(nullptr);
#if JUCE_MAC
        MenuBarModel::setMacMainMenu(nullptr);
#endif
    }
    
    if (tooltipWindow) {
        tooltipWindow->parent = nullptr;
    }
    
    popTip.reset();
    
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramMainSendMute, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramMetEnabled, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramMainRecvMute, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramSendMetAudio, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramSendFileAudio, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramSendSoundboardAudio, this);
    //processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramHearLatencyTest, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramMetIsRecorded, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramMainReverbModel, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramMainReverbEnabled, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramSendChannels, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramInMonitorMonoPan, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramInMonitorPan1, this);
    processor.getValueTreeState().removeParameterListener (SonobusAudioProcessor::paramInMonitorPan2, this);


    
    processor.removeClientListener(this);
    processor.getTransportSource().removeChangeListener(this);
    
    if (mWaveformThumbnail) {
        mWaveformThumbnail->removeChangeListener (this);
    }

}

static void doActuallyQuit (int result, SonobusAudioProcessorEditor* editor)
{
    if (result != 0) {
        JUCEApplicationBase::quit();
    }
}

bool SonobusAudioProcessorEditor::requestedQuit()
{
    // allow quit if we are not connected
    if (currConnected && currGroup.isNotEmpty()) {
        // pop up confirmation
        AlertWindow::showOkCancelBox (AlertWindow::WarningIcon,
        TRANS("Quit Confirmation"),
        TRANS("You are connected, are you sure you want to quit?"),
        TRANS ("Quit"),
        String(),
        nullptr,
        ModalCallbackFunction::create (doActuallyQuit, this));
        
        return false;
    }
    return true;
}

void SonobusAudioProcessorEditor::updateUseKeybindings()
{
    commandManager.clearCommands();
    commandManager.registerAllCommandsForTarget (this);

    if (JUCEApplicationBase::isStandaloneApp()) {

        commandManager.registerAllCommandsForTarget (JUCEApplication::getInstance());
    }

    // this will use the command manager to initialise the KeyPressMappingSet with
    // the default keypresses that were specified when the targets added their commands
    // to the manager.
    commandManager.getKeyMappings()->resetToDefaultMappings();

    // having set up the default key-mappings, you might now want to load the last set
    // of mappings that the user configured.
    //myCommandManager->getKeyMappings()->restoreFromXml (lastSavedKeyMappingsXML);


    // is this even necessary? the registration thing above handles most of it with the menu commands
    if (processor.getDisableKeyboardShortcuts()) {
        removeKeyListener(commandManager.getKeyMappings());
    }
    else {
        // Now tell our top-level window to send any keypresses that arrive to the
        // KeyPressMappingSet, which will use them to invoke the appropriate commands.
        addKeyListener (commandManager.getKeyMappings());
    }

}

void SonobusAudioProcessorEditor::connectionsChanged(ConnectView *comp)
{
    updateState(false);
}

void SonobusAudioProcessorEditor::channelLayoutChanged(ChannelGroupsView *comp)
{
    //updateState();

    int sendchval = (int) processor.getSendChannels();
    mSendChannelsChoice->setSelectedId(sendchval, dontSendNotification);
    if (sendchval > 0) {
        inputMeter->setFixedNumChannels(sendchval);
    } else {
        inputMeter->setFixedNumChannels(processor.getActiveSendChannelCount());
    }

    updateLayout();

    resized();
}

void SonobusAudioProcessorEditor::internalSizesChanged(PeersContainerView *comp)
{
    resized();
}


bool SonobusAudioProcessorEditor::isInterestedInFileDrag (const StringArray& /*files*/) 
{
    return true;
}

void SonobusAudioProcessorEditor::filesDropped (const StringArray& files, int /*x*/, int /*y*/) 
{
    mDragDropBg->setVisible(false);    

    URL fileDropped = URL (File (files[0]));
    loadAudioFromURL(fileDropped);
}

void  SonobusAudioProcessorEditor::fileDragEnter (const StringArray& files, int x, int y) 
{
    // todo check to see if it's an audio file and highlight something
    mDragDropBg->setVisible(true);
}

void SonobusAudioProcessorEditor::fileDragExit (const StringArray& files)
{
    mDragDropBg->setVisible(false);    
}


void SonobusAudioProcessorEditor::configKnobSlider(Slider * slider)
{
    //slider->setVelocityBasedMode(true);
    //slider->setVelocityModeParameters(2.5, 1, 0.05);
    //slider->setTextBoxStyle(Slider::NoTextBox, true, 40, 18);
    slider->setSliderStyle(Slider::SliderStyle::RotaryHorizontalVerticalDrag);
    slider->setTextBoxStyle(Slider::TextBoxAbove, true, 60, 14);
    slider->setMouseDragSensitivity(128);
    slider->setScrollWheelEnabled(false);
    //slider->setPopupDisplayEnabled(true, false, this);
    slider->setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    slider->setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    slider->setColour(Slider::textBoxTextColourId, Colour(0x90eeeeee));
    slider->setColour(TooltipWindow::textColourId, Colour(0xf0eeeeee));

    slider->setLookAndFeel(&sonoSliderLNF);
}

void SonobusAudioProcessorEditor::configLevelSlider(Slider * slider)
{
    //slider->setVelocityBasedMode(true);
    //slider->setVelocityModeParameters(2.5, 1, 0.05);
    //slider->setTextBoxStyle(Slider::NoTextBox, true, 40, 18);
    slider->setSliderStyle(Slider::SliderStyle::LinearHorizontal);
    slider->setTextBoxStyle(Slider::TextBoxAbove, true, 50, 14);
    slider->setMouseDragSensitivity(128);
    slider->setScrollWheelEnabled(false);
    //slider->setPopupDisplayEnabled(true, false, this);
    slider->setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    slider->setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    slider->setColour(Slider::textBoxTextColourId, Colour(0x90eeeeee));
    slider->setColour(TooltipWindow::textColourId, Colour(0xf0eeeeee));

    slider->setLookAndFeel(&sonoSliderLNF);
}




//////////////////
// these client listener callbacks will be from a different thread

void SonobusAudioProcessorEditor::aooClientConnected(SonobusAudioProcessor *comp, bool success, const String & errmesg) 
{
    DBG("Client connect success: " <<  (int) success << "  mesg: " << errmesg);
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::ConnectEvent, success, errmesg));
    }
    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::aooClientDisconnected(SonobusAudioProcessor *comp, bool success, const String & errmesg) 
{
    DBG("Client disconnect success: " << (int) success <<  "  mesg: " << errmesg);
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::DisconnectEvent, success, errmesg));
    }
    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::aooClientLoginResult(SonobusAudioProcessor *comp, bool success, const String & errmesg)  
{
    DBG("Client login success: " << (int)success << "  mesg: " << errmesg);
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::LoginEvent, success, errmesg));
    }
    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::aooClientGroupJoined(SonobusAudioProcessor *comp, bool success, const String & group,  const String & errmesg) 
{
    DBG("Client join group " << group << " success: " << (int)success  << "  mesg: " << errmesg);
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::GroupJoinEvent, group, success, errmesg));
    }
    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::aooClientGroupLeft(SonobusAudioProcessor *comp, bool success, const String & group, const String & errmesg)  
{
    DBG("Client leave group " << group << " success: " << (int)success << "   mesg: " << errmesg);
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::GroupLeaveEvent, group, success, errmesg));
    }
    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::aooClientPublicGroupModified(SonobusAudioProcessor *comp, const String & group, int count, const String & errmesg)
{
    DBG("Public group add/modified " << group << " count: " << (int)count << "   mesg: " << errmesg);
    {
        const ScopedLock sl (clientStateLock);
        clientEvents.add(ClientEvent(ClientEvent::PublicGroupModifiedEvent, group, true, errmesg));
    }
    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::aooClientPublicGroupDeleted(SonobusAudioProcessor *comp, const String & group,  const String & errmesg)
{
    DBG("Public group delete " << group << "   mesg: " << errmesg);
    {
        const ScopedLock sl (clientStateLock);
        clientEvents.add(ClientEvent(ClientEvent::PublicGroupDeletedEvent, group, true, errmesg));
    }
    triggerAsyncUpdate();
}


void SonobusAudioProcessorEditor::aooClientPeerJoined(SonobusAudioProcessor *comp, const String & group, const String & user)  
{
    DBG("Client peer '" << user  << "' joined group '" <<  group << "'");
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::PeerJoinEvent, group, true, "", user));
    }
    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::aooClientPeerPendingJoin(SonobusAudioProcessor *comp, const String & group, const String & user) 
{
    DBG("Client peer '" << user  << "' pending join group '" <<  group << "'");
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::PeerPendingJoinEvent, group, true, "", user));
    }
    triggerAsyncUpdate();    
}

void SonobusAudioProcessorEditor::aooClientPeerJoinFailed(SonobusAudioProcessor *comp, const String & group, const String & user)
{
    DBG("Client peer '" << user  << "' FAILed to join group '" <<  group << "'");
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::PeerFailedJoinEvent, group, true, "", user));
    }
    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::aooClientPeerJoinBlocked(SonobusAudioProcessor *comp, const String & group, const String & user, const String & address, int port)
{
    DBG("Client peer '" << user  << "' with address: " << address << " : " << port <<  " BLOCKED from joining group '" <<  group << "'");
    {
        const ScopedLock sl (clientStateLock);
        clientEvents.add(ClientEvent(ClientEvent::PeerBlockedJoinEvent, group, true, address, user, port));
    }
    triggerAsyncUpdate();
}


void SonobusAudioProcessorEditor::aooClientPeerLeft(SonobusAudioProcessor *comp, const String & group, const String & user)  
{
    DBG("Client peer '" << user  << "' left group '" <<  group << "'");
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::PeerLeaveEvent, group, true, "", user));
    }
    triggerAsyncUpdate();

}

void SonobusAudioProcessorEditor::aooClientError(SonobusAudioProcessor *comp, const String & errmesg)  
{
    DBG("Client error: " <<  errmesg);
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::Error, errmesg));
    }
    
    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::aooClientPeerChangedState(SonobusAudioProcessor *comp, const String & mesg)
{
    {
        const ScopedLock sl (clientStateLock);        
        clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, mesg));
    }
    
    triggerAsyncUpdate();    
}

void SonobusAudioProcessorEditor::sbChatEventReceived(SonobusAudioProcessor *comp, const SBChatEvent & mesg)
{
    haveNewChatEvents = true;

    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::peerRequestedLatencyMatch(SonobusAudioProcessor *comp, const String & username, float latency)
{
    {
        const ScopedLock sl (clientStateLock);
        clientEvents.add(ClientEvent(ClientEvent::PeerRequestedLatencyMatchEvent, username, latency));
    }

    triggerAsyncUpdate();
}

void SonobusAudioProcessorEditor::peerSuggestedNewGroup(SonobusAudioProcessor *comp, const String & username, const String & newgroup, const String & passwd, bool isPublic, const StringArray & others)
{
    {
        const ScopedLock sl (clientStateLock);
        clientEvents.add( ClientEvent::makeSuggestedNewGroupEvent(username, newgroup,  passwd, isPublic, others));
    }

    triggerAsyncUpdate();
}


void SonobusAudioProcessorEditor::peerBlockedInfoChanged(SonobusAudioProcessor *comp, const String & username, bool blocked)
{
    {
        const ScopedLock sl (clientStateLock);
        clientEvents.add(ClientEvent(ClientEvent::PeerBlockedInfoChangedEvent, username, blocked));
    }

    triggerAsyncUpdate();

}


//////////////////////////


void SonobusAudioProcessorEditor::choiceButtonSelected(SonoChoiceButton *comp, int index, int ident)
{
    if (comp == mReverbModelChoice.get()) {
        processor.setMainReverbModel((SonobusAudioProcessor::ReverbModel) ident);
    }
    else if (comp == mSendChannelsChoice.get()) {
        float fval = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramSendChannels)->convertTo0to1(ident);
        processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramSendChannels)->setValueNotifyingHost(fval);
        updateLayout();
    }
}


bool SonobusAudioProcessorEditor::updatePeerState(bool force)
{
    if (!mPeerContainer) return false;
    
    if (force || mPeerContainer->getPeerViewCount() != processor.getNumberRemotePeers()) {
        mPeerContainer->rebuildPeerViews();
        updateLayout();
        resized();
        
        if (patchbayCalloutBox) {
            mPatchMatrixView->updateGridLayout();
            mPatchMatrixView->updateGrid();
        }

        updateState(false);
        return true;
    }
    else {
        mPeerContainer->updatePeerViews();

        if (patchbayCalloutBox) {
            mPatchMatrixView->updateGrid();
        }
        return false;
    }        
}


void SonobusAudioProcessorEditor::updateChannelState(bool force)
{
    //if (force || inChannels != processor.getMainBusNumInputChannels() || outChannels != processor.getMainBusNumOutputChannels()) {
    if (force || inChannels != processor.getTotalNumInputChannels() || outChannels != processor.getMainBusNumOutputChannels()) {
        inChannels = processor.getTotalNumInputChannels(); // processor.getMainBusNumInputChannels();
        outChannels = processor.getMainBusNumOutputChannels();
        updateLayout();
        updateState();
        resized();
    }    
}

void SonobusAudioProcessorEditor::updateOptionsState(bool ignorecheck)
{
    if (mOptionsView != nullptr)  {
        mOptionsView->updateState();
    }
}


void SonobusAudioProcessorEditor::updateTransportState()
{
    if (mPlayButton) {
        if (!mCurrentAudioFile.isEmpty()) {

            mPlayButton->setVisible(true);
            mLoopButton->setVisible(true);
            mSkipBackButton->setVisible(true);
            mDismissTransportButton->setVisible(true);
            mWaveformThumbnail->setVisible(true);
            mPlaybackSlider->setVisible(true);
            mFileSendAudioButton->setVisible(true);
            mFileMenuButton->setVisible(true);
            mFileAreaBg->setVisible(true);
        } else {
            mPlayButton->setVisible(false);
            mLoopButton->setVisible(false);
            mSkipBackButton->setVisible(false);
            mDismissTransportButton->setVisible(false);
            mWaveformThumbnail->setVisible(false);
            mPlaybackSlider->setVisible(false);
            mFileSendAudioButton->setVisible(false);
            mFileMenuButton->setVisible(false);
            mFileAreaBg->setVisible(false);
        }

        mPlayButton->setToggleState(processor.getTransportSource().isPlaying(), dontSendNotification);

        mPlaybackSlider->setValue(processor.getFilePlaybackGain(), dontSendNotification);
        
    }
}



void SonobusAudioProcessorEditor::timerCallback(int timerid)
{
    if (timerid == PeriodicUpdateTimerId) {

        if (mStartupCheckState < 3) startupRoomCheckTick();
        updateSongBanner();
        // TW268: Big rooms - switch to compressed sound when more than 6 others are here (if ticked in Options)
        {
            const String bigNote = processor.twCheckBigRoom();
            if (bigNote.isNotEmpty()) {
                std::cout << "BIGROOM " << bigNote << std::endl;
                if (mChatView) mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::SystemType, processor.getCurrentJoinedGroup(), "", "", "", bigNote));
                if (mPeerContainer) mPeerContainer->updatePeerViews();
            }
        }
        // TW223: a song called from Call a song opened in your web browser: when you come back to SonobusTW, the window opens again
        SongWindow::keepAbove(Process::isForegroundProcess());   // TW224
        if (mSongResumePending && !mSongResumeInApp && !ChartView::noBrowser()) {
            if (!Process::isForegroundProcess()) mSongResumeLeft = true;
            else if (mSongResumeLeft) resumeSongPanel();
        }
        // TW171: someone's Song Wheel arrived: spin the same wheel here
        {
            const int wc = processor.getSongWheelCount();
            if (mSongWheelShown < 0) mSongWheelShown = wc;
            else if (wc != mSongWheelShown) {
                mSongWheelShown = wc;
                LoungeSongs::playWheel(processor, songCalledHere(), processor.getSongWheel());
            }
        }

        TabletAdb::inRoom() = processor.getNumberRemotePeers() > 0 || processor.getCurrentJoinedGroup().isNotEmpty();   // TW316: no tablet search then
        // SonobusTW: every 2 s share our connection times, and re-check Leader mode
        {
            const double now = Time::getMillisecondCounterHiRes();
            if (now >= mTwPathsAtMs) {
                mTwPathsAtMs = now + 2000.0;
                processor.updateTwPaths();
                updateRoomLimitNotes();
                processor.updateSongShare();
                if (processor.isLeaderModeActive()) { processor.updateLeaderMode(); updateLeaderButton(); }
                if (processor.isEarSyncActive()) processor.updateEarSync();
                updateEarButton();
            }
        }
        // SonobusTW Jamulus Mode: every 2 s, re-check everyone (people joining/leaving,
        // others turning Jamulus Mode on/off) and adjust only what changed
        if (processor.isJamulusModeActive()) {
            const double now = Time::getMillisecondCounterHiRes();
            if (now >= mJamRemeasureAtMs) {
                mJamRemeasureAtMs = now + 2000.0;
                processor.updateJamulusMode();
                updateJamulusButton();
            }
        }

        bool stateUpdated = updatePeerState();
        
        updateChannelState();
        
        if (!stateUpdated && (currGroup != processor.getCurrentJoinedGroup()
                              || currConnected != processor.isConnectedToServer()
                              )) {
            updateState();
        }
        
        double nowstamp = Time::getMillisecondCounterHiRes() * 1e-3;
        if (serverStatusFadeTimestamp > 0.0 && nowstamp >= serverStatusFadeTimestamp) {
            Desktop::getInstance().getAnimator().fadeOut(mMainStatusLabel.get(), 500);
            serverStatusFadeTimestamp = 0.0;
        }
        
        if (processor.isRecordingToFile() && mFileRecordingLabel) {
            mFileRecordingLabel->setText(SonoUtility::durationToString(processor.getElapsedRecordTime(), true), dontSendNotification);
        }

        if (processor.isConnectedToServer() && processor.getCurrentJoinedGroup().isNotEmpty()) {
            mConnectionTimeLabel->setText(SonoUtility::durationToString(processor.getElapsedConnectedTime(), true), dontSendNotification);
            mConnectionTimeLabel->setEnabled(true);
        }

        if (!tooltipWindow && getParentComponent()) {
            Component* dw = this; //this->findParentComponentOfClass<DocumentWindow>();
            if (!dw)
                dw = this->findParentComponentOfClass<AudioProcessorEditor>();
            if (!dw)
                dw = this->findParentComponentOfClass<Component>();
            //if (!dw)
            //    dw = this;

            if (dw) {
                tooltipWindow = std::make_unique<CustomTooltipWindow>(this, dw);
            }

            // first time thing
            mConnectButton->grabKeyboardFocus();
        }

        if (processor.getLastChatShown() != mChatView->isVisible()) {
            showChatPanel(processor.getLastChatShown(), false);
            resized();
        }
        else if (processor.getLastSoundboardShown() != mSoundboardView->isVisible()) {
            showSoundboardPanel(processor.getLastSoundboardShown(), false);
            resized();
        }

        if (processor.getLastRequestsShown() != mSongRequestBox->isVisible()) {
            showRequestsPanel(processor.getLastRequestsShown(), false);
            resized();
        }

        // TW198: the chat button lights for new chat, the requests button for a new request since you last had Song requests open
        {
            const int rc = processor.getSongRequests().size();
            if (mSongRequestBox->isVisible() || mRequestsSeenCount < 0) mRequestsSeenCount = rc;
            else if (rc < mRequestsSeenCount) mRequestsSeenCount = rc;
            mChatButton->setToggleState(mChatView->haveNewSinceLastView(), dontSendNotification);
            mRequestsButton->setToggleState(rc > mRequestsSeenCount, dontSendNotification);
        }

        auto anyrec = processor.isAnyRemotePeerRecording() || processor.isRecordingToFile();
        if (mPeerRecImage->isVisible() != anyrec) {
            mPeerRecImage->setVisible(anyrec);
            mPeerRecImage->repaint();
            resized();
        }

#if 0
        if (JUCEApplicationBase::isStandaloneApp() && getAudioDeviceManager())
        {
            if (auto * ad = getAudioDeviceManager()->getCurrentAudioDevice()) {
                int inlat = ad->getInputLatencyInSamples();
                int outlat = ad->getOutputLatencyInSamples();
                int bufsize = ad->getCurrentBufferSizeSamples();
                
                DBG("InLat: " << inlat << "  OutLat: " << outlat << "  bufsize: " << bufsize);
            }
        }
#endif
        
#if JUCE_IOS
        if (JUCEApplicationBase::isStandaloneApp()) {
            bool iaaconn = isInterAppAudioConnected();
            if (iaaconn != iaaConnected) {
                iaaConnected = iaaconn;
                DBG("Interapp audio state changed: " << (int) iaaConnected);
                if (iaaConnected) {
                    iaaHostIcon = getIAAHostIcon(78);
                    DrawableImage randimg;
                    randimg.setImage(iaaHostIcon);
                    mIAAHostButton->setImages(&randimg);
                }
                updateLayout();
                updateState();
            }
            
        }
#endif
    }
    else if (timerid == CheckForNewVersionTimerId) {
        if (getShouldCheckForNewVersionValue) {
            Value * val = getShouldCheckForNewVersionValue();
            if (val && (bool)val->getValue()) {
                DBG("Checking for new version");
                LatestVersionCheckerAndUpdater::getInstance()->checkForNewVersion (false);
            }
        }
        stopTimer(CheckForNewVersionTimerId);
    }
}


void SonobusAudioProcessorEditor::textEditorReturnKeyPressed (TextEditor& ed)
{
    DBG("Return pressed");

}

void SonobusAudioProcessorEditor::textEditorEscapeKeyPressed (TextEditor& ed)
{
}

void SonobusAudioProcessorEditor::textEditorTextChanged (TextEditor&)
{
}


void SonobusAudioProcessorEditor::textEditorFocusLost (TextEditor& ed)
{

}




void SonobusAudioProcessorEditor::buttonClicked (Button* buttonThatWasClicked)
{
    if (buttonThatWasClicked == mConnectButton.get() || buttonThatWasClicked == mAltConnectButton.get()) {
        
        if (processor.isConnectedToServer() && processor.getCurrentJoinedGroup().isNotEmpty() && buttonThatWasClicked != mAltConnectButton.get()) {
            mConnectionTimeLabel->setText(TRANS("Last Session: ") + SonoUtility::durationToString(processor.getElapsedConnectedTime(), true), dontSendNotification);
            mConnectButton->setTextJustification(Justification::centredTop);
            mConnectionTimeLabel->setEnabled(true);

            if (processor.getWatchPublicGroups()) {
                processor.leaveServerGroup(processor.getCurrentJoinedGroup());
            }
            else {
                processor.disconnectFromServer();
            }
            updateState();
        }
        else {

            if (buttonThatWasClicked != mAltConnectButton.get()) {
                mConnectionTimeLabel->setText("", dontSendNotification);
                mConnectionTimeLabel->setEnabled(false);
                mConnectButton->setTextJustification(Justification::centred);
            }

            if (!mConnectView->isVisible()) {
                showConnectPopup(true);
            } else {
                showConnectPopup(false);
            }
        }
        
    }
    else if (buttonThatWasClicked == mSetupAudioButton.get()) {
        if (!settingsCalloutBox) {
            showSettings(true);
            if (mOptionsView) {
                mOptionsView->showAudioTab();
            }
        }
    }
    else if (buttonThatWasClicked == mPatchbayButton.get()) {
        if (!patchbayCalloutBox) {
            showPatchbay(true);
        } else {
            showPatchbay(false);
        }        
    }
    else if (buttonThatWasClicked == mInMixerButton.get()) {

        mInputChannelsContainer->setVisible(mInMixerButton->getToggleState());
        mInputChannelsContainer->rebuildChannelViews();
        resized();

    }
    else if (buttonThatWasClicked == mMetConfigButton.get()) {
        if (!metCalloutBox) {
            showMetConfig(true);
        } else {
            showMetConfig(false);
        }        
    }
    else if (buttonThatWasClicked == mEffectsButton.get()) {
        if (!effectsCalloutBox) {
            showEffectsConfig(true);
        } else {
            showEffectsConfig(false);
        }        
    }
    else if (buttonThatWasClicked == mBufferMinButton.get()) {
        resetJitterBufferForAll();
    }
    else if (buttonThatWasClicked == mMainMuteButton.get()) {
        // allow or disallow sending to all peers, handled by button attachment

        if (mMainMuteButton->getToggleState()) {
            showPopTip(TRANS("Not sending your audio anywhere"), 3000, mMainMuteButton.get());
        } else {
            showPopTip(TRANS("Sending your audio to others"), 3000, mMainMuteButton.get());
        }
    }
    else if (buttonThatWasClicked == mMonDelayButton.get()) {
        if (!monDelayCalloutBox) {
            showMonitorDelayView(true);
        } else {
            showMonitorDelayView(false);
        }
    }
    else if (buttonThatWasClicked == mInSoloButton.get()) {
        if (ModifierKeys::currentModifiers.isAltDown()) {
            // exclusive solo this one
            for (int j=0; j < processor.getNumberRemotePeers(); ++j) {
                processor.setRemotePeerSoloed(j, false);
            }
        }
        updatePeerState();
    }
    else if (buttonThatWasClicked == mMainRecvMuteButton.get()) {
        // allow or disallow sending to all peers, handled by button attachment

        if (processor.getNumberRemotePeers() > 0 && settingsCalloutBox == nullptr) {
            if (mMainRecvMuteButton->getToggleState()) {
                showPopTip(TRANS("Muted everyone"), 3000, mMainRecvMuteButton.get());
            } else {
                showPopTip(TRANS("Unmuted all who were not muted previously"), 3000, mMainRecvMuteButton.get());
            }
        }
    }
    else if (buttonThatWasClicked == mMetSendButton.get()) {
        // handled by button attachment
        if (mMetSendButton->isVisible()) {
            if (mMetSendButton->getToggleState()) {
                showPopTip(TRANS("Sending your metronome to all users"), 3000, mMetSendButton.get());
            } else {
                showPopTip(TRANS("Now only you will hear your metronome"), 3000, mMetSendButton.get());
            }
        }
    }
    else if (buttonThatWasClicked == mFileSendAudioButton.get()) {
        // handled by button attachment
        if (mFileSendAudioButton->isVisible()) {
            if (mFileSendAudioButton->getToggleState()) {
                showPopTip(TRANS("Sending file playback to all users"), 3000, mFileSendAudioButton.get());
            } else {
                showPopTip(TRANS("Now only you will hear the file playback"), 3000, mFileSendAudioButton.get());
            }
        }
    }
    else if (buttonThatWasClicked == mPeerLayoutMinimalButton.get()) {
        processor.setPeerDisplayMode( SonobusAudioProcessor::PeerDisplayModeMinimal);
        mPeerContainer->setPeerDisplayMode(SonobusAudioProcessor::PeerDisplayModeMinimal);
        updateState();
    }
    else if (buttonThatWasClicked == mPeerLayoutFullButton.get()) {
        processor.setPeerDisplayMode( SonobusAudioProcessor::PeerDisplayModeFull);
        mPeerContainer->setPeerDisplayMode(SonobusAudioProcessor::PeerDisplayModeFull);
        updateState();
    }

    else if (buttonThatWasClicked == mMainLinkButton.get()) {

        showGroupMenu(true);

    }

    else if (buttonThatWasClicked == mSettingsButton.get()) {
        if (!settingsWasShownOnDown) {
            showSettings(true);
        }
    }
    else if (buttonThatWasClicked == mIAAHostButton.get()) {
        if (iaaConnected) {
            switchToHostApplication();
        }
    }
    else if (buttonThatWasClicked == mRecordingButton.get()) {
        if (processor.isRecordingToFile()) {
            processor.stopRecordingToFile();

            mRecordingButton->setToggleState(false, dontSendNotification);
            //updateServerStatusLabel("Stopped Recording");

            String filepath;
#if (JUCE_IOS || JUCE_ANDROID)
            if (lastRecordedFile.isLocalFile()) {
                filepath = lastRecordedFile.getLocalFile().getRelativePathFrom(File::getSpecialLocation (File::userDocumentsDirectory));
                //showPopTip(TRANS("Finished recording to ") + filepath, 4000, mRecordingButton.get(), 130);
            }
            else {
                filepath = lastRecordedFile.getFileName();
            }
#elif (JUCE_ANDROID)
            filepath = lastRecordedFile.getFileName();
#else
            if (lastRecordedFile.isLocalFile()) {
                filepath = lastRecordedFile.getLocalFile().getRelativePathFrom(File::getSpecialLocation (File::userHomeDirectory));
            }
            else {
                filepath = lastRecordedFile.getFileName();
            }
#endif

            mRecordingButton->setTooltip(TRANS("Last recorded file: ") + filepath);

            //mFileRecordingLabel->setText("Total: " + SonoUtility::durationToString(processor.getElapsedRecordTime(), true), dontSendNotification);
            mFileRecordingLabel->setText("", dontSendNotification);

            //Timer::callAfterDelay(200, []() {
            //    AccessibilityHandler::postAnnouncement(TRANS("Recording finished"), AccessibilityHandler::AnnouncementPriority::high);
            //});


            if (processor.getRecordFinishOpens()) {
                // load up recording
                loadAudioFromURL(lastRecordedFile);
                if (lastRecordedFile.isLocalFile()) {
                    mCurrOpenDir = lastRecordedFile.getLocalFile().getParentDirectory();
                }
                updateLayout();
                resized();
            }
            
        } else {

            SafePointer<SonobusAudioProcessorEditor> safeThis (this);

#if JUCE_ANDROID
            if (getAndroidSDKVersion() < 29) {
                if (! RuntimePermissions::isGranted (RuntimePermissions::writeExternalStorage))
                {
                    RuntimePermissions::request (RuntimePermissions::writeExternalStorage,
                                                 [safeThis] (bool granted) mutable
                                                 {
                        if (granted)
                            safeThis->buttonClicked (safeThis->mRecordingButton.get());
                    });
                    return;
                }
            }
#endif
            
            // create new timestamped filename (TW277: with the song showing from Call Song, if any)
            String filename = recordingBaseName(currGroup);

            auto parentDirUrl = processor.getDefaultRecordingDirectory();
            
            if (parentDirUrl.isEmpty()) {
                // only happens on android, ask for external location to store files
                
                auto alertcb = [safeThis] (int button) {
                    if (safeThis && button == 0) {
                        safeThis->requestRecordDir([safeThis] (URL recurl) mutable
                                                   {
                            //if (!recurl.isEmpty()) {
                            //    safeThis->buttonClicked (safeThis->mRecordingButton.get());
                            //}
                        });
                    }
                };
                
#if JUCE_ANDROID
                auto mbopts = MessageBoxOptions().withTitle(TRANS("Select Folder")).withMessage(TRANS("You need to first choose a folder on your device to save recordings to.")).withButton(TRANS("Choose Folder")).withButton(TRANS("Cancel")).withAssociatedComponent(this);

                AlertWindow::showAsync(mbopts, alertcb);
#else
                // just do it
                alertcb(0);
#endif
                return;
            }
            
            File parentDir;
            if (parentDirUrl.isLocalFile()) {
                parentDir = parentDirUrl.getLocalFile();
                parentDir.createDirectory();
            }

            filename += ".flac";
            
            //File file (parentDir.getNonexistentChildFile (filename, ".flac"));
            URL returl;
            
            if (processor.startRecordingToFile(parentDirUrl, filename, returl)) {
                //updateServerStatusLabel("Started recording...");
                lastRecordedFile = returl;
                String filepath;

#if (JUCE_IOS || JUCE_ANDROID)
                showPopTip(TRANS("Started recording output"), 2000, mRecordingButton.get());
#else
                //Timer::callAfterDelay(200, []() {
                //    AccessibilityHandler::postAnnouncement(TRANS("Started recording output"), AccessibilityHandler::AnnouncementPriority::high);
                //});
#endif



                if (processor.getDefaultRecordingOptions() == SonobusAudioProcessor::RecordMix) {

#if (JUCE_IOS)
                    if (lastRecordedFile.isLocalFile()) {
                        filepath = lastRecordedFile.getLocalFile().getRelativePathFrom(File::getSpecialLocation (File::userDocumentsDirectory));
                    } else {
                        filepath = lastRecordedFile.getFileName();
                    }
#elif JUCE_ANDROID
                    filepath = lastRecordedFile.getFileName();
#else
                    if (lastRecordedFile.isLocalFile()) {
                        filepath = lastRecordedFile.getLocalFile().getRelativePathFrom(File::getSpecialLocation (File::userHomeDirectory));
                    } else {
                        filepath = lastRecordedFile.getFileName();
                    }
#endif

                    mRecordingButton->setTooltip(TRANS("Recording audio to: ") + filepath);
                } else 
                {
#if (JUCE_IOS)
                    if (lastRecordedFile.isLocalFile()) {
                        filepath = lastRecordedFile.getLocalFile().getParentDirectory().getRelativePathFrom(File::getSpecialLocation (File::userDocumentsDirectory));
                    } else {
                        filepath = lastRecordedFile.getFileName();
                    }
#elif (JUCE_ANDROID)
                    filepath = lastRecordedFile.getFileName();
#else
                    if (lastRecordedFile.isLocalFile()) {
                        filepath = lastRecordedFile.getLocalFile().getParentDirectory().getRelativePathFrom(File::getSpecialLocation (File::userHomeDirectory));
                    } else {
                        filepath = lastRecordedFile.getFileName();
                    }
#endif
                    mRecordingButton->setTooltip(TRANS("Recording multi-track audio to: ") + filepath);
                }
            }
            else {
                // show error starting record
                String lasterr = processor.getLastErrorMessage();
                showPopTip(lasterr, 0, mRecordingButton.get());
            }
            
            mFileRecordingLabel->setText("", dontSendNotification);
            mRecordingButton->setToggleState(true, dontSendNotification);

        }
    }
    else if (buttonThatWasClicked == mFileBrowseButton.get()) {
        if (mFileChooser.get() == nullptr) {

            SafePointer<SonobusAudioProcessorEditor> safeThis (this);
#if JUCE_ANDROID
            if (getAndroidSDKVersion() < 29) {
                
                if (! RuntimePermissions::isGranted (RuntimePermissions::readExternalStorage))
                {
                    RuntimePermissions::request (RuntimePermissions::readExternalStorage,
                                                 [safeThis] (bool granted) mutable
                                                 {
                        if (granted)
                            safeThis->buttonClicked (safeThis->mFileBrowseButton.get());
                    });
                    return;
                }
            }
#endif
            
            if (ModifierKeys::currentModifiers.isCommandDown()) {
                // file file
                if (mCurrentAudioFile.getFileName().isNotEmpty()) {
                    mCurrentAudioFile.getLocalFile().revealToUser();
                }
                else {
                    if (mCurrOpenDir.getFullPathName().isEmpty()) {
                        mCurrOpenDir = processor.getDefaultRecordingDirectory().getLocalFile();
                        DBG("curr open dir is: " << mCurrOpenDir.getFullPathName());
                    }
                    mCurrOpenDir.revealToUser();
                }
                
            }   
            else {
                openFileBrowser();
            }
                      
        }
    }
    else if (buttonThatWasClicked == mDismissTransportButton.get()) {
        processor.getTransportSource().stop();
        loadAudioFromURL(URL());
        updateLayout();
        resized();
    }
    else if (buttonThatWasClicked == mPlayButton.get()) {
        if (mPlayButton->getToggleState()) {
            processor.getTransportSource().start();
        } else {
            processor.getTransportSource().stop();
        }
        
        commandManager.commandStatusChanged();
    }
    else if (buttonThatWasClicked == mSkipBackButton.get()) {
        processor.getTransportSource().setPosition(0.0);
        mWaveformThumbnail->updateState();
    }
    else if (buttonThatWasClicked == mLoopButton.get()) {

        if (mLoopButton->getToggleState()) {
            int64 lstart, llength;
            processor.getTransportSource().getLoopRange(lstart, llength);
            if (llength == 0 || llength == processor.getTransportSource().getTotalLength()) {
                processor.getTransportSource().setLoopRange(0, processor.getTransportSource().getTotalLength());
                mWaveformThumbnail->updateSelectionFromLoop();
            } else {
                mWaveformThumbnail->setLoopFromSelection();
            }
        }

        processor.getTransportSource().setLooping(mLoopButton->getToggleState());

        mWaveformThumbnail->updateState();
        commandManager.commandStatusChanged();
    }
    else if (buttonThatWasClicked == mFileMenuButton.get()) {
        // show file extra menu
        showFilePopupMenu(mFileMenuButton.get());
    }

    
    else {
        
       
    }
}

void SonobusAudioProcessorEditor::resetJitterBufferForAll()
{
    // do it for everyone who's on auto
    bool initCompleted = false;
    for (int j=0; j < processor.getNumberRemotePeers(); ++j)
    {
        if (processor.getRemotePeerAutoresizeBufferMode(j, initCompleted) != SonobusAudioProcessor::AutoNetBufferModeOff) {
            float buftime = 0.0;
            processor.setRemotePeerBufferTime(j, buftime);
        }
    }
}


void SonobusAudioProcessorEditor::requestRecordDir(std::function<void (URL)> callback)
{
    SafePointer<SonobusAudioProcessorEditor> safeThis (this);

    DBG("Requesting recdir");
    
    File initopendir = mCurrOpenDir;
#if JUCE_ANDROID
    initopendir = File::getSpecialLocation(File::SpecialLocationType::userMusicDirectory);
    // doesn't work
#endif
    
    mFileChooser.reset(new FileChooser(TRANS("Choose a location to store recorded files."),
                                       initopendir,
                                       "",
                                       true, false, getTopLevelComponent()));
    
    
    
    mFileChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                               [safeThis,callback] (const FileChooser& chooser) mutable
                               {
        auto results = chooser.getURLResults();
        if (safeThis != nullptr && results.size() > 0)
        {
            auto url = results.getReference (0);
            
            DBG("Chosen recdir to save in: " <<  url.toString(false));
            
#if JUCE_ANDROID
            auto docdir = AndroidDocument::fromTree(url);
            if (!docdir.hasValue()) {
                docdir = AndroidDocument::fromFile(url.getLocalFile());
            }
            
            if (docdir.hasValue()) {
                AndroidDocumentPermission::takePersistentReadWriteAccess(url);
                if (docdir.getInfo().isDirectory()) {
                    safeThis->processor.setDefaultRecordingDirectory(url);
                }
            }
#else
            if (url.isLocalFile()) {
                File lfile = url.getLocalFile();
                if (lfile.isDirectory()) {
                    safeThis->processor.setDefaultRecordingDirectory(url);
                } else {
                    auto parurl = URL(lfile.getParentDirectory());
                    safeThis->processor.setDefaultRecordingDirectory(parurl);
                }

            }
#endif
            
            if (url.isLocalFile()) {
                safeThis->mCurrOpenDir = url.getLocalFile();
                safeThis->processor.setLastBrowseDirectory(safeThis->mCurrOpenDir.getFullPathName());
            }

            callback(url);
        }
        
        if (safeThis) {
            safeThis->mFileChooser.reset();
        }
                    
    }, nullptr);
}

void SonobusAudioProcessorEditor::openFileBrowser()
{
    SafePointer<SonobusAudioProcessorEditor> safeThis (this);

#if !(JUCE_IOS || JUCE_ANDROID)
    if (mCurrOpenDir.getFullPathName().isEmpty()) {
        mCurrOpenDir = File(processor.getLastBrowseDirectory());
        DBG("curr open dir is: " << mCurrOpenDir.getFullPathName());
        
    }
#endif
    
    mFileChooser.reset(new FileChooser(TRANS("Choose an audio file to open..."),
                                       mCurrOpenDir,
#if (JUCE_IOS || JUCE_MAC)
                                       "*.wav;*.flac;*.aif;*.ogg;*.mp3;*.m4a;*.caf",
#else
                                       "*.wav;*.flac;*.aif;*.ogg;*.mp3",
#endif
                                       true, false, getTopLevelComponent()));
    
    
    
    mFileChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                               [safeThis] (const FileChooser& chooser) mutable
                               {
        auto results = chooser.getURLResults();
        if (safeThis != nullptr && results.size() > 0)
        {
            auto url = results.getReference (0);
            
            DBG("Attempting to load from: " <<  url.toString(false));
            
            if (url.isLocalFile()) {
                safeThis->mCurrOpenDir = url.getLocalFile().getParentDirectory();
                safeThis->processor.setLastBrowseDirectory(safeThis->mCurrOpenDir.getFullPathName());
            }

            safeThis->loadAudioFromURL(url);
        }
        
        if (safeThis) {
            safeThis->mFileChooser.reset();
        }
        
        safeThis->mDragDropBg->setVisible(false);    
        
    }, nullptr);
}


void SonobusAudioProcessorEditor::showSaveSettingsPreset()
{
    if (!JUCEApplicationBase::isStandaloneApp()) return;

    SafePointer<SonobusAudioProcessorEditor> safeThis (this);

    File recdir; // = File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("SonoBus Setups");
    String * recentsfolder = nullptr;
    if (getLastRecentsFolder) {
        if ((recentsfolder = getLastRecentsFolder()) != nullptr) {
            recdir = File(*recentsfolder);
        }
    }
    // TODO - on iOS we need to give it a name first

    mFileChooser.reset(new FileChooser(TRANS("Choose a location and name to store the setup"),
                                       recdir,
                                       "*.sonobus",
                                       true, false, getTopLevelComponent()));



    mFileChooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::doNotClearFileNameOnRootChange,
                               [safeThis] (const FileChooser& chooser) mutable
                               {
        auto results = chooser.getURLResults();
        if (safeThis != nullptr && results.size() > 0)
        {
            auto url = results.getReference (0);

            DBG("Chose directory: " <<  url.toString(false));

            if (url.isLocalFile()) {
                File lfile = url.getLocalFile();

                // save settings
                safeThis->saveSettingsToFile(lfile);
            }
        }

        if (safeThis) {
            safeThis->mFileChooser.reset();
        }

    }, nullptr);
}

void SonobusAudioProcessorEditor::showLoadSettingsPreset()
{
    if (!JUCEApplicationBase::isStandaloneApp()) return;

    SafePointer<SonobusAudioProcessorEditor> safeThis (this);

    File recdir; // = File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("SonoBus Setups");
    String * recentsfolder = nullptr;
    if (getLastRecentsFolder) {
        if ((recentsfolder = getLastRecentsFolder()) != nullptr) {
            recdir = File(*recentsfolder);
        }
    }

    mFileChooser.reset(new FileChooser(TRANS("Choose a setup file to load"),
                                       recdir,
                                       "*.sonobus",
                                       true, false, getTopLevelComponent()));



    mFileChooser->launchAsync (FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
                               [safeThis] (const FileChooser& chooser) mutable
                               {
        auto results = chooser.getURLResults();
        if (safeThis != nullptr && results.size() > 0)
        {
            auto url = results.getReference (0);

            DBG("Chose file: " <<  url.toString(false));

            if (url.isLocalFile()) {
                File lfile = url.getLocalFile();

                // load settings
                safeThis->loadSettingsFromFile(lfile);
            }
        }

        if (safeThis) {
            safeThis->mFileChooser.reset();
        }

    }, nullptr);
}

void SonobusAudioProcessorEditor::copySetupFromSonoBus()
{
    // the regular SonoBus settings file, next to SonobusTW's (same place SonoBus keeps it)
    PropertiesFile::Options opts;
    opts.applicationName     = "SonoBus";
    opts.filenameSuffix      = ".settings";
    opts.osxLibrarySubFolder = "Application Support/SonoBus";
   #if JUCE_LINUX
    opts.folderName          = "~/.config/sonobus";
   #else
    opts.folderName          = "";
   #endif
    const File regular = opts.getDefaultFile();
    if (!regular.existsAsFile()) {
        AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon, TRANS("No SonoBus setup found"),
                                         TRANS("The regular SonoBus doesn't seem to have been used on this computer, so there is no setup to copy. Pick your input and output in Settings > Audio instead."));
        return;
    }
    SafePointer<SonobusAudioProcessorEditor> safeThis (this);
    AlertWindow::showOkCancelBox(AlertWindow::QuestionIcon, TRANS("Copy setup from SonoBus?"),
                                 TRANS("SonobusTW will use the setup from the regular SonoBus on this computer: audio devices, inputs and effects, your name, recent groups and default settings - and how you have each person set up (their level, buffer, stereo / mono, their effects). Your Send Delay for each person is kept.\n\n"
                                       "This replaces your current SonobusTW setup, and SonobusTW's own extras (Follow the Leader, Room limit and so on) go back to their defaults. Regular SonoBus isn't changed."),
                                 TRANS("Copy"), TRANS("Cancel"), nullptr,
                                 ModalCallbackFunction::create([safeThis, regular] (int result) {
        if (result == 0 || safeThis == nullptr) return;
        if (safeThis->loadSettingsFromFile(regular)) {
            const int people = safeThis->copyPeopleFromSettingsFile(regular);
            if (safeThis->saveSettingsIfNeeded) safeThis->saveSettingsIfNeeded();
            AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon, TRANS("Setup copied"),
                                             TRANS("SonobusTW now uses your SonoBus setup, including how you have ") + String(people)
                                             + TRANS(" people set up (people connected right now get it the next time they join). If you still hear nothing, check Settings > Audio, and that SonobusTW is allowed in System Settings > Privacy & Security > Microphone."));
        }
    }));
}

// TW147: the per-person settings from a SonoBus settings file (see copyPeopleFromState)
int SonobusAudioProcessorEditor::copyPeopleFromSettingsFile (const File & file)
{
    PropertiesFile::Options opts;
    PropertiesFile propfile (file, opts);
    if (!propfile.isValidFile() || !propfile.containsKey("filterStateXML")) return 0;
    return processor.copyPeopleFromState(propfile.getValue("filterStateXML"));
}

bool SonobusAudioProcessorEditor::loadSettingsFromFile(const File & file)
{
    if (!getAudioDeviceManager || !getAudioDeviceManager()) return false;
    bool retval = true;

    PropertiesFile::Options opts;
    PropertiesFile propfile = PropertiesFile(file, opts);

    if (!propfile.isValidFile()) {
        AlertWindow::showMessageBoxAsync (AlertWindow::WarningIcon,
                                          TRANS("Error while loading"),
                                          TRANS("Couldn't read from the specified file!"));

        return false;
    }

    MemoryBlock data;

    if (propfile.containsKey("filterStateXML")) {
        String filtxml = propfile.getValue ("filterStateXML");
        data.replaceWith(filtxml.toUTF8(), filtxml.getNumBytesAsUTF8());
        if (data.getSize() > 0) {
            processor.setStateInformationWithOptions (data.getData(), (int) data.getSize(), false, true, true);
        }
        else {
            DBG("Empty XML filterstate");
            retval = false;
        }
    }
    else {
        if (data.fromBase64Encoding (propfile.getValue ("filterState")) && data.getSize() > 0) {
            processor.setStateInformationWithOptions (data.getData(), (int) data.getSize(), false, true);
        } else {
            retval = false;
        }
    }

    auto deviceManager = getAudioDeviceManager();

    auto savedAudioState = propfile.getXmlValue ("audioSetup");

    if (savedAudioState.get()) {
        std::unique_ptr<AudioDeviceManager::AudioDeviceSetup> prefSetupOptions;
        String preferredDefaultDeviceName;

        // now remove samplerate from saved state if necessary
        // as well as preferredSetupOptions

        if (!((bool)getShouldOverrideSampleRateValue()->getValue())) {
            DBG("NOT OVERRIDING SAMPLERATE");
            if (savedAudioState && savedAudioState->hasAttribute("audioDeviceRate")) {
                savedAudioState->removeAttribute("audioDeviceRate");
            }
            if (prefSetupOptions) {
                prefSetupOptions->sampleRate = 0;
            }
        }



        auto totalInChannels  = processor.getMainBusNumInputChannels();
        auto totalOutChannels = processor.getMainBusNumOutputChannels();

        deviceManager->initialise (totalInChannels,
                                   totalOutChannels,
                                   savedAudioState.get(),
                                   true,
                                   preferredDefaultDeviceName,
                                   prefSetupOptions.get());
    }

    if (!retval) {
        AlertWindow::showMessageBoxAsync (AlertWindow::WarningIcon,
                                          TRANS("Error while loading"),
                                          TRANS("Invalid setup!"));
    }

    updateState();
    updateLayout();
    resized();

    addToRecentsSetups(file);

    return retval;
}

void SonobusAudioProcessorEditor::addToRecentsSetups(const File & file)
{
    if (getRecentSetupFiles && getRecentSetupFiles()) {
        auto recents = getRecentSetupFiles();
        auto fname = file.getFullPathName();
        if (auto index = recents->indexOf(fname) >= 0) {
            // move it to the end (most recent)
            recents->move(index, recents->size()-1);
        }
        else {
            recents->add(fname);

            // limit it to 12, remove from front (oldest)
            if (recents->size() > 12) {
                recents->remove(0);
            }
        }

        // force regen of file menu
        if (menuBarModel) {
            menuBarModel->menuItemsChanged();
        }
    }

    if (getLastRecentsFolder) {
        if (auto * recentsfolder = getLastRecentsFolder()) {
            *recentsfolder = file.getParentDirectory().getFullPathName();
        }
    }

}


bool SonobusAudioProcessorEditor::saveSettingsToFile(const File & file)
{
    if (!getAudioDeviceManager || !getAudioDeviceManager()) return false;

    bool usexmlstate = true;

    MemoryBlock data;
    processor.getStateInformationWithOptions(data, false, true, usexmlstate);

    PropertiesFile::Options opts;
    PropertiesFile propfile = PropertiesFile(file, opts);

    std::unique_ptr<XmlElement> xml (getAudioDeviceManager()->createStateXml());
    propfile.setValue ("audioSetup", xml.get());

    if (usexmlstate) {
        std::unique_ptr<XmlElement> filtxml = juce::parseXML(String::createStringFromData(data.getData(), (int)data.getSize()));
        if (filtxml) {
            propfile.setValue ("filterStateXML", filtxml.get());
        }
    } else {
        propfile.setValue ("filterState", data.toBase64Encoding());
    }

    if (!propfile.save()) {

        AlertWindow::showMessageBoxAsync (AlertWindow::WarningIcon,
                                          TRANS("Error while saving"),
                                          TRANS("Couldn't write to the specified file!"));

        return false;
    }

    addToRecentsSetups(file);

    return true;
}



void SonobusAudioProcessorEditor::updateSliderSnap()
{
    // set level slider snap to mouse property based on processor state and size of slider
    auto snap = processor.getSlidersSnapToMousePosition();

    int minsize = 60;

    std::function<void(Slider *)> snapset = [&](Slider * slider){
        slider->setSliderSnapsToMousePosition(slider->getWidth() > minsize && snap);
    };

    //snapset(mInGainSlider.get());
    snapset(mOutGainSlider.get());
    snapset(mDrySlider.get());
    //snapset(mOptionsDefaultLevelSlider.get());

    mPeerContainer->applyToAllSliders(snapset);
    mInputChannelsContainer->applyToAllSliders(snapset);
}


void SonobusAudioProcessorEditor::handleURL(const String & urlstr)
{
    URL url(urlstr);
    if (url.isWellFormed()) {
        if (!currConnected || currGroup.isEmpty()) {
            if (mConnectView->handleSonobusURL(url)) {

                // connect immediately
                connectWithInfo(currConnectionInfo);

                //showConnectPopup(true);
                // switch to group page
                //mConnectTab->setCurrentTabIndex(mConnectTab->getNumTabs() > 2 ? 1 : 0);
                //updateServerStatusLabel(TRANS("Filled in Group from link! Press 'Connect to Group' to join..."), false);
            }
        }
    }
}

bool SonobusAudioProcessorEditor::loadAudioFromURL(const URL & fileurl)
{
    bool ret = false;

    if (processor.loadURLIntoTransport (fileurl)) {
        processor.getTransportSource().setLooping(mLoopButton->getToggleState());
        ret = true;
    }

    updateTransportWithURL(fileurl);

    return ret;
}

bool SonobusAudioProcessorEditor::updateTransportWithURL(const URL & fileurl)
{
    bool ret = false;

    mCurrentAudioFile = URL(fileurl);

    if (!mCurrentAudioFile.isEmpty()) {
        updateLayout();
        resized();
        ret = true;
    }

    updateTransportState();

    //zoomSlider.setValue (0, dontSendNotification);

    mWaveformThumbnail->setURL (mCurrentAudioFile);
    commandManager.commandStatusChanged();
    return ret;
}


// XXX
void SonobusAudioProcessorEditor::connectWithInfo(const AooServerConnectionInfo & info, bool allowEmptyGroup, bool copyInfoOnly)
{
    currConnectionInfo = info;

    if (!copyInfoOnly) {
        mConnectView->connectWithInfo(currConnectionInfo, allowEmptyGroup);
    }
}



void SonobusAudioProcessorEditor::toggleJamulusMode()
{
    String summary;
    if (processor.isJamulusModeActive()) {
        // turning it off takes 2 clicks (easy to hit by accident, e.g. next to the Monitor slider)
        const double now = Time::getMillisecondCounterHiRes();
        if (now >= mJamOffArmedUntilMs) {
            mJamOffArmedUntilMs = now + 3000.0;
            updateJamulusButton();
            resized();   // the button gets wider for its "Click Again to turn OFF" text
            Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
            Timer::callAfterDelay(3100, [safeThis] { if (safeThis) { safeThis->updateJamulusButton(); safeThis->resized(); } });
            return;
        }
        mJamOffArmedUntilMs = 0.0;
        resized();
        processor.stopJamulusMode();
        summary = TRANS("Jamulus Mode off: your previous settings are back.");
    }
    else if (processor.startJamulusMode(summary)) {
        updateLeaderButton();   // (Jamulus Mode turns Leader mode off)
        mJamRemeasureAtMs = Time::getMillisecondCounterHiRes() + 2000.0;
        summary << "\n\n" << TRANS("Turn off your audio interface's direct monitoring, so you only hear yourself through SonobusTW.");
    }
    updateJamulusButton();
    showPopTip(summary, 9000, mJamulusButton.get(), 320);
}

void SonobusAudioProcessorEditor::twTestPressCharts() { mSongButton->triggerClick(); }
bool SonobusAudioProcessorEditor::twTestCallBoxOpen()
{
    auto & desk = Desktop::getInstance();
    for (int i = desk.getNumComponents(); --i >= 0;)
        if (auto * cb = dynamic_cast<CallOutBox*>(desk.getComponent(i)))
            for (auto * ch : cb->getChildren()) if (dynamic_cast<SongPanel*>(ch)) { cb->dismiss(); return true; }
    if (SongWindow::isOpen()) return true;   // TW224
    return false;
}
bool SonobusAudioProcessorEditor::twTestCardShown() const { return mSongBanner && mSongBanner->isVisible(); }
String SonobusAudioProcessorEditor::twTestClickCardX()
{
    if (!mSongBanner || !mSongBanner->isVisible()) return "card not shown";
    auto & x = mSongBanner->twTestXButton();
    const auto at = getLocalPoint(&x, x.getLocalBounds().getCentre());
    auto * under = getComponentAt(at);
    String what = under == &x ? String("the x itself") : under == nullptr ? String("nothing") : String(typeid(*under).name()) + " \"" + under->getName() + "\" " + under->getBounds().toString();
    x.triggerClick();
    return "under the x (" + at.toString() + ", x " + String(x.getWidth()) + "x" + String(x.getHeight()) + " showing " + String(x.isShowing() ? "yes" : "no") + "): " + what;
}
void SonobusAudioProcessorEditor::twTestTrustNote() { if (mSongBanner) mSongBanner->twTestTrust(); }
String SonobusAudioProcessorEditor::twTestNoteText() const { return mSongBanner ? mSongBanner->noteText() : String(); }   // TW317
void SonobusAudioProcessorEditor::twTestCloseCard() { if (mSongBanner && mSongBanner->onClose) mSongBanner->onClose(); }
void SonobusAudioProcessorEditor::twTestChartButton()
{
    if (!mSongBanner) return;
    std::cout << "CHART card button \"" << mSongBanner->chartButtonText() << "\" pressed" << std::endl;
    mSongBanner->chartButtonClicked();
    Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
    Timer::callAfterDelay(1500, [safeThis] {
        if (safeThis && safeThis->mSongBanner)
            std::cout << "CHART card button now \"" << safeThis->mSongBanner->chartButtonText() << "\", Chart window "
                      << (ChartView::isOpen() ? "open" : "closed") << std::endl;
    });
}

std::function<void()> SonobusAudioProcessorEditor::songCalledHere()
{
    Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
    return [safeThis] {
        if (!safeThis) return;
        // TW223: once you're done with its chart, Call a song opens again as you left it
        safeThis->mSongResumePending = true;
        safeThis->mSongResumeInApp = ChartView::inApp();
        safeThis->mSongResumeLeft = false;
        // your own "Now playing" line in the chat, like the one everyone else gets
        const auto c = safeThis->processor.getNowPlaying();
        safeThis->mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::SelfType, safeThis->processor.getCurrentJoinedGroup(),
                                                           safeThis->processor.getCurrentUsername(), "", "", c.chatText()));
        safeThis->updateSongBanner();
    };
}

void SonobusAudioProcessorEditor::showSongPanelWithRequest (const SonobusAudioProcessor::SongRequest & r)
{
    if (SongWindow::isOpen() && SongWindow::window()->panel() != nullptr) {   // TW224: already open: the request goes in it
        SongWindow::window()->panel()->fillFromRequest(r);
        SongWindow::front();
        return;
    }
    auto panel = std::make_unique<SongPanel>(processor, songCalledHere());
    panel->fillFromRequest(r);
    if (ChartView::noBrowser()) {   // (test copies: no pop-up)
        std::cout << "SONGSEARCH title box now: \"" << panel->twTestTitle() << "\"" << std::endl; return; }
    SongWindow::show(processor, std::move(panel));   // TW224
}

void SonobusAudioProcessorEditor::twTestBoxRequest (const String & t) { if (mSongRequestBox) mSongRequestBox->twTestRequest(t); }
void SonobusAudioProcessorEditor::twTestBoxPick (int row) { if (mSongRequestBox) { mSongRequestBox->getList().refresh(); mSongRequestBox->getList().pickRow(row); } }
bool SonobusAudioProcessorEditor::twTestChatButtonLit() const { return mChatButton && mChatButton->getToggleState(); }
String SonobusAudioProcessorEditor::twTestRequestNote() const { return mSongRequestBox ? mSongRequestBox->getNote() : String(); }
String SonobusAudioProcessorEditor::twTestLayout() const
{
    auto desc = [] (const Component * c) { return c->isVisible() ? c->getBounds().toString() : String("hidden"); };
    return "window " + String(getWidth()) + "x" + String(getHeight())
         + " | requests " + desc(mSongRequestBox.get()) + " | divider " + desc(mRequestSplitBar.get())
         + " | chat " + desc(mChatView.get()) + " | soundboard " + desc(mSoundboardView.get())
         + " | split " + String(processor.getRequestsSplit(), 2);
}
bool SonobusAudioProcessorEditor::twTestRequestsButtonLit() const { return mRequestsButton && mRequestsButton->getToggleState(); }

void SonobusAudioProcessorEditor::resumeSongPanel()   // TW223
{
    mSongResumePending = false;
    mSongResumeLeft = false;
    auto panel = std::make_unique<SongPanel>(processor, songCalledHere());
    if (!panel->restoreFromResume()) return;
    SongWindow::show(processor, std::move(panel));   // TW224
}
void SonobusAudioProcessorEditor::twTestBackFromBrowser()   // test copies: as if you came back to SonobusTW from the web browser
{
    mSongResumeLeft = true;
    std::cout << "SONGSEARCH back from the web browser (waiting: " << (mSongResumePending && !mSongResumeInApp ? "yes" : "no") << ")" << std::endl;
    if (mSongResumePending && !mSongResumeInApp) resumeSongPanel();
}

void SonobusAudioProcessorEditor::showSongPanel()
{
    mSongResumePending = false;   // TW223: you opened it yourself
    SongPanel::resumeState().valid = false;
    if (SongWindow::isOpen()) { SongWindow::front(); return; }   // TW224: only one
    SongWindow::show(processor, std::make_unique<SongPanel>(processor, songCalledHere()));
}

// TW270: Next on the song card: the top song of your set-list, called for everyone (as if you'd typed it
// in Call a song and pressed Play for everyone; it's crossed off the set-list once it's called)
void SonobusAudioProcessorEditor::callNextFromSetList()
{
    const auto list = processor.getSetList();
    if (list.isEmpty()) return;
    const auto s = list.getFirst();
    std::cout << "SETLIST Next: calling \"" << s.title << "\"" << std::endl;
    SongPanel * p = nullptr;
    if (SongWindow::isOpen() && SongWindow::window()->panel() != nullptr) { p = SongWindow::window()->panel(); SongWindow::front(); }
    else {
        auto panel = std::make_unique<SongPanel>(processor, songCalledHere());
        p = panel.get();
        SongWindow::show(processor, std::move(panel));
    }
    p->fillAndCall(s);
}
String SonobusAudioProcessorEditor::twTestNextText() const { return mSongBanner && mSongBanner->isVisible() ? mSongBanner->nextText() : String("(card hidden)"); }

void SonobusAudioProcessorEditor::updateSongBanner()
{
    if (!mSongBanner) return;
    // TW320: test copies keep a list per name - read it again once the name is set
    if (ChartView::noBrowser() && processor.getCurrentUsername() != mPopUpLoadedFor) {
        mPopUpLoadedFor = processor.getCurrentUsername();
        processor.loadPopUpFrom(StringArray::fromLines(popUpFromFile(mPopUpLoadedFor).loadFileAsString()));
    }
    const int ch = processor.getSongChangeCount();
    bool show = processor.getSongCardShown();
    const int slc = processor.getSetListChangeCount();   // TW270
    const bool popUps = processor.getSongAutoCharts();   // TW317: the note and hint follow these too
    if (ch == mSongShownChange && show == mSongCardShowSeen && slc == mSetListSeenBanner
        && processor.getSongNoteChanges() == mSongNoteSeen && popUps == mSongPopUpsSeen) return;
    mSongPopUpsSeen = popUps;
    mSetListSeenBanner = slc;
    const auto c = processor.getNowPlaying();
    // TW154: a song called (by anyone) shows the card; no song (cleared, left the room) hides it
    if (ch != mSongShownChange && mSongShownChange >= 0 && !c.isEmpty() && !show) {
        processor.setSongCardShown(true);
        show = true;
        std::cout << "CHART card shown: \"" << c.title << "\" called by " << c.by << std::endl;
    }
    if (c.isEmpty() && show) {
        processor.setSongCardShown(false);
        show = false;
    }
    // TW317: someone else's chart opens by itself only if you let charts pop up and trust the caller ("for everyone"
    // calls - Lounge Songs, Play for everyone - no longer open it on their own)
    // TW320: ... and only from a site you usually use (Ultimate Guitar, the Lounge, 305Keepers, NJAMP, the Real Book,
    // Google Drive/Sheets, Chordie, your saved songlists, or a file sent by the caller) - else Open Chart on the card
    const bool usualSite = usualChartSite(c);
    const bool mayPopUp = processor.songChartMayPopUp(c) && c.at != processor.getSongNoOpenAt() && usualSite;
    if (ch != mSongShownChange && mSongShownChange >= 0 && processor.songChartMayPopUp(c) && !usualSite)
        std::cout << "CHART not opening for \"" << c.title << "\" called by " << c.by << ": not a site you usually use (" << URL(c.link).getDomain() << ")" << std::endl;
    // TW261: every called song goes to the tablet page - TW317: only your own and charts allowed to pop up
    if (ch != mSongShownChange && mSongShownChange >= 0 && !c.isEmpty()) {
        if (mayPopUp || c.by == processor.getCurrentUsername()) sendSongToTablet(c, processor.getSongJazzKey());
        else std::cout << "CHART not sent to the tablet (charts called by others don't pop up): \"" << c.title << "\"" << std::endl;
    }
    if (ch != mSongShownChange && mSongShownChange >= 0 && mayPopUp && c.at != mSongAutoOpenedAt) {
        mSongAutoOpenedAt = c.at;
        std::cout << "CHART opening for \"" << c.title << "\" called by " << c.by << " (you let charts pop up)" << std::endl;
        openSongChart(c, processor.getSongJazzKey());
    }
    // TW317: the note under the card (a song from someone you don't trust), or the "didn't pop up" hint
    {
        const bool hint = !c.isEmpty() && c.by != processor.getCurrentUsername() && (!processor.isSongTrusted(c.by) || !usualSite);   // (TW320)
        const auto n = processor.getSongNote();
        const int nc = processor.getSongNoteChanges();
        if (nc != mSongNoteSeen || hint != mSongHintSeen || ch != mSongShownChange) {
            const bool hadRow = mSongBanner->hasNoteRow();
            mSongNoteSeen = nc;
            mSongHintSeen = hint;
            mSongBanner->setNote(n, hint);
            if (!n.isEmpty()) { processor.setSongCardShown(true); show = true; }
            if (hadRow != mSongBanner->hasNoteRow()) { updateLayout(); resized(); }   // (TW322: updateLayout too, or the height stays)
        }
    }
    if (show || c.isEmpty()) mSongUnseen = false;
    // TW223: someone else called a song since: closing its chart doesn't open your Call a song window
    if (ch != mSongShownChange && mSongShownChange >= 0 && c.by != processor.getCurrentUsername()) mSongResumePending = false;
    mSongShownChange = ch;
    mSongBanner->setCard(c);
    mSongButton->setToggleState(false, dontSendNotification);   // TW154: a plain button now
    mSongButton->setButtonText(String(CharPointer_UTF8("\xe2\x99\xab ")) + TRANS("Call Song") + (mSongUnseen ? String(CharPointer_UTF8(" \xe2\x97\x8f")) : String()));
    if (mSongUnseen) mSongButton->setColour(TextButton::textColourOffId, Colour(0xffe8a33d));
    else mSongButton->removeColour(TextButton::textColourOffId);
    // TW270: Next (your set-list's top song); with songs lined up and nothing called yet, the card shows for it
    const auto setList = processor.getSetList();
    mSongBanner->setNext(setList.isEmpty() ? String() : setList.getFirst().title, setList.size());
    mSongCardShowSeen = show;
    const bool nextHidden = mNextHiddenAtSong == ch && mNextHiddenAtSetList == slc;   // TW297: its x was pressed
    const bool bannerShow = show || (c.isEmpty() && !setList.isEmpty() && !nextHidden);
    if (bannerShow != mSongBannerShown) {
        mSongBannerShown = bannerShow;
        mSongBanner->setVisible(bannerShow);
        updateLayout();
        resized();
    }
}

void SonobusAudioProcessorEditor::updateLeaderButton()
{
    if (!mLeaderButton) return;
    const bool on = processor.isLeaderModeActive();
    const String text = on ? TRANS("LEAD: ") + processor.getLeaderName() : TRANS("FOL LDR");   // TW251
    const bool widthChanged = mLeaderButton->getToggleState() != on;
    mLeaderButton->setToggleState(on, dontSendNotification);
    if (mLeaderButton->getButtonText() != text) mLeaderButton->setButtonText(text);
    if (widthChanged) resized();
}

void SonobusAudioProcessorEditor::updateEarButton()
{
    if (!mEarButton) return;
    const bool on = processor.isEarSyncActive();
    if (mEarButton->getToggleState() != on) mEarButton->setToggleState(on, dontSendNotification);
    String tip;
    if (!on) tip = TRANS("Hear in sync: everyone's sound reaches your ears the same number of ms after they play it (faster ones wait a bit longer). Only what you hear changes. Click again to put everything back.");
    else {
        const auto st = processor.getEarSyncStatus();
        if (st.count == 0) tip = TRANS("Hear in sync is on - nobody measured yet.");
        else {
            tip << TRANS("Hear in sync is on: everyone reaches your ears ") << (int) std::lround(st.targetMs) << TRANS(" ms after they play.");
            for (auto & p : st.people)
                tip << "\n  " << p.name << ": " << (int) std::lround(p.baseMs) << " ms" << (p.padMs >= 0.5f ? " + " + String((int) std::lround(p.padMs)) + TRANS(" ms wait") : String());
            for (auto & m : st.notSynced)
                tip << "\n" << m.name << TRANS(" would need ") << (int) std::lround(m.shortMs) << TRANS(" ms more than the limit - heard that much early.");
            tip << "\n" << TRANS("Click to turn off (puts everyone's receive buffer back).");
        }
    }
    if (mEarButton->getTooltip() != tip) mEarButton->setTooltip(tip);
}

void SonobusAudioProcessorEditor::showLeaderPanel()
{
    Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
    auto panel = std::make_unique<LeaderPanel>(processor, [safeThis] {
        if (!safeThis) return;
        safeThis->updateLeaderButton();
        safeThis->updateJamulusButton();   // (Leader mode turns Jamulus Mode off)
        safeThis->updateEarButton();       // (and Hear in sync)
        safeThis->resized();
    });
    CallOutBox::launchAsynchronously(std::move(panel), mLeaderButton->getScreenBounds(), nullptr);
}

void SonobusAudioProcessorEditor::updateJamulusButton()
{
    if (!mJamulusButton) return;
    const bool on = processor.isJamulusModeActive();
    mJamulusButton->setToggleState(on, dontSendNotification);
    const auto sel = processor.getJamulusEffectiveSelection();   // what the group uses (after votes)
    const auto myVote = processor.getJamulusSelection();
    // a "*" shows a voted choice is in use (not the default: first in the room is the server)
    const bool armed = on && Time::getMillisecondCounterHiRes() < mJamOffArmedUntilMs;   // waiting for the 2nd click
    mJamulusButton->setButtonText(armed ? TRANS("Click Again to turn OFF")
                                  : on ? (TRANS("JAM ") + String((int) std::lround(processor.getJamulusSelfMs())) + "ms"
                                          + (sel.mode != SonobusAudioProcessor::JamSelAuto ? "*" : ""))
                                       : TRANS("JAMUL"));   // TW251
    if (mJamVolunteerMark) {
        // red * while you're taking extra delay so others have less
        const bool vol = on && processor.getJamulusCanVolunteer() && processor.getJamulusVolunteerMs() > 0.0f;
        if (mJamVolunteerMark->isVisible() != vol) mJamVolunteerMark->setVisible(vol);
    }
    if (mJamulusMenuButton && mJamulusMenuButton->isVisible() != on) {
        mJamulusMenuButton->setVisible(on);
        updateLayout();   // rebuild the toolbar so the arrow gets its place
        resized();
    }
    if (on) {
        const int shared = processor.getJamulusModeSharedCount();
        String setby;
        const String hub = processor.getJamulusHub();
        if (processor.getJamulusVirtualServer())
            setby = TRANS("Virtual server at the best spot in the middle: everyone hears each other as soon as their real connections allow. ");
        else if (hub.isNotEmpty())
            setby = (hub == processor.getCurrentUsername() ? TRANS("You are the server (hub)") : hub + TRANS(" is the server (hub)"))
                    + (sel.mode == SonobusAudioProcessor::JamSelAuto ? TRANS(" - joined the room first") : TRANS(" - voted"))
                    + TRANS(": everyone's delay depends on their connection to the server. ");
        else if (sel.mode == SonobusAudioProcessor::JamSelPerson) setby = TRANS("Everyone equal, delay set by ") + sel.who + ". ";
        else if (sel.mode == SonobusAudioProcessor::JamSelCustom) setby = TRANS("Everyone equal, custom delay. ");
        else                                                      setby = TRANS("Everyone equal (slowest connection). ");
        if (processor.getJamulusSelectionNote().isNotEmpty()) setby << processor.getJamulusSelectionNote() << " ";
        if (myVote.mode != SonobusAudioProcessor::JamSelAuto
            && !(myVote.mode == sel.mode && myVote.who == sel.who && roundToInt(myVote.ms) == roundToInt(sel.ms)))
            setby << TRANS("Your vote is waiting for someone else to agree. ");
        String volText;
        if (processor.getJamulusVolunteerMs() > 0.0f && !processor.getJamulusCanVolunteer() && processor.getJamulusModeSharedCount() == 0)
            volText << TRANS("Your extra delay is paused: nobody else is in Jamulus Mode right now. ");
        else if (processor.getJamulusVolunteerMs() > 0.0f)
            volText << TRANS("You're volunteering ") << (int) processor.getJamulusVolunteerMs() << TRANS(" ms extra, so you hear yourself after ")
                    << (int) std::lround(processor.getJamulusSelfMs()) << " ms. ";
        else if (processor.getJamulusOthersReductionMs() > 0.5f)
            volText << TRANS("Someone is volunteering extra delay, so you have ") << (int) std::lround(2.0f * processor.getJamulusOthersReductionMs()) << TRANS(" ms less. ");
        mJamulusButton->setTooltip(TRANS("Jamulus Mode is on: you hear yourself ") + String((int) std::lround(processor.getJamulusSelfMs()))
                                   + TRANS(" ms after playing") + (hub.isEmpty() && !processor.getJamulusVirtualServer() ? TRANS(" (shared delay ") + String((int) processor.getJamulusModeTargetMs()) + " ms). " : String(". ")) + volText
                                   + TRANS("Others hear you consistently.") + (shared > 0 ? " " + String(shared) + TRANS(" other SonobusTW user(s) in Jamulus Mode share this delay.") : String())
                                   + " " + setby + TRANS("Click twice to turn it off; use the arrow next to it to choose the server or the delay."));
    } else {
        mJamulusButton->setTooltip(TRANS("Jamulus Mode: you hear everyone, including yourself, with the same delay, and everyone hears you with that delay too - like playing through a Jamulus server. If others in the room also turn it on (SonobusTW), you all share one delay automatically. Turn off your audio interface's direct monitoring while it's on."));
    }
}

void SonobusAudioProcessorEditor::showJamulusMenu()
{
    if (!processor.isJamulusModeActive()) return;
    using JSel = SonobusAudioProcessor;

    auto cands = processor.getJamulusCandidates();
    auto hubCands = processor.getJamulusHubCandidates();
    const auto eff = processor.getJamulusEffectiveSelection();
    const auto mine = processor.getJamulusSelection();
    const auto votes = processor.getJamulusVotes();
    const int needed = SonobusAudioProcessor::jamVotesNeeded;

    // who would be left behind (and by how much) if the delay were T
    auto behindText = [&cands](float T, const String & except) {
        StringArray parts;
        for (auto & c : cands) {
            if (c.name == except) continue;
            const int behind = (int) std::lround(c.needMs - T);
            if (behind >= 1) parts.add((c.isMe ? TRANS("you") : c.name) + " ~" + String(behind) + " ms");
        }
        return parts.isEmpty() ? String() : ("  " + TRANS("behind: ") + parts.joinIntoString(", "));
    };
    // votes for a proposal, e.g. "  [votes 1 of 2: Ana]"
    auto voteText = [&votes, needed](int mode, const String & who, float ms) {
        for (auto & v : votes) {
            if (v.mode == mode && v.who == who && roundToInt(v.ms) == roundToInt(ms))
                return "  [" + TRANS("votes ") + String(v.voters.size()) + (v.voters.size() < needed ? TRANS(" of ") + String(needed) : String())
                       + ": " + v.voters.joinIntoString(", ") + "]";
        }
        return String();
    };
    auto isEff = [&eff](int mode, const String & who, float ms) {
        return eff.mode == mode && eff.who == who && roundToInt(eff.ms) == roundToInt(ms);
    };
    const String inUse = "  " + TRANS("<- in use");

    String slowest; float slowestNeed = 0.0f;
    for (auto & c : cands) if (c.needMs > slowestNeed) { slowestNeed = c.needMs; slowest = c.isMe ? TRANS("you") : c.name; }

    const String hubNow = processor.getJamulusHub();
    const String defHub = processor.getJamulusDefaultHub();
    auto nameOrYou = [&cands](const String & n) {
        for (auto & c : cands) if (c.name == n && c.isMe) return TRANS("you");
        return n;
    };

    PopupMenu menu;
    menu.addItem(7, TRANS("Show player latencies..."));
    menu.addSeparator();
    menu.addSectionHeader(TRANS("Jamulus Mode (your vote is ticked):"));
    menu.addItem(1, TRANS("Default: ") + (defHub.isNotEmpty() ? nameOrYou(defHub) : TRANS("first in the room")) + TRANS(" as the server - joined the room first")
                    + (eff.mode == JSel::JamSelAuto ? inUse : String()),
                 true, mine.mode == JSel::JamSelAuto);

    menu.addSectionHeader(TRANS("Server (hub): delay depends on each person's connection to it"));
    for (int i = 0; i < hubCands.size(); ++i) {
        const auto & c = hubCands.getReference(i);
        const String label = (c.isMe ? c.name + " (" + TRANS("you") + ")" : c.name)
                             + (c.inJam ? String() : c.regular ? TRANS(" (regular SonoBus)") : TRANS(" (not in Jamulus Mode)"))
                             + TRANS(" as the server")
                             + voteText(JSel::JamSelHub, c.name, 0.0f)
                             + (eff.mode == JSel::JamSelHub && hubNow == c.name ? inUse : String());
        menu.addItem(300 + i, label, true, mine.mode == JSel::JamSelHub && mine.who == c.name);
    }
    menu.addItem(6, TRANS("Virtual server at the best spot in the middle") + voteText(JSel::JamSelVirtual, {}, 0.0f)
                    + (eff.mode == JSel::JamSelVirtual ? inUse : String()),
                 true, mine.mode == JSel::JamSelVirtual);

    menu.addSectionHeader(TRANS("Everyone equal: everyone hears everyone after the same delay"));
    menu.addItem(5, TRANS("Slowest connection") + (slowest.isNotEmpty() ? " (" + slowest + ", " + String((int) slowestNeed) + " ms)" : String())
                    + voteText(JSel::JamSelEqual, {}, 0.0f) + (eff.mode == JSel::JamSelEqual ? inUse : String()),
                 true, mine.mode == JSel::JamSelEqual);
    for (int i = 0; i < cands.size(); ++i) {
        const auto & c = cands.getReference(i);
        const String label = (c.isMe ? c.name + " (" + TRANS("you") + ")" : c.name) + " - " + String((int) c.needMs) + " ms"
                             + behindText(c.needMs, c.name) + voteText(JSel::JamSelPerson, c.name, 0.0f)
                             + (isEff(JSel::JamSelPerson, c.name, 0.0f) ? inUse : String());
        menu.addItem(100 + i, label, true, mine.mode == JSel::JamSelPerson && mine.who == c.name);
    }
    // custom numbers someone has proposed: pick one to agree
    Array<float> customs;
    for (auto & v : votes) if (v.mode == JSel::JamSelCustom) customs.add(v.ms);
    for (int i = 0; i < customs.size(); ++i) {
        const float ms = customs[i];
        menu.addItem(200 + i, TRANS("Custom ") + String((int) ms) + " ms" + behindText(ms, {}) + voteText(JSel::JamSelCustom, {}, ms)
                              + (isEff(JSel::JamSelCustom, {}, ms) ? inUse : String()),
                     true, mine.mode == JSel::JamSelCustom && roundToInt(mine.ms) == roundToInt(ms));
    }
    menu.addItem(2, TRANS("Custom... (propose a number)"), true, false);
    menu.addSeparator();
    const float myVol = processor.getJamulusVolunteerMs();
    menu.addItem(4, TRANS("Take extra delay so others have less...") + (myVol > 0.0f ? " (" + TRANS("now ") + String((int) myVol) + " ms)" : String())
                    + (processor.getJamulusCanVolunteer() ? String()
                       : processor.getJamulusModeSharedCount() == 0 ? " - " + TRANS("needs someone else in Jamulus Mode (SonobusTW); on your own it would only delay you")
                       : " - " + TRANS("in server mode only the server can")),
                 processor.getJamulusCanVolunteer(), myVol > 0.0f && processor.getJamulusCanVolunteer());
    menu.addSeparator();
    menu.addItem(3, TRANS("A choice other than the default is used when at least ") + String(needed) + TRANS(" people in Jamulus Mode vote for it."), false, false);

    Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(mJamulusMenuButton.get()), [safeThis, cands, hubCands, customs](int result) {
        if (!safeThis || result == 0) return;
        auto & proc = safeThis->processor;
        if (result == 1) proc.setJamulusSelection(SonobusAudioProcessor::JamSelAuto, {}, 0.0f);
        else if (result == 5) proc.setJamulusSelection(SonobusAudioProcessor::JamSelEqual, {}, 0.0f);
        else if (result == 6) proc.setJamulusSelection(SonobusAudioProcessor::JamSelVirtual, {}, 0.0f);
        else if (result >= 300 && result - 300 < hubCands.size()) proc.setJamulusSelection(SonobusAudioProcessor::JamSelHub, hubCands[result - 300].name, 0.0f);
        else if (result == 2) { safeThis->askJamulusCustomDelay(); return; }
        else if (result == 4) { safeThis->showJamulusVolunteerDialog(); return; }
        else if (result == 7) { safeThis->showJamulusLatencies(); return; }
        else if (result >= 100 && result < 200 && result - 100 < cands.size()) proc.setJamulusSelection(SonobusAudioProcessor::JamSelPerson, cands[result - 100].name, 0.0f);
        else if (result >= 200 && result - 200 < customs.size()) proc.setJamulusSelection(SonobusAudioProcessor::JamSelCustom, {}, customs[result - 200]);
        safeThis->updateJamulusButton();
    });
}

namespace {
    // "Show player latencies": a table of everyone's times, refreshed every second
    class JamLatencyPanel : public Component, private Timer
    {
    public:
        JamLatencyPanel (SonobusAudioProcessor & p) : proc(p)
        {
            text.setFont(Font(Font::getDefaultMonospacedFontName(), 13.0f, Font::plain));
            text.setJustificationType(Justification::topLeft);
            text.setColour(Label::textColourId, Colours::whitesmoke);
            addAndMakeVisible(text);
            setSize(860, 320);
            refresh();
            startTimer(1000);
        }
        void resized() override { text.setBounds(getLocalBounds().reduced(10)); }
    private:
        static String ms (float v, int w = 5) { return (v < 0.0f ? String("-") : String((int) std::lround(v))).paddedLeft(' ', w); }
        void timerCallback() override { refresh(); }
        void refresh()
        {
            String t;
            if (!proc.isJamulusModeActive()) { text.setText(TRANS("Jamulus Mode is off."), dontSendNotification); return; }
            const auto rows = proc.getJamulusLatencies();
            const String hub = proc.getJamulusHub();
            const bool virt = proc.getJamulusVirtualServer();
            const bool server = hub.isNotEmpty() || virt;
            if (hub.isNotEmpty()) t << TRANS("Server: ") << (hub == proc.getCurrentUsername() ? TRANS("you") : hub) << TRANS(" - each person hears the others after their own time to the server + the other person's.");
            else if (virt) t << TRANS("Virtual server at the best spot in the middle - each person hears the others after their own time to it + the other person's.");
            else t << TRANS("Everyone equal: everyone hears everyone ") << (int) std::lround(proc.getJamulusModeTargetMs()) << TRANS(" ms after they play.");
            t << "\n\n";
            // every column right-aligned to the width of its heading
            auto col = [] (const String & v, int w) { return v.paddedLeft(' ', w); };
            t << String("Name").paddedRight(' ', 16) << col("Them->you", 11) << col("You->them", 11)
              << (server ? col("To server", 12) : String()) << col("You hear", 10) << col("Hears you", 11) << col("SendDly", 9) << col("Pad", 6) << "\n";
            bool anyEst = false, anyOut = false;
            for (auto & r : rows) {
                const String name = (r.isMe ? TRANS("You") : r.name).substring(0, 13) + (r.isHub ? "#" : (r.inJam ? "" : "*"));
                t << name.paddedRight(' ', 16)
                  << col(r.isMe ? "-" : ms(r.themToYouMs, 1), 11) << col(r.isMe ? "-" : ms(r.youToThemMs, 1), 11);
                if (server) { t << col(ms(r.serverMs, 1) + (r.serverEstimated ? "e" : " "), 12); anyEst = anyEst || r.serverEstimated; }
                t << col(ms(r.youHearMs, 1), 10)
                  << col(r.isMe ? "-" : ms(r.hearYouMs, 1), 11) << col(r.isMe ? "-" : ms(r.sendDelayMs, 1), 9) << col(r.isMe ? "-" : ms(r.padMs, 1), 6) << "\n";
                if (!r.inJam && !r.isMe) anyOut = true;
            }
            t << "\n" << TRANS("All times in ms, from the moment someone plays until someone hears it.") << "\n"
              << TRANS("Them->you / You->them = the real internet + audio connection (without anything Jamulus Mode adds).") << "\n";
            if (server) t << TRANS("To server = their time to the server (# = the server itself)") << (anyEst ? TRANS("; e = estimated (nobody reported it)") : String()) << ".\n";
            t << TRANS("You hear = when you hear them now (your own row: when you hear yourself). Hears you = when they hear you now.") << "\n"
              << TRANS("SendDly = Send Delay added toward them, Pad = extra listening buffer added for them.");
            if (anyOut) t << "\n" << TRANS("* = not in Jamulus Mode (regular SonoBus, or SonobusTW with it off): SonobusTW evens them out with Send Delay.");
            text.setText(t, dontSendNotification);
        }
        SonobusAudioProcessor & proc;
        Label text;
    };

    // slider + Max button + live preview, shown inside the volunteer dialog
    class JamVolunteerPanel : public Component
    {
    public:
        JamVolunteerPanel (SonobusAudioProcessor & p, int maxMs, int current) : proc(p)
        {
            slider.setSliderStyle(Slider::LinearHorizontal);
            slider.setTextBoxStyle(Slider::TextBoxRight, false, 60, 22);
            slider.setRange(0.0, (double) jmax(1, maxMs), 1.0);
            slider.setTextValueSuffix(" ms");
            slider.setValue((double) jlimit(0, jmax(1, maxMs), current), dontSendNotification);
            slider.onValueChange = [this] { updatePreview(); };
            addAndMakeVisible(slider);
            maxButton.setButtonText(TRANS("Max"));
            maxButton.onClick = [this, maxMs] { slider.setValue((double) maxMs); };
            addAndMakeVisible(maxButton);
            preview.setJustificationType(Justification::topLeft);
            preview.setFont(Font(14.0f));
            addAndMakeVisible(preview);
            setSize(380, 130);
            updatePreview();
        }
        void resized() override
        {
            auto r = getLocalBounds();
            auto top = r.removeFromTop(30);
            maxButton.setBounds(top.removeFromRight(56).reduced(2));
            slider.setBounds(top);
            r.removeFromTop(6);
            preview.setBounds(r);
        }
        void updatePreview()
        {
            const auto pv = proc.previewJamulusVolunteer((float) slider.getValue());
            const auto now = proc.previewJamulusVolunteer(0.0f);
            if (!pv.valid) { preview.setText({}, dontSendNotification); return; }
            String t;
            if (pv.hubMode) {
                // server mode: everyone has their own delay, so show the changes
                t << TRANS("You'd hear yourself after ") << (int) std::lround(pv.selfMs) << " ms"
                  << " (" << TRANS("now ") << (int) std::lround(pv.selfNowMs) << " ms).\n"
                  << TRANS("Everyone else would hear each other and themselves ") << (int) std::lround(pv.othersLessMs) << TRANS(" ms sooner") << ".\n"
                  << (pv.crossMoreMs < 0.5f ? TRANS("You and they would hear each other the same as now.")
                                            : TRANS("You and they would hear each other ") + String((int) std::lround(pv.crossMoreMs)) + TRANS(" ms later."));
            } else {
                t << TRANS("You'd hear yourself after ") << (int) std::lround(pv.selfMs) << " ms.\n"
                  << TRANS("The others would hear each other and themselves after ") << (int) std::lround(pv.othersMs) << " ms"
                  << " (" << TRANS("without you volunteering: ") << (int) std::lround(now.othersMs) << " ms).\n"
                  << TRANS("You and they would hear each other after ") << (int) std::lround(pv.crossMs) << " ms.";
            }
            preview.setText(t, dontSendNotification);
        }
        int getValue() const { return (int) slider.getValue(); }
    private:
        SonobusAudioProcessor & proc;
        Slider slider;
        TextButton maxButton;
        Label preview;
    };
}

void SonobusAudioProcessorEditor::showJamulusLatencies()
{
    DialogWindow::LaunchOptions o;
    o.content.setOwned(new JamLatencyPanel(processor));
    o.dialogTitle = TRANS("Jamulus Mode - player latencies");
    o.dialogBackgroundColour = TwTheme::tint(Colour(0xff1e1e1e));
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.componentToCentreAround = this;
    o.launchAsync();
}

void SonobusAudioProcessorEditor::showJamulusVolunteerDialog()
{
    if (!processor.isJamulusModeActive()) return;
    if (!processor.getJamulusCanVolunteer() && processor.getJamulusModeSharedCount() == 0) {
        AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon, TRANS("Take extra delay"),
            TRANS("This needs someone else in the room in Jamulus Mode (with SonobusTW). People on regular SonoBus don't use the smaller delay, so on your own it would only make you hear yourself later."),
            {}, this);
        return;
    }
    if (!processor.getJamulusCanVolunteer()) {
        AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon, TRANS("Take extra delay"),
            TRANS("In server mode only the server can take extra delay: everyone's delay is held in place by their own connection to the server, so only extra delay on the server's side lets the others have less."),
            {}, this);
        return;
    }
    const auto pv = processor.previewJamulusVolunteer(0.0f);
    const int current = (int) processor.getJamulusVolunteerMs();
    const int maxMs = jmax((int) pv.maxUsefulMs, current);

    if (!pv.valid || maxMs <= 0) {
        AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon, TRANS("Take extra delay"),
            TRANS("Volunteering wouldn't help anyone right now: the others are already at their fastest possible delay with each other."),
            {}, this);
        return;
    }

    auto panel = std::make_shared<JamVolunteerPanel>(processor, maxMs, current > 0 ? current : maxMs);
    auto * aw = new AlertWindow(TRANS("Take extra delay so others have less"),
                                TRANS("Each 1 ms you take lets the others hear each other (and themselves) 2 ms sooner. "
                                      "You'd hear yourself later, but you and the others still hear each other the same as before. ")
                                + TRANS("Most useful amount right now: ") + String((int) pv.maxUsefulMs) + " ms.",
                                MessageBoxIconType::NoIcon, this);
    aw->addCustomComponent(panel.get());
    aw->addButton(TRANS("Use it"), 1, KeyPress(KeyPress::returnKey));
    if (current > 0) aw->addButton(TRANS("Stop volunteering"), 2);
    aw->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));

    Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
    aw->enterModalState(true, ModalCallbackFunction::create([safeThis, panel] (int result) {
        if (safeThis == nullptr) return;
        if (result == 1) safeThis->processor.setJamulusVolunteerMs((float) panel->getValue());
        else if (result == 2) safeThis->processor.setJamulusVolunteerMs(0.0f);
        safeThis->updateJamulusButton();
    }), true);   // the window deletes itself after this callback
}

void SonobusAudioProcessorEditor::askJamulusCustomDelay()
{
    auto cands = processor.getJamulusCandidates();
    String info = TRANS("Type the delay everyone should hear each other (and themselves) with, in ms.");
    float slowest = 0.0f;
    for (auto & c : cands) slowest = jmax(slowest, c.needMs);
    if (slowest > 0.0f) info << "\n\n" << TRANS("The slowest connection needs ") << (int) slowest << " ms. "
                             << TRANS("Less than that leaves the slower people behind; more is fine (steadier).");

    auto * aw = new AlertWindow(TRANS("Custom Jamulus Mode delay"), info, MessageBoxIconType::NoIcon, this);
    const auto sel = processor.getJamulusSelection();
    aw->addTextEditor("ms", String((int) (sel.mode == SonobusAudioProcessor::JamSelCustom ? sel.ms : processor.getJamulusModeTargetMs())), TRANS("Delay (ms):"));
    if (auto * ed = aw->getTextEditor("ms")) { ed->setInputRestrictions(3, "0123456789"); ed->selectAll(); }
    aw->addButton(TRANS("Use it"), 1, KeyPress(KeyPress::returnKey));
    aw->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));

    Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
    aw->enterModalState(true, ModalCallbackFunction::create([safeThis, aw] (int result) {
        if (result != 1 || safeThis == nullptr) return;
        const int ms = aw->getTextEditorContents("ms").getIntValue();
        if (ms > 0) {
            safeThis->processor.setJamulusSelection(SonobusAudioProcessor::JamSelCustom, {}, (float) jlimit(1, 500, ms));
            safeThis->updateJamulusButton();
        }
    }), true);   // the window deletes itself after this callback
}

bool SonobusAudioProcessorEditor::changeNameInSession(const String & newName)
{
    const String name = newName.trim();
    const String group = processor.getCurrentJoinedGroup();
    if (name.isEmpty() || !processor.isConnectedToServer() || group.isEmpty()) return false;
    if (name == processor.getCurrentUsername()) return true;   // nothing to do

    AooServerConnectionInfo info = currConnectionInfo;   // keeps server, group password, public flag
    info.groupName = group;
    info.userName = name;
    DBG("Renaming in session to: " << name << " (rejoining " << group << ")");
    connectWithInfo(info);   // disconnects, reconnects with the new name, rejoins the group
    return true;
}

// TW277: a recording's name: room, the song showing from Call Song (when you start recording), date and time
String SonobusAudioProcessorEditor::recordingBaseName (const String & group) const
{
    String song = processor.getNowPlaying().title.trim();
    song = File::createLegalFileName(song).replaceCharacters("/\\:", "---").trim();
    while (song.contains("  ")) song = song.replace("  ", " ");
    if (song.length() > 60) song = song.substring(0, 60).trimEnd();
    // TW277: and who's playing: you first, then everyone connected (up to 6 names, then "+N more")
    auto clean = [] (String n) { n = File::createLegalFileName(n.trim()).removeCharacters("_,").trim(); return n.substring(0, 20).trimEnd(); };
    StringArray players;
    if (clean(processor.getCurrentUsername()).isNotEmpty()) players.add(clean(processor.getCurrentUsername()));
    int others = 0;
    for (int i = 0; i < processor.getNumberRemotePeers(); ++i) {
        if (!processor.getRemotePeerConnected(i)) continue;
        const String n = clean(processor.getRemotePeerUserName(i));
        if (n.isEmpty()) continue;
        if (players.size() < 6) players.add(n); else ++others;
    }
    String who = players.joinIntoString(", ");
    if (others > 0) who << " +" << others << " more";
    // (each part made safe for a file name on its own: the commas between the players stay)
    String name = (group.isEmpty() ? String("SonoBusSession") : File::createLegalFileName(group)) + "_";
    if (song.isNotEmpty()) name << song << "_";
    if (who.isNotEmpty() && group.isNotEmpty()) name << who << "_";
    name << Time::getCurrentTime().formatted("%Y-%m-%d_%H.%M.%S");
    return name;
}

// TW276: your name at the top: change your name, or your instruments while you're in the room
void SonobusAudioProcessorEditor::showMyNameMenu()
{
    auto instrumentMenu = [this] (bool second) {
        PopupMenu m;
        const String current = second ? processor.getTwInstrument2() : processor.getTwInstrument();
        m.addItem((second ? 2000 : 1000), TRANS("None"), true, current.isEmpty());
        m.addSeparator();
        Array<int> order;   // (2nd instrument: Vocals first, as on the Connect screen)
        for (int i = 0; i < Instruments::numInstruments; ++i) order.add(i);
        if (second)
            for (int i = 0; i < order.size(); ++i)
                if (String(Instruments::list[order[i]].id) == "vocals") { order.move(i, 0); break; }
        for (int i : order) {
            const auto & e = Instruments::list[i];
            PopupMenu::Item item (TRANS(e.name));
            item.itemID = (second ? 2000 : 1000) + 1 + i;
            item.isTicked = current == e.id;
            item.image = Instruments::iconFor(e.id);
            m.addItem(std::move(item));
        }
        return m;
    };
    PopupMenu menu;
    menu.addItem(1, TRANS("Change name..."));
    menu.addSeparator();
    const String i1 = Instruments::nameFor(processor.getTwInstrument()), i2 = Instruments::nameFor(processor.getTwInstrument2());
    menu.addSubMenu(TRANS("Instrument") + (i1.isNotEmpty() ? " (" + i1 + ")" : String()), instrumentMenu(false));
    menu.addSubMenu(TRANS("2nd instrument") + (i2.isNotEmpty() ? " (" + i2 + ")" : String()), instrumentMenu(true));
    Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(mMainUserLabel.get()), [safeThis] (int result) {
        if (!safeThis || result == 0) return;
        if (result == 1) { safeThis->showChangeNameDialog(); return; }
        const bool second = result >= 2000;
        const int idx = result - (second ? 2000 : 1000) - 1;
        if (idx < -1 || idx >= Instruments::numInstruments) return;
        safeThis->setMyInstrument(second, idx < 0 ? String() : String(Instruments::list[idx].id));
    });
}

void SonobusAudioProcessorEditor::setMyInstrument (bool second, const String & id)
{
    if (second) processor.setTwInstrument2(id);
    else        processor.setTwInstrument(id);
    std::cout << "IDENTITY my " << (second ? "2nd instrument" : "instrument") << " now \"" << id << "\" (sent to everyone)" << std::endl;
    processor.sendTwIdentityToAll();
    if (mMainUserBadge && mMainUserLabel->getText().isNotEmpty())
        mMainUserBadge->setIdentity(processor.getTwCountry(), processor.getTwInstruments());
    if (mConnectView) mConnectView->refreshIdentity();   // (the Connect screen shows it too)
}

void SonobusAudioProcessorEditor::showChangeNameDialog()
{
    if (!processor.isConnectedToServer() || processor.getCurrentJoinedGroup().isEmpty()) return;

    auto * aw = new AlertWindow(TRANS("Change your name"),
                                TRANS("Everyone in the group will see you leave and come right back with the new name. Your audio drops out for a moment."),
                                MessageBoxIconType::NoIcon, this);
    aw->addTextEditor("name", processor.getCurrentUsername(), TRANS("New name:"));
    aw->addButton(TRANS("Change"), 1, KeyPress(KeyPress::returnKey));
    aw->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));
    if (auto * ed = aw->getTextEditor("name")) ed->selectAll();

    Component::SafePointer<SonobusAudioProcessorEditor> safethis (this);
    aw->enterModalState(true, ModalCallbackFunction::create([safethis, aw] (int result) {
        if (result == 1 && safethis != nullptr) {
            safethis->changeNameInSession(aw->getTextEditorContents("name"));
        }
    }), true);   // the window deletes itself after this callback
}


void SonobusAudioProcessorEditor::showMetConfig(bool flag)
{
    
    if (flag && metCalloutBox == nullptr) {
        
        auto wrap = std::make_unique<Viewport>();

        Component* dw = this; 
        
#if JUCE_IOS || JUCE_ANDROID
        const int defWidth = 250;
        const int defHeight = 96;
#else
        const int defWidth = 230; 
        const int defHeight = 86;
#endif
        
        
        wrap->setSize(jmin(defWidth, dw->getWidth() - 20), jmin(defHeight, dw->getHeight() - 24));
        
        
        mMetContainer->setBounds(juce::Rectangle<int>(0,0,defWidth,defHeight));
        
        wrap->setViewedComponent(mMetContainer.get(), false);
        mMetContainer->setVisible(true);
        
        metBox.performLayout(mMetContainer->getLocalBounds());
        
        
        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mMetConfigButton->getScreenBounds());
        DBG("callout bounds: " << bounds.toString());
        metCalloutBox = & CallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false);
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(metCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }

        mMetTempoSlider->grabKeyboardFocus();

    }
    else {
        // dismiss it
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(metCalloutBox.get())) {
            box->dismiss();
            metCalloutBox = nullptr;
        }
    }
}

void SonobusAudioProcessorEditor::layoutEffectsPanel()   // TW266: sizes the FX panel for the EQ folded or unfolded
{
    if (!mMainEqView) return;
    const bool open = mMainEqView->isExpanded();
    const int eqH = mMainEqView->getMinimumContentBounds().getHeight();
#if JUCE_IOS || JUCE_ANDROID
    const int baseH = 154;
#else
    const int baseH = 135;
#endif
    const int defWidth = open ? jmax(300, mMainEqView->getMinimumContentBounds().getWidth() + 16) : 360;   // folded: about as narrow as before the EQ
    const int defHeight = baseH + 4 + mMainEqView->getMinimumHeaderBounds().getHeight() + (open ? eqH : 0);

    if (!effectsBox.items.isEmpty()) {   // the last item is the EQ sliders
        auto & it = effectsBox.items.getReference(effectsBox.items.size() - 1);
        it.height = it.minHeight = it.maxHeight = (float) (open ? eqH : 0);
    }
    mMainEqView->setVisible(open);
    mEffectsContainer->setBounds(juce::Rectangle<int>(0, 0, defWidth, defHeight));
    if (mEffectsWrap) mEffectsWrap->setSize(jmin(defWidth, getWidth() - 20), jmin(defHeight, getHeight() - 24));
    effectsBox.performLayout(mEffectsContainer->getLocalBounds());

    auto headbgbounds = mReverbEnabledButton->getBounds().withRight(mReverbModelChoice->getRight()).expanded(2);
    mReverbHeaderBg->setRectangle (headbgbounds.toFloat());

    if (auto * box = dynamic_cast<CallOutBox*>(effectsCalloutBox.get()))
        box->updatePosition(getLocalArea(nullptr, mEffectsButton->getScreenBounds()), getLocalBounds());
}

void SonobusAudioProcessorEditor::showEffectsConfig(bool flag)
{
    
    if (flag && effectsCalloutBox == nullptr) {
        
        auto wrap = std::make_unique<Viewport>();

        
        Component* dw = this; 
        
        // TW266: clicking the EQ bar shows or hides the sliders
        mMainEqView->setExpanded(true);   // TW278: the FX button shows the Reverb and the Room EQ (fold the EQ with its bar)
        if (SystemStats::getEnvironmentVariable("TW_TEST_MAINEQ", {}).isNotEmpty()) std::cout << "MAINEQ FX panel opened, sliders " << (mMainEqView->isExpanded() ? "shown" : "hidden") << std::endl;
        mEffectsWrap = wrap.get();
        wrap->setViewedComponent(mEffectsContainer.get(), false);
        mEffectsContainer->setVisible(true);
        layoutEffectsPanel();

        
        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mEffectsButton->getScreenBounds());
        DBG("callout bounds: " << bounds.toString());
        effectsCalloutBox = & CallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false);
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(effectsCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }

        mReverbEnabledButton->grabKeyboardFocus();
    }
    else {
        // dismiss it
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(effectsCalloutBox.get())) {
            box->dismiss();
            effectsCalloutBox = nullptr;
        }
    }
}


void SonobusAudioProcessorEditor::showPatchbay(bool flag)
{
    if (!mPatchMatrixView) {
        mPatchMatrixView = std::make_unique<PatchMatrixView>(processor);
    }
    
    if (flag && patchbayCalloutBox == nullptr) {
        
        auto wrap = std::make_unique<Viewport>();

        Component* dw = this;
        
        // calculate based on how many peers we have
        auto prefbounds = mPatchMatrixView->getPreferredBounds();
        const int defWidth = prefbounds.getWidth(); 
        const int defHeight = prefbounds.getHeight();
        
        wrap->setSize(jmin(defWidth + 8, dw->getWidth() - 20), jmin(defHeight + 8, dw->getHeight() - 24));
                
        mPatchMatrixView->setBounds(juce::Rectangle<int>(0,0,defWidth,defHeight));
        
        wrap->setViewedComponent(mPatchMatrixView.get(), false);
        
        mPatchMatrixView->updateGridLayout();
        mPatchMatrixView->updateGrid();
        
        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mPatchbayButton->getScreenBounds());
        DBG("callout bounds: " << bounds.toString());
        patchbayCalloutBox = & CallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false);
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(patchbayCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }
    }
    else {
        // dismiss it
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(patchbayCalloutBox.get())) {
            box->dismiss();
            patchbayCalloutBox = nullptr;
        }
    }
}

void SonobusAudioProcessorEditor::showLatencyMatchView(bool show)
{
    if (show && latmatchCalloutBox == nullptr) {

        auto wrap = std::make_unique<Viewport>();

        Component* dw = this;

#if JUCE_IOS || JUCE_ANDROID
        const int defWidth = 260;
        const int defHeight = 250;
#else
        const int defWidth = 260;
        const int defHeight = 300;
#endif

        if (!mLatMatchView) {
            mLatMatchView = std::make_unique<LatencyMatchView>(processor);
        }


        wrap->setSize(jmin(defWidth, dw->getWidth() - 20), jmin(defHeight, dw->getHeight() - 24));


        mLatMatchView->setBounds(juce::Rectangle<int>(0,0,defWidth,defHeight));

        wrap->setViewedComponent(mLatMatchView.get(), false);
        mLatMatchView->setVisible(true);

        mLatMatchView->startLatMatchProcess();


        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mMainLinkButton->getScreenBounds());
        DBG("callout bounds: " << bounds.toString());
        latmatchCalloutBox = & SonoCallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false, [this](const Component * comp) {
            if (comp == mMainLinkButton.get()) return false;
            return true;
        });
        if (auto * box = dynamic_cast<SonoCallOutBox*>(latmatchCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }
    }
    else {
        // dismiss it
        if (auto * box = dynamic_cast<SonoCallOutBox*>(latmatchCalloutBox.get())) {
            box->dismiss();
            latmatchCalloutBox = nullptr;
        }
    }
}

void SonobusAudioProcessorEditor::showVDONinjaView(bool show, bool fromVideoButton)
{
    if (show && vdoninjaViewCalloutBox == nullptr) {

        auto wrap = std::make_unique<Viewport>();

        Component* dw = this;

#if JUCE_IOS || JUCE_ANDROID
        const int defWidth = 320;
        const int defHeight = 350;
#else
        const int defWidth = 500;
        const int defHeight = 315;
#endif

        if (!mVDONinjaView) {
            mVDONinjaView = std::make_unique<VDONinjaView>(processor);
        }


        int prefwidth = jmin(defWidth, dw->getWidth() - 10);
        
        // size it once, then get min height out of it
        mVDONinjaView->setBounds(juce::Rectangle<int>(0,0,prefwidth,defHeight));

        auto useheight = mVDONinjaView->getMinimumContentBounds().getHeight() + mVDONinjaView->getMinimumHeaderBounds().getHeight();
        auto usewidth = std::max(prefwidth, mVDONinjaView->getMinimumContentBounds().getWidth());

        mVDONinjaView->setBounds(juce::Rectangle<int>(0,0, usewidth,useheight));

        wrap->setViewedComponent(mVDONinjaView.get(), false);
        mVDONinjaView->updateState();
        mVDONinjaView->setVisible(true);

        wrap->setSize(usewidth, jmin(useheight, dw->getHeight() - 24));

        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, fromVideoButton ? mVideoButton->getScreenBounds() : mMainLinkButton->getScreenBounds());
        DBG("callout bounds: " << bounds.toString());
        vdoninjaViewCalloutBox = & CallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false);
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(vdoninjaViewCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }
    }
    else {
        // dismiss it
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(vdoninjaViewCalloutBox.get())) {
            box->dismiss();
            vdoninjaViewCalloutBox = nullptr;
        }
    }
}

void SonobusAudioProcessorEditor::showSuggestGroupView(bool show)
{
    if (show && suggestNewGroupViewCalloutBox == nullptr) {

        auto wrap = std::make_unique<Viewport>();

        Component* dw = this;

#if JUCE_IOS || JUCE_ANDROID
        const int defWidth = 280;
        const int defHeight = 360;
#else
        const int defWidth = 260;
        const int defHeight = 360;
#endif

        if (!mSuggestNewGroupView) {
            mSuggestNewGroupView = std::make_unique<SuggestNewGroupView>(processor);

            mSuggestNewGroupView->connectToGroup = [this] (const String & group, const String & groupPass, bool isPublic) {
                currConnectionInfo.groupName = group;
                currConnectionInfo.groupPassword = groupPass;
                currConnectionInfo.groupIsPublic = isPublic;
                connectWithInfo(currConnectionInfo);
            };
        }


        wrap->setSize(jmin(defWidth, dw->getWidth() - 20), jmin(defHeight, dw->getHeight() - 24));


        mSuggestNewGroupView->setBounds(juce::Rectangle<int>(0,0,defWidth,defHeight));

        wrap->setViewedComponent(mSuggestNewGroupView.get(), false);
        mSuggestNewGroupView->setVisible(true);

        mSuggestNewGroupView->updatePeerRows(true);

        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mMainLinkButton->getScreenBounds());
        DBG("callout bounds: " << bounds.toString());
        suggestNewGroupViewCalloutBox = & SonoCallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false, [this](const Component * comp) {
            if (comp == mMainLinkButton.get()) return false;
            return true;
        });
        if (SonoCallOutBox * box = dynamic_cast<SonoCallOutBox*>(suggestNewGroupViewCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }
    }
    else {
        // dismiss it
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(suggestNewGroupViewCalloutBox.get())) {
            box->dismiss();
            suggestNewGroupViewCalloutBox = nullptr;
        }
    }
}


void SonobusAudioProcessorEditor::noteSentMessage (const String & room, const String & toUser, const String & text, const PeekClient::Result & res)
{
    const bool ok = PeekClient::messageOutcomeOk(res);
    const String outcome = !ok ? TRANS("couldn't send: ") + res.error
                         : res.messageReceived ? TRANS("received by ") + toUser + TRANS("'s SonobusTW")
                         : res.recipientHasTw ? TRANS("delivered (their SonobusTW didn't confirm)")
                         : TRANS("delivered");
    String line;
    line << String(CharPointer_UTF8(ok ? "\xe2\x9c\x93 " : "\xe2\x9c\x97 ")) << TRANS("To ") << toUser << TRANS(" (in \"") << room << "\") "
         << Time::getCurrentTime().toString(false, true, false, false) << ": " << text.trim()
         << " " << String(CharPointer_UTF8("\xe2\x80\x94")) << " " << outcome;
    mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::SystemType, processor.getCurrentJoinedGroup(), "", "", "", line));

    // pop-up in the middle of the window for a few seconds
    if (!popTip) popTip = std::make_unique<BubbleMessageComponent>();
    addChildComponent(popTip.get());
    popTip->setAllowedPlacement(BubbleMessageComponent::BubblePlacement::below);
    AttributedString as (PeekClient::messageOutcomeText(res, toUser));
    as.setJustification(Justification::centred);
    as.setColour(ok ? Colour(0xff48f773) : Colour(0xffff6b5b));
    as.setFont(Font(15.0f, Font::bold));
    popTip->showAt(juce::Rectangle<int>(getWidth() / 2 - 160, getHeight() / 3, 320, 2), as, 3000);
    popTip->toFront(false);
}

void SonobusAudioProcessorEditor::updateRoomLimitNotes()
{
    processor.updateRoomLimit();
    const String group = processor.getCurrentJoinedGroup();
    if (group != mRoomLimitNoteGroup) { mRoomLimitNoteGroup = group; mRoomLimitShownHeld.clear(); mRoomLimitShownSelfHeld = false; mRoomLimitShownSelfPos = 0; }
    if (group.isEmpty()) return;
    auto note = [this, &group] (const String & t) { mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::SystemType, group, "", "", "", t)); };
    const int limit = processor.getRoomLimitInUse();

    // someone without SonobusTW joined: the limit is off for good in this room
    {
        int was = 0; String because;
        if (processor.takeRoomLimitOffNotice(was, because)) {
            note(TRANS("This room's ") + String(was) + TRANS("-person limit has been turned off, because ")
                 + (because.isNotEmpty() ? because : TRANS("someone"))
                 + TRANS(" joined on regular SonoBus (or an older SonobusTW), which doesn't support room limits. It's now a normal room with no limit."));
        }
    }

    const bool selfHeld = processor.isRoomLimitSelfHeld();
    const int selfPos = processor.getRoomLimitSelfPos();
    auto placeText = [] (int pos) { return pos <= 1 ? TRANS("You're next in line") : TRANS("You're #") + String(pos) + TRANS(" in line"); };
    if (selfHeld != mRoomLimitShownSelfHeld) {
        mRoomLimitShownSelfHeld = selfHeld;
        if (selfHeld)
            note(TRANS("This room is full (limit ") + String(limit) + TRANS(" people). You're welcome to stay: your sound is turned off for now to keep the room's sound steady and the delay low. ")
                 + placeText(selfPos) + TRANS(", in order of arrival, and you'll be connected automatically when a space opens."));
        else
            note(limit > 0 ? TRANS("A space opened - you're connected now.") : TRANS("You're connected now."));
    }
    else if (selfHeld && selfPos != mRoomLimitShownSelfPos && selfPos > 0) {
        note(placeText(selfPos) + (selfPos <= 1 ? "." : TRANS(" now.")));
    }
    mRoomLimitShownSelfPos = selfPos;

    const StringArray held = processor.getRoomLimitHeld();
    for (auto & n : held)
        if (!mRoomLimitShownHeld.contains(n))
            note(n + TRANS(" joined, but the room is full (limit ") + String(limit) + TRANS(" people): waiting #") + String(processor.getRoomLimitWaitPos(n))
                 + TRANS(" in line, their sound is off until a space opens."));
    StringArray present;
    for (int i = 0; i < processor.getNumberRemotePeers(); ++i) present.add(processor.getRemotePeerUserName(i));
    for (auto & n : mRoomLimitShownHeld)
        if (!held.contains(n) && present.contains(n)) note(n + (limit > 0 ? TRANS(" is connected now (a space opened).") : TRANS(" is connected now.")));
    mRoomLimitShownHeld = held;
}

void SonobusAudioProcessorEditor::startupRoomCheckTick()
{
    const double now = Time::getMillisecondCounterHiRes();
    if (!processor.getAutoCheckRooms() || !processor.getStartupCheckRooms() || !JUCEApplicationBase::isStandaloneApp()) { mStartupCheckState = 3; return; }
    // you joined (or are joining) a room: stop here
    // (before we connect, the room name is just the last one you used, so it only counts after)
    if (processor.getCurrentJoinedGroup().isNotEmpty() || (mStartupCheckState >= 1 && currConnectionInfo.groupName.isNotEmpty())) {
        if (mStartupCheckState == 2) mConnectView->stopCheckingAllRooms();
        mStartupCheckConnected = false;   // the connection is yours now
        mStartupCheckState = 3;
        return;
    }
    if (mStartupCheckState == 0) {
        // give a room given at start (e.g. a link or -g) a few seconds to connect first
        if (now - mStartupCheckT0 < 4000.0) return;
        if (!processor.isConnectedToServer()) {
            if (mSessionsView->onNeedServerConnection) mSessionsView->onNeedServerConnection();
            mStartupCheckConnected = true;
        }
        mStartupCheckState = 1;
        mStartupCheckT0 = now;
        return;
    }
    if (mStartupCheckState == 1) {
        if (processor.isConnectedToServer() && processor.getWatchPublicGroups() && mConnectView->numRoomsToCheck() > 0
            && now - mStartupCheckT0 > 3000.0) {
            mConnectView->autoCheckAllRooms();
            mStartupCheckState = 2;
            mStartupCheckT0 = now;
        }
        else if (now - mStartupCheckT0 > 30000.0) endStartupRoomCheck();   // no list: give up
        return;
    }
    if (mStartupCheckState == 2) {
        if (!mConnectView->isCheckingAllRooms() || now - mStartupCheckT0 > 300000.0) endStartupRoomCheck();
    }
}

void SonobusAudioProcessorEditor::endStartupRoomCheck()
{
    mStartupCheckState = 3;
    if (!mStartupCheckConnected) return;
    mStartupCheckConnected = false;
    // we only connected for the check: disconnect again, unless you're now looking at the rooms
    if (mConnectView->isVisible() || mSessionsView->isVisible()) return;
    if (processor.isConnectedToServer() && processor.getCurrentJoinedGroup().isEmpty() && currConnectionInfo.groupName.isEmpty()) {
        processor.setWatchPublicGroups(false);
        processor.disconnectFromServer();
        updateState();
    }
}

void SonobusAudioProcessorEditor::twTestWhoCheck (const String & room)   // TW258 test: open PUBLIC GROUPS and press Who? on one room
{
    showConnectPopup(true);
    mConnectView->twTestWhoCheck(room);
}

void SonobusAudioProcessorEditor::showConnectPopup(bool flag)
{
    if (flag) {
        mConnectView->toFront(true);

        mConnectView->showPublicGroupsTab();   // SonobusTW: open on PUBLIC GROUPS
        mConnectView->updateState();

        mConnectView->setVisible(true);

        mConnectView->grabInitialFocus();
    }
    else {
        mConnectView->setVisible(false);
    }
}


void SonobusAudioProcessorEditor::sliderValueChanged (Slider* slider)
{
}

void SonobusAudioProcessorEditor::mouseDown (const MouseEvent& event) 
{
    
    if (event.eventComponent == mSettingsButton.get()) {
        settingsWasShownOnDown = settingsCalloutBox != nullptr || (Time::getMillisecondCounter() < settingsClosedTimestamp + 500);

        if (!settingsWasShownOnDown) {
          //  showOrHideSettings();
        }
    }
    else if (event.eventComponent == mTitleLabel.get() || event.eventComponent == mTitleImage.get()) {
        settingsWasShownOnDown = settingsCalloutBox != nullptr;
        settingsClosedTimestamp = 0; // reset on a down
        if (settingsWasShownOnDown) {
            showSettings(false);
        }
    }
    else if (event.eventComponent == inputMeter.get()) {
        inputMeter->clearClipIndicator(-1);
        outputMeter->clearClipIndicator(-1);
        inputMeter->clearMaxLevelDisplay(-1);
        outputMeter->clearMaxLevelDisplay(-1);
        mPeerContainer->clearClipIndicators();
        if (mInputChannelsContainer) {
            mInputChannelsContainer->clearClipIndicators();
        }
    }
    else if (event.eventComponent == outputMeter.get()) {
        outputMeter->clearClipIndicator(-1);
        inputMeter->clearClipIndicator(-1);
        inputMeter->clearMaxLevelDisplay(-1);
        outputMeter->clearMaxLevelDisplay(-1);
        mPeerContainer->clearClipIndicators();
        if (mInputChannelsContainer) {
            mInputChannelsContainer->clearClipIndicators();
        }
    }
    else if (event.eventComponent == mMainPushToTalkButton.get()) {
        // mute others/recv, send self
        if (mMainPushToTalkButton->isEnabled()) {
            mPushToTalkWasMuted = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute)->getValue() > 0;
            processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainRecvMute)->setValueNotifyingHost(1.0);            
            processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute)->setValueNotifyingHost(0.0);
        }
    }
}

void SonobusAudioProcessorEditor::mouseUp (const MouseEvent& event)
{
    if (event.eventComponent == mMainUserLabel.get()) {
        if (mMainUserLabel->isEnabled() && event.mouseWasClicked()) {
            showMyNameMenu();   // TW276 (was: straight to Change name)
        }
    }
    else if (event.eventComponent == mTitleLabel.get() || event.eventComponent == mTitleImage.get()) {
        if (Time::getMillisecondCounter() > settingsClosedTimestamp + 1000) {
            // only show if it wasn't just dismissed
            showSettings(true);
        }
    }
    else if (event.eventComponent == mMainPushToTalkButton.get()) {
        if (mMainPushToTalkButton->isEnabled()) {
            // back to mute self, hear others
            processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute)->setValueNotifyingHost(mPushToTalkWasMuted ? 1.0 : 0.0);            
            processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainRecvMute)->setValueNotifyingHost(0.0);
        }
    }
    else if (event.eventComponent == mReverbTitleLabel.get()) {
        mReverbEnabledButton->setToggleState(!mReverbEnabledButton->getToggleState(), sendNotification);
    }
}

void SonobusAudioProcessorEditor::componentVisibilityChanged (Component& component)
{
    //if (&component == mSettingsTab.get()) {
    //    DebugLogC("setting vis changed: %d", component.isVisible());
    //}

    if (&component == mChatView.get() || &component == mSongRequestBox.get()) {
        // TW198: chat and Song requests share the right column. The window only shrinks when the last of them closes;
        // if one is still open it takes the whole column.
        const bool colnow = twColumnShown();
        if (!colnow && mTwColumnWasVisible) {
            if (!mChatOverlay && mChatShowDidResize) {
                // reduce size
                int newwidth = getWidth() - component.getWidth();
                setSize(newwidth, getHeight());
            } else {
                resized();
            }
        }
        else if (colnow) {
            resized();
        }

        mTwColumnWasVisible = colnow;
        twPlaceRequestRow();   // TW259
        mChatWasVisible = mChatView->isVisible();
        processor.setLastChatShown(mChatView->isVisible());
        processor.setLastRequestsShown(mSongRequestBox->isVisible());

        mAboutToShowChat = false;
    }
    else if (&component == mSoundboardView.get()) {
        if (!mSoundboardView->isVisible() && mSoundboardWasVisible) {
            if (mSoundboardShowDidResize) {
                // reduce size
                int newwidth = getWidth() - mSoundboardView->getWidth();
                setSize(newwidth, getHeight());
            } else {
                resized();
            }
        }

        mSoundboardWasVisible = mSoundboardView->isVisible();
        processor.setLastSoundboardShown(mSoundboardWasVisible);
        mAboutToShowSoundboard = false;
    }
    else if (&component == mConnectView.get()) {
        mTopLevelContainer->setEnabled(!mConnectView->isVisible());
        if (!mConnectView->isVisible()) {
            // focus on main connect button
            mConnectButton->grabKeyboardFocus();
        }
    }

}

void SonobusAudioProcessorEditor::componentMovedOrResized (Component& component, bool wasmoved, bool wasresized)
{
    if (&component == mChatView.get()) {
        if (mChatView->isVisible() && !mIgnoreResize && mTwResizeDepth == 0) {   // SonobusTW: only when you resize it
            processor.setLastChatWidth(mChatView->getWidth());
            if (!mIgnoreResize) {
                resized();
            }
        }
    }
    else if (&component == mSongRequestBox.get()) {
        if (mSongRequestBox->isVisible() && !mIgnoreResize && mTwResizeDepth == 0) {   // TW198: you dragged its left edge
            processor.setLastChatWidth(mSongRequestBox->getWidth());
            resized();
        }
    }
    else if (&component == mSoundboardView.get()) {
        if (mSoundboardView->isVisible()) {
            processor.setLastSoundboardWidth(mSoundboardView->getWidth());
            if (!mIgnoreResize) {
                resized();
            }
        }
    }
}


void SonobusAudioProcessorEditor::componentParentHierarchyChanged (Component& component)
{
    if (&component == mOptionsView.get()) {
        if (component.getParentComponent() == nullptr) {
            DBG("setting parent changed: " << (uint64) component.getParentComponent());
            settingsClosedTimestamp = Time::getMillisecondCounter();
        }
    }
}

bool SonobusAudioProcessorEditor::keyPressed (const KeyPress & key)
{
    DBG("Got key: " << key.getTextCharacter() << "  isdown: " << (key.isCurrentlyDown() ? 1 : 0) << " keycode: " << key.getKeyCode() << " pcode: " << (int)'p');

    mAltReleaseShouldAct = false; // reset alt check
    bool gotone = false;

    if (key.isKeyCurrentlyDown('T') && !processor.getDisableKeyboardShortcuts()) {
        if (!mPushToTalkKeyDown) {
            DBG("T press");
            // mute others, send self
            mPushToTalkWasMuted = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute)->getValue() > 0;
            processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainRecvMute)->setValueNotifyingHost(1.0);
            processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute)->setValueNotifyingHost(0.0);
            mPushToTalkKeyDown = true;
        }
        gotone = true;
    }
    else if (key.isKeyCode(KeyPress::escapeKey)) {
        DBG("ESCAPE pressed");
        if (mConnectView->isVisible()) {
            mConnectView->escapePressed();
            gotone = true;
        }
    }

    // Soundboard hotkeys.
    gotone = gotone || mSoundboardView->processKeystroke(key);

    return gotone;
}

bool SonobusAudioProcessorEditor::keyStateChanged (bool isKeyDown)
{
    bool pttdown = KeyPress::isKeyCurrentlyDown('T');
    
    if (!pttdown && mPushToTalkKeyDown) {
        // release
        DBG("T release");
        // mute self again, send to others
        processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute)->setValueNotifyingHost(mPushToTalkWasMuted ? 1.0 : 0.0);
        processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainRecvMute)->setValueNotifyingHost(0.0);            
        mPushToTalkKeyDown = false;
        return true;
    }

#if 0
    if (!mAltReleaseIsPending && ModifierKeys::currentModifiers.isAltDown()) {
        DBG("Alt down");
        mAltReleaseIsPending = true;
        mAltReleaseShouldAct = true;
    }
    else if (mAltReleaseIsPending && !ModifierKeys::currentModifiers.isAltDown()) {
        DBG("Alt release");
        mAltReleaseIsPending = false;
        // on windows focus menubar
#if (JUCE_WINDOWS || JUCE_LINUX)
        if (mAltReleaseShouldAct && mMenuBar) {
            if (mMenuBar->hasKeyboardFocus(true)) {
                PopupMenu::dismissAllActiveMenus();
            }
            else {
                mMenuBar->grabKeyboardFocus();
                mMenuBar->showMenu(0);
            }
        }
#endif
        mAltReleaseShouldAct = false;
    }
#endif

    return pttdown;
}


void SonobusAudioProcessorEditor::showSettings(bool flag)
{
    DBG("Got settings click");

    if (flag && settingsCalloutBox == nullptr) {
        
        //Viewport * wrap = new Viewport();
        
        Component* dw = this; 
        
#if JUCE_IOS || JUCE_ANDROID
        int defWidth = 320;
        int defHeight = 420;
#else
        int defWidth = 340;
        int defHeight = 400;
#endif
        

        bool firsttime = false;
        if (!mOptionsView) {
            mOptionsView = std::make_unique<OptionsView>(processor, getAudioDeviceManager);
            mOptionsView->getShouldOverrideSampleRateValue = getShouldOverrideSampleRateValue;
            mOptionsView->getShouldCheckForNewVersionValue = getShouldCheckForNewVersionValue;
            mOptionsView->getAllowBluetoothInputValue = getAllowBluetoothInputValue;
            mOptionsView->updateSliderSnap = [this]() {  updateSliderSnap();  };
            mOptionsView->setupLocalisation = [this](const String & lang) {  return setupLocalisation(lang);  };
            mOptionsView->saveSettingsIfNeeded = [this]() {  if (saveSettingsIfNeeded) saveSettingsIfNeeded();  };
            mOptionsView->updateKeybindings = [this]() {  updateUseKeybindings();  };
            mOptionsView->copySetupFromSonoBus = [this]() {  copySetupFromSonoBus();  };
            mOptionsView->themeChanged = [this]() {  applyTheme();  };

            mOptionsView->addComponentListener(this);
            firsttime = true;
        }


        auto prefbounds = mOptionsView->getPreferredContentBounds();

        defHeight = prefbounds.getHeight();

        defWidth = jmin(defWidth + 8, dw->getWidth() - 30);
        defHeight = jmin(defHeight + 8, dw->getHeight() - 90); // 24


        auto wrap = std::make_unique<Component>();

        wrap->addAndMakeVisible(mOptionsView.get());

        mOptionsView->setBounds(juce::Rectangle<int>(0,0,defWidth,defHeight));

        wrap->setSize(defWidth,defHeight);

        updateOptionsState();
        
       
        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mTitleLabel->getScreenBounds().reduced(10));
        DBG("callout bounds: " << bounds.toString());
        settingsCalloutBox = & CallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false);
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(settingsCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }

        settingsClosedTimestamp = 0;


#if JUCE_WINDOWS
        if (firsttime && JUCEApplicationBase::isStandaloneApp() && getAudioDeviceManager())
        {
            mOptionsView->showWarnings();
        }
#endif


        mOptionsView->grabInitialFocus();

    }
    else {
        // dismiss it
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(settingsCalloutBox.get())) {
            box->dismiss();
            settingsCalloutBox = nullptr;
        }
    }
}

void SonobusAudioProcessorEditor::showMonitorDelayView(bool flag)
{
    if (flag && monDelayCalloutBox == nullptr) {

        auto wrap = std::make_unique<Viewport>();

        Component* dw = this;

#if JUCE_IOS || JUCE_ANDROID
        int defWidth = 230;
        int defHeight = 96;
#else
        int defWidth = 210;
        int defHeight = 86;
#endif

        if (!mMonitorDelayView) {
            mMonitorDelayView = std::make_unique<MonitorDelayView>(processor);
        }

        auto minbounds = mMonitorDelayView->getMinimumContentBounds();
        defWidth = minbounds.getWidth();
        defHeight = minbounds.getHeight();


        int extrawidth = 0;
        if (defHeight > dw->getHeight() - 24) {
            extrawidth = wrap->getScrollBarThickness() + 1;
        }

        wrap->setSize(jmin(defWidth + extrawidth, dw->getWidth() - 10), jmin(defHeight, dw->getHeight() - 24));


        mMonitorDelayView->setBounds(juce::Rectangle<int>(0,0,defWidth,defHeight));

        //mMonitorDelayView->updateParams();

        wrap->setViewedComponent(mMonitorDelayView.get(), false);
        mMonitorDelayView->setVisible(true);

        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mMonDelayButton->getScreenBounds());
        DBG("callout bounds: " << bounds.toString());
        monDelayCalloutBox = & CallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false);
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(monDelayCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }
    }
    else {
        // dismiss it
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(monDelayCalloutBox.get())) {
            box->dismiss();
            monDelayCalloutBox = nullptr;
        }
    }
}


void SonobusAudioProcessorEditor::updateState(bool rebuildInputChannels)
{

    currConnected = processor.isConnectedToServer();
    currGroup = processor.getCurrentJoinedGroup();

    if (currConnected && currGroup.isNotEmpty()) {
        mConnectButton->setButtonText(TRANS("Disconnect"));
        mConnectButton->setTextJustification(Justification::centredTop);
        mConnectButton->setToggleState(true, dontSendNotification);
    }
    else {
        mConnectButton->setButtonText(TRANS("Connect..."));
        mConnectButton->setToggleState(false, dontSendNotification);
        
        mPeerContainer->resetPendingUsers();
    }

    if (mRecordingButton) {
        mRecordingButton->setToggleState(processor.isRecordingToFile(), dontSendNotification);
    }

    mReverbModelChoice->setSelectedId(processor.getMainReverbModel(), dontSendNotification);
    mEffectsButton->setToggleState(processor.getMainReverbEnabled() || processor.getMainEqEnabled(), dontSendNotification);   // TW266: or the whole-mix EQ
    if (mMainEqView) mMainEqView->reload();


    if (mReverbEnabledButton->getToggleState()) {
        mReverbHeaderBg->setFill(Colour::fromFloatRGBA(0.2f, 0.5f, 0.7f, 0.5f));                
    } else {
        mReverbHeaderBg->setFill(Colour(0xff2a2a2a));
    }

    mReverbEnabledButton->setAlpha(mReverbEnabledButton->getToggleState() ? 1.0 : 0.5);

    int sendchval = (int) processor.getSendChannels();
    mSendChannelsChoice->setSelectedId(sendchval, dontSendNotification);


    if (sendchval > 0) {
        inputMeter->setFixedNumChannels(sendchval);
    } else {
        //inputMeter->setFixedNumChannels(processor.getMainBusNumInputChannels());
        inputMeter->setFixedNumChannels(processor.getActiveSendChannelCount());
    }

    if (rebuildInputChannels) {
        mInputChannelsContainer->rebuildChannelViews();
    }
    
    bool sendmute = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMainSendMute)->getValue();
    if (!mMainPushToTalkButton->isMouseButtonDown() && !mPushToTalkKeyDown) {
        mMainPushToTalkButton->setVisible(sendmute);
    }
    

    if (processor.getMainReverbModel() == SonobusAudioProcessor::ReverbModelFreeverb) {
        mReverbPreDelaySlider->setVisible(false);
        mReverbPreDelayLabel->setVisible(false);
    } else {
        mReverbPreDelaySlider->setVisible(true);
        mReverbPreDelayLabel->setVisible(true);        
    }

    mPeerLayoutMinimalButton->setToggleState(processor.getPeerDisplayMode() == SonobusAudioProcessor::PeerDisplayModeMinimal, dontSendNotification);
    mPeerLayoutFullButton->setToggleState(processor.getPeerDisplayMode() == SonobusAudioProcessor::PeerDisplayModeFull, dontSendNotification);

    if (!currGroup.isEmpty() && currConnected)
    {
        String grouptext;
        grouptext << (currConnectionInfo.groupIsPublic ? TRANS("[P] ") : "") << currGroup;
        mMainGroupLabel->setText(grouptext, dontSendNotification);
        String userstr;

        if (processor.getNumberRemotePeers() > 0) {
            userstr = String::formatted("%d", processor.getNumberRemotePeers() + 1);
        } else {
            userstr = "1";
        }

        mMainPeerLabel->setText(userstr, dontSendNotification);
        mMainUserLabel->setText(currConnectionInfo.userName, dontSendNotification);
        if (mMainUserBadge) mMainUserBadge->setIdentity(processor.getTwCountry(), processor.getTwInstruments());

        mMainUserLabel->setEnabled(true);
        mMainPeerLabel->setEnabled(true);
        mMainGroupLabel->setEnabled(true);

        mMainGroupImage->setVisible(true);
        mMainPersonImage->setVisible(true);
        mMainPeerLabel->setVisible(true);
        mMainLinkButton->setVisible(true);
        mMainLinkArrow->setVisible(true);

        if (processor.getNumberRemotePeers() == 0 && mPeerContainer->getPendingPeerCount() == 0) {
            String labstr;
            labstr << TRANS("Waiting for other users to join group") << " \"" << currGroup << "\"...";
            mMainMessageLabel->setText(labstr, dontSendNotification);
            mMainMessageLabel->setVisible(true);
        } else {
            mMainMessageLabel->setText("", dontSendNotification);
            mMainMessageLabel->setVisible(false);
        }
        
        mSetupAudioButton->setVisible(false);
        mPatchbayButton->setVisible(false);
    }
    else {
        mMainGroupLabel->setText("", dontSendNotification);
        mMainUserLabel->setText("", dontSendNotification);
        if (mMainUserBadge) mMainUserBadge->setIdentity({}, {});   // hide it along with your name

        mMainUserLabel->setEnabled(false);
        mMainPeerLabel->setEnabled(false);
        mMainGroupLabel->setEnabled(false);

        mMainGroupImage->setVisible(false);
        mMainPersonImage->setVisible(false);
        mMainPeerLabel->setVisible(false);
        mMainLinkButton->setVisible(false);
        mMainLinkArrow->setVisible(false);

        mPeerRecImage->setVisible(false);

        mMainMessageLabel->setVisible(true);

        if (processor.getNumberRemotePeers() == 0 /* || !currConnected */ ) {
            String message;
            message += TRANS("Press Connect button to start.") + "\n\n" + TRANS("Please use headphones if you are using a microphone!");
            mMainMessageLabel->setText(message, dontSendNotification);
        } else {
            mMainMessageLabel->setText("", dontSendNotification);
        }

        
        
#if JUCE_IOS || JUCE_ANDROID
        mPatchbayButton->setVisible(false);
        mSetupAudioButton->setVisible(false);
#else


        if (JUCEApplication::isStandaloneApp()) {

            mSetupAudioButton->setVisible(processor.getNumberRemotePeers() == 0);

        } else {
            mSetupAudioButton->setVisible(false);            
        }

        
        if (processor.getNumberRemotePeers() > 1 && !currConnected) {
            mPatchbayButton->setVisible(true);
        } else {
            mPatchbayButton->setVisible(false);            
        }
#endif   
    }
    
#if JUCE_IOS
    mIAAHostButton->setVisible(iaaConnected);
#endif
    
    commandManager.commandStatusChanged();

}


void SonobusAudioProcessorEditor::parameterChanged (const String& pname, float newValue)
{
    
    if (pname == SonobusAudioProcessor::paramMainSendMute) {
        {
            const ScopedLock sl (clientStateLock);
            clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, ""));
        }
        triggerAsyncUpdate();
    }
    else if (pname == SonobusAudioProcessor::paramMainRecvMute) {
        {
            const ScopedLock sl (clientStateLock);
            clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, ""));
        }
        triggerAsyncUpdate();
    }
    else if (pname == SonobusAudioProcessor::paramMetEnabled) {
        {
            const ScopedLock sl (clientStateLock);
            clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, ""));
        }
        triggerAsyncUpdate();
    }
    else if (pname == SonobusAudioProcessor::paramMetIsRecorded) {
        {
            const ScopedLock sl (clientStateLock);
            clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, ""));
        }
        triggerAsyncUpdate();
    }
    else if (pname == SonobusAudioProcessor::paramSendFileAudio) {
        {
            const ScopedLock sl (clientStateLock);
            clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, ""));
        }
        triggerAsyncUpdate();
    }
    else if (pname == SonobusAudioProcessor::paramSendSoundboardAudio) {
        {
            const ScopedLock sl (clientStateLock);
            clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, ""));
        }
        triggerAsyncUpdate();
    }
    else if (pname == SonobusAudioProcessor::paramMainReverbModel) {
        {
            const ScopedLock sl (clientStateLock);
            clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, ""));
        }
        triggerAsyncUpdate();
    }
    else if (pname == SonobusAudioProcessor::paramMainReverbEnabled) {
        {
            const ScopedLock sl (clientStateLock);
            clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, ""));
        }
        triggerAsyncUpdate();
    }
    else if (pname == SonobusAudioProcessor::paramSendChannels) {
        {
            const ScopedLock sl (clientStateLock);
            clientEvents.add(ClientEvent(ClientEvent::PeerChangedState, ""));
        }
        triggerAsyncUpdate();
    }
    else if (pname == SonobusAudioProcessor::paramInMonitorPan1 
             || pname == SonobusAudioProcessor::paramInMonitorPan2
             || pname == SonobusAudioProcessor::paramInMonitorMonoPan
             ) 
    {
        mPanChanged = true;
        triggerAsyncUpdate();
    }
}

void SonobusAudioProcessorEditor::updateServerStatusLabel(const String & mesg, bool mainonly)
{
    const double fadeAfterSec = 5.0;
    //mMainStatusLabel->setText(mesg, dontSendNotification);
    //Desktop::getInstance().getAnimator().fadeIn(mMainStatusLabel.get(), 200);
    //serverStatusFadeTimestamp = Time::getMillisecondCounterHiRes() * 1e-3 + fadeAfterSec;
    
    if (!mainonly) {
        //mServerStatusLabel->setText(mesg, dontSendNotification);
        //mPublicServerStatusInfoLabel->setText(mesg, dontSendNotification);
        //mServerInfoLabel->setVisible(false);
        //mServerStatusLabel->setVisible(true);
        //mPublicServerStatusInfoLabel->setVisible(true);

        mConnectView->updateServerStatusLabel(mesg, mainonly);
    }
}


String SonobusAudioProcessorEditor::generateNewUsername(const AooServerConnectionInfo & info)
{
    String newname = info.userName;
    
    // look for number as last word
    int spacepos = newname.lastIndexOf(" ");
    if (spacepos >= 0) {
        String lastword = newname.substring(spacepos+1);
        int ival = lastword.getIntValue();
        if (ival > 0) {
            // found a number, increment it
            newname = newname.substring(0, spacepos) + String::formatted(" %d", ival+1);
        }
        else {
            // no number, add one
            newname += " 2";
        }
    } else {
        // nothing, append a number 2
        newname += " 2";
    }
    
    return newname.trim();
}


void SonobusAudioProcessorEditor::handleAsyncUpdate()
{

    Array<ClientEvent> newevents;
    {
        const ScopedLock sl (clientStateLock);
        newevents = clientEvents;
        clientEvents.clearQuick();
    }
    
    for (auto & ev : newevents) {
        if (ev.type == ClientEvent::PeerChangedState) {
            peerStateUpdated = true;
            //mPeerContainer->updateLayout();
            //mPeerContainer->resized();
            //Timer::callAfterDelay(100, [this](){
            updatePeerState(true);
            updateState(false);
            //});
        }
        else if (ev.type == ClientEvent::ConnectEvent) {
            String statstr;
            if (ev.success) {
                statstr = TRANS("Connected to server");                
            } else {
                if (String(ev.message).contains("access denied")) {
                    statstr = TRANS("Already connected with this user name");

                    // try again with different username (auto-incremented)
                    currConnectionInfo.userName = generateNewUsername(currConnectionInfo);

                    DBG("Trying again with name: " << currConnectionInfo.userName);
                    connectWithInfo(currConnectionInfo, true);
                    
                    return;
                    
                } else {
                    statstr = TRANS("Connect failed: ") + ev.message;
                }

            }
            
            // we might already have autojoined a group, only attempt if we haven't
            if (processor.getCurrentJoinedGroup().isEmpty()) {
                
                // now attempt to join group
                if (ev.success) {
                    
                    if (currConnectionInfo.groupName.isNotEmpty()) {
                        
                        currConnectionInfo.timestamp = Time::getCurrentTime().toMilliseconds();
                        processor.addRecentServerConnectionInfo(currConnectionInfo);
                        
                        processor.setWatchPublicGroups(false);
                        
                        processor.joinServerGroup(currConnectionInfo.groupName, currConnectionInfo.groupPassword, currConnectionInfo.groupIsPublic);
                    }
                    else {
                        // we've connected but have not specified group, assume we want to see public groups
                        processor.setWatchPublicGroups(true);
                        mConnectView->updatePublicGroups();
                    }
                    
                    mConnectView->updateServerFieldsFromConnectionInfo();
                    
                    //mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::SystemType, "", "", "", "", statstr));
                    
                }
                else {
                    // switch to group page
                    mConnectView->showActiveGroupTab();
                }
            }
            else {
                DBG("Already joined a group, update currConnectionInfo");
                currConnectionInfo.groupName = processor.getCurrentJoinedGroup();
                currConnectionInfo.userName = processor.getCurrentUsername();
            }
            
            updateServerStatusLabel(statstr, false);
            updateState();
        }
        else if (ev.type == ClientEvent::DisconnectEvent) {
            // SonobusTW: nobody left to even out, put your settings back
            if (processor.isJamulusModeActive()) {
                processor.stopJamulusMode();
                updateJamulusButton();
            }
            if (processor.isLeaderModeActive()) {
                processor.stopLeaderMode();
                updateLeaderButton();
            }
            if (processor.isEarSyncActive()) {
                processor.stopEarSync();
                updateEarButton();
            }
            String statstr;
            if (ev.success) {
                statstr = TRANS("Disconnected from server");
            } else {
                //statstr = TRANS("Disconnect failed: ") + ev.message;
            }

            //mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::SystemType, "", "", "", "", statstr));

            //AccessibilityHandler::postAnnouncement(TRANS("Disconnected"), AccessibilityHandler::AnnouncementPriority::high);


            mPeerContainer->resetPendingUsers();
            updateServerStatusLabel(statstr);
            updatePeerState(true);
            updateState();
        }
        else if (ev.type == ClientEvent::GroupJoinEvent) {
            String statstr;
            if (ev.success) {
                statstr = TRANS("Joined Group: ") + ev.group;

                //AccessibilityHandler::postAnnouncement(statstr, AccessibilityHandler::AnnouncementPriority::high);

                showConnectPopup(false);

                mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::SystemType, ev.group, "", "", "", statstr));

                if (JUCEApplicationBase::isStandaloneApp() && saveSettingsIfNeeded) {
                    DBG("Saving settings");
                    saveSettingsIfNeeded();
                }


                // need to update layout too
                updateLayout();
                resized();

                mMainMessageLabel->setWantsKeyboardFocus(true);
                if (mMainMessageLabel->isShowing()) {
                    mMainMessageLabel->grabKeyboardFocus();
                }
            } else {

                if (processor.getCurrentJoinedGroup().isEmpty()) {
                    statstr = TRANS("Failed to join group: ") + ev.message;

                    mConnectView->groupJoinFailed();
                    
                    mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::SystemType, ev.group, "", "", "", statstr));
                    
                    // disconnect
                    processor.disconnectFromServer();
                }
                
            }
            updateServerStatusLabel(statstr, false);
            updateState();
        }
        else if (ev.type == ClientEvent::GroupLeaveEvent) {
            String statstr;
            if (ev.success) {
                statstr = TRANS("Left Group: ") + ev.group;
            } else {
                statstr = TRANS("Failed to leave group: ") + ev.message;
            }

            //AccessibilityHandler::postAnnouncement(statstr, AccessibilityHandler::AnnouncementPriority::high);

            mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::SystemType, ev.group, "", "", "", statstr));

            mPeerContainer->resetPendingUsers();
            updateServerStatusLabel(statstr);
            updatePeerState(true);
            updateState();
            // need to update layout too
            updateLayout();
            resized();
        }
        else if (ev.type == ClientEvent::PublicGroupModifiedEvent) {
            mConnectView->updatePublicGroups();
            if (mSessionsView->isVisible()) mSessionsView->updateGroups();
        }
        else if (ev.type == ClientEvent::PublicGroupDeletedEvent) {
            mConnectView->updatePublicGroups();
            if (mSessionsView->isVisible()) mSessionsView->updateGroups();
        }
        else if (ev.type == ClientEvent::PeerJoinEvent) {
            DBG("Peer " << ev.user << "joined doing full update");

            // TW247: no "- joined group" line in the chat any more (it slowed typing in busy rooms);
            // TW250: listed in the "Who came and went" box above the chat instead - only if they're still here
            // after 2.5 seconds (someone popping in and straight out isn't listed, so the box doesn't fill up),
            // and not a brief "who's here" visitor (it says so right after joining)
            {
                Component::SafePointer<SonobusAudioProcessorEditor> safeThis(this);
                const String user = ev.user;
                std::cout << "PEERNOTE " << user << " joined (listed if still here in 2.5 s)" << std::endl;
                Timer::callAfterDelay(2500, [safeThis, user] {
                    if (!safeThis || safeThis->processor.wasRecentVisitor(user)) return;
                    bool stillHere = false;
                    for (int i = 0; i < safeThis->processor.getNumberRemotePeers() && !stillHere; ++i)
                        stillHere = safeThis->processor.getRemotePeerUserName(i) == user;
                    if (!stillHere) { std::cout << "PEERNOTE " << user << " came and went within 2.5 s (not listed)" << std::endl; return; }
                    safeThis->mTwComingsShown.addIfNotAlreadyThere(user);
                    if (safeThis->mChatView) safeThis->mChatView->twNoteComingGoing(user, true);
                    std::cout << "PEERNOTE " << user << " came in (Who came and went)" << std::endl;
                });
            }

            // delay update
            Timer::callAfterDelay(200, [this] {
                updatePeerState(true);
                updateState(false);
            });
        }
        else if (ev.type == ClientEvent::PeerLeaveEvent) {
            // TW247: no "- left group" line in the chat any more (it slowed typing in busy rooms);
            // TW250: listed in the "Who came and went" box above the chat instead (if their coming in was)
            if (mTwComingsShown.contains(ev.user)) {   // (only someone listed as having come in)
                mTwComingsShown.removeString(ev.user);
                if (mChatView) mChatView->twNoteComingGoing(ev.user, false);
                std::cout << "PEERNOTE " << ev.user << " left (Who came and went)" << std::endl;
            }

            mPeerContainer->peerLeftGroup(ev.group, ev.user);

            updatePeerState(true);
            updateState(false);
        }
        else if (ev.type == ClientEvent::PeerPendingJoinEvent) {
            mPeerContainer->peerPendingJoin(ev.group, ev.user);
        }
        else if (ev.type == ClientEvent::PeerFailedJoinEvent) {
            mPeerContainer->peerFailedJoin(ev.group, ev.user);
        }
        else if (ev.type == ClientEvent::PeerBlockedJoinEvent) {
            mPeerContainer->peerBlockedJoin(ev.group, ev.user, ev.message, (int) lrint(ev.floatVal));
        }
        else if (ev.type == ClientEvent::PeerRequestedLatencyMatchEvent) {
            showLatencyMatchPrompt(ev.message, ev.floatVal);
        }
        else if (ev.type == ClientEvent::PeerSuggestedNewGroupEvent) {
            showSuggestedGroupPrompt(ev.user, ev.group, ev.message, ev.success, ev.array);
        }
        else if (ev.type == ClientEvent::PeerBlockedInfoChangedEvent) {
            updatePeerState(true);
        }
    }

    if (haveNewChatEvents.compareAndSetBool(false, true))
    {
        mChatView->refreshMessages();
    }

    if (mReloadFile) {
        loadAudioFromURL(mCurrentAudioFile);
        mReloadFile = false;
    }
}

void SonobusAudioProcessorEditor::copyGroupLink()
{
#if JUCE_IOS || JUCE_ANDROID
    String message;
    const bool singleurl = true;

    if (mConnectView && mConnectView->copyInfoToClipboard(singleurl, &message)) {
        /*
         URL url(message);
         if (url.isWellFormed()) {
         Array<URL> urlarray;
         urlarray.add(url);
         safeThis->mScopedShareBox = ContentSharer::shareFilesScoped(urlarray, [safeThis](bool result, const String& msg){ DBG("url share returned " << (int)result << " : " <<  msg);
         safeThis->mScopedShareBox = {};
         });
         } else
         */
        // just share as text for now
        {
            SafePointer<SonobusAudioProcessorEditor> safeThis(this);
            mScopedShareBox = ContentSharer::shareTextScoped(message, [safeThis](bool result, const String& msg){ DBG("share returned " << (int)result << " : " << msg);
                safeThis->mScopedShareBox = {};
            });
        }
    }
#else
    const bool singleurl = true;
    if (mConnectView && mConnectView->copyInfoToClipboard(singleurl)) {
        auto msg = TRANS("Copied group connection info to clipboard for you to share with others");
        showPopTip(msg, 3000, mMainLinkButton.get());
    }
#endif
}

void SonobusAudioProcessorEditor::showGroupMenu(bool show)
{
    Array<GenericItemChooserItem> items;

#if JUCE_IOS || JUCE_ANDROID
    items.add(GenericItemChooserItem(TRANS("Share Group Link"), {}, nullptr, false));
#else
    items.add(GenericItemChooserItem(TRANS("Copy Group Link"), {}, nullptr, false));
#endif

    items.add(GenericItemChooserItem(TRANS("Group Latency Match..."), {}, nullptr, true));

    items.add(GenericItemChooserItem(TRANS("VDO.Ninja Video Link..."), {}, nullptr, true));

    items.add(GenericItemChooserItem(TRANS("Suggest New Group..."), {}, nullptr, true));


    Component* dw = mMainLinkButton->findParentComponentOfClass<AudioProcessorEditor>();
    if (!dw) dw = mMainLinkButton->findParentComponentOfClass<Component>();
    juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mMainLinkButton->getScreenBounds());

    SafePointer<SonobusAudioProcessorEditor> safeThis(this);

    auto callback = [safeThis,dw,bounds](GenericItemChooser* chooser,int index) mutable {
        if (!safeThis) return;
        if (index == 0) {
            // copy group link
            safeThis->copyGroupLink();
        } else if (index == 1) {
            // group latency
            safeThis->showLatencyMatchView(true);
        } else if (index == 2) {
            // vdo ninja
            safeThis->showVDONinjaView(true, false);
        }
        else if (index == 3) {
            // suggest new group
            safeThis->showSuggestGroupView(true);
        }
    };

    GenericItemChooser::launchPopupChooser(items, bounds, dw, callback, -1, dw ? dw->getHeight()-30 : 0);
}

class SonobusAudioProcessorEditor::ApproveComponent : public Component
{
public:
    ApproveComponent(const String & buttonlabel, const String & button2Label="") {

        button.setButtonText(buttonlabel);

        button2.setButtonText(button2Label);

        addAndMakeVisible(label);
        addAndMakeVisible(button);

        if (button2Label.isNotEmpty()) {
            addAndMakeVisible(button2);
        }
    }

    void resized() override {
        FlexBox buttBox;
        buttBox.flexDirection = FlexBox::Direction::row;
        buttBox.items.add(FlexItem(5, 5).withMargin(0).withFlex(1));
        buttBox.items.add(FlexItem(100, 38, button).withMargin(0).withFlex(4));
        if (button2.isVisible()) {
            buttBox.items.add(FlexItem(5, 5).withMargin(0).withFlex(1));
            buttBox.items.add(FlexItem(70, 38, button2).withMargin(0).withFlex(2));
        }
        buttBox.items.add(FlexItem(5, 5).withMargin(0).withFlex(1));

        FlexBox mainBox;
        mainBox.flexDirection = FlexBox::Direction::column;
        mainBox.items.add(FlexItem(4, 4).withMargin(0).withFlex(0));
        mainBox.items.add(FlexItem(200, 40, label).withMargin(0).withFlex(1));
        mainBox.items.add(FlexItem(100, 40, buttBox).withMargin(0).withFlex(0));
        mainBox.items.add(FlexItem(4, 4).withMargin(0).withFlex(0));


        mainBox.performLayout(getLocalBounds());
    }

    Label  label;
    TextButton button;
    TextButton button2;
};

void SonobusAudioProcessorEditor::showLatencyMatchPrompt(const String & name, float latencyms)
{
    if (!mLatMatchApproveComponent) {
        mLatMatchApproveComponent = std::make_unique<ApproveComponent>(TRANS("Match Latency"), TRANS("Ignore"));
    }


    // jlcc
    if (latmatchCalloutBox == nullptr) {
        auto wrap = std::make_unique<Viewport>();

        Component* dw = this;

#if JUCE_IOS || JUCE_ANDROID
        const int defWidth = 260;
        const int defHeight = 120;
#else
        const int defWidth = 260;
        const int defHeight = 115;
#endif


        wrap->setSize(jmin(defWidth, dw->getWidth() - 20), jmin(defHeight, dw->getHeight() - 24));

        mLatMatchApproveComponent->setBounds(juce::Rectangle<int>(0,0,defWidth,defHeight));

        wrap->setViewedComponent(mLatMatchApproveComponent.get(), false);
        mLatMatchApproveComponent->setVisible(true);



        String mesg;
        mesg << name << " " << TRANS("requests to use a matched group latency of:");
        mesg << " " << lrintf(latencyms) << " ms";
        
        mLatMatchApproveComponent->label.setText(mesg, dontSendNotification);

        mLatMatchApproveComponent->button.onClick = [this,latencyms]() {
            processor.commitLatencyMatch(latencyms);

            // dismiss it
            if (CallOutBox * box = dynamic_cast<CallOutBox*>(latmatchCalloutBox.get())) {
                box->dismiss();
                latmatchCalloutBox = nullptr;
            }
        };

        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mMainLinkButton->getScreenBounds());
        DBG("callout bounds: " << bounds.toString());
        latmatchCalloutBox = & CallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false);
        if (CallOutBox * box = dynamic_cast<CallOutBox*>(latmatchCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }
    }

}

void SonobusAudioProcessorEditor::showSuggestedGroupPrompt(const String &name, const String &group, const String & grouppass, bool ispublic, const StringArray & others)
{
    if (!mSuggestedGroupComponent) {
        mSuggestedGroupComponent = std::make_unique<ApproveComponent>(TRANS("Connect To Group"), TRANS("Ignore"));
    }


    if (suggestedGroupCalloutBox == nullptr) {
        auto wrap = std::make_unique<Viewport>();

        Component* dw = this;

#if JUCE_IOS || JUCE_ANDROID
        const int defWidth = 260;
        const int defHeight = 190;
#else
        const int defWidth = 260;
        const int defHeight = 170;
#endif


        wrap->setSize(jmin(defWidth, dw->getWidth() - 20), jmin(defHeight, dw->getHeight() - 24));

        mSuggestedGroupComponent->setBounds(juce::Rectangle<int>(0,0,defWidth,defHeight));

        wrap->setViewedComponent(mSuggestedGroupComponent.get(), false);
        mSuggestedGroupComponent->setVisible(true);

        String mesg;
        if (ispublic) {
            mesg << TRANS("Requested to join a new public group:");
        } else {
            mesg << TRANS("Requested to join a new private group:");
        }

        mesg << "\n   " <<  TRANS("From: ") << name;
        mesg << "\n   " <<  TRANS("New Group: ") << group;
        mesg << "\n   " <<  TRANS("With: ") << others.joinIntoString(", ");

        mSuggestedGroupComponent->label.setText(mesg, dontSendNotification);

        mSuggestedGroupComponent->button.onClick = [this,group, grouppass, ispublic]() {
            // join new group
            currConnectionInfo.groupName = group;
            currConnectionInfo.groupPassword = grouppass;
            currConnectionInfo.groupIsPublic = ispublic;
            connectWithInfo(currConnectionInfo);

            // dismiss it
            if (CallOutBox * box = dynamic_cast<CallOutBox*>(suggestedGroupCalloutBox.get())) {
                box->dismiss();
                suggestedGroupCalloutBox = nullptr;
            }
        };

        mSuggestedGroupComponent->button2.onClick = [this]() {
            // dismiss it
            if (CallOutBox * box = dynamic_cast<CallOutBox*>(suggestedGroupCalloutBox.get())) {
                box->dismiss();
                suggestedGroupCalloutBox = nullptr;
            }
        };

        juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mMainLinkButton->getScreenBounds());
        DBG("callout bounds: " << bounds.toString());
        suggestedGroupCalloutBox = & SonoCallOutBox::launchAsynchronously (std::move(wrap), bounds , dw, false, [this](const Component * comp) {
            if (comp == mMainLinkButton.get()) return false;
            return true;
        });

        if (SonoCallOutBox * box = dynamic_cast<SonoCallOutBox*>(suggestedGroupCalloutBox.get())) {
            box->setDismissalMouseClicksAreAlwaysConsumed(true);
        }
    }

}


// SonobusTW: show/hide the open sessions (public groups) panel
void SonobusAudioProcessorEditor::showSessionsPanel(bool show)
{
    if (show == mSessionsView->isVisible()) return;

    mSessionsView->setVisible(show);
    mSessionsButton->setToggleState(show, dontSendNotification);

    if (!show && !mConnectView->isVisible()) {
        // stop asking the server for the public group list
        if (processor.getWatchPublicGroups()) {
            processor.setWatchPublicGroups(false);
        }
        // if we left our group while the panel was open, don't stay connected to the server with no group
        if (processor.isConnectedToServer() && processor.getCurrentJoinedGroup().isEmpty()) {
            processor.disconnectFromServer();
        }
        updateState();
    }

    resized();
}

bool SonobusAudioProcessorEditor::twColumnShown() const
{
    return (mChatView && mChatView->isVisible()) || (mSongRequestBox && mSongRequestBox->isVisible());
}

void SonobusAudioProcessorEditor::twGrowForColumn(bool allowresize)
{
#if !(JUCE_IOS || JUCE_ANDROID)
    // attempt resize
    if (allowresize && !isNarrow) {
        auto * display = Desktop::getInstance().getDisplays().getPrimaryDisplay();
        int maxwidth = display ? display->userArea.getWidth() : 1600;
        int newwidth = jmin(maxwidth, getWidth() + mChatView->getWidth());
        mAboutToShowChat = true;
        if (abs(newwidth - getWidth()) > 10 ) {
            if (abs(newwidth - getWidth()) < mChatView->getWidth()) {
                mChatShowDidResize = false;
            } else {
                mChatShowDidResize = true;
            }
            setSize(newwidth, getHeight());
        }
        else {
            mChatShowDidResize = false;
        }
    }
    else {
        mChatShowDidResize = false;
    }
#else
    mChatShowDidResize = false;
#endif
}

// TW259: the chat's "Request a song" row sits at the bottom of the Song requests window while that's open,
// and under the Chat heading otherwise
void SonobusAudioProcessorEditor::twPlaceRequestRow()
{
    if (!mChatView || !mSongRequestBox) return;
    const bool inRequests = mSongRequestBox->isVisible();
    if (inRequests == !mChatView->isRequestRowHere()) return;
    if (inRequests) { mSongRequestBox->setBottomRow(mChatView->getRequestRow()); mChatView->setRequestRowHere(false); }
    else { mSongRequestBox->setBottomRow(nullptr); mChatView->setRequestRowHere(true); }
    std::cout << "REQUESTROW now " << (inRequests ? "at the bottom of the Song requests window" : "under the Chat heading") << std::endl;
}

void SonobusAudioProcessorEditor::showRequestsPanel(bool show, bool allowresize)
{
    // TW198: the window only grows if the chat isn't already open (they share the column)
    if (show && !twColumnShown()) twGrowForColumn(allowresize);
    mSongRequestBox->setVisible(show);
    if (show) { mSongRequestBox->getList().refresh(); mRequestsSeenCount = processor.getSongRequests().size(); }
}

void SonobusAudioProcessorEditor::showChatPanel(bool show, bool allowresize)
{
    // TW198: the window only grows if Song requests isn't already open (they share the column)
    if (show && !twColumnShown()) twGrowForColumn(allowresize);

    mChatView->setVisible(show);

#if !(JUCE_IOS || JUCE_ANDROID)
    if (show && allowresize) {
        mChatView->setFocusToChat();
    }
#endif
}

void SonobusAudioProcessorEditor::showSoundboardPanel(bool show, bool allowresize)
{
#if !(JUCE_IOS || JUCE_ANDROID)
    // attempt resize
    if (allowresize && show && !isNarrow) {
        auto * display = Desktop::getInstance().getDisplays().getPrimaryDisplay();
        int maxwidth = display ? display->userArea.getWidth() : 1600;
        int newwidth = jmin(maxwidth, getWidth() + mSoundboardView->getWidth());
        mAboutToShowSoundboard = true;
        if (abs(newwidth - getWidth()) > 10 ) {
            if (abs(newwidth - getWidth()) < mSoundboardView->getWidth()) {
                mSoundboardShowDidResize = false;
            } else {
               mSoundboardShowDidResize = true;
            }
            setSize(newwidth, getHeight());
        }
        else {
           mSoundboardShowDidResize = false;
        }
    }
    else if (show) {
       mSoundboardShowDidResize = false;
    }
#else
   mSoundboardShowDidResize = false;
#endif

    mSoundboardView->setVisible(show);
    mSoundboardView->resized();
}


void SonobusAudioProcessorEditor::parentHierarchyChanged()
{    
    AudioProcessorEditor::parentHierarchyChanged();
}

//==============================================================================
void SonobusAudioProcessorEditor::paint (Graphics& g)
{
    // (Our component is opaque, so we must completely fill the background with a solid colour)
    TwTheme::fillBackground(g, getLocalBounds(), getLookAndFeel().findColour (ResizableWindow::backgroundColourId));
}

// test copies (--test-theme-screens): show or hide the Open Sessions panel and the Chart card
void SonobusAudioProcessorEditor::twTestShowPanels(bool show)
{
    showSessionsPanel(show);
    processor.setSongCardShown(show);
    mSongShownChange = -1;
    updateSongBanner();
}

// SonobusTW: Options > Theme changed - new colours everywhere, right away
// TW205: the "SonobusTW" title - in the Rush theme in Ultra (heavy slab serif, like "RUSH 2112" on the cover)
void SonobusAudioProcessorEditor::twTestChat (const String & text) { if (mChatView) mChatView->twTestSend(text); }
void SonobusAudioProcessorEditor::twTestChatFill (int n)
{
    if (!mChatView) return;
    const double t0 = Time::getMillisecondCounterHiRes();
    for (int i = 1; i <= n; ++i)
        mChatView->addNewChatMessage(SBChatEvent(SBChatEvent::UserType, processor.getCurrentJoinedGroup(), "Filler", "", "", "Test message number " + String(i)), true);
    std::cout << "CHAT filled with " << n << " messages in " << String((Time::getMillisecondCounterHiRes() - t0) / 1000.0, 2)
              << " s; the window shows from message " << mChatView->twTestShownFrom() << " of " << processor.getAllChatEvents().size() << std::endl;
}
void SonobusAudioProcessorEditor::twTestChatSave (const String & path)
{
    if (!mChatView) return;
    File(path).replaceWithText(mChatView->twTestSaveText());
    std::cout << "CHAT saved to " << path << std::endl;
}

void SonobusAudioProcessorEditor::twSetTitleFont()
{
    if (!mTitleLabel) return;
    if (TwTheme::metallicaTitle()) {   // TW241: heavy grey metal letters, tilted a little upward, like the "Black Album" logo
        mTitleLabel->setFont(Font(Font::getDefaultSansSerifFontName(), 21.0f, Font::bold));
        mTitleLabel->setComponentEffect(TwTheme::metalLetters());
        return;
    }
    if (TwTheme::rushTitle()) {
        static Typeface::Ptr ultra = Typeface::createSystemTypefaceFor (BinaryData::UltraRegular_ttf, BinaryData::UltraRegular_ttfSize);
        mTitleLabel->setFont(Font(ultra).withHeight(19.0f));
        mTitleLabel->setComponentEffect(nullptr);   // TW243: drawn in two lines, each with its own edge (TwTitleLabel)
        mTitleLabel->repaint();
        return;
    }
    mTitleLabel->setComponentEffect(nullptr);
    if (TwTheme::u2Title() || TwTheme::stevieTitle()) {   // TW240 (TW243: Stevie Wonder too): a brush script in gold, like "U2 The Unforgettable Fire" on the cover
        static Typeface::Ptr kaushan = Typeface::createSystemTypefaceFor (BinaryData::KaushanScriptRegular_ttf, BinaryData::KaushanScriptRegular_ttfSize);
        mTitleLabel->setFont(Font(kaushan).withHeight(25.0f));
    }
    else if (TwTheme::beatlesTitle()) mTitleLabel->setFont(Font(21.0f, Font::bold));   // TW244: plain bold, off-white
    else if (TwTheme::ledzepTitle()) {   // TW256: heavy, chunky letters in orange, like (not the same as) "LED ZEPPELIN" on the cover
        static Typeface::Ptr titan = Typeface::createSystemTypefaceFor (BinaryData::TitanOneRegular_ttf, BinaryData::TitanOneRegular_ttfSize);
        mTitleLabel->setFont(Font(titan).withHeight(22.0f));
    }
    else if (TwTheme::jazzlabelTitle()) {   // TW257: tall bold capitals, like the type on 1950s jazz covers
        static Typeface::Ptr pathway = Typeface::createSystemTypefaceFor (BinaryData::PathwayGothicOneRegular_ttf, BinaryData::PathwayGothicOneRegular_ttfSize);
        mTitleLabel->setFont(Font(pathway).withHeight(26.0f).boldened());
    }
    else if (TwTheme::milesTitle()) {   // TW212: tall narrow letters like "MILES DAVIS" on Kind of Blue
        static Typeface::Ptr pathway = Typeface::createSystemTypefaceFor (BinaryData::PathwayGothicOneRegular_ttf, BinaryData::PathwayGothicOneRegular_ttfSize);
        mTitleLabel->setFont(Font(pathway).withHeight(25.0f));
    }
    else mTitleLabel->setFont(Font(20.0f));
}

void SonobusAudioProcessorEditor::applyTheme()
{
    TwTheme::setCurrent(processor.getThemeId());
    const bool fontChanged = TwTheme::syncRushFonts();   // TW209: Rush's (TW212: and Miles Davis's) text font comes and goes straight away
    TwTheme::hueShift() = processor.getThemeHue() / 360.0f;
    TwTheme::setUserPicture(processor.getBgPicture(), processor.getBgPictureOpacity(), processor.getBgPictureSize(), processor.getBgPictureBlur());
    SonoLookAndFeel::applyThemeToAll();
    if (mTitleLabel) mTitleLabel->setColour(Label::textColourId, TwTheme::title());
    twSetTitleFont();
    // TW239: Rush: the main message, the Chat heading and the Song requests box in the "2112" colours
    if (mMainMessageLabel) {
        TwTheme::styleHeading(*mMainMessageLabel, {});
        if (!TwTheme::rushTitle()) mMainMessageLabel->removeColour(Label::textColourId);   // (other themes: the theme's text colour)
    }
    if (mChatView) mChatView->twApplyThemeText();
    if (mSongRequestBox) mSongRequestBox->applyThemeText();
    if (mConnectButton)   // TW212: the Disconnect button turns Kind of Blue steel blue in the Miles Davis theme (purple otherwise)
        mConnectButton->setColour(TextButton::buttonOnColourId, TwTheme::milesTitle() ? Colour(0xff4f7f9f).withAlpha(0.8f) : Colour::fromFloatRGBA(0.6, 0.4, 0.6, 0.6));
    TwTheme::applyRegistered();
    if (mThemeFlag) { static_cast<TwThemeFlag*>(mThemeFlag.get())->refresh(); updateLayout(); resized(); }
    // TW275: every open window now; closed ones (Options, pop-ups) when they next open (TwTheme::Watcher)
    ++TwTheme::generation();
    TwTheme::startWatching();
    auto & desk = Desktop::getInstance();
    for (int i = 0; i < desk.getNumComponents(); ++i)
        if (auto * c = desk.getComponent(i)) TwTheme::refreshTree(c);
    if (mOptionsView && !mOptionsView->isShowing()) TwTheme::refreshTree(mOptionsView.get());   // (closed: ready for next time)
    sendLookAndFeelChange();
    if (fontChanged) { updateLayout(); resized(); }   // text widths changed with the font
    repaint();
}

void SonobusAudioProcessorEditor::resized()
{
    // SonobusTW: lay out with your chosen chat width; if the open chat then covers the
    // Soundboard / Chat buttons, lay out once more with the chat just that much narrower
    // (never below 200 px). Your chosen width is kept for when there's room again.
    if (mTwResizeDepth > 0) { resizedLayout(); return; }
    ++mTwResizeDepth;
    mTwChatShrink = 0;
    resizedLayout();
    if (mChatView && twColumnShown() && !mChatOverlay && mChatButton && mSoundboardButton && mRequestsButton) {
        auto rightEdge = [this] (Component * c) { return getLocalArea(c, c->getLocalBounds()).getRight(); };
        Component * col = mSongRequestBox->isVisible() ? (Component *) mSongRequestBox.get() : (Component *) mChatView.get();
        const int need = jmax(rightEdge(mRequestsButton.get()), rightEdge(mSoundboardButton.get())) + 6 - getLocalArea(col, col->getLocalBounds()).getX();
        const int room = jmax(0, processor.getLastChatWidth() - 200);
        if (need > 0 && room > 0) {
            mTwChatShrink = jmin(need, room);
            resizedLayout();
        }
    }
    --mTwResizeDepth;
}

void SonobusAudioProcessorEditor::resizedLayout()
{
    // This is generally where you'll want to lay out the positions of any
    // subcomponents in your editor..

    Component::resized();
 
#if JUCE_IOS || JUCE_ANDROID
    int narrowthresh = 480; //520;
    int rnarrowthresh = 360; //520;
#else
    int narrowthresh = 690 ; // 644; // 588; //520;
    int rnarrowthresh = 380; // 588; //520;
#endif


    if (twColumnShown()) {
        narrowthresh += mChatView->getWidth();
    }

    if (mSoundboardView->isVisible()) {
       narrowthresh += mSoundboardView->getWidth();
    }

    if (mSessionsView->isVisible()) {
       narrowthresh += mSessionsView->getWidth();
    }

    bool nownarrow = getWidth() < narrowthresh;
    if (nownarrow != isNarrow) {
        isNarrow = nownarrow;
        mPeerContainer->setNarrowMode(isNarrow);
        mInputChannelsContainer->setNarrowMode(isNarrow);
        updateLayout();
    }

    bool nowrnarrow = getWidth() < rnarrowthresh;
    if (nowrnarrow != isReallyNarrow) {
        isReallyNarrow = nowrnarrow;
        updateLayout();
    }

   
    
    DBG("RESIZED to " << getWidth() << " " << getHeight());
    
    auto mainBounds = getLocalBounds();
    const auto menuHeight = getLookAndFeel().getDefaultMenuBarHeight();

    processor.setLastPluginBounds(mainBounds); // just relative
    

    if (mMenuBar) {
        auto menuBounds = mainBounds.removeFromTop(menuHeight);
        mMenuBar->setBounds(menuBounds);
    }

    int chatwidth = processor.getLastChatWidth() - mTwChatShrink;

    mChatOverlay = mainBounds.getWidth() - chatwidth < 340;

    mIgnoreResize = true; // important!
 
    // TW198: chat and Song requests share this column on the right. One open: it gets the whole column.
    // Both open: requests on top (your split, 40% to start), the divider, the chat below.
    auto column = getLocalBounds().removeFromRight(chatwidth);

    if (twColumnShown() || mAboutToShowChat) {
        if (!isNarrow || !mChatOverlay) {
            // take it off
            column = mainBounds.removeFromRight(chatwidth);
        }
    }
    mTwColumnArea = column;

    const bool bothshown = mChatView->isVisible() && mSongRequestBox->isVisible();
    if (bothshown) {
        const int barh = 8;
        const int minpart = 110;
        auto rest = column;
        int reqh = roundToInt(column.getHeight() * processor.getRequestsSplit()) - barh / 2;
        reqh = jlimit(jmin(minpart, column.getHeight() / 2), jmax(jmin(minpart, column.getHeight() / 2), column.getHeight() - barh - minpart), reqh);
        mSongRequestBox->setBounds(rest.removeFromTop(reqh));
        mRequestSplitBar->setBounds(rest.removeFromTop(barh));
        mChatView->setBounds(rest);
    } else {
        mSongRequestBox->setBounds(column);
        mChatView->setBounds(column);
    }
    if (mRequestSplitBar->isVisible() != bothshown) mRequestSplitBar->setVisible(bothshown);

    int soundboardwidth = processor.getLastSoundboardWidth();
    mSoundboardView->setBounds(getLocalBounds().removeFromRight(soundboardwidth));

    if (mSoundboardView->isVisible() || mAboutToShowSoundboard) {
        if (!isNarrow) {
            mSoundboardView->setBounds(mainBounds.removeFromRight(soundboardwidth));
        }
    }

    // SonobusTW: sessions panel takes space on the right, or overlays it when the window is narrow
    const int sessionswidth = 260;
    if (isNarrow) {
        mSessionsView->setBounds(mainBounds.withLeft(mainBounds.getRight() - sessionswidth));
    } else if (mSessionsView->isVisible()) {
        mSessionsView->setBounds(mainBounds.removeFromRight(sessionswidth));
    } else {
        mSessionsView->setBounds(mainBounds.withLeft(mainBounds.getRight() - sessionswidth));
    }

    mIgnoreResize = false;


    mTopLevelContainer->setBounds(getLocalBounds());

    mainBox.performLayout(mainBounds);


    mChatEdgeResizer->setBounds(mChatView->getLocalBounds().withWidth(5));
    mRequestsEdgeResizer->setBounds(mSongRequestBox->getLocalBounds().withWidth(5));

    mSoundboardEdgeResizer->setBounds(mSoundboardView->getLocalBounds().withWidth(5));


    int inchantargwidth = mMainViewport->getWidth() - 10;

    if (mInputChannelsContainer->getEstimatedWidth() != inchantargwidth && mInputChannelsContainer->isVisible()) {
        mInputChannelsContainer->setEstimatedWidth(inchantargwidth);
        mInputChannelsContainer->updateLayout(false);
    }

    juce::Rectangle<int> peersminbounds = mPeerContainer->getMinimumContentBounds();
    juce::Rectangle<int> inmixminbounds = mInputChannelsContainer->getMinimumContentBounds();

    juce::Rectangle<int> inmixactualbounds = juce::Rectangle<int>(0,0,0,0);

    if (mInputChannelsContainer->isVisible()) {
        inmixactualbounds = juce::Rectangle<int>(0, 0,
                                           std::max(inmixminbounds.getWidth(), inchantargwidth),
                                           inmixminbounds.getHeight() + 5);

        mInputChannelsContainer->setBounds(inmixactualbounds);
    }

    int vgap = inmixactualbounds.getHeight() > 0 ?  6 : 0;

    mPeerContainer->setBounds(juce::Rectangle<int>(0, inmixactualbounds.getBottom() + vgap, std::max(peersminbounds.getWidth(), mMainViewport->getWidth() - 10), std::max(peersminbounds.getHeight() + 5, mMainViewport->getHeight() - inmixactualbounds.getHeight() - vgap)));

    juce::Rectangle<int> totbounds = mPeerContainer->getBounds().getUnion(inmixactualbounds);
    //totbounds.setHeight(totbounds.getHeight());


    auto viewpos = mMainViewport->getViewPosition();

    mMainContainer->setBounds(totbounds);

    mMainViewport->setViewPosition(viewpos);


#if JUCE_IOS || JUCE_ANDROID
    mSetupAudioButton->setSize(150, 1);
#else
    mSetupAudioButton->setSize(150, 50);	
#endif
	
    mSetupAudioButton->setCentrePosition(mMainViewport->getX() + 0.5*mMainViewport->getWidth(), mMainViewport->getY() + inmixactualbounds.getHeight() + 45);
    
    mMainMessageLabel->setBounds(mMainViewport->getX() + 10, mSetupAudioButton->getBottom() + 10, mMainViewport->getRight() - mMainViewport->getX() - 20, jmin(120, mMainViewport->getBottom() - (mSetupAudioButton->getBottom() + 10)));
    
    auto metbgbounds = juce::Rectangle<int>(mMetEnableButton->getX(), mMetEnableButton->getY(), mMetConfigButton->getRight() - mMetEnableButton->getX(),  mMetEnableButton->getHeight()).expanded(2, 2);
    mMetButtonBg->setRectangle (metbgbounds.toFloat());


    //auto grouptextbounds = juce::Rectangle<int>(mMainPeerLabel->getX(), mMainGroupImage->getY(), mMainUserLabel->getRight() - mMainPeerLabel->getX(),  mMainGroupImage->getHeight()).expanded(2, 2);
    //auto grouptextbounds = juce::Rectangle<int>(mMainPeerLabel->getX(), mMainGroupImage->getY(), mMainUserLabel->getRight() - mMainPeerLabel->getX(),  mMainUserLabel->getBottom() - mMainGroupImage->getY());
    auto grouptextbounds = juce::Rectangle<int>(mMainPeerLabel->getX(), mPeerLayoutFullButton->getY(), mMainUserLabel->getRight() - mMainPeerLabel->getX(),  mPeerLayoutFullButton->getHeight());
    mMainLinkButton->setBounds(grouptextbounds);

    auto triwidth = 12;
    auto triheight = 8;
    //auto linkarrowrect = juce::Rectangle<int>(mMainLinkButton->getRight() - triwidth - 4, mMainLinkButton->getBottom() - mMainLinkButton->getHeight()/2 - triheight + 2, triwidth, triheight);
    auto linkarrowrect = juce::Rectangle<int>(mMainLinkButton->getRight() - triwidth - 4, mMainLinkButton->getBottom() - triheight - 4, triwidth, triheight);
    mMainLinkArrow->setTransformToFit(linkarrowrect.toFloat(), RectanglePlacement::stretchToFit);


    const auto precwidth = 20;
    auto peerrecbounds = juce::Rectangle<int>(mMainLinkButton->getRight() - precwidth - 4, mMainLinkButton->getY() + mMainLinkButton->getHeight()/2 - precwidth/2, precwidth,  precwidth);
    mPeerRecImage->setTransformToFit(peerrecbounds.toFloat(), RectanglePlacement::fillDestination);


    mDragDropBg->setRectangle (getLocalBounds().toFloat());


    auto filebgbounds = juce::Rectangle<int>(mPlayButton->getX(), mWaveformThumbnail->getY(), 
                                       mDismissTransportButton->getRight() - mPlayButton->getX(),  
                                       mDismissTransportButton->getBottom() - mWaveformThumbnail->getY()).expanded(4, 6);
    mFileAreaBg->setRectangle (filebgbounds.toFloat());
    
    // connect component stuff
    if (mConnectView) {
        mConnectView->setBounds(getLocalBounds());
    }

    mConnectionTimeLabel->setBounds(mConnectButton->getBounds().removeFromBottom(16));
    
    if (mRecordingButton) {
        mFileRecordingLabel->setBounds(mRecordingButton->getBounds().removeFromBottom(14).translated(0, 1));
    }

    mDrySlider->setMouseDragSensitivity(jmax(128, mDrySlider->getWidth()));
    mOutGainSlider->setMouseDragSensitivity(jmax(128, mOutGainSlider->getWidth()));
    //mInGainSlider->setMouseDragSensitivity(jmax(128, mInGainSlider->getWidth()));

    mDryLabel->setBounds(mDrySlider->getBounds().removeFromTop(17).removeFromLeft(mDrySlider->getWidth() - mDrySlider->getTextBoxWidth() + 3).translated(4, -2));
    //mInGainLabel->setBounds(mInGainSlider->getBounds().removeFromTop(14).removeFromLeft(mInGainSlider->getWidth() - mInGainSlider->getTextBoxWidth() + 3).translated(4, 0));
    mOutGainLabel->setBounds(mOutGainSlider->getBounds().removeFromTop(17).removeFromLeft(mOutGainSlider->getWidth() - mOutGainSlider->getTextBoxWidth() + 3).translated(4, -2));


    
    Component* dw = this; 
    
    if (auto * callout = dynamic_cast<CallOutBox*>(effectsCalloutBox.get())) {
        callout->updatePosition(dw->getLocalArea(nullptr, mEffectsButton->getScreenBounds()), dw->getLocalBounds());
    }


    updateSliderSnap();

}


void SonobusAudioProcessorEditor::updateLayout()
{
    int minKnobWidth = 50;
    int minSliderWidth = 50;
    int minPannerWidth = 40;
    int minitemheight = 36;
    int knobitemheight = 80;
    int minpassheight = 30;
    int setitemheight = 36;
    int minButtonWidth = 90;
    int inmeterwidth = 22 ;
    int outmeterwidth = 22 ;
    int iconheight = 18; // 24;
    int iconwidth = iconheight;
    int knoblabelheight = 18;
    int toolwidth = 44;
    int mintoolwidth = 38;
#if JUCE_IOS || JUCE_ANDROID
    // make the button heights a bit more for touchscreen purposes
    iconheight = 22; // 24;
    minitemheight = 44;
    knobitemheight = 90;
    minpassheight = 38;
#endif

    // adjust max meterwidth if channel count > 2
    if (processor.getActiveSendChannelCount() > 2 && processor.getSendChannels() == 0) {
        inmeterwidth = 5 * processor.getActiveSendChannelCount();
    }
    if (processor.getMainBusNumOutputChannels() > 2) {
        outmeterwidth = 5 * processor.getMainBusNumOutputChannels();
    }

    int mutew = 52;
    int inmixw = 74;
    int choicew = inmixw + mutew + 3;

    inGainBox.items.clear();
    inGainBox.flexDirection = FlexBox::Direction::row;
    //inGainBox.items.add(FlexItem(minKnobWidth, minitemheight, *mInGainSlider).withMargin(0).withFlex(1));
    //inGainBox.items.add(FlexItem(choicew, minitemheight, *mSendChannelsLabel).withMargin(0).withFlex(0.5));
    inGainBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0.1));
    inGainBox.items.add(FlexItem(choicew, minitemheight, *mSendChannelsChoice).withMargin(0).withFlex(1).withMaxWidth(160));
    inGainBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0.1));

    dryBox.items.clear();
    dryBox.flexDirection = FlexBox::Direction::row;
    dryBox.items.add(FlexItem(4, 6).withMargin(0).withFlex(0));
    dryBox.items.add(FlexItem(minKnobWidth, minitemheight, *mDrySlider).withMargin(0).withFlex(1));

    
    outBox.items.clear();
    outBox.flexDirection = FlexBox::Direction::column;
    outBox.items.add(FlexItem(minKnobWidth, minitemheight, *mOutGainSlider).withMargin(0).withFlex(1)); //.withAlignSelf(FlexItem::AlignSelf::center));

    inMeterBox.items.clear();
    inMeterBox.flexDirection = FlexBox::Direction::column;
    inMeterBox.items.add(FlexItem(inmeterwidth, minitemheight, *inputMeter).withMargin(0).withFlex(1).withMaxWidth(inmeterwidth).withAlignSelf(FlexItem::AlignSelf::center));

    mainMeterBox.items.clear();
    mainMeterBox.flexDirection = FlexBox::Direction::column;
    mainMeterBox.items.add(FlexItem(outmeterwidth, minitemheight, *outputMeter).withMargin(0).withFlex(1).withMaxWidth(outmeterwidth).withAlignSelf(FlexItem::AlignSelf::center));
    
    inputPannerBox.items.clear();
    inputPannerBox.flexDirection = FlexBox::Direction::row;
    inputPannerBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0.2));
    inputPannerBox.items.add(FlexItem(inmixw, minitemheight, *mInMixerButton).withMargin(0).withFlex(1).withMaxWidth(160 - mutew - 3));
    inputPannerBox.items.add(FlexItem(3, 6).withMargin(0).withFlex(0));
    inputPannerBox.items.add(FlexItem(mutew, minitemheight, *mInMuteButton).withMargin(0).withFlex(0.0));
    //inputPannerBox.items.add(FlexItem(mutew, minitemheight, *mInEffectsButton).withMargin(0).withFlex(0));
    inputPannerBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0.2));

    inputLeftBox.items.clear();
    inputLeftBox.flexDirection = FlexBox::Direction::column;
    inputLeftBox.items.add(FlexItem(choicew + 4, minitemheight, inGainBox).withMargin(0).withFlex(1)); //.withMaxWidth(isNarrow ? 160 : 120));
    inputLeftBox.items.add(FlexItem(4, 4).withMargin(0).withFlex(0));
    inputLeftBox.items.add(FlexItem(mutew+inmixw + 10, minitemheight, inputPannerBox).withMargin(0).withFlex(1)); //.withMaxWidth(maxPannerWidth));

    inputButtonBox.items.clear();
    inputButtonBox.flexDirection = FlexBox::Direction::row;
    inputButtonBox.items.add(FlexItem(4, 6).withMargin(0).withFlex(0));   // TW251: spare room goes to Charts / Suggest a song (was a gap here)
    inputButtonBox.items.add(FlexItem(mutew, minitemheight, *mInSoloButton).withMargin(0).withFlex(0) ); //.withMaxWidth(maxPannerWidth));
    inputButtonBox.items.add(FlexItem(3, 4));
    const bool jamOffArmed = Time::getMillisecondCounterHiRes() < mJamOffArmedUntilMs && processor.isJamulusModeActive();
    // TW251: JAMUL and FOL LDR are narrower when off (shorter names); the room goes to a bigger Charts button
    const int jamW = jamOffArmed ? 170 : (processor.isJamulusModeActive() ? mutew + 26 : mutew + 8);
    const int leadW = processor.isLeaderModeActive() ? 110 : mutew + 14;
    const int songW = mutew + 50;
    const int reqW = 38;   // TW251: Suggest a song (was 30)
    inputButtonBox.items.add(FlexItem(jamW, minitemheight, *mJamulusButton).withMargin(0).withFlex(0) );
    if (mJamulusMenuButton->isVisible())
        inputButtonBox.items.add(FlexItem(20, minitemheight, *mJamulusMenuButton).withMargin(0).withFlex(0) );
    inputButtonBox.items.add(FlexItem(3, 4));
    inputButtonBox.items.add(FlexItem(leadW, minitemheight, *mLeaderButton).withMargin(0).withFlex(0) );
    inputButtonBox.items.add(FlexItem(3, 4));
    // TW251: Charts, then Suggest a song (Song requests) right next to it, a little bigger; when there's spare
    // room (e.g. the chat panel closed) these two grow to fill it, so there's no gap
    inputButtonBox.items.add(FlexItem(songW, minitemheight, *mSongButton).withMargin(0).withFlex(2).withMaxWidth(260) );
    inputButtonBox.items.add(FlexItem(3, 4));
    inputButtonBox.items.add(FlexItem(reqW, minitemheight, *mRequestsButton).withMargin(0).withFlex(1).withMaxWidth(90) );
    inputButtonBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0));
    //inputButtonBox.items.add(FlexItem(mutew, minitemheight, *mMonDelayButton).withMargin(0).withFlex(0) ); //.withMaxWidth(maxPannerWidth));
    inputButtonBox.items.add(FlexItem(3, 4));
    inputButtonBox.items.add(FlexItem(toolwidth, minitemheight, *mSessionsButton).withMargin(0).withFlex(0) );
    inputButtonBox.items.add(FlexItem(7, 6).withMargin(0).withFlex(0));
    inputButtonBox.items.add(FlexItem(toolwidth, minitemheight, *mSoundboardButton).withMargin(0).withFlex(0) ); //.withMaxWidth(maxPannerWidth));
    inputButtonBox.items.add(FlexItem(7, 6).withMargin(0).withFlex(0));
    inputButtonBox.items.add(FlexItem(toolwidth, minitemheight, *mChatButton).withMargin(0).withFlex(0) );   // (TW251: chat is now the last)
    inputButtonBox.items.add(FlexItem(7, 6).withMargin(0).withFlex(0));

    inputRightBox.items.clear();
    inputRightBox.flexDirection = FlexBox::Direction::column;
    inputRightBox.items.add(FlexItem(minSliderWidth, minitemheight, dryBox).withMargin(0).withFlex(1)); //.withMaxWidth(isNarrow ? 160 : 120));
    inputRightBox.items.add(FlexItem(4, 4).withMargin(0).withFlex(0));
    inputRightBox.items.add(FlexItem(2*mutew + 10, minitemheight, inputButtonBox).withMargin(0).withFlex(1)); //.withMaxWidth(maxPannerWidth));

    inputMainBox.items.clear();
    inputMainBox.flexDirection = FlexBox::Direction::row;
    inputMainBox.items.add(FlexItem(jmax(choicew + 4, 2*mutew + 16), minitemheight + minitemheight + 4, inputLeftBox).withMargin(0).withFlex(1)); //.withMaxWidth(isNarrow ? 160 : 120));
    inputMainBox.items.add(FlexItem(4, 6).withMargin(0).withFlex(0));
    inputMainBox.items.add(FlexItem(inmeterwidth, minitemheight, inMeterBox).withMargin(0).withFlex(0));
    inputMainBox.items.add(FlexItem(4, 6).withMargin(0).withFlex(0));
    // SonobusTW: the button row under Monitor (SOLO, JAMULUS, FLW Leader, sessions, soundboard, chat)
    // gets the width it needs, so it doesn't spill under the chat panel
    const int twRowW = mutew + 3 + jamW + (mJamulusMenuButton->isVisible() ? 20 : 0) + 3
                       + leadW + 3 + songW + 3 + reqW + 2 + 3 + 3 * (toolwidth + 7);   // TW251
    inputMainBox.items.add(FlexItem(jmax(minSliderWidth, 2*mutew + 16, twRowW), minitemheight + minitemheight +4, inputRightBox).withMargin(0).withFlex(1)) ; //.withMaxWidth(isNarrow ? 160 : 120));

    int minmainw = jmax(minPannerWidth, 2*mutew + 8) + inmeterwidth + jmax(minPannerWidth, 2*mutew + 8);
    
    outputMainBox.items.clear();
    outputMainBox.flexDirection = FlexBox::Direction::row;
    outputMainBox.items.add(FlexItem(7, 6).withMargin(0).withFlex(0));
    outputMainBox.items.add(FlexItem(toolwidth, minitemheight, *mBufferMinButton).withMargin(0).withFlex(0));
    outputMainBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0));
    outputMainBox.items.add(FlexItem(toolwidth, minitemheight, *mEarButton).withMargin(0).withFlex(0));
    outputMainBox.items.add(FlexItem(4, 6).withMargin(0).withFlex(0));
    outputMainBox.items.add(FlexItem(toolwidth, minitemheight, *mEffectsButton).withMargin(0).withFlex(0));
    outputMainBox.items.add(FlexItem(4, 6).withMargin(0).withFlex(0));
    outputMainBox.items.add(FlexItem(minSliderWidth, minitemheight, outBox).withMargin(0).withFlex(1)); //.withMaxWidth(isNarrow ? 160 : 120));
    outputMainBox.items.add(FlexItem(4, 6).withMargin(0).withFlex(0));
    outputMainBox.items.add(FlexItem(outmeterwidth, minitemheight, mainMeterBox).withMargin(0).withFlex(0));
    if (isNarrow) {
        outputMainBox.items.add(FlexItem(21, 6).withMargin(0).withFlex(0));
    } else {
        outputMainBox.items.add(FlexItem(16, 6).withMargin(0).withFlex(0));        
    }

    
    paramsBox.items.clear();
    paramsBox.flexDirection = FlexBox::Direction::column;
    paramsBox.items.add(FlexItem(minmainw, minitemheight + minitemheight + 4, inputMainBox).withMargin(2).withFlex(0));



    mainGroupBox.items.clear();
    mainGroupBox.flexDirection = FlexBox::Direction::row;
    //mainGroupBox.items.add(FlexItem(24, minitemheight/2, *mMainPeerLabel).withMargin(0).withFlex(0));
    mainGroupBox.items.add(FlexItem(iconwidth, iconheight, *mMainGroupImage).withMargin(0).withFlex(0));
    mainGroupBox.items.add(FlexItem(2, 4));
    mainGroupBox.items.add(FlexItem(minButtonWidth, minitemheight/2 - 0, *mMainGroupLabel).withMargin(0).withFlex(1));


    mainUserBox.items.clear();
    mainUserBox.flexDirection = FlexBox::Direction::row;
    //mainUserBox.items.add(FlexItem(24, 4));
    mainUserBox.items.add(FlexItem(iconwidth, iconheight, *mMainPersonImage).withMargin(0).withFlex(0));
    mainUserBox.items.add(FlexItem(2, 4));
    mainUserBox.items.add(FlexItem(minButtonWidth, minitemheight/2 - 0, *mMainUserLabel).withMargin(0).withFlex(1));

    mainGroupUserBox.items.clear();
    mainGroupUserBox.flexDirection = FlexBox::Direction::column;
    //mainGroupUserBox.items.add(FlexItem(2, 2));
    mainGroupUserBox.items.add(FlexItem(minButtonWidth, minitemheight/2 - 4, mainGroupBox).withMargin(0).withFlex(0));
    mainGroupUserBox.items.add(FlexItem(2, 2));
    mainGroupUserBox.items.add(FlexItem(minButtonWidth, minitemheight/2 - 4, mainUserBox).withMargin(0).withFlex(0));
    mainGroupUserBox.items.add(FlexItem(2, 2));

    mainGroupLayoutBox.items.clear();
    mainGroupLayoutBox.flexDirection = FlexBox::Direction::row;
    mainGroupLayoutBox.items.add(FlexItem(1, 4));
    mainGroupLayoutBox.items.add(FlexItem(toolwidth, minitemheight, *mPeerLayoutMinimalButton).withMargin(0).withFlex(0));
    mainGroupLayoutBox.items.add(FlexItem(toolwidth, minitemheight, *mPeerLayoutFullButton).withMargin(0).withFlex(0));
    //mainGroupLayoutBox.items.add(FlexItem(3, 4));
    //mainGroupLayoutBox.items.add(FlexItem(toolwidth, minitemheight, *mChatButton).withMargin(0).withFlex(0) ); //.withMaxWidth(maxPannerWidth));
    mainGroupLayoutBox.items.add(FlexItem(4, 4));
    mainGroupLayoutBox.items.add(FlexItem(24, minitemheight, *mMainPeerLabel).withMargin(0).withFlex(0));
    mainGroupLayoutBox.items.add(FlexItem(minButtonWidth, minitemheight - 5, mainGroupUserBox).withMargin(0).withFlex(1));
    if (processor.isConnectedToServer() && processor.getCurrentJoinedGroup().isNotEmpty() && !isReallyNarrow) {
        mainGroupLayoutBox.items.add(FlexItem(3, 4).withMargin(1).withFlex(0.0));
        mainGroupLayoutBox.items.add(FlexItem(toolwidth, minitemheight, *mVideoButton).withMargin(0).withFlex(0));
        mVideoButton->setVisible(true);
    }
    else {
        mVideoButton->setVisible(false);
    }



    connectBox.items.clear();
    connectBox.flexDirection = FlexBox::Direction::column;
    connectBox.items.add(FlexItem(4, 2));
    connectBox.items.add(FlexItem(minButtonWidth, minitemheight, titleBox).withMargin(0).withFlex(1));
    // SonobusTW: the theme's flag row under the Connect button (Canadian theme only)
    const int flagRowH = (mThemeFlag && static_cast<TwThemeFlag*>(mThemeFlag.get())->hasFlag()) ? 22 : 0;
    if (flagRowH > 0) {
        connectBox.items.add(FlexItem(4, 3));
        connectBox.items.add(FlexItem(minButtonWidth, flagRowH, *mThemeFlag).withMargin(0).withFlex(0));
    }
    connectBox.items.add(FlexItem(4, 4));
    connectBox.items.add(FlexItem(minButtonWidth, minitemheight, mainGroupLayoutBox).withMargin(0).withFlex(1));
    connectBox.items.add(FlexItem(4, 2));

    titleBox.items.clear();
    titleBox.flexDirection = FlexBox::Direction::row;
    titleBox.items.add(FlexItem(2, 20).withMargin(1).withFlex(0));
    titleBox.items.add(FlexItem(minitemheight - 8, minitemheight - 12, *mSettingsButton).withMargin(1).withMaxWidth(44).withFlex(0));
    titleBox.items.add(FlexItem(TwTheme::rushTitle() ? 128 : 110, 20, *mTitleLabel).withMargin(1).withFlex(0)); // wide enough for "SonobusTW" (TW250: Rush's bigger two-line title a little wider)
    if (iaaConnected) {
        titleBox.items.add(FlexItem(4, 4).withMargin(1).withFlex(0.0));
        titleBox.items.add(FlexItem(minitemheight, minitemheight, *mIAAHostButton).withMargin(0).withFlex(0));
    }
    titleBox.items.add(FlexItem(4, 4).withMargin(1).withFlex(0.0));
    titleBox.items.add(FlexItem(minButtonWidth, minitemheight, *mConnectButton).withMargin(0).withFlex(1));
    if (processor.isConnectedToServer() && processor.getCurrentJoinedGroup().isNotEmpty()) {
        titleBox.items.add(FlexItem(3, 4).withMargin(1).withFlex(0.0));
        titleBox.items.add(FlexItem(toolwidth, minitemheight, *mAltConnectButton).withMargin(0).withFlex(0));
        mAltConnectButton->setVisible(true);
    }
    else {
        mAltConnectButton->setVisible(false);
    }

    
    middleBox.items.clear();
    int midboxminheight =  minitemheight * 2 + 8 + (flagRowH > 0 ? flagRowH + 3 : 0); //(knobitemheight + 4);
    int midboxminwidth = 296;
    
    if (isNarrow) {
        middleBox.flexDirection = FlexBox::Direction::column;
        middleBox.items.add(FlexItem(150, minitemheight*2 + 8 + (flagRowH > 0 ? flagRowH + 3 : 0), connectBox).withMargin(2).withFlex(0));
        middleBox.items.add(FlexItem(5, 2));
        middleBox.items.add(FlexItem(100, minitemheight + minitemheight + 6, paramsBox).withMargin(2).withFlex(0));
        middleBox.items.add(FlexItem(6, 2));

        //midboxminheight = (minitemheight*1.5 + minitemheight * 2 + 20);
        midboxminwidth = 190;

        midboxminheight = 0;
        for (auto & item : middleBox.items) {
            midboxminheight += item.minHeight;
        }

    } else {
        middleBox.flexDirection = FlexBox::Direction::row;        
        middleBox.items.add(FlexItem(280, minitemheight*2+8 + (flagRowH > 0 ? flagRowH + 3 : 0), connectBox).withMargin(2).withFlex(1.5).withMaxWidth(470));
        middleBox.items.add(FlexItem(1, 1).withMaxWidth(3).withFlex(0.5));
        middleBox.items.add(FlexItem(minKnobWidth*4 + inmeterwidth*2, minitemheight + minitemheight, paramsBox).withMargin(2).withFlex(4));

        midboxminwidth = 0;
        for (auto & item : middleBox.items) {
            midboxminwidth += item.minWidth;
        }

    }



    toolbarTextBox.items.clear();
    toolbarTextBox.flexDirection = FlexBox::Direction::column;
    toolbarTextBox.items.add(FlexItem(40, minitemheight/2, *mMainStatusLabel).withMargin(0).withFlex(1));


    metVolBox.items.clear();
    metVolBox.flexDirection = FlexBox::Direction::column;
    metVolBox.items.add(FlexItem(minKnobWidth, knoblabelheight, *mMetLevelSliderLabel).withMargin(0).withFlex(0));
    metVolBox.items.add(FlexItem(minKnobWidth, minitemheight, *mMetLevelSlider).withMargin(0).withFlex(1));

    metTempoBox.items.clear();
    metTempoBox.flexDirection = FlexBox::Direction::column;
    metTempoBox.items.add(FlexItem(minKnobWidth, knoblabelheight, *mMetTempoSliderLabel).withMargin(0).withFlex(0));
    metTempoBox.items.add(FlexItem(minKnobWidth, minitemheight, *mMetTempoSlider).withMargin(0).withFlex(1));

    metSendSyncBox.items.clear();
    metSendSyncBox.flexDirection = FlexBox::Direction::row;
    if (!JUCEApplicationBase::isStandaloneApp()) {
        metSendSyncBox.items.add(FlexItem(40, minitemheight, *mMetSyncButton).withMargin(0).withFlex(1));
        metSendSyncBox.items.add(FlexItem(2, 5).withMargin(0).withFlex(0));
    }
    metSendSyncBox.items.add(FlexItem(40, minitemheight, *mMetSyncFileButton).withMargin(0).withFlex(1));


    metSendBox.items.clear();
    metSendBox.flexDirection = FlexBox::Direction::column;
    metSendBox.items.add(FlexItem(80, minitemheight, metSendSyncBox).withMargin(0).withFlex(0));
    metSendBox.items.add(FlexItem(5, 5).withMargin(0).withFlex(1));
    metSendBox.items.add(FlexItem(60, minitemheight, *mMetSendButton).withMargin(0).withFlex(0));

    metBox.items.clear();
    metBox.flexDirection = FlexBox::Direction::row;
    metBox.items.add(FlexItem(minKnobWidth, minitemheight, metTempoBox).withMargin(0).withFlex(1));
    metBox.items.add(FlexItem(minKnobWidth, minitemheight, metVolBox).withMargin(0).withFlex(1));
    metBox.items.add(FlexItem(3, 6).withMargin(0).withFlex(0));
    metBox.items.add(FlexItem(80, minitemheight, metSendBox).withMargin(2).withFlex(1));

    
    // effects

    reverbSizeBox.items.clear();
    reverbSizeBox.flexDirection = FlexBox::Direction::column;
    reverbSizeBox.items.add(FlexItem(minKnobWidth, knoblabelheight, *mReverbSizeLabel).withMargin(0).withFlex(0));
    reverbSizeBox.items.add(FlexItem(minKnobWidth, minitemheight, *mReverbSizeSlider).withMargin(0).withFlex(1));

    reverbLevelBox.items.clear();
    reverbLevelBox.flexDirection = FlexBox::Direction::column;
    reverbLevelBox.items.add(FlexItem(minKnobWidth, knoblabelheight, *mReverbLevelLabel).withMargin(0).withFlex(0));
    reverbLevelBox.items.add(FlexItem(minKnobWidth, minitemheight, *mReverbLevelSlider).withMargin(0).withFlex(1));

    reverbDampBox.items.clear();
    reverbDampBox.flexDirection = FlexBox::Direction::column;
    reverbDampBox.items.add(FlexItem(minKnobWidth, knoblabelheight, *mReverbDampingLabel).withMargin(0).withFlex(0));
    reverbDampBox.items.add(FlexItem(minKnobWidth, minitemheight, *mReverbDampingSlider).withMargin(0).withFlex(1));

    reverbPreDelayBox.items.clear();
    reverbPreDelayBox.flexDirection = FlexBox::Direction::column;
    reverbPreDelayBox.items.add(FlexItem(minKnobWidth, knoblabelheight, *mReverbPreDelayLabel).withMargin(0).withFlex(0));
    reverbPreDelayBox.items.add(FlexItem(minKnobWidth, minitemheight, *mReverbPreDelaySlider).withMargin(0).withFlex(1));

    
    reverbCheckBox.items.clear();
    reverbCheckBox.flexDirection = FlexBox::Direction::row;
    reverbCheckBox.items.add(FlexItem(5, 5).withMargin(0).withFlex(0));
    reverbCheckBox.items.add(FlexItem(minKnobWidth, minitemheight, *mReverbEnabledButton).withMargin(0).withFlex(0));
    reverbCheckBox.items.add(FlexItem(minKnobWidth, minitemheight, *mReverbTitleLabel).withMargin(0).withFlex(2));
    reverbCheckBox.items.add(FlexItem(minKnobWidth, minitemheight, *mReverbModelChoice).withMargin(0).withFlex(1));
    reverbCheckBox.items.add(FlexItem(5, 5).withMargin(0).withFlex(0));


    
    reverbKnobBox.items.clear();
    reverbKnobBox.flexDirection = FlexBox::Direction::row;
    reverbKnobBox.items.add(FlexItem(5, 5).withMargin(0).withFlex(0));
    reverbKnobBox.items.add(FlexItem(minKnobWidth, minitemheight, reverbPreDelayBox).withMargin(0).withFlex(1));
    reverbKnobBox.items.add(FlexItem(minKnobWidth, minitemheight, reverbLevelBox).withMargin(0).withFlex(1));
    reverbKnobBox.items.add(FlexItem(minKnobWidth, minitemheight, reverbSizeBox).withMargin(0).withFlex(1));
    reverbKnobBox.items.add(FlexItem(minKnobWidth, minitemheight, reverbDampBox).withMargin(0).withFlex(1));
    reverbKnobBox.items.add(FlexItem(5, 5).withMargin(0).withFlex(0));

    reverbBox.items.clear();
    reverbBox.flexDirection = FlexBox::Direction::column;
    reverbBox.items.add(FlexItem(6, 5).withMargin(0).withFlex(0));
    reverbBox.items.add(FlexItem(100, minitemheight, reverbCheckBox).withMargin(0).withFlex(0));
    reverbBox.items.add(FlexItem(6, 5).withMargin(0).withFlex(0));
    reverbBox.items.add(FlexItem(100, knoblabelheight + minitemheight, reverbKnobBox).withMargin(0).withFlex(1));

    
    effectsBox.items.clear();
    effectsBox.flexDirection = FlexBox::Direction::column;
    effectsBox.items.add(FlexItem(minKnobWidth, knoblabelheight + minitemheight + 10, reverbBox).withMargin(0).withFlex(1));
    if (mMainEqView) {   // TW266: whole-mix EQ under the reverb
        effectsBox.items.add(FlexItem(4, 4).withMargin(0).withFlex(0));
        effectsBox.items.add(FlexItem(100, mMainEqView->getMinimumHeaderBounds().getHeight(), *mMainEqView->getHeaderComponent()).withMargin(0).withFlex(0));
        effectsBox.items.add(FlexItem(100, mMainEqView->getMinimumContentBounds().getHeight(), *mMainEqView).withMargin(0).withFlex(0));
    }
    
    
    toolbarBox.items.clear();
    toolbarBox.flexDirection = FlexBox::Direction::row;
    toolbarBox.items.add(FlexItem(7, 6).withMargin(0).withFlex(0));
    toolbarBox.items.add(FlexItem(toolwidth, minitemheight, *mMainMuteButton).withMargin(0).withFlex(0));
    toolbarBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0.1).withMaxWidth(8));
    toolbarBox.items.add(FlexItem(toolwidth, minitemheight, *mMainRecvMuteButton).withMargin(0).withFlex(0));
    toolbarBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0.1).withMaxWidth(8));
    toolbarBox.items.add(FlexItem(toolwidth, minitemheight, *mMainPushToTalkButton).withMargin(0).withFlex(0));
    toolbarBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0.1));
    toolbarBox.items.add(FlexItem(toolwidth, minitemheight, *mMetEnableButton).withMargin(0).withFlex(0).withMaxHeight(minitemheight+2).withAlignSelf(FlexItem::AlignSelf::center));
    toolbarBox.items.add(FlexItem(36, minitemheight, *mMetConfigButton).withMargin(0).withFlex(0).withMaxHeight(minitemheight+2).withAlignSelf(FlexItem::AlignSelf::center));
    toolbarBox.items.add(FlexItem(2, 5).withMargin(0).withFlex(0.1));

   
#if JUCE_IOS || JUCE_ANDROID
#else
    if (processor.getCurrentJoinedGroup().isEmpty() && processor.getNumberRemotePeers() > 1) {
        toolbarBox.items.add(FlexItem(6, 6).withMargin(1).withFlex(0.2));
        toolbarBox.items.add(FlexItem(60, minitemheight, *mPatchbayButton).withMargin(2).withFlex(0.5).withMaxWidth(120));
    }
#endif

    if (mRecordingButton) {

        transportVBox.items.clear();
        transportVBox.flexDirection = FlexBox::Direction::column;

        transportBox.items.clear();
        transportBox.flexDirection = FlexBox::Direction::row;

        transportWaveBox.items.clear();
        transportWaveBox.flexDirection = FlexBox::Direction::row;

        transportWaveBox.items.add(FlexItem(isNarrow ? 11 : 5, 6).withMargin(0).withFlex(0));
        transportWaveBox.items.add(FlexItem(100, minitemheight, *mWaveformThumbnail).withMargin(0).withFlex(1));
        transportWaveBox.items.add(FlexItem(isNarrow ? 17 : 3, 6).withMargin(0).withFlex(0));

        transportBox.items.add(FlexItem(9, 6).withMargin(0).withFlex(0));
        transportBox.items.add(FlexItem(mintoolwidth, minitemheight, *mPlayButton).withMargin(0).withFlex(1).withMaxWidth(toolwidth));
        transportBox.items.add(FlexItem(3, 6).withMargin(0).withFlex(0));
        transportBox.items.add(FlexItem(mintoolwidth, minitemheight, *mSkipBackButton).withMargin(0).withFlex(1).withMaxWidth(toolwidth));
        transportBox.items.add(FlexItem(3, 6).withMargin(0).withFlex(0));
        transportBox.items.add(FlexItem(mintoolwidth, minitemheight, *mLoopButton).withMargin(0).withFlex(1).withMaxWidth(toolwidth));
        transportBox.items.add(FlexItem(3, 6).withMargin(0).withFlex(0));
        transportBox.items.add(FlexItem(40, minitemheight, *mFileMenuButton).withMargin(0).withFlex(0));
        
        if ( ! isNarrow) {
            transportBox.items.add(FlexItem(3, 6, transportWaveBox).withMargin(0).withFlex(1));  

            transportVBox.items.add(FlexItem(3, minitemheight, transportBox).withMargin(0).withFlex(0));              
        }
        else {
            transportBox.items.add(FlexItem(3, 6).withMargin(0).withFlex(0.1));

            transportVBox.items.add(FlexItem(3, minitemheight, transportWaveBox).withMargin(0).withFlex(0));  
            transportVBox.items.add(FlexItem(3, 3).withMargin(0).withFlex(0));
            transportVBox.items.add(FlexItem(3, minitemheight, transportBox).withMargin(0).withFlex(0));  
        }
            
        transportBox.items.add(FlexItem(minKnobWidth, minitemheight, *mPlaybackSlider).withMargin(0).withFlex(0));
        transportBox.items.add(FlexItem(3, 6).withMargin(0).withFlex(0));
        transportBox.items.add(FlexItem(mintoolwidth, minitemheight, *mFileSendAudioButton).withMargin(0).withFlex(1).withMaxWidth(toolwidth));
        transportBox.items.add(FlexItem(3, 6).withMargin(0).withFlex(0));
        transportBox.items.add(FlexItem(mintoolwidth, minitemheight, *mDismissTransportButton).withMargin(0).withFlex(1).withMaxWidth(toolwidth));
#if JUCE_IOS || JUCE_ANDROID
        transportBox.items.add(FlexItem(6, 6).withMargin(1).withFlex(0));
#else
        transportBox.items.add(FlexItem(14, 6).withMargin(1).withFlex(0));        
#endif

        toolbarBox.items.add(FlexItem(toolwidth, minitemheight, *mRecordingButton).withMargin(0).withFlex(0));
        toolbarBox.items.add(FlexItem(2, 6).withMargin(0).withFlex(0.1).withMaxWidth(6));
        toolbarBox.items.add(FlexItem(toolwidth, minitemheight, *mFileBrowseButton).withMargin(0).withFlex(0));
    }

    if (!isNarrow) {
        toolbarBox.items.add(FlexItem(1, 5).withMargin(0).withFlex(0.1));
        toolbarBox.items.add(FlexItem(120, minitemheight, outputMainBox).withMargin(0).withFlex(1).withMaxWidth(390));
        toolbarBox.items.add(FlexItem(6, 6).withMargin(0).withFlex(0));
    }
    else {    
        toolbarBox.items.add(FlexItem(14, 6).withMargin(0).withFlex(0));
    }
    

    
    int minheight = 0;
    
    mainBox.items.clear();
    mainBox.flexDirection = FlexBox::Direction::column;    
    mainBox.items.add(FlexItem(midboxminwidth, midboxminheight, middleBox).withMargin(3).withFlex(0)); minheight += midboxminheight;
    if (mSongBannerShown) {
        // TW317: taller with the note's row - TW322: one steady height (room for 2 lines); in a narrow window the buttons get
        // their own row; never squeezed
        const int bh = mSongBanner->heightFor(mSongBanner->getWidth() > 0 ? mSongBanner->getWidth() : getWidth() - 6);
        mainBox.items.add(FlexItem(120, bh, *mSongBanner).withMargin(3).withFlex(0, 0).withMinHeight((float) bh)); minheight += bh + 6;
    }
    mainBox.items.add(FlexItem(120, 50, *mMainViewport).withMargin(3).withFlex(3)); minheight += 50 + 6;
    mainBox.items.add(FlexItem(10, 2).withFlex(0)); minheight += 2;

    if (!mCurrentAudioFile.isEmpty()) {
        mainBox.items.add(FlexItem(4, 5).withMargin(0).withFlex(0)); minheight += 5;
        if (isNarrow) {
            mainBox.items.add(FlexItem(100, 2*minitemheight + 3, transportVBox).withMargin(2).withFlex(0)); minheight += 2*minitemheight + 3;
        }
        else {
            mainBox.items.add(FlexItem(100, minitemheight, transportVBox).withMargin(2).withFlex(0)); minheight += minitemheight;
        }
        mainBox.items.add(FlexItem(4, 11).withMargin(0).withFlex(0)); minheight += 11;
    }
    
    if (isNarrow) {
        mainBox.items.add(FlexItem(100, minitemheight + 4, outputMainBox).withMargin(0).withFlex(0)); 
        mainBox.items.add(FlexItem(4, 4).withMargin(0).withFlex(0));
        minheight += minitemheight + 8;
    }
    mainBox.items.add(FlexItem(100, minitemheight + 4, toolbarBox).withMargin(0).withFlex(0)); minheight += minitemheight + 10;
    mainBox.items.add(FlexItem(10, 6).withFlex(0));
        

}

void SonobusAudioProcessorEditor::showPopTip(const String & message, int timeoutMs, Component * target, int maxwidth)
{
    if (!popTip) {
        popTip = std::make_unique<BubbleMessageComponent>();
    }
    
    popTip->setAllowedPlacement(BubbleMessageComponent::BubblePlacement::above | BubbleMessageComponent::BubblePlacement::below);
    
    if (target) {
        if (auto * parent = target->findParentComponentOfClass<AudioProcessorEditor>()) {
            parent->addChildComponent (popTip.get());
            parent->toFront(false);
        }
        else {
            addChildComponent(popTip.get());            
        }
    }
    else 
    {
        addChildComponent(popTip.get());
    }
    
    
    AttributedString text(message);
    text.setJustification (Justification::centred);
    text.setColour (findColour (TextButton::textColourOffId));
    text.setFont(Font(12));
    if (target) {
        popTip->showAt(target, text, timeoutMs);
    }
    else {
        juce::Rectangle<int> topbox(getWidth()/2 - maxwidth/2, 0, maxwidth, 2);
        popTip->showAt(topbox, text, timeoutMs);
    }

    popTip->toFront(false);

    //Timer::callAfterDelay(200, [message]() {
    //    AccessibilityHandler::postAnnouncement(message, AccessibilityHandler::AnnouncementPriority::high);
    //});
}


void SonobusAudioProcessorEditor::showFilePopupMenu(Component * source)
{
    Array<GenericItemChooserItem> items;
    items.add(GenericItemChooserItem(TRANS("Trim to New")));
#if JUCE_IOS || JUCE_ANDROID
    items.add(GenericItemChooserItem(TRANS("Share File")));    
#else
    items.add(GenericItemChooserItem(TRANS("Reveal File")));
#endif
    
    Component* dw = this; 
    
    
    juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, source->getScreenBounds());
    
    GenericItemChooser::launchPopupChooser(items, bounds, dw, this, 1000);
}




void SonobusAudioProcessorEditor::genericItemChooserSelected(GenericItemChooser *comp, int index)
{
    int choosertag = comp->getTag();

    if (choosertag == 1000) {
        if (index == 0) {
            // trim to new
            trimCurrentAudioFile(false);
        }
        else if (index == 1) {
#if JUCE_IOS || JUCE_ANDROID
            // share
            Array<URL> urlarray;
            SafePointer<SonobusAudioProcessorEditor> safeThis(this);
            urlarray.add(mCurrentAudioFile);
            mScopedShareBox = ContentSharer::shareFilesScoped(urlarray, [safeThis](bool result, const String& msg){ DBG("url share returned " << (int)result << " : " << msg);
                safeThis->mScopedShareBox = {};
            });
#else
            // reveal
            if (mCurrentAudioFile.getFileName().isNotEmpty()) {
                mCurrentAudioFile.getLocalFile().revealToUser();
                return; // needed in case we are already gone (weird windows issue)
            }
#endif

        }
    }
    
    if (CallOutBox* const cb = comp->findParentComponentOfClass<CallOutBox>()) {
        cb->dismiss();
    }

}


void SonobusAudioProcessorEditor::changeListenerCallback (ChangeBroadcaster* source)
{
    if (source == mWaveformThumbnail.get()) {
        loadAudioFromURL(URL (mWaveformThumbnail->getLastDroppedFile()));
    } else if (source == &(processor.getTransportSource())) {
        updateTransportState();
    }
}

class SonobusAudioProcessorEditor::TrimFileJob : public ThreadPoolJob
{
public:
    TrimFileJob(SonobusAudioProcessorEditor * parent_, const String & file_, double startPos_, double lenSecs_, bool replace_)
    : ThreadPoolJob("TrimFilesJob"), parent(parent_), file(file_), startPos(startPos_), lenSecs(lenSecs_), replaceExisting(replace_) {}
    
    JobStatus runJob ()
    {
        // AppState * app = AppState::getInstance();
        DBG("Starting trim file job");
        
        File sourcefile = File(file);
        File outputfile = sourcefile.getParentDirectory().getNonexistentChildFile(sourcefile.getFileNameWithoutExtension() + "-trim", sourcefile.getFileExtension());
        std::unique_ptr<AudioFormatReader> reader;
        reader.reset(parent->processor.getFormatManager().createReaderFor (sourcefile));
        
        bool success = false;
        
        if (reader != nullptr) {
            
            String pathname = outputfile.getFullPathName();

            std::unique_ptr<AudioFormat> audioFormat;
            int qualindex = 0;

            if (outputfile.getFileExtension().toLowerCase() == ".wav") {
                audioFormat = std::make_unique<WavAudioFormat>();
            }
            else if (outputfile.getFileExtension().toLowerCase() == ".ogg") {
                audioFormat = std::make_unique<OggVorbisAudioFormat>();
                qualindex = 8; // 256k
            }
            else {
                // default to flac
                audioFormat = std::make_unique<FlacAudioFormat>();
                if (outputfile.getFileExtension().toLowerCase() != ".flac") {
                    // force name to end in flac
                    outputfile = outputfile.getParentDirectory().getNonexistentChildFile(outputfile.getFileNameWithoutExtension(), ".flac");
                }
            }

            std::unique_ptr<FileOutputStream> fos (outputfile.createOutputStream());
            
            if (fos != nullptr) {
                // Now create a writer object that writes to our output stream...

                std::unique_ptr<AudioFormatWriter> writer;
                writer.reset(audioFormat->createWriterFor (fos.get(), reader->sampleRate, reader->numChannels, 16, {}, qualindex));
                
                if (writer != nullptr)
                {
                    fos.release(); // (passes responsibility for deleting the stream to the writer object that is now using it)
                    
                    writer->writeFromAudioReader(*reader, startPos * writer->getSampleRate(), lenSecs * writer->getSampleRate());
                
                    writer->flush();
                    success = true;
                }
                
                DBG("Finished trimming file JOB to: " << pathname);
            }
        }
        else {
            DBG("Error trimming file JOB to: " << file);
        }
        
        if (success && replaceExisting) {
            outputfile.moveFileTo(sourcefile);
            DBG("Moved " << outputfile.getFullPathName() << " to " << sourcefile.getFullPathName());
            
            // remove any meta file
            File metafname = sourcefile.getParentDirectory().getChildFile("." + sourcefile.getFileName() + ".json");
            metafname.deleteFile();
            
        }

        if (success) {
            parent->trimFinished(replaceExisting ? sourcefile.getFullPathName() : outputfile.getFullPathName());
        }
        
        
        return ThreadPoolJob::jobHasFinished;
    }
    
    SonobusAudioProcessorEditor * parent;
    String file;
    
    double startPos;
    double lenSecs;
    bool replaceExisting;
};

void SonobusAudioProcessorEditor::trimFinished(const String & trimmedFile)
{
    // load it up!
    mCurrentAudioFile = URL(File(trimmedFile));
    mReloadFile  = true;
    //mTrimDone = true;
    triggerAsyncUpdate();

}

void SonobusAudioProcessorEditor::trimCurrentAudioFile(bool replaceExisting)
{
    if (mCurrentAudioFile.getFileName().isNotEmpty()) {
        String selfile = mCurrentAudioFile.getLocalFile().getFullPathName();
        double startpos, looplen;
        mWaveformThumbnail->getLoopRangeSec(startpos, looplen);
        if (looplen < processor.getTransportSource().getLengthInSeconds()) {
            trimAudioFile(selfile, startpos, looplen, replaceExisting);
        }
    }

}

void SonobusAudioProcessorEditor::trimAudioFile(const String & fname, double startPos, double lenSecs, bool replaceExisting)
{

    mWorkPool->addJob(new TrimFileJob(this, fname, startPos, lenSecs, replaceExisting), true);

}


bool SonobusAudioProcessorEditor::setupLocalisation(const String & overrideLang)
{
    String displang = SystemStats::getDisplayLanguage();
    String lang = SystemStats::getDisplayLanguage();

    String origslang = lang.initialSectionNotContaining("_").initialSectionNotContaining("-").toLowerCase();

    // currently ignore the system default language if it's one of our
    // non-vetted translations
    if (origslang == "nl"
        || origslang == "ja") {
        // force default to english
        displang = lang = "en-us";
    }

    if (overrideLang.isNotEmpty()) {
        displang = lang = overrideLang;
    }

    LocalisedStrings::setCurrentMappings(nullptr);

    bool retval = false;

    int retbytes = 0;
    int retfbytes = 0;
    String region = SystemStats::getUserRegion();

    String sflang = lang.initialSectionNotContaining("_").toLowerCase().replace("-", "");
    String slang = lang.initialSectionNotContaining("_").initialSectionNotContaining("-").toLowerCase();

    String resname = String("localized_") + slang + String("_txt");
    String resfname = String("localized_") + sflang + String("_txt");
    String resfullfilename = String("localized_") + lang.toLowerCase() + String(".txt");
    String resfilename = String("localized_") + slang + String(".txt");

    const char * rawdata = BinaryData::getNamedResource(resname.toRawUTF8(), retbytes);
    const char * rawdataf = BinaryData::getNamedResource(resfname.toRawUTF8(), retfbytes);

    File   userfilename;
    if (JUCEApplication::isStandaloneApp() && mSettingsFolder.getFullPathName().isNotEmpty()) {
        userfilename = mSettingsFolder.getChildFile(resfullfilename);
        if (!userfilename.existsAsFile()) {
            userfilename = mSettingsFolder.getChildFile(resfilename);
        }
    }


    if (userfilename.existsAsFile()) {
        DBG("Found user localization file for language: " << lang << "  region: " << region << " displang: " <<  displang <<  "  - resname: " << resfname);
        LocalisedStrings * lstrings = new LocalisedStrings(userfilename.loadFileAsString(), true);

        LocalisedStrings::setCurrentMappings(lstrings);
        retval = true;
    }
    else if (rawdataf) {
        DBG("Found fulldisp localization for language: " << lang << "  region: " << region << " displang: " <<  displang <<  "  - resname: " << resfname);
        LocalisedStrings * lstrings = new LocalisedStrings(String::createStringFromData(rawdataf, retfbytes), true);

        LocalisedStrings::setCurrentMappings(lstrings);
        retval = true;
    }
    else if (rawdata) {
        DBG("Found localization for language: " << lang << "  region: " << region << " displang: " <<  displang <<  "  - resname: " << resname);
        LocalisedStrings * lstrings = new LocalisedStrings(String::createStringFromData(rawdata, retbytes), true);

        LocalisedStrings::setCurrentMappings(lstrings);
        retval = true;
    }
    else if (lang.startsWith("en")) {
        // special case, since untranslated is english
        retval = true;
    }
    else {
        DBG("Couldn't find mapping for lang: " << lang << "  region: " << region << " displang: " <<  displang <<  "  - resname: " << resname);
        retval = false;
    }

#ifdef JUCE_ANDROID
   // Font::setFallbackFontName("Droid Sans Fallback");
#endif

    if (retval) {
        mActiveLanguageCode = displang.toStdString();
    } else {
        mActiveLanguageCode = "en-us"; // indicates we are using english
    }

    DBG("Setup localization: active lang code: " << mActiveLanguageCode);
    
    return retval;
}


#pragma mark - ApplicationCommandTarget

enum
{
    MenuFileIndex = 0,
    MenuConnectIndex,
    MenuGroupIndex,
    MenuTransportIndex,
    MenuViewIndex,
    MenuHelpIndex
};


void SonobusAudioProcessorEditor::getCommandInfo (CommandID cmdID, ApplicationCommandInfo& info) {
    bool useKeybindings = !processor.getDisableKeyboardShortcuts();
    String name;

    switch (cmdID) {
        case SonobusCommands::MuteAllInput:
            info.setInfo (TRANS("Mute All Input"),
                          TRANS("Toggle Mute all input"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('m', ModifierKeys::noModifiers);
                info.addDefaultKeypress('m', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::MuteAllPeers:
            info.setInfo (TRANS("Mute All Users"),
                          TRANS("Toggle Mute all users"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('u', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::TogglePlayPause:
            info.setInfo (TRANS("Play/Pause"),
                          TRANS("Toggle file playback"),
                          TRANS("Popup"), 0);
            info.setActive(mCurrentAudioFile.getFileName().isNotEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress (' ', ModifierKeys::noModifiers);
                info.addDefaultKeypress ('p', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::ToggleLoop:
            info.setInfo (TRANS("Loop"),
                          TRANS("Toggle file looping"),
                          TRANS("Popup"), 0);
            info.setActive(mCurrentAudioFile.getFileName().isNotEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('l', ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::SkipBack:
            info.setInfo (TRANS("Return To Start"),
                          TRANS("Return to start of file"),
                          TRANS("Popup"), 0);
            info.setActive(mCurrentAudioFile.getFileName().isNotEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('0', ModifierKeys::noModifiers);
                info.addDefaultKeypress ('0', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::TrimSelectionToNewFile:
            info.setInfo (TRANS("Trim to New"),
                          TRANS("Trim file from selection to new file"),
                          TRANS("Popup"), 0);
            info.setActive(mCurrentAudioFile.getFileName().isNotEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('t', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::CloseFile:
            info.setInfo (TRANS("Close Audio File"),
                          TRANS("Close audio file"),
                          TRANS("Popup"), 0);
            info.setActive(mCurrentAudioFile.getFileName().isNotEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('w', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::OpenFile:
            info.setInfo (TRANS("Open Audio File..."),
                          TRANS("Open Audio file"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('o', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::ShareFile:
            info.setInfo (TRANS("Share Audio File"),
                          TRANS("Share audio file"),
                          TRANS("Popup"), 0);
            info.setActive(mCurrentAudioFile.getFileName().isNotEmpty());
            break;
        case SonobusCommands::RevealFile:
            info.setInfo (TRANS("Reveal Audio File"),
                          TRANS("Reveal audio file"),
                          TRANS("Popup"), 0);
            info.setActive(mCurrentAudioFile.getFileName().isNotEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('e', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::LoadSetupFile:
            info.setInfo (TRANS("Load Setup..."),
                          TRANS("Load Setup file"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('l', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::SaveSetupFile:
            info.setInfo (TRANS("Save Setup..."),
                          TRANS("Save Setup file"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('s', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::ChatToggle:
            info.setInfo (TRANS("Show/Hide Chat"),
                          TRANS("Show or hide chat area"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('y', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::SoundboardToggle:
            info.setInfo (TRANS("Show/Hide Soundboard"),
                          TRANS("Show or hide soundboard panel"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('g', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::StopAllSoundboardPlayback:
            info.setInfo (TRANS("Stop All Soundboard Playback"),
                          TRANS("Stop All Soundboard Playback"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('k', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::ToggleAllMonitorDelay:
            info.setInfo (TRANS("Enable/Disable Monitor Delay"),
                          TRANS("Enable/Disable Monitor Delay"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('b', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::Connect:
            info.setInfo (TRANS("Connect"),
                          TRANS("Connect"),
                          TRANS("Popup"), 0);
            info.setActive(!currConnected || currGroup.isEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('n', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::Disconnect:
            info.setInfo (TRANS("Disconnect"),
                          TRANS("Disconnect"),
                          TRANS("Popup"), 0);
            info.setActive(currConnected && currGroup.isNotEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('d', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::ShowOptions:
            info.setInfo (TRANS("Show Options"),
                          TRANS("Show Options"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress (',', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::RecordToggle:
            info.setInfo (TRANS("Record"),
                          TRANS("Toggle Record"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress ('r', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::CheckForNewVersion:
            info.setInfo (TRANS("Check For New Version"),
                          TRANS("Check for New Version"),
                          TRANS("Popup"), 0);
            info.setActive(true);
            break;
        case SonobusCommands::ToggleFullInfoView:
            info.setInfo(TRANS("Toggle Full Info View"),
                TRANS("Toggle Full Info View"),
                TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress('i', ModifierKeys::commandModifier);
            }
            break;
        case SonobusCommands::ShowFileMenu:
            info.setInfo(TRANS("Show File Menu"),
                TRANS("Show File Menu"),
                TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress('f', ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::ShowConnectMenu:
            info.setInfo(TRANS("Show Connect Menu"),
                TRANS("Show Connect Menu"),
                TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress('c', ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::ShowGroupMenu:
            info.setInfo(TRANS("Show Group Menu"),
                TRANS("Show Group Menu"),
                TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress('g', ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::ShowViewMenu:
            info.setInfo(TRANS("Show View Menu"),
                TRANS("Show View Menu"),
                TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress('v', ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::ShowTransportMenu:
            info.setInfo(TRANS("Show Transport Menu"),
                TRANS("Show Transport Menu"),
                TRANS("Popup"), 0);
            info.setActive(true);
            if (useKeybindings) {
                info.addDefaultKeypress('t', ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::CopyGroupLink:
#if JUCE_IOS || JUCE_ANDROID
            name = TRANS("Share Group Link");
#else
            name = TRANS("Copy Group Link");
#endif

            info.setInfo (name, name,
                          TRANS("Popup"), 0);
            info.setActive(currConnected && !currGroup.isEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('c', ModifierKeys::commandModifier | ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::GroupLatencyMatch:
            info.setInfo (TRANS("Group Latency Match..."),
                          TRANS("Group Latency Match..."),
                          TRANS("Popup"), 0);
            info.setActive(currConnected && !currGroup.isEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('l', ModifierKeys::commandModifier | ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::VDONinjaVideoLink:
            info.setInfo (TRANS("VDO.Ninja Video Link..."),
                          TRANS("VDO.Ninja Video Link..."),
                          TRANS("Popup"), 0);
            info.setActive(currConnected && !currGroup.isEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('v', ModifierKeys::commandModifier | ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::SuggestNewGroup:
            info.setInfo (TRANS("Suggest New Group..."),
                          TRANS("Suggest New Group..."),
                          TRANS("Popup"), 0);
            info.setActive(currConnected && !currGroup.isEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('s', ModifierKeys::commandModifier | ModifierKeys::altModifier);
            }
            break;
        case SonobusCommands::ResetAllJitterBuffers:
            info.setInfo (TRANS("Reset All Jitter Buffers"),
                          TRANS("Reset All Jitter Buffers"),
                          TRANS("Popup"), 0);
            info.setActive(currConnected && !currGroup.isEmpty());
            if (useKeybindings) {
                info.addDefaultKeypress ('j', ModifierKeys::commandModifier);
            }
            break;

    }
}

void SonobusAudioProcessorEditor::getAllCommands (Array<CommandID>& cmds) {
    cmds.add(SonobusCommands::MuteAllInput);
    cmds.add(SonobusCommands::MuteAllPeers);
    cmds.add(SonobusCommands::TogglePlayPause);
    cmds.add(SonobusCommands::ToggleLoop);
    cmds.add(SonobusCommands::TrimSelectionToNewFile);
    cmds.add(SonobusCommands::CloseFile);
    cmds.add(SonobusCommands::ShareFile);
    cmds.add(SonobusCommands::RevealFile);
    cmds.add(SonobusCommands::Connect);
    cmds.add(SonobusCommands::Disconnect);
    cmds.add(SonobusCommands::ShowOptions);
    cmds.add(SonobusCommands::OpenFile);
    cmds.add(SonobusCommands::RecordToggle);
    cmds.add(SonobusCommands::CheckForNewVersion);
    cmds.add(SonobusCommands::LoadSetupFile);
    cmds.add(SonobusCommands::SaveSetupFile);
    cmds.add(SonobusCommands::ChatToggle);
    cmds.add(SonobusCommands::SoundboardToggle);
    cmds.add(SonobusCommands::SkipBack);
    cmds.add(SonobusCommands::ShowFileMenu);
    cmds.add(SonobusCommands::ShowTransportMenu);
    cmds.add(SonobusCommands::ShowViewMenu);
    cmds.add(SonobusCommands::ShowGroupMenu);
    cmds.add(SonobusCommands::ShowConnectMenu);
    cmds.add(SonobusCommands::ToggleFullInfoView);
    cmds.add(SonobusCommands::StopAllSoundboardPlayback);
    cmds.add(SonobusCommands::ToggleAllMonitorDelay);
    cmds.add(SonobusCommands::CopyGroupLink);
    cmds.add(SonobusCommands::GroupLatencyMatch);
    cmds.add(SonobusCommands::VDONinjaVideoLink);
    cmds.add(SonobusCommands::SuggestNewGroup);
    cmds.add(SonobusCommands::ResetAllJitterBuffers);

}

bool SonobusAudioProcessorEditor::perform (const InvocationInfo& info) {
    bool ret = true;
    
    switch (info.commandID) {
        case SonobusCommands::MuteAllInput:
            DBG("got mute toggle!");
            mMainMuteButton->setToggleState(!mMainMuteButton->getToggleState(), sendNotification);
            break;
        case SonobusCommands::MuteAllPeers:
            DBG("got mute peers toggle!");
            mMainRecvMuteButton->setToggleState(!mMainRecvMuteButton->getToggleState(), sendNotification);
            break;
        case SonobusCommands::TogglePlayPause:
            DBG("got play pause!");
            if (mPlayButton->isVisible()) {
                mPlayButton->setToggleState(!mPlayButton->getToggleState(), sendNotification);
            }
            break;
        case SonobusCommands::StopAllSoundboardPlayback:
            if (mSoundboardView) {
                mSoundboardView->stopAllSamples();
            }
            break;
        case SonobusCommands::ToggleAllMonitorDelay:
            if (getInputChannelGroupsView()) {
                getInputChannelGroupsView()->toggleAllMonitorDelay();
            }
            break;
        case SonobusCommands::ToggleFullInfoView:

            buttonClicked(processor.getPeerDisplayMode() == SonobusAudioProcessor::PeerDisplayModeMinimal ?
                          mPeerLayoutFullButton.get() : mPeerLayoutMinimalButton.get());
            break;
        case SonobusCommands::SkipBack:
            buttonClicked(mSkipBackButton.get());
            break;
        case SonobusCommands::ShowFileMenu:
            if (mMenuBar) {
                mMenuBar->showMenu(MenuFileIndex);
            }
            break;
        case SonobusCommands::ShowTransportMenu:
            if (mMenuBar) {
                mMenuBar->showMenu(MenuTransportIndex);
            }
            break;
        case SonobusCommands::ShowConnectMenu:
            if (mMenuBar) {
                mMenuBar->showMenu(MenuConnectIndex);
            }
            break;
        case SonobusCommands::ShowGroupMenu:
            if (mMenuBar) {
                mMenuBar->showMenu(MenuGroupIndex);
            }
            break;
        case SonobusCommands::ShowViewMenu:
            if (mMenuBar) {
                mMenuBar->showMenu(MenuViewIndex);
            }
            break;
        case SonobusCommands::ToggleLoop:
            DBG("got loop toggle!");
            if (mLoopButton->isVisible()) {
                mLoopButton->setToggleState(!mLoopButton->getToggleState(), sendNotification);
            }
            break;
        case SonobusCommands::TrimSelectionToNewFile:
            DBG("Got trim!");
            trimCurrentAudioFile(false);
            break;
        case SonobusCommands::CloseFile:
            DBG("got close file!");
            if (mDismissTransportButton->isVisible()) {
                buttonClicked(mDismissTransportButton.get());
            }

            break;
        case SonobusCommands::ShareFile:
            DBG("got share file!");

            break;
        case SonobusCommands::RevealFile:
            DBG("got reveal file!");
            if (mCurrentAudioFile.getFileName().isNotEmpty()) {
                mCurrentAudioFile.getLocalFile().revealToUser();
            }
            else {
                if (mCurrOpenDir.getFullPathName().isEmpty()) {
                    mCurrOpenDir = processor.getDefaultRecordingDirectory().getLocalFile();
                }
                mCurrOpenDir.revealToUser();
            }
            break;
        case SonobusCommands::OpenFile:
            DBG("got open file!");
            openFileBrowser();

            break;
        case SonobusCommands::LoadSetupFile:
            DBG("got load setup file!");
            showLoadSettingsPreset();

            break;
        case SonobusCommands::ChatToggle:
            showChatPanel(!mChatView->isVisible());
            resized();
            break;
        case SonobusCommands::SoundboardToggle:
            showSoundboardPanel(!mSoundboardView->isVisible());
            resized();
            break;
        case SonobusCommands::SaveSetupFile:
            DBG("got save setup file!");
            showSaveSettingsPreset();

            break;
        case SonobusCommands::Connect:
            DBG("got connect!");
            if (!currConnected || currGroup.isEmpty()) {
                buttonClicked(mConnectButton.get());
            }
            break;
        case SonobusCommands::Disconnect:
            DBG("got disconnect!");
            
            if (currConnected && currGroup.isNotEmpty()) {
                buttonClicked(mConnectButton.get());
            }

            break;
        case SonobusCommands::ShowOptions:
            DBG("got show options!");
            buttonClicked(mSettingsButton.get());

            break;
        case SonobusCommands::RecordToggle:
            DBG("got record toggle!");
            buttonClicked(mRecordingButton.get());

            break;
        case SonobusCommands::CheckForNewVersion:   
            LatestVersionCheckerAndUpdater::getInstance()->checkForNewVersion (true); 
            break;

        case SonobusCommands::CopyGroupLink:
            copyGroupLink();
            break;
        case SonobusCommands::GroupLatencyMatch:
            showLatencyMatchView(true);
            break;
        case SonobusCommands::VDONinjaVideoLink:
            showVDONinjaView(true, mVideoButton->isShowing());
            break;
        case SonobusCommands::SuggestNewGroup:
            showSuggestGroupView(true);
            break;
        case SonobusCommands::ResetAllJitterBuffers:
            resetJitterBufferForAll();
            break;

        default:
            ret = false;
    }
    
    return ret;
}

void SonobusAudioProcessorEditor::populateRecentSetupsMenu(PopupMenu & popup)
{
    popup.clear();

    auto callback = [this](File file) {
        this->loadSettingsFromFile(file);
    };

    if (getRecentSetupFiles && getRecentSetupFiles()) {
        auto recents = getRecentSetupFiles();

        // load the recents in reverse order

        for (int i=recents->size()-1; i >= 0; --i) {
            const auto & fname = recents->getReference(i);
            File file(fname);
            if (file.existsAsFile()) {
                popup.addItem( file.getFileNameWithoutExtension() , [file, callback]() { callback(file); });
            }
            else {
                // remove it! (we can do this because we are traversing it from the end)
                recents->remove(i);
            }
        }

    }

}



#pragma MenuBarModel



StringArray SonobusAudioProcessorEditor::SonobusMenuBarModel::getMenuBarNames()
{
    return StringArray(TRANS("File"),
                       TRANS("Connect"),
                       TRANS("Group"),
                       TRANS("Transport"),
                       TRANS("View")
                       );
    //TRANS("Help"));
}

PopupMenu SonobusAudioProcessorEditor::SonobusMenuBarModel::getMenuForIndex (int topLevelMenuIndex, const String& /*menuName*/)
{
    PopupMenu retval;
    PopupMenu recents;

    switch (topLevelMenuIndex) {
        case MenuFileIndex:
            retval.addCommandItem (&parent.commandManager, SonobusCommands::OpenFile);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::CloseFile);
#if JUCE_IOS || JUCE_ANDROID
            retval.addCommandItem (&parent.commandManager, SonobusCommands::ShareFile);
#else
            retval.addCommandItem (&parent.commandManager, SonobusCommands::RevealFile);            
#endif
            retval.addSeparator();
            retval.addCommandItem (&parent.commandManager, SonobusCommands::TrimSelectionToNewFile);

            retval.addSeparator();
            retval.addCommandItem (&parent.commandManager, SonobusCommands::LoadSetupFile);
            parent.populateRecentSetupsMenu(recents);
            retval.addSubMenu(TRANS("Load Recent Setup"), recents, recents.getNumItems() > 0);
            retval.addSeparator();
            retval.addCommandItem (&parent.commandManager, SonobusCommands::SaveSetupFile);

            retval.addSeparator();
            retval.addCommandItem (&parent.commandManager, SonobusCommands::CheckForNewVersion);

#if (JUCE_WINDOWS || JUCE_LINUX)
            retval.addCommandItem (&parent.commandManager, SonobusCommands::ShowOptions);
            retval.addSeparator();
            retval.addCommandItem (&parent.commandManager, StandardApplicationCommandIDs::quit);
#endif
            break;
        case MenuConnectIndex:
            retval.addCommandItem (&parent.commandManager, SonobusCommands::Connect);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::Disconnect);
            retval.addSeparator();
            retval.addCommandItem (&parent.commandManager, SonobusCommands::MuteAllInput);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::MuteAllPeers);
            retval.addSeparator();
            retval.addCommandItem (&parent.commandManager, SonobusCommands::ToggleAllMonitorDelay);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::ResetAllJitterBuffers);
            break;
        case MenuGroupIndex:
            retval.addCommandItem (&parent.commandManager, SonobusCommands::CopyGroupLink);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::GroupLatencyMatch);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::VDONinjaVideoLink);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::SuggestNewGroup);
            break;
        case MenuTransportIndex:
            retval.addCommandItem (&parent.commandManager, SonobusCommands::TogglePlayPause);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::SkipBack);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::ToggleLoop);
            retval.addSeparator();
            retval.addCommandItem (&parent.commandManager, SonobusCommands::RecordToggle);
            retval.addSeparator();
            retval.addCommandItem (&parent.commandManager, SonobusCommands::StopAllSoundboardPlayback);
            break;
        case MenuViewIndex:
            retval.addCommandItem (&parent.commandManager, SonobusCommands::ChatToggle);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::SoundboardToggle);
            retval.addCommandItem (&parent.commandManager, SonobusCommands::ToggleFullInfoView);
            break;

        case MenuHelpIndex:
            break;
    }
    
    return retval;
}

void SonobusAudioProcessorEditor::SonobusMenuBarModel::menuItemSelected (int menuItemID, int topLevelMenuIndex)
{
#if JUCE_MAC
    if (topLevelMenuIndex == -1) {
        switch (menuItemID) {
            case 1:
                // about
                break;
            case 2:
                parent.commandManager.invokeDirectly(SonobusCommands::ShowOptions, true);
                break;
        }
    }
#endif
}


bool SonobusAudioProcessorEditor::twTestRequestsShown() const { return mSongRequestBox && mSongRequestBox->isVisible(); }   // TW253
void SonobusAudioProcessorEditor::twTestChatRequest() { if (mChatView) mChatView->twTestRequestClick(); }   // TW253
void SonobusAudioProcessorEditor::twTestRequestTo (bool onlyLeader) { if (mChatView) mChatView->twTestRequestTo(onlyLeader); std::cout << "REQUESTS go to: " << (onlyLeader ? "only the chart leader" : "everyone") << std::endl; }   // TW253
void SonobusAudioProcessorEditor::twTestComingsHeight (int h) { if (mChatView) { mChatView->twTestComingsHeight(h); std::cout << "COMINGS box is " << mChatView->twComingsHeight() << " tall" << std::endl; } }   // TW254
