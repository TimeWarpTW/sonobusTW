// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: the instruments people can pick on the Connect screen.
// The id strings are what gets saved and sent to others, so never change them.

#pragma once

#include <JuceHeader.h>

namespace Instruments
{
    struct Entry { const char * id; const char * name; };

    static const Entry list[] = {
        { "ebass",     "Electric bass" },
        { "ubass",     "Upright bass" },
        { "eguitar",   "Electric guitar" },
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
    };
    static const int numInstruments = (int) (sizeof(list) / sizeof(list[0]));

    // display name for an id ("" for none / unknown)
    inline String nameFor (const String & id)
    {
        for (auto & e : list) if (id == e.id) return TRANS(e.name);
        return {};
    }

    // icon for an id (colored in, white outline), or nullptr if none / not drawn yet
    std::unique_ptr<Drawable> iconFor (const String & id);
}
