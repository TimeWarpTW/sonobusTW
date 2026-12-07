// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: Country / Instrument pickers. See IdentityPicker.h.

#include "IdentityPicker.h"
#include "CountryFlags.h"
#include "CountryList.h"
#include "Instruments.h"
#include "GeoLocator.h"

#include <map>
#include "TWTheme.h"

// A button that shows an optional picture (flag or icon) and a short text,
// with a small down arrow, and opens a menu when clicked.
class IdentityPicker::PickButton : public Button
{
public:
    explicit PickButton (const String & name) : Button(name) {}

    void setContent (const Image & img, std::unique_ptr<Drawable> drw, const String & txt)
    {
        image = img;
        drawable = std::move(drw);
        text = txt;
        repaint();
    }

    void paintButton (Graphics & g, bool highlighted, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(TwTheme::tint(Colour(0xff050505)));   // SonobusTW: follows the theme
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(highlighted || down ? Colour(0xff48f773).withAlpha(0.7f) : Colours::grey.withAlpha(0.5f));
        g.drawRoundedRectangle(r, 4.0f, 1.0f);

        auto area = getLocalBounds().reduced(6, 3);
        // down arrow on the right
        auto arrow = area.removeFromRight(10).toFloat();
        Path p;
        const float cx = arrow.getCentreX(), cy = arrow.getCentreY();
        p.addTriangle(cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour(TwTheme::fixText(Colours::whitesmoke.withAlpha(0.6f)));
        g.fillPath(p);
        area.removeFromRight(4);

        const int h = area.getHeight();
        if (image.isValid()) {
            const int fh = jmin(h, 16), fw = fh * 4 / 3;
            juce::Rectangle<float> fr((float) area.getX(), (float) area.getY() + (h - fh) * 0.5f, (float) fw, (float) fh);
            g.drawImage(image, fr, RectanglePlacement::stretchToFit);
            area.removeFromLeft(fw + 6);
        }
        else if (drawable) {
            const int ih = jmin(h, 20);
            juce::Rectangle<float> ir((float) area.getX(), (float) area.getY() + (h - ih) * 0.5f, (float) ih, (float) ih);
            drawable->drawWithin(g, ir, RectanglePlacement::centred, 1.0f);
            area.removeFromLeft(ih + 6);
        }

        g.setColour (TwTheme::fixText(Colours::whitesmoke));
        g.setFont(Font(15.0f));
        g.drawFittedText(text, area, Justification::centredLeft, 1, 0.8f);
    }

private:
    Image image;
    std::unique_ptr<Drawable> drawable;
    String text;
};

namespace {
    String countryName (const String & code)
    {
        for (int i = 0; i < CountryFlags::numCountries; ++i)
            if (code == CountryFlags::countryList[i].code) return String(CharPointer_UTF8(CountryFlags::countryList[i].name));
        return {};
    }
}

IdentityPicker::IdentityPicker (SonobusAudioProcessor & proc) : processor(proc)
{
    countryLabel = std::make_unique<Label>("twcountrylab", TRANS("Country:"));
    instrumentLabel = std::make_unique<Label>("twinstlab", TRANS("Instrument:"));
    instrument2Label = std::make_unique<Label>("twinst2lab", TRANS("2nd:"));
    for (auto * l : { countryLabel.get(), instrumentLabel.get(), instrument2Label.get() }) {
        l->setJustificationType(Justification::centredRight);
        l->setFont(Font(14.0f));
        l->setMinimumHorizontalScale(0.8f);
        addAndMakeVisible(l);
    }

    countryButton = std::make_unique<PickButton>("twcountry");
    countryButton->setTitle(TRANS("Your country"));
    countryButton->setTooltip(TRANS("The country shown with your name to other SonobusTW users"));
    countryButton->onClick = [this]() { showCountryMenu(); };
    addAndMakeVisible(countryButton.get());

    instrumentButton = std::make_unique<PickButton>("twinstrument");
    instrumentButton->setTitle(TRANS("Your instrument"));
    instrumentButton->setTooltip(TRANS("The instrument shown with your name to other SonobusTW users"));
    instrumentButton->onClick = [this]() { showInstrumentMenu(false); };
    addAndMakeVisible(instrumentButton.get());

    instrument2Button = std::make_unique<PickButton>("twinstrument2");
    instrument2Button->setTitle(TRANS("Your second instrument"));
    instrument2Button->setTooltip(TRANS("A second instrument you play (optional), shown with your name to other SonobusTW users"));
    instrument2Button->onClick = [this]() { showInstrumentMenu(true); };
    addAndMakeVisible(instrument2Button.get());

    refresh();
}

IdentityPicker::~IdentityPicker() = default;

void IdentityPicker::resized()
{
    auto area = getLocalBounds();
    if (area.getHeight() < 60 && area.getWidth() >= 560) {
        // one row (wide screens): Country | Instrument | 2nd
        const int third = area.getWidth() / 3;
        auto place = [] (juce::Rectangle<int> r, Label & l, Component & b, int labw) {
            l.setBounds(r.removeFromLeft(labw));
            b.setBounds(r.reduced(2, 1));
        };
        place(area.removeFromLeft(third), *countryLabel, *countryButton, jmin(70, third / 3));
        place(area.removeFromLeft(third), *instrumentLabel, *instrumentButton, jmin(84, third / 3));
        place(area, *instrument2Label, *instrument2Button, jmin(40, third / 4));
        return;
    }
    // row 1: Country | Instrument     row 2: (empty) | 2nd instrument
    auto row2 = area.removeFromBottom(area.getHeight() / 2);
    const int half = area.getWidth() / 2;
    auto left = area.removeFromLeft(half);
    auto right = area;

    const int labw = jmin(80, left.getWidth() / 3);
    countryLabel->setBounds(left.removeFromLeft(labw));
    countryButton->setBounds(left.reduced(2, 1));

    const int labw2 = jmin(84, right.getWidth() / 3);
    instrumentLabel->setBounds(right.removeFromLeft(labw2));
    instrumentButton->setBounds(right.reduced(2, 1));

    row2.removeFromLeft(half);
    instrument2Label->setBounds(row2.removeFromLeft(labw2));
    instrument2Button->setBounds(row2.reduced(2, 1));
}

void IdentityPicker::refresh()
{
    const String cc = processor.getTwCountry();
    const Image flag = cc.isNotEmpty() ? CountryFlags::flagFor(cc) : Image();
    const bool hidden = cc == "-";
    countryButton->setContent(hidden ? Image() : flag, nullptr, hidden ? TRANS("Hidden") : cc.isNotEmpty() ? cc : TRANS("None"));
    countryButton->setDescription(hidden ? TRANS("Hide my flag") : cc.isNotEmpty() ? countryName(cc) : TRANS("None"));

    const String inst = processor.getTwInstrument();
    const String iname = Instruments::nameFor(inst);
    instrumentButton->setContent({}, Instruments::iconFor(inst), iname.isNotEmpty() ? iname : TRANS("None"));

    const String inst2 = processor.getTwInstrument2();
    const String iname2 = Instruments::nameFor(inst2);
    instrument2Button->setContent({}, Instruments::iconFor(inst2), iname2.isNotEmpty() ? iname2 : TRANS("None"));
}

void IdentityPicker::showCountryMenu()
{
    // "None", then A-Z submenus (249 countries is too long for one list)
    PopupMenu menu;
    const String current = processor.getTwCountry();
    menu.addItem(1, TRANS("None (others may guess from my internet address)"), true, current.isEmpty());
    menu.addItem(2, TRANS("Hide my flag (no flag, not even a guess)"), true, current == "-");
    menu.addSeparator();

    std::map<juce_wchar, PopupMenu> byLetter;
    for (int i = 0; i < CountryFlags::numCountries; ++i) {
        const auto & c = CountryFlags::countryList[i];
        const String name (CharPointer_UTF8(c.name));
        const juce_wchar letter = CharacterFunctions::toUpperCase(name[0]);
        PopupMenu::Item item (String(c.code) + "  " + name);
        item.itemID = 1000 + i;
        item.isTicked = current == c.code;
        const auto flag = CountryFlags::flagFor(c.code);
        if (flag.isValid()) {
            auto img = std::make_unique<DrawableImage>();
            img->setImage(flag);
            item.image = std::move(img);
        }
        byLetter[letter].addItem(std::move(item));
    }
    for (auto & kv : byLetter) {
        bool hasCurrent = false;
        for (int i = 0; i < CountryFlags::numCountries; ++i) {
            const String name (CharPointer_UTF8(CountryFlags::countryList[i].name));
            if (CharacterFunctions::toUpperCase(name[0]) == kv.first && current == CountryFlags::countryList[i].code) hasCurrent = true;
        }
        menu.addSubMenu(String::charToString(kv.first), kv.second, true, nullptr, hasCurrent);
    }

    Component::SafePointer<IdentityPicker> safeThis(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(countryButton.get()), [safeThis](int result) {
        if (!safeThis || result == 0) return;
        if (result == 1) safeThis->processor.setTwCountry({});
        else if (result == 2) safeThis->processor.setTwCountry("-");
        else if (result >= 1000 && result < 1000 + CountryFlags::numCountries)
            safeThis->processor.setTwCountry(CountryFlags::countryList[result - 1000].code);
        safeThis->refresh();
        if (safeThis->onChange) safeThis->onChange();
    });
}

void IdentityPicker::showInstrumentMenu (bool second)
{
    PopupMenu menu;
    const String current = second ? processor.getTwInstrument2() : processor.getTwInstrument();
    menu.addItem(1, TRANS("None"), true, current.isEmpty());
    menu.addSeparator();
    // the 2nd-instrument menu starts with Vocals (many people play and sing); otherwise list order
    Array<int> order;
    for (int i = 0; i < Instruments::numInstruments; ++i) order.add(i);
    if (second)
        for (int i = 0; i < order.size(); ++i)
            if (String(Instruments::list[order[i]].id) == "vocals") { order.move(i, 0); break; }
    for (int i : order) {
        const auto & e = Instruments::list[i];
        PopupMenu::Item item (TRANS(e.name));
        item.itemID = 100 + i;
        item.isTicked = current == e.id;
        item.image = Instruments::iconFor(e.id);
        menu.addItem(std::move(item));
    }

    Component::SafePointer<IdentityPicker> safeThis(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(second ? instrument2Button.get() : instrumentButton.get()),
                       [safeThis, second](int result) {
        if (!safeThis || result == 0) return;
        const String id = (result >= 100 && result < 100 + Instruments::numInstruments) ? String(Instruments::list[result - 100].id) : String();
        if (result != 1 && id.isEmpty()) return;
        if (second) safeThis->processor.setTwInstrument2(id);
        else        safeThis->processor.setTwInstrument(id);
        safeThis->refresh();
        if (safeThis->onChange) safeThis->onChange();
    });
}

//==============================================================================
// IdentityBadge

IdentityBadge::IdentityBadge()
{
    setInterceptsMouseClicks(false, false);
    setVisible(false);
}

void IdentityBadge::attachTo (Label & label)
{
    owner = &label;
    ownerTooltip = label.getTooltip();
    label.addChildComponent(this);
    updateBounds();
}

void IdentityBadge::setIdentity (const String & countryCode, const String & instrumentId)
{
    if (countryCode == country && instrumentId == instrument) return;
    country = countryCode;
    instrument = instrumentId;
    updateTooltip();
    icons.clear();
    for (auto & id : Instruments::split(instrument))
        if (auto d = Instruments::iconFor(id)) icons.add(d.release());
    updateBounds();
    repaint();
}

void IdentityBadge::setRegion (const String & regionName)
{
    if (regionName == region) return;
    region = regionName;
    regionShort = GeoLocator::shortRegion(country, region);
    updateTooltip();
    updateBounds();
    repaint();
}

void IdentityBadge::updateTooltip()
{
    if (owner == nullptr) return;
    String tip = ownerTooltip;
    if (region.isNotEmpty()) {
        String countryName = country.toUpperCase();
        for (int i = 0; i < CountryFlags::numCountries; ++i)
            if (countryName == CountryFlags::countryList[i].code) { countryName = CountryFlags::countryList[i].name; break; }
        tip = region + ", " + countryName + TRANS(" (guessed from their internet address)");
    }
    else if (isGuessedCountry(country))
        tip = TRANS("Flag guessed from their internet address (they didn't pick a country)");
    owner->setTooltip(tip);
}

static Font regionFont() { return Font(9.5f, Font::bold); }
static const int maxRegionWidth = 52;

int IdentityBadge::flagWidth() const
{
    if (country.isEmpty() || !CountryFlags::flagFor(country).isValid()) return 0;
    int w = 18;
    if (regionShort.isNotEmpty())
        w = jlimit(18, maxRegionWidth, (int) std::ceil(regionFont().getStringWidthFloat(regionShort)));
    return w + 3;
}

void IdentityBadge::updateBounds()
{
    if (owner == nullptr) return;
    const int fw = flagWidth(), iw = iconsWidth(icons.size());
    setVisible(fw + iw > 0);
    setBounds(owner->getLocalBounds());
    // flag on the left, icons on the right: keep the name text clear of both
    owner->setBorderSize(BorderSize<int>(1, fw > 0 ? 4 + fw + 2 : 5, 1, 5 + iw));
}

int IdentityBadge::paintFlag (Graphics & g, juce::Rectangle<int> area, const String & countryCode)
{
    if (countryCode.isEmpty()) return 0;
    const auto flag = CountryFlags::flagFor(countryCode);
    if (!flag.isValid()) return 0;
    juce::Rectangle<float> fr((float) area.getX(), area.getCentreY() - 6.5f, 18.0f, 13.0f);
    // a lower-case code = guessed from their internet address: drawn faded
    const bool guessed = isGuessedCountry(countryCode);
    g.setOpacity(guessed ? 0.45f : 1.0f);
    g.drawImage(flag, fr, RectanglePlacement::stretchToFit);
    g.setOpacity(1.0f);
    g.setColour(Colours::black.withAlpha(guessed ? 0.2f : 0.4f));
    g.drawRect(fr, 0.5f);
    return 18 + 3;
}

int IdentityBadge::paintIcons (Graphics & g, juce::Rectangle<int> area, const String & instrumentId,
                               const OwnedArray<Drawable> * iconsIn)
{
    int x = area.getX();
    const int cy = area.getCentreY();
    // up to 2 instrument icons, side by side
    OwnedArray<Drawable> own;
    if (iconsIn == nullptr) {
        for (auto & id : Instruments::split(instrumentId))
            if (auto d = Instruments::iconFor(id)) own.add(d.release());
        iconsIn = &own;
    }
    for (auto * ic : *iconsIn) {
        ic->drawWithin(g, juce::Rectangle<float>((float) x, cy - 8.0f, 16.0f, 16.0f), RectanglePlacement::centred, 0.9f);
        x += 16 + 3;
    }
    return x - area.getX();
}

void IdentityBadge::paint (Graphics & g)
{
    if (regionShort.isNotEmpty() && flagWidth() > 0) {
        // flag a little higher, the state/province in small text under it, both centred in one column
        const int colW = flagWidth() - 3;
        const int fontH = 11, gap = 1, blockH = 13 + gap + fontH;
        const int top = (getHeight() - blockH) / 2;
        auto flagArea = juce::Rectangle<int>(4 + (colW - 18) / 2, top, 18, 13);
        paintFlag(g, flagArea, country);
        g.setColour(owner != nullptr ? owner->findColour(Label::textColourId).withMultipliedAlpha(0.8f) : Colours::white);
        g.setFont(regionFont());
        g.drawFittedText(regionShort, juce::Rectangle<int>(4, top + 13 + gap, colW, fontH), Justification::centred, 1, 0.8f);
    }
    else paintFlag(g, getLocalBounds().withTrimmedLeft(4), country);
    if (icons.isEmpty() || owner == nullptr) return;
    // icons go right after the name text (the label keeps room for them with its right border)
    auto textArea = owner->getBorderSize().subtractedFrom(owner->getLocalBounds());
    const float textW = owner->getFont().getStringWidthFloat(owner->getText());
    const int textEnd = textArea.getX() + jmin((int) std::ceil(textW), textArea.getWidth());
    paintIcons(g, getLocalBounds().withTrimmedLeft(textEnd + 3), instrument, &icons);
}
