#include "onsctime.h"

#include <stdio.h>
#include <string.h>

#include "script.h"
#include "../Audio/AudioEngine.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../FrontEnd/hud_colour.h"
#include "../FrontEnd/hud.h"

// the DWARF's anonymous enum in this file (onsctime.cpp:34)
enum
{
    DEFAULT_SECS_TO_START_BEEPING = 12,
};

void COnscreenTimerEntry::ProcessForDisplayClock()
{
    Int32 TotalSeconds, Minutes, Seconds;
    TotalSeconds = *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] / 1000;

    Minutes = TotalSeconds / 60;
    Seconds = TotalSeconds % 60;

    Minutes = Minutes % 100;

    sprintf(ClockString, "%02d:%02d", Minutes, Seconds);
}

void COnscreenCounterEntry::ProcessForDisplayCounter(UInt16 CounterDisplayMethod)
{
    Int32 CounterValue1 = *(Int32 *)&CTheScripts::ScriptSpace[CounterIndex];
    if (CounterValue1 < 0)
        CounterValue1 = 0;

    Int32 CounterValue2;
    if (CounterDisplayMethod == COUNTER_DISPLAY_NUMBER_NUMBER)
        CounterValue2 = *(Int32 *)&CTheScripts::ScriptSpace[CounterIndex2];

    switch (CounterDisplayMethod)
    {
    case COUNTER_DISPLAY_NUMBER:
    case COUNTER_DISPLAY_BAR:
        sprintf(CounterString, "%d", CounterValue1);
        break;
    case COUNTER_DISPLAY_NUMBER_NUMBER:
        sprintf(CounterString, "%d / %d", CounterValue1, CounterValue2);
        break;
    }
}

void COnscreenCounterEntry::SetColourID(uint8 iCol_id)
{
    iColour_id = iCol_id;
}

void COnscreenTimerEntry::Process()
{
    if (ClockIndex == 0)
        return;

    Int32 TimeStep = CTimer::GetTimeElapsedInMilliseconds();
    Int32 OldTimeInSeconds = *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] / 1000;

    if (bCountDown)
    {
        *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] -= TimeStep;

        if (*(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] < 0)
        {
            *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] = 0;
            ClockIndex = 0;
            ClockTextKey[0] = 0;
            Clock = false;
        }
        else if (OldTimeInSeconds < SecsToStartBeeping)
        {
            if (TheCamera.m_WideScreenOn == false)
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_TIMER_COUNT, 0.0f, 1.0f);
        }
    }
    else
    {
        *(Int32 *)&CTheScripts::ScriptSpace[ClockIndex] += TimeStep;
    }
}

void COnscreenTimer::Init()
{
    UInt16 loop, loop2;

    FreezeTimers = false;

    for (loop = 0; loop < 4; loop++)
    {
        CounterEntry[loop].CounterIndex = 0;
        CounterEntry[loop].CounterIndex2 = 0;
        for (loop2 = 0; loop2 < 10; loop2++)
            CounterEntry[loop].CounterTextKey[loop2] = 0;
        CounterEntry[loop].CounterDisplayMethod = COUNTER_DISPLAY_NUMBER;
        CounterEntry[loop].Counter = false;
        CounterEntry[loop].bFlashWhenFirstDisplayed = true;
    }

    for (loop = 0; loop < 1; loop++)
    {
        TimerEntry[loop].ClockIndex = 0;
        for (loop2 = 0; loop2 < 10; loop2++)
            TimerEntry[loop].ClockTextKey[loop2] = 0;
        TimerEntry[loop].Clock = false;
        TimerEntry[loop].bCountDown = true;
        TimerEntry[loop].SecsToStartBeeping = DEFAULT_SECS_TO_START_BEEPING;
    }
}

void COnscreenTimer::ProcessForDisplay()
{
    UInt16 loop;
    COnscreenTimerEntry *pTempTimer;
    COnscreenCounterEntry *pTempCounter;

    if (CHud::m_Wants_To_Draw_Hud)
    {
        ClockOrCountersToDisplay = false;

        pTempTimer = &TimerEntry[0];
        pTempTimer->Clock = false;
        if (pTempTimer->ClockIndex)
        {
            pTempTimer->ProcessForDisplayClock();
            pTempTimer->Clock = true;
            ClockOrCountersToDisplay = true;
        }

        pTempCounter = CounterEntry;
        for (loop = 0; loop < 4; loop++, pTempCounter++)
        {
            pTempCounter->Counter = false;
            if (pTempCounter->CounterIndex)
            {
                pTempCounter->ProcessForDisplayCounter(pTempCounter->CounterDisplayMethod);
                pTempCounter->Counter = true;
                ClockOrCountersToDisplay = true;
            }
        }
    }
}

void COnscreenTimer::Process()
{
    UInt16 loop;
    COnscreenTimerEntry *pTempEntry;

    if (FreezeTimers)
        return;

    for (loop = 0; loop < 1; loop++)
    {
        pTempEntry = &TimerEntry[loop];
        pTempEntry->Process();
    }
}

void COnscreenTimer::AddClock(UInt32 NewClockIndex, Char *pTextKey, bool bCountdown)
{
    UInt16 loop = 0;
    COnscreenTimerEntry *pTempEntry = &TimerEntry[loop];

    if (pTempEntry->ClockIndex == 0)
    {
        pTempEntry->ClockIndex = NewClockIndex;
        pTempEntry->bCountDown = bCountdown;
        if (pTextKey)
            strncpy(pTempEntry->ClockTextKey, pTextKey, 10);
        else
            pTempEntry->ClockTextKey[0] = 0;
    }
}

void COnscreenTimer::AddCounter(UInt32 NewCounterIndex, UInt16 DisplayMethod, Char *pTextKey, UInt16 CounterSlot)
{
    UInt16 loop = 0;
    COnscreenCounterEntry *pTempEntry = &CounterEntry[CounterSlot];

    if (pTempEntry->CounterIndex == 0)
    {
        pTempEntry->CounterIndex = NewCounterIndex;
        if (pTextKey)
            strncpy(pTempEntry->CounterTextKey, pTextKey, 10);
        else
            pTempEntry->CounterTextKey[0] = 0;
        pTempEntry->CounterIndex2 = 0;
        pTempEntry->CounterDisplayMethod = DisplayMethod;
        pTempEntry->bFlashWhenFirstDisplayed = true;
        pTempEntry->SetColourID(HUD_COLOUR_LIGHTBLUE);
    }
}

void COnscreenTimer::AddCounterCounter(UInt32 NewCounterIndex1, UInt32 NewCounterIndex2, Char *pTextKey,
                                       UInt16 CounterSlot)
{
    UInt16 loop = 0;
    COnscreenCounterEntry *pTempEntry = &CounterEntry[CounterSlot];

    if (pTempEntry->CounterIndex == 0)
    {
        pTempEntry->CounterIndex = NewCounterIndex1;
        pTempEntry->CounterIndex2 = NewCounterIndex2;
        if (pTextKey)
            strncpy(pTempEntry->CounterTextKey, pTextKey, 10);
        else
            pTempEntry->CounterTextKey[0] = 0;
        pTempEntry->CounterDisplayMethod = COUNTER_DISPLAY_NUMBER_NUMBER;
        pTempEntry->bFlashWhenFirstDisplayed = true;
    }
}

void COnscreenTimer::ClearClock(UInt32 ClockIndex)
{
    UInt16 loop;

    for (loop = 0; loop < 1; loop++)
    {
        if (TimerEntry[loop].ClockIndex == ClockIndex)
        {
            TimerEntry[loop].ClockIndex = 0;
            TimerEntry[loop].ClockTextKey[0] = 0;
            TimerEntry[loop].Clock = false;
            TimerEntry[loop].bCountDown = true;
        }
    }
}

void COnscreenTimer::ClearCounter(UInt32 CounterIndex)
{
    UInt16 loop;

    for (loop = 0; loop < 4; loop++)
    {
        if (CounterEntry[loop].CounterIndex == CounterIndex)
        {
            CounterEntry[loop].CounterIndex = 0;
            CounterEntry[loop].CounterIndex2 = 0;
            CounterEntry[loop].CounterTextKey[0] = 0;
            CounterEntry[loop].CounterDisplayMethod = COUNTER_DISPLAY_NUMBER;
            CounterEntry[loop].Counter = false;
        }
    }
}

void COnscreenTimer::SetCounterFlashWhenFirstDisplayed(UInt32 CounterIndex, Bool8 bFlash)
{
    UInt16 loop;

    for (loop = 0; loop < 4; loop++)
    {
        if (CounterEntry[loop].CounterIndex == CounterIndex)
            CounterEntry[loop].bFlashWhenFirstDisplayed = bFlash;
    }
}

void COnscreenTimer::SetClockBeepCountdownSecs(UInt32 TimerIndex, UInt32 Secs)
{
    UInt16 loop;

    for (loop = 0; loop < 1; loop++)
    {
        if (TimerEntry[loop].ClockIndex == TimerIndex)
            TimerEntry[loop].SecsToStartBeeping = Secs;
    }
}

void COnscreenTimer::SetCounterColourID(UInt32 CounterIndex, uint8 ColourID)
{
    UInt16 loop;

    for (loop = 0; loop < 4; loop++)
    {
        if (CounterEntry[loop].CounterIndex == CounterIndex)
            CounterEntry[loop].SetColourID(ColourID);
    }
}
