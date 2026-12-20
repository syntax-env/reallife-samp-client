#pragma once

#include "AEStreamingDecoder.h"
#include "../../../thirdparty/mpg123-1.13.3/Mobile/mpg123.h"

class CAEDataStream;

// Name ours, not the original's (unconfirmed): bytes in the streaming and whole-file decode buffers.
#define MP3_DECODER_BUFFER_SIZE 0x4000

class CAEMP3Decoder : public CAEStreamingDecoder
{
    bool m_bInitialised;
    bool m_bEnforceMinLength;
    CAEDataStream *m_pStream;
    long int rate;
    int channels;
    int encoding;
    int length;
    int streamedTime;
    int frameSize;
    mpg123_handle *mh;
    mpg123_frameinfo mi;
    unsigned char *dataBuffer;

public:
    CAEMP3Decoder(CAEDataStream *, bool);
    virtual ~CAEMP3Decoder();
    virtual long int FillBuffer(void *dest, long unsigned int destSize, int *done);
    virtual long int GetStreamLengthMs();
    virtual long int GetStreamPlayTimeMs();
    virtual void SetCursor(long unsigned int ms);
    virtual long int GetSampleRate();
    virtual bool Initialise();
    static bool IsAvailable();
    virtual int GetStreamID() { return m_pStream->GetID(); }
    static void *DecodeEntireFile(unsigned char *data, unsigned int size, unsigned int *finalSize,
                                  unsigned int *channels, unsigned int *freq, unsigned int *msLength);

private:
    unsigned int Feed(unsigned int numBytes);
};
