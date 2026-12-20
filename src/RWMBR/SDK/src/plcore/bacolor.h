#pragma once

#include "../../os/mbr/ostypes.h"

typedef struct RwRGBAReal RwRGBAReal;

struct RwRGBAReal
{
    RwReal red;
    RwReal green;
    RwReal blue;
    RwReal alpha;
};

typedef struct RwRGBA RwRGBA;

struct RwRGBA_Base
{
    union
    {
        struct
        {
            RwUInt8 red;
            RwUInt8 green;
            RwUInt8 blue;
            RwUInt8 alpha;
        };
        RwUInt8 col[4];
    };
};

struct RwRGBA : public RwRGBA_Base
{
    RwRGBA() {}
};

// functions (defined in bacolor.cpp)
void *_rwColorOpen(void *instance, RwInt32 offset, RwInt32 size);

void *_rwColorClose(void *instance, RwInt32 offset, RwInt32 size);

// RenderWare's packed-colour macro (not in the DWARF)
#define RWRGBALONG(r, g, b, a) ((RwUInt32)(((a) << 24) | ((r) << 16) | ((g) << 8) | (b)))

// RenderWare's colour arithmetic macros (not in the DWARF)
#define RwRGBARealFromRwRGBA(o, i) \
    ((o)->red = (((RwReal)((i)->red))) * ((RwReal)((1.0 / 255.0)))), \
        ((o)->green = (((RwReal)((i)->green))) * ((RwReal)((1.0 / 255.0)))), \
        ((o)->blue = (((RwReal)((i)->blue))) * ((RwReal)((1.0 / 255.0)))), \
        ((o)->alpha = (((RwReal)((i)->alpha))) * ((RwReal)((1.0 / 255.0))))
#define RwRGBARealScale(o, a, scale) \
    ((o)->red = ((a)->red) * (scale)), ((o)->green = ((a)->green) * (scale)), ((o)->blue = ((a)->blue) * (scale)), \
        ((o)->alpha = ((a)->alpha) * (scale))
#define RwRGBARealAdd(o, a, b) \
    ((o)->red = (((a)->red) + ((b)->red))), ((o)->green = (((a)->green) + ((b)->green))), \
        ((o)->blue = (((a)->blue) + ((b)->blue))), ((o)->alpha = (((a)->alpha) + ((b)->alpha)))
#define RwRGBARealSub(o, a, b) \
    ((o)->red = (((a)->red) - ((b)->red))), ((o)->green = (((a)->green) - ((b)->green))), \
        ((o)->blue = (((a)->blue) - ((b)->blue))), ((o)->alpha = (((a)->alpha) - ((b)->alpha)))
