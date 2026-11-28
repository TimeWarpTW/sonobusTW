// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: side panel listing the public groups (sessions) that are open.

#include "SessionsView.h"
#include "GeoLocator.h"

namespace {
    const Colour panelBgColour   (0xff141614);
    const Colour edgeColour      (0xff3a3a3a);
    const Colour currRowColour   (0xff1f3a26);   // dark green: the group you're in
    const Colour selRowColour    (0xff2a2a2a);
    const Colour accentColour    (0xff48f773);   // SonobusTW green

    const double peekCooldownMs  = 30000.0;      // don't re-check the same room within 30 s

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
    g.drawImageWithin(groupImage, pad, 3, iconsize, iconsize, RectanglePlacement::centred);
    g.setColour(iscurr ? accentColour : Colours::whitesmoke);
    g.setFont(Font(15.0f));
    g.drawFittedText(info.groupName, pad + iconsize + 6, 2, width - iconsize - 2*pad - 6, height / 2,
                     Justification::centredLeft, 1);

    // bottom line: how many people, and whether you're in it
    String usertext;
    usertext << info.activeCount << (info.activeCount == 1 ? TRANS(" person") : TRANS(" people"));
    if (iscurr) {
        usertext << "  " << TRANS("(you're here)");
    }
    g.drawImageWithin(personImage, pad, height / 2, iconsize, iconsize - 3, RectanglePlacement::centred);
    g.setColour(Colours::whitesmoke.withAlpha(0.6f));
    g.setFont(Font(13.0f));
    g.drawFittedText(usertext, pad + iconsize + 6, height / 2, width - iconsize - 2*pad - 6, height / 2 - 2,
                     Justification::centredLeft, 1);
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
    parent.updateDetails();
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

    // the name the peek connection uses when you ask "Who's here?"
    peekNameLabel = std::make_unique<Label>("peeknamelab", TRANS("Peek name:"));
    peekNameLabel->setFont(Font(13.0f));
    peekNameLabel->setColour(Label::textColourId, Colours::whitesmoke.withAlpha(0.75f));
    addAndMakeVisible(peekNameLabel.get());

    peekNameEditor = std::make_unique<TextEditor>("peekname");
    peekNameEditor->setFont(Font(14.0f));
    peekNameEditor->setTitle(TRANS("Peek name"));
    peekNameEditor->setTooltip(TRANS("The name people see briefly join and leave their room when you check who's there."));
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
    whoButton->setTooltip(TRANS("Briefly joins this room under your peek name (muted, no audio) to see who is in it. People in the room will see your peek name join and leave."));
    whoButton->onClick = [this]() { startPeekForSelected(); };
    addChildComponent(whoButton.get());

    peekResultLabel = std::make_unique<Label>("peekresult", "");
    peekResultLabel->setFont(Font(13.5f));
    peekResultLabel->setJustificationType(Justification::topLeft);
    peekResultLabel->setColour(Label::textColourId, Colours::whitesmoke.withAlpha(0.85f));
    addChildComponent(peekResultLabel.get());
}

SessionsView::~SessionsView()
{
    stopTimer();
}

void SessionsView::paint (Graphics & g)
{
    g.fillAll(panelBgColour);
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

    auto namerow = area.removeFromTop(26);
    peekNameLabel->setBounds(namerow.removeFromLeft(78));
    peekNameEditor->setBounds(namerow);
    area.removeFromTop(6);

    // details area at the bottom, when a room is selected
    if (detailsTitleLabel->isVisible()) {
        auto details = area.removeFromBottom(jmin(200, area.getHeight() / 2));
        details.removeFromTop(6);
        auto titlerow = details.removeFromTop(28);
        whoButton->setBounds(titlerow.removeFromRight(96).reduced(0, 1));
        detailsTitleLabel->setBounds(titlerow);
        details.removeFromTop(4);
        peekResultLabel->setBounds(details);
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
        timerCallback(); // refresh right away
        startTimer(1000);
    } else {
        stopTimer();
    }
}

void SessionsView::timerCallback()
{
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
        status = TRANS("Join a group to see the other public sessions that are open.");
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
    if (saved.isNotEmpty()) return saved;

    auto base = connectionInfo.userName.trim();
    if (base.isEmpty()) base = processor.getCurrentUsername().trim();
    if (base.isEmpty()) base = "SonobusTW";
    return base + " (peek)";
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
    if (!show) return;

    detailsTitleLabel->setText(group, dontSendNotification);

    const double now = Time::getMillisecondCounterHiRes();
    const bool iscurrent = processor.isConnectedToServer() && group == processor.getCurrentJoinedGroup();
    auto found = peekResults.find(group);
    const bool haveResult = found != peekResults.end();
    const bool coolingDown = haveResult && now - found->second.checkedAtMs < peekCooldownMs;

    String text;
    bool canPeek = true;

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
                text << TRANS("Checked ") << agoText(now - info.checkedAtMs) << ":\n";
                if (info.people.isEmpty()) {
                    text << TRANS("Nobody else was there.");
                } else {
                    // e.g. "TestB  ·  24 ms  ·  United States (Ohio)"
                    const String dot = String("  ") + String(CharPointer_UTF8("\xc2\xb7")) + "  ";
                    for (auto & p : info.people) {
                        text << p.name;
                        if (p.pingMs < 0.0f)      text << dot << TRANS("no reply");
                        else if (p.pingMs < 1.0f) text << dot << "<1 ms";
                        else                      text << dot << (int) std::lround(p.pingMs) << " ms";
                        if (p.location.isNotEmpty()) text << dot << p.location;
                        text << "\n";
                    }
                    text << "\n" << TRANS("Ping is from you. Locations are approximate (") << GeoLocator::attribution() << ").";
                }
            } else {
                text << TRANS("Couldn't check: ") << info.error;
            }
        }
        else {
            text = TRANS("Press \"Who's here?\" to see who is in this room. They'll see your peek name join and leave.");
        }

        if (selectedGroupCount() <= 0) {
            canPeek = false; // nobody there, and joining would create the room
        }
        if (coolingDown) {
            canPeek = false;
            const int waitsecs = (int) std::ceil((peekCooldownMs - (now - found->second.checkedAtMs)) / 1000.0);
            text << "\n\n" << TRANS("You can check again in ") << waitsecs << TRANS(" sec.");
        }
        if (peekClient.isBusy()) {
            canPeek = false; // one peek at a time
        }
    }

    peekResultLabel->setText(text, dontSendNotification);
    whoButton->setEnabled(canPeek);
}
