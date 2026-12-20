// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

enum eSimpleAmbienceTrackStatus
{
    AMBIENCE_TRACK_STOPPED,
    AMBIENCE_TRACK_LOADING,
    AMBIENCE_TRACK_LOADED,
    AMBIENCE_TRACK_PLAYING,
    AMBIENCE_TRACK_STOPPING,
};

enum eAmbienceStatus
{
    AMBIENCE_STARTING,
    AMBIENCE_WAITING_TO_PLAY,
    AMBIENCE_READY_TO_PLAY,
    AMBIENCE_PLAYING,
    AMBIENCE_STOPPING,
    AMBIENCE_STOPPING_SILENCED,
    AMBIENCE_STOPPING_CHANNELS_STOPPED,
    AMBIENCE_WAITING_TO_STOP,
    AMBIENCE_STOPPED,
};

typedef struct
{
    Int32 TrackID;
    Int32 PlayingTrackID;
    char TrackFlags;
} tAmbienceSettings;

class CAEAmbienceTrackManager
{
    Bool8 m_bOverrideRadio;
    Bool8 m_bLastAmbienceOverrodeRadio;
    Bool8 m_bStartAmbienceAtBeginning;
    Int8 m_nAmbienceRadioStation;
    int m_nHardwareClientHandle;
    int m_nAmbienceStatus;
    int m_nSpecialMissionAmbienceTrackID;
    int m_nPreviousAmbiencePlayTimeMs;
    UInt32 m_nPreviousAmbienceStopTimeMs;
    float m_fAmbienceVolume;
    float m_fAmbienceFrequencyScalingFactor;
    tAmbienceSettings m_RequestedSettings;
    tAmbienceSettings m_ActiveSettings;
public:
    CAEAmbienceTrackManager()
    {
        m_nHardwareClientHandle = -1;
        Reset();
    }
    ~CAEAmbienceTrackManager() {}
    Bool8 Initialise(int HardwareClientHandle);
    void Service(int TrackPlayTime);
    void Reset();
    void StopAmbienceTrack();
    Bool8 IsAmbienceTrackActive();
    Int8 GetAmbienceTrackStatus();
    Bool8 DoesAmbienceTrackOverrideRadio() { return m_bOverrideRadio; }
    Bool8 IsAmbienceRadioActive();
    void PlaySpecialMissionAmbienceTrack(int TrackID);
    void StopSpecialMissionAmbienceTrack();
private:
    void UpdateAmbienceTrackAndVolume();
    void StartTrackPlayback();
    void CheckForPause();
};

extern CAEAmbienceTrackManager AEAmbienceTrackManager;
