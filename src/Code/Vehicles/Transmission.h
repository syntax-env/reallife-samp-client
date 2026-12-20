#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"

typedef struct
{
    float fMaxVelocity;
    float fChangeUpVelocity;
    float fChangeDownVelocity;
} tGearRatio;

class cTransmission
{
    tGearRatio m_GearRatio[6];
public:
    char m_nDriveType;
    char m_nEngineType;
    uint8 m_nNumberOfGears;
    uint32 m_nFlags;
    float m_fEngineAcceleration;
    float m_fEngineInertia;
    float m_fMaxVelocity;
    float m_fMaxFlatVelocity;
    float m_fMaxReverseVelocity;
    float m_fVelocity;
    cTransmission();
    void InitGearRatios();
    float CalculateDriveAcceleration(const float &fThrottleSetting, uint8 &nCurrentGear, float &fGearChangeCount,
                                     const float &v, float *pEngineRevs, float *pEngineForce,
                                     uint8 nDriveWheelsOnGround, uint8 nFasterCheat);
    void CalculateGearForSimpleCar(float CurrentVel, uint8 &nCurrentGear);
    float GetGearMaxVel(uint8 Gear) { return m_GearRatio[Gear].fMaxVelocity; }
    float GetGearChangeUpVel(uint8 Gear) { return m_GearRatio[Gear].fChangeUpVelocity; }
    float GetGearChangeDownVel(uint8 Gear) { return m_GearRatio[Gear].fChangeDownVelocity; }
    void DisplayGearRatios();
};
