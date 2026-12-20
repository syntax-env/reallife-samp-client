#pragma once

#include "dma.h"

enum eProfile
{
    PROFILE_TOTAL_FRAME_TIME,
    PROFILE_PHYSICS_TIME,
    PROFILE_COLLISION_TIME,
    PROFILE_PED_AI_TIME,
    PROFILE_TOTAL_PROCESS_TIME,
    PROFILE_TOTAL_RENDER_TIME,
    PROFILE_TOTAL,
    PROFILE_LAST_PROFILE,
};

class CProfile
{
    static float ms_afStartTime[7];
    static float ms_afEndTime[7];
    static float ms_afCumulativeTime[7];
    static uint32 ms_aBarColours[7];
    static char *ms_pProfileString[7];
    static float ms_afMaxEndTime[7];
    static float ms_afMaxCumulativeTime[7];
public:
    static void Initialise();
    static void StartProfile(eProfile);
    static void EndProfile(eProfile);
    static void ResetProfile(eProfile);
    static void ResumeProfile(eProfile);
    static void SuspendProfile(eProfile ProfileType);
    static void ShowResults();
};
