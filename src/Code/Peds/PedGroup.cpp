// Every function matches. ComputeResponseLeaderEnteredCar's
// `pLastFollower = membership.GetLeader()` re-reads the
// leader (GVN removes the load only after LoopSimplify; the non-empty block before the while loop places the split
// outer header so the latch compares `cmp #6; blt`).
// Also left:
// - weak copies the linker takes from other units (not this one's to match): CTaskSimpleChat::Serialize (the
//   original's is savegame_overlay.o's, with its inline helpers) and the CTaskComplexSeekEntity<Standard> copies.
// - guesses, marked where they are: the d of ComputeDoDealResponse and ComputeGreetResponse, ComputeFleePedResponse's
//   random range, PlaceChatGroup's radius formula and AddEvent's unused pReporter. The followers' loops are written
//   `< CPedGroupMembership::LEADER` (the followers take the slots before the leader's); that spelling is unconfirmed.
// The globals are defined where the compile unit's DWARF puts them (allocators before
// CPedGroupDefaultTaskAllocators::Get, CPedGroups' statics before AddGroup, the gang sizes before PlaceGroup): that
// gives the original's .ARM.extab order and the static initialiser's numbering (`__cxx_global_var_init.7` for
// ms_groups: `.6` is the second string literal, "CompGreetResp", which takes the same counter).
#include "../Event/Events.h"
#include "PedGroup.h"
#include "../Core/General.h"
#include "../Core/player.h"
#include "../Core/Camera.h"
#include "../Core/World.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/pedplacement.h"
#include "../Peds/population.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Effects/fxSystem.h"
#include "../Control/script.h"
#include "../Event/EventTypes.h"
#include "../EventHandler/EventHandler.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../FrontEnd/Radar.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/copped.h"
#include "../Ragdoll/IKChain.h"
#include "../Weapons/Weapon.h"
#include "../Task/TaskAllocator/formation.h"
#include "../Task/TaskAllocator/taskallocator.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskFlee.h"
#include "../Task/TaskGangs.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskPartner.h"
#include "../Task/TaskSeekEntity.h"
#include "../Vehicles/Vehicle.h"

// names ours, not the original's (unconfirmed)
#define STARE_TIME_FOREVER 99999999  // a stare at a threat that lasts until something else happens
#define GROUP_NEAR_LEADER_DIST_SQR 64.0f  // a group responds to a ped this close to its leader,
#define GROUP_THREAT_MAX_DIST_SQR 144.0f  // or, for a threat it can hassle, this close
#define PLACEMENT_MAX_HIT_OBJECTS 9  // the objects IsPositionClearForPed may report for a new gang member

const float CPedGroupMembership::ms_fMaxSeparation = 60.0f;
const float CPedGroupMembership::ms_fPlayerGroupMaxSeparation = 120.0f;

CPedGroupMembership::CPedGroupMembership()
{
    for (int i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        m_pMembers[i] = NULL;
    }
    m_fMaxSeparation = ms_fMaxSeparation;
}

CPedGroupMembership::CPedGroupMembership(const CPedGroupMembership &src)
{
    From(src);
}

CPedGroupMembership::~CPedGroupMembership()
{
    Flush();
}

void CPedGroupMembership::Flush()
{
    int i;
    for (i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        if (m_pMembers[i])
        {
            RemoveMember(i);
        }
    }
}

void CPedGroupMembership::RemoveAllFollowers(bool bLeaveMissionPeds)
{
    int i;
    for (i = 0; i < LEADER; i++)
    {
        if (m_pMembers[i])
        {
            if (bLeaveMissionPeds == true && m_pMembers[i]->GetCharCreatedBy() == MISSION_CHAR)
                continue;
            RemoveMember(i);
        }
    }
}

void CPedGroupMembership::RemoveNFollowers(Int32 N)
{
    int i;
    for (i = 0; i < LEADER; i++)
    {
        if (m_pMembers[i] && N > 0 && m_pMembers[i]->GetCharCreatedBy() != MISSION_CHAR)
        {
            RemoveMember(i);
            N--;
        }
    }
}

void CPedGroupMembership::From(const CPedGroupMembership &src)
{
    int i;
    for (i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        AddMember(src.m_pMembers[i], i);
    }
    m_pPedGroup = src.m_pPedGroup;
    m_fMaxSeparation = src.m_fMaxSeparation;
}

int32 CPedGroupMembership::GetObjectForPedToHold()
{
    // a cigarette a third of the time, a bottle another third, nothing otherwise
    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);

    if (randNum <= 32)
    {
        return MI_GANG_SMOKE;
    }
    else if (randNum <= 65)
    {
        return MI_GANG_DRINK;
    }

    return -1;
}

void CPedGroupMembership::SetLeader(CPed *pLeader)
{
    if (IsFollower(pLeader))
    {
        RemoveMember(pLeader);
    }

    if (m_pMembers[LEADER])
    {
        RemoveMember(LEADER);
    }

    AddMember(pLeader, LEADER);

    // random gangs' unarmed members hang around smoking or drinking
    if (m_pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
    {
        CWeapon *currWeapon = pLeader->GetWeapon();
        if (currWeapon->GetWeaponType() == WEAPONTYPE_UNARMED)
        {
            int32 modelIndex = GetObjectForPedToHold();
            if (modelIndex != -1)
            {
                pLeader->GiveObjectToPedToHold(modelIndex, true);
            }
        }
    }
}

void CPedGroupMembership::AddFollower(CPed *pFollower)
{
    pFollower->m_nPedFlags.bHasGroupDriveTask = false;

    // the player's followers don't drown (RemoveMember gives it back)
    if (GetLeader() && GetLeader()->GetPlayerData())
    {
        pFollower->m_nPedFlags.bDrownsInWater = false;
    }

    if (!IsMember(pFollower))
    {
        int iSlot = -1;
        int i;
        for (i = 0; i < LEADER; i++)
        {
            if (m_pMembers[i] == NULL)
            {
                iSlot = i;
                break;
            }
        }

        if (iSlot != -1)
        {
            AddMember(pFollower, iSlot);
            if (m_pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
            {
                CWeapon *currWeapon = pFollower->GetWeapon();
                if (currWeapon->GetWeaponType() == WEAPONTYPE_UNARMED)
                {
                    int32 modelIndex = GetObjectForPedToHold();
                    if (modelIndex != -1)
                    {
                        pFollower->GiveObjectToPedToHold(modelIndex, true);
                    }
                }
            }
        }
    }
}

void CPedGroupMembership::RemoveMember(CPed *pMember)
{
    int iSlot = -1;
    int i;
    for (i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        if (m_pMembers[i] == pMember)
        {
            iSlot = i;
            break;
        }
    }

    if (iSlot != -1)
    {
        RemoveMember(iSlot);
    }
}

CPed *CPedGroupMembership::GetLeader() const
{
    return m_pMembers[LEADER];
}

CPed *CPedGroupMembership::GetMember(const int i) const
{
    return m_pMembers[i];
}

bool CPedGroupMembership::IsLeader(const CPed *pLeader) const
{
    return pLeader && m_pMembers[LEADER] == pLeader;
}

bool CPedGroupMembership::IsFollower(const CPed *pFollower) const
{
    if (pFollower == NULL)
        return false;

    bool b;
    int i;
    for (i = 0; i < LEADER; i++)
    {
        if (m_pMembers[i] == pFollower)
            return true;
    }
    return false;
}

bool CPedGroupMembership::IsMember(const CPed *pMember) const
{
    return IsFollower(pMember) || IsLeader(pMember);
}

int CPedGroupMembership::CountMembers() const
{
    int iCountResult = 0;
    for (int i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        if (m_pMembers[i])
            iCountResult++;
    }
    return iCountResult;
}

int CPedGroupMembership::CountMembersExcludingLeader() const
{
    int iCountResult = 0;
    for (int i = 0; i < LEADER; i++)
    {
        if (m_pMembers[i])
            iCountResult++;
    }
    return iCountResult;
}

void CPedGroupMembership::Process()
{
    // dead members leave the group, except a dead player leader
    int i;
    for (i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        if (m_pMembers[i] && !m_pMembers[i]->IsAlive())
        {
            if (i != LEADER || !m_pMembers[i]->IsPlayer())
            {
                RemoveMember(i);
            }
        }
    }

    if (GetLeader() == NULL)
    {
        AppointNewLeader();
    }

    // followers that strayed too far from the leader (in the same area) leave the group
    if (GetLeader())
    {
        for (i = 0; i < LEADER; i++)
        {
            CPed *pFollower = m_pMembers[i];
            if (pFollower && !pFollower->m_nPedFlags.bNeverLeavesGroup)
            {
                CVector vDiff;
                vDiff.FromSubtract(pFollower->GetPosition(), GetLeader()->GetPosition());
                const float f2 = vDiff.MagnitudeSqr();
                if (f2 > m_fMaxSeparation * m_fMaxSeparation && pFollower->GetAreaCode() == GetLeader()->GetAreaCode())
                {
                    RemoveMember(i);
                }
            }
        }
    }
}

void CPedGroupMembership::AppointNewLeader()
{
    if (m_pMembers[LEADER] == NULL)
    {
        // the first follower becomes the leader
        int i;
        int iSlot = -1;
        for (i = 0; i < LEADER; i++)
        {
            if (m_pMembers[i])
            {
                iSlot = i;
                break;
            }
        }

        if (iSlot != -1)
        {
            CPed *pNewLeader = m_pMembers[iSlot];
            RemoveMember(iSlot);
            AddMember(pNewLeader, LEADER);
        }
    }
}

void CPedGroupMembership::RemoveMember(const int iSlot)
{
    TIDYREF(m_pMembers[iSlot], (CEntity **)&m_pMembers[iSlot]);

    if (!m_pMembers[iSlot]->IsPlayer())
    {
        if (m_pMembers[iSlot]->m_nPedFlags.bClearRadarBlipOnDeath)
        {
            CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(m_pMembers[iSlot]));
            m_pMembers[iSlot]->m_nPedFlags.bClearRadarBlipOnDeath = false;
        }
        m_pMembers[iSlot]->GetPedIntelligence()->RestorePedDecisionMakerType();

        if (GetLeader() && GetLeader()->GetPlayerData())
        {
            m_pMembers[iSlot]->m_nPedFlags.bDrownsInWater = true;
        }
    }
    m_pMembers[iSlot] = NULL;
}

void CPedGroupMembership::AddMember(CPed *pPed, const int iSlot)
{
    m_pMembers[iSlot] = pPed;
    REGREF(pPed, (CEntity **)&m_pMembers[iSlot]);

    // Looks through the player group's followers and does nothing with the result (probably an assert): the PC
    // executable keeps the loop (gta_sa.exe 1.0, 0x5f6afb), clang removes it here and leaves only the reference that
    // puts ms_groups first in .bss (#1268).
    if (this != CPedGroups::ms_groups[0].GetGroupMembership())
        CPedGroups::ms_groups[0].GetGroupMembership()->IsFollower(pPed);

    if (!m_pMembers[iSlot]->IsPlayer())
    {
        m_pMembers[iSlot]->GetPedIntelligence()->SetPedDecisionMakerType(
            CDecisionMakerTypes::DECISION_MAKER_PED_GROUPMEMBER);
    }
}

void CPedGroupDefaultTaskAllocatorFollowAnyMeans::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();
    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed)
        {
            if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed == pPed)
            {
                const CVector2D &vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
                pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask = new CTaskComplexFollowLeaderAnyMeans(
                    pPedGroup, membership.GetLeader(), CVector(vOffset.x, vOffset.y, 0.0f));
            }
        }
    }

    if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed)
    {
        if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed)
            pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask = new CTaskComplexWanderGang(
                PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8), 5000, true, CTaskComplexWander::ms_fTargetRadius);
    }
}

void CPedGroupDefaultTaskAllocatorFollowLimited::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();
    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed)
        {
            if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed == pPed)
            {
                const CVector2D &vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
                pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask = new CTaskComplexFollowLeaderInFormation(
                    pPedGroup, membership.GetLeader(), CVector(vOffset.x, vOffset.y, 0.0f), 10.0f);
            }
        }
    }

    if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed)
    {
        if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed)
            pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask = new CTaskComplexWanderGang(
                PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8), 5000, true, CTaskComplexWander::ms_fTargetRadius);
    }
}

void CPedGroupDefaultTaskAllocatorStandStill::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();
    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed &&
            (pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed == pPed || pPed == NULL))
        {
            pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask = new CTaskComplexBeStill;
        }
    }

    if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed &&
        (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed || pPed == NULL))
    {
        pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask = new CTaskComplexBeStill;
    }
}

void CPedGroupDefaultTaskAllocatorChat::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();

    int pedSlots[CPedGroupMembership::MAX_NUM_MEMBERS];
    int iNoOfPeds = 0;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (membership.GetMember(i))
        {
            pedSlots[iNoOfPeds] = i;
            iNoOfPeds++;
        }
    }

    // each member walks back to where it stands now and faces its current heading, then the members take turns:
    // one chats while the others stand still, for as many turns as there are members (the sequence repeats)
    CTaskComplexSequence tasks[CPedGroupMembership::MAX_NUM_MEMBERS];

    for (i = 0; i < iNoOfPeds; i++)
    {
        const int iSlot = pedSlots[i];
        const CPed *pMember = membership.GetMember(iSlot);
        tasks[iSlot].AddTask(new CTaskComplexGoToPointAndStandStill(
            PEDMOVE_WALK, pMember->GetPosition(), CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
            CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
        tasks[iSlot].AddTask(new CTaskSimpleAchieveHeading(pMember->GetCurrentHeading(),
                                                           CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
        tasks[iSlot].SetRepeatMode(CTaskComplexSequence::REPEAT_FOREVER);
    }

    for (i = 0; i < iNoOfPeds; i++)
    {
        const int iTalker = CGeneral::GetRandomNumberInRange(0, iNoOfPeds);
        const int iTime = CGeneral::GetRandomNumberInRange(3000, 6000);
        int j;
        for (j = 0; j < iNoOfPeds; j++)
        {
            const int iSlot = pedSlots[j];
            if (j == iTalker)
            {
                tasks[iSlot].AddTask(new CTaskSimpleChat(iTime));
            }
            else
            {
                tasks[iSlot].AddTask(new CTaskSimpleStandStill(iTime, false, false, 8.0f));
            }
        }
    }

    for (i = 0; i < iNoOfPeds; i++)
    {
        const int iSlot = pedSlots[i];
        if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[iSlot].m_pPed == pPed)
        {
            pGroupIntelligence->m_defaultPedTaskPairs[iSlot].m_pTask = tasks[iSlot].Clone();
        }
    }
}

void CPedGroupDefaultTaskAllocatorRandom::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed)
        {
            if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed == pPed)
            {
                const CVector2D &vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
                pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask = new CTaskComplexGangFollower(
                    pPedGroup, membership.GetLeader(), i, CVector(vOffset.x, vOffset.y, 0.0f), 10.0f);

                CTaskComplexGangFollower *pFollowTask =
                    (CTaskComplexGangFollower *)pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask;
                if (pPedGroup->m_followLeader)
                {
                    pFollowTask->SetFollowLeader(true);
                }
                else
                {
                    pFollowTask->SetFollowLeader(false);
                }
            }
        }
    }

    if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed)
    {
        if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed)
            pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask =
                new CTaskComplexGangLeader(pPedGroup);
    }
}

void CPedGroupDefaultTaskAllocatorSitInLeaderCar::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();

    CPed *pLeader = membership.GetLeader();
    if (pLeader)
    {
        CVehicle *pVehicle = pLeader->m_pMyVehicle;
        if (pVehicle)
        {
            CTaskComplexSequence *pLeaderTask = new CTaskComplexSequence;
            pLeaderTask->AddTask(new CTaskComplexEnterCarAsDriver(pVehicle));
            pLeaderTask->AddTask(new CTaskSimpleCarDrive(pVehicle, NULL, false));
            if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed &&
                (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed))
            {
                pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask = pLeaderTask;
            }
            else
            {
                delete pLeaderTask;
            }

            const int iNoOfSeats = pVehicle->m_nMaxPassengers;
            int iSeat = 0;
            int iMember;
            for (iMember = 0; iMember < CPedGroupMembership::LEADER; iMember++)
            {
                CPed *pFollower = membership.GetMember(iMember);
                if (iSeat < iNoOfSeats && pFollower)
                {
                    const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
                    CTaskComplexSequence *pFollowerTask = new CTaskComplexSequence;
                    pFollowerTask->AddTask(new CTaskComplexEnterCarAsPassenger(pVehicle, iTargetDoor, false));
                    pFollowerTask->AddTask(new CTaskSimpleCarDrive(pVehicle, NULL, false));
                    if (pGroupIntelligence->m_defaultPedTaskPairs[iMember].m_pPed &&
                        (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[iMember].m_pPed == pPed))
                    {
                        pGroupIntelligence->m_defaultPedTaskPairs[iMember].m_pTask = pFollowerTask;
                    }
                    else
                    {
                        delete pFollowerTask;
                    }
                    iSeat++;
                }
            }
        }
    }
}

CPedGroupDefaultTaskAllocatorFollowAnyMeans CPedGroupDefaultTaskAllocators::ms_followAnyMeansAllocator;
CPedGroupDefaultTaskAllocatorFollowLimited CPedGroupDefaultTaskAllocators::ms_followLimitedAllocator;
CPedGroupDefaultTaskAllocatorStandStill CPedGroupDefaultTaskAllocators::ms_standStillAllocator;
CPedGroupDefaultTaskAllocatorChat CPedGroupDefaultTaskAllocators::ms_chatAllocator;
CPedGroupDefaultTaskAllocatorRandom CPedGroupDefaultTaskAllocators::ms_randomAllocator;
CPedGroupDefaultTaskAllocatorSitInLeaderCar CPedGroupDefaultTaskAllocators::ms_sitInLeaderCarAllocator;

const CPedGroupDefaultTaskAllocator *CPedGroupDefaultTaskAllocators::Get(const int iType)
{
    const CPedGroupDefaultTaskAllocator *p = NULL;
    switch (iType)
    {
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_ANY_MEANS:
        p = &ms_followAnyMeansAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_LIMITED:
        p = &ms_followLimitedAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_STAND_STILL:
        p = &ms_standStillAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_CHAT:
        p = &ms_chatAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_SIT_IN_LEADER_CAR:
        p = &ms_sitInLeaderCarAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM:
        p = &ms_randomAllocator;
        break;
    }
    return p;
}

CPedGroupIntelligence::CPedGroupIntelligence()
    : m_iDecisionMaker(CDecisionMakerTypes::DEFAULT_DECISION_MAKER),
      m_iSequenceTaskID(-1)
{
    for (int i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        m_pedTaskPairs[i].m_pPed = NULL;
        m_pedTaskPairs[i].m_pTask = NULL;

        m_secondaryPedTaskPairs[i].m_pPed = NULL;
        m_secondaryPedTaskPairs[i].m_pTask = NULL;

        m_scriptCommandPedTaskPairs[i].m_pPed = NULL;
        m_scriptCommandPedTaskPairs[i].m_pTask = NULL;

        m_defaultPedTaskPairs[i].m_pPed = NULL;
        m_defaultPedTaskPairs[i].m_pTask = NULL;
    }
    m_pDefaultTaskAllocator = &CPedGroupDefaultTaskAllocators::ms_standStillAllocator;
    m_pPrimaryTaskAllocator = NULL;
    m_pEventResponseTaskAllocator = NULL;
}

CPedGroupIntelligence::~CPedGroupIntelligence()
{
    Flush();
}

void CPedGroupIntelligence::SetGroupDecisionMakerType(const int iDecisionMaker)
{
    m_iDecisionMaker = iDecisionMaker;
}

void CPedGroupIntelligence::Flush()
{
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        m_pedTaskPairs[i].Flush();
        m_secondaryPedTaskPairs[i].Flush();
        m_defaultPedTaskPairs[i].Flush();
        m_scriptCommandPedTaskPairs[i].Flush();
    }

    // both may hold the same event: delete it once
    if (m_pHighestPriorityEvent == m_pCurrentEvent)
    {
        delete m_pHighestPriorityEvent;
        m_pCurrentEvent = m_pHighestPriorityEvent = NULL;
    }
    else
    {
        delete m_pCurrentEvent;
        m_pCurrentEvent = NULL;
        delete m_pHighestPriorityEvent;
        m_pHighestPriorityEvent = NULL;
    }

    delete m_pPrimaryTaskAllocator;
    m_pPrimaryTaskAllocator = NULL;
    delete m_pEventResponseTaskAllocator;
    m_pEventResponseTaskAllocator = NULL;
    m_iDecisionMaker = CDecisionMakerTypes::DEFAULT_DECISION_MAKER;
    m_iSequenceTaskID = -1;
}

void CPedGroupIntelligence::SetDefaultTaskAllocatorType(const int iType)
{
    SetDefaultTaskAllocator(CPedGroupDefaultTaskAllocators::Get(iType));
}

void CPedGroupIntelligence::SetDefaultTaskAllocator(const CPedGroupDefaultTaskAllocator *p)
{
    m_pDefaultTaskAllocator = p;
    ComputeDefaultTasks(NULL);
}

void CPedGroupIntelligence::SetPrimaryTaskAllocator(CTaskAllocator *p)
{
    delete m_pPrimaryTaskAllocator;
    m_pPrimaryTaskAllocator = p;
}

void CPedGroupIntelligence::SetEventResponseTaskAllocator(CTaskAllocator *p)
{
    delete m_pEventResponseTaskAllocator;
    m_pEventResponseTaskAllocator = p;
}

bool CPedGroupIntelligence::AddEvent(CEvent &rEvent)
{
    if (rEvent.GetEventType() != CEventTypes::EVENT_GROUP_EVENT)
    {
        return false;
    }

    CEventGroupEvent &rEventGroupEvent = (CEventGroupEvent &)rEvent;
    if (rEventGroupEvent.AffectsPedGroup(m_pPedGroup) != true)
    {
        return false;
    }

    if (rEventGroupEvent.GetBaseEvent()->AffectsPedGroup(m_pPedGroup) != true)
    {
        return false;
    }

    CEntity *pSourceEntity = rEventGroupEvent.GetBaseEvent()->GetSourceEntity();
    if (pSourceEntity && pSourceEntity->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pSourcePed = (CPed *)pSourceEntity;
        if (m_pPedGroup->GetGroupMembership()->IsMember(pSourcePed))
        {
            return false;
        }
    }

    CEvent *pBaseEvent = rEventGroupEvent.GetBaseEvent();
    // unused: the DWARF lists it without a location (its initialiser is unconfirmed)
    CPed *pReporter = rEventGroupEvent.GetDistressedPed();
    if (pBaseEvent->HasEditableResponse() == true)
    {
        CEventEditableResponse *pEventEditableResponse = (CEventEditableResponse *)pBaseEvent;
        pEventEditableResponse->ComputeResponseTaskType(m_pPedGroup);
        if (pEventEditableResponse->WillRespond() != true)
        {
            return false;
        }
    }

    if (m_pHighestPriorityEvent == NULL ||
        rEventGroupEvent.BaseEventTakesPriorityOverBaseEvent(*m_pHighestPriorityEvent) == true)
    {
        delete m_pHighestPriorityEvent;
        m_pHighestPriorityEvent = (CEventGroupEvent *)rEvent.Clone();
        return true;
    }

    return false;
}

void CPedGroupIntelligence::SetEventResponseTask(CPed *pPed, const bool bMain, const CTask &TaskMain,
                                                 const bool bSecondary, const CTask &TaskSecondary, const int iSlot)
{
    if (bMain == true)
    {
        SetTask(pPed, TaskMain, m_pedTaskPairs, -1, false);
    }
    if (bSecondary == true)
    {
        SetTask(pPed, TaskSecondary, m_secondaryPedTaskPairs, iSlot, false);
    }
}

void CPedGroupIntelligence::SetScriptCommandTask(CPed *pPed, const CTask &Task)
{
    SetTask(pPed, Task, m_scriptCommandPedTaskPairs, -1, true);
}

void CPedGroupIntelligence::SetDefaultTask(CPed *pPed, const CTask &Task)
{
    SetTask(pPed, Task, m_defaultPedTaskPairs, -1, false);
}

void CPedGroupIntelligence::SetTask(CPed *pPed, const CTask &Task, CPedTaskPair *p, const int iSlot, const bool bForce)
{
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (p[i].m_pPed == pPed)
        {
            break;
        }
    }
    if (i == CPedGroupMembership::MAX_NUM_MEMBERS)
        return;

    if (p[i].m_pTask && (bForce || p[i].m_pTask->GetTaskType() != Task.GetTaskType()))
    {
        CTask *pTask = p[i].m_pTask;
        p[i].m_pTask = Task.Clone();
        p[i].m_iSlot = iSlot;
        delete pTask;
    }
    else if (p[i].m_pTask == NULL)
    {
        p[i].m_pTask = Task.Clone();
        p[i].m_iSlot = iSlot;
    }
}

void CPedGroupIntelligence::SetTask(Int32 Index, const CTask &Task, CPedTaskPair *p, const int iSlot, const bool bForce)
{
    if (p[Index].m_pTask && (bForce || p[Index].m_pTask->GetTaskType() != Task.GetTaskType()))
    {
        CTask *pTask = p[Index].m_pTask;
        p[Index].m_pTask = Task.Clone();
        p[Index].m_iSlot = iSlot;
        delete pTask;
    }
    else if (p[Index].m_pTask == NULL)
    {
        p[Index].m_pTask = Task.Clone();
        p[Index].m_iSlot = iSlot;
    }
}

const CTask *CPedGroupIntelligence::GetTaskMain(CPed *pPed) const
{
    // a script command's task overrides an event response's, which overrides the default task
    CTask *pTask = GetTask(pPed, m_scriptCommandPedTaskPairs);
    if (pTask == NULL)
    {
        pTask = GetTask(pPed, m_pedTaskPairs);
        if (pTask == NULL)
        {
            pTask = GetTask(pPed, m_defaultPedTaskPairs);
        }
    }
    return pTask;
}

const CTask *CPedGroupIntelligence::GetTaskSecondary(CPed *pPed) const
{
    CTask *pTask = GetTask(pPed, m_secondaryPedTaskPairs);
    return pTask;
}

int CPedGroupIntelligence::GetTaskSecondarySlot(CPed *pPed) const
{
    const int iSlot = GetTaskSlot(pPed, m_secondaryPedTaskPairs);
    return iSlot;
}

const CTask *CPedGroupIntelligence::GetTaskScriptCommand(CPed *pPed) const
{
    CTask *pTask = GetTask(pPed, m_scriptCommandPedTaskPairs);
    return pTask;
}

const CTask *CPedGroupIntelligence::GetTaskDefault(CPed *pPed) const
{
    CTask *pTask = GetTask(pPed, m_defaultPedTaskPairs);
    return pTask;
}

CTask *CPedGroupIntelligence::GetTask(CPed *pPed, const CPedTaskPair *p) const
{
    CTask *pTask = NULL;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (p[i].m_pPed == pPed)
        {
            pTask = p[i].m_pTask;
            break;
        }
    }
    return pTask;
}

int CPedGroupIntelligence::GetTaskSlot(CPed *pPed, const CPedTaskPair *p) const
{
    int iSlot = -1;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (p[i].m_pPed == pPed)
        {
            iSlot = p[i].m_iSlot;
            break;
        }
    }
    return iSlot;
}

bool CPedGroupIntelligence::ReportFinishedTask(const CPed *pPed, const CTask &finishedTask)
{
    bool b = ReportFinishedTask(pPed, finishedTask, m_scriptCommandPedTaskPairs);
    if (!b)
    {
        b = ReportFinishedTask(pPed, finishedTask, m_pedTaskPairs);
    }
    if (!b)
    {
        ReportFinishedTask(pPed, finishedTask, m_secondaryPedTaskPairs);
        ReportFinishedTask(pPed, finishedTask, m_defaultPedTaskPairs);
    }
    return b;
}

bool CPedGroupIntelligence::ReportFinishedTask(const CPed *pPed, const CTask &finishedTask, CPedTaskPair *pPedTaskPairs)
{
    bool bFoundTask = false;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (pPedTaskPairs[i].m_pPed == pPed && pPedTaskPairs[i].m_pTask &&
            finishedTask.GetTaskType() == pPedTaskPairs[i].m_pTask->GetTaskType())
        {
            delete pPedTaskPairs[i].m_pTask;
            pPedTaskPairs[i].m_pTask = NULL;
            bFoundTask = true;
            break;
        }
    }
    return bFoundTask;
}

void CPedGroupIntelligence::ReportAllTasksFinished()
{
    ReportAllTasksFinished(m_pedTaskPairs);
    ReportAllTasksFinished(m_scriptCommandPedTaskPairs);
    ReportAllTasksFinished(m_secondaryPedTaskPairs);
}

void CPedGroupIntelligence::ReportAllBarScriptTasksFinished()
{
    ReportAllTasksFinished(m_pedTaskPairs);
    ReportAllTasksFinished(m_secondaryPedTaskPairs);
}

void CPedGroupIntelligence::ReportAllTasksFinished(CPedTaskPair *pPedTaskPairs)
{
    for (Int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (pPedTaskPairs[i].m_pTask)
        {
            delete pPedTaskPairs[i].m_pTask;
            pPedTaskPairs[i].m_pTask = NULL;
        }
    }
}

bool CPedGroupIntelligence::IsGroupResponding() const
{
    bool bResult = false;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (m_pedTaskPairs[i].m_pPed && m_pedTaskPairs[i].m_pTask)
        {
            bResult = true;
            break;
        }
        if (m_secondaryPedTaskPairs[i].m_pPed && m_secondaryPedTaskPairs[i].m_pTask)
        {
            bResult = true;
            break;
        }
    }
    return bResult;
}

bool CPedGroupIntelligence::IsCurrentEventValid() const
{
    if (m_pCurrentEvent &&
        m_pCurrentEvent->GetBaseEvent()->GetEventType() == CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP)
    {
        CEventPlayerCommandToGroupAttack *p = (CEventPlayerCommandToGroupAttack *)m_pCurrentEvent->GetBaseEvent();
        if (p->GetSourceEntity() && p->GetSourceEntity()->GetIsTypePed())
        {
            CPed *pTarget = (CPed *)p->GetSourceEntity();
            if (m_pPedGroup->GetGroupMembership()->IsMember(pTarget))
            {
                return false;
            }
        }
    }
    return true;
}

void CPedGroupIntelligence::ComputeScriptCommandTasks()
{
    const CPedGroupMembership &membership = *m_pPedGroup->GetGroupMembership();

    CPedTaskPair scriptCommandPedTaskPairs[CPedGroupMembership::MAX_NUM_MEMBERS];
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        scriptCommandPedTaskPairs[i].m_pPed = m_scriptCommandPedTaskPairs[i].m_pPed;
        scriptCommandPedTaskPairs[i].m_pTask = m_scriptCommandPedTaskPairs[i].m_pTask;

        if (membership.GetMember(i) != scriptCommandPedTaskPairs[i].m_pPed)
        {
            scriptCommandPedTaskPairs[i].m_pPed = membership.GetMember(i);

            scriptCommandPedTaskPairs[i].m_pTask = GetTask(membership.GetMember(i), m_scriptCommandPedTaskPairs);
        }
    }

    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (m_scriptCommandPedTaskPairs[i].m_pTask)
        {
            if (GetTask(m_scriptCommandPedTaskPairs[i].m_pPed, scriptCommandPedTaskPairs) == NULL)
            {
                delete m_scriptCommandPedTaskPairs[i].m_pTask;
                m_scriptCommandPedTaskPairs[i].m_pTask = NULL;
                m_scriptCommandPedTaskPairs[i].m_pPed = NULL;
            }
        }
    }

    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        m_scriptCommandPedTaskPairs[i].m_pPed = scriptCommandPedTaskPairs[i].m_pPed;
        m_scriptCommandPedTaskPairs[i].m_pTask = scriptCommandPedTaskPairs[i].m_pTask;
    }
}

void CPedGroupIntelligence::ProcessIgnorePlayerGroup()
{
    if (FindPlayerWanted(-1)->m_EverybodyBackOff)
    {
        const CPedGroupMembership &membership = *m_pPedGroup->GetGroupMembership();

        bool bInvolvesPlayer = false;

        if (m_pCurrentEvent && m_pCurrentEvent->GetBaseEvent()->GetEventType() == CEventTypes::EVENT_LEADER_ENTRY_EXIT)
        {
            return;
        }
        if (m_pCurrentEvent &&
            m_pCurrentEvent->GetBaseEvent()->GetEventType() == CEventTypes::EVENT_LEADER_ENTERED_CAR_AS_DRIVER)
        {
            return;
        }

        if (FindPlayerPed(-1) == membership.GetLeader())
        {
            bInvolvesPlayer = true;
        }
        else if (m_pCurrentEvent)
        {
            CEntity *pSource = m_pCurrentEvent->GetBaseEvent()->GetSourceEntity();
            if (pSource && pSource->GetIsTypePed())
            {
                CPed *pSourcePed = (CPed *)pSource;
                CPedGroup *pSourcePedGroup = CPedGroups::GetPedsGroup(pSourcePed);
                if (pSourcePedGroup && pSourcePedGroup->GetGroupMembership()->GetLeader() == FindPlayerPed(-1))
                {
                    bInvolvesPlayer = true;
                }
            }
        }

        if (bInvolvesPlayer && m_pCurrentEvent)
        {
            delete m_pCurrentEvent;
            m_pCurrentEvent = NULL;
            delete m_pEventResponseTaskAllocator;
            m_pEventResponseTaskAllocator = NULL;
            FlushTasks(m_pedTaskPairs, NULL);
            FlushTasks(m_secondaryPedTaskPairs, NULL);
        }
    }
}

void CPedGroupIntelligence::Process()
{
    ProcessIgnorePlayerGroup();

    const CPedGroupMembership &membership = *m_pPedGroup->GetGroupMembership();

    if (m_pCurrentEvent && m_pPrimaryTaskAllocator == NULL && (!IsGroupResponding() || !IsCurrentEventValid()))
    {
        delete m_pCurrentEvent;
        m_pCurrentEvent = NULL;
        delete m_pEventResponseTaskAllocator;
        m_pEventResponseTaskAllocator = NULL;
    }

    // the membership changed: reallocate the tasks
    bool bResync = false;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (membership.GetMember(i) != m_pedTaskPairs[i].m_pPed)
        {
            m_pedTaskPairs[i].m_pPed = membership.GetMember(i);
            m_secondaryPedTaskPairs[i].m_pPed = membership.GetMember(i);
            m_defaultPedTaskPairs[i].m_pPed = membership.GetMember(i);
            bResync = true;
        }
    }

    if (bResync)
    {
        if (m_pPrimaryTaskAllocator)
        {
            m_pPrimaryTaskAllocator->AllocateTasks(this);
        }
        else
        {
            ComputeDefaultTasks(NULL);
            ComputeScriptCommandTasks();
            if (m_pCurrentEvent)
            {
                if (m_pEventResponseTaskAllocator)
                {
                    FlushTasks(m_pedTaskPairs, NULL);
                    m_pEventResponseTaskAllocator->AllocateTasks(this);
                }
                else
                {
                    m_pEventResponseTaskAllocator = ComputeEventResponseTasks();
                }
            }
        }
    }

    CEvent *pNewEvent = NULL;
    if (m_pHighestPriorityEvent)
    {
        if (m_pCurrentEvent == NULL ||
            ((m_pHighestPriorityEvent->GetBaseEvent()->GetEventType() !=
                  m_pCurrentEvent->GetBaseEvent()->GetEventType() ||
              m_pHighestPriorityEvent->GetBaseEvent()->CanBeInterruptedBySameEvent() == true) &&
             m_pHighestPriorityEvent->BaseEventTakesPriorityOverBaseEvent(*m_pCurrentEvent) == true))
        {
            delete m_pCurrentEvent;
            m_pCurrentEvent = m_pHighestPriorityEvent;
            m_pHighestPriorityEvent = NULL;
            delete m_pEventResponseTaskAllocator;
            m_pEventResponseTaskAllocator = NULL;
            m_pEventResponseTaskAllocator = ComputeEventResponseTasks();
        }
        else if (m_pHighestPriorityEvent->GetBaseEvent()->GetEventType() ==
                     m_pCurrentEvent->GetBaseEvent()->GetEventType() &&
                 m_pHighestPriorityEvent->GetBaseEvent()->CanBeInterruptedBySameEvent() == true)
        {
            pNewEvent = m_pHighestPriorityEvent->Clone();
        }
    }

    if (m_pPrimaryTaskAllocator && m_pPrimaryTaskAllocator->ProcessGroup(this) == NULL)
    {
        delete m_pPrimaryTaskAllocator;
        m_pPrimaryTaskAllocator = NULL;
    }

    if (m_pHighestPriorityEvent && m_pCurrentEvent != m_pHighestPriorityEvent)
    {
        delete m_pHighestPriorityEvent;
        m_pHighestPriorityEvent = NULL;
    }

    if (m_pPrimaryTaskAllocator == NULL && m_pCurrentEvent && m_pEventResponseTaskAllocator)
    {
        m_pEventResponseTaskAllocator->ProcessGroup(this);
    }

    if (pNewEvent)
    {
        AddEvent(*pNewEvent);
        delete pNewEvent;
    }
}

CTaskAllocator *CPedGroupIntelligence::ComputeEventResponseTasks()
{
    FlushTasks(m_pedTaskPairs, NULL);
    FlushTasks(m_secondaryPedTaskPairs, NULL);

    return CGroupEventHandler::ComputeEventResponseTasks(*m_pCurrentEvent, m_pPedGroup);
}

void CPedGroupIntelligence::ComputeDefaultTasks(CPed *pPed)
{
    FlushTasks(m_defaultPedTaskPairs, pPed);
    if (m_pDefaultTaskAllocator)
    {
        m_pDefaultTaskAllocator->AllocateDefaultTasks(m_pPedGroup, pPed);
    }
}

void CPedGroupIntelligence::FlushTasks(CPedTaskPair *a, CPed *pPed)
{
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (pPed == NULL || a[i].m_pPed == pPed)
        {
            if (a[i].m_pTask)
            {
                delete a[i].m_pTask;
            }
            a[i].m_pTask = NULL;
        }
    }
}

CTaskAllocator *CGroupEventHandler::ComputeEventResponseTasks(const CEventGroupEvent &rEventGroupEvent,
                                                              CPedGroup *pPedGroup)
{
    CTaskAllocator *pAllocator = NULL;
    const CEvent &rEvent = *rEventGroupEvent.GetBaseEvent();
    CPed *pOriginatorPed = rEventGroupEvent.GetDistressedPed();
    switch (rEvent.GetEventType())
    {
    case CEventTypes::EVENT_LEADER_ENTERED_CAR_AS_DRIVER:
        ComputeResponseLeaderEnteredCar(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_LEADER_EXITED_CAR_AS_DRIVER:
        ComputeResponseLeaderExitedCar(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_LEADER_QUIT_ENTERING_CAR_AS_DRIVER:
        ComputeResponsLeaderQuitEnteringCar(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_LEADER_ENTRY_EXIT:
        ComputeResponseLeaderEnterExit(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_ACQUAINTANCE_PED_HATE:
    case CEventTypes::EVENT_ACQUAINTANCE_PED_DISLIKE:
        pAllocator = ComputeResponsePedThreat(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_ACQUAINTANCE_PED_LIKE:
    case CEventTypes::EVENT_ACQUAINTANCE_PED_RESPECT:
        ComputeResponsePedFriend(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_SEEN_COP:
        pAllocator = ComputeResponseSeenCop(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_DAMAGE:
        pAllocator = ComputeResponseDamage(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_SEXY_PED:
        ComputeResponseSexyPed(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_GUN_AIMED_AT:
        pAllocator = ComputeResponseGunAimedAt(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_SHOT_FIRED:
        pAllocator = ComputeResponseShotFired(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_DRAGGED_OUT_CAR:
        pAllocator = ComputeResponseDraggedOutCar(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON:
    case CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION:
        pAllocator = ComputeResponseVehicleDamage(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_NEW_GANG_MEMBER:
        ComputeResponseNewGangMember(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP:
    case CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP_GATHER:
        pAllocator = ComputeResponsePlayerCommand(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_DANGER:
        ComputeResponseDanger(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_LEAN_ON_CAR:
        ComputeLeanOnVehicleResponse(rEvent, pPedGroup, pOriginatorPed);
        break;
    default:
        break;
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseLeaderEnteredCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                    CPed *pOriginatorPed)
{
    const CEventLeaderEnteredCarAsDriver &rEventLeaderEnteredCar = (const CEventLeaderEnteredCarAsDriver &)rEvent;

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const int iGroupTaskType = rEventLeaderEnteredCar.GetResponseTaskType();
    const int iSequenceTaskID = pIntelligence->GetGroupSequenceTaskID();

    const int iNoOfMembers = membership.CountMembersExcludingLeader();
    CPed *pLeader = membership.GetLeader();
    if (pLeader == NULL)
    {
        return NULL;
    }

    CVehicle *pVehicle = rEventLeaderEnteredCar.GetVehicle();
    if (pVehicle == NULL)
    {
        return NULL;
    }

    const int iNoOfSeats = pVehicle->m_nMaxPassengers;

    // the followers in seat order: mission peds first
    CPed *orderedMembership[CPedGroupMembership::LEADER];
    int i;
    int iNumPeds = 0;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        orderedMembership[i] = NULL;
    }
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower && pFollower->GetCharCreatedBy() == MISSION_CHAR)
        {
            orderedMembership[iNumPeds] = pFollower;
            iNumPeds++;
        }
    }
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower && pFollower->GetCharCreatedBy() != MISSION_CHAR)
        {
            orderedMembership[iNumPeds] = pFollower;
            iNumPeds++;
        }
    }

    int iSeat = 0;
    int iMember = 0;
    // a second GetLeader(), not pLeader: GVN removes the load only after LoopSimplify, and the block it keeps
    // before the while loop places the split outer header where the original's latch compares `cmp #6; blt`
    CPed *pLastFollower = membership.GetLeader();
    while (iMember < CPedGroupMembership::LEADER)
    {
        CPed *pFollower = orderedMembership[iMember];
        iMember++;
        if (pFollower)
        {
            if (iSeat < iNoOfSeats)
            {
                if (iGroupTaskType == CTaskTypes::TASK_GROUP_ENTER_CAR_AND_PERFORM_SEQUENCE && iSequenceTaskID >= 0 &&
                    iSequenceTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS &&
                    !CTaskSequences::ms_taskSequence[iSequenceTaskID].IsEmpty())
                {
                    // a lone follower takes the front passenger seat of a car (not of a bike or quad) unless another
                    // group member or a ped that can't be dragged out already sits there
                    bool bForceFront = false;
                    if (membership.CountMembersExcludingLeader() == 1)
                    {
                        bForceFront = pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
                                      pVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE;
                    }
                    if (bForceFront)
                    {
                        if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0] != pFollower &&
                            (membership.IsMember(pVehicle->pPassengers[0]) ||
                             pVehicle->pPassengers[0]->m_nPedFlags.bDontDragMeOutCar))
                        {
                            bForceFront = false;
                        }
                    }

                    CTaskComplexSequence taskEventResponse;
                    taskEventResponse.AddTask(
                        new CTaskComplexEnterCarAsPassengerWait(pVehicle, pLastFollower, bForceFront, 6));
                    taskEventResponse.AddTask(new CTaskComplexUseSequence(iSequenceTaskID));
                    pIntelligence->SetEventResponseTask(pFollower, true, taskEventResponse, false, CTaskSimpleNone(),
                                                        -1);
                }
                else
                {
                    bool bForceFront = false;
                    if (membership.CountMembersExcludingLeader() == 1)
                    {
                        bForceFront = pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
                                      pVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE;
                    }
                    if (bForceFront)
                    {
                        if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0] != pFollower &&
                            (membership.IsMember(pVehicle->pPassengers[0]) ||
                             pVehicle->pPassengers[0]->m_nPedFlags.bDontDragMeOutCar))
                        {
                            bForceFront = false;
                        }
                    }

                    CTaskComplexEnterCarAsPassengerWait taskEnterCar(pVehicle, pLastFollower, bForceFront, 6);
                    pIntelligence->SetEventResponseTask(pFollower, true, taskEnterCar, false, CTaskSimpleNone(), -1);

                    if (!pFollower->m_nPedFlags.bHasGroupDriveTask)
                    {
                        pFollower->m_nPedFlags.bHasGroupDriveTask = true;

                        CTaskComplexSequence taskSequence;
                        taskSequence.AddTask(new CTaskSimpleCarDrive(pVehicle, NULL, true));
                        const CTask *pTaskDefault = pIntelligence->GetTaskDefault(pFollower);
                        if (pTaskDefault)
                        {
                            taskSequence.AddTask(pTaskDefault->Clone());
                        }
                        pIntelligence->SetDefaultTask(pFollower, taskSequence);
                    }
                }
                pLastFollower = pFollower;
                iSeat++;
            }
            else
            {
                CTaskComplexLeaveAnyCar taskLeaveAnyCar(0, true, false);
                pIntelligence->SetEventResponseTask(pFollower, true, taskLeaveAnyCar, false, CTaskSimpleNone(), -1);
            }
        }
    }

    if (!pLeader->IsPlayer() && !pLeader->m_nPedFlags.bHasGroupDriveTask)
    {
        pLeader->m_nPedFlags.bHasGroupDriveTask = true;

        CTaskComplexSequence taskSequence;
        taskSequence.AddTask(new CTaskSimpleCarDrive(pVehicle, NULL, true));
        const CTask *pTaskDefault = pIntelligence->GetTaskDefault(pLeader);
        if (pTaskDefault)
        {
            taskSequence.AddTask(pTaskDefault->Clone());
        }
        pIntelligence->SetDefaultTask(pLeader, taskSequence);
    }

    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseLeaderExitedCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                   CPed *pOriginatorPed)
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower)
        {
            CVehicle *pVeh = pFollower->m_pMyVehicle;
            if (pVeh == NULL || !pFollower->m_nPedFlags.bInVehicle || pVeh != membership.GetLeader()->m_pMyVehicle)
            {
                CTaskComplexEnterCarAsPassengerWait *pEnterTask =
                    (CTaskComplexEnterCarAsPassengerWait *)pFollower->GetPedIntelligence()->FindTaskByType(
                        CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT);
                if (pEnterTask && pEnterTask->GetTargetVehicle())
                {
                    pVeh = pEnterTask->GetTargetVehicle();
                }
                else
                {
                    CTaskComplexEnterCarAsPassenger *pEnterCarTask =
                        (CTaskComplexEnterCarAsPassenger *)pFollower->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
                    if (pEnterCarTask && pEnterCarTask->GetTargetVehicle())
                    {
                        pVeh = pEnterCarTask->GetTargetVehicle();
                    }
                    else
                    {
                        pVeh = NULL;
                    }
                }
            }

            if (pVeh)
            {
                // The add keeps the compares on i32, so the chain merges without a uxtb (see IsCarSlowJackRequired, TaskCarUtils.cpp).
                if (pVeh->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_COACH ||
                    pVeh->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_BUS)
                {
                    if (pVeh->m_fxSysEngFire && pVeh->m_fxSysEngFire->GetPlayStatus() == 0)
                    {
                        CTaskComplexSequence task;
                        task.AddTask(new CTaskComplexLeaveCarAsPassengerWait(pVeh));
                        task.AddTask(new CTaskComplexSmartFleeEntity(
                            pVeh, false, 15.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
                            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold));
                        pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                    }
                    else
                    {
                        CTaskComplexLeaveCarAsPassengerWait task(pVeh);
                        pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                    }
                }
                else
                {
                    if (pVeh->m_fxSysEngFire && pVeh->m_fxSysEngFire->GetPlayStatus() == 0)
                    {
                        // the range is the DWARF's (the inlined call's min and max are constants); the code
                        // adds i * 500 + 250, so the other 500 is unconfirmed: (i + 1) * 500 and i * 500 + 500
                        // compile alike
                        const int iDelay = (i + 1) * 500 + CGeneral::GetRandomNumberInRange(-250, 250);
                        CTaskComplexSequence task;
                        task.AddTask(new CTaskComplexLeaveCar(pVeh, 0, iDelay, false, false));
                        task.AddTask(new CTaskComplexSmartFleeEntity(
                            pVeh, false, 15.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
                            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold));
                        pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                    }
                    else
                    {
                        const int iDelay = (i + 1) * 500 + CGeneral::GetRandomNumberInRange(-250, 250);
                        CTaskComplexLeaveCar task(pVeh, 0, iDelay, false, false);
                        pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                    }
                }
            }
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeResponsLeaderQuitEnteringCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                        CPed *pOriginatorPed)
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower)
        {
            if (pFollower->m_nPedFlags.bInVehicle && pFollower->m_pMyVehicle)
            {
                CTaskComplexLeaveCar task(pFollower->m_pMyVehicle, 0, i * 500, true, false);
                pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
            }
            else
            {
                CVehicle *pVeh = NULL;
                CTaskComplexEnterCarAsPassengerWait *pEnterTask =
                    (CTaskComplexEnterCarAsPassengerWait *)pFollower->GetPedIntelligence()->FindTaskByType(
                        CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT);
                if (pEnterTask)
                {
                    pVeh = pEnterTask->GetTargetVehicle();
                }

                if (pVeh == NULL)
                {
                    CTaskComplexEnterCarAsPassenger *pEnterCarTask =
                        (CTaskComplexEnterCarAsPassenger *)pFollower->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
                    if (pEnterCarTask)
                    {
                        pVeh = pEnterCarTask->GetTargetVehicle();
                    }
                }

                if (pVeh)
                {
                    const int iDelay = (i + 1) * 500 + CGeneral::GetRandomNumberInRange(-250, 250);
                    CTaskComplexLeaveCar task(pVeh, 0, iDelay, false, false);
                    pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                }
            }
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseLeaderEnterExit(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                   CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    const CEventLeaderEntryExit &rEventAreaCode = (const CEventLeaderEntryExit &)rEvent;

    CPed *pLeader = membership.GetLeader();
    if (pLeader == NULL)
    {
        return pAllocator;
    }

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower && !pFollower->m_nPedFlags.bInVehicle)
        {
            CTaskSimpleWaitUntilLeaderAreaCodesMatch task(pLeader);
            if (task.ProcessPed(pFollower) == true)
            {
                pFollower->SetUsesCollision(true);
            }
            else
            {
                pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
            }
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponsePedThreat(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                             CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventAcquaintancePed &rEventPedThreat = (const CEventAcquaintancePed &)rEvent;
    const int iGroupTaskType = rEventPedThreat.GetResponseTaskType();
    CPed *pThreatPed = rEventPedThreat.GetAcquaintancePed();
    if (pThreatPed)
    {
        if (!pPedGroup->GetGroupMembership()->IsMember(pThreatPed))
        {
            switch (iGroupTaskType)
            {
            case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
                pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
                break;
            case CTaskTypes::TASK_GROUP_FLEE_THREAT:
                ComputeFleePedResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
                break;
            case CTaskTypes::TASK_GROUP_STARE_AT_PED:
                ComputeStareResponse(pPedGroup, pThreatPed, pOriginatorPed, STARE_TIME_FOREVER, 0);
                break;
            case CTaskTypes::TASK_GROUP_HASSLE_THREAT:
                ComputeHassleThreatResponse(pPedGroup, pThreatPed, pOriginatorPed, true);
                break;
            case CTaskTypes::TASK_GROUP_HASSLE_THREAT_PASSIVE:
                ComputeHassleThreatResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
                break;
            case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
                ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
                break;
            case CTaskTypes::TASK_GROUP_DRIVEBY:
                pAllocator = ComputeDrivebyResponse(pPedGroup, pThreatPed, pOriginatorPed);
                break;
            default:
                break;
            }
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponsePedFriend(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                             CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventAcquaintancePed &rEventPedFriend = (const CEventAcquaintancePed &)rEvent;
    const int iGroupTaskType = rEventPedFriend.GetResponseTaskType();
    CPed *pFriendPed = rEventPedFriend.GetAcquaintancePed();
    if (pFriendPed)
    {
        if (pPedGroup != &CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup] &&
            !CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(
                pFriendPed))
        {
            if (pFriendPed != pPedGroup->m_lastPedRespondedTo)
            {
                if (!pPedGroup->GetGroupMembership()->IsMember(pFriendPed))
                {
                    switch (iGroupTaskType)
                    {
                    case CTaskTypes::TASK_GROUP_PARTNER_DEAL:
                        ComputeDoDealResponse(pPedGroup, pFriendPed, pOriginatorPed);
                        break;
                    case CTaskTypes::TASK_GROUP_PARTNER_GREET:
                        ComputeGreetResponse(pPedGroup, pFriendPed, pOriginatorPed);
                        break;
                    default:
                        break;
                    }
                }
            }
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseSeenCop(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                           CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventSeenCop &rEventSeenCop = (const CEventSeenCop &)rEvent;
    const int iGroupTaskType = rEventSeenCop.GetResponseTaskType();
    CPed *pInflictorPed = rEventSeenCop.GetAcquaintancePed();

    switch (iGroupTaskType)
    {
    case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
        pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
        break;
    case CTaskTypes::TASK_GROUP_FLEE_THREAT:
        ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
        break;
    case CTaskTypes::TASK_GROUP_HAND_SIGNAL:
        ComputeHandSignalResponse(pPedGroup, pInflictorPed, pOriginatorPed);
        break;
    default:
        break;
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseSexyPed(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                           CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventSexyPed &rEventSexyPed = (const CEventSexyPed &)rEvent;
    const int iGroupTaskType = rEventSexyPed.GetResponseTaskType();
    CPed *pSexyPed = rEventSexyPed.GetSexyPed();
    if (pSexyPed && !pPedGroup->GetGroupMembership()->IsMember(pSexyPed))
    {
        if (pPedGroup != &CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup] &&
            !CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(
                pSexyPed))
        {
            switch (iGroupTaskType)
            {
            case CTaskTypes::TASK_GROUP_STARE_AT_PED:
            {
                int32 timeout = CGeneral::GetRandomNumberInRange(3000, 5000);
                ComputeStareResponse(pPedGroup, pSexyPed, pOriginatorPed, timeout, 1000);
                break;
            }
            case CTaskTypes::TASK_GROUP_HASSLE_SEXY_PED:
                ComputeHassleSexyPedResponse(pPedGroup, pSexyPed, pOriginatorPed);
                break;
            default:
                break;
            }
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseGunAimedAt(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                              CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    CEventGunAimedAt &rEventGunAimedAt = (CEventGunAimedAt &)rEvent;
    CEntity *pInflictor = rEventGunAimedAt.GetSourceEntity();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;

        if (pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP && pInflictorPed->IsPlayer() == true)
        {
            CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
            if (pLeader && !pLeader->GetWeapon()->IsTypeMelee())
            {
                if (!pLeader->GetPedIntelligence()->IsFriendlyWith(*pInflictorPed))
                {
                    rEventGunAimedAt.SetResponseTaskType(CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC);
                }
            }
        }

        const int iGroupTaskType = rEventGunAimedAt.GetResponseTaskType();
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseShotFired(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                             CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventGunShot &rEventGunShot = (const CEventGunShot &)rEvent;
    const int iGroupTaskType = rEventGunShot.GetResponseTaskType();
    CEntity *pInflictor = rEventGunShot.GetFiringEntity();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseDraggedOutCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventDraggedOutCar &rEventDragged = (const CEventDraggedOutCar &)rEvent;
    const int iGroupTaskType = rEventDragged.GetResponseTaskType();
    CEntity *pInflictor = rEventDragged.GetDraggingPed();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            if (pInflictorPed->IsPlayer() == true && pOriginatorPed &&
                pOriginatorPed->GetPedIntelligence()->Respects(*pInflictorPed) == true &&
                pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
            {
                ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            }
            else
            {
                pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            }
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        case CTaskTypes::TASK_GROUP_EXIT_CAR:
            ComputeResponseLeaderExitedCar(rEvent, pPedGroup, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseDamage(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                          CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    CEventDamage &rEventDamage = (CEventDamage &)rEvent;
    const int iGroupTaskType = rEventDamage.GetResponseTaskType();
    CEntity *pInflictor = rEventDamage.GetInflictor();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;

        if (pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP && pInflictorPed->IsPlayer() == true)
        {
            CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
            if (pLeader && !pLeader->GetWeapon()->IsTypeMelee())
            {
                if (!pLeader->GetPedIntelligence()->IsFriendlyWith(*pInflictorPed))
                {
                    rEventDamage.SetResponseTaskType(CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC);
                }
            }
        }

        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_KILL_PLAYER_BASIC:
            ComputeKillPlayerBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseVehicleDamage(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventVehicleDamage &rEventDamage = (const CEventVehicleDamage &)rEvent;
    const int iGroupTaskType = rEventDamage.GetResponseTaskType();
    CEntity *pInflictor = rEventDamage.GetInflictor();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_KILL_PLAYER_BASIC:
            ComputeKillPlayerBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        case CTaskTypes::TASK_GROUP_DRIVEBY:
            pAllocator = ComputeDrivebyResponse(pPedGroup, pInflictorPed, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseNewGangMember(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    CPed *pNewPed = ((const CEventNewGangMember &)rEvent).m_pPed;
    CPedGroupMembership *pMembership = pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    if (pMembership->IsMember(pNewPed))
    {
        CTaskComplexSequence taskSeq;

        taskSeq.AddTask(new CTaskComplexLeaveAnyCar(0, false, true));
        taskSeq.AddTask(new CTaskComplexGangJoinRespond(true));

        if (pMembership->GetLeader() == FindPlayerPed(0))
        {
            CTaskSimpleGoToPoint *pTask2 =
                new CTaskSimpleGoToPoint(PEDMOVE_RUN, FindPlayerPed(0)->GetPosition(), 3.0f, true, false);
            taskSeq.AddTask(pTask2);
        }

        pIntelligence->SetEventResponseTask(pNewPed, true, taskSeq, false, CTaskSimpleNone(), -1);
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeResponsePlayerCommand(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    const CEventPlayerCommandToGroup &rEventPlyrCommand = (const CEventPlayerCommandToGroup &)rEvent;
    const int iGroupTaskType = rEventPlyrCommand.GetResponseTaskType();
    CPed *pSourcePed = rEventPlyrCommand.GetSourcePed();
    const int iCommandType = rEventPlyrCommand.GetCommandType();

    CTaskAllocator *p = NULL;
    switch (iCommandType)
    {
    case CEventPlayerCommandToGroup::GROUP_COMMAND_ATTACK:
        if (pSourcePed)
        {
            int iOtherGroupID = -1;
            CPedGroup *pOtherGroup = CPedGroups::GetPedsGroup(pSourcePed);
            if (pOtherGroup)
            {
                iOtherGroupID = CPedGroups::GetGroupId(pOtherGroup);
            }
            p = new CTaskAllocatorPlayerCommandAttack(pSourcePed, iOtherGroupID, pSourcePed->GetPedType());
        }
        break;
    case CEventPlayerCommandToGroup::GROUP_COMMAND_GATHER:
        ComputeResponseGather(rEvent, pPedGroup, pOriginatorPed);
        break;
    default:
        break;
    }
    return p;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseGather(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                          CPed *pOriginatorPed)
{
    CTaskAllocator *p = NULL;

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            TTaskComplexSeekEntityStandard task(pOriginatorPed, 50000, 1000, 7.5f, 2.0f, 2.0f, true, true);
            pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
    return p;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseDanger(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                          CPed *pOriginatorPed)
{
    const CEventDanger &eventDanger = (const CEventDanger &)rEvent;
    const int iGroupTaskType = eventDanger.GetResponseTaskType();  // unused: the switch reads it again
    CEntity *pSourceEntity = eventDanger.GetSourceEntity();

    if (pSourceEntity == NULL || !pSourceEntity->GetIsTypePed())
    {
        return NULL;
    }

    CTaskAllocator *p = NULL;

    const int iTaskType = eventDanger.GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_GROUP_FLEE_THREAT:
        ComputeFleePedResponse(pPedGroup, (CPed *)pSourceEntity, pOriginatorPed, false);
        break;
    default:
        break;
    }
    return p;
}

CTaskAllocator *CGroupEventHandler::ComputeLeanOnVehicleResponse(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    CPedGroupMembership *pMembership = pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    CPed *pLeader = pMembership->GetLeader();
    if (pLeader)
    {
        CTaskGoToVehicleAndLean task(((const CEventLeanOnVehicle &)rEvent).m_pVehicle,
                                     ((const CEventLeanOnVehicle &)rEvent).m_time);
        pIntelligence->SetEventResponseTask(pLeader, true, task, false, CTaskSimpleNone(), -1);
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeKillThreatsBasicResponse(CPedGroup *pPedGroup, CPed *pThreatPed,
                                                                    CPed *pOriginatorPed, bool8 bDamageOriginator)
{
    CTaskAllocator *pAllocator = NULL;
    if (IsKillTaskAppropriate(pPedGroup, pThreatPed) == true)
    {
        if (pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
        {
            pAllocator = new CTaskAllocatorKillThreatsBasicRandomGroup(pThreatPed);
        }
        else
        {
            pAllocator = new CTaskAllocatorKillThreatsBasic(pThreatPed);
        }
    }
    else
    {
        ComputeFleePedResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeDrivebyResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed)
{
    CTaskAllocatorKillThreatsDriveby *pAllocator = new CTaskAllocatorKillThreatsDriveby(pThreatPed);
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeKillPlayerBasicResponse(CPedGroup *pPedGroup, CPed *pThreatPed,
                                                                   CPed *pOriginatorPed, bool8 bDamageOriginator)
{
    if (pThreatPed == NULL)
    {
        return NULL;
    }

    if (IsKillTaskAppropriate(pPedGroup, pThreatPed) != true)
    {
        ComputeFleePedResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            CTaskComplexKillPedOnFoot task(pThreatPed, -1, 0, 0, 0, 1);
            pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeStareResponse(CPedGroup *pPedGroup, CPed *pPedToStareAt,
                                                         CPed *pOriginatorPed, int32 timeout, int32 timeoutBias)
{
    if (pPedToStareAt == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    if (membership.GetLeader() == NULL ||
        (pPedToStareAt->GetPosition() - membership.GetLeader()->GetPosition()).MagnitudeSqr() >
            GROUP_NEAR_LEADER_DIST_SQR)
    {
        return NULL;
    }

    for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            int32 timeBias = CGeneral::GetRandomNumberInRange(-timeoutBias, timeoutBias);
            CTaskComplexStareAtPed task(pPedGroup, pPedToStareAt, timeout + timeBias);
            pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeHassleThreatResponse(CPedGroup *pPedGroup, CPed *pThreatPed,
                                                                CPed *pOriginatorPed, const bool bBeAggressive)
{
    if (pThreatPed == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    if (membership.GetLeader() == NULL ||
        (pThreatPed->GetPosition() - membership.GetLeader()->GetPosition()).MagnitudeSqr() > GROUP_THREAT_MAX_DIST_SQR)
    {
        return NULL;
    }

    if (pThreatPed->m_nPedFlags.bInVehicle && pThreatPed->m_pMyVehicle &&
        pThreatPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (!bBeAggressive)
        {
            for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
            {
                CPed *pMember = membership.GetMember(i);
                if (pMember && pThreatPed->m_pMyVehicle->GetSpareHasslePosId() != -1)
                {
                    CTaskGangHassleVehicle task(pThreatPed->m_pMyVehicle, -1, bBeAggressive, 0.25f, 0.65f);
                    pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
            }
        }
    }
    else
    {
        for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember)
            {
                if (bBeAggressive == true)
                {
                    CTaskGangHasslePed task(pThreatPed, 2, 12000, 20000);
                    pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
                else
                {
                    CTaskGangHasslePed task(pThreatPed, 1, 12000, 20000);
                    pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
            }
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeHassleSexyPedResponse(CPedGroup *pPedGroup, CPed *pSexyPed,
                                                                 CPed *pOriginatorPed)
{
    if (pSexyPed == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (CGeneral::GetRandomNumberInRange(0, 100) > 75)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember)
            {
                CTaskGangHasslePed task(pSexyPed, 0, 8000, 12000);
                pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
            }
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeFleePedResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed,
                                                           bool8 bDamageOriginator)
{
    if (pThreatPed == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    if (membership.GetLeader() == NULL ||
        (pThreatPed->GetPosition() - membership.GetLeader()->GetPosition()).MagnitudeSqr() > GROUP_NEAR_LEADER_DIST_SQR)
    {
        return NULL;
    }

    for (int i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            // the result isn't used (the DWARF gives the range: 3000, 6000)
            const int32 time = CGeneral::GetRandomNumberInRange(3000, 6000);
            CTaskComplexSmartFleeEntity task(pThreatPed, false, 60.0f, 10000,
                                             CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                             CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
            pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeDoDealResponse(CPedGroup *pPedGroup, CPed *pFriendPed, CPed *pOriginatorPed)
{
    if (pFriendPed == NULL)
    {
        return NULL;
    }

    if (pFriendPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_WANDER) == NULL)
    {
        return NULL;
    }

    if (pPedGroup->GetGroupMembership()->GetLeader() == NULL ||
        pPedGroup->GetGroupMembership()->GetLeader()->GetMoveState() != PEDMOVE_STILL)
    {
        return NULL;
    }

    if (pFriendPed->GetPedType() == PEDTYPE_PLAYER1 || pFriendPed->GetPedType() == PEDTYPE_PLAYER2)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    float smallestDistSq = 999999.0f;
    CPed *pMemberClosest = NULL;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            CVector vec = pFriendPed->GetPosition() - pMember->GetPosition();
            float distSq = vec.MagnitudeSqr();
            if (distSq < smallestDistSq)
            {
                smallestDistSq = distSq;
                pMemberClosest = pMember;
            }
        }
    }

    if (pMemberClosest == NULL)
    {
        return NULL;
    }

    if (smallestDistSq < 4.0f * 4.0f || smallestDistSq > 10.0f * 10.0f)
    {
        return NULL;
    }

    // the value is unconfirmed: it's only seen as the task's and the event's 0.0f
    float d = 0.0f;
    CTaskComplexPartnerDeal task("CompDoDealResp", pFriendPed, true, d, CVector(0.0f, 0.0f, 0.0f));
    pIntelligence->SetEventResponseTask(pMemberClosest, true, task, false, CTaskSimpleNone(), -1);

    CEventCreatePartnerTask event(CTaskComplexPartner::PT_DRUG_DEAL, pMemberClosest, false, d);
    pFriendPed->GetPedIntelligence()->AddEvent(event, false);

    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && pMember != pMemberClosest)
        {
            const int32 time = CGeneral::GetRandomNumberInRange(3000, 6000);
            g_ikChainMan.LookAt("CompDoDealResp", pMember, pMemberClosest, time, BONETAG_HEAD, NULL, true,
                                IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        }
    }

    pPedGroup->m_lastPedRespondedTo = pFriendPed;

    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeGreetResponse(CPedGroup *pPedGroup, CPed *pFriendPed, CPed *pOriginatorPed)
{
    if (pFriendPed == NULL)
    {
        return NULL;
    }

    if (pFriendPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_WANDER) == NULL)
    {
        return NULL;
    }

    if (pPedGroup->GetGroupMembership()->GetLeader() == NULL ||
        pPedGroup->GetGroupMembership()->GetLeader()->GetMoveState() != PEDMOVE_STILL)
    {
        return NULL;
    }

    if (pFriendPed->GetPedType() == PEDTYPE_PLAYER1 || pFriendPed->GetPedType() == PEDTYPE_PLAYER2)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    float smallestDistSq = 999999.0f;
    CPed *pMemberClosest = NULL;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            CVector vec = pFriendPed->GetPosition() - pMember->GetPosition();
            float distSq = vec.MagnitudeSqr();
            if (distSq < smallestDistSq)
            {
                smallestDistSq = distSq;
                pMemberClosest = pMember;
            }
        }
    }

    if (pMemberClosest == NULL)
    {
        return NULL;
    }

    if (smallestDistSq < 4.0f * 4.0f || smallestDistSq > 10.0f * 10.0f)
    {
        return NULL;
    }

    int32 greetType = CGeneral::GetRandomNumberInRange(0, 6);  // one of the six greetings, PT_GREET_A to F
    // the value is unconfirmed: it's only seen as the task's and the event's 0.0f
    float d = 0.0f;
    CTaskComplexPartnerGreet task("CompGreetResp", pFriendPed, true, d, greetType, CVector(0.0f, 0.0f, 0.0f));
    pIntelligence->SetEventResponseTask(pMemberClosest, true, task, false, CTaskSimpleNone(), -1);

    CEventCreatePartnerTask event(greetType + CTaskComplexPartner::PT_GREET_A, pMemberClosest, false, d);
    pFriendPed->GetPedIntelligence()->AddEvent(event, false);

    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && pMember != pMemberClosest)
        {
            const int32 time = CGeneral::GetRandomNumberInRange(3000, 6000);
            g_ikChainMan.LookAt("CompGreetResp", pMember, pMemberClosest, time, BONETAG_HEAD, NULL, true,
                                IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        }
    }

    pPedGroup->m_lastPedRespondedTo = pFriendPed;

    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeHandSignalResponse(CPedGroup *pPedGroup, CPed *pThreatPed,
                                                              CPed *pOriginatorPed)
{
    if (pThreatPed == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && !pMember->IsPlayer())
        {
            CTaskComplexSignalAtPed task(pThreatPed, -1, false);
            pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeWalkAlongsideResponse(CPedGroup *pPedGroup, CPed *pFriendPed,
                                                                 CPed *pOriginatorPed)
{
    if (pFriendPed == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    float smallestDistSq = 999999.0f;
    CPed *pMemberClosest = NULL;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            CVector vec = pFriendPed->GetPosition() - pMember->GetPosition();
            float distSq = vec.MagnitudeSqr();
            if (distSq < smallestDistSq)
            {
                smallestDistSq = distSq;
                pMemberClosest = pMember;
            }
        }
    }

    if (pMemberClosest == NULL)
    {
        return NULL;
    }

    CTaskComplexWalkAlongsidePed task(pFriendPed, 10.0f);
    pIntelligence->SetEventResponseTask(pMemberClosest, true, task, false, CTaskSimpleNone(), -1);

    pPedGroup->m_lastPedRespondedTo = pFriendPed;

    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeMemberResponses(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                           CPed *pOriginatorPed)
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    CEvent *pClone = rEvent.Clone();

    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && pMember->IsAlive() == true)
        {
            if (pClone->HasEditableResponse() == true)
            {
                ((CEventEditableResponse *)pClone)->SetResponseTaskType(CTaskTypes::TASK_NONE);
                ((CEventEditableResponse *)pClone)->ComputeResponseTaskType(pMember, true);
            }

            CTask *pTask = CEventHandler::ComputeEventResponseTask(*pMember, *pClone);
            if (pTask)
            {
                pIntelligence->SetEventResponseTask(pMember, true, *pTask, false, CTaskSimpleNone(), -1);
                delete pTask;
            }
        }
    }

    delete pClone;
    return NULL;
}

bool CGroupEventHandler::IsKillTaskAppropriate(CPedGroup *pPedGroup, CPed *pOtherPed)
{
    // mission groups always fight; random gangs fight melee attackers, or anyone when one of them has a gun
    if (pPedGroup->GetGroupCreatedBy() == CPedGroup::MISSION_GROUP)
    {
        return true;
    }

    const CWeapon *pWeaponOther = pOtherPed->GetWeapon();
    if (pWeaponOther->IsTypeMelee())
    {
        return true;
    }

    int i;
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && pMember->GetWeapon()->IsTypeMelee() != true)
        {
            return true;
        }
    }
    return false;
}

CPedGroup::CPedGroup()
    : m_iGroupCreatedBy(RANDOM_GROUP)
{
    m_membership.SetPedGroup(this);
    m_intelligence.SetPedGroup(this);

    m_lastPedRespondedTo = NULL;
    m_followLeader = true;
}

CPedGroup::~CPedGroup()
{
}

void CPedGroup::Process()
{
    m_membership.Process();
    m_intelligence.Process();
}

void CPedGroup::Flush()
{
    m_membership.Flush();
    m_intelligence.Flush();
    SetGroupCreatedBy(RANDOM_GROUP);
}

void CPedGroup::RemoveAllFollowers()
{
    m_membership.RemoveAllFollowers(false);
}

void CPedGroup::Teleport(const CVector &vNewPos)
{
    CPed *pLeader = m_membership.GetLeader();
    if (pLeader)
    {
        if (pLeader->IsAlive() == true)
        {
            pLeader->Teleport(vNewPos, false);
        }
    }

    if (m_intelligence.GetCurrentEvent() &&
        m_intelligence.GetCurrentEvent()->GetBaseEvent()->GetEventType() == CEventTypes::EVENT_LEADER_ENTRY_EXIT)
    {
        return;
    }

    if (pLeader && !pLeader->m_nPedFlags.bInVehicle)
    {
        for (int i = 0; i < CPedGroupMembership::LEADER; i++)
        {
            CPed *pFollower = m_membership.GetMember(i);
            if (pFollower && pFollower->m_nPedFlags.bInVehicle && pFollower->GetCharCreatedBy() != MISSION_CHAR)
            {
                if (pFollower->IsAlive() == true)
                {
                    CTaskSimpleCarSetPedOut task(
                        pFollower->m_pMyVehicle,
                        CCarEnterExit::ComputeTargetDoorToExit(*pFollower->m_pMyVehicle, *pFollower), false);
                    task.SetIsWarpingPedOutOfCar();
                    task.ProcessPed(pFollower);
                }
            }
        }
    }

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = m_membership.GetMember(i);
        if (pFollower && pFollower->IsAlive() == true)
        {
            CVector2D vOffset2D = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
            CVector vNewFollowerPos = vNewPos;
            vNewFollowerPos += CVector(vOffset2D.x, vOffset2D.y, 0.0f);
            pFollower->Teleport(vNewFollowerPos, false);
            pFollower->PositionAnyPedOutOfCollision();
            if (pFollower->GetPedIntelligence()->GetTaskEventResponse())
            {
                pFollower->GetPedIntelligence()->GetTaskEventResponse()->MakeAbortable(
                    pFollower, CTask::ABORT_PRIORITY_LEISURE, NULL);
            }
        }
    }
}

void CPedGroup::PlayerGaveCommand_Attack(CPed *pOriginatorPed, CPed *pAttackedPed)
{
    CEventPlayerCommandToGroup *pEventCommand = new CEventPlayerCommandToGroupAttack(pAttackedPed);
    CEventGroupEvent groupEvent(pOriginatorPed, pEventCommand);
    const bool b = m_intelligence.AddEvent(groupEvent);
    // the leader shouts the order, unless the target is one of the player's own gang (PEDTYPE_GANG2): a gang member
    // makes it an order to attack many, anyone else an order to attack one
    if (b)
    {
        if (pAttackedPed)
        {
            if (pAttackedPed->GetPedType() != PEDTYPE_GANG2)
            {
                if (pAttackedPed->GetPedType() >= PEDTYPE_GANG1 && pAttackedPed->GetPedType() <= PEDTYPE_GANG10)
                    pOriginatorPed->Say(CONTEXT_GLOBAL_ORDER_ATTACK_MANY, 0, 1.0f, false, false, false);
                else
                    pOriginatorPed->Say(CONTEXT_GLOBAL_ORDER_ATTACK_SINGLE, 0, 1.0f, false, false, false);
            }
        }
    }
}

void CPedGroup::PlayerGaveCommand_Gather(CPed *pOriginatorPed)
{
    CPedGroupMembership &membership = *GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = GetGroupIntelligence();
    CPed *pMember;
    CVector TargetCrs;
    CPedList TempPedList;

    TempPedList.BuildListFromGroup_NotInCar_NoLeader(&membership);
    if (pOriginatorPed->GetPedIntelligence()->IsInACarOrEnteringOne() && pOriginatorPed->m_pMyVehicle)
    {
        CFormation::GenerateGatherDestinations_AroundCar(&TempPedList, pOriginatorPed->m_pMyVehicle);
    }
    else
    {
        CFormation::GenerateGatherDestinations(&TempPedList, pOriginatorPed);
    }
    CFormation::DistributeDestinations(&TempPedList);

    for (Int32 i = 0; i < TempPedList.m_nMembers; i++)
    {
        pMember = TempPedList.m_aMembers[i];
        if (CFormation::ReturnDestinationForPed(pMember, TargetCrs) == true)
        {
            CTaskSimpleGoToPoint task(PEDMOVE_SPRINT, TargetCrs, 2.0f, true, false);
            pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
}

CPed *CPedGroup::GetClosestGroupPed(CPed *pPed, float *retDistSqr)
{
    CPed *pClosestPed = NULL;
    float closestDistSqr = 100000000.0f;
    for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pPedThis = m_membership.GetMember(i);
        if (pPedThis && pPedThis != pPed)
        {
            CVector vec = pPed->GetPosition() - pPedThis->GetPosition();
            float distSqr = vec.MagnitudeSqr();
            if (distSqr < closestDistSqr)
            {
                closestDistSqr = distSqr;
                pClosestPed = pPedThis;
            }
        }
    }
    if (retDistSqr)
    {
        *retDistSqr = closestDistSqr;
    }
    return pClosestPed;
}

bool CPedGroup::IsAnyoneUsingCar(const CVehicle &vehicle) const
{
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = m_membership.GetMember(i);
        if (pMember)
        {
            if (pMember->m_pMyVehicle && pMember->m_nPedFlags.bInVehicle && pMember->m_pMyVehicle == &vehicle)
            {
                return true;
            }

            CTaskComplexEnterCarAsDriver *pDriverTask =
                (CTaskComplexEnterCarAsDriver *)pMember->GetPedIntelligence()->FindTaskByType(
                    CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
            if (pDriverTask && pDriverTask->GetTargetVehicle() == &vehicle)
            {
                return true;
            }

            CTaskComplexEnterCarAsPassenger *pPassengerTask =
                (CTaskComplexEnterCarAsPassenger *)pMember->GetPedIntelligence()->FindTaskByType(
                    CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
            if (pPassengerTask && pPassengerTask->GetTargetVehicle() == &vehicle)
            {
                return true;
            }
        }
    }
    return false;
}

float CPedGroup::FindDistanceToFurthestMember()
{
    float GreatestDistance = 0.0f;
    CPed *pLeader = m_membership.GetLeader();
    if (pLeader)
    {
        for (Int32 M = 0; M < CPedGroupMembership::LEADER; M++)
        {
            CPed *pPed = m_membership.GetMember(M);
            if (pPed)
            {
                GreatestDistance =
                    CMaths::Max(GreatestDistance, (pPed->GetPosition() - pLeader->GetPosition()).Magnitude());
            }
        }
    }
    return GreatestDistance;
}

float CPedGroup::FindDistanceToNearestMember(CPed **ppNearestPed)
{
    float SmallestDistance = 10000000000.0f;
    CPed *pLeader = m_membership.GetLeader();
    if (pLeader)
    {
        for (Int32 M = 0; M < CPedGroupMembership::LEADER; M++)
        {
            CPed *pPed = m_membership.GetMember(M);
            if (pPed)
            {
                SmallestDistance =
                    CMaths::Min(SmallestDistance, (pPed->GetPosition() - pLeader->GetPosition()).Magnitude());
                if (ppNearestPed)
                {
                    *ppNearestPed = pPed;
                }
            }
        }
    }
    return SmallestDistance;
}

CPedGroup CPedGroups::ms_groups[MAX_NUM_GROUPS];
bool CPedGroups::ms_activeGroups[MAX_NUM_GROUPS];
UInt16 CPedGroups::ScriptReferenceIndex[MAX_NUM_GROUPS];
bool CPedGroups::ms_bIsPlayerOnAMission;
int CPedGroups::ms_iNoOfPlayerKills;

int32 CPedGroups::AddGroup()
{
    int32 iGroupID = -1;
    int32 i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (!ms_activeGroups[i])
        {
            iGroupID = i;
            ms_activeGroups[i] = true;
            ms_groups[i].Flush();
            break;
        }
    }
    return iGroupID;
}

void CPedGroups::RemoveGroup(const int iGroupID)
{
    if (ms_activeGroups[iGroupID])
    {
        ms_activeGroups[iGroupID] = false;
        ms_groups[iGroupID].Flush();
    }
}

void CPedGroups::RemoveAllFollowersFromGroup(const int iGroupID)
{
    if (ms_activeGroups[iGroupID])
    {
        ms_groups[iGroupID].RemoveAllFollowers();
    }
}

void CPedGroups::Init()
{
    int i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        RemoveGroup(i);
        ScriptReferenceIndex[i] = 1;
    }
}

void CPedGroups::Process()
{
    int i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (ms_activeGroups[i])
        {
            CPedGroup &r = ms_groups[i];
            r.Process();
            if (r.GetGroupMembership()->CountMembers() == 0)
            {
                RemoveGroup(i);
            }
        }
    }

    // the compiler threads the sentinel away; the DWARF gives its value (iDecisionMakerType's location list and the
    // inlined SetGroupDecisionMakerType's iDecisionMaker: 20, MAX_NUM_DECISION_MAKER_TYPES)
    int iDecisionMakerType = CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES;
    // random gangs turn passive while the player is on a mission, until the player has killed 8 peds in it, and go
    // back to their default decision maker after it
    if (CTheScripts::IsPlayerOnAMission() && !ms_bIsPlayerOnAMission)
    {
        ms_iNoOfPlayerKills = 0;
        iDecisionMakerType = CDecisionMakerTypes::DECISION_MAKER_GROUP_RANDOM_PASSIVE;
    }
    else if (!CTheScripts::IsPlayerOnAMission() && ms_bIsPlayerOnAMission)
    {
        ms_iNoOfPlayerKills = 0;
        iDecisionMakerType = CDecisionMakerTypes::DEFAULT_DECISION_MAKER;
    }
    else if (CTheScripts::IsPlayerOnAMission() && ms_iNoOfPlayerKills == 8)
    {
        iDecisionMakerType = CDecisionMakerTypes::DEFAULT_DECISION_MAKER;
    }
    else if (CTheScripts::IsPlayerOnAMission())
    {
        iDecisionMakerType = CDecisionMakerTypes::DECISION_MAKER_GROUP_RANDOM_PASSIVE;
    }

    if (iDecisionMakerType != CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
    {
        for (i = 0; i < MAX_NUM_GROUPS; i++)
        {
            if (ms_activeGroups[i] && ms_groups[i].GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
            {
                CPedGroup &r = ms_groups[i];
                r.GetGroupIntelligence()->SetGroupDecisionMakerType(iDecisionMakerType);
            }
        }
    }

    ms_bIsPlayerOnAMission = CTheScripts::IsPlayerOnAMission();
    if (!ms_bIsPlayerOnAMission)
    {
        ms_iNoOfPlayerKills = 0;
    }
}

void CPedGroups::RegisterKillByPlayer()
{
    if (ms_bIsPlayerOnAMission)
    {
        ms_iNoOfPlayerKills++;
    }
}

void CPedGroups::CleanUpForShutDown()
{
    UInt32 i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        ms_groups[i].Flush();
    }
}

bool CPedGroups::IsGroupLeader(CPed *pPed)
{
    int i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (ms_activeGroups[i])
        {
            CPedGroup &r = ms_groups[i];
            if (r.GetGroupMembership()->IsLeader(pPed))
            {
                return true;
            }
        }
    }
    return false;
}

CPedGroup *CPedGroups::GetPedsGroup(const CPed *pPed)
{
    for (int32 i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (ms_activeGroups[i])
        {
            const CPedGroupMembership *const pGroupMembership = ms_groups[i].GetGroupMembership();
            if (pGroupMembership->IsMember(pPed))
            {
                return &ms_groups[i];
            }
        }
    }
    return NULL;
}

int32 CPedGroups::GetGroupId(CPedGroup *pPedGroup)
{
    for (int32 i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (pPedGroup == &ms_groups[i])
        {
            return i;
        }
    }
    return -1;
}

bool CPedGroups::IsInPlayersGroup(const CPed *pPed)
{
    if (pPed->GetPlayerData())
    {
        return false;
    }
    // assumes the player's group is group 0 (the event handlers read it from the player's m_PlayerGroup)
    const CPedGroupMembership *const pGroupMembership = ms_groups[0].GetGroupMembership();
    if (pGroupMembership->IsMember(pPed))
    {
        return true;
    }
    return false;
}

bool CPedGroups::AreInSameGroup(const CPed *pPed1, const CPed *pPed2)
{
    if (pPed1 == NULL || pPed2 == NULL)
    {
        return false;
    }

    int i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (ms_activeGroups[i])
        {
            CPedGroup &r = ms_groups[i];
            if (r.GetGroupMembership()->IsMember(pPed1) && r.GetGroupMembership()->IsMember(pPed2))
            {
                return true;
            }
        }
    }
    return false;
}

const int CPedGroupPlacer::ms_minGangSize = 1;
const int CPedGroupPlacer::ms_maxGangSize = 5;

bool CPedGroupPlacer::PlaceGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vLeaderPos,
                                 const int iDefaultTaskAllocatorType) const
{
    bool b = false;
    switch (iDefaultTaskAllocatorType)
    {
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_ANY_MEANS:
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_LIMITED:
        b = PlaceFormationGroup(eGroupType, iGroupSize, vLeaderPos, iDefaultTaskAllocatorType);
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_STAND_STILL:
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_CHAT:
        b = PlaceChatGroup(eGroupType, iGroupSize, vLeaderPos, iDefaultTaskAllocatorType);
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM:
        b = PlaceRandomGroup(eGroupType, iGroupSize, vLeaderPos, iDefaultTaskAllocatorType);
        break;
    default:
        break;
    }
    return b;
}

bool CPedGroupPlacer::PlaceFormationGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vLeaderPos,
                                          const int iDefaultTaskAllocatorType) const
{
    const int iGroupID = CPedGroups::AddGroup();
    if (iGroupID == -1)
    {
        return false;
    }

    const float fRadius = 3.0f;
    if (TheCamera.IsSphereVisible(vLeaderPos, fRadius) == true)
    {
        if ((vLeaderPos - FindPlayerPed(-1)->GetPosition()).Magnitude2D() <
            CPopulation::PedCreationDistMultiplier() * PED_CREATION_MIN_RADIUS)
        {
            return false;
        }
    }

    if (CPedPlacement::IsPositionClearForPed(vLeaderPos, fRadius, -1, NULL, true, true, true) != true)
    {
        return false;
    }

    bool bFoundGround;
    const float fGroundZ =
        CWorld::FindGroundZFor3DCoord(vLeaderPos.x, vLeaderPos.y, vLeaderPos.z + 1.0f, &bFoundGround, NULL) + 1.0f;
    if (!bFoundGround)
    {
        return false;
    }

    const float z = MAX(vLeaderPos.z, fGroundZ);

    const int iLeaderOccupation = CPopulation::ChooseGangOccupation(eGroupType - PEDTYPE_GANG1);
    if (CModelInfo::GetModelInfo(iLeaderOccupation)->GetRwObject() == NULL)
    {
        return false;
    }

    CPed *pLeaderPed =
        CPopulation::AddPed(eGroupType, iLeaderOccupation, CVector(vLeaderPos.x, vLeaderPos.y, z), false);
    if (pLeaderPed == NULL)
    {
        return false;
    }

    int iNoOfSuccessfulPedSpawns = 0;
    CPed *gangMembers[CPedGroupMembership::MAX_NUM_MEMBERS];
    gangMembers[iNoOfSuccessfulPedSpawns] = pLeaderPed;
    iNoOfSuccessfulPedSpawns++;

    int i;
    for (i = 1; i < iGroupSize; i++)
    {
        const int iOccupation = CPopulation::ChooseGangOccupation(eGroupType - PEDTYPE_GANG1);
        if (CModelInfo::GetModelInfo(iOccupation)->GetRwObject() == NULL)
        {
            continue;
        }

        CPed *pNewPed = CPopulation::AddPed(eGroupType, iOccupation, CVector(vLeaderPos.x, vLeaderPos.y, z), false);
        if (pNewPed)
        {
            const CVector2D &vOffset2D = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
            pNewPed->SetPosition(pLeaderPed->GetPosition() + CVector(vOffset2D.x, vOffset2D.y, 0.0f));

            CVector vPedPos = pNewPed->GetPosition();
            bool bFoundGround;
            const float fGroundZ =
                CWorld::FindGroundZFor3DCoord(vPedPos.x, vPedPos.y, vPedPos.z + 1.0f, &bFoundGround, NULL) + 1.0f;
            const float fNewPedZ = MAX(vPedPos.z, fGroundZ);
            if (!bFoundGround)
            {
                CPopulation::RemovePed(pNewPed);
            }
            else if (CMaths::Abs(fNewPedZ - pLeaderPed->GetPosition().z) > 1.0f)
            {
                CPopulation::RemovePed(pNewPed);
            }
            else if (!CWorld::GetIsLineOfSightClear(CVector(vPedPos.x, vPedPos.y, fNewPedZ), pLeaderPed->GetPosition(),
                                                    true, false, false, false, false, false, false))
            {
                CPopulation::RemovePed(pNewPed);
            }
            else
            {
                pNewPed->SetPosition(vPedPos.x, vPedPos.y, fNewPedZ);
                gangMembers[iNoOfSuccessfulPedSpawns] = pNewPed;
                iNoOfSuccessfulPedSpawns++;
                CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewPed->GetRwObject(), 0);
            }
        }
    }

    if (iNoOfSuccessfulPedSpawns > 0)
    {
        CPedGroup &pedGroup = CPedGroups::ms_groups[iGroupID];
        pedGroup.GetGroupIntelligence()->SetDefaultTaskAllocatorType(
            CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_ANY_MEANS);
        pedGroup.GetGroupMembership()->SetLeader(gangMembers[0]);
        pedGroup.Process();
        gangMembers[0]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, true), false);
        for (i = 1; i < iNoOfSuccessfulPedSpawns; i++)
        {
            pedGroup.GetGroupMembership()->AddFollower(gangMembers[i]);
            pedGroup.Process();
            gangMembers[i]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, false), false);
        }
        return true;
    }
    return false;
}

bool CPedGroupPlacer::PlaceChatGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vCentrePos,
                                     const int iDefaultTaskAllocatorType) const
{
    if (iGroupSize < 2)
    {
        return false;
    }

    const int iGroupID = CPedGroups::AddGroup();
    if (iGroupID == -1)
    {
        return false;
    }

    const float dTheta = 2.0f * PI / iGroupSize;
    // the formula is unconfirmed: the compiler folds fPedRadius into 0.5f
    const float fPedRadius = 0.5f;
    const float fRadiusSquared = fPedRadius / (1.0f - CMaths::Cos(dTheta));
    const float fRadius = CMaths::Sqrt(fRadiusSquared);

    if (TheCamera.IsSphereVisible(vCentrePos, fRadius) == true)
    {
        if ((vCentrePos - FindPlayerPed(-1)->GetPosition()).Magnitude2D() <
            CPopulation::PedCreationDistMultiplier() * PED_CREATION_MIN_RADIUS)
        {
            return false;
        }
    }

    if (CPedPlacement::IsPositionClearForPed(vCentrePos, fRadius, -1, NULL, true, true, true) != true)
    {
        return false;
    }

    int iNoOfSuccessfulPedSpawns = 0;
    CPed *gangMembers[CPedGroupMembership::MAX_NUM_MEMBERS];
    CVector vZerothGangMemberPos;

    int ii;
    for (ii = 0; ii < iGroupSize; ii++)
    {
        const float fRandomTheta = dTheta * CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        const float fRandomRadius = fRadius * CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        const float fTheta = ii * dTheta + fRandomTheta;
        const float dx = (fRadius + fRandomRadius) * CMaths::Cos(fTheta);
        const float dy = (fRadius + fRandomRadius) * CMaths::Sin(fTheta);

        bool bFoundGround;
        const float fGroundZ = CWorld::FindGroundZFor3DCoord(vCentrePos.x + dx, vCentrePos.y + dy, vCentrePos.z + 1.0f,
                                                             &bFoundGround, NULL) +
                               1.0f;
        if (bFoundGround)
        {
            const float z = MAX(vCentrePos.z, fGroundZ);
            CVector vPedPos(vCentrePos.x + dx, vCentrePos.y + dy, z);
            if (ii == 0)
            {
                vZerothGangMemberPos = vPedPos;
            }

            const int iOccupation = CPopulation::ChooseGangOccupation(eGroupType - PEDTYPE_GANG1);
            if (CModelInfo::GetModelInfo(iOccupation)->GetRwObject() == NULL)
            {
                continue;
            }

            CEntity *pHitObjects[PLACEMENT_MAX_HIT_OBJECTS];
            int l;
            for (l = 0; l < PLACEMENT_MAX_HIT_OBJECTS; l++)
            {
                pHitObjects[l] = NULL;
            }
            CPedPlacement::IsPositionClearForPed(vPedPos, CModelInfo::GetColModel(iOccupation).GetBoundRadius(),
                                                 PLACEMENT_MAX_HIT_OBJECTS, pHitObjects, true, true, true);

            int k;
            bool bHitObject = false;
            for (k = 0; k < PLACEMENT_MAX_HIT_OBJECTS; k++)
            {
                CEntity *pHitEntity = pHitObjects[k];
                if (pHitEntity)
                {
                    bool bIsGangMember = false;
                    for (l = 0; l < iNoOfSuccessfulPedSpawns; l++)
                    {
                        if (pHitEntity == gangMembers[l])
                        {
                            bIsGangMember = true;
                            break;
                        }
                    }
                    if (!bIsGangMember)
                    {
                        bHitObject = true;
                        break;
                    }
                }
            }

            bool bCanSeeZerothGangMember = true;
            bool bIsSameHeightAsZerothGangMember = true;
            if (ii != 0)
            {
                bCanSeeZerothGangMember = CWorld::GetIsLineOfSightClear(vPedPos, vZerothGangMemberPos, true, false,
                                                                        false, false, false, false, false);
                bIsSameHeightAsZerothGangMember = CMaths::Abs(vPedPos.z - vZerothGangMemberPos.z) < 1.0f;
            }

            if (!bHitObject && bCanSeeZerothGangMember && bIsSameHeightAsZerothGangMember)
            {
                CPed *pNewPed = CPopulation::AddPed(eGroupType, iOccupation, vPedPos, false);
                if (pNewPed)
                {
                    gangMembers[iNoOfSuccessfulPedSpawns] = pNewPed;
                    iNoOfSuccessfulPedSpawns++;
                    const float fHeading =
                        CGeneral::GetRadianAngleBetweenPoints(vCentrePos.x, vCentrePos.y, vPedPos.x, vPedPos.y);
                    pNewPed->m_fCurrentHeading = fHeading;
                    pNewPed->m_fDesiredHeading = fHeading;
                    CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewPed->GetRwObject(), 0);
                }
                else
                {
                    CPopulation::RemovePed(pNewPed);
                }
            }
        }
    }

    if (iNoOfSuccessfulPedSpawns > 0)
    {
        CPedGroup &pedGroup = CPedGroups::ms_groups[iGroupID];
        pedGroup.GetGroupIntelligence()->SetDefaultTaskAllocatorType(
            CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_STAND_STILL);
        pedGroup.GetGroupMembership()->SetLeader(gangMembers[0]);
        pedGroup.Process();
        gangMembers[0]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, true), false);
        for (ii = 1; ii < iNoOfSuccessfulPedSpawns; ii++)
        {
            pedGroup.GetGroupMembership()->AddFollower(gangMembers[ii]);
            pedGroup.Process();
            gangMembers[ii]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, false), false);
        }
        return true;
    }
    return false;
}

bool CPedGroupPlacer::PlaceRandomGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vCentrePos,
                                       const int iDefaultTaskAllocatorType) const
{
    if (iGroupSize < 2)
    {
        return false;
    }

    const int iGroupID = CPedGroups::AddGroup();
    if (iGroupID == -1)
    {
        return false;
    }

    const float dTheta = 2.0f * PI / iGroupSize;
    // the formula is unconfirmed: the compiler folds fPedRadius into 0.5f
    const float fPedRadius = 0.5f;
    const float fRadiusSquared = fPedRadius / (1.0f - CMaths::Cos(dTheta));
    const float fRadius = CMaths::Sqrt(fRadiusSquared);

    if (TheCamera.IsSphereVisible(vCentrePos, fRadius) == true)
    {
        if ((vCentrePos - FindPlayerPed(-1)->GetPosition()).Magnitude2D() <
            CPopulation::PedCreationDistMultiplier() * PED_CREATION_MIN_RADIUS)
        {
            return false;
        }
    }

    if (CPedPlacement::IsPositionClearForPed(vCentrePos, fRadius, -1, NULL, true, true, true) != true)
    {
        return false;
    }

    int iNoOfSuccessfulPedSpawns = 0;
    CPed *gangMembers[CPedGroupMembership::MAX_NUM_MEMBERS];
    CVector vZerothGangMemberPos;

    int ii;
    for (ii = 0; ii < iGroupSize; ii++)
    {
        const float fRandomTheta = dTheta * CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        const float fRandomRadius = fRadius * CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        const float fTheta = ii * dTheta + fRandomTheta;
        const float dx = (fRadius + fRandomRadius) * CMaths::Cos(fTheta);
        const float dy = (fRadius + fRandomRadius) * CMaths::Sin(fTheta);

        bool bFoundGround;
        const float fGroundZ = CWorld::FindGroundZFor3DCoord(vCentrePos.x + dx, vCentrePos.y + dy, vCentrePos.z + 1.0f,
                                                             &bFoundGround, NULL) +
                               1.0f;
        if (bFoundGround)
        {
            const float z = MAX(vCentrePos.z, fGroundZ);
            CVector vPedPos(vCentrePos.x + dx, vCentrePos.y + dy, z);
            if (ii == 0)
            {
                vZerothGangMemberPos = vPedPos;
            }

            const int iOccupation = CPopulation::ChooseGangOccupation(eGroupType - PEDTYPE_GANG1);
            if (CModelInfo::GetModelInfo(iOccupation)->GetRwObject() == NULL)
            {
                continue;
            }

            CEntity *pHitObjects[PLACEMENT_MAX_HIT_OBJECTS];
            int l;
            for (l = 0; l < PLACEMENT_MAX_HIT_OBJECTS; l++)
            {
                pHitObjects[l] = NULL;
            }
            CPedPlacement::IsPositionClearForPed(vPedPos, CModelInfo::GetColModel(iOccupation).GetBoundRadius(),
                                                 PLACEMENT_MAX_HIT_OBJECTS, pHitObjects, true, true, true);

            int k;
            bool bHitObject = false;
            for (k = 0; k < PLACEMENT_MAX_HIT_OBJECTS; k++)
            {
                CEntity *pHitEntity = pHitObjects[k];
                if (pHitEntity)
                {
                    bool bIsGangMember = false;
                    for (l = 0; l < iNoOfSuccessfulPedSpawns; l++)
                    {
                        if (pHitEntity == gangMembers[l])
                        {
                            bIsGangMember = true;
                            break;
                        }
                    }
                    if (!bIsGangMember)
                    {
                        bHitObject = true;
                        break;
                    }
                }
            }

            bool bCanSeeZerothGangMember = true;
            bool bIsSameHeightAsZerothGangMember = true;
            if (ii != 0)
            {
                bCanSeeZerothGangMember = CWorld::GetIsLineOfSightClear(vPedPos, vZerothGangMemberPos, true, false,
                                                                        false, false, false, false, false);
                bIsSameHeightAsZerothGangMember = CMaths::Abs(vPedPos.z - vZerothGangMemberPos.z) < 1.0f;
            }

            if (!bHitObject && bCanSeeZerothGangMember && bIsSameHeightAsZerothGangMember)
            {
                CPed *pNewPed = CPopulation::AddPed(eGroupType, iOccupation, vPedPos, false);
                if (pNewPed)
                {
                    gangMembers[iNoOfSuccessfulPedSpawns] = pNewPed;
                    iNoOfSuccessfulPedSpawns++;
                    const float fHeading =
                        CGeneral::GetRadianAngleBetweenPoints(vCentrePos.x, vCentrePos.y, vPedPos.x, vPedPos.y);
                    pNewPed->m_fCurrentHeading = fHeading;
                    pNewPed->m_fDesiredHeading = fHeading;
                    CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewPed->GetRwObject(), 0);
                }
                else
                {
                    CPopulation::RemovePed(pNewPed);
                }
            }
        }
    }

    if (iNoOfSuccessfulPedSpawns > 0)
    {
        CPedGroup &pedGroup = CPedGroups::ms_groups[iGroupID];
        pedGroup.GetGroupIntelligence()->SetDefaultTaskAllocatorType(
            CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM);
        for (ii = 0; ii < iNoOfSuccessfulPedSpawns; ii++)
        {
            if (ii == 0)
            {
                pedGroup.GetGroupMembership()->SetLeader(gangMembers[ii]);
            }
            else
            {
                pedGroup.GetGroupMembership()->AddFollower(gangMembers[ii]);
            }
            pedGroup.Process();

            gangMembers[ii]->GetPedIntelligence()->AddTaskDefault(
                new CTaskComplexWanderGang(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8), 5000, true,
                                           CTaskComplexWander::ms_fTargetRadius),
                false);
            gangMembers[ii]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, false), false);
        }
        return true;
    }
    return false;
}
