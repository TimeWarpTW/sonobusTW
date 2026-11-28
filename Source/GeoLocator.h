// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: offline, approximate IP address -> country (and US state) lookup.
// Uses a table built from the free DB-IP "IP to City Lite" database
// (CC BY 4.0, https://db-ip.com) by tools/build-geo-db.py and compiled into the
// app (data/geoip-ipv4.bin.gz). Nothing is sent over the network.

#pragma once

#include <JuceHeader.h>

namespace GeoLocator
{
    // e.g. "United States (Ohio)", "Germany", "Local network", or "" if unknown.
    // Thread safe. The first call loads the table (a fraction of a second), so
    // call it from a background thread when possible.
    String describe (const String & ipAddress);

    // credit line required by the DB-IP license
    inline const char * attribution() { return "IP Geolocation by DB-IP.com"; }
}
