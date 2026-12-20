// Absolute values are CMaths::Abs and model infos are looked up with m_nModelIndex where
// the DWARF says so (no change in code). Conditions follow the line table's columns (a compare's constant sits at its
// operator's column, the last leaf at the condition's start; game code is tab-indented): several `&&` orders that
// compile swapped came from them. Constants the original folds from float expressions are written as such (their
// bits are one ulp off the plain literal): 0.2f * 0.2f, 0.1f * 0.1f, 0.003f * 0.3f and 0.02f / 5.0f; which factors
// the original used is unconfirmed (columns: line 2512's has 10 characters).
// SetupSuspensionLines: the switch's cases read the wheel scale through GetWheelScale (the arm64 build's DWARF keeps
// one of its inlined copies, bFrontWheel = false, in the merged case block); with the members read directly, all four
// cases sink into one block at once. pFrame = NULL before the switch (no default) gives pFrame's r0 location in the
// default edge, and the pFrame assignments in the later blocks give its r0/r10 locations there.
#include "Bike.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Control/cheat.h"
#include "../Core/Entity.h"
#include "../Core/Physical.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/General.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../Peds/Ped.h"
#include "../Animation/AnimManager.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColBox.h"
#include "../RwStuff/MemoryMgr.h"
#include "../Maths/Maths.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Core/Camera.h"
#include "../Weapons/explosion.h"
#include "../Control/darkel.h"
#include "../Core/SurfaceTable.h"
#include "../Control/carctrl.h"
#include "../Event/Events.h"
#include "../Peds/PedIntelligence.h"
#include "../Renderer/weather.h"
#include "../Core/player.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/zonecull.h"
#include "../Maths/Vector2D.h"
#include "../Task/Task.h"
#include "../Collision/Collision.h"
#include "../Control/carai.h"
#include "../Core/Stats.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/Shadows.h"
#include "../Core/TimeCycle.h"
#include "../Maths/Quaternion.h"
#include "../Core/Pad.h"
#include "../Control/gamelogic.h"
#include "../Control/record.h"
#include "Floater.h"
#include "../ModelInfo/PedModelInfo.h"
#include "Automobile.h"
#include "../Peds/PedIK.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../../RWMBR/SDK/include/mbr/rtquat.h"
#include "../RwStuff/handy.h"
#include "../Effects/fxManager.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../Renderer/specialfx.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../Core/ModelIds.h"

// Name ours, not the original's (unconfirmed): a wheel line's start z before the suspension lines are first set up
#define BIKE_LINE_UNSET_Z 99999.99f

// the original's tweak constants (the DWARF's, Bike.cpp:104-115)
static const float BRAKE_TO_REVERSE_DURATION = 20.0f;
static TweakFloat BURST_GRIP_MULTIPLIER = 0.4f;
static TweakFloat BIKE_LEAN_TO_PITCH_SCALE = -0.05f;
static TweakFloat BIKE_TUCK_TIME_START = 0.06f;
static TweakFloat BIKE_TUCK_TIME_END = 0.14f;

RwObject *GetBikeAtomicObjectCB(RwObject *pObject, void *data)
{
    if (RpAtomicGetFlags((RpAtomic *)pObject) & rpATOMICRENDER)
        *(RpAtomic **)data = (RpAtomic *)pObject;

    return pObject;
}

CBike::CBike(int nModelIndex, UInt8 CreatedBy)
    : CVehicle(CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);
    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BIKE)
    {
        RideAnimData.m_animGroup = CAnimManager::GetAnimationBlock(pModelInfo->GetAnimFileIndex())->m_firstAssocGroup;

        if (RideAnimData.m_animGroup < ANIM_BIKE_PED || RideAnimData.m_animGroup > ANIM_BIKEW_PED)
            RideAnimData.m_animGroup = ANIM_BIKE_PED;
    }

    m_baseVehicleType = m_vehicleType = VEHICLE_TYPE_BIKE;
    m_BlowUpTimer = 0.0f;
    nBrakesOn = 0;

    m_nBikeFlags.bShouldNotChangeColour = false;
    m_nBikeFlags.bPanelsAreThougher = false;
    m_nBikeFlags.bWaterTight = false;
    m_nBikeFlags.bGettingPickedUp = false;
    m_nBikeFlags.bOnSideStand = false;
    m_nBikeFlags.bPlayerBoost = false;
    m_nBikeFlags.bEngineOnFire = false;
    m_nBikeFlags.bWheelieForCamera = false;

    SetModelIndex(nModelIndex);
    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    pBikeHandling = mod_HandlingManager.GetBikePointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    pFlyingHandling = mod_HandlingManager.GetFlyingPointer(nHandlingIndex);

    fBrakeCount = BRAKE_TO_REVERSE_DURATION;
    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);
    m_fSwingArmLength = 0.0f;
    m_fForkYOffset = 0.0f;
    m_fForkZOffset = 0.0f;
    m_fSteerAngleTan = CMaths::Tan(pModelInfo->GetSteerAngle() * PI / 180.0f);

    m_nFixLeftHand = 0;
    m_nFixRightHand = 0;

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass;
    m_vecCOM = pHandling->CentreOfMass;

    m_vecCOM.z = 0.1f;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff * 0.5f / GAME_AIR_RESISTANCE_MASS;
    else
        m_fAirResistance = pHandling->fDragCoeff;
    m_fElasticity = 0.05f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    m_fSteerAngle = 0.0f;
    m_fGasPedal = 0.0f;
    m_fBrakePedal = 0.0f;

    pEntityThatSetUsOnFire = NULL;
    pBombOwner = NULL;

    m_fGasPedalAudioRevs = 0.0f;

    m_fTyreTemp = 1.0f;
    m_fBrakingSlide = 0.0f;
    fPrevSpeed = 0.0f;

    for (int32 i = 0; i < 2; i++)
    {
        aWheelSkidmarkType[i] = SKIDMARKTYPE_DEFAULT;
        bWheelBloody[i] = false;
        m_aWheelState[i] = WS_ROLLING;
        bMoreSkidMarks[i] = false;
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelAngularVelocity[i] = 0.0f;
        m_nWheelStatus[i] = DT_WHEEL_INTACT;
    }

    for (int32 i = 0; i < 4; i++)
    {
        m_aGroundPhysicalPtrs[i] = NULL;
        m_aGroundOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        m_aRatioHistory[i] = BILLS_EXTENSION_LIMIT;
        m_aWheelCounts[i] = 0.0f;
    }

    nNoOfContactWheels = 0;
    m_nDriveWheelsOnGround = 0;
    m_nDriveWheelsOnGroundLastFrame = 0;
    m_fHeightAboveRoad = 0.0f;
    m_fExtraTractionMult = 1.0f;

    CColModel &colModel = pModelInfo->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData->m_pLineArray == NULL)
    {
        pColData->m_nNoOfLines = 4;
        pColData->m_pLineArray = (CColLine *)CMemoryMgr::Malloc(4 * sizeof(CColLine));
        pColData->m_pLineArray[1].m_vecStart.z = BIKE_LINE_UNSET_Z;
    }

    pColData->m_pLineArray[0].m_vecStart.z = BIKE_LINE_UNSET_Z;

    SetupSuspensionLines();

    AutoPilot.Mission = CAutoPilot::MISSION_NONE;
    AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
    AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
    AutoPilot.AvoidLevelTransitions = false;
    SetStatus(STATUS_SIMPLE);

    m_nNumPassengers = 0;

    m_nVehicleFlags.bIsVan = false;
    m_nVehicleFlags.bIsBus = false;
    m_nVehicleFlags.bIsBig = false;
    m_nVehicleFlags.bLowVehicle = false;
    m_bLeanMatrix = false;
    m_LeanMatrix = GetMatrix();
    m_vecOldSpeedForPlayback = CVector(0.0f, 0.0f, 0.0f);

    m_VehicleAudioEntity.Initialise(this);
}

CBike::~CBike()
{
    m_VehicleAudioEntity.Terminate();
}

void CBike::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);
    SetupModelNodes();
}

void CBike::SetupModelNodes()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    for (int32 i = 0; i < MAX_BIKE_NODES; i++)
        m_aBikeNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((RpClump *)m_pRwObject, m_aBikeNodes);
}

void CBike::SetupSuspensionLines()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = pModelInfo->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();
    int16 i;

    float fYOffset = 0.0f;
    CVector posn;
    RwFrame *pFrame;
    RwFrame *pParentFrame;
    RwMatrix tempNodeMatrx;

    bool bFirstTime = (pColData->m_pLineArray[1].m_vecStart.z == BIKE_LINE_UNSET_Z);

    bool bResetSuspension = (pColData->m_pLineArray[0].m_vecStart.z != BIKE_LINE_UNSET_Z);

    for (i = 0; i < 4; i++)
    {
        if (bResetSuspension)
        {
            posn = pColData->m_pLineArray[i].m_vecStart;
            posn.z = m_aWheelOrigHeights[i > 1 ? 1 : 0];
        }
        else
        {
            pFrame = NULL;
            switch (i)
            {
            case 0:
                pFrame = m_aBikeNodes[BIKE_WHEEL_F];
                fYOffset = 0.25f * pModelInfo->GetWheelScale(true);
                break;
            case 1:
                pFrame = m_aBikeNodes[BIKE_WHEEL_F];
                fYOffset = -0.25f * pModelInfo->GetWheelScale(true);
                break;
            case 2:
                pFrame = m_aBikeNodes[BIKE_WHEEL_R];
                fYOffset = 0.25f * pModelInfo->GetWheelScale(false);
                break;
            case 3:
                pFrame = m_aBikeNodes[BIKE_WHEEL_R];
                fYOffset = -0.25f * pModelInfo->GetWheelScale(false);
                break;
            }

            pParentFrame = RpClumpGetFrame((RpClump *)m_pRwObject);
            tempNodeMatrx = *RwFrameGetMatrix(pFrame);
            pFrame = RwFrameGetParent(pFrame);
            while (pFrame)
            {
                RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);

                pFrame = RwFrameGetParent(pFrame);
                if (pFrame == pParentFrame)
                    pFrame = NULL;
            }
            posn = *RwMatrixGetPos(&tempNodeMatrx);

            if (i == 0)
                m_aWheelOrigHeights[0] = posn.z;
            else if (i == 2)
            {
                m_aWheelOrigHeights[1] = posn.z;

                if ((pFrame = m_aBikeNodes[BIKE_SWINGARM]))
                {
                    tempNodeMatrx = *RwFrameGetMatrix(pFrame);
                    pFrame = RwFrameGetParent(pFrame);
                    while (pFrame)
                    {
                        RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);

                        pFrame = RwFrameGetParent(pFrame);
                        if (pFrame == pParentFrame)
                            pFrame = NULL;
                    }

                    m_fSwingArmLength =
                        CMaths::Sqrt((posn.y - tempNodeMatrx.pos.y) * (posn.y - tempNodeMatrx.pos.y) +
                                     (posn.z - tempNodeMatrx.pos.z) * (posn.z - RwMatrixGetPos(&tempNodeMatrx)->z));
                }
                else
                    m_fSwingArmLength = 0.0f;
            }

            posn.y += fYOffset;
        }

        posn.z += pHandling->fSuspensionUpperLimit;
        pColData->m_pLineArray[i].m_vecStart = posn;
        posn.z += pHandling->fSuspensionLowerLimit - pHandling->fSuspensionUpperLimit -
                  pModelInfo->GetWheelScale(i == 0 || i == 1) * 0.5f;
        pColData->m_pLineArray[i].m_vecEnd = posn;

        m_fSuspensionLength[i] = pHandling->fSuspensionUpperLimit - pHandling->fSuspensionLowerLimit;
        m_fLineLength[i] = pColData->m_pLineArray[i].m_vecStart.z - pColData->m_pLineArray[i].m_vecEnd.z;
    }

    if (!bResetSuspension)
    {
        pFrame = m_aBikeNodes[BIKE_FORKS];
        pParentFrame = pFrame;
        tempNodeMatrx = *RwFrameGetMatrix(pFrame);
        pFrame = RwFrameGetParent(pFrame);
        while (pFrame)
        {
            RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);

            pFrame = RwFrameGetParent(pFrame);
            if (pFrame == pParentFrame)
                pFrame = NULL;
        }

        m_fForkYOffset = tempNodeMatrx.pos.y;
        m_fForkZOffset = RwMatrixGetPos(&tempNodeMatrx)->z;
    }

    float fStart = pColData->m_pLineArray[0].m_vecStart.z;
    float fLength = m_fSuspensionLength[0];
    fLength *= 1.0f / (pHandling->fSuspensionForce * -4.0f) + 1.0f;
    m_fHeightAboveRoad = pModelInfo->GetWheelScale(true) * 0.5f + (fLength - fStart);

    for (i = 0; i < 2; i++)
        m_aWheelSuspensionHeights[i] = pModelInfo->GetWheelScale(i == 0) * 0.5f - m_fHeightAboveRoad;

    if (pColData->m_pLineArray[0].m_vecEnd.z < colModel.GetBoundBox().m_vecMin.z)
        colModel.GetBoundBox().m_vecMin.z = pColData->m_pLineArray[0].m_vecEnd.z;

    fLength = (colModel.GetBoundBox().m_vecMin.Magnitude() > colModel.GetBoundBox().m_vecMax.Magnitude()
                   ? colModel.GetBoundBox().m_vecMin
                   : colModel.GetBoundBox().m_vecMax)
                  .Magnitude();
    if (colModel.GetBoundSphere().m_fRadius < fLength)
        colModel.GetBoundSphere().m_fRadius = fLength;

    if ((pHandling->mFlags & MF_FORCE_GRND_CLEARANCE) && bFirstTime)
    {
        float MIN_CLEARANCE_ON_MODEL = 0.25f;
        float fMinPos = MIN_CLEARANCE_ON_MODEL - m_fHeightAboveRoad;
        for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius < fMinPos)
            {
                if (pColData->m_pSphereArray[i].m_fRadius > 0.4f)
                    pColData->m_pSphereArray[i].m_fRadius =
                        CMaths::Max(0.4f, pColData->m_pSphereArray[i].m_vecCentre.z - fMinPos);

                pColData->m_pSphereArray[i].m_vecCentre.z = fMinPos + pColData->m_pSphereArray[i].m_fRadius;
            }
        }
    }
}

void CBike::GetComponentWorldPosition(int32 component, CVector &posn)
{
    if (m_aBikeNodes[component] == NULL)
        return;

    RwMatrix *pMatrix = RwFrameGetLTM(m_aBikeNodes[component]);
    posn = *RwMatrixGetPos(pMatrix);
}

bool CBike::IsComponentPresent(int32 component) const
{
    return m_aBikeNodes[component] != NULL;
}

void CBike::dmgDrawCarCollidingParticles(const CVector &DamagePosition, float fImpulse, eWeaponType weaponType)
{
}

// DamageKnockOffRider's thresholds and direction scales (the DWARF's, Bike.cpp:668-685)
static TweakFloat ABS_MINFALLTHRESHOLD = 10.0f;
static TweakFloat FALLTHRESHOLD = 75.0f;
static TweakFloat FALLTHRESHOLD_EASY = 20.0f;

static TweakFloat BIKE_FRONT_SCALE_MULT = 7.0f;
static TweakFloat BIKE_FRONT_MULT = 0.6f;
static TweakFloat BIKE_SIDE_MULT = 0.45f;
static TweakFloat BIKE_BOTTOM_MULT = 0.05f;
static TweakFloat BIKE_TOP_MULT = 1.5f;
static TweakFloat BIKE_TOP_UPSIDEDOWN_MULT = 5.0f;
static TweakFloat BIKE_FALL_DAMAGE_MULT = 0.05f;

static TweakFloat DIRTBIKE_FRONT_MULT = 0.65f;
static TweakFloat DIRTBIKE_BOTTOM_MULT = 0.75f;
static TweakFloat QUADBIKE_FRONT_MULT = 0.65f;
static TweakFloat QUADBIKE_BOTTOM_MULT = 0.75f;
static TweakFloat QUADBIKE_TOP_MULT = 2.0f;

bool CBike::DamageKnockOffRider(CVehicle *pVehicle, float fImpulse, uint16 nPieceType, CEntity *pDamageEntity,
                                CVector &vecDamagePos, CVector &vecDamageNormal)
{
    float fFallImpulse = fImpulse * 800.0f / pVehicle->m_fMass;

    if (pVehicle->GetStatus() == STATUS_PLAYER)
    {
        fFallImpulse *= 0.42f;
        if (pVehicle->pDriver)
            fFallImpulse *= 1.0f - pVehicle->pDriver->GetBikeRidingSkill() * 0.5f;
    }
    else if (pVehicle->pDriver)
    {
        if (pVehicle->pDriver->m_nPedFlags.CantBeKnockedOffBike != KNOCKOFFBIKE_ALWAYSNORMAL)
            fFallImpulse *= 1.0f - pVehicle->pDriver->GetBikeRidingSkill() * 0.6f;
    }

    // The columns' order (`&&` at 23 and 72, `>` at 88); it lets JumpThreading take the no-driver arcs above to the
    // return before SimplifyCFG sinks the two skill scalings into one
    if (pVehicle->pDriver && pVehicle->pDriver->GetPedState() == PED_DRIVING && fFallImpulse > ABS_MINFALLTHRESHOLD &&
        (!pVehicle->pDriver->GetPedIntelligence()->GetTaskActive() ||
         pVehicle->pDriver->GetPedIntelligence()->GetTaskActive()->GetTaskType() !=
             CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY ||
         pVehicle->pDriver->GetPedType() == PEDTYPE_COP))
    {
        float fScaledFront = BIKE_FRONT_MULT;
        float fFrontDotProd = CMaths::Abs(DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetForward()));
        if (fFrontDotProd > 0.85f)
        {
            fScaledFront = MAX(DotProduct(vecDamageNormal, CVector(0.0f, 0.0f, 1.0f)), 0.0f);
            if (fScaledFront < 0.85f)
                fScaledFront = 0.0f;
            fScaledFront = BIKE_FRONT_MULT + BIKE_FRONT_SCALE_MULT * fScaledFront * fScaledFront;
        }

        float fScaledTop = BIKE_TOP_MULT;
        // the upside-down scale goes to the front one (the top one is the name's): probably an original bug
        // (unconfirmed)
        if (pVehicle->GetMatrix().GetUp().z < 0.0f)
            fScaledFront = BIKE_TOP_UPSIDEDOWN_MULT;

        float fScaledBottom = BIKE_BOTTOM_MULT;
        if (pVehicle->GetModelIndex() == MODEL_SANCHEZ)
        {
            fScaledFront *= DIRTBIKE_FRONT_MULT;
            fScaledBottom *= DIRTBIKE_BOTTOM_MULT;
        }
        else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            fScaledTop *= QUADBIKE_TOP_MULT;
            fScaledFront *= QUADBIKE_FRONT_MULT;  // line 740, between the two others
            fScaledBottom *= QUADBIKE_BOTTOM_MULT;
        }

        if (pVehicle->pDriver && DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetForward()) > 0.0f)
            fScaledFront *= 1.0f - pVehicle->pDriver->GetBikeRidingSkill() * 0.6f;

        fFallImpulse *= fScaledFront * CMaths::Abs(DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetForward())) +
                        CMaths::Abs(DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetRight())) * BIKE_SIDE_MULT +
                        fScaledBottom * MAX(DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetUp()), 0.0f) -
                        fScaledTop * MIN(DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetUp()), 0.0f);

        if (pVehicle->pDriver->IsPlayer() && CCullZones::CamStairsForPlayer() &&
            CCullZones::FindZoneWithStairsAttributeForPlayer())
            fFallImpulse = 0.0f;

        if (fFallImpulse > FALLTHRESHOLD || (pVehicle->pDriver->m_nPedFlags.CantBeKnockedOffBike == KNOCKOFFBIKE_EASY &&
                                             fFallImpulse > FALLTHRESHOLD_EASY))
        {
            if ((pVehicle->pDriver && pVehicle->pDriver->m_nPedFlags.CantBeKnockedOffBike == KNOCKOFFBIKE_NEVER) ||
                (pVehicle->pPassengers[0] &&
                 pVehicle->pPassengers[0]->m_nPedFlags.CantBeKnockedOffBike == KNOCKOFFBIKE_NEVER))
                return false;

            CVector2D dir2d(-vecDamageNormal.x, -vecDamageNormal.y);
            int32 dirOffset = -10;

            if (pVehicle->pDriver)
            {
                dirOffset = pVehicle->pDriver->GetLocalDirection(dir2d);
                CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, vecDamageNormal, fImpulse,
                                         fFallImpulse * BIKE_FALL_DAMAGE_MULT, WEAPONTYPE_RAMMEDBYCAR, dirOffset, 0,
                                         NULL, true, false);
                pVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);
            }

            if (pVehicle->pPassengers[0])
            {
                if (dirOffset == -10)
                    dirOffset = pVehicle->pPassengers[0]->GetLocalDirection(dir2d);

                CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, vecDamageNormal, fImpulse,
                                         fFallImpulse * BIKE_FALL_DAMAGE_MULT, WEAPONTYPE_RAMMEDBYCAR, dirOffset, 0,
                                         NULL, false, false);
                pVehicle->pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);

                if (pVehicle->pDriver == FindPlayerPed(-1))
                {
                    dirOffset = pVehicle->pDriver->GetLocalDirection(dir2d);
                    CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, vecDamageNormal, fImpulse,
                                             fFallImpulse * BIKE_FALL_DAMAGE_MULT, WEAPONTYPE_RAMMEDBYCAR, dirOffset, 0,
                                             NULL, true, false);
                    pVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);
                }
            }

            return true;
        }
    }

    return false;
}

void CBike::VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                          CVector *pVecDamageNormal, eWeaponType weaponType)
{
    if (fImpulse > 0.0f || GetDamageImpulseMagnitude() < 1.0f)
        return;

    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    fImpulse = GetDamageImpulseMagnitude();

    ReduceVehicleDamage(fImpulse);

    if (m_nBikeFlags.bOnSideStand && fImpulse > 20.0f)
        m_nBikeFlags.bOnSideStand = false;

    DamageKnockOffRider(this, GetDamageImpulseMagnitude(), 0, pDamageEntity, *pVecDamagePos, m_vecDamageNormal);

    if (GetDamageEntity())
    {
        if (GetDamageEntity()->GetIsTypeVehicle())
        {
            LastDamagedWeaponType = WEAPONTYPE_RAMMEDBYCAR;
            pLastDamageEntity = GetDamageEntity();

            REGREF(pLastDamageEntity, &pLastDamageEntity);
        }
    }

    if (m_nPhysicalFlags.bNotDamagedByCollisions)
        return;

    if (GetDamageEntity() && GetDamageEntity()->GetIsTypeBuilding() &&
        DotProduct(m_vecDamageNormal, GetMatrix().GetUp()) > 0.6f)
        return;

    if (fImpulse > 25.0f && GetStatus() != STATUS_WRECKED)
    {
        if (GetIsLawEnforcer() && FindPlayerVehicle(-1, false) && GetDamageEntity() == FindPlayerVehicle(-1, false) &&
            GetStatus() != STATUS_ABANDONED &&
            m_vecMoveSpeed.Magnitude() <= FindPlayerVehicle(-1, false)->m_vecMoveSpeed.Magnitude() &&
            FindPlayerVehicle(-1, false)->m_vecMoveSpeed.Magnitude() > 0.1f)
        {
            FindPlayerPed(-1)->SetWantedLevelNoDrop(WANTED_LEVEL1);
        }

        fImpulse -= 25.0f;
        fImpulse *= pHandling->fCollisionDamageMultiplier;

        if (fImpulse > 0.0f)
        {
            if (fImpulse > 5.0f)
            {
                if (pDriver)
                {
                    CEntity *pEnt = GetDamageEntity();
                    if (pEnt)
                    {
                        if (pEnt->GetIsTypeVehicle())
                        {
                            if (!(FindPlayerVehicle(-1, false) == this &&
                                  ((CVehicle *)pEnt)->GetVehicleCreatedBy() == MISSION_VEHICLE))
                            {
                                if (((CVehicle *)pEnt)->pDriver)
                                    pDriver->Say(CONTEXT_GLOBAL_CRASH_BIKE, 0, 1.0f, false, false, false);
                            }
                        }
                    }
                }
            }

            float fOldHealth = m_nHealth;
            if (this == FindPlayerVehicle(-1, false))
            {
                m_nHealth -= m_nVehicleFlags.bTakeLessDamage ? fImpulse / 6.0f : fImpulse / 2.0f;
            }
            else
            {
                if (!m_nVehicleFlags.bTakeLessDamage)
                {
                    if (GetDamageEntity() && GetDamageEntity() == FindPlayerVehicle(-1, false))
                        m_nHealth -= fImpulse / 1.5f;
                    else
                        m_nHealth -= fImpulse * 0.25f;
                }
                else
                {
                    m_nHealth -= fImpulse / 12.0f;
                }
            }

            if (m_nHealth <= 1.0f && fOldHealth > 1.0f)
                m_nHealth = 1.0f;
        }
    }

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && !m_nBikeFlags.bEngineOnFire)
    {
        m_nBikeFlags.bEngineOnFire = true;
        m_BlowUpTimer = 0.0f;
        pEntityThatSetUsOnFire = GetDamageEntity();
        if (pEntityThatSetUsOnFire)
            REGREF(pEntityThatSetUsOnFire, &pEntityThatSetUsOnFire);
    }
}

float fFlySpeedMult = -0.6f;

CPed *CBike::KnockOffRider(eWeaponType nHitType, uint8 nLocalDirn, CPed *pPed, bool bBeingJacked)
{
    return pPed;
}

void CBike::SetRemoveAnimFlags(CPed *pPed)
{
    CAnimBlendAssociation *pAnim;

    if (pPed->GetIsTypePed())
    {
        pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPed->m_pRwObject, ABA_FLAG_USER5);
        while (pAnim)
        {
            pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            pAnim = RpAnimBlendGetNextAssociation(pAnim, ABA_FLAG_USER5);
        }
    }
}

void CBike::ReduceHornCounter()
{
    if (m_cHorn)
        m_cHorn--;
}

void CBike::ProcessBuoyancy()
{
    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;

    if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
    {
        m_nPhysicalFlags.bForceFullWaterCheck = true;
        ApplyMoveForce(BuoyancyForce);
        ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);

        CVector vecOldMoveSpeed;

        float fBuoyancyFraction = BuoyancyForce.z / (m_fMass * 0.008f * MAX(CTimer::GetTimeStep(), 0.01f));

        if (m_fBuoyancyConstant < m_fMass * 0.008f)
            fBuoyancyFraction *= m_fMass * 0.008f * 1.05f / m_fBuoyancyConstant;

        if (m_nPhysicalFlags.bExtraHeavy)
            fBuoyancyFraction *= 1.5f;

        float fPow = CMaths::Pow(CMaths::Max(0.5f, 1.0f - 0.05f * fBuoyancyFraction), CTimer::GetTimeStep());
        m_vecMoveSpeed *= fPow;
        m_vecTurnSpeed *= fPow;

        if (fBuoyancyFraction > 0.8f ||
            (fBuoyancyFraction > 0.4f &&
             (m_aWheelRatios[0] == BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] == BILLS_EXTENSION_LIMIT ||
              m_aWheelRatios[2] == BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] == BILLS_EXTENSION_LIMIT)))
        {
            m_nPhysicalFlags.bIsInWater = true;
            m_nVehicleFlags.bIsDrowning = true;

            if (m_vecMoveSpeed.z < -0.1f)
                m_vecMoveSpeed.z = -0.1f;

            if (pDriver)
            {
                pDriver->m_nPhysicalFlags.bForceFullWaterCheck = true;

                if (pDriver->IsPlayer() || !m_nBikeFlags.bWaterTight)
                {
                    if (pDriver->IsPlayer())
                        ((CPlayerPed *)pDriver)->HandlePlayerBreath(true, 1.0f);

                    if (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT ||
                        m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT)
                    {
                        if (!pDriver->IsPlayer())
                        {
                            CPedDamageResponseCalculator damageResponseCalculator(
                                this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                            CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING,
                                               PED_SPHERE_CHEST, 0, false, true);
                            if (event.AffectsPed(pDriver))
                                damageResponseCalculator.ComputeDamageResponse(pDriver, event.GetDamageResponseData(),
                                                                               true);
                            else
                                event.GetDamageResponseData().SetDamageCalculated();

                            pDriver->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                    else
                    {
                        CEventKnockOffBike event(this, m_vecMoveSpeed, m_vecDamageNormal, GetDamageImpulseMagnitude(),
                                                 0.0f, WEAPONTYPE_DROWNING, 0, 0, NULL, true, false);
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                        m_nVehicleFlags.bEngineOn = false;
                    }
                }
            }
            else
            {
                m_nVehicleFlags.bEngineOn = false;
            }

            for (int32 i = 0; i < m_nMaxPassengers; i++)
            {
                if (pPassengers[i])
                {
                    pPassengers[i]->m_nPhysicalFlags.bForceFullWaterCheck = true;

                    if (pPassengers[i]->IsPlayer())
                        ((CPlayerPed *)pPassengers[i])->HandlePlayerBreath(true, 1.0f);

                    if (pPassengers[i]->IsPlayer() || !m_nBikeFlags.bWaterTight)
                    {
                        if (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT ||
                            m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT)
                        {
                            if (!pPassengers[i]->IsPlayer())
                            {
                                CPedDamageResponseCalculator damageResponseCalculator(
                                    this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                                CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING,
                                                   PED_SPHERE_CHEST, 0, false, true);
                                if (event.AffectsPed(pPassengers[i]))
                                    damageResponseCalculator.ComputeDamageResponse(pPassengers[i],
                                                                                   event.GetDamageResponseData(), true);
                                else
                                    event.GetDamageResponseData().SetDamageCalculated();

                                pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
                            }
                        }
                        else
                        {
                            CEventKnockOffBike event(this, m_vecMoveSpeed, m_vecDamageNormal,
                                                     GetDamageImpulseMagnitude(), 0.0f, WEAPONTYPE_DROWNING, 0, 0, NULL,
                                                     false, false);
                            pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                }
            }
        }
        else
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
    }
    else
    {
        m_nPhysicalFlags.bIsInWater = false;
        m_nVehicleFlags.bIsDrowning = false;
        m_nPhysicalFlags.bForceFullWaterCheck = false;
    }
}

CVector vecTestResistance(0.9f, 0.88f, 0.88f);

// ProcessControl's tweak constants (the DWARF's, Bike.cpp:1659-1674)
static TweakFloat fDAxisX = 1.0f;
static TweakFloat fDAxisXExtra = 88.0f;
static TweakFloat fInAirXRes = 0.88f;
static TweakFloat fDAxisY = 1000.0f;

static TweakFloat fRiderStabiliseForce = -0.07f;
static TweakFloat fPickUpStabiliseForce = -0.1f;
static TweakFloat BIKE_BURNOUT_STEER_MULT = -0.0007f;

static TweakFloat fTestSkidMult1 = 0.7f;
static TweakFloat fTestSkidMult2 = 0.7f;

void CBike::ProcessControl()
{
    bool bSkipPhysics = false;
    static float fThrust;
    static tWheelState WheelState[4];
    float fDriveForce = 0.0f;
    float fFriction = 0.0f;
    CColModel *pColModel = &GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    // ProcessAI adds 2 when someone rides or steers the bike (it's balanced upright and leans into turns), and
    // DoSoftGroundResistance 4 when it's bogged down in sand under throttle (the wheels neither spin nor skid)
    uint32 nBikePCFlags = 0;
    int32 i;

    m_VehicleAudioEntity.Service();

    m_nVehicleFlags.bWarnedPeds = false;

    m_bLeanMatrix = false;
    nBrakesOn = 0;
    m_nBikeFlags.bPlayerBoost = false;
    m_nVehicleFlags.bRestingOnPhysical = false;

    ProcessCarAlarm();

    ActivateBombWhenEntered();

    UpdateClumpAlpha();

    if (pDriver && (pDriver->IsPlayer() || (pPassengers[0] && pPassengers[0]->IsPlayer())))
    {
        if (m_nTestPedCollision == 1)
            m_nTestPedCollision = 2;
        else if (m_nTestPedCollision == 0)
            m_nTestPedCollision = 1;
    }
    else
        m_nTestPedCollision = 0;

    ProcessAI(nBikePCFlags);
    if (GetStatus() == STATUS_SIMPLE)
        return;

    if (m_nBikeFlags.bOnSideStand &&
        (CMaths::Abs(GetMatrix().GetRight().z) > 0.35f || CMaths::Abs(GetMatrix().GetForward().z) > 0.5f))
        m_nBikeFlags.bOnSideStand = false;

    if ((nBikePCFlags & 2) || m_nBikeFlags.bGettingPickedUp || m_nBikeFlags.bOnSideStand)
    {
        float fBalanceSpeedMult = fDAxisX;
        CVector TurnResistance = vecTestResistance;
        CVector m_vecTurnSpeedTemp = Multiply3x3(m_vecTurnSpeed, GetMatrix());

        if (GetStatus() == STATUS_PLAYER)
        {
            if (m_aWheelRatios[0] >= BILLS_EXTENSION_LIMIT && m_aWheelRatios[1] >= BILLS_EXTENSION_LIMIT)
            {
                float fMinWheelieDampingMod = 0.05f;
                float fWheelieDampingMult = 0.2f * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_DAMPING);
                fBalanceSpeedMult = fDAxisXExtra;
                if ((m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT) &&
                    GetMatrix().GetForward().z > 0.0f)
                    TurnResistance.x -= MIN(fWheelieDampingMult * CMaths::Abs(pBikeHandling->fWheelieBalancePoint -
                                                                              GetMatrix().GetForward().z),
                                            fMinWheelieDampingMod);
                else
                    TurnResistance.x = fInAirXRes;
            }
            else if (m_aWheelCounts[2] <= 0.0f && m_aWheelCounts[3] <= 0.0f)
            {
                float fMinWheelieDampingMod =
                    0.075f * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_DAMPING);
                float fWheelieDampingMult = 0.25f * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_DAMPING);
                fBalanceSpeedMult = fDAxisXExtra;
                if (GetMatrix().GetForward().z < 0.0f)
                    TurnResistance.x *= MIN(fMinWheelieDampingMod,
                                            fWheelieDampingMult * CMaths::Abs(pBikeHandling->fStoppieBalancePoint -
                                                                              GetMatrix().GetForward().z)) +
                                        0.9f;
            }
        }

        TurnResistance.x *= 1.0f / (1.0f + fBalanceSpeedMult * m_vecTurnSpeedTemp.x * m_vecTurnSpeedTemp.x);
        TurnResistance.y *= 1.0f / (1.0f + fDAxisY * m_vecTurnSpeedTemp.y * m_vecTurnSpeedTemp.y);

        TurnResistance.x = CMaths::Pow(TurnResistance.x, CTimer::GetTimeStep());
        TurnResistance.y = CMaths::Pow(TurnResistance.y, CTimer::GetTimeStep());

        float fTempTurnForceX = m_vecTurnSpeedTemp.x * TurnResistance.x - m_vecTurnSpeedTemp.x;
        float fTempTurnForceY = m_vecTurnSpeedTemp.y * TurnResistance.y - m_vecTurnSpeedTemp.y;

        TurnResistance = -1.0f * GetMatrix().GetUp() * fTempTurnForceY * m_fTurnMass;
        CVector TurnOffset = GetMatrix().GetRight() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);

        TurnResistance = GetMatrix().GetUp() * fTempTurnForceX * m_fTurnMass;
        TurnOffset = GetMatrix().GetForward() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);

        if (GetStatus() != STATUS_PLAYER)
            m_vecCOM = pHandling->CentreOfMass;
    }
    else
    {
        m_vecCOM.x = pHandling->CentreOfMass.x;
        m_vecCOM.y = pHandling->CentreOfMass.y;
        m_vecCOM.z = pBikeHandling->fNoRiderCOMz;
    }

    if (!GetIsStuck() && (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED) &&
        !m_nBikeFlags.bGettingPickedUp)
    {
        bool bForceStatic = false;
        if (!m_nVehicleFlags.bVehicleColProcessed && m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f &&
            m_vecMoveSpeed.z == 0.0f && !(m_aRatioHistory[3] == BILLS_EXTENSION_LIMIT))
            bForceStatic = true;

        float fMoveSpeedLimit, fTurnSpeedLimit, fDistanceLimit;
        if (GetStatus() == STATUS_WRECKED)
        {
            fMoveSpeedLimit = 0.006f;
            fTurnSpeedLimit = 0.0015f;
            fDistanceLimit = 0.015f;
        }
        else
        {
            fMoveSpeedLimit = 0.003f;
            fTurnSpeedLimit = 0.003f * 0.3f;
            fDistanceLimit = 0.005f;
        }

        m_vecAverageMoveSpeed = (m_vecAverageMoveSpeed + m_vecMoveSpeed) / 2.0f;
        m_vecAverageTurnSpeed = (m_vecAverageTurnSpeed + m_vecTurnSpeed) / 2.0f;

        // the bracketed MagnitudeSqr calls give the multiplies the original's columns (#2570)
        if (((m_vecAverageMoveSpeed.MagnitudeSqr()) <= CMaths::Sqr(fMoveSpeedLimit * CTimer::GetTimeStep()) &&
             (m_vecAverageTurnSpeed.MagnitudeSqr()) <= CMaths::Sqr(fTurnSpeedLimit * CTimer::GetTimeStep()) &&
             GetDistanceTravelled() < fDistanceLimit) ||
            bForceStatic)
        {
            m_nNoOfStaticFrames++;
            if (m_nNoOfStaticFrames > 10 || bForceStatic)
            {
                if (!CCarCtrl::MapCouldMoveInThisArea(GetPosition().x, GetPosition().y))
                {
                    if (!bForceStatic || m_nNoOfStaticFrames > 10)
                        m_nNoOfStaticFrames = 10;

                    bSkipPhysics = true;

                    m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                }
            }
        }
        else
            m_nNoOfStaticFrames = 0;
    }

    for (i = 0; i < 4; i++)
    {
        if (m_aGroundPhysicalPtrs[i])
        {
            m_nVehicleFlags.bRestingOnPhysical = true;
            if (CWorld::bForceProcessControl)
            {
                if (m_aGroundPhysicalPtrs[i]->GetIsInSafePosition())
                {
                    SetWasPostponed(true);
                    return;
                }
            }
        }
    }

    if (m_nVehicleFlags.bRestingOnPhysical)
    {
        bSkipPhysics = false;
        m_nNoOfStaticFrames = 0;
    }

    VehicleDamage(0.0f, 0, NULL, NULL, NULL, WEAPONTYPE_RAMMEDBYCAR);

    bool bStabiliseToVertical = false;
    if (GetDamageImpulseMagnitude() > 0.0f &&
        CMaths::Abs(DotProduct(m_vecDamageNormal, GetMatrix().GetRight())) > 0.5f &&
        m_vecMoveSpeed.MagnitudeSqr() < 0.1f)
        bStabiliseToVertical = true;
    else if (m_nBikeFlags.bGettingPickedUp)
        bStabiliseToVertical = true;

    if (bSkipPhysics)
    {
        SkipPhysics();

        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;

        if (m_nBikeFlags.bOnSideStand && RideAnimData.m_fBarSteerAngle < 0.34906587f)
            RideAnimData.m_fBarSteerAngle += 0.017453292f * CTimer::GetTimeStep();

        if (m_nBikeFlags.bOnSideStand)
        {
            float fTimeStepCorrectedLeanReturn = CMaths::Pow(0.97f, CTimer::GetTimeStep());
            float fRightUp = MAX(-1.0f, MIN(1.0f, GetMatrix().GetRight().z));
            RideAnimData.m_fDesiredLeanAngle =
                fTimeStepCorrectedLeanReturn * RideAnimData.m_fDesiredLeanAngle -
                (1.0f - fTimeStepCorrectedLeanReturn) * (CMaths::ASin(fRightUp) + 0.2617994f);
            RideAnimData.m_fLeanAngle = RideAnimData.m_fDesiredLeanAngle;
        }
    }
    else
    {
        if (!m_nVehicleFlags.bVehicleColProcessed)
            ProcessControlCollisionCheck(true);

        if (!(nBikePCFlags & 2) && !m_nBikeFlags.bGettingPickedUp && !m_nBikeFlags.bOnSideStand)
        {
            if (GetMatrix().GetRight().z < 0.0f)
            {
                if (m_fSteerAngle > -0.43633232f)
                    m_fSteerAngle -= 0.008726646f * CTimer::GetTimeStep();
            }
            else
            {
                if (m_fSteerAngle < 0.43633232f)
                    m_fSteerAngle += 0.008726646f * CTimer::GetTimeStep();
            }
        }

        float fDragCoefficient = m_fAirResistance;
        if (GetStatus() == STATUS_PLAYER && pDriver)
        {
            CAnimBlendAssociation *pAnimFwd =
                RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_LEANF);
            if (pAnimFwd && pAnimFwd->GetBlendAmount() > 0.5f && pAnimFwd->GetCurrentTime() > BIKE_TUCK_TIME_START &&
                pAnimFwd->GetCurrentTime() < BIKE_TUCK_TIME_END)
            {
                if (CCullZones::DoExtraAirResistanceForPlayer())
                    m_fAirResistance *= 0.85f;
                else
                    m_fAirResistance *= 0.6f;

                if (GetGasPedal() > 0.5f && DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) > 0.25f)
                {
                    ApplyMoveForce(0.2f * m_fMass * 0.008f * CTimer::GetTimeStep() * GetMatrix().GetForward());
                    m_nBikeFlags.bPlayerBoost = true;
                }
            }
        }

        Bool bPreviouslyInWater = m_nPhysicalFlags.bIsInWater;

        CPhysical::ProcessControl();

        m_fAirResistance = fDragCoefficient;

        ProcessBuoyancy();

        if (!bPreviouslyInWater && m_nPhysicalFlags.bIsInWater)
        {
            if (pDriver && pDriver->IsPlayer())
                ((CPlayerPed *)pDriver)->ResetPlayerBreath();
            else
            {
                for (int32 i = 0; i < m_nMaxPassengers; i++)
                {
                    if (pPassengers[i] && pPassengers[i]->IsPlayer())
                        ((CPlayerPed *)pPassengers[i])->ResetPlayerBreath();
                }
            }
        }

        float ratio;
        for (i = 0; i < 4; i++)
        {
            ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            m_aWheelRatios[i] = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);
        }

        float aWheelSpringForces[4];
        CVector aWheelDirections[4];
        CVector aWheelSpeeds[4];
        CVector aWheelOffsets[4];

        uint16 nBumpWheel = 0;
        uint16 nWheelNum = 0;
        float fForwardSpeed;

        for (i = 0; i < 4; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            {
                aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
                aWheelDirections[i] =
                    Multiply3x3(GetMatrix(), pColData->GetLine(i).m_vecEnd - pColData->GetLine(i).m_vecStart);
                aWheelDirections[i].Normalise();
            }
        }

        aWheelSkidmarkType[0] = aWheelSkidmarkType[1] = SKIDMARKTYPE_DEFAULT;
        bMoreSkidMarks[0] = bMoreSkidMarks[1] = false;

        for (i = 0; i < 4; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            {
                float fSusBias = pHandling->fSuspensionBias;
                if (i == 2 || i == 3)
                    fSusBias = 1.0f - fSusBias;

                if (m_aWheelColPoints[i].GetNormal().z > 0.35f)
                    ApplySpringCollisionAlt(pHandling->fSuspensionForce, aWheelDirections[i], aWheelOffsets[i],
                                            m_aWheelRatios[i], fSusBias, m_aWheelColPoints[i].GetNormal(),
                                            aWheelSpringForces[i]);
                else
                    ApplySpringCollision(pHandling->fSuspensionForce, aWheelDirections[i], aWheelOffsets[i],
                                         m_aWheelRatios[i], fSusBias, aWheelSpringForces[i]);

                int32 wheelIndex;
                wheelIndex = i > 1 ? 1 : 0;

                aWheelSkidmarkType[wheelIndex] = g_surfaceInfos.GetSkidmarkType(m_aWheelColPoints[i].GetSurfaceTypeB());
                if (aWheelSkidmarkType[wheelIndex] == SKIDMARKTYPE_SANDY)
                    bMoreSkidMarks[wheelIndex] = true;
            }
            else
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), pColData->GetLine(i).m_vecEnd);
        }

        uint16 i;
        for (i = 0; i < 4; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
        }

        CVector vecTestDampingDirn;
        if (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT)
        {
            if (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT)
                vecTestDampingDirn = m_aWheelColPoints[0].GetNormal();
            else
                vecTestDampingDirn = m_aWheelColPoints[1].GetNormal();
            if (vecTestDampingDirn.z > 0.35f)
                aWheelDirections[0] = -vecTestDampingDirn;

            if (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT)
                vecTestDampingDirn = m_aWheelColPoints[1].GetNormal();
            else
                vecTestDampingDirn = m_aWheelColPoints[0].GetNormal();
            if (vecTestDampingDirn.z > 0.35f)
                aWheelDirections[1] = -vecTestDampingDirn;
        }
        if (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT)
        {
            if (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT)
                vecTestDampingDirn = m_aWheelColPoints[2].GetNormal();
            else
                vecTestDampingDirn = m_aWheelColPoints[3].GetNormal();
            if (vecTestDampingDirn.z > 0.35f)
                aWheelDirections[2] = -vecTestDampingDirn;

            if (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT)
                vecTestDampingDirn = m_aWheelColPoints[3].GetNormal();
            else
                vecTestDampingDirn = m_aWheelColPoints[2].GetNormal();
            if (vecTestDampingDirn.z > 0.35f)
                aWheelDirections[3] = -vecTestDampingDirn;
        }

        float fMoveSpeedMag;
        for (i = 0; i < 4; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                ApplySpringDampening(pHandling->fSuspensionDamping, aWheelSpringForces[i], aWheelDirections[i],
                                     aWheelOffsets[i], aWheelSpeeds[i]);
        }

        for (i = 0; i < 4; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
        }

        float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());

        fDriveForce = pHandling->Transmission.CalculateDriveAcceleration(
            m_fGasPedal, m_nCurrentGear, m_fGearChangeCount, fSpeed, NULL, NULL, m_nDriveWheelsOnGround,
            CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT));
        fDriveForce /= m_fMassMultiplier;

        fFriction = m_fBrakePedal * pHandling->fBrakeDeceleration * CTimer::GetTimeStep();

        const bool bNeutralHandling = GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE &&
                                      (pHandling->hFlags & HF_NPC_NEUTRAL_HANDLING);
        const float FRONT_BIAS = bNeutralHandling ? 1.0f : (2.0f * pHandling->fBrakeBias);
        const float REAR_BIAS = bNeutralHandling ? 1.0f : (2.0f * (1.0f - pHandling->fBrakeBias));
        const float FRONT_TRAC_BIAS = bNeutralHandling ? 1.0f : (2.0f * pHandling->fTractionBias);
        const float REAR_TRAC_BIAS = bNeutralHandling ? 1.0f : (2.0f - FRONT_TRAC_BIAS);

        nNoOfContactWheels = 0;
        m_nDriveWheelsOnGroundLastFrame = m_nDriveWheelsOnGround;
        m_nDriveWheelsOnGround = 0;

        for (i = 0; i < 4; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                m_aWheelCounts[i] = 4.0f;
            else
                m_aWheelCounts[i] = MAX(m_aWheelCounts[i] - CTimer::GetTimeStep(), 0.0f);

            if (m_aWheelCounts[i] > 0.0f)
            {
                nNoOfContactWheels++;

                if (i == 2 || i == 3)
                    m_nDriveWheelsOnGround = 1;

                if (nNoOfContactWheels == 1)
                    m_vecAveGroundNormal = m_aWheelColPoints[i].GetNormal();
                else
                    m_vecAveGroundNormal += m_aWheelColPoints[i].GetNormal();
            }
        }

        if (nNoOfContactWheels)
        {
            m_vecAveGroundNormal = m_vecAveGroundNormal / (float)nNoOfContactWheels;
            if (DotProduct(m_vecAveGroundNormal, GetMatrix().GetUp()) < -0.5f)
                m_vecAveGroundNormal *= -1.0f;
        }
        else
            m_vecAveGroundNormal = CVector(0.0f, 0.0f, 1.0f);

        float fAdhesiveScalar, fAdhesiveLimit;
        uint8 nFrontWheelLine, nRearWheelLine;
        CVector vecWheelSpeed, vecResolvedWheelOffset[2];

        if (m_aWheelRatios[0] < m_aWheelRatios[1])
            nFrontWheelLine = 0;
        else
            nFrontWheelLine = 1;
        vecResolvedWheelOffset[0].x = 0.0f;
        vecResolvedWheelOffset[0].y = pColData->GetLine(0).m_vecStart.y;
        vecResolvedWheelOffset[0].z = pColData->GetLine(0).m_vecStart.z -
                                      m_aWheelRatios[nFrontWheelLine] * m_fSuspensionLength[0] -
                                      0.5f * pModelInfo->m_wheelScale;
        vecResolvedWheelOffset[0] = Multiply3x3(GetMatrix(), vecResolvedWheelOffset[0]);

        if (m_aWheelRatios[2] < m_aWheelRatios[3])
            nRearWheelLine = 2;
        else
            nRearWheelLine = 3;
        vecResolvedWheelOffset[1].x = 0.0f;
        vecResolvedWheelOffset[1].y = pColData->GetLine(3).m_vecStart.y;
        vecResolvedWheelOffset[1].z = pColData->GetLine(2).m_vecStart.z -
                                      m_aWheelRatios[nRearWheelLine] * m_fSuspensionLength[2] -
                                      0.5f * pModelInfo->m_wheelScaleRear;
        vecResolvedWheelOffset[1] = Multiply3x3(GetMatrix(), vecResolvedWheelOffset[1]);

        fAdhesiveScalar = m_fExtraTractionMult * G_fGravity * pHandling->fTractionMultiplier / nNumWheels;

        if (GetStatus() != STATUS_PLAYER && m_nBikeFlags.bOnSideStand && !m_nBikeFlags.bGettingPickedUp)
        {
            if (RideAnimData.m_fBarSteerAngle < 0.34906587f)
                RideAnimData.m_fBarSteerAngle += 0.02617994f * CTimer::GetTimeStep();
        }
        else if (CMaths::Abs(m_vecMoveSpeed.x) < 0.01f && CMaths::Abs(m_vecMoveSpeed.y) < 0.01f &&
                 m_fSteerAngle == 0.0f)
            RideAnimData.m_fBarSteerAngle *= CMaths::Pow(0.96f, CTimer::GetTimeStep());
        else
        {
            float fSteerLimitNotSkid = 1.0f;
            if (fSpeed > 0.01f && (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f) &&
                GetStatus() == STATUS_PLAYER)
            {
                CColPoint colTempPoint;
                colTempPoint.SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                colTempPoint.SetSurfaceTypeB(SURFACE_TYPE_TARMAC);
                fAdhesiveLimit = pBikeHandling->fSpeedSteerFrac * 4.0f * fAdhesiveScalar *
                                 g_surfaceInfos.GetAdhesiveLimit(colTempPoint);
                if (g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nRearWheelLine].GetSurfaceTypeB()) ==
                        ADHESION_GROUP_LOOSE ||
                    g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nRearWheelLine].GetSurfaceTypeB()) ==
                        ADHESION_GROUP_SAND)
                    fAdhesiveLimit *= pBikeHandling->fSlippySpeedSteerMult;

                fSteerLimitNotSkid = CMaths::ASin(MIN(fAdhesiveLimit / (fSpeed * fSpeed), 1.0f)) /
                                     (pHandling->fSteeringLock * PI / 180.0f);

                if ((m_fSteerAngle < 0.0f && RideAnimData.m_fLeanAngle < 0.0f) ||
                    (m_fSteerAngle > 0.0f && RideAnimData.m_fLeanAngle > 0.0f))
                    fSteerLimitNotSkid *= 2.0f;

                fSteerLimitNotSkid = MIN(fSteerLimitNotSkid, 1.0f);
            }

            if (GetStatus() != STATUS_PLAYER)
                fSteerLimitNotSkid = 1.0f;

            RideAnimData.m_fBarSteerAngle = m_fSteerAngle * fSteerLimitNotSkid;
        }

        CVector vecOrigMoveSpeed = m_vecMoveSpeed;

        bool bDoRearWheelsFirst = (pHandling->hFlags & HF_PROCESS_REARWHEEL_1ST) != 0;
        if (!bDoRearWheelsFirst)
        {
            if (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f)
            {
                eBikeWheelSpecial nWheelSpecial = BIKE_WHEEL_F_STD;
                float fSin = CMaths::Sin(RideAnimData.m_fBarSteerAngle);
                float fCos = CMaths::Cos(RideAnimData.m_fBarSteerAngle);

                CVector vecForward, vecRight;
                vecForward = Multiply3x3(GetMatrix(), CVector(-fSin, fCos, 0.0f));
                float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nFrontWheelLine].GetNormal());
                vecForward -= fAlongNormal * m_aWheelColPoints[nFrontWheelLine].GetNormal();
                vecForward.Normalise();

                vecRight = CrossProduct(vecForward, m_aWheelColPoints[nFrontWheelLine].GetNormal());
                vecRight.Normalise();

                if (bStabiliseToVertical)
                    vecRight.z = 0.0f;

                fThrust = 0.0f;

                m_aWheelColPoints[nFrontWheelLine].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nFrontWheelLine]);
                float fBrakingAdhesiveSideLimit = 1.0f;
                if (m_fBrakingSlide > 0.0f)
                {
                    switch (g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nFrontWheelLine].GetSurfaceTypeB()))
                    {
                    case ADHESION_GROUP_HARD:
                    case ADHESION_GROUP_ROAD:
                    case ADHESION_GROUP_LOOSE:
                        fBrakingAdhesiveSideLimit = fTestSkidMult1;
                        break;
                    }
                }

                if (TreatAsPlayerForCollisions())
                    fAdhesiveLimit *=
                        g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nFrontWheelLine].GetSurfaceTypeB());
                if (m_nWheelStatus[0] == DT_WHEEL_BURST)
                    fAdhesiveLimit *= BURST_GRIP_MULTIPLIER;
                WheelState[0] = m_aWheelState[0];

                vecWheelSpeed = GetSpeed(vecResolvedWheelOffset[0]);
                if (m_aGroundPhysicalPtrs[nFrontWheelLine])
                    vecWheelSpeed -=
                        m_aGroundPhysicalPtrs[nFrontWheelLine]->GetSpeed(m_aGroundOffsets[nFrontWheelLine]);

                ProcessBikeWheel(vecForward, vecRight, vecWheelSpeed, vecResolvedWheelOffset[0], 2, fThrust,
                                 fFriction * FRONT_BIAS, FRONT_TRAC_BIAS * fAdhesiveLimit, fBrakingAdhesiveSideLimit, 0,
                                 &m_aWheelAngularVelocity[0], &WheelState[0], nWheelSpecial, m_nWheelStatus[0]);
                if ((nBikePCFlags & 4) && (WheelState[0] == WS_SPINNING || WheelState[0] == WS_SKIDDING))
                    WheelState[0] = WS_ROLLING;
            }
            else
            {
                m_aWheelAngularVelocity[0] *= 0.95f;
                m_aWheelPitchAngles[0] += m_aWheelAngularVelocity[0];
            }
        }

        if (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0f)
        {
            float fRearAdhesiveScalar;
            float fRearFriction;
            eBikeWheelSpecial nWheelSpecial = BIKE_WHEEL_R_STD;
            CVector vecForward = GetMatrix().GetForward();
            CVector vecRight = GetMatrix().GetRight();

            float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nRearWheelLine].GetNormal());
            vecForward -= fAlongNormal * m_aWheelColPoints[nRearWheelLine].GetNormal();
            vecForward.Normalise();

            vecRight = CrossProduct(vecForward, m_aWheelColPoints[nRearWheelLine].GetNormal());
            vecRight.Normalise();

            if (bStabiliseToVertical)
                vecRight.z = 0.0f;

            if (GetIsHandbrakeOn())
            {
                m_fTyreTemp = 1.0f;
                fRearFriction = 20000.0f;
                fRearAdhesiveScalar = fAdhesiveScalar;
            }
            else if (nBrakesOn)
            {
                ApplyTurnForce(aWheelOffsets[2], m_fSteerAngle * m_fTurnMass * BIKE_BURNOUT_STEER_MULT *
                                                     GetMatrix().GetRight() * CTimer::GetTimeStep());
                fRearFriction = 0.0f;
                fRearAdhesiveScalar = 0.0f;
            }
            else
            {
                fRearFriction = fFriction;
                fRearAdhesiveScalar = fAdhesiveScalar;
                if (m_fTyreTemp < 1.0f && m_fGasPedal > 0.75f)
                {
                    fRearAdhesiveScalar = fAdhesiveScalar * m_fTyreTemp;
                    ApplyTurnForce(aWheelOffsets[2], (1.0f - m_fTyreTemp) * m_fSteerAngle * m_fTurnMass *
                                                         BIKE_BURNOUT_STEER_MULT * GetMatrix().GetRight() *
                                                         CTimer::GetTimeStep());
                }
            }

            if (fThrust > 0.0f && fFriction > 0.0f)
                fFriction = 0.0f;

            fThrust = fDriveForce;

            m_aWheelColPoints[nRearWheelLine].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            fAdhesiveLimit = fRearAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nRearWheelLine]);
            float fBrakingAdhesiveSideLimit = 1.0f;
            if (m_fBrakingSlide > 0.0f)
            {
                switch (g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nRearWheelLine].GetSurfaceTypeB()))
                {
                case ADHESION_GROUP_HARD:
                case ADHESION_GROUP_ROAD:
                case ADHESION_GROUP_LOOSE:
                    fBrakingAdhesiveSideLimit = fTestSkidMult2;
                    break;
                }
            }

            if (TreatAsPlayerForCollisions())
                fAdhesiveLimit *= g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nRearWheelLine].GetSurfaceTypeB());
            if (m_nWheelStatus[1] == DT_WHEEL_BURST)
                fAdhesiveLimit *= BURST_GRIP_MULTIPLIER;
            WheelState[1] = m_aWheelState[1];

            vecWheelSpeed = GetSpeed(vecResolvedWheelOffset[1]);
            if (m_aGroundPhysicalPtrs[nRearWheelLine])
                vecWheelSpeed -= m_aGroundPhysicalPtrs[nRearWheelLine]->GetSpeed(m_aGroundOffsets[nRearWheelLine]);

            ProcessBikeWheel(vecForward, vecRight, vecWheelSpeed, vecResolvedWheelOffset[1], 2, fThrust,
                             REAR_BIAS * fRearFriction, REAR_TRAC_BIAS * fAdhesiveLimit, fBrakingAdhesiveSideLimit, 1,
                             &m_aWheelAngularVelocity[1], &WheelState[1], nWheelSpecial, m_nWheelStatus[1]);
            if ((nBikePCFlags & 4) && (WheelState[1] == WS_SPINNING || WheelState[1] == WS_SKIDDING))
                WheelState[1] = WS_ROLLING;
        }
        else
        {
            if (GetIsHandbrakeOn())
                m_aWheelAngularVelocity[1] = 0.0f;
            else if (fDriveForce != 0.0f)
            {
                if (fDriveForce > 0.0f)
                {
                    if (m_aWheelAngularVelocity[1] < 1.0f)
                        m_aWheelAngularVelocity[1] -= 0.1f;
                }
                else
                {
                    if (m_aWheelAngularVelocity[1] > -1.0f)
                        m_aWheelAngularVelocity[1] += 0.05f;
                }
            }

            m_aWheelPitchAngles[1] += m_aWheelAngularVelocity[1] * CTimer::GetTimeStep();
        }

        if (nBrakesOn && m_aWheelState[1] == WS_SPINNING)
        {
            m_fTyreTemp -= 0.002f * CTimer::GetTimeStep();
            if (m_fTyreTemp < 0.0f)
                m_fTyreTemp = 0.0f;
        }
        else if (m_fTyreTemp < 1.0f)
            m_fTyreTemp += 0.005f * CTimer::GetTimeStep();

        if (bDoRearWheelsFirst)
        {
            if (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f)
            {
                eBikeWheelSpecial nWheelSpecial = BIKE_WHEEL_F_STD;
                float fSin = CMaths::Sin(RideAnimData.m_fBarSteerAngle);
                float fCos = CMaths::Cos(RideAnimData.m_fBarSteerAngle);

                CVector vecForward, vecRight;
                vecForward = Multiply3x3(GetMatrix(), CVector(-fSin, fCos, 0.0f));
                float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nFrontWheelLine].GetNormal());
                vecForward -= fAlongNormal * m_aWheelColPoints[nFrontWheelLine].GetNormal();
                vecForward.Normalise();

                vecRight = CrossProduct(vecForward, m_aWheelColPoints[nFrontWheelLine].GetNormal());
                vecRight.Normalise();

                fThrust = 0.0f;

                m_aWheelColPoints[nFrontWheelLine].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nFrontWheelLine]);
                float fBrakingAdhesiveSideLimit = 1.0f;
                if (m_fBrakingSlide > 0.0f)
                {
                    switch (g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nFrontWheelLine].GetSurfaceTypeB()))
                    {
                    case ADHESION_GROUP_HARD:
                    case ADHESION_GROUP_ROAD:
                    case ADHESION_GROUP_LOOSE:
                        fBrakingAdhesiveSideLimit = fTestSkidMult1;
                        break;
                    }
                }

                if (TreatAsPlayerForCollisions())
                    fAdhesiveLimit *=
                        g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nFrontWheelLine].GetSurfaceTypeB());
                if (m_nWheelStatus[0] == DT_WHEEL_BURST)
                    fAdhesiveLimit *= BURST_GRIP_MULTIPLIER;
                WheelState[0] = m_aWheelState[0];

                vecWheelSpeed = GetSpeed(vecResolvedWheelOffset[0]);
                if (m_aGroundPhysicalPtrs[nFrontWheelLine])
                    vecWheelSpeed -=
                        m_aGroundPhysicalPtrs[nFrontWheelLine]->GetSpeed(m_aGroundOffsets[nFrontWheelLine]);

                ProcessBikeWheel(vecForward, vecRight, vecWheelSpeed, vecResolvedWheelOffset[0], 2, fThrust,
                                 FRONT_BIAS * fFriction, FRONT_TRAC_BIAS * fAdhesiveLimit, fBrakingAdhesiveSideLimit, 0,
                                 &m_aWheelAngularVelocity[0], &WheelState[0], nWheelSpecial, m_nWheelStatus[0]);
                if ((nBikePCFlags & 4) && (WheelState[0] == WS_SPINNING || WheelState[0] == WS_SKIDDING))
                    WheelState[0] = WS_ROLLING;
            }
            else
            {
                m_aWheelAngularVelocity[0] *= 0.95f;
                m_aWheelPitchAngles[0] += m_aWheelAngularVelocity[0] * CTimer::GetTimeStep();
            }
        }

        for (i = 0; i < 4; i++)
            m_aGroundPhysicalPtrs[i] = NULL;

        CAnimBlendAssociation *pAnimStop;
        float fStopLean = 0.0f;
        if (pDriver)
        {
            pAnimStop = RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_READY);
            if (pAnimStop)
                fStopLean = pAnimStop->GetBlendAmount() * 0.17453294f;
        }

        if (bStabiliseToVertical)
        {
            m_vecAveGroundNormal = CVector(0.0f, 0.0f, 1.0f);
            CVector vecTempRight = CrossProduct(GetMatrix().GetForward(), m_vecAveGroundNormal);
            vecTempRight.Normalise();
            m_vecAveGroundNormal = CrossProduct(vecTempRight, GetMatrix().GetForward());
            m_vecAveGroundNormal.Normalise();
        }

        float fTimeStepCorrectedLeanReturn;
        if ((nBikePCFlags & 2) || m_nBikeFlags.bGettingPickedUp)
        {
            float fSideForce = 0.0f;

            m_vecGroundRight = CrossProduct(GetMatrix().GetForward(), m_vecAveGroundNormal);
            m_vecGroundRight.Normalise();

            if (m_pAttachToEntity)
                fSideForce = 0.0f;
            else if (nNoOfContactWheels == 0)
                fSideForce =
                    m_fSteerAngle / (pHandling->fSteeringLock * PI / 180.0f) * -0.5f * 0.008f * CTimer::GetTimeStep();
            else if (m_nPhysicalFlags.bInfiniteMass)
            {
                CVector vecTempSpeed = vecOrigMoveSpeed - m_vecOldSpeedForPlayback;
                m_vecOldSpeedForPlayback = vecOrigMoveSpeed;
                fSideForce = DotProduct(vecTempSpeed, m_vecGroundRight);
            }
            else
                fSideForce = DotProduct(m_vecMoveSpeed - vecOrigMoveSpeed, m_vecGroundRight);

            fSideForce /= MAX(CTimer::GetTimeStep(), 0.01f) * 0.008f;

            if (m_nWheelStatus[0] == DT_WHEEL_BURST)
            {
                if (fSideForce > pBikeHandling->fMaxBankAngle * 0.4f)
                    fSideForce = pBikeHandling->fMaxBankAngle * 0.4f;
                else if (fSideForce < pBikeHandling->fMaxBankAngle * -0.4f)
                    fSideForce = pBikeHandling->fMaxBankAngle * -0.4f;
            }
            else
            {
                if (fSideForce > pBikeHandling->fMaxBankAngle)
                    fSideForce = pBikeHandling->fMaxBankAngle;
                else if (fSideForce < -pBikeHandling->fMaxBankAngle)
                    fSideForce = -pBikeHandling->fMaxBankAngle;
            }

            fTimeStepCorrectedLeanReturn = CMaths::Pow(pBikeHandling->fDesLeanReturnFrac, CTimer::GetTimeStep());
            RideAnimData.m_fDesiredLeanAngle =
                fTimeStepCorrectedLeanReturn * RideAnimData.m_fDesiredLeanAngle +
                (1.0f - fTimeStepCorrectedLeanReturn) * (CMaths::ASin(fSideForce) - fStopLean);
        }
        else if (m_nBikeFlags.bOnSideStand)
        {
            fTimeStepCorrectedLeanReturn = CMaths::Pow(0.97f, CTimer::GetTimeStep());
            RideAnimData.m_fDesiredLeanAngle = fTimeStepCorrectedLeanReturn * RideAnimData.m_fDesiredLeanAngle -
                                               (1.0f - fTimeStepCorrectedLeanReturn) *
                                                   (fStopLean + (CMaths::ASin(GetMatrix().GetRight().z) + 0.2617994f));
        }
        else
        {
            fTimeStepCorrectedLeanReturn = CMaths::Pow(0.95f, CTimer::GetTimeStep());
            RideAnimData.m_fDesiredLeanAngle = fTimeStepCorrectedLeanReturn * RideAnimData.m_fDesiredLeanAngle;
        }

        RideAnimData.m_fLeanAngle = RideAnimData.m_fDesiredLeanAngle;

        for (i = 0; i < 2; i++)
            m_aWheelState[i] = WheelState[i];

        if (m_fGasPedal < 0.0f && m_aWheelState[1] == WS_SPINNING)
            m_aWheelState[1] = WS_ROLLING;

        if (GetStatus() == STATUS_PLAYER)
            ProcessSirenAndHorn(true);
        else
            ReduceHornCounter();
    }

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && GetStatus() != STATUS_WRECKED)
    {
        if (GetVehicleType() != VEHICLE_TYPE_BMX)
        {
            RwMatrix *pParentMat = GetRwMatrix();
            if (pParentMat && !m_fxSysEngFire)
            {
                CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
                CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);
                m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_bike", &engineOffset, pParentMat, false);
                if (m_fxSysEngFire)
                {
                    m_fxSysEngFire->Play();
                    CEventVehicleOnFire event(this);
                    GetEventGlobalGroup()->Add(event, false);
                }
            }
        }

        m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
        if (m_BlowUpTimer > 5000.0f)
            BlowUpCar(pEntityThatSetUsOnFire, false);
    }
    else
    {
        m_BlowUpTimer = 0.0f;
        if (m_fxSysEngFire)
        {
            m_fxSysEngFire->Kill();
            m_fxSysEngFire = NULL;
        }
    }

    ProcessDelayedExplosion();

    float fBumpShakePad = 0.0f;
    float fSurfaceShakePad = 0.0f;
    float fVelSqr = m_vecMoveSpeed.MagnitudeSqr();
    for (i = 0; i < 4; i++)
    {
        float fWheelRatioDiff;
        fWheelRatioDiff = m_aRatioHistory[i] - m_aWheelRatios[i];
        if (fVelSqr > 0.2f * 0.2f && i == 0 && fWheelRatioDiff > 0.3f)
        {
            if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS)
            {
                if (fWheelRatioDiff > fBumpShakePad)
                    fBumpShakePad = fWheelRatioDiff;
            }
        }

        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && GetStatus() == STATUS_PLAYER)
        {
            float fShake = g_surfaceInfos.GetRoughness(m_aWheelColPoints[i].GetSurfaceTypeB()) * 0.1f;
            fSurfaceShakePad = CMaths::Max(fSurfaceShakePad, fShake);
        }

        m_aRatioHistory[i] = m_aWheelRatios[i];
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
    }

    if ((CTimer::GetTimeInMilliseconds() & 2047) > 800)
    {
        if (fSurfaceShakePad >= 0.29f)
            fBumpShakePad = 0.0f;
        fSurfaceShakePad = 0.0f;
    }

    float fTempMoveSpeed = 0.0f;
    if ((fBumpShakePad > 0.0f || fSurfaceShakePad > 0.0f) && GetStatus() == STATUS_PLAYER &&
        m_vecMoveSpeed.MagnitudeSqr() > 0.1f * 0.1f)
    {
        fTempMoveSpeed = CMaths::Sqrt(m_vecMoveSpeed.MagnitudeSqr());
        if (fBumpShakePad > 0.0f)
        {
            uint8 nFreq = MIN(100.0f + fBumpShakePad * 200.0f * fTempMoveSpeed * 2000.0f / m_fMass, 250.0f);
            uint16 nLength = 20000.0f * CTimer::GetTimeStep() / nFreq;
            CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
        }
        else
        {
            uint8 nFreq = MIN(40.0f + fSurfaceShakePad * 200.0f * fTempMoveSpeed * 2000.0f / m_fMass, 150.0f);
            uint16 nLength = 5000.0f * CTimer::GetTimeStep() / nFreq;
            CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
        }
    }

    m_nVehicleFlags.bVehicleColProcessed = false;
    m_nVehicleFlags.bAudioChangingGear = false;

    if (!m_nVehicleFlags.bWarnedPeds)
        CCarCtrl::ScanForPedDanger(this);

    if (m_nPhysicalFlags.bInfiniteMass && m_nPhysicalFlags.bInfiniteMassFixed)
    {
        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);
    }
    else if (!bSkipPhysics && (GetGasPedal() == 0.0f || GetStatus() == STATUS_WRECKED) &&
             CMaths::Abs(m_vecMoveSpeed.x) < 0.005f && CMaths::Abs(m_vecMoveSpeed.y) < 0.005f &&
             CMaths::Abs(m_vecMoveSpeed.z) < 0.005f &&
             !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() == FindPlayerPed(-1)))
    {
        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnSpeed.z = 0.0f;
    }

    if ((nBikePCFlags & 2) || m_nBikeFlags.bGettingPickedUp || m_nBikeFlags.bOnSideStand)
    {
        float fDotProd = DotProduct(GetMatrix().GetRight(), m_vecAveGroundNormal);
        if (fDotProd > 1.0f)
            fDotProd = 1.0f;
        else if (fDotProd < -1.0f)
            fDotProd = -1.0f;

        CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
        if (nBikePCFlags & 2)
        {
            ApplyTurnForce(fDotProd * fRiderStabiliseForce * m_fTurnMass * GetMatrix().GetUp() * CTimer::GetTimeStep(),
                           vecCOM + GetMatrix().GetRight());
            m_nBikeFlags.bOnSideStand = false;
        }
        else
            ApplyTurnForce(fDotProd * fPickUpStabiliseForce * m_fTurnMass * GetMatrix().GetUp() * CTimer::GetTimeStep(),
                           vecCOM + GetMatrix().GetRight());

        if (GetStatus() == STATUS_PLAYER)
        {
            float fWheelieStabiliseForce = 0.0f;
            if (m_aWheelCounts[0] <= 0.0f && m_aWheelCounts[1] <= 0.0f && GetMatrix().GetForward().z > 0.0f &&
                (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0f))
            {
                fWheelieStabiliseForce = pBikeHandling->fWheelieBalancePoint - GetMatrix().GetForward().z;
                if (fWheelieStabiliseForce > 0.15f)
                    fWheelieStabiliseForce = MAX(0.3f - fWheelieStabiliseForce, 0.0f);
                else if (fWheelieStabiliseForce < -0.08f)
                    fWheelieStabiliseForce = MIN(-0.14f - fWheelieStabiliseForce, 0.0f);

                fWheelieStabiliseForce *= pBikeHandling->fRearBalanceMult * MIN(m_vecMoveSpeed.Magnitude(), 0.1f);
                fWheelieStabiliseForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_FORCE);
                ApplyTurnForce(CTimer::GetTimeStep() * 0.5f * fWheelieStabiliseForce * m_fTurnMass *
                                   GetMatrix().GetUp(),
                               vecCOM + GetMatrix().GetForward());

                ApplyTurnForce(CTimer::GetTimeStep() * 0.5f * RideAnimData.m_fBarSteerAngle *
                                   pBikeHandling->fWheelieSteerMult * m_fTurnMass * GetMatrix().GetRight(),
                               vecCOM + GetMatrix().GetForward());

                float fSpeedMag = m_vecMoveSpeed.Magnitude();
                static float WHEELIE_STEER_MOVE_FORCE_MULT = 0.01f;
                ApplyMoveForce(WHEELIE_STEER_MOVE_FORCE_MULT * fSpeedMag * CTimer::GetTimeStep() *
                               RideAnimData.m_fBarSteerAngle * pBikeHandling->fWheelieSteerMult * m_fMass *
                               GetMatrix().GetRight() * fSpeedMag);

                static float WHEELIE_STEER_LEAN_ANGLE_MULT = -0.1f;
                RideAnimData.m_fLeanAngle +=
                    CTimer::GetTimeStep() * WHEELIE_STEER_LEAN_ANGLE_MULT * RideAnimData.m_fBarSteerAngle;
            }
            else if (m_aWheelCounts[2] <= 0.0f && m_aWheelCounts[3] <= 0.0f && GetMatrix().GetForward().z < 0.0f &&
                     (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f))
            {
                fWheelieStabiliseForce = pBikeHandling->fStoppieBalancePoint - GetMatrix().GetForward().z;
                if (fWheelieStabiliseForce > 0.15f)
                    fWheelieStabiliseForce = MAX(0.3f - fWheelieStabiliseForce, 0.0f);
                else if (fWheelieStabiliseForce < -0.15f)
                    fWheelieStabiliseForce = MIN(-0.3f - fWheelieStabiliseForce, 0.0f);

                float fSpeedMag = m_vecMoveSpeed.Magnitude();
                fWheelieStabiliseForce *= pBikeHandling->fFrontBalanceMult * MIN(fSpeedMag, 0.1f);
                fWheelieStabiliseForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_FORCE);
                ApplyTurnForce(CTimer::GetTimeStep() * 0.5f * fWheelieStabiliseForce * m_fTurnMass *
                                   GetMatrix().GetUp(),
                               vecCOM + GetMatrix().GetForward());

                static float STOPPIE_RUDDER_EFFECT_MULT = 0.05f;
                float fSideForce = DotProduct(m_vecMoveSpeed, GetMatrix().GetRight());
                fSideForce *= (STOPPIE_RUDDER_EFFECT_MULT * m_fTurnMass * CTimer::GetTimeStep());
                CVector vecFlatFwd = CrossProduct(CVector(0.0f, 0.0f, 1.0f), GetMatrix().GetRight());
                vecFlatFwd.Normalise();
                ApplyTurnForce(-fSideForce * GetMatrix().GetRight(), -vecFlatFwd);
            }
        }
    }
}

static TweakFloat BIKE_BALANCE_MOVESPEED_CAP = 0.1f;

bool CBike::ProcessAI(uint32 &nProcContFlags)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    AutoPilot.SlowingDownForCar = false;
    AutoPilot.SlowingDownForPed = false;

    if (AutoPilot.RecordingNumber >= 0 && !CVehicleRecording::bUseCarAI[AutoPilot.RecordingNumber])
    {
        nProcContFlags += 2;
        return false;
    }

    switch (GetStatus())
    {
    case STATUS_PLAYER:
        nProcContFlags += 2;
        m_nBikeFlags.bGettingPickedUp = false;

        if (FindPlayerPed(-1)->GetPedState() != PED_EXIT_CAR &&
            FindPlayerPed(-1)->GetPedState() != PED_DRAGGED_FROM_CAR)
        {
            if (pDriver)
            {
                if (pDriver->GetPedType() == PEDTYPE_PLAYER1 || pDriver->GetPedType() == PEDTYPE_PLAYER2)
                    ProcessControlInputs(pDriver->GetPedType());
            }

            float fLeanForce;
            if (RideAnimData.m_fLeanFwd < 0.0f)
            {
                m_vecCOM.y = pHandling->CentreOfMass.y + RideAnimData.m_fLeanFwd * pBikeHandling->fLeanBakCOMMult;

                if ((GetBrakePedal() == 0.0f && !GetIsHandbrakeOn()) || nNoOfContactWheels == 0)
                {
                    float fMoveSpeedMult = CMaths::Min(BIKE_BALANCE_MOVESPEED_CAP, m_vecMoveSpeed.Magnitude());
                    fLeanForce =
                        RideAnimData.m_fLeanFwd * m_fTurnMass * pBikeHandling->fLeanBakForceMult * fMoveSpeedMult;
                    fLeanForce *= 0.5f * GetGasPedal() +
                                  0.5f * CMaths::Max(fMoveSpeedMult / BIKE_BALANCE_MOVESPEED_CAP, GetGasPedal());
                    fLeanForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_WHEELIE_MULT);
                    ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }
            else
            {
                m_vecCOM.y = pHandling->CentreOfMass.y + RideAnimData.m_fLeanFwd * pBikeHandling->fLeanFwdCOMMult;

                if (GetBrakePedal() < 0.0f || nNoOfContactWheels == 0)
                {
                    float fMoveSpeedMult = CMaths::Min(BIKE_BALANCE_MOVESPEED_CAP, m_vecMoveSpeed.Magnitude());
                    fLeanForce =
                        RideAnimData.m_fLeanFwd * m_fTurnMass * pBikeHandling->fLeanFwdForceMult * fMoveSpeedMult;
                    fLeanForce *= 0.5f * GetBrakePedal() +
                                  0.5f * CMaths::Max(fMoveSpeedMult / BIKE_BALANCE_MOVESPEED_CAP, GetBrakePedal());
                    fLeanForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_WHEELIE_MULT);
                    ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }

            PruneReferences();

            if (GetStatus() == STATUS_PLAYER)
                DoDriveByShootings();

            DoSoftGroundResistance(nProcContFlags);
        }

        if (BombOnBoard == 1 || BombOnBoard == 2)
        {
            if (CPad::GetPad(0)->UseBomb())
                ActivateBomb();
        }
        break;
    case STATUS_PLAYER_PLAYBACKFROMBUFFER:
        nProcContFlags += 2;
        break;
    case STATUS_SIMPLE:
        CCarAI::UpdateCarAI(this);
        CPhysical::ProcessControl();
        CCarCtrl::UpdateCarOnRails(this);

        nNoOfContactWheels = 2;
        m_nDriveWheelsOnGroundLastFrame = m_nDriveWheelsOnGround;
        m_nDriveWheelsOnGround = 2;

        pHandling->Transmission.CalculateGearForSimpleCar(AutoPilot.ActualSpeed / 50.0f, m_nCurrentGear);

        m_aWheelPitchAngles[0] +=
            CTimer::GetTimeStep() * ProcessWheelRotation(WS_ROLLING, GetMatrix().GetForward(), m_vecMoveSpeed,
                                                         0.5f * pModelInfo->GetWheelScale(true));
        m_aWheelPitchAngles[1] +=
            CTimer::GetTimeStep() * ProcessWheelRotation(WS_ROLLING, GetMatrix().GetForward(), m_vecMoveSpeed,
                                                         0.5f * pModelInfo->GetWheelScale(false));

        PlayHornIfNecessary();
        ReduceHornCounter();

        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;
        m_nBikeFlags.bWheelieForCamera = false;
        return true;
    case STATUS_PHYSICS:
    case STATUS_GHOST:
        CCarAI::UpdateCarAI(this);
        CCarCtrl::SteerAICarWithPhysics(this);
        PlayHornIfNecessary();

        nProcContFlags += 2;
        m_nBikeFlags.bWheelieForCamera = false;

        if (m_nVehicleFlags.bIsBeingCarJacked)
        {
            SetGasPedal(0.0f);
            SetBrakePedal(1.0f);
            SetIsHandbrakeOn(true);
        }
        else
            m_nBikeFlags.bGettingPickedUp = false;
        break;
    case STATUS_ABANDONED:
        SetBrakePedal(0.0f);
        if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f || m_nBikeFlags.bOnSideStand)
            SetIsHandbrakeOn(true);
        else
            SetIsHandbrakeOn(false);

        SetGasPedal(0.0f);
        m_cHorn = 0;

        if ((pDriver || pPassengers[0] || m_nVehicleFlags.bIsBeingCarJacked) && !m_nBikeFlags.bOnSideStand)
            nProcContFlags += 2;

        RideAnimData.m_fAnimLeanLeft = 0.0f;
        RideAnimData.m_fAnimLeanFwd = 0.0f;
        m_nBikeFlags.bWheelieForCamera = false;

        if (m_nVehicleFlags.bIsBeingCarJacked)
        {
            SetGasPedal(0.0f);
            SetBrakePedal(1.0f);
            SetIsHandbrakeOn(true);
        }
        break;
    case STATUS_PLAYER_DISABLED:  // before STATUS_WRECKED (line 3531, the wrecked case's setters are 3549-3552)
        if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f)
        {
            SetBrakePedal(1.0f);
            SetIsHandbrakeOn(true);
        }
        else
        {
            SetBrakePedal(0.0f);
            SetIsHandbrakeOn(false);
        }
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);
        m_cHorn = 0;
        nProcContFlags += 2;
        m_nBikeFlags.bWheelieForCamera = false;
        break;
    case STATUS_WRECKED:
        SetBrakePedal(0.05f);
        SetIsHandbrakeOn(true);
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);
        m_cHorn = 0;
        m_nBikeFlags.bWheelieForCamera = false;
        RideAnimData.m_fAnimLeanLeft = 0.0f;
        RideAnimData.m_fAnimLeanFwd = 0.0f;
        break;
    }

    return true;
}

void CBike::ProcessControlCollisionCheck(bool bDoMovement)
{
    CMatrix matOld(GetMatrix());

    SetIsStuck(false);

    SkipPhysics();

    m_fTrueDistanceTravelled = 0.0f;
    m_nPhysicalFlags.bSkipLineCol = false;
    m_nPhysicalFlags.bHalfSpeedCollision = false;

    for (int i = 0; i < 4; i++)
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;

    if (bDoMovement)
    {
        ApplyMoveSpeed();
        ApplyTurnSpeed();

        for (uint16 nCounter = 0; CheckCollision() && nCounter < 5; nCounter++)
        {
            GetMatrix() = matOld;
            ApplyMoveSpeed();
            ApplyTurnSpeed();
        }
    }
    else
    {
        bool bUsesCollision = GetUsesCollision();
        SetUsesCollision(false);
        CheckCollision();
        SetUsesCollision(bUsesCollision);
    }

    SetIsStuck(false);
    SetIsInSafePosition(true);
}

void CBike::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);
    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    ResetSuspension();

    CWorld::Add(this);
}

void CBike::ResetSuspension()
{
    int32 i;

    for (i = 0; i < 2; i++)
    {
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelState[i] = WS_ROLLING;
    }

    for (i = 0; i < 4; i++)
    {
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        m_aWheelCounts[i] = 0.0f;
    }
}

void CBike::PreRender()
{
    CVehicle::PreRender();

    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (m_nVehicleFlags.bVehicleColProcessed)
    {
        DoBurstAndSoftGroundRatios();

        float ratio = 1.0f - m_fSuspensionLength[0] / m_fLineLength[0];
        if (m_aWheelRatios[1] < m_aWheelRatios[0])
            ratio = (m_aWheelRatios[1] - ratio) / (1.0f - ratio);
        else
            ratio = (m_aWheelRatios[0] - ratio) / (1.0f - ratio);

        float fHeight = pColData->m_pLineArray[0].m_vecStart.z;
        if (ratio > 0.0f)
            fHeight -= m_fSuspensionLength[0] * ratio;

        m_aWheelSuspensionHeights[0] += (fHeight - m_aWheelSuspensionHeights[0]) * 0.75f;

        ratio = 1.0f - m_fSuspensionLength[2] / m_fLineLength[2];
        if (m_aWheelRatios[3] < m_aWheelRatios[2])
            ratio = (m_aWheelRatios[3] - ratio) / (1.0f - ratio);
        else
            ratio = (m_aWheelRatios[2] - ratio) / (1.0f - ratio);

        fHeight = pColData->m_pLineArray[2].m_vecStart.z;
        if (ratio > 0.0f)
            fHeight -= m_fSuspensionLength[2] * ratio;

        m_aWheelSuspensionHeights[1] += (fHeight - m_aWheelSuspensionHeights[1]) * 0.75f;
    }

    if (GetStatus() < STATUS_ABANDONED)
    {
        bool8 bDoFrontSkidSmoke = false;
        if (m_aWheelState[1] != WS_SKIDDING)
            bDoFrontSkidSmoke = true;

        float fTempSpeed = m_vecMoveSpeed.Magnitude();
        float fOutsideVector;
        uint32 nWheelParticleFlags;
        int32 nExtendToLine = -1, nUseWheelLine;
        CVector vecWheelColPoint;

        for (int32 i = 0; i < 2; i++)
        {
            if (i == 0)
            {
                if (m_aRatioHistory[0] >= BILLS_EXTENSION_LIMIT && m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT)
                    nUseWheelLine = 1;
                else
                    nUseWheelLine = 0;
            }
            else
            {
                if (m_aRatioHistory[3] >= BILLS_EXTENSION_LIMIT && m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT)
                    nUseWheelLine = 2;
                else
                    nUseWheelLine = 3;
            }

            // Before the wheel position: nWheelParticleFlags's location list is `=4` then the final value (set after the
            // position, it's the other way round). The flag is compared with `true` (`!= false` matches too): with a
            // plain test both conditions fold into one select of their `and`, and the flag's 4/0 select isn't hoisted
            // out of the loop.
            nWheelParticleFlags = 0;
            if (i == 0 && bDoFrontSkidSmoke == true)
                nWheelParticleFlags |= 4;

            float fTyreTouchSide = GetColModel().GetBoundBoxMin().z * 0.8f * CMaths::Sin(RideAnimData.m_fLeanAngle);
            CVector vecRearWheelColPoint = m_aWheelColPoints[nUseWheelLine].GetPosition();
            vecRearWheelColPoint += fTyreTouchSide * GetMatrix().GetRight();

            if (bWheelBloody[i])
                nWheelParticleFlags |= 1;

            if (bMoreSkidMarks[i])
                nWheelParticleFlags |= 2;

            fOutsideVector = 1.0f;
            if (RideAnimData.m_fLeanAngle > 0.0f)
                fOutsideVector = -1.0f;

            AddSingleWheelParticles(m_aWheelState[i], m_nWheelStatus[i], m_aRatioHistory[nUseWheelLine], fTempSpeed,
                                    &m_aWheelColPoints[nUseWheelLine], &vecRearWheelColPoint, fOutsideVector, i,
                                    aWheelSkidmarkType[i], &bWheelBloody[i], nWheelParticleFlags);
        }
    }

    m_bLeanMatrix = false;
    CalculateLeanMatrix();

    const float SPEED_LIMIT_NO_EXHAUSTS = 130.0f;
    const float fAutomobileSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) / GAME_VELOCITY_CONST;
    if (m_nVehicleFlags.bEngineOn && !(pHandling->mFlags & MF_NO_EXHAUST) &&
        fAutomobileSpeed < SPEED_LIMIT_NO_EXHAUSTS && !m_nVehicleFlags.bIsDrowning)
        AddExhaustParticles();

    AddDamagedVehicleParticles();

    if (GetModelIndex() == MODEL_COPBIKE && m_nVehicleFlags.bEngineOn && m_nVehicleFlags.bSirenOrAlarm &&
        !m_nPhysicalFlags.bRenderScorched)
    {
        CVector SirenCoorsL(0.28f, 0.6f, 0.3f);
        CVector SirenCoorsR(-0.28f, 0.6f, 0.3f);

        UInt32 TimeVal;
        UInt8 Red, Blue;

        TimeVal = CTimer::GetTimeInMilliseconds() & 511;

        if (TimeVal < 256)
        {
            Red = (UInt8)TimeVal;
            Blue = 255 - Red;
            CCoronas::RegisterCorona((u_native)this + 21, this, CTimeCycle::GetSpriteBrightness() * 255.0f, 0, 0, 255,
                                     SirenCoorsR, 0.4f, 40.0f, CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                     CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                     1.5f, false, 30.0f, false, true);
        }
        else
        {
            Red = 512 - TimeVal;
            Blue = 255 - Red;
            CCoronas::RegisterCorona((u_native)this + 22, this, 0, 0, CTimeCycle::GetSpriteBrightness() * 255.0f, 255,
                                     SirenCoorsL, 0.4f, 40.0f, CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                     CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                     1.5f, false, 30.0f, false, true);
        }

        CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT,
                               GetPosition() + GetMatrix().GetForward() + GetMatrix().GetUp() * 0.5f,
                               CVector(0.0f, 0.0f, 0.0f), 10.0f, Red / 1024.0f, 0.0f, Blue / 1024.0f,
                               CPointLights::FOGEFF_OFF, true, NULL);
    }

    DoVehicleLights(m_LeanMatrix, 4);

    CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_BIKE);

    CMatrix matrix;
    CVector posn;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    CVector vecWheelSpeed;
    CVector vecWheelOffset;
    float fSin = CMaths::Sin(m_fSteerAngle);
    float fCos = CMaths::Cos(m_fSteerAngle);
    CVector vecFrontForward = Multiply3x3(GetMatrix(), CVector(-fSin, fCos, 0.0f));
    CVector vecRearForward = GetMatrix().GetForward();

    if (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f)
    {
        vecWheelOffset.x = 0.0f;
        vecWheelOffset.y = 0.5f * (pColData->m_pLineArray[0].m_vecStart.y + pColData->m_pLineArray[1].m_vecStart.y);
        vecWheelOffset.z = pColData->m_pLineArray[0].m_vecStart.z -
                           MIN(m_aRatioHistory[0], m_aRatioHistory[1]) * m_fSuspensionLength[0] -
                           0.5f * pModelInfo->GetWheelScale(true);
        vecWheelSpeed = GetSpeed(vecWheelOffset);

        m_aWheelAngularVelocity[0] =
            ProcessWheelRotation(WS_ROLLING, vecFrontForward, vecWheelSpeed, 0.5f * pModelInfo->GetWheelScale(true));
        m_aWheelPitchAngles[0] += m_aWheelAngularVelocity[0] * CTimer::GetTimeStep();
    }

    if (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0f)
    {
        vecWheelOffset.x = 0.0f;
        vecWheelOffset.y = 0.5f * (pColData->m_pLineArray[2].m_vecStart.y + pColData->m_pLineArray[3].m_vecStart.y);
        vecWheelOffset.z = pColData->m_pLineArray[2].m_vecStart.z -
                           MIN(m_aRatioHistory[2], m_aRatioHistory[3]) * m_fSuspensionLength[2] -
                           0.5f * pModelInfo->GetWheelScale(true);
        vecWheelSpeed = GetSpeed(vecWheelOffset);

        m_aWheelAngularVelocity[1] = ProcessWheelRotation(m_aWheelState[1], vecRearForward, vecWheelSpeed,
                                                          0.5f * pModelInfo->GetWheelScale(false));
        m_aWheelPitchAngles[1] += m_aWheelAngularVelocity[1] * CTimer::GetTimeStep();
    }

    if (m_aBikeNodes[BIKE_FORKS])
    {
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_FORKS]), false);
        posn = matrix.GetTranslate();

        CMatrix tempMat;
        RwMatrix tempRwMat;
        tempMat.m_pRwMat = &tempRwMat;
        tempMat.SetUnity();
        tempMat.UpdateRW();

        CQuaternion tempQuat;
        CVector vecRotAxis(0.0f, CMaths::Sin(pModelInfo->GetSteerAngle() * PI / 180.0f),
                           -CMaths::Cos(pModelInfo->GetSteerAngle() * PI / 180.0f));

        vecRotAxis.Normalise();

        tempQuat.Set(&vecRotAxis, -RideAnimData.m_fBarSteerAngle);
        tempQuat.Get(tempMat.m_pRwMat);
        tempMat.Update();

        matrix.SetUnity();
        matrix *= tempMat;
        matrix.Translate(posn);
        matrix.UpdateRW();

        if (m_aBikeNodes[BIKE_HANDLEBARS])
        {
            matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_HANDLEBARS]), false);
            posn = matrix.GetTranslate();
            if (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED)
            {
                matrix.SetUnity();
                matrix *= tempMat;
                matrix.Translate(posn);
            }
            else
                matrix.SetTranslate(posn);
            matrix.UpdateRW();
        }
    }

    if (m_aBikeNodes[BIKE_SWINGARM])
    {
        float fRotateAng = -CMaths::ASin((m_aWheelSuspensionHeights[1] - m_aWheelOrigHeights[1]) / m_fSwingArmLength);
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_SWINGARM]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(fRotateAng, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_WHEEL_F]), false);
    posn.x = matrix.tx;
    posn.z = m_aWheelSuspensionHeights[0] - m_fForkZOffset;
    posn.y = 0.5f * (pColData->m_pLineArray[0].m_vecStart.y + pColData->m_pLineArray[1].m_vecStart.y) - m_fForkYOffset;
    posn.y -= (m_aWheelSuspensionHeights[0] - m_aWheelOrigHeights[0]) * m_fSteerAngleTan;

    if (m_nWheelStatus[0] == DT_WHEEL_BURST)
        matrix.SetRotate(m_aWheelPitchAngles[0], 0.0f, CMaths::Sin(m_aWheelPitchAngles[0]) * 0.05f);
    else
        matrix.SetRotateX(m_aWheelPitchAngles[0]);
    matrix.Translate(posn);
    matrix.UpdateRW();

    matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_MUDGUARD_F]), false);
    matrix.GetTranslate().x = posn.x;
    matrix.GetTranslate().y = posn.y;
    matrix.GetTranslate().z = posn.z;
    matrix.UpdateRW();

    matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_WHEEL_R]), false);
    posn = matrix.GetTranslate();
    if (m_nWheelStatus[1] == DT_WHEEL_BURST)
        matrix.SetRotate(m_aWheelPitchAngles[1], 0.0f, CMaths::Sin(m_aWheelPitchAngles[1]) * 0.07f);
    else
        matrix.SetRotateX(m_aWheelPitchAngles[1]);
    matrix.Translate(posn);
    matrix.UpdateRW();

    if (m_aBikeNodes[BIKE_CHASSIS])
    {
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_CHASSIS]), false);
        posn = matrix.GetTranslate();
        posn.z = colModel.GetBoundBoxMin().z * 0.9f * (1.0f - CMaths::Cos(RideAnimData.m_fLeanAngle));
        matrix.SetRotateX(CMaths::Abs(RideAnimData.m_fLeanAngle) * BIKE_LEAN_TO_PITCH_SCALE);
        matrix.RotateY(RideAnimData.m_fLeanAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
}

bool bTestDbg = true;
float fSteerAng1 = 1.0f;
float fSteerAng2 = 1.0f;
float fSteerAng3 = 1.0f;

void CBike::Render()
{
    Int32 alphaTestRef = 0;
    RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTIONREF, &alphaTestRef);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)1);

    DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 3000;

    CVehicle::Render();

    if (m_bLightOnFR)
    {
        CalculateLeanMatrix();
        DoHeadLightBeam(0, m_LeanMatrix, true);
    }

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)alphaTestRef);
}

int32 CBike::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    if (GetStatus() != STATUS_SIMPLE)
        m_nVehicleFlags.bVehicleColProcessed = true;

    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();
    int32 nNoOfCollisions = 0;  // const 0 from the start in the DWARF
    int32 nNoOfWheelCollisions = 0;

    float aOldWheelRatios[4] = {m_aWheelRatios[0], m_aWheelRatios[1], m_aWheelRatios[2], m_aWheelRatios[3]};

    if (m_nPhysicalFlags.bSkipLineCol || m_nPhysicalFlags.bHalfSpeedCollision || pEntity->GetIsTypePed())
        pColData->m_nNoOfLines = 0;

    nNoOfCollisions = CCollision::ProcessColModels(GetMatrix(), colModel, pEntity->GetMatrix(), pEntity->GetColModel(),
                                                   aColPoints, m_aWheelColPoints, m_aWheelRatios, false);

    if (pDriver && m_nTestPedCollision)
    {
        CColModel &pedCol = pDriver->GetColModel();
        static CColPoint aPedColPoints[32];
        int32 nNoPedCollisions = 0;

        if (pedCol.GetCollisionData()->m_nNoOfLines == 0)
        {
            CMatrix pedMatrix(GetMatrix());
            CVector vecSeatPos = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetFrontSeatPosn();
            vecSeatPos = Multiply3x3(GetMatrix(), vecSeatPos);
            pedMatrix.GetTranslate() += vecSeatPos;

            nNoPedCollisions = CCollision::ProcessColModels(pedMatrix, pDriver->GetColModel(), pEntity->GetMatrix(),
                                                            pEntity->GetColModel(), aPedColPoints, NULL, NULL, false);

            if (nNoPedCollisions > 0)
            {
                if (m_nTestPedCollision == 1)
                    m_nTestPedCollision = 0;
                else
                {
                    for (int32 i = 0; i < nNoPedCollisions && nNoOfCollisions < 31; i++)
                    {
                        if (aPedColPoints[i].GetPieceTypeA())
                        {
                            aColPoints[nNoOfCollisions] = aPedColPoints[i];
                            nNoOfCollisions++;
                        }
                    }
                }
            }
        }
    }

    if (pColData->m_nNoOfLines == 0)
        pColData->m_nNoOfLines = 4;
    else
    {
        for (int32 i = 0; i < 4; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && m_aWheelRatios[i] < aOldWheelRatios[i])
            {
                nNoOfWheelCollisions++;

                m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                // Vehicle first: the `||` is at column 38 (the inlined GetIsTypeVehicle is line 4526's)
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
            ((CPhysical *)pEntity)->AddCollisionRecord(this);

        if (nNoOfCollisions > 0 &&
            (pEntity->GetIsTypeBuilding() ||
             (pEntity->GetIsTypeObject() && ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass)))
            SetHasHitWall(true);
    }

    return nNoOfCollisions;
}

static TweakFloat BIKE_STEER_SMOOTH_RATE = 0.2f;

void CBike::ProcessControlInputs(uint8 CtrlNum)
{
    float fStoppieAngle = pBikeHandling->fStoppieBalancePoint - GetMatrix().GetForward().z;

    if (fStoppieAngle > 0.36f)
    {
        if (m_aWheelCounts[0] != 0.0f || m_aWheelCounts[1] != 0.0f || m_aWheelCounts[2] != 0.0f ||
            m_aWheelCounts[3] != 0.0f)
        {
            CEventKnockOffBike event(this, m_vecMoveSpeed, CVector(0.0f, 0.0f, 1.0f), 0.0f, 0.0f, WEAPONTYPE_FALL, 1, 0,
                                     NULL, true, false);
            if (pDriver)
                pDriver->GetPedIntelligence()->AddEvent(event, false);
            if (pPassengers[0])
                pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);
        }
    }
    else if (m_nVehicleFlags.bIsDrowning)
    {
        CVector vecNorm = -m_vecMoveSpeed;
        vecNorm.Normalise();
        CEventKnockOffBike event(this, m_vecMoveSpeed, vecNorm, m_fMass * m_vecMoveSpeed.Magnitude(), 0.0f,
                                 WEAPONTYPE_DROWNING, 0, 0, NULL, false, false);
        if (pDriver)
            pDriver->GetPedIntelligence()->AddEvent(event, false);
        if (pPassengers[0])
            pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);
    }

    float Forwardness = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());

    float fSpeed;

    if (CPad::GetPad(CtrlNum)->GetExitVehicle())
        SetIsHandbrakeOn(true);
    else
        SetIsHandbrakeOn(CPad::GetPad(CtrlNum)->GetHandBrake());

    fSteer += (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / 128.0f - fSteer) * BIKE_STEER_SMOOTH_RATE *
              CTimer::GetTimeStep();
    RideAnimData.m_fLeanFwd += (-CPad::GetPad(CtrlNum)->GetSteeringUpDown() / 128.0f - RideAnimData.m_fLeanFwd) *
                               BIKE_STEER_SMOOTH_RATE * CTimer::GetTimeStep();

    fSteer += GetNewSteeringAmt();

    fSteer = CMaths::Min(CMaths::Max(fSteer, -1.0f), 1.0f);
    RideAnimData.m_fLeanFwd = CMaths::Min(CMaths::Max(RideAnimData.m_fLeanFwd, -1.0f), 1.0f);

    fSpeed = (CPad::GetPad(CtrlNum)->GetAccelerate() - CPad::GetPad(CtrlNum)->GetBrake()) / 255.0f;

    if (fabsf(Forwardness) < 0.01f)
    {
        if (CPad::GetPad(CtrlNum)->GetAccelerate() > 150 && CPad::GetPad(CtrlNum)->GetBrake() > 150 &&
            GetVehicleType() != VEHICLE_TYPE_BMX)
        {
            SetGasPedal(CPad::GetPad(CtrlNum)->GetAccelerate() / 255.0f);
            SetBrakePedal(CPad::GetPad(CtrlNum)->GetBrake() / 255.0f);
            nBrakesOn = 1;
        }
        else
        {
            SetGasPedal(fSpeed);
            SetBrakePedal(0.0f);
        }
    }
    else if (Forwardness >= 0.0f)
    {
        if (fSpeed >= 0.0f)
        {
            SetGasPedal(fSpeed);
            SetBrakePedal(0.0f);
        }
        else
        {
            SetGasPedal(0.0f);
            SetBrakePedal(-fSpeed);
        }
    }
    else
    {
        if (fSpeed >= 0.0f)
        {
            SetGasPedal(0.0f);
            SetBrakePedal(fSpeed);
        }
        else
        {
            SetGasPedal(fSpeed);
            SetBrakePedal(0.0f);
        }
    }

    if (AutoPilot.RecordingNumber < 0 || CVehicleRecording::bUseCarAI[AutoPilot.RecordingNumber])
        SetSteerAngle(fSteer * (pHandling->fSteeringLock * PI / 180.0f));

    if (m_nVehicleFlags.bComedyControls)
    {
        if (CTimer::GetTimeInMilliseconds() % 16384 < 12288)
            SetGasPedal(1.0f);
        if ((CTimer::GetTimeInMilliseconds() / 1024 + 6) % 16 < 12)
            SetBrakePedal(0.0f);
        SetIsHandbrakeOn(false);

        if (CTimer::GetTimeInMilliseconds() & 2048)
            m_fSteerAngle += 0.08f;
        else
            m_fSteerAngle += -0.03f;
    }

    if (CPad::GetPad(0)->DisablePlayerControls && CGameLogic::SkipState != CGameLogic::SK_FADEOUT)
    {
        SetBrakePedal(1.0f);
        SetIsHandbrakeOn(true);
        SetGasPedal(0.0f);

        FindPlayerPed(-1)->KeepAreaAroundPlayerClear();

        float Speed = m_vecMoveSpeed.Magnitude();
        if (Speed > 0.28f)
            SetMoveSpeed(m_vecMoveSpeed * (0.28f / Speed));
    }
}

Bool8 CBike::GetAllWheelsOffGround()
{
    return m_nDriveWheelsOnGround == 0;
}

void CBike::DebugCode()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
}

void CBike::BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    m_vecMoveSpeed.z += 0.13f;

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    m_nHealth = 0.0f;
    DelayedExplosion = 0;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    KillPedsInVehicle();

    m_nVehicleFlags.bLightsOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bEngineOn = false;

    ChangeLawEnforcerState(false);

    CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_CAR, GetPosition(), 0, true, -1.0f, bInACutscene);

    CDarkel::RegisterCarBlownUpByPlayer(this, 0);
}

void CBike::RemoveRefsToVehicle(CEntity *pEntity)
{
    for (int32 i = 0; i < 4; i++)
    {
        if (m_aGroundPhysicalPtrs[i] == pEntity)
            m_aGroundPhysicalPtrs[i] = NULL;
    }
}

bool CBike::SetUpWheelColModel(CColModel *pColModel)
{
    CVector posn;
    RwFrame *pFrame;
    RwFrame *pParentFrame = m_aBikeNodes[BIKE_CHASSIS];
    RwMatrix tempNodeMatrx;
    CCollisionData *pColData = pColModel->GetCollisionData();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = GetColModel();

    pColModel->GetBoundSphere() = colModel.GetBoundSphere();
    pColModel->GetBoundBox() = colModel.GetBoundBox();

    pFrame = m_aBikeNodes[BIKE_WHEEL_F];

    tempNodeMatrx = *RwFrameGetMatrix(pFrame);
    pFrame = RwFrameGetParent(pFrame);
    while (pFrame)
    {
        RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);
        pFrame = RwFrameGetParent(pFrame);
        if (pFrame == pParentFrame)
            pFrame = NULL;
    }
    pColData->m_pSphereArray[0].Set(pModelInfo->m_wheelScale * 0.5f, *RwMatrixGetPos(&tempNodeMatrx),
                                    SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_FRONTLEFTWHEEL, 255);

    pFrame = m_aBikeNodes[BIKE_WHEEL_R];

    tempNodeMatrx = *RwFrameGetMatrix(pFrame);
    pFrame = RwFrameGetParent(pFrame);
    while (pFrame)
    {
        RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);
        pFrame = RwFrameGetParent(pFrame);
        if (pFrame == pParentFrame)
            pFrame = NULL;
    }
    pColData->m_pSphereArray[1].Set(pModelInfo->m_wheelScaleRear * 0.5f, *RwMatrixGetPos(&tempNodeMatrx),
                                    SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARLEFTWHEEL, 255);
    pColData->m_nNoOfSpheres = 2;
    return true;
}

float fBikeBurstForceMult = 0.02f;
float fBikeBurstFallSpeed = 0.3f;
float fBikeBurstFallSpeedPlayer = 0.55f;

bool CBike::BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
{
    if (m_nVehicleFlags.bTyresDontBurst || m_nPhysicalFlags.bRenderScorched)
        return false;

    switch (nWheelPieceType)
    {
    case COLPOINT_PIECETYPE_FRONTLEFTWHEEL:
        nWheelPieceType = 0;
        break;
    case COLPOINT_PIECETYPE_REARLEFTWHEEL:
        nWheelPieceType = 1;
        break;
    }

    bool bBurstTyre = false;
    if (m_nWheelStatus[nWheelPieceType] == DT_WHEEL_INTACT)
    {
        m_nWheelStatus[nWheelPieceType] = DT_WHEEL_BURST;

        m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TYRE_BURST, 0.0f);

        if (GetStatus() == STATUS_SIMPLE)
            CCarCtrl::SwitchVehicleToRealPhysics(this);

        if (bApplyForce)
        {
            ApplyMoveForce(CGeneral::GetRandomNumberInRange(-fBikeBurstForceMult, fBikeBurstForceMult) * m_fMass *
                           GetMatrix().GetRight());
            ApplyTurnForce(CGeneral::GetRandomNumberInRange(-fBikeBurstForceMult, fBikeBurstForceMult) * m_fTurnMass *
                               GetMatrix().GetRight(),
                           GetMatrix().GetForward());
        }
        bBurstTyre = true;
    }

    // original bug: the switch above made the wheel's piece type a wheel index (0 or 1), so the piece-type tests
    // below never pass for those wheels, and the rear wheel's names the front right one
    float fSpeed;
    if (pDriver &&
        ((nWheelPieceType == COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
          (m_aRatioHistory[0] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT)) ||
         (nWheelPieceType == COLPOINT_PIECETYPE_FRONTRIGHTWHEEL &&
          (m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[3] < BILLS_EXTENSION_LIMIT))) &&
        (fSpeed = m_vecMoveSpeed.Magnitude()) > fBikeBurstFallSpeed)
    {
        if (GetStatus() != STATUS_PLAYER || fSpeed > fBikeBurstFallSpeedPlayer)
        {
            if (nWheelPieceType == COLPOINT_PIECETYPE_FRONTLEFTWHEEL)
            {
                CEventKnockOffBike event(this, m_vecMoveSpeed, m_vecDamageNormal, 0.0f, 0.0f, WEAPONTYPE_RAMMEDBYCAR, 0,
                                         0, NULL, true, false);
                pDriver->GetPedIntelligence()->AddEvent(event, false);
                if (pPassengers[0])
                {
                    CEventKnockOffBike event(this, m_vecMoveSpeed, m_vecDamageNormal, 0.0f, 0.0f,
                                             WEAPONTYPE_RAMMEDBYCAR, 0, 0, NULL, false, false);
                    pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);
                }
            }
            else
            {
                ApplyTurnForce(2.0f * fBikeBurstForceMult * m_fTurnMass * GetMatrix().GetRight(),
                               GetMatrix().GetForward());
            }
        }
    }

    return bBurstTyre;
}

// DoBurstAndSoftGroundRatios's tweak constants (the DWARF's, Bike.cpp:5006-5014)
static TweakFloat BIKE_RATIO_BURST_MULT = 0.2f;
static TweakFloat BIKE_RATIO_SINK_IN_SAND = 0.25f;
static TweakFloat BIKE_RATIO_SINK_IN_SAND_OA1 = 0.15f;
static TweakFloat BIKE_RATIO_SINK_IN_SAND_OA2 = 0.1f;
static TweakFloat BIKE_RATIO_SAND_BOGDOWN_LIMIT = 0.3f;

static TweakFloat BIKE_RATIO_RAILTRACK_BUMP_MULT = 0.3f;
static TweakFloat BIKE_RATIO_RAILTRACK_BUMP_DIST = 1.5f;
static TweakFloat BIKE_RATIO_RAILTRACK_BUMP_DIST_SPEED = 0.3f;

void CBike::DoBurstAndSoftGroundRatios()
{
    int nWheelLine1 = 0, nWheelLine2 = 1;
    bool aWheelOk[4] = {true, true, true, true};

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    float fForwardSpeed = CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()));

    for (int32 i = 0; i < 2; i++)
    {
        if (i == 1)
        {
            nWheelLine1 = 2;
            nWheelLine2 = 3;
        }

        switch (m_nWheelStatus[i])
        {
        case DT_WHEEL_MISSING:
            m_aWheelRatios[nWheelLine1] = BILLS_EXTENSION_LIMIT;
            m_aWheelRatios[nWheelLine2] = BILLS_EXTENSION_LIMIT;
            aWheelOk[nWheelLine1] = false;
            aWheelOk[nWheelLine2] = false;
            break;
        case DT_WHEEL_BURST:
            if (CGeneral::GetRandomNumberInRange(0, (uint8)(fForwardSpeed * 40.0f) + 98) < 100)
            {
                float fWheelRatioAdd = BIKE_RATIO_BURST_MULT *
                                       (m_fLineLength[nWheelLine1] - m_fSuspensionLength[nWheelLine1]) /
                                       m_fLineLength[nWheelLine1];

                m_aWheelRatios[nWheelLine1] = CMaths::Min(m_aWheelRatios[nWheelLine1] + fWheelRatioAdd, 1.0f);
                m_aWheelRatios[nWheelLine2] = CMaths::Min(m_aWheelRatios[nWheelLine2] + fWheelRatioAdd, 1.0f);
            }
            aWheelOk[nWheelLine1] = false;
            aWheelOk[nWheelLine2] = false;
            break;
        default:
            if ((m_aWheelRatios[nWheelLine1] < BILLS_EXTENSION_LIMIT &&
                 m_aWheelColPoints[nWheelLine1].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
                (m_aWheelRatios[nWheelLine2] < BILLS_EXTENSION_LIMIT &&
                 m_aWheelColPoints[nWheelLine2].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK))
            {
                float fBumpAngle = BIKE_RATIO_RAILTRACK_BUMP_DIST / (pModelInfo->GetWheelScale(i == 0) * 0.5f);

                if (fForwardSpeed > BIKE_RATIO_RAILTRACK_BUMP_DIST_SPEED)
                    fBumpAngle *= fForwardSpeed / BIKE_RATIO_RAILTRACK_BUMP_DIST_SPEED;

                float fWheelAngleFrac = m_aWheelPitchAngles[i] / fBumpAngle;
                fWheelAngleFrac -= CMaths::Floor(fWheelAngleFrac);

                float fNewWheelAngleFrac =
                    (m_aWheelPitchAngles[i] + m_aWheelAngularVelocity[i] * CTimer::GetTimeStep()) / fBumpAngle;
                fNewWheelAngleFrac -= CMaths::Floor(fNewWheelAngleFrac);

                if ((m_aWheelAngularVelocity[i] > 0.0f && fNewWheelAngleFrac < fWheelAngleFrac) ||
                    (m_aWheelAngularVelocity[i] < 0.0f && fNewWheelAngleFrac > fWheelAngleFrac))
                {
                    float fWheelRatioAdd = BIKE_RATIO_RAILTRACK_BUMP_MULT *
                                           (m_fLineLength[nWheelLine1] - m_fSuspensionLength[nWheelLine1]) /
                                           m_fLineLength[nWheelLine1];

                    m_aWheelRatios[nWheelLine1] = CMaths::Max(m_aWheelRatios[nWheelLine1] - fWheelRatioAdd, 0.2f);
                    m_aWheelRatios[nWheelLine2] = CMaths::Max(m_aWheelRatios[nWheelLine2] - fWheelRatioAdd, 0.2f);
                }
                aWheelOk[nWheelLine1] = false;
                aWheelOk[nWheelLine2] = false;
            }
            break;
        }
    }

    for (int32 i = 0; i < 4; i++)
    {
        if (aWheelOk[i] && m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT &&
            g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[i].GetSurfaceTypeB()) == ADHESION_GROUP_SAND &&
            GetModelIndex() != MODEL_RHINO)
        {
            float fSinkRatio = BIKE_RATIO_SINK_IN_SAND;
            if (hFlagsLocal & HF_OFFROAD_ABILITIES_X2)
                fSinkRatio = BIKE_RATIO_SINK_IN_SAND_OA2;
            else if (hFlagsLocal & HF_OFFROAD_ABILITIES)
                fSinkRatio = BIKE_RATIO_SINK_IN_SAND_OA1;

            m_aWheelRatios[i] +=
                fSinkRatio *
                MAX(0.4f, 1.0f - 0.7f * fForwardSpeed / BIKE_RATIO_SAND_BOGDOWN_LIMIT - 0.7f * CWeather::WetRoads) *
                (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i];
            m_aWheelRatios[i] = MIN(m_aWheelRatios[i], BILLS_EXTENSION_LIMIT);
        }
    }
}

static TweakFloat BIKE_SAND_MOVERES_MULT = 0.02f;

void CBike::DoSoftGroundResistance(uint32 &nProcContFlags)
{
    if ((m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT &&
         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[0].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
        (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT &&
         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[1].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
        (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT &&
         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[2].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
        (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT &&
         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[3].GetSurfaceTypeB()) == ADHESION_GROUP_SAND))
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();
        if (GetGasPedal() > 0.3f)
        {
            if (vecThisSpeed.MagnitudeSqr() < 0.3f * 0.3f)
                nProcContFlags += 4;

            vecThisSpeed -= DotProduct(vecThisSpeed, GetMatrix().GetForward()) * GetMatrix().GetForward();
        }

        ApplyMoveForce(-BIKE_SAND_MOVERES_MULT * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);
    }
    else if ((m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT &&
              m_aWheelColPoints[0].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
             (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT &&
              m_aWheelColPoints[1].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
             (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT &&
              m_aWheelColPoints[2].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
             (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT &&
              m_aWheelColPoints[3].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK))
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();

        ApplyMoveForce(-CVehicle::ms_fRailTrackResistance * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);
    }
}

void CBike::Fix()
{
    m_nVehicleFlags.bIsDamaged = false;
    m_nBikeFlags.bEngineOnFire = false;

    m_nWheelStatus[0] = DT_WHEEL_INTACT;
    m_nWheelStatus[1] = DT_WHEEL_INTACT;
}

void CBike::SetupDamageAfterLoad()
{
}

void CBike::PlayCarHorn()
{
    UInt32 r;

    if (IsAlarmActivated())
        return;
    if (m_cHorn != 0)
        return;
    if (m_NoHornCount)
    {
        m_NoHornCount--;
        return;
    }

    m_NoHornCount = (CGeneral::GetRandomNumber() & 127) + 150;

    r = m_NoHornCount & 7;

    if (r < 2)
    {
        m_cHorn = 45;
    }
    else if (r < 4)
    {
        if (pDriver && AutoPilot.SlowingDownForCar)
            pDriver->Say(CONTEXT_GLOBAL_BLOCKED, 0, 1.0f, false, false, false);
        m_cHorn = 45;
    }
    else
    {
        if (pDriver)
            pDriver->Say(CONTEXT_GLOBAL_BLOCKED, 0, 1.0f, false, false, false);
    }
}

void CBike::PlayHornIfNecessary()
{
    if (AutoPilot.SlowingDownForPed || AutoPilot.SlowingDownForCar)
        PlayCarHorn();
}

void CBike::PlaceOnRoadProperly()
{
    CVector FrontPoint, RearPoint;
    CVector VecAlongLength, ResultCoors;
    float Elevation, SinElevation, CosElevation;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector Up, HighPoint;
    float CarLengthFront = GetColModel().GetBoundBoxMax().y;
    float CarLengthRear = -GetColModel().GetBoundBoxMin().y;

    VecAlongLength = GetMatrix().GetForward();

    RearPoint.x = GetPosition().x - VecAlongLength.x * CarLengthRear;
    RearPoint.y = GetPosition().y - VecAlongLength.y * CarLengthRear;

    FrontPoint.x = GetPosition().x + VecAlongLength.x * CarLengthFront;
    FrontPoint.y = GetPosition().y + VecAlongLength.y * CarLengthFront;

    FrontPoint.z = GetPosition().z - 5.0f;
    HighPoint = FrontPoint;
    HighPoint.z = GetPosition().z + 5.0f;

    if (CWorld::ProcessVerticalLine(HighPoint, FrontPoint.z, TestColPoint, TestEntity, true, false, false, false, false,
                                    false, NULL))
    {
        FrontPoint.z = TestColPoint.GetPosition().z;
        StoredCollPolys[0].lighting = TestColPoint.GetLightingB();
        pEntityWeAreOnForVisibilityCheck = TestEntity;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    else
    {
        FrontPoint.z = GetPosition().z;
    }

    RearPoint.z = GetPosition().z - 5.0f;
    HighPoint = RearPoint;
    HighPoint.z = GetPosition().z + 5.0f;

    if (CWorld::ProcessVerticalLine(HighPoint, RearPoint.z, TestColPoint, TestEntity, true, false, false, false, false,
                                    false, NULL))
    {
        RearPoint.z = TestColPoint.GetPosition().z;
        StoredCollPolys[1].lighting = TestColPoint.GetLightingB();
        pEntityWeAreOnForVisibilityCheck = TestEntity;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    else
    {
        RearPoint.z = GetPosition().z;
    }

    Elevation = CMaths::ATan((FrontPoint.z - RearPoint.z) / (CarLengthFront + CarLengthRear));
    CosElevation = CMaths::Cos(Elevation);
    SinElevation = CMaths::Sin(Elevation);

    GetMatrix().xx = (FrontPoint.y - RearPoint.y) / (CarLengthFront + CarLengthRear);
    GetMatrix().yx = -(FrontPoint.x - RearPoint.x) / (CarLengthFront + CarLengthRear);
    GetMatrix().zx = 0.0f;
    GetMatrix().xy = -CosElevation * GetMatrix().yx;
    GetMatrix().yy = CosElevation * GetMatrix().xx;
    GetMatrix().zy = SinElevation;

    Up = CrossProduct(GetMatrix().GetRight(), GetMatrix().GetForward());
    GetMatrix().xz = Up.x;
    GetMatrix().yz = Up.y;
    GetMatrix().zz = Up.z;

    ResultCoors = (FrontPoint + RearPoint) * 0.5f;

    ResultCoors.z += GetHeightAboveRoad();

    SetPosition(ResultCoors);
}

void CBike::CalculateLeanMatrix()
{
    if (m_bLeanMatrix)
        return;

    CMatrix matTemp;
    matTemp.SetRotateX(CMaths::Abs(RideAnimData.m_fLeanAngle) * BIKE_LEAN_TO_PITCH_SCALE);
    matTemp.RotateY(RideAnimData.m_fLeanAngle);
    m_LeanMatrix = GetMatrix();
    m_LeanMatrix *= matTemp;

    CVector vecDrop =
        GetMatrix().GetUp() * GetColModel().GetBoundBoxMin().z * (1.0f - CMaths::Cos(RideAnimData.m_fLeanAngle));
    m_LeanMatrix.tx += vecDrop.x;
    m_LeanMatrix.ty += vecDrop.y;
    m_LeanMatrix.tz += vecDrop.z;

    m_bLeanMatrix = true;
}

bool CBike::IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset)
{
    return true;
}

void CBike::GetCorrectedWorldDoorPosition(CVector &vecPosToRunTo, CVector vecAnimOffset, CVector vecSeatPos)
{
    CVector vecRight = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
    CVector vecUp = CrossProduct(vecRight, GetMatrix().GetForward());

    float fUpRight = DotProduct(GetMatrix().GetUp(), vecRight);
    CColModel &colModel = GetColModel();
    float fRightAdjust = 0.0f;
    if (colModel.GetBoundBoxMax().z > colModel.GetBoundBoxMax().x)
        fRightAdjust = colModel.GetBoundBoxMax().z - colModel.GetBoundBoxMax().x;

    vecPosToRunTo = CVector(0.0f, 0.0f, 0.0f);

    vecPosToRunTo += GetMatrix().GetForward() * (vecSeatPos.y - vecAnimOffset.y);

    vecPosToRunTo += vecRight * (vecSeatPos.x - vecAnimOffset.x + fUpRight * fRightAdjust);

    vecPosToRunTo += vecUp * (vecSeatPos.z - vecAnimOffset.z);

    vecPosToRunTo += GetPosition();
}

// ProcessRiderAnims's tweak constants (the DWARF's, Bike.cpp:5560-5573)
static TweakFloat PED_BIKE_FOOTDOWN_SPEED = 0.02f;
static TweakFloat PED_BIKE_HEAD_WOBBLE = 6.0f;
static TweakFloat PED_BIKE_BRAKELEANFWD = 0.1f;
static TweakFloat PED_BIKE_GASLEANBACK = -0.3f;
static TweakFloat PED_BIKE_WHEELIELEANFWD = 0.25f;

static TweakFloat PED_BIKE_SPINFALL_SPEED = 0.3f;

static TweakFloat PED_BIKE_LEANFWD_RATE = 0.89f;
static TweakFloat PED_BIKE_LEANLEFT_RATE = 0.86f;

static TweakFloat PED_BIKE_LEANBLENDLIMIT = 0.56f;
static TweakFloat PED_BIKE_FWDBLENDOUTSTART = 0.3f;
static TweakFloat PED_BIKE_MINBLENDSCALE = 0.01f;

void CBike::ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim)
{
    if (!m_nFlags.bOffscreen || GetStatus() == STATUS_PLAYER)
        ProcessRiderAnims(pPed, this, &RideAnimData, pBikeHandling, 0);
}

void CBike::ProcessRiderAnims(CPed *pPed, CVehicle *pVehicle, CRideAnimData *pRideData,
                              tBikeHandlingData *pBikeHandData, int16 nFlags)
{
    bool bIsPlayer = pPed->IsPlayer();

    CBike *pBike = NULL;
    CAutomobile *pCar = NULL;
    int16 nNumWheelsOnGround = 0;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        pBike = (CBike *)pVehicle;
        nNumWheelsOnGround = pBike->nNoOfContactWheels;
    }
    else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        pCar = (CAutomobile *)pVehicle;
        nNumWheelsOnGround = pCar->nNoOfContactWheels;
    }

    float fBlendMult = 1.0f, fForwardSpeed = 0.0f;
    float fReqLeanFwd = 0.0f, fReqLeanLeft = 0.0f;

    CAnimBlendAssociation *pAnimLeft;
    CAnimBlendAssociation *pAnimRight;
    CAnimBlendAssociation *pAnimStop;
    CAnimBlendAssociation *pAnimFwd;
    CAnimBlendAssociation *pAnimBack;
    CAnimBlendAssociation *pAnimWalkBack;
    CAnimBlendAssociation *pAnimDriveBy;

    pAnimLeft = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_LEFT);
    pAnimRight = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_RIGHT);
    pAnimStop = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_READY);
    if (bIsPlayer)
    {
        pAnimFwd = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_LEANF);
        pAnimBack = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_LEANB);
    }
    else
    {
        pAnimFwd = NULL;
        pAnimBack = NULL;
    }
    pAnimWalkBack = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_WALKBACK);
    pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_LHS);
    if (!pAnimDriveBy)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_RHS);
    if (!pAnimDriveBy)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_FORWARD);

    fForwardSpeed = DotProduct(pVehicle->m_vecMoveSpeed, pVehicle->GetMatrix().GetForward());

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && (pAnimWalkBack || pAnimDriveBy))
        ((CBike *)pVehicle)->m_nFixRightHand = 0;

    float fMaxSpinSpeed = (pPed->GetBikeRidingSkill() + 1.0f) * PED_BIKE_SPINFALL_SPEED;

    if (pVehicle->m_vecTurnSpeed.MagnitudeSqr() > fMaxSpinSpeed * fMaxSpinSpeed)
    {
        CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, CVector(0.0f, 0.0f, 1.0f), 0.0f, 0.0f,
                                 WEAPONTYPE_FALL, 2, 0, NULL, true, false);
        pPed->GetPedIntelligence()->AddEvent(event, false);
        if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0] != pPed)
        {
            CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, CVector(0.0f, 0.0f, 1.0f), 0.0f, 0.0f,
                                     WEAPONTYPE_FALL, 2, 0, NULL, false, false);
            pVehicle->pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);
        }
    }

    if (!pAnimDriveBy && CMaths::Abs(fForwardSpeed) < PED_BIKE_FOOTDOWN_SPEED)
    {
        if (pAnimStop == NULL || (pAnimStop->GetBlendAmount() < 1.0f && pAnimStop->GetBlendDelta() <= 0.0f))
            pAnimStop = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup,
                                                     ANIM_BIKE_READY, 2.0f);
    }
    else if (fForwardSpeed < 0.0f)
    {
        float fMaxReverseSpeedMult = (pPed->GetBikeRidingSkill() + 1.0f) * 3.5f;
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
            fMaxReverseSpeedMult *= 2.0f;

        fMaxReverseSpeedMult *= pVehicle->pHandling->Transmission.m_fMaxReverseVelocity;
        if (fForwardSpeed < fMaxReverseSpeedMult &&
            (nNumWheelsOnGround || (pVehicle->GetMatrix().GetUp().z < -0.5f &&
                                    CTimer::GetTimeInMilliseconds() - pVehicle->m_LastCollisionTime < 100)))
        {
            CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, CVector(0.0f, 0.0f, 1.0f), 0.0f, 0.0f,
                                     WEAPONTYPE_FALL, 2, 0, NULL, true, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0] != pPed)
            {
                CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, CVector(0.0f, 0.0f, 1.0f), 0.0f, 0.0f,
                                         WEAPONTYPE_FALL, 2, 0, NULL, false, false);
                pVehicle->pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);
            }
        }
        else if (pVehicle->GetGasPedal() < 0.0f &&
                 fForwardSpeed > pVehicle->pHandling->Transmission.m_fMaxReverseVelocity * 1.5)
        {
            if (pAnimWalkBack == NULL ||
                (pAnimWalkBack->GetBlendAmount() < 1.0f && pAnimWalkBack->GetBlendDelta() <= 0.0f))
                pAnimWalkBack = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup,
                                                             ANIM_BIKE_WALKBACK, 4.0f);
        }
        else
        {
            if (bIsPlayer && fForwardSpeed < pVehicle->pHandling->Transmission.m_fMaxReverseVelocity * 1.5)
                fReqLeanFwd = -1.0f;

            if (pAnimStop && pAnimStop->GetBlendDelta() >= 0.0f)
                pAnimStop->SetBlendDelta(-4.0f);
            if (pAnimWalkBack && pAnimWalkBack->GetBlendDelta() >= 0.0f)
                pAnimWalkBack->SetBlendDelta(-4.0f);
        }
    }
    else
    {
        if (pAnimStop && pAnimStop->GetBlendDelta() >= 0.0f)
            pAnimStop->SetBlendDelta(-4.0f);
        if (pAnimWalkBack && pAnimWalkBack->GetBlendDelta() >= 0.0f)
            pAnimWalkBack->SetBlendDelta(-4.0f);
    }

    if (pAnimStop)
        fBlendMult = 1.0f - MIN(pAnimStop->GetBlendAmount() +
                                    pAnimStop->GetBlendDelta() * CTimer::GetTimeStepInSecondsNonClipped(),
                                1.0f);
    else
        fBlendMult = 1.0f;

    if (pAnimDriveBy)
        fBlendMult -= MIN(fBlendMult, pAnimDriveBy->GetBlendAmount() +
                                          pAnimDriveBy->GetBlendDelta() * CTimer::GetTimeStepInSecondsNonClipped());

    if (pAnimWalkBack)
        fBlendMult -= MIN(fBlendMult, pAnimWalkBack->GetBlendAmount() +
                                          pAnimWalkBack->GetBlendDelta() * CTimer::GetTimeStepInSecondsNonClipped());

    fReqLeanLeft = pRideData->m_fLeanAngle / pBikeHandData->fFullAnimAngle;

    if (fReqLeanFwd == -1.0f)
        fReqLeanLeft = 0.0f;

    if (fReqLeanLeft > 1.0f)
        fReqLeanLeft = 1.0f;
    else if (fReqLeanLeft < -1.0f)
        fReqLeanLeft = -1.0f;

    float fLeanLeftRate_Timed = CMaths::Pow(PED_BIKE_LEANLEFT_RATE, CTimer::GetTimeStep());

    pRideData->m_fAnimLeanLeft =
        fReqLeanLeft * (1.0f - fLeanLeftRate_Timed) + pRideData->m_fAnimLeanLeft * fLeanLeftRate_Timed;

    if (!bIsPlayer || pVehicle->pPassengers[0] != NULL)
    {
        fReqLeanFwd = 0.0f;

        if (pBike)
            pBike->m_nBikeFlags.bWheelieForCamera = false;
    }
    else if (fReqLeanFwd > -1.0f)
    {
        fReqLeanFwd = pRideData->m_fLeanFwd;

        float fWheelieAngle = 1.0f;

        if (pBike)
        {
            pBike->m_nBikeFlags.bWheelieForCamera = false;

            if (pBike->m_aWheelCounts[0] <= 0.0f && pBike->m_aWheelCounts[1] <= 0.0f &&
                pBike->GetMatrix().GetForward().z > 0.0f &&
                (pBike->m_aWheelCounts[2] > 0.0f || pBike->m_aWheelCounts[3] > 0.0f))
            {
                fWheelieAngle = pBikeHandData->fWheelieBalancePoint - pBike->GetMatrix().GetForward().z;
                if (fWheelieAngle < 0.5f * pBikeHandData->fWheelieBalancePoint)
                    pBike->m_nBikeFlags.bWheelieForCamera = true;
            }
            else if (pBike->m_aWheelCounts[2] <= 0.0f && pBike->m_aWheelCounts[3] <= 0.0f &&
                     pBike->GetMatrix().GetForward().z < 0.0f &&
                     (pBike->m_aWheelCounts[0] > 0.0f || pBike->m_aWheelCounts[1] > 0.0f))
            {
                float fStoppieAngle = pBikeHandData->fStoppieBalancePoint - pBike->GetMatrix().GetForward().z;
                if (fStoppieAngle > 0.6f * pBikeHandData->fStoppieBalancePoint)
                    pBike->m_nBikeFlags.bWheelieForCamera = true;
            }
        }
        else if (pCar)
        {
            if (pCar->m_aWheelCounts[0] <= 0.0f && pCar->m_aWheelCounts[1] <= 0.0f &&
                pCar->GetMatrix().GetForward().z > 0.0f &&
                (pCar->m_aWheelCounts[2] > 0.0f || pCar->m_aWheelCounts[3] > 0.0f))
            {
                fWheelieAngle = pBikeHandData->fWheelieBalancePoint - pCar->GetMatrix().GetForward().z;
            }
        }

        if (fWheelieAngle < 0.15f)
            fReqLeanFwd = MAX(fReqLeanFwd, PED_BIKE_WHEELIELEANFWD);
        else if (pVehicle->m_fBrakePedal > 0.5f && fForwardSpeed > 0.01f)
            fReqLeanFwd = MAX(fReqLeanFwd, PED_BIKE_BRAKELEANFWD);
        else if (pVehicle->m_fGasPedal > 0.5f && fReqLeanFwd <= 0.0f &&
                 fForwardSpeed < 0.3f * pVehicle->pHandling->Transmission.m_fMaxFlatVelocity)
            fReqLeanFwd = MIN(fReqLeanFwd, PED_BIKE_GASLEANBACK);

        // leaning forwards fades out as the bike leans sideways, from the start to the blend limit
        if (CMaths::Abs(fReqLeanLeft) > PED_BIKE_FWDBLENDOUTSTART)
            fReqLeanFwd *= MAX(1.0f - (CMaths::Abs(fReqLeanLeft) - PED_BIKE_FWDBLENDOUTSTART) /
                                          (PED_BIKE_LEANBLENDLIMIT - PED_BIKE_FWDBLENDOUTSTART),
                               0.0f);
    }

    float fLeanFwdRate_Timed;
    if (bIsPlayer)
    {
        fLeanFwdRate_Timed = CMaths::Pow(PED_BIKE_LEANFWD_RATE, CTimer::GetTimeStep());
        pRideData->m_fAnimLeanFwd =
            fReqLeanFwd * (1.0f - fLeanFwdRate_Timed) + pRideData->m_fAnimLeanFwd * fLeanFwdRate_Timed;
    }
    else
        pRideData->m_fAnimLeanFwd = 0.0f;

    float fLeanFwdBlend, fLeanLeftBlend;
    if (CMaths::Abs(pRideData->m_fAnimLeanLeft) > PED_BIKE_LEANBLENDLIMIT || !bIsPlayer)
    {
        fLeanLeftBlend = 1.0f;
        fLeanFwdBlend = 0.0f;
    }
    else if (CMaths::Abs(pRideData->m_fAnimLeanFwd) > PED_BIKE_LEANBLENDLIMIT)
    {
        fLeanLeftBlend = 0.0f;
        fLeanFwdBlend = 1.0f;
    }
    else
    {
        fLeanFwdBlend = pRideData->m_fAnimLeanFwd;
        fLeanLeftBlend = pRideData->m_fAnimLeanLeft;
        float fTempTotal = CMaths::Sqrt(fLeanFwdBlend * fLeanFwdBlend + fLeanLeftBlend * fLeanLeftBlend);
        if (fTempTotal > PED_BIKE_MINBLENDSCALE)
        {
            fLeanFwdBlend = CMaths::Abs(fLeanFwdBlend / fTempTotal);
            fLeanLeftBlend = CMaths::Abs(fLeanLeftBlend / fTempTotal);
        }
        else
        {
            fLeanFwdBlend = CMaths::Abs(fLeanFwdBlend);
            fLeanLeftBlend = CMaths::Abs(fLeanLeftBlend);
        }
    }

    if (bIsPlayer)
    {
        if (!pAnimFwd)
            pAnimFwd =
                CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup, ANIM_BIKE_LEANF);
        if (!pAnimBack)
            pAnimBack =
                CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup, ANIM_BIKE_LEANB);

        if (pRideData->m_fAnimLeanFwd >= 0.0f)
        {
            pAnimFwd->SetBlendAmount(fBlendMult * fLeanFwdBlend);
            pAnimFwd->SetCurrentTime(pAnimFwd->GetTotalTime() * pRideData->m_fAnimLeanFwd);
            pAnimFwd->ClearFlag(ABA_FLAG_ISPLAYING);
            pAnimBack->SetBlendAmount(0.0f);
        }
        else
        {
            pAnimBack->SetBlendAmount(fBlendMult * fLeanFwdBlend);
            pAnimBack->SetCurrentTime(-(pAnimBack->GetTotalTime() * pRideData->m_fAnimLeanFwd));
            pAnimBack->ClearFlag(ABA_FLAG_ISPLAYING);
            pAnimFwd->SetBlendAmount(0.0f);
        }
    }

    if (!pAnimLeft)
        pAnimLeft = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup, ANIM_BIKE_LEFT);
    if (!pAnimRight)
        pAnimRight = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup, ANIM_BIKE_RIGHT);

    if (pRideData->m_fAnimLeanLeft >= 0.0f)
    {
        pAnimRight->SetBlendAmount(fBlendMult * fLeanLeftBlend);
        pAnimRight->SetCurrentTime(pAnimRight->GetTotalTime() * pRideData->m_fAnimLeanLeft);
        pAnimRight->ClearFlag(ABA_FLAG_ISPLAYING);
        pAnimLeft->SetBlendAmount(0.0f);
    }
    else
    {
        pAnimLeft->SetBlendAmount(fBlendMult * fLeanLeftBlend);
        pAnimLeft->SetCurrentTime(-(pAnimLeft->GetTotalTime() * pRideData->m_fAnimLeanLeft));
        pAnimLeft->ClearFlag(ABA_FLAG_ISPLAYING);
        pAnimRight->SetBlendAmount(0.0f);
    }

    if (fForwardSpeed > 0.3f)
    {
        RpHAnimBlendInterpFrame *iFrame = pPed->m_aPedFrames[PED_HEAD]->pStdKeyFrame;
        RtQuatRotate(&iFrame->q, &CPedIK::XaxisIK,
                     CGeneral::GetRandomNumberInRange(-PED_BIKE_HEAD_WOBBLE * fForwardSpeed,
                                                      PED_BIKE_HEAD_WOBBLE * fForwardSpeed),
                     rwCOMBINEPOSTCONCAT);
        RtQuatRotate(&iFrame->q, &CPedIK::YaxisIK,
                     CGeneral::GetRandomNumberInRange(-PED_BIKE_HEAD_WOBBLE * fForwardSpeed,
                                                      PED_BIKE_HEAD_WOBBLE * fForwardSpeed),
                     rwCOMBINEPOSTCONCAT);
        pPed->m_nPedFlags.bUpdateMatricesRequired = true;
    }
}

CVector vecBmxHandleBarPos(0.25f, 0.29f, 0.525f);
CVector vecMtbHandleBarPos(0.25f, 0.29f, 0.525f);
CVector vecChopperHandleBarPos(0.25f, 0.21f, 0.69f);
CVector vecTweakHandleBarPos(0.0f, -0.04f, 0.04f);
CVector vecTweakHandleBarPos2(-0.075f, -0.03f, 0.0f);

void CBike::FixHandsToBars(CPed *pPed)
{
    if (!m_nFixRightHand && !m_nFixLeftHand)
        return;

    CMatrix matTempBmx;
    CMatrix matRotBmx;

    if (m_aBikeNodes[BIKE_CHASSIS] == NULL)
        return;

    matRotBmx.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_CHASSIS]), false);
    matTempBmx = GetMatrix();
    matTempBmx *= matRotBmx;

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
    RwMatrix *pMatrix;
    int32 nBone;

    CVector vecBarPos =
        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_PEDARM_POSN);
    if (vecBarPos.x == 0.0f && vecBarPos.y == 0.0f && vecBarPos.z == 0.0f)
    {
        if (GetModelIndex() == MODEL_MTBIKE)
            vecBarPos = vecMtbHandleBarPos;
        else if (GetModelIndex() == MODEL_BIKE)
            vecBarPos = vecChopperHandleBarPos;
        else
            vecBarPos = vecBmxHandleBarPos;
    }
    else
    {
        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        CVector vecTweakHand = vecTweakHandleBarPos2;
        CMatrix matTempHand(pMatrix, false);
        vecTweakHand = Multiply3x3(matTempHand, vecTweakHand);
        vecTweakHand = Multiply3x3(vecTweakHand, matTempBmx);

        vecBarPos += vecTweakHand;
    }

    CVector vecTempPos;
    CVector vecDelta;

    if (m_nFixRightHand)
    {
        vecTempPos = matTempBmx * vecBarPos;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        vecDelta = vecTempPos - CVector(*RwMatrixGetPos(pMatrix));
        *(CVector *)&pMatrix->pos = CVector(*RwMatrixGetPos(pMatrix)) + vecDelta;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FINGERS);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        *(CVector *)&pMatrix->pos = vecDelta + CVector(*RwMatrixGetPos(pMatrix));

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FINGER01);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        *(CVector *)&pMatrix->pos = vecDelta + CVector(*RwMatrixGetPos(pMatrix));

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOREARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        *(CVector *)&pMatrix->pos = 0.667f * vecDelta + CVector(*RwMatrixGetPos(pMatrix));

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        *(CVector *)&pMatrix->pos = 0.333f * vecDelta + CVector(*RwMatrixGetPos(pMatrix));

        if (pPed->IsPlayer())
        {
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_BREAST);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            TestMatrix(pMatrix);
            *(CVector *)&pMatrix->pos = 0.333f * vecDelta + CVector(*RwMatrixGetPos(pMatrix));
        }
    }

    if (m_nFixLeftHand)
    {
        vecBarPos.x = -vecBarPos.x;
        vecTempPos = matTempBmx * vecBarPos;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        vecDelta = vecTempPos - CVector(*RwMatrixGetPos(pMatrix));
        *(CVector *)&pMatrix->pos = CVector(*RwMatrixGetPos(pMatrix)) + vecDelta;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FINGERS);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        *(CVector *)&pMatrix->pos = vecDelta + CVector(*RwMatrixGetPos(pMatrix));

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FINGER01);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        *(CVector *)&pMatrix->pos = vecDelta + CVector(*RwMatrixGetPos(pMatrix));

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOREARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        *(CVector *)&pMatrix->pos = 0.75f * vecDelta + CVector(*RwMatrixGetPos(pMatrix));

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        TestMatrix(pMatrix);
        *(CVector *)&pMatrix->pos = 0.4f * vecDelta + CVector(*RwMatrixGetPos(pMatrix));

        if (pPed->IsPlayer())
        {
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_BREAST);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            TestMatrix(pMatrix);
            *(CVector *)&pMatrix->pos = 0.4f * vecDelta + CVector(*RwMatrixGetPos(pMatrix));
        }
    }

    m_nFixLeftHand = 0;
    m_nFixRightHand = 0;
}

float CBike::FindWheelWidth(bool bRear)
{
    return 0.15f;
}
