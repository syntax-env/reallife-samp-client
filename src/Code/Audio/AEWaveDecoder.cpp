#include "AEWaveDecoder.h"
#include "../Core/dma.h"
#include <stdio.h>

CAEWaveDecoder::CAEWaveDecoder(CAEDataStream *dataStream)
    : CAEStreamingDecoder(dataStream)
{
    m_bInitialised = false;
    m_pStream = dataStream;
}

CAEWaveDecoder::~CAEWaveDecoder()
{
}

long int CAEWaveDecoder::FillBuffer(void *dest, long unsigned int destSize, int *done)
{
    return m_pStream->FillBuffer(dest, destSize);
}

bool CAEWaveDecoder::Initialise()
{
    m_bInitialised = false;

    UInt32 read = m_pStream->FillBuffer(&m_header, sizeof(WaveHeader));

    if (read == sizeof(WaveHeader))
    {
        if (m_header.BitsPerSample == SUPPORTED_BITS_PER_SAMPLE && m_header.wChnls == SUPPORTED_CHANNELS)
        {
            m_bInitialised = true;

            if (GetStreamLengthMs() < MIN_STREAM_LENGTH_MS)
                m_bInitialised = false;
        }
    }

    return m_bInitialised;
}

long int CAEWaveDecoder::GetSampleRate()
{
    if (m_bInitialised)
        return m_header.dwSRate;

    return -1;
}

long int CAEWaveDecoder::GetStreamLengthMs()
{
    if (!m_bInitialised)
        return -1;

    return (long int)((float)m_header.dwDataSize / (float)(m_header.dwSRate * BYTES_PER_FRAME) * 1000.0f);
}

long int CAEWaveDecoder::GetStreamPlayTimeMs()
{
    if (m_bInitialised)
        return (long int)((float)(m_pStream->GetCurrentPosition() - sizeof(WaveHeader)) /
                          (float)(m_header.dwSRate * BYTES_PER_FRAME) * 1000.0f);

    return -1;
}

void CAEWaveDecoder::SetCursor(long unsigned int ms)
{
    if (!m_bInitialised)
        return;

    long int pos = (long int)((float)ms / 1000.0f * (float)(m_header.dwSRate * BYTES_PER_FRAME) + sizeof(WaveHeader));
    pos += pos % BYTES_PER_SAMPLE;

    m_pStream->Seek(pos, SEEK_SET);
}
