// Shapes that mattered: MakeAbortable's event tests are `||` chains, not switches (the line table's columns for the
// jump tables' range checks fall on an `||`), and the precheck is an `if` with the second chain in its `else if`, which
// keeps clang from folding it into the second chain's table; CopInCar::CreateSubTask has an empty TASK_FINISHED case
// first (removed by SimplifyCFG, which moves the last case into its slot and so sets the literal pool order; which
// label it was is unconfirmed, any value no other case uses gives the same code). KillCriminal's ControlSubTask and
// CreateNextSubTask follow the line table's nesting (tab columns): the bike drive-by block is outside the driver's
// branch, the distance tests go through DirToTarget/DistToTarget, and the getting-in tests are separate else-ifs.
#include "TaskPolice.h"
#include "TaskAnims.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskCarAccessories.h"
#include "TaskCarUtils.h"
#include "TaskJumpFall.h"
#include "TaskManager.h"
#include "TaskSeekEntity.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/General.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Collision/ColModel.h"
#include "../Core/player.h"
#include "../Core/LoadMonitor.h"
#include "../Core/Timer.h"
#include "../Control/carctrl.h"
#include "../Control/carai.h"
#include "../Vehicles/handlingMgr.h"
#include "TaskGoTo.h"
#include "../Peds/copped.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/zonecull.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"

CTaskSimpleArrestPed::CTaskSimpleArrestPed(CPed *pPed)
    : CTaskSimple(),
      m_pArrestedPed(pPed),
      m_bIsFinished(false),
      m_pAnim(NULL)
{
    if (m_pArrestedPed)
        REGREF(m_pArrestedPed, (CEntity **)&m_pArrestedPed);
}

CTaskSimpleArrestPed::~CTaskSimpleArrestPed()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    TIDYREF(m_pArrestedPed, (CEntity **)&m_pArrestedPed);

    if (m_pAnim)
    {
        if (m_pArrestedPed)
        {
            if (!m_pArrestedPed->IsPlayer())
            {
                if (m_pArrestedPed->m_nPedFlags.bInVehicle)
                {
                    if (m_pArrestedPed->GetPedState() == PED_ARRESTED)
                        m_pArrestedPed->SetPedState(PED_DRIVING);
                }
            }
        }
    }
}

bool CTaskSimpleArrestPed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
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

    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        CEventDamage *pEventDamage = (CEventDamage *)pEvent;
        if (pEventDamage->HasKilledPed())
        {
            if (m_pArrestedPed->m_nPedFlags.bInVehicle)
                m_pArrestedPed->SetPedState(PED_DRIVING);
            else
                m_pArrestedPed->SetPedState(PED_NONE);
            m_pArrestedPed->m_nPedFlags.bIsBeingArrested = false;
        }
        return true;
    }

    return false;
}

void CTaskSimpleArrestPed::FinishAnimArrestPedCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleArrestPed *pTask = (CTaskSimpleArrestPed *)pData;
    pTask->m_bIsFinished = true;
    pTask->m_pAnim = NULL;
}

void CTaskSimpleArrestPed::StartAnim(CPed *pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_ARREST, 4.0f);
    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
    m_pAnim->SetDeleteCallback(FinishAnimArrestPedCB, this);

    if (m_pArrestedPed->IsPlayer() == true)
        pPed->Say(CONTEXT_GLOBAL_ARREST, 0, 1.0f, true, true, true);

    if (m_pArrestedPed->CanSetPedState() == true)
        m_pArrestedPed->SetPedState(PED_ARRESTED);

    if (pPed->GetPedType() == PEDTYPE_COP &&
        (m_pArrestedPed->GetPedType() == PEDTYPE_PLAYER1 || m_pArrestedPed->GetPedType() == PEDTYPE_PLAYER2))
    {
        CPlayerPedData *pPlayerData = m_pArrestedPed->GetPlayerData();
        if (pPlayerData->m_ArrestingOfficer == NULL)
        {
            pPlayerData->m_ArrestingOfficer = (CCopPed *)pPed;
            REGREF(pPed, (CEntity **)&pPlayerData->m_ArrestingOfficer);
        }
    }

    m_pArrestedPed->m_nPedFlags.bIsBeingArrested = true;

    pPed->SetPedState(PED_ARREST_PLAYER);
}

bool CTaskSimpleArrestPed::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return false;

    if (m_pAnim == NULL)
    {
        if (pPed->GetWeapon()->IsTypeMelee() == true)
        {
            pPed->GiveWeapon(WEAPONTYPE_PISTOL, 10, false);
            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        }
        StartAnim(pPed);
    }
    else
    {
        CVector vecArrestedPedTorsoPosn;
        if (m_pArrestedPed)
            m_pArrestedPed->GetBonePosition(vecArrestedPedTorsoPosn, BONETAG_SPINE1, false);

        pPed->m_fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(
            vecArrestedPedTorsoPosn.x, vecArrestedPedTorsoPosn.y, pPed->GetPosition().x, pPed->GetPosition().y);
        pPed->m_fCurrentHeading = pPed->m_fDesiredHeading;
        pPed->SetOrientation(0.0f, 0.0f, pPed->m_fCurrentHeading);

        pPed->m_ik.PointGunAtPosition(vecArrestedPedTorsoPosn, m_pAnim->GetBlendAmount());
    }

    return false;
}

const float CTaskComplexArrestPed::ms_fArrestRange = 3.0f;
const float CTaskComplexArrestPed::ms_fArrestAssistRange = 4.0f;

CTaskComplexArrestPed::CTaskComplexArrestPed(CPed *pTargetPed)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed),
      m_pVehicleAttemptedWithLockedDoor(NULL)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexArrestPed::~CTaskComplexArrestPed()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskComplexArrestPed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexArrestPed::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;

    if (m_pTargetPed == NULL)
        return NULL;

    if (m_pTargetPed->m_nPedFlags.bIsBeingArrested && m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_ARREST_PED)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
        {
            if (((CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard> *)m_pSubTask)->AchievedSeekEntity())
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
            else
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
        else
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
    }

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR:
    case CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR:
        if (((CTaskComplexOpenDriverDoor *)m_pSubTask)->AchievedOpenDriverDoor() && m_pTargetPed->m_pMyVehicle &&
            !m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed))
            m_pVehicleAttemptedWithLockedDoor = m_pTargetPed->m_pMyVehicle;
        if (!m_pTargetPed->IsAlive())
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
        else if (m_pTargetPed->m_nPedFlags.bInVehicle &&
                 !((CTaskComplexOpenDriverDoor *)m_pSubTask)->AchievedOpenDriverDoor() &&
                 m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) == NULL)
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
        else
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
    {
        CTaskComplexFallAndGetUp *pTaskFallAndGetUp =
            (CTaskComplexFallAndGetUp *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
        if (pTaskFallAndGetUp && pTaskFallAndGetUp->IsFalling() == true &&
            !((CTaskComplexDragPedFromCar *)m_pSubTask)->AchievedDragPedFromCar())
        {
            CVector vDiff;
            vDiff.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
            const float dz = CMaths::Abs(vDiff.z);
            vDiff.z = 0.0f;
            const float f2 = vDiff.MagnitudeSqr();
            if (dz <= 2.0f && f2 <= 9.0f)
            {
                pTaskFallAndGetUp->SetDownTime(100000);
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
            }
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        }
        else
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
        p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        CTaskComplexFallAndGetUp *pTaskFall =
            (CTaskComplexFallAndGetUp *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
        if (pTaskFall && pTaskFall->IsFalling() == true &&
            ((CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard> *)m_pSubTask)->AchievedSeekEntity())
        {
            CVector vDiff;
            vDiff.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
            const float dz = CMaths::Abs(vDiff.z);
            vDiff.z = 0.0f;
            const float f2 = vDiff.MagnitudeSqr();
            if (dz <= 2.0f && f2 <= 9.0f)
            {
                pTaskFall->SetDownTime(100000);
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
            }
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        }
        else
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (m_pTargetPed->m_nHealth > 0.0f)
        {
            CTaskComplexFallAndGetUp *pTaskFall =
                (CTaskComplexFallAndGetUp *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
            if (pTaskFall && pTaskFall->IsFalling() == true)
            {
                CVector vDiff;
                vDiff.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
                const float dz = CMaths::Abs(vDiff.z);
                vDiff.z = 0.0f;
                const float f2 = vDiff.MagnitudeSqr();
                if (dz <= 2.0f && f2 <= 9.0f)
                {
                    pTaskFall->SetDownTime(100000);
                    p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
                }
                else
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
            }
            else if (pPed->GetPedType() != PEDTYPE_COP && m_pTargetPed->IsPlayer() == true &&
                     m_pTargetPed->GetPlayerWanted()->m_nCopsInPursuit)
                p = NULL;
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        }
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_ARREST_PED, pPed);
        break;
    }

    return p;
}

CTask *CTaskComplexArrestPed::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return NULL;

    m_bNewTarget = false;

    if (m_pTargetPed->m_nPedFlags.bInVehicle)
    {
        if (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
            m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR, pPed);

        if (m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (pPed->GetWeapon()->IsTypeMelee() == true)
            {
                if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_SHOTGUN) == true)
                    pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
                else
                {
                    if (!pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_PISTOL))
                        pPed->GiveWeapon(WEAPONTYPE_PISTOL, 10, false);
                    pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                }
            }
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
        }

        if (m_pTargetPed->m_pMyVehicle->IsUpsideDown() || m_pTargetPed->m_pMyVehicle->IsOnItsSide())
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);

        return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR, pPed);
    }

    return CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
}

CTask *CTaskComplexArrestPed::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        pSubTask = new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, 0, 0, 0, 1);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR:
        pSubTask = new CTaskComplexOpenDriverDoor(m_pTargetPed->m_pMyVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR:
        pSubTask = new CTaskComplexOpenPassengerDoor(m_pTargetPed->m_pMyVehicle, CAR_DOOR_RF);
        break;
    case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        pSubTask = new CTaskComplexDragPedFromCar(m_pTargetPed, 100000);
        break;
    case CTaskTypes::TASK_SIMPLE_ARREST_PED:
        if (m_pTargetPed->m_pMyVehicle && m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed) == true)
        {
            m_pTargetPed->m_pMyVehicle->SetIsHandbrakeOn(true);
            m_pTargetPed->m_pMyVehicle->SetStatus(STATUS_PLAYER_DISABLED);
        }
        pSubTask = new CTaskSimpleArrestPed(m_pTargetPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        float fTargetRadius = !m_pTargetPed->m_nPedFlags.bIsBeingArrested ? ms_fArrestRange : ms_fArrestAssistRange;
        pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(m_pTargetPed, 50000, 1000,
                                                                                fTargetRadius, 2.0f, 2.0f, true, true);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        pSubTask = new CTaskComplexDestroyCar(m_pTargetPed->m_pMyVehicle, 0, 0, 0);
        break;
    case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
    {
        CVector vDir = m_pTargetPed->GetPosition() - pPed->GetPosition();
        pSubTask = new CTaskSimpleWaitUntilPedIsOutCar(m_pTargetPed, vDir);
        break;
    }
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexArrestPed::ControlSubTask(CPed *pPed)
{
    int32 newTaskType = CTaskTypes::TASK_NONE;
    CTask *pNewSubTask = m_pSubTask;
    float d2;

    if (m_pTargetPed == NULL)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else if (m_pTargetPed->m_nHealth <= 0.0f)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else if (m_bNewTarget)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            pNewSubTask = CreateFirstSubTask(pPed);
    }
    else if (m_pTargetPed->m_nPedFlags.bIsBeingArrested &&
             m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_ARREST_PED &&
             m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_SEEK_ENTITY)
        newTaskType = CTaskTypes::TASK_COMPLEX_SEEK_ENTITY;
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        {
            CTaskComplexFallAndGetUp *pTaskFallAndGetUp =
                (CTaskComplexFallAndGetUp *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
            if (pTaskFallAndGetUp && pTaskFallAndGetUp->IsFalling() == true)
            {
                CVector vDiff;
                vDiff.FromSubtract(pPed->GetPosition(), m_pTargetPed->GetPosition());
                const float dz = CMaths::Abs(vDiff.z);
                vDiff.z = 0.0f;
                const float f2 = vDiff.MagnitudeSqr();
                newTaskType = CTaskTypes::TASK_COMPLEX_SEEK_ENTITY;
                if (dz <= 2.0f && f2 <= 9.0f)
                {
                    pTaskFallAndGetUp->SetDownTime(100000);
                    newTaskType = CTaskTypes::TASK_SIMPLE_ARREST_PED;
                }
            }
            else if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle)
            {
                if (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT ||
                    m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                    m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                {
                    if (pPed->GetWeapon()->IsTypeMelee() == true)
                    {
                        if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_SHOTGUN) == true)
                            pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
                        else
                            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                    }
                    newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                }
                else if (!pPed->GetWeapon()->IsTypeMelee() && FindPlayerWanted(-1)->IsClosestCop(pPed, 2) != true)
                    newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                else if (m_pVehicleAttemptedWithLockedDoor == m_pTargetPed->m_pMyVehicle)
                    newTaskType = CTaskTypes::TASK_NONE;
                else if (m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) ==
                         NULL)
                {
                    if (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
                        m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
                        newTaskType = CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR;
                    else if (m_pTargetPed->m_pMyVehicle->IsUpsideDown() || m_pTargetPed->m_pMyVehicle->IsOnItsSide())
                        newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                    else
                        newTaskType = CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR;
                }
            }
            break;
        }
        case CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR:
        {
            CTaskComplexLeaveCar *leaveCarTask1 =
                (CTaskComplexLeaveCar *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
            d2 = (m_pTargetPed->GetPosition() - pPed->GetPosition()).MagnitudeSqr();
            if (leaveCarTask1 && m_pTargetPed->m_nPedFlags.bInVehicle && d2 < 25.0f)
                newTaskType = CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR;
            else if (m_pTargetPed->m_nPedFlags.bInVehicle)
            {
                if (!CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetPed->m_pMyVehicle, CAR_DOOR_LF, NULL) &&
                    CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetPed->m_pMyVehicle, CAR_DOOR_RF, NULL))
                    newTaskType = CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR;
            }
            else
                newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
            break;
        }
        case CTaskTypes::TASK_COMPLEX_CAR_OPEN_PASSENGER_DOOR:
        {
            CTaskComplexLeaveCar *leaveCarTask2 =
                (CTaskComplexLeaveCar *)m_pTargetPed->GetPedIntelligence()->FindTaskActiveByType(
                    CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
            d2 = (m_pTargetPed->GetPosition() - pPed->GetPosition()).MagnitudeSqr();
            if (leaveCarTask2 && m_pTargetPed->m_nPedFlags.bInVehicle && d2 < 25.0f)
                newTaskType = CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR;
            else if (!m_pTargetPed->m_nPedFlags.bInVehicle)
                newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
            else if (!CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetPed->m_pMyVehicle, CAR_DOOR_RF, NULL))
            {
                if (CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetPed->m_pMyVehicle, CAR_DOOR_LF, NULL))
                    newTaskType = CTaskTypes::TASK_COMPLEX_CAR_OPEN_DRIVER_DOOR;
                else
                {
                    if (pPed->GetWeapon()->IsTypeMelee() == true)
                    {
                        if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_SHOTGUN) == true)
                            pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
                        else
                            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                    }
                    newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                }
            }
            break;
        }
        case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
            if (!m_pTargetPed->m_nPedFlags.bInVehicle)
                newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
            break;
        }
    }

    if (m_pTargetPed && m_pTargetPed->IsPlayer() == true)
    {
        if (FindPlayerWanted(-1)->m_nCopsInPursuit == 1)
            pPed->Say(CONTEXT_GLOBAL_SOLO, 0, 1.0f, false, false, false);
        else if (FindPlayerWanted(-1)->m_nCopsInPursuit > 1)
        {
        }
    }

    if (newTaskType != CTaskTypes::TASK_NONE)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            pNewSubTask = CreateSubTask(newTaskType, pPed);
    }

    return pNewSubTask;
}

CTaskComplexPolicePursuit::CTaskComplexPolicePursuit()
    : CTaskComplex(),
      m_bRoadBlockCop(false),
      m_bPlayerInCullZone(false),
      m_bCouldJoinPursuit(true),
      m_pCopPed(NULL),
      m_pClosestPlayer(NULL)
{
}

CTaskComplexPolicePursuit::~CTaskComplexPolicePursuit()
{
    if (m_pCopPed)
        ClearPursuit(m_pCopPed);
    if (m_pClosestPlayer)
        m_pClosestPlayer->CleanUpOldReference((CEntity **)&m_pClosestPlayer);
}

bool CTaskComplexPolicePursuit::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexPolicePursuit::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexPolicePursuit::CreateFirstSubTask(CPed *pPed)
{
    m_pCopPed = pPed;
    if (SetPursuit(pPed))
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_ARREST_PED, pPed);
    m_bCouldJoinPursuit = false;
    return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
}

CTask *CTaskComplexPolicePursuit::ControlSubTask(CPed *pPed)
{
    CTaskTypes::eTaskType newTaskType;
    CWanted *pWanted = FindPlayerWanted(-1);

    if (PersistPursuit(pPed))
        newTaskType = CTaskTypes::TASK_NONE;
    else if (m_bRoadBlockCop &&
             (!pPed->m_nPedFlags.bStayInSamePlace || pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_PISTOL))
    {
        pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        pPed->SetStayInSamePlaceFlag(true);
        newTaskType = CTaskTypes::TASK_COMPLEX_ARREST_PED;
    }
    else if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_ARREST_PED)
        newTaskType = CTaskTypes::TASK_NONE;
    else if (pPed->m_nPedFlags.bInVehicle)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else if (pPed->m_pMyVehicle == NULL)
        newTaskType = CTaskTypes::TASK_SIMPLE_STAND_STILL;
    else if (pWanted->m_WantedLevel == WANTED_CLEAN)
        newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER;
    else
    {
        CVector vDiff;
        vDiff.FromSubtract(pPed->m_pMyVehicle->GetPosition(), pPed->GetPosition());
        if (vDiff.MagnitudeSqr() < 25.0f)
            newTaskType = CTaskTypes::TASK_COMPLEX_SEEK_ENTITY;
        else
            newTaskType = CTaskTypes::TASK_SIMPLE_STAND_STILL;
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_ARREST_PED ||
        newTaskType == CTaskTypes::TASK_COMPLEX_ARREST_PED)
        SetWeapon(pPed);

    CTask *pReturnTask = m_pSubTask;
    if (newTaskType != CTaskTypes::TASK_NONE && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
    {
        if (newTaskType == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
        {
            CEventVehicleToSteal event(pPed->m_pMyVehicle);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD, pPed);
        }
        else
            pReturnTask = CreateSubTask(newTaskType, pPed);
    }
    return pReturnTask;
}

void CTaskComplexPolicePursuit::SetWeapon(CPed *pPed)
{
    CWanted *pWanted = FindPlayerWanted(-1);
    const int WantedLevel = pWanted->GetWantedLevel();

    if (WantedLevel >= WANTED_LEVEL2)
    {
        if (pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_UNARMED)
            return;
    }
    else if (WantedLevel == WANTED_LEVEL1)
    {
        if (FindPlayerPed(-1)->m_pGroundPhysical)
            return;
        if (pPed->GetPedState() == PED_ARREST_PLAYER)
            return;
        if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_NIGHTSTICK) == true &&
            CWeaponInfo::GetWeaponInfo(FindPlayerPed(-1)->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)
                    ->GetWeaponFireType() != FIRETYPE_INSTANT_HIT &&
            CWeaponInfo::GetWeaponInfo(FindPlayerPed(-1)->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)
                    ->GetWeaponFireType() != FIRETYPE_PROJECTILE)
        {
            pPed->SetCurrentWeapon(WEAPONTYPE_NIGHTSTICK);
            return;
        }
    }
    else
        return;

    if (pPed->DoWeHaveWeaponAvailable(WEAPONTYPE_SHOTGUN) == true)
        pPed->SetCurrentWeapon(WEAPONTYPE_SHOTGUN);
    else
        pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
}

bool CTaskComplexPolicePursuit::SetPursuit(CPed *pPed)
{
    CPlayerPed *pClosestPlayer = NULL;
    float fClosest2 = FLT_MAX;
    int i;
    for (i = 0; i < 2; i++)
    {
        if (CWorld::Players[i].pPed)
        {
            CVector vDiff;
            vDiff.FromSubtract(CWorld::Players[i].pPed->GetPosition(), pPed->GetPosition());
            const float fDist2 = vDiff.MagnitudeSqr();
            if (fDist2 < fClosest2 &&
                (!CWorld::Players[i].pPed->m_nPedFlags.bInVehicle ||
                 fDist2 * CWorld::Players[i].pPed->m_pMyVehicle->m_vecMoveSpeed.MagnitudeSqr() < 16.0f))
            {
                pClosestPlayer = CWorld::Players[i].pPed;
                fClosest2 = fDist2;
            }
        }
    }

    TIDYREF(m_pClosestPlayer, (CEntity **)&m_pClosestPlayer);

    CWanted *pWanted = FindPlayerWanted(-1);
    if (pClosestPlayer && pWanted->SetPursuitCop((CCopPed *)pPed) == true)
    {
        m_pClosestPlayer = pClosestPlayer;
        REGREF(m_pClosestPlayer, (CEntity **)&m_pClosestPlayer);
        return true;
    }

    m_pClosestPlayer = NULL;
    return false;
}

void CTaskComplexPolicePursuit::ClearPursuit(CPed *pPed)
{
    if (FindPlayerPed(-1))
    {
        CWanted *pWanted = FindPlayerWanted(-1);
        pWanted->RemovePursuitCop((CCopPed *)pPed);
    }
}

bool CTaskComplexPolicePursuit::PersistPursuit(CPed *pPed)
{
    CWanted *pWanted = FindPlayerWanted(-1);

    if (pPed->m_nHealth > 0.0f)
    {
        if (CCullZones::NoPolice() == true && !m_bRoadBlockCop)
        {
            if (pPed->m_nPedFlags.bHitSomethingLastFrame)
            {
                m_bRoadBlockCop = true;
                m_bPlayerInCullZone = true;
                ClearPursuit(pPed);
            }
        }
        else if (m_bPlayerInCullZone && !CCullZones::NoPolice())
        {
            m_bRoadBlockCop = false;
            m_bPlayerInCullZone = false;
            ClearPursuit(pPed);
        }
        else if (pWanted->GetWantedLevel() == WANTED_CLEAN && m_bRoadBlockCop && !m_bPlayerInCullZone)
        {
            m_bRoadBlockCop = false;
            m_bPlayerInCullZone = false;
            ClearPursuit(pPed);
        }
    }
    else
        ClearPursuit(pPed);

    pWanted->RemoveExcessPursuitCops();
    return pWanted->IsInPursuit((CCopPed *)pPed);
}

CTask *CTaskComplexPolicePursuit::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_ARREST_PED:
        if (m_pClosestPlayer)
            pSubTask = new CTaskComplexArrestPed(m_pClosestPlayer);
        else
            pSubTask = NULL;
        break;
    case CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD:
        pSubTask = new CTaskSimpleScratchHead();
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        pSubTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(
            pPed->m_pMyVehicle, 50000, 1000,
            CModelInfo::GetColModel(pPed->m_pMyVehicle->GetModelIndex()).GetBoundRadius() + 1.0f, 2.0f, 2.0f, true,
            true);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
        break;
    }
    return pSubTask;
}

CTaskComplexKillCriminal::CTaskComplexKillCriminal(CPed *pCriminal, bool bRandomise)
    : CTaskComplex(),
      m_pCriminal(pCriminal),
      m_pCopPed(NULL),
      m_timeToGetOutOfCar(3.0f),
      m_bRandomise(bRandomise),
      m_bIAmFinished(false),
      m_bCantGetInCar(false),
      m_bSetUp(false)
{
    if (m_pCriminal)
    {
        if (m_pCriminal->IsPlayer() || m_pCriminal->GetPedType() == PEDTYPE_COP ||
            m_pCriminal->GetPedType() == PEDTYPE_MEDIC || m_pCriminal->GetPedType() == PEDTYPE_FIRE ||
            m_pCriminal->GetPedType() >= PEDTYPE_MISSION1 || m_pCriminal->GetCharCreatedBy() == MISSION_CHAR)
            m_pCriminal = NULL;
        else
            REGREF(m_pCriminal, (CEntity **)&m_pCriminal);
    }
}

CTaskComplexKillCriminal::~CTaskComplexKillCriminal()
{
    TIDYREF(m_pCriminal, (CEntity **)&m_pCriminal);

    if (m_pCopPed)
    {
        m_pCopPed->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds();
        m_pCopPed->m_nPedFlags.bCullExtraFarAway = false;
        m_pCopPed->fRemoveRangeMultiplier = 1.0f;
        if (m_pCopPed->m_pMyVehicle)
        {
            m_pCopPed->m_pMyVehicle->ExtendedRemovalRange = 0;
            m_pCopPed->m_pMyVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange = false;
            if (m_pCopPed->m_pMyVehicle->pDriver == m_pCopPed)
            {
                m_pCopPed->m_pMyVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                m_pCopPed->m_pMyVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
                m_pCopPed->m_pMyVehicle->AutoPilot.CruiseSpeed = 10;
                if (m_pCopPed->m_pMyVehicle->GetStatus() != STATUS_SIMPLE)
                    CCarCtrl::JoinCarWithRoadSystem(m_pCopPed->m_pMyVehicle);
                m_pCopPed->m_pMyVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
            }
        }
        if (m_pCopPed)
            m_pCopPed->CleanUpOldReference((CEntity **)&m_pCopPed);
    }
}

bool CTaskComplexKillCriminal::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pEvent)
    {
        const int iEvent = pEvent->GetEventType();
        if (pEvent->GetSourceEntity() == m_pCriminal && m_pCriminal)
        {
            if (iEvent == CEventTypes::EVENT_DAMAGE || iEvent == CEventTypes::EVENT_SHOT_FIRED ||
                iEvent == CEventTypes::EVENT_GUN_AIMED_AT || iEvent == CEventTypes::EVENT_ACQUAINTANCE_PED_HATE ||
                iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON ||
                iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION)
            {
                ((CEvent *)pEvent)->Tick();
                return false;
            }
        }
        else
        {
            if (iEvent == CEventTypes::EVENT_ACQUAINTANCE_PED_HATE ||
                iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION)
            {
                ((CEvent *)pEvent)->Tick();
                return false;
            }
            else if (iEvent == CEventTypes::EVENT_DAMAGE || iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON ||
                     iEvent == CEventTypes::EVENT_SHOT_FIRED || iEvent == CEventTypes::EVENT_GUN_AIMED_AT)
            {
                if (pEvent->GetSourceEntity() && pEvent->GetSourceEntity()->GetType() == ENTITY_TYPE_PED &&
                    !((CPed *)pEvent->GetSourceEntity())->IsPlayer() && m_pCopPed)
                {
                    if (m_pCopPed->AddCriminalToKill((CPed *)pEvent->GetSourceEntity()) &&
                        (iEvent == CEventTypes::EVENT_DAMAGE || iEvent == CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON))
                    {
                        if (m_pCriminal)
                        {
                            CVector DirToTarget = m_pCriminal->GetPosition() - pPed->GetPosition();
                            float DistToTarget = DirToTarget.MagnitudeSqr();
                            if (DistToTarget < 625.0f)
                                ChangeTarget((CPed *)pEvent->GetSourceEntity());
                        }
                        else
                            ChangeTarget((CPed *)pEvent->GetSourceEntity());
                    }
                }
                ((CEvent *)pEvent)->Tick();
                return false;
            }
        }
    }
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexKillCriminal::CreateFirstSubTask(CPed *pPed)
{
    CTask *pSubTask = NULL;

    if (m_pCriminal == NULL || m_pCriminal->IsPlayer())
        return NULL;
    if (FindPlayerPed(-1)->GetWantedLevel() != 0)
        return NULL;
    if (!g_LoadMonitor.IsAmbientCrimeEnabled())
        return NULL;
    if (pPed->GetPedType() != PEDTYPE_COP)
        return NULL;

    if (m_pCriminal->m_pMyVehicle)
    {
        if (m_pCriminal->m_pMyVehicle->pDriver && m_pCriminal->m_pMyVehicle->pDriver->IsPlayer())
            return NULL;
        for (int32 i = 0; i < m_pCriminal->m_pMyVehicle->m_nMaxPassengers; i++)
        {
            CPed *pPassenger = m_pCriminal->m_pMyVehicle->pPassengers[i];
            if (pPassenger && pPassenger->IsPlayer())
                return NULL;
        }
    }

    m_pCopPed = (CCopPed *)pPed;
    REGREF(m_pCopPed, (CEntity **)&m_pCopPed);

    if (m_bRandomise && !m_pCriminal->m_nPedFlags.bWantedByPolice)
    {
        int bProbabilityOfChase = 0;

        if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle &&
            m_pCriminal->m_pMyVehicle->m_nVehicleFlags.bMadDriver)
        {
            bProbabilityOfChase = CGeneral::GetRandomNumberInRange(0, 3);
            if (bProbabilityOfChase != 0)
                return NULL;
        }
        else
            return NULL;
    }

    m_pCopPed->AddCriminalToKill(m_pCriminal);

    if (m_pCriminal->m_nPedFlags.bInVehicle)
        m_pCriminal->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);

    if (m_pCopPed->m_nPedFlags.bInVehicle && m_pCopPed->m_pMyVehicle)
    {
        if (m_pCopPed->m_pMyVehicle->pDriver == pPed)
        {
            m_pCopPed->SetIAmDriver(true);
            if (m_pCopPed->GetPartner() == NULL)
            {
                for (int32 i = 0; i < m_pCopPed->m_pMyVehicle->m_nMaxPassengers; i++)
                {
                    CPed *pPassenger = m_pCopPed->m_pMyVehicle->pPassengers[i];
                    if (pPassenger && pPassenger->GetPedType() == PEDTYPE_COP)
                    {
                        m_pCopPed->SetPartner((CCopPed *)pPassenger);
                        break;
                    }
                }
            }
            if (m_pCopPed->GetPartner())
            {
                CEventAcquaintancePedHate eventHate(m_pCriminal);
                eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);
                m_pCopPed->GetPartner()->GetPedIntelligence()->AddEvent(eventHate, false);
            }
        }
        else
        {
            if (m_pCopPed->m_pMyVehicle->pDriver && m_pCopPed->m_pMyVehicle->pDriver->GetPedType() == PEDTYPE_COP)
            {
                m_pCopPed->SetPartner((CCopPed *)m_pCopPed->m_pMyVehicle->pDriver);
                ((CCopPed *)m_pCopPed->m_pMyVehicle->pDriver)->SetIAmDriver(true);
            }
            if (m_pCopPed->GetPartner() == NULL)
            {
                m_pCopPed->SetIAmDriver(true);
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed, false);
            }
            else if (m_pCopPed->GetPartner()->IAmDriver())
            {
                CTaskComplexKillCriminal *pDriverTask =
                    (CTaskComplexKillCriminal *)m_pCopPed->GetPartner()->GetPedIntelligence()->FindTaskByType(
                        CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);
                if (!pDriverTask || pDriverTask->GetCriminal() != m_pCriminal)
                {
                    CEventAcquaintancePedHate eventHate(m_pCriminal);
                    eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);
                    m_pCopPed->GetPartner()->GetPedIntelligence()->AddEvent(eventHate, false);
                    return NULL;
                }
                m_pCopPed->SetIAmDriver(false);
                m_pCopPed->m_nPedFlags.bDontDragMeOutCar = true;
            }
        }
        if (pSubTask == NULL)
        {
            if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
                pSubTask = CreateSubTask(m_pCopPed->IAmDriver() ? CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION
                                                                : CTaskTypes::TASK_SIMPLE_CAR_DRIVE,
                                         pPed, false);
            else
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
        }
    }
    else
    {
        if (m_pCopPed->GetPartner() == NULL || m_pCopPed->GetPartner()->m_nHealth <= 0.0f)
            m_pCopPed->SetIAmDriver(true);
        pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
    }

    if (pPed->m_pMyVehicle && m_pCopPed->IAmDriver())
    {
        m_origDrivingMode = pPed->m_pMyVehicle->AutoPilot.DrivingMode;
        m_origMission = pPed->m_pMyVehicle->AutoPilot.Mission;
        m_origCruiseSpeed = pPed->m_pMyVehicle->AutoPilot.CruiseSpeed;
        m_bSetUp = true;
    }

    if (m_pCriminal->m_pMyVehicle)
    {
        if (m_pCriminal->m_pMyVehicle->m_nVehicleFlags.bMadDriver)
        {
            if (m_pCriminal->m_pMyVehicle->m_nNumPassengers)
            {
                m_pCriminal->GiveWeapon(WEAPONTYPE_PISTOL, 1000, true);
                m_pCriminal->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                for (int32 i = 0; i < m_pCriminal->m_pMyVehicle->m_nMaxPassengers; i++)
                {
                    CPed *pPassenger = m_pCriminal->m_pMyVehicle->pPassengers[i];
                    if (pPassenger)
                    {
                        pPassenger->GiveWeapon(WEAPONTYPE_PISTOL, 1000, true);
                        pPassenger->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                        m_pCopPed->AddCriminalToKill(pPassenger);
                    }
                }
            }
            else if (CGeneral::GetRandomNumber() & 1)
            {
                m_pCriminal->GiveWeapon(WEAPONTYPE_PISTOL, 1000, true);
                m_pCriminal->SetCurrentWeapon(WEAPONTYPE_PISTOL);
            }
        }
    }
    else if (CGeneral::GetRandomNumber() & 1)
    {
        m_pCriminal->GiveWeapon(WEAPONTYPE_PISTOL, 1000, true);
        m_pCriminal->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        CEventAcquaintancePedHate event(pPed);
        event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
        m_pCriminal->GetPedIntelligence()->AddEvent(event, false);
    }

    pPed->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 300000;
    pPed->m_nPedFlags.bCullExtraFarAway = true;
    pPed->fRemoveRangeMultiplier = 0.3f;
    if (pPed->m_pMyVehicle)
    {
        pPed->m_pMyVehicle->ExtendedRemovalRange = 255;
        pPed->m_pMyVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
        if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
            pPed->m_pMyVehicle->m_nVehicleFlags.bSirenOrAlarm = true;
    }
    g_InterestingEvents.Add(CInterestingEvents::ECopKillingCriminal, pPed);

    return pSubTask;
}

CTask *CTaskComplexKillCriminal::CreateNextSubTask(CPed *pPed)
{
    CTask *pSubTask = NULL;
    CPed *pNewTarget;
    CCopPed *pPartner = m_pCopPed->GetPartner();

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (!pPed->m_nPedFlags.bInVehicle)
        {
            m_bCantGetInCar = true;
            if (!m_bIAmFinished && m_pCriminal && m_pCriminal->m_nHealth > 0.0f)
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
            else
                pSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed, false);
        }
        else
        {
            bool bCanDriveOff = (!pPartner || pPartner->m_nHealth <= 0.0f || pPartner->m_nPedFlags.bInVehicle);
            if (m_bIAmFinished || !m_pCriminal || m_pCriminal->m_nHealth <= 0.0f)
            {
                pNewTarget = FindNextCriminalToKill(pPed, true);
                if (pNewTarget && ChangeTarget(pNewTarget))
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, true);
                else
                {
                    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                        pPed->m_pMyVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
                    if (bCanDriveOff)
                        pSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed, false);
                    else
                        pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
                }
            }
            else if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
            {
                if (bCanDriveOff)
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed, false);
                else
                    pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
            }
            else if (pPed->m_pMyVehicle &&
                     (pPed->m_pMyVehicle->GetPosition() - m_pCriminal->GetPosition()).MagnitudeSqr() > 625.0f)
            {
                if (bCanDriveOff)
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed, false);
                else
                    pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
            }
            else
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        if (!pPed->m_nPedFlags.bInVehicle)
        {
            m_bCantGetInCar = true;
            if (!m_bIAmFinished && m_pCriminal && m_pCriminal->m_nHealth > 0.0f)
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
            else
                pSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed, false);
        }
        else
            pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
        break;

    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (m_pCriminal && m_pCriminal->m_nHealth > 0.0f)
            pNewTarget = m_pCriminal;
        else
            pNewTarget = FindNextCriminalToKill(pPed, true);
        if (pNewTarget && ChangeTarget(pNewTarget) == true)
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, true);
        else
        {
            if (m_bCantGetInCar || !pPed->m_pMyVehicle)
                pSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed, false);
            else
            {
                if (m_pCopPed->IAmDriver())
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed, false);
                else
                {
                    if (!pPartner || pPartner->m_nHealth <= 0.0f)
                    {
                        m_pCopPed->SetIAmDriver(true);
                        m_pCopPed->SetPartner(NULL);
                        pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed, false);
                    }
                    else
                        pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER, pPed, false);
                }
            }
            m_bIAmFinished = true;
        }
        break;
    case CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY:
        if (m_pCopPed->IAmDriver())
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed, false);
        else
            pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed, false);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (pPed->m_pMyVehicle && !m_bCantGetInCar &&
            (m_bIAmFinished || m_pCriminal == NULL || m_pCriminal->m_nHealth <= 0.0f ||
             (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle) ||
             (pPed->GetPosition() - m_pCriminal->GetPosition()).MagnitudeSqr() > 625.0f))
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed, false);
        else
            pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed, false);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexKillCriminal::ControlSubTask(CPed *pPed)
{
    CTaskTypes::eTaskType newTaskType = CTaskTypes::TASK_NONE;
    CTask *pReturnTask = m_pSubTask;
    CVector DirToTarget;
    float DistToTarget;
    int32 i;

    if (m_pCriminal &&
        (m_pCriminal->IsPlayer() || m_pCriminal->GetPedType() == PEDTYPE_COP ||
         m_pCriminal->GetPedType() == PEDTYPE_MEDIC || m_pCriminal->GetPedType() == PEDTYPE_FIRE ||
         m_pCriminal->GetPedType() >= PEDTYPE_MISSION1 || m_pCriminal->GetCharCreatedBy() == MISSION_CHAR))
        return NULL;

    if (FindPlayerPed(-1)->GetWantedLevel() != 0 && FindPlayerWanted(-1)->CanCopJoinPursuit((CCopPed *)pPed) == true)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return NULL;
    }

    if (!g_LoadMonitor.IsAmbientCrimeEnabled())
        return NULL;

    CCopPed *pPartner = m_pCopPed->GetPartner();
    if (!m_pCopPed->IAmDriver() && (!pPartner || pPartner->m_nHealth <= 0.0f))
    {
        m_pCopPed->SetIAmDriver(true);
        m_pCopPed->SetPartner(NULL);
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            newTaskType = CTaskTypes::TASK_COMPLEX_LEAVE_CAR;
    }

    if (pPed->m_nHealth <= 0.0f)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else if (!m_pCriminal || m_pCriminal->m_nHealth <= 0.0f)
    {
        bool bFinish = true;
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT)
            bFinish = false;
        else
        {
            CPed *pNewTarget = FindNextCriminalToKill(pPed, true);
            if (pNewTarget && ChangeTarget(pNewTarget))
                bFinish = false;
        }
        if (bFinish)
        {
            if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER &&
                m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
            {
                if (!pPed->m_pMyVehicle || pPed->m_nPedFlags.bInVehicle || m_bCantGetInCar)
                {
                    if (pPed->m_nPedFlags.bInVehicle && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
                    {
                        bool bCanDriveOff =
                            (!pPartner || pPartner->m_nHealth <= 0.0f || pPartner->m_nPedFlags.bInVehicle);
                        if (bCanDriveOff)
                            newTaskType = CTaskTypes::TASK_FINISHED;
                    }
                    else
                        newTaskType = CTaskTypes::TASK_FINISHED;
                }
                else
                {
                    if (m_pCopPed->IAmDriver())
                        newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER;
                    else
                        newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER;
                }
            }
        }
    }
    else
    {
        if (!m_pCopPed->IAmDriver())
        {
            if (pPartner->m_nPedFlags.bInVehicle ||
                pPartner->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER))
            {
                if (pPed->m_pMyVehicle && !m_bCantGetInCar)
                {
                    if (!pPed->m_nPedFlags.bInVehicle)
                        newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER;
                    else if (pPartner->m_nPedFlags.bInVehicle)
                    {
                        DirToTarget = m_pCriminal->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                        DistToTarget = DirToTarget.Magnitude();
                        if (DistToTarget < 60.0f)
                            newTaskType = CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY;
                        else
                            newTaskType = CTaskTypes::TASK_SIMPLE_CAR_DRIVE;
                    }
                    else
                        newTaskType = CTaskTypes::TASK_SIMPLE_CAR_DRIVE;
                }
                else
                    newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
            }
            else
                newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
        }
        else
        {
            if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
                pPed->m_pMyVehicle->m_nVehicleFlags.bSirenOrAlarm = true;

            if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
            {
                bool bEvacuateCar = false;
                if (m_pCriminal->m_pMyVehicle->m_nHealth < VEHICLE_HEALTH_ON_FIRE)
                    bEvacuateCar = true;

                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                {
                    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION ||
                        m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
                    {
                        if (m_pCriminal->m_pMyVehicle->m_vecMoveSpeed.Magnitude() < 0.12f)
                        {
                            m_timeToGetOutOfCar -= CTimer::GetTimeStepInSeconds();
                            if (m_timeToGetOutOfCar <= 0.0f &&
                                m_pCriminal->GetPedIntelligence()->GetCurrentEventType() !=
                                    CEventTypes::EVENT_ACQUAINTANCE_PED_HATE)
                            {
                                DirToTarget =
                                    m_pCriminal->m_pMyVehicle->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                                DistToTarget = DirToTarget.MagnitudeSqr();
                                if (DistToTarget < 225.0f)
                                {
                                    CPed *pNewTarget = FindNextCriminalToKill(pPed, false);
                                    if (pNewTarget)
                                        ChangeTarget(pNewTarget);
                                    newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
                                }
                            }
                        }
                        else
                            m_timeToGetOutOfCar = 1.0f;
                    }
                    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
                    {
                        bool bCanDriveOff =
                            (!pPartner || pPartner->m_nHealth <= 0.0f || pPartner->m_nPedFlags.bInVehicle);
                        if (bCanDriveOff)
                            newTaskType = CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION;
                    }
                }
                else
                {
                    if (m_pCriminal->m_pMyVehicle->m_vecMoveSpeed.Magnitude() < 0.2f)
                    {
                        if ((m_pCriminal->GetPosition() - pPed->GetPosition()).MagnitudeSqr() < 36.0f)
                            bEvacuateCar = true;
                        else if (pPartner && !pPartner->m_nPedFlags.bInVehicle)
                        {
                            if ((m_pCriminal->GetPosition() - pPartner->GetPosition()).MagnitudeSqr() < 36.0f)
                                bEvacuateCar = true;
                        }
                    }
                    else if (pPed->m_pMyVehicle && !m_bCantGetInCar &&
                             m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER &&
                             m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)
                    {
                        DirToTarget = m_pCriminal->m_pMyVehicle->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                        DistToTarget = DirToTarget.MagnitudeSqr();
                        if (m_pCriminal->m_pMyVehicle->m_vecMoveSpeed.Magnitude() >= 0.2f || DistToTarget > 400.0f)
                        {
                            if (m_pCopPed->IAmDriver())
                                newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER;
                            else
                                newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER;
                        }
                    }
                }

                if (bEvacuateCar)
                {
                    CEventAcquaintancePedHate event(pPed);
                    event.SetResponseTaskType(m_pCriminal->m_pMyVehicle->m_nHealth < VEHICLE_HEALTH_ON_FIRE
                                                  ? CTaskTypes::TASK_COMPLEX_LEAVE_CAR
                                                  : CTaskTypes::TASK_COMPLEX_KILL_PED_AND_REENTER_CAR);
                    m_pCriminal->GetPedIntelligence()->AddEvent(event, false);
                    m_pCriminal->SetPedDefaultDecisionMaker();
                    if (m_pCriminal != m_pCriminal->m_pMyVehicle->pDriver && m_pCriminal->m_pMyVehicle->pDriver &&
                        !m_pCriminal->m_pMyVehicle->pDriver->IsPlayer())
                        m_pCriminal->m_pMyVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);
                    for (int32 i = 0; i < m_pCriminal->m_pMyVehicle->m_nMaxPassengers; i++)
                    {
                        CPed *pPassenger = m_pCriminal->m_pMyVehicle->pPassengers[i];
                        if (pPassenger && pPassenger != m_pCriminal && !pPassenger->IsPlayer())
                        {
                            pPassenger->GetPedIntelligence()->AddEvent(event, false);
                            pPassenger->SetPedDefaultDecisionMaker();
                        }
                    }
                }
            }
            else
            {
                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                {
                    DirToTarget = m_pCriminal->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                    DistToTarget = DirToTarget.MagnitudeSqr();
                    bool bCanDriveOff = (!pPartner || pPartner->m_nHealth <= 0.0f || pPartner->m_nPedFlags.bInVehicle);
                    if (DistToTarget > 225.0f)
                    {
                        if (bCanDriveOff)
                            newTaskType = CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION;
                    }
                    else
                    {
                        float stopDist = pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ? 5.0f : 16.0f;
                        if ((pPed->m_pMyVehicle->AutoPilot.Mission != CAutoPilot::MISSION_KILLPED_FARAWAY &&
                             pPed->m_pMyVehicle->AutoPilot.Mission != CAutoPilot::MISSION_KILLPED_CLOSE) ||
                            DistToTarget < stopDist)
                            newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
                    }
                }
                else if (!m_bCantGetInCar && pPed->m_pMyVehicle)
                {
                    bool bCrimTooFarAway = false;
                    DirToTarget = m_pCriminal->GetPosition() - pPed->GetPosition();
                    DistToTarget = DirToTarget.MagnitudeSqr();
                    if (DistToTarget > 625.0f)
                        bCrimTooFarAway = true;
                    if (!bCrimTooFarAway)
                    {
                        DirToTarget = pPed->m_pMyVehicle->GetPosition() - pPed->GetPosition();
                        DistToTarget = DirToTarget.MagnitudeSqr();
                        if (DistToTarget > 250.0f)
                            bCrimTooFarAway = true;
                    }
                    if (bCrimTooFarAway)
                    {
                        CPed *pNewTarget = FindNextCriminalToKill(pPed, false);
                        if (pNewTarget && ChangeTarget(pNewTarget))
                            newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT;
                        else
                            newTaskType = CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER;
                    }
                }
            }
        }

        if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION &&
                (newTaskType == CTaskTypes::TASK_NONE || newTaskType == CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION))
            {
                DirToTarget = m_pCriminal->GetPosition() - pPed->m_pMyVehicle->GetPosition();
                DistToTarget = DirToTarget.Magnitude();
                if (DistToTarget < 60.0f)
                    newTaskType = CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY;
            }
            if (newTaskType == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY ||
                m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
            {
                if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
                {
                    pPed->m_pMyVehicle->SetStatus(STATUS_PHYSICS);
                    pPed->m_pMyVehicle->AutoPilot.Mission = CAutoPilot::MISSION_FOLLOWCAR_CLOSE;
                    pPed->m_pMyVehicle->AutoPilot.CruiseSpeed = m_pCriminal->m_pMyVehicle->AutoPilot.CruiseSpeed + 10;
                    pPed->m_pMyVehicle->AutoPilot.ActualSpeed = pPed->m_pMyVehicle->AutoPilot.CruiseSpeed;
                    pPed->m_pMyVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pPed->m_pMyVehicle->AutoPilot.pTargetEntity = m_pCriminal->m_pMyVehicle;
                }
                else
                {
                    pPed->m_pMyVehicle->SetStatus(STATUS_PHYSICS);
                    pPed->m_pMyVehicle->AutoPilot.Mission = CAutoPilot::MISSION_KILLPED_CLOSE;
                    pPed->m_pMyVehicle->AutoPilot.CruiseSpeed = 20;
                    pPed->m_pMyVehicle->AutoPilot.ActualSpeed = pPed->m_pMyVehicle->AutoPilot.CruiseSpeed;
                    pPed->m_pMyVehicle->AutoPilot.DrivingMode = CAutoPilot::DRIVINGMODE_AVOIDCARS;
                    pPed->m_pMyVehicle->AutoPilot.pTargetEntity = m_pCriminal;
                }
            }
        }
    }

    if (m_pCriminal && m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle &&
        m_pCriminal->m_pMyVehicle->m_nNumPassengers)
    {
        DirToTarget = m_pCriminal->m_pMyVehicle->GetPosition() - pPed->GetPosition();
        DistToTarget = DirToTarget.Magnitude();
        if (DistToTarget < 60.0f)
        {
            for (i = 0; i < m_pCriminal->m_pMyVehicle->m_nMaxPassengers; i++)
            {
                CPed *pPassenger = m_pCriminal->m_pMyVehicle->pPassengers[i];
                if (pPassenger && pPassenger->m_nPedFlags.bInVehicle)
                {
                    if (!pPassenger->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
                    {
                        CTask *pTask = new CTaskSimpleGangDriveBy(pPed, NULL, 70.0f, 70, DRIVEBY_AI_ALL_DIRN, false);
                        pPassenger->GetPedIntelligence()->AddTaskPrimary(pTask, false);
                    }
                }
            }
        }
    }

    if (newTaskType != CTaskTypes::TASK_NONE)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            pReturnTask = CreateSubTask(newTaskType, pPed, false);
    }

    return pReturnTask;
}

CTask *CTaskComplexKillCriminal::CreateSubTask(const int iSubTaskType, CPed *pPed, bool bForce) const
{
    if (!bForce && m_pSubTask && m_pSubTask->GetTaskType() == iSubTaskType)
        return m_pSubTask;

    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
        if (pPed->m_pMyVehicle == NULL)
            pSubTask = NULL;
        else if (m_pCriminal->m_nPedFlags.bInVehicle && m_pCriminal->m_pMyVehicle)
        {
            if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                pSubTask = new CTaskComplexCarDriveMission(pPed->m_pMyVehicle, m_pCriminal->m_pMyVehicle, 53, 2,
                                                           m_pCriminal->m_pMyVehicle->AutoPilot.CruiseSpeed + 10.0f);
            else
                pSubTask = new CTaskComplexCarDriveMission(pPed->m_pMyVehicle, m_pCriminal->m_pMyVehicle, 18, 2,
                                                           m_pCriminal->m_pMyVehicle->AutoPilot.CruiseSpeed + 10.0f);
        }
        else
            pSubTask = new CTaskComplexCarDriveMission(pPed->m_pMyVehicle, m_pCriminal, 55, 2, 20.0f);
        break;
    case CTaskTypes::TASK_FINISHED:
        if (m_pCriminal)
            m_pCriminal->SetPedDefaultDecisionMaker();
        pSubTask = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        pSubTask = new CTaskComplexKillPedOnFoot(m_pCriminal, -1, 0, 0, 0, 1);
        pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        pSubTask = new CTaskComplexEnterCarAsDriver(pPed->m_pMyVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pSubTask = new CTaskComplexEnterCarAsPassenger(pPed->m_pMyVehicle, 0, false);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pSubTask = new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
        break;
    case CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY:
        pSubTask = new CTaskSimpleGangDriveBy(m_pCriminal, NULL, 70.0f, 70, DRIVEBY_AI_ALL_DIRN, false);
        pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    }
    return pSubTask;
}

CPed *CTaskComplexKillCriminal::FindNextCriminalToKill(CPed *pPed, bool bAny)
{
    CPed *pNextCrim = NULL;
    CVector dir;
    float thisDist;
    float closestDist = 0.0f;
    int32 index;
    if (!bAny && m_pCriminal && m_pCriminal->m_nHealth > 0.0f)
    {
        dir = m_pCriminal->GetPosition() - pPed->GetPosition();
        closestDist = dir.MagnitudeSqr();
    }
    for (int32 i = 0; i < 5; i++)
    {
        CPed *pCriminal = m_pCopPed->GetCriminalToKill(i);
        if (pCriminal && pCriminal->m_nHealth > 0.0f && pCriminal != m_pCriminal)
        {
            thisDist = (pCriminal->GetPosition() - pPed->GetPosition()).MagnitudeSqr();
            if (thisDist < closestDist || closestDist == 0.0f)
                pNextCrim = pCriminal;
        }
    }
    return pNextCrim;
}

bool CTaskComplexKillCriminal::ChangeTarget(CPed *pPed)
{
    if (m_pCriminal == pPed)
        return true;
    if (pPed == NULL || pPed->m_nHealth <= 0.0f)
        return false;
    if (m_pCriminal && m_pCriminal->m_nPedFlags.bInVehicle)
        return false;
    if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT &&
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) != true)
        return false;

    int32 i;
    for (i = 0; i < 5; i++)
    {
        CPed *pCriminal = m_pCopPed->GetCriminalToKill(i);
        if (pCriminal == pPed && pPed->m_nHealth > 0.0f)
            break;
    }
    if (i == 5)
        return false;

    TIDYREF(m_pCriminal, (CEntity **)&m_pCriminal);
    m_pCriminal = pPed;
    REGREF(m_pCriminal, (CEntity **)&m_pCriminal);

    CCopPed *pPartner = m_pCopPed->GetPartner();
    if (pPartner && pPartner->m_nPedFlags.bInVehicle)
    {
        CTaskComplexKillCriminal *pPartnersTask =
            (CTaskComplexKillCriminal *)pPartner->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_KILL_CRIMINAL);
        if (pPartnersTask)
            pPartnersTask->ChangeTarget(pPed);
    }
    m_bIAmFinished = false;
    return true;
}

CTaskComplexCopInCar::CTaskComplexCopInCar(CVehicle *pCopVehicle, CPed *pColleague, CPed *pTargetPed, bool bIsDriver)
    : CTaskComplex(),
      m_pCopVehicle(pCopVehicle),
      m_pColleague(pColleague),
      m_pTargetPed(pTargetPed)
{
    m_bIsDriver = bIsDriver;
    m_bFirstTimeStoppedVehicle = true;
    if (m_pCopVehicle)
        REGREF(m_pCopVehicle, (CEntity **)&m_pCopVehicle);
    if (m_pColleague)
        REGREF(m_pColleague, (CEntity **)&m_pColleague);
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexCopInCar::~CTaskComplexCopInCar()
{
    TIDYREF(m_pCopVehicle, (CEntity **)&m_pCopVehicle);
    TIDYREF(m_pColleague, (CEntity **)&m_pColleague);
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskComplexCopInCar::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pSubTask)
    {
        bool ret = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        if (ret == true && pEvent)
        {
            if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage *)pEvent)->HasKilledPed() &&
                pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle == m_pCopVehicle && m_pCopVehicle &&
                m_pCopVehicle->IsDriver(pPed) == true)
            {
                m_pCopVehicle->SetStatus(STATUS_ABANDONED);
                m_pCopVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                m_pCopVehicle->AutoPilot.CruiseSpeed = 0;
            }
            return true;
        }
        return ret;
    }
    return true;
}

CTask *CTaskComplexCopInCar::CreateFirstSubTask(CPed *pPed)
{
    pPed->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
    if (m_pColleague == NULL)
        m_bIsDriver = true;
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
}

CTask *CTaskComplexCopInCar::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_FINISHED:
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
    {
        CTaskSimpleCarDrive *task = new CTaskSimpleCarDrive(m_pCopVehicle, NULL, false);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
    {
        pPed->GetPedIntelligence()->SetPedDecisionMakerType(1);
        CTaskComplexLeaveCar *task = new CTaskComplexLeaveCar(m_pCopVehicle, 0, 0, true, false);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT:
    {
        CTaskComplexPolicePursuit *task = new CTaskComplexPolicePursuit();
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
    {
        pPed->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
        CTaskComplexEnterCarAsDriver *task = new CTaskComplexEnterCarAsDriver(m_pCopVehicle);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
    {
        pPed->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
        CTaskComplexEnterCarAsPassenger *task = new CTaskComplexEnterCarAsPassenger(m_pCopVehicle, 0, false);
        return task;
    }
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
    {
        CTaskSimpleStandStill *task = new CTaskSimpleStandStill(1000, true, false, 8.0f);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
    {
        int iMissionType;
        int iAvoidCarsStyle = 2;
        float fDriveSpeed;
        if (m_pTargetPed->IsPlayer() == true)
        {
            if (m_pTargetPed->m_nPedFlags.bInVehicle)
            {
                iMissionType = CCarAI::FindPoliceCarMissionForWantedLevel();
                fDriveSpeed = CCarAI::FindPoliceCarSpeedForWantedLevel(m_pCopVehicle);
            }
            else
            {
                fDriveSpeed = CCarAI::FindPoliceCarSpeedForWantedLevel(m_pCopVehicle);
                iMissionType = 43;
            }
        }
        else
        {
            fDriveSpeed = m_pCopVehicle->pHandling->Transmission.m_fMaxFlatVelocity * 60.0f * 0.9f;
            if (m_pTargetPed->m_nPedFlags.bInVehicle)
                iMissionType = (CGeneral::GetRandomNumber() & 3) < 2 ? 4 : 2;
            else
                iMissionType = 55;
        }
        CTaskComplexCarDriveMission *task = new CTaskComplexCarDriveMission(
            m_pCopVehicle, m_pTargetPed->m_nPedFlags.bInVehicle ? (CEntity *)m_pTargetPed->m_pMyVehicle : m_pTargetPed,
            iMissionType, (int32)fDriveSpeed, 10.0f);
        return task;
    }
    case CTaskTypes::TASK_COMPLEX_WANDER:
    {
        CTaskComplexWanderCop *task = new CTaskComplexWanderCop(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8));
        return task;
    }
    }
    return NULL;
}

CTask *CTaskComplexCopInCar::CreateNextSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL || m_pTargetPed->GetPedState() == PED_DEAD)
        return NULL;

    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT, pPed);
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        m_pCopVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    case CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT:
    {
        CTaskComplexPolicePursuit *taskPursuit = (CTaskComplexPolicePursuit *)m_pSubTask;
        CWanted *pWanted = FindPlayerWanted(-1);
        if (pWanted->m_WantedLevel == WANTED_CLEAN)
            return NULL;
        if (pWanted->CanCopJoinPursuit((CCopPed *)pPed) == true && taskPursuit->CouldJoinPursuit())
        {
            if (m_pTargetPed->m_nPedFlags.bIsBeingArrested)
                return NULL;
            if (!m_pTargetPed->m_nPedFlags.bInVehicle || m_pTargetPed->m_pMyVehicle == m_pCopVehicle)
            {
                m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), 3000);
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
            }
            if (m_pCopVehicle == NULL)
            {
                m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), 3000);
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
            }
            CVector vDiff = pPed->GetPosition() - m_pCopVehicle->GetPosition();
            float d2 = vDiff.MagnitudeSqr();
            if (m_bIsDriver)
            {
                if (pPed->m_nPedFlags.bInVehicle)
                    return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
                else if (d2 < 16.0f)
                    return CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
                else
                {
                    m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), 3000);
                    return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
                }
            }
            else
            {
                m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), 3000);
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
            }
        }
        m_NextPursuitAttemptTimer.Set(CTimer::GetTimeInMilliseconds(), 3000);
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
    }
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            pPed->m_pMyVehicle->ChangeLawEnforcerState(true);
            m_bFirstTimeStoppedVehicle = false;
            m_bTargetInVehicleAtDriveMissionStart = m_pTargetPed->m_nPedFlags.bInVehicle;
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed);
        }
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT, pPed);
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
        m_bArrivedAtDestination = true;
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
    }
    return NULL;
}

CTask *CTaskComplexCopInCar::ControlSubTask(CPed *pPed)
{
    CTask *pSubTask = m_pSubTask;

    if (m_pTargetPed == NULL || m_pTargetPed->GetPedState() == PED_DEAD)
    {
        if (pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            pSubTask = NULL;
    }
    else
    {
        if (m_pCopVehicle && m_pCopVehicle->pDriver == NULL && m_pCopVehicle->AutoPilot.Mission)
            m_pCopVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;

        if (!m_bIsDriver && (m_pColleague == NULL || m_pColleague->GetPedState() == PED_DEAD))
            m_bIsDriver = true;

        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION:
            if (m_pTargetPed->m_nPedFlags.bInVehicle != m_bTargetInVehicleAtDriveMissionStart &&
                pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                m_bTargetInVehicleAtDriveMissionStart = m_pTargetPed->m_nPedFlags.bInVehicle;
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed);
            }
            if (m_bArrivedAtDestination && pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                pSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
            if (!m_bArrivedAtDestination)
                break;
            if (!m_bIsDriver)
            {
                if (pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                {
                    m_bArrivedAtDestination = false;
                    return CreateNextSubTask(pPed);
                }
                break;
            }
            if (!m_DriverGetOutTimer.IsSet())
            {
                int delay = CGeneral::GetRandomNumberInRange(m_bFirstTimeStoppedVehicle ? 3000 : 250,
                                                             m_bFirstTimeStoppedVehicle ? 5000 : 1500);
                m_DriverGetOutTimer.Set(CTimer::GetTimeInMilliseconds(), delay);
                break;
            }
            if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
                m_pTargetPed->m_pMyVehicle != m_pCopVehicle)
            {
                CVehicle *pTargetVehicle = m_pTargetPed->m_pMyVehicle;
                CVector vVecToTargetCar = pTargetVehicle->GetPosition() - pPed->GetPosition();
                float fDistToTargetCarSqr = vVecToTargetCar.MagnitudeSqr();
                CVector vTargetCarMoveSpeed = pTargetVehicle->m_vecMoveSpeed;
                float fMoveSpeedSqr = CTimer::GetTimeStep() * vTargetCarMoveSpeed.MagnitudeSqr() * 50.0f;
                if (fDistToTargetCarSqr > 100.0f || fMoveSpeedSqr > 1.0f)
                {
                    if (pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                    {
                        m_bArrivedAtDestination = false;
                        m_bFirstTimeStoppedVehicle = false;
                        m_DriverGetOutTimer.Unset();
                        m_bTargetInVehicleAtDriveMissionStart = m_pTargetPed->m_nPedFlags.bInVehicle;
                        return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION, pPed);
                    }
                }
            }
            if (m_DriverGetOutTimer.IsOutOfTime() && pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            {
                m_bArrivedAtDestination = false;
                m_DriverGetOutTimer.Unset();
                return CreateNextSubTask(pPed);
            }
            break;
        case CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT:
            if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
                m_pTargetPed->m_pMyVehicle != m_pCopVehicle && m_pCopVehicle && m_bIsDriver &&
                m_pCopVehicle->m_nHealth > 0.0f && m_pCopVehicle->m_pFire == NULL && !m_pCopVehicle->IsUpsideDown() &&
                !m_pCopVehicle->IsOnItsSide())
            {
                CVehicle *pTargetVehicle = m_pTargetPed->m_pMyVehicle;
                CVector vVecToCopCar = m_pCopVehicle->GetPosition() - pPed->GetPosition();
                float fDistToCopCarSqr = vVecToCopCar.MagnitudeSqr();
                CVector vVecToTargetCar = pTargetVehicle->GetPosition() - pPed->GetPosition();
                float fDistToTargetCarSqr = vVecToTargetCar.MagnitudeSqr();
                CVector vTargetCarMoveSpeed = pTargetVehicle->m_vecMoveSpeed;
                float fMoveSpeedSqr = CTimer::GetTimeStep() * vTargetCarMoveSpeed.MagnitudeSqr() * 50.0f;
                if ((fMoveSpeedSqr > 1.0f || fDistToTargetCarSqr > 100.0f) && fDistToCopCarSqr < 16.0f &&
                    pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                    pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
            }
            break;
        case CTaskTypes::TASK_COMPLEX_WANDER:
            if (m_NextPursuitAttemptTimer.IsOutOfTime() &&
                pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
                pSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_POLICE_PURSUIT, pPed);
            break;
        }
    }
    return pSubTask;
}
