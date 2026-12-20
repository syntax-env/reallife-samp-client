// The bridges were stubbed out on Android.
#include "bridge.h"

UInt32 CBridge::TimeOfBridgeBecomingOperational;
Int32 CBridge::State;
Int32 CBridge::OldState;
float CBridge::OldLift;
CEntity *CBridge::pLiftPart;
CEntity *CBridge::pLiftRoad;
CEntity *CBridge::pWeight;
float CBridge::DefaultZLiftPart;
float CBridge::DefaultZLiftRoad;
float CBridge::DefaultZLiftWeight;

void CBridge::Init()
{
}

void CBridge::Update()
{
}

bool CBridge::ShouldLightsBeFlashing()
{
    return false;
}

void CBridge::FindBridgeEntities()
{
}

bool CBridge::ThisIsABridgeObjectMovingUp(UInt32 MI)
{
    return false;
}
