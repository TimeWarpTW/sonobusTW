// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW room limit (a "soft" limit - the SonoBus server itself has no room size limit).
//
// - You pick a limit for rooms you create (Connect screen, off by default). It's used in a room
//   where you were the first one (nobody else there 3 s after you joined) and shared with the
//   others as "twlim"; other SonobusTW users in the room follow the earliest-joined person's limit.
// - Everyone in the room is put in order of when they joined (SonobusTW users share their
//   join time). The first N are connected.
// - Anyone after that waits in line (#1 is next): our app sends them no audio and takes none
//   from them. Their own SonobusTW tells them their place in line, in their chat.
// - If you're the one who joined a full room, your app holds everyone until it's your turn.
// - When someone leaves, the next person in line is connected automatically.
// - Room limits only work when everyone uses SonobusTW: once someone joins without it (regular
//   SonoBus, or a SonobusTW from before room limits - no "twjoin" 5 s after we first saw them),
//   the limit is turned off for good in that room. Everyone waiting is connected, we share
//   "twlimoff" (so the others and anyone joining later know), and one SonobusTW user (the
//   earliest-joined) sends the people without SonobusTW a chat message saying why; SonobusTW
//   users get the same note from their own app.

#include "SonobusPluginProcessor.h"

void SonobusAudioProcessor::updateRoomLimit()
{
    const String group = isConnectedToServer() ? getCurrentJoinedGroup() : String();

    // a new room (or none): start over
    if (group != mRoomLimitGroup) {
        mRoomLimitGroup = group;
        mRoomLimitJoinedAt = Time::getMillisecondCounterHiRes();
        mRoomLimitMine = false;
        mRoomLimitDecided = false;
        mRoomLimitSelfHeld = false;
        mRoomLimitInUse = 0;
        mRoomLimitFirstSeen.clear();
        mRoomLimitHeld.clear();
        mRoomLimitHeldNames.clear();
        mRoomLimitWaitPos.clear();
        mRoomLimitSelfPos = 0;
        mRoomLimitOffNotice = false;
        mRoomLimitOffFrom = 0;
        const bool wasOff = mRoomLimitOff;
        { const ScopedLock tl (mTwIdentityLock); mRoomLimitOff = false; mRoomLimitOffBy.clear(); }
        if (mRoomLimitShared != 0 || wasOff) { mRoomLimitShared = 0; sendRemotePeerInfoUpdate(-1); }
    }
    if (group.isEmpty()) return;

    const String me = getCurrentUsername();
    const int64 nowWall = Time::currentTimeMillis();
    const int numPeers = getNumberRemotePeers();

    // were we the first one in the room? (decided once, 3 s after joining)
    if (!mRoomLimitDecided && Time::getMillisecondCounterHiRes() - mRoomLimitJoinedAt >= 3000.0) {
        mRoomLimitDecided = true;
        mRoomLimitMine = (numPeers == 0);
    }
    const int shareNow = mRoomLimitMine ? getRoomLimitSetting() : 0;
    if (shareNow != mRoomLimitShared) { mRoomLimitShared = shareNow; sendRemotePeerInfoUpdate(-1); }

    // everyone, in order of joining
    struct Entry { String name; int64 t; int index; bool tw; };
    Array<Entry> all;
    all.add({ me, mTwJoinMs > 0 ? mTwJoinMs : nowWall, -1, true });
    int limit = mRoomLimitMine ? getRoomLimitSetting() : 0;
    int64 limitFromT = mRoomLimitMine ? all.getReference(0).t : std::numeric_limits<int64>::max();
    std::set<String> present;
    StringArray withoutTw;      // here 5 s or more and not sharing SonobusTW info
    String offFromOthers;       // someone here says the limit is off
    for (int i = 0; i < numPeers; ++i) {
        const String name = getRemotePeerUserName(i);
        if (name.isEmpty()) continue;
        if (isRemotePeerVisitor(i)) continue;   // a brief "who's here" visit doesn't take a place
        present.insert(name);
        if (mRoomLimitFirstSeen.find(name) == mRoomLimitFirstSeen.end()) mRoomLimitFirstSeen[name] = nowWall;
        const bool tw = isRemotePeerTw(i);
        if (!tw && getRemotePeerConnected(i) && nowWall - mRoomLimitFirstSeen[name] >= 5000) withoutTw.add(name);
        const String off = getRemotePeerLimitOff(i);
        if (off.isNotEmpty() && offFromOthers.isEmpty()) offFromOthers = off;
        const double tj = getRemotePeerJoinMs(i);
        const int64 t = tj > 0.0 ? (int64) tj : mRoomLimitFirstSeen[name];
        all.add({ name, t, i, tw });
        // not ours: follow the limit of the earliest-joined person who shares one
        const int theirs = getRemotePeerRoomLimit(i);
        if (!mRoomLimitMine && theirs > 0 && t < limitFromT) { limit = theirs; limitFromT = t; }
    }
    // forget people who left
    for (auto it = mRoomLimitFirstSeen.begin(); it != mRoomLimitFirstSeen.end(); )
        it = present.count(it->first) ? std::next(it) : mRoomLimitFirstSeen.erase(it);
    for (auto it = mRoomLimitHeld.begin(); it != mRoomLimitHeld.end(); )
        it = present.count(*it) ? std::next(it) : mRoomLimitHeld.erase(it);

    std::sort(all.begin(), all.end(), [] (const Entry & a, const Entry & b) { return a.t != b.t ? a.t < b.t : a.name < b.name; });

    // someone without SonobusTW is here (or another SonobusTW user says so): the limit is off for good
    if (!mRoomLimitOff && (!withoutTw.isEmpty() || offFromOthers.isNotEmpty())) {
        const String because = !withoutTw.isEmpty() ? withoutTw.joinIntoString(", ") : (offFromOthers == "?" ? String() : offFromOthers);
        { const ScopedLock tl (mTwIdentityLock); mRoomLimitOff = true; mRoomLimitOffBy = because; }
        sendRemotePeerInfoUpdate(-1);
        // tell people only if we were in this room while it had a limit (not when joining one already unlimited)
        const int was = mRoomLimitInUse > 0 ? mRoomLimitInUse : 0;
        if (was > 0) {
            mRoomLimitOffFrom = was;
            mRoomLimitOffNotice = true;   // our own note (the editor shows it)
            // the people without SonobusTW get a chat message, from the earliest-joined SonobusTW user only
            String sender;
            for (auto & e : all) if (e.tw) { sender = e.name; break; }
            StringArray to;
            for (auto & n : StringArray::fromTokens(because, ",", "")) if (present.count(n.trim())) to.add(n.trim());
            if (sender == me && !to.isEmpty()) {
                const String msg = TRANS("This room's ") + String(was) + TRANS("-person limit has been turned off, because ") + to.joinIntoString(", ")
                                 + TRANS(" joined on regular SonoBus, which doesn't support room limits. It's now a normal room with no limit.");
                sendChatEvent(SBChatEvent(SBChatEvent::UserType, group, me, to.joinIntoString("|"), "", msg));
            }
        }
    }
    if (mRoomLimitOff) limit = 0;
    mRoomLimitInUse = limit;

    std::set<String> allowed;
    std::map<String, int> waitPos;
    for (int k = 0; k < all.size(); ++k) {
        if (limit <= 0 || k < limit) allowed.insert(all.getReference(k).name);
        else waitPos[all.getReference(k).name] = k - limit + 1;
    }
    mRoomLimitSelfHeld = limit > 0 && allowed.count(me) == 0;
    mRoomLimitSelfPos = mRoomLimitSelfHeld ? waitPos[me] : 0;
    mRoomLimitWaitPos = waitPos;

    StringArray heldNames;
    for (auto & e : all) {
        if (e.index < 0) continue;
        const bool hold = limit > 0 && (mRoomLimitSelfHeld || allowed.count(e.name) == 0);
        const bool isHeld = mRoomLimitHeld.count(e.name) > 0;
        if (hold && !isHeld) {
            setRemotePeerSendAllow(e.index, false);
            setRemotePeerRecvAllow(e.index, false);
            mRoomLimitHeld.insert(e.name);
        }
        else if (!hold && isHeld) {
            // connect them (unless you've muted sending / receiving for everyone)
            const bool sendOk = !mMainSendMute.get(), recvOk = !mMainRecvMute.get();
            setRemotePeerSendAllow(e.index, sendOk);
            if (sendOk) setRemotePeerSendActive(e.index, true);
            setRemotePeerRecvAllow(e.index, recvOk);
            if (recvOk) setRemotePeerRecvActive(e.index, true);
            mRoomLimitHeld.erase(e.name);
        }
        if (hold && !mRoomLimitSelfHeld) heldNames.add(e.name);
    }
    mRoomLimitHeldNames = heldNames;
}
