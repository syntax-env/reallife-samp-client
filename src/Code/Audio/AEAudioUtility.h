// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "AEBasicDefinitions.h"
#include "../Core/dma.h"

class CVehicle;

class CAEAudioUtility
{
    static float m_sfLogLookup[50][2];
public:
    CAEAudioUtility();
    ~CAEAudioUtility();
    static void StaticInitialise();
    static Int32 GetRandomNumberInRange(Int32 Min, Int32 Max);
    static float GetRandomNumberInRange(float Min, float Max);
    static Bool8 ResolveProbability(float Probability);
    static Bool8 GetBankAndSoundFromScriptSlotAudioEvent(tAudioEvent *pScriptSlotAudioEvent, int *pBankID,
                                                         int *pSoundID, int Slot);
    static float GetPiecewiseLinear(float fRatio, Int16 Nodes, float (*Graph)[2]);
    static CVehicle *FindVehicleOfPlayer();
    static float AudioLog10(float fRatio);
    static uint64 GetCurrentTimeInMilliseconds();
    static Int32 ConvertFromBytesToMS(UInt32 NumBytes, UInt32 SamplesPerSecond, UInt16 NumChannels);
    static Int32 ConvertFromMSToBytes(UInt32 NumMilliseconds, UInt32 SamplesPerSecond, UInt16 NumChannels);
};
