#pragma once

#include "../../os/mbr/ostypes.h"
#include "../../src/baimage.h"
#include "../../src/plcore/bacolor.h"
#include "../../src/plcore/bamemory.h"

typedef struct box box;

struct box
{
    RwRGBA col0;
    RwRGBA col1;
};

typedef union OctNode OctNode;

typedef struct LeafNode LeafNode;

struct LeafNode
{
    RwReal weight;
    RwRGBAReal ac;
    RwReal m2;
    RwUInt8 palIndex;
};

typedef struct BranchNode BranchNode;

struct BranchNode
{
    OctNode *dir[16];
};

union OctNode
{
    LeafNode Leaf;
    BranchNode Branch;
};

typedef struct rwPalQuant rwPalQuant;

struct rwPalQuant
{
    box *Mcube;
    float *Mvv;
    OctNode *root;
    RwFreeList *cubefreelist;
};

// defined in palquant.cpp
void _rwPalQuantAddImage(rwPalQuant *pq, RwImage *img, RwReal weight);
RwInt32 _rwPalQuantResolvePalette(RwRGBA *palette, RwInt32 maxcols, rwPalQuant *pq);
void _rwPalQuantMatchImage(RwUInt8 *dstpixels, RwInt32 dststride, RwInt32 dstdepth, RwBool dstPacked, rwPalQuant *pq,
                           RwImage *img);
RwBool _rwPalQuantInit(rwPalQuant *pq);
void _rwPalQuantTerm(rwPalQuant *pq);
