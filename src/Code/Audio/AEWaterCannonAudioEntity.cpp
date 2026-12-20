#include "AEWaterCannonAudioEntity.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AESoundManager.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "../Renderer/watercannon.h"

void CAEWaterCannonAudioEntity::Initialise(CWaterCannon *pWaterCannon)
{
    m_pGameEntity = (CEntity *)pWaterCannon;

    ClearSplashInfo();

    m_bInitialised = true;
}

void CAEWaterCannonAudioEntity::Terminate()
{
    Int16 i;

    for (i = 0; i < AE_WATER_CANNON_MAX; i++)
        UpdateGenericWaterCannonSound(false, i, -1, -1, 1.0f, AE_VOLUME_SILENT_DB, m_vSplashPosition, 1.0f);
}

void CAEWaterCannonAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition)
{
}

void CAEWaterCannonAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    Int16 i;

    if (PlayTime == -1)
    {
        for (i = 0; i < AE_WATER_CANNON_MAX; i++)
        {
            if (m_WaterCannonSounds[i].SoundPtr == pSound)
                m_WaterCannonSounds[i].SoundPtr = NULL;
        }
    }
}

void CAEWaterCannonAudioEntity::Service()
{
    Bool8 bSquirt = FALSE;
    CWaterCannon *pWaterCannon = (CWaterCannon *)m_pGameEntity;

    if (!m_bInitialised)
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        return;
    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        return;

    // squirting while the cannon has an ID and its point nearest the origin is in use
    if (pWaterCannon->aPointsUsed[pWaterCannon->PointClosestToOrigin] && pWaterCannon->ID)
        bSquirt = TRUE;

    UpdateGenericWaterCannonSound(bSquirt, AE_WATER_CANNON_SQUIRT_1, SND_BANK_SLOT_FRONTEND_GAME,
                                  SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, 1.78f, 6.0f,
                                  pWaterCannon->aPoints[pWaterCannon->PointClosestToOrigin], 2.0f);
    UpdateGenericWaterCannonSound(bSquirt, AE_WATER_CANNON_SQUIRT_2, SND_BANK_SLOT_COLLISIONS,
                                  SND_GENRL_COLLISIONS_WATER_LOOP, 0.5f, -9.0f,
                                  pWaterCannon->aPoints[pWaterCannon->PointClosestToOrigin], 2.0f);
    UpdateGenericWaterCannonSound(m_bCurrentlySplashing, AE_WATER_CANNON_SPLASH_1, SND_BANK_SLOT_COLLISIONS,
                                  SND_GENRL_COLLISIONS_WATER_LOOP, 1.0f, -3.0f, m_vSplashPosition, 2.0f);
    UpdateGenericWaterCannonSound(m_bCurrentlySplashing, AE_WATER_CANNON_SPLASH_2, SND_BANK_SLOT_COLLISIONS,
                                  SND_GENRL_COLLISIONS_WATER_LOOP, 0.5f, -9.0f, m_vSplashPosition, 2.0f);
}

void CAEWaterCannonAudioEntity::ClearSplashInfo()
{
    m_bCurrentlySplashing = false;
    m_vSplashPosition = CVector(0.0f, 0.0f, 0.0f);
    m_fSplashStrength = 0.0f;
}

void CAEWaterCannonAudioEntity::SetSplashInfo(CVector vPosition, float fStrength)
{
    m_bCurrentlySplashing = true;
    m_vSplashPosition = vPosition;
    m_fSplashStrength = fStrength;
}

void CAEWaterCannonAudioEntity::UpdateGenericWaterCannonSound(Bool8 bPlaying, Int16 SoundType, Int16 SlotID,
                                                              Int16 SoundID, float fFrequency, float fVolume,
                                                              CVector vPosition, float fRollOff)
{
    if (bPlaying)
    {
        if (m_WaterCannonSounds[SoundType].SoundPtr == NULL)
        {
            ScratchSound.Initialise(SlotID, SoundID, this, vPosition, fVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            ScratchSound.SetEmittedVolume(fVolume);
            ScratchSound.SetRollOffFactor(fRollOff);
            ScratchSound.SetRelativeFrequency(fFrequency);
            ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            m_WaterCannonSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
        }
        else
        {
            m_WaterCannonSounds[SoundType].SoundPtr->SetEmittedVolume(fVolume);
            m_WaterCannonSounds[SoundType].SoundPtr->SetRelativeFrequency(fFrequency);
            m_WaterCannonSounds[SoundType].SoundPtr->SetPosition(vPosition);
        }
    }
    else
    {
        if (m_WaterCannonSounds[SoundType].SoundPtr)
            m_WaterCannonSounds[SoundType].SoundPtr->StopSound();
    }
}
