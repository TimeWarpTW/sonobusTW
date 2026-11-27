// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: side panel listing the public groups (sessions) that are open.

#include "SessionsView.h"

namespace {
    const Colour panelBgColour   (0xff141614);
    const Colour edgeColour      (0xff3a3a3a);
    const Colour currRowColour   (0xff1f3a26);   // dark green: the group you're in
    const Colour selRowColour    (0xff2a2a2a);
    const Colour accentColour    (0xff48f773);   // SonobusTW green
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

String SessionsView::GroupsListModel::getNameForRow (int rowNumber)
{
    if (rowNumber >= 0 && rowNumber < groups.size()) {
        return groups.getReference(rowNumber).groupName;
    }
    return {};
}

//==============================================================================
SessionsView::SessionsView(SonobusAudioProcessor & proc)
: processor(proc), listModel(*this)
{
    setOpaque(true);

    titleLabel = std::make_unique<Label>("sesstitle", TRANS("Open Sessions"));
    titleLabel->setFont(Font(17.0f, Font::bold));
    titleLabel->setColour(Label::textColourId, accentColour);
    addAndMakeVisible(titleLabel.get());

    hintLabel = std::make_unique<Label>("sesshint", TRANS("Public groups only. Double-click one to join it."));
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

    hintLabel->setBounds(area.removeFromTop(20));
    area.removeFromTop(4);

    listBox->setBounds(area);
    statusLabel->setBounds(area.withHeight(80).reduced(4));
}

void SessionsView::visibilityChanged()
{
    if (isVisible()) {
        shownSinceMs = Time::getMillisecondCounterHiRes();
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
