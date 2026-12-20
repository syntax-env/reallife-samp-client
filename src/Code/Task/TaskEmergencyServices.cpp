#include "TaskEmergencyServices.h"
#include "TaskBasic.h"
#include "TaskGoTo.h"
#include "TaskCar.h"
#include "TaskCarAccessories.h"
#include "TaskSecondary.h"
#include "TaskTypes.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Core/Accident.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Event/Events.h"
#include "../Event/EventGroup.h"
#include "../Ragdoll/IKChain.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/pedplacement.h"
#include "../Core/ropes.h"
#include "../Vehicles/Automobile.h"
#include "TaskAttack.h"

// CTaskSimpleGiveCPR

CTaskSimpleGiveCPR::CTaskSimpleGiveCPR(CAccident *pAccident)
    : m_bFirstTime(true),
      m_bIsFinished(false),
      m_pAccident(pAccident),
      m_pAnim(NULL)
{
}

CTaskSimpleGiveCPR::~CTaskSimpleGiveCPR()
{
    if (m_pAnim)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
}

bool CTaskSimpleGiveCPR::ProcessPed(CPed *pPed)
{
    if (m_bFirstTime)
    {
        m_nMedicInitialHealth = pPed->m_nHealth;
        m_bFirstTime = false;
    }
    if (m_bIsFinished)
    {
        ReviveDeadPed(pPed);
        return true;
    }
    if (m_pAnim == NULL)
        StartAnim(pPed);
    return false;
}

void CTaskSimpleGiveCPR::ReviveDeadPed(CPed *pPed) const
{
    CPed *pInjuredPed = m_pAccident->m_pInjuredPed;
    if (pInjuredPed)
    {
        m_pAccident->m_bHealed = true;
        if (pInjuredPed->m_nPedFlags.bRemoveHead == false)
        {
            g_InterestingEvents.Add(CInterestingEvents::EPedRevived, pInjuredPed);
            CEventRevived event;
            pInjuredPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }
}

void CTaskSimpleGiveCPR::StartAnim(CPed *pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_MEDIC_PED, ANIM_MEDIC_CPR, 4.0f);
    m_pAnim->SetFinishCallback(FinishGiveCPRAnimCB, this);
}

void CTaskSimpleGiveCPR::FinishGiveCPRAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleGiveCPR *p = (CTaskSimpleGiveCPR *)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

bool CTaskSimpleGiveCPR::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool abort = false;
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        abort = true;
    else if (pEvent->GetEventType() == CEventTypes::EVENT_DEATH ||
             pEvent->GetEventType() == CEventTypes::EVENT_HEALTH_REALLY_LOW ||
             pEvent->GetEventType() == CEventTypes::EVENT_ON_FIRE ||
             pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER ||
             pEvent->GetEventType() == CEventTypes::EVENT_HIT_BY_WATER_CANNON ||
             pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON ||
             pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION)
        abort = true;
    else if ((pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
              (pPed->m_nHealth <= 10.0f || m_nMedicInitialHealth - pPed->m_nHealth >= 40.0f)) ||
             pPed->m_nHealth <= 0.0f)
        abort = true;

    if (abort)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim = NULL;
        }
        return true;
    }
    return false;
}

// CTaskComplexTreatAccident

CTaskComplexTreatAccident::CTaskComplexTreatAccident(CAccident *pAccident)
    : m_pAccident(pAccident)
{
}

CTaskComplexTreatAccident::~CTaskComplexTreatAccident()
{
}

CTask *CTaskComplexTreatAccident::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING)
    {
        if (m_pAccident->m_pInjuredPed && !m_pAccident->m_pInjuredPed->m_nPedFlags.bFadeOut)
        {
            m_pAccident->m_pInjuredPed->m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GIVE_CPR, pPed);
            float fHeading = ComputeHeading(*pPed);
            pPed->SetCurrentHeading(fHeading);
            pPed->SetDesiredHeading(fHeading);
        }
    }
    return pNextSubTask;
}

CTask *CTaskComplexTreatAccident::CreateFirstSubTask(CPed *pPed)
{
    if (m_pAccident->m_pInjuredPed && !m_pAccident->m_pInjuredPed->m_nPedFlags.bFadeOut)
    {
        m_pAccident->m_pInjuredPed->m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();
        pPed->Say(CONTEXT_GLOBAL_VICTIM, 0, 1.0f, false, false, false);
        g_ikChainMan.LookAt("TaskTreatAccident", pPed, m_pAccident->m_pInjuredPed, 5000, BONETAG_HEAD, NULL, true,
                            IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
}

CTask *CTaskComplexTreatAccident::CreateSubTask(const int iSubTaskType, const CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
    {
        const float fDesiredHeading = ComputeHeading(*pPed);
        pSubTask = new CTaskSimpleAchieveHeading(fDesiredHeading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_GIVE_CPR:
        pSubTask = new CTaskSimpleGiveCPR(m_pAccident);
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    }
    return pSubTask;
}

float CTaskComplexTreatAccident::ComputeHeading(const CPed &ped) const
{
    CPed *pInjuredPed = m_pAccident->m_pInjuredPed;
    CVector pos1, pos2, pos;
    m_pAccident->m_pInjuredPed->GetBonePosition(pos1, BONETAG_HEAD, false);
    m_pAccident->m_pInjuredPed->GetBonePosition(pos2, BONETAG_PELVIS, false);
    pos = (pos1 + pos2) * 0.5f;
    float fDesiredHeading =
        CGeneral::GetRadianAngleBetweenPoints(pos.x, pos.y, ped.GetPosition().x, ped.GetPosition().y);
    fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
    return fDesiredHeading;
}

CTask *CTaskComplexTreatAccident::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

// CTaskComplexMedicTreatInjuredPed

const float CTaskComplexMedicTreatInjuredPed::ms_fDriveDist = 10.0f;
const float CTaskComplexMedicTreatInjuredPed::ms_fInjuredPedTargetRadius = 0.125f;
const float CTaskComplexMedicTreatInjuredPed::ms_fMaxTreatmentRadius = 1.0f;

CTaskComplexMedicTreatInjuredPed::CTaskComplexMedicTreatInjuredPed(CVehicle *pAmbulance, CPed *pColleague,
                                                                   const bool bIsDriver)
    : m_pAmbulance(pAmbulance),
      m_pColleague(pColleague),
      m_bIsDriver(bIsDriver),
      m_pAccident(NULL),
      m_bLeftAmbulance(false)
{
    if (m_pAmbulance)
    {
        REGREF(m_pAmbulance, (CEntity **)&m_pAmbulance);
    }
    if (m_pColleague)
    {
        REGREF(m_pColleague, (CEntity **)&m_pColleague);
    }
}

CTaskComplexMedicTreatInjuredPed::~CTaskComplexMedicTreatInjuredPed()
{
    if (m_pAccident && m_pAccident->m_pInjuredPed)
    {
        if (!m_pAccident->m_bHealed)
        {
            m_pAccident->m_bBeingDealtWith = false;
        }
    }
    TIDYREF(m_pAmbulance, (CEntity **)&m_pAmbulance);
    TIDYREF(m_pColleague, (CEntity **)&m_pColleague);
}

CTask *CTaskComplexMedicTreatInjuredPed::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        g_InterestingEvents.Add(CInterestingEvents::EEmergencyServicesArrived, pPed);
        if (m_bIsDriver)
        {
            if (m_pAccident->m_pInjuredPed && m_pAccident->m_bBeingDealtWith)
            {
                CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
            }
            else
            {
                GetNearestAccident(pPed->GetPosition());
                if (m_pAccident)
                {
                    m_pAccident->m_bBeingDealtWith = true;
                    CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
                }
                else
                {
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
                }
            }
        }
        else
        {
            GetNearestAccident(pPed->GetPosition());
            if (m_pAccident)
            {
                m_pAccident->m_bBeingDealtWith = true;
                CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
            }
            else
            {
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    {
        CVector diff = pPed->GetPosition() - m_vTarget;
        float mag2d = diff.Magnitude2D();
        if (mag2d > ms_fMaxTreatmentRadius || CMaths::Abs(diff.z) > 2.0f)
        {
            return CreateDealWithNextAccidentTask(pPed, m_pAccident);
        }
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT:
        GetNearestAccident(pPed->GetPosition());
        if (m_pAccident)
        {
            m_pAccident->m_bBeingDealtWith = true;
            CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
        }
        else
        {
            if (m_bIsDriver)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_bIsDriver)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        if (pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexMedicTreatInjuredPed::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;
    if (m_pAmbulance == NULL)
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER);
    else
        pFirstSubTask =
            CreateSubTask(!m_bIsDriver ? CTaskTypes::TASK_SIMPLE_CAR_DRIVE : CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER);
    return pFirstSubTask;
}

void CTaskComplexMedicTreatInjuredPed::GetNearestAccident(const CVector &vPos)
{
    m_pAccident = NULL;
    m_pAccident = GetAccidentManager()->GetNearestFreeAccident(vPos, true);
}

void CTaskComplexMedicTreatInjuredPed::GetNearestAccidentExceptThisOne(const CVector &vPos, CAccident *exclude)
{
    m_pAccident = NULL;
    m_pAccident = GetAccidentManager()->GetNearestFreeAccidentExceptThisOne(vPos, exclude, true);
}

void CTaskComplexMedicTreatInjuredPed::CalcTargetPosWithOffset(CPed *pMedicPed, CPed *pInjuredPed)
{
    CVector vPos1;
    CVector vPos2;
    pInjuredPed->GetBonePosition(vPos1, BONETAG_L_THIGH, false);
    pInjuredPed->GetBonePosition(vPos2, BONETAG_R_THIGH, false);
    m_vTarget = (vPos1 + vPos2) * 0.5f;
}

CTask *CTaskComplexMedicTreatInjuredPed::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            GetNearestAccident(pPed->GetPosition());
            if (m_pAccident)
            {
                m_pAccident->m_bBeingDealtWith = true;
                CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT);
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (!m_pAccident || !m_pAccident->m_pInjuredPed)
            {
                m_pAccident = NULL;
                pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER);
            }
            else
            {
                const CVector &vAmbulancePos = m_pAmbulance->GetPosition();
                CVector vDiff;
                vDiff.FromSubtract(vAmbulancePos, m_vTarget);
                const float fDiffSqr = vDiff.MagnitudeSqr();
                if (fDiffSqr < ms_fDriveDist * ms_fDriveDist)
                {
                    pPed->Say(CONTEXT_GLOBAL_VAN, 0, 1.0f, false, false, false);
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
                }
            }
        }
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        if (m_pAccident && m_pAccident->m_pInjuredPed)
        {
            CTaskComplexGoToPointAndStandStill *gotoTask = (CTaskComplexGoToPointAndStandStill *)m_pSubTask;
            if (gotoTask->GetMoveState() != PEDMOVE_WALK && (m_vTarget - pPed->GetPosition()).MagnitudeSqr() < 25.0f)
            {
                for (int e = 0; e < CEntityScanner::MAX_NUM_ENTITIES; e++)
                {
                    CEntity *vehicle = pPed->GetPedIntelligence()->GetNearbyVehicles()[e];
                    if (vehicle)
                    {
                        if (CPedGeometryAnalyser::IsEntityBlockingTarget(vehicle, m_vTarget,
                                                                         ms_fInjuredPedTargetRadius))
                        {
                            return CreateDealWithNextAccidentTask(pPed, NULL);
                        }
                    }
                }
                CalcTargetPosWithOffset(pPed, m_pAccident->m_pInjuredPed);
                gotoTask->SetMoveState(PEDMOVE_WALK);
                gotoTask->SetTarget(m_vTarget);
            }
        }
        else
        {
            pReturnTask = CreateDealWithNextAccidentTask(pPed, NULL);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (m_bIsDriver)
            {
                if (m_pAmbulance->IsPassenger(m_pColleague))
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER);
            }
            else if (!m_bLeftAmbulance)
            {
                bool bHasTarget = false;
                if (m_pColleague)
                {
                    CTask *pTaskColleague = m_pColleague->GetPedIntelligence()->GetTaskActive();
                    if (pTaskColleague &&
                        pTaskColleague->GetTaskType() == CTaskTypes::TASK_COMPLEX_MEDIC_TREAT_INJURED_PED)
                    {
                        CTaskComplexMedicTreatInjuredPed *pTaskMedic =
                            (CTaskComplexMedicTreatInjuredPed *)pTaskColleague;
                        if (pTaskMedic->m_pAccident && pTaskMedic->m_pAccident->m_pInjuredPed)
                        {
                            m_vTarget = pTaskMedic->m_vTarget;
                            bHasTarget = true;
                        }
                    }
                }
                if (bHasTarget)
                {
                    const CVector &vAmbulancePos = m_pAmbulance->GetPosition();
                    CVector vDiff;
                    vDiff.FromSubtract(vAmbulancePos, m_vTarget);
                    const float fDiffSqr = vDiff.MagnitudeSqr();
                    if (fDiffSqr < ms_fDriveDist * ms_fDriveDist)
                    {
                        pPed->Say(CONTEXT_GLOBAL_VAN, 0, 1.0f, false, false, false);
                        pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
                    }
                }
            }
        }
        break;
    }
    return pReturnTask;
}

CTask *CTaskComplexMedicTreatInjuredPed::CreateDealWithNextAccidentTask(CPed *pMedicPed, CAccident *exclude)
{
    CTask *pReturnTask = NULL;
    GetNearestAccidentExceptThisOne(pMedicPed->GetPosition(), exclude);
    if (m_pAccident && m_pAccident->m_pInjuredPed)
    {
        m_pAccident->m_bBeingDealtWith = true;
        CalcTargetPosWithOffset(pMedicPed, m_pAccident->m_pInjuredPed);
        if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
        {
            CTaskComplexGoToPointAndStandStill *pTaskGoToPointAndStandStill =
                (CTaskComplexGoToPointAndStandStill *)m_pSubTask;
            pTaskGoToPointAndStandStill->SetTarget(m_vTarget);
            pTaskGoToPointAndStandStill->SetMoveState(PEDMOVE_RUN);
            pReturnTask = pTaskGoToPointAndStandStill;
        }
        else
        {
            // original bug: the new task is dropped (it leaks, and NULL is returned)
            CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
        }
    }
    else
    {
        if (m_bIsDriver)
            pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
        else
            pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
    }
    return pReturnTask;
}

CTask *CTaskComplexMedicTreatInjuredPed::CreateSubTask(const int iSubTaskType)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER:
        pSubTask = new CTaskComplexCarDriveWander(m_pAmbulance, 2, 30.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        pSubTask = new CTaskComplexDriveToPoint(m_pAmbulance, m_vTarget, 30.0f, CTaskComplexDriveToPoint::MODE_NORMAL,
                                                -1, -1.0f, CAutoPilot::DRIVINGMODE_AVOIDCARS);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pSubTask = new CTaskSimpleCarDrive(m_pAmbulance, NULL, false);
        break;
    case CTaskTypes::TASK_COMPLEX_WANDER:
        pSubTask = new CTaskComplexWanderMedic(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8));
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToPointAndStandStill(PEDMOVE_RUN, m_vTarget, ms_fInjuredPedTargetRadius,
                                                          CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance,
                                                          false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pSubTask = new CTaskComplexEnterCarAsPassenger(m_pAmbulance, CAR_DOOR_LR, false);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        pSubTask = new CTaskComplexEnterCarAsDriver(m_pAmbulance);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(10000, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_TREAT_ACCIDENT:
        pSubTask = new CTaskComplexTreatAccident(m_pAccident);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        m_bLeftAmbulance = true;
        pSubTask = new CTaskComplexLeaveCar(m_pAmbulance, 0, 0, true, false);
        break;
    }
    return pSubTask;
}

// CTaskComplexPresentIDToCop

CTaskComplexPresentIDToCop::CTaskComplexPresentIDToCop(CPed *pHassleCop)
    : m_pHassleCop(pHassleCop)
{
    REGREF(m_pHassleCop, (CEntity **)&m_pHassleCop);
}

CTaskComplexPresentIDToCop::~CTaskComplexPresentIDToCop()
{
    TIDYREF(m_pHassleCop, (CEntity **)&m_pHassleCop);
}

CTask *CTaskComplexPresentIDToCop::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pPed->Say(CONTEXT_GLOBAL_CRIMINAL_PLEAD, 0, 1.0f, false, false, false);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_HANDS_UP, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_HANDS_UP:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexPresentIDToCop::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING, pPed);
}

CTask *CTaskComplexPresentIDToCop::ControlSubTask(CPed *pPed)
{
    if (m_pHassleCop == NULL)
    {
        return NULL;
    }
    return m_pSubTask;
}

CTask *CTaskComplexPresentIDToCop::CreateSubTask(const int iSubTaskType, const CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        pSubTask = new CTaskSimpleAchieveHeading(ComputeTargetHeading(*pPed),
                                                 CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        break;
    case CTaskTypes::TASK_SIMPLE_HANDS_UP:
        pSubTask = new CTaskSimpleHandsUp(3000);
        break;
    }
    return pSubTask;
}

float CTaskComplexPresentIDToCop::ComputeTargetHeading(const CPed &ped) const
{
    float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(
        m_pHassleCop->GetPosition().x, m_pHassleCop->GetPosition().y, ped.GetPosition().x, ped.GetPosition().y);
    fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);
    return fDesiredHeading;
}

// CTaskComplexDriveFireTruck

CTaskComplexDriveFireTruck::CTaskComplexDriveFireTruck(CVehicle *pVehicle, CPed *pColleague, const bool bIsDriver)
    : m_pVehicle(pVehicle),
      m_bIsDriver(bIsDriver),
      m_pColleague(pColleague),
      m_pNearestFire(NULL)
{
    if (m_pVehicle)
    {
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
    }
    if (m_pColleague)
    {
        REGREF(m_pColleague, (CEntity **)&m_pColleague);
    }
}

CTaskComplexDriveFireTruck::~CTaskComplexDriveFireTruck()
{
    TIDYREF(m_pVehicle, (CEntity **)&m_pVehicle);
    TIDYREF(m_pColleague, (CEntity **)&m_pColleague);
}

CTask *CTaskComplexDriveFireTruck::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_USE_WATER_CANNON, pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_USE_WATER_CANNON:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            pNextSubTask = CreateFirstSubTask(pPed);
        }
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexDriveFireTruck::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        if (m_bIsDriver)
        {
            m_pNearestFire = gFireManager.FindNearestFire(m_pVehicle->GetPosition(), true, true);
            if (m_pNearestFire)
            {
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT, pPed);
            }
            else
            {
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER, pPed);
            }
        }
        else
        {
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
        }
    }
    else
    {
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    }
}

CTask *CTaskComplexDriveFireTruck::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (!pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle)
    {
        return CreateFirstSubTask(pPed);
    }
    if (pReturnTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT)
    {
        if (m_bIsDriver)
        {
            if (m_pNearestFire->m_bBeingExtinguished)
            {
                CFire *pNearestFire = gFireManager.FindNearestFire(m_pVehicle->GetPosition(), true, true);
                if (pNearestFire == NULL)
                {
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER, pPed);
                }
                else if (pNearestFire != m_pNearestFire)
                {
                    m_pNearestFire = pNearestFire;
                    CTaskComplexDriveToPoint *pSubTask = (CTaskComplexDriveToPoint *)m_pSubTask;
                    pSubTask->SetTarget(pNearestFire->m_vLocation);
                }
            }
        }
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER)
    {
        if (m_bIsDriver)
        {
            CFire *pNearestFire = gFireManager.FindNearestFire(m_pVehicle->GetPosition(), true, true);
            if (pNearestFire)
            {
                pReturnTask = CreateFirstSubTask(pPed);
            }
        }
    }
    return pReturnTask;
}

CTask *CTaskComplexDriveFireTruck::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_TO_POINT:
        pSubTask = new CTaskComplexDriveToPoint(m_pVehicle, m_pNearestFire->m_vLocation, 30.0f,
                                                CTaskComplexDriveToPoint::MODE_NORMAL, -1, 25.0f,
                                                CAutoPilot::DRIVINGMODE_AVOIDCARS);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pSubTask = new CTaskSimpleCarDrive(m_pVehicle, NULL, false);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_WANDER:
        pSubTask = new CTaskComplexCarDriveWander(m_pVehicle, 0, 10.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_USE_WATER_CANNON:
        pSubTask = new CTaskComplexUseWaterCannon(m_pNearestFire);
        break;
    }
    return pSubTask;
}

// CTaskComplexUseSwatRope

const float CTaskComplexUseSwatRope::ms_fJumpHeight = 2.0f;
const float CTaskComplexUseSwatRope::ms_fRopeSpeed = 0.003f;
const float CTaskComplexUseSwatRope::ms_fAbseilSpeed = -0.03f;
const float CTaskComplexUseSwatRope::ms_fAbseilTurnSpeed = -0.05f;

CTaskComplexUseSwatRope::CTaskComplexUseSwatRope(const int iRopeID)
    : m_iRopeID(iRopeID),
      m_fPositionAlongRope(0.0f),
      m_pHeli(NULL)
{
    m_bAbseilingFromHeli = false;
}

CTaskComplexUseSwatRope::CTaskComplexUseSwatRope(const int iRopeID, CHeli *pHeli)
    : m_iRopeID(iRopeID),
      m_fPositionAlongRope(0.0f)
{
    m_bAbseilingFromHeli = true;
    m_pHeli = pHeli;
    REGREF(m_pHeli, (CEntity **)&m_pHeli);
}

CTaskComplexUseSwatRope::~CTaskComplexUseSwatRope()
{
    if (m_bAbseilingFromHeli && m_pHeli)
    {
        m_pHeli->CleanUpOldReference((CEntity **)&m_pHeli);
    }
}

bool CTaskComplexUseSwatRope::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE || pEvent->GetEventType() == CEventTypes::EVENT_DEATH ||
        pEvent->GetEventType() == CEventTypes::EVENT_HEALTH_REALLY_LOW ||
        pEvent->GetEventType() == CEventTypes::EVENT_ON_FIRE || pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER ||
        pEvent->GetEventType() == CEventTypes::EVENT_HIT_BY_WATER_CANNON ||
        pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION ||
        pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON || pPed->GetHealth() < 20.0f)
    {
        if (m_pSubTask->MakeAbortable(pPed, iPriority, pEvent) == true)
        {
            pPed->SetUsesCollision(true);
            pPed->SetIsStanding(false);
            pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
            return true;
        }
    }
    return false;
}

CTask *CTaskComplexUseSwatRope::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ABSEIL:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    case CTaskTypes::TASK_NONE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexUseSwatRope::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_ABSEIL, pPed);
}

CTask *CTaskComplexUseSwatRope::ControlSubTask(CPed *pPed)
{
    if (m_bAbseilingFromHeli)
    {
        if (m_pHeli == NULL || m_pHeli->AutoPilot.Mission == CAutoPilot::MISSION_HELI_CRASH_AND_BURN ||
            m_pHeli->m_nHealth <= 0.0f)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                pPed->SetUsesCollision(true);
                pPed->SetIsStanding(false);
                pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
                return NULL;
            }
        }
    }
    CTask *pReturnTask = m_pSubTask;
    switch (pReturnTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_ABSEIL:
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        CVector vecRoadHeight = pPed->GetPosition();
        CPedPlacement::FindZCoorForPed(&vecRoadHeight);
        if (pPed->GetPosition().z - ms_fJumpHeight < vecRoadHeight.z)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                pReturnTask = CreateSubTask(CTaskTypes::TASK_NONE, pPed);
            }
        }
        else
        {
            m_fPositionAlongRope += CTimer::GetTimeStep() * ms_fRopeSpeed;
            CVector Temp;
            if (CRopes::FindCoorsAlongRope(m_iRopeID, m_fPositionAlongRope, &Temp, NULL) == true)
            {
                pPed->SetPosition(Temp);
                const float fCurrentHeading = pPed->GetCurrentHeading();
                const float fNewHeading = fCurrentHeading + CTimer::GetTimeStep() * ms_fAbseilTurnSpeed;
                pPed->SetDesiredHeading(fNewHeading);
                pPed->m_vecMoveSpeed.z = ms_fAbseilSpeed;
                pPed->Say(CONTEXT_GLOBAL_ROPE, 0, 1.0f, false, false, false);
            }
            else if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                pReturnTask = CreateSubTask(CTaskTypes::TASK_NONE, pPed);
            }
        }
        break;
    }
    }
    return pReturnTask;
}

CTask *CTaskComplexUseSwatRope::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_ABSEIL:
        pSubTask = new CTaskSimpleAbseil();
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pSubTask = new CTaskSimplePause(100000);
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    case CTaskTypes::TASK_FINISHED:
        pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        pPed->SetUsesCollision(true);
        break;
    }
    return pSubTask;
}

// CTaskComplexUseWaterCannon

CTaskComplexUseWaterCannon::CTaskComplexUseWaterCannon(CFire *pFire)
    : m_pFire(pFire)
{
}

CTaskComplexUseWaterCannon::~CTaskComplexUseWaterCannon()
{
}

CTask *CTaskComplexUseWaterCannon::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexUseWaterCannon::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
}

CTask *CTaskComplexUseWaterCannon::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (pReturnTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
    {
        if (ExtinguishFire(pPed))
        {
            pReturnTask = new CTaskSimpleCarDriveTimed(pPed->m_pMyVehicle, 0);
        }
    }
    return pReturnTask;
}

bool CTaskComplexUseWaterCannon::ExtinguishFire(CPed *pPed)
{
    if (pPed->m_pMyVehicle->GetStatus() == STATUS_PHYSICS)
    {
        if (m_pFire->m_bActive)
        {
            ((CAutomobile *)pPed->m_pMyVehicle)->FireTruckControl(m_pFire);
            return false;
        }
    }
    return true;
}

// CTaskComplexExtinguishFireOnFoot

CTaskComplexExtinguishFireOnFoot::CTaskComplexExtinguishFireOnFoot(const CVector &vFirePos)
    : m_vFirePos(vFirePos)
{
}

CTaskComplexExtinguishFireOnFoot::~CTaskComplexExtinguishFireOnFoot()
{
}

CTask *CTaskComplexExtinguishFireOnFoot::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        p = new CTaskSimpleGunControl(NULL, &m_vFirePos, NULL, FTASK_FIRE_CLIP, 1, -1);
        break;
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        p = CreateFirstSubTask(pPed);
        break;
    }
    return p;
}

CTask *CTaskComplexExtinguishFireOnFoot::CreateFirstSubTask(CPed *pPed)
{
    CFire *pFire = FindNearestFire(pPed);
    if (pFire)
    {
        m_vFirePos = pFire->m_vLocation;
        return new CTaskComplexGoToPointAndStandStill(PEDMOVE_RUN, pFire->m_vLocation, 2.0f,
                                                      CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false,
                                                      false);
    }
    return NULL;
}

CTask *CTaskComplexExtinguishFireOnFoot::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CFire *CTaskComplexExtinguishFireOnFoot::FindNearestFire(CPed *pPed)
{
    CFire *pFire = gFireManager.FindNearestFire(pPed->GetPosition(), false, true);
    if (pFire == NULL)
        return NULL;
    CVector vDiff;
    vDiff.FromSubtract(pPed->GetPosition(), pFire->m_vLocation);
    const float f2 = vDiff.MagnitudeSqr();
    if (f2 >= 10.0f * 10.0f)
        pFire = NULL;
    return pFire;
}
