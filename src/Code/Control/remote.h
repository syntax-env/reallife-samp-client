#pragma once

#include "../Core/Endianness.h"

class CVehicle;

class CRemote
{
public:
    static void GivePlayerRemoteControlledCar(float CoorX, float CoorY, float CoorZ, float Orientation,
                                              uint16 nModelIndex);
    static void TakeRemoteControlledCarFromPlayer(bool bCreateExplosion);
    static void TakeRemoteControlOfCar(CVehicle *pVehicle);
};
