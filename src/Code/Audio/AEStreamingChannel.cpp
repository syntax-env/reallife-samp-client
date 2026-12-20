#include "AEStreamingChannel.h"
#include <stdlib.h>
#include <string.h>
#include "AEAudioUtility.h"
#include "AESmoothFadeThread.h"
#include "AEStreamingDecoder.h"
#include "OALManagement.h"
#include "../MSVC PC files/msvc_pch_emu.h"

// Member initialisers, as the line table shows (the stores sit on lines 96-108, the body's `{` on 111): they're stored
// in declaration order whatever the list's order, which is what both builds' store order needs. The list's order
// follows the lines the code kept (m_pReadBuffer 96, m_pNextStream 97, m_pCurrentStream 98, m_trackStatus 100,
// m_bInitialised 101, m_lStreamTime 105, m_fEQScaleFactor 107, m_lStoppingFrameCount 108); where the other flags
// went (95, 99, 102-104, 106, 109, 110) is unconfirmed, as their stores were merged
CAEStreamingChannel::CAEStreamingChannel(UInt16 channelID)
    : CAEAudioChannel(channelID, 48000, 16),
      m_bLoopTrack(false),
      m_pReadBuffer(NULL),
      m_pNextStream(NULL),
      m_pCurrentStream(NULL),
      m_bNeedSwitch(false),
      m_trackStatus(STREAM_STATUS_STOPPED),
      m_bInitialised(false),
      m_bSilenced(false),
      m_bNeedToFinish(false),
      m_bEQEnabled(false),
      m_lStreamTime(0),
      m_lastSlot(0),
      m_fEQScaleFactor(1.0f),
      m_lStoppingFrameCount(0),
      m_lastWrittenSlot(0),
      numBuffered(0)
{
}

CAEStreamingChannel::~CAEStreamingChannel()
{
    // The virtual Stop(), inlined: calling Stop(true) directly declares it here and moves it up the object's .text
    // (the module's function order is the order of first reference).
    Stop();

    if (oalSource)
        oalSource->Release();
    oalSource = NULL;

    if (m_pCurrentStream)
    {
        delete m_pCurrentStream;
        m_pCurrentStream = NULL;
    }
    if (m_pNextStream)
    {
        delete m_pNextStream;
        m_pNextStream = NULL;
    }
}

long CAEStreamingChannel::GetLength()
{
    if (m_pCurrentStream)
        return m_pCurrentStream->GetStreamLengthMs();
    return -1;
}

long CAEStreamingChannel::UpdatePlayTime()
{
    // unused: the DWARF declares them (lines 150-152) with no location
    float lastWrittenMs, readBufSizeMs, streamTime;
    float lastWrittenPos, bufStartTime, bufCurTime;
    char playSlot, lastSlot;

    if (m_trackStatus != STREAM_STATUS_STARTING && m_trackStatus != STREAM_STATUS_PLAYING)
    {
        m_lPlayTime = m_trackStatus;
        return m_lPlayTime;
    }

    // the position is in bytes of 16-bit mono samples: half as many samples, times 1000 ms over the sample rate
    DWORD bufferPos = oalSource->GetPlaybackPosition();
    m_lPlayTime = (long)bufferPos * 500 / m_frequency;
    m_timeLastUpdate = CAEAudioUtility::GetCurrentTimeInMilliseconds();
    return m_lPlayTime > 0 ? m_lPlayTime : 0;
}

long CAEStreamingChannel::GetPlayTime()
{
    long ret;

    if (m_trackStatus == STREAM_STATUS_STARTING || m_trackStatus == STREAM_STATUS_PLAYING)
        ret = UpdatePlayTime();
    else
        ret = m_trackStatus;

    return ret;
}

int CAEStreamingChannel::GetActiveTrackID()
{
    if (m_pCurrentStream)
        return m_pCurrentStream->GetStreamID();
    return -1;
}

int CAEStreamingChannel::GetPlayingTrackID()
{
    if (m_pCurrentStream && (m_trackStatus == STREAM_STATUS_STARTING || m_trackStatus == STREAM_STATUS_PLAYING ||
                             m_trackStatus == STREAM_STATUS_STARVED || m_trackStatus == STREAM_STATUS_STOPPING))
        return m_pCurrentStream->GetStreamID();
    return -1;
}

void CAEStreamingChannel::Stop(bool bUpdateState)
{
    if (!AESmoothFadeThread.RequestFade(oalSource, AE_VOLUME_SILENT_DB, 35, true))
        oalSource->Stop();

    if (bUpdateState == true)
    {
        m_trackStatus = STREAM_STATUS_STOPPING;
        m_lStoppingFrameCount = 0;
    }
}

bool CAEStreamingChannel::Initialise()
{
    bool ret = false;

    SetOriginalFrequency(22050);
    m_pReadBuffer = m_ReadBuffer;
    m_bLooping = false;

    oalSource = new OALSource();
    oalSource->SetStream();

    return ret;
}

void CAEStreamingChannel::InitialiseSilence()
{
}

static void *writeBuf = malloc(0x90000);  // four buffers' worth; PrepareStream fills only the first

int CAEStreamingChannel::PrepareStream(CAEStreamingDecoder *stream, Int8 SoundFlags, bool bNeedStop)
{
    if (stream == NULL || oalSource == NULL)
        return -1;

    unsigned int writeBufSize = STREAM_BUFFER_SIZE, read;

    if (bNeedStop == true)
    {
        if (m_trackStatus == STREAM_STATUS_STARTING || m_trackStatus == STREAM_STATUS_PLAYING ||
            m_trackStatus == STREAM_STATUS_STARVED)
        {
            if (!AESmoothFadeThread.RequestFade(oalSource, AE_VOLUME_SILENT_DB, 35, true))
                oalSource->Stop();
        }
        m_trackStatus = STREAM_STATUS_STOPPED;
    }

    if (m_pCurrentStream)
    {
        delete m_pCurrentStream;
        m_pCurrentStream = NULL;
    }
    m_pCurrentStream = stream;

    m_bLoopTrack = SoundFlags & STREAM_FLAG_LOOP;

    unsigned int dataSize;  // unused: the DWARF declares it with no location

    m_isSmallStream = stream->GetDataSize() < 0x12000;  // less than half a buffer

    // which sizes below use writeBufSize is a guess
    read = FillBuffer(writeBuf, writeBufSize);
    if (read != writeBufSize)
        memset((char *)writeBuf + read, 0, writeBufSize - read);

    m_bNeedToFinish = false;

    // newBuffer is in a lexical block of its own in the DWARF; what opened it is unconfirmed
    {
        OALBuffer *newBuffer = new OALBuffer(writeBuf, writeBufSize, m_pCurrentStream->GetSampleRate(), 1);
        oalSource->QueueBuffer(newBuffer);
        newBuffer->Release();
    }

    if (m_trackStatus != STREAM_STATUS_PAUSED && m_trackStatus != STREAM_STATUS_PLAYING &&
        m_trackStatus != STREAM_STATUS_STARTING)
        m_trackStatus = STREAM_STATUS_READY;

    m_lastSlot = 0;
    numBuffered = 1;

    SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

    m_bSilenced = false;
    m_bNeedSwitch = false;
    m_bShouldStop = false;

    oalSource->SetPlaybackPosition(0);

    return 0;
}

void CAEStreamingChannel::Play(Int16 StartOffsetMs, Int8 SoundFlags, float freqFac)
{
    if (m_pCurrentStream && oalSource)
    {
        SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

        if (m_trackStatus != STREAM_STATUS_PAUSED)
        {
            m_bLoopTrack = SoundFlags & STREAM_FLAG_LOOP;

            if (m_trackStatus == STREAM_STATUS_STOPPING)
            {
                AESmoothFadeThread.CancelFade(oalSource);
                oalSource->Stop();
                m_trackStatus = STREAM_STATUS_STOPPED;
            }
        }

        m_trackStatus = STREAM_STATUS_STARTING;

        oalSource->SetVolume(m_fVol);
        oalSource->Play();
    }
}

int CAEStreamingChannel::SetNextStream(CAEStreamingDecoder *stream)
{
    if (m_pNextStream)
    {
        delete m_pNextStream;
        m_pNextStream = NULL;
    }
    m_pNextStream = stream;
    return 0;
}

inline bool IsBadSample(unsigned short value)
{
    // The order of the terms is the line table's: the first `||` sits on the high byte's upper bound (838:36), the
    // second line starts with the low byte's lower bound (839:29) and the high byte's lower bound comes last (its
    // compare carries the caller's loop line). Two compares of the same value next to each other in the `||` chain
    // are folded into one range check; apart, the high pair stays two branches as in the original.
    // unconfirmed: the low pair's order (`< 0x0008` before `> 0x00f8`, with that term second) matches too.
    return ((value & 0xff00) > 0xf800 || (value & 0x00ff) > 0x00f8 || (value & 0x00ff) < 0x0008 ||
            (value & 0xff00) < 0x0800);
}

unsigned long CAEStreamingChannel::FillBuffer(void *pBuf, unsigned long dwSize)
{
    int done;
    unsigned long read = m_pCurrentStream->FillBuffer(pBuf, dwSize, &done);

    if (done)
    {
        if (m_bLoopTrack)
        {
            done = 0;
            while (read < dwSize && !done)
            {
                m_pCurrentStream->SetCursor(1);
                read += m_pCurrentStream->FillBuffer((void *)((uintptr_t)pBuf + read), dwSize - read, &done);
            }
        }
        else if (m_pNextStream)
        {
            if (m_pCurrentStream->GetSampleRate() == m_pNextStream->GetSampleRate())
            {
                if (m_pCurrentStream)
                    delete m_pCurrentStream;
                m_pCurrentStream = m_pNextStream;
                m_pNextStream = NULL;

                unsigned short *curSample = (unsigned short *)((uintptr_t)pBuf + read - 2);
                while (read > 1 && IsBadSample(*curSample))
                {
                    curSample--;
                    read -= 2;
                }

                unsigned int toRead = dwSize - read;
                if (toRead >= 0x480)
                {
                    toRead = toRead / 0x480 * 0x480;
                    unsigned long lastRead;
                    unsigned long amountRead =
                        m_pCurrentStream->FillBuffer((void *)((uintptr_t)pBuf + read), toRead, &done);
                    unsigned short *curSample = (unsigned short *)((uintptr_t)pBuf + read);
                    unsigned long chopFront = 0;
                    while (chopFront < amountRead && IsBadSample(*curSample))
                    {
                        chopFront += 2;
                        curSample++;
                    }
                    if (chopFront < amountRead)
                    {
                        memmove((void *)((uintptr_t)pBuf + read), (void *)((uintptr_t)pBuf + read + chopFront),
                                amountRead - chopFront);
                        read += amountRead - chopFront;
                    }
                }
            }
            else
            {
                memset((void *)((uintptr_t)pBuf + read), 0, dwSize - read);
                m_bSilenced = true;
                read = dwSize;
            }
        }
        else
        {
            if (oalSource->GetState(true) != AL_PLAYING)
                m_trackStatus = STREAM_STATUS_STARVED;
        }
    }

    if (m_pCurrentStream)
        m_lStreamTime = m_pCurrentStream->GetStreamPlayTimeMs();

    return read;
}

void CAEStreamingChannel::Service()
{
    // The DWARF's locals (lines 995-1001). writeBufSize and writeBuf have no location: unused. currentSlot has none
    // either, though the slot it holds is computed (a char's debug value lost to type promotion, unconfirmed).
    // shouldCopy is never read: its location list is 1 until the stream that must finish, then 0
    DWORD currentPos = 0, writeBufSize;
    char currentSlot;
    unsigned long read = 0;
    void *writeBuf;
    bool shouldCopy = true;
    CAEStreamingDecoder *tempStream;

    UpdateStatus();

    if (oalSource && oalSource->GetState(true) == AL_PLAYING)
    {
        if (m_trackStatus != STREAM_STATUS_STARVED && m_trackStatus != STREAM_STATUS_PLAYING)
        {
            if (m_trackStatus == STREAM_STATUS_STARTING)
                m_trackStatus = STREAM_STATUS_PLAYING;
            else if (m_trackStatus == STREAM_STATUS_STOPPING)
            {
                // Stop's fade-out has had its frames: stop the source
                if (m_lStoppingFrameCount++ >= 6)
                    oalSource->Stop();
            }
            else
            {
                m_lStoppingFrameCount = 0;
                if (m_trackStatus == STREAM_STATUS_STOPPED)
                    oalSource->Stop();
            }
        }
    }
    else if (m_trackStatus == STREAM_STATUS_STOPPING)
    {
        m_trackStatus = STREAM_STATUS_STOPPED;
        return;
    }

    if (m_trackStatus == STREAM_STATUS_PLAYING)
    {
        if (oalSource->GetState(false) != AL_PLAYING)
            m_trackStatus = oalSource->WasStopped() ? STREAM_STATUS_PAUSED : STREAM_STATUS_STOPPED;
    }

    if ((m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED ||
         m_trackStatus == STREAM_STATUS_PAUSED) &&
        m_pCurrentStream)
    {
        if (m_pCurrentStream->GetSampleRate() != m_originalFrequency)
            SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

        currentPos = oalSource->GetPlaybackPosition();
        // the queued buffer the source plays from: when it changes, the one before it has been played out
        currentSlot = currentPos / STREAM_BUFFER_SIZE;

        if (numBuffered != MAX_QUEUED_STREAM_BUFFERS)
        {
            read = FillBuffer(m_pReadBuffer, STREAM_BUFFER_SIZE);
            m_lastWrittenSlot = m_lastSlot;
            if (read != STREAM_BUFFER_SIZE)
                memset((char *)m_pReadBuffer + read, 0, STREAM_BUFFER_SIZE - read);

            OALBuffer *newBuffer =
                new OALBuffer(m_pReadBuffer, STREAM_BUFFER_SIZE, m_pCurrentStream->GetSampleRate(), 1);
            oalSource->QueueBuffer(newBuffer);
            newBuffer->Release();

            numBuffered++;
        }

        if (m_lastSlot != currentSlot)
        {
            if (m_trackStatus == STREAM_STATUS_STARVED)
            {
                if (m_bShouldStop)
                {
                    oalSource->Stop();
                    m_trackStatus = STREAM_STATUS_STOPPED;
                    m_bShouldStop = false;
                    return;
                }
                m_bShouldStop = true;
            }
            else if (m_bSilenced)
            {
                m_bNeedSwitch = true;
                m_bSilenced = false;
            }
            else if (m_bNeedSwitch)
            {
                tempStream = m_pNextStream;
                m_pNextStream = NULL;
                m_trackStatus = STREAM_STATUS_PAUSED;
                Stop(false);
                PrepareStream(tempStream, 0, false);
                Play(0, 0, 1.0f);
                return;
            }
            else if (!m_bNeedToFinish)
                numBuffered--;
            else
            {
                shouldCopy = false;
                if (oalSource->GetState(true) != AL_PLAYING)
                    m_trackStatus = STREAM_STATUS_STARVED;
                return;
            }

            m_lastSlot = currentSlot;
        }
    }
}

void CAEStreamingChannel::SetBassEQ(Int8 mode, float fScalingFactor)
{
}

void CAEStreamingChannel::SetReady()
{
    switch (m_trackStatus)
    {
    case STREAM_STATUS_STOPPING:
        AESmoothFadeThread.CancelFade(oalSource);
        oalSource->Stop();
        m_trackStatus = STREAM_STATUS_STOPPED;
    case STREAM_STATUS_STOPPED:
        if (m_pCurrentStream)
            m_trackStatus = STREAM_STATUS_READY;
        break;
    }
}

Bool8 CAEStreamingChannel::IsSoundPlaying()
{
    switch (m_trackStatus)
    {
    case STREAM_STATUS_STARTING:
    case STREAM_STATUS_PLAYING:
    case STREAM_STATUS_STARVED:
    case STREAM_STATUS_STOPPING:
        return true;
    }
    return m_trackStatus == STREAM_STATUS_PAUSED;
}

bool wasPlaylistPlaying;

void CAEStreamingChannel::SetFrequencyScalingFactor(float fScalingFactor)
{
    UInt32 frequency;

    if (fScalingFactor == 0.0f)
    {
        if (oalSource && m_trackStatus != STREAM_STATUS_PAUSED)
        {
            if (IsBufferPlaying())
            {
                if (!AESmoothFadeThread.RequestFade(oalSource, AE_VOLUME_SILENT_DB, 35, true))
                    oalSource->Pause();
                m_trackStatus = STREAM_STATUS_PAUSED;
            }
        }
    }
    else
    {
        // A 16-bit cast (the columns: `(UInt16)(` at 15, `*` at 39, `(float)` at 41): arm64 converts with fcvtzs, as
        // its type legalisation promotes an i16 fptoui to a signed i32 conversion; armv7 keeps vcvt.u32
        frequency = (UInt16)(fScalingFactor * (float)m_originalFrequency);
        SetFrequency(frequency);

        if (m_trackStatus == STREAM_STATUS_PAUSED)
        {
            if (oalSource)
            {
                oalSource->SetVolume(m_fVol);
                oalSource->SetLooping(m_bLooping);
                oalSource->Play();
            }
            wasPlaylistPlaying = false;
            m_trackStatus = STREAM_STATUS_STARTING;
        }
    }
}

void CAEStreamingChannel::Pause()
{
    if (oalSource && IsBufferPlaying())
    {
        if (!AESmoothFadeThread.RequestFade(oalSource, AE_VOLUME_SILENT_DB, 35, true))
            oalSource->Stop();
        m_trackStatus = STREAM_STATUS_PAUSED;
    }
}
