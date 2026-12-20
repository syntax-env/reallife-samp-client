#pragma once

#include "../../Core/Endianness.h"
#include "../../Core/dma.h"
#include "../../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../../RWMBR/SDK/src/batextur.h"
#include "../../../RWMBR/SDK/src/pipe/p2/p2core.h"
#include "../../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../../RWMBR/SDK/src/plcore/baresour.h"
#include "../../../RWMBR/SDK/src/plcore/bastream.h"
#include "../../../RWMBR/SDK/world/baclump.h"
#include "../../../RWMBR/SDK/world/bageomet.h"
#include "../../../RWMBR/SDK/world/bamateri.h"
#include "../../../RWMBR/SDK/world/pipe/p2/mbr/openglpipe.h"

// the pipeline's ID (GetPipelineID) and its plugin's (names ours, not the original's (unconfirmed))
#define CUSTOM_BUILDING_DN_PIPE_ID 0x53F20098
#define rwID_EXTRAVERTCOLOURPLUGIN 0x253F2F9

struct CDNGeomExtension
{
    RwRGBA *m_pNightColTable;
    RwRGBA *m_pDayColTable;
    float m_fCurrentDNValue;
};

class CCustomBuildingDNPipeline
{
    static RxPipeline *ObjPipeline;
    static float m_fDNBalanceParam;
    static uint32 m_AtmDNWorkingIndex;
    static RwBool m_bCameraChange;
    static RwBool m_bDeviceSupportsVS11;
public:
    static int32 ms_extraVertColourPluginOffset;
private:
    static RpMaterial *CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__);
    static void *pluginExtraVertColourConstructorCB(void *object, RwInt32 offset, RwInt32 size);
    static void *pluginExtraVertColourDestructorCB(void *object, RwInt32 offset, RwInt32 size);
    static RwStream *pluginExtraVertColourStreamReadCB(RwStream *pStream, RwInt32 len, void *pData, RwInt32 offset,
                                                       RwInt32 size);
    static RwStream *pluginExtraVertColourStreamWriteCB(RwStream *pStream, RwInt32 len, const void *pData,
                                                        RwInt32 offset, RwInt32 size);
    static RwInt32 pluginExtraVertColourStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size);
    static RwBool CustomPipeInstanceCB(void *object, RxOpenGLMeshInstanceData *instanceData,
                                       const RwBool instanceDLandVA, const RwBool reinstance);
    static void CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags);
    static RxPipeline *CreateCustomObjPipe();
public:
    CCustomBuildingDNPipeline();
    ~CCustomBuildingDNPipeline();
    static RwBool CreatePipe();
    static void DestroyPipe();
    static RpAtomic *CustomPipeAtomicSetup(RpAtomic *pAtomic);
    static RwBool UsesThisPipeline(RpAtomic *pAtomic);
    static RwBool ExtraVertColourPluginAttach();
    static uint8 *GetExtraVertColourPtr(RpGeometry *pGeom);
    static void SetDNBalanceParam(float b) { m_fDNBalanceParam = b; }
    // the body is from its users (CSkidmarks::Render)
    static float GetDNBalanceParam() { return m_fDNBalanceParam; }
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
};
