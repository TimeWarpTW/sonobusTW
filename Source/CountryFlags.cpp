// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: small country flag images. See CountryFlags.h.

#include "CountryFlags.h"

#include <mutex>
#include <map>

Image CountryFlags::flagFor (const String & countryCode)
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
