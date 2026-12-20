// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"

class CRGBA : public RwRGBA
{
public:
    CRGBA() {}
    CRGBA(UInt8 r, UInt8 g, UInt8 b, UInt8 a);
    ~CRGBA() {}
    // inline (color.h line 24 in the DWARF, its body on lines 35-38); the body is from its users (CSkidmarks::Render)
    CRGBA &operator=(const CRGBA &r)
    {
        red = r.red;
        green = r.green;
        blue = r.blue;
        alpha = r.alpha;
        return *this;
    }
};
