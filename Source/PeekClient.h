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
    };

    PeekClient();
    ~PeekClient() override;

    // Starts a peek in the background. onDone is called on the message thread
    // (or directly on the peek thread if callOnMessageThread is false).
    // Returns false if a peek is already running.
    bool startPeek (const String & serverHost, int serverPort,
                    const String & peekName, const String & groupName,
                    std::function<void(const Result &)> onDone,
                    bool callOnMessageThread = true,
                    bool groupIsPublic = true);

    bool isBusy() const { return busy.load(); }

    // Blocking helper for command line testing: runs one peek and returns its result.
    static Result peekAndWait (const String & serverHost, int serverPort,
                               const String & peekName, const String & groupName,
                               bool groupIsPublic = true, int timeoutMs = 15000);

private:
    void run() override;

    static int32_t sendFunction (void * user, const char * data, int32_t size, void * addr);
    static int32_t eventHandler (void * user, const struct aoo_event ** events, int32_t n);
    void handleEvent (const struct aoo_event * ev);
    void finish (bool success, const String & error);

    // request (set before the thread starts)
    String host;
    int port = 0;
    String baseName;
    String group;
    std::function<void(const Result &)> callback;
    bool resultOnMessageThread = true;
    bool isPublic = true;   // the server refuses a "public" join of a private group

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
    Result result;

    std::atomic<bool> busy { false };
    std::shared_ptr<std::atomic<bool>> alive;   // guards callbacks after destruction

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeekClient)
};
