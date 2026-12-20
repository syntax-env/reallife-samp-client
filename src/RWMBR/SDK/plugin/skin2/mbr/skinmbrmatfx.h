#pragma once

#include "../../../include/mbr/rpskin.h"
#include "../../../os/mbr/ostypes.h"

struct RpAtomic;

// functions (defined in skinmbrmatfx.cpp)
RwBool _rpSkinPipelinesCreate(RwUInt32 pipes);

RpAtomic *_rpSkinPipelinesAttach(RpAtomic *atomic, RpSkinType type);
