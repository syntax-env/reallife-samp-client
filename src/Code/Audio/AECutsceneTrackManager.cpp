#include "AECutsceneTrackManager.h"
#include "AEAudioHardware.h"
#include "AEStreamingChannel.h"
#include "../Core/Timer.h"
#include "../../OSWrapper/OS_BASE/OS/OSThread.h"

// name ours, not the original's (unconfirmed)
#define CUTSCENE_TRACK_POST_LOADING_MS 30000

// defined in AudioEngine.cpp
void SetPostLoadingTimer(int Time);

// from the DWARF (AECutsceneTrackManager.cpp:24): the cutscene track's one channel
enum eCutsceneStreams
{
    CUTSCENE_STREAM,
};

Int16 gBeatTrackLookup[14] = {180, 175, 178, 179, 178, 175, 175, 175, 175, 176, 184, 183, 182, 181};

CAECutsceneTrackManager AECutsceneTrackManager;

void CAECutsceneTrackManager::Service(int TrackPlayTime)
{
    int StreamIndex = 0;  // unused
    int OldPlayTime;

    m_ActiveSettings.PlayTime = TrackPlayTime;
    m_ActiveSettings.TrackLengthMs = AEAudioHardware.GetTrackLengthMs();
    m_ActiveSettings.PlayingTrackID = AEAudioHardware.GetPlayingTrackID();

    switch (m_nCutsceneStatus)
    {
    case CUTSCENE_STARTING:
        AEAudioHardware.PlayTrack(m_RequestedSettings.TrackID, -1, m_RequestedSettings.PlayTime,
                                  m_RequestedSettings.TrackFlags, false, false);
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_PLAY;
        break;
    case CUTSCENE_WAITING_TO_PLAY:
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_READY)
            m_nCutsceneStatus = CUTSCENE_READY_TO_PLAY;
        break;
    case CUTSCENE_READY_TO_PLAY:
        if (m_bStartCutscenePlayback)
        {
            StartTrackPlayback();
            m_nCutsceneStatus = CUTSCENE_PLAYING;
            m_bStartCutscenePlayback = false;
        }
        break;
    case CUTSCENE_STOPPING:
        AEAudioHardware.StopTrack();
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_STOP;
        break;
    case CUTSCENE_STOPPING_SILENCED:
        AEAudioHardware.StopSound(m_nHardwareClientHandle, CUTSCENE_STREAM);
        m_nCutsceneStatus = CUTSCENE_STOPPING_CHANNELS_STOPPED;
        break;
    case CUTSCENE_STOPPING_CHANNELS_STOPPED:
        AEAudioHardware.StopTrack();
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_STOP;
        break;
    case CUTSCENE_WAITING_TO_STOP:
        switch (m_ActiveSettings.PlayTime)
        {
        case STREAM_STATUS_STOPPED:
            m_nCutsceneStatus = CUTSCENE_STOPPED;
            break;
        // the stream is still paused or prepared, so the stop hasn't taken yet: send it again
        case STREAM_STATUS_PAUSED:
        case STREAM_STATUS_READY:
            AEAudioHardware.StopTrack();
            break;
        }
        break;
    case CUTSCENE_PLAYING:
        CheckForPause();
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED)
            m_nCutsceneStatus = CUTSCENE_STOPPED;
        break;
    }
}

void CAECutsceneTrackManager::PreloadCutsceneTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackID = TrackID;
    m_nCutsceneStatus = CUTSCENE_STARTING;

    SetPostLoadingTimer(CUTSCENE_TRACK_POST_LOADING_MS);
    AEAudioHardware.StopTrack();
    AEAudioHardware.Service();

    if (bWaitForPreload)
    {
        while (m_nCutsceneStatus != CUTSCENE_READY_TO_PLAY)
        {
            Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            OS_ThreadSleep(1000);
        }
    }

    SetPostLoadingTimer(CUTSCENE_TRACK_POST_LOADING_MS);
}

void CAECutsceneTrackManager::PlayPreloadedCutsceneTrack()
{
    m_bStartCutscenePlayback = true;
    m_bManuallyPauseTrack = false;
}

void CAECutsceneTrackManager::StopCutsceneTrack()
{
    switch (m_nCutsceneStatus)
    {
    case CUTSCENE_STARTING:
    case CUTSCENE_WAITING_TO_PLAY:
    case CUTSCENE_READY_TO_PLAY:
    case CUTSCENE_PLAYING:
        m_nCutsceneStatus = CUTSCENE_STOPPING;
        break;
    }

    m_bStartCutscenePlayback = false;
    m_bManuallyPauseTrack = false;
}

Bool8 CAECutsceneTrackManager::IsCutsceneTrackActive()
{
    return m_nCutsceneStatus != CUTSCENE_STOPPED;
}

Int8 CAECutsceneTrackManager::GetCutsceneTrackStatus()
{
    Int8 TrackStatus;

    switch (m_nCutsceneStatus)
    {
    case CUTSCENE_STARTING:
    case CUTSCENE_WAITING_TO_PLAY:
        TrackStatus = CUTSCENE_TRACK_LOADING;
        break;
    case CUTSCENE_READY_TO_PLAY:
        TrackStatus = CUTSCENE_TRACK_LOADED;
        break;
    case CUTSCENE_PLAYING:
        TrackStatus = CUTSCENE_TRACK_PLAYING;
        break;
    case CUTSCENE_STOPPING:
    case CUTSCENE_STOPPING_SILENCED:
    case CUTSCENE_STOPPING_CHANNELS_STOPPED:
    case CUTSCENE_WAITING_TO_STOP:
        TrackStatus = CUTSCENE_TRACK_STOPPING;
        break;
    default:
        TrackStatus = CUTSCENE_TRACK_STOPPED;
        break;
    }

    return TrackStatus;
}

void CAECutsceneTrackManager::PreloadBeatTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    PreloadCutsceneTrack(gBeatTrackLookup[TrackID], bWaitForPreload);
}

void CAECutsceneTrackManager::PauseTrack(Bool8 On)
{
    m_bManuallyPauseTrack = On;
}

void CAECutsceneTrackManager::StartTrackPlayback()
{
    AEAudioHardware.DisableBassEq();
    AEAudioHardware.SetChannelFlags(m_nHardwareClientHandle, CUTSCENE_STREAM, 0x27);
    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, CUTSCENE_STREAM, -3.0f, false);
    AEAudioHardware.StartTrackPlayback();
}

void CAECutsceneTrackManager::CheckForPause()
{
    float fFrequencyScalingFactor;

    if (CTimer::m_UserPause || CTimer::m_CodePause || m_bManuallyPauseTrack)
        fFrequencyScalingFactor = 0.0f;
    else
        fFrequencyScalingFactor = 1.0f;

    AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, CUTSCENE_STREAM, fFrequencyScalingFactor);
}
