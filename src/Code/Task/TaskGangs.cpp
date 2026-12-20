#include "TaskGangs.h"
#include "TaskBasic.h"
#include "TaskGoTo.h"
#include "TaskCar.h"
#include "TaskCarUtils.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Ragdoll/IKChain.h"
#include "TaskAnims.h"
#include "TaskManager.h"
#include "TaskFlee.h"
#include "TaskAttack.h"
#include "../Collision/ColModel.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "TaskSeekEntity.h"
#include "TaskPartner.h"
#include "../Peds/PedIntelligence.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Core/General.h"
#include "../Core/Physical.h"
#include "../Maths/Maths.h"
#include "../Core/ModelIndices.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedGroup.h"
#include "../Event/Events.h"
#include "../Control/script.h"
#include "../Control/gamelogic.h"
#include "../Control/pathfind.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Animation/RpAnimBlend.h"
#include "TaskSecondary.h"
#include "../Peds/PedType.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Vehicle.h"
#include "../Control/cheat.h"
#include "../Text/text.h"
#include "../Text/messages.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Collision/Collision.h"
#include "../Collision/ColPoint.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/ModelIds.h"

// CTaskComplexProstituteSolicit's timings. Names ours, not the original's (unconfirmed)
#define SHAG_FIRST_TIME_MS 15000  // m_iShagTimeLeft when the first session starts
#define SHAG_RESUME_TIME_MS 8000  // m_iShagTimeLeft after an interruption, or the script taking the camera
#define SHAG_MIN_TIME_LEFT_MS 3000  // interrupted with less left than this, the session ends
#define SHAG_END_WAIT_MS 3000  // m_iShagTimeLeft once a session runs out: the wait before the punter speaks
#define SHAG_FREQ_SLOW_ABOVE_MS 10000  // m_iShagTimeLeft above this bounces at ms_iShagFreqSlow
#define SHAG_FREQ_MID_ABOVE_MS 5000  // above this, ms_iShagFreqMid
#define SHAG_FREQ_FAST_ABOVE_MS 1000  // above this, ms_iShagFreqFast; below it, a last slow bounce and a pad shake
#define SECLUDED_STOP_TIME_MS 4000  // how long the car must stand still before a secluded spot counts
#define AFTER_SEX_MOOD_TIME_MS 120000  // the CJ mood set once the punter has had enough

// CTaskComplexGangLeader::ScanForStuff's lean-on-a-car test. Names ours, not the original's (unconfirmed)
#define LEAN_VEHICLE_MAX_DIST_SQR 300.0f
#define LEAN_VEHICLE_MAX_HEIGHT_DIFF 5.0f
#define LEAN_TIME_MIN_MS 10000
#define LEAN_TIME_MAX_MS 25000
#define LEAN_RESCAN_TIME_MS 60000  // the scan timer once a lean event is sent

// defined in Entity.cpp
bool IsEntityPointerValid(CEntity *pEntity);

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexGangLeader

CTaskComplexGangLeader::CTaskComplexGangLeader(CPedGroup *pPedGroup)
    : CTaskComplex()
{
    m_pPedGroup = pPedGroup;
    m_animsReferenced = false;
}

CTaskComplexGangLeader::~CTaskComplexGangLeader()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

bool CTaskComplexGangLeader::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask)
    {
        if (!m_pSubTask->MakeAbortable(pPed, iPriority, pEvent))
            return false;
    }
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
    return true;
}

CTask *CTaskComplexGangLeader::CreateNextSubTask(CPed *pPed)
{
    int32 numMembers = m_pPedGroup->GetGroupMembership()->CountMembers();

    if (m_pSubTask && (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL ||
                       m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM))
    {
        int32 id = CGeneral::GetRandomNumberInRange(0, numMembers);
        CPed *pMember = m_pPedGroup->GetGroupMembership()->GetMember(id);
        if (pMember)
            return new CTaskComplexTurnToFaceEntityOrCoord(pMember,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
    }

    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
    if (numMembers < 3 || randNum >= 96)
    {
        int32 timeToWander = CGeneral::GetRandomNumberInRange(15000, 30000);
        m_wanderTimer.Set(CTimer::GetTimeInMilliseconds(), timeToWander);
        return new CTaskComplexWanderGang(PEDMOVE_WALK, (uint8)CGeneral::GetRandomNumberInRange(0, 8), 5000, true,
                                          0.05f);
    }
    return new CTaskSimpleStandStill(5000, false, false, 8.0f);
}

CTask *CTaskComplexGangLeader::CreateFirstSubTask(CPed *pPed)
{
    return CreateNextSubTask(pPed);
}

CTask *CTaskComplexGangLeader::ControlSubTask(CPed *pPed)
{
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;

    if (!m_animsReferenced)
    {
        if (ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL && EVERY_N_FRAMES(16))
    {
        CNodeAddress nodeAddr =
            ThePaths.FindNodeClosestToCoors(pPed->GetPosition(), 1, 2.0f, false, false, false, false, false);
        if (nodeAddr.IsEmpty())
        {
            int32 timeToWander = CGeneral::GetRandomNumberInRange(20000, 60000);
            m_wanderTimer.Set(CTimer::GetTimeInMilliseconds(), timeToWander);
            return new CTaskComplexWanderGang(PEDMOVE_WALK, (uint8)CGeneral::GetRandomNumberInRange(0, 8), 5000, true,
                                              0.05f);
        }
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER && m_wanderTimer.IsSet() &&
        m_wanderTimer.IsOutOfTime())
    {
        CTaskComplexWanderGang *pTaskGangWander = (CTaskComplexWanderGang *)m_pSubTask;
        if (pTaskGangWander->GetDistanceSqToNode(pPed) < 2.0f)
        {
            m_pPedGroup->GetGroupIntelligence()->SetDefaultTaskAllocatorType(
                CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM);
            return new CTaskSimpleStandStill(500, false, false, 8.0f);
        }
    }

    if (m_exhaleTimer.IsSet() && m_exhaleTimer.IsOutOfTime())
    {
        CVector offsetPos(0.0f, 0.1f, 0.0f);
        RwMatrix *pParentMat = pPed->GetRwMatrix();
        if (pParentMat)
        {
            FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("exhale", &offsetPos, pParentMat, false);
            if (pFxSys)
            {
                pFxSys->AttachToBone(pPed, BONETAG_HEAD);
                pFxSys->PlayAndKill();
            }
            m_exhaleTimer.Unset();
        }
    }

    ScanForStuff(pPed);

    if (pPed->IsVisible() == true)
    {
        if (!g_ikChainMan.IsLooking(pPed) && CGeneral::GetRandomNumberInRange(0, 100) >= 96)
        {
            float time = CGeneral::GetRandomNumberInRange(3000, 5000);
            int32 memberId = CGeneral::GetRandomNumberInRange(0, 8);
            CPed *pPedToLookAt = m_pPedGroup->GetGroupMembership()->GetMember(memberId);
            if (pPedToLookAt && pPedToLookAt != pPed)
                g_ikChainMan.LookAt("TaskGangLeader", pPed, pPedToLookAt, time, BONETAG_HEAD, NULL, true, 0.15f, 500, 3,
                                    false);
        }

        if (m_animsReferenced && pPed->GetMoveState() <= PEDMOVE_JOG)
        {
            CEntity *pEntity = pPed->GetEntityThatThisPedIsHolding();
            if (pEntity)
            {
                CAnimBlendAssociation *pAnimDrink =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK);
                CAnimBlendAssociation *pAnimSmoke =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE);
                CAnimBlendAssociation *pAnimDrinkF =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK_FAT);
                CAnimBlendAssociation *pAnimSmokeF =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE_FAT);
                if (pAnimDrink || pAnimSmoke || pAnimDrinkF || pAnimSmokeF)
                {
                    if (g_ikChainMan.IsLooking(pPed))
                        g_ikChainMan.AbortLookAt(pPed, 250);
                    pPed->m_nPedFlags.bDontAcceptIKLookAts = true;
                }
                if (pAnimSmoke || pAnimSmokeF)
                {
                    if ((pAnimSmoke && pAnimSmoke->GetCurrentTime() < 0.5f) ||
                        (pAnimSmokeF && pAnimSmokeF->GetCurrentTime() < 0.5f))
                    {
                        if (!m_exhaleTimer.IsSet())
                            m_exhaleTimer.Set(CTimer::GetTimeInMilliseconds(), 2700);
                    }
                }

                if (pEntity->m_nModelIndex == MI_GANG_DRINK)
                    pPed->Say(CONTEXT_GLOBAL_BOOZE_RECEIVE, 0, 0.2f, false, false, false);
                else if (pEntity->GetModelIndex() == MI_GANG_SMOKE)
                    pPed->Say(CONTEXT_GLOBAL_SPLIFF_RECEIVE, 0, 0.2f, false, false, false);

                CTaskComplexPassObject *pPassTask =
                    (CTaskComplexPassObject *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_COMPLEX_PASS_OBJECT);
                if (pPassTask)
                    return m_pSubTask;

                if (CGeneral::GetRandomNumberInRange(0, 500) == 200)
                {
                    if (!(pAnimDrink || pAnimSmoke || pAnimDrinkF || pAnimSmokeF))
                    {
                        CPed *pPedToPassTo = TryToPassObject(pPed, m_pPedGroup);
                        if (pPedToPassTo && !pPedToPassTo->GetEntityThatThisPedIsHolding() &&
                            pPedToPassTo->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED)
                        {
                            if (pEntity->m_nModelIndex == MI_GANG_DRINK)
                                pPedToPassTo->Say(CONTEXT_GLOBAL_BOOZE_REQUEST, 0, 1.0f, false, false, false);
                            else if (pEntity->GetModelIndex() == MI_GANG_SMOKE)
                                pPedToPassTo->Say(CONTEXT_GLOBAL_SPLIFF_REQUEST, 0, 1.0f, false, false, false);
                            CEventPassObject event(pPed, false);
                            pPedToPassTo->GetPedIntelligence()->AddEvent(event, false);
                            return new CTaskComplexPassObject(pPedToPassTo, true);
                        }
                    }
                }
                else if (CGeneral::GetRandomNumberInRange(0, 100) == 50)
                {
                    CTaskSimpleHoldEntity *pTask =
                        (CTaskSimpleHoldEntity *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
                    if (pTask)
                        pTask->PlayAnim(GetRandomGangAmbientAnim(pPed, pEntity), ANIM_GANG_PED);
                }
            }
            else if (!pPed->IsPlayingHandSignal() && !pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
            {
                int32 randNum = CGeneral::GetRandomNumberInRange(0, 500);
                if (randNum > 50 && randNum < 56)
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                        new CTaskSimpleRunAnim(ANIM_GANG_PED, GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
                else if (randNum == 100)
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                        new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
            }
        }
    }
    return m_pSubTask;
}

void CTaskComplexGangLeader::ScanForStuff(CPed *pPed)
{
    if (m_scanTimer.IsSet() && !m_scanTimer.IsOutOfTime())
        return;

    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
    if (randNum < 5)
    {
        CEntity **ppEntitiesInRange = pPed->GetPedIntelligence()->GetNearbyVehicles();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            CEntity *pEntity = ppEntitiesInRange[i];
            if (pEntity)
            {
                CVehicle *pVehicle = (CVehicle *)pEntity;
                if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR && pVehicle->GetStatus() == STATUS_ABANDONED &&
                    !pVehicle->m_nVehicleFlags.bHasGangLeaningOn && pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
                {
                    if ((pVehicle->GetPosition() - pPed->GetPosition()).MagnitudeSqr() < LEAN_VEHICLE_MAX_DIST_SQR &&
                        CMaths::Abs(pVehicle->GetPosition().z - pPed->GetPosition().z) < LEAN_VEHICLE_MAX_HEIGHT_DIFF)
                    {
                        int32 timeToLean = CGeneral::GetRandomNumberInRange(LEAN_TIME_MIN_MS, LEAN_TIME_MAX_MS);
                        CEventLeanOnVehicle *pEvent = new CEventLeanOnVehicle(pVehicle, timeToLean);
                        CEventGroupEvent groupEvent(pPed, pEvent);
                        m_pPedGroup->GetGroupIntelligence()->AddEvent(groupEvent);
                        m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), LEAN_RESCAN_TIME_MS);
                    }
                }
            }
        }
    }
    else if (randNum == 20)
    {
        CEntity **ppEntitiesInRange = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            CEntity *pEntity = ppEntitiesInRange[i];
            if (pEntity)
            {
                CPed *pOtherPed = (CPed *)pEntity;
                if (pOtherPed->GetCharCreatedBy() == RANDOM_CHAR && pPed->GetPedType() == pOtherPed->GetPedType())
                {
                    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pOtherPed);
                    if (pPedGroup == m_pPedGroup)
                        continue;
                    if (pOtherPed->m_nPedFlags.bInVehicle)
                        continue;
                    if (CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup]
                            .GetGroupMembership()
                            ->IsMember(pOtherPed))
                        continue;

                    CTaskComplexWander *pWanderTask =
                        (CTaskComplexWander *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_WANDER);
                    if (pWanderTask && pWanderTask->GetWanderType() == CTaskComplexWander::WANDER_TYPE_GANG &&
                        !((CTaskComplexWanderGang *)pWanderTask)->CanJoinGang())
                        continue;

                    if (!pPedGroup)
                    {
                        int32 groupId = CPedGroups::GetGroupId(m_pPedGroup);
                        if (m_pPedGroup->GetGroupMembership()->CountMembersExcludingLeader() < 7)
                        {
                            CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY,
                                                      new CTaskComplexBeInGroup(groupId, false), false);
                            pOtherPed->GetPedIntelligence()->AddEvent(event, false);
                            m_pPedGroup->GetGroupMembership()->AddFollower(pOtherPed);
                            m_pPedGroup->Process();
                        }
                    }

                    CPed *pClosestPed = NULL;
                    float closestDistSq = 1000000000.0f;
                    const CPedGroupMembership &membership = *m_pPedGroup->GetGroupMembership();
                    for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
                    {
                        CPed *pMember = membership.GetMember(i);
                        if (pMember && pMember != pOtherPed)
                        {
                            CVector vec = pOtherPed->GetPosition() - pMember->GetPosition();
                            float distSq = vec.MagnitudeSqr();
                            if (distSq < closestDistSq)
                            {
                                closestDistSq = distSq;
                                pClosestPed = pMember;
                            }
                        }
                    }

                    if (closestDistSq <= 100.0f && closestDistSq >= 16.0f)
                    {
                        // a drug deal or one of the greetings (the partner types before PT_CHAT)
                        int32 greetType = CGeneral::GetRandomNumberInRange(CTaskComplexPartner::PT_DRUG_DEAL,
                                                                           CTaskComplexPartner::PT_CHAT);
                        CEventCreatePartnerTask event1(greetType, pClosestPed, true, 0.5f);
                        pOtherPed->GetPedIntelligence()->AddEvent(event1, false);
                        CEventCreatePartnerTask event2(greetType, pOtherPed, false, 0.5f);
                        pClosestPed->GetPedIntelligence()->AddEvent(event2, false);
                    }
                    m_scanTimer.Set(CTimer::GetTimeInMilliseconds(), 10000);
                    return;
                }
            }
        }
    }
}

AnimationId CTaskComplexGangLeader::GetDrinkAnim(CPed *pPed)
{
    switch (pPed->GetModelIndex())
    {
    case MODEL_BALLAS2:
    case MODEL_FAM1:
        return ANIM_GANG_DRINK_FAT;
    }
    return ANIM_GANG_DRINK;
}

AnimationId CTaskComplexGangLeader::GetSmokeAnim(CPed *pPed)
{
    switch (pPed->GetModelIndex())
    {
    case MODEL_BALLAS2:
    case MODEL_FAM1:
        return ANIM_GANG_SMOKE_FAT;
    }
    return ANIM_GANG_SMOKE;
}

AnimationId CTaskComplexGangLeader::GetRandomGangAmbientAnim(CPed *pPed, CEntity *objectBeingHeld)
{
    if (objectBeingHeld)
    {
        if (objectBeingHeld->m_nModelIndex == MI_GANG_DRINK)
        {
            if (CGeneral::GetRandomTrueFalse())
                return GetDrinkAnim(pPed);
            else
            {
                int32 randNum = CGeneral::GetRandomNumberInRange(0, 4);
                return (AnimationId)(ANIM_GANG_TALK_A + randNum);
            }
        }
        else if (objectBeingHeld->m_nModelIndex == MI_GANG_SMOKE)
        {
            if (CGeneral::GetRandomTrueFalse())
                return GetSmokeAnim(pPed);
            else
            {
                // The DWARF has this randNum with no code: it merged with the one below.
                int32 randNum = CGeneral::GetRandomNumberInRange(0, 8);
                return (AnimationId)(ANIM_GANG_TALK_A + randNum);
            }
        }
    }
    int32 randNum = CGeneral::GetRandomNumberInRange(0, 8);
    return (AnimationId)(ANIM_GANG_TALK_A + randNum);
}

bool8 CTaskComplexGangLeader::ShouldLoadGangAnims()
{
    CVehicle *pVehicle = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
    if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_nPedFlags.bInVehicle && pVehicle)
    {
        if (pVehicle->GetMoveSpeed().MagnitudeSqr() > 0.2f * 0.2f)
            return false;
    }
    return !CStreaming::IsVeryBusy();
}

// Both speech helpers spell the gang range out: the original's DWARF has GetPedType calls here and no IsGangType.
void CTaskComplexGangLeader::DoGangAbuseSpeech(CPed *pPed1, CPed *pPed2)
{
    if (pPed1->GetPedType() >= PEDTYPE_GANG1 && pPed1->GetPedType() <= PEDTYPE_GANG10 &&
        ((pPed2->GetPedType() >= PEDTYPE_GANG1 && pPed2->GetPedType() <= PEDTYPE_GANG10) || pPed2->IsPlayer() == true))
    {
        if (pPed2->GetPedType() == PEDTYPE_GANG1)
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_GANG_BALLAS, 0, 1.0f, false, false, false);
        else if (pPed2->GetPedType() == PEDTYPE_GANG2 || pPed2->IsPlayer() == true)
            pPed1->Say(CONTEXT_GLOBAL_ABUSE_GANG_FAMILIES, 0, 1.0f, false, false, false);
        else
        {
            switch (pPed2->GetPedType())
            {
            case PEDTYPE_GANG4:
                pPed1->Say(CONTEXT_GLOBAL_ABUSE_RIFA, 0, 1.0f, false, false, false);
                break;
            case PEDTYPE_GANG5:
                pPed1->Say(CONTEXT_GLOBAL_ABUSE_DA_NANG, 0, 1.0f, false, false, false);
                break;
            case PEDTYPE_GANG6:
                pPed1->Say(CONTEXT_GLOBAL_ABUSE_MAFIA, 0, 1.0f, false, false, false);
                break;
            case PEDTYPE_GANG7:
                pPed1->Say(CONTEXT_GLOBAL_ABUSE_TRIAD, 0, 1.0f, false, false, false);
                break;
            case PEDTYPE_GANG8:
                pPed1->Say(CONTEXT_GLOBAL_ABUSE_GANG_VLA, 0, 1.0f, false, false, false);
                break;
            }
        }
    }
}

void CTaskComplexGangLeader::DoGangAttackSpeech(CPed *pPed1, CPed *pPed2)
{
    if (!pPed1 || !pPed2)
        return;

    if (pPed1->GetPedType() >= PEDTYPE_GANG1 && pPed1->GetPedType() <= PEDTYPE_GANG10 &&
        ((pPed2->GetPedType() >= PEDTYPE_GANG1 && pPed2->GetPedType() <= PEDTYPE_GANG10) ||
         pPed2 == (CPed *)FindPlayerPed(0)))
    {
        switch (pPed2->GetPedType())
        {
        case PEDTYPE_GANG1:
            pPed1->Say(CONTEXT_GLOBAL_ATTACK_GANG_BALLAS, 0, 1.0f, false, false, false);
            break;
        case PEDTYPE_GANG3:
            pPed1->Say(CONTEXT_GLOBAL_ATTACK_GANG_LSV, 0, 1.0f, false, false, false);
            break;
        case PEDTYPE_GANG8:
            pPed1->Say(CONTEXT_GLOBAL_ATTACK_GANG_VLA, 0, 1.0f, false, false, false);
            break;
        }
    }
}

CPed *CTaskComplexGangLeader::TryToPassObject(CPed *pPed, CPedGroup *pPedGroup)
{
    float distSqr;
    CPed *pClosestPed = pPedGroup->GetClosestGroupPed(pPed, &distSqr);
    if (pClosestPed && distSqr < 4.0f)
    {
        if (!pPed->IsPlayer())
            return pClosestPed;
    }
    return NULL;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexGangFollower

const float CTaskComplexGangFollower::ms_fDistFromLeaderCanStop = 8.0f;
const float CTaskComplexGangFollower::ms_fDistFromLeaderCanStopSqr = 64.0f;
const float CTaskComplexGangFollower::ms_fTargetSlowDownDist = 5.0f;
const float CTaskComplexGangFollower::ms_fTargetSlowDownDistSqr = 25.0f;
const float CTaskComplexGangFollower::ms_fLeaderIsMovingDeltaDistSqr = 9.0f;
const int CTaskComplexGangFollower::ms_iMaxStaticCounter = 8;
uint32 CTaskComplexGangFollower::ms_nUseClimbing = 1;

CTaskComplexGangFollower::CTaskComplexGangFollower(CPedGroup *pPedGroup, CPed *pLeader, uint8 groupMembershipIndex,
                                                   CVector offsetPos, float targetRadius)
    : CTaskComplex()
{
    m_pPedGroup = pPedGroup;
    m_pLeader = pLeader;
    m_groupMembershipIndex = groupMembershipIndex;
    m_initialOffsetPos = offsetPos;
    m_offsetPos = offsetPos;
    m_targetRadius = targetRadius;
    m_followLeader = true;
    m_usingStandingStillOffsets = true;
    if (m_pLeader)
    {
        REGREF(m_pLeader, (CEntity **)&m_pLeader);
        m_leaderInitialPos = m_pLeader->GetPosition();
    }
    m_animsReferenced = false;
    m_leaveGroup = false;
    if (m_pLeader == (CPed *)FindPlayerPed(0))
        m_inPlayersGroup = true;
    else
        m_inPlayersGroup = false;
}

CTaskComplexGangFollower::~CTaskComplexGangFollower()
{
    TIDYREF(m_pLeader, (CEntity **)&m_pLeader);
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

bool CTaskComplexGangFollower::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask)
    {
        if (!m_pSubTask->MakeAbortable(pPed, iPriority, pEvent))
            return false;
    }
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
    pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
    return true;
}

CTask *CTaskComplexGangFollower::Clone() const
{
    CTaskComplexGangFollower *pTask =
        new CTaskComplexGangFollower(m_pPedGroup, m_pLeader, m_groupMembershipIndex, m_offsetPos, m_targetRadius);
    pTask->m_followLeader = m_followLeader;
    return pTask;
}

CTask *CTaskComplexGangFollower::CreateNextSubTask(CPed *pPed)
{
    if (!m_pLeader)
    {
        pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
        return NULL;
    }

    bool stuck = pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount;
    if (m_leaveGroup && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED)
    {
        m_pPedGroup->GetGroupMembership()->RemoveMember(pPed);
        pPed->GetPedIntelligence()->AddTaskDefault(
            new CTaskComplexWanderGang(PEDMOVE_WALK, (uint8)CGeneral::GetRandomNumberInRange(0, 8), 30000, true,
                                       CTaskComplexWander::ms_fTargetRadius),
            false);
        pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
        return NULL;
    }

    if (stuck ||
        (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY && m_pLeader->GetMoveState() < PEDMOVE_WALK))
    {
        if (m_pLeader && m_pLeader->IsPlayer() == true)
            pPed->Say(CONTEXT_GLOBAL_FOLLOW_ARRIVE, 0, 0.3f, false, false, false);
        return new CTaskSimpleStandStill(500, false, false, 8.0f);
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM)
    {
        if (m_leaveGroup)
            return new CTaskComplexSignalAtPed(m_pLeader, 0, false);

        if (CGeneral::GetRandomNumberInRange(0, 30) == 20)
        {
            int32 id = CGeneral::GetRandomNumberInRange(0, m_pPedGroup->GetGroupMembership()->CountMembers());
            CPed *pMember = m_pPedGroup->GetGroupMembership()->GetMember(id);
            if (pMember == pPed)
                pMember = m_pPedGroup->GetGroupMembership()->GetLeader();
            if (pMember)
                return new CTaskComplexTurnToFaceEntityOrCoord(pMember,
                                                               CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                               CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
        return new CTaskSimplePause(50);
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
        return CreateFirstSubTask(pPed);

    if (m_followLeader)
    {
        CTask *pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset>(m_pLeader, 50000, 1000, 0.5f,
                                                                                       5.0f, 2.0f, false, false);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(m_offsetPos);
        ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)
            ->SetEntitySeekPosCalculator(seekPosCalculator);
        ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)->SetTrackingEntity(true);
        ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)->SetMaximumMoveState(PEDMOVE_SPRINT);
        return pSubTask;
    }
    return new CTaskSimpleStandStill(500, false, false, 8.0f);
}

CTask *CTaskComplexGangFollower::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pLeader)
    {
        pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
        return NULL;
    }

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && m_pLeader->m_pMyVehicle == pPed->m_pMyVehicle)
        return new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);

    {
        bool stuck = pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount;
        if (m_followLeader && !stuck)
        {
            CTask *pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset>(m_pLeader, 50000, 1000, 0.5f,
                                                                                           5.0f, 2.0f, false, true);
            CEntitySeekPosCalculatorXYOffset seekPosCalculator(m_offsetPos);
            ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)
                ->SetEntitySeekPosCalculator(seekPosCalculator);
            ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)->SetTrackingEntity(true);
            ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pSubTask)->SetMaximumMoveState(PEDMOVE_SPRINT);
            return pSubTask;
        }
    }

    return new CTaskSimpleStandStill(500, false, false, 8.0f);
}

void CTaskComplexGangFollower::CalculateOffsetPosition(CVector &outVec)
{
    bool bLeaderIsMoving = m_pLeader->GetMoveState() == PEDMOVE_WALK || m_pLeader->GetMoveState() == PEDMOVE_RUN ||
                           m_pLeader->GetMoveState() == PEDMOVE_SPRINT;
    CVector vDeltaDiff = m_pLeader->GetPosition() - m_leaderInitialPos;

    if (!bLeaderIsMoving)
    {
        if (vDeltaDiff.MagnitudeSqr() > ms_fLeaderIsMovingDeltaDistSqr || !m_usingStandingStillOffsets)
        {
            m_leaderInitialPos = m_pLeader->GetPosition();
            CVector2D offset2d = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(m_groupMembershipIndex);
            m_offsetPos = CVector(offset2d.x, offset2d.y, 0.0f);
            m_usingStandingStillOffsets = true;
        }
    }
    else
    {
        CVector2D offset2d = CTaskComplexFollowLeaderInFormation::ms_offsets.GetMovingOffSet(m_groupMembershipIndex);
        m_offsetPos.FromMultiply3X3(m_pLeader->GetMatrix(), CVector(offset2d.x, offset2d.y, 0.0f));
        m_usingStandingStillOffsets = false;
    }

    outVec = m_offsetPos;
}

CTask *CTaskComplexGangFollower::ControlSubTask(CPed *pPed)
{
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;

    if (!m_pLeader)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
        {
            pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
            return NULL;
        }
        return m_pSubTask;
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
        return m_pSubTask;

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WALK);
    int eLeaderMoveState = m_pLeader->GetPedIntelligence()->GetMoveStateFromGoToTask();
    bool bLeaderIsMoving;
    CalculateOffsetPosition(m_offsetPos);

    CVector vDiff;
    vDiff = m_pLeader->GetPosition() - pPed->GetPosition();
    vDiff.z = 0.0f;
    float fDist = vDiff.MagnitudeSqr();
    bool bFiddledWithAnimSpeed = false;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
    {
        bool bStuck = pPed->GetPedIntelligence()->GetStaticCounter() > ms_iMaxStaticCounter;
        if (m_followLeader)
        {
            TTaskComplexSeekEntityXYOffset *pSeekEntityTask = (TTaskComplexSeekEntityXYOffset *)m_pSubTask;
            CEntitySeekPosCalculatorXYOffset *xyoffset = pSeekEntityTask->GetEntitySeekPosCalculator();
            xyoffset->SetOffset(m_offsetPos);
            pSeekEntityTask->SetGoToPointDistance(2.0f);

            CTaskSimpleGoToPoint *pTaskGoToPoint =
                (CTaskSimpleGoToPoint *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
            CTaskComplexFollowNodeRoute *pTaskNodeRoute =
                (CTaskComplexFollowNodeRoute *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE);
            if (pTaskGoToPoint && !pTaskNodeRoute)
            {
                CVector vTarget = m_pLeader->GetPosition() + m_offsetPos;
                CVector vGotoTargetDiff = vTarget - pPed->GetPosition();
                vGotoTargetDiff.z = 0.0f;

                bLeaderIsMoving = eLeaderMoveState == PEDMOVE_WALK || eLeaderMoveState == PEDMOVE_RUN ||
                                  eLeaderMoveState == PEDMOVE_SPRINT;
                if (bLeaderIsMoving)
                {
                    float plane_d = DotProduct(m_pLeader->GetMatrix().GetForward(), vTarget);
                    float fDistInFront = DotProduct(pPed->GetPosition(), m_pLeader->GetMatrix().GetForward()) - plane_d;
                    if (fDistInFront < 0.0f)
                    {
                        float fGotoTargetDistSqr = vGotoTargetDiff.MagnitudeSqr();
                        if (fGotoTargetDistSqr <=
                            (pTaskGoToPoint->GetTargetRadius() + 1.0f) * (pTaskGoToPoint->GetTargetRadius() + 1.0f))
                        {
                            vTarget += m_pLeader->GetMatrix().GetForward() * 2.0f;
                            if (pAnim)
                            {
                                float fSpeed = pAnim->GetSpeed();
                                pAnim->SetSpeed(CMaths::Max(0.85f, fSpeed - 0.0125f));
                                bFiddledWithAnimSpeed = true;
                            }
                        }
                        else
                        {
                            if (pAnim)
                            {
                                float fSpeed = pAnim->GetSpeed();
                                pPed->SetMoveAnimSpeed(pAnim);
                                float fDesiredSpeed = pAnim->GetSpeed();
                                if (!CMaths::Eq(fSpeed, fDesiredSpeed, 0.013f))
                                {
                                    if (fSpeed > fDesiredSpeed)
                                        fSpeed -= 0.0125f;
                                    else
                                        fSpeed += 0.0125f;
                                }
                                pAnim->SetSpeed(fSpeed);
                                bFiddledWithAnimSpeed = true;
                            }
                        }
                    }
                }
                pTaskGoToPoint->SetTarget(vTarget, CTaskSimpleGoTo::ms_fTargetRadius, false);
            }

            if (fDist < ms_fDistFromLeaderCanStopSqr && bStuck)
            {
                if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                {
                    m_offsetPos = vDiff;
                    return new CTaskSimpleStandStill(500, false, false, 8.0f);
                }
            }
        }
    }

    pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = bFiddledWithAnimSpeed;

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP && !m_inPlayersGroup)
    {
        if (m_pPedGroup->GetGroupMembership()->CountMembers() >= 4)
        {
            if (CGeneral::GetRandomNumberInRange(0, 2000) == 500)
                m_leaveGroup = true;
        }
    }

    if (m_exhaleTimer.IsSet() && m_exhaleTimer.IsOutOfTime())
    {
        RwMatrix *pParentMat = pPed->GetRwMatrix();
        if (pParentMat)
        {
            CVector offsetPos(0.0f, 0.1f, 0.0f);
            FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("exhale", &offsetPos, pParentMat, false);
            if (pFxSys)
            {
                pFxSys->AttachToBone(pPed, BONETAG_HEAD);
                pFxSys->PlayAndKill();
            }
            m_exhaleTimer.Unset();
        }
    }

    if (pPed->IsVisible() == true)
    {
        if (!g_ikChainMan.IsLooking(pPed) && CGeneral::GetRandomNumberInRange(0, 100) >= 96)
        {
            float time = CGeneral::GetRandomNumberInRange(3000, 5000);
            float memberId = CGeneral::GetRandomNumberInRange(0, 8);
            CPed *pPedToLookAt = m_pPedGroup->GetGroupMembership()->GetMember(memberId);
            if (pPedToLookAt == pPed)
                pPedToLookAt = m_pLeader;
            if (pPedToLookAt)
                g_ikChainMan.LookAt("TaskGangFollower", pPed, pPedToLookAt, time, BONETAG_HEAD, NULL, true, 0.15f, 500,
                                    3, false);
        }

        if (m_animsReferenced && pPed->GetMoveState() <= PEDMOVE_JOG)
        {
            CEntity *pEntity = pPed->GetEntityThatThisPedIsHolding();
            if (pEntity)
            {
                CAnimBlendAssociation *pAnimDrink =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK);
                CAnimBlendAssociation *pAnimSmoke =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE);
                CAnimBlendAssociation *pAnimDrinkF =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK_FAT);
                CAnimBlendAssociation *pAnimSmokeF =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE_FAT);
                if (pAnimDrink || pAnimSmoke || pAnimDrinkF || pAnimSmokeF)
                {
                    if (g_ikChainMan.IsLooking(pPed))
                        g_ikChainMan.AbortLookAt(pPed, 250);
                    pPed->m_nPedFlags.bDontAcceptIKLookAts = true;
                }
                if (pAnimSmoke || pAnimSmokeF)
                {
                    if ((pAnimSmoke && pAnimSmoke->GetCurrentTime() < 0.5f) ||
                        (pAnimSmokeF && pAnimSmokeF->GetCurrentTime() < 0.5f))
                    {
                        if (!m_exhaleTimer.IsSet())
                            m_exhaleTimer.Set(CTimer::GetTimeInMilliseconds(), 2700);
                    }
                }

                CTaskComplexPassObject *pPassTask =
                    (CTaskComplexPassObject *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_COMPLEX_PASS_OBJECT);
                if (pPassTask)
                    return m_pSubTask;

                if (CGeneral::GetRandomNumberInRange(0, 500) == 200)
                {
                    if (!(pAnimDrink || pAnimSmoke || pAnimDrinkF || pAnimSmokeF))
                    {
                        CPed *pPedToPassTo = CTaskComplexGangLeader::TryToPassObject(pPed, m_pPedGroup);
                        if (pPedToPassTo && !pPedToPassTo->GetEntityThatThisPedIsHolding() &&
                            pPedToPassTo->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED)
                        {
                            if (pEntity->m_nModelIndex == MI_GANG_DRINK)
                            {
                                if (CGeneral::GetRandomNumberInRange(0, 500) < 250)
                                    pPedToPassTo->Say(CONTEXT_GLOBAL_BOOZE_REQUEST, 0, 1.0f, false, false, false);
                                else
                                    pPed->Say(CONTEXT_GLOBAL_BOOZE_RECEIVE, 1500, 1.0f, false, false, false);
                            }
                            else if (pEntity->GetModelIndex() == MI_GANG_SMOKE)
                            {
                                if (CGeneral::GetRandomNumberInRange(0, 500) < 250)
                                    pPedToPassTo->Say(CONTEXT_GLOBAL_SPLIFF_REQUEST, 0, 1.0f, false, false, false);
                                else
                                    pPed->Say(CONTEXT_GLOBAL_SPLIFF_RECEIVE, 1500, 1.0f, false, false, false);
                            }
                            CEventPassObject event(pPed, false);
                            pPedToPassTo->GetPedIntelligence()->AddEvent(event, false);
                            return new CTaskComplexPassObject(pPedToPassTo, true);
                        }
                    }
                }
                else if (CGeneral::GetRandomNumberInRange(0, 100) == 50)
                {
                    CTaskSimpleHoldEntity *pTask =
                        (CTaskSimpleHoldEntity *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
                    if (pTask)
                        pTask->PlayAnim(CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, pEntity), ANIM_GANG_PED);
                }
            }
            else if (!pPed->IsPlayingHandSignal() && !pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
            {
                int32 randNum = CGeneral::GetRandomNumberInRange(0, 500);
                if (randNum > 50 && randNum < 56)
                {
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleRunAnim(
                        ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
                    if (pPed->GetMoveState() == PEDMOVE_STILL)
                    {
                        int32 randNum2 = CGeneral::GetRandomNumberInRange(0, 10);
                        switch (randNum2)
                        {
                        case 0:
                        case 1:
                        case 2:
                            pPed->Say(CONTEXT_GLOBAL_CHAT, 0, 1.0f, false, false, false);
                            break;
                        case 3:
                        case 4:
                        case 5:
                        case 6:
                        case 7:
                            pPed->Say(CONTEXT_GLOBAL_PCONV_GREET_MALE, 0, 1.0f, false, false, false);
                            break;
                        case 8:
                            pPed->Say(CONTEXT_GLOBAL_BOOZE_REQUEST, 0, 1.0f, false, false, false);
                            break;
                        case 9:
                            pPed->Say(CONTEXT_GLOBAL_SPLIFF_REQUEST, 0, 1.0f, false, false, false);
                            break;
                        }
                    }
                }
                else if (randNum == 100 && pPed->GetMoveState() == PEDMOVE_STILL)
                {
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                        new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
                    int32 randNum2 = CGeneral::GetRandomNumberInRange(0, 10);
                    switch (randNum2)
                    {
                    case 0:
                    case 1:
                    case 2:
                        pPed->Say(CONTEXT_GLOBAL_CHAT, 0, 1.0f, false, false, false);
                        break;
                    case 3:
                    case 4:
                    case 5:
                    case 6:
                    case 7:
                        pPed->Say(CONTEXT_GLOBAL_PCONV_GREET_MALE, 0, 1.0f, false, false, false);
                        break;
                    case 8:
                        pPed->Say(CONTEXT_GLOBAL_BOOZE_REQUEST, 0, 1.0f, false, false, false);
                        break;
                    case 9:
                        pPed->Say(CONTEXT_GLOBAL_SPLIFF_REQUEST, 0, 1.0f, false, false, false);
                        break;
                    }
                }
            }
        }
    }
    return m_pSubTask;
}

void CTaskComplexGangFollower::SetFollowLeader(bool8 val)
{
    m_followLeader = val;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskSimpleGoToPointFine

CTaskSimpleGoToPointFine::CTaskSimpleGoToPointFine(float moveBlendRatio, CVector targetPos, float targetRadius,
                                                   CEntity *pEntity)
    : CTaskSimpleGoTo(PEDMOVE_WALK, targetPos, targetRadius)
{
    m_moveBlendRatio = moveBlendRatio;
}

CTaskSimpleGoToPointFine::~CTaskSimpleGoToPointFine()
{
}

bool CTaskSimpleGoToPointFine::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    QuitIK(pPed);
    Finish(pPed);
    return true;
}

void CTaskSimpleGoToPointFine::Finish(CPed *pPed)
{
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->SetMoveAnim();
    pPed->SetMoveState((eMoveState)m_iMoveState);
    pPed->SetMoveAnim();
}

bool CTaskSimpleGoToPointFine::ProcessPed(CPed *pPed)
{
    CVector pedToTarget = m_vTarget - pPed->GetPosition();
    pedToTarget.z = 0.0f;
    float distToTargetSq = pedToTarget.MagnitudeSqr();
    if (distToTargetSq <= m_fTargetRadius * m_fTargetRadius || HasCircledTarget(pPed))
    {
        QuitIK(pPed);
        Finish(pPed);
        return true;
    }

    SetBlendedMoveAnim(pPed);
    float heading = CGeneral::GetRadianAngleBetweenPoints(pedToTarget.x, pedToTarget.y, 0.0f, 0.0f);
    heading = CGeneral::LimitRadianAngle(heading);
    pPed->SetDesiredHeading(heading);
    SetUpIK(pPed);
    return false;
}

void CTaskSimpleGoToPointFine::SetBlendedMoveAnim(CPed *pPed)
{
    CAnimBlendAssociation *pIdle = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE);
    CAnimBlendAssociation *pWalk = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WALK);
    CAnimBlendAssociation *pRun = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_RUN);
    CAnimBlendAssociation *pSprint = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_RUNFAST);
    CAnimBlendAssociation *pIdleTired =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE_TIRED);

    if (pPed->m_nPedFlags.bIsDucking)
    {
        if (pPed->GetPedIntelligence()->GetTaskDuck(false))
        {
            float fSpeed = m_moveBlendRatio * 0.5f;
            if (fSpeed > 1.0f)
                fSpeed = 1.0f;
            pPed->GetPedIntelligence()->GetTaskDuck(false)->ControlDuckMove(CVector2D(0.0f, -fSpeed));
            return;
        }
    }

    if (pPed->m_nPedFlags.bResetWalkAnims)
    {
        if (pWalk)
            pWalk->SetCurrentTime(0.0f);
        if (pRun)
            pRun->SetCurrentTime(0.0f);
        if (pSprint)
            pSprint->SetCurrentTime(0.0f);
        pPed->m_nPedFlags.bResetWalkAnims = false;
    }

    if (m_moveBlendRatio == 0.0f)
    {
        if (!pIdle)
            pIdle = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                                 4.0f);
        if (pWalk)
            delete pWalk;
        if (pRun)
            delete pRun;
        if (pSprint)
            delete pSprint;
        pPed->SetMoveState(PEDMOVE_STILL);
        m_iMoveState = PEDMOVE_STILL;
    }
    else
    {
        if (pIdle)
        {
            if (pWalk)
                pWalk->SetCurrentTime(0.0f);
            if (pRun)
                pRun->SetCurrentTime(0.0f);
            delete pIdle;
        }

        if (pIdleTired)
        {
            pIdleTired->SetBlendDelta(-4.0f);
            delete pIdleTired;
        }

        if (m_moveBlendRatio <= 1.0f)
        {
            if (!pWalk)
            {
                pWalk =
                    CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK);
                pWalk->SetBlendAmount(0.0f);
                pWalk->SetSpeed(1.0f);
            }
            pWalk->SetFlag(ABA_FLAG_ISPLAYING);
            pWalk->SetBlendAmount(1.0f);
            pWalk->SetBlendDelta(0.0f);
            if (pRun)
                delete pRun;
            if (pSprint)
                delete pSprint;
            pPed->SetMoveState(PEDMOVE_WALK);
            pPed->m_eMoveStateAnim = PEDMOVE_WALK;
            m_iMoveState = PEDMOVE_WALK;
        }
        else if (m_moveBlendRatio <= 2.0f)
        {
            if (!pWalk)
            {
                pWalk =
                    CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK);
                pWalk->SetBlendAmount(0.0f);
                pWalk->SetSpeed(1.0f);
            }
            pWalk->SetFlag(ABA_FLAG_ISPLAYING);
            pWalk->SetBlendAmount(2.0f - m_moveBlendRatio);
            pWalk->SetBlendDelta(0.0f);
            if (!pRun)
            {
                pRun = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUN);
                pRun->SetBlendAmount(0.0f);
                pRun->SetSpeed(1.0f);
            }
            pRun->SetFlag(ABA_FLAG_ISPLAYING);
            pRun->SetBlendAmount(m_moveBlendRatio - 1.0f);
            pRun->SetBlendDelta(0.0f);
            if (pSprint)
                delete pSprint;
            pPed->SetMoveState(PEDMOVE_RUN);
            pPed->m_eMoveStateAnim = PEDMOVE_RUN;
            m_iMoveState = PEDMOVE_RUN;
        }
        else if (m_moveBlendRatio <= 3.0f)
        {
            if (pWalk)
                delete pWalk;
            if (!pRun)
            {
                pRun = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUN);
                pRun->SetBlendAmount(0.0f);
                pRun->SetSpeed(1.0f);
            }
            pRun->SetFlag(ABA_FLAG_ISPLAYING);
            pRun->SetBlendAmount(3.0f - m_moveBlendRatio);
            pRun->SetBlendDelta(0.0f);
            if (!pSprint)
            {
                pSprint =
                    CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUNFAST);
                pSprint->SetBlendAmount(0.0f);
                pSprint->SetSpeed(1.0f);
            }
            pSprint->SetFlag(ABA_FLAG_ISPLAYING);
            pSprint->SetBlendAmount(m_moveBlendRatio - 2.0f);
            pSprint->SetBlendDelta(0.0f);
            pPed->SetMoveState(PEDMOVE_SPRINT);
            pPed->m_eMoveStateAnim = PEDMOVE_SPRINT;
            m_iMoveState = PEDMOVE_SPRINT;
        }
    }
}

float CTaskSimpleGoToPointFine::BaseRatio(eMoveState movestate)
{
    switch (movestate)
    {
    case PEDMOVE_WALK:
        return 1.0f;
    case PEDMOVE_RUN:
        return 2.0f;
    case PEDMOVE_SPRINT:
        return 3.0f;
    default:
        return 0.0f;
    }
}

void CTaskSimpleGoToPointFine::SetTargetPos(CVector targetPos)
{
    SetTarget(targetPos, CTaskSimpleGoTo::ms_fTargetRadius, false);
}

void CTaskSimpleGoToPointFine::SetMoveRatio(float moveRatio)
{
    m_moveBlendRatio = moveRatio;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexTrackEntity

CTaskComplexTrackEntity::CTaskComplexTrackEntity(CEntity *pEntity, CVector offsetPos, bool8 useSprint, int32 giveUpTime,
                                                 float nodeRouteDist, float giveUpDist, bool8 localOffset)
    : CTaskComplex()
{
    m_pEntity = pEntity;
    m_offsetPos = offsetPos;
    m_useSprint = useSprint;
    m_giveUpTime = giveUpTime;
    m_nodeRouteDist = nodeRouteDist;
    m_giveUpDist = giveUpDist;
    m_localOffset = localOffset;
    REGREF(m_pEntity, &m_pEntity);
    m_moveBlendRatio = -1.0f;
}

CTaskComplexTrackEntity::~CTaskComplexTrackEntity()
{
    if (m_pEntity)
        m_pEntity->CleanUpOldReference(&m_pEntity);
}

bool CTaskComplexTrackEntity::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexTrackEntity::Clone() const
{
    int32 time = m_timer.IsSet() ? m_timer.GetTimeLeft() : m_giveUpTime;
    CTaskComplexTrackEntity *pTask = new CTaskComplexTrackEntity(m_pEntity, m_offsetPos, m_useSprint, time,
                                                                 m_nodeRouteDist, m_giveUpDist, m_localOffset);
    pTask->m_moveBlendRatio = m_moveBlendRatio;
    return pTask;
}

CTask *CTaskComplexTrackEntity::CreateNextSubTask(CPed *pPed)
{
    if (!m_pEntity)
        return NULL;

    if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
    {
        if (m_distToTargetSq < m_nodeRouteDist * m_nodeRouteDist)
            return new CTaskSimpleGoToPointFine(m_moveBlendRatio, m_targetPos, 0.25f, NULL);
        return new CTaskComplexFollowNodeRoute(PEDMOVE_RUN, m_pEntity->GetPosition(), 0.5f, 0.2f,
                                               CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange, false,
                                               -1, true);
    }
    return new CTaskSimpleStandStill(50, false, false, 8.0f);
}

CTask *CTaskComplexTrackEntity::CreateFirstSubTask(CPed *pPed)
{
    if (m_moveBlendRatio < 0.0f)
    {
        if (pPed->GetMoveState() == PEDMOVE_STILL)
            m_moveBlendRatio = 0.0f;
        else if (pPed->GetMoveState() == PEDMOVE_WALK)
            m_moveBlendRatio = 1.0f;
        else if (pPed->GetMoveState() == PEDMOVE_RUN)
            m_moveBlendRatio = 2.0f;
        else
            m_moveBlendRatio = 3.0f;
    }
    return CreateNextSubTask(pPed);
}

CTask *CTaskComplexTrackEntity::ControlSubTask(CPed *pPed)
{
    if (!m_pEntity || (m_timer.IsSet() && m_timer.IsOutOfTime()))
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return NULL;
        return m_pSubTask;
    }

    CalcTargetPos(pPed);

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE)
    {
        if (m_distToTargetSq > m_giveUpDist * m_giveUpDist)
            return NULL;
        if (m_distToTargetSq < m_nodeRouteDist * m_nodeRouteDist &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            return CreateNextSubTask(pPed);
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
    {
        if (m_distToTargetSq >= m_nodeRouteDist * m_nodeRouteDist &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            return CreateNextSubTask(pPed);
        CalcMoveRatio(pPed);
        CTaskSimpleGoToPointFine *pGoToTask = (CTaskSimpleGoToPointFine *)m_pSubTask;
        pGoToTask->SetTargetPos(m_targetPos);
        pGoToTask->SetMoveRatio(m_moveBlendRatio);
    }
    return m_pSubTask;
}

void CTaskComplexTrackEntity::CalcTargetPos(CPed *pPed)
{
    m_targetPos = m_pEntity->GetPosition();

    if (m_localOffset)
    {
        CVector right = m_pEntity->GetMatrix().GetRight();
        CVector forward = m_pEntity->GetMatrix().GetForward();
        m_targetPos += right * m_offsetPos.x;
        m_targetPos += forward * m_offsetPos.y;
    }
    else
    {
        m_targetPos.x += m_offsetPos.x;
        m_targetPos.y += m_offsetPos.y;
    }

    switch (m_pEntity->GetType())
    {
    case ENTITY_TYPE_VEHICLE:
    {
        CVehicle *pVehicle = (CVehicle *)m_pEntity;
        m_targetPos += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
    }
    break;
    case ENTITY_TYPE_PED:
    {
        CPed *pPed = (CPed *)m_pEntity;
        m_targetPos += pPed->m_vecMoveSpeed * CTimer::GetTimeStep();
    }
    break;
    }

    CVector pedToTarget = m_targetPos - pPed->GetPosition();
    pedToTarget.z = 0.0f;
    m_distToTargetSq = pedToTarget.MagnitudeSqr();
}

// The target blend ratio grows with the distance to the target: a fraction that is 0 up to IDLE_DIST, 0.5 at RUN_DIST
// and 1 from SPRINT_DIST on, square-rooted and scaled to the 0..3 move blend range (capped at running unless
// m_useSprint). The move ratio rises towards it by at most BLEND_UP_AMOUNT a call, and drops to it at once.
void CTaskComplexTrackEntity::CalcMoveRatio(CPed *pPed)
{
    static const float IDLE_DIST = 0.2f;
    static const float RUN_DIST = 1.0f;
    static const float SPRINT_DIST = 5.0f;
    static const float IDLE_DIST_SQ = IDLE_DIST * IDLE_DIST;
    static const float RUN_DIST_SQ = RUN_DIST * RUN_DIST;
    static const float SPRINT_DIST_SQ = SPRINT_DIST * SPRINT_DIST;
    static const float OO_SPRINT_TO_RUN_DIST = 1.0f / (SPRINT_DIST - RUN_DIST);
    static const float OO_RUN_TO_IDLE_DIST = 1.0f / (RUN_DIST - IDLE_DIST);
    static const float BLEND_UP_AMOUNT = 0.2f;

    if (m_distToTargetSq < IDLE_DIST_SQ)
        m_targetBlendRatio = 0.0f;
    else if (m_distToTargetSq > SPRINT_DIST_SQ)
        m_targetBlendRatio = 1.0f;
    else if (m_distToTargetSq < RUN_DIST_SQ)
        m_targetBlendRatio = (CMaths::Sqrt(m_distToTargetSq) - IDLE_DIST) * OO_RUN_TO_IDLE_DIST * 0.5f;
    else
        m_targetBlendRatio = 0.5f + ((CMaths::Sqrt(m_distToTargetSq) - RUN_DIST) * OO_SPRINT_TO_RUN_DIST * 0.5f);

    m_targetBlendRatio = CMaths::Sqrt(m_targetBlendRatio);
    m_targetBlendRatio *= 3.0f;

    if (!m_useSprint)
    {
        if (m_targetBlendRatio > 2.0f)
            m_targetBlendRatio = 2.0f;
    }

    float diff = m_targetBlendRatio - m_moveBlendRatio;
    if (diff > BLEND_UP_AMOUNT)
        m_moveBlendRatio += BLEND_UP_AMOUNT;
    else
        m_moveBlendRatio = m_targetBlendRatio;
}

void CTaskComplexTrackEntity::SetOffsetPos(CVector offsetPos)
{
    m_offsetPos = offsetPos;
}

float CTaskComplexTrackEntity::GetDistToTargetSq()
{
    return m_distToTargetSq;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskGangHassleVehicle

CTaskGangHassleVehicle::CTaskGangHassleVehicle(CVehicle *pVehicle, int32 posId, bool8 beAggressive, float targetRadius,
                                               float bbOffset)
    : CTaskComplex()
{
    m_pVehicle = pVehicle;
    m_posId = -1;  // posId isn't kept: CreateFirstSubTask takes a free slot round the vehicle
    m_beAggressive = beAggressive;
    m_targetRadius = targetRadius;
    m_bbOffset = bbOffset;
    m_animsReferenced = false;
    m_pDriver = NULL;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTaskGangHassleVehicle::~CTaskGangHassleVehicle()
{
    if (m_pVehicle)
    {
        if (m_posId >= 0)
            m_pVehicle->SetHasslePosId(m_posId, false);
        if (m_pVehicle)
            m_pVehicle->CleanUpOldReference((CEntity **)&m_pVehicle);
    }
    TIDYREF(m_pDriver, (CEntity **)&m_pDriver);
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

CTask *CTaskGangHassleVehicle::Clone() const
{
    CTaskGangHassleVehicle *pTask =
        new CTaskGangHassleVehicle(m_pVehicle, m_posId, m_beAggressive, m_targetRadius, m_bbOffset);
    return pTask;
}

CTask *CTaskGangHassleVehicle::CreateNextSubTask(CPed *pPed)
{
    if (!m_pVehicle)
        return NULL;

    if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY)
        return NULL;
    else if (m_pVehicle->m_nHealth < VEHICLE_HEALTH_ON_FIRE)
        return new CTaskComplexSmartFleeEntity(m_pVehicle, false, 30.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
                                               CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                               CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
    else if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GANG_HASSLE_PED)
        return NULL;
    else if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY)
        return NULL;
    else
        return new CTaskComplexTrackEntity(m_pVehicle, m_entityOffset, true, -1, 10.0f, 40.0f, true);
}

CTask *CTaskGangHassleVehicle::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pVehicle)
        return NULL;

    m_pDriver = m_pVehicle->pDriver;
    if (m_pDriver)
        REGREF(m_pDriver, (CEntity **)&m_pDriver);

    CColModel *colModel = &CModelInfo::GetColModel(m_pVehicle->GetModelIndex());
    CVector bBoxMin = colModel->GetBoundBox().m_vecMin;
    CVector bBoxMax = colModel->GetBoundBox().m_vecMax;
    if (bBoxMax.x - bBoxMin.x > 4.0f || bBoxMax.y - bBoxMin.y > 8.0f)
        return NULL;

    m_posId = m_pVehicle->GetSpareHasslePosId();
    if (m_posId == -1)
        return NULL;
    m_pVehicle->SetHasslePosId(m_posId, true);

    CalcTargetOffset();
    m_state = HVS_TRACKING_VEHICLE;
    pPed->DropEntityThatThisPedIsHolding(true);
    m_timer.Set(CTimer::GetTimeInMilliseconds(), CGeneral::GetRandomNumberInRange(150000, 250000));

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
    return CreateNextSubTask(pPed);
}

CTask *CTaskGangHassleVehicle::ControlSubTask(CPed *pPed)
{
    if (m_pSubTask && m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
    {
        if (!m_pVehicle)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                return NULL;
            return m_pSubTask;
        }
    }

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_timer.IsOutOfTime())
    {
        if (m_beAggressive)
        {
            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
                return m_pSubTask;
            return new CTaskComplexKillPedOnFoot(m_pDriver, -1, 0, 0, 0, 1);
        }
    }

    if (m_pVehicle && !m_pVehicle->pDriver && m_pDriver)
    {
        if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_GANG_HASSLE_PED)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                m_state = HVS_ATTACKING_DRIVER;

                if (m_beAggressive)
                    return new CTaskGangHasslePed(m_pDriver, 2, 12000, 20000);
                else
                    return new CTaskGangHasslePed(m_pDriver, 1, 12000, 20000);
            }
        }
    }

    // m_state: track the vehicle to the slot, align to face it, then hassle it (shout, rock it with kicks and shoves)
    // until out of range or misaligned again; HVS_ATTACKING_DRIVER once the driver has got out.
    CVector pedToTarget;
    float distToTargetSq = 100.0f;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY)
        distToTargetSq = ((CTaskComplexTrackEntity *)m_pSubTask)->GetDistToTargetSq();

    if (pPed->IsVisible() && distToTargetSq < 4.0f && !g_ikChainMan.IsLooking(pPed) &&
        CGeneral::GetRandomNumberInRange(0, 100) > 60)
    {
        float time = CGeneral::GetRandomNumberInRange(1000, 3000);
        CPed *pPedToLookAt = m_pVehicle->pDriver;
        if (pPedToLookAt)
            g_ikChainMan.LookAt("TaskHassleVehicle", pPed, pPedToLookAt, (int32)time, BONETAG_HEAD, NULL, true, 0.15f,
                                500, 3, false);
    }

    if (m_pSubTask && (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY ||
                       m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE))
    {
        if (m_pVehicle->m_nHealth < VEHICLE_HEALTH_ON_FIRE)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                return CreateNextSubTask(pPed);
        }

        if (m_state == HVS_TRACKING_VEHICLE)
        {
            if (!pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
            {
                int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
                if (randNum > 60)
                    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleShakeFist());
            }

            if (distToTargetSq <= m_targetRadius * m_targetRadius)
                m_state = HVS_ALIGNING_TO_VEHICLE;

            pPed->Say(CONTEXT_GLOBAL_CHASE_CAR, 0, 1.0f, false, false, false);
        }
        else if (m_state == HVS_ALIGNING_TO_VEHICLE)
        {
            float headingTarget = GetTargetHeading(pPed);
            pPed->SetDesiredHeading(headingTarget);
            float headingActual = pPed->GetHeading();

            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY)
            {
                if (distToTargetSq > m_targetRadius * m_targetRadius)
                    m_state = HVS_TRACKING_VEHICLE;
                else if (CMaths::Abs(headingActual - headingTarget) < 0.05f)
                    m_state = HVS_HASSLING_VEHICLE;
            }
        }
        else if (m_state == HVS_HASSLING_VEHICLE)
        {
            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TRACK_ENTITY)
            {
                if (distToTargetSq > m_targetRadius * m_targetRadius + 0.05f)
                    m_state = HVS_TRACKING_VEHICLE;
            }

            float headingTarget = GetTargetHeading(pPed);
            float headingActual = pPed->GetHeading();

            if (CMaths::Abs(headingActual - headingTarget) >= 0.1f)
                m_state = HVS_ALIGNING_TO_VEHICLE;

            int32 randSpeed = CGeneral::GetRandomNumberInRange(0, 3);
            switch (randSpeed)
            {
            case 0:
                pPed->Say(CONTEXT_GLOBAL_DRIVE_THROUGH_TAUNT, 0, 1.0f, false, false, false);
                break;
            case 1:
                pPed->Say(CONTEXT_GLOBAL_ATTACK_CAR, 0, 1.0f, false, false, false);
                break;
            case 2:
                pPed->Say(CONTEXT_GLOBAL_TIP_CAR, 0, 1.0f, false, false, false);
                break;
            }

            if (m_animsReferenced && pPed->GetMoveState() <= PEDMOVE_JOG)
            {
                if (!pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
                {
                    float randNum = CGeneral::GetRandomNumberInRange(0, 200);
                    if (randNum > 166)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                            new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_SHAKE_CAR, 4.0f, false));
                    else if (randNum > 133)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                            new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_BARGE_CAR, 4.0f, false));
                    else if (randNum > 100)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                            new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_KICK_CAR, 4.0f, false));
                    else if (randNum > 70)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleRunAnim(
                            ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
                    else if (randNum > 60)
                    {
                        if (!pPed->IsPlayingHandSignal())
                            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                                new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
                    }
                    else if (randNum > 40)
                        m_state = HVS_TRACKING_VEHICLE;
                }
                else
                {
                    if (distToTargetSq > m_targetRadius * m_targetRadius)
                        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);

                    float moveCarTime;
                    CAnimBlendAssociation *pAnim =
                        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SHAKE_CAR);
                    moveCarTime = 0.5f;
                    if (!pAnim)
                    {
                        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_BARGE_CAR);
                        if (pAnim)
                            moveCarTime = 0.7f;
                        else
                            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_KICK_CAR);
                    }

                    if (pAnim)
                    {
                        if (pAnim->GetCurrentTime() > moveCarTime &&
                            pAnim->GetCurrentTime() - pAnim->GetTimeStep() <= moveCarTime)
                        {
                            CVector vec1(0.0f, 0.0f, m_pVehicle->m_fMass * 0.02f);
                            CVector vec2;
                            switch (m_posId)
                            {
                            case 0:
                            case 2:
                                vec2 = -m_pVehicle->GetMatrix().GetRight();
                                break;
                            case 1:
                            case 3:
                                vec2 = m_pVehicle->GetMatrix().GetRight();
                                break;
                            case 4:
                                vec2 = -m_pVehicle->GetMatrix().GetForward();
                                break;
                            case 5:
                                vec2 = m_pVehicle->GetMatrix().GetForward();
                                break;
                            }

                            m_pVehicle->ApplyTurnForce(vec1, vec2);

                            float storedCarHealth = m_pVehicle->m_nHealth;
                            // hit the car with an unarmed punch's strike sphere for its damage effects, keeping the
                            // car's health
                            CTaskSimpleFight taskFight(m_pVehicle, MCOMMAND_ATTACK_1, 20000);
                            CMatrix hitMat(pPed->GetMatrix());
                            hitMat.tx += pPed->GetMatrix().GetForward().x;
                            hitMat.ty += pPed->GetMatrix().GetForward().y;
                            hitMat.tz += pPed->GetMatrix().GetForward().z;

                            taskFight.FightSetUpCol(0.5f);
                            taskFight.m_nComboSet = MCOMBO_UNARMED_1;
                            taskFight.m_nCurrentMove = MATTACK_2;
                            taskFight.m_nLastCommand = MCOMMAND_ATTACK_1;
                            int32 nNumCols = CCollision::ProcessColModels(
                                hitMat, CTaskSimpleFight::m_sStrikeColModel, m_pVehicle->GetMatrix(),
                                m_pVehicle->GetColModel(), CWorld::m_aTempColPts, NULL, NULL, false);
                            if (nNumCols > 0)
                                taskFight.FightHitCar(pPed, m_pVehicle, CWorld::m_aTempColPts[0].GetPosition(),
                                                      CWorld::m_aTempColPts[0].GetNormal(),
                                                      CWorld::m_aTempColPts[0].GetPieceTypeB(),
                                                      CWorld::m_aTempColPts[0].GetSurfaceTypeB());

                            m_pVehicle->m_nHealth = storedCarHealth;

                            m_pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_BOUNCE, 0.0f);
                        }
                    }
                }
            }
        }
    }

    return m_pSubTask;
}

// The hassle slots round the vehicle (m_posId): 0 left front, 1 right front, 2 left rear, 3 right rear, 4 behind,
// 5 in front, each m_bbOffset clear of the bounding box.
void CTaskGangHassleVehicle::CalcTargetOffset()
{
    m_entityOffset.x = m_entityOffset.y = m_entityOffset.z = 0.0f;
    CVector forward(0.0f, 1.0f, 0.0f);
    CVector right(1.0f, 0.0f, 0.0f);

    CColModel *colModel = &CModelInfo::GetColModel(m_pVehicle->GetModelIndex());
    CVector bBoxMin = colModel->GetBoundBox().m_vecMin;
    CVector bBoxMax = colModel->GetBoundBox().m_vecMax;

    switch (m_posId)
    {
    case 0:
        m_entityOffset.x += bBoxMin.x - m_bbOffset;
        m_entityOffset.y += bBoxMax.y * 0.5f;
        break;
    case 1:
        m_entityOffset.x += bBoxMax.x + m_bbOffset;
        m_entityOffset.y += bBoxMax.y * 0.5f;
        break;
    case 2:
        m_entityOffset.x += bBoxMin.x - m_bbOffset;
        m_entityOffset.y += bBoxMin.y * 0.5f;
        break;
    case 3:
        m_entityOffset.x += bBoxMax.x + m_bbOffset;
        m_entityOffset.y += bBoxMin.y * 0.5f;
        break;
    case 4:
        m_entityOffset.y += bBoxMin.y - m_bbOffset;
        break;
    case 5:
        m_entityOffset.y += bBoxMax.y + m_bbOffset;
        break;
    }
}

float CTaskGangHassleVehicle::GetTargetHeading(CPed *pPed)
{
    CVector forward = m_pVehicle->GetMatrix().GetForward();
    CVector right = m_pVehicle->GetMatrix().GetRight();
    CVector dir;
    switch (m_posId)
    {
    case 0:
        dir = right;
        break;
    case 1:
        dir = -right;
        break;
    case 2:
        dir = right;
        break;
    case 3:
        dir = -right;
        break;
    case 4:
        dir = forward;
        break;
    case 5:
        dir = -forward;
        break;
    }
    float heading = CGeneral::GetRadianAngleBetweenPoints(dir.x, dir.y, 0.0f, 0.0f);
    heading = CGeneral::LimitRadianAngle(heading);
    return heading;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskGangHasslePed

// hassleType: 0 eyes the ped up, 1 and 2 abuse it. When the hassle time runs out, type 0 ends, type 1 carries on and
// type 2 attacks the ped.
CTaskGangHasslePed::CTaskGangHasslePed(CPed *pPed, int32 hassleType, int32 hassleTimeMin, int32 hassleTimeMax)
    : CTaskComplex()
{
    m_pPed = pPed;
    m_hassleType = hassleType;
    m_hassleTimeMin = hassleTimeMin;
    m_hassleTimeMax = hassleTimeMax;
    m_animsReferenced = false;
    if (m_pPed)
        REGREF(m_pPed, (CEntity **)&m_pPed);
}

CTaskGangHasslePed::~CTaskGangHasslePed()
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

CTask *CTaskGangHasslePed::CreateNextSubTask(CPed *pPed)
{
    float distMult = CGeneral::GetRandomNumberInRange(3.0f, 5.0f);
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
        return NULL;
    return new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pPed, 999999, 1000, distMult, 2.0f, 2.0f,
                                                                        false, true);
}

CTask *CTaskGangHasslePed::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pPed)
        return NULL;
    float distMult = CGeneral::GetRandomNumberInRange(3.0f, 5.0f);
    m_timer.Set(CTimer::GetTimeInMilliseconds(), CGeneral::GetRandomNumberInRange(m_hassleTimeMin, m_hassleTimeMax));
    return new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pPed, 999999, 1000, distMult, 2.0f, 2.0f,
                                                                        false, true);
}

CTask *CTaskGangHasslePed::ControlSubTask(CPed *pPed)
{
    if (!m_pPed)
        return NULL;

    if (m_timer.IsOutOfTime())
    {
        switch (m_hassleType)
        {
        case 1:
            break;
        case 2:
            if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
                return new CTaskComplexKillPedOnFoot(m_pPed, -1, 0, 0, 0, 1);
            break;
        default:
            return NULL;
        }
    }

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_animsReferenced && !pPed->IsPlayingHandSignal() && !pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
    {
        int32 randNum = CGeneral::GetRandomNumberInRange(0, 200);
        if (randNum > 50 && randNum < 56)
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleRunAnim(
                ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
        else if (randNum == 100)
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
    }

    switch (m_hassleType)
    {
    case 0:
        pPed->Say(CONTEXT_GLOBAL_EYEING_PED, 0, 1.0f, false, false, false);
        break;
    case 1:
    case 2:
        CTaskComplexGangLeader::DoGangAbuseSpeech(pPed, m_pPed);
        break;
    }
    return m_pSubTask;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexStareAtPed

CTaskComplexStareAtPed::CTaskComplexStareAtPed(CPedGroup *pPedGroup, CPed *pPed, int32 timeout)
    : CTaskComplex()
{
    m_pPedGroup = pPedGroup;
    if (IsEntityPointerValid(pPed))
    {
        m_pPed = pPed;
        REGREF(m_pPed, (CEntity **)&m_pPed);
    }
    else
        m_pPed = NULL;
    m_lookInitialised = false;
    m_animsReferenced = false;
    m_timeout = timeout;
}

CTaskComplexStareAtPed::~CTaskComplexStareAtPed()
{
    TIDYREF(m_pPed, (CEntity **)&m_pPed);
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

CTask *CTaskComplexStareAtPed::Clone() const
{
    int32 time = m_timer.IsSet() ? m_timer.GetTimeLeft() : m_timeout;
    return new CTaskComplexStareAtPed(m_pPedGroup, m_pPed, time);
}

CTask *CTaskComplexStareAtPed::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY)
    {
        int32 time = CGeneral::GetRandomNumberInRange(500, 1500);
        return new CTaskSimpleStandStill(time, false, false, 8.0f);
    }
    return new CTaskComplexTurnToFaceEntityOrCoord(m_pPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                   CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
}

CTask *CTaskComplexStareAtPed::CreateFirstSubTask(CPed *pPed)
{
    m_timer.Set(CTimer::GetTimeInMilliseconds(), m_timeout);
    int32 time = CGeneral::GetRandomNumberInRange(500, 1500);
    return new CTaskSimpleStandStill(time, false, false, 8.0f);
}

CTask *CTaskComplexStareAtPed::ControlSubTask(CPed *pPed)
{
    bool finishTask = m_timer.IsSet() && m_timer.IsOutOfTime();

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_pPed != NULL && !finishTask)
    {
        CTaskComplexGangLeader::DoGangAbuseSpeech(pPed, m_pPed);
        if (!m_lookInitialised)
        {
            g_ikChainMan.LookAt("TaskStareAtPed", pPed, m_pPed, IK_LOOK_AT_FOREVER, BONETAG_HEAD, NULL, true, 0.15f,
                                500, 3, false);
            m_lookInitialised = true;
        }
        else
        {
            bool8 triggerLook = false;
            if (g_ikChainMan.GetLookAtEntity(pPed) != m_pPed)
                triggerLook = true;
            if (triggerLook)
                g_ikChainMan.LookAt("TaskStareAtPed", pPed, m_pPed, IK_LOOK_AT_FOREVER, BONETAG_HEAD, NULL, true, 0.15f,
                                    500, 3, false);
        }

        if (m_animsReferenced && m_pPed && m_pPedGroup && m_pPedGroup->GetGroupMembership()->GetLeader())
        {
            CVector vec = m_pPed->GetPosition() - m_pPedGroup->GetGroupMembership()->GetLeader()->GetPosition();
            if (vec.MagnitudeSqr() <= 64.0f)
            {
                if (!pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
                {
                    float randNum = CGeneral::GetRandomNumberInRange(0, 100);
                    if (randNum == 50)
                        pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleRunAnim(
                            ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f, false));
                }
                return m_pSubTask;
            }
        }
    }

    if (g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed, 500);
    return NULL;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskSimpleDoHandSignal

CTaskSimpleDoHandSignal::CTaskSimpleDoHandSignal()
    : CTaskSimple()
{
    m_initialised = false;
}

CTaskSimpleDoHandSignal::~CTaskSimpleDoHandSignal()
{
}

CTask *CTaskSimpleDoHandSignal::Clone() const
{
    CTaskSimpleDoHandSignal *pTask = new CTaskSimpleDoHandSignal();
    pTask->m_initialised = m_initialised;
    return pTask;
}

bool CTaskSimpleDoHandSignal::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return true;
}

bool CTaskSimpleDoHandSignal::ProcessPed(CPed *pPed)
{
    if (!pPed->GetIsOnScreen())
        return true;

    CTask *pTask = pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim();
    if (!m_initialised)
    {
        if (!pTask)
        {
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                new CTaskComplexPlayHandSignalAnim((AnimationId)-1, 4.0f));
            m_initialised = true;
        }
        else if (pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM)
            return true;
        else
        {
            pTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        }
    }
    else
    {
        if (pTask)
        {
            if (pTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_HANDSIGNAL_ANIM)
                return true;
        }
        else
            return true;
    }
    return false;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexSignalAtPed

CTaskComplexSignalAtPed::CTaskComplexSignalAtPed(CPed *pPed, int32 initialPause, bool8 playAnimAtEnd)
    : CTaskComplex()
{
    m_pPed = pPed;
    m_initialPause = 0;  // original bug: initialPause is dropped, so the random pause (-1) never happens
    m_playAnimAtEnd = playAnimAtEnd;
    m_animsReferenced = false;
    if (m_pPed)
        REGREF(m_pPed, (CEntity **)&m_pPed);
}

CTaskComplexSignalAtPed::~CTaskComplexSignalAtPed()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
    if (m_pPed)
        m_pPed->CleanUpOldReference((CEntity **)&m_pPed);
}

CTask *CTaskComplexSignalAtPed::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY)
    {
        int32 pauseTime = m_initialPause;
        if (pauseTime == -1)
            pauseTime = CGeneral::GetRandomNumberInRange(0, 2000);
        return new CTaskSimpleStandStill(pauseTime, false, false, 8.0f);
    }
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        return new CTaskSimpleDoHandSignal();
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_DO_HAND_SIGNAL && m_animsReferenced && m_playAnimAtEnd)
        return new CTaskSimpleRunAnim(ANIM_GANG_PED, CTaskComplexGangLeader::GetRandomGangAmbientAnim(pPed, NULL), 4.0f,
                                      false);
    return NULL;
}

CTask *CTaskComplexSignalAtPed::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pPed)
        return NULL;
    if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
        return NULL;

    pPed->StopPlayingHandSignal();
    g_ikChainMan.LookAt("TaskSignalAtPed", pPed, m_pPed, 5000, BONETAG_HEAD, NULL, true, 0.15f, 500, 3, false);
    return new CTaskComplexTurnToFaceEntityOrCoord(m_pPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                   CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
}

CTask *CTaskComplexSignalAtPed::ControlSubTask(CPed *pPed)
{
    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }

    if (m_pPed)
    {
        CVector pedToTarget = m_pPed->GetPosition() - pPed->GetPosition();
        float heading =
            CGeneral::LimitRadianAngle(CGeneral::GetRadianAngleBetweenPoints(pedToTarget.x, pedToTarget.y, 0.0f, 0.0f));
        pPed->SetDesiredHeading(heading);
    }
    return m_pSubTask;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskGoToVehicleAndLean

CTaskGoToVehicleAndLean::CTaskGoToVehicleAndLean(CVehicle *pVehicle, int32 time)
    : CTaskComplex()
{
    m_pVehicle = pVehicle;
    m_time = time;
    m_animsReferenced = false;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTaskGoToVehicleAndLean::~CTaskGoToVehicleAndLean()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
    if (m_pVehicle)
        m_pVehicle->CleanUpOldReference((CEntity **)&m_pVehicle);
}

bool CTaskGoToVehicleAndLean::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        DoTidyUp(pPed);
        return true;
    }
    else
    {
        if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent))
        {
            DoTidyUp(pPed);
            return true;
        }
        else
        {
            return false;
        }
    }
}

void CTaskGoToVehicleAndLean::DoTidyUp(CPed *pPed)
{
    if (m_pVehicle)
        m_pVehicle->m_nVehicleFlags.bHasGangLeaningOn = false;
    if (m_pSubTask)
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, NULL);
}

CTask *CTaskGoToVehicleAndLean::CreateNextSubTask(CPed *pPed)
{
    if (!m_pVehicle)
    {
        DoTidyUp(pPed);
        return NULL;
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
    {
        CVector dirVec = m_pVehicle->GetMatrix().GetRight();
        if (!m_onRHS)
            dirVec = -dirVec;
        float heading = CGeneral::GetRadianAngleBetweenPoints(dirVec.x, dirVec.y, 0.0f, 0.0f);
        CGeneral::LimitRadianAngle(heading);  // original bug: the limited angle is thrown away
        return new CTaskSimpleAchieveHeading(heading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                             CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
    {
        if (m_animsReferenced)
            return new CTaskLeanOnVehicle(m_pVehicle, m_time, false);
        return new CTaskSimpleStandStill(500, false, false, 8.0f);
    }

    DoTidyUp(pPed);
    return NULL;
}

CTask *CTaskGoToVehicleAndLean::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pVehicle || m_pVehicle->m_nVehicleFlags.bHasGangLeaningOn)
    {
        DoTidyUp(pPed);
        return NULL;
    }
    m_pVehicle->m_nVehicleFlags.bHasGangLeaningOn = true;
    m_targetPos = CalcTargetPos(pPed);
    if ((m_targetPos - pPed->GetPosition()).MagnitudeSqr() < 1.0f)
        return NULL;
    return new CTaskComplexGoToPointAndStandStill(PEDMOVE_WALK, m_targetPos, 0.05f, 2.0f, false, true);
}

CVector CTaskGoToVehicleAndLean::CalcTargetPos(CPed *pPed)
{
    CColModel *colModel = &CModelInfo::GetColModel(m_pVehicle->GetModelIndex());
    CVector bBoxMin = colModel->GetBoundBox().m_vecMin;
    CVector bBoxMax = colModel->GetBoundBox().m_vecMax;
    CVehicleModelInfo *pModelInfo;
    CVector targetPos(0.0f, 0.0f, 0.0f);
    CVector carToPed = pPed->GetPosition() - m_pVehicle->GetPosition();
    float dot = DotProduct(carToPed, m_pVehicle->GetRight());
    if (dot > 0.0f)
    {
        targetPos.x = bBoxMax.x + 0.5f;
        m_onRHS = true;
    }
    else
    {
        targetPos.x = bBoxMin.x - 0.5f;
        m_onRHS = false;
    }
    return m_pVehicle->GetMatrix() * targetPos;
}

CTask *CTaskGoToVehicleAndLean::ControlSubTask(CPed *pPed)
{
    if (!m_pVehicle)
    {
        DoTidyUp(pPed);
        return NULL;
    }
    if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount)
    {
        DoTidyUp(pPed);
        return NULL;
    }

    float speed = m_pVehicle->GetSpeed(pPed->GetPosition() - m_pVehicle->GetPosition()).Magnitude();
    if (m_pVehicle->pDriver || speed > 0.01f)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
        {
            DoTidyUp(pPed);
            return NULL;
        }
    }

    CVector targetPos = CalcTargetPos(pPed);
    CVector diffVec = targetPos - m_targetPos;
    float diffLenSqr = diffVec.MagnitudeSqr();
    if (diffLenSqr > 0.1f * 0.1f && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
    {
        DoTidyUp(pPed);
        return NULL;
    }

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
    return m_pSubTask;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskLeanOnVehicle

CTaskLeanOnVehicle::CTaskLeanOnVehicle(CEntity *pEntity, int32 duration, bool8 doInstantly)
    : CTaskSimple()
{
    m_pEntity = pEntity;
    m_duration = duration;
    m_doInstantly = doInstantly;
    m_pAnim = NULL;
    m_prevAnimId = (AnimationId)-1;
    m_taskFinished = false;
    m_taskAborting = false;
    m_taskAborted = false;
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);
}

CTaskLeanOnVehicle::~CTaskLeanOnVehicle()
{
    TIDYREF(m_pEntity, &m_pEntity);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

CTask *CTaskLeanOnVehicle::Clone() const
{
    return new CTaskLeanOnVehicle(m_pEntity, m_duration, m_doInstantly);
}

bool CTaskLeanOnVehicle::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_taskAborted = true;
        pPed->m_pNOCollisionVehicle = NULL;
        return true;
    }
    m_taskAborting = true;
    return false;
}

bool CTaskLeanOnVehicle::ProcessPed(CPed *pPed)
{
    if (!m_pEntity)
        m_taskAborted = true;
    pPed->m_pNOCollisionVehicle = m_pEntity;

    int32 currAnimId = m_pAnim ? m_pAnim->GetAnimId() : -1;
    if (m_taskAborted)
    {
        pPed->m_pNOCollisionVehicle = NULL;
        return true;
    }

    pPed->SetMoveState(PEDMOVE_STILL);

    if (m_taskFinished)
    {
        CAnimBlendAssociation *pAnim =
            RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_CARLEAN_OUT);
        if (!pAnim)
        {
            pPed->m_pNOCollisionVehicle = NULL;
            return true;
        }
    }

    if (m_taskAborting)
    {
        switch (currAnimId)
        {
        case ANIM_GANG_CARLEAN_IN:
            m_pAnim->SetBlendDelta(-8.0f);
            break;
        case ANIM_GANG_CARLEAN_LOOP:
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED, ANIM_GANG_CARLEAN_OUT,
                                                   1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
            return false;
        case ANIM_GANG_CARLEAN_OUT:
            m_pAnim->SetSpeed(3.0f);
            break;
        }
    }

    if (!m_pAnim)
    {
        switch (m_prevAnimId)
        {
        case -1:
            if (m_doInstantly)
            {
                if (m_duration >= 0)
                    m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED,
                                                       ANIM_GANG_CARLEAN_LOOP, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
            }
            else
            {
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED,
                                                       ANIM_GANG_CARLEAN_IN, 4.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
            }
            break;
        case ANIM_GANG_CARLEAN_IN:
            if (m_duration >= 0)
                m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED, ANIM_GANG_CARLEAN_LOOP,
                                                   1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
            break;
        }
    }
    else if (m_taskTimer.IsSet() && m_taskTimer.IsOutOfTime())
    {
        if (m_pAnim->GetAnimId() != ANIM_GANG_CARLEAN_OUT)
        {
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_GANG_PED, ANIM_GANG_CARLEAN_OUT,
                                                   1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
        }
    }
    return false;
}

void CTaskLeanOnVehicle::FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskLeanOnVehicle *pTask = (CTaskLeanOnVehicle *)pData;
    pTask->m_prevAnimId = (AnimationId)pAnim->GetAnimId();
    if (pTask->m_prevAnimId == ANIM_GANG_CARLEAN_OUT)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    if (pTask->m_taskAborting && pTask->m_prevAnimId == ANIM_GANG_CARLEAN_IN)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    pTask->m_pAnim = NULL;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexPassObject

CTaskComplexPassObject::CTaskComplexPassObject(CPed *pPed, bool8 isPasser)
    : CTaskComplex()
{
    m_pPed = pPed;
    m_isPasser = isPasser;
    if (m_pPed)
        REGREF(m_pPed, (CEntity **)&m_pPed);
}

CTaskComplexPassObject::~CTaskComplexPassObject()
{
    if (m_pPed)
        m_pPed->CleanUpOldReference((CEntity **)&m_pPed);
}

bool CTaskComplexPassObject::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    AbortIK(pPed);
    return true;
}

void CTaskComplexPassObject::AbortIK(CPed *pPed)
{
    if (g_ikChainMan.IsArmPointing(0, pPed))
        g_ikChainMan.AbortPointArm(0, pPed, 500);
}

CTask *CTaskComplexPassObject::CreateNextSubTask(CPed *pPed)
{
    if (m_pPed && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY)
    {
        g_ikChainMan.PointArm("CTaskComplexPassObject", 0, pPed, NULL, -1, (RwV3d *)&m_targetPos, 0.25f, 250, 30.0f);
        return new CTaskSimpleStandStill(999999, false, false, 8.0f);
    }
    AbortIK(pPed);
    return NULL;
}

CTask *CTaskComplexPassObject::CreateFirstSubTask(CPed *pPed)
{
    if (m_pPed)
    {
        if (pPed->IsPlayer() || m_pPed->IsPlayer() == true)
        {
            AbortIK(pPed);
            return NULL;
        }
        m_pEntity = (m_isPasser ? pPed : m_pPed)->GetEntityThatThisPedIsHolding();
        if (m_pEntity)
            REGREF(m_pEntity, &m_pEntity);

        CVector vec = m_pPed->GetPosition() - pPed->GetPosition();
        float dist = vec.MagnitudeSqr();
        if (dist <= 2.25f)
        {
            m_timer.Set(CTimer::GetTimeInMilliseconds(), 1000);
            m_targetPos = m_pPed->GetPosition() + vec * 0.5f;
            return new CTaskComplexTurnToFaceEntityOrCoord(m_pPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
    }
    AbortIK(pPed);
    return NULL;
}

CTask *CTaskComplexPassObject::ControlSubTask(CPed *pPed)
{
    int32 currTime;
    if (m_pPed)
    {
        if (m_timer.IsSet() && m_timer.IsOutOfTime())
        {
            // the receiver takes the object from the passer's hand into its own right hand
            if (!m_isPasser && m_pEntity)
            {
                CTaskSimpleHoldEntity *pTask =
                    (CTaskSimpleHoldEntity *)m_pPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
                if (pTask)
                {
                    CEntity *pEntity = pTask->GetEntityBeingHeld();
                    pTask->DropEntity(m_pPed, false);
                    CVector offset(0.0f, 0.0f, 0.0f);
                    pPed->GetPedIntelligence()->AddTaskSecondary(
                        new CTaskSimpleHoldEntity(pEntity, &offset, PED_HANDR, 16, ANIM_STD_NUM, ANIM_STD_PED, true),
                        CTaskManager::TASK_SECONDARY_PARTIAL_ANIM);
                }
            }
            AbortIK(pPed);
            return NULL;
        }
        return m_pSubTask;
    }
    AbortIK(pPed);
    return NULL;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexGangJoinRespond

CTaskComplexGangJoinRespond::CTaskComplexGangJoinRespond(bool8 response)
    : CTaskComplex()
{
    m_response = response;
    m_animsReferenced = false;
}

CTaskComplexGangJoinRespond::~CTaskComplexGangJoinRespond()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

bool CTaskComplexGangJoinRespond::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return true;
}

CTask *CTaskComplexGangJoinRespond::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_ANIM)
    {
        return NULL;
    }
    else
    {
        if (m_animsReferenced)
        {
            if (m_response == true)
            {
                return new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_JOIN_YES, 4.0f, false);
            }
            else
            {
                return new CTaskSimpleRunAnim(ANIM_GANG_PED, ANIM_GANG_JOIN_NO, 4.0f, false);
            }
        }
        else
        {
            m_attempts++;

            if (m_attempts > 10)
            {
                return NULL;
            }
            else
            {
                return new CTaskSimpleStandStill(250, false, false, 8.0f);
            }
        }
    }
}

CTask *CTaskComplexGangJoinRespond::CreateFirstSubTask(CPed *pPed)
{
    m_attempts = 0;
    return new CTaskComplexTurnToFaceEntityOrCoord(FindPlayerPed(0),
                                                   CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                   CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
}

CTask *CTaskComplexGangJoinRespond::ControlSubTask(CPed *pPed)
{
    CVector vDir;
    vDir.FromSubtract(FindPlayerPed(-1)->GetPosition(), pPed->GetPosition());
    vDir.z = 0.0f;
    vDir.Normalise();
    float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
    fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
    pPed->SetDesiredHeading(fDesiredHeading);

    if (!m_animsReferenced)
    {
        if (CTaskComplexGangLeader::ShouldLoadGangAnims())
        {
            int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
            CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
            if (pAnimBlock->m_loaded != true)
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_animsReferenced = true;
            }
        }
    }
    else if (!CTaskComplexGangLeader::ShouldLoadGangAnims())
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("gangs");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
    return m_pSubTask;
}

///////////////////////////////////////////////////////////////////////////////
// CTaskComplexProstituteSolicit

const float CTaskComplexProstituteSolicit::ms_fMaxSolicitDistanceSqr = 100.0f;
const int CTaskComplexProstituteSolicit::ms_iGiveUpTime = 10000;
const float CTaskComplexProstituteSolicit::ms_fMaxSolicitSpeedSqr = 4.0f;
const float CTaskComplexProstituteSolicit::ms_fSlowEnoughSpeedForSexSqr = 0.5625f;
const float CTaskComplexProstituteSolicit::ms_fMinSecludedDistForSexSqr = 400.0f;
const float CTaskComplexProstituteSolicit::ms_fTooCloseDistForSexSqr = 56.25f;
const int CTaskComplexProstituteSolicit::ms_iScanForPedsFreq = 1000;
const float CTaskComplexProstituteSolicit::ms_fGiveUpDistanceSqr = 16.0f;
const int CTaskComplexProstituteSolicit::ms_iChargePerSec = 2;
const int CTaskComplexProstituteSolicit::ms_iHealthPerSec = 2;
const int CTaskComplexProstituteSolicit::ms_iShagFreqSlow = 850;
const int CTaskComplexProstituteSolicit::ms_iShagFreqMid = 450;
const int CTaskComplexProstituteSolicit::ms_iShagFreqFast = 120;

CTaskComplexProstituteSolicit::CTaskComplexProstituteSolicit(CPed *pPunterPed)
    : CTaskComplex()
{
    m_pPunterPed = pPunterPed;
    m_iLastTimeCarMoving = 0;
    m_iNextTimeToScanForPeds = 0;
    m_iSecondsCounter = 0;
    m_iShaggingFreq = ms_iShagFreqSlow;
    m_iShagTimeLeft = 0;
    m_bWaitingToStopInSecludedSpot = false;
    m_bHavingSex = false;
    m_bHadEnough = false;
    m_bPedsNearby = false;
    m_bPedsReallyNear = false;
    m_bCopNearby = false;
    m_bFirstTime = true;
    m_bWaitAfterEnteringCar = true;
    m_bSexCamModeEnabled = false;
    m_bDoSexAudio = true;
    m_bAgreedToSex = false;
    m_bNoMoreHealth = false;
    m_bHavePrintedSecludedMessage = false;
    REGREF(m_pPunterPed, (CEntity **)&m_pPunterPed);
}

CTaskComplexProstituteSolicit::~CTaskComplexProstituteSolicit()
{
    CPlayerPed *pPlayerPed = FindPlayerPed(-1);

    if (pPlayerPed)
    {
        CPlayerPedData *pPlayerData = pPlayerPed->GetPlayerData();
        if (pPlayerData->m_pCurrentProstitutePed)
        {
            pPlayerData->m_pCurrentProstitutePed->CleanUpOldReference(
                (CEntity **)&pPlayerData->m_pCurrentProstitutePed);
            pPlayerData->m_pCurrentProstitutePed = NULL;
        }

        if (m_bSexCamModeEnabled)
        {
            m_bSexCamModeEnabled = false;
        }
    }
}

bool CTaskComplexProstituteSolicit::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool bAbort = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (bAbort == true)
        m_bSexCamModeEnabled = false;
    return bAbort;
}

bool CTaskComplexProstituteSolicit::IsTaskValid(CPed *pProzzyPed, CPed *pPunterPed)
{
    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    if (!pPunterPed || pPunterPed != pPlayerPed)
        return false;

    if (pPunterPed->m_nPedFlags.bInVehicle == false)
        return false;
    if (!pPunterPed->m_pMyVehicle || pPunterPed->m_nPedFlags.bIsBeingArrested)
        return false;

    if (pPunterPed->GetPlayerData()->m_pCurrentProstitutePed &&
        pPunterPed->GetPlayerData()->m_pCurrentProstitutePed != pProzzyPed)
        return false;

    if (pPunterPed->m_pMyVehicle->GetVehicleAppearance() != APR_CAR || pPunterPed->m_pMyVehicle->IsUpsideDown() ||
        pPunterPed->m_pMyVehicle->IsOnItsSide())
        return false;

    if (pPunterPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
        return false;

    if (pPunterPed->m_pMyVehicle->pDriver != pPunterPed)
        return false;

    if (pProzzyPed->m_pMyVehicle && pProzzyPed->m_pMyVehicle != pPunterPed->m_pMyVehicle)
        return false;

    if (!pProzzyPed->m_pMyVehicle && pPunterPed->m_pMyVehicle->m_nNumPassengers != 0)
        return false;

    if (pProzzyPed->m_pMyVehicle && pProzzyPed->m_pMyVehicle->m_nNumPassengers != 1)
        return false;

    if (pPunterPed->m_pMyVehicle->m_nMaxPassengers == 0 || pPunterPed->m_pMyVehicle->UsesTandemSeating())
        return false;

    CVector vDiff = pPunterPed->GetPosition() - pProzzyPed->GetPosition();
    if (vDiff.MagnitudeSqr() > ms_fMaxSolicitDistanceSqr)
        return false;

    if (CTheScripts::IsPlayerOnAMission() || CGameLogic::IsCoopGameGoingOn())
        return false;

    return true;
}

void CTaskComplexProstituteSolicit::GetRidOfPlayerProstitute()
{
    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    CPed *pProzzyPed = pPlayerPed->GetPlayerData()->m_pCurrentProstitutePed;
    if (pProzzyPed)
    {
        CTaskComplexProstituteSolicit *pProzzyTask =
            (CTaskComplexProstituteSolicit *)pProzzyPed->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT);
        if (pProzzyTask)
            pProzzyTask->SetHadEnough();
    }
}

CTask *CTaskComplexProstituteSolicit::CreateFirstSubTask(CPed *pPed)
{
    if (IsTaskValid(pPed, m_pPunterPed) == false)
    {
        m_bHadEnough = true;
        return NULL;
    }

    m_InitialVehiclePos = m_pPunterPed->m_pMyVehicle->GetPosition();
    m_pPunterPed->GetPlayerData()->m_pCurrentProstitutePed = pPed;
    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    CPlayerPedData *pPlayerData = pPlayerPed->GetPlayerData();
    REGREF(pPlayerData->m_pCurrentProstitutePed, (CEntity **)&pPlayerData->m_pCurrentProstitutePed);
    if (m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged != pPed)
    {
        TIDYREF(m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged,
                (CEntity **)&m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged);
        m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged = pPed;
        REGREF(m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged,
               (CEntity **)&m_pPunterPed->GetPlayerData()->m_pLastProstituteShagged);
    }
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
}

CTask *CTaskComplexProstituteSolicit::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pNewSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pNewSubTask = new CTaskComplexLeaveCar(m_pPunterPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        CMatrix mInvVehicleMat;
        Invert(m_pPunterPed->m_pMyVehicle->GetMatrix(), mInvVehicleMat);
        CVector vWorldPosLF = CCarEnterExit::GetPositionToOpenCarDoor(*m_pPunterPed->m_pMyVehicle, CAR_DOOR_LF);
        CVector vWorldPosRF = CCarEnterExit::GetPositionToOpenCarDoor(*m_pPunterPed->m_pMyVehicle, CAR_DOOR_RF);
        CVector vDiffLF = pPed->GetPosition() - vWorldPosLF;
        CVector vDiffRF = pPed->GetPosition() - vWorldPosRF;
        CVector vOffsetVec;
        if (vDiffLF.MagnitudeSqr() < vDiffRF.MagnitudeSqr())
            vOffsetVec = mInvVehicleMat * vWorldPosLF;
        else
            vOffsetVec = mInvVehicleMat * vWorldPosRF;
        pNewSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset>(
            m_pPunterPed->m_pMyVehicle, 50000, 1000, 1.0f, 2.0f, 2.0f, false, false);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(vOffsetVec);
        ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset> *)pNewSubTask)
            ->SetEntitySeekPosCalculator(seekPosCalculator);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        pNewSubTask =
            new CTaskComplexTurnToFaceEntityOrCoord(m_pPunterPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                    CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pNewSubTask = new CTaskSimpleStandStill(5000, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pNewSubTask = new CTaskComplexEnterCarAsPassenger(m_pPunterPed->m_pMyVehicle, CAR_DOOR_RF, false);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE:
        m_bWaitingToStopInSecludedSpot = true;
        m_bHavingSex = false;
        pNewSubTask = new CTaskComplexCarDrive(m_pPunterPed->m_pMyVehicle);
        break;
    }
    return pNewSubTask;
}

CTask *CTaskComplexProstituteSolicit::CreateNextSubTask(CPed *pPed)
{
    if (!m_pPunterPed)
        return NULL;

    if (IsTaskValid(pPed, m_pPunterPed) == false)
        m_bHadEnough = true;

    CTask *pNextSubTask = NULL;
    GxtChar *pString;

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        g_ikChainMan.LookAt("TaskProzzy", pPed, m_pPunterPed, 5000, -1, NULL, false, IK_LOOK_AT_SPEED,
                            IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        pPed->Say(CONTEXT_GLOBAL_SOLICIT, 0, 1.0f, false, false, false);
        pString = TheText.Get("PROS_04");
        CMessages::AddMessage("PROS_04", pString, 5000, 1, true);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_bAgreedToSex)
        {
            if (!CCheat::IsCheatActive(CCheat::PIMP_CHEAT) &&
                FindPlayerPed(-1)->GetPlayerInfoForThisPlayerPed()->Score < 20)
            {
                CMessages::ClearMessages(false);
                {
                    GxtChar *pString = TheText.Get("PROS_06");
                    CMessages::AddMessage("PROS_06", pString, 2000, 1, true);
                    pString = TheText.Get("PROS_09");
                    CMessages::AddMessage("PROS_09", pString, 3000, 1, true);
                }
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pPed->Say(CONTEXT_GLOBAL_SOLICIT_THANKS, 0, 1.0f, false, false, false);
        m_InitialVehiclePos = m_pPunterPed->m_pMyVehicle->GetPosition();
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        g_ikChainMan.LookAt("TaskProzzy", pPed, m_pPunterPed, 2500, -1, NULL, false, IK_LOOK_AT_SPEED,
                            IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexProstituteSolicit::ControlSubTask(CPed *pPed)
{
    if (m_bHavingSex && !m_bSexCamModeEnabled)
        m_bSexCamModeEnabled = true;
    else if (!m_bHavingSex && m_bSexCamModeEnabled)
        m_bSexCamModeEnabled = false;

    int iNewSubTaskType = CTaskTypes::TASK_NONE;

    if (IsTaskValid(pPed, m_pPunterPed) == false)
    {
        m_bSexCamModeEnabled = false;
        m_bHadEnough = true;
    }

    int iTimeDeltaInMs = (int)(CTimer::GetTimeStepInSeconds() * 1000.0f);

    if (m_bHadEnough)
    {
        if (m_iShagTimeLeft)
        {
            m_iShagTimeLeft -= iTimeDeltaInMs;
            if (m_iShagTimeLeft > 0)
                return m_pSubTask;

            CAEPedSpeechAudioEntity::SetCJMood(MOOD_WR, AFTER_SEX_MOOD_TIME_MS, -1, -1, -1);

            m_pPunterPed->Say(CONTEXT_GLOBAL_AFTER_SEX, 0, 1.0f, false, false, false);

            m_iShagTimeLeft = 0;
        }
        else if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
            iNewSubTaskType = CTaskTypes::TASK_COMPLEX_LEAVE_CAR;
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
    {
        if (Pads[0].ConversationYesJustDown() == true)
        {
            m_bAgreedToSex = true;
            if (m_pPunterPed)
                m_pPunterPed->Say(CONTEXT_GLOBAL_SOLICIT_PRO_YES, 0, 1.0f, false, false, false);
            return CreateNextSubTask(pPed);
        }
        else if (Pads[0].ConversationNoJustDown() == true)
        {
            if (m_pPunterPed)
                m_pPunterPed->Say(CONTEXT_GLOBAL_SOLICIT_PRO_NO, 0, 1.0f, false, false, false);
            m_bHadEnough = true;
        }
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY ||
             m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)
    {
        CVector vDiff = m_pPunterPed->m_pMyVehicle->GetPosition() - m_InitialVehiclePos;
        float fDistSqr = vDiff.MagnitudeSqr();
        if (fDistSqr > ms_fGiveUpDistanceSqr)
            m_bHadEnough = true;
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE)
    {
        uint32 iTimeInMs = CTimer::GetTimeInMilliseconds();

        if (TheCamera.WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
        {
            m_iLastTimeCarMoving = iTimeInMs;
            m_bWaitAfterEnteringCar = true;
            m_bSexCamModeEnabled = false;
            m_bNoMoreHealth = true;
            m_iShagTimeLeft = SHAG_RESUME_TIME_MS;

            return m_pSubTask;
        }

        CVector vSpeedPerSec = m_pPunterPed->m_pMyVehicle->m_vecMoveSpeed * 50.0f;
        float fVelSqr = vSpeedPerSec.MagnitudeSqr();

        bool bCarIsStopped = fVelSqr < ms_fSlowEnoughSpeedForSexSqr;

        if (!bCarIsStopped || m_bWaitAfterEnteringCar)
        {
            m_iLastTimeCarMoving = iTimeInMs;
            m_bWaitAfterEnteringCar = false;
        }

        CWanted *pWanted = FindPlayerWanted(-1);

        if (iTimeInMs > m_iNextTimeToScanForPeds)
        {
            m_bPedsNearby = false;
            m_bPedsReallyNear = false;
            m_bCopNearby = false;
            m_iNextTimeToScanForPeds = iTimeInMs + ms_iScanForPedsFreq;

            CPedIntelligence *pPedAI = pPed->GetPedIntelligence();
            for (int i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
            {
                CPed *pNearbyPed = (CPed *)pPedAI->GetNearbyPeds()[i];
                if (pNearbyPed == NULL || pNearbyPed == m_pPunterPed || pNearbyPed->GetPedType() == PEDTYPE_PROSTITUTE)
                    continue;

                CVector vDiff = pNearbyPed->GetPosition() - pPed->GetPosition();
                float fDistSqr = vDiff.MagnitudeSqr();

                if (fDistSqr < ms_fTooCloseDistForSexSqr)
                    m_bPedsReallyNear = true;

                if (fDistSqr < ms_fMinSecludedDistForSexSqr)
                    m_bPedsNearby = true;

                if (pNearbyPed->GetPedType() == PEDTYPE_COP && m_bHavingSex && pWanted &&
                    pWanted->GetWantedLevel() <= 0)
                {
                    bool bUsesCol = m_pPunterPed->m_pMyVehicle->GetUsesCollision();
                    m_pPunterPed->m_pMyVehicle->SetUsesCollision(false);

                    bool bLOS = CWorld::GetIsLineOfSightClear(pNearbyPed->GetPosition(), m_pPunterPed->GetPosition(),
                                                              true, true, false, true, false, true, false);

                    m_pPunterPed->m_pMyVehicle->SetUsesCollision(bUsesCol);

                    if (bLOS == true)
                        m_bCopNearby = true;
                }
            }
        }

        if (m_bWaitingToStopInSecludedSpot)
        {
            if (bCarIsStopped && iTimeInMs - m_iLastTimeCarMoving > SECLUDED_STOP_TIME_MS)
            {
                if (!m_bPedsNearby)
                {
                    m_bWaitingToStopInSecludedSpot = false;
                    m_bHavingSex = true;
                    m_iSecondsCounter = iTimeInMs;
                    GxtChar *pString = TheText.Get("PROS_02");
                    CMessages::AddMessage("PROS_02", pString, 2000, 1, true);
                }
                else if (!m_bHavePrintedSecludedMessage)
                {
                    GxtChar *pString = TheText.Get("PROS_01");
                    CMessages::AddMessage("PROS_01", pString, 3000, 1, true);
                    m_bHavePrintedSecludedMessage = true;
                }
            }
        }
        else if (m_bHavingSex)
        {
            if (m_bFirstTime)
            {
                m_bFirstTime = false;
                m_iShagTimeLeft = SHAG_FIRST_TIME_MS;
                CStats::IncrementStat(TIMES_VISITED_PROSTITUTE, 1.0f);
            }

            bool bPadQuitPressed = Pads[0].GetAccelerate() || Pads[0].GetBrake();
            uint32 iRand = CGeneral::GetRandomNumber();
            bool bInterrupted = false;

            if (m_bCopNearby && pWanted && pWanted->GetWantedLevel() <= 0)
            {
                FindPlayerWanted(-1)->SetWantedLevel(1);
                bInterrupted = true;
            }

            if (bPadQuitPressed || m_bPedsReallyNear || bInterrupted)
            {
                m_bHavingSex = false;
                m_iLastTimeCarMoving = iTimeInMs;
                m_bWaitingToStopInSecludedSpot = true;
                m_bNoMoreHealth = true;

                if (bPadQuitPressed && (iRand < RAND_MAX / 4 || m_iShagTimeLeft < SHAG_MIN_TIME_LEFT_MS))
                {
                    m_bHadEnough = true;
                    m_iShagTimeLeft = 0;
                    GxtChar *pString = TheText.Get("PROS_09");
                    CMessages::AddMessage("PROS_09", pString, 3000, 1, true);
                }
                else if (m_iShagTimeLeft < SHAG_MIN_TIME_LEFT_MS)
                {
                    m_bHadEnough = true;
                    m_iShagTimeLeft = 0;
                }
                else if (!bPadQuitPressed)
                {
                    GxtChar *pString = TheText.Get("PROS_01");
                    CMessages::AddMessage("PROS_01", pString, 3000, 1, true);
                    m_iShagTimeLeft = SHAG_RESUME_TIME_MS;
                }
                else
                    m_iShagTimeLeft = SHAG_RESUME_TIME_MS;
            }
            else
            {
                m_iShaggingFreq -= iTimeDeltaInMs;
                if (m_iShaggingFreq <= 0)
                {
                    float fRand = CGeneral::GetRandomNumberInRange(-0.5f, -0.9f);

                    if (m_iShagTimeLeft > SHAG_FREQ_SLOW_ABOVE_MS)
                        m_iShaggingFreq = ms_iShagFreqSlow;
                    else if (m_iShagTimeLeft > SHAG_FREQ_MID_ABOVE_MS)
                        m_iShaggingFreq = ms_iShagFreqMid;
                    else if (m_iShagTimeLeft > SHAG_FREQ_FAST_ABOVE_MS)
                        m_iShaggingFreq = ms_iShagFreqFast;
                    else
                    {
                        m_iShaggingFreq = ms_iShagFreqSlow;
                        fRand *= 0.5f;
                        CPad::GetPad(0)->StartShake(1000, 120, 0);
                    }

                    CVector vVehiclePos = m_pPunterPed->m_pMyVehicle->GetPosition();
                    CVector vPedPos = m_pPunterPed->GetPosition();

                    float fVehicleMass = m_pPunterPed->m_pMyVehicle->m_fMass;
                    float fPunterMass = m_pPunterPed->m_fMass;
                    float fForceVal = CMaths::Max(CMaths::Min(150.0f, fVehicleMass / 15.0f), fPunterMass);

                    fForceVal = fRand * fForceVal;

                    m_pPunterPed->m_pMyVehicle->ApplyTurnForce(
                        0.0f, 0.0f, fForceVal, ((iRand & 1) ? vPedPos : pPed->GetPosition()).x - vVehiclePos.x,
                        ((iRand & 1) ? vPedPos : pPed->GetPosition()).y - vVehiclePos.y, 0.0f);

                    m_pPunterPed->m_pMyVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_BOUNCE, 0.0f);

                    if (m_bDoSexAudio && iRand > RAND_MAX / 8)
                    {
                        if ((uint16)iRand < 255)
                            pPed->Say(CONTEXT_GLOBAL_GIVING_HEAD, 0, 0.5f, false, false, false);
                        else
                            pPed->Say(CONTEXT_GLOBAL_HAVING_SEX, 0, 0.5f, false, false, false);
                    }
                }

                m_iShagTimeLeft -= iTimeDeltaInMs;
                if (m_iShagTimeLeft <= 0)
                {
                    m_iShagTimeLeft = SHAG_END_WAIT_MS;
                    m_bHavingSex = false;
                    m_bHadEnough = true;
                }

                if (iTimeInMs - m_iSecondsCounter > 1000)
                {
                    m_iSecondsCounter = iTimeInMs;

                    CPlayerInfo *pPlayerInfo = ((CPlayerPed *)m_pPunterPed)->GetPlayerInfoForThisPlayerPed();

                    if (CCheat::IsCheatActive(CCheat::PIMP_CHEAT))
                        pPlayerInfo->Score += ms_iChargePerSec;
                    else if (pPlayerInfo->Score >= ms_iChargePerSec)
                    {
                        pPlayerInfo->Score -= ms_iChargePerSec;

                        CStats::IncrementStat(PROSTITUTE_BUDGET, ms_iChargePerSec);

                        pPed->m_MoneyCarried++;
                    }
                    else
                    {
                        pPlayerInfo->Score = 0;
                        m_bHavingSex = false;
                        m_bHadEnough = true;
                        m_iShagTimeLeft = 0;

                        CMessages::ClearMessages(false);

                        GxtChar *pString = TheText.Get("PROS_06");
                        CMessages::AddMessage("PROS_06", pString, 2000, 1, true);
                        pString = TheText.Get("PROS_09");
                        CMessages::AddMessage("PROS_09", pString, 3000, 1, true);
                    }

                    if (!m_bNoMoreHealth)
                        pPlayerInfo->AddHealth(ms_iHealthPerSec);
                }
            }
        }
    }

    if (iNewSubTaskType != CTaskTypes::TASK_NONE)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            return CreateSubTask(iNewSubTaskType, pPed);
    }

    return m_pSubTask;
}
