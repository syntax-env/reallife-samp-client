#include "AEExplosionAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioEnvironment.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"

float gfExplosionFrequencyVariations[3] = {1.12f, 1.0f, 0.88f};

void CAEExplosionAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition, float fVolumeOffsetdB)
{
    Int8 ExplosionFrequencyIndex;
    float fEventVolume, fDistance, fNormalisedDistance, fDistVolume;
    float fFrequencyScalingFactorL, fFrequencyScalingFactorR;
    CVector vRelativePosition;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);
    CAESound LocalSound;

    if (AudioEvent == AUDIO_EVENT_EXPLOSION)
    {
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS))
        {
            fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

            ExplosionFrequencyIndex = (m_nLastExplosionFrequencyIndex + 1) % 3;
            m_nLastExplosionFrequencyIndex = ExplosionFrequencyIndex;

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this, vPosition, fEventVolume,
                                  2.0f, gfExplosionFrequencyVariations[ExplosionFrequencyIndex], 1.0f, 0,
                                  SOUND_REQUEST_UPDATES, 0.06f, 0);
            AESoundManager.RequestNewSound(&LocalSound);

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_MAIN_L, this, vPosition, fEventVolume,
                                  4.0f, gfExplosionFrequencyVariations[ExplosionFrequencyIndex], 1.0f, 0,
                                  SOUND_REQUEST_UPDATES, 0.06f, 0);
            AESoundManager.RequestNewSound(&LocalSound);

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_LOWBEE_L, this, vPosition,
                                  fEventVolume, 7.5f, gfExplosionFrequencyVariations[ExplosionFrequencyIndex], 1.0f, 0,
                                  SOUND_REQUEST_UPDATES, 0.06f, 0);
            AESoundManager.RequestNewSound(&LocalSound);

            CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, &vPosition);
            fDistance = vRelativePosition.Magnitude();
            fNormalisedDistance = fDistance / 12.0f;
            fDistVolume = fEventVolume + CAEAudioEnvironment::GetDistanceAttenuation(fNormalisedDistance);

            if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                fFrequencyScalingFactorL = gfExplosionFrequencyVariations[ExplosionFrequencyIndex] * 1.18921f;
                fFrequencyScalingFactorR = gfExplosionFrequencyVariations[ExplosionFrequencyIndex];
            }
            else
            {
                fFrequencyScalingFactorL = gfExplosionFrequencyVariations[ExplosionFrequencyIndex];
                fFrequencyScalingFactorR = gfExplosionFrequencyVariations[ExplosionFrequencyIndex] * 1.18921f;
            }

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this, vLeft,
                                  fDistVolume - 3.0f, 12.0f, fFrequencyScalingFactorL, 1.0f, 0,
                                  SOUND_FRONT_END | SOUND_REQUEST_UPDATES | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT, 0.0f,
                                  0);
            AESoundManager.RequestNewSound(&LocalSound);

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this, vRight,
                                  fDistVolume - 3.0f, 12.0f, fFrequencyScalingFactorR, 1.0f, 0,
                                  SOUND_FRONT_END | SOUND_REQUEST_UPDATES | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT, 0.0f,
                                  0);
            AESoundManager.RequestNewSound(&LocalSound);
        }
        else
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
    }
}

void CAEExplosionAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    float fOldEmittedVolume;

    if (PlayTime > 0)
    {
        fOldEmittedVolume = pSound->GetEmittedVolume();
        if (fOldEmittedVolume > 0.0f)
            pSound->SetEmittedVolume(MAX(fOldEmittedVolume - 1.0f, 0.0f));
    }
}
