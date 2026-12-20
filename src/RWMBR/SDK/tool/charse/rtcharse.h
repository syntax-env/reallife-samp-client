#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/baraster.h"
#include "../../src/plcore/bacolor.h"

typedef struct RtCharsetDesc RtCharsetDesc;

struct RtCharsetDesc
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 width_internal;
    RwInt32 height_internal;
    RwInt32 count;
    RwInt32 tilewidth;
    RwInt32 tileheight;
};

typedef RwRaster RtCharset;

// defined in rtcharse.cpp
RtCharset *RtCharsetGetDesc(RtCharset *charset, RtCharsetDesc *desc);
RtCharset *RtCharsetSetColors(RtCharset *charSet, const RwRGBA *foreGround, const RwRGBA *backGround);
RwBool RtCharsetDestroy(RtCharset *charSet);
RtCharset *RtCharsetCreate(const RwRGBA *foreGround, const RwRGBA *backGround);
void RtCharsetClose();
RwBool RtCharsetOpen();

// defined in chrprint.cpp
RwBool RtCharsetBufferFlush();
RtCharset *RtCharsetPrintBuffered(RtCharset *charSet, const RwChar *string, RwInt32 x, RwInt32 y, RwBool hideSpaces);
RtCharset *RtCharsetPrint(RtCharset *charSet, const RwChar *string, RwInt32 x, RwInt32 y);
