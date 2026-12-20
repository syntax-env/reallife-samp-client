#pragma once

#include "../Core/Endianness.h"
#include "../Maths/Vector.h"

class CAnimBlendAssociation;
class CPed;
class CTask;
class CVector;
class CVehicle;

class CCarEnterExit
{
public:
    static CVector ms_vecPedGetUpAnimOffset;
    static CVector ms_vecPedQuickDraggedOutCarAnimOffset;
    static bool ms_bPedOffsetsCalculated;
    static CVector ms_vecPedBedLAnimOffset;
    static CVector ms_vecPedBedRAnimOffset;
    static CVector ms_vecPedDeskAnimOffset;
    static CVector ms_vecPedChairAnimOffset;
    static const float ms_fSmallTurnAmount;
    static const float ms_fMinSpeedPlayerCanStepOutCar;
    static const float ms_fMinSpeedPlayerCanJumpOutCar;
    static const float ms_fMaxSpeed_CanDragPedOut;
    static const float ms_fMaxSpeed_PlayerCanDragPedOut;
    static float ms_fPlayerMinQuitTime;
    CCarEnterExit();
    ~CCarEnterExit();
    static bool GetNearestCarPassengerDoor(const CPed &ped, const CVehicle &vehicle, CVector &vDoorPos, int &iDoor,
                                           const bool bRequireSeatNotBeingUsed, const bool bRequireDoorNotBeingUsed,
                                           const bool bRequireDoorNotBlocked);
    static bool GetNearestCarDoor(const CPed &ped, const CVehicle &vehicle, CVector &vDoorPos, int &iDoor);
    static int ComputeDoorFlag(const CVehicle &vehicle, const int iDoor, const bool bSettingFlags);
    static int ComputeOppositeDoorFlag(const CVehicle &vehicle, const int iDoor, const bool bSettingFlags);
    static bool IsDriverDoorFlag(const CVehicle &vehicle, const uint8 flag, const bool bSettingFlags);
    static bool IsRoomForPedToLeaveCar(const CVehicle &vehicle, const int iDoor, CVector *pvecCarJackOffset);
    static CVector GetPositionToOpenCarDoor(const CVehicle &vehicle, const int iDoor);
    static bool IsCarDoorInUse(const CVehicle &vehicle, const int iDoor, const int iDoorOpposite);
    static bool IsCarDoorReady(const CVehicle &vehicle, const int iDoor);
    static bool CarHasDoorToOpen(const CVehicle &vehicle, const int iDoor);
    static bool CarHasDoorToClose(const CVehicle &vehicle, const int iDoor);
    static bool CarHasOpenableDoor(const CVehicle &vehicle, const int iDoor, const CPed &ped);
    static bool CarHasPartiallyOpenDoor(const CVehicle &vehicle, const int iDoor);
    static bool IsVehicleHealthy(const CVehicle &vehicle);
    static bool IsPedHealthy(const CPed &ped);
    static bool IsCarQuickJackPossible(const CVehicle &vehicle, const int iDoor, const CPed &ped);
    static bool IsCarSlowJackRequired(const CVehicle &vehicle, const int iDoor, const CPed &ped);
    static CPed *ComputeQuickJackedPed(const CVehicle &vehicle, const int iTargetDoor);
    static CPed *ComputeSlowJackedPed(const CVehicle &vehicle, const int iTargetDoor);
    static bool IsVehicleStealable(const CVehicle &vehicleToSteal, const CPed &ped);
    static bool IsClearToDriveAway(const CVehicle &vehicle);
    static int ComputeTargetDoorToExit(const CVehicle &vehicle, const CPed &ped);
    static int ComputeTargetDoorToEnterAsPassenger(const CVehicle &vehicle, const int iSeat);
    static int ComputePassengerIndexFromCarDoor(const CVehicle &vehicle, const int iDoor);
    static bool IsPlayerToQuitCarEnter(const CPed &ped, const CVehicle &vehicle, const int iEnterCarStartTime,
                                       CTask *pSubTask);
    static bool IsPathToDoorBlockedByVehicleCollisionModel(const CPed &ped, CVehicle &vehicle, const CVector &door_pos);
    static void MakeUndraggedPassengerPedsLeaveCar(const CVehicle &vehicle, const CPed *pDraggedPed,
                                                   const CPed *pDraggingPed);
    static void MakeUndraggedDriverPedLeaveCar(const CVehicle &vehicle, const CPed &pedGettingIn);
    static void RemoveCarSitAnim(const CPed &ped);
    static void RemoveGetInAnims(const CPed &ped);
    static void AddInCarAnim(const CVehicle &Vehicle, CPed *pPed, bool bDriver);
    static void SetAnimOffsetForEnterOrExitVehicle();
    static void QuitEnteringCar(CPed *pPed, CVehicle *pVehicle, const int iTargetDoor, bool bCarJacker);
    static bool SetPedInCarDirect(CPed *pPed, CVehicle *pVehicle, const int iTargetDoor, bool bDriver);
};

class CTaskUtilityLineUpPedWithCar
{
    CVector m_vInitialBlendVector;
    float m_fGroundZCoord;
    int m_iBlendTime;
    int m_nZFlag;
    int m_iTargetDoor;
public:
    CTaskUtilityLineUpPedWithCar(const CVector &, const int, const int, const int);
    ~CTaskUtilityLineUpPedWithCar();
    bool ProcessPed(CPed *pPed, CVehicle *pVehicle, CAnimBlendAssociation *pAnim);
    CVector GetPositionToOpenCarDoor(CVehicle *pVehicle, float XBlend, CAnimBlendAssociation *pAnim);
    CVector GetLocalPositionToOpenCarDoor(CVehicle *pVehicle, float XBlend, CAnimBlendAssociation *pAnim);
    void SetPedAndCarLinkState(int nState) { m_nZFlag = nState; }
    int GetZFlag() { return m_nZFlag; }
    int GetTargetDoor() { return m_iTargetDoor; }
};
