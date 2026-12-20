// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "../Core/dma.h"

class CAESound;
class CAETwinLoopSoundEntity;

class CAEWeatherAudioEntity : public CAEAudioEntity
{
public:
    static float m_sfRainVolume;
private:
    Int8 m_nLastThunderFrequencyIndex;
    static Int16 m_snLastRainDropSoundID;
    static CAETwinLoopSoundEntity m_sRainSoundL;
    static CAETwinLoopSoundEntity m_sRainSoundR;
public:
    CAEWeatherAudioEntity() { m_nLastThunderFrequencyIndex = 0; }
    static void StaticInitialise();
    static void StaticReset();
    void Service();
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);
    void AddAudioEvent(tAudioEvent AudioEvent);
};
