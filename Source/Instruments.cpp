// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: instrument icons. See Instruments.h.

#include "Instruments.h"

std::unique_ptr<Drawable> Instruments::iconFor (const String & id)
{
    ignoreUnused(id);
    return nullptr;   // icons are added in the next step
}
