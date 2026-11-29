// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: the instruments people can pick on the Connect screen.
// The id strings are what gets saved and sent to others, so never change them.

#pragma once

#include <JuceHeader.h>

namespace Instruments
{
    struct Entry { const char * id; const char * name; };

    static const Entry list[] = {
        { "eguitar",   "Electric guitar" },
        { "ebass",     "Electric bass" },
        { "ubass",     "Upright bass" },
        { "aguitar",   "Acoustic guitar" },
        { "keys",      "Keyboard" },
        { "drums",     "Drum set" },
        { "perc",      "Percussion" },
        { "vocals",    "Vocals" },
        { "trumpet",   "Trumpet" },
        { "sax",       "Sax" },
        { "accordion", "Accordion" },
        { "bassoon",   "Bassoon" },
        { "flute",     "Flute" },
        { "harmonica", "Harmonica" },
        { "violin",    "Violin" },
    };
    static const int numInstruments = (int) (sizeof(list) / sizeof(list[0]));

    // display name for an id ("" for none / unknown)
    inline String nameFor (const String & id)
    {
        for (auto & e : list) if (id == e.id) return TRANS(e.name);
        return {};
    }

    // SonobusTW shows up to 2 instruments per person. Inside the app they travel together
    // as one string "first,second" (just "first" if there's only one).
    inline String combine (const String & first, const String & second)
    {
        const String a = nameFor(first).isNotEmpty() ? first : String();
        const String b = (nameFor(second).isNotEmpty() && second != a) ? second : String();
        if (a.isEmpty()) return b;
        return b.isEmpty() ? a : a + "," + b;
    }
    inline StringArray split (const String & combined)
    {
        StringArray ids;
        for (auto & t : StringArray::fromTokens(combined, ",", ""))
            if (nameFor(t.trim()).isNotEmpty() && !ids.contains(t.trim())) ids.add(t.trim());
        return ids;
    }

    // icon for an id (colored in, white outline), or nullptr if none / not drawn yet
    std::unique_ptr<Drawable> iconFor (const String & id);
}
