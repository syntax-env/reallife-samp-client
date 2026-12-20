#pragma once

#include "dma.h"

class CTimer
{
public:
    static uint32 m_snTimeInMilliseconds;
    static uint32 m_snTimeInMillisecondsNonClipped;
    static uint32 m_snPreviousTimeInMilliseconds;
    static uint32 m_snPPreviousTimeInMilliseconds;
    static uint32 m_snPPPreviousTimeInMilliseconds;
    static uint32 m_snPPPPreviousTimeInMilliseconds;
    static uint32 m_snPreviousTimeInMillisecondsNonClipped;
    static uint32 m_snTimeInMillisecondsPauseMode;
    static float game_FPS;
    static float ms_fSlowMotionScale;
    static float ms_fTimeScale;
    static float ms_fTimeStep;
    static float ms_fTimeStepNonClipped;
    static float ms_fOldTimeStep;
    static UInt32 m_FrameCounter;
    static bool m_UserPause;
    static bool m_CodePause;
    static bool8 bSlowMotionActive;
    static bool8 bSkipProcessThisFrame;
    static void Initialise();
    static void Shutdown();
    static void Stop();
    static void Update();
    static void UpdateVariables(float timeElapsed);
    static void Suspend();
    static void Resume();
    static uint32 GetTimeInMilliseconds() { return m_snTimeInMilliseconds; }
    static uint32 GetTimeInMillisecondsNonClipped() { return m_snTimeInMillisecondsNonClipped; }
    static uint32 GetPreviousTimeInMilliseconds() { return m_snPreviousTimeInMilliseconds; }
    static uint32 GetPPreviousTimeInMilliseconds() { return m_snPPreviousTimeInMilliseconds; }
    static uint32 GetPPPreviousTimeInMilliseconds() { return m_snPPPreviousTimeInMilliseconds; }
    static uint32 GetPPPPreviousTimeInMilliseconds() { return m_snPPPPreviousTimeInMilliseconds; }
    static uint32 GetPreviousTimeInMillisecondsNonClipped() { return m_snPreviousTimeInMillisecondsNonClipped; }
    static uint32 GetTimeElapsedInMilliseconds() { return ms_fTimeStep / 50.0f * 1000.0f; }
    static float GetTimeElapsedInSeconds() { return GetTimeElapsedInMilliseconds() / 1000.0f; }
    static uint32 GetTimeElapsedInMillisecondsNonClipped() { return ms_fTimeStepNonClipped / 50.0f * 1000.0f; }
    static void SetTimeScale(float fTimeScale) { ms_fTimeScale = fTimeScale; }
    static float GetTimeScale() { return ms_fTimeScale; }
    static float GetTimeStep() { return ms_fTimeStep; }
    // the clamped value goes back into timeStep: every inlined copy's location list for it has the constant; the
    // original has the body on one line (Timer.h:91), the condition's rows at :47 and the store's at :101
    static void SetTimeStep(float timeStep)
    {
        if (timeStep <= 0.00001f)
            timeStep = 0.00001f;
        ms_fTimeStep = timeStep;
    }
    static float GetTimeStepNonClipped() { return ms_fTimeStepNonClipped; }
    static float GetTimeStepInSeconds() { return ms_fTimeStep / 50.0f; }
    static float GetTimeStepInSecondsNonClipped() { return ms_fTimeStepNonClipped / 50.0f; }
    static float GetOldTimeStep() { return ms_fOldTimeStep; }
    static uint32 GetDebugTimer();
    static uint32 GetCyclesPerMillisecond();
    static uint32 GetCyclesPerFrame();
    static uint32 GetCurrentTimeInCycles();
    static uint32 GetCurrentTimeInMilleseconds() { return GetCurrentTimeInCycles() / GetCyclesPerMillisecond(); }
    static uint32 GetCurrentTimeInPauseMode() { return m_snTimeInMillisecondsPauseMode; }
    static bool GetIsSlowMotionActive();
    static void StartUserPause();
    static void EndUserPause();
};
