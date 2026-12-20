#include "Clock.h"
#include "Stats.h"
#include "Timer.h"
#include "../Control/cheat.h"

uint8 CClock::daysInMonth[12] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
uint32 CClock::ms_nMillisecondsPerGameMinute;
uint32 CClock::ms_nLastClockTick;
uint8 CClock::ms_nGameClockMonths;
uint8 CClock::ms_nGameClockDays;
uint8 CClock::ms_nGameClockHours;
uint8 CClock::ms_nGameClockMinutes;
uint16 CClock::ms_nGameClockSeconds;
uint8 CClock::CurrentDay;
uint8 CClock::ms_Stored_nGameClockMonths;
uint8 CClock::ms_Stored_nGameClockDays;
uint8 CClock::ms_Stored_nGameClockHours;
uint8 CClock::ms_Stored_nGameClockMinutes;
uint16 CClock::ms_Stored_nGameClockSeconds;
bool CClock::bClockHasBeenStored;

void CClock::Initialise(uint32 nMillisecondsPerGameMinute)
{
    ms_nMillisecondsPerGameMinute = nMillisecondsPerGameMinute;
    ms_nLastClockTick = CTimer::GetTimeInMilliseconds();
    ms_nGameClockMonths = 1;
    ms_nGameClockDays = 1;
    ms_nGameClockHours = 12;
    ms_nGameClockMinutes = 0;
    ms_nGameClockSeconds = 0;
    bClockHasBeenStored = false;

    // CurrentDay is the day of the week, 1 to 7
    CurrentDay = 4;
}

// Set the time; a nonzero nDay also sets the day of the week and moves the date on by a day
void CClock::SetGameClock(uint8 nHours, uint8 nMinutes, uint8 nDay)
{
    ms_nLastClockTick = CTimer::GetTimeInMilliseconds();
    ms_nGameClockHours = nHours;
    ms_nGameClockMinutes = nMinutes;
    if (nDay)
    {
        CurrentDay = nDay;
        ms_nGameClockDays++;
    }
    ms_nGameClockSeconds = 0;
    NormaliseGameClock();
}

// Carry overflowing seconds, minutes and hours upwards; the month rolls over after day 31 whatever its length
void CClock::NormaliseGameClock()
{
    while (ms_nGameClockSeconds >= 60)
    {
        ms_nGameClockSeconds -= 60;
        ms_nGameClockMinutes++;
    }
    while (ms_nGameClockMinutes >= 60)
    {
        ms_nGameClockMinutes -= 60;
        ms_nGameClockHours++;
    }
    while (ms_nGameClockHours >= 24)
    {
        ms_nGameClockDays++;
        ms_nGameClockHours -= 24;
    }
    while (ms_nGameClockDays > 31)
    {
        ms_nGameClockMonths++;
        ms_nGameClockDays = 1;
    }
    while (ms_nGameClockMonths > 12)
        ms_nGameClockMonths = 1;
}

uint32 CClock::GetGameClockMinutesUntil(uint8 nHours, uint8 nMinutes)
{
    uint32 nCurrentTimeInMinutes = ms_nGameClockHours * 60 + ms_nGameClockMinutes;
    uint32 nTargetTimeInMinutes = nHours * 60 + nMinutes;
    if (nTargetTimeInMinutes < nCurrentTimeInMinutes)
        nTargetTimeInMinutes += 24 * 60;
    return nTargetTimeInMinutes - nCurrentTimeInMinutes;
}

bool CClock::GetIsTimeInRange(uint8 nStartHour, uint8 nEndHour)
{
    if (nStartHour <= nEndHour)
    {
        if (ms_nGameClockHours >= nStartHour && ms_nGameClockHours < nEndHour)
            return true;
    }
    else
    {
        if (ms_nGameClockHours >= nStartHour || ms_nGameClockHours < nEndHour)
            return true;
    }
    return false;
}

// One game minute per ms_nMillisecondsPerGameMinute of real time: one per frame with the fast weather cheat, and none
// with the midnight or dusk cheats (the clock stays where they set it)
void CClock::Update()
{
    if ((int32)(CTimer::GetTimeInMilliseconds() - ms_nLastClockTick) > (int32)ms_nMillisecondsPerGameMinute ||
        CCheat::IsCheatActive(CCheat::FASTWEATHER_CHEAT))
    {
        if (!CCheat::IsCheatActive(CCheat::MIDNIGHT_CHEAT) && !CCheat::IsCheatActive(CCheat::DUSK_CHEAT))
        {
            ms_nGameClockMinutes++;
            ms_nLastClockTick += ms_nMillisecondsPerGameMinute;
            if (CCheat::IsCheatActive(CCheat::FASTWEATHER_CHEAT))
                ms_nLastClockTick = CTimer::GetTimeInMilliseconds();
            if (ms_nGameClockMinutes >= 60)
            {
                ms_nGameClockMinutes = 0;
                ms_nGameClockHours++;
                if (ms_nGameClockHours >= 24)
                {
                    ms_nGameClockHours = 0;
                    ms_nGameClockDays++;
                    if (CurrentDay == 7)
                        CurrentDay = 1;
                    else
                        CurrentDay++;
                    CStats::IncrementStat(DAYS_PASSED, 1.0f);
                    // original bug: >= rolls the month over on its last day, so that day is never reached here
                    // (OffsetClockByADay uses >)
                    if (ms_nGameClockDays >= daysInMonth[ms_nGameClockMonths - 1])
                    {
                        ms_nGameClockDays = 1;
                        ms_nGameClockMonths++;
                        if (ms_nGameClockMonths > 12)
                            ms_nGameClockMonths = 1;
                    }
                }
            }
        }
    }
    ms_nGameClockSeconds = (CTimer::GetTimeInMilliseconds() - ms_nLastClockTick) * 60 / ms_nMillisecondsPerGameMinute;
}

void CClock::StoreClock()
{
    ms_Stored_nGameClockMonths = ms_nGameClockMonths;
    ms_Stored_nGameClockDays = ms_nGameClockDays;
    ms_Stored_nGameClockHours = ms_nGameClockHours;
    ms_Stored_nGameClockMinutes = ms_nGameClockMinutes;
    ms_Stored_nGameClockSeconds = ms_nGameClockSeconds;
    bClockHasBeenStored = true;
}

void CClock::RestoreClock()
{
    ms_nGameClockMonths = ms_Stored_nGameClockMonths;
    ms_nGameClockDays = ms_Stored_nGameClockDays;
    ms_nGameClockHours = ms_Stored_nGameClockHours;
    ms_nGameClockMinutes = ms_Stored_nGameClockMinutes;
    ms_nGameClockSeconds = ms_Stored_nGameClockSeconds;
}

void CClock::OffsetClockByADay(Bool bForward)
{
    if (bForward)
    {
        ms_nGameClockDays++;
        if (ms_nGameClockDays > daysInMonth[ms_nGameClockMonths - 1])
        {
            ms_nGameClockDays = 1;
            ms_nGameClockMonths++;
            if (ms_nGameClockMonths > 12)
                ms_nGameClockMonths = 1;
        }
        CurrentDay++;
        if (CurrentDay > 7)
            CurrentDay = 1;
    }
    else
    {
        ms_nGameClockDays--;
        if (ms_nGameClockDays == 0)
        {
            ms_nGameClockMonths--;
            if (ms_nGameClockMonths == 0)
                ms_nGameClockMonths = 12;
            ms_nGameClockDays = daysInMonth[ms_nGameClockMonths - 1];
        }
        CurrentDay--;
        if (CurrentDay == 0)
            CurrentDay = 7;
    }
}
