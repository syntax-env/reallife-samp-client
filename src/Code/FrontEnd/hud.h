#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Renderer/sprite2d.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"

struct sFilename
{
    char *pBitmapFileName;  // 0x0
    char *pMaskFileName;  // 0x4
};

typedef struct sFilename sFilename;

typedef enum
{
    DS_WANTED,
    DS_ENERGY_LOST,
    DS_DISPLAY_SCORE,
    DS_WEAPON,
} DRAW_FADE_STATE;

// CHud::Sprites' indices, from the DWARF: an anonymous enum in the original's hud.h (line 53)
enum
{
    HUD_FIST,
    HUD_STANDARD_CROSSHAIR,
    HUD_ROCKET_CROSSHAIR,
    HUD_RADAR_DISC,
    HUD_AVIATION_RADAR,
    HUD_SKIP_TRIP,
    HUD_END,
};

// CHud::m_ItemToFlash's items: names ours, not the original's (unconfirmed; the DWARF has none)
#define HUD_FLASH_ARMOUR 3
#define HUD_FLASH_HEALTH 4
#define HUD_FLASH_RADAR 8
#define HUD_FLASH_BREATH 10

// the lengths (in characters) of CHud::m_Message and each m_BigMessage row
// names ours, not the original's (unconfirmed)
#define HUD_MESSAGE_LENGTH 400
#define HUD_BIG_MESSAGE_LENGTH 128

class CHud
{
public:
    // m_ZoneState's values (the DWARF's anonymous enum in the class, hud.h:136), also m_VehicleState's and the
    // fading HUD items' (DrawFadeState)
    enum
    {
        ZONE_OFF,
        ZONE_ON,
        ZONE_FADEIN,
        ZONE_FADEOUT,
        ZONE_FADEOUT_NEW_WAITING,  // fading the name out to show the next one
        ZONE_FORCE_ON,  // shown without fading
    };

    static GxtChar *m_pZoneName;
    static GxtChar *m_pLastZoneName;
    static GxtChar *m_ZoneToPrint;
    static GxtChar m_Message[HUD_MESSAGE_LENGTH];
    static GxtChar m_BigMessage[8][HUD_BIG_MESSAGE_LENGTH];
    static Int32 m_ZoneNameTimer;
    static Int32 m_ZoneFadeTimer;
    static Int32 m_ZoneState;
    static bool8 bDrawingVitalStats;
    static bool m_Wants_To_Draw_Hud;
    static bool m_Wants_To_Draw_3dMarkers;
    static Int16 m_ItemToFlash;  // the HUD item a script makes flash (HUD_FLASH_*), -1 for none
    static GxtChar *m_pVehicleName;
    static GxtChar *m_pLastVehicleName;
    static Int32 m_VehicleNameTimer;
    static Int32 m_VehicleFadeTimer;
    static Int32 m_VehicleState;
    static GxtChar *m_pVehicleNameToPrint;
    static Int32 m_LastTimeEnergyLost;
    static Int32 m_EnergyLostTimer;
    static Int32 m_EnergyLostFadeTimer;
    static Int32 m_EnergyLostState;
    static Int32 m_LastDisplayScore;
    static Int32 m_DisplayScoreTimer;
    static Int32 m_DisplayScoreFadeTimer;
    static Int32 m_DisplayScoreState;
    static Int32 m_LastWanted;
    static Int32 m_WantedTimer;
    static Int32 m_WantedFadeTimer;
    static Int32 m_WantedState;
    static Int32 m_LastWeapon;
    static Int32 m_WeaponTimer;
    static Int32 m_WeaponFadeTimer;
    static Int32 m_WeaponState;
    static Int32 m_ClockState;
    static UInt32 m_LastBreathTime;
    static CSprite2d Sprites[HUD_END];
    static bool8 bScriptDontDisplayRadar;
    static bool8 bScriptForceDisplayWithCounters;
    static bool8 bScriptDontDisplayVehicleName;
    static bool8 bScriptDontDisplayAreaName;
    CHud();
    ~CHud();
    static void Initialise();
    static void Shutdown();
    static void ReInitialise();
    static void GetRidOfAllHudMessages(bool8 bIgnoreMissionTitle);
    static void Draw();
    static void DrawAfterFade();
    static void ResetWastedText();
    static float DrawFadeState(DRAW_FADE_STATE flag, RwBool change);
    static void SetZoneName(GxtChar *pZoneName, bool8 forced);
    static void SetHelpMessage(const char *helpLabel, GxtChar *pHelpMsg, bool bQuick, bool bDisplayForever,
                               bool bAddToBrief, unsigned int nConditionFlag);
    static void SetHelpMessageStatUpdate(bool8 bIncrement, UInt16 nStatID, float fValue, float fMaxValue);
    static void SetVehicleName(GxtChar *pVehName);
    static void SetMessage(GxtChar *pMessage);
    static void SetBigMessage(GxtChar *pMessage, UInt16 Row);
    static float GetYPosBasedOnHealth(uint8 player, float initial_pos, int8 adjuster);
private:
    static void DrawCrossHairs();
    static void DrawAreaName();
    static void DrawVehicleName();
    static void DrawMissionTimers();
    static void DrawVitalStats();
    static void DrawRadar();
    static void DrawHelpText();
    static void DrawScriptText(Bool8 bBeforeFade);
    static void DrawSubtitles();
    static void DrawSuccessFailedMessage();
    static void DrawBustedWastedMessage();
    static void DrawOddJobMessage(Bool8 bBeforeFade);
    static void DrawMissionTitle();
};
