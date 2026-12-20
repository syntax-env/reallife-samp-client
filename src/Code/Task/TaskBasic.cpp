// Code/Task/TaskBasic.cpp, functions in the original's source order.
// - CTaskSimpleIKChain::Clone passes a string literal for the module's name counter; which literal the original had
//   (and where) can't be told from the armv7 or the arm64 binary (#1021).
// - The CTaskSimpleHitFrom*/HitByGunFrom* Serialize copies the original keeps are savegame_overlay.o's (they inline
//   AddDataFence); this unit's own copies are discarded as COMDATs.
#include "TaskBasic.h"
#include "TaskAnims.h"
#include "TaskManager.h"
#include "TaskSecondary.h"
#include "TaskCar.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskFlee.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Control/carctrl.h"
#include "../Core/General.h"
#include "../Core/localisation.h"
#include "../Core/Stats.h"
#include "../Core/World.h"
#include "../Control/entryexits.h"
#include "TaskPlayer.h"
#include "../Core/Fire.h"
#include "../Control/script.h"
#include "../Peds/PedGroup.h"
#include "../Core/Clock.h"
#include "../Core/Wanted.h"
#include "../Objects/Object.h"
#include "../Peds/PedAttractor.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/weather.h"
#include "../Clothes/clothes.h"
#include "../Control/trafficlights.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/Streaming.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/population.h"
#include "../Core/Camera.h"
#include "../Core/ModelIndices.h"
#include "../Core/Physical.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Core/Accident.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/HierarchyIds.h"
#include "TaskCarUtils.h"
#include <string.h>
#include <float.h>
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define BLOOD_POOL_DELAY_MS 2000  // a dead ped's blood pool starts this long after death,
#define BLOOD_POOL_GROW_TIME_MS 5000  // grows for this long
#define BLOOD_POOL_FULL_TIME_MS 7000  // (full size this long after death)
#define BLOOD_POOL_GROWTH_PER_MS 0.00015f  // by this much a millisecond
#define BLOOD_POOL_LIFETIME_MS 40000  // and stays this long as a permanent shadow
#define BLOODY_FOOTPRINTS_FROM_POOL 200  // the bloody footprints a ped standing in the pool leaves
#define SUNBATHE_FIRST_HOUR 10  // sunbathers are out from 10:00
#define SUNBATHE_END_HOUR 18  // until 18:00
#define ATM_WITHDRAWAL_STEP 20  // an ATM pays out in twenties
#define PIZZA_PRICE 10
#define SIT_TIME_FOREVER 9999999  // a seat attractor's user that sits until it's told otherwise
#define IK_TASK_TIME_FOREVER 999999  // an IK task's time that never runs out
#define PHONE_IN_SHOW_MODEL_TIME 0.85f  // the phone model appears this far into the phone-in anim
#define PHONE_OUT_HIDE_MODEL_TIME 1.566  // and goes this far into the phone-out anim

const int CTaskSimpleStandStill::ms_iStandStillTime = 20000;

CTaskSimpleStandStill::CTaskSimpleStandStill(const int iDuration, const bool bForever, const bool bTillStopped,
                                             float fIdleBlendDelta)
    : m_iDuration(iDuration),
      m_timer(),
      m_bForever(bForever),
      m_bTillStopped(bTillStopped),
      m_fIdleBlendDelta(fIdleBlendDelta)
{
}

CTaskSimpleStandStill::~CTaskSimpleStandStill()
{
}

bool CTaskSimpleStandStill::ProcessPed(CPed *pPed)
{
    if (!m_timer.IsSet() && m_iDuration >= 0)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
        if (!pPed->m_nPedFlags.bInVehicle)
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            pPed->m_eMoveStateAnim = PEDMOVE_STILL;
            if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(false))
                pPed->GetPedIntelligence()->GetTaskDuck(false)->ControlDuckMove(CVector2D(0.0f, 0.0f));
            else
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                             m_fIdleBlendDelta);
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        }
    }

    if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(false))
        pPed->GetPedIntelligence()->GetTaskDuck(false)->ControlDuckMove(CVector2D(0.0f, 0.0f));
    else
        pPed->SetMoveState(PEDMOVE_STILL);

    if (m_bTillStopped)
    {
        CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE);
        if (pAnim && pAnim->GetBlendAmount() > 0.99f)
            return true;
    }

    if (m_bForever)
        return false;

    return m_timer.IsOutOfTime();
}

bool CTaskSimpleOnEscalator::ProcessPed(CPed *pPed)
{
    CTaskSimpleStandStill::ProcessPed(pPed);
    if (pPed->m_pEntityStandingOn && (pPed->m_pEntityStandingOn->GetModelIndex() == MI_ESCALATORSTEP ||
                                      pPed->m_pEntityStandingOn->GetModelIndex() == MI_ESCALATORSTEP8))
    {
        // face the way the step moves
        CPhysical *pPhysical = (CPhysical *)pPed->m_pEntityStandingOn;
        float fDesiredHeading = CGeneral::LimitRadianAngle(CGeneral::GetRadianAngleBetweenPoints(
            pPhysical->m_vecMoveSpeed.x, pPhysical->m_vecMoveSpeed.y, 0.0f, 0.0f));
        pPed->SetDesiredHeading(fDesiredHeading);
        return false;
    }
    return true;
}

CTaskSimpleSetStayInSamePlace::CTaskSimpleSetStayInSamePlace(const bool bStayInSamePlace)
    : m_bStayInSamePlace(bStayInSamePlace)
{
}

CTaskSimpleSetStayInSamePlace::~CTaskSimpleSetStayInSamePlace()
{
}

bool CTaskSimpleSetStayInSamePlace::ProcessPed(CPed *pPed)
{
    pPed->m_nPedFlags.bStayInSamePlace = m_bStayInSamePlace;
    return true;
}

CTaskSimpleSetKindaStayInSamePlace::CTaskSimpleSetKindaStayInSamePlace(const bool bKindaStayInSamePlace)
    : m_bKindaStayInSamePlace(bKindaStayInSamePlace)
{
}

CTaskSimpleSetKindaStayInSamePlace::~CTaskSimpleSetKindaStayInSamePlace()
{
}

bool CTaskSimpleSetKindaStayInSamePlace::ProcessPed(CPed *pPed)
{
    pPed->m_nPedFlags.bKindaStayInSamePlace = m_bKindaStayInSamePlace;
    return true;
}

CTaskSimpleDuckToggle::CTaskSimpleDuckToggle(int nToggleType)
    : m_nToggleType(nToggleType)
{
}

CTaskSimpleDuckToggle::~CTaskSimpleDuckToggle()
{
}

bool CTaskSimpleDuckToggle::ProcessPed(CPed *pPed)
{
    if ((m_nToggleType == TOGGLE_DUCK_OFF || m_nToggleType == TOGGLE_DUCK_AUTO) &&
        pPed->GetPedIntelligence()->GetTaskDuck(false))
    {
        pPed->GetPedIntelligence()->GetTaskDuck(false)->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        if (pPed->GetPedIntelligence()->GetTaskUseGun())
            pPed->GetPedIntelligence()->GetTaskUseGun()->ClearAnim(pPed);
    }
    else if (m_nToggleType == TOGGLE_DUCK_ON || m_nToggleType == TOGGLE_DUCK_AUTO)
    {
        CTaskSimpleDuck *pUncontrolledDuck = NULL;
        if (pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
            pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_DUCK)
            pUncontrolledDuck = (CTaskSimpleDuck *)pPed->GetPedIntelligence()->GetTaskActiveSimplest();

        if (pPed->GetPedIntelligence()->GetTaskDuck(true) == NULL)
        {
            if (pUncontrolledDuck)
                pUncontrolledDuck->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
            pPed->GetPedIntelligence()->AddTaskSecondaryDuck(new CTaskSimpleDuck(DUCK_SCRIPT_CONTROLLED, 0, -1));
            if (pPed->GetPedIntelligence()->GetTaskUseGun())
                pPed->GetPedIntelligence()->GetTaskUseGun()->ClearAnim(pPed);
        }
        else
        {
            if (pPed->GetPedIntelligence()->GetTaskDuck(true)->GetControlType() != DUCK_SCRIPT_CONTROLLED)
            {
                if (pUncontrolledDuck)
                    pUncontrolledDuck->AbortBecauseOfOtherDuck(pPed);

                if (!pPed->GetPedIntelligence()->GetTaskDuck(true)->SetControlType(DUCK_SCRIPT_CONTROLLED))
                {
                    pPed->GetPedIntelligence()->GetTaskDuck(true)->AbortBecauseOfOtherDuck(pPed);
                    pPed->GetPedIntelligence()->AddTaskSecondaryDuck(
                        new CTaskSimpleDuck(DUCK_SCRIPT_CONTROLLED, 0, -1));
                }
            }
        }
    }

    return true;
}

CTask *CTaskComplexBeStill::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        p = CreateFirstSubTask(pPed);
        break;
    }
    return p;
}

CTask *CTaskComplexBeStill::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle)
        return new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
    return new CTaskSimpleStandStill(0, true, false, 8.0f);
}

CTask *CTaskComplexBeStill::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskSimpleDie::CTaskSimpleDie(const AssocGroupId animGroup, const AnimationId animID, const float fBlendDelta,
                               const float fAnimSpeed)
    : m_animGroup(animGroup),
      m_animID(animID),
      m_pAnimHierarchy(NULL),
      m_flags(0),
      m_fBlendDelta(fBlendDelta),
      m_fAnimSpeed(fAnimSpeed),
      m_bIsFinished(false),
      m_bSentDeathEvent(false),
      m_pAnim(NULL)
{
}

CTaskSimpleDie::CTaskSimpleDie(const char *pAnimName, const char *pAnimBlockName, const int32 flags,
                               const float fBlendDelta, const float fAnimSpeed)
    : m_animGroup(ANIM_STD_PED),
      m_animID(ANIM_STD_KO_FRONT),
      m_pAnimHierarchy(NULL),
      m_flags(flags),
      m_fBlendDelta(fBlendDelta),
      m_fAnimSpeed(fAnimSpeed),
      m_bIsFinished(false),
      m_bSentDeathEvent(false),
      m_pAnim(NULL)
{
    CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock(pAnimBlockName);
    m_pAnimHierarchy = CAnimManager::GetAnimation(pAnimName, pAnimBlock);
}

CTaskSimpleDie::CTaskSimpleDie(CAnimBlendHierarchy *pAnimHierarchy, const int32 flags, const float fBlendDelta,
                               const float fAnimSpeed)
    : m_animGroup(ANIM_STD_PED),
      m_animID(ANIM_STD_KO_FRONT),
      m_pAnimHierarchy(pAnimHierarchy),
      m_flags(flags),
      m_fBlendDelta(fBlendDelta),
      m_fAnimSpeed(fAnimSpeed),
      m_bIsFinished(false),
      m_bSentDeathEvent(false),
      m_pAnim(NULL)
{
}

CTaskSimpleDie::~CTaskSimpleDie()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleDie::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        pPed->SetPedState(PED_IDLE);
        pPed->SetMoveState(PEDMOVE_STILL);
        pPed->SetMoveAnim();
        pPed->m_nPedFlags.bIsDyingStuck = false;
        return true;
    }
    else if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DEATH)
    {
        pPed->m_nPedFlags.bIsDyingStuck = false;
        return true;
    }
    return false;
}

// The original's line 413 has its `||`s at columns 3 and 32, with `!pPed->GetUsesCollision()` (25 characters)
// between them: written before bCoorsFrozenByScript, whose test SimplifyCFG then folds into the collision test's
// block (so the code tests it first); line 414's columns give `(pPed->GetIsStanding() && (pPed->m_pGroundPhysical==NULL`.
bool CTaskSimpleDie::ProcessPed(CPed *pPed)
{
    pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
    if (m_bIsFinished || m_animID == ANIM_STD_NUM)
    {
        pPed->m_nPedFlags.bIsDyingStuck = true;
        if (!m_bSentDeathEvent &&
            (pPed->m_nPhysicalFlags.bIsInWater || !pPed->GetUsesCollision() ||
             pPed->m_nPhysicalFlags.bCoorsFrozenByScript ||
             (pPed->GetIsStanding() && (pPed->m_pGroundPhysical == NULL || pPed->IsPlayer() ||
                                        pPed->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMass))))
        {
            CEventDeath event(m_animID == ANIM_STD_DROWN);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            m_bSentDeathEvent = true;
            pPed->m_nPedFlags.bIsDyingStuck = false;
        }
    }
    else if (!m_pAnim)
    {
        StartAnim(pPed);
        pPed->SetPedState(PED_DIE);
    }
    return false;
}

void CTaskSimpleDie::StartAnim(CPed *pPed)
{
    if (m_pAnimHierarchy)
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pAnimHierarchy, m_flags, m_fBlendDelta);
    else
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_animGroup, m_animID, m_fBlendDelta);
    m_pAnim->SetFinishCallback(FinishAnimDieCB, this);
    m_pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
    if (m_fAnimSpeed > 0.0f)
        m_pAnim->SetSpeed(m_fAnimSpeed);
    pPed->ClearAll();
    pPed->m_nHealth = 0.0f;
    pPed->StopNonPartialAnims();
    pPed->m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();
}

void CTaskSimpleDie::FinishAnimDieCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleDie *p = (CTaskSimpleDie *)pData;
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskSimpleDieInCar::CTaskSimpleDieInCar(const AssocGroupId animGroup, const AnimationId animID)
    : CTaskSimpleDie(animGroup, animID, 4.0f, 0.0f)
{
}

CTaskSimpleDieInCar::~CTaskSimpleDieInCar()
{
}

bool CTaskSimpleDieInCar::ProcessPed(CPed *pPed)
{
    CTaskSimpleDie::ProcessPed(pPed);
    return false;
}

CTaskComplexDieInCar::CTaskComplexDieInCar(const eWeaponType eMeansOfDeath)
    : m_eMeansOfDeath(eMeansOfDeath),
      m_pauseTimer()
{
}

CTaskComplexDieInCar::~CTaskComplexDieInCar()
{
}

void CTaskComplexDieInCar::PreparePedVehicleForPedDeath(CVehicle *pVehicle) const
{
    if (pVehicle->GetStatus() == STATUS_SIMPLE)
        CCarCtrl::SwitchVehicleToRealPhysics(pVehicle);
    pVehicle->AutoPilot.CruiseSpeed = 0;
    pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
    pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_HANDBRAKESTRAIGHT;
    pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;
}

CTask *CTaskComplexDieInCar::CreateFirstSubTask(CPed *pPed)
{
    pPed->SetPedState(PED_DIE);
    CEvent *pCurrentEvent = pPed->GetPedIntelligence()->GetCurrentEvent();
    if (pCurrentEvent && pCurrentEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        CPed *pDriver = pPed->m_pMyVehicle->pDriver;
        if (pDriver && pDriver != pPed)
        {
            CEventDamage *pClone = (CEventDamage *)pCurrentEvent->Clone();
            pClone->m_bWitnessedFirstHand = false;
            pDriver->GetPedIntelligence()->AddEvent(*pClone, false);
            delete pClone;
        }
        int i;
        for (i = 0; i < pPed->m_pMyVehicle->m_nMaxPassengers; i++)
        {
            CPed *pPassenger = pPed->m_pMyVehicle->pPassengers[i];
            if (pPassenger && pPassenger != pPed)
            {
                CEventDamage *pClone = (CEventDamage *)pCurrentEvent->Clone();
                pClone->m_bWitnessedFirstHand = false;
                pPassenger->GetPedIntelligence()->AddEvent(*pClone, false);
                delete pClone;
            }
        }
    }

    CTask *pFirstSubTask;
    if (!pPed->m_nPedFlags.bForceDieInCar && m_eMeansOfDeath != WEAPONTYPE_EXPLOSION &&
        pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
        pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE)
    {
        if (pPed->m_pMyVehicle->CanPedStepOutCar(false))
        {
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE, pPed);
        }
        else if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_CAR && pPed->m_pMyVehicle->pDriver == pPed)
        {
            PreparePedVehicleForPedDeath(pPed->m_pMyVehicle);
            m_pauseTimer.Set(CTimer::GetTimeInMilliseconds(), 2000);
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
        }
        else
        {
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE_IN_CAR, pPed);
        }
    }
    else
    {
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE_IN_CAR, pPed);
    }
    return pFirstSubTask;
}

CTask *CTaskComplexDieInCar::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
    {
        // the line table puts the timer test at line 634, four lines below the task type's (630)
        if (m_pauseTimer.IsOutOfTime())
        {
            if (pPed->GetCharCreatedBy() == MISSION_CHAR || pPed->m_pMyVehicle->CanPedStepOutCar(false))
                pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE, pPed);
            else
                pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE_IN_CAR, pPed);
        }
    }
    return pReturnTask;
}

CTask *CTaskComplexDieInCar::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE:
        if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE_IN_CAR, pPed);
            break;
        }
        // fall through: the line table has this case's call (line 657, depth 2) shared with the vehicle-less path
    case CTaskTypes::TASK_SIMPLE_DIE_IN_CAR:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexDieInCar::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pSubTask = new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE:
        pSubTask = new CTaskComplexLeaveCarAndDie(pPed->m_pMyVehicle, 0, 0);
        break;
    case CTaskTypes::TASK_SIMPLE_DIE_IN_CAR:
        // the line table has the IsDriver test at line 692 and the two constructors at 694 and 698
        if (pPed->m_pMyVehicle->IsDriver(pPed))
            pSubTask = new CTaskSimpleDieInCar(ANIM_STD_PED, ANIM_STD_DEAD_IN_CAR_LHS);
        else
            pSubTask = new CTaskSimpleDieInCar(ANIM_STD_PED, ANIM_STD_DEAD_IN_CAR_RHS);
        break;
    }
    return pSubTask;
}

CTaskSimpleDrown::CTaskSimpleDrown()
    : CTaskSimpleDie(ANIM_STD_PED, ANIM_STD_DROWN, 4.0f, 0.0f)
{
    m_bFirstTime = true;
}

CTaskSimpleDrown::~CTaskSimpleDrown()
{
}

bool CTaskSimpleDrown::ProcessPed(CPed *pPed)
{
    if (m_bFirstTime)
    {
        pPed->SetPedState(PED_DIE);
        pPed->m_nPedFlags.bIsInTheAir = false;
        if (pPed == FindPlayerPed(-1))
            CStats::IncrementStat(TIMES_DROWNED, 1.0f);
        m_bFirstTime = false;
    }
    CTaskSimpleDie::ProcessPed(pPed);
    return false;
}

CTaskSimpleDrownInCar::CTaskSimpleDrownInCar()
{
}

CTaskSimpleDrownInCar::~CTaskSimpleDrownInCar()
{
}

bool CTaskSimpleDrownInCar::ProcessPed(CPed *pPed)
{
    pPed->SetPedState(PED_DIE);
    pPed->m_nPedFlags.bIsInTheAir = false;
    if (pPed == FindPlayerPed(-1))
        CStats::IncrementStat(TIMES_DROWNED, 1.0f);
    if (pPed == FindPlayerPed(-1))
        pPed->m_pMyVehicle->SetStatus(STATUS_PLAYER_DISABLED);
    CEventDeath event(true);
    pPed->GetPedIntelligence()->AddEvent(event, false);
    return true;
}

CTaskComplexDie::CTaskComplexDie(const eWeaponType eMeansOfDeath, const AssocGroupId animGroup,
                                 const AnimationId animID, const float fBlendDelta, const float fAnimSpeed,
                                 const bool bBeingKilledByStealth, const bool bFallingToDeath,
                                 const int iFallToDeathDir, const bool bFallToDeathOverRailing)
    : m_eMeansOfDeath(eMeansOfDeath),
      m_animGroup(animGroup),
      m_animID(animID),
      m_fBlendDelta(fBlendDelta),
      m_fAnimSpeed(fAnimSpeed),
      m_bBeingKilledByStealth(bBeingKilledByStealth),
      m_bFallingToDeath(bFallingToDeath),
      m_bFallToDeathOverRailing(bFallToDeathOverRailing),
      m_iFallToDeathDir(iFallToDeathDir)
{
}

CTaskComplexDie::~CTaskComplexDie()
{
}

bool CTaskComplexDie::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

void CTaskComplexDie::SayDeathSample(CPed *pPed) const
{
    switch (m_eMeansOfDeath)
    {
    case WEAPONTYPE_RAMMEDBYCAR:
    case WEAPONTYPE_RUNOVERBYCAR:
        pPed->Say(CONTEXT_GLOBAL_PAIN_DEATH_HIGH, 0, 1.0f, false, false, false);
        break;
    case WEAPONTYPE_EXPLOSION:
        break;
    case WEAPONTYPE_DROWNING:
        pPed->Say(CONTEXT_GLOBAL_PAIN_DEATH_DROWN, 0, 1.0f, false, false, false);
        break;
    case WEAPONTYPE_FALL:
        pPed->Say(CONTEXT_GLOBAL_PAIN_DEATH_HIGH, 0, 1.0f, false, false, false);
        if (CLocalisation::Blood())
            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f, 1.0f, pPed, 0, 0, 0);
        break;
    default:
        pPed->Say(CONTEXT_GLOBAL_PAIN_DEATH_LOW, 0, 1.0f, false, false, false);
        break;
    }
}

CTask *CTaskComplexDie::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_DIE:
    case CTaskTypes::TASK_SIMPLE_DROWN:
    case CTaskTypes::TASK_COMPLEX_DIE_IN_CAR:
    case CTaskTypes::TASK_SIMPLE_DROWN_IN_CAR:
        pPed->m_nPedFlags.bKilledByStealth = true;
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = new CTaskSimpleDrownInCar();
        else
            pNextSubTask = CreateFirstSubTask(pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexDie::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask = NULL;
    SayDeathSample(pPed);
    if (m_eMeansOfDeath == WEAPONTYPE_DROWNING && pPed->m_nPedFlags.bInVehicle && !pPed->m_nPedFlags.bForceDieInCar &&
        (!pPed->m_pMyVehicle || (pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
                                 pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE)))
        pFirstSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, false, true);
    else
    {
        pPed->SetPedState(PED_DIE);
        pPed->GetPedIntelligence()->ClearTasks(false, true);
        if (pPed->m_nPedFlags.bInVehicle)
            pFirstSubTask = new CTaskComplexDieInCar(m_eMeansOfDeath);
        else if (m_eMeansOfDeath == WEAPONTYPE_DROWNING)
            pFirstSubTask = new CTaskSimpleDrown();
        else if (m_bFallingToDeath)
        {
            CMatrix &mat = pPed->GetMatrix();
            CVector nudgeVec;
            // the way the ped falls: 0 forwards, 1 to its left, 2 backwards, 3 to its right
            switch (m_iFallToDeathDir)
            {
            case 0:
                nudgeVec = mat.GetForward();
                break;
            case 1:
                nudgeVec = mat.GetRight() * -1.0f;
                break;
            case 2:
                nudgeVec = mat.GetForward() * -1.0f;
                break;
            case 3:
                nudgeVec = mat.GetRight();
                break;
            }
            pFirstSubTask = new CTaskComplexFallToDeath(m_iFallToDeathDir, nudgeVec, m_bFallToDeathOverRailing, false);
        }
        else
            pFirstSubTask = new CTaskSimpleDie(m_animGroup, m_animID, m_fBlendDelta, m_fAnimSpeed);
    }
    return pFirstSubTask;
}

CTask *CTaskComplexDie::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskSimpleDead::CTaskSimpleDead(const int iTimeOfDeath, const bool bHasDrowned)
    : m_iTimeOfDeath(iTimeOfDeath)
{
    m_bFirstTime = true;
    m_bHasDrowned = bHasDrowned;
    m_bBloodPuddleCreated = false;
}

CTaskSimpleDead::~CTaskSimpleDead()
{
}

bool CTaskSimpleDead::ProcessPed(CPed *pPed)
{
    bool bSetSlopeAngles = false;
    bool bTargetedByPlayer = false;
    if (m_bFirstTime)
    {
        if (pPed->m_nPedFlags.bInVehicle)
        {
            const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pPed->m_pMyVehicle, *pPed);
            if (iTargetDoor == CAR_DOOR_LF || iTargetDoor == CAR_DOOR_LR)
            {
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_DEAD_IN_CAR_LHS,
                                             4.0f);
            }
            else
            {
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_DEAD_IN_CAR_RHS,
                                             4.0f);
            }
        }
        pPed->SetPedState(PED_DEAD);
        m_bFirstTime = false;
        if (pPed->GetIsStanding() || pPed->GetWasStanding())
            bSetSlopeAngles = true;
        if (FindPlayerPed(0)->GetWeaponLockOnTarget() == pPed ||
            (FindPlayerPed(1) && FindPlayerPed(1)->GetWeaponLockOnTarget() == pPed))
            bTargetedByPlayer = true;
        if (!this->m_bHasDrowned && !pPed->m_pGroundPhysical && !bTargetedByPlayer)
            pPed->SetUsesCollision(false);
        pPed->m_nHealth = 0.0f;
        pPed->RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), 1)->GetModelId());
        pPed->m_nCurrentWeapon = 0;
        if (!pPed->IsPlayer())
        {
            pPed->RemoveWeaponAnims(0, -1000.0f);
            pPed->CreateDeadPedWeaponPickups();
            pPed->CreateDeadPedMoney();
        }
        CEventDeadPed event(pPed, m_bHasDrowned, m_iTimeOfDeath);
        GetEventGlobalGroup()->Add(event, false);
        GetAccidentManager()->ReportAccident(pPed);
    }
    if (!m_bFirstTime && m_bHasDrowned && pPed->GetIsStanding())
    {
        pPed->SetUsesCollision(false);
        m_bHasDrowned = false;
        CAnimBlendAssociation *pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 8.0f);
        pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
        bSetSlopeAngles = true;
    }
    else if (pPed->GetUsesCollision() && !m_bHasDrowned && pPed->GetIsStanding() && pPed->m_pGroundPhysical == NULL)
    {
        if (FindPlayerPed(0)->GetWeaponLockOnTarget() == pPed ||
            (FindPlayerPed(1) && FindPlayerPed(1)->GetWeaponLockOnTarget() == pPed))
            bTargetedByPlayer = true;
        if (!bTargetedByPlayer)
        {
            pPed->SetUsesCollision(false);
            bSetSlopeAngles = true;
        }
    }
    if (bSetSlopeAngles)
    {
        float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
        float fGroundNormalRight = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetRight());
        pPed->m_ik.SetSlopeRollAngle(CMaths::ASin(MIN(MAX(fGroundNormalRight, -1.0f), 1.0f)));
        pPed->m_ik.SetSlopeAngle(CMaths::ASin(MIN(MAX(fGroundNormalFwd, -1.0f), 1.0f)));
    }
    pPed->DeadPedMakesTyresBloody();
    if (CLocalisation::Blood() && !m_bHasDrowned)
    {
        UInt32 TimeSinceDeath = CTimer::GetTimeInMilliseconds() - m_iTimeOfDeath;
        float fBloodRadius;
        if (TimeSinceDeath < BLOOD_POOL_DELAY_MS)
            fBloodRadius = 0.0f;
        else if (TimeSinceDeath > BLOOD_POOL_FULL_TIME_MS)
            fBloodRadius = BLOOD_POOL_GROW_TIME_MS * BLOOD_POOL_GROWTH_PER_MS;
        else
            fBloodRadius = (TimeSinceDeath - BLOOD_POOL_DELAY_MS) * BLOOD_POOL_GROWTH_PER_MS;
        int i;
        const int N = CEntityScanner::MAX_NUM_ENTITIES;
        CEntity **ppNearbyEntities = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (i = 0; i < N; i++)
        {
            CEntity *pNearbyEntity = ppNearbyEntities[i];
            if (pNearbyEntity)
            {
                CPed *pNearbyPed = (CPed *)pNearbyEntity;
                CVector vDiff;
                vDiff.FromSubtract(pNearbyPed->GetPosition(), pPed->GetPosition());
                if (vDiff.MagnitudeSqr() < fBloodRadius * fBloodRadius)
                {
                    // a living ped's m_nTimeOfDeath counts its bloody footprints down (CPed's footprint code in
                    // Ped.cpp): standing in the pool starts 200 of them
                    pNearbyPed->m_nTimeOfDeath = BLOODY_FOOTPRINTS_FROM_POOL;
                    pNearbyPed->m_nPedFlags.bDoBloodyFootprints = true;
                }
            }
        }
        if (TimeSinceDeath > BLOOD_POOL_DELAY_MS && !m_bBloodPuddleCreated)
        {
            CVector TempVec = pPed->GetPosition();
            if (TimeSinceDeath - BLOOD_POOL_DELAY_MS <=
                CTimer::GetTimeInMilliseconds() - CTimer::GetPreviousTimeInMilliseconds())
            {
                float WaterZ;
                if (CWaterLevel::GetWaterLevelNoWaves(pPed->GetPosition().x, pPed->GetPosition().y,
                                                      pPed->GetPosition().z, &WaterZ, NULL, NULL) == true)
                {
                    if (pPed->GetPosition().z <= WaterZ)
                        m_bBloodPuddleCreated = true;
                }
            }
            if (!m_bBloodPuddleCreated && CLocalisation::Blood())
            {
                if (TimeSinceDeath - BLOOD_POOL_DELAY_MS < BLOOD_POOL_GROW_TIME_MS)
                    CShadows::StoreStaticShadow((u_native)this + 17, SHAD_TYPE_DARK, gpBloodPoolTex, &TempVec,
                                                BLOOD_POOL_GROWTH_PER_MS * (TimeSinceDeath - BLOOD_POOL_DELAY_MS), 0.0f,
                                                0.0f,
                                                -BLOOD_POOL_GROWTH_PER_MS * (TimeSinceDeath - BLOOD_POOL_DELAY_MS), 255,
                                                200, 0, 0, 4.0f, 1.0f, 40.0f, false, 0.0f);
                else
                {
                    CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &TempVec,
                                                 BLOOD_POOL_GROW_TIME_MS * BLOOD_POOL_GROWTH_PER_MS, 0.0f, 0.0f,
                                                 -BLOOD_POOL_GROW_TIME_MS * BLOOD_POOL_GROWTH_PER_MS, 255, 200, 0, 0,
                                                 4.0f, BLOOD_POOL_LIFETIME_MS, 1.0f);
                    m_bBloodPuddleCreated = true;
                }
            }
        }
    }
    if (m_bHasDrowned)
    {
        pPed->SetIsStanding(false);
        pPed->SetWasStanding(false);
    }
    else
    {
        pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
        pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
    }
    return false;
}

CTaskSimpleTired::CTaskSimpleTired(const int iDuration)
    : m_iDuration(iDuration),
      m_timer(),
      m_pAnim(NULL)
{
}

CTaskSimpleTired::~CTaskSimpleTired()
{
}

bool CTaskSimpleTired::ProcessPed(CPed *pPed)
{
    if (!m_pAnim)
        StartAnim(pPed);
    if (m_timer.IsOutOfTime())
    {
        MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        return true;
    }
    return false;
}

void CTaskSimpleTired::StartAnim(CPed *pPed)
{
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->SetMoveAnim();
    m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
    if (pPed == FindPlayerPed(-1) && CClothes::GetDefaultPlayerMotionGroup() == ANIM_PLAYER_FAT_PED)
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_PLAYER_FAT_TIRED_PED,
                                               ANIM_STD_IDLE_TIRED, 4.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_TIRED, 4.0f);
}

bool CTaskSimpleTired::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pAnim && m_pAnim == RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE_TIRED))
        m_pAnim->SetBlendDelta(-4.0f);
    return true;
}

CTaskSimpleSitDown::CTaskSimpleSitDown(bool8 sitOnStep)
    : m_sitOnStep(sitOnStep),
      m_bIsFinished(false),
      m_pAnim(NULL)
{
}

CTaskSimpleSitDown::~CTaskSimpleSitDown()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleSitDown::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

bool CTaskSimpleSitDown::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    return false;
}

void CTaskSimpleSitDown::StartAnim(CPed *pPed)
{
    if (m_sitOnStep)
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_ATTR_PED, ANIM_ATTR_SEATSTEP_DOWN, 4.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_SEAT_DOWN, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimSitDownCB, this);
}

void CTaskSimpleSitDown::FinishAnimSitDownCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleSitDown *p = (CTaskSimpleSitDown *)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimpleSitIdle::CTaskSimpleSitIdle(const int iDuration, bool8 sitOnStep)
    : m_sitOnStep(sitOnStep),
      m_iDuration(iDuration),
      m_pAnim(NULL),
      m_timer()
{
}

CTaskSimpleSitIdle::~CTaskSimpleSitIdle()
{
}

void CTaskSimpleSitIdle::SetTimer(const int iDuration)
{
    m_iDuration = iDuration;
    m_timer.Set(CTimer::GetTimeInMilliseconds(), iDuration);
}

bool CTaskSimpleSitIdle::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed, 750);
        return true;
    }
    SetTimer(-1);
    return false;
}

bool CTaskSimpleSitIdle::ProcessPed(CPed *pPed)
{
    if (!m_pAnim)
        StartAnim(pPed);

    if (!g_ikChainMan.IsLooking(pPed))
    {
        if (CGeneral::GetRandomNumberInRange(0, 100) < 5)
        {
            CPed *pClosestPed = pPed->GetPedIntelligence()->GetClosestPedInRange();
            bool8 triggeredLookAt = false;
            float timeToLook = CGeneral::GetRandomNumberInRange(3000, 8000);
            if (pClosestPed)
            {
                CVector pedToPed = pClosestPed->GetPosition() - pPed->GetPosition();
                float dot = DotProduct(pedToPed, pPed->GetForward());
                if (dot > 0.2f && CGeneral::GetRandomNumberInRange(0, 100) < 25)
                {
                    g_ikChainMan.LookAt("TaskSitIdle", pPed, pClosestPed, (int32)timeToLook, BONETAG_HEAD, NULL, false,
                                        0.25f, 750, 3, false);
                    triggeredLookAt = true;
                }
            }
            if (!triggeredLookAt)
            {
                CVector lookAtPos = pPed->GetPosition();
                lookAtPos += pPed->GetForward() * CGeneral::GetRandomNumberInRange(1.0f, 5.0f);
                lookAtPos += pPed->GetRight() * CGeneral::GetRandomNumberInRange(-4.0f, 4.0f);
                g_ikChainMan.LookAt("TaskSitIdle", pPed, NULL, (int32)timeToLook, -1, &lookAtPos, false, 0.25f, 750, 3,
                                    false);
            }
        }
    }

    if (m_timer.IsOutOfTime())
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed, 750);
        return true;
    }
    return false;
}

void CTaskSimpleSitIdle::StartAnim(CPed *pPed)
{
    m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
    if (m_sitOnStep)
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_ATTR_PED, ANIM_ATTR_SEATSTEP_IDLE, 256.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_SEAT_IDLE, 256.0f);
    if (m_pAnim)
        m_pAnim->SetSpeed(CGeneral::GetRandomNumberInRange(0.9f, 1.5f));
}

CTaskSimpleStandUp::CTaskSimpleStandUp(bool8 sitOnStep)
    : m_sitOnStep(sitOnStep),
      m_bIsFinished(false),
      m_pAnim(NULL)
{
}

CTaskSimpleStandUp::~CTaskSimpleStandUp()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleStandUp::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

bool CTaskSimpleStandUp::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    return false;
}

void CTaskSimpleStandUp::FinishAnimStandUpCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleStandUp *p = (CTaskSimpleStandUp *)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

void CTaskSimpleStandUp::StartAnim(CPed *pPed)
{
    if (m_sitOnStep)
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_ATTR_PED, ANIM_ATTR_SEATSTEP_UP, 4.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_SEAT_UP, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimStandUpCB, this);
}

const int CTaskComplexSitDownThenIdleThenStandUp::ms_iDuration = 20000;

CTaskComplexSitDownThenIdleThenStandUp::CTaskComplexSitDownThenIdleThenStandUp(const int iDuration, bool8 sitOnStep,
                                                                               bool8 doInstantly)
    : m_iDuration(iDuration),
      m_sitOnStep(sitOnStep),
      m_doInstantly(doInstantly),
      m_animsReferenced(false)
{
}

CTaskComplexSitDownThenIdleThenStandUp::~CTaskComplexSitDownThenIdleThenStandUp()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("attractors");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

bool CTaskComplexSitDownThenIdleThenStandUp::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
    m_iDuration = 0;
    m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, pEvent);
    return false;
}

CTask *CTaskComplexSitDownThenIdleThenStandUp::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_sitOnStep)
        {
            if (m_animsReferenced)
            {
                if (m_doInstantly)
                    return CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_IDLE);
                else
                    return CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_DOWN);
            }
            else
                return new CTaskSimpleStandStill(100, false, false, 8.0f);
        }
        else
        {
            if (m_doInstantly)
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_IDLE);
            else
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_DOWN);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_SIT_DOWN:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_IDLE);
        break;
    case CTaskTypes::TASK_SIMPLE_SIT_IDLE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_UP);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_UP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexSitDownThenIdleThenStandUp::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_SIT_DOWN:
        pSubTask = new CTaskSimpleSitDown(m_sitOnStep);
        break;
    case CTaskTypes::TASK_SIMPLE_SIT_IDLE:
        pSubTask = new CTaskSimpleSitIdle(m_iDuration, m_sitOnStep);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_UP:
        pSubTask = new CTaskSimpleStandUp(m_sitOnStep);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexSitDownThenIdleThenStandUp::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskSimpleStandStill(100, false, false, 8.0f);
}

CTask *CTaskComplexSitDownThenIdleThenStandUp::ControlSubTask(CPed *pPed)
{
    if (!m_animsReferenced && m_sitOnStep)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("attractors");
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock(blockIndex);
        if (pAnimBlock->m_loaded != true)
        {
            CStreaming::RequestAnimations(blockIndex, STREAMING_KEEP_IN_MEMORY);
        }
        else
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_animsReferenced = true;
        }
    }
    return m_pSubTask;
}

CTaskComplexObserveTrafficLights::CTaskComplexObserveTrafficLights()
    : m_timer()
{
}

CTaskComplexObserveTrafficLights::~CTaskComplexObserveTrafficLights()
{
}

bool CTaskComplexObserveTrafficLights::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return true;
}

CTask *CTaskComplexObserveTrafficLights::CreateNextSubTask(CPed *pPed)
{
    if (!m_pSubTask || m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        return new CTaskSimpleRunAnim(pPed->m_motionAnimGroup, ANIM_STD_ROADCROSS, 4.0f, false);
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_ANIM)
    {
        int32 time = CGeneral::GetRandomNumberInRange(3000, 5000);
        return new CTaskSimpleStandStill(time, false, false, 8.0f);
    }
    return NULL;
}

CTask *CTaskComplexObserveTrafficLights::CreateFirstSubTask(CPed *pPed)
{
    return CreateNextSubTask(pPed);
}

CTask *CTaskComplexObserveTrafficLights::ControlSubTask(CPed *pPed)
{
    if (CTrafficLights::LightForPeds() == 0 && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL))
        return NULL;
    return m_pSubTask;
}

CTaskComplexObserveTrafficLightsAndAchieveHeading::CTaskComplexObserveTrafficLightsAndAchieveHeading(
    const int iDuration, const float fTargetHeading)
    : m_iDuration(iDuration),
      m_fTargetHeading(fTargetHeading)
{
}

CTaskComplexObserveTrafficLightsAndAchieveHeading::~CTaskComplexObserveTrafficLightsAndAchieveHeading()
{
}

CTask *CTaskComplexObserveTrafficLightsAndAchieveHeading::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pSubTask = new CTaskSimpleAchieveHeading(m_fTargetHeading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_COMPLEX_OBSERVE_TRAFFIC_LIGHTS:
        pSubTask = new CTaskComplexObserveTrafficLights();
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexObserveTrafficLightsAndAchieveHeading::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING)
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_OBSERVE_TRAFFIC_LIGHTS);
    return pNextSubTask;
}

CTask *CTaskComplexObserveTrafficLightsAndAchieveHeading::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING);
}

CTask *CTaskComplexObserveTrafficLightsAndAchieveHeading::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexCrossRoadLookAndAchieveHeading::CTaskComplexCrossRoadLookAndAchieveHeading(const int iDuration,
                                                                                       const float fTargetHeading)
    : m_iDuration(iDuration),
      m_fTargetHeading(fTargetHeading)
{
}

CTaskComplexCrossRoadLookAndAchieveHeading::~CTaskComplexCrossRoadLookAndAchieveHeading()
{
}

CTask *CTaskComplexCrossRoadLookAndAchieveHeading::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pSubTask = new CTaskSimpleAchieveHeading(m_fTargetHeading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_SIMPLE_ANIM:
        pSubTask = new CTaskSimpleRunAnim(pPed->m_motionAnimGroup, ANIM_STD_ROADCROSS, 4.0f, false);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexCrossRoadLookAndAchieveHeading::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING)
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ANIM, pPed);
    return pNextSubTask;
}

CTask *CTaskComplexCrossRoadLookAndAchieveHeading::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
}

CTask *CTaskComplexCrossRoadLookAndAchieveHeading::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskSimpleTurn180::CTaskSimpleTurn180()
    : m_bIsFinished(false),
      m_pAnim(NULL)
{
}

CTaskSimpleTurn180::~CTaskSimpleTurn180()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleTurn180::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
    {
        pPed->RestoreHeadingRate();
        return true;
    }
    if (!m_pAnim)
    {
        pPed->SetHeadingRate(0.0f);
        StartAnim(pPed);
    }
    return false;
}

void CTaskSimpleTurn180::StartAnim(CPed *pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_TURN180, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimTurn180CB, this);
}

void CTaskSimpleTurn180::FinishAnimTurn180CB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleTurn180 *p = (CTaskSimpleTurn180 *)pData;
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskComplexHitResponse::CTaskComplexHitResponse(const int iHitSide)
    : m_iHitSide(iHitSide)
{
}

CTaskComplexHitResponse::~CTaskComplexHitResponse()
{
}

CTask *CTaskComplexHitResponse::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexHitResponse::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask = NULL;
    // m_iHitSide: 0 front, 1 left, 2 back, 3 right (numbers in the original too)
    switch (m_iHitSide)
    {
    case 1:
        pFirstSubTask = new CTaskSimpleHitFromLeft();
        break;
    case 3:
        pFirstSubTask = new CTaskSimpleHitFromRight();
        break;
    case 0:
        pFirstSubTask = new CTaskSimpleHitFromFront();
        break;
    case 2:
        pFirstSubTask = new CTaskSimpleHitFromBack();
        break;
    }
    return pFirstSubTask;
}

CTask *CTaskComplexHitResponse::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexHitByGunResponse::CTaskComplexHitByGunResponse(const int iHitSide)
    : m_iHitSide(iHitSide)
{
}

CTaskComplexHitByGunResponse::~CTaskComplexHitByGunResponse()
{
}

CTask *CTaskComplexHitByGunResponse::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexHitByGunResponse::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask = NULL;
    // m_iHitSide: 0 front, 1 left, 2 back, 3 right (numbers in the original too)
    switch (m_iHitSide)
    {
    case 1:
        pFirstSubTask = new CTaskSimpleHitByGunFromLeft();
        break;
    case 3:
        pFirstSubTask = new CTaskSimpleHitByGunFromRight();
        break;
    case 0:
        pFirstSubTask = new CTaskSimpleHitByGunFromFront();
        break;
    case 2:
        pFirstSubTask = new CTaskSimpleHitByGunFromRear();
        break;
    }
    return pFirstSubTask;
}

CTask *CTaskComplexHitByGunResponse::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexSunbathe::CTaskComplexSunbathe(CObject *pTowel, const bool bStartStanding)
    : m_bStartStanding(bStartStanding),
      m_bBathing(false),
      m_bBeachAnimsReferenced(false),
      m_bSunbatheAnimsReferenced(false),
      m_bAborted(false),
      m_BathingTimer(),
      m_pTowel(pTowel)
{
    if (m_pTowel)
    {
        REGREF(m_pTowel, (CEntity **)&m_pTowel);
        m_pTowel->ObjectCreatedBy = GAME_OBJECT;
    }
    m_pBeachAnimBlock = CAnimManager::GetAnimationBlock("beach");
    m_BeachAnimBlockIndex = CAnimManager::GetAnimationBlockIndex("beach");
    m_pSunbatheAnimBlock = CAnimManager::GetAnimationBlock("sunbathe");
    m_SunbatheAnimBlockIndex = CAnimManager::GetAnimationBlockIndex("sunbathe");
}

CTaskComplexSunbathe::~CTaskComplexSunbathe()
{
    if (m_pTowel)
    {
        m_pTowel->CleanUpOldReference((CEntity **)&m_pTowel);
        m_pTowel->ObjectCreatedBy = TEMP_OBJECT;
    }
    if (m_bBeachAnimsReferenced)
    {
        CAnimManager::RemoveAnimBlockRef(m_BeachAnimBlockIndex);
        m_bBeachAnimsReferenced = false;
    }
    if (m_bSunbatheAnimsReferenced)
    {
        CAnimManager::RemoveAnimBlockRef(m_SunbatheAnimBlockIndex);
        m_bSunbatheAnimsReferenced = false;
    }
}

bool CTaskComplexSunbathe::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pEvent && (pEvent->GetEventType() == CEventTypes::EVENT_PED_COLLISION_WITH_PED ||
                   pEvent->GetEventType() == CEventTypes::EVENT_PED_COLLISION_WITH_PLAYER))
        return false;
    if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent) == true)
    {
        m_bAborted = true;
        return true;
    }
    return false;
}

CTask *CTaskComplexSunbathe::CreateNextSubTask(CPed *pPed)
{
    if (CPedType::IsFemaleType(pPed->m_nPedType))
    {
        g_InterestingEvents.Add(CInterestingEvents::EPedSunbathing, pPed);
    }

    CTask *pNextSubTask = NULL;

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        if (m_bBathing)
        {
            if (ShouldLoadSunbatheAnims() && m_pSunbatheAnimBlock->m_loaded)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STOP_SUNBATHING, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
        else
        {
            if (m_pSunbatheAnimBlock->m_loaded && m_pBeachAnimBlock->m_loaded)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_START_SUNBATHING, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_START_SUNBATHING:
        if (m_pBeachAnimBlock->m_loaded)
        {
            m_BathingTimer.Set(CTimer::GetTimeInMilliseconds(), CGeneral::GetRandomNumberInRange(20000, 100000));
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_SUNBATHE, pPed);
            m_bBathing = true;
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_SUNBATHE:
        if (m_pSunbatheAnimBlock->m_loaded)
        {
            if (CanSunbathe() && !m_BathingTimer.IsOutOfTime() &&
                (m_SunbatherType == SUNBATHER_MALE_1 || m_SunbatherType == SUNBATHER_FEMALE_1))
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_IDLE_SUNBATHING, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STOP_SUNBATHING, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_IDLE_SUNBATHING:
        if (m_pBeachAnimBlock->m_loaded)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_SUNBATHE, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_STOP_SUNBATHING:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        m_bBathing = false;
        break;
    }

    return pNextSubTask;
}

bool CTaskComplexSunbathe::ShouldLoadSunbatheAnims()
{
    CVehicle *pVehicle = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
    if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_nPedFlags.bInVehicle && pVehicle &&
        pVehicle->m_vecMoveSpeed.MagnitudeSqr() > 0.2f * 0.2f)
        return false;
    return true;
}

CTask *CTaskComplexSunbathe::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    AnimationId animId;

    if (m_pSubTask && m_pSubTask->GetTaskType() == iSubTaskType)
        return m_pSubTask;

    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        if ((!m_pSunbatheAnimBlock->m_loaded && ShouldLoadSunbatheAnims()) || !m_pBeachAnimBlock->m_loaded)
            pSubTask = new CTaskSimplePause(10000);
        else
            pSubTask = new CTaskSimplePause(CGeneral::GetRandomNumberInRange(1000, 5000));
        break;
    case CTaskTypes::TASK_SIMPLE_START_SUNBATHING:
        animId = (AnimationId)(ANIM_SUNBATHE_DOWN_MALE_1 + m_SunbatherType);
        pSubTask = new CTaskSimpleRunAnim(ANIM_SUNBATHE_PED, animId, 4.0f, CTaskTypes::TASK_SIMPLE_START_SUNBATHING,
                                          "start sunbathing", true);
        break;
    case CTaskTypes::TASK_SIMPLE_SUNBATHE:
    {
        animId = (AnimationId)(ANIM_BEACH_LIE_MALE_1 + m_SunbatherType);
        int32 sunbatheTime;
        if (m_pSunbatheAnimBlock->m_loaded &&
            (m_SunbatherType == SUNBATHER_MALE_1 || m_SunbatherType == SUNBATHER_FEMALE_1))
            sunbatheTime = CGeneral::GetRandomNumberInRange(3000, MIN(12000, m_BathingTimer.GetTimeLeft() + 1000));
        else
            sunbatheTime = m_BathingTimer.GetTimeLeft() + 1000;
        pSubTask = new CTaskSimpleRunTimedAnim(ANIM_BEACH_PED, animId, 4.0f, -4.0f, sunbatheTime,
                                               CTaskTypes::TASK_SIMPLE_SUNBATHE, "sunbathe", true);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_IDLE_SUNBATHING:
        if (m_SunbatherType == SUNBATHER_MALE_1)
            animId = (AnimationId)(ANIM_SUNBATHE_IDLEA_MALE_1 + CGeneral::GetRandomNumberInRange(0, 3));
        else if (m_SunbatherType == SUNBATHER_FEMALE_1)
            animId = (AnimationId)(ANIM_SUNBATHE_IDLEA_FEMALE_1 + CGeneral::GetRandomNumberInRange(0, 3));
        pSubTask = new CTaskSimpleRunAnim(ANIM_SUNBATHE_PED, animId, 4.0f, CTaskTypes::TASK_SIMPLE_IDLE_SUNBATHING,
                                          "idle sunbathing", true);
        break;
    case CTaskTypes::TASK_SIMPLE_STOP_SUNBATHING:
        animId = (AnimationId)(ANIM_SUNBATHE_UP_MALE_1 + m_SunbatherType);
        pSubTask = new CTaskSimpleRunAnim(ANIM_SUNBATHE_PED, animId, 4.0f, CTaskTypes::TASK_SIMPLE_STOP_SUNBATHING,
                                          "stop sunbathing", false);
        break;
    }

    return pSubTask;
}

bool CTaskComplexSunbathe::CanSunbathe()
{
    if (CClock::GetGameClockHours() >= SUNBATHE_FIRST_HOUR && CClock::GetGameClockHours() < SUNBATHE_END_HOUR)
    {
        if (IsSunny(CWeather::NewWeatherType) || IsExtraSunny(CWeather::NewWeatherType))
            return true;
    }
    return false;
}

CTask *CTaskComplexSunbathe::CreateFirstSubTask(CPed *pPed)
{
    int32 rand = CGeneral::GetRandomNumber();

    if (pPed->GetPedType() == PEDTYPE_CIVFEMALE)
        m_SunbatherType = (eSunbatherType)(SUNBATHER_FEMALE_1 + CGeneral::GetRandomNumberInRange(0, 3));
    else if (CPopulation::IsSunbather(pPed->GetModelIndex()) == true)
        m_SunbatherType = (eSunbatherType)CGeneral::GetRandomTrueFalse();
    else
        m_SunbatherType = SUNBATHER_MALE_2;

    if (!m_pBeachAnimBlock->m_loaded)
        CStreaming::RequestAnimations(m_BeachAnimBlockIndex, STREAMING_KEEP_IN_MEMORY);

    if (!m_pSunbatheAnimBlock->m_loaded)
        CStreaming::RequestAnimations(m_SunbatheAnimBlockIndex, STREAMING_KEEP_IN_MEMORY);

    m_bBathing = false;

    bool bShouldLoadSunbatheAnims = ShouldLoadSunbatheAnims();

    if (m_bStartStanding && bShouldLoadSunbatheAnims)
    {
        if (!m_pTowel && m_pSunbatheAnimBlock->m_loaded)
        {
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_START_SUNBATHING, pPed);
        }
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    }

    // Line 2849's columns are this condition's at four tabs (the test at 9, m_pBeachAnimBlock at 39 = 9 +
    // len("!bShouldLoadSunbatheAnims && "), m_loaded at 58), so this return is the original's even though the block
    // below repeats it; without either return NULL (or with the PAUSE test merged into one condition) the three
    // CreateSubTask calls are sunk before inlining, on armv7 and arm64 alike (#1008).
    if (!bShouldLoadSunbatheAnims && !m_pBeachAnimBlock->m_loaded)
        return NULL;

    if (!m_pBeachAnimBlock->m_loaded)
    {
        if (bShouldLoadSunbatheAnims)
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        return NULL;
    }

    m_BathingTimer.Set(CTimer::GetTimeInMilliseconds(), CGeneral::GetRandomNumberInRange(20000, 100000));
    m_bBathing = true;

    return CreateSubTask(CTaskTypes::TASK_SIMPLE_SUNBATHE, pPed);
}

CTask *CTaskComplexSunbathe::ControlSubTask(CPed *pPed)
{
    if (m_bAborted)
        return NULL;

    if (!m_bBeachAnimsReferenced)
    {
        if (m_pBeachAnimBlock->m_loaded)
        {
            CAnimManager::AddAnimBlockRef(m_BeachAnimBlockIndex);
            m_bBeachAnimsReferenced = true;
        }
        else
        {
            CStreaming::RequestAnimations(m_BeachAnimBlockIndex, STREAMING_KEEP_IN_MEMORY);
        }
    }
    if (!m_bSunbatheAnimsReferenced && ShouldLoadSunbatheAnims())
    {
        if (m_pSunbatheAnimBlock->m_loaded)
        {
            CAnimManager::AddAnimBlockRef(m_SunbatheAnimBlockIndex);
            m_bSunbatheAnimsReferenced = true;
        }
        else
        {
            CStreaming::RequestAnimations(m_SunbatheAnimBlockIndex, STREAMING_KEEP_IN_MEMORY);
        }
    }
    if (m_bBathing)
    {
        pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
        pPed->m_nPedFlags.bFallenDown = true;
    }
    if (!CanSunbathe())
    {
        m_BathingTimer.Stop();
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_SUNBATHE)
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    }
    return m_pSubTask;
}

CTaskComplexUseEffect::CTaskComplexUseEffect(C2dEffect *pEffect, CEntity *pEntity)
    : m_pEffect(pEffect),
      m_pEntity(pEntity),
      m_pAttractor(NULL),
      m_pPed(NULL),
      m_iMoveState(PEDMOVE_WALK),
      m_bAbort(false)
{
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);
}

CTaskComplexUseEffect::~CTaskComplexUseEffect()
{
    if (m_pPed && m_pAttractor)
        GetPedAttractorManager()->DeRegisterPed(m_pPed, m_pAttractor);
    if (m_pEntity)
        m_pEntity->CleanUpOldReference(&m_pEntity);
}

bool CTaskComplexUseEffect::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent) == true)
    {
        GetPedAttractorManager()->DeRegisterPed(pPed, m_pAttractor);
        m_pAttractor = NULL;
        m_pPed = NULL;
        if (pEvent && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_ATTRACTOR)
        {
            CTaskComplexGoToAttractor *pTaskGoto = (CTaskComplexGoToAttractor *)m_pSubTask;
            const CVector &vAttractPos = pTaskGoto->GetAttractPos();
            const int eventType = pEvent->GetEventType();
            if (eventType == CEventTypes::EVENT_PED_COLLISION_WITH_PED ||
                eventType == CEventTypes::EVENT_PED_COLLISION_WITH_PLAYER)
            {
                CVector vDiff;
                vDiff.FromSubtract(pPed->GetPosition(), vAttractPos);
                vDiff.z = 0.0f;
                float f2 = vDiff.MagnitudeSqr();
                if (f2 < 1.5f * 1.5f)
                {
                    CEventPedCollisionWithPed *pEventCollision = (CEventPedCollisionWithPed *)pEvent;
                    CPed *pCollisionPed = pEventCollision->GetOtherPed();
                    if (pCollisionPed)
                    {
                        vDiff.FromSubtract(pCollisionPed->GetPosition(), vAttractPos);
                        vDiff.z = 0.0f;
                        f2 = vDiff.MagnitudeSqr();
                        if (f2 < 1.5f * 1.5f)
                        {
                            if (pCollisionPed->GetMoveState() == PEDMOVE_STILL)
                                m_bAbort = true;
                        }
                    }
                }
            }
        }
        return true;
    }
    return false;
}

CTask *CTaskComplexUseEffect::CreateNextSubTask(CPed *pPed)
{
    if (m_pAttractor && GetPedAttractorManager()->GetRelevantAttractor(pPed, m_pEffect, m_pEntity) == m_pAttractor)
        return m_pAttractor->GetTaskForPed(pPed);
    return NULL;
}

CTask *CTaskComplexUseEffect::CreateFirstSubTask(CPed *pPed)
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);
    m_pPed = pPed;
    if (pPed)
        REGREF(pPed, (CEntity **)&m_pPed);
    if (m_bAbort)
    {
        m_pAttractor = NULL;
    }
    else if (m_pEntity || CScripted2dEffects::GetIndex(m_pEffect) >= 0)
    {
        // Two calls (lines 3174 and 3183), tail-merged: the entity is only passed when there is one.
        if (m_pEntity)
        {
            m_pAttractor = GetPedAttractorManager()->RegisterPedWithAttractor(pPed, m_pEffect, m_pEntity, m_iMoveState);
        }
        else
        {
            m_pAttractor = GetPedAttractorManager()->RegisterPedWithAttractor(pPed, m_pEffect, NULL, m_iMoveState);
        }
        if (m_pAttractor)
            return m_pAttractor->GetTaskForPed(pPed);
    }
    else
    {
        m_pAttractor = NULL;
    }
    return new CTaskSimpleNone();
}

CTask *CTaskComplexUseEffect::ControlSubTask(CPed *pPed)
{
    if (pPed->GetPedType() == PEDTYPE_COP && FindPlayerWanted(-1)->GetWantedLevel() &&
        FindPlayerWanted(-1)->CanCopJoinPursuit((CCopPed *)pPed) == true &&
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
    {
        GetPedAttractorManager()->DeRegisterPed(pPed, m_pAttractor);
        return NULL;
    }
    if (m_pAttractor)
        return m_pAttractor->GetTaskForPed(pPed);
    return CreateFirstSubTask(pPed);
}

CTaskComplexWaitAtAttractor::CTaskComplexWaitAtAttractor(CPedAttractor *pAttractor, const int iSlot)
    : m_pAttractor(pAttractor),
      m_iSlot(iSlot)
{
}

CTaskComplexWaitAtAttractor::~CTaskComplexWaitAtAttractor()
{
}

CTask *CTaskComplexWaitAtAttractor::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexWaitAtAttractor::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskSimpleStandStill(10000, false, false, 8.0f);
}

CTask *CTaskComplexWaitAtAttractor::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexUseAttractor::CTaskComplexUseAttractor(CPedAttractor *pAttractor)
    : m_pAttractor(pAttractor)
{
}

CTaskComplexUseAttractor::~CTaskComplexUseAttractor()
{
}

CTask *CTaskComplexUseAttractor::CreateNextSubTask(CPed *pPed)
{
    switch (m_pAttractor->GetType())
    {
    case QT_ATM:
    {
        // a withdrawal: 20 to 1000, in twenties
        const int iRandom = CGeneral::GetRandomNumberInRange(0, 50);
        const int iMoney = iRandom * ATM_WITHDRAWAL_STEP + ATM_WITHDRAWAL_STEP;
        pPed->m_MoneyCarried += iMoney;
        break;
    }
    case QT_PIZZA:
        // pays for the pizza
        if (pPed->m_MoneyCarried > PIZZA_PRICE)
            pPed->m_MoneyCarried -= PIZZA_PRICE;
        else
            pPed->m_MoneyCarried = 0;
        break;
    }
    GetPedAttractorManager()->BroadcastDeparture(pPed, m_pAttractor);
    return NULL;
}

CTask *CTaskComplexUseAttractor::CreateFirstSubTask(CPed *pPed)
{
    g_InterestingEvents.Add(CInterestingEvents::EPedUsingAttractor, pPed);

    CTask *pFirstSubTask = NULL;
    int32 timeToDo;

    switch (m_pAttractor->GetType())
    {
    case QT_ATM:
        pFirstSubTask = new CTaskSimpleUseAtm();
        break;
    case QT_SEAT:
    case QT_STEP:
    {
        int32 timeToSit;
        if (CGeneral::GetRandomNumberInRange(0, 100) > 40)
            timeToSit = SIT_TIME_FOREVER;
        else
            timeToSit = CGeneral::GetRandomNumberInRange(15000, 60000);
        pFirstSubTask = new CTaskComplexSitDownThenIdleThenStandUp(timeToSit, m_pAttractor->GetType() == QT_STEP,
                                                                   pPed->m_nPedFlags.bUseAttractorInstantly);
        break;
    }
    case QT_BUS_STOP:
        pFirstSubTask = new CTaskComplexWaitForBus();
        break;
    case QT_PIZZA:
        timeToDo = CGeneral::GetRandomNumberInRange(6000, 12000);
        pFirstSubTask = new CTaskSimpleStandStill(timeToDo, false, false, 8.0f);
        break;
    case QT_SHELTER:
        pFirstSubTask = new CTaskComplexWaitForDryWeather();
        break;
    case QT_TRIGGER_SCRIPT:
        if (!pPed->m_nPedFlags.bHasAScriptBrain)
        {
            if (CTheScripts::ScriptsForBrains.HasAttractorScriptBrainWithThisNameLoaded(
                    m_pAttractor->GetScriptName()) &&
                m_pAttractor->GetEntity())
            {
                if (!m_pAttractor->GetEntity()->GetIsTypeObject() ||
                    ((CObject *)m_pAttractor->GetEntity())->m_nObjectFlags.bEnableDisabledAttractors)
                    CTheScripts::ScriptsForBrains.StartAttractorScriptBrainWithThisName(
                        m_pAttractor->GetScriptName(), pPed, pPed->m_nPedFlags.bUseAttractorInstantly);
                CScriptedBrainTaskStore::Clear(pPed);
                pFirstSubTask = new CTaskComplexUseScriptedBrain(m_pAttractor->GetScriptName());
            }
        }
        break;
    case QT_LOOK_AT:
        timeToDo = CGeneral::GetRandomNumberInRange(3000, 6000);
        pFirstSubTask = new CTaskSimpleStandStill(timeToDo, false, false, 8.0f);
        break;
    case QT_SCRIPTED:
        pFirstSubTask = new CTaskComplexUseScriptedAttractor(m_pAttractor);
        break;
    case QT_PARK:
        pFirstSubTask = new CTaskComplexSunbathe(NULL, true);
        break;
    }

    if (!pFirstSubTask)
        GetPedAttractorManager()->BroadcastDeparture(pPed, m_pAttractor);

    pPed->m_nPedFlags.bUseAttractorInstantly = false;

    return pFirstSubTask;
}

CTask *CTaskComplexUseAttractor::ControlSubTask(CPed *pPed)
{
    if (m_pAttractor && m_pAttractor->GetEntity() && m_pAttractor->GetEntity()->GetType() == ENTITY_TYPE_OBJECT &&
        ((CObject *)m_pAttractor->GetEntity())->m_nObjectFlags.bHasBeenShattered)
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    return m_pSubTask;
}

CTaskComplexWaitForDryWeather::CTaskComplexWaitForDryWeather()
{
}

CTaskComplexWaitForDryWeather::~CTaskComplexWaitForDryWeather()
{
}

CTask *CTaskComplexWaitForDryWeather::CreateNextSubTask(CPed *pPed)
{
    if (!CWeather::IsRaining())
        return NULL;
    return CreateFirstSubTask(pPed);
}

CTask *CTaskComplexWaitForDryWeather::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskSimpleStandStill(1000, false, false, 8.0f);
}

CTask *CTaskComplexWaitForDryWeather::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexWaitForBus::CTaskComplexWaitForBus()
    : m_pBus(NULL)
{
}

CTaskComplexWaitForBus::~CTaskComplexWaitForBus()
{
}

CTask *CTaskComplexWaitForBus::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskSimpleWaitForBus();
}

CTask *CTaskComplexWaitForBus::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_WAIT_FOR_BUS:
    {
        CTaskSimpleWaitForBus *pTaskSimpleWaitForBus = (CTaskSimpleWaitForBus *)m_pSubTask;
        m_pBus = pTaskSimpleWaitForBus->GetBus();
        pNextSubTask = new CTaskComplexEnterCarAsPassenger(m_pBus, 0, false);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
    {
        // on the bus: the ped rides off with it, paying the player if the player is on board
        pPed->m_nPedFlags.bDontDragMeOutCar = true;
        pPed->m_nFlags.bRemoveFromWorld = true;
        CPlayerPed *pPlayerPed = FindPlayerPed(-1);
        if (pPlayerPed && (m_pBus->IsPassenger(pPlayerPed) || m_pBus->IsDriver(pPlayerPed) == true))
            pPlayerPed->CollectBusFare();
        break;
    }
    }
    return pNextSubTask;
}

CTask *CTaskComplexWaitForBus::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

const float CTaskSimpleWaitForBus::ms_fBoardBusThresholdSpeed = 0.005f;

CTaskSimpleWaitForBus::CTaskSimpleWaitForBus()
    : m_pBus(NULL)
{
}

CTaskSimpleWaitForBus::~CTaskSimpleWaitForBus()
{
}

bool CTaskSimpleWaitForBus::ProcessPed(CPed *pPed)
{
    CEntity **pVehicles = pPed->GetPedIntelligence()->GetNearbyVehicles();
    const int N = CEntityScanner::MAX_NUM_ENTITIES;
    int i = 0;
    for (i = 0; i < N; i++)
    {
        CEntity *p = pVehicles[i];
        if (p)
        {
            CVehicle *pVehicle = (CVehicle *)p;
            if (pVehicle->m_nVehicleFlags.bIsBus)
            {
                // a bus that has (nearly) stopped, with a seat free
                CVehicle *pBus = pVehicle;
                if (pBus->m_vecMoveSpeed.MagnitudeSqr() < ms_fBoardBusThresholdSpeed * ms_fBoardBusThresholdSpeed &&
                    pBus->m_nNumPassengers < pBus->m_nMaxPassengers - 1)
                {
                    m_pBus = pBus;
                    return true;
                }
            }
        }
    }
    return false;
}

const int CTaskSimpleWaitForPizza::ms_iPizzaWaitTime = 2000;

CTaskSimpleWaitForPizza::CTaskSimpleWaitForPizza()
    : m_timer()
{
}

CTaskSimpleWaitForPizza::~CTaskSimpleWaitForPizza()
{
}

bool CTaskSimpleWaitForPizza::ProcessPed(CPed *pPed)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iPizzaWaitTime);
    return m_timer.IsOutOfTime();
}

CTaskComplexSequence::CTaskComplexSequence()
    : m_iProgress(0),
      m_iRepeatMode(REPEAT_NOT),
      m_iRepeatProgress(0),
      m_bCanBeEmptied(false),
      m_iRefCount(0)
{
    int i;
    for (i = 0; i < MAX_SEQUENCE_SIZE; i++)
        m_tasks[i] = NULL;
}

CTaskComplexSequence::~CTaskComplexSequence()
{
    Flush();
}

void CTaskComplexSequence::Flush()
{
    int i;
    for (i = 0; i < MAX_SEQUENCE_SIZE; i++)
    {
        if (m_tasks[i])
            delete m_tasks[i];
        m_tasks[i] = NULL;
    }
    m_iProgress = 0;
    m_iRepeatMode = REPEAT_NOT;
    m_iRepeatProgress = 0;
}

int CTaskComplexSequence::GetTaskType() const
{
    return CTaskTypes::TASK_COMPLEX_SEQUENCE;
}

CTask *CTaskComplexSequence::CreateNextSubTask(CPed *pPed)
{
    return CreateNextSubTask(pPed, m_iProgress, m_iRepeatProgress);
}

CTask *CTaskComplexSequence::CreateNextSubTask(CPed *pPed, int &iProgress, int &iRepeatProgress)
{
    // the line table: pNextSubTask (3652), the increment (3661), the plain mode first (3662-3664), the repeat
    // mode's wrap (3677-3683), its two clones at depths 2 and 3 (3687, 3693), one return (3704)
    CTask *pNextSubTask = NULL;
    iProgress++;
    if (m_iRepeatMode == REPEAT_NOT)
    {
        if (iProgress != MAX_SEQUENCE_SIZE && m_tasks[iProgress])
            pNextSubTask = m_tasks[iProgress]->Clone();
        else
            pNextSubTask = NULL;
    }
    else
    {
        // past the last task: back to the first, one more time through
        if (iProgress == MAX_SEQUENCE_SIZE || !m_tasks[iProgress])
        {
            iProgress = 0;
            iRepeatProgress++;
        }
        if (m_iRepeatMode == REPEAT_FOREVER)
            pNextSubTask = m_tasks[iProgress]->Clone();
        else
        {
            // a repeat count: done once it has gone through that many times
            if (iRepeatProgress == m_iRepeatMode)
                pNextSubTask = NULL;
            else
                pNextSubTask = m_tasks[iProgress]->Clone();
        }
    }
    return pNextSubTask;
}

CTask *CTaskComplexSequence::CreateFirstSubTask(CPed *pPed)
{
    return CreateFirstSubTask(pPed, m_iProgress, m_iRepeatProgress);
}

CTask *CTaskComplexSequence::CreateFirstSubTask(CPed *pPed, int &iProgress, int &iRepeatProgress)
{
    if (0 == m_tasks[iProgress])
    {
        return NULL;
    }
    else
    {
        return m_tasks[iProgress]->Clone();
    }
}

CTask *CTaskComplexSequence::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

bool CTaskComplexSequence::AddTask(CTask *pTask)
{
    int i;
    for (i = 0; i < 8; i++)
    {
        if (!m_tasks[i])
        {
            m_tasks[i] = pTask;
            return true;
        }
    }
    if (pTask)
        delete pTask;
    return false;
}

void CTaskComplexSequence::AddTask(const int index, CTask *pTask)
{
    if (index < MAX_SEQUENCE_SIZE)
    {
        if (m_tasks[index])
            delete m_tasks[index];
        m_tasks[index] = pTask;
    }
    else if (pTask)
        delete pTask;
}

int CTaskSequences::ms_iActiveSequence = -1;
bool CTaskSequences::ms_bIsOpened[MAX_NUM_SEQUENCE_TASKS];
CTaskComplexSequence CTaskSequences::ms_taskSequence[MAX_NUM_SEQUENCE_TASKS];

void CTaskSequences::Save()
{
    CGenericGameStorage::SaveDataToWorkBuffer(CTheScripts::ScriptSequenceTaskArray, 256);
    CGenericGameStorage::SaveDataToWorkBuffer(ms_bIsOpened, 64);
    for (int i = 0; i < MAX_NUM_SEQUENCE_TASKS; i++)
    {
        int ti;
        for (ti = 0; ti < CTaskComplexSequence::MAX_SEQUENCE_SIZE; ti++)
        {
            CTask *task = (CTask *)ms_taskSequence[i].GetTask(ti);
            int taskType;
            if (task)
            {
                taskType = task->GetTaskType();
                CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
                task->Serialize();
            }
            else
            {
                // an empty slot
                taskType = -1;
                CGenericGameStorage::SaveDataToWorkBuffer(&taskType, 4);
            }
        }
    }
}

void CTaskSequences::Load()
{
    CGenericGameStorage::LoadDataFromWorkBuffer(CTheScripts::ScriptSequenceTaskArray, 256);
    CGenericGameStorage::LoadDataFromWorkBuffer(ms_bIsOpened, 64);
    for (int i = 0; i < MAX_NUM_SEQUENCE_TASKS; i++)
    {
        int ti;
        for (ti = 0; ti < CTaskComplexSequence::MAX_SEQUENCE_SIZE; ti++)
        {
            int taskType = 0;
            CGenericGameStorage::LoadDataFromWorkBuffer(&taskType, 4);
            if (taskType != -1)
            {
                CTask *task = CTask::CreateTask();
                if (task)
                    ms_taskSequence[i].AddTask(ti, task);
            }
        }
    }
}

void CTaskSequences::Init()
{
    ms_iActiveSequence = -1;
    int i;
    for (i = 0; i < MAX_NUM_SEQUENCE_TASKS; i++)
    {
        ms_bIsOpened[i] = false;
        ms_taskSequence[i].Flush();
    }
}

void CTaskSequences::CleanUpForShutdown()
{
    int i;
    for (i = 0; i < MAX_NUM_SEQUENCE_TASKS; i++)
    {
        ms_bIsOpened[i] = false;
        ms_taskSequence[i].Flush();
    }
}

int32 CTaskSequences::GetAvailableSlot(Bool8 bSequenceForMission)
{
    int32 iSequenceID = -1;
    int32 i;
    int32 StartIndex, EndIndex;
    // the first half of the slots is for ambient sequences, the second for missions'
    if (bSequenceForMission)
    {
        StartIndex = MAX_NUM_SEQUENCE_TASKS / 2;
        EndIndex = MAX_NUM_SEQUENCE_TASKS;
    }
    else
    {
        StartIndex = 0;
        EndIndex = MAX_NUM_SEQUENCE_TASKS / 2;
    }

    for (i = StartIndex; i < EndIndex; i++)
    {
        if (!ms_bIsOpened[i])
        {
            const CTaskComplexSequence &sequence = ms_taskSequence[i];
            if (sequence.IsEmpty())
            {
                iSequenceID = i;
                break;
            }
        }
    }
    return iSequenceID;
}

CTaskComplexBeInGroup::CTaskComplexBeInGroup(const int iGroupID, const bool bIsLeader)
    : m_iGroupID(iGroupID),
      m_bIsLeader(bIsLeader),
      m_pPed(NULL),
      m_pTaskMainGroup(NULL),
      m_iTaskMainGroupType(CTaskTypes::TASK_NONE),
      m_pTaskSecondaryGroup(NULL),
      m_iTaskSecondaryGroupSlot(-1)
{
}

CTaskComplexBeInGroup::~CTaskComplexBeInGroup()
{
}

bool CTaskComplexBeInGroup::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        CPedGroupIntelligence *pGroupIntelligence = CPedGroups::ms_groups[m_iGroupID].GetGroupIntelligence();
        if (m_pTaskMainGroup)
        {
            if (CTask::IsTaskPtr((void *)m_pTaskMainGroup) == true)
                pGroupIntelligence->ReportFinishedTask(pPed, *m_pTaskMainGroup);
            m_pTaskMainGroup = NULL;
        }
        if (m_pTaskSecondaryGroup)
        {
            if (CTask::IsTaskPtr((void *)m_pTaskSecondaryGroup) == true)
                pGroupIntelligence->ReportFinishedTask(pPed, *m_pTaskSecondaryGroup);
            m_pTaskSecondaryGroup = NULL;
        }
    }
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexBeInGroup::CreateNextSubTask(CPed *pPed)
{
    CPedGroupIntelligence *pGroupIntelligence = CPedGroups::ms_groups[m_iGroupID].GetGroupIntelligence();
    pGroupIntelligence->ReportFinishedTask(pPed, *m_pSubTask);
    const CTask *pTask = pGroupIntelligence->GetTaskMain(pPed);
    if (pTask)
    {
        m_pTaskMainGroup = pTask;
        m_iTaskMainGroupType = pTask->GetTaskType();
        return pTask->Clone();
    }
    m_pTaskMainGroup = NULL;
    m_iTaskMainGroupType = CTaskTypes::TASK_NONE;
    return NULL;
}

CTask *CTaskComplexBeInGroup::CreateFirstSubTask(CPed *pPed)
{
    m_pPed = pPed;
    REGREF(pPed, (CEntity **)&m_pPed);
    CPedGroupIntelligence *pGroupIntelligence = CPedGroups::ms_groups[m_iGroupID].GetGroupIntelligence();
    const CTask *pTask = pGroupIntelligence->GetTaskMain(pPed);
    if (pTask)
    {
        m_pTaskMainGroup = pTask;
        m_iTaskMainGroupType = pTask->GetTaskType();
        return pTask->Clone();
    }
    m_pTaskMainGroup = NULL;
    m_iTaskMainGroupType = CTaskTypes::TASK_NONE;
    return NULL;
}

CTask *CTaskComplexBeInGroup::ControlSubTask(CPed *pPed)
{
    MonitorSecondaryGroupTask(pPed);
    CTask *pReturnTask = MonitorMainGroupTask(pPed);
    return pReturnTask;
}

CTask *CTaskComplexBeInGroup::MonitorMainGroupTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;

    CPedGroupIntelligence *pGroupIntelligence = CPedGroups::ms_groups[m_iGroupID].GetGroupIntelligence();

    const CTask *pTask = pGroupIntelligence->GetTaskMain(pPed);
    if (0 == pTask)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
        {
            m_pTaskMainGroup = NULL;
            m_iTaskMainGroupType = CTaskTypes::TASK_NONE;
            pReturnTask = NULL;
        }
    }
    else
    {
        if (pTask != m_pTaskMainGroup || pTask->GetTaskType() != m_iTaskMainGroupType)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                m_pTaskMainGroup = pTask;
                m_iTaskMainGroupType = pTask->GetTaskType();
                pReturnTask = pTask->Clone();
            }
        }
    }
    return pReturnTask;
}

void CTaskComplexBeInGroup::MonitorSecondaryGroupTask(CPed *pPed)
{
    CPedGroupIntelligence *pGroupIntelligence = CPedGroups::ms_groups[m_iGroupID].GetGroupIntelligence();

    const CTask *pTaskSecondaryGroup = pGroupIntelligence->GetTaskSecondary(pPed);
    const int iSecondarySlot = pGroupIntelligence->GetTaskSecondarySlot(pPed);

    CTask *pTaskSecondaryPerformed = NULL;
    if (iSecondarySlot >= 0)
        pTaskSecondaryPerformed = pPed->GetPedIntelligence()->GetTaskSecondary(iSecondarySlot);

    if (m_pTaskSecondaryGroup && m_pTaskSecondaryGroup == pTaskSecondaryGroup && 0 == pTaskSecondaryPerformed)
    {
        pGroupIntelligence->ReportFinishedTask(pPed, *pTaskSecondaryGroup);
        m_pTaskSecondaryGroup = NULL;
        m_iTaskSecondaryGroupSlot = -1;
    }
    else if (pTaskSecondaryGroup != m_pTaskSecondaryGroup)
    {
        if (pPed->GetPedIntelligence()->GetTaskSecondary(m_iTaskSecondaryGroupSlot))
            pPed->GetPedIntelligence()
                ->GetTaskSecondary(m_iTaskSecondaryGroupSlot)
                ->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);

        if (0 == pTaskSecondaryPerformed ||
            pTaskSecondaryPerformed->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
        {
            m_pTaskSecondaryGroup = pTaskSecondaryGroup;
            m_iTaskSecondaryGroupSlot = iSecondarySlot;
            if (pTaskSecondaryGroup)
                pPed->GetPedIntelligence()->AddTaskSecondary(pTaskSecondaryGroup->Clone(), iSecondarySlot);
        }
    }
}

const int CTaskComplexUsePairedAttractor::ms_iUseAttractorAloneTime = 10000;

CTaskComplexUsePairedAttractor::CTaskComplexUsePairedAttractor(CPedAttractor *pPedAttractor)
    : m_pPedAttractor(pPedAttractor),
      m_pPartnerPed(NULL),
      m_bIsLeader(false),
      m_pCurrentEffectPair(NULL),
      m_iPartnerProgress(0),
      m_iSoloProgress(0)
{
}

CTaskComplexUsePairedAttractor::~CTaskComplexUsePairedAttractor()
{
}

void CTaskComplexUsePairedAttractor::SeekPartnership(CPed *pPed)
{
    const CScriptedEffectPairs &effectPairs = CScripted2dEffects::GetEffectPairs(m_pPedAttractor->GetEffect());
    if (effectPairs.m_iNoOfPairs >= 1)
    {
        int i;
        for (i = 0; i < CScriptedEffectPairs::MAX_NUM_EFFECT_PAIRS; i++)
        {
            const int index = (m_iPartnerProgress + i + CScriptedEffectPairs::MAX_NUM_EFFECT_PAIRS) %
                              CScriptedEffectPairs::MAX_NUM_EFFECT_PAIRS;
            const CScriptedEffectPair &effectPair = effectPairs.m_pairs[index];
            if (effectPair.m_iEffect1 != -1 && effectPair.m_iEffect2 != -1)
            {
                const C2dEffect *pPartnerEffect = &CScripted2dEffects::ms_effects[effectPair.m_iEffect2];
                CPed *pPartnerPed = GetPedAttractorManager()->GetPedUsingEffect(pPartnerEffect, NULL);
                if (pPartnerPed)
                {
                    CTask *pPartnerTask = pPartnerPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_COMPLEX_USE_PAIRED_ATTRACTOR);
                    if (pPartnerTask)
                    {
                        CTaskComplexUsePairedAttractor *pPartnerTaskUsePairedAttractor =
                            (CTaskComplexUsePairedAttractor *)pPartnerTask;
                        if (0 == pPartnerTaskUsePairedAttractor->m_pPartnerPed && 0 == m_pPartnerPed)
                        {
                            m_iPartnerProgress = index;
                            SetPartnership(pPartnerPed, true, &effectPair);
                            pPartnerTaskUsePairedAttractor->SetPartnership(pPed, false, &effectPair);
                        }
                    }
                }
            }
        }
    }
}

void CTaskComplexUsePairedAttractor::SetPartnership(CPed *pPartnerPed, const bool bIsLeader,
                                                    const CScriptedEffectPair *pCurrentEffectPair)
{
    m_pPartnerPed = pPartnerPed;
    REGREF(m_pPartnerPed, (CEntity **)&m_pPartnerPed);
    m_bIsLeader = bIsLeader;
    m_pCurrentEffectPair = pCurrentEffectPair;
}

void CTaskComplexUsePairedAttractor::ClearPartnership()
{
    if (m_pPartnerPed)
    {
        m_pPartnerPed->CleanUpOldReference((CEntity **)&m_pPartnerPed);
        m_pPartnerPed = NULL;
    }
    m_bIsLeader = false;
    m_pCurrentEffectPair = NULL;
}

CTask *CTaskComplexUsePairedAttractor::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_USE_SCRIPTED_ATTRACTOR:
        m_iSoloProgress++;
        if (!m_pPartnerPed)
        {
            if (CScripted2dEffects::ms_useAgainFlags[CScripted2dEffects::GetIndex(m_pPedAttractor->GetEffect())])
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_USE_SCRIPTED_ATTRACTOR, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ATTRACTOR_PARTNER_WAIT, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_ATTRACTOR_PARTNER_WAIT:
        if (!m_pPartnerPed)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_USE_SCRIPTED_ATTRACTOR, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR_PARTNER, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR_PARTNER:
    {
        if (m_bIsLeader)
            m_iPartnerProgress = (m_iPartnerProgress + 1 + CScriptedEffectPairs::MAX_NUM_EFFECT_PAIRS) %
                                 CScriptedEffectPairs::MAX_NUM_EFFECT_PAIRS;
        int iMode;
        if (m_bIsLeader)
            iMode = m_pCurrentEffectPair->m_iPartnerUseMode1;
        else
            iMode = m_pCurrentEffectPair->m_iPartnerUseMode2;
        switch (iMode)
        {
        case CScriptedEffectPair::MODE_USE_PARTNER_ONCE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CScriptedEffectPair::MODE_LOOK_FOR_ANOTHER_PARTNER:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_USE_SCRIPTED_ATTRACTOR, pPed);
            break;
        }
        ClearPartnership();
        break;
    }
    }
    return pNextSubTask;
}

CTask *CTaskComplexUsePairedAttractor::CreateFirstSubTask(CPed *pPed)
{
    ClearPartnership();
    return new CTaskComplexUseScriptedAttractor(m_pPedAttractor);
}

CTask *CTaskComplexUsePairedAttractor::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    switch (pReturnTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_USE_SCRIPTED_ATTRACTOR:
        if (0 == m_pPartnerPed)
            SeekPartnership(pPed);
        if (m_pPartnerPed)
        {
            if (m_pCurrentEffectPair->m_bUsePartnerImmediately)
                m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_ATTRACTOR_PARTNER_WAIT:
        if (0 == m_pPartnerPed)
        {
            ClearPartnership();
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        }
        else
        {
            CTask *pPartnerTask = m_pPartnerPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_USE_PAIRED_ATTRACTOR);
            if (pPartnerTask)
            {
                // Two calls (lines 4393 and 4415), merged into one with the task type selected.
                if (m_bIsLeader)
                {
                    if (m_pPartnerPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_ATTRACTOR_PARTNER_WAIT))
                        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
                }
                else
                {
                    if (m_pPartnerPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR_PARTNER))
                        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
                }
            }
            else
            {
                ClearPartnership();
                m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR_PARTNER:
        if (0 == m_pPartnerPed)
        {
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        }
        else
        {
            CTask *pPartnerTask = m_pPartnerPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_USE_PAIRED_ATTRACTOR);
            if (0 == pPartnerTask)
            {
                m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
            }
            else if (0 == m_pPartnerPed->GetPedIntelligence()->FindTaskActiveByType(
                              CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR_PARTNER) &&
                     0 == m_pPartnerPed->GetPedIntelligence()->FindTaskActiveByType(
                              CTaskTypes::TASK_COMPLEX_ATTRACTOR_PARTNER_WAIT))
            {
                m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
            }
        }
        break;
    }
    return pReturnTask;
}

CTask *CTaskComplexUsePairedAttractor::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_USE_SCRIPTED_ATTRACTOR:
        ClearPartnership();
        pSubTask = new CTaskComplexUseScriptedAttractor(m_pPedAttractor);
        break;
    case CTaskTypes::TASK_COMPLEX_ATTRACTOR_PARTNER_WAIT:
        if (m_bIsLeader)
            pSubTask = new CTaskComplexAttractorPartnerWait(m_bIsLeader, m_pCurrentEffectPair);
        else
        {
            CTask *pPartnerTask = m_pPartnerPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_USE_PAIRED_ATTRACTOR);
            CTaskComplexUsePairedAttractor *pPartnerTaskWaitForAttractorPartner =
                (CTaskComplexUsePairedAttractor *)pPartnerTask;
            pSubTask = new CTaskComplexAttractorPartnerWait(m_bIsLeader, m_pCurrentEffectPair);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR_PARTNER:
        if (m_bIsLeader)
            pSubTask = new CTaskComplexUseAttractorPartner(m_bIsLeader, m_pCurrentEffectPair);
        else
        {
            CTask *pPartnerTask = m_pPartnerPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_USE_PAIRED_ATTRACTOR);
            CTaskComplexUsePairedAttractor *pPartnerTaskWaitForAttractorPartner =
                (CTaskComplexUsePairedAttractor *)pPartnerTask;
            pSubTask = new CTaskComplexUseAttractorPartner(m_bIsLeader, m_pCurrentEffectPair);
        }
        break;
    case CTaskTypes::TASK_FINISHED:
        GetPedAttractorManager()->BroadcastDeparture(pPed, m_pPedAttractor);
        break;
    }
    return pSubTask;
}

CTaskComplexAttractorPartnerWait::CTaskComplexAttractorPartnerWait(const bool bIsLeader,
                                                                   const CScriptedEffectPair *pCurrentPair)
    : m_bIsLeader(bIsLeader),
      m_pCurrentPair(pCurrentPair)
{
}

CTaskComplexAttractorPartnerWait::~CTaskComplexAttractorPartnerWait()
{
}

CTask *CTaskComplexAttractorPartnerWait::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexAttractorPartnerWait::CreateFirstSubTask(CPed *pPed)
{
    int iSequenceTaskID;
    if (m_bIsLeader)
        iSequenceTaskID = m_pCurrentPair->m_iWaitingTask1;
    else
        iSequenceTaskID = m_pCurrentPair->m_iWaitingTask2;
    return new CTaskComplexUseSequence(iSequenceTaskID);
}

CTask *CTaskComplexAttractorPartnerWait::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexUseAttractorPartner::CTaskComplexUseAttractorPartner(const bool bIsLeader,
                                                                 const CScriptedEffectPair *pCurrentPair)
    : m_bIsLeader(bIsLeader),
      m_pCurrentPair(pCurrentPair)
{
}

CTaskComplexUseAttractorPartner::~CTaskComplexUseAttractorPartner()
{
}

CTask *CTaskComplexUseAttractorPartner::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexUseAttractorPartner::CreateFirstSubTask(CPed *pPed)
{
    int iSequenceTaskID;
    if (m_bIsLeader)
        iSequenceTaskID = m_pCurrentPair->m_iPartnerTask1;
    else
        iSequenceTaskID = m_pCurrentPair->m_iPartnerTask2;
    return new CTaskComplexUseSequence(iSequenceTaskID);
}

CTask *CTaskComplexUseAttractorPartner::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexUseScriptedAttractor::CTaskComplexUseScriptedAttractor(const CPedAttractor *pPedAttractor)
    : m_pPedAttractor(pPedAttractor)
{
}

CTaskComplexUseScriptedAttractor::~CTaskComplexUseScriptedAttractor()
{
}

CTask *CTaskComplexUseScriptedAttractor::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexUseScriptedAttractor::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask = NULL;
    int i;
    for (i = 0; i < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS; i++)
    {
        if (m_pPedAttractor->GetEffect() == &CScripted2dEffects::ms_effects[i])
        {
            const int iSequenceTaskID = CScripted2dEffects::ms_effectSequenceTaskIDs[i];
            pFirstSubTask = new CTaskComplexUseSequence(iSequenceTaskID);
            break;
        }
    }
    return pFirstSubTask;
}

CTask *CTaskComplexUseScriptedAttractor::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

const int CTaskComplexOnFire::ms_iMaxFleeTime = 100000;
const float CTaskComplexOnFire::ms_fSafeDistance = 1000.0f;
const float CTaskComplexOnFire::ms_fHealthRate = 500.0f;

CTaskComplexOnFire::CTaskComplexOnFire()
{
}

CTaskComplexOnFire::~CTaskComplexOnFire()
{
}

// The DWARF has a local pNextSubTask (line 4711), the switch spans lines 4712-4723 and the original emits
// CreateSubTask before CreateFirstSubTask, so a case here called it (with a type it returns NULL for, inlined away).
// Which cases the switch had is unconfirmed: none left code.
CTask *CTaskComplexOnFire::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexOnFire::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY);
}

CTask *CTaskComplexOnFire::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (pPed->m_nPhysicalFlags.bIsInWater && pPed->m_pFire)
        pPed->m_pFire->Extinguish();

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        if (!pPed->m_pFire)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                pReturnTask = NULL;
        }
        else
        {
            if (CLocalisation::PedsOnFire())
                pPed->Say(CONTEXT_GLOBAL_PAIN_ON_FIRE, 0, 0.1f, false, false, false);
            CPedDamageResponse damageResponse;
            ComputeFireDamage(pPed, damageResponse);
            if (damageResponse.m_bKilled && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DIE);
                CEventHandler::RegisterKill(pPed, pPed->m_pFire->m_pEntityStartedFire, WEAPONTYPE_MOLOTOV, false);
            }
        }
        break;
    }
    return pReturnTask;
}

void CTaskComplexOnFire::ComputeFireDamage(CPed *pPed, CPedDamageResponse &damageResponse)
{
    if (!pPed->m_nPhysicalFlags.bNotDamagedByFlames)
    {
        CEntity *pInflictor = NULL;
        if (pPed->m_pFire)
            pInflictor = pPed->m_pFire->m_pEntityStartedFire;
        const float fDamage = pPed->FireDamageMultiplier * 500.0f * CTimer::GetTimeStep() / 1000.0f;
        CPedDamageResponseCalculator damageResponseCalculator(pInflictor, fDamage, WEAPONTYPE_FLAMETHROWER,
                                                              PED_SPHERE_CHEST, false);
        damageResponseCalculator.ComputeDamageResponse(pPed, damageResponse, false);
    }
}

CTask *CTaskComplexOnFire::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        pSubTask = new CTaskComplexSmartFleeEntity(FindPlayerPed(-1), false, 1000.0f, 100000,
                                                   CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                                   CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_COMPLEX_DIE:
        pSubTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0,
                                       false);
        break;
    }
    return pSubTask;
}

const int CTaskSimplePlayerOnFire::ms_iOnFireTime = 5000;

CTaskSimplePlayerOnFire::CTaskSimplePlayerOnFire()
    : m_timer(),
      m_bAddedDamageEvent(false)
{
}

CTaskSimplePlayerOnFire::~CTaskSimplePlayerOnFire()
{
}

bool CTaskSimplePlayerOnFire::ProcessPed(CPed *pPed)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iOnFireTime);

    if (!pPed->m_pFire)
        return true;

    if (m_timer.IsOutOfTime() || pPed->GetPedIntelligence()->GetTaskSwim())
    {
        pPed->m_pFire->Extinguish();
        return true;
    }

    if (CWorld::Players[0].pPed == pPed && CWorld::Players[0].FireProof)
        return false;
    else
    {
        CPedDamageResponse damageResponse;
        CTaskComplexOnFire::ComputeFireDamage(pPed, damageResponse);
        if (damageResponse.m_bKilled)
        {
            if (!m_bAddedDamageEvent)
            {
                if (CLocalisation::PedsOnFire())
                    pPed->Say(CONTEXT_GLOBAL_PAIN_ON_FIRE, 0, 0.1f, 0, 0, 0);
                CEventDamage event(NULL, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_FLAMETHROWER, PED_SPHERE_CHEST, 0,
                                   false, pPed->m_nPedFlags.bInVehicle);
                event.m_pedDamageResponse = damageResponse;
                pPed->GetPedIntelligence()->AddEvent(event, false);
                m_bAddedDamageEvent = true;
                return false;
            }
            else
                return true;
        }
        else
        {
            if (CLocalisation::PedsOnFire())
                pPed->Say(CONTEXT_GLOBAL_PAIN_ON_FIRE, 0, 0.1f, 0, 0, 0);
        }
    }
    return false;
}

bool CTaskSimpleTogglePedThreatScanner::ProcessPed(CPed *pPed)
{
    pPed->GetPedIntelligence()->SetPedThreatScannerActivationState(m_bActivatedEverywhere, m_bActivatedInVehicle,
                                                                   m_bActivatedDuringScriptCommands);
    return true;
}

bool CTaskSimpleTriggerEvent::ProcessPed(CPed *pPed)
{
    pPed->GetPedIntelligence()->AddEvent(*m_pEvent, false);
    return true;
}

CTaskSimpleIKManager::CTaskSimpleIKManager()
{
    for (int32 i = 0; i < 4; i++)
        m_pIKChainTasks[i] = NULL;
    m_aborting = false;
}

CTaskSimpleIKManager::~CTaskSimpleIKManager()
{
    int32 i;
    for (i = 0; i < 4; i++)
    {
        if (m_pIKChainTasks[i])
            delete m_pIKChainTasks[i];
    }
}

CTask *CTaskSimpleIKManager::Clone() const
{
    CTaskSimpleIKManager *pTask = new CTaskSimpleIKManager();

    for (int32 i = 0; i < 4; i++)
    {
        if (m_pIKChainTasks[i])
            pTask->AddIKChainTask((CTaskSimpleIKChain *)m_pIKChainTasks[i]->Clone(), i);
    }

    return pTask;
}

bool CTaskSimpleIKManager::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        int32 i;
        for (i = 0; i < 4; i++)
        {
            if (m_pIKChainTasks[i])
            {
                delete m_pIKChainTasks[i];
                m_pIKChainTasks[i] = NULL;
            }
        }
        return true;
    }
    m_aborting = true;
    return false;
}

bool CTaskSimpleIKManager::ProcessPed(CPed *pPed)
{
    if (m_aborting)
        return true;

    bool8 endTask = true;

    for (int32 i = 0; i < 4; i++)
    {
        if (m_pIKChainTasks[i])
        {
            if (m_pIKChainTasks[i]->ProcessPed(pPed) == true)
            {
                delete m_pIKChainTasks[i];
                m_pIKChainTasks[i] = NULL;
            }
            else
                endTask = false;
        }
    }

    if (endTask)
        return true;
    return false;
}

int32 CTaskSimpleIKManager::AddIKChainTask(CTaskSimpleIKChain *pIKChainTask, int32 slotID)
{
    if (slotID < 0)
    {
        for (int32 i = 0; i < 4; i++)
        {
            if (m_pIKChainTasks[i] == NULL)
            {
                m_pIKChainTasks[i] = pIKChainTask;
                return i;
            }
        }
        return 0;
    }
    else
    {
        m_pIKChainTasks[slotID] = pIKChainTask;
    }

    return slotID;
}

void CTaskSimpleIKManager::RemoveIKChainTask(int32 slotID)
{
    delete m_pIKChainTasks[slotID];
    m_pIKChainTasks[slotID] = NULL;
}

void CTaskSimpleIKManager::BlendOut(int32 slotID, int32 blendOutTime)
{
    m_pIKChainTasks[slotID]->BlendOut(blendOutTime);
}

bool8 CTaskSimpleIKManager::IsSlotEmpty(int32 slotID)
{
    return m_pIKChainTasks[slotID] == NULL;
}

CTaskSimpleIKChain *CTaskSimpleIKManager::GetTaskAtSlot(int32 slotID)
{
    return m_pIKChainTasks[slotID];
}

CTaskSimpleIKChain::CTaskSimpleIKChain(char *idString, int32 effectorBoneTag, RwV3d effectorVec, int32 pivotBoneTag,
                                       CEntity *pEntity, int32 offsetBoneTag, RwV3d offsetPos, float speed, int32 time,
                                       int32 blendTime)
{
    m_pIKChain = NULL;
    m_time = time;
    m_blendTime = blendTime;
    m_effectorBoneTag = effectorBoneTag;
    m_effectorVec = effectorVec;
    m_pivotBoneTag = pivotBoneTag;
    m_pEntity = pEntity;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    if (m_pEntity)
    {
        REGREF(m_pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
    m_isBlendingOut = false;
}

CTaskSimpleIKChain::~CTaskSimpleIKChain()
{
    if (m_pIKChain)
        g_ikChainMan.RemoveIKChain(m_pIKChain);
    if (m_pEntity)
        m_pEntity->CleanUpOldReference(&m_pEntity);
}

CTask *CTaskSimpleIKChain::Clone() const
{
    // The ignored idString's literal is a stand-in (#1021, undecidable): the original module created one more uniquely
    // named global (a string literal, as in OSWrapperInt.cpp) before ms_entries's array destructor, which is
    // __cxx_global_array_dtor.16 in both originals (armv7 and arm64) and .15 without it. Where that literal was can't
    // be told: an unused parameter of an inlined callee gets no DIE whether it is passed NULL or a literal, a dead
    // literal leaves no code or data on either architecture, and the name counter only says that there was one.
    CTaskSimpleIKChain *pTask =
        new CTaskSimpleIKChain("Clone", m_effectorBoneTag, m_effectorVec, m_pivotBoneTag, m_pEntity, m_offsetBoneTag,
                               m_offsetPos, m_speed, m_time, m_blendTime);
    if (m_pIKChain)
    {
        pTask->m_blend = m_blend;
        pTask->m_endTime = m_endTime;
        pTask->m_targetBlend = m_targetBlend;
        pTask->m_targetTime = m_targetTime;
    }
    return pTask;
}

bool CTaskSimpleIKChain::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return true;
    BlendOut(250);
    return false;
}

bool8 CTaskSimpleIKChain::CreateIKChain(CPed *pPed)
{
    m_pIKChain = g_ikChainMan.AddIKChain("", 3, pPed, m_effectorBoneTag, m_effectorVec, m_pivotBoneTag, m_pEntity,
                                         m_offsetBoneTag, m_offsetPos, m_speed, 3);
    return m_pIKChain != NULL;
}

void CTaskSimpleIKChain::BlendOut(int32 blendOutTime)
{
    if (m_isBlendingOut)
        return;
    if (m_time == -1)
        m_time = 0;
    m_endTime = CTimer::GetTimeInMilliseconds() + blendOutTime;
    m_isBlendingOut = true;
}

IKChain_c *CTaskSimpleIKChain::GetIKChain()
{
    return m_pIKChain;
}

bool CTaskSimpleIKChain::ProcessPed(CPed *pPed)
{
    int32 currTime = CTimer::GetTimeInMilliseconds();
    int32 timeStep = (int32)(CTimer::GetTimeStepInSeconds() * 1000.0f);

    if (m_pIKChain == NULL)
    {
        if (m_nonNullEntity && m_pEntity == NULL)
            return true;
        if (!CreateIKChain(pPed))
            return true;
        int32 currTime = CTimer::GetTimeInMilliseconds();
        m_endTime = m_time;
        if (m_time != -1)
            m_endTime += currTime;
        m_targetBlend = 1.0f;
        m_targetTime = currTime + m_blendTime;
        m_pIKChain->SetBlend(m_blend);
    }
    else
    {
        if (m_time != -1 && currTime > m_endTime)
        {
            g_ikChainMan.RemoveIKChain(m_pIKChain);
            m_pIKChain = NULL;
            return true;
        }
        if (m_nonNullEntity && m_pEntity == NULL)
        {
            m_nonNullEntity = false;
            m_pIKChain->UpdateTarget(false);
            BlendOut(250);
        }
        if (m_time != -1 && currTime >= m_endTime - m_blendTime)
        {
            m_targetBlend = 0.0f;
            m_targetTime = m_endTime;
        }
        if (m_targetTime < currTime)
        {
            m_blend = m_targetBlend;
        }
        else
        {
            float d = (float)(timeStep) / (float)(m_targetTime - currTime - timeStep);
            if (d > 1.0f)
                d = 1.0f;
            m_blend += (m_targetBlend - m_blend) * d;
        }
        m_pIKChain->SetBlend(m_blend);
    }
    return false;
}

CTaskSimpleIKLookAt::CTaskSimpleIKLookAt(char *idString, CEntity *pEntity, int32 time, int32 offsetBoneTag,
                                         RwV3d offsetPos, bool8 useTorso, float speed, int32 blendTime, int32 priority)
{
    RwV3d dir = {0.0f, 0.05f, 0.0f};
    m_pIKChain = NULL;
    m_time = time;
    m_blendTime = blendTime;
    m_effectorBoneTag = BONETAG_HEAD;
    m_effectorVec = dir;
    m_pEntity = pEntity;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_useTorso = useTorso;
    m_blend = 0.0f;
    m_priority = priority;
    m_isBlendingOut = false;
    if (m_pEntity)
    {
        REGREF(m_pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
}

CTaskSimpleIKLookAt::~CTaskSimpleIKLookAt()
{
}

CTask *CTaskSimpleIKLookAt::Clone() const
{
    CTaskSimpleIKLookAt *pTask = new CTaskSimpleIKLookAt(NULL, m_pEntity, m_time, m_offsetBoneTag, m_offsetPos,
                                                         m_useTorso, m_speed, m_blendTime, m_priority);
    if (m_pIKChain)
    {
        pTask->m_blend = m_blend;
        pTask->m_endTime = m_endTime;
        pTask->m_targetBlend = m_targetBlend;
        pTask->m_targetTime = m_targetTime;
        pTask->m_pivotBoneTag = m_pivotBoneTag;
    }

    return pTask;
}

bool8 CTaskSimpleIKLookAt::CreateIKChain(CPed *pPed)
{
    m_pivotBoneTag = BONETAG_NECK;
    m_pIKChain = g_ikChainMan.AddIKChain("", 0, pPed, m_effectorBoneTag, m_effectorVec, m_pivotBoneTag, m_pEntity,
                                         m_offsetBoneTag, m_offsetPos, m_speed, m_priority);
    if (m_pIKChain)
    {
        m_pIKChain->ClampLimits(BONETAG_HEAD, false, true, false, 1);
        return true;
    }
    return false;
}

void CTaskSimpleIKLookAt::UpdateLookAtInfo(char *idString, CPed *pPed, CEntity *pEntity, int32 time,
                                           int32 offsetBoneTag, RwV3d offsetPos, bool8 useTorso, float speed,
                                           int32 blendTime, int32 priority)
{
    TIDYREF(m_pEntity, &m_pEntity);
    m_pEntity = pEntity;
    if (pEntity)
    {
        REGREF(pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_useTorso = useTorso;
    m_time = time;
    m_blendTime = blendTime;

    int32 currTime = CTimer::GetTimeInMilliseconds();
    m_endTime = currTime + m_time;
    m_targetBlend = 1.0f;
    m_targetTime = currTime + m_blendTime;
    m_isBlendingOut = false;

    if (m_pIKChain)
    {
        m_pIKChain->UpdateEntity(m_pEntity);
        m_pIKChain->UpdateOffset(m_offsetBoneTag, m_offsetPos);
        m_pIKChain->UpdateTarget(true);
    }
}

CEntity *CTaskSimpleIKLookAt::GetLookAtEntity()
{
    return m_pEntity;
}

CVector CTaskSimpleIKLookAt::GetLookAtOffset()
{
    return CVector(m_offsetPos);
}

CTaskSimpleIKPointArm::CTaskSimpleIKPointArm(char *idString, int32 armId, CEntity *pEntity, int32 offsetBoneTag,
                                             RwV3d offsetPos, float speed, int32 blendTime)
{
    RwV3d dir = {0.05f, 0.0f, 0.0f};

    m_armId = armId;

    m_pIKChain = NULL;
    m_blendTime = blendTime;
    if (m_armId == 0)
        m_effectorBoneTag = BONETAG_R_HAND;
    else
        m_effectorBoneTag = BONETAG_L_HAND;
    m_effectorVec = dir;
    m_pEntity = pEntity;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_blend = 0.0f;
    m_time = IK_TASK_TIME_FOREVER;
    m_isBlendingOut = false;
    if (m_pEntity)
    {
        REGREF(m_pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
}

CTaskSimpleIKPointArm::~CTaskSimpleIKPointArm()
{
}

CTask *CTaskSimpleIKPointArm::Clone() const
{
    CTaskSimpleIKPointArm *pTask =
        new CTaskSimpleIKPointArm(NULL, m_armId, m_pEntity, m_offsetBoneTag, m_offsetPos, m_speed, m_blendTime);
    if (m_pIKChain)
    {
        pTask->m_blend = m_blend;
        pTask->m_endTime = m_endTime;
        pTask->m_targetBlend = m_targetBlend;
        pTask->m_targetTime = m_targetTime;
    }
    return pTask;
}

bool8 CTaskSimpleIKPointArm::CreateIKChain(CPed *pPed)
{
    m_pivotBoneTag = BONETAG_NECK;
    RwV3d dir;
    int32 slotId;
    if (m_armId == 0)
        slotId = 1;
    else
        slotId = 2;
    m_pIKChain = g_ikChainMan.AddIKChain("", slotId, pPed, m_effectorBoneTag, m_effectorVec, m_pivotBoneTag, m_pEntity,
                                         m_offsetBoneTag, m_offsetPos, m_speed, 3);
    return m_pIKChain != NULL;
}

void CTaskSimpleIKPointArm::UpdatePointArmInfo(char *idString, CEntity *pEntity, int32 offsetBoneTag, RwV3d offsetPos,
                                               float speed, int32 blendTime)
{
    TIDYREF(m_pEntity, &m_pEntity);
    m_pEntity = pEntity;
    if (pEntity)
    {
        REGREF(pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_blendTime = blendTime;
    int32 currTime = CTimer::GetTimeInMilliseconds();
    m_endTime = currTime + IK_TASK_TIME_FOREVER;
    m_targetBlend = 1.0f;
    m_targetTime = currTime + blendTime;
    m_isBlendingOut = false;
    if (m_pIKChain)
    {
        m_pIKChain->UpdateEntity(m_pEntity);
        m_pIKChain->UpdateOffset(m_offsetBoneTag, m_offsetPos);
        m_pIKChain->UpdateTarget(true);
    }
}

CEntity *CTaskSimpleIKPointArm::GetPointAtEntity()
{
    return m_pEntity;
}

CTaskSimpleTriggerLookAt::CTaskSimpleTriggerLookAt(CEntity *pEntity, int32 time, int32 offsetBoneTag, RwV3d offsetPos,
                                                   bool8 useTorso, float speed, int32 blendTime, int32 priority)
{
    m_pEntity = pEntity;
    m_time = time;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_useTorso = useTorso;
    m_speed = speed;
    m_blendTime = blendTime;
    m_priority = priority;
    if (m_pEntity)
    {
        REGREF(m_pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
}

CTaskSimpleTriggerLookAt::~CTaskSimpleTriggerLookAt()
{
    if (m_pEntity)
        m_pEntity->CleanUpOldReference(&m_pEntity);
}

CTask *CTaskSimpleTriggerLookAt::Clone() const
{
    int32 offsetBoneTag = m_offsetBoneTag;
    int32 time = m_time;

    if (offsetBoneTag >= 0)
    {
        if (m_pEntity == NULL)
        {
            offsetBoneTag = -1;
            time = 100;
        }
    }

    return new CTaskSimpleTriggerLookAt(m_pEntity, time, offsetBoneTag, m_offsetPos, m_useTorso, m_speed, m_blendTime,
                                        m_priority);
}

bool CTaskSimpleTriggerLookAt::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return true;
}

bool CTaskSimpleTriggerLookAt::ProcessPed(CPed *pPed)
{
    if (m_nonNullEntity && !m_pEntity)
        return true;
    g_ikChainMan.LookAt("TaskTriggerLookAt", pPed, m_pEntity, m_time, m_offsetBoneTag, &m_offsetPos, m_useTorso,
                        m_speed, m_blendTime, m_priority, false);
    return true;
}

CTaskSimpleClearLookAt::CTaskSimpleClearLookAt()
{
}

CTaskSimpleClearLookAt::~CTaskSimpleClearLookAt()
{
}

bool CTaskSimpleClearLookAt::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return true;
}

bool CTaskSimpleClearLookAt::ProcessPed(CPed *pPed)
{
    if (g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed, 500);
    return true;
}

CTaskComplexUseClosestFreeScriptedAttractor::CTaskComplexUseClosestFreeScriptedAttractor(const bool b)
    : m_iMoveState(PEDMOVE_WALK)
{
}

CTaskComplexUseClosestFreeScriptedAttractor::~CTaskComplexUseClosestFreeScriptedAttractor()
{
}

CTask *CTaskComplexUseClosestFreeScriptedAttractor::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexUseClosestFreeScriptedAttractor::CreateFirstSubTask(CPed *pPed)
{
    C2dEffect *pClosestFreeScriptedEffect = ComputeClosestFreeScriptedEffect(*pPed);
    if (!pClosestFreeScriptedEffect)
        return NULL;
    g_InterestingEvents.Add(CInterestingEvents::EPedUsingAttractor, pPed);
    switch (m_iMoveState)
    {
    case PEDMOVE_WALK:
        return new CTaskComplexUseEffect(pClosestFreeScriptedEffect, NULL);
    case PEDMOVE_RUN:
        return new CTaskComplexUseEffectRunning(pClosestFreeScriptedEffect, NULL);
    case PEDMOVE_SPRINT:
        return new CTaskComplexUseEffectSprinting(pClosestFreeScriptedEffect, NULL);
    default:
        return new CTaskComplexUseEffect(pClosestFreeScriptedEffect, NULL);
    }
}

C2dEffect *CTaskComplexUseClosestFreeScriptedAttractor::ComputeClosestFreeScriptedEffect(const CPed &ped) const
{
    int i = 0;
    C2dEffect *pClosest = NULL;
    float fMin2 = FLT_MAX;
    for (; i < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS; i++)
    {
        if (CScripted2dEffects::ms_activated[i] &&
            (CScripted2dEffects::ms_userLists[i].IsUserModel(ped.GetModelIndex()) ||
             CScripted2dEffects::ms_userLists[i].IsUserType(ped.GetPedType())))
        {
            C2dEffect *pEffect = &CScripted2dEffects::ms_effects[i];
            CVector vDiff;
            vDiff.FromSubtract(ped.GetPosition(), pEffect->m_posn);
            const float f2 = vDiff.MagnitudeSqr();
            if (f2 < fMin2)
            {
                CMatrix identity;
                identity.SetScale(1.0f);
                if (GetPedAttractorManager()->HasEmptySlot(pEffect, NULL))
                {
                    pClosest = pEffect;
                    fMin2 = f2;
                }
            }
        }
    }
    return pClosest;
}

CTask *CTaskComplexUseClosestFreeScriptedAttractor::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexUseMobilePhone::CTaskComplexUseMobilePhone(const int iDuration)
    : m_iDuration(iDuration),
      m_timer(),
      m_bIsAborting(false),
      m_bQuit(false)
{
}

CTaskComplexUseMobilePhone::~CTaskComplexUseMobilePhone()
{
}

void CTaskComplexUseMobilePhone::RemovePhoneModel(CPed *pPed)
{
    pPed->RemoveWeaponModel(MODEL_CELLPHONE);
    pPed->SetCurrentWeapon(pPed->m_eStoredWeapon);
    pPed->m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
    if (pPed->GetPlayerData())
        pPed->GetPlayerData()->m_bDontAllowWeaponChange = false;
}

bool CTaskComplexUseMobilePhone::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool rt = false;
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        rt = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        if (rt)
        {
            pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
            pPed->m_nPedFlags.bUsingMobilePhone = false;
            if (pPed->m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
                RemovePhoneModel(pPed);
        }
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PAUSE)
    {
        pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
        pPed->m_nPedFlags.bUsingMobilePhone = false;
        rt = true;
    }
    else
    {
        if (pEvent)
        {
            if (pEvent->GetEventType() == CEventTypes::EVENT_ON_FIRE && pPed->IsPlayer())
                return true;
            m_bIsAborting = true;
        }
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PHONE_OUT)
            m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    }
    return rt;
}

void CTaskComplexUseMobilePhone::Stop(CPed *pPed)
{
    if (m_bQuit)
        return;
    m_bQuit = true;
    MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
}

CTask *CTaskComplexUseMobilePhone::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_PHONE_IN:
        if (m_iDuration >= 0)
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
        pNextSubTask = new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_PHONE_TALK, 4.0f,
                                              CTaskTypes::TASK_SIMPLE_PHONE_TALK, "PhoneChat", false);
        break;
    case CTaskTypes::TASK_SIMPLE_PHONE_TALK:
        pNextSubTask = new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_PHONE_OUT, 4.0f, CTaskTypes::TASK_SIMPLE_PHONE_OUT,
                                              "PhoneOut", false);
        break;
    case CTaskTypes::TASK_SIMPLE_PHONE_OUT:
        if (!m_bQuit && m_bIsAborting)
            pNextSubTask = new CTaskSimplePause(1000);
        else
        {
            pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
            pPed->m_nPedFlags.bUsingMobilePhone = false;
        }
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        m_bIsAborting = false;
        m_timer.Unset();
        if (m_bQuit)
        {
            pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
            pPed->m_nPedFlags.bUsingMobilePhone = false;
        }
        else
            pNextSubTask = CreateFirstSubTask(pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexUseMobilePhone::CreateFirstSubTask(CPed *pPed)
{
    pPed->m_nPedFlags.bDontAcceptIKLookAts = true;
    pPed->m_nPedFlags.bUsingMobilePhone = true;
    if (pPed->IsPlayer())
        ((CPlayerPed *)pPed)->ClearWeaponTarget();
    if (pPed->m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        pPed->m_eStoredWeapon = pPed->GetWeapon()->GetWeaponType();
        pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);
    }
    if (pPed->GetPlayerData())
        pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
    if (pPed->IsPlayer())
        TheCamera.ClearPlayerWeaponMode();
    CTaskSimpleStandStill taskStandStill(0, false, false, 8.0f);
    taskStandStill.ProcessPed(pPed);
    return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_PHONE_IN, 4.0f, CTaskTypes::TASK_SIMPLE_PHONE_IN, "PhoneIn",
                                  false);
}

CTask *CTaskComplexUseMobilePhone::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (pPed->GetPlayerData())
        pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
    if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_PAUSE)
    {
        CAnimBlendAssociation *pStartAnim =
            RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_PHONE_IN);
        CAnimBlendAssociation *pEndAnim =
            RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_PHONE_OUT);
        if (pStartAnim)
        {
            if (pStartAnim->GetCurrentTime() >= PHONE_IN_SHOW_MODEL_TIME)
                pPed->AddWeaponModel(MODEL_CELLPHONE);
        }
        else if (pEndAnim)
        {
            if (pEndAnim->GetCurrentTime() >= PHONE_OUT_HIDE_MODEL_TIME &&
                pEndAnim->GetCurrentTime() - pEndAnim->GetTimeStep() < PHONE_OUT_HIDE_MODEL_TIME)
                RemovePhoneModel(pPed);
        }
        else if (m_timer.IsOutOfTime())
            pReturnTask = new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_PHONE_OUT, 4.0f,
                                                 CTaskTypes::TASK_SIMPLE_PHONE_OUT, "PhoneOut", false);
    }
    if (pPed->GetPlayerData())
    {
        pPed->GetPlayerData()->m_bPlayerSprintDisabled = true;
        if (pPed->GetPlayerData()->m_fSprintEnergy < 0.0f)
            pPed->GetPlayerData()->m_fSprintEnergy = 0.0f;
        CTaskSimplePlayerOnFoot *pTaskPlayerOnFoot =
            (CTaskSimplePlayerOnFoot *)pPed->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT);
        if (pTaskPlayerOnFoot)
            pTaskPlayerOnFoot->PlayerControlZelda((CPlayerPed *)pPed, true);
        pPed->GetPlayerData()->m_bPlayerSprintDisabled = false;
    }
    return pReturnTask;
}

CTaskComplexUseGoggles::CTaskComplexUseGoggles()
{
}

CTaskComplexUseGoggles::~CTaskComplexUseGoggles()
{
}

bool CTaskComplexUseGoggles::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexUseGoggles::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_GOGGLES_ON:
        pPed->PutOnGoggles();
        pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE);
        break;
    case CTaskTypes::TASK_SIMPLE_GOGGLES_OFF:
        pPed->TakeOffGoggles();
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexUseGoggles::CreateFirstSubTask(CPed *pPed)
{
    CTask *pReturnTask;
    pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
    if (pPed->m_pGogglesClump == NULL)
        pReturnTask = new CTaskSimpleRunAnim(ANIM_ATTACK_GOGGLES, ANIM_WEAPON_ATTACK, 4.0f,
                                             CTaskTypes::TASK_SIMPLE_GOGGLES_ON, "GogglesOn", false);
    else
        pReturnTask = new CTaskSimpleRunAnim(ANIM_ATTACK_GOGGLES, ANIM_WEAPON_ATTACK, 4.0f,
                                             CTaskTypes::TASK_SIMPLE_GOGGLES_OFF, "GogglesOff", false);
    return pReturnTask;
}

CTask *CTaskComplexUseGoggles::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
    if (pPed->GetPlayerData())
    {
        pPed->GetPlayerData()->m_bPlayerSprintDisabled = true;
        if (pPed->GetPlayerData()->m_fSprintEnergy < 0.0f)
            pPed->GetPlayerData()->m_fSprintEnergy = 0.0f;
        CTaskSimplePlayerOnFoot *pTaskPlayerOnFoot =
            (CTaskSimplePlayerOnFoot *)pPed->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT);
        if (pTaskPlayerOnFoot)
            pTaskPlayerOnFoot->PlayerControlZelda((CPlayerPed *)pPed, true);
        pPed->GetPlayerData()->m_bPlayerSprintDisabled = false;
    }
    return pReturnTask;
}

CTaskComplexInWater::CTaskComplexInWater()
{
}

CTaskComplexInWater::~CTaskComplexInWater()
{
}

CTask *CTaskComplexInWater::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_SWIM:
    {
        CTaskSimpleSwim *pTaskSwim = (CTaskSimpleSwim *)m_pSubTask;
        if (pTaskSwim->m_pClimbEnt)
        {
            pPed->m_nPedFlags.bIsInTheAir = true;
            uint8 nHeight = pTaskSwim->m_vecEdge.z - pPed->GetPosition().z < CTaskSimpleClimb::ms_fMinForStretchGrab
                                ? CLIMB_PULLUP
                                : CLIMB_GRAB;
            pNextSubTask = new CTaskSimpleClimb(pTaskSwim->m_pClimbEnt, pTaskSwim->m_vecEdge, pTaskSwim->m_fEdgeHeading,
                                                pTaskSwim->m_nEdgeSurfaceType, nHeight, false);
        }
        break;
    }
    }
    return pNextSubTask;
}

CTask *CTaskComplexInWater::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->IsPlayer() || CPopulation::IsSunbather(pPed->GetModelIndex()))
        return new CTaskSimpleSwim(NULL, NULL);
    if (pPed->m_nPedFlags.bDrownsInWater)
        return new CTaskComplexDie(WEAPONTYPE_DROWNING, ANIM_STD_PED, ANIM_STD_DROWN, 4.0f, 0.0f, false, false, 0,
                                   false);
    CPedGroup *pThisPedsGroup = CPedGroups::GetPedsGroup(pPed);
    if (pThisPedsGroup && pThisPedsGroup->GetGroupMembership()->GetLeader() &&
        pThisPedsGroup->GetGroupMembership()->GetLeader()->GetPlayerData())
        return new CTaskSimpleSwim(NULL, pThisPedsGroup->GetGroupMembership()->GetLeader());
    if (pPed->GetCharCreatedBy() == MISSION_CHAR &&
        pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_SIMPLE_GO_TO_POINT))
    {
        CVector vecTargetPos =
            ((CTaskSimpleGoToPoint *)pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_SIMPLE_GO_TO_POINT))
                ->GetTarget();
        return new CTaskSimpleSwim(&vecTargetPos, NULL);
    }
    return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_IDLE_SWIM, 8.0f, false);
}

CTask *CTaskComplexInWater::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

bool CTaskSimpleSetCharDecisionMaker::ProcessPed(CPed *pPed)
{
    pPed->GetPedIntelligence()->SetPedDecisionMakerType(m_iDM);
    return true;
}

CTaskComplexUseSequence::CTaskComplexUseSequence(const int id)
    : m_id(id),
      m_iProgress1(0),
      m_iProgress2(-1),
      m_iRepeatProgress(0)
{
    CTaskSequences::ms_taskSequence[m_id].Register();
}

CTaskComplexUseSequence::~CTaskComplexUseSequence()
{
    if (m_id != -1)
        CTaskSequences::ms_taskSequence[m_id].DeRegister();
}

bool CTaskComplexUseSequence::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage *)pEvent)->HasKilledPed())
    {
        CTaskSequences::ms_taskSequence[m_id].DeRegister();
        m_id = -1;
    }
    return b;
}

CTask *CTaskComplexUseSequence::CreateNextSubTask(CPed *pPed)
{
    if (m_id == -1)
        return NULL;
    return CTaskSequences::ms_taskSequence[m_id].CreateNextSubTask(pPed, m_iProgress1, m_iRepeatProgress);
}

CTask *CTaskComplexUseSequence::CreateFirstSubTask(CPed *pPed)
{
    if (m_id == -1)
        return NULL;

    CTask *p = CTaskSequences::ms_taskSequence[m_id].CreateFirstSubTask(pPed, m_iProgress1, m_iRepeatProgress);
    // A bitwise `&`, m_iProgress2 first: the original's line 6368 is one row at the condition's start (col 5): the
    // p compare, the predicated m_iProgress2 load and its compare. `&` gives that (the branch, which the DAG splits p
    // first, has the condition's location, and m_iProgress2 starts it); `m_iProgress2 != -1 && p` puts the p compare
    // at the `&&`'s column, and `p && ...` lets Value Propagation fold p's failing edge to a separate `return NULL`
    // (88 bytes). `m_iProgress2 != -1 ? p != NULL : false` gives the same code and rows. arm64 matches every form.
    if (m_iProgress2 != -1 & p != NULL)
    {
        if (p->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SEQUENCE)
        {
            CTaskComplexUseSequence *pTaskUseSequence = (CTaskComplexUseSequence *)p;
            pTaskUseSequence->SetProgress(m_iProgress2, -1);
        }
    }
    return p;
}

CTask *CTaskComplexUseSequence::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskSimpleWaitUntilAreaCodesMatch::CTaskSimpleWaitUntilAreaCodesMatch(CPed *pTargetPed)
    : CTaskSimpleStandStill(1000, true, false, 8.0f),
      m_pTargetPed(pTargetPed)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskSimpleWaitUntilAreaCodesMatch::~CTaskSimpleWaitUntilAreaCodesMatch()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskSimpleWaitUntilAreaCodesMatch::ProcessPed(CPed *pPed)
{
    if (m_pTargetPed)
    {
        // the player is going through an entry exit: wait for it to finish
        if (CEntryExitManager::GetEnterState() != EE_DOING_NOTHING)
        {
            if (!pPed->m_nPedFlags.bInVehicle)
                return CTaskSimpleStandStill::ProcessPed(pPed);
            return false;
        }
        if (m_pTargetPed->GetAreaCode() != pPed->GetAreaCode())
        {
            if (!pPed->m_nPedFlags.bInVehicle)
                return CTaskSimpleStandStill::ProcessPed(pPed);
            return false;
        }
    }
    return true;
}

bool CTaskSimpleWaitUntilLeaderAreaCodesMatch::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority != ABORT_PRIORITY_IMMEDIATE)
        return false;
    pPed->SetUsesCollision(true);
    return true;
}

bool CTaskSimpleWaitUntilLeaderAreaCodesMatch::ProcessPed(CPed *pPed)
{
    const bool b = CTaskSimpleWaitUntilAreaCodesMatch::ProcessPed(pPed);
    if (b == true)
    {
        pPed->SetUsesCollision(true);
        return true;
    }

    if (!m_b && pPed->GetPedIntelligence()->FindTaskActiveByType(GetTaskType()))
    {
        m_b = true;
        pPed->SetUsesCollision(false);
    }
    return false;
}

CScriptedBrainTaskStoreEntry CScriptedBrainTaskStore::ms_entries[MAX_SCRIPTED_BRAIN_STORE_SIZE];

CTask *CScriptedBrainTaskStore::SetTask(CPed *pPed, CTask *pTask)
{
    bool bFound = false;
    int iFreeSlot = -1;
    int i;
    for (i = 0; i < MAX_SCRIPTED_BRAIN_STORE_SIZE; i++)
    {
        if (ms_entries[i].m_pPed == NULL && iFreeSlot == -1)
            iFreeSlot = i;

        if (ms_entries[i].m_pPed == pPed)
        {
            if (ms_entries[i].m_pTask)
                delete ms_entries[i].m_pTask;
            ms_entries[i].m_pTask = pTask;
            return pTask;
        }
    }

    if (iFreeSlot != -1)
    {
        ms_entries[iFreeSlot].m_pPed = pPed;
        REGREF(pPed, (CEntity **)&ms_entries[iFreeSlot].m_pPed);
        if (ms_entries[iFreeSlot].m_pTask)
            delete ms_entries[iFreeSlot].m_pTask;
        ms_entries[iFreeSlot].m_pTask = pTask;
        return pTask;
    }
    else
    {
        if (pTask)
            delete pTask;
    }

    return NULL;
}

CTask *CScriptedBrainTaskStore::GetTask(const CPed *pPed)
{
    CTask *p = NULL;
    int i;
    for (i = 0; i < MAX_SCRIPTED_BRAIN_STORE_SIZE; i++)
    {
        if (ms_entries[i].m_pPed == pPed)
        {
            p = ms_entries[i].m_pTask;
            break;
        }
    }
    return p;
}

void CScriptedBrainTaskStore::Clear(CTask *pTask)
{
    int i;
    for (i = 0; i < MAX_SCRIPTED_BRAIN_STORE_SIZE; i++)
    {
        if (ms_entries[i].m_pTask == pTask)
        {
            if (pTask)
                delete pTask;
            ms_entries[i].m_pTask = NULL;
            if (ms_entries[i].m_pPed)
            {
                ms_entries[i].m_pPed->CleanUpOldReference((CEntity **)&ms_entries[i].m_pPed);
                ms_entries[i].m_pPed = NULL;
            }
            return;
        }
    }
}

void CScriptedBrainTaskStore::Clear(CPed *pPed)
{
    int i;
    for (i = 0; i < MAX_SCRIPTED_BRAIN_STORE_SIZE; i++)
    {
        if (ms_entries[i].m_pPed == pPed)
        {
            if (ms_entries[i].m_pTask)
                delete ms_entries[i].m_pTask;
            ms_entries[i].m_pTask = NULL;
            if (ms_entries[i].m_pPed)
            {
                ms_entries[i].m_pPed->CleanUpOldReference((CEntity **)&ms_entries[i].m_pPed);
                ms_entries[i].m_pPed = NULL;
            }
            return;
        }
    }
}

CTaskComplexUseScriptedBrain::CTaskComplexUseScriptedBrain(const char *pName)
    : m_bIsAborting(false),
      m_pTaskBeingPerformed(NULL)
{
    strcpy(m_name, pName);
}

CTaskComplexUseScriptedBrain::~CTaskComplexUseScriptedBrain()
{
    if (m_pTaskBeingPerformed)
    {
        CScriptedBrainTaskStore::Clear(m_pTaskBeingPerformed);
        m_pTaskBeingPerformed = NULL;
    }
}

bool CTaskComplexUseScriptedBrain::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_SCRIPT_COMMAND)
    {
        CEventScriptCommand *pEventSC = (CEventScriptCommand *)pEvent;
        if (pEventSC->GetTask() && pEventSC->GetTask()->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_EFFECT)
        {
            m_bIsAborting = true;
            return false;
        }
    }
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexUseScriptedBrain::CreateNextSubTask(CPed *pPed)
{
    if (m_pTaskBeingPerformed)
    {
        CScriptedBrainTaskStore::Clear(m_pTaskBeingPerformed);
        m_pTaskBeingPerformed = NULL;
    }
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_FINISH_BRAIN)
        return NULL;
    CTask *pTask = CScriptedBrainTaskStore::GetTask(pPed);
    m_pTaskBeingPerformed = pTask;
    if (pTask)
        return pTask->Clone();
    return new CTaskSimplePause(2000);
}

CTask *CTaskComplexUseScriptedBrain::CreateFirstSubTask(CPed *pPed)
{
    CTask *pTask = CScriptedBrainTaskStore::GetTask(pPed);
    m_pTaskBeingPerformed = pTask;
    if (pTask)
        return pTask->Clone();
    return new CTaskSimplePause(2000);
}

CTask *CTaskComplexUseScriptedBrain::ControlSubTask(CPed *pPed)
{
    CTask *pTask = CScriptedBrainTaskStore::GetTask(pPed);
    if (pTask == m_pTaskBeingPerformed)
        return m_pSubTask;
    if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
    {
        m_pTaskBeingPerformed = pTask;
        if (pTask)
            return pTask->Clone();
        return NULL;
    }
    return m_pSubTask;
}
