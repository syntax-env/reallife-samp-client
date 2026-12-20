#pragma once

#include "../../driver/mbr/drvmodel.h"
#include "../../os/mbr/ostypes.h"
#include "../../src/baraster.h"
#include "rtcharse.h"

struct _RtCharsetBuffer
{
    RwBool initialised;
    RtCharset *charSet;
    RwUInt32 numChars;
    RwIm2DVertex *vertices;
    RwImVertexIndex *indices;
};
typedef struct _RtCharsetBuffer RtCharsetBuffer;

typedef RwUInt8 RtGlyphRow;
typedef RtGlyphRow RtAtariGlyph[15];

// RenderWare's (not in the DWARF): the size of the print buffer, from the allocations in RtCharsetOpen
#define rtCHARSETBUFFERSIZE 1024

// defined in chrprint.cpp
extern "C" RtCharsetBuffer _rtgBuffer;

// defined in rtcharse.cpp
const RtGlyphRow *_rtCharsetAtariFontGet(RtCharsetDesc *desc, RwInt32 *rasSize);
