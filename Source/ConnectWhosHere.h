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

    // your displayed name (from the Connect page), added to the end of messages you send
    std::function<String()> getMyName;

private:
    struct RoomResult {
        bool success = false;
        String error;
        Array<PeekClient::Result::Person> people;
        double checkedAtMs = 0.0;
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
    String msgStatus;            // "Sending to ..." / "Message delivered to ..." / "Couldn't send: ..."
    bool msgSending = false;
    double msgStatusAtMs = -1.0e9;
    std::unique_ptr<RowsModel> rowsModel;
    std::unique_ptr<ListBox> rowsList;
    Array<Row> rows;

    static constexpr double roomCooldownMs = 30000.0;
    static constexpr double checkAllCooldownMs = 120000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConnectWhosHere)
};
