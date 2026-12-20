// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

class CCrane;
class CEntity;
class CVehicle;

class CCranes
{
public:
    static CCrane aCranes[8];
    static Int32 NumCranes;
    static Int32 CarsCollectedMilitaryCrane;

    static void InitCranes();
    static void AddThisOneCrane(CEntity *);
    static void UpdateCranes();
    static void ActivateCrane(float, float, float, float, float, float, float, float, bool, bool, float, float);
    static void DeActivateCrane(float, float);
    static UInt8 FindNumCarsDroppedOff(float, float);
    static bool DoesMilitaryCraneHaveThisOneAlready(UInt32);
    static bool RegisterCarForMilitaryCrane(UInt32);
    static bool HaveAllCarsBeenCollectedByMilitaryCrane();
    static bool IsThisCarPickedUp(float CoorX, float CoorY, CVehicle *pVehicle);
    static bool IsThisCarBeingCarriedByAnyCrane(CVehicle *pVehicle);
    static bool IsThisCarBeingTargettedByAnyCrane(CVehicle *pVehicle);
    static void Save(UInt8 *BufferPointer, UInt32 *BufferSize);
};

void CranesLoad(UInt8 *BufferPointer, UInt32 BufferSize);
