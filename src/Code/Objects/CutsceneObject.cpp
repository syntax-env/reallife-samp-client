#include "CutsceneObject.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/KeyGen.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/Shadows.h"
#include "../RwStuff/handy.h"

CCutsceneObject::CCutsceneObject()
    : m_vecInitialPos(0.0f, 0.0f, 0.0f),
      m_vecAddPos(0.0f, 0.0f, 0.0f)
{
    SetStatus(STATUS_SIMPLE);
    SetUsesCollision(false);

    ObjectCreatedBy = CUTSCENE_OBJECT;
    m_pFrame = NULL;  // the whole union: arm64 zeroes 8 bytes with m_pObj (one stp)
    m_pObj = NULL;

    m_nFlags.bStreamingDontDelete = true;
    m_nFlags.bLightObject = true;
    SetIsStatic(false);
    SetIsBackfaceCulled(false);

    m_lightingFromCollision = 0.5f;
}

CCutsceneObject::~CCutsceneObject()
{
}

static RpAtomic *ForceVehiclePipeOnAtomicCB(RpAtomic *pAtomic, void *data)
{
    CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
    return pAtomic;
}

// the cutscene vehicles in the list get the vehicle pipeline on all their atomics
static void FixCutsceneVehiclePipe(int32 index, RpClump *pClump)
{
    static bool bWantedCsVehiclesHashTabInitialized = false;
    static uint32 WantedCsVehiclesHashTab[6];

    if (!bWantedCsVehiclesHashTabInitialized)
    {
        const char *aWantedCsVehicles[6] = {"cscopcarla92", "cscopcarsf",   "csbravura",
                                            "CsFireLa",     "csmothership", "CsVoodoo"};

        bWantedCsVehiclesHashTabInitialized = true;
        for (int32 i = 0; i < 6; i++)
            WantedCsVehiclesHashTab[i] = CKeyGen::GetUppercaseKey(aWantedCsVehicles[i]);
    }

    CClumpModelInfo *pClumpMI = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
    for (int32 i = 0; i < 6; i++)
    {
        if (pClumpMI->GetHashKey() == WantedCsVehiclesHashTab[i])
        {
            RpClumpForAllAtomics(pClump, ForceVehiclePipeOnAtomicCB, NULL);
            return;
        }
    }
}

void CCutsceneObject::SetModelIndex(uint32 index)
{
    CEntity::SetModelIndex(index);

    if (RwObjectGetType(m_pRwObject) == rpCLUMP)
    {
        RpAnimBlendClumpInit((RpClump *)m_pRwObject);
        (*RPANIMBLENDCLUMPDATA(m_pRwObject))->SetVelocityPtr((float *)&m_vecMoveSpeed);
        (*RPANIMBLENDCLUMPDATA(m_pRwObject))->SetExtract3dVelocity(true);

        FixCutsceneVehiclePipe(index, (RpClump *)m_pRwObject);
    }

    CModelInfo::GetModelInfo(index)->SetAlpha(255);
}

void CCutsceneObject::ProcessControl()
{
    // attached (the union, as IsAttachedToMatrix tests it: a frame, or a bone of m_pObj when that's set; original
    // quirk: bone 0 reads as not attached) objects follow the frame or bone; one attached to a bone waits a turn
    // (postponed) so its parent is processed first
    if (m_pFrame && m_pObj && !GetWasPostponed())
    {
        SetWasPostponed(true);
        return;
    }

    CPhysical::ProcessControl();

    if (m_pFrame)
    {
        if (m_pObj)
        {
            m_pObj->UpdateRpHAnim();
            RpHAnimHierarchy *pHier = GetAnimHierarchyFromClump((RpClump *)m_pObj->GetRwObject());
            GetMatrix() = CMatrix(&RpHAnimHierarchyGetMatrixArray(pHier)[m_boneIndex], false);
            SetWasPostponed(false);
        }
        else
        {
            GetMatrix() = CMatrix(RwFrameGetLTM(m_pFrame), false);
        }
    }
    else
    {
        if (CTimer::GetTimeStep() < 0.01f)
            m_vecMoveSpeed /= 0.01f;
        else
            m_vecMoveSpeed /= CTimer::GetTimeStep();

        if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bCoorsFrozenByScript)
        {
            m_vecMoveSpeed.x = m_vecMoveSpeed.y = m_vecMoveSpeed.z = 0.0f;
        }
        else
        {
            m_vecAddPos += m_vecMoveSpeed * CTimer::GetTimeStep();
            CVector vecCurrent = m_vecInitialPos + m_vecAddPos;
            GetMatrix().tx = vecCurrent.x;
            GetMatrix().ty = vecCurrent.y;
            GetMatrix().tz = vecCurrent.z;
        }
    }
}

void CCutsceneObject::PreRender()
{
    if (m_pFrame)
    {
        if (m_pObj)
        {
            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromClump((RpClump *)m_pObj->GetRwObject());
            RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[m_boneIndex];
            GetMatrix() = CMatrix(pMatrix, false);
        }
        else
        {
            GetMatrix() = CMatrix(RwFrameGetLTM(m_pFrame), false);
        }

        if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        {
            RpClump *pClump = (RpClump *)m_pRwObject;
            if (IsClumpSkinned(pClump))
            {
                RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
                CAnimBlendClumpData *pAnimBlendClump = *RPANIMBLENDCLUMPDATA(pClump);
                RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
                pGeom->morphTarget->boundingSphere.center = pAnimBlendClump->GetFrameDataArray()->pStdKeyFrame->t;
            }
        }
    }

    if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        UpdateRpHAnim();

    g_realTimeShadowMan.DoShadowThisFrame(this);

    if (m_pRealTimeShadow == NULL)
    {
        CShadows::StoreShadowForPedObject(this, CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
    }

    if (GetModelIndex() == 1)
    {
        CPed::ShoulderBoneRotation((RpClump *)m_pRwObject);
        m_nFlags.bDontUpdateHierarchy = true;
    }

    CVector TestCoors = GetPosition();
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors.z += 0.5f;
    ReturnValue = CWorld::ProcessVerticalLine(TestCoors, TestCoors.z - 5.0f, TestColPoint, TestEntity, true, false,
                                              false, false, false, false, NULL);
    if (ReturnValue == true)
    {
        uint8 lighting = TestColPoint.GetLightingB();
        float fLighting = CColTriangle::CalculateLighting(lighting, 0.5f);
        float fChangeRate = CTimer::GetTimeStep() * 0.1f;
        m_lightingFromCollision = fChangeRate * fLighting + (1.0f - fChangeRate) * m_lightingFromCollision;
    }
}
