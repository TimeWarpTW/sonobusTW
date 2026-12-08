// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: "Who's here?" on the Connect screen. See ConnectWhosHere.h.

#include "ConnectWhosHere.h"
#include "IdentityPicker.h"
#include "Instruments.h"
#include "TWTheme.h"
#include "GeoLocator.h"
#include "CountryList.h"

namespace {
    const Colour edgeColour   (0xff3a3a3a);
    const Colour headerColour (0xff1f2a22);
}

//==============================================================================
class ConnectWhosHere::RowsModel : public ListBoxModel
{
public:
    explicit RowsModel (ConnectWhosHere & o) : owner(o) {}
    int getNumRows() override { return owner.rows.size(); }

    void paintListBoxItem (int rowNumber, Graphics & g, int width, int height, bool selected) override
    {
        if (rowNumber < 0 || rowNumber >= owner.rows.size()) return;
        const auto & r = owner.rows.getReference(rowNumber);
        if (selected && !r.header) g.fillAll(Colour(0xff2a4a6a));
        const int pad = 6;
        if (r.header) {
            g.fillAll(headerColour);
            g.setFont(Font(14.0f, Font::bold));
            g.setColour(Colours::whitesmoke);
            String t = r.room;
            auto f = owner.results.find(r.room);
            if (f != owner.results.end()) {
                if (!f->second.success) t << "  -  " << (f->second.error.isNotEmpty() ? f->second.error : TRANS("couldn't check"));
                else if (f->second.roomLimit() > 0) t << "  -  " << limitText(f->second.people.size(), f->second.roomLimit());
                else t << "  -  " << f->second.people.size() << (f->second.people.size() == 1 ? TRANS(" person") : TRANS(" people"));
            }
            g.drawFittedText(t, pad, 0, width - 2 * pad, height, Justification::centredLeft, 1, 0.8f);
            return;
        }
        g.setColour(edgeColour.withAlpha(0.6f));
        g.drawLine(0, height - 0.5f, (float) width, height - 0.5f);

        const auto & p = r.person;
        const int line1 = height * 11 / 20;
        // estimated total round trip on the right, e.g. "≈ 52 ms"
        String total = r.roundTripMs < 0.0f ? TRANS("no reply")
                                            : String(CharPointer_UTF8("\xe2\x89\x88 ")) + String((int) std::lround(r.roundTripMs)) + " ms";
        g.setFont(Font(14.0f, Font::bold));
        g.setColour (TwTheme::fixText(Colours::whitesmoke.withAlpha(0.85f)));
        const int pingW = 70;
        g.drawText(total, width - pingW - pad, 0, pingW, line1, Justification::centredRight, false);

        // flag (picked, or guessed = faded), name, instrument icons
        const int flagW = IdentityBadge::paintFlag(g, juce::Rectangle<int>(pad + 8, 0, 24, line1), p.countryCode);
        const int textX = pad + 8 + (flagW > 0 ? flagW + 2 : 0);
        const int iconsW = IdentityBadge::iconsWidth(Instruments::split(p.instrument).size());
        const Font nameFont (14.0f);
        const int maxTextW = width - textX - pingW - pad - 4 - iconsW;
        const int textW = jmin(maxTextW, (int) std::ceil(nameFont.getStringWidthFloat(p.name)));
        g.setFont(nameFont);
        g.setColour (TwTheme::fixText(Colours::whitesmoke));
        g.drawFittedText(p.name, textX, 0, maxTextW, line1, Justification::centredLeft, 1, 0.85f);
        if (iconsW > 0) IdentityBadge::paintIcons(g, juce::Rectangle<int>(textX + textW + 3, 0, iconsW, line1), p.instrument);

        // TW237: their state/province in small text under the flag, e.g. "OH", "ON", "Bavaria"
        int line2X = textX;
        if (flagW > 0 && p.region.isNotEmpty()) {
            const String shortName = GeoLocator::shortRegion(p.countryCode, p.region);
            const Font regionFont (10.5f, Font::bold);
            const int regionW = jmin(60, (int) std::ceil(regionFont.getStringWidthFloat(shortName)) + 1);
            g.setFont(regionFont);
            g.setColour (TwTheme::fixText(Colours::whitesmoke.withAlpha(0.8f)));
            g.drawFittedText(shortName, pad + 8, line1 - 2, jmax(flagW - 2, regionW), height - line1, Justification::centredLeft, 1, 0.8f);
            line2X = jmax(textX, pad + 8 + regionW + 6);
        }
        String line2 = p.pingMs >= 0.0f ? TRANS("ping ") + (p.pingMs < 1.0f ? String("<1") : String((int) std::lround(p.pingMs))) + " ms"
                                        : TRANS("no ping reply");
        g.setFont(Font(12.0f));
        g.setColour (TwTheme::fixText(Colours::whitesmoke.withAlpha(0.55f)));
        g.drawFittedText(line2, line2X, line1 - 2, width - line2X - pad, height - line1, Justification::centredLeft, 1, 0.85f);
    }

    void selectedRowsChanged (int) override { owner.updateStatus(); }
    void listBoxItemDoubleClicked (int row, const MouseEvent &) override { owner.askToMessage(row); }

    String getTooltipForRow (int row) override
    {
        if (row < 0 || row >= owner.rows.size() || owner.rows.getReference(row).header) return {};
        String tip = TRANS("Double-click (or select and press Message...) to send them a private message.");
        const auto & p = owner.rows.getReference(row).person;
        if (p.region.isNotEmpty()) {   // TW237: where they are
            String countryName = p.countryCode.toUpperCase();
            for (int i = 0; i < CountryFlags::numCountries; ++i)
                if (countryName == CountryFlags::countryList[i].code) { countryName = CountryFlags::countryList[i].name; break; }
            tip = p.region + ", " + countryName + TRANS(" (guessed from their internet address)") + "\n" + tip;
        }
        else if (IdentityBadge::isGuessedCountry(p.countryCode))
            tip = TRANS("Flag guessed from their internet address (they didn't pick a country)") + "\n" + tip;
        return tip;
    }

private:
    ConnectWhosHere & owner;
};

//==============================================================================
ConnectWhosHere::ConnectWhosHere (SonobusAudioProcessor & proc,
                                  std::function<StringArray()> allPublicRooms,
                                  std::function<String()> serverHost,
                                  std::function<int()> serverPort)
    : processor(proc), getRooms(std::move(allPublicRooms)), getHost(std::move(serverHost)), getPort(std::move(serverPort))
{
    nameLabel = std::make_unique<Label>("", TRANS("Name shown in other rooms:"));
    nameLabel->setFont(Font(13.0f));
    nameLabel->setColour(Label::textColourId, Colours::whitesmoke.withAlpha(0.8f));
    addAndMakeVisible(nameLabel.get());

    nameEditor = std::make_unique<TextEditor>("peekname");
    nameEditor->setTitle(TRANS("Name shown in other rooms"));
    nameEditor->setTooltip(TRANS("The name people in a room briefly see join and leave when you check who's there (and when you message someone in another room). It can be anything."));
    nameEditor->setText(defaultPeekName(), false);
    nameEditor->onTextChange = [this] { processor.setPeekName(nameEditor->getText()); };
    addAndMakeVisible(nameEditor.get());

    checkAllButton = std::make_unique<TextButton>(TRANS("Check all rooms"));
    checkAllButton->setTooltip(TRANS("Checks every public room once, one after another, and lists who's in each. People in each room briefly see your 'Name shown in other rooms' join and leave."));
    checkAllButton->onClick = [this] { checkAll(); };
    addAndMakeVisible(checkAllButton.get());

    autoCheckToggle = std::make_unique<ToggleButton>(TRANS("Check all rooms automatically"));
    autoCheckToggle->setTooltip(TRANS("When you open PUBLIC GROUPS, check who's in every room (each room at most every 30 seconds). People in each room briefly see your 'Name shown in other rooms' join and leave."));
    autoCheckToggle->setToggleState(processor.getAutoCheckRooms(), dontSendNotification);
    autoCheckToggle->onClick = [this] {
        processor.setAutoCheckRooms(autoCheckToggle->getToggleState());
        startupCheckToggle->setEnabled(autoCheckToggle->getToggleState());
        if (autoCheckToggle->getToggleState()) autoCheckAll();
    };
    addAndMakeVisible(autoCheckToggle.get());

    startupCheckToggle = std::make_unique<ToggleButton>(TRANS("...also when SonobusTW opens"));
    startupCheckToggle->setTooltip(TRANS("Start checking the rooms as soon as SonobusTW opens, so the list is ready when you get to PUBLIC GROUPS. Off: rooms are only checked once you open PUBLIC GROUPS (or press Who? / Check all rooms)."));
    startupCheckToggle->setToggleState(processor.getStartupCheckRooms(), dontSendNotification);
    startupCheckToggle->setEnabled(processor.getAutoCheckRooms());
    startupCheckToggle->onClick = [this] { processor.setStartupCheckRooms(startupCheckToggle->getToggleState()); };
    addAndMakeVisible(startupCheckToggle.get());

    messageButton = std::make_unique<TextButton>(TRANS("Message..."));
    messageButton->setTooltip(TRANS("Send a private chat message to the person you selected below. Your 'Name shown in other rooms' briefly joins their room to deliver it. They can't reply unless you're in the same room."));
    messageButton->onClick = [this] { askToMessage(selectedPersonRow()); };
    addAndMakeVisible(messageButton.get());

    statusLabel = std::make_unique<Label>();
    statusLabel->setFont(Font(13.0f));
    statusLabel->setColour(Label::textColourId, Colours::whitesmoke.withAlpha(0.75f));
    statusLabel->setJustificationType(Justification::centredLeft);
    addAndMakeVisible(statusLabel.get());

    rowsModel = std::make_unique<RowsModel>(*this);
    rowsList = std::make_unique<ListBox>("whosherelist", rowsModel.get());
    rowsList->setRowHeight(38);
    TwTheme::themeListBg(*rowsList, Colour(0xff141614));   // SonobusTW: follows the theme
    rowsList->setColour(ListBox::outlineColourId, edgeColour);
    rowsList->setOutlineThickness(1);
    addAndMakeVisible(rowsList.get());

    updateStatus();
    startTimer(1000);
}

ConnectWhosHere::~ConnectWhosHere()
{
    stopTimer();
}

void ConnectWhosHere::paint (Graphics &) {}

void ConnectWhosHere::resized()
{
    // name box on its own line, then Check all + status, then the people
    auto r = getLocalBounds();
    nameLabel->setBounds(r.removeFromTop(18));
    nameEditor->setBounds(r.removeFromTop(26).reduced(0, 1));
    {
        auto trow = r.removeFromTop(24);
        autoCheckToggle->setBounds(trow.removeFromLeft(jmin(240, trow.getWidth() / 2 + 20)));
        startupCheckToggle->setBounds(trow);
    }
    r.removeFromTop(2);
    auto row = r.removeFromTop(28);
    checkAllButton->setBounds(row.removeFromRight(130).reduced(0, 2));
    row.removeFromRight(4);
    messageButton->setBounds(row.removeFromRight(90).reduced(0, 2));
    row.removeFromRight(4);
    statusLabel->setBounds(row);
    r.removeFromTop(4);
    rowsList->setBounds(r);
}

String ConnectWhosHere::defaultPeekName() const
{
    auto saved = processor.getPeekName();
    // older versions suggested "<name> (peek)" / "<name> (from another session)": just the name now
    if (saved.endsWith(" (peek)")) saved = saved.dropLastCharacters(7);
    if (saved.endsWith(" (from another session)")) saved = saved.dropLastCharacters(23);
    saved = saved.trim();
    if (saved.isNotEmpty()) return saved;
    auto base = processor.getCurrentUsername().trim();
    if (base.isEmpty()) base = "SonobusTW";
    return base;
}

String ConnectWhosHere::peekName()
{
    String n = nameEditor->getText().trim();
    if (n.isEmpty()) { n = defaultPeekName(); nameEditor->setText(n, false); }
    return n;
}

float ConnectWhosHere::estimateRoundTrip (const PeekClient::Result::Person & p) const
{
    // same estimate as the Open Sessions panel: ping + their in/out latency + both jitter buffers + codec
    if (p.pingMs < 0.0f) return -1.0f;
    const double sr = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
    const double blockMs = 1000.0 * processor.getCurrSamplesPerBlock() / sr;
    const double myJitterMs = jmax((double) processor.getDefaultJitterBufferMs(), blockMs);
    double sendCodecMs = 0.0;
    SonobusAudioProcessor::AudioCodecFormatInfo fmt;
    if (processor.getAudioCodeFormatInfo(processor.getDefaultAudioCodecFormat(), fmt)
        && fmt.codec == SonobusAudioProcessor::CodecOpus) sendCodecMs = 2.5;
    const double recvCodecMs = 2.5;
    const double theirIn     = p.remoteInLatMs  >= 0.0f ? p.remoteInLatMs  : blockMs;
    const double theirOut    = p.remoteOutLatMs >= 0.0f ? p.remoteOutLatMs : blockMs;
    const double theirJitter = p.remoteJitterMs >= 0.0f ? p.remoteJitterMs : myJitterMs;
    return (float) (p.pingMs + theirIn + theirOut + theirJitter + myJitterMs + sendCodecMs + recvCodecMs);
}

void ConnectWhosHere::checkRoom (const String & group)
{
    if (group.isEmpty()) return;
    showAll = false;
    shownRoom = group;
    const double now = Time::getMillisecondCounterHiRes();
    auto f = results.find(group);
    // checks only happen when you press the button; pressing again re-checks,
    // but a room is visited at most every 30 seconds (until then you see the last result)
    const bool justChecked = f != results.end() && now - f->second.checkedAtMs < roomCooldownMs;
    if (!justChecked && !peekClient.isBusy() && queue.isEmpty()) startPeekOf(group);
    rebuildRows();
    updateStatus();
}

void ConnectWhosHere::autoCheckAll()
{
    if (!processor.getAutoCheckRooms()) return;
    const double now = Time::getMillisecondCounterHiRes();
    if (isCheckingAll() || now - lastCheckAllMs < checkAllCooldownMs) {
        // recent enough: just show what we have
        if (!results.empty()) { showAll = true; rebuildRows(); }
        updateStatus();
        return;
    }
    checkAll();
}

String ConnectWhosHere::namesInRoom (const String & room, int & secondsAgo) const
{
    auto f = results.find(room);
    if (f == results.end() || !f->second.success) return {};
    secondsAgo = (int) ((Time::getMillisecondCounterHiRes() - f->second.checkedAtMs) / 1000.0);
    StringArray n;
    for (auto & p : f->second.people) n.add(p.name);
    return n.isEmpty() ? TRANS("(nobody)") : n.joinIntoString(", ");
}

String ConnectWhosHere::limitText (int people, int limit)
{
    if (limit <= 0) return {};
    String t;
    t << jmin(people, limit) << "/" << limit;
    if (people > limit) t << " + " << (people - limit) << TRANS(" waiting");
    return t;
}

String ConnectWhosHere::limitText (const String & room) const
{
    auto f = results.find(room);
    if (f == results.end() || !f->second.success) return {};
    return limitText(f->second.people.size(), f->second.roomLimit());
}

void ConnectWhosHere::checkAll()
{
    const double now = Time::getMillisecondCounterHiRes();
    if (peekClient.isBusy() || !queue.isEmpty() || now - lastCheckAllMs < checkAllCooldownMs) { updateStatus(); return; }
    StringArray rooms = getRooms();
    if (rooms.isEmpty()) { updateStatus(); return; }
    lastCheckAllMs = now;
    showAll = true;
    queue = rooms;
    queueTotal = rooms.size();
    startNextInQueue();
    rebuildRows();
    updateStatus();
    if (!isCheckingAll() && onCheckAllFinished) onCheckAllFinished();   // every room was fresh already
}

void ConnectWhosHere::startNextInQueue()
{
    while (!queue.isEmpty()) {
        const String g = queue[0];
        queue.remove(0);
        auto f = results.find(g);
        // a room checked in the last 30 seconds keeps its result (no need to pop in again)
        if (f != results.end() && Time::getMillisecondCounterHiRes() - f->second.checkedAtMs < roomCooldownMs) continue;
        startPeekOf(g);
        return;
    }
}

void ConnectWhosHere::startPeekOf (const String & group)
{
    Component::SafePointer<ConnectWhosHere> safeThis(this);
    const bool started = peekClient.startPeek(getHost(), getPort(), peekName(), group,
        [safeThis, group] (const PeekClient::Result & res) {
            if (!safeThis) return;
            RoomResult rr;
            rr.success = res.success;
            rr.error = res.error;
            rr.people = res.people;
            rr.checkedAtMs = Time::getMillisecondCounterHiRes();
            safeThis->results[group] = rr;
            safeThis->peekingRoom.clear();
            if (safeThis->onResultsChanged) safeThis->onResultsChanged();
            // next room after a short pause, so it isn't a burst of joins
            if (!safeThis->queue.isEmpty())
                Timer::callAfterDelay(1500, [safeThis] {
                    if (!safeThis) return;
                    safeThis->startNextInQueue();
                    safeThis->updateStatus();
                    if (!safeThis->isCheckingAll() && safeThis->onCheckAllFinished) safeThis->onCheckAllFinished();
                });
            else if (safeThis->showAll && safeThis->onCheckAllFinished) safeThis->onCheckAllFinished();
            safeThis->rebuildRows();
            safeThis->updateStatus();
        });
    if (started) { peekingRoom = group; if (onResultsChanged) onResultsChanged(); }
}

void ConnectWhosHere::rebuildRows()
{
    rows.clearQuick();
    auto addRoom = [this] (const String & room) {
        Row h; h.header = true; h.room = room;
        rows.add(h);
        auto f = results.find(room);
        if (f == results.end() || !f->second.success) return;
        for (auto & p : f->second.people) {
            Row r; r.room = room; r.person = p; r.roundTripMs = estimateRoundTrip(p);
            rows.add(r);
        }
    };
    if (showAll) {
        // every room checked, in the order of the room list
        for (auto & room : getRooms()) if (results.find(room) != results.end()) addRoom(room);
    } else if (shownRoom.isNotEmpty() && results.find(shownRoom) != results.end()) {
        addRoom(shownRoom);
    }
    rowsList->updateContent();
    rowsList->repaint();
}

void ConnectWhosHere::updateStatus()
{
    const double now = Time::getMillisecondCounterHiRes();
    String t;
    if (peekingRoom.isNotEmpty()) {
        if (queueTotal > 0 && (showAll && (queue.size() > 0 || peekingRoom.isNotEmpty())))
            t << TRANS("Checking ") << (queueTotal - queue.size()) << TRANS(" of ") << queueTotal << ": " << peekingRoom << "...";
        else
            t << TRANS("Checking ") << peekingRoom << "...";
    }
    else if (!queue.isEmpty()) {
        t << TRANS("Checking ") << (queueTotal - queue.size()) << TRANS(" of ") << queueTotal << "...";
    }
    else if (showAll && queueTotal > 0) {
        t << TRANS("Checked all ") << queueTotal << TRANS(" rooms.");
    }
    else if (shownRoom.isNotEmpty() && results.find(shownRoom) != results.end()) {
        const int secs = (int) ((now - results[shownRoom].checkedAtMs) / 1000.0);
        t << TRANS("Checked ") << shownRoom << " " << secs << TRANS(" s ago. Press \"Who?\" to check again.");
    }
    else {
        t = TRANS("Press \"Who?\" on a room, or Check all rooms.");
    }
    const double wait = checkAllCooldownMs - (now - lastCheckAllMs);
    const bool busy = peekClient.isBusy() || !queue.isEmpty();
    checkAllButton->setEnabled(!busy && wait <= 0.0);
    checkAllButton->setButtonText(wait > 0.0 && !busy ? TRANS("Check all (wait ") + String((int) std::ceil(wait / 1000.0)) + "s)"
                                                       : TRANS("Check all rooms"));
    // how your last message went: kept until the next one (unless a room check is running)
    Colour c = Colours::whitesmoke.withAlpha(0.75f);
    if (msgStatus.isNotEmpty() && (msgSending || !isCheckingAll())) {
        t = msgStatus;
        if (msgOutcome > 0) c = Colour(0xff48f773);
        else if (msgOutcome < 0) c = Colour(0xffff6b5b);
    }
    statusLabel->setColour(Label::textColourId, c);
    messageButton->setEnabled(!busy && selectedPersonRow() >= 0);
    statusLabel->setText(t, dontSendNotification);
}

int ConnectWhosHere::selectedPersonRow() const
{
    const int r = rowsList->getSelectedRow();
    return (r >= 0 && r < rows.size() && !rows.getReference(r).header) ? r : -1;
}

void ConnectWhosHere::askToMessage (int row)
{
    if (row < 0 || row >= rows.size() || rows.getReference(row).header) return;
    if (peekClient.isBusy() || !queue.isEmpty()) return;
    const String room = rows.getReference(row).room;
    const String toUser = rows.getReference(row).person.name;
    const String pn = peekName();

    auto * aw = new AlertWindow(TRANS("Message ") + toUser,
                                TRANS("Sends a private chat message to ") + toUser + TRANS(" in \"") + room + "\". "
                                + TRANS("Your name shown in other rooms (") + pn + TRANS(") briefly joins their room to deliver it, so others there see it join and leave. ")
                                + TRANS("Your name is added at the end. They can't reply to you unless you're in the same room."),
                                MessageBoxIconType::NoIcon, this);
    aw->addTextEditor("msg", "", TRANS("Message:"));
    if (auto * ed = aw->getTextEditor("msg")) ed->setInputRestrictions(500);
    aw->addButton(TRANS("Send"), 1, KeyPress(KeyPress::returnKey));
    aw->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));

    Component::SafePointer<ConnectWhosHere> safeThis (this);
    aw->enterModalState(true, ModalCallbackFunction::create([safeThis, aw, room, toUser] (int result) {
        if (result != 1 || safeThis == nullptr) return;
        const String text = aw->getTextEditorContents("msg").trim();
        if (text.isNotEmpty()) safeThis->sendMessage(room, toUser, text);
    }), true);   // the window deletes itself after this callback
}

void ConnectWhosHere::sendMessage (const String & room, const String & toUser, const String & text)
{
    if (peekClient.isBusy()) return;
    String me = getMyName ? getMyName().trim() : String();
    if (me.isEmpty()) me = processor.getCurrentUsername().trim();
    const String sig = String(CharPointer_UTF8("\n\xe2\x80\x94 ")) + TRANS("from ") + (me.isNotEmpty() ? me : String("a SonobusTW user"))
                       + " " + TRANS("(sent from outside your room, replies won't reach me)");

    Component::SafePointer<ConnectWhosHere> safeThis (this);
    const bool started = peekClient.startMessage(getHost(), getPort(), peekName(), room, toUser, text + sig,
        [safeThis, toUser, room, text] (const PeekClient::Result & res) {
            if (!safeThis) return;
            safeThis->msgSending = false;
            safeThis->msgStatusAtMs = Time::getMillisecondCounterHiRes();
            safeThis->msgStatus = PeekClient::messageOutcomeText(res, toUser);
            safeThis->msgOutcome = PeekClient::messageOutcomeOk(res) ? 1 : -1;
            safeThis->updateStatus();
            if (safeThis->onMessageResult) safeThis->onMessageResult(room, toUser, text, res);
        });
    msgStatusAtMs = Time::getMillisecondCounterHiRes();
    msgSending = started;
    msgOutcome = started ? 0 : -1;
    msgStatus = started ? TRANS("Sending to ") + toUser + "..." : TRANS("Couldn't send right now - try again in a moment.");
    updateStatus();
}

void ConnectWhosHere::timerCallback()
{
    updateStatus();
}

Image ConnectWhosHere::twTestPicture (const String & room, const Array<PeekClient::Result::Person> & people, int width, int height)
{
    RoomResult rr;
    rr.success = true;
    rr.people = people;
    rr.checkedAtMs = Time::getMillisecondCounterHiRes();
    results[room] = rr;
    showAll = false;
    shownRoom = room;
    setSize(width, height);
    rebuildRows();
    resized();
    return createComponentSnapshot(getLocalBounds(), true, 2.0f);
}
