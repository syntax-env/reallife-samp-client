#include "MobileSettings.h"
#include "../Control/gamelogic.h"
#include "MobileMenu.h"
#include "../Core/fileMgr.h"
#include "../../OSWrapper/OS_BASE/OS/OSSystem.h"
#include "../../RWMBR/SDK/rq/RenderQueue.h"

// defined in OS_AND (the screen functions)
unsigned int OS_ScreenGetWidth();

struct SettingSetup
{
    int32 defValue;
    int32 min;
    int32 max;
    MobileSettingType type;
    const char *name;
    const char **values;
    bool forceDefault;
};

const char *defaultName = "FM_MC10";
const char *defaultValues[5] = {"FM_MC10", "FM_MC10", "FM_MC10", "FM_MC10", "FM_MC10"};

static const char *trafficModes[4] = {"FEG_CLA", "FEG_LIG", "FEG_HEA", ""};
static const char *steerTypes[4] = {"FET_ALG", "FET_DIG", "FET_FLI", ""};
static const char *visualSettings[5] = {"MOB_VS0", "MOB_VS1", "MOB_VS2", "MOB_VS3", ""};
static const char *shadowSettings[4] = {"FEM_OFF", "FEG_CLA", "MOB_SHA", ""};
static const char *offOn[3] = {"FEM_OFF", "FEM_ON", ""};
static const char *targeting[3] = {"MOB_LOCK", "MOB_FREE", ""};
static const char *carReflections[5] = {"FEM_OFF", "CRF_LV1", "CRF_LV2", "CRF_LV3", ""};
static const char *accelerometer[4] = {"FEM_OFF", "FEG_LIG", "FEG_HEA", ""};
static const char *touchlayout[3] = {"MOB_CLA", "MOB_ADA", ""};
static const char *cameraheight[3] = {"MOB_LOW", "MOB_HIG", ""};
static const char *XBOXControlSchemes[3] = {"MOB_STD", "MOB_ORG", ""};
static const char *radioStations[13] = {"FEA_R0", "FEA_R1", "FEA_R2", "FEA_R3",  "FEA_R4",  "FEA_R5", "FEA_R6",
                                        "FEA_R7", "FEA_R8", "FEA_R9", "FEA_R10", "FEA_NON", ""};
static const char *languages[9] = {"FEL_ENG", "FEL_FRE", "FEL_GER", "FEL_ITA", "FEL_SPA",
                                   "FEL_RUS", "FEL_JPN", "FEL_KOR", ""};

// Each setting's {default, min, max, type, name's GXT key, its values' GXT keys, forceDefault}, in MobileSetting
// order; Initialize then fits the graphics defaults to the device
SettingSetup setupValues[MS_MAX] = {
    {1, 0, 3, MST_Toggle, "MOB_VS", visualSettings, false},
    {65, 0, 100, MST_Range, "MOB_RES", NULL, false},
    {70, 0, 100, MST_Range, "MOB_DD", NULL, false},
    {0, 0, 2, MST_Toggle, "FEC_STE", steerTypes, false},
    {2, 0, 2, MST_Toggle, "MOB_TRA", trafficModes, false},
    {1, 0, 2, MST_Toggle, "MOB_SH", shadowSettings, false},
    {0, 0, 1, MST_Toggle, "MOB_TAR", targeting, false},
    {1, 0, 3, MST_Toggle, "CAR_REF", carReflections, false},
    {0, 0, 2, MST_Toggle, "MOB_ACC", accelerometer, false},
    {0, 0, 1, MST_Toggle, "FEC_TOU", touchlayout, false},
    {1, 0, 1, MST_Toggle, "MOB_CAM", cameraheight, false},
    {80, 0, 100, MST_Range, "FEA_SFX", NULL, false},
    {80, 0, 100, MST_Range, "FEA_MUS", NULL, false},
    {1, 0, 1, MST_Toggle, "FEA_ART", offOn, false},
    {1, 1, 12, MST_Toggle, "FEA_RSS", radioStations, false},
    {0, 0, 1, MST_Toggle, "FEC_ILU", offOn, false},
    {60, 0, 100, MST_Range, "FED_BRI", NULL, false},
    {0, 0, 7, MST_Toggle, "FEH_LAN", languages, false},
    {0, 0, 1, MST_Toggle, "MOB_BIK", offOn, false},
    {1, 0, 1, MST_Toggle, "MOB_HUD", offOn, false},
    {100, 0, 100, MST_Range, "MOB_SIM", NULL, false},
    {0, 0, 1, MST_Toggle, "MOB_CIN", offOn, false},
    {0, 0, 1, MST_Toggle, "MOB_DEB", offOn, false},
    {27, 20, 45, MST_Range, "MOB_ANA", NULL, false},
    {1, 0, 1, MST_Toggle, "MOB_SUB", offOn, false},
    {50, 0, 100, MST_Range, "MOB_JYX", NULL, false},
    {50, 0, 100, MST_Range, "MOB_JYY", NULL, false},
    {35, 1, 100, MST_Range, "MOB_TW1", NULL, false},
    {70, 1, 100, MST_Range, "MOB_TW2", NULL, false},
    {1, 0, 1, MST_Toggle, "MOB_VIB", offOn, false},
    {0, 0, 1, MST_Toggle, "FEM_FRM", offOn, false},
    {40, 1, 100, MST_Range, "MOB_MSX", NULL, false},
    {40, 1, 100, MST_Range, "MOB_MSY", NULL, false},
    {0, 0, 1, MST_Toggle, "FEA_HRF", offOn, false},
    {0, 0, 1, MST_Toggle, "FEA_CSC", XBOXControlSchemes, false},
    {1, 0, 1, MST_Toggle, "MOB_ATC", offOn, false},
    {0, 0, 1, MST_Toggle, "FEA_RPK", offOn, false},
};

MobileSettings::Setting MobileSettings::settings[MS_MAX];
bool MobileSettings::loaded;

void MobileSettings::Initialize()
{
    for (int32 i = 0; i < MS_MAX; i++)
    {
        settings[i].value = setupValues[i].defValue;
        settings[i].min = setupValues[i].min;
        settings[i].max = setupValues[i].max;
        settings[i].type = setupValues[i].type;
        settings[i].name = setupValues[i].name ? setupValues[i].name : defaultName;
        settings[i].values = setupValues[i].values ? setupValues[i].values : defaultValues;
        settings[i].visible = true;
    }

    int desiredResolution = 0;

    switch (OS_SystemChip())
    {
    case OSDC_A3:
    case OSDC_A4:
        settings[MS_Visuals].value = 0;
        settings[MS_Resolution].value = 0;
        settings[MS_DrawDistance].value = 20;
        settings[MS_Shadows].value = 0;
        settings[MS_CarReflections].value = 0;
        break;
    case OSDC_A5:
        if (OS_SystemForm() == OSDF_Phone)
        {
            settings[MS_Visuals].value = 1;
            settings[MS_Resolution].value = 75;
            settings[MS_DrawDistance].value = 65;
            settings[MS_Shadows].value = 1;
            settings[MS_CarReflections].value = 1;
        }
        else
        {
            settings[MS_Visuals].value = 1;
            settings[MS_Resolution].value = 75;
            settings[MS_DrawDistance].value = 80;
            settings[MS_Shadows].value = 1;
            settings[MS_CarReflections].value = 1;
        }
        break;
    case OSDC_A5X:
        settings[MS_Visuals].value = 2;
        settings[MS_Resolution].value = 60;
        settings[MS_DrawDistance].value = 100;
        settings[MS_Shadows].value = 1;
        settings[MS_CarReflections].value = 1;
        break;
    case OSDC_A6:
        if (OS_SystemDevice() == OSDD_iPod5)
        {
            settings[MS_Visuals].value = 1;
            settings[MS_Resolution].value = 75;
            settings[MS_DrawDistance].value = 65;
            settings[MS_Shadows].value = 1;
            settings[MS_CarReflections].value = 1;
        }
        else
        {
            settings[MS_Visuals].value = 2;
            settings[MS_Resolution].value = 100;
            settings[MS_DrawDistance].value = 100;
            settings[MS_Shadows].value = 2;
            settings[MS_CarReflections].value = 2;
        }
        break;
    case OSDC_A6X:
        settings[MS_Visuals].value = 3;
        settings[MS_Resolution].value = 80;
        settings[MS_DrawDistance].value = 100;
        settings[MS_Shadows].value = 2;
        settings[MS_CarReflections].value = 2;
        break;
    case OSDC_A7:
    case OSDC_A8:
    case OSDC_A8X:
    case OSDC_A9:
    case OSDC_A9X:
    case OSDC_A10:
    case OSDC_UnknownApple:
        settings[MS_Visuals].value = 3;
        settings[MS_Resolution].value = OS_SystemForm() == OSDF_Phone ? 100 : 80;
        settings[MS_DrawDistance].value = 100;
        settings[MS_Shadows].value = 2;
        settings[MS_CarReflections].value = 3;
        break;
    case OSDC_Tegra2:
        settings[MS_Visuals].value = 2;
        settings[MS_Resolution].value = 70;
        settings[MS_DrawDistance].value = 55;
        settings[MS_Shadows].value = 1;
        desiredResolution = 800;
        break;
    case OSDC_UnknownAndroid:
        settings[MS_Visuals].value = 2;
        settings[MS_Resolution].value = 70;
        settings[MS_DrawDistance].value = 55;
        settings[MS_Shadows].value = 1;
        desiredResolution = 960;
        break;
    case OSDC_Tegra3:
        settings[MS_Visuals].value = 2;
        settings[MS_Resolution].value = 80;
        settings[MS_DrawDistance].value = 80;
        settings[MS_Shadows].value = 1;
        settings[MS_CarReflections].value = 2;
        desiredResolution = 1120;
        break;
    case OSDC_Tegra4:
    case OSDC_TegraK1:
    case OSDC_TegraX1:
        settings[MS_Visuals].value = 2;
        settings[MS_Resolution].value = 100;
        settings[MS_DrawDistance].value = 60;
        settings[MS_Shadows].value = 2;
        settings[MS_CarReflections].value = 3;
        desiredResolution = 1280;
        break;
    case OSDC_AmazonFire:
        settings[MS_Visuals].value = 1;
        settings[MS_Resolution].value = 50;
        settings[MS_DrawDistance].value = 55;
        settings[MS_Shadows].value = 1;
        settings[MS_CarReflections].value = 1;
        break;
    }

    if (desiredResolution)
    {
        // The DWARF gives desiredResolution as a width (800, 960, 1120, 1280); the code only has
        // (width - 640) * 100, so how it was spelled here is a guess
        int resPercent = (desiredResolution - 640) * 100 / (GetMaxResWidth() - 640);
        if (resPercent > 100)
            resPercent = 100;
        else if (resPercent < 0)
            resPercent = 0;
        settings[MS_Resolution].value = resPercent;
    }

#ifdef GTASA_WINDOWS
    // Native PC SA-MP scale & graphics: 100% native resolution, full draw distance, free-aim
    settings[MS_Visuals].value = 3;
    settings[MS_Resolution].value = 100;
    settings[MS_DrawDistance].value = 100;
    settings[MS_Shadows].value = 2;
    settings[MS_CarReflections].value = 3;
    settings[MS_Targeting].value = TM_FREE_AIM;
#elif defined(SAMP_BUILD)
    // Disable singleplayer auto-aim lock-on on mobile SA-MP (always free-aim)
    settings[MS_Targeting].value = TM_FREE_AIM;
#endif

    for (int32 i = 0; i < MS_MAX; i++)
        settings[i].defaultValue = settings[i].value;
}

void MobileSettings::SaveToFile(u_native fid)
{
    int32 numSettings = MS_MAX;
    Menu_WriteSetting(fid, &numSettings, 1);

    for (int32 i = 0; i < MS_MAX; i++)
        Menu_WriteSetting(fid, &settings[i].value, 1);
}

void MobileSettings::SetRendererDefaults()
{
    if (RQHasCap(RQC_SlowGPU))
    {
        settings[MS_Visuals].defaultValue = 1;
        settings[MS_Shadows].defaultValue = 0;
        settings[MS_CarReflections].defaultValue = 1;

        if (RQHasCap(RQC_PVR))
            settings[MS_FrameLimiter].defaultValue = 1;
    }
    else if (OS_SystemChip() != OSDC_AmazonFire && (RQHasCap(RQC_ATC) || RQHasCap(RQC_PVR)))
    {
        settings[MS_Shadows].defaultValue = 0;
        settings[MS_Visuals].defaultValue = 1;
    }

    if (!loaded)
    {
        for (int32 i = 0; i < MS_MAX; i++)
            settings[i].value = settings[i].defaultValue;
    }
}

void MobileSettings::LoadFromFile(u_native fid)
{
    loaded = true;

    int32 numSettings = 0;
    Menu_ReadSetting(fid, &numSettings, 1);

    // original bug: trusts the file's count; one above MS_MAX writes past settings
    for (int32 i = 0; i < numSettings; i++)
    {
        int32 curValue = 0;
        Menu_ReadSetting(fid, &curValue, 1);
        settings[i].value = setupValues[i].forceDefault ? settings[i].defaultValue : curValue;
    }
#ifdef GTASA_WINDOWS
    settings[MS_Resolution].value = 100;
    settings[MS_DrawDistance].value = 100;
    settings[MS_Targeting].value = TM_FREE_AIM;
#elif defined(SAMP_BUILD)
    settings[MS_Targeting].value = TM_FREE_AIM;
#endif
}

int MobileSettings::GetMaxResWidth()
{
    return OS_ScreenGetWidth();
}

bool MobileSettings::IsFreeAimMode()
{
#ifdef SAMP_BUILD
    return true;
#else
    return Get(MS_Targeting) == TM_FREE_AIM && !CGameLogic::IsCoopGameGoingOn();
#endif
}

bool MobileSettings::IsLockOnMode()
{
#ifdef SAMP_BUILD
    return false;
#else
    return Get(MS_Targeting) == TM_LOCK_ON || CGameLogic::IsCoopGameGoingOn();
#endif
}
