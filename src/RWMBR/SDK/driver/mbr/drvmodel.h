#pragma once

#include "../../os/mbr/ostypes.h"

typedef struct RwOpenGLVertex RwOpenGLVertex;

struct RwOpenGLVertex
{
    float x;
    float y;
    float z;
    float rhw;
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
    float s;
    float t;
};

typedef RwOpenGLVertex RwIm2DVertex;

typedef RwUInt16 RxVertexIndex;

typedef RxVertexIndex RwImVertexIndex;

// RenderWare's Im2D vertex macros (not in the DWARF)
#define RwIm2DVertexSetScreenX(vert, scrnx) ((vert)->x = (scrnx))
#define RwIm2DVertexSetScreenY(vert, scrny) ((vert)->y = (scrny))
#define RwIm2DVertexSetScreenZ(vert, scrnz) ((vert)->z = (scrnz))
#define RwIm2DVertexSetRecipCameraZ(vert, recipz) ((vert)->rhw = (recipz))
#define RwIm2DVertexSetU(vert, texU, recipz) ((vert)->s = (texU))
#define RwIm2DVertexSetV(vert, texV, recipz) ((vert)->t = (texV))
#define RwIm2DVertexSetIntRGBA(vert, red, green, blue, alpha) \
    ((vert)->r = (unsigned char)(red), (vert)->g = (unsigned char)(green), (vert)->b = (unsigned char)(blue), \
     (vert)->a = (unsigned char)(alpha))
