#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/bamateri.h"

class CVehicleModelInfo;

// the dirt levels, from clean to the full grunge texture (name ours, not the original's (unconfirmed))
#define NUM_DIRT_TEXTURES 16

class CCarFXRenderer
{
    static RwTexture *ms_aDirtTextures[NUM_DIRT_TEXTURES];
public:
    static RwBool Initialise();
    static RwBool RegisterPlugins();
    static void Shutdown();
    static void PreRenderUpdate();
    static RpClump *CustomCarPipeClumpSetup(RpClump *pClump);
    static RpAtomic *CustomCarPipeAtomicSetup(RpAtomic *pAtomic);
    static RpAtomic *SetCustomFXAtomicRenderPipelinesVMICB(RpAtomic *pAtomic, void *pData);
    static RwBool IsCCPCPipelineAttached(RpAtomic *pAtomic);
    static void SetFxEnvMapLightMult(float m);
    static float GetFxEnvMapLightMult();
    static RwBool InitialiseDirtTexture();
    static void RemapDirt(CVehicleModelInfo *pModelInfo, UInt32 dirtLevel);
private:
    static RpMaterial *MaterialRemapDirtCB(RpMaterial *pMaterial, void *pData);
    static RpAtomic *AtomicRemapDirtCB(RpAtomic *pAtomic, void *pData);
};
