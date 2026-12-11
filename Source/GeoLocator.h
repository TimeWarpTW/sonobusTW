// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: offline, approximate IP address -> country and state/province lookup.
// Used to guess a flag for people who didn't pick their country themselves.
//
// Location data: a table built from the free DB-IP "IP to City Lite" database
// (CC BY 4.0, https://db-ip.com) by tools/build-geo-db.py (data/geoip-ipv4.bin.gz).
// It is compiled into the app; addresses are looked up on this computer and
// nothing is sent over the network.

#pragma once

#include <JuceHeader.h>

namespace GeoLocator
{
    struct Location
    {
        String countryCode;   // e.g. "US", "DE"; empty if unknown
        String region;        // state or province, e.g. "Ohio", "Ontario", "Bavaria"; empty if unknown
        bool   isLocal = false; // private / same-network address

        // short text, e.g. "US (Ohio)", "DE", "Local network", or "" if unknown
        String toShortText() const;
    };

    // Thread safe. Loads the table first if needed (a fraction of a second), so
    // call it from a background thread when possible.
    Location lookup (const String & ipAddress);

    // TW267: never waits. If the table isn't loaded it starts loading it in the background and returns
    // false (try again a moment later). The table (about 13 MB) is freed again after 2 minutes unused.
    bool tryLookup (const String & ipAddress, Location & result);
    // called on the message thread when the table has finished loading (e.g. to redraw the flags)
    std::function<void()> & onTableLoaded();

    // e.g. "US (Ohio)" - same as lookup(ip).toShortText()
    String describe (const String & ipAddress);

    // short form for showing under a flag: "OH" for Ohio, "ON" for Ontario, "NSW" for
    // New South Wales; other places keep their name (e.g. "Bavaria")
    String shortRegion (const String & countryCode, const String & region);

    // test option: pretend addresses on this computer / local network are in this country ("" = off)
    void setTestLocalCountry (const String & countryCode);

    // rough map position (where most people live in that US state / country); false if not known
    bool approxPosition (const Location & loc, double & latDeg, double & lonDeg);
    // great-circle distance in km
    double distanceKm (double lat1, double lon1, double lat2, double lon2);

    // credit lines required by the licenses
    inline const char * attribution() { return "IP Geolocation by DB-IP.com"; }
}
