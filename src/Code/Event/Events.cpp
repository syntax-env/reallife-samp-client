#include <math.h>
#include "Events.h"
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif
#include "EventSources.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Buildings/Building.h"
#include "../Control/cheat.h"
#include "../Control/script.h"
#include "../Core/General.h"
#include "../Core/Haptics.h"
#include "../Core/localisation.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/population.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/weather.h"
#include "../Task/TaskCarAccessories.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Task/TaskCarUtils.h"

// the damage a ped takes from a friend or group member: scaled down, and capped
// names ours, not the original's (unconfirmed)
#define FRIENDLY_FIRE_DAMAGE_MULT 0.1f
#define FRIENDLY_FIRE_DAMAGE_MAX 12.5f

CEvent::CEvent()
{
    m_iAccumulatedTime = 0;
    m_bIsPersistent = false;
}

CEvent::~CEvent()
{
}

void *CEvent::operator new(size_t nSize)
{
    void *mem = CPools::GetEventPool().New();
    return mem;
}

void CEvent::operator delete(void *pVoid)
{
    CPools::GetEventPool().Delete((CEvent *)pVoid);
}

bool CEvent::IsValid(CPed *pPed) const
{
    return m_bIsPersistent || m_iAccumulatedTime <= GetLifeTime();
}

float CEvent::GetSoundLevel(const CEntity *pSourceEnt, const CVector &vecMicPos) const
{
    if ((pSourceEnt && GetSourceEntity() != pSourceEnt) || GetLocalSoundLevel() == 0.0f)
        return 0.0f;
    float fRange = 1000.0f;
    if (GetEventType() == CEventTypes::EVENT_SOUND_QUIET)
        fRange = (vecMicPos - ((CEventSoundQuiet *)this)->GetTargetPosAtHeardTime()).Magnitude();
    else if (GetSourceEntity())
        fRange = (vecMicPos - GetSourceEntity()->GetPosition()).Magnitude();
    if (fRange < 1.0f)
        fRange = 1.0f;
    return GetLocalSoundLevel() - 10.0f * CMaths::Log10(fRange * fRange) - fRange / 100.0f;
}

float CEvent::CalcSoundLevelIncrement(float fOrig, float fAdd)
{
    if (fAdd == 0.0f)
        return 0.0f;
    if (fOrig == 0.0f)
        return fAdd;
    // decibels: add the two levels' powers, as an increase over the original level
    return 10.0f * CMaths::Log10((CMaths::Pow(10.0f, fOrig * 0.1f) + CMaths::Pow(10.0f, fAdd * 0.1f)) /
                                 CMaths::Pow(10.0f, fOrig * 0.1f));
}

CInformFriendsEvent::CInformFriendsEvent()
{
    m_pPedToInform = NULL;
    m_pEvent = NULL;
    m_informTime = -1;
}

CInformFriendsEvent::~CInformFriendsEvent()
{
    Flush();
}

void CInformFriendsEvent::Flush()
{
    if (m_pPedToInform)
    {
        m_pPedToInform->CleanUpOldReference((CEntity **)&m_pPedToInform);
        m_pPedToInform = NULL;
    }
    if (m_pEvent)
    {
        delete m_pEvent;
        m_pEvent = NULL;
    }
    m_informTime = -1;
}

void CInformFriendsEvent::Set(CPed *pPed, CEvent *pEvent, const int iTime)
{
    m_pPedToInform = pPed;
    if (pPed)
        REGREF(pPed, (CEntity **)&m_pPedToInform);
    m_pEvent = pEvent;
    m_informTime = CTimer::GetTimeInMilliseconds() + iTime;
}

void CInformFriendsEvent::Process()
{
    if (!m_pPedToInform)
        Flush();
    else if ((uint32)m_informTime < CTimer::GetTimeInMilliseconds())
    {
        m_pPedToInform->GetPedIntelligence()->AddEvent(*m_pEvent, false);
        Flush();
    }
}

CInformFriendsEvent CInformFriendsEventQueue::ms_informFriendsEvents[MAX_QUEUE_SIZE];

CInformFriendsEventQueue::CInformFriendsEventQueue()
{
}

CInformFriendsEventQueue::~CInformFriendsEventQueue()
{
}

void CInformFriendsEventQueue::Init()
{
    Flush();
}

bool CInformFriendsEventQueue::Add(CPed *pPedToInform, CEvent *pEvent)
{
    int iEmptySlot = -1;
    int i;
    for (i = 0; i < MAX_QUEUE_SIZE; i++)
    {
        if (ms_informFriendsEvents[i].m_pPedToInform == pPedToInform)
        {
            if (pEvent->GetEventType() == ms_informFriendsEvents[i].m_pEvent->GetEventType())
                return false;
        }
        else if (iEmptySlot == -1 && !ms_informFriendsEvents[i].m_pEvent)
            iEmptySlot = i;
    }
    if (iEmptySlot == -1)
        return false;
    ms_informFriendsEvents[iEmptySlot].Set(pPedToInform, pEvent,
                                           CGeneral::GetRandomNumberInRange(MIN_INFORM_TIME, MAX_INFORM_TIME));
    return true;
}

void CInformFriendsEventQueue::Flush()
{
    int i;
    for (i = 0; i < MAX_QUEUE_SIZE; i++)
        ms_informFriendsEvents[i].Flush();
}

void CInformFriendsEventQueue::Process()
{
    int i;
    for (i = 0; i < MAX_QUEUE_SIZE; i++)
        ms_informFriendsEvents[i].Process();
}

CInformGroupEvent::CInformGroupEvent()
{
    m_pPedWhoInformed = NULL;
    m_pEvent = NULL;
    m_informTime = -1;
}

CInformGroupEvent::~CInformGroupEvent()
{
    Flush();
}

void CInformGroupEvent::Flush()
{
    if (m_pPedWhoInformed)
    {
        m_pPedWhoInformed->CleanUpOldReference((CEntity **)&m_pPedWhoInformed);
        m_pPedWhoInformed = NULL;
    }
    if (m_pEvent)
    {
        delete m_pEvent;
        m_pEvent = NULL;
    }
    m_informTime = -1;
}

void CInformGroupEvent::Set(CPed *pPed, CPedGroup *pGroup, CEvent *pEvent, const int iTime)
{
    m_pPedWhoInformed = pPed;
    if (pPed)
        REGREF(pPed, (CEntity **)&m_pPedWhoInformed);
    m_pPedWhoInformedGroup = pGroup;
    m_pEvent = pEvent;
    m_informTime = CTimer::GetTimeInMilliseconds() + iTime;
}

void CInformGroupEvent::Process()
{
    if (!m_pPedWhoInformed)
        Flush();
    else if ((uint32)m_informTime < CTimer::GetTimeInMilliseconds())
    {
        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pPedWhoInformed);
        if (pPedGroup)
        {
            const int iGroupID = CPedGroups::GetGroupId(pPedGroup);
            if (iGroupID >= 0 && CPedGroups::ms_activeGroups[iGroupID])
            {
                CEventGroupEvent groupEvent(m_pPedWhoInformed, m_pEvent->Clone());
                pPedGroup->GetGroupIntelligence()->AddEvent(groupEvent);
            }
        }
        Flush();
    }
}

CInformGroupEvent CInformGroupEventQueue::ms_informGroupEvents[MAX_QUEUE_SIZE];

CInformGroupEventQueue::CInformGroupEventQueue()
{
}

CInformGroupEventQueue::~CInformGroupEventQueue()
{
}

void CInformGroupEventQueue::Init()
{
    Flush();
}

bool CInformGroupEventQueue::Add(CPed *pPedWhoInformed, CPedGroup *pPedGroup, CEvent *pEvent)
{
    int iEmptySlot = -1;
    int i;
    for (i = 0; i < MAX_QUEUE_SIZE; i++)
    {
        if (ms_informGroupEvents[i].m_pPedWhoInformed == pPedWhoInformed)
        {
            if (pEvent->GetEventType() == ms_informGroupEvents[i].m_pEvent->GetEventType())
                return false;
        }
        else if (iEmptySlot == -1 && !ms_informGroupEvents[i].m_pEvent)
            iEmptySlot = i;
    }
    if (iEmptySlot == -1)
        return false;
    {  // a block of its own in the original's DWARF
        int32 timeToWait = 0;
        if (pEvent->GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_HATE ||
            pEvent->GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_DISLIKE)
        {
            CEventAcquaintancePed *pEventAcq = (CEventAcquaintancePed *)pEvent;
            pEventAcq->ComputeResponseTaskType(pPedGroup);
            if (!CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup]
                     .GetGroupMembership()
                     ->IsMember(pPedWhoInformed))
            {
                if (pPedWhoInformed->GetCharCreatedBy() != MISSION_CHAR &&
                    pEventAcq->GetAcquaintancePed()->m_nPedFlags.bInVehicle &&
                    pEventAcq->GetResponseTaskType() != CTaskTypes::TASK_NONE)
                    timeToWait = 5000;
                else
                    timeToWait = 0;
            }
        }
        ms_informGroupEvents[iEmptySlot].Set(pPedWhoInformed, pPedGroup, pEvent, timeToWait);
    }
    return true;
}

void CInformGroupEventQueue::Flush()
{
    int i;
    for (i = 0; i < MAX_QUEUE_SIZE; i++)
        ms_informGroupEvents[i].Flush();
}

void CInformGroupEventQueue::Process()
{
    int i;
    for (i = 0; i < MAX_QUEUE_SIZE; i++)
        ms_informGroupEvents[i].Process();
}

CEventEditableResponse::CEventEditableResponse()
{
    m_bWitnessedFirstHand = true;
    m_iTaskType = CTaskTypes::TASK_NONE;
    m_iFacialTaskType = -1;
}

CEventEditableResponse::~CEventEditableResponse()
{
}

void CEventEditableResponse::ComputeResponseTaskType(CPed *pPed, const bool bUseInGroupDecisionMaker)
{
    if (m_iTaskType == CTaskTypes::TASK_NONE)
    {
        const int iEventType = GetEventType();
        const int iEventSourceType = CEventSource::ComputeEventSourceType(*this, *pPed);
        const bool bInVehicle = pPed->m_nPedFlags.bInVehicle;
        const int iTaskTypeToAvoid1 = CTaskTypes::TASK_SIMPLE_INFORM_RESPECTED_FRIENDS;
        const int iTaskTypeToAvoid2 = CTaskTypes::TASK_SIMPLE_INFORM_GROUP;
        const int iTaskTypeToAvoid3 = CTaskTypes::TASK_SIMPLE_LOOK_AT_ENTITY_OR_COORD;
        const int iTaskTypeToSeek = -1;
        CDecisionMakerTypes::GetDecisionMakerTypes()->MakeDecision(
            *pPed, iEventType, iEventSourceType, bInVehicle, iTaskTypeToAvoid1, iTaskTypeToAvoid2, iTaskTypeToAvoid3,
            iTaskTypeToSeek, bUseInGroupDecisionMaker, m_iTaskType, m_iFacialTaskType);
    }
}

bool CEventEditableResponse::ComputeResponseTaskOfType(CPed *pPed, const int iTaskTypeToSeek) const
{
    const int iEventType = GetEventType();
    const int iEventSourceType = CEventSource::ComputeEventSourceType(*this, *pPed);
    const bool bInVehicle = pPed->m_nPedFlags.bInVehicle;
    const int iTaskTypeToAvoid1 = -1;
    const int iTaskTypeToAvoid2 = -1;
    const int iTaskTypeToAvoid3 = -1;

    int16 iTaskType;
    int16 iFacialTaskType;
    CDecisionMakerTypes::GetDecisionMakerTypes()->MakeDecision(*pPed, iEventType, iEventSourceType, bInVehicle,
                                                               iTaskTypeToAvoid1, iTaskTypeToAvoid2, iTaskTypeToAvoid3,
                                                               iTaskTypeToSeek, false, iTaskType, iFacialTaskType);
    return iTaskType == iTaskTypeToSeek;
}

void CEventEditableResponse::ComputeResponseTaskType(CPedGroup *pPedGroup)
{
    if (m_iTaskType == CTaskTypes::TASK_NONE)
    {
        const int iEventType = GetEventType();
        const CPedGroupMembership *pMembership = pPedGroup->GetGroupMembership();
        CPed *pPed = pMembership->GetLeader();
        int i;
        if (!pPed || pPed->IsPlayer())
        {
            pPed = NULL;
            // the first follower (the slots before the leader's)
            for (i = 0; i < CPedGroupMembership::LEADER && !pPed; i++)
                pPed = pMembership->GetMember(i);
        }
        if (pPed)
        {
            const int iEventSourceType = CEventSource::ComputeEventSourceType(*this, *pPed);
            const bool bInVehicle = pPed->m_nPedFlags.bInVehicle;
            const int iTaskTypeToAvoid1 = CTaskTypes::TASK_SIMPLE_INFORM_GROUP;
            const int iTaskTypeToAvoid2 = CTaskTypes::TASK_SIMPLE_INFORM_RESPECTED_FRIENDS;
            const int iTaskTypeToAvoid3 = CTaskTypes::TASK_SIMPLE_LOOK_AT_ENTITY_OR_COORD;
            const int iTaskTypeToSeek = -1;
            m_iTaskType = CDecisionMakerTypes::GetDecisionMakerTypes()->MakeDecision(
                *pPedGroup, iEventType, iEventSourceType, bInVehicle, iTaskTypeToAvoid1, iTaskTypeToAvoid2,
                iTaskTypeToAvoid3, iTaskTypeToSeek);
        }
        else
            m_iTaskType = CTaskTypes::TASK_NONE;
        if (m_iTaskType == CTaskTypes::TASK_NONE && pMembership->GetLeader() && pMembership->GetLeader()->IsPlayer())
        {
            // no member would respond: ask the player leading the group instead
            pPed = pMembership->GetLeader();
            const int iEventSourceType = CEventSource::ComputeEventSourceType(*this, *pPed);
            const bool bInVehicle = pPed->m_nPedFlags.bInVehicle;
            const int iTaskTypeToAvoid1 = CTaskTypes::TASK_SIMPLE_INFORM_GROUP;
            const int iTaskTypeToAvoid2 = CTaskTypes::TASK_SIMPLE_INFORM_RESPECTED_FRIENDS;
            const int iTaskTypeToAvoid3 = CTaskTypes::TASK_SIMPLE_LOOK_AT_ENTITY_OR_COORD;
            const int iTaskTypeToSeek = -1;
            m_iTaskType = CDecisionMakerTypes::GetDecisionMakerTypes()->MakeDecision(
                *pPedGroup, iEventType, iEventSourceType, bInVehicle, iTaskTypeToAvoid1, iTaskTypeToAvoid2,
                iTaskTypeToAvoid3, iTaskTypeToSeek);
        }
    }
}

bool CEventEditableResponse::WillRespond() const
{
    return m_iTaskType != CTaskTypes::TASK_NONE;
}

bool CEventEditableResponse::InformGroup(CPed *pPed) const
{
    CPedGroup *pGroup = CPedGroups::GetPedsGroup(pPed);
    if (pGroup)
    {
        CEventEditableResponse *pCopy = (CEventEditableResponse *)Clone();
        pCopy->SetResponseTaskType(CTaskTypes::TASK_NONE);
        pCopy->m_bWitnessedFirstHand = false;
        if (!CInformGroupEventQueue::Add(pPed, pGroup, pCopy))
            delete pCopy;
        return true;
    }
    return false;
}

bool CEventEditableResponse::InformRespectedFriends(CPed *pPed) const
{
    if (!m_bWitnessedFirstHand)
        return false;
    const int iMaxNumToInform = pPed->GetPedIntelligence()->GetMaxNumRespectedFriendsToInform();
    const float fMaxDist = pPed->GetPedIntelligence()->GetMaxInformRespectedFriendDistance();
    if (iMaxNumToInform == 0)
        return false;
    int iNumInformed = 0;
    const int32 nRespected = pPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_RESPECT);
    int i = 0;
    const int N = CEntityScanner::MAX_NUM_ENTITIES;
    CEntity **ppNearbyPeds = pPed->GetPedIntelligence()->GetNearbyPeds();
    while (i < N && iNumInformed < iMaxNumToInform)
    {
        CPed *pNextPed = (CPed *)ppNearbyPeds[i];
        if (pNextPed)
        {
            int32 informFriends = false;
            if (pPed->GetPedType() == PEDTYPE_COP)
            {
                if (pNextPed->GetPedType() == PEDTYPE_COP)
                {
                    if (FindPlayerPed(0)->GetWantedLevel() == 0)
                        informFriends = true;
                }
            }
            else if (pPed->IsPlayer())
            {
                const int32 nRespectedNext = pNextPed->m_acquaintances.GetAcquaintances(ACQUAINTANCE_TYPE_PED_RESPECT);
                informFriends = CPedType::GetPedFlag(pPed->GetPedType()) & nRespectedNext;
            }
            else
            {
                informFriends = CPedType::GetPedFlag(pNextPed->GetPedType()) & nRespected;
            }
            if (informFriends)
            {
                CVector vDiff;
                vDiff.FromSubtract(pPed->GetPosition(), pNextPed->GetPosition());
                if (vDiff.MagnitudeSqr() < fMaxDist * fMaxDist)
                {
                    CEventEditableResponse *pCopy = (CEventEditableResponse *)Clone();
                    pCopy->m_iTaskType = CTaskTypes::TASK_NONE;
                    pCopy->m_bWitnessedFirstHand = false;
                    if (CInformFriendsEventQueue::Add(pNextPed, pCopy))
                        iNumInformed++;
                    else
                        delete pCopy;
                }
            }
        }
        i++;
    }
    return iNumInformed != 0;
}

bool CEventEditableResponse::InformVehicleOccupants(CPed *pPed) const
{
    if (pPed->m_nPedFlags.bInVehicle && DoInformVehicleOccupants(pPed) && m_bWitnessedFirstHand)
    {
        CVehicle *pVehicle = pPed->m_pMyVehicle;
        CPed *pDriver = pVehicle->pDriver;
        if (pDriver && pDriver != pPed)
        {
            CEventEditableResponse *pCopy = (CEventEditableResponse *)Clone();
            pCopy->m_iTaskType = CTaskTypes::TASK_NONE;
            pCopy->m_bWitnessedFirstHand = false;
            pDriver->GetPedIntelligence()->AddEvent(*pCopy, false);
            delete pCopy;
        }
        int i;
        for (i = 0; i < pVehicle->m_nMaxPassengers; i++)
        {
            CPed *pPassenger = pVehicle->pPassengers[i];
            if (pPassenger && pPassenger != pPed)
            {
                CEventEditableResponse *pCopy = (CEventEditableResponse *)Clone();
                pCopy->m_iTaskType = CTaskTypes::TASK_NONE;
                pCopy->m_bWitnessedFirstHand = false;
                pPassenger->GetPedIntelligence()->AddEvent(*pCopy, false);
                delete pCopy;
            }
        }
    }
    return true;
}

bool CEventEditableResponse::TriggerLookAt(CPed *pPed) const
{
    CEntity *pSourceEntity = GetSourceEntity();
    if (pSourceEntity)
    {
        if (pSourceEntity->GetIsTypePed())
            g_ikChainMan.LookAt("CEventEditableResponse", pPed, pSourceEntity, 2000, BONETAG_HEAD, NULL, true,
                                IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        else
            g_ikChainMan.LookAt("CEventEditableResponse", pPed, pSourceEntity, 2000, -1, NULL, true, IK_LOOK_AT_SPEED,
                                IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
    }
    return true;
}

float CEventGunShot::ms_fGunShotSenseRangeForRiot2 = -1.0f;

CEventGunShot::CEventGunShot(CEntity *pFiringEntity, CVector ShotOrigin, CVector ShotTarget, bool bSilent)
{
    m_pFiringEntity = pFiringEntity;
    m_vShotOrigin = ShotOrigin;
    m_vShotTarget = ShotTarget;
    m_bSilent = bSilent;
    if (m_pFiringEntity)
        REGREF(m_pFiringEntity, &m_pFiringEntity);
}

CEventGunShot::~CEventGunShot()
{
    if (m_pFiringEntity)
        m_pFiringEntity->CleanUpOldReference(&m_pFiringEntity);
}

bool CEventGunShot::TakesPriorityOver(const CEvent &otherEvent) const
{
    if (otherEvent.GetEventType() == GetEventType())
    {
        const CEventGunShot &otherGunShotEvent = (const CEventGunShot &)otherEvent;
        const bool bIsPlayer =
            m_pFiringEntity && m_pFiringEntity->GetType() == ENTITY_TYPE_PED && ((CPed *)m_pFiringEntity)->IsPlayer();
        const bool bIsOtherPlayer = otherGunShotEvent.m_pFiringEntity &&
                                    otherGunShotEvent.m_pFiringEntity->GetType() == ENTITY_TYPE_PED &&
                                    ((CPed *)otherGunShotEvent.m_pFiringEntity)->IsPlayer();
        if (bIsPlayer && bIsOtherPlayer == false)
            return true;
        return false;
    }
    return CEvent::TakesPriorityOver(otherEvent);
}

bool CEventGunShot::AffectsPed(CPed *pPed) const
{
    if (!m_pFiringEntity)
        return false;
    if (m_pFiringEntity->GetType() == ENTITY_TYPE_PED && CPedGroups::AreInSameGroup(pPed, (CPed *)m_pFiringEntity))
        return false;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->IsPassenger(pPed) &&
        pPed->m_pMyVehicle->pDriver)
        return false;
    if (pPed->GetPedType() == PEDTYPE_COP && FindPlayerWanted(-1)->m_WantedLevel > 0 &&
        (FindPlayerWanted(-1)->IsInPursuit((CCopPed *)pPed) ||
         FindPlayerWanted(-1)->CanCopJoinPursuit((CCopPed *)pPed)) &&
        m_pFiringEntity != FindPlayerPed(-1))
        return false;
    if (!pPed->IsAlive() || pPed == m_pFiringEntity || pPed->IsPlayer())
        return false;
    else
    {
        CVector vDiff;
        vDiff.FromSubtract(pPed->GetPosition(), m_pFiringEntity->GetPosition());
        float fDist2 = vDiff.MagnitudeSqr();
        float fSenseRange;
        // mission peds hear shots from ms_fGunShotSenseRangeForRiot2 while it's set (for the riot mission), else from
        // their own sense range; other peds from 45m
        if (ms_fGunShotSenseRangeForRiot2 > 0.0f && pPed->GetCharCreatedBy() == MISSION_CHAR)
            fSenseRange = ms_fGunShotSenseRangeForRiot2;
        else if (pPed->GetCharCreatedBy() == MISSION_CHAR)
            fSenseRange = pPed->GetPedIntelligence()->GetSenseRange();
        else
            fSenseRange = 45.0f;
        if (fDist2 > fSenseRange * fSenseRange)
            return false;
        if (m_bSilent)
        {
            CVector VecToGunShot = m_vShotOrigin - pPed->GetPosition();
            if (DotProduct(VecToGunShot, pPed->GetMatrix().GetForward()) > 0.0f)
            {
                if (!CWorld::GetIsLineOfSightClear(m_vShotOrigin, pPed->GetPosition(), true, true, true, true, true,
                                                   false, false))
                    return false;
            }
            else
                return false;
        }
        return true;
    }
}

bool CEventGunShot::IsCriminalEvent() const
{
    if (m_pFiringEntity && m_pFiringEntity->GetType() == ENTITY_TYPE_PED && ((CPed *)m_pFiringEntity)->IsPlayer())
        return true;
    return false;
}

void CEventGunShot::ReportCriminalEvent(CPed *pPed) const
{
}

const float CEventVehicleCollision::ms_fDamageThresholdSpeed = 0.05f;
const float CEventVehicleCollision::ms_fMaxPlayerImpulse = 20.0f;
const float CEventVehicleCollision::ms_fHighDamageImpulseThreshold = 13.0f;
const float CEventVehicleCollision::ms_fLowDamageImpulseThreshold = 5.0f;

CEventVehicleCollision::CEventVehicleCollision(const uint16 nPieceType, const float fImpulseMagnitude,
                                               const CVehicle *pVehicle, const CVector &vNormal, const CVector &vPos,
                                               const int iMoveState, uint16 nForceReaction)
{
    m_iPieceType = nPieceType;
    m_nForceReaction = nForceReaction;
    m_fImpulseMagnitude = fImpulseMagnitude;
    m_pVehicle = (CVehicle *)pVehicle;
    m_vNormal = vNormal;
    m_vPos = vPos;
    m_iMoveState = iMoveState;
    m_iDirectionToWalkRoundCar = 0;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CEventVehicleCollision::~CEventVehicleCollision()
{
    if (m_pVehicle)
        m_pVehicle->CleanUpOldReference((CEntity **)&m_pVehicle);
}

bool CEventVehicleCollision::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

bool CEventVehicleCollision::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (m_nForceReaction)
        return true;
    if (!m_pVehicle)
        return false;
    if (pPed->m_nPedFlags.bInVehicle)
        return false;
    if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return false;
    const float fDot = DotProduct(m_vNormal, pPed->GetMatrix().GetForward());
    if (fDot > -0.35f)
        return false;
    CTask *pTaskActiveSimplest = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (pTaskActiveSimplest && CTask::IsGoToTask(pTaskActiveSimplest))
    {
        CTaskSimpleGoToPoint *pTaskGoTo = (CTaskSimpleGoToPoint *)pTaskActiveSimplest;
        const CVector &vTargetPos = pTaskGoTo->GetTarget();
        const int iSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pPed, *m_pVehicle);
        const int iTargetSide = CPedGeometryAnalyser::ComputeEntityHitSide(vTargetPos, *m_pVehicle);
        if (iSide == iTargetSide)
        {
            if (!m_pVehicle->m_pTowingVehicle && !m_pVehicle->m_pVehicleBeingTowed)
                return false;
            CVector normals[4];
            float dists[4];
            CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(pPed->GetPosition().z, *m_pVehicle, normals, dists);
            int s;
            int t1 = 0, p1 = 0;
            for (s = 0; s < 4; s++)
            {
                if (DotProduct(vTargetPos, normals[s]) + dists[s] < 0.0f)
                    t1++;
                if (DotProduct(pPed->GetPosition(), normals[s]) + dists[s] < 0.0f)
                    p1++;
            }
            // the same side of a towing or towed vehicle: still in the way if the target or the ped is inside its
            // box (behind all four planes)
            if (t1 != 4 && p1 != 4)
                return false;
        }
    }
    CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTaskActive)
    {
        if (pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_WALK_ROUND_CAR)
        {
            CTaskComplexWalkRoundCar *pTaskComplexWalkRoundCar = (CTaskComplexWalkRoundCar *)pTaskActive;
            if (pTaskComplexWalkRoundCar->GetVehicle() == m_pVehicle)
                return false;
            if ((m_pVehicle->m_pVehicleBeingTowed &&
                 m_pVehicle->m_pVehicleBeingTowed == pTaskComplexWalkRoundCar->GetVehicle()) ||
                (m_pVehicle->m_pTowingVehicle &&
                 m_pVehicle->m_pTowingVehicle == pTaskComplexWalkRoundCar->GetVehicle()))
            {
                int dir = pTaskComplexWalkRoundCar->GetDirectionGoingRoundCar();
                pTaskComplexWalkRoundCar->SetNewVehicle(m_pVehicle, dir);
            }
        }
        else if (pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_HIT_PED_WITH_CAR)
        {
            CTaskComplexHitPedWithCar *pTaskComplexHitPedWithCar = (CTaskComplexHitPedWithCar *)pTaskActive;
            if (pTaskComplexHitPedWithCar->GetVehicle() == m_pVehicle)
                return false;
        }
    }
    return true;
}

const float CEventPedCollisionWithPed::ms_fPedBrushKnockdown = 1.5f;

CEventPedCollisionWithPed::CEventPedCollisionWithPed(const uint16 nPieceType, const float fImpulseMagnitude,
                                                     const CPed *pPed, const CVector &vNormal, const CVector &vPos,
                                                     const int iPedMoveState, const int iOtherPedMoveState)
{
    m_iPieceType = nPieceType;
    m_fImpulseMagnitude = fImpulseMagnitude;
    m_pOtherPed = (CPed *)pPed;
    m_vNormal = vNormal;
    m_vPos = vPos;
    m_iPedMoveState = iPedMoveState;
    m_iOtherPedMoveState = iOtherPedMoveState;
    if (m_pOtherPed)
        REGREF(m_pOtherPed, (CEntity **)&m_pOtherPed);
}

CEventPedCollisionWithPed::~CEventPedCollisionWithPed()
{
    if (m_pOtherPed)
        m_pOtherPed->CleanUpOldReference((CEntity **)&m_pOtherPed);
}

bool CEventPedCollisionWithPed::TakesPriorityOver(const CEvent &otherEvent) const
{
    if (CEventHandler::IsTemporaryEvent(otherEvent))
        return true;
    return CEvent::TakesPriorityOver(otherEvent);
}

bool CEventPedCollisionWithPed::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive() || pPed->m_pAttachToEntity)
        return false;
    if (!m_pOtherPed)
        return false;
    if (pPed->m_nPedFlags.bInVehicle || m_pOtherPed->m_nPedFlags.bInVehicle)
        return false;
    if (m_pOtherPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount)
        return false;
    if (pPed->GetPedIntelligence()->IsThreatenedBy(*m_pOtherPed))
        return false;
    const int moveState = m_iPedMoveState;
    if (moveState < PEDMOVE_WALK)
    {
        CPedGroup *pGroup = CPedGroups::GetPedsGroup(m_pOtherPed);
        if (!pGroup || !pGroup->GetGroupMembership()->IsLeader(m_pOtherPed))
            return false;
    }
    if (DotProduct(m_vNormal, pPed->GetMatrix().GetForward()) > -0.5f)
        return false;
    CTask *pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_DEAL);
    if (!pTask)
        pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_GREET);
    if (pTask)
    {
        CTask *pTask2 = m_pOtherPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_DEAL);
        if (!pTask2)
            pTask2 = m_pOtherPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_GREET);
        if (pTask2 && pTask->GetTaskType() == pTask2->GetTaskType())
            return false;
    }
    if (pPed->GetPedIntelligence()->GetTaskActive() && pPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
                                                           CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING)
    {
        CTaskComplexAvoidOtherPedWhileWandering *p =
            (CTaskComplexAvoidOtherPedWhileWandering *)pPed->GetPedIntelligence()->GetTaskActive();
        if (p->GetOtherPed() == m_pOtherPed)
            return false;
    }
    {  // a block of its own in the original's DWARF
        CTaskComplexKillPedOnFoot *pTaskKill =
            (CTaskComplexKillPedOnFoot *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
        if (pTaskKill && pTaskKill->GetTargetPed() == m_pOtherPed &&
            pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL))
            return false;
    }
    return true;
}

const float CEventObjectCollision::ms_fStraightAheadDotProduct = 0.9397f;

CEventObjectCollision::CEventObjectCollision(const uint16 nPieceType, const float fImpulseMagnitude,
                                             const CObject *pObject, const CVector &vNormal, const CVector &vPos,
                                             const int iMoveState)
{
    m_iPieceType = nPieceType;
    m_iMoveState = iMoveState;
    m_fImpulseMagnitude = fImpulseMagnitude;
    m_pObject = (CObject *)pObject;
    m_vNormal = vNormal;
    m_vPos = vPos;
    if (m_pObject)
        REGREF(m_pObject, (CEntity **)&m_pObject);
}

CEventObjectCollision::~CEventObjectCollision()
{
    if (m_pObject)
        m_pObject->CleanUpOldReference((CEntity **)&m_pObject);
}

bool CEventObjectCollision::AffectsPed(CPed *pPed) const
{
    if (pPed->m_pAttachToEntity)
        return false;
    if (m_pObject && !m_pObject->m_nPhysicalFlags.bDoorPhysics && !pPed->IsPlayer())
        return pPed->IsAlive();
    return false;
}

bool CEventObjectCollision::IsHeadOnCollision(const CPed &ped) const
{
    const CVector &vPedDir = ped.GetMatrix().GetForward();
    CVector vNormal = m_vNormal;
    vNormal.z = 0.0f;
    vNormal.Normalise();
    const float fDot = DotProduct(vPedDir, vNormal);
    const bool bIsHeadOnCollision = fDot < -ms_fStraightAheadDotProduct;
    return bIsHeadOnCollision;
}

bool CEventObjectCollision::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

const float CEventBuildingCollision::ms_fMaxTreatBuildingAsObjectSize = 6.0f;
const float CEventBuildingCollision::ms_fMaxTreatBuildingAsObjectHeight = 2.0f;
const float CEventBuildingCollision::ms_fStraightAheadDotProduct = 0.866f;

CEventBuildingCollision::CEventBuildingCollision(const uint16 nPieceType, const float fImpulseMagnitude,
                                                 const CBuilding *pBuilding, const CVector &vNormal,
                                                 const CVector &vPos, const int iMoveState)
{
    m_iPieceType = nPieceType;
    m_iMoveState = iMoveState;
    m_fImpulseMagnitude = fImpulseMagnitude;
    m_pBuilding = (CBuilding *)pBuilding;
    m_vNormal = vNormal;
    m_vPos = vPos;
    if (m_pBuilding)
        REGREF(m_pBuilding, (CEntity **)&m_pBuilding);
}

CEventBuildingCollision::~CEventBuildingCollision()
{
    if (m_pBuilding)
        m_pBuilding->CleanUpOldReference((CEntity **)&m_pBuilding);
}

bool CEventBuildingCollision::TakesPriorityOver(const CEvent &otherEvent) const
{
    return otherEvent.GetEventType() != GetEventType();
}

bool CEventBuildingCollision::AffectsPed(CPed *pPed) const
{
    if (pPed->IsPlayer())
        return false;
    if (!pPed->IsAlive())
        return false;
    if (m_iMoveState == PEDMOVE_STILL)
        return false;
    if (m_vNormal.z > CBuildingPotentialCollisionScanner::ms_fNormalZThreshold &&
        !m_pBuilding->m_nFlags.bIsTempBuilding)
        return false;
    if (pPed->m_pAttachToEntity)
        return false;
    CVector vNormal = m_vNormal;
    vNormal.z = 0.0f;
    vNormal.Normalise();
    const CVector &vPedForward = pPed->GetMatrix().GetForward();
    float fDot = DotProduct(vPedForward, vNormal);
    if (fDot > -0.422f)
        return false;
    if (pPed->GetPedIntelligence()->GetCurrentEventType() == CEventTypes::EVENT_BUILDING_COLLISION)
    {
        CEvent *pCurrentEvent = pPed->GetPedIntelligence()->GetCurrentEvent();
        CEventPotentialWalkIntoBuilding *pCurrentEventBuilding = (CEventPotentialWalkIntoBuilding *)pCurrentEvent;
        if (pCurrentEventBuilding->GetBuilding() == m_pBuilding && fDot > -0.5f)
            return false;
    }
    if (pPed->GetPedIntelligence()->GetCurrentEventType() == CEventTypes::EVENT_POTENTIAL_WALK_INTO_BUILDING)
    {
        CEvent *pCurrentEvent = pPed->GetPedIntelligence()->GetCurrentEvent();
        CEventPotentialWalkIntoBuilding *pCurrentEventBuilding = (CEventPotentialWalkIntoBuilding *)pCurrentEvent;
        if (pCurrentEventBuilding->GetBuilding() == m_pBuilding && fDot > -0.5f)
            return false;
    }
    CTask *pTaskClimb = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CLIMB);
    if (pTaskClimb)
        return false;
    return pPed->GetPedIntelligence()->GetCurrentEventType() != CEventTypes::EVENT_GUN_AIMED_AT;
}

bool CEventBuildingCollision::CanTreatBuildingAsObject(const CBuilding &building)
{
    if (building.m_nFlags.bIsTempBuilding)
        return true;
    const CVector vMin = CModelInfo::GetColModel(building.GetModelIndex()).GetBoundBoxMin();
    const CVector vMax = CModelInfo::GetColModel(building.GetModelIndex()).GetBoundBoxMax();
    CVector vDiff;
    vDiff.FromSubtract(vMax, vMin);
    const float dx = CMaths::Abs(vDiff.x);
    const float dy = CMaths::Abs(vDiff.y);
    const float dz = vDiff.z;
    bool bReturnValue = false;
    if (dz < ms_fMaxTreatBuildingAsObjectHeight &&
        (dx < ms_fMaxTreatBuildingAsObjectSize || dy < ms_fMaxTreatBuildingAsObjectSize))
        bReturnValue = true;
    else if (dx < ms_fMaxTreatBuildingAsObjectSize && dy < ms_fMaxTreatBuildingAsObjectSize)
        bReturnValue = true;
    return bReturnValue;
}

bool CEventBuildingCollision::IsHeadOnCollision(const CPed &ped) const
{
    const CVector &vPedDir = ped.GetMatrix().GetForward();
    CVector vNormal = m_vNormal;
    vNormal.z = 0.0f;
    vNormal.Normalise();
    const float fDot = DotProduct(vPedDir, vNormal);
    const bool bIsHeadOnCollision = fDot < -ms_fStraightAheadDotProduct;
    return bIsHeadOnCollision;
}

CEventDraggedOutCar::CEventDraggedOutCar(const CVehicle *pVehicle, const CPed *pDraggingPed, const bool bIsDriver)
{
    m_pDraggingPed = (CPed *)pDraggingPed;
    m_pVehicle = (CVehicle *)pVehicle;
    m_bWasDriver = bIsDriver;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
    if (m_pDraggingPed)
        REGREF(m_pDraggingPed, (CEntity **)&m_pDraggingPed);
}

CEventDraggedOutCar::~CEventDraggedOutCar()
{
    TIDYREF(m_pVehicle, (CEntity **)&m_pVehicle);
    if (m_pDraggingPed)
        m_pDraggingPed->CleanUpOldReference((CEntity **)&m_pDraggingPed);
}

bool CEventDraggedOutCar::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive() && m_pDraggingPed;
}

bool CEventDraggedOutCar::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    return pPedGroup->GetGroupMembership()->GetLeader() == FindPlayerPed(-1);
}

float CPedDamageResponseCalculator::ms_fStealthKillDamage = 5555.55f;

CPedDamageResponseCalculator::CPedDamageResponseCalculator(const CEntity *pInflictor, const float fRawDamage,
                                                           const eWeaponType eWeaponUsed,
                                                           const ePedPieceTypes ePieceType,
                                                           const bool bJumpedOutOfMovingCar)
{
    m_pInflictor = pInflictor;
    m_fRawDamage = fRawDamage;
    m_eHitZone = ePieceType;
    m_eWeaponUsed = eWeaponUsed;
    m_bJumpedOutOfMovingCar = bJumpedOutOfMovingCar;
}

CPedDamageResponseCalculator::~CPedDamageResponseCalculator()
{
}

void CPedDamageResponseCalculator::ComputeDamageResponse(CPed *pVictim, CPedDamageResponse &damageResponse,
                                                         const bool bTriggerPainAudio)
{
    if (damageResponse.m_bDamageCalculated)
        return;
    damageResponse.m_fHealthLost = 0.0f;
    damageResponse.m_fArmourLost = 0.0f;
    damageResponse.m_bKilled = false;
    damageResponse.m_bInstantKill = false;
    damageResponse.m_bDamageCalculated = true;
    damageResponse.m_bAffectsPed = true;
#ifdef SAMP_BUILD
    SampHook_OnPedDamage(pVictim, (void *)m_pInflictor, (int)m_eWeaponUsed, (int)m_eHitZone, m_fRawDamage);
#endif
    if (pVictim->IsPlayer() && CPlayerPed::bDebugPlayerInvincible)
        return;
    AccountForPedDamageStats(pVictim, damageResponse);
    AccountForPedArmour(pVictim, damageResponse);
    ComputeWillKillPed(pVictim, damageResponse, bTriggerPainAudio);
    if (m_pInflictor && (m_pInflictor == FindPlayerPed(-1) || m_pInflictor == FindPlayerVehicle(-1, false)) &&
        m_pInflictor != pVictim && damageResponse.m_fHealthLost + damageResponse.m_fArmourLost > 3.0f)
        CWorld::Players[CWorld::PlayerInFocus].HavocCaused++;
    if (pVictim == FindPlayerPed(-1))
        FindPlayerPed(-1)->AnnoyPlayerPed(false);
    if (pVictim->IsPlayer() && m_pInflictor && m_pInflictor->GetIsTypePed())
    {
        CEventDamage eventDamage((CEntity *)m_pInflictor, 0, m_eWeaponUsed, m_eHitZone, 0, false,
                                 pVictim->m_nPedFlags.bInVehicle);
        ((CPlayerPed *)pVictim)->MakeGroupRespondToPlayerTakingDamage(eventDamage);
    }
    if (damageResponse.m_fHealthLost + damageResponse.m_fArmourLost > 0.0f)
    {
        if (IsBleedingWeapon(pVictim))
            pVictim->BleedingFrames = 200;
        if (pVictim == FindPlayerPed(-1))
            CWorld::Players[CWorld::PlayerInFocus].LastTimeEnergyLost = CTimer::GetTimeInMilliseconds();
        pVictim->LastDamagedWeaponType = m_eWeaponUsed;
        if (m_pInflictor)
        {
            pVictim->pLastDamageEntity = (CEntity *)m_pInflictor;
            REGREF(pVictim->pLastDamageEntity, &pVictim->pLastDamageEntity);
            pVictim->LastDamagedTime = CTimer::GetTimeInMilliseconds();
            // the original tests whether the victim is in the player's group and ignores the result
            if (m_pInflictor->GetIsTypePed() && ((CPed *)m_pInflictor)->IsPlayer())
                CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(
                    pVictim);
        }
    }
}

void CPedDamageResponseCalculator::AccountForPedDamageStats(CPed *pVictim, CPedDamageResponse &damageResponse)
{
    bool bStealthKill = m_fRawDamage == ms_fStealthKillDamage;
    if (pVictim->IsPlayer())
        m_fRawDamage = 0.33f * m_fRawDamage;
    else
        m_fRawDamage = pVictim->m_pPedStats->m_fDefendMult * m_fRawDamage;
    if (m_pInflictor && m_pInflictor->GetIsTypePed() && ((CPed *)m_pInflictor)->IsPlayer())
    {
        if (CPedGroups::AreInSameGroup(pVictim, (CPed *)m_pInflictor) && m_eWeaponUsed != WEAPONTYPE_FLAMETHROWER &&
            m_eWeaponUsed != WEAPONTYPE_EXPLOSION && !bStealthKill)
            m_fRawDamage = CMaths::Min(FRIENDLY_FIRE_DAMAGE_MAX, m_fRawDamage * FRIENDLY_FIRE_DAMAGE_MULT);
    }
    else if (pVictim && pVictim->IsPlayer() && m_pInflictor && m_pInflictor->GetIsTypePed() &&
             CPedIntelligence::AreFriends(*pVictim, *(CPed *)m_pInflictor))
        m_fRawDamage = CMaths::Min(FRIENDLY_FIRE_DAMAGE_MAX, m_fRawDamage * FRIENDLY_FIRE_DAMAGE_MULT);
    else if (m_pInflictor && m_pInflictor->GetIsTypePed() && pVictim->GetCharCreatedBy() == MISSION_CHAR &&
             CPedGroups::AreInSameGroup(pVictim, (CPed *)m_pInflictor) && m_eWeaponUsed != WEAPONTYPE_FLAMETHROWER &&
             m_eWeaponUsed != WEAPONTYPE_EXPLOSION)
        m_fRawDamage = CMaths::Min(FRIENDLY_FIRE_DAMAGE_MAX, m_fRawDamage * FRIENDLY_FIRE_DAMAGE_MULT);
}

void CPedDamageResponseCalculator::AccountForPedArmour(CPed *pVictim, CPedDamageResponse &damageResponse)
{
    if (pVictim->m_nArmour != 0.0f && m_eWeaponUsed != WEAPONTYPE_DROWNING && m_eWeaponUsed != WEAPONTYPE_FALL)
    {
        if (pVictim == FindPlayerPed(-1))
            CWorld::Players[CWorld::PlayerInFocus].LastTimeArmourLost = CTimer::GetTimeInMilliseconds();
        if (m_fRawDamage <= pVictim->m_nArmour)
        {
            damageResponse.m_fArmourLost = m_fRawDamage;
            pVictim->m_nArmour -= m_fRawDamage;
            m_fRawDamage = 0.0f;
        }
        else
        {
            m_fRawDamage -= pVictim->m_nArmour;
            damageResponse.m_fArmourLost = pVictim->m_nArmour;
            pVictim->m_nArmour = 0.0f;
        }
    }
}

void CPedDamageResponseCalculator::AdjustPedDamage(CPed *pVictim)
{
    if (CCheat::IsCheatActive(CCheat::SUPERPUNCH_CHEAT) &&
        (m_eWeaponUsed == WEAPONTYPE_UNARMED || m_eWeaponUsed == WEAPONTYPE_BRASSKNUCKLE ||
         m_eWeaponUsed == WEAPONTYPE_PARACHUTE))
        m_fRawDamage = pVictim->m_nHealth;
    if (pVictim && pVictim == FindPlayerPed(-1) && CTheScripts::pActiveScripts &&
        !strcmp(CTheScripts::pActiveScripts->ScriptName, "intro1"))
        m_fRawDamage *= 0.77f;
}

void CPedDamageResponseCalculator::ComputeWillKillPed(CPed *pVictim, CPedDamageResponse &damageResponse,
                                                      const bool bTriggerPainAudio)
{
    if (pVictim->IsPlayer() && CCheat::IsCheatActive(CCheat::BULLETPROOF_CHEAT) &&
        m_eWeaponUsed < WEAPONTYPE_LAST_WEAPONTYPE)
        return;
    float fOldHealth = pVictim->m_nHealth;
    damageResponse.m_bInstantKill = ComputeWillForceDeath(pVictim, damageResponse);
    AdjustPedDamage(pVictim);
    if (damageResponse.m_bInstantKill)
    {
        damageResponse.m_bKilled = true;
        damageResponse.m_fHealthLost = pVictim->m_nHealth;
        pVictim->m_nHealth = 0.0f;
    }
    else if (m_eWeaponUsed == WEAPONTYPE_FALL && m_bJumpedOutOfMovingCar)
    {
        damageResponse.m_bKilled = false;
        pVictim->m_nHealth = MAX(pVictim->m_nHealth - m_fRawDamage, 5.0f);
        damageResponse.m_fHealthLost = fOldHealth - pVictim->m_nHealth;
        if (bTriggerPainAudio)
            pVictim->Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, 0, 0, 0);
    }
    else if (pVictim->m_nHealth - m_fRawDamage < 1.0f)
    {
        damageResponse.m_bKilled = true;
        damageResponse.m_fHealthLost = pVictim->m_nHealth;
        pVictim->m_nHealth = 0.0f;
    }
    else
    {
        damageResponse.m_bKilled = false;
        damageResponse.m_fHealthLost = m_fRawDamage;
        pVictim->m_nHealth -= m_fRawDamage;
        if (bTriggerPainAudio)
        {
            if (m_eWeaponUsed == WEAPONTYPE_DROWNING)
                pVictim->Say(CONTEXT_GLOBAL_PAIN_CJ_DROWNING, 0, 1.0f, 0, 0, 0);
            else
            {
                if (pVictim == FindPlayerPed(-1))
                    CHaptics::PlayEffect(2, HAPTIC_EFFECT_PLAYER_PAIN);
                if (m_fRawDamage < 5.0f && pVictim->m_nHealth > 10.0f)
                    pVictim->Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, 0, 0, 0);
                else
                    pVictim->Say(CONTEXT_GLOBAL_PAIN_HIGH, 0, 1.0f, 0, 0, 0);
            }
        }
    }
}

bool CPedDamageResponseCalculator::ComputeWillForceDeath(CPed *pVictim, CPedDamageResponse &damageResponse)
{
    bool bWillForceDeath = false;
    if (pVictim->m_nPedFlags.bNoCriticalHits)
        return false;
    switch (m_eWeaponUsed)
    {
    case WEAPONTYPE_KATANA:
        if (m_pInflictor && m_pInflictor->GetIsTypePed() && ((CPed *)m_pInflictor)->IsPlayer())
        {
            CPed *pPed = (CPed *)m_pInflictor;
            if (pPed->GetPedIntelligence()->GetTaskFighting() &&
                pPed->GetPedIntelligence()->GetTaskFighting()->GetCurrentCombo() == MCOMBO_SWORD &&
                ((pPed->GetPedIntelligence()->GetTaskFighting()->GetCurrentMove() == MATTACK_3 &&
                  (CGeneral::GetRandomNumber() & 1)) ||
                 !(CGeneral::GetRandomNumber() & 7)))
                bWillForceDeath = true;
        }
        break;
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
    case WEAPONTYPE_DESERT_EAGLE:
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
    case WEAPONTYPE_MICRO_UZI:
    case WEAPONTYPE_MP5:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_TEC9:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_MINIGUN:
    case WEAPONTYPE_UZI_DRIVEBY:
    {
        int nExpHitChance;
        if (pVictim->IsPlayer() || pVictim->m_nPedFlags.bNoCriticalHits)
            nExpHitChance = 1;
        else if (m_eWeaponUsed == WEAPONTYPE_COUNTRYRIFLE || m_eWeaponUsed == WEAPONTYPE_SNIPERRIFLE)
            nExpHitChance = 0;
        else
            nExpHitChance = CGeneral::GetRandomNumber() & 7;
        if ((pVictim->m_nPedFlags.bInVehicle && pVictim->m_pMyVehicle && !pVictim->IsPlayer() &&
             !pVictim->m_nPedFlags.bNoCriticalHits) ||
            ((!(pVictim->IsPlayer()) &&
              (m_pInflictor && m_pInflictor->GetIsTypePed() && ((CPed *)m_pInflictor)->IsPlayer())) &&
             (((CPed *)m_pInflictor)->GetPlayerData()->m_nTargetBone == BONETAG_HEAD ||
              ((CPed *)m_pInflictor)->GetPlayerData()->m_bFreeAiming || nExpHitChance == 0)) ||
            nExpHitChance == 0)
            return m_eHitZone == PED_SPHERE_HEAD;
        break;
    }
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_ROCKETLAUNCHER:
    case WEAPONTYPE_ROCKETLAUNCHER_HS:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
    case WEAPONTYPE_EXPLOSION:
        if (CLocalisation::KillPeds() && !pVictim->IsPlayer() && !pVictim->m_nPedFlags.bInVehicle &&
            m_fRawDamage + 1.0f > pVictim->m_nHealth)
            bWillForceDeath = true;
        break;
    default:
        break;
    }
    return bWillForceDeath;
}

bool CPedDamageResponseCalculator::IsBleedingWeapon(CPed *pVictim)
{
    if (pVictim->IsPlayer())
        return false;
    switch (m_eWeaponUsed)
    {
    case WEAPONTYPE_KNIFE:
    case WEAPONTYPE_KATANA:
    case WEAPONTYPE_CHAINSAW:
        return true;
    default:
        return false;
    }
}

// The DWARF's tweak constants (Events.cpp:2153-2157): ComputeDamageAnim's knock-down health and the player's hit-anim
// breaks (ms)
static TweakFloat PEDHEALTH_KNOCKDOWN = 15.0f;
static TweakFloat PLAYERPED_KNOCKDOWN_BASIC = 10.0f;
static TweakFloat PLAYERPED_KNOCKDOWN_EXTRA = 10.0f;
static TweakFloat PLAYERPED_HITBREAK_SHORT = 1500.0f;
static TweakFloat PLAYERPED_HITBREAK_LONG = 2500.0f;

CEventDamage::CEventDamage(CEntity *pInflictor, const uint32 nTime, const eWeaponType eWeaponUsed,
                           const ePedPieceTypes eHitZone, const uint8 iPedHitDir, const bool bJumpedOutOfMovingCar,
                           const bool bDamagedInVehicle)
    : CEventEditableResponse(),
      m_pInflictor(pInflictor),
      m_nDamageTime(nTime),
      m_eWeaponUsed(eWeaponUsed),
      m_eHitZone(eHitZone),
      m_iPedHitDir(iPedHitDir),
      m_bJumpedOutOfMovingCar(bJumpedOutOfMovingCar),
      m_bFallDown(false),
      m_bAnimAdded(false),
      m_nAnimGroup(ANIM_STD_PED),
      m_nAnimId(ANIM_STD_NUM),  // no damage anim chosen yet
      m_fAnimBlendSpeed(8.0f),
      m_fAnimPlaySpeed(1.0f),
      m_bWitnessedInVehicle(bDamagedInVehicle),
      m_bStealthMode(false)
{
    if (m_pInflictor)
        REGREF(m_pInflictor, &m_pInflictor);
    m_bWitnessedInVehicle = true;  // overrides bDamagedInVehicle's value from the initialiser list
}

CEventDamage::~CEventDamage()
{
    if (m_pInflictor)
        m_pInflictor->CleanUpOldReference(&m_pInflictor);
}

CEventDamage::CEventDamage(const CEventDamage &src)
{
    From(src);
}

CEvent *CEventDamage::CloneEditable() const
{
    CEventDamage *pEvent = new CEventDamage(*this);
    pEvent->m_nAnimId = m_nAnimId;
    pEvent->m_bStealthMode = m_bStealthMode;
    return pEvent;
}

CEventDamage &CEventDamage::operator=(const CEventDamage &src)
{
    From(src);
    return *this;
}

void CEventDamage::From(const CEventDamage &src)
{
    m_pInflictor = src.m_pInflictor;
    if (m_pInflictor)
        REGREF(m_pInflictor, &m_pInflictor);
    m_nDamageTime = src.m_nDamageTime;
    m_eWeaponUsed = src.m_eWeaponUsed;
    m_eHitZone = src.m_eHitZone;
    m_iPedHitDir = src.m_iPedHitDir;
    m_bJumpedOutOfMovingCar = src.m_bJumpedOutOfMovingCar;
    m_pedDamageResponse = src.m_pedDamageResponse;
    m_nAnimGroup = src.m_nAnimGroup;
    m_nAnimId = src.m_nAnimId;
    m_fAnimBlendSpeed = src.m_fAnimBlendSpeed;
    m_fAnimPlaySpeed = src.m_fAnimPlaySpeed;
    m_bAnimAdded = src.m_bAnimAdded;
    m_bFallDown = src.m_bFallDown;
    m_bWitnessedInVehicle = src.m_bWitnessedInVehicle;
    m_bStealthMode = src.m_bStealthMode;
}

CEntity *CEventDamage::GetSourceEntity() const
{
    if (!m_pInflictor)
        return NULL;
    if (m_pInflictor->GetType() == ENTITY_TYPE_VEHICLE && ((CVehicle *)m_pInflictor)->pDriver)
        return ((CVehicle *)m_pInflictor)->pDriver;
    return m_pInflictor;
}

bool CEventDamage::IsCriminalEvent() const
{
    if (m_pInflictor)
    {
        if (m_pInflictor->GetType() == ENTITY_TYPE_PED && ((CPed *)m_pInflictor)->IsPlayer())
            return true;
        if (m_pInflictor->GetType() == ENTITY_TYPE_VEHICLE && ((CVehicle *)m_pInflictor)->pDriver == FindPlayerPed(-1))
            return true;
    }
    return false;
}

void CEventDamage::ReportCriminalEvent(CPed *pPed) const
{
    if (IsCriminalEvent() && m_pInflictor)
    {
        bool bPoliceDontCare = CPedType::PoliceDontCareAboutCrimesAgainstPedType(pPed->GetPedType());
        // melee weapons are a hit, other hand weapons up to the spray can a shooting, and vehicles a run-over
        if (m_eWeaponUsed <= WEAPONTYPE_CHAINSAW)
        {
            if (pPed->GetPedType() == PEDTYPE_COP)
                FindPlayerWanted(-1)->RegisterCrime(CRIME_HIT_COP, m_pInflictor->GetPosition(), (u_native)pPed,
                                                    bPoliceDontCare);
            else
                FindPlayerWanted(-1)->RegisterCrime(CRIME_HIT_PED, m_pInflictor->GetPosition(), (u_native)pPed,
                                                    bPoliceDontCare);
        }
        else if (m_eWeaponUsed <= WEAPONTYPE_SPRAYCAN)
        {
            if (pPed->GetPedType() == PEDTYPE_COP)
                FindPlayerWanted(-1)->RegisterCrime(CRIME_SHOOT_COP, m_pInflictor->GetPosition(), (u_native)pPed,
                                                    bPoliceDontCare);
            else
                FindPlayerWanted(-1)->RegisterCrime(CRIME_SHOOT_PED, m_pInflictor->GetPosition(), (u_native)pPed,
                                                    bPoliceDontCare);
        }
        else if (m_eWeaponUsed == WEAPONTYPE_RAMMEDBYCAR || m_eWeaponUsed == WEAPONTYPE_RUNOVERBYCAR)
        {
            if (pPed->GetPedType() == PEDTYPE_COP)
                FindPlayerWanted(-1)->RegisterCrime(CRIME_RUNOVER_COP, m_pInflictor->GetPosition(), (u_native)pPed,
                                                    bPoliceDontCare);
            else
                FindPlayerWanted(-1)->RegisterCrime(CRIME_RUNOVER_PED, m_pInflictor->GetPosition(), (u_native)pPed,
                                                    bPoliceDontCare);
        }
    }
}

bool CEventDamage::DoInformVehicleOccupants(CPed *pPed) const
{
    return GetSourceEntity() && m_eWeaponUsed != WEAPONTYPE_DROWNING;
}

bool CEventDamage::AffectsPed(CPed *pPed) const
{
    if (m_pedDamageResponse.m_bDamageCalculated && !m_pedDamageResponse.m_bAffectsPed)
        return true;
    if (!pPed->IsAlive())
        return false;
    if (FindPlayerPed(-1) == pPed && !FindPlayerPed(-1)->GetPlayerData()->bCanBeDamaged)
        return false;
    if (m_eWeaponUsed == WEAPONTYPE_DROWNING && !pPed->m_nPedFlags.bDrownsInWater)
        return false;
    if (pPed == FindPlayerPed(-1) && m_pInflictor && m_pInflictor->GetIsTypePed() &&
        ((CPed *)m_pInflictor)->GetPedType() == PEDTYPE_GANG2 && m_eWeaponUsed >= WEAPONTYPE_GRENADE)
    {
        CTaskComplexKillPedOnFoot *pTask = (CTaskComplexKillPedOnFoot *)((CPed *)m_pInflictor)
                                               ->GetPedIntelligence()
                                               ->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
        if (!pTask || pTask->GetTargetPed() != pPed)
            return false;
    }
    if (pPed == FindPlayerPed(-1) && CWorld::Players[CWorld::PlayerInFocus].FireProof &&
        (m_eWeaponUsed == WEAPONTYPE_MOLOTOV || m_eWeaponUsed == WEAPONTYPE_FLAMETHROWER))
        return false;
    if (pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer && GetSourceEntity() != FindPlayerPed(-1) &&
        m_eWeaponUsed != WEAPONTYPE_EXPLOSION && m_eWeaponUsed != WEAPONTYPE_DROWNING && pPed->m_nHealth > 0.0f)
        return false;
    if (pPed->m_nPedFlags.bHasBulletProofVest &&
        CWeaponInfo::GetWeaponInfo(m_eWeaponUsed, WEAPONSKILL_STD)->GetWeaponFireType() == FIRETYPE_INSTANT_HIT &&
        (m_eHitZone == PED_SPHERE_CHEST || m_eHitZone == PED_SPHERE_MIDSECTION))
        return false;
    if (!m_bWitnessedFirstHand)
    {
        if (m_eWeaponUsed == WEAPONTYPE_PISTOL_SILENCED &&
            !(m_pInflictor && m_pInflictor->GetIsTypePed() && m_bWitnessedInVehicle && pPed->m_nPedFlags.bInVehicle))
            return false;
        if (m_pInflictor && m_pInflictor->GetType() == ENTITY_TYPE_PED &&
            ((CPed *)m_pInflictor)->GetPedIntelligence()->GetTaskActive() &&
            ((CPed *)m_pInflictor)->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
                CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
        {
            CVector vDiff;
            vDiff.FromSubtract(((CEntity *)m_pInflictor)->GetPosition(), pPed->GetPosition());
            // The DWARF lists fDist here (line 2433, before fLightLevel) with no location: a dead value, so the dot
            // product below is tested directly. Its initialiser is unconfirmed.
            const float fDist = vDiff.Magnitude();
            vDiff.Normalise();
            float fLightLevel = pPed->GetPedIntelligence()->CanSeeEntityWithLights(m_pInflictor, false);
            if (fLightLevel <= 0.0f)
                return false;
            if (DotProduct(pPed->GetMatrix().GetForward(), vDiff) < CPedAcquaintanceScanner::ms_fThresholdDotProduct)
                return false;
        }
    }
    if (m_pInflictor && m_pInflictor->GetIsTypePed() && !((CPed *)m_pInflictor)->IsPlayer())
    {
        if (CPedGroups::AreInSameGroup(pPed, (CPed *)m_pInflictor) && m_eWeaponUsed != WEAPONTYPE_EXPLOSION)
            return false;
    }
    bool bRespondsToWeapon = pPed->CanPhysicalBeDamaged(m_eWeaponUsed, NULL);
    if (m_eWeaponUsed == WEAPONTYPE_FALL)
    {
        if (pPed->m_nPhysicalFlags.bNotDamagedByCollisions || pPed->m_pAttachToEntity)
            return false;
        if (pPed->m_nHealth > 0.0f && pPed->GetPedIntelligence()->GetTaskJetPack())
            bRespondsToWeapon = false;
    }
    return bRespondsToWeapon;
}

bool CEventDamage::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    if (m_eWeaponUsed == WEAPONTYPE_PISTOL_SILENCED)
        return false;
    if (m_pInflictor && m_pInflictor->GetType() == ENTITY_TYPE_PED &&
        ((CPed *)m_pInflictor)->GetPedIntelligence()->GetTaskActive() &&
        ((CPed *)m_pInflictor)->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
            CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
    {
        // a stealth kill only alerts the group if a member can see the killer (lit) in front of them
        bool bAccept = false;  // no location in the DWARF: unused, or folded into the returns
        int i;
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pPed = pPedGroup->GetGroupMembership()->GetMember(i);
            if (pPed)
            {
                CVector vDiff;
                vDiff.FromSubtract(((CEntity *)m_pInflictor)->GetPosition(), pPed->GetPosition());
                const float fDist = vDiff.Magnitude();  // dead, as in AffectsPed (no location in the DWARF)
                vDiff.Normalise();
                float fLightLevel = pPed->GetPedIntelligence()->CanSeeEntityWithLights(m_pInflictor, false);
                if (fLightLevel > 0.0f && DotProduct(pPed->GetMatrix().GetForward(), vDiff) >
                                              CPedAcquaintanceScanner::ms_fThresholdDotProduct)
                    return true;
            }
        }
        return false;
    }
    return true;
}

// A fatal hit overrides being in water, on fire or knocked off a bike; damage from the player overrides damage from
// anyone else (and the player's own earlier damage when this hit kills); other damage overrides damage from another
// source; the rest by priority.
bool CEventDamage::TakesPriorityOver(const CEvent &otherEvent) const
{
    if (otherEvent.GetEventType() == CEventTypes::EVENT_IN_WATER && HasKilledPed())
        return true;
    if (otherEvent.GetEventType() == CEventTypes::EVENT_ON_FIRE && HasKilledPed())
        return true;
    if (otherEvent.GetEventType() == CEventTypes::EVENT_KNOCK_OFF_BIKE && HasKilledPed())
        return true;
    if (m_pInflictor && m_pInflictor->GetIsTypePed() && ((CPed *)m_pInflictor)->IsPlayer() &&
        otherEvent.GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        // the player's damage beats another source's, or the same source's unless this one killed
        const CEntity *pOtherEventSource = otherEvent.GetSourceEntity();
        if (pOtherEventSource != m_pInflictor)
            return true;
        if (HasKilledPed())
            return true;
    }
    else if (otherEvent.GetEventType() == CEventTypes::EVENT_DAMAGE &&
             GetSourceEntity() != otherEvent.GetSourceEntity())
        return true;
    return CEvent::TakesPriorityOver(otherEvent);
}

bool CEventDamage::IsSameEventForAI(CEventDamage *pOther)
{
    if (m_pInflictor == pOther->GetInflictor() && m_eWeaponUsed == pOther->GetWeaponUsed())
        return true;
    return false;
}

void CEventDamage::ProcessDamage(CPed *pPed) const
{
    int iBodyPartToRemove = 0;
    ComputeBodyPartToRemove(iBodyPartToRemove);
    if (iBodyPartToRemove)
        pPed->RemoveBodyPart(iBodyPartToRemove, m_iPedHitDir);
}

void CEventDamage::ComputeBodyPartToRemove(int &iBodyPartToRemove) const
{
    iBodyPartToRemove = 0;
    switch (m_eWeaponUsed)
    {
    case WEAPONTYPE_UNARMED:
    case WEAPONTYPE_BRASSKNUCKLE:
    case WEAPONTYPE_GOLFCLUB:
    case WEAPONTYPE_NIGHTSTICK:
    case WEAPONTYPE_KNIFE:
    case WEAPONTYPE_BASEBALLBAT:
    case WEAPONTYPE_SHOVEL:
    case WEAPONTYPE_POOL_CUE:
    case WEAPONTYPE_KATANA:
    case WEAPONTYPE_CHAINSAW:
    case WEAPONTYPE_DILDO1:
    case WEAPONTYPE_DILDO2:
    case WEAPONTYPE_VIBE1:
    case WEAPONTYPE_VIBE2:
    case WEAPONTYPE_FLOWERS:
    case WEAPONTYPE_CANE:
    case WEAPONTYPE_PARACHUTE:
        if (m_pedDamageResponse.m_bInstantKill)
            iBodyPartToRemove = PED_HEAD;
        break;
    // Empty cases (the line table leaves 11 lines more than the labels need here): SimplifyCFG drops them and moves
    // the last case (WEAPONTYPE_EXPLOSION) into their slot, which puts the inlined copy's switch lookup table first
    // in ProcessDamage's literal pool. The values are a guess (any value the switch sends to its default will do).
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
        break;
    case WEAPONTYPE_DESERT_EAGLE:
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_MINIGUN:
        if (m_pedDamageResponse.m_bInstantKill)
        {
            switch (m_eHitZone)
            {
            case PED_SPHERE_UPPERARM_L:
                iBodyPartToRemove = PED_UPPERARML;
                break;
            case PED_SPHERE_UPPERARM_R:
                iBodyPartToRemove = PED_UPPERARMR;
                break;
            case PED_SPHERE_LEG_L:
                iBodyPartToRemove = PED_UPPERLEGL;
                break;
            case PED_SPHERE_LEG_R:
                iBodyPartToRemove = PED_UPPERLEGR;
                break;
            case PED_SPHERE_HEAD:
                iBodyPartToRemove = PED_HEAD;
                break;
            default:
                break;
            }
        }
        break;
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_ROCKETLAUNCHER:
    case WEAPONTYPE_ROCKETLAUNCHER_HS:
    case WEAPONTYPE_EXPLOSION:
        if (m_pedDamageResponse.m_bInstantKill)
        {
            int bodyParts[5] = {PED_UPPERARML, PED_UPPERLEGR, PED_HEAD, PED_UPPERARMR, PED_UPPERLEGL};
            iBodyPartToRemove = bodyParts[CGeneral::GetRandomNumberInRange(0, 5)];
        }
        break;
    default:
        break;
    }
}

void CEventDamage::ComputeHeadShot(bool &bHeadShot) const
{
    bHeadShot = false;
    switch (m_eWeaponUsed)
    {
    case WEAPONTYPE_UNARMED:
    case WEAPONTYPE_BRASSKNUCKLE:
    case WEAPONTYPE_GOLFCLUB:
    case WEAPONTYPE_NIGHTSTICK:
    case WEAPONTYPE_KNIFE:
    case WEAPONTYPE_BASEBALLBAT:
    case WEAPONTYPE_SHOVEL:
    case WEAPONTYPE_POOL_CUE:
    case WEAPONTYPE_KATANA:
    case WEAPONTYPE_CHAINSAW:
    case WEAPONTYPE_DILDO1:
    case WEAPONTYPE_DILDO2:
    case WEAPONTYPE_VIBE1:
    case WEAPONTYPE_VIBE2:
    case WEAPONTYPE_FLOWERS:
    case WEAPONTYPE_CANE:
    case WEAPONTYPE_PARACHUTE:
        if (m_pedDamageResponse.m_bInstantKill)
            bHeadShot = true;
        break;
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
    case WEAPONTYPE_DESERT_EAGLE:
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
    case WEAPONTYPE_MICRO_UZI:
    case WEAPONTYPE_MP5:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_TEC9:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_MINIGUN:
    case WEAPONTYPE_UZI_DRIVEBY:
        if (m_pedDamageResponse.m_bInstantKill && m_eHitZone == PED_SPHERE_HEAD)
            bHeadShot = true;
        break;
    default:
        break;
    }
}

void CEventDamage::ComputeDeathAnim(CPed *pPed, bool bAtGenerateEventStage)
{
    float fKnockDownForce = 0.0f;
    m_nAnimGroup = ANIM_STD_PED;
    m_nAnimId = ANIM_STD_KO_FRONT;
    m_fAnimBlendSpeed = 4.0f;
    m_fAnimPlaySpeed = 1.0f;
    if (pPed->m_nPedFlags.bInVehicle)
    {
        m_nAnimId = ANIM_STD_NUM;
        return;
    }
    if (bAtGenerateEventStage == true && pPed->GetPedIntelligence()->GetTaskActive() &&
        !pPed->GetPedIntelligence()->GetTaskActive()->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, this))
    {
        m_nAnimId = ANIM_STD_NUM;
        return;
    }
    if (m_eWeaponUsed == WEAPONTYPE_DROWNING)
    {
        m_nAnimId = ANIM_STD_DROWN;
        return;
    }
    if (pPed->m_nPhysicalFlags.bIsInWater && !pPed->GetIsStanding())
    {
        m_nAnimId = ANIM_STD_DROWN;
        return;
    }
    CTaskSimpleFight *pTaskFight = NULL;
    if (m_pInflictor && m_pInflictor->GetIsTypePed())
        pTaskFight = ((CPed *)m_pInflictor)->GetPedIntelligence()->GetTaskFighting();
    CVector vecHeadPos(0.0f, 0.0f, 0.0f);
    pPed->GetBonePosition(vecHeadPos, BONETAG_HEAD, false);  // the head bone (BONE_HEAD, not in the DWARF)
    if (vecHeadPos.z < pPed->GetPosition().z - 0.2f && pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
        (pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL ||
         pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP))
    {
        m_bFallDown = true;
        if (RpAnimBlendClumpGetFirstAssociation((RpClump *)pPed->m_pRwObject, ABA_FLAG_USER4))
            m_nAnimId = ANIM_STD_HIT_FLOOR_FRONT;
        else
            m_nAnimId = ANIM_STD_HIT_FLOOR;
        return;
    }
    if (m_iPedHitDir == 0 && pTaskFight && pTaskFight->GetHitFallFlagSet() &&
        pTaskFight->m_nComboSet >= MCOMBO_UNARMED_1 && pTaskFight->m_nCurrentMove < MATTACK_GROUND)
    {
        m_nAnimGroup = pTaskFight->GetAnimGroup();
        m_nAnimId = (AnimationId)(ANIM_MELEE_HIT_1 + pTaskFight->m_nCurrentMove);
        m_fAnimBlendSpeed = 16.0f;
        fKnockDownForce = 1.0f;
    }
    else
    {
        // m_iPedHitDir is the side the ped was hit from: 0 front, 1 left, 2 back, 3 right (the order of the
        // ANIM_STD_HIGHIMPACT_* anims it indexes). The melee and gun groups set their knock-down force and jump into
        // a shared block: in the original's line table the switch is at line 2870 and the melee block's first
        // statement at 2894, the lines these labels, assignments, gotos and the Melee label take.
        switch (m_eWeaponUsed)
        {
        case WEAPONTYPE_UNARMED:
        case WEAPONTYPE_BRASSKNUCKLE:
        case WEAPONTYPE_NIGHTSTICK:
        case WEAPONTYPE_CHAINSAW:
        case WEAPONTYPE_PARACHUTE:
            fKnockDownForce = 0.5f;
            goto Melee;
        case WEAPONTYPE_GOLFCLUB:
        case WEAPONTYPE_BASEBALLBAT:
        case WEAPONTYPE_SHOVEL:
        case WEAPONTYPE_POOL_CUE:
        case WEAPONTYPE_KATANA:
        case WEAPONTYPE_DILDO1:
            fKnockDownForce = 1.5f;
            goto Melee;
        case WEAPONTYPE_KNIFE:
        case WEAPONTYPE_DILDO2:
        case WEAPONTYPE_VIBE1:
        case WEAPONTYPE_VIBE2:
        case WEAPONTYPE_FLOWERS:
        case WEAPONTYPE_CANE:
        Melee:
            if (m_pedDamageResponse.m_bInstantKill)
            {
                m_nAnimId = ANIM_STD_KO_SHOT_FACE;
                fKnockDownForce = 0.0f;
            }
            else
            {
                switch (m_iPedHitDir)
                {
                case 0:
                    m_nAnimId = ANIM_STD_HIGHIMPACT_FRONT;
                    break;
                case 1:
                    m_nAnimId = ANIM_STD_HIGHIMPACT_LEFT;
                    break;
                case 2:
                    m_nAnimId = ANIM_STD_HIGHIMPACT_BACK;
                    break;
                case 3:
                    m_nAnimId = ANIM_STD_HIGHIMPACT_RIGHT;
                    break;
                }
            }
            if (m_pInflictor && m_pInflictor->GetIsTypePed() && ((CPed *)m_pInflictor)->GetPlayerData())
            {
                if (((CPed *)m_pInflictor)->GetPlayerData()->m_bAdrenaline)
                    fKnockDownForce *= 5.0f;
                else
                    fKnockDownForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_DAMAGE);
            }
            break;
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_ROCKETLAUNCHER:
        case WEAPONTYPE_ROCKETLAUNCHER_HS:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        case WEAPONTYPE_EXPLOSION:
            if (m_iPedHitDir <= 3)
                m_nAnimId = (AnimationId)(ANIM_STD_HIGHIMPACT_FRONT + m_iPedHitDir);
            break;
        case WEAPONTYPE_TEARGAS:
        case WEAPONTYPE_MOLOTOV:
        case WEAPONTYPE_FLAMETHROWER:
        case WEAPONTYPE_SPRAYCAN:
        case WEAPONTYPE_EXTINGUISHER:
            m_nAnimId = ANIM_STD_KO_FRONT;
            break;
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_MINIGUN:
            fKnockDownForce = 1.0f;
            // fall through: the original's shotgun block falls into the Desert Eagle's, which adds 1 to a value that is
            // 1 coming from the switch and 2 coming from the shotguns
        case WEAPONTYPE_DESERT_EAGLE:
            fKnockDownForce += 1.0f;
            goto Gun;
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
            fKnockDownForce = 0.5f;
            goto Gun;
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_UZI_DRIVEBY:
        Gun:
            if (m_pedDamageResponse.m_bInstantKill)
            {
                m_nAnimId = ANIM_STD_KO_FRONT;
                fKnockDownForce = 0.0f;
            }
            else if (fKnockDownForce > 0.0f)
            {
                if (m_iPedHitDir <= 3)
                    m_nAnimId = (AnimationId)(ANIM_STD_HIGHIMPACT_FRONT + m_iPedHitDir);
            }
            else
                m_nAnimId = ANIM_STD_KO_FRONT;
            break;
        case WEAPONTYPE_RAMMEDBYCAR:
        case WEAPONTYPE_RUNOVERBYCAR:
            switch (m_iPedHitDir)
            {
            case 0:
                if (m_eHitZone == PED_SPHERE_UPPERARM_L)
                    m_nAnimId = ANIM_STD_SPINFORWARD_LEFT;
                else if (m_eHitZone == PED_SPHERE_UPPERARM_R)
                    m_nAnimId = ANIM_STD_SPINFORWARD_RIGHT;
                else
                    m_nAnimId = ANIM_STD_HIGHIMPACT_BACK;
                break;
            case 1:
                m_nAnimId = ANIM_STD_HIGHIMPACT_LEFT;
                break;
            case 2:
                if (m_eHitZone == PED_SPHERE_UPPERARM_L)
                    m_nAnimId = ANIM_STD_SPINFORWARD_LEFT;
                else if (m_eHitZone == PED_SPHERE_UPPERARM_R)
                    m_nAnimId = ANIM_STD_SPINFORWARD_RIGHT;
                else
                    m_nAnimId = ANIM_STD_HIGHIMPACT_FRONT;
                break;
            case 3:
                m_nAnimId = ANIM_STD_HIGHIMPACT_RIGHT;
                break;
            }
            break;
        case WEAPONTYPE_DROWNING:
            m_nAnimId = ANIM_STD_DROWN;
            break;
        case WEAPONTYPE_FALL:
            m_nAnimId = ANIM_STD_KO_BACK;
            break;
        default:
            break;
        }
    }
    if (CCheat::IsCheatActive(CCheat::SUPERPUNCH_CHEAT) &&
        (m_eWeaponUsed == WEAPONTYPE_UNARMED || m_eWeaponUsed == WEAPONTYPE_BRASSKNUCKLE ||
         m_eWeaponUsed == WEAPONTYPE_PARACHUTE))
        fKnockDownForce *= 20.0f;
    if (fKnockDownForce > 0.0f && m_pInflictor)
    {
        CVector2D vec2DPedDist(m_pInflictor->GetPosition().x - pPed->GetPosition().x,
                               m_pInflictor->GetPosition().y - pPed->GetPosition().y);
        vec2DPedDist.Normalise();
        pPed->SetIsStanding(false);
        pPed->SetWasStanding(false);
        vec2DPedDist *= -5.0f * fKnockDownForce;
        pPed->ApplyMoveForce(CVector(vec2DPedDist.x, vec2DPedDist.y, 5.0f));
    }
}

void CEventDamage::ComputeDamageAnim(CPed *pPed, bool bAtGenerateEventStage)
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponUsed, WEAPONSKILL_STD);
        if ((pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE && m_eWeaponUsed != WEAPONTYPE_UNARMED &&
             m_eWeaponUsed != WEAPONTYPE_BRASSKNUCKLE && m_eWeaponUsed != WEAPONTYPE_PARACHUTE) ||
            pWeaponInfo->GetWeaponDamage() > 50)
            m_bFallDown = true;
        m_nAnimId = ANIM_STD_NUM;
        return;
    }
    eMoveState moveState = pPed->GetMoveState();
    bool bShotgun = false;
    if (m_eWeaponUsed == WEAPONTYPE_SPAS12_SHOTGUN || m_eWeaponUsed == WEAPONTYPE_SHOTGUN ||
        m_eWeaponUsed == WEAPONTYPE_SAWNOFF_SHOTGUN || m_eWeaponUsed == WEAPONTYPE_DESERT_EAGLE ||
        m_eWeaponUsed == WEAPONTYPE_COUNTRYRIFLE)
        bShotgun = true;
    if (pPed->m_nPedFlags.bUpperBodyDamageAnimsOnly)
        bShotgun = false;
    float fMeleeStrengthMult = 1.0f;
    float fMeleeKnockDownHealth = PEDHEALTH_KNOCKDOWN;
    float fApplyForceMult = 0.0f;
    CTaskSimpleFight *pTaskFight = NULL;
    CTaskSimpleUseGun *pTaskUseGun = NULL;
    if (m_pInflictor && m_pInflictor->GetIsTypePed())
    {
        pTaskFight = ((CPed *)m_pInflictor)->GetPedIntelligence()->GetTaskFighting();
        if (!pTaskFight)
            pTaskUseGun = ((CPed *)m_pInflictor)->GetPedIntelligence()->GetTaskUseGun();
        if (((CPed *)m_pInflictor)->GetPlayerData())
        {
            if (((CPed *)m_pInflictor)->GetPlayerData()->m_bAdrenaline)
                fMeleeStrengthMult = 2.0f;
            else
            {
                fMeleeStrengthMult = 0.5f + 0.5f * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_DAMAGE);
                // which of the two is halved is unconfirmed (both are 10, folded to 15)
                fMeleeKnockDownHealth = PLAYERPED_KNOCKDOWN_EXTRA * 0.5f + PLAYERPED_KNOCKDOWN_BASIC;
            }
        }
    }
    CVector vecHeadPos(0.0f, 0.0f, 0.0f);
    pPed->GetBonePosition(vecHeadPos, BONETAG_HEAD, false);  // the head bone (BONE_HEAD, not in the DWARF)
    CTask *pTaskSimplest = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (vecHeadPos.z < pPed->GetPosition().z && !pPed->IsPlayer() && pTaskSimplest &&
        (pTaskSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL ||
         pTaskSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP))
    {
        m_bFallDown = true;
        if (RpAnimBlendClumpGetFirstAssociation((RpClump *)pPed->m_pRwObject, ABA_FLAG_USER4))
            m_nAnimId = ANIM_STD_HIT_FLOOR_FRONT;
        else
            m_nAnimId = ANIM_STD_HIT_FLOOR;
    }
    else if (m_eHitZone == PED_SPHERE_CHEST)
    {
        bool bWeaponKnockDown = false;
        if (pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_PISTOLWHIP)
        {
            if (m_iPedHitDir)
                bWeaponKnockDown = true;
            if (pPed->IsPlayer())
                bWeaponKnockDown = false;
        }
        else if (bShotgun && !pPed->IsPlayer())
            bWeaponKnockDown = true;
        if (pPed->m_nPedFlags.bUpperBodyDamageAnimsOnly || pPed->m_nPedFlags.bIsDucking || pPed->m_pAttachToEntity ||
            !bWeaponKnockDown || !m_pInflictor)
        {
            if (m_eWeaponUsed < WEAPONTYPE_CHAINSAW && pPed->m_nHealth < fMeleeKnockDownHealth)
            {
                m_bFallDown = true;
                fApplyForceMult = fMeleeStrengthMult * 5.0f;
            }
            else if (m_eWeaponUsed == WEAPONTYPE_FALL && m_pInflictor && m_pInflictor->GetIsTypeObject())
                m_bFallDown = true;
            else if (pTaskFight && pTaskFight->GetCurrentMove() == MATTACK_MOVING && !pPed->IsPlayer() &&
                     pPed->GetMoveState() > PEDMOVE_WALK)
                m_bFallDown = true;
        }
        else
        {
            m_bFallDown = true;
            fApplyForceMult = 5.0f;
        }
    }
    bool bDoFallForce = true;
    if (!m_bFallDown ||
        (m_iPedHitDir == 0 && pTaskFight && (pTaskFight->GetHitFallFlagSet() || pTaskFight->GetNoHitFallFlagSet())))
    {
        m_bFallDown = false;
        bDoFallForce = false;
        if (m_iPedHitDir == 0 && pTaskFight && pTaskFight->GetCurrentCombo() >= MCOMBO_UNARMED_1 &&
            pTaskFight->GetCurrentMove() < MATTACK_GROUND)
        {
            m_nAnimGroup = pTaskFight->GetAnimGroup();
            m_nAnimId = (AnimationId)(ANIM_MELEE_HIT_1 + pTaskFight->GetCurrentMove());
            m_fAnimBlendSpeed = 16.0f;
            if (pTaskFight->GetHitFallFlagSet())
                m_bFallDown = true;
        }
        else if (m_iPedHitDir == 0 && pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_PISTOLWHIP)
        {
            m_nAnimGroup = CTaskSimpleFight::m_aComboData[0].nAnimGroup;
            m_nAnimId = ANIM_MELEE_HIT_2;
            m_fAnimBlendSpeed = 16.0f;
        }
        else if (m_eWeaponUsed >= WEAPONTYPE_PISTOL && m_eWeaponUsed <= WEAPONTYPE_COUNTRYRIFLE &&
                 (!bShotgun || pPed->IsPlayer()) &&
                 ((pPed->IsPlayer() && (moveState > PEDMOVE_STILL || !bShotgun)) || moveState > PEDMOVE_STILL ||
                  pPed->m_nPedFlags.bIsDucking || pPed->m_nPedFlags.bUpperBodyDamageAnimsOnly))
        {
            m_nAnimGroup = ANIM_STD_PED;
            m_fAnimBlendSpeed = 8.0f;
            m_nAnimId = (AnimationId)(ANIM_STD_HITBYGUN_FRONT + m_iPedHitDir);
            if (pPed->IsPlayer())
            {
                if (CTimer::GetTimeInMilliseconds() > pPed->GetPlayerData()->m_nHitAnimDelayTimer &&
                    pPed->GetPedState() != PED_DRIVING)
                {
                    if (m_eWeaponUsed == WEAPONTYPE_M4)
                        pPed->GetPlayerData()->m_nHitAnimDelayTimer =
                            CTimer::GetTimeInMilliseconds() + PLAYERPED_HITBREAK_LONG;
                    else
                        pPed->GetPlayerData()->m_nHitAnimDelayTimer =
                            CTimer::GetTimeInMilliseconds() + PLAYERPED_HITBREAK_SHORT;
                }
                else
                    m_nAnimId = ANIM_STD_NUM;
            }
        }
        else
        {
            bool bSkipAnim = false;
            if (pPed->IsPlayer() && m_eWeaponUsed >= WEAPONTYPE_PISTOL)
            {
                if (CTimer::GetTimeInMilliseconds() <= pPed->GetPlayerData()->m_nHitAnimDelayTimer ||
                    pPed->GetPedState() == PED_DRIVING)
                {
                    m_nAnimId = ANIM_STD_NUM;
                    bSkipAnim = true;
                }
                else
                    pPed->GetPlayerData()->m_nHitAnimDelayTimer =
                        CTimer::GetTimeInMilliseconds() + PLAYERPED_HITBREAK_LONG;
            }
            if (!bSkipAnim)
            {
                if (m_eWeaponUsed >= WEAPONTYPE_PISTOL && m_eWeaponUsed <= WEAPONTYPE_LAST_WEAPONTYPE)
                {
                    AnimationId currAnimId = (AnimationId)-1;
                    CEvent *pCurrEvent = pPed->GetPedIntelligence()->GetCurrentEvent();
                    if (pCurrEvent && pCurrEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
                        currAnimId = ((CEventDamage *)pCurrEvent)->m_nAnimId;
                    switch (m_eHitZone)
                    {
                    case PED_SPHERE_UPPERARM_L:
                        if (m_iPedHitDir == 2)
                            m_nAnimId = ANIM_STD_DAM_ARML_B;
                        else if (m_iPedHitDir == 1)
                            m_nAnimId = ANIM_STD_DAM_ARML_L;
                        else
                            m_nAnimId = ANIM_STD_DAM_ARML_F;
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_ARML_B + CGeneral::GetRandomNumberInRange(0, 3));
                        break;
                    case PED_SPHERE_UPPERARM_R:
                        if (m_iPedHitDir == 2)
                            m_nAnimId = ANIM_STD_DAM_ARMR_B;
                        else if (m_iPedHitDir == 3)
                            m_nAnimId = ANIM_STD_DAM_ARMR_R;
                        else
                            m_nAnimId = ANIM_STD_DAM_ARMR_F;
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_ARMR_B + CGeneral::GetRandomNumberInRange(0, 3));
                        break;
                    case PED_SPHERE_LEG_L:
                        if (m_iPedHitDir == 2)
                            m_nAnimId = ANIM_STD_DAM_LEGL_B;
                        else if (m_iPedHitDir == 1)
                            m_nAnimId = ANIM_STD_DAM_LEGL_L;
                        else
                            m_nAnimId = ANIM_STD_DAM_LEGL_F;
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_LEGL_B + CGeneral::GetRandomNumberInRange(0, 3));
                        break;
                    case PED_SPHERE_LEG_R:
                        if (m_iPedHitDir == 2)
                            m_nAnimId = ANIM_STD_DAM_LEGR_B;
                        else if (m_iPedHitDir == 3)
                            m_nAnimId = ANIM_STD_DAM_LEGR_R;
                        else
                            m_nAnimId = ANIM_STD_DAM_LEGR_F;
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_LEGR_B + CGeneral::GetRandomNumberInRange(0, 3));
                        break;
                    case PED_SPHERE_CHEST:
                    case PED_SPHERE_MIDSECTION:
                        switch (m_iPedHitDir)
                        {
                        case 0:
                            m_nAnimId = ANIM_STD_DAM_STOMACH_F;
                            break;
                        case 1:
                            m_nAnimId = ANIM_STD_DAM_STOMACH_L;
                            break;
                        case 2:
                            m_nAnimId = ANIM_STD_DAM_STOMACH_B;
                            break;
                        case 3:
                            m_nAnimId = ANIM_STD_DAM_STOMACH_R;
                            break;
                        }
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_STOMACH_B + CGeneral::GetRandomNumberInRange(0, 4));
                        break;
                    default:
                        m_nAnimId = (AnimationId)(ANIM_STD_HIT_FRONT + m_iPedHitDir);
                        break;
                    }
                }
                else
                {
                    m_nAnimId = (AnimationId)(ANIM_STD_HIT_FRONT + m_iPedHitDir);
                    if (m_iPedHitDir == 0 && GetDamageApplied() > 20.0f)
                        m_nAnimId = ANIM_STD_HIT_WALK;
                    else if (m_iPedHitDir == 2 && m_eWeaponUsed <= WEAPONTYPE_CANE)
                        m_nAnimId = ANIM_STD_HIT_BEHIND;
                }
            }
        }
    }
    if (bAtGenerateEventStage == true && pPed->GetPedIntelligence()->GetTaskActive() &&
        !pPed->GetPedIntelligence()->GetTaskActive()->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, this))
    {
        m_nAnimGroup = ANIM_STD_PED;
        m_nAnimId = ANIM_DOOR_OPENLEFT;
        m_bFallDown = false;
    }
    if (m_bFallDown && bDoFallForce)
    {
        m_nAnimId = (AnimationId)(ANIM_STD_HIGHIMPACT_FRONT + m_iPedHitDir);
        if (fApplyForceMult > 0.0f)
        {
            CVector2D vec2DPedDist(m_pInflictor->GetPosition().x - pPed->GetPosition().x,
                                   m_pInflictor->GetPosition().y - pPed->GetPosition().y);
            vec2DPedDist.Normalise();
            pPed->SetIsStanding(false);
            pPed->SetWasStanding(false);
            pPed->ApplyMoveForce(CVector(-fApplyForceMult * vec2DPedDist.x, -fApplyForceMult * vec2DPedDist.y, 5.0f));
        }
    }
}

CEventDeath::CEventDeath(const bool bHasDrowned)
{
    m_bHasDrowned = bHasDrowned;
    m_iTimeOfDeath = CTimer::GetTimeInMilliseconds();
}

CEventDeath::CEventDeath(const bool bHasDrowned, const int iTimeOfDeath)
{
    m_bHasDrowned = bHasDrowned;
    m_iTimeOfDeath = iTimeOfDeath;
}

bool CEventDeath::AffectsPed(CPed *pPed) const
{
    return true;
}

CEventDeath::~CEventDeath()
{
}

const float CEventDeadPed::ms_fNoticeDeadPedRange = 20.0f;
const float CEventDeadPed::ms_fNoticeStealthDeadPedRange = 8.0f;

CEventDeadPed::CEventDeadPed(CPed *pDeadPed, const bool bHasDrowned, const int iTimeOfDeath)
{
    m_pDeadPed = pDeadPed;
    m_bHasDrowned = bHasDrowned;
    m_iTimeOfDeath = iTimeOfDeath;
    if (m_pDeadPed)
        REGREF(m_pDeadPed, (CEntity **)&m_pDeadPed);
}

CEventDeadPed::~CEventDeadPed()
{
    if (m_pDeadPed)
        m_pDeadPed->CleanUpOldReference((CEntity **)&m_pDeadPed);
}

bool CEventDeadPed::AffectsPed(CPed *pPed) const
{
    if (!m_pDeadPed || m_pDeadPed == pPed)
        return false;
    if (!pPed->IsAlive())
        return false;
    if (g_ikChainMan.IsLooking(pPed) && g_ikChainMan.GetLookAtEntity(pPed) == m_pDeadPed)
        return false;
    if (m_pDeadPed->m_nPhysicalFlags.bIsInWater)
        return false;
    CVector vDiff;
    vDiff.FromSubtract(m_pDeadPed->GetPosition(), pPed->GetPosition());
    const float f2 = vDiff.MagnitudeSqr();
    if (m_pDeadPed->m_nPedFlags.bKilledByStealth)
    {
        const float fDot = DotProduct(vDiff, pPed->GetMatrix().GetForward());
        if (f2 > ms_fNoticeStealthDeadPedRange * ms_fNoticeStealthDeadPedRange || fDot < 0.0f)
            return false;
    }
    return f2 < ms_fNoticeDeadPedRange * ms_fNoticeDeadPedRange;
}

CEventGroupEvent::CEventGroupEvent(CPed *pDistressedPed, CEvent *pEvent)
{
    m_pDistressedPed = pDistressedPed;
    m_pEvent = pEvent;
    if (m_pDistressedPed)
        REGREF(m_pDistressedPed, (CEntity **)&m_pDistressedPed);
}

CEventGroupEvent::~CEventGroupEvent()
{
    TIDYREF(m_pDistressedPed, (CEntity **)&m_pDistressedPed);
    delete m_pEvent;
}

bool CEventGroupEvent::AffectsPed(CPed *pPed) const
{
    return false;
}

bool CEventGroupEvent::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    return pPedGroup->GetGroupMembership()->IsMember(m_pDistressedPed);
}

bool CEventGroupEvent::BaseEventTakesPriorityOverBaseEvent(const CEventGroupEvent &other) const
{
    const int iBaseEventType = m_pEvent->GetEventType();
    const bool bIsPlayerCommand = iBaseEventType == CEventTypes::EVENT_DRAGGED_OUT_CAR ||
                                  iBaseEventType == CEventTypes::EVENT_LEADER_ENTERED_CAR_AS_DRIVER ||
                                  iBaseEventType == CEventTypes::EVENT_LEADER_EXITED_CAR_AS_DRIVER ||
                                  iBaseEventType == CEventTypes::EVENT_LEADER_QUIT_ENTERING_CAR_AS_DRIVER ||
                                  iBaseEventType == CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP ||
                                  iBaseEventType == CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP_GATHER ||
                                  iBaseEventType == CEventTypes::EVENT_LEADER_ENTRY_EXIT;
    const int iOtherBaseEventType = other.m_pEvent->GetEventType();
    const bool bOtherIsPlayerCommand = iOtherBaseEventType == CEventTypes::EVENT_DRAGGED_OUT_CAR ||
                                       iOtherBaseEventType == CEventTypes::EVENT_LEADER_ENTERED_CAR_AS_DRIVER ||
                                       iOtherBaseEventType == CEventTypes::EVENT_LEADER_EXITED_CAR_AS_DRIVER ||
                                       iOtherBaseEventType == CEventTypes::EVENT_LEADER_QUIT_ENTERING_CAR_AS_DRIVER ||
                                       iOtherBaseEventType == CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP ||
                                       iOtherBaseEventType == CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP_GATHER ||
                                       iOtherBaseEventType == CEventTypes::EVENT_LEADER_ENTRY_EXIT;
    if (bIsPlayerCommand && !bOtherIsPlayerCommand)
        return true;
    if (bOtherIsPlayerCommand)
        return bIsPlayerCommand;
    return m_pEvent->TakesPriorityOver(*other.m_pEvent);
}

CEventPotentialGetRunOver::CEventPotentialGetRunOver(CVehicle *pThreatVehicle)
{
    m_pThreatVehicle = pThreatVehicle;
    if (m_pThreatVehicle)
        REGREF(m_pThreatVehicle, (CEntity **)&m_pThreatVehicle);
}

CEventPotentialGetRunOver::~CEventPotentialGetRunOver()
{
    if (m_pThreatVehicle)
        m_pThreatVehicle->CleanUpOldReference((CEntity **)&m_pThreatVehicle);
}

bool CEventPotentialGetRunOver::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (pPed->m_pAttachToEntity || pPed->m_nPedFlags.bInVehicle)
        return false;
    return m_pThreatVehicle && m_pThreatVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT;
}

CEventPotentialWalkIntoVehicle::CEventPotentialWalkIntoVehicle(CVehicle *pThreatVehicle, const int iMoveState)
{
    m_pThreatVehicle = pThreatVehicle;
    m_iMoveState = iMoveState;
    if (m_pThreatVehicle)
        REGREF(m_pThreatVehicle, (CEntity **)&m_pThreatVehicle);
}

CEventPotentialWalkIntoVehicle::~CEventPotentialWalkIntoVehicle()
{
    if (m_pThreatVehicle)
        m_pThreatVehicle->CleanUpOldReference((CEntity **)&m_pThreatVehicle);
}

bool CEventPotentialWalkIntoVehicle::AffectsPed(CPed *pPed) const
{
    CTask *pTaskEnterCar =
        pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
    CTask *pTaskSimplest = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (pPed->IsPlayer() && !pTaskEnterCar && !CTask::IsGoToTask(pTaskSimplest))
        return false;
    if (!pPed->IsAlive())
        return false;
    if (pPed->m_nPedFlags.bInVehicle)
        return false;
    if (m_iMoveState == PEDMOVE_STILL)
        return false;
    CTaskComplexWalkRoundCar *pTaskWalkRoundCar =
        (CTaskComplexWalkRoundCar *)pPed->GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_WALK_ROUND_CAR);
    if (pTaskWalkRoundCar)
    {
        if (pTaskWalkRoundCar->GetVehicle() == m_pThreatVehicle)
            return false;
        if ((m_pThreatVehicle->m_pVehicleBeingTowed &&
             m_pThreatVehicle->m_pVehicleBeingTowed == pTaskWalkRoundCar->GetVehicle()) ||
            (m_pThreatVehicle->m_pTowingVehicle &&
             m_pThreatVehicle->m_pTowingVehicle == pTaskWalkRoundCar->GetVehicle()))
        {
            int dir = pTaskWalkRoundCar->GetDirectionGoingRoundCar();
            pTaskWalkRoundCar->SetNewVehicle(m_pThreatVehicle, dir);
        }
        return false;
    }
    if (pPed->m_pAttachToEntity)
        return false;
    if (!m_pThreatVehicle)
        return false;
    if (m_pThreatVehicle->GetVehicleType() == VEHICLE_TYPE_NONE ||
        m_pThreatVehicle->GetVehicleType() == VEHICLE_TYPE_NOT_USED ||
        m_pThreatVehicle->GetVehicleType() == VEHICLE_TYPE_FAKE_PLANE)
        return false;
    bool bTestTargetSide = false;
    CVector vTarget;
    if (pTaskSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        vTarget = ((CTaskSimpleGoToPoint *)pTaskSimplest)->m_vTarget;
        bTestTargetSide = true;
    }
    if (pTaskEnterCar)
    {
        if (m_pThreatVehicle == ((CTaskComplexEnterCar *)pTaskEnterCar)->GetTargetVehicle() &&
            m_pThreatVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
            return false;
        vTarget = ((CTaskComplexEnterCar *)pTaskEnterCar)->GetTargetPos();
        bTestTargetSide = true;
    }
    if (bTestTargetSide)
    {
        CVector vClosestSurfacePoint;
        CPedGeometryAnalyser::ComputeClosestSurfacePoint(*pPed, *m_pThreatVehicle, vClosestSurfacePoint);
        const int iCurrentSide = CPedGeometryAnalyser::ComputeEntityHitSide(vClosestSurfacePoint, *m_pThreatVehicle);
        const int iTargetSide = CPedGeometryAnalyser::ComputeEntityHitSide(vTarget, *m_pThreatVehicle);
        if (iCurrentSide == iTargetSide)
            return false;
    }
    return true;
}

bool CEventPotentialWalkIntoVehicle::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

CEventPotentialWalkIntoObject::CEventPotentialWalkIntoObject(CObject *pObject, const int iMoveState)
{
    m_pObject = pObject;
    m_iMoveState = iMoveState;
    if (m_pObject)
        REGREF(m_pObject, (CEntity **)&m_pObject);
}

CEventPotentialWalkIntoObject::~CEventPotentialWalkIntoObject()
{
    if (m_pObject)
        m_pObject->CleanUpOldReference((CEntity **)&m_pObject);
}

bool CEventPotentialWalkIntoObject::AffectsPed(CPed *pPed) const
{
    if (pPed->IsPlayer() || !pPed->IsAlive())
        return false;
    if (!m_pObject || m_iMoveState == PEDMOVE_STILL)
        return false;
    if (pPed->m_pAttachToEntity)
        return false;
    if (m_pObject->m_pAttachToEntity == pPed)
        return false;
    if (m_pObject->m_nPhysicalFlags.bDoorPhysics)
        return false;
    // a flat or empty collision box isn't worth walking round
    const CVector &vMin = CModelInfo::GetColModel(m_pObject->GetModelIndex()).GetBoundBoxMin();
    const CVector &vMax = CModelInfo::GetColModel(m_pObject->GetModelIndex()).GetBoundBoxMax();
    if (vMax.x - vMin.x < 0.01f || vMax.y - vMin.y < 0.01f || vMax.z - vMin.z < 0.01f)
        return false;
    const CTask *pTask = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTask)
    {
        if (pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_ENTITY)
        {
            const CTaskComplexAvoidEntity *pTaskAvoidEntity = (const CTaskComplexAvoidEntity *)pTask;
            if (pTaskAvoidEntity->GetEntity() == m_pObject)
                return false;
        }
        if (pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WALK_ROUND_OBJECT)
        {
            const CTaskComplexWalkRoundObject *pTaskWalkRoundObject = (const CTaskComplexWalkRoundObject *)pTask;
            if (pTaskWalkRoundObject->GetObject() == m_pObject)
                return false;
        }
    }
    return true;
}

bool CEventPotentialWalkIntoObject::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

CEventPotentialWalkIntoPed::CEventPotentialWalkIntoPed(CPed *pOtherPed, const CVector &vTarget, const int iMoveState)
{
    m_vTarget = vTarget;
    m_pOtherPed = pOtherPed;
    m_iMoveState = iMoveState;
    REGREF(m_pOtherPed, (CEntity **)&m_pOtherPed);
}

CEventPotentialWalkIntoPed::~CEventPotentialWalkIntoPed()
{
    if (m_pOtherPed)
        m_pOtherPed->CleanUpOldReference((CEntity **)&m_pOtherPed);
}

bool CEventPotentialWalkIntoPed::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (!m_pOtherPed || m_iMoveState == PEDMOVE_STILL)
        return false;
    CTask *pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_DEAL);
    if (!pTask)
        pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
    if (!pTask)
        pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_GREET);
    if (pTask)
    {
        CTask *pTask2 = m_pOtherPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_DEAL);
        if (!pTask2)
            pTask2 = m_pOtherPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
        if (!pTask2)
            pTask2 = m_pOtherPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_GREET);
        if (pTask2 && pTask->GetTaskType() == pTask2->GetTaskType())
            return false;
    }
    pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_FOLLOW_PED_FOOTSTEPS);
    if (pTask && ((CTaskComplexFollowPedFootsteps *)pTask)->GetTargetPed() == m_pOtherPed)
        return false;
    const CTask *killTask = pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
    if (killTask && ((CTaskComplexKillPedOnFoot *)killTask)->GetTargetPed() == m_pOtherPed)
        return false;
    pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (pTask == NULL || !CTask::IsGoToTask(pTask))
        return false;
    return true;
}

bool CEventPotentialWalkIntoPed::TakesPriorityOver(const CEvent &otherEvent) const
{
    if (CEventHandler::IsTemporaryEvent(otherEvent))
        return true;
    return CEvent::TakesPriorityOver(otherEvent);
}

CEventVehicleHitAndRun::CEventVehicleHitAndRun(CPed *pKnockedDownPed, CVehicle *pInflictor)
{
    m_pKnockedDownPed = pKnockedDownPed;
    m_pInflictor = pInflictor;
    REGREF(m_pInflictor, (CEntity **)&m_pInflictor);
    REGREF(m_pKnockedDownPed, (CEntity **)&m_pKnockedDownPed);
}

CEventVehicleHitAndRun::~CEventVehicleHitAndRun()
{
    TIDYREF(m_pInflictor, (CEntity **)&m_pInflictor);
    if (m_pKnockedDownPed)
        m_pKnockedDownPed->CleanUpOldReference((CEntity **)&m_pKnockedDownPed);
}

CEventPedEnteredMyVehicle::CEventPedEnteredMyVehicle(const CPed *pPedThatEnteredVehicle, const CVehicle *pVehicle,
                                                     const int iTargetDoor)
{
    m_pPedThatEnteredVehicle = (CPed *)pPedThatEnteredVehicle;
    m_pVehicle = (CVehicle *)pVehicle;
    m_iTargetDoor = iTargetDoor;
    REGREF(m_pPedThatEnteredVehicle, (CEntity **)&m_pPedThatEnteredVehicle);
    REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CEventPedEnteredMyVehicle::~CEventPedEnteredMyVehicle()
{
    TIDYREF(m_pPedThatEnteredVehicle, (CEntity **)&m_pPedThatEnteredVehicle);
    if (m_pVehicle)
        m_pVehicle->CleanUpOldReference((CEntity **)&m_pVehicle);
}

bool CEventPedEnteredMyVehicle::AffectsPed(CPed *pPed) const
{
    if (pPed->IsAlive() && pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle == m_pVehicle)
        return m_pPedThatEnteredVehicle != NULL;
    return false;
}

CEventRevived::CEventRevived()
{
}

CEventRevived::~CEventRevived()
{
}

bool CEventRevived::AffectsPed(CPed *pPed) const
{
    if (pPed->GetCharCreatedBy() == MISSION_CHAR)
        return false;
    return !pPed->IsAlive();
}

CEventChatPartner::CEventChatPartner(const bool bIsLeader, CPed *pOtherPed)
{
    m_bIsLeader = bIsLeader;
    m_pOtherPed = pOtherPed;
    if (m_pOtherPed)
        REGREF(m_pOtherPed, (CEntity **)&m_pOtherPed);
}

CEventChatPartner::~CEventChatPartner()
{
    if (m_pOtherPed)
        m_pOtherPed->CleanUpOldReference((CEntity **)&m_pOtherPed);
}

bool CEventChatPartner::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive() && m_pOtherPed;
}

CEventSexyPed::CEventSexyPed(CPed *pSexyPed)
{
    m_pSexyPed = pSexyPed;
    if (m_pSexyPed)
        REGREF(m_pSexyPed, (CEntity **)&m_pSexyPed);
}

CEventSexyPed::~CEventSexyPed()
{
    if (m_pSexyPed)
        m_pSexyPed->CleanUpOldReference((CEntity **)&m_pSexyPed);
}

bool CEventSexyPed::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive() || !m_pSexyPed || !m_pSexyPed->IsAlive())
        return false;
    if (g_ikChainMan.IsLooking(pPed) && g_ikChainMan.GetLookAtEntity(pPed) == m_pSexyPed)
        return false;
    CTask *pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_DEAL);
    if (!pTask)
        pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
    if (!pTask)
        pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_GREET);
    if (pTask)
    {
        CTask *pTask2 = m_pSexyPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_DEAL);
        if (!pTask2)
            pTask2 = m_pSexyPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE);
        if (!pTask2)
            pTask2 = m_pSexyPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_PARTNER_GREET);
        if (pTask2 && pTask->GetTaskType() == pTask2->GetTaskType())
            return false;
    }
    return true;
}

CEventSexyVehicle::CEventSexyVehicle(CVehicle *pSexyVehicle)
{
    m_pSexyVehicle = pSexyVehicle;
    if (m_pSexyVehicle)
        REGREF(m_pSexyVehicle, (CEntity **)&m_pSexyVehicle);
}

CEventSexyVehicle::~CEventSexyVehicle()
{
    if (m_pSexyVehicle)
        m_pSexyVehicle->CleanUpOldReference((CEntity **)&m_pSexyVehicle);
}

bool CEventSexyVehicle::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive() && m_pSexyVehicle;
}

CEventPedToChase::CEventPedToChase(CPed *pPedToChase)
{
    m_pPedToChase = pPedToChase;
    if (m_pPedToChase)
        REGREF(m_pPedToChase, (CEntity **)&m_pPedToChase);
}

CEventPedToChase::~CEventPedToChase()
{
    if (m_pPedToChase)
        m_pPedToChase->CleanUpOldReference((CEntity **)&m_pPedToChase);
}

bool CEventPedToChase::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive();
}

CEventPedToFlee::CEventPedToFlee(CPed *pPedToFlee)
{
    m_pPedToFlee = pPedToFlee;
    if (m_pPedToFlee)
        REGREF(m_pPedToFlee, (CEntity **)&m_pPedToFlee);
}

CEventPedToFlee::~CEventPedToFlee()
{
    if (m_pPedToFlee)
        m_pPedToFlee->CleanUpOldReference((CEntity **)&m_pPedToFlee);
}

bool CEventPedToFlee::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive();
}

CEventAttractor::CEventAttractor(C2dEffect *pEffect, CEntity *pEntity, bool8 forceUse)
{
    m_pEffect = pEffect;
    m_pEntity = pEntity;
    m_forceUse = forceUse;
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);
}

CEventAttractor::~CEventAttractor()
{
    if (m_pEntity)
        m_pEntity->CleanUpOldReference(&m_pEntity);
}

bool CEventAttractor::IsEffectActive(const CEntity *pEntity, const C2dEffect *pEffect)
{
    bool b = false;
    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    int k;
    for (k = 0; k < pBaseModel->GetNum2dEffects(); k++)
    {
        const C2dEffect *p = pBaseModel->Get2dEffect(k);
        if (pEffect->m_type == ET_PEDQUEUE && p == pEffect)
        {
            b = true;
            break;
        }
    }
    return b;
}

bool CEventAttractor::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (GetEventType() == CEventTypes::EVENT_ATTRACTOR && !m_pEntity)
        return false;
    if (GetEventType() == CEventTypes::EVENT_ATTRACTOR && !IsEffectActive(m_pEntity, m_pEffect))
        return false;
    if (pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_BE_IN_COUPLE))
        return false;
    if (pPed->GetPedType() == PEDTYPE_COP && GetEventType() == CEventTypes::EVENT_ATTRACTOR)
    {
        if (FindPlayerWanted(-1)->m_WantedLevel)
            return false;
        if (m_pEffect->attr.q.m_type != QT_TRIGGER_SCRIPT)
            return false;
        if (!CPopulation::PedMICanBeCreatedAtThisAttractor(pPed->GetModelIndex(), m_pEffect->attr.q.m_scriptName))
            return false;
    }
    CTask *pTask = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTask && !m_forceUse && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_EFFECT)
        return false;
    if (m_pEffect->attr.q.m_type == QT_SHELTER && !CWeather::IsRaining())
        return false;
    if (m_forceUse)
        return true;
    if (CGeneral::GetRandomNumberInRange(0, 100) >= m_pEffect->attr.q.m_interest)
        return false;
    if (CGeneral::GetRandomNumberInRange(0, 100) < m_pEffect->attr.q.m_lookAt)
    {
        if (!g_ikChainMan.IsLooking(pPed))
        {
            int32 time = CGeneral::GetRandomNumberInRange(2000, 4000);
            CVector effectPos = m_pEntity->GetMatrix() * m_pEffect->m_posn;
            g_ikChainMan.LookAt("CEventAttractor", pPed, NULL, time, -1, &effectPos, false, IK_LOOK_AT_SPEED,
                                IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        }
        return false;
    }
    return true;
}

CEventVehicleToSteal::CEventVehicleToSteal(CVehicle *pVehicle)
{
    m_pVehicle = pVehicle;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CEventVehicleToSteal::~CEventVehicleToSteal()
{
    if (m_pVehicle)
        m_pVehicle->CleanUpOldReference((CEntity **)&m_pVehicle);
}

bool CEventVehicleToSteal::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive() || !m_pVehicle)
        return false;
    // not a car the player is already on his way to steal
    CVehicle *pNextVehicle = NULL;
    CTaskComplexEnterCarAsDriver *pTask =
        (CTaskComplexEnterCarAsDriver *)FindPlayerPed(-1)->GetPedIntelligence()->FindTaskPrimaryByType(
            CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
    if (pTask)
    {
        pNextVehicle = pTask->GetTargetVehicle();
    }
    if (pNextVehicle)
        return false;
    if (m_pVehicle == FindPlayerPed(-1)->m_pMyVehicle)
    {
        if (CTheScripts::IsPlayerOnAMission())
            return false;
        // 0x20: the player's controls are disabled by the script (the bit CPad::EnableControlsScript clears)
        if (CPad::GetPad(0)->DisablePlayerControls & 0x20)
            return false;
    }
    return pPed->GetPedType() == PEDTYPE_CRIMINAL && pPed->m_pMyVehicle != m_pVehicle ||
           pPed->GetPedType() == PEDTYPE_COP && m_pVehicle == pPed->m_pMyVehicle;
}

CEventAcquaintancePed::CEventAcquaintancePed(CPed *pAcquaintancePed)
{
    m_pAcquaintancePed = pAcquaintancePed;
    if (m_pAcquaintancePed)
        REGREF(m_pAcquaintancePed, (CEntity **)&m_pAcquaintancePed);
}

CEventAcquaintancePed::~CEventAcquaintancePed()
{
    if (m_pAcquaintancePed)
        m_pAcquaintancePed->CleanUpOldReference((CEntity **)&m_pAcquaintancePed);
}

bool CEventAcquaintancePed::TakesPriorityOver(const CEvent &otherEvent) const
{
    if (otherEvent.GetEventType() == GetEventType())
    {
        const CEventAcquaintancePed &otherAcquaintanceEvent = (const CEventAcquaintancePed &)otherEvent;
        const bool bIsPlayer = m_pAcquaintancePed && m_pAcquaintancePed->IsPlayer();
        const bool bIsOtherPlayer =
            otherAcquaintanceEvent.m_pAcquaintancePed && otherAcquaintanceEvent.m_pAcquaintancePed->IsPlayer();
        if (bIsPlayer && bIsOtherPlayer == false)
            return true;
        return false;
    }
    return CEvent::TakesPriorityOver(otherEvent);
}

bool CEventAcquaintancePed::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    if (!m_pAcquaintancePed)
        return false;
    if (pPedGroup->GetGroupMembership()->IsMember(m_pAcquaintancePed))
        return false;
    if ((GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_RESPECT ||
         GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_LIKE) &&
        m_pAcquaintancePed == pPedGroup->m_lastPedRespondedTo)
        return false;
    if (GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_RESPECT ||
        GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_LIKE)
    {
        if (pPedGroup->GetGroupMembership()->GetLeader() && pPedGroup->GetGroupMembership()->GetLeader()->IsPlayer())
            return false;
        if (CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(
                m_pAcquaintancePed))
            return false;
    }
    return true;
}

bool CEventAcquaintancePed::AffectsPed(CPed *pPed) const
{
    if (m_pAcquaintancePed && !pPed->m_pFire && pPed->IsAlive() && m_pAcquaintancePed->IsAlive())
        return !CPedGroups::AreInSameGroup(pPed, m_pAcquaintancePed);
    return false;
}

bool CEventAcquaintancePedHateBadlyLit::AffectsPed(CPed *pPed) const
{
    const bool b = CEventAcquaintancePed::AffectsPed(pPed);
    CEvent *pCurrentEvent;  // declared at function scope in the original's DWARF
    if (b)
    {
        pCurrentEvent = pPed->GetPedIntelligence()->GetCurrentEvent();
        if (pCurrentEvent && pCurrentEvent->GetEventType() == CEventTypes::EVENT_ACQUAINTANCE_PED_HATE_BADLY_LIT &&
            pCurrentEvent->GetSourceEntity() == GetSourceEntity())
        {
            CEventAcquaintancePedHateBadlyLit *pCurrentEventBadlyLit =
                (CEventAcquaintancePedHateBadlyLit *)pCurrentEvent;
            {
                const int dt = m_iTimeSpotted - pCurrentEventBadlyLit->m_iTimeSpotted;
                CVector w;
                w.FromSubtract(m_vTargetPosAtSpotTime, pCurrentEventBadlyLit->m_vTargetPosAtSpotTime);
                const float f2 = w.MagnitudeSqr();
                if (dt < 2000 || f2 < 1.0f)
                    return false;
            }
        }
    }
    return b;
}

bool CEventSeenCop::AffectsPed(CPed *pPed) const
{
    return CEventAcquaintancePed::AffectsPed(pPed);
}

CEventVehicleThreat::CEventVehicleThreat(CVehicle *pThreatVehicle)
{
    m_pThreatVehicle = pThreatVehicle;
    if (m_pThreatVehicle)
        REGREF(m_pThreatVehicle, (CEntity **)&m_pThreatVehicle);
}

CEventVehicleThreat::~CEventVehicleThreat()
{
    if (m_pThreatVehicle)
        m_pThreatVehicle->CleanUpOldReference((CEntity **)&m_pThreatVehicle);
}

bool CEventVehicleThreat::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive();
}

CEventKnockOffBike::CEventKnockOffBike()
{
    m_fCollisionImpulse = 0.0f;
    m_fPedDamage = 0.0f;
    m_nDownTime = 0;
    m_pDraggingPed = NULL;
    m_nDirn = 0;
    m_bWasDriver = false;
    m_eWeaponUsed = 0;
    m_nExitDoor = 0;
    m_pVehicle = NULL;
}

CEventKnockOffBike::CEventKnockOffBike(CVehicle *pVehicle, const CVector &vecSpeed, const CVector &vecNorm,
                                       float fImpulse, float fPedDamage, eWeaponType nWeaponType, int8 nDirn,
                                       const int nDownTime, CPed *pDraggingPed, const bool bWasDriver,
                                       const bool bForce)
{
    m_vecColSpeed = vecSpeed;
    m_vecColNormal = vecNorm;
    m_fCollisionImpulse = fImpulse;
    m_fPedDamage = fPedDamage;
    m_nDownTime = nDownTime;
    m_pDraggingPed = pDraggingPed;
    m_nDirn = nDirn;
    m_bWasDriver = bWasDriver;
    m_bForce = bForce;
    m_eWeaponUsed = nWeaponType;
    m_nExitDoor = 0;
    m_pVehicle = pVehicle;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
    if (m_pDraggingPed)
        REGREF(m_pDraggingPed, (CEntity **)&m_pDraggingPed);
}

CEventKnockOffBike::CEventKnockOffBike(const CEventKnockOffBike &src)
{
    From(src);
}

CEventKnockOffBike &CEventKnockOffBike::operator=(const CEventKnockOffBike &src)
{
    From(src);
    return *this;
}

void CEventKnockOffBike::From(const CEventKnockOffBike &src)
{
    m_pVehicle = src.m_pVehicle;
    m_vecColSpeed = src.m_vecColSpeed;
    m_vecColNormal = src.m_vecColNormal;
    m_fCollisionImpulse = src.m_fCollisionImpulse;
    m_fPedDamage = src.m_fPedDamage;
    m_eWeaponUsed = src.m_eWeaponUsed;
    m_nDirn = src.m_nDirn;
    m_nDownTime = src.m_nDownTime;
    m_pDraggingPed = src.m_pDraggingPed;
    m_bWasDriver = src.m_bWasDriver;
    m_nExitDoor = src.m_nExitDoor;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
    if (m_pDraggingPed)
        REGREF(m_pDraggingPed, (CEntity **)&m_pDraggingPed);
}

CEventKnockOffBike::~CEventKnockOffBike()
{
    TIDYREF(m_pVehicle, (CEntity **)&m_pVehicle);
    if (m_pDraggingPed)
        m_pDraggingPed->CleanUpOldReference((CEntity **)&m_pDraggingPed);
}

bool CEventKnockOffBike::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (m_pVehicle && m_pVehicle->GetStatus() == STATUS_GHOST)
        return false;
    if (pPed->m_nPedFlags.CantBeKnockedOffBike == KNOCKOFFBIKE_NEVER && !m_bForce)
        return false;
    if (!m_pVehicle)
        return false;
    if (m_pVehicle->pDriver != pPed)
    {
        if (!(m_pVehicle->pPassengers[0] == pPed || m_pVehicle->pPassengers[1] == pPed ||
              m_pVehicle->pPassengers[2] == pPed))
            return false;
    }
    else
        m_bWasDriver = true;
    return true;
}

void CEventKnockOffBike::SetPedOutCar(CPed *pPed)
{
    m_nExitDoor = CAR_DOOR_LF;
    if (m_pVehicle->pDriver == pPed)
        m_nExitDoor = CAR_DOOR_LF;
    else if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        m_nExitDoor = CAR_DOOR_LR;
    else if (m_pVehicle->pPassengers[0] == pPed)
        m_nExitDoor = CAR_DOOR_RF;
    else if (m_pVehicle->pPassengers[1] == pPed)
        m_nExitDoor = CAR_DOOR_LR;
    else if (m_pVehicle->pPassengers[2] == pPed)
        m_nExitDoor = CAR_DOOR_RR;
    CTaskSimpleCarSetPedOut taskSetPedOut(m_pVehicle, m_nExitDoor, true);
    taskSetPedOut.SetKnockedOffBike();
    taskSetPedOut.ProcessPed(pPed);
    CCarEnterExit::RemoveCarSitAnim(*pPed);
}

// The DWARF's tweak constants (Events.cpp:5306-5316): the push a ped knocked off a bike gets from a fall or a ramming
static TweakFloat FALL_FORCE_MULT = -0.3f;
static TweakFloat FALL_FORCE_Z_MIN = 3.0f;
static TweakFloat FALL_FORCE_Z_MAX = 5.0f;

static TweakFloat RAMMED_FORCE_MULT = -0.3f;
static TweakFloat RAMMED_FORCE_Z_MIN = 3.0f;
static TweakFloat RAMMED_FORCE_Z_MAX = 5.0f;

static TweakFloat RAMMED_FORCE_MULT_BMX = -0.2f;
static TweakFloat RAMMED_FORCE_Z_MIN_BMX = 3.0f;
static TweakFloat RAMMED_FORCE_Z_MAX_BMX = 6.0f;

AnimationId CEventKnockOffBike::CalcForcesAndAnims(CPed *pPed)
{
    AnimationId nAnim = ANIM_STD_KO_FRONT;
    float fColForceMult = pPed->m_fMass / m_pVehicle->m_fMass;
    int8 nContactWheels = 0;
    switch (m_pVehicle->GetBaseVehicleType())
    {
    case VEHICLE_TYPE_BIKE:
        nContactWheels = ((CBike *)m_pVehicle)->nNoOfContactWheels;
        break;
    case VEHICLE_TYPE_CAR:
        nContactWheels = ((CAutomobile *)m_pVehicle)->nNoOfContactWheels;
        break;
    default:
        break;
    }
    switch (m_eWeaponUsed)
    {
    case WEAPONTYPE_FALL:
        pPed->SetMoveSpeed(m_vecColSpeed);
        pPed->ApplyMoveForce(FALL_FORCE_MULT * fColForceMult * m_fCollisionImpulse * m_vecColNormal.x,
                             FALL_FORCE_MULT * fColForceMult * m_fCollisionImpulse * m_vecColNormal.y,
                             CGeneral::GetRandomNumberInRange(FALL_FORCE_Z_MIN, FALL_FORCE_Z_MAX));
        pPed->m_pNOCollisionVehicle = m_pVehicle;
        switch (m_nDirn)
        {
        case 0:
            nAnim = ANIM_STD_HIGHIMPACT_BACK;
            break;
        case 1:
            nAnim = ANIM_STD_SPINFORWARD_RIGHT;
            break;
        case 2:
            nAnim = ANIM_STD_BIKE_FALLBACK;
            break;
        case 3:
            nAnim = ANIM_STD_SPINFORWARD_LEFT;
            break;
        }
        if (nContactWheels == 0)
            pPed->m_nPedFlags.bKnockedOffBike = true;
        break;
    case WEAPONTYPE_RAMMEDBYCAR:
    {
        pPed->SetMoveSpeed(m_vecColSpeed);
        float fForceMult = RAMMED_FORCE_MULT;
        if (m_pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
            fForceMult = RAMMED_FORCE_MULT_BMX;
        pPed->ApplyMoveForce(fForceMult * fColForceMult * m_fCollisionImpulse * m_vecColNormal.x,
                             fForceMult * fColForceMult * m_fCollisionImpulse * m_vecColNormal.y, 0.0f);
        float fZMin = m_pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX ? RAMMED_FORCE_Z_MIN_BMX : RAMMED_FORCE_Z_MIN;
        float fZMax = m_pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX ? RAMMED_FORCE_Z_MAX_BMX : RAMMED_FORCE_Z_MAX;
        pPed->m_vecMoveSpeed.z += CGeneral::GetRandomNumberInRange(fZMin, fZMax) / 70.0f;
        pPed->m_pNOCollisionVehicle = m_pVehicle;
        switch (m_nDirn)
        {
        case 0:
            nAnim = ANIM_STD_HIGHIMPACT_BACK;
            break;
        case 1:
            nAnim = ANIM_STD_SPINFORWARD_RIGHT;
            break;
        case 2:
            nAnim = ANIM_STD_HIGHIMPACT_FRONT;
            break;
        case 3:
            nAnim = ANIM_STD_SPINFORWARD_LEFT;
            break;
        }
        pPed->m_nPedFlags.bKnockedOffBike = true;
        // the original calls IsPlayer here and ignores the result: whatever the body did compiles to nothing
        if (pPed->IsPlayer())
        {
        }
        break;
    }
    case WEAPONTYPE_UNARMED:
    case WEAPONTYPE_UNIDENTIFIED:
        pPed->SetMoveSpeed(m_vecColSpeed);
        nAnim = ANIM_STD_NUM;
        pPed->m_pNOCollisionVehicle = m_pVehicle;
        break;
    case WEAPONTYPE_DROWNING:
        // the vehicle's horizontal speed, scaled down (the original's line table has the z store on a line of its own)
        pPed->SetMoveSpeed(0.2f * m_pVehicle->m_vecMoveSpeed);
        pPed->m_vecMoveSpeed.z = 0.0f;
        nAnim = ANIM_STD_FALL;
        pPed->m_pNOCollisionVehicle = m_pVehicle;
        break;
    default:
        switch (m_nDirn)
        {
        case 0:
            if (m_pVehicle->m_vecMoveSpeed.MagnitudeSqr() < 0.09f)
                pPed->ApplyMoveForce(-6.0f * m_pVehicle->GetMatrix().GetForward() +
                                     5.0f * m_pVehicle->GetMatrix().GetUp());
            pPed->m_pNOCollisionVehicle = m_pVehicle;
            nAnim = ANIM_STD_BIKE_FALLBACK;
            break;
        case 1:
        case 2:
            if (m_pVehicle->m_vecMoveSpeed.MagnitudeSqr() > 0.09f)
            {
                pPed->SetMoveSpeed(m_pVehicle->m_vecMoveSpeed * 0.3f);
                pPed->ApplyMoveForce(6.0f * m_pVehicle->GetMatrix().GetRight() +
                                     5.0f * m_pVehicle->GetMatrix().GetUp());
                nAnim = ANIM_STD_HIGHIMPACT_LEFT;
            }
            else
            {
                pPed->SetMoveSpeed(m_pVehicle->m_vecMoveSpeed);
                pPed->ApplyMoveForce(8.0f * m_pVehicle->GetMatrix().GetRight() +
                                     4.0f * m_pVehicle->GetMatrix().GetUp());
                nAnim = ANIM_STD_SPINFORWARD_LEFT;
            }
            break;
        case 3:
            if (m_pVehicle->m_vecMoveSpeed.MagnitudeSqr() > 0.09f)
            {
                pPed->SetMoveSpeed(m_pVehicle->m_vecMoveSpeed * 0.3f);
                pPed->ApplyMoveForce(-6.0f * m_pVehicle->GetMatrix().GetRight() +
                                     5.0f * m_pVehicle->GetMatrix().GetUp());
                nAnim = ANIM_STD_HIGHIMPACT_RIGHT;
            }
            else
            {
                pPed->SetMoveSpeed(m_pVehicle->m_vecMoveSpeed);
                pPed->ApplyMoveForce(-8.0f * m_pVehicle->GetMatrix().GetRight() +
                                     4.0f * m_pVehicle->GetMatrix().GetUp());
                nAnim = ANIM_STD_SPINFORWARD_RIGHT;
            }
            break;
        }
        break;
    }
    return nAnim;
}

bool CEventKnockOffBike::SetPedSafePosition(CPed *pPed)
{
    if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)m_pVehicle)->RideAnimData.m_fLeanAngle = 0.0f;
        ((CBike *)m_pVehicle)->m_bLeanMatrix = false;
        pPed->SetPedPositionInCar();
    }
    if (m_pVehicle->GetMatrix().GetUp().z < 0.0f)
        pPed->m_fDesiredHeading = CGeneral::LimitRadianAngle(m_pVehicle->GetHeading() + PI);
    else
        pPed->m_fDesiredHeading = m_pVehicle->GetHeading();
    pPed->m_fCurrentHeading = pPed->m_fDesiredHeading;
    pPed->SetHeading(pPed->m_fCurrentHeading);
    if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && !m_bWasDriver)
    {
        float fDotProd = DotProduct(m_pVehicle->GetMatrix().GetForward(), pPed->GetMatrix().GetForward());
        float fMovePassenger = (1.0f - CMaths::Abs(fDotProd)) * 0.8f;
        pPed->SetPosition(pPed->GetPosition() - fMovePassenger * pPed->GetMatrix().GetForward());
    }
    bool bFoundSafePos = true;
    bool bAllowNodes = false;
    if (pPed->GetHealth() <= 0.0f || m_pDraggingPed)
        bAllowNodes = true;
    CWorld::pIgnoreEntity = m_pVehicle;
    pPed->m_pNOCollisionVehicle = m_pVehicle;
    CVector vecOriginalPos = pPed->GetPosition();
    if (pPed->TestCollision(false) || !CWorld::GetIsLineOfSightClear(m_pVehicle->GetPosition(), pPed->GetPosition(),
                                                                     true, false, false, true, false, false, false))
    {
        pPed->GetMatrix().tz += 0.6f;
        if (pPed->TestCollision(false) || !CWorld::GetIsLineOfSightClear(m_pVehicle->GetPosition(), pPed->GetPosition(),
                                                                         true, false, false, true, false, false, false))
        {
            pPed->SetPosition(vecOriginalPos);
            pPed->GetMatrix().tz -= 0.6f;
            if (pPed->TestCollision(false) ||
                !CWorld::GetIsLineOfSightClear(m_pVehicle->GetPosition(), pPed->GetPosition(), true, false, false, true,
                                               false, false, false))
            {
                bFoundSafePos = pPed->PositionPedOutOfCollision(m_nExitDoor, m_pVehicle, bAllowNodes);
            }
        }
        if (bFoundSafePos)
            pPed->m_pNOCollisionVehicle = m_pVehicle;
    }
    else if (m_eWeaponUsed == WEAPONTYPE_RAMMEDBYCAR)
    {
        pPed->GetMatrix().tz += 0.5f;
        if (pPed->TestCollision(false) || !CWorld::GetIsLineOfSightClear(m_pVehicle->GetPosition(), pPed->GetPosition(),
                                                                         true, false, false, true, false, false, false))
            pPed->SetPosition(vecOriginalPos);
    }
    if (bFoundSafePos)
    {
        pPed->m_nPedFlags.bKnockedOffBike = true;
        if (pPed->m_pGroundPhysical)
        {
            pPed->m_pGroundPhysical->CleanUpOldReference((CEntity **)&pPed->m_pGroundPhysical);
            pPed->m_pGroundPhysical = NULL;
        }
        pPed->m_nPedFlags.bIsStanding = false;
        pPed->SetWasStanding(false);
    }
    CWorld::pIgnoreEntity = NULL;
    return bFoundSafePos;
}

bool CEventKnockOffBike::IsCriminalEvent() const
{
    return true;
}

void CEventKnockOffBike::ReportCriminalEvent(CPed *pPed) const
{
    if (IsCriminalEvent() && pPed->GetPedType() == PEDTYPE_COP && m_pDraggingPed && m_pDraggingPed->IsPlayer())
        FindPlayerWanted(-1)->RegisterCrime(CRIME_SHOOT_COP, pPed->GetPosition(), (u_native)pPed, false);
}

CEventGunAimedAt::CEventGunAimedAt(CPed *pAggressorPed)
{
    m_pAggressorPed = pAggressorPed;
    if (m_pAggressorPed)
        REGREF(m_pAggressorPed, (CEntity **)&m_pAggressorPed);
}

CEventGunAimedAt::~CEventGunAimedAt()
{
    if (m_pAggressorPed)
        m_pAggressorPed->CleanUpOldReference((CEntity **)&m_pAggressorPed);
}

bool CEventGunAimedAt::TakesPriorityOver(const CEvent &otherEvent) const
{
    if (m_pAggressorPed && m_pAggressorPed->IsPlayer())
    {
        // the player aiming at a ped beats damage and acquaintance events from anyone else
        const CEntity *pOtherEventSource = otherEvent.GetSourceEntity();
        // PC's three returns (PC has three copies of CEvent::TakesPriorityOver, one per return); the else block is
        // libGTASA's: iOtherEventType has a lexical block of its own nested in this one (from +0x22), and its
        // declaration (5614:41) and the type test's first `||` (5615:50) sit one indent deeper than
        // pOtherEventSource's (5604:47) and the source test (5605:6)
        if (pOtherEventSource == m_pAggressorPed)
            return CEvent::TakesPriorityOver(otherEvent);
        else
        {
            const int iOtherEventType = otherEvent.GetEventType();
            if (iOtherEventType == CEventTypes::EVENT_DAMAGE ||
                iOtherEventType == CEventTypes::EVENT_ACQUAINTANCE_PED_HATE ||
                iOtherEventType == CEventTypes::EVENT_ACQUAINTANCE_PED_RESPECT)
                return true;
        }
        return CEvent::TakesPriorityOver(otherEvent);
    }
    return CEvent::TakesPriorityOver(otherEvent);
}

bool CEventGunAimedAt::AffectsPed(CPed *pPed) const
{
    if (pPed->IsPlayer())
        return false;
    if (pPed->GetPedIntelligence()->GetTaskActive() &&
        pPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT)
        return false;
    if (!m_pAggressorPed)
        return false;
    if (!pPed->GetPedIntelligence()->IsInSeeingRange(m_pAggressorPed->GetPosition()))
        return false;
    if (!pPed->IsAlive())
        return false;
    if (CPedGroups::AreInSameGroup(pPed, m_pAggressorPed))
        return false;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->IsPassenger(pPed) &&
        pPed->m_pMyVehicle->pDriver)
        return false;
    if (pPed->GetPedType() == PEDTYPE_COP)
        CCrime::ReportCrime(CRIME_TARGET_COP, pPed, FindPlayerPed(-1));
    return true;
}

void CEventGunAimedAt::AddGunAimedAtEventToVehicleOccupants(const CVehicle &vehicle, CPed *pAggressorPed)
{
    int i;
    for (i = 0; i < vehicle.m_nMaxPassengers; i++)
    {
        if (vehicle.pPassengers[i])
        {
            CEventGunAimedAt event(pAggressorPed);
            vehicle.pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
        }
    }
    if (vehicle.pDriver)
    {
        CEventGunAimedAt event(pAggressorPed);
        vehicle.pDriver->GetPedIntelligence()->AddEvent(event, false);
    }
}

bool CEventGunAimedAt::IsCriminalEvent() const
{
    if (m_pAggressorPed && m_pAggressorPed->IsPlayer())
        return true;
    return false;
}

void CEventGunAimedAt::ReportCriminalEvent(CPed *pPed) const
{
    if (IsCriminalEvent())
    {
        // computed and never used: nothing is reported for a gun aimed at a ped
        bool bPoliceDontCare = CPedType::PoliceDontCareAboutCrimesAgainstPedType(pPed->GetPedType());
    }
}

CEventScriptCommand::CEventScriptCommand(const int iTaskPriority, CTask *pTask, const bool bAcceptWhenDead)
{
    m_iTaskPriority = iTaskPriority;
    m_pTask = pTask;
    m_bAcceptWhenDead = bAcceptWhenDead;
}

CEventScriptCommand::~CEventScriptCommand()
{
    delete m_pTask;
}

CEvent *CEventScriptCommand::Clone() const
{
    CTask *p = CloneScriptTask();
    return new CEventScriptCommand(m_iTaskPriority, p, m_bAcceptWhenDead);
}

CTask *CEventScriptCommand::CloneScriptTask() const
{
    CTask *p = NULL;
    if (m_pTask)
        p = m_pTask->Clone();
    return p;
}

bool CEventScriptCommand::IsValid(CPed *pPed) const
{
    if (pPed)
        return pPed->IsAlive();
    return CEvent::IsValid(pPed);
}

bool CEventScriptCommand::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive() || m_bAcceptWhenDead;
}

int CEventScriptCommand::GetEventPriority() const
{
    if (m_bAcceptWhenDead)
        return E_PRIORITY_MAX;
    if (m_pTask)
    {
        if (m_pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_NAMED_ANIM &&
            ((CTaskSimpleRunNamedAnim *)m_pTask)->GetIsDontInterrupt())
            return E_PRIORITY_SCRIPT_COMMAND_SP;
        if (m_pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_DIE)
            return E_PRIORITY_SCRIPT_COMMAND_SP;
        if (m_pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_SWIM ||
            m_pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE ||
            m_pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_DIE)
            return E_PRIORITY_SCRIPT_COMMAND_SP;
    }
    return E_PRIORITY_SCRIPT_COMMAND;
}

bool CEventScriptCommand::TakesPriorityOver(const CEvent &otherEvent) const
{
    if ((m_bAcceptWhenDead && otherEvent.GetEventType() == CEventTypes::EVENT_DEATH) ||
        (m_bAcceptWhenDead && otherEvent.GetEventType() == CEventTypes::EVENT_DAMAGE))
        return true;
    return CEvent::TakesPriorityOver(otherEvent);
}

bool CEventInAir::AffectsPed(CPed *pPed) const
{
    CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTaskActive && (pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SWAT_ROPE ||
                        pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP ||
                        pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND))
        return false;
    CTask *pTaskActiveSimplest = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (pTaskActiveSimplest && pTaskActiveSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL)
        return false;
    if (pPed->GetDamageEntity() || !pPed->GetUsesCollision() || pPed->m_pAttachToEntity)
        return false;
    if (!CPedGeometryAnalyser::IsInAir(*pPed))
        return false;
    return pPed->IsAlive();
}

CEventInAir::CEventInAir()
{
}

CEventInAir::~CEventInAir()
{
}

CEventVehicleDied::CEventVehicleDied(CVehicle *pDeadVehicle)
{
    m_pDeadVehicle = pDeadVehicle;
    m_bLeavingVehicle = false;
    REGREF(m_pDeadVehicle, (CEntity **)&m_pDeadVehicle);
}

CEventVehicleDied::~CEventVehicleDied()
{
    if (m_pDeadVehicle)
        m_pDeadVehicle->CleanUpOldReference((CEntity **)&m_pDeadVehicle);
}

bool CEventVehicleDied::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (!m_bLeavingVehicle)
        m_bLeavingVehicle =
            pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) != NULL;
    if (!m_bLeavingVehicle && !pPed->m_nPedFlags.bInVehicle)
        return false;
    return m_pDeadVehicle && pPed->m_pMyVehicle == m_pDeadVehicle;
}

bool CEventHealthLow::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive();
}

bool CEventHealthReallyLow::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive();
}

bool CEventLowAngerAtPlayer::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive();
}

bool CEventHighAngerAtPlayer::AffectsPed(CPed *pPed) const
{
    return pPed->IsAlive();
}

bool CEventLeaderEnteredCarAsDriver::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

bool CEventLeaderEnteredCarAsDriver::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    if (m_pVehicle == NULL)
        return false;
    if (!pPedGroup->m_followLeader)
        return false;
    // the group responds while a follower isn't in the leader's car yet, or is getting out of it
    // (bEveryoneInCar and bFollowerUsingCar are never updated: the DWARF has them as constants)
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    bool bEveryoneInCar = true;
    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower)
        {
            bool bFollowerUsingCar = false;
            if (!pFollower->m_nPedFlags.bInVehicle || pFollower->m_pMyVehicle != m_pVehicle ||
                pFollower->GetPedIntelligence()->GetTaskManager()->FindActiveTaskByType(
                    CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
                return true;
        }
    }
    return false;
}

bool CEventLeaderExitedCarAsDriver::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

bool CEventLeaderExitedCarAsDriver::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower)
        {
            if (pFollower->m_pMyVehicle && pFollower->m_nPedFlags.bInVehicle &&
                pFollower->m_pMyVehicle == membership.GetLeader()->m_pMyVehicle)
                return true;
            if (pFollower->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER))
                return true;
            if (pFollower->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT))
                return true;
        }
    }
    return false;
}

bool CEventLeaderQuitEnteringCarAsDriver::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    // only news to a group still responding to its leader getting in as driver
    const CEventGroupEvent *pEventGroupEvent = pPedGroup->GetGroupIntelligence()->GetCurrentEvent();
    if (pEventGroupEvent)
    {
        const CEvent *pBaseEvent = pEventGroupEvent->GetBaseEvent();
        if (pBaseEvent->GetEventType() == CEventTypes::EVENT_LEADER_ENTERED_CAR_AS_DRIVER)
            return true;
    }
    return false;
}

bool CEventLeaderQuitEnteringCarAsDriver::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

bool CEventOnFire::AffectsPed(CPed *pPed) const
{
    if (!pPed->m_pFire)
        return false;
    if (pPed->m_nPhysicalFlags.bNotDamagedByFlames)
        return false;
    // already responding to the fire, as a ped or (in the partial-anim slot) as the player
    CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTaskActive)
    {
        const int iTaskType = pTaskActive->GetTaskType();
        if (iTaskType == CTaskTypes::TASK_COMPLEX_ON_FIRE)
            return false;
    }
    pTaskActive = pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim();
    if (pTaskActive)
    {
        const int iTaskType = pTaskActive->GetTaskType();
        if (iTaskType == CTaskTypes::TASK_SIMPLE_PLAYER_ON_FIRE)
            return false;
    }
    return pPed->IsAlive();
}

CEventVehicleOnFire::CEventVehicleOnFire(CVehicle *pVehicleOnFire)
{
    m_pVehicleOnFire = pVehicleOnFire;
    if (m_pVehicleOnFire)
        REGREF(m_pVehicleOnFire, (CEntity **)&m_pVehicleOnFire);
}

CEventVehicleOnFire::~CEventVehicleOnFire()
{
    if (m_pVehicleOnFire)
        m_pVehicleOnFire->CleanUpOldReference((CEntity **)&m_pVehicleOnFire);
}

bool CEventVehicleOnFire::AffectsPed(CPed *pPed) const
{
    if (!m_pVehicleOnFire)
        return false;
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle != m_pVehicleOnFire)
        return false;
    if (pPed->IsPlayer() || !pPed->IsAlive())
        return false;
    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
    if (pPedGroup && !pPedGroup->GetGroupMembership()->IsLeader(pPed) && pPed->m_nPedFlags.bInVehicle)
        return false;
    if (!pPed->m_nPedFlags.bInVehicle &&
        (pPed->GetPosition() - m_pVehicleOnFire->GetPosition()).MagnitudeSqr() > 100.0f)
        return false;
    return true;
}

bool CEventPotentialWalkIntoBuilding::AffectsPed(CPed *pPed) const
{
    if (pPed->IsPlayer())
        return false;
    if (!pPed->IsAlive() || pPed->m_pAttachToEntity)
        return false;
    if (m_iMoveState == PEDMOVE_STILL)
        return false;
    // already colliding with this building (the original tests it twice)
    if (pPed->GetPedIntelligence()->GetCurrentEventType() == CEventTypes::EVENT_BUILDING_COLLISION)
    {
        CEvent *pEventCurrent = pPed->GetPedIntelligence()->GetCurrentEvent();
        CEventBuildingCollision *pEventCurrentBuilding = (CEventBuildingCollision *)pEventCurrent;
        if (pEventCurrentBuilding->GetBuilding() == m_pBuilding)
            return false;
    }
    if (pPed->GetPedIntelligence()->GetCurrentEventType() == CEventTypes::EVENT_BUILDING_COLLISION)
    {
        CEvent *pEventCurrent = pPed->GetPedIntelligence()->GetCurrentEvent();
        CEventBuildingCollision *pEventCurrentBuilding = (CEventBuildingCollision *)pEventCurrent;
        if (pEventCurrentBuilding->GetBuilding() == m_pBuilding)
            return false;
    }
    CTask *pTask = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT)
        return false;
    return true;
}

CEventHitByWaterCannon::CEventHitByWaterCannon(const CVector &vPos, const CVector &vVel)
{
    m_vPos = vPos;
    m_vVel = vVel;
}

CEventHitByWaterCannon::~CEventHitByWaterCannon()
{
}

bool CEventHitByWaterCannon::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive())
        return false;
    CTask *pTask = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP)
        return false;
    return true;
}

CEventInWater::CEventInWater(float fBuoyancyFraction)
{
    m_fBuoyancyFraction = fBuoyancyFraction;
}

CEventInWater::~CEventInWater()
{
}

bool CEventInWater::AffectsPed(CPed *pPed) const
{
    CTask *pTask = pPed->GetPedIntelligence()->GetTaskActive();
    if (!pPed->IsPlayer() && pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_IN_WATER)
        return false;
    return pPed->IsAlive();
}

bool CEventInWater::TakesPriorityOver(const CEvent &otherEvent) const
{
    if (otherEvent.GetEventType() == CEventTypes::EVENT_KNOCK_OFF_BIKE ||
        otherEvent.GetEventType() == CEventTypes::EVENT_DAMAGE ||
        (otherEvent.GetEventType() == CEventTypes::EVENT_STUCK_IN_AIR && m_fBuoyancyFraction > 1.0f))
        return true;
    return CEvent::TakesPriorityOver(otherEvent);
}

CEventStuckInAir::CEventStuckInAir(CPed *pPed)
{
    m_pPed = pPed;
    if (m_pPed)
        REGREF(m_pPed, (CEntity **)&m_pPed);
}

CEventStuckInAir::~CEventStuckInAir()
{
    if (m_pPed)
        m_pPed->CleanUpOldReference((CEntity **)&m_pPed);
}

bool CEventStuckInAir::AffectsPed(CPed *pPed) const
{
    if (pPed->GetIsStanding())
        return false;
    return pPed->GetPedIntelligence()->IsPedStuckInAir();
}

bool CEventStuckInAir::TakesPriorityOver(const CEvent &otherEvent) const
{
    if (otherEvent.GetEventPriority() <= E_PRIORITY_DEATH &&
        otherEvent.GetEventType() != CEventTypes::EVENT_STUCK_IN_AIR)
        return true;
    return CEvent::TakesPriorityOver(otherEvent);
}

int CEventStuckInAir::GetEventPriority() const
{
    if (m_pPed && m_pPed->GetPedIntelligence()->GetCurrentEventType() != CEventTypes::EVENT_STUCK_IN_AIR &&
        m_pPed->GetPedIntelligence()->GetNumEventsInQueue() > 1)
        return E_PRIORITY_MAX;
    return E_PRIORITY_STUCK_IN_AIR;
}

bool CEventInteriorUseInfo::IsValid(CPed *pPed) const
{
    if (pPed)
        return pPed->IsAlive();
    return CEvent::IsValid(pPed);
}

bool CEventSignalAtPed::IsValid(CPed *pPed) const
{
    if (pPed)
        return pPed->IsAlive();
    return CEvent::IsValid(pPed);
}

bool CEventLeanOnVehicle::IsValid(CPed *pPed) const
{
    if (pPed)
        return pPed->IsAlive();
    return CEvent::IsValid(pPed);
}

bool CEventPassObject::IsValid(CPed *pPed) const
{
    if (pPed)
        return pPed->IsAlive();
    return CEvent::IsValid(pPed);
}

CEventCopCarBeingStolen::CEventCopCarBeingStolen(CPed *pCriminal, CVehicle *pTargetVehicle)
{
    m_pCriminal = pCriminal;
    m_pTargetVehicle = pTargetVehicle;
    if (m_pCriminal)
        REGREF(m_pCriminal, (CEntity **)&m_pCriminal);
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CEventCopCarBeingStolen::~CEventCopCarBeingStolen()
{
    TIDYREF(m_pCriminal, (CEntity **)&m_pCriminal);
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

bool CEventCopCarBeingStolen::AffectsPed(CPed *pPed) const
{
    if (m_pCriminal && m_pTargetVehicle && m_pCriminal->IsAlive() && pPed->IsAlive() &&
        pPed->GetPedType() == PEDTYPE_COP && m_pTargetVehicle == pPed->m_pMyVehicle)
        return pPed->m_nPedFlags.bInVehicle;
    return false;
}

CEventVehicleDamage::CEventVehicleDamage(CVehicle *pVehicle, CEntity *pInflictor, const eWeaponType weaponUsed)
{
    m_pVehicle = pVehicle;
    m_pInflictor = pInflictor;
    m_eWeaponUsed = weaponUsed;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
    if (m_pInflictor)
        REGREF(m_pInflictor, &m_pInflictor);
}

CEventVehicleDamage::~CEventVehicleDamage()
{
    TIDYREF(m_pVehicle, (CEntity **)&m_pVehicle);
    if (m_pInflictor)
        m_pInflictor->CleanUpOldReference(&m_pInflictor);
}

bool CEventVehicleDamage::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive() || !m_pInflictor)
        return false;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->IsPassenger(pPed) &&
        pPed->m_pMyVehicle->pDriver)
        return false;
    return m_pVehicle && pPed->m_pMyVehicle == m_pVehicle;
}

CEntity *CEventVehicleDamage::GetSourceEntity() const
{
    if (!m_pInflictor)
        return NULL;
    if (m_pInflictor->GetType() == ENTITY_TYPE_VEHICLE && ((CVehicle *)m_pInflictor)->pDriver)
        return ((CVehicle *)m_pInflictor)->pDriver;
    return m_pInflictor;
}

bool CEventVehicleDamage::IsCriminalEvent() const
{
    if (m_pInflictor)
    {
        if (m_pInflictor->GetType() == ENTITY_TYPE_PED && ((CPed *)m_pInflictor)->IsPlayer())
            return true;
        if (m_pInflictor->GetType() == ENTITY_TYPE_VEHICLE && ((CVehicle *)m_pInflictor)->pDriver == FindPlayerPed(-1))
            return true;
    }
    return false;
}

void CEventVehicleDamage::ReportCriminalEvent(CPed *pPed) const
{
    if (IsCriminalEvent() && m_pInflictor)
    {
        bool bPoliceDontCare = CPedType::PoliceDontCareAboutCrimesAgainstPedType(pPed->GetPedType());
        if (pPed->GetPedType() == PEDTYPE_COP)
            FindPlayerWanted(-1)->RegisterCrime(CRIME_RECKLESS_DRIVING, m_pInflictor->GetPosition(), (u_native)pPed,
                                                bPoliceDontCare);
    }
}

CEventSpecial::CEventSpecial()
{
}

CEventSpecial::~CEventSpecial()
{
}

CEventGotKnockedOverByCar::CEventGotKnockedOverByCar(CVehicle *pVehicle)
{
    m_pVehicle = pVehicle;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CEventGotKnockedOverByCar::~CEventGotKnockedOverByCar()
{
    if (m_pVehicle)
        m_pVehicle->CleanUpOldReference((CEntity **)&m_pVehicle);
}

bool CEventGotKnockedOverByCar::AffectsPed(CPed *pPed) const
{
    if (m_pVehicle && !pPed->IsPlayer())
        return pPed->IsAlive();
    return false;
}

CEntity *CEventGotKnockedOverByCar::GetSourceEntity() const
{
    return m_pVehicle ? m_pVehicle->pDriver : NULL;
}

CEventCarUpsideDown::CEventCarUpsideDown(CVehicle *pVehicle)
{
    m_pVehicle = pVehicle;
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CEventCarUpsideDown::~CEventCarUpsideDown()
{
    // original bug: it registers the reference again instead of cleaning it up
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

bool CEventCarUpsideDown::AffectsPed(CPed *pPed) const
{
    if (pPed->IsPlayer())
        return false;
    if (!pPed->m_nPedFlags.bInVehicle || !pPed->m_nPedFlags.bGetOutUpsideDownCar)
        return false;
    if (pPed->GetCharCreatedBy() == MISSION_CHAR &&
        (!pPed->m_pMyVehicle || pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT))
        return false;
    if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_QUADBIKE ||
        pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        return false;
    return pPed->IsAlive();
}

CEventPotentialWalkIntoFire::CEventPotentialWalkIntoFire(const CVector &vFirePos, const float fStrength,
                                                         const int iMoveState)
{
    m_vFirePos = vFirePos;
    m_fStrength = fStrength;
    m_iMoveState = iMoveState;
    if (m_fStrength < 1.0f)
        m_fFireRadius = 1.05f;
    else if (m_fStrength < 2.0f)
        m_fFireRadius = 1.35f;
    else
        m_fFireRadius = 1.85f;
}

CEventPotentialWalkIntoFire::~CEventPotentialWalkIntoFire()
{
}

bool CEventPotentialWalkIntoFire::AffectsPed(CPed *pPed) const
{
    if (!pPed->IsAlive() || m_iMoveState == PEDMOVE_STILL)
        return false;
    CTask *pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (!pTask || !CTask::IsGoToTask(pTask))
        return false;
    // does the ped's way to its go-to target cross the fire?
    CTaskSimpleGoToPoint *pTaskGoTo = (CTaskSimpleGoToPoint *)pTask;
    const CVector &vTarget = pTaskGoTo->GetTarget();
    CColSphere sphere;
    sphere.Set(m_fFireRadius, m_vFirePos, 0, 0, 255);
    CVector v1;
    CVector v2;
    return sphere.IntersectEdge(pPed->GetPosition(), vTarget, v1, v2);
}

CEventFireNearby::CEventFireNearby(const CVector &vFirePos)
{
    m_vFirePos = vFirePos;
}

CEventFireNearby::~CEventFireNearby()
{
}

bool CEventFireNearby::AffectsPed(CPed *pPed) const
{
    if (pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_EXTINGUISH_FIRES))
        return false;
    return pPed->IsAlive();
}

bool CEventFireNearby::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

float CEventGunShotWhizzedBy::ms_fThresholdDist = 2.0f;

CEventGunShotWhizzedBy::CEventGunShotWhizzedBy(CEntity *pFiringEntity, const CVector &vShotOrigin,
                                               const CVector &vShotTarget, const bool bIsSilent)
    : CEventGunShot(pFiringEntity, vShotOrigin, vShotTarget, bIsSilent)
{
}

CEventGunShotWhizzedBy::~CEventGunShotWhizzedBy()
{
}

bool CEventGunShotWhizzedBy::AffectsPed(CPed *pPed) const
{
    if (pPed->IsPlayer() || !pPed->IsAlive())
        return false;
    // the shot's line passes close enough to the ped, ahead of where it was fired from
    CVector w = m_vShotTarget - m_vShotOrigin;
    w.Normalise();
    CVector vp;
    vp.FromSubtract(pPed->GetPosition(), m_vShotOrigin);
    const float t = DotProduct(vp, w);
    if (t > 0.0f)
    {
        CVector vClosest;
        w *= t;
        vClosest.FromAdd(m_vShotOrigin, w);
        CVector vDiff;
        vDiff.FromSubtract(pPed->GetPosition(), vClosest);
        vDiff.z = 0.0f;
        const float f2 = vDiff.MagnitudeSqr();
        return f2 < ms_fThresholdDist * ms_fThresholdDist;
    }
    return false;
}

bool CEventSoundQuiet::AffectsPed(CPed *pPed) const
{
    if (pPed->IsPlayer() || !pPed->IsAlive() || !GetSourceEntity())
        return false;
    float fNewSoundLevel = GetSoundLevel(NULL, pPed->GetPosition());
    if (fNewSoundLevel < 30.0f)
        return false;
    CEvent *pCurrentEvent = pPed->GetPedIntelligence()->GetCurrentEvent();
    if (pCurrentEvent && pCurrentEvent->GetEventType() == CEventTypes::EVENT_SOUND_QUIET &&
        pCurrentEvent->GetSourceEntity() == GetSourceEntity())
    {
        CEventSoundQuiet *pCurrentEventSoundQuiet = (CEventSoundQuiet *)pCurrentEvent;
        {
            const int dt = m_iTimeHeard - pCurrentEventSoundQuiet->m_iTimeHeard;
            CVector w;
            w.FromSubtract(m_vTargetPosAtHeardTime, pCurrentEventSoundQuiet->m_vTargetPosAtHeardTime);
            const float f2 = w.MagnitudeSqr();
            if (dt < 2000 || f2 < 1.0f)
            {
                if (fNewSoundLevel - pCurrentEventSoundQuiet->GetSoundLevel(NULL, pPed->GetPosition()) < 3.0f)
                    return false;
            }
        }
    }
    return true;
}

bool CEventSoundLoud::AffectsPed(CPed *pPed) const
{
    if (pPed->IsPlayer() || !pPed->IsAlive())
        return false;
    if (!GetSourceEntity())
        return false;
    return GetSoundLevel(NULL, pPed->GetPosition()) >= 70.0f;
}

CEventSeenPanickedPed::CEventSeenPanickedPed(CPed *pPanickedPed)
{
    m_pPanickedPed = pPanickedPed;
    if (m_pPanickedPed)
        REGREF(m_pPanickedPed, (CEntity **)&m_pPanickedPed);
}

CEventSeenPanickedPed::~CEventSeenPanickedPed()
{
    if (m_pPanickedPed)
        m_pPanickedPed->CleanUpOldReference((CEntity **)&m_pPanickedPed);
}

bool CEventSeenPanickedPed::AffectsPed(CPed *pPed) const
{
    if (pPed->IsPlayer())
        return false;
    if (!m_pPanickedPed || m_pPanickedPed == pPed)
        return false;
    // a ped panicking at something, within 10m
    CEvent *pSourceEvent = m_pPanickedPed->GetPedIntelligence()->GetCurrentEvent();
    if (!pSourceEvent)
        return false;
    if (!pSourceEvent->GetSourceEntity())
        return false;
    CVector vDiff;
    vDiff.FromSubtract(pPed->GetPosition(), m_pPanickedPed->GetPosition());
    const float f2 = vDiff.MagnitudeSqr();
    return f2 < 100.0f;
}

CEventAreaCodes::CEventAreaCodes(CPed *pTargetPed)
{
    m_pTargetPed = pTargetPed;
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CEventAreaCodes::~CEventAreaCodes()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CEventAreaCodes::AffectsPed(CPed *pPed) const
{
    if (!m_pTargetPed)
        return false;
    CPed *pTargetPed = NULL;
    CTask *pTaskKill = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
    if (pTaskKill)
    {
        pTargetPed = ((CTaskComplexKillPedOnFoot *)pTaskKill)->GetTargetPed();
        if (pTargetPed != m_pTargetPed)
        {
            CTask *pTaskArrest = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ARREST_PED);
            if (pTaskArrest)
                pTargetPed = ((CTaskComplexArrestPed *)pTaskArrest)->GetTargetPed();
        }
    }
    if (pTargetPed != m_pTargetPed)
        return false;
    if (pTargetPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_GOTO_DOOR_AND_OPEN))
        return true;
    if (pPed->m_pEntityStandingOn && m_pTargetPed->m_pEntityStandingOn &&
        pPed->m_pEntityStandingOn->GetAreaCode() == m_pTargetPed->m_pEntityStandingOn->GetAreaCode())
        return false;
    if (!m_pTargetPed->IsAlive() || !pPed->IsAlive())
        return false;
    if (pPed->m_pEntityStandingOn && pPed->m_pEntityStandingOn->GetAreaCode() == AREA_EVERYWHERE)
        return false;
    if (m_pTargetPed->m_pEntityStandingOn && m_pTargetPed->m_pEntityStandingOn->GetAreaCode() == AREA_EVERYWHERE)
        return false;
    return true;
}

bool CEventAreaCodes::TakesPriorityOver(const CEvent &otherEvent) const
{
    if (CEventHandler::IsTemporaryEvent(otherEvent))
        return true;
    return GetEventPriority() >= otherEvent.GetEventPriority();
}

bool CEventLeaderEntryExit::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

bool CEventLeaderEntryExit::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    return m_pTargetPed && pPedGroup->GetGroupMembership()->GetLeader() == m_pTargetPed;
}

CEventPlayerCommandToGroup::CEventPlayerCommandToGroup(const int iType, CPed *pPed)
{
    m_iType = iType;
    m_pPed = pPed;
    if (m_pPed)
        REGREF(m_pPed, (CEntity **)&m_pPed);
}

CEventPlayerCommandToGroup::~CEventPlayerCommandToGroup()
{
    if (m_pPed)
        m_pPed->CleanUpOldReference((CEntity **)&m_pPed);
}

bool CEventPlayerCommandToGroup::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
    if (!pLeader || !pLeader->IsPlayer())
        return false;
    for (int i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = pPedGroup->GetGroupMembership()->GetMember(i);
        if (pMember && pMember->GetAreaCode() != pLeader->GetAreaCode())
            return false;
    }
    return true;
}

bool CEventPlayerCommandToGroup::TakesPriorityOver(const CEvent &otherEvent) const
{
    return true;
}

bool CEventPlayerCommandToGroupAttack::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    const bool b = CEventPlayerCommandToGroup::AffectsPedGroup(pPedGroup);
    CPedGroupMembership *pMembership = pPedGroup->GetGroupMembership();
    int i;
    if (b)
    {
        // only a group with a follower who listens to the player's commands
        for (i = 0; i < CPedGroupMembership::LEADER; i++)
        {
            CPed *pFollower = pMembership->GetMember(i);
            if (pFollower && !pFollower->m_nPedFlags.bDoesntListenToPlayerGroupCommands)
                return true;
        }
    }
    return false;
}

bool CEventEscalator::AffectsPed(CPed *pPed) const
{
    if (pPed->IsAlive() && !pPed->IsPlayer() && pPed->m_pEntityStandingOn)
    {
        return pPed->m_pEntityStandingOn->GetModelIndex() == MI_ESCALATORSTEP ||
               pPed->m_pEntityStandingOn->GetModelIndex() == MI_ESCALATORSTEP8;
    }
    return false;
}

bool CEventEscalator::TakesPriorityOver(const CEvent &otherEvent) const
{
    return otherEvent.GetEventType() != GetEventType();
}

CEventDanger::CEventDanger(CEntity *pDangerousEntity, float dangerRadius)
{
    m_pDangerousEntity = pDangerousEntity;
    if (m_pDangerousEntity)
        REGREF(m_pDangerousEntity, &m_pDangerousEntity);
    m_dangerRadius = dangerRadius;
}

CEventDanger::~CEventDanger()
{
    if (m_pDangerousEntity)
        m_pDangerousEntity->CleanUpOldReference(&m_pDangerousEntity);
}

bool CEventDanger::AffectsPed(CPed *pPed) const
{
    if (!m_pDangerousEntity || m_pDangerousEntity == pPed->m_pMyVehicle)
        return false;
    CVector vec = pPed->GetPosition() - m_pDangerousEntity->GetPosition();
    vec.z = 0.0f;
    if (vec.MagnitudeSqr() <= m_dangerRadius * m_dangerRadius)
        return pPed->IsAlive();
    return false;
}

bool CEventDanger::AffectsPedGroup(CPedGroup *pPedGroup) const
{
    if (!GetSourceEntity() || !GetSourceEntity()->GetIsTypePed())
        return false;
    CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
    if (!pLeader)
        return false;
    CVector vec = pLeader->GetPosition() - m_pDangerousEntity->GetPosition();
    vec.z = 0.0f;
    return vec.MagnitudeSqr() <= m_dangerRadius * m_dangerRadius;
}

CEntity *CEventDanger::GetSourceEntity() const
{
    if (m_pDangerousEntity == NULL)
        return NULL;
    if (m_pDangerousEntity->GetIsTypePed())
        return m_pDangerousEntity;
    else if (m_pDangerousEntity->GetIsTypeVehicle())
    {
        // a vehicle is dangerous because of whoever drives it
        CVehicle *pVeh = (CVehicle *)m_pDangerousEntity;
        if (pVeh->pDriver)
            return pVeh->pDriver;
        else
            return m_pDangerousEntity;
    }
    else
        return m_pDangerousEntity;
}
