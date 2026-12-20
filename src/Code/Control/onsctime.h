// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"

// COnscreenCounterEntry's CounterDisplayMethod
enum
{
    COUNTER_DISPLAY_NUMBER,
    COUNTER_DISPLAY_BAR,
    COUNTER_DISPLAY_NUMBER_NUMBER,
};

class COnscreenCounterEntry
{
public:
    UInt32 CounterIndex;
    UInt32 CounterIndex2;
    Char CounterTextKey[10];
    UInt16 CounterDisplayMethod;
    char CounterString[42];
    Bool8 Counter;
    Bool8 bFlashWhenFirstDisplayed;
private:
    uint8 iColour_id;

public:
    void ProcessForDisplayCounter(UInt16 CounterDisplayMethod);
    void SetColourID(uint8 iCol_id);
    uint8 GetColourID() { return iColour_id; }
};

class COnscreenTimerEntry
{
public:
    UInt32 ClockIndex;
    Char ClockTextKey[10];
    char ClockString[42];
    bool Clock;
    bool bCountDown;
    UInt32 SecsToStartBeeping;
    void ProcessForDisplayClock();
    void Process();
};

class COnscreenTimer
{
public:
    COnscreenTimerEntry TimerEntry[1];
    COnscreenCounterEntry CounterEntry[4];
    Bool8 ClockOrCountersToDisplay;
    Bool8 FreezeTimers;
    void Init();
    void ProcessForDisplay();
    void Process();
    void AddClock(UInt32 NewClockIndex, Char *pTextKey, bool bCountdown);
    void AddCounter(UInt32 NewCounterIndex, UInt16 DisplayMethod, Char *pTextKey, UInt16 CounterSlot);
    void AddCounterCounter(UInt32 NewCounterIndex1, UInt32 NewCounterIndex2, Char *pTextKey, UInt16 CounterSlot);
    void ClearClock(UInt32 ClockIndex);
    void ClearCounter(UInt32 CounterIndex);
    void SetCounterFlashWhenFirstDisplayed(UInt32 CounterIndex, Bool8 bFlash);
    void SetClockBeepCountdownSecs(UInt32 TimerIndex, UInt32 Secs);
    void SetCounterColourID(UInt32 CounterIndex, uint8 ColourID);
    void Save();
    void Load();
};
