// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW301): charts from a file on your computer (a PDF or a picture dropped in the Call a Song window).
//
// - The chart is kept in memory only (never written to a file on anyone's computer), under an id made from
//   its contents (MD5, 32 hex characters). The called song's card carries that id ("ci") and its kind ("ct").
// - Other SonobusTW players ask the caller for it, and it comes in pieces through the room as hidden chat
//   messages (each well under a network packet), with missing pieces asked for again:
//     twcn  ci=<id> cm=<missing: "all" or "3-7.12">     a player asks the holder (to: the holder)
//     twcb  ci=<id> cn=<base64 name> ct=<pdf|img> cs=<bytes> cc=<pieces>   the holder: what's coming
//     twcp  ci=<id> cx=<piece> cd=<base64 bytes>                           the holder: one piece
//   A chart is only taken if it was asked for, is at most maxBytes, and its contents match its id.
// - It's shown "view only": a page served from this computer only (127.0.0.1), that draws the pages as
//   pictures - no download, print or save. A received chart is forgotten when the next song is called.

#pragma once

#include <JuceHeader.h>
#include <map>
#include <set>
#include <deque>

namespace TwCharts
{
    constexpr int maxBytes = 5 * 1024 * 1024;   // a chart file is at most 5 MB
    constexpr int pieceBytes = 2400;            // (base64: 3200 characters - a chat message stays under 4 KB)

    inline bool isId (const String & s) { return s.length() == 32 && s.containsOnly("0123456789abcdef"); }

    // the kinds of file that can be dropped
    inline bool isChartFile (const File & f)
    {
        const String e = f.getFileExtension().toLowerCase();
        return f.existsAsFile() && (e == ".pdf" || e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".gif" || e == ".heic" || e == ".heif");
    }

    inline String mimeOf (const MemoryBlock & d)
    {
        auto * b = static_cast<const uint8 *> (d.getData());
        const size_t n = d.getSize();
        if (n > 4 && memcmp(b, "%PDF", 4) == 0) return "application/pdf";
        if (n > 8 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G') return "image/png";
        if (n > 3 && b[0] == 0xff && b[1] == 0xd8 && b[2] == 0xff) return "image/jpeg";
        if (n > 6 && memcmp(b, "GIF8", 4) == 0) return "image/gif";
        return {};
    }

    struct Chart { String name, type; MemoryBlock data; bool mine = false; int64 used = 0; };

    // one chart coming in
    struct Incoming {
        String from, name, type;
        int size = 0, count = 0, got = 0;
        MemoryBlock data;
        std::vector<bool> have;
        uint32 lastHeard = 0, lastAsked = 0;
        int asks = 0;
        bool begun = false;
    };

    // one chart going out to one player: the pieces still to send
    struct Outgoing { String to, id; std::vector<int> pieces; bool sendBegin = true; };

    class Store : private Timer, private Thread
    {
    public:
        Store() : Thread("SonobusTW charts page") {}
        ~Store() override { shutdown(); }
        void shutdown() { stopTimer(); stopServer(); sendHidden = nullptr; }   // (the processor, when it goes)

        // set by the processor: send a hidden chat message to one player (tags only)
        std::function<void(const String & to, const String & tags)> sendHidden;

        // ---------------- your own chart from a file ----------------
        // reads the file (an iPhone HEIC photo is turned into a JPG first); returns the chart's id, or "" and why not
        String addFile (const File & f, String & error, String & name)
        {
            error.clear();
            name = f.getFileNameWithoutExtension().replaceCharacter('_', ' ').trim();
            while (name.contains("  ")) name = name.replace("  ", " ");
            if (! isChartFile(f)) { error = TRANS("Only PDF and picture files (PDF, PNG, JPG, GIF, HEIC) can be used as a chart."); return {}; }
            if (f.getSize() > (int64) maxBytes * 4) { error = TRANS("That file is too big for a chart (5 MB at most)."); return {}; }
            MemoryBlock d;
            const String ext = f.getFileExtension().toLowerCase();
            if (ext == ".heic" || ext == ".heif") {
               #if JUCE_MAC
                const File tmp = File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("sbtw-chart", ".jpg");
                ChildProcess p;
                if (p.start(StringArray { "/usr/bin/sips", "-s", "format", "jpeg", "-s", "formatOptions", "80", f.getFullPathName(), "--out", tmp.getFullPathName() }))
                    p.waitForProcessToFinish(20000);
                tmp.loadFileAsData(d);
                tmp.deleteFile();
               #endif
                if (d.getSize() == 0) { error = TRANS("That iPhone photo (HEIC) couldn't be turned into a picture - save it as a JPG first."); return {}; }
            }
            else if (! f.loadFileAsData(d)) { error = TRANS("That file couldn't be read."); return {}; }
            if ((int) d.getSize() > maxBytes) { error = TRANS("That file is too big for a chart (5 MB at most)."); return {}; }
            const String mime = mimeOf(d);
            if (mime.isEmpty()) { error = TRANS("That file isn't a PDF or a picture SonobusTW can show."); return {}; }
            const String id = MD5(d).toHexString();
            {
                const ScopedLock sl(lock);
                auto & c = charts[id];
                c.name = name; c.type = mime == "application/pdf" ? "pdf" : "img"; c.data = d; c.mine = true; c.used = Time::currentTimeMillis();
                trim();
            }
            std::cout << "TWCHART added from a file: \"" << name << "\" (" << mime << ", " << (int) d.getSize() << " bytes) id " << id << std::endl;
            return id;
        }

        // TW310: a chart fetched from the web (a shared Google Drive file); returns its id, or "" if it isn't a PDF or picture
        String addData (const MemoryBlock & d, const String & name)
        {
            if (d.getSize() == 0 || (int) d.getSize() > maxBytes) return {};
            const String mime = mimeOf(d);
            if (mime.isEmpty()) return {};
            const String id = MD5(d).toHexString();
            {
                const ScopedLock sl(lock);
                auto & c = charts[id];
                c.name = name; c.type = mime == "application/pdf" ? "pdf" : "img"; c.data = d; c.mine = true; c.used = Time::currentTimeMillis();
                trim();
            }
            std::cout << "TWCHART added from the web: \"" << name << "\" (" << mime << ", " << (int) d.getSize() << " bytes) id " << id << std::endl;
            return id;
        }

        bool has (const String & id) const { const ScopedLock sl(lock); return charts.count(id) > 0; }
        String typeOf (const String & id) const { const ScopedLock sl(lock); auto it = charts.find(id); return it == charts.end() ? String() : it->second.type; }
        bool getData (const String & id, MemoryBlock & out, String & mime) const
        {
            const ScopedLock sl(lock);
            auto it = charts.find(id);
            if (it == charts.end()) return false;
            out = it->second.data;
            mime = mimeOf(out);
            return true;
        }

        // ---------------- the view-only page (this computer only) ----------------
        String viewerUrl (const String & id, const String & title)
        {
            if (! startServer()) return {};
            return "http://127.0.0.1:" + String(port.load()) + "/v/" + token + "/" + id + "?t=" + URL::addEscapeChars(title, true);
        }
        static bool isViewerUrl (const String & url, String & id)
        {
            if (! url.startsWith("http://127.0.0.1:") || ! url.contains("/v/")) return false;
            id = url.fromLastOccurrenceOf("/", false, false).upToFirstOccurrenceOf("?", false, false);
            return isId(id);
        }

        // ---------------- when a chart is here ----------------
        // runs f (on the message thread) as soon as the chart is here - now, if it already is
        void whenReady (const String & id, std::function<void()> f)
        {
            if (has(id)) { f(); return; }
            const ScopedLock sl(lock);
            waitingFor[id].push_back(std::move(f));
        }

        // ---------------- from the room ----------------
        // a song card with a chart we don't have: ask the caller for it (from any thread)
        void want (const String & id, const String & from)
        {
            if (! isId(id) || from.isEmpty() || has(id)) return;
            {
                const ScopedLock sl(lock);
                auto & in = incoming[id];
                if (in.from.isNotEmpty() && in.from == from) return;   // already asked
                in = Incoming();
                in.from = from;
            }
            std::cout << "TWCHART asking " << from << " for chart " << id << std::endl;
            askNow(id);
            startTimerIfNeeded();
        }

        // a new song was called (not the one with this chart): charts others sent are forgotten
        void forgetReceivedExcept (const String & keepId)
        {
            int gone = 0;
            const ScopedLock sl(lock);
            for (auto it = charts.begin(); it != charts.end();) {
                if (! it->second.mine && it->first != keepId) { it = charts.erase(it); ++gone; } else ++it;
            }
            for (auto it = incoming.begin(); it != incoming.end();) it = it->first != keepId ? incoming.erase(it) : std::next(it);
            for (auto it = waitingFor.begin(); it != waitingFor.end();) it = it->first != keepId ? waitingFor.erase(it) : std::next(it);
            if (gone > 0) std::cout << "TWCHART forgot " << gone << " chart(s) sent by others (a new song was called)" << std::endl;
        }

        // the hidden chart messages (from the network thread). from: the sender's name in the room
        void handleMessage (const String & from, const StringArray & tags)
        {
            auto value = [&tags] (const char * prefix) { for (auto & t : tags) if (t.startsWith(prefix)) return t.substring((int) strlen(prefix)); return String(); };
            const String id = value("ci=");
            if (! isId(id) || from.isEmpty()) return;
            if (tags.contains("twcn")) { queueSend(from, id, value("cm=")); return; }
            if (tags.contains("twcb")) {
                MemoryOutputStream nm; Base64::convertFromBase64(nm, value("cn="));
                const int size = value("cs=").getIntValue(), count = value("cc=").getIntValue();
                const String type = value("ct=");
                const ScopedLock sl(lock);
                auto it = incoming.find(id);
                if (it == incoming.end() || it->second.from != from) return;   // not asked for (or not from them)
                if (size <= 0 || size > maxBytes || count != (size + pieceBytes - 1) / pieceBytes || (type != "pdf" && type != "img")) return;
                auto & in = it->second;
                if (! in.begun || in.size != size) {
                    in.begun = true; in.size = size; in.count = count; in.got = 0; in.type = type;
                    in.name = nm.toUTF8().substring(0, 120);
                    in.data.setSize((size_t) size, true);
                    in.have.assign((size_t) count, false);
                }
                in.lastHeard = Time::getMillisecondCounter();
                return;
            }
            if (tags.contains("twcp")) {
                const int index = value("cx=").getIntValue();
                MemoryOutputStream piece;
                if (! Base64::convertFromBase64(piece, value("cd="))) return;
                bool done = false;
                {
                    const ScopedLock sl(lock);
                    auto it = incoming.find(id);
                    if (it == incoming.end() || it->second.from != from || ! it->second.begun) return;
                    auto & in = it->second;
                    if (index < 0 || index >= in.count || in.have[(size_t) index]) return;
                    const int at = index * pieceBytes, want = jmin(pieceBytes, in.size - at);
                    if ((int) piece.getDataSize() != want) return;
                    in.data.copyFrom(piece.getData(), at, (size_t) want);
                    in.have[(size_t) index] = true;
                    ++in.got;
                    in.lastHeard = Time::getMillisecondCounter();
                    done = in.got == in.count;
                }
                if (done) finish(id);
            }
        }

    private:
        CriticalSection lock;
        std::map<String, Chart> charts;
        std::map<String, Incoming> incoming;
        std::map<String, std::vector<std::function<void()>>> waitingFor;
        std::deque<Outgoing> outgoing;

        void trim()   // (lock held) at most 20 charts / 80 MB: the oldest go
        {
            for (;;) {
                size_t total = 0;
                for (auto & kv : charts) total += kv.second.data.getSize();
                if (charts.size() <= 20 && total <= (size_t) 80 * 1024 * 1024) return;
                auto oldest = charts.begin();
                for (auto it = charts.begin(); it != charts.end(); ++it) if (it->second.used < oldest->second.used) oldest = it;
                charts.erase(oldest);
            }
        }

        void startTimerIfNeeded() { MessageManager::callAsync([this] { if (! isTimerRunning()) startTimer(20); }); }

        // ask the holder for the pieces we're missing ("all" before we know what's coming)
        void askNow (const String & id)
        {
            String to, missing;
            {
                const ScopedLock sl(lock);
                auto it = incoming.find(id);
                if (it == incoming.end()) return;
                auto & in = it->second;
                to = in.from;
                in.lastAsked = Time::getMillisecondCounter();
                ++in.asks;
                if (! in.begun) missing = "all";
                else {
                    for (int i = 0; i < in.count && missing.length() < 2800; ++i) {
                        if (in.have[(size_t) i]) continue;
                        int j = i;
                        while (j + 1 < in.count && ! in.have[(size_t) j + 1]) ++j;
                        if (missing.isNotEmpty()) missing << ".";
                        missing << i; if (j > i) missing << "-" << j;
                        i = j;
                    }
                }
            }
            if (sendHidden && to.isNotEmpty()) sendHidden(to, "twcn,ci=" + id + ",cm=" + missing);
        }

        // someone asked us for a chart (or some of its pieces)
        void queueSend (const String & to, const String & id, const String & missing)
        {
            int count = 0;
            {
                const ScopedLock sl(lock);
                auto it = charts.find(id);
                if (it == charts.end()) { std::cout << "TWCHART " << to << " asked for a chart we don't have" << std::endl; return; }
                count = ((int) it->second.data.getSize() + pieceBytes - 1) / pieceBytes;
                Outgoing o; o.to = to; o.id = id;
                if (missing == "all" || missing.isEmpty()) { for (int i = 0; i < count; ++i) o.pieces.push_back(i); }
                else {
                    o.sendBegin = false;
                    for (auto & r : StringArray::fromTokens(missing, ".", "")) {
                        const int a = r.upToFirstOccurrenceOf("-", false, false).getIntValue();
                        const int b = r.contains("-") ? r.fromFirstOccurrenceOf("-", false, false).getIntValue() : a;
                        for (int i = jmax(0, a); i <= jmin(b, count - 1); ++i) o.pieces.push_back(i);
                    }
                }
                // the same player asking again: this replaces what was still to go to them
                for (auto q = outgoing.begin(); q != outgoing.end();) q = (q->to == to && q->id == id) ? outgoing.erase(q) : std::next(q);
                outgoing.push_back(std::move(o));
            }
            std::cout << "TWCHART sending " << (missing == "all" ? String("all ") + String(count) : String("missing")) << " pieces of " << id << " to " << to << std::endl;
            startTimerIfNeeded();
        }

        void finish (const String & id)
        {
            Incoming in;
            {
                const ScopedLock sl(lock);
                auto it = incoming.find(id);
                if (it == incoming.end()) return;
                in = std::move(it->second);
                incoming.erase(it);
            }
            if (MD5(in.data).toHexString() != id) { std::cout << "TWCHART chart from " << in.from << " didn't match its id: dropped" << std::endl; return; }
            {
                const ScopedLock sl(lock);
                auto & c = charts[id];
                c.name = in.name; c.type = in.type; c.data = std::move(in.data); c.mine = false; c.used = Time::currentTimeMillis();
                trim();
            }
            std::cout << "TWCHART received \"" << in.name << "\" from " << in.from << " (" << in.size << " bytes, asked " << in.asks << " time(s))" << std::endl;
            MessageManager::callAsync([this, id] {
                std::vector<std::function<void()>> fs;
                { const ScopedLock sl(lock); auto it = waitingFor.find(id); if (it != waitingFor.end()) { fs = std::move(it->second); waitingFor.erase(it); } }
                for (auto & f : fs) f();
            });
        }

        // every 20 ms: a few pieces go out (gently: about 100 a second in all, so the sound isn't disturbed);
        // every half second: anything incoming that has gone quiet asks again for what's missing
        uint32 lastCheck = 0;
        void timerCallback() override
        {
            for (int k = 0; k < 2; ++k) {
                String to, tags;
                {
                    const ScopedLock sl(lock);
                    if (outgoing.empty()) break;
                    auto & o = outgoing.front();
                    auto it = charts.find(o.id);
                    if (it == charts.end()) { outgoing.pop_front(); continue; }
                    const auto & d = it->second.data;
                    to = o.to;
                    if (o.sendBegin) {
                        o.sendBegin = false;
                        const int count = ((int) d.getSize() + pieceBytes - 1) / pieceBytes;
                        tags << "twcb,ci=" << o.id << ",cn=" << Base64::toBase64(it->second.name.toRawUTF8(), it->second.name.getNumBytesAsUTF8())
                             << ",ct=" << it->second.type << ",cs=" << (int) d.getSize() << ",cc=" << count;
                    }
                    else {
                        const int i = o.pieces.front();
                        o.pieces.erase(o.pieces.begin());
                        const int at = i * pieceBytes, n = jmin(pieceBytes, (int) d.getSize() - at);
                        tags << "twcp,ci=" << o.id << ",cx=" << i << ",cd=" << Base64::toBase64(static_cast<const char *> (d.getData()) + at, (size_t) n);
                        if (o.pieces.empty()) { std::cout << "TWCHART all pieces of " << o.id << " sent to " << o.to << std::endl; outgoing.pop_front(); }
                    }
                }
                if (sendHidden && tags.isNotEmpty()) sendHidden(to, tags);
            }
            const uint32 t = Time::getMillisecondCounter();
            if (t - lastCheck >= 500) {
                lastCheck = t;
                StringArray ask, giveUp;
                {
                    const ScopedLock sl(lock);
                    for (auto & kv : incoming) {
                        auto & in = kv.second;
                        const uint32 quiet = t - jmax(in.lastHeard, in.lastAsked);
                        if (quiet < (in.begun ? 1500u : 2500u)) continue;
                        if (in.asks >= 12) giveUp.add(kv.first); else ask.add(kv.first);
                    }
                    for (auto & id : giveUp) { std::cout << "TWCHART gave up on chart " << id << " from " << incoming[id].from << std::endl; incoming.erase(id); }
                }
                for (auto & id : ask) askNow(id);
            }
            const ScopedLock sl(lock);
            if (outgoing.empty() && incoming.empty()) stopTimer();
        }

        // ---------------- the page server (127.0.0.1 only) ----------------
        std::unique_ptr<StreamingSocket> listener;
        std::atomic<int> port { 0 };
        String token;

        bool startServer()
        {
            if (port > 0) return true;
            if (token.isEmpty()) { Random r; for (int i = 0; i < 4; ++i) token << String::toHexString((int) (r.nextInt() & 0x7fffffff)); }
            for (int p = 8790; p < 8840; ++p) {
                listener = std::make_unique<StreamingSocket>();
                if (listener->createListener(p, "127.0.0.1")) { port = p; startThread(); std::cout << "TWCHART page on 127.0.0.1:" << p << std::endl; return true; }
            }
            listener.reset();
            return false;
        }
        void stopServer()
        {
            signalThreadShouldExit();
            if (listener) listener->close();
            stopThread(2000);
            listener.reset();
            port = 0;
        }
        void run() override
        {
            while (! threadShouldExit()) {
                if (listener == nullptr || listener->waitUntilReady(true, 200) != 1) continue;
                std::unique_ptr<StreamingSocket> c(listener->waitForNextConnection());
                if (c != nullptr) answer(*c);
            }
        }
        static bool writeAll (StreamingSocket & c, const void * data, size_t size)
        {
            auto * p = static_cast<const char *> (data);
            for (size_t done = 0; done < size;) {
                if (c.waitUntilReady(false, 10000) != 1) return false;
                const int n = c.write(p + done, (int) std::min<size_t>(size - done, (size_t) 256 * 1024));
                if (n <= 0) return false;
                done += (size_t) n;
            }
            return true;
        }
        static void reply (StreamingSocket & c, const String & type, const void * data, size_t size, const String & status = "200 OK")
        {
            String head;
            head << "HTTP/1.1 " << status << "\r\nContent-Type: " << type << "\r\nContent-Length: " << (int) size
                 << "\r\nCache-Control: no-store\r\nContent-Disposition: inline\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n";
            writeAll(c, head.toRawUTF8(), head.getNumBytesAsUTF8());
            if (size > 0) writeAll(c, data, size);
        }
        void answer (StreamingSocket & c)
        {
            char buf[4096];
            int got = 0;
            while (got < (int) sizeof(buf) - 1 && c.waitUntilReady(true, 2000) == 1) {
                const int n = c.read(buf + got, (int) sizeof(buf) - 1 - got, false);
                if (n <= 0) break;
                got += n; buf[got] = 0;
                if (String(buf).contains("\r\n\r\n")) break;
            }
            buf[jmax(0, got)] = 0;
            const String req(buf);
            const String path = req.fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf("?", false, false);
            const String query = req.fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf(" ", false, false).fromFirstOccurrenceOf("?", false, false);
            const auto parts = StringArray::fromTokens(path, "/", "");   // "", "v"|"b", token, id
            const bool ok = req.startsWith("GET ") && parts.size() == 4 && parts[2] == token && isId(parts[3]);
            if (! ok) { reply(c, "text/plain", "Not found", 9, "404 Not Found"); return; }
            MemoryBlock d; String mime;
            if (! getData(parts[3], d, mime)) { const String m = "This chart is no longer here."; reply(c, "text/plain; charset=utf-8", m.toRawUTF8(), m.getNumBytesAsUTF8(), "404 Not Found"); return; }
            if (parts[1] == "b") { reply(c, mime, d.getData(), d.getSize()); return; }
            String title = URL::removeEscapeChars(query.fromFirstOccurrenceOf("t=", false, false).upToFirstOccurrenceOf("&", false, false).replace("+", " "));
            const String page = pageHtml(title, "/b/" + token + "/" + parts[3], mime == "application/pdf");
            reply(c, "text/html; charset=utf-8", page.toRawUTF8(), page.getNumBytesAsUTF8());
        }

        // the view-only page: every page drawn as a picture, one under another, as wide as the window;
        // no right-click menu, no selecting, nothing to print
        static String pageHtml (const String & title, const String & dataPath, bool pdf)
        {
            String t = title.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace("\"", "&quot;");
            String h;
            h << "<!doctype html><html><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"><title>" << t << "</title>"
                 "<style>html,body{margin:0;background:#202124;color:#ddd;font:16px -apple-system,Helvetica,sans-serif;-webkit-user-select:none;user-select:none;-webkit-touch-callout:none}"
                 "#pages{padding:8px}canvas{display:block;margin:0 auto 10px;background:#fff;box-shadow:0 2px 8px #0008;pointer-events:none}"
                 "#msg{padding:40px;text-align:center}@media print{body{display:none}}</style></head><body oncontextmenu=\"return false\" ondragstart=\"return false\">"
                 "<div id=\"pages\"><div id=\"msg\">Loading chart&hellip;</div></div><script type=\"module\">\n"
                 "const src='" << dataPath << "',pdf=" << (pdf ? "true" : "false") << ",pg=document.getElementById('pages');\n"
                 "document.addEventListener('keydown',e=>{if((e.metaKey||e.ctrlKey)&&/^[spc]$/i.test(e.key))e.preventDefault();});\n"
                 "function fit(w,h){return Math.max(0.1,Math.max(200,pg.clientWidth-16)/w);}\n"
                 "async function draw(){try{\n"
                 " const sharp=Math.min(window.devicePixelRatio||1,3);let first=true;\n"
                 " const put=c=>{if(first){pg.replaceChildren(c);first=false;}else pg.appendChild(c);};\n"
                 " if(pdf){const L='https://cdnjs.cloudflare.com/ajax/libs/pdf.js/4.10.38/';const lib=await import(L+'pdf.min.mjs');lib.GlobalWorkerOptions.workerSrc=L+'pdf.worker.min.mjs';\n"
                 "  const buf=await (await fetch(src,{cache:'no-store'})).arrayBuffer();const doc=await lib.getDocument({data:buf}).promise;\n"
                 "  for(let i=1;i<=doc.numPages;i++){const p=await doc.getPage(i),one=p.getViewport({scale:1}),sc=fit(one.width,one.height),vp=p.getViewport({scale:sc*sharp});\n"
                 "   const c=document.createElement('canvas');c.width=Math.floor(vp.width);c.height=Math.floor(vp.height);c.style.width=Math.floor(one.width*sc)+'px';c.style.height=Math.floor(one.height*sc)+'px';\n"
                 "   await p.render({canvasContext:c.getContext('2d'),viewport:vp}).promise;put(c);}\n"
                 "  document.title+=' ('+doc.numPages+(doc.numPages==1?' page)':' pages)');\n"
                 " }else{const b=await (await fetch(src,{cache:'no-store'})).blob();const u=URL.createObjectURL(b);const im=new Image();\n"
                 "  await new Promise((ok,no)=>{im.onload=ok;im.onerror=no;im.src=u;});const sc=fit(im.naturalWidth,im.naturalHeight);\n"
                 "  const c=document.createElement('canvas');c.width=Math.floor(im.naturalWidth*sc*sharp);c.height=Math.floor(im.naturalHeight*sc*sharp);\n"
                 "  c.style.width=Math.floor(im.naturalWidth*sc)+'px';c.style.height=Math.floor(im.naturalHeight*sc)+'px';c.getContext('2d').drawImage(im,0,0,c.width,c.height);URL.revokeObjectURL(u);put(c);}\n"
                 " document.body.dataset.drawn='yes';\n"
                 "}catch(e){pg.innerHTML='<div id=\"msg\">This chart could not be drawn ('+e+').</div>';document.body.dataset.drawn='no';}}\n"
                 "draw();\n</script></body></html>";
            return h;
        }
    };

    inline Store & store() { static Store s; return s; }
}
