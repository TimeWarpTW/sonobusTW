// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2020 Jesse Chappell



#include "ChatView.h"
#include "GenericItemChooser.h"
#include "SonoLookAndFeel.h"
#include "TWTheme.h"

void FocusTextEditor::focusGained (FocusChangeType gtype)
{
    TextEditor::focusGained(gtype);

    if (onFocusGained != nullptr) {
        onFocusGained(gtype);
    }
}

class SonobusChatTabbedButtonBar : public TabbedButtonBar
{
public:
    SonobusChatTabbedButtonBar(TabbedButtonBar::Orientation orientation, ChatView & editor_) : TabbedButtonBar(orientation), editor(editor_) {

    }

    void currentTabChanged (int newCurrentTabIndex, const String& newCurrentTabName) override {

        editor.chatTabChanged(newCurrentTabIndex);
    }
    
    void popupMenuClickOnTab (int index, const String&) override {
        DBG("right clicked on tab: " << index);
        editor.chatTabRightClicked(index);
    }

protected:
    ChatView & editor;

};


ChatView::ChatView(SonobusAudioProcessor& proc, AooServerConnectionInfo & connectinfo) : processor(proc), currConnectionInfo(connectinfo)
{
    updateFontSizes();

    setOpaque(true);

    int menubuttw = 36;
    int minitemheight = 36;
    int titleheight = 32;
    int minButtonWidth = 90;
    int tabheight = 30;
#if JUCE_IOS || JUCE_ANDROID
    // make the button heights a bit more for touchscreen purposes
    minitemheight = 44;
    menubuttw = 40;
    titleheight = 34;
    tabheight = 36;
#endif
    int chatsendh = minitemheight + 16;
    
    mTitleLabel = std::make_unique<Label>("title", TRANS("Chat"));
    mTitleLabel->setJustificationType(Justification::centred);
    mTitleLabel->setFont(Font(18, Font::bold));
    mTitleLabel->setColour(Label::textColourId, Colour(0xeeffffff));
    twApplyThemeText();

    mChatTabs = std::make_unique<SonobusChatTabbedButtonBar>(TabbedButtonBar::Orientation::TabsAtBottom, *this);
    mChatTabs->setMinimumTabScaleFactor(0.2f);
    //mChatTabs->setColour(TabbedButtonBar::frontTextColourId, Colour::fromFloatRGBA(0.4, 0.8, 1.0, 1.0));
    mChatTabs->setColour(TabbedButtonBar::frontOutlineColourId, Colour::fromFloatRGBA(0.5, 0.9, 1.0, 0.7));
    
    mChatTextEditor = std::make_unique<TextEditor>();
    mChatTextEditor->setReadOnly(true);
    mChatTextEditor->setMultiLine(true);
    mChatTextEditor->setScrollbarsShown(true);
    mChatTextEditor->setScrollToShowCursor(false);
    mChatTextEditor->addMouseListener(this, false);
    mChatTextEditor->setTitle(TRANS("Chat Text"));

    mChatSendTextEditor = std::make_unique<FocusTextEditor>();
    mChatSendTextEditor->setMultiLine(true);
    mChatSendTextEditor->setScrollbarsShown(true);
    mChatSendTextEditor->setTextToShowWhenEmpty(TRANS("Enter message here..."), Colour(0x88bbbbbb));
    mChatSendTextEditor->setTitle(TRANS("Message Text"));
    mChatSendTextEditor->onReturnKey = [this]() {
        commitChatMessage();
    };
    mChatSendTextEditor->onFocusGained = [this](FocusChangeType gtype) {
        chatTextGainedFocus(gtype);
    };
    mChatSendTextEditor->onFocusLost = [this]() {
        chatTextLostFocus();
    };


    mChatSendTextEditor->setFont(processor.getChatUseFixedWidthFont() ? mChatEditFixedFont : mChatEditFont);

    mCloseButton = std::make_unique<SonoDrawableButton>("x", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> ximg(Drawable::createFromImageData(BinaryData::x_icon_svg, BinaryData::x_icon_svgSize));
    mCloseButton->setImages(ximg.get());
    mCloseButton->setTitle(TRANS("Close Chat"));
    mCloseButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mCloseButton->onClick = [this]() {
        setVisible(false);
    };

    mSendButton = std::make_unique<SonoDrawableButton>("x", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> simg(Drawable::createFromImageData(BinaryData::send_svg, BinaryData::send_svgSize));
    mSendButton->setImages(simg.get());
    mSendButton->setTitle(TRANS("Send Message"));
    mSendButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mSendButton->setAlpha(0.6f);
    mSendButton->setWantsKeyboardFocus(false);
    mSendButton->onClick = [this]() {
        commitChatMessage();
    };

    mMenuButton = std::make_unique<SonoDrawableButton>("menu", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> dotsimg(Drawable::createFromImageData(BinaryData::dots_svg, BinaryData::dots_svgSize));
    mMenuButton->setTitle(TRANS("Chat Menu"));
    mMenuButton->setImages(dotsimg.get());
    mMenuButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mMenuButton->onClick = [this]() {
        showMenu(true);
    };
        
    mChatTabMenuButton = std::make_unique<SonoDrawableButton>("menu", DrawableButton::ButtonStyle::ImageFitted);
    //std::unique_ptr<Drawable> dotsimg(Drawable::createFromImageData(BinaryData::dots_svg, BinaryData::dots_svgSize));
    mChatTabMenuButton->setTitle(TRANS("Chat Menu"));
    mChatTabMenuButton->setImages(dotsimg.get());
    mChatTabMenuButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
    mChatTabMenuButton->onClick = [this]() {
        showTabMenu(true);
    };

    
    //mChatSendButton = std::make_unique<TextButton>();
    //mChatSendButton->setButtonText(TRANS("Send"));
    //mChatSendButton->onClick = [this]() { commitChatMessage(); };

    mChatTabs->addTab(TRANS("ALL"), Colour::fromFloatRGBA(0.1, 0.1, 0.1, 1.0), 0);
    
    addAndMakeVisible(mChatTabs.get());
    addAndMakeVisible(mChatTextEditor.get());
    addAndMakeVisible(mChatSendTextEditor.get());
    addAndMakeVisible(mCloseButton.get());
    addAndMakeVisible(mTitleLabel.get());
    addAndMakeVisible(mMenuButton.get());
    addAndMakeVisible(mChatTabMenuButton.get());
    addAndMakeVisible(mSendButton.get());
    // TW253: Request a song (the same as the toolbar's song request button: its icon, its colour)
    mRequestSongButton = std::make_unique<SonoDrawableButton>("requestsong", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    {
        const String text = TRANS("Request a song");
        const Font tf(54.0f, Font::bold);
        const int tw = (int) std::ceil(tf.getStringWidthFloat(text));
        Image img(Image::ARGB, 100 + 14 + tw + 6, 100, true);
        {
            Graphics g(img);
            g.setColour(Colour(0xffe8a33d));
            g.setFont(Font(80.0f, Font::bold));
            g.drawText(String(CharPointer_UTF8("\xe2\x99\xab")), juce::Rectangle<int>(0, 6, 70, 94), Justification::centred);
            g.setFont(Font(52.0f, Font::bold));
            g.drawText("+", juce::Rectangle<int>(56, -4, 42, 56), Justification::centred);
            g.setFont(tf);
            g.drawText(text, juce::Rectangle<int>(114, 0, tw + 6, 100), Justification::centredLeft);
        }
        DrawableImage d;
        d.setImage(img);
        mRequestSongButton->setImages(&d);
    }
    mRequestSongButton->setForegroundImageRatio(0.82f);
    mRequestSongButton->setColour(DrawableButton::backgroundOnColourId, Colour::fromFloatRGBA(0.2, 0.2, 0.2, 0.7));
    mRequestSongButton->setTooltip(TRANS("Show/Hide Song Requests"));
    mRequestSongButton->setTitle(TRANS("Request a song"));
    mRequestSongButton->onClick = [this]() { if (onRequestSong) onRequestSong(); };
    mRequestRow = std::make_unique<RequestRow>();   // TW259
    mRequestRow->addAndMakeVisible(mRequestSongButton.get());
    mRequestRow->button = mRequestSongButton.get();
    addAndMakeVisible(mRequestRow.get());
    // the arrow on its right: send your requests to everyone, or only the chart leader
    mRequestArrowButton = std::make_unique<SonoDrawableButton>("requestto", DrawableButton::ButtonStyle::ImageOnButtonBackground);
    {
        Image img(Image::ARGB, 60, 100, true);
        {
            Graphics g(img);
            g.setColour(Colour(0xffe8a33d));
            Path p;
            p.addTriangle(8.0f, 36.0f, 52.0f, 36.0f, 30.0f, 66.0f);
            g.fillPath(p);
        }
        DrawableImage d;
        d.setImage(img);
        mRequestArrowButton->setImages(&d);
    }
    mRequestArrowButton->setForegroundImageRatio(0.62f);
    mRequestArrowButton->setTitle(TRANS("Who sees your song requests"));
    mRequestArrowButton->onClick = [this]() { showRequestToMenu(); };
    mRequestRow->addAndMakeVisible(mRequestArrowButton.get());
    mRequestRow->arrow = mRequestArrowButton.get();
    updateRequestTip();

    mComings = std::make_unique<TwComingsGoings>();   // TW250: who came and went
    addAndMakeVisible(mComings.get());
    mComings->setTooltip(TRANS("Drag the bottom edge to make this taller or shorter (double-click it for the usual size). Lines clear after 1 minute."));
    mComings->onDragHeight = [this] (int h, bool done) {   // TW254
        if (mComingsItem < 0) return;
        h = jlimit(36, jmax(60, getHeight() / 2), h);
        chatContainerBox.items.getReference(mComingsItem).height = (float) h;
        resized();
        if (done) { processor.setComingsHeight(h); std::cout << "COMINGS box height now " << h << std::endl; }
    };


    titleBox.items.clear();
    titleBox.flexDirection = FlexBox::Direction::row;
    titleBox.items.add(FlexItem(4, 4).withMargin(0).withFlex(0));
    titleBox.items.add(FlexItem(menubuttw, 4, *mCloseButton).withMargin(0).withFlex(0));
    titleBox.items.add(FlexItem(minButtonWidth, 4, *mTitleLabel).withMargin(0).withFlex(1));
    titleBox.items.add(FlexItem(menubuttw, 4, *mMenuButton).withMargin(0).withFlex(0));
    titleBox.items.add(FlexItem(4, 4).withMargin(0).withFlex(0));

    chatTextBox.items.clear();
    chatTextBox.flexDirection = FlexBox::Direction::row;
    chatTextBox.items.add(FlexItem(4, 4).withMargin(0));
    chatTextBox.items.add(FlexItem(minButtonWidth, minitemheight, *mChatTextEditor).withMargin(0).withFlex(1));
    chatTextBox.items.add(FlexItem(4, 4).withMargin(0));

    chatSendBox.items.clear();
    chatSendBox.flexDirection = FlexBox::Direction::row;
    chatSendBox.items.add(FlexItem(4, 4).withMargin(0));
    chatSendBox.items.add(FlexItem(minButtonWidth, minitemheight, *mChatSendTextEditor).withMargin(0).withFlex(1));
    //chatSendBox.items.add(FlexItem(4, 4).withMargin(0));
    //chatSendBox.items.add(FlexItem(minKnobWidth, minitemheight, *mChatSendButton).withMargin(0));
    chatSendBox.items.add(FlexItem(4, 4).withMargin(0));

    chatTabsBox.items.clear();
    chatTabsBox.flexDirection = FlexBox::Direction::row;
    chatTabsBox.items.add(FlexItem(4, 4).withMargin(0));
    chatTabsBox.items.add(FlexItem(minButtonWidth, tabheight, *mChatTabs).withMargin(0).withFlex(1));
    chatTabsBox.items.add(FlexItem(4, 4).withMargin(0));
    chatTabsBox.items.add(FlexItem(menubuttw, tabheight, *mChatTabMenuButton).withMargin(2).withFlex(0));
    chatTabsBox.items.add(FlexItem(2, 4).withMargin(0));

    chatContainerBox.items.clear();
    chatContainerBox.flexDirection = FlexBox::Direction::column;
    chatContainerBox.items.add(FlexItem(minButtonWidth, titleheight, titleBox).withMargin(0).withFlex(0));
    chatContainerBox.items.add(FlexItem(2, 4).withMargin(0));
    mRequestItem = chatContainerBox.items.size();   // TW259: the row (and the gap under it) shrink to nothing while it's away
    chatContainerBox.items.add(FlexItem(minButtonWidth, mRequestRowHere ? 32.0f : 0.0f, *mRequestRow).withMargin(FlexItem::Margin(0, 4, 0, 4)).withFlex(0));   // TW253
    chatContainerBox.items.add(FlexItem(2, mRequestRowHere ? 4.0f : 0.0f).withMargin(0));
    mComingsItem = chatContainerBox.items.size();   // TW254: its height can be dragged (remembered)
    chatContainerBox.items.add(FlexItem(minButtonWidth, (float) jlimit(36, 600, processor.getComingsHeight()), *mComings).withMargin(FlexItem::Margin(0, 4, 0, 4)).withFlex(0));   // TW250: above the chat
    chatContainerBox.items.add(FlexItem(2, 4).withMargin(0));
    chatContainerBox.items.add(FlexItem(minButtonWidth, minitemheight, chatTextBox).withMargin(0).withFlex(1));
    //chatContainerBox.items.add(FlexItem(2, 1).withMargin(0));
    chatContainerBox.items.add(FlexItem(minButtonWidth, tabheight, chatTabsBox).withMargin(0).withFlex(0));
    chatContainerBox.items.add(FlexItem(2, 4).withMargin(0));
    chatContainerBox.items.add(FlexItem(minButtonWidth, chatsendh, chatSendBox).withMargin(0).withFlex(0));
    chatContainerBox.items.add(FlexItem(2, 4).withMargin(0));

    mainBox.items.clear();
    mainBox.flexDirection = FlexBox::Direction::row;
    mainBox.items.add(FlexItem(minButtonWidth, 4, chatContainerBox).withMargin(0).withFlex(1));

    //setFocusContainerType(FocusContainerType::keyboardFocusContainer);

    refreshAllMessages();
    updateTitles();
}

void ChatView::setRequestRowHere (bool here)
{
    if (here == mRequestRowHere) return;
    mRequestRowHere = here;
    if (here) addAndMakeVisible(mRequestRow.get());   // (takes it back from the Song requests window)
    if (mRequestItem >= 0 && mRequestItem + 1 < chatContainerBox.items.size()) {
        auto & row = chatContainerBox.items.getReference(mRequestItem);
        auto & gap = chatContainerBox.items.getReference(mRequestItem + 1);
        row.minHeight = row.height = here ? 32.0f : 0.0f;   // (these items take their size from minHeight)
        row.associatedComponent = here ? mRequestRow.get() : nullptr;   // (so the chat's layout leaves it alone while it's away)
        gap.minHeight = gap.height = here ? 4.0f : 0.0f;
    }
    resized();
}

ChatView::~ChatView()
{
}

void ChatView::paint (Graphics& g)
{
    g.fillAll (TwTheme::tint(Colour(0xff272727)));
}

void ChatView::resized()
{
    if (mKeyboardVisible) {
        int keybh = 0;
#if JUCE_IOS
        auto * display = Desktop::getInstance().getDisplays().getPrimaryDisplay();
        //int maxheight = display ? display->userArea.getHeight() : 500;
        //int maxwidth = display ? display->userArea.getWidth() : 300;
        keybh = display ? display->keyboardInsets.getBottom() : 0;
        //keybh = maxwidth > 700 ? (maxwidth / 1.8f) : (maxwidth / 1.5f);
        //keybh = jmin(maxheight > 700 ?  350 : 174, keybh);

        if (keybh > 0) {
            keybh -= display ? display->totalArea.getBottom() - getScreenBounds().getBottom() : 0;
        }
        else if (Time::getApproximateMillisecondCounter() < mKeyboardShownStamp + 3000){
            // call resized again shortly for some time until the keyboard height is something
            DBG("Calling delayed resize:" << display->keyboardInsets.getTop() << " " << display->keyboardInsets.getBottom() << " " << display->keyboardInsets.getLeft() << " " <<
                display->keyboardInsets.getRight());
            Component::SafePointer<ChatView> safeThis(this);   // TW249: (the chat may have closed by then)
            Timer::callAfterDelay(200, [safeThis]() {
                if (safeThis) safeThis->resized();
            });
        }
#elif JUCE_ANDROID
        auto * display = Desktop::getInstance().getDisplays().getPrimaryDisplay();
        int maxheight = display ? display->userArea.getHeight() : 500;
        int maxwidth = display ? display->userArea.getWidth() : 300;
        //keybh = display ? display->keyboardInsets.getBottom() : 0;
        keybh = maxwidth > 700 ? (maxheight * 0.35f) : (maxheight * 0.45f);
        //keybh = jmin(maxheight > 700 ?  400 : 190, keybh);
        DBG("Width: " << maxwidth << " height: " << maxheight << " keybh : " << keybh);
#endif
        mainBox.performLayout(getLocalBounds().withTrimmedBottom(keybh).reduced(2));
    }
    else {
        mainBox.performLayout(getLocalBounds().reduced(2));
    }
    

    int bh = 24;
    int bw = 24;
    auto edbounds = mChatSendTextEditor->getBounds();
    mSendButton->setBounds(edbounds.getRight() - bw - 2, edbounds.getBottom() - bh - 2, bw, bh);
    
}

void ChatView::chatTextGainedFocus(FocusChangeType ctype)
{
#if JUCE_IOS || JUCE_ANDROID
    mKeyboardVisible = true;
    mKeyboardShownStamp = Time::getApproximateMillisecondCounter();
    resized();
#endif
}

void ChatView::chatTextLostFocus()
{
#if JUCE_IOS || JUCE_ANDROID
    mKeyboardVisible = false;
    resized();
#endif
}


void ChatView::setUseFixedWidthFont(bool flag) {
    processor.setChatUseFixedWidthFont(flag);
    mChatSendTextEditor->setFont(flag ? mChatEditFixedFont : mChatEditFont);
}

void ChatView::updateFontSizes()
{
    auto offset = processor.getChatFontSizeOffset();

    mChatNameFont = Font((13 + offset) * SonoLookAndFeel::getFontScale());
    mChatMesgFont = Font((16 + offset) * SonoLookAndFeel::getFontScale());
    mChatMesgFixedFont = Font(Font::getDefaultMonospacedFontName(), 15+offset, Font::plain);
    mChatEditFont = Font((14 + offset) * SonoLookAndFeel::getFontScale());
    mChatEditFixedFont = Font(Font::getDefaultMonospacedFontName(), 15+offset, Font::plain);
    mChatSpacerFont = Font(6+offset);

    if (mChatSendTextEditor) {
        mChatSendTextEditor->setFont(processor.getChatUseFixedWidthFont() ? mChatEditFixedFont : mChatEditFont);
    }

}


void ChatView::setFocusToChat()
{
    mChatSendTextEditor->grabKeyboardFocus();
}


void ChatView::updateTitles()
{
    int selindex = mChatTabs->getCurrentTabIndex();
    auto name = selindex >= 0 ? mChatTabs->getTabNames().getReference(selindex) : "";
    bool enabled = selindex > 0 ? processor.isRemotePeerUserInGroup(name) : true;

    String mesg;
    
    mChatSendTextEditor->setEnabled(enabled);
    if (enabled) {
        mesg = TRANS("Enter message here...") + String(" -> ") + name;
    }
    else {
        mesg = name + TRANS(" is not connected");
        mChatSendTextEditor->clear();
    }
    mChatSendTextEditor->setTextToShowWhenEmpty(mesg, Colour(0x88bbbbbb));
    mChatSendTextEditor->repaint();
    auto titletext = TRANS("Chat") + String(" : ") + name;
    mTitleLabel->setText(titletext, dontSendNotification);
}


void ChatView::chatTabChanged (int newCurrentTabIndex)
{
    if (newCurrentTabIndex >= 0) {
        setMesgUnreadForTab(newCurrentTabIndex, false);
    }

    updateTitles();
    refreshAllMessages();
}

void ChatView::chatTabRightClicked (int tabindex)
{
    if (tabindex == 0) return;
    
    Array<GenericItemChooserItem> citems;
    auto name = tabindex >= 0 ? mChatTabs->getTabNames().getReference(tabindex) : "";
    auto mesg = TRANS("Delete Chat with: ") + name;
    citems.add(GenericItemChooserItem(mesg));

    Component* dw = mChatTabs->findParentComponentOfClass<AudioProcessorEditor>();
    if (!dw) dw = mChatTabs->findParentComponentOfClass<Component>();
    juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mChatTabs->getTabButton(tabindex)->getScreenBounds());

    auto callback = [this, tabindex](GenericItemChooser* chooser,int index) mutable {
        if (index == 0)
            deletePrivateChatTab(tabindex);
    };

    GenericItemChooser::launchPopupChooser(citems, bounds, dw, callback, -1, dw ? dw->getHeight()-30 : 0);
}


void ChatView::updatePrivateChatMap()
{
    mPrivateChatMap.clear();
    
    auto names = mChatTabs->getTabNames();
    
    for (int i=1; i < names.size(); ++i) {
        mPrivateChatMap.insert(PrivateChatMap::value_type(names[i], i));
    }
}


void ChatView::showTabMenu(bool show)
{
    Array<GenericItemChooserItem> items;

    items.add(GenericItemChooserItem(TRANS("Delete Selected Tab"), {}, nullptr, false, mChatTabs->getCurrentTabIndex() == 0));

    items.add(GenericItemChooserItem(TRANS("Private Chat with:"), {}, nullptr, true, true));

    for (int i=0; i < processor.getNumberRemotePeers(); ++i) {
        auto username = processor.getRemotePeerUserName(i);
        auto inuse = mPrivateChatMap.find(username) != mPrivateChatMap.end();
        items.add(GenericItemChooserItem(username, {}, nullptr, false, false));
    }

    Component* dw = mChatTabMenuButton->findParentComponentOfClass<AudioProcessorEditor>();
    if (!dw) dw = mChatTabMenuButton->findParentComponentOfClass<Component>();
    juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mChatTabMenuButton->getScreenBounds());

    SafePointer<ChatView> safeThis(this);

    auto callback = [safeThis,dw,bounds](GenericItemChooser* chooser,int index) mutable {
        if (!safeThis) return;

        if (index == 0) {
            // delete selected
            Array<GenericItemChooserItem> citems;
            auto mesg = TRANS("Confirm Delete Chat with: ") + safeThis->mChatTabs->getCurrentTabName();
            citems.add(GenericItemChooserItem(mesg));

            auto callback = [safeThis](GenericItemChooser* chooser,int index) mutable {
                if (!safeThis) return;

                safeThis->deletePrivateChatTab(safeThis->mChatTabs->getCurrentTabIndex());
            };

            GenericItemChooser::launchPopupChooser(citems, bounds, dw, callback, -1, dw ? dw->getHeight()-30 : 0);
        } else if (index >= 1) {
            int adjindex = index - 2;

            auto name = safeThis->processor.getRemotePeerUserName(adjindex);
            auto found = safeThis->mPrivateChatMap.find(name);
            if (found != safeThis->mPrivateChatMap.end()) {
                safeThis->mChatTabs->setCurrentTabIndex(found->second);
            } else {
                safeThis->appendPrivateChatTab(name, true);
            }
        }
    };

    GenericItemChooser::launchPopupChooser(items, bounds, dw, callback, -1, dw ? dw->getHeight()-30 : 0);
}



void ChatView::mouseDown (const MouseEvent& event)
{

}


bool ChatView::findUrlAtPos(Point<int> pos, String & retstr)
{
    // check for URL at this position
    auto index = mChatTextEditor->getTextIndexAt(pos.x, pos.y);
    DBG("Looking for URL at: index " << index);

    auto foundnext = mUrlRanges.upper_bound(Range<int>(index,index));

    if (!mUrlRanges.empty() && foundnext != mUrlRanges.begin()) {
        // check the one prior
        --foundnext;

        if (foundnext->first.contains(index)) {
            retstr = foundnext->second;
            return true;
        }
    }
    return false;
}


void ChatView::mouseUp (const MouseEvent& event)
{
    if (event.eventComponent == mChatTextEditor.get()) {
        if (event.getDistanceFromDragStart() < 4) {
            auto pos = event.getPosition();

            // check for URL at this position
            String urlstr;
            if (findUrlAtPos(pos, urlstr)) {
                URL url(urlstr);
                if (url.isWellFormed()) {
                    url.launchInDefaultBrowser();
                }
            }
        }
    }
}

void ChatView::mouseMove (const MouseEvent& event)
{
    if (event.eventComponent == mChatTextEditor.get()) {
        auto nowtimems = Time::getApproximateMillisecondCounter();
        if (nowtimems > mLastUrlCheckStampMs + 200) {
            auto pos = event.getPosition();
            String urlstr;

            auto over = findUrlAtPos(pos, urlstr);
            if (over != mOverUrl) {
                // set cursor
                if (over) {
                    mChatTextEditor->setMouseCursor(mHandCursor);
                } else {
                    mChatTextEditor->setMouseCursor(mTextCursor);
                }
                mOverUrl = over;
            }

            mLastUrlCheckStampMs = nowtimems;
        }

    }
}

void ChatView::mouseDrag (const MouseEvent& event)
{

}


void ChatView::addNewChatMessage(const SBChatEvent & mesg, bool refresh)
{
    processor.getAllChatEvents().add(mesg);

    if (refresh) {
        refreshMessages();
    }
}

void ChatView::addNewChatMessages(const Array<SBChatEvent> & mesgs, bool refresh)
{
    processor.getAllChatEvents().addArray(mesgs);

    if (refresh) {
        refreshMessages();
    }
}

void ChatView::refreshMessages()
{
    // TW249: a long chat makes typing slow, so the window keeps only the latest 300 messages: when it
    // passes 400, it's shown again from the latest 300 (Save Chat still saves everything)
    if (processor.getAllChatEvents().size() - mTwRenderedFrom > 400) { refreshAllMessages(); return; }
    // only new ones since last refresh
    int count = jmin(processor.getAllChatEvents().size(), jmax(0, processor.getAllChatEvents().size() - lastShownCount));

    if (count > 0) {
        processNewChatMessages(processor.getAllChatEvents().size() - count, count);
    }
}

void ChatView::refreshAllMessages()
{
    // re-render all messages
    lastShownCount = 0;
    mLastChatMessageStamp = 0;
    mLastChatViewStamp = 0;

    mChatTextEditor->clear();
    mUrlRanges.clear();   // (link positions are found again as it's redrawn)
    const int total = processor.getAllChatEvents().size();
    mTwRenderedFrom = jmax(0, total - 300);   // TW249: only the latest 300
    processNewChatMessages(mTwRenderedFrom, total - mTwRenderedFrom);
}

String ChatView::twOlderChatText() const
{
    String out;
    auto & all = processor.getAllChatEvents();
    for (int i = 0; i < jmin(mTwRenderedFrom, all.size()); ++i) {
        const auto & e = all.getReference(i);
        if (e.type == SBChatEvent::SystemType) out << "==  " << e.message << "\n";
        else out << e.from << ": " << e.message << "\n";
    }
    return out;
}

struct FontSizeItemData : public GenericItemChooserItem::UserData
{
public:
    FontSizeItemData(const FontSizeItemData & other) : offset(other.offset) {}
    FontSizeItemData(int offs) : offset(offs) {}

    int offset;
};

void ChatView::showMenu(bool show)
{
    Array<GenericItemChooserItem> items;

    items.add(GenericItemChooserItem(TRANS("Save Chat..."), {}, nullptr, false));
    items.add(GenericItemChooserItem(TRANS("Clear Chat"), {}, nullptr, false));

    if (processor.getChatUseFixedWidthFont()) {
        items.add(GenericItemChooserItem(TRANS("Use Variable Width Font"), {}, nullptr, true));
    } else {
        items.add(GenericItemChooserItem(TRANS("Use Fixed Width Font"), {}, nullptr, true));
    }
    items.add(GenericItemChooserItem(TRANS("Font Size..."), {}, nullptr, false));

    Component* dw = mMenuButton->findParentComponentOfClass<AudioProcessorEditor>();
    if (!dw) dw = mMenuButton->findParentComponentOfClass<Component>();
    juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, mMenuButton->getScreenBounds());

    SafePointer<ChatView> safeThis(this);

    auto callback = [safeThis,dw,bounds](GenericItemChooser* chooser,int index) mutable {
        if (!safeThis) return;

        if (index == 0) {
            // save
            safeThis->showSaveChat();
        } else if (index == 1) {

            Array<GenericItemChooserItem> citems;
            citems.add(GenericItemChooserItem(TRANS("Confirm Clear Chat")));

            auto callback = [safeThis](GenericItemChooser* chooser,int index) mutable {
                if (!safeThis) return;

                safeThis->clearAll();
            };

            GenericItemChooser::launchPopupChooser(citems, bounds, dw, callback, -1, dw ? dw->getHeight()-30 : 0);
        }
        else if (index == 2) {
            // fixed/variable width
            safeThis->setUseFixedWidthFont(!safeThis->processor.getChatUseFixedWidthFont());
            safeThis->refreshAllMessages();
        } else if (index == 3) {
            // font size popup
            Array<GenericItemChooserItem> citems;
            citems.add(GenericItemChooserItem(TRANS("Tiny"), {}, std::make_shared<FontSizeItemData>(-3)));
            citems.add(GenericItemChooserItem(TRANS("Small"), {}, std::make_shared<FontSizeItemData>(-1)));
            citems.add(GenericItemChooserItem(TRANS("Normal"), {}, std::make_shared<FontSizeItemData>(0)));
            citems.add(GenericItemChooserItem(TRANS("Large"), {}, std::make_shared<FontSizeItemData>(2)));
            citems.add(GenericItemChooserItem(TRANS("Huge"), {}, std::make_shared<FontSizeItemData>(4)));

            int selindex = safeThis->processor.getChatFontSizeOffset() + 2;

            auto callback = [safeThis](GenericItemChooser* chooser,int index) mutable {
                if (!safeThis) return;
                auto & selitem = chooser->getItems().getReference(index);
                int offset = 0;
                auto dclitem = std::dynamic_pointer_cast<FontSizeItemData>(selitem.userdata);
                if (dclitem) {
                    offset = dclitem->offset;
                }
                safeThis->processor.setChatFontSizeOffset(offset);
                safeThis->updateFontSizes();
                safeThis->refreshAllMessages();
            };

            //juce::Rectangle<int> bounds =  dw->getLocalArea(nullptr, chooser->getScreenBounds());

            GenericItemChooser::launchPopupChooser(citems, bounds, dw, callback, selindex, dw ? dw->getHeight()-30 : 0, true);
        }
    };

    GenericItemChooser::launchPopupChooser(items, bounds, dw, callback, -1, dw ? dw->getHeight()-30 : 0);
}

void ChatView::clearAll()
{
    mChatTextEditor->clear();
    processor.getAllChatEvents().clearQuick();
    mLastChatMessageStamp = 0;
    mLastChatViewStamp = 0;
    mLastChatUserMessageStamp = 0;
    mLastChatEventFrom.clear();
    lastShownCount = 0;
    mTwRenderedFrom = 0;
    mLastGlobalViewEventIndex = 0;
    mLastPrivateChatViewEventIndex.clear();
    
    mChatTabs->setCurrentTabIndex(0);
    for (int i = mChatTabs->getNumTabs() - 1; i > 0; --i) {
        mChatTabs->removeTab(i);
    }
    
    mUrlRanges.clear();
}


void ChatView::showSaveChat()
{
    SafePointer<ChatView> safeThis (this);

    File recdir; // = File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("SonoBus Setups");

    // TODO - on iOS we need to give it a name first
//#if (JUCE_IOS || JUCE_ANDROID)
    String filename = String("SonoBusChat_") + Time::getCurrentTime().formatted("%Y-%m-%d_%H.%M.%S");
    recdir = File::getSpecialLocation(File::userDocumentsDirectory).getNonexistentChildFile (filename, ".txt");
//#endif

    mFileChooser.reset(new FileChooser(TRANS("Choose a location and name to store the setup"),
                                       recdir,
                                       "*.txt",
                                       true, false, getTopLevelComponent()));



    mFileChooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::doNotClearFileNameOnRootChange,
                               [safeThis] (const FileChooser& chooser) mutable
                               {
        auto results = chooser.getURLResults();
        if (safeThis != nullptr && results.size() > 0)
        {
            auto url = results.getReference (0);

            DBG("Chose file to save chat: " <<  url.toString(false));

            if (url.isLocalFile()) {
                File lfile = url.getLocalFile();

                lfile.replaceWithText(safeThis->twOlderChatText() + safeThis->mChatTextEditor->getText());   // TW249: with the older messages
            }
        }

        if (safeThis) {
            safeThis->mFileChooser.reset();
        }

    }, nullptr);

}



bool ChatView::keyPressed (const KeyPress & key)
{
    DBG("Chat: Got key: " << key.getTextCharacter() << "  isdown: " << (key.isCurrentlyDown() ? 1 : 0) << " keycode: " << key.getKeyCode() << " pcode: " << (int)'p');

    if (mChatSendTextEditor->hasKeyboardFocus(true)) {
        if (key.isKeyCode(KeyPress::returnKey) && (ModifierKeys::currentModifiers.isCtrlDown() || ModifierKeys::currentModifiers.isShiftDown())) {
            // insert line break
            mChatSendTextEditor->insertTextAtCaret("\n");
            return true;
        }
    }
    return false;
}

Colour ChatView::getOrGenerateUserColor(const String & name)
{
    Colour usecolor;
    if (mChatUserColors.find(name) == mChatUserColors.end()) {
        // create a new color for them
        mChatUserColors[name] = usecolor = Colour::fromHSL(Random::getSystemRandom().nextFloat(), 0.5f, 0.8f, 1.0f);
    }
    else {
        usecolor = mChatUserColors[name];
    }
    return usecolor;
}

void ChatView::setMesgUnreadForTab(int index, bool flag)
{
    if (auto button = mChatTabs->getTabButton(index)) {
        if (flag && button->getExtraComponent() == nullptr) {
            std::unique_ptr<Drawable> unreadimg(Drawable::createFromImageData(BinaryData::mesgunread_svg, BinaryData::mesgunread_svgSize));
            auto imgb = std::make_unique<SonoDrawableButton>("", SonoDrawableButton::ImageFitted);
            imgb->setSize(20, 20);
            imgb->setImages(unreadimg.get());
            imgb->setInterceptsMouseClicks(false, false);
            button->setExtraComponent(imgb.release(), TabBarButton::ExtraComponentPlacement::afterText);
        }
        else if (!flag && button->getExtraComponent() != nullptr) {
            button->setExtraComponent(nullptr, TabBarButton::ExtraComponentPlacement::afterText);
        }
    }
}

void ChatView::setMesgUnreadForTab(const String & name, bool flag)
{
    auto found = mPrivateChatMap.find(name);
    if (found != mPrivateChatMap.end()) {
        setMesgUnreadForTab(found->second, flag);
    }
}



void ChatView::appendPrivateChatTab(const String & name, bool setcurrent)
{
    auto usecolor = getOrGenerateUserColor(name);
    mChatTabs->addTab(name, Colour::fromFloatRGBA(0.1, 0.1, 0.1, 1.0), mChatTabs->getNumTabs());
    if (auto button = mChatTabs->getTabButton(mChatTabs->getNumTabs()-1)) {
        button->setColour(TabbedButtonBar::tabTextColourId, usecolor);
        button->setColour(TabbedButtonBar::frontTextColourId, usecolor);
    }
    
    updatePrivateChatMap();
    if (setcurrent) {
        mChatTabs->setCurrentTabIndex(mChatTabs->getNumTabs()-1);
    }
}

void ChatView::deletePrivateChatTab(int index)
{
    if (index > 0 && index < mChatTabs->getNumTabs()) {
        auto othername = mChatTabs->getTabNames().getReference(index);
        auto ourname = currConnectionInfo.userName;
        mChatTabs->removeTab(index);
        
        // also remove all private events to/from them
        auto & allChatEvents = processor.getAllChatEvents();
        
        for (int i=allChatEvents.size()-1; i >= 0; --i) {
            auto & event = allChatEvents.getReference(i);
            if (event.targets.isNotEmpty()) {
                // jlc
                auto targetnames = StringArray::fromTokens(event.targets, "|", "");
                if ((event.from == othername && targetnames.contains(ourname))
                    || (event.from == ourname && event.targets == othername)) // delete if ONLY to them
                {
                    allChatEvents.remove(i);
                    continue;
                }
            }
        }

        updatePrivateChatMap();

        mChatTabs->setCurrentTabIndex(0);
    }
}


void ChatView::twApplyThemeText()
{
    if (mTitleLabel) TwTheme::styleHeading(*mTitleLabel, Colour(0xeeffffff));
    if (mComings) mComings->repaint();
}

// TW250: the "Who came and went" box: a heading, then the latest lines that fit (newest at the bottom)
void TwComingsGoings::paint (Graphics & g)
{
    const bool light = TwTheme::isLight(), rush = TwTheme::rushTitle();
    auto r = getLocalBounds().toFloat();
    g.setColour(light ? Colours::black.withAlpha(0.05f) : Colours::black.withAlpha(0.25f));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(light ? Colours::black.withAlpha(0.15f) : Colours::white.withAlpha(0.12f));
    g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.0f);
    auto area = getLocalBounds().reduced(6, 3);
    const Colour headCol = rush ? TwTheme::rushHeading() : (light ? Colour(0xff444444) : Colour(0xffbbbbbb));
    g.setColour(headCol);
    g.setFont(Font(12.0f, Font::bold));
    g.drawText(TRANS("Who came and went"), area.removeFromTop(15), Justification::centredLeft, true);
    // TW254: the grip on the bottom edge (drag to size it)
    {
        const float cx = getWidth() * 0.5f, gy = getHeight() - 4.0f;
        g.setColour(headCol.withAlpha(isMouseOver() ? 0.7f : 0.35f));
        g.fillRoundedRectangle(cx - 14.0f, gy - 1.0f, 28.0f, 2.5f, 1.2f);
        area.removeFromBottom(TwComingsGoings::gripH - 3);
    }
    const int lineH = 15;
    const int fit = jmax(0, area.getHeight() / lineH);
    if (entries.isEmpty()) {
        g.setColour(headCol.withAlpha(0.6f));
        g.setFont(Font(12.0f, Font::italic));
        g.drawText(TRANS("No one yet"), area.removeFromTop(lineH), Justification::centredLeft, true);
        return;
    }
    const Colour cameCol = rush ? TwTheme::rushBrightBlue() : (light ? Colour(0xff1f7a3c) : Colour(0xff8fe39a));
    const Colour leftCol = rush ? TwTheme::rushPink() : (light ? Colour(0xffa8323a) : Colour(0xffff9e9e));
    g.setFont(Font(13.0f));
    for (int i = jmax(0, entries.size() - fit); i < entries.size(); ++i) {
        g.setColour(entries.getReference(i).came ? cameCol : leftCol);
        g.drawText(lineText(i), area.removeFromTop(lineH), Justification::centredLeft, true);
    }
}

void ChatView::processNewChatMessages(int index, int count)
{
    if (index < 0) return;

    // for now just add their text to the big texteditor showing all chats
    // TW239: in the Rush theme, names in the "2112" pink and messages in its blue (made brighter to read)
    const bool rush = TwTheme::rushTitle();
    const Colour selfNameColour(rush ? TwTheme::rushPink().withAlpha(0.85f) : Colour(0xaaeeeeff));
    const Colour selfBgColour(0x88222244);
    const Colour otherNameColour(rush ? TwTheme::rushPink() : Colour(0xaaffffaa));
    const Colour selfTextColour(rush ? TwTheme::rushBrightBlue().brighter(0.25f) : Colour(0xffeeeeee));
    const Colour otherTextColour(rush ? TwTheme::rushBrightBlue() : Colour(0xffffffaa));
    const Colour sysTextColour(0xffffaaaa);
    const Colour urlTextColour(0xff44aaff);

    mChatTextEditor->moveCaretToEnd();

    double nowtime = Time::getMillisecondCounterHiRes() * 1e-3;
    bool gotuser = false;
    Array<Range<int> >  urlranges;

    // calculate if we should auto-scroll
    auto startCaretInd = mChatTextEditor->getCaretPosition();
    auto botind =  getWidth() > 0 ? mChatTextEditor->getTextIndexAt(mChatTextEditor->getLocalBounds().getRight(), mChatTextEditor->getLocalBounds().getBottom()) : 0;
    bool doscroll = abs(botind - startCaretInd) < 10;
    //DBG("index: " << startCaretInd << "  botind: " << botind  << "  locbounds: " << mChatTextEditor->getLocalBounds().toString() << "  doscroll: " << (int)doscroll);

    bool fixedwidth = processor.getChatUseFixedWidthFont();

    mChatTextEditor->setScrollToShowCursor(doscroll);

    
    auto & allChatEvents = processor.getAllChatEvents();
    auto privateChat = mChatTabs->getCurrentTabIndex() > 0;
    auto privateUser = privateChat ? mChatTabs->getCurrentTabName() : "";
    auto ourName = currConnectionInfo.userName;
    
    for (int i=index; i < index+count && i < allChatEvents.size(); ++i) {
        auto & event = allChatEvents.getReference(i);

        if (event.targets.isNotEmpty()) {
            // targeted message
            auto targetnames = StringArray::fromTokens(event.targets, "|", "");

            // append a private tab for them if necessary
            if (targetnames.contains(ourName) && event.from != ourName && mPrivateChatMap.find(event.from) == mPrivateChatMap.end()) {
                appendPrivateChatTab(event.from, false);
            }

            if (privateChat) {

                if (event.type == SBChatEvent::SelfType && !targetnames.contains(privateUser)) {
                    continue;
                } else if  (event.type == SBChatEvent::UserType && event.from != privateUser) {
                    // but mark unread on the chat tab from this person
                    auto lastindex = mLastPrivateChatViewEventIndex.find(event.from);
                    if (lastindex == mLastPrivateChatViewEventIndex.end() || i > lastindex->second) {
                        setMesgUnreadForTab(event.from, true);
                    }
                    
                    mLastChatUserMessageStamp = nowtime;

                    continue; // skip it
                }
                // TODO mark that it might be sent to others as well
                
                mLastPrivateChatViewEventIndex[event.from] = i;
            }
            else {
                // we are showing global, so skip any targeted things
                
                if (event.type == SBChatEvent::UserType) {
                    // but mark unread on the chat tab from this person
                    auto lastindex = mLastPrivateChatViewEventIndex.find(event.from);
                    if (lastindex == mLastPrivateChatViewEventIndex.end() || i > lastindex->second) {
                        setMesgUnreadForTab(event.from, true);
                    }
                    mLastChatUserMessageStamp = nowtime;
                }
                
                continue;
            }
        }
        else {
            // untargeted message (global, etc)
            if (event.type == SBChatEvent::UserType && privateChat) {
                // but mark unread on the chat tab for ALL
                if (i > mLastGlobalViewEventIndex) {
                    setMesgUnreadForTab(0, true);
                }
                mLastChatUserMessageStamp = nowtime;

                continue; // skip it
            }

            if (event.type == SBChatEvent::SelfType && privateChat) continue; // skip it

            if (!privateChat) {
                mLastGlobalViewEventIndex = i;
            }
        }

        bool showtime = nowtime > mLastChatMessageStamp + 60.0 || nowtime > mLastChatShowTimeStamp + 60.0;
        
        Colour usecolor;

        if (event.type == SBChatEvent::SelfType) {
            usecolor = selfTextColour;
            doscroll = true;
            mChatTextEditor->setScrollToShowCursor(doscroll);
        }
        else if (event.type == SBChatEvent::SystemType) {
            usecolor = sysTextColour;
        }
        else {
            usecolor = rush ? otherTextColour : getOrGenerateUserColor(event.from);   // TW239: Rush: everyone in the "2112" blue
            gotuser = true;
        }

        Colour namecolor = usecolor.withAlpha(0.7f);
        if (rush && event.type != SBChatEvent::SystemType) namecolor = event.type == SBChatEvent::SelfType ? selfNameColour : otherNameColour;   // TW239: names pink

        mChatTextEditor->setFont(mChatSpacerFont);
        mChatTextEditor->insertTextAtCaret("\n");

        //mChatTextEditor->moveCaretDown(false);
        //mChatTextEditor->moveCaretToStartOfLine(false);

        if (event.type == SBChatEvent::SystemType) {
            mChatTextEditor->setColour(TextEditor::textColourId, usecolor);
            mChatTextEditor->setFont(mChatNameFont);
            mChatTextEditor->insertTextAtCaret("==  ");
            mChatTextEditor->insertTextAtCaret(event.message);

            mChatTextEditor->insertTextAtCaret("      ");
            mChatTextEditor->insertTextAtCaret(Time::getCurrentTime().toString(false, true, false));
            mLastChatShowTimeStamp = nowtime;

            mChatTextEditor->insertTextAtCaret("\n");
        }
        else {
            if (event.from != mLastChatEventFrom || showtime) {
                mChatTextEditor->setColour(TextEditor::textColourId, namecolor);
                mChatTextEditor->setFont(mChatNameFont);
                mChatTextEditor->insertTextAtCaret(event.from);

                mChatTextEditor->insertTextAtCaret("      ");
                mChatTextEditor->insertTextAtCaret(Time::getCurrentTime().toString(false, true, false));

                mChatTextEditor->insertTextAtCaret("\n");
                mLastChatShowTimeStamp = nowtime;
            }

            mChatTextEditor->setColour(TextEditor::textColourId, usecolor);
            if (fixedwidth) {
                mChatTextEditor->setFont(mChatMesgFixedFont);
            } else {
                mChatTextEditor->setFont(mChatMesgFont);
            }

            if (parseStringForUrl(event.message, urlranges)) {
                // found URLS, write them out in blue
                String mesg = event.message;
                int pos = 0;
                for (auto & rng : urlranges) {
                    int urlstart = rng.getStart();
                    int urllen = rng.getLength();

                    // write the text before the next url
                    mChatTextEditor->insertTextAtCaret(event.message.substring(pos, urlstart));

                    // write the URL
                    auto urlstr = event.message.substring(urlstart, urlstart+urllen);
                    auto posInChat = mChatTextEditor->getCaretPosition();
                    mChatTextEditor->setColour(TextEditor::textColourId, urlTextColour);
                    mChatTextEditor->insertTextAtCaret(urlstr);
                    mChatTextEditor->setColour(TextEditor::textColourId, usecolor);

                    // store the range
                    mUrlRanges[Range<int>(posInChat, posInChat+urllen)] = urlstr;
                    //mUrlRanges.add();

                    pos = urlstart + urllen;
                }

                // write what's left
                if (pos < event.message.length()) {
                    mChatTextEditor->insertTextAtCaret(event.message.substring(pos));
                }
            }
            else {
                mChatTextEditor->insertTextAtCaret(event.message);
            }
            mChatTextEditor->insertTextAtCaret("\n");

            mLastChatEventFrom = event.from;
            mLastChatUserMessageStamp = nowtime;
        }

        mLastChatMessageStamp = nowtime;
    }

    // reset to default
    mChatTextEditor->setScrollToShowCursor(false);

    if (isVisible()) {
        mLastChatViewStamp = mLastChatUserMessageStamp;
    }

    lastShownCount = index + count;
}

void ChatView::visibilityChanged()
{
    if (isVisible()) {
        mLastChatViewStamp = Time::getMillisecondCounterHiRes() * 1e-3;
    }
}


bool ChatView::parseStringForUrl(const String & str, Array<Range<int> > & retranges)
{
    retranges.clearQuick();

    int pos = 0;

    while (pos >= 0 && pos < str.length()) {
        // super basic
        auto found = str.indexOfIgnoreCase(pos, "https://");
        if (found < 0) found = str.indexOfIgnoreCase(pos, "http://");
        if (found < 0) break;

        auto endpos = str.indexOfIgnoreCase(found, " ");
        if (endpos < 0) endpos = str.indexOfIgnoreCase(found, "\n");
        if (endpos < 0) endpos = str.length();

        auto urlstr = str.substring(found, endpos);
        DBG("Found URL: '" << urlstr << "'  at " << found << "," << endpos << "  len: " << endpos - found);
        retranges.add(Range<int>(found, endpos));

        pos = endpos;
    }

    return !retranges.isEmpty();
}


void ChatView::commitChatMessage()
{
    // send it
    auto text = mChatSendTextEditor->getText();
    if (text.isEmpty()) return;

    SBChatEvent event;
    auto privateChat = mChatTabs->getCurrentTabIndex() > 0;
    
    event.from = currConnectionInfo.userName;
    event.group = currConnectionInfo.groupName;
    event.message = text;
    // TODO tags
    
    if (privateChat) {
        event.targets = mChatTabs->getCurrentTabName();
    }
        
    
    processor.sendChatEvent(event);

    event.type = SBChatEvent::SelfType;

    // process self

    processor.getAllChatEvents().add(event);
    processNewChatMessages(processor.getAllChatEvents().size()-1, 1);

    mChatSendTextEditor->clear();
    mChatSendTextEditor->repaint();
}




bool ChatView::haveNewSinceLastView() const
{
    return mLastChatUserMessageStamp > mLastChatViewStamp;
}

// TW253: who your song requests go to (the arrow next to Request a song)
void ChatView::updateRequestTip()
{
    const bool only = processor.getRequestsOnlyLeader();
    mRequestSongButton->setTooltip(only ? TRANS("Request a song - only the chart leader sees your requests (change it with the arrow)")
                                        : TRANS("Request a song - everyone in the room sees your requests (change it with the arrow)"));
    mRequestArrowButton->setTooltip(only ? TRANS("Your requests go to: only the chart leader")
                                         : TRANS("Your requests go to: everyone in the room"));
}

void ChatView::showRequestToMenu()
{
    const bool only = processor.getRequestsOnlyLeader();
    const String leader = processor.getChartLeader();
    PopupMenu m;
    m.addSectionHeader(TRANS("Send my song requests to:"));
    m.addItem(1, TRANS("Everyone in the room"), true, !only);
    m.addItem(2, TRANS("Only the chart leader") + (leader.isNotEmpty() ? " (" + leader + ")" : String()), true, only);
    Component::SafePointer<ChatView> safeThis(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(mRequestArrowButton.get()), [safeThis] (int result) {
        if (!safeThis || result == 0) return;
        safeThis->processor.setRequestsOnlyLeader(result == 2);
        safeThis->updateRequestTip();
        std::cout << "REQUESTS go to: " << (result == 2 ? "only the chart leader" : "everyone") << std::endl;
    });
}
