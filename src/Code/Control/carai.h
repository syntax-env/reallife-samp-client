#pragma once

#include "../Core/dma.h"

class CEntity;
class CVector;
class CVehicle;

class CCarAI
{
public:
    static const float ms_fAchievePointRadius;
    static const float ms_fAccurateAchievePointRadius;
    static float FindSwitchDistanceClose(CVehicle *pVehicle);
    static float FindSwitchDistanceFar(CVehicle *pVehicle);
    static bool EntitiesGoHeadOn(CEntity *pEnt1, CEntity *pEnt2);
    static void BackToCruisingIfNoWantedLevel(CVehicle *pVehicle);
    static void UpdateCarAI(CVehicle *pVehicle);
    static void CarHasReasonToStop(CVehicle *pVehicle);
    static float GetCarToGoToCoors(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                   const bool bSetCruiseSpeed);
    static float GetCarToGoToCoorsStraightLine(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                               const bool bSetCruiseSpeed);
    static float GetCarToGoToCoorsAccurate(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                           const bool bSetCruiseSpeed);
    static float GetCarToGoToCoorsRacing(CVehicle *pVehicle, CVector *pTargetCoors, const int iDrivingStyle,
                                         const bool bSetCruiseSpeed);
    static float GetCarToParkAtCoors(CVehicle *pVehicle, CVector *pTargetCoors);
    static void AddPoliceCarOccupants(CVehicle *pVehicle, bool bAlwaysCreatePassenger);
    static void AddAmbulanceOccupants(CVehicle *pVehicle);
    static void AddFiretruckOccupants(CVehicle *pVehicle);
    static void TellOccupantsToLeaveCar(CVehicle *pVehicle);
    static void TellCarToRamOtherCar(CVehicle *pOurVehicle, CVehicle *pTargetVehicle);
    static void TellCarToBlockOtherCar(CVehicle *pOurVehicle, CVehicle *pTargetVehicle);
    static void TellCarToFollowOtherCar(CVehicle *pOurVehicle, CVehicle *pTargetVehicle, float FollowDistance);
    static Int8 FindPoliceCarMissionForWantedLevel();
    static Int8 FindPoliceBikeMissionForWantedLevel();
    static Int8 FindPoliceBoatMissionForWantedLevel();
    static Int32 FindPoliceCarSpeedForWantedLevel(CVehicle *pVehicle);
    static void MellowOutChaseSpeed(CVehicle *pVehicle);
    static void MellowOutChaseSpeedBoat(CVehicle *pVehicle);
    static void MakeWayForCarWithSiren(CVehicle *pVehicleWithSiren);
};
