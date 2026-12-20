#pragma once

#include "../../os/mbr/ostypes.h"

#include <stddef.h>

// RenderWare's (macros, not in the DWARF)
#ifndef FALSE
#define FALSE 0
#endif
#ifndef TRUE
#define TRUE !FALSE

#define rwPI ((RwReal)(3.1415926535f))
#endif

typedef union RwSplitBits RwSplitBits;

union RwSplitBits
{
    RwReal nReal;
    volatile RwInt32 nInt;
    volatile RwUInt32 nUInt;
};

typedef struct RwV2d RwV2d;

struct RwV2d
{
    RwReal x;
    RwReal y;
};

typedef struct RwV3d RwV3d;

struct RwV3d
{
    RwReal x;
    RwReal y;
    RwReal z;
};

// RenderWare's (macros, not in the DWARF)
#define RwV3dSub(o, a, b) \
    { \
        (o)->x = (((a)->x) - ((b)->x)); \
        (o)->y = (((a)->y) - ((b)->y)); \
        (o)->z = (((a)->z) - ((b)->z)); \
    }
#define RwV3dAdd(o, a, b) \
    { \
        (o)->x = (((a)->x) + ((b)->x)); \
        (o)->y = (((a)->y) + ((b)->y)); \
        (o)->z = (((a)->z) + ((b)->z)); \
    }
#define RwV3dCrossProduct(o, a, b) \
    { \
        (o)->x = (((a)->y) * ((b)->z)) - (((a)->z) * ((b)->y)); \
        (o)->y = (((a)->z) * ((b)->x)) - (((a)->x) * ((b)->z)); \
        (o)->z = (((a)->x) * ((b)->y)) - (((a)->y) * ((b)->x)); \
    }
#define RwV3dScale(o, a, s) \
    { \
        (o)->x = (((a)->x) * ((s))); \
        (o)->y = (((a)->y) * ((s))); \
        (o)->z = (((a)->z) * ((s))); \
    }
#define RwV3dScaleMacro(o, a, s) RwV3dScale(o, a, s)
#define RwV3dIncrementScaledMacro(o, a, s) \
    { \
        (o)->x += (((a)->x) * ((s))); \
        (o)->y += (((a)->y) * ((s))); \
        (o)->z += (((a)->z) * ((s))); \
    }
#define RwV3dDotProduct(a, b) ((((((((a)->x) * ((b)->x))) + ((((a)->y) * ((b)->y))))) + ((((a)->z) * ((b)->z)))))

struct RwV4d
{
    RwReal x;
    RwReal y;
    RwReal z;
    RwReal w;
};

typedef struct RwV4d RwV4d;

typedef struct RwRect RwRect;

struct RwRect
{
    RwInt32 x;
    RwInt32 y;
    RwInt32 w;
    RwInt32 h;
};

typedef struct RwSphere RwSphere;

struct RwSphere
{
    RwV3d center;
    RwReal radius;
};

enum RwTextureCoordinateIndex
{
    rwNARWTEXTURECOORDINATEINDEX,
    rwTEXTURECOORDINATEINDEX0,
    rwTEXTURECOORDINATEINDEX1,
    rwTEXTURECOORDINATEINDEX2,
    rwTEXTURECOORDINATEINDEX3,
    rwTEXTURECOORDINATEINDEX4,
    rwTEXTURECOORDINATEINDEX5,
    rwTEXTURECOORDINATEINDEX6,
    rwTEXTURECOORDINATEINDEX7,
    rwTEXTURECOORDINATEINDEXFORCEENUMSIZEINT = 2147483647,
};

typedef struct RwTexCoords RwTexCoords;

struct RwTexCoords
{
    RwReal u;
    RwReal v;
};

// RenderWare's (a macro, not in the DWARF): the texture coordinate sets a geometry or world sector can have
#define rwMAXTEXTURECOORDS 8

typedef struct RwLLLink RwLLLink;

struct RwLLLink
{
    RwLLLink *next;
    RwLLLink *prev;
};

typedef struct RwLinkList RwLinkList;

struct RwLinkList
{
    RwLLLink link;
};

// RenderWare's (macros, not in the DWARF)
#define rwLinkListGetFirstLLLink(list) ((list)->link.next)
#define rwLinkListGetTerminator(list) (&((list)->link))
#define rwLLLinkGetNext(linkvar) ((linkvar)->next)
#define rwLLLinkGetData(linkvar, type, entry) ((type *)(((RwUInt8 *)(linkvar)) - offsetof(type, entry)))
#define rwLinkListRemoveLLLink(linkvar) \
    (((linkvar)->prev->next = (linkvar)->next), ((linkvar)->next->prev = (linkvar)->prev))
#define rwLinkListInitialize(list) ((list)->link.next = ((RwLLLink *)(list)), (list)->link.prev = ((RwLLLink *)(list)))
#define rwLLLinkInitialize(linkvar) ((linkvar)->prev = (RwLLLink *)NULL, (linkvar)->next = (RwLLLink *)NULL)
#define rwLinkListAddLLLink(list, linkvar) \
    (((linkvar)->next = (list)->link.next), ((linkvar)->prev = &(list)->link), \
     (((list)->link.next)->prev = (linkvar)), ((list)->link.next = (linkvar)))

typedef struct RwSurfaceProperties RwSurfaceProperties;

struct RwSurfaceProperties
{
    RwReal ambient;
    RwReal specular;
    RwReal diffuse;
};

typedef struct RwPlane RwPlane;

struct RwPlane
{
    RwV3d normal;
    RwReal distance;
};
#define RwV3dIncrementScaled(o, a, s) RwV3dIncrementScaledMacro(o, a, s)
