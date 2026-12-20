#include "Profile.h"
#include "Debug.h"

float CProfile::ms_afStartTime[7];
float CProfile::ms_afEndTime[7];
float CProfile::ms_afCumulativeTime[7];
uint32 CProfile::ms_aBarColours[7];
char *CProfile::ms_pProfileString[7];
float CProfile::ms_afMaxEndTime[7];
float CProfile::ms_afMaxCumulativeTime[7];

void CProfile::Initialise()
{
    CDebug::DebugLog("Initialising CProfile...\n");

    ms_pProfileString[PROFILE_TOTAL_FRAME_TIME] = "Frame rate";
    ms_pProfileString[PROFILE_PHYSICS_TIME] = "Physics";
    ms_pProfileString[PROFILE_COLLISION_TIME] = "Collision";
    ms_pProfileString[PROFILE_PED_AI_TIME] = "Ped AI";
    ms_pProfileString[PROFILE_TOTAL_PROCESS_TIME] = "Processing time";
    ms_pProfileString[PROFILE_TOTAL_RENDER_TIME] = "Rendering time";
    ms_pProfileString[PROFILE_TOTAL] = "Total";

    ms_aBarColours[PROFILE_PHYSICS_TIME] = 0xffff7f00;
    ms_aBarColours[PROFILE_COLLISION_TIME] = 0xffffff00;
    ms_aBarColours[PROFILE_PED_AI_TIME] = 0xff0000ff;
    ms_aBarColours[PROFILE_TOTAL_PROCESS_TIME] = 0xff00ff00;
    ms_aBarColours[PROFILE_TOTAL_RENDER_TIME] = 0xffff0000;
    ms_aBarColours[PROFILE_TOTAL] = 0xffffffff;

    for (int32 i = 0; i < PROFILE_LAST_PROFILE; i++)
    {
        ms_afMaxEndTime[i] = 0.0f;
        ms_afMaxCumulativeTime[i] = 0.0f;
    }

    CDebug::DebugLog("CProfile ready\n");
}

void CProfile::SuspendProfile(eProfile ProfileType)
{
    ms_afEndTime[ProfileType] = 0.0f - ms_afStartTime[ProfileType];
    ms_afCumulativeTime[ProfileType] += ms_afEndTime[ProfileType];
}

void CProfile::ShowResults()
{
    for (int32 i = 0; i < PROFILE_LAST_PROFILE; i++)
    {
        ms_afMaxEndTime[i] = ms_afEndTime[i] > ms_afMaxEndTime[i] ? ms_afEndTime[i] : ms_afMaxEndTime[i];
        ms_afMaxCumulativeTime[i] =
            ms_afCumulativeTime[i] > ms_afMaxCumulativeTime[i] ? ms_afCumulativeTime[i] : ms_afMaxCumulativeTime[i];
    }

    // the original goes on to its line 214 with code this build compiles out; these two are all the DWARF keeps of it
    float fTime;
    int32 nYPos = 0;
}
