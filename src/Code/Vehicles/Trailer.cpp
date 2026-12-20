#include "Trailer.h"
#include "../Audio/AEVehicleAudioEntity.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Maths/Maths.h"
#include "../Core/Timer.h"
#include "../RwStuff/MemoryMgr.h"
#include "../Core/World.h"
#include "../Collision/Collision.h"
#include "../Control/record.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Core/ModelIds.h"

float CTrailer::m_fTrailerSuspensionForce = 1.5f;
float CTrailer::m_fTrailerDampingForce = 0.1f;

CTrailer::CTrailer(int nModelIndex, UInt8 CreatedBy)
    : CAutomobile(nModelIndex, CreatedBy, false)
{
    m_vehicleType = VEHICLE_TYPE_TRAILER;

    m_aSupportRatios[0] = BILLS_EXTENSION_LIMIT;
    m_aSupportRatios[1] = BILLS_EXTENSION_LIMIT;
    m_fSupportExtension = 1.0f;
    m_fSupportMinRatio = BILLS_EXTENSION_LIMIT;

    // these two models have no support legs: an extension of -1000 marks that, and the support
    // code then leaves the trailer to CAutomobile
    if (GetModelIndex() == MODEL_BAGBOXA || GetModelIndex() == MODEL_BAGBOXB)
    {
        m_fSupportExtension = -1000.0f;
    }

    SetupSuspensionLines();

    SetStatus(STATUS_ABANDONED);
}

CTrailer::~CTrailer()
{
}

void CTrailer::SetupSuspensionLines()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (m_fSupportExtension == -1000.0f)
    {
        CAutomobile::SetupSuspensionLines();
        return;
    }

    // a line per wheel (0 to 3) and per support leg (4 and 5)
    if (pColData->m_pLineArray == NULL)
    {
        pColData->m_nNoOfLines = 6;
        pColData->m_pLineArray = (CColLine *)CMemoryMgr::Malloc(6 * sizeof(CColLine));
    }

    CVector posn;
    int16 i;

    for (i = 0; i < 4; i++)
    {
        pModelInfo->GetWheelPosn(i, posn, false);

        m_aWheelSuspensionHeights[i] = posn.z;

        posn.z += pHandling->fSuspensionUpperLimit;
        pColData->m_pLineArray[i].m_vecStart = posn;

        posn.z += pHandling->fSuspensionLowerLimit - pHandling->fSuspensionUpperLimit - pModelInfo->m_wheelScale * 0.5f;
        pColData->m_pLineArray[i].m_vecEnd = posn;

        m_fSuspensionLength[i] = pHandling->fSuspensionUpperLimit - pHandling->fSuspensionLowerLimit;
        m_fLineLength[i] = pColData->m_pLineArray[i].m_vecStart.z - pColData->m_pLineArray[i].m_vecEnd.z;
    }

    if (pColData->m_pLineArray[0].m_vecEnd.z < colModel.GetBoundBox().m_vecMin.z)
    {
        colModel.GetBoundBox().m_vecMin.z = pColData->m_pLineArray[0].m_vecEnd.z;
    }

    float fMaxDist = MAX(colModel.GetBoundBox().m_vecMin.Magnitude(), colModel.GetBoundBox().m_vecMax.Magnitude());

    if (colModel.GetBoundRadius() < fMaxDist)
    {
        colModel.SetBoundRadius(fMaxDist);
    }

    if (m_aCarNodes[CAR_MISC_A])
    {
        RwMatrix tempNodeMatrx;
        RwFrame *pFrame = m_aCarNodes[CAR_MISC_A];
        RwFrame *pParentFrame = pFrame;

        RwMatrixCopy(&tempNodeMatrx, RwFrameGetMatrix(pFrame));

        pFrame = RwFrameGetParent(pFrame);
        while (pFrame)
        {
            RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);

            pFrame = RwFrameGetParent(pFrame);
            if (pFrame == pParentFrame)
            {
                pFrame = NULL;
            }
        }

        posn = CVector(*RwMatrixGetPos(&tempNodeMatrx));

        m_fSupportStartZ = posn.z;

        posn = colModel.GetBoundBox().m_vecMax;
    }
    else
    {
        posn = colModel.GetBoundBox().m_vecMax;
    }

    posn.x = colModel.GetBoundBox().m_vecMin.x;
    posn.z = colModel.GetBoundBox().m_vecMax.z;
    pColData->m_pLineArray[4].m_vecStart = posn;

    posn.z = colModel.GetBoundBox().m_vecMin.z;
    pColData->m_pLineArray[4].m_vecEnd = posn;

    posn.x = -posn.x;
    posn.z = colModel.GetBoundBox().m_vecMax.z;
    pColData->m_pLineArray[5].m_vecStart = posn;

    posn.z = colModel.GetBoundBox().m_vecMin.z;
    pColData->m_pLineArray[5].m_vecEnd = posn;

    float fStart = pColData->m_pLineArray[0].m_vecStart.z;
    float fLength = m_fSuspensionLength[0];

    float fFracOnWheels =
        CMaths::Abs(pColData->m_pLineArray[0].m_vecStart.y + pColData->m_pLineArray[1].m_vecStart.y) * 0.5f;
    fFracOnWheels = CMaths::Abs(pColData->m_pLineArray[4].m_vecStart.y) /
                    (CMaths::Abs(pColData->m_pLineArray[4].m_vecStart.y) + fFracOnWheels);

    m_fHeightAboveRoad = pModelInfo->m_wheelScale * 0.5f +
                         (fLength * (fFracOnWheels / (pHandling->fSuspensionForce * -4.0f) + 1.0f) - fStart);

    m_fRearHeightAboveRoad = m_fHeightAboveRoad;

    pColData->m_pLineArray[4].m_vecEnd.z = pColData->m_pLineArray[4].m_vecStart.z -
                                           (pColData->m_pLineArray[4].m_vecStart.z + m_fHeightAboveRoad) /
                                               ((1.0f - fFracOnWheels) / (m_fTrailerSuspensionForce * -2.0f) + 1.0f);
    pColData->m_pLineArray[5].m_vecEnd.z = pColData->m_pLineArray[4].m_vecEnd.z;

    for (i = 0; i < 4; i++)
    {
        m_aWheelSuspensionHeights[i] = -m_fHeightAboveRoad + pModelInfo->GetWheelScale(true) * 0.5f;
    }
}

float TRAILER_TOWED_MINRATIO = 0.9f;

// How fast the support legs retract while towed, extend once unhitched, and extend while still almost retracted
// (the legs' extension runs from 0, retracted, to 1)
static const float TRAILER_SUPPORT_RETRACTION_RATE = 0.002f;
static const float TRAILER_SUPPORT_EXTENSION_RATE = 0.002f;
static const float TRAILER_SUPPORT_WAIT_EXTENSION_RATE = 0.0005f;

void CTrailer::ProcessControl()
{
    CAutomobile::ProcessControl();

    if (m_nFlags.bWasPostponed)
    {
        return;
    }

    if (m_fSupportExtension == -1000.0f)
    {
        return;
    }

    if (m_pTowingVehicle && m_fSupportExtension > 0.0f)
    {
        m_fSupportExtension =
            CMaths::Max(m_fSupportExtension + CTimer::GetTimeStep() * -TRAILER_SUPPORT_RETRACTION_RATE, 0.0f);
    }
    else if (m_fSupportExtension < 1.0f && !m_pTowingVehicle)
    {
        if (m_fSupportExtension > 0.1f)
        {
            m_fSupportExtension =
                CMaths::Min(m_fSupportExtension + CTimer::GetTimeStep() * TRAILER_SUPPORT_EXTENSION_RATE, 1.0f);
        }
        else
        {
            m_fSupportExtension += CTimer::GetTimeStep() * TRAILER_SUPPORT_WAIT_EXTENSION_RATE;
        }

        m_nNoOfStaticFrames = 0;
    }

    if (GetStatus() == STATUS_TRAILER || GetStatus() == STATUS_SIMPLE_TRAILER)
    {
        m_fSupportMinRatio = MAX(TRAILER_TOWED_MINRATIO, m_fSupportExtension);
    }
    else
    {
        m_fSupportMinRatio = m_fSupportExtension;
    }

    m_aSupportRatios[0] = m_fSupportMinRatio;
    m_aSupportRatios[1] = m_fSupportMinRatio;
}

bool CTrailer::ProcessAI(uint32 &nProcContFlags)
{
    bool nReturnValue = CAutomobile::ProcessAI(nProcContFlags);

    if (GetStatus() == STATUS_ABANDONED && (m_fSupportExtension > 0.5f || m_fSupportExtension == -1000.0f))
    {
        ScanForTowLink();
    }
    else if (GetStatus() == STATUS_TRAILER && m_pTowingVehicle)
    {
        if (m_fSupportExtension == -1000.0f)
        {
            float fHeadingDiff = m_pTowingVehicle->GetHeading();
            float fThisHeading = GetHeading();

            if (fHeadingDiff > fThisHeading + PI)
            {
                fHeadingDiff -= TWOPI;
            }
            else if (fHeadingDiff < fThisHeading - PI)
            {
                fHeadingDiff += TWOPI;
            }

            fHeadingDiff -= fThisHeading;
            SetSteerAngle(fHeadingDiff);
        }
        else
        {
            SetBrakePedal(m_pTowingVehicle->GetBrakePedal());
        }
    }

    return nReturnValue;
}

void CTrailer::ProcessSuspension()
{
    CAutomobile::ProcessSuspension();

    if (m_fSupportExtension == -1000.0f)
    {
        return;
    }

    float aWheelSpringForces[2];
    CVector aSpeeds[2];
    CVector aOffsets[2];
    int i;

    for (i = 0; i < 2; i++)
    {
        aWheelSpringForces[i] = 0.0f;
        aSpeeds[i] = CVector(0.0f, 0.0f, 0.0f);
        aOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
    }

    for (i = 0; i < 2; i++)
    {
        if (m_aSupportRatios[i] < m_fSupportMinRatio && m_fSupportMinRatio > 0.1f)
        {
            float fTempSupportRatio = m_aSupportRatios[i] / m_fSupportMinRatio;

            CVector vecDirn = -1.0f * GetMatrix().GetUp();

            aOffsets[i] = m_aSupportColPoints[i].GetPosition() - GetPosition();

            ApplySpringCollisionAlt(m_fTrailerSuspensionForce, vecDirn, aOffsets[i], fTempSupportRatio, 1.0f,
                                    m_aSupportColPoints[i].GetNormal(), aWheelSpringForces[i]);
        }
    }

    for (i = 0; i < 2; i++)
    {
        if (m_aSupportRatios[i] < m_fSupportMinRatio && m_fSupportMinRatio > 0.1f)
        {
            aSpeeds[i] = GetSpeed(aOffsets[i]);
        }
    }

    for (i = 0; i < 2; i++)
    {
        if (m_aSupportRatios[i] < m_fSupportMinRatio && m_fSupportMinRatio > 0.1f)
        {
            CVector vecDirn = -GetMatrix().GetUp();

            if (m_aSupportColPoints[i].GetNormal().z > 0.35f)
            {
                vecDirn = -m_aSupportColPoints[i].GetNormal();
            }

            ApplySpringDampening(m_fTrailerDampingForce, aWheelSpringForces[i], vecDirn, aOffsets[i], aSpeeds[i]);
        }
    }

    if (GetStatus() != STATUS_TRAILER && GetStatus() != STATUS_SIMPLE_TRAILER)
    {
        // the support legs go through ProcessCarWheelPair as the wheels in slots 0 and 1, intact while they touch the
        // ground and missing while they don't; those wheels' own status is put back after
        uint8 tempWheelState[2];

        for (int i = 0; i < 2; i++)
        {
            tempWheelState[i] = Damage.GetWheelStatus(i);

            if (m_aSupportRatios[i] < m_fSupportMinRatio && m_fSupportMinRatio > 0.1f)
            {
                aSpeeds[i] = GetSpeed(aOffsets[i]);
                Damage.SetWheelStatus(i, DT_WHEEL_INTACT);
            }
            else
            {
                Damage.SetWheelStatus(i, DT_WHEEL_MISSING);
            }
        }

        float fAdhesiveScalar = pHandling->fTractionMultiplier * G_fGravity / nNumWheels;

        ProcessCarWheelPair(0, 1, 0.0f, aSpeeds, aOffsets, fAdhesiveScalar, 0.0f, 1000.0f, true);

        Damage.SetWheelStatus(0, tempWheelState[0]);
        Damage.SetWheelStatus(1, tempWheelState[1]);
    }
}

void CTrailer::PreRender()
{
    CAutomobile::PreRender();

    CColModel &colModel = CModelInfo::GetColModel(GetModelIndex());
    CCollisionData *pColData = colModel.GetCollisionData();
    CMatrix matrix;
    CVector posn;

    if (m_aCarNodes[CAR_MISC_A] && pColData->m_nNoOfLines >= 5 &&
        (m_vecMoveSpeed.x != 0.0f || m_vecMoveSpeed.y != 0.0f || m_vecMoveSpeed.z != 0.0f || m_vecTurnSpeed.x != 0.0f ||
         m_vecTurnSpeed.y != 0.0f || m_vecTurnSpeed.z != 0.0f || !m_nNoOfStaticFrames))
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_MISC_A]), false);

        posn = matrix.GetTranslate();

        float fAveSupportRatio = 0.5f * (m_aSupportRatios[0] + m_aSupportRatios[1]);
        fAveSupportRatio = CMaths::Min(fAveSupportRatio, m_fSupportExtension);

        float fAvePosY = posn.y / pColData->m_pLineArray[4].m_vecStart.y;

        posn.z = pColData->m_pLineArray[4].m_vecStart.z +
                 fAveSupportRatio * (pColData->m_pLineArray[4].m_vecEnd.z - pColData->m_pLineArray[4].m_vecStart.z);
        posn.z = fAvePosY * posn.z - (1.0f - fAvePosY) * m_fHeightAboveRoad;

        posn.z = CMaths::Min(posn.z, m_fSupportStartZ);

        matrix.SetTranslate(posn);
        matrix.UpdateRW();
    }

    if (GetModelIndex() == MODEL_FARMTR1)
    {
        // Initialised: the original's location list has a constant 0 from the block's start (the PC 1.0 build declares
        // it bare, #2513)
        float fRotCarbAngle = 0.0f;

        if (PropRotate > TWOPI)
        {
            PropRotate -= TWOPI;
        }

        fRotCarbAngle = PropRotate =
            PropRotate -
            MAX(0.0f, MIN(0.1f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()))) * CTimer::GetTimeStep();
        SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, fRotCarbAngle, true);
    }
}

void CTrailer::ResetSuspension()
{
    CAutomobile::ResetSuspension();

    m_aSupportRatios[0] = BILLS_EXTENSION_LIMIT;
    m_aSupportRatios[1] = BILLS_EXTENSION_LIMIT;

    if (m_pTowingVehicle && m_fSupportExtension > -1000.0f)
    {
        m_fSupportExtension = 0.0f;
    }
    else
    {
        m_fSupportExtension = 1.0f;
    }
}

bool CTrailer::GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    vecResult = pModelInfo->GetPosnOnVehicle(VEHICLE_HOOKUP_POSN);

    if (pVeh && pVeh->GetModelIndex() == MODEL_TOWTRUCK)
    {
        return false;
    }

    if (vecResult.x != 0.0f || vecResult.y != 0.0f || vecResult.z != 0.0f)
    {
        vecResult = GetMatrix() * vecResult;

        return true;
    }

    if (bGenericPosOk)
    {
        vecResult.x = 0.0f;
        vecResult.y = pModelInfo->GetColModel().GetBoundBoxMax().y + 1.0f;
        vecResult.z = 0.5f - m_fHeightAboveRoad;

        vecResult = GetMatrix() * vecResult;

        return true;
    }

    return false;
}

static TweakFloat TRAILER_TOWBAR_OFFSET_Y = -0.05f;

bool CTrailer::GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    if (bGenericPosOk || GetModelIndex() == MODEL_BAGBOXA || GetModelIndex() == MODEL_BAGBOXB)
    {
        vecResult.x = 0.0f;
        vecResult.y =
            CModelInfo::GetModelInfo(GetModelIndex())->GetColModel().GetBoundBoxMin().y - TRAILER_TOWBAR_OFFSET_Y;
        vecResult.z = 0.5f - m_fHeightAboveRoad;

        vecResult = GetMatrix() * vecResult;

        return true;
    }

    return false;
}

bool CTrailer::SetTowLink(CVehicle *pTractor, bool bWarpPosition)
{
    if (!pTractor)
    {
        return false;
    }

    if (GetStatus() != STATUS_PHYSICS && GetStatus() != STATUS_ABANDONED && GetStatus() != STATUS_TRAILER)
    {
        return false;
    }

    SetStatus(STATUS_TRAILER);

    m_pTowingVehicle = pTractor;
    REGREF(m_pTowingVehicle, (CEntity **)&m_pTowingVehicle);

    pTractor->m_pVehicleBeingTowed = this;
    RegisterReference((CEntity **)&pTractor->m_pVehicleBeingTowed);

    RemoveFromMovingList();
    pTractor->RemoveFromMovingList();

    AddToMovingList();
    pTractor->AddToMovingList();

    if (bWarpPosition)
    {
        if (m_fSupportExtension > -1000.0f)
        {
            m_fSupportExtension = 0.0f;
        }

        SetHeading(pTractor->GetHeading());

        CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

        if (!GetTowHitchPos(vecTowHitchPos, true, this))
        {
            return false;
        }

        if (!pTractor->GetTowBarPos(vecTowBarPos, true, this))
        {
            return false;
        }

        vecTowHitchPos -= GetPosition();

        SetPosition(vecTowBarPos - vecTowHitchPos);

        SetMoveSpeed(pTractor->GetMoveSpeed());

        PlaceOnRoadProperly();
    }
    else
    {
        pTractor->UpdateTractorLink(true, false);
    }

    pTractor->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAILER_ATTACH, 0.0f);

    return true;
}

bool CTrailer::BreakTowLink()
{
    if (m_pTowingVehicle)
    {
        m_pTowingVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAILER_DETACH, 0.0f);

        if (m_pTowingVehicle)
        {
            if (m_pTowingVehicle->m_pVehicleBeingTowed)
            {
                m_pTowingVehicle->m_pVehicleBeingTowed->CleanUpOldReference(
                    (CEntity **)&m_pTowingVehicle->m_pVehicleBeingTowed);
                m_pTowingVehicle->m_pVehicleBeingTowed = NULL;
            }

            m_pTowingVehicle->CleanUpOldReference((CEntity **)&m_pTowingVehicle);
            m_pTowingVehicle = NULL;
        }
    }

    if (GetStatus() == STATUS_TRAILER || GetStatus() == STATUS_SIMPLE_TRAILER)
    {
        SetStatus(STATUS_ABANDONED);

        return true;
    }

    return false;
}

float RELINK_TRAILER_DIFF_LIMIT_XY = 0.48f;
float RELINK_TRAILER_DIFF_LIMIT_Z = 1.0f;

void CTrailer::ScanForTowLink()
{
    if (m_pTowingVehicle)
    {
        return;
    }

    if (CVehicleRecording::IsPlaybackGoingOnForCar(this))
    {
        return;
    }

    if (GetModelIndex() == MODEL_FARMTR1)
    {
        return;
    }

    CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

    if (!GetTowHitchPos(vecTowHitchPos, false, this))
        return;

    CEntity *ppResults[16];
    CEntity *pFoundEntity;
    int16 nNum, i;

    CWorld::FindObjectsInRange(vecTowHitchPos, 10.0f, true, &nNum, 16, ppResults, false, true, false, false, false);

    CVehicle *pVehicle;
    CVector vecDiff;
    for (i = 0; i < nNum; i++)
    {
        pVehicle = (CVehicle *)ppResults[i];

        if (pVehicle != this && pVehicle->GetTowBarPos(vecTowBarPos, false, this))
        {
            CVector vecDiff = vecTowHitchPos - vecTowBarPos;

            if (vecDiff.Magnitude2D() < RELINK_TRAILER_DIFF_LIMIT_XY &&
                CMaths::Abs(vecDiff.z) < RELINK_TRAILER_DIFF_LIMIT_Z)
            {
                SetTowLink(pVehicle, false);

                return;
            }
        }
    }
}

int32 CTrailer::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    if (m_fSupportExtension == -1000.0f)
    {
        return CAutomobile::ProcessEntityCollision(pEntity, aColPoints);
    }

    if (GetStatus() != STATUS_SIMPLE)
    {
        m_nVehicleFlags.bVehicleColProcessed = true;
    }

    // Both DWARFs put the locals in a lexical block (from line 699), and nNoOfCollisions' location lists start at 0
    {
        CColModel &colModel = GetColModel();
        CCollisionData *pColData = colModel.GetCollisionData();

        int32 nNoOfCollisions = 0;
        int32 nNoOfWheelCollisions;

        float aWheelRatios[6] = {m_aWheelRatios[0], m_aWheelRatios[1],   m_aWheelRatios[2],
                                 m_aWheelRatios[3], m_aSupportRatios[0], m_aSupportRatios[1]};

        CColPoint aWheelColPoints[6];

        if (m_nPhysicalFlags.bSkipLineCol || m_nPhysicalFlags.bHalfSpeedCollision || pEntity->GetIsTypePed() ||
            pEntity->GetIsTypeVehicle())
        {
            pColData->m_nNoOfLines = 0;
        }

        int32 nNoOfTris = -1;
        int32 nOtherNoOfTris = -1;

        if (m_pTowingVehicle == pEntity || m_pVehicleBeingTowed == pEntity)
        {
            nNoOfTris = pColData->m_nNoOfTriangles;
            pColData->m_nNoOfTriangles = 0;

            nOtherNoOfTris = pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles;
            pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles = 0;
        }

        nNoOfCollisions =
            CCollision::ProcessColModels(GetMatrix(), colModel, pEntity->GetMatrix(), pEntity->GetColModel(),
                                         aColPoints, aWheelColPoints, aWheelRatios, false);

        if (nNoOfTris >= 0)
        {
            pColData->m_nNoOfTriangles = nNoOfTris;
        }

        if (nOtherNoOfTris >= 0)
        {
            pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles = nOtherNoOfTris;
        }

        nNoOfWheelCollisions = 0;

        // The original's line table has the 6 on the line after the test (744, 745)
        if (pColData->m_nNoOfLines == 0)
        {
            pColData->m_nNoOfLines = 6;
        }
        else
        {
            for (int32 i = 0; i < 4; i++)
            {
                if (aWheelRatios[i] < BILLS_EXTENSION_LIMIT && aWheelRatios[i] < m_aWheelRatios[i])
                {
                    nNoOfWheelCollisions++;

                    m_aWheelRatios[i] = aWheelRatios[i];
                    m_aWheelColPoints[i] = aWheelColPoints[i];
                    m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                    if (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject())
                    {
                        m_aGroundPhysicalPtrs[i] = (CPhysical *)pEntity;
                        REGREF(pEntity, (CEntity **)&m_aGroundPhysicalPtrs[i]);

                        m_aGroundOffsets[i] = m_aWheelColPoints[i].GetPosition() - pEntity->GetPosition();
                    }

                    m_LastMaterialToHaveBeenStandingOn = m_aWheelColPoints[i].GetSurfaceTypeB();

                    if (pEntity->GetIsTypeBuilding())
                    {
                        pEntityWeAreOnForVisibilityCheck = pEntity;
                        m_nFlags.bTunnel = pEntity->m_nFlags.bTunnel;
                        m_nFlags.bTunnelTransition = pEntity->m_nFlags.bTunnelTransition;
                    }
                }
            }

            // The DWARF's i starts at 0 (the support lines are 4 and 5)
            for (int i = 0; i < 2; i++)
            {
                if (aWheelRatios[i + 4] < BILLS_EXTENSION_LIMIT && aWheelRatios[i + 4] < m_aSupportRatios[i])
                {
                    nNoOfWheelCollisions++;

                    m_aSupportRatios[i] = aWheelRatios[i + 4];
                    m_aSupportColPoints[i] = aWheelColPoints[i + 4];
                }
            }
        }

        if (nNoOfCollisions > 0 || nNoOfWheelCollisions > 0)
        {
            AddCollisionRecord(pEntity);

            if (!pEntity->GetIsTypeBuilding())
            {
                ((CPhysical *)pEntity)->AddCollisionRecord(this);
            }

            if (nNoOfCollisions > 0)
            {
                if (pEntity->GetIsTypeBuilding() ||
                    (pEntity->GetIsTypeObject() && ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass))
                {
                    SetHasHitWall(true);
                }
            }
        }

        return nNoOfCollisions;
    }
}
