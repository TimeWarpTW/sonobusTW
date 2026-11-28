// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: separate, audio-less "peek" connection. See PeekClient.h.

#include "PeekClient.h"

#include "aoo/aoo.h"
#include "aoo/aoo_net.h"
#include "aoo/aoo_net.hpp"

#if JUCE_WINDOWS
#include <WinSock2.h>
#include <WS2tcpip.h>
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#endif

namespace {
    const int    overallTimeoutMs = 10000;  // give up if the server doesn't answer
    const double collectTimeMs    = 1200.0; // how long to stay in the group collecting names
    const int    maxNameAttempts  = 5;      // "Name", "Name 2", ... "Name 5"

    aoo::net::iclient * asClient (void * p) { return static_cast<aoo::net::iclient*>(p); }

    // same rule SonoBus uses when a name is taken: add or bump a trailing number
    String nextName (const String & name)
    {
        const int spacepos = name.lastIndexOf(" ");
        if (spacepos >= 0) {
            const int ival = name.substring(spacepos + 1).getIntValue();
            if (ival > 0) {
                return name.substring(0, spacepos) + " " + String(ival + 1);
            }
        }
        return name + " 2";
    }
}

PeekClient::PeekClient() : Thread("SonobusTWPeekThread"),
    alive(std::make_shared<std::atomic<bool>>(true))
{
}

PeekClient::~PeekClient()
{
    alive->store(false);
    signalThreadShouldExit();
    stopThread(4000);
}

bool PeekClient::startPeek (const String & serverHost, int serverPort,
                            const String & peekName, const String & groupName,
                            std::function<void(const Result &)> onDone,
                            bool callOnMessageThread,
                            bool groupIsPublic)
{
    if (busy.load() || isThreadRunning()) {
        return false;
    }
    // reap a previous (finished) thread
    stopThread(100);

    host = serverHost;
    port = serverPort;
    baseName = peekName.trim().isNotEmpty() ? peekName.trim() : String("SonobusTW peek");
    group = groupName;
    callback = std::move(onDone);
    resultOnMessageThread = callOnMessageThread;
    isPublic = groupIsPublic;

    busy = true;
    startThread(Thread::Priority::low); // low priority: never competes with audio/network threads
    return true;
}

PeekClient::Result PeekClient::peekAndWait (const String & serverHost, int serverPort,
                                            const String & peekName, const String & groupName,
                                            bool groupIsPublic, int timeoutMs)
{
    PeekClient peeker;
    Result out;
    WaitableEvent done;

    out.error = "timed out";
    peeker.startPeek(serverHost, serverPort, peekName, groupName, [&](const Result & r) {
        out = r;
        done.signal();
    }, false, groupIsPublic); // deliver on the peek thread: the caller is blocking here
    done.wait(timeoutMs);
    return out;
}

int32_t PeekClient::sendFunction (void * user, const char * data, int32_t size, void * addr)
{
    auto * self = static_cast<PeekClient*>(user);
    auto * sa = static_cast<const struct sockaddr *>(addr);
    if (!self->socket || !sa || sa->sa_family != AF_INET) return -1;

    return (int32_t) ::sendto(self->socket->getRawSocketHandle(), data, (size_t) size, 0, sa, sizeof(struct sockaddr_in));
}

int32_t PeekClient::eventHandler (void * user, const aoo_event ** events, int32_t n)
{
    auto * self = static_cast<PeekClient*>(user);
    for (int i = 0; i < n; ++i) {
        self->handleEvent(events[i]);
    }
    return 1;
}

void PeekClient::handleEvent (const aoo_event * ev)
{
    auto * cl = asClient(client);

    switch (ev->type)
    {
        case AOONET_CLIENT_CONNECT_EVENT:
        {
            auto * e = (const aoonet_client_event *) ev;
            if (stage != Stage::Connecting) break;

            if (e->result > 0) {
                result.nameUsed = currentName;
                stage = Stage::Joining;
                // public groups have no password
                cl->group_join(group.toRawUTF8(), "", isPublic);
            }
            else {
                const String err = String::fromUTF8(e->errormsg ? e->errormsg : "");
                // name already logged in: try "Name 2", "Name 3"...
                if (err.containsIgnoreCase("access denied") && ++nameAttempts < maxNameAttempts) {
                    // the library is still closing the failed login; retry shortly
                    currentName = nextName(currentName);
                    retryConnectAtMs = Time::getMillisecondCounterHiRes() + 500.0;
                } else {
                    finish(false, err.isNotEmpty() ? err : String("could not connect to server"));
                }
            }
            break;
        }
        case AOONET_CLIENT_GROUP_JOIN_EVENT:
        {
            auto * e = (const aoonet_client_group_event *) ev;
            if (stage != Stage::Joining) break;

            if (e->result > 0) {
                stage = Stage::Collecting;
                joinedAtMs = Time::getMillisecondCounterHiRes();
            } else {
                finish(false, String::fromUTF8(e->errormsg ? e->errormsg : "could not join group"));
            }
            break;
        }
        case AOONET_CLIENT_PEER_PREJOIN_EVENT:
        case AOONET_CLIENT_PEER_JOIN_EVENT:
        {
            // the server sends us everyone already in the group
            auto * e = (const aoonet_client_peer_event *) ev;
            if (e->result > 0 && e->user && e->group && group == String::fromUTF8(e->group)) {
                result.users.addIfNotAlreadyThere(String::fromUTF8(e->user));
            }
            break;
        }
        case AOONET_CLIENT_PEER_LEAVE_EVENT:
        {
            auto * e = (const aoonet_client_peer_event *) ev;
            if (e->user && e->group && group == String::fromUTF8(e->group)) {
                result.users.removeString(String::fromUTF8(e->user));
            }
            break;
        }
        case AOONET_CLIENT_DISCONNECT_EVENT:
        {
            // while logging in, a failed login also closes the connection; that's
            // handled by the retry / timeout, so only a later disconnect is an error
            if (stage == Stage::Joining || stage == Stage::Collecting) {
                auto * e = (const aoonet_client_event *) ev;
                finish(false, String::fromUTF8(e->errormsg && *e->errormsg ? e->errormsg : "disconnected"));
            }
            break;
        }
        default:
            break;
    }
}

void PeekClient::finish (bool success, const String & error)
{
    if (stage == Stage::Done) return;
    stage = Stage::Done;
    result.success = success;
    result.error = error;
}

void PeekClient::run()
{
    result = Result();
    result.group = group;
    stage = Stage::Connecting;
    nameAttempts = 0;
    retryConnectAtMs = 0.0;
    currentName = baseName;

    // 1) our own UDP socket, on a port the system picks (never the session's socket)
    socket = std::make_unique<DatagramSocket>();
    if (!socket->bindToPort(0)) {
        finish(false, "could not open a network port");
    }
    else {
        // 2) our own server client
        client = aoo::net::iclient::create(this, sendFunction, socket->getBoundPort());
        if (!client) {
            finish(false, "could not create peek client");
        }
    }

    if (client) {
        auto * cl = asClient(client);

        // the client's TCP connection to the server runs in its own (blocking) loop
        clientRunThread = std::make_unique<std::thread>([cl]() { cl->run(); });

        cl->connect(host.toRawUTF8(), port, currentName.toRawUTF8(), "");

        const double startMs = Time::getMillisecondCounterHiRes();
        char buf[AOO_MAXPACKETSIZE];

        while (stage != Stage::Done && !threadShouldExit()) {
            // incoming UDP for the client (server pings/replies, peer handshakes).
            // Anything else (e.g. audio someone tries to send us) is ignored.
            if (socket->waitUntilReady(true, 10) == 1) {
                struct sockaddr_storage from;
                socklen_t fromlen = sizeof(from);
                auto n = ::recvfrom(socket->getRawSocketHandle(), buf, sizeof(buf), 0, (struct sockaddr *) &from, &fromlen);
                int32_t type = 0;
                if (n > 0 && aoonet_parse_pattern(buf, (int32_t) n, &type) > 0
                    && (type == AOO_TYPE_CLIENT || type == AOO_TYPE_PEER)) {
                    cl->handle_message(buf, (int32_t) n, &from);
                }
            }

            cl->send();

            if (cl->events_available() > 0) {
                cl->handle_events(eventHandler, this);
            }

            const double now = Time::getMillisecondCounterHiRes();
            if (retryConnectAtMs > 0.0 && now >= retryConnectAtMs) {
                retryConnectAtMs = 0.0;
                cl->connect(host.toRawUTF8(), port, currentName.toRawUTF8(), "");
            }

            if (stage == Stage::Collecting && now - joinedAtMs >= collectTimeMs) {
                finish(true, {});
            }
            else if (now - startMs > overallTimeoutMs) {
                finish(false, "the server didn't answer in time");
            }
        }

        if (stage != Stage::Done) {
            finish(false, "cancelled");
        }

        // 3) leave and log out, then shut the client down
        cl->group_leave(group.toRawUTF8());
        cl->send();
        cl->disconnect();
        cl->send();
        cl->quit();
        if (clientRunThread && clientRunThread->joinable()) {
            clientRunThread->join();
        }
        clientRunThread.reset();
        aoo::net::iclient::destroy(cl);
        client = nullptr;
    }

    socket.reset();

    // don't list ourselves
    result.users.removeString(result.nameUsed);
    result.users.sortNatural();

    Result res = result;
    auto cb = callback;
    auto stillAlive = alive;
    busy = false;

    if (cb) {
        if (resultOnMessageThread && MessageManager::getInstanceWithoutCreating() != nullptr) {
            MessageManager::callAsync([cb, res, stillAlive]() {
                if (stillAlive->load()) cb(res);
            });
        } else {
            cb(res);
        }
    }
}
