#pragma once

#include "AEStreamingDecoder.h"
#include "AEDataStream.h"
#include "../MSVC PC files/msvc_pch_emu.h"

class CAEDataStream;

typedef struct
{
    BYTE RIFF[4];
    DWORD dwRiffSize;
    BYTE WAVE[4];
    BYTE fmt_[4];
    DWORD dwFmtSize;
    WORD wCompression;
    WORD wChnls;
    DWORD dwSRate;
    DWORD BytesPerSec;
    WORD wBlkAlign;
    WORD BitsPerSample;
    BYTE DATA[4];
    DWORD dwDataSize;
} WaveHeader;

// Names ours, not the original's (unconfirmed): the format accepted by CAEWaveDecoder::Initialise.
#define SUPPORTED_BITS_PER_SAMPLE 16
#define SUPPORTED_CHANNELS 2
#define BYTES_PER_SAMPLE (SUPPORTED_BITS_PER_SAMPLE / 8)
#define BYTES_PER_FRAME (BYTES_PER_SAMPLE * SUPPORTED_CHANNELS)
#define MIN_STREAM_LENGTH_MS 7000

class CAEWaveDecoder : public CAEStreamingDecoder
{
    bool m_bInitialised;
    CAEDataStream *m_pStream;
    WaveHeader m_header;

public:
    CAEWaveDecoder(CAEDataStream *);
    virtual ~CAEWaveDecoder();
    virtual long int FillBuffer(void *dest, long unsigned int destSize, int *done);
    virtual long int GetStreamLengthMs();
    virtual long int GetStreamPlayTimeMs();
    virtual void SetCursor(long unsigned int ms);
    virtual long int GetSampleRate();
    virtual bool Initialise();
    static bool IsAvailable();
    virtual int GetStreamID() { return m_pStream->GetID(); }
};
