// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: side panel listing the public groups (sessions) that are open,
// visible while you stay in your own session.

#pragma once

#include <JuceHeader.h>

#include "SonobusPluginProcessor.h"
#include "PeekClient.h"
#include "CountryList.h"
#include <map>

class SessionsView : public Component, public Timer
{
public:
    SessionsView(SonobusAudioProcessor & proc, AooServerConnectionInfo & connectInfo);
    ~SessionsView() override;

    void paint (Graphics &) override;
    void resized() override;
    void visibilityChanged() override;
    void timerCallback() override;

    // refresh the list from the processor (call when public groups change)
    void updateGroups();

    // called when the user confirms joining another group
    std::function<void(const String & groupName)> onJoinGroup;
    // called when the panel's close button is pressed
    std::function<void()> onCloseRequested;
    // a message you sent finished (sent or not): room, to whom, the text you typed, the outcome
    std::function<void(const String &, const String &, const String &, const PeekClient::Result &)> onMessageResult;
    // called when the panel is shown but we aren't connected to the server:
    // should connect (without joining a group) so the public list can be shown
    std::function<void()> onNeedServerConnection;

    // test copies (TW234): a picture of the "Who's here?" list with these people in it
    Image twTestPeoplePicture (const Array<PeekClient::Result::Person> & people, int width, int height);

private:
    class GroupsListModel : public ListBoxModel
    {
    public:
        explicit GroupsListModel(SessionsView & parent_);
        int getNumRows() override;
        void paintListBoxItem (int rowNumber, Graphics & g, int width, int height, bool rowIsSelected) override;
        void listBoxItemDoubleClicked (int rowNumber, const MouseEvent &) override;
        void returnKeyPressed (int rowNumber) override;
        void selectedRowsChanged (int lastRowSelected) override;
        String getNameForRow (int rowNumber) override;

        Array<AooPublicGroupInfo> groups;

    private:
        SessionsView & parent;
        Image groupImage;
        Image personImage;
    };

    // list of people found by "Who's here?" (flag, name, ping, location)
    class PeopleListModel : public ListBoxModel
    {
    public:
        explicit PeopleListModel(SessionsView & parent_) : parent(parent_) {}
        int getNumRows() override { return people.size(); }
        void paintListBoxItem (int rowNumber, Graphics & g, int width, int height, bool rowIsSelected) override;
        String getNameForRow (int rowNumber) override;
        void selectedRowsChanged (int lastRowSelected) override;
        void listBoxItemDoubleClicked (int rowNumber, const MouseEvent &) override;
        void returnKeyPressed (int rowNumber) override;
        String getTooltipForRow (int row) override
        {
            if (row >= 0 && row < people.size() && people.getReference(row).region.isNotEmpty()) {   // TW234
                const auto & p = people.getReference(row);
                String countryName = p.countryCode.toUpperCase();
                for (int i = 0; i < CountryFlags::numCountries; ++i)
                    if (countryName == CountryFlags::countryList[i].code) { countryName = CountryFlags::countryList[i].name; break; }
                return p.region + ", " + countryName + TRANS(" (guessed from their internet address)");
            }
            if (row >= 0 && row < people.size() && people.getReference(row).countryCode.length() == 2
                && people.getReference(row).countryCode != people.getReference(row).countryCode.toUpperCase())
                return TRANS("Flag guessed from their internet address (they didn't pick a country)");
            return {};
        }
        SessionsView & parent;

        Array<PeekClient::Result::Person> people;
        Array<float> roundTripMs;   // estimated total round trip per person (-1 unknown)
    };

    // estimated total round trip (ms) if you joined, SonoBus-style; -1 if unknown
    float estimateRoundTrip (const PeekClient::Result::Person & p) const;

    void askToJoin (int rowNumber);
    void updateStatusText();

    // "Who's here?" peeking
    String selectedGroupName() const;
    int selectedGroupCount() const;
    void startPeekForSelected();

    // sending a private message to someone found by "Who's here?"
    void askToMessage (int personRow);
    void sendMessage (const String & group, const String & toUser, const String & text);
    String messageSignature() const;   // "— from <your name> (in room ...)" added to messages
    void updateDetails();
    void updateDetailsSoon();   // updateDetails() after the current click is handled
    String defaultPeekName() const;

    SonobusAudioProcessor & processor;
    AooServerConnectionInfo & connectionInfo;

    GroupsListModel listModel;
    std::unique_ptr<Label> titleLabel;
    std::unique_ptr<Label> hintLabel;
    std::unique_ptr<Label> statusLabel;
    std::unique_ptr<TextButton> closeButton;
    std::unique_ptr<ListBox> listBox;

    std::unique_ptr<Label> peekNameLabel;
    std::unique_ptr<TextEditor> peekNameEditor;
    std::unique_ptr<Label> detailsTitleLabel;
    std::unique_ptr<TextButton> whoButton;
    std::unique_ptr<Label> peekResultLabel;    // status, e.g. "Checked 2 mins ago:"
    std::unique_ptr<ListBox> peopleListBox;
    std::unique_ptr<Label> peekCreditsLabel;   // ping/location notes and required credits
    std::unique_ptr<TextButton> messageButton;
    PeopleListModel peopleModel { *this };
    String shownPeopleKey;                     // which result the people list currently shows

    struct PeekInfo
    {
        bool success = false;
        StringArray users;
        Array<PeekClient::Result::Person> people;   // name, ping, approximate location
        String error;
        double checkedAtMs = 0.0;
    };
    std::map<String, PeekInfo> peekResults;   // by group name, kept while the app runs
    String peekingGroup;                      // group being checked right now
    PeekClient peekClient;

    // last message status per room, shown in place of the "Checked..." line for a while
    struct MessageStatus { String text; double atMs = 0.0; bool sending = false; int outcome = 0; };   // outcome: 1 sent, -1 not
    std::map<String, MessageStatus> messageStatus;   // by group name

    double shownSinceMs = 0.0;   // when the panel was last shown (to say "Looking..." at first)
    double connectRequestedMs = 0.0; // when we last asked to connect to the server (0 = not yet)
    String lastCurrentGroup;     // to redraw the highlight when you switch groups

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SessionsView)
};
