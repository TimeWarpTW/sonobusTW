// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: offline, approximate IP -> location lookup. See GeoLocator.h.

#include "GeoLocator.h"

#include <mutex>
#include <vector>
#include <map>
#include <algorithm>
#include <memory>
#include <atomic>
#include <iostream>

namespace {

struct Table
{
    std::vector<String> labels;     // "DE" or "US|Ohio"; index 0 = unknown
    std::vector<uint32> starts;     // range starts, ascending
    std::vector<uint16> labelIndex; // label for each range
    bool loaded = false;
};

// TW267: the table is about 13 MB, so it's loaded only when needed and freed after 2 minutes unused
std::shared_ptr<Table> loadTable()
{
    auto t = std::make_shared<Table>();
    const double t0 = Time::getMillisecondCounterHiRes();
    MemoryInputStream compressed(BinaryData::geoipipv4_bin_gz, BinaryData::geoipipv4_bin_gzSize, false);
    GZIPDecompressorInputStream in(&compressed, false, GZIPDecompressorInputStream::gzipFormat);

    char magic[4] = {};
    if (in.read(magic, 4) != 4 || memcmp(magic, "TWG1", 4) != 0) return t;

    const auto numLabels = (uint32) in.readInt();
    if (numLabels == 0 || numLabels > 65535) return t;
    t->labels.reserve(numLabels);
    for (uint32 i = 0; i < numLabels; ++i) {
        const auto len = (uint16) in.readShort();
        MemoryBlock mb;
        if (len > 0 && (size_t) in.readIntoMemoryBlock(mb, len) != (size_t) len) return t;
        t->labels.push_back(String::fromUTF8((const char *) mb.getData(), (int) mb.getSize()));
    }

    const auto numRanges = (uint32) in.readInt();
    if (numRanges > 50000000) return t;
    t->starts.resize(numRanges);
    t->labelIndex.resize(numRanges);
    for (uint32 i = 0; i < numRanges; ++i) {
        t->starts[i] = (uint32) in.readInt();
        const auto idx = (uint16) in.readShort();
        t->labelIndex[i] = idx < numLabels ? idx : 0;
    }
    t->loaded = !in.isExhausted() || numRanges > 0;
    std::cout << "GEO table loaded (" << (int) numRanges << " ranges) in " << (int) (Time::getMillisecondCounterHiRes() - t0) << " ms" << std::endl;
    return t;
}

std::mutex tableMutex;
std::shared_ptr<Table> current;          // null = not loaded
std::atomic<bool> loading { false };
std::atomic<double> lastUse { 0.0 };
constexpr double keepMs = 120000.0;      // freed after 2 minutes without lookups

// background: load the table, then free it once it has gone unused for 2 minutes
void startLoading()
{
    if (loading.exchange(true)) return;
    Thread::launch([] {
        auto t = loadTable();
        lastUse = Time::getMillisecondCounterHiRes();
        { std::lock_guard<std::mutex> lk(tableMutex); current = t; }
        MessageManager::callAsync([] { if (auto & f = GeoLocator::onTableLoaded()) f(); });
        while (Time::getMillisecondCounterHiRes() - lastUse.load() < keepMs) Thread::sleep(2000);
        { std::lock_guard<std::mutex> lk(tableMutex); current.reset(); }
        std::cout << "GEO table freed (unused for 2 minutes)" << std::endl;
        loading = false;
    });
}

std::shared_ptr<Table> tableIfLoaded()
{
    std::lock_guard<std::mutex> lk(tableMutex);
    return current;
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

String testLocalCountry;   // test option (set once at start)

} // namespace

// "US" or, with a state/province, "US|Ohio"
void GeoLocator::setTestLocalCountry (const String & countryCode)
{
    const String t = countryCode.trim();
    testLocalCountry = t.upToFirstOccurrenceOf("|", false, false).toUpperCase()
                     + (t.contains("|") ? "|" + t.fromFirstOccurrenceOf("|", false, false) : String());
}

String GeoLocator::Location::toShortText() const
{
    if (isLocal) return TRANS("Local network");
    if (countryCode.isEmpty()) return {};
    return region.isNotEmpty() ? countryCode + " (" + region + ")" : countryCode;
}

namespace {
// fills 'loc'; false if the table is needed but isn't loaded ('t' null)
bool lookupIn (const Table * t, const String & ipAddress, GeoLocator::Location & loc)
{

    String ip = ipAddress.trim();
    // IPv4 written as IPv6 (::ffff:1.2.3.4)
    if (ip.startsWithIgnoreCase("::ffff:")) ip = ip.substring(7);

    uint32 addr = 0;
    if (!parseIPv4(ip, addr)) return true;          // IPv6 isn't in our table
    if (isPrivate(addr)) {
        loc.isLocal = true;
        loc.countryCode = testLocalCountry.upToFirstOccurrenceOf("|", false, false);
        loc.region = testLocalCountry.fromFirstOccurrenceOf("|", false, false);
        return true;
    }

    if (t == nullptr) return false;
    lastUse = Time::getMillisecondCounterHiRes();
    if (t->starts.empty()) return true;

    // last range whose start <= addr
    auto it = std::upper_bound(t->starts.begin(), t->starts.end(), addr);
    if (it == t->starts.begin()) return true;
    const size_t pos = (size_t) std::distance(t->starts.begin(), it) - 1;
    const String & label = t->labels[t->labelIndex[pos]];

    // "US|Ohio" or "DE"
    loc.countryCode = label.upToFirstOccurrenceOf("|", false, false);
    loc.region      = label.fromFirstOccurrenceOf("|", false, false);
    return true;
}
} // namespace

std::function<void()> & GeoLocator::onTableLoaded() { static std::function<void()> f; return f; }

bool GeoLocator::tryLookup (const String & ipAddress, Location & result)
{
    result = {};
    auto t = tableIfLoaded();
    if (lookupIn(t.get(), ipAddress, result)) return true;
    startLoading();
    return false;
}

GeoLocator::Location GeoLocator::lookup (const String & ipAddress)
{
    Location loc;
    if (tryLookup(ipAddress, loc)) return loc;
    for (int i = 0; i < 300; ++i) {   // wait for the background load (up to 15 s)
        Thread::sleep(50);
        if (tryLookup(ipAddress, loc)) return loc;
    }
    return loc;
}

String GeoLocator::shortRegion (const String & countryCode, const String & region)
{
    struct Abbr { const char * cc; const char * name; const char * code; };
    static const Abbr abbrs[] = {
        {"US","Alabama","AL"},{"US","Alaska","AK"},{"US","Arizona","AZ"},{"US","Arkansas","AR"},{"US","California","CA"},
        {"US","Colorado","CO"},{"US","Connecticut","CT"},{"US","Delaware","DE"},{"US","District of Columbia","DC"},
        {"US","Florida","FL"},{"US","Georgia","GA"},{"US","Hawaii","HI"},{"US","Idaho","ID"},{"US","Illinois","IL"},
        {"US","Indiana","IN"},{"US","Iowa","IA"},{"US","Kansas","KS"},{"US","Kentucky","KY"},{"US","Louisiana","LA"},
        {"US","Maine","ME"},{"US","Maryland","MD"},{"US","Massachusetts","MA"},{"US","Michigan","MI"},{"US","Minnesota","MN"},
        {"US","Mississippi","MS"},{"US","Missouri","MO"},{"US","Montana","MT"},{"US","Nebraska","NE"},{"US","Nevada","NV"},
        {"US","New Hampshire","NH"},{"US","New Jersey","NJ"},{"US","New Mexico","NM"},{"US","New York","NY"},
        {"US","North Carolina","NC"},{"US","North Dakota","ND"},{"US","Ohio","OH"},{"US","Oklahoma","OK"},{"US","Oregon","OR"},
        {"US","Pennsylvania","PA"},{"US","Rhode Island","RI"},{"US","South Carolina","SC"},{"US","South Dakota","SD"},
        {"US","Tennessee","TN"},{"US","Texas","TX"},{"US","Utah","UT"},{"US","Vermont","VT"},{"US","Virginia","VA"},
        {"US","Washington","WA"},{"US","West Virginia","WV"},{"US","Wisconsin","WI"},{"US","Wyoming","WY"},
        {"CA","Alberta","AB"},{"CA","British Columbia","BC"},{"CA","Manitoba","MB"},{"CA","New Brunswick","NB"},
        {"CA","Newfoundland and Labrador","NL"},{"CA","Nova Scotia","NS"},{"CA","Ontario","ON"},{"CA","Prince Edward Island","PE"},
        {"CA","Quebec","QC"},{"CA","Saskatchewan","SK"},{"CA","Northwest Territories","NT"},{"CA","Nunavut","NU"},{"CA","Yukon","YT"},
        {"AU","Australian Capital Territory","ACT"},{"AU","ACT","ACT"},{"AU","New South Wales","NSW"},{"AU","Northern Territory","NT"},
        {"AU","Queensland","QLD"},{"AU","South Australia","SA"},{"AU","Tasmania","TAS"},{"AU","Victoria","VIC"},
        {"AU","Western Australia","WA"},
    };
    for (auto & a : abbrs)
        if (countryCode.equalsIgnoreCase(a.cc) && region == a.name) return a.code;
    return region;
}

String GeoLocator::describe (const String & ipAddress)
{
    return lookup(ipAddress).toShortText();
}

// ---- rough map positions (SonobusTW FLW Leader guess) ----
// One point per US state and per common country, roughly where most people live
// (not the middle of the map), in degrees. Good to a few hundred km - enough for a guess.
namespace {
    struct Spot { const char * key; double lat, lon; };
    const Spot usStates[] = {
        {"Alabama",33.0,-86.8},{"Alaska",61.2,-149.9},{"Arizona",33.4,-112.0},{"Arkansas",34.9,-92.4},
        {"California",35.5,-119.4},{"Colorado",39.6,-105.0},{"Connecticut",41.5,-72.9},{"Delaware",39.4,-75.6},
        {"District of Columbia",38.9,-77.0},{"Florida",27.8,-81.6},{"Georgia",33.6,-84.2},{"Hawaii",21.3,-157.9},
        {"Idaho",43.6,-116.2},{"Illinois",41.3,-88.4},{"Indiana",39.9,-86.3},{"Iowa",41.9,-93.0},
        {"Kansas",38.5,-96.9},{"Kentucky",37.8,-85.3},{"Louisiana",30.7,-91.4},{"Maine",44.0,-69.9},
        {"Maryland",39.1,-76.8},{"Massachusetts",42.3,-71.4},{"Michigan",42.9,-84.2},{"Minnesota",45.2,-93.6},
        {"Mississippi",32.6,-89.6},{"Missouri",38.4,-92.2},{"Montana",46.5,-110.5},{"Nebraska",41.2,-97.2},
        {"Nevada",36.6,-115.4},{"New Hampshire",43.0,-71.5},{"New Jersey",40.4,-74.4},{"New Mexico",34.6,-106.3},
        {"New York",41.5,-74.6},{"North Carolina",35.6,-79.6},{"North Dakota",47.4,-99.0},{"Ohio",40.5,-82.7},
        {"Oklahoma",35.6,-96.8},{"Oregon",44.7,-122.6},{"Pennsylvania",40.5,-77.0},{"Rhode Island",41.8,-71.4},
        {"South Carolina",34.0,-81.0},{"South Dakota",43.9,-98.4},{"Tennessee",35.8,-86.4},{"Texas",30.9,-97.4},
        {"Utah",40.5,-111.9},{"Vermont",44.1,-72.8},{"Virginia",37.8,-77.8},{"Washington",47.3,-122.0},
        {"West Virginia",38.8,-80.8},{"Wisconsin",43.7,-89.0},{"Wyoming",42.3,-106.6},
    };
    const Spot countries[] = {
        {"US",37.4,-92.2},{"CA",44.5,-79.0},{"MX",19.9,-99.5},{"PR",18.3,-66.2},{"CR",9.9,-84.1},
        {"BR",-20.0,-46.0},{"AR",-34.6,-58.7},{"CL",-33.4,-70.6},{"CO",4.7,-74.1},{"PE",-12.0,-77.0},
        {"VE",10.4,-67.0},{"UY",-34.9,-56.2},{"EC",-1.5,-78.5},
        {"GB",52.5,-1.5},{"IE",53.3,-6.3},{"FR",47.0,2.5},{"DE",50.9,9.5},{"NL",52.2,5.0},{"BE",50.8,4.4},
        {"LU",49.6,6.1},{"CH",47.1,8.2},{"AT",48.0,15.0},{"IT",43.0,12.0},{"ES",40.2,-3.6},{"PT",39.5,-8.4},
        {"DK",55.7,11.5},{"NO",60.5,9.5},{"SE",58.8,16.0},{"FI",61.3,24.8},{"IS",64.1,-21.9},{"PL",51.9,19.4},
        {"CZ",49.9,15.3},{"SK",48.5,19.0},{"HU",47.4,19.3},{"RO",45.4,25.5},{"BG",42.6,24.8},{"GR",38.8,23.1},
        {"HR",45.4,16.2},{"SI",46.1,14.8},{"RS",44.3,20.6},{"UA",49.4,31.4},{"BY",53.7,27.9},{"RU",55.7,37.6},
        {"EE",59.0,25.0},{"LV",56.9,24.4},{"LT",55.2,24.0},{"TR",39.9,32.0},{"IL",32.0,34.9},
        {"ZA",-27.0,28.0},{"EG",30.0,31.2},{"NG",7.5,5.0},{"KE",-1.3,36.8},{"MA",33.5,-7.0},
        {"AE",25.0,55.3},{"SA",24.0,45.0},{"IR",34.0,52.0},{"IN",22.0,79.0},{"PK",30.0,71.0},
        {"JP",35.7,138.5},{"KR",37.0,127.2},{"CN",32.0,115.0},{"TW",24.5,121.0},{"HK",22.3,114.2},
        {"SG",1.35,103.8},{"MY",3.5,102.0},{"TH",14.5,100.8},{"VN",16.0,106.5},{"PH",14.0,121.5},
        {"ID",-6.5,107.5},{"AU",-33.0,147.0},{"NZ",-38.5,175.5},
    };
}

bool GeoLocator::approxPosition (const Location & loc, double & latDeg, double & lonDeg)
{
    if (loc.isLocal || loc.countryCode.isEmpty()) return false;
    if (loc.countryCode == "US" && loc.region.isNotEmpty()) {
        for (auto & s : usStates) if (loc.region == s.key) { latDeg = s.lat; lonDeg = s.lon; return true; }
    }
    for (auto & s : countries) if (loc.countryCode == s.key) { latDeg = s.lat; lonDeg = s.lon; return true; }
    return false;
}

double GeoLocator::distanceKm (double lat1, double lon1, double lat2, double lon2)
{
    const double r = MathConstants<double>::pi / 180.0;
    const double dLat = (lat2 - lat1) * r, dLon = (lon2 - lon1) * r;
    const double h = std::sin(dLat / 2) * std::sin(dLat / 2)
                   + std::cos(lat1 * r) * std::cos(lat2 * r) * std::sin(dLon / 2) * std::sin(dLon / 2);
    return 2.0 * 6371.0 * std::asin(std::sqrt(jmin(1.0, h)));
}
