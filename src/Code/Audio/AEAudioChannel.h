#pragma once

#include "../Core/dma.h"

class CVector;
class OALSource;

// defined in AEAudioChannel.cpp
extern int g_numSoundChannelsUsed;

class CAEAudioChannel
{
protected:
    OALSource *oalSource;
    UInt32 m_dwTotalBufferBytes;
    UInt32 m_dwFlags;
    UInt32 m_dwBufSize;
    UInt32 m_dwStopTime;
    float m_fVol;
    Bool8 m_bPaused;
    UInt16 m_channelID;
    UInt32 m_frequency;
    UInt32 m_originalFrequency;
    Bool8 m_bLooping;
    Bool8 m_bShouldStop;
    Bool8 m_bShouldPlay;

public:
    CAEAudioChannel(UInt16, UInt32, UInt16);
    virtual ~CAEAudioChannel();
    virtual void Service() = 0;
    virtual Bool8 IsSoundPlaying() = 0;
    virtual long int GetPlayTime() = 0;
    virtual long int GetLength() = 0;
    virtual void Play(Int16, Int8, float) = 0;
    virtual void SynchPlayback() = 0;
    virtual void Stop() = 0;
    Bool8 IsBufferPlaying();
    void SetVolume(float fVolume);
    float GetVolume();
    void SetPosition(CVector *pPosition);
    void SetFrequency(UInt32 frequency);
    void SetOriginalFrequency(UInt32 frequency);
    virtual void SetFrequencyScalingFactor(float fScalingFactor);
    UInt32 GetFlags();
    void SetFlags(UInt32 dwFlags) { m_dwFlags = dwFlags; }

protected:
    void UpdateStatus();
    Int16 ConvertFromBytesToMS(UInt32 dwBytes);
    Int32 ConvertFromMsToBytes(UInt32 dwMs);
    bool RestoreBuffer();
    UInt32 GetCurrentPlaybackPosition();
};
