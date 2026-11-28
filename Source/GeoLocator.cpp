// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: offline, approximate IP -> location lookup. See GeoLocator.h.

#include "GeoLocator.h"

#include <mutex>
#include <vector>
#include <algorithm>

namespace {

struct Table
{
    std::vector<String> labels;     // "Country" or "United States|State"; index 0 = unknown
    std::vector<uint32> starts;     // range starts, ascending
    std::vector<uint16> labelIndex; // label for each range
    bool loaded = false;
};

Table & table()
{
    static Table t;
    static std::once_flag once;

    std::call_once(once, [] {
        MemoryInputStream compressed(BinaryData::geoipipv4_bin_gz, BinaryData::geoipipv4_bin_gzSize, false);
        GZIPDecompressorInputStream in(&compressed, false, GZIPDecompressorInputStream::gzipFormat);

        char magic[4] = {};
        if (in.read(magic, 4) != 4 || memcmp(magic, "TWG1", 4) != 0) return;

        const auto numLabels = (uint32) in.readInt();
        if (numLabels == 0 || numLabels > 65535) return;
        t.labels.reserve(numLabels);
        for (uint32 i = 0; i < numLabels; ++i) {
            const auto len = (uint16) in.readShort();
            MemoryBlock mb;
            if (len > 0 && in.readIntoMemoryBlock(mb, len) != (ssize_t) len) return;
            t.labels.push_back(String::fromUTF8((const char *) mb.getData(), (int) mb.getSize()));
        }

        const auto numRanges = (uint32) in.readInt();
        if (numRanges > 50000000) return;
        t.starts.resize(numRanges);
        t.labelIndex.resize(numRanges);
        for (uint32 i = 0; i < numRanges; ++i) {
            t.starts[i] = (uint32) in.readInt();
            const auto idx = (uint16) in.readShort();
            t.labelIndex[i] = idx < numLabels ? idx : 0;
        }
        t.loaded = !in.isExhausted() || numRanges > 0;
    });

    return t;
}

bool parseIPv4 (const String & ip, uint32 & out)
{
    auto parts = StringArray::fromTokens(ip.trim(), ".", "");
    if (parts.size() != 4) return false;
    uint32 v = 0;
    for (auto & p : parts) {
        if (p.isEmpty() || !p.containsOnly("0123456789")) return false;
        const int n = p.getIntValue();
        if (n < 0 || n > 255) return false;
        v = (v << 8) | (uint32) n;
    }
    out = v;
    return true;
}

bool isPrivate (uint32 a)
{
    return (a >> 24) == 10                       // 10.0.0.0/8
        || (a >> 24) == 127                      // loopback
        || (a >> 20) == ((172u << 4) | 1)        // 172.16.0.0/12
        || (a >> 16) == ((192u << 8) | 168)      // 192.168.0.0/16
        || (a >> 22) == ((100u << 2) | 1)        // 100.64.0.0/10 (carrier-grade NAT)
        || (a >> 16) == ((169u << 8) | 254);     // link-local
}

} // namespace

String GeoLocator::describe (const String & ipAddress)
{
    String ip = ipAddress.trim();
    // IPv4 written as IPv6 (::ffff:1.2.3.4)
    if (ip.startsWithIgnoreCase("::ffff:")) ip = ip.substring(7);

    uint32 addr = 0;
    if (!parseIPv4(ip, addr)) return {};          // IPv6 isn't in our table
    if (isPrivate(addr)) return TRANS("Local network");

    auto & t = table();
    if (t.starts.empty()) return {};

    // last range whose start <= addr
    auto it = std::upper_bound(t.starts.begin(), t.starts.end(), addr);
    if (it == t.starts.begin()) return {};
    const size_t pos = (size_t) std::distance(t.starts.begin(), it) - 1;
    const String & label = t.labels[t.labelIndex[pos]];
    if (label.isEmpty()) return {};

    if (label.containsChar('|')) {
        // "United States|Ohio" -> "United States (Ohio)"
        return label.upToFirstOccurrenceOf("|", false, false) + " (" + label.fromFirstOccurrenceOf("|", false, false) + ")";
    }
    return label;
}
