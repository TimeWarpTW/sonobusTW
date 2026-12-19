// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW174): where song charts show up - your web browser (as before), or a
// SonobusTW Chart window (with "Open in web browser" at the top). The song card's orange
// button closes the Chart window ("Close Chart") and opens it again ("Open Chart").

#pragma once

#include <JuceHeader.h>
#include "TWTheme.h"
#include "CrossPlatformUtils.h"
#include "TabletChart.h"

namespace ChartView
{
    // test copies: never open a real web browser, just say what would open
    inline bool & noBrowser() { static bool b = false; return b; }
    inline bool & announceOnly() { static bool b = false; return b; }   // TW322: your calls don't open your chart (Call a song: Announce only)
    inline File & supportDir() { static File f; return f; }   // TW216: SonobusTW's settings folder
    inline void openInBrowser (const String & url)
    {
        // TW228: an empty or unreadable address made the Mac say "The application can't be opened"
        if (url.trim().isEmpty() || !URL(url).isWellFormed()) { std::cout << "BROWSER not opened - not a usable address: \"" << url << "\"" << std::endl; return; }
        if (noBrowser()) { std::cout << "BROWSER would open: " << URL(url).toString(true) << std::endl; return; }   // (what launchInDefaultBrowser hands over)
        URL(url).launchInDefaultBrowser();
    }

    // TW238: the chart last opened in your web browser (its address as handed over). When the next chart is
    // called, that tab is closed first, so tabs of old charts don't pile up and use memory. Mac only: it asks
    // Safari / Chrome / Edge / Brave / Arc / Vivaldi / Opera (the ones installed and running) to close tabs
    // showing that address. The first time, the Mac asks you to allow SonobusTW to control the browser.
    // (Firefox can't be asked, so its tabs stay.)
    inline String & lastBrowserChart() { static String s; return s; }
    inline String appleScriptText (const String & t) { return "\"" + t.replace("\\", "\\\\").replace("\"", "\\\"") + "\""; }
    inline String closeTabsScript (const String & url)
    {
        // match the address without #... and without http(s)://, also in its un-%-coded form
        const String base = url.upToFirstOccurrenceOf("#", false, false).fromFirstOccurrenceOf("://", false, false);
        if (base.length() < 8) return {};
        const String k1 = appleScriptText(base), k2 = appleScriptText(URL::removeEscapeChars(base));
        const char * apps[] = { "Safari", "Google Chrome", "Microsoft Edge", "Brave Browser", "Arc", "Vivaldi", "Opera" };
        String script;
        for (auto * a : apps) {
            const String app(a);
            const bool installed = File("/Applications/" + app + ".app").exists()
                                || File::getSpecialLocation(File::userHomeDirectory).getChildFile("Applications/" + app + ".app").exists();
            if (!installed) continue;
            script << "try\nif application \"" << app << "\" is running then\ntell application \"" << app << "\"\n"
                   << "repeat with w in windows\ntry\nrepeat with i from (count of tabs of w) to 1 by -1\ntry\n"
                   << "set u to URL of tab i of w\nif u contains " << k1 << " or u contains " << k2 << " then close tab i of w\n"
                   << "end try\nend repeat\nend try\nend repeat\nend tell\nend if\nend try\n";
        }
        return script;
    }
    // closes the last chart's browser tab (if any), then opens url there (empty: only close)
    inline void replaceBrowserChart (const String & url)
    {
        const String old = lastBrowserChart();
        lastBrowserChart() = url;
        if (old.isEmpty()) { if (url.isNotEmpty()) openInBrowser(url); return; }
       #if JUCE_MAC
        const String script = closeTabsScript(old);
        if (noBrowser()) {
            std::cout << "BROWSER would close the last chart's tab: " << old << (script.isEmpty() ? " (no browser to ask)" : "") << std::endl;
            if (url.isNotEmpty()) openInBrowser(url);
            return;
        }
        if (script.isEmpty()) { if (url.isNotEmpty()) openInBrowser(url); return; }
        // in the background (the Mac may be asking you to allow it); the new chart opens once it's done
        Thread::launch([script, url] {
            ChildProcess p;
            if (p.start(StringArray { "/usr/bin/osascript", "-e", script }, 0)) p.waitForProcessToFinish(10000);
            if (url.isNotEmpty()) MessageManager::callAsync([url] { openInBrowser(url); });
        });
       #else
        if (url.isNotEmpty()) openInBrowser(url);
       #endif
    }

    // true = charts show in the SonobusTW Chart window (a setting, kept in step by the editor)
    inline bool & inApp() { static bool b = false; return b; }
    // TW254: open the Chart window on the other screen (when there are two or more)
    inline bool & otherScreen() { static bool b = true; return b; }
    // where SonobusTW's main window is (on screen), so the chart goes on another screen
    inline std::function<juce::Rectangle<int>()> & mainWindowArea() { static std::function<juce::Rectangle<int>()> f; return f; }
    // the spot you last moved / sized the Chart window to (kept in SonobusTW's settings folder)
    inline File placeFile() { return supportDir() == File() ? File() : supportDir().getChildFile("SonobusTW Chart Window.txt"); }
    inline juce::Rectangle<int> rememberedPlace()
    {
        const File f = placeFile();
        if (f == File() || !f.existsAsFile()) return {};
        const auto t = StringArray::fromTokens(f.loadFileAsString().trim(), " ", "");
        if (t.size() != 4) return {};
        return { t[0].getIntValue(), t[1].getIntValue(), t[2].getIntValue(), t[3].getIntValue() };
    }
    inline void rememberPlace (juce::Rectangle<int> r)
    {
        const File f = placeFile();
        if (f == File() || r.getWidth() < 100 || r.getHeight() < 100) return;
        f.replaceWithText(String(r.getX()) + " " + String(r.getY()) + " " + String(r.getWidth()) + " " + String(r.getHeight()));
    }
    inline void forgetPlace() { const File f = placeFile(); if (f != File()) f.deleteFile(); }
    // the screens (test copies: TW_FAKE_SCREEN="x,y,w,h" adds a pretend second screen)
    inline Array<juce::Rectangle<int>> screenAreas()
    {
        Array<juce::Rectangle<int>> a;
        for (auto & d : Desktop::getInstance().getDisplays().displays) a.add(d.userArea);
        const auto fake = StringArray::fromTokens(SystemStats::getEnvironmentVariable("TW_FAKE_SCREEN", {}), ",", "");
        if (fake.size() == 4) a.add({ fake[0].getIntValue(), fake[1].getIntValue(), fake[2].getIntValue(), fake[3].getIntValue() });
        return a;
    }
    // where the Chart window goes when it opens: your remembered spot (if it's on a screen that's there), else the
    // other screen (filling most of it), else the middle of the screen SonobusTW is on
    inline juce::Rectangle<int> chooseChartPlace (juce::Rectangle<int> size, String & why)
    {
        const auto screens = screenAreas();
        if (screens.isEmpty()) { why = "no screens?"; return {}; }
        const auto mainArea = mainWindowArea() ? mainWindowArea()() : juce::Rectangle<int>();
        int mainScreen = 0;
        for (int i = 0; i < screens.size(); ++i) if (!mainArea.isEmpty() && screens[i].contains(mainArea.getCentre())) { mainScreen = i; break; }
        const auto spot = rememberedPlace();
        if (!spot.isEmpty())
            for (auto & s : screens)
                if (s.contains(spot.getCentre())) { why = "where you last put it"; return spot.constrainedWithin(s); }
        if (otherScreen() && screens.size() > 1) {
            int best = -1;
            for (int i = 0; i < screens.size(); ++i)
                if (i != mainScreen && (best < 0 || screens[i].getWidth() * screens[i].getHeight() > screens[best].getWidth() * screens[best].getHeight())) best = i;
            why = "the other screen";
            return screens[best].reduced(jmin(30, screens[best].getWidth() / 20), jmin(30, screens[best].getHeight() / 20));
        }
        const auto s = screens[mainScreen];
        why = screens.size() > 1 ? "this screen (Open on: This screen)" : "this screen (the only one)";
        juce::ignoreUnused(size);   // (the usual size, 900 x 1000, not whatever it was last: it may have filled the other screen)
        return juce::Rectangle<int>(jmin(900, s.getWidth() - 40), jmin(1000, s.getHeight() - 40)).withCentre(s.getCentre());
    }
    // TW200: multi-page charts one page under another (scroll down), instead of the Lounge viewer's pages side by side
    inline bool & scrollPages() { static bool b = true; return b; }
    inline bool & shownScroll() { static bool b = true; return b; }   // TW201: the Chart pages setting when the window's chart was loaded
    // a Sonobus Lounge chart (pdfview.html?file=/.../Songs/x.pdf): the address of the PDF itself (empty if it isn't one)
    inline String loungePdfUrl (const String & url)
    {
        if (!url.containsIgnoreCase("pdfview.html")) return {};
        const URL u(url);
        const auto names = u.getParameterNames();
        const auto values = u.getParameterValues();
        String file;
        for (int i = 0; i < names.size(); ++i)
            if (names[i] == "file") file = values[i];
        if (!file.startsWithChar('/') || !file.endsWithIgnoreCase(".pdf") || u.getDomain().isEmpty()) return {};
        StringArray parts;
        parts.addTokens(file.substring(1), "/", "");
        for (auto & p : parts) p = URL::addEscapeChars(URL::removeEscapeChars(p), false);   // (the name comes already %-coded)
        return url.upToFirstOccurrenceOf("://", true, false) + u.getDomain() + "/" + parts.joinIntoString("/");
    }
    // TW200/TW202: for your web browser (and the Chart window on Windows): with Vertical on, a Lounge chart opens as the
    // PDF itself, asking for whole pages ("#view=Fit": Chrome, Edge and Firefox follow it; Safari doesn't). Anything else unchanged.
    inline String pagesUrl (const String & url)
    {
        if (!scrollPages()) return url;
        const String pdf = loungePdfUrl(url);
        return pdf.isEmpty() ? url : pdf + "#view=Fit&zoom=page-fit";
    }
    // TW202: true when the Chart window (Mac) draws a Lounge chart's pages itself, one under another, each a whole page
    inline bool drawsVertical (const String & url)
    {
       #if JUCE_MAC
        return scrollPages() && loungePdfUrl(url).isNotEmpty();
       #else
        ignoreUnused(url);
        return false;
       #endif
    }
    // TW202: runs in the Lounge viewer's page (same website as the PDF): draws every page one under another, each
    // sized so the whole page fits the window; scroll down for the next. Page-turner keys (arrows, Page Up/Down,
    // space) scroll one page. If anything goes wrong it falls back to the PDF itself.
    inline String verticalJs()
    {
        return R"JS((async function () {
  if (window.__twVertical) return;
  window.__twVertical = true;
  const LIB = 'https://cdnjs.cloudflare.com/ajax/libs/pdf.js/4.10.38/';
  const file = new URLSearchParams(location.search).get('file');
  const src = new URL(file, location.href).href;
  try {
    document.head.insertAdjacentHTML('beforeend', '<style>html,body{margin:0!important;padding:0!important;height:auto!important;min-height:100%;display:block!important;overflow:auto!important;background:#17093a!important}' +
      '#twv{display:flex;flex-direction:column;align-items:center;gap:10px;padding:8px 0 12px}#twv canvas{background:#fff;box-shadow:0 1px 6px rgba(0,0,0,.6)}' +
      '#twvmsg{color:#fff;font:14px system-ui,sans-serif;padding:20px;text-align:center}</style>');
    document.body.innerHTML = '<div id="twv"><div id="twvmsg">Loading song...</div></div>';
    const box = document.getElementById('twv');
    addEventListener('keydown', e => {
      if (e.ctrlKey || e.metaKey || e.altKey) return;
      const step = ['ArrowRight', 'ArrowDown', 'PageDown', ' '].includes(e.key) ? 1 : ['ArrowLeft', 'ArrowUp', 'PageUp'].includes(e.key) ? -1 : 0;
      if (!step) return;
      e.preventDefault(); e.stopImmediatePropagation();
      scrollBy({ top: step * (innerHeight - 30), behavior: 'smooth' });
    }, true);
    const lib = await import(LIB + 'pdf.min.mjs');
    lib.GlobalWorkerOptions.workerSrc = LIB + 'pdf.worker.min.mjs';
    const pdf = await lib.getDocument(src).promise;
    let round = 0;
    async function draw() {
      const mine = ++round;
      const sharp = Math.min(devicePixelRatio || 1, 3);
      const canvases = [];
      for (let n = 1; n <= pdf.numPages; n++) {
        const page = await pdf.getPage(n);
        const one = page.getViewport({ scale: 1 });
        const s = Math.max(0.1, Math.min((innerHeight - 20) / one.height, (innerWidth - 24) / one.width));
        const vp = page.getViewport({ scale: s * sharp });
        const c = document.createElement('canvas');
        c.width = Math.floor(vp.width); c.height = Math.floor(vp.height);
        c.style.width = Math.floor(one.width * s) + 'px'; c.style.height = Math.floor(one.height * s) + 'px';
        c.setAttribute('aria-label', 'Page ' + n);
        await page.render({ canvasContext: c.getContext('2d'), viewport: vp }).promise;
        if (mine !== round) return;
        canvases.push(c);
        if (n === 1) { box.replaceChildren(c); scrollTo(0, 0); } else box.appendChild(c);
      }
      document.title = 'twvertical ' + pdf.numPages;
    }
    await draw();
    let wait;
    addEventListener('resize', () => { clearTimeout(wait); wait = setTimeout(draw, 200); });
  } catch (err) {
    location.replace(src);
  }
})();)JS";
    }

    // TW274: 305Keepers and NJAMP charts show as pictures (each page drawn by SonobusTW), never as the PDF
    // itself, so there's no PDF viewer with its download / save button. The PDF is read from a small page on
    // the same website (a JSON file - no scripts of its own), then drawn there. Mac (the Chart window).
    inline String picturesPdf (const String & url)   // the PDF to draw as pictures ("" = not one of those)
    {
       #if JUCE_MAC
        const String host = URL(url).getDomain().fromLastOccurrenceOf("www.", false, false).toLowerCase();
        const String path = url.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
        if (host == "305keepers.com" && path.endsWithIgnoreCase("/pdf.php")) return url;
        if (host == "njamp.us" && path.endsWithIgnoreCase(".pdf")) return url;
       #else
        ignoreUnused(url);
       #endif
        return {};
    }
    inline String picturesHostPage (const String & pdf)   // the small same-website page they're drawn on
    {
        return URL(pdf).getDomain().containsIgnoreCase("305keepers") ? "https://305keepers.com/rooms/A.json" : "https://njamp.us/search/sonobustw-chart";
    }
    inline String picturesSiteHome (const String & pdf)   // "Open in web browser": the website, not the PDF
    {
        return URL(pdf).getDomain().containsIgnoreCase("305keepers") ? "https://305keepers.com/" : "https://njamp.us/";
    }
    inline String picturesJs (const String & pdf)
    {
        return "(async function () {\n  const src = " + JSON::toString(var(pdf)) + ";\n" + R"JS(
  if (window.__twPictures) return;
  window.__twPictures = true;
  const LIB = 'https://cdnjs.cloudflare.com/ajax/libs/pdf.js/4.10.38/';
  document.open();
  document.write('<!doctype html><html><head><meta charset="utf-8"><title>chart</title><style>html,body{margin:0;padding:0;background:#17093a;overflow:auto}' +
    '#twv{display:flex;flex-direction:column;align-items:center;gap:10px;padding:8px 0 12px}#twv canvas{background:#fff;box-shadow:0 1px 6px rgba(0,0,0,.6)}' +
    '#twvmsg{color:#fff;font:14px system-ui,sans-serif;padding:20px;text-align:center}</style></head><body oncontextmenu="return false"><div id="twv"><div id="twvmsg">Loading song...</div></div></body></html>');
  document.close();
  const box = document.getElementById('twv');
  addEventListener('keydown', e => {
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    const step = ['ArrowRight', 'ArrowDown', 'PageDown', ' '].includes(e.key) ? 1 : ['ArrowLeft', 'ArrowUp', 'PageUp'].includes(e.key) ? -1 : 0;
    if (!step) return;
    e.preventDefault(); e.stopImmediatePropagation();
    scrollBy({ top: step * (innerHeight - 30), behavior: 'smooth' });
  }, true);
  try {
    const lib = await import(LIB + 'pdf.min.mjs');
    lib.GlobalWorkerOptions.workerSrc = LIB + 'pdf.worker.min.mjs';
    const pdf = await lib.getDocument(src).promise;
    let round = 0;
    async function draw() {
      const mine = ++round;
      const sharp = Math.min(devicePixelRatio || 1, 3);
      for (let n = 1; n <= pdf.numPages; n++) {
        const page = await pdf.getPage(n);
        const one = page.getViewport({ scale: 1 });
        const s = Math.max(0.1, Math.min((innerHeight - 20) / one.height, (innerWidth - 24) / one.width));
        const vp = page.getViewport({ scale: s * sharp });
        const c = document.createElement('canvas');
        c.width = Math.floor(vp.width); c.height = Math.floor(vp.height);
        c.style.width = Math.floor(one.width * s) + 'px'; c.style.height = Math.floor(one.height * s) + 'px';
        c.setAttribute('aria-label', 'Page ' + n);
        await page.render({ canvasContext: c.getContext('2d'), viewport: vp }).promise;
        if (mine !== round) return;
        if (n === 1) { box.replaceChildren(c); scrollTo(0, 0); } else box.appendChild(c);
      }
      document.title = 'twpictures ' + pdf.numPages;
    }
    await draw();
    let wait;
    addEventListener('resize', () => { clearTimeout(wait); wait = setTimeout(draw, 200); });
  } catch (err) {
    document.getElementById('twvmsg').textContent = 'This chart could not be shown (' + (err && err.message ? err.message : err) + ').';
    document.title = 'twpictures failed';
  }
})();)JS";
    }

    // the last chart shown in the Chart window: where it is now (after any clicks) and its song
    struct Last { String url, title; };
    inline Last & last() { static Last l; return l; }

    // called when the Chart window opens or closes (the song card's button follows it)
    inline std::function<void()> & onChanged() { static std::function<void()> f; return f; }
    inline void changed() { if (auto & f = onChanged()) f(); }
    inline std::function<void()> & onClosed() { static std::function<void()> f; return f; }   // TW223: you closed the Chart window
    // TW219: a chart (PDF) clicked on a web page in the Chart window: called for everyone (title, link)
    inline std::function<void (const String &, const String &)> & onPick() { static std::function<void (const String &, const String &)> f; return f; }
    // TW226: you followed a link in the Chart window (the address, and the page you were on)
    inline std::function<void (const String &, const String &)> & onFollowed() { static std::function<void (const String &, const String &)> f; return f; }
    // the same address? (https/http, www., a / at the end and #... don't matter)
    inline String linkKey (const String & u)
    {
        String k = u.upToFirstOccurrenceOf("#", false, false).fromFirstOccurrenceOf("://", false, false).toLowerCase();
        if (k.startsWith("www.")) k = k.substring(4);
        return k.trimCharactersAtEnd("/");
    }
    // TW219: on a web page, clicking a link to a PDF chart tells SonobusTW (instead of just opening it)
    inline String pickJs()
    {
        return "(function(){ if (window.__twPick) return; window.__twPick = 1;"
               " document.addEventListener('click', function(e) {"
               "  var a = e.target && e.target.closest ? e.target.closest('a') : null;"
               "  if (!a || !/\\.pdf([?#]|$)/i.test(a.href)) return;"
               "  e.preventDefault(); e.stopPropagation();"
               "  var f = document.createElement('iframe'); f.style.display = 'none';"
               "  f.src = 'sonobustw://pick?t=' + encodeURIComponent((a.textContent || '').replace(/\\s+/g, ' ').trim()) + '&u=' + encodeURIComponent(a.href);"
               "  document.body.appendChild(f); setTimeout(function(){ f.remove(); }, 1000);"
               " }, true); })();";
    }

    // TW188: on Windows these pages show in Microsoft Edge's engine (WebView2). The old
    // Internet Explorer engine (JUCE's default there) can't run today's web pages: it pops up
    // "An error has occurred in the script on this page". Edge's engine comes with Windows
    // 10/11; WebView2Loader.dll sits next to the program. If either is missing, JUCE quietly
    // falls back to the old engine.
    inline WebBrowserComponent::Options browserOptions()
    {
        WebBrowserComponent::Options o;
       #if JUCE_WINDOWS
        const auto exe = File::getSpecialLocation(File::currentExecutableFile);
        o = o.withBackend(WebBrowserComponent::Options::Backend::webview2)
             .withWinWebView2Options(WebBrowserComponent::Options::WinWebView2{}
                 .withDLLLocation(exe.getSiblingFile("WebView2Loader.dll"))
                 // its files go with the app's settings (Program Files can't be written to)
                 .withUserDataFolder(File::getSpecialLocation(File::userApplicationDataDirectory)
                                         .getChildFile("SonobusTW-WebView2").getChildFile(exe.getFileNameWithoutExtension()))
                 .withStatusBarDisabled());
       #endif
        return o;
    }

    class Browser : public WebBrowserComponent
    {
    public:
        Browser() : WebBrowserComponent(browserOptions().withKeepPageLoadedWhenBrowserIsHidden()) {}   // Open Chart: as you left it
        void show (const String & url)
        {
            expected = url;   // TW226: SonobusTW's own load, not a link you followed
            // TW184: straight into the web view, exactly as given (after a Google Doc, the tiny
            // page below never moved on, and the next chart stayed blank)
           #if JUCE_MAC
            prepareView();
            for (auto * ch : getChildren())
                if (auto * nv = dynamic_cast<NSViewComponent*>(ch))
                    if (twLoadWebViewURL(nv->getView(), url.toRawUTF8())) return;
           #elif JUCE_WINDOWS
            goToURL(url);   // TW188: Windows loads the address exactly as given
            return;
           #endif
            // JUCE re-escapes every "%" in an address it loads (that breaks some chart
            // addresses), so jump there from a tiny page instead (its text arrives unchanged)
            goToURL("data:text/html,<script>location.replace(" + JSON::toString(var(url)) + ")</script>");
        }
        void show (const String & url, double shownAt)
        {
            startedAt = shownAt;
            vertical = drawsVertical(url);   // TW202
            pictures = picturesPdf(url);     // TW274: 305Keepers / NJAMP: drawn as pictures on a small page of that website
            if (pictures.isNotEmpty()) { std::cout << "CHART pictures: " << url << std::endl; show(picturesHostPage(pictures)); return; }
            show(url);
        }
        void pageFinishedLoading (const String & url) override
        {
            if (url.startsWithIgnoreCase("http") && pictures.isNotEmpty() && url.startsWith(picturesHostPage(pictures))) {   // TW274
                const bool ok = runJavascript(picturesJs(pictures));
                std::cout << "CHART pictures " << (ok ? "drawn by SonobusTW" : "could NOT be drawn") << " after " << String((Time::getMillisecondCounterHiRes() - startedAt) / 1000.0, 1) << " s" << std::endl;
                last().url = picturesSiteHome(pictures);   // (Open in web browser: the website, not the PDF)
                if (noBrowser() && SystemStats::getEnvironmentVariable("TW_NOPROBE", {}).isEmpty()) probe(0);
                return;
            }
            if (url.startsWithIgnoreCase("http")) {
                pictures.clear();   // TW274: (another page now)
                last().url = url;   // "Open in web browser" opens what you're looking at
                // TW202: Vertical: draw this Lounge chart's pages one under another, whole pages (Mac)
                if (vertical && url.containsIgnoreCase("pdfview.html")) {
                    const bool ok = runJavascript(verticalJs());
                    std::cout << "CHART vertical pages " << (ok ? "drawn by SonobusTW" : "could NOT be drawn") << std::endl;
                    last().url = pagesUrl(url);   // (your browser: the PDF itself)
                }
                // TW219: a page of charts: clicking one calls it (its name shows in Now Playing for everyone)
                if (!url.containsIgnoreCase("pdfview.html") && !url.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false).endsWithIgnoreCase(".pdf"))
                    runJavascript(pickJs());
                std::cout << "CHART window loaded after " << String((Time::getMillisecondCounterHiRes() - startedAt) / 1000.0, 1) << " s: " << url << std::endl;
                if (noBrowser() && SystemStats::getEnvironmentVariable("TW_NOPROBE", {}).isEmpty()) probe(0);   // test copies: how the chart page is doing
            }
        }
        bool pageAboutToLoad (const String & url) override
        {
            prepareView();   // (the web view exists by now)
            // TW214: an http:// page (not https://) isn't secure: ask first (once per website until SonobusTW quits;
            // TW216: or always, if you ticked "Remember my answer" - then it opens, or stays shut, without asking)
            // TW310: SonobusTW's own chart page (a dropped or Google Drive chart) is on this Mac only: no warning
            String ownId;
            if (url.startsWithIgnoreCase("http:") && !TwCharts::Store::isViewerUrl(url, ownId) && !insecureAllowed(URL(url).getDomain())) {
                const String site = URL(url).getDomain();
                if (rememberedAnswer(site) == "block") { std::cout << "CHART not-secure page " << site << ": not opened (remembered answer)" << std::endl; return false; }
                warnInsecure(url);
                return false;
            }
            if (noBrowser() && !url.startsWithIgnoreCase("sonobustw:")) std::cout << "CHART about to load: " << url.substring(0, 110) << std::endl;   // test copies
            // TW226: a link followed on the page you were on (maybe a song on a songlist page: called, see the editor)
            if (url.startsWithIgnoreCase("http")) {
                if (expected.isNotEmpty() && linkKey(url) == linkKey(expected)) expected.clear();
                else {
                    const String from = last().url;
                    if (from.isNotEmpty() && linkKey(url) != linkKey(from) && URL(url).getDomain().fromLastOccurrenceOf("www.", false, false) == URL(from).getDomain().fromLastOccurrenceOf("www.", false, false))
                        MessageManager::callAsync([url, from] { if (auto & f = onFollowed()) f(url, from); });
                }
            }
            if (url.startsWithIgnoreCase("sonobustw://pick")) {   // TW219: a chart clicked on the page
                const String t = URL::removeEscapeChars(url.fromFirstOccurrenceOf("?t=", false, false).upToFirstOccurrenceOf("&u=", false, false));
                const String u = URL::removeEscapeChars(url.fromFirstOccurrenceOf("&u=", false, false));
                std::cout << "CHART clicked on the page: \"" << t << "\" " << u << std::endl;
                if (u.startsWithIgnoreCase("http"))
                    MessageManager::callAsync([t, u] { if (auto & f = onPick()) f(t, u); });
                return false;
            }
            if (url.startsWithIgnoreCase("sonobustw://chartstate")) {
                std::cout << "CHART page at " << String((Time::getMillisecondCounterHiRes() - startedAt) / 1000.0, 1) << " s: "
                          << URL::removeEscapeChars(url.fromFirstOccurrenceOf("?s=", false, false)) << std::endl;
                return false;
            }
            return true;
        }
        // TW174b: keep drawing even when the window is covered (the web view is made when shown)
        // TW184: also tried before every page loads - when the window first showed, the web view
        // might not have been there yet, and then it never happened. And the web view names itself
        // Safari (which it is), so Google Docs etc. don't say "This browser version is no longer supported".
        void visibilityChanged() override
        {
            WebBrowserComponent::visibilityChanged();
            if (isShowing()) prepareView();
        }
        void prepareView()
        {
           #if JUCE_MAC
            if (awake && named) return;
            for (auto * ch : getChildren())
                if (auto * nv = dynamic_cast<NSViewComponent*>(ch)) {
                    if (!awake) {
                        awake = twKeepWebViewAwake(nv->getView());
                        std::cout << "CHART window keeps drawing when covered: " << (awake ? "yes" : "no") << std::endl;
                    }
                    if (!named) {
                        named = twSetWebViewUserAgent(nv->getView(), "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.5 Safari/605.1.15");
                        std::cout << "CHART window names itself Safari: " << (named ? "yes" : "no") << std::endl;
                    }
                }
           #endif
        }
        bool awake = false, named = false;
        String expected;   // TW226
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
        double startedAt = 0.0;
        bool vertical = false;   // TW202: draw a Lounge chart's pages one under another once it has loaded
        String pictures;         // TW274: the 305Keepers / NJAMP PDF being drawn as pictures
        // TW214: websites you said to open even though they're http:// (this session)
        static StringArray & insecureOk() { static StringArray a; return a; }
        static bool matches (const String & site, const String & ok)   // that website or one of its sub-addresses (xyz.site.com)
        {
            return site.equalsIgnoreCase(ok) || site.endsWithIgnoreCase("." + ok);
        }
        static bool insecureAllowed (const String & site)
        {
            for (auto & ok : insecureOk())
                if (matches(site, ok)) return true;
            return rememberedAnswer(site) == "open";
        }
        // TW216: answers you asked SonobusTW to remember, kept in "SonobusTW Chart Sites.txt" in its settings
        // folder (test copies: their own file). One line per website: "open site" or "block site".
        static File rememberedFile()
        {
            if (supportDir() == File()) return {};
            return supportDir().getChildFile(noBrowser() ? "SonobusTW-test Chart Sites.txt" : "SonobusTW Chart Sites.txt");
        }
        static String rememberedAnswer (const String & site)
        {
            const File f = rememberedFile();
            if (f == File() || !f.existsAsFile()) return {};
            StringArray lines; lines.addLines(f.loadFileAsString());
            for (auto & l : lines)
                if (matches(site, l.fromFirstOccurrenceOf(" ", false, false).trim()))
                    return l.upToFirstOccurrenceOf(" ", false, false).trim();
            return {};
        }
        static void rememberAnswer (const String & site, bool open)
        {
            const File f = rememberedFile();
            if (f == File()) return;
            StringArray lines;
            if (f.existsAsFile()) lines.addLines(f.loadFileAsString());
            for (int i = lines.size(); --i >= 0;)
                if (lines[i].trim().isEmpty() || lines[i].fromFirstOccurrenceOf(" ", false, false).trim().equalsIgnoreCase(site)) lines.remove(i);
            lines.add((open ? "open " : "block ") + site);
            f.replaceWithText(lines.joinIntoString("\n") + "\n");
            std::cout << "CHART remembered: " << (open ? "open " : "block ") << site << std::endl;
        }
        void warnInsecure (const String & url)
        {
            const String site = URL(url).getDomain();
            std::cout << "CHART not-secure page: warning shown for " << site << std::endl;
            Component::SafePointer<Browser> safeThis(this);
            auto answer = [safeThis, url, site] (bool open, bool remember) {
                std::cout << "CHART not-secure page " << site << ": " << (open ? "opened anyway" : "not opened") << (remember ? " (remembered)" : "") << std::endl;
                if (remember) rememberAnswer(site, open);
                if (!open || safeThis == nullptr) return;
                insecureOk().addIfNotAlreadyThere(site, true);
                safeThis->show(url);
            };
            // test copies: TW_HTTP_ANSWER = open / cancel, + "-remember" to tick the box
            const String testAnswer = SystemStats::getEnvironmentVariable("TW_HTTP_ANSWER", {});
            const String text = TRANS("This page starts with http:// (not https://), so its connection isn't secure: other people on the network could see it or change what it shows. Don't type passwords or personal details on it.")
                              + "\n\n" + url.substring(0, 200) + "\n\n" + TRANS("Open it anyway?");
            // TW216: SonobusTW's own box (the Mac's can't hold a tick box): Open anyway / Cancel, and "Remember my answer"
            auto * aw = new AlertWindow(TRANS("Not a secure page"), text, MessageBoxIconType::WarningIcon, this);
            auto remember = std::make_shared<ToggleButton>(TRANS("Remember my answer for this website"));
            remember->setName({});   // (the box would also show its name as a heading above it)
            remember->setSize(360, 26);
            aw->addCustomComponent(remember.get());
            aw->addButton(TRANS("Open anyway"), 1, KeyPress(KeyPress::returnKey));
            aw->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));
            aw->enterModalState(true, ModalCallbackFunction::create([answer, remember] (int result) {
                answer(result == 1, remember->getToggleState());
            }), true);
            if (testAnswer.isNotEmpty()) {
                Component::SafePointer<AlertWindow> safeAw(aw);
                const String pics = SystemStats::getEnvironmentVariable("SONGSEARCH_PICS", {});
                Timer::callAfterDelay(1500, [safeAw, remember, testAnswer, pics] {
                    if (safeAw == nullptr) return;
                    if (pics.isNotEmpty()) {   // a picture of the warning
                        const File f = File(pics).getChildFile("warning-" + String(Time::getMillisecondCounter() / 1000) + ".png");
                        FileOutputStream out(f);
                        if (out.openedOk()) { PNGImageFormat().writeImageToStream(safeAw->createComponentSnapshot(safeAw->getLocalBounds(), true, 2.0f), out); std::cout << "CHART warning picture " << f.getFullPathName() << std::endl; }
                    }
                    remember->setToggleState(testAnswer.endsWith("-remember"), dontSendNotification);
                    safeAw->exitModalState(testAnswer.startsWith("open") ? 1 : 0);
                });
            }
        }
    private:
        void probe (int n)
        {
            if (n > 20) return;
            runJavascript("(function(){ var m = document.getElementById('message'); var c = document.querySelectorAll('canvas');"
                          " var s = 'message=' + (m ? JSON.stringify(m.textContent) + (m.hidden ? '(hidden)' : '') : 'none') + ' canvases=' + c.length"
                          " + ' type=' + document.contentType + ' size=' + innerWidth + 'x' + innerHeight + ' hidden=' + document.hidden + ' safari=' + /Version\\/[0-9.]+ Safari/.test(navigator.userAgent) + ' text=' + JSON.stringify((document.body ? document.body.innerText : '').replace(/\\s+/g, ' ').slice(0, 90)) + ' files=' + performance.getEntriesByType('resource')"
                          ".map(function(e){ return e.name.split('/').pop().split('?')[0].slice(0,24) + ':' + Math.round(e.duration); }).join(',');"
                          " var f = document.createElement('iframe'); f.style.display = 'none'; f.src = 'sonobustw://chartstate?s=' + encodeURIComponent(s);"
                          " document.body.appendChild(f); setTimeout(function(){ f.remove(); }, 500); })();");
            Component::SafePointer<Browser> safeThis(this);
            Timer::callAfterDelay(1000, [safeThis, n] { if (safeThis) safeThis->probe(n + 1); });
        }
    public:
        bool snapshot (const String & path)   // test copies
        {
           #if JUCE_MAC
            for (auto * ch : getChildren())
                if (auto * nv = dynamic_cast<NSViewComponent*>(ch))
                    return twSnapshotWebView(nv->getView(), path.toRawUTF8());
           #endif
            ignoreUnused(path);
            return false;
        }
        // links that want a new tab/window open in your web browser
        void newWindowAttemptingToLoad (const String & url) override { openInBrowser(url); }
    };

    class Content : public Component
    {
    public:
        Content()
        {
            title.setFont(Font(16.0f, Font::bold));
            title.setColour(Label::textColourId, Colour(0xffe8a33d));
            addAndMakeVisible(title);
            webButton.setButtonText(TRANS("Open in web browser"));
            webButton.setTooltip(TRANS("Show this chart in your normal web browser instead"));
            webButton.onClick = [] { if (last().url.isNotEmpty()) replaceBrowserChart(last().url); };   // TW238: closes the last chart's tab
            addAndMakeVisible(webButton);
            addAndMakeVisible(browser);
            setSize(900, 1000);
        }
        void show (const String & url, const String & songTitle)
        {
            title.setText(songTitle, dontSendNotification);
            browser.show(url, Time::getMillisecondCounterHiRes());
        }
        void resized() override
        {
            auto r = getLocalBounds();
            auto top = r.removeFromTop(36).reduced(8, 4);
            webButton.setBounds(top.removeFromRight(160));
            top.removeFromRight(8);
            title.setBounds(top);
            browser.setBounds(r);
        }
        void paint (Graphics & g) override { g.fillAll(TwTheme::tint(Colour(0xff22344a))); }
        bool snapshot (const String & path) { return browser.snapshot(path); }   // test copies
        bool runJs (const String & js) { return browser.runJavascript(js); }   // test copies
        void unload() { browser.show("about:blank"); }   // TW249: an empty page in place of the chart (frees its memory)
    private:
        Label title;
        TextButton webButton;
        Browser browser;
    };

    class Window : public DocumentWindow
    {
    public:
        Window() : DocumentWindow(TRANS("SonobusTW Chart"), TwTheme::tint(Colour(0xff1c1c1c)), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(new Content(), true);
            setResizable(true, false);
            place();   // TW254
            setVisible(true);
        }
        // TW254: put it where it goes (see chooseChartPlace)
        void place()
        {
            String why;
            const auto r = chooseChartPlace(getBounds(), why);
            if (r.isEmpty()) return;
            placing = true;
            setBounds(r);
            placing = false;
            placedAt = Time::getMillisecondCounter();   // (the Mac settling it on screen isn't you moving it)
            std::cout << "CHARTWIN placed on " << why << ": " << r.toString() << std::endl;
        }
        // you moved or resized it: remember that spot
        void moved() override { DocumentWindow::moved(); keepPlace(); }
        void resized() override { DocumentWindow::resized(); keepPlace(); }
        void keepPlace() { if (!placing && isVisible() && isOnDesktop() && Time::getMillisecondCounter() - placedAt > 1500) rememberPlace(getScreenBounds()); }
        bool placing = false;
        uint32 placedAt = 0;
        void closeButtonPressed() override;
        Content * content() { return dynamic_cast<Content*>(getContentComponent()); }
    };

    inline std::unique_ptr<Window> & window() { static std::unique_ptr<Window> w; return w; }
    // TW174b: closing only hides the window - its page stays alive. (A brand-new web view could get
    // stuck on "Loading song..." with Lounge charts after the old one was thrown away.)
    inline bool isOpen() { return window() != nullptr && window()->isVisible(); }

    // TW249: 10 minutes after you close the Chart window, its page is emptied, so a chart site (often full
    // of ads) stops running and using memory in the background. Opening the chart again then loads it fresh.
    // (The window itself is kept - see TW174b above.) Test copies: TW_CHART_UNLOAD_SECS sets the wait.
    inline bool & unloaded() { static bool u = false; return u; }
    struct UnloadTimer : public Timer
    {
        void timerCallback() override
        {
            stopTimer();
            if (window() == nullptr || window()->isVisible() || unloaded()) return;
            if (auto * c = window()->content()) { c->unload(); unloaded() = true; std::cout << "CHART page emptied (closed for a while)" << std::endl; }
        }
    };
    inline UnloadTimer & unloadTimer() { static UnloadTimer t; return t; }
    inline int unloadAfterMs()
    {
        const String e = SystemStats::getEnvironmentVariable("TW_CHART_UNLOAD_SECS", {});
        return e.isNotEmpty() ? jmax(1, e.getIntValue()) * 1000 : 10 * 60 * 1000;
    }

    inline void close()
    {
        if (!isOpen()) return;
        std::cout << "CHART window closed" << std::endl;
        window()->setVisible(false);
        unloadTimer().startTimer(unloadAfterMs());   // TW249
        changed();
        if (auto & f = onClosed()) MessageManager::callAsync([] { if (auto & g = onClosed()) g(); });   // TW223
    }
    inline void Window::closeButtonPressed() { close(); }

    // shows the Chart window again as it was (no reload); false if there's nothing to show
    inline bool reshow()
    {
        if (window() == nullptr || last().url.isEmpty()) return false;
        if (unloaded()) { std::cout << "CHART page was emptied: loading it again" << std::endl; return false; }   // TW249
        if (shownScroll() != scrollPages()) return false;   // TW201: Chart pages was changed since: load it again the new way
        std::cout << "CHART window shown again: \"" << last().title << "\"" << std::endl;
        window()->setVisible(true);
        window()->toFront(true);
        changed();
        return true;
    }

    // TW216: websites whose not-secure answer is remembered (Call a song > Forget websites)
    inline int rememberedSites()
    {
        const File f = Browser::rememberedFile();
        if (f == File() || !f.existsAsFile()) return 0;
        StringArray lines; lines.addLines(f.loadFileAsString()); lines.removeEmptyStrings();
        return lines.size();
    }
    inline int forgetRememberedSites()   // also the ones opened this session; returns how many
    {
        const int n = rememberedSites();
        const File f = Browser::rememberedFile();
        if (f != File()) f.deleteFile();
        Browser::insecureOk().clear();
        std::cout << "CHART forgot remembered not-secure websites: " << n << std::endl;
        return n;
    }

    // shows a chart in the Chart window (opening it), whatever the setting
    inline void showInWindow (String url, const String & songTitle)
    {
        if (url.isEmpty()) return;
        if (!drawsVertical(url)) url = pagesUrl(url);   // TW200 (TW202: on a Mac the window draws Vertical itself)
        shownScroll() = scrollPages();
        std::cout << "CHART window shows \"" << songTitle << "\": " << url << std::endl;
        unloadTimer().stopTimer(); unloaded() = false;   // TW249
        last().url = url;
        last().title = songTitle;
        const bool wasOpen = isOpen();
        if (window() == nullptr) window() = std::make_unique<Window>();
        else if (!wasOpen) window()->place();   // TW254 (a screen may have been plugged in or out since)
        window()->setName(songTitle.isNotEmpty() ? TRANS("SonobusTW Chart") + " - " + songTitle : TRANS("SonobusTW Chart"));
        if (auto * c = window()->content()) c->show(url, songTitle);
        window()->setVisible(true);
        if (!noBrowser() && !Process::isForegroundProcess()) Process::makeForegroundProcess();   // (not test copies)
        window()->toFront(true);
        if (!wasOpen) changed();
    }

    // TW179: charts opened in your web browser this session (each one is a new tab there). At 10,
    // onManyTabs runs once (the editor offers to switch to the Chart window)
    inline int & browserCharts() { static int n = 0; return n; }
    inline std::function<void()> & onManyTabs() { static std::function<void()> f; return f; }
    constexpr int manyTabs = 10;

    // TW261: a chart for the tablet page (a Lounge viewer link: its PDF, so the page draws it)
    inline void toTabletNow (const String & url, const String & songTitle, const String & info = {})
    {
        if (! TabletChart::server().running()) return;
        String chartId;
        if (TwCharts::Store::isViewerUrl(url, chartId)) { TabletChart::publish(url, songTitle, info, "twchart:" + chartId); return; }   // TW301: a chart from a file
        TabletChart::publish(url, songTitle, info, loungePdfUrl(url));
    }
    inline std::function<void(const String &, const String &, std::function<void(const String &)>)> & personalLink();
    inline void toTablet (const String & url, const String & songTitle, const String & info = {})
    {
        if (! TabletChart::server().running()) return;
        if (auto & f = personalLink()) { f(url, songTitle, [songTitle, info] (const String & u) { toTabletNow(u, songTitle, info); }); return; }   // TW286
        toTabletNow(url, songTitle, info);
    }

    // opens a song's chart: in the Chart window or your web browser (the setting)
    // TW285: with "Show charts on a tablet" on, only on the tablet (it took up the computer's screen) -
    // unless you asked for it here (the song card's Open Chart button: onComputer)
    // TW286: swaps a chart's link for your own version (Ultimate Guitar Pro: the "Official" one) before it opens;
    // calls back with the link to open (maybe later, after a look-up)
    inline std::function<void(const String &, const String &, std::function<void(const String &)>)> & personalLink()
    { static std::function<void(const String &, const String &, std::function<void(const String &)>)> f; return f; }

    inline void openNow (const String & url, const String & songTitle, bool onComputer);

    // TW310: a Google Drive file. Google won't let the Chart window use its page ("Allow Google Drive access
    // to your necessary cookies", then "can't access your account"), so the file itself is fetched here and
    // shown on the Chart window's own view-only page. Only files shared to "anyone with the link" can be;
    // a private one (Google asks to sign in) opens in your web browser, where you're signed in.
    inline String driveFileId (const String & l)
    {
        if (l.containsIgnoreCase("drive.google.com/file/d/") || l.containsIgnoreCase("docs.google.com/file/d/"))
            return l.fromFirstOccurrenceOf("/file/d/", false, true).upToFirstOccurrenceOf("/", false, false).upToFirstOccurrenceOf("?", false, false);
        if (l.containsIgnoreCase("drive.google.com/open?id=") || l.containsIgnoreCase("drive.google.com/uc?"))
            return l.fromFirstOccurrenceOf("id=", false, true).upToFirstOccurrenceOf("&", false, false);
        return {};
    }
    inline std::map<String, String> & driveCharts() { static std::map<String, String> m; return m; }   // Drive id -> chart id
    inline int & driveAsk() { static int n = 0; return n; }   // (only the newest request is shown)
    inline void showDriveFile (const String & url, const String & songTitle)
    {
        const String id = driveFileId(url);
        auto & store = TwCharts::store();
        auto known = driveCharts().find(id);
        if (known != driveCharts().end() && store.has(known->second)) { showInWindow(store.viewerUrl(known->second, songTitle), songTitle); return; }
        const String key = url.containsIgnoreCase("resourcekey=") ? url.fromFirstOccurrenceOf("resourcekey=", false, true).upToFirstOccurrenceOf("&", false, false) : String();
        const int ask = ++driveAsk();
        std::cout << "CHART Google Drive file " << id << ": fetching it" << std::endl;
        Thread::launch([url, songTitle, id, key, ask] {
            MemoryBlock d;
            String why;
            URL u("https://drive.usercontent.google.com/download?id=" + id + "&export=download&confirm=t" + (key.isNotEmpty() ? "&resourcekey=" + key : String()));
            if (auto in = u.createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress)
                                                  .withConnectionTimeoutMs(10000)
                                                  .withExtraHeaders("User-Agent: Mozilla/5.0 (Macintosh)"))) {
                in->readIntoMemoryBlock(d, TwCharts::maxBytes + 1);
                if ((int) d.getSize() > TwCharts::maxBytes) why = "bigger than 5 MB";
                else if (TwCharts::mimeOf(d).isEmpty()) why = String(d.getSize() > 0 && static_cast<const char *>(d.getData())[0] == '<' ? "Google asked to sign in (not shared to anyone with the link)" : "not a PDF or picture");
            }
            else why = "no answer";
            MessageManager::callAsync([url, songTitle, id, d, why, ask] {
                if (ask != driveAsk()) return;   // (another chart was opened meanwhile)
                if (why.isEmpty()) {
                    const String cid = TwCharts::store().addData(d, songTitle);
                    if (cid.isNotEmpty()) {
                        driveCharts()[id] = cid;
                        std::cout << "CHART Google Drive file " << id << ": shown in the Chart window (" << (int) d.getSize() << " bytes)" << std::endl;
                        showInWindow(TwCharts::store().viewerUrl(cid, songTitle), songTitle);
                        return;
                    }
                }
                std::cout << "CHART Google Drive file " << id << ": " << why << " - opened in the web browser" << std::endl;
                openInBrowser(url);
            });
        });
    }
    inline void open (const String & url, const String & songTitle, bool onComputer = false)
    {
        if (auto & f = personalLink()) { f(url, songTitle, [songTitle, onComputer] (const String & u) { openNow(u, songTitle, onComputer); }); return; }
        openNow(url, songTitle, onComputer);
    }
    inline void openNow (const String & url, const String & songTitle, bool onComputer)
    {
        toTabletNow(url, songTitle);   // TW261: the tablet page shows it too (TW286: url is already your own version)
        if (TabletChart::server().running() && ! onComputer) { std::cout << "CHART \"" << songTitle << "\" on the tablet only" << std::endl; return; }
        if (inApp()) {
            if (lastBrowserChart().isNotEmpty()) replaceBrowserChart({});   // TW238: the last chart you opened in the browser closes
            if (driveFileId(url).isNotEmpty()) { showDriveFile(url, songTitle); return; }   // TW310
            showInWindow(url, songTitle);
            return;
        }
        replaceBrowserChart(pagesUrl(url));   // TW200; TW238: the last chart's tab closes first
        if (++browserCharts() == manyTabs) {
            std::cout << "CHART " << manyTabs << " charts opened in the web browser this session: reminder" << std::endl;
            MessageManager::callAsync([] { if (auto & f = onManyTabs()) f(); });
        }
    }
}
