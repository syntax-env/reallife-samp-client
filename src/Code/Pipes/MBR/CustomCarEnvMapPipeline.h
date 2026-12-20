#pragma once

#include <string.h>

#include "../../Collision/CompressedFloat.h"
#include "../../Core/Endianness.h"
#include "../../Core/dma.h"
#include "../../Templates/Pool.h"
#include "../../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../../RWMBR/SDK/src/batextur.h"
#include "../../../RWMBR/SDK/src/pipe/p2/p2core.h"
#include "../../../RWMBR/SDK/src/plcore/baresour.h"
#include "../../../RWMBR/SDK/src/plcore/bastream.h"
#include "../../../RWMBR/SDK/world/baclump.h"
#include "../../../RWMBR/SDK/world/bamateri.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/openglpipe.h"

// the pipeline's ID (GetPipelineID) and its plugins' (names ours, not the original's (unconfirmed))
#define CUSTOM_CAR_ENVMAP_PIPE_ID 0x53F2009A
#define rwID_CUSTOMENVMAPMATPLUGIN 0x253F2FC
#define rwID_CUSTOMENVMAPATMPLUGIN 0x253F2F4
#define rwID_CUSTOMSPECMAPMATPLUGIN 0x253F2F6

struct CustomEnvMapPipeAtomicData;
struct CustomEnvMapPipeMaterialData;
struct CustomSpecMapPipeMaterialData;

struct CustomEnvMapPipeMaterialDiskData
{
    float fEnvScaleX;
    float fEnvScaleY;
    float fEnvTransSclX;
    float fEnvTransSclY;
    float fShininess;
    RwTexture *pEnvTexture;
};

struct CustomEnvMapPipeMaterialData
{
    CompressedFloat8 cfEnvScaleX;
    CompressedFloat8 cfEnvScaleY;
    CompressedFloat8 cfEnvTransSclX;
    CompressedFloat8 cfEnvTransSclY;
    uint8 cfShininess;
    uint8 __pad0;
    uint16 nCurrentRenderFrame;
    RwTexture *pEnvTexture;
    float GetfEnvScaleX() { return DecompressTranslationFloat8(cfEnvScaleX); }
    float GetfEnvScaleY() { return DecompressTranslationFloat8(cfEnvScaleY); }
    void SetfEnvScaleX(float sx) { cfEnvScaleX = CompressTranslationFloat8(sx); }
    void SetfEnvScaleY(float sy) { cfEnvScaleY = CompressTranslationFloat8(sy); }

    float GetfEnvTransSclX() { return DecompressTranslationFloat8(cfEnvTransSclX); }
    float GetfEnvTransSclY() { return DecompressTranslationFloat8(cfEnvTransSclY); }
    void SetfEnvTransSclX(float tx) { cfEnvTransSclX = CompressTranslationFloat8(tx); }
    void SetfEnvTransSclY(float ty) { cfEnvTransSclY = CompressTranslationFloat8(ty); }

    float GetfShininess() { return cfShininess * (1.0f / 255.0f); }
    void SetfShininess(float s) { cfShininess = s * 255.0f; }
};

struct CustomEnvMapPipeAtomicData
{
    float fOffsetU;
    float fPrevMapPosX;
    float fPrevMapPosY;
};

struct CustomSpecMapPipeMaterialDiskData
{
    float fSpecularity;
    char cName[24];
};

struct CustomSpecMapPipeMaterialData
{
    float fSpecularity;
    RwTexture *pSpecularTexture;
};

typedef class CPool<CustomEnvMapPipeMaterialData, CustomEnvMapPipeMaterialData> CustomEnvMapPipeMaterialDataPool;

typedef class CPool<CustomEnvMapPipeAtomicData, CustomEnvMapPipeAtomicData> CustomEnvMapPipeAtomicDataPool;

typedef class CPool<CustomSpecMapPipeMaterialData, CustomSpecMapPipeMaterialData> CustomSpecMapPipeMaterialDataPool;

class CCustomCarEnvMapPipeline
{
    static RxPipeline *ObjPipeline;
public:
    static int32 ms_envMapPluginOffset;
    static CustomEnvMapPipeMaterialDataPool *m_gEnvMapPipeMatDataPool;
    static CustomEnvMapPipeMaterialData fakeEnvMapPipeMatData;
    static float m_EnvMapLightingMult;
    static int32 ms_envMapAtmPluginOffset;
    static CustomEnvMapPipeAtomicDataPool *m_gEnvMapPipeAtmDataPool;
    static int32 ms_specularMapPluginOffset;
    static CustomSpecMapPipeMaterialDataPool *m_gSpecMapPipeMatDataPool;
private:
    static void *pluginEnvMatDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvMatConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvMatCopyConstructorCB(void *dstObject, const void *srcObject, RwInt32 offsetInObject,
                                               RwInt32 sizeInObject);
    static RwStream *pluginEnvMatStreamWriteCB(RwStream *stream, RwInt32 binaryLength, const void *object,
                                               RwInt32 offsetInObject, RwInt32 sizeInObject);
    static RwStream *pluginEnvMatStreamReadCB(RwStream *stream, RwInt32 binaryLength, void *object,
                                              RwInt32 offsetInObject, RwInt32 sizeInObject);
    static RwInt32 pluginEnvMatStreamGetSizeCB(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvAtmDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvAtmConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
    static void *pluginEnvAtmCopyConstructorCB(void *dstObject, const void *srcObject, RwInt32 offsetInObject,
                                               RwInt32 sizeInObject);
    static void *pluginSpecMatConstructorCB(void *object, int offsetInObject, int sizeInObject);
    static void *pluginSpecMatDestructorCB(void *object, int offsetInObject, int sizeInObject);
    static void *pluginSpecMatCopyConstructorCB(void *dstObject, const void *srcObject, int offsetInObject,
                                                int sizeInObject);
    static RwStream *pluginSpecMatStreamWriteCB(RwStream *pStream, RwInt32 len, const void *pData, RwInt32 offset,
                                                RwInt32 size);
    static RwStream *pluginSpecMatStreamReadCB(RwStream *pStream, RwInt32 len, void *pData, RwInt32 offset,
                                               RwInt32 size);
    static RwInt32 pluginSpecMatStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size);
    static RwBool IsTextureUsingEnvMap2FX(RwTexture *pTexture) { return pTexture->name[0] == 'x'; }
    static RwBool IsCustomEnvMapPipeMaterialDataDefault(CustomEnvMapPipeMaterialData *pData)
    {
        return memcmp(pData, &fakeEnvMapPipeMatData, sizeof(CustomEnvMapPipeMaterialData)) == 0;
    }
    static void SetCustomEnvMapPipeMaterialDataDefaults(CustomEnvMapPipeMaterialData *pData);
    static RpMaterial *CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__);
    static RxPipeline *CreateCustomOpenGLObjPipe();
    static void CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags);
    static RwBool CustomPipeInstanceCB(void *object, RxOpenGLMeshInstanceData *instanceData,
                                       const RwBool instanceDLandVA, const RwBool reinstance);
public:
    CCustomCarEnvMapPipeline();
    ~CCustomCarEnvMapPipeline();
    static RwBool CreatePipe();
    static void DestroyPipe();
    static void PreRenderUpdate();
    static RwBool RegisterPlugin();
    static CustomEnvMapPipeMaterialData **GetEnvMapPipeDataPtrPtr(RpMaterial *);
    static CustomEnvMapPipeMaterialData *GetEnvMapPipeDataPtr(RpMaterial *);
    static CustomEnvMapPipeAtomicData **GetEnvMapPipeAtomicDataPtrPtr(RpAtomic *);
    static CustomEnvMapPipeAtomicData *GetEnvMapPipeAtomicDataPtr(RpAtomic *);
    static CustomEnvMapPipeAtomicData *AllocEnvMapPipeAtomicData(RpAtomic *pAtomic);
    static void SetCustomEnvMapPipeAtomicDataDefaults(CustomEnvMapPipeAtomicData *pData);
    static void SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture);
    static RwTexture *GetFxEnvTexture(RpMaterial *pMaterial);
    static void SetFxEnvShininess(RpMaterial *pMaterial, float envShininess);
    static float GetFxEnvShininess(RpMaterial *pMaterial);
    static void SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY);
    static float GetFxEnvScaleX(RpMaterial *pMaterial);
    static float GetFxEnvScaleY(RpMaterial *pMaterial);
    static void SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY);
    static float GetFxEnvTransSclX(RpMaterial *pMaterial);
    static float GetFxEnvTransSclY(RpMaterial *pMaterial);
    static float GetEnvMapLightingMult() { return m_EnvMapLightingMult; }
    static void SetEnvMapLightingMult(float m) { m_EnvMapLightingMult = m; }
    static CustomEnvMapPipeMaterialData *DuplicateCustomEnvMapPipeMaterialData(CustomEnvMapPipeMaterialData **ppData);
    static void SetFxSpecTexture(RpMaterial *pMaterial, RwTexture *customTexture);
    static RwTexture *GetFxSpecTexture(RpMaterial *pMaterial);
    static void SetFxSpecSpecularity(RpMaterial *pMaterial, float specularity);
    static float GetFxSpecSpecularity(RpMaterial *pMaterial);
    static RpAtomic *CustomPipeAtomicSetup(RpAtomic *pAtomic);
};
