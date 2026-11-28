// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: offline, approximate IP -> location lookup. See GeoLocator.h.

#include "GeoLocator.h"

#include <mutex>
#include <vector>
#include <map>
#include <algorithm>

namespace {

struct Table
{
    std::vector<String> labels;     // "DE" or "US|Ohio"; index 0 = unknown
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

String GeoLocator::Location::toShortText() const
{
    if (isLocal) return TRANS("Local network");
    if (countryCode.isEmpty()) return {};
    return region.isNotEmpty() ? countryCode + " (" + region + ")" : countryCode;
}

GeoLocator::Location GeoLocator::lookup (const String & ipAddress)
{
    Location loc;

    String ip = ipAddress.trim();
    // IPv4 written as IPv6 (::ffff:1.2.3.4)
    if (ip.startsWithIgnoreCase("::ffff:")) ip = ip.substring(7);

    uint32 addr = 0;
    if (!parseIPv4(ip, addr)) return loc;          // IPv6 isn't in our table
    if (isPrivate(addr)) { loc.isLocal = true; return loc; }

    auto & t = table();
    if (t.starts.empty()) return loc;

    // last range whose start <= addr
    auto it = std::upper_bound(t.starts.begin(), t.starts.end(), addr);
    if (it == t.starts.begin()) return loc;
    const size_t pos = (size_t) std::distance(t.starts.begin(), it) - 1;
    const String & label = t.labels[t.labelIndex[pos]];

    // "US|Ohio" or "DE"
    loc.countryCode = label.upToFirstOccurrenceOf("|", false, false);
    loc.region      = label.fromFirstOccurrenceOf("|", false, false);
    return loc;
}

String GeoLocator::describe (const String & ipAddress)
{
    return lookup(ipAddress).toShortText();
}

Image GeoLocator::flagFor (const String & countryCode)
{
    static std::mutex lock;
    static std::map<String, MemoryBlock> pngs;   // lower-case code -> PNG bytes
    static std::map<String, Image> cache;
    static bool loaded = false;

    const String code = countryCode.trim().toLowerCase();
    if (code.length() != 2) return {};

    std::lock_guard<std::mutex> guard(lock);

    if (!loaded) {
        loaded = true;
        MemoryInputStream in(BinaryData::flags_bin, BinaryData::flags_binSize, false);
        char magic[4] = {};
        if (in.read(magic, 4) == 4 && memcmp(magic, "TWF1", 4) == 0) {
            const int n = in.readInt();
            for (int i = 0; i < n && !in.isExhausted(); ++i) {
                char cc[2];
                if (in.read(cc, 2) != 2) break;
                const int len = in.readInt();
                if (len <= 0 || len > 100000) break;
                MemoryBlock mb;
                if (in.readIntoMemoryBlock(mb, len) != (ssize_t) len) break;
                pngs[String(cc, 2)] = std::move(mb);
            }
        }
    }

    auto c = cache.find(code);
    if (c != cache.end()) return c->second;

    Image img;
    auto p = pngs.find(code);
    if (p != pngs.end()) {
        img = ImageFileFormat::loadFrom(p->second.getData(), p->second.getSize());
    }
    cache[code] = img;
    return img;
}
