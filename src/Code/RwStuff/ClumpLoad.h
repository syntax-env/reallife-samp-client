#pragma once

#include "../../RWMBR/SDK/world/baclump.h"

typedef RpAtomic *(*LoadAtomicCallback)(RpAtomic *);

bool RpClumpGtaStreamRead1(RwStream *pStream);
RpClump *RpClumpGtaStreamRead2(RwStream *pStream);
