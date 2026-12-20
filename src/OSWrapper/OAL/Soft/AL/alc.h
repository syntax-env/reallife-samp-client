// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

struct ALCcontext_struct;
struct ALCdevice_struct;

typedef struct ALCdevice_struct ALCdevice;

typedef struct ALCcontext_struct ALCcontext;

typedef char ALCboolean;

typedef char ALCchar;

typedef int ALCint;

typedef unsigned int ALCuint;

typedef int ALCsizei;

typedef int ALCenum;

typedef void ALCvoid;

#define ALC_FREQUENCY 0x1007

#ifdef __cplusplus
extern "C"
{
#endif

    ALCdevice *alcOpenDevice(const ALCchar *devicename);
    ALCcontext *alcCreateContext(ALCdevice *device, const ALCint *attrlist);
    ALCboolean alcMakeContextCurrent(ALCcontext *context);
    void alcDestroyContext(ALCcontext *context);
    ALCboolean alcCloseDevice(ALCdevice *device);

    // The Android port's additions, defined in ALc.c (that this header declares them is unconfirmed)
    void AudioSetHRTF(ALCdevice *device, int value);
    void PauseOpenSLES(ALCdevice *Device, int value);

#ifdef __cplusplus
}
#endif
