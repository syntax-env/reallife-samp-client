#pragma once

#include "../Audio/AEWaterCannonAudioEntity.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"

// Names ours, not the original's (unconfirmed)
#define NUM_WATERCANNON_POINTS 32  // a cannon's jet: a ring buffer of drops
#define NUM_WATERCANNONS 3

class CWaterCannon
{
public:
    UInt32 ID;
    Int16 PointClosestToOrigin;
    UInt32 LastTimeElementStored;
    CVector aPoints[NUM_WATERCANNON_POINTS];
    CVector aSpeed[NUM_WATERCANNON_POINTS];
    bool aPointsUsed[NUM_WATERCANNON_POINTS];
    CAEWaterCannonAudioEntity m_AEWaterCannonAudioEntity;
    void Init();
    void Update_OncePerFrame(Int16 StreamNumber);
    void Update_NewInput(CVector *pCoors, CVector *pSpeed);
    void Render();
    void PushPeds();
};

class CWaterCannons
{
public:
    static CWaterCannon aCannons[NUM_WATERCANNONS];
    static void Init();
    static void UpdateOne(UInt32 ID, CVector *pCoors, CVector *pSpeed);
    static void Update();
    static void Render();
};
