#include "PedAttractor.h"
#include <stdio.h>
#include "Ped.h"
#include "PedGeometryAnalyser.h"
#include "PedIntelligence.h"
#include "pedplacement.h"
#include "../Core/Entity.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/World.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Renderer/2DEffect.h"
#include "../Task/Task.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskTypes.h"

// names ours, not the original's (unconfirmed)
#define ATTRACTOR_GOTO_MOVE_STATE 4  // a queued ped goes to its slot at this move state (PEDMOVE_WALK's value)
#define ATTRACTOR_QUEUE_STEP_WAIT_MS 2000  // moving up the queue, each ped waits this long per place behind
#define SHELTER_NUM_DISPLACEMENTS 5  // the random positions CPedShelterAttractor's peds stand at

SArray<const CTask *> CPedAttractor::ms_tasks;

void CPedTaskPair::Flush()
{
    m_pPed = NULL;
    delete m_pTask;
    m_pTask = NULL;
    m_iSlot = -1;
}

CPedAttractor::CPedAttractor(C2dEffect *pEffect, CEntity *pEntity, const int iMoveState, const int iMaxNoOfPeds,
                             const float fSpacing, const float fAchieveQueueTime, const float fAchieveQueueShuffleTime,
                             const float fArriveRange, const float fHeadingRange, const float fDeltaPos,
                             const float fDeltaHeading)
    : m_pEffect(pEffect),
      m_pEntity(pEntity),
      m_iMaxNoOfPeds(iMaxNoOfPeds),
      m_fSpacing(fSpacing),
      m_fAchieveQueueTime(fAchieveQueueTime),
      m_fAchieveQueueShuffleTime(fAchieveQueueShuffleTime),
      m_fArriveRange(fArriveRange),
      m_fHeadingRange(fHeadingRange),
      m_fDeltaPos(fDeltaPos),
      m_fDeltaHeading(fDeltaHeading),
      m_iMoveState(iMoveState)
{
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);

    {
        CMatrix m;
        if (m_pEntity)
            m = m_pEntity->GetMatrix();
        else
            m.SetScale(1.0f);
        CPedAttractorManager::ComputeEffectPos(pEffect, m, m_vPos);
        CPedAttractorManager::ComputeEffectQueueDir(pEffect, m, m_vQueueDir);
        CPedAttractorManager::ComputeEffectUseDir(pEffect, m, m_vUseDir);

        sprintf(m_scriptName, m_pEffect->attr.q.m_scriptName);
    }
}

const int CPedShelterAttractor::ms_iMaxSlots = 5;
const float CPedAttractorManager::ms_fInfluenceCosTheta = 0.25f;

const int CPedAtmAttractor::ms_iMaxSlots = 5;
const float CPedAtmAttractor::ms_fSpacing = 1.0f;
const float CPedAtmAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedAtmAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedAtmAttractor::ms_fArriveRange = 0.2f;
const float CPedAtmAttractor::ms_fHeadingRange = 0.15f;
const float CPedAtmAttractor::ms_fDeltaPos = 0.1f;
const float CPedAtmAttractor::ms_fDeltaHeading = 0.1f;

const int CPedSeatAttractor::ms_iMaxSlots = 1;
const float CPedSeatAttractor::ms_fSpacing = 1.0f;
const float CPedSeatAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedSeatAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedSeatAttractor::ms_fArriveRange = 0.125f;
const float CPedSeatAttractor::ms_fHeadingRange = 0.1f;
const float CPedSeatAttractor::ms_fDeltaPos = 0.1f;
const float CPedSeatAttractor::ms_fDeltaHeading = 0.1f;

const int CPedStopAttractor::ms_iMaxSlots = 5;
const float CPedStopAttractor::ms_fSpacing = 1.0f;
const float CPedStopAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedStopAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedStopAttractor::ms_fArriveRange = 0.2f;
const float CPedStopAttractor::ms_fHeadingRange = 0.1f;
const float CPedStopAttractor::ms_fDeltaPos = 0.1f;
const float CPedStopAttractor::ms_fDeltaHeading = 0.1f;

const int CPedPizzaAttractor::ms_iMaxSlots = 5;
const float CPedPizzaAttractor::ms_fSpacing = 1.0f;
const float CPedPizzaAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedPizzaAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedPizzaAttractor::ms_fArriveRange = 0.2f;
const float CPedPizzaAttractor::ms_fHeadingRange = 0.1f;
const float CPedPizzaAttractor::ms_fDeltaPos = 0.1f;
const float CPedPizzaAttractor::ms_fDeltaHeading = 0.1f;
const float CPedPizzaAttractor::ms_fPizzaOrderTime = 2000.0f;

const float CPedShelterAttractor::ms_fSpacing = 1.0f;
const float CPedShelterAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedShelterAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedShelterAttractor::ms_fArriveRange = 0.5f;
const float CPedShelterAttractor::ms_fHeadingRange = 6.28f;
const float CPedShelterAttractor::ms_fDeltaPos = 0.1f;
const float CPedShelterAttractor::ms_fDeltaHeading = 0.1f;

const int CPedTriggerScriptAttractor::ms_iMaxSlots = 1;
const float CPedTriggerScriptAttractor::ms_fSpacing = 1.0f;
const float CPedTriggerScriptAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedTriggerScriptAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedTriggerScriptAttractor::ms_fArriveRange = 0.125f;
const float CPedTriggerScriptAttractor::ms_fHeadingRange = 0.1f;
const float CPedTriggerScriptAttractor::ms_fDeltaPos = 0.1f;
const float CPedTriggerScriptAttractor::ms_fDeltaHeading = 0.1f;

const int CPedLookAtAttractor::ms_iMaxSlots = 1;
const float CPedLookAtAttractor::ms_fSpacing = 1.0f;
const float CPedLookAtAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedLookAtAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedLookAtAttractor::ms_fArriveRange = 0.125f;
const float CPedLookAtAttractor::ms_fHeadingRange = 0.1f;
const float CPedLookAtAttractor::ms_fDeltaPos = 0.1f;
const float CPedLookAtAttractor::ms_fDeltaHeading = 0.1f;

const int CPedScriptedAttractor::ms_iMaxSlots = 1;
const float CPedScriptedAttractor::ms_fSpacing = 1.0f;
const float CPedScriptedAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedScriptedAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedScriptedAttractor::ms_fArriveRange = 0.125f;
const float CPedScriptedAttractor::ms_fHeadingRange = 0.1f;
const float CPedScriptedAttractor::ms_fDeltaPos = 0.1f;
const float CPedScriptedAttractor::ms_fDeltaHeading = 0.1f;

const int CPedParkAttractor::ms_iMaxSlots = 1;
const float CPedParkAttractor::ms_fSpacing = 1.0f;
const float CPedParkAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedParkAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedParkAttractor::ms_fArriveRange = 0.125f;
const float CPedParkAttractor::ms_fHeadingRange = 0.1f;
const float CPedParkAttractor::ms_fDeltaPos = 0.1f;
const float CPedParkAttractor::ms_fDeltaHeading = 0.1f;

const int CPedStepAttractor::ms_iMaxSlots = 1;
const float CPedStepAttractor::ms_fSpacing = 1.0f;
const float CPedStepAttractor::ms_fAchieveQueueTime = 30000.0f;
const float CPedStepAttractor::ms_fAchieveQueueShuffleTime = 3000.0f;
const float CPedStepAttractor::ms_fArriveRange = 0.125f;
const float CPedStepAttractor::ms_fHeadingRange = 0.1f;
const float CPedStepAttractor::ms_fDeltaPos = 0.1f;
const float CPedStepAttractor::ms_fDeltaHeading = 0.1f;

const float CPedAttractorManager::ms_fSearchDistance = 15.0f;
const float CPedAttractorManager::ms_fInfluenceDistance = 10.0f;

int CPedAttractor::ComputeFreeSlot() const
{
    return m_arrivedPeds.n();
}

int CPedAttractor::GetNoOfRegisteredPeds() const
{
    return m_arrivedPeds.n() + m_attractPeds.n();
}

CTask *CPedAttractor::GetTaskForPed(CPed *pPed) const
{
    CTask *pReturnTask = NULL;
    int i;
    const int N = m_pedTaskPairs.n();
    for (i = 0; i < N; i++)
    {
        const CPedTaskPair &pedTaskPair = m_pedTaskPairs[i];
        if (pedTaskPair.m_pPed == pPed)
        {
            pReturnTask = pedTaskPair.m_pTask;
            if (!pedTaskPair.m_bUsedTask)
            {
                for (unsigned int it = 0; it < ms_tasks.n(); it++)
                {
                    if (ms_tasks[it] == pReturnTask)
                    {
                        ms_tasks.Remove(it);
                        break;
                    }
                }
            }
            ((CPedTaskPair &)pedTaskPair).m_bUsedTask = true;
            break;
        }
    }
    return pReturnTask;
}

void CPedAttractor::SetTaskForPed(CPed *pPed, CTask *pTask)
{
    int i;
    const int N = m_pedTaskPairs.n();
    for (i = 0; i < N; i++)
    {
        CPedTaskPair &pedTaskPair = m_pedTaskPairs[i];
        if (pedTaskPair.m_pPed == pPed)
        {
            if (!pedTaskPair.m_bUsedTask && pedTaskPair.m_pTask)
            {
                for (unsigned int it = 0; it < ms_tasks.n(); it++)
                {
                    if (ms_tasks[it] == pedTaskPair.m_pTask)
                    {
                        ms_tasks.Remove(it);
                        break;
                    }
                }
                delete pedTaskPair.m_pTask;
            }
            pedTaskPair.m_pTask = pTask;
            pedTaskPair.m_bUsedTask = false;
            ms_tasks.Add(pTask);
            return;
        }
    }

    CPedTaskPair pedTaskPair(pPed, pTask, -1);
    m_pedTaskPairs.Add(pedTaskPair);
    ms_tasks.Add(pTask);
}

bool CPedAttractor::IsRegisteredWithPed(const CPed *pPed) const
{
    {
        int i;
        const int N = m_attractPeds.n();
        for (i = 0; i < N; i++)
        {
            if (m_attractPeds[i] == pPed)
                return true;
        }
    }
    {
        int i;
        const int N = m_arrivedPeds.n();
        for (i = 0; i < N; i++)
        {
            if (m_arrivedPeds[i] == pPed)
                return true;
        }
    }
    return false;
}

bool CPedAttractor::RegisterPed(CPed *pPed)
{
    for (unsigned int it = 0; it < m_attractPeds.n(); it++)
    {
        CPed *p = m_attractPeds[it];
        if (p == pPed)
        {
            m_attractPeds.Remove(it);
            return false;
        }
    }

    if (GetNoOfRegisteredPeds() >= m_iMaxNoOfPeds)
        return false;

    {
        m_attractPeds.Add(pPed);
        const int iSlot = ComputeFreeSlot();
        CVector vAttractPos;
        ComputeAttractPos(iSlot, vAttractPos);
        float fAttractHeading;
        ComputeAttractHeading(iSlot, fAttractHeading);
        float fAttractTime;
        ComputeAttractTime(iSlot, false, fAttractTime);
        SetTaskForPed(
            pPed, new CTaskComplexGoToAttractor(this, vAttractPos, fAttractHeading, fAttractTime, iSlot, m_iMoveState));
    }
    return true;
}

void CPedAttractor::ComputeAttractPos(const int iSlot, CVector &vAttractPos) const
{
    if (m_pEffect)
    {
        const CVector &vPos = m_vPos;
        const CVector &vDir = m_vQueueDir;
        vAttractPos = vPos - vDir * (float)iSlot * m_fSpacing;
        if (iSlot != 0)
        {
            vAttractPos.x += ComputeDeltaPos();
            vAttractPos.y += ComputeDeltaPos();
        }
    }
}

void CPedAttractor::ComputeAttractHeading(const int iSlot, float &fAttractHeading) const
{
    if (m_pEffect)
    {
        CVector vDir;
        if (iSlot == 0)
            vDir = m_vUseDir;
        else
            vDir = m_vQueueDir;
        fAttractHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
        if (iSlot != 0)
            fAttractHeading += ComputeDeltaHeading();
    }
}

void CPedAttractor::ComputeAttractTime(const int iSlot, bool bHasArrived, float &fAttractTime) const
{
    if (bHasArrived)
        fAttractTime = m_fAchieveQueueShuffleTime;
    else
        fAttractTime = m_fAchieveQueueTime;
}

float CPedAttractor::ComputeDeltaPos() const
{
    return CGeneral::GetRandomNumberInRange(-m_fDeltaPos, m_fDeltaPos);
}

float CPedAttractor::ComputeDeltaHeading() const
{
    return CGeneral::GetRandomNumberInRange(-m_fDeltaHeading, m_fDeltaHeading);
}

bool CPedAttractor::BroadcastArrival(CPed *pPed)
{
    bool bHasAlreadyArrived = false;
    for (unsigned int it = 0; it < m_arrivedPeds.n(); it++)
    {
        CPed *p = m_arrivedPeds[it];
        if (p == pPed)
        {
            bHasAlreadyArrived = true;
            break;
        }
    }

    if (!bHasAlreadyArrived)
    {
        m_arrivedPeds.Add(pPed);

        for (unsigned int it = 0; it < m_attractPeds.n(); it++)
        {
            CPed *p = m_attractPeds[it];
            if (p == pPed)
            {
                m_attractPeds.Remove(it);
                break;
            }
        }

        for (unsigned int it = 0; it < m_attractPeds.n(); it++)
        {
            CPed *p = m_attractPeds[it];
            const int iSlot = ComputeFreeSlot();
            CVector vPos;
            ComputeAttractPos(iSlot, vPos);
            float fHeading;
            ComputeAttractHeading(iSlot, fHeading);
            float fTime;
            ComputeAttractTime(iSlot, false, fTime);
            SetTaskForPed(p,
                          new CTaskComplexGoToAttractor(this, vPos, fHeading, fTime, iSlot, ATTRACTOR_GOTO_MOVE_STATE));
        }
    }

    if (IsAtHeadOfQueue(pPed))
    {
        if (GetType() == QT_SCRIPTED)
            SetTaskForPed(pPed, new CTaskComplexUsePairedAttractor(this));
        else
            SetTaskForPed(pPed, new CTaskComplexUseAttractor(this));
    }
    else
        SetTaskForPed(pPed, new CTaskComplexWaitAtAttractor(this, GetQueueSlot(pPed)));

    return true;
}

bool CPedAttractor::IsAtHeadOfQueue(CPed *pPed) const
{
    return m_arrivedPeds[0] == pPed;
}

int CPedAttractor::GetQueueSlot(const CPed *pPed) const
{
    int iSlot = -1;
    int i;
    const int N = m_arrivedPeds.n();
    for (i = 0; i < N; i++)
    {
        const CPed *p = m_arrivedPeds[i];
        if (p == pPed)
        {
            iSlot = i;
            break;
        }
    }
    return iSlot;
}

CPed *CPedAttractor::GetHeadOfQueue() const
{
    if (m_arrivedPeds.n() == 0)
    {
        return NULL;
    }
    else
    {
        return m_arrivedPeds[0];
    }
}

CPed *CPedAttractor::GetTailOfQueue() const
{
    if (m_arrivedPeds.n() == 0)
    {
        return NULL;
    }
    else
    {
        const int N = m_arrivedPeds.n();
        return m_arrivedPeds[N - 1];
    }
}

bool CPedAttractor::BroadcastDeparture(CPed *pLeavingPed)
{
    int iFreeSlot = -1;
    int i;
    const int N = m_arrivedPeds.n();
    for (i = 0; i < N; i++)
    {
        CPed *pArrivedPed = m_arrivedPeds[i];
        if (pArrivedPed == pLeavingPed)
        {
            iFreeSlot = i;
            break;
        }
    }

    if (iFreeSlot < 0)
        return false;

    for (i = iFreeSlot + 1; i < N; i++)
    {
        CPed *pArrivedPed = m_arrivedPeds[i];
        const int iSlot = i - 1;
        CVector vAttractPos;
        ComputeAttractPos(iSlot, vAttractPos);
        float fAttractHeading;
        ComputeAttractHeading(iSlot, fAttractHeading);
        float fTime;
        ComputeAttractTime(iSlot, true, fTime);
        CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence;
        pTaskSeq->AddTask(new CTaskSimpleStandStill(ATTRACTOR_QUEUE_STEP_WAIT_MS * i, false, false, 8.0f));
        pTaskSeq->AddTask(
            new CTaskComplexGoToAttractor(this, vAttractPos, fAttractHeading, fTime, iSlot, ATTRACTOR_GOTO_MOVE_STATE));
        SetTaskForPed(pArrivedPed, pTaskSeq);
    }

    for (unsigned int it = 0; it < m_pedTaskPairs.n(); it++)
    {
        const CPedTaskPair &r = m_pedTaskPairs[it];
        if (r.m_pPed == pLeavingPed)
        {
            m_pedTaskPairs.Remove(it);
            break;
        }
    }

    m_arrivedPeds.Remove(iFreeSlot);

    {
        int i;
        const int N = m_attractPeds.n();
        for (i = 0; i < N; i++)
        {
            CPed *pAttractPed = m_attractPeds[i];
            const int iSlot = ComputeFreeSlot();
            CVector vPos;
            ComputeAttractPos(iSlot, vPos);
            float fHeading;
            ComputeAttractHeading(iSlot, fHeading);
            float fTime;
            ComputeAttractTime(iSlot, false, fTime);
            SetTaskForPed(pAttractPed,
                          new CTaskComplexGoToAttractor(this, vPos, fHeading, fTime, iSlot, ATTRACTOR_GOTO_MOVE_STATE));
        }
    }

    return true;
}

bool CPedAttractor::DeRegisterPed(CPed *pPed)
{
    for (unsigned int it2 = 0; it2 < m_pedTaskPairs.n(); it2++)
    {
        const CPedTaskPair &r = m_pedTaskPairs[it2];
        if (r.m_pPed == pPed)
        {
            m_pedTaskPairs.Remove(it2);
            break;
        }
    }

    for (unsigned int it = 0; it < m_attractPeds.n(); it++)
    {
        CPed *p = m_attractPeds[it];
        if (p == pPed)
        {
            m_attractPeds.Remove(it);
            return true;
        }
    }

    return BroadcastDeparture(pPed);
}

void CPedAttractor::AbortPedTasks()
{
    int i;
    const int N = m_pedTaskPairs.n();
    for (i = 0; i < N; i++)
    {
        CPedTaskPair &r = m_pedTaskPairs[i];
        r.Flush();
    }
}

void *CPedAttractor::operator new(size_t nSize)
{
    int n;
    return CPools::GetPedAttractorPool().New();
}

void CPedAttractor::operator delete(void *pVoid)
{
    CPools::GetPedAttractorPool().Delete((CPedAttractor *)pVoid);
}

bool CPedShelterAttractor::IsAtHeadOfQueue(CPed *pPed) const
{
    return true;
}

void CPedShelterAttractor::ComputeAttractPos(const int iSlot, CVector &vAttractPos) const
{
    if (m_pEffect)
    {
        const CVector &vPos = m_vPos;
        const CVector &vDelta = GetDisplacement(iSlot);
        vAttractPos = vPos + vDelta;
    }
}

const CVector &CPedShelterAttractor::GetDisplacement(const int iSlot)
{
    if (ms_displacements.n() == 0)
    {
        for (int i = 0; i < SHELTER_NUM_DISPLACEMENTS; i++)
        {
            bool bDegeneratePoint = true;
            CVector v;
            while (bDegeneratePoint)
            {
                bDegeneratePoint = false;
                const float fTheta = CGeneral::GetRandomNumberInRange(0.0f, TWOPI);
                const float fCosTheta = CMaths::Cos(fTheta);
                const float fSinTheta = CMaths::Sin(fTheta);
                const float fRadius = CGeneral::GetRandomNumberInRange(0.0f, 2.0f);
                v = CVector(fCosTheta * fRadius, fSinTheta * fRadius, 0.0f);
                int j;
                const int N = ms_displacements.n();
                for (j = 0; j < N; j++)
                {
                    if ((ms_displacements[j] - v).MagnitudeSqr() < 1.0f)
                    {
                        bDegeneratePoint = true;
                        j = N;
                    }
                }
            }
            ms_displacements.Add(v);
        }
    }
    return ms_displacements[iSlot];
}

void CPedShelterAttractor::ComputeAttractHeading(const int iSlot, float &fAttractHeading) const
{
    fAttractHeading = CGeneral::GetRandomNumberInRange(0.0f, TWOPI);
}

bool CPedShelterAttractor::BroadcastDeparture(CPed *pLeavingPed)
{
    int iFreeSlot = -1;
    int i;
    const int N = m_arrivedPeds.n();
    for (i = 0; i < N; i++)
    {
        CPed *pArrivedPed = m_arrivedPeds[i];
        if (pArrivedPed == pLeavingPed)
        {
            iFreeSlot = i;
            break;
        }
    }

    if (iFreeSlot < 0)
        return false;

    for (unsigned int it = 0; it < m_pedTaskPairs.n(); it++)
    {
        const CPedTaskPair &r = m_pedTaskPairs[it];
        if (r.m_pPed == pLeavingPed)
        {
            m_pedTaskPairs.Remove(it);
            break;
        }
    }

    m_arrivedPeds.Remove(iFreeSlot);

    {
        int i;
        const int N = m_attractPeds.n();
        for (i = 0; i < N; i++)
        {
            CPed *pAttractPed = m_attractPeds[i];
            const int iSlot = m_arrivedPeds.n();
            CVector vPos;
            ComputeAttractPos(iSlot, vPos);
            float fHeading;
            ComputeAttractHeading(iSlot, fHeading);
            float fTime = m_fAchieveQueueTime;
            SetTaskForPed(pAttractPed,
                          new CTaskComplexGoToAttractor(this, vPos, fHeading, fTime, iSlot, ATTRACTOR_GOTO_MOVE_STATE));
        }
    }
    return true;
}

CPedAttractorManager *GetPedAttractorManager()
{
    static CPedAttractorManager *p = NULL;
    if (p == NULL)
    {
        p = new CPedAttractorManager;
    }
    return p;
}

void CPedAttractorManager::RestoreStuffFromMem()
{
    m_seats.Clear();
    m_atms.Clear();
    m_stops.Clear();
    m_pizzas.Clear();
    m_shelters.Clear();
    m_triggerScripts.Clear();
    m_lookAts.Clear();
    m_scripted.Clear();
    m_parks.Clear();
    m_steps.Clear();

    CPedAttractorPool &PedAttractorPool = CPools::GetPedAttractorPool();
    CPedAttractor *pPedAttractor;
    int i = PedAttractorPool.GetSize();
    while (i--)
    {
        pPedAttractor = PedAttractorPool.GetSlot(i);
        if (pPedAttractor)
        {
            switch (pPedAttractor->GetType())
            {
            case QT_ATM:
                m_atms.Add(pPedAttractor);
                break;
            case QT_SEAT:
                m_seats.Add(pPedAttractor);
                break;
            case QT_BUS_STOP:
                m_stops.Add(pPedAttractor);
                break;
            case QT_PIZZA:
                m_pizzas.Add(pPedAttractor);
                break;
            case QT_SHELTER:
                m_shelters.Add(pPedAttractor);
                break;
            case QT_TRIGGER_SCRIPT:
                m_triggerScripts.Add(pPedAttractor);
                break;
            case QT_LOOK_AT:
                m_lookAts.Add(pPedAttractor);
                break;
            case QT_SCRIPTED:
                m_scripted.Add(pPedAttractor);
                break;
            case QT_PARK:
                m_parks.Add(pPedAttractor);
                break;
            case QT_STEP:
                m_steps.Add(pPedAttractor);
                break;
            }
        }
    }
}

CPedAttractor *CPedAttractorManager::RegisterPedWithAttractor(CPed *pPed, C2dEffect *pEffect, CEntity *pEntity,
                                                              const int iMoveState)
{
    if (CScripted2dEffects::GetIndex(pEffect) < 0 && !CEventAttractor::IsEffectActive(pEntity, pEffect))
        return NULL;

    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity))
        return NULL;

    if (pEffect->m_type != ET_PEDQUEUE)
        return NULL;

    // RegisterPed doesn't use `this`: DeadArgElim passes undef for it, so the calls leave r0 holding iMoveState.
    switch (pEffect->attr.q.m_type)
    {
    case QT_SEAT:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_seats);
    case QT_ATM:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_atms);
    case QT_BUS_STOP:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_stops);
    case QT_PIZZA:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_pizzas);
    case QT_SHELTER:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_triggerScripts);
    case QT_LOOK_AT:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_lookAts);
    case QT_SCRIPTED:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_scripted);
    case QT_PARK:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_parks);
    case QT_STEP:
        return RegisterPed(pPed, pEffect, pEntity, iMoveState, m_steps);
    }
    return NULL;
}

bool CPedAttractorManager::BroadcastArrival(CPed *pPed, CPedAttractor *pAttractor)
{
    if (!pAttractor)
        return false;

    if (IsPedRegisteredWithEffect(pPed) != true)
        return false;

    switch (pAttractor->GetType())
    {
    case QT_SEAT:
        return BroadcastArrival(pPed, pAttractor, m_seats);
    case QT_ATM:
        return BroadcastArrival(pPed, pAttractor, m_atms);
    case QT_BUS_STOP:
        return BroadcastArrival(pPed, pAttractor, m_stops);
    case QT_PIZZA:
        return BroadcastArrival(pPed, pAttractor, m_pizzas);
    case QT_SHELTER:
        return BroadcastArrival(pPed, pAttractor, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return BroadcastArrival(pPed, pAttractor, m_triggerScripts);
    case QT_LOOK_AT:
        return BroadcastArrival(pPed, pAttractor, m_lookAts);
    case QT_SCRIPTED:
        return BroadcastArrival(pPed, pAttractor, m_scripted);
    case QT_PARK:
        return BroadcastArrival(pPed, pAttractor, m_parks);
    case QT_STEP:
        return BroadcastArrival(pPed, pAttractor, m_steps);
    }
    return false;
}

bool CPedAttractorManager::BroadcastArrival(CPed *pPed, CPedAttractor *pInputAttractor,
                                            SArray<CPedAttractor *> &attractors)
{
    if (!pInputAttractor)
        return false;

    CPedAttractor *pAttractor = NULL;
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p == pInputAttractor)
        {
            pAttractor = p;
            break;
        }
    }

    if (!pAttractor)
        return false;

    pAttractor->BroadcastArrival(pPed);
    return true;
}

bool CPedAttractorManager::DeRegisterPed(CPed *pPed, CPedAttractor *pAttractor)
{
    if (!pAttractor)
        return false;

    if (IsPedRegisteredWithEffect(pPed) != true)
        return false;

    switch (pAttractor->GetType())
    {
    case QT_SEAT:
        return DeRegisterPed(pPed, pAttractor, m_seats);
    case QT_ATM:
        return DeRegisterPed(pPed, pAttractor, m_atms);
    case QT_BUS_STOP:
        return DeRegisterPed(pPed, pAttractor, m_stops);
    case QT_PIZZA:
        return DeRegisterPed(pPed, pAttractor, m_pizzas);
    case QT_SHELTER:
        return DeRegisterPed(pPed, pAttractor, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return DeRegisterPed(pPed, pAttractor, m_triggerScripts);
    case QT_LOOK_AT:
        return DeRegisterPed(pPed, pAttractor, m_lookAts);
    case QT_SCRIPTED:
        return DeRegisterPed(pPed, pAttractor, m_scripted);
    case QT_PARK:
        return DeRegisterPed(pPed, pAttractor, m_parks);
    case QT_STEP:
        return DeRegisterPed(pPed, pAttractor, m_steps);
    }
    return false;
}

bool CPedAttractorManager::RemoveEffect(const C2dEffect *pEffect) const
{
    switch (pEffect->attr.q.m_type)
    {
    case QT_SEAT:
        RemoveEffect(pEffect, m_seats);
        break;
    case QT_ATM:
        RemoveEffect(pEffect, m_atms);
        break;
    case QT_BUS_STOP:
        RemoveEffect(pEffect, m_stops);
        break;
    case QT_PIZZA:
        RemoveEffect(pEffect, m_pizzas);
        break;
    case QT_SHELTER:
        RemoveEffect(pEffect, m_shelters);
        break;
    case QT_TRIGGER_SCRIPT:
        RemoveEffect(pEffect, m_triggerScripts);
        break;
    case QT_LOOK_AT:
        RemoveEffect(pEffect, m_lookAts);
        break;
    case QT_SCRIPTED:
        RemoveEffect(pEffect, m_scripted);
        break;
    case QT_PARK:
        RemoveEffect(pEffect, m_parks);
        break;
    case QT_STEP:
        RemoveEffect(pEffect, m_steps);
        break;
    }
    return false;
}

bool CPedAttractorManager::HasEmptySlot(const C2dEffect *pEffect, const CEntity *pEntity) const
{
    if (!pEffect)
        return false;

    if (pEffect->m_type != ET_PEDQUEUE)
        return false;

    CPedAttractor *pAttractor = NULL;
    switch (pEffect->attr.q.m_type)
    {
    case QT_ATM:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_atms);
        break;
    case QT_SEAT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_seats);
        break;
    case QT_BUS_STOP:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_stops);
        break;
    case QT_PIZZA:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_pizzas);
        break;
    case QT_SHELTER:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_shelters);
        break;
    case QT_TRIGGER_SCRIPT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_triggerScripts);
        break;
    case QT_LOOK_AT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_lookAts);
        break;
    case QT_SCRIPTED:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_scripted);
        break;
    case QT_PARK:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_parks);
        break;
    case QT_STEP:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_steps);
        break;
    }

    if (pAttractor)
        return pAttractor->HasEmptySlot();
    return true;
}

bool CPedAttractorManager::HasQueueTailArrivedAtSlot(const C2dEffect *pEffect, const CEntity *pEntity)
{
    if (!pEffect)
        return false;

    if (pEffect->m_type != ET_PEDQUEUE)
        return false;

    CPedAttractor *pAttractor = NULL;
    switch (pEffect->attr.q.m_type)
    {
    case QT_ATM:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_atms);
        break;
    case QT_SEAT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_seats);
        break;
    case QT_BUS_STOP:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_stops);
        break;
    case QT_PIZZA:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_pizzas);
        break;
    case QT_SHELTER:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_shelters);
        break;
    case QT_TRIGGER_SCRIPT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_triggerScripts);
        break;
    case QT_LOOK_AT:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_lookAts);
        break;
    case QT_SCRIPTED:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_scripted);
        break;
    case QT_PARK:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_parks);
        break;
    case QT_STEP:
        pAttractor = FindAssociatedAttractor(pEffect, pEntity, m_steps);
        break;
    }

    if (!pAttractor)
        return true;

    const int iTargetSlot = pAttractor->ComputeFreeSlot() - 1;
    const CPed *pTail = pAttractor->GetTailOfQueue();
    if (!pTail)
        return true;

    if (pTail == pAttractor->GetHeadOfQueue())
        return pTail->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_USE_ATTRACTOR) != NULL;

    CTaskComplexWaitAtAttractor *pTask =
        (CTaskComplexWaitAtAttractor *)pTail->GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_WAIT_AT_ATTRACTOR);
    if (!pTask)
        return false;
    return pTask->GetQueueSlot() == iTargetSlot;
}

bool CPedAttractorManager::BroadcastDeparture(CPed *pPed, CPedAttractor *pAttractor)
{
    if (!pAttractor)
        return false;

    if (IsPedRegisteredWithEffect(pPed) != true)
        return false;

    switch (pAttractor->GetType())
    {
    case QT_SEAT:
        return BroadcastDeparture(pPed, pAttractor, m_seats);
    case QT_ATM:
        return BroadcastDeparture(pPed, pAttractor, m_atms);
    case QT_BUS_STOP:
        return BroadcastDeparture(pPed, pAttractor, m_stops);
    case QT_PIZZA:
        return BroadcastDeparture(pPed, pAttractor, m_pizzas);
    case QT_SHELTER:
        return BroadcastDeparture(pPed, pAttractor, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return BroadcastDeparture(pPed, pAttractor, m_triggerScripts);
    case QT_LOOK_AT:
        return BroadcastDeparture(pPed, pAttractor, m_lookAts);
    case QT_SCRIPTED:
        return BroadcastDeparture(pPed, pAttractor, m_scripted);
    case QT_PARK:
        return BroadcastDeparture(pPed, pAttractor, m_parks);
    case QT_STEP:
        return BroadcastDeparture(pPed, pAttractor, m_steps);
    }
    return false;
}

bool CPedAttractorManager::BroadcastDeparture(CPed *pPed, CPedAttractor *pInputAttractor,
                                              SArray<CPedAttractor *> &attractors)
{
    if (!pInputAttractor)
        return false;

    CPedAttractor *pAttractor = NULL;
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p == pInputAttractor)
        {
            pAttractor = p;
            break;
        }
    }

    if (!pAttractor)
        return false;

    pAttractor->BroadcastDeparture(pPed);

    if (pAttractor->GetNoOfRegisteredPeds() == 0)
    {
        for (unsigned int it = 0; it < attractors.n(); it++)
        {
            CPedAttractor *p = attractors[it];
            if (p == pAttractor)
            {
                attractors.Remove(it);
                break;
            }
        }
        delete pAttractor;
    }
    return true;
}

bool CPedAttractorManager::DeRegisterPed(CPed *pPed, CPedAttractor *pInputAttractor,
                                         SArray<CPedAttractor *> &attractors)
{
    if (!pInputAttractor)
        return false;

    CPedAttractor *pAttractor = NULL;
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p == pInputAttractor)
        {
            pAttractor = p;
            break;
        }
    }

    if (!pAttractor)
        return false;

    pAttractor->DeRegisterPed(pPed);

    if (pAttractor->GetNoOfRegisteredPeds() == 0)
    {
        for (unsigned int it = 0; it < attractors.n(); it++)
        {
            CPedAttractor *p = attractors[it];
            if (p == pAttractor)
            {
                attractors.Remove(it);
                break;
            }
        }
        delete pAttractor;
    }
    return true;
}

bool CPedAttractorManager::RemoveEffect(const C2dEffect *pEffect, const SArray<CPedAttractor *> &attractors) const
{
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect)
            p->AbortPedTasks();
    }
    return false;
}

bool CPedAttractorManager::IsPedRegisteredWithEffect(CPed *pPed) const
{
    if (IsPedRegistered(pPed, m_seats))
        return true;
    if (IsPedRegistered(pPed, m_atms))
        return true;
    if (IsPedRegistered(pPed, m_stops))
        return true;
    if (IsPedRegistered(pPed, m_pizzas))
        return true;
    if (IsPedRegistered(pPed, m_shelters))
        return true;
    if (IsPedRegistered(pPed, m_triggerScripts))
        return true;
    if (IsPedRegistered(pPed, m_lookAts))
        return true;
    if (IsPedRegistered(pPed, m_scripted))
        return true;
    if (IsPedRegistered(pPed, m_parks))
        return true;
    if (IsPedRegistered(pPed, m_steps))
        return true;
    return false;
}

bool CPedAttractorManager::IsPedRegisteredWithEffect(CPed *pPed, const C2dEffect *pEffect, const CEntity *pEntity) const
{
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_seats))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_atms))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_stops))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_pizzas))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_shelters))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_triggerScripts))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_lookAts))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_scripted))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_parks))
        return true;
    if (IsPedRegisteredWithEffect(pPed, pEffect, pEntity, m_steps))
        return true;
    return false;
}

bool CPedAttractorManager::IsPedRegistered(CPed *pPed, const SArray<CPedAttractor *> &attractors) const
{
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *pAtt = attractors[i];
        if (pAtt->IsRegisteredWithPed(pPed))
            return true;
    }
    return false;
}

bool CPedAttractorManager::IsPedRegisteredWithEffect(CPed *pPed, const C2dEffect *pEffect, const CEntity *pEntity,
                                                     const SArray<CPedAttractor *> &attractors) const
{
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity && p->IsRegisteredWithPed(pPed))
            return true;
    }
    return false;
}

CPedAttractor *CPedAttractorManager::FindAssociatedAttractor(const C2dEffect *pEffect, const CEntity *pEntity,
                                                             const SArray<CPedAttractor *> &attractors) const
{
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity)
            return p;
    }
    return NULL;
}

CPedAttractor *CPedAttractorManager::RegisterPed(CPed *pPed, C2dEffect *pEffect, CEntity *pEntity, const int iMoveState,
                                                 SArray<CPedAttractor *> &attractors)
{
    CPedAttractor *pAttractor = NULL;
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity)
        {
            pAttractor = p;
            break;
        }
    }

    if (pAttractor == NULL)
    {
        switch (pEffect->attr.q.m_type)
        {
        case QT_ATM:
            pAttractor = new CPedAtmAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        case QT_SEAT:
            pAttractor = new CPedSeatAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        case QT_BUS_STOP:
            pAttractor = new CPedStopAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        case QT_PIZZA:
            pAttractor = new CPedPizzaAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        case QT_SHELTER:
            pAttractor = new CPedShelterAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        case QT_TRIGGER_SCRIPT:
            pAttractor = new CPedTriggerScriptAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        case QT_LOOK_AT:
            pAttractor = new CPedLookAtAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        case QT_SCRIPTED:
            pAttractor = new CPedScriptedAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        case QT_PARK:
            pAttractor = new CPedParkAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        case QT_STEP:
            pAttractor = new CPedStepAttractor(pEffect, pEntity, iMoveState);
            attractors.Add(pAttractor);
            break;
        default:
            break;
        }
    }

    if (pAttractor)
        pAttractor->RegisterPed(pPed);

    return pAttractor;
}

CPed *CPedAttractorManager::GetPedUsingEffect(const C2dEffect *pEffect, const CEntity *pEntity)
{
    switch (pEffect->attr.q.m_type)
    {
    case QT_ATM:
        return GetPedUsingEffect(pEffect, pEntity, m_atms);
    case QT_SEAT:
        return GetPedUsingEffect(pEffect, pEntity, m_seats);
    case QT_BUS_STOP:
        return GetPedUsingEffect(pEffect, pEntity, m_stops);
    case QT_PIZZA:
        return GetPedUsingEffect(pEffect, pEntity, m_pizzas);
    case QT_SHELTER:
        return GetPedUsingEffect(pEffect, pEntity, m_shelters);
    case QT_TRIGGER_SCRIPT:
        return GetPedUsingEffect(pEffect, pEntity, m_triggerScripts);
    case QT_LOOK_AT:
        return GetPedUsingEffect(pEffect, pEntity, m_lookAts);
    case QT_SCRIPTED:
        return GetPedUsingEffect(pEffect, pEntity, m_scripted);
    case QT_PARK:
        return GetPedUsingEffect(pEffect, pEntity, m_parks);
    case QT_STEP:
        return GetPedUsingEffect(pEffect, pEntity, m_steps);
    }
    return NULL;
}

const CPedAttractor *CPedAttractorManager::GetRelevantAttractor(const CPed *pPed, const C2dEffect *pEffect,
                                                                const CEntity *pEntity) const
{
    const CPedAttractor *p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_atms);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_seats);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_stops);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_pizzas);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_shelters);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_triggerScripts);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_lookAts);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_scripted);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_parks);
    if (p)
        return p;

    p = GetRelevantAttractor(pPed, pEffect, pEntity, m_steps);
    if (p)
        return p;

    return NULL;
}

CPed *CPedAttractorManager::GetPedUsingEffect(const C2dEffect *pEffect, const CEntity *pEntity,
                                              const SArray<CPedAttractor *> &attractors)
{
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        const CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity)
            return p->GetHeadOfQueue();
    }
    return NULL;
}

const CPedAttractor *CPedAttractorManager::GetRelevantAttractor(const CPed *pPed, const C2dEffect *pEffect,
                                                                const CEntity *pEntity,
                                                                const SArray<CPedAttractor *> &attractors) const
{
    int i;
    const int N = attractors.n();
    for (i = 0; i < N; i++)
    {
        const CPedAttractor *p = attractors[i];
        if (p->GetEffect() == pEffect && p->GetEntity() == pEntity && p->IsRegisteredWithPed(pPed))
            return p;
    }
    return NULL;
}

void CPedAttractorManager::ComputeEffectPos(const C2dEffect *pEffect, const CMatrix &mat, CVector &vPos)
{
    vPos.FromMultiply(mat, pEffect->m_posn);
}

void CPedAttractorManager::ComputeEffectUseDir(const C2dEffect *pEffect, const CMatrix &mat, CVector &vUseDir)
{
    vUseDir = Multiply3x3(mat, CVector(pEffect->attr.q.m_useDir));
}

void CPedAttractorManager::ComputeEffectQueueDir(const C2dEffect *pEffect, const CMatrix &mat, CVector &vQueueDir)
{
    vQueueDir = Multiply3x3(mat, CVector(pEffect->attr.q.m_queueDir));
}

void CPedAttractorManager::ComputeEffectForwardDir(const C2dEffect *pEffect, const CMatrix &mat, CVector &vForwardDir)
{
    vForwardDir = Multiply3x3(mat, CVector(pEffect->attr.q.m_forwardDir));
}

bool CPedAttractorManager::IsApproachable(C2dEffect *pEffect, const CMatrix &mat, const int iSlot, CPed *pPed)
{
    if (pEffect->attr.q.m_type == QT_SHELTER)
    {
        CVector vAttractorPos;
        ComputeEffectPos(pEffect, mat, vAttractorPos);
        return CWorld::GetIsLineOfSightClear(pPed->GetPosition(), vAttractorPos, true, false, false, false, false,
                                             false, false);
    }

    CVector n;
    ComputeEffectForwardDir(pEffect, mat, n);
    CVector vv;
    ComputeEffectPos(pEffect, mat, vv);
    float d = DotProduct(n, vv);
    const CVector &vPedPos = pPed->GetPosition();
    const float fDist = DotProduct(n, vPedPos) - d;
    if (fDist > 0.0f)
    {
        CVector w = vPedPos - vv;
        w.z = 0.0f;
        w.Normalise();
        const float fDot = DotProduct(w, n);
        if (fDot > 0.25f)
        {
            if (CPedGeometryAnalyser::WANDER_PATH_CLEAR ==
                CPedGeometryAnalyser::IsWanderPathClear(vPedPos, vv, 2.0f, 0))
                return true;
        }
    }
    return false;
}

SArray<CVector> CPedShelterAttractor::ms_displacements;

void CPedAttractorPedPlacer::PlacePedAtEffect(const C2dEffect &effect, CEntity *pEntity, CPed *pPed, float dist)
{
    CMatrix mat;
    if (pEntity)
        mat = pEntity->GetMatrix();
    else
        mat.SetUnity();

    CVector vAttractorPos;
    CPedAttractorManager::ComputeEffectPos(&effect, mat, vAttractorPos);
    CVector vUseDir;
    CPedAttractorManager::ComputeEffectUseDir(&effect, mat, vUseDir);
    CVector vForwardDir;
    CPedAttractorManager::ComputeEffectForwardDir(&effect, mat, vForwardDir);
    CVector vQueueDir;
    CPedAttractorManager::ComputeEffectQueueDir(&effect, mat, vQueueDir);

    CVector vScaledForwardDir = vForwardDir;
    vScaledForwardDir *= dist;
    CVector vUsePos;
    vUsePos.FromAdd(vScaledForwardDir, vAttractorPos);
    CPedPlacement::FindZCoorForPed(&vUsePos);
    pPed->SetPosition(vUsePos);

    float heading = CGeneral::GetRadianAngleBetweenPoints(vUseDir.x, vUseDir.y, 0.0f, 0.0f);
    heading = CGeneral::LimitRadianAngle(heading);
    pPed->SetDesiredHeading(heading);
    pPed->SetCurrentHeading(heading);
    pPed->SetHeading(heading);

    float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vUseDir.x, vUseDir.y, 0.0f, 0.0f);
    fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
    pPed->SetDesiredHeading(fDesiredHeading);
    pPed->SetCurrentHeading(fDesiredHeading);
}
