// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW294): an Android tablet's Ultimate Guitar app, kept on the song just called.
// The Ultimate Guitar app ignores a new chart while it's open, and a web page can't close an app. So, with
// "Close and reopen the Ultimate Guitar app" on, this computer uses Google's Android tools (adb, over the
// tablet's Wireless debugging) to close the app on the tablet and start it again on the new chart.
// One-time: Wireless debugging on, and the tablet paired with this computer (Pair tablet...).
// Everything runs on a background thread; if no tablet is connected, nothing happens.

#pragma once

#include <JuceHeader.h>
#if JUCE_MAC || JUCE_LINUX
 #include <sys/socket.h>
 #include <sys/resource.h>
 #include <netinet/in.h>
 #include <arpa/inet.h>
 #include <fcntl.h>
 #include <poll.h>
 #include <unistd.h>
 #include <cerrno>
#endif

namespace TabletAdb
{
    // the Ultimate Guitar apps that open its links (from ultimate-guitar.com's app-link list)
    inline StringArray ugApps() { return { "com.ultimateguitar.tabs", "com.ultimateguitar.ugpro" }; }

    inline std::atomic<bool> & enabled() { static std::atomic<bool> b { false }; return b; }
    // TW316: in a room (or connected to people): never look for the tablet then - the search's knocks slow the Wi-Fi
    // and make everyone's sound arrive unevenly. Kept current by the main window.
    inline std::atomic<bool> & inRoom() { static std::atomic<bool> b { false }; return b; }
    inline std::atomic<bool> & searching() { static std::atomic<bool> b { false }; return b; }   // Find tablet is looking
    inline CriticalSection & lock() { static CriticalSection c; return c; }
    inline String & savedAddress() { static String s; return s; }   // the tablet's "IP address & Port" (if typed in)
    inline String & statusText() { static String s; return s; }
    inline String status() { const ScopedLock sl(lock()); return statusText(); }
    inline void setStatus (const String & s)
    {
        { const ScopedLock sl(lock()); if (statusText() == s) return; statusText() = s; }
        std::cout << "TABLETADB " << s << std::endl;
    }

    // Google's Android tools (adb): where Android Studio or Homebrew put them
    inline String adbPath()
    {
        static String found;
        if (found.isNotEmpty() && File(found).existsAsFile()) return found;
        const File home = File::getSpecialLocation(File::userHomeDirectory);
        for (auto f : { home.getChildFile("Library/Android/sdk/platform-tools/adb"), File("/opt/homebrew/bin/adb"),
                        File("/usr/local/bin/adb"), home.getChildFile("platform-tools/adb") })
            if (f.existsAsFile()) { found = f.getFullPathName(); return found; }
        return {};
    }

    // runs adb with these words; its output ("" if it couldn't run or took too long)
    inline String run (const StringArray & args, int timeoutMs = 8000)
    {
        const String adb = adbPath();
        if (adb.isEmpty()) return {};
        StringArray cmd(adb);
        cmd.addArray(args);
        ChildProcess p;
        if (! p.start(cmd, ChildProcess::wantStdOut | ChildProcess::wantStdErr)) return {};
        String out;
        const uint32 until = Time::getMillisecondCounter() + (uint32) timeoutMs;
        char buf[4096];
        while (true) {
            const int n = p.readProcessOutput(buf, sizeof(buf));
            if (n > 0) { out += String::fromUTF8(buf, n); continue; }
            if (! p.isRunning()) break;
            if ((int32) (Time::getMillisecondCounter() - until) >= 0) { p.kill(); std::cout << "TABLETADB adb " << args.joinIntoString(" ") << ": took too long" << std::endl; break; }
            Thread::sleep(20);
        }
        return out;
    }

    inline String connectedSerial()
    {
        for (auto & line : StringArray::fromLines(run({ "devices" })))
            if (line.endsWith("\tdevice")) return line.upToFirstOccurrenceOf("\t", false, false).trim();
        return {};
    }

    // TW300: on a phone's hotspot the tablet can't announce itself, and its Wireless debugging port changes each time
    // it's turned on. So SonobusTW looks for it: the devices on this Wi-Fi, then the ports each one has open.
    inline std::function<void(const String &)> & onFoundAddress() { static std::function<void(const String &)> f; return f; }   // (saves it)

    // another program's output ("" if it couldn't run)
    inline String runTool (const StringArray & cmd)
    {
        ChildProcess p;
        if (! p.start(cmd, ChildProcess::wantStdOut)) return {};
        const String out = p.readAllProcessOutput();
        p.waitForProcessToFinish(3000);
        return out;
    }

    // which of these (address, port) answer: a quick knock on each, many at once
    // (present: also counts a "no, closed" answer - the device is there)
    inline Array<int> knock (const std::vector<std::pair<String, int>> & targets, int timeoutMs, bool present = false)
    {
        Array<int> answered;
       #if JUCE_MAC || JUCE_LINUX
        // TW316: gently - 100 knocks at a time with a short pause (was up to 2000 at once); stops if you join a room
        const int batch = 100;
        for (size_t start = 0; start < targets.size(); start += (size_t) batch) {
            if (inRoom()) { std::cout << "TABLETADB search stopped: you're in a room" << std::endl; break; }
            if (start > 0) Thread::sleep(20);
            std::vector<pollfd> fds;
            std::vector<int> which;
            for (size_t i = start; i < targets.size() && i < start + (size_t) batch; ++i) {
                sockaddr_in a {};
                a.sin_family = AF_INET;
                a.sin_port = htons((uint16) targets[i].second);
                if (inet_pton(AF_INET, targets[i].first.toRawUTF8(), &a.sin_addr) != 1) continue;
                const int s = socket(AF_INET, SOCK_STREAM, 0);
                if (s < 0) break;
                fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
               #ifdef SO_NOSIGPIPE
                int one = 1; setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
               #endif
                const int r = connect(s, (sockaddr *) &a, sizeof(a));
                if (r == 0 || (present && errno == ECONNREFUSED)) { answered.add((int) i); close(s); continue; }
                if (errno != EINPROGRESS) { close(s); continue; }
                fds.push_back({ s, POLLOUT, 0 });
                which.push_back((int) i);
            }
            const uint32 until = Time::getMillisecondCounter() + (uint32) timeoutMs;
            size_t waiting = fds.size();
            while (waiting > 0) {
                const int left = (int) (until - Time::getMillisecondCounter());
                if (left <= 0 || poll(fds.data(), (nfds_t) fds.size(), left) <= 0) break;
                for (size_t k = 0; k < fds.size(); ++k) {
                    if (fds[k].fd < 0 || fds[k].revents == 0) continue;
                    int err = 0; socklen_t len = sizeof(err);
                    getsockopt(fds[k].fd, SOL_SOCKET, SO_ERROR, &err, &len);
                    if ((err == 0 && (fds[k].revents & POLLOUT)) || (present && err == ECONNREFUSED)) answered.add(which[k]);
                    close(fds[k].fd); fds[k].fd = -1; --waiting;
                }
            }
            for (auto & f : fds) if (f.fd >= 0) close(f.fd);
        }
       #else
        ignoreUnused(targets, timeoutMs);
       #endif
        return answered;
    }

    inline bool privateAddress (const String & ip)
    {
        if (ip.startsWith("10.") || ip.startsWith("192.168.")) return true;
        if (ip.startsWith("172.")) { const int b = ip.fromFirstOccurrenceOf(".", false, false).getIntValue(); return b >= 16 && b <= 31; }
        return false;
    }
    inline String firstFour (const String & ip) { return ip.upToLastOccurrenceOf(".", false, false); }   // "10.21.133"

    inline StringArray myAddresses()
    {
        StringArray mine;
        for (auto & a : IPAddress::getAllAddresses(false)) { const String s = a.toString(); if (privateAddress(s)) mine.addIfNotAlreadyThere(s); }
        return mine;
    }

    // the other devices on this computer's Wi-Fi (not the router or the phone giving the hotspot)
    inline StringArray nearbyDevices()
    {
        const StringArray mine = myAddresses();
        if (mine.isEmpty()) return {};
        String gateway;
        {
            StringArray w; w.addTokens(runTool({ "/sbin/route", "-n", "get", "default" }) + " " + runTool({ "/sbin/ip", "route" }), " \t\r\n", "");
            for (int i = 0; i + 1 < w.size(); ++i) if (w[i] == "gateway:" || (w[i] == "via" && i > 0 && w[i - 1] == "default")) { gateway = w[i + 1]; break; }
        }
        // a knock on every address nearby, so this computer learns who's there
        std::vector<std::pair<String, int>> all;
        for (auto & m : mine)
            for (int h = 1; h < 255; ++h) { const String ip = firstFour(m) + "." + String(h); if (! mine.contains(ip)) all.push_back({ ip, 9 }); }
        StringArray found;
        for (int i : knock(all, 3000, true)) found.addIfNotAlreadyThere(all[(size_t) i].first);   // (it said "closed": it's there)
        Thread::sleep(300);   // (a sleepy tablet can be slow to say where it is)
        const String table = runTool({ "/usr/sbin/arp", "-an" }) + "\n" + runTool({ "/sbin/ip", "neigh" });
        for (auto & line : StringArray::fromLines(table)) {
            if (line.contains("incomplete") || line.contains("ff:ff:ff:ff:ff:ff") || line.contains("FAILED")) continue;
            if (! (line.contains(" at ") || line.contains("lladdr"))) continue;
            String ip = line.contains("(") ? line.fromFirstOccurrenceOf("(", false, false).upToFirstOccurrenceOf(")", false, false)
                                           : line.upToFirstOccurrenceOf(" ", false, false);
            ip = ip.trim();
            if (mine.contains(ip) || ip.endsWith(".255")) continue;
            bool sameNet = false;
            for (auto & m : mine) if (firstFour(ip) == firstFour(m)) sameNet = true;
            if (sameNet) found.addIfNotAlreadyThere(ip);
        }
        found.removeString(gateway);
        return found;
    }

    // looks for the tablet on this Wi-Fi - TW316: only when you press Find tablet, and never in a room
    // (before, it ran by itself every 30 s to 5 min and on each song call while the tablet wasn't connected)
    inline String searchForTablet()
    {
        if (inRoom()) return {};
        if (myAddresses().isEmpty()) return {};
        const String before = status();
        setStatus(TRANS("Looking for the tablet on this Wi-Fi..."));
        StringArray ips;
        { const ScopedLock sl(lock()); const String saved = savedAddress().upToFirstOccurrenceOf(":", false, false).trim(); if (saved.isNotEmpty()) ips.add(saved); }
        ips.addArray(nearbyDevices());
        ips.removeDuplicates(false);
        const StringArray mine = myAddresses();
        for (int i = ips.size(); --i >= 0;) {   // only devices on this Wi-Fi
            bool sameNet = false;
            for (auto & m : mine) if (firstFour(ips[i]) == firstFour(m)) sameNet = true;
            if (! sameNet) ips.remove(i);
        }
        while (ips.size() > 4) ips.remove(4);
        std::cout << "TABLETADB searching: " << (ips.isEmpty() ? String("no devices found on this Wi-Fi") : ips.joinIntoString(", ")) << std::endl;
        bool restarted = false;
        for (auto & ip : ips) {
            std::vector<std::pair<String, int>> ports;
            for (int p = 30000; p <= 65535; ++p) ports.push_back({ ip, p });
            const Array<int> open = knock(ports, 150);   // (a tablet that's awake answers within a few ms)
            StringArray list; for (int i : open) list.add(String(ports[(size_t) i].second));
            std::cout << "TABLETADB " << ip << " open ports: " << (list.isEmpty() ? String("none") : list.joinIntoString(" ")) << std::endl;
            if (open.size() > 8) continue;   // (a computer, not a tablet)
            for (int i : open) {
                const String addr = ip + ":" + String(ports[(size_t) i].second);
                String out = run({ "connect", addr }, 6000).trim();
                if (! out.startsWith("connected to") && ! out.startsWith("already connected") && out.containsIgnoreCase("route") && ! restarted) {
                    // adb sometimes still has the old network's routes: start it afresh
                    restarted = true;
                    run({ "kill-server" }); run({ "start-server" }, 10000);
                    out = run({ "connect", addr }, 6000).trim();
                }
                std::cout << "TABLETADB connect " << addr << ": " << out << std::endl;
                const String s = connectedSerial();
                if (s.isNotEmpty()) {
                    { const ScopedLock sl(lock()); savedAddress() = addr; }
                    MessageManager::callAsync([addr] { if (onFoundAddress()) onFoundAddress()(addr); });
                    std::cout << "TABLETADB found the tablet at " << addr << std::endl;
                    return s;
                }
            }
        }
        setStatus(before);
        return {};
    }


    // the connected tablet's serial ("" = none): connected already, or found on the Wi-Fi (paired before), or the saved address,
    // (TW316: no search here any more - that's Find tablet)
    inline String findTablet()
    {
        auto connected = [] { return connectedSerial(); };
        String s = connected();
        if (s.isNotEmpty()) return s;
        // paired tablets announce themselves on the Wi-Fi ("_adb-tls-connect._tcp ... 192.168.1.40:41235")
        for (auto & line : StringArray::fromLines(run({ "mdns", "services" }))) {
            if (! line.contains("_adb-tls-connect")) continue;
            StringArray parts; parts.addTokens(line, " \t", "");
            parts.removeEmptyStrings();
            if (parts.size() > 0 && parts[parts.size() - 1].containsChar(':')) run({ "connect", parts[parts.size() - 1] });
        }
        s = connected();
        if (s.isNotEmpty()) return s;
        String saved; { const ScopedLock sl(lock()); saved = savedAddress(); }
        if (saved.isNotEmpty()) { run({ "connect", saved }); s = connected(); }
        return s;
    }

    inline String describe (const String & serial)
    {
        const String model = run({ "-s", serial, "shell", "getprop", "ro.product.model" }).trim();
        return model.isNotEmpty() ? model : serial;
    }

    // keeps the status line current (call now and then; skips if a check is still going)
    inline void refreshStatus()
    {
        static std::atomic<bool> busy { false };
        if (busy.exchange(true)) return;
        if (searching()) { busy = false; return; }   // (TW316: Find tablet is looking - leave its status line alone)
        Thread::launch([] {
            if (adbPath().isEmpty()) setStatus(TRANS("Android tools not found on this computer"));
            else {
                const String s = findTablet();
                setStatus(s.isEmpty() ? TRANS("Tablet not connected - turn on Wireless debugging (and Pair tablet once), then Find tablet")
                                      : TRANS("Tablet connected: ") + describe(s));
            }
            busy = false;
        });
    }

    // a new chart on the tablet: close the Ultimate Guitar app, then (an Ultimate Guitar chart) start it on this chart
    // again: the same chart called again (TW295) - reopened too, unless it's the same call arriving twice (within 5 s)
    inline void newChart (const String & url, bool again = false)
    {
        if (! enabled()) return;
        {
            static String lastUrl; static uint32 lastMs = 0;
            const uint32 nowMs = Time::getMillisecondCounter();
            const ScopedLock sl(lock());
            if (again && url == lastUrl && nowMs - lastMs < 5000) { std::cout << "TABLETADB same chart again within 5 s - left as it is" << std::endl; return; }
            lastUrl = url; lastMs = nowMs;
        }
        Thread::launch([url] {
            static CriticalSection one;   // one at a time, in order
            const ScopedLock sl(one);
            const String serial = findTablet();
            if (serial.isEmpty()) { setStatus(TRANS("Tablet not connected - turn on Wireless debugging (and Pair tablet once), then Find tablet")); return; }
            for (auto & app : ugApps()) run({ "-s", serial, "shell", "am", "force-stop", app });
            String what = "closed the Ultimate Guitar app";
            if (url.containsIgnoreCase("ultimate-guitar.com/")) {
                // (single quotes: the tablet's shell must not split the link at its "&")
                const String out = run({ "-s", serial, "shell", "am", "start", "-a", "android.intent.action.VIEW", "-d", "'" + url.replace("'", "%27") + "'" });
                what << (out.containsIgnoreCase("Error") ? ", but couldn't open the new chart: " + out.trim() : ", opened it on the new chart");
            }
            std::cout << "TABLETADB " << what << " (" << url << ")" << std::endl;
            setStatus(TRANS("Tablet connected: ") + describe(serial));
        });
    }

    // TW316: the Find tablet button - looks once, on a background thread (not in a room)
    inline void searchNow (std::function<void(const String &)> done)
    {
        if (inRoom()) { done(TRANS("Leave the room first: looking for the tablet slows the Wi-Fi and makes everyone's sound uneven.")); return; }
        if (searching().exchange(true)) return;
        setStatus(TRANS("Looking for the tablet on this Wi-Fi (a minute or two)..."));
        Thread::launch([done] {
            String s = findTablet();
            if (s.isEmpty()) s = searchForTablet();
            const String msg = s.isNotEmpty() ? TRANS("Tablet connected: ") + describe(s)
                             : inRoom() ? TRANS("Stopped looking: you joined a room.")
                             : TRANS("Tablet not found - is it awake, on this Wi-Fi, with Wireless debugging on (and paired once)?");
            setStatus(msg);
            searching() = false;
            MessageManager::callAsync([done, msg] { done(msg); });
        });
    }

    // one-time pairing: the code and address from the tablet's "Pair device with pairing code"; then connect
    inline void pair (const String & pairAddr, const String & code, const String & connectAddr, std::function<void(const String &)> done)
    {
        Thread::launch([pairAddr, code, connectAddr, done] {
            String msg;
            if (adbPath().isEmpty()) msg = TRANS("Google's Android tools (adb) aren't on this computer.");
            else {
                if (pairAddr.trim().isNotEmpty() || code.trim().isNotEmpty()) {   // (TW300: both empty = just connect)
                    const String out = run({ "pair", pairAddr.trim(), code.trim() }, 20000).trim();
                    msg = out.isNotEmpty() ? out : TRANS("No answer from the tablet.");
                }
                if (connectAddr.trim().isNotEmpty()) msg << "\n" << run({ "connect", connectAddr.trim() }, 10000).trim();
                const String s = findTablet();
                msg << "\n\n" << (s.isNotEmpty() ? TRANS("Tablet connected: ") + describe(s) : TRANS("The tablet isn't connected yet."));
                setStatus(s.isNotEmpty() ? TRANS("Tablet connected: ") + describe(s) : TRANS("Tablet not connected - turn on Wireless debugging (and Pair tablet once), then Find tablet"));
            }
            std::cout << "TABLETADB pairing: " << msg.replace("\n", " | ") << std::endl;
            MessageManager::callAsync([msg, done] { done(msg); });
        });
    }
}
