// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "../Core/dma.h"

class CAESound;
class CPhysical;
class CVector;

class CAEDoorAudioEntity : public CAEAudioEntity
{
    UInt32 m_nLastGarageDoorEventTimeMs;
    UInt32 m_nLastEntryExitDoorEventTimeMs;
    float m_fDoorTurnSpeedLastFrame;
public:
    CAEDoorAudioEntity()
    {
        m_nLastGarageDoorEventTimeMs = 0;
        m_nLastEntryExitDoorEventTimeMs = 0;
        m_fDoorTurnSpeedLastFrame = 0.0f;
    }
    ~CAEDoorAudioEntity() {}
    static void StaticInitialise();
    void Reset();
    void AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition, float fVolumeOffsetdB, float fFrequencyScaling);
    void AddAudioEvent(tAudioEvent AudioEvent, CPhysical *pPhysical);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);
private:
    void PlayDoorSound(short SoundID, tAudioEvent AudioEvent, CVector &vPosition, float fVolumeOffsetdB,
                       float fFrequencyScaling);
};
