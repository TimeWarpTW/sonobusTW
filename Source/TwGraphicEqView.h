// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// TW266: the whole-mix EQ in the Main Effects (FX) panel: a Level slider and 10 band sliders (fader caps),
// a power button and a preset menu (built-in presets, your own, "Save as preset...").

#pragma once

#include "EffectsBaseView.h"
#include "TwGraphicEq.h"

class TwGraphicEqView : public EffectsBaseView, public Button::Listener, public EffectsBaseView::HeaderListener
{
public:
    explicit TwGraphicEqView (SonobusAudioProcessor & p) : proc(p), faders(*this)
    {
        titleLabel.setText(TRANS("Room EQ"), dontSendNotification);   // TW278 (was "EQ (whole mix)")
        titleLabel.setTooltip(TRANS("When on, it changes the sound coming in to you (everyone you hear, and yourself if you monitor). It doesn't change the sound going out to others, and it isn't recorded."));
        titleLabel.setAccessible(false);
        enableButton.setTitle(TRANS("Room EQ"));
        enableButton.setTooltip(TRANS("Turns the Room EQ on or off (only for what you hear coming in)"));
        enableButton.addListener(this);
        dragButton.setVisible(false);

        presetButton.setTitle(TRANS("EQ preset"));
        presetButton.setTooltip(TRANS("Choose a preset, or save your own"));
        presetButton.setLookAndFeel(&smallLNF);
        presetButton.addListener(this);
        headerComponent.addAndMakeVisible(presetButton);

        // fold / unfold: click the bar (not the power button or preset menu)
        titleLabel.setInterceptsMouseClicks(false, false);
        foldArrow.setInterceptsMouseClicks(false, false);
        foldArrow.setJustificationType(Justification::centred);
        foldArrow.setFont(Font(16.0f));
        foldArrow.setColour(Label::textColourId, Colour(0xffa9c8e8));
        foldArrow.setAccessible(false);
        headerComponent.addAndMakeVisible(foldArrow);
        headerComponent.setMouseCursor(MouseCursor::PointingHandCursor);
        addHeaderListener(this);
        updateFoldArrow();

        auto & hb = headerComponent.headerBox;
        hb.items.clear();
        hb.flexDirection = FlexBox::Direction::row;
        hb.items.add(FlexItem(40, 28, enableButton).withMargin(0).withFlex(0));
        hb.items.add(FlexItem(4, 4).withFlex(0));
        hb.items.add(FlexItem(100, 28, titleLabel).withMargin(0).withFlex(1));
        hb.items.add(FlexItem(150, 26, presetButton).withMargin(1).withFlex(0).withAlignSelf(FlexItem::AlignSelf::center));
        hb.items.add(FlexItem(4, 4).withFlex(0));
        hb.items.add(FlexItem(22, 28, foldArrow).withMargin(0).withFlex(0));
        hb.items.add(FlexItem(4, 4).withFlex(0));

        addAndMakeVisible(faders);
        // TW278: what it changes, above the sliders
        noteLabel.setText(TRANS("When on, it changes the sound coming in to you (everyone you hear, and yourself if you monitor). It doesn't change the sound going out to others."), dontSendNotification);
        noteLabel.setFont(Font(12.5f));
        noteLabel.setJustificationType(Justification::topLeft);
        noteLabel.setMinimumHorizontalScale(1.0f);
        noteLabel.setColour(Label::textColourId, Colour(0xffe8a33d));
        noteLabel.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(noteLabel);
        minHeaderBounds.setSize(Faders::totalWidth, 36);
        minBounds.setSize(Faders::totalWidth, Faders::totalHeight + 8 + noteHeight);

        reload();
    }
    ~TwGraphicEqView() override { presetButton.setLookAndFeel(nullptr); }

    void reload()   // from the saved settings
    {
        params = proc.getMainEqParams();
        enableButton.setToggleState(params.enabled, dontSendNotification);
        updatePresetButton();
        faders.repaint();
        headerComponent.repaint();
    }

    std::function<void()> onChange;   // (the FX button lights up)
    std::function<void()> onFold;     // the sliders were shown or hidden (the FX panel resizes)

    bool isExpanded() const { return expanded; }
    void setExpanded (bool yes)
    {
        if (expanded == yes) return;
        expanded = yes;
        updateFoldArrow();
        std::cout << "MAINEQ sliders " << (yes ? "shown" : "hidden") << std::endl;
        if (onFold) onFold();
    }
    void effectsHeaderClicked (EffectsBaseView *) override { setExpanded(!expanded); }

    void resized() override { auto r = getLocalBounds().reduced(4, 4); noteLabel.setBounds(r.removeFromTop(noteHeight).withTrimmedLeft(4)); faders.setBounds(r); }

    void buttonClicked (Button * b) override
    {
        if (b == &enableButton) {
            params.enabled = enableButton.getToggleState();
            send();
            headerComponent.repaint();
            faders.repaint();
        }
        else if (b == &presetButton) showPresetMenu();
    }

    // test copies
    void twTestSet (const TwEq::Params & p) { params = p; enableButton.setToggleState(p.enabled, dontSendNotification); updatePresetButton(); send(); faders.repaint(); headerComponent.repaint(); }
    void twTestPreset (const String & name) { pickPreset(name); }
    void twTestSavePreset (const String & name) { proc.saveMainEqPreset(name, params); params.preset = name; updatePresetButton(); send(); }
    const TwEq::Params & twParams() const { return params; }

private:
    void send()
    {
        proc.setMainEqParams(params);
        std::cout << "MAINEQ " << (params.enabled ? "on" : "off") << ", preset \"" << params.preset << "\", level " << params.level << " dB, bands";
        for (int i = 0; i < TwEq::numBands; ++i) std::cout << " " << params.gains[i];
        std::cout << std::endl;
        if (onChange) onChange();
    }

    void updateFoldArrow() { foldArrow.setText(String::charToString(juce_wchar(expanded ? 0x25BE : 0x25B8)), dontSendNotification); }

    void updatePresetButton()
    {
        presetButton.setButtonText((params.preset.isEmpty() ? TRANS("Custom") : params.preset) + "  " + String::charToString(juce_wchar(0x25BE)));
    }

    void pickPreset (const String & name)
    {
        for (auto & pr : TwEq::builtInPresets()) {
            if (name == pr.name) {
                params.level = pr.level;
                for (int i = 0; i < TwEq::numBands; ++i) params.gains[i] = pr.g[i];
                params.preset = name;
                updatePresetButton(); send(); faders.repaint();
                return;
            }
        }
        if (proc.getMainEqPreset(name, params)) { updatePresetButton(); send(); faders.repaint(); }
    }

    void showPresetMenu()
    {
        PopupMenu m;
        StringArray names;
        for (auto & pr : TwEq::builtInPresets()) { names.add(pr.name); m.addItem(names.size(), pr.name, true, params.preset == pr.name); }
        const auto mine = proc.getMainEqPresetNames();
        if (!mine.isEmpty()) {
            m.addSeparator();
            m.addSectionHeader(TRANS("Your presets"));
            for (auto & n : mine) { names.add(n); m.addItem(names.size(), n, true, params.preset == n); }
        }
        m.addSeparator();
        m.addItem(1000, TRANS("Save as preset..."));
        if (!mine.isEmpty()) {
            PopupMenu del;
            for (int i = 0; i < mine.size(); ++i) del.addItem(2000 + i, mine[i]);
            m.addSubMenu(TRANS("Delete a preset"), del);
        }
        Component::SafePointer<TwGraphicEqView> safeThis(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&presetButton), [safeThis, names, mine] (int r) {
            if (!safeThis || r == 0) return;
            if (r == 1000) safeThis->askPresetName();
            else if (r >= 2000) {
                const String n = mine[r - 2000];
                safeThis->proc.deleteMainEqPreset(n);
                if (safeThis->params.preset == n) { safeThis->params.preset = {}; safeThis->updatePresetButton(); safeThis->send(); }
            }
            else safeThis->pickPreset(names[r - 1]);
        });
    }

    void askPresetName()
    {
        auto * w = new AlertWindow(TRANS("Save EQ preset"), TRANS("Name for these EQ settings:"), MessageBoxIconType::NoIcon, this);
        w->addTextEditor("name", params.preset.isNotEmpty() && !isBuiltIn(params.preset) ? params.preset : String(), {});
        w->addButton(TRANS("Save"), 1, KeyPress(KeyPress::returnKey));
        w->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));
        Component::SafePointer<TwGraphicEqView> safeThis(this);
        w->enterModalState(true, ModalCallbackFunction::create([safeThis, w] (int r) {
            const String n = w->getTextEditorContents("name").trim().substring(0, 40);
            if (!safeThis || r != 1 || n.isEmpty()) return;
            if (safeThis->isBuiltIn(n)) { AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, TRANS("Save EQ preset"), TRANS("That name is already one of the presets that come with SonobusTW. Please pick another name.")); return; }
            safeThis->twTestSavePreset(n);
        }), true);
    }

    static bool isBuiltIn (const String & n) { for (auto & pr : TwEq::builtInPresets()) if (n == pr.name) return true; return false; }

    // ------------------------------------------------------------------ the sliders
    class Faders : public Component, public SettableTooltipClient
    {
    public:
        static constexpr int faderW = 38, levelGap = 16, scaleW = 30, trackTop = 16, trackH = 150, capH = 12, capW = 24, labelH = 16;
        static constexpr int totalWidth = faderW + levelGap + scaleW + TwEq::numBands * faderW + 6;
        static constexpr int totalHeight = trackTop + trackH + labelH + 2;

        explicit Faders (TwGraphicEqView & o) : owner(o) { setTooltip(TRANS("Drag a slider up or down (double-click: back to 0)")); }

        int faderX (int idx) const   // idx 0 = Level, 1..10 = bands
        {
            const int x0 = (getWidth() - totalWidth) / 2;
            return idx == 0 ? x0 : x0 + faderW + levelGap + scaleW + (idx - 1) * faderW;
        }
        float valueOf (int idx) const { return idx == 0 ? owner.params.level : owner.params.gains[idx - 1]; }
        void setValue (int idx, float v)
        {
            v = jlimit(-TwEq::maxDb, TwEq::maxDb, (float) std::round(v));
            if (valueOf(idx) == v) return;
            if (idx == 0) owner.params.level = v; else owner.params.gains[idx - 1] = v;
            owner.params.preset = {};
            owner.updatePresetButton();
            owner.send();
            repaint();
        }
        float yFor (float db) const { return trackTop + (0.5f - db / (2.0f * TwEq::maxDb)) * (trackH - capH) + capH * 0.5f; }
        float dbFor (float y) const { return (0.5f - (y - trackTop - capH * 0.5f) / (float) (trackH - capH)) * 2.0f * TwEq::maxDb; }
        int faderAt (int x) const { for (int i = 0; i <= TwEq::numBands; ++i) if (x >= faderX(i) && x < faderX(i) + faderW) return i; return -1; }

        void paint (Graphics & g) override
        {
            const bool on = owner.params.enabled;
            const Colour amber (0xffe8a33d), off (0xff6b6e78);
            g.setFont(Font(11.0f));
            // scale
            const int sx = faderX(0) + faderW + levelGap;
            g.setColour(Colour(0xff9a9daa));
            for (int db = -12; db <= 12; db += 6)
                g.drawText((db > 0 ? "+" : "") + String(db), sx, (int) yFor((float) db) - 7, scaleW - 6, 14, Justification::centredRight);
            // separator between Level and the bands
            g.setColour(Colour(0xff3a3c44));
            g.fillRect(faderX(0) + faderW + levelGap / 2, trackTop, 1, trackH);

            for (int i = 0; i <= TwEq::numBands; ++i) {
                const int x = faderX(i), cx = x + faderW / 2;
                // guide lines every 6 dB (0 brighter)
                for (int db = -12; db <= 12; db += 6) {
                    g.setColour(db == 0 ? Colour(0xff4a4c55) : Colour(0xff2e3036));
                    g.fillRect((float) x + 4, yFor((float) db), (float) faderW - 8, 1.0f);
                }
                // track
                const float top = yFor(TwEq::maxDb) , bot = yFor(-TwEq::maxDb);
                g.setColour(Colour(0xff121316));
                g.fillRoundedRectangle((float) cx - 3, top - 2, 6, bot - top + 4, 3);
                g.setColour(Colour(0xff3a3c44));
                g.drawRoundedRectangle((float) cx - 3, top - 2, 6, bot - top + 4, 3, 1);
                // bar from 0 to the cap
                const float v = valueOf(i), y = yFor(v), z = yFor(0);
                if (v != 0.0f) { g.setColour(on ? amber : off); g.fillRoundedRectangle((float) cx - 2, jmin(y, z), 4, std::abs(y - z), 2); }
                // cap
                auto cap = juce::Rectangle<float>((float) cx - capW / 2.0f, y - capH / 2.0f, (float) capW, (float) capH);
                g.setColour(on ? Colour(0xffc9ccd4) : Colour(0xff8a8d96));
                g.fillRoundedRectangle(cap, 3);
                g.setColour(Colour(0xff80848f));
                g.drawRoundedRectangle(cap.reduced(0.5f), 3, 1);
                g.setColour(Colour(0xff1d1e22));
                g.fillRect(cap.getX() + 3, cap.getCentreY() - 0.75f, cap.getWidth() - 6, 1.5f);
                // value above, name below
                if (v != 0.0f) { g.setColour(on ? amber : off); g.drawText((v > 0 ? "+" : "") + String((int) v), x, 0, faderW, trackTop - 2, Justification::centred); }
                g.setColour(Colour(0xffb9bcc8));
                g.drawText(i == 0 ? TRANS("Level") : String(TwEq::bandName(i - 1)), x - 4, trackTop + trackH + 2, faderW + 8, labelH, Justification::centred);
            }
        }

        void mouseDown (const MouseEvent & e) override { dragging = faderAt(e.x); if (dragging >= 0) setValue(dragging, dbFor((float) e.y)); }
        void mouseDrag (const MouseEvent & e) override { if (dragging >= 0) setValue(dragging, dbFor((float) e.y)); }
        void mouseUp (const MouseEvent &) override { dragging = -1; }
        void mouseDoubleClick (const MouseEvent & e) override { const int f = faderAt(e.x); if (f >= 0) setValue(f, 0.0f); }
        void mouseWheelMove (const MouseEvent & e, const MouseWheelDetails & w) override
        {
            const int f = faderAt(e.x);
            if (f >= 0 && w.deltaY != 0.0f) setValue(f, valueOf(f) + (w.deltaY > 0 ? 1.0f : -1.0f));
        }

    private:
        TwGraphicEqView & owner;
        int dragging = -1;
    };

    SonobusAudioProcessor & proc;
    TwEq::Params params;
    TextButton presetButton;
    Label foldArrow;
    Label noteLabel;                         // TW278: "When on, it changes the sound coming in to you..."
    static constexpr int noteHeight = 34;
    bool expanded = false;
    Faders faders;
    friend class Faders;
};
