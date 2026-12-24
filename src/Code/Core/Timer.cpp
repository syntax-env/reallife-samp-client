#include "Timer.h"
#include "../Renderer/specialfx.h"
#include "../Maths/Maths.h"
#include "../skeleton/skeleton.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"

// names ours, not the original's (unconfirmed)
#define TIMER_MS_PER_STEP 20.0f  // one time step: a frame at 50 frames a second
#define TIMER_MAX_FRAME_MS 300  // the most a frame adds to the game's clock
#define TIMER_MIN_STEP 0.01f  // the smallest time step while the game isn't paused
#define TIMER_MAX_STEP 3.0f  // the largest time step

uint32 CTimer::m_snTimeInMilliseconds;
uint32 CTimer::m_snTimeInMillisecondsNonClipped;
uint32 CTimer::m_snTimeInMillisecondsPauseMode;
uint32 CTimer::m_snPreviousTimeInMilliseconds;
uint32 CTimer::m_snPPreviousTimeInMilliseconds;
uint32 CTimer::m_snPPPreviousTimeInMilliseconds;
uint32 CTimer::m_snPPPPreviousTimeInMilliseconds;
uint32 CTimer::m_snPreviousTimeInMillisecondsNonClipped;
float CTimer::ms_fTimeScale;
float CTimer::ms_fSlowMotionScale;
float CTimer::ms_fTimeStep;
float CTimer::ms_fTimeStepNonClipped;
float CTimer::ms_fOldTimeStep;
float CTimer::game_FPS;
UInt32 CTimer::m_FrameCounter;
bool CTimer::m_UserPause;
bool CTimer::m_CodePause;
bool8 CTimer::bSlowMotionActive;
bool8 CTimer::bSkipProcessThisFrame;

struct TimerDefinition
{
    uint64 (*GetTime)();
    uint32 millisecondRatio;
};

TimerDefinition timerDef;
static uint32 gSuspendDepth;
static bool gTimerRunning;
static uint64 oldTimerValue;
static uint64 suspendTimerValue;
#ifdef SAMP_BUILD
static float s_msRemainder = 0.0f;
#endif

uint64 GetOSWPerformanceTime()
{
    return OS_TimeAccurate() * 1000000.0;
}

uint64 GetMillisecondTime()
{
    return RsTimer();
}

void SetupPerformanceCounters()
{
}

void CTimer::Initialise()
{
    m_UserPause = false;
    m_CodePause = false;
    bSlowMotionActive = false;
    bSkipProcessThisFrame = false;
    m_snTimeInMillisecondsNonClipped = 1;
    m_snTimeInMillisecondsPauseMode = 1;
    m_snPreviousTimeInMilliseconds = m_snPPreviousTimeInMilliseconds = m_snPPPreviousTimeInMilliseconds =
        m_snPPPPreviousTimeInMilliseconds = 0;
    m_snPreviousTimeInMillisecondsNonClipped = 0;
    ms_fTimeStep = ms_fTimeScale = 1.0f;
    ms_fOldTimeStep = 1.0f;
    ms_fSlowMotionScale = -1.0f;
    m_snTimeInMilliseconds = 0;
    m_FrameCounter = 0;
    gSuspendDepth = 0;
    gTimerRunning = false;
    game_FPS = 0.0f;
#ifdef SAMP_BUILD
    s_msRemainder = 0.0f;
#endif

    timerDef.GetTime = GetOSWPerformanceTime;
    timerDef.millisecondRatio = 1000;

    oldTimerValue = GetOSWPerformanceTime();
}

void CTimer::Shutdown()
{
    gTimerRunning = false;
}

void CTimer::Update()
{
    if (!timerDef.GetTime)
        return;

    gTimerRunning = true;
#ifdef SAMP_BUILD
    uint32 dtMs = m_snTimeInMillisecondsNonClipped - m_snPreviousTimeInMillisecondsNonClipped;
    if (dtMs > 0)
        game_FPS = 1000.0f / dtMs;
#else
    game_FPS = 1000.0f / (m_snTimeInMillisecondsNonClipped - m_snPreviousTimeInMillisecondsNonClipped);
#endif

    m_snPPPPreviousTimeInMilliseconds = m_snPPPreviousTimeInMilliseconds;
    m_snPPPreviousTimeInMilliseconds = m_snPPreviousTimeInMilliseconds;
    m_snPPreviousTimeInMilliseconds = m_snPreviousTimeInMilliseconds;
    m_snPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    m_snPreviousTimeInMillisecondsNonClipped = m_snTimeInMillisecondsNonClipped;

    uint64 time = timerDef.GetTime();

    float timeElapsed;

    timeElapsed = (time - oldTimerValue);

    if (!m_UserPause && !m_CodePause)
        timeElapsed *= ms_fTimeScale;

    oldTimerValue = time;
    m_snTimeInMillisecondsPauseMode += timeElapsed / timerDef.millisecondRatio;

    if (m_UserPause || m_CodePause)
        timeElapsed = 0.0f;

    UpdateVariables(timeElapsed);

    m_FrameCounter++;
}

void CTimer::UpdateVariables(float timeElapsed)
{
    float millisecondsElapsed = timeElapsed / timerDef.millisecondRatio;

#ifdef SAMP_BUILD
    s_msRemainder += millisecondsElapsed;
    uint32 wholeMs = (uint32)s_msRemainder;
    s_msRemainder -= (float)wholeMs;

    m_snTimeInMillisecondsNonClipped += wholeMs;
    ms_fTimeStepNonClipped = millisecondsElapsed / TIMER_MS_PER_STEP;

    m_snTimeInMilliseconds += MIN(TIMER_MAX_FRAME_MS, wholeMs);
#else
    m_snTimeInMillisecondsNonClipped += millisecondsElapsed;
    ms_fTimeStepNonClipped = millisecondsElapsed / TIMER_MS_PER_STEP;

    m_snTimeInMilliseconds += MIN(TIMER_MAX_FRAME_MS, (uint32)millisecondsElapsed);
#endif

    if (ms_fTimeStepNonClipped < TIMER_MIN_STEP && !m_UserPause && !m_CodePause && !CSpecialFX::bSnapShotActive)
        ms_fTimeStepNonClipped = TIMER_MIN_STEP;

    ms_fOldTimeStep = ms_fTimeStep;
    SetTimeStep(CMaths::Min(ms_fTimeStepNonClipped, TIMER_MAX_STEP));
}

void CTimer::Suspend()
{
    if (gTimerRunning == true)
    {
        if (++gSuspendDepth <= 1)
            suspendTimerValue = timerDef.GetTime();
    }
}

void CTimer::Resume()
{
    if (gTimerRunning != true)
        return;

    if (--gSuspendDepth != 0)
        return;

    uint64 time = timerDef.GetTime();
    oldTimerValue = time - suspendTimerValue + oldTimerValue;
}

uint32 CTimer::GetCyclesPerMillisecond()
{
    return timerDef.millisecondRatio;
}

uint32 CTimer::GetCyclesPerFrame()
{
    return timerDef.millisecondRatio * TIMER_MS_PER_STEP;
}

uint32 CTimer::GetCurrentTimeInCycles()
{
    return GetOSWPerformanceTime() - oldTimerValue;
}

void CTimer::Stop()
{
    m_snPPPPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    m_snPPPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    m_snPPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    m_snPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    gTimerRunning = false;
    m_snPreviousTimeInMillisecondsNonClipped = m_snTimeInMillisecondsNonClipped;
}

bool CTimer::GetIsSlowMotionActive()
{
    return ms_fTimeScale < 1.0f;
}

void CTimer::StartUserPause()
{
    m_UserPause = true;
}

void CTimer::EndUserPause()
{
    m_UserPause = false;
}
