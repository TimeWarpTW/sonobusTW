// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW140): look a song title up in a song list (Song window > "Search in"), so the
// song can be called with its chart, and the chart pops up for everyone.
//   Ultimate Guitar       - its search page; the "Chords" version with the most votes, then the best rating (TW286: with
//                           "I have Ultimate Guitar Pro" ticked, your own chart opens as the song's Official version if it has one)
//   Sonobus Lounge Songs  - the chart PDFs in the Lounge page's Songs folder
//   305Keepers            - 305Keepers' song list
//   NJAMP                 - NJAMP's song search
//   Real Book             - realbook.site (jazz: everyone opens it in their own key)
// The lookups run in the background; the answer comes back on the message thread.

#pragma once
#include <map>
#include <future>   // (TW319: Ultimate Guitar result pages fetched at the same time)

#include <JuceHeader.h>
#include "RealBook.h"
#include "LoungeSongsWindow.h"

namespace SongSearch
{
    enum List { ultimateGuitar = 0, loungeSongs = 1, keepers305 = 2, njamp = 3, realBook = 4, googleDrive = 5, webPage = 6, numLists = 7 };

    // TW217: web pages with chart PDFs on them, saved as songlists (pasting such a page's link asks).
    // webPage is whichever saved page is chosen in "Get Charts From".
    struct SavedPage { String name, url; };
    inline Array<SavedPage> & savedPages() { static Array<SavedPage> a; return a; }
    inline int & chosenPage() { static int i = 0; return i; }
    inline bool hasChosenPage() { return isPositiveAndBelow(chosenPage(), savedPages().size()); }
    inline String chosenPageUrl() { return hasChosenPage() ? savedPages().getReference(chosenPage()).url : String(); }
    inline std::function<void()> & saveSettingsNow() { static std::function<void()> f; return f; }   // writes the settings file right away

    // TW182: a Google Drive folder (shared "Anyone with the link") used as a song list.
    // Pasting a folder link in the Song window makes it the Google Drive list (remembered).
    struct DriveFolder { String id, name, key; };   // key: TW185 (older shared folders need it)
    inline DriveFolder & driveFolder() { static DriveFolder f; return f; }

    inline String listName (int list)
    {
        switch (list) {
            case loungeSongs: return "Sonobus Lounge Songs";
            case keepers305:  return "305Keepers";
            case njamp:       return "NJAMP";
            case realBook:    return "Real Book (jazz)";
            case googleDrive: return driveFolder().id.isNotEmpty() ? String("Google Drive") : String("Google Drive (paste a folder link)");   // TW186: the folder's name is in the tooltip
            case webPage:     return hasChosenPage() ? savedPages().getReference(chosenPage()).name : String("Saved web page");   // TW217
            default:          return "Ultimate Guitar";
        }
    }

    struct Match {
        String title;   // "Wonderwall - Oasis"
        String url;     // the chart
        bool operator== (const Match & o) const { return url == o.url; }
    };
    struct Result {
        Array<Match> matches;   // best first (exact title matches first)
        int exact = 0;          // how many of them have exactly the title asked for
        bool failed = false;    // couldn't reach the list
        bool closest = false;   // nothing had that exact name: matches[0] is the closest one (TW141)
        // one song with exactly that name: call it right away; otherwise (close names, several
        // artists) a pop-up offers the similar songs, the closest first (TW142)
        bool clear() const { return exact == 1; }
    };

    // letters and digits only, lower case ("Rock & Roll" -> "rockroll")
    inline String simplify (const String & s)
    {
        String r;
        for (auto ch : s.toLowerCase()) if (CharacterFunctions::isLetterOrDigit(ch)) r << ch;
        return r;
    }

    // TW141: a title for comparing: no "The" / "A" / "An" at the start, nothing in brackets,
    // letters and digits only ("The Boys of Summer (live)" -> "boysofsummer")
    inline String norm (const String & title)
    {
        String t, depthless;
        int depth = 0;
        for (auto ch : title) {
            if (ch == '(' || ch == '[') { ++depth; continue; }
            if (ch == ')' || ch == ']') { depth = jmax(0, depth - 1); continue; }
            if (depth == 0) depthless << ch;
        }
        t = depthless.trim().toLowerCase();
        for (auto art : { "the ", "a ", "an " })
            if (t.startsWith(art) && t.length() > (int) strlen(art) + 1) { t = t.substring((int) strlen(art)).trimStart(); break; }
        const String r = simplify(t);
        return r.isNotEmpty() ? r : simplify(title);
    }

    // how alike two titles are: 1 = the same, 0 = nothing alike (edit distance)
    inline float likeness (const String & a, const String & b)
    {
        const int n = a.length(), m = b.length();
        if (n == 0 || m == 0) return 0.0f;
        std::vector<int> prev((size_t) m + 1), cur((size_t) m + 1);
        for (int j = 0; j <= m; ++j) prev[(size_t) j] = j;
        for (int i = 1; i <= n; ++i) {
            cur[0] = i;
            for (int j = 1; j <= m; ++j)
                cur[(size_t) j] = jmin(prev[(size_t) j] + 1, cur[(size_t) j - 1] + 1, prev[(size_t) j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1));
            std::swap(prev, cur);
        }
        return 1.0f - (float) prev[(size_t) m] / (float) jmax(n, m);
    }

    // the song-title part of a list name: "All Out of Love - Air Supply" -> "All Out of Love";
    // "200 - All Out of Love - Air Supply" (a set-list number first) -> "All Out of Love"
    inline String titlePartOf (const String & name)
    {
        String t = name;
        const String first = t.upToFirstOccurrenceOf(" - ", false, false).trim();
        if (first.containsOnly("0123456789") && t.contains(" - ")) t = t.fromFirstOccurrenceOf(" - ", false, false);
        return t.upToFirstOccurrenceOf(" - ", false, false).trim();
    }

    // a title close enough to use its chart when nothing has exactly that name (a typo, a word off)
    constexpr float closeEnough = 0.75f;

    // TW173: the words of a name, lower case, without "the" / "a" / "an" ("The Boys - Air Supply" -> boys, air, supply)
    inline StringArray wordsOf (const String & s)
    {
        StringArray w;
        String cur;
        for (auto ch : s.toLowerCase() + " ") {
            if (CharacterFunctions::isLetterOrDigit(ch)) { cur << ch; continue; }
            if (cur.isNotEmpty() && cur != "the" && cur != "a" && cur != "an") w.add(cur);
            cur.clear();
        }
        return w;
    }
    // TW173: how well the typed words show up in a name, word by word: typos allowed, any order,
    // song or artist ("hotel califronia" vs "Hotel California - Eagles" ~ 0.95). 0..1
    inline float wordLikeness (const StringArray & typed, const StringArray & name)
    {
        if (typed.isEmpty() || name.isEmpty()) return 0.0f;
        float total = 0.0f, weight = 0.0f;
        for (auto & t : typed) {
            float best = 0.0f;
            for (auto & n : name) best = jmax(best, likeness(t, n));
            total += best * (float) t.length();
            weight += (float) t.length();
        }
        return weight > 0.0f ? total / weight : 0.0f;
    }

    inline String fetchText (const String & url)
    {
        auto opts = URL::InputStreamOptions(URL::ParameterHandling::inAddress)
                        .withConnectionTimeoutMs(10000)
                        .withExtraHeaders("User-Agent: Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.0 Safari/605.1.15");
        if (auto s = URL(url).createInputStream(opts)) return s->readEntireStreamAsString();
        return {};
    }

    // "Wonderwall  -  Oasis.pdf" -> "Wonderwall - Oasis"
    inline String pdfName (const String & file)
    {
        String n = file.trim();
        if (n.endsWithIgnoreCase(".pdf")) n = n.dropLastCharacters(4);
        while (n.contains("  ")) n = n.replace("  ", " ");
        return n.trim();
    }

    // names (with their chart links) that contain the title; exact ones first
    // names (with their chart links) that match the title: the same name first ("The" at the
    // start, capitals and punctuation don't matter), then names containing it. If no name is
    // the same, the closest one (a typo, "the" left out or added) is used when it's close enough.
    inline Result matchNames (const Array<Match> & all, const String & query)
    {
        Result r;
        const String q = norm(query);
        if (q.length() < 2) return r;
        const StringArray qWords = wordsOf(query);
        Array<Match> exact, partial;
        struct Scored { Match m; float score; };
        Array<Scored> scored;
        for (auto & m : all) {
            const String t = norm(titlePartOf(m.title));
            const String whole = simplify(m.title);
            if (t == q || norm(m.title) == q) { exact.add(m); continue; }
            float score = jmax(likeness(q, t), 0.95f * wordLikeness(qWords, wordsOf(m.title)));   // TW173: word by word too
            if (whole.contains(q)) {
                partial.add(m);
                // a name with the words you typed in it ranks above one that's only spelled alike
                score = jmax(score, 0.7f + 0.3f * (float) q.length() / (float) jmax(1, whole.length()));
            }
            scored.add({ m, score });
        }
        r.exact = exact.size();
        r.matches.addArray(exact);
        if (exact.isEmpty()) {
            // no song with that name: the similar ones (close names, or names containing it),
            // the closest first - offered in a pop-up (TW142)
            std::stable_sort(scored.begin(), scored.end(), [] (const Scored & a, const Scored & b) { return a.score > b.score; });
            r.closest = !scored.isEmpty() && likeness(q, norm(titlePartOf(scored.getReference(0).m.title))) >= closeEnough;
            for (auto & sc : scored)
                if (sc.score >= 0.6f || partial.contains(sc.m)) r.matches.add(sc.m);
            // TW173: nothing that close: still offer the closest few (a bad misspelling)
            if (r.matches.isEmpty())
                for (auto & sc : scored)
                    if (sc.score >= 0.4f && r.matches.size() < 6) r.matches.add(sc.m);
        }
        else
            for (auto & m : partial) if (!r.matches.contains(m)) r.matches.add(m);
        if (r.matches.size() > 10) r.matches.removeRange(10, r.matches.size() - 10);
        return r;
    }

    // the song lists that are downloaded whole: kept for 10 minutes
    struct ListCache { CriticalSection lock; Array<Match> items; double at = 0.0; String of; };   // of: which Drive folder (TW182)
    inline ListCache & cacheFor (int list) { static ListCache c[numLists]; return c[jlimit(0, numLists - 1, list)]; }

    // ---- Sonobus Lounge Songs: the PDFs in its Songs folder (the page opens them with pdfview.html) ----
    inline Array<Match> loungeAll()
    {
        Array<Match> all;
        const String page = fetchText("https://ricksepulveda.com/sonobus/Frankie/Songs/");
        int pos = 0;
        while ((pos = page.indexOf(pos, "href=\"")) >= 0) {
            pos += 6;
            const int end = page.indexOf(pos, "\"");
            if (end < 0) break;
            String href = page.substring(pos, end).replace("&amp;", "&");
            pos = end;
            if (!href.endsWithIgnoreCase(".pdf") || href.contains("/")) continue;
            const String path = "/sonobus/Frankie/Songs/" + href;   // as the page has it (already %-escaped)
            all.add({ pdfName(URL::removeEscapeChars(href)),
                      "https://ricksepulveda.com/sonobus/Frankie/pdfview.html?v=3&file=" + URL::addEscapeChars(path, true) });
        }
        return all;
    }

    // ---- 305Keepers: list.php = { artist: [ "file.pdf", ... ] } ----
    inline Array<Match> keepersAll()
    {
        Array<Match> all;
        const var v = JSON::parse(fetchText("https://305keepers.com/list.php"));
        if (auto * obj = v.getDynamicObject()) {
            for (auto & kv : obj->getProperties()) {
                const String artist = kv.name.toString();
                if (artist == "RECORDINGS") continue;
                if (auto * files = kv.value.getArray())
                    for (auto & f : *files) {
                        const String file = f.toString();
                        if (!file.endsWithIgnoreCase(".pdf")) continue;
                        String name = pdfName(file);
                        all.add({ name, LoungeSongs::keepersChartUrl(artist, file) });
                    }
            }
        }
        return all;
    }

    // TW217: the chart PDFs a web page links to (each once, named by its link text, else its file name)
    struct PageListing { String name; Array<Match> files; bool ok = false; bool songPages = false; bool insideFolders = false; bool searchSite = false; };   // searchSite (TW236): too big to list - titles are looked up with the site's own search   // songPages: each song is a web page, not a file (TW225)
    inline String plainText (String html)
    {
        String out; bool tag = false;
        for (auto ch : html) { if (ch == '<') { tag = true; out << " "; } else if (ch == '>') tag = false; else if (!tag) out << String::charToString(ch); }   // (TW225: a tag = a space: "Autumn Leaves <span>(1945)</span>")
        out = out.replace("&amp;", "&").replace("&#8211;", "-").replace("&#8217;", "'").replace("&nbsp;", " ").replace("&quot;", "\"").replace("&#039;", "'");
        for (int at; (at = out.indexOf("&#")) >= 0;) {   // TW227: any other &#8216; etc. -> the character itself
            const int semi = out.indexOf(at, ";");
            if (semi < 0 || semi - at > 8) break;
            const String num = out.substring(at + 2, semi);
            const int code = num.startsWithIgnoreCase("x") ? num.substring(1).getHexValue32() : num.getIntValue();
            out = out.substring(0, at) + (code > 0 ? String::charToString((juce_wchar) code) : String()) + out.substring(semi + 1);
        }
        while (out.contains("  ")) out = out.replace("  ", " ");
        return out.trim();
    }
    // TW225: a link's full address ("/zoom" on https://site.com/themes is https://site.com/zoom)
    inline String fullLink (const String & pageUrl, const String & href)
    {
        if (href.startsWithIgnoreCase("http:") || href.startsWithIgnoreCase("https:")) return href;
        const String scheme = pageUrl.upToFirstOccurrenceOf("://", false, false);
        if (href.startsWith("//")) return scheme + ":" + href;
        const String root = scheme + "://" + pageUrl.fromFirstOccurrenceOf("://", false, false).upToFirstOccurrenceOf("/", false, false);
        if (href.startsWithChar('/')) return root + href;
        String dir = pageUrl.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
        dir = dir.length() > root.length() ? dir.upToLastOccurrenceOf("/", true, false) : root + "/";
        return dir + href;
    }
    struct DriveListing { String name; Array<Match> files, folders; bool ok = false; };
    inline DriveListing driveListing (const String & folderId, const String & key);
    inline DriveListing driveListingWithInside (const String & folderId, const String & key);
    inline String driveFolderId (const String & link);
    inline String driveResourceKey (const String & link);

    inline String sheetId (const String & link);
    inline bool isChordie (const String & link) { return link.trim().containsIgnoreCase("chordie.com"); }   // TW236
    inline PageListing sheetListing (const String & id);

    inline PageListing pageListing (const String & pageUrl)
    {
        PageListing l;
        // TW236: chordie.com: far too many songs to read - titles are looked up with its search
        if (isChordie(pageUrl)) { l.ok = true; l.name = "Chordie"; l.searchSite = true; return l; }
        // TW235: a shared Google Sheet: the charts linked in its cells
        if (const String sid = sheetId(pageUrl); sid.isNotEmpty()) return sheetListing(sid);
        // TW231: a saved songlist can be a Google Drive folder: its charts
        if (const String id = driveFolderId(pageUrl); id.isNotEmpty()) {
            const auto d = driveListingWithInside(id, driveResourceKey(pageUrl));   // TW232: and the folders inside it
            l.ok = d.ok;
            l.name = d.name;
            l.files = d.files;
            return l;
        }
        const String page = fetchText(pageUrl);
        if (page.isEmpty()) return l;
        l.ok = true;
        {   // the page's name: its <title> (without " - Site name" / " | Site name" at the end)
            const int t = page.indexOfIgnoreCase("<title");
            if (t >= 0) {
                const int s0 = page.indexOf(t, ">") + 1, e = page.indexOfIgnoreCase(s0, "</title>");
                if (s0 > 0 && e > s0) {
                    String n = plainText(page.substring(s0, e));
                    for (auto sep : { " | ", " - ", " \u2013 ", " \u2014 " }) {
                        const String sp = String(CharPointer_UTF8(sep));
                        if (n.contains(sp)) n = n.upToLastOccurrenceOf(sp, false, false).trim();
                    }
                    l.name = n.substring(0, 60);
                }
            }
        }
        if (l.name.isEmpty()) l.name = URL(pageUrl).getDomain();
        // every link on the page, in order
        struct Link { String href, url, name; };
        Array<Link> links;
        int pos = 0;
        while ((pos = page.indexOfIgnoreCase(pos, "<a ")) >= 0) {
            const int close = page.indexOfIgnoreCase(pos, "</a>");
            if (close < 0) break;
            const String a = page.substring(pos, close);
            pos = close;
            const int h = a.indexOfIgnoreCase("href=");
            if (h < 0) continue;
            const juce_wchar q = a[h + 5];
            if (q != '"' && q != '\'') continue;
            const int he = a.indexOf(h + 6, String::charToString(q));
            if (he < 0) continue;
            const String href = a.substring(h + 6, he).replace("&amp;", "&").trim();
            if (href.isEmpty() || href.startsWithChar('#') || href.startsWithIgnoreCase("mailto:") || href.startsWithIgnoreCase("javascript:")) continue;
            const String url = fullLink(pageUrl, href);
            links.add({ href, url, plainText(a.fromFirstOccurrenceOf(">", false, false).replaceCharacters("\r\n\t", "   ")) });
        }
        // charts that are files: PDFs (TW225: or pictures of charts)
        auto isChartFile = [] (const String & href) {
            const String f = href.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
            for (auto ext : { ".pdf", ".png", ".jpg", ".jpeg", ".gif" }) if (f.endsWithIgnoreCase(ext)) return true;
            return false;
        };
        for (auto & k : links) {
            if (!isChartFile(k.href)) continue;
            String name = k.name;
            if (name.length() < 2 || name.equalsIgnoreCase("pdf") || name.containsIgnoreCase("download"))
                name = pdfName(URL::removeEscapeChars(k.href.upToFirstOccurrenceOf("?", false, false).fromLastOccurrenceOf("/", false, false)))
                           .upToLastOccurrenceOf(".", false, false).replaceCharacter('-', ' ').replaceCharacter('_', ' ');
            bool dup = false;
            for (auto & m : l.files) if (m.url == k.url) { dup = true; break; }
            if (!dup) l.files.add({ name, k.url });
        }
        if (l.files.size() >= 2) return l;
        // TW225: no chart files - a page listing songs that each have their own page (openjazzbook.com/themes:
        // /26-2, /zoom, ...): the longest run of links, one after another, shaped alike (same site, same
        // folder), each on the page only once - menus repeat (top and bottom) and break the run
        auto site = [] (const String & u) { String d = URL(u).getDomain().toLowerCase(); if (d.startsWith("www.")) d = d.substring(4); return d; };
        auto shape = [] (const String & u) {
            String path = "/" + URL(u).getSubPath(false).upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);   // ("/26-2" -> "/*")
            while (path.endsWithChar('/')) path = path.dropLastCharacters(1);
            return path.upToLastOccurrenceOf("/", true, false) + "*";
        };
        const String home = site(pageUrl), here = URL(pageUrl).toString(false).trimCharactersAtEnd("/");
        std::map<String, int> seen;
        for (auto & k : links) seen[k.url]++;
        Array<Match> run, best;
        String runShape;
        for (auto & k : links) {
            const bool ok = site(k.url) == home && seen[k.url] == 1 && k.name.length() >= 1
                            && k.url.upToFirstOccurrenceOf("#", false, false).trimCharactersAtEnd("/") != here && URL(k.url).getSubPath(false).isNotEmpty();
            const String sh = ok ? shape(k.url) : String();
            if (ok && (run.isEmpty() || sh == runShape)) { if (run.isEmpty()) runShape = sh; run.add({ k.name, k.url }); continue; }
            if (run.size() > best.size()) best = run;
            run.clear();
            if (ok) { runShape = sh; run.add({ k.name, k.url }); }
        }
        if (run.size() > best.size()) best = run;
        if (best.size() >= 10) { l.files = best; l.songPages = true; }
        return l;
    }

    // TW226: a page's listing, kept for 10 minutes (call off the message thread: it may download)
    inline PageListing cachedListing (const String & url)
    {
        struct Kept { PageListing l; double at = 0.0; };
        static CriticalSection lock;
        static std::map<String, Kept> kept;
        {
            const ScopedLock sl(lock);
            auto it = kept.find(url);
            if (it != kept.end() && Time::getMillisecondCounterHiRes() - it->second.at < 600000.0) return it->second.l;
        }
        const auto l = pageListing(url);
        const ScopedLock sl(lock);
        kept[url] = { l, Time::getMillisecondCounterHiRes() };
        return l;
    }


    // the whole song list (Lounge Songs or 305Keepers), downloaded or from the 10-minute cache.
    // (call it off the message thread: it may download)
    inline Array<Match> wholeList (int list)
    {
        auto & c = cacheFor(list);
        Array<Match> all;
        {
            const ScopedLock sl(c.lock);
            const String of = list == googleDrive ? driveFolder().id : list == webPage ? chosenPageUrl() : String();
            if (c.items.size() > 0 && Time::getMillisecondCounterHiRes() - c.at < 600000.0 && c.of == of) all = c.items;
        }
        if (all.isEmpty()) {
            all = list == loungeSongs ? loungeAll() : list == googleDrive ? driveListing(driveFolder().id, driveFolder().key).files
                : list == webPage ? pageListing(chosenPageUrl()).files : keepersAll();
            const ScopedLock sl(c.lock);
            c.items = all;
            c.at = Time::getMillisecondCounterHiRes();
            c.of = list == googleDrive ? driveFolder().id : list == webPage ? chosenPageUrl() : String();
        }
        return all;
    }
    // TW170: Random pick works with the lists that can be downloaded whole
    inline bool canPickRandom (int list) { return list == loungeSongs || list == keepers305 || list == googleDrive || list == webPage; }

    inline Result searchWholeList (int list, const String & title)
    {
        const Array<Match> all = wholeList(list);
        Result r = matchNames(all, title);
        r.failed = all.isEmpty();
        return r;
    }

    // ---- TW236: Chordie: its own song search (20 at a time): "Autumn Leaves - Frank Sinatra" ----
    inline String withoutThe (const String & title);
    inline Result searchChordie (const String & title)
    {
        Result r;
        auto get = [] (const String & q) {
            Array<Match> all;
            const String page = fetchText("https://www.chordie.com/search/?query=" + URL::addEscapeChars(q.trim(), true) + "&mode=song&size=20&offset=0");
            const String marker = "search-result-song-link\" href=\"";
            for (int at = 0; (at = page.indexOf(at, marker)) >= 0;) {
                at += marker.length();
                const String href = page.substring(at).upToFirstOccurrenceOf("\"", false, false);
                const String rest = page.substring(at, at + 1500);
                const String song = plainText(rest.fromFirstOccurrenceOf("><span", false, false).fromFirstOccurrenceOf(">", false, false).upToFirstOccurrenceOf("</span>", false, false));
                const String artist = plainText(rest.fromFirstOccurrenceOf("search-result-artist\">", false, false).upToFirstOccurrenceOf("</span>", false, false));
                if (song.isEmpty() || !href.startsWith("/")) continue;
                all.add({ artist.isNotEmpty() ? song + " - " + artist : song, "https://www.chordie.com" + href });
            }
            return all;
        };
        Array<Match> all = get(title);
        if (all.isEmpty() && withoutThe(title) != title.trim()) all = get(withoutThe(title));
        r = matchNames(all, title);
        // its search may find it by another spelling: still offer what it found
        if (r.matches.isEmpty()) { r.matches = all; r.matches.removeRange(12, jmax(0, all.size() - 12)); }
        r.failed = all.isEmpty() && r.matches.isEmpty();
        return r;
    }

    // ---- NJAMP: /search/<title> = [ { song, artist, path }, ... ] ----
    inline String withoutThe (const String & title)
    {
        const String t = title.trim();
        for (auto art : { "the ", "a ", "an " })
            if (t.startsWithIgnoreCase(art)) return t.substring((int) strlen(art)).trim();
        return t;
    }
    inline Result searchNjamp (const String & title)
    {
        Result r;
        String text = fetchText("https://njamp.us/search/" + URL::addEscapeChars(title.trim(), false));
        var v = JSON::parse(text);
        // nothing found: try again without "The" at the start
        if ((!v.isArray() || v.getArray()->isEmpty()) && withoutThe(title) != title.trim()) {
            text = fetchText("https://njamp.us/search/" + URL::addEscapeChars(withoutThe(title), false));
            v = JSON::parse(text);
        }
        if (!v.isArray()) { r.failed = text.isEmpty(); return r; }
        Array<Match> all;
        for (auto & s : *v.getArray()) {
            const String path = s.getProperty("path", "").toString();
            if (path.isEmpty()) continue;
            StringArray parts = StringArray::fromTokens(path, "/", "");
            for (auto & p : parts) p = URL::addEscapeChars(p, false);
            const String song = s.getProperty("song", "").toString().trim();
            const String artist = s.getProperty("artist", "").toString().trim();
            all.add({ artist.isNotEmpty() ? song + " - " + artist : song, "https://njamp.us/" + parts.joinIntoString("/") });
        }
        r = matchNames(all, title);
        // NJAMP's own search may find it by another spelling: still offer what it found
        if (r.matches.isEmpty()) { r.matches = all; r.matches.removeRange(12, jmax(0, all.size() - 12)); }
        return r;
    }

    // ---- Ultimate Guitar: the search page carries its results as JSON ("js-store") ----
    inline String unescapeHtml (String s)
    {
        return s.replace("&quot;", "\"").replace("&#039;", "'").replace("&lt;", "<").replace("&gt;", ">").replace("&amp;", "&");
    }
    // TW286: Ultimate Guitar Pro - your own charts open as the song's "Official" version (a chart with a track
    // for each instrument; only subscribers can see it). The link called for everyone stays the free one.
    inline std::atomic<bool> & ugPro() { static std::atomic<bool> b { false }; return b; }
    inline std::atomic<bool> & ugSonglists() { static std::atomic<bool> b { false }; return b; }   // TW296: its own tick box
    inline CriticalSection & officialLock() { static CriticalSection c; return c; }
    inline std::map<String, String> & officialFor() { static std::map<String, String> m; return m; }   // ".../tab/u2/bad-" -> its Official link ("" = has none)
    // the part of a chart link naming the artist and song: https://tabs.ultimate-guitar.com/tab/u2/bad-chords-57142 -> "u2/bad-"
    inline String ugSongPart (const String & url)
    {
        const String u = url.trim();
        if (! u.startsWithIgnoreCase("https://tabs.ultimate-guitar.com/tab/")) return {};
        const String path = u.fromFirstOccurrenceOf("/tab/", false, true).upToFirstOccurrenceOf("?", false, false);
        if (! path.containsChar('/')) return {};
        for (auto kind : { "-chords-", "-tabs-", "-bass-", "-ukulele-", "-power-", "-drums-", "-official-", "-guitar-pro-" })
            if (path.contains(kind)) return path.upToLastOccurrenceOf(kind, false, false).toLowerCase() + "-";
        return {};
    }
    inline void rememberOfficial (const var & results)
    {
        if (! results.isArray()) return;
        const ScopedLock sl(officialLock());
        std::map<String, int> votes;
        for (auto & t : *results.getArray()) {
            const String url = t["tab_url"].toString(), part = ugSongPart(url);
            if (part.isEmpty()) continue;
            if (t["type"].toString() == "Official") {
                const int v = (int) t["votes"];
                if (! votes.count(part) || v > votes[part]) { votes[part] = v; officialFor()[part] = url; }
            }
            else if (! officialFor().count(part)) officialFor()[part] = {};   // looked at: none (yet)
        }
    }
    inline Result searchUltimateGuitarOnce (const String & title, const String & artist = {});
    // TW319: "Drive by the Cars": the song, and the artist after the last "by" (or de / di / von / van / par),
    // ("" = no artist named). Only used if Ultimate Guitar has that song by an artist with that name
    // (so "Stand By Me" stays one title)
    inline bool splitArtist (const String & title, String & song, String & artist)
    {
        const String t = title.trim();
        int at = -1, len = 0;
        for (auto w : { " by ", " de ", " di ", " von ", " van ", " par " }) {
            const int i = t.toLowerCase().lastIndexOf(w);
            if (i > at) { at = i; len = (int) strlen(w); }
        }
        if (at <= 0) return false;
        song = t.substring(0, at).trim();
        artist = t.substring(at + len).trim();
        return song.isNotEmpty() && artist.isNotEmpty();
    }
    inline Result searchUltimateGuitar (const String & title)
    {
        String song, artist;
        if (splitArtist(title, song, artist)) {   // TW319
            Result byArtist = searchUltimateGuitarOnce(song, artist);
            if (byArtist.exact > 0) return byArtist;
            if (byArtist.closest && byArtist.matches.size() > 0) {   // (a spelling or an accent apart: "Bésame" / "Besame")
                byArtist.matches.removeRange(1, byArtist.matches.size());
                byArtist.exact = 1; byArtist.closest = false;
                return byArtist;
            }
        }
        Result r = searchUltimateGuitarOnce(title);
        // nothing found: try again without "The" at the start
        if (r.matches.isEmpty() && !r.failed && withoutThe(title) != title.trim()) r = searchUltimateGuitarOnce(withoutThe(title));
        return r;
    }
    // one page of Ultimate Guitar's search results (void = couldn't read it)
    inline var ultimateGuitarPage (const String & title, int pageNo)
    {
        URL u = URL("https://www.ultimate-guitar.com/search.php").withParameter("search_type", "title").withParameter("value", title.trim());
        if (pageNo > 1) u = u.withParameter("page", String(pageNo));
        const String page = fetchText(u.toString(true));
        const int start = page.indexOf("class=\"js-store\" data-content=\"");
        if (start < 0) return {};
        const int from = start + (int) strlen("class=\"js-store\" data-content=\"");
        const int end = page.indexOf(from, "\"");
        const var store = JSON::parse(unescapeHtml(page.substring(from, end)));
        const var results = store["store"]["page"]["data"]["results"];
        return results.isArray() ? results : var();
    }
    inline Result searchUltimateGuitarOnce (const String & title, const String & artist)
    {
        Result r;
        // TW319: the first 3 pages of results (all at once): a common title ("Drive") has the Cars, R.E.M. ... on pages 2 and 3
        auto p2 = std::async(std::launch::async, [title] { return ultimateGuitarPage(title, 2); });
        auto p3 = std::async(std::launch::async, [title] { return ultimateGuitarPage(title, 3); });
        const var first = ultimateGuitarPage(title, 1);
        const var second = p2.get(), third = p3.get();
        if (!first.isArray()) { r.failed = true; return r; }
        var results = Array<var>();   // TW321: an empty list, not nothing - no results at all used to crash here
        for (auto * pg : { &first, &second, &third })
            if (pg->isArray()) for (auto & t : *pg->getArray()) results.append(t);
        rememberOfficial(results);   // TW286
        const String wantArtist = simplify(withoutThe(artist));   // TW319 ("the Cars" = "Cars")

        // the most-voted "Chords" version of each song / artist
        struct Best { Match m; int votes = -1; double rating = 0.0; String song; };
        std::map<String, Best> best;
        StringArray order;
        for (auto & t : *results.getArray()) {
            if (t["type"].toString() != "Chords") continue;
            if (wantArtist.isNotEmpty() && simplify(withoutThe(t["artist_name"].toString())) != wantArtist) continue;   // TW319: that artist's only
            const String url = t["tab_url"].toString();
            if (!url.startsWith("https://tabs.ultimate-guitar.com/")) continue;   // not the paid "Pro" ones
            const String song = t["song_name"].toString().trim(), artist = t["artist_name"].toString().trim();
            const String key = simplify(song) + "|" + simplify(artist);
            const int votes = (int) t["votes"];
            const double rating = (double) t["rating"];
            auto & b = best[key];
            if (b.votes < 0) order.add(key);
            // the most votes; TW286: the same votes - the higher star rating
            if (votes > b.votes || (votes == b.votes && rating > b.rating)) { b.votes = votes; b.rating = rating; b.m = { song + " - " + artist, url }; b.song = song; }
        }
        const String q = norm(title);
        Array<Best> exact, other;
        for (auto & k : order) (norm(best[k].song) == q ? exact : other).add(best[k]);
        auto byVotes = [] (Array<Best> & a) {
            std::stable_sort(a.begin(), a.end(), [] (const Best & x, const Best & y) { return x.votes > y.votes; });
        };
        byVotes(exact); byVotes(other);
        // no song with that exact name: the closest name (a typo, "the" left out or added), if close enough
        if (exact.isEmpty() && !other.isEmpty()) {
            int bestIdx = -1; float bestScore = 0.0f;
            for (int i = 0; i < other.size(); ++i) {
                const float sc = likeness(q, norm(other.getReference(i).song));
                if (sc > bestScore + 0.001f) { bestScore = sc; bestIdx = i; }
            }
            r.closest = bestIdx >= 0 && bestScore >= closeEnough;
            // offered in a pop-up, the closest names first (TW142)
            std::stable_sort(other.begin(), other.end(), [&q] (const Best & x, const Best & y) {
                return likeness(q, norm(x.song)) > likeness(q, norm(y.song)) + 0.001f;
            });
        }
        for (auto & b : exact) r.matches.add(b.m);
        for (auto & b : other) r.matches.add(b.m);
        r.exact = exact.size();
        if (r.matches.size() > 12) r.matches.removeRange(12, r.matches.size() - 12);
        r.exact = jmin(r.exact, r.matches.size());   // (TW319: only the ones listed)
        return r;
    }

    // TW296: a chart from the Sonobus Lounge Songs, 305Keepers or NJAMP songlists (by its link)
    inline bool fromSonglistSite (const String & url)
    {
        const String u = url.trim().toLowerCase();
        return u.contains("ricksepulveda.com/") || u.contains("305keepers.com/") || u.contains("njamp.us/");
    }
    // TW296: with "Open ... on Ultimate Guitar" ticked, a Lounge / 305Keepers / NJAMP song opens (for you) on Ultimate Guitar:
    // with Pro ticked its Official version; otherwise (or none) its most popular Chords chart (the higher rating on a tie); if Ultimate
    // Guitar doesn't have the song, the songlist's own chart. Looked up once per song while SonobusTW is open.
    inline std::map<String, String> & ugForTitleSeen() { static std::map<String, String> m; return m; }   // "song|artist|pro" -> UG link ("" = none)
    inline void ugForTitle (const String & url, const String & name, std::function<void(const String &)> done)
    {
        String n = name.trim();
        if (n.upToFirstOccurrenceOf(" - ", false, false).trim().containsOnly("0123456789") && n.contains(" - ")) n = n.fromFirstOccurrenceOf(" - ", false, false);   // a set-list number first
        const String song = titlePartOf(n), artist = n.contains(" - ") ? n.fromFirstOccurrenceOf(" - ", false, false).trim() : String();
        if (song.isEmpty()) { done(url); return; }
        const String key = norm(song) + "|" + simplify(artist) + (ugPro() ? "|pro" : "");
        {
            const ScopedLock sl(officialLock());
            auto it = ugForTitleSeen().find(key);
            if (it != ugForTitleSeen().end()) {
                std::cout << "UGPRO \"" << song << "\": " << (it->second.isNotEmpty() ? "on Ultimate Guitar " + it->second : String("not on Ultimate Guitar - the songlist's chart")) << std::endl;
                done(it->second.isNotEmpty() ? it->second : url); return;
            }
        }
        Thread::launch([url, song, artist, key, done] {
            auto lookFor = [&] (const String & words) -> String {
                const String page = fetchText(URL("https://www.ultimate-guitar.com/search.php").withParameter("search_type", "title")
                                                                                                 .withParameter("value", words).toString(true));
                const int start = page.indexOf("class=\"js-store\" data-content=\"");
                if (start < 0) return {};
                const int from = start + (int) strlen("class=\"js-store\" data-content=\"");
                const var results = JSON::parse(unescapeHtml(page.substring(from, page.indexOf(from, "\""))))["store"]["page"]["data"]["results"];
                if (! results.isArray()) return {};
                rememberOfficial(results);
                String official, chords; int oVotes = -1, cVotes = -1; double cRating = 0.0;
                for (auto & t : *results.getArray()) {
                    const String u = t["tab_url"].toString(), type = t["type"].toString();
                    if (! u.startsWith("https://tabs.ultimate-guitar.com/")) continue;
                    const String s = t["song_name"].toString(), a = t["artist_name"].toString();
                    if (norm(s) != norm(song) && likeness(norm(song), norm(s)) < closeEnough) continue;   // another song
                    if (artist.isNotEmpty() && simplify(a) != simplify(artist) && ! simplify(a).contains(simplify(artist)) && ! simplify(artist).contains(simplify(a))
                        && likeness(simplify(artist), simplify(a)) < closeEnough) continue;   // another artist
                    const int v = (int) t["votes"];
                    if (type == "Official") { if (ugPro() && v > oVotes) { oVotes = v; official = u; } }
                    else if (type == "Chords") {
                        const double r = (double) t["rating"];
                        if (v > cVotes || (v == cVotes && r > cRating)) { cVotes = v; cRating = r; chords = u; }
                    }
                }
                return official.isNotEmpty() ? official : chords;
            };
            String use = lookFor(artist.isNotEmpty() ? song + " " + artist : song);
            if (use.isEmpty() && artist.isNotEmpty()) use = lookFor(song);   // (the title alone finds more)
            { const ScopedLock sl(officialLock()); ugForTitleSeen()[key] = use; }
            std::cout << "UGPRO looked up \"" << song << "\"" << (artist.isNotEmpty() ? " by " + artist : String()) << " on Ultimate Guitar: "
                      << (use.isEmpty() ? String("not there - the songlist's chart ") + url : (use.contains("-official-") ? "the Official version " : "no Official version - the Chords chart ") + use) << std::endl;
            const String chosen = use.isNotEmpty() ? use : url;
            MessageManager::callAsync([chosen, done] { done(chosen); });
        });
    }

    // TW286: your own link for a chart: with Ultimate Guitar Pro ticked, the song's Official version (looked
    // up once on Ultimate Guitar if this song's search wasn't seen); otherwise the link as it is
    inline void personalLink (const String & url, const String & title, std::function<void(const String &)> done)
    {
        if (ugSonglists() && fromSonglistSite(url)) { ugForTitle(url, title, done); return; }   // TW296
        const String part = ugPro() ? ugSongPart(url) : String();
        if (part.isEmpty() || url.contains("-official-")) { done(url); return; }
        {
            const ScopedLock sl(officialLock());
            auto it = officialFor().find(part);
            if (it != officialFor().end()) {   // seen in a search (its Official version, or it has none)
                std::cout << "UGPRO your chart: " << (it->second.isNotEmpty() ? "the Official version " + it->second : String("no Official version - as it is")) << std::endl;
                done(it->second.isNotEmpty() ? it->second : url); return;
            }
        }
        // not seen yet: search Ultimate Guitar for "song artist" (from the link) and look for its Official version
        const String song = part.fromFirstOccurrenceOf("/", false, false).replaceCharacter('-', ' ').trim();
        const String artist = part.upToFirstOccurrenceOf("/", false, false).replaceCharacter('-', ' ').trim();
        Thread::launch([url, part, song, artist, done] {
            const String page = fetchText(URL("https://www.ultimate-guitar.com/search.php").withParameter("search_type", "title")
                                                                                             .withParameter("value", song + " " + artist).toString(true));
            const int start = page.indexOf("class=\"js-store\" data-content=\"");
            if (start >= 0) {
                const int from = start + (int) strlen("class=\"js-store\" data-content=\"");
                rememberOfficial(JSON::parse(unescapeHtml(page.substring(from, page.indexOf(from, "\""))))["store"]["page"]["data"]["results"]);
            }
            String use = url;
            {
                const ScopedLock sl(officialLock());
                auto it = officialFor().find(part);
                if (it != officialFor().end() && it->second.isNotEmpty()) use = it->second;
                else officialFor()[part] = {};   // none: don't look again this session
            }
            std::cout << "UGPRO looked up \"" << song << "\" by " << artist << ": " << (use != url ? "the Official version " + use : String("no Official version - the chart as it is")) << std::endl;
            MessageManager::callAsync([use, done] { done(use); });
        });
    }

    // TW173: a better spelling of a title, from your song history and the Lounge Songs / 305Keepers
    // lists ("Wondrwall" -> "Wonderwall"); empty if nothing is close. (Off the message thread: may download.)
    inline String spellingFor (const String & title, const Array<Match> & history)
    {
        Array<Match> words;
        words.addArray(history);
        words.addArray(wholeList(loungeSongs));
        words.addArray(wholeList(keepers305));
        const String q = norm(title);
        const StringArray qWords = wordsOf(title);
        String best;
        float bestScore = 0.0f;
        for (auto & m : words) {
            const String t = titlePartOf(m.title);
            if (norm(t) == q) return {};   // spelled like a known song already
            const float sc = jmax(likeness(q, norm(t)), wordLikeness(qWords, wordsOf(t)));
            if (sc > bestScore) { bestScore = sc; best = t; }
        }
        return bestScore >= 0.7f ? best : String();
    }

    // TW173: Ultimate Guitar / NJAMP found nothing (a typo): try a better spelling, then the longer
    // words one by one, and offer what comes back, the closest first
    inline Result retrySearch (const String & title, const Array<Match> & history, std::function<Result (const String &)> search)
    {
        Result r;
        const String better = spellingFor(title, history);
        if (better.isNotEmpty()) {
            std::cout << "SONGSEARCH trying the spelling \"" << better << "\"" << std::endl;
            r = search(better);
            if (!r.matches.isEmpty()) { r.exact = 0; return r; }
        }
        StringArray longWords;
        for (auto & w : wordsOf(title)) if (w.length() >= 4) longWords.add(w);
        std::stable_sort(longWords.begin(), longWords.end(), [] (const String & x, const String & y) { return x.length() > y.length(); });
        Array<Match> all;
        for (int i = 0; i < jmin(3, longWords.size()); ++i) {
            const Result one = search(longWords[i]);
            for (auto & m : one.matches) if (!all.contains(m)) all.add(m);
        }
        if (all.isEmpty()) return r;
        r = matchNames(all, title);
        if (r.matches.isEmpty()) { r.matches = all; if (r.matches.size() > 10) r.matches.removeRange(10, r.matches.size() - 10); }
        r.exact = jmin(r.exact, 1);
        return r;
    }

    // ---- TW182: Google Drive folders ----
    // the folder in a Drive link ("" if it isn't a folder link):
    // drive.google.com/drive/folders/<id>, .../drive/u/0/folders/<id>, ...?id=<id> (open / embeddedfolderview)
    inline String driveFolderId (const String & link)
    {
        const String l = link.trim();
        if (!l.containsIgnoreCase("drive.google.com")) return {};
        String id;
        if (l.contains("/folders/")) id = l.fromFirstOccurrenceOf("/folders/", false, false);
        else if (l.containsIgnoreCase("folderview") || l.containsIgnoreCase("/open")) id = l.fromFirstOccurrenceOf("id=", false, false);
        id = id.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("&", false, false)
               .upToFirstOccurrenceOf("/", false, false).upToFirstOccurrenceOf("#", false, false).trim();
        return id.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") && id.length() >= 10 ? id : String();
    }
    // TW185: the resource key in a Drive link ("...resourcekey=0-GGhU6..."): older shared folders and
    // files only open with it ("" if there's none)
    inline String driveResourceKey (const String & link)
    {
        const String k = link.fromFirstOccurrenceOf("resourcekey=", false, true).upToFirstOccurrenceOf("&", false, false)
                             .upToFirstOccurrenceOf("#", false, false).trim();
        return k.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") ? k : String();
    }
    inline String driveFolderUrl (const String & id, const String & key = {})
    {
        return "https://drive.google.com/drive/folders/" + id + (key.isNotEmpty() ? "?resourcekey=" + key : String());
    }

    // a Drive file name as a song: "(#3) Downside Up.pdf" -> "Downside Up"
    inline String driveSongName (const String & file)
    {
        String n = file.trim();
        const String ext = n.fromLastOccurrenceOf(".", false, false);
        if (n.contains(".") && ext.length() >= 2 && ext.length() <= 5 && ext.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"))
            n = n.upToLastOccurrenceOf(".", false, false);
        if (n.startsWith("(#") && n.contains(")")) n = n.fromFirstOccurrenceOf(")", false, false);   // a set-list number
        n = n.replaceCharacter('_', ' ');   // TW185: "400yearsAgo_DavisWalterJr_C" -> "400yearsAgo DavisWalterJr C"
        while (n.contains("  ")) n = n.replace("  ", " ");
        n = n.trim();
        return n.isNotEmpty() ? n.substring(0, 120) : file.trim().substring(0, 120);
    }

    // a folder's songs (files) and folders, from Google's simple folder page (no sign-in).
    // Files are in the folder's own order, numbers sorted as numbers ("(#2)" before "(#10)").
    inline DriveListing driveListing (const String & folderId, const String & key)
    {
        DriveListing d;
        if (folderId.isEmpty()) return d;
        const String page = fetchText("https://drive.google.com/embeddedfolderview?id=" + folderId + (key.isNotEmpty() ? "&resourcekey=" + key : String()));
        if (!page.contains("flip-entry")) return d;
        d.ok = true;
        d.name = unescapeHtml(page.fromFirstOccurrenceOf("<title>", false, false).upToFirstOccurrenceOf("</title>", false, false).replace("&#39;", "'")).trim().substring(0, 60);
        struct Entry { String raw; Match m; };
        std::vector<Entry> files;
        int pos = 0;
        while ((pos = page.indexOf(pos, "class=\"flip-entry\"")) >= 0) {
            const int next = page.indexOf(pos + 10, "class=\"flip-entry\"");
            const String entry = page.substring(pos, next < 0 ? page.length() : next);
            pos = next < 0 ? page.length() : next;
            const String href = entry.fromFirstOccurrenceOf("href=\"", false, false).upToFirstOccurrenceOf("\"", false, false).replace("&amp;", "&");
            const String raw = unescapeHtml(entry.fromFirstOccurrenceOf("flip-entry-title\">", false, false).upToFirstOccurrenceOf("<", false, false).replace("&#39;", "'")).trim();
            if (raw.isEmpty() || !href.startsWithIgnoreCase("http")) continue;
            const String sub = driveFolderId(href);
            if (sub.isNotEmpty()) { d.folders.add({ raw.substring(0, 120), driveFolderUrl(sub, driveResourceKey(href)) }); continue; }
            // the file's own link, keeping its resource key if it has one (TW185)
            const String fileKey = driveResourceKey(href);
            const String fileUrl = href.upToFirstOccurrenceOf("?", false, false) + (fileKey.isNotEmpty() ? "?resourcekey=" + fileKey : String());
            files.push_back({ raw, { driveSongName(raw), fileUrl } });
        }
        std::stable_sort(files.begin(), files.end(), [] (const Entry & a, const Entry & b) { return a.raw.compareNatural(b.raw) < 0; });
        for (auto & e : files) d.files.add(e.m);
        return d;
    }

    // TW235: docs.google.com/spreadsheets/d/<id>/... -> <id> ("" if it isn't a Google Sheet)
    inline String sheetId (const String & link)
    {
        const String t = link.trim();
        if (!t.containsIgnoreCase("docs.google.com/spreadsheets/d/")) return {};
        const String id = t.fromFirstOccurrenceOf("/spreadsheets/d/", false, true).upToFirstOccurrenceOf("/", false, false)
                           .upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
        return id.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") && id.length() > 10 ? id : String();
    }
    // TW235: a shared Google Sheet as a songlist: every chart linked in a cell (Google Drive files,
    // PDFs; not videos). The song's name is the cell's text; a cell with several linked versions,
    // e.g. "29 North (C, Bb)" with C and Bb linked, gives "29 North (C)" and "29 North (Bb)".
    // All the sheet's tabs are read (up to 20).
    inline PageListing sheetListing (const String & id)
    {
        PageListing l;
        const String base = "https://docs.google.com/spreadsheets/d/" + id;
        const String top = fetchText(base + "/htmlview");
        if (top.isEmpty()) return l;
        l.name = plainText(top.fromFirstOccurrenceOf("<title>", false, true).upToFirstOccurrenceOf("</title>", false, true))
                    .upToLastOccurrenceOf(" - Google", false, false).trim().substring(0, 60);
        if (l.name.isEmpty()) l.name = "Google Sheet";
        StringArray gids;
        for (int at = 0; (at = top.indexOf(at, "gid=")) >= 0;) {
            at += 4;
            const String g = top.substring(at).initialSectionContainingOnly("0123456789");
            if (g.isNotEmpty()) gids.addIfNotAlreadyThere(g);
        }
        if (gids.isEmpty()) gids.add("0");
        auto chartLink = [] (String href) -> String {
            href = href.replace("&amp;", "&");
            if (href.containsIgnoreCase("google.com/url?")) href = URL::removeEscapeChars(href.fromFirstOccurrenceOf("q=", false, false).upToFirstOccurrenceOf("&", false, false));
            if (!href.startsWithIgnoreCase("http")) return {};
            const String lower = href.toLowerCase();
            if (lower.contains("youtu") || lower.contains("/drive/folders/")) return {};
            const bool chart = lower.contains("drive.google.com/file/d/") || lower.contains("drive.google.com/open?id=")
                            || lower.contains("docs.google.com/document/") || lower.upToFirstOccurrenceOf("?", false, false).endsWith(".pdf");
            if (!chart) return {};
            // a Drive file's own link, keeping its resource key if it has one
            if (lower.contains("drive.google.com/file/d/")) {
                const String key = driveResourceKey(href);
                return href.upToFirstOccurrenceOf("?", false, false) + (key.isNotEmpty() ? "?resourcekey=" + key : String());
            }
            return href;
        };
        StringArray seen;
        for (int t = 0; t < jmin(20, gids.size()); ++t) {
            const String page = gids.size() == 1 && gids[0] == "0" && top.contains("<td") ? top
                              : fetchText(base + "/htmlview/sheet?headers=true&gid=" + gids[t]);
            if (page.isEmpty()) continue;
            l.ok = true;
            for (int at = 0; (at = page.indexOf(at, "<td")) >= 0;) {
                const int end = page.indexOf(at, "</td>");
                if (end < 0) break;
                const String cell = page.substring(at, end);
                at = end;
                if (!cell.contains("<a ")) continue;
                // the cell's links that are charts, and their text
                StringArray urls, texts;
                for (int a = 0; (a = cell.indexOf(a, "<a ")) >= 0;) {
                    const int close = cell.indexOf(a, "</a>");
                    if (close < 0) break;
                    const String anchor = cell.substring(a, close);
                    a = close;
                    const String url = chartLink(anchor.fromFirstOccurrenceOf("href=\"", false, false).upToFirstOccurrenceOf("\"", false, false));
                    if (url.isEmpty()) continue;
                    urls.add(url);
                    texts.add(plainText(anchor.fromFirstOccurrenceOf(">", false, false)).trimCharactersAtStart("(,; ").trimCharactersAtEnd("),; "));   // ("(C," -> "C")
                }
                if (urls.isEmpty()) continue;
                const String text = plainText(cell.fromFirstOccurrenceOf(">", false, false));
                // "29 North (C, Bb)" -> "29 North"
                const String name = text.contains("(") ? text.upToFirstOccurrenceOf("(", false, false).trim() : text;
                for (int i = 0; i < urls.size(); ++i) {
                    String title = texts[i];
                    if (texts[i].isEmpty() || texts[i] == text) title = text.isNotEmpty() ? text : texts[i];
                    else if (name.isNotEmpty() && texts[i].length() <= 12 && !texts[i].equalsIgnoreCase(name)) title = name + " (" + texts[i] + ")";   // a version: "C", "Bb", "Bb 2nd"
                    else if (texts[i].length() <= 12 && name.isNotEmpty()) title = name;
                    title = title.trim().substring(0, 120);
                    if (title.isEmpty() || seen.contains(urls[i])) continue;
                    seen.add(urls[i]);
                    l.files.add({ title, urls[i] });
                }
            }
        }
        return l;
    }

    // TW232: a folder's charts plus the charts in the folders inside it (and inside those), for a
    // saved songlist. Up to 3 levels down, 100 folders and 3000 charts. A song name found in more
    // than one folder gets its folder's name after it, e.g. "Blue Bossa (Set 2)".
    inline DriveListing driveListingWithInside (const String & folderId, const String & key)
    {
        DriveListing top = driveListing(folderId, key);
        if (!top.ok || top.folders.isEmpty()) return top;
        struct Found { Match m; String folder; };
        std::vector<Found> all;
        for (auto & m : top.files) all.push_back({ m, {} });
        struct Todo { Match folder; int level; };
        std::vector<Todo> todo;
        for (auto & f : top.folders) todo.push_back({ f, 1 });
        int foldersRead = 0;
        for (size_t i = 0; i < todo.size() && foldersRead < 100 && all.size() < 3000; ++i) {
            const auto t = todo[i];
            const auto d = driveListing(driveFolderId(t.folder.url), driveResourceKey(t.folder.url));
            ++foldersRead;
            if (!d.ok) continue;
            for (auto & m : d.files) { if (all.size() >= 3000) break; all.push_back({ m, t.folder.title }); }
            if (t.level < 3) for (auto & f : d.folders) todo.push_back({ f, t.level + 1 });
        }
        std::map<String, int> seen;
        for (auto & f : all) seen[f.m.title.toLowerCase()]++;
        top.files.clear();
        for (auto & f : all) {
            Match m = f.m;
            if (seen[m.title.toLowerCase()] > 1 && f.folder.isNotEmpty()) m.title << " (" << f.folder << ")";
            top.files.add(m);
        }
        top.folders.clear();
        return top;
    }

    // looks the title up in a list (in the background); done is called on the message thread.
    // history: songs called before (TW173: used for spelling and Real Book suggestions)
    inline void find (int list, const String & title, std::function<void (const Result &)> done, Array<Match> history = {})
    {
        if (list == realBook) {
            // realbook.site turns away automated lookups: suggest close names from your song history
            Result r;
            const Result fromHistory = matchNames(history, title);
            if (fromHistory.exact >= 1) {
                r.matches.add({ fromHistory.matches.getReference(0).title, {} });
                r.exact = 1;
            }
            else {
                for (auto & m : fromHistory.matches)
                    if (jmax(likeness(norm(title), norm(m.title)), wordLikeness(wordsOf(title), wordsOf(m.title))) >= 0.6f)
                        r.matches.add({ m.title, {} });
                if (r.matches.isEmpty()) { r.matches.add({ title.trim(), {} }); r.exact = 1; }   // nothing to suggest: as typed
            }
            for (auto & m : r.matches) RealBook::resolve(m.title, 0, [&m] (const String & url) { m.url = url; });
            done(r);
            return;
        }
        Thread::launch([list, title, done, history] {
            Result r = list == ultimateGuitar ? searchUltimateGuitar(title)
                     : list == njamp ? searchNjamp(title)
                     : list == webPage && isChordie(chosenPageUrl()) ? searchChordie(title)   // TW236
                     : searchWholeList(list, title);
            if ((list == ultimateGuitar || list == njamp) && r.matches.isEmpty() && !r.failed)
                r = retrySearch(title, history, [list] (const String & t) { return list == ultimateGuitar ? searchUltimateGuitar(t) : searchNjamp(t); });
            MessageManager::callAsync([r, done] { done(r); });
        });
    }

    // calls a found song for everyone: the card, the chat line with the chart link, and the
    // chart pops up for everyone on SonobusTW (TW140+)
    inline void callFound (SonobusAudioProcessor & proc, int list, const Match & m, SonobusAudioProcessor::SongCard c)
    {
        c.title = m.title.substring(0, 120);
        c.openAll = true;
        if (list == realBook) { c.jazz = true; c.chartUrl = m.url; c.link = {}; }   // everyone opens it in their own key
        else c.link = m.url;
        proc.callSong(c);
    }
}
