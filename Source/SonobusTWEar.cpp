// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW "Hear in sync" (the ear button next to the jitter buffer reset arrow).
//
// Only what YOU hear changes. Each person's sound normally reaches your ears at a
// different time after they play it. With the ear on, the faster ones wait a bit
// longer in your receive (jitter) buffer, so everyone reaches your ears the same
// number of ms after they play - the slowest person's time (each person waits at
// most getEarMaxPadMs() extra). Re-checked every 2 seconds, also for people who
// join later. Turning it off puts every person's buffer (and Auto setting) back
// to what it was before.

#include "SonobusPluginProcessor.h"

bool SonobusAudioProcessor::startEarSync()
{
    if (mJamActive) stopJamulusMode();   // these modes change the same buffers
    if (mLeadActive) stopLeaderMode();
    if (mEarActive) stopEarSync();
    mEarOrig.clear();
    mEarActive = true;
    mEarStatus = EarStatus();
    applyEarSync(true);
    return true;
}

void SonobusAudioProcessor::stopEarSync()
{
    if (!mEarActive) return;
    mEarActive = false;
    const int n = getNumberRemotePeers();
    for (int i = 0; i < n; ++i) {
        auto f = mEarOrig.find(getRemotePeerUserName(i));
        if (f == mEarOrig.end()) continue;
        setRemotePeerBufferTime(i, f->second.bufferMs);
        setRemotePeerAutoresizeBufferMode(i, (AutoNetBufferMode) f->second.autoMode);
    }
    mEarOrig.clear();
    mEarStatus = EarStatus();
}

void SonobusAudioProcessor::updateEarSync()
{
    if (mEarActive) applyEarSync(false);
}

void SonobusAudioProcessor::applyEarSync (bool force)
{
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float blockMs = (float) (1e3 * currSamplesPerBlock / sr);
    const float changeMs = 2.0f;
    const float maxPad = getEarMaxPadMs();

    struct Peer { int index; String name; float base; float origBuf; };
    Array<Peer> peers;
    const int n = getNumberRemotePeers();
    for (int i = 0; i < n; ++i) {
        const String name = getRemotePeerUserName(i);
        if (name.isEmpty() || !getRemotePeerConnected(i)) continue;
        LatencyInfo li;
        if (!getRemotePeerLatencyInfo(i, li) || li.pingMs <= 0.0f || !li.isreal || li.legacy) continue;
        if (mEarOrig.find(name) == mEarOrig.end()) {
            EarPeerOrig o;
            bool initDone = false;
            o.bufferMs = getRemotePeerBufferTime(i);
            o.autoMode = (int) getRemotePeerAutoresizeBufferMode(i, initDone);
            mEarOrig[name] = o;
        }
        const auto & o = mEarOrig[name];
        const float curBufEff  = jmax(getRemotePeerBufferTime(i), blockMs);
        const float origBufEff = jmax(o.bufferMs, blockMs);
        // from the time they play until you hear them, without our extra wait
        const float base = li.incomingMs - (curBufEff - origBufEff) + blockMs;
        peers.add({ i, name, base, origBufEff });
    }

    EarStatus st;
    st.active = true;
    if (peers.isEmpty()) { mEarStatus = st; return; }

    float slowest = 0.0f;
    for (auto & p : peers) slowest = jmax(slowest, p.base);
    st.targetMs = slowest;

    for (auto & p : peers) {
        bool initDone = false;
        if (getRemotePeerAutoresizeBufferMode(p.index, initDone) != AutoNetBufferModeOff)
            setRemotePeerAutoresizeBufferMode(p.index, AutoNetBufferModeOff);   // or auto would undo the padding
        const float want = slowest - p.base;
        const float pad = jmin(want, maxPad);
        if (want - pad > 1.0f) st.notSynced.add({ p.name, want - pad });
        const float targetBuf = p.origBuf + pad;
        if (force || std::abs(getRemotePeerBufferTime(p.index) - targetBuf) >= changeMs)
            setRemotePeerBufferTime(p.index, targetBuf);
        st.people.add({ p.name, p.base, pad });
    }
    st.count = peers.size();
    mEarStatus = st;
}
