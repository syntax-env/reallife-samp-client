#include "AEDoorAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AESoundManager.h"
#include "../Core/Physical.h"
#include "../Core/Timer.h"
#include "../Maths/Vector.h"

void CAEDoorAudioEntity::Reset()
{
    m_nLastGarageDoorEventTimeMs = 0;
    m_nLastEntryExitDoorEventTimeMs = 0;

    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
}

void CAEDoorAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition, float fVolumeOffsetdB,
                                       float fFrequencyScaling)
{
    UInt32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    // a garage door moving plays the loop, with the limit clunk first when it starts from rest (no garage event for
    // 300 ms); reaching its limit stops the loop with the clunk
    switch (AudioEvent)
    {
    case AUDIO_EVENT_GARAGE_DOOR_OPENING:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_OPENING, this))
        {
            AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);

            if (CurrentTimeMs > m_nLastGarageDoorEventTimeMs + 300)
                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AUDIO_EVENT_GARAGE_DOOR_OPENING, vPosition,
                              fVolumeOffsetdB, 0.79f);

            PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LOOP, AUDIO_EVENT_GARAGE_DOOR_OPENING, vPosition, fVolumeOffsetdB,
                          fFrequencyScaling);
        }
        m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
        break;
    case AUDIO_EVENT_GARAGE_DOOR_OPENED:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_OPENED, this))
        {
            if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_OPENING, this))
            {
                AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AUDIO_EVENT_GARAGE_DOOR_OPENED, vPosition,
                              fVolumeOffsetdB, 1.0f);
            }
        }
        m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
        break;
    case AUDIO_EVENT_GARAGE_DOOR_CLOSING:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_CLOSING, this))
        {
            if (CurrentTimeMs > m_nLastGarageDoorEventTimeMs + 300)
                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AUDIO_EVENT_GARAGE_DOOR_CLOSING, vPosition,
                              fVolumeOffsetdB, 1.0f);

            PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LOOP, AUDIO_EVENT_GARAGE_DOOR_CLOSING, vPosition, fVolumeOffsetdB,
                          fFrequencyScaling);
        }
        m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
        break;
    case AUDIO_EVENT_GARAGE_DOOR_CLOSED:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_CLOSED, this))
        {
            if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_CLOSING, this))
            {
                AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AUDIO_EVENT_GARAGE_DOOR_CLOSED, vPosition,
                              fVolumeOffsetdB, 0.79f);
            }
        }
        m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
        break;
    }
}

void CAEDoorAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CPhysical *pPhysical)
{
    UInt32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    if (AudioEvent == AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING)
    {
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING, this) &&
            CurrentTimeMs > m_nLastEntryExitDoorEventTimeMs + 4000)
        {
            PlayDoorSound(SND_GENRL_DOORS_DOOR_OPEN, AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING, pPhysical->GetPosition(), 0.0f,
                          1.0f);

            m_nLastEntryExitDoorEventTimeMs = CurrentTimeMs;
        }
    }
}

void CAEDoorAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    UInt32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    // a garage door loop that no event has kept going for 10 s finishes as if the door had reached its limit
    if (PlayTime > 0)
    {
        switch (pSound->GetAudioEvent())
        {
        case AUDIO_EVENT_GARAGE_DOOR_OPENING:
            if (CurrentTimeMs > m_nLastGarageDoorEventTimeMs + 10000)
            {
                AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, *pSound->GetpPosition(), 0.0f, 1.0f);
                pSound->StopSoundAndForget();
            }
            else if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_OPENED, this))
                pSound->StopSoundAndForget();
            break;
        case AUDIO_EVENT_GARAGE_DOOR_CLOSING:
            if (CurrentTimeMs > m_nLastGarageDoorEventTimeMs + 10000)
            {
                AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSED, *pSound->GetpPosition(), 0.0f, 1.0f);
                pSound->StopSoundAndForget();
            }
            else if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_CLOSED, this))
                pSound->StopSoundAndForget();
            break;
        }
    }
}

void CAEDoorAudioEntity::PlayDoorSound(short SoundID, tAudioEvent AudioEvent, CVector &vPosition, float fVolumeOffsetdB,
                                       float fFrequencyScaling)
{
    Bool8 bFrontend;
    float fEventVolume;
    CVector vSoundPosition;
    CAESound LocalSound;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    if (vPosition == CVector(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION) || vPosition == CVector(0.0f, 0.0f, 0.0f))
    {
        bFrontend = true;
        vSoundPosition = CVector(0.0f, 1.0f, 0.0f);
    }
    else
    {
        bFrontend = false;
        vSoundPosition = vPosition;
    }

    LocalSound.Initialise(SND_BANK_SLOT_DOORS, SoundID, this, vSoundPosition, fEventVolume, 2.0f, fFrequencyScaling,
                          1.0f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    LocalSound.SetIndividualEnvironment(SOUND_FRONT_END, bFrontend);
    LocalSound.SetAudioEvent(AudioEvent);
    AESoundManager.RequestNewSound(&LocalSound);
}
