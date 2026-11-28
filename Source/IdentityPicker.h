// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: "Country" and "Instrument" pickers shown under your name on the
// Connect screen. What you pick is saved, and (later) shown to others.

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"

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
    void showInstrumentMenu();

    SonobusAudioProcessor & processor;
    std::unique_ptr<Label> countryLabel, instrumentLabel;
    std::unique_ptr<PickButton> countryButton, instrumentButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IdentityPicker)
};
