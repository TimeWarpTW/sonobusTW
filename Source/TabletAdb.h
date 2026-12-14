// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW294): an Android tablet's Ultimate Guitar app, kept on the song just called.
// The Ultimate Guitar app ignores a new chart while it's open, and a web page can't close an app. So, with
// "Close and reopen the Ultimate Guitar app" on, this computer uses Google's Android tools (adb, over the
// tablet's Wireless debugging) to close the app on the tablet and start it again on the new chart.
// One-time: Wireless debugging on, and the tablet paired with this computer (Pair tablet...).
// Everything runs on a background thread; if no tablet is connected, nothing happens.

#pragma once

#include <JuceHeader.h>

namespace TabletAdb
{
    // the Ultimate Guitar apps that open its links (from ultimate-guitar.com's app-link list)
    inline StringArray ugApps() { return { "com.ultimateguitar.tabs", "com.ultimateguitar.ugpro" }; }

    inline std::atomic<bool> & enabled() { static std::atomic<bool> b { false }; return b; }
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

    // the connected tablet's serial ("" = none): connected already, or found on the Wi-Fi (paired before), or the saved address
    inline String findTablet()
    {
        auto connected = [] {
            for (auto & line : StringArray::fromLines(run({ "devices" })))
                if (line.endsWith("\tdevice")) return line.upToFirstOccurrenceOf("\t", false, false).trim();
            return String();
        };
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
        Thread::launch([] {
            if (adbPath().isEmpty()) setStatus(TRANS("Android tools not found on this computer"));
            else {
                const String s = findTablet();
                setStatus(s.isEmpty() ? TRANS("Tablet not connected - turn on Wireless debugging (and Pair tablet once)")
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
            if (serial.isEmpty()) { setStatus(TRANS("Tablet not connected - turn on Wireless debugging (and Pair tablet once)")); return; }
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

    // one-time pairing: the code and address from the tablet's "Pair device with pairing code"; then connect
    inline void pair (const String & pairAddr, const String & code, const String & connectAddr, std::function<void(const String &)> done)
    {
        Thread::launch([pairAddr, code, connectAddr, done] {
            String msg;
            if (adbPath().isEmpty()) msg = TRANS("Google's Android tools (adb) aren't on this computer.");
            else {
                const String out = run({ "pair", pairAddr.trim(), code.trim() }, 20000).trim();
                msg = out.isNotEmpty() ? out : TRANS("No answer from the tablet.");
                if (connectAddr.trim().isNotEmpty()) msg << "\n" << run({ "connect", connectAddr.trim() }, 10000).trim();
                const String s = findTablet();
                msg << "\n\n" << (s.isNotEmpty() ? TRANS("Tablet connected: ") + describe(s) : TRANS("The tablet isn't connected yet."));
                setStatus(s.isNotEmpty() ? TRANS("Tablet connected: ") + describe(s) : TRANS("Tablet not connected - turn on Wireless debugging (and Pair tablet once)"));
            }
            std::cout << "TABLETADB pairing: " << msg.replace("\n", " | ") << std::endl;
            MessageManager::callAsync([msg, done] { done(msg); });
        });
    }
}
