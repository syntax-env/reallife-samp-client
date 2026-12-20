#pragma once

#include "AEAudioChannel.h"
#include "../Core/dma.h"

class OALBuffer;

class CAEStaticChannel : public CAEAudioChannel
{
    Bool8 m_bNeedData;
    Bool8 m_bNeedFade;
    Bool8 m_bShouldPlay;
    UInt32 m_dwLoopStart;
    UInt32 m_dwLoopEnd;
    UInt32 m_dwLoopSlots;
    UInt32 m_dwPlayStartTime;
    UInt32 m_dwPreLoopTime;
    UInt32 m_plOffset;
    UInt32 m_dwLoopLength;
    UInt16 m_preLoopSlots;
    void *m_pAudioData;
    UInt16 m_soundID;
    Bool8 m_bHardwareMixing;

public:
    Int16 m_bankSlotID;
    CAEStaticChannel(UInt16, UInt32, UInt16);
    virtual ~CAEStaticChannel();
    Bool8 SetAudioData(void *buffer, UInt32 numBytes, UInt16 SoundID, Int16 BankSlotID, Int16 loopStartOffset,
                       UInt16 SampleRate);
    Bool8 SetAudioBuffer(OALBuffer *buffer, UInt16 SoundID, Int16 BankSlotID, Int16 loopStartOffset, UInt16 SampleRate);
    virtual void Service();
    virtual Bool8 IsSoundPlaying();
    virtual void Play(Int16 StartOffsetMs, Int8 SoundFlags, float freqFac);
    virtual void SynchPlayback();
    virtual void Stop();
    virtual long int GetPlayTime();
    virtual long int GetLength();
};
