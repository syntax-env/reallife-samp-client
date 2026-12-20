#pragma once

#include "../../os/mbr/ostypes.h"
#include "multiTexEffect.h"
#include "../../src/batextur.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/batype.h"
#include "../../world/bamateri.h"

typedef struct rpMultiTextureRegEntry rpMultiTextureRegEntry;

struct rpMultiTextureRegEntry
{
    RwPlatformID platformID;
    RwUInt32 pluginID;
    RwUInt32 materialOffset;
    RwUInt32 extensionSize;
};

struct RpMultiTexture
{
    rpMultiTextureRegEntry *regEntry;
    RwUInt32 numTextures;
    RwTexture *textures[8];
    RwUInt8 coordMap[8];
    RpMTEffect *effect;
    void *extension;
};

typedef struct RpMultiTexture RpMultiTexture;

struct _rpMultiTextureGlobals
{
    rpMTEffectGlobals effect;
};

typedef struct _rpMultiTextureGlobals rpMultiTextureGlobals;

// RenderWare's (not in the DWARF)
#define rwID_MULTITEXPLUGIN MAKECHUNKID(rwVENDORID_CRITERIONTK, 0x2C)

// defined in multiTex.cpp
extern "C" rpMultiTextureRegEntry RegEntries[9];
extern "C" RwModuleInfo _rpMultiTextureModule;

#define RPMULTITEXTUREGLOBAL(var) \
    (RWPLUGINOFFSET(rpMultiTextureGlobals, RwEngineInstance, _rpMultiTextureModule.globalsOffset)->var)

RwBool _rpMultiTexturePluginAttach();
RwBool _rpMaterialRegisterMultiTexturePlugin(RwPlatformID platformID, RwUInt32 pluginID, RwUInt32 extensionSize);
RwUInt32 RpMultiTextureGetNumTextures(const RpMultiTexture *multiTexture);
RpMultiTexture *RpMultiTextureSetEffect(RpMultiTexture *multiTexture, RpMTEffect *effect);
RpMTEffect *RpMultiTextureGetEffect(const RpMultiTexture *multiTexture);
RpMultiTexture *RpMultiTextureSetTexture(RpMultiTexture *multiTexture, RwUInt32 index, RwTexture *texture);
RwTexture *RpMultiTextureGetTexture(const RpMultiTexture *multiTexture, RwUInt32 index);
RpMultiTexture *RpMultiTextureSetCoords(RpMultiTexture *multiTexture, RwUInt32 index, RwUInt32 texCoordIndex);
RwUInt32 RpMultiTextureGetCoords(const RpMultiTexture *multiTexture, RwUInt32 index);
RpMaterial *RpMaterialCreateMultiTexture(RpMaterial *material, RwPlatformID platformID, RwUInt32 numTextures);
RpMaterial *RpMaterialDestroyMultiTexture(RpMaterial *material, RwPlatformID platformID);
RpMultiTexture *RpMaterialGetMultiTexture(const RpMaterial *material, RwPlatformID platformID);
RwBool RpMaterialQueryMultiTexturePlatform(RwPlatformID platformID);
