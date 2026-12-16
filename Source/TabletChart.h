// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW (TW261): song charts on a tablet. With "Show charts on a tablet" on, SonobusTW runs a
// tiny web page on your Wi-Fi (http://<this computer>:8765). Open that address once in the
// tablet's web browser: the page follows the charts SonobusTW opens and shows each one.
// Sites that refuse to be shown inside another page (Ultimate Guitar, Chordie, Real Book) get a
// big "Open chart" button instead. Only reads - nothing on the tablet can change SonobusTW.

#pragma once

#include <JuceHeader.h>
#include "TwCharts.h"
#include "TabletAdb.h"

namespace TabletChart
{
    constexpr int firstPort = 8765;

    // the chart the tablet should show (changes every time a chart is opened)
    struct Now { String title, url, info, pdf; int seq = 0; };   // pdf: the PDF file, when the chart is one (the page draws it)
    inline CriticalSection & lock() { static CriticalSection c; return c; }
    inline Now & now() { static Now n; return n; }

    // sites that refuse to be shown inside another page (checked TW261)
    inline bool canShowInside (const String & url)
    {
        const String u = url.toLowerCase();
        return !(u.contains("ultimate-guitar.com") || u.contains("chordie.com") || u.contains("realbook.site"));
    }
    // Google Drive: its "view" page refuses, its "preview" page is allowed
    inline String tabletUrl (const String & url)
    {
        String u = url.trim();
        if (u.containsIgnoreCase("drive.google.com/file/d/") && u.containsIgnoreCase("/view"))
            u = u.replace("/view", "/preview", true);
        return u;
    }

    // TW285: an Ultimate Guitar chart page (not a search): this computer reads its chords and words, and the
    // tablet page shows them as text - no "Open chart" button and new tab (where later songs went unseen)
    inline bool isUgChart (const String & url)
    {
        const String u = url.toLowerCase();
        return u.contains("ultimate-guitar.com/tab/") && ! u.contains("-official-") && ! u.contains("-guitar-pro-");   // (TW286: Pro ones need your login)
    }

    // the chords and words from an Ultimate Guitar chart page ([ch]Am[/ch] marks a chord, [tab]..[/tab] a
    // chords-over-words pair); empty if the page couldn't be read (e.g. a "Pro" or "Official" chart)
    inline String readUgChart (const String & url, String & key)
    {
        int status = 0;
        String page;
        if (auto in = URL(url).createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress)
                                                    .withConnectionTimeoutMs(15000).withNumRedirectsToFollow(5).withStatusCode(&status)
                                                    .withExtraHeaders("User-Agent: Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.0 Safari/605.1.15\r\nAccept-Language: en-US,en;q=0.9")))
            page = in->readEntireStreamAsString();
        const String marker = "class=\"js-store\" data-content=\"";
        const int at = page.indexOf(marker);
        if (at < 0) { std::cout << "TABLET text: no chart data on the page (status " << status << ", " << page.length() << " chars)" << std::endl; return {}; }
        String data = page.substring(at + marker.length()).upToFirstOccurrenceOf("\"", false, false);
        // the page's escapes back to plain characters (&amp; last)
        String plain;
        plain.preallocateBytes((size_t) data.getNumBytesAsUTF8());
        for (auto p = data.getCharPointer(); ! p.isEmpty();) {
            const juce_wchar c = p.getAndAdvance();
            if (c != '&') { plain += c; continue; }
            String ent;
            auto q = p;
            while (! q.isEmpty() && *q != ';' && ent.length() < 10) ent += q.getAndAdvance();
            if (q.isEmpty() || *q != ';') { plain += c; continue; }
            juce_wchar r = 0;
            if (ent == "quot") r = '"'; else if (ent == "amp") r = '&'; else if (ent == "lt") r = '<'; else if (ent == "gt") r = '>';
            else if (ent == "apos") r = '\'';
            else if (ent.startsWith("#x")) r = (juce_wchar) ent.substring(2).getHexValue32();
            else if (ent.startsWith("#")) r = (juce_wchar) ent.substring(1).getIntValue();
            if (r == 0) { plain += c; continue; }
            plain += r;
            p = q; ++p;
        }
        const var store = JSON::parse(plain);
        const var data2 = store["store"]["page"]["data"];
        const var wiki = data2["tab_view"]["wiki_tab"]["content"];
        key = data2["tab"]["tonality_name"].toString();
        const String text = wiki.toString();
        std::cout << "TABLET text read: " << text.length() << " characters (status " << status << ")" << std::endl;
        return text;
    }

    // a link that is a PDF file (ends in .pdf, or 305Keepers' pdf.php)
    inline bool looksLikePdf (const String & url)
    {
        const String path = url.upToFirstOccurrenceOf("#", false, false).upToFirstOccurrenceOf("?", false, false).toLowerCase();
        return path.endsWith(".pdf") || path.endsWith("/pdf.php");
    }

    // pdf: the PDF behind the chart, if known (e.g. the file in a Lounge viewer link); empty: the link itself if it's a PDF
    inline void publish (const String & url, const String & title, const String & info = {}, const String & pdf = {})
    {
        if (url.trim().isEmpty()) return;
        const ScopedLock sl(lock());
        auto & n = now();
        if (n.url == tabletUrl(url) && n.title == title) { if (info.isNotEmpty()) n.info = info; TabletAdb::newChart(n.url, true); return; }   // the same chart again (TW295: the tablet's app still reopens on it)
        n.url = tabletUrl(url);
        n.title = title;
        n.info = info;
        n.pdf = pdf.isNotEmpty() ? pdf : (looksLikePdf(url) ? url.trim() : String());
        ++n.seq;
        std::cout << "TABLET chart " << n.seq << ": \"" << title << "\" " << n.url << (n.pdf.isNotEmpty() ? " (PDF drawn on the page)" : isUgChart(n.url) ? " (chords read as text)" : canShowInside(n.url) ? "" : " (Open chart button)") << std::endl;
        TabletAdb::newChart(n.url);   // TW294: an Android tablet's Ultimate Guitar app moves to this chart (if that's on)
    }

    inline String jsonNow()
    {
        Now n;
        { const ScopedLock sl(lock()); n = now(); }
        DynamicObject::Ptr o = new DynamicObject();
        o->setProperty("seq", n.seq);
        o->setProperty("title", n.title);
        o->setProperty("info", n.info);
        o->setProperty("url", n.url);
        o->setProperty("inside", canShowInside(n.url));
        o->setProperty("pdf", n.pdf.isNotEmpty());
        o->setProperty("img", n.pdf.startsWith("twchart:") && TwCharts::store().typeOf(n.pdf.substring(8)) == "img");   // TW301: a picture chart
        o->setProperty("text", n.pdf.isEmpty() && isUgChart(n.url));   // TW285
        return JSON::toString(var(o.get()), true);
    }

    inline String pageHtml()
    {
        return R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>SonobusTW Charts</title>
<style>
 html,body{margin:0;height:100%;background:#111;color:#eee;font-family:-apple-system,Helvetica,Arial,sans-serif}
 #bar{display:flex;align-items:center;gap:12px;padding:6px 12px;background:#222;height:44px;box-sizing:border-box}
 #title{font-size:20px;font-weight:bold;flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
 #info{font-size:16px;color:#bbb}
 a.btn{background:#e8743a;color:#000;text-decoration:none;font-weight:bold;padding:8px 14px;border-radius:8px;font-size:16px}
 #frame{position:absolute;top:44px;left:0;right:0;bottom:0;width:100%;height:calc(100% - 44px);border:0;background:#fff}
 #wait{position:absolute;top:44px;left:0;right:0;bottom:0;display:flex;flex-direction:column;align-items:center;justify-content:center;text-align:center;padding:20px}
 #wait a.btn{font-size:26px;padding:20px 36px;margin-top:24px}
 #wait a.web{background:#5b9be6;font-size:20px;padding:14px 28px}
 #msg{font-size:22px;color:#bbb}
 #lost{color:#e66;font-size:14px}
 #pages{position:absolute;top:44px;left:0;right:0;bottom:0;overflow:auto;-webkit-overflow-scrolling:touch;background:#333;display:none}
 #pages canvas{display:block;margin:0 auto 8px;background:#fff}
 #pmsg{color:#ddd;font-size:20px;text-align:center;padding:30px}
 #text{position:absolute;top:44px;left:0;right:0;bottom:0;overflow:auto;-webkit-overflow-scrolling:touch;background:#fff;color:#111;display:none;padding:14px 16px 60px;box-sizing:border-box}
 #text pre{margin:0;font-family:Menlo,Consolas,"Courier New",monospace;white-space:pre;line-height:1.35}
 #text b.ch{color:#0b5fd1}
 #text .sec{color:#c0501a;font-weight:bold}
 .sz{background:#444;color:#eee;border:0;border-radius:6px;font-size:16px;padding:6px 10px;display:none}
</style></head><body>
<div id="bar"><span id="title">SonobusTW Charts</span><span id="info"></span><span id="lost"></span><button class="sz" id="smaller" onclick="size(-1)">A&minus;</button><button class="sz" id="bigger" onclick="size(1)">A+</button><a class="btn" id="newtab" href="#" target="_blank" style="display:none">Open in new tab</a></div>
<div id="wait"><div id="msg">Waiting for a chart&hellip;<br><br>When a chart opens in SonobusTW, it shows here.</div><a class="btn" id="open" href="#" target="_blank" style="display:none">Open chart</a><a class="btn web" id="openweb" href="#" style="display:none" onclick="openInChrome();return false;">Open in Chrome</a></div>
<iframe id="frame" style="display:none" allowfullscreen></iframe>
<div id="pages"></div>
<div id="text"><pre id="textpre"></pre></div>
<script>
var seq=-1;
// TW289: "Open chart" opens one chart tab (e.g. an Ultimate Guitar Pro chart, which needs your login) and this page
// keeps hold of it: each new song is sent to that same tab, so you can stay on it
var ext=null;
// TW290: a tap always opens the current chart in a fresh tab (the old chart tab is closed first): tablets stop letting
// this page change a tab Ultimate Guitar has been in for a while, and a reused tab kept showing the previous song
// TW291: on Android, Ultimate Guitar links open its app - and an app that's already open just comes to the front with
// the chart it was showing. So the app is asked to start fresh on this chart (like closing and reopening it); if it
// can't be (no app), the chart opens in the browser
var android=/Android/i.test(navigator.userAgent);
// TW292: an Official (Pro) chart goes to the app as Ultimate Guitar's own app link (the chart's number), which the app
// treats as "show this chart" even when it's open; no app is named, so the Ultimate Guitar app you have (the regular
// one or UG Pro) takes it
function ugAppLink(u){
  var m=u.match(/-official-(\d+)/),data=m?'www.ultimate-guitar.com/pro/?tab_id='+m[1]+'&official_tabs=1&app_utm_source=SonobusTW':u.replace(/^https?:\/\//,'');
  return 'intent://'+data+'#Intent;scheme=https;action=android.intent.action.VIEW;category=android.intent.category.BROWSABLE;launchFlags=0x10008000;S.browser_fallback_url='+encodeURIComponent(u)+';end';
}
// TW293: Android: the same chart in a Chrome tab instead of the Ultimate Guitar app (an open app kept showing the last
// song); sign in to Ultimate Guitar in Chrome once for Pro charts
function openInChrome(){
  var u=document.getElementById('open').href;
  if(!u||u==='#')return;
  location.href='intent://'+u.replace(/^https?:\/\//,'')+'#Intent;scheme=https;package=com.android.chrome;S.browser_fallback_url='+encodeURIComponent(u)+';end';
}
function openExt(u){
  if(android&&/ultimate-guitar\.com\//i.test(u)){location.href=ugAppLink(u);return;}
  if(ext&&!ext.closed){try{ext.close();}catch(e){}}
  ext=window.open(u,'_blank');
}
document.addEventListener('click',function(e){
  var a=e.target.closest?e.target.closest('a.btn'):null;
  if(!a||!a.href||a.getAttribute('href')==='#'||a.id==='openweb')return;
  e.preventDefault();openExt(a.href);
});
function show(n){
  seq=n.seq;
  if(ext&&!ext.closed&&n.url&&!android){try{ext.location.href=n.url;}catch(e){}}
  document.getElementById('title').textContent=n.title||'SonobusTW Charts';
  document.getElementById('info').textContent=n.info||'';
  document.title=(n.title?n.title+' - ':'')+'SonobusTW Charts';
  var f=document.getElementById('frame'),w=document.getElementById('wait'),o=document.getElementById('open'),t=document.getElementById('newtab'),m=document.getElementById('msg');
  var pg=document.getElementById('pages');pg.style.display='none';pg.innerHTML='';
  var tx=document.getElementById('text');tx.style.display='none';showSize(false);
  if(!n.url){return;}
  t.href=n.url;o.href=n.url;
  var ugAndroid=android&&/ultimate-guitar\.com\//i.test(n.url||'');   // TW293: two ways on Android
  o.textContent=(ugAndroid?'Open in app':'Open chart')+(n.title?': '+n.title:'');   // TW290: which song it opens
  var ow=document.getElementById('openweb');ow.style.display='none';
  if(n.pdf){f.src='about:blank';f.style.display='none';w.style.display='none';var local=/^http:\/\/127\./.test(n.url);t.style.display=local?'none':'inline-block';if(local)o.style.display='none';pg.style.display='block';if(n.img)drawImg(n.seq);else drawPdf(n.seq);return;}
  if(n.text){f.src='about:blank';f.style.display='none';w.style.display='none';t.style.display='inline-block';o.style.display='none';
       tx.style.display='block';document.getElementById('textpre').textContent='Loading chart\u2026';showSize(true);readText(n.seq);return;}
  if(n.inside){f.src=n.url;f.style.display='block';w.style.display='none';t.style.display='inline-block';}
  else{f.src='about:blank';f.style.display='none';w.style.display='flex';o.style.display='inline-block';t.style.display='none';if(ugAndroid)ow.style.display='inline-block';
       m.innerHTML='';m.textContent='This site can\'t be shown inside this page.';}
}
var LIB='https://cdnjs.cloudflare.com/ajax/libs/pdf.js/4.10.38/',lib=null,round=0,cur=null;
// every page one under another, as wide as the screen (scroll down for the next)
async function drawPdf(s){
  var mine=++round,pg=document.getElementById('pages');
  pg.innerHTML='<div id="pmsg">Loading chart&hellip;</div>';
  try{
    if(!lib){lib=await import(LIB+'pdf.min.mjs');lib.GlobalWorkerOptions.workerSrc=LIB+'pdf.worker.min.mjs';}
    var pdf=await lib.getDocument('/pdf?seq='+s).promise;
    if(mine!==round)return;
    cur=pdf;await paint(pdf,mine);
  }catch(e){if(mine===round)pg.innerHTML='<div id="pmsg">This chart could not be drawn here.<br><br><a class="btn" href="'+document.getElementById('newtab').href+'" target="_blank">Open chart</a></div>';}
}
// TW301: a picture chart (from a file): drawn as wide as the screen; no right-click menu
async function drawImg(s){
  var mine=++round,pg=document.getElementById('pages');
  pg.innerHTML='<div id="pmsg">Loading chart&hellip;</div>';
  try{
    var b=await (await fetch('/pdf?seq='+s,{cache:'no-store'})).blob(),u=URL.createObjectURL(b),im=new Image();
    await new Promise(function(ok,no){im.onload=ok;im.onerror=no;im.src=u;});
    if(mine!==round)return;
    var sharp=Math.min(window.devicePixelRatio||1,3),sc=Math.max(0.1,(pg.clientWidth-16)/im.naturalWidth);
    var c=document.createElement('canvas');c.width=Math.floor(im.naturalWidth*sc*sharp);c.height=Math.floor(im.naturalHeight*sc*sharp);
    c.style.width=Math.floor(im.naturalWidth*sc)+'px';c.style.height=Math.floor(im.naturalHeight*sc)+'px';
    c.getContext('2d').drawImage(im,0,0,c.width,c.height);URL.revokeObjectURL(u);
    pg.replaceChildren(c);pg.scrollTop=0;
  }catch(e){if(mine===round)pg.innerHTML='<div id="pmsg">This chart could not be drawn here.</div>';}
}
document.addEventListener('contextmenu',function(e){if(e.target&&e.target.tagName==='CANVAS')e.preventDefault();});
async function paint(pdf,mine){
  var pg=document.getElementById('pages'),sharp=Math.min(window.devicePixelRatio||1,3),first=true;
  for(var i=1;i<=pdf.numPages;i++){
    var page=await pdf.getPage(i),one=page.getViewport({scale:1});
    var sc=Math.max(0.1,(pg.clientWidth-16)/one.width),vp=page.getViewport({scale:sc*sharp});
    var c=document.createElement('canvas');c.width=Math.floor(vp.width);c.height=Math.floor(vp.height);
    c.style.width=Math.floor(one.width*sc)+'px';c.style.height=Math.floor(one.height*sc)+'px';
    await page.render({canvasContext:c.getContext('2d'),viewport:vp}).promise;
    if(mine!==round)return;
    if(first){pg.replaceChildren(c);pg.scrollTop=0;first=false;}else pg.appendChild(c);
  }
  document.title=document.title.replace(/ \(\d+ pages?\)$/,'');
}
// TW285: an Ultimate Guitar chart as text: chords in blue over the words, [Verse] etc. in orange
var fs=parseInt(localStorage.getItem('sbtwTextSize')||'18');
function showSize(on){document.getElementById('smaller').style.display=on?'inline-block':'none';document.getElementById('bigger').style.display=on?'inline-block':'none';document.getElementById('textpre').style.fontSize=fs+'px';}
function size(d){fs=Math.max(10,Math.min(40,fs+d*2));localStorage.setItem('sbtwTextSize',fs);document.getElementById('textpre').style.fontSize=fs+'px';}
function esc(s){return s.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');}
function readText(s){
  fetch('/text?seq='+s,{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    if(s!==seq)return;
    if(!d.text)throw 0;
    var h=esc(d.text).replace(/\[\/?tab\]/g,'').replace(/\[ch\]([\s\S]*?)\[\/ch\]/g,'<b class="ch">$1</b>')
                    .replace(/^(\[[^\]\n]{1,40}\])\s*$/gm,'<span class="sec">$1</span>');
    if(d.key)document.getElementById('info').textContent=(document.getElementById('info').textContent?document.getElementById('info').textContent+'  \u00b7  ':'')+'Key '+d.key;
    var p=document.getElementById('textpre');p.innerHTML=h;document.getElementById('text').scrollTop=0;
  }).catch(function(){
    if(s!==seq)return;
    var p=document.getElementById('textpre');
    p.innerHTML='This chart could not be read here.\n\n<a class="btn" href="'+esc(document.getElementById('newtab').href)+'" target="_blank" style="font-family:sans-serif">Open chart</a>';
  });
}
var redo;window.addEventListener('resize',function(){if(!cur)return;clearTimeout(redo);redo=setTimeout(function(){if(document.getElementById('pages').style.display==='block')paint(cur,++round);},300);});
// TW289: SonobusTW answers as soon as the chart changes (or after 20 s): quick, also in a tab you aren't looking at
function poll(){
  fetch('/now?seq='+seq+'&wait=20',{cache:'no-store'}).then(function(r){return r.json();}).then(function(n){
    document.getElementById('lost').textContent='';
    if(n.seq!==seq)show(n);
    setTimeout(poll,50);
  }).catch(function(){document.getElementById('lost').textContent='(SonobusTW not reachable)';setTimeout(poll,2000);});
}
poll();
</script></body></html>)HTML";
    }

    // the web page itself: a small background thread answering the tablet
    class Server : public Thread
    {
    public:
        Server() : Thread("TabletChart") {}
        ~Server() override { stop(); }

        bool start()
        {
            if (isThreadRunning()) return true;
            for (int p = firstPort; p < firstPort + 10; ++p) {
                listener = std::make_unique<StreamingSocket>();
                if (listener->createListener(p, {})) { port = p; startThread(); std::cout << "TABLET page on " << address() << std::endl; return true; }
            }
            listener.reset();
            port = 0;
            std::cout << "TABLET page could not start (no free port)" << std::endl;
            return false;
        }
        void stop()
        {
            if (!isThreadRunning()) return;
            signalThreadShouldExit();
            stopThread(3000);
            if (listener) listener->close();
            listener.reset();
            port = 0;
            std::cout << "TABLET page stopped" << std::endl;
        }
        bool running() const { return port > 0; }

        // http://192.168.x.x:8765 (this computer's Wi-Fi address)
        String address() const
        {
            if (port <= 0) return {};
            String best;
            for (auto & a : IPAddress::getAllAddresses(false)) {
                const String s = a.toString();
                if (s.startsWith("127.") || s.startsWith("169.254.")) continue;
                if (best.isEmpty() || s.startsWith("192.168.") || (s.startsWith("10.") && !best.startsWith("192.168."))) best = s;
            }
            if (best.isEmpty()) best = "127.0.0.1";
            return "http://" + best + ":" + String(port);
        }

        void run() override
        {
            while (!threadShouldExit()) {
                answerWaiting();   // TW289
                readPending();     // TW304
                if (listener == nullptr || listener->waitUntilReady(true, pending.empty() ? 150 : 20) != 1) continue;
                std::unique_ptr<StreamingSocket> c(listener->waitForNextConnection());
                if (c == nullptr) continue;
                // TW304: not read here and now - Chrome often opens a connection early and only asks for something
                // later (e.g. when it comes back after Android closed it), so each one waits its turn (up to 10 s)
                // while the others are answered
                if (pending.size() >= 32) pending.erase(pending.begin());
                pending.push_back({ std::move(c), {}, Time::getMillisecondCounter() + 10000 });
            }
            waiting.clear();
            pending.clear();
        }

    private:
        std::unique_ptr<StreamingSocket> listener;
        std::atomic<int> port { 0 };

        // JUCE's write sends one piece at a time: keep going until it's all out (big PDFs)
        static bool writeAll (StreamingSocket & c, const void * data, size_t size)
        {
            auto * p = static_cast<const char *> (data);
            size_t done = 0;
            while (done < size) {
                if (c.waitUntilReady(false, 10000) != 1) return false;
                const int n = c.write(p + done, (int) std::min<size_t>(size - done, (size_t) 256 * 1024));
                if (n <= 0) return false;
                done += (size_t) n;
            }
            return true;
        }

        static void send (StreamingSocket & c, const String & type, const String & body, const String & status = "200 OK")
        {
            const MemoryBlock b(body.toRawUTF8(), body.getNumBytesAsUTF8());
            String head;
            head << "HTTP/1.1 " << status << "\r\nContent-Type: " << type << "\r\nContent-Length: " << (int) b.getSize()
                 << "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
            writeAll(c, head.toRawUTF8(), head.getNumBytesAsUTF8());
            writeAll(c, b.getData(), b.getSize());
        }

        // the current chart's PDF, fetched by this computer (so the tablet page may draw it); kept for the next ask
        int cachedSeq = -1;
        MemoryBlock cached;
        void sendPdf (StreamingSocket & c)
        {
            Now n;
            { const ScopedLock sl(lock()); n = now(); }
            if (n.pdf.isEmpty()) { send(c, "text/plain", "No PDF", "404 Not Found"); return; }
            // TW301: a chart from a file (yours, or sent to you): straight from memory - a PDF or a picture
            if (n.pdf.startsWith("twchart:")) {
                MemoryBlock d; String mime;
                if (! TwCharts::store().getData(n.pdf.substring(8), d, mime)) { send(c, "text/plain", "No chart", "404 Not Found"); return; }
                String head;
                head << "HTTP/1.1 200 OK\r\nContent-Type: " << mime << "\r\nContent-Length: " << (int) d.getSize()
                     << "\r\nCache-Control: no-store\r\nContent-Disposition: inline\r\nConnection: close\r\n\r\n";
                writeAll(c, head.toRawUTF8(), head.getNumBytesAsUTF8());
                writeAll(c, d.getData(), d.getSize());
                return;
            }
            if (cachedSeq != n.seq) {
                cached.reset();
                int status = 0;
                if (auto in = URL(n.pdf).createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress)
                                                             .withConnectionTimeoutMs(15000).withNumRedirectsToFollow(5).withStatusCode(&status))) {
                    in->readIntoMemoryBlock(cached, 40 * 1024 * 1024);
                }
                cachedSeq = n.seq;
                std::cout << "TABLET fetched PDF for chart " << n.seq << ": " << (int) cached.getSize() << " bytes (status " << status << ")" << std::endl;
            }
            if (cached.getSize() < 5 || memcmp(cached.getData(), "%PDF", 4) != 0) { cachedSeq = -1; send(c, "text/plain", "Not a PDF", "502 Bad Gateway"); return; }
            String head;
            head << "HTTP/1.1 200 OK\r\nContent-Type: application/pdf\r\nContent-Length: " << (int) cached.getSize()
                 << "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
            writeAll(c, head.toRawUTF8(), head.getNumBytesAsUTF8());
            if (!writeAll(c, cached.getData(), cached.getSize())) std::cout << "TABLET PDF not fully sent (the tablet stopped listening)" << std::endl;
        }

        // TW285: the current Ultimate Guitar chart's chords and words, read by this computer; kept for the next ask
        int textSeq = -1;
        String textCached, textKey;
        void sendText (StreamingSocket & c)
        {
            Now n;
            { const ScopedLock sl(lock()); n = now(); }
            if (! isUgChart(n.url)) { send(c, "text/plain", "No text", "404 Not Found"); return; }
            if (textSeq != n.seq) {
                textCached = readUgChart(n.url, textKey);
                textSeq = textCached.isEmpty() ? -1 : n.seq;   // (not read: try again on the next ask)
            }
            DynamicObject::Ptr o = new DynamicObject();
            o->setProperty("seq", n.seq);
            o->setProperty("text", textCached);
            o->setProperty("key", textKey);
            send(c, "application/json; charset=utf-8", JSON::toString(var(o.get()), true), textCached.isEmpty() ? "502 Bad Gateway" : "200 OK");
        }

        // TW289: tablet pages asking "tell me when the chart changes": answered when it does, or after their wait
        struct Waiting { std::unique_ptr<StreamingSocket> sock; int seq; uint32 until; };
        std::vector<Waiting> waiting;
        void answerWaiting()
        {
            if (waiting.empty()) return;
            int cur; { const ScopedLock sl(lock()); cur = now().seq; }
            const uint32 t = Time::getMillisecondCounter();
            for (size_t i = 0; i < waiting.size();) {
                auto & w = waiting[i];
                if (w.seq != cur || (int32) (t - w.until) >= 0) {
                    send(*w.sock, "application/json; charset=utf-8", jsonNow());
                    waiting.erase(waiting.begin() + (long) i);
                }
                else ++i;
            }
        }

        // TW304: connections whose request hasn't fully arrived yet. One that sends nothing is closed quietly after
        // 10 s: it used to get "Only GET" after 2 s, which Chrome then showed on the tablet when it used that connection
        struct Pending { std::unique_ptr<StreamingSocket> sock; String got; uint32 until; };
        std::vector<Pending> pending;
        void readPending()
        {
            const uint32 t = Time::getMillisecondCounter();
            for (size_t i = 0; i < pending.size();) {
                auto & p = pending[i];
                bool closed = false;
                char buf[2048];
                while (p.sock->waitUntilReady(true, 0) == 1) {
                    const int n = p.sock->read(buf, (int) sizeof(buf) - 1, false);
                    if (n <= 0) { closed = true; break; }
                    buf[n] = 0;
                    p.got += String::fromUTF8(buf, n);
                    if (p.got.contains("\r\n\r\n") || p.got.length() > 8000) break;
                }
                const bool complete = p.got.contains("\r\n\r\n") || p.got.length() > 8000;
                if (complete) {
                    auto sock = std::move(p.sock);
                    const String req = p.got;
                    pending.erase(pending.begin() + (long) i);
                    answer(sock, req);
                    continue;
                }
                if (closed || (int32) (t - p.until) >= 0) {
                    if (! closed && p.got.isEmpty()) std::cout << "TABLET a connection sent nothing for 10 s - closed it" << std::endl;
                    pending.erase(pending.begin() + (long) i);   // (closes it without an answer)
                    continue;
                }
                ++i;
            }
        }

        void answer (std::unique_ptr<StreamingSocket> & cp, const String & req)
        {
            StreamingSocket & c = *cp;
            const String path = req.fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf("?", false, false);
            if (!req.startsWith("GET ")) send(c, "text/plain", "Only GET", "405 Method Not Allowed");
            else if (path == "/" || path == "/index.html") send(c, "text/html; charset=utf-8", pageHtml());
            else if (path == "/now") {
                const String query = req.fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf(" ", false, false).fromFirstOccurrenceOf("?", false, false);
                int askSeq = -1000, waitSec = 0;
                for (auto & kv : StringArray::fromTokens(query, "&", "")) {
                    if (kv.startsWith("seq=")) askSeq = kv.substring(4).getIntValue();
                    if (kv.startsWith("wait=")) waitSec = jlimit(0, 25, kv.substring(5).getIntValue());
                }
                int cur; { const ScopedLock sl(lock()); cur = now().seq; }
                if (waitSec > 0 && askSeq == cur && waiting.size() < 16) {   // TW289: answer when it changes
                    waiting.push_back({ std::move(cp), askSeq, Time::getMillisecondCounter() + (uint32) waitSec * 1000 });
                    return;
                }
                send(c, "application/json; charset=utf-8", jsonNow());
            }
            else if (path == "/pdf") sendPdf(c);
            else if (path == "/text") sendText(c);   // TW285
            else send(c, "text/plain", "Not found", "404 Not Found");
        }
    };

    inline Server & server() { static Server s; return s; }
}
