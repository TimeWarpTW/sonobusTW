// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2020 Jesse Chappell



#pragma once

#include "JuceHeader.h"

#include "aoo/aoo.hpp"
#include "aoo/aoo_net.hpp"

#include <map>
#include <set>
#include <atomic>
#include <string>

#include "MVerb.h"

#include "EffectParams.h"
#include "ChannelGroup.h"
#include "TwGraphicEq.h"

#include "zitaRev.h"

#include "SoundboardChannelProcessor.h"

typedef MVerb<float> MVerbFloat;

namespace SonoAudio {
class Metronome;
}


#define MAX_PEERS 32
#define MAX_CHANGROUPS 64
#define DEFAULT_SERVER_PORT 10998
#define DEFAULT_SERVER_HOST "aoo.sonobus.net"


struct AooServerConnectionInfo
{
    AooServerConnectionInfo() {}
    
    ValueTree getValueTree() const;
    void setFromValueTree(const ValueTree & val);
    
    String userName;
    String userPassword;
    String groupName;
    String groupPassword;
    bool   groupIsPublic = false;
    String serverHost;
    int    serverPort;
    
    int64 timestamp; // milliseconds since 1970
};

struct AooPublicGroupInfo
{
    AooPublicGroupInfo() {}

    String groupName;
    int    activeCount = 0;

    int64 timestamp = 0; // milliseconds since 1970
};


struct SBChatEvent
{
    enum EventType {
        SelfType=0,
        UserType,
        SystemType
    };

    SBChatEvent() {};
    SBChatEvent(EventType type_, const String & group_,  const String & from_, const String &targets_, const String & tags_, const String & mesg_) :
    type(type_), group(group_), from(from_), targets(targets_), tags(tags_), message(mesg_)
    {}

    EventType type = UserType;
    String group;
    String from;
    String targets;
    String tags;
    String message;
};

// chat message storage, thread-safe
typedef Array<SBChatEvent, CriticalSection> SBChatEventList;



inline bool operator==(const AooServerConnectionInfo& lhs, const AooServerConnectionInfo& rhs) {
    // compare all except timestamp
     return (lhs.userName == rhs.userName
             && lhs.userPassword == rhs.userPassword
             && lhs.groupName == rhs.groupName
             && lhs.groupPassword == rhs.groupPassword
             && lhs.serverHost == rhs.serverHost
             && lhs.serverPort == rhs.serverPort
             );
}

inline bool operator!=(const AooServerConnectionInfo& lhs, const AooServerConnectionInfo& rhs){ return !(lhs == rhs); }

inline bool operator<(const AooServerConnectionInfo& lhs, const AooServerConnectionInfo& rhs)
{
    // default sorting most recent first
    return (lhs.timestamp > rhs.timestamp); 
}


//==============================================================================
/**
*/
class SonobusAudioProcessor  : public AudioProcessor, public AudioProcessorValueTreeState::Listener, public ChangeListener
{
public:
    //==============================================================================
    SonobusAudioProcessor();
    ~SonobusAudioProcessor();

    enum AutoNetBufferMode {
        AutoNetBufferModeOff = 0,
        AutoNetBufferModeAutoIncreaseOnly,
        AutoNetBufferModeAutoFull,        
        AutoNetBufferModeInitAuto
    };
    
    enum AudioCodecFormatCodec { CodecPCM = 0, CodecOpus };

    enum ReverbModel {
        ReverbModelFreeverb = 0,
        ReverbModelMVerb,
        ReverbModelZita
    };
    
    // treated as bitmask options
    enum RecordFileOptions {
        RecordDefaultOptions = 0,
        RecordMix = 1,
        RecordSelf = 2,
        RecordMixMinusSelf = 4,
        RecordIndividualUsers = 8
    };
    
    enum RecordFileFormat {
        FileFormatDefault = 0,
        FileFormatAuto,
        FileFormatFLAC,
        FileFormatWAV,
        FileFormatOGG
    };

    enum PeerDisplayMode {
        PeerDisplayModeFull = 0,
        PeerDisplayModeMinimal
    };

    struct AudioCodecFormatInfo {
        AudioCodecFormatInfo() {}
        AudioCodecFormatInfo(int bitdepth_) : codec(CodecPCM), bitdepth(bitdepth_), min_preferred_blocksize(16)  { computeName(); }
        AudioCodecFormatInfo(int bitrate_, int complexity_, int signaltype, int minblocksize=120) :  codec(CodecOpus), bitrate(bitrate_), complexity(complexity_), signal_type(signaltype), min_preferred_blocksize(minblocksize) { computeName(); }
        void computeName();
        
        String name;
        AudioCodecFormatCodec codec;
        // PCM options
        int bitdepth = 2; // bytes
        // opus options
        int bitrate = 0;
        int complexity = 0;
        int signal_type = 0;
        int min_preferred_blocksize = 120;
    };

    struct LatInfo {
        String sourceName;
        String destName;
        float latencyMs = 0.0f; // one way latency from source->dest in ms
    };
    
    int32 getCurrSamplesPerBlock() const { return currSamplesPerBlock; }
    
    void changeListenerCallback (ChangeBroadcaster* source) override;

    static BusesProperties getDefaultLayout();

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (AudioBuffer<float>&, MidiBuffer&) override;

    //==============================================================================
    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const String getProgramName (int index) override;
    void changeProgramName (int index, const String& newName) override;

    //bool canAddBus    (bool isInput) const override   { return (! isInput && getBusCount (false) < 10); }
    //bool canRemoveBus (bool isInput) const override   { return (! isInput && getBusCount (false) > 1); }
    
    //==============================================================================
    void getStateInformation (MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;


    void parameterChanged (const String &parameterID, float newValue) override;


    void getStateInformationWithOptions(MemoryBlock& destData, bool includecache=true, bool includeInputGroups = true, bool xmlformat=false);
    void setStateInformationWithOptions (const void* data, int sizeInBytes, bool includecache=true, bool includeInputGroups = true, bool xmlformat=false);

    bool saveCurrentAsDefaultPluginSettings();
    void resetDefaultPluginSettings();
    bool loadDefaultPluginSettings();
    
    AudioProcessorValueTreeState& getValueTreeState();

    static String paramInGain;
    static String paramInMonitorMonoPan;
    static String paramInMonitorPan1;
    static String paramInMonitorPan2;
    static String paramDry;
    static String paramWet;
    static String paramSendChannels;
    static String paramBufferTime;
    static String paramDefaultAutoNetbuf;
    static String paramDefaultNetbufMs;
    static String paramDefaultSendQual;
    static String paramMainSendMute;
    static String paramMainRecvMute;
    static String paramMetEnabled;
    static String paramMetGain;
    static String paramMetTempo;
    static String paramSendMetAudio;
    static String paramSendFileAudio;
    static String paramSendSoundboardAudio;
    static String paramHearLatencyTest;
    static String paramMetIsRecorded;
    static String paramMainReverbEnabled;
    static String paramMainReverbLevel;
    static String paramMainReverbSize;
    static String paramMainReverbDamping;
    static String paramMainReverbPreDelay;
    static String paramMainReverbModel;
    static String paramDynamicResampling;
    static String paramMainInMute;
    static String paramMainMonitorSolo;
    static String paramAutoReconnectLast;
    static String paramDefaultPeerLevel;
    static String paramSyncMetToHost;
    static String paramSyncMetToFilePlayback;
    static String paramInputReverbLevel;
    static String paramInputReverbSize;
    static String paramInputReverbDamping;
    static String paramInputReverbPreDelay;

    struct EndpointState;
    struct RemoteSink;
    struct RemoteSource;
    struct RemotePeer;

    int32_t handleSourceEvents(const aoo_event ** events, int32_t n, int32_t sourceId);
    int32_t handleSinkEvents(const aoo_event ** events, int32_t n, int32_t sinkId);
    int32_t handleServerEvents(const aoo_event ** events, int32_t n);
    int32_t handleClientEvents(const aoo_event ** events, int32_t n);

    // server stuff
    void startAooServer();
    void stopAooServer();
    
    // client stuff
    
    // if value is 0, the system will choose any available UDP port (default)
    void setUseSpecificUdpPort(int port);
    int getUseSpecificUdpPort() const { return mUseSpecificUdpPort; }
    
    bool connectToServer(const String & host, int port, const String & username, const String & passwd="");
    bool isConnectedToServer() const;
    bool disconnectFromServer();
    double getElapsedConnectedTime() const { return mSessionConnectionStamp > 0 ? (Time::getMillisecondCounterHiRes() - mSessionConnectionStamp) * 1e-3 : 0.0; }

    void setAutoconnectToGroupPeers(bool flag);
    bool getAutoconnectToGroupPeers() const { return mAutoconnectGroupPeers; }

    bool joinServerGroup(const String & group, const String & groupsecret = "", bool isPublic=false);
    bool leaveServerGroup(const String & group);
    String getCurrentJoinedGroup() const ;
    bool setWatchPublicGroups(bool flag);
    bool getWatchPublicGroups() const { return mWatchPublicGroups; }

    int getPublicGroupInfos(Array<AooPublicGroupInfo> & retarray);

    void addRecentServerConnectionInfo(const AooServerConnectionInfo & cinfo);
    void removeRecentServerConnectionInfo(int index);
    int getRecentServerConnectionInfos(Array<AooServerConnectionInfo> & retarray);
    void clearRecentServerConnectionInfos();

    bool setCurrentUsername(const String & name);
    String getCurrentUsername() const { return mCurrentUsername; }

    // SonobusTW: name used by the "Who's here?" peek connection (saved with the app's settings)
    void setPeekName(const String & name) { mState.state.setProperty("twPeekName", name.trim(), nullptr); }
    String getPeekName() const { return mState.state.getProperty("twPeekName", "").toString(); }
    // check who's in every public room automatically (when the app opens and on the PUBLIC GROUPS tab)
    void setAutoCheckRooms(bool yes) { mState.state.setProperty("twAutoCheckRooms", yes, nullptr); }
    bool getAutoCheckRooms() const { return (bool) mState.state.getProperty("twAutoCheckRooms", false); }
    void setStartupCheckRooms(bool yes) { mState.state.setProperty("twStartupCheckRooms", yes, nullptr); }
    // Connect screen, Public Groups: how much of the space the rooms list gets (rest: Who's here), side by side / stacked; < 0 = default
    void setConnectSplit (bool stacked, float ratio) { mState.state.setProperty(stacked ? "twSplitV" : "twSplitH", ratio, nullptr); }
    float getConnectSplit (bool stacked) const { return (float) mState.state.getProperty(stacked ? "twSplitV" : "twSplitH", -1.0f); }
    bool getStartupCheckRooms() const { return (bool) mState.state.getProperty("twStartupCheckRooms", true); }   // also when the app opens
    // SonobusTW: your own country (2-letter code, "" = none) and instrument id ("" = none)
    void setTwCountry(const String & code) { mState.state.setProperty("twCountry", code.trim().toUpperCase(), nullptr); updateTwIdentityCache(); }
    String getTwCountry() const { return mState.state.getProperty("twCountry", "").toString(); }
    void setTwInstrument(const String & id) { mState.state.setProperty("twInstrument", id.trim(), nullptr); updateTwIdentityCache(); }
    String getTwInstrument() const { return mState.state.getProperty("twInstrument", "").toString(); }
    // SonobusTW: optional 2nd instrument ("" = none)
    void setTwInstrument2(const String & id) { mState.state.setProperty("twInstrument2", id.trim(), nullptr); updateTwIdentityCache(); }
    String getTwInstrument2() const { return mState.state.getProperty("twInstrument2", "").toString(); }
    // both together as "first,second" (see Instruments::combine)
    String getTwInstruments() const;
    // send your (changed) country / instrument to everyone you're connected to
    void sendTwIdentityToAll() { sendRemotePeerInfoUpdate(-1); }
    // SonobusTW "Jamulus Mode": everything you hear (everyone else AND yourself) arrives
    // the same time T after it was played, and you reach everyone after T too.
    // Start returns false (with a reason in summary) if there's nobody to measure yet.
    // Stop puts all your previous settings back.
    bool startJamulusMode (String & summary);
    void stopJamulusMode();
    bool isJamulusModeActive() const { return mJamActive; }
    float getJamulusModeTargetMs() const { return mJamTargetMs; }
    int getJamulusModePeerCount() const { return (int) mJamPeerOrig.size(); }
    // keep it right while on: re-measures, agrees one shared delay with other SonobusTW users
    // in Jamulus Mode, and adjusts only what changed. Call every couple of seconds.
    void updateJamulusMode();
    int getJamulusModeSharedCount() const { return mJamSharedCount; }   // others in Jamulus Mode
    // >0 if that person is in Jamulus Mode (SonobusTW), = the delay they need
    float getRemotePeerJamNeed(int index) const;

    // Who sets the shared delay T: automatic (slowest connection), a person's need,
    // or a custom number. Each SonobusTW user in Jamulus Mode has a VOTE; a choice other
    // than automatic is used only while at least 2 of them vote for exactly the same thing
    // (most votes wins; if tied, the most recent).
    // JamSelAuto = no vote (the default: the person who joined the room first is the server/hub)
    // JamSelHub = vote for a person as the server/hub, JamSelEqual = vote for everyone equal (slowest connection)
    // JamSelVirtual = vote for a virtual server at the best spot in the middle
    enum JamSelMode { JamSelAuto = 0, JamSelPerson = 1, JamSelCustom = 2, JamSelHub = 3, JamSelEqual = 4, JamSelVirtual = 5 };
    struct JamSelection { int mode = JamSelAuto; String who; float ms = 0.0f; int64 version = 0; };
    void setJamulusSelection (int mode, const String & who, float ms);   // your vote
    JamSelection getJamulusSelection() const { return mJamSel; }           // your vote
    JamSelection getJamulusEffectiveSelection() const { return mJamEffSel; } // what the group uses
    struct JamVoteInfo { int mode = 0; String who; float ms = 0.0f; StringArray voters; int64 latest = 0; };
    Array<JamVoteInfo> getJamulusVotes() const { return mJamVotes; }       // non-automatic proposals
    static constexpr int jamVotesNeeded = 2;

    // Volunteering: take X ms extra so the others can have less. Everyone in Jamulus Mode
    // has a "share" of the delay; you hear someone after your share + theirs, yourself
    // after twice yours. A volunteer's share grows by X; everyone else's shrinks by R
    // (at most the smallest volunteer amount, and never below their own connections).
    void setJamulusVolunteerMs (float extraMs);
    float getJamulusVolunteerMs() const { return mJamVolunteerMs; }
    struct JamVolunteerPreview { bool valid = false; bool hubMode = false;   // hubMode: a server (real or virtual) - everyone has their own delay
                                 float maxUsefulMs = 0.0f; float selfMs = 0.0f; float selfNowMs = 0.0f;
                                 float othersMs = 0.0f; float crossMs = 0.0f; float othersLessMs = 0.0f; float crossMoreMs = 0.0f; float T = 0.0f; };
    bool getJamulusCanVolunteer() const { return mJamCanVolunteer; }   // false with a server, unless you are the server
    JamVolunteerPreview previewJamulusVolunteer (float extraMs) const;   // what volunteering extraMs would do
    float getJamulusSelfMs() const { return mJamSelfMs; }        // when you hear yourself now
    float getJamulusOthersReductionMs() const { return mJamR; }  // how much the non-volunteers' share is reduced
    bool getRemotePeerJamVolunteerInfo(int index, var & paths, float & selfMin, float & volMs) const;
    bool getRemotePeerJamSelection(int index, JamSelection & sel) const;
    // people the delay could be set by: you + everyone in Jamulus Mode, with the delay each needs
    struct JamCandidate { String name; float needMs = 0.0f; bool isMe = false; bool inJam = true; bool regular = false; };
    Array<JamCandidate> getJamulusCandidates() const;
    // who can be the server (hub): everyone in Jamulus Mode, plus people who aren't
    // (regular SonoBus, or SonobusTW with it off) - they hear themselves right away anyway
    Array<JamCandidate> getJamulusHubCandidates() const;
    float getJamulusMyNeedMs() const { return mJamMyNeedMs; }
    int64 getTwJoinMs() const { return mTwJoinMs; }
    String getJamulusHub() const { return mJamHub; }                 // who is the server/hub now ("" = none)
    bool getJamulusVirtualServer() const { return mJamVirtual; }     // a virtual server in the middle is in use
    // "Show player latencies": one row per player (you first), times in ms from someone
    // playing to someone hearing it. Filled in every time Jamulus Mode re-checks (2 s).
    struct JamLatencyRow { String name; bool isMe = false; bool inJam = false; bool isHub = false;
                           float themToYouMs = -1.0f;    // their real connection to you (no padding)
                           float youToThemMs = -1.0f;    // your real connection to them (no Send Delay)
                           float serverMs = -1.0f;       // their time to the server (hub / virtual server); -1 = none
                           bool serverEstimated = false; // not reported by anyone - estimated
                           float hearYouMs = -1.0f;      // when they hear you now
                           float youHearMs = -1.0f;      // when you hear them now (you: yourself)
                           float sendDelayMs = 0.0f;     // Send Delay Jamulus Mode set toward them
                           float padMs = 0.0f; };        // extra listening buffer for them
    Array<JamLatencyRow> getJamulusLatencies() const { return mJamLatencies; }

    // ---- SonobusTW Leader mode ("stand right next to the leader") -----------------------
    // You hear yourself after the round trip to the leader (+ extra only if someone needs it),
    // so lining up with the leader makes you play ahead; the leader and everyone else hear you
    // right with the leader (Send Delay), and you hear the others the way the leader hears them. Can't be on together
    // with Jamulus Mode. See SonobusTWLeader.cpp.
    bool startLeaderMode (const String & leaderName, String & summary);
    void stopLeaderMode();
    void updateLeaderMode();                       // re-check (every 2 s)
    bool isLeaderModeActive() const { return mLeadActive; }
    String getLeaderName() const { return mLeadName; }
    struct LeadMiss { String name; float lateMs = 0.0f; bool unknown = false; bool isLeader = false; bool guessed = false; };
    struct LeadStatus { bool active = false; bool leaderHere = false;
                        float estPct = 0.0f, matchPct = 0.0f; bool bothWays = false, preferMatch = true;   // the settings used
                        float estMinMs = 0.0f, estMaxMs = 0.0f, matchMinMs = 0.0f, matchMaxMs = 0.0f;      // cut-offs in ms (you -> them); matchMaxMs < 0 = no limit
                        float roundTripMs = 0.0f;   // to the leader and back
                        float extraMs = 0.0f; float extraNeededMs = 0.0f;                             // extra play-ahead in use / needed
                        float selfMs = 0.0f; float leaderToYouMs = 0.0f; Array<LeadMiss> misses;
                        // "Show details": one line per person (times in ms, -1 = unknown)
                        struct Person { String name; bool isLeader = false; float youToThemMs = -1.0f; float theirBufferMs = -1.0f;
                                        float leaderToThemMs = -1.0f; int leaderPathFrom = 0;   // 1 = leader's report, 2 = theirs, 3 = guessed from the map, 4 = guessed (line east of you)
                                        float sendDelayMs = 0.0f;    // what we work out (before your adjustment)
                                        float adjustMs = 0.0f;       // your own change to it (by hand)
                                        float offsetMs = 0.0f;       // they hear you this long after the leader (- = before)
                                        float lateMs = 0.0f; bool unknown = false;
                                        bool manual = false;        // you took them out of the matching (Reset): we don't touch them
                                        bool overLimit = false;     // outside both %: far (TW302: gets your head start as Send Delay)
                                        float hearsYouMs = -1.0f;    // ms from the time you play until they hear you, now
                                        float pct = 0.0f;            // their latency vs the leader's (+ = slower)
                                        bool estimated = false;      // in the Estimate group
                                        float padMs = 0.0f; };       // extra listening buffer for them (estimated only)
                        Array<Person> people;
                        struct Adjust { String name; float ms = 0.0f; };
                        Array<Adjust> adjustments;
                        StringArray guessed;
                        float mapKmPerMs = 130.0f; StringArray mapFrom;
                        float targetMs = 0.0f;       // everyone matched hears you this long after you play
                        float leaderBaseMs = 0.0f; }; // you -> leader, without Send Delay   // map guess: 1 ms per this many km, from your trips to these people   // lined up by an educated guess (no SonobusTW 66+ on either side)
    LeadStatus getLeaderStatus() const;
    // a Send Delay you change by hand while following is kept on top of ours, until you stop / clear
    void clearLeaderAdjustments();
    // Reset: puts a person back to their regular Send Delay / buffer and leaves them to you (manual)
    // while following; false hands them back to the matching
    void setLeaderPersonManual (const String & name, bool manual);
    bool isLeaderPersonManual (const String & name) const { return mLeadManual.count(name) > 0; }

    // SonobusTW "Hear in sync" (ear button): everyone reaches YOUR ears the same number of ms
    // after they play (faster ones wait longer in your receive buffer). See SonobusTWEar.cpp.
    bool startEarSync();
    void stopEarSync();                            // puts every buffer (and Auto) back
    void updateEarSync();                          // re-check (every 2 s)
    bool isEarSyncActive() const { return mEarActive; }
    struct EarStatus { bool active = false; int count = 0; float targetMs = 0.0f;   // everyone reaches you this long after playing
                       struct Person { String name; float baseMs = 0.0f; float padMs = 0.0f; };
                       struct Miss { String name; float shortMs = 0.0f; };       // would need more than the limit
                       Array<Person> people; Array<Miss> notSynced; };
    EarStatus getEarSyncStatus() const { return mEarStatus; }
    float getEarMaxPadMs() const { return 150.0f; }
    // extra play-ahead allowed above the round trip, used only when someone needs it
    void setLeaderExtraMaxMs (float ms);
    float getLeaderExtraMaxMs() const { return (float) (double) mState.state.getProperty("twLeadExtraMax", 20.0); }
    // guess the leader's connection to people when neither they nor the leader run SonobusTW 66+
    void setLeaderGuessUnknown (bool yes);
    bool getLeaderGuessUnknown() const { return (bool) mState.state.getProperty("twLeadGuess", true); }
    // TW123 groups, by each player's latency (you -> them) vs the leader's:
    // Estimate % / Match %: players up to that % slower (0% = no slower than the leader) are
    // estimated / matched; Match 100% = no limit. Old ticks carry over ("Match everyone" -> 100%,
    // "Estimate time to leader" -> 100%).
    void setLeaderEstPct (float pct);
    float getLeaderEstPct() const { return (float) (double) mState.state.getProperty("twLeadEstPct", (bool) mState.state.getProperty("twLeadEarlier", false) ? 100.0 : 0.0); }
    void setLeaderMatchPct (float pct);
    float getLeaderMatchPct() const { return (float) (double) mState.state.getProperty("twLeadMatchPct", (bool) mState.state.getProperty("twLeadMatchAll", false) ? 100.0 : 0.0); }
    // "Count players who are": false = slower than the leader only (faster always in), true = faster or slower
    void setLeaderBothWays (bool yes);
    bool getLeaderBothWays() const { return (bool) mState.state.getProperty("twLeadBothWays", false); }
    // "When a player fits both": true = Match, false = Estimate
    void setLeaderPreferMatch (bool yes);
    bool getLeaderPreferMatch() const { return (bool) mState.state.getProperty("twLeadPreferMatch", true); }
    // everyone (SonobusTW 66+) shares how long sound takes to and from each person ("twjd")
    void updateTwPaths();
    // ms from one person playing to another hearing (names; "" = you); < 0 = unknown
    float getTwDirectedPath (const String & from, const String & to, int * source = nullptr) const;   // source: 1 = from's report, 2 = to's
    String getJamulusDefaultHub() const { return mJamDefaultHub; }   // who joined the room first (among Jamulus Mode users)
    String getJamulusSelectionNote() const { return mJamSelNote; }   // e.g. "Ana left - back to automatic"

    // what another person picked (SonobusTW users only; empty if none / unknown)
    bool getRemotePeerTwIdentity(int index, String & countryCode, String & instrumentId) const;
    // their state/province (e.g. "Ohio"), guessed from their internet address; "" if unknown or
    // if the flag shown isn't the country their address is in. countryCode = the flag shown.
    String getRemotePeerTwRegion(int index, String & countryCode) const;
    double getRemotePeerJoinMs(int index) const;
    bool isRemotePeerVisitor(int index) const;
    bool wasRecentVisitor(const String & name) const;   // that name was a visitor in the last minute     // SonobusTW: a brief "who's here" visitor (gets no audio)
    int getRemotePeerRoomLimit(int index) const;   // SonobusTW: the limit they share as a room's creator (0 = none)
    bool isRemotePeerTw(int index) const;          // SonobusTW: they share SonobusTW info (a version with room limits)
    String getRemotePeerLimitOff(int index) const; // SonobusTW: they say this room's limit is off ("" = no), and because of whom

    // ---- SonobusTW room limit ----
    // The limit you set for rooms you create (0 = none). It applies to a room when you were the
    // first one in it; other SonobusTW users there follow it. The first N people (by when they
    // joined) are connected; anyone later waits in line: no audio either way with SonobusTW users,
    // and their own SonobusTW tells them their place. When someone leaves, the next one is connected.
    // If someone without SonobusTW joins, the limit is turned off for good in that room.
    void setRoomLimitSetting (int people) { mState.state.setProperty("twRoomLimit", jlimit(0, 100, people), nullptr); }
    int getRoomLimitSetting() const { return (int) mState.state.getProperty("twRoomLimit", 0); }
    void updateRoomLimit();                       // every 2 s (from the editor)
    int getRoomLimitInUse() const { return mRoomLimitInUse; }   // 0 = no limit in this room
    bool isRoomLimitMine() const { return mRoomLimitMine; }
    StringArray getRoomLimitHeld() const { return mRoomLimitHeldNames; }   // people held (not connected)
    bool isRoomLimitSelfHeld() const { return mRoomLimitSelfHeld; }       // you joined a full room
    int getRoomLimitWaitPos (const String & name) const { auto f = mRoomLimitWaitPos.find(name); return f != mRoomLimitWaitPos.end() ? f->second : 0; }   // place in line, 0 = not waiting
    int getRoomLimitSelfPos() const { return mRoomLimitSelfPos; }        // your place in line, 0 = not waiting
    // the limit was just turned off (someone without SonobusTW joined): true once, with the limit it was and who
    bool takeRoomLimitOffNotice (int & limitWas, String & because) { if (!mRoomLimitOffNotice) return false; mRoomLimitOffNotice = false; limitWas = mRoomLimitOffFrom; because = mRoomLimitOffBy; return true; }

    // SonobusTW "Now Playing" song card (SonobusTWSong.cpp)
    struct SongCard {
        String title, key, tempo, notes, by, room;
        String link;           // optional web link (e.g. an Ultimate Guitar chart)
        bool jazz = false;     // called with "Jazz (Real Book)" ticked: charts come from realbook.site
        bool openAll = false;  // TW136: called from the Lounge Songs window: the chart opens for everyone
        String chartUrl;       // (caller only) the Real Book page put in the chat line
        int64 at = 0;          // when it was called (ms since 1970, the caller's clock)
        int count = 0;         // (history only) how many times it's been called
        bool localOnly = false; // TW252: called by someone who isn't the chart leader: only shown to them
        String chartId, chartType;   // TW301: a chart from the caller's computer (TwCharts: its id; "pdf" or "img")
        bool isEmpty() const { return title.isEmpty(); }
        String keyTempoText() const;   // "Cm, 140 bpm"
        String chatText() const;       // the line everyone sees in chat
        static String titleFromLink (const String & url);   // "Girl From Ipanema" from an Ultimate Guitar link
        static String cleanLink (const String & text);      // "" if it isn't a web link
        static bool isDriveFolderLink (const String & url);  // TW184: a Google Drive folder (a song list, not a song)
    };
    SongCard getNowPlaying() const { const ScopedLock sl(mSongLock); return mSongNow; }
    // TW172: the song that was showing when someone pressed Stop showing song (empty if none)
    SongCard getLastStoppedSong() const { const ScopedLock sl(mSongLock); return mSongLastStopped; }
    void callSong (SongCard card);             // you call a song (an empty title clears the card)
    // TW270: your set-list - songs you line up to call next, in order (only on your computer; kept between
    // sessions in "SonobusTW Set-list.json"). A song you call is crossed off it.
    Array<SongCard> getSetList();
    void addToSetList (const SongCard & card);
    void removeFromSetList (int index);
    void moveInSetList (int index, int delta);   // -1 up, +1 down
    int getSetListChangeCount() const { return mSetListChanges.load(); }
    Array<SongCard> getSongLog() const { const ScopedLock sl(mSongLock); return mSongLog; }   // songs called since the app opened
    Array<SongCard> getSongHistory();          // songs called before (any session), most-called first
    File getSongLogFile() const;
    void updateSongShare();                    // every 2 s (from the editor)
    int getSongChangeCount() const { return mSongChanges.load(); }
    // TW171: the shared Song Wheel (Random pick with Sonobus Lounge Songs). The wheel's songs and
    // winner go only to people on SonobusTW, as a hidden chat message (regular SonoBus never gets it).
    void sendSongWheel (const String & json);
    int getSongWheelCount() const { return mSongWheelChanges.load(); }
    String getSongWheel() { const ScopedLock sl(mSongLock); return mSongWheelJson; }
    // TW190/TW194: Song requests - a list everyone in the room sees. Anyone adds a song (it goes to everyone
    // on SonobusTW, hidden; regular SonoBus gets a chat line). The same song asked for again joins its line,
    // and songs asked for by more people come first. The leader (whoever ticked "Take requests", else whoever
    // called the last song) picks one to call; a song that's called leaves everyone's list.
    // onlyLeader (TW253): sent just to the chart leader - it's on their list and the requester's, nobody else's
    struct SongRequest { SongCard song; StringArray from; int64 firstAt = 0; bool onlyLeader = false; };
    // TW253: where your song requests go: everyone in the room (the default) or only the chart leader
    // TW268: Big rooms - when ticked and more than bigRoomOthers others are here, what you send to each
    // player switches to compressed sound (Opus 128 kbps/ch), and back to what it was when the room gets smaller
    void setBigRoomCompress (bool yes) { mState.state.setProperty("twBigRoomCompress", yes, nullptr); }
    bool getBigRoomCompress() const { return (bool) mState.state.getProperty("twBigRoomCompress", false); }
    static constexpr int bigRoomOthers = 6;
    // call about once a second (message thread): returns a line for the chat when it switched, otherwise ""
    String twCheckBigRoom();
    bool isBigRoomActive() const { return mBigRoomActive; }
    int twBigRoomFormatIndex() const;
    // TW269: players whose chat you've hidden (by name, remembered; only on your side)
    StringArray getHiddenChatNames() const { return StringArray::fromTokens(mState.state.getProperty("twHiddenChatNames", "").toString(), "|", ""); }
    bool isChatHidden (const String & name) const { return name.isNotEmpty() && getHiddenChatNames().contains(name); }
    void setChatHidden (const String & name, bool hide) {
        if (name.isEmpty()) return;
        auto names = getHiddenChatNames(); names.removeEmptyStrings();
        if (hide) names.addIfNotAlreadyThere(name); else names.removeString(name);
        mState.state.setProperty("twHiddenChatNames", names.joinIntoString("|"), nullptr);
        std::cout << "HIDECHAT " << name << (hide ? ": chat hidden" : ": chat shown") << " (hidden: " << names.joinIntoString(", ") << ")" << std::endl;
    }
    void setRequestsOnlyLeader (bool yes) { mState.state.setProperty("twReqOnlyLeader", yes, nullptr); }
    bool getRequestsOnlyLeader() const { return (bool) mState.state.getProperty("twReqOnlyLeader", false); }
    // TW252: the Chart leader - one person in the room calls songs for everyone (the chat line, the song at
    // the top of the window, charts opening in everyone's browser / Chart window, song requests, the Song
    // Wheel). By default whoever has been in the room longest (who started it), among SonobusTW copies that
    // know about chart leaders; someone else once at least 2 people vote for the same person (most votes
    // wins; if tied, the most recent vote). Anyone else's song picks only show for themselves.
    String getChartLeader (String * why = nullptr) const;   // (not in a room: you)
    bool amChartLeader() const;
    bool mySongsGoToAll() const;   // TW263: no chart leader yet (anyone's song goes to everyone), or you're it
    void setChartLeaderVote (const String & who);           // your vote ("" = no vote) - replaces all your votes
    void toggleChartLeaderVote (const String & who);        // TW264: tick/untick one of your (up to 3) votes
    StringArray getChartLeaderVotesMine() const { const ScopedLock tl (mTwIdentityLock); return StringArray::fromLines(mChartVote); }
    String getChartLeaderVote() const { const ScopedLock tl (mTwIdentityLock); return mChartVote; }
    StringArray getChartLeaders() const;                    // TW264: everyone with 2+ votes (up to 3; empty = no leader yet)
    static constexpr int maxChartLeaders = 3;
    struct ChartVoteCount { String who; StringArray voters; };
    Array<ChartVoteCount> getChartLeaderVotes() const;      // votes for people here (most first)
    StringArray getChartLeaderCandidates() const;           // you + people here who can be chart leader
    String getRequestLeader (String * why = nullptr) const;   // who picks from the requests (TW252: the chart leader)
    bool amRequestLeader() const;
    bool addSongRequest (const String & text, String & error);   // you request a song (a title or a link)
    Array<SongRequest> getSongRequests() const;                     // most asked first, then the oldest
    void dismissSongRequest (const String & title);                 // the leader's x: off everyone's list
    int getSongRequestCount() const { return mSongRequestChanges.load(); }
    // TW193: "Take requests" - you're running the jam: everyone's requests come to you (it's announced to
    // everyone on SonobusTW in the room, and to people who join later). Off each time SonobusTW starts.
    void setTakingRequests (bool yes);
    bool isTakingRequests() const { return mTakingRequests.load(); }
    String getRequestHost() const { const ScopedLock sl(mSongLock); return mRequestHost; }   // who announced "Take requests" ("" = nobody)
    void setSongCardShown (bool yes) { mState.state.setProperty("twSongCard", yes, nullptr); }   // the Song button: card on / off
    bool getSongCardShown() const { return (bool) mState.state.getProperty("twSongCard", false); }   // closed until you open it
    void setThemeId (const String & id) { mState.state.setProperty("twTheme", id, nullptr); }   // Options > Theme (TWTheme.h)
    String getThemeId() const { return mState.state.getProperty("twTheme", "classic").toString(); }
    // TW169: Theme color - degrees around the colour wheel (-180..180, 0 = the theme's own colours)
    // TW238: each theme remembers its own (Classic starts at 0; others start at the one setting all themes shared before)
    void setThemeHue (float deg) { mState.state.setProperty("twThemeHue_" + getThemeId(), jlimit(-180.0f, 180.0f, deg), nullptr); }
    float getThemeHue() const
    {
        const String id = getThemeId();
        const var v = mState.state.getProperty("twThemeHue_" + id);
        if (! v.isVoid()) return (float) v;
        return id == "classic" ? 0.0f : (float) mState.state.getProperty("twThemeHue", 0.0f);
    }
    // TW168: your own background picture (a file on this computer) and how see-through it is (0..1)
    void setBgPicture (const String & path) { mState.state.setProperty("twBgPicture", path, nullptr); }
    String getBgPicture() const { return mState.state.getProperty("twBgPicture", "").toString(); }
    void setBgPictureOpacity (float v) { mState.state.setProperty("twBgPictureOpacity", jlimit(0.0f, 1.0f, v), nullptr); }
    float getBgPictureOpacity() const { return (float) mState.state.getProperty("twBgPictureOpacity", 0.35f); }
    void setBgPictureSize (float v) { mState.state.setProperty("twBgPictureSize", jlimit(0.25f, 2.0f, v), nullptr); }   // 1 = fills the area
    float getBgPictureSize() const { return (float) mState.state.getProperty("twBgPictureSize", 1.0f); }
    void setBgPictureBlur (float v) { mState.state.setProperty("twBgPictureBlur", jlimit(0.0f, 1.0f, v), nullptr); }   // 0 = sharp
    float getBgPictureBlur() const { return (float) mState.state.getProperty("twBgPictureBlur", 0.0f); }
    // Jazz (Real Book): charts from realbook.site, in your key (0 = C, 1 = Bb, 2 = Eb, 3 = bass clef)
    void setSongJazz (bool yes) { mState.state.setProperty("twJazz", yes, nullptr); }
    bool getSongJazz() const { return (bool) mState.state.getProperty("twJazz", false); }
    void setSongJazzKey (int k) { mState.state.setProperty("twJazzKey", jlimit(0, 3, k), nullptr); }
    int getSongJazzKey() const { return jlimit(0, 3, (int) mState.state.getProperty("twJazzKey", 0)); }
    // Song window "Search in" list (SongSearch.h): stays while SonobusTW is open, Ultimate Guitar (0) at each start (TW140)
    void setSongSearchList (int list) { mSongSearchList = list; }
    int getSongSearchList() const { return mSongSearchList; }
    // TW182: the Google Drive folder used as a song list ("<folder id>|<folder name>", saved)
    void setSongDriveFolder (const String & idAndName) { mState.state.setProperty("twDriveFolder", idAndName, nullptr); }
    String getSongDriveFolder() const { return mState.state.getProperty("twDriveFolder", "").toString(); }
    // TW185: its resource key (older shared folders only open with it: "...?resourcekey=0-...")
    void setSongDriveFolderKey (const String & key) { mState.state.setProperty("twDriveFolderKey", key, nullptr); }
    String getSongDriveFolderKey() const { return mState.state.getProperty("twDriveFolderKey", "").toString(); }
    // TW217: web pages saved as songlists ("name|url" per line) and which one is chosen
    void setSongWebLists (const String & lines) { mState.state.setProperty("twWebLists", lines, nullptr); }
    String getSongWebLists() const { return mState.state.getProperty("twWebLists", "").toString(); }
    void setSongWebListChosen (int i) { mState.state.setProperty("twWebListChosen", i, nullptr); }
    int getSongWebListChosen() const { return (int) mState.state.getProperty("twWebListChosen", 0); }
    // TW315: Sonobus Lounge Songs / 305Keepers / NJAMP added back by typing their link (list numbers, comma between)
    void setSongAddedLists (const String & lists) { mState.state.setProperty("twAddedLists", lists, nullptr); }
    String getSongAddedLists() const { return mState.state.getProperty("twAddedLists", "").toString(); }
    // TW224: where you last put the Call a song window ("x y" on the screen; empty = not moved yet)
    void setSongWindowPos (const String & s) { mState.state.setProperty("twSongWinPos", s, nullptr); }
    String getSongWindowPos() const { return mState.state.getProperty("twSongWinPos", "").toString(); }
    // TW317: "Let charts pop up" - charts called by others open by themselves only if you turned this on (after two
    // warnings), only from the people in the room when you did (or whom you trust later), and only until you leave
    // the room or quit: never saved (the old saved "Open chart that was called" is ignored)
    // TW320: replaced by "Charts pop up from": the people you tick (any number), remembered by name between sessions.
    // getSongAutoCharts() = anyone ticked; setSongAutoCharts(false) = nobody, (true) = everyone here now (test copies)
    void setSongAutoCharts (bool yes);
    bool getSongAutoCharts() const { return mChartPopUps.load(); }
    void setPopUpFrom (const StringArray & names);   // (message thread) ticked names, saved in the settings
    void loadPopUpFrom (const StringArray & names);  // (message thread) the remembered ones (the editor reads them from their file)
    std::function<void(const StringArray &)> onPopUpFromChanged;   // (the editor saves them to their file at once)
    StringArray getTrustablePeers() const;          // everyone here but you
    bool isSongTrusted (const String & name) const;
    StringArray getSongTrusted() const { const ScopedLock sl(mSongLock); return mSongTrusted; }
    void trustSongCaller (const String & name);    // ticks them (remembered); their noted song becomes the card (it doesn't pop up)
    SongCard getSongNote() const { const ScopedLock sl(mSongLock); return mSongNote; }   // a song from someone you don't trust
    int getSongNoteChanges() const { return mSongNoteChanges.load(); }
    int getPopUpChanges() const { return mPopUpChanges.load(); }
    int64 getSongNoOpenAt() const { return mSongNoOpenAt.load(); }   // a card that must not pop up (a trusted note)
    bool songChartMayPopUp (const SongCard & c) const;  // someone else's song, pop-ups on, caller trusted
    // TW174: charts show in a SonobusTW Chart window (true) or your web browser (false)
    void setChartsInApp (bool yes) { mState.state.setProperty("twChartsInApp", yes, nullptr); }
    // TW200: multi-page Lounge charts: one page under another (open the PDF itself) or the Lounge viewer's pages side by side
    void setChartScrollPages (bool yes) { mState.state.setProperty("twChartScroll", yes, nullptr); }
    bool getChartScrollPages() const { return (bool) mState.state.getProperty("twChartScroll", true); }
    bool getChartsInApp() const { return (bool) mState.state.getProperty("twChartsInApp", true); }
    // TW254: the Chart window opens on a second screen (the one SonobusTW isn't on) when there is one
    // TW254: the height of the chat's "Who came and went" box (you drag it)
    void setComingsHeight (int h) { mState.state.setProperty("twComingsH", h, nullptr); }
    int getComingsHeight() const { return (int) mState.state.getProperty("twComingsH", 84); }
    void setChartOtherScreen (bool yes) { mState.state.setProperty("twChartOtherScreen", yes, nullptr); }
    bool getChartOtherScreen() const { return (bool) mState.state.getProperty("twChartOtherScreen", true); }
    // TW261: charts also show on a tablet (a small web page on your Wi-Fi)
    void setChartTablet (bool yes) { mState.state.setProperty("twChartTablet", yes, nullptr); }
    bool getChartTablet() const { return (bool) mState.state.getProperty("twChartTablet", false); }   // TW179: the Chart window unless you chose your browser
    // TW286: you pay for Ultimate Guitar Pro: your own Ultimate Guitar charts open as the song's "Official" version
    // TW294: close and reopen the Ultimate Guitar app on an Android tablet for each new chart (adb over Wireless debugging)
    void setTabletCloseUg (bool yes) { mState.state.setProperty("twTabletCloseUg", yes, nullptr); }
    bool getTabletCloseUg() const { return (bool) mState.state.getProperty("twTabletCloseUg", false); }
    void setTabletAdbAddress (const String & a) { mState.state.setProperty("twTabletAdbAddr", a, nullptr); }
    String getTabletAdbAddress() const { return mState.state.getProperty("twTabletAdbAddr", "").toString(); }
    // TW296: Lounge / 305Keepers / NJAMP songs open on Ultimate Guitar (for you)
    void setUgSonglists (bool yes) { mState.state.setProperty("twUgSonglists", yes, nullptr); }
    bool getUgSonglists() const { return (bool) mState.state.getProperty("twUgSonglists", false); }
    // TW307: Call a song stays open after a song is called (ready for the next one)
    void setSongStayOpen (bool yes) { mState.state.setProperty("twSongStayOpen", yes, nullptr); }
    bool getSongStayOpen() const { return (bool) mState.state.getProperty("twSongStayOpen", false); }
    // TW304: always listening for "find" + a song's name (Call a song > More options > Voice)
    void setVoiceFind (bool yes) { mState.state.setProperty("twVoiceFind", yes, nullptr); }
    bool getVoiceFind() const { return (bool) mState.state.getProperty("twVoiceFind", false); }
    // TW318: the language voice listens for ("en", "es", "it", "de", "fr", "nl")
    void setVoiceLanguage (const String & code) { mState.state.setProperty("twVoiceLang", code, nullptr); }
    String getVoiceLanguage() const { return mState.state.getProperty("twVoiceLang", "en").toString(); }
    void setUgPro (bool yes) { mState.state.setProperty("twUgPro", yes, nullptr); }
    bool getUgPro() const { return (bool) mState.state.getProperty("twUgPro", false); }
    float getRemotePeerJitterBufferForUs(int index) const;   // their listening buffer for our sound (ms, -1 = unknown)
    // what any SonoBus shares about its own audio: input / output block (ms); false = nothing shared yet
    bool getRemotePeerAudioLatencies(int index, float & inLatMs, float & outLatMs) const;
    var getRemotePeerDirPaths(int index) const;      // SonobusTW 66+: { name: [in, out] }   // SonobusTW: when they joined the room (0 = unknown)

    // SonobusTW: the jitter buffer new connections start with (ms), for round-trip estimates
    float getDefaultJitterBufferMs() const { return (float) (mBufferTime.get() * 1000.0); }

    // peer stuff
    
    EndpointState * findOrAddEndpoint(const String & host, int port);
    EndpointState * findOrAddRawEndpoint(void * rawaddr);

    int getUdpLocalPort() const { return mUdpLocalPort; }
    IPAddress getLocalIPAddress() const { return mLocalIPAddress; }
    

    int getSendChannels() const { return mSendChannels.get(); }

    int connectRemotePeer(const String & host, int port, const String & username = "", const String & groupname = "",  bool reciprocate=true);
    bool disconnectRemotePeer(const String & host, int port, int32_t sourceId);
    bool disconnectRemotePeer(int index);
    bool removeRemotePeer(int index, bool sendblock=false);

    bool removeAllRemotePeers();
    
    int getNumberRemotePeers() const;

    void setRemotePeerLevelGain(int index, float levelgain);
    float getRemotePeerLevelGain(int index) const;

    void setRemotePeerChannelGain(int index, int changroup, float levelgain);
    float getRemotePeerChannelGain(int index, int changroup) const;

    void setRemotePeerChannelPan(int index, int changroup, int chan, float pan);
    float getRemotePeerChannelPan(int index, int changroup, int chan) const;

    void setRemotePeerChannelMuted(int index, int changroup, bool muted);
    bool getRemotePeerChannelMuted(int index, int changroup) const;

    void setRemotePeerChannelSoloed(int index, int changroup, bool soloed);
    bool getRemotePeerChannelSoloed(int index, int changroup) const;

    void setRemotePeerChannelReverbSend(int index, int changroup, float rgain);
    float getRemotePeerChannelReverbSend(int index, int changroup);

    void setRemotePeerPolarityInvert(int index, int changroup, bool invert);
    bool getRemotePeerPolarityInvert(int index, int changroup);


    bool isRemotePeerUserInGroup(const String & name) const;
    
    void setRemotePeerUserName(int index, const String & name);
    String getRemotePeerUserName(int index) const;


    int getRemotePeerChannelGroupCount(int index) const;
    void setRemotePeerChannelGroupCount(int index, int count);

    int getRemotePeerRecvChannelCount(int index) const;

    //int getRemotePeerChannelGroupChannelCount(int index, int changroup) const;
    //void setRemotePeerChannelGroupChannelCount(int index, int changroup, int count);

    void setRemotePeerChannelGroupStartAndCount(int index, int changroup, int start, int count);
    bool getRemotePeerChannelGroupStartAndCount(int index, int changroup, int & retstart, int & retcount);

    void setRemotePeerChannelGroupDestStartAndCount(int index, int changroup, int start, int count);
    bool getRemotePeerChannelGroupDestStartAndCount(int index, int changroup, int & retstart, int & retcount);

    void setRemotePeerChannelGroupSendMainMix(int index, int changroup, bool mainmix);
    bool getRemotePeerChannelGroupSendMainMix(int index, int changroup);

    bool insertRemotePeerChannelGroup(int index, int atgroup, int chstart, int chcount);
    bool removeRemotePeerChannelGroup(int index, int atgroup);

    bool copyRemotePeerChannelGroup(int index, int fromgroup, int togroup);

    String getRemotePeerChannelGroupName(int index, int changroup) const;
    void setRemotePeerChannelGroupName(int index, int changroup, const String & name);


    int getRemotePeerNominalSendChannelCount(int index) const;
    void setRemotePeerNominalSendChannelCount(int index, int numchans);

    int getRemotePeerOverrideSendChannelCount(int index) const;
    void setRemotePeerOverrideSendChannelCount(int index, int numchans);

    int getRemotePeerActualSendChannelCount(int index) const;

    bool getRemotePeerViewExpanded(int index) const;
    void setRemotePeerViewExpanded(int index, bool expanded);

    bool getLayoutFormatChangedForRemotePeer(int index) const;
    void restoreLayoutFormatForRemotePeer(int index);


    void setRemotePeerBufferTime(int index, float bufferMs);
    float getRemotePeerBufferTime(int index) const;

    // extra delay (0-200 ms) applied only to the audio we send to this peer
    void setRemotePeerSendDelay(int index, float delayMs);
    float getRemotePeerSendDelay(int index) const;

    void setRemotePeerAutoresizeBufferMode(int index, AutoNetBufferMode flag);
    AutoNetBufferMode getRemotePeerAutoresizeBufferMode(int index, bool & initCompleted) const;

    // acceptable limit for drop rate in dropinstance/second, above which it will adjust the jitter buffer in Auto modes
    void setAutoresizeBufferDropRateThreshold(float);
    float getAutoresizeBufferDropRateThreshold() const { return mAutoresizeDropRateThresh; }


    bool getRemotePeerReceiveBufferFillRatio(int index, float & retratio, float & retstddev) const;

    
    void setRemotePeerSendActive(int index, bool active);
    bool getRemotePeerSendActive(int index) const;

    void setRemotePeerRecvActive(int index, bool active);
    bool getRemotePeerRecvActive(int index) const;

    void setRemotePeerSendAllow(int index, bool allow, bool cached=false);
    bool getRemotePeerSendAllow(int index, bool cached=false) const;

    void setRemotePeerRecvAllow(int index, bool allow, bool cached=false);
    bool getRemotePeerRecvAllow(int index, bool cached=false) const;

    void setRemotePeerSoloed(int index, bool soloed);
    bool getRemotePeerSoloed(int index) const;

    
    int64_t getRemotePeerPacketsReceived(int index) const;
    int64_t getRemotePeerPacketsSent(int index) const;

    int64_t getRemotePeerBytesReceived(int index) const;
    int64_t getRemotePeerBytesSent(int index) const;

    int64_t getRemotePeerPacketsDropped(int index) const;
    int64_t getRemotePeerPacketsResent(int index) const;
    void    resetRemotePeerPacketStats(int index);

    bool getRemotePeerSafetyMuted(int index) const;
    bool getRemotePeerBlockedUs(int index) const;
    
    struct LatencyInfo
    {
        float pingMs = 0.0f;
        float totalRoundtripMs = 0.0f;
        float outgoingMs = 0.0f;
        float incomingMs = 0.0f;
        float jitterMs = 0.0f;
        bool isreal = false;
        bool estimated = false;
        bool legacy = false;
    };
    
    bool getRemotePeerLatencyInfo(int index, LatencyInfo & retinfo) const;

    bool startRemotePeerLatencyTest(int index, float durationsec = 1.0);
    bool stopRemotePeerLatencyTest(int index);
    bool isRemotePeerLatencyTestActive(int index);
    
    
    bool isAnyRemotePeerRecording() const;
    bool isRemotePeerRecording(int index) const;

    void setRemotePeerCompressorParams(int index, int changroup, SonoAudio::CompressorParams & params);
    bool getRemotePeerCompressorParams(int index, int changroup, SonoAudio::CompressorParams & retparams);

    void setRemotePeerExpanderParams(int index, int changroup, SonoAudio::CompressorParams & params);
    bool getRemotePeerExpanderParams(int index, int changroup, SonoAudio::CompressorParams & retparams);

    void setRemotePeerEqParams(int index, int changroup, SonoAudio::ParametricEqParams & params);
    bool getRemotePeerEqParams(int index, int changroup, SonoAudio::ParametricEqParams & retparams);

    bool getRemotePeerEffectsActive(int index, int changroup);



    void setInputCompressorParams(int changroup, SonoAudio::CompressorParams & params);
    bool getInputCompressorParams(int changroup, SonoAudio::CompressorParams & retparams);

    void setInputExpanderParams(int changroup, SonoAudio::CompressorParams & params);
    bool getInputExpanderParams(int changroup, SonoAudio::CompressorParams & retparams);

    void setInputLimiterParams(int changroup, SonoAudio::CompressorParams & params);
    bool getInputLimiterParams(int changroup, SonoAudio::CompressorParams & retparams);

    
    // input channel group stuff

    void setInputGroupCount(int count);
    int getInputGroupCount() const { return mInputChannelGroupCount; }

    void setInputGroupChannelStartAndCount(int changroup, int start, int count);
    bool getInputGroupChannelStartAndCount(int changroup, int & retstart, int & retcount);

    void setInputGroupChannelDestStartAndCount(int changroup, int start, int count);
    bool getInputGroupChannelDestStartAndCount(int changroup, int & retstart, int & retcount);


    // input monitor delay stuff
    void setInputMonitorDelayParams(int changroup, SonoAudio::DelayParams & params);
    bool getInputMonitorDelayParams(int changroup, SonoAudio::DelayParams & retparams);


    // pushes existing groups around
    bool insertInputChannelGroup(int atgroup, int chstart, int chcount);
    bool removeInputChannelGroup(int atgroup);
    bool moveInputChannelGroupTo(int atgroup, int togroup);

    void setInputGroupName(int changroup, const String & name);
    String getInputGroupName(int changroup);

    void setInputChannelPan(int changroup, int chan, float pan);
    float getInputChannelPan(int changroup, int chan);

    void setInputGroupGain(int changroup, float gain);
    float getInputGroupGain(int changroup);

    void setInputMonitor(int changroup, float mgain);
    float getInputMonitor(int changroup);

    void setInputGroupMuted(int changroup, bool muted);
    bool getInputGroupMuted(int changroup);

    void setInputGroupSoloed(int changroup, bool muted);
    bool getInputGroupSoloed(int changroup);


    void setInputReverbSend(int changroup, float rgain, bool input=false);
    float getInputReverbSend(int changroup, bool input=false);

    void setInputPolarityInvert(int changroup, bool invert);
    bool getInputPolarityInvert(int changroup);

    void setInputEqParams(int changroup, SonoAudio::ParametricEqParams & params);
    bool getInputEqParams(int changroup, SonoAudio::ParametricEqParams & retparams);
    
    
    bool getInputEffectsActive(int changroup) const { return mInputChannelGroups[changroup].params.compressorParams.enabled || mInputChannelGroups[changroup].params.expanderParams.enabled || mInputChannelGroups[changroup].params.eqParams.enabled || mInputChannelGroups[changroup].params.invertPolarity || (mInputChannelGroups[changroup].params.inReverbSend > 0.0f); }

    bool getInputMonitorEffectsActive(int changroup) const { return mInputChannelGroups[changroup].params.monitorDelayParams.enabled
        || (mInputChannelGroups[changroup].params.monReverbSend > 0.0f); }

    int getNumberAudioCodecFormats() const {  return mAudioFormats.size(); }

    void setDefaultAudioCodecFormat(int formatIndex);
    int getDefaultAudioCodecFormat() const { return mDefaultAudioFormatIndex; }

    void setChangingDefaultAudioCodecSetsExisting(bool flag) { mChangingDefaultAudioCodecChangesAll = flag; }
    bool getChangingDefaultAudioCodecSetsExisting() const { return mChangingDefaultAudioCodecChangesAll;}

    void setChangingDefaultRecvAudioCodecSetsExisting(bool flag) { mChangingDefaultRecvAudioCodecChangesAll = flag; }
    bool getChangingDefaultRecvAudioCodecSetsExisting() const { return mChangingDefaultRecvAudioCodecChangesAll;}

    
    String getAudioCodeFormatName(int formatIndex) const;
    bool getAudioCodeFormatInfo(int formatIndex, AudioCodecFormatInfo & retinfo) const;

    void setDefaultAutoresizeBufferMode(AutoNetBufferMode flag);
    AutoNetBufferMode getDefaultAutoresizeBufferMode() const { return (AutoNetBufferMode) defaultAutoNetbufMode; }
    
    bool getSendingFilePlaybackAudio() const { return mSendPlaybackAudio.get(); }

    bool getAutoReconnectToLast() const { return mAutoReconnectLast.get(); }

    bool getSyncMetToHost() const { return mSyncMetToHost.get(); }

    // misc settings
    bool getSlidersSnapToMousePosition() const { return mSliderSnapToMouse; }
    void setSlidersSnapToMousePosition(bool flag) {  mSliderSnapToMouse = flag; }

    bool getDisableKeyboardShortcuts() const { return mDisableKeyboardShortcuts; }
    void setDisableKeyboardShortcuts(bool flag) {  mDisableKeyboardShortcuts = flag; }


    struct VideoLinkInfo
    {
        ValueTree getValueTree() const;
        void setFromValueTree(const ValueTree & val);

        enum {
            PushAndView = 0,
            PushOnly = 1,
            ViewOnly =2
        };


        bool roomMode = true;
        bool showNames = true;
        bool beDirector = false;
        bool screenShareMode = false;
        bool largeShare = false;
        int pushViewMode = PushAndView;
        String extraParams;
    };

    VideoLinkInfo & getVideoLinkInfo() { return mVideoLinkInfo; }


    // sets and gets the format we send out
    void setRemotePeerAudioCodecFormat(int index, int formatIndex);
    int getRemotePeerAudioCodecFormat(int index) const;

    // gets and requests the format that we are receiving from the remote end
    bool getRemotePeerReceiveAudioCodecFormat(int index, AudioCodecFormatInfo & retinfo) const;
    bool setRequestRemotePeerSendAudioCodecFormat(int index, int formatIndex);
    int getRequestRemotePeerSendAudioCodecFormat(int index) const; // -1 is no preferences
    
    int getRemotePeerSendPacketsize(int index) const;
    void setRemotePeerSendPacketsize(int index, int psize);

    int getRemotePeerOrderPriority(int index) const;
    void setRemotePeerOrderPriority(int index, int priority);

    // select by index or by peer, or don't specify for all
    void updateRemotePeerUserFormat(int index=-1, RemotePeer * onlypeer=nullptr);


    // danger
    foleys::LevelMeterSource * getRemotePeerRecvMeterSource(int index);
    foleys::LevelMeterSource * getRemotePeerSendMeterSource(int index);
    
    void setRemotePeerConnected(int index, bool active);
    bool getRemotePeerConnected(int index) const;
    
    bool getRemotePeerAddressInfo(int index, String & rethost, int & retport) const;

    bool getPatchMatrixValue(int srcindex, int destindex) const;
    void setPatchMatrixValue(int srcindex, int destindex, bool value);

    int getActiveSendChannelCount() const { return mActiveSendChannels; }

    foleys::LevelMeterSource & getInputMeterSource() { return inputMeterSource; }
    foleys::LevelMeterSource & getPostInputMeterSource() { return postinputMeterSource; }
    foleys::LevelMeterSource & getSendMeterSource() { return sendMeterSource; }
    foleys::LevelMeterSource & getOutputMeterSource() { return outputMeterSource; }

    foleys::LevelMeterSource & getFilePlaybackMeterSource() { return filePlaybackMeterSource; }
    foleys::LevelMeterSource & getMetronomeMeterSource() { return metMeterSource; }

    bool isAnythingRoutedToPeer(int index) const;
    
    bool isAnythingSoloed() const { return mAnythingSoloed.get(); }
    
    // IP block list
    bool isAddressBlocked(const String & ipaddr) const;
    void addBlockedAddress(const String & ipaddr);
    void removeBlockedAddress(const String & ipaddr);
    StringArray getAllBlockedAddresses() const;
    
    class ClientListener {
    public:
        virtual ~ClientListener() {}
        virtual void aooClientConnected(SonobusAudioProcessor *comp, bool success, const String & errmesg="") {}
        virtual void aooClientDisconnected(SonobusAudioProcessor *comp, bool success, const String & errmesg="") {}
        virtual void aooClientLoginResult(SonobusAudioProcessor *comp, bool success, const String & errmesg="") {}
        virtual void aooClientGroupJoined(SonobusAudioProcessor *comp, bool success, const String & group,  const String & errmesg="") {}
        virtual void aooClientGroupLeft(SonobusAudioProcessor *comp, bool success, const String & group, const String & errmesg="") {}
        virtual void aooClientPublicGroupModified(SonobusAudioProcessor *comp, const String & group, int count, const String & errmesg="") {}
        virtual void aooClientPublicGroupDeleted(SonobusAudioProcessor *comp, const String & group,  const String & errmesg="") {}
        virtual void aooClientPeerPendingJoin(SonobusAudioProcessor *comp, const String & group, const String & user) {}
        virtual void aooClientPeerJoined(SonobusAudioProcessor *comp, const String & group, const String & user) {}
        virtual void aooClientPeerJoinFailed(SonobusAudioProcessor *comp, const String & group, const String & user) {}
        virtual void aooClientPeerJoinBlocked(SonobusAudioProcessor *comp, const String & group, const String & user, const String & address, int port) {}
        virtual void aooClientPeerLeft(SonobusAudioProcessor *comp, const String & group, const String & user) {}
        virtual void aooClientError(SonobusAudioProcessor *comp, const String & errmesg) {}
        virtual void aooClientPeerChangedState(SonobusAudioProcessor *comp, const String & mesg) {}
        virtual void sbChatEventReceived(SonobusAudioProcessor *comp, const SBChatEvent & chatevent) {}
        virtual void peerRequestedLatencyMatch(SonobusAudioProcessor *comp, const String & username, float latency) {}
        virtual void peerBlockedInfoChanged(SonobusAudioProcessor *comp, const String & username, bool blocked) {}
        virtual void peerSuggestedNewGroup(SonobusAudioProcessor *comp, const String & username, const String & newgroup, const String & grouppass, bool isPublic, const StringArray & others) {}
    };
    
    void addClientListener(ClientListener * l) {
        clientListeners.add(l);
    }
    void removeClientListener(ClientListener * l) {
        clientListeners.remove(l);
    }
    
    // effects
    // TW266: an EQ on the whole mix you hear (main output, before the main volume). Not sent to anyone, not in recordings.
    void setMainEqParams (const TwEq::Params & params);       // 10-band graphic EQ (saved with the settings)
    TwEq::Params getMainEqParams() const;
    bool getMainEqEnabled() const { return mMainEqEnabled.load(); }
    void setMainEqSlidersShown (bool yes) { mState.state.setProperty("twMainEqOpen", yes, nullptr); }   // FX panel: EQ sliders shown or folded (remembered)
    bool getMainEqSlidersShown() const { return (bool) mState.state.getProperty("twMainEqOpen", false); }
    // your own saved EQ presets (name -> settings), kept with the settings
    StringArray getMainEqPresetNames() const;
    bool getMainEqPreset (const String & name, TwEq::Params & into) const;
    void saveMainEqPreset (const String & name, const TwEq::Params & p);
    void deleteMainEqPreset (const String & name);

    void setMainReverbEnabled(bool flag);
    bool getMainReverbEnabled() const { return mMainReverbEnabled.get(); }
    void  setMainReverbDryLevel(float level);
    float getMainReverbDryLevel() const;
    void  setMainReverbWetLevel(float level);
    float getMainReverbWetLevel() const { return mMainReverbLevel.get(); }
    void  setMainReverbSize(float value);
    float getMainReverbSize() const { return mMainReverbSize.get(); }
    void  setMainReverbPreDelay(float valuemsec);
    float getMainReverbPreDelay() const { return mMainReverbPreDelay.get(); }
    void setMainReverbModel(ReverbModel flag);
    ReverbModel getMainReverbModel() const { return (ReverbModel) mMainReverbModel.get(); }

    void  setInputReverbWetLevel(float level);
    float getInputReverbWetLevel() const { return mInputReverbLevel.get(); }
    void  setInputReverbSize(float value);
    float getInputReverbSize() const { return mInputReverbSize.get(); }
    void  setInputReverbPreDelay(float valuemsec);
    float getInputReverbPreDelay() const { return mInputReverbPreDelay.get(); }


    void setMetronomeMonitorDelayParams(SonoAudio::DelayParams & params);
    bool getMetronomeMonitorDelayParams(SonoAudio::DelayParams & retparams);
    void setMetronomeChannelDestStartAndCount(int start, int count);
    bool getMetronomeChannelDestStartAndCount(int & retstart, int & retcount);
    void setMetronomePan(float pan);
    float getMetronomePan() const;
    void setMetronomeGain(float gain);
    float getMetronomeGain() const;
    void setMetronomeMonitor(float mgain);
    float getMetronomeMonitor() const;


    void setFilePlaybackMonitorDelayParams(SonoAudio::DelayParams & params);
    bool getFilePlaybackMonitorDelayParams(SonoAudio::DelayParams & retparams);
    void setFilePlaybackDestStartAndCount(int start, int count);
    bool getFilePlaybackDestStartAndCount(int & retstart, int & retcount);
    void setFilePlaybackGain(float gain);
    float getFilePlaybackGain() const;
    void setFilePlaybackMonitor(float mgain);
    float getFilePlaybackMonitor() const;


    void setLinkMonitoringDelayTimes(bool flag) { mLinkMonitoringDelayTimes = flag; }
    bool getLinkMonitoringDelayTimes() const { return mLinkMonitoringDelayTimes; }

    double getMonitoringDelayTimeFromAvgPeerLatency(float scalar=1.0f);


    // recording stuff, if record options are RecordMixOnly, or RecordSelf  (only) the file refers to the name of the file
    //   otherwise it refers to a directory where the files will be recorded (and also the prefix for the recorded files)
    bool startRecordingToFile(const URL & recordLocation, const String & filename, URL & mainreturl, uint32 recordOptions=RecordDefaultOptions, RecordFileFormat fileformat=FileFormatDefault);
    bool stopRecordingToFile();
    bool isRecordingToFile();
    double getElapsedRecordTime() const { return mElapsedRecordSamples / getSampleRate(); }
    String getLastErrorMessage() const { return mLastError; }

    void setDefaultRecordingDirectory(const URL & recdir)  { mDefaultRecordDir = recdir; }
    URL getDefaultRecordingDirectory() const { return mDefaultRecordDir; }

    void setLastBrowseDirectory(String recdir)  { mLastBrowseDir = recdir; }
    String getLastBrowseDirectory() const { return mLastBrowseDir; }

    uint32 getDefaultRecordingOptions() const { return mDefaultRecordingOptions; }
    void setDefaultRecordingOptions(uint32 opts) { mDefaultRecordingOptions = opts; }

    RecordFileFormat getDefaultRecordingFormat() const { return mDefaultRecordingFormat; }
    void setDefaultRecordingFormat(RecordFileFormat fmt) { mDefaultRecordingFormat = fmt; }

    int getDefaultRecordingBitsPerSample() const { return mDefaultRecordingBitsPerSample; }
    void setDefaultRecordingBitsPerSample(int fmt) { mDefaultRecordingBitsPerSample = fmt; }

    bool getSelfRecordingPreFX() const { return mRecordInputPreFX; }
    void setSelfRecordingPreFX(bool flag) { mRecordInputPreFX = flag; }

    bool getSelfRecordingSilenceWhenMuted() const { return mRecordInputSilenceWhenMuted; }
    void setSelfRecordingSilenceWhenMuted(bool flag) { mRecordInputSilenceWhenMuted = flag; }

    bool getRecordFinishOpens() const { return mRecordFinishOpens; }
    void setRecordFinishOpens(bool flag) { mRecordFinishOpens = flag; }

    bool getReconnectAfterServerLoss() const { return mReconnectAfterServerLoss.get(); }
    void setReconnectAfterServerLoss(bool flag) { mReconnectAfterServerLoss = flag; }


    PeerDisplayMode getPeerDisplayMode() const { return mPeerDisplayMode; }
    void setPeerDisplayMode(PeerDisplayMode mode) { mPeerDisplayMode = mode; }

    // latency match stuff
    void beginLatencyMatchProcedure();
    bool isLatencyMatchProcedureReady();
    void sendLatencyMatchToAll(float latency);
    void getLatencyInfoList(Array<LatInfo> & retlist);
    void commitLatencyMatch(float latency);

    // invite peers to new group stuff
    void suggestNewGroupToPeers(const String & group, const String & groupPass, const StringArray & peernames, bool ispublic=false);

    void sendBlockedInfoMessage(EndpointState *endpoint, bool blocked);

    // playback stuff
    bool loadURLIntoTransport (const URL& audioURL);
    void clearTransportURL();
    URL getCurrentLoadedTransportURL () const { return mCurrTransportURL; }
    AudioTransportSource & getTransportSource() { return mTransportSource; }
    AudioFormatManager & getFormatManager() { return mFormatManager; }

    // chat
    bool sendChatEvent(const SBChatEvent & event);
    void setLastChatWidth(int width) { mLastChatWidth = width;}
    int getLastChatWidth() const { return mLastChatWidth; }
    void setLastChatShown(bool shown) { mLastChatShown = shown; }
    bool getLastChatShown() const { return mLastChatShown; }
    // SonobusTW: the Song requests panel (shares the chat's column) and where its divider sits (part of the height for requests)
    void setLastRequestsShown(bool shown) { mLastRequestsShown = shown; }
    bool getLastRequestsShown() const { return mLastRequestsShown; }
    void setRequestsSplit(float f) { mRequestsSplit = jlimit(0.1f, 0.9f, f); }
    float getRequestsSplit() const { return mRequestsSplit; }
    void setChatUseFixedWidthFont(bool shown) { mChatUseFixedWidthFont = shown; }
    bool getChatUseFixedWidthFont() const { return mChatUseFixedWidthFont; }
    void setChatFontSizeOffset(int offset) { mChatFontSizeOffset = offset;}
    int getChatFontSizeOffset() const { return mChatFontSizeOffset; }
    Array<SBChatEvent, CriticalSection> & getAllChatEvents() { return mAllChatEvents; }

    // soundboard
    void setLastSoundboardWidth(int width) { mLastSoundboardWidth = width; }
    int getLastSoundboardWidth() const { return mLastSoundboardWidth; }
    void setLastSoundboardShown(bool shown) { mLastSoundboardShown = shown; }
    bool getLastSoundboardShown() const { return mLastSoundboardShown; }
    SoundboardChannelProcessor* getSoundboardProcessor() { return soundboardChannelProcessor.get(); }

    void setLastPluginBounds(juce::Rectangle<int> bounds) { mPluginWindowWidth = bounds.getWidth(); mPluginWindowHeight = bounds.getHeight();}
    juce::Rectangle<int> getLastPluginBounds() const { return juce::Rectangle<int>(0,0,mPluginWindowWidth, mPluginWindowHeight); }

    // support dir path
    File getSupportDir() const { return mSupportDir; }
    
    // language
    void setLanguageOverrideCode(const String & code) { mLangOverrideCode = code; }
    String getLanguageOverrideCode() const { return mLangOverrideCode; }

    void setUseUniversalFont(bool flag) { mUseUniversalFont = flag; }
    bool getUseUniversalFont() const { return mUseUniversalFont; }

private:
    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SonobusAudioProcessor)
    
    // TW267: a remembered player's channel-group settings, kept only as far as they're used (most players: 1 or 2).
    // It used to be two fixed lists of 64 (about 64 KB per remembered player, ~34 MB for 500 players).
    // Reading past the end gives the same default the fixed list had; writing grows it.
    struct LazyChanParams
    {
        explicit LazyChanParams (bool oneChannelEach_) : oneChannelEach(oneChannelEach_) {}
        SonoAudio::ChannelGroupParams & operator[] (int i) { while ((int) v.size() <= i) v.push_back(make((int) v.size())); return v[(size_t) i]; }
        SonoAudio::ChannelGroupParams operator[] (int i) const { return i < (int) v.size() ? v[(size_t) i] : make(i); }
    private:
        SonoAudio::ChannelGroupParams make (int i) const { SonoAudio::ChannelGroupParams p; if (oneChannelEach) { p.chanStartIndex = i; p.numChannels = 1; } return p; }
        bool oneChannelEach;
        std::vector<SonoAudio::ChannelGroupParams> v;
    };

    struct PeerStateCache
    {
        PeerStateCache();
        ValueTree getValueTree() const;
        void setFromValueTree(const ValueTree & val);

        String name;
        float netbuf = 10.0f;
        int   netbufauto;
        int   sendFormat = 8;   // SonobusTW: PCM 16 bit

        float mainGain = 1.0f;
        LazyChanParams channelGroupParams { true };        // TW267: was a fixed list of MAX_CHANGROUPS
        int numChanGroups = 1;
        LazyChanParams channelGroupMultiParams { false };  // TW267: was a fixed list of MAX_CHANGROUPS
        int numMultiChanGroups = 0;
        bool modifiedChanGroups = false;
        int orderPriority = -1;
        float sendDelayMs = 0.0f;
    };

    // key is peer name
    typedef std::map<String, PeerStateCache>  PeerStateCacheMap;



    
    void initializeAoo(int udpPort=0);
    void cleanupAoo();
    
    void doReceiveData();
    void doSendData();
    void handleEvents();

    bool handleOtherMessage(EndpointState * endpoint, const char *msg, int32_t n);

    int32_t sendPeerMessage(RemotePeer * peer, const char *msg, int32_t n);

    // per-peer send delay helpers
    void ensureSendDelayBuffer(RemotePeer * peer);
    void processSendDelay(RemotePeer * peer, AudioBuffer<float> & buf, int numChannels, int numSamples);

    void handleRemotePeerInfoUpdate(RemotePeer * peer, const juce::var & infodata);
    void sendRemotePeerInfoUpdate(int peerindex = -1, RemotePeer * topeer = nullptr);

    // SonobusTW: copy of your country/instrument that the network thread can read safely
    void updateTwIdentityCache();
    CriticalSection mTwIdentityLock;
    String mTwCountryCache, mTwInstrumentCache, mTwInstrument2Cache;

    // SonobusTW Jamulus Mode: the settings it changed, to put back later
    struct JamPeerOrig { float bufferMs = 0.0f; int autoMode = 0; float sendDelayMs = 0.0f; };
    std::map<String, JamPeerOrig> mJamPeerOrig;          // by user name
    Array<SonoAudio::DelayParams> mJamInputMonOrig;      // per input group
    SonoAudio::DelayParams mJamMetMonOrig, mJamFileMonOrig;
    float mJamDryOrig = 0.0f;
    bool  mJamActive = false;
    float mJamTargetMs = 0.0f;
    float mJamNeedForSend = 0.0f;   // what we tell others (0 = off); guarded by mTwIdentityLock
    JamSelection mJamSel;           // YOUR "delay set by" vote (also sent to others)
    JamSelection mJamEffSel;        // what the group uses after counting votes
    float mJamVolunteerMs = 0.0f;   // extra delay WE volunteer (0 = not volunteering); sent to others
    var   mJamMyPaths;              // { name: ms } our connection to each person; sent to others
    float mJamMySelfMin = 0.0f;     // least delay we can hear ourselves with; sent to others
    float mJamSelfMs = 0.0f;        // when we hear ourselves (2 x our share)
    float mJamR = 0.0f;             // current reduction of the non-volunteers' share
    // for the slider preview: what R could reach if WE volunteered (cap), and our slowest path to non-volunteers
    float mJamVolCap = 0.0f, mJamVolSlack = 0.0f, mJamMyBase = 0.0f;
    bool mJamCanVolunteer = false;
    float mJamRPrev = 0.0f;
    Array<JamVoteInfo> mJamVotes;   // current proposals with their voters
    String mJamSelNote;
    String mJamHub, mJamDefaultHub, mJamHubPrev;
    Array<JamLatencyRow> mJamLatencies;   // "Show player latencies"
    bool mJamVirtual = false, mJamVirtualPrev = false;
    void saveJamOriginals();       // remember your monitor settings (Jamulus Mode / Leader mode)
    void restoreJamOriginals();    // put back everything remembered
    void applyLeaderMode (bool force, String * summary);
    bool mLeadActive = false;
    String mLeadName;
    LeadStatus mLeadStatus;
    std::map<String, float> mLeadAdj;      // your own Send Delay changes per person (ms)
    std::map<String, float> mLeadLastSd;   // the Send Delay we last left in place
    std::set<String> mLeadManual;          // people you Reset to manual while following
    std::set<String> mLeadBufTouched;      // people whose listening buffer we padded (estimated)
    std::map<String, int> mLeadPending;    // how many checks in a row a setting has been off by a real amount
    void applyEarSync (bool force);
    struct EarPeerOrig { float bufferMs = 0.0f; int autoMode = 0; };
    std::map<String, EarPeerOrig> mEarOrig;   // by user name
    bool mEarActive = false;
    EarStatus mEarStatus;
    var mTwDirPaths;               // { name: [in, out] } ms, what we measure; sent as "twjd"
    int64 mTwJoinMs = 0;            // when we joined the current room (wall clock, sent as "twjoin")
    String mChartVote;              // TW252: who we vote for as chart leader ("" = none, sent as "twclv"; TW264: up to 3, one per line, all in "twclv3")
    int64 mChartVoteVer = 0;        //        when we voted (sent as "twclt")
    String mChartLeaderLast;        //        (for the test log: who it was last time)
    struct ChartPerson { String name; double joinMs = 0.0; String vote; int64 ver = 0; };
    Array<ChartPerson> chartPeople() const;   // you + people here who know about chart leaders
    // room limit
    int mRoomLimitShared = 0;        // what we share as "twlim" (only when we created the room)
    int mRoomLimitInUse = 0;
    bool mRoomLimitMine = false, mRoomLimitDecided = false, mRoomLimitSelfHeld = false;
    String mRoomLimitGroup;          // the room the state below belongs to
    double mRoomLimitJoinedAt = 0.0; // (ms counter) when we joined it
    std::map<String, int64> mRoomLimitFirstSeen;   // when we first saw each person (for people without SonobusTW)
    std::set<String> mRoomLimitHeld;
    StringArray mRoomLimitHeldNames;
    std::map<String, int> mRoomLimitWaitPos;  // place in line of each person waiting
    int mRoomLimitSelfPos = 0;
    bool mRoomLimitOff = false;      // turned off for good in this room (someone without SonobusTW joined)
    String mRoomLimitOffBy;          // who that was ("a, b"); shared as "twlimoff"
    int mRoomLimitOffFrom = 0;       // the limit it was
    bool mRoomLimitOffNotice = false;

    // Now Playing song card
    bool handleSongChat (const String & group, const String & from, const StringArray & tags);
    bool songChatIsDriveFolder (const StringArray & tags) const;   // TW184
    bool handleSongRequestChat (const String & from, const StringArray & tags);   // TW190
    void handleRequestHostChat (const String & from, const StringArray & tags);   // TW193
    void sendRequestHost (const StringArray & to, bool on);                       // TW193
    void removeSongRequest (const String & title, bool called);                    // TW190: it was called / taken off
    void shareRequestList (const std::map<String, double> & seen, double now);    // TW194
    void addSongToLogAndHistory (const SongCard & card);
    void loadSongHistory();
    void saveSongHistory();
    CriticalSection mSongLock;
    SongCard mSongNow, mSongLastStopped;
    std::atomic<bool> mChartPopUps { false };   // TW317
    StringArray mSongTrusted;                  // TW317 (under mSongLock)
    SongCard mSongNote;                        // TW317 (under mSongLock)
    std::atomic<int> mSongNoteChanges { 0 }, mPopUpChanges { 0 };
    std::atomic<int64> mSongNoOpenAt { 0 };
    void applySongCard (const SongCard & card, const String & group);   // TW317: a received song becomes the card
    void songPeerLeft (const String & name);                            // TW317
    Array<SongCard> mSongLog, mSongHistory;
    bool mSongHistoryLoaded = false, mSongHistoryDirty = false;
    Array<SongCard> mSetList;              // TW270
    bool mSetListLoaded = false;
    std::atomic<int> mSetListChanges { 0 };
    void loadSetList();
    void saveSetList();
    bool crossOffSetList (const String & title);
    StringArray mSongPendingLogLines;
    String mSongGroup;
    std::set<String> mSongSentTo;
    std::map<String, double> mSongPeerSeenAt;
    std::atomic<int> mSongChanges { 0 };
    std::atomic<int> mSongWheelChanges { 0 };
    String mSongWheelJson;
    Array<SongRequest> mSongRequests;            // TW190 (the leader's list; cleared when the app closes)
    std::atomic<int> mSongRequestChanges { 0 };
    std::atomic<bool> mTakingRequests { false };   // TW193
    String mRequestHost;                           // TW193: who's taking requests (announced by them)
    std::set<String> mRequestHostSentTo;           // TW193: who we've told that we're taking requests
    std::set<String> mReqListSentTo;               // TW194: who we've sent the request list to

    CriticalSection mRecentVisitorsLock;
    std::map<String, double> mRecentVisitors;   // brief "who's here" visitors (name -> when we noticed)
    float mJamMyNeedMs = 0.0f;      // the delay WE need (our slowest path)
    int   mJamSharedCount = 0;
    void applyJamulusMode (bool force, String * summary);
    void saveJamulusMarker();                // remembers the originals in the saved settings
    void restoreJamulusLeftoversFromState(); // at startup: undo a Jamulus Mode left on at quit
    void twMovePcmDefault(bool withCache);   // TW129: once, the old 96 kbps default (and people saved at it) -> PCM 16 bit


    void handlePingEvent(EndpointState * endpoint, uint64_t tt1, uint64_t tt2, uint64_t tt3);

    void sendPingEvent(RemotePeer * peer);

    void updateSafetyMuting(RemotePeer * peer);

    void setupSourceFormat(RemotePeer * peer, aoo::isource * source, bool latencymode=false);
    bool formatInfoToAooFormat(const AudioCodecFormatInfo & info, int channels, aoo_format_storage & retformat);

    void setupSourceUserFormat(RemotePeer * peer, aoo::isource * source);

    
    RemotePeer *  findRemotePeer(EndpointState * endpoint, int32_t ourId);
    RemotePeer *  findRemotePeerByEchoId(EndpointState * endpoint, int32_t echoId);
    RemotePeer *  findRemotePeerByLatencyId(EndpointState * endpoint, int32_t latId);
    RemotePeer *  findRemotePeerByRemoteSourceId(EndpointState * endpoint, int32_t sourceId);
    RemotePeer *  findRemotePeerByRemoteSinkId(EndpointState * endpoint, int32_t sinkId);
    RemotePeer *  doAddRemotePeerIfNecessary(EndpointState * endpoint, int32_t ourId=AOO_ID_NONE, const String & username={}, const String & groupname={});
    bool doRemoveRemotePeerIfNecessary(EndpointState * endpoint, int32_t ourId);
    
    bool removeAllRemotePeersWithEndpoint(EndpointState * endpoint);

    void adjustRemoteSendMatrix(int index, bool removed);

    void commitCompressorParams(RemotePeer * peer, int changroup);
    void commitInputCompressorParams(int changroup);

    //void commitExpanderParams(RemotePeer * peer);
    void commitInputExpanderParams(int changroup);
    void commitInputLimiterParams(int changroup);

    void commitInputEqParams(int changroup);
    void commitInputMonitoringParams(int changroup);

    void updateDynamicResampling();

    void updateRemotePeerSendChannels(int index, RemotePeer * remote);

    void setupSourceFormatsForAll();
    ValueTree getSendUserFormatLayoutTree();

    void applyLayoutFormatToPeer(RemotePeer * remote, const ValueTree & valtree);
    void restoreLayoutFormatForPeer(RemotePeer * remote, bool resetmulti=false);


    int connectRemotePeerRaw(void * sockaddr, const String & username = "", const String & groupname = "", bool reciprocate=true);

    int findFormatIndex(AudioCodecFormatCodec codec, int bitrate, int bitdepth);

    void ensureBuffers(int samples);

    void commitCacheForPeer(RemotePeer * peer);
    bool findAndLoadCacheForPeer(RemotePeer * peer);
    
    void loadPeerCacheFromState();
public:
    // TW147: "Copy setup from SonoBus" also copies the regular SonoBus's remembered per-person
    // settings (level, buffer, stereo/mono layout, their EQ / compressor...). Your SonobusTW
    // Send Delay for each person is kept, and 96 kbps sending becomes PCM as in TW132.
    // Returns how many people were copied.
    int copyPeopleFromState (const String & stateXml);
    String twPeerCacheSummary (const String & name) const;   // test copies
private:
    void storePeerCacheToState();

    void loadGlobalState();
    bool storeGlobalState();

    void handleLatInfo(const juce::var & obj);
    juce::var getAllLatInfo();
    void sendReqLatInfoToAll();

    void moveOldMisplacedFiles();
    
    bool reconnectToMostRecent();

    
    ListenerList<ClientListener> clientListeners;

    
    AudioSampleBuffer tempBuffer;
    AudioSampleBuffer mixBuffer;
    AudioSampleBuffer workBuffer;
    AudioSampleBuffer inputBuffer;
    AudioSampleBuffer monitorBuffer;
    AudioSampleBuffer sendWorkBuffer;
    AudioSampleBuffer inputPostBuffer;
    AudioSampleBuffer inputPreBuffer;
    AudioSampleBuffer fileBuffer;
    AudioSampleBuffer metBuffer;
    AudioSampleBuffer mainFxBuffer;
    // TW266: whole-mix EQ (see setMainEqParams)
    TwEq::Engine mMainEq;
    bool mMainEqReady = false;
    AudioSampleBuffer mMainEqBuffer;
    TwEq::Params mMainEqPending;   // guarded by mMainEqLock; the audio thread takes it when mMainEqDirty
    SpinLock mMainEqLock;
    std::atomic<bool> mMainEqDirty { true };
    std::atomic<bool> mMainEqEnabled { false };
    bool mLastMainEqOn = false;
    void loadMainEqFromState();
    AudioSampleBuffer inputRevBuffer;
    AudioSampleBuffer silentBuffer; // only ever has one channel
    int mTempBufferSamples = 0;
    int mTempBufferChannels = 0;
    
    Atomic<float>   mInGain    { 1.0 };
    Atomic<float>   mInMonMonoPan    {   0.0 };
    Atomic<float>   mInMonPan1    {   -1.0 };
    Atomic<float>   mInMonPan2    {   1.0 };
    Atomic<float>   mDry    { 0.0 };
    Atomic<float>   mWet    {   1.0 };
    Atomic<double>   mBufferTime     { 0.001 };
    Atomic<double>   mMaxBufferTime     { 1.0 };
    Atomic<bool>   mMainSendMute    {   false };
    Atomic<bool>   mMainRecvMute    {   false };
    Atomic<bool>   mMainInMute    {   false };
    Atomic<bool>   mMainMonitorSolo    {   false };
    int mSongSearchList = 0;   // not saved: Ultimate Guitar each time SonobusTW starts
    Atomic<bool>   mMetEnabled  { false };
    Atomic<bool>   mSendMet  { false };
    Atomic<int>   mSendChannels  { 1 }; // 0 is match inputs, 1 is 1, etc
    Atomic<float>   mMetGain    { 0.5f };
    Atomic<double>   mMetTempo    { 100.0f };
    Atomic<bool>   mSendPlaybackAudio  { false };
    Atomic<bool>   mSendSoundboardAudio  { false };
    Atomic<bool>   mHearLatencyTest  { false };
    Atomic<bool>   mMetIsRecorded  { true };
    Atomic<bool>   mMainReverbEnabled  { false };
    Atomic<float>   mMainReverbLevel  { 1.0f };
    Atomic<float>   mMainReverbSize  { 0.15f };
    Atomic<float>   mMainReverbDamping  { 0.5f };
    Atomic<float>   mMainReverbPreDelay  { 20.0f }; // ms
    Atomic<int>   mMainReverbModel  { ReverbModelMVerb };
    Atomic<bool>   mDynamicResampling  { false };
    Atomic<bool>   mAutoReconnectLast  { false };
    Atomic<float>   mDefUserLevel    { 1.0f };
    Atomic<bool>   mSyncMetToHost  { false };
    Atomic<bool>   mSyncMetStartToPlayback  { false };
    Atomic<bool>   mReconnectAfterServerLoss  { true };

    Atomic<float>   mInputReverbLevel  { 1.0f };
    Atomic<float>   mInputReverbSize  { 0.15f };
    Atomic<float>   mInputReverbDamping  { 0.5f };
    Atomic<float>   mInputReverbPreDelay  { 20.0f }; // ms

    float mLastInputGain    = 0.0f;
    float mLastDry    = 0.0f;
    float mLastWet    = 0.0f;
    float mLastInMonMonoPan = 0.0f;
    float mLastInMonPan1 = -1.0f;
    float mLastInMonPan2 = 1.0f;
    bool mLastMetEnabled = false;
    bool mLastMainReverbEnabled = false;
    bool mReverbParamsChanged = false;
    bool mLastHasMainFx = false;
    bool mLastInputReverbEnabled = false;
    bool mFreshInit = true;
    
    Atomic<bool>   mAnythingSoloed  { false };


    int defaultAutoNetbufMode = AutoNetBufferModeAutoFull;
    
    bool mChangingDefaultAudioCodecChangesAll = false;
    bool mChangingDefaultRecvAudioCodecChangesAll = false;

    RangedAudioParameter * mDefaultAutoNetbufModeParam;
    RangedAudioParameter * mTempoParameter;

    int mUseSpecificUdpPort = 0;

    bool mLinkMonitoringDelayTimes = true;

    // acceptable limit for drop rate in dropinstance/second
    // above which it will adjust the jitter buffer in Auto modes
    float mAutoresizeDropRateThresh = 0.5f;

    bool hasInitializedInMonPanners = false;
    
    int maxBlockSize = 4096;

    int mSinkBlocksize = 1024;
    int mSourceBlocksize = 1024;
    
    int currSamplesPerBlock = 256;
    int lastSamplesPerBlock = 256;

    int blocksizeCounter = -1;
    Atomic<bool> mNeedsSampleSetup  { false };

    float meterRmsWindow = 0.0f;
    
    int lastInputChannels = 0;
    int lastOutputChannels = 0;

    int mLastChatWidth = 250;
    bool mLastChatShown = false;
    bool mLastRequestsShown = false;
    float mRequestsSplit = 0.4f;
    bool mChatUseFixedWidthFont = false;
    int mChatFontSizeOffset = 0;
    // chat message storage, thread-safe
    SBChatEventList mAllChatEvents;

    int mLastSoundboardWidth = 250;
    bool mLastSoundboardShown = false;

    int mPluginWindowWidth = 800;
    int mPluginWindowHeight = 600;


    int mActiveSendChannels = 0;

    PeerDisplayMode mPeerDisplayMode = PeerDisplayModeFull;
    
    PeerStateCacheMap mPeerStateCacheMap;
    bool mBigRoomActive = false;   // TW268
    
    // top level meter sources
    foleys::LevelMeterSource inputMeterSource;
    foleys::LevelMeterSource postinputMeterSource;
    foleys::LevelMeterSource sendMeterSource;
    foleys::LevelMeterSource outputMeterSource;
    foleys::LevelMeterSource filePlaybackMeterSource;
    foleys::LevelMeterSource metMeterSource;

    // AOO stuff
    aoo::isource::pointer mAooDummySource;

    aoo::net::iserver::pointer mAooServer;
    aoo::net::iclient::pointer mAooClient;

    std::unique_ptr<EndpointState> mServerEndpoint;
    
    bool mAutoconnectGroupPeers = true;
    bool mIsConnectedToServer = false;
    String mCurrentJoinedGroup;
    double mSessionConnectionStamp = 0.0;
    bool mWatchPublicGroups = false;
    String mCurrentUsername;

    double mPrevSampleRate = 0.0;
    Atomic<bool> mPendingUnmute {false}; // jlc
    uint32 mPendingUnmuteAtStamp = 0;

    // we will add sinks for any peer we invite, as part of a RemoteSource
    
    
    std::unique_ptr<DatagramSocket> mUdpSocket;
    int mUdpLocalPort;
    IPAddress mLocalIPAddress;
    
    class SendThread;
    class RecvThread;
    class EventThread;
    class ServerThread;
    class ClientThread;
    
    CriticalSection  mEndpointsLock;
    ReadWriteLock    mCoreLock;
    CriticalSection  mClientLock;
    CriticalSection  mSourceFormatLock;

    OwnedArray<EndpointState> mEndpoints;
    
    OwnedArray<RemotePeer> mRemotePeers;


    Array<AooServerConnectionInfo> mRecentConnectionInfos;
    CriticalSection  mRecentsLock;
    
    AooServerConnectionInfo mPendingReconnectInfo;
    bool mPendingReconnect = false;
    bool mRecoveringFromServerLoss = false;
    
    class ServerReconnectTimer : public Timer
    {
    public:
        ServerReconnectTimer(SonobusAudioProcessor & proc) : processor(proc) {
        }
        
        void timerCallback() override;
        
        SonobusAudioProcessor & processor;
    };

    ServerReconnectTimer mReconnectTimer;
    
    CriticalSection  mRemotesLock;

    std::map<String,AooPublicGroupInfo> mPublicGroupInfos;
    CriticalSection  mPublicGroupsLock;

    
    
    Array<AudioCodecFormatInfo> mAudioFormats;
    int mDefaultAudioFormatIndex = 8;   // SonobusTW: PCM 16 bit (SonoBus: 4 = 96 kbps/ch Opus)
    
    RangedAudioParameter * mDefaultAudioFormatParam;




    CriticalSection  mLatInfoLock;
    Array<LatInfo> mLatInfoList;


    void initFormats();
    
    bool mRemoteSendMatrix[MAX_PEERS][MAX_PEERS];
    
    
    void notifySendThread() {
        mNeedSendSentinel += 1;
        mSendWaitable.signal();
    }
    
    WaitableEvent  mSendWaitable;
    Atomic<int>   mNeedSendSentinel  { 0 };


    std::unique_ptr<SendThread> mSendThread;
    std::unique_ptr<RecvThread> mRecvThread;
    std::unique_ptr<EventThread> mEventThread;
    std::unique_ptr<ServerThread> mServerThread;
    std::unique_ptr<ClientThread> mClientThread;


    // Input channelgroups
    SonoAudio::ChannelGroup mInputChannelGroups[MAX_CHANGROUPS];
    int mInputChannelGroupCount = 0;

    // Effects
    std::unique_ptr<Reverb> mMainReverb;
    Reverb::Parameters mMainReverbParams;
    MVerbFloat mMReverb;
    zitaRev mZitaReverb;
    MapUI  mZitaControl;

    ReverbModel mLastReverbModel = ReverbModelMVerb;

    // input reverb
    MVerbFloat mInputReverb;


    // met and playback channel groups
    SonoAudio::ChannelGroup  mMetChannelGroup;
    SonoAudio::ChannelGroup  mFilePlaybackChannelGroup;

    float _lastfplaygain = 0.0f;

    // and a replicant one for recording purposes
    SonoAudio::ChannelGroup  mRecMetChannelGroup;
    SonoAudio::ChannelGroup  mRecFilePlaybackChannelGroup;

    
    // recording stuff
    
    uint32 mDefaultRecordingOptions = RecordMix;
    RecordFileFormat mDefaultRecordingFormat = FileFormatFLAC;
    int mDefaultRecordingBitsPerSample = 16;
    bool mRecordInputPreFX = true;
    bool mRecordInputSilenceWhenMuted = true;
    bool mRecordFinishOpens = true;
    URL mDefaultRecordDir;
    String mLastError;
    int mSelfRecordChannels = 2;
    int mActiveInputChannels = 2;
    String mLastBrowseDir;

    std::atomic<bool> writingPossible = { false };
    std::atomic<bool> userWritingPossible = { false };
    int totalRecordingChannels = 2;
    int64 mElapsedRecordSamples = 0;
    std::unique_ptr<TimeSliceThread> recordingThread;
    std::unique_ptr<AudioFormatWriter::ThreadedWriter> threadedMixWriter;
    std::unique_ptr<AudioFormatWriter::ThreadedWriter> threadedMixMinusWriter;
    OwnedArray<AudioFormatWriter::ThreadedWriter> threadedSelfWriters;
    int  mSelfRecordChans[MAX_CHANGROUPS] { 0 };

    CriticalSection writerLock;
    std::atomic<AudioFormatWriter::ThreadedWriter*> activeMixWriter { nullptr };
    std::atomic<AudioFormatWriter::ThreadedWriter*> activeMixMinusWriter { nullptr };
    std::atomic<AudioFormatWriter::ThreadedWriter*> activeSelfWriters[MAX_CHANGROUPS] { nullptr };

    // playing stuff
    AudioTransportSource mTransportSource;
    std::unique_ptr<AudioFormatReaderSource> mCurrentAudioFileSource;
    AudioFormatManager mFormatManager;
    TimeSliceThread mDiskThread  { "audio file reader" };
    URL mCurrTransportURL;
    bool mTransportWasPlaying = false;

    // soundboard
    std::unique_ptr<SoundboardChannelProcessor> soundboardChannelProcessor;

    // metronome
    std::unique_ptr<SonoAudio::Metronome> mMetronome;
   
    // misc
    bool mSliderSnapToMouse = true;
    bool mDisableKeyboardShortcuts = false;
    VideoLinkInfo mVideoLinkInfo;
    
    File mSupportDir;
    
    // global config
    ValueTree   mGlobalState;
    
    String mLangOverrideCode;
    bool mUseUniversalFont = false;

    // main state
    AudioProcessorValueTreeState mState;
    UndoManager                  mUndoManager;

};


inline bool operator==(const SonobusAudioProcessor::LatInfo& lhs, const SonobusAudioProcessor::LatInfo& rhs) {
    // compare all except timestamp
     return (lhs.sourceName == rhs.sourceName
             && lhs.destName == rhs.destName
             );
}

inline bool operator!=(const SonobusAudioProcessor::LatInfo& lhs, const SonobusAudioProcessor::LatInfo& rhs){ return !(lhs == rhs); }

inline bool operator<(const SonobusAudioProcessor::LatInfo& lhs, const SonobusAudioProcessor::LatInfo& rhs)
{
    // default sorting alpha
    return (lhs.sourceName.compareIgnoreCase(rhs.sourceName) < 0);
}
