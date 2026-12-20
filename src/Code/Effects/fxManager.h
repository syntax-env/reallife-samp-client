// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "fxList.h"
#include "fxMem.h"
#include "fxSystem.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

// names ours, not the original's (unconfirmed)
#define FX_NUM_TEMP_MATRICES 8  // FxRwMatrixCreate's matrices
#define FX_NUM_EMITTER_PARTICLES 1000  // the particles all emitters share

class FxEmitterPrt_c;
class FxFrustumInfo_c;
class FxSystemBP_c;
class FxSystem_c;
class Particle_c;

class FxManager_c
{
    // FxInfoWind_c::GetValue reads the wind data; the emitters take and return particles
    friend class FxInfoWind_c;
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;

    List_c m_fxSystemBPList;
    List_c m_fxSystemList;
    FxEmitterPrt_c *m_emitterParticles;
    List_c m_emitterParticleList;
    int32 m_txdIndex;
    RwV3d *m_windDir;
    float *m_windStrength;
    FxFrustumInfo_c m_frustumInfo;
    int32 m_currTempMatrix;
    // a stack: FxRwMatrixCreate takes the next, FxRwMatrixDestroy gives back the last
    RwMatrix *m_pFxMatrices[FX_NUM_TEMP_MATRICES];
public:
    FxMemoryPool_c m_fxMemPool;
    bool8 m_foundHeatHazeInfo;
    FxManager_c();
    ~FxManager_c();
    bool8 Init();
    void Exit();
    void Update(RwCamera *camPtr, float deltaTime);
    void Render(RwCamera *camPtr, bool8 doHeatHaze);
    bool8 LoadFxProject(char *filename);
    void UnloadFxProject();
    FxSystem_c *CreateFxSystem(char *bpName, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation);
    FxSystem_c *CreateFxSystem(char *bpName, RwV3d *offsetPos, RwMatrix *parentMat, bool8 forceCreation);
    FxSystem_c *CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation);
    FxSystem_c *CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwV3d *offsetPos, RwMatrix *parentMat, bool8 forceCreation);
    void DestroyFxSystem(FxSystem_c *fxSysPtr);
    void DestroyAllFxSystems();
    FxSystemBP_c *FindFxSystemBP(char *name);
    void SetWindData(RwV3d *dir, float *strength);
    FxFrustumInfo_c *GetFrustumInfo();
    RwMatrix *FxRwMatrixCreate();
    void FxRwMatrixDestroy(RwMatrix *pTempMatrix);
private:
    bool8 ShouldCreate(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation);
    FxSystemBP_c *LoadFxSystemBP(char *filename, u_native fileId);
    Particle_c *GetParticle(int8 primType);
    void ReturnParticle(FxEmitterPrt_c *prtPtr);
    void CalcFrustumInfo(RwCamera *camPtr);
    void FreeUpParticle();
};

extern FxManager_c g_fxMan;

// Defined in fxManager.cpp; that this header declares it is unconfirmed
void TestMatrix(RwMatrix *pTempMatrix);
