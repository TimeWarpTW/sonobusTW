// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW "Leader" mode: stand right next to the person you pick (the leader).
//
// Times are measured from someone playing to someone hearing it (ms).
//   - You hear yourself after the leader's delay to you, plus a cushion C. Lining up
//     your delayed self with what you hear from the leader makes you play C ms ahead
//     of the leader's real playing.
//   - Everyone else hears you when they hear the leader: Send Delay toward person X is
//        (leader -> X) + C - (you -> X)
//     and toward the leader herself  C - (you -> leader)  (0 = she hears you right with her).
//     If that comes out negative, X hears you that much after the leader.
//   - You hear the others the way the leader hears them, just later by (leader -> you):
//     your jitter buffer for X is padded up to (X -> leader) + (leader -> you).
// C is the smallest that lets everyone (optionally also the leader) hear you in time,
// but never more than your Max cushion.
// The leader's connection to the others comes from what SonobusTW users share ("twjd"):
// from the leader if she runs SonobusTW, or from that person if they do.
// Your previous settings are remembered (the same way as Jamulus Mode) and put back.

#include "SonobusPluginProcessor.h"

namespace {
    const float maxSendDelayLeadMs = 500.0f;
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

float SonobusAudioProcessor::getTwDirectedPath (const String & from, const String & to) const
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
    const float a = field(reportOf(from), to.isEmpty() ? me : to, 1);     // from's "out" to them
    if (a >= 0.0f) return a;
    return field(reportOf(to), from.isEmpty() ? me : from, 0);            // to's "in" from them
}

void SonobusAudioProcessor::setLeaderMaxCushionMs (float ms)
{
    mState.state.setProperty("twLeadMaxCushion", jlimit(0.0f, 200.0f, std::round(ms)), nullptr);
    if (mLeadActive) applyLeaderMode(false, nullptr);
}

void SonobusAudioProcessor::setLeaderCoversLeader (bool yes)
{
    mState.state.setProperty("twLeadCoverLeader", yes, nullptr);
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
    if (mLeadActive) stopLeaderMode();   // picking someone else starts fresh

    saveJamOriginals();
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
}

void SonobusAudioProcessor::applyLeaderMode (bool force, String * summary)
{
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float blockMs = (float) (1e3 * currSamplesPerBlock / sr);
    const float changeMs = 2.0f;

    struct Peer { int index; String name; float inBase; float outBase; };
    Array<Peer> peers;
    bool newPeople = false;
    int leaderIdx = -1;
    const int numPeers = getNumberRemotePeers();
    for (int i = 0; i < numPeers; ++i) {
        const String name = getRemotePeerUserName(i);
        if (name.isEmpty() || !getRemotePeerConnected(i)) continue;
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
        peers.add({ i, name, inBase, outBase });
    }

    LeadStatus st;
    st.active = true;
    if (leaderIdx < 0) {
        // the leader isn't here (yet / any more): keep what we have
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

    // the leader's connection to each other person (from what SonobusTW users share)
    std::map<String, float> dAX, dXA;
    for (auto & p : peers) {
        if (p.name == mLeadName) continue;
        dAX[p.name] = getTwDirectedPath(mLeadName, p.name);
        dXA[p.name] = getTwDirectedPath(p.name, mLeadName);
    }

    // cushion: the smallest that lets everyone hear you with the leader (and the leader too, if asked)
    float need = 0.0f;
    for (auto & p : peers) {
        if (p.name == mLeadName) continue;
        if (dAX[p.name] >= 0.0f) need = jmax(need, p.outBase - dAX[p.name]);
    }
    if (getLeaderCoversLeader()) need = jmax(need, dMA);
    st.neededMs = std::ceil(need);
    const float C = jlimit(0.0f, getLeaderMaxCushionMs(), std::ceil(need));
    st.cushionMs = C;

    for (auto & p : peers) {
        const auto & o = mJamPeerOrig[p.name];
        bool initDone = false;
        if (getRemotePeerAutoresizeBufferMode(p.index, initDone) != AutoNetBufferModeOff)
            setRemotePeerAutoresizeBufferMode(p.index, AutoNetBufferModeOff);   // or auto would undo the padding

        float sd = 0.0f, targetBuf = jmax(o.bufferMs, blockMs);
        if (p.name == mLeadName) {
            sd = C - dMA;                                  // 0 = she hears you right with her
            if (sd < -0.5f) st.misses.add({ p.name, -sd, false, true });
        }
        else if (dAX[p.name] < 0.0f) {
            sd = o.sendDelayMs;                            // unknown: leave as it was
            st.misses.add({ p.name, 0.0f, true, false });
        }
        else {
            sd = dAX[p.name] + C - p.outBase;
            if (sd < -0.5f) st.misses.add({ p.name, -sd, false, false });
            // hear them the way the leader does, later by (leader -> you)
            if (dXA[p.name] >= 0.0f) targetBuf += jmax(0.0f, dXA[p.name] + dAM - p.inBase);
        }
        sd = jlimit(0.0f, maxSendDelayLeadMs, sd);
        if (force || std::abs(getRemotePeerSendDelay(p.index) - sd) >= 1.0f)
            setRemotePeerSendDelay(p.index, sd);
        if (force || std::abs(getRemotePeerBufferTime(p.index) - targetBuf) >= changeMs)
            setRemotePeerBufferTime(p.index, targetBuf);
    }

    // you hear yourself (and metronome / file playback) after the leader's delay + cushion
    st.selfMs = dAM + C;
    const float monMs = jmax(0.0f, st.selfMs - 2.0f * blockMs);
    SonoAudio::DelayParams cur;
    getInputMonitorDelayParams(0, cur);
    if (force || !cur.enabled || std::abs(cur.delayTimeMs - monMs) >= 0.5f) {
        SonoAudio::DelayParams nd; nd.enabled = true; nd.delayTimeMs = monMs;
        for (int g = 0; g < getInputGroupCount(); ++g) { auto d = nd; setInputMonitorDelayParams(g, d); }
        { auto d = nd; setMetronomeMonitorDelayParams(d); }
        { auto d = nd; setFilePlaybackMonitorDelayParams(d); }
    }
    mLeadStatus = st;
    if (newPeople && !force) saveJamulusMarker();
    if (summary) summary->clear();
}
