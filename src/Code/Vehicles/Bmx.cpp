#include "Bmx.h"
#include "Automobile.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Control/cheat.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Collision/ColModel.h"
#include "../Maths/Maths.h"
#include "../Maths/Quaternion.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/HierarchyIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Core/Pad.h"
#include "../Core/player.h"
#include "../FrontEnd/WidgetHelpText.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Control/carai.h"
#include "../Control/carctrl.h"
#include "../Core/Physical.h"
#include <math.h>
#include "../Core/ModelIds.h"

// m_fControlPedaling: above BMX_PEDALING_SPRINT the bike is sprinting; the player's sprint starts it just above, and
// the sprint button held (or accelerating while tired) keeps it just below (names ours, not the original's
// (unconfirmed))
#define BMX_PEDALING_SPRINT 5.0f
#define BMX_PEDALING_SPRINT_START 5.0001f
#define BMX_PEDALING_SPRINT_READY 4.9f

static TweakFloat BMX_LEAN_TO_PITCH_SCALE = -0.05f;

CBmx::CBmx(int nModelIndex, UInt8 CreatedBy)
    : CBike(nModelIndex, CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    m_vehicleType = VEHICLE_TYPE_BMX;

    RideAnimData.m_animGroup = CAnimManager::GetAnimationBlock(pModelInfo->GetAnimFileIndex())->m_firstAssocGroup;

    if (RideAnimData.m_animGroup < ANIM_BMX_PED || RideAnimData.m_animGroup > ANIM_CHOPPA_PED)
        RideAnimData.m_animGroup = ANIM_BMX_PED;

    m_fControlJump = 0.0f;
    m_fControlPedaling = 0.0f;
    m_fSprintLeanAngle = 0.0f;
    m_fCrankAngle = 0.0f;
    m_fPedalAngleL = 0.0f;
    m_fPedalAngleR = 0.0f;

    m_nFixLeftHand = 0;
    m_nFixRightHand = 0;

    m_bIsFreewheeling = false;

    CVector posnF, posnR;
    RwFrame *pFrame;
    RwFrame *pParentFrame;
    RwMatrix tempNodeMatrx;

    pFrame = m_aBikeNodes[BMX_WHEEL_F];
    tempNodeMatrx = *RwFrameGetMatrix(pFrame);
    pParentFrame = RwFrameGetParent(pFrame);
    while (pParentFrame)
    {
        RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pParentFrame), rwCOMBINEPOSTCONCAT);
        pParentFrame = RwFrameGetParent(pParentFrame);
        if (pParentFrame == pFrame)
            pParentFrame = NULL;
    }
    posnF = CVector(*RwMatrixGetPos(&tempNodeMatrx));

    pFrame = m_aBikeNodes[BMX_WHEEL_R];
    tempNodeMatrx = *RwFrameGetMatrix(pFrame);
    pParentFrame = RwFrameGetParent(pFrame);
    while (pParentFrame)
    {
        RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pParentFrame), rwCOMBINEPOSTCONCAT);
        pParentFrame = RwFrameGetParent(pParentFrame);
        if (pParentFrame == pFrame)
            pParentFrame = NULL;
    }
    posnR = CVector(*RwMatrixGetPos(&tempNodeMatrx));

    m_fMidWheelDistY = posnF.y - posnR.y;

    m_fMidWheelFracY = posnF.y / m_fMidWheelDistY;
}

CBmx::~CBmx()
{
    m_VehicleAudioEntity.Terminate();
}

// Defined where the DWARF's decl_line puts them (after the destructor): the data sections' order follows.
static float fHackedBunnyHopTimer;

float BMX_SPRINT_LEANSTART = PI / 2.0f;
float BMX_SPRINT_LEANMULT = 0.3f;
float BMX_PEDAL_LEANSTART = 0.0f;
float BMX_PEDAL_LEANMULT = 0.07f;
float MTB_SPRINT_LEANMULT = 0.087f;
float MTB_PEDAL_LEANMULT = 0.02f;

void CBmx::ProcessControl()
{
    CBike::ProcessControl();

    if (GetWasPostponed())
        return;

    fHackedBunnyHopTimer = (((fHackedBunnyHopTimer - CTimer::GetTimeStepInSeconds())) < 0.5f
                                ? ((fHackedBunnyHopTimer - CTimer::GetTimeStepInSeconds()))
                                : 0.5f) < 0.0f
                               ? 0.0f
                               : (((fHackedBunnyHopTimer - CTimer::GetTimeStepInSeconds())) < 0.5f
                                      ? ((fHackedBunnyHopTimer - CTimer::GetTimeStepInSeconds()))
                                      : 0.5f);

    if (GetStatus() == STATUS_PLAYER && pDriver)
    {
        CAnimBlendAssociation *pAnimSprint =
            RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_SPRINT);
        if (pAnimSprint && pAnimSprint->GetBlendAmount() > 0.01f)
        {
            float fSprintMult = BMX_SPRINT_LEANMULT;
            if (GetModelIndex() == MODEL_MTBIKE)
                fSprintMult = MTB_SPRINT_LEANMULT;

            m_fSprintLeanAngle =
                pAnimSprint->GetBlendAmount() * fSprintMult *
                CMaths::Sin(BMX_SPRINT_LEANSTART + pAnimSprint->GetCurrentTime() * TWOPI / pAnimSprint->GetTotalTime());
        }
        else
        {
            float fPedalLeanMult = BMX_PEDAL_LEANMULT;
            if (GetModelIndex() == MODEL_MTBIKE)
                fPedalLeanMult = MTB_PEDAL_LEANMULT;

            pAnimSprint = RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_PEDAL);
            if (pAnimSprint && pAnimSprint->GetBlendAmount() > 0.01f)
                RideAnimData.m_fLeanAngle += fPedalLeanMult * pAnimSprint->GetBlendAmount() *
                                             CMaths::Sin(BMX_PEDAL_LEANSTART + pAnimSprint->GetCurrentTime() * TWOPI /
                                                                                   pAnimSprint->GetTotalTime());

            m_fSprintLeanAngle *= 0.95f;
        }
    }
}

static TweakFloat BMX_INAIR_ROTF = 0.002f;
static TweakFloat BMX_INAIR_ROTLIM = 0.04f;
static TweakFloat BMX_SPRINT_BOOST = 0.25f;
static TweakFloat BMX_SPRINT_TIRED_RELEASESUB = 0.4f;
static TweakFloat BMX_SPRINT_START_THRESHHOLD = 1.2f;
static TweakFloat BMX_SPRINT_AI_SPRINTINGSUB = 0.02f;
static TweakFloat BMX_SPRINT_AI_RECOVERINGSUB = 0.01f;

bool CBmx::ProcessAI(uint32 &nProcContFlags)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    AutoPilot.SlowingDownForCar = false;
    AutoPilot.SlowingDownForPed = false;

    m_bIsFreewheeling = false;

    switch (GetStatus())
    {
    case STATUS_PLAYER:
        nProcContFlags += 2;
        m_nBikeFlags.bGettingPickedUp = false;

        if (pDriver && pDriver->IsPlayer())
        {
            ProcessControlInputs(pDriver->GetPedType());

            CPad *pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();
            CPlayerPed *pPlayerPed = (CPlayerPed *)pDriver;

            float fLeanForce = 0.0f;
            if (RideAnimData.m_fLeanFwd < 0.0f)
            {
                m_vecCOM.y = pHandling->CentreOfMass.y + RideAnimData.m_fLeanFwd * pBikeHandling->fLeanBakCOMMult;

                if ((GetBrakePedal() == 0.0f && !GetIsHandbrakeOn()) || nNoOfContactWheels == 0)
                {
                    if (GetModelIndex() == MODEL_SANCHEZ)
                        fLeanForce = (0.3f + 0.7f * GetGasPedal()) * RideAnimData.m_fLeanFwd * m_fTurnMass *
                                     pBikeHandling->fLeanBakForceMult * MIN(m_vecMoveSpeed.Magnitude(), 0.1f);
                    else
                        fLeanForce = (0.5f + 0.5f * GetGasPedal()) * RideAnimData.m_fLeanFwd * m_fTurnMass *
                                     pBikeHandling->fLeanBakForceMult * MIN(m_vecMoveSpeed.Magnitude(), 0.1f);

                    ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }
            else
            {
                m_vecCOM.y = pHandling->CentreOfMass.y + RideAnimData.m_fLeanFwd * pBikeHandling->fLeanFwdCOMMult;

                if (GetBrakePedal() < 0.0f || nNoOfContactWheels == 0)
                {
                    fLeanForce = RideAnimData.m_fLeanFwd * m_fTurnMass * pBikeHandling->fLeanFwdForceMult *
                                 MIN(m_vecMoveSpeed.Magnitude(), 0.1f);
                    ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }

            PruneReferences();

            if (GetStatus() == STATUS_PLAYER)
                DoDriveByShootings();

            DoSoftGroundResistance(nProcContFlags);

            if (m_aWheelRatios[0] == BILLS_EXTENSION_LIMIT && m_aWheelRatios[1] == BILLS_EXTENSION_LIMIT &&
                m_aWheelRatios[2] == BILLS_EXTENSION_LIMIT && m_aWheelRatios[3] == BILLS_EXTENSION_LIMIT)
            {
                float fZRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetUp());
                if ((fZRotSpeed < BMX_INAIR_ROTLIM && pPad->GetSteeringLeftRight() < 0) ||
                    (fZRotSpeed > -BMX_INAIR_ROTLIM && pPad->GetSteeringLeftRight() > 0))
                    ApplyTurnForce(pPad->GetSteeringLeftRight() / 128.0f * CTimer::GetTimeStep() * BMX_INAIR_ROTF *
                                       m_fTurnMass * GetMatrix().GetRight(),
                                   GetMatrix().GetForward());
            }

            if (fHackedBunnyHopTimer == 0.0f)
                ProcessBunnyHop();

            if (fabsf(m_fSteerAngle) < 0.0001f)
                m_fSteerAngle = 0.0f;

            bool bSprint = false;
            if (pPlayerPed->GetPadFromPlayer()->GetAccelerate() && m_fSteerAngle == 0.0f)
                bSprint = true;

            CAnimBlendAssociation *pAnimSprint =
                RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_SPRINT);
            if (pPlayerPed->ControlButtonSprint(SPRINT_ON_BMX) > BMX_SPRINT_START_THRESHHOLD ||
                (pPlayerPed->GetButtonSprintResults(SPRINT_ON_BMX) > 1.0f && pAnimSprint &&
                 pAnimSprint->GetBlendAmount() > 0.5f))
            {
                m_nBikeFlags.bPlayerBoost = true;
                m_fControlPedaling = pPlayerPed->GetPlayerData()->m_fSprintControlCounter;
            }
            else if (bSprint)
            {
                m_nBikeFlags.bPlayerBoost = true;
                m_fControlPedaling = BMX_PEDALING_SPRINT_START;
            }
            else
            {
                pPlayerPed->HandleSprintEnergy(false,
                                               CMaths::Max(0.5f, 1.0f + 0.5f * (pPad->GetAccelerate() / -255.0f)));
                if (pPlayerPed->GetButtonSprintResults(SPRINT_ON_BMX) > 0.0f)
                {
                    m_fControlPedaling = BMX_PEDALING_SPRINT_READY;
                    if (GetGasPedal() == 0.0f && GetBrakePedal() == 0.0f)
                        SetGasPedal(1.0f);
                }
                else if (pPlayerPed->GetPlayerData()->m_fSprintEnergy < 0.0f)
                {
                    if (pPad->GetAccelerateJustDown())
                        m_fControlPedaling = BMX_PEDALING_SPRINT_READY;
                    else
                        m_fControlPedaling = CMaths::Max(0.0f, m_fControlPedaling - BMX_SPRINT_TIRED_RELEASESUB);
                }
                else
                    m_fControlPedaling = 0.0f;
            }

            CStats::UpdateStatsWhenCycling(m_nBikeFlags.bPlayerBoost, this);

            // a bomb fitted but not yet armed (1 timed, 2 on ignition): CAutomobile's ProcessControl arms them as 4 and 5
            if (BombOnBoard == 1 || BombOnBoard == 2)
            {
                if (CPad::GetPad(0)->UseBomb())
                    ActivateBomb();
            }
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
            ProcessWheelRotation(WS_ROLLING, GetMatrix().GetForward(), m_vecMoveSpeed, 0.5f * pModelInfo->m_wheelScale);
        m_aWheelPitchAngles[1] += ProcessWheelRotation(WS_ROLLING, GetMatrix().GetForward(), m_vecMoveSpeed,
                                                       0.5f * pModelInfo->m_wheelScaleRear);

        PlayHornIfNecessary();
        ReduceHornCounter();
        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;
        m_nBikeFlags.bWheelieForCamera = false;
        m_fControlPedaling = 0.0f;
        break;
    case STATUS_PHYSICS:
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

        if (m_fControlPedaling > 0.0f)
        {
            if (m_fControlPedaling > BMX_PEDALING_SPRINT)
                m_fControlPedaling -= CTimer::GetTimeStep() * BMX_SPRINT_AI_SPRINTINGSUB;
            else if (m_nVehicleFlags.bUseCarCheats)
                m_fControlPedaling -= CTimer::GetTimeStep() * BMX_SPRINT_AI_SPRINTINGSUB;
            else
                m_fControlPedaling -= CTimer::GetTimeStep() * BMX_SPRINT_AI_RECOVERINGSUB;

            if (m_fControlPedaling < 0.0f)
                m_fControlPedaling = 0.0f;
        }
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
        m_fControlPedaling = 0.0f;

        if (m_nVehicleFlags.bIsBeingCarJacked)
        {
            SetGasPedal(0.0f);
            SetBrakePedal(1.0f);
            SetIsHandbrakeOn(true);
        }
        break;
    case STATUS_PLAYER_DISABLED:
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
        m_fControlPedaling = 0.0f;
        break;
    case STATUS_WRECKED:
        SetBrakePedal(0.05f);
        SetIsHandbrakeOn(true);
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);
        m_cHorn = 0;
        m_nBikeFlags.bWheelieForCamera = false;
        m_fControlPedaling = 0.0f;

        RideAnimData.m_fAnimLeanLeft = 0.0f;
        RideAnimData.m_fAnimLeanFwd = 0.0f;
        break;
    }

    CAnimBlendAssociation *pAnimLean = NULL;
    CAnimBlendAssociation *pAnimDriveBy = NULL;

    if (pDriver)
    {
        pAnimLean = RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_LEANF);
        if (!pAnimLean || pAnimLean->GetBlendAmount() < 0.5f)
            pAnimLean = RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_LEANB);

        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_DRIVEBY_LHS);
        if (!pAnimDriveBy || pAnimDriveBy->GetBlendAmount() < 0.5f)
            pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_DRIVEBY_RHS);
        if (!pAnimDriveBy || pAnimDriveBy->GetBlendAmount() < 0.5f)
            pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_DRIVEBY_FORWARD);
    }

    if ((pAnimLean && pAnimLean->GetBlendAmount() > 0.5f) || (pAnimDriveBy && pAnimDriveBy->GetBlendAmount() > 0.5f))
    {
        SetGasPedal(0.0f);

        if (!GetIsHandbrakeOn() &&
            (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT ||
             m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT))
            m_bIsFreewheeling = true;
    }
    else if (m_fControlPedaling > BMX_PEDALING_SPRINT &&
             (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT))
    {
        float fBoostPercentage =
            DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) / pHandling->Transmission.m_fMaxFlatVelocity * -1.5f +
            2.4f;
        if (fBoostPercentage > 2.0f)
            fBoostPercentage = 2.0f;
        else if (fBoostPercentage < 0.0f)
            fBoostPercentage = 0.0f;

        if (GetStatus() == STATUS_PLAYER)
            fBoostPercentage *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BMX_SPRINT_SPEED);
        else if (m_nVehicleFlags.bUseCarCheats)
            fBoostPercentage *= 1.25f;

        ApplyMoveForce(fBoostPercentage * BMX_SPRINT_BOOST * m_fMass * 0.008f * CTimer::GetTimeStep() *
                       GetMatrix().GetForward());
    }

    return true;
}

static TweakFloat BMX_PEDAL_BLENDOUTLIMIT = 0.4f;
static TweakFloat BMX_PEDAL_BLENDOUTLIMIT_SPRINT = 0.7f;
static TweakFloat BMX_PEDAL_BLENDOUTLEAN = 0.95f;
static TweakFloat BMX_PEDAL_SPEEDLOWLIM = 0.01f;

static TweakFloat BMX_PEDAL_ANIMSPEEDMULT = 3.0f;
static TweakFloat BMX_PEDAL_SPRINTSPEEDLIMIT = 2.5f;
static TweakFloat MTB_PEDAL_ANIMSPEEDMULT = 5.0f;
static TweakFloat MTB_PEDAL_SPRINTSPEEDLIMIT = 2.0f;

static TweakFloat BMX_CRANK_PEDALSTARTPOS = 0.0f;
static TweakFloat BMX_CRANK_TURNLEFTPOS = PI;
static TweakFloat BMX_CRANK_TURNRIGHTPOS = 0.0f;
static TweakFloat BMX_CRANK_BUNNYHOPPOS = PI / 2.0f;
static TweakFloat BMX_CRANK_RETURNRATE = 0.97f;

void CBmx::ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim)
{
    if (m_nFlags.bOffscreen && (pPed == NULL || pPed->IsPlayer() != true))
        return;

    m_nFixLeftHand = true;
    m_nFixRightHand = true;

    CAnimBlendAssociation *pAnimHop = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_BUNNYHOP);
    if (pAnimHop)
    {
        m_fCrankAngle =
            pAnimHop->GetBlendAmount() * BMX_CRANK_BUNNYHOPPOS + (1.0f - pAnimHop->GetBlendAmount()) * m_fCrankAngle;
        m_fPedalAngleL = -m_fCrankAngle;
        m_fPedalAngleR = -m_fCrankAngle;
        return;
    }
    if (pPed->GetPlayerData())
        pPed->SetMoveState(PEDMOVE_NONE);

    float fForwardSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
    CAnimBlendAssociation *pAnimPedal = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_PEDAL);
    CAnimBlendAssociation *pAnimSprint = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_SPRINT);
    CAnimBlendAssociation *pAnimLeanLeft = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_LEFT);
    CAnimBlendAssociation *pAnimLeanRight =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_RIGHT);
    CAnimBlendAssociation *pAnimLeanFwd = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_LEANF);
    CAnimBlendAssociation *pAnimDriveBy =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_LHS);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_RHS);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_FORWARD);

    float fLeanBlendLimit;
    fLeanBlendLimit =
        m_fControlPedaling > BMX_PEDALING_SPRINT ? BMX_PEDAL_BLENDOUTLIMIT_SPRINT : BMX_PEDAL_BLENDOUTLIMIT;

    if (CMaths::Abs(RideAnimData.m_fLeanAngle) < fLeanBlendLimit && RideAnimData.m_fLeanFwd < fLeanBlendLimit &&
        fForwardSpeed > BMX_PEDAL_SPEEDLOWLIM && pAnimDriveBy == NULL)
    {
        float fPedalSpeed;
        float fSprintSpeedMax = BMX_PEDAL_SPRINTSPEEDLIMIT;
        if (GetModelIndex() == MODEL_MTBIKE)
        {
            fSprintSpeedMax = MTB_PEDAL_SPRINTSPEEDLIMIT;
            if (m_nCurrentGear == 0)
                fPedalSpeed = 0.0f;
            else
                fPedalSpeed = fForwardSpeed * MTB_PEDAL_ANIMSPEEDMULT /
                              (pHandling->Transmission.m_fMaxFlatVelocity * m_nCurrentGear - 0.25f);
        }
        else
        {
            fPedalSpeed = fForwardSpeed * BMX_PEDAL_ANIMSPEEDMULT;
        }

        bool bJustBlendedAnim;
        if (m_fControlPedaling > BMX_PEDALING_SPRINT && fPedalSpeed < fSprintSpeedMax)
        {
            if (pAnimSprint == NULL || (pAnimSprint->GetBlendAmount() < 1.0f && pAnimSprint->GetBlendDelta() <= 0.0f))
            {
                pAnimSprint = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, RideAnimData.m_animGroup,
                                                           ANIM_BIKE_SPRINT, 4.0f);
                bJustBlendedAnim = true;
            }
            else
            {
                bJustBlendedAnim = false;
            }

            pAnimSprint->SetFlag(ABA_FLAG_ISPLAYING);
            if (pAnimPedal)
            {
                pAnimPedal->SetFlag(ABA_FLAG_ISPLAYING);
                pAnimPedal->SetSpeed(fPedalSpeed);
            }
            else
            {
                pAnimSprint->SetSpeed(fPedalSpeed);
                pAnimPedal = pAnimSprint;
            }
        }
        else if (m_fControlPedaling > 0.0f || GetGasPedal() != 0.0f || GetStatus() == STATUS_SIMPLE)
        {
            if (pAnimPedal == NULL || (pAnimPedal->GetBlendAmount() < 1.0f && pAnimPedal->GetBlendDelta() <= 0.0f))
            {
                pAnimPedal = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, RideAnimData.m_animGroup,
                                                          ANIM_BIKE_PEDAL, 4.0f);
                bJustBlendedAnim = true;
            }
            else
            {
                bJustBlendedAnim = false;
            }

            pAnimPedal->SetFlag(ABA_FLAG_ISPLAYING);
            pAnimPedal->SetSpeed(fPedalSpeed);
        }
        else
        {
            if (pAnimPedal == NULL || (pAnimPedal->GetBlendAmount() < 1.0f && pAnimPedal->GetBlendDelta() <= 0.0f))
            {
                pAnimPedal = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, RideAnimData.m_animGroup,
                                                          ANIM_BIKE_PEDAL, 4.0f);
                bJustBlendedAnim = true;
            }
            else
            {
                bJustBlendedAnim = false;
            }

            pAnimPedal->ClearFlag(ABA_FLAG_ISPLAYING);

            if (!GetIsHandbrakeOn() &&
                (m_aRatioHistory[0] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT ||
                 m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[3] < BILLS_EXTENSION_LIMIT))
                m_bIsFreewheeling = true;
        }

        if (pAnimPedal)
        {
            float fDesiredCrankAngle;
            if (bJustBlendedAnim)
            {
                if (pAnimLeanLeft && pAnimLeanLeft->GetBlendAmount() > 0.5f)
                    fDesiredCrankAngle = BMX_CRANK_TURNLEFTPOS;
                else if (pAnimLeanRight && pAnimLeanRight->GetBlendAmount() > 0.5f)
                    fDesiredCrankAngle = BMX_CRANK_TURNRIGHTPOS;
                else if (pAnimLeanFwd && pAnimLeanFwd->GetBlendAmount() > 0.5f)
                    fDesiredCrankAngle = BMX_CRANK_BUNNYHOPPOS;
                else
                    bJustBlendedAnim = false;
            }

            if (bJustBlendedAnim)
            {
                fDesiredCrankAngle = (BMX_CRANK_PEDALSTARTPOS - fDesiredCrankAngle) / TWOPI;
                if (fDesiredCrankAngle < 0.0f)
                    fDesiredCrankAngle += 1.0f;

                pAnimPedal->SetCurrentTime(pAnimPedal->GetTotalTime() * fDesiredCrankAngle);
            }
            else
            {
                fDesiredCrankAngle =
                    pAnimPedal->GetCurrentTime() * -TWOPI / pAnimPedal->GetTotalTime() + BMX_CRANK_PEDALSTARTPOS;
            }
            m_fCrankAngle = fDesiredCrankAngle;
        }
        else
        {
            m_fCrankAngle *= CMaths::Pow(BMX_CRANK_RETURNRATE, CTimer::GetTimeStep());
        }

        if (CMaths::Abs(RideAnimData.m_fAnimLeanLeft) > 0.05f || CMaths::Abs(RideAnimData.m_fAnimLeanFwd) > 0.05f)
        {
            RideAnimData.m_fAnimLeanLeft *= BMX_PEDAL_BLENDOUTLEAN;
            RideAnimData.m_fAnimLeanFwd *= BMX_PEDAL_BLENDOUTLEAN;
        }
    }
    else
    {
        if ((pAnimPedal && pAnimPedal->GetBlendDelta() >= 0.0f && pAnimPedal->GetBlendAmount() > 0.0f) ||
            (pAnimSprint && pAnimSprint->GetBlendDelta() >= 0.0f && pAnimSprint->GetBlendAmount() > 0.0f))
        {
            if (pAnimPedal)
            {
                pAnimPedal->SetBlendDelta(-8.0f);
                pAnimPedal->ClearFlag(ABA_FLAG_ISPLAYING);
            }

            if (pAnimSprint)
            {
                pAnimSprint->SetBlendDelta(-8.0f);
                pAnimSprint->ClearFlag(ABA_FLAG_ISPLAYING);
            }

            RideAnimData.m_fAnimLeanLeft *= BMX_PEDAL_BLENDOUTLEAN;
            RideAnimData.m_fAnimLeanFwd *= BMX_PEDAL_BLENDOUTLEAN;
        }
        else
        {
            CBike::ProcessRiderAnims(pPed, this, &RideAnimData, pBikeHandling, 0);
        }

        if (pAnimPedal || pAnimSprint)
        {
            if (pAnimPedal == NULL)
                pAnimPedal = pAnimSprint;

            m_fCrankAngle =
                pAnimPedal->GetCurrentTime() * -TWOPI / pAnimPedal->GetTotalTime() + BMX_CRANK_PEDALSTARTPOS;
        }
        else
        {
            m_fCrankAngle = 0.0f;
        }

        if (pAnimLeanLeft && pAnimLeanLeft->GetBlendAmount() > 0.1f)
        {
            m_fCrankAngle = pAnimLeanLeft->GetBlendAmount() * BMX_CRANK_TURNLEFTPOS +
                            m_fCrankAngle * (1.0f - pAnimLeanLeft->GetBlendAmount());
            m_bIsFreewheeling = true;
        }
        else if (pAnimLeanRight && pAnimLeanRight->GetBlendAmount() > 0.1f)
        {
            m_fCrankAngle = pAnimLeanRight->GetBlendAmount() * BMX_CRANK_TURNRIGHTPOS +
                            (1.0f - pAnimLeanRight->GetBlendAmount()) * m_fCrankAngle;
            m_bIsFreewheeling = true;
        }
        else if (pAnimLeanFwd && pAnimLeanFwd->GetBlendAmount() > 0.1f)
        {
            m_fCrankAngle = pAnimLeanFwd->GetBlendAmount() * BMX_CRANK_BUNNYHOPPOS +
                            (1.0f - pAnimLeanFwd->GetBlendAmount()) * m_fCrankAngle;
        }
        else
        {
            m_fCrankAngle = CMaths::Pow(BMX_CRANK_RETURNRATE, CTimer::GetTimeStep()) * m_fCrankAngle;
        }

        if (pAnimDriveBy)
        {
            m_nFixRightHand = false;
            m_bIsFreewheeling = true;
        }
    }

    if (pPed->IsPlayer() == true)
    {
        m_nBikeFlags.bWheelieForCamera = false;
        float fWheelieAngle = 1.0f;

        if (!(m_aWheelCounts[0] > 0.0f) && !(m_aWheelCounts[1] > 0.0f) && GetMatrix().GetForward().z > 0.0f &&
            (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0f))
        {
            fWheelieAngle = pBikeHandling->fWheelieBalancePoint - GetMatrix().GetForward().z;
            if (fWheelieAngle < pBikeHandling->fWheelieBalancePoint * 0.5f)
                m_nBikeFlags.bWheelieForCamera = true;
        }
        else if (!(m_aWheelCounts[2] > 0.0f) && !(m_aWheelCounts[3] > 0.0f) && GetMatrix().GetForward().z < 0.0f &&
                 (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f))
        {
            float fStoppieAngle = pBikeHandling->fStoppieBalancePoint - GetMatrix().GetForward().z;
            if (fStoppieAngle > pBikeHandling->fStoppieBalancePoint * 0.6f)
                m_nBikeFlags.bWheelieForCamera = true;
        }
    }

    m_fPedalAngleL = -m_fCrankAngle;
    m_fPedalAngleR = -m_fCrankAngle;
}

static TweakFloat MAX_JUMP_CONTROL = 25.0f;
static TweakFloat MAX_CROUCH_ANIM_POS = 0.2f;
static TweakFloat BMX_BUNNYHOP_FORCE = 0.06f;
static TweakFloat BMX_BUNNYHOP_TURNF = 0.01f;

static TweakFloat BMX_BUNNYHOP_JUMPPLAYSPEED = 1.5f;

void CBmx::ProcessBunnyHop()
{
    CAnimBlendAssociation *pAnimHop = NULL;
    if (pDriver)
        pAnimHop = RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_BUNNYHOP);

    if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer() == true)
    {
        CPad *pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

        if (m_fControlJump == 0.0f && pPad->GetBunnyHopDown() == true)
        {
            m_fControlJump += CTimer::GetTimeStep();
            pAnimHop = CAnimManager::BlendAnimation((RpClump *)pDriver->m_pRwObject, RideAnimData.m_animGroup,
                                                    ANIM_BIKE_BUNNYHOP, 8.0f);
            pAnimHop->SetCurrentTime(0.0f);
            pAnimHop->ClearFlag(ABA_FLAG_ISPLAYING);
        }

        bool bPerformJump = pPad->GetBunnyHop();
        if (m_fControlJump > 0.0f || bPerformJump)
        {
            CWidgetHelpText::ConditionSatisfied(32);  // CWidgetHelpText::CONDITION_FLAG_BUNNY_HOP

            if (pPad->DisablePlayerControls)
            {
                m_fControlJump = 0.0f;
                if (pAnimHop)
                {
                    pAnimHop->SetFlag(ABA_FLAG_ISPLAYING);
                    pAnimHop->SetBlendDelta(-8.0f);
                    pAnimHop->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                }
            }
            else if (bPerformJump)
            {
                pAnimHop = CAnimManager::BlendAnimation((RpClump *)pDriver->m_pRwObject, RideAnimData.m_animGroup,
                                                        ANIM_BIKE_BUNNYHOP, 8.0f);
                pAnimHop->SetCurrentTime(0.0f);
                pAnimHop->ClearFlag(ABA_FLAG_ISPLAYING);

                m_fControlJump = MAX_JUMP_CONTROL;
                pAnimHop->SetCurrentTime(MAX_CROUCH_ANIM_POS);
            }
            else if (pAnimHop == NULL)
            {
                m_fControlJump = 0.0f;
            }
            else if (pPad->GetBunnyHopDown() == true && !pAnimHop->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                m_fControlJump += CTimer::GetTimeStep();
                m_fControlJump = MIN(m_fControlJump, MAX_JUMP_CONTROL);

                pAnimHop->SetCurrentTime(m_fControlJump * MAX_CROUCH_ANIM_POS / MAX_JUMP_CONTROL);
            }
            else if (!pAnimHop->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                if (pAnimHop->GetCurrentTime() < MAX_CROUCH_ANIM_POS)
                {
                    float fNewTime = (MAX_CROUCH_ANIM_POS - pAnimHop->GetCurrentTime()) / MAX_CROUCH_ANIM_POS;
                    fNewTime *= pAnimHop->GetTotalTime() - MAX_CROUCH_ANIM_POS;
                    fNewTime += MAX_CROUCH_ANIM_POS;
                    pAnimHop->SetCurrentTime(fNewTime);
                }

                pAnimHop->SetSpeed(BMX_BUNNYHOP_JUMPPLAYSPEED);
                pAnimHop->SetFlag(ABA_FLAG_ISPLAYING);
                pAnimHop->SetFinishCallback(LaunchBunnyHopCB, this);
            }
        }
        else if (pAnimHop)
        {
            pAnimHop->SetFlag(ABA_FLAG_ISPLAYING);
            pAnimHop->SetBlendDelta(-8.0f);
            pAnimHop->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }

        if (pAnimHop && pAnimHop->GetBlendAmount() > 0.5f)
        {
            SetGasPedal(0.0f);
            FindPlayerPed(-1)->GetPlayerData()->m_fSprintControlCounter = 0.0f;

            if (!GetIsHandbrakeOn() &&
                (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT ||
                 m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT))
                m_bIsFreewheeling = true;
        }
    }
    else if (pAnimHop)
    {
        pAnimHop->SetFlag(ABA_FLAG_ISPLAYING);
        pAnimHop->SetBlendDelta(-8.0f);
        pAnimHop->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    }
}

void CBmx::LaunchBunnyHopCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CBmx *pBmx = (CBmx *)pData;

    if ((pBmx->m_aWheelCounts[0] > 0.0f || pBmx->m_aWheelCounts[1] > 0.0f) &&
        (pBmx->m_aWheelCounts[2] > 0.0f || pBmx->m_aWheelCounts[3] > 0.0f))
    {
        float fJumpForce =
            (pBmx->m_fControlJump / MAX_JUMP_CONTROL > 1.0f ? 1.0f : pBmx->m_fControlJump / MAX_JUMP_CONTROL) + 1.0f;

        if (pBmx->GetStatus() == STATUS_PLAYER)
            fJumpForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BMX_BUNNYHOP);

        if (CCheat::IsCheatActive(CCheat::CJPHONEHOME_CHEAT))
            fJumpForce *= 5.0f;

        pBmx->ApplyMoveForce(pBmx->m_fMass * (fJumpForce * BMX_BUNNYHOP_FORCE) * pBmx->GetMatrix().GetUp());
        pBmx->ApplyTurnForce(fJumpForce * BMX_BUNNYHOP_TURNF * pBmx->m_fTurnMass * pBmx->GetMatrix().GetUp(),
                             pBmx->GetMatrix().GetForward());
        fHackedBunnyHopTimer = 0.5f;
    }
}

void CBmx::GetFrameOffset(float &fZOffset, float &fAngleOffset)
{
    float fMoveFront = m_aWheelSuspensionHeights[0] - m_aWheelOrigHeights[0];
    float fMoveRear = m_aWheelSuspensionHeights[1] - m_aWheelOrigHeights[1];
    fZOffset = m_fMidWheelFracY * fMoveRear + fMoveFront * (1.0f - m_fMidWheelFracY);
    fAngleOffset = CMaths::ATan2(fMoveFront - fMoveRear, m_fMidWheelDistY);
}

void CBmx::PreRender()
{
    CVehicle::PreRender();

    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (m_nVehicleFlags.bVehicleColProcessed)
    {
        DoBurstAndSoftGroundRatios();

        float ratio = 1.0f - m_fSuspensionLength[0] / m_fLineLength[0];

        // the smaller of the wheel's two line ratios, as an if/else: the original inlines no Min here, and the line
        // table has the test on a line of its own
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

    if (GetStatus() <= STATUS_PHYSICS)
    {
        float fTempSpeed = m_vecMoveSpeed.Magnitude();
        float fOutsideVector;
        uint32 nWheelParticleFlags;
        int32 nUseWheelLine, nExtendToLine = -1;  // nExtendToLine unused
        CVector vecWheelColPoint;

        for (int32 i = 0; i < 2; i++)
        {
            nWheelParticleFlags = 0;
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
            if (i == 0 || m_aWheelState[1] == WS_LOCKED)
                nWheelParticleFlags |= 4;

            float fTyreTouchSide = GetColModel().GetBoundBoxMin().z * 0.8f * CMaths::Sin(RideAnimData.m_fLeanAngle);
            CVector vecRearWheelColPoint = m_aWheelColPoints[nUseWheelLine].GetPosition();
            vecRearWheelColPoint += fTyreTouchSide * GetMatrix().GetRight();

            if (bWheelBloody[i])
                nWheelParticleFlags |= 1;

            if (bMoreSkidMarks[i])
                nWheelParticleFlags |= 2;

            fOutsideVector = RideAnimData.m_fLeanAngle > 0.0f ? -1.0f : 1.0f;

            AddSingleWheelParticles(m_aWheelState[i], m_nWheelStatus[i], m_aRatioHistory[nUseWheelLine], fTempSpeed,
                                    &m_aWheelColPoints[nUseWheelLine], &vecRearWheelColPoint, fOutsideVector, i,
                                    aWheelSkidmarkType[i], &bWheelBloody[i], nWheelParticleFlags);
        }
    }

    m_bLeanMatrix = false;
    CalculateLeanMatrix();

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
        vecWheelOffset = CVector(
            0.0f, (pColData->m_pLineArray[0].m_vecStart.y + pColData->m_pLineArray[1].m_vecStart.y) * 0.5f,
            pColData->m_pLineArray[0].m_vecStart.z -
                MIN(m_aRatioHistory[0], m_aRatioHistory[1]) * m_fSuspensionLength[0] - pModelInfo->m_wheelScale * 0.5f);
        vecWheelSpeed = GetSpeed(vecWheelOffset);

        m_aWheelAngularVelocity[0] =
            ProcessWheelRotation((tWheelState)0, vecFrontForward, vecWheelSpeed, pModelInfo->m_wheelScale * 0.5f);
        m_aWheelPitchAngles[0] += m_aWheelAngularVelocity[0] * CTimer::GetTimeStep();
    }

    if (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0f)
    {
        vecWheelOffset = CVector(
            0.0f, (pColData->m_pLineArray[2].m_vecStart.y + pColData->m_pLineArray[3].m_vecStart.y) * 0.5f,
            pColData->m_pLineArray[2].m_vecStart.z -
                MIN(m_aRatioHistory[2], m_aRatioHistory[3]) * m_fSuspensionLength[2] - pModelInfo->m_wheelScale * 0.5f);
        vecWheelSpeed = GetSpeed(vecWheelOffset);

        m_aWheelAngularVelocity[1] =
            ProcessWheelRotation(m_aWheelState[1], vecRearForward, vecWheelSpeed, pModelInfo->m_wheelScaleRear * 0.5f);
        m_aWheelPitchAngles[1] += m_aWheelAngularVelocity[1] * CTimer::GetTimeStep();
    }

    if (m_aBikeNodes[BMX_FORKS])
    {
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BMX_FORKS]), false);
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

        if (m_aBikeNodes[BMX_HANDLEBARS])
        {
            matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BMX_HANDLEBARS]), false);
            posn = matrix.GetTranslate();
            if (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED)
            {
                matrix.SetUnity();
                matrix *= tempMat;
                matrix.Translate(posn);
            }
            else
            {
                matrix.SetTranslate(posn);
            }
            matrix.UpdateRW();
        }
    }

    if (m_aBikeNodes[BMX_SWINGARM])
    {
        float fRotateAng = -CMaths::ASin((m_aWheelSuspensionHeights[1] - m_aWheelOrigHeights[1]) / m_fSwingArmLength);
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BMX_SWINGARM]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(fRotateAng, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    bool bMoveWheels;

    matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BMX_WHEEL_F]), false);
    posn = matrix.GetTranslate();
    if (m_nWheelStatus[0] == DT_WHEEL_BURST)
        matrix.SetRotate(m_aWheelPitchAngles[0], 0.0f, CMaths::Sin(m_aWheelPitchAngles[0]) * 0.02f);
    else
        matrix.SetRotateX(m_aWheelPitchAngles[0]);
    matrix.Translate(posn);
    matrix.UpdateRW();

    matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BMX_WHEEL_R]), false);
    posn = matrix.GetTranslate();
    if (m_nWheelStatus[1] == DT_WHEEL_BURST)
        matrix.SetRotate(m_aWheelPitchAngles[1], 0.0f, CMaths::Sin(m_aWheelPitchAngles[1]) * 0.04f);
    else
        matrix.SetRotateX(m_aWheelPitchAngles[1]);
    matrix.Translate(posn);
    matrix.UpdateRW();

    if (m_aBikeNodes[BMX_CHASSIS])
    {
        float fMoveChassisZ, fRotateChassisX;
        GetFrameOffset(fMoveChassisZ, fRotateChassisX);

        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BMX_CHASSIS]), false);
        posn = matrix.GetTranslate();
        posn.z = fMoveChassisZ + colModel.GetBoundBoxMin().z * 0.9f * (1.0f - CMaths::Cos(RideAnimData.m_fLeanAngle));
        matrix.SetRotateX(fRotateChassisX + CMaths::Abs(RideAnimData.m_fLeanAngle) * BMX_LEAN_TO_PITCH_SCALE);
        matrix.RotateY(RideAnimData.m_fLeanAngle + m_fSprintLeanAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aBikeNodes[BMX_CHAINSET])
    {
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BMX_CHAINSET]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(m_fCrankAngle, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aBikeNodes[BMX_PEDAL_L])
    {
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BMX_PEDAL_L]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(m_fPedalAngleL, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aBikeNodes[BMX_PEDAL_R])
    {
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BMX_PEDAL_R]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(m_fPedalAngleR, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
}
