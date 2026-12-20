// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"

class CPhysical;
class CVehicle;

typedef enum
{
    HIGH_N_DRY,
    IN_WATER,
    SUBMERGED,
} tWaterLevel;

class cBuoyancy
{
    CVector Pos;
    CMatrix mat;
    CPhysical *pObject;
    CVector ShipPos;
    float fWaterLevel;
    float fWaveOffset;
    float BuoyancyConstant;
    CVector MaxLimits;
    CVector MinLimits;
    float count;
    CVector SeaVector;
    bool bBuoyancyCalcValid;
    float xstep;
    float ystep;
    float zstep;
    float xsc;
    float ysc;
    float zsc;
    float CalcSubsample;
    bool bUpsideDown;
    bool bSkipping;
    bool bIsBoat;

public:
    float VolumeUnderWater;
    CVector CentreOfBuoyancy;

private:
    void PreCalcSetup(CPhysical *pPhysical, float fBouyConst);
    bool CalcBuoyancyForce(CPhysical *pPhysical, CVector *pCentreOfBuoyancy, CVector *pBuoyancyForce);
    void FindWaterLevel(const CVector &ShipPos, CVector *pWaterLevelLocation, tWaterLevel *pWaterLevelStatus);
    void SimpleCalcBuoyancy(CPhysical *pPhysical);
    float SimpleSumBuoyancyData(CVector &WaterLevelLocation, tWaterLevel WaterLevelStatus);
    void AddSplashParticles(CPhysical *pPhysical, CVector pos1, CVector pos2, CVector normal, bool8 isPed);
    void FindWaterLevelNorm(const CVector &ShipPos, CVector *pWaterLevelLocation, tWaterLevel *pWaterLevelStatus,
                            CVector *pVecNormal);

public:
    bool ProcessBuoyancy(CPhysical *pPhysical, float fBouyConst, CVector *pCentreOfBuoyancy, CVector *pBuoyancyForce);
    bool ProcessBuoyancyBoat(CVehicle *pVehicle, float fBouyConst, CVector *pCentreOfBuoyancy, CVector *pBuoyancyForce,
                             bool bCollidingWithMap);
    float GetWaterLevel() { return fWaterLevel; }
    void GenerateWaves();
    bool IsSkipping();
};

// defined in Floater.cpp
extern "C" cBuoyancy mod_Buoyancy;
