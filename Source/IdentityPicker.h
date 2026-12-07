// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: "Country", "Instrument" and "2nd instrument" pickers shown under your name on the
// Connect screen. What you pick is saved, and (later) shown to others.

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"

// A flag (left of the name) and instrument icons (right after the name) shown
// inside a name Label. It covers the label, makes room by widening the label's
// borders, and lets clicks go through to the label.
class IdentityBadge : public Component
{
public:
    IdentityBadge();
    // attach to a label (call once); the badge becomes the label's child
    void attachTo (Label & label);
    // set what to show ("" = nothing); hides itself when both are empty.
    // instrumentId may hold 2 ids as "first,second" (Instruments::combine)
    void setIdentity (const String & countryCode, const String & instrumentId);
    // their state/province (e.g. "Ohio"), shown in small text under the flag ("" = none)
    void setRegion (const String & regionName);

    void paint (Graphics &) override;
    void parentSizeChanged() override { updateBounds(); }

    // "us" (lower case) = guessed from an internet address; "US" = picked by them; "-" = hidden
    static bool isGuessedCountry (const String & cc) { return cc.length() == 2 && cc != cc.toUpperCase(); }
    // paint a flag at the left of an area; returns the width used (0 if none)
    static int paintFlag (Graphics & g, juce::Rectangle<int> area, const String & countryCode);
    // paint instrument icons ("first,second") from the left of an area; returns the width used
    static int paintIcons (Graphics & g, juce::Rectangle<int> area, const String & instrumentIds,
                           const OwnedArray<Drawable> * icons = nullptr);
    // width needed for the icons
    static int iconsWidth (int numIcons) { return numIcons > 0 ? 3 + numIcons * (16 + 3) : 0; }

private:
    void updateBounds();
    int flagWidth() const;
    void updateTooltip();
    String country, instrument, region, regionShort;
    OwnedArray<Drawable> icons;
    Label * owner = nullptr;
    String ownerTooltip;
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
