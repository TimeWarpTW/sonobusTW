// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: small country flag images, for the country each person picks
// themselves on the Connect screen. (Nobody's location is looked up.)
//
// Flags: flag-icons (MIT, https://github.com/lipis/flag-icons), rasterised by
// tools/make-flags.swift into data/flags.bin, compiled into the app.

#pragma once

#include <JuceHeader.h>

namespace CountryFlags
{
    // 32x24 flag image for a 2-letter country code; invalid Image if none.
    // Thread safe; images are cached.
    Image flagFor (const String & countryCode);

    // credit line required by the license
    inline const char * flagAttribution() { return "Flags: flag-icons (MIT)"; }
}
