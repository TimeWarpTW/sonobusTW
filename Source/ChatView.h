// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2021 Jesse Chappell


#pragma once

#include <JuceHeader.h>

#include "SonobusPluginProcessor.h"
#include "SonoDrawableButton.h"
#include <map>

class FocusTextEditor : public TextEditor
{
public:
    
    FocusTextEditor(const String & name = {}) : TextEditor(name) {}

    void focusGained (FocusChangeType) override;

    std::function<void(FocusChangeType)> onFocusGained;
};

// TW250: a small box under the chat's typing area listing who came into the room and who left, with the time.
// Each line goes after 30 minutes and it keeps at most 20, so it never grows (separate from the chat, so
// typing stays quick).
class TwComingsGoings : public Component, public SettableTooltipClient, private Timer
{
public:
    void add (const String & user, bool came)
    {
        entries.add({ Time::getCurrentTime(), user, came });
        while (entries.size() > maxEntries) entries.remove(0);
        if (!isTimerRunning()) startTimer(jmin(5, jmax(1, keepSeconds() / 4)) * 1000);   // (checked every 5 s)
        repaint();
    }
    int count() const { return entries.size(); }
    String lineText (int i) const { const auto & e = entries.getReference(i); return e.when.toString(false, true, false) + "  " + e.user + (e.came ? " came in" : " left"); }
    void paint (Graphics & g) override;
    // TW254: drag the bottom edge to make it taller or shorter (double-click it: back to the usual size)
    std::function<void (int newHeight, bool done)> onDragHeight;
    static constexpr int gripH = 8;
    bool onGrip (int y) const { return y >= getHeight() - gripH; }
    void mouseMove (const MouseEvent & e) override { setMouseCursor(onGrip(e.y) ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor); }
    void mouseEnter (const MouseEvent &) override { repaint(); }
    void mouseExit (const MouseEvent &) override { setMouseCursor(MouseCursor::NormalCursor); repaint(); }
    void mouseDown (const MouseEvent & e) override { dragging = onGrip(e.y); dragStartH = getHeight(); }
    void mouseDrag (const MouseEvent & e) override { if (dragging && onDragHeight) onDragHeight(dragStartH + e.getDistanceFromDragStartY(), false); }
    void mouseUp (const MouseEvent & e) override { if (dragging && onDragHeight) onDragHeight(dragStartH + e.getDistanceFromDragStartY(), true); dragging = false; }
    void mouseDoubleClick (const MouseEvent & e) override { if (onGrip(e.y) && onDragHeight) onDragHeight(84, true); }
private:
    bool dragging = false;
    int dragStartH = 0;
    void timerCallback() override
    {
        const Time cutoff = Time::getCurrentTime() - RelativeTime::seconds(keepSeconds());
        const int before = entries.size();
        while (!entries.isEmpty() && entries.getReference(0).when < cutoff) entries.remove(0);
        if (entries.isEmpty()) stopTimer();
        if (entries.size() != before) { repaint(); std::cout << "COMINGS " << (before - entries.size()) << " line(s) cleared (older than " << keepSeconds() << " s)" << std::endl; }
    }
    struct Entry { Time when; String user; bool came; };
    Array<Entry> entries;
    static constexpr int maxEntries = 20;
    // 1 minute (TW254; was 30 minutes. Test copies: TW_COMINGS_KEEP_SECS)
    static int keepSeconds() { static const int k = SystemStats::getEnvironmentVariable("TW_COMINGS_KEEP_SECS", {}).isNotEmpty() ? jmax(1, SystemStats::getEnvironmentVariable("TW_COMINGS_KEEP_SECS", {}).getIntValue()) : 60; return k; }
};

class ChatView : public Component
{
public:
    void twNoteComingGoing (const String & user, bool came) { if (mComings) mComings->add(user, came); }   // TW250
    int twComingsCount() const { return mComings ? mComings->count() : 0; }                               // TW250 test copies
    void twApplyThemeText();   // TW239: the Rush theme's colours on the heading
    void twTestSend (const String & text) { mChatSendTextEditor->setText(text, false); commitChatMessage(); }   // test copies
    String twTestSaveText() const { return twOlderChatText() + mChatTextEditor->getText(); }   // TW249 test copies: what Save Chat saves
    int twTestShownFrom() const { return mTwRenderedFrom; }   // TW249 test copies
    void twTestRequestClick() { if (mRequestSongButton) mRequestSongButton->triggerClick(); }   // TW253 test copies

    ChatView(SonobusAudioProcessor& proc, AooServerConnectionInfo & connectinfo);
    ~ChatView();

    std::function<void()> onRequestSong;   // TW253: the Request a song button under the heading

    void paint (Graphics&) override;
    void resized() override;

    void addNewChatMessage(const SBChatEvent & mesg, bool refresh=true);
    void addNewChatMessages(const Array<SBChatEvent> & mesgs, bool refresh=false);
    void refreshMessages(); // only new ones not yet rendered
    void refreshAllMessages(); // re-render all messages

    void clearAll();

    bool haveNewSinceLastView() const;
    void setFocusToChat();

    void setUseFixedWidthFont(bool flag);

    bool keyPressed (const KeyPress & key) override;

    void mouseDown (const MouseEvent& event)  override;
    void mouseUp (const MouseEvent& event)  override;
    void mouseDrag (const MouseEvent& event)  override;
    void mouseMove (const MouseEvent& event)  override;

    void visibilityChanged() override;

    void chatTabChanged (int tabindex);
    void chatTabRightClicked (int tabindex);

protected:

    void processNewChatMessages(int index, int count);
    void commitChatMessage();

    void showMenu(bool show);
    void showSaveChat();

    void showTabMenu(bool show);
    void updatePrivateChatMap();
    void appendPrivateChatTab(const String & name, bool setcurrent=false);
    void deletePrivateChatTab(int index);
    void setMesgUnreadForTab(int index, bool flag);
    void setMesgUnreadForTab(const String & name, bool flag);

    Colour getOrGenerateUserColor(const String & name);
    
    void updateFontSizes();
    void updateTitles();
    
    bool parseStringForUrl(const String & str, Array<Range<int> > & retranges);

    bool findUrlAtPos(juce::Point<int>, String & retstr);

    void chatTextGainedFocus(FocusChangeType ctype);
    void chatTextLostFocus();

    SonobusAudioProcessor& processor;
    AooServerConnectionInfo & currConnectionInfo;

    double mLastChatMessageStamp = 0.0;
    double mLastChatShowTimeStamp = 0.0;
    double mLastChatUserMessageStamp = 0.0;

    double mLastChatViewStamp = 0.0;

    std::map<String,int> mLastPrivateChatViewEventIndex;
    int mLastGlobalViewEventIndex = 0;
    
    bool mUserScrolled = false;

    bool mKeyboardVisible = false;
    uint32 mKeyboardShownStamp = 0;
    
    uint32 mLastUrlCheckStampMs = 0;
    bool mOverUrl = false;

    MouseCursor mHandCursor = { MouseCursor::PointingHandCursor };
    MouseCursor mTextCursor = { MouseCursor::IBeamCursor };

    int lastShownCount = 0;
    int mTwRenderedFrom = 0;   // TW249: the chat window shows messages from here on (the latest few hundred)
    String twOlderChatText() const;   // TW249: the messages before that, as plain text (for Save Chat)

    std::unique_ptr<TabbedButtonBar> mChatTabs;
    std::unique_ptr<Component> mChatContainer;
    std::unique_ptr<TextEditor> mChatTextEditor;
    std::unique_ptr<FocusTextEditor> mChatSendTextEditor;
    std::unique_ptr<SonoDrawableButton> mMenuButton;
    std::unique_ptr<SonoDrawableButton> mCloseButton;
    std::unique_ptr<Label> mTitleLabel;
    std::unique_ptr<SonoDrawableButton> mChatTabMenuButton;
    std::unique_ptr<SonoDrawableButton> mSendButton;
    std::unique_ptr<TwComingsGoings> mComings;   // TW250
    int mComingsItem = -1;                       // TW254: its place in chatContainerBox (to change its height)
public:
    void twTestComingsHeight (int h) { if (mComings && mComings->onDragHeight) mComings->onDragHeight(h, true); }
    int twComingsHeight() const { return mComings ? mComings->getHeight() : 0; }
private:
    std::unique_ptr<SonoDrawableButton> mRequestSongButton;   // TW253
    std::unique_ptr<SonoDrawableButton> mRequestArrowButton;  // TW253: to everyone / only the chart leader
    // TW259: the two together in one row, so the row can move to the bottom of the Song requests window while
    // that's open (and come back here when it closes)
    struct RequestRow : public Component {
        Component * button = nullptr, * arrow = nullptr;
        void resized() override {
            auto r = getLocalBounds();
            if (arrow) arrow->setBounds(r.removeFromRight(30));
            r.removeFromRight(2);
            if (button) button->setBounds(r);
        }
    };
    std::unique_ptr<RequestRow> mRequestRow;
    int mRequestItem = -1;       // its place in chatContainerBox (height 0 while it's away)
    bool mRequestRowHere = true;
public:
    Component * getRequestRow() { return mRequestRow.get(); }
    // TW259: true = the row is shown under the Chat heading; false = it's away (in the Song requests window)
    void setRequestRowHere (bool here);
    bool isRequestRowHere() const { return mRequestRowHere; }
private:
    void showRequestToMenu();
public:
    void twTestRequestTo (bool onlyLeader) { processor.setRequestsOnlyLeader(onlyLeader); updateRequestTip(); }
private:
    void updateRequestTip();

    // URL position list
    struct cmpRange {
        bool operator()(const Range<int>& a, const Range<int>& b) const {
            return a.getStart() < b.getStart();
        }
    };

    typedef std::map<Range<int>, String, cmpRange> RangeStringMap;
    RangeStringMap mUrlRanges;

    //Array<Range<int> > mUrlRanges;

    // key is username, value is tab index
    typedef std::map<String,int> PrivateChatMap;
    PrivateChatMap mPrivateChatMap;
    
    std::unique_ptr<FileChooser> mFileChooser;


    Font mChatNameFont;
    Font mChatMesgFont;
    Font mChatMesgFixedFont;
    Font mChatEditFont;
    Font mChatEditFixedFont;
    Font mChatSpacerFont;
    String mLastChatEventFrom;
    std::map<String,Colour> mChatUserColors;

    FlexBox mainBox;
    FlexBox titleBox;
    FlexBox chatContainerBox;
    FlexBox chatTextBox;
    FlexBox chatSendBox;
    FlexBox chatTabsBox;



    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChatView)
};
