// Partial: declarations are added as decompiled units need them.
#pragma once

#include "effectPipes.h"
#include "matfx.h"
#include "../../src/plcore/bamatrix.h"
#include "../../world/bamateri.h"

// defined in rpmatfx.cpp
extern "C" RwInt32 MatFXMaterialDataOffset;

#define MATFXMATERIALGETDATA(_material) ((rpMatFXMaterialData **)(((RwUInt8 *)(_material)) + MatFXMaterialDataOffset))

struct RpAtomic;
struct RpWorldSector;

// defined in rpmatfx.cpp
extern "C" RwMatFXInfo MatFXInfo;

void RpMatFXMaterialDataSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwStream *_rpMatFXStreamWriteTexture(RwStream *stream, const RwTexture *texture);
RwStream *_rpMatFXStreamReadTexture(RwStream *stream, RwTexture **texture);
RwUInt32 _rpMatFXStreamSizeTexture(const RwTexture *texture);
RwTexture *_rpMatFXTextureMaskCreate(const RwTexture *baseTexture, const RwTexture *maskTexture);
RwBool RpMatFXPluginAttach();
RpAtomic *RpMatFXAtomicEnableEffects(RpAtomic *atomic);
RwBool RpMatFXAtomicQueryEffects(RpAtomic *atomic);
RpWorldSector *RpMatFXWorldSectorEnableEffects(RpWorldSector *worldSector);
RwBool RpMatFXWorldSectorQueryEffects(RpWorldSector *worldSector);
RpMaterial *RpMatFXMaterialSetEffects(RpMaterial *material, RpMatFXMaterialFlags flags);
RpMaterial *RpMatFXMaterialSetupBumpMap(RpMaterial *material, RwTexture *texture, RwFrame *frame, RwReal coef);
RpMaterial *RpMatFXMaterialSetupEnvMap(RpMaterial *material, RwTexture *texture, RwFrame *frame,
                                       RwBool useFrameBufferAlpha, RwReal coef);
RpMaterial *RpMatFXMaterialSetupDualTexture(RpMaterial *material, RwTexture *texture, RwBlendFunction srcBlendMode,
                                            RwBlendFunction dstBlendMode);
RpMatFXMaterialFlags RpMatFXMaterialGetEffects(const RpMaterial *material);
RpMaterial *RpMatFXMaterialSetBumpMapTexture(RpMaterial *material, RwTexture *bumpTexture);
RpMaterial *RpMatFXMaterialSetBumpMapFrame(RpMaterial *material, RwFrame *frame);
RpMaterial *RpMatFXMaterialSetBumpMapCoefficient(RpMaterial *material, RwReal coef);
RwTexture *RpMatFXMaterialGetBumpMapBumpedTexture(const RpMaterial *material);
RwTexture *RpMatFXMaterialGetBumpMapTexture(const RpMaterial *material);
RwFrame *RpMatFXMaterialGetBumpMapFrame(const RpMaterial *material);
RwReal RpMatFXMaterialGetBumpMapCoefficient(const RpMaterial *material);
RpMaterial *RpMatFXMaterialSetEnvMapTexture(RpMaterial *material, RwTexture *texture);
RpMaterial *RpMatFXMaterialSetEnvMapFrame(RpMaterial *material, RwFrame *frame);
RpMaterial *RpMatFXMaterialSetEnvMapFrameBufferAlpha(RpMaterial *material, RwBool useFrameBufferAlpha);
RpMaterial *RpMatFXMaterialSetEnvMapCoefficient(RpMaterial *material, RwReal coef);
RwTexture *RpMatFXMaterialGetEnvMapTexture(const RpMaterial *material);
RwFrame *RpMatFXMaterialGetEnvMapFrame(const RpMaterial *material);
RwBool RpMatFXMaterialGetEnvMapFrameBufferAlpha(const RpMaterial *material);
RwReal RpMatFXMaterialGetEnvMapCoefficient(const RpMaterial *material);
RpMaterial *RpMatFXMaterialSetDualTexture(RpMaterial *material, RwTexture *texture);
RpMaterial *RpMatFXMaterialSetDualBlendModes(RpMaterial *material, RwBlendFunction srcBlendMode,
                                             RwBlendFunction dstBlendMode);
RwTexture *RpMatFXMaterialGetDualTexture(const RpMaterial *material);
const RpMaterial *RpMatFXMaterialGetDualBlendModes(const RpMaterial *material, RwBlendFunction *srcBlendMode,
                                                   RwBlendFunction *dstBlendMode);
RpMaterial *RpMatFXMaterialSetUVTransformMatrices(RpMaterial *material, RwMatrix *baseTransform,
                                                  RwMatrix *dualTransform);
const RpMaterial *RpMatFXMaterialGetUVTransformMatrices(const RpMaterial *material, RwMatrix **baseTransform,
                                                        RwMatrix **dualTransform);

#define rwID_MATERIALEFFECTSPLUGIN MAKECHUNKID(rwVENDORID_CRITERIONTK, 0x20)
