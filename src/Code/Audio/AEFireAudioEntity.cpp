#include "AEFireAudioEntity.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AESoundManager.h"
#include "../Effects/fxSystem.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"

float gfFireFrequencyVariations[5] = {1.16f, 1.08f, 1.0f, 0.92f, 0.84f};

Int8 CAEFireAudioEntity::m_snLastFireFrequencyIndex;

void CAEFireAudioEntity::Initialise(FxSystem_c *pParent)
{
    m_pParentEffectSystem = pParent;

    m_pFireSound = NULL;
    m_pFireSound2 = NULL;
}

void CAEFireAudioEntity::Terminate()
{
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);

    m_pParentEffectSystem = NULL;
}

void CAEFireAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition)
{
    // numbers, not GameAudioEvents: the unit's DWARF has no such enum
    switch (AudioEvent)
    {
    case 137:  // AUDIO_EVENT_FIRE_HYDRANT
        if (m_pParentEffectSystem && !m_pFireSound && !m_pFireSound2)
            PlayWaterSounds(137, vPosition);
        break;
    case 138:  // AUDIO_EVENT_SMOKE_FLARE
    case 139:  // AUDIO_EVENT_TEARGAS
    case 140:  // AUDIO_EVENT_HELI_DUST
        break;
    default:
        if (m_pParentEffectSystem && !m_pFireSound)
            PlayFireSounds(AudioEvent, vPosition);
        break;
    }
}

void CAEFireAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    float fOldEmittedVolume;
    RwMatrix mFireMatrix;

    if (PlayTime > 0)
    {
        if (m_pParentEffectSystem)
        {
            m_pParentEffectSystem->GetCompositeMatrix(&mFireMatrix);
            pSound->SetPosition(CVector(*RwMatrixGetPos(&mFireMatrix)));
        }

        // the sounds' own event numbers, set by PlayFireSounds and PlayWaterSounds: 1 the thrust layer rising to its
        // target volume (the client variable), then 2 fading it out; 3 and 4 the hydrant's two sounds, faded or
        // silenced once the effect has stopped
        switch (pSound->GetAudioEvent())
        {
        case 1:
            if (pSound->GetEmittedVolume() < pSound->GetClientVariable())
            {
                fOldEmittedVolume = pSound->GetEmittedVolume();
                pSound->SetEmittedVolume(MIN(fOldEmittedVolume + 2.0f, pSound->GetClientVariable()));
            }
            else
                pSound->SetAudioEvent(2);
            break;
        case 2:
            fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume > -30.0f)
                pSound->SetEmittedVolume(fOldEmittedVolume - 0.75f);
            else
                pSound->StopSoundAndForget();
            break;
        case 4:
            if (m_pParentEffectSystem && m_pParentEffectSystem->GetPlayStatus() == FX_STOPPED)
                pSound->SetEmittedVolume(AE_VOLUME_SILENT_DB);
            break;
        case 3:
            if (m_pParentEffectSystem && m_pParentEffectSystem->GetPlayStatus() == FX_STOPPED)
            {
                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume > AE_VOLUME_SILENT_DB)
                    pSound->SetEmittedVolume(fOldEmittedVolume - 1.0f);
            }
            break;
        }
    }
    else if (PlayTime == -1)
    {
        if (m_pFireSound == pSound)
            m_pFireSound = NULL;
        else if (m_pFireSound2 == pSound)
            m_pFireSound2 = NULL;
    }
}

void CAEFireAudioEntity::PlayFireSounds(tAudioEvent AudioEvent, CVector &vPosition)
{
    Int8 FireFrequencyIndex;
    float fEventVolume;
    CAESound LocalSound;

    FireFrequencyIndex = (m_snLastFireFrequencyIndex + 1) % 5;
    m_snLastFireFrequencyIndex = FireFrequencyIndex;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_FIRE_LOOP, this, vPosition, fEventVolume, 2.0f,
                          gfFireFrequencyVariations[FireFrequencyIndex], 1.0f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    m_pFireSound = AESoundManager.RequestNewSound(&LocalSound);

    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
    {
        LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, this, vPosition,
                              fEventVolume + 3.0f - 20.0f, 2.0f, gfFireFrequencyVariations[FireFrequencyIndex] * 0.6f,
                              1.0f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
        LocalSound.SetAudioEvent(1);
        // the original adds a 0.0 here (a literal pool 0.0f in the code)
        LocalSound.SetClientVariable(fEventVolume + 3.0f + 0.0f);
        AESoundManager.RequestNewSound(&LocalSound);
    }
    else
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
}

void CAEFireAudioEntity::PlayWaterSounds(tAudioEvent AudioEvent, CVector &vPosition)
{
    float fEventVolume;
    CAESound LocalSound;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, this, vPosition, fEventVolume,
                          2.0f, 0.75f, 0.6f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    LocalSound.SetAudioEvent(3);
    // 0x3d75c290, one ulp above 0.06f
    LocalSound.SetFrequencyVariance(0.060000002f);
    m_pFireSound = AESoundManager.RequestNewSound(&LocalSound);

    LocalSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this, vPosition,
                          fEventVolume + 20.0f, 2.0f, 1.78f, 0.6f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    LocalSound.SetFrequencyVariance(0.060000002f);
    LocalSound.SetAudioEvent(4);
    m_pFireSound2 = AESoundManager.RequestNewSound(&LocalSound);
}
