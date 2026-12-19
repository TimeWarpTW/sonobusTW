// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW136): the Sonobus Lounge Songs page in its own SonobusTW window.
//
// Clicking a song name on the page (it opens that song's PDF chart) calls the song for
// everyone in the room, like "Play for everyone" in the Song window, and the chart opens for
// everyone: here in this window for you, and in everyone else's web browser (SonobusTW
// TW136 or newer, even without "Open charts automatically"). Other links on the page
// (YouTube, Ultimate Guitar, ...) open in your normal web browser and call nothing.

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "TWTheme.h"
#include "CrossPlatformUtils.h"
#include "ChartWindow.h"

namespace LoungeSongs
{
    // the sites that open in a SonobusTW window (TW137: 305Keepers too)
    enum Site { lounge = 0, keepers = 1 };
    inline const char * pageUrl (Site site = lounge)
    {
        return site == keepers ? "https://305keepers.com/" : "https://ricksepulveda.com/sonobus/Frankie/loungesongs.html";
    }
    inline const char * siteName (Site site) { return site == keepers ? "305Keepers" : "Sonobus Lounge Songs"; }

    // 305Keepers: a song you SHARE on the jukebox -> its chart (the PDF itself)
    inline String keepersChartUrl (const String & artist, const String & file)
    {
        return "https://305keepers.com/pdf.php?artist=" + URL::addEscapeChars(artist, true) + "&file=" + URL::addEscapeChars(file, true);
    }
    // "All Out of Love - Air Supply" from "All Out of Love  -  Air Supply.pdf"
    inline String keepersSongName (const String & file)
    {
        String n = file.trim();
        if (n.endsWithIgnoreCase(".pdf")) n = n.dropLastCharacters(4);
        while (n.contains("  ")) n = n.replace("  ", " ");
        return n.trim().substring(0, 120);
    }
    // added to the 305Keepers page in our window: when you press SHARE, it tells SonobusTW
    // (by asking a hidden frame to load "sonobustw://share?...", which never really loads)
    inline const char * keepersHook()
    {
        return R"JS((function(){
  if (window.__twHooked || typeof window.playSong !== 'function') return;
  window.__twHooked = true;
  const original = window.playSong;
  window.playSong = function() {
    try {
      if (selectedSong && currentArtist && currentArtist !== 'RECORDINGS') {
        const f = document.createElement('iframe');
        f.style.display = 'none';
        f.src = 'sonobustw://share?artist=' + encodeURIComponent(currentArtist) + '&file=' + encodeURIComponent(selectedSong);
        document.body.appendChild(f);
        setTimeout(() => f.remove(), 1000);
      }
    } catch (e) {}
    return original.apply(this, arguments);
  };
})();)JS";
    }

    // test copies: never open a real web browser, just say what would open
    inline bool & noBrowser() { return ChartView::noBrowser(); }
    inline void openInBrowser (const String & url) { ChartView::openInBrowser(url); }

    // 305Keepers only works with "John M" in the room (TW138: only John M himself): the name is
    // "John M" once capitals, spaces, punctuation and anything in brackets are left out
    // ("John M", "JohnM", "john m.", "John M (keys)" - not "John Martin")
    inline bool isJohnM (const String & name)
    {
        String letters;
        int depth = 0;
        for (auto ch : name.toLowerCase()) {
            if (ch == '(' || ch == '[') { ++depth; continue; }
            if (ch == ')' || ch == ']') { depth = jmax(0, depth - 1); continue; }
            if (depth == 0 && CharacterFunctions::isLetterOrDigit(ch)) letters << ch;
        }
        return letters == "johnm";
    }
    inline bool johnMHere (const SonobusAudioProcessor & proc)
    {
        if (!proc.isConnectedToServer() || proc.getCurrentJoinedGroup().isEmpty()) return false;
        if (isJohnM(proc.getCurrentUsername())) return true;
        for (int i = 0; i < proc.getNumberRemotePeers(); ++i)
            if (proc.getRemotePeerConnected(i) && isJohnM(proc.getRemotePeerUserName(i))) return true;
        return false;
    }

    // test copies: treat any room as the Lounge
    inline bool & anyRoomIsLounge() { static bool b = false; return b; }

    // the PDF a chart link opens ("" = not a chart link):
    // pdfview.html?v=3&file=/sonobus/Frankie/Songs/<name>.pdf, or a .pdf link itself
    inline String chartFile (const String & url)
    {
        const URL u(url);
        if (url.containsIgnoreCase("pdfview.html")) {
            const auto names = u.getParameterNames();
            const auto values = u.getParameterValues();
            for (int i = 0; i < names.size(); ++i)
                if (names[i] == "file" && values[i].endsWithIgnoreCase(".pdf")) return values[i];
            return {};
        }
        const String path = url.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
        return path.endsWithIgnoreCase(".pdf") ? path : String();
    }

    // "867-5309 - Tommy tutone" from ".../Songs/867-5309%20-%20Tommy%20tutone.pdf"
    inline String songName (const String & file)
    {
        String name = file.fromLastOccurrenceOf("/", false, false);
        name = URL::removeEscapeChars(name);
        if (name.endsWithIgnoreCase(".pdf")) name = name.dropLastCharacters(4);
        return name.replaceCharacter('_', ' ').trim().substring(0, 120);
    }

    // ---- TW171: the shared Song Wheel on the Sonobus Lounge Songs page ----
    // The caller's page fills its wheel (12 random songs) and tells SonobusTW which songs are on it
    // (sonobustw://wheel?d=...). SonobusTW picks the winner and sends songs + winner to everyone on
    // SonobusTW. Every page then shows that same wheel and spins it to that winner, using the page's
    // own spin (its random numbers are swapped for ours for that one spin).
    inline const char * wheelPrefix() { return "https://ricksepulveda.com/sonobus/Frankie/"; }
    inline String wheelFillJs()
    {
        // (waits up to 20 s for the page's song list to arrive before filling the wheel)
        return String(R"JS((function(){
  const P = PREFIX;
  let tries = 0;
  const go = () => { try {
    const have = visibleLinks().filter(a => a.href).length;
    if (have === 0 && ++tries < 80) { setTimeout(go, 250); return; }
    const box = document.getElementById('wheelBox');
    if (box && box.open) box.close();
    document.getElementById('wheelOpen').click();
    const d = JSON.stringify(slices.map(a => [a.textContent.slice(0, 120), a.href.startsWith(P) ? a.href.slice(P.length) : a.href]));
    const f = document.createElement('iframe'); f.style.display = 'none';
    f.src = 'sonobustw://wheel?d=' + encodeURIComponent(d);
    document.body.appendChild(f); setTimeout(() => f.remove(), 1000);
  } catch (e) {} };
  go();
})();)JS").replace("PREFIX", JSON::toString(var(wheelPrefix())));
    }
    // data: {"s": [[name, link], ...], "w": winner, "o": 0..1 (where in the slice it stops)}
    // caller: only you get "Open song" - pressing it closes the wheel for everyone and calls the song.
    // Everyone else's wheel waits on the winner (no Open song) until you press it. "Spin again" is
    // hidden on the shared wheel so nobody spins to another song.
    inline String wheelSpinJs (const String & dataJson, bool caller)
    {
        return String(R"JS((function(){ try {
  const data = DATA, P = PREFIX;
  window.__twWheelCaller = CALLER;
  if (!window.__twOpenHooked) {
    window.__twOpenHooked = true;
    playWinner.addEventListener('click', (e) => {
      if (!window.__twWheelShared) return;   // the page's own wheel: as usual
      e.preventDefault(); e.stopPropagation();
      if (!window.__twWheelCaller) return;
      const f = document.createElement('iframe'); f.style.display = 'none';
      f.src = 'sonobustw://wheel?open=1';
      document.body.appendChild(f); setTimeout(() => f.remove(), 1000);
    }, true);
  }
  window.__twWheelShared = true;
  spinButton.style.setProperty('display', 'none', 'important');
  if (!window.__twWheelCaller) playWinner.style.setProperty('display', 'none', 'important');
  else playWinner.style.removeProperty('display');
  const box = document.getElementById('wheelBox');
  if (!box.open) document.getElementById('wheelOpen').click();
  slices = data.s.map(x => { const a = document.createElement('a'); a.href = x[1].startsWith('http') ? x[1] : P + x[1]; a.textContent = x[0]; return a; });
  drawWheel();
  spinButton.textContent = 'Spin!';
  spinButton.disabled = true;
  // TW171: 1.5 s with the wheel showing before it spins (spinning right as it opens skips the animation)
  setTimeout(() => {
    spinButton.disabled = false;
    const r = [(data.w + 0.5) / slices.length, data.o];
    const own = Math.random; let k = 0;
    Math.random = function() { return k < r.length ? r[k++] : own(); };
    // the page skips the spin when the computer has "Reduce motion" on: always show it here
    wheel.style.setProperty('transition', 'transform 5s cubic-bezier(.12, .7, .1, 1)', 'important');
    const ownMatch = window.matchMedia;
    window.matchMedia = function(q) { return String(q).includes('reduced-motion') ? { matches: false } : ownMatch.call(window, q); };
    try { spin(); } finally { Math.random = own; window.matchMedia = ownMatch; }
    setTimeout(() => {
      const f = document.createElement('iframe'); f.style.display = 'none';
      f.src = 'sonobustw://wheeldone?t=' + encodeURIComponent(winnerText.textContent);
      document.body.appendChild(f); setTimeout(() => f.remove(), 1000);
    }, 5600);
  }, 1500);
} catch (e) {} })();)JS").replace("PREFIX", JSON::toString(var(wheelPrefix()))).replace("DATA", JSON::toString(JSON::parse(dataJson), true))   /* TW255: clean data only, put in last */
                                    .replace("CALLER", caller ? "true" : "false");
    }
    // closes the wheel and puts the page's own buttons back
    inline const char * wheelCloseJs()
    {
        return "(function(){ try { window.__twWheelShared = false; window.__twWheelCaller = false;"
               " spinButton.style.removeProperty('display'); playWinner.style.removeProperty('display');"
               " document.getElementById('wheelBox').close(); } catch (e) {} })();";
    }

    class Browser : public WebBrowserComponent
    {
    public:
        std::function<void (const String & json)> onWheelSongs;   // TW171: the songs on the caller's wheel
        std::function<void()> onWheelOpen;                          // TW171: the caller pressed Open song
        std::function<void (const String & url)> onChart;
        std::function<void (const String & artist, const String & file)> onShare;   // 305Keepers SHARE
        Browser() : WebBrowserComponent(ChartView::browserOptions()) {}   // TW188: Edge's engine on Windows

        // runs a script in the page (Mac); false if it couldn't
        bool runJavascript (const String & js)
        {
           #if JUCE_MAC
            for (auto * ch : getChildren())
                if (auto * nv = dynamic_cast<NSViewComponent*>(ch))
                    return twRunJavascript(nv->getView(), js.toRawUTF8());
           #endif
            ignoreUnused(js);
            return false;
        }

        bool pageAboutToLoad (const String & url) override
        {
            if (url.startsWithIgnoreCase("sonobustw://chartstate")) {   // test copies: how a chart here is doing
                std::cout << "LOUNGE chart page: " << URL::removeEscapeChars(url.fromFirstOccurrenceOf("?s=", false, false)) << std::endl;
                return false;
            }
            // TW171: the Song Wheel's songs (caller) / the winner the wheel shows (log)
            if (url.startsWithIgnoreCase("sonobustw://wheel")) {
                const URL u(url);
                const auto names = u.getParameterNames();
                const auto values = u.getParameterValues();
                for (int i = 0; i < names.size(); ++i) {
                    // TW180: run these after this page event has finished - Open song can close this
                    // window, and closing it while it's still handling the page's message could crash
                    if (names[i] == "d" && onWheelSongs) MessageManager::callAsync([f = onWheelSongs, d = values[i]] { f(d); });
                    if (names[i] == "open") { std::cout << "WHEEL Open song pressed" << std::endl; if (onWheelOpen) MessageManager::callAsync([f = onWheelOpen] { f(); }); }
                    if (names[i] == "t") std::cout << "WHEEL shows winner: " << values[i] << std::endl;
                }
                return false;
            }
            // 305Keepers: SHARE was pressed (from our hook)
            if (url.startsWithIgnoreCase("sonobustw://share")) {
                const URL u(url);
                const auto names = u.getParameterNames();
                const auto values = u.getParameterValues();
                String artist, file;
                for (int i = 0; i < names.size(); ++i) {
                    if (names[i] == "artist") artist = values[i];
                    if (names[i] == "file") file = values[i];
                }
                if (file.isNotEmpty() && onShare) onShare(artist, file);
                return false;
            }
            // a chart opened in this same window (no new tab)
            if (url.containsIgnoreCase("pdfview.html") && chartFile(url).isNotEmpty()) {
                if (mAllowChart) { mAllowChart = false; return true; }   // the chart we're opening ourselves
                if (onChart) onChart(url);
                return false;
            }
            return true;
        }
        void newWindowAttemptingToLoad (const String & url) override
        {
            // song names open in a new tab: that's a chart click
            if (chartFile(url).isNotEmpty() && onChart) onChart(url);
            else openInBrowser(url);
        }
        void pageFinishedLoading (const String & url) override
        {
            std::cout << "LOUNGE page loaded: " << url << std::endl;
            if (noBrowser() && url.containsIgnoreCase("pdfview.html")) {   // test copies: do the pages draw?
                Component::SafePointer<Browser> sp(this);
                for (int ms : { 2000, 5000 })
                    Timer::callAfterDelay(ms, [sp] { if (sp) sp->runJavascript("(function(){ var m = document.getElementById('message'); var s = 'message=' + (m ? JSON.stringify(m.textContent) + (m.hidden ? '(hidden)' : '') : 'none') + ' canvases=' + document.querySelectorAll('canvas').length + ' text=' + JSON.stringify((document.body ? document.body.innerText : '').replace(/\\s+/g, ' ').slice(0, 90)); var f = document.createElement('iframe'); f.style.display = 'none'; f.src = 'sonobustw://chartstate?s=' + encodeURIComponent(s); document.body.appendChild(f); })();"); });
            }
            if (url.containsIgnoreCase("305keepers.com")) {
                const bool ok = runJavascript(keepersHook());
                std::cout << "KEEPERS SHARE hook " << (ok ? "added" : "could NOT be added") << std::endl;
            }
            if (onLoaded) onLoaded(url);
        }
        void show (const String & url)
        {
            if (chartFile(url).isEmpty()) { goToURL(url); return; }
            // a chart: JUCE re-escapes every "%" in an address it loads, which would break the
            // chart's address, so jump there from a tiny page instead (its text arrives unchanged)
            mAllowChart = true;
           #if JUCE_WINDOWS
            goToURL(url);   // TW188: Windows loads the address exactly as given
            return;
           #endif
            goToURL("data:text/html,<script>location.replace(" + JSON::toString(var(url)) + ")</script>");
        }

        std::function<void (const String & url)> onLoaded;
    private:
        bool mAllowChart = false;
    };

    class Content : public Component
    {
    public:
        Content (SonobusAudioProcessor & p, std::function<void()> called, Site s) : proc(p), onCalled(std::move(called)), site(s)
        {
            backButton.setButtonText(site == keepers ? TRANS("Reload the jukebox") : TRANS("Back to the song list"));
            backButton.onClick = [this] { browser.show(pageUrl(site)); };
            addAndMakeVisible(backButton);
            hint.setText(site == keepers ? TRANS("Pick a song, then press the red SHARE button: everyone in the room sees it and its chart opens for everyone.")
                                         : TRANS("Click a song name: everyone in the room sees it and its chart opens for everyone."), dontSendNotification);
            hint.setFont(Font(13.0f));
            hint.setColour(Label::textColourId, TwTheme::fixText(Colours::lightgrey));
            addAndMakeVisible(hint);
            if (site == lounge) browser.onChart = [this] (const String & url) { chartClicked(url); };
            if (site == keepers) browser.onShare = [this] (const String & artist, const String & file) { keepersShared(artist, file); };
            // TW171: the song list is ready: run what was waiting for it (the Song Wheel)
            browser.onLoaded = [this] (const String & url) {
                listReady = site == lounge && url.containsIgnoreCase("loungesongs.html");
                listLoading = false;
                if (listReady && waiting.size() > 0) {
                    auto w = std::move(waiting);
                    waiting.clear();
                    SafePointer<Content> safeThis(this);
                    // (a moment for the page's own scripts to set up)
                    Timer::callAfterDelay(700, [safeThis, w] { if (safeThis) for (auto & f : w) f(); });
                }
            };
            addAndMakeVisible(browser);
            browser.show(pageUrl(site));
            setSize(1000, 760);
        }

        void paint (Graphics & g) override { g.fillAll(TwTheme::tint(Colour(0xff1c1c1c))); }
        void resized() override
        {
            auto r = getLocalBounds();
            auto top = r.removeFromTop(36).reduced(6, 4);
            backButton.setBounds(top.removeFromLeft(170));
            top.removeFromLeft(10);
            hint.setBounds(top);
            browser.setBounds(r);
        }

        // a song name was clicked
        void chartClicked (const String & url)
        {
            // the same chart again within 2 s (one click reported twice): once is enough
            const double now = Time::getMillisecondCounterHiRes();
            if (url == lastChart && now - lastChartAt < 2000.0) return;
            lastChart = url; lastChartAt = now;
            const String name = songName(chartFile(url));
            const String group = proc.getCurrentJoinedGroup();
            // TW155: any room (before: only "Lounge" / "The Lounge")
            const bool lounge = proc.isConnectedToServer() && group.isNotEmpty();
            std::cout << "LOUNGE chart clicked: \"" << name << "\" " << url << (lounge ? " (calling it for everyone)" : " (not in a room: just opening it)") << std::endl;
            if (lounge && name.isNotEmpty()) {
                SonobusAudioProcessor::SongCard c;
                c.title = name;
                c.link = url;
                c.openAll = true;
                proc.callSong(c);
                if (onCalled) onCalled();
            }
            // you see the chart here (after this click has finished)
            SafePointer<Content> safeThis(this);
            MessageManager::callAsync([safeThis, url] { if (safeThis) safeThis->browser.show(url); });
        }

        // 305Keepers: SHARE pressed on the jukebox (it shows the chart there for you, as usual)
        void keepersShared (const String & artist, const String & file)
        {
            const String url = keepersChartUrl(artist, file);
            const double now = Time::getMillisecondCounterHiRes();
            if (url == lastChart && now - lastChartAt < 2000.0) return;
            lastChart = url; lastChartAt = now;
            const String name = keepersSongName(file);
            const bool inRoom = proc.isConnectedToServer() && proc.getCurrentJoinedGroup().isNotEmpty();   // TW155: no John M needed
            std::cout << "KEEPERS shared: \"" << name << "\" (" << artist << ") " << url << (inRoom ? " (calling it for everyone)" : " (not in a room: nothing called)") << std::endl;
            if (!inRoom || name.isEmpty()) return;
            SonobusAudioProcessor::SongCard c;
            c.title = name;
            c.link = url;
            c.openAll = true;
            proc.callSong(c);
            if (onCalled) onCalled();
        }

        Browser & getBrowser() { return browser; }

        // TW171: run a script on the song list page (opening the list first if a chart is showing)
        void runOnList (const String & js, std::function<void()> afterRun = {})
        {
            auto job = [this, js, afterRun] {
                const bool ok = browser.runJavascript(js);
                std::cout << "WHEEL script " << (ok ? "ran" : "could NOT run") << std::endl;
                if (afterRun) afterRun();
            };
            if (listReady) { job(); return; }
            waiting.push_back(job);
            if (!listLoading) { listLoading = true; browser.show(pageUrl(lounge)); }
        }
        bool listReady = false, listLoading = true;   // (the window opens on the list)
        std::vector<std::function<void()>> waiting;

    private:
        SonobusAudioProcessor & proc;
        std::function<void()> onCalled;
        Site site;
        TextButton backButton;
        Label hint;
        String lastChart;
        double lastChartAt = 0.0;
        Browser browser;
    };

    class Window : public DocumentWindow
    {
    public:
        Window (SonobusAudioProcessor & p, std::function<void()> called, Site s)
            : DocumentWindow(siteName(s), TwTheme::tint(Colour(0xff1c1c1c)), DocumentWindow::allButtons), site(s)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(new Content(p, std::move(called), s), true);
            setResizable(true, false);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }
        void closeButtonPressed() override;
        Content * content() { return dynamic_cast<Content*>(getContentComponent()); }
        const Site site;
    };

    inline std::unique_ptr<Window> & window (Site site = lounge)
    {
        static std::unique_ptr<Window> w[2];
        return w[site == keepers ? 1 : 0];
    }
    void wheelWindowClosing();   // TW171 (below)
    inline void Window::closeButtonPressed()
    {
        const Site s = site;
        if (s == lounge) wheelWindowClosing();
        MessageManager::callAsync([s] { window(s).reset(); });
    }

    // opens the site's window (or brings it to the front)
    inline void open (SonobusAudioProcessor & p, std::function<void()> called, Site site = lounge)
    {
        if (window(site) == nullptr) window(site) = std::make_unique<Window>(p, std::move(called), site);
        window(site)->toFront(true);
    }
    // ---- TW171: the shared Song Wheel ----
    struct WheelRun {
        SonobusAudioProcessor * proc = nullptr;
        std::function<void()> onCalled;
        bool openedForWheel = false;   // the Lounge window was opened just for the wheel: close it after
        bool wantSongs = false;        // (caller) waiting for the page to say which songs are on its wheel
        bool waiting = false;          // a shared wheel is up, waiting for the caller's Open song
        bool caller = false;           // ... and it's yours
        String name, link;             // its winner
        int id = 0;
    };
    inline WheelRun & wheelRun() { static WheelRun w; return w; }

    // the wheel has stopped and shown the winner: close it (and the window, if it was opened for it);
    // the caller then calls the song for everyone, and its chart opens
    inline void finishWheel (int id, const String & name, const String & link, bool caller)
    {
        auto & r = wheelRun();
        if (r.id != id || !r.waiting) return;   // a newer wheel took over / already closed
        r.waiting = false;
        if (caller && r.proc != nullptr) r.proc->sendSongWheel("{\"close\": true}");   // everyone's wheel closes
        std::cout << "WHEEL closing" << (r.openedForWheel ? " (and the Lounge window)" : "") << std::endl;
        if (window(lounge) != nullptr)
            if (auto * c = window(lounge)->content()) c->getBrowser().runJavascript(wheelCloseJs());
        if (r.openedForWheel) { window(lounge).reset(); r.openedForWheel = false; }
        if (caller && r.proc != nullptr && name.isNotEmpty()) {
            SonobusAudioProcessor::SongCard c;
            c.title = name;
            c.link = link;
            c.openAll = true;
            std::cout << "WHEEL calling \"" << name << "\" " << link << std::endl;
            r.proc->callSong(c);
            if (r.onCalled) r.onCalled();
            if (! ChartView::announceOnly()) ChartView::open(link, name);   // your chart (everyone else's pops up from the call) - TW322: not with Announce only
            else std::cout << "WHEEL announce only: your chart not opened" << std::endl;
        }
    }

    // spin the wheel in the Lounge window to the winner in data (the window must be open)
    inline void spinWheel (const String & dataJson, bool caller)
    {
        auto & r = wheelRun();
        const int id = ++r.id;
        auto * c = window(lounge) != nullptr ? window(lounge)->content() : nullptr;
        if (c == nullptr) return;
        const var v = JSON::parse(dataJson);
        const auto * songs = v.getProperty("s", var()).getArray();
        const int w = (int) v.getProperty("w", 0);
        if (songs == nullptr || !isPositiveAndBelow(w, songs->size())) return;
        const var won = songs->getReference(w);
        const String name = won[0].toString();
        String link = won[1].toString();
        if (!link.startsWithIgnoreCase("http")) link = wheelPrefix() + link;
        std::cout << "WHEEL spinning to \"" << name << "\" (" << songs->size() << " songs on the wheel)" << std::endl;
        r.waiting = true;
        r.caller = caller;
        r.name = name;
        r.link = link;
        // the wheel stays on the winner until the caller presses Open song
        c->getBrowser().onWheelOpen = [] {
            auto & r = wheelRun();
            if (r.caller) finishWheel(r.id, r.name, r.link, true);
        };
        c->runOnList(wheelSpinJs(dataJson, caller));
    }

    inline void openWindowForWheel (SonobusAudioProcessor & p, std::function<void()> called)
    {
        auto & r = wheelRun();
        const bool wasOpen = window(lounge) != nullptr;
        r.openedForWheel = !wasOpen || r.openedForWheel;
        r.proc = &p;
        r.onCalled = called;
        open(p, std::move(called), lounge);
    }

    // Random pick with Sonobus Lounge Songs (you): the page fills its wheel, then everyone spins it
    inline void startWheel (SonobusAudioProcessor & p, std::function<void()> called)
    {
        openWindowForWheel(p, std::move(called));
        auto * c = window(lounge)->content();
        if (c == nullptr) return;
        auto & r = wheelRun();
        r.wantSongs = true;
        c->getBrowser().onWheelSongs = [] (const String & songsJson) {
            auto & r = wheelRun();
            if (!r.wantSongs || r.proc == nullptr) return;
            r.wantSongs = false;
            const var songs = JSON::parse(songsJson);
            if (!songs.isArray() || songs.size() == 0) { std::cout << "WHEEL: no songs on the wheel" << std::endl; return; }
            // the hidden message must fit in one network packet (about 4 KB, after base64):
            // shorten the song names only if the wheel's list is too long
            var list = songs;
            for (int maxName = 120; maxName >= 30; maxName -= 15) {
                Array<var> cut;
                for (auto & x : *songs.getArray()) {
                    Array<var> pair { x[0].toString().substring(0, maxName), x[1] };
                    cut.add(var(pair));
                }
                list = var(cut);
                if (JSON::toString(list, true).getNumBytesAsUTF8() < 2600) break;
            }
            auto * data = new DynamicObject();
            data->setProperty("s", list);
            data->setProperty("w", Random::getSystemRandom().nextInt(songs.size()));
            data->setProperty("o", Random::getSystemRandom().nextDouble());
            const String json = JSON::toString(var(data), true);
            r.proc->sendSongWheel(json);
            spinWheel(json, true);
        };
        std::cout << "WHEEL starting (Random pick with Sonobus Lounge Songs)" << std::endl;
        c->runOnList(wheelFillJs());
    }

    // someone else's wheel arrived: show the same wheel spinning to the same song
    inline void playWheel (SonobusAudioProcessor & p, std::function<void()> called, const String & dataJson)
    {
        const var v = JSON::parse(dataJson);
        if (!v.isObject()) return;
        // the caller pressed Open song (or closed their wheel): close ours
        if (v.hasProperty("close")) {
            auto & r = wheelRun();
            std::cout << "WHEEL close received" << std::endl;
            if (!r.caller) finishWheel(r.id, {}, {}, false);
            return;
        }
        openWindowForWheel(p, std::move(called));
        wheelRun().wantSongs = false;
        spinWheel(dataJson, false);
    }

    // you closed the Lounge window while your shared wheel waited for Open song: close everyone's wheel
    inline void wheelWindowClosing()
    {
        auto & r = wheelRun();
        if (r.waiting && r.caller && r.proc != nullptr) r.proc->sendSongWheel("{\"close\": true}");
        r.waiting = false;
        r.openedForWheel = false;
    }

    // the app is closing (or the editor going away): close them
    inline void close() { window(lounge).reset(); window(keepers).reset(); }
}
