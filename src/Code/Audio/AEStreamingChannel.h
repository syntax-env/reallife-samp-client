#pragma once

#include "AEAudioChannel.h"
#include "AEStreamingDecoder.h"
#include "../Core/dma.h"

class CAEStreamingDecoder;

// m_trackStatus, the streaming channel's state: GetPlayTime returns it in place of a play time (0 or more) unless the
// track is starting or playing. Names ours, not the original's (unconfirmed), from how CAEStreamingChannel sets and
// tests them. Macros, not an enum: the original units' DWARF has none for them
#define STREAM_STATUS_STARTING (-1)  // Play was called; Service makes it STREAM_STATUS_PLAYING once the source plays
#define STREAM_STATUS_READY (-2)  // a stream is prepared (PrepareStream, SetReady)
#define STREAM_STATUS_PLAYING (-3)
#define STREAM_STATUS_STARVED (-4)  // the source stopped before the stream's end (FillBuffer), or played its end out
#define STREAM_STATUS_STOPPING (-5)  // Stop's fade-out, STREAM_STATUS_STOPPED when the source stops
#define STREAM_STATUS_STOPPED (-6)
#define STREAM_STATUS_PAUSED (-7)  // Pause, a zero frequency scale, a stream switch
// CAEStreamThread::GetTrackPlayTime's: the thread's last track failed to load (or there's no streaming channel)
#define STREAM_STATUS_NO_TRACK (-8)

// Names ours, not the original's (unconfirmed)
#define STREAM_BUFFER_SIZE 0x24000  // the bytes in each buffer queued on the OpenAL source
#define MAX_QUEUED_STREAM_BUFFERS 7  // Service tops the source's queue up to this many
#define STREAM_FLAG_LOOP 0x1  // in the track flags PrepareStream and Play take: the only bit this code tests

enum BassEQMode
{
    BASS_EQ_NORMAL,
    BASS_EQ_BOOST,
    BASS_EQ_CUT,
};

class CAEStreamingChannel : public CAEAudioChannel
{
    bool m_bInitialised;
    bool m_bLoopTrack;
    bool m_bNeedSwitch;
    bool m_bSilenced;
    bool m_bNeedToFinish;
    bool m_bEQEnabled;
    char m_lastSlot;
    char m_lastWrittenSlot;
    char numBuffered;
    void *m_pReadBuffer;
    char m_ReadBuffer[STREAM_BUFFER_SIZE];
    CAEStreamingDecoder *m_pCurrentStream;
    CAEStreamingDecoder *m_pNextStream;
    int m_trackStatus;
    long m_lStreamTime;
    long m_lPlayTime;
    long m_lLastTimer;
    long m_lStoppingFrameCount;
    uint64 m_timeLastUpdate;
    bool m_isSmallStream;
    float m_fEQScaleFactor;

public:
    CAEStreamingChannel(UInt16);
    virtual ~CAEStreamingChannel();
    virtual long GetLength();
    virtual long GetPlayTime();
    long UpdatePlayTime();
    int GetActiveTrackID();
    int GetPlayingTrackID();
    void Stop(bool bUpdateState);
    virtual void Stop() { Stop(true); }
    void Pause();
    virtual Bool8 IsSoundPlaying();
    bool Initialise();
    int PrepareStream(CAEStreamingDecoder *stream, Int8 SoundFlags, bool bNeedStop);
    virtual void Play(Int16 StartOffsetMs, Int8 SoundFlags, float freqFac);
    int SetNextStream(CAEStreamingDecoder *stream);
    virtual void Service();
    void SetReady();
    virtual void SetFrequencyScalingFactor(float fScalingFactor);
    virtual void SynchPlayback() {}
    void SetBassEQ(Int8 mode, float fScalingFactor);
    void *GetActiveTrackHeader()
    {
        if (m_pCurrentStream)
            return m_pCurrentStream->GetHeader();
        return NULL;
    }
    bool IsSmallStream() { return m_isSmallStream; }
    unsigned int GetDataSize();

private:
    unsigned long FillBuffer(void *pBuf, unsigned long dwSize);
    bool InitialiseEQ();
    void RemoveEQ();
    void InitialiseSilence();
};
