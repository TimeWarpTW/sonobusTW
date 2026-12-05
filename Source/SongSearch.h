// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW140): look a song title up in a song list (Song window > "Search in"), so the
// song can be called with its chart, and the chart pops up for everyone.
//   Ultimate Guitar       - its search page; the "Chords" version with the most votes (no Pro)
//   Sonobus Lounge Songs  - the chart PDFs in the Lounge page's Songs folder
//   305Keepers            - 305Keepers' song list
//   NJAMP                 - NJAMP's song search
//   Real Book             - realbook.site (jazz: everyone opens it in their own key)
// The lookups run in the background; the answer comes back on the message thread.

#pragma once

#include <JuceHeader.h>
#include "RealBook.h"
#include "LoungeSongsWindow.h"

namespace SongSearch
{
    enum List { ultimateGuitar = 0, loungeSongs = 1, keepers305 = 2, njamp = 3, realBook = 4, numLists = 5 };

    inline String listName (int list)
    {
        switch (list) {
            case loungeSongs: return "Sonobus Lounge Songs";
            case keepers305:  return "305Keepers";
            case njamp:       return "NJAMP";
            case realBook:    return "Real Book (jazz)";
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
    struct ListCache { CriticalSection lock; Array<Match> items; double at = 0.0; };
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

    // the whole song list (Lounge Songs or 305Keepers), downloaded or from the 10-minute cache.
    // (call it off the message thread: it may download)
    inline Array<Match> wholeList (int list)
    {
        auto & c = cacheFor(list);
        Array<Match> all;
        {
            const ScopedLock sl(c.lock);
            if (c.items.size() > 0 && Time::getMillisecondCounterHiRes() - c.at < 600000.0) all = c.items;
        }
        if (all.isEmpty()) {
            all = list == loungeSongs ? loungeAll() : keepersAll();
            const ScopedLock sl(c.lock);
            c.items = all;
            c.at = Time::getMillisecondCounterHiRes();
        }
        return all;
    }
    // TW170: Random pick works with the lists that can be downloaded whole
    inline bool canPickRandom (int list) { return list == loungeSongs || list == keepers305; }

    inline Result searchWholeList (int list, const String & title)
    {
        const Array<Match> all = wholeList(list);
        Result r = matchNames(all, title);
        r.failed = all.isEmpty();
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
    inline Result searchUltimateGuitarOnce (const String & title);
    inline Result searchUltimateGuitar (const String & title)
    {
        Result r = searchUltimateGuitarOnce(title);
        // nothing found: try again without "The" at the start
        if (r.matches.isEmpty() && !r.failed && withoutThe(title) != title.trim()) r = searchUltimateGuitarOnce(withoutThe(title));
        return r;
    }
    inline Result searchUltimateGuitarOnce (const String & title)
    {
        Result r;
        const String page = fetchText(URL("https://www.ultimate-guitar.com/search.php").withParameter("search_type", "title")
                                                                                         .withParameter("value", title.trim()).toString(true));
        const int start = page.indexOf("class=\"js-store\" data-content=\"");
        if (start < 0) { r.failed = true; return r; }
        const int from = start + (int) strlen("class=\"js-store\" data-content=\"");
        const int end = page.indexOf(from, "\"");
        const var store = JSON::parse(unescapeHtml(page.substring(from, end)));
        const var results = store["store"]["page"]["data"]["results"];
        if (!results.isArray()) { r.failed = true; return r; }

        // the most-voted "Chords" version of each song / artist
        struct Best { Match m; int votes = -1; String song; };
        std::map<String, Best> best;
        StringArray order;
        for (auto & t : *results.getArray()) {
            if (t["type"].toString() != "Chords") continue;
            const String url = t["tab_url"].toString();
            if (!url.startsWith("https://tabs.ultimate-guitar.com/")) continue;   // not the paid "Pro" ones
            const String song = t["song_name"].toString().trim(), artist = t["artist_name"].toString().trim();
            const String key = simplify(song) + "|" + simplify(artist);
            const int votes = (int) t["votes"];
            auto & b = best[key];
            if (b.votes < 0) order.add(key);
            if (votes > b.votes) { b.votes = votes; b.m = { song + " - " + artist, url }; b.song = song; }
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
        return r;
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
