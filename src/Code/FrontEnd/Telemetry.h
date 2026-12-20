// Partial: declarations are added as decompiled units need them.
#pragma once

#include <sys/time.h>

// inline: CloudSaves.cpp's copies are at Telemetry.h:12-13 (the body is from them)
inline long long int getUnixTime()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000;
}

enum enumTele
{
    TeleMenu,
    TeleSetting,
    TeleStatFloat,
    TeleStat,
    Tele_Max,
};

enum MenuStat
{
    eUnknown,
    eMenuResume,
    eOptions,
    eStats,
    eBrief,
    eStartGame,
    eNewGame,
    eLoadGame,
    eDeleteGame,
    eRedefineControls,
    eGame,
    eDisplaySetup,
    eAudioSetup,
    eLanguage,
    eStatPlayer,
    eStatMoney,
    eStatWeapons,
    eStatCrimes,
    eStatGangs,
    eStatAchievments,
    eStatMission,
    eStatMisc,
    eSocialClub,
    eAudioRestoreDefaults,
    eDisplayRestoreDefaults,
    eGameRestoreDefaults,
    eRedefineControlsRestoreDefaults,
    eMenuStatMax,
};

class Telemetry
{
    static int TelemetryData[4];
public:
    static void AddTelemetry(enumTele, int);
    static void ClearTelemetry();
    static void SendTelemetry();
};

// defined in Telemetry.cpp; this header declaring them is unconfirmed
void InitProfileData();
void DoProfileStats();
void updateUsage(bool background);
void EnterGameFromSC();
void UpdateTelemetry();
void AddMenuStat(MenuStat stat, int count);
void ClearMenuStats();
void SaveTelemetry();
void LoadTelemetry();
