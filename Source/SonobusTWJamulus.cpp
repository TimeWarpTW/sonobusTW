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
// SonobusTW users in Jamulus Mode tell each other the delay they need ("twjam" in the
// peer info) and all use the biggest one, so the whole group shares one T - like one
// Jamulus server. Between two of them only the receiver pads (no Send Delay), so
// nothing is counted twice.
// Everything it changes is remembered and put back when it's turned off,
// and also at the next start if the app was quit while it was on.

#include "SonobusPluginProcessor.h"
#include <vector>
#include <algorithm>

namespace {
    // Shares for a virtual server in the middle: minimise the sum of shares b_i with
    //   b_i + b_j >= P[i][j]   (two people can't hear each other sooner than their real connection)
    //   b_i >= minShare[i]     (nobody hears themselves sooner than their own minimum)
    // Solved through its dual (a small "fractional matching" problem) with the simplex method:
    //   maximise sum q_ij y_ij  with  sum of y over the pairs containing i <= 1,  y >= 0,
    // where q_ij = P[i][j] - minShare[i] - minShare[j]. The answers b_i - minShare[i] are the
    // final prices of those per-person limits.
    std::vector<float> virtualServerShares (const std::vector<float> & minShare, const std::vector<std::vector<float>> & P)
    {
        const int n = (int) minShare.size();
        struct Pair { int i, j; double q; };
        std::vector<Pair> pairs;
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j) {
                const double q = (double) jmax(P[i][j], P[j][i]) - minShare[i] - minShare[j];
                if (q > 1.0e-6) pairs.push_back({ i, j, q });
            }
        std::vector<float> out (minShare);
        const int K = (int) pairs.size();
        if (K == 0 || n == 0) return out;
        const int cols = K + n;                    // pair variables, then one slack per person
        std::vector<std::vector<double>> T (n + 1, std::vector<double>(cols + 1, 0.0));
        std::vector<int> basis (n);
        for (int r = 0; r < n; ++r) { T[r][K + r] = 1.0; T[r][cols] = 1.0; basis[r] = K + r; }
        for (int k = 0; k < K; ++k) { T[pairs[k].i][k] = 1.0; T[pairs[k].j][k] = 1.0; T[n][k] = -pairs[k].q; }
        for (int iter = 0; iter < 1000; ++iter) {
            int c = -1;                            // entering: first column that improves (Bland's rule)
            for (int k = 0; k < cols; ++k) if (T[n][k] < -1.0e-9) { c = k; break; }
            if (c < 0) break;
            int r = -1; double best = 0.0;         // leaving: smallest ratio, ties by smallest basis index
            for (int i = 0; i < n; ++i) {
                if (T[i][c] <= 1.0e-9) continue;
                const double ratio = T[i][cols] / T[i][c];
                if (r < 0 || ratio < best - 1.0e-12 || (std::abs(ratio - best) <= 1.0e-12 && basis[i] < basis[r])) { r = i; best = ratio; }
            }
            if (r < 0) break;                      // can't happen (every y is limited)
            const double pv = T[r][c];
            for (auto & v : T[r]) v /= pv;
            for (int i = 0; i <= n; ++i) {
                if (i == r || std::abs(T[i][c]) < 1.0e-15) continue;
                const double f = T[i][c];
                for (int k = 0; k <= cols; ++k) T[i][k] -= f * T[r][k];
            }
            basis[r] = c;
        }
        for (int i = 0; i < n; ++i) out[i] = minShare[i] + (float) jmax(0.0, T[n][K + i]);
        return out;
    }

    const float jamMarginMs     = 1.0f;     // a little headroom on top of the slowest path
    const float maxSendDelayMs  = 500.0f;   // (the Send Delay slider itself goes to 200 ms)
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
    if (mJamActive) stopJamulusMode();   // pressing again re-measures from scratch

    if (mLeadActive) stopLeaderMode();   // the two modes change the same settings
    if (mEarActive) stopEarSync();
    // remember your own monitor settings, then hear yourself through the app
    saveJamOriginals();

    mJamActive = true;
    mJamMyNeedMs = 0.0f;
    mJamTargetMs = 0.0f;

    String detail;
    applyJamulusMode(true, &detail);
    if (mJamPeerOrig.empty()) {
        // nobody measured yet: put everything back
        stopJamulusMode();
        summary = detail;
        return false;
    }

    bool turnedOnMonitor = false;
    if (mJamDryOrig < 0.01f) {
        if (auto * prm = mState.getParameter(paramDry)) prm->setValueNotifyingHost(prm->convertTo0to1(1.0f));
        turnedOnMonitor = true;
    }
    saveJamulusMarker();

    summary.clear();
    if (mJamVirtual)
        summary << TRANS("Jamulus Mode: a virtual server at the best spot in the middle - everyone hears each other as soon as their real connections allow, ")
                << TRANS("and hears themselves according to how far they are from the middle. You hear yourself after about ") << (int) std::lround(mJamSelfMs) << " ms.";
    else if (mJamHub.isNotEmpty())
        summary << TRANS("Jamulus Mode: ") << (mJamHub == getCurrentUsername() ? TRANS("you are the server (hub)") : mJamHub + TRANS(" is the server (hub)"))
                << TRANS(" - everyone's delay depends on their connection to the server, like in Jamulus. You hear yourself after about ")
                << (int) std::lround(mJamSelfMs) << " ms.";
    else
        summary << TRANS("Jamulus Mode: you hear everyone, including yourself, about ") << (int) mJamTargetMs << " ms "
                << TRANS("after it's played, and everyone hears you after the same time.");
    if (mJamSharedCount > 0)
        summary << " " << TRANS("Shared with ") << mJamSharedCount << (mJamSharedCount == 1 ? TRANS(" other person") : TRANS(" other people"))
                << " " << TRANS("in Jamulus Mode, so you all use the same delay.");
    if (turnedOnMonitor) summary << " " << TRANS("Monitor was off, so it's been turned on.");
    if (detail.isNotEmpty()) summary << " " << detail;
    return true;
}

void SonobusAudioProcessor::updateJamulusMode()
{
    if (mJamActive) applyJamulusMode(false, nullptr);
}

// Works out the shared delay T and applies it. All measurements are taken
// back to each person's ORIGINAL buffer, so our own padding (and other
// people's) never feeds back into T - it can't creep up.
//   - toward someone else in Jamulus Mode: only the receiver pads (we pad what we
//     hear from them; we send to them with no extra delay - they pad for us)
//   - toward anyone else: we pad what we hear AND add Send Delay, as before
void SonobusAudioProcessor::applyJamulusMode (bool force, String * summary)
{
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float blockMs = (float) (1e3 * currSamplesPerBlock / sr);   // your own input / output latency
    const float changeMs = 2.0f;   // ignore smaller wobbles (network jitter), to avoid constant re-tuning

    struct Path { int index; String name; float inBase; float outBase; float jamNeed; };
    Array<Path> paths;
    StringArray notReady;
    bool newPeople = false;

    const int numPeers = getNumberRemotePeers();
    for (int i = 0; i < numPeers; ++i) {
        const String name = getRemotePeerUserName(i);
        if (name.isEmpty() || !getRemotePeerConnected(i)) continue;
        LatencyInfo li;
        if (!getRemotePeerLatencyInfo(i, li) || li.pingMs <= 0.0f || !li.isreal || li.legacy) {
            notReady.add(name);
            continue;
        }
        // first time we see them: remember their settings, to put back later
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
        // the measurement uses the CURRENT buffer (maybe padded by us): take it back to the original
        const float curBufEff  = jmax(getRemotePeerBufferTime(i), blockMs);
        const float origBufEff = jmax(o.bufferMs, blockMs);
        const float inBase  = li.incomingMs - (curBufEff - origBufEff) + blockMs;   // them -> your ears
        const float outBase = blockMs + li.outgoingMs;                               // you -> their ears, no Send Delay
        paths.add({ i, name, inBase, outBase, getRemotePeerJamNeed(i) });
    }

    if (paths.isEmpty()) {
        if (summary) *summary = notReady.isEmpty() ? TRANS("Nobody to play with yet: join a room with other people first.")
                                                   : TRANS("Still measuring the connection to everyone. Try again in a few seconds.");
        return;
    }

    // the delay WE need: our slowest path (paths to Jamulus Mode people don't count - they pad for us)
    float need = 2.0f * blockMs;
    for (auto & p : paths) {
        need = jmax(need, p.inBase);
        if (p.jamNeed <= 0.0f) need = jmax(need, p.outBase);
    }
    need = std::ceil(need + jamMarginMs);
    if (force || mJamMyNeedMs <= 0.0f || std::abs(need - mJamMyNeedMs) >= changeMs) {
        if (need != mJamMyNeedMs) {
            mJamMyNeedMs = need;
            { const ScopedLock tl (mTwIdentityLock); mJamNeedForSend = need; }
            sendRemotePeerInfoUpdate(-1);   // tell the others what we need
        }
    }

    // automatic T = the biggest need of everyone in Jamulus Mode (us included)
    float autoT = mJamMyNeedMs;
    int shared = 0;
    for (auto & p : paths) {
        if (p.jamNeed > 0.0f) { autoT = jmax(autoT, p.jamNeed); ++shared; }
    }
    mJamSharedCount = shared;

    // "delay set by": count the votes of everyone in Jamulus Mode (you included).
    // A non-automatic choice needs at least jamVotesNeeded identical votes;
    // most votes wins, if tied the most recent.
    {
        Array<JamVoteInfo> tally;
        auto withWho = [] (int mode) { return mode == JamSelPerson || mode == JamSelHub; };
        auto addVote = [&tally, &withWho] (const JamSelection & v, const String & voter) {
            if (v.mode == JamSelAuto || v.mode < 0 || v.mode > JamSelVirtual) return;
            if (withWho(v.mode) && v.who.isEmpty()) return;
            if (v.mode == JamSelCustom && v.ms <= 0.0f) return;
            const float ms = v.mode == JamSelCustom ? (float) roundToInt(v.ms) : 0.0f;
            for (auto & t : tally) {
                if (t.mode == v.mode && t.who == (withWho(v.mode) ? v.who : String()) && t.ms == ms) {
                    t.voters.add(voter);
                    t.latest = jmax(t.latest, v.version);
                    return;
                }
            }
            JamVoteInfo t;
            t.mode = v.mode; t.who = withWho(v.mode) ? v.who : String(); t.ms = ms;
            t.voters.add(voter); t.latest = v.version;
            tally.add(t);
        };
        addVote(mJamSel, getCurrentUsername());
        for (auto & p : paths) {
            if (p.jamNeed <= 0.0f) continue;
            JamSelection sel;
            if (getRemotePeerJamSelection(p.index, sel)) addVote(sel, p.name);
        }
        const JamVoteInfo * best = nullptr;
        for (auto & t : tally) {
            if (t.voters.size() < jamVotesNeeded) continue;
            if (best == nullptr || t.voters.size() > best->voters.size()
                || (t.voters.size() == best->voters.size() && t.latest > best->latest)) best = &t;
        }
        JamSelection eff;
        if (best != nullptr) { eff.mode = best->mode; eff.who = best->who; eff.ms = best->ms; eff.version = best->latest; }
        mJamEffSel = eff;
        mJamVotes = tally;
    }

    // ---- server / hub ------------------------------------------------------------
    // Default (no choice has 2 votes): the person in Jamulus Mode who joined the room
    // first is the server (hub), like the person who started a Jamulus server.
    // Everyone works this out the same way from the join times everyone shares.
    mJamSelNote.clear();
    {
        String first = getCurrentUsername();
        double firstMs = mTwJoinMs > 0 ? (double) mTwJoinMs : 1.0e18;
        for (auto & p : paths) {
            if (p.jamNeed <= 0.0f) continue;
            double j = getRemotePeerJoinMs(p.index);
            if (j <= 0.0) j = 1.0e18;   // unknown (older SonobusTW): last
            if (j < firstMs || (j == firstMs && p.name < first)) { firstMs = j; first = p.name; }
        }
        mJamDefaultHub = first;
    }
    auto inJamulusMode = [&] (const String & who) {
        if (who == getCurrentUsername()) return true;
        for (auto & p : paths) if (p.name == who && p.jamNeed > 0.0f) return true;
        return false;
    };
    // TW112: the server can also be someone who isn't in Jamulus Mode (e.g. on regular SonoBus):
    // a server hears themselves right away, which is what their app does anyway, and our
    // apps pad toward them using our own measured connection to them.
    auto inRoom = [&] (const String & who) {
        if (inJamulusMode(who)) return true;
        for (auto & p : paths) if (p.name == who && !isRemotePeerVisitor(p.index)) return true;
        return false;
    };
    String hub;
    if (mJamEffSel.mode == JamSelAuto) hub = mJamDefaultHub;
    else if (mJamEffSel.mode == JamSelHub) {
        if (inRoom(mJamEffSel.who)) hub = mJamEffSel.who;
        else {
            hub = mJamDefaultHub;
            mJamSelNote = mJamEffSel.who + TRANS(" isn't in the room any more - ") + mJamDefaultHub + TRANS(" is the server for now.");
        }
    }
    mJamHub = hub;
    const bool virtualMode = mJamEffSel.mode == JamSelVirtual;   // a virtual server at the best spot in the middle
    mJamVirtual = virtualMode;
    const bool hubMode = hub.isNotEmpty();

    float T = autoT;
    if (mJamEffSel.mode == JamSelPerson) {
        if (mJamEffSel.who == getCurrentUsername()) {
            T = mJamMyNeedMs;
        } else {
            bool found = false;
            for (auto & p : paths) {
                if (p.name == mJamEffSel.who && p.jamNeed > 0.0f) { T = p.jamNeed; found = true; break; }
            }
            if (!found) mJamSelNote = mJamEffSel.who + TRANS(" isn't in Jamulus Mode any more - using automatic for now.");
        }
    }
    else if (mJamEffSel.mode == JamSelCustom && mJamEffSel.ms > 0.0f) {
        T = mJamEffSel.ms;
    }
    T = jmax(T, std::ceil(2.0f * blockMs + jamMarginMs));   // can't be quicker than your own input + output
    mJamTargetMs = T;

    // ---- shares (volunteering) ------------------------------------------------
    const String myName = getCurrentUsername();
    const float selfMin = std::ceil(2.0f * blockMs + jamMarginMs);

    // our connection to each person (what we publish): to someone in Jamulus Mode only
    // the way IN counts (they report the other way), to anyone else both ways
    {
        DynamicObject::Ptr mine = new DynamicObject();
        bool changed = std::abs(mJamMySelfMin - selfMin) >= 0.5f;
        for (auto & p : paths) {
            const float d = std::round((p.jamNeed > 0.0f ? p.inBase : jmax(p.inBase, p.outBase)) * 10.0f) / 10.0f;
            mine->setProperty(Identifier(p.name), d);
            const float old = (float) (double) mJamMyPaths.getProperty(Identifier(p.name), -100.0);
            if (std::abs(old - d) >= 1.0f) changed = true;
        }
        if (auto * oldObj = mJamMyPaths.getDynamicObject()) {
            if (oldObj->getProperties().size() != paths.size()) changed = true;
        } else changed = true;
        if (changed) {
            { const ScopedLock tl (mTwIdentityLock); mJamMyPaths = var(mine.get()); mJamMySelfMin = selfMin; }
            sendRemotePeerInfoUpdate(-1);
        }
    }

    // everyone in the room, with what they shared (index 0 = you)
    struct Person { String name; bool jam; float volMs; float selfMin; var paths; };
    Array<Person> people;
    people.add({ myName, true, mJamVolunteerMs, selfMin, mJamMyPaths });
    for (auto & p : paths) {
        Person q { p.name, p.jamNeed > 0.0f, 0.0f, 0.0f, var() };
        if (q.jam) {
            float vol = 0.0f, sm = 0.0f; var pp;
            if (getRemotePeerJamVolunteerInfo(p.index, pp, sm, vol)) { q.volMs = vol; q.selfMin = sm; q.paths = pp; }
        }
        people.add(q);
    }
    // connection between two people (ms), from whatever either of them reported; < 0 = unknown
    auto pathBetween = [&people] (int a, int b) {
        auto look = [] (const var & from, const String & to) { return (float) (double) from.getProperty(Identifier(to), -1.0); };
        float d = -1.0f;
        if (people.getReference(a).jam) d = jmax(d, look(people.getReference(a).paths, people.getReference(b).name));
        if (people.getReference(b).jam) d = jmax(d, look(people.getReference(b).paths, people.getReference(a).name));
        return d;
    };
    // ---- shares -----------------------------------------------------------------
    // Everyone has a "share" of the delay: you hear someone after your share + theirs,
    // yourself after twice yours. The starting (base) share is
    //   everyone equal: half the shared delay T
    //   server (hub):   your connection to the server (the server's own base share is 0)
    int h = -1;
    if (hubMode)
        for (int i = 0; i < people.size(); ++i) if (people.getReference(i).name == hub) { h = i; break; }
    if (hubMode && h < 0) h = 0;
    Array<float> base;
    if (virtualMode) {
        // Virtual server: each person's share is their "distance" to an imaginary server
        // placed at the best spot in the middle - the smallest total, while no two people
        // get closer than their real connection and nobody below their own minimum.
        // Worked out in name order, so everyone in the room gets the same answer.
        Array<int> order;
        for (int i = 0; i < people.size(); ++i) order.add(i);
        std::sort(order.begin(), order.end(), [&people] (int a, int b) { return people.getReference(a).name < people.getReference(b).name; });
        const int n = order.size();
        std::vector<float> minShare (n);
        std::vector<std::vector<float>> P (n, std::vector<float>(n, 0.0f));
        for (int a = 0; a < n; ++a) {
            minShare[a] = people.getReference(order[a]).selfMin * 0.5f;
            for (int b = 0; b < n; ++b) if (a != b) P[a][b] = jmax(0.0f, pathBetween(order[a], order[b]));
        }
        const auto sh = virtualServerShares(minShare, P);
        base.resize(people.size());
        for (int a = 0; a < n; ++a) base.set(order[a], sh[a]);
    }
    else for (int i = 0; i < people.size(); ++i) {
        if (!hubMode) base.add(T * 0.5f);
        else {
            const float d = i == h ? 0.0f : pathBetween(i, h);
            base.add(d >= 0.0f ? d : T * 0.5f);   // unknown: half the shared delay
        }
    }
    // Volunteering: a volunteer's share grows by their amount X, everyone else's shrinks by R.
    // With a server, only the server's volunteering counts (everyone else is held in place by
    // their own connection to the server, so nobody else's extra delay could help anyone).
    // Nobody else in Jamulus Mode: their regular SonoBus doesn't use the smaller shares, so
    // volunteering would only make you hear yourself later - it's off (and ignored) then.
    mJamCanVolunteer = (!hubMode || h == 0) && shared > 0;
    if (hubMode)
        for (int i = 0; i < people.size(); ++i) if (i != h) people.getReference(i).volMs = 0.0f;
    if (shared == 0) people.getReference(0).volMs = 0.0f;

    // R = how much the non-volunteers' share can shrink. Limits:
    //   two non-volunteers can't get below their real connection:  R <= (b_i + b_j - P_ij) / 2
    //   nobody can hear themselves sooner than their own minimum:   R <= b_i - selfMin_i / 2
    //   a volunteer can't get below their real connection to a non-volunteer: R <= X_v + b_v + b_j - P_vj
    //   and not more than the smallest volunteer amount.
    // asVolunteer: index of a person to treat as volunteering asVolMs instead (-1 = as they are)
    auto computeR = [&] (int asVolunteer, float asVolMs, float * capOut, float * slackOut) {
        auto volOf = [&] (int i) { return i == asVolunteer ? asVolMs : people.getReference(i).volMs; };
        auto P = [&] (int i, int j) { return jmax(0.0f, pathBetween(i, j)); };   // unknown counts as 0
        float cap = 1.0e9f; bool anyVol = false; float minVol = 1.0e9f;
        for (int i = 0; i < people.size(); ++i) {
            if (volOf(i) > 0.0f) { anyVol = true; minVol = jmin(minVol, volOf(i)); continue; }
            cap = jmin(cap, base[i] - people.getReference(i).selfMin * 0.5f);
            for (int j = i + 1; j < people.size(); ++j)
                if (volOf(j) <= 0.0f) cap = jmin(cap, (base[i] + base[j] - P(i, j)) * 0.5f);
        }
        float R = anyVol ? jmin(cap, minVol) : 0.0f;
        for (int v = 0; v < people.size(); ++v) {
            if (volOf(v) <= 0.0f) continue;
            float slack = 1.0e9f;
            for (int j = 0; j < people.size(); ++j)
                if (j != v && volOf(j) <= 0.0f) slack = jmin(slack, base[v] + base[j] - P(v, j));
            R = jmin(R, volOf(v) + slack);
            if (v != asVolunteer) cap = jmin(cap, volOf(v), volOf(v) + slack);
            else if (slackOut) *slackOut = slack;
        }
        if (capOut) *capOut = jmax(0.0f, cap);
        return jmax(0.0f, R);
    };
    const float R = computeR(-1, 0.0f, nullptr, nullptr);
    mJamR = R;
    mJamMyBase = base[0];
    {   // for the slider preview: what R could reach if WE volunteered
        float cap = 0.0f, slack = 1.0e9f;
        if (mJamCanVolunteer) computeR(0, 1.0e6f, &cap, &slack);
        mJamVolCap = cap; mJamVolSlack = slack;
    }
    std::map<String, float> shareByName;
    for (int i = 0; i < people.size(); ++i) {
        const auto & q = people.getReference(i);
        shareByName[q.name] = q.volMs > 0.0f ? base[i] + q.volMs : base[i] - R;
    }
    const float myShare = shareByName[myName];

    const float prevSelf = mJamSelfMs;
    // you hear yourself after 2 x your share - or, if your own connection is slower than T
    // (you're left behind), after your own delay, so you stay in time with what you hear
    mJamSelfMs = jmax(2.0f * myShare, (!hubMode && !virtualMode && mJamMyNeedMs > T) ? mJamMyNeedMs : 0.0f, selfMin);
    if (hubMode || virtualMode) mJamTargetMs = mJamSelfMs;   // there's no single shared delay with a server
    const bool tChanged = std::abs(mJamSelfMs - prevSelf) >= 0.5f || std::abs(mJamR - mJamRPrev) >= 0.5f
                          || hub != mJamHubPrev || virtualMode != mJamVirtualPrev;
    mJamRPrev = mJamR;
    mJamHubPrev = hub;
    mJamVirtualPrev = virtualMode;

    // "Show player latencies": you first, then everyone else
    Array<JamLatencyRow> rows;
    {
        JamLatencyRow me;
        me.name = myName; me.isMe = true; me.inJam = true; me.isHub = hubMode && hub == myName;
        me.youHearMs = mJamSelfMs;
        if (hubMode || virtualMode) {
            me.serverMs = myShare;
            if (hubMode && !me.isHub) me.serverEstimated = pathBetween(0, h) < 0.0f;
            if (hubMode && me.isHub) me.serverMs = 0.0f;
        }
        rows.add(me);
    }
    bool anyCapped = false;
    for (auto & p : paths) {
        const auto & o = mJamPeerOrig[p.name];
        bool initDone = false;
        if (getRemotePeerAutoresizeBufferMode(p.index, initDone) != AutoNetBufferModeOff)
            setRemotePeerAutoresizeBufferMode(p.index, AutoNetBufferModeOff);   // or auto would undo the padding

        // what you hear from them: padded up to your share + their share
        const float pairT = myShare + shareByName[p.name];
        const float targetBuf = jmax(o.bufferMs, blockMs) + jmax(0.0f, pairT - p.inBase);
        if (force || tChanged || std::abs(getRemotePeerBufferTime(p.index) - targetBuf) >= changeMs)
            setRemotePeerBufferTime(p.index, targetBuf);

        // what they hear from you: no extra delay if they're in Jamulus Mode (they pad), else Send Delay
        float sd = 0.0f;
        if (p.jamNeed <= 0.0f) {
            sd = pairT - p.outBase;
            if (sd > maxSendDelayMs) { sd = maxSendDelayMs; anyCapped = true; }
            sd = jmax(0.0f, sd);
        }
        if (force || tChanged || std::abs(getRemotePeerSendDelay(p.index) - sd) >= 1.0f)
            setRemotePeerSendDelay(p.index, sd);

        {
            int pi = -1;
            for (int i = 1; i < people.size(); ++i) if (people.getReference(i).name == p.name) { pi = i; break; }
            JamLatencyRow r;
            r.name = p.name;
            r.inJam = p.jamNeed > 0.0f;
            r.isHub = hubMode && hub == p.name;
            r.themToYouMs = p.inBase;
            r.youToThemMs = p.outBase;
            // someone in Jamulus Mode pads their buffer for you, and your measured "out" includes that
            // padding: use what they report (their way in from you, padding taken out) instead
            if (r.inJam && pi >= 0) {
                const float rep = (float) (double) people.getReference(pi).paths.getProperty(Identifier(myName), -1.0);
                if (rep >= 0.0f) r.youToThemMs = rep;
            }
            r.sendDelayMs = getRemotePeerSendDelay(p.index);
            r.padMs = jmax(0.0f, getRemotePeerBufferTime(p.index) - jmax(o.bufferMs, blockMs));
            r.youHearMs = p.inBase + r.padMs;
            // someone in Jamulus Mode pads on their side up to the pair's delay
            r.hearYouMs = r.inJam ? jmax(r.youToThemMs, pairT) : p.outBase + r.sendDelayMs;
            if (pi >= 0 && (hubMode || virtualMode)) {
                r.serverMs = r.isHub ? 0.0f : shareByName[p.name];
                if (hubMode && !r.isHub) r.serverEstimated = pathBetween(pi, h) < 0.0f;
                if (virtualMode)
                    for (int j = 0; j < people.size(); ++j)
                        if (j != pi && pathBetween(pi, j) < 0.0f) { r.serverEstimated = true; break; }
            }
            rows.add(r);
        }
    }
    mJamLatencies = rows;

    // you hear yourself (and your metronome / file playback) after T too - or, if
    // your own connection is slower than T (you're the one left behind), after your
    // own delay, so you stay in time with what you hear
    const float monMs = jmax(0.0f, mJamSelfMs - 2.0f * blockMs);
    SonoAudio::DelayParams cur;
    getInputMonitorDelayParams(0, cur);
    if (force || !cur.enabled || std::abs(cur.delayTimeMs - monMs) >= 0.5f) {
        SonoAudio::DelayParams nd; nd.enabled = true; nd.delayTimeMs = monMs;
        for (int g = 0; g < getInputGroupCount(); ++g) { auto d = nd; setInputMonitorDelayParams(g, d); }
        { auto d = nd; setMetronomeMonitorDelayParams(d); }
        { auto d = nd; setFilePlaybackMonitorDelayParams(d); }
    }

    if (newPeople && !force) saveJamulusMarker();

    if (summary) {
        summary->clear();
        if (anyCapped) *summary << TRANS("Someone's connection is very slow, so they're only partly evened out.") << " ";
        if (notReady.size() > 0) *summary << TRANS("Not measured yet: ") << notReady.joinIntoString(", ") << ".";
    }
}

void SonobusAudioProcessor::saveJamOriginals()
{
    mJamPeerOrig.clear();   // people are remembered the first time they're adjusted
    mJamInputMonOrig.clearQuick();
    for (int g = 0; g < getInputGroupCount(); ++g) {
        SonoAudio::DelayParams d;
        getInputMonitorDelayParams(g, d);
        mJamInputMonOrig.add(d);
    }
    getMetronomeMonitorDelayParams(mJamMetMonOrig);
    getFilePlaybackMonitorDelayParams(mJamFileMonOrig);
    mJamDryOrig = mState.getRawParameterValue(paramDry)->load();
}

void SonobusAudioProcessor::restoreJamOriginals()
{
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
    mState.state.removeProperty(jamMarkerKey, nullptr);
}

void SonobusAudioProcessor::stopJamulusMode()
{
    if (!mJamActive) return;

    restoreJamOriginals();
    mJamActive = false;
    mJamTargetMs = 0.0f;
    mJamMyNeedMs = 0.0f;
    mJamSharedCount = 0;
    mJamSelNote.clear();
    mJamEffSel = JamSelection();
    mJamLatencies.clear();
    mJamHub.clear(); mJamHubPrev.clear(); mJamDefaultHub.clear(); mJamVirtual = mJamVirtualPrev = false;
    mJamVotes.clearQuick();
    mJamSelfMs = 0.0f; mJamR = 0.0f; mJamRPrev = 0.0f; mJamVolCap = 0.0f; mJamVolSlack = 0.0f; mJamMyBase = 0.0f; mJamCanVolunteer = false;
    { const ScopedLock tl (mTwIdentityLock); mJamNeedForSend = 0.0f; mJamSel = JamSelection();
      mJamVolunteerMs = 0.0f; mJamMyPaths = var(); mJamMySelfMin = 0.0f; }   // turning it off also stops taking extra delay
    sendRemotePeerInfoUpdate(-1);   // tell the others we're out of Jamulus Mode
    mState.state.removeProperty(jamMarkerKey, nullptr);
}

void SonobusAudioProcessor::setJamulusSelection (int mode, const String & who, float ms)
{
    {
        const ScopedLock tl (mTwIdentityLock);
        JamSelection sel;
        sel.mode = jlimit(0, (int) JamSelVirtual, mode);
        sel.who = who;
        sel.ms = ms;
        // newest wins: a time stamp, and always newer than what we had
        sel.version = jmax(Time::currentTimeMillis(), mJamSel.version + 1);
        mJamSel = sel;
    }
    mJamSelNote.clear();
    sendRemotePeerInfoUpdate(-1);              // tell the others
    if (mJamActive) applyJamulusMode(false, nullptr);
}

Array<SonobusAudioProcessor::JamCandidate> SonobusAudioProcessor::getJamulusCandidates() const
{
    Array<JamCandidate> list;
    if (!mJamActive) return list;
    list.add({ getCurrentUsername(), mJamMyNeedMs, true });
    const int n = getNumberRemotePeers();
    for (int i = 0; i < n; ++i) {
        const float need = getRemotePeerJamNeed(i);
        if (need > 0.0f) list.add({ getRemotePeerUserName(i), need, false });
    }
    return list;
}

Array<SonobusAudioProcessor::JamCandidate> SonobusAudioProcessor::getJamulusHubCandidates() const
{
    auto list = getJamulusCandidates();
    if (!mJamActive) return list;
    const int n = getNumberRemotePeers();
    for (int i = 0; i < n; ++i) {
        const String name = getRemotePeerUserName(i);
        if (name.isEmpty() || !getRemotePeerConnected(i) || isRemotePeerVisitor(i) || getRemotePeerJamNeed(i) > 0.0f) continue;
        JamCandidate c; c.name = name; c.inJam = false; c.regular = !isRemotePeerTw(i);
        list.add(c);
    }
    return list;
}

void SonobusAudioProcessor::setJamulusVolunteerMs (float extraMs)
{
    { const ScopedLock tl (mTwIdentityLock); mJamVolunteerMs = jlimit(0.0f, 500.0f, std::round(extraMs)); }
    sendRemotePeerInfoUpdate(-1);              // tell the others
    if (mJamActive) applyJamulusMode(false, nullptr);
}

SonobusAudioProcessor::JamVolunteerPreview SonobusAudioProcessor::previewJamulusVolunteer (float X) const
{
    JamVolunteerPreview pv;
    if (!mJamActive || mJamTargetMs <= 0.0f || !mJamCanVolunteer) return pv;
    // R if we volunteer X: at most the cap the others allow, at most X, and we can't get
    // below our own real connection to the non-volunteers (X + slack)
    const float R = jmax(0.0f, jmin(mJamVolCap, X, X + mJamVolSlack));
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float selfMin = std::ceil(2.0f * (float) (1e3 * currSamplesPerBlock / sr) + 1.0f);
    pv.valid = true;
    pv.hubMode = mJamHub.isNotEmpty() || mJamVirtual;
    pv.T = mJamTargetMs;
    pv.maxUsefulMs  = std::ceil(jmax(0.0f, mJamVolCap + jmax(0.0f, -mJamVolSlack)));
    pv.selfMs       = jmax(2.0f * (mJamMyBase + X), selfMin);
    pv.selfNowMs    = jmax(2.0f * mJamMyBase, selfMin);
    pv.othersLessMs = 2.0f * R;              // everyone else: 2 x their share shrinks by R
    pv.crossMoreMs  = X - R;                 // you and them: your share +X, theirs -R
    pv.othersMs = mJamTargetMs - 2.0f * R;   // (everyone equal) 2 x (T/2 - R)
    pv.crossMs  = mJamTargetMs + X - R;      // (everyone equal) (T/2 + X) + (T/2 - R)
    return pv;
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
    if (mJamActive || mLeadActive) return;   // only for a mode left on when the app was quit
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
