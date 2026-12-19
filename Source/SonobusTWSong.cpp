// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW "Now Playing" song card.
//
// - Anyone in the room can call a song: title, plus key / tempo / a note if they like.
// - It goes out as one ordinary chat message ("Now playing: ..."), so people on regular
//   SonoBus see it as a chat line. The song's details ride along in the message's tags
//   ("twnow", "twnowd=<base64 json>"), which regular SonoBus ignores; SonobusTW shows them
//   as a card at the top of the window. The latest song called wins.
// - Whoever called the current song sends it again to anyone who joins later.
// - Every song called is kept: tonight's list (since the app opened), a log file with the
//   date and time, and a list of past songs used to suggest them as you type.

#include "SonobusPluginProcessor.h"
#include "TwCharts.h"

namespace {
    const char * nowTag = "twnow";
    const char * dataTagPrefix = "twnowd=";
    const String noteIcon = String(CharPointer_UTF8("\xe2\x99\xab"));   // beamed notes (the chat font has no emoji)
    const String dash = String(CharPointer_UTF8("\xe2\x80\x94"));

    bool looksLikeNumber (const String & s) { return s.isNotEmpty() && s.containsOnly("0123456789."); }
}

String SonobusAudioProcessor::SongCard::keyTempoText() const
{
    StringArray parts;
    if (key.trim().isNotEmpty()) parts.add(key.trim());
    if (tempo.trim().isNotEmpty()) parts.add(tempo.trim() + (looksLikeNumber(tempo.trim()) ? " bpm" : ""));
    return parts.joinIntoString(", ");
}

String SonobusAudioProcessor::SongCard::chatText() const
{
    if (isEmpty()) return noteIcon + " " + TRANS("Song card cleared");
    String t = noteIcon + " " + TRANS("Now playing: ") + title.trim();
    const String kt = keyTempoText();
    if (kt.isNotEmpty()) t << " (" << kt << ")";
    if (notes.trim().isNotEmpty()) t << " " << dash << " " << notes.trim();
    // chat links are clickable in SonoBus too; with no link pasted, a search for the title on Ultimate Guitar
    if (link.isNotEmpty()) t << "  " << link;
    else if (jazz && chartUrl.isNotEmpty()) t << "  " << chartUrl;
    else t << "  " << URL("https://www.ultimate-guitar.com/search.php").withParameter("search_type", "title")
                                                                      .withParameter("value", title.trim()).toString(true);
    return t;
}

// TW184: a Google Drive folder link - a song list, never called as a song itself
bool SonobusAudioProcessor::SongCard::isDriveFolderLink (const String & url)
{
    const String u = url.trim();
    return u.containsIgnoreCase("drive.google.com") && (u.contains("/folders/") || u.containsIgnoreCase("folderview"));
}

String SonobusAudioProcessor::SongCard::cleanLink (const String & text)
{
    String s = text.trim();
    if (s.isEmpty() || s.containsAnyOf(" \t\n\r")) return {};
    if (!s.startsWithIgnoreCase("http://") && !s.startsWithIgnoreCase("https://")) {
        // "tabs.ultimate-guitar.com/..." / "www.example.com/...": add https://
        if (!s.upToFirstOccurrenceOf("/", false, false).contains(".")) return {};
        s = "https://" + s;
    }
    if (!URL(s).isWellFormed()) return {};
    return s.substring(0, 300);
}

String SonobusAudioProcessor::SongCard::titleFromLink (const String & url)
{
    // e.g. https://tabs.ultimate-guitar.com/tab/antonio-carlos-jobim/girl-from-ipanema-chords-12345
    String path = url.fromFirstOccurrenceOf("://", false, false).fromFirstOccurrenceOf("/", false, false)
                     .upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
    StringArray parts = StringArray::fromTokens(path, "/", "");
    parts.removeEmptyStrings();
    if (parts.isEmpty()) return {};
    // TW278: a Google Drive file (".../file/d/<id>/view"): its link has no name in it ("View" otherwise)
    if (url.containsIgnoreCase("drive.google.com/") || url.containsIgnoreCase("docs.google.com/")) return "Google Drive chart";
    String slug = parts[parts.size() - 1];
    if (slug.contains(".")) slug = slug.upToLastOccurrenceOf(".", false, false);   // "song.html" -> "song"

    StringArray words = StringArray::fromTokens(slug, "-_", "");
    words.removeEmptyStrings();
    // drop the chart number and the chart type at the end ("...-chords-12345")
    while (words.size() > 1 && words[words.size() - 1].containsOnly("0123456789")) words.remove(words.size() - 1);
    static const StringArray kinds { "chords", "tabs", "tab", "bass", "ukulele", "official", "pro", "guitar", "power", "drums", "video", "lyrics" };
    while (words.size() > 1 && kinds.contains(words[words.size() - 1], true)) words.remove(words.size() - 1);
    if (words.isEmpty() || (words.size() == 1 && words[0].containsOnly("0123456789"))) return {};

    for (auto & w : words) w = w.substring(0, 1).toUpperCase() + w.substring(1);
    return words.joinIntoString(" ").substring(0, 120);
}

static String songToBase64 (const SonobusAudioProcessor::SongCard & c)
{
    auto * obj = new DynamicObject();
    obj->setProperty("t", c.title.substring(0, 120));
    obj->setProperty("k", c.key.substring(0, 20));
    obj->setProperty("b", c.tempo.substring(0, 12));
    obj->setProperty("n", c.notes.substring(0, 200));
    if (c.link.isNotEmpty()) obj->setProperty("u", c.link.substring(0, 300));
    if (c.jazz) obj->setProperty("jz", true);
    if (c.openAll) obj->setProperty("oa", true);
    if (TwCharts::isId(c.chartId)) { obj->setProperty("ci", c.chartId); obj->setProperty("ct", c.chartType == "img" ? "img" : "pdf"); }   // TW301
    obj->setProperty("at", c.at);
    const String json = JSON::toString(var(obj), true);
    return Base64::toBase64(json.toRawUTF8(), json.getNumBytesAsUTF8());
}

void SonobusAudioProcessor::callSong (SongCard card)
{
    card.title = card.title.trim();
    card.key = card.key.trim();
    card.tempo = card.tempo.trim();
    card.notes = card.notes.trim();
    card.link = SongCard::cleanLink(card.link);
    // TW184: a Google Drive folder isn't a song (its songs are picked in the Song window): nothing is sent
    if (SongCard::isDriveFolderLink(card.link) && SystemStats::getEnvironmentVariable("TW_TEST_OLD_SENDER", {}).isEmpty()) { std::cout << "SONG not calling a Google Drive folder link" << std::endl; return; }
    if (card.title.isEmpty() && card.link.isNotEmpty()) {
        card.title = SongCard::titleFromLink(card.link);
        if (card.title.isEmpty()) card.title = TRANS("(see the link)");
    }
    card.by = getCurrentUsername();
    card.room = getCurrentJoinedGroup();
    card.at = Time::currentTimeMillis();
    // TW255 test copies only: pretend to be someone else (to check others' apps aren't fooled)
    const String fakeName = SystemStats::getEnvironmentVariable("TW_TEST_FAKE_FROM", {});

    // TW252: only the chart leader's song goes to everyone; anyone else's is just for them
    String why;
    const String leader = getChartLeader(&why);
    const bool forAll = mySongsGoToAll() || fakeName.isNotEmpty();   // TW263: no leader yet: everyone's song goes out; TW264: any leader's
    if (fakeName.isNotEmpty()) card.by = fakeName;
    card.localOnly = !forAll;
    if (forAll) {
        const String tags = String(nowTag) + "," + dataTagPrefix + songToBase64(card);
        sendChatEvent(SBChatEvent(SBChatEvent::UserType, card.room, card.by, "", tags, card.chatText()));
    }
    else std::cout << "SONG just for you: \"" << card.title << "\" (" << leader << " is the chart leader: " << why << ")" << std::endl;

    TwCharts::store().forgetReceivedExcept(card.chartId);   // TW301: charts others sent earlier
    {
        const ScopedLock sl(mSongLock);
        if (card.isEmpty() && !mSongNow.isEmpty()) mSongLastStopped = mSongNow;   // TW172: for Show song again
        mSongNow = card;
        mSongGroup = card.room;
        // everyone here now just got it
        mSongSentTo.clear();
        if (forAll)
            for (int i = 0; i < getNumberRemotePeers(); ++i)
                if (getRemotePeerConnected(i)) mSongSentTo.insert(getRemotePeerUserName(i));
    }
    if (!card.isEmpty()) { addSongToLogAndHistory(card); if (forAll) removeSongRequest(card.title, true); crossOffSetList(card.title); }
    ++mSongChanges;
}

// TW184: a song call whose link is a Google Drive folder (from an older copy): not shown at all
bool SonobusAudioProcessor::songChatIsDriveFolder (const StringArray & tags) const
{
    for (auto & t : tags) {
        if (!t.startsWith(dataTagPrefix)) continue;
        MemoryOutputStream mo;
        if (!Base64::convertFromBase64(mo, t.substring((int) strlen(dataTagPrefix)))) return false;
        return SongCard::isDriveFolderLink(JSON::parse(mo.toUTF8()).getProperty("u", "").toString());
    }
    return false;
}

bool SonobusAudioProcessor::handleSongChat (const String & group, const String & from, const StringArray & tags)
{
    SongCard card;
    bool found = false;
    for (auto & t : tags) {
        if (!t.startsWith(dataTagPrefix)) continue;
        MemoryOutputStream mo;
        if (!Base64::convertFromBase64(mo, t.substring((int) strlen(dataTagPrefix)))) return false;
        const var v = JSON::parse(mo.toUTF8());
        if (!v.isObject()) return false;
        card.title = v.getProperty("t", "").toString().trim().substring(0, 120);
        card.key = v.getProperty("k", "").toString().trim().substring(0, 20);
        card.tempo = v.getProperty("b", "").toString().trim().substring(0, 12);
        card.notes = v.getProperty("n", "").toString().trim().substring(0, 200);
        card.link = SongCard::cleanLink(v.getProperty("u", "").toString());
        card.jazz = (bool) v.getProperty("jz", false);
        card.openAll = (bool) v.getProperty("oa", false);
        card.at = (int64) v.getProperty("at", 0);
        // TW301: a chart from the caller's computer (older copies ignore this)
        const String ci = v.getProperty("ci", "").toString();
        if (TwCharts::isId(ci)) { card.chartId = ci; card.chartType = v.getProperty("ct", "").toString() == "img" ? "img" : "pdf"; }
        found = true;
    }
    if (!found) return false;
    card.by = from;
    card.room = group;

    // TW317: pop-ups on and the caller isn't trusted (came in after you turned it on): only a note under the card
    if (from != getCurrentUsername() && mChartPopUps.load() && !card.isEmpty() && !isSongTrusted(from)) {
        const ScopedLock sl(mSongLock);
        if (!(mSongNote.by == card.by && mSongNote.at == card.at && mSongNote.title == card.title)) {
            mSongNote = card;
            ++mSongNoteChanges;
            std::cout << "SONG noted (not trusted, not on the card): \"" << card.title << "\" called by " << from << std::endl;
        }
        return true;
    }
    applySongCard(card, group);
    return true;
}

void SonobusAudioProcessor::applySongCard (const SongCard & card, const String & group)
{
    const String from = card.by;

    bool isNew = false;
    {
        const ScopedLock sl(mSongLock);
        // the same card again (sent to us again after a reconnect): nothing new
        isNew = !(mSongNow.by == card.by && mSongNow.at == card.at && mSongNow.title == card.title);
        if (isNew) {
            // an older card than the one showing (e.g. resent by someone who missed a newer one)? keep ours
            if (!mSongNow.isEmpty() && !mSongNow.localOnly && mSongNow.room == group && card.at != 0 && card.at < mSongNow.at - 5000 && card.by != mSongNow.by)
                return;
            if (card.isEmpty() && !mSongNow.isEmpty()) mSongLastStopped = mSongNow;   // TW172: for Show song again
            mSongNow = card;
            mSongGroup = group;
            mSongSentTo.clear();
        }
    }
    if (isNew) {
        // TW301: charts others sent for earlier songs are forgotten; this song's chart is asked for from its caller -
        // TW317: only if it may pop up; otherwise when you click Open Chart
        TwCharts::store().forgetReceivedExcept(card.chartId);
        if (card.chartId.isNotEmpty() && songChartMayPopUp(card) && card.at != mSongNoOpenAt.load()) TwCharts::store().want(card.chartId, from);
        if (!card.isEmpty()) { addSongToLogAndHistory(card); removeSongRequest(card.title, true); }
        ++mSongChanges;
    }
}

// ---- TW317: letting charts pop up - TW320: from the people you tick, remembered by name ----
void SonobusAudioProcessor::setPopUpFrom (const StringArray & names)
{
    StringArray list(names);
    list.trim(); list.removeEmptyStrings(); list.removeDuplicates(false);
    bool changed = false;
    {
        const ScopedLock sl(mSongLock);
        changed = list != mSongTrusted;
        mSongTrusted = list;
        if (!mSongNote.isEmpty() && list.contains(mSongNote.by)) { mSongNote = SongCard(); ++mSongNoteChanges; }
    }
    mChartPopUps = !list.isEmpty();
    if (changed && onPopUpFromChanged) onPopUpFromChanged(list);
    if (changed) {
        ++mPopUpChanges;
        std::cout << "SONG charts pop up from: " << (list.isEmpty() ? String("nobody") : list.joinIntoString(", ")) << std::endl;
    }
}

void SonobusAudioProcessor::loadPopUpFrom (const StringArray & names)
{
    StringArray list(names);
    list.trim(); list.removeEmptyStrings(); list.removeDuplicates(false);
    {
        const ScopedLock sl(mSongLock);
        mSongTrusted = list;
    }
    mChartPopUps = !list.isEmpty();
    ++mPopUpChanges;
    std::cout << "SONG charts pop up from (remembered): " << (list.isEmpty() ? String("nobody") : list.joinIntoString(", ")) << std::endl;
}

void SonobusAudioProcessor::setSongAutoCharts (bool yes)
{
    StringArray list;
    if (yes) { list = getSongTrusted(); list.addArray(getTrustablePeers()); }
    setPopUpFrom(list);
}

StringArray SonobusAudioProcessor::getTrustablePeers() const
{
    StringArray r;
    const String me = getCurrentUsername();
    for (int i = 0; i < getNumberRemotePeers(); ++i) {
        const String n = getRemotePeerUserName(i);
        if (n.isNotEmpty() && n != me) r.addIfNotAlreadyThere(n);
    }
    return r;
}

// (the server lets only one person in a room use a name, and a new name means leaving and joining again)
bool SonobusAudioProcessor::isSongTrusted (const String & name) const
{
    const ScopedLock sl(mSongLock);
    return mSongTrusted.contains(name);
}

bool SonobusAudioProcessor::songChartMayPopUp (const SongCard & c) const
{
    return !c.isEmpty() && c.by != getCurrentUsername() && mChartPopUps.load() && isSongTrusted(c.by);
}

void SonobusAudioProcessor::trustSongCaller (const String & name)
{
    if (name.isEmpty() || name == getCurrentUsername()) return;
    SongCard note;
    {
        const ScopedLock sl(mSongLock);
        if (mSongNote.by == name) note = mSongNote;
    }
    StringArray list = getSongTrusted();
    list.addIfNotAlreadyThere(name);
    setPopUpFrom(list);   // (TW320: remembered)
    std::cout << "SONG trusted " << name << std::endl;
    if (!note.isEmpty()) {
        mSongNoOpenAt = note.at;   // their song becomes the card; Open Chart shows it
        applySongCard(note, note.room);
    }
}

void SonobusAudioProcessor::songPeerLeft (const String & name)
{
    const ScopedLock sl(mSongLock);   // (TW320: still trusted - remembered by name)
    if (mSongNote.by == name) { mSongNote = SongCard(); ++mSongNoteChanges; }
}

void SonobusAudioProcessor::updateSongShare()
{
    const String group = isConnectedToServer() ? getCurrentJoinedGroup() : String();
    // TW252: who's chart leader (in the test log when it changes)
    String leaderWhy;
    const String leaderNow = group.isNotEmpty() ? getChartLeader(&leaderWhy) : String();
    const bool iLead = group.isNotEmpty() && mySongsGoToAll();   // TW263: (no leader: whoever called it); TW264: any leader
    if (leaderNow != mChartLeaderLast) {
        mChartLeaderLast = leaderNow;
        if (group.isNotEmpty()) std::cout << "CHARTLEADER now: " << (leaderNow.isEmpty() ? String("none") : leaderNow) << " (" << leaderWhy << ")" << std::endl;
    }
    SongCard resend;
    StringArray resendTo;
    {
        const ScopedLock sl(mSongLock);
        if (group != mSongGroup) {
            // left the room (or joined another): the card belonged to that room
            if (!mSongNow.isEmpty()) ++mSongChanges;
            mSongNow = SongCard();
            mSongLastStopped = SongCard();   // (it belonged to that room)
            mSongGroup = group;
            mSongSentTo.clear();
            mSongPeerSeenAt.clear();
            mRequestHost.clear();          // TW193 (that room's)
            mRequestHostSentTo.clear();
            if (!mSongRequests.isEmpty()) { mSongRequests.clear(); ++mSongRequestChanges; }   // TW194 (that room's)
            mReqListSentTo.clear();
            { const ScopedLock tl (mTwIdentityLock); mChartVote.clear(); }   // TW252: a vote is for that room
        }
        // whoever called the song sends it to people who join later (once they've been connected a few seconds)
        const double now = Time::getMillisecondCounterHiRes();
        std::map<String, double> seen;
        for (int i = 0; i < getNumberRemotePeers(); ++i) {
            if (!getRemotePeerConnected(i)) continue;
            const String n = getRemotePeerUserName(i);
            if (n.isEmpty() || isRemotePeerVisitor(i)) continue;
            auto it = mSongPeerSeenAt.find(n);
            seen[n] = (it != mSongPeerSeenAt.end()) ? it->second : now;
        }
        mSongPeerSeenAt = seen;
        if (!mSongNow.isEmpty() && !mSongNow.localOnly && iLead && mSongNow.by == getCurrentUsername() && group.isNotEmpty()) {
            for (auto & kv : seen)
                if (now - kv.second > 3000.0 && mSongSentTo.count(kv.first) == 0) {
                    resendTo.add(kv.first);
                    mSongSentTo.insert(kv.first);
                }
            resend = mSongNow;
        }
    }
    if (resendTo.size() > 0) {
        const String tags = String(nowTag) + "," + dataTagPrefix + songToBase64(resend);
        sendChatEvent(SBChatEvent(SBChatEvent::UserType, group, resend.by, resendTo.joinIntoString("|"), tags, resend.chatText()));
    }
    // TW194: the leader catches people who joined up on the request list
    if (group.isNotEmpty()) {
        std::map<String, double> seenNow;
        { const ScopedLock sl(mSongLock); seenNow = mSongPeerSeenAt; }
        shareRequestList(seenNow, Time::getMillisecondCounterHiRes());
    }
    // TW193: taking requests: tell everyone on SonobusTW here, and people who join later
    if (mTakingRequests.load() && group.isNotEmpty()) {
        StringArray tell;
        {
            const ScopedLock sl(mSongLock);
            for (int i = 0; i < getNumberRemotePeers(); ++i) {
                if (!getRemotePeerConnected(i) || !isRemotePeerTw(i)) continue;
                const String n = getRemotePeerUserName(i);
                if (n.isNotEmpty() && mRequestHostSentTo.count(n) == 0) { tell.add(n); mRequestHostSentTo.insert(n); }
            }
        }
        if (tell.size() > 0) sendRequestHost(tell, true);
    }

    // file writing happens here (on the message thread), not when a message arrives
    StringArray lines;
    bool saveHistory = false;
    {
        const ScopedLock sl(mSongLock);
        lines.swapWith(mSongPendingLogLines);
        saveHistory = mSongHistoryDirty;
        mSongHistoryDirty = false;
    }
    if (lines.size() > 0) {
        auto f = getSongLogFile();
        f.getParentDirectory().createDirectory();
        f.appendText(lines.joinIntoString("\n") + "\n", false, false, "\n");
    }
    if (saveHistory) saveSongHistory();
}

File SonobusAudioProcessor::getSongLogFile() const
{
    return getSupportDir().getChildFile("SonobusTW Song Log.txt");
}

void SonobusAudioProcessor::addSongToLogAndHistory (const SongCard & card)
{
    loadSongHistory();
    const ScopedLock sl(mSongLock);
    mSongLog.add(card);

    String line;
    line << Time::getCurrentTime().formatted("%Y-%m-%d %H:%M") << "   " << card.title;
    const String kt = card.keyTempoText();
    if (kt.isNotEmpty()) line << " (" << kt << ")";
    if (card.notes.isNotEmpty()) line << " " << dash << " " << card.notes;
    if (card.link.isNotEmpty()) line << "  " << card.link;
    line << "   [" << TRANS("called by ") << card.by;
    if (card.room.isNotEmpty()) line << TRANS(", room \"") << card.room << "\"";
    line << "]";
    mSongPendingLogLines.add(line);

    // past songs: one entry per title (latest key / tempo / note win)
    int found = -1;
    for (int i = 0; i < mSongHistory.size(); ++i)
        if (mSongHistory.getReference(i).title.equalsIgnoreCase(card.title)) { found = i; break; }
    SongCard h = card;
    h.count = 1;
    if (found >= 0) {
        h.count = mSongHistory.getReference(found).count + 1;
        if (h.key.isEmpty()) h.key = mSongHistory.getReference(found).key;
        if (h.tempo.isEmpty()) h.tempo = mSongHistory.getReference(found).tempo;
        if (h.link.isEmpty()) h.link = mSongHistory.getReference(found).link;
        mSongHistory.remove(found);
    }
    mSongHistory.insert(0, h);
    while (mSongHistory.size() > 1000) mSongHistory.removeLast();
    mSongHistoryDirty = true;
}

Array<SonobusAudioProcessor::SongCard> SonobusAudioProcessor::getSongHistory()
{
    loadSongHistory();
    const ScopedLock sl(mSongLock);
    auto list = mSongHistory;
    std::stable_sort(list.begin(), list.end(), [] (const SongCard & a, const SongCard & b) { return a.count > b.count; });
    return list;
}

void SonobusAudioProcessor::loadSongHistory()
{
    {
        const ScopedLock sl(mSongLock);
        if (mSongHistoryLoaded) return;
        mSongHistoryLoaded = true;
    }
    const var v = JSON::parse(getSupportDir().getChildFile("SonobusTW Songs.json"));
    if (!v.isArray()) return;
    Array<SongCard> list;
    for (int i = 0; i < v.size(); ++i) {
        SongCard c;
        c.title = v[i].getProperty("t", "").toString();
        if (c.title.isEmpty()) continue;
        c.key = v[i].getProperty("k", "").toString();
        c.tempo = v[i].getProperty("b", "").toString();
        c.notes = v[i].getProperty("n", "").toString();
        c.link = v[i].getProperty("u", "").toString();
        c.count = (int) v[i].getProperty("c", 1);
        c.at = (int64) v[i].getProperty("at", 0);
        list.add(c);
    }
    const ScopedLock sl(mSongLock);
    list.addArray(mSongHistory);   // (anything added before loading finished)
    mSongHistory = list;
}

void SonobusAudioProcessor::saveSongHistory()
{
    Array<var> arr;
    {
        const ScopedLock sl(mSongLock);
        for (auto & c : mSongHistory) {
            auto * o = new DynamicObject();
            o->setProperty("t", c.title);
            o->setProperty("k", c.key);
            o->setProperty("b", c.tempo);
            o->setProperty("n", c.notes);
            if (c.link.isNotEmpty()) o->setProperty("u", c.link);
            o->setProperty("c", c.count);
            o->setProperty("at", c.at);
            arr.add(var(o));
        }
    }
    auto f = getSupportDir().getChildFile("SonobusTW Songs.json");
    f.getParentDirectory().createDirectory();
    f.replaceWithText(JSON::toString(var(arr)));
}

// ---- TW190/TW194: Song requests (a shared list) --------------------------------------------
// Anyone can request a song: everyone on SonobusTW in the room sees it in their Requests box (people on
// regular SonoBus get a chat line). The same song asked for again joins its line; songs asked for by more
// people come first. The leader (Take requests, else whoever called the last song) picks one to call; a song
// that's called leaves everyone's list. The leader sends the list to people who join later.
namespace {
    const char * reqTag = "twreq";          // a new request (twreqd=<song>)
    const char * reqDataPrefix = "twreqd=";
    const char * reqDelTag = "twreqdel";    // the leader took one off (twreqt=<base64 title>)
    const char * reqListTag = "twreqlist";  // the whole list, for someone who joined (twreql=<base64 json>)
    String requestKey (const String & title) { return title.trim().toLowerCase(); }
    // a called song is that request: the same title, or the same before " - " (a list adds the artist:
    // "Hotel California" called as "Hotel California - Eagles")
    bool sameSong (const String & request, const String & called)
    {
        const String a = requestKey(request), b = requestKey(called);
        if (a.isEmpty() || b.isEmpty()) return false;
        if (a == b) return true;
        const String a1 = a.upToFirstOccurrenceOf(" - ", false, false).trim(), b1 = b.upToFirstOccurrenceOf(" - ", false, false).trim();
        return a1 == b || b1 == a || (a1 == b1 && (a1 == a || b1 == b));
    }
    String b64 (const String & s) { return Base64::toBase64(s.toRawUTF8(), s.getNumBytesAsUTF8()); }
    String unb64 (const String & s) { MemoryOutputStream mo; if (!Base64::convertFromBase64(mo, s)) return {}; return mo.toUTF8(); }
    String tagValue (const StringArray & tags, const String & prefix)
    {
        for (auto & t : tags) if (t.startsWith(prefix)) return t.substring(prefix.length());
        return {};
    }
}

String SonobusAudioProcessor::getRequestLeader (String * why) const
{
    // TW252: the chart leader picks from the requests (was: whoever ticked Take requests, else whoever
    // called the last song)
    return getChartLeader(why);
}

bool SonobusAudioProcessor::amRequestLeader() const
{
    const String me = getCurrentUsername();
    return me.isNotEmpty() && mySongsGoToAll();   // TW263: no chart leader yet: anyone picks
}

// add (or join) a request on our own list; returns how many people asked for it
static int mergeRequest (Array<SonobusAudioProcessor::SongRequest> & list, const SonobusAudioProcessor::SongCard & card,
                         const StringArray & from, int64 firstAt, bool onlyLeader = false)
{
    for (auto & r : list) {
        if (requestKey(r.song.title) != requestKey(card.title)) continue;
        for (auto & f : from) if (f.isNotEmpty() && !r.from.contains(f)) r.from.add(f);
        if (!onlyLeader) r.onlyLeader = false;   // TW253: asked for in the open too: everyone's
        if (r.song.link.isEmpty() && card.link.isNotEmpty()) { r.song.link = card.link; r.song.jazz = card.jazz; r.song.chartUrl = card.chartUrl; }
        if (firstAt > 0 && firstAt < r.firstAt) r.firstAt = firstAt;
        return r.from.size();
    }
    if (list.size() >= 60) list.remove(0);
    SonobusAudioProcessor::SongRequest r;
    r.song = card;
    r.from = from;
    r.firstAt = firstAt > 0 ? firstAt : Time::currentTimeMillis();
    r.onlyLeader = onlyLeader;
    list.add(r);
    return r.from.size();
}

static var requestToVar (const SonobusAudioProcessor::SongRequest & r)
{
    auto * o = new DynamicObject();
    o->setProperty("t", r.song.title.substring(0, 120));
    if (r.song.link.isNotEmpty()) o->setProperty("u", r.song.link.substring(0, 300));
    if (r.song.jazz) o->setProperty("jz", true);
    Array<var> f;
    for (auto & n : r.from) f.add(n);
    o->setProperty("f", f);
    o->setProperty("at", r.firstAt);
    return var(o);
}

bool SonobusAudioProcessor::addSongRequest (const String & text, String & error)
{
    String title = text.trim().substring(0, 120);
    SongCard card;
    const String link = SongCard::cleanLink(title);
    if (link.isNotEmpty()) {
        if (SongCard::isDriveFolderLink(link)) { error = TRANS("That's a Google Drive folder - request a song from it instead."); return false; }
        card.link = link;
        title = SongCard::titleFromLink(link);
        if (title.isEmpty()) title = TRANS("(see the link)");
    }
    if (title.isEmpty()) { error = TRANS("Type the song you'd like to request."); return false; }
    const String me = getCurrentUsername();
    if (!isConnectedToServer() || getCurrentJoinedGroup().isEmpty()) { error = TRANS("Join a room first."); return false; }
    card.title = title;
    card.by = me;
    card.at = Time::currentTimeMillis();
    // TW253: only the chart leader (if that's your choice)
    const String leader = getChartLeader();
    const StringArray leaders = getChartLeaders();   // TW264: up to 3
    const bool onlyLeader = getRequestsOnlyLeader() && !leaders.isEmpty();   // TW263: no leader: to everyone
    int people = 0;
    {
        const ScopedLock sl(mSongLock);
        people = mergeRequest(mSongRequests, card, StringArray(me), card.at, onlyLeader && !leaders.contains(me));
    }
    ++mSongRequestChanges;

    // everyone on SonobusTW (hidden: it shows in their Requests box); regular SonoBus: a chat line
    StringArray tw, plain;
    for (int i = 0; i < getNumberRemotePeers(); ++i) {
        if (!getRemotePeerConnected(i)) continue;
        const String n = getRemotePeerUserName(i);
        if (n.isEmpty() || isRemotePeerVisitor(i)) continue;
        if (onlyLeader && !leaders.contains(n)) continue;   // TW264: to every leader
        (isRemotePeerTw(i) ? tw : plain).add(n);
    }
    if (tw.size() > 0)
        sendChatEvent(SBChatEvent(SBChatEvent::UserType, getCurrentJoinedGroup(), me, tw.joinIntoString("|"),
                                  String(reqTag) + "," + (onlyLeader ? "twreqp," : "") + reqDataPrefix + songToBase64(card), ""));
    if (plain.size() > 0) {
        String t = noteIcon + " " + TRANS("Song request: ") + card.title;
        if (card.link.isNotEmpty()) t << "  " << card.link;
        sendChatEvent(SBChatEvent(SBChatEvent::UserType, getCurrentJoinedGroup(), me, plain.joinIntoString("|"), "", t));
    }
    std::cout << "REQUEST added: \"" << card.title << "\" (" << people << (people == 1 ? " person" : " people") << ")" << (onlyLeader ? " only for the chart leader" : "") << ", sent to "
              << (tw.isEmpty() ? String("nobody on SonobusTW") : tw.joinIntoString(", ")) << (plain.isEmpty() ? String() : ", chat line to " + plain.joinIntoString(", ")) << std::endl;
    return true;
}

bool SonobusAudioProcessor::handleSongRequestChat (const String & from, const StringArray & tags)
{
    // the leader took one off
    if (tags.contains(reqDelTag)) {
        const String t = unb64(tagValue(tags, "twreqt="));
        if (t.isNotEmpty()) { std::cout << "REQUEST " << from << " took off: \"" << t << "\"" << std::endl; removeSongRequest(t, false); }
        return true;
    }
    // the whole list (we just joined)
    if (tags.contains(reqListTag)) {
        const var v = JSON::parse(unb64(tagValue(tags, "twreql=")));
        if (!v.isArray()) return false;
        int n = 0;
        {
            const ScopedLock sl(mSongLock);
            for (auto & e : *v.getArray()) {
                SongCard c;
                c.title = e.getProperty("t", "").toString().trim().substring(0, 120);
                if (c.title.isEmpty()) continue;
                c.link = SongCard::cleanLink(e.getProperty("u", "").toString());
                if (SongCard::isDriveFolderLink(c.link)) c.link.clear();
                c.jazz = (bool) e.getProperty("jz", false);
                StringArray f;
                if (auto * fa = e.getProperty("f", var()).getArray()) for (auto & x : *fa) f.add(x.toString().substring(0, 60));
                if (f.isEmpty()) f.add(from);
                mergeRequest(mSongRequests, c, f, (int64) e.getProperty("at", 0));
                ++n;
            }
        }
        std::cout << "REQUEST list from " << from << ": " << n << " song(s)" << std::endl;
        ++mSongRequestChanges;
        return true;
    }
    // a new request
    SongCard card;
    const var v = JSON::parse(unb64(tagValue(tags, reqDataPrefix)));
    if (!v.isObject()) return false;
    card.title = v.getProperty("t", "").toString().trim().substring(0, 120);
    card.link = SongCard::cleanLink(v.getProperty("u", "").toString());
    card.jazz = (bool) v.getProperty("jz", false);
    if (card.title.isEmpty() || SongCard::isDriveFolderLink(card.link)) return false;
    card.by = from;
    int people = 0;
    {
        const ScopedLock sl(mSongLock);
        people = mergeRequest(mSongRequests, card, StringArray(from), Time::currentTimeMillis(), tags.contains("twreqp"));
    }
    std::cout << "REQUEST from " << from << ": \"" << card.title << "\" (" << people << (people == 1 ? " person" : " people") << ")" << (tags.contains("twreqp") ? " just for the chart leader " : " ") << card.link << std::endl;
    ++mSongRequestChanges;
    return true;
}

// the leader sends the list to people who joined (from updateSongShare)
void SonobusAudioProcessor::shareRequestList (const std::map<String, double> & seen, double now)
{
    StringArray to;
    Array<var> items;
    {
        const ScopedLock sl(mSongLock);
        for (auto it = mReqListSentTo.begin(); it != mReqListSentTo.end();)   // (left: send again if they come back)
            it = seen.count(*it) ? std::next(it) : mReqListSentTo.erase(it);
        if (mSongRequests.isEmpty()) return;
        for (auto & r : mSongRequests) if (!r.onlyLeader) items.add(requestToVar(r));   // TW253: (not the ones just for the leader)
        if (items.isEmpty()) return;
    }
    if (!amRequestLeader()) return;
    for (int i = 0; i < getNumberRemotePeers(); ++i) {
        if (!getRemotePeerConnected(i) || !isRemotePeerTw(i)) continue;
        const String n = getRemotePeerUserName(i);
        auto it = seen.find(n);
        if (n.isEmpty() || it == seen.end() || now - it->second < 3000.0) continue;
        const ScopedLock sl(mSongLock);
        if (mReqListSentTo.count(n)) continue;
        mReqListSentTo.insert(n);
        to.add(n);
    }
    if (to.isEmpty()) return;
    String json = JSON::toString(var(items), true);
    while (json.getNumBytesAsUTF8() > 6000 && items.size() > 1) { items.remove(0); json = JSON::toString(var(items), true); }
    sendChatEvent(SBChatEvent(SBChatEvent::UserType, getCurrentJoinedGroup(), getCurrentUsername(), to.joinIntoString("|"),
                              String(reqListTag) + ",twreql=" + b64(json), ""));
    std::cout << "REQUEST list (" << items.size() << ") sent to " << to.joinIntoString(", ") << std::endl;
}

Array<SonobusAudioProcessor::SongRequest> SonobusAudioProcessor::getSongRequests() const
{
    Array<SongRequest> list;
    { const ScopedLock sl(mSongLock); list = mSongRequests; }
    std::stable_sort(list.begin(), list.end(), [] (const SongRequest & a, const SongRequest & b) {
        if (a.from.size() != b.from.size()) return a.from.size() > b.from.size();
        return a.firstAt < b.firstAt;
    });
    return list;
}

void SonobusAudioProcessor::removeSongRequest (const String & title, bool called)
{
    bool removed = false;
    {
        const ScopedLock sl(mSongLock);
        for (int i = mSongRequests.size(); --i >= 0;)
            if (called ? sameSong(mSongRequests.getReference(i).song.title, title)
                       : requestKey(mSongRequests.getReference(i).song.title) == requestKey(title)) { mSongRequests.remove(i); removed = true; }
    }
    if (removed) { std::cout << "REQUEST " << (called ? "done (called)" : "removed") << ": \"" << title << "\"" << std::endl; ++mSongRequestChanges; }
}

void SonobusAudioProcessor::dismissSongRequest (const String & title)
{
    removeSongRequest(title, false);
    StringArray tw;
    for (int i = 0; i < getNumberRemotePeers(); ++i)
        if (getRemotePeerConnected(i) && isRemotePeerTw(i) && getRemotePeerUserName(i).isNotEmpty()) tw.add(getRemotePeerUserName(i));
    if (tw.size() > 0)
        sendChatEvent(SBChatEvent(SBChatEvent::UserType, getCurrentJoinedGroup(), getCurrentUsername(), tw.joinIntoString("|"),
                                  String(reqDelTag) + ",twreqt=" + b64(title.trim()), ""));
}

// ---- TW193: Take requests -------------------------------------------------------------------
void SonobusAudioProcessor::sendRequestHost (const StringArray & to, bool on)
{
    if (to.isEmpty()) return;
    sendChatEvent(SBChatEvent(SBChatEvent::UserType, getCurrentJoinedGroup(), getCurrentUsername(), to.joinIntoString("|"),
                              String("twreqhost,twreqon=") + (on ? "1" : "0"), ""));
    std::cout << "REQUESTS taking: " << (on ? "on" : "off") << ", told " << to.joinIntoString(", ") << std::endl;
}

void SonobusAudioProcessor::setTakingRequests (bool yes)
{
    if (mTakingRequests.load() == yes) return;
    mTakingRequests = yes;
    StringArray told;
    {
        const ScopedLock sl(mSongLock);
        if (yes) mRequestHost.clear();   // (you are, now)
        for (auto & n : mRequestHostSentTo) told.add(n);
        mRequestHostSentTo.clear();
    }
    if (!yes) sendRequestHost(told, false);   // (on: updateSongShare tells everyone within 2 s)
    else updateSongShare();
}

void SonobusAudioProcessor::handleRequestHostChat (const String & from, const StringArray & tags)
{
    const bool on = tags.contains("twreqon=1");
    {
        const ScopedLock sl(mSongLock);
        if (on) mRequestHost = from;
        else if (mRequestHost == from) mRequestHost.clear();
    }
    // someone else took over: we're not taking requests any more
    if (on && mTakingRequests.load()) {
        mTakingRequests = false;
        const ScopedLock sl(mSongLock);
        mRequestHostSentTo.clear();
    }
    std::cout << "REQUESTS " << from << (on ? " is taking requests" : " stopped taking requests") << std::endl;
    ++mSongRequestChanges;   // (the windows show who it is)
}


// ---- TW270: your set-list ---------------------------------------------------------------------
void SonobusAudioProcessor::loadSetList()
{
    {
        const ScopedLock sl(mSongLock);
        if (mSetListLoaded) return;
        mSetListLoaded = true;
    }
    const var v = JSON::parse(getSupportDir().getChildFile("SonobusTW Set-list.json"));
    Array<SongCard> list;
    if (v.isArray())
        for (int i = 0; i < v.size(); ++i) {
            SongCard c;
            c.title = v[i].getProperty("t", "").toString();
            if (c.title.isEmpty()) continue;
            c.key = v[i].getProperty("k", "").toString();
            c.tempo = v[i].getProperty("b", "").toString();
            c.notes = v[i].getProperty("n", "").toString();
            c.link = v[i].getProperty("u", "").toString();
            c.jazz = (bool) v[i].getProperty("jz", false);
            list.add(c);
        }
    const ScopedLock sl(mSongLock);
    list.addArray(mSetList);   // (anything added before loading finished)
    mSetList = list;
    std::cout << "SETLIST loaded " << mSetList.size() << " song(s)" << std::endl;
}

void SonobusAudioProcessor::saveSetList()
{
    Array<var> arr;
    {
        const ScopedLock sl(mSongLock);
        for (auto & c : mSetList) {
            auto * o = new DynamicObject();
            o->setProperty("t", c.title);
            if (c.key.isNotEmpty()) o->setProperty("k", c.key);
            if (c.tempo.isNotEmpty()) o->setProperty("b", c.tempo);
            if (c.notes.isNotEmpty()) o->setProperty("n", c.notes);
            if (c.link.isNotEmpty()) o->setProperty("u", c.link);
            if (c.jazz) o->setProperty("jz", true);
            arr.add(var(o));
        }
    }
    auto f = getSupportDir().getChildFile("SonobusTW Set-list.json");
    f.getParentDirectory().createDirectory();
    f.replaceWithText(JSON::toString(var(arr)));
    ++mSetListChanges;
}

Array<SonobusAudioProcessor::SongCard> SonobusAudioProcessor::getSetList()
{
    loadSetList();
    const ScopedLock sl(mSongLock);
    return mSetList;
}

void SonobusAudioProcessor::addToSetList (const SongCard & card)
{
    SongCard c;
    c.title = card.title.trim();
    c.link = SongCard::cleanLink(card.link);
    if (c.title.isEmpty() && c.link.isNotEmpty()) c.title = SongCard::titleFromLink(c.link);
    if (c.title.isEmpty()) return;
    c.key = card.key.trim(); c.tempo = card.tempo.trim(); c.notes = card.notes.trim(); c.jazz = card.jazz;
    loadSetList();
    {
        const ScopedLock sl(mSongLock);
        mSetList.add(c);
    }
    std::cout << "SETLIST added \"" << c.title << "\"" << (c.link.isNotEmpty() ? " (with its link)" : "") << std::endl;
    saveSetList();
}

void SonobusAudioProcessor::removeFromSetList (int index)
{
    loadSetList();
    String t;
    {
        const ScopedLock sl(mSongLock);
        if (!isPositiveAndBelow(index, mSetList.size())) return;
        t = mSetList.getReference(index).title;
        mSetList.remove(index);
    }
    std::cout << "SETLIST removed \"" << t << "\"" << std::endl;
    saveSetList();
}

void SonobusAudioProcessor::moveInSetList (int index, int delta)
{
    loadSetList();
    {
        const ScopedLock sl(mSongLock);
        const int to = index + delta;
        if (!isPositiveAndBelow(index, mSetList.size()) || !isPositiveAndBelow(to, mSetList.size())) return;
        mSetList.swap(index, to);
    }
    saveSetList();
}

// a song you called: off the set-list (the first one with that title)
bool SonobusAudioProcessor::crossOffSetList (const String & title)
{
    loadSetList();
    const String key = title.trim().toLowerCase();
    String t;
    {
        const ScopedLock sl(mSongLock);
        for (int i = 0; i < mSetList.size(); ++i)
            if (mSetList.getReference(i).title.trim().toLowerCase() == key) { t = mSetList.getReference(i).title; mSetList.remove(i); break; }
    }
    if (t.isEmpty()) return false;
    std::cout << "SETLIST crossed off \"" << t << "\" (called)" << std::endl;
    saveSetList();
    return true;
}
