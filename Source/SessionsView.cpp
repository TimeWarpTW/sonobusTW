// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: side panel listing the public groups (sessions) that are open.

#include "SessionsView.h"
#include "GeoLocator.h"
#include "IdentityPicker.h"
#include "Instruments.h"
#include "TWTheme.h"

namespace {
    const Colour panelBgColour   (0xff141614);
    const Colour edgeColour      (0xff3a3a3a);
    const Colour currRowColour   (0xff1f3a26);   // dark green: the group you're in
    const Colour selRowColour    (0xff2a2a2a);
    const Colour accentColour    (0xff48f773);   // SonobusTW green

    const double peekCooldownMs  = 30000.0;      // don't re-check the same room within 30 s
    const double messageCooldownMs = 10000.0;    // at most one message into the same room per 10 s
    const int    maxMessageLength  = 500;

    String agoText (double sinceMs)
    {
        const int secs = (int) (sinceMs / 1000.0);
        if (secs < 10)   return TRANS("just now");
        if (secs < 60)   return String(secs) + TRANS(" sec ago");
        const int mins = secs / 60;
        if (mins < 60)   return String(mins) + (mins == 1 ? TRANS(" min ago") : TRANS(" mins ago"));
        return String(mins / 60) + TRANS(" hr ago");
    }
}

//==============================================================================
SessionsView::GroupsListModel::GroupsListModel(SessionsView & parent_) : parent(parent_)
{
    groupImage  = ImageCache::getFromMemory(BinaryData::people_png, BinaryData::people_pngSize);
    personImage = ImageCache::getFromMemory(BinaryData::person_png, BinaryData::person_pngSize);
}

int SessionsView::GroupsListModel::getNumRows()
{
    return groups.size();
}

void SessionsView::GroupsListModel::paintListBoxItem (int rowNumber, Graphics & g, int width, int height, bool rowIsSelected)
{
    if (rowNumber < 0 || rowNumber >= groups.size()) return;

    const auto & info = groups.getReference(rowNumber);
    const bool iscurr = parent.processor.isConnectedToServer()
                        && info.groupName == parent.processor.getCurrentJoinedGroup();

    if (iscurr) {
        g.fillAll(currRowColour);
    } else if (rowIsSelected) {
        g.fillAll(selRowColour);
    }

    g.setColour(edgeColour);
    g.drawLine(0, height - 0.5f, (float) width, height - 0.5f);

    const int iconsize = height / 2;
    const int pad = 6;

    // top line: group name
    g.drawImageWithin(groupImage, pad, 3, iconsize, iconsize, RectanglePlacement::centred, TwTheme::isLight());
    g.setColour (TwTheme::fixText(iscurr ? accentColour : Colours::whitesmoke));
    g.setFont(Font(15.0f));
    g.drawFittedText(info.groupName, pad + iconsize + 6, 2, width - iconsize - 2*pad - 6, height / 2,
                     Justification::centredLeft, 1);

    // bottom line: how many people, and whether you're in it
    String usertext;
    usertext << info.activeCount << (info.activeCount == 1 ? TRANS(" person") : TRANS(" people"));
    if (iscurr) {
        usertext << "  " << TRANS("(you're here)");
    }
    g.drawImageWithin(personImage, pad, height / 2, iconsize, iconsize - 3, RectanglePlacement::centred, TwTheme::isLight());
    g.setColour (TwTheme::fixText(Colours::whitesmoke.withAlpha(0.6f)));
    g.setFont(Font(13.0f));
    g.drawFittedText(usertext, pad + iconsize + 6, height / 2, width - iconsize - 2*pad - 6, height / 2 - 2,
                     Justification::centredLeft, 1);
}

void SessionsView::PeopleListModel::paintListBoxItem (int rowNumber, Graphics & g, int width, int height, bool rowIsSelected)
{
    if (rowNumber < 0 || rowNumber >= people.size()) return;
    const auto & p = people.getReference(rowNumber);

    if (rowIsSelected) g.fillAll(selRowColour);

    g.setColour(edgeColour.withAlpha(0.6f));
    g.drawLine(0, height - 0.5f, (float) width, height - 0.5f);

    const int pad = 6;
    const int line1 = height * 11 / 20;

    // estimated total round trip on the right of the first line, e.g. "≈ 52 ms"
    const float rtt = rowNumber < roundTripMs.size() ? roundTripMs[rowNumber] : -1.0f;
    String total;
    if (rtt < 0.0f) total = TRANS("no reply");
    else            total = String(CharPointer_UTF8("\xe2\x89\x88 ")) + String((int) std::lround(rtt)) + " ms";
    g.setFont(Font(14.0f, Font::bold));
    g.setColour (TwTheme::fixText(Colours::whitesmoke.withAlpha(0.85f)));
    const int pingW = 70;
    g.drawText(total, width - pingW - pad, 0, pingW, line1, Justification::centredRight, false);

    // their flag (if they use SonobusTW and picked one), the name, then their instrument icons
    const int flagW = IdentityBadge::paintFlag(g, juce::Rectangle<int>(pad, 0, 24, line1), p.countryCode);
    const int textX = pad + (flagW > 0 ? flagW + 2 : 0);
    const int iconsW = IdentityBadge::iconsWidth(Instruments::split(p.instrument).size());
    const Font nameFont (14.0f);
    const int maxTextW = width - textX - pingW - pad - 4 - iconsW;
    const int textW = jmin(maxTextW, (int) std::ceil(nameFont.getStringWidthFloat(p.name)));
    g.setFont(nameFont);
    g.setColour (TwTheme::fixText(Colours::whitesmoke));
    g.drawFittedText(p.name, textX, 0, maxTextW, line1, Justification::centredLeft, 1, 0.85f);
    if (iconsW > 0) IdentityBadge::paintIcons(g, juce::Rectangle<int>(textX + textW + 3, 0, iconsW, line1), p.instrument);

    // TW234: their state/province in small text under the flag, e.g. "OH", "ON", "Bavaria"
    int line2X = textX;
    if (flagW > 0 && p.region.isNotEmpty()) {
        const String shortName = GeoLocator::shortRegion(p.countryCode, p.region);
        const Font regionFont (10.5f, Font::bold);
        const int regionW = jmin(60, (int) std::ceil(regionFont.getStringWidthFloat(shortName)) + 1);
        g.setFont(regionFont);
        g.setColour (TwTheme::fixText(Colours::whitesmoke.withAlpha(0.8f)));
        g.drawFittedText(shortName, pad, line1 - 2, jmax(flagW - 2, regionW), height - line1, Justification::centredLeft, 1, 0.8f);
        line2X = jmax(textX, pad + regionW + 6);
    }

    // plain network ping on the second line, e.g. "ping 24 ms"
    String line2;
    if (p.pingMs >= 0.0f) {
        line2 << TRANS("ping ") << (p.pingMs < 1.0f ? String("<1") : String((int) std::lround(p.pingMs))) << " ms";
    } else {
        line2 = TRANS("no ping reply");
    }
    g.setFont(Font(12.0f));
    g.setColour (TwTheme::fixText(Colours::whitesmoke.withAlpha(0.55f)));
    g.drawFittedText(line2, line2X, line1 - 2, width - line2X - pad, height - line1, Justification::centredLeft, 1, 0.85f);
}

String SessionsView::PeopleListModel::getNameForRow (int rowNumber)
{
    if (rowNumber < 0 || rowNumber >= people.size()) return {};
    const auto & p = people.getReference(rowNumber);
    String s = p.name;
    const float rtt = rowNumber < roundTripMs.size() ? roundTripMs[rowNumber] : -1.0f;
    if (rtt >= 0.0f) s << ", " << TRANS("about ") << (int) std::lround(rtt) << TRANS(" ms round trip");
    if (p.pingMs >= 0.0f) s << ", " << TRANS("ping ") << (int) std::lround(p.pingMs) << " ms";
    return s;
}

void SessionsView::PeopleListModel::selectedRowsChanged (int)
{
    parent.updateDetailsSoon();   // enables the Message button
}

void SessionsView::PeopleListModel::listBoxItemDoubleClicked (int rowNumber, const MouseEvent &)
{
    parent.askToMessage(rowNumber);
}

void SessionsView::PeopleListModel::returnKeyPressed (int rowNumber)
{
    parent.askToMessage(rowNumber);
}

void SessionsView::GroupsListModel::listBoxItemDoubleClicked (int rowNumber, const MouseEvent &)
{
    parent.askToJoin(rowNumber);
}

void SessionsView::GroupsListModel::returnKeyPressed (int rowNumber)
{
    parent.askToJoin(rowNumber);
}

void SessionsView::GroupsListModel::selectedRowsChanged (int)
{
    parent.updateDetailsSoon();
}

String SessionsView::GroupsListModel::getNameForRow (int rowNumber)
{
    if (rowNumber >= 0 && rowNumber < groups.size()) {
        return groups.getReference(rowNumber).groupName;
    }
    return {};
}

//==============================================================================
SessionsView::SessionsView(SonobusAudioProcessor & proc, AooServerConnectionInfo & connectInfo)
: processor(proc), connectionInfo(connectInfo), listModel(*this)
{
    setOpaque(true);

    titleLabel = std::make_unique<Label>("sesstitle", TRANS("Open Sessions"));
    titleLabel->setFont(Font(17.0f, Font::bold));
    titleLabel->setColour(Label::textColourId, accentColour);
    addAndMakeVisible(titleLabel.get());

    hintLabel = std::make_unique<Label>("sesshint", TRANS("Public groups only. Select one to see who's there; double-click to join."));
    hintLabel->setJustificationType(Justification::topLeft);
    hintLabel->setFont(Font(12.5f));
    hintLabel->setColour(Label::textColourId, Colours::whitesmoke.withAlpha(0.6f));
    hintLabel->setMinimumHorizontalScale(0.8f);
    addAndMakeVisible(hintLabel.get());

    statusLabel = std::make_unique<Label>("sessstatus", "");
    statusLabel->setFont(Font(14.0f));
    statusLabel->setJustificationType(Justification::centredTop);
    statusLabel->setColour(Label::textColourId, Colours::whitesmoke.withAlpha(0.75f));
    addChildComponent(statusLabel.get());

    closeButton = std::make_unique<TextButton>(CharPointer_UTF8("\xc3\x97")); // multiplication sign as an "x"
    closeButton->setTooltip(TRANS("Hide Open Sessions"));
    closeButton->setTitle(TRANS("Close Sessions Panel"));
    closeButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    closeButton->onClick = [this]() { if (onCloseRequested) onCloseRequested(); };
    addAndMakeVisible(closeButton.get());

    listBox = std::make_unique<ListBox>("sessionslist", &listModel);
    listBox->setTitle(TRANS("Open Sessions List"));
    listBox->setRowHeight(44);
    listBox->setMultipleSelectionEnabled(false);
    listBox->setColour(ListBox::backgroundColourId, Colours::transparentBlack);
    listBox->setColour(ListBox::outlineColourId, Colours::transparentBlack);
    addAndMakeVisible(listBox.get());

    // the name others see when you check "Who's here?" or send a message to another room
    peekNameLabel = std::make_unique<Label>("peeknamelab", TRANS("Name shown in other rooms:"));
    peekNameLabel->setFont(Font(13.0f));
    peekNameLabel->setColour(Label::textColourId, Colours::whitesmoke.withAlpha(0.75f));
    addAndMakeVisible(peekNameLabel.get());

    peekNameEditor = std::make_unique<TextEditor>("peekname");
    peekNameEditor->setFont(Font(14.0f));
    peekNameEditor->setTitle(TRANS("Name shown in other rooms"));
    peekNameEditor->setTooltip(TRANS("The name people see briefly join and leave their room when you check who's there or send them a message."));
    peekNameEditor->setSelectAllWhenFocused(true);
    peekNameEditor->setText(defaultPeekName(), false);
    peekNameEditor->onTextChange = [this]() { processor.setPeekName(peekNameEditor->getText()); };
    peekNameEditor->onReturnKey  = [this]() { unfocusAllComponents(); };
    addAndMakeVisible(peekNameEditor.get());

    // details for the selected room
    detailsTitleLabel = std::make_unique<Label>("detailstitle", "");
    detailsTitleLabel->setFont(Font(15.0f, Font::bold));
    detailsTitleLabel->setColour(Label::textColourId, Colours::whitesmoke);
    addChildComponent(detailsTitleLabel.get());

    whoButton = std::make_unique<TextButton>(TRANS("Who's here?"));
    whoButton->setTooltip(TRANS("Briefly joins this room (muted, no audio) to see who is in it. People in the room will see your \"Name shown in other rooms\" join and leave."));
    whoButton->onClick = [this]() { startPeekForSelected(); };
    addChildComponent(whoButton.get());

    peekResultLabel = std::make_unique<Label>("peekresult", "");
    peekResultLabel->setFont(Font(13.5f));
    peekResultLabel->setJustificationType(Justification::topLeft);
    peekResultLabel->setColour(Label::textColourId, Colours::whitesmoke.withAlpha(0.85f));
    peekResultLabel->setMinimumHorizontalScale(0.85f);
    addChildComponent(peekResultLabel.get());

    peopleListBox = std::make_unique<ListBox>("peoplelist", &peopleModel);
    peopleListBox->setTitle(TRANS("People in this room"));
    peopleListBox->setRowHeight(36);
    TwTheme::themeListBg(*peopleListBox, Colour(0xff101210));   // SonobusTW: follows the theme
    peopleListBox->setColour(ListBox::outlineColourId, edgeColour);
    peopleListBox->setOutlineThickness(1);
    addChildComponent(peopleListBox.get());

    messageButton = std::make_unique<TextButton>(TRANS("Message...")); 
    messageButton->setTooltip(TRANS("Send a private chat message to the selected person. Your \"Name shown in other rooms\" briefly joins their room to deliver it."));
    messageButton->onClick = [this]() { askToMessage(peopleListBox->getSelectedRow()); };
    addChildComponent(messageButton.get());

    peekCreditsLabel = std::make_unique<Label>("peekcredits",
        String(CharPointer_UTF8("\xe2\x89\x88 ")) + TRANS("= estimated round trip if you joined (network + audio buffers)."));
    peekCreditsLabel->setFont(Font(11.0f));
    peekCreditsLabel->setJustificationType(Justification::topLeft);
    peekCreditsLabel->setColour(Label::textColourId, Colours::whitesmoke.withAlpha(0.45f));
    peekCreditsLabel->setMinimumHorizontalScale(0.8f);
    addChildComponent(peekCreditsLabel.get());
}

SessionsView::~SessionsView()
{
    stopTimer();
}

void SessionsView::paint (Graphics & g)
{
    g.fillAll(TwTheme::tint(panelBgColour));
    g.setColour(edgeColour);
    g.drawLine(0.5f, 0.0f, 0.5f, (float) getHeight()); // divider on the left edge
}

void SessionsView::resized()
{
    auto area = getLocalBounds().reduced(8, 6);
    area.removeFromLeft(2);

    auto top = area.removeFromTop(30);
    closeButton->setBounds(top.removeFromRight(30));
    titleLabel->setBounds(top);

    hintLabel->setBounds(area.removeFromTop(32));
    area.removeFromTop(2);

    peekNameLabel->setBounds(area.removeFromTop(18));
    peekNameEditor->setBounds(area.removeFromTop(26));
    area.removeFromTop(6);

    // details area at the bottom, when a room is selected
    if (detailsTitleLabel->isVisible()) {
        const bool showPeople = peopleListBox->isVisible();
        // more room when there's a list of people to show (it scrolls if needed)
        const int detailsH = showPeople ? jmax(200, (int) (area.getHeight() * 0.6f)) : jmin(160, area.getHeight() / 2);
        auto details = area.removeFromBottom(jmin(detailsH, area.getHeight() - 60));
        details.removeFromTop(6);
        auto titlerow = details.removeFromTop(28);
        whoButton->setBounds(titlerow.removeFromRight(96).reduced(0, 1));
        detailsTitleLabel->setBounds(titlerow);
        details.removeFromTop(2);

        if (showPeople) {
            peekCreditsLabel->setBounds(details.removeFromBottom(30));
            auto resultrow = details.removeFromTop(24);
            messageButton->setBounds(resultrow.removeFromRight(86).reduced(0, 1));
            peekResultLabel->setBounds(resultrow);
            peopleListBox->setBounds(details.reduced(0, 2));
        } else {
            peekResultLabel->setBounds(details);
        }
    }

    listBox->setBounds(area);
    statusLabel->setBounds(area.withHeight(80).reduced(4));
}

void SessionsView::visibilityChanged()
{
    if (isVisible()) {
        shownSinceMs = Time::getMillisecondCounterHiRes();
        if (!peekNameEditor->hasKeyboardFocus(true)) {
            peekNameEditor->setText(defaultPeekName(), false);
        }
        connectRequestedMs = 0.0;
        timerCallback(); // refresh right away
        startTimer(1000);
    } else {
        stopTimer();
        connectRequestedMs = 0.0;
    }
}

void SessionsView::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();

    // Not in a session (not connected to the server)? Ask to connect without
    // joining a group, so the list can be shown. Retry every 15 s if it fails.
    if (!processor.isConnectedToServer()) {
        if (onNeedServerConnection && (connectRequestedMs <= 0.0 || now - connectRequestedMs > 15000.0)) {
            connectRequestedMs = now;
            onNeedServerConnection();
        }
    }
    else if (connectRequestedMs > 0.0 && shownSinceMs < connectRequestedMs) {
        // just connected: give the server a moment to send the list
        shownSinceMs = now;
    }

    // The server only sends the public group list to clients that ask for it
    // ("watch"). Other parts of the app turn watching off (e.g. after joining a
    // group or closing the Connect page), so turn it back on while we're shown.
    if (processor.isConnectedToServer() && !processor.getWatchPublicGroups()) {
        processor.setWatchPublicGroups(true);
    }

    updateGroups();
    updateDetails(); // keeps "checked X ago" current
}

void SessionsView::updateGroups()
{
    Array<AooPublicGroupInfo> newgroups;
    if (processor.isConnectedToServer()) {
        processor.getPublicGroupInfos(newgroups);
    }

    // busiest first, then alphabetical
    std::sort(newgroups.begin(), newgroups.end(), [](const AooPublicGroupInfo & a, const AooPublicGroupInfo & b) {
        if (a.activeCount != b.activeCount) return a.activeCount > b.activeCount;
        return a.groupName.compareIgnoreCase(b.groupName) < 0;
    });

    // only touch the list when something changed, so clicks aren't disturbed
    const String currentGroup = processor.isConnectedToServer() ? processor.getCurrentJoinedGroup() : String();
    bool changed = newgroups.size() != listModel.groups.size() || currentGroup != lastCurrentGroup;
    for (int i = 0; !changed && i < newgroups.size(); ++i) {
        const auto & a = newgroups.getReference(i);
        const auto & b = listModel.groups.getReference(i);
        changed = a.groupName != b.groupName || a.activeCount != b.activeCount;
    }
    lastCurrentGroup = currentGroup;

    if (!changed) {
        updateStatusText();
        return;
    }

    String selectedName;
    const int selrow = listBox->getSelectedRow();
    if (selrow >= 0 && selrow < listModel.groups.size()) {
        selectedName = listModel.groups.getReference(selrow).groupName;
    }

    listModel.groups = newgroups;
    listBox->updateContent();

    // keep the same group selected even if its position in the list moved
    listBox->deselectAllRows();
    if (selectedName.isNotEmpty()) {
        for (int i = 0; i < listModel.groups.size(); ++i) {
            if (listModel.groups.getReference(i).groupName == selectedName) {
                listBox->selectRow(i, true, true);
                break;
            }
        }
    }

    listBox->repaint();
    updateStatusText();
}

void SessionsView::updateStatusText()
{
    String status;

    if (!processor.isConnectedToServer()) {
        const double since = Time::getMillisecondCounterHiRes() - connectRequestedMs;
        if (connectRequestedMs > 0.0 && since < 10000.0) {
            status = TRANS("Connecting to the server to see open sessions...");
        } else {
            status = TRANS("Couldn't reach the SonoBus server. Trying again...");
        }
    }
    else if (listModel.groups.isEmpty()) {
        // the server takes a moment to send the list after we ask for it
        if (Time::getMillisecondCounterHiRes() - shownSinceMs < 5000.0) {
            status = TRANS("Looking for open sessions...");
        } else {
            status = TRANS("No public sessions are open right now.");
        }
    }

    statusLabel->setText(status, dontSendNotification);
    statusLabel->setVisible(status.isNotEmpty());
}

void SessionsView::askToJoin (int rowNumber)
{
    if (rowNumber < 0 || rowNumber >= listModel.groups.size()) return;

    const String groupName = listModel.groups.getReference(rowNumber).groupName;
    const String current = processor.getCurrentJoinedGroup();

    if (groupName == current) {
        return; // already here
    }

    String message;
    if (current.isNotEmpty()) {
        message = TRANS("Leave \"") + current + TRANS("\" and join \"") + groupName + "\"?";
    } else {
        message = TRANS("Join \"") + groupName + "\"?";
    }

    Component::SafePointer<SessionsView> safeThis(this);

    AlertWindow::showOkCancelBox(AlertWindow::QuestionIcon,
                                 TRANS("Switch Sessions"),
                                 message,
                                 TRANS("Join"),
                                 TRANS("Cancel"),
                                 this,
                                 ModalCallbackFunction::create([safeThis, groupName](int result) {
        if (result && safeThis && safeThis->onJoinGroup) {
            safeThis->onJoinGroup(groupName);
        }
    }));
}

//==============================================================================
// "Who's here?" peeking

String SessionsView::defaultPeekName() const
{
    auto saved = processor.getPeekName();
    // older versions suggested "<name> (peek)" / "<name> (from another session)": just the name now
    if (saved.endsWith(" (peek)")) saved = saved.dropLastCharacters(7);
    if (saved.endsWith(" (from another session)")) saved = saved.dropLastCharacters(23);
    saved = saved.trim();
    if (saved.isNotEmpty()) return saved;

    auto base = connectionInfo.userName.trim();
    if (base.isEmpty()) base = processor.getCurrentUsername().trim();
    if (base.isEmpty()) base = "SonobusTW";
    return base;
}

String SessionsView::selectedGroupName() const
{
    const int row = listBox->getSelectedRow();
    if (row >= 0 && row < listModel.groups.size()) {
        return listModel.groups.getReference(row).groupName;
    }
    return {};
}

int SessionsView::selectedGroupCount() const
{
    const int row = listBox->getSelectedRow();
    if (row >= 0 && row < listModel.groups.size()) {
        return listModel.groups.getReference(row).activeCount;
    }
    return 0;
}

void SessionsView::startPeekForSelected()
{
    const String group = selectedGroupName();
    if (group.isEmpty() || peekClient.isBusy()) return;

    const double now = Time::getMillisecondCounterHiRes();

    // safety: don't pop in and out of the same room repeatedly
    auto found = peekResults.find(group);
    if (found != peekResults.end() && now - found->second.checkedAtMs < peekCooldownMs) {
        updateDetails();
        return;
    }

    String peekname = peekNameEditor->getText().trim();
    if (peekname.isEmpty()) {
        peekname = defaultPeekName();
        peekNameEditor->setText(peekname, false);
    }

    const String host = connectionInfo.serverHost.isNotEmpty() ? connectionInfo.serverHost : String(DEFAULT_SERVER_HOST);
    const int port    = connectionInfo.serverPort > 0 ? connectionInfo.serverPort : DEFAULT_SERVER_PORT;

    Component::SafePointer<SessionsView> safeThis(this);

    const bool started = peekClient.startPeek(host, port, peekname, group,
        [safeThis, group](const PeekClient::Result & res) {
            if (!safeThis) return;
            PeekInfo info;
            info.success = res.success;
            info.users = res.users;
            info.people = res.people;
            info.error = res.error;
            info.checkedAtMs = Time::getMillisecondCounterHiRes();
            safeThis->peekResults[group] = info;
            safeThis->peekingGroup.clear();
            safeThis->updateDetails();
        });

    if (started) {
        peekingGroup = group;
    }
    updateDetails();
}

void SessionsView::updateDetailsSoon()
{
    // Called from a list's selection change, which happens in the middle of the
    // list handling a click. updateDetails() can resize the lists, which may
    // delete the very row being clicked (crash), so wait until the click is done.
    Component::SafePointer<SessionsView> safeThis(this);
    MessageManager::callAsync([safeThis]() {
        if (safeThis) safeThis->updateDetails();
    });
}

void SessionsView::updateDetails()
{
    const String group = selectedGroupName();
    const bool show = group.isNotEmpty();

    if (show != detailsTitleLabel->isVisible()) {
        detailsTitleLabel->setVisible(show);
        whoButton->setVisible(show);
        peekResultLabel->setVisible(show);
        resized();
    }
    if (!show) {
        if (peopleListBox->isVisible()) {
            peopleListBox->setVisible(false);
            peekCreditsLabel->setVisible(false);
            messageButton->setVisible(false);
            resized();
        }
        return;
    }

    detailsTitleLabel->setText(group, dontSendNotification);

    const double now = Time::getMillisecondCounterHiRes();
    const bool iscurrent = processor.isConnectedToServer() && group == processor.getCurrentJoinedGroup();
    auto found = peekResults.find(group);
    const bool haveResult = found != peekResults.end();
    const bool coolingDown = haveResult && now - found->second.checkedAtMs < peekCooldownMs;

    String text;
    bool canPeek = true;
    bool showPeople = false;
    String peopleKey;
    Array<PeekClient::Result::Person> peopleForList;

    if (iscurrent) {
        text = TRANS("You're in this room.");
        canPeek = false;
    }
    else if (peekingGroup == group) {
        text = TRANS("Checking who's here...");
        canPeek = false;
    }
    else {
        if (haveResult) {
            const auto & info = found->second;
            if (info.success) {
                if (info.people.isEmpty()) {
                    text << TRANS("Checked ") << agoText(now - info.checkedAtMs) << ": " << TRANS("nobody else was there.");
                } else {
                    text << TRANS("Checked ") << agoText(now - info.checkedAtMs) << " - "
                         << info.people.size() << (info.people.size() == 1 ? TRANS(" person:") : TRANS(" people:"));
                    showPeople = true;
                    peopleKey = group + "@" + String(info.checkedAtMs, 0);
                    peopleForList = info.people;
                }
            } else {
                text << TRANS("Couldn't check: ") << info.error;
            }
        }
        else {
            text = TRANS("Press \"Who's here?\" to see who is in this room. They'll see your \"Name shown in other rooms\" join and leave.");
        }

        if (selectedGroupCount() <= 0) {
            canPeek = false; // nobody there, and joining would create the room
        }
        if (coolingDown) {
            canPeek = false;
            const int waitsecs = (int) std::ceil((peekCooldownMs - (now - found->second.checkedAtMs)) / 1000.0);
            if (showPeople) text << "  (" << TRANS("again in ") << waitsecs << "s)";
            else            text << "\n\n" << TRANS("You can check again in ") << waitsecs << TRANS(" sec.");
        }
        if (peekClient.isBusy()) {
            canPeek = false; // one peek at a time
        }
    }

    peekResultLabel->setText(text, dontSendNotification);
    whoButton->setEnabled(canPeek);

    // the scrolling list of people (only rebuilt when the result changes)
    if (showPeople && peopleKey != shownPeopleKey) {
        peopleModel.people = peopleForList;
        peopleModel.roundTripMs.clearQuick();
        for (auto & person : peopleForList) {
            peopleModel.roundTripMs.add(estimateRoundTrip(person));
        }
        peopleListBox->updateContent();
        peopleListBox->deselectAllRows();
        peopleListBox->scrollToEnsureRowIsOnscreen(0);
        peopleListBox->repaint();
        shownPeopleKey = peopleKey;
    }
    if (!showPeople) shownPeopleKey.clear();

    if (showPeople != peopleListBox->isVisible()) {
        peopleListBox->setVisible(showPeople);
        peekCreditsLabel->setVisible(showPeople);
        messageButton->setVisible(showPeople);
        resized();
    }

    // how your last message to this room went replaces the "Checked..." line (until the next message)
    auto ms = messageStatus.find(group);
    const bool msgRecent = ms != messageStatus.end();
    Colour c = Colours::whitesmoke.withAlpha(0.85f);
    if (msgRecent) {
        peekResultLabel->setText(ms->second.text, dontSendNotification);
        if (ms->second.outcome > 0) c = Colour(0xff48f773);
        else if (ms->second.outcome < 0) c = Colour(0xffff6b5b);
    }
    peekResultLabel->setColour(Label::textColourId, c);
    const bool msgCooling = ms != messageStatus.end() && !ms->second.sending && now - ms->second.atMs < messageCooldownMs;
    messageButton->setEnabled(showPeople && peopleListBox->getSelectedRow() >= 0
                              && !peekClient.isBusy() && !msgCooling);
}

float SessionsView::estimateRoundTrip (const PeekClient::Result::Person & p) const
{
    // Same idea as SonoBus's own latency estimate for a connected person:
    //   round trip = ping + their input + their output latency
    //              + their jitter buffer (for you) + your jitter buffer (for them)
    //              + codec delay each way (Opus adds about 2.5 ms)
    // You aren't connected to them yet, so your default jitter buffer is used.
    if (p.pingMs < 0.0f) return -1.0f;

    const double sr         = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
    const double blockMs    = 1000.0 * processor.getCurrSamplesPerBlock() / sr;
    const double myJitterMs = jmax((double) processor.getDefaultJitterBufferMs(), blockMs);

    double sendCodecMs = 0.0;
    SonobusAudioProcessor::AudioCodecFormatInfo fmt;
    if (processor.getAudioCodeFormatInfo(processor.getDefaultAudioCodecFormat(), fmt)
        && fmt.codec == SonobusAudioProcessor::CodecOpus) {
        sendCodecMs = 2.5;
    }
    const double recvCodecMs = 2.5; // most people use SonoBus's default (Opus)

    // if their app didn't report its settings, assume settings like yours
    const double theirIn     = p.remoteInLatMs  >= 0.0f ? p.remoteInLatMs  : blockMs;
    const double theirOut    = p.remoteOutLatMs >= 0.0f ? p.remoteOutLatMs : blockMs;
    const double theirJitter = p.remoteJitterMs >= 0.0f ? p.remoteJitterMs : myJitterMs;

    return (float) (p.pingMs + theirIn + theirOut + theirJitter + myJitterMs + sendCodecMs + recvCodecMs);
}

//==============================================================================
// private messages to someone in another room

String SessionsView::messageSignature() const
{
    String me = processor.isConnectedToServer() ? processor.getCurrentUsername().trim() : String();
    if (me.isEmpty()) me = connectionInfo.userName.trim();
    const String myroom = processor.isConnectedToServer() ? processor.getCurrentJoinedGroup() : String();

    String sig = String(CharPointer_UTF8("\n\xe2\x80\x94 ")) + TRANS("from ") + (me.isNotEmpty() ? me : String("a SonobusTW user"));
    if (myroom.isNotEmpty()) sig << " " << TRANS("in room") << " \"" << myroom << "\"";
    sig << " " << TRANS("(sent from outside your room, replies won't reach me)");
    return sig;
}

void SessionsView::askToMessage (int personRow)
{
    const String group = selectedGroupName();
    if (group.isEmpty() || personRow < 0 || personRow >= peopleModel.people.size()) return;
    if (peekClient.isBusy() || !messageButton->isEnabled()) return;

    const String toUser = peopleModel.people.getReference(personRow).name;

    String peekname = peekNameEditor->getText().trim();
    if (peekname.isEmpty()) peekname = defaultPeekName();

    auto * aw = new AlertWindow(TRANS("Message ") + toUser,
                                TRANS("Sends a private chat message to ") + toUser + TRANS(" in \"") + group + "\". "
                                + TRANS("Your name shown in other rooms (") + peekname + TRANS(") briefly joins their room to deliver it, so others there see it join and leave. ")
                                + TRANS("Your name and room are added at the end. They can't reply to you unless you're in the same room."),
                                MessageBoxIconType::NoIcon, this);
    aw->addTextEditor("msg", "", TRANS("Message:"));
    if (auto * ed = aw->getTextEditor("msg")) {
        ed->setInputRestrictions(maxMessageLength);
    }
    aw->addButton(TRANS("Send"), 1, KeyPress(KeyPress::returnKey));
    aw->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));

    Component::SafePointer<SessionsView> safeThis (this);
    aw->enterModalState(true, ModalCallbackFunction::create([safeThis, aw, group, toUser] (int result) {
        if (result != 1 || safeThis == nullptr) return;
        const String text = aw->getTextEditorContents("msg").trim();
        if (text.isNotEmpty()) {
            safeThis->sendMessage(group, toUser, text);
        }
    }), true);   // the window deletes itself after this callback
}

void SessionsView::sendMessage (const String & group, const String & toUser, const String & text)
{
    if (peekClient.isBusy()) return;

    String peekname = peekNameEditor->getText().trim();
    if (peekname.isEmpty()) {
        peekname = defaultPeekName();
        peekNameEditor->setText(peekname, false);
    }

    const String host = connectionInfo.serverHost.isNotEmpty() ? connectionInfo.serverHost : String(DEFAULT_SERVER_HOST);
    const int port    = connectionInfo.serverPort > 0 ? connectionInfo.serverPort : DEFAULT_SERVER_PORT;

    Component::SafePointer<SessionsView> safeThis(this);

    const bool started = peekClient.startMessage(host, port, peekname, group, toUser, text + messageSignature(),
        [safeThis, group, toUser, text](const PeekClient::Result & res) {
            if (!safeThis) return;
            auto & st = safeThis->messageStatus[group];
            st.sending = false;
            st.atMs = Time::getMillisecondCounterHiRes();
            st.text = PeekClient::messageOutcomeText(res, toUser);
            st.outcome = PeekClient::messageOutcomeOk(res) ? 1 : -1;
            safeThis->updateDetails();
            if (safeThis->onMessageResult) safeThis->onMessageResult(group, toUser, text, res);
        });

    auto & st = messageStatus[group];
    st.atMs = Time::getMillisecondCounterHiRes();
    if (started) {
        st.sending = true;
        st.outcome = 0;
        st.text = TRANS("Sending to ") + toUser + "...";
    } else {
        st.sending = false;
        st.outcome = -1;
        st.text = TRANS("Couldn't send right now, try again in a moment.");
    }
    updateDetails();
}

Image SessionsView::twTestPeoplePicture (const Array<PeekClient::Result::Person> & people, int width, int height)
{
    peopleModel.people = people;
    peopleModel.roundTripMs.clearQuick();
    for (auto & person : people) peopleModel.roundTripMs.add(estimateRoundTrip(person));
    peopleListBox->setBounds(0, 0, width, height);
    peopleListBox->setVisible(true);
    peopleListBox->updateContent();
    return peopleListBox->createComponentSnapshot(peopleListBox->getLocalBounds(), true, 2.0f);
}
