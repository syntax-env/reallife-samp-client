#pragma once

#include "Endianness.h"
#include "dma.h"

enum ELoadType
{
    ePedAI,
    eCollision,
    eNumStreamingRequests,
    eMoveSpeed,
    eNumLoadTypes,
    eTopIndexUsedForProcessorUsage = 3,
};

enum EProcessingLevel
{
    eProcLevelOk,
    eProcLevelMed,
    eProcLevelHigh,
};

enum ELoadMonitorDisplay
{
    eNone,
    eCompact,
    eCompactPlusGraph,
};

class CLoadMonitor
{
    uint32 m_bInFrame;
    uint32 m_bUseLoadMonitor;
    uint32 m_bForceProcLevel;
    ELoadMonitorDisplay m_DisplayType;
    UInt32 m_VarConsoleDisplayType;
    EProcessingLevel m_eProcLevel;
    EProcessingLevel m_eProcLevelToForce;
    bool m_bEnableAmbientCrime;
    uint32 m_LastTime;
    uint32 m_NumFramesThisSec;
    uint32 m_FPS;
    uint32 m_iStartTimes[4];
    uint32 m_iCyclesThisFrame[4];
    uint32 m_iMaxCycles[4];
    float m_fSmoothedValues[4];
    float m_fPeakLevels[4];
    float m_fNormalizedPeakRangeValues[4];
    float m_fAveragedCyclesThisSecond[4];
    uint32 m_iCyclesHistory[4][8];
    uint8 m_GraphPoints[4][100];
    int m_iCurrentGraphIndex;
public:
    CLoadMonitor();
    ~CLoadMonitor();
    void BeginFrame();
    void EndFrame();
    void StartTimer(ELoadType type);
    void EndTimer(ELoadType type);
    void Render();
    EProcessingLevel GetProcLevel() { return m_eProcLevel; }
    bool GetInUse();
    void SetInUse(bool);
    bool IsForcingProcLevel();
    void StopForcingProcLevel();
    void ForceProcLevel(EProcessingLevel);
    bool IsAmbientCrimeEnabled() { return m_bEnableAmbientCrime; }
    void EnableAmbientCrime() { m_bEnableAmbientCrime = true; }
    void DisableAmbientCrime() { m_bEnableAmbientCrime = false; }
    void SetTimeForThisFrame(ELoadType t, uint32 v);
};

inline void CLoadMonitor::SetTimeForThisFrame(ELoadType t, uint32 v)
{
    m_iCyclesThisFrame[t] = v;
}

// defined in LoadMonitor.cpp
extern CLoadMonitor g_LoadMonitor;
