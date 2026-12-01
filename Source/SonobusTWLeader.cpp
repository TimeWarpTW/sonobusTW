// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW "Leader" mode: stand right next to the person you pick (the leader).
// TW123: each player is estimated, matched or left alone, by how far their latency is from the
// leader's (two % sliders, see applyLeaderMode). The notes below describe the estimate part.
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

void SonobusAudioProcessor::setLeaderEstPct (float pct)
{
    mState.state.setProperty("twLeadEstPct", jlimit(0.0f, 100.0f, std::round(pct)), nullptr);
    if (mLeadActive) applyLeaderMode(true, nullptr);
}

void SonobusAudioProcessor::setLeaderMatchPct (float pct)
{
    mState.state.setProperty("twLeadMatchPct", jlimit(0.0f, 100.0f, std::round(pct)), nullptr);
    if (mLeadActive) applyLeaderMode(true, nullptr);
}

void SonobusAudioProcessor::setLeaderBothWays (bool yes)
{
    mState.state.setProperty("twLeadBothWays", yes, nullptr);
    if (mLeadActive) applyLeaderMode(true, nullptr);
}

void SonobusAudioProcessor::setLeaderPreferMatch (bool yes)
{
    mState.state.setProperty("twLeadPreferMatch", yes, nullptr);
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
    mLeadBufTouched.clear();
}

void SonobusAudioProcessor::setLeaderPersonManual (const String & name, bool manual)
{
    if (!mLeadActive || name.isEmpty()) return;
    if (manual) {
        mLeadManual.insert(name);
        mLeadBufTouched.erase(name);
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
    // TW123: every player is put in a group by how much slower (or, with "Faster or slower",
    // how much faster or slower) their latency is than the leader's (you -> them, no Send Delay):
    //   within the Estimate %  -> estimated: hears you when they hear the leader (their time to the
    //                             leader from SonobusTW reports or a guess); your buffer for them padded
    //   within the Match %     -> matched: hears you at the same moment the leader does
    //   within both            -> "When a player fits both" decides
    //   within neither         -> left alone (their regular Send Delay); Reset people are manual
    // One shared moment A (ms after you play) is when the leader hears you; you hear yourself after
    // (leader -> you) + A, so lining up with the leader keeps everyone in their place.
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float blockMs = (float) (1e3 * currSamplesPerBlock / sr);
    // Internet timing wobbles by a few ms from one check (every 2 s) to the next. Each change to
    // a delay or buffer briefly fades or disturbs the sound, so after the start a setting is only
    // changed when it's off by at least stepMs for settleChecks checks in a row (about 6 s).
    const float stepMs = 5.0f;
    const int settleChecks = 3;
    auto settled = [this, force, settleChecks] (const String & key, bool off) -> bool {
        if (force || !off) { mLeadPending.erase(key); return force; }
        if (++mLeadPending[key] < settleChecks) return false;
        mLeadPending.erase(key);
        return true;
    };

    struct Peer { int index; String name; float inBase; float outBase;
                  float halfPingMs; float inLatMs; float outLatMs; float bufForUsMs; GeoLocator::Location loc; bool hasAudioInfo; };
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
        const auto & o = mJamPeerOrig[name];
        // measured with our padding taken back out, so it can't creep
        const float curBufEff  = jmax(getRemotePeerBufferTime(i), blockMs);
        const float origBufEff = jmax(o.bufferMs, blockMs);
        const float inBase  = li.incomingMs - (curBufEff - origBufEff) + blockMs;   // them -> your ears
        const float outBase = blockMs + li.outgoingMs;                               // you -> their ears, no Send Delay
        if (name == mLeadName) leaderIdx = peers.size();
        float inLat = blockMs, outLat = blockMs;
        const bool hasAudioInfo = getRemotePeerAudioLatencies(i, inLat, outLat);
        String host; int port = 0;
        GeoLocator::Location loc;
        if (getRemotePeerAddressInfo(i, host, port) && host.isNotEmpty()) loc = GeoLocator::lookup(host);
        peers.add({ i, name, inBase, outBase, 0.5f * li.pingMs, inLat, outLat,
                    jmax(0.0f, getRemotePeerJitterBufferForUs(i)), loc, hasAudioInfo });
    }

    LeadStatus st;
    st.active = true;
    st.estPct = getLeaderEstPct();
    st.matchPct = getLeaderMatchPct();
    st.bothWays = getLeaderBothWays();
    st.preferMatch = getLeaderPreferMatch();
    if (leaderIdx < 0) {
        st.leaderHere = false;
        mLeadStatus = st;
        if (summary) *summary = mLeadName + TRANS(" isn't in the room (or not measured yet).");
        return;
    }
    st.leaderHere = true;
    const auto & L = peers.getReference(leaderIdx);
    const float dAM = L.inBase;    // leader -> you
    const float dMA = L.outBase;   // you -> leader
    st.leaderToYouMs = dAM;
    st.leaderBaseMs = dMA;
    st.roundTripMs = dAM + dMA;

    // ---- groups ----
    // % = how much slower (+) or faster (-) than the leader; 100% Match = no limit
    auto pctOf = [dMA] (float out) { return dMA > 0.01f ? 100.0f * (out - dMA) / dMA : 0.0f; };
    auto within = [&st] (float pct, float limit, bool isMatch) {
        if (isMatch && limit >= 99.95f) return true;   // Match 100% = no limit
        if (pct <= 0.0f) return st.bothWays ? (-pct <= limit + 1.0e-3f) : true;
        return pct <= limit + 1.0e-3f;
    };
    st.estMaxMs = dMA * (1.0f + st.estPct / 100.0f);
    st.matchMaxMs = st.matchPct >= 99.95f ? -1.0f : dMA * (1.0f + st.matchPct / 100.0f);
    st.estMinMs = st.bothWays ? dMA * jmax(0.0f, 1.0f - st.estPct / 100.0f) : 0.0f;
    st.matchMinMs = (st.bothWays && st.matchPct < 99.95f) ? dMA * jmax(0.0f, 1.0f - st.matchPct / 100.0f) : 0.0f;
    enum { GLeader = 0, GMatch = 1, GEst = 2, GAlone = 3, GManual = 4 };
    std::map<String, int> group;
    for (auto & p : peers) {
        if (p.name == mLeadName) { group[p.name] = GLeader; continue; }
        if (mLeadManual.count(p.name)) { group[p.name] = GManual; continue; }
        const float pct = pctOf(p.outBase);
        const bool e = within(pct, st.estPct, false), m = within(pct, st.matchPct, true);
        group[p.name] = (e && m) ? (st.preferMatch ? GMatch : GEst) : e ? GEst : m ? GMatch : GAlone;
    }

    // ---- the leader's connection to the estimated players (reports, else a guess) ----
    std::map<String, float> dAX, dXA;
    std::map<String, int> dAXFrom;
    const bool guessOn = getLeaderGuessUnknown();
    float kmPerMs = defaultKmPerMs;
    {
        double sumKm = 0.0, sumMs = 0.0;
        for (auto & p : peers) {
            double la, lo;
            if (p.loc.isLocal || !GeoLocator::approxPosition(p.loc, la, lo)) continue;
            const double km = GeoLocator::distanceKm(myLatDeg, myLonDeg, la, lo);
            const double ms = p.halfPingMs - 4.0;
            if (km < 500.0 || ms < 1.0) continue;
            sumKm += km; sumMs += ms;
            st.mapFrom.add(p.name);
        }
        if (sumMs > 0.0) kmPerMs = jlimit(60.0f, 250.0f, (float) (sumKm / sumMs));
        else st.mapFrom.clear();
    }
    st.mapKmPerMs = kmPerMs;
    // see the notes at the top: map guess, or "line east of you", kept within your own trips
    auto guessPath = [kmPerMs] (const Peer & from, const Peer & to, int * how) -> float {
        if (!from.hasAudioInfo || !to.hasAudioInfo) return -1.0f;
        const float homeMs = 4.0f;
        const float a = from.halfPingMs, b = to.halfPingMs;
        const float lo = std::abs(a - b), hi = jmax(lo, a + b);
        float net = lo + homeMs;
        int kind = 4;   // line
        double la1, lo1, la2, lo2;
        if (from.loc.isLocal && to.loc.isLocal) { net = 1.0f; kind = 3; }
        else if (GeoLocator::approxPosition(from.loc, la1, lo1) && GeoLocator::approxPosition(to.loc, la2, lo2)) {
            net = homeMs + (float) (GeoLocator::distanceKm(la1, lo1, la2, lo2) / kmPerMs);
            kind = 3;   // map
        }
        net = jlimit(lo, hi, net);
        if (how) *how = kind;
        return from.inLatMs + 2.5f + net + to.bufForUsMs + to.outLatMs;
    };
    for (auto & p : peers) {
        if (group[p.name] != GEst) continue;
        int src = 0;
        dAX[p.name] = getTwDirectedPath(mLeadName, p.name, &src);
        dAXFrom[p.name] = src;
        dXA[p.name] = getTwDirectedPath(p.name, mLeadName);
        if (guessOn && dAX[p.name] < 0.0f) {
            int how = 0;
            const float g = guessPath(L, p, &how);
            if (g >= 0.0f) { dAX[p.name] = g; dAXFrom[p.name] = how; }
        }
        if (guessOn && dXA[p.name] < 0.0f) dXA[p.name] = guessPath(p, L, nullptr);
        if (dAX[p.name] < 0.0f) group[p.name] = GMatch;   // can't be estimated: matched instead
    }

    // ---- A: when the leader (and everyone matched) hears you ----
    float T = dMA;
    for (auto & p : peers) if (group[p.name] == GMatch) T = jmax(T, p.outBase);
    float need = dMA;
    for (auto & p : peers) if (group[p.name] == GEst) need = jmax(need, p.outBase - dAX[p.name]);
    const float extraNeeded = std::ceil(jmax(0.0f, need - dMA));
    const float A = jmax(T, dMA + jmin(extraNeeded, getLeaderExtraMaxMs()));
    st.targetMs = A;
    st.extraMs = A - dMA;
    st.extraNeededMs = jmax(extraNeeded, T - dMA);

    for (auto & p : peers) {
        const auto & o = mJamPeerOrig[p.name];
        const int g = group[p.name];
        const float curSd = getRemotePeerSendDelay(p.index);
        LeadStatus::Person pr;
        pr.name = p.name;
        pr.isLeader = g == GLeader;
        pr.youToThemMs = p.outBase;
        pr.pct = pctOf(p.outBase);
        pr.theirBufferMs = getRemotePeerJitterBufferForUs(p.index);
        pr.estimated = g == GEst;
        pr.manual = g == GManual;
        pr.overLimit = g == GAlone;

        // listening buffer: padded only for estimated players; anyone else back to their own
        auto restoreBuffer = [&] {
            if (!mLeadBufTouched.count(p.name)) return;
            setRemotePeerBufferTime(p.index, o.bufferMs);
            setRemotePeerAutoresizeBufferMode(p.index, (AutoNetBufferMode) o.autoMode);
            mLeadBufTouched.erase(p.name);
            mLeadPending.erase("buf:" + p.name);
        };

        if (g == GManual) {
            pr.sendDelayMs = curSd;
            pr.hearsYouMs = p.outBase + curSd;
            st.people.add(pr);
            continue;
        }
        if (g == GAlone) {
            if (mLeadLastSd.count(p.name)) { setRemotePeerSendDelay(p.index, o.sendDelayMs); mLeadLastSd.erase(p.name); }
            mLeadAdj.erase(p.name);
            mLeadPending.erase("sd:" + p.name);
            restoreBuffer();
            const float nowSd = getRemotePeerSendDelay(p.index);
            pr.sendDelayMs = nowSd;
            pr.hearsYouMs = p.outBase + nowSd;
            st.people.add(pr);
            continue;
        }

        float rawSd;
        if (g == GEst) {
            rawSd = dAX[p.name] + A - p.outBase;     // hears you when they hear the leader
            pr.leaderToThemMs = dAX[p.name];
            pr.leaderPathFrom = dAXFrom[p.name];
            if (dAXFrom[p.name] >= 3) st.guessed.add(p.name);
            if (rawSd < -0.5f) st.misses.add({ p.name, -rawSd, false, false, dAXFrom[p.name] >= 3 });
        }
        else rawSd = A - p.outBase;                  // leader and matched: hear you with the leader
        float sd = jlimit(0.0f, maxSendDelayLeadMs, rawSd);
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
        pr.offsetMs = g == GEst ? sd - rawSd : 0.0f;
        pr.lateMs = jmax(0.0f, pr.offsetMs);
        if (std::abs(pr.adjustMs) >= 0.5f) st.adjustments.add({ p.name, pr.adjustMs });

        if (settled("sd:" + p.name, std::abs(curSd - sd) >= stepMs)) { setRemotePeerSendDelay(p.index, sd); mLeadLastSd[p.name] = sd; }
        else mLeadLastSd[p.name] = curSd;
        pr.hearsYouMs = p.outBase + getRemotePeerSendDelay(p.index);

        if (g == GEst) {
            // hear them the way the leader does, later by (leader -> you)
            float targetBuf = jmax(o.bufferMs, blockMs);
            if (dXA[p.name] >= 0.0f) targetBuf += jmax(0.0f, dXA[p.name] + dAM - p.inBase);
            bool initDone = false;
            if (getRemotePeerAutoresizeBufferMode(p.index, initDone) != AutoNetBufferModeOff) {
                setRemotePeerAutoresizeBufferMode(p.index, AutoNetBufferModeOff);   // or auto would undo the padding
                mLeadBufTouched.insert(p.name);
            }
            if (settled("buf:" + p.name, std::abs(getRemotePeerBufferTime(p.index) - targetBuf) >= stepMs)) {
                setRemotePeerBufferTime(p.index, targetBuf);
                mLeadBufTouched.insert(p.name);
            }
            pr.padMs = jmax(0.0f, getRemotePeerBufferTime(p.index) - jmax(o.bufferMs, blockMs));
        }
        else restoreBuffer();
        st.people.add(pr);
    }

    // you hear yourself (and metronome / file playback) after (leader -> you) + A
    st.selfMs = dAM + A;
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
