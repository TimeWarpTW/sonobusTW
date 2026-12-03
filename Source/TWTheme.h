// SonobusTW themes (Options > Theme), modelled on the themes of the Lounge Songs page.
// "Classic" is the normal SonobusTW look. A theme only changes colours on your own screen.
// The level meters keep green / yellow / red, and warnings keep their colours, in every theme.

#pragma once

#include <JuceHeader.h>

namespace TwTheme
{
    struct Theme
    {
        const char * id;        // saved in the settings
        const char * name;      // shown in Options > Theme
        uint32 bgTop, bgBottom; // window background (top -> bottom gradient)
        uint32 panel;           // tints the panels (player rows, chat, side panels)
        uint32 text;            // general text
        uint32 accent;          // buttons that are on, slider knobs
        uint32 accent2;         // slider tracks, tick boxes, highlights
        uint32 button;          // buttons that are off
        uint32 title;           // the "SonobusTW" title
        bool light = false;     // white backdrop with dark text and icons (TW130)
    };

    // index 0 is Classic: its colours aren't used (the original colours are kept exactly)
    inline const Theme * themes()
    {
        static const Theme list[] = {
            //  id               name              bgTop       bgBottom    panel       text        accent      accent2     button      title       light
            { "classic",      "Classic",       0xff111111, 0xff111111, 0xff1c1c1c, 0xffcccccc, 0xff806699, 0xff1a6699, 0xff262626, 0xff48f773 },
            { "lounge",       "Green",         0xff0b4a3c, 0xff0a3a30, 0xff16614e, 0xfff3efdc, 0xffc9a44c, 0xff3fbe8e, 0xff1d7a62, 0xffe8cd7a },
            { "ocean",        "Ocean",         0xff0a4f80, 0xff07405f, 0xff1a6a95, 0xffe6f7ff, 0xff3ab7d9, 0xff2fd0c0, 0xff1f7aa8, 0xff7fe9ff },
            { "stoner",       "Shamrock",      0xff1f5a28, 0xff123a18, 0xff2f6a35, 0xffeefbdc, 0xff6bdc4a, 0xffc58cff, 0xff3d7f44, 0xffb8f55a },
            { "christmas",    "Christmas Mint", 0xfffff8f0, 0xffeef5ee, 0xffffffff, 0xff1a1a1a, 0xffd6001c, 0xff1f9d4c, 0xffe6eee6, 0xffc8102e, true },
            { "newyear",      "New Year",      0xff1a1d4a, 0xff10123a, 0xff2a2e60, 0xfffdf6e3, 0xffd4a13a, 0xffffd76a, 0xff3a3e70, 0xffffd76a },
            { "american",     "GTI",           0xff060606, 0xff000000, 0xff121212, 0xffffffff, 0xffb31b34, 0xff5d9bff, 0xff3a5a9a, 0xffffffff },
            { "canadian",     "Pink Poodle",   0xfffff5f5, 0xfff5e8e8, 0xffffffff, 0xff1a1a1a, 0xffc8102e, 0xff8f0a20, 0xfff0dede, 0xffc8102e, true },
            { "french",       "French",        0xfff2f4ff, 0xfffff2f2, 0xffffffff, 0xff14183a, 0xff002395, 0xffed2939, 0xffe2e6f5, 0xff002395, true },
            { "football",     "Spring Green",  0xff2e8a3c, 0xff1f6b2a, 0xff2f7d3a, 0xffffffff, 0xffffb000, 0xffffe27a, 0xff7a4a25, 0xffffb000 },
            { "grey",         "Grey",          0xff4c4f55, 0xff383b40, 0xff575a61, 0xfff2f2f2, 0xffc4c8cf, 0xff8fa3b8, 0xff676b73, 0xffe6e6e6 },   // TW153 (Hippie removed)
            { "newyork",      "Evening",       0xff2a3040, 0xff151a28, 0xff323a4e, 0xfff5f7ff, 0xffffcc00, 0xffffd54a, 0xff454d63, 0xffffcc00 },
            { "halloween",    "Autumn",        0xff4a2205, 0xff2a1203, 0xff5a2a08, 0xffffeedd, 0xffff7a00, 0xffffa630, 0xff7a3a0c, 0xffff8a1a },
            { "bassplayer",   "Earth",         0xff4a3422, 0xff2a1d14, 0xff5a4430, 0xfff7ead3, 0xfff2b441, 0xff6fbf4a, 0xff6a4a2a, 0xfff2b441 },
            { "guitarplayer", "Spicy",         0xff8a2a0c, 0xff4a1206, 0xff7a2a10, 0xfffff1dc, 0xffffb02e, 0xffe0480f, 0xff9a3a14, 0xffffc14d },
            { "crazydrum",    "Purple",        0xff3a2a6a, 0xff1f1445, 0xff3a2a6a, 0xffffffff, 0xffff2e63, 0xff08d9d6, 0xff4a3a80, 0xffffe600 },
            // TW161 band themes
            { "rush",         "Rush",          0xff2a0709, 0xff0c0102, 0xff3a0c10, 0xfff6eee6, 0xffd41f2b, 0xffc9ced8, 0xff4a1418, 0xffff3b45 },   // 2112 starman red
            { "acdc",         "AC/DC",         0xff141414, 0xff000000, 0xff1c1c1c, 0xfff2f2f2, 0xffd9161f, 0xffffc72c, 0xff303030, 0xffffc72c },   // black, red, lightning gold
            { "springsteen",  "Springsteen",   0xff35557d, 0xff1d3150, 0xff40618c, 0xfff7f1e4, 0xffc61f30, 0xffeadcbf, 0xff4d72a0, 0xfff7f1e4 },   // denim, red, white
            { "milesdavis",   "Miles Davis",   0xff0e1f44, 0xff050b1c, 0xff172a55, 0xffe6eefb, 0xff3f86e0, 0xffd6a74a, 0xff23396e, 0xffe2b65a },   // Kind of Blue + trumpet brass
            { "metallica",    "Metallica",     0xff23262b, 0xff08090a, 0xff2a2e34, 0xffe4e7eb, 0xff2c6bd0, 0xffaeb8c4, 0xff3a3f47, 0xffd9dee5 },   // steel, chrome, lightning blue
            { "us",           "US",            0xff1b2a5c, 0xff0e1736, 0xff24356c, 0xffffffff, 0xffc8102e, 0xffe9ecf5, 0xff31447e, 0xffffffff },   // red, white and blue
        };
        return list;
    }
    inline int count() { return 22; }   // TW161: six band themes added; TW152: Neon, Funky, Party out; TW153: Hippie out, Grey in (a removed one opens as Classic)

    inline int & currentIndex() { static int idx = 0; return idx; }
    inline const Theme & current() { return themes()[jlimit(0, count() - 1, currentIndex())]; }
    inline bool isClassic() { return currentIndex() == 0; }

    inline int indexOf (const String & id)
    {
        for (int i = 0; i < count(); ++i) if (id == themes()[i].id) return i;
        return 0;
    }
    inline void setCurrent (const String & id) { currentIndex() = indexOf(id); }

    // a panel colour in the current theme: Classic keeps it as it is, other themes blend it
    // with the theme's panel colour (keeping its transparency)
    inline bool isLight() { return current().light; }

    inline Colour tint (Colour original)
    {
        if (isClassic()) return original;
        if (isLight()) {
            // white themes: the darker the original panel, the closer to the theme's white;
            // lighter originals (raised panels) become a little greyer, so the layering stays
            return Colour(current().panel).withMultipliedBrightness(1.0f - 0.35f * original.getBrightness()).withAlpha(original.getAlpha());
        }
        return original.interpolatedWith(Colour(current().panel), 0.8f).withAlpha(original.getAlpha());
    }

    // text colour in the current theme: on the white themes, light text becomes dark
    // (keeping its transparency); otherwise unchanged
    inline Colour fixText (Colour c)
    {
        if (!isLight() || c.getPerceivedBrightness() < 0.55f) return c;
        return Colour(0xff161616).withAlpha(jmax(0.6f, c.getFloatAlpha()));
    }

    // text drawn on top of a filled colour: dark on light fills (white themes only), else as it is
    inline Colour textOver (Colour fill, Colour c)
    {
        if (!isLight()) return c;
        const Colour seen = Colours::white.overlaidWith(fill);
        if (seen.getPerceivedBrightness() > 0.6f) return fixText(c);
        // a dark fill (e.g. a green "Who?" button, a black box): keep the text light
        return c.getPerceivedBrightness() < 0.55f ? Colours::white.withAlpha(jmax(0.75f, c.getFloatAlpha())) : c;
    }

    // everything registered below, so a theme change reaches it even while it's out of sight
    // (e.g. on a tab that isn't showing)
    inline Array<Component::SafePointer<Component>> & registered() { static Array<Component::SafePointer<Component>> r; return r; }
    inline void remember (Component & c)
    {
        auto & r = registered();
        r.removeIf([] (const Component::SafePointer<Component> & sp) { return sp == nullptr; });
        r.addIfNotAlreadyThere(Component::SafePointer<Component>(&c));
    }

    // a list with its own fixed background colour: follows the theme now and after changes
    inline void themeListBg (ListBox & lb, Colour original)
    {
        lb.getProperties().set("twListBg", (int64) original.getARGB());
        lb.setColour(ListBox::backgroundColourId, tint(original));
        remember(lb);
    }


    // fixed-colour background shapes (stats boxes, metronome box, ...): registered once when
    // made, then they follow the theme like the panels do
    inline void applyBg (DrawableShape & s)
    {
        auto & p = s.getProperties();
        if (p.contains("twBgFill")) s.setFill(tint(Colour((uint32) (int64) p["twBgFill"])));
    }
    inline void registerBg (DrawableShape & s)
    {
        auto & p = s.getProperties();
        if (!p.contains("twBgFill") && s.getFill().isColour()) p.set("twBgFill", (int64) s.getFill().colour.getARGB());
        applyBg(s);
        remember(s);
    }
    inline void applyBgTree (Component * c)
    {
        if (auto * s = dynamic_cast<DrawableShape*>(c)) applyBg(*s);
        // lists with their own fixed background colour (e.g. Who's here)
        if (auto * lb = dynamic_cast<ListBox*>(c)) {
            if (lb->isColourSpecified(ListBox::backgroundColourId)) {
                auto & p = lb->getProperties();
                if (!p.contains("twListBg")) p.set("twListBg", (int64) lb->findColour(ListBox::backgroundColourId).getARGB());
                lb->setColour(ListBox::backgroundColourId, tint(Colour((uint32) (int64) p["twListBg"])));
            }
        }
        for (auto * ch : c->getChildren()) applyBgTree(ch);
    }

    // after a theme change: everything registered gets the new colours
    inline void applyRegistered()
    {
        for (auto & sp : registered()) {
            auto * c = sp.getComponent();
            if (c == nullptr) continue;
            if (auto * s = dynamic_cast<DrawableShape*>(c)) applyBg(*s);
            if (auto * lb = dynamic_cast<ListBox*>(c))
                if (lb->getProperties().contains("twListBg"))
                    lb->setColour(ListBox::backgroundColourId, tint(Colour((uint32) (int64) lb->getProperties()["twListBg"])));
            c->repaint();
        }
    }

    // a colour flag under the Connect button in this theme ("" = none). TW152: no theme has one
    // any more (White Christmas, before called Canadian, showed a Canadian flag).
    inline const char * flagSvg() { return ""; }

    // the title colour (Classic: SonobusTW green)
    inline Colour title() { return Colour(current().title); }

    // fills the window background
    inline void fillBackground (Graphics & g, Rectangle<int> area, Colour classicColour)
    {
        if (isClassic()) { g.setColour(classicColour); g.fillRect(area); return; }
        const auto & t = current();
        g.setGradientFill(ColourGradient(Colour(t.bgTop), (float) area.getX(), (float) area.getY(),
                                         Colour(t.bgBottom), (float) area.getRight(), (float) area.getBottom(), false));
        g.fillRect(area);
    }
}
