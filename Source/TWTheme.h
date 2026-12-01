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
    };

    // index 0 is Classic: its colours aren't used (the original colours are kept exactly)
    inline const Theme * themes()
    {
        static const Theme list[] = {
            { "classic",      "Classic",       0xff111111, 0xff111111, 0xff1c1c1c, 0xffcccccc, 0xff806699, 0xff1a6699, 0xff262626, 0xff48f773 },
            { "neon",         "Neon",          0xff0b0630, 0xff04263d, 0xff2a0a4a, 0xffeeeeff, 0xfff107a3, 0xff7b2ff7, 0xff35185e, 0xffff4fd8 },
            { "lounge",       "Green",         0xff031a16, 0xff06251f, 0xff0b3d31, 0xfff3efdc, 0xffc9a44c, 0xff2f9e78, 0xff0f4f3c, 0xffe8cd7a },
            { "ocean",        "Ocean",         0xff021526, 0xff032b3f, 0xff06466b, 0xffe6f7ff, 0xff3ab7d9, 0xff0f8f9c, 0xff0a4f72, 0xff7fe9ff },
            { "funky",        "Funky",         0xff2a0845, 0xff3d0f5e, 0xff1b0430, 0xfffff3d6, 0xffff2e93, 0xff00d1c7, 0xff5a1a78, 0xffffe14d },
            { "party",        "Party",         0xff3a0765, 0xff1d0338, 0xff2a0550, 0xffffffff, 0xffff2e93, 0xff00e5ff, 0xff6a1f6a, 0xffffe14d },
            { "stoner",       "Stoner",        0xff0b2410, 0xff06170a, 0xff133a1a, 0xffeefbdc, 0xff6bdc4a, 0xffc58cff, 0xff24502c, 0xffb8f55a },
            { "christmas",    "Christmas",     0xff06231a, 0xff04150f, 0xff0d3324, 0xfffff8ea, 0xffd6001c, 0xff1f9d4c, 0xff1d5236, 0xffffe08a },
            { "newyear",      "New Year",      0xff05061a, 0xff07071c, 0xff14163a, 0xfffdf6e3, 0xffd4a13a, 0xffffd76a, 0xff26284a, 0xffffd76a },
            { "american",     "American",      0xff0a1f4d, 0xff071636, 0xff132a5e, 0xffffffff, 0xffb31b34, 0xff3d8bff, 0xff22386a, 0xffffffff },
            { "canadian",     "Canadian",      0xff5a0612, 0xff2e030a, 0xff4a0a14, 0xffffffff, 0xffc8102e, 0xffff8a9a, 0xff641a26, 0xffffffff },
            { "french",       "French",        0xff0a1a5a, 0xff3a0a14, 0xff141a3a, 0xfff0f0ff, 0xffed2939, 0xff4a6aff, 0xff26306a, 0xffffffff },
            { "football",     "Football",      0xff1f6b2a, 0xff145020, 0xff0f3a16, 0xffffffff, 0xffffb000, 0xffffe27a, 0xff6a3a1d, 0xffffb000 },
            { "hippie",       "Hippie",        0xff6b3fa0, 0xff2d1247, 0xff2d1247, 0xfffff6dc, 0xfff58231, 0xff5fc25a, 0xff4a2a6a, 0xffffd53d },
            { "newyork",      "New York",      0xff0a0d18, 0xff05070f, 0xff141824, 0xfff5f7ff, 0xffffcc00, 0xffffd54a, 0xff2a2e3a, 0xffffcc00 },
            { "halloween",    "Halloween",     0xff050302, 0xff3a1700, 0xff1a0b02, 0xffffeedd, 0xffff7a00, 0xffffa630, 0xff3d1a04, 0xffff8a1a },
            { "bassplayer",   "Bass Player",   0xff1a120c, 0xff0d0a08, 0xff2a1d14, 0xfff7ead3, 0xfff2b441, 0xff6fbf4a, 0xff5a3416, 0xfff2b441 },
            { "guitarplayer", "Guitar Player", 0xff6e1a08, 0xff120503, 0xff2a0c05, 0xfffff1dc, 0xffffb02e, 0xffe0480f, 0xff6a1f0a, 0xffffc14d },
            { "crazydrum",    "Drummer",       0xff1b1035, 0xff0d0820, 0xff22134a, 0xffffffff, 0xffff2e63, 0xff08d9d6, 0xff3a1a5a, 0xffffe600 },
        };
        return list;
    }
    inline int count() { return 19; }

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
    inline Colour tint (Colour original)
    {
        if (isClassic()) return original;
        return original.interpolatedWith(Colour(current().panel), 0.8f).withAlpha(original.getAlpha());
    }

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
