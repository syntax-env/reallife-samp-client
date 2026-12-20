#pragma once

#include "../os/mbr/ostypes.h"
#include "baimage.h"
#include "baraster.h"
#include "plcore/bamemory.h"
#include "plcore/batype.h"
#include "plcore/batypes.h"
#include "plcore/bacolor.h"
#include "plcore/batkreg.h"

typedef struct RwTexDictionary RwTexDictionary;

struct RwTexDictionary
{
    RwObject object;
    RwLinkList texturesInDict;
    RwLLLink lInInstance;
};

typedef struct RwTexture RwTexture;

struct RwTexture
{
    RwRaster *raster;
    RwTexDictionary *dict;
    RwLLLink lInDictionary;
    RwChar name[32];
    RwChar mask[32];
    RwUInt32 filterAddressing;
    RwInt32 refCount;
};

typedef RwTexture *(*RwTextureCallBackRead)(const RwChar *, const RwChar *);

typedef RwTexture *(*RwTextureCallBackFind)(const RwChar *);

typedef RwTexture *(*RwTextureCallBack)(RwTexture *, void *);

typedef RwTexDictionary *(*RwTexDictionaryCallBack)(RwTexDictionary *, void *);

typedef RwRaster *(*RwTextureCallBackMipmapGeneration)(RwRaster *, RwImage *);

typedef RwBool (*RwTextureCallBackMipmapName)(RwChar *, RwChar *, RwUInt8, RwInt32);

typedef struct rwTextureGlobals rwTextureGlobals;

struct rwTextureGlobals
{
    RwLinkList texDictList;
    RwFreeList *textureFreeList;
    RwFreeList *texDictFreeList;
    RwTexDictionary *currentTexDict;
    RwTextureCallBackRead textureReadFunc;
    RwTextureCallBackFind textureFindFunc;
    RwBool haveTexMipmaps;
    RwBool generateTexMipmaps;
    RwUInt8 *scratchMem;
    RwInt16 scratchMemSize;
    RwInt16 pad;
    RwTextureCallBackMipmapGeneration mipmapCallback;
    RwTextureCallBackMipmapName mipmapNameCallback;
};

// functions (defined in batextur.cpp)
extern "C" RwPluginRegistry textureTKList;

extern "C" RwPluginRegistry texDictTKList;

// static RwTexDictionary *dummyTexDict;

static RwChar CalculateIndexCharacter(RwUInt8 mipLevel);

static RwBool TextureDefaultMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format);

static RwBool PalettizeImage(RwImage **image, RwInt32 depth);

static RwBool PalettizeMipmaps(RwRGBA *MipPalette, RwImage *sourceImage, RwImage **mipArray, RwInt32 totalMipLevels,
                               RwInt32 logpalsize);

static RwImage *TextureImageReadAndSize(const RwChar *name, const RwChar *maskName, RwInt32 format,
                                        RwInt32 *rasterWidth, RwInt32 *rasterHeight, RwInt32 *rasterDepth,
                                        RwInt32 *rasterFlags);

static RwTexture *TextureDefaultNormalRead(const RwChar *name, const RwChar *maskName);

static RwTexture *TextureDefaultMipmapRead(const RwChar *name, const RwChar *maskName);

static RwTexture *TextureDefaultRead(const RwChar *name, const RwChar *maskName);

static RwRaster *TextureRasterDefaultBuildMipmaps(RwRaster *raster, RwImage *sourceImage);

RwBool TextureAnnihilate(RwTexture *texture);

static RwBool StringCompare(const RwChar *cpA, const RwChar *cpB);

static RwTexture *TextureDefaultFind(const RwChar *name);

RwBool RwTextureSetFindCallBack(RwTextureCallBackFind callBack);

RwTextureCallBackFind RwTextureGetFindCallBack();

RwBool RwTextureSetReadCallBack(RwTextureCallBackRead fpCallBack);

RwTextureCallBackRead RwTextureGetReadCallBack();

RwBool RwTextureSetMipmapping(RwBool enable);

RwBool RwTextureGetMipmapping();

RwBool RwTextureSetAutoMipmapping(RwBool enable);

RwBool RwTextureGetAutoMipmapping();

RwBool _rwTextureSetAutoMipMapState(RwBool enable);

RwBool _rwTextureGetAutoMipMapState();

RwTexture *RwTextureSetRaster(RwTexture *texture, RwRaster *raster);

RwTexDictionary *RwTexDictionaryCreate();

RwBool RwTexDictionaryDestroy(RwTexDictionary *dict);

const RwTexDictionary *RwTexDictionaryForAllTextures(const RwTexDictionary *dict, RwTextureCallBack fpCallBack,
                                                     void *pData);

RwBool RwTexDictionaryForAllTexDictionaries(RwTexDictionaryCallBack fpCallBack, void *pData);

RwTexture *RwTextureCreate(RwRaster *raster);

RwBool RwTextureDestroy(RwTexture *texture);

RwTexture *RwTextureSetName(RwTexture *texture, const RwChar *name);

RwTexture *RwTextureSetMaskName(RwTexture *texture, const RwChar *maskName);

RwTexture *RwTexDictionaryAddTexture(RwTexDictionary *dict, RwTexture *texture);

RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture);

RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary *dict, const RwChar *name);

RwInt32 RwTexDictionaryGetNumTextures(RwTexDictionary *dict);

RwTexture *RwTexDictionaryGetTextureByIndex(RwTexDictionary *dict, RwInt32 index);

RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary *dict);

RwTexDictionary *RwTexDictionaryGetCurrent();

RwBool RwTextureGenerateMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format);

RwTexture *RwTextureRead(const RwChar *name, const RwChar *maskName);

RwInt32 RwTextureRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RwTextureGetPluginOffset(RwUInt32 pluginID);

RwBool RwTextureValidatePlugins(const RwTexture *texture);

RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                      RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

RwInt32 RwTexDictionaryGetPluginOffset(RwUInt32 pluginID);

RwBool RwTexDictionaryValidatePlugins(const RwTexDictionary *dict);

RwBool RwTextureSetMipmapGenerationCallBack(RwTextureCallBackMipmapGeneration callback);

RwTextureCallBackMipmapGeneration RwTextureGetMipmapGenerationCallBack();

RwBool RwTextureSetMipmapNameCallBack(RwTextureCallBackMipmapName callback);

RwTextureCallBackMipmapName RwTextureGetMipmapNameCallBack();

RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image);

void *_rwTextureClose(void *instance, RwInt32 offset, RwInt32 size);

// static RwInt32 _rwTextureFreeListBlockSize;

// static RwInt32 _rwTextureFreeListPreallocBlocks;

// static RwFreeList _rwTextureFreeList;

void RwTextureSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

// static RwInt32 _rwTexDictionaryFreeListBlockSize;

// static RwInt32 _rwTexDictionaryFreeListPreallocBlocks;

// static RwFreeList _rwTexDictionaryFreeList;

void RwTexDictionarySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);

void *_rwTextureOpen(void *instance, RwInt32 offset, RwInt32 size);

// RenderWare's (a macro in this build: no inlined copy in the DWARF)
#define rwTEXDICTIONARY 6
#define RwTextureGetRaster(_tex) ((_tex)->raster)
#define RwTextureGetName(_tex) ((_tex)->name)
#define RwTextureAddRef(_tex) ((_tex)->refCount++, (_tex))
#define rwTEXTUREFILTERMODEMASK 0x000000FF
#define rwTEXTUREADDRESSINGUMASK 0x00000F00
#define rwTEXTUREADDRESSINGVMASK 0x0000F000
#define rwTEXTUREADDRESSINGMASK (rwTEXTUREADDRESSINGUMASK | rwTEXTUREADDRESSINGVMASK)
#define rwTEXTUREBASENAMELENGTH 32
#define RwTextureGetAddressing(_tex) \
    (((((_tex)->filterAddressing & rwTEXTUREADDRESSINGUMASK) >> 8) == \
      (((_tex)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12)) \
         ? ((RwTextureAddressMode)(((_tex)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12)) \
         : rwTEXTUREADDRESSNATEXTUREADDRESS)
#define RwTextureGetAddressingU(_tex) \
    ((RwTextureAddressMode)(((_tex)->filterAddressing & rwTEXTUREADDRESSINGUMASK) >> 8))
#define RwTextureGetAddressingV(_tex) \
    ((RwTextureAddressMode)(((_tex)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12))
#define RwTextureGetFilterMode(_tex) ((RwTextureFilterMode)((_tex)->filterAddressing & rwTEXTUREFILTERMODEMASK))
#define RwTextureSetFilterMode(_tex, _filtering) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREFILTERMODEMASK) | \
                                 (((RwUInt32)(_filtering)) & rwTEXTUREFILTERMODEMASK)), \
     (_tex))
#define RwTextureSetAddressingU(_tex, _addressing) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREADDRESSINGUMASK) | \
                                 ((((RwUInt32)(_addressing)) << 8) & rwTEXTUREADDRESSINGUMASK)), \
     (_tex))
#define RwTextureSetAddressingV(_tex, _addressing) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREADDRESSINGVMASK) | \
                                 ((((RwUInt32)(_addressing)) << 12) & rwTEXTUREADDRESSINGVMASK)), \
     (_tex))
#define RwTextureSetAddressing(_tex, _addressing) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREADDRESSINGMASK) | \
                                 (((((RwUInt32)(_addressing)) << 8) & rwTEXTUREADDRESSINGUMASK) | \
                                  ((((RwUInt32)(_addressing)) << 12) & rwTEXTUREADDRESSINGVMASK))), \
     (_tex))
