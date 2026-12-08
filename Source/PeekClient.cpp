// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: separate, audio-less "peek" connection. See PeekClient.h.

#include "PeekClient.h"
#include "Instruments.h"
#include "GeoLocator.h"

#include "aoo/aoo.h"
#include "aoo/aoo_net.h"
#include "aoo/aoo_net.hpp"
#include "oscpack/osc/OscOutboundPacketStream.h"
#include "oscpack/osc/OscReceivedElements.h"

#if JUCE_WINDOWS
#include <WinSock2.h>
#include <WS2tcpip.h>   // also defines socklen_t on Windows
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#endif

namespace {
    const int    overallTimeoutMs = 10000;  // give up if the server doesn't answer
    const double minCollectTimeMs = 1200.0; // stay at least this long collecting names
    const double maxCollectTimeMs = 3000.0; // ...and at most this long while pinging people
    const double pingIntervalMs   = 250.0;  // time between pings to the same person
    const int    pingsPerPerson   = 6;      // we keep the best (lowest) of these
    const int    repliesWanted    = 3;      // leave early once everyone answered this often

    // SonoBus's own ping messages: "/sb/ping" <timetag>, answered with
    // "/sb/pngack" <our timetag echoed> <their time>
    const char * const sbPingAddress    = "/sb/ping";
    const char * const sbPingAckAddress = "/sb/pngack";
    // ...and the info each SonoBus app sends to someone new in its room:
    // "/sb/pinfo" <blob: JSON {"inlat":ms, "outlat":ms, "jitbuf":ms, ...}>
    const char * const sbPeerInfoAddress = "/sb/pinfo";
    const int    maxNameAttempts  = 5;      // "Name", "Name 2", ... "Name 5"

    // message mode: SonoBus's chat message, sent straight to one person:
    // "/sb/chat" s:group s:from s:targets s:tags s:message (targets = their name -> private)
    const char * const sbChatAddress = "/sb/chat";
    const double msgMaxWaitMs   = 6000.0;   // give up if we can't reach them in this time
    const double msgLingerMs    = 500.0;    // stay this long after sending, then leave
    const double msgAckWaitMs   = 2500.0;   // ...or this long when they run SonobusTW (waiting for "received")
    const char * const twAckRequestTag = "twackreq";   // chat tags: please answer when you get it
    const char * const twAckTag        = "twack";      // chat tags: the answer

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
    return startJob(serverHost, serverPort, peekName, groupName, std::move(onDone),
                    callOnMessageThread, groupIsPublic, false, {}, {});
}

bool PeekClient::startMessage (const String & serverHost, int serverPort,
                               const String & peekName, const String & groupName,
                               const String & toUser, const String & messageText,
                               std::function<void(const Result &)> onDone,
                               bool callOnMessageThread,
                               bool groupIsPublic)
{
    if (toUser.trim().isEmpty() || messageText.trim().isEmpty()) return false;
    return startJob(serverHost, serverPort, peekName, groupName, std::move(onDone),
                    callOnMessageThread, groupIsPublic, true, toUser.trim(), messageText.trim());
}

bool PeekClient::startJob (const String & serverHost, int serverPort,
                           const String & peekName, const String & groupName,
                           std::function<void(const Result &)> onDone,
                           bool callOnMessageThread, bool groupIsPublic,
                           bool isMessage, const String & toUser, const String & messageText)
{
    if (busy.load() || isThreadRunning()) {
        return false;
    }
    // reap a previous (finished) thread
    stopThread(100);

    host = serverHost;
    port = serverPort;
    baseName = peekName.trim().isNotEmpty() ? peekName.trim() : String("SonobusTW");
    group = groupName;
    callback = std::move(onDone);
    resultOnMessageThread = callOnMessageThread;
    isPublic = groupIsPublic;
    messageMode = isMessage;
    msgTarget = toUser;
    msgText = messageText;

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

PeekClient::Result PeekClient::messageAndWait (const String & serverHost, int serverPort,
                                               const String & peekName, const String & groupName,
                                               const String & toUser, const String & messageText,
                                               bool groupIsPublic, int timeoutMs)
{
    PeekClient peeker;
    Result out;
    WaitableEvent done;

    out.error = "timed out";
    if (!peeker.startMessage(serverHost, serverPort, peekName, groupName, toUser, messageText, [&](const Result & r) {
        out = r;
        done.signal();
    }, false, groupIsPublic)) {
        out.error = "nothing to send";
        return out;
    }
    done.wait(timeoutMs);
    return out;
}

int32_t PeekClient::sendFunction (void * user, const char * data, int32_t size, void * addr)
{
    auto * self = static_cast<PeekClient*>(user);
    auto * sa = static_cast<const struct sockaddr *>(addr);
    if (!self->socket || !sa || sa->sa_family != AF_INET) return -1;

    return (int32_t) ::sendto(self->socket->getRawSocketHandle(), data, (int) size, 0, sa, (socklen_t) sizeof(struct sockaddr_in));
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
            // the server sends us everyone already in the group (PREJOIN); once the
            // direct connection to someone works we get JOIN with their address
            auto * e = (const aoonet_client_peer_event *) ev;
            if (e->result > 0 && e->user && e->group && group == String::fromUTF8(e->group)) {
                const String user = String::fromUTF8(e->user);
                result.users.addIfNotAlreadyThere(user);

                if (ev->type == AOONET_CLIENT_PEER_JOIN_EVENT && e->address && e->length > 0) {
                    auto & c = contacts[user];
                    c.addr.assign((const char *) e->address, (const char *) e->address + e->length);
                    char ipbuf[INET6_ADDRSTRLEN] = {0};
                    auto * sa = (const struct sockaddr *) e->address;
                    if (sa->sa_family == AF_INET)
                        inet_ntop(AF_INET, (void *) &((const struct sockaddr_in *) sa)->sin_addr, ipbuf, sizeof(ipbuf));
                    else if (sa->sa_family == AF_INET6)
                        inet_ntop(AF_INET6, (void *) &((const struct sockaddr_in6 *) sa)->sin6_addr, ipbuf, sizeof(ipbuf));
                    c.ipAddress = String(ipbuf);
                }
            }
            break;
        }
        case AOONET_CLIENT_PEER_LEAVE_EVENT:
        {
            auto * e = (const aoonet_client_peer_event *) ev;
            if (e->user && e->group && group == String::fromUTF8(e->group)) {
                result.users.removeString(String::fromUTF8(e->user));
                contacts.erase(String::fromUTF8(e->user));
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

void PeekClient::sendPings (double nowMs)
{
    for (auto & kv : contacts) {
        auto & c = kv.second;
        if (messageMode && kv.first != msgTarget) continue;   // message mode: only the one person
        if (c.addr.empty() || c.pingsSent >= pingsPerPerson) continue;
        if (c.pingsSent > 0 && nowMs - c.lastPingMs < pingIntervalMs) continue;

        char buf[256];
        osc::OutboundPacketStream msg(buf, sizeof(buf));
        // our own clock (microseconds) goes in the time tag; they send it straight back
        const auto sentUs = (osc::uint64) (nowMs * 1000.0);
        // "twvisit": SonobusTW in the room then sends us no audio (regular SonoBus ignores it)
        msg << osc::BeginMessage(sbPingAddress) << osc::TimeTag(sentUs) << "twvisit" << osc::EndMessage;

        ::sendto(socket->getRawSocketHandle(), msg.Data(), (int) msg.Size(), 0,
                 (const struct sockaddr *) c.addr.data(), (socklen_t) c.addr.size());
        c.pingsSent++;
        c.lastPingMs = nowMs;
    }
}

void PeekClient::handlePingAck (const char * data, int size, const void * fromAddr)
{
    try {
        osc::ReceivedPacket packet(data, size);
        if (!packet.IsMessage()) return;
        osc::ReceivedMessage message(packet);
        if (strcmp(message.AddressPattern(), sbPingAckAddress) != 0) return;

        auto it = message.ArgumentsBegin();
        const double sentMs = (double) (it->AsTimeTag()) / 1000.0;
        const double rtt = Time::getMillisecondCounterHiRes() - sentMs;
        if (rtt < 0.0 || rtt > 5000.0) return;

        if (auto * c = findContact(fromAddr)) {
            c->repliesReceived++;
            if (c->bestRttMs < 0.0 || rtt < c->bestRttMs) c->bestRttMs = rtt;
        }
    }
    catch (...) {
        // not a message we understand; ignore
    }
}

PeekClient::PeerContact * PeekClient::findContact (const void * fromAddr)
{
    // match a sender against the addresses we reached people at
    auto * from = (const struct sockaddr *) fromAddr;
    for (auto & kv : contacts) {
        auto & c = kv.second;
        if (c.addr.empty()) continue;
        auto * to = (const struct sockaddr *) c.addr.data();
        if (to->sa_family != from->sa_family) continue;
        if (to->sa_family == AF_INET) {
            auto * a = (const struct sockaddr_in *) to;
            auto * b = (const struct sockaddr_in *) from;
            if (a->sin_port == b->sin_port && a->sin_addr.s_addr == b->sin_addr.s_addr) return &c;
        } else if (to->sa_family == AF_INET6) {
            auto * a = (const struct sockaddr_in6 *) to;
            auto * b = (const struct sockaddr_in6 *) from;
            if (a->sin6_port == b->sin6_port && memcmp(&a->sin6_addr, &b->sin6_addr, sizeof(a->sin6_addr)) == 0) return &c;
        }
    }
    return nullptr;
}

void PeekClient::handlePeerInfo (const char * data, int size, const void * fromAddr)
{
    try {
        osc::ReceivedPacket packet(data, size);
        if (!packet.IsMessage()) return;
        osc::ReceivedMessage message(packet);
        if (strcmp(message.AddressPattern(), sbPeerInfoAddress) != 0) return;

        const void * blob = nullptr;
        osc::osc_bundle_element_size_t blobsize = 0;
        message.ArgumentsBegin()->AsBlob(blob, blobsize);
        if (!blob || blobsize <= 0 || blobsize > 4000) return;

        var info;
        if (JSON::parse(String::fromUTF8((const char *) blob, (int) blobsize), info).failed()) return;

        if (auto * c = findContact(fromAddr)) {
            auto num = [&info](const char * key) -> float {
                const var v = info.getProperty(key, var());
                return (v.isDouble() || v.isInt() || v.isInt64()) ? (float) (double) v : -1.0f;
            };
            c->inLatMs  = num("inlat");
            c->outLatMs = num("outlat");
            c->jitterMs = num("jitbuf");
            c->twCountry    = info.getProperty("twcc", "").toString().trim().toUpperCase().substring(0, 2);
            c->isTw         = info.hasProperty("twjoin");
            c->twJoinMs     = (double) info.getProperty("twjoin", 0.0);
            c->twLimit      = jlimit(0, 100, (int) info.getProperty("twlim", 0));
            c->twLimitOff   = info.getProperty("twlimoff", "").toString().isNotEmpty();
            c->twInstrument = Instruments::combine(info.getProperty("twinst", "").toString().trim().substring(0, 20),
                                                   info.getProperty("twinst2", "").toString().trim().substring(0, 20));
            c->haveInfo = true;
        }
    }
    catch (...) {
        // not a message we understand; ignore
    }
}

int PeekClient::Result::roomLimitOf (const Array<Person> & people)
{
    int limit = 0;
    double from = 0.0;
    for (auto & p : people) {
        if (p.twLimitOff) return 0;
        if (p.twLimit > 0 && p.twJoinMs > 0.0 && (limit == 0 || p.twJoinMs < from)) { limit = p.twLimit; from = p.twJoinMs; }
    }
    return limit;
}

String PeekClient::messageOutcomeText (const Result & res, const String & toUser)
{
    const String tick (CharPointer_UTF8("\xe2\x9c\x93 ")), cross (CharPointer_UTF8("\xe2\x9c\x97 "));
    if (!messageOutcomeOk(res)) return cross + TRANS("Couldn't send: ") + res.error;
    if (res.messageReceived) return tick + TRANS("Received by ") + toUser + TRANS("'s SonobusTW");
    if (res.recipientHasTw)  return tick + TRANS("Delivered to ") + toUser + TRANS(" (their SonobusTW didn't confirm)");
    return tick + TRANS("Delivered to ") + toUser;
}

void PeekClient::handleChatAck (const char * data, int size, const void * fromAddr)
{
    try {
        osc::ReceivedPacket packet(data, size);
        if (!packet.IsMessage()) return;
        osc::ReceivedMessage message(packet);
        if (strcmp(message.AddressPattern(), sbChatAddress) != 0) return;
        auto it = message.ArgumentsBegin();
        ++it; ++it; ++it;   // group, from, targets
        const String tags (CharPointer_UTF8((it++)->AsString()));
        if (!StringArray::fromTokens(tags, ",", "").contains(twAckTag)) return;
        auto f = contacts.find(msgTarget);
        if (f != contacts.end() && findContact(fromAddr) == &f->second) result.messageReceived = true;
    }
    catch (...) {
        // not a message we understand; ignore
    }
}

bool PeekClient::sendChatTo (const PeerContact & c)
{
    if (c.addr.empty()) return false;

    char buf[AOO_MAXPACKETSIZE];
    osc::OutboundPacketStream msg(buf, sizeof(buf));
    try {
        msg << osc::BeginMessage(sbChatAddress)
            << group.toRawUTF8()
            << currentName.toRawUTF8()   // who it's from (the name we logged in with)
            << msgTarget.toRawUTF8()     // only them -> shows as a private message
            << twAckRequestTag           // SonobusTW answers "received"; regular SonoBus ignores it
            << msgText.toRawUTF8()
            << osc::EndMessage;
    }
    catch (...) {
        return false;   // too long to fit in one packet
    }

    return ::sendto(socket->getRawSocketHandle(), msg.Data(), (int) msg.Size(), 0,
                    (const struct sockaddr *) c.addr.data(), (socklen_t) c.addr.size()) > 0;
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
    contacts.clear();
    currentName = baseName;
    msgSentAtMs = 0.0;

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
                auto n = ::recvfrom(socket->getRawSocketHandle(), buf, (int) sizeof(buf), 0, (struct sockaddr *) &from, &fromlen);
                int32_t type = 0;
                if (n > 0 && aoonet_parse_pattern(buf, (int32_t) n, &type) > 0
                    && (type == AOO_TYPE_CLIENT || type == AOO_TYPE_PEER)) {
                    cl->handle_message(buf, (int32_t) n, &from);
                }
                else if (n > 10 && memcmp(buf, sbPingAckAddress, strlen(sbPingAckAddress)) == 0) {
                    handlePingAck(buf, (int) n, &from);
                }
                else if (n > 10 && memcmp(buf, sbPeerInfoAddress, strlen(sbPeerInfoAddress)) == 0) {
                    handlePeerInfo(buf, (int) n, &from);
                }
                else if (n > 10 && memcmp(buf, sbChatAddress, strlen(sbChatAddress)) == 0) {
                    handleChatAck(buf, (int) n, &from);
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

            if (stage == Stage::Collecting && messageMode) {
                sendPings(now);
                const double inRoom = now - joinedAtMs;
                auto f = contacts.find(msgTarget);

                if (msgSentAtMs > 0.0) {
                    // their SonobusTW answers "received": wait a little for it
                    const bool tw = f != contacts.end() && f->second.isTw;
                    result.recipientHasTw = tw;
                    if (result.messageReceived || now - msgSentAtMs >= (tw ? msgAckWaitMs : msgLingerMs)) finish(true, {});
                }
                else if (f != contacts.end() && f->second.repliesReceived > 0) {
                    // they answered a ping, so the direct connection works both ways
                    if (sendChatTo(f->second)) {
                        result.messageSent = true;
                        msgSentAtMs = now;
                    } else {
                        finish(false, "the message couldn't be sent (too long?)");
                    }
                }
                else if (inRoom >= minCollectTimeMs && !result.users.contains(msgTarget)) {
                    finish(false, msgTarget + " isn't in that room");
                }
                else if (inRoom >= msgMaxWaitMs) {
                    finish(false, "couldn't reach " + msgTarget);
                }
            }
            else if (stage == Stage::Collecting) {
                sendPings(now);

                // leave once everyone has answered a few pings (after a minimum
                // time so the name list is complete), or after the maximum time
                bool allAnswered = true;
                for (auto & u : result.users) {
                    if (u == currentName) continue;
                    auto f = contacts.find(u);
                    if (f == contacts.end() || f->second.repliesReceived < repliesWanted || !f->second.haveInfo) { allAnswered = false; break; }
                }
                const double inRoom = now - joinedAtMs;
                if ((inRoom >= minCollectTimeMs && allAnswered) || inRoom >= maxCollectTimeMs) {
                    finish(true, {});
                }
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

    for (auto & u : result.users) {
        Result::Person p;
        p.name = u;
        auto f = contacts.find(u);
        if (f != contacts.end()) {
            p.pingMs = (float) f->second.bestRttMs;
            p.countryCode = f->second.twCountry;
            const auto loc = GeoLocator::lookup(f->second.ipAddress);
            if (p.countryCode.isEmpty())   // didn't pick one: guess offline from their address (lower case = guessed)
                p.countryCode = loc.countryCode.toLowerCase();
            if (p.countryCode.length() == 2 && p.countryCode.equalsIgnoreCase(loc.countryCode))
                p.region = loc.region;   // TW234: their state/province (only if it's the country of the flag)
            p.instrument = f->second.twInstrument;
            p.twLimit = f->second.twLimit;
            p.twLimitOff = f->second.twLimitOff;
            p.twJoinMs = f->second.twJoinMs;
            if (f->second.haveInfo) {
                p.remoteInLatMs  = f->second.inLatMs;
                p.remoteOutLatMs = f->second.outLatMs;
                p.remoteJitterMs = f->second.jitterMs;
            }
        }
        result.people.add(p);
    }
    contacts.clear();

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
