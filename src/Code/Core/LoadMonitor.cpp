#include "LoadMonitor.h"
#include "Timer.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include <string.h>

CLoadMonitor g_LoadMonitor;

CLoadMonitor::CLoadMonitor()
{
    m_bInFrame = false;
    m_bUseLoadMonitor = true;
    m_eProcLevel = eProcLevelOk;
    m_bEnableAmbientCrime = true;
    m_LastTime = CTimer::GetTimeInMilliseconds();
    m_NumFramesThisSec = 0;
    m_FPS = 0;

    for (int t = 0; t < eNumLoadTypes; t++)
    {
        m_iMaxCycles[t] = 0;
        m_fAveragedCyclesThisSecond[t] = 0.0f;
    }
    memset(m_iCyclesHistory, 0, sizeof(m_iCyclesHistory));

    m_fPeakLevels[ePedAI] = 15.0f;
    m_fPeakLevels[eCollision] = 20.0f;
    m_fPeakLevels[eNumStreamingRequests] = 10.0f;
    m_fPeakLevels[eMoveSpeed] = 50.0f;

    m_DisplayType = eNone;
    m_VarConsoleDisplayType = eNone;
}

CLoadMonitor::~CLoadMonitor()
{
}

void CLoadMonitor::BeginFrame()
{
    for (int t = 0; t < eNumLoadTypes; t++)
        m_iCyclesThisFrame[t] = 0;

    m_bInFrame = true;
}

void CLoadMonitor::StartTimer(ELoadType type)
{
    m_iStartTimes[type] = CTimer::GetCurrentTimeInCycles();
}

void CLoadMonitor::EndTimer(ELoadType type)
{
    m_iCyclesThisFrame[type] += CTimer::GetCurrentTimeInCycles() - m_iStartTimes[type];
}

void CLoadMonitor::EndFrame()
{
    int t;
    CPlayerPed *ped = FindPlayerPed(-1);
    CVector movevec;
    float movespeed;

    if (ped)
    {
        if (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle)
        {
            movevec = ped->m_pMyVehicle->m_vecMoveSpeed;
            movevec *= 50.0f;
        }
        else
        {
            movevec = ped->m_vecMoveSpeed;
            movevec *= 50.0f;
        }
        movespeed = movevec.Magnitude();
        m_iCyclesThisFrame[eMoveSpeed] = movespeed;
    }

    for (t = 0; t < eNumLoadTypes; t++)
    {
        if (m_iCyclesThisFrame[t] > m_iMaxCycles[t])
            m_iMaxCycles[t] = m_iCyclesThisFrame[t];
        m_fAveragedCyclesThisSecond[t] += m_iCyclesThisFrame[t];
    }

    uint32 mstime = CTimer::GetTimeInMilliseconds();
    uint32 delta = mstime - m_LastTime;

    if (delta > 2000)
    {
        m_NumFramesThisSec = 0;
        m_LastTime = mstime;
        return;
    }
    else if (delta < 1000)
    {
        m_NumFramesThisSec++;
    }
    else
    {
        m_FPS = m_NumFramesThisSec;
        m_LastTime = mstime;

        if (m_NumFramesThisSec == 0)
            m_NumFramesThisSec = 1;
        float recip = 1.0f / m_NumFramesThisSec;

        for (t = 0; t < eNumLoadTypes; t++)
            m_fAveragedCyclesThisSecond[t] *= recip;

        m_NumFramesThisSec = 0;

        for (t = 0; t < eNumLoadTypes; t++)
        {
            for (int a = 7; a > 0; a--)
                m_iCyclesHistory[t][a] = m_iCyclesHistory[t][a - 1];
            m_iCyclesHistory[t][0] = m_fAveragedCyclesThisSecond[t];
            m_fAveragedCyclesThisSecond[t] = 0.0f;
        }

        m_eProcLevel = eProcLevelOk;

        float average, val, normalized;

        for (t = 0; t < eNumLoadTypes; t++)
        {
            if (m_iMaxCycles[t])
            {
                average = 0.0f;
                for (int a = 0; a < 8; a++)
                    average += m_iCyclesHistory[t][a];
                average /= 8.0f;

                if (average > m_iMaxCycles[t])
                    average = m_iMaxCycles[t];

                m_fSmoothedValues[t] = average;
            }
            else
            {
                average = 0.0f;
                m_fSmoothedValues[t] = 0.0f;
            }

            val = average;
            if (t != eNumStreamingRequests && t != eMoveSpeed)
                val = average / CTimer::GetCyclesPerMillisecond();

            normalized = val / m_fPeakLevels[t];

            if (normalized > 0.66666f && m_eProcLevel < eProcLevelHigh)
            {
                m_eProcLevel = eProcLevelHigh;
            }
            else if (normalized > 0.33333f && m_eProcLevel < eProcLevelMed)
            {
                m_eProcLevel = eProcLevelMed;
            }

            m_fNormalizedPeakRangeValues[t] = normalized;
            m_fSmoothedValues[t] /= m_iMaxCycles[t];
        }
    }

    if (m_bForceProcLevel)
        m_eProcLevel = m_eProcLevelToForce;
}

void CLoadMonitor::Render()
{
}
