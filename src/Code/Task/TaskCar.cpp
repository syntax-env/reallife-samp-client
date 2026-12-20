#include "TaskCar.h"
#include "TaskCarAccessories.h"
#include "TaskCarUtils.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskPlayer.h"
#include "TaskTypes.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Peds/PedIntelligence.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Control/carctrl.h"
#include "../Core/Pools.h"
#include "../Core/General.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Event/Events.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/specialfx.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/train.h"
#include "TaskSecondary.h"
#include "../Peds/PedGroup.h"
#include "../FrontEnd/hud.h"
#include "../Text/text.h"
#include "../Core/player.h"
#include "../Control/gamelogic.h"
#include "../Core/Pad.h"
#include "../Vehicles/Bike.h"
#include "../Ragdoll/IKChain.h"
#include "../EventHandler/EventHandler.h"
#include "../Vehicles/handlingMgr.h"
#include "../Renderer/HierarchyIds.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedType.h"
#include "TaskFlee.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Vehicles/VehicleAnimGroupData.h"
#include "../Renderer/weather.h"
#include "../Audio/AudioEngine.h"
#include "../Control/cheat.h"
#include "../Control/script.h"
#include "../Core/ModelIndices.h"
#include "../Event/EventGroup.h"
#include "TaskAttack.h"
#include "TaskManager.h"
#include <float.h>
#include "../Control/carai.h"
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define AIM_STICK_THRESHOLD 20.0f  // an aim stick pushed this far stops the camera turning with the ped getting in
#define PAD_PEDAL_FULL 255  // the accelerate or brake button fully pressed
#define ENTER_CAR_MAX_FAILS 15  // a ped that fails to get in this often gives up
#define UPSIDE_DOWN_EVENT_TIME_MS 2000  // a car upside down this long gives its driver CEventCarUpsideDown
#define BOP_CHANCE_ROLL 996  // a random 0 to 999 this high starts (or ends) a head or arm bop to the radio
#define BOP_MIN_TIME_MS 5000  // which lasts at least this long

// how the camera turns while the player gets in (m_nCamMovementChoice): slowly, to the front (braking), behind
// (accelerating), or not at all (aiming); MOVEMENT_RATES and MOVEMENT_CAPS hold the first three's rates
enum eMovementChoices
{
    GETIN_ROT_SLOW,
    GETIN_ROT_INFRONT,
    GETIN_ROT_BEHIND,
    GETIN_ROT_STILL,
};

CTaskComplexEnterCar::CTaskComplexEnterCar(CVehicle *pTargetVehicle, const bool bAsDriver,
                                           const bool bQuitAfterOpeningDoor, const bool bQuitAfterDraggingPedOut,
                                           const bool bCarryOnAfterFallingOff)
    : m_pTargetVehicle(pTargetVehicle),
      m_bAsDriver(bAsDriver),
      m_bQuitAfterOpeningDoor(bQuitAfterOpeningDoor),
      m_bQuitAfterDraggingPedOut(bQuitAfterDraggingPedOut),
      m_bCarryOnAfterFallingOff(bCarryOnAfterFallingOff),
      m_iTargetDoor(0),
      m_iTargetDoorOppositeToFlag(0),
      m_iTargetSeat(0),
      m_iDraggedPedDownTime(0),
      m_iMoveState(PEDMOVE_RUN),
      m_nNumGettingInSet(0),
      m_nCamMovementChoice(GETIN_ROT_SLOW),
      m_pTaskUtilityLineUpPedWithCar(NULL),
      m_bIsAborting(false),
      m_pDraggedPed(NULL),
      m_nDoorFlagsSet(0),
      m_fCruiseSpeed(-1.0f)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexEnterCar::~CTaskComplexEnterCar()
{
    TIDYREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
    if (m_pTaskUtilityLineUpPedWithCar)
        delete m_pTaskUtilityLineUpPedWithCar;
    if (m_pTargetVehicle)
    {
        m_pTargetVehicle->m_nNumGettingIn -= m_nNumGettingInSet;
        m_pTargetVehicle->ClearGettingInFlags(m_nDoorFlagsSet);
    }
}

CVector CTaskComplexEnterCar::GetTargetPos()
{
    if (m_iTargetDoor)
        return m_vTargetDoorPos;
    if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL)
        return ((CTaskComplexGoToCarDoorAndStandStill *)m_pSubTask)->GetTargetDoorPos();
    return CVector(0.0f, 0.0f, 0.0f);
}

static TweakFloat MOVEMENT_RATES[3] = {0.1f, 0.2f, 0.2f};
static TweakFloat MOVEMENT_CAPS[3] = {0.1f, 0.2f, 0.2f};
static TweakFloat MOVEMENT_EXTRA_BETA_MULT = 0.7f;
static TweakFloat MOVEMENT_EXTRA_BETA_BIGVEH = 0.13962634f;

void CTaskComplexEnterCar::GetCameraStickModifier(CPed *pPed, float fCamDist, float &fAlpha, float &fBeta,
                                                  float &fStickAlpha, float &fStickBeta)
{
    if (m_pTargetVehicle == NULL)
        return;

    if (m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        return;

    CPad *pPad = CPad::GetPad(0);

    if (pPed->GetPedType() == PEDTYPE_PLAYER2)
        pPad = CPad::GetPad(1);

    // original bug: TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE is tested twice
    if (GetSubTask() && (GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE ||
                         GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE ||
                         GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP ||
                         GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT ||
                         GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_GET_IN ||
                         GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE))
    {
        if (CMaths::Abs(pPad->AimWeaponLeftRight(pPed, NULL)) > AIM_STICK_THRESHOLD ||
            CMaths::Abs(pPad->AimWeaponUpDown(pPed, NULL)) > AIM_STICK_THRESHOLD)
            m_nCamMovementChoice = GETIN_ROT_STILL;
        else if (pPad->GetAccelerate())
            m_nCamMovementChoice = GETIN_ROT_BEHIND;
        else if (pPad->GetBrake())
            m_nCamMovementChoice = GETIN_ROT_INFRONT;

        if (m_nCamMovementChoice != GETIN_ROT_STILL)
        {
            float fTargetBeta = m_pTargetVehicle->GetHeading() - HALFPI;
            float fSideOffset = DotProduct(pPed->GetPosition() - m_pTargetVehicle->GetPosition(),
                                           m_pTargetVehicle->GetMatrix().GetRight());
            float fExtraBeta = CMaths::ATan2(fSideOffset, fCamDist) * MOVEMENT_EXTRA_BETA_MULT;

            if (-m_pTargetVehicle->GetColModel().GetBoundBoxMin().y > fCamDist)
            {
                if (fExtraBeta > 0.0f)
                    fExtraBeta = -MOVEMENT_EXTRA_BETA_BIGVEH;
                else
                    fExtraBeta = MOVEMENT_EXTRA_BETA_BIGVEH;
            }

            if (m_nCamMovementChoice == GETIN_ROT_INFRONT)
            {
                fTargetBeta += PI;
                fTargetBeta += fExtraBeta;
            }
            else
                fTargetBeta -= fExtraBeta;

            if (fTargetBeta > fBeta + PI)
                fTargetBeta -= TWOPI;
            else if (fTargetBeta < fBeta - PI)
                fTargetBeta += TWOPI;

            fTargetBeta -= fBeta;
            if (fSideOffset > 0.0f)
            {
                if (m_nCamMovementChoice == GETIN_ROT_INFRONT)
                {
                    if (fTargetBeta <= -HALFPI)
                        fTargetBeta = -fTargetBeta;
                }
                else if (fTargetBeta >= HALFPI)
                    fTargetBeta = -fTargetBeta;
            }
            else
            {
                if (m_nCamMovementChoice == GETIN_ROT_INFRONT)
                {
                    if (fTargetBeta >= HALFPI)
                        fTargetBeta = -fTargetBeta;
                }
                else if (fTargetBeta <= -HALFPI)
                    fTargetBeta = -fTargetBeta;
            }

            if (fTargetBeta > MOVEMENT_CAPS[m_nCamMovementChoice])
                fTargetBeta = MOVEMENT_CAPS[m_nCamMovementChoice];
            else if (fTargetBeta < -MOVEMENT_CAPS[m_nCamMovementChoice])
                fTargetBeta = -MOVEMENT_CAPS[m_nCamMovementChoice];
            fStickBeta += fTargetBeta * MOVEMENT_RATES[m_nCamMovementChoice];

            static float BASE_GETIN_ALPHA = -0.17453294f;  // -10 degrees
            if (fAlpha > BASE_GETIN_ALPHA)
                fStickAlpha -= MOVEMENT_RATES[m_nCamMovementChoice] * MOVEMENT_RATES[m_nCamMovementChoice];
        }
    }
    else if (GetSubTask() && GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE)
    {
        // read and not used
        pPad->GetAccelerate();
        pPad->GetBrake();
    }
}

// The vehicle the camera has to keep clear of, while the ped is at or in it
CVehicle *CTaskComplexEnterCar::GetCameraAvoidVehicle()
{
    int nSubTaskType;
    if (m_pTargetVehicle && GetSubTask())
    {
        nSubTaskType = GetSubTask()->GetTaskType();
        switch (nSubTaskType)
        {
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
        case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
        case CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT:
        case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
            return m_pTargetVehicle;
        }
    }
    return NULL;
}

bool CTaskComplexEnterCar::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pTargetVehicle == NULL)
        return true;

    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
        {
            CTaskSimpleStandStill taskStandStill(-1, false, false, 8.0f);
            taskStandStill.ProcessPed(pPed);
            if (m_iTargetDoor)
            {
                CTaskSimpleCarSetPedOut taskSetPedOut(m_pTargetVehicle, m_iTargetDoor, false);
                taskSetPedOut.ProcessPed(pPed);
            }
            if (m_iTargetDoor && CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
            {
                CTaskSimpleCarCloseDoorFromOutside taskCloseDoor(m_pTargetVehicle, m_iTargetDoor, NULL);
                taskCloseDoor.MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
            }
        }
        return true;
    }

    bool bIsAbortable = false;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL)
        bIsAbortable = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return bIsAbortable;
}

CTask *CTaskComplexEnterCar::CreateFirstSubTask(CPed *pPed)
{
    m_iEnterCarStartTime = CTimer::GetTimeInMilliseconds();

    if (m_pTargetVehicle == NULL || m_pTargetVehicle->m_pFire || !CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) ||
        !CCarEnterExit::IsPedHealthy(*pPed))
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);

    if (!m_bAsDriver && m_pTargetVehicle->m_nMaxPassengers == 0)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);

    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN &&
        ((CTrain *)m_pTargetVehicle)->m_nTrainFlags.bDerailed)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);

    {
        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
        if (m_bAsDriver && !m_bQuitAfterOpeningDoor && !m_bQuitAfterDraggingPedOut && pPedGroup &&
            pPedGroup->GetGroupMembership()->IsLeader(pPed))
        {
            CEventLeaderEnteredCarAsDriver *pEventLeaderEnteredCarAsDriver =
                new CEventLeaderEnteredCarAsDriver(m_pTargetVehicle);
            CEventGroupEvent eventGroupEvent(pPed, pEventLeaderEnteredCarAsDriver);
            const bool b = pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
        }

        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle == m_pTargetVehicle)
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED, pPed);
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
        }

        if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER, pPed);
        else
        {
            CTask *pNewTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL, pPed);
            // four model indices that seem to be what a swimming ped can board (unconfirmed: nothing here names them)
            if (pNewTask && pPed->m_nPhysicalFlags.bIsInWater && !pPed->GetIsStanding() &&
                (m_pTargetVehicle->GetModelIndex() == MODEL_SKIMMER ||
                 m_pTargetVehicle->GetModelIndex() == MODEL_LEVIATHN ||
                 m_pTargetVehicle->GetModelIndex() == MODEL_SEASPAR ||
                 m_pTargetVehicle->GetModelIndex() == MODEL_VORTEX))
            {
                if (CCarEnterExit::GetNearestCarDoor(*pPed, *m_pTargetVehicle, m_vTargetDoorPos, m_iTargetDoor))
                {
                    ((CTaskComplexGoToCarDoorAndStandStill *)pNewTask)->SetTargetDoor(m_iTargetDoor);
                    ((CTaskComplexGoToCarDoorAndStandStill *)pNewTask)->SetTargetDoorPos(m_vTargetDoorPos);
                    ((CTaskComplexGoToCarDoorAndStandStill *)pNewTask)->SetTryingToEnterInWater();
                }
            }
            return pNewTask;
        }
    }
}

CTask *CTaskComplexEnterCar::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pSubTask = new CTaskSimpleCarDriveTimed(m_pTargetVehicle, -1);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToCarDoorAndStandStill(m_pTargetVehicle, m_iMoveState, m_bAsDriver, m_iTargetSeat,
                                                            CTaskComplexGoToCarDoorAndStandStill::ms_fTargetRadius,
                                                            CTaskComplexGoToCarDoorAndStandStill::ms_fSlowDownDistance,
                                                            CTaskComplexGoToCarDoorAndStandStill::ms_fMaxSeekDistance,
                                                            CTaskComplexGoToCarDoorAndStandStill::ms_iMaxSeekTime);
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
        pSubTask =
            new CTaskSimpleCarWaitForDoorNotToBeInUse(m_pTargetVehicle, m_iTargetDoor, m_iTargetDoorOppositeToFlag);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
        pSubTask =
            new CTaskSimpleCarAlign(m_pTargetVehicle, m_vTargetDoorPos, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
        pSubTask = new CTaskSimpleCarOpenDoorFromOutside(m_pTargetVehicle, m_iTargetDoor,
                                                         m_pTaskUtilityLineUpPedWithCar, m_bQuitAfterOpeningDoor);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
        pSubTask = new CTaskSimpleCarOpenLockedDoorFromOutside(m_pTargetVehicle, m_iTargetDoor,
                                                               m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
        pSubTask = new CTaskSimplePickUpBike(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
        if (pPed && pPed->IsPlayer() == true && !CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText)
        {
            CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText = true;
            CHud::SetHelpMessage("JCK_HLP", TheText.Get("JCK_HLP"), false, false, false, 0);
        }
        pSubTask = new CTaskSimpleCarSlowDragPedOut(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar,
                                                    m_bQuitAfterDraggingPedOut);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
        pSubTask = new CTaskSimpleCarGetIn(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
        pSubTask =
            new CTaskSimpleCarCloseDoorFromInside(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
        pSubTask = new CTaskSimpleCarShuffle(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
        pSubTask = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
        pSubTask =
            new CTaskSimpleCarSetPedInAsPassenger(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
        pSubTask = new CTaskSimpleCarSetPedOut(m_pTargetVehicle, m_iTargetDoor, true);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
        pSubTask = new CTaskComplexEnterBoatAsDriver(m_pTargetVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_LR)
            pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_HIGHIMPACT_RIGHT, ANIM_STD_PED, 2000);
        else
            pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_HIGHIMPACT_LEFT, ANIM_STD_PED, 2000);

        if (FindPlayerPed(-1) == pPed)
            CWorld::Players[CWorld::PlayerInFocus].SetLastTargetVehicle(m_pTargetVehicle);

        if (pPed && !pPed->m_nPedFlags.bInVehicle)
            pPed->SetUsesCollision(true);

        if (m_pTargetVehicle)
            CTaskSimpleCarSetPedOut::PositionPedOutOfCollision(pPed, m_pTargetVehicle, m_iTargetDoor);

        if (m_pTargetVehicle)
        {
            m_pTargetVehicle->m_nNumGettingIn -= m_nNumGettingInSet;
            m_nNumGettingInSet = 0;
            m_pTargetVehicle->ClearGettingInFlags(m_nDoorFlagsSet);
            m_nDoorFlagsSet = 0;
            if (!m_pTargetVehicle->IsDoorMissing(m_iTargetDoor))
            {
                if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                    (((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_INTACT ||
                     ((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_BASHED))
                {
                    uint32 nStatus = ((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                    ((CAutomobile *)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
                }
            }
        }
        break;
    case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
    {
        CVector vDir = m_pTargetVehicle->GetMatrix().GetRight();
        if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_LR)
            vDir *= -1.0f;
        pSubTask = new CTaskSimpleWaitUntilPedIsOutCar(m_pDraggedPed, vDir);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
        pSubTask =
            new CTaskSimpleCarCloseDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_FINISHED:
        if (pPed)
        {
            if (!pPed->m_nPedFlags.bInVehicle)
            {
                if (!pPed->GetUsesCollision())
                {
                    pPed->SetUsesCollision(true);
                    if (m_pTargetVehicle && m_iTargetDoor)
                        CTaskSimpleCarSetPedOut::PositionPedOutOfCollision(pPed, m_pTargetVehicle, m_iTargetDoor);
                }
            }

            if (pPed->IsPlayer() == true && m_pTargetVehicle && m_pTargetVehicle->IsLawEnforcementVehicle() &&
                m_bAsDriver && !m_bQuitAfterOpeningDoor && !m_bQuitAfterDraggingPedOut && m_nDoorFlagsSet)
            {
                CEventCopCarBeingStolen event(pPed, m_pTargetVehicle);
                GetEventGlobalGroup()->Add(event, false);
            }

            if (!pPed->m_nPedFlags.bInVehicle && m_bAsDriver && !m_bQuitAfterOpeningDoor && !m_bQuitAfterDraggingPedOut)
            {
                CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
                if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(pPed) == true)
                {
                    CEventLeaderQuitEnteringCarAsDriver *pEventLeaderQuitEnteringCarAsDriver =
                        new CEventLeaderQuitEnteringCarAsDriver;
                    CEventGroupEvent eventGroupEvent(pPed, pEventLeaderQuitEnteringCarAsDriver);
                    pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
                }
            }

            if (pPed->IsPlayer() == true && !pPed->m_nPedFlags.bInVehicle && m_pTargetVehicle &&
                m_pTargetVehicle->pDriver && !m_bQuitAfterOpeningDoor)
            {
                if (m_fCruiseSpeed >= 0.0f)
                    m_pTargetVehicle->AutoPilot.CruiseSpeed = m_fCruiseSpeed;
            }
            else if (!pPed->IsPlayer() && pPed->m_nPedFlags.bInVehicle && m_pTargetVehicle)
            {
                if (m_fCruiseSpeed >= 0.0f)
                    m_pTargetVehicle->AutoPilot.CruiseSpeed = m_fCruiseSpeed;
            }
        }
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexEnterCar::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;

    if (m_bIsAborting)
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            break;
        case CTaskTypes::TASK_NONE:
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        case CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL:
        case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
        case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
        case CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT:
        case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
        case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        }
    }
    else if (!m_pTargetVehicle || !CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle))
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            if (pPed->m_nPedFlags.bInVehicle)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            else if (m_bAsDriver && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL:
        {
            CTaskComplexGoToCarDoorAndStandStill *p = (CTaskComplexGoToCarDoorAndStandStill *)m_pSubTask;
            bool bSkipAlignAndGoOn = false;
            if (!p->HasAchievedDoor())
            {
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            }
            m_iTargetDoor = p->GetTargetDoor();
            m_vTargetDoorPos = p->GetTargetDoorPos();
            m_iTargetDoorOppositeToFlag = ComputeTargetDoorOppositeToFlag();
            if (CCarEnterExit::IsCarDoorInUse(*m_pTargetVehicle, m_iTargetDoor, m_iTargetDoorOppositeToFlag) == true)
            {
                if (pPed->IsPlayer() == true)
                {
                    pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
                    pPed->SetMoveState(PEDMOVE_STILL);
                    ((CPlayerPed *)pPed)->SetRealMoveAnim();
                }
                else
                {
                    pPed->SetMoveState(PEDMOVE_STILL);
                    pPed->SetMoveAnim();
                }
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE, pPed);
                break;
            }
            if (CCarEnterExit::IsCarDoorReady(*m_pTargetVehicle, m_iTargetDoor) ||
                CCarEnterExit::CarHasPartiallyOpenDoor(*m_pTargetVehicle, m_iTargetDoor) == true)
            {
                SetVehicleFlags(pPed);
                PrepareVehicleForPedEnter(pPed);
                PreparePedForVehicleEnter(pPed);
                CreateTaskUtilityLineUpPedWithCar(pPed);
                if (m_pTargetVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
                    m_pTargetVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE && !bSkipAlignAndGoOn)
                {
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_ALIGN, pPed);
                    break;
                }
            }
            else
            {
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            }
        }
        // fall through: bikes don't align
        case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
            pNextSubTask = CreateNextSubTask_AfterSimpleCarAlign(pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
            if (CCarEnterExit::IsCarDoorReady(*m_pTargetVehicle, m_iTargetDoor) ||
                CCarEnterExit::CarHasPartiallyOpenDoor(*m_pTargetVehicle, m_iTargetDoor) == true)
            {
                SetVehicleFlags(pPed);
                PrepareVehicleForPedEnter(pPed);
                PreparePedForVehicleEnter(pPed);
                CreateTaskUtilityLineUpPedWithCar(pPed);
                if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
                    m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
                    pNextSubTask = CreateNextSubTask_AfterSimpleCarAlign(pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_ALIGN, pPed);
            }
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
            if (m_pTargetVehicle)
            {
                if (m_fCruiseSpeed >= 0.0f)
                    m_pTargetVehicle->AutoPilot.CruiseSpeed = m_fCruiseSpeed;
            }
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT:
            CCarEnterExit::MakeUndraggedPassengerPedsLeaveCar(*m_pTargetVehicle, m_pDraggedPed, pPed);
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
            if ((!pPed->IsPlayer() &&
                 m_pTargetVehicle->GetMoveSpeed().Magnitude2D() > CCarEnterExit::ms_fMaxSpeed_CanDragPedOut) ||
                (pPed->IsPlayer() == true &&
                 m_pTargetVehicle->GetMoveSpeed().Magnitude2D() > CCarEnterExit::ms_fMaxSpeed_PlayerCanDragPedOut))
            {
                pPed->SetUsesCollision(true);
                if (pPed->IsPlayer() == true)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP, pPed);
            }
            else if (m_bQuitAfterOpeningDoor)
            {
                m_bQuitAfterOpeningDoor = false;
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else if (m_bQuitAfterDraggingPedOut ||
                     CCarEnterExit::IsCarSlowJackRequired(*m_pTargetVehicle, m_iTargetDoor, *pPed) == true)
            {
                m_pDraggedPed = CCarEnterExit::ComputeSlowJackedPed(*m_pTargetVehicle, m_iTargetDoor);
                if (m_pDraggedPed)
                    REGREF(m_pDraggedPed, (CEntity **)&m_pDraggedPed);

                if (m_bQuitAfterDraggingPedOut || (m_pDraggedPed && !CPedGroups::AreInSameGroup(m_pDraggedPed, pPed) &&
                                                   !m_pDraggedPed->m_nPedFlags.bDontDragMeOutCar))
                {
                    if (m_pDraggedPed && m_pDraggedPed->IsPlayer() == true &&
                        CGameLogic::SkipState == CGameLogic::SK_FADEOUT)
                    {
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pDraggedPed);
                        if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(m_pDraggedPed) == true)
                        {
                            CEventLeaderQuitEnteringCarAsDriver *pEventLeaderExitedCarAsDriver =
                                new CEventLeaderQuitEnteringCarAsDriver;
                            CEventGroupEvent eventGroupEvent(m_pDraggedPed, pEventLeaderExitedCarAsDriver);
                            pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
                        }
                    }
                    else if (m_pDraggedPed)
                    {
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT, pPed);
                        m_pDraggedPed->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                            new CTaskComplexCarSlowBeDraggedOutAndStandUp(m_pTargetVehicle, m_iTargetDoor), true);
                        CEventDraggedOutCar event(m_pTargetVehicle, pPed, m_pTargetVehicle->pDriver == m_pDraggedPed);
                        m_pDraggedPed->GetPedIntelligence()->AddEvent(event, true);
                        if (m_pTargetVehicle->pDriver == m_pDraggedPed)
                        {
                            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pDraggedPed);
                            if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(m_pDraggedPed) == true)
                            {
                                CEventLeaderExitedCarAsDriver *pEventLeaderExitedCarAsDriver =
                                    new CEventLeaderExitedCarAsDriver;
                                CEventGroupEvent eventGroupEvent(m_pDraggedPed, pEventLeaderExitedCarAsDriver);
                                pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
                            }
                        }
                    }
                    else if (m_bQuitAfterDraggingPedOut)
                    {
                        if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                        {
                            if (((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) ==
                                    DT_DOOR_INTACT ||
                                ((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) ==
                                    DT_DOOR_BASHED)
                            {
                                uint32 nStatus =
                                    ((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                                ((CAutomobile *)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
                            }
                        }
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                    }
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
                }
                else if (m_pDraggedPed && m_bAsDriver && m_pTargetVehicle->IsDriver(m_pDraggedPed) == true)
                {
                    if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor) == true)
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                }
                else if (m_pDraggedPed && !m_bAsDriver &&
                         m_pDraggedPed == m_pTargetVehicle->pPassengers[CCarEnterExit::ComputePassengerIndexFromCarDoor(
                                              *m_pTargetVehicle, m_iTargetDoor)])
                {
                    if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor) == true)
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                }
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
            if (m_bQuitAfterDraggingPedOut)
            {
                m_bQuitAfterDraggingPedOut = false;
                if (m_pDraggedPed)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
        {
            CCarEnterExit::MakeUndraggedPassengerPedsLeaveCar(*m_pTargetVehicle, m_pDraggedPed, pPed);
            bool bSwingDoor = false;
            if (m_bAsDriver && pPed->IsPlayer() == true && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                m_pTargetVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
                m_pTargetVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE)
            {
                // pedal to the floor: leave the door swinging rather than close it
                if (Pads[0].GetAccelerate() >= PAD_PEDAL_FULL || Pads[0].GetBrake() >= PAD_PEDAL_FULL)
                {
                    bSwingDoor = true;
                    if (((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_INTACT ||
                        ((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_BASHED)
                    {
                        if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor) == true)
                        {
                            uint32 nStatus = ((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                            ((CAutomobile *)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
                        }
                    }
                }
            }

            if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor) && !bSwingDoor)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE, pPed);
            else if (m_bAsDriver)
            {
                if (m_iTargetDoor == CAR_DOOR_RF && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                    !m_pTargetVehicle->UsesTandemSeating())
                {
                    if (m_pTargetVehicle->pDriver)
                    {
                        CEventDraggedOutCar event(m_pTargetVehicle, pPed, true);
                        m_pTargetVehicle->pDriver->GetPedIntelligence()->AddEvent(event, true);
                        if (m_pTargetVehicle->pDriver->IsAlive() == true)
                            m_pTargetVehicle->pDriver->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                                new CTaskComplexLeaveCarAndDie(m_pTargetVehicle,
                                                               CCarEnterExit::ComputeTargetDoorToExit(
                                                                   *m_pTargetVehicle, *m_pTargetVehicle->pDriver),
                                                               0),
                                true);
                        else
                            m_pTargetVehicle->pDriver->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                                new CTaskComplexLeaveCar(m_pTargetVehicle,
                                                         CCarEnterExit::ComputeTargetDoorToExit(
                                                             *m_pTargetVehicle, *m_pTargetVehicle->pDriver),
                                                         0, false, true),
                                true);
                    }
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE, pPed);
                }
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER, pPed);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
            if (m_pTargetVehicle && CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) == true &&
                CCarEnterExit::IsPedHealthy(*pPed) == true)
            {
                if (m_bAsDriver && m_iTargetDoor == CAR_DOOR_RF)
                {
                    if (m_pTargetVehicle->pDriver)
                    {
                        CEventDraggedOutCar event(m_pTargetVehicle, pPed, true);
                        m_pTargetVehicle->pDriver->GetPedIntelligence()->AddEvent(event, true);
                        if (m_pTargetVehicle->pDriver->IsAlive() == true && m_pTargetVehicle->pDriver->m_nHealth > 0.0f)
                            m_pTargetVehicle->pDriver->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                                new CTaskComplexLeaveCar(m_pTargetVehicle,
                                                         CCarEnterExit::ComputeTargetDoorToExit(
                                                             *m_pTargetVehicle, *m_pTargetVehicle->pDriver),
                                                         0, false, true),
                                true);
                        else
                            m_pTargetVehicle->pDriver->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                                new CTaskComplexLeaveCarAndDie(m_pTargetVehicle,
                                                               CCarEnterExit::ComputeTargetDoorToExit(
                                                                   *m_pTargetVehicle, *m_pTargetVehicle->pDriver),
                                                               0),
                                true);
                    }
                    if (m_pTargetVehicle->UsesTandemSeating())
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE, pPed);
                }
                else if (m_bAsDriver)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER, pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
            if (FindPlayerPed(-1) == pPed)
                CWorld::Players[CWorld::PlayerInFocus].SetLastTargetVehicle(NULL);
            if (m_bCarryOnAfterFallingOff)
            {
                CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                return CreateFirstSubTask(pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_NONE:
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
        case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        }
    }
    return pNextSubTask;
}

CTask *CTaskComplexEnterCar::ControlSubTask(CPed *pPed)
{
    CTask *pReturnSubTask = m_pSubTask;

    if (pPed->IsPlayer() && !m_bQuitAfterDraggingPedOut && m_pTargetVehicle &&
        CCarEnterExit::IsPlayerToQuitCarEnter(*pPed, *m_pTargetVehicle, m_iEnterCarStartTime, m_pSubTask))
    {
        if (m_bAsDriver && !m_bQuitAfterOpeningDoor && !m_bQuitAfterDraggingPedOut && CPedGroups::IsGroupLeader(pPed) &&
            m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_GET_IN)
        {
            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
            if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(pPed))
            {
                CEventLeaderQuitEnteringCarAsDriver *pEventLeaderQuitEnteringCarAsDriver =
                    new CEventLeaderQuitEnteringCarAsDriver();
                CEventGroupEvent eventGroupEvent(pPed, pEventLeaderQuitEnteringCarAsDriver);
                pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
            }
        }

        CPed *pTempDraggedPed = NULL;
        if (m_iTargetDoor > 0)
            pTempDraggedPed = CCarEnterExit::ComputeSlowJackedPed(*m_pTargetVehicle, m_iTargetDoor);
        if (pTempDraggedPed && pTempDraggedPed->m_nPedFlags.bDontDragMeOutCar)
            m_bQuitAfterOpeningDoor = true;
        else
            m_bQuitAfterDraggingPedOut = true;
    }

    if (!m_pTargetVehicle || !CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) || !CCarEnterExit::IsPedHealthy(*pPed))
    {
        m_bIsAborting = true;
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    }
    else
    {
        if (m_bAsDriver || pPed->IsPlayer())
        {
            switch (m_pSubTask->GetTaskType())
            {
            case CTaskTypes::TASK_NONE:
            case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
            case CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL:
            case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
                if (pPed->IsPlayer() &&
                    CCarEnterExit::IsPlayerToQuitCarEnter(*pPed, *m_pTargetVehicle, m_iEnterCarStartTime, m_pSubTask))
                {
                    if (m_bAsDriver && !m_bQuitAfterOpeningDoor && !m_bQuitAfterDraggingPedOut &&
                        CPedGroups::IsGroupLeader(pPed))
                    {
                        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
                        if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(pPed))
                        {
                            CEventLeaderQuitEnteringCarAsDriver *pEventLeaderQuitEnteringCarAsDriver =
                                new CEventLeaderQuitEnteringCarAsDriver();
                            CEventGroupEvent eventGroupEvent(pPed, pEventLeaderQuitEnteringCarAsDriver);
                            pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
                        }
                    }
                    pReturnSubTask = NULL;
                }
                break;
            }
        }
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL)
    {
        CTaskComplexGoToCarDoorAndStandStill *p = (CTaskComplexGoToCarDoorAndStandStill *)m_pSubTask;
        if (p->GetTargetDoor())
            m_vTargetDoorPos = p->GetTargetDoorPos();
    }

    return pReturnSubTask;
}

CTask *CTaskComplexEnterCar::CreateNextSubTask_AfterSimpleCarAlign(CPed *pPed)
{
    CTask *pNextSubTask = NULL;

    if ((!pPed->IsPlayer() &&
         m_pTargetVehicle->GetMoveSpeed().Magnitude2D() > CCarEnterExit::ms_fMaxSpeed_CanDragPedOut) ||
        (pPed->IsPlayer() == true &&
         m_pTargetVehicle->GetMoveSpeed().Magnitude2D() > CCarEnterExit::ms_fMaxSpeed_PlayerCanDragPedOut))
    {
        pPed->SetUsesCollision(true);
        if (pPed->IsPlayer() == true)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP, pPed);
    }
    else if (m_bQuitAfterOpeningDoor)
    {
        if (CCarEnterExit::CarHasDoorToOpen(*m_pTargetVehicle, m_iTargetDoor) == true)
        {
            if (CCarEnterExit::CarHasOpenableDoor(*m_pTargetVehicle, m_iTargetDoor, *pPed) == true)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE, pPed);
        }
        else
        {
            m_bQuitAfterOpeningDoor = false;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
    }
    else if (!m_bQuitAfterDraggingPedOut &&
             CCarEnterExit::IsCarQuickJackPossible(*m_pTargetVehicle, m_iTargetDoor, *pPed))
    {
        // TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT has no case in CreateSubTask: no subtask
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT, pPed);
    }
    else if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
             m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
    {
        if (CCarEnterExit::IsCarSlowJackRequired(*m_pTargetVehicle, m_iTargetDoor, *pPed) == true)
        {
            m_pDraggedPed = CCarEnterExit::ComputeSlowJackedPed(*m_pTargetVehicle, m_iTargetDoor);
            if (m_pDraggedPed)
                REGREF(m_pDraggedPed, (CEntity **)&m_pDraggedPed);

            if (m_pDraggedPed && m_pDraggedPed->IsPlayer() == true && CGameLogic::SkipState == CGameLogic::SK_FADEOUT)
            {
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pDraggedPed);
                if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(m_pDraggedPed) == true)
                {
                    CEventLeaderQuitEnteringCarAsDriver *pEventLeaderExitedCarAsDriver =
                        new CEventLeaderQuitEnteringCarAsDriver;
                    CEventGroupEvent eventGroupEvent(m_pDraggedPed, pEventLeaderExitedCarAsDriver);
                    pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
                }
                return pNextSubTask;
            }
            // CAR_WINDSCREEN: one more door number bikes have, flagged as the driver's (ComputeDoorFlag)
            if (m_bQuitAfterDraggingPedOut)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT, pPed);
            else if (m_iTargetDoor != CAR_WINDSCREEN)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);

            int nExitDoor;
            if (m_iTargetDoor == CAR_WINDSCREEN && m_pTargetVehicle->pPassengers[0] == NULL)
                nExitDoor = CAR_DOOR_LR;
            else
                nExitDoor = CAR_DOOR_LF;
            m_pDraggedPed->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                new CTaskSimpleBikeJacked(m_pTargetVehicle, nExitDoor, m_iDraggedPedDownTime, pPed, true), true);

            int iDownTimeOffset = 200;

            if (m_pDraggedPed == m_pTargetVehicle->pDriver && m_pTargetVehicle->pPassengers[0])
            {
                m_pTargetVehicle->pPassengers[0]->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                    new CTaskSimpleBikeJacked(m_pTargetVehicle, CAR_DOOR_LR, m_iDraggedPedDownTime + iDownTimeOffset,
                                              pPed, false),
                    true);
                if (m_pTargetVehicle->pDriver == m_pDraggedPed)
                {
                    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pDraggedPed);
                    if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(m_pDraggedPed) == true)
                    {
                        CEventLeaderExitedCarAsDriver *pEventLeaderExitedCarAsDriver =
                            new CEventLeaderExitedCarAsDriver;
                        CEventGroupEvent eventGroupEvent(m_pDraggedPed, pEventLeaderExitedCarAsDriver);
                        pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
                    }
                }
            }
        }
        else if (m_bQuitAfterDraggingPedOut)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        else if (m_pTargetVehicle->GetStatus() == STATUS_ABANDONED &&
                 m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (m_pTargetVehicle->GetMatrix().GetRight().z < 0.5f &&
                m_pTargetVehicle->GetMatrix().GetRight().z > -0.5f && m_pTargetVehicle->GetMatrix().GetUp().z > 0.0f)
            {
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
                ((CBike *)m_pTargetVehicle)->m_nBikeFlags.bGettingPickedUp = true;
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
    }
    else if (CCarEnterExit::CarHasDoorToOpen(*m_pTargetVehicle, m_iTargetDoor) == true)
    {
        if (CCarEnterExit::CarHasOpenableDoor(*m_pTargetVehicle, m_iTargetDoor, *pPed) == true)
        {
            if (m_bQuitAfterOpeningDoor || m_bQuitAfterDraggingPedOut)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE, pPed);
            else if (ANIM_VEH_CONVERTIBLE == m_pTargetVehicle->pHandling->AnimGroup + ANIM_VEH_STD &&
                     m_iTargetDoor == CAR_DOOR_LF && !m_pTargetVehicle->pDriver)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE, pPed);
    }
    else if (CCarEnterExit::IsCarSlowJackRequired(*m_pTargetVehicle, m_iTargetDoor, *pPed) == true)
    {
        m_pDraggedPed = CCarEnterExit::ComputeSlowJackedPed(*m_pTargetVehicle, m_iTargetDoor);
        if (m_pDraggedPed)
            REGREF(m_pDraggedPed, (CEntity **)&m_pDraggedPed);

        if (m_pDraggedPed && m_pDraggedPed->IsPlayer() == true && CGameLogic::SkipState == CGameLogic::SK_FADEOUT)
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pDraggedPed);
            if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(m_pDraggedPed) == true)
            {
                CEventLeaderQuitEnteringCarAsDriver *pEventLeaderExitedCarAsDriver =
                    new CEventLeaderQuitEnteringCarAsDriver;
                CEventGroupEvent eventGroupEvent(m_pDraggedPed, pEventLeaderExitedCarAsDriver);
                pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
            }
        }
        else if (!m_bQuitAfterDraggingPedOut && (!m_pDraggedPed || CPedGroups::AreInSameGroup(m_pDraggedPed, pPed) ||
                                                 m_pDraggedPed->m_nPedFlags.bDontDragMeOutCar))
        {
            if (m_pDraggedPed && m_bAsDriver && m_pTargetVehicle->IsDriver(m_pDraggedPed) == true)
            {
                if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor) == true)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else if (m_pDraggedPed && !m_bAsDriver &&
                     m_pDraggedPed == m_pTargetVehicle->pPassengers[CCarEnterExit::ComputePassengerIndexFromCarDoor(
                                          *m_pTargetVehicle, m_iTargetDoor)])
            {
                if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor) == true)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
        }
        else if (m_bQuitAfterDraggingPedOut && !m_pDraggedPed)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        else
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT, pPed);
            m_pDraggedPed->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                new CTaskComplexCarSlowBeDraggedOutAndStandUp(m_pTargetVehicle, m_iTargetDoor), true);
            CEventDraggedOutCar event(m_pTargetVehicle, pPed, m_pTargetVehicle->pDriver == m_pDraggedPed);
            m_pDraggedPed->GetPedIntelligence()->AddEvent(event, true);
            if (m_pTargetVehicle->pDriver == m_pDraggedPed)
            {
                CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(m_pDraggedPed);
                if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(m_pDraggedPed) == true)
                {
                    CEventLeaderExitedCarAsDriver *pEventLeaderExitedCarAsDriver = new CEventLeaderExitedCarAsDriver;
                    CEventGroupEvent eventGroupEvent(m_pDraggedPed, pEventLeaderExitedCarAsDriver);
                    pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
                }
            }
        }
    }
    else if (m_bQuitAfterDraggingPedOut)
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    else
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);

    if (!m_pTargetVehicle->m_nVehicleFlags.bIsBus)
    {
        int32 time;
        for (int32 i = 0; i < 8; i++)
        {
            if (m_pTargetVehicle->pPassengers[i])
            {
                if (pPed->GetPedIntelligence()->IsFriendlyWith(*m_pTargetVehicle->pPassengers[i]) ||
                    CPedGroups::AreInSameGroup(pPed, m_pTargetVehicle->pPassengers[i]) == true)
                    time = CGeneral::GetRandomNumberInRange(2000, 3000);
                else
                    time = CGeneral::GetRandomNumberInRange(6000, 8000);
                g_ikChainMan.LookAt("TaskEnterCar", m_pTargetVehicle->pPassengers[i], pPed, time, BONETAG_HEAD, NULL,
                                    false, 0.5f, 350, 3, false);
            }
        }
        if (m_pTargetVehicle->pDriver)
        {
            if (pPed->GetPedIntelligence()->IsFriendlyWith(*m_pTargetVehicle->pDriver) ||
                CPedGroups::AreInSameGroup(pPed, m_pTargetVehicle->pDriver) == true)
                time = CGeneral::GetRandomNumberInRange(2000, 3000);
            else
                time = CGeneral::GetRandomNumberInRange(6000, 8000);
            g_ikChainMan.LookAt("TaskEnterCar", m_pTargetVehicle->pDriver, pPed, time, BONETAG_HEAD, NULL, false, 0.5f,
                                350, 3, false);
        }
    }
    return pNextSubTask;
}

// A driver getting in through the passenger's door also takes the driver's door
int CTaskComplexEnterCar::ComputeTargetDoorOppositeToFlag()
{
    int iTargetDoorOppositeToFlag = 0;
    if (m_bAsDriver)
    {
        if (m_iTargetDoor == CAR_DOOR_RF)
            iTargetDoorOppositeToFlag = CAR_DOOR_LF;
    }
    return iTargetDoorOppositeToFlag;
}

void CTaskComplexEnterCar::SetVehicleFlags(CPed *pPed)
{
    const uint32 nDoorGettingInFlag = CCarEnterExit::ComputeDoorFlag(*m_pTargetVehicle, m_iTargetDoor, true);
    m_pTargetVehicle->SetGettingInFlags(nDoorGettingInFlag);
    m_nDoorFlagsSet = nDoorGettingInFlag;
    m_nNumGettingInSet = 1;
    m_pTargetVehicle->m_nNumGettingIn++;
    if (m_iTargetDoorOppositeToFlag)
    {
        const uint8 nOppositeDoorFlag =
            CCarEnterExit::ComputeDoorFlag(*m_pTargetVehicle, m_iTargetDoorOppositeToFlag, true);
        if (nOppositeDoorFlag != nDoorGettingInFlag)
        {
            m_pTargetVehicle->SetGettingInFlags(nOppositeDoorFlag);
            m_nDoorFlagsSet |= nOppositeDoorFlag;
        }
    }
}

void CTaskComplexEnterCar::PrepareVehicleForPedEnter(CPed *pPed)
{
    if (m_pTargetVehicle->AutoPilot.CruiseSpeed)
        m_fCruiseSpeed = m_pTargetVehicle->AutoPilot.CruiseSpeed;
    if (pPed->IsPlayer() == true && CCarEnterExit::CarHasDoorToOpen(*m_pTargetVehicle, m_iTargetDoor) == true &&
        !CCarEnterExit::CarHasOpenableDoor(*m_pTargetVehicle, m_iTargetDoor, *pPed))
        // the original reloads and stores the cruise speed here (line 3559): an assignment whose value is the
        // speed itself (unconfirmed what the source wrote)
        m_pTargetVehicle->AutoPilot.CruiseSpeed = m_pTargetVehicle->AutoPilot.CruiseSpeed;
    else
        m_pTargetVehicle->AutoPilot.CruiseSpeed = 0;
}

void CTaskComplexEnterCar::PreparePedForVehicleEnter(CPed *pPed)
{
    pPed->SetUsesCollision(false);
    if (pPed->GetPedIntelligence()->GetTaskDuck(true))
        pPed->GetPedIntelligence()->GetTaskDuck(true)->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
}

void CTaskComplexEnterCar::CreateTaskUtilityLineUpPedWithCar(CPed *pPed)
{
    CVector vInitialBlendVector;
    vInitialBlendVector.FromSubtract(CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor),
                                     pPed->GetPosition());
    const int iBlendTime = 600;
    m_pTaskUtilityLineUpPedWithCar =
        new CTaskUtilityLineUpPedWithCar(vInitialBlendVector, iBlendTime, 0, m_iTargetDoor);
}

const int CTaskComplexEnterCarAsDriverTimed::ms_iTime = 20000;
const int CTaskComplexEnterCarAsPassengerTimed::ms_iTime = 20000;

CTaskComplexEnterCarAsDriver::CTaskComplexEnterCarAsDriver(CVehicle *pTargetVehicle)
    : CTaskComplexEnterCar(pTargetVehicle, true, false, false, false)
{
}

CTaskComplexEnterCarAsDriver::~CTaskComplexEnterCarAsDriver()
{
}

CTaskComplexEnterCarAsPassenger::CTaskComplexEnterCarAsPassenger(CVehicle *pTargetVehicle, const int iTargetSeat,
                                                                 const bool bCarryOnAfterFallingOff)
    : CTaskComplexEnterCar(pTargetVehicle, false, false, false, bCarryOnAfterFallingOff)
{
    m_iTargetSeat = iTargetSeat;
}

CTaskComplexEnterCarAsPassenger::~CTaskComplexEnterCarAsPassenger()
{
}

CTaskComplexOpenDriverDoor::CTaskComplexOpenDriverDoor(CVehicle *pTargetVehicle)
    : CTaskComplexEnterCar(pTargetVehicle, true, true, false, false)
{
    m_iTargetSeat = CAR_DOOR_LF;
}

CTaskComplexOpenDriverDoor::~CTaskComplexOpenDriverDoor()
{
}

CTaskComplexOpenPassengerDoor::CTaskComplexOpenPassengerDoor(CVehicle *pTargetVehicle, const int iTargetSeat)
    : CTaskComplexEnterCar(pTargetVehicle, false, true, false, false)
{
    m_iTargetSeat = iTargetSeat;
}

CTaskComplexOpenPassengerDoor::~CTaskComplexOpenPassengerDoor()
{
}

CTaskComplexDragPedFromCar::CTaskComplexDragPedFromCar(CPed *pTargetPed, const int iDraggedPedDownTime)
    : CTaskComplexEnterCar(NULL, false, false, true, false),
      m_pTargetPed(pTargetPed)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    m_iDraggedPedDownTime = iDraggedPedDownTime;
}

CTaskComplexDragPedFromCar::~CTaskComplexDragPedFromCar()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

CTask *CTaskComplexDragPedFromCar::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetPed && m_pTargetPed->m_pMyVehicle && m_pTargetPed->m_nPedFlags.bInVehicle &&
        (m_pTargetPed->m_pMyVehicle->IsPassenger(m_pTargetPed) || m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed)))
    {
        TIDYREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
        m_pTargetVehicle = m_pTargetPed->m_pMyVehicle;
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
        if (m_pTargetVehicle->pDriver == m_pTargetPed)
            m_bAsDriver = true;
        else
            m_bAsDriver = false;
        m_bQuitAfterOpeningDoor = false;
        m_bQuitAfterDraggingPedOut = true;
        if (m_pTargetVehicle)
        {
            if ((m_pTargetVehicle->pHandling->mFlags & MF_TANDEM_SEATING) ||
                m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
                m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
                m_iTargetSeat = 0;
            else
                m_iTargetSeat = CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *m_pTargetPed);
        }
        return CTaskComplexEnterCar::CreateFirstSubTask(pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
}

CTask *CTaskComplexDragPedFromCar::ControlSubTask(CPed *pPed)
{
    if (!m_nNumGettingInSet && m_pTargetPed && !m_pTargetPed->m_nPedFlags.bInVehicle &&
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
    return CTaskComplexEnterCar::ControlSubTask(pPed);
}

CTaskComplexEnterCarAsDriverTimed::CTaskComplexEnterCarAsDriverTimed(CVehicle *pTargetVehicle, const int iTime)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_iTime(iTime),
      m_iMoveState(PEDMOVE_RUN),
      m_timer()
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexEnterCarAsDriverTimed::~CTaskComplexEnterCarAsDriverTimed()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexEnterCarAsDriverTimed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE))
    {
        if (pEvent == NULL || !CEventHandler::IsTemporaryEvent(*pEvent))
            m_timer.Stop();
    }
    return b;
}

CTask *CTaskComplexEnterCarAsDriverTimed::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexEnterCarAsDriverTimed::CreateFirstSubTask(CPed *pPed)
{
    if (m_iTime >= 0)
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
    CTaskComplexEnterCarAsDriver *p = new CTaskComplexEnterCarAsDriver(m_pTargetVehicle);
    p->SetMoveState(m_iMoveState);
    return p;
}

CTask *CTaskComplexEnterCarAsDriverTimed::ControlSubTask(CPed *pPed)
{
    if (!m_pTargetVehicle)
        return NULL;
    CTaskComplexEnterCarAsDriver *pTaskEnterCarAsDriver = (CTaskComplexEnterCarAsDriver *)m_pSubTask;
    if (m_timer.IsOutOfTime() && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) &&
        !pPed->m_nPedFlags.bInVehicle && m_pTargetVehicle->pDriver == NULL)
    {
        CTaskSimpleCarSetPedInAsDriver *p = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, NULL);
        p->SetIsWarpingPedIntoCar();
        return p;
    }
    return m_pSubTask;
}

void CTaskComplexEnterCarAsDriverTimed::StopTimer(const CEvent *pEvent)
{
    if (!CEventHandler::IsTemporaryEvent(*pEvent))
        m_timer.Stop();
}

CTaskComplexEnterCarAsPassengerTimed::CTaskComplexEnterCarAsPassengerTimed(CVehicle *pTargetVehicle,
                                                                           const int iTargetSeat, const int iTime,
                                                                           const bool bCarryOnAfterFallingOff)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_iTime(iTime),
      m_iTargetSeat(iTargetSeat),
      m_bCarryOnAfterFallingOff(bCarryOnAfterFallingOff),
      m_iMoveState(PEDMOVE_RUN),
      m_timer()
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexEnterCarAsPassengerTimed::~CTaskComplexEnterCarAsPassengerTimed()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexEnterCarAsPassengerTimed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE))
    {
        if (pEvent == NULL || !CEventHandler::IsTemporaryEvent(*pEvent))
            m_timer.Stop();
    }
    return b;
}

CTask *CTaskComplexEnterCarAsPassengerTimed::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexEnterCarAsPassengerTimed::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetVehicle)
    {
        if (m_iTime >= 0)
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
        CTaskComplexEnterCarAsPassenger *pTask =
            new CTaskComplexEnterCarAsPassenger(m_pTargetVehicle, m_iTargetSeat, m_bCarryOnAfterFallingOff);
        pTask->SetMoveState(m_iMoveState);
        return pTask;
    }
    return NULL;
}

CTask *CTaskComplexEnterCarAsPassengerTimed::ControlSubTask(CPed *pPed)
{
    if (!m_pTargetVehicle)
        return NULL;
    CTaskComplexEnterCarAsPassenger *pTaskEnterCarAsPassenger = (CTaskComplexEnterCarAsPassenger *)m_pSubTask;
    if (m_timer.IsOutOfTime() && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) &&
        !pPed->m_nPedFlags.bInVehicle)
    {
        if ((m_iTargetSeat == 0 && m_pTargetVehicle->m_nNumPassengers < m_pTargetVehicle->m_nMaxPassengers) ||
            m_pTargetVehicle
                    ->pPassengers[CCarEnterExit::ComputePassengerIndexFromCarDoor(*m_pTargetVehicle, m_iTargetSeat)] ==
                NULL)
        {
            CTaskSimpleCarSetPedInAsPassenger *p =
                new CTaskSimpleCarSetPedInAsPassenger(m_pTargetVehicle, m_iTargetSeat, NULL);
            p->SetIsWarpingPedIntoCar();
            return p;
        }
    }
    return m_pSubTask;
}

void CTaskComplexEnterCarAsPassengerTimed::StopTimer(const CEvent *pEvent)
{
    if (!CEventHandler::IsTemporaryEvent(*pEvent))
        m_timer.Stop();
}

CTaskComplexEnterCarAsPassengerWait::CTaskComplexEnterCarAsPassengerWait(CVehicle *pTargetVehicle, CPed *pWaitForPed,
                                                                         const bool bForceFrontSeat,
                                                                         const int iMoveState)
    : m_pTargetVehicle(pTargetVehicle),
      m_pWaitForPed(pWaitForPed),
      m_iEnterCarFails(0),
      m_bForceFrontSeat(bForceFrontSeat),
      m_iMoveState(iMoveState),
      m_bPlayedSample(false)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
    if (m_pWaitForPed)
        REGREF(m_pWaitForPed, (CEntity **)&m_pWaitForPed);
}

CTaskComplexEnterCarAsPassengerWait::~CTaskComplexEnterCarAsPassengerWait()
{
    TIDYREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
    if (m_pWaitForPed)
        m_pWaitForPed->CleanUpOldReference((CEntity **)&m_pWaitForPed);
}

CTask *CTaskComplexEnterCarAsPassengerWait::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (NULL == m_pTargetVehicle)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pNextSubTask = CreateSubTask(
            NULL == m_pWaitForPed ? CTaskTypes::TASK_FINISHED : CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_IN_CAR, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_IN_CAR:
        pNextSubTask = CreateSubTask(NULL == m_pTargetVehicle ? CTaskTypes::TASK_FINISHED
                                                              : CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED,
                                     pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED:
        if (pPed->m_nPedFlags.bInVehicle)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        else
        {
            m_iEnterCarFails++;
            if (m_iEnterCarFails > ENTER_CAR_MAX_FAILS)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            else
                pNextSubTask = CreateSubTask(
                    NULL == m_pTargetVehicle ? CTaskTypes::TASK_FINISHED : CTaskTypes::TASK_COMPLEX_SEQUENCE, pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        pNextSubTask = CreateSubTask(NULL == m_pTargetVehicle ? CTaskTypes::TASK_FINISHED
                                                              : CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED,
                                     pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexEnterCarAsPassengerWait::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle == m_pTargetVehicle &&
        m_pTargetVehicle->IsPassenger(pPed))
    {
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED, pPed);
    }
    // The line table puts both tests on one line (4065): the wait test at the `&&` (27), the target test at the
    // condition's start (10), as `\telse if(0==m_pWaitForPed && m_pTargetVehicle)` gives (by the columns the file
    // writes `0==`: CreateNextSubTask's 3992:5/8). The no-wait, no-target path falls into the ternary's block, so that
    // block has two predecessors and SimplifyCFG can't fold the target test into a select: it reaches codegen as a
    // branch and is if-converted into the original's `ite eq; movweq; movne`.
    else if (NULL == m_pWaitForPed && m_pTargetVehicle)
    {
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED, pPed);
    }
    else
    {
        return CreateSubTask(NULL == m_pTargetVehicle ? CTaskTypes::TASK_FINISHED
                                                      : CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL,
                             pPed);
    }
}

CTask *CTaskComplexEnterCarAsPassengerWait::ControlSubTask(CPed *pPed)
{
    if (!m_bPlayedSample && m_pWaitForPed && m_pWaitForPed->IsPlayer() == true)
    {
        CTask *pGetIn = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_GET_IN);
        if (pGetIn)
        {
            m_bPlayedSample = true;
            pPed->Say(CONTEXT_GLOBAL_CAR_GET_IN, 0, 1.0f, false, false, false);
        }
    }
    else if (!m_bPlayedSample && !m_pWaitForPed)
    {
        CPedGroup *pGroup = CPedGroups::GetPedsGroup(pPed);
        if (pGroup)
        {
            CPed *pLeader = pGroup->GetGroupMembership()->GetLeader();
            if (pLeader && pLeader->IsPlayer() == true)
            {
                CTask *pGetIn = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_GET_IN);
                if (pGetIn)
                {
                    m_bPlayedSample = true;
                    pPed->Say(CONTEXT_GLOBAL_CAR_WAIT_FOR_ME, 0, 1.0f, false, false, false);
                }
            }
        }
    }

    // keep heading for the point of the vehicle that's closest now
    if (m_pTargetVehicle && m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL)
    {
        CVector vClosestPoint;
        if (CPedGeometryAnalyser::ComputeClosestSurfacePoint(*pPed, *m_pTargetVehicle, vClosestPoint) == true)
        {
            const CVector &vCurrTarget = ((CTaskComplexGoToPointAndStandStill *)m_pSubTask)->GetTarget();
            CVector vDiff;
            vDiff.FromSubtract(vClosestPoint, vCurrTarget);
            if (vDiff.MagnitudeSqr() > 0.025f)
                ((CTaskComplexGoToPointAndStandStill *)m_pSubTask)
                    ->SetTarget(vClosestPoint, 1.5f, CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance);
        }
        else
        {
            const CVector &vCurrTarget = ((CTaskComplexGoToPointAndStandStill *)m_pSubTask)->GetTarget();
            CVector vDiff;
            vDiff.FromSubtract(vClosestPoint, vCurrTarget);
            if (vDiff.MagnitudeSqr() > 0.025f)
            {
                const float fRadius =
                    CModelInfo::GetColModel(m_pTargetVehicle->GetModelIndex()).GetBoundRadius() + 1.5f;
                ((CTaskComplexGoToPointAndStandStill *)m_pSubTask)
                    ->SetTarget(m_pTargetVehicle->GetPosition(), fRadius,
                                CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance);
            }
        }
    }
    return m_pSubTask;
}

CTask *CTaskComplexEnterCarAsPassengerWait::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pSubTask = new CTaskSimpleCarDriveTimed(m_pTargetVehicle, 0);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    {
        CVector vClosestPoint;
        if (CPedGeometryAnalyser::ComputeClosestSurfacePoint(*pPed, *m_pTargetVehicle, vClosestPoint) == true)
            pSubTask = new CTaskComplexGoToPointAndStandStill(m_iMoveState, vClosestPoint, 1.5f,
                                                              CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance,
                                                              false, false);
        else
        {
            const float fRadius = CModelInfo::GetColModel(m_pTargetVehicle->GetModelIndex()).GetBoundRadius() + 1.5f;
            pSubTask = new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_pTargetVehicle->GetPosition(), fRadius,
                                                              CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance,
                                                              false, false);
        }
        break;
    }
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED:
        if (m_bForceFrontSeat)
        {
            const int iTargetSeat = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*m_pTargetVehicle, 0);
            pSubTask = new CTaskComplexEnterCarAsPassengerTimed(m_pTargetVehicle, iTargetSeat, -1, true);
            ((CTaskComplexEnterCarAsPassengerTimed *)pSubTask)->SetMoveState(m_iMoveState);
        }
        else
        {
            pSubTask = new CTaskComplexEnterCarAsPassengerTimed(m_pTargetVehicle, 0, -1, true);
            ((CTaskComplexEnterCarAsPassengerTimed *)pSubTask)->SetMoveState(m_iMoveState);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_IN_CAR:
        pSubTask = new CTaskSimpleWaitUntilPedIsInCar(m_pWaitForPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        pSubTask = new CTaskComplexSequence();
        ((CTaskComplexSequence *)pSubTask)
            ->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(m_pTargetVehicle,
                                                              CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                              CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
        ((CTaskComplexSequence *)pSubTask)->AddTask(new CTaskSimpleStandStill(1000, false, false, 8.0f));
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexLeaveCarAsPassengerWait::CTaskComplexLeaveCarAsPassengerWait(CVehicle *pTargetVehicle)
    : m_pTargetVehicle(pTargetVehicle)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexLeaveCarAsPassengerWait::~CTaskComplexLeaveCarAsPassengerWait()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

CTask *CTaskComplexLeaveCarAsPassengerWait::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        p = CreateSubTask(NULL == m_pTargetVehicle ? CTaskTypes::TASK_FINISHED : CTaskTypes::TASK_SIMPLE_GO_TO_POINT,
                          pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return p;
}

CTask *CTaskComplexLeaveCarAsPassengerWait::CreateFirstSubTask(CPed *pPed)
{
    if (!m_pTargetVehicle)
        return NULL;
    CPed *pFirstPassenger = GetNextPassengerToLeave();
    if (pFirstPassenger == pPed)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
}

CTask *CTaskComplexLeaveCarAsPassengerWait::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
    {
        CPed *pFirstPassenger = GetNextPassengerToLeave();
        if (pFirstPassenger == pPed && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
            pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    }
    return pReturnTask;
}

CTask *CTaskComplexLeaveCarAsPassengerWait::CreateSubTask(const int iTaskType, CPed *pPed) const
{
    CTask *p = NULL;
    switch (iTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        SetPedInZerothPassengerSeat(pPed);
        p = new CTaskComplexLeaveCar(m_pTargetVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        p = new CTaskSimpleCarDrive(m_pTargetVehicle, NULL, false);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
    {
        CVector vForward = m_pTargetVehicle->GetMatrix().GetForward();
        CVector vRight = m_pTargetVehicle->GetMatrix().GetRight();
        float fForward = CGeneral::GetRandomNumberInRange(1.0f, 2.0f) *
                         (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.5f ? 1.0f : -1.0f);
        float fRight = CGeneral::GetRandomNumberInRange(1.0f, 2.0f);
        vForward *= fForward;
        vRight *= fRight;
        CVector vTarget;
        vTarget.FromAdd(vRight, vForward);
        vTarget.FromAdd(pPed->GetPosition(), vTarget);
        p = new CTaskSimpleGoToPoint(PEDMOVE_WALK, vTarget, 1.5f, false, false);
        break;
    }
    }
    return p;
}

CPed *CTaskComplexLeaveCarAsPassengerWait::GetNextPassengerToLeave() const
{
    CPed *pFirstPassenger = NULL;
    const int N = m_pTargetVehicle->m_nMaxPassengers;
    int i;
    for (i = 0; i < N; i++)
    {
        if (m_pTargetVehicle->pPassengers[i])
        {
            pFirstPassenger = m_pTargetVehicle->pPassengers[i];
            break;
        }
    }
    return pFirstPassenger;
}

// Warps the ped into the front passenger's seat, the one it gets out of
void CTaskComplexLeaveCarAsPassengerWait::SetPedInZerothPassengerSeat(CPed *pPed) const
{
    CTaskSimpleCarSetPedOut task(m_pTargetVehicle, CAR_DOOR_RF, true);
    task.SetIsWarpingPedOutOfCar();
    task.ProcessPed(pPed);
    CTaskSimpleCarSetPedInAsPassenger task2(m_pTargetVehicle, CAR_DOOR_RF, NULL);
    task2.SetIsWarpingPedIntoCar();
    task2.ProcessPed(pPed);
}

CTaskComplexEnterBoatAsDriver::CTaskComplexEnterBoatAsDriver(CVehicle *pTargetVehicle)
    : m_pTargetVehicle(pTargetVehicle)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexEnterBoatAsDriver::~CTaskComplexEnterBoatAsDriver()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

CTask *CTaskComplexEnterBoatAsDriver::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    case CTaskTypes::TASK_COMPLEX_GET_ON_BOAT_SEAT:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_BOAT_STEERING_WHEEL:
        if (((CTaskComplexGoToBoatSteeringWheel *)m_pSubTask)->GetAchievedSteeringWheel())
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GET_ON_BOAT_SEAT);
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexEnterBoatAsDriver::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_pEntityStandingOn == m_pTargetVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_BOAT_STEERING_WHEEL);
    if (pPed->m_pGroundPhysical == m_pTargetVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_BOAT_STEERING_WHEEL);
    return CreateSubTask(CTaskTypes::TASK_FINISHED);
}

CTask *CTaskComplexEnterBoatAsDriver::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexEnterBoatAsDriver::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
        pSubTask = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, NULL);
        break;
    case CTaskTypes::TASK_COMPLEX_GET_ON_BOAT_SEAT:
        pSubTask = new CTaskComplexGetOnBoatSeat(m_pTargetVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_BOAT_STEERING_WHEEL:
        pSubTask = new CTaskComplexGoToBoatSteeringWheel(m_pTargetVehicle);
        break;
    }
    return pSubTask;
}

const int CTaskComplexStealCar::ms_iStealCarTime = 10000;

CTaskComplexStealCar::CTaskComplexStealCar(CVehicle *pTargetVehicle)
    : m_pTargetVehicle(pTargetVehicle),
      m_timer(),
      m_pOriginalDriver(NULL)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexStealCar::~CTaskComplexStealCar()
{
    TIDYREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
    if (m_pOriginalDriver)
        m_pOriginalDriver->CleanUpOldReference((CEntity **)&m_pOriginalDriver);
}

CTask *CTaskComplexStealCar::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    if (!m_pTargetVehicle)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_SET_PED_AS_AUTO_DRIVER, pPed);
            if (pPed->GetPedType() == PEDTYPE_CRIMINAL)
                pPed->Say(CONTEXT_GLOBAL_MUGGING, 0, 1.0f, false, false, false);
            if (m_pOriginalDriver && !m_pOriginalDriver->IsPlayer())
                m_pOriginalDriver->Say(CONTEXT_GLOBAL_MUGGED, 0, 1.0f, false, false, false);
        }
        break;
    case CTaskTypes::TASK_SIMPLE_SET_PED_AS_AUTO_DRIVER:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE, pPed);
        if (pPed->GetPedType() == PEDTYPE_CRIMINAL)
        {
            pPed->m_pMyVehicle->m_nVehicleFlags.bMadDriver = true;
            pPed->m_nPedFlags.bWantedByPolice = true;
        }
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
        if (pPed->m_nPedFlags.bInVehicle)
        {
            pPed->m_pMyVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
            pPed->m_pMyVehicle->AutoPilot.CruiseSpeed = 10;
        }
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexStealCar::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetVehicle)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iStealCarTime);
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, NULL);
    }
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, NULL);
}

CTask *CTaskComplexStealCar::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER && m_timer.IsOutOfTime() &&
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) == true)
        pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    return pReturnTask;
}

CTask *CTaskComplexStealCar::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        TIDYREF(m_pOriginalDriver, (CEntity **)&m_pOriginalDriver);
        if (m_pTargetVehicle && m_pTargetVehicle->pDriver)
        {
            m_pOriginalDriver = m_pTargetVehicle->pDriver;
            REGREF(m_pOriginalDriver, (CEntity **)&m_pOriginalDriver);
        }
        pSubTask = new CTaskComplexEnterCarAsDriver(m_pTargetVehicle);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pSubTask = new CTaskSimplePause(0);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_DRIVE_MISSION_FLEE_SCENE:
        pSubTask = new CTaskComplexCarDriveMissionFleeScene(m_pTargetVehicle);
        break;
    case CTaskTypes::TASK_SIMPLE_SET_PED_AS_AUTO_DRIVER:
        pSubTask = new CTaskSimpleSetPedAsAutoDriver(m_pTargetVehicle);
        break;
    case CTaskTypes::TASK_FINISHED:
        if (pPed && !pPed->m_nPedFlags.bInVehicle)
            pPed->SetUsesCollision(true);
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexLeaveCar::CTaskComplexLeaveCar(CVehicle *pTargetVehicle, const int iTargetDoor, const int iDelayTime,
                                           const bool bSensibleLeaveCar, const bool bForceGetOut)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_iTargetDoor(iTargetDoor),
      m_iDelayTime(iDelayTime),
      m_bSensibleLeaveCar(bSensibleLeaveCar),
      m_bForceGetOut(bForceGetOut),
      m_bDie(false),
      m_pTaskUtilityLineUpPedWithCar(NULL),
      m_nDoorFlagsSet(0),
      m_nNumGettingInSet(0),
      m_dieAnim(ANIM_STD_KO_FRONT),
      m_fDieAnimBlendDelta(4.0f),
      m_fDieAnimSpeed(1.0f),
      m_bIsInAir(false)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexLeaveCar::~CTaskComplexLeaveCar()
{
    if (m_pTargetVehicle)
    {
        m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
        m_pTargetVehicle->m_nNumGettingIn -= m_nNumGettingInSet;
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
    }
    if (m_pTaskUtilityLineUpPedWithCar)
        delete m_pTaskUtilityLineUpPedWithCar;
}

bool CTaskComplexLeaveCar::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pTargetVehicle == NULL)
        return true;
    switch (iPriority)
    {
    case ABORT_PRIORITY_IMMEDIATE:
    {
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
        if (pPed->m_nPedFlags.bInVehicle)
        {
            ComputeTargetDoor(pPed);
            CTaskSimpleCarCloseDoorFromOutside taskCloseDoor(m_pTargetVehicle, m_iTargetDoor, NULL);
            taskCloseDoor.MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
            CTaskSimpleCarSetPedOut task(m_pTargetVehicle, m_iTargetDoor, m_bSensibleLeaveCar);
            task.ProcessPed(pPed);
        }
        m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
        m_nDoorFlagsSet = 0;
        m_pTargetVehicle->m_nNumGettingIn -= m_nNumGettingInSet;
        m_nNumGettingInSet = 0;
        return true;
    }
    case ABORT_PRIORITY_URGENT:
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_DIE)
        {
            // always true: the subtask is a TASK_SIMPLE_DIE
            if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED)
            {
                if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent) == true)
                {
                    m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
                    m_nDoorFlagsSet = 0;
                    m_pTargetVehicle->m_nNumGettingIn -= m_nNumGettingInSet;
                    m_nNumGettingInSet = 0;
                    return true;
                }
            }
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN && pEvent &&
                 pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage *)pEvent)->HasKilledPed())
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent) == true)
            {
                m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
                m_nDoorFlagsSet = 0;
                m_pTargetVehicle->m_nNumGettingIn -= m_nNumGettingInSet;
                m_nNumGettingInSet = 0;
                return true;
            }
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL && pEvent &&
                 pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage *)pEvent)->HasKilledPed())
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent) == true)
            {
                m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
                m_nDoorFlagsSet = 0;
                m_pTargetVehicle->m_nNumGettingIn -= m_nNumGettingInSet;
                m_nNumGettingInSet = 0;
                return true;
            }
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT && pEvent &&
                 (pEvent->GetEventType() == CEventTypes::EVENT_IN_AIR ||
                  pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER))
        {
            if (pEvent->GetEventType() == CEventTypes::EVENT_IN_AIR)
                m_bIsInAir = true;
            bool bAborted = m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
            float fDoFallFrontBlend = 0.0f;
            if (bAborted == true)
            {
                if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE &&
                    pEvent->GetEventType() == CEventTypes::EVENT_IN_AIR && m_pTargetVehicle->GetNumContactWheels() == 0)
                {
                    CColPoint TestColPoint;
                    CEntity *pTestEntity;
                    if (m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE &&
                        m_pTargetVehicle->m_vecMoveSpeed.Magnitude() > 0.2f)
                        fDoFallFrontBlend = 8.0f;
                    else if (pPed->IsPlayer() == true &&
                             !CWorld::ProcessVerticalLine(pPed->GetPosition(), -10.0f, TestColPoint, pTestEntity, true,
                                                          false, false, false, true, false, NULL))
                        fDoFallFrontBlend = 8.0f;
                }
                else if (pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER && pPed->m_vecMoveSpeed.z < -0.3f)
                    fDoFallFrontBlend = 16.0f;
                if (fDoFallFrontBlend > 0.0f)
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_ONFRONT,
                                                 fDoFallFrontBlend);
            }
        }
        else if (pEvent && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED)
            return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
        break;
    }
    }
    return false;
}

// The TASK_FINISHED case sits in the line table's gap after the wait-to-slow-down case (4919-4926 hold no code, where
// every other case takes three lines); it leaves no code, but SimplifyCFG's removeCase moves the last case (the pause)
// into its slot, which gives the original's literal pool order (CTaskComplexLeaveBoat's vtable before
// CTaskSimplePause's). The functions above pass TASK_FINISHED to CreateSubTask
CTask *CTaskComplexLeaveCar::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pSubTask = new CTaskSimpleCarDriveTimed(m_pTargetVehicle, m_iDelayTime);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
        pSubTask = new CTaskSimpleCarWaitForDoorNotToBeInUse(m_pTargetVehicle, m_iTargetDoor, 0);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN:
        if (m_bDie)
            pSubTask = new CTaskSimpleCarWaitToSlowDown(m_pTargetVehicle, CTaskSimpleCarWaitToSlowDown::DONT_WAIT);
        else if (m_bSensibleLeaveCar)
        {
            if (pPed->IsPlayer())
                pSubTask = new CTaskSimpleCarWaitToSlowDown(m_pTargetVehicle,
                                                            CTaskSimpleCarWaitToSlowDown::SLOW_ENOUGH_TO_STEP_OR_JUMP);
            else
                pSubTask = new CTaskSimpleCarWaitToSlowDown(m_pTargetVehicle,
                                                            CTaskSimpleCarWaitToSlowDown::SLOW_ENOUGH_TO_STEP);
        }
        else
            pSubTask = new CTaskSimpleCarWaitToSlowDown(m_pTargetVehicle, CTaskSimpleCarWaitToSlowDown::DONT_WAIT);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT:
        pSubTask = new CTaskSimpleCarForcePedOut(m_pTargetVehicle, m_iTargetDoor);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_GET_OUT:
        pSubTask = new CTaskSimpleCarGetOut(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT:
        pSubTask = new CTaskSimpleCarJumpOut(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
        pSubTask =
            new CTaskSimpleCarCloseDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
        pSubTask = new CTaskSimpleCarSetPedOut(m_pTargetVehicle, m_iTargetDoor, m_bSensibleLeaveCar);
        break;
    case CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT:
        pSubTask = new CTaskComplexCarSlowBeDraggedOut(m_pTargetVehicle, m_iTargetDoor, true);
        break;
    case CTaskTypes::TASK_SIMPLE_DIE:
        pSubTask = new CTaskSimpleDie(ANIM_STD_PED, m_dieAnim, m_fDieAnimBlendDelta, m_fDieAnimSpeed);
        break;
    case CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL:
        pSubTask = new CTaskComplexGetUpAndStandStill();
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_BOAT:
        pSubTask = new CTaskComplexLeaveBoat(m_pTargetVehicle, 0);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pSubTask = new CTaskSimplePause(-1);
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexLeaveCar::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
    {
        if (!pPed->m_nPedFlags.bInVehicle)
            return NULL;
        if (!pPed->m_pMyVehicle->IsPassenger(pPed) && !pPed->m_pMyVehicle->IsDriver(pPed))
        {
            pPed->m_nPedFlags.bInVehicle = false;
            return NULL;
        }
        ComputeTargetDoor(pPed);
        bool bQuit = false;
        bool bWait = false;
        CTaskSimpleCarWaitForDoorNotToBeInUse::CheckDoorsFreeOfPeds(*m_pTargetVehicle, m_iTargetDoor, bQuit, bWait);
        if (!m_bForceGetOut && bWait)
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE, pPed);
        if (!m_bForceGetOut && bQuit)
            return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN, pPed);
    }
    case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN, pPed);
    case CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN:
        if (m_pTargetVehicle->CanPedStepOutCar(false) == true)
        {
            if (!CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetVehicle, m_iTargetDoor, NULL))
            {
                int iNewTargetDoor = 0;
                bool bPassengerBlocking = false;
                CPed *pPassenger = NULL;
                // try the opposite door, unless its seat is taken or being got into; the flags' bits are the doors:
                // 1 CAR_DOOR_LF, 2 CAR_DOOR_LR, 4 CAR_DOOR_RF, 8 CAR_DOOR_RR (CCarEnterExit::ComputeDoorFlag)
                switch (m_iTargetDoor)
                {
                case CAR_DOOR_LF:
                    if (!(m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
                          m_pTargetVehicle->UsesTandemSeating()) &&
                        (m_pTargetVehicle->pPassengers[0] || (m_pTargetVehicle->m_nGettingInFlags & CAR_DOOR_FLAG_RF)))
                        bPassengerBlocking = true;
                    iNewTargetDoor = CAR_DOOR_RF;
                    break;
                case CAR_DOOR_LR:
                    if (!(m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
                          m_pTargetVehicle->UsesTandemSeating()) &&
                        (m_pTargetVehicle->pPassengers[2] || (m_pTargetVehicle->m_nGettingInFlags & CAR_DOOR_FLAG_RR)))
                        bPassengerBlocking = true;
                    iNewTargetDoor = CAR_DOOR_RR;
                    break;
                case CAR_DOOR_RF:
                    if (m_pTargetVehicle->pDriver || (m_pTargetVehicle->m_nGettingInFlags & 1))
                        bPassengerBlocking = true;
                    iNewTargetDoor = CAR_DOOR_LF;
                    break;
                case CAR_DOOR_RR:
                    if (m_pTargetVehicle->pPassengers[1] || (m_pTargetVehicle->m_nGettingInFlags & 2))
                        bPassengerBlocking = true;
                    iNewTargetDoor = CAR_DOOR_LR;
                    break;
                }
                if (bPassengerBlocking ||
                    !CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetVehicle, iNewTargetDoor, NULL))
                {
                    PrepareVehicleForPedExit(pPed);
                    PreparePedForVehicleExit(pPed);
                    CreateTaskUtilityLineUpPedWithCar(pPed);
                    return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT, pPed);
                }
                if ((m_pTargetVehicle->pHandling->mFlags & MF_FORCE_DOORS_CHECK) &&
                    m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                    !((CAutomobile *)m_pTargetVehicle)->m_aCarNodes[iNewTargetDoor])
                {
                    PrepareVehicleForPedExit(pPed);
                    PreparePedForVehicleExit(pPed);
                    CreateTaskUtilityLineUpPedWithCar(pPed);
                    return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT, pPed);
                }
                m_iTargetDoor = iNewTargetDoor;
                PrepareVehicleForPedExit(pPed);
                PreparePedForVehicleExit(pPed);
                if (m_bDie)
                    return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT, pPed);
                CreateTaskUtilityLineUpPedWithCar(pPed);
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_OUT, pPed);
            }
            else
            {
                PrepareVehicleForPedExit(pPed);
                PreparePedForVehicleExit(pPed);
                if (m_bDie)
                    return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT, pPed);
                CreateTaskUtilityLineUpPedWithCar(pPed);
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_OUT, pPed);
            }
        }
        else
        {
            PrepareVehicleForPedExit(pPed);
            PreparePedForVehicleExit(pPed);
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT, pPed);
        }
    case CTaskTypes::TASK_SIMPLE_CAR_GET_OUT:
        m_pTaskUtilityLineUpPedWithCar->SetPedAndCarLinkState(2);
        if (!(m_bForceGetOut && m_pTargetVehicle->m_eDoorLockState == CARLOCK_UNLOCKED) &&
            CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
        if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
            CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor) == true)
        {
            if (((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_INTACT ||
                ((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_BASHED)
            {
                uint32 nStatus = ((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                ((CAutomobile *)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
            }
        }
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
    case CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT:
        if (m_bDie)
        {
            m_dieAnim = ANIM_STD_KO_FRONT;
            m_fDieAnimBlendDelta = 1000.0f;
            m_fDieAnimSpeed = 0.5f;
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE, pPed);
        }
        if (m_pTargetVehicle == NULL || m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
            m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
            return NULL;
        if (!m_bIsInAir && !pPed->m_nPedFlags.bIsDrowning)
        {
            m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
            m_nDoorFlagsSet = 0;
            m_pTargetVehicle->m_nNumGettingIn -= m_nNumGettingInSet;
            m_nNumGettingInSet = 0;
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL, pPed);
        }
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
    case CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL:
        if (pPed->m_nPedFlags.bInVehicle)
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
        return NULL;
    case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
        m_dieAnim = ANIM_STD_KO_FRONT;
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
    case CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT:
        m_dieAnim = ANIM_STD_HIT_FLOOR;
        m_fDieAnimBlendDelta = 1000.0f;
        m_fDieAnimSpeed = 0.5f;
        if (m_pTargetVehicle && m_pTargetVehicle->m_eDoorLockState == CARLOCK_LOCKED_INITIALLY)
            m_pTargetVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE, pPed);
    case CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT:
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
    case CTaskTypes::TASK_COMPLEX_LEAVE_BOAT:
        if (m_bDie)
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE, pPed);
        return NULL;
    }
    return pNextSubTask;
}

CTask *CTaskComplexLeaveCar::CreateFirstSubTask(CPed *pPed)
{
    if (((pPed->GetPedState() == PED_ARRESTED || pPed->m_nPedFlags.bIsBeingArrested) && pPed->IsPlayer()) ||
        !pPed->m_nPedFlags.bInVehicle)
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    if (m_pTargetVehicle->pDriver == pPed)
    {
        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
        if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(pPed) == true)
        {
            CEventLeaderExitedCarAsDriver *pEventLeaderExitedCarAsDriver = new CEventLeaderExitedCarAsDriver();
            CEventGroupEvent eventGroupEvent(pPed, pEventLeaderExitedCarAsDriver);
            pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
        }
        if (!pPed->IsPlayer())
            pPed->SetRadioStation();
        else if (pPed->m_pMyVehicle)
            pPed->m_pMyVehicle->m_VehicleAudioEntity.PlayerAboutToExitVehicleAsDriver();
    }
    return CreateSubTask(m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT
                             ? CTaskTypes::TASK_COMPLEX_LEAVE_BOAT
                             : CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED,
                         pPed);
}

CTask *CTaskComplexLeaveCar::ControlSubTask(CPed *pPed)
{
    if (m_pTargetVehicle == NULL)
        return NULL;
    if (!pPed->m_nPedFlags.bInVehicle && m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT &&
        m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT &&
        m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL &&
        m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_DIE)
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
    if (!m_bSensibleLeaveCar && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN)
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    return m_pSubTask;
}

void CTaskComplexLeaveCar::PrepareVehicleForPedExit(CPed *pPed)
{
    const uint8 nDoorFlags = CCarEnterExit::ComputeDoorFlag(*m_pTargetVehicle, m_iTargetDoor, true);
    m_nDoorFlagsSet = nDoorFlags;
    m_pTargetVehicle->SetGettingOutFlags(nDoorFlags);
    m_nNumGettingInSet = 1;
    m_pTargetVehicle->m_nNumGettingIn++;
    if (m_pTargetVehicle->pDriver && !m_pTargetVehicle->pDriver->IsPlayer() && m_pTargetVehicle->pDriver == pPed &&
        m_bSensibleLeaveCar)
    {
        m_pTargetVehicle->AutoPilot.CruiseSpeed = 0;
        m_pTargetVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
    }
    if (pPed->IsPlayer() == true && m_pTargetVehicle->pDriver == pPed)
        m_pTargetVehicle->SetStatus(STATUS_PLAYER_DISABLED);
}

void CTaskComplexLeaveCar::PreparePedForVehicleExit(CPed *pPed)
{
    pPed->SetPedState(PED_NONE);
}

// 0: no door picked yet
void CTaskComplexLeaveCar::ComputeTargetDoor(CPed *pPed)
{
    if (m_iTargetDoor == 0)
        m_iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *pPed);
}

void CTaskComplexLeaveCar::CreateTaskUtilityLineUpPedWithCar(CPed *pPed)
{
    const CVector vInitialBlendVector(0.0f, 0.0f, 0.0f);
    const int iBlendTime = 0;
    m_pTaskUtilityLineUpPedWithCar =
        new CTaskUtilityLineUpPedWithCar(vInitialBlendVector, iBlendTime, 0, m_iTargetDoor);
}

CTaskComplexLeaveBoat::CTaskComplexLeaveBoat(CVehicle *pTargetVehicle, const int iDelayTime)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_iDelayTime(iDelayTime)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexLeaveBoat::~CTaskComplexLeaveBoat()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

CTask *CTaskComplexLeaveBoat::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexLeaveBoat::CreateFirstSubTask(CPed *pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT);
}

CTask *CTaskComplexLeaveBoat::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexLeaveBoat::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
        pSubTask = new CTaskSimpleCarSetPedOut(m_pTargetVehicle, 0, true);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexLeaveCarAndDie::CreateFirstSubTask(CPed *pPed)
{
    pPed->SetPedState(PED_DIE);
    return CTaskComplexLeaveCar::CreateFirstSubTask(pPed);
}

CTask *CTaskComplexLeaveAnyCar::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexLeaveAnyCar::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        return new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, m_iDelayTime, m_bSensibleLeaveCar, m_bForcePedOut);
    return new CTaskSimpleNone();
}

CTask *CTaskComplexLeaveAnyCar::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexLeaveCarAndWander::CTaskComplexLeaveCarAndWander(CVehicle *pTargetVehicle, const int iTargetDoor,
                                                             const int iDelayTime, const bool bSensibleLeaveCar)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_iTargetDoor(iTargetDoor),
      m_iDelayTime(iDelayTime),
      m_bSensibleLeaveCar(bSensibleLeaveCar)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexLeaveCarAndWander::~CTaskComplexLeaveCarAndWander()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

CTask *CTaskComplexLeaveCarAndWander::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
    case CTaskTypes::TASK_NONE:
        // wander afterwards, unless that's already the default task
        if (pPed->GetPedIntelligence()->GetTaskDefault() == NULL ||
            pPed->GetPedIntelligence()->GetTaskDefault()->GetTaskType() != CTaskTypes::TASK_COMPLEX_WANDER)
            pPed->GetPedIntelligence()->AddTaskDefault(CTaskComplexWander::GetWanderTaskByPedType(*pPed), false);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexLeaveCarAndWander::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
    else
        return CreateSubTask(CTaskTypes::TASK_NONE);
}

CTask *CTaskComplexLeaveCarAndWander::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexLeaveCarAndWander::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime, m_bSensibleLeaveCar, false);
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    }
    return pSubTask;
}

CTaskComplexLeaveCarAndFlee::CTaskComplexLeaveCarAndFlee(CVehicle *pTargetVehicle, const CVector &vFleePoint,
                                                         const int iTargetDoor, const int iDelayTime,
                                                         bool bWaitUntilCarHasSlowedDown)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_iTargetDoor(iTargetDoor),
      m_vFleePoint(vFleePoint),
      m_iDelayTime(iDelayTime),
      m_bWaitUntilCarHasSlowedDown(bWaitUntilCarHasSlowedDown)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexLeaveCarAndFlee::~CTaskComplexLeaveCarAndFlee()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

CTask *CTaskComplexLeaveCarAndFlee::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            CVector w = pPed->m_pMyVehicle->GetMatrix().GetForward();
            const float fRadius = pPed->m_pMyVehicle->GetBoundRadius();
            w *= -2.0f * fRadius;
            m_vFleePoint.FromAdd(w, pPed->m_pMyVehicle->GetPosition());
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT);
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT:
        pPed->GetPedIntelligence()->AddTaskDefault(CTaskComplexWander::GetWanderTaskByPedType(*pPed), false);
        pNextSubTask = NULL;
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexLeaveCarAndFlee::CreateFirstSubTask(CPed *pPed)
{
    if (pPed->m_nPedFlags.bInVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
    else
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT);
}

CTask *CTaskComplexLeaveCarAndFlee::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexLeaveCarAndFlee::CreateSubTask(const int iSubTaskType) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask =
            new CTaskComplexLeaveCar(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime, m_bWaitUntilCarHasSlowedDown, true);
        break;
    case CTaskTypes::TASK_COMPLEX_SMART_FLEE_POINT:
        if (m_bWaitUntilCarHasSlowedDown)
            pSubTask = new CTaskComplexSmartFleePoint(m_pTargetVehicle->GetPosition(), false,
                                                      CTaskComplexSmartFleePoint::ms_fSafeDistance,
                                                      CTaskComplexSmartFleePoint::ms_iFleeTime);
        else
            pSubTask = new CTaskComplexSmartFleePoint(m_vFleePoint, false, CTaskComplexSmartFleePoint::ms_fSafeDistance,
                                                      CTaskComplexSmartFleePoint::ms_iFleeTime);
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        pSubTask = new CTaskSimpleGoToPoint(PEDMOVE_RUN, m_vFleePoint, CTaskSimpleGoTo::ms_fTargetRadius, false, false);
        break;
    }
    return pSubTask;
}

CTaskComplexScreamInCarThenLeave::CTaskComplexScreamInCarThenLeave(CVehicle *pTargetVehicle, const int iTargetDoor)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_iTargetDoor(iTargetDoor),
      m_timer()
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexScreamInCarThenLeave::~CTaskComplexScreamInCarThenLeave()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexScreamInCarThenLeave::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
    return false;
}

CTask *CTaskComplexScreamInCarThenLeave::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexScreamInCarThenLeave::CreateFirstSubTask(CPed *pPed)
{
    if (CTheScripts::IsPlayerOnAMission())
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE, pPed);
    else
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
}

CTask *CTaskComplexScreamInCarThenLeave::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask;
    if (m_timer.IsOutOfTime() && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE && m_pTargetVehicle)
    {
        if (m_pTargetVehicle->pDriver == NULL || m_pTargetVehicle->CanPedStepOutCar(false) ||
            m_pTargetVehicle->CanPedJumpOutCar(pPed) == true)
            pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE, pPed);
        else
        {
            pReturnTask = m_pSubTask;
            pPed->Say(CONTEXT_GLOBAL_PAIN_PANIC, 0, 1.0f, false, false, false);
        }
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
    {
        pReturnTask = m_pSubTask;
        pPed->Say(CONTEXT_GLOBAL_TRAPPED, 0, 1.0f, false, false, false);
    }
    else
        pReturnTask = m_pSubTask;
    return pReturnTask;
}

CTask *CTaskComplexScreamInCarThenLeave::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        m_timer.Set(CTimer::GetTimeInMilliseconds(), 5000);
        pSubTask = new CTaskSimpleCarDrive(m_pTargetVehicle, NULL, false);
        break;
    case CTaskTypes::TASK_FINISHED:
        pPed->GetPedIntelligence()->AddTaskDefault(CTaskComplexWander::GetWanderTaskByPedType(*pPed), false);
        pSubTask = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE:
        if (CTheScripts::IsPlayerOnAMission())
            pSubTask = new CTaskComplexLeaveCarAndFlee(m_pTargetVehicle, m_pTargetVehicle->GetPosition(), 0, 0, false);
        else
        {
            if ((CGeneral::GetRandomNumber() & 1023) > 512)
                pSubTask =
                    new CTaskComplexLeaveCarAndFlee(m_pTargetVehicle, m_pTargetVehicle->GetPosition(), 0, 0, false);
            else
                pSubTask =
                    new CTaskComplexLeaveCarAndFlee(m_pTargetVehicle, m_pTargetVehicle->GetPosition(), 0, 0, true);
        }
        break;
    }
    return pSubTask;
}

CTaskSimpleCarDrive::CTaskSimpleCarDrive(CVehicle *pTargetVehicle, CTaskUtilityLineUpPedWithCar *pUtility,
                                         const bool bDriveAnyCar)
    : CTaskSimple(),
      m_pTargetVehicle(pTargetVehicle),
      m_pAnimCloseDoor(NULL),
      m_pUtility(NULL),
      m_passengerTimer(),
      m_bDriveAnyCar(bDriveAnyCar),
      m_bFirstTime(true),
      m_bAddedPassengerAnim(false),
      m_bSetGettingInFlag(false),
      m_nUpsideDownCounter(0),
      m_broadcastStolenCarTimer()
{
    if (m_pTargetVehicle)
    {
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
    }

    if (pUtility)
    {
        m_pUtility = new CTaskUtilityLineUpPedWithCar(CVector(0.0f, 0.0f, 0.0f), 0, pUtility->GetZFlag(),
                                                      pUtility->GetTargetDoor());
    }

    m_isHeadBopActive = false;
    m_isArmBopActive = false;
    m_bopStartTime = -1;
    m_headBopBlend = 0.0f;
    m_currHeadBop = 0.0f;
    m_headBopDepth = 0.0f;
}

CTaskSimpleCarDrive::~CTaskSimpleCarDrive()
{
    TIDYREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);

    if (m_pUtility)
    {
        delete m_pUtility;
        m_pUtility = NULL;
    }

    if (m_bSetGettingInFlag)
    {
        m_pAnimCloseDoor->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        if (m_pTargetVehicle)
        {
            m_pTargetVehicle->ClearGettingOutFlags(1);
        }
    }
}

// Drivers on an attacking mission now and then look at their target
void CTaskSimpleCarDrive::TriggerIK(CPed *pPed)
{
    if (m_pTargetVehicle)
    {
        if (m_pTargetVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_FARAWAY ||
            m_pTargetVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE ||
            m_pTargetVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY ||
            m_pTargetVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_CLOSE ||
            m_pTargetVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_HANDBRAKESTOP)
        {
            if (!g_ikChainMan.IsLooking(pPed) && CGeneral::GetRandomNumberInRange(0, 100) <= 4)
                g_ikChainMan.LookAt("DriveCar", pPed, FindPlayerPed(0), 3000, BONETAG_HEAD, NULL, false,
                                    IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        }
        else if (m_pTargetVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMCAR_FARAWAY ||
                 m_pTargetVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMCAR_CLOSE)
        {
            if (!g_ikChainMan.IsLooking(pPed) && CGeneral::GetRandomNumberInRange(0, 100) <= 4)
            {
                if (m_pTargetVehicle->AutoPilot.pTargetEntity &&
                    m_pTargetVehicle->AutoPilot.pTargetEntity->GetIsTypeVehicle())
                {
                    if (((CVehicle *)m_pTargetVehicle->AutoPilot.pTargetEntity)->pDriver)
                        g_ikChainMan.LookAt("DriveCar", pPed,
                                            ((CVehicle *)m_pTargetVehicle->AutoPilot.pTargetEntity)->pDriver, 3000,
                                            BONETAG_HEAD, NULL, false, IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME,
                                            IK_LOOK_AT_PRIORITY, false);
                    else
                        g_ikChainMan.LookAt("DriveCar", pPed, m_pTargetVehicle->AutoPilot.pTargetEntity, 3000, -1, NULL,
                                            false, IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
                }
            }
        }
    }
}

void CTaskSimpleCarDrive::AbortIK(CPed *pPed)
{
    if (g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed);
}

bool CTaskSimpleCarDrive::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pPed->m_pMyVehicle, *pPed);
            CTaskSimpleCarSetPedOut task(m_pTargetVehicle, iTargetDoor, false);
            if (pEvent && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                task.SetIsFallingOutOfCar();
            task.ProcessPed(pPed);
        }
        AbortIK(pPed);
        return true;
    }
    m_bFirstTime = true;
    return !m_bSetGettingInFlag;
}

bool CTaskSimpleCarDrive::ProcessPed(CPed *pPed)
{
    bool8 playRadioAnim = false;

    playRadioAnim |= AudioEngine.HasRadioRetuneJustStarted();

    if (m_bDriveAnyCar && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle != m_pTargetVehicle)
    {
        TIDYREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
        m_pTargetVehicle = pPed->m_pMyVehicle;
        if (m_pTargetVehicle)
            REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
    }

    if (!m_pTargetVehicle || !pPed->m_nPedFlags.bInVehicle)
    {
        pPed->m_nPedFlags.bInVehicle = false;
        AbortIK(pPed);
        return true;
    }

    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
    if (CTheScripts::UpsideDownCars.IsCarUpsideDown(m_pTargetVehicle))
    {
        if (FindPlayerPed(-1) != pPed && FindPlayerPed(-1)->m_nPedFlags.bInVehicle &&
            FindPlayerPed(-1)->m_pMyVehicle == m_pTargetVehicle)
            pPed->Say(CONTEXT_GLOBAL_CAR_FLIPPED, 0, 1.0f, false, false, false);

        if (!pPedGroup || pPedGroup->GetGroupMembership()->IsLeader(pPed) == true)
        {
            m_nUpsideDownCounter += CTimer::GetTimeElapsedInMilliseconds();
            if (m_nUpsideDownCounter > UPSIDE_DOWN_EVENT_TIME_MS)
            {
                CEventCarUpsideDown event(m_pTargetVehicle);
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
        }
    }
    else
        m_nUpsideDownCounter = 0;

    if (pPed->IsPlayer() == true && m_pTargetVehicle->IsLawEnforcementVehicle())
    {
        if (!m_broadcastStolenCarTimer.IsSet() || m_broadcastStolenCarTimer.IsOutOfTime())
        {
            m_broadcastStolenCarTimer.Set(CTimer::GetTimeInMilliseconds(), 2000);
            CEventCopCarBeingStolen event(pPed, m_pTargetVehicle);
            GetEventGlobalGroup()->Add(event, false);
        }
    }

    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
        m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE ||
        m_pTargetVehicle->GetModelIndex() == MODEL_TRACTOR)
    {
        pPed->m_nPedFlags.bTestForShotInVehicle = true;
    }

    if (pPed->IsPlayer() == true && m_pTargetVehicle->pDriver == pPed)
    {
        CPad *pPad = ((CPlayerPed *)pPed)->GetPadFromPlayer();

        if (CCheat::IsCheatActive(CCheat::DRIVEBY_CHEAT) &&
            pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType != WEAPONTYPE_UNARMED &&
            pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_nAmmoTotal > 0 && m_pTargetVehicle->CanPedLeanOut(pPed) == true)
        {
            CTask *pTask = new CTaskSimpleGangDriveBy(NULL, NULL, 100.0f, 100, DRIVEBY_AI_ALL_DIRN, false);
            CEventScriptCommand eventScriptCommand(CTaskManager::TASK_PRIORITY_PRIMARY, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(eventScriptCommand, false);
        }

        if (pPed->m_pMyVehicle->GetModelIndex() != MODEL_STREAKC &&
            pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN &&
            ((CTrain *)pPed->m_pMyVehicle)->Door[FRONT_LEFT_DOOR].IsClosed() != true)
        {
            if (!pPad || (!pPad->GetAccelerate() && !pPad->GetSteeringLeftRight() && !pPad->GetBrake()))
            {
                const int animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup,
                                                                          ANIM_VEH_CLOSE_DOOR_ROLLING);
                pPed->m_pMyVehicle->ProcessOpenDoor(pPed, CAR_DOOR_LF, animGroup, ANIM_VEH_CLOSE_DOOR_ROLLING, 1.0f);
            }
        }
        else if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                 ((CAutomobile *)pPed->m_pMyVehicle)->Damage.GetDoorStatus(FRONT_LEFT_DOOR) == DT_DOOR_SWINGING_FREE)
        {
            if (!pPed->m_pMyVehicle->IsDoorMissing(FRONT_LEFT_DOOR))
            {
                CAnimBlendAssociation *pAnim =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_VEH_CLOSE_DOOR_ROLLING);
                if (!(pPed->m_pMyVehicle->m_nGettingOutFlags & 1) && !(pPed->m_pMyVehicle->m_nGettingInFlags & 1) &&
                    !pAnim)
                {
                    if (!pPad || (!pPad->GetAccelerate() && !pPad->GetSteeringLeftRight() && !pPad->GetBrake()))
                    {
                        pPed->m_pMyVehicle->SetGettingOutFlags(1);  // 1: CAR_DOOR_LF's bit
                        m_bSetGettingInFlag = true;
                        StartAnimDoorCloseRolling(pPed);
                        return false;
                    }
                }
                if (pAnim)
                {
                    const int animGroup =
                        CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
                    pPed->m_pMyVehicle->ProcessOpenDoor(pPed, CAR_DOOR_LF, animGroup, ANIM_VEH_CLOSE_DOOR_ROLLING,
                                                        pAnim->GetCurrentTime());
                }
                ProcessBopping(pPed, false);
            }
        }
        else
        {
            m_pTargetVehicle->ProcessDrivingAnims(pPed, playRadioAnim);
            ProcessBopping(pPed, true);
        }
    }
    else if (m_pTargetVehicle->pDriver == pPed)
    {
        m_pTargetVehicle->ProcessDrivingAnims(pPed, playRadioAnim);
        ProcessBopping(pPed, true);
    }
    else if (m_pTargetVehicle->IsPassenger(pPed) == true)
    {
        if (!m_bFirstTime && !m_bAddedPassengerAnim)
        {
            if (m_pTargetVehicle->GetRideAnimData())
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                             m_pTargetVehicle->GetRideAnimData()->m_animGroup, ANIM_BIKE_RIDE_P, 8.0f);
            m_bAddedPassengerAnim = true;
        }
        ProcessBopping(pPed, true);

        if (pPed->IsPlayer() == true && CGameLogic::IsCoopGameGoingOn() == true &&
            pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType != WEAPONTYPE_UNARMED &&
            pPed->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_nAmmoTotal > 0 &&
            m_pTargetVehicle->CanPedLeanOut(pPed) == true &&
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
        {
            bool bRhsSeat = true;
            if (m_pTargetVehicle->pPassengers[1] == pPed)
                bRhsSeat = false;
            CTask *pTask = new CTaskSimpleGangDriveBy(NULL, NULL, 100.0f, 100, DRIVEBY_AI_ALL_DIRN, bRhsSeat);
            CEventScriptCommand eventScriptCommand(CTaskManager::TASK_PRIORITY_PRIMARY, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(eventScriptCommand, false);
        }
    }

    CEntity *pHoldingEntity = pPed->GetEntityThatThisPedIsHolding();
    if (pHoldingEntity && pHoldingEntity->m_nModelIndex == MI_GANG_SMOKE && !g_ikChainMan.IsLooking(pPed) &&
        CGeneral::GetRandomNumberInRange(0, 60) == 15)
    {
        CTaskSimpleHoldEntity *pTask = (CTaskSimpleHoldEntity *)pPed->GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
        if (pTask)
        {
            if (m_pTargetVehicle->IsPassenger(pPed) == true)
                pTask->PlayAnim(ANIM_STD_CAR_SMOKING_PASS, ANIM_STD_PED);
            else
                pTask->PlayAnim(ANIM_STD_CAR_SMOKING, ANIM_STD_PED);
        }
    }

    CAnimBlendAssociation *pAnimSmoke =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_SMOKING);
    if (pAnimSmoke)
    {
        AbortIK(pPed);
        if (IsBopping())
            StopBopping();
    }
    else
        TriggerIK(pPed);

    if (pPed->GetCharCreatedBy() == RANDOM_CHAR && !CPedGroups::GetPedsGroup(pPed))
    {
        if (!m_pTargetVehicle->pDriver && m_pTargetVehicle->pPassengers[0] == pPed)
        {
            if (!m_passengerTimer.IsSet())
                m_passengerTimer.Set(CTimer::GetTimeInMilliseconds(), 4000);
            if (m_passengerTimer.IsOutOfTime())
            {
                CTaskComplexSequence *pSeq = new CTaskComplexSequence();
                pSeq->AddTask(new CTaskComplexLeaveCar(m_pTargetVehicle, 0, 0, true, false));
                pSeq->AddTask(new CTaskComplexCarDriveWander(m_pTargetVehicle, 0, 10.0f));
                CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pSeq, false);
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
        }
        else
            m_passengerTimer.Unset();
    }

    // a passenger of the player's remarks on the driving, every 16384 frames (staggered by ped)
    if ((CTimer::m_FrameCounter + pPed->RandomSeed) % 16384 == 0)
    {
        if (m_pTargetVehicle->pDriver && m_pTargetVehicle->pDriver != pPed &&
            m_pTargetVehicle->pDriver->IsPlayer() == true)
        {
            if (m_pTargetVehicle->m_vecMoveSpeed.Magnitude2D() > 0.7f)
                pPed->Say(CONTEXT_GLOBAL_CAR_FAST, 0, 1.0f, false, false, false);
            if (m_pTargetVehicle->m_vecMoveSpeed.Magnitude2D() < 0.1f)
                pPed->Say(CONTEXT_GLOBAL_CAR_SLOW, 0, 1.0f, false, false, false);
            pPed->Say(CONTEXT_GLOBAL_CAR_SINGALONG, 0, 1.0f, false, false, false);
        }
    }
    return false;
}

AnimationId aTestAnimList[12] = {
    ANIM_VEH_GETIN_FRONT_LHS,
    ANIM_VEH_GETIN_FRONT_RHS,
    ANIM_VEH_GETIN_REAR_LHS,
    ANIM_VEH_GETIN_REAR_RHS,
    ANIM_VEH_GETIN_WINDOW,
    ANIM_VEH_CLOSE_INSIDE_FRONT_LHS,
    ANIM_VEH_CLOSE_INSIDE_FRONT_RHS,
    ANIM_VEH_CLOSE_INSIDE_REAR_LHS,
    ANIM_VEH_CLOSE_INSIDE_REAR_RHS,
    ANIM_VEH_SHUFFLE_LHS,
    ANIM_VEH_SHUFFLE_RHS,
    ANIM_VEH_CLOSE_DOOR_ROLLING,
};

bool CTaskSimpleCarDrive::SetPedPosition(CPed *pPed)
{
    if (m_bFirstTime)
    {
        CTaskSimpleCarDrive *pDefault =
            (CTaskSimpleCarDrive *)pPed->GetPedIntelligence()->FindTaskDefaultByType(CTaskTypes::TASK_SIMPLE_CAR_DRIVE);
        if (pDefault && pDefault != this)
        {
            if (pDefault->m_pUtility)
            {
                m_pUtility = pDefault->m_pUtility;
                pDefault->m_pUtility = NULL;
            }
        }
        m_bFirstTime = false;
    }

    if (m_pUtility)
    {
        CAnimBlendAssociation *pAnim = NULL;
        for (int i = 0; i < 12; i++)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, aTestAnimList[i]);
            if (pAnim)
                break;
        }
        m_pUtility->ProcessPed(pPed, m_pTargetVehicle, pAnim);
        delete m_pUtility;
        m_pUtility = NULL;
    }
    else if (m_pTargetVehicle && pPed->m_pMyVehicle == m_pTargetVehicle && pPed->m_nPedFlags.bInVehicle)
    {
        pPed->SetPedPositionInCar();
    }
    return true;
}

void CTaskSimpleCarDrive::StartAnimDoorCloseRolling(const CPed *pPed)
{
    const int animGroup =
        CVehicleAnimGroupData::GetAnimGroup(pPed->m_pMyVehicle->pHandling->AnimGroup, ANIM_VEH_CLOSE_DOOR_ROLLING);
    m_pAnimCloseDoor =
        CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, (AssocGroupId)animGroup, ANIM_VEH_CLOSE_DOOR_ROLLING);
    m_pAnimCloseDoor->SetFinishCallback(FinishAnimCloseDoorRollingCB, this);
}

void CTaskSimpleCarDrive::FinishAnimCloseDoorRollingCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleCarDrive *pTask = (CTaskSimpleCarDrive *)pData;
    pTask->m_pAnimCloseDoor = NULL;
    pTask->m_bSetGettingInFlag = false;
    if (pTask->m_pTargetVehicle)
    {
        pTask->m_pTargetVehicle->ClearGettingOutFlags(1);
        if (pTask->m_pTargetVehicle->pDriver)
        {
            const int animGroup = CVehicleAnimGroupData::GetAnimGroup(pTask->m_pTargetVehicle->pHandling->AnimGroup,
                                                                      ANIM_VEH_CLOSE_DOOR_ROLLING);
            pTask->m_pTargetVehicle->ProcessOpenDoor(pTask->m_pTargetVehicle->pDriver, CAR_DOOR_LF, animGroup,
                                                     ANIM_VEH_CLOSE_DOOR_ROLLING, 1.0f);
        }
    }
}

void CTaskSimpleCarDrive::GetPedsBopInfo(CPed *pPed, int32 *startTime, int32 *bopPhase)
{
    CTaskSimpleCarDrive *pTaskDrive =
        (CTaskSimpleCarDrive *)pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_DRIVE);
    if (pTaskDrive)
    {
        *bopPhase = pTaskDrive->m_bopPhase;
        *startTime = pTaskDrive->m_bopStartTime;
    }
}

bool8 CTaskSimpleCarDrive::IsBopping()
{
    return m_bopStartTime != -1;
}

void CTaskSimpleCarDrive::StartBopping(CPed *pPed)
{
    int32 startTime = -1;
    int32 bopPhase;
    // keep time with whoever in the car is already bopping
    if (pPed->m_pMyVehicle->pDriver && pPed->m_pMyVehicle->pDriver != pPed)
        GetPedsBopInfo(pPed->m_pMyVehicle->pDriver, &startTime, &bopPhase);

    if (startTime == -1)
    {
        for (int32 i = 0; i < 3; i++)
        {
            if (pPed->m_pMyVehicle->pPassengers[i] && pPed->m_pMyVehicle->pPassengers[i] != pPed)
            {
                GetPedsBopInfo(pPed->m_pMyVehicle->pPassengers[i], &startTime, &bopPhase);
                if (startTime != -1)
                    break;
            }
        }
    }

    if (startTime != -1)
    {
        m_bopStartTime = startTime;
        m_bopPhase = bopPhase;
        UpdateBopping();
    }
    else
    {
        m_bopStartTime = CTimer::GetTimeInMilliseconds();
        // a beat's length in milliseconds, at 60 to 120 beats a minute
        m_bopPhase = (int32)((1.0f / (CGeneral::GetRandomNumberInRange(60, 120) / 60.0f)) * 1000.0f);
        m_currBop = 0.0f;
    }
}

void CTaskSimpleCarDrive::StopBopping()
{
    m_bopStartTime = -1;
}

// m_currBop: how far into the beat we are (0 to 1); m_currBopSide: odd or even beat
void CTaskSimpleCarDrive::UpdateBopping()
{
    int32 currTime = CTimer::GetTimeInMilliseconds() - m_bopStartTime;
    int32 timeDiff = m_bopPhase;
    int32 distIntoCycle = currTime % timeDiff;
    m_currBop = (float)distIntoCycle / (float)timeDiff;
    m_currBopSide = (currTime / timeDiff) % 2;
}

// Nods the head to the beat: starts at random, runs at least 5 seconds, and blends in and out
void CTaskSimpleCarDrive::ProcessHeadBopping(CPed *pPed, bool8 active, float distSqr)
{
    float targetHeadBop = 0.0f;

    if (active)
    {
        if (!m_isHeadBopActive)
        {
            if (m_headBopBlend == 0.0f && CGeneral::GetRandomNumberInRange(0, 1000) >= BOP_CHANCE_ROLL)
            {
                if (!IsBopping())
                {
                    StartBopping(pPed);
                    m_headBopStartTime = m_bopStartTime;
                }
                else
                    m_headBopStartTime = CTimer::GetTimeInMilliseconds();
                m_headBopType = CGeneral::GetRandomNumberInRange(1, 3);
                m_headBopDepth = CGeneral::GetRandomNumberInRange(3.0f, 8.0f);
                m_headBopBlend = 0.0f;
                m_currHeadBop = 0.0f;
            }
            else
                active = false;
        }
        else
        {
            targetHeadBop = CMaths::Sin(m_currBop * PI);
            if (CTimer::GetTimeInMilliseconds() - m_headBopStartTime > BOP_MIN_TIME_MS)
            {
                if (CGeneral::GetRandomNumberInRange(0, 1000) >= BOP_CHANCE_ROLL)
                    active = false;
            }
        }
    }

    m_isHeadBopActive = active;

    if (m_isHeadBopActive)
    {
        if (m_headBopBlend < 1.0f)
            m_headBopBlend += 0.05f;
        if (m_headBopBlend > 1.0f)
            m_headBopBlend = 1.0f;
        m_currHeadBop += (targetHeadBop - m_currHeadBop) * m_headBopBlend;
    }
    else
    {
        if (m_headBopBlend > 0.0f)
            m_headBopBlend -= 0.05f;
        if (m_headBopBlend < 0.0f)
            m_headBopBlend = 0.0f;
        m_currHeadBop += (targetHeadBop - m_currHeadBop) * (1.0f - m_headBopBlend);
    }

    if (distSqr < 64.0f && m_currHeadBop > 0.0f)
    {
        float angleHead = m_currHeadBop * m_headBopDepth;
        static const RwV3d xAxis = {1.0f, 0.0f, 0.0f};
        static const RwV3d zAxis = {0.0f, 0.0f, 1.0f};
        // frame 2: the head (the frame enum isn't in the DWARF)
        AnimBlendFrameData *pFrameData = pPed->m_aPedFrames[2];
        RpHAnimBlendInterpFrame *iFrame = pFrameData->pStdKeyFrame;
        if (m_headBopType > 0)
        {
            if (m_currBopSide == 0)
                RtQuatRotate(&iFrame->q, &xAxis, angleHead, rwCOMBINEPRECONCAT);
            else
                RtQuatRotate(&iFrame->q, &xAxis, -angleHead, rwCOMBINEPRECONCAT);
        }
        if (m_headBopType == 2)
            RtQuatRotate(&iFrame->q, &zAxis, angleHead, rwCOMBINEPRECONCAT);
        else
            RtQuatRotate(&iFrame->q, &zAxis, -angleHead, rwCOMBINEPRECONCAT);
        pPed->m_nPedFlags.bUpdateMatricesRequired = true;
    }
}

// Taps an arm out of the window to the beat, for a ped that isn't the player; rain closes the windows
void CTaskSimpleCarDrive::ProcessArmBopping(CPed *pPed, bool8 active, float distSqr)
{
    if (pPed->IsPlayer())
        return;

    if (CWeather::Rain > 0.0f)
    {
        pPed->m_pMyVehicle->ClearWindowOpenFlag(CAR_DOOR_LF);
        pPed->m_pMyVehicle->ClearWindowOpenFlag(CAR_DOOR_RF);
        pPed->m_pMyVehicle->ClearWindowOpenFlag(CAR_DOOR_LR);
        pPed->m_pMyVehicle->ClearWindowOpenFlag(CAR_DOOR_RR);
        active = false;
    }
    else
    {
        if (pPed->m_pMyVehicle->pDriver == pPed)
            pPed->m_pMyVehicle->SetWindowOpenFlag(CAR_DOOR_LF);
        else if (pPed->m_pMyVehicle->pPassengers[0] == pPed)
            pPed->m_pMyVehicle->SetWindowOpenFlag(CAR_DOOR_RF);
        else if (pPed->m_pMyVehicle->pPassengers[1] == pPed)
            pPed->m_pMyVehicle->SetWindowOpenFlag(CAR_DOOR_LR);
        else if (pPed->m_pMyVehicle->pPassengers[2] == pPed)
            pPed->m_pMyVehicle->SetWindowOpenFlag(CAR_DOOR_RR);
    }

    AnimationId tapAnimId = ANIM_DRIVE_RELAXED_TAP_L;
    if (pPed->m_pMyVehicle->pPassengers[0] == pPed || pPed->m_pMyVehicle->pPassengers[2] == pPed)
        tapAnimId = ANIM_DRIVE_RELAXED_TAP_R;

    CAnimBlendAssociation *pArmAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, tapAnimId);

    if (active)
    {
        if (!m_isArmBopActive)
        {
            if (CGeneral::GetRandomNumberInRange(0, 1000) >= BOP_CHANCE_ROLL)
            {
                bool8 canDoArmBop = true;
                if (m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
                {
                    const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *pPed);
                    if (((CAutomobile *)m_pTargetVehicle)->Damage.GetDoorStatus(iTargetDoor) != DT_DOOR_INTACT)
                        canDoArmBop = false;
                    else if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, iTargetDoor))
                        canDoArmBop = false;
                    else
                        canDoArmBop = m_pTargetVehicle->CanPedLeanOut(pPed);

                    CVector armPos = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(m_pTargetVehicle->GetModelIndex()))
                                         ->GetPosnOnVehicle(VEHICLE_PEDARM_POSN);
                    if (armPos.x == 0.0f && armPos.y == 0.0f && armPos.z == 0.0f)
                        canDoArmBop = false;
                    else
                    {
                        CVector seatPos =
                            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(m_pTargetVehicle->GetModelIndex()))
                                ->GetPosnOnVehicle(VEHICLE_FRONTSEAT_POSN);
                        float zDiff = armPos.z - seatPos.z;
                        if (m_pTargetVehicle->m_nVehicleFlags.bLowVehicle)
                            canDoArmBop = false;
                        else if (CVehicleAnimGroupData::UseTruckDriveAnims(m_pTargetVehicle->pHandling->AnimGroup))
                        {
                            if (zDiff < 0.4f || zDiff > 0.44f)
                                canDoArmBop = false;
                        }
                        else
                        {
                            if (zDiff < 0.39f || zDiff > 0.46f)
                                canDoArmBop = false;
                        }
                    }
                }

                if (canDoArmBop)
                {
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, tapAnimId, 4.0f);
                    if (!IsBopping())
                    {
                        StartBopping(pPed);
                        m_armBopStartTime = m_bopStartTime;
                    }
                    else
                        m_armBopStartTime = CTimer::GetTimeInMilliseconds();
                    m_isArmBopActive = true;
                }
            }
        }
        else if (pArmAnim)
        {
            if (distSqr < 64.0f)
            {
                float angleWrist = 0.0f;
                if (m_currBop >= 0.75f)
                    angleWrist = (m_currBop - 0.75f) * 45.0f;
                static const RwV3d xAxis = {1.0f, 0.0f, 0.0f};
                static const RwV3d zAxis = {0.0f, 0.0f, 1.0f};
                // frames 5 and 6: the hands (the frame enum isn't in the DWARF)
                AnimBlendFrameData *pFrameData =
                    pPed->m_aPedFrames[tapAnimId == ANIM_DRIVE_RELAXED_TAP_L ? PED_HANDL : PED_HANDR];
                RpHAnimBlendInterpFrame *iFrame = pFrameData->pStdKeyFrame;
                RtQuatRotate(&iFrame->q, &zAxis, -angleWrist, rwCOMBINEPRECONCAT);
                pPed->m_nPedFlags.bUpdateMatricesRequired = true;
            }
            if (CTimer::GetTimeInMilliseconds() - m_armBopStartTime > BOP_MIN_TIME_MS)
            {
                // arm64 compares `< 996` and branches on its negation (`cmp #0x3e4; b.ge`); `>= 996` becomes `> 995`
                if (!(CGeneral::GetRandomNumberInRange(0, 1000) < BOP_CHANCE_ROLL))
                    active = false;
            }
        }
        else
            m_isArmBopActive = false;
    }

    if (!active)
    {
        if (pArmAnim)
            pArmAnim->SetBlendDelta(-4.0f);
        m_isArmBopActive = false;
    }
}

void CTaskSimpleCarDrive::ProcessBopping(CPed *pPed, bool8 active)
{
    if (pPed->m_pMyVehicle->pDriver == FindPlayerPed(0) || pPed->GetPedType() == PEDTYPE_COP ||
        pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT_AND_STAND_UP))
        return;

    if (pPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_CAR ||
        pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        return;

    if (pPed->GetCharCreatedBy() == MISSION_CHAR)
        return;

    if (IsBopping())
        UpdateBopping();

    {
        CVector camToPed = pPed->GetPosition() - TheCamera.GetPosition();
        float distSqr = camToPed.MagnitudeSqr();
        ProcessHeadBopping(pPed, active, distSqr);
        ProcessArmBopping(pPed, active, distSqr);
    }

    if (IsBopping())
    {
        if (!m_isHeadBopActive && !m_isArmBopActive)
            StopBopping();
    }
}

CTaskComplexCarDrive::CTaskComplexCarDrive(CVehicle *pVehicle, const float fCruiseSpeed, const int iDesiredCarModel,
                                           const int iDrivingStyle)
    : CTaskComplex(),
      m_pVehicle(pVehicle),
      m_fCruiseSpeed(fCruiseSpeed),
      m_iDesiredCarModel(iDesiredCarModel),
      m_iDrivingStyle(iDrivingStyle),
      m_bAsDriver(true),
      m_bIsCarSetUp(false)
{
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTaskComplexCarDrive::CTaskComplexCarDrive(CVehicle *pVehicle)
    : CTaskComplex(),
      m_pVehicle(pVehicle),
      m_fCruiseSpeed(0.0f),
      m_iDesiredCarModel(-1),
      m_iDrivingStyle(0),
      m_bAsDriver(true),
      m_bIsCarSetUp(false)
{
    if (m_pVehicle)
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
}

CTaskComplexCarDrive::~CTaskComplexCarDrive()
{
    if (m_pVehicle)
    {
        if (m_bIsCarSetUp)
        {
            m_pVehicle->AutoPilot.DrivingMode = m_origDrivingMode;
            m_pVehicle->AutoPilot.Mission = m_origMission;
            m_pVehicle->AutoPilot.CruiseSpeed = m_origCruiseSpeed;
        }
    }
    if (m_pVehicle)
        m_pVehicle->CleanUpOldReference((CEntity **)&m_pVehicle);
}

CTask *CTaskComplexCarDrive::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
        }
        else
            pNextSubTask = NULL;
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        pNextSubTask = CreateFirstSubTask(pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR:
        if (m_pVehicle)
        {
            if (m_bAsDriver)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER, pPed);
        }
        else if (m_bAsDriver)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER, pPed);
        else
            pNextSubTask = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER:
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            TIDYREF(m_pVehicle, (CEntity **)&m_pVehicle);
            m_pVehicle = pPed->m_pMyVehicle;
            REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
        }
        else if (m_iDesiredCarModel >= 0)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CREATE_CAR_AND_GET_IN, pPed);
        else
            pNextSubTask = CreateSubTaskCannotGetInCar(pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_CREATE_CAR_AND_GET_IN:
        if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        {
            m_pVehicle = pPed->m_pMyVehicle;
            REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
        }
        else
            pNextSubTask = CreateSubTaskCannotGetInCar(pPed);
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexCarDrive::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask = NULL;
    if (m_pVehicle)
    {
        if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle == m_pVehicle)
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
            else
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR, pPed);
        }
        else if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (m_bAsDriver)
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
            else
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER, pPed);
        }
        else
        {
            CUpsideDownCarCheck upsideDownCarChecker;
            if (upsideDownCarChecker.IsCarUpsideDown(m_pVehicle))
            {
                if (m_bAsDriver)
                    pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER, pPed);
            }
            else
                pFirstSubTask = CreateSubTask(m_bAsDriver ? CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER
                                                          : CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER,
                                              pPed);
        }
    }
    else if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
    {
        m_pVehicle = pPed->m_pMyVehicle;
        REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
    }
    else if (m_bAsDriver)
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER, pPed);
    return pFirstSubTask;
}

CTask *CTaskComplexCarDrive::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
            pReturnTask = Drive(pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_ANY_MEANS:
            if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
            {
                m_pVehicle = pPed->m_pMyVehicle;
                REGREF(m_pVehicle, (CEntity **)&m_pVehicle);
                pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
            }
            break;
        }
    }
    return pReturnTask;
}

CTask *CTaskComplexCarDrive::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
        SetUpCar();
        pSubTask = new CTaskSimpleCarDrive(m_pVehicle, NULL, false);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        pSubTask = new CTaskComplexEnterCarAsDriver(m_pVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER:
        pSubTask = new CTaskComplexEnterCarAsPassenger(m_pVehicle, 0, false);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_ANY_CAR_AS_DRIVER:
        pSubTask = new CTaskComplexEnterAnyCarAsDriver();
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR:
        pSubTask = new CTaskComplexLeaveAnyCar(0, true, false);
        break;
    case CTaskTypes::TASK_SIMPLE_CREATE_CAR_AND_GET_IN:
        pSubTask = new CTaskSimpleCreateCarAndGetIn(pPed->GetPosition(), m_iDesiredCarModel);
        break;
    case CTaskTypes::TASK_COMPLEX_WANDER:
        pSubTask = CTaskComplexWander::GetWanderTaskByPedType(*pPed);
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexCarDrive::CreateSubTaskCannotGetInCar(CPed *pPed) const
{
    return NULL;
}

CTask *CTaskComplexCarDrive::Drive(CPed *pPed)
{
    return m_pSubTask;
}

void CTaskComplexCarDrive::SetUpCar() const
{
    m_origDrivingMode = m_pVehicle->AutoPilot.DrivingMode;
    m_origMission = m_pVehicle->AutoPilot.Mission;
    m_origCruiseSpeed = m_pVehicle->AutoPilot.CruiseSpeed;
    m_bIsCarSetUp = true;
}

CTaskComplexCarDriveWander::CTaskComplexCarDriveWander(CVehicle *pVehicle, const int iDrivingStyle,
                                                       const float fCruiseSpeed)
    : CTaskComplexCarDrive(pVehicle, fCruiseSpeed, -1, iDrivingStyle)
{
}

CTaskComplexCarDriveWander::~CTaskComplexCarDriveWander()
{
}

void CTaskComplexCarDriveWander::SetUpCar() const
{
    CTaskComplexCarDrive::SetUpCar();
    if (!CCarCtrl::bCarIsBeingCreated)
    {
        CCarCtrl::JoinCarWithRoadSystem(m_pVehicle);
        m_pVehicle->SetStatus(STATUS_PHYSICS);
        m_pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
        m_pVehicle->AutoPilot.CruiseSpeed = m_fCruiseSpeed;
        m_pVehicle->AutoPilot.ActualSpeed = m_pVehicle->AutoPilot.CruiseSpeed;
        m_pVehicle->AutoPilot.DrivingMode = m_iDrivingStyle;
    }
    m_pVehicle->SetEngineOn(true);
    m_pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
}

CTask *CTaskComplexCarDriveWander::CreateSubTaskCannotGetInCar(CPed *pPed) const
{
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_WANDER, pPed);
}

CTaskComplexCarDriveMission::CTaskComplexCarDriveMission(CVehicle *pVehicle, CEntity *pTargetEntity, const int iMission,
                                                         const int iDrivingStyle, const float fCruiseSpeed)
    : CTaskComplexCarDrive(pVehicle, fCruiseSpeed, -1, iDrivingStyle),
      m_pTargetEntity(pTargetEntity),
      m_iMission(iMission)
{
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
}

CTaskComplexCarDriveMission::~CTaskComplexCarDriveMission()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

void CTaskComplexCarDriveMission::SetUpCar() const
{
    CTaskComplexCarDrive::SetUpCar();
    CCarCtrl::JoinCarWithRoadSystem(m_pVehicle);
    m_pVehicle->SetStatus(STATUS_PHYSICS);
    m_pVehicle->AutoPilot.Mission = m_iMission;
    m_pVehicle->AutoPilot.CruiseSpeed = m_fCruiseSpeed;
    m_pVehicle->AutoPilot.ActualSpeed = m_pVehicle->AutoPilot.CruiseSpeed;
    m_pVehicle->AutoPilot.DrivingMode = m_iDrivingStyle;
    m_pVehicle->AutoPilot.pTargetEntity = m_pTargetEntity;
    m_pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pVehicle->AutoPilot.pTargetEntity);
    m_pVehicle->SetEngineOn(true);
}

const float CTaskComplexDriveToPoint::ms_fSlowDownDistance = 3.0f;
const float CTaskComplexDriveToPoint::ms_fBlockedTargetDistance = 6.0f;

CTaskComplexDriveToPoint::CTaskComplexDriveToPoint(CVehicle *pVehicle, const CVector &vTarget, const float fCruiseSpeed,
                                                   const int iMode, const int iDesiredCarModel,
                                                   const float fTargetRadius, const int iDrivingStyle)
    : CTaskComplexCarDrive(pVehicle, fCruiseSpeed, iDesiredCarModel, iDrivingStyle),
      m_vTarget(vTarget),
      m_iMode(iMode),
      m_fTargetRadius(fTargetRadius),
      m_bAchievedTarget(false)
{
}

CTaskComplexDriveToPoint::~CTaskComplexDriveToPoint()
{
}

CTask *CTaskComplexDriveToPoint::CreateSubTaskCannotGetInCar(CPed *pPed) const
{
    return new CTaskComplexGoToPointAnyMeans(PEDMOVE_RUN, m_vTarget, CTaskComplexGoToPointAnyMeans::ms_fTargetRadius,
                                             m_iDesiredCarModel);
}

void CTaskComplexDriveToPoint::SetUpCar() const
{
    CTaskComplexCarDrive::SetUpCar();
    const bool bSetCruiseSpeed = m_fCruiseSpeed > 0.0f;
    if (bSetCruiseSpeed)
        m_pVehicle->AutoPilot.CruiseSpeed = m_fCruiseSpeed;
    m_pVehicle->AutoPilot.DrivingMode = m_iDrivingStyle;
    m_pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
}

CTask *CTaskComplexDriveToPoint::Drive(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;

    CVector vDiff;
    vDiff.FromSubtract(m_vTarget, m_pVehicle->GetPosition());
    const float fDistance = vDiff.Magnitude();
    if (fDistance < m_fTargetRadius)
    {
        m_pVehicle->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
        m_bAchievedTarget = true;
        return NULL;
    }
    if (fDistance < ms_fSlowDownDistance && m_pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_NONE)
    {
        m_bAchievedTarget = true;
        return NULL;
    }
    if (m_pVehicle->AutoPilot.CruiseSpeed == 0)
        m_pVehicle->AutoPilot.CruiseSpeed = m_fCruiseSpeed;
    if (IsTargetBlocked(pPed))
    {
        m_bAchievedTarget = true;
        return NULL;
    }
    switch (m_iMode)
    {
    case MODE_NORMAL:
        CCarAI::GetCarToGoToCoors(m_pVehicle, &m_vTarget, m_iDrivingStyle, false);
        break;
    case MODE_ACCURATE:
        CCarAI::GetCarToGoToCoorsAccurate(m_pVehicle, &m_vTarget, m_iDrivingStyle, false);
        break;
    case MODE_STRAIGHTLINE:
        CCarAI::GetCarToGoToCoorsStraightLine(m_pVehicle, &m_vTarget, m_iDrivingStyle, false);
        break;
    case MODE_RACING:
        CCarAI::GetCarToGoToCoorsRacing(m_pVehicle, &m_vTarget, m_iDrivingStyle, false);
        break;
    }
    return pReturnTask;
}

bool CTaskComplexDriveToPoint::IsTargetBlocked(CPed *pPed) const
{
    CVector vDiff;
    vDiff.FromSubtract(pPed->GetPosition(), m_vTarget);
    const float f2 = vDiff.MagnitudeSqr();
    if (f2 > ms_fBlockedTargetDistance * ms_fBlockedTargetDistance)
        return false;
    CPedIntelligence *pIntelligence = pPed->GetPedIntelligence();
    if (IsTargetBlocked(pPed, pIntelligence->GetNearbyPeds(), CEntityScanner::MAX_NUM_ENTITIES))
        return true;
    return IsTargetBlocked(pPed, pIntelligence->GetNearbyVehicles(), CEntityScanner::MAX_NUM_ENTITIES);
}

// Whether something stands on the target closely enough to keep the ped's vehicle from reaching it
bool CTaskComplexDriveToPoint::IsTargetBlocked(CPed *pPed, CEntity **ppEntities, const int N) const
{
    if (pPed->m_pMyVehicle == NULL)
        return false;

    const float fVehicleRadius = CModelInfo::GetColModel(pPed->m_pMyVehicle->GetModelIndex()).GetBoundRadius();
    const CVector &vVehPos = pPed->m_pMyVehicle->GetPosition();
    CVector vDiffToTarget;
    vDiffToTarget.FromSubtract(vVehPos, m_vTarget);
    const float f2ToTarget = vDiffToTarget.MagnitudeSqr();
    int i;
    for (i = 0; i < N; i++)
    {
        CEntity *pEntity = ppEntities[i];
        if (pEntity && pEntity != pPed->m_pMyVehicle)
        {
            CVector vDiff;
            vDiff.FromSubtract(pEntity->GetPosition(), m_vTarget);
            float f2 = vDiff.MagnitudeSqr();
            const float fRadius = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundRadius();
            if (f2 < fRadius * fRadius)
            {
                const float fRadiusSum = fVehicleRadius + fRadius;
                if (fRadiusSum * fRadiusSum * 1.5 > f2ToTarget)
                    return true;
            }
        }
    }
    return false;
}

CTaskComplexDrivePointRoute::CTaskComplexDrivePointRoute(CVehicle *pVehicle, const CPointRoute &route,
                                                         const float fCruiseSpeed, const int iMode,
                                                         const int iDesiredCarModel, const float fTargetRadius,
                                                         const int iDrivingStyle)
    : CTaskComplex(),
      m_pVehicle(pVehicle),
      m_pRoute(new CPointRoute(route)),
      m_fCruiseSpeed(fCruiseSpeed),
      m_iMode(iMode),
      m_iDesiredCarModel(iDesiredCarModel),
      m_fTargetRadius(fTargetRadius),
      m_iDrivingStyle(iDrivingStyle),
      m_iProgress(0)
{
}

CTaskComplexDrivePointRoute::~CTaskComplexDrivePointRoute()
{
    delete m_pRoute;
}

CTask *CTaskComplexDrivePointRoute::CreateNextSubTask(CPed *pPed)
{
    m_iProgress++;
    CTask *pNextSubTask = NULL;
    if (m_iProgress == m_pRoute->GetSize())
    {
        pNextSubTask = NULL;
    }
    else
    {
        pNextSubTask = new CTaskComplexDriveToPoint(m_pVehicle, m_pRoute->Get(m_iProgress), m_fCruiseSpeed, m_iMode,
                                                    m_iDesiredCarModel, m_fTargetRadius, m_iDrivingStyle);
    }
    return pNextSubTask;
}

CTask *CTaskComplexDrivePointRoute::CreateFirstSubTask(CPed *pPed)
{
    return new CTaskComplexDriveToPoint(m_pVehicle, m_pRoute->Get(m_iProgress), m_fCruiseSpeed, m_iMode,
                                        m_iDesiredCarModel, m_fTargetRadius, m_iDrivingStyle);
}

CTask *CTaskComplexDrivePointRoute::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexEnterAnyCarAsDriver::CTaskComplexEnterAnyCarAsDriver()
    : CTaskComplex()
{
}

CTaskComplexEnterAnyCarAsDriver::~CTaskComplexEnterAnyCarAsDriver()
{
}

CTask *CTaskComplexEnterAnyCarAsDriver::CreateNextSubTask(CPed *pPed)
{
    return NULL;
}

CTask *CTaskComplexEnterAnyCarAsDriver::CreateFirstSubTask(CPed *pPed)
{
    CVehicle *pNearestVehicle = pPed->GetPedIntelligence()->GetClosestVehicleInRange();
    if (pNearestVehicle && CCarEnterExit::IsVehicleStealable(*pNearestVehicle, *pPed) == true)
        return new CTaskComplexEnterCarAsDriver(pNearestVehicle);
    else
    {
        pNearestVehicle = NULL;
        CEntity **ppVehicles = pPed->GetPedIntelligence()->GetNearbyVehicles();
        float fDist2 = FLT_MAX;
        int i;
        const int N = CEntityScanner::MAX_NUM_ENTITIES;
        for (i = 0; i < N; i++)
        {
            CEntity *p = ppVehicles[i];
            if (p)
            {
                CVehicle *pVehicle = (CVehicle *)p;
                CVector vDiff;
                vDiff.FromSubtract(pPed->GetPosition(), pVehicle->GetPosition());
                const float f2 = vDiff.MagnitudeSqr();
                if (f2 < fDist2 && CCarEnterExit::IsVehicleStealable(*pVehicle, *pPed))
                {
                    fDist2 = f2;
                    pNearestVehicle = pVehicle;
                }
            }
        }
        if (pNearestVehicle)
            return new CTaskComplexEnterCarAsDriver(pNearestVehicle);
        return new CTaskSimpleNone();
    }
}

CTask *CTaskComplexEnterAnyCarAsDriver::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexShuffleSeats::CTaskComplexShuffleSeats(CVehicle *pTargetVehicle)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_pTaskUtilityLineUpPedWithCar(NULL),
      m_bIsAborting(false)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexShuffleSeats::~CTaskComplexShuffleSeats()
{
    TIDYREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
    delete m_pTaskUtilityLineUpPedWithCar;
}

bool CTaskComplexShuffleSeats::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

CTask *CTaskComplexShuffleSeats::CreateSubTask(const int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
        pSubTask = new CTaskSimpleCarShuffle(m_pTargetVehicle, m_iStartDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
        if (m_pTargetVehicle->pDriver == pPed)
            m_pTargetVehicle->RemoveDriver(true);
        else
            m_pTargetVehicle->RemovePassenger(pPed);
        pSubTask =
            new CTaskSimpleCarSetPedInAsPassenger(m_pTargetVehicle, m_iDestinationDoor, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
        m_pTargetVehicle->RemovePassenger(pPed);
        pSubTask = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, m_pTaskUtilityLineUpPedWithCar);
        break;
    case CTaskTypes::TASK_FINISHED:
        if (pPed && !pPed->m_nPedFlags.bInVehicle)
            pPed->SetUsesCollision(true);
        pSubTask = NULL;
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
    {
        const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pPed->m_pMyVehicle, *pPed);
        pSubTask = new CTaskSimpleCarSetPedOut(pPed->m_pMyVehicle, iTargetDoor, true);
        break;
    }
    }
    return pSubTask;
}

CTask *CTaskComplexShuffleSeats::CreateNextSubTask(CPed *pPed)
{
    CTask *pNextSubTask = NULL;
    // Each case has its own body (identical ones merged only after switch lowering): with shared labels there
    // are too few case clusters for the jump tables (tbb) both switches have in the original. The line table
    // agrees: the first switch spans lines 8506-8530, room for five separate case bodies, not three.
    if (m_bIsAborting)
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_NONE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        }
    }
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
            switch (m_iStartDoor)
            {
            case CAR_DOOR_RF:
                m_iDestinationDoor = CAR_DOOR_LF;
                break;
            case CAR_DOOR_RR:
                m_iDestinationDoor = CAR_DOOR_LR;
                break;
            case CAR_DOOR_LF:
                m_iDestinationDoor = CAR_DOOR_RF;
                break;
            case CAR_DOOR_LR:
                m_iDestinationDoor = CAR_DOOR_RR;
                break;
            }
            if (m_iDestinationDoor == CAR_DOOR_LF)
            {
                if (m_pTargetVehicle->pDriver)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
            }
            else
            {
                const int index =
                    CCarEnterExit::ComputePassengerIndexFromCarDoor(*m_pTargetVehicle, m_iDestinationDoor);
                pNextSubTask = CreateSubTask(m_pTargetVehicle->pPassengers[index] == NULL
                                                 ? CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER
                                                 : CTaskTypes::TASK_FINISHED,
                                             pPed);
            }
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_NONE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        }
    }
    return pNextSubTask;
}

CTask *CTaskComplexShuffleSeats::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetVehicle && CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) == true &&
        CCarEnterExit::IsPedHealthy(*pPed) == true)
    {
        CreateTaskUtilityLineUpPedWithCar(pPed);
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE, pPed);
    }
    return NULL;
}

CTask *CTaskComplexShuffleSeats::ControlSubTask(CPed *pPed)
{
    CTask *pReturnSubTask = m_pSubTask;
    // the type is read and not used (no local in the DWARF)
    m_pSubTask->GetTaskType();
    if (!m_pTargetVehicle || CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) != true ||
        !CCarEnterExit::IsPedHealthy(*pPed))
    {
        m_bIsAborting = true;
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    }
    return pReturnSubTask;
}

void CTaskComplexShuffleSeats::CreateTaskUtilityLineUpPedWithCar(CPed *pPed)
{
    CVector vInitialBlendVector;
    if (m_pTargetVehicle->pDriver == pPed)
        m_iStartDoor = CAR_DOOR_LF;
    else if (m_pTargetVehicle->pPassengers[0] == pPed)
        m_iStartDoor = CAR_DOOR_RF;
    else if (m_pTargetVehicle->pPassengers[1] == pPed)
        m_iStartDoor = CAR_DOOR_LR;
    else
        m_iStartDoor = CAR_DOOR_RR;
    vInitialBlendVector.FromSubtract(CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iStartDoor),
                                     pPed->GetPosition());
    const int iBlendTime = 600;
    m_pTaskUtilityLineUpPedWithCar = new CTaskUtilityLineUpPedWithCar(vInitialBlendVector, iBlendTime, 0, m_iStartDoor);
}

CTaskSimpleCarSetTempAction::CTaskSimpleCarSetTempAction(CVehicle *pTargetVehicle, const int iAction, const int iTime)
    : CTaskSimpleCarDrive(pTargetVehicle, NULL, false),
      m_iAction(iAction),
      m_iTime(iTime)
{
}

CTaskSimpleCarSetTempAction::~CTaskSimpleCarSetTempAction()
{
}

bool CTaskSimpleCarSetTempAction::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    const bool b = CTaskSimpleCarDrive::MakeAbortable(pPed, iPriority, pEvent);
    if (b == true && m_pTargetVehicle)
    {
        m_pTargetVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
        m_pTargetVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds();
    }
    return b;
}

bool CTaskSimpleCarSetTempAction::ProcessPed(CPed *pPed)
{
    if (!m_pTargetVehicle)
    {
        m_pTargetVehicle = pPed->m_pMyVehicle;
        if (m_pTargetVehicle)
            REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
    }
    const bool b = CTaskSimpleCarDrive::ProcessPed(pPed);
    if (b == true)
    {
        if (m_pTargetVehicle)
        {
            m_pTargetVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
            m_pTargetVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds();
            return true;
        }
    }
    else if (m_pTargetVehicle)
    {
        if (m_iAction)
        {
            m_pTargetVehicle->AutoPilot.TempAction = m_iAction;
            m_pTargetVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + m_iTime;
            m_iAction = CAutoPilot::TEMPACT_NONE;
            return false;
        }
        else if (m_pTargetVehicle->AutoPilot.TempAction == CAutoPilot::TEMPACT_NONE)
            return true;
    }
    return false;
}
