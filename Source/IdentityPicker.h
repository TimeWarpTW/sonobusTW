// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: "Country", "Instrument" and "2nd instrument" pickers shown under your name on the
// Connect screen. What you pick is saved, and (later) shown to others.

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"

// A small flag + instrument icon shown at the left edge inside a name Label.
// It makes room for itself by widening the label's left border, and lets
// clicks go through to the label.
class IdentityBadge : public Component
{
public:
    IdentityBadge();
    // attach to a label (call once); the badge becomes the label's child
    void attachTo (Label & label);
    // set what to show ("" = nothing); hides itself when both are empty.
    // instrumentId may hold 2 ids as "first,second" (Instruments::combine)
    void setIdentity (const String & countryCode, const String & instrumentId);

    void paint (Graphics &) override;
    void parentSizeChanged() override { updateBounds(); }

    // paint a flag + icon into an area (also used by lists); returns the width used
    static int paintIdentity (Graphics & g, Rectangle<int> area, const String & countryCode,
                              const String & instrumentId, const OwnedArray<Drawable> * icons = nullptr);

private:
    void updateBounds();
    int preferredWidth() const;
    String country, instrument;
    OwnedArray<Drawable> icons;
    Label * owner = nullptr;
};

class IdentityPicker : public Component
{
public:
    explicit IdentityPicker (SonobusAudioProcessor & proc);
    ~IdentityPicker() override;

    void resized() override;

    // re-read the saved choices (e.g. after the other copy of the picker changed them)
    void refresh();

    // called after you pick something
    std::function<void()> onChange;

private:
    class PickButton;
    void showCountryMenu();
    void showInstrumentMenu (bool second);

    SonobusAudioProcessor & processor;
    std::unique_ptr<Label> countryLabel, instrumentLabel, instrument2Label;
    std::unique_ptr<PickButton> countryButton, instrumentButton, instrument2Button;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IdentityPicker)
};
