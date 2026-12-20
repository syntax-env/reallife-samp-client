// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "../Core/dma.h"

class CAESound;
class CVector;
class FxSystem_c;

class CAEFireAudioEntity : public CAEAudioEntity
{
    static Int8 m_snLastFireFrequencyIndex;
    CAESound *m_pFireSound;
    CAESound *m_pFireSound2;
    FxSystem_c *m_pParentEffectSystem;
public:
    // Inline (no out-of-line copy; the bodies are from FxSystem_c's constructor and destructor)
    CAEFireAudioEntity() { m_pParentEffectSystem = NULL; }
    ~CAEFireAudioEntity() {}
    static void StaticInitialise();
    void Initialise(FxSystem_c *pParent);
    void Terminate();
    void AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);
private:
    void PlayFireSounds(tAudioEvent AudioEvent, CVector &vPosition);
    void PlayWaterSounds(tAudioEvent AudioEvent, CVector &vPosition);
};
