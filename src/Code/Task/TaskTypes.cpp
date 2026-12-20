#include "TaskTypes.h"
#include "../Peds/Ped.h"
#include "Task.h"
#include "TaskFlee.h"

uint8 CTaskCategories::ComputeTaskCategory(const CTask *pTask)
{
    uint8 iTaskCategory = TASK_CATEGORY_AMBIENT;

    bool bIsKillPedTask = false;
    bool bIsKillPlayerTask = false;
    IsKillPedTask(pTask, bIsKillPedTask, bIsKillPlayerTask);
    if (bIsKillPedTask)
        iTaskCategory = TASK_CATEGORY_PED_KILLER;

    // original bug: this and the flee test below call IsKillPedTask, not IsFollowPedTask and IsFleePedTask, so a
    // kill task ends up in TASK_CATEGORY_PED_KILLER after passing through TASK_CATEGORY_PED_FOLLOWER, and follow and flee tasks stay in TASK_CATEGORY_AMBIENT
    bool bIsFollowPedTask = false;
    bool bIsFollowPlayerTask = false;
    IsKillPedTask(pTask, bIsFollowPedTask, bIsFollowPlayerTask);
    if (bIsFollowPedTask)
        iTaskCategory = TASK_CATEGORY_PED_FOLLOWER;

    bool bIsFleePedTask = false;
    bool bIsFleePlayerTask = false;
    IsKillPedTask(pTask, bIsFleePedTask, bIsFleePlayerTask);
    if (bIsFleePedTask)
        iTaskCategory = TASK_CATEGORY_PED_KILLER;

    return iTaskCategory;
}

// sets only bIsKillPedTask: CPlayerRelationshipRecorder::RecordRelationshipWithPlayer's kill test never passes
void CTaskCategories::IsKillPedTask(const CTask *pTask, bool &bIsKillPedTask, bool &bIsKillPlayerTask)
{
    bIsKillPedTask = false;
    bIsKillPlayerTask = false;

    const int iTaskType = pTask->GetTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    case CTaskTypes::TASK_SIMPLE_THROW_CTRL:
        bIsKillPedTask = true;
        break;
    }
}

void CTaskCategories::IsFollowPedTask(const CTask *pTask, bool &bIsFollowPedTask, bool &bIsFollowPlayerTask)
{
    bIsFollowPedTask = false;
    bIsFollowPlayerTask = false;
}

void CTaskCategories::IsFleePedTask(const CTask *pTask, bool &bIsFleePedTask, bool &bIsFleePlayerTask)
{
    bIsFleePedTask = false;
    bIsFleePlayerTask = false;

    const CEntity *pFleeEntity = NULL;
    bool bReturnValue = false;
    const int iTaskType = pTask->GetTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_FLEE_ENTITY:
    {
        const CTaskComplexFleeEntity *pTaskFlee = (const CTaskComplexFleeEntity *)pTask;
        pFleeEntity = pTaskFlee->GetFleeEntity();
        if (pFleeEntity && pFleeEntity->GetType() == ENTITY_TYPE_PED)
        {
            bIsFleePedTask = true;
            if (((const CPed *)pFleeEntity)->IsPlayer())
                bIsFleePlayerTask = true;
        }
        break;
    }
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
    {
        const CTaskComplexSmartFleeEntity *pTaskSmartFlee = (const CTaskComplexSmartFleeEntity *)pTask;
        pFleeEntity = pTaskSmartFlee->GetFleeEntity();
        if (pFleeEntity && pFleeEntity->GetType() == ENTITY_TYPE_PED)
        {
            bIsFleePedTask = true;
            if (((const CPed *)pFleeEntity)->IsPlayer())
                bIsFleePlayerTask = true;
        }
        break;
    }
    default:
        break;
    }
}
