// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: "Who's here?" on the Connect screen (Public Groups tab).
// Check one room (its "Who?" button in the room list) or all rooms at once
// ("Check all rooms", one after another), using your "Name shown in other rooms".
// Like the Open Sessions panel: SonobusTW briefly joins a room without audio and
// leaves about a second later; people there see that name join and leave.

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "PeekClient.h"

#include <map>

class ConnectWhosHere : public Component, private Timer
{
public:
    ConnectWhosHere (SonobusAudioProcessor & proc,
                     std::function<StringArray()> allPublicRooms,
                     std::function<String()> serverHost,
                     std::function<int()> serverPort);
    ~ConnectWhosHere() override;

    void resized() override;
    void paint (Graphics & g) override;

    // check one room (from its "Who?" button)
    void checkRoom (const String & group);

    // automatic check of every room (when the app opens / the PUBLIC GROUPS tab is shown),
    // if "Check all rooms automatically" is on. Lists younger than 2 minutes are kept.
    void autoCheckAll();
    bool isCheckingAll() const { return !queue.isEmpty() || peekingRoom.isNotEmpty(); }
    // TW258: is this room being checked right now, or waiting its turn in Check all rooms?
    bool isCheckingRoom (const String & room) const { return room.isNotEmpty() && (peekingRoom == room || queue.contains(room)); }
    // stop a Check all (the room being checked right now still finishes)
    void stopCheckAll() { queue.clear(); updateStatus(); }
    // called when a whole Check all has finished
    std::function<void()> onCheckAllFinished;
    // called after each room's check (and when a check starts)
    std::function<void()> onResultsChanged;
    // a message you sent finished (sent or not): room, to whom, the text you typed, the outcome
    std::function<void(const String &, const String &, const String &, const PeekClient::Result &)> onMessageResult;
    // for the room list: who was in a room at the last check ("" = not checked) and how long ago (s)
    String namesInRoom (const String & room, int & secondsAgo) const;
    // SonobusTW room limit at the last check, e.g. "3/6" or "6/6 + 2 waiting" ("" = no limit / not checked)
    String limitText (const String & room) const;
    static String limitText (int people, int limit);

    // your displayed name (from the Connect page), added to the end of messages you send
    std::function<String()> getMyName;

    // test copies (TW237): a picture of this list showing these people in one room
    Image twTestPicture (const String & room, const Array<PeekClient::Result::Person> & people, int width, int height);

private:
    struct RoomResult {
        bool success = false;
        String error;
        Array<PeekClient::Result::Person> people;
        double checkedAtMs = 0.0;
        int roomLimit() const { return PeekClient::Result::roomLimitOf(people); }
    };
    struct Row {
        bool header = false;
        String room;
        PeekClient::Result::Person person;
        float roundTripMs = -1.0f;
    };
    class RowsModel;

    void timerCallback() override;
    void checkAll();
    void startNextInQueue();
    void startPeekOf (const String & group);
    void rebuildRows();
    void updateStatus();
    String peekName();
    String defaultPeekName() const;
    float estimateRoundTrip (const PeekClient::Result::Person & p) const;
    // private message to the person in a row (briefly joins their room to deliver it)
    void askToMessage (int row);
    void sendMessage (const String & room, const String & toUser, const String & text);
    int selectedPersonRow() const;

    SonobusAudioProcessor & processor;
    std::function<StringArray()> getRooms;
    std::function<String()> getHost;
    std::function<int()> getPort;

    PeekClient peekClient;
    std::map<String, RoomResult> results;
    StringArray queue;           // rooms still to check in "Check all rooms"
    int queueTotal = 0;
    String peekingRoom;
    bool showAll = false;        // showing all rooms (after Check all) or just one
    String shownRoom;            // the one room shown
    double lastCheckAllMs = -1.0e9;

    std::unique_ptr<Label> nameLabel, statusLabel;
    std::unique_ptr<TextEditor> nameEditor;
    std::unique_ptr<TextButton> checkAllButton, messageButton;
    std::unique_ptr<ToggleButton> autoCheckToggle;
    std::unique_ptr<ToggleButton> startupCheckToggle;
    String msgStatus;            // "Sending to ..." / "Message delivered to ..." / "Couldn't send: ..."
    bool msgSending = false;
    int msgOutcome = 0;          // 1 = sent, -1 = couldn't send, 0 = sending / nothing
    double msgStatusAtMs = -1.0e9;
    std::unique_ptr<RowsModel> rowsModel;
    std::unique_ptr<ListBox> rowsList;
    Array<Row> rows;

    static constexpr double roomCooldownMs = 30000.0;    // each room is visited at most every 30 seconds
    static constexpr double checkAllCooldownMs = 180000.0;  // Check all at most every 3 minutes

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConnectWhosHere)
};
