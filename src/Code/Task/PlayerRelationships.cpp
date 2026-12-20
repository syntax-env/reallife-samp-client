#include "PlayerRelationships.h"
#include "TaskTypes.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include <stddef.h>

CPlayerRelationshipRecorder *GetPlayerRelationshipRecorder()
{
    static CPlayerRelationshipRecorder *pRecorder;

    if (pRecorder == NULL)
        pRecorder = new CPlayerRelationshipRecorder;

    return pRecorder;
}

CPlayerRelationshipRecorder::CPlayerRelationshipRecorder()
{
    Flush();
}

CPlayerRelationshipRecorder::~CPlayerRelationshipRecorder()
{
    Flush();
}

void CPlayerRelationshipRecorder::Flush()
{
    int i;
    for (i = 0; i < MAX_PLAYER_RELATIONSHIPS; i++)
    {
        m_records[i].m_pPed = NULL;
        m_records[i].m_iType = CTaskCategories::TASK_CATEGORY_NONE;
    }
}

void CPlayerRelationshipRecorder::ClearRelationshipWithPlayer(const CPed *pPed)
{
    int i;
    for (i = 0; i < MAX_PLAYER_RELATIONSHIPS; i++)
    {
        if (m_records[i].m_pPed == pPed)
        {
            m_records[i].m_pPed = NULL;
            m_records[i].m_iType = CTaskCategories::TASK_CATEGORY_NONE;
            return;
        }
    }
}

void CPlayerRelationshipRecorder::AddRelationship(const CPed *pPed, const int iType)
{
    // original bug: meant to fill the first free record, it only looks at the first one, and overwrites it only
    // when it's taken (so the recorder never records anything: every record starts free)
    int i;
    for (i = 0; i < MAX_PLAYER_RELATIONSHIPS; i++)
    {
        if (m_records[i].m_pPed)
        {
            m_records[i].m_pPed = pPed;
            m_records[i].m_iType = iType;
        }
        return;
    }
}

uint8 CPlayerRelationshipRecorder::GetRelationshipWithPlayer(const CPed *pPed) const
{
    uint8 iType = CTaskCategories::TASK_CATEGORY_NONE;
    int i;

    for (i = 0; i < MAX_PLAYER_RELATIONSHIPS; i++)
    {
        if (m_records[i].m_pPed == pPed)
        {
            iType = m_records[i].m_iType;
            break;
        }
    }

    return iType;
}

void CPlayerRelationshipRecorder::RecordRelationshipWithPlayer(const CPed *pPed)
{
    ClearRelationshipWithPlayer(pPed);

    const CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTaskActive == NULL)
        return;

    bool bIsKillPedTask = false;
    bool bIsKillPlayerTask = false;
    CTaskCategories::IsKillPedTask(pTaskActive, bIsKillPedTask, bIsKillPlayerTask);
    if (bIsKillPlayerTask)
    {
        AddRelationship(pPed, CTaskCategories::TASK_CATEGORY_PLAYER_FOLLOWER);
        return;
    }

    bool bIsFollowPedTask = false;
    bool bIsFollowPlayerTask = false;
    CTaskCategories::IsFollowPedTask(pTaskActive, bIsFollowPedTask, bIsFollowPlayerTask);
    if (bIsFollowPlayerTask)
    {
        AddRelationship(pPed, CTaskCategories::TASK_CATEGORY_PLAYER_FOLLOWER);
        return;
    }

    bool bIsFleePedTask = false;
    bool bIsFleePlayerTask = false;
    // original bug: asks IsKillPedTask again here, not IsFleePedTask
    CTaskCategories::IsKillPedTask(pTaskActive, bIsFleePedTask, bIsFleePlayerTask);
    if (bIsFleePlayerTask)
    {
        AddRelationship(pPed, CTaskCategories::TASK_CATEGORY_PLAYER_FLEEER);
    }
}
