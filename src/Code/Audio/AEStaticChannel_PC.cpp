#include "AEStaticChannel.h"
#include "AEBasicDefinitions.h"
#include "AESmoothFadeThread.h"
#include "OALManagement.h"
#include "../Core/Timer.h"
#include "../../OSWrapper/arch64define.h"
#include <stdlib.h>
#include <string.h>

CAEStaticChannel::CAEStaticChannel(UInt16 channelID, UInt32 frequency, UInt16 flags)
    : CAEAudioChannel(channelID, frequency, flags)
{
    m_bNeedData = false;
    m_bShouldPlay = false;
}

CAEStaticChannel::~CAEStaticChannel()
{
    if (oalSource)
    {
        g_numSoundChannelsUsed--;

        oalSource->Release();
    }
    oalSource = NULL;
}

void CAEStaticChannel::Play(Int16 StartOffsetMs, Int8 SoundFlags, float freqFac)
{
    if ((!m_bLooping || !m_dwLoopStart) && StartOffsetMs)
    {
        oalSource->SetPlaybackPosition(ConvertFromMsToBytes(StartOffsetMs));
        m_bNeedFade = true;
    }
    else
        m_bNeedFade = false;

    m_bPaused = freqFac == 0.0f;
    m_bShouldPlay = true;
}

Bool8 CAEStaticChannel::SetAudioData(void *buffer, UInt32 numBytes, UInt16 SoundID, Int16 BankSlotID,
                                     Int16 loopStartOffset, UInt16 SampleRate)
{
    void *buf;
    UInt32 offset = 0, minSize;

    if (!numBytes || !SampleRate)
        return false;

    if (oalSource)
    {
        g_numSoundChannelsUsed--;

        oalSource->Release();
    }
    oalSource = NULL;

    m_dwLoopStart = m_dwLoopEnd = 0;
    m_bLooping = false;
    m_bNeedData = false;
    m_bPaused = false;
    m_dwLoopSlots = 0;

    m_pAudioData = buffer;
    m_dwBufSize = numBytes;

    m_soundID = SoundID;
    m_bankSlotID = BankSlotID;

    if (loopStartOffset != -1)
    {
        m_bLooping = true;
        m_dwLoopStart = loopStartOffset * 2;  // the offset counts 16-bit samples
        m_dwLoopEnd = numBytes;

        if (loopStartOffset)
        {
            // the buffer holds whole copies of the loop, at least the sound's length or 24000 bytes of them
            m_dwLoopLength = numBytes - m_dwLoopStart;
            minSize = numBytes > 24000 ? numBytes : 24000;
            m_dwLoopSlots = minSize / m_dwLoopLength + 1;
            m_dwTotalBufferBytes = m_dwLoopSlots * m_dwLoopLength;
        }
        else
            m_dwTotalBufferBytes = numBytes;
    }
    else
        m_dwTotalBufferBytes = numBytes;

    m_frequency = m_originalFrequency = SampleRate;

    oalSource = new OALSource;

    buf = malloc(m_dwTotalBufferBytes);
    memset(buf, 0, m_dwTotalBufferBytes);

    g_numSoundChannelsUsed++;

    if (!m_dwLoopStart)
    {
        memcpy(buf, m_pAudioData, numBytes);
        if (m_dwBufSize > numBytes)
            memset((void *)((u_native)buf + numBytes), 0, m_dwBufSize - numBytes);
        offset = 0;
        m_bNeedData = false;
    }
    else
    {
        offset = m_dwTotalBufferBytes - m_dwLoopStart;

        memcpy((void *)((u_native)buf + offset), m_pAudioData, m_dwLoopStart);

        m_preLoopSlots = m_dwLoopStart / m_dwLoopLength + 1;
        m_plOffset = m_dwTotalBufferBytes - m_preLoopSlots * m_dwLoopLength;

        for (UInt16 c = 0; c < m_dwLoopSlots - m_preLoopSlots; c++)
            memcpy((void *)((u_native)buf + c * m_dwLoopLength), (void *)((u_native)m_pAudioData + m_dwLoopStart),
                   m_dwLoopLength);

        m_dwPreLoopTime = ConvertFromBytesToMS(m_dwLoopStart);
        m_bNeedData = true;
    }

    oalSource->SetData(buf, m_dwTotalBufferBytes, SampleRate, 1);
    oalSource->SetPlaybackPosition(offset);
    free(buf);

    m_fVol = AE_VOLUME_SILENT_DB;
    oalSource->SetVolume(m_fVol);

    return true;
}

Bool8 CAEStaticChannel::SetAudioBuffer(OALBuffer *buffer, UInt16 SoundID, Int16 BankSlotID, Int16 loopStartOffset,
                                       UInt16 SampleRate)
{
    UInt32 offset = 0, minSize;  // offset unused

    // `!SampleRate` tests the 16-bit value; `SampleRate == 0` promotes it, and arm64 then keeps the zero-extended copy
    // for the store below instead of extending it again there
    if (!SampleRate)
        return false;

    if (oalSource)
    {
        g_numSoundChannelsUsed--;

        oalSource->Release();
    }
    oalSource = NULL;

    m_dwLoopStart = m_dwLoopEnd = 0;
    m_bLooping = false;
    m_bNeedData = false;
    m_bPaused = false;
    m_dwLoopSlots = 0;

    m_pAudioData = buffer;
    m_dwBufSize = buffer->GetSize();

    m_soundID = SoundID;
    m_bankSlotID = BankSlotID;

    if (loopStartOffset != -1)
    {
        m_bLooping = true;
        m_dwLoopStart = loopStartOffset * 2;
        m_dwLoopEnd = m_dwBufSize;
    }

    m_dwTotalBufferBytes = m_dwBufSize;
    m_frequency = m_originalFrequency = SampleRate;

    oalSource = new OALSource;

    g_numSoundChannelsUsed++;

    oalSource->SetBuffer(buffer);
    oalSource->SetPlaybackPosition(0);

    m_fVol = AE_VOLUME_SILENT_DB;
    oalSource->SetVolume(m_fVol);

    return true;
}

void CAEStaticChannel::SynchPlayback()
{
    if (oalSource && m_bShouldPlay && !m_bPaused)
    {
        if (m_bNeedFade)
        {
            oalSource->SetVolume(0.0f);
            if (!AESmoothFadeThread.RequestFade(oalSource, m_fVol, -2, false))
                oalSource->SetVolume(m_fVol);
        }

        oalSource->SetLooping(m_bLooping);
        oalSource->Play();
        m_dwPlayStartTime = CTimer::GetTimeInMilliseconds();
        m_bShouldPlay = false;
    }
}

void CAEStaticChannel::Service()
{
    void *buf;
    UInt32 bufSize, timePlayed, offset;

    if (oalSource)
    {
        UpdateStatus();

        if (!m_bPaused && oalSource->GetState(false) != AL_PLAYING)
        {
            if (oalSource)
            {
                g_numSoundChannelsUsed--;

                oalSource->Release();
            }
            oalSource = NULL;
        }
    }
}

Bool8 CAEStaticChannel::IsSoundPlaying()
{
    if (oalSource)
    {
        if (m_bPaused || m_bShouldPlay)
            return true;

        return oalSource->GetState(false) == AL_PLAYING;
    }

    return false;
}

long int CAEStaticChannel::GetPlayTime()
{
    if (!IsSoundPlaying())
        return -1;

    return ConvertFromBytesToMS(GetCurrentPlaybackPosition());
}

long int CAEStaticChannel::GetLength()
{
    return ConvertFromBytesToMS(m_dwBufSize);
}

void CAEStaticChannel::Stop()
{
    if (oalSource && oalSource->GetState(false) == AL_PLAYING)
    {
        if (!AESmoothFadeThread.RequestFade(oalSource, AE_VOLUME_SILENT_DB, -1, true))
            oalSource->Stop();
    }

    if (oalSource)
    {
        g_numSoundChannelsUsed--;

        oalSource->Release();
    }
    oalSource = NULL;

    m_bPaused = false;
}
