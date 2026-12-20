#include "AEScriptAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "PC/ScriptAudioEvents.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AEAmbienceTrackManager.h"
#include "AudioTracks.h"
#include "AEVehicleAudioEntity.h"
#include "AudioEngine.h"
#include "../Core/Physical.h"
#include "../Maths/Maths.h"
#include "../Core/Timer.h"
#include "../Core/localisation.h"
#include "../Peds/Ped.h"

// name ours, not the original's (unconfirmed)
#define AE_MISSION_ENVELOPE_FADE_IN 1.0f  // m_fMissionSoundEnvelopePhase: the gym loop fades in
#define AE_MISSION_ENVELOPE_FADE_OUT 2.0f  // m_fMissionSoundEnvelopePhase: it fades out and stops
#define AE_GYM_LOOP_FADE_DB 18.0f  // the gym loops start this far below their volume and fade out to it

void CAEScriptAudioEntity::Reset()
{
    for (int i = 0; i < 4; i++)
        ClearMissionAudio(i);

    m_bInACrane = false;
    m_bMiniGameOneShotTriggered = false;
    m_pCrane = NULL;

    m_fMissionSoundEnvelopePhase = AE_MISSION_ENVELOPE_FADE_OUT;
}

void CAEScriptAudioEntity::ClearMissionAudio(UInt8 Slot)
{
    if (Slot < 4)
    {
        AESoundManager.CancelSoundsInBankSlot(Slot + SND_BANK_SLOT_MISSION1, true);
        m_MissionSlotSettings[Slot].pAttachedPhysical = NULL;
        m_MissionSlotSettings[Slot].pSound = NULL;
        m_MissionSlotSettings[Slot].vAudioPosition = CVector(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION);
    }
}

void CAEScriptAudioEntity::Service()
{
    CVector vNull(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION);

    if (m_pCrane && !AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(SOUND_CRANE_ENTER, this))
        PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P, SND_GENRL_CRANE_P_CRANE_ENGINE,
                               SOUND_CRANE_ENTER, vNull, m_pCrane, 0.0f, 1.0f, 0, 2.5f);
}

void CAEScriptAudioEntity::PlayResidentSoundEvent(Int16 BankSlotID, Int16 BankID, Int16 SoundID, UInt16 Event,
                                                  CVector &vPosition, CPhysical *pPhysical, float fVolumeOffsetdB,
                                                  float fFrequencyScaling, Int16 StartPercentage, float fRolloff)
{
    Bool8 bFrontend;
    float fEventVolume;
    CVector vSoundPosition;

    if (!AEAudioHardware.IsSoundBankLoaded(BankID, BankSlotID))
        return;

    fEventVolume = m_pAudioEventVolumes[Event] + fVolumeOffsetdB;

    if (pPhysical)
    {
        vSoundPosition = pPhysical->GetPosition();
        bFrontend = false;
    }
    else if (vPosition == CVector(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION) ||
             vPosition == CVector(0.0f, 0.0f, 0.0f))
    {
        vSoundPosition = CVector(0.0f, 1.0f, 0.0f);
        bFrontend = true;
    }
    else
    {
        vSoundPosition = vPosition;
        bFrontend = false;
    }

    ScratchSound.Initialise(BankSlotID, SoundID, this, vSoundPosition, fEventVolume, fRolloff, fFrequencyScaling, 1.0f,
                            0, 0, 0.0f, 0);
    ScratchSound.SetPlayTime(StartPercentage);
    ScratchSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE);
    ScratchSound.SetIndividualEnvironment(SOUND_FRONT_END, bFrontend);

    if (pPhysical)
    {
        ScratchSound.SetIndividualEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, true);
        ScratchSound.RegisterWithPhysicalEntity(pPhysical);
    }

    ScratchSound.SetAudioEvent(Event);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEScriptAudioEntity::AddAudioEvent(tAudioEvent AudioEvent)
{
}

void CAEScriptAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    Int32 CurrentTimeMs;
    float fEventVolume, fOldEmittedVolume, fOldFrequencyScaling;
    CVector vNull(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION);

    if (!pSound)
        return;

    for (int i = 0; i < 4; i++)
    {
        if (pSound == m_MissionSlotSettings[i].pSound)
        {
            if (PlayTime == -1)
            {
                m_MissionSlotSettings[i].pSound = NULL;
                return;
            }

            if (m_MissionSlotSettings[i].pAttachedPhysical)
                pSound->SetPosition(m_MissionSlotSettings[i].pAttachedPhysical->GetPosition());
        }
        else
        {
            CurrentTimeMs = CTimer::GetTimeInMilliseconds();

            switch (pSound->GetAudioEvent())
            {
            case SOUND_DUAL_THRUST:
            case SOUND_BEE_BUZZ:
            case SOUND_TEMPEST_SHIELD_GLOW:
                if (CurrentTimeMs > m_nLastMiniGameLoopTriggerTimeMs + 300)
                {
                    pSound->StopSoundAndForget();
                    m_nLastMiniGameLoopTriggerTimeMs = 0;
                }
                break;
            case SOUND_ROULETTE_SPIN:
                if (CurrentTimeMs > m_nLastMiniGameLoopTriggerTimeMs + 4500)
                {
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume > -40.0f)
                        pSound->SetEmittedVolume(fOldEmittedVolume - 0.1f);
                    else
                    {
                        pSound->StopSoundAndForget();
                        m_nLastMiniGameLoopTriggerTimeMs = 0;
                    }

                    fOldFrequencyScaling = pSound->GetRelativeFrequency();
                    if (fOldFrequencyScaling > 0.0f)
                        pSound->SetRelativeFrequency(MAX(fOldFrequencyScaling - 0.001f, 0.0f));
                }

                if (CurrentTimeMs > m_nLastMiniGameLoopTriggerTimeMs + 4800 && !m_bMiniGameOneShotTriggered)
                {
                    PlayMissionBankSound(
                        SOUND_ROULETTE_BALL_BOUNCING, vNull, NULL,
                        CAEAudioUtility::GetRandomNumberInRange(SND_SCRIPT_ROULETTE__ROULETTE_BALL_BOUNCE1,
                                                                SND_SCRIPT_ROULETTE__ROULETTE_BALL_BOUNCE3),
                        3, false, 0.0f, 2.0f, 1.0f);
                    m_bMiniGameOneShotTriggered = true;
                }
                break;
            case AUDIO_EVENT_CRANE_WINCH_MOVE:
                if (CurrentTimeMs > m_nLastMiniGameLoopTriggerTimeMs + 300)
                {
                    pSound->StopSoundAndForget();
                    m_nLastMiniGameLoopTriggerTimeMs = 0;
                    PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P,
                                           SND_GENRL_CRANE_P_CRANE_LIMIT, SOUND_CRANE_MOVE_STOP,
                                           *pSound->GetpPosition(), (CPhysical *)pSound->GetpPhysicalEntity(), -12.0f,
                                           1.0f, 0, 2.5f);
                }
                else
                {
                    pSound->SetEmittedVolume(m_fCraneVolume);
                    pSound->SetRelativeFrequency(m_fCraneFrequencyScaling);
                }
                break;
            case SOUND_GYM_BIKE_START:
                fEventVolume = m_pAudioEventVolumes[SOUND_GYM_BIKE_START];
                if (m_fMissionSoundEnvelopePhase == AE_MISSION_ENVELOPE_FADE_IN)
                {
                    if (pSound->GetEmittedVolume() < fEventVolume)
                        pSound->SetEmittedVolume(MIN(pSound->GetEmittedVolume() + 0.1f, fEventVolume));
                }
                else if (m_fMissionSoundEnvelopePhase == AE_MISSION_ENVELOPE_FADE_OUT)
                {
                    if (pSound->GetEmittedVolume() > fEventVolume - AE_GYM_LOOP_FADE_DB)
                        pSound->SetEmittedVolume(
                            MAX(pSound->GetEmittedVolume() - 0.1f, fEventVolume - AE_GYM_LOOP_FADE_DB));
                    else
                        pSound->StopSoundAndForget();
                }
                break;
            case SOUND_GYM_RUNNING_MACHINE_START:
                fEventVolume = m_pAudioEventVolumes[SOUND_GYM_RUNNING_MACHINE_START];
                if (m_fMissionSoundEnvelopePhase == AE_MISSION_ENVELOPE_FADE_IN)
                {
                    if (pSound->GetEmittedVolume() < fEventVolume)
                        pSound->SetEmittedVolume(MIN(pSound->GetEmittedVolume() + 0.1f, fEventVolume));
                }
                else if (m_fMissionSoundEnvelopePhase == AE_MISSION_ENVELOPE_FADE_OUT)
                {
                    if (pSound->GetEmittedVolume() > fEventVolume - AE_GYM_LOOP_FADE_DB)
                        pSound->SetEmittedVolume(
                            MAX(pSound->GetEmittedVolume() - 0.1f, fEventVolume - AE_GYM_LOOP_FADE_DB));
                    else
                        pSound->StopSoundAndForget();
                }
                break;
            case SOUND_SWEETS_HORN:
                if (CurrentTimeMs > m_nLastMiniGameLoopTriggerTimeMs + 500)
                {
                    pSound->StopSoundAndForget();
                    m_nLastMiniGameLoopTriggerTimeMs = 0;
                }
                break;
            }
        }
    }
}

void CAEScriptAudioEntity::PlayMissionBankSound(UInt16 Event, CVector &vPosition, CPhysical *pPhysical, Int16 SoundID,
                                                UInt8 Slot, Bool8 bInhibitOverlap, float fVolumeOffsetdB,
                                                float fRolloff, float fFrequencyScaling)
{
    Bool8 bFrontend = false;
    float fEventVolume;
    CVector vSoundPosition;

    // mission slots 0 and 1 hold the scripts' dialogue (PlayLoadedMissionAudio), 2 and 3 the sound banks played here
    if (Slot != 2 && Slot != 3)
        return;

    if (bInhibitOverlap && AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(Event, this))
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(m_MissionSlotSettings[Slot].BankID, Slot + SND_BANK_SLOT_MISSION1))
        return;

    fEventVolume = m_pAudioEventVolumes[Event] + fVolumeOffsetdB;

    if (pPhysical)
    {
        vSoundPosition = pPhysical->GetPosition();
    }
    else if (vPosition == CVector(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION) ||
             vPosition == CVector(0.0f, 0.0f, 0.0f))
    {
        vSoundPosition = CVector(0.0f, 1.0f, 0.0f);
        bFrontend = true;
    }
    else if (vPosition == CVector(-1.0f, 0.0f, 0.0f) || vPosition == CVector(1.0f, 0.0f, 0.0f))
    {
        vSoundPosition = vPosition;
        bFrontend = true;
    }
    else
    {
        vSoundPosition = vPosition;
    }

    ScratchSound.Initialise(Slot + SND_BANK_SLOT_MISSION1, SoundID, this, vSoundPosition, fEventVolume, fRolloff,
                            fFrequencyScaling, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES);
    ScratchSound.SetIndividualEnvironment(SOUND_FRONT_END, bFrontend);

    if (pPhysical)
    {
        ScratchSound.SetIndividualEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, true);
        ScratchSound.RegisterWithPhysicalEntity(pPhysical);
    }

    ScratchSound.SetAudioEvent(Event);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEScriptAudioEntity::PreloadMissionAudio(UInt8 Slot, tAudioEvent ScriptSlotAudioEvent)
{
    if (Slot >= 4)
        return;

    if (IsMissionAudioSampleFinished(Slot))
    {
        if (CAEAudioUtility::GetBankAndSoundFromScriptSlotAudioEvent(
                &ScriptSlotAudioEvent, &m_MissionSlotSettings[Slot].BankID, &m_MissionSlotSettings[Slot].SoundID, Slot))
        {
            if (m_MissionSlotSettings[Slot].SoundID >= 0)
                AEAudioHardware.LoadSound(m_MissionSlotSettings[Slot].BankID, m_MissionSlotSettings[Slot].SoundID,
                                          Slot + SND_BANK_SLOT_MISSION1);
            else
                AEAudioHardware.LoadSoundBank(m_MissionSlotSettings[Slot].BankID, Slot + SND_BANK_SLOT_MISSION1);

            m_MissionSlotSettings[Slot].AudioEvent = ScriptSlotAudioEvent;
            m_MissionSlotSettings[Slot].pAttachedPhysical = NULL;
            m_MissionSlotSettings[Slot].vAudioPosition = CVector(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION);
        }
    }
}

Bool8 CAEScriptAudioEntity::IsMissionAudioSampleFinished(UInt8 Slot)
{
    if (Slot >= 4)
        return true;

    if (Slot >= 2)
        return AESoundManager.AreSoundsPlayingInBankSlot(Slot + SND_BANK_SLOT_MISSION1) == AE_SOUND_NOT_PLAYING;

    return m_MissionSlotSettings[Slot].pSound == NULL;
}

UInt8 CAEScriptAudioEntity::GetMissionAudioLoadingStatus(UInt8 Slot)
{
    // an unused slot, or one with nothing loaded into it, reports 1 (what PlayLoadedMissionAudio waits for); the
    // DWARF has this local with the constant value 1, and the line table nests the bank test in the slot test
    UInt8 LoadingStatus = 1;

    if (Slot < 4)
    {
        if (m_MissionSlotSettings[Slot].BankID >= 0)
        {
            if (m_MissionSlotSettings[Slot].SoundID >= 0)
                return AEAudioHardware.GetSoundLoadingStatus(m_MissionSlotSettings[Slot].BankID,
                                                             m_MissionSlotSettings[Slot].SoundID,
                                                             Slot + SND_BANK_SLOT_MISSION1);
            return AEAudioHardware.GetSoundBankLoadingStatus(m_MissionSlotSettings[Slot].BankID,
                                                             Slot + SND_BANK_SLOT_MISSION1);
        }
    }

    return LoadingStatus;
}

void CAEScriptAudioEntity::PlayLoadedMissionAudio(UInt8 Slot)
{
    Bool8 bDialogue = false, bFrontend;
    float fEventVolume;
    CVector vPosition;
    CAESound newSound;

    if (Slot < 4 && m_MissionSlotSettings[Slot].BankID >= 0 && m_MissionSlotSettings[Slot].SoundID >= 0 &&
        GetMissionAudioLoadingStatus(Slot) == 1)
    {
        // a sample the script loaded with no audio event of its own: silent
        if (m_MissionSlotSettings[Slot].AudioEvent == 0xffff)
        {
            fEventVolume = AE_VOLUME_SILENT_DB;
        }
        else
        {
            fEventVolume = m_pAudioEventVolumes[m_MissionSlotSettings[Slot].AudioEvent];

            if (Slot < 2)
            {
                // -128 in the event volume table: the event has no volume of its own, so the dialogue plays at 6 dB
                if (m_pAudioEventVolumes[m_MissionSlotSettings[Slot].AudioEvent] == -128)
                    fEventVolume = 6.0f;
                bDialogue = true;
            }
        }

        if (m_MissionSlotSettings[Slot].pAttachedPhysical)
        {
            vPosition = m_MissionSlotSettings[Slot].pAttachedPhysical->GetPosition();
            bFrontend = false;
        }
        else if (m_MissionSlotSettings[Slot].vAudioPosition ==
                     CVector(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION) ||
                 m_MissionSlotSettings[Slot].vAudioPosition == CVector(0.0f, 0.0f, 0.0f))
        {
            vPosition = CVector(0.0f, 1.0f, 0.0f);
            bFrontend = true;
        }
        else
        {
            vPosition = m_MissionSlotSettings[Slot].vAudioPosition;
            bFrontend = false;
        }

        newSound.Initialise(Slot + SND_BANK_SLOT_MISSION1, m_MissionSlotSettings[Slot].SoundID, this, vPosition,
                            fEventVolume, 2.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_PLAY_PHYSICALLY);
        newSound.SetIndividualEnvironment(SOUND_FRONT_END, bFrontend);
        newSound.SetIndividualEnvironment(SOUND_UNDUCKABLE, bDialogue);
        newSound.SetIndividualEnvironment(SOUND_UNCOMPRESSABLE, bDialogue);
        newSound.SetIndividualEnvironment(SOUND_SMOOTH_DUCKING, bDialogue);
        m_MissionSlotSettings[Slot].pSound = AESoundManager.RequestNewSound(&newSound);
    }
}

tAudioEvent CAEScriptAudioEntity::GetMissionAudioEvent(UInt8 Slot)
{
    return m_MissionSlotSettings[Slot].AudioEvent;
}

CVector *CAEScriptAudioEntity::GetMissionAudioPosition(UInt8 Slot)
{
    if (m_MissionSlotSettings[Slot].pAttachedPhysical)
        return &m_MissionSlotSettings[Slot].pAttachedPhysical->GetPosition();

    if (m_MissionSlotSettings[Slot].vAudioPosition == CVector(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION))
        return NULL;

    if (m_MissionSlotSettings[Slot].vAudioPosition == CVector(0.0f, 0.0f, 0.0f))
        return NULL;

    return &m_MissionSlotSettings[Slot].vAudioPosition;
}

void CAEScriptAudioEntity::SetMissionAudioPosition(UInt8 Slot, CVector &vPosition)
{
    m_MissionSlotSettings[Slot].vAudioPosition = vPosition;
    m_MissionSlotSettings[Slot].pAttachedPhysical = NULL;
}

void CAEScriptAudioEntity::AttachMissionAudioToPhysical(UInt8 Slot, CPhysical *pPhysical)
{
    m_MissionSlotSettings[Slot].pAttachedPhysical = pPhysical;
    m_MissionSlotSettings[Slot].vAudioPosition = CVector(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION);
}

void CAEScriptAudioEntity::ReportMissionAudioEvent(UInt16 Event, CVector &vPosition)
{
    ProcessMissionAudioEvent(Event, vPosition, NULL, 0.0f, 1.0f);
}

void CAEScriptAudioEntity::ProcessMissionAudioEvent(UInt16 Event, CVector &vPosition, CPhysical *pPhysical,
                                                    float fVolumeOffsetdB, float fFrequencyScaling)
{
    CVector vSoundPosition;

    switch (Event)
    {
    case SOUND_DISABLE_HELI_AUDIO:
        CAEVehicleAudioEntity::DisableHelicoptors();
        break;
    case SOUND_ENABLE_HELI_AUDIO:
        CAEVehicleAudioEntity::EnableHelicoptors();
        break;
    case SOUND_DUAL_THRUST:
        PlayMissionBankSound(SOUND_DUAL_THRUST, vPosition, pPhysical, SND_SCRIPT_DUALITY_THRUST, 3, true, 0.0f, 2.0f,
                             1.0f);
        m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        break;
    case SOUND_DUAL_EXPLOSION_SHORT:
        PlayMissionBankSound(SOUND_DUAL_EXPLOSION_SHORT, vPosition, pPhysical, SND_SCRIPT_DUALITY_EXPLODE_SHORT, 3,
                             true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_EXPLOSION_LONG:
        PlayMissionBankSound(SOUND_DUAL_EXPLOSION_LONG, vPosition, pPhysical, SND_SCRIPT_DUALITY_EXPLODE_LONG, 3, true,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_MENU_SELECT:
        PlayMissionBankSound(SOUND_DUAL_MENU_SELECT, vPosition, pPhysical, SND_SCRIPT_DUALITY_MENU_SELECT, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_MENU_DESELECT:
        PlayMissionBankSound(SOUND_DUAL_MENU_DESELECT, vPosition, pPhysical, SND_SCRIPT_DUALITY_MENU_DESELECT, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_GAME_OVER:
        PlayMissionBankSound(SOUND_DUAL_GAME_OVER, vPosition, pPhysical, SND_SCRIPT_DUALITY_GAME_OVER, 3, true, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_DUAL_PICKUP_LIGHT:
        PlayMissionBankSound(SOUND_DUAL_PICKUP_LIGHT, vPosition, pPhysical, SND_SCRIPT_DUALITY_PICKUP_LIGHT, 3, true,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_PICKUP_DARK:
        PlayMissionBankSound(SOUND_DUAL_PICKUP_DARK, vPosition, pPhysical, SND_SCRIPT_DUALITY_PICKUP_DARK, 3, true,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_TOUCH_DARK:
        PlayMissionBankSound(SOUND_DUAL_TOUCH_DARK, vPosition, pPhysical, SND_SCRIPT_DUALITY_TOUCH_DARK, 3, true, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_DUAL_TOUCH_LIGHT:
        PlayMissionBankSound(SOUND_DUAL_TOUCH_LIGHT, vPosition, pPhysical, SND_SCRIPT_DUALITY_TOUCH_LIGHT, 3, true,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DUAL_SHOOT:
        PlayMissionBankSound(SOUND_DUAL_SHOOT, vPosition, pPhysical, SND_SCRIPT_DUALITY_SHOOT, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_DUAL_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_DUALITY);
        break;
    case SOUND_DUAL_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_GOGO_PLAYER_FIRE:
        PlayMissionBankSound(SOUND_GOGO_PLAYER_FIRE, vPosition, pPhysical, SND_SCRIPT_GOGO__PLAYERFIRE, 3, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_GOGO_ENEMY_FIRE:
        PlayMissionBankSound(SOUND_GOGO_ENEMY_FIRE, vPosition, pPhysical, SND_SCRIPT_GOGO__ENEMYFIRE, 3, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_GOGO_EXPLOSION:
        PlayMissionBankSound(SOUND_GOGO_EXPLOSION, vPosition, pPhysical, SND_SCRIPT_GOGO__EXPLODE, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_GOGO_SELECT:
        PlayMissionBankSound(SOUND_GOGO_SELECT, vPosition, pPhysical, SND_SCRIPT_GOGO__SELECT, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_GOGO_ACCEPT:
        PlayMissionBankSound(SOUND_GOGO_ACCEPT, vPosition, pPhysical, SND_SCRIPT_GOGO__ACCEPT, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_GOGO_DECLINE:
        PlayMissionBankSound(SOUND_GOGO_DECLINE, vPosition, pPhysical, SND_SCRIPT_GOGO__DECLINE, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_GOGO_GAME_OVER:
        PlayMissionBankSound(SOUND_GOGO_GAME_OVER, vPosition, pPhysical, SND_SCRIPT_GOGO__GAMEOVER, 3, true, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_GOGO_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_GOGO);
        break;
    case SOUND_GOGO_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_OTB_BET_ZERO:
        PlayMissionBankSound(SOUND_OTB_BET_ZERO, vPosition, pPhysical, SND_SCRIPT_OTB__BET_ZERO, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_OTB_INCREASE_BET:
        PlayMissionBankSound(SOUND_OTB_INCREASE_BET, vPosition, pPhysical, SND_SCRIPT_OTB__INCREASE_BET, 3, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_OTB_LOSE:
        PlayMissionBankSound(SOUND_OTB_LOSE, vPosition, pPhysical, SND_SCRIPT_OTB__LOSE, 3, true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_OTB_PLACE_BET:
        PlayMissionBankSound(SOUND_OTB_PLACE_BET, vPosition, pPhysical, SND_SCRIPT_OTB__PLACEBET, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_OTB_WIN:
        PlayMissionBankSound(SOUND_OTB_WIN, vPosition, pPhysical, SND_SCRIPT_OTB__WIN, 3, true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_OTB_NO_CASH:
        PlayMissionBankSound(SOUND_OTB_NO_CASH, vPosition, pPhysical, SND_SCRIPT_OTB__NO_CASH, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_OTB_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_OTB_GAME);
        break;
    case SOUND_OTB_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_BEE_ZAP:
        PlayMissionBankSound(SOUND_BEE_ZAP, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_ZAP, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_BEE_PICKUP:
        PlayMissionBankSound(SOUND_BEE_PICKUP, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_PICKUP, 3, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_BEE_DROP:
        PlayMissionBankSound(SOUND_BEE_DROP, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_DROP, 3, false, 0.0f, 2.0f,
                             1.0f);
        break;
    case SOUND_BEE_SELECT:
        PlayMissionBankSound(SOUND_BEE_SELECT, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_SELECT, 3, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_BEE_ACCEPT:
        PlayMissionBankSound(SOUND_BEE_ACCEPT, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_ACCEPT, 3, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_BEE_DECLINE:
        PlayMissionBankSound(SOUND_BEE_DECLINE, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_ACCEPT, 3, false, 0.0f,
                             2.0f, 0.79f);
        break;
    case SOUND_BEE_GAME_OVER:
        PlayMissionBankSound(SOUND_BEE_GAME_OVER, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_GAMEOVER, 3, true, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_BEE_BUZZ:
        PlayMissionBankSound(SOUND_BEE_BUZZ, vPosition, pPhysical, SND_SCRIPT_BEE_BB_GONE_BUZZ, 3, true, 0.0f, 2.0f,
                             1.0f);
        m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        break;
    case SOUND_BEE_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_BEE);
        break;
    case SOUND_BEE_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_TEMPEST_PLAYER_SHOOT:
        PlayMissionBankSound(SOUND_TEMPEST_PLAYER_SHOOT, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_PLAYERSHOOT,
                             3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_ENEMY_SHOOT:
        PlayMissionBankSound(SOUND_TEMPEST_ENEMY_SHOOT, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_ENEMYSHOOT, 3,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_EXPLOSION:
        PlayMissionBankSound(SOUND_TEMPEST_EXPLOSION, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_EXPLOSION, 3,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_PICKUP1:
        PlayMissionBankSound(SOUND_TEMPEST_PICKUP1, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_PICKUP, 3, false,
                             0.0f, 2.0f, 0.67f);
        break;
    case SOUND_TEMPEST_PICKUP2:
        PlayMissionBankSound(SOUND_TEMPEST_PICKUP2, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_PICKUP, 3, false,
                             0.0f, 2.0f, 0.79f);
        break;
    case SOUND_TEMPEST_PICKUP3:
        PlayMissionBankSound(SOUND_TEMPEST_PICKUP3, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_PICKUP, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_WARP:
        PlayMissionBankSound(SOUND_TEMPEST_WARP, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_WARP, 3, true, 0.0f,
                             2.0f, 0.38f);
        break;
    case SOUND_TEMPEST_SHIELD_GLOW:
        PlayMissionBankSound(SOUND_TEMPEST_SHIELD_GLOW, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_SHIELD_LOOP,
                             3, true, 0.0f, 2.0f, 1.0f);
        m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        break;
    case SOUND_TEMPEST_GAME_OVER:
        PlayMissionBankSound(SOUND_TEMPEST_GAME_OVER, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_GAMEOVER, 3,
                             true, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_HIGHLIGHT:
        PlayMissionBankSound(SOUND_TEMPEST_HIGHLIGHT, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_HIGHLIGHT, 3,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_SELECT:
        PlayMissionBankSound(SOUND_TEMPEST_SELECT, vPosition, pPhysical, SND_SCRIPT_TEMPEST__TEMPEST_SELECT, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_TEMPEST_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_TEMPEST);
        break;
    case SOUND_TEMPEST_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_SHUTTER_DOOR_START:
    case SOUND_GARAGE_DOOR_START:
        if (pPhysical)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, pPhysical->GetPosition(), 0.0f, 1.0f);
        else
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, vPosition, 0.0f, 1.0f);
        break;
    case SOUND_SHUTTER_DOOR_STOP:
    case SOUND_GARAGE_DOOR_STOP:
    case SOUND_SHUTTER_DOOR_SLOW_STOP:
        if (pPhysical)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, pPhysical->GetPosition(), 0.0f, 1.0f);
        else
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, vPosition, 0.0f, 1.0f);
        break;
    case SOUND_MINITANK_FIRE:
        if (pPhysical)
            AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, WEAPONTYPE_M4, pPhysical);
        break;
    case SOUND_CAMERA_SHOT:
        if (pPhysical)
            AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, WEAPONTYPE_CAMERA, pPhysical);
        else
            PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_CAMERA,
                                   SOUND_CAMERA_SHOT, vPosition, NULL, 0.0f, 1.0f, 0, 1.0f);
        break;
    // Two events the switch ignores (they go to the default in the original's jump table): SimplifyCFG drops the
    // labels, moving the last two cases (1150 and 1190) into their slots, which gives the original's literal pool
    // (the shared ReportFrontendAudioEvent block's AudioEngine entry). The values and the place are unconfirmed:
    // any two unused values here or a few cases later match, and the original's line table has one line with no
    // code between case 1132's break (line 745) and case 1159 (747).
    case 1037:
    case 1038:
        break;
    case SOUND_EXPLOSION:
        if (pPhysical)
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pPhysical->GetPosition(), 0.0f);
        else
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, vPosition, 0.0f);
        break;
    case SOUND_AMMUNATION_GUN_COLLISION:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_COLSOLIDWOOD,
                               SOUND_AMMUNATION_GUN_COLLISION, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_GRENADE,
                               SOUND_AMMUNATION_GUN_COLLISION, vPosition, pPhysical, 0.0f, 0.79f, 22, 1.0f);
        break;
    case SOUND_RESTAURANT_TRAY_COLLISION:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_COLBENCH1,
                               SOUND_RESTAURANT_TRAY_COLLISION, vPosition, pPhysical, 0.0f, 1.0f, 65, 1.0f);
        break;
    case SOUND_MESH_GATE_OPEN_START:
        if (m_nMeshGateTriggerCount == 0)
            PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
                                   SND_GENRL_COLLISIONS_WIRE_FENCE2, SOUND_MESH_GATE_OPEN_START, vPosition, pPhysical,
                                   0.0f, 1.0f, 62, 1.0f);
        else
            PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
                                   SND_GENRL_COLLISIONS_WIRE_FENCE1, SOUND_MESH_GATE_OPEN_START, vPosition, pPhysical,
                                   0.0f, 1.0f, 63, 1.0f);
        m_nMeshGateTriggerCount = (m_nMeshGateTriggerCount + 1) % 2;
        break;
    case SOUND_MESH_GATE_OPEN_STOP:
        if (m_nMeshGateTriggerCount == 0)
            PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
                                   SND_GENRL_COLLISIONS_WIRE_FENCE2, SOUND_MESH_GATE_OPEN_STOP, vPosition, pPhysical,
                                   0.0f, 1.0f, 25, 1.0f);
        else
            PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
                                   SND_GENRL_COLLISIONS_WIRE_FENCE1, SOUND_MESH_GATE_OPEN_STOP, vPosition, pPhysical,
                                   0.0f, 0.94f, 33, 1.0f);
        m_nMeshGateTriggerCount = (m_nMeshGateTriggerCount + 1) % 2;
        break;
    case SOUND_PUNCH_PED:
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_KNUCKLE,
                               SOUND_PUNCH_PED, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_BOX_FACE1,
                               SOUND_PUNCH_PED, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_BASEBALL_BAT_HIT_PED:
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_BASEBALL_BAT,
                               SOUND_BASEBALL_BAT_HIT_PED, vPosition, pPhysical, 5.0f, 1.0f, 0, 1.0f);
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_BOX_FACE1,
                               SOUND_BASEBALL_BAT_HIT_PED, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_STAMP_PED:
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_STOMP1,
                               SOUND_STAMP_PED, vPosition, pPhysical, -3.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_BONNET_DENT:
    case SOUND_MAGNET_VEHICLE_COLLISION:
        PlayResidentSoundEvent(
            SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COLCAR01, SND_GENRL_COLLISIONS_COLCAR12),
            Event, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_PED_DEATH_CRUNCH:
        if (CLocalisation::Blood() && pPhysical && pPhysical->GetIsTypePed())
            ((CPed *)pPhysical)->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f, 1.0f, pPhysical, 0, 0, 0);
        break;
    case SOUND_VERTICAL_BIRD_LIFT_START:
        PlayMissionBankSound(SOUND_VERTICAL_BIRD_LIFT_START, vPosition, pPhysical, SND_SCRIPT_VERTICAL_BIRD__LIFT_START,
                             2, false, 0.0f, 2.0f, 1.0f);
        PlayMissionBankSound(SOUND_VERTICAL_BIRD_LIFT_START, vPosition, pPhysical, SND_SCRIPT_VERTICAL_BIRD__LIFT_LOOP,
                             2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_VERTICAL_BIRD_LIFT_STOP:
        if (pPhysical)
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(SOUND_VERTICAL_BIRD_LIFT_START, this,
                                                                                  pPhysical);
        else
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_VERTICAL_BIRD_LIFT_START, this);
        PlayMissionBankSound(SOUND_VERTICAL_BIRD_LIFT_STOP, vPosition, pPhysical, SND_SCRIPT_VERTICAL_BIRD__LIFT_STOP,
                             2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_VERTICAL_BIRD_ALARM_START:
        PlayMissionBankSound(SOUND_VERTICAL_BIRD_ALARM_START, vPosition, pPhysical,
                             SND_SCRIPT_VERTICAL_BIRD__SECURITY_ALARM, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_VERTICAL_BIRD_ALARM_STOP:
        if (pPhysical)
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(SOUND_VERTICAL_BIRD_ALARM_START, this,
                                                                                  pPhysical);
        else
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_VERTICAL_BIRD_ALARM_START, this);
        break;
    case SOUND_BANDIT_INSERT_COIN:
        PlayMissionBankSound(SOUND_BANDIT_INSERT_COIN, vPosition, pPhysical, SND_SCRIPT_BANDIT__INSERT_COIN, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BANDIT_WHEEL_START:
        PlayMissionBankSound(SOUND_BANDIT_WHEEL_START, vPosition, pPhysical, SND_SCRIPT_BANDIT__BANDIT_WHEEL_START, 3,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BANDIT_WHEEL_STOP:
        if (pPhysical)
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(SOUND_BANDIT_WHEEL_START, this,
                                                                                  pPhysical);
        else
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_BANDIT_WHEEL_START, this);
        PlayMissionBankSound(SOUND_BANDIT_WHEEL_STOP, vPosition, pPhysical, SND_SCRIPT_BANDIT__BANDIT_WHEEL_STOP, 3,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BANDIT_PAYOUT:
        PlayMissionBankSound(SOUND_BANDIT_PAYOUT, vPosition, pPhysical, SND_SCRIPT_BANDIT__BANDIT_PAYOUT, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_ROULETTE_ADD_CASH:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        break;
    case SOUND_ROULETTE_REMOVE_CASH:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
        break;
    case SOUND_ROULETTE_NO_CASH:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
        break;
    case SOUND_ROULETTE_SPIN:
        PlayMissionBankSound(SOUND_ROULETTE_SPIN, vPosition, pPhysical, SND_SCRIPT_ROULETTE__ROULETTE_SPIN, 3, false,
                             0.0f, 2.0f, 1.0f);
        m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        m_bMiniGameOneShotTriggered = false;
        break;
    case SOUND_POOL_HIT_WHITE:
        PlayMissionBankSound(SOUND_POOL_HIT_WHITE, vPosition, pPhysical, SND_SCRIPT_POOL_MINIGAME__POOL_HIT_WHITE, 3,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_POOL_HIT_CUSHION:
        PlayMissionBankSound(SOUND_POOL_HIT_CUSHION, vPosition, pPhysical, SND_SCRIPT_POOL_MINIGAME__POOL_HIT_CUSHION_1,
                             3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_POOL_BALL_POT:
        PlayMissionBankSound(SOUND_POOL_BALL_POT, vPosition, pPhysical,
                             CAEAudioUtility::GetRandomNumberInRange(SND_SCRIPT_POOL_MINIGAME__POOL_BALL_POT_1,
                                                                     SND_SCRIPT_POOL_MINIGAME__POOL_BALL_POT_3),
                             3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_POOL_CHALK_CUE:
        PlayMissionBankSound(SOUND_POOL_CHALK_CUE, vPosition, pPhysical, SND_SCRIPT_POOL_MINIGAME__POOL_CHALK_CUE, 3,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CARGO_PLANE_DOOR_START:
        PlayMissionBankSound(SOUND_CARGO_PLANE_DOOR_START, vPosition, pPhysical,
                             SND_SCRIPT_CARGO_PLANE__CARGO_PLANE_DOOR_START, 2, false, 0.0f, 2.0f, 1.0f);
        PlayMissionBankSound(SOUND_CARGO_PLANE_DOOR_START, vPosition, pPhysical,
                             SND_SCRIPT_CARGO_PLANE__CARGO_PLANE_DOOR_LOOP, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CARGO_PLANE_DOOR_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_CARGO_PLANE_DOOR_START, this);
        PlayMissionBankSound(SOUND_CARGO_PLANE_DOOR_STOP, vPosition, pPhysical,
                             SND_SCRIPT_CARGO_PLANE__CARGO_PLANE_DOOR_STOP, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BASKETBALL_BOUNCE:
        PlayMissionBankSound(SOUND_BASKETBALL_BOUNCE, vPosition, pPhysical,
                             CAEAudioUtility::GetRandomNumberInRange(SND_SCRIPT_BASKETBALL__BASKETBALL_BOUNCE_1,
                                                                     SND_SCRIPT_BASKETBALL__BASKETBALL_BOUNCE_3),
                             3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BASKETBALL_HIT_HOOP:
        PlayMissionBankSound(SOUND_BASKETBALL_HIT_HOOP, vPosition, pPhysical,
                             SND_SCRIPT_BASKETBALL__BASKETBALL_HIT_HOOP, 3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BASKETBALL_SCORE:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(SOUND_BASKETBALL_SCORE, this))
            PlayMissionBankSound(SOUND_BASKETBALL_SCORE, vPosition, pPhysical, SND_SCRIPT_BASKETBALL__BASKETBALL_SCORE,
                                 3, false, 0.0f, 2.0f, 1.0f);
        break;
    // sound 0 is the blast door loop in both SCRIPT_BLACK_PROJECT and SCRIPT_UNCLE_SAM: which bank's name the
    // original wrote is unknown, so it stays a number
    case SOUND_BLAST_DOOR_SLIDE_START:
        PlayMissionBankSound(SOUND_BLAST_DOOR_SLIDE_START, vPosition, pPhysical, 0, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_BLAST_DOOR_SLIDE_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_BLAST_DOOR_SLIDE_START, this);
        break;
    case SOUND_CLAXON_START:
        PlayMissionBankSound(SOUND_CLAXON_START, vPosition, pPhysical, SND_SCRIPT_BLACK_PROJECT__CLAXON_LOOP, 2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CLAXON_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_CLAXON_START, this);
        break;
    case SOUND_HEAVY_DOOR_START:
        PlayMissionBankSound(SOUND_HEAVY_DOOR_START, vPosition, pPhysical, SND_SCRIPT_BLACK_PROJECT__HEAVY_DOOR, 2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SHOOT_CONTROLS:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_BLACK_PROJECT, SND_BANK_SLOT_MISSION3))
            PlayMissionBankSound(SOUND_SHOOT_CONTROLS, vPosition, pPhysical, SND_SCRIPT_BLACK_PROJECT__SHOOT_CONTROLS,
                                 2, false, 0.0f, 2.0f, 1.0f);
        else if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_UNCLE_SAM, SND_BANK_SLOT_MISSION3))
            PlayMissionBankSound(SOUND_SHOOT_CONTROLS, vPosition, pPhysical, SND_SCRIPT_UNCLE_SAM__SHOOT_CONTROLS2, 2,
                                 false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_PARACHUTE_OPEN:
        PlayResidentSoundEvent(SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS, SND_GENRL_WEAPONS_PARACHUTE_OPEN,
                               SOUND_PARACHUTE_OPEN, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_AIR_HORN:
        vSoundPosition = CVector(-1.0f, 0.0f, 0.0f);
        PlayMissionBankSound(SOUND_AIR_HORN, vSoundPosition, NULL, SND_SCRIPT_AIR_HORN__AIR_HORN_L, 3, false, 0.0f,
                             2.0f, 1.0f);
        vSoundPosition = CVector(1.0f, 0.0f, 0.0f);
        PlayMissionBankSound(SOUND_AIR_HORN, vSoundPosition, NULL, SND_SCRIPT_AIR_HORN__AIR_HORN_R, 3, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_SHUTTER_DOOR_SLOW_START:
        if (pPhysical)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, pPhysical->GetPosition(), 0.0f, 0.79f);
        else
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, vPosition, 0.0f, 0.79f);
        break;
    case SOUND_PED_COLLAPSE:
        PlayResidentSoundEvent(SND_BANK_SLOT_FOOTSTEPS_GENERIC, SND_BANK_FEET_GENERIC,
                               SND_FEET_GENERIC_COLLAPSE_AFTER_FALL, SOUND_PED_COLLAPSE, vPosition, pPhysical, 0.0f,
                               1.0f, 0, 1.0f);
        break;
    case SOUND_BIKE_PACKER_CLUNK:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_SOLID_METAL,
                               SOUND_BIKE_PACKER_CLUNK, vPosition, pPhysical, 0.0f, 1.0f, 16, 1.0f);
        break;
    case SOUND_CRANE_ENTER:
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_CRANE_P, SND_BANK_SLOT_PLAYER_ENGINE_P))
        {
            if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P))
                AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, false);
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_CRANE_P, SND_BANK_SLOT_PLAYER_ENGINE_P);
        }
        m_pCrane = pPhysical;
        m_bInACrane = true;
        break;
    case SOUND_CRANE_EXIT:
        if (m_bInACrane)
        {
            AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, true);
            PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P, SND_GENRL_CRANE_P_CRANE_OFF,
                                   SOUND_CRANE_EXIT, vPosition, pPhysical, 0.0f, 1.0f, 0, 2.5f);
            m_pCrane = NULL;
            m_bInACrane = false;
        }
        break;
    case SOUND_CRANE_MOVE_START:
        if (m_bInACrane && !AESoundManager.AreSoundsOfThisEventPlayingForThisEntityAndPhysical(SOUND_CRANE_MOVE_START,
                                                                                               this, pPhysical))
            PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P, SND_GENRL_CRANE_P_LIFT_LOOP,
                                   SOUND_CRANE_MOVE_START, vPosition, pPhysical, 0.0f, 1.0f, 0, 2.5f);
        break;
    case SOUND_CRANE_MOVE_STOP:
        if (m_bInACrane)
        {
            if (pPhysical)
                AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(SOUND_CRANE_MOVE_START, this,
                                                                                      pPhysical);
            else
                AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_CRANE_MOVE_START, this);
            PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P, SND_GENRL_CRANE_P_CRANE_LIMIT,
                                   SOUND_CRANE_MOVE_STOP, vPosition, pPhysical, 0.0f, 1.0f, 0, 2.5f);
        }
        break;
    case AUDIO_EVENT_CRANE_WINCH_MOVE:
        if (m_bInACrane)
        {
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntityAndPhysical(AUDIO_EVENT_CRANE_WINCH_MOVE, this,
                                                                                    pPhysical))
                PlayResidentSoundEvent(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_BANK_GENRL_CRANE_P,
                                       SND_GENRL_CRANE_P_LIFT_LOOP, AUDIO_EVENT_CRANE_WINCH_MOVE, vPosition, pPhysical,
                                       fVolumeOffsetdB, fFrequencyScaling, 0, 2.5f);
            m_fCraneVolume = m_pAudioEventVolumes[Event] + fVolumeOffsetdB;
            m_fCraneFrequencyScaling = fFrequencyScaling;
            m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        }
        break;
    case SOUND_WHEEL_OF_FORTUNE_CLACKER:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_COLBENCH1,
                               SOUND_WHEEL_OF_FORTUNE_CLACKER, vPosition, pPhysical, 0.0f, 1.0f, 70, 1.0f);
        break;
    case SOUND_GYM_BIKE_START:
        PlayMissionBankSound(SOUND_GYM_BIKE_START, vPosition, pPhysical, SND_SCRIPT_GYM__GYM_BIKE_LOOP, 3, true,
                             -AE_GYM_LOOP_FADE_DB, 2.0f, 1.0f);
        m_fMissionSoundEnvelopePhase = AE_MISSION_ENVELOPE_FADE_IN;
        break;
    case SOUND_GYM_BOXING_BELL:
        PlayMissionBankSound(SOUND_GYM_BOXING_BELL, vPosition, pPhysical, SND_SCRIPT_GYM__GYM_BOXING_BELL, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GYM_INCREASE_DIFFICULTY:
        PlayMissionBankSound(SOUND_GYM_INCREASE_DIFFICULTY, vPosition, pPhysical,
                             SND_SCRIPT_GYM__GYM_INCREASE_DIFFICULTY, 3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GYM_REST_WEIGHTS:
        PlayMissionBankSound(SOUND_GYM_REST_WEIGHTS, vPosition, pPhysical, SND_SCRIPT_GYM__GYM_REST_WEIGHTS, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_GYM_RUNNING_MACHINE_START:
        PlayMissionBankSound(SOUND_GYM_RUNNING_MACHINE_START, vPosition, pPhysical,
                             SND_SCRIPT_GYM__RUNNING_MACHINE_LOOP, 3, true, -AE_GYM_LOOP_FADE_DB, 2.0f, 1.0f);
        m_fMissionSoundEnvelopePhase = AE_MISSION_ENVELOPE_FADE_IN;
        break;
    case SOUND_KEYPAD_BEEP:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_KEYPAD, SND_BANK_SLOT_MISSION3))
            PlayMissionBankSound(SOUND_KEYPAD_BEEP, vPosition, pPhysical, SND_SCRIPT_KEYPAD__KEYPAD_BEEP, 2, false,
                                 0.0f, 2.0f, 1.0f);
        else if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_UNCLE_SAM, SND_BANK_SLOT_MISSION3))
            PlayMissionBankSound(SOUND_KEYPAD_BEEP, vPosition, pPhysical, SND_SCRIPT_UNCLE_SAM__KEYPAD_BEEP2, 2, false,
                                 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_KEYPAD_FAIL:
        PlayMissionBankSound(SOUND_KEYPAD_FAIL, vPosition, pPhysical, SND_SCRIPT_KEYPAD__KEYPAD_FAIL, 2, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_KEYPAD_PASS:
        PlayMissionBankSound(SOUND_KEYPAD_PASS, vPosition, pPhysical, SND_SCRIPT_KEYPAD__KEYPAD_PASS, 2, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_CAR_SMASH_CAR:
        PlayResidentSoundEvent(
            SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COLCAR01, SND_GENRL_COLLISIONS_COLCAR12),
            SOUND_CAR_SMASH_CAR, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_CAR_SMASH_GATE:
        PlayResidentSoundEvent(
            SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS,
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COLCAR01, SND_GENRL_COLLISIONS_COLCAR12),
            SOUND_CAR_SMASH_GATE, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_SOLID_METAL,
                               SOUND_CAR_SMASH_GATE, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    case SOUND_OGLOC_DOORBELL:
        PlayMissionBankSound(SOUND_OGLOC_DOORBELL, vPosition, pPhysical, SND_SCRIPT_OGLOC__OGLOC_DOORBELL, 2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_OGLOC_WINDOW_RATTLE_BANG:
        PlayMissionBankSound(SOUND_OGLOC_WINDOW_RATTLE_BANG, vPosition, pPhysical,
                             SND_SCRIPT_OGLOC__OGLOC_WINDOW_RATTLE_BANG, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CEILING_VENT_LAND:
        PlayResidentSoundEvent(SND_BANK_SLOT_COLLISIONS, SND_BANK_GENRL_COLLISIONS, SND_GENRL_COLLISIONS_SIGN_B,
                               SOUND_CEILING_VENT_LAND, vPosition, pPhysical, 0.0f, 0.79f, 35, 1.0f);
        break;
    case SOUND_STINGER_FIRE:
        PlayMissionBankSound(SOUND_STINGER_FIRE, vPosition, pPhysical, SND_SCRIPT_STINGER__STINGER_FIRE, 2, false, 0.0f,
                             2.0f, 1.0f);
        break;
    case SOUND_STINGER_RELOAD:
        PlayMissionBankSound(SOUND_STINGER_RELOAD, vPosition, pPhysical, SND_SCRIPT_STINGER__STINGER_RELOAD, 2, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CAT2_SECURITY_ALARM:
        PlayMissionBankSound(SOUND_CAT2_SECURITY_ALARM, vPosition, pPhysical, SND_SCRIPT_CAT2_BANK__CAT2_SECURITY_ALARM,
                             2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_CAT2_WOODEN_DOOR_BREACH:
        PlayMissionBankSound(SOUND_CAT2_WOODEN_DOOR_BREACH, vPosition, pPhysical,
                             SND_SCRIPT_CAT2_BANK__CAT2_WOODEN_DOOR_BREACH, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    // the heavy gate's bank has no enum in this unit's DWARF: the original wrote these sound IDs as numbers
    case SOUND_HEAVY_GATE_START:
        PlayMissionBankSound(SOUND_HEAVY_GATE_START, vPosition, pPhysical, 1, 2, false, 0.0f, 2.0f, 1.0f);
        PlayMissionBankSound(SOUND_HEAVY_GATE_START, vPosition, pPhysical, 0, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_HEAVY_GATE_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_HEAVY_GATE_START, this);
        PlayMissionBankSound(SOUND_HEAVY_GATE_STOP, vPosition, pPhysical, 2, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SHOOTING_RANGE_TARGET_DROP:
        PlayMissionBankSound(SOUND_SHOOTING_RANGE_TARGET_DROP, vPosition, pPhysical,
                             SND_SCRIPT_SHOOTING_RANGE__SHOOTING_RANGE_TARGET_DROP, 3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SHOOTING_RANGE_TARGET_MOVE_START:
        PlayMissionBankSound(SOUND_SHOOTING_RANGE_TARGET_MOVE_START, vPosition, pPhysical,
                             SND_SCRIPT_SHOOTING_RANGE__SHOOTING_RANGE_TARGET_MOVE_LOOP, 3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SHOOTING_RANGE_TARGET_MOVE_STOP:
        if (pPhysical)
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(
                SOUND_SHOOTING_RANGE_TARGET_MOVE_START, this, pPhysical);
        else
            AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_SHOOTING_RANGE_TARGET_MOVE_START, this);
        break;
    case SOUND_SHOOTING_RANGE_TARGET_SHATTER:
        PlayMissionBankSound(
            SOUND_SHOOTING_RANGE_TARGET_SHATTER, vPosition, pPhysical,
            CAEAudioUtility::GetRandomNumberInRange(SND_SCRIPT_SHOOTING_RANGE__SHOOTING_RANGE_TARGET_SHATTER_1,
                                                    SND_SCRIPT_SHOOTING_RANGE__SHOOTING_RANGE_TARGET_SHATTER_5),
            3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_SWEETS_HORN:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(SOUND_SWEETS_HORN, this))
        {
            PlayResidentSoundEvent(SND_BANK_SLOT_HORN_AND_SIREN, SND_BANK_GENRL_HORN, SND_GENRL_HORN_HORNPICKUP,
                                   SOUND_SWEETS_HORN, vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
            m_nLastMiniGameLoopTriggerTimeMs = CTimer::GetTimeInMilliseconds();
        }
        break;
    case SOUND_DA_NANG_CONTAINER_OPEN:
        PlayMissionBankSound(SOUND_DA_NANG_CONTAINER_OPEN, vPosition, pPhysical,
                             SND_SCRIPT_DA_NANG__DA_NANG_CONTAINER_OPEN, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_DA_NANG_HEAVY_DOOR_OPEN:
        PlayMissionBankSound(SOUND_DA_NANG_HEAVY_DOOR_OPEN, vPosition, pPhysical,
                             SND_SCRIPT_DA_NANG__DA_NANG_HEAVY_DOOR_OPEN, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_FREEZER_CLOSE:
        PlayMissionBankSound(SOUND_FREEZER_CLOSE, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__FREEZER_CLOSE, 2,
                             true, 0.0f, 3.0f, 1.0f);
        break;
    case SOUND_FREEZER_OPEN:
        PlayMissionBankSound(SOUND_FREEZER_OPEN, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__FREEZER_OPEN, 2, true,
                             0.0f, 3.0f, 1.0f);
        break;
    case SOUND_MEAT_TRACK_START:
        PlayMissionBankSound(SOUND_MEAT_TRACK_START, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__MEAT_TRACK_START,
                             2, true, 0.0f, 3.0f, 1.0f);
        PlayMissionBankSound(SOUND_MEAT_TRACK_START, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__MEAT_TRACK_LOOP, 2,
                             false, 0.0f, 3.0f, 1.0f);
        break;
    case SOUND_MEAT_TRACK_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(SOUND_MEAT_TRACK_START, this);
        PlayMissionBankSound(SOUND_MEAT_TRACK_STOP, vPosition, pPhysical, SND_SCRIPT_MEAT_BUSINESS__MEAT_TRACK_STOP, 2,
                             true, 0.0f, 3.0f, 1.0f);
        break;
    case SOUND_VIDEO_POKER_BUTTON:
        PlayMissionBankSound(SOUND_VIDEO_POKER_BUTTON, vPosition, pPhysical, SND_SCRIPT_VIDEO_POKER__VIDEO_POKER_BUTTON,
                             3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_VIDEO_POKER_PAYOUT:
        PlayMissionBankSound(SOUND_VIDEO_POKER_PAYOUT, vPosition, pPhysical, SND_SCRIPT_VIDEO_POKER__VIDEO_POKER_PAYOUT,
                             3, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_MECHANIC_SLIDE_OUT:
        PlayMissionBankSound(SOUND_MECHANIC_SLIDE_OUT, vPosition, pPhysical, SND_SCRIPT_MECHANIC__MECHANIC_SLIDE_OUT, 2,
                             false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_MECHANIC_ATTACH_CAR_BOMB:
        PlayMissionBankSound(SOUND_MECHANIC_ATTACH_CAR_BOMB, vPosition, pPhysical,
                             SND_SCRIPT_MECHANIC__MECHANIC_ATTACH_CAR_BOMB, 2, false, 0.0f, 2.0f, 1.0f);
        break;
    case SOUND_PED_HIT_WATER_SPLASH:
        if (pPhysical)
            AudioEngine.ReportWaterSplash(pPhysical, -6.0f, false);
        else
            AudioEngine.ReportWaterSplash(vPosition, -6.0f);
        break;
    case SOUND_RESTAURANT_CJ_EAT:
        PlayMissionBankSound(SOUND_RESTAURANT_CJ_EAT, vPosition, pPhysical, SND_SCRIPT_RESTAURANT__CJ_EAT, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_RESTAURANT_CJ_PUKE:
        PlayMissionBankSound(SOUND_RESTAURANT_CJ_PUKE, vPosition, pPhysical, SND_SCRIPT_RESTAURANT__CJ_PUKE, 3, false,
                             0.0f, 2.0f, 1.0f);
        break;
    case SOUND_AWARD_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_BOAT_AWARD);
        break;
    case SOUND_AWARD_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_DRIVING_AWARD_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_DRIVING_AWARD);
        break;
    case SOUND_DRIVING_AWARD_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_BIKE_AWARD_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_BIKE_AWARD);
        break;
    case SOUND_BIKE_AWARD_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_PILOT_AWARD_TRACK_START:
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(AUDIO_TRACK_AMBIENCE_PLANE_AWARD);
        break;
    case SOUND_PILOT_AWARD_TRACK_STOP:
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        break;
    case SOUND_CHECKPOINT_GREEN:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
        break;
    case SOUND_CHECKPOINT_AMBER:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.12f);
        break;
    case SOUND_CHECKPOINT_RED:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.26f);
        break;
    case SOUND_AMMUNATION_BUY_WEAPON:
    case SOUND_SHOP_BUY:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PURCHASE_WEAPON, 0.0f, 1.0f);
        break;
    case SOUND_AMMUNATION_BUY_WEAPON_DENIED:
    case SOUND_SHOP_BUY_DENIED:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_NO_CASH, 0.0f, 1.0f);
        break;
    case SOUND_BUY_CAR_MOD:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BUY_CAR_MOD, 0.0f, 1.0f);
        break;
    case SOUND_BUY_CAR_RESPRAY:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_RESPRAY, 0.0f, 1.0f);
        break;
    case SOUND_RACE_321:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RACE_321, 0.0f, 1.0f);
        break;
    case SOUND_RACE_GO:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RACE_GO, 0.0f, 1.0f);
        break;
    case SOUND_PART_MISSION_COMPLETE:
    case SOUND_PROPERTY_PURCHASED:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
        break;
    case SOUND_GYM_BIKE_STOP:
    case SOUND_GYM_RUNNING_MACHINE_STOP:
        m_fMissionSoundEnvelopePhase = AE_MISSION_ENVELOPE_FADE_OUT;
        break;
    case SOUND_PICKUP_STANDARD:
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
        break;
    case SOUND_SPANK:
        PlayResidentSoundEvent(
            SND_BANK_SLOT_WEAPON_GEN, SND_BANK_GENRL_WEAPONS,
            CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_SMACK_1, SND_GENRL_WEAPONS_SMACK_3), SOUND_SPANK,
            vPosition, pPhysical, 0.0f, 1.0f, 0, 1.0f);
        break;
    }
}

void CAEScriptAudioEntity::ReportMissionAudioEvent(UInt16 Event, CPhysical *pPhysical, float fVolumeOffsetdB,
                                                   float fFrequencyScaling)
{
    CVector vPosition(AE_NO_POSITION, AE_NO_POSITION, AE_NO_POSITION);

    ProcessMissionAudioEvent(Event, vPosition, pPhysical, fVolumeOffsetdB, fFrequencyScaling);
}
