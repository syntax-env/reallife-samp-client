#include "AudioEngine.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "AEGlobalWeaponAudioEntity.h"
#include "AEAmbienceTrackManager.h"
#include "AEAudioHardware.h"
#include "AECutsceneTrackManager.h"
#include "AEPoliceScannerAudioEntity.h"
#include "AERadioTrackManager.h"
#include "AESoundManager.h"
#include "AEStreamingChannel.h"
#include "AETwinLoopSoundManager.h"
#include "AEWeaponAudioEntity.h"
#include "AEWeatherAudioEntity.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Camera.h"
#include "../Core/Physical.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../../OSWrapper/OS_BASE/OS/OSThread.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"

// name ours, not the original's (unconfirmed)
#define AE_MASTER_VOLUME_STEPS 64.0f  // the master volumes (the menu's settings) go from 0 to this
#define AE_LOADING_TUNE_FADE_IN_STEP 0.005f  // how much the effects fader rises per call while the loading tune plays

CAudioEngine AudioEngine;

bool isPostLoading;
UInt32 PostLoadingTimer;

void CAudioEngine::Service()
{
    int TrackPlayTime;

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_WAKEUP_AMPLIFIER, 0.0f, 1.0f);

    if (!CTimer::m_UserPause && !CTimer::m_CodePause)
        ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);

    TrackPlayTime = AEAudioHardware.GetTrackPlayTime();
    AEAudioHardware.GetChannelPlayTimes(m_nAudioStreamClientHandle, NULL);

#ifndef SAMP_BUILD
    if (m_bPlayingMissionCompleteTrack && TrackPlayTime == STREAM_STATUS_STARVED)
    {
        m_bStoppingMissionCompleteTrack = true;
    }
    else if (m_bStoppingMissionCompleteTrack && TrackPlayTime == STREAM_STATUS_STOPPED)
    {
        m_bStoppingMissionCompleteTrack = false;

        if (IsVehicleRadioActive())
            AERadioTrackManager.StartRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio());
    }

    AECutsceneTrackManager.Service(TrackPlayTime);
    AEAmbienceTrackManager.Service(TrackPlayTime);
    AERadioTrackManager.Service(TrackPlayTime);

    if (FindPlayerPed(0) && m_pGlobalWeaponAudioEntity)
        m_pGlobalWeaponAudioEntity->ServiceAmbientGunFire();
#endif

    m_CollisionAudioEntity.Service();

    if (CTimer::m_UserPause || CTimer::m_CodePause)
    {
        SetMusicFaderScalingFactor(1.0f);
        SetEffectsFaderScalingFactor(1.0f);
        SetNonStreamFaderScalingFactor(1.0f);
    }
    else if (CCutsceneMgr::IsCutsceneRunning())
        SetNonStreamFaderScalingFactor(0.0f);
    else
        SetNonStreamFaderScalingFactor(1.0f);

    m_ScriptAudioEntity.Service();
#ifndef SAMP_BUILD
    CAEPedSpeechAudioEntity::Service();
#endif

    AESoundManager.Service();

#ifndef SAMP_BUILD
    CAEPoliceScannerAudioEntity::Service();
#endif
}

void CAudioEngine::ServiceLoadingTune(float fVolume)
{
    float fCurrentEffectsFaderScalingFactor = AEAudioHardware.GetEffectsFaderScalingFactor();

    if (fCurrentEffectsFaderScalingFactor < fVolume)
        fVolume = fCurrentEffectsFaderScalingFactor + AE_LOADING_TUNE_FADE_IN_STEP < fVolume
                      ? fCurrentEffectsFaderScalingFactor + AE_LOADING_TUNE_FADE_IN_STEP
                      : fVolume;
    SetEffectsFaderScalingFactor(fVolume);

    AESoundManager.Service();
}

Bool8 CAudioEngine::IsLoadingTuneActive()
{
    return m_FrontendAudioEntity.IsLoadingTuneActive();
}

bool IsPostLoading()
{
    if (isPostLoading)
        if (OS_TimeMS() > PostLoadingTimer)
            isPostLoading = false;

    return isPostLoading || TheCamera.m_WideScreenOn || AECutsceneTrackManager.IsCutsceneTrackActive();
}

void SetPostLoadingTimer(int Time)
{
    isPostLoading = true;
    PostLoadingTimer = OS_TimeMS() + Time;
}

void CAudioEngine::InitialisePostLoading()
{
    m_FrontendAudioEntity.AddAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_STOP, 0.0f, 1.0f);
    AudioEngine.Service();

    m_CollisionAudioEntity.InitialisePostLoading();

    m_pGlobalWeaponAudioEntity = new CAEGlobalWeaponAudioEntity;
    m_pGlobalWeaponAudioEntity->Initialise();

    int lastPump = OS_TimeMS();

    while (!(AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_APACHE_D, SND_BANK_SLOT_COP_HELI)))
    {
#ifdef SAMP_BUILD
        if ((int)OS_TimeMS() - lastPump > 2000)
            break;
#endif
        OS_ThreadSleep(20000);
        AEAudioHardware.Service();
    }
}

void CAudioEngine::Reset()
{
    AESoundManager.Service();

    if (IsRadioOn())
    {
        AERadioTrackManager.StopRadio(NULL, true);

        while (IsRadioOn())
        {
            AERadioTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            OS_ThreadSleep(2000);
        }
    }
    else if (IsAmbienceTrackActive())
    {
        StopAmbienceTrack(true);
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
    }
    else if (AECutsceneTrackManager.IsCutsceneTrackActive())
    {
        AECutsceneTrackManager.StopCutsceneTrack();

        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            OS_ThreadSleep(2000);
        }
    }

    m_CollisionAudioEntity.Reset();
    AERadioTrackManager.Reset();
    AEAmbienceTrackManager.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    if (m_pGlobalWeaponAudioEntity)
        m_pGlobalWeaponAudioEntity->Reset();

    CAEWeatherAudioEntity::StaticReset();

    CAEPedSpeechAudioEntity::Reset();

    CAEPoliceScannerAudioEntity::Reset();

    AESoundManager.Reset();
    AESoundManager.Service();
    AESoundManager.PauseManually(true);

    m_nActiveRadioStationBeforeCutscene = -1;
    m_bPlayingMissionCompleteTrack = m_bStoppingMissionCompleteTrack = false;
}

void CAudioEngine::ResetSoundEffects()
{
    AESoundManager.Service();

    m_CollisionAudioEntity.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    CAEWeatherAudioEntity::StaticReset();

    CAEPedSpeechAudioEntity::Reset();

    AESoundManager.Reset();
    AESoundManager.Service();
    AESoundManager.PauseManually(true);
}

void CAudioEngine::ResetStatistics()
{
    AERadioTrackManager.ResetStatistics();
}

void CAudioEngine::Restart()
{
    AESoundManager.PauseManually(false);
}

void CAudioEngine::Shutdown()
{
    if (IsRadioOn())
        AERadioTrackManager.StopRadio(NULL, true);
    else if (IsAmbienceTrackActive())
        StopAmbienceTrack(true);
    else if (AECutsceneTrackManager.IsCutsceneTrackActive())
        AECutsceneTrackManager.StopCutsceneTrack();

    m_CollisionAudioEntity.Reset();
    AERadioTrackManager.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    CAEWeatherAudioEntity::StaticReset();

    CAEPedSpeechAudioEntity::Reset();

    delete m_pGlobalWeaponAudioEntity;

    AESoundManager.Reset();
    AESoundManager.Terminate();

    AEAudioHardware.Terminate();

    delete[] CAEAudioEntity::m_pAudioEventVolumes;
    CAEAudioEntity::m_pAudioEventVolumes = NULL;
}

void CAudioEngine::SetMusicMasterVolume(Int8 Volume)
{
    AEAudioHardware.SetMusicMasterScalingFactor(Volume * (1.0f / AE_MASTER_VOLUME_STEPS));
}

void CAudioEngine::SetEffectsMasterVolume(Int8 Volume)
{
    AEAudioHardware.SetEffectsMasterScalingFactor(Volume * (1.0f / AE_MASTER_VOLUME_STEPS));
}

void CAudioEngine::SetMusicFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetMusicFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetEffectsFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetEffectsFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetStreamFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetStreamFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetNonStreamFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetNonStreamFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::DisableEffectsLoading()
{
    AEAudioHardware.DisableEffectsLoading();
}

void CAudioEngine::EnableEffectsLoading()
{
    AEAudioHardware.EnableEffectsLoading();
}

void CAudioEngine::ReportFrontendAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScaling)
{
    m_FrontendAudioEntity.AddAudioEvent(AudioEvent, fVolumeOffsetdB, fFrequencyScaling);
}

void CAudioEngine::ReportCollision(CEntity *pEntityA, CEntity *pEntityB, UInt8 SurfaceA, UInt8 SurfaceB,
                                   CVector &vPosition, CVector *pvNormal, float fImpulseMagnitude, float fRelVelSqr,
                                   Bool8 bForceOneShot, Bool8 bForceLooping)
{
    m_CollisionAudioEntity.ReportCollision(pEntityA, pEntityB, SurfaceA, SurfaceB, vPosition, pvNormal,
                                           fImpulseMagnitude, fRelVelSqr, bForceOneShot, bForceLooping);
}

void CAudioEngine::ReportBulletHit(CEntity *pHitEntity, UInt8 HitSurface, CVector &vPosition, float fAngleOfIncidence)
{
    m_CollisionAudioEntity.ReportBulletHit(pHitEntity, HitSurface, vPosition, fAngleOfIncidence);
}

void CAudioEngine::ReportObjectDestruction(CEntity *pEntity)
{
    m_CollisionAudioEntity.ReportObjectDestruction(pEntity);
}

void CAudioEngine::ReportGlassCollisionEvent(tAudioEvent AudioEvent, CVector &vPosition)
{
    m_CollisionAudioEntity.ReportGlassCollisionEvent(AudioEvent, vPosition, 0);
}

void CAudioEngine::ReportWaterSplash(CPhysical *pPhysical, float fForcedVolumeOffsetdB, Bool8 bForceSplash)
{
    m_CollisionAudioEntity.ReportWaterSplash(pPhysical, fForcedVolumeOffsetdB, bForceSplash);
}

void CAudioEngine::ReportWaterSplash(CVector vPosition, float fForcedVolumeOffsetdB)
{
    m_CollisionAudioEntity.ReportWaterSplash(vPosition, fForcedVolumeOffsetdB);
}

void CAudioEngine::ReportWeaponEvent(tAudioEvent AudioEvent, eWeaponType WeaponType, CPhysical *pParentPhysical)
{
    m_pGlobalWeaponAudioEntity->AddAudioEvent(AudioEvent, WeaponType, pParentPhysical);
}

void CAudioEngine::ReportDoorMovement(CPhysical *pDoor)
{
    m_GlobalDoorAudioEntity.AddAudioEvent(AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING, pDoor);
}

void CAudioEngine::StartRadio(Int8 Station, Int8 BassSetting)
{
#ifdef SAMP_BUILD
    (void)Station;
    (void)BassSetting;
    return;
#endif
    if (GetBeatTrackStatus() == CUTSCENE_TRACK_STOPPED)
        AERadioTrackManager.StartRadio(Station, BassSetting, 0.0f, false);
}

void CAudioEngine::StartRadio(tVehicleAudioSettings *pSettings)
{
#ifdef SAMP_BUILD
    (void)pSettings;
    return;
#endif
    if (GetBeatTrackStatus() == CUTSCENE_TRACK_STOPPED || m_bPlayingMissionCompleteTrack)
        AERadioTrackManager.StartRadio(pSettings);
}

void CAudioEngine::StopRadio(tVehicleAudioSettings *pSettings, Bool8 bForceStop)
{
    AERadioTrackManager.StopRadio(pSettings, bForceStop);
}

void CAudioEngine::RetuneRadio(Int8 Station)
{
#ifdef SAMP_BUILD
    (void)Station;
    return;
#endif
    if (GetBeatTrackStatus() == CUTSCENE_TRACK_STOPPED)
        AERadioTrackManager.RetuneRadio(Station);
}

void CAudioEngine::SetRadioAutoRetuneOnOff(Bool8 On)
{
    AERadioTrackManager.SetRadioAutoRetuneOnOff(On);
}

void CAudioEngine::SetBassEnhanceOnOff(Bool8 On)
{
    AERadioTrackManager.SetBassEnhanceOnOff(On);
}

void CAudioEngine::SetRadioBassSetting(Int8 Setting)
{
    AERadioTrackManager.SetBassSetting(Setting, 1.0f);
}

void CAudioEngine::InitialiseRadioStationID(Int8 Station)
{
    AERadioTrackManager.InitialiseRadioStationID(Station);
}

Bool8 CAudioEngine::IsRadioOn()
{
    return AERadioTrackManager.IsRadioOn();
}

Bool8 CAudioEngine::HasRadioRetuneJustStarted()
{
    return AERadioTrackManager.HasRadioRetuneJustStarted();
}

Bool8 CAudioEngine::IsRadioRetuneInProgress()
{
    return m_FrontendAudioEntity.IsRadioTuneSoundActive();
}

GxtChar *CAudioEngine::GetRadioStationName(Int8 Station)
{
    return AERadioTrackManager.GetRadioStationName(Station);
}

void CAudioEngine::GetRadioStationNameKey(Int8 Station, char *KeyName)
{
    AERadioTrackManager.GetRadioStationNameKey(Station, KeyName);
}

Int32 *CAudioEngine::GetRadioStationListenTimes()
{
    return AERadioTrackManager.GetRadioStationListenTimes();
}

void CAudioEngine::DisplayRadioStationName()
{
#ifdef SAMP_BUILD
    return;
#endif
    AERadioTrackManager.DisplayRadioStationName();
}

Int8 CAudioEngine::GetCurrentRadioStationID()
{
    return AERadioTrackManager.GetCurrentRadioStationID();
}

Bool8 CAudioEngine::IsVehicleRadioActive()
{
    return AERadioTrackManager.IsVehicleRadioActive();
}

void CAudioEngine::PlayRadioAnnouncement(UInt32 AnnouncementID)
{
}

void CAudioEngine::PreloadCutsceneTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    if (IsRadioOn())
    {
        m_nActiveRadioStationBeforeCutscene = AERadioTrackManager.GetCurrentRadioStationID();
        AERadioTrackManager.StopRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio(), true);
        ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);

        while (IsRadioOn())
        {
            AERadioTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            OS_ThreadSleep(2000);
        }
    }
    else if (IsAmbienceTrackActive())
    {
        StopAmbienceTrack(true);
    }
    else
    {
        if (AECutsceneTrackManager.IsCutsceneTrackActive())
            AECutsceneTrackManager.StopCutsceneTrack();

        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            OS_ThreadSleep(2000);
        }
    }

    AECutsceneTrackManager.PreloadCutsceneTrack(TrackID, bWaitForPreload);
}

void CAudioEngine::PlayPreloadedCutsceneTrack()
{
    AECutsceneTrackManager.PlayPreloadedCutsceneTrack();
}

void CAudioEngine::StopCutsceneTrack(Bool8 bWaitForFinish)
{
    AECutsceneTrackManager.StopCutsceneTrack();

    if (bWaitForFinish)
    {
        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            OS_ThreadSleep(2000);
        }

        if (m_nActiveRadioStationBeforeCutscene >= 0)
        {
            if (AERadioTrackManager.IsVehicleRadioActive())
                AERadioTrackManager.StartRadio(m_nActiveRadioStationBeforeCutscene, 0, 0.0f, false);
            m_nActiveRadioStationBeforeCutscene = -1;
        }
        else if (IsVehicleRadioActive())
        {
            AERadioTrackManager.StartRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio());
        }
        m_bPlayingMissionCompleteTrack = false;
    }
    else if (m_bPlayingMissionCompleteTrack)
    {
        m_bStoppingMissionCompleteTrack = true;
        m_bPlayingMissionCompleteTrack = false;
    }
}

Bool8 CAudioEngine::IsCutsceneTrackActive()
{
    return AECutsceneTrackManager.IsCutsceneTrackActive();
}

Int8 CAudioEngine::GetCutsceneTrackStatus()
{
    return AECutsceneTrackManager.GetCutsceneTrackStatus();
}

void CAudioEngine::PreloadBeatTrack(Int16 BeatTrack)
{
    if (IsRadioOn())
    {
        m_nActiveRadioStationBeforeCutscene = AERadioTrackManager.GetCurrentRadioStationID();
        AERadioTrackManager.StopRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio(), true);
        ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);

        while (IsRadioOn())
        {
            AERadioTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            OS_ThreadSleep(2000);
        }
    }
    else if (IsAmbienceTrackActive())
    {
        StopAmbienceTrack(true);
    }
    else
    {
        if (AECutsceneTrackManager.IsCutsceneTrackActive())
            AECutsceneTrackManager.StopCutsceneTrack();

        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            OS_ThreadSleep(2000);
        }
    }

    AECutsceneTrackManager.PreloadBeatTrack(BeatTrack, false);
}

Int8 CAudioEngine::GetBeatTrackStatus()
{
    return AECutsceneTrackManager.GetCutsceneTrackStatus();
}

void CAudioEngine::PlayPreloadedBeatTrack(Bool8 bIsMissionComplete)
{
    PlayPreloadedCutsceneTrack();
    m_bPlayingMissionCompleteTrack = bIsMissionComplete;
}

void CAudioEngine::StopBeatTrack()
{
    StopCutsceneTrack(true);
}

tBeatInfo *CAudioEngine::GetBeatInfo()
{
    AEAudioHardware.GetBeatInfo(&m_BeatInfo);
    return &m_BeatInfo;
}

bool CAudioEngine::IsBeatInfoPresent()
{
    tBeatInfo *beatInfo = GetBeatInfo();
    return beatInfo->bBeatInfoPresent != 0;
}

void CAudioEngine::PauseBeatTrack(Bool8 On)
{
    AECutsceneTrackManager.PauseTrack(On);
}

Bool8 CAudioEngine::IsAmbienceTrackActive()
{
    return AEAmbienceTrackManager.IsAmbienceTrackActive();
}

void CAudioEngine::StopAmbienceTrack(Bool8 bWaitForFinish)
{
    AEAmbienceTrackManager.StopAmbienceTrack();

    if (bWaitForFinish)
    {
        while (IsAmbienceTrackActive())
        {
            AEAmbienceTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            OS_ThreadSleep(2000);
        }
    }
}

Bool8 CAudioEngine::DoesAmbienceTrackOverrideRadio()
{
    return AEAmbienceTrackManager.DoesAmbienceTrackOverrideRadio();
}

Bool8 CAudioEngine::IsAmbienceRadioActive()
{
    return AEAmbienceTrackManager.IsAmbienceRadioActive();
}

void CAudioEngine::PreloadMissionAudio(UInt8 Slot, tAudioEvent ScriptSlotAudioEvent)
{
    m_ScriptAudioEntity.PreloadMissionAudio(Slot, ScriptSlotAudioEvent);
}

UInt8 CAudioEngine::GetMissionAudioLoadingStatus(UInt8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioLoadingStatus(Slot);
}

void CAudioEngine::PlayLoadedMissionAudio(UInt8 Slot)
{
    m_ScriptAudioEntity.PlayLoadedMissionAudio(Slot);
}

Bool8 CAudioEngine::IsMissionAudioSampleFinished(UInt8 Slot)
{
    return m_ScriptAudioEntity.IsMissionAudioSampleFinished(Slot);
}

tAudioEvent CAudioEngine::GetMissionAudioEvent(UInt8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioEvent(Slot);
}

CVector *CAudioEngine::GetMissionAudioPosition(UInt8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioPosition(Slot);
}

void CAudioEngine::ClearMissionAudio(UInt8 Slot)
{
    m_ScriptAudioEntity.ClearMissionAudio(Slot);
}

void CAudioEngine::SetMissionAudioPosition(UInt8 Slot, CVector &vPosition)
{
    m_ScriptAudioEntity.SetMissionAudioPosition(Slot, vPosition);
}

void CAudioEngine::AttachMissionAudioToPed(UInt8 Slot, CPed *pPed)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, (CPhysical *)pPed);
}

void CAudioEngine::AttachMissionAudioToObject(UInt8 Slot, CObject *pObject)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, (CPhysical *)pObject);
}

void CAudioEngine::AttachMissionAudioToPhysical(UInt8 Slot, CPhysical *pPhysical)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, pPhysical);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CVector &vPosition)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, vPosition);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CObject *pObject)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical *)pObject, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CPed *pPed)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical *)pPed, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CVehicle *pVehicle)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical *)pVehicle, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CPhysical *pPhysical, float fVolumeOffsetdB,
                                           float fFrequencyScaling)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, pPhysical, fVolumeOffsetdB, fFrequencyScaling);
}

void CAudioEngine::SayPedless(tAudioEvent AudioEvent, Int16 GlobalSpeechContext, CEntity *pEntityAttachedTo,
                              UInt32 StartTimeDelay, float Probability, Bool8 OverideSilence, Bool8 bForceAudible,
                              Bool8 bFrontEnd)
{
#ifdef SAMP_BUILD
    (void)AudioEvent;
    (void)GlobalSpeechContext;
    (void)pEntityAttachedTo;
    (void)StartTimeDelay;
    (void)Probability;
    (void)OverideSilence;
    (void)bForceAudible;
    (void)bFrontEnd;
    return;
#endif
    m_PedlessSpeechAudioEntity.AddSayEvent(AudioEvent, GlobalSpeechContext, pEntityAttachedTo, StartTimeDelay,
                                           Probability, OverideSilence, bForceAudible, bFrontEnd);
}

void CAudioEngine::DisablePoliceScanner(Bool8 bCurtail, Bool8 bInstantCurtail)
{
    CAEPoliceScannerAudioEntity::DisableScanner(bCurtail, bInstantCurtail);
}

void CAudioEngine::EnablePoliceScanner()
{
    CAEPoliceScannerAudioEntity::EnableScanner();
}

void CAudioEngine::StopPoliceScanner(Bool8 bInstantStop)
{
    CAEPoliceScannerAudioEntity::StopScanner(bInstantStop);
}

void CAudioEngine::StartLoadingTune()
{
    m_FrontendAudioEntity.AddAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_START, 0.0f, 1.0f);
    AESoundManager.Service();
}

void CAudioEngine::PauseAllSounds()
{
    AEAudioHardware.PauseAllSounds();
}

void CAudioEngine::ResumeAllSounds()
{
    AEAudioHardware.ResumeAllSounds();
}
