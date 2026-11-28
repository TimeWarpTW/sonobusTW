// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// SonobusTW: instrument icons (images/instruments/inst_<id>.svg, colored in, with white outlines).

#include "Instruments.h"

std::unique_ptr<Drawable> Instruments::iconFor (const String & id)
{
    if (id.isEmpty() || nameFor(id).isEmpty()) return nullptr;

    // the build turns "inst_ebass.svg" into the resource name "inst_ebass_svg"
    int size = 0;
    const String resname = "inst_" + id + "_svg";
    if (const char * data = BinaryData::getNamedResource(resname.toRawUTF8(), size)) {
        return Drawable::createFromImageData(data, (size_t) size);
    }
    return nullptr;
}
