// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CAESound;
class CVector;
class CWaterCannon;

typedef struct
{
    CAESound *SoundPtr;
} tWaterCannonSound;

// the water cannon's sounds (m_WaterCannonSounds' index): from the DWARF, an anonymous enum
// (AEWaterCannonAudioEntity.h:26)
enum
{
    AE_WATER_CANNON_SQUIRT_1,
    AE_WATER_CANNON_SQUIRT_2,
    AE_WATER_CANNON_SPLASH_1,
    AE_WATER_CANNON_SPLASH_2,
    AE_WATER_CANNON_MAX,
};

class CAEWaterCannonAudioEntity : public CAEAudioEntity
{
    Bool8 m_bInitialised;
    Bool8 m_bCurrentlySplashing;
    CVector m_vSplashPosition;
    float m_fSplashStrength;
    tWaterCannonSound m_WaterCannonSounds[4];
public:
    CAEWaterCannonAudioEntity() { m_bInitialised = false; }
    ~CAEWaterCannonAudioEntity() { Terminate(); }
    static void StaticInitialise();
    void Initialise(CWaterCannon *pWaterCannon);
    void Terminate();
    void AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);
    void Service();
    void SetSplashInfo(CVector vPosition, float fStrength);
    void ClearSplashInfo();
private:
    void UpdateGenericWaterCannonSound(Bool8 bPlaying, Int16 SoundType, Int16 SlotID, Int16 SoundID, float fFrequency,
                                       float fVolume, CVector vPosition, float fRollOff);
};
