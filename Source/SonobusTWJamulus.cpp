// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW "Jamulus Mode".
//
// In Jamulus everyone's sound goes through one server and comes back, so you
// hear yourself late, by about as much as you hear everyone else. Players
// line up their delayed self with the delayed others, and the band stays together.
//
// SonoBus is peer to peer, so this mode makes every path the same length T
// (measured from someone playing to someone hearing it):
//   you -> you     : your input + Monitor Delay + your output          = T
//   you -> person  : your input + Send Delay + their path from you     = T
//   person -> you  : their path to you (incl. padded jitter buffer) + your output = T
// T is the slowest of those paths (nobody can be made faster), plus a little margin.
// Everything it changes is remembered and put back when it's turned off,
// and also at the next start if the app was quit while it was on.

#include "SonobusPluginProcessor.h"

namespace {
    const float jamMarginMs     = 1.0f;     // a little headroom on top of the slowest path
    const float maxSendDelayMs  = 200.0f;   // same limit as the Send Delay slider
    const char * const jamMarkerKey = "twJamulusSaved";

    var delayToVar (const SonoAudio::DelayParams & d)
    {
        DynamicObject::Ptr o = new DynamicObject();
        o->setProperty("en", d.enabled);
        o->setProperty("ms", d.delayTimeMs);
        return var(o.get());
    }
    SonoAudio::DelayParams varToDelay (const var & v)
    {
        SonoAudio::DelayParams d;
        d.enabled = (bool) v.getProperty("en", false);
        d.delayTimeMs = (float) (double) v.getProperty("ms", 0.0);
        return d;
    }
}

bool SonobusAudioProcessor::startJamulusMode (String & summary)
{
    if (mJamActive) stopJamulusMode();   // pressing again re-measures

    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float blockMs = (float) (1e3 * currSamplesPerBlock / sr);   // your own input / output latency

    // 1) measure every connected person
    struct Path { int index; String name; float in; float out; };   // in = them->you, out = you->them (no Send Delay)
    Array<Path> paths;
    StringArray notReady;
    const int numPeers = getNumberRemotePeers();
    for (int i = 0; i < numPeers; ++i) {
        const String name = getRemotePeerUserName(i);
        if (name.isEmpty() || !getRemotePeerConnected(i)) continue;
        LatencyInfo li;
        if (!getRemotePeerLatencyInfo(i, li) || li.pingMs <= 0.0f || !li.isreal || li.legacy) {
            notReady.add(name);
            continue;
        }
        paths.add({ i, name, li.incomingMs + blockMs, blockMs + li.outgoingMs });
    }

    if (paths.isEmpty()) {
        summary = notReady.isEmpty() ? TRANS("Nobody to play with yet: join a room with other people first.")
                                     : TRANS("Still measuring the connection to everyone. Try again in a few seconds.");
        return false;
    }

    // 2) T = the slowest path, so everything else gets padded up to it
    float T = 2.0f * blockMs;
    for (auto & p : paths) T = jmax(T, p.in, p.out);
    T = std::ceil(T + jamMarginMs);
    mJamTargetMs = T;

    // 3) each person: pad what you hear from them, delay what you send them
    bool anyCapped = false;
    mJamPeerOrig.clear();
    for (auto & p : paths) {
        JamPeerOrig orig;
        bool initDone = false;
        orig.bufferMs    = getRemotePeerBufferTime(p.index);
        orig.autoMode    = (int) getRemotePeerAutoresizeBufferMode(p.index, initDone);
        orig.sendDelayMs = getRemotePeerSendDelay(p.index);
        mJamPeerOrig[p.name] = orig;

        // the measurement counts a buffer of at least one block
        const float curBuf = jmax(orig.bufferMs, blockMs);
        setRemotePeerAutoresizeBufferMode(p.index, AutoNetBufferModeOff);   // or auto would undo the padding
        setRemotePeerBufferTime(p.index, curBuf + (T - p.in));

        float sd = T - p.out;
        if (sd > maxSendDelayMs) { sd = maxSendDelayMs; anyCapped = true; }
        setRemotePeerSendDelay(p.index, jmax(0.0f, sd));
    }

    // 4) you: hear yourself (and your metronome / file playback) after T too
    const float monMs = jmax(0.0f, T - 2.0f * blockMs);
    mJamInputMonOrig.clearQuick();
    for (int g = 0; g < getInputGroupCount(); ++g) {
        SonoAudio::DelayParams d;
        getInputMonitorDelayParams(g, d);
        mJamInputMonOrig.add(d);
        SonoAudio::DelayParams nd; nd.enabled = true; nd.delayTimeMs = monMs;
        setInputMonitorDelayParams(g, nd);
    }
    getMetronomeMonitorDelayParams(mJamMetMonOrig);
    getFilePlaybackMonitorDelayParams(mJamFileMonOrig);
    { SonoAudio::DelayParams nd; nd.enabled = true; nd.delayTimeMs = monMs; setMetronomeMonitorDelayParams(nd); }
    { SonoAudio::DelayParams nd; nd.enabled = true; nd.delayTimeMs = monMs; setFilePlaybackMonitorDelayParams(nd); }

    // you have to hear yourself through the app for this to work
    mJamDryOrig = mState.getRawParameterValue(paramDry)->load();
    bool turnedOnMonitor = false;
    if (mJamDryOrig < 0.01f) {
        if (auto * prm = mState.getParameter(paramDry)) prm->setValueNotifyingHost(prm->convertTo0to1(1.0f));
        turnedOnMonitor = true;
    }

    mJamActive = true;
    saveJamulusMarker();

    summary.clear();
    summary << TRANS("Jamulus Mode: you hear everyone, including yourself, about ") << (int) T << " ms "
            << TRANS("after it's played, and everyone hears you after the same time.");
    if (turnedOnMonitor) summary << " " << TRANS("Monitor was off, so it's been turned on.");
    if (anyCapped) summary << " " << TRANS("Someone's connection is very slow, so they're only partly evened out.");
    if (notReady.size() > 0) summary << " " << TRANS("Not measured yet: ") << notReady.joinIntoString(", ") << ".";
    return true;
}

void SonobusAudioProcessor::stopJamulusMode()
{
    if (!mJamActive) return;

    // people: put back buffer, auto-resize and Send Delay
    const int numPeers = getNumberRemotePeers();
    std::map<String, JamPeerOrig> remaining = mJamPeerOrig;
    for (int i = 0; i < numPeers; ++i) {
        auto f = remaining.find(getRemotePeerUserName(i));
        if (f == remaining.end()) continue;
        setRemotePeerSendDelay(i, f->second.sendDelayMs);
        setRemotePeerBufferTime(i, f->second.bufferMs);
        setRemotePeerAutoresizeBufferMode(i, (AutoNetBufferMode) f->second.autoMode);
        remaining.erase(f);
    }
    // anyone who left meanwhile: fix what SonoBus remembered about them
    for (auto & kv : remaining) {
        auto c = mPeerStateCacheMap.find(kv.first);
        if (c != mPeerStateCacheMap.end()) {
            c->second.netbuf = kv.second.bufferMs;
            c->second.netbufauto = kv.second.autoMode;
            c->second.sendDelayMs = kv.second.sendDelayMs;
        }
    }

    // you: monitor delays and monitor level
    for (int g = 0; g < mJamInputMonOrig.size(); ++g) {
        auto d = mJamInputMonOrig.getReference(g);
        setInputMonitorDelayParams(g, d);
    }
    setMetronomeMonitorDelayParams(mJamMetMonOrig);
    setFilePlaybackMonitorDelayParams(mJamFileMonOrig);
    if (auto * prm = mState.getParameter(paramDry)) prm->setValueNotifyingHost(prm->convertTo0to1(mJamDryOrig));

    mJamPeerOrig.clear();
    mJamInputMonOrig.clearQuick();
    mJamActive = false;
    mJamTargetMs = 0.0f;
    mState.state.removeProperty(jamMarkerKey, nullptr);
}

void SonobusAudioProcessor::saveJamulusMarker()
{
    DynamicObject::Ptr root = new DynamicObject();
    DynamicObject::Ptr peers = new DynamicObject();
    for (auto & kv : mJamPeerOrig) {
        DynamicObject::Ptr o = new DynamicObject();
        o->setProperty("buf", kv.second.bufferMs);
        o->setProperty("auto", kv.second.autoMode);
        o->setProperty("sd", kv.second.sendDelayMs);
        peers->setProperty(Identifier(kv.first.isNotEmpty() ? kv.first : String("_")), var(o.get()));
    }
    root->setProperty("peers", var(peers.get()));
    Array<var> mons;
    for (auto & d : mJamInputMonOrig) mons.add(delayToVar(d));
    root->setProperty("mon", mons);
    root->setProperty("met", delayToVar(mJamMetMonOrig));
    root->setProperty("file", delayToVar(mJamFileMonOrig));
    root->setProperty("dry", mJamDryOrig);
    mState.state.setProperty(jamMarkerKey, JSON::toString(var(root.get()), true), nullptr);
}

void SonobusAudioProcessor::restoreJamulusLeftoversFromState()
{
    if (mJamActive) return;   // only for a mode left on when the app was quit
    const String json = mState.state.getProperty(jamMarkerKey, "").toString();
    if (json.isEmpty()) return;
    mState.state.removeProperty(jamMarkerKey, nullptr);

    var root;
    if (JSON::parse(json, root).failed() || !root.isObject()) return;

    if (auto * mons = root.getProperty("mon", var()).getArray()) {
        for (int g = 0; g < mons->size(); ++g) {
            auto d = varToDelay((*mons)[g]);
            setInputMonitorDelayParams(g, d);
        }
    }
    { auto d = varToDelay(root.getProperty("met", var()));  setMetronomeMonitorDelayParams(d); }
    { auto d = varToDelay(root.getProperty("file", var())); setFilePlaybackMonitorDelayParams(d); }
    if (auto * prm = mState.getParameter(paramDry))
        prm->setValueNotifyingHost(prm->convertTo0to1((float) (double) root.getProperty("dry", 1.0)));

    if (auto * peers = root.getProperty("peers", var()).getDynamicObject()) {
        for (auto & prop : peers->getProperties()) {
            auto c = mPeerStateCacheMap.find(prop.name.toString());
            if (c == mPeerStateCacheMap.end()) continue;
            c->second.netbuf      = (float) (double) prop.value.getProperty("buf", c->second.netbuf);
            c->second.netbufauto  = (int) prop.value.getProperty("auto", c->second.netbufauto);
            c->second.sendDelayMs = (float) (double) prop.value.getProperty("sd", 0.0);
        }
    }
}
