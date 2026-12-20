#include "AEMP3Decoder.h"
#include "AEDataStream.h"
#include "AEMP3TrackLoader.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

CAEMP3Decoder::CAEMP3Decoder(CAEDataStream *dataStream, bool bEnforceMinLength)
    : CAEStreamingDecoder(dataStream),
      m_bInitialised(false),
      m_bEnforceMinLength(bEnforceMinLength),
      rate(0),
      channels(0),
      encoding(0),
      length(0),
      streamedTime(0),
      frameSize(0),
      mh(NULL)
{
    m_pStream = dataStream;
    dataBuffer = (unsigned char *)malloc(MP3_DECODER_BUFFER_SIZE);
}

CAEMP3Decoder::~CAEMP3Decoder()
{
    if (mh)
    {
        mpg123_delete(mh);
        mh = NULL;
    }

    if (dataBuffer)
    {
        free(dataBuffer);
        dataBuffer = NULL;
    }

    if (m_pStream && m_pStream->GetHeader())
    {
        delete m_pStream->GetHeader();
        m_pStream->SetHeader(NULL);
    }
}

struct Resizeable
{
    char *data;
    unsigned int size;
    unsigned int alloc;

    Resizeable(unsigned int initAlloc)
    {
        data = (char *)malloc(initAlloc);
        size = 0;
        alloc = initAlloc;
    }

    void AddData(void *toAdd, unsigned int amt)
    {
        if (size + amt > alloc)
        {
            alloc = (size + amt) * 3 / 2;
            char *newData = (char *)malloc(alloc);
            memcpy(newData, data, size);
            free(data);
            data = newData;
        }

        memcpy(data + size, toAdd, amt);
        size += amt;
    }
};

void *CAEMP3Decoder::DecodeEntireFile(unsigned char *data, unsigned int size, unsigned int *finalSize,
                                      unsigned int *channels, unsigned int *freq, unsigned int *msLength)
{
    mpg123_handle *mh = mpg123_new(NULL, NULL);

    mpg123_param(mh, MPG123_ADD_FLAGS, MPG123_QUIET, 0.0);
    mpg123_format_all(mh);
    if (mpg123_open_feed(mh) != MPG123_OK)
        return NULL;

    mpg123_feed(mh, data, size);

    int encoding;
    if (mpg123_getformat(mh, (long *)freq, (int *)channels, &encoding) != MPG123_OK)
        return NULL;

    Resizeable ret(size * 6);
    const int streamSize = MP3_DECODER_BUFFER_SIZE;
    char stream[streamSize];
    size_t done;

    do
    {
        int err = mpg123_read(mh, (unsigned char *)stream, streamSize, &done);

        if (done != 0)
            ret.AddData(stream, done);
    } while (done != 0);

    mpg123_delete(mh);

    *finalSize = ret.size;
    *msLength = ret.size * 500 / *freq;

    return ret.data;
}

long CAEMP3Decoder::FillBuffer(void *dest, unsigned long destSize, int *done)
{
    long readThisTime = 0;  // unused
    unsigned long readSoFar;
    int bs = -1;  // unused
    unsigned char *destBuffer = (unsigned char *)dest;

    int startTime = OS_TimeMS();

    readSoFar = 0;
    *done = 0;
    int count = 0;

    while (readSoFar < destSize)
    {
        size_t sizeDecompressed;
        int toRead = destSize - readSoFar;
        if (frameSize < toRead)
            toRead = frameSize;

        int err = mpg123_read(mh, destBuffer, toRead, &sizeDecompressed);

        if (err == MPG123_NEED_MORE)
        {
            if (Feed(MP3_DECODER_BUFFER_SIZE) == 0)
            {
                *done = 1;
                break;
            }
        }
        else
        {
            if (sizeDecompressed == 0)
            {
                *done = 1;
                break;
            }

            readSoFar += sizeDecompressed;
            destBuffer += sizeDecompressed;
        }
    }

    streamedTime += (readSoFar / 2 * 1000) / (mi.rate * channels);

    return readSoFar;
}

bool CAEMP3Decoder::Initialise()
{
    if (m_pStream == NULL)
        return false;

    mh = mpg123_new(NULL, NULL);

    mpg123_param(mh, MPG123_ADD_FLAGS, MPG123_QUIET, 0.0);
    mpg123_format_all(mh);
    if (mpg123_open_feed(mh) != MPG123_OK)
        return false;

    Feed(0x1400);

    if (mpg123_getformat(mh, &rate, &channels, &encoding) != MPG123_OK)
        return false;

    if (mpg123_info(mh, &mi) != MPG123_OK)
        return false;

    if (mi.rate == 44100 && mi.bitrate == 32)
        return false;

    mpg123_set_filesize(mh, m_pStream->GetSize());
    off_t lengthInSamples = mpg123_length(mh);
    double timeInSec = (double)lengthInSamples / (double)mi.rate;

    length = timeInSec * 1000.0 - 500.0 > 200.0 ? timeInSec * 1000.0 - 500.0 : 200.0;

    frameSize = mpg123_outblock(mh);

    m_bInitialised = true;

    return true;
}

long CAEMP3Decoder::GetSampleRate()
{
    if (m_bInitialised)
        return rate;

    return -1;
}

long CAEMP3Decoder::GetStreamLengthMs()
{
    if (m_bInitialised)
        return length;

    return -1;
}

long CAEMP3Decoder::GetStreamPlayTimeMs()
{
    if (m_bInitialised)
        return streamedTime;

    return -1;
}

void CAEMP3Decoder::SetCursor(unsigned long ms)
{
    if (!m_bInitialised)
        return;

    off_t sampleOffset = ms * mi.rate / 1000;
    off_t fileOff = 0;
    if (mpg123_feedseek(mh, sampleOffset, SEEK_SET, &fileOff) >= 0)
        m_pStream->Seek(fileOff, SEEK_SET);
}

unsigned int CAEMP3Decoder::Feed(unsigned int numBytes)
{
    size_t readBytes = m_pStream->FillBuffer(dataBuffer, numBytes);

    if (readBytes)
        mpg123_feed(mh, dataBuffer, readBytes);

    return readBytes;
}
