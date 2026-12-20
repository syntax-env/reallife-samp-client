// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../MSVC PC files/msvc_pch_emu.h"
#include "../../OSWrapper/OS_BASE/OS/OSThread.h"

// name ours, not the original's (unconfirmed)
#define MAX_FADE_REQUESTS 64

class OALSource;

enum AE_FADE_STATE
{
    AE_FADE_STATE_IDLE,
    AE_FADE_STATE_ACTIVE,
    AE_FADE_STATE_CANCELLED,
};

typedef struct
{
    OALSource *oalSource;
    float startVol;
    float finishVol;
    float volDiff;
    float currentVol;
    bool shouldStop;
    uint16 duration;
    AE_FADE_STATE state;
    uint32 timeRequested;
} FadeRequest;

class CAESmoothFadeThread
{
    OSThreadHandle m_Thread;
    FadeRequest m_fadeRequests[MAX_FADE_REQUESTS];
    bool m_bInitialised;
    bool m_bActive;
    uint16 m_numRequests;
    uint16 m_lastRequest;
    uint16 m_oldestRequest;
    UInt32 m_currentTime;
    bool m_bSmoothFadesDisabled;
    int m_nSmoothFades;

public:
    CAESmoothFadeThread();
    ~CAESmoothFadeThread();
    bool Initialise();
    void WaitForExit();
    void Start();
    void Stop();
    bool RequestFade(OALSource *oalSource, float finishVolume, Int16 duration, bool shouldStop);
    void CancelFade(OALSource *oalSource);
    void SetBufferVolume(OALSource *oalSource, float volume);
    void Enable();
    void Disable();
    void SetSmoothFadeLimit(int nSmoothFades) { m_nSmoothFades = nSmoothFades; }
    uint64 GetTimeInMilliseconds();

private:
    void InitialiseRequestSlots();
    static DWORD SmoothFadeProc(LPVOID param);
    void Service();
};

// defined in AEAudioHardwarePC.cpp
extern CAESmoothFadeThread AESmoothFadeThread;
