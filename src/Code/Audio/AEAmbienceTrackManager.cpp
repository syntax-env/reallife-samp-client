#include "AEAmbienceTrackManager.h"
#include "AEAudioEnvironment.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AEStreamingChannel.h"
#include "AERadioTrackManager.h"
#include "AudioEngine.h"
#include "AudioTracks.h"
#include "RadioStations.h"
#include "audiozones.h"
#include "PC/GameAudioEvents.h"
#include "../Control/gamelogic.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"

// name ours, not the original's (unconfirmed)
#define AMBIENCE_RESUME_SKIP_MS 7000  // a resumed ambience picks up at least this far past where it stopped
#define AMBIENCE_RANDOM_START_MAX_MS 600000
#define AMBIENCE_MAX_VOLUME_DB -6.0f

enum eAmbienceStreams
{
    AMBIENCE_STREAM,
};

// defined in AudioEngine.cpp
bool IsPostLoading();

CAEAmbienceTrackManager AEAmbienceTrackManager;

void CAEAmbienceTrackManager::Service(int TrackPlayTime)
{
    int PlayTime, StreamIndex;

    if (!AudioEngine.IsCutsceneTrackActive() && !CTimer::m_UserPause && !CTimer::m_CodePause &&
        !FrontEndMenuManager.m_MainMenu && !CLoadingScreen::IsActive())
        UpdateAmbienceTrackAndVolume();

    switch (m_nAmbienceStatus)
    {
    case AMBIENCE_STARTING:
        if (!IsPostLoading())
        {
            if (m_bStartAmbienceAtBeginning)
                PlayTime = 0;
            else if (m_nPreviousAmbiencePlayTimeMs >= 0)
            {
                PlayTime = m_nPreviousAmbiencePlayTimeMs;
                if (m_nPreviousAmbienceStopTimeMs)
                    PlayTime += CTimer::GetTimeInMilliseconds() - m_nPreviousAmbienceStopTimeMs;
                PlayTime = MAX(PlayTime, m_nPreviousAmbiencePlayTimeMs + AMBIENCE_RESUME_SKIP_MS);
            }
            else
            {
                PlayTime = CAEAudioUtility::GetRandomNumberInRange(0, AMBIENCE_RANDOM_START_MAX_MS);
            }
            AEAudioHardware.PlayTrack(m_RequestedSettings.TrackID, -1, PlayTime, m_RequestedSettings.TrackFlags, false,
                                      false);
            m_nAmbienceStatus = AMBIENCE_WAITING_TO_PLAY;
        }
        break;
    case AMBIENCE_WAITING_TO_PLAY:
        if (TrackPlayTime == -2)
            m_nAmbienceStatus = AMBIENCE_READY_TO_PLAY;
        break;
    case AMBIENCE_READY_TO_PLAY:
        StartTrackPlayback();
        m_nAmbienceStatus = AMBIENCE_PLAYING;
        break;
    case AMBIENCE_PLAYING:
        CheckForPause();
        AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, AMBIENCE_STREAM, m_fAmbienceVolume, false);
        break;
    case AMBIENCE_STOPPING:
        if (m_RequestedSettings.TrackID == m_nSpecialMissionAmbienceTrackID)
        {
            m_nPreviousAmbiencePlayTimeMs = -1;
            m_nPreviousAmbienceStopTimeMs = 0;
        }
        else
        {
            m_nPreviousAmbiencePlayTimeMs = TrackPlayTime;
            m_nPreviousAmbienceStopTimeMs = CTimer::GetTimeInMilliseconds();
        }
        m_fAmbienceVolume = AE_VOLUME_SILENT_DB;
        AEAudioHardware.StopTrack();
        m_nAmbienceStatus = AMBIENCE_WAITING_TO_STOP;
        break;
    case AMBIENCE_STOPPING_SILENCED:
        AEAudioHardware.StopSound(m_nHardwareClientHandle, AMBIENCE_STREAM);
        m_nAmbienceStatus = AMBIENCE_STOPPING_CHANNELS_STOPPED;
        break;
    case AMBIENCE_STOPPING_CHANNELS_STOPPED:
        AEAudioHardware.StopTrack();
        m_nAmbienceStatus = AMBIENCE_WAITING_TO_STOP;
        break;
    case AMBIENCE_WAITING_TO_STOP:
        if (TrackPlayTime == STREAM_STATUS_STOPPED)
            m_nAmbienceStatus = AMBIENCE_STOPPED;
        else if (TrackPlayTime == STREAM_STATUS_PAUSED || TrackPlayTime == STREAM_STATUS_READY)
            AEAudioHardware.StopTrack();
        break;
    }
}

void CAEAmbienceTrackManager::Reset()
{
    m_nSpecialMissionAmbienceTrackID = -1;
    m_bOverrideRadio = false;
    m_bLastAmbienceOverrodeRadio = false;
    m_nPreviousAmbiencePlayTimeMs = -1;
    m_nPreviousAmbienceStopTimeMs = 0;
    m_bStartAmbienceAtBeginning = false;
    m_nAmbienceRadioStation = -1;
}

void CAEAmbienceTrackManager::StopAmbienceTrack()
{
    if ((m_nAmbienceStatus <= AMBIENCE_PLAYING) && (m_nAmbienceStatus >= AMBIENCE_STARTING))
    {
        m_nAmbienceStatus = AMBIENCE_STOPPING;
    }

    m_bOverrideRadio = false;
    m_bLastAmbienceOverrodeRadio = false;
    m_bStartAmbienceAtBeginning = false;
}

Bool8 CAEAmbienceTrackManager::IsAmbienceTrackActive()
{
    if (m_nAmbienceStatus == AMBIENCE_STOPPED)
        return false;
    return true;
}

Int8 CAEAmbienceTrackManager::GetAmbienceTrackStatus()
{
    Int8 TrackStatus;

    switch (m_nAmbienceStatus)
    {
    case AMBIENCE_STARTING:
    case AMBIENCE_WAITING_TO_PLAY:
        TrackStatus = AMBIENCE_TRACK_LOADING;
        break;
    case AMBIENCE_READY_TO_PLAY:
        TrackStatus = AMBIENCE_TRACK_LOADED;
        break;
    case AMBIENCE_PLAYING:
        TrackStatus = AMBIENCE_TRACK_PLAYING;
        break;
    case AMBIENCE_STOPPING:
    case AMBIENCE_STOPPING_SILENCED:
    case AMBIENCE_STOPPING_CHANNELS_STOPPED:
    case AMBIENCE_WAITING_TO_STOP:
        TrackStatus = AMBIENCE_TRACK_STOPPING;
        break;
    default:
        TrackStatus = AMBIENCE_TRACK_STOPPED;
        break;
    }

    return TrackStatus;
}

Bool8 CAEAmbienceTrackManager::IsAmbienceRadioActive()
{
    if (m_nAmbienceRadioStation < 0)
        return false;
    return true;
}

void CAEAmbienceTrackManager::PlaySpecialMissionAmbienceTrack(int TrackID)
{
    m_nSpecialMissionAmbienceTrackID = TrackID;
}

void CAEAmbienceTrackManager::StopSpecialMissionAmbienceTrack()
{
    StopAmbienceTrack();

    m_nSpecialMissionAmbienceTrackID = -1;
    m_bOverrideRadio = false;
    m_bLastAmbienceOverrodeRadio = false;
    m_nPreviousAmbiencePlayTimeMs = -1;
    m_nPreviousAmbienceStopTimeMs = 0;
    m_bStartAmbienceAtBeginning = false;
    m_nAmbienceRadioStation = -1;
}

void CAEAmbienceTrackManager::UpdateAmbienceTrackAndVolume()
{
    Bool8 bFadeOut = false;
    Int8 AmbienceRadioStationLastFrame;
    Int16 AudioZoneSound = -1;
    int NewAmbienceTrackID = -1;
    float fMaxAudioZoneVolume = AMBIENCE_MAX_VOLUME_DB;
    CVector vAudioZoneCentre, vRelativePosition;

    m_bOverrideRadio = false;
    m_bStartAmbienceAtBeginning = false;
    AmbienceRadioStationLastFrame = m_nAmbienceRadioStation;
    m_nAmbienceRadioStation = -1;

    if (m_nSpecialMissionAmbienceTrackID >= 0)
    {
        NewAmbienceTrackID = m_nSpecialMissionAmbienceTrackID;
        m_bStartAmbienceAtBeginning = true;
        m_bOverrideRadio = true;
    }
    else if (CWeather::Sandstorm > 0.0f)
    {
        bFadeOut = true;
        if (CGame::currArea == AREA_MAIN_MAP && !CCullZones::PlayerNoRain() && !CCullZones::CamNoRain())
        {
            NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_SANDSTORM;
            fMaxAudioZoneVolume = fMaxAudioZoneVolume + (20.0f * CMaths::Log10(CWeather::Sandstorm));
        }
    }

    if (NewAmbienceTrackID < 0)
    {
        if (CAudioZones::m_NumActiveSpheres > 0)
        {
            AudioZoneSound = CAudioZones::m_aSpheres[CAudioZones::m_aActiveSpheres[0]].m_Sound;
            vAudioZoneCentre = CAudioZones::m_aSpheres[CAudioZones::m_aActiveSpheres[0]].m_Coors;
        }
        else if (CAudioZones::m_NumActiveBoxes > 0)
        {
            AudioZoneSound = CAudioZones::m_aBoxes[CAudioZones::m_aActiveBoxes[0]].m_Sound;
        }

        if (AudioZoneSound >= 0)
        {
            switch (AudioZoneSound)
            {
            case 41:
                m_bOverrideRadio = true;
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_STADIUM;
                break;
            case 5:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_BEACHPARTY;
                CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, &vAudioZoneCentre);
                fMaxAudioZoneVolume = fMaxAudioZoneVolume +
                                      CAEAudioEnvironment::GetDistanceAttenuation(vRelativePosition.Magnitude() / 5.0f);
                break;
            case 13:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_LOUD;
                CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, &vAudioZoneCentre);
                fMaxAudioZoneVolume = fMaxAudioZoneVolume +
                                      CAEAudioEnvironment::GetDistanceAttenuation(vRelativePosition.Magnitude() / 5.0f);
                m_bOverrideRadio = true;
                break;
            case 10:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_AWARDCEREMONY;
                CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, &vAudioZoneCentre);
                fMaxAudioZoneVolume = fMaxAudioZoneVolume +
                                      CAEAudioEnvironment::GetDistanceAttenuation(vRelativePosition.Magnitude() / 5.0f);
                break;
            case 4:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_BISTRO;
                if (TheCamera.GetPosition().z <= 1372.0f)
                    fMaxAudioZoneVolume = fMaxAudioZoneVolume - ((1372.0f - TheCamera.GetPosition().z) * 9.0f);
                break;
            case 37:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_BISTRO2;
                m_bStartAmbienceAtBeginning = true;
                break;
            case 8:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_REFINERY;
                break;
            case 12:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_SHIPDECK;
                break;
            case 15:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_RADIOROOM;
                break;
            case 17:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_CASINO;
                break;
            case 19:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_AREA69;
                break;
            case 20:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_ABATTOIR;
                break;
            case 21:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_7_11;
                break;
            case 23:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_DAMGENERATORSINTERIOR;
                break;
            case 24:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_OFFTRACKBETTING;
                break;
            case 25:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_OFFICE;
                break;
            case 26:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_HOUSE;
                break;
            case 28:
            case 29:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_CLUB;
                break;
            case 34:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_PLEASUREDOMES;
                break;
            case 36:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_JETINT;
                break;
            case 39:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_POLICE_STATION;
                break;
            case 44:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_FASTFOOD;
                break;
            case 48:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_AMMUNATION;
                break;
            case 50:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_WAREHOUSE;
                break;
            case 51:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_JETINT_CARGO;
                break;
            case 64:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_ELECTRICAL_STORE;
                break;
            case 66:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_STRIP_CLUB;
                break;
            case 67:
                NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_STRIP_CLUB2;
                break;
            case 52:
                m_nAmbienceRadioStation = RS_CLASSIC_HIP_HOP;
                break;
            case 53:
                m_nAmbienceRadioStation = RS_COUNTRY;
                break;
            case 54:
                m_nAmbienceRadioStation = RS_CLASSIC_ROCK;
                break;
            case 55:
                m_nAmbienceRadioStation = RS_DISCO_FUNK_SOUL;
                break;
            case 56:
                m_nAmbienceRadioStation = RS_HOUSE_CLASSICS;
                break;
            case 57:
                m_nAmbienceRadioStation = RS_MODERN_HIP_HOP;
                break;
            case 58:
                m_nAmbienceRadioStation = RS_MODERN_ROCK;
                break;
            case 59:
                m_nAmbienceRadioStation = RS_NEW_JACK_SWING;
                break;
            case 60:
                m_nAmbienceRadioStation = RS_REGGAE;
                break;
            case 61:
                m_nAmbienceRadioStation = RS_RARE_GROOVE;
                break;
            case 62:
                m_nAmbienceRadioStation = RS_TALK;
                break;
            case 30:
                m_nAmbienceRadioStation = CStats::FindMostFavoriteRadioStation();
                break;
            }
        }
    }

    if (m_nAmbienceRadioStation >= 0)
    {
        if (AudioEngine.IsRadioOn() == false)
            AudioEngine.StartRadio(m_nAmbienceRadioStation, BASS_CUT);
        else if (AudioEngine.GetCurrentRadioStationID() != m_nAmbienceRadioStation)
            AudioEngine.StopRadio(NULL, false);
        return;
    }
    else if (AmbienceRadioStationLastFrame >= 0)
    {
        if (AudioEngine.IsRadioOn())
            AudioEngine.StopRadio(NULL, false);
        return;
    }

    if (AudioEngine.IsRadioOn())
    {
        if (m_bOverrideRadio)
        {
            AudioEngine.StopRadio(NULL, false);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        }
        m_bLastAmbienceOverrodeRadio = m_bOverrideRadio;
        return;
    }

    if (NewAmbienceTrackID >= 0)
    {
        if (NewAmbienceTrackID == m_nSpecialMissionAmbienceTrackID)
        {
            if (!IsAmbienceTrackActive())
            {
                m_RequestedSettings.TrackID = NewAmbienceTrackID;
                m_nAmbienceStatus = AMBIENCE_STARTING;
                m_fAmbienceVolume = -2.0f;
                m_fAmbienceFrequencyScalingFactor = 1.0f;
            }
            else if (m_RequestedSettings.TrackID != NewAmbienceTrackID)
                StopAmbienceTrack();
        }
        else if (!IsAmbienceTrackActive())
        {
            m_RequestedSettings.TrackID = NewAmbienceTrackID;
            m_nAmbienceStatus = AMBIENCE_STARTING;
            m_fAmbienceVolume = -34.0f;
            m_fAmbienceFrequencyScalingFactor = 1.0f;
        }
        else if (m_RequestedSettings.TrackID != NewAmbienceTrackID)
        {
            if (m_fAmbienceVolume > -40.0f)
                m_fAmbienceVolume -= 0.4f;
            else
                StopAmbienceTrack();
        }
        else
        {
            m_fAmbienceVolume = MIN(m_fAmbienceVolume + 1.0f, fMaxAudioZoneVolume);
        }
    }
    else
    {
        float fWaterAmbienceVolume = 0.0f;
        float fWaterAmbienceFrequencyScalingFactor = 0.0f;

        if (CWeather::UnderWaterness >= 0.5f)
        {
            fWaterAmbienceVolume = 14.0f;
            fWaterAmbienceFrequencyScalingFactor = 0.0625f;
        }
        else
        {
            fWaterAmbienceVolume =
                -12.0f + CAEAudioEnvironment::GetDistanceAttenuation(
                             CMaths::Sqrt(CMaths::Sqr(TheCamera.DistanceToWater) +
                                          CMaths::Sqr(TheCamera.GetPosition().z - TheCamera.HeightOfNearestWater)) /
                             1.75f);
            fWaterAmbienceFrequencyScalingFactor = 1.0f;
        }

        if (fWaterAmbienceVolume > -34.0f && !IsPostLoading())
        {
            if (!IsAmbienceTrackActive())
            {
                m_RequestedSettings.TrackID = AUDIO_TRACK_AMBIENCE_WATER;
                m_nAmbienceStatus = AMBIENCE_STARTING;
                m_fAmbienceVolume = -34.0f;
                m_fAmbienceFrequencyScalingFactor = CWeather::UnderWaterness >= 0.5f ? 0.0625f : 1.0f;
            }
            else if (m_RequestedSettings.TrackID != AUDIO_TRACK_AMBIENCE_WATER)
            {
                if (m_fAmbienceVolume > -40.0f)
                    m_fAmbienceVolume -= 0.4f;
                else
                    StopAmbienceTrack();
            }
            else if (fWaterAmbienceVolume > m_fAmbienceVolume)
            {
                m_fAmbienceVolume = MIN(m_fAmbienceVolume + 1.0f, fWaterAmbienceVolume);
            }
            else if (fWaterAmbienceVolume < m_fAmbienceVolume)
            {
                m_fAmbienceVolume = MAX(m_fAmbienceVolume - 1.0f, fWaterAmbienceVolume);
            }

            if (fWaterAmbienceFrequencyScalingFactor > m_fAmbienceFrequencyScalingFactor)
            {
                m_fAmbienceFrequencyScalingFactor =
                    MIN(m_fAmbienceFrequencyScalingFactor + 0.25f, fWaterAmbienceFrequencyScalingFactor);
            }
            else if (fWaterAmbienceFrequencyScalingFactor < m_fAmbienceFrequencyScalingFactor)
            {
                m_fAmbienceFrequencyScalingFactor =
                    MAX(m_fAmbienceFrequencyScalingFactor - 0.25f, fWaterAmbienceFrequencyScalingFactor);
            }
        }
        else if (CGameLogic::LaRiotsActiveHere() && CGame::currArea == AREA_MAIN_MAP)
        {
            NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_RIOT;
            fMaxAudioZoneVolume = -12.0f;

            if (!IsAmbienceTrackActive())
            {
                m_RequestedSettings.TrackID = NewAmbienceTrackID;
                m_nAmbienceStatus = AMBIENCE_STARTING;
                m_fAmbienceVolume = -34.0f;
                m_fAmbienceFrequencyScalingFactor = 1.0f;
            }
            else if (m_RequestedSettings.TrackID != NewAmbienceTrackID)
            {
                if (m_fAmbienceVolume > -40.0f)
                    m_fAmbienceVolume -= 0.4f;
                else
                    StopAmbienceTrack();
            }
            else
            {
                m_fAmbienceVolume = MIN(m_fAmbienceVolume + 1.0f, fMaxAudioZoneVolume);
            }
        }
        else if (IsAmbienceTrackActive())
        {
            if (m_RequestedSettings.TrackID == AUDIO_TRACK_AMBIENCE_WATER)
            {
                if (fWaterAmbienceVolume < -40.0f)
                    StopAmbienceTrack();
                m_fAmbienceVolume = AE_VOLUME_SILENT_DB;
            }
            else
            {
                if (bFadeOut && m_fAmbienceVolume > -40.0f)
                    m_fAmbienceVolume -= 0.4f;
                else
                {
                    StopAmbienceTrack();
                    if (AudioEngine.IsVehicleRadioActive())
                        AudioEngine.StartRadio(AudioEngine.GetCurrentRadioStationID(), BASS_NORMAL);
                }
            }
            m_fAmbienceFrequencyScalingFactor = 1.0f;
        }
    }
}

void CAEAmbienceTrackManager::StartTrackPlayback()
{
    AEAudioHardware.DisableBassEq();
    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, AMBIENCE_STREAM, m_fAmbienceVolume, false);
    AEAudioHardware.SetChannelFlags(m_nHardwareClientHandle, AMBIENCE_STREAM, 0x21);
    AEAudioHardware.StartTrackPlayback();
}

void CAEAmbienceTrackManager::CheckForPause()
{
    float fFrequencyScalingFactor;

    if (CTimer::m_UserPause || CTimer::m_CodePause || FrontEndMenuManager.m_MainMenu)
        fFrequencyScalingFactor = 0.0f;
    else
        fFrequencyScalingFactor = m_fAmbienceFrequencyScalingFactor;

    AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, AMBIENCE_STREAM, fFrequencyScalingFactor);
    AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, AMBIENCE_STREAM, fFrequencyScalingFactor);
}
