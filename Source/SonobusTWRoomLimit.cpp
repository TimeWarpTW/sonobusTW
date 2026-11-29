// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW room limit (a "soft" limit - the SonoBus server itself has no room size limit).
//
// - You pick a limit for rooms you create (Connect screen). It's used in a room where you
//   were the first one (nobody else there 3 s after you joined) and shared with the others
//   as "twlim"; other SonobusTW users in the room follow the earliest-joined person's limit.
// - Everyone in the room is put in order of when they joined (SonobusTW users share their
//   join time; for anyone else, when we first saw them). The first N are connected.
// - Anyone after that is held: our app sends them no audio and takes none from them, and
//   sends them one private chat message saying why. People on regular SonoBus in the room
//   can still hear them - only SonobusTW users follow the limit.
// - If you're the one who joined a full room, your app holds everyone until there's space.
// - When someone leaves, the next person in order is connected automatically.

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
        mRoomLimitMessaged.clear();
        mRoomLimitHeldNames.clear();
        if (mRoomLimitShared != 0) { mRoomLimitShared = 0; sendRemotePeerInfoUpdate(-1); }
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
    struct Entry { String name; int64 t; int index; };
    Array<Entry> all;
    all.add({ me, mTwJoinMs > 0 ? mTwJoinMs : nowWall, -1 });
    int limit = mRoomLimitMine ? getRoomLimitSetting() : 0;
    int64 limitFromT = mRoomLimitMine ? all.getReference(0).t : std::numeric_limits<int64>::max();
    std::set<String> present;
    for (int i = 0; i < numPeers; ++i) {
        const String name = getRemotePeerUserName(i);
        if (name.isEmpty()) continue;
        if (isRemotePeerVisitor(i)) continue;   // a brief "who's here" visit doesn't take a place
        present.insert(name);
        if (mRoomLimitFirstSeen.find(name) == mRoomLimitFirstSeen.end()) mRoomLimitFirstSeen[name] = nowWall;
        const double tj = getRemotePeerJoinMs(i);
        const int64 t = tj > 0.0 ? (int64) tj : mRoomLimitFirstSeen[name];
        all.add({ name, t, i });
        // not ours: follow the limit of the earliest-joined person who shares one
        const int theirs = getRemotePeerRoomLimit(i);
        if (!mRoomLimitMine && theirs > 0 && t < limitFromT) { limit = theirs; limitFromT = t; }
    }
    // forget people who left
    for (auto it = mRoomLimitFirstSeen.begin(); it != mRoomLimitFirstSeen.end(); )
        it = present.count(it->first) ? std::next(it) : mRoomLimitFirstSeen.erase(it);
    for (auto it = mRoomLimitHeld.begin(); it != mRoomLimitHeld.end(); )
        it = present.count(*it) ? std::next(it) : mRoomLimitHeld.erase(it);
    for (auto it = mRoomLimitMessaged.begin(); it != mRoomLimitMessaged.end(); )
        it = present.count(*it) ? std::next(it) : mRoomLimitMessaged.erase(it);

    mRoomLimitInUse = limit;
    std::sort(all.begin(), all.end(), [] (const Entry & a, const Entry & b) { return a.t != b.t ? a.t < b.t : a.name < b.name; });
    std::set<String> allowed;
    for (int k = 0; k < all.size() && (limit <= 0 || k < limit); ++k) allowed.insert(all.getReference(k).name);
    mRoomLimitSelfHeld = limit > 0 && allowed.count(me) == 0;

    const String message = TRANS("Sorry, this room is full (limit ") + String(limit) + TRANS(" people). ")
                         + TRANS("It's kept small to help keep the delay low and the connections steady for everyone. Please try again later.");
    StringArray heldNames;
    for (auto & e : all) {
        if (e.index < 0) continue;
        const bool hold = limit > 0 && (mRoomLimitSelfHeld || allowed.count(e.name) == 0);
        const bool isHeld = mRoomLimitHeld.count(e.name) > 0;
        if (hold && !isHeld) {
            setRemotePeerSendAllow(e.index, false);
            setRemotePeerRecvAllow(e.index, false);
            mRoomLimitHeld.insert(e.name);
            if (!mRoomLimitSelfHeld && mRoomLimitMessaged.count(e.name) == 0) {
                sendChatEvent(SBChatEvent(SBChatEvent::UserType, group, me, e.name, "", message));
                mRoomLimitMessaged.insert(e.name);
            }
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
