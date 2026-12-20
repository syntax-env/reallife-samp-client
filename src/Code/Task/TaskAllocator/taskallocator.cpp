#include "taskallocator.h"
#include "formation.h"
#include "../TaskAnims.h"
#include "../TaskAttack.h"
#include "../TaskBasic.h"
#include "../TaskCar.h"
#include "../TaskTypes.h"
#include "../../Core/General.h"
#include "../../Core/player.h"
#include "../../Core/Pools.h"
#include "../../Core/Timer.h"
#include "../../Maths/Vector.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedGroup.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/Weapon.h"

void *CTaskAllocator::operator new(size_t nSize)
{
    return CPools::GetTaskAllocatorPool().New();
}

void CTaskAllocator::operator delete(void *pVoid)
{
    CPools::GetTaskAllocatorPool().Delete((CTaskAllocator *)pVoid);
}

CTaskAllocatorKillOnFoot::CTaskAllocatorKillOnFoot(CPed *pTarget, int groupTargetID)
    : m_pTarget(pTarget),
      m_GroupTargetID(groupTargetID)
{
    if (m_pTarget)
    {
        REGREF(m_pTarget, (CEntity **)&m_pTarget);
    }
}

CTaskAllocatorKillOnFoot::~CTaskAllocatorKillOnFoot()
{
    TIDYREF(m_pTarget, (CEntity **)&m_pTarget);
}

bool TaskIsFighting(Int32 TaskType)
{
    switch (TaskType)
    {
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    case CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY:
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_TIMED:
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_STAND_STILL:
    case CTaskTypes::TASK_KILL_PED_ON_FOOT_WHILE_DUCKING:
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_STEALTH:
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_KINDA_STAND_STILL:
    case CTaskTypes::TASK_COMPLEX_ARREST_PED:
    case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
        return true;
    default:
        return false;
    }
}

void CTaskAllocatorKillOnFoot::AllocateTasks(CPedGroupIntelligence *pGroupIntelligence)
{
    CVector toTarget;
    CPedList PedsToAttackUsingCover, PedsToAttackNotUsingCover;
    CPointList CoverPoints;

    PedsToAttackNotUsingCover.BuildListFromGroup_NoLeader(pGroupIntelligence->GetPedGroup()->GetGroupMembership());
    if (pGroupIntelligence->GetPedGroup()->GetGroupMembership()->GetLeader() &&
        pGroupIntelligence->GetPedGroup()->GetGroupMembership()->GetLeader()->IsPlayer())
        PedsToAttackNotUsingCover.RemovePedsThatDontListenToPlayer();

    static bool bDoAnyWay = false;
    if (m_pTarget && (bDoAnyWay || !m_pTarget->GetWeapon()->IsTypeMelee()))
    {
        PedsToAttackUsingCover.ExtractPedsWithGuns(PedsToAttackNotUsingCover);

        CFormation::FindCoverPoints(m_pTarget->GetPosition(), 30.0f);
        CFormation::DistributeDestinations_CoverPoints(&PedsToAttackUsingCover, m_pTarget->GetPosition());

        for (Int32 i = 0; i < PedsToAttackUsingCover.m_nMembers; i++)
        {
            CPed *pPed = PedsToAttackUsingCover.m_aMembers[i];

            CTask *pOldTask = pGroupIntelligence->GetTask(pPed, pGroupIntelligence->m_pedTaskPairs);
            if (!pOldTask || !TaskIsFighting(pOldTask->GetTaskType()))
            {
                CTaskComplexSequence SequenceTask;
                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                {
                    SequenceTask.AddTask(new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false));
                }

                if (m_GroupTargetID != -1)
                {
                    CTaskComplexKillPedGroupOnFoot *pNewTask =
                        new CTaskComplexKillPedGroupOnFoot(m_GroupTargetID, m_pTarget);
                    SequenceTask.AddTask(pNewTask);
                }
                else
                {
                    CVector TargetCoors;
                    CTask *pNewTask =
                        new CTaskComplexKillPedOnFoot(m_pTarget, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                      CTaskComplexKillPedOnFoot::COMPETENCE_GOOD);
                    SequenceTask.AddTask(pNewTask);
                    SequenceTask.AddTask(new CTaskSimpleLookAbout(CGeneral::GetRandomNumberInRange(1000, 2000)));
                }

                pGroupIntelligence->SetEventResponseTask(pPed, true, SequenceTask, false, CTaskSimpleNone(), -1);
            }
        }
    }

    for (Int32 i = 0; i < PedsToAttackNotUsingCover.m_nMembers; i++)
    {
        CPed *pPed = PedsToAttackNotUsingCover.m_aMembers[i];

        CTask *pOldTask = pGroupIntelligence->GetTask(pPed, pGroupIntelligence->m_pedTaskPairs);
        if (!pOldTask || !TaskIsFighting(pOldTask->GetTaskType()))
        {
            CTaskComplexSequence SequenceTask;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                SequenceTask.AddTask(new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false));
            }

            if (m_GroupTargetID != -1)
            {
                CTaskComplexKillPedGroupOnFoot *pNewTask =
                    new CTaskComplexKillPedGroupOnFoot(m_GroupTargetID, m_pTarget);
                SequenceTask.AddTask(pNewTask);
            }
            else
            {
                CVector TargetCoors;
                CTaskComplexKillPedOnFoot *pNewTask =
                    new CTaskComplexKillPedOnFoot(m_pTarget, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                  CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
                SequenceTask.AddTask(pNewTask);
            }

            pGroupIntelligence->SetTask(pPed, SequenceTask, pGroupIntelligence->m_pedTaskPairs, -1, false);
        }
    }
}

CTaskAllocatorAttack::CTaskAllocatorAttack(CPed *pTarget, int groupTargetID, CPed *pOriginator)
    : m_pTarget(pTarget),
      m_GroupTargetID(groupTargetID),
      m_pOriginator(pOriginator)
{
    if (m_pTarget)
    {
        REGREF(m_pTarget, (CEntity **)&m_pTarget);
    }
    if (m_pOriginator)
    {
        REGREF(m_pOriginator, (CEntity **)&m_pOriginator);
    }
}

CTaskAllocatorAttack::~CTaskAllocatorAttack()
{
    TIDYREF(m_pTarget, (CEntity **)&m_pTarget);
    TIDYREF(m_pOriginator, (CEntity **)&m_pOriginator);
}

Bool CTaskAllocatorAttack::TargetIsArmed()
{
    if (m_GroupTargetID == -1)
    {
        return !m_pTarget->GetWeapon()->IsTypeMelee();
    }
    else
    {
        CPedGroup *pTargetGroup = &CPedGroups::ms_groups[m_GroupTargetID];
        CPedGroupMembership *pMembers = pTargetGroup->GetGroupMembership();
        for (int i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            if (pMembers->GetMember(i) && !pMembers->GetMember(i)->GetWeapon()->IsTypeMelee())
                return true;
        }
    }
    return false;
}

CTaskAllocator *CTaskAllocatorAttack::ProcessGroup(CPedGroupIntelligence *pGroupIntelligence)
{
    if (!m_NextUpdateTimer.IsSet() || m_NextUpdateTimer.IsOutOfTime())
    {
        CTaskAllocatorAttack::AllocateTasks(pGroupIntelligence);
    }
    return this;
}

bool CTaskAllocator::IsFinished(CPedGroupIntelligence *pGroupIntelligence)
{
    Int32 Index;
    for (Index = 0; Index < CPedGroupMembership::MAX_NUM_MEMBERS; Index++)
    {
        if (pGroupIntelligence->m_pedTaskPairs[Index].m_pTask)
            return false;
    }
    return true;
}

void CTaskAllocatorAttack::AllocateTasks(CPedGroupIntelligence *pGroupIntelligence)
{
    static const int updatePause = 3000;
    m_NextUpdateTimer.Set(CTimer::GetTimeInMilliseconds(), updatePause);
    CTaskAllocatorKillOnFoot TaskAllocatorKillOnFoot(m_pTarget, m_GroupTargetID);
    TaskAllocatorKillOnFoot.AllocateTasks(pGroupIntelligence);
}

void CTaskAllocatorRetreat::AllocateTasks(CPedGroupIntelligence *pGroupIntelligence)
{
}

CTaskAllocatorPlayerCommandAttack::CTaskAllocatorPlayerCommandAttack(CPed *pTarget, Int32 groupTargetID,
                                                                     Int32 pedTypeToAttack)
    : CTaskAllocatorAttack(pTarget, groupTargetID, FindPlayerPed(-1))
{
    m_PedTypeToAttack = pedTypeToAttack;
}

void CTaskAllocatorPlayerCommandAttack::AllocateTasks(CPedGroupIntelligence *pGroupIntelligence)
{
    CPedList PedsReadyToAttack;

    if (m_PedTypeToAttack >= 0)
    {
        static const int updatePause = 3000;
        m_NextUpdateTimer.Set(CTimer::GetTimeInMilliseconds(), updatePause);

        PedsReadyToAttack.BuildListFromGroup_NoLeader(pGroupIntelligence->GetPedGroup()->GetGroupMembership());
        if (pGroupIntelligence->GetPedGroup()->GetGroupMembership()->GetLeader() &&
            pGroupIntelligence->GetPedGroup()->GetGroupMembership()->GetLeader()->IsPlayer())
            PedsReadyToAttack.RemovePedsThatDontListenToPlayer();
        PedsReadyToAttack.RemovePedsAttackingPedType(m_PedTypeToAttack);

        CFormation::m_DestinationPeds.BuildListOfPedsOfPedType(m_PedTypeToAttack);
        CFormation::DistributeDestinations_PedsToAttack(&PedsReadyToAttack);

        for (Int32 i = 0; i < PedsReadyToAttack.m_nMembers; i++)
        {
            CPed *pPed = PedsReadyToAttack.m_aMembers[i];

            CTaskComplexSequence SequenceTask;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                SequenceTask.AddTask(new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false));
            }

            CPed *pTargetPed;
            CFormation::ReturnTargetPedForPed(pPed, &pTargetPed);
            CTaskComplexKillPedOnFoot *pNewTask =
                new CTaskComplexKillPedOnFoot(pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                              CTaskComplexKillPedOnFoot::COMPETENCE_GOOD);
            SequenceTask.AddTask(pNewTask);

            CTaskSimpleStandStill *pNewWaitTask = new CTaskSimpleStandStill(999999, true, false, 8.0f);
            SequenceTask.AddTask(pNewWaitTask);

            pGroupIntelligence->SetTask(pPed, SequenceTask, pGroupIntelligence->m_pedTaskPairs, -1, false);
        }
    }
    else if (m_pTarget)
    {
        CTaskAllocatorAttack::AllocateTasks(pGroupIntelligence);
    }
}

CTaskAllocator *CTaskAllocatorPlayerCommandAttack::ProcessGroup(CPedGroupIntelligence *pGroupIntelligence)
{
    CTaskAllocatorAttack::ProcessGroup(pGroupIntelligence);

    if (IsFinished(pGroupIntelligence))
    {
        return NULL;
    }
    return this;
}

void CTaskAllocatorPlayerCommandRetreat::AllocateTasks(CPedGroupIntelligence *pGroupIntelligence)
{
}

CTaskAllocatorKillThreatsBasic::CTaskAllocatorKillThreatsBasic(CPed *pThreatPed)
    : m_pThreatPed(pThreatPed)
{
    if (m_pThreatPed)
    {
        REGREF(m_pThreatPed, (CEntity **)&m_pThreatPed);
    }
}

CTaskAllocatorKillThreatsBasic::~CTaskAllocatorKillThreatsBasic()
{
    TIDYREF(m_pThreatPed, (CEntity **)&m_pThreatPed);
}

CTaskAllocator *CTaskAllocatorKillThreatsBasic::ProcessGroup(CPedGroupIntelligence *pGroupIntelligence)
{
    if (!m_timer.IsSet())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), 0);
    }

    if (m_timer.IsOutOfTime())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), 5000);
        AllocateTasks(pGroupIntelligence);
    }

    return this;
}

void CTaskAllocatorKillThreatsBasic::AllocateTasks(CPedGroupIntelligence *pGroupIntelligence)
{
    pGroupIntelligence->FlushTasks(pGroupIntelligence->m_pedTaskPairs, NULL);
    pGroupIntelligence->FlushTasks(pGroupIntelligence->m_secondaryPedTaskPairs, NULL);

    if (!m_pThreatPed)
    {
        return;
    }

    CPedGroup *pGroup = pGroupIntelligence->GetPedGroup();
    const CPedGroupMembership &membership = *pGroup->GetGroupMembership();

    CPedGroup *pThreatPedGroup = CPedGroups::GetPedsGroup(m_pThreatPed);
    if (pThreatPedGroup)
    {
        const int iGroupID = CPedGroups::GetGroupId(pThreatPedGroup);
        CPedGroup *pOtherGroup = &CPedGroups::ms_groups[iGroupID];
        if (pOtherGroup == pGroup)
        {
            return;
        }

        CPed *pClosestPeds[CPedGroupMembership::MAX_NUM_MEMBERS];
        ComputeClosestPeds(*pGroup, *pOtherGroup, pClosestPeds);

        int i;
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember && !pMember->IsPlayer())
            {
                CTaskComplexKillPedGroupOnFoot task(iGroupID, pClosestPeds[i]);
                pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
            }
        }

        g_InterestingEvents.Add(CInterestingEvents::EGangFight, membership.GetLeader());
    }
    else
    {
        for (int i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember && !pMember->IsPlayer())
            {
                CTaskComplexSequence task;
                task.AddTask(new CTaskComplexKillPedOnFoot(m_pThreatPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0,
                                                           0, CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE));
                task.AddTask(new CTaskSimpleLookAbout(CGeneral::GetRandomNumberInRange(1000, 2000)));
                pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
            }
        }

        g_InterestingEvents.Add(CInterestingEvents::EGangAttackingPed, membership.GetLeader());
    }
}

void CTaskAllocatorKillThreatsBasicRandomGroup::AllocateTasks(CPedGroupIntelligence *pGroupIntelligence)
{
    pGroupIntelligence->FlushTasks(pGroupIntelligence->m_pedTaskPairs, NULL);
    pGroupIntelligence->FlushTasks(pGroupIntelligence->m_secondaryPedTaskPairs, NULL);

    if (!m_pThreatPed)
    {
        return;
    }

    CPedGroup *pGroup = pGroupIntelligence->GetPedGroup();
    const CPedGroupMembership &membership = *pGroup->GetGroupMembership();

    CPedGroup *pThreatPedGroup = CPedGroups::GetPedsGroup(m_pThreatPed);
    if (pThreatPedGroup)
    {
        const int iGroupID = CPedGroups::GetGroupId(pThreatPedGroup);
        CPedGroup *pOtherGroup = &CPedGroups::ms_groups[iGroupID];
        if (pOtherGroup == pGroup)
        {
            return;
        }

        CPed *pClosestPeds[CPedGroupMembership::MAX_NUM_MEMBERS];
        ComputeClosestPeds(*pGroup, *pOtherGroup, pClosestPeds);

        int i;
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember && !pMember->IsPlayer())
            {
                if (pMember->GetWeapon()->IsTypeMelee() && !m_pThreatPed->GetWeapon()->IsTypeMelee())
                {
                    CTaskComplexSeekCoverUntilTargetDead task(iGroupID);
                    pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
                else
                {
                    CTaskComplexKillPedGroupOnFoot task(iGroupID, pClosestPeds[i]);
                    pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
            }
        }

        g_InterestingEvents.Add(CInterestingEvents::EGangFight, membership.GetLeader());
    }
    else
    {
        for (int i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember && !pMember->IsPlayer())
            {
                if (pMember->GetWeapon()->IsTypeMelee() && !m_pThreatPed->GetWeapon()->IsTypeMelee())
                {
                    CTaskComplexSeekCoverUntilTargetDead task(m_pThreatPed);
                    pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
                else
                {
                    CTaskComplexSequence task;
                    task.AddTask(new CTaskComplexKillPedOnFoot(m_pThreatPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING,
                                                               0, 0, CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE));
                    task.AddTask(new CTaskSimpleLookAbout(CGeneral::GetRandomNumberInRange(1000, 2000)));
                    pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
            }
        }

        g_InterestingEvents.Add(CInterestingEvents::EGangAttackingPed, membership.GetLeader());
    }
}

void CTaskAllocatorKillThreatsBasic::ComputeClosestPeds(CPedGroup &group, CPedGroup &otherGroup, CPed **ppClosestPeds)
{
    int i, j;

    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        ppClosestPeds[i] = NULL;
    }

    float distances[CPedGroupMembership::MAX_NUM_MEMBERS][CPedGroupMembership::MAX_NUM_MEMBERS];
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        for (j = 0; j < CPedGroupMembership::MAX_NUM_MEMBERS; j++)
        {
            distances[i][j] = FLT_MAX;
        }
    }

    const CPedGroupMembership &membership = *group.GetGroupMembership();
    const CPedGroupMembership &otherMembership = *otherGroup.GetGroupMembership();
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pPed = membership.GetMember(i);
        if (pPed && pPed->IsAlive() && !pPed->IsPlayer())
        {
            for (j = 0; j < CPedGroupMembership::MAX_NUM_MEMBERS; j++)
            {
                CPed *pOtherPed = otherMembership.GetMember(j);
                if (pOtherPed && pOtherPed->IsAlive())
                {
                    CVector vDiff;
                    vDiff.FromSubtract(pPed->GetPosition(), pOtherPed->GetPosition());
                    const float f2 = vDiff.MagnitudeSqr();
                    distances[i][j] = f2;
                }
            }
        }
    }

    // pair members with targets greedily, the closest pair first, each member and each target used once
    int k;
    for (k = 0; k < CPedGroupMembership::MAX_NUM_MEMBERS; k++)
    {
        int iShortest = -1;
        int jShortest = -1;
        float fShortest = FLT_MAX;
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            for (j = 0; j < CPedGroupMembership::MAX_NUM_MEMBERS; j++)
            {
                if (distances[i][j] < fShortest)
                {
                    iShortest = i;
                    jShortest = j;
                    fShortest = distances[i][j];
                }
            }
        }

        if (iShortest >= 0 && jShortest >= 0)
        {
            int l;
            for (l = 0; l < CPedGroupMembership::MAX_NUM_MEMBERS; l++)
            {
                distances[iShortest][l] = FLT_MAX;
                distances[l][jShortest] = FLT_MAX;
            }
            ppClosestPeds[iShortest] = otherMembership.GetMember(jShortest);
        }
    }

    // members left without a target (the other group is smaller) go for its leader, or its first live follower
    CPed *pPed2 = otherMembership.GetLeader();
    CPed *pOtherGroupTargetPed = NULL;
    if (pPed2 && pPed2->IsAlive())
    {
        pOtherGroupTargetPed = pPed2;
    }
    else
    {
        for (i = 0; i < CPedGroupMembership::LEADER; i++)
        {
            pPed2 = otherMembership.GetMember(i);
            if (pPed2 && pPed2->IsAlive())
            {
                pOtherGroupTargetPed = pPed2;
                break;
            }
        }
    }

    if (pOtherGroupTargetPed)
    {
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            if (membership.GetMember(i) && !ppClosestPeds[i])
            {
                ppClosestPeds[i] = pOtherGroupTargetPed;
            }
        }
    }
}

CTaskAllocatorKillThreatsDriveby::CTaskAllocatorKillThreatsDriveby(CPed *pThreatPed)
    : m_pThreatPed(pThreatPed)
{
    if (m_pThreatPed)
    {
        REGREF(m_pThreatPed, (CEntity **)&m_pThreatPed);
    }
}

CTaskAllocatorKillThreatsDriveby::~CTaskAllocatorKillThreatsDriveby()
{
    TIDYREF(m_pThreatPed, (CEntity **)&m_pThreatPed);
}

CTaskAllocator *CTaskAllocatorKillThreatsDriveby::ProcessGroup(CPedGroupIntelligence *pGroupIntelligence)
{
    if (!m_timer.IsSet())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), 0);
    }

    if (m_timer.IsOutOfTime())
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), 5000);
        AllocateTasks(pGroupIntelligence);
    }

    return this;
}

void CTaskAllocatorKillThreatsDriveby::AllocateTasks(CPedGroupIntelligence *pGroupIntelligence)
{
    pGroupIntelligence->FlushTasks(pGroupIntelligence->m_pedTaskPairs, NULL);
    pGroupIntelligence->FlushTasks(pGroupIntelligence->m_secondaryPedTaskPairs, NULL);

    CPedGroup *pGroup = pGroupIntelligence->GetPedGroup();
    const CPedGroupMembership &membership = *pGroup->GetGroupMembership();
    if (!m_pThreatPed)
    {
        return;
    }

    CTask *pTask = m_pThreatPed->GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_BE_IN_GROUP);
    if (pTask)
    {
        CTaskComplexBeInGroup *pTaskGroup = (CTaskComplexBeInGroup *)pTask;
        const int iGroupID = pTaskGroup->GetGroupID();
        CPedGroup *pOtherGroup = &CPedGroups::ms_groups[iGroupID];
        if (pOtherGroup == pGroup)
        {
            return;
        }

        CPed *pClosestPeds[CPedGroupMembership::MAX_NUM_MEMBERS];
        CTaskAllocatorKillThreatsBasic::ComputeClosestPeds(*pGroup, *pOtherGroup, pClosestPeds);

        int i;
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember && !pMember->IsPlayer())
            {
                if (pMember->m_nPedFlags.bInVehicle)
                {
                    if (pMember->m_pMyVehicle->pDriver != pMember)
                    {
                        CTaskSimpleGangDriveBy task(pClosestPeds[i], NULL, 60.0f, 90, DRIVEBY_AI_ALL_DIRN, false);
                        pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                    }
                }
                else
                {
                    CTaskComplexKillPedGroupOnFoot task(iGroupID, pClosestPeds[i]);
                    pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
            }
        }

        g_InterestingEvents.Add(CInterestingEvents::EGangFight, membership.GetLeader());
    }
    else
    {
        for (int i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember && !pMember->IsPlayer())
            {
                if (pMember->m_nPedFlags.bInVehicle)
                {
                    if (pMember->m_pMyVehicle->pDriver != pMember)
                    {
                        CTaskSimpleGangDriveBy task(m_pThreatPed, NULL, 60.0f, 90, DRIVEBY_AI_ALL_DIRN, false);
                        pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                    }
                }
                else
                {
                    CTaskComplexSequence task;
                    task.AddTask(new CTaskComplexKillPedOnFoot(m_pThreatPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING,
                                                               0, 0, CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE));
                    task.AddTask(new CTaskSimpleLookAbout(CGeneral::GetRandomNumberInRange(1000, 2000)));
                    pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
            }
        }

        g_InterestingEvents.Add(CInterestingEvents::EGangAttackingPed, membership.GetLeader());
    }
}
