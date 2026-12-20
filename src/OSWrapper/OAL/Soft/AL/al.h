// Partial: OpenAL Soft's al.h; the types are from the DWARF, the constants and prototypes from the OpenAL 1.1 API.
// Declarations are added as decompiled units need them.
#pragma once

typedef char ALboolean;
typedef char ALchar;
typedef signed char ALbyte;
typedef unsigned char ALubyte;
typedef short ALshort;
typedef unsigned short ALushort;
typedef int ALint;
typedef unsigned int ALuint;
typedef int ALsizei;
typedef int ALenum;
typedef float ALfloat;
typedef double ALdouble;
typedef void ALvoid;

#define AL_NONE 0
#define AL_PITCH 0x1003
#define AL_POSITION 0x1004
#define AL_VELOCITY 0x1006
#define AL_LOOPING 0x1007
#define AL_BUFFER 0x1009
#define AL_GAIN 0x100A
#define AL_ORIENTATION 0x100F
#define AL_SOURCE_STATE 0x1010
#define AL_PLAYING 0x1012
#define AL_STOPPED 0x1014
#define AL_BUFFERS_PROCESSED 0x1016
#define AL_BYTE_OFFSET 0x1026
#define AL_FORMAT_MONO16 0x1101
#define AL_FORMAT_STEREO16 0x1103

#ifdef __cplusplus
extern "C"
{
#endif

    void alGenSources(ALsizei n, ALuint *sources);
    void alDeleteSources(ALsizei n, const ALuint *sources);
    void alSourcef(ALuint source, ALenum param, ALfloat value);
    void alSource3f(ALuint source, ALenum param, ALfloat value1, ALfloat value2, ALfloat value3);
    void alSourcei(ALuint source, ALenum param, ALint value);
    void alGetSourcei(ALuint source, ALenum param, ALint *value);
    void alSourcePlay(ALuint source);
    void alSourcePause(ALuint source);
    void alSourceStop(ALuint source);
    void alSourceQueueBuffers(ALuint source, ALsizei nb, const ALuint *buffers);
    void alSourceUnqueueBuffers(ALuint source, ALsizei nb, ALuint *buffers);
    void alGenBuffers(ALsizei n, ALuint *buffers);
    void alDeleteBuffers(ALsizei n, const ALuint *buffers);
    void alBufferData(ALuint buffer, ALenum format, const ALvoid *data, ALsizei size, ALsizei freq);
    void alListenerf(ALenum param, ALfloat value);
    void alListener3f(ALenum param, ALfloat value1, ALfloat value2, ALfloat value3);
    void alListenerfv(ALenum param, const ALfloat *values);
    void alDistanceModel(ALenum distanceModel);

#ifdef __cplusplus
}
#endif
