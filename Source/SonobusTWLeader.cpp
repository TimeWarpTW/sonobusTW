// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW "Leader" mode: stand right next to the person you pick (the leader).
// TEST (TW110): applyLeaderMode now does simple Send Delay matching (see there); the notes
// below describe the earlier way (TW109 and before), parts of which are no longer used.
//
// Times are measured from someone playing to someone hearing it (ms).
//   - You hear yourself after the round trip to the leader, (leader -> you) + (you -> leader),
//     plus any extra play-ahead E. Lining up your delayed self with what you hear from the
//     leader makes you play C = (you -> leader) + E ahead of the leader's real playing, so
//     the leader hears you right with herself.
//   - Everyone else hears you when they hear the leader: Send Delay toward person X is
//        (leader -> X) + C - (you -> X)
//     (negative only if X's route to you is slower than via the leader by more than E;
//     then X hears you that much after the leader).
//   - You hear the others the way the leader hears them, just later by (leader -> you):
//     your jitter buffer for X is padded up to (X -> leader) + (leader -> you).
// E is only what's needed for such a person, never more than your "Extra play-ahead" allowance.
// The leader's connection to the others comes from what SonobusTW users share ("twjd"):
// from the leader if she runs SonobusTW, or from that person if they do.
// If neither of them does, an educated guess can be used instead (on by default, "Guess for people
// without SonobusTW"): the parts every SonoBus shares (audio blocks, listening buffer) plus a guess
// for the internet trip between them, worked out from your own trips to each of them.
// Your previous settings are remembered (the same way as Jamulus Mode) and put back.

#include <limits>
#include "SonobusPluginProcessor.h"
#include "GeoLocator.h"

namespace {
    const float maxSendDelayLeadMs = 500.0f;
    // where you are (for calibrating the map guess from your own connections): San Jose, CA
    const double myLatDeg = 37.34, myLonDeg = -121.89;
    const float defaultKmPerMs = 130.0f;   // about a 65-70 ms ping San Jose <-> New York
}

void SonobusAudioProcessor::updateTwPaths()
{
    // what we measure right now (not corrected for any padding: these are the real times)
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float blockMs = (float) (1e3 * currSamplesPerBlock / sr);
    DynamicObject::Ptr mine = new DynamicObject();
    bool changed = false;
    var old;
    { const ScopedLock tl (mTwIdentityLock); old = mTwDirPaths; }
    int count = 0;
    const int n = getNumberRemotePeers();
    for (int i = 0; i < n; ++i) {
        const String name = getRemotePeerUserName(i);
        if (name.isEmpty() || !getRemotePeerConnected(i)) continue;
        LatencyInfo li;
        if (!getRemotePeerLatencyInfo(i, li) || li.pingMs <= 0.0f || !li.isreal || li.legacy) continue;
        const float in  = std::round((li.incomingMs + blockMs) * 10.0f) / 10.0f;                                  // them -> your ears
        const float out = std::round((blockMs + li.outgoingMs + getRemotePeerSendDelay(i)) * 10.0f) / 10.0f;      // you -> their ears
        Array<var> pair; pair.add(in); pair.add(out);
        mine->setProperty(Identifier(name), var(pair));
        ++count;
        const var o = old.getProperty(Identifier(name), var());
        if (!o.isArray() || o.size() < 2 || std::abs((float) (double) o[0] - in) >= 1.0f || std::abs((float) (double) o[1] - out) >= 1.0f)
            changed = true;
    }
    if (auto * oo = old.getDynamicObject()) { if (oo->getProperties().size() != count) changed = true; }
    else if (count > 0) changed = true;
    if (changed) {
        { const ScopedLock tl (mTwIdentityLock); mTwDirPaths = var(mine.get()); }
        sendRemotePeerInfoUpdate(-1);
    }
}

float SonobusAudioProcessor::getTwDirectedPath (const String & from, const String & to, int * source) const
{
    // from a person's own report (their "out" to them) first, else the listener's ("in" from them)
    auto reportOf = [this] (const String & who) -> var {
        if (who.isEmpty()) { const ScopedLock tl (mTwIdentityLock); return mTwDirPaths; }
        const int n = getNumberRemotePeers();
        for (int i = 0; i < n; ++i) if (getRemotePeerUserName(i) == who) return getRemotePeerDirPaths(i);
        return {};
    };
    auto field = [] (const var & map, const String & name, int idx) -> float {
        const var v = map.getProperty(Identifier(name.isNotEmpty() ? name : String("_")), var());
        return (v.isArray() && v.size() > idx) ? (float) (double) v[idx] : -1.0f;
    };
    const String me = getCurrentUsername();
    if (source) *source = 0;
    const float a = field(reportOf(from), to.isEmpty() ? me : to, 1);     // from's "out" to them
    if (a >= 0.0f) { if (source) *source = 1; return a; }
    const float b = field(reportOf(to), from.isEmpty() ? me : from, 0);   // to's "in" from them
    if (b >= 0.0f && source) *source = 2;
    return b;
}

void SonobusAudioProcessor::setLeaderGuessUnknown (bool yes)
{
    mState.state.setProperty("twLeadGuess", yes, nullptr);
    if (mLeadActive) applyLeaderMode(false, nullptr);
}

void SonobusAudioProcessor::setLeaderMatchAll (bool yes)
{
    mState.state.setProperty("twLeadMatchAll", yes, nullptr);
    if (mLeadActive) applyLeaderMode(true, nullptr);
}

void SonobusAudioProcessor::setLeaderExtraMaxMs (float ms)
{
    mState.state.setProperty("twLeadExtraMax", jlimit(0.0f, 200.0f, std::round(ms)), nullptr);
    if (mLeadActive) applyLeaderMode(false, nullptr);
}

SonobusAudioProcessor::LeadStatus SonobusAudioProcessor::getLeaderStatus() const
{
    return mLeadStatus;
}

bool SonobusAudioProcessor::startLeaderMode (const String & leaderName, String & summary)
{
    if (leaderName.isEmpty()) return false;
    if (mJamActive) stopJamulusMode();   // the two modes change the same settings
    if (mEarActive) stopEarSync();
    if (mLeadActive) stopLeaderMode();   // picking someone else starts fresh

    saveJamOriginals();
    mLeadAdj.clear();
    mLeadLastSd.clear();
    mLeadPending.clear();
    mLeadManual.clear();
    mLeadActive = true;
    mLeadName = leaderName;
    mLeadStatus = LeadStatus();
    updateTwPaths();

    String detail;
    applyLeaderMode(true, &detail);
    if (!mLeadStatus.leaderHere) {
        stopLeaderMode();
        summary = detail;
        return false;
    }
    if (mJamDryOrig < 0.01f) {
        if (auto * prm = mState.getParameter(paramDry)) prm->setValueNotifyingHost(prm->convertTo0to1(1.0f));
    }
    saveJamulusMarker();
    summary = TRANS("Following ") + leaderName + TRANS(": you hear yourself after ") + String((int) std::lround(mLeadStatus.selfMs))
              + TRANS(" ms - line up with ") + leaderName + TRANS(" and everyone else hears you right with them.");
    if (detail.isNotEmpty()) summary << " " << detail;
    return true;
}

void SonobusAudioProcessor::updateLeaderMode()
{
    if (mLeadActive) applyLeaderMode(false, nullptr);
}

void SonobusAudioProcessor::stopLeaderMode()
{
    if (!mLeadActive) return;
    restoreJamOriginals();
    mLeadActive = false;
    mLeadName.clear();
    mLeadStatus = LeadStatus();
    mLeadAdj.clear();
    mLeadLastSd.clear();
    mLeadPending.clear();
    mLeadManual.clear();
}

void SonobusAudioProcessor::setLeaderPersonManual (const String & name, bool manual)
{
    if (!mLeadActive || name.isEmpty()) return;
    if (manual) {
        mLeadManual.insert(name);
        mLeadAdj.erase(name);
        mLeadLastSd.erase(name);
        mLeadPending.erase("sd:" + name);
        // back to their regular numbers (from before you started following)
        auto o = mJamPeerOrig.find(name);
        if (o != mJamPeerOrig.end()) {
            for (int i = 0; i < getNumberRemotePeers(); ++i) {
                if (getRemotePeerUserName(i) != name) continue;
                setRemotePeerSendDelay(i, o->second.sendDelayMs);
                setRemotePeerBufferTime(i, o->second.bufferMs);
                setRemotePeerAutoresizeBufferMode(i, (AutoNetBufferMode) o->second.autoMode);
                break;
            }
        }
    }
    else mLeadManual.erase(name);
    applyLeaderMode(true, nullptr);
}

void SonobusAudioProcessor::clearLeaderAdjustments()
{
    mLeadAdj.clear();
    if (mLeadActive) applyLeaderMode(true, nullptr);
}

void SonobusAudioProcessor::applyLeaderMode (bool force, String * summary)
{
    // TEST (TW110): simple matching by Send Delay only.
    //   L = ms from the time you play until the leader hears you (no Send Delay).
    //   Everyone whose time is at most 15% above L is matched: they all hear you at T, the
    //   highest of those times (the leader and the faster ones get Send Delay = T - their time).
    //   Anyone more than 15% slower is left alone (unless "Match everyone" is on), and so is
    //   anyone you Reset (manual).
    //   No listening (jitter) buffers are changed. You hear yourself (leader -> you) + T after
    //   you play, so lining up with the leader puts you in time for everyone matched.
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float blockMs = (float) (1e3 * currSamplesPerBlock / sr);
    const float overFactor = 1.15f;

    // Internet timing wobbles by a few ms from one check (every 2 s) to the next. Each change to
    // a delay briefly fades the sound, so after the start a setting is only changed when it's off
    // by at least stepMs for settleChecks checks in a row (about 6 s).
    const float stepMs = 5.0f;
    const int settleChecks = 3;
    auto settled = [this, force, settleChecks] (const String & key, bool off) -> bool {
        if (force || !off) { mLeadPending.erase(key); return force; }
        if (++mLeadPending[key] < settleChecks) return false;
        mLeadPending.erase(key);
        return true;
    };

    struct Peer { int index; String name; float inBase; float outBase; };
    Array<Peer> peers;
    bool newPeople = false;
    int leaderIdx = -1;
    const int numPeers = getNumberRemotePeers();
    for (int i = 0; i < numPeers; ++i) {
        const String name = getRemotePeerUserName(i);
        if (name.isEmpty() || !getRemotePeerConnected(i) || isRemotePeerVisitor(i)) continue;
        LatencyInfo li;
        if (!getRemotePeerLatencyInfo(i, li) || li.pingMs <= 0.0f || !li.isreal || li.legacy) continue;
        if (mJamPeerOrig.find(name) == mJamPeerOrig.end()) {
            JamPeerOrig orig;
            bool initDone = false;
            orig.bufferMs    = getRemotePeerBufferTime(i);
            orig.autoMode    = (int) getRemotePeerAutoresizeBufferMode(i, initDone);
            orig.sendDelayMs = getRemotePeerSendDelay(i);
            mJamPeerOrig[name] = orig;
            newPeople = true;
        }
        if (name == mLeadName) leaderIdx = peers.size();
        peers.add({ i, name, li.incomingMs + blockMs, blockMs + li.outgoingMs });
    }

    LeadStatus st;
    st.active = true;
    if (leaderIdx < 0) {
        st.leaderHere = false;
        mLeadStatus = st;
        if (summary) *summary = mLeadName + TRANS(" isn't in the room (or not measured yet).");
        return;
    }
    st.leaderHere = true;
    const auto & L = peers.getReference(leaderIdx);
    st.leaderToYouMs = L.inBase;
    st.leaderBaseMs = L.outBase;
    st.roundTripMs = L.inBase + L.outBase;
    const float limitMs = getLeaderMatchAll() ? std::numeric_limits<float>::max() : L.outBase * overFactor;

    float T = L.outBase;
    for (auto & p : peers)
        if (!mLeadManual.count(p.name) && p.outBase <= limitMs) T = jmax(T, p.outBase);
    st.targetMs = T;
    st.extraMs = T - L.outBase;

    for (auto & p : peers) {
        const auto & o = mJamPeerOrig[p.name];
        const bool isLeader = (p.name == mLeadName);
        const float curSd = getRemotePeerSendDelay(p.index);
        LeadStatus::Person pr;
        pr.name = p.name;
        pr.isLeader = isLeader;
        pr.youToThemMs = p.outBase;
        pr.theirBufferMs = getRemotePeerJitterBufferForUs(p.index);

        if (!isLeader && mLeadManual.count(p.name)) {
            pr.manual = true;
            pr.sendDelayMs = curSd;
            pr.hearsYouMs = p.outBase + curSd;
            st.people.add(pr);
            continue;
        }
        if (!isLeader && p.outBase > limitMs) {
            // too slow to match: back to (and left at) their regular Send Delay
            pr.overLimit = true;
            if (mLeadLastSd.count(p.name)) { setRemotePeerSendDelay(p.index, o.sendDelayMs); mLeadLastSd.erase(p.name); }
            mLeadAdj.erase(p.name);
            mLeadPending.erase("sd:" + p.name);
            const float nowSd = getRemotePeerSendDelay(p.index);
            pr.sendDelayMs = nowSd;
            pr.hearsYouMs = p.outBase + nowSd;
            st.people.add(pr);
            continue;
        }

        float sd = jlimit(0.0f, maxSendDelayLeadMs, T - p.outBase);
        // your own change to their Send Delay (by hand) is kept on top of what we work out
        {
            auto last = mLeadLastSd.find(p.name);
            if (!force && last != mLeadLastSd.end() && std::abs(curSd - last->second) >= 0.5f)
                mLeadAdj[p.name] += curSd - last->second;
        }
        const float adj = mLeadAdj.count(p.name) ? mLeadAdj[p.name] : 0.0f;
        const float appSd = sd;
        sd = jlimit(0.0f, maxSendDelayLeadMs, appSd + adj);
        if (adj != 0.0f) mLeadAdj[p.name] = sd - appSd;
        pr.sendDelayMs = appSd;
        pr.adjustMs = sd - appSd;
        if (std::abs(pr.adjustMs) >= 0.5f) st.adjustments.add({ p.name, pr.adjustMs });

        if (settled("sd:" + p.name, std::abs(curSd - sd) >= stepMs)) { setRemotePeerSendDelay(p.index, sd); mLeadLastSd[p.name] = sd; }
        else mLeadLastSd[p.name] = curSd;
        pr.hearsYouMs = p.outBase + getRemotePeerSendDelay(p.index);
        st.people.add(pr);
    }

    // you hear yourself (and metronome / file playback) after (leader -> you) + T
    st.selfMs = L.inBase + T;
    const float monMs = jmax(0.0f, st.selfMs - 2.0f * blockMs);
    SonoAudio::DelayParams cur;
    getInputMonitorDelayParams(0, cur);
    if (!cur.enabled || settled("mon", std::abs(cur.delayTimeMs - monMs) >= stepMs)) {
        SonoAudio::DelayParams nd; nd.enabled = true; nd.delayTimeMs = monMs;
        for (int g = 0; g < getInputGroupCount(); ++g) { auto d = nd; setInputMonitorDelayParams(g, d); }
        { auto d = nd; setMetronomeMonitorDelayParams(d); }
        { auto d = nd; setFilePlaybackMonitorDelayParams(d); }
    }
    mLeadStatus = st;
    if (newPeople && !force) saveJamulusMarker();
    if (summary) summary->clear();
}
