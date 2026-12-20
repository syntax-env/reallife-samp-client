#include "TaskThreatResponse.h"
#include "../Animation/AnimManagerData.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Ragdoll/IKChain.h"
#include "../Weapons/WeaponInfo.h"
#include "TaskAnims.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskFlee.h"
#include "TaskGangs.h"
#include "TaskGoTo.h"

const int CTaskComplexInvestigateDeadPed::ms_iMaxSeekTime = 10000;
const int CTaskComplexInvestigateDeadPed::ms_iMinLookTime = 5000;
const int CTaskComplexInvestigateDeadPed::ms_iMaxLookTime = 7000;

CTaskComplexInvestigateDeadPed::CTaskComplexInvestigateDeadPed(CPed *pDeadPed)
    : m_pDeadPed(pDeadPed),
      m_vTargetPos(0, 0, 0),
      m_fTargetHeading(0),
      m_vStartPos(0, 0, 0),
      m_iLookTime(0)
{
    if (m_pDeadPed)
        REGREF(m_pDeadPed, (CEntity **)&m_pDeadPed);
}

CTaskComplexInvestigateDeadPed::~CTaskComplexInvestigateDeadPed()
{
    if (m_pDeadPed)
        m_pDeadPed->CleanUpOldReference((CEntity **)&m_pDeadPed);
}

void CTaskComplexInvestigateDeadPed::ComputeTargetPos(CPed *pPed, CVector &vTargetPos)
{
    CVector vec = pPed->GetPosition() - m_pDeadPed->GetPosition();
    vec.z = 0;
    vec.Normalise();

    vTargetPos = m_pDeadPed->GetPosition() + 2.0f * vec;
}

CTask *CTaskComplexInvestigateDeadPed::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        m_fTargetHeading = CGeneral::GetRadianAngleBetweenPoints(
            m_pDeadPed->GetPosition().x, m_pDeadPed->GetPosition().y, pPed->GetPosition().x, pPed->GetPosition().y);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        g_ikChainMan.LookAt("TaskInvDeadPed", pPed, m_pDeadPed, m_iLookTime, BONETAG_HEAD, NULL, false,
                            IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ANIM, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_ANIM:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    default:
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexInvestigateDeadPed::CreateFirstSubTask(CPed *pPed)
{
    m_vStartPos = pPed->GetPosition();
    m_iLookTime = CGeneral::GetRandomNumberInRange(ms_iMinLookTime, ms_iMaxLookTime);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
}

CTask *CTaskComplexInvestigateDeadPed::ControlSubTask(CPed *pPed)
{
    if (m_pDeadPed == NULL)
        return NULL;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
    {
        if (m_timer.IsOutOfTime())
            return NULL;

        {
            CTaskComplexGoToPointAndStandStill *p = (CTaskComplexGoToPointAndStandStill *)m_pSubTask;
            CVector vLastTargetPos = m_vTargetPos;
            CVector vNewTargetPos;
            ComputeTargetPos(pPed, vNewTargetPos);
            CVector vDiff;
            vDiff.FromSubtract(vNewTargetPos, vLastTargetPos);
            const float f2 = vDiff.MagnitudeSqr();
            if (f2 > 1.0f)
            {
                m_vTargetPos = vNewTargetPos;
                p->SetTarget(m_vTargetPos, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                             CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance);
            }
        }
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_ANIM)
    {
        pPed->Say(CONTEXT_GLOBAL_SHOCKED, 0, 1.0f, false, false, false);
    }

    return m_pSubTask;
}

CTask *CTaskComplexInvestigateDeadPed::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(1000, false, false, 8.0f);
        g_ikChainMan.LookAt("TaskInvDeadPed", pPed, m_pDeadPed, 1000, BONETAG_HEAD, NULL, false, IK_LOOK_AT_SPEED,
                            IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        ComputeTargetPos(pPed, m_vTargetPos);
        pSubTask = new CTaskComplexGoToPointAndStandStill(
            PEDMOVE_RUN, m_vTargetPos, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
            CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED:
        pSubTask = new CTaskComplexSignalAtPed(m_pDeadPed, -1, false);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pSubTask = new CTaskSimpleAchieveHeading(m_fTargetHeading, 0.5f, 0.2f);
        break;
    case CTaskTypes::TASK_SIMPLE_ANIM:
        pSubTask = new CTaskSimpleRunAnim(pPed->m_motionAnimGroup, ANIM_STD_ROADCROSS, 4.0f, false);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        pSubTask = new CTaskSimpleGoToPoint(PEDMOVE_WALK, m_vStartPos, CTaskSimpleGoTo::ms_fTargetRadius, false, false);
        break;
    default:
        break;
    }
    return pSubTask;
}

CTaskComplexReactToGunAimedAt::CTaskComplexReactToGunAimedAt(CPed *pAggressorPed)
    : m_pAggressorPed(pAggressorPed)
{
    if (m_pAggressorPed)
        REGREF(m_pAggressorPed, (CEntity **)&m_pAggressorPed);
}

CTaskComplexReactToGunAimedAt::~CTaskComplexReactToGunAimedAt()
{
    if (m_pAggressorPed)
        m_pAggressorPed->CleanUpOldReference((CEntity **)&m_pAggressorPed);
}

CTask *CTaskComplexReactToGunAimedAt::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        if (pPed->m_pPedStats->m_nStatFlags & 0x80)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_COWER, pPed);
        else
        {
            pPed->Say(CONTEXT_GLOBAL_GUN_COOL, 0, 1.0f, false, false, false);
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_HANDS_UP, pPed);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_COWER:
        pPed->Say(CONTEXT_GLOBAL_GUN_RUN, 0, 1.0f, false, false, false);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_HANDS_UP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_WANDER:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    default:
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexReactToGunAimedAt::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
}

CTask *CTaskComplexReactToGunAimedAt::ControlSubTask(CPed *pPed)
{
    if (m_pAggressorPed == NULL)
        return NULL;

    CTask *pReturnTask = m_pSubTask;
    if (pReturnTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER && m_timer.IsOutOfTime() &&
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        pReturnTask = NULL;
    return pReturnTask;
}

CTask *CTaskComplexReactToGunAimedAt::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        int iPauseTime = 0;
        if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
            iPauseTime = CGeneral::GetRandomNumberInRange(1000, 2000);
        pSubTask = new CTaskSimplePause(iPauseTime);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
    {
        CVector vDir;
        vDir.FromSubtract(m_pAggressorPed->GetPosition(), pPed->GetPosition());
        float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
        fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
        pPed->SetDesiredHeading(fDesiredHeading);
        pSubTask = new CTaskSimpleAchieveHeading(fDesiredHeading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_COWER:
        pSubTask = new CTaskSimpleCower();
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY:
        pSubTask = new CTaskComplexSmartFleeEntity(
            m_pAggressorPed, false, CTaskComplexSmartFleeEntity::ms_fSafeDistance,
            CTaskComplexSmartFleeEntity::ms_iFleeTime, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        break;
    case CTaskTypes::TASK_SIMPLE_HANDS_UP:
        pSubTask = new CTaskSimpleHandsUp(CGeneral::GetRandomNumberInRange(3000, 5000));
        break;
    case CTaskTypes::TASK_COMPLEX_WANDER:
    {
        const UINT8 iDir = CGeneral::GetNodeHeadingFromVector(pPed->GetPosition().x - m_pAggressorPed->GetPosition().x,
                                                              pPed->GetPosition().y - m_pAggressorPed->GetPosition().y);
        pSubTask = new CTaskComplexWanderStandard(PEDMOVE_WALK, iDir, true);
        m_timer.Set(CTimer::GetTimeInMilliseconds(), 10000);
        break;
    }
    default:
        break;
    }
    return pSubTask;
}

const int CTaskComplexWaitForBackup::ms_iTimer = 20000;

CTaskComplexWaitForBackup::CTaskComplexWaitForBackup(CPed *pAggressorPed, CPed *pBackupPed, const float fWaitDistance)
    : m_pAggressorPed(pAggressorPed),
      m_pBackupPed(pBackupPed),
      m_fWaitDistance(fWaitDistance)
{
    if (m_pAggressorPed)
    {
        REGREF(m_pAggressorPed, (CEntity **)&m_pAggressorPed);
    }
    if (m_pBackupPed)
    {
        REGREF(m_pBackupPed, (CEntity **)&m_pBackupPed);
    }
}

CTaskComplexWaitForBackup::~CTaskComplexWaitForBackup()
{
    TIDYREF(m_pAggressorPed, (CEntity **)&m_pAggressorPed);
    TIDYREF(m_pBackupPed, (CEntity **)&m_pBackupPed);
}

CTask *CTaskComplexWaitForBackup::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        if (CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), 1)->GetWeaponFireType() ==
            FIRETYPE_INSTANT_HIT)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        if (m_pBackupPed && m_pBackupPed->IsAlive() && !m_timer.IsOutOfTime())
        {
            float DistSquaredToDisPed;
            CVector vDiff;
            vDiff.FromSubtract(pPed->GetPosition(), m_pBackupPed->GetPosition());
            vDiff.z = 0;
            DistSquaredToDisPed = vDiff.MagnitudeSqr();
            if (DistSquaredToDisPed < m_fWaitDistance * m_fWaitDistance)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
        }
        break;
    default:
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexWaitForBackup::CreateFirstSubTask(CPed *pPed)
{
    m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iTimer);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
}

CTask *CTaskComplexWaitForBackup::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexWaitForBackup::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        int iPauseTime = 0;
        if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
            iPauseTime = CGeneral::GetRandomNumberInRange(1000, 2000);
        pSubTask = new CTaskSimplePause(iPauseTime);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
    {
        CVector vDir;
        vDir.FromSubtract(m_pAggressorPed->GetPosition(), pPed->GetPosition());
        float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
        fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
        pPed->SetDesiredHeading(fDesiredHeading);
        pSubTask = new CTaskSimpleAchieveHeading(fDesiredHeading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        pSubTask = new CTaskSimpleGunControl(m_pAggressorPed, NULL, NULL, FTASK_FIRE_1_BURST, 100, 2000);
        break;
    default:
        break;
    }
    return pSubTask;
}

CTaskComplexExtinguishFires::CTaskComplexExtinguishFires()
    : m_pFire(NULL)
{
}

CTaskComplexExtinguishFires::~CTaskComplexExtinguishFires()
{
}

CTask *CTaskComplexExtinguishFires::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    CFire *pFire;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pFire = GetNearestFire(pPed);
        if (m_pFire == pFire)
        {
            if (pPed->GetWeapon() && pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_EXTINGUISHER)
                p = new CTaskSimpleGunControl(NULL, &pFire->m_vLocation, NULL, FTASK_FIRE_CONTINUOUS, 1, -1);
            else
                p = new CTaskSimpleStandStill(2000, false, false, 8.0f);
        }
        else
            p = CreateFirstSubTask(pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        pFire = GetNearestFire(pPed);
        if (pFire == m_pFire)
        {
            pFire->Extinguish();
            m_pFire = NULL;
        }
        p = CreateFirstSubTask(pPed);
        break;
    default:
        break;
    }
    return p;
}

CTask *CTaskComplexExtinguishFires::CreateFirstSubTask(CPed *pPed)
{
    CFire *pFire = GetNearestFire(pPed);
    if (pFire)
    {
        m_pFire = pFire;
        return new CTaskComplexGoToPointAndStandStill(PEDMOVE_RUN, pFire->m_vLocation, 1.5f,
                                                      CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false,
                                                      false);
    }
    else
    {
        m_pFire = NULL;
        return NULL;
    }
}

CTask *CTaskComplexExtinguishFires::ControlSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GUN_CTRL)
    {
        CFire *pFire = GetNearestFire(pPed);
        if (pFire != m_pFire)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                return CreateFirstSubTask(pPed);
        }
        else
            return m_pSubTask;
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
    {
        CFire *pFire = GetNearestFire(pPed);
        if (pFire == NULL)
            return NULL;

        if (m_pFire != pFire)
        {
            m_pFire = pFire;
            ((CTaskComplexGoToPointAndStandStill *)m_pSubTask)
                ->SetTarget(pFire->m_vLocation, 1.5f, CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance);
        }
    }
    return m_pSubTask;
}

CFire *CTaskComplexExtinguishFires::GetNearestFire(CPed *pPed) const
{
    CFire *pFire = gFireManager.FindNearestFire(pPed->GetPosition(), false, false);
    if (pFire)
    {
        CVector vDiff;
        vDiff.FromSubtract(pPed->GetPosition(), pFire->m_vLocation);
        const float f2 = vDiff.MagnitudeSqr();
        if (f2 > CNearbyFireScanner::ms_fNearbyFireRange * CNearbyFireScanner::ms_fNearbyFireRange)
            pFire = NULL;
    }
    return pFire;
}
