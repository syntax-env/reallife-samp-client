#pragma once

#include "plcore/batype.h"
#include "plcore/batypes.h"
#include "baframe.h"

typedef struct RwObjectHasFrame RwObjectHasFrame;

typedef RwObjectHasFrame *(*RwObjectHasFrameSyncFunction)(RwObjectHasFrame *);

struct RwObjectHasFrame
{
    RwObject object;
    RwLLLink lFrame;
    RwObjectHasFrameSyncFunction sync;
};

// functions (defined in batypehf.cpp)
void _rwObjectHasFrameSetFrame(void *object, RwFrame *frame);

void _rwObjectHasFrameReleaseFrame(void *object);
