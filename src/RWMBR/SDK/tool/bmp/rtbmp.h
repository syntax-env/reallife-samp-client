// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/baimage.h"

RwImage *RtBMPImageRead(const RwChar *imageName);
RwImage *RtBMPImageWrite(RwImage *image, const RwChar *imageName);
