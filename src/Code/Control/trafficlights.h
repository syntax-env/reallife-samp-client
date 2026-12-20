// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

class CEntity;
class CVehicle;

// Names ours, not the original's (unconfirmed). Phase values use the divided timer, not milliseconds. Defines, not
// an enum: the original unit's DWARF has no enum for them.
#define CYCLE_TIMER_DIVISOR 2
#define CYCLE_LENGTH 16384
#define CARS1_GREEN_END 5000
#define CARS1_YELLOW_END 6000
#define CARS2_GREEN_END 11000
#define CARS2_YELLOW_END 12000
#define PED_YELLOW_DURATION 1000
#define RIOT_BLINK_INTERVAL_MS 1024

class CTrafficLights
{
public:
    static void ScanForLightsOnMap_JustCrossings();
    static UInt8 ShouldCarStopForLight(CVehicle *pCar, bool bDontCheckLights);
    static UInt8 LightForCars1();
    static UInt8 LightForCars2();
    static UInt8 LightForCars1_Visual();
    static UInt8 LightForCars2_Visual();
    static UInt8 LightForPeds();
    static void DisplayActualLight(CEntity *pEntity);
    static bool ShouldCarStopForBridge(CVehicle *pCar);
    static Int32 FindTrafficLightTypeFromOrientation(float Orientation);
    static float FindOrientationForTrafficLightType(CEntity *pEntity);
    static Int32 FindTrafficLightType(CEntity *pEntity);
    static bool IsMITrafficLight(Int32 MI);
};
