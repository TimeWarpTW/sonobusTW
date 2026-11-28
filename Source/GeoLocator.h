// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: offline, approximate IP address -> country (and US state) lookup,
// plus small country flag images.
//
// Location data: a table built from the free DB-IP "IP to City Lite" database
// (CC BY 4.0, https://db-ip.com) by tools/build-geo-db.py (data/geoip-ipv4.bin.gz).
// Flags: flag-icons (MIT, https://github.com/lipis/flag-icons), rasterised by
// tools/make-flags.swift (data/flags.bin). Both are compiled into the app;
// nothing is sent over the network.

#pragma once

#include <JuceHeader.h>

namespace GeoLocator
{
    struct Location
    {
        String countryCode;   // e.g. "US", "DE"; empty if unknown
        String region;        // US state, e.g. "Ohio"; empty otherwise
        bool   isLocal = false; // private / same-network address

        // short text, e.g. "US (Ohio)", "DE", "Local network", or "" if unknown
        String toShortText() const;
    };

    // Thread safe. The first call loads the table (a fraction of a second), so
    // call it from a background thread when possible.
    Location lookup (const String & ipAddress);

    // e.g. "US (Ohio)" - same as lookup(ip).toShortText()
    String describe (const String & ipAddress);

    // 32x24 flag image for a 2-letter country code; invalid Image if none.
    // Thread safe; images are cached.
    Image flagFor (const String & countryCode);

    // credit lines required by the licenses
    inline const char * attribution() { return "IP Geolocation by DB-IP.com"; }
    inline const char * flagAttribution() { return "Flags: flag-icons (MIT)"; }
}
