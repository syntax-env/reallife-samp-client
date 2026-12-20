#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Core/Timer.h"

class CTaskTimer
{
    int m_iStartTime;
    int m_iDuration;
    uint8 m_bIsActive;
    uint8 m_bIsStopped;
public:
    CTaskTimer()
    {
        m_iStartTime = 0;
        m_iDuration = 0;
        m_bIsActive = false;
        m_bIsStopped = false;
    }
    CTaskTimer(const int, const int);
    void Set(const int iStartTime, const int iDuration)
    {
        m_iStartTime = iStartTime;
        m_iDuration = iDuration;
        m_bIsActive = true;
    }
    // despite the name, the original's restarts the timer with the new period (the DWARF has Set inlined in it, at
    // TaskTimer.h:36, starting now: the wander tasks' ScanForStuff)
    void AddTime(const int iExtraTime) { Set(CTimer::GetTimeInMilliseconds(), iExtraTime); }
    void Unset() { m_bIsActive = false; }
    bool IsSet() const { return m_bIsActive; }
    bool IsOutOfTime() const
    {
        if (m_bIsActive)
        {
            // a stopped timer restarts when asked (const, but it writes)
            if (m_bIsStopped)
            {
                const_cast<CTaskTimer *>(this)->m_iStartTime = CTimer::GetTimeInMilliseconds();
                const_cast<CTaskTimer *>(this)->m_bIsStopped = false;
            }
            return (uint32)(m_iStartTime + m_iDuration) <= CTimer::GetTimeInMilliseconds();
        }
        return false;
    }
    int32 GetTimeLeft() const
    {
        // the original's copies test m_bIsActive first (TaskTimer.h:70; 0 when not set: CTaskComplexSunbathe)
        if (m_bIsActive)
            return m_iStartTime + m_iDuration - CTimer::GetTimeInMilliseconds();
        return 0;
    }
    int32 GetTimeElapsed() const { return CTimer::GetTimeInMilliseconds() - m_iStartTime; }
    void Stop()
    {
        if (m_bIsActive)
        {
            m_bIsStopped = true;
            // the original's copies record GetTimeElapsed here; `m_iDuration -= GetTimeElapsed()` loads m_iDuration
            // after the call and computes start - now first (CTaskComplexEnterCarAsDriverTimed::StopTimer)
            m_iDuration = m_iDuration - GetTimeElapsed();
        }
    }
};

class CTickCounter
{
    int m_iCount;
    int m_iPeriod;
public:
    CTickCounter()
    {
        m_iCount = 0;
        m_iPeriod = 0;
    }
    ~CTickCounter() {}
    void SetPeriod(const int iPeriod) { m_iPeriod = iPeriod; }
    bool Tick()
    {
        bool bReturnValue = false;
        if (m_iCount == 0)
            bReturnValue = true;
        m_iCount++;
        if (m_iCount > m_iPeriod)
            m_iCount = 0;
        return bReturnValue;
    }
    int GetPeriod() { return m_iPeriod; }
    void SetCount(int c) { m_iCount = c; }
};
