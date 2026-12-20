#pragma once

#include "../../OSWrapper/OAL/Soft/AL/al.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBArray.h"
#include "../../OSWrapper/OS_BASE/OS/OSMutex.h"
#include "../Maths/Vector.h"

class CVector;
class OALBase;
class OALBuffer;
class OALSource;

extern OSMutex trashMutex;

void OALService();

class OALBase
{
    friend void OALService();

    static OSArray<OALBase *> trashCan;
    static unsigned int livingCount;

protected:
    unsigned int refCount;

    OALBase()
    {
        refCount = 1;
        livingCount++;
    }

    virtual ~OALBase() { livingCount--; }

public:
    void AddRef() { refCount++; }

    void Release()
    {
        refCount--;

        if (refCount == 0)
        {
            OS_MutexObtain(trashMutex);
            trashCan.Add(this);
            OS_MutexRelease(trashMutex);
        }
    }
};

class OALBuffer : public OALBase
{
    friend class OALSource;

    ALuint bufferId;
    ALuint preloopBufferId;
    unsigned int bufferSize;

public:
    OALBuffer(void *, unsigned int, unsigned int, unsigned int);
    OALBuffer(void *, unsigned int, void *, unsigned int, unsigned int, unsigned int);
    unsigned int GetSize() const { return bufferSize; }
    virtual ~OALBuffer();
};

enum OALSourceType
{
    OST_Uninitialized,
    OST_Static,
    OST_Preloop,
    OST_Streaming,
};

class OALSource : public OALBase
{
    friend void OALService();

    ALuint sourceId;
    OALSourceType type;
    static OSArray<OALSource *> activeSources;
    OALBuffer *oalBuffer;
    OSArray<OALBuffer *> queuedBuffers;
    unsigned int posOffset;
    float curVolume;
    ALint curState;
    bool wasStopped;

    bool IsValid();
    void ObtainSource();
    void UnqueueBuffers();
    void Update();

protected:
    virtual ~OALSource();

public:
    OALSource();
    void SetData(void *dataPtr, unsigned int numBytes, unsigned int freq, unsigned int channels);
    bool IsStreaming() const;
    void SetZero(unsigned int numBytes, unsigned int freq);
    void SetBuffer(OALBuffer *withBuffer);
    void SetStream();
    void QueueBuffer(OALBuffer *toQueue);
    ALint GetState(bool force)
    {
        ObtainSource();

        if (force || curState == 0)
        {
            curState = AL_STOPPED;
            alGetSourcei(sourceId, AL_SOURCE_STATE, &curState);
        }

        return curState;
    }
    float GetVolume();
    void SetVolume(float volume);
    void SetPitch(float pitch)
    {
        ObtainSource();

        alSourcef(sourceId, AL_PITCH, pitch);
    }
    void Play();
    void Pause();
    void Stop()
    {
        if (type == OST_Preloop)
            UnqueueBuffers();

        alSourceStop(sourceId);
        posOffset = 0;
        curState = AL_STOPPED;
        wasStopped = true;
    }
    void SetPosition(CVector *pPosition)
    {
        ObtainSource();

        alSource3f(sourceId, AL_POSITION, pPosition->x, pPosition->y, pPosition->z);
    }
    ALuint GetPlaybackPosition()
    {
        ALint val;
        alGetSourcei(sourceId, AL_BYTE_OFFSET, &val);
        return val + posOffset;
    }
    void SetPlaybackPosition(ALuint pos)
    {
        ObtainSource();

        alSourcei(sourceId, AL_BYTE_OFFSET, pos);
        posOffset = pos;
    }
    void SetLooping(bool looping)
    {
        ObtainSource();

        if (type != OST_Preloop)
            alSourcei(sourceId, AL_LOOPING, looping);
    }
    bool WasStopped() const { return wasStopped; }
};
