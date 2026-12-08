// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: a separate, audio-less connection to the SonoBus connection server
// used only to "peek" at who is in a group: it logs in under its own name,
// joins the group, notes the names the server sends, then leaves and logs out.
// It has its own UDP socket and threads, so it never touches the main session.

#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <memory>
#include <thread>
#include <map>

class PeekClient : private Thread
{
public:
    struct Result
    {
        bool success = false;
        String group;
        String nameUsed;     // the peek name actually used (may have " 2" added)
        StringArray users;   // everyone the server said was in the group
        String error;        // set when success is false

        // per person: round-trip ping from us (-1 if they didn't answer) and an
        // (no location is worked out from anyone's internet address; country and
        // instrument are what SonobusTW users picked themselves, "" otherwise)
        // at (the address itself is not kept)
        struct Person {
            String name;
            float pingMs = -1.0f;
            String countryCode;   // e.g. "US", picked by them; "" if none / not SonobusTW
            String instrument;    // instrument id, e.g. "drums"; "" if none
            String region;        // TW234: their state/province, e.g. "Ohio", guessed from their internet
                                  // address; "" if unknown or they picked another country

            // what their SonoBus app reported about its own audio delays
            // (-1 if it didn't tell us in time)
            float remoteInLatMs  = -1.0f;   // their input (sound card) latency
            float remoteOutLatMs = -1.0f;   // their output latency
            float remoteJitterMs = -1.0f;   // their jitter buffer for audio from us

            // SonobusTW room limit info they shared
            int    twLimit = 0;        // the limit they set as the room's creator (0 = none)
            bool   twLimitOff = false; // they say the room's limit was turned off
            double twJoinMs = 0.0;     // when they joined (0 = unknown)
        };
        Array<Person> people;

        // SonobusTW room limit, from what people shared: the limit (0 = none / turned off),
        // and how many are waiting beyond it
        static int roomLimitOf (const Array<Person> & people);
        int roomLimit() const { return roomLimitOf(people); }

        // message mode only: true once the message went out to someone who
        // was answering our pings (so it very likely arrived)
        bool messageSent = false;
        // ...and their SonobusTW answered that it got it (regular SonoBus can't answer)
        bool messageReceived = false;
        bool recipientHasTw = false;
    };

    PeekClient();
    ~PeekClient() override;

    // short text for how a message went, e.g. "Received by Bob" / "Delivered to Bob" / "Couldn't send: ..."
    // (with a check mark or cross in front)
    static String messageOutcomeText (const Result & res, const String & toUser);
    static bool messageOutcomeOk (const Result & res) { return res.success && res.messageSent; }

    // Starts a peek in the background. onDone is called on the message thread
    // (or directly on the peek thread if callOnMessageThread is false).
    // Returns false if a peek is already running.
    bool startPeek (const String & serverHost, int serverPort,
                    const String & peekName, const String & groupName,
                    std::function<void(const Result &)> onDone,
                    bool callOnMessageThread = true,
                    bool groupIsPublic = true);

    // Message mode: joins the group the same way, but only reaches the one
    // person named toUser, sends them a private SonoBus chat message, then leaves.
    // The message shows up in their chat as a private message from peekName.
    bool startMessage (const String & serverHost, int serverPort,
                       const String & peekName, const String & groupName,
                       const String & toUser, const String & messageText,
                       std::function<void(const Result &)> onDone,
                       bool callOnMessageThread = true,
                       bool groupIsPublic = true);

    bool isBusy() const { return busy.load(); }

    // Blocking helper for command line testing: runs one peek and returns its result.
    static Result peekAndWait (const String & serverHost, int serverPort,
                               const String & peekName, const String & groupName,
                               bool groupIsPublic = true, int timeoutMs = 15000);
    static Result messageAndWait (const String & serverHost, int serverPort,
                                  const String & peekName, const String & groupName,
                                  const String & toUser, const String & messageText,
                                  bool groupIsPublic = true, int timeoutMs = 20000);

private:
    bool startJob (const String & serverHost, int serverPort,
                   const String & peekName, const String & groupName,
                   std::function<void(const Result &)> onDone,
                   bool callOnMessageThread, bool groupIsPublic,
                   bool isMessage, const String & toUser, const String & messageText);
    void run() override;

    static int32_t sendFunction (void * user, const char * data, int32_t size, void * addr);
    static int32_t eventHandler (void * user, const struct aoo_event ** events, int32_t n);
    void handleEvent (const struct aoo_event * ev);
    void sendPings (double nowMs);
    void handlePingAck (const char * data, int size, const void * fromAddr);
    void handlePeerInfo (const char * data, int size, const void * fromAddr);
    void handleChatAck (const char * data, int size, const void * fromAddr);
    struct PeerContact;
    PeerContact * findContact (const void * fromAddr);
    bool sendChatTo (const PeerContact & c);
    void finish (bool success, const String & error);

    // request (set before the thread starts)
    String host;
    int port = 0;
    String baseName;
    String group;
    std::function<void(const Result &)> callback;
    bool resultOnMessageThread = true;
    bool isPublic = true;   // the server refuses a "public" join of a private group
    bool messageMode = false;
    String msgTarget, msgText;
    double msgSentAtMs = 0.0;

    // working state (peek thread only)
    std::unique_ptr<DatagramSocket> socket;
    void * client = nullptr;        // aoo::net::iclient*, kept opaque here
    std::unique_ptr<std::thread> clientRunThread;
    enum class Stage { Connecting, Joining, Collecting, Done };
    Stage stage = Stage::Connecting;
    String currentName;
    int nameAttempts = 0;
    double joinedAtMs = 0.0;
    double retryConnectAtMs = 0.0;   // when to retry login with the next name

    // people we've reached directly, for pinging (peek thread only)
    struct PeerContact {
        std::vector<char> addr;      // raw sockaddr from the handshake
        int pingsSent = 0;
        int repliesReceived = 0;
        double lastPingMs = 0.0;
        double bestRttMs = -1.0;
        bool   haveInfo = false;
        float  inLatMs = -1.0f, outLatMs = -1.0f, jitterMs = -1.0f;
        String ipAddress;                 // only for the offline country guess
        String twCountry, twInstrument;   // twInstrument: "first,second" (Instruments::combine)
        bool   isTw = false;              // runs SonobusTW (can answer "received")
        int    twLimit = 0;
        bool   twLimitOff = false;
        double twJoinMs = 0.0;
    };
    std::map<String, PeerContact> contacts;   // by user name
    Result result;

    std::atomic<bool> busy { false };
    std::shared_ptr<std::atomic<bool>> alive;   // guards callbacks after destruction

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeekClient)
};
