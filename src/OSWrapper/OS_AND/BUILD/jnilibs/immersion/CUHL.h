#pragma once

#include <stdint.h>
#include <sys/types.h>

typedef u_int8_t VibeUInt8;

typedef int32_t VibeInt32;

typedef VibeInt32 VibeStatus;

// Immersion's UHL API (libImmEmulatorJ, imported): the parameter types are from the calls in TouchSenseImm.cpp, the
// names unconfirmed (the DWARF has no declarations of imported functions)
#include <jni.h>

#define VIBE_EFFECT_STATE_PLAYING 1

extern "C"
{
    VibeStatus ImmVibeInitialize2(VibeInt32 nVersion, JavaVM *vm, jobject context);
    VibeStatus ImmVibeTerminate();
    VibeStatus ImmVibeOpenDevice(VibeInt32 nDeviceIndex, VibeInt32 *phDeviceHandle);
    VibeStatus ImmVibeCloseDevice(VibeInt32 hDeviceHandle);
    VibeStatus ImmVibeGetEffectState(VibeInt32 hDeviceHandle, VibeInt32 hEffectHandle, VibeInt32 *pnEffectState);
    VibeStatus ImmVibeStopPlayingEffect(VibeInt32 hDeviceHandle, VibeInt32 hEffectHandle);
    VibeStatus ImmVibePlayUHLEffect(VibeInt32 hDeviceHandle, VibeInt32 nEffectIndex, VibeInt32 *phEffectHandle);
    VibeStatus ImmVibeGetIVTEffectIndexFromName(const VibeUInt8 *pIVT, const char *szEffectName,
                                                VibeInt32 *pnEffectIndex);
}
