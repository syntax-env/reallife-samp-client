// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

typedef struct
{
    short BankSlotIDs[300];
    short SoundIDs[300];
} tVirtualChannelSettings;

typedef struct
{
    int Time;
    int Type;
} tBeatInfoBeat;

typedef struct
{
    tBeatInfoBeat BeatWindow[20];
    int bBeatInfoPresent;
    int BeatTypeThisFrame;
    int BeatNumber;
} tBeatInfo;
