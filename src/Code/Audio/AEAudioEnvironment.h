#pragma once

#include "../Core/dma.h"

class CPlaceable;
class CVector;

enum eReverbEnvironments
{
    AE_ENVIRONMENT_GENERIC,
    AE_ENVIRONMENT_PADDEDCELL,
    AE_ENVIRONMENT_ROOM,
    AE_ENVIRONMENT_BATHROOM,
    AE_ENVIRONMENT_LIVINGROOM,
    AE_ENVIRONMENT_STONEROOM,
    AE_ENVIRONMENT_AUDITORIUM,
    AE_ENVIRONMENT_CONCERTHALL,
    AE_ENVIRONMENT_CAVE,
    AE_ENVIRONMENT_ARENA,
    AE_ENVIRONMENT_HANGAR,
    AE_ENVIRONMENT_CARPETEDHALLWAY,
    AE_ENVIRONMENT_HALLWAY,
    AE_ENVIRONMENT_STONECORRIDOR,
    AE_ENVIRONMENT_ALLEY,
    AE_ENVIRONMENT_FOREST,
    AE_ENVIRONMENT_CITY,
    AE_ENVIRONMENT_MOUNTAINS,
    AE_ENVIRONMENT_QUARRY,
    AE_ENVIRONMENT_PLAIN,
    AE_ENVIRONMENT_PARKINGLOT,
    AE_ENVIRONMENT_SEWERPIPE,
    AE_ENVIRONMENT_UNDERWATER,
    AE_ENVIRONMENT_NOREVERB,
};

class CAEAudioEnvironment
{
public:
    CAEAudioEnvironment();
    ~CAEAudioEnvironment();
    static float GetDopplerRelativeFrequency(float fOldDistance, float fNewDistance, UInt32 TimeOldDistanceUpdated,
                                             UInt32 TimeNewDistanceUpdated, float fDopplerScale);
    static void GetPositionRelativeToCamera(CVector *pRelativePosition, CVector *pOriginalPosition);
    static void GetPositionRelativeToCamera(CVector *pRelativePosition, CPlaceable *pPlaceableObject);
    static float GetDistanceAttenuation(float fDistance);
    static float GetDirectionalMikeAttenuation(const CVector &RelativePosition);
    static void GetReverbEnvironmentAndDepth(Int8 *pEnvironment, Int32 *pDepth);
};
