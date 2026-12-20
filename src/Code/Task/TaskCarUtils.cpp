#include "TaskCarUtils.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Event/Events.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Control/script.h"
#include "../Core/World.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/pedplacement.h"
#include "../Maths/matrix.h"
#include "../../RWMBR/SDK/include/mbr/rtquat.h"
#include "../../RWMBR/SDK/tool/slerp/rtslerp.h"
#include "../Animation/AnimBlendHierarchy.h"
#include "../Animation/AnimBlendSequence.h"
#include "../Renderer/Streaming.h"
#include "TaskCar.h"
#include "TaskCarAccessories.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/VehicleAnimGroupData.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/handlingMgr.h"
#include "../Core/ModelIds.h"

// name ours, not the original's (unconfirmed): an angry enough ped running at a car can go in by the windscreen
#define WINDSCREEN_ENTRY_MIN_TEMPER 65

const float CCarEnterExit::ms_fSmallTurnAmount = 0.01f;
const float CCarEnterExit::ms_fMinSpeedPlayerCanStepOutCar = 0.24f;
const float CCarEnterExit::ms_fMinSpeedPlayerCanJumpOutCar = 0.4f;
const float CCarEnterExit::ms_fMaxSpeed_CanDragPedOut = 0.1f;
const float CCarEnterExit::ms_fMaxSpeed_PlayerCanDragPedOut = 0.2f;
float CCarEnterExit::ms_fPlayerMinQuitTime = 500.0f;
CVector CCarEnterExit::ms_vecPedGetUpAnimOffset;
CVector CCarEnterExit::ms_vecPedQuickDraggedOutCarAnimOffset;
bool CCarEnterExit::ms_bPedOffsetsCalculated;
CVector CCarEnterExit::ms_vecPedBedLAnimOffset;
CVector CCarEnterExit::ms_vecPedBedRAnimOffset;
CVector CCarEnterExit::ms_vecPedDeskAnimOffset;
CVector CCarEnterExit::ms_vecPedChairAnimOffset;

bool CCarEnterExit::GetNearestCarPassengerDoor(const CPed &ped, const CVehicle &vehicle, CVector &vDoorPos, int &iDoor,
                                               const bool bRequireSeatNotBeingUsed, const bool bRequireDoorNotBeingUsed,
                                               const bool bRequireDoorNotBlocked)
{
    CVector vDoorPositionFrontRight;
    CVector vDoorPositionBackLeft;
    CVector vDoorPositionBackRight;

    CVector2D v2DToFrontRight(999.0f, 999.0f);
    CVector2D v2DToBackLeft(999.0f, 999.0f);
    CVector2D v2DToBackRight(999.0f, 999.0f);

    CVector2D v2DToNearestDoor;

    bool bFreeDoor = false;

    // As in IsCarSlowJackRequired: the group starts at 74:23 and ` + ANIM_VEH_STD ` fills the columns up to the `||` at 74:67.
    if (ANIM_VEH_COACH == vehicle.pHandling->AnimGroup + ANIM_VEH_STD ||
        ANIM_VEH_BUS == vehicle.pHandling->AnimGroup + ANIM_VEH_STD)
    {
        if ((!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF)) &&
            (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, NULL)))
        {
            vDoorPos = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RF);
            iDoor = CAR_DOOR_RF;
            return true;
        }
        return false;
    }

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || (vehicle.pHandling->mFlags & MF_TANDEM_SEATING))
    {
        if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[0]) &&
            (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & 2)) &&
            (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LR, NULL)))
        {
            vDoorPositionBackLeft = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_LR);
            v2DToBackLeft.x = vDoorPositionBackLeft.x - ped.GetPosition().x;
            v2DToBackLeft.y = vDoorPositionBackLeft.y - ped.GetPosition().y;
            bFreeDoor = true;
        }

        // The else branches (re-storing the 999.0 default) and the inverted innermost test: kept as the final form
        // (maintainer's decision, #1285), though the line table has this door written like the others. This
        // form matches arm64 too and the `&&` chain doesn't (an IR difference): the original's IR has one forwarding
        // block per failing test (each with its own bFreeDoor test), and the innermost test's fail block comes before
        // the body in block order (with the test written the natural way round, only `cmp r0, #1; bne` differs).
        // The other doors are `&&` chains of three bracketed groups, one per line: the line table puts each group's
        // last branch past the group's text (95:68, 97:71), at the `&&` that ends the line (clang emits an `&&`'s
        // left side under the operator's location). This door's lines (109/111/113) have the same columns, but as a
        // chain it is 1092 bytes. The last group's branch is past its text too (113:88, as 99:88 and 80:88), so
        // something that leaves no code follows it on that line; what is unknown.
        // Trace (#1285): the first InstCombine (the module pipeline's, before inlining) narrows the join's i8 bFreeDoor
        // phi to i1 (SliceUpIllegalIntegerPHI, InstCombinePHI.cpp) and puts a `trunc`/`icmp ne i8 bFreeDoor.0, 0` at
        // the end of each block that brings bFreeDoor.0 in. Here those are three else blocks, kept alive through the
        // first two SimplifyCFGs by their stores to v2DToBackRight (memory until MagnitudeSqr is inlined and the second
        // SROA promotes it); the backend tail-merges them into the original's one fail block with one normalisation.
        // As a chain, the door's empty end block is removed by the first SimplifyCFG (before SROA), the failing tests
        // branch straight to the join and get one `icmp ne` each (1092 bytes). With one shared else block bFreeDoor.0
        // has a single use, so InstCombine narrows that phi to i1 as well and the normalisation is gone (1012). The
        // original therefore brought bFreeDoor.0 into the join through two or more separate, non-empty blocks.
        if (!bRequireSeatNotBeingUsed || !vehicle.pPassengers[0])
        {
            if (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RR))
            {
                if (bRequireDoorNotBlocked && !IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RR, NULL))
                {
                    v2DToBackRight.x = 999.0f;
                    v2DToBackRight.y = 999.0f;
                }
                else
                {
                    vDoorPositionBackRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RR);
                    v2DToBackRight.x = vDoorPositionBackRight.x - ped.GetPosition().x;
                    v2DToBackRight.y = vDoorPositionBackRight.y - ped.GetPosition().y;
                    bFreeDoor = true;
                }
            }
            else
            {
                v2DToBackRight.x = 999.0f;
                v2DToBackRight.y = 999.0f;
            }
        }
        else
        {
            v2DToBackRight.x = 999.0f;
            v2DToBackRight.y = 999.0f;
        }
    }
    else
    {
        if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[0]) &&
            (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF)) &&
            (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, NULL)))
        {
            vDoorPositionFrontRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RF);
            v2DToFrontRight.x = vDoorPositionFrontRight.x - ped.GetPosition().x;
            v2DToFrontRight.y = vDoorPositionFrontRight.y - ped.GetPosition().y;
            bFreeDoor = true;
        }
    }

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(vehicle.GetModelIndex());
    if (pModelInfo->GetNumberOfDoors() > 2)
    {
        if (!(vehicle.pHandling->mFlags & MF_FORCE_DOORS_CHECK) ||
            (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_LR]))
        {
            if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[1]) &&
                (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & 2)) &&
                (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LR, NULL)))
            {
                vDoorPositionBackLeft = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_LR);
                v2DToBackLeft.x = vDoorPositionBackLeft.x - ped.GetPosition().x;
                v2DToBackLeft.y = vDoorPositionBackLeft.y - ped.GetPosition().y;
                bFreeDoor = true;
            }
        }

        if (!(vehicle.pHandling->mFlags & MF_FORCE_DOORS_CHECK) ||
            (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_RR]))
        {
            if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[2]) &&
                (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RR)) &&
                (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RR, NULL)))
            {
                vDoorPositionBackRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RR);
                v2DToBackRight.x = vDoorPositionBackRight.x - ped.GetPosition().x;
                v2DToBackRight.y = vDoorPositionBackRight.y - ped.GetPosition().y;
                bFreeDoor = true;
            }
        }
    }

    vDoorPos = vDoorPositionFrontRight;
    iDoor = CAR_DOOR_RF;
    v2DToNearestDoor = v2DToFrontRight;

    if (v2DToBackLeft.MagnitudeSqr() < v2DToNearestDoor.MagnitudeSqr())
    {
        iDoor = CAR_DOOR_LR;
        v2DToNearestDoor = v2DToBackLeft;
        vDoorPos = vDoorPositionBackLeft;
    }

    if (v2DToBackRight.MagnitudeSqr() < v2DToNearestDoor.MagnitudeSqr())
    {
        iDoor = CAR_DOOR_RR;
        vDoorPos = vDoorPositionBackRight;
    }

    return bFreeDoor;
}

bool CCarEnterExit::IsRoomForPedToLeaveCar(const CVehicle &vehicle, const int iDoor, CVector *pvecCarJackOffset)
{
    CVector vecLocalSeatPosition, Seat, ExitPoint, ExtendedExitPoint, AnimExitPoint, vecAnimPos, Diff;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(vehicle.GetModelIndex());
    CColPoint TestColPoint;
    CEntity *TestEntity = NULL;
    TestColPoint.SetPosition(0.0f, 0.0f, 0.0f);
    float Length, ZCeiling, ZFloor;
    bool bReturnValue = true;

    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        if (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_LR)
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        else
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();

        if (iDoor == CAR_DOOR_LF || iDoor == CAR_DOOR_LR)
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_LF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
            break;
        case CAR_DOOR_RF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            break;
        case CAR_DOOR_LR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
            break;
        case CAR_DOOR_RR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            break;
        default:
            return false;
        }
    }

    Seat = vehicle.GetMatrix() * vecLocalSeatPosition;
    ExitPoint = GetPositionToOpenCarDoor(vehicle, iDoor);

    if (pvecCarJackOffset)
    {
        vecAnimPos = *pvecCarJackOffset;
        if (iDoor == CAR_DOOR_RF || iDoor == CAR_DOOR_RR)
            vecAnimPos.x = -vecAnimPos.x;
        AnimExitPoint = Multiply3x3(vehicle.GetMatrix(), vecAnimPos);
        ExitPoint += AnimExitPoint;
    }

    if (vehicle.GetMatrix().GetUp().z < 0.0f)
    {
        Seat.z += 0.5f;
        ExitPoint.z += 0.5f;
    }

    Diff = ExitPoint - Seat;
    Diff.z = 0.0f;

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ExitPoint.z += 0.2f;
        ExtendedExitPoint = ExitPoint;
        ExitPoint.z += 0.35f;
    }
    else
    {
        Length = Diff.Magnitude();
        ExtendedExitPoint = Seat + Diff * ((Length + 0.35f) / Length);
        ExtendedExitPoint.z = ExitPoint.z;
    }

    if (!CWorld::GetIsLineOfSightClear(Seat, ExtendedExitPoint, true, false, false, true, false, false, false))
        return false;

    bool bTestBuildings = vehicle.GetBaseVehicleType() != VEHICLE_TYPE_TRAIN;
    CEntity *pHitEntity = CWorld::TestSphereAgainstWorld(ExitPoint, 0.35f, (CEntity *)&vehicle, bTestBuildings, true,
                                                         false, true, false, false);
    if (pHitEntity && !(pHitEntity->GetModelIndex() == MODEL_TUGSTAIR && vehicle.GetModelIndex() == MODEL_AT400))
    {
        if (pHitEntity != vehicle.m_pAttachToEntity)
            return false;
    }

    if (CWorld::ProcessVerticalLine(ExitPoint, 1000.0f, TestColPoint, TestEntity, true, false, false, true, false,
                                    false, NULL))
    {
        ZCeiling = TestColPoint.GetPosition().z;
        if (ZCeiling > ExitPoint.z && ZCeiling < ExitPoint.z + 0.6f)
            return false;
    }
    else
        ZCeiling = TestColPoint.GetPosition().z;

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BOAT || vehicle.GetModelIndex() == MODEL_LEVIATHN ||
        vehicle.GetModelIndex() == MODEL_SEASPAR || vehicle.GetModelIndex() == MODEL_SKIMMER ||
        vehicle.GetModelIndex() == MODEL_VORTEX)
    {
        ZFloor = ZCeiling - 1.0f;
    }
    else
    {
        if (!CWorld::ProcessVerticalLine(ExitPoint, -1000.0f, TestColPoint, TestEntity, true, false, false, true, false,
                                         false, NULL))
            return false;
        ZFloor = TestColPoint.GetPosition().z;
    }

    if (ZCeiling == 0.0f || ZCeiling >= ZFloor)
        return bReturnValue;
    return false;
}

bool CCarEnterExit::GetNearestCarDoor(const CPed &ped, const CVehicle &vehicle, CVector &vDoorPos, int &iDoor)
{
    CVector *pvecJackingDriverDoor = vehicle.pDriver ? &ms_vecPedQuickDraggedOutCarAnimOffset : NULL;
    CVector *pvecJackingPassengerDoor = vehicle.pPassengers[0] ? &ms_vecPedQuickDraggedOutCarAnimOffset : NULL;

    const CVector vecDoorPositionLeft = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_LF);
    const CVector vecDoorPositionRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RF);

    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE && vehicle.GetVehicleType() != VEHICLE_TYPE_BMX) ||
        vehicle.GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
    {
        pvecJackingDriverDoor = NULL;
        pvecJackingPassengerDoor = NULL;

        if (ped.GetPedIntelligence()->GetTaskActive()->GetTaskType() !=
                CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER &&
            CMaths::Abs(vehicle.GetMatrix().GetRight().z) < 0.1f)
        {
            CVector vecTemp = ped.GetPosition() - vehicle.GetPosition();
            float f2PedHeading = CMaths::ATan2(-vecTemp.x, vecTemp.y);
            f2PedHeading -= vehicle.GetHeading();

            if (f2PedHeading > PI)
                f2PedHeading -= TWOPI;
            else if (f2PedHeading < -PI)
                f2PedHeading += TWOPI;

            if (CMaths::Abs(f2PedHeading) < PI / 6.0f)
            {
                if ((ped.IsPlayer() && ped.GetPlayerData()->m_moveBlendRatio > 1.5f && iDoor == 0) ||
                    (!ped.IsPlayer() && ped.GetPedType() != PEDTYPE_COP && ped.GetMoveState() == PEDMOVE_RUN &&
                     ped.m_pPedStats->m_nTemper > WINDSCREEN_ENTRY_MIN_TEMPER && iDoor == 0) ||
                    iDoor == CAR_WINDSCREEN)
                {
                    if (IsRoomForPedToLeaveCar(vehicle, CAR_WINDSCREEN, pvecJackingDriverDoor))
                    {
                        iDoor = CAR_WINDSCREEN;
                        vDoorPos = GetPositionToOpenCarDoor(vehicle, CAR_WINDSCREEN);
                        return true;
                    }
                }
            }
        }
    }
    else if (vehicle.m_nVehicleFlags.bIsBus || vehicle.m_nVehicleFlags.bLowVehicle)
    {
        pvecJackingDriverDoor = NULL;
        pvecJackingPassengerDoor = NULL;
    }

    CVector2D vec2DToLeft;
    vec2DToLeft.x = vecDoorPositionLeft.x - ped.GetPosition().x;
    vec2DToLeft.y = vecDoorPositionLeft.y - ped.GetPosition().y;

    CVector2D vec2DToRight;
    vec2DToRight.x = vecDoorPositionRight.x - ped.GetPosition().x;
    vec2DToRight.y = vecDoorPositionRight.y - ped.GetPosition().y;

    if (vehicle.m_pVehicleBeingTowed)
    {
        if (vec2DToLeft.MagnitudeSqr() < vec2DToRight.MagnitudeSqr())
        {
            if (IsPathToDoorBlockedByVehicleCollisionModel(ped, *vehicle.m_pVehicleBeingTowed, vecDoorPositionLeft))
            {
                vec2DToLeft.x = 999.9f;
                vec2DToLeft.y = 999.9f;
            }
        }
        else
        {
            if (IsPathToDoorBlockedByVehicleCollisionModel(ped, *vehicle.m_pVehicleBeingTowed, vecDoorPositionRight))
            {
                vec2DToRight.x = 999.9f;
                vec2DToRight.y = 999.9f;
            }
        }
    }

    if ((vehicle.pHandling->mFlags & MF_FORCE_DOORS_CHECK) && vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
        (!((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_LF] || !((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_RF]))
    {
        if (((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_LF] &&
            IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_LF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        if (((CAutomobile &)vehicle).m_aCarNodes[CAR_DOOR_RF] &&
            IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_RF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        return false;
    }

    if (iDoor && IsRoomForPedToLeaveCar(vehicle, iDoor, pvecJackingDriverDoor))
    {
        if (iDoor == CAR_DOOR_LF)
        {
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        if (iDoor == CAR_DOOR_RF)
        {
            vDoorPos = vecDoorPositionRight;
            return true;
        }
        return false;
    }

    if (vehicle.pDriver &&
        (CPedGroups::AreInSameGroup(vehicle.pDriver, &ped) || vehicle.pDriver->m_nPedFlags.bDontDragMeOutCar))
        return false;

    if (vehicle.m_nVehicleFlags.bIsBus || vec2DToLeft.MagnitudeSqr() < vec2DToRight.MagnitudeSqr())
    {
        if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_LF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, pvecJackingPassengerDoor))
        {
            iDoor = CAR_DOOR_RF;
            vDoorPos = vecDoorPositionRight;
            return true;
        }
        return false;
    }

    if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, pvecJackingPassengerDoor))
    {
        if (vehicle.pPassengers[0] &&
            !(vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
        {
            if (CPedGroups::AreInSameGroup(vehicle.pPassengers[0], &ped) ||
                vehicle.pPassengers[0]->m_nPedFlags.bDontDragMeOutCar ||
                vehicle.GetVehicleCreatedBy() == MISSION_VEHICLE)
            {
                if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
                {
                    iDoor = CAR_DOOR_LF;
                    vDoorPos = vecDoorPositionLeft;
                    return true;
                }
            }
        }

        if ((vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF) &&
            IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_LF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }

        iDoor = CAR_DOOR_RF;
        vDoorPos = vecDoorPositionRight;
        return true;
    }

    if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
    {
        iDoor = CAR_DOOR_LF;
        vDoorPos = vecDoorPositionLeft;
        return true;
    }
    return false;
}

// The door flags are CVehicle's m_nGettingInFlags/m_nGettingOutFlags bits, one per door: LF 1, LR 2, RF 4, RR 8. With
// bSettingFlags, a bike's or tandem-seated vehicle's seat takes both its sides' bits (front 5, rear 10).
int CCarEnterExit::ComputeDoorFlag(const CVehicle &vehicle, const int iDoor, const bool bSettingFlags)
{
    int iDoorFlag = 0;
    if (bSettingFlags && (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
            iDoorFlag = CAR_DOOR_FLAG_FRONT;
            break;
        case CAR_DOOR_RR:
            iDoorFlag = CAR_DOOR_FLAG_REAR;
            break;
        case CAR_DOOR_LF:
            iDoorFlag = CAR_DOOR_FLAG_FRONT;
            break;
        case CAR_DOOR_LR:
            iDoorFlag = CAR_DOOR_FLAG_REAR;
            break;
        case CAR_WINDSCREEN:
            iDoorFlag = CAR_DOOR_FLAG_FRONT;
            break;
        }
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
            iDoorFlag = CAR_DOOR_FLAG_RF;
            break;
        case CAR_DOOR_RR:
            iDoorFlag = CAR_DOOR_FLAG_RR;
            break;
        case CAR_DOOR_LF:
            iDoorFlag = CAR_DOOR_FLAG_LF;
            break;
        case CAR_DOOR_LR:
            iDoorFlag = CAR_DOOR_FLAG_LR;
            break;
        case CAR_WINDSCREEN:
            iDoorFlag = CAR_DOOR_FLAG_LF;
            break;
        }
    }
    return iDoorFlag;
}

int CCarEnterExit::ComputeOppositeDoorFlag(const CVehicle &vehicle, const int iDoor, const bool bSettingFlags)
{
    int iDoorFlag = 0;
    if (bSettingFlags && (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
            iDoorFlag = CAR_DOOR_FLAG_FRONT;
            break;
        case CAR_DOOR_RR:
            iDoorFlag = CAR_DOOR_FLAG_REAR;
            break;
        case CAR_DOOR_LF:
            iDoorFlag = CAR_DOOR_FLAG_FRONT;
            break;
        case CAR_DOOR_LR:
            iDoorFlag = CAR_DOOR_FLAG_REAR;
            break;
        case CAR_WINDSCREEN:
            iDoorFlag = CAR_DOOR_FLAG_FRONT;
            break;
        }
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
            iDoorFlag = CAR_DOOR_FLAG_LF;
            break;
        case CAR_DOOR_RR:
            iDoorFlag = CAR_DOOR_FLAG_LR;
            break;
        case CAR_DOOR_LF:
            iDoorFlag = CAR_DOOR_FLAG_RF;
            break;
        case CAR_DOOR_LR:
            iDoorFlag = CAR_DOOR_FLAG_RR;
            break;
        case CAR_WINDSCREEN:
            iDoorFlag = CAR_DOOR_FLAG_RF;
            break;
        }
    }
    return iDoorFlag;
}

bool CCarEnterExit::IsDriverDoorFlag(const CVehicle &vehicle, const uint8 flag, const bool bSettingFlags)
{
    bool bIsDoor = false;
    if (bSettingFlags && (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        if (flag == CAR_DOOR_FLAG_FRONT)
            bIsDoor = true;
    }
    else
    {
        if (flag == CAR_DOOR_FLAG_LF)
            bIsDoor = true;
    }
    return bIsDoor;
}

// From the DWARF and the line table:
// - Both branches of the windscreen test end in their own `vecPositionToRunAnim = vehicle.GetMatrix() * ...;` (the
//   inlined GetMatrix is at line 859, right after the else's 858 sum, and the shared tail's operator* call and copy
//   have no row: locations merged from two lines). Written once after the if/else, the result pointer and pModelInfo
//   swapped r4/r5 and the sums' y and z swapped s2/s4.
// - bRearDoor is const 0 (never assigned) and line 883's test is AnimGroup == 101 and the rear-door test (the orr's
//   column, 75, is the rear test's `||`; the AnimGroup load at 39 would fit a `bRearDoor && ` prefix, unexplained).
// - iOffsetType's location list starts with `consts 2` right after the 898 select's `movs r2, #2`: the 2 is assigned
//   before the rear test, on the front test's false path. That dbg.value at the head of the block also keeps
//   SimplifyCFG's FoldBranchToCommonDest from CSE'ing the rear test's `or iDoor, 2` with the front test's (it stops
//   at the first instruction it can't remove), so the block costs 3 and the front test stays a branch, as in the
//   original. 898's `||` is at column 34, which fits `else if (` at the front test's depth (894's `||` is at 29),
//   not this nested `if`: the original's exact form is unknown.
// - Line 951 starts with the `||` (the monster truck compare's column is 3) and its operands are in the order
//   pHandling (15), mFlags (26), `&` (33), then the plane test: the flags test written first is what keeps mFlags & 8
//   a word load and `ands` (the original's `ittt ne`).
// - Lines 957 and 961 are `vecPositionOfCar = ...GetPosition();` (the `=` at column 20), then the `+=` takes
//   vecPositionOfCar (the inlined operator+='s v has no location): this made every instruction align. The windscreen
//   branch's negations are on lines 794-795, before the seat position (796); no code change.
CVector CCarEnterExit::GetPositionToOpenCarDoor(const CVehicle &vehicle, const int iDoor)
{
    CVector vecLocalSeatPosition;
    CVector vecAnimationOffset;
    CVector vecPositionToRunAnim;
    CVector vecPositionOfCar;
    float fWideVehicleXBlendOffset = 0.0f;
    bool bRearDoor = false;
    CVehicle *pVehicle = (CVehicle *)&vehicle;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(vehicle.GetModelIndex());

    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        if (iDoor == CAR_WINDSCREEN)
        {
            vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(
                vehicle.pHandling->AnimGroup, CVehicleAnimGroup::ANIM_OFFSET_GET_IN_WINDOW);
            vecAnimationOffset.x = -vecAnimationOffset.x;
            vecAnimationOffset.z = -vecAnimationOffset.z;
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecPositionToRunAnim = vecAnimationOffset + vecLocalSeatPosition;
            vecPositionToRunAnim = vehicle.GetMatrix() * vecPositionToRunAnim;
        }
        else
        {
            vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(
                vehicle.pHandling->AnimGroup, CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR);
            if (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_LR)
                vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            else
                vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();

            if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                if (iDoor == CAR_DOOR_RF || iDoor == CAR_DOOR_RR)
                    vecAnimationOffset.x = -vecAnimationOffset.x;
                ((CBike *)pVehicle)
                    ->GetCorrectedWorldDoorPosition(vecPositionToRunAnim, vecAnimationOffset, vecLocalSeatPosition);
                return vecPositionToRunAnim;
            }

            fWideVehicleXBlendOffset = vehicle.pHandling->fSeatOffsetDist;
            if (iDoor == CAR_DOOR_RF || iDoor == CAR_DOOR_RR)
            {
                vecAnimationOffset.x = -vecAnimationOffset.x;
                vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
            }
            else
                vecLocalSeatPosition.x -= fWideVehicleXBlendOffset;

            vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
            vecPositionToRunAnim = vehicle.GetMatrix() * vecPositionToRunAnim;
        }
    }
    else
    {
        if (vehicle.pHandling->AnimGroup == 101 && (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_LR))
            fWideVehicleXBlendOffset = 0.0f;
        else
            fWideVehicleXBlendOffset = vehicle.pHandling->fSeatOffsetDist;

        int iOffsetType;
        if (iDoor == CAR_DOOR_RF || iDoor == CAR_DOOR_LF)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
        else
        {
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_WINDOW;
            if (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_LR)
                iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_REAR_DOOR;
        }
        vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(vehicle.pHandling->AnimGroup, iOffsetType);

        switch (iDoor)
        {
        case CAR_DOOR_LF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
            break;
        case CAR_DOOR_RF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
            vecAnimationOffset.x = -vecAnimationOffset.x;
            break;
        case CAR_DOOR_LR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
            break;
        case CAR_DOOR_RR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
            vecAnimationOffset.x = -vecAnimationOffset.x;
            break;
        default:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecAnimationOffset = CVector(0.0f, 0.0f, 0.0f);
            break;
        }

        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;

        if (vehicle.GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK ||
            (vehicle.pHandling->mFlags & MF_IS_BIG && vehicle.GetVehicleType() != VEHICLE_TYPE_PLANE))
            vecPositionToRunAnim.z = 0.95f - vehicle.GetHeightAboveRoad();

        vecPositionToRunAnim = Multiply3x3(vehicle.GetMatrix(), vecPositionToRunAnim);
        vecPositionOfCar = vehicle.GetPosition();
        vecPositionToRunAnim += vecPositionOfCar;

        vecLocalSeatPosition = Multiply3x3(vehicle.GetMatrix(), vecLocalSeatPosition);
        vecPositionOfCar = vehicle.GetPosition();
        vecLocalSeatPosition += vecPositionOfCar;
    }

    return vecPositionToRunAnim;
}

bool CCarEnterExit::IsCarDoorInUse(const CVehicle &vehicle, const int iDoor, const int iDoorOpposite)
{
    bool b1 = false;
    if (iDoor)
    {
        int iDoorFlag1 = 0;
        switch (iDoor)
        {
        case CAR_DOOR_RF:
            iDoorFlag1 = CAR_DOOR_FLAG_RF;
            break;
        case CAR_DOOR_RR:
            iDoorFlag1 = CAR_DOOR_FLAG_RR;
            break;
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            iDoorFlag1 = CAR_DOOR_FLAG_LF;
            break;
        case CAR_DOOR_LR:
            iDoorFlag1 = CAR_DOOR_FLAG_LR;
            break;
        }
        b1 = (vehicle.m_nGettingInFlags & iDoorFlag1) || (vehicle.m_nGettingOutFlags & iDoorFlag1);
    }

    bool b2 = false;
    if (iDoorOpposite)
    {
        int iDoorFlag2 = 0;
        switch (iDoorOpposite)
        {
        case CAR_DOOR_RF:
            iDoorFlag2 = CAR_DOOR_FLAG_RF;
            break;
        case CAR_DOOR_RR:
            iDoorFlag2 = CAR_DOOR_FLAG_RR;
            break;
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            iDoorFlag2 = CAR_DOOR_FLAG_LF;
            break;
        case CAR_DOOR_LR:
            iDoorFlag2 = CAR_DOOR_FLAG_LR;
            break;
        }
        b2 = (vehicle.m_nGettingInFlags & iDoorFlag2) || (vehicle.m_nGettingOutFlags & iDoorFlag2);
    }

    return b1 || b2;
}

bool CCarEnterExit::IsCarDoorReady(const CVehicle &vehicle, const int iDoor)
{
    return vehicle.IsDoorReady(iDoor) || vehicle.IsDoorFullyOpen(iDoor);
}

bool CCarEnterExit::CarHasDoorToOpen(const CVehicle &vehicle, const int iDoor)
{
    return !vehicle.IsDoorMissing(iDoor) && !vehicle.IsDoorFullyOpen(iDoor);
}

bool CCarEnterExit::CarHasDoorToClose(const CVehicle &vehicle, const int iDoor)
{
    return !vehicle.IsDoorMissing(iDoor) && !vehicle.IsDoorClosed(iDoor);
}

bool CCarEnterExit::CarHasOpenableDoor(const CVehicle &vehicle, const int iDoor, const CPed &ped)
{
    return vehicle.CanPedOpenLocks(&ped);
}

bool CCarEnterExit::CarHasPartiallyOpenDoor(const CVehicle &vehicle, const int iDoor)
{
    return !vehicle.IsDoorMissing(iDoor) && !vehicle.IsDoorFullyOpen(iDoor) && !vehicle.IsDoorClosed(iDoor);
}

bool CCarEnterExit::IsVehicleHealthy(const CVehicle &vehicle)
{
    int i1 = vehicle.GetStatus();
    int i2 = STATUS_WRECKED;
    return i1 != i2;
}

bool CCarEnterExit::IsPedHealthy(const CPed &ped)
{
    return ped.m_nHealth > 0.0f;
}

bool CCarEnterExit::IsCarQuickJackPossible(const CVehicle &vehicle, const int iDoor, const CPed &ped)
{
    if (iDoor == CAR_DOOR_LF && vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
        !vehicle.IsDoorMissing(CAR_DOOR_LF) && vehicle.IsDoorClosed(CAR_DOOR_LF) && vehicle.CanPedOpenLocks(&ped))
        return false;
    return false;
}

// Each case is `if (...) { b = true; }`: the DWARF's b is const 0 then const 1 and the ifs are six lines apart. As
// `b = ... != NULL` arm64's tails differ (cset w8 and a copy on every path, where one case has cset w0; ret).
// The 15/16 test adds ANIM_VEH_STD to compare with the AssocGroupId: the add has two uses after EarlyCSE, so the first
// InstCombine can't drop it and narrow the compares to i8 (a uxtb on armv7), and the chain merges on i32. The columns
// fit: the group's start at 1144:31, after `ANIM_VEH_COACH == `, and the `||` at 1144:75, after `+ ANIM_VEH_STD`.
bool CCarEnterExit::IsCarSlowJackRequired(const CVehicle &vehicle, const int iDoor, const CPed &ped)
{
    bool b = false;
    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            if (vehicle.pDriver)
            {
                b = true;
            }
            break;
        case CAR_DOOR_RR:
        case CAR_DOOR_LR:
            if (vehicle.pPassengers[0])
            {
                b = true;
            }
            break;
        }
    }
    else if (ANIM_VEH_COACH == vehicle.pHandling->AnimGroup + ANIM_VEH_STD ||
             ANIM_VEH_BUS == vehicle.pHandling->AnimGroup + ANIM_VEH_STD)
    {
        switch (iDoor)
        {
        case CAR_DOOR_LF:
            if (vehicle.pDriver)
            {
                b = true;
            }
            break;
        }
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_LF:
            if (vehicle.pDriver)
            {
                b = true;
            }
            break;
        case CAR_DOOR_RF:
            if (vehicle.pPassengers[0])
            {
                b = true;
            }
            break;
        case CAR_DOOR_LR:
            if (vehicle.pPassengers[1])
            {
                b = true;
            }
            break;
        case CAR_DOOR_RR:
            if (vehicle.pPassengers[2])
            {
                b = true;
            }
            break;
        }
    }
    return b;
}

CPed *CCarEnterExit::ComputeQuickJackedPed(const CVehicle &vehicle, const int iTargetDoor)
{
    CPed *pPed = NULL;
    switch (iTargetDoor)
    {
    case CAR_DOOR_LF:
        pPed = vehicle.pDriver;
        break;
    case CAR_DOOR_LR:
        pPed = vehicle.pPassengers[1];
        break;
    }
    return pPed;
}

CPed *CCarEnterExit::ComputeSlowJackedPed(const CVehicle &vehicle, const int iTargetDoor)
{
    CPed *pPed = NULL;
    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iTargetDoor)
        {
        case CAR_DOOR_RF:
        case CAR_DOOR_LF:
        case CAR_WINDSCREEN:
            pPed = vehicle.pDriver;
            break;
        case CAR_DOOR_RR:
        case CAR_DOOR_LR:
            pPed = vehicle.pPassengers[0];
            break;
        }
    }
    else
    {
        switch (iTargetDoor)
        {
        case CAR_DOOR_LF:
            pPed = vehicle.pDriver;
            break;
        case CAR_DOOR_RF:
            pPed = vehicle.pPassengers[0];
            break;
        case CAR_DOOR_LR:
            pPed = vehicle.pPassengers[1];
            break;
        case CAR_DOOR_RR:
            pPed = vehicle.pPassengers[2];
            break;
        }
    }
    return pPed;
}

bool CCarEnterExit::IsVehicleStealable(const CVehicle &vehicleToSteal, const CPed &ped)
{
    CVehicle &vehicle = (CVehicle &)vehicleToSteal;
    if (vehicle.GetVehicleType() == VEHICLE_TYPE_HELI || vehicle.GetVehicleType() == VEHICLE_TYPE_PLANE)
        return false;

    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR) &&
        (vehicle.GetVehicleCreatedBy() == RANDOM_VEHICLE || vehicle.GetVehicleCreatedBy() == PARKED_VEHICLE ||
         ped.m_pMyVehicle == &vehicle))
    {
        CUpsideDownCarCheck upsideDownCarChecker;
        if (!upsideDownCarChecker.IsCarUpsideDown(&vehicle) && vehicle.CanBeDriven() == true &&
            !vehicle.IsLawEnforcementVehicle() &&
            !(vehicle.pDriver && (vehicle.pDriver->GetCharCreatedBy() == MISSION_CHAR || vehicle.pDriver->IsPlayer() ||
                                  ped.GetPedIntelligence()->IsFriendlyWith(*vehicle.pDriver) ||
                                  CPedGroups::AreInSameGroup(&ped, vehicle.pDriver))))
        {
            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(&ped);
            if (!(pPedGroup && pPedGroup->IsAnyoneUsingCar(vehicle)) && !vehicle.m_pFire &&
                vehicle.m_nHealth > 600.0f && !vehicle.IsUpsideDown() && !vehicle.IsOnItsSide() &&
                IsClearToDriveAway(vehicle))
                return true;
        }
    }
    return false;
}

bool CCarEnterExit::IsClearToDriveAway(const CVehicle &vehicle)
{
    const CColModel &colModel = CModelInfo::GetColModel(vehicle.GetModelIndex());
    const CBox &colBox = colModel.GetBoundBox();
    const float fLength = colBox.m_vecMax.y - colBox.m_vecMin.y;
    const CVector &vCentre = vehicle.GetPosition();
    CVector vDir = vehicle.GetMatrix().GetForward();
    vDir *= fLength * 0.5f + 1.5f;

    CColPoint colPoint;
    CEntity *pColEntity = NULL;
    return !CWorld::ProcessLineOfSight(vCentre + vDir, vCentre, colPoint, pColEntity, true, true, false, false, false,
                                       true, true, false) ||
           pColEntity == &vehicle;
}

int CCarEnterExit::ComputeTargetDoorToExit(const CVehicle &vehicle, const CPed &ped)
{
    int iTargetDoor = -1;

    if (vehicle.pDriver == &ped)
        return CAR_DOOR_LF;

    switch (vehicle.pHandling->AnimGroup + ANIM_VEH_STD)
    {
    case ANIM_VEH_COACH:
    case ANIM_VEH_BUS:
        return CAR_DOOR_RF;
    default:
        if (vehicle.pPassengers[0] == &ped)
        {
            iTargetDoor =
                (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || (vehicle.pHandling->mFlags & MF_TANDEM_SEATING))
                    ? CAR_DOOR_LR
                    : CAR_DOOR_RF;
        }
        else if (vehicle.pPassengers[1] == &ped)
            iTargetDoor = CAR_DOOR_LR;
        else if (vehicle.pPassengers[2] == &ped)
            iTargetDoor = CAR_DOOR_RR;
        break;
    }
    return iTargetDoor;
}

int CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(const CVehicle &vehicle, const int iSeat)
{
    int iTargetDoor = -1;

    if (vehicle.m_nVehicleFlags.bIsBus)
        return CAR_DOOR_RF;

    switch (iSeat)
    {
    case 0:
        iTargetDoor = (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()) ? CAR_DOOR_LR
                                                                                                         : CAR_DOOR_RF;
        break;
    case 1:
        iTargetDoor = CAR_DOOR_LR;
        break;
    case 2:
        iTargetDoor = CAR_DOOR_RR;
        break;
    }
    return iTargetDoor;
}

int CCarEnterExit::ComputePassengerIndexFromCarDoor(const CVehicle &vehicle, const int iDoor)
{
    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
        case CAR_DOOR_RR:
        case CAR_DOOR_LR:
            return 0;
        }
    }
    else
    {
        switch (iDoor)
        {
        case CAR_DOOR_RF:
            return 0;
        case CAR_DOOR_RR:
            return 2;
        case CAR_DOOR_LR:
            return 1;
        }
    }
    return -1;
}

bool CCarEnterExit::IsPlayerToQuitCarEnter(const CPed &ped, const CVehicle &vehicle, const int iEnterCarStartTime,
                                           CTask *pSubTask)
{
    CPad *pPad = ((CPlayerPed &)ped).GetPadFromPlayer();
    float fTaskHeading = ped.GetCurrentHeading();
    bool bResult = false;
    bool bAtTheCar = false;

    if (pSubTask)
    {
        switch (pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
        case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
        case CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT:
        case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
            bAtTheCar = true;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
        case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
        case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
        case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
            if (DotProduct(ped.GetPosition() - vehicle.GetPosition(), vehicle.GetMatrix().GetRight()) > 0.0f)
                fTaskHeading = (PI / 2.0f) + vehicle.GetHeading();
            else
                fTaskHeading = -(PI / 2.0f) + vehicle.GetHeading();

            if (vehicle.GetMatrix().GetUp().z < 0.0f)
            {
                fTaskHeading += PI;
                if (fTaskHeading > PI)
                    fTaskHeading -= (2.0f * PI);
            }
            if (fTaskHeading > PI)
                fTaskHeading -= (2.0f * PI);
            else if (fTaskHeading < -PI)
                fTaskHeading += (2.0f * PI);
            break;
        }
    }

    if (vehicle.m_pFire)
        bResult = true;
    else if (pPad->DisablePlayerControls)
    {
    }
    else if (bAtTheCar && pPad->MeleeAttackJustDown())
        bResult = true;
    else if (bAtTheCar || (float)(CTimer::GetTimeInMilliseconds() - iEnterCarStartTime) > ms_fPlayerMinQuitTime)
    {
        CVector2D vecStick(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
        float fInputDirn =
            CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vecStick.x, vecStick.y) - TheCamera.Orientation;
        float fInputMag = vecStick.Magnitude() * (1.0f / 128.0f);
        if (fInputDirn > fTaskHeading + PI)
            fInputDirn -= (2.0f * PI);
        else if (fInputDirn < fTaskHeading - PI)
            fInputDirn += (2.0f * PI);
        if (fInputMag > 0.75f && CMaths::Abs(fInputDirn - fTaskHeading) > (PI / 4.0f))
            bResult = true;
    }
    return bResult;
}

bool CCarEnterExit::IsPathToDoorBlockedByVehicleCollisionModel(const CPed &ped, CVehicle &vehicle,
                                                               const CVector &door_pos)
{
    if (vehicle.GetModelIndex() == MODEL_AT400)
        return false;

    CColModel &cm = vehicle.GetColModel();
    CCollisionData *pColData = cm.GetCollisionData();
    CMatrix &mat = vehicle.GetMatrix();
    CMatrix objspace_mat;
    Invert(mat, objspace_mat);
    CVector objspace_pedpos;
    objspace_pedpos.FromMultiply(objspace_mat, ped.GetPosition());
    CVector objspace_doorpos;
    objspace_doorpos.FromMultiply(objspace_mat, door_pos);

    CColSphere csphere;
    CColLine line;
    int i;

    line.m_vecStart = objspace_pedpos;
    line.m_vecEnd = objspace_doorpos;
    line.m_vecEnd.z = line.m_vecStart.z;

    for (i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        csphere.m_vecCentre = pColData->m_pSphereArray[i].m_vecCentre;
        csphere.m_vecCentre.z = line.m_vecStart.z;
        csphere.m_fRadius = pColData->m_pSphereArray[i].m_fRadius;
        bool isects = CCollision::TestLineSphere(line, csphere);
        if (isects)
            break;
    }

    return i != pColData->m_nNoOfSpheres;
}

void CCarEnterExit::MakeUndraggedPassengerPedsLeaveCar(const CVehicle &vehicle, const CPed *pDraggedPed,
                                                       const CPed *pDraggingPed)
{
    int i;
    for (i = 0; i < vehicle.m_nMaxPassengers; i++)
    {
        CPed *pPassenger = vehicle.pPassengers[i];
        if (pPassenger && pPassenger != pDraggedPed && !pPassenger->m_nPedFlags.bStayInCarOnJack)
        {
            CEventPedEnteredMyVehicle event(pDraggingPed, &vehicle, ComputeTargetDoorToExit(vehicle, *pPassenger));
            pPassenger->GetPedIntelligence()->AddEvent(event, false);
        }
    }
}

void CCarEnterExit::MakeUndraggedDriverPedLeaveCar(const CVehicle &vehicle, const CPed &pedGettingIn)
{
    CPed *pDriver = vehicle.pDriver;
    CEventDraggedOutCar event(&vehicle, &pedGettingIn, true);
    pDriver->GetPedIntelligence()->AddEvent(event, false);
}

void CCarEnterExit::RemoveCarSitAnim(const CPed &ped)
{
    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)ped.m_pRwObject, ABA_FLAG_USER5);
    while (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        pAnim->SetBlendDelta(-1000.0f);
        pAnim = RpAnimBlendGetNextAssociation(pAnim, ABA_FLAG_USER5);
    }

    CAnimManager::BlendAnimation((RpClump *)ped.m_pRwObject, ped.m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
}

void CCarEnterExit::RemoveGetInAnims(const CPed &ped)
{
    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)ped.m_pRwObject, ABA_FLAG_ISPARTIAL);
    while (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        pAnim->SetBlendDelta(-1000.0f);
        pAnim = RpAnimBlendGetNextAssociation(pAnim, ABA_FLAG_ISPARTIAL);
    }
}

void CCarEnterExit::AddInCarAnim(const CVehicle &Vehicle, CPed *pPed, bool bDriver)
{
    if (bDriver)
    {
        if (((CVehicle &)Vehicle).GetRideAnimData())
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                         ((CVehicle &)Vehicle).GetRideAnimData()->m_animGroup, ANIM_BIKE_RIDE, 1000.0f);
        }
        else if (Vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (Vehicle.pHandling->mFlags & MF_SIT_IN_BOAT)
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT, 1000.0f);
            else
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_BOAT_DRIVE, 1000.0f);
        }
        else if (Vehicle.m_nVehicleFlags.bLowVehicle)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT_LO, 1000.0f);
        else
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT, 1000.0f);
    }
    else
    {
        if (((CVehicle &)Vehicle).GetRideAnimData())
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                         ((CVehicle &)Vehicle).GetRideAnimData()->m_animGroup, ANIM_BIKE_RIDE, 1000.0f);
        }
        else if (Vehicle.m_nVehicleFlags.bLowVehicle)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT_P_LO, 1000.0f);
        else
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT_P, 1000.0f);
    }
    pPed->StopNonPartialAnims();
}

void CCarEnterExit::SetAnimOffsetForEnterOrExitVehicle()
{
    if (ms_bPedOffsetsCalculated)
        return;

    int32 intHouseIndex = CAnimManager::GetAnimationBlockIndex("int_house");
    int32 intOfficeIndex = CAnimManager::GetAnimationBlockIndex("int_office");
    CStreaming::RequestAnimations(intOfficeIndex, STRFLAG_FORCE_LOAD);
    CStreaming::RequestAnimations(intHouseIndex, STRFLAG_FORCE_LOAD);
    CStreaming::LoadAllRequestedModels(false);
    CAnimManager::AddAnimBlockRef(intOfficeIndex);
    CAnimManager::AddAnimBlockRef(intHouseIndex);

    // each offset is how far the animation moves the ped: its last key frame's translation less its first's
    CAnimBlendStaticAssociation *pAnim = CAnimManager::GetAnimAssociation(ANIM_STD_PED, ANIM_STD_GET_UP);
    CAnimBlendHierarchy *pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    CAnimBlendSequence *pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequence(0);
    CAnimBlendKeyFrame *pKF;
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
        ms_vecPedGetUpAnimOffset = pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;

    ms_vecPedQuickDraggedOutCarAnimOffset = CVector(-1.841797f, -0.3261719f, -0.01269531f);

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_HOUSE_PED, ANIM_INT_BEDRM_BED_IN_L);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequence(0);
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedBedLAnimOffset = pKF->m_vecTranslation;
        ms_vecPedBedLAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
    }

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_HOUSE_PED, ANIM_INT_BEDRM_BED_IN_R);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequence(0);
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedBedRAnimOffset = pKF->m_vecTranslation;
        ms_vecPedBedRAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
    }

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_OFFICE_PED, ANIM_INT_OFFICE_DESK_IN);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequence(0);
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedDeskAnimOffset = pKF->m_vecTranslation;
        ms_vecPedDeskAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
    }

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_HOUSE_PED, ANIM_INT_LOUNGE_CHAIR_IN);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequence(0);
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedChairAnimOffset = pKF->m_vecTranslation;
        ms_vecPedChairAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
    }

    CAnimManager::RemoveAnimBlockRef(intHouseIndex);
    CAnimManager::RemoveAnimBlockRef(intOfficeIndex);
    ms_bPedOffsetsCalculated = true;
}

CTaskUtilityLineUpPedWithCar::CTaskUtilityLineUpPedWithCar(const CVector &vInitialBlendVector, const int iBlendTime,
                                                           const int nZFlag, const int iTargetDoor)
    : m_vInitialBlendVector(vInitialBlendVector),
      m_fGroundZCoord(-999.99f),
      m_iBlendTime(CTimer::GetTimeInMilliseconds() + iBlendTime),
      m_nZFlag(nZFlag),
      m_iTargetDoor(iTargetDoor)
{
}

CTaskUtilityLineUpPedWithCar::~CTaskUtilityLineUpPedWithCar()
{
}

// Matches. Both slerp branches copy the translate as one vector (`matNew.GetTranslate() = vecOffset;`): written
// member by member, the x/y strd came after the z reload and the moves around GetRight's cosf/sinf calls (+0x79a,
// +0x7ac) rotated r5/r8/r10 the other way. The getout slerp (lines 2734-2772) was vector
// code because the SLP vectorizer turned the merge block's four rwQuatSlerp phis (x, y, z, real) into one <4 x
// float> phi; the original's phis there come in another order (its sin pair has rSclFrom first, the getin pair
// rSclTo first), which SLP can't vectorize. That order is mem2reg's: SROA's first run hands it the allocas from the
// last declared to the first, and each quick-path one is replaced by the list's last entry, so the getout group
// (positions 19-24 after the 19 quick-path locals of its RtQuatConvertToMatrix and sin macros) keeps its own order
// only if at least ~4 more allocas declared before it take the phi path. The DWARF's four flags bBlendUpToGround ...
// bBlendToPosition (lines 2109-2112, all const 0) do that once they are stored to outside the entry block: the
// stores in `if (pAnim)`. Where the original stored them is undecidable (#1277): any block but the entry gives the
// same bytes (a placement sweep, 2026-11-02), and arm64 can't tell either (its copy differs from ours elsewhere, the
// same with or without the stores). Also from the DWARF: bIsUpsideDown is `= false` and set in an `if`
// (line 2118's columns fit `if(pVehicle->GetMatrix().GetUp().z <= -0.8f)`, 2122 tests it), fTotalTime holds 600
// (`= 600.0f;` before the division), and the bike branch's getin blend is `MIN(1.0f, 2.0f * t)` (one location,
// `vmovle`), and fGravityZStep holds the sum movespeed.z + step (its location list, d1; line 2467:27 stores it to
// the move speed). The original reads the ped's z on line 2454, before the sum (2457) and the test (2460), with no
// local for it (a `float fPedZ` gives the same code but a local the DWARF lacks).
bool CTaskUtilityLineUpPedWithCar::ProcessPed(CPed *pPed, CVehicle *pVehicle, CAnimBlendAssociation *pAnim)
{
    CVector vecOffset;
    float fTotalTime, fCurrTime;
    float fTimeleft, fBlendDelta, fTimeStep;
    float fXBlend, fZBlend;
    bool bBlendUpToGround = false;
    bool bBlendUpFromGround = false;
    bool bBlendDownToSeat = false;
    bool bBlendToPosition = false;
    bool bIsUpsideDown = false;

    if (m_nZFlag == 0)
        pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));

    if (pVehicle->GetMatrix().GetUp().z <= -0.8f)
    {
        bIsUpsideDown = true;
    }

    if (bIsUpsideDown)
    {
        if (m_iTargetDoor == CAR_DOOR_RF || m_iTargetDoor == CAR_DOOR_RR)
            pPed->m_fDesiredHeading = pVehicle->GetHeading() - PI;
        else
            pPed->m_fDesiredHeading = pVehicle->GetHeading();
    }
    else if (m_iTargetDoor == CAR_WINDSCREEN)
    {
        pPed->m_fDesiredHeading = pVehicle->GetHeading() + PI;
    }
    else if (m_nZFlag != 2)
    {
        pPed->m_fDesiredHeading = pVehicle->GetHeading();
    }

    fXBlend = 0.0f;
    fZBlend = 0.0f;
    if (pAnim)
    {
        // The DWARF has these four flags (const 0) but no use of them; stores in a block other than the entry take
        // them off mem2reg's quick path, which is what leaves the getout branch's slerp scalar. Where the original
        // stored them is undecidable from both binaries (#1277).
        bBlendUpToGround = false;
        bBlendUpFromGround = false;
        bBlendDownToSeat = false;
        bBlendToPosition = false;
        switch (pAnim->GetAnimId())
        {
        case ANIM_VEH_ALIGN_LHS:
        case ANIM_VEH_ALIGN_RHS:
        case ANIM_VEH_ALIGNHI_LHS:
        case ANIM_VEH_ALIGNHI_RHS:
        {
            fXBlend = 1.0f;
            float f =
                CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
            float fMod = CMaths::Abs(f);
            if (fMod >= 10.0f)
            {
                f -= 11.0f;
                fMod -= 11.0f;
                const float t = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                if (f > 0.0f)
                {
                    if (t < fMod)
                        fZBlend = t / fMod;
                    else
                        fZBlend = 1.0f;
                }
                else
                {
                    if (t < fMod)
                        fZBlend = 0.0f;
                    else
                        fZBlend = (t - fMod) / (1.0f - fMod);
                }
            }
            if (pVehicle->GetModelIndex() == MODEL_AT400)
                fZBlend = 1.0f;
            break;
        }
        case ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS:
            fXBlend = 1.0f;
            if (CVehicleAnimGroupData::RunSpecialLockedDoor(pVehicle->pHandling->AnimGroup))
                fZBlend = 1.0f;
            else
                fZBlend = 0.0f;
            break;
        case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
        case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
        {
            fXBlend = 1.0f;
            float f =
                CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
            if (CMaths::Abs(f) >= 10.0f)
                fZBlend = 1.0f;
            else
                fZBlend = 0.0f;
            if (pVehicle->GetModelIndex() == MODEL_AT400)
                fZBlend = 1.0f;
            break;
        }
        case ANIM_VEH_GETIN_FRONT_LHS:
        case ANIM_VEH_GETIN_FRONT_RHS:
        case ANIM_VEH_GETIN_REAR_LHS:
        case ANIM_VEH_GETIN_REAR_RHS:
        case ANIM_VEH_GETIN_WINDOW:
        {
            fXBlend = 1.0f - pAnim->GetCurrentTime() / pAnim->GetTotalTime();
            const float f =
                CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
            const float fMod = CMaths::Abs(f);
            if (fMod < 10.0f)
            {
                const float t = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                if (f > 0.0f)
                {
                    if (t < fMod)
                        fZBlend = t / fMod;
                    else
                        fZBlend = 1.0f;
                }
                else
                {
                    if (t < fMod)
                        fZBlend = 0.0f;
                    else
                        fZBlend = (t - fMod) / (1.0f - fMod);
                }
            }
            else
                fZBlend = 1.0f;
            if (pVehicle->GetModelIndex() == MODEL_AT400)
                fZBlend = 1.0f;
            break;
        }
        case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
        case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
        case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
        case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
            fXBlend = 1.0f;
            fZBlend = 0.0f;
            break;
        case ANIM_VEH_PULLOUT_LHS:
        case ANIM_VEH_PULLOUT_RHS:
        case ANIM_VEH_PULLOUT_WINDOW:
            fXBlend = 1.0f;
            fZBlend = 0.0f;
            break;
        case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
        case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
        case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
        case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
        case ANIM_VEH_SHUFFLE_LHS:
        case ANIM_VEH_SHUFFLE_RHS:
        case ANIM_VEH_CLOSE_DOOR_ROLLING:
            fXBlend = 0.0f;
            fZBlend = 1.0f;
            break;
        case ANIM_VEH_GETOUT_FRONT_LHS:
        case ANIM_VEH_GETOUT_FRONT_RHS:
        case ANIM_VEH_GETOUT_REAR_LHS:
        case ANIM_VEH_GETOUT_REAR_RHS:
        case ANIM_VEH_JACKED_LHS:
        case ANIM_VEH_JACKED_RHS:
        case ANIM_VEH_JUMPOUT_LHS:
        case ANIM_VEH_JUMPOUT_RHS:
        case ANIM_VEH_FALL_OUT_LHS:
        case ANIM_VEH_FALL_OUT_RHS:
        {
            fXBlend = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
            const float f =
                CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
            const float fMod = CMaths::Abs(f);
            const float t = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
            if (f > 0.0f)
            {
                if (t < fMod)
                    fZBlend = 1.0f - t / fMod;
                else
                    fZBlend = 0.0f;
            }
            else
            {
                if (t < fMod)
                    fZBlend = 1.0f;
                else
                    fZBlend = 1.0f - (t - fMod) / (1.0f - fMod);
            }
            break;
        }
        case ANIM_STD_CRAWLOUT_LHS:
        case ANIM_STD_CRAWLOUT_RHS:
            fXBlend = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
            fZBlend = 0.0f;
            break;
        default:
            break;
        }
    }

    if (m_nZFlag == 2)
        vecOffset = pPed->GetPosition();
    else
        vecOffset = GetPositionToOpenCarDoor(pVehicle, fXBlend, pAnim);

    {
        CVector vecRoadHeight = vecOffset;
        if (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && m_nZFlag != 2)
            vecRoadHeight = GetPositionToOpenCarDoor(pVehicle, 1.0f, pAnim);

        if (!pVehicle->m_nPhysicalFlags.bIsInWater)
        {
            float fSidePos = DotProduct(vecRoadHeight - pVehicle->GetPosition(), pVehicle->GetRight());
            float fMinHeight =
                pVehicle->GetPosition().z - pVehicle->GetHeightAboveRoad() + fSidePos * pVehicle->GetRight().z + 1.0f;
            float fOriginalHeight = vecRoadHeight.z;
            CPedPlacement::FindZCoorForPed(&vecRoadHeight);
            if (vecRoadHeight.z < fMinHeight - 0.5f)
                vecRoadHeight.z = fOriginalHeight;
        }
        else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && pVehicle->IsUpsideDown())
            vecRoadHeight.z += 1.0f;

        m_fGroundZCoord = vecRoadHeight.z;
    }

    if (m_nZFlag == 1 || m_nZFlag == 2)
    {
        // the line table's columns: vecOffset.z takes the ped's height first (line 2454, the load of z at column 37,
        // as the else branch's at 38), and the test adds the step to it (line 2460, '+' at column 19)
        float fGravityZStep;

        vecOffset.z = pPed->GetPosition().z;
        fGravityZStep = pPed->m_vecMoveSpeed.z + CTimer::GetTimeStep() * -0.008f;
        if (vecOffset.z + fGravityZStep < m_fGroundZCoord)
        {
            vecOffset.z = m_fGroundZCoord;
            pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        }
        else
        {
            pPed->m_vecMoveSpeed.z = fGravityZStep;
            vecOffset.z = pPed->GetPosition().z;
        }
    }

    if (m_fGroundZCoord > vecOffset.z)
    {
        // the bike test first (the `&&` at column 56): pAnim's test has no code of its own here, so SimplifyCFG folds
        // the two into one `and`, which the DAG builder emits as two branches, pAnim's first, with the probabilities
        // that place this block's arms on arm64
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && pAnim && pAnim->GetAnimId() != ANIM_VEH_GETIN_WINDOW)
        {
            float fBlendDelta = 0.0f;
            if (pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_RHS ||
                pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_RHS)
                fBlendDelta = 1.0f - fXBlend;
            else if (pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_RHS ||
                     pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_RHS)
            {
                fBlendDelta = MIN(1.0f, 2.0f * pAnim->GetCurrentTime() / pAnim->GetTotalTime());
            }
            float fFlatRoadHeight = pVehicle->GetPosition().z - pVehicle->GetHeightAboveRoad() + 1.0f;
            vecOffset.z = m_fGroundZCoord + fBlendDelta * (fFlatRoadHeight - m_fGroundZCoord);
        }
        else
            vecOffset.z = m_fGroundZCoord + fZBlend * (vecOffset.z - m_fGroundZCoord);
    }
    else if (m_nZFlag == 0)
        vecOffset.z = m_fGroundZCoord + fZBlend * (vecOffset.z - m_fGroundZCoord);

    if (CTimer::GetTimeInMilliseconds() < m_iBlendTime)
    {
        CVector vecDiffToBlend;
        float fDesiredHeading = CGeneral::LimitRadianAngle(pPed->m_fDesiredHeading);
        float fCurrentHeading = pPed->m_fCurrentHeading;

        fTimeleft = (m_iBlendTime - CTimer::GetTimeInMilliseconds());
        fTotalTime = 600.0f;
        fBlendDelta = fTimeleft / fTotalTime;

        if (fBlendDelta <= 0.0f)
        {
            m_vInitialBlendVector.x = 0.0f;
            m_vInitialBlendVector.y = 0.0f;
        }
        m_vInitialBlendVector.z = 0.0f;
        vecDiffToBlend = m_vInitialBlendVector * fBlendDelta;
        vecOffset = vecOffset - vecDiffToBlend;

        if (fCurrentHeading + PI < fDesiredHeading)
            fDesiredHeading -= (2.0f * PI);
        else if (fCurrentHeading - PI > fDesiredHeading)
            fDesiredHeading += (2.0f * PI);

        float fHeadingChange = fCurrentHeading - fDesiredHeading;
        fHeadingChange *= 1.0f - fBlendDelta;
        fCurrentHeading -= fHeadingChange;
        pPed->m_fCurrentHeading = fCurrentHeading;
    }
    else
        pPed->m_fCurrentHeading = pPed->m_fDesiredHeading;

    if (pAnim && (pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_RHS ||
                  pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_RHS ||
                  pAnim->GetAnimId() == ANIM_VEH_GETIN_WINDOW))
    {
        CMatrix matCar(pVehicle->GetMatrix());
        if (pAnim->GetAnimId() == ANIM_VEH_GETIN_WINDOW)
        {
            CMatrix matRotZ;
            matRotZ.SetRotateZ(PI);
            matCar *= matRotZ;
        }
        RwMatrix rwMatrixCar;
        RtQuat rwQuatCar;
        matCar.CopyToRwMatrix(&rwMatrixCar);
        RtQuatConvertFromMatrix(&rwQuatCar, &rwMatrixCar);

        CMatrix matPed(pPed->GetMatrix());
        RwMatrix rwMatrixPed;
        RtQuat rwQuatPed;
        matPed.CopyToRwMatrix(&rwMatrixPed);
        RtQuatConvertFromMatrix(&rwQuatPed, &rwMatrixPed);

        const float fFrac = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
        RtQuat rwQuatSlerp;
        RtQuatSlerpCache slerpCache;
        RtQuatSetupSlerpCache(&rwQuatPed, &rwQuatCar, &slerpCache);
        RtQuatSlerp(&rwQuatSlerp, &rwQuatPed, &rwQuatCar, fFrac, &slerpCache);

        CMatrix matNew;
        RwMatrix rwNewMatrix;
        RtQuatConvertToMatrix(&rwQuatSlerp, &rwNewMatrix);
        matNew.UpdateMatrix(&rwNewMatrix);
        matNew.GetTranslate() = vecOffset;
        pPed->SetMatrix(matNew);
    }
    else if (pAnim &&
             (pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_RHS ||
              pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_RHS ||
              pAnim->GetAnimId() == ANIM_VEH_GETOUT_WINDOW))
    {
        CMatrix matCar(pVehicle->GetMatrix());
        RwMatrix rwMatrixCar;
        RtQuat rwQuatCar;
        matCar.CopyToRwMatrix(&rwMatrixCar);
        RtQuatConvertFromMatrix(&rwQuatCar, &rwMatrixCar);

        CMatrix matPed(pPed->GetMatrix());
        matPed.SetRotateZOnly(pPed->m_fCurrentHeading);
        RwMatrix rwMatrixPed;
        RtQuat rwQuatPed;
        matPed.CopyToRwMatrix(&rwMatrixPed);
        RtQuatConvertFromMatrix(&rwQuatPed, &rwMatrixPed);

        const float fFrac = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
        RtQuat rwQuatSlerp;
        RtQuatSlerpCache slerpCache;
        RtQuatSetupSlerpCache(&rwQuatCar, &rwQuatPed, &slerpCache);
        RtQuatSlerp(&rwQuatSlerp, &rwQuatCar, &rwQuatPed, fFrac, &slerpCache);

        CMatrix matNew;
        RwMatrix rwNewMatrix;
        RtQuatConvertToMatrix(&rwQuatSlerp, &rwNewMatrix);
        matNew.UpdateMatrix(&rwNewMatrix);
        matNew.GetTranslate() = vecOffset;
        pPed->SetMatrix(matNew);
    }
    else if (fXBlend <= 0.2f && !bIsUpsideDown && pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
             pVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE)
    {
        CMatrix Matrix(pVehicle->GetMatrix());
        CVector vecDiff, vecFinal;
        vecDiff = GetLocalPositionToOpenCarDoor(pVehicle, 0.0f, pAnim);
        vecFinal = Multiply3x3(Matrix, vecDiff);
        Matrix.GetTranslate().x += vecFinal.x;
        Matrix.GetTranslate().y += vecFinal.y;
        Matrix.GetTranslate().z += vecFinal.z;
        pPed->SetMatrix(Matrix);
    }
    else
    {
        pPed->SetPosition(vecOffset);
        pPed->SetOrientation(0.0f, 0.0f, pPed->m_fCurrentHeading);
    }

    return false;
}

CVector CTaskUtilityLineUpPedWithCar::GetPositionToOpenCarDoor(CVehicle *pVehicle, float XBlend,
                                                               CAnimBlendAssociation *pAnim)
{
    CVector vecPositionToRunAnim;
    CVector vecPositionOfCar;
    CMatrix Matrix(pVehicle->GetMatrix());
    vecPositionToRunAnim = GetLocalPositionToOpenCarDoor(pVehicle, XBlend, pAnim);
    vecPositionToRunAnim = Multiply3x3(Matrix, vecPositionToRunAnim);
    vecPositionOfCar = pVehicle->GetPosition();
    vecPositionToRunAnim += vecPositionOfCar;
    return vecPositionToRunAnim;
}

CVector CTaskUtilityLineUpPedWithCar::GetLocalPositionToOpenCarDoor(CVehicle *pVehicle, float XBlend,
                                                                    CAnimBlendAssociation *pAnim)
{
    CVector vecPositionToRunAnim;
    CVector vecLocalSeatPosition;
    CVector vecAnimationOffset;
    CVector vecPositionOfCar;
    float fWideVehicleXBlendOffset;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());

    if (pVehicle->m_nVehicleFlags.bIsVan && (m_iTargetDoor == CAR_DOOR_RR || m_iTargetDoor == CAR_DOOR_LR))
        fWideVehicleXBlendOffset = 0.0f;
    else
        fWideVehicleXBlendOffset = pVehicle->pHandling->fSeatOffsetDist * XBlend;

    int iOffsetType;
    if (pAnim && (pAnim->GetAnimId() == ANIM_VEH_JACKED_LHS || pAnim->GetAnimId() == ANIM_VEH_JACKED_RHS))
        iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
    else if (!pAnim ||
             !(pAnim->GetAnimId() == ANIM_STD_CRAWLOUT_LHS || pAnim->GetAnimId() == ANIM_STD_CRAWLOUT_RHS ||
               pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_RHS ||
               pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_RHS ||
               pAnim->GetAnimId() == ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS ||
               pAnim->GetAnimId() == ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS ||
               pAnim->GetAnimId() == ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS ||
               pAnim->GetAnimId() == ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS || pAnim->GetAnimId() == ANIM_VEH_FALL_OUT_LHS ||
               pAnim->GetAnimId() == ANIM_VEH_FALL_OUT_RHS))
    {
        if (m_iTargetDoor == CAR_WINDSCREEN)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_WINDOW;
        else if (m_iTargetDoor == CAR_DOOR_RR || m_iTargetDoor == CAR_DOOR_LR)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_REAR_DOOR;
        else
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
    }
    else
    {
        // getting out: the same numbers as getting in (0-2: the ANIM_OFFSET_GET_IN_* offsets), and 3 for any other
        // door, though CVehicleAnimGroup has ANIM_OFFSET_GET_OUT_FRONT_DOOR (3) and ANIM_OFFSET_GET_OUT_REAR_DOOR (4)
        switch (m_iTargetDoor)
        {
        case CAR_DOOR_RF:
        case CAR_DOOR_LF:
            iOffsetType = 0;
            break;
        case CAR_DOOR_RR:
        case CAR_DOOR_LR:
            iOffsetType = 1;
            break;
        case CAR_WINDSCREEN:
            iOffsetType = 2;
            break;
        default:
            iOffsetType = 3;
            break;
        }
    }

    if (pAnim &&
        (pAnim->GetAnimId() == ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS ||
         pAnim->GetAnimId() == ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS) &&
        CVehicleAnimGroupData::RunSpecialLockedDoor(pVehicle->pHandling->AnimGroup))
    {
        vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(pVehicle->pHandling->AnimGroup, iOffsetType);
        vecAnimationOffset = pAnim->GetBlendAmount() * CVehicleAnimGroupData::ComputeAnimDoorOffsets(0, iOffsetType) +
                             (1.0f - pAnim->GetBlendAmount()) * vecAnimationOffset;
    }
    else
        vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(pVehicle->pHandling->AnimGroup, iOffsetType);

    switch (m_iTargetDoor)
    {
    case CAR_DOOR_LF:
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    case CAR_DOOR_RF:
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
        vecAnimationOffset.x = -vecAnimationOffset.x;
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    case CAR_DOOR_LR:
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    case CAR_DOOR_RR:
        vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
        vecAnimationOffset.x = -vecAnimationOffset.x;
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    case CAR_WINDSCREEN:
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        vecPositionToRunAnim = vecAnimationOffset + vecLocalSeatPosition;
        break;
    default:
        vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
        vecAnimationOffset = CVector(0.0f, 0.0f, 0.0f);
        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
        break;
    }

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && m_iTargetDoor != CAR_WINDSCREEN)
    {
        ((CBike *)pVehicle)
            ->GetCorrectedWorldDoorPosition(vecPositionToRunAnim, vecAnimationOffset, vecLocalSeatPosition);
        vecPositionToRunAnim -= pVehicle->GetPosition();
        vecPositionToRunAnim = Multiply3x3(vecPositionToRunAnim, pVehicle->GetMatrix());
    }

    return vecPositionToRunAnim;
}

void CCarEnterExit::QuitEnteringCar(CPed *pPed, CVehicle *pVehicle, const int iTargetDoor, bool bCarJacker)
{
    RemoveGetInAnims(*pPed);
    pPed->RestartNonPartialAnims();

    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE);
    if (!pAnim)
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);

    if (bCarJacker)
        pVehicle->m_nVehicleFlags.bIsBeingCarJacked = false;

    if (pVehicle->m_nNumGettingIn)
        pVehicle->m_nNumGettingIn--;

    if ((pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || pVehicle->UsesTandemSeating()))
    {
        if (iTargetDoor == CAR_DOOR_RF || iTargetDoor == CAR_DOOR_LF)
            pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_FRONT);
        else if (iTargetDoor == CAR_DOOR_RR || iTargetDoor == CAR_DOOR_LR)
            pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_REAR);
        ((CBike *)pVehicle)->m_nBikeFlags.bGettingPickedUp = false;
    }
    else
    {
        switch (iTargetDoor)
        {
        case CAR_DOOR_LF:
            if (pVehicle->m_nMaxPassengers)
                pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_LF);
            else
                pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_LEFT);
            break;
        case CAR_DOOR_LR:
            if (pVehicle->m_nMaxPassengers)
                pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_LR);
            else
                pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_LEFT);
            break;
        case CAR_DOOR_RF:
            pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_RF);
            break;
        case CAR_DOOR_RR:
            pVehicle->ClearGettingInFlags(CAR_DOOR_FLAG_RR);
            break;
        }
    }

    pPed->SetUsesCollision(true);
}

bool CCarEnterExit::SetPedInCarDirect(CPed *pPed, CVehicle *pVehicle, const int iTargetDoor, bool bDriver)
{
    if (bDriver)
    {
        CTaskSimpleCarSetPedInAsDriver task(pVehicle, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(pPed);

        CTaskComplexCarDrive *p = new CTaskComplexCarDriveWander(pVehicle, pVehicle->AutoPilot.DrivingMode,
                                                                 (float)pVehicle->AutoPilot.CruiseSpeed);
        p->SetAsDriver(true);
        pPed->GetPedIntelligence()->AddTaskPrimary(p, false);
    }
    else
    {
        const int passengerIndex = ComputePassengerIndexFromCarDoor(*pVehicle, iTargetDoor);
        CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iTargetDoor, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(pPed);

        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            CTaskComplexCarDrive *p = new CTaskComplexCarDrive(pVehicle);
            p->SetAsDriver(false);
            pPed->GetPedIntelligence()->AddTaskPrimary(p, false);
        }

        if (pVehicle->pDriver && pPed->GetCharCreatedBy() != MISSION_CHAR)
            pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_RESPECT,
                                                    CPedType::GetPedFlag(pVehicle->pDriver->GetPedType()));
        if (pVehicle->pDriver && pVehicle->pDriver->GetCharCreatedBy() != MISSION_CHAR)
            pVehicle->pDriver->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_RESPECT,
                                                                 CPedType::GetPedFlag(pPed->GetPedType()));

        for (int i = 0; i < passengerIndex; i++)
        {
            CPed *pPassenger = pVehicle->pPassengers[i];
            if (pPassenger)
            {
                if (pPed->GetCharCreatedBy() != MISSION_CHAR)
                    pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_RESPECT,
                                                            CPedType::GetPedFlag(pPassenger->GetPedType()));
                if (pPassenger->GetCharCreatedBy() != MISSION_CHAR)
                    pPassenger->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_RESPECT,
                                                                  CPedType::GetPedFlag(pPed->GetPedType()));
            }
        }
    }
    return true;
}
