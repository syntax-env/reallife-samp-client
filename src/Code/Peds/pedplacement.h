#pragma once

#include "../Core/dma.h"

class CEntity;
class CPed;
class CVector;

class CPedPlacement
{
public:
    static bool IsPositionClearForPed(const CVector &vPos, float fRange, int MaxNum, CEntity **pKindaCollidingObjects,
                                      bool8 considerVehicles, bool8 considerPeds, bool8 considerObjects);
    static CEntity *IsPositionClearOfCars(const CVector *pCoors);
    static CEntity *IsPositionClearOfCars(const CPed *pPed);
    static bool FindZCoorForPed(CVector *pCoors);
};
