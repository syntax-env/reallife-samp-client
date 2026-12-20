#include "pedplacement.h"
#include "Ped.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Vehicles/Vehicle.h"

static CColPoint aTempPedColPts[32];

bool CPedPlacement::IsPositionClearForPed(const CVector &vPos, float fRange, int MaxNum,
                                          CEntity **pKindaCollidingObjects, bool8 considerVehicles, bool8 considerPeds,
                                          bool8 considerObjects)
{
    Int16 NumObjectsInRange;

    // -1 picks the default
    if (fRange == -1.0f)
        fRange = 0.75f;
    if (MaxNum == -1)
        MaxNum = 2;

    CWorld::FindObjectsKindaColliding(vPos, fRange, true, &NumObjectsInRange, MaxNum, pKindaCollidingObjects, false,
                                      considerVehicles, considerPeds, considerObjects, false);
    if (NumObjectsInRange == 0)
        return true;

    return false;
}

CEntity *CPedPlacement::IsPositionClearOfCars(const CVector *pCoors)
{
    return CWorld::TestSphereAgainstWorld(*pCoors, 0.25f, NULL, false, true, false, false, false, false);
}

CEntity *CPedPlacement::IsPositionClearOfCars(const CPed *pPed)
{
    CEntity *p =
        CWorld::TestSphereAgainstWorld(pPed->GetPosition(), 0.25f, NULL, false, true, false, false, false, false);
    if (p)
    {
        CVehicle *pVehicle = (CVehicle *)p;

        // the sphere test is enough for an ordinary car; anything else, or a big car, must also really collide with
        // the ped's col model
        if (pVehicle->GetVehicleType() != VEHICLE_TYPE_CAR)
        {
            if (CCollision::ProcessColModels(pPed->GetMatrix(), CModelInfo::GetColModel(pPed->GetModelIndex()),
                                             pVehicle->GetMatrix(), CModelInfo::GetColModel(pVehicle->m_nModelIndex),
                                             aTempPedColPts, NULL, NULL, false) == 0)
                return NULL;
            else
                return p;
        }
        else if (pVehicle->m_nVehicleFlags.bIsBig)
        {
            if (CCollision::ProcessColModels(pPed->GetMatrix(), CModelInfo::GetColModel(pPed->GetModelIndex()),
                                             pVehicle->GetMatrix(), CModelInfo::GetColModel(pVehicle->m_nModelIndex),
                                             aTempPedColPts, NULL, NULL, false) == 0)
                p = NULL;
        }
    }

    return p;
}

bool CPedPlacement::FindZCoorForPed(CVector *pCoors)
{
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector vecLineStart, vecLineEnd;
    float Z1, Z2, MaxZ;

    vecLineStart = *pCoors + CVector(0.0f, 0.0f, 0.5f);

    Z1 = -100.0f;
    if (CWorld::ProcessVerticalLine(vecLineStart, pCoors->z - 100.0f, TestColPoint, TestEntity, true, true, false,
                                    false, true, false, NULL))
        Z1 = TestColPoint.GetPosition().z;

    // a second probe just beside the first; the ped stands on the higher hit
    vecLineStart.x += 0.1f;
    vecLineStart.y += 0.1f;

    Z2 = -100.0f;
    if (CWorld::ProcessVerticalLine(vecLineStart, pCoors->z - 100.0f, TestColPoint, TestEntity, true, true, false,
                                    false, true, false, NULL))
        Z2 = TestColPoint.GetPosition().z;

    MaxZ = MAX(Z1, Z2);

    if (MaxZ > -99.0f)
    {
        pCoors->z = MaxZ + 1.0f;
        return true;
    }

    return false;
}
