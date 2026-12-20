#include "OALManagement.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool ShowAudioLogs;
bool myDebugging;

OSArray<OALBase *> OALBase::trashCan;
unsigned int OALBase::livingCount;
OSMutex trashMutex;

void OALService()
{
    OS_MutexObtain(trashMutex);

    while (OALBase::trashCan.n() != 0)
    {
        delete OALBase::trashCan[0];
        OALBase::trashCan.RemoveUnordered(0);
    }

    OS_MutexRelease(trashMutex);

    for (unsigned int i = 0; i < OALSource::activeSources.n(); i++)
        OALSource::activeSources[i]->Update();
}

OALBuffer::OALBuffer(void *dataPtr, unsigned int numBytes, unsigned int freq, unsigned int channels)
    : preloopBufferId(0)
{
    alGenBuffers(1, &bufferId);

    alBufferData(bufferId, channels == 1 ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16, dataPtr, numBytes, freq);

    bufferSize = numBytes;
}

OALBuffer::OALBuffer(void *preloopPtr, unsigned int preLoopSize, void *loopPtr, unsigned int loopSize,
                     unsigned int freq, unsigned int channels)
{
    alGenBuffers(2, &bufferId);

    alBufferData(preloopBufferId, channels == 1 ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16, preloopPtr, preLoopSize, freq);

    // a short loop is queued as four copies of itself
    if (loopSize < 400)
    {
        char *tempBuffer = (char *)malloc(loopSize * 4);
        for (int i = 0; i < 4; i++)
            memcpy(tempBuffer + i * loopSize, loopPtr, loopSize);
        alBufferData(bufferId, channels == 1 ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16, tempBuffer, loopSize * 4, freq);
        free(tempBuffer);
    }
    else
    {
        alBufferData(bufferId, channels == 1 ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16, loopPtr, loopSize, freq);
    }

    bufferSize = loopSize + preLoopSize;
}

OALBuffer::~OALBuffer()
{
    alDeleteBuffers(1, &bufferId);
    bufferId = 0;

    if (preloopBufferId)
    {
        alDeleteBuffers(1, &preloopBufferId);
        preloopBufferId = 0;
    }
}

OSArray<OALSource *> OALSource::activeSources;

OALSource::OALSource()
    : sourceId(0),
      type(OST_Uninitialized),
      oalBuffer(NULL),
      posOffset(0),
      curVolume(1.0f),
      curState(0)
{
    wasStopped = false;
}

OALSource::~OALSource()
{
    if (oalBuffer && type != OST_Preloop)
    {
        if (sourceId)
            alSourcei(sourceId, AL_BUFFER, 0);

        if (oalBuffer)
            oalBuffer->Release();
        oalBuffer = NULL;
    }

    if (sourceId)
    {
        if (type == OST_Preloop || type == OST_Streaming)
            UnqueueBuffers();

        activeSources.Remove(activeSources.Find(this));

        alDeleteSources(1, &sourceId);
        sourceId = 0;
    }
}

void OALSource::ObtainSource()
{
    if (sourceId == 0)
    {
        alGenSources(1, &sourceId);
        activeSources.Add(this);

        if (oalBuffer && type != OST_Preloop)
            alSourcei(sourceId, AL_BUFFER, oalBuffer->bufferId);
    }
}

void OALSource::UnqueueBuffers()
{
    ALint processed = 0;
    alGetSourcei(sourceId, AL_BUFFERS_PROCESSED, &processed);

    while (processed--)
    {
        ALuint unqueued = 0;
        alSourceUnqueueBuffers(sourceId, 1, &unqueued);

        OALBuffer *found = NULL;
        for (unsigned int i = 0; i < queuedBuffers.n(); i++)
        {
            if (queuedBuffers[i]->bufferId == unqueued || queuedBuffers[i]->preloopBufferId == unqueued)
            {
                found = queuedBuffers[i];
                posOffset += found->GetSize();
                queuedBuffers.Remove(i);
                break;
            }
        }

        if (found)
            found->Release();
    }
}

void OALSource::SetData(void *dataPtr, unsigned int numBytes, unsigned int freq, unsigned int channels)
{
    OALBuffer *newBuffer = new OALBuffer(dataPtr, numBytes, freq, channels);
    SetBuffer(newBuffer);
    newBuffer->Release();
}

void OALSource::SetZero(unsigned int numBytes, unsigned int freq)
{
    void *zeroMem = malloc(numBytes);
    memset(zeroMem, 0, numBytes);
    SetData(zeroMem, numBytes, freq, 1);
    free(zeroMem);
}

void OALSource::SetBuffer(OALBuffer *withBuffer)
{
    if (oalBuffer)
        oalBuffer->Release();
    oalBuffer = NULL;

    type = withBuffer->preloopBufferId ? OST_Preloop : OST_Static;

    if (sourceId)
        alSourcei(sourceId, AL_BUFFER, withBuffer->bufferId);

    oalBuffer = withBuffer;
    oalBuffer->AddRef();
}

void OALSource::SetStream()
{
    type = OST_Streaming;
}

void OALSource::QueueBuffer(OALBuffer *toQueue)
{
    ObtainSource();

    UnqueueBuffers();

    alSourceQueueBuffers(sourceId, 1, &toQueue->bufferId);
    queuedBuffers.Add(toQueue);
    toQueue->AddRef();
}

void OALSource::Pause()
{
    ObtainSource();

    alSourcePause(sourceId);
}

void OALSource::Play()
{
    ObtainSource();

    if (type == OST_Preloop)
    {
        UnqueueBuffers();
        alSourceQueueBuffers(sourceId, 1, &oalBuffer->preloopBufferId);

        for (unsigned int i = 0; i < 10; i++)
            alSourceQueueBuffers(sourceId, 1, &oalBuffer->bufferId);
    }

    alSourcePlay(sourceId);
    curState = AL_PLAYING;
    wasStopped = false;
}

void OALSource::Update()
{
    curState = 0;

    if (type == OST_Preloop)
    {
        ALint processed = 0;
        alGetSourcei(sourceId, AL_BUFFERS_PROCESSED, &processed);

        while (processed--)
        {
            ALuint unqueued = 0;
            alSourceUnqueueBuffers(sourceId, 1, &unqueued);
            alSourceQueueBuffers(sourceId, 1, &oalBuffer->bufferId);
        }
    }
}

float OALSource::GetVolume()
{
    float decVol = log(1.0f / curVolume) * (-6.0f / log(2.0f));
    return decVol;
}

void OALSource::SetVolume(float volume)
{
    ObtainSource();

    float newVol = 1.0f / powf(2.0f, volume / -6.0f);
    newVol = newVol < 1.0f ? newVol : 1.0f;

    if (curVolume != newVol)
    {
        curVolume = newVol;
        alSourcef(sourceId, AL_GAIN, newVol);
    }
}
