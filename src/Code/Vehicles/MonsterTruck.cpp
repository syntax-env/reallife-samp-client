#include "MonsterTruck.h"
#include "handlingMgr.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Core/SurfaceTable.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../RwStuff/MemoryMgr.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Core/ModelIds.h"

float CMonsterTruck::DUMPER_COL_ANGLEMULT = 0.0002f;
float fWheelExtensionRate = 0.1f;

CMonsterTruck::CMonsterTruck(int MI, UInt8 CreatedBy)
    : CAutomobile(MI, CreatedBy, false)
{
    for (int32 i = 0; i < 4; i++)
    {
        m_aBigTyreCompression[i] = 1.0f;
    }

    SetupSuspensionLines();

    m_vehicleType = VEHICLE_TYPE_MONSTERTRUCK;
    m_nAutomobileFlags.bIsMonsterTruck = true;
}

CMonsterTruck::~CMonsterTruck()
{
}

void CMonsterTruck::SetupSuspensionLines()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = pModelInfo->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();
    int16 i;

    m_fWheelRadius = pModelInfo->m_wheelScale * 0.5f;

    if (pColData->m_pDiskArray == NULL)
    {
        pColData->m_useDisksNotLines = true;
        pColData->m_nNoOfDisks = 4;
        pColData->m_pDiskArray = (CColDisk *)CMemoryMgr::Malloc(4 * sizeof(CColDisk));
    }
    else if (!pColData->m_useDisksNotLines)
    {
        CMemoryMgr::Free(pColData->m_pDiskArray);

        pColData->m_useDisksNotLines = true;
        pColData->m_nNoOfDisks = 4;
        pColData->m_pDiskArray = (CColDisk *)CMemoryMgr::Malloc(4 * sizeof(CColDisk));
    }

    CVector vecDiskDepth(0.0f, 0.0f, 0.0f);

    for (i = 0; i < 4; i++)
    {
        CVector posn;

        pModelInfo->GetWheelPosn(i, posn, false);

        if (i < 2)
            vecDiskDepth.x = -1.0f;
        else
            vecDiskDepth.x = 1.0f;

        pColData->m_pDiskArray[i].Set(m_fWheelRadius, posn, vecDiskDepth, m_fWheelRadius * 0.6f, SURFACE_TYPE_WHEELBASE,
                                      COLPOINT_PIECETYPE_FRONTLEFTWHEEL, 255);

        // the wheels are in the order front left, rear left, front right, rear right
        switch (i)
        {
        case 1:
            pColData->m_pDiskArray[i].m_data.m_nPieceType = COLPOINT_PIECETYPE_REARLEFTWHEEL;
            break;
        case 2:
            pColData->m_pDiskArray[i].m_data.m_nPieceType = COLPOINT_PIECETYPE_FRONTRIGHTWHEEL;
            break;
        case 3:
            pColData->m_pDiskArray[i].m_data.m_nPieceType = COLPOINT_PIECETYPE_REARRIGHTWHEEL;
            break;
        }

        m_fSuspensionLength[i] = posn.z + pHandling->fSuspensionUpperLimit;
        m_fLineLength[i] = posn.z + pHandling->fSuspensionLowerLimit;
    }

    float fStart = m_fSuspensionLength[0];
    float fLength = fStart - m_fLineLength[0];

    m_fHeightAboveRoad = fLength * (1.0f / (pHandling->fSuspensionForce * -4.0f) + 1.0f);
    m_fHeightAboveRoad = m_fWheelRadius + (m_fHeightAboveRoad - fStart);

    m_fRearHeightAboveRoad = m_fHeightAboveRoad;

    for (i = 0; i < 4; i++)
    {
        m_aWheelSuspensionHeights[i] = pModelInfo->m_wheelScale * 0.5f - m_fHeightAboveRoad;
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
    }

    if (m_fHeightAboveRoad - m_fWheelRadius < colModel.GetBoundBox().m_vecMin.z)
        colModel.GetBoundBox().m_vecMin.z = m_fHeightAboveRoad - m_fWheelRadius;

    float fMaxDist = MAX(colModel.GetBoundBox().m_vecMin.Magnitude(), colModel.GetBoundBox().m_vecMax.Magnitude());
    if (colModel.GetBoundSphere().m_fRadius < fMaxDist)
        colModel.GetBoundSphere().m_fRadius = fMaxDist;
}

void CMonsterTruck::ResetSuspension()
{
    CAutomobile::ResetSuspension();

    for (int32 i = 0; i < 4; i++)
    {
        m_aWheelSuspensionHeights[i] = m_fLineLength[i];
        m_aBigTyreCompression[i] = 1.0f;
    }
}

void CMonsterTruck::ProcessControl()
{
    int32 i;

    for (i = 0; i < 4; i++)
    {
        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
        {
            m_aWheelRatios[i] = m_fSuspensionLength[i] - m_aWheelSuspensionHeights[i];
            m_aWheelRatios[i] /= m_fSuspensionLength[i] - m_fLineLength[i];

            static bool MONSTER_TRUCK_CAP_RATIOS = true;
            if (MONSTER_TRUCK_CAP_RATIOS && m_aWheelRatios[i] < 0.0f)
                m_aWheelRatios[i] = 0.0f;
        }
        else
        {
            m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        }
    }

    CAutomobile::ProcessControl();

    if (GetWasPostponed())
        return;

    if (m_vecMoveSpeed.x != 0.0f || m_vecMoveSpeed.y != 0.0f || m_vecMoveSpeed.z != 0.0f || m_vecTurnSpeed.x != 0.0f ||
        m_vecTurnSpeed.y != 0.0f || m_vecTurnSpeed.z != 0.0f)
    {
        ExtendSuspension();
    }
}

void CMonsterTruck::ProcessControlCollisionCheck(bool bDoMovement)
{
    ExtendSuspension();

    CAutomobile::ProcessControlCollisionCheck(bDoMovement);

    for (int i = 0; i < 4; i++)
    {
        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
        {
            m_aWheelRatios[i] = m_fSuspensionLength[i] - m_aWheelSuspensionHeights[i];
            m_aWheelRatios[i] /= m_fSuspensionLength[i] - m_fLineLength[i];
        }
        else
        {
            m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        }
    }
}

void CMonsterTruck::ExtendSuspension()
{
    for (int i = 0; i < 4; i++)
    {
        m_aWheelSuspensionHeights[i] -= fWheelExtensionRate * m_fWheelRadius * CTimer::GetTimeStep();

        if (m_aWheelSuspensionHeights[i] < m_fLineLength[i])
            m_aWheelSuspensionHeights[i] = m_fLineLength[i];
        else if (m_aWheelSuspensionHeights[i] > m_fSuspensionLength[i])
            m_aWheelSuspensionHeights[i] = m_fSuspensionLength[i];

        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
    }
}

void CMonsterTruck::ProcessSuspension()
{
    int32 i;
    float aWheelSpringForces[4];
    CVector aWheelSpeeds[4];
    CVector aWheelDirections[4];
    CVector aWheelOffsets[4];
    float fForwardSpeed;

    for (i = 0; i < 4; i++)
    {
        aWheelDirections[i] = -1.0f * GetMatrix().GetUp();

        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
        else
            aWheelOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
    }

    for (i = 0; i < 4; i++)
    {
        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
        {
            float fSusBias = pHandling->fSuspensionBias;

            // the rear wheels (1 and 3) take the rest of the bias
            if (i == 1 || i == 3)
                fSusBias = 1.0f - fSusBias;

            ApplySpringCollisionAlt(pHandling->fSuspensionForce, aWheelDirections[i], aWheelOffsets[i],
                                    m_aWheelRatios[i], fSusBias, m_aWheelColPoints[i].GetNormal(),
                                    aWheelSpringForces[i]);
        }
    }

    for (i = 0; i < 4; i++)
    {
        aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);

        if (m_aGroundPhysicalPtrs[i])
        {
            aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
        }

        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[i].GetNormal().z > 0.35f)
        {
            aWheelDirections[i] = -m_aWheelColPoints[i].GetNormal();
        }
    }

    for (i = 0; i < 4; i++)
    {
        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
        {
            ApplySpringDampening(pHandling->fSuspensionDamping, aWheelSpringForces[i], aWheelDirections[i],
                                 aWheelOffsets[i], aWheelSpeeds[i]);
        }
    }

    for (i = 0; i < 4; i++)
    {
        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && m_aGroundPhysicalPtrs[i] &&
            m_aGroundPhysicalPtrs[i]->GetIsTypeVehicle())
        {
            static float MONSTER_TRUCK_WHEEL_DAMAGE_MULT = 0.05f;
            static float MONSTER_TRUCK_WHEEL_FORCE_MULT = -0.05f;

            if (m_aWheelRatios[i] < 0.5f)
            {
                float fDamage = (1.0f - m_aWheelRatios[i]) * MONSTER_TRUCK_WHEEL_DAMAGE_MULT * m_fMass;
                ((CVehicle *)m_aGroundPhysicalPtrs[i])
                    ->VehicleDamage(fDamage, m_aWheelColPoints[i].GetPieceTypeB(), this,
                                    &m_aWheelColPoints[i].GetPosition(), &m_aWheelColPoints[i].GetNormal(),
                                    WEAPONTYPE_RAMMEDBYCAR);
            }

            if (m_aWheelColPoints[i].GetNormal().z > 0.5f)
            {
                CVector vecForce = m_aWheelColPoints[i].GetNormal();
                vecForce.x *= 0.25f;
                vecForce.y *= 0.25f;

                m_aGroundPhysicalPtrs[i]->ApplyForce(
                    vecForce * MONSTER_TRUCK_WHEEL_FORCE_MULT * (1.0f - m_aWheelRatios[i]) *
                        m_aGroundPhysicalPtrs[i]->m_fMass,
                    m_aWheelColPoints[i].GetPosition() - m_aGroundPhysicalPtrs[i]->GetPosition(), true);
            }
        }

        m_aGroundPhysicalPtrs[i] = NULL;
    }
}

void CMonsterTruck::PreRender()
{
    for (int i = 0; i < 4; i++)
    {
        if (m_aWheelSuspensionHeights[i] > m_fSuspensionLength[i])
            m_aWheelSuspensionHeights[i] = m_fSuspensionLength[i];
    }

    CAutomobile::PreRender();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    CMatrix matrix;
    CVector wheelPosn, posn;

    pModelInfo->GetWheelPosn(0, posn, false);
    SetTransmissionRotation(m_aCarNodes[TRUCK_TRANSMISSION_F], m_aWheelSuspensionHeights[0],
                            m_aWheelSuspensionHeights[2], posn, true);

    pModelInfo->GetWheelPosn(1, posn, false);
    SetTransmissionRotation(m_aCarNodes[TRUCK_TRANSMISSION_R], m_aWheelSuspensionHeights[1],
                            m_aWheelSuspensionHeights[3], posn, false);

    if (GetModelIndex() == MODEL_DUMPER && m_aCarNodes[TRUCK_MISC_A])
    {
        SetComponentRotation(m_aCarNodes[TRUCK_MISC_A], ROT_AXIS_X, DUMPER_COL_ANGLEMULT * m_nSuspensionHydraulics,
                             true);
    }
}

int32 CMonsterTruck::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    if (GetStatus() != STATUS_SIMPLE)
    {
        m_nVehicleFlags.bVehicleColProcessed = true;
    }

    {
        int32 i;
        CColModel &colModel = GetColModel();
        CCollisionData *pColData = colModel.GetCollisionData();
        int32 nNoOfCollisions = 0;
        int32 nNoOfWheelCollisions;
        float aTempWheelRatios[4];

        for (i = 0; i < 4; i++)
            aTempWheelRatios[i] = m_aWheelSuspensionHeights[i];

        if (m_nPhysicalFlags.bSkipLineCol || m_nPhysicalFlags.bHalfSpeedCollision || pEntity->GetIsTypePed())
        {
            pColData->m_nNoOfDisks = 0;
        }

        nNoOfCollisions =
            CCollision::ProcessColModels(GetMatrix(), colModel, pEntity->GetMatrix(), pEntity->GetColModel(),
                                         aColPoints, m_aWheelColPoints, aTempWheelRatios, false);

        nNoOfWheelCollisions = 0;

        if (pColData->m_nNoOfDisks == 0)
        {
            pColData->m_nNoOfDisks = 4;
        }
        else
        {
            for (i = 0; i < 4; i++)
            {
                if (aTempWheelRatios[i] > m_aWheelSuspensionHeights[i] && (GetUsesCollision() || nNoOfCollisions == 0))
                {
                    nNoOfWheelCollisions++;

                    m_aWheelRatios[i] = 0.0f;
                    m_aWheelSuspensionHeights[i] = aTempWheelRatios[i];
                    m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                    if (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject())
                    {
                        m_aGroundPhysicalPtrs[i] = (CPhysical *)pEntity;
                        REGREF(pEntity, (CEntity **)&m_aGroundPhysicalPtrs[i]);

                        m_aGroundOffsets[i] = m_aWheelColPoints[i].GetPosition() - pEntity->GetPosition();

                        if (pEntity->GetIsTypeVehicle())
                            m_storedCollisionLighting[i] = ((CVehicle *)pEntity)->m_storedCollisionLighting[i];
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
