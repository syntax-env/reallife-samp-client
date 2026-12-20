#include "fxManager.h"
#include "fx.h"
#include "fxEmitter.h"
#include "../Core/KeyGen.h"
#include "../Maths/Maths.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../RwStuff/TxdStore.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/src/plcore/bavector.h"
#include "../../RWMBR/SDK/src/baframe.h"

#include <stdio.h>
#include <stdlib.h>

#define FX_MATRIX_LIMIT \
    70000.0f  // a matrix with an element beyond this is broken; name ours, not the original's (unconfirmed)

void LogTestMatrix(const char *format, const char *file, int line)
{
}

// A stand-in, not the original's (#2034): something before each zero test read the row's y and z and left no code.
// name ours, not the original's
static inline void TestMatrixComponents(float y, float z)
{
}

void TestMatrix(RwMatrix *pTempMatrix)
{
    // Nothing returns early: every `bx lr` is on the function's last line (119:47). The range test's block falls into
    // the zero tests (jump threading removes that path later), so its GEPs don't dominate them. That leaves each
    // row's store addresses in its own `if` as nested GEPs (the base plus 16, then 4), the only form that keeps
    // `x` out of arm64's merged `y`/`z` store and gives armv7 its constants' order.
    if (NULL != pTempMatrix)
    {
        if (pTempMatrix->right.x < -FX_MATRIX_LIMIT || pTempMatrix->right.x > FX_MATRIX_LIMIT ||
            pTempMatrix->right.y < -FX_MATRIX_LIMIT || pTempMatrix->right.y > FX_MATRIX_LIMIT ||
            pTempMatrix->right.z < -FX_MATRIX_LIMIT || pTempMatrix->right.z > FX_MATRIX_LIMIT ||
            pTempMatrix->up.x < -FX_MATRIX_LIMIT || pTempMatrix->up.x > FX_MATRIX_LIMIT ||
            pTempMatrix->up.y < -FX_MATRIX_LIMIT || pTempMatrix->up.y > FX_MATRIX_LIMIT ||
            pTempMatrix->up.z < -FX_MATRIX_LIMIT || pTempMatrix->up.z > FX_MATRIX_LIMIT ||
            pTempMatrix->at.x < -FX_MATRIX_LIMIT || pTempMatrix->at.x > FX_MATRIX_LIMIT ||
            pTempMatrix->at.y < -FX_MATRIX_LIMIT || pTempMatrix->at.y > FX_MATRIX_LIMIT ||
            pTempMatrix->at.z < -FX_MATRIX_LIMIT || pTempMatrix->at.z > FX_MATRIX_LIMIT ||
            pTempMatrix->pos.x < -FX_MATRIX_LIMIT || pTempMatrix->pos.x > FX_MATRIX_LIMIT ||
            pTempMatrix->pos.y < -FX_MATRIX_LIMIT || pTempMatrix->pos.y > FX_MATRIX_LIMIT ||
            pTempMatrix->pos.z < -FX_MATRIX_LIMIT || pTempMatrix->pos.z > FX_MATRIX_LIMIT)
        {
            LogTestMatrix("Matrix out of range %s %d", __FILE__, __LINE__);
            RwMatrixSetIdentityMacro(pTempMatrix);
        }

        // Something before each zero test read the row's y and z and left no code: the original's third compare
        // sits in a block that also loads y (`x == 0.0f && y == 0.0f && y == z` gives every instruction but that
        // compare), and plain `&&` tests are 56 bytes longer on armv7. The tests are `&&` (each row's line-table row is
        // at its first `&&`) through RenderWare's row getters, whose columns fit the original's exactly (72:50, 89:47,
        // 106:47). Neither binary shows what the read was; the empty TestMatrixComponents call stands in for it.
        // Maintainer's choice, unconfirmed (#2034).
        TestMatrixComponents(RwMatrixGetRight(pTempMatrix)->y, RwMatrixGetRight(pTempMatrix)->z);
        if ((RwMatrixGetRight(pTempMatrix)->x == 0.0f) && (RwMatrixGetRight(pTempMatrix)->y == 0.0f) &&
            (RwMatrixGetRight(pTempMatrix)->z == 0.0f))
        {
            pTempMatrix->right.x = 1.0f;
            pTempMatrix->right.y = 0.0f;
            pTempMatrix->right.z = 0.0f;
        }

        // As for right (#2034).
        TestMatrixComponents(RwMatrixGetUp(pTempMatrix)->y, RwMatrixGetUp(pTempMatrix)->z);
        if ((RwMatrixGetUp(pTempMatrix)->x == 0.0f) && (RwMatrixGetUp(pTempMatrix)->y == 0.0f) &&
            (RwMatrixGetUp(pTempMatrix)->z == 0.0f))
        {
            pTempMatrix->up.x = 0.0f;
            pTempMatrix->up.y = 1.0f;
            pTempMatrix->up.z = 0.0f;
        }

        // As for right (#2034).
        TestMatrixComponents(RwMatrixGetAt(pTempMatrix)->y, RwMatrixGetAt(pTempMatrix)->z);
        if ((RwMatrixGetAt(pTempMatrix)->x == 0.0f) && (RwMatrixGetAt(pTempMatrix)->y == 0.0f) &&
            (RwMatrixGetAt(pTempMatrix)->z == 0.0f))
        {
            pTempMatrix->at.x = 0.0f;
            pTempMatrix->at.y = 0.0f;
            pTempMatrix->at.z = 1.0f;
        }
    }
}

FxManager_c g_fxMan;

FxManager_c::FxManager_c()
{
    m_emitterParticles = NULL;
}

FxManager_c::~FxManager_c()
{
}

bool8 FxManager_c::Init()
{
    m_fxMemPool.Init();

    m_currTempMatrix = 0;

    for (int32 i = 0; i < FX_NUM_TEMP_MATRICES; i++)
        m_pFxMatrices[i] = RwMatrixCreate();

    m_emitterParticles = new FxEmitterPrt_c[FX_NUM_EMITTER_PARTICLES];

    for (int32 i = 0; i < FX_NUM_EMITTER_PARTICLES; i++)
        m_emitterParticleList.AddItem(&m_emitterParticles[i]);

    return true;
}

void FxManager_c::Exit()
{
    DestroyAllFxSystems();

    m_fxSystemBPList.RemoveAll();

    m_emitterParticles = NULL;
    m_emitterParticleList.RemoveAll();

    CTxdStore::RemoveTxdSlot(m_txdIndex);

    for (int32 i = 0; i < FX_NUM_TEMP_MATRICES; i++)
        RwMatrixDestroy(m_pFxMatrices[i]);

    m_fxMemPool.Exit();
}

FxFrustumInfo_c *FxManager_c::GetFrustumInfo()
{
    return &m_frustumInfo;
}

void FxManager_c::CalcFrustumInfo(RwCamera *camPtr)
{
    const RwV2d *pVw = &camPtr->viewWindow;
    RwMatrix *camMatPtr = RwFrameGetMatrix(RwCameraGetFrame(camPtr));

    float dy = CMaths::Sqrt(pVw->x * pVw->x + pVw->y * pVw->y);
    float farPlane = camPtr->farPlane;
    float dw = farPlane * CMaths::Sqrt(dy * dy + 1.0f);

    float beta = CMaths::ATan2(dy, 1.0f);
    beta = beta * (180.0f / 3.14159f);
    float alpha = 180.0f - 2.0f * beta;

    float sa = CMaths::Sin(alpha * (3.14159f / 180.0f));
    float sb = CMaths::Sin(beta * (3.14159f / 180.0f));

    float x = dw / sa * sb;

    RwV3d c;
    RwV3dScale(&c, &camMatPtr->at, x);

    RwV3dAdd(&c, &c, &camMatPtr->pos);

    m_frustumInfo.m_boundingSphere.m_center = c;
    m_frustumInfo.m_boundingSphere.m_radius = x;

    for (int32 i = 0; i < 4; i++)
    {
        m_frustumInfo.m_planes[i].m_normal = camPtr->frustumPlanes[i + 2].plane.normal;
        m_frustumInfo.m_planes[i].m_dist = camPtr->frustumPlanes[i + 2].plane.distance;
    }
}

void FxManager_c::Update(RwCamera *camPtr, float deltaTime)
{
    CalcFrustumInfo(camPtr);

    FxSystemBP_c *fxSysBPPtr;
    for (fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetHead(); fxSysBPPtr;
         fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetNext(fxSysBPPtr))
        fxSysBPPtr->Update(deltaTime);

    FxSystem_c *fxSysPtr = (FxSystem_c *)m_fxSystemList.GetHead();
    while (fxSysPtr)
    {
        FxSystem_c *nextPtr = (FxSystem_c *)m_fxSystemList.GetNext(fxSysPtr);

        if (fxSysPtr->Update(camPtr, deltaTime))
            DestroyFxSystem(fxSysPtr);

        fxSysPtr = nextPtr;
    }
}

void FxManager_c::Render(RwCamera *camPtr, bool8 doHeatHaze)
{
    float brightness = 1.0f;

    brightness = 1.0f - cbrGetDayNightBalanceParam();
    brightness = brightness * 0.6f + 0.4f;

    m_foundHeatHazeInfo = false;

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);

    FxSystemBP_c *fxSysBPPtr;
    for (fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetHead(); fxSysBPPtr;
         fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetNext(fxSysBPPtr))
        fxSysBPPtr->Render(camPtr, brightness, doHeatHaze);

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void FxManager_c::UnloadFxProject()
{
    DestroyAllFxSystems();

    m_fxSystemBPList.RemoveAll();

    m_fxMemPool.Reset();

    m_emitterParticleList.RemoveAll();

    m_emitterParticles = new FxEmitterPrt_c[FX_NUM_EMITTER_PARTICLES];

    for (int32 i = 0; i < FX_NUM_EMITTER_PARTICLES; i++)
        m_emitterParticleList.AddItem(&m_emitterParticles[i]);
}

FxSystem_c *FxManager_c::CreateFxSystem(char *bpName, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation)
{
    return CreateFxSystem(FindFxSystemBP(bpName), offsetMat, parentMat, forceCreation);
}

FxSystem_c *FxManager_c::CreateFxSystem(char *bpName, RwV3d *offsetPos, RwMatrix *parentMat, bool8 forceCreation)
{
    return CreateFxSystem(FindFxSystemBP(bpName), offsetPos, parentMat, forceCreation);
}

bool8 FxManager_c::ShouldCreate(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation)
{
    if (!forceCreation)
    {
        if (fxSysBPPtr->m_boundingSphere)
        {
            RwMatrix *pCompositeMat = g_fxMan.FxRwMatrixCreate();

            if (parentMat)
                RwMatrixMultiply(pCompositeMat, offsetMat, parentMat);
            else
                *pCompositeMat = *offsetMat;

            FxSphere_c sphere;
            RwV3dTransformPoints(&sphere.m_center, &fxSysBPPtr->m_boundingSphere->m_center, 1, pCompositeMat);
            sphere.m_radius = fxSysBPPtr->m_boundingSphere->m_radius;

            g_fxMan.FxRwMatrixDestroy(pCompositeMat);

            if (!GetFrustumInfo()->IsCollision(&sphere))
                return false;
        }
    }

    return true;
}

FxSystem_c *FxManager_c::CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat,
                                        bool8 forceCreation)
{
    if (fxSysBPPtr == NULL)
        return NULL;

    if (!ShouldCreate(fxSysBPPtr, offsetMat, parentMat, forceCreation))
        return NULL;

    FxSystem_c *fxSysPtr = new FxSystem_c;
    fxSysPtr->Init(fxSysBPPtr, offsetMat, parentMat);

    m_fxSystemList.AddItem(fxSysPtr);

    if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
        fxSysPtr->SetRateMult(0.5f);
    else if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM)
        fxSysPtr->SetRateMult(0.75f);
    else if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        fxSysPtr->SetRateMult(1.0f);

    return fxSysPtr;
}

FxSystem_c *FxManager_c::CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwV3d *offsetPos, RwMatrix *parentMat,
                                        bool8 forceCreation)
{
    if (fxSysBPPtr == NULL)
        return NULL;

    RwMatrix *pFxSysMat = g_fxMan.FxRwMatrixCreate();

    RwMatrixSetIdentityMacro(pFxSysMat);
    pFxSysMat->pos.x = offsetPos->x;
    pFxSysMat->pos.y = offsetPos->y;
    pFxSysMat->pos.z = offsetPos->z;
    RwMatrixUpdate(pFxSysMat);

    TestMatrix(pFxSysMat);

    if (!ShouldCreate(fxSysBPPtr, pFxSysMat, parentMat, forceCreation))
    {
        g_fxMan.FxRwMatrixDestroy(pFxSysMat);
        return NULL;
    }

    FxSystem_c *fxSysPtr = new FxSystem_c;
    fxSysPtr->Init(fxSysBPPtr, pFxSysMat, parentMat);

    m_fxSystemList.AddItem(fxSysPtr);

    if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
        fxSysPtr->SetRateMult(0.5f);
    else if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM)
        fxSysPtr->SetRateMult(0.75f);
    else if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        fxSysPtr->SetRateMult(1.0f);

    g_fxMan.FxRwMatrixDestroy(pFxSysMat);

    return fxSysPtr;
}

void FxManager_c::DestroyFxSystem(FxSystem_c *fxSysPtr)
{
    for (int32 i = 0; i < fxSysPtr->m_bpPtr->m_numFxPrimBPs; i++)
    {
        FxEmitterPrt_c *prtPtr = (FxEmitterPrt_c *)fxSysPtr->m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.GetHead();
        while (prtPtr)
        {
            FxEmitterPrt_c *nextPtr =
                (FxEmitterPrt_c *)fxSysPtr->m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.GetNext(prtPtr);

            if (prtPtr->m_fxSysPtr == fxSysPtr)
            {
                fxSysPtr->m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.RemoveItem(prtPtr);
                g_fxMan.ReturnParticle(prtPtr);
            }

            prtPtr = nextPtr;
        }
    }

    m_fxSystemList.RemoveItem(fxSysPtr);

    fxSysPtr->Exit();
    delete fxSysPtr;
}

void FxManager_c::DestroyAllFxSystems()
{
    FxSystem_c *fxSysPtr = (FxSystem_c *)m_fxSystemList.GetHead();
    while (fxSysPtr)
    {
        FxSystem_c *nextPtr = (FxSystem_c *)m_fxSystemList.GetNext(fxSysPtr);

        DestroyFxSystem(fxSysPtr);

        fxSysPtr = nextPtr;
    }
}

FxSystemBP_c *FxManager_c::FindFxSystemBP(char *name)
{
    char txt[128];

    uint32 hashKey = CKeyGen::GetUppercaseKey(name);

    FxSystemBP_c *fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetHead();
    while (fxSysBPPtr)
    {
        if (hashKey == fxSysBPPtr->m_hashName)
            return fxSysBPPtr;

        fxSysBPPtr = (FxSystemBP_c *)m_fxSystemBPList.GetNext(fxSysBPPtr);
    }

    sprintf(txt, "Cannot Find Fx System Blueprint - %s", name);

    return NULL;
}

void FxManager_c::ReturnParticle(FxEmitterPrt_c *prtPtr)
{
    m_emitterParticleList.AddItem(prtPtr);
}

Particle_c *FxManager_c::GetParticle(int8 primType)
{
    if (primType == FX_PRIM_EMITTER)
        return (Particle_c *)m_emitterParticleList.RemoveHead();

    return NULL;
}

void FxManager_c::SetWindData(RwV3d *dir, float *strength)
{
    m_windDir = dir;
    m_windStrength = strength;
}

void FxManager_c::FreeUpParticle()
{
    bool8 done = false;

    while (!done)
    {
        int32 numSystems = m_fxSystemList.GetNumItems();
        int32 sysId = rand() % numSystems;
        FxSystem_c *pFxSys = (FxSystem_c *)m_fxSystemList.GetItemOffset(true, sysId);

        if (!pFxSys->m_mustCreatePrts)
        {
            if (pFxSys->m_bpPtr->FreePrtFromSystem(pFxSys))
                done = true;
        }
    }
}

RwMatrix *FxManager_c::FxRwMatrixCreate()
{
    RwMatrix *pReturnMat = m_pFxMatrices[m_currTempMatrix];
    m_currTempMatrix++;
    return pReturnMat;
}

void FxManager_c::FxRwMatrixDestroy(RwMatrix *pTempMatrix)
{
    TestMatrix(pTempMatrix);

    m_currTempMatrix--;
}
