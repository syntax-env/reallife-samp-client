// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/baimage.h"

RwImage *RtPNGImageWrite(RwImage *image, const RwChar *imageName);
RwImage *RtPNGImageRead(const RwChar *imageName);
