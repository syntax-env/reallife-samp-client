#pragma once

#include "../../os/mbr/ostypes.h"

// RenderWare's (a macro, not in the DWARF): a plugin's ID from its vendor (RwPluginVendor) and its number among the
// vendor's plugins; the units that use it name an RwPluginVendor enumerator, as their DWARF shows
#define MAKECHUNKID(vendorID, chunkID) ((((vendorID) & 0xFFFFFF) << 8) | ((chunkID) & 0xFF))

enum RwPluginVendor
{
    rwVENDORID_CORE,
    rwVENDORID_CRITERIONTK,
    rwVENDORID_REDLINERACER,
    rwVENDORID_CSLRD,
    rwVENDORID_CRITERIONINT,
    rwVENDORID_CRITERIONWORLD,
    rwVENDORID_BETA,
    rwVENDORID_CRITERIONRM,
    rwVENDORID_CRITERIONRWA,
    rwPLUGINVENDORFORCEENUMSIZEINT = 2147483647,
};

enum RwCorePluginID
{
    rwID_NAOBJECT,
    rwID_STRUCT,
    rwID_STRING,
    rwID_EXTENSION,
    rwID_CAMERA = 5,
    rwID_TEXTURE,
    rwID_MATERIAL,
    rwID_MATLIST,
    rwID_ATOMICSECT,
    rwID_PLANESECT,
    rwID_WORLD,
    rwID_SPLINE,
    rwID_MATRIX,
    rwID_FRAMELIST,
    rwID_GEOMETRY,
    rwID_CLUMP,
    rwID_LIGHT = 18,
    rwID_UNICODESTRING,
    rwID_ATOMIC,
    rwID_TEXTURENATIVE,
    rwID_TEXDICTIONARY,
    rwID_ANIMDATABASE,
    rwID_IMAGE,
    rwID_SKINANIMATION,
    rwID_GEOMETRYLIST,
    rwID_ANIMANIMATION,
    rwID_HANIMANIMATION = 27,
    rwID_TEAM,
    rwID_CROWD,
    rwID_DMORPHANIMATION,
    rwID_RIGHTTORENDER,
    rwID_MTEFFECTNATIVE,
    rwID_MTEFFECTDICT,
    rwID_TEAMDICTIONARY,
    rwID_PITEXDICTIONARY,
    rwID_TOC,
    rwID_PRTSTDGLOBALDATA,
    rwID_ALTPIPE,
    rwID_PIPEDS,
    rwID_PATCHMESH,
    rwID_CHUNKGROUPSTART,
    rwID_CHUNKGROUPEND,
    rwID_UVANIMDICT,
    rwID_COLLTREE,
    rwID_COREPLUGINIDMAX,
    rwCOREPLUGINIDFORCEENUMSIZEINT = 2147483647,
};

enum RwCriterionPluginID
{
    rwID_COREPLUGIN = 1,
    rwID_WORLDPLUGIN,
    rwID_TOOLPLUGIN,
    rwID_TOOL2PLUGIN,
    rwCRITERIONPLUGINIDFORCEENUMSIZEINT = 2147483647,
};

enum RwCriterionCoreID
{
    rwID_NACOREID = 1024,
    rwID_VECTORMODULE,
    rwID_MATRIXMODULE,
    rwID_FRAMEMODULE,
    rwID_STREAMMODULE,
    rwID_CAMERAMODULE,
    rwID_IMAGEMODULE,
    rwID_RASTERMODULE,
    rwID_TEXTUREMODULE,
    rwID_PIPEMODULE,
    rwID_IMMEDIATEMODULE,
    rwID_RESOURCESMODULE,
    rwID_DEVICEMODULE,
    rwID_COLORMODULE,
    rwID_POLYPIPEMODULE,
    rwID_ERRORMODULE,
    rwID_METRICSMODULE,
    rwCRITERIONCOREIDFORCEENUMSIZEINT = 2147483647,
};

enum RwPlatformID
{
    rwID_PCD3D7 = 1,
    rwID_PCOGL,
    rwID_MAC,
    rwID_PS2,
    rwID_XBOX,
    rwID_GAMECUBE,
    rwID_SOFTRAS,
    rwID_PCD3D8,
    rwID_PCD3D9,
    rwID_ES2_DXT,
    rwID_ES2_PVR,
    rwID_ES2_ATC,
    rwID_ES2_UNC,
    rwPLATFROMIDFORCEENUMSIZEINT = 2147483647,
};

typedef RwPlatformID RwPlatformID;

typedef struct RwObject RwObject;

struct RwObject
{
    RwUInt8 type;
    RwUInt8 subType;
    RwUInt8 flags;
    RwUInt8 privateFlags;
    void *parent;
};

// RenderWare's (a macro, not in the DWARF)
#define rwObjectGetParent(object) (((const RwObject *)(object))->parent)
#define RwObjectGetType(o) (((const RwObject *)(o))->type)
#define rwObjectGetSubType(o) (((const RwObject *)(o))->subType)
#define rwObjectTestFlags(o, f) (((const RwObject *)(o))->flags & (RwUInt8)(f))
#define rwObjectSetFlags(o, f) (((RwObject *)(o))->flags = (RwUInt8)(f))
#define rwObjectSetParent(object, p) (((RwObject *)(object))->parent = (void *)(p))
#define rwObjectGetPrivateFlags(c) (((const RwObject *)(c))->privateFlags)
#define rwObjectSetPrivateFlags(c, f) (((RwObject *)(c))->privateFlags = (RwUInt8)(f))
#define rwObjectTestPrivateFlags(c, flag) (((const RwObject *)(c))->privateFlags & (flag))
#define rwObjectInitialize(o, t, s) \
    ((((RwObject *)(o))->type = (RwUInt8)(t)), (((RwObject *)(o))->subType = (RwUInt8)(s)), \
     (((RwObject *)(o))->flags = 0), (((RwObject *)(o))->privateFlags = 0), (((RwObject *)(o))->parent = NULL))
#define RWPLUGINOFFSET(_type, _base, _offset) ((_type *)((RwUInt8 *)(_base) + (_offset)))

typedef RwObject *(*RwObjectCallBack)(RwObject *, void *);
