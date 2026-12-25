#include "TouchInterface.h"
#ifdef SAMP_BUILD
#include "../Core/Camera.h"
#endif
#include "Widget.h"
#include "WidgetButton.h"
#include "WidgetButtonAnimated.h"
#include "WidgetButtonAnimatedArcade.h"
#include "WidgetButtonAttack.h"
#include "WidgetButtonAutoHydraulics.h"
#include "WidgetButtonBasketballShoot.h"
#include "WidgetButtonDrop.h"
#include "WidgetButtonEnterCar.h"
#include "WidgetButtonHydraulics.h"
#include "WidgetButtonMissionCancel.h"
#include "WidgetButtonMissionStart.h"
#include "WidgetButtonRocket.h"
#include "WidgetButtonSchool.h"
#include "WidgetButtonSkipCutscene.h"
#include "WidgetButtonSwapWeapons.h"
#include "WidgetButtonTargeting.h"
#include "WidgetButtonVCShoot.h"
#include "WidgetButtonVehicleShoot.h"
#include "WidgetButtonZoom.h"
#include "WidgetHelpText.h"
#include "WidgetHorseResults.h"
#include "WidgetInfoFrame.h"
#include "WidgetMap.h"
#include "WidgetMissionTimers.h"
#include "WidgetPlayerInfo.h"
#include "WidgetPool.h"
#include "WidgetRaceResults.h"
#include "WidgetRacing.h"
#include "WidgetRadar.h"
#include "WidgetRegion.h"
#include "WidgetRegionArcadeStick.h"
#include "WidgetRegionBasketBallJump.h"
#include "WidgetRegionColorPicker.h"
#include "WidgetRegionGang.h"
#include "WidgetRegionLook.h"
#include "WidgetRegionMove.h"
#include "WidgetRegionPoolBallInHand.h"
#include "WidgetRegionPoolEnglish.h"
#include "WidgetRegionResponse.h"
#include "WidgetRegionSteeringSelection.h"
#include "WidgetRegionSwipeRadio.h"
#include "WidgetRegionTouchLayoutSelection.h"
#include "WidgetReplay.h"
#include "WidgetRouletteSpin.h"
#include "WidgetSaveNotification.h"
#include "WidgetVitalStats.h"
#include "WidgetWager.h"
#include "WidgetButton.h"
#include "WidgetButtonSprint.h"
#include "WidgetButtonSwim.h"
#include "WidgetRegionDriveHybrid.h"
#include "WidgetRegionFlick.h"
#include "WidgetRegionSprint.h"
#include "WidgetRegionSteer.h"
#include "WidgetListShop.h"
#include "WidgetListText.h"
#include "WidgetTapMeter.h"
#include "WidgetThumbCircle.h"
#include "HID.h"
#include "HoldEffect.h"
#include "MobileMenu.h"
#include "MobileSettings.h"
#include "TapEffect.h"
#include "../Core/FileLoader.h"
#include "../Core/fileMgr.h"
#include "../Core/Pad.h"
#include "../Renderer/font.h"
#include "../Core/player.h"
#include "../Peds/PlayerPed.h"
#include "../skeleton/skeleton.h"
#include "../Maths/Maths.h"
#include "../Weapons/Weapon.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../../OSWrapper/OS_BASE/OS/OSPointer.h"
#include "../../OSWrapper/OS_BASE/OS/OSSystem.h"
#include <stdio.h>
#include <string.h>

// the offset LoadFromFile moves edge widgets and the radar by; 0 in this build (x + 0.0f is kept, x - 0.0f folds
// away). Its name and that it's a constant at all are unconfirmed
#define WIDGET_EDGE_OFFSET 0.0f

// in the DWARF's order (which is also the .data and .bss order)
CWidget *CTouchInterface::m_pWidgets[NUM_WIDGETS];
WidgetPosition CTouchInterface::m_WidgetPosition[NUM_WIDGET_POSITIONS];
bool CTouchInterface::m_bPinchZoom;
int CTouchInterface::m_nMaxTouches = MAX_TOUCHES;
bool CTouchInterface::m_bTouchDown[MAX_TOUCHES];
CVector2D CTouchInterface::m_vecCachedPos[MAX_TOUCHES] = {CVector2D(0.0f, 0.0f)};
CVector2D CTouchInterface::m_vecCachedDelta[MAX_TOUCHES] = {CVector2D(0.0f, 0.0f)};
char CTouchInterface::m_pszWidgetTextures[NUM_WIDGETS][128];
const char *CTouchInterface::m_pszWidgetPositionNames[NUM_WIDGET_POSITIONS] = {
    "WIDGET_POSITION_ENTER_CAR",
    "WIDGET_POSITION_CAR_SHOOT",
    "WIDGET_POSITION_ACCELERATE",
    "WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM",
    "WIDGET_POSITION_BRAKE",
    "WIDGET_POSITION_VEHICLE_STEER_LEFT",
    "WIDGET_POSITION_VEHICLE_STEER_RIGHT",
    "WIDGET_POSITION_HORN",
    "WIDGET_POSITION_HORN_ALT",
    "WIDGET_POSITION_PHONE",
    "WIDGET_POSITION_VEHICLE_SHOOT_LEFT",
    "WIDGET_POSITION_VEHICLE_SHOOT_RIGHT",
    "WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT",
    "WIDGET_POSITION_CAM_TOGGLE",
    "WIDGET_POSITION_TARGETING_AND_ATTACK",
    "WIDGET_POSITION_VC_SHOOT",
    "WIDGET_POSITION_VC_SHOOT_ALT",
    "WIDGET_POSITION_SWAP_WEAPONS",
    "WIDGET_POSITION_PLACE_BET",
    "WIDGET_POSITION_REMOVE_BET",
    "WIDGET_POSITION_NEGATIVE",
    "WIDGET_POSITION_POSITIVE",
    "WIDGET_POSITION_POOL_ENGLISH",
    "WIDGET_POSITION_ARCADE_BUTTON",
    "WIDGET_POSITION_ARCADE_POWER_OFF",
    "WIDGET_POSITION_ARCADE_RESET",
    "WIDGET_POSITION_ARCADE_JOYSTICK",
    "WIDGET_POSITION_SKIP_CUTSCENE",
    "WIDGET_POSITION_RACE_LEFT",
    "WIDGET_POSITION_RACE_RIGHT",
    "WIDGET_POSITION_STORE_ACCEPT",
    "WIDGET_POSITION_STORE_CANCEL",
    "WIDGET_POSITION_STORE_BUY",
    "WIDGET_POSITION_STEERING_SELECTION",
    "WIDGET_POSITION_TOUCH_LAYOUT_SELECTION",
    "WIDGET_POSITION_THUMB_CIRCLE",
    "WIDGET_POSITION_TAP_METER",
    "WIDGET_POSITION_TAP_METER_BUTTON",
    "WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL",
    "WIDGET_POSITION_MISSION_CANCEL_ALT",
    "WIDGET_POSITION_SCHOOL_EXIT",
    "WIDGET_POSITION_SCHOOL_LEFT",
    "WIDGET_POSITION_SCHOOL_RIGHT",
    "WIDGET_POSITION_SCHOOL_START",
    "WIDGET_POSITION_SCHOOL_CONTINUE",
    "WIDGET_POSITION_SCHOOL_TITLE_BACKGROUND",
    "WIDGET_POSITION_SCHOOL_AWARD",
    "WIDGET_POSITION_SCHOOL_RESULTS",
    "WIDGET_POSITION_SCHOOL_FRAME_ONE",
    "WIDGET_POSITION_SCHOOL_FRAME_TWO",
    "WIDGET_POSITION_SCHOOL_FRAME_THREE",
    "WIDGET_POSITION_SCHOOL_FRAME_FOUR",
    "WIDGET_POSITION_BASKETBALL_SHOOT",
    "WIDGET_POSITION_BASKETBALL_TRICK",
    "WIDGET_POSITION_GAMBLING_QUIT",
    "WIDGET_POSITION_GAMBLING_CONTINUE",
    "WIDGET_POSITION_BLACK_JACK_SPLIT",
    "WIDGET_POSITION_BLACK_JACK_DOUBLE",
    "WIDGET_POSITION_BLACK_JACK_HIT",
    "WIDGET_POSITION_BLACK_JACK_STAND",
    "WIDGET_POSITION_BLACK_JACK_REGION",
    "WIDGET_POSITION_BLACK_JACK_SLIDER",
    "WIDGET_POSITION_RHYTHM_UP",
    "WIDGET_POSITION_RHYTHM_DOWN",
    "WIDGET_POSITION_RHYTHM_LEFT",
    "WIDGET_POSITION_RHYTHM_RIGHT",
    "WIDGET_POSITION_RHYTHM_SELECT",
    "WIDGET_POSITION_RHYTHM_EXIT",
    "WIDGET_POSITION_PLAYER_SCORE",
    "WIDGET_POSITION_OPPOSITION_SCORE",
    "WIDGET_POSITION_GANG_REGION",
    "WIDGET_POSITION_COLOR_PICKER",
    "WIDGET_POSITION_COLOR_PICKER_PHONES",
    "WIDGET_POSITION_WOF_FIRST_BET",
    "WIDGET_POSITION_WOF_SECOND_BET",
    "WIDGET_POSITION_WOF_THIRD_BET",
    "WIDGET_POSITION_WOF_FOURTH_BET",
    "WIDGET_POSITION_WOF_FIFTH_BET",
    "WIDGET_POSITION_WOF_SIXTH_BET",
    "WIDGET_POSITION_VIDEO_POKER_ADD_COIN",
    "WIDGET_POSITION_VIDEO_POKER_REMOVE_COIN",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_FIRST_CARD",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_SECOND_CARD",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_THIRD_CARD",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_FOURTH_CARD",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_FIFTH_CARD",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_FIRST_CARD_REGION",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_SECOND_CARD_REGION",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_THIRD_CARD_REGION",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_FOURTH_CARD_REGION",
    "WIDGET_POSITION_VIDEO_POKER_HOLD_FIFTH_CARD_REGION",
    "WIDGET_POSITION_VIDEO_POKER_EXIT",
    "WIDGET_POSITION_VIDEO_POKER_DEAL",
    "WIDGET_POSITION_ITB_FIRST_HORSE",
    "WIDGET_POSITION_ITB_SECOND_HORSE",
    "WIDGET_POSITION_ITB_THIRD_HORSE",
    "WIDGET_POSITION_ITB_FOURTH_HORSE",
    "WIDGET_POSITION_ITB_FIFTH_HORSE",
    "WIDGET_POSITION_ITB_FIRST_BET",
    "WIDGET_POSITION_ITB_SECOND_BET",
    "WIDGET_POSITION_ITB_THIRD_BET",
    "WIDGET_POSITION_ITB_FOURTH_BET",
    "WIDGET_POSITION_ITB_FIFTH_BET",
    "WIDGET_POSITION_ITB_SIXTH_BET",
    "WIDGET_POSITION_ITB_SEVENTH_BET",
    "WIDGET_POSITION_ITB_EIGHTH_BET",
    "WIDGET_POSITION_ITB_PLACE_BET",
    "WIDGET_POSITION_ITB_EXIT",
    "WIDGET_POSITION_MAP",
    "WIDGET_POSITION_RESPONSE",
    "WIDGET_POSITION_HYDRAULICS",
    "WIDGET_POSITION_DRIVE",
    "WIDGET_POSITION_PLAYER_INFO",
    "WIDGET_POSITION_RADAR",
    "WIDGET_POSITION_HELP_TEXT",
    "WIDGET_POSITION_HELP_TEXT_ALT",
    "WIDGET_POSITION_HELP_TEXT_ALT_SHOPS",
    "WIDGET_POSITION_SWIPE_RADIO",
    "WIDGET_POSITION_PED_MOVE",
    "WIDGET_POSITION_SPRINT_AND_BASKETBALL_JUMP",
    "WIDGET_POSITION_SHOOT_LOOK",
    "WIDGET_POSITION_VEHICLE_STEER_ANALOG",
    "WIDGET_POSITION_VEHICLE_FLICK",
    "WIDGET_POSITION_LOOK",
    "WIDGET_POSITION_MISSION_TIMERS",
    "WIDGET_POSITION_RACING",
    "WIDGET_POSITION_RACE_RESULTS",
    "WIDGET_POSITION_HORSE_RESULTS",
    "WIDGET_POSITION_WAGER",
    "WIDGET_POSITION_POOL",
    "WIDGET_POSITION_POKER_PAYOUT",
    "WIDGET_POSITION_VITAL_STATS",
    "WIDGET_POSITION_MINIGAME_CANCEL",
    "WIDGET_POSITION_AIRPORT_LEFT",
    "WIDGET_POSITION_AIRPORT_RIGHT",
    "WIDGET_POSITION_TATTOO_PREVIEW",
    "WIDGET_POSITION_SAVE_NOTIFICATION",
    "WIDGET_POSITION_REPLAY",
};

void CTouchInterface::LoadDefaultConfigFile()
{
    const char *pszDefaultFiles[] = {
        "TouchDefaultTablet4x3.cfg",       "TouchDefaultTabletWidescreen.cfg", "TouchDefaultPhone3x2.cfg",
        "TouchDefaultPhoneWidescreen.cfg", "360Default1280x720.cfg",           "360Default960x720.cfg",
    };
    int nConfig;

    float fAspectRatio = SCREEN_WIDTH / SCREEN_HEIGHT;
#ifdef GTASA_WINDOWS
    // Use console/PC widescreen HUD layout (classic bottom-left radar + compact top-right HUD)
    nConfig = fAspectRatio >= 1.5f ? 4 : 5;
#else
    OSDeviceForm DeviceForm = OS_SystemForm();
    if (DeviceForm == OSDF_Phone)
        nConfig = fAspectRatio >= 1.5f ? 3 : 2;
    else
        nConfig = fAspectRatio >= 1.5f ? 1 : 0;
#endif

    LoadFromFile(pszDefaultFiles[nConfig], true);
}

void CTouchInterface::LoadTouchControls()
{
#ifdef SAMP_BUILD
    m_nMaxTouches = CMaths::Min(OS_PointerGetNumber(), (float)MAX_TOUCHES);
#else
    m_nMaxTouches = CMaths::Min(OS_PointerGetNumber(), 4.0f);
#endif

    LoadDefaultConfigFile();
#ifndef GTASA_WINDOWS
    LoadFromFile("Adjustable.cfg", false);
#endif

    strcpy(m_pszWidgetTextures[WIDGET_ENTER_CAR], "hud_car");
    strcpy(m_pszWidgetTextures[WIDGET_ATTACK], "punch");
    strcpy(m_pszWidgetTextures[WIDGET_ACCELERATE], "accelerate");
    strcpy(m_pszWidgetTextures[WIDGET_BRAKE], "brake");
    strcpy(m_pszWidgetTextures[WIDGET_HANDBRAKE], "handbrake");
    strcpy(m_pszWidgetTextures[WIDGET_VEHICLE_STEER_LEFT], "hud_left");
    strcpy(m_pszWidgetTextures[WIDGET_VEHICLE_STEER_RIGHT], "hud_right");
    strcpy(m_pszWidgetTextures[WIDGET_HORN], "horn");
    strcpy(m_pszWidgetTextures[WIDGET_PHONE], "hud_Cellphone");
    strcpy(m_pszWidgetTextures[WIDGET_GIFT], "Gift");
    strcpy(m_pszWidgetTextures[WIDGET_KISS], "kiss");
    strcpy(m_pszWidgetTextures[WIDGET_CAR_SHOOT], "shoot");
    strcpy(m_pszWidgetTextures[WIDGET_HYDRAULICS], "fadeinbox");
    strcpy(m_pszWidgetTextures[WIDGET_AUTO_HYDRAULICS], "menu_up");
    strcpy(m_pszWidgetTextures[WIDGET_DROP_CRANE], "crane_release");
    strcpy(m_pszWidgetTextures[WIDGET_DROP_ITEM], "drop_item");
    strcpy(m_pszWidgetTextures[WIDGET_VEHICLE_SHOOT_LEFT], "leftshoot");
    strcpy(m_pszWidgetTextures[WIDGET_VEHICLE_SHOOT_RIGHT], "shoot");
    strcpy(m_pszWidgetTextures[WIDGET_CAM_TOGGLE], "cam-toggle");
    strcpy(m_pszWidgetTextures[WIDGET_ENTER_TARGETING], "hud_lockon");
    strcpy(m_pszWidgetTextures[WIDGET_EXIT_TARGETING], "hud_lockon");
    strcpy(m_pszWidgetTextures[WIDGET_VC_SHOOT], "shoot");
    strcpy(m_pszWidgetTextures[WIDGET_VC_SHOOT_ALT], "shoot");
    strcpy(m_pszWidgetTextures[WIDGET_AIR_GUN], "shoot");
    strcpy(m_pszWidgetTextures[WIDGET_ROCKET], "hud_rockets");
    strcpy(m_pszWidgetTextures[WIDGET_VEHICLE_BOMB], "hud_detonator");
    strcpy(m_pszWidgetTextures[WIDGET_VEHICLE_TURRET_LEFT], "hud_tank_left");
    strcpy(m_pszWidgetTextures[WIDGET_VEHICLE_TURRET_RIGHT], "hud_tank_right");
    strcpy(m_pszWidgetTextures[WIDGET_PURCHASE], "hud_buy");
    strcpy(m_pszWidgetTextures[WIDGET_SWAP_WEAPONS], "hud_swapgun");
    strcpy(m_pszWidgetTextures[WIDGET_NITRO], "hud_nitro");
    strcpy(m_pszWidgetTextures[WIDGET_POSITIVE], "Yes");
    strcpy(m_pszWidgetTextures[WIDGET_NEGATIVE], "No");
    strcpy(m_pszWidgetTextures[WIDGET_BUTTON_SPRINT], "hud_circle");
    strcpy(m_pszWidgetTextures[WIDGET_BUTTON_CROUCH], "hud_crouch");
    strcpy(m_pszWidgetTextures[WIDGET_BUTTON_DIVE], "hud_dive");
    strcpy(m_pszWidgetTextures[WIDGET_BUTTON_SWIM], "hud_circle");
    strcpy(m_pszWidgetTextures[WIDGET_ARCADE_BUTTON], "ArcadeGreenReleased");
    strcpy(m_pszWidgetTextures[WIDGET_ARCADE_POWER_OFF], "ArcadeButton_ExitUp");
    strcpy(m_pszWidgetTextures[WIDGET_ARCADE_RESET], "ArcadeButton_ResetUp");
    strcpy(m_pszWidgetTextures[WIDGET_ARCADE_JOYSTICK], "ArcadeJoystick_Knob");
    strcpy(m_pszWidgetTextures[WIDGET_SKIP_CUTSCENE], "hud_right");
    strcpy(m_pszWidgetTextures[WIDGET_TRAIN_NEXT_STATION], "hud_right");
    strcpy(m_pszWidgetTextures[WIDGET_TAP_METER_BUTTON], "crane_up");
    strcpy(m_pszWidgetTextures[WIDGET_CRANE_UP], "crane_up");
    strcpy(m_pszWidgetTextures[WIDGET_CRANE_DOWN], "crane_down");
    strcpy(m_pszWidgetTextures[WIDGET_HELICOPTER_MAGNET_UP], "crane_up");
    strcpy(m_pszWidgetTextures[WIDGET_HELICOPTER_MAGNET_DOWN], "crane_down");
    strcpy(m_pszWidgetTextures[WIDGET_GYM_EASIER], "hud_left");
    strcpy(m_pszWidgetTextures[WIDGET_GYM_HARDER], "hud_right");
    strcpy(m_pszWidgetTextures[WIDGET_ZOOM_IN], "hud_plus");
    strcpy(m_pszWidgetTextures[WIDGET_ZOOM_OUT], "hud_minus");
    strcpy(m_pszWidgetTextures[WIDGET_RACE_LEFT], "hud_left");
    strcpy(m_pszWidgetTextures[WIDGET_RACE_RIGHT], "hud_right");
    strcpy(m_pszWidgetTextures[WIDGET_STORE_ACCEPT], "hud_check");
    strcpy(m_pszWidgetTextures[WIDGET_STORE_CANCEL], "hud_drop_jetpack");
    strcpy(m_pszWidgetTextures[WIDGET_STORE_BACK], "menu_back");
    strcpy(m_pszWidgetTextures[WIDGET_STORE_BUY], "StoreBuy");
    strcpy(m_pszWidgetTextures[WIDGET_ROULETTE_UP], "menu_up");
    strcpy(m_pszWidgetTextures[WIDGET_ROULETTE_DOWN], "menu_down");
    strcpy(m_pszWidgetTextures[WIDGET_ROULETTE_LEFT], "hud_left");
    strcpy(m_pszWidgetTextures[WIDGET_ROULETTE_RIGHT], "hud_right");
    strcpy(m_pszWidgetTextures[WIDGET_PLACE_BET], "hud_plus");
    strcpy(m_pszWidgetTextures[WIDGET_REMOVE_BET], "hud_minus");
    strcpy(m_pszWidgetTextures[WIDGET_STEERING_SELECTION], "DialogBox");
    strcpy(m_pszWidgetTextures[WIDGET_TOUCH_LAYOUT_SELECTION], "DialogBox");
    strcpy(m_pszWidgetTextures[WIDGET_GRAB], "StopHand");
    strcpy(m_pszWidgetTextures[WIDGET_MAGNET], "hud_magnet");
    strcpy(m_pszWidgetTextures[WIDGET_STINGER], "hud_stinger");
    strcpy(m_pszWidgetTextures[WIDGET_MISSION_START], "mission_start");
    strcpy(m_pszWidgetTextures[WIDGET_MISSION_START_VIGILANTE], "mission_start");
    strcpy(m_pszWidgetTextures[WIDGET_MISSION_CANCEL], "hud_x");
    strcpy(m_pszWidgetTextures[WIDGET_MISSION_CANCEL_VIGILANTE], "hud_x");
    strcpy(m_pszWidgetTextures[WIDGET_MINIGAME_START], "mission_start");
    strcpy(m_pszWidgetTextures[WIDGET_MINIGAME_CANCEL], "hud_drop_jetpack");
    strcpy(m_pszWidgetTextures[WIDGET_SCHOOL_CONTINUE], "hud_right");
    strcpy(m_pszWidgetTextures[WIDGET_SCHOOL_LEFT], "TVArrow_Left");
    strcpy(m_pszWidgetTextures[WIDGET_SCHOOL_RIGHT], "TVArrow_Right");
    strcpy(m_pszWidgetTextures[WIDGET_BASKETBALL_SHOOT], "basketball_shoot");
    strcpy(m_pszWidgetTextures[WIDGET_BASKETBALL_TRICK], "basketball_trick");
    strcpy(m_pszWidgetTextures[WIDGET_GAMBLING_QUIT], "hud_x");
    strcpy(m_pszWidgetTextures[WIDGET_GAMBLING_CONTINUE], "hud_check");
    strcpy(m_pszWidgetTextures[WIDGET_BLACK_JACK_SPLIT], "BJSplit");
    strcpy(m_pszWidgetTextures[WIDGET_BLACK_JACK_DOUBLE], "BJDouble");
    strcpy(m_pszWidgetTextures[WIDGET_BLACK_JACK_HIT], "BJHit");
    strcpy(m_pszWidgetTextures[WIDGET_BLACK_JACK_STAND], "BJStand");
    strcpy(m_pszWidgetTextures[WIDGET_RHYTHM_UP], "YellowArrow");
    strcpy(m_pszWidgetTextures[WIDGET_RHYTHM_DOWN], "BlueArrow");
    strcpy(m_pszWidgetTextures[WIDGET_RHYTHM_LEFT], "RedArrow");
    strcpy(m_pszWidgetTextures[WIDGET_RHYTHM_RIGHT], "GreenArrow");
    strcpy(m_pszWidgetTextures[WIDGET_RHYTHM_EXIT], "hud_drop_jetpack");
    strcpy(m_pszWidgetTextures[WIDGET_GANG_RECRUIT], "FistBump");
    strcpy(m_pszWidgetTextures[WIDGET_GANG_IGNORE], "hud_x");
    strcpy(m_pszWidgetTextures[WIDGET_GANG_FOLLOW], "LetsGoHand");
    strcpy(m_pszWidgetTextures[WIDGET_GANG_HOLD_POSITION], "StopHand");
    strcpy(m_pszWidgetTextures[WIDGET_GANG_REGION], "GangBackground");
    strcpy(m_pszWidgetTextures[WIDGET_THUMB_CIRCLE], "hud_circle");
    strcpy(m_pszWidgetTextures[WIDGET_PED_MOVE], "hud_circle");
    strcpy(m_pszWidgetTextures[WIDGET_VEHICLE_STEER_ANALOG], "hud_circle");
    strcpy(m_pszWidgetTextures[WIDGET_PARACHUTE], "hud_parachute");
    strcpy(m_pszWidgetTextures[WIDGET_REPLAY], "circle");
}

void CTouchInterface::LoadFromFile(const char *pszFilename, bool bFullLoad)
{
    if (bFullLoad == true)
        CFileMgr::SetDir("data");
    else
        CFileMgr::SetDirMyDocuments();

    u_native nFileID = CFileMgr::OpenFile(pszFilename, "rb");

    // bFullLoad first: tested second, the && folds into an `or` the optimizer threads into the if/else above, which
    // duplicates OpenFile into both arms. The line table's && column (19) fits `bFullLoad==0` as the left operand
    if (bFullLoad == 0 && nFileID == 0)
    {
        CFileMgr::SetDir("");
        return;
    }

    int nWidgetPositions = 0;
    int nWidgetPositionsArray[NUM_WIDGET_POSITIONS];

    // pLine is declared on the while's line (DWARF), at function scope
    while (char *pLine = CFileLoader::LoadLine(nFileID))
    {
        // the line table's columns put the PositionAndScale test one level deeper than this one
        if (*pLine != '\0')
        {
            if (strstr(pLine, "PositionAndScale"))
            {
                char szPositionAndScale[256];
                char szSemiColon[256];
                char szWidgetname[256];
                float fFloats[4];

                if (strstr(pLine, "SCALE_SMALLEST") || strstr(pLine, "SCALE_SMALLER") || strstr(pLine, "SCALE_SMALL") ||
                    strstr(pLine, "SCALE_MEDIUM") || strstr(pLine, "SCALE_LARGE") || strstr(pLine, "SCALE_LARGER") ||
                    strstr(pLine, "SCALE_LARGEST") || strstr(pLine, "SCALE_LARGEST_PHONE"))
                {
                    char szScale[256];
                    sscanf(pLine, "%s %f %f %s %s %s", szPositionAndScale, &fFloats[0], &fFloats[1], szScale,
                           szSemiColon, szWidgetname);
                    fFloats[2] = strstr(pLine, "SCALE_LARGEST_PHONE") ? SCALE_LARGEST_PHONE
                                 : strstr(pLine, "SCALE_LARGEST")     ? SCALE_LARGEST
                                 : strstr(pLine, "SCALE_LARGER")      ? SCALE_LARGER
                                 : strstr(pLine, "SCALE_LARGE")       ? SCALE_LARGE
                                 : strstr(pLine, "SCALE_SMALLEST")    ? SCALE_SMALLEST
                                 : strstr(pLine, "SCALE_SMALLER")     ? SCALE_SMALLER
                                 : strstr(pLine, "SCALE_MEDIUM")      ? SCALE_MEDIUM
                                 : strstr(pLine, "SCALE_SMALL")       ? SCALE_SMALL
                                                                      : 0.0f;
                    fFloats[3] = fFloats[2];
                }
                else
                {
                    sscanf(pLine, "%s %f %f %f %f %s %s", szPositionAndScale, &fFloats[0], &fFloats[1], &fFloats[2],
                           &fFloats[3], szSemiColon, szWidgetname);
                }

                for (int ndx = 0; ndx < NUM_WIDGET_POSITIONS; ndx++)
                {
                    if (strcasecmp(szWidgetname, m_pszWidgetPositionNames[ndx]) == 0)
                    {
                        if (bFullLoad)
                        {
                            if (fFloats[0] < 160.0f)
                                fFloats[0] += WIDGET_EDGE_OFFSET;
                            else if (fFloats[0] > 480.0f)
                                // the store stays: `-= WIDGET_EDGE_OFFSET` folds to x early and the store goes with it.
                                // The original's spelling of this (a negative offset added) is unconfirmed
                                fFloats[0] += -WIDGET_EDGE_OFFSET;
                            if (strcasecmp(szWidgetname, "WIDGET_POSITION_RADAR") == 0)
                            {
                                fFloats[0] += WIDGET_EDGE_OFFSET;
                                fFloats[1] += WIDGET_EDGE_OFFSET;
                            }
                        }

                        m_WidgetPosition[ndx] = WidgetPosition(fFloats[0], fFloats[1], fFloats[2], fFloats[3]);
                        // dead, but the counter's loop phi makes LoopSimplify split the line loop in two, which keeps
                        // two copies of the LoadLine latch (as the original has); its exact use is unconfirmed
                        nWidgetPositionsArray[nWidgetPositions++] = ndx;
                        break;
                    }
                }
            }
        }
    }

    CFileMgr::SetDir("");
    CFileMgr::CloseFile(nFileID);
}

void CTouchInterface::CreateAll()
{
    bool bIsDeviceAPhone = OS_SystemForm() == OSDF_Phone;

    TextureDatabaseRuntime *pMobileDB = LoadTextureDB();

    DeleteAll();

    m_pWidgets[WIDGET_BRAKE] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_BRAKE], m_WidgetPosition[WIDGET_POSITION_BRAKE],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ALLLOW_SLIDING_TOUCH, HID_MAPPING_BRAKE);
    m_pWidgets[WIDGET_HANDBRAKE] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_HANDBRAKE], m_WidgetPosition[WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ALLLOW_SLIDING_TOUCH, HID_MAPPING_HANDBRAKE);
    m_pWidgets[WIDGET_ENTER_CAR] =
        new CWidgetButtonEnterCar(m_pszWidgetTextures[WIDGET_ENTER_CAR], m_WidgetPosition[WIDGET_POSITION_ENTER_CAR]);
    m_pWidgets[WIDGET_ATTACK] = new CWidgetButtonAttack(m_pszWidgetTextures[WIDGET_ATTACK],
                                                        m_WidgetPosition[WIDGET_POSITION_TARGETING_AND_ATTACK]);
    m_pWidgets[WIDGET_HORN] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_HORN], m_WidgetPosition[WIDGET_POSITION_HORN],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_HORN);
    m_pWidgets[WIDGET_PHONE] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_PHONE], m_WidgetPosition[WIDGET_POSITION_PHONE],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_PHONE);
    m_pWidgets[WIDGET_GIFT] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_GIFT], m_WidgetPosition[WIDGET_POSITION_PHONE],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_DRAW_HELP_ICON, HID_MAPPING_VITAL_STATS);
    m_pWidgets[WIDGET_KISS] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_KISS], m_WidgetPosition[WIDGET_POSITION_PHONE],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_KISS);
    m_pWidgets[WIDGET_CAR_SHOOT] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_CAR_SHOOT], m_WidgetPosition[WIDGET_POSITION_CAR_SHOOT],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_ATTACK);
    m_pWidgets[WIDGET_CAM_TOGGLE] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_CAM_TOGGLE], m_WidgetPosition[WIDGET_POSITION_CAM_TOGGLE],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_CAMERA_CLOSER);
    m_pWidgets[WIDGET_VEHICLE_SHOOT_LEFT] = new CWidgetButtonVehicleShoot(
        m_pszWidgetTextures[WIDGET_VEHICLE_SHOOT_LEFT], m_WidgetPosition[WIDGET_POSITION_VEHICLE_SHOOT_LEFT],
        HID_MAPPING_VEHICLE_LOOK_LEFT);
    m_pWidgets[WIDGET_VEHICLE_SHOOT_RIGHT] = new CWidgetButtonVehicleShoot(
        m_pszWidgetTextures[WIDGET_VEHICLE_SHOOT_RIGHT], m_WidgetPosition[WIDGET_POSITION_VEHICLE_SHOOT_RIGHT],
        HID_MAPPING_VEHICLE_LOOK_RIGHT);
    m_pWidgets[WIDGET_HYDRAULICS] = new CWidgetButtonHydraulics(m_pszWidgetTextures[WIDGET_HYDRAULICS],
                                                                m_WidgetPosition[WIDGET_POSITION_HYDRAULICS]);
    m_pWidgets[WIDGET_AUTO_HYDRAULICS] = new CWidgetButtonAutoHydraulics(m_pszWidgetTextures[WIDGET_AUTO_HYDRAULICS],
                                                                         m_WidgetPosition[WIDGET_POSITION_CAR_SHOOT]);
    m_pWidgets[WIDGET_DROP_CRANE] = new CWidgetButtonDrop(
        m_pszWidgetTextures[WIDGET_DROP_CRANE], m_WidgetPosition[WIDGET_POSITION_ENTER_CAR], HID_MAPPING_DROP_CRANE);
    m_pWidgets[WIDGET_DROP_ITEM] =
        new CWidgetButtonDrop(m_pszWidgetTextures[WIDGET_DROP_ITEM],
                              m_WidgetPosition[WIDGET_POSITION_TARGETING_AND_ATTACK], HID_MAPPING_DROP_ITEM);
    m_pWidgets[WIDGET_VC_SHOOT] =
        new CWidgetButtonVCShoot(m_pszWidgetTextures[WIDGET_VC_SHOOT], m_WidgetPosition[WIDGET_POSITION_VC_SHOOT]);
    m_pWidgets[WIDGET_VC_SHOOT_ALT] =
        new CWidgetButtonVCShoot(m_pszWidgetTextures[WIDGET_VC_SHOOT], m_WidgetPosition[WIDGET_POSITION_VC_SHOOT_ALT]);
    m_pWidgets[WIDGET_ENTER_TARGETING] = new CWidgetButtonTargeting(
        m_pszWidgetTextures[WIDGET_ENTER_TARGETING], m_WidgetPosition[WIDGET_POSITION_TARGETING_AND_ATTACK]);
    m_pWidgets[WIDGET_EXIT_TARGETING] = new CWidgetButtonTargeting(
        m_pszWidgetTextures[WIDGET_EXIT_TARGETING], m_WidgetPosition[WIDGET_POSITION_TARGETING_AND_ATTACK]);
    m_pWidgets[WIDGET_AIR_GUN] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_AIR_GUN], m_WidgetPosition[WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_FLIGHT_PRIMARY_ATTACK);
    m_pWidgets[WIDGET_VEHICLE_BOMB] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_VEHICLE_BOMB], m_WidgetPosition[WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_VEHICLE_BOMB);
    m_pWidgets[WIDGET_ROCKET] =
        new CWidgetButtonRocket(m_pszWidgetTextures[WIDGET_ROCKET], m_WidgetPosition[WIDGET_POSITION_CAR_SHOOT]);
    m_pWidgets[WIDGET_VEHICLE_TURRET_LEFT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_VEHICLE_TURRET_LEFT], m_WidgetPosition[WIDGET_POSITION_VEHICLE_SHOOT_LEFT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_TURRET_LEFT);
    m_pWidgets[WIDGET_VEHICLE_TURRET_RIGHT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_VEHICLE_TURRET_RIGHT], m_WidgetPosition[WIDGET_POSITION_VEHICLE_SHOOT_RIGHT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_TURRET_RIGHT);
    m_pWidgets[WIDGET_PURCHASE] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_PURCHASE], m_WidgetPosition[WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_SWAP_WEAPONS_AND_PURCHASE);
    m_pWidgets[WIDGET_NITRO] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_NITRO], m_WidgetPosition[WIDGET_POSITION_CAR_SHOOT],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_NITRO);
    m_pWidgets[WIDGET_SWAP_WEAPONS] = new CWidgetButtonSwapWeapons(m_pszWidgetTextures[WIDGET_SWAP_WEAPONS],
                                                                   m_WidgetPosition[WIDGET_POSITION_SWAP_WEAPONS]);
    m_pWidgets[WIDGET_NEGATIVE] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_NEGATIVE], m_WidgetPosition[WIDGET_POSITION_NEGATIVE],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_GANG_IGNORE);
    m_pWidgets[WIDGET_POSITIVE] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_POSITIVE], m_WidgetPosition[WIDGET_POSITION_POSITIVE],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
                              WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_ALT_INPUT_BACK,
                          HID_MAPPING_GANG_RECRUIT);
    m_pWidgets[WIDGET_POOL_ENGLISH] = new CWidgetRegionPoolEnglish(m_pszWidgetTextures[WIDGET_POOL_ENGLISH],
                                                                   m_WidgetPosition[WIDGET_POSITION_POOL_ENGLISH]);
    WidgetPosition pos(320.0f, 224.0f, 30.0f, 30.0f);
    m_pWidgets[WIDGET_POOL_BALL_IN_HAND] =
        new CWidgetRegionPoolBallInHand(m_pszWidgetTextures[WIDGET_POOL_BALL_IN_HAND], pos);
    m_pWidgets[WIDGET_ARCADE_BUTTON] = new CWidgetButtonAnimatedArcade(
        m_pszWidgetTextures[WIDGET_ARCADE_BUTTON], "ArcadeGreenPressed",
        m_WidgetPosition[WIDGET_POSITION_ARCADE_BUTTON], 0,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_640_448_ASPECT,
        0, HID_MAPPING_ARCADE_BUTTON);
    m_pWidgets[WIDGET_ARCADE_POWER_OFF] = new CWidgetButtonAnimated(
        m_pszWidgetTextures[WIDGET_ARCADE_POWER_OFF], "ArcadeButton_ExitDown",
        m_WidgetPosition[WIDGET_POSITION_ARCADE_POWER_OFF], 0,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_640_448_ASPECT | WIDGET_FLAG_ALT_INPUT_BACK,
        0, HID_MAPPING_ARCADE_POWER_OFF);
    m_pWidgets[WIDGET_ARCADE_RESET] = new CWidgetButtonAnimated(
        m_pszWidgetTextures[WIDGET_ARCADE_RESET], "ArcadeButton_ResetDown",
        m_WidgetPosition[WIDGET_POSITION_ARCADE_RESET], 0,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_640_448_ASPECT,
        0, HID_MAPPING_ARCADE_RESET);
    m_pWidgets[WIDGET_ARCADE_JOYSTICK] = new CWidgetRegionArcadeStick(
        m_pszWidgetTextures[WIDGET_ARCADE_JOYSTICK], m_WidgetPosition[WIDGET_POSITION_ARCADE_JOYSTICK],
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_ARCADE_JOYSTICK);
    m_pWidgets[WIDGET_SKIP_CUTSCENE] = new CWidgetButtonSkipCutscene(m_pszWidgetTextures[WIDGET_SKIP_CUTSCENE],
                                                                     m_WidgetPosition[WIDGET_POSITION_SKIP_CUTSCENE]);
    m_pWidgets[WIDGET_TRAIN_NEXT_STATION] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_TRAIN_NEXT_STATION],
        m_WidgetPosition[WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL], CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_TAP_METER_BUTTON] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_TAP_METER_BUTTON], m_WidgetPosition[WIDGET_POSITION_TAP_METER_BUTTON],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_GYM_ACTION);
    m_pWidgets[WIDGET_CRANE_UP] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_CRANE_UP], m_WidgetPosition[WIDGET_POSITION_CAR_SHOOT],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_CRANE_UP);
    m_pWidgets[WIDGET_CRANE_DOWN] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_CRANE_DOWN], m_WidgetPosition[WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_CRANE_DOWN);
    m_pWidgets[WIDGET_HELICOPTER_MAGNET_UP] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_HELICOPTER_MAGNET_UP], m_WidgetPosition[WIDGET_POSITION_CAR_SHOOT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_HELICOPTER_MAGNET_UP);
    m_pWidgets[WIDGET_HELICOPTER_MAGNET_DOWN] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_HELICOPTER_MAGNET_DOWN], m_WidgetPosition[WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_HELICOPTER_MAGNET_DOWN);
    m_pWidgets[WIDGET_GYM_EASIER] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_GYM_EASIER], m_WidgetPosition[WIDGET_POSITION_BLACK_JACK_DOUBLE],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_GYM_EASIER_LEVEL);
    m_pWidgets[WIDGET_GYM_HARDER] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_GYM_HARDER], m_WidgetPosition[WIDGET_POSITION_BLACK_JACK_HIT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_GYM_HARDER_LEVEL);
    m_pWidgets[WIDGET_ZOOM_IN] =
        new CWidgetButtonZoom(m_pszWidgetTextures[WIDGET_ZOOM_IN], m_WidgetPosition[WIDGET_POSITION_VEHICLE_STEER_LEFT],
                              HID_MAPPING_WEAPON_ZOOM_IN);
    m_pWidgets[WIDGET_ZOOM_OUT] =
        new CWidgetButtonZoom(m_pszWidgetTextures[WIDGET_ZOOM_OUT],
                              m_WidgetPosition[WIDGET_POSITION_VEHICLE_STEER_RIGHT], HID_MAPPING_WEAPON_ZOOM_OUT);
    m_pWidgets[WIDGET_RACE_LEFT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_RACE_LEFT], m_WidgetPosition[WIDGET_POSITION_RACE_LEFT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_MENU_LEFT);
    m_pWidgets[WIDGET_RACE_RIGHT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_RACE_RIGHT], m_WidgetPosition[WIDGET_POSITION_RACE_RIGHT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_MENU_RIGHT);
    m_pWidgets[WIDGET_STORE_ACCEPT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_STORE_ACCEPT], m_WidgetPosition[WIDGET_POSITION_STORE_ACCEPT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_STORE_CANCEL] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_STORE_CANCEL], m_WidgetPosition[WIDGET_POSITION_STORE_CANCEL],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
                              WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_ALT_INPUT_BACK,
                          HID_MAPPING_CANCEL);
    m_pWidgets[WIDGET_STORE_BACK] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_STORE_BACK], m_WidgetPosition[WIDGET_POSITION_STORE_CANCEL],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
                              WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_ALT_INPUT_BACK,
                          HID_MAPPING_CANCEL);
    m_pWidgets[WIDGET_STORE_BUY] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_STORE_BUY], m_WidgetPosition[WIDGET_POSITION_STORE_BUY],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_ROULETTE_UP] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_ROULETTE_UP], WidgetPosition(), CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID,
        HID_MAPPING_MENU_UP);
    m_pWidgets[WIDGET_ROULETTE_DOWN] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_ROULETTE_DOWN], WidgetPosition(), CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID,
        HID_MAPPING_MENU_DOWN);
    m_pWidgets[WIDGET_ROULETTE_LEFT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_ROULETTE_LEFT], WidgetPosition(), CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID,
        HID_MAPPING_MENU_LEFT);
    m_pWidgets[WIDGET_ROULETTE_RIGHT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_ROULETTE_RIGHT], WidgetPosition(), CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID,
        HID_MAPPING_MENU_RIGHT);
    m_pWidgets[WIDGET_PLACE_BET] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_PLACE_BET], m_WidgetPosition[WIDGET_POSITION_PLACE_BET],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_PLACE_BET);
    m_pWidgets[WIDGET_REMOVE_BET] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_REMOVE_BET], m_WidgetPosition[WIDGET_POSITION_REMOVE_BET],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_REMOVE_BET);
    m_pWidgets[WIDGET_STEERING_SELECTION] = new CWidgetRegionSteeringSelection(
        m_pszWidgetTextures[WIDGET_STEERING_SELECTION], m_WidgetPosition[WIDGET_POSITION_STEERING_SELECTION]);
    m_pWidgets[WIDGET_TOUCH_LAYOUT_SELECTION] = new CWidgetRegionTouchLayoutSelection(
        m_pszWidgetTextures[WIDGET_TOUCH_LAYOUT_SELECTION], m_WidgetPosition[WIDGET_POSITION_TOUCH_LAYOUT_SELECTION]);
    m_pWidgets[WIDGET_GRAB] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_GRAB], m_WidgetPosition[WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_GRAB);
    m_pWidgets[WIDGET_MAGNET] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_MAGNET], m_WidgetPosition[WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                          WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON, HID_MAPPING_MAGNET);
    m_pWidgets[WIDGET_STINGER] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_STINGER], m_WidgetPosition[WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_STINGER);
    m_pWidgets[WIDGET_MISSION_START] = new CWidgetButtonMissionStart(
        m_pszWidgetTextures[WIDGET_MISSION_START], m_WidgetPosition[WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL],
        HID_MAPPING_MISSION_START_AND_CANCEL);
    m_pWidgets[WIDGET_MISSION_CANCEL] = new CWidgetButtonMissionCancel(
        m_pszWidgetTextures[WIDGET_MISSION_CANCEL], m_WidgetPosition[WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL],
        HID_MAPPING_MISSION_START_AND_CANCEL);
    m_pWidgets[WIDGET_MISSION_START_VIGILANTE] =
        new CWidgetButtonMissionStart(m_pszWidgetTextures[WIDGET_MISSION_START_VIGILANTE],
                                      m_WidgetPosition[WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL],
                                      HID_MAPPING_MISSION_START_AND_CANCEL_VIGILANTE);
    m_pWidgets[WIDGET_MISSION_CANCEL_VIGILANTE] =
        new CWidgetButtonMissionCancel(m_pszWidgetTextures[WIDGET_MISSION_CANCEL_VIGILANTE],
                                       m_WidgetPosition[WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL],
                                       HID_MAPPING_MISSION_START_AND_CANCEL_VIGILANTE);
    m_pWidgets[WIDGET_MINIGAME_START] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_MINIGAME_START], m_WidgetPosition[WIDGET_POSITION_ENTER_CAR],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                          WIDGET_FLAG_PULSATE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
                          HID_MAPPING_MISSION_START_AND_CANCEL);
    m_pWidgets[WIDGET_MINIGAME_CANCEL] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_MINIGAME_CANCEL], m_WidgetPosition[WIDGET_POSITION_MINIGAME_CANCEL],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_ALT_INPUT_BACK,
        HID_MAPPING_MISSION_START_AND_CANCEL);
    m_pWidgets[WIDGET_SCHOOL_TITLE_BACKGROUND] = new CWidgetInfoFrame(
        m_pszWidgetTextures[WIDGET_SCHOOL_TITLE_BACKGROUND], m_WidgetPosition[WIDGET_POSITION_SCHOOL_TITLE_BACKGROUND]);
    m_pWidgets[WIDGET_SCHOOL_TITLE_BACKGROUND]->SetFadeRate(9999.0f);
    m_pWidgets[WIDGET_SCHOOL_TITLE_BACKGROUND]->SetFlags(m_pWidgets[WIDGET_SCHOOL_TITLE_BACKGROUND]->GetFlags() &
                                                         ~WIDGET_FLAG_DRAW_AFTER_FADE);
    m_pWidgets[WIDGET_SCHOOL_AWARD] =
        new CWidgetInfoFrame(m_pszWidgetTextures[WIDGET_SCHOOL_AWARD], m_WidgetPosition[WIDGET_POSITION_SCHOOL_AWARD]);
    m_pWidgets[WIDGET_SCHOOL_AWARD]->SetFlags(m_pWidgets[WIDGET_SCHOOL_AWARD]->GetFlags() &
                                              ~WIDGET_FLAG_DRAW_AFTER_FADE);
    m_pWidgets[WIDGET_SCHOOL_RESULTS] = new CWidgetInfoFrame(m_pszWidgetTextures[WIDGET_SCHOOL_RESULTS],
                                                             m_WidgetPosition[WIDGET_POSITION_SCHOOL_RESULTS]);
    m_pWidgets[WIDGET_SCHOOL_RESULTS]->SetFlags(m_pWidgets[WIDGET_SCHOOL_RESULTS]->GetFlags() &
                                                ~WIDGET_FLAG_DRAW_AFTER_FADE);
    m_pWidgets[WIDGET_SCHOOL_FRAME_ONE] = new CWidgetInfoFrame(m_pszWidgetTextures[WIDGET_SCHOOL_FRAME_ONE],
                                                               m_WidgetPosition[WIDGET_POSITION_SCHOOL_FRAME_ONE]);
    m_pWidgets[WIDGET_SCHOOL_FRAME_ONE]->SetFlags(m_pWidgets[WIDGET_SCHOOL_FRAME_ONE]->GetFlags() &
                                                  ~WIDGET_FLAG_DRAW_AFTER_FADE);
    m_pWidgets[WIDGET_SCHOOL_FRAME_TWO] = new CWidgetInfoFrame(m_pszWidgetTextures[WIDGET_SCHOOL_FRAME_TWO],
                                                               m_WidgetPosition[WIDGET_POSITION_SCHOOL_FRAME_TWO]);
    m_pWidgets[WIDGET_SCHOOL_FRAME_TWO]->SetFlags(m_pWidgets[WIDGET_SCHOOL_FRAME_TWO]->GetFlags() &
                                                  ~WIDGET_FLAG_DRAW_AFTER_FADE);
    m_pWidgets[WIDGET_SCHOOL_FRAME_THREE] = new CWidgetInfoFrame(m_pszWidgetTextures[WIDGET_SCHOOL_FRAME_THREE],
                                                                 m_WidgetPosition[WIDGET_POSITION_SCHOOL_FRAME_THREE]);
    m_pWidgets[WIDGET_SCHOOL_FRAME_THREE]->SetFlags(m_pWidgets[WIDGET_SCHOOL_FRAME_THREE]->GetFlags() &
                                                    ~WIDGET_FLAG_DRAW_AFTER_FADE);
    m_pWidgets[WIDGET_SCHOOL_FRAME_FOUR] = new CWidgetInfoFrame(m_pszWidgetTextures[WIDGET_SCHOOL_FRAME_FOUR],
                                                                m_WidgetPosition[WIDGET_POSITION_SCHOOL_FRAME_FOUR]);
    m_pWidgets[WIDGET_SCHOOL_FRAME_FOUR]->SetFlags(m_pWidgets[WIDGET_SCHOOL_FRAME_FOUR]->GetFlags() &
                                                   ~WIDGET_FLAG_DRAW_AFTER_FADE);
    m_pWidgets[WIDGET_SCHOOL_CONTINUE] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_SCHOOL_CONTINUE],
                          m_WidgetPosition[WIDGET_POSITION_SCHOOL_CONTINUE], CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE |
                              WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
                          HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_SCHOOL_LEFT] = new CWidgetButtonSchool(
        m_pszWidgetTextures[WIDGET_SCHOOL_LEFT], m_WidgetPosition[WIDGET_POSITION_SCHOOL_LEFT], NULL,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_MENU_LEFT);
    m_pWidgets[WIDGET_SCHOOL_RIGHT] = new CWidgetButtonSchool(
        m_pszWidgetTextures[WIDGET_SCHOOL_RIGHT], m_WidgetPosition[WIDGET_POSITION_SCHOOL_RIGHT], NULL,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_MENU_RIGHT);
    m_pWidgets[WIDGET_SCHOOL_EXIT] = new CWidgetButtonSchool(
        m_pszWidgetTextures[WIDGET_SCHOOL_EXIT], m_WidgetPosition[WIDGET_POSITION_SCHOOL_EXIT], "EXIT",
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_640_448_ASPECT | WIDGET_FLAG_ALT_INPUT_BACK,
        HID_MAPPING_MENU_BACK);
    m_pWidgets[WIDGET_SCHOOL_START] = new CWidgetButtonSchool(
        m_pszWidgetTextures[WIDGET_SCHOOL_START], m_WidgetPosition[WIDGET_POSITION_SCHOOL_START], "START",
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_MENU_ACCEPT);
    m_pWidgets[WIDGET_SCHOOL_LEFT]->SetFadeRate(9999.0f);
    m_pWidgets[WIDGET_SCHOOL_RIGHT]->SetFadeRate(9999.0f);
    m_pWidgets[WIDGET_SCHOOL_EXIT]->SetFadeRate(9999.0f);
    m_pWidgets[WIDGET_SCHOOL_START]->SetFadeRate(9999.0f);
    m_pWidgets[WIDGET_SCHOOL_START]->SetExtraPaddingScale(1.75f);
    m_pWidgets[WIDGET_SCHOOL_EXIT]->SetExtraPaddingScale(1.75f);
    m_pWidgets[WIDGET_SCHOOL_LEFT]->SetExtraPaddingScale(3.0f);
    m_pWidgets[WIDGET_SCHOOL_RIGHT]->SetExtraPaddingScale(3.0f);
    m_pWidgets[WIDGET_BASKETBALL_SHOOT] = new CWidgetButtonBasketballShoot(
        m_pszWidgetTextures[WIDGET_BASKETBALL_SHOOT], m_WidgetPosition[WIDGET_POSITION_BASKETBALL_SHOOT]);
    m_pWidgets[WIDGET_BASKETBALL_TRICK] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_BASKETBALL_TRICK], m_WidgetPosition[WIDGET_POSITION_BASKETBALL_TRICK],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_JUMP);
    m_pWidgets[WIDGET_GAMBLING_QUIT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_GAMBLING_QUIT], m_WidgetPosition[WIDGET_POSITION_GAMBLING_QUIT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_ALT_INPUT_BACK,
        HID_MAPPING_CANCEL);
    m_pWidgets[WIDGET_GAMBLING_CONTINUE] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_GAMBLING_CONTINUE],
                          m_WidgetPosition[WIDGET_POSITION_GAMBLING_CONTINUE], CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE |
                              WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
                          HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_BLACK_JACK_SPLIT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_BLACK_JACK_SPLIT], m_WidgetPosition[WIDGET_POSITION_BLACK_JACK_SPLIT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_BLACK_JACK_SPLIT);
    m_pWidgets[WIDGET_BLACK_JACK_DOUBLE] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_BLACK_JACK_DOUBLE], m_WidgetPosition[WIDGET_POSITION_BLACK_JACK_DOUBLE],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_BLACK_JACK_DOUBLE);
    m_pWidgets[WIDGET_BLACK_JACK_HIT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_BLACK_JACK_HIT], m_WidgetPosition[WIDGET_POSITION_BLACK_JACK_HIT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_BLACK_JACK_HIT);
    m_pWidgets[WIDGET_BLACK_JACK_STAND] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_BLACK_JACK_STAND], m_WidgetPosition[WIDGET_POSITION_BLACK_JACK_STAND],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_BLACK_JACK_STAND);
    m_pWidgets[WIDGET_BLACK_JACK_REGION] = new CWidgetRegion(m_pszWidgetTextures[WIDGET_BLACK_JACK_REGION],
                                                             m_WidgetPosition[WIDGET_POSITION_BLACK_JACK_REGION],
                                                             WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_RHYTHM_UP] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_RHYTHM_UP], m_WidgetPosition[WIDGET_POSITION_RHYTHM_UP],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_RHYTHM_UP);
    m_pWidgets[WIDGET_RHYTHM_DOWN] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_RHYTHM_DOWN], m_WidgetPosition[WIDGET_POSITION_RHYTHM_DOWN],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_RHYTHM_DOWN);
    m_pWidgets[WIDGET_RHYTHM_LEFT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_RHYTHM_LEFT], m_WidgetPosition[WIDGET_POSITION_RHYTHM_LEFT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_RHYTHM_LEFT);
    m_pWidgets[WIDGET_RHYTHM_RIGHT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_RHYTHM_RIGHT], m_WidgetPosition[WIDGET_POSITION_RHYTHM_RIGHT],
        CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_RHYTHM_RIGHT);
    HIDMapping rhythmExitEnum = HID_MAPPING_MISSION_START_AND_CANCEL;  // the DWARF's const 22 (line 822)
    m_pWidgets[WIDGET_RHYTHM_EXIT] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_RHYTHM_EXIT], m_WidgetPosition[WIDGET_POSITION_RHYTHM_EXIT],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
                              WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_ALT_INPUT_BACK,
                          rhythmExitEnum);
    m_pWidgets[WIDGET_PLAYER_SCORE] = new CWidgetInfoFrame(m_pszWidgetTextures[WIDGET_SCHOOL_FRAME_ONE],
                                                           m_WidgetPosition[WIDGET_POSITION_PLAYER_SCORE]);
    m_pWidgets[WIDGET_OPPOSITION_SCORE] = new CWidgetInfoFrame(m_pszWidgetTextures[WIDGET_SCHOOL_FRAME_ONE],
                                                               m_WidgetPosition[WIDGET_POSITION_OPPOSITION_SCORE]);
    m_pWidgets[WIDGET_GANG_RECRUIT] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_GANG_RECRUIT], WidgetPosition(), CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_GANG_RECRUIT);
    m_pWidgets[WIDGET_GANG_IGNORE] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_GANG_IGNORE], WidgetPosition(), CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_GANG_IGNORE);
    m_pWidgets[WIDGET_GANG_FOLLOW] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_GANG_FOLLOW], WidgetPosition(), CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_GANG_FOLLOW);
    m_pWidgets[WIDGET_GANG_HOLD_POSITION] = new CWidgetButton(
        m_pszWidgetTextures[WIDGET_GANG_HOLD_POSITION], WidgetPosition(), CWidgetButton::BUTTON_FLAGS_TURNS_RED,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
        HID_MAPPING_GANG_HOLD_POSITION);
    m_pWidgets[WIDGET_GANG_HOLD_POSITION]->CreateHoldEffect("hud_ticks", false, CRGBA(255, 255, 255, 255), false);
    m_pWidgets[WIDGET_GANG_REGION] =
        new CWidgetRegionGang(m_pszWidgetTextures[WIDGET_GANG_REGION], m_WidgetPosition[WIDGET_POSITION_GANG_REGION]);
    m_pWidgets[WIDGET_COLOR_PICKER] =
        new CWidgetRegionColorPicker(m_pszWidgetTextures[WIDGET_COLOR_PICKER],
                                     bIsDeviceAPhone ? m_WidgetPosition[WIDGET_POSITION_COLOR_PICKER_PHONES]
                                                     : m_WidgetPosition[WIDGET_POSITION_COLOR_PICKER]);
    m_pWidgets[WIDGET_WOF_FIRST_BET] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_WOF_FIRST_BET], m_WidgetPosition[WIDGET_POSITION_WOF_FIRST_BET], 0,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_WOF_SECOND_BET] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_WOF_SECOND_BET], m_WidgetPosition[WIDGET_POSITION_WOF_SECOND_BET],
                          0, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_WOF_THIRD_BET] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_WOF_THIRD_BET], m_WidgetPosition[WIDGET_POSITION_WOF_THIRD_BET], 0,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_WOF_FOURTH_BET] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_WOF_FOURTH_BET], m_WidgetPosition[WIDGET_POSITION_WOF_FOURTH_BET],
                          0, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_WOF_FIFTH_BET] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_WOF_FIFTH_BET], m_WidgetPosition[WIDGET_POSITION_WOF_FIFTH_BET], 0,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_WOF_SIXTH_BET] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_WOF_SIXTH_BET], m_WidgetPosition[WIDGET_POSITION_WOF_SIXTH_BET], 0,
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN);
    // the DWARF's const 7188 (line 854); which poker widgets use it is a guess (those with these flags)
    unsigned int nVideoPokerFlags = WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE |
                                    WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON |
                                    WIDGET_FLAG_640_448_ASPECT;
    m_pWidgets[WIDGET_VIDEO_POKER_ADD_COIN] = new CWidgetButtonAnimated(
        "ArrowRight", "ArrowRightPressed", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_ADD_COIN], 0, nVideoPokerFlags,
        "", HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_VIDEO_POKER_REMOVE_COIN] = new CWidgetButtonAnimated(
        "ArrowLeft", "ArrowLeftPressed", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_REMOVE_COIN], 0, nVideoPokerFlags,
        "", HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_FIRST_CARD] = new CWidgetButtonAnimated(
        "HoldButton", "HoldButtonPressed", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_FIRST_CARD], 0,
        nVideoPokerFlags, "VP19", HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_SECOND_CARD] = new CWidgetButtonAnimated(
        "HoldButton", "HoldButtonPressed", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_SECOND_CARD], 0,
        nVideoPokerFlags, "VP19", HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_THIRD_CARD] = new CWidgetButtonAnimated(
        "HoldButton", "HoldButtonPressed", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_THIRD_CARD], 0,
        nVideoPokerFlags, "VP19", HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_FOURTH_CARD] = new CWidgetButtonAnimated(
        "HoldButton", "HoldButtonPressed", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_FOURTH_CARD], 0,
        nVideoPokerFlags, "VP19", HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_FIFTH_CARD] = new CWidgetButtonAnimated(
        "HoldButton", "HoldButtonPressed", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_FIFTH_CARD], 0,
        nVideoPokerFlags, "VP19", HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_FIRST_CARD_REGION] =
        new CWidgetRegion("", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_FIRST_CARD_REGION],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_SECOND_CARD_REGION] =
        new CWidgetRegion("", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_SECOND_CARD_REGION],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_THIRD_CARD_REGION] =
        new CWidgetRegion("", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_THIRD_CARD_REGION],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_FOURTH_CARD_REGION] =
        new CWidgetRegion("", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_FOURTH_CARD_REGION],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_FIFTH_CARD_REGION] =
        new CWidgetRegion("", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_HOLD_FIFTH_CARD_REGION],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_VIDEO_POKER_EXIT] = new CWidgetButtonAnimated(
        "PokerButton", "PokerButtonPressed", m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_EXIT], 0,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_640_448_ASPECT | WIDGET_FLAG_ALT_INPUT_BACK,
        "EXIT", HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_VIDEO_POKER_DEAL] = new CWidgetButtonAnimated("PokerButton", "PokerButtonPressed",
                                                                    m_WidgetPosition[WIDGET_POSITION_VIDEO_POKER_DEAL],
                                                                    0, nVideoPokerFlags, "VP21", HID_MAPPING_ACCEPT);
    m_pWidgets[WIDGET_VIDEO_POKER_ADD_COIN]->SetFadeRate(9999.9f);
    m_pWidgets[WIDGET_VIDEO_POKER_REMOVE_COIN]->SetFadeRate(9999.9f);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_FIRST_CARD]->SetFadeRate(9999.9f);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_SECOND_CARD]->SetFadeRate(9999.9f);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_THIRD_CARD]->SetFadeRate(9999.9f);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_FOURTH_CARD]->SetFadeRate(9999.9f);
    m_pWidgets[WIDGET_VIDEO_POKER_HOLD_FIFTH_CARD]->SetFadeRate(9999.9f);
    m_pWidgets[WIDGET_VIDEO_POKER_DEAL]->SetFadeRate(9999.9f);
    m_pWidgets[WIDGET_VIDEO_POKER_EXIT]->SetFadeRate(9999.9f);
    m_pWidgets[WIDGET_ITB_FIRST_HORSE] = new CWidgetRegion(
        m_pszWidgetTextures[WIDGET_ITB_FIRST_HORSE], m_WidgetPosition[WIDGET_POSITION_ITB_FIRST_HORSE],
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_SECOND_HORSE] = new CWidgetRegion(
        m_pszWidgetTextures[WIDGET_ITB_SECOND_HORSE], m_WidgetPosition[WIDGET_POSITION_ITB_SECOND_HORSE],
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_THIRD_HORSE] = new CWidgetRegion(
        m_pszWidgetTextures[WIDGET_ITB_THIRD_HORSE], m_WidgetPosition[WIDGET_POSITION_ITB_THIRD_HORSE],
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_FOURTH_HORSE] = new CWidgetRegion(
        m_pszWidgetTextures[WIDGET_ITB_FOURTH_HORSE], m_WidgetPosition[WIDGET_POSITION_ITB_FOURTH_HORSE],
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_FIFTH_HORSE] = new CWidgetRegion(
        m_pszWidgetTextures[WIDGET_ITB_FIFTH_HORSE], m_WidgetPosition[WIDGET_POSITION_ITB_FIFTH_HORSE],
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_FIRST_BET] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_ITB_FIRST_BET], m_WidgetPosition[WIDGET_POSITION_ITB_FIRST_BET],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_SECOND_BET] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_ITB_SECOND_BET], m_WidgetPosition[WIDGET_POSITION_ITB_SECOND_BET],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_THIRD_BET] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_ITB_THIRD_BET], m_WidgetPosition[WIDGET_POSITION_ITB_THIRD_BET],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_FOURTH_BET] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_ITB_FOURTH_BET], m_WidgetPosition[WIDGET_POSITION_ITB_FOURTH_BET],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_FIFTH_BET] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_ITB_FIFTH_BET], m_WidgetPosition[WIDGET_POSITION_ITB_FIFTH_BET],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_SIXTH_BET] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_ITB_SIXTH_BET], m_WidgetPosition[WIDGET_POSITION_ITB_SIXTH_BET],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_SEVENTH_BET] = new CWidgetRegion(
        m_pszWidgetTextures[WIDGET_ITB_SEVENTH_BET], m_WidgetPosition[WIDGET_POSITION_ITB_SEVENTH_BET],
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
        HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_EIGHTH_BET] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_ITB_EIGHTH_BET], m_WidgetPosition[WIDGET_POSITION_ITB_EIGHTH_BET],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_PLACE_BET] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_ITB_PLACE_BET], m_WidgetPosition[WIDGET_POSITION_ITB_PLACE_BET],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_640_448_ASPECT,
                          HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_ITB_EXIT] = new CWidgetButtonAnimated(
        "", "", m_WidgetPosition[WIDGET_POSITION_ITB_EXIT], 0,
        WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID |
            WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_640_448_ASPECT | WIDGET_FLAG_ALT_INPUT_BACK,
        "EXIT", HID_MAPPING_CANCEL);
    m_pWidgets[WIDGET_MAP] = new CWidgetMap(m_pszWidgetTextures[WIDGET_MAP], m_WidgetPosition[WIDGET_POSITION_MAP]);
    m_pWidgets[WIDGET_RESPONSE] =
        new CWidgetRegionResponse(m_pszWidgetTextures[WIDGET_RESPONSE], m_WidgetPosition[WIDGET_POSITION_RESPONSE]);
    m_pWidgets[WIDGET_PLAYER_INFO] =
        new CWidgetPlayerInfo(m_pszWidgetTextures[WIDGET_PLAYER_INFO], m_WidgetPosition[WIDGET_POSITION_PLAYER_INFO]);
    m_pWidgets[WIDGET_RADAR] =
        new CWidgetRadar(m_pszWidgetTextures[WIDGET_RADAR], m_WidgetPosition[WIDGET_POSITION_RADAR]);
    m_pWidgets[WIDGET_HELP_TEXT] =
        new CWidgetHelpText(m_pszWidgetTextures[WIDGET_HELP_TEXT], m_WidgetPosition[WIDGET_POSITION_HELP_TEXT]);
    CreateThumbCircleWidget();
    CreateTapMeterWidget();
    m_pWidgets[WIDGET_SWIPE_RADIO] = new CWidgetRegionSwipeRadio(m_pszWidgetTextures[WIDGET_SWIPE_RADIO],
                                                                 m_WidgetPosition[WIDGET_POSITION_SWIPE_RADIO]);
    m_pWidgets[WIDGET_PED_MOVE] =
        new CWidgetRegionMove(m_pszWidgetTextures[WIDGET_PED_MOVE], m_WidgetPosition[WIDGET_POSITION_PED_MOVE]);
    m_pWidgets[WIDGET_BASKETBALL_JUMP] = new CWidgetRegionBasketBallJump(
        m_pszWidgetTextures[WIDGET_BASKETBALL_JUMP], m_WidgetPosition[WIDGET_POSITION_SPRINT_AND_BASKETBALL_JUMP]);
    m_pWidgets[WIDGET_CHEATS_RECT] = new CWidgetRegion(
        m_pszWidgetTextures[WIDGET_CHEATS_RECT], m_WidgetPosition[WIDGET_POSITION_PLAYER_INFO], 0, HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_LOOK] =
        new CWidgetRegionLook(m_pszWidgetTextures[WIDGET_LOOK], m_WidgetPosition[WIDGET_POSITION_LOOK]);
    m_pWidgets[WIDGET_MISSION_TIMERS] = new CWidgetMissionTimers(m_pszWidgetTextures[WIDGET_MISSION_TIMERS],
                                                                 m_WidgetPosition[WIDGET_POSITION_MISSION_TIMERS]);
    m_pWidgets[WIDGET_RACING] =
        new CWidgetRacing(m_pszWidgetTextures[WIDGET_RACING], m_WidgetPosition[WIDGET_POSITION_RACING]);
    m_pWidgets[WIDGET_RACE_RESULTS] = new CWidgetRaceResults(m_pszWidgetTextures[WIDGET_RACE_RESULTS],
                                                             m_WidgetPosition[WIDGET_POSITION_RACE_RESULTS]);
    m_pWidgets[WIDGET_HORSE_RESULTS] = new CWidgetHorseResults(m_pszWidgetTextures[WIDGET_HORSE_RESULTS],
                                                               m_WidgetPosition[WIDGET_POSITION_HORSE_RESULTS]);
    m_pWidgets[WIDGET_WAGER] =
        new CWidgetWager(m_pszWidgetTextures[WIDGET_WAGER], m_WidgetPosition[WIDGET_POSITION_WAGER]);
    m_pWidgets[WIDGET_POOL] = new CWidgetPool(m_pszWidgetTextures[WIDGET_POOL], m_WidgetPosition[WIDGET_POSITION_POOL]);
    m_pWidgets[WIDGET_VITAL_STATS] =
        new CWidgetVitalStats(m_pszWidgetTextures[WIDGET_VITAL_STATS], m_WidgetPosition[WIDGET_POSITION_VITAL_STATS]);
    m_pWidgets[WIDGET_ROULETTE_SPIN] = new CWidgetRouletteSpin();
    m_pWidgets[WIDGET_POKER_PAYOUT] =
        new CWidgetInfoFrame(m_pszWidgetTextures[WIDGET_POKER_PAYOUT], m_WidgetPosition[WIDGET_POSITION_POKER_PAYOUT]);
    m_pWidgets[WIDGET_BUTTON_DIVE] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_BUTTON_DIVE], m_WidgetPosition[WIDGET_POSITION_VC_SHOOT],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ALLLOW_SLIDING_TOUCH, HID_MAPPING_ATTACK);
    m_pWidgets[WIDGET_AIRPORT_LEFT] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_AIRPORT_LEFT], m_WidgetPosition[WIDGET_POSITION_AIRPORT_LEFT],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_MENU_LEFT);
    m_pWidgets[WIDGET_AIRPORT_RIGHT] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_AIRPORT_RIGHT], m_WidgetPosition[WIDGET_POSITION_AIRPORT_RIGHT],
                          WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_MENU_RIGHT);
    m_pWidgets[WIDGET_PARACHUTE] =
        new CWidgetButton(m_pszWidgetTextures[WIDGET_PARACHUTE], m_WidgetPosition[WIDGET_POSITION_TARGETING_AND_ATTACK],
                          CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                          WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON, HID_MAPPING_ATTACK);
    m_pWidgets[WIDGET_TATTOO_PREVIEW] =
        new CWidgetRegion(m_pszWidgetTextures[WIDGET_TATTOO_PREVIEW], m_WidgetPosition[WIDGET_POSITION_TATTOO_PREVIEW],
                          0, HID_MAPPING_UNKNOWN);
    m_pWidgets[WIDGET_SAVE_NOTIFICATION] = new CWidgetSaveNotification(
        m_pszWidgetTextures[WIDGET_SAVE_NOTIFICATION], m_WidgetPosition[WIDGET_POSITION_SAVE_NOTIFICATION]);
    m_pWidgets[WIDGET_REPLAY] =
        new CWidgetReplay(m_pszWidgetTextures[WIDGET_REPLAY], m_WidgetPosition[WIDGET_POSITION_REPLAY]);

    SetupLayoutObjects();
    SetupSteeringMode();

    UnloadTextureDB(pMobileDB);
}

void CTouchInterface::RepositionAdjustableWidgets()
{
    struct SAdjustableWidget
    {
        WidgetIDs m_WidgetID;
        WidgetPositionIDs m_PositionID;

        SAdjustableWidget(WidgetIDs WidgetID, WidgetPositionIDs PositionID)
        {
            m_WidgetID = WidgetID;
            m_PositionID = PositionID;
        }
    };

    SAdjustableWidget AdjustableWidgets[] = {
        SAdjustableWidget(WIDGET_ENTER_CAR, WIDGET_POSITION_ENTER_CAR),
        SAdjustableWidget(WIDGET_DROP_CRANE, WIDGET_POSITION_ENTER_CAR),
        SAdjustableWidget(WIDGET_MINIGAME_START, WIDGET_POSITION_ENTER_CAR),
        SAdjustableWidget(WIDGET_ATTACK, WIDGET_POSITION_TARGETING_AND_ATTACK),
        SAdjustableWidget(WIDGET_DROP_ITEM, WIDGET_POSITION_TARGETING_AND_ATTACK),
        SAdjustableWidget(WIDGET_ENTER_TARGETING, WIDGET_POSITION_TARGETING_AND_ATTACK),
        SAdjustableWidget(WIDGET_EXIT_TARGETING, WIDGET_POSITION_TARGETING_AND_ATTACK),
        SAdjustableWidget(WIDGET_VC_SHOOT, WIDGET_POSITION_VC_SHOOT),
        SAdjustableWidget(WIDGET_BUTTON_DIVE, WIDGET_POSITION_VC_SHOOT),
        SAdjustableWidget(WIDGET_VC_SHOOT_ALT, WIDGET_POSITION_VC_SHOOT_ALT),
        SAdjustableWidget(WIDGET_SWAP_WEAPONS, WIDGET_POSITION_SWAP_WEAPONS),
        SAdjustableWidget(WIDGET_VEHICLE_BOMB, WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL),
        SAdjustableWidget(WIDGET_PURCHASE, WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL),
        SAdjustableWidget(WIDGET_TRAIN_NEXT_STATION, WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL),
        SAdjustableWidget(WIDGET_STINGER, WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL),
        SAdjustableWidget(WIDGET_MISSION_START, WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL),
        SAdjustableWidget(WIDGET_MISSION_CANCEL, WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL),
        SAdjustableWidget(WIDGET_MISSION_START_VIGILANTE, WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL),
        SAdjustableWidget(WIDGET_MISSION_CANCEL_VIGILANTE, WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL),
        SAdjustableWidget(WIDGET_GRAB, WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL),
        SAdjustableWidget(WIDGET_ACCELERATE, WIDGET_POSITION_ACCELERATE),
        SAdjustableWidget(WIDGET_BRAKE, WIDGET_POSITION_BRAKE),
        SAdjustableWidget(WIDGET_HANDBRAKE, WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT),
        SAdjustableWidget(WIDGET_AIR_GUN, WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT),
        SAdjustableWidget(WIDGET_CRANE_DOWN, WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT),
        SAdjustableWidget(WIDGET_HELICOPTER_MAGNET_DOWN, WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT),
        SAdjustableWidget(WIDGET_MAGNET, WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT),
        SAdjustableWidget(WIDGET_ZOOM_IN, WIDGET_POSITION_VEHICLE_STEER_LEFT),
        SAdjustableWidget(WIDGET_VEHICLE_STEER_LEFT, WIDGET_POSITION_VEHICLE_STEER_LEFT),
        SAdjustableWidget(WIDGET_ZOOM_OUT, WIDGET_POSITION_VEHICLE_STEER_RIGHT),
        SAdjustableWidget(WIDGET_VEHICLE_STEER_RIGHT, WIDGET_POSITION_VEHICLE_STEER_RIGHT),
        SAdjustableWidget(WIDGET_HORN, WIDGET_POSITION_HORN),
        SAdjustableWidget(WIDGET_CAM_TOGGLE, WIDGET_POSITION_CAM_TOGGLE),
        SAdjustableWidget(WIDGET_VEHICLE_SHOOT_LEFT, WIDGET_POSITION_VEHICLE_SHOOT_LEFT),
        SAdjustableWidget(WIDGET_VEHICLE_TURRET_LEFT, WIDGET_POSITION_VEHICLE_SHOOT_LEFT),
        SAdjustableWidget(WIDGET_VEHICLE_SHOOT_RIGHT, WIDGET_POSITION_VEHICLE_SHOOT_RIGHT),
        SAdjustableWidget(WIDGET_VEHICLE_TURRET_RIGHT, WIDGET_POSITION_VEHICLE_SHOOT_RIGHT),
        SAdjustableWidget(WIDGET_CAR_SHOOT, WIDGET_POSITION_CAR_SHOOT),
        SAdjustableWidget(WIDGET_AUTO_HYDRAULICS, WIDGET_POSITION_CAR_SHOOT),
        SAdjustableWidget(WIDGET_HYDRAULICS, WIDGET_POSITION_HYDRAULICS),
        SAdjustableWidget(WIDGET_ROCKET, WIDGET_POSITION_CAR_SHOOT),
        SAdjustableWidget(WIDGET_NITRO, WIDGET_POSITION_CAR_SHOOT),
        SAdjustableWidget(WIDGET_CRANE_UP, WIDGET_POSITION_CAR_SHOOT),
        SAdjustableWidget(WIDGET_HELICOPTER_MAGNET_UP, WIDGET_POSITION_CAR_SHOOT),
        SAdjustableWidget(WIDGET_BUTTON_SWIM, WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM),
        SAdjustableWidget(WIDGET_BUTTON_SPRINT, WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM),
        SAdjustableWidget(WIDGET_PHONE, WIDGET_POSITION_PHONE),
        SAdjustableWidget(WIDGET_GIFT, WIDGET_POSITION_PHONE),
        SAdjustableWidget(WIDGET_KISS, WIDGET_POSITION_PHONE),
    };

    for (int ndx = 0; ndx < (int)(sizeof(AdjustableWidgets) / sizeof(AdjustableWidgets[0])); ndx++)
    {
        if (m_pWidgets[AdjustableWidgets[ndx].m_WidgetID])
        {
            m_pWidgets[AdjustableWidgets[ndx].m_WidgetID]->SetOriginAndScale(
                m_WidgetPosition[AdjustableWidgets[ndx].m_PositionID].m_fOriginX,
                m_WidgetPosition[AdjustableWidgets[ndx].m_PositionID].m_fOriginY,
                m_WidgetPosition[AdjustableWidgets[ndx].m_PositionID].m_fScaleX,
                m_WidgetPosition[AdjustableWidgets[ndx].m_PositionID].m_fScaleY);
        }
    }
}

void CTouchInterface::DeleteAll()
{
    for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
    {
        if (m_pWidgets[ndx])
        {
            delete m_pWidgets[ndx];
            m_pWidgets[ndx] = NULL;
        }
    }
}

void CTouchInterface::Clear()
{
    CWidget::UpdateTiming();

    for (unsigned int ndx = 0; ndx < (unsigned int)m_nMaxTouches; ndx++)
    {
        bool invalidDelta = false;

        int x = 0;
        int y = 0;
        invalidDelta = LIB_PointerGetButton(ndx, 0) == OSPS_ButtonPressed;
        LIB_PointerGetCoordinates(ndx, &x, &y, NULL);
        CVector2D curPos((float)x, (float)y);
        if ((m_vecCachedPos[ndx].x != 0.0f || m_vecCachedPos[ndx].y != 0.0f) &&
            (curPos.x != 0.0f || curPos.y != 0.0f) && !invalidDelta)
            m_vecCachedDelta[ndx] = curPos - m_vecCachedPos[ndx];
        else
        {
            m_vecCachedDelta[ndx].x = 0.0f;
            m_vecCachedDelta[ndx].y = 0.0f;
        }
        m_vecCachedPos[ndx] = curPos;
    }

    for (int ndxTouch = 0; ndxTouch < m_nMaxTouches; ndxTouch++)
    {
        CWidget::SetReleasedWidget(ndxTouch, NULL);
        CWidget::SetSwipedWidget(ndxTouch, NULL);

        if (!IsTouchDown(ndxTouch) && m_bTouchDown[ndxTouch])
        {
            for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
            {
                if (m_pWidgets[ndx] && m_pWidgets[ndx]->m_bEnabled &&
                    m_pWidgets[ndx] == CWidget::GetInitialTouchWidget(ndxTouch) &&
                    (m_pWidgets[ndx]->CoordsAreInsideWidget(GetTouchPosition(ndxTouch), true) == true ||
                     m_pWidgets[ndx]->m_nFlags & WIDGET_FLAG_NOTIFY_ON_RELEASE))
                {
                    CWidget::SetReleasedWidget(ndxTouch, m_pWidgets[ndx]);
                    if (!(m_pWidgets[ndx]->m_nFlags & WIDGET_FLAG_INPUT_FALLS_THROUGH))
                        break;
                }
            }

            for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
            {
                if (m_pWidgets[ndx] && m_pWidgets[ndx]->m_bEnabled &&
                    m_pWidgets[ndx] == CWidget::GetInitialTouchWidget(ndxTouch))
                {
                    if (ABS(GetTouchPosition(ndxTouch).x - CWidget::GetTouchAnchor(ndxTouch).x) >
                            CWidget::SWIPE_DISTANCE ||
                        ABS(GetTouchPosition(ndxTouch).y - CWidget::GetTouchAnchor(ndxTouch).y) >
                            CWidget::SWIPE_DISTANCE)
                    {
                        CWidget::SetSwipedWidget(ndxTouch, m_pWidgets[ndx]);
                        if (!(m_pWidgets[ndx]->m_nFlags & WIDGET_FLAG_INPUT_FALLS_THROUGH))
                            break;
                    }
                }
            }

#ifdef SAMP_BUILD
            CWidget *pReleasedInit = CWidget::GetInitialTouchWidget(ndxTouch);
            CWidget::SetInitialTouchWidget(ndxTouch, NULL);
            m_bTouchDown[ndxTouch] = false;
            if (pReleasedInit && pReleasedInit->m_nTouchIndex == ndxTouch)
            {
                for (int other = 0; other < m_nMaxTouches; other++)
                {
                    if (other != ndxTouch && m_bTouchDown[other] &&
                        CWidget::GetInitialTouchWidget(other) == pReleasedInit)
                    {
                        pReleasedInit->m_nTouchIndex = other;
                        break;
                    }
                }
            }
#else
            CWidget::SetInitialTouchWidget(ndxTouch, NULL);
            m_bTouchDown[ndxTouch] = false;
#endif
        }
    }

    for (int ndxTouch = 0; ndxTouch < m_nMaxTouches; ndxTouch++)
    {
        if (IsTouchDown(ndxTouch) && !m_bTouchDown[ndxTouch])
        {
            CWidget *pTouchedWidget = NULL;
            CWidget::SetTouchAnchor(ndxTouch, GetTouchPosition(ndxTouch));

            for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
            {
                if (m_pWidgets[ndx] && m_pWidgets[ndx]->m_bEnabled &&
                    m_pWidgets[ndx]->CoordsAreInsideWidget(GetTouchPosition(ndxTouch), false) == true)
                {
                    pTouchedWidget = m_pWidgets[ndx];
                    CWidget::SetInitialTouchWidget(ndxTouch, pTouchedWidget);
                    if (!(m_pWidgets[ndx]->m_nFlags & WIDGET_FLAG_INPUT_FALLS_THROUGH))
                        break;
                }
            }

            if (pTouchedWidget == NULL || pTouchedWidget->IsButton() == false)
            {
                float fClosestDistanceSq = 99999.9f;

                for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
                {
                    if (m_pWidgets[ndx] && m_pWidgets[ndx]->m_bEnabled && m_pWidgets[ndx]->IsButton() == true &&
                        m_pWidgets[ndx]->CoordsAreInsideWidget(GetTouchPosition(ndxTouch), true) == true)
                    {
                        CVector2D vecDistancToOrigin =
                            GetTouchPosition(ndxTouch) - m_pWidgets[ndx]->GetScreenRect().GetCenter();
                        if (vecDistancToOrigin.MagnitudeSqr() < fClosestDistanceSq)
                        {
                            CWidget::SetInitialTouchWidget(ndxTouch, m_pWidgets[ndx]);
                            fClosestDistanceSq = vecDistancToOrigin.MagnitudeSqr();
                        }
                    }
                }
            }

            m_bTouchDown[ndxTouch] = true;
        }
    }

#ifdef SAMP_BUILD
    // Track pinch-zoom strictly by counting active fingers on the same widget across all slots
    // (fixes 3+ finger claw play where slot 0 is Move and slots 1..N are Look/Shoot/Sprint).
    if (m_bPinchZoom)
    {
        int nPinchCount = 0;
        CWidget *pCurPinch = CWidget::m_pPinchZoomWidget;
        if (pCurPinch)
        {
            for (int t = 0; t < m_nMaxTouches; t++)
            {
                if (m_bTouchDown[t] && CWidget::GetInitialTouchWidget(t) == pCurPinch)
                    nPinchCount++;
            }
        }
        if (nPinchCount != 2)
        {
            CWidget::SetPinchZoomWidget(NULL);
            m_bPinchZoom = false;
        }
    }
    if (!m_bPinchZoom && GetNumTouches() >= 2)
    {
        for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
        {
            CWidget *w = m_pWidgets[ndx];
            if (!w || !w->m_bEnabled)
                continue;
            int nOnWidget = 0;
            for (int t = 0; t < m_nMaxTouches; t++)
            {
                if (m_bTouchDown[t] && CWidget::GetInitialTouchWidget(t) == w)
                    nOnWidget++;
            }
            if (nOnWidget == 2)
            {
                // In SA-MP PvP, never let two stray fingers on WIDGET_LOOK freeze camera
                // rotation unless the player is actually zoomed in 1st-person scope/camera.
                if (ndx == WIDGET_LOOK && !TheCamera.Using1stPersonWeaponMode())
                    continue;
                CWidget::SetPinchZoomWidget(w);
                m_bPinchZoom = (CWidget::m_pPinchZoomWidget != NULL);
                if (!(w->m_nFlags & WIDGET_FLAG_INPUT_FALLS_THROUGH))
                    break;
            }
        }
    }
#else
    if (GetNumTouches() < 2)
    {
        CWidget::SetPinchZoomWidget(NULL);
        m_bPinchZoom = false;
    }
    else if (GetNumTouches() >= 2 && !m_bPinchZoom)
    {
        for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
        {
            if (m_pWidgets[ndx] && m_pWidgets[ndx]->m_bEnabled &&
                m_pWidgets[ndx]->CoordsAreInsideWidget(GetTouchPosition(0), false) &&
                m_pWidgets[ndx]->CoordsAreInsideWidget(GetTouchPosition(1), false) == true)
            {
                CWidget::SetPinchZoomWidget(m_pWidgets[ndx]);
                if (!(m_pWidgets[ndx]->m_nFlags & WIDGET_FLAG_INPUT_FALLS_THROUGH))
                    break;
            }
        }
        m_bPinchZoom = true;
    }
#endif

    for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
    {
        if (m_pWidgets[ndx])
            m_pWidgets[ndx]->DecrementFrameCount();
    }
}

void CTouchInterface::Update()
{
    SetupSteeringMode();

    if (CPad::GetPad(0)->DisablePlayerControls)
    {
        for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
        {
            if (m_pWidgets[ndx] && !(m_pWidgets[ndx]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
                m_pWidgets[ndx]->SetEnabled(false);
        }
    }

    for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
    {
        if (m_pWidgets[ndx])
            m_pWidgets[ndx]->Update();
    }

    CTapEffect::UpdateAll();
    CHoldEffect::UpdateAll();
}

void CTouchInterface::DrawAll(bool bAfterFade)
{
    if (CWeapon::ms_bTakePhoto || gMobileMenu.IsActive())
        return;

    for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
    {
        if (m_pWidgets[ndx])
        {
#ifdef GTASA_WINDOWS
            // PC build uses keyboard/mouse exclusively: only draw non-touch HUD widgets
            if (ndx != WIDGET_RADAR && ndx != WIDGET_PLAYER_INFO && ndx != WIDGET_HELP_TEXT &&
                ndx != WIDGET_MISSION_TIMERS && ndx != WIDGET_VITAL_STATS && ndx != WIDGET_SAVE_NOTIFICATION)
                continue;
#endif
            CHID::SetInstanceIndex(0);
            bool bReplaces = CHID::Replaces(m_pWidgets[ndx]->GetHIDMapping());
            if (!bReplaces)
            {
                CHID::SetInstanceIndex(1);
                bReplaces = CHID::Replaces(m_pWidgets[ndx]->GetHIDMapping());
                CHID::SetInstanceIndex(0);
            }
            if (!bReplaces || (m_pWidgets[ndx]->m_nFlags & WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID))
            {
                bool bDrawLate = (m_pWidgets[ndx]->m_nFlags & WIDGET_FLAG_DRAW_AFTER_FADE) != 0;
                if (bDrawLate == bAfterFade)
                    m_pWidgets[ndx]->Draw();
                m_pWidgets[ndx]->m_bCachedEnabled = m_pWidgets[ndx]->m_bEnabled;
            }
        }
    }

#ifndef GTASA_WINDOWS
    if (!bAfterFade)
    {
        CTapEffect::DrawAll();
        CHoldEffect::DrawAll();
    }
#endif

    CWidget::DrawTitleSafeArea();
}

void CTouchInterface::VisualizeAll(bool bShowDisabled)
{
    for (int ndx = NUM_WIDGETS - 1; ndx >= 0; ndx--)
    {
        if (m_pWidgets[ndx] && (m_pWidgets[ndx]->m_bEnabled || bShowDisabled == true))
            m_pWidgets[ndx]->Visualize();
    }
}

bool CTouchInterface::IsTouched(CTouchInterface::WidgetIDs WidgetID, CVector2D *pVecOut, int nFrameCount)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            if (nFrameCount > 0)
            {
                m_pWidgets[WidgetID]->SetEnabled(true);
                m_pWidgets[WidgetID]->m_nFrameCount = CMaths::Max(nFrameCount, m_pWidgets[WidgetID]->m_nFrameCount);
            }

            return m_pWidgets[WidgetID]->IsTouched(pVecOut);
        }
    }

    return false;
}

bool CTouchInterface::IsReleased(CTouchInterface::WidgetIDs WidgetID, CVector2D *pVecOut, int nFrameCount)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            if (nFrameCount > 0)
            {
                m_pWidgets[WidgetID]->SetEnabled(true);
                m_pWidgets[WidgetID]->m_nFrameCount = CMaths::Max(nFrameCount, m_pWidgets[WidgetID]->m_nFrameCount);
            }

            return m_pWidgets[WidgetID]->IsReleased(pVecOut);
        }
    }

    return false;
}

bool CTouchInterface::IsPinchZooming(CTouchInterface::WidgetIDs WidgetID, CVector2D *pVecOut, int nFrameCount)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            if (nFrameCount > 0)
            {
                m_pWidgets[WidgetID]->SetEnabled(true);
                m_pWidgets[WidgetID]->m_nFrameCount = CMaths::Max(nFrameCount, m_pWidgets[WidgetID]->m_nFrameCount);
            }

            return m_pWidgets[WidgetID]->IsPinchZooming(pVecOut);
        }
    }

    return false;
}

bool CTouchInterface::IsSwipedLeft(CTouchInterface::WidgetIDs WidgetID, int nFrameCount)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            if (nFrameCount > 0)
            {
                m_pWidgets[WidgetID]->SetEnabled(true);
                m_pWidgets[WidgetID]->m_nFrameCount = CMaths::Max(nFrameCount, m_pWidgets[WidgetID]->m_nFrameCount);
            }

            return m_pWidgets[WidgetID]->IsSwipedLeft();
        }
    }

    return false;
}

bool CTouchInterface::IsSwipedRight(CTouchInterface::WidgetIDs WidgetID, int nFrameCount)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            if (nFrameCount > 0)
            {
                m_pWidgets[WidgetID]->SetEnabled(true);
                m_pWidgets[WidgetID]->m_nFrameCount = CMaths::Max(nFrameCount, m_pWidgets[WidgetID]->m_nFrameCount);
            }

            return m_pWidgets[WidgetID]->IsSwipedRight();
        }
    }

    return false;
}

bool CTouchInterface::IsSwipedUp(CTouchInterface::WidgetIDs WidgetID, int nFrameCount)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            if (nFrameCount > 0)
            {
                m_pWidgets[WidgetID]->SetEnabled(true);
                m_pWidgets[WidgetID]->m_nFrameCount = CMaths::Max(nFrameCount, m_pWidgets[WidgetID]->m_nFrameCount);
            }

            return m_pWidgets[WidgetID]->IsSwipedUp();
        }
    }

    return false;
}

bool CTouchInterface::IsHeldDown(CTouchInterface::WidgetIDs WidgetID, int nFrameCount)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            if (nFrameCount > 0)
            {
                m_pWidgets[WidgetID]->SetEnabled(true);
                m_pWidgets[WidgetID]->m_nFrameCount = CMaths::Max(nFrameCount, m_pWidgets[WidgetID]->m_nFrameCount);
            }

            return m_pWidgets[WidgetID]->IsHeldDown();
        }
    }

    return false;
}

bool CTouchInterface::IsSwipedDown(CTouchInterface::WidgetIDs WidgetID, int nFrameCount)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            if (nFrameCount > 0)
            {
                m_pWidgets[WidgetID]->SetEnabled(true);
                m_pWidgets[WidgetID]->m_nFrameCount = CMaths::Max(nFrameCount, m_pWidgets[WidgetID]->m_nFrameCount);
            }

            return m_pWidgets[WidgetID]->IsSwipedDown();
        }
    }

    return false;
}

void CTouchInterface::ClearTapHistory(CTouchInterface::WidgetIDs WidgetID)
{
    if (m_pWidgets[WidgetID])
        m_pWidgets[WidgetID]->ClearTapHistory();
}

void CTouchInterface::DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha)
{
    if (pszCharacters == NULL)
        return;

    if (CFont::RenderState.Colour.red == 0 && CFont::RenderState.Colour.green == 0 &&
        CFont::RenderState.Colour.blue == 0)
        return;

    char szWidget[256];
    szWidget[0] = '\0';
    const char *pszStart = strstr(pszCharacters, "widget");
    if (pszStart)
    {
        const char *pszEnd = strchr(pszStart, '~');
        if (pszEnd)
        {
            strncpy(szWidget, pszStart, pszEnd - pszStart);
            szWidget[pszEnd - pszStart] = '\0';
        }
    }

    if (strlen(szWidget) == 0)
        return;

    if (strcasecmp(szWidget, "widget_explicit_bicycle") == 0)
        CWidgetButton::DrawHelpIconExplicit(HID_MAPPING_ENTER_CAR, "hud_bicycle", fX, fY, fHeight, nAlpha);
    else if (strcasecmp(szWidget, "widget_explicit_extinguisher") == 0)
        CWidgetButton::DrawHelpIconExplicit(HID_MAPPING_ATTACK, "hud_extinguisher", fX, fY, fHeight, nAlpha);
    else if (strcasecmp(szWidget, "widget_explicit_punch") == 0)
        CWidgetButton::DrawHelpIconExplicit(HID_MAPPING_ATTACK, "punch", fX, fY, fHeight, nAlpha);
    else if (strcasecmp(szWidget, "widget_explicit_throw") == 0)
        CWidgetButton::DrawHelpIconExplicit(HID_MAPPING_ATTACK, "hud_throw", fX, fY, fHeight, nAlpha);
    else if (strcasecmp(szWidget, "widget_explicit_detonator") == 0)
        CWidgetButton::DrawHelpIconExplicit(HID_MAPPING_ATTACK, "hud_detonator", fX, fY, fHeight, nAlpha);
    else if (strcasecmp(szWidget, "widget_explicit_shoot") == 0)
        CWidgetButton::DrawHelpIconExplicit(HID_MAPPING_ATTACK, "shoot", fX, fY, fHeight, nAlpha);
    else if (strcasecmp(szWidget, "widget_explicit_NVG") == 0)
        CWidgetButton::DrawHelpIconExplicit(HID_MAPPING_ATTACK, "goggles", fX, fY, fHeight, nAlpha);
    else if (strcasecmp(szWidget, "widget_explicit_prev_weapon") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_PREV_WEAPON, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_next_weapon") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_NEXT_WEAPON, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_look_back_keyboard") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_VEHICLE_LOOK_BACK, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_flight_ascend") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_FLIGHT_ASCEND, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_flight_descend") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_FLIGHT_DESCEND, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_flight_primary_attack") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_FLIGHT_PRIMARY_ATTACK, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_flight_secondary_attack") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_FLIGHT_SECONDARY_ATTACK, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_camera_zoom_in") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_CAMERA_CLOSER, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_camera_zoom_out") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_CAMERA_FARTHER, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_bunny_hop") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_BUNNY_HOP, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_accept") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_ACCEPT, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_look_x") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_LOOK_X, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_move_x") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_PED_MOVE_X, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_take_cover_left") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_TAKE_COVER_LEFT, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_take_cover_right") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_TAKE_COVER_RIGHT, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_alt_attack") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_ALT_ATTACK, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_toggle_landing_gear") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_TOGGLE_LANDING_GEAR, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_jump") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_JUMP, fX, fY, fHeight, nAlpha, false);
    else if (strcasecmp(szWidget, "widget_explicit_crouch") == 0)
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_CROUCH, fX, fY, fHeight, nAlpha, false);
    else
    {
        CTouchInterface::WidgetIDs WidgetID;

        if (strcasecmp(szWidget, "widget_camera") == 0)
            WidgetID = WIDGET_CAM_TOGGLE;
        else if (strcasecmp(szWidget, "widget_ped_move") == 0)
            WidgetID = WIDGET_PED_MOVE;
        else if (strcasecmp(szWidget, "widget_ped_move_left") == 0)
            WidgetID = WIDGET_PED_MOVE;
        else if (strcasecmp(szWidget, "widget_ped_move_right") == 0)
            WidgetID = WIDGET_PED_MOVE;
        else if (strcasecmp(szWidget, "widget_ped_move_up") == 0)
            WidgetID = WIDGET_PED_MOVE;
        else if (strcasecmp(szWidget, "widget_ped_move_down") == 0)
            WidgetID = WIDGET_PED_MOVE;
        else if (strcasecmp(szWidget, "widget_enter_car") == 0)
            WidgetID = WIDGET_ENTER_CAR;
        else if (strcasecmp(szWidget, "widget_brake") == 0)
            WidgetID = WIDGET_BRAKE;
        else if (strcasecmp(szWidget, "widget_swipe_radio_up") == 0)
            WidgetID = WIDGET_SWIPE_RADIO;
        else if (strcasecmp(szWidget, "widget_swipe_radio_down") == 0)
            WidgetID = WIDGET_SWIPE_RADIO;
        else if (strcasecmp(szWidget, "widget_phone") == 0)
            WidgetID = WIDGET_PHONE;
        else if (strcasecmp(szWidget, "widget_gift") == 0)
            WidgetID = WIDGET_GIFT;
        else if (strcasecmp(szWidget, "widget_kiss") == 0)
            WidgetID = WIDGET_KISS;
        else if (strcasecmp(szWidget, "widget_attack") == 0)
            WidgetID = WIDGET_ATTACK;
        else if (strcasecmp(szWidget, "widget_swap_weapons") == 0)
            WidgetID = WIDGET_SWAP_WEAPONS;
        else if (strcasecmp(szWidget, "widget_player_info") == 0)
            WidgetID = WIDGET_PLAYER_INFO;
        else if (strcasecmp(szWidget, "widget_gang_follow") == 0)
            WidgetID = WIDGET_GANG_FOLLOW;
        else if (strcasecmp(szWidget, "widget_look_left") == 0)
            WidgetID = WIDGET_LOOK;
        else if (strcasecmp(szWidget, "widget_look_right") == 0)
            WidgetID = WIDGET_LOOK;
        else if (strcasecmp(szWidget, "widget_gang_recruit") == 0)
            WidgetID = WIDGET_GANG_RECRUIT;
        else if (strcasecmp(szWidget, "widget_gang_hold") == 0)
            WidgetID = WIDGET_GANG_HOLD_POSITION;
        else if (strcasecmp(szWidget, "widget_reply_yes") == 0)
            WidgetID = WIDGET_POSITIVE;
        else if (strcasecmp(szWidget, "widget_reply_no") == 0)
            WidgetID = WIDGET_NEGATIVE;
        else if (strcasecmp(szWidget, "widget_black_jack_hit") == 0)
            WidgetID = WIDGET_BLACK_JACK_HIT;
        else if (strcasecmp(szWidget, "widget_black_jack_stand") == 0)
            WidgetID = WIDGET_BLACK_JACK_STAND;
        else if (strcasecmp(szWidget, "widget_black_jack_double") == 0)
            WidgetID = WIDGET_BLACK_JACK_DOUBLE;
        else if (strcasecmp(szWidget, "widget_black_jack_split") == 0)
            WidgetID = WIDGET_BLACK_JACK_SPLIT;
        else if (strcasecmp(szWidget, "widget_mission_start") == 0)
            WidgetID = WIDGET_MISSION_START;
        else if (strcasecmp(szWidget, "widget_mission_cancel") == 0)
            WidgetID = WIDGET_MISSION_CANCEL;
        else if (strcasecmp(szWidget, "widget_mission_start_vigilante") == 0)
            WidgetID = WIDGET_MISSION_START_VIGILANTE;
        else if (strcasecmp(szWidget, "widget_mission_cancel_vigilante") == 0)
            WidgetID = WIDGET_MISSION_CANCEL_VIGILANTE;
        else if (strcasecmp(szWidget, "widget_minigame_start") == 0)
            WidgetID = WIDGET_MINIGAME_START;
        else if (strcasecmp(szWidget, "widget_minigame_cancel") == 0)
            WidgetID = WIDGET_MINIGAME_CANCEL;
        else if (strcasecmp(szWidget, "widget_skip_cutscene") == 0)
            WidgetID = WIDGET_SKIP_CUTSCENE;
        else if (strcasecmp(szWidget, "widget_gambling_continue") == 0)
            WidgetID = WIDGET_GAMBLING_CONTINUE;
        else if (strcasecmp(szWidget, "widget_gambling_quit") == 0)
            WidgetID = WIDGET_GAMBLING_QUIT;
        else if (strcasecmp(szWidget, "widget_enter_targeting") == 0)
            WidgetID = WIDGET_ENTER_TARGETING;
        else if (strcasecmp(szWidget, "widget_zoom_in") == 0)
            WidgetID = WIDGET_ZOOM_IN;
        else if (strcasecmp(szWidget, "widget_zoom_out") == 0)
            WidgetID = WIDGET_ZOOM_OUT;
        else if (strcasecmp(szWidget, "widget_crane_up") == 0)
            WidgetID = WIDGET_CRANE_UP;
        else if (strcasecmp(szWidget, "widget_crane_down") == 0)
            WidgetID = WIDGET_CRANE_DOWN;
        else if (strcasecmp(szWidget, "widget_helicopter_magnet_up") == 0)
            WidgetID = WIDGET_HELICOPTER_MAGNET_UP;
        else if (strcasecmp(szWidget, "widget_helicopter_magnet_down") == 0)
            WidgetID = WIDGET_HELICOPTER_MAGNET_DOWN;
        else if (strcasecmp(szWidget, "widget_vc_shoot") == 0)
            WidgetID = WIDGET_VC_SHOOT;
        else if (strcasecmp(szWidget, "widget_purchase") == 0)
            WidgetID = WIDGET_PURCHASE;
        else if (strcasecmp(szWidget, "widget_race_left") == 0)
            WidgetID = WIDGET_RACE_LEFT;
        else if (strcasecmp(szWidget, "widget_race_right") == 0)
            WidgetID = WIDGET_RACE_RIGHT;
        else if (strcasecmp(szWidget, "widget_store_buy") == 0)
            WidgetID = WIDGET_STORE_BUY;
        else if (strcasecmp(szWidget, "widget_roulette_up") == 0)
            WidgetID = WIDGET_ROULETTE_UP;
        else if (strcasecmp(szWidget, "widget_roulette_down") == 0)
            WidgetID = WIDGET_ROULETTE_DOWN;
        else if (strcasecmp(szWidget, "widget_roulette_left") == 0)
            WidgetID = WIDGET_ROULETTE_LEFT;
        else if (strcasecmp(szWidget, "widget_roulette_right") == 0)
            WidgetID = WIDGET_ROULETTE_RIGHT;
        else if (strcasecmp(szWidget, "widget_place_bet") == 0)
            WidgetID = WIDGET_PLACE_BET;
        else if (strcasecmp(szWidget, "widget_remove_bet") == 0)
            WidgetID = WIDGET_REMOVE_BET;
        else if (strcasecmp(szWidget, "widget_store_accept") == 0)
            WidgetID = WIDGET_STORE_ACCEPT;
        else if (strcasecmp(szWidget, "widget_store_cancel") == 0)
            WidgetID = WIDGET_STORE_CANCEL;
        else if (strcasecmp(szWidget, "widget_store_back") == 0)
            WidgetID = WIDGET_STORE_BACK;
        else if (strcasecmp(szWidget, "widget_button_dive") == 0)
            WidgetID = WIDGET_BUTTON_DIVE;
        else if (strcasecmp(szWidget, "widget_grab") == 0)
            WidgetID = WIDGET_GRAB;
        else if (strcasecmp(szWidget, "widget_vehicle_bomb") == 0)
            WidgetID = WIDGET_VEHICLE_BOMB;
        else if (strcasecmp(szWidget, "widget_nitro") == 0)
            WidgetID = WIDGET_NITRO;
        else if (strcasecmp(szWidget, "widget_magnet") == 0)
            WidgetID = WIDGET_MAGNET;
        else if (strcasecmp(szWidget, "widget_drop_item") == 0)
            WidgetID = WIDGET_DROP_ITEM;
        else if (strcasecmp(szWidget, "widget_drop_crane") == 0)
            WidgetID = WIDGET_DROP_CRANE;
        else if (strcasecmp(szWidget, "widget_vehicle_shoot_left") == 0)
            WidgetID = WIDGET_VEHICLE_SHOOT_LEFT;
        else if (strcasecmp(szWidget, "widget_vehicle_shoot_right") == 0)
            WidgetID = WIDGET_VEHICLE_SHOOT_RIGHT;
        else if (strcasecmp(szWidget, "widget_vehicle_turret_left") == 0)
            WidgetID = WIDGET_VEHICLE_TURRET_LEFT;
        else if (strcasecmp(szWidget, "widget_vehicle_turret_right") == 0)
            WidgetID = WIDGET_VEHICLE_TURRET_RIGHT;
        else if (strcasecmp(szWidget, "widget_horn") == 0)
            WidgetID = WIDGET_HORN;
        else if (strcasecmp(szWidget, "widget_stinger") == 0)
            WidgetID = WIDGET_STINGER;
        else if (strcasecmp(szWidget, "widget_rocket") == 0)
            WidgetID = WIDGET_ROCKET;
        else if (strcasecmp(szWidget, "widget_basketball_shoot") == 0)
            WidgetID = WIDGET_BASKETBALL_SHOOT;
        else if (strcasecmp(szWidget, "widget_arcade_button") == 0)
            WidgetID = WIDGET_ARCADE_BUTTON;
        else if (strcasecmp(szWidget, "widget_arcade_power_off") == 0)
            WidgetID = WIDGET_ARCADE_POWER_OFF;
        else if (strcasecmp(szWidget, "widget_arcade_reset") == 0)
            WidgetID = WIDGET_ARCADE_RESET;
        else if (strcasecmp(szWidget, "widget_arcade_joystick") == 0)
            WidgetID = WIDGET_ARCADE_JOYSTICK;
        else if (strcasecmp(szWidget, "widget_train_next_station") == 0)
            WidgetID = WIDGET_TRAIN_NEXT_STATION;
        else if (strcasecmp(szWidget, "widget_tap_meter_button") == 0)
            WidgetID = WIDGET_TAP_METER_BUTTON;
        else if (strcasecmp(szWidget, "widget_handbrake") == 0)
            WidgetID = WIDGET_HANDBRAKE;
        else if (strcasecmp(szWidget, "widget_auto_hydraulics") == 0)
            WidgetID = WIDGET_AUTO_HYDRAULICS;
        else if (strcasecmp(szWidget, "widget_radar") == 0)
            WidgetID = WIDGET_RADAR;
        else if (strcasecmp(szWidget, "widget_rhythm_exit") == 0)
            WidgetID = WIDGET_RHYTHM_EXIT;
        else if (strcasecmp(szWidget, "widget_air_gun") == 0)
            WidgetID = WIDGET_AIR_GUN;
        else if (strcasecmp(szWidget, "widget_school_left") == 0)
            WidgetID = WIDGET_SCHOOL_LEFT;
        else if (strcasecmp(szWidget, "widget_school_right") == 0)
            WidgetID = WIDGET_SCHOOL_RIGHT;
        else if (strcasecmp(szWidget, "widget_hydraulics") == 0)
            WidgetID = WIDGET_HYDRAULICS;
        else if (strcasecmp(szWidget, "widget_gym_easier") == 0)
            WidgetID = WIDGET_GYM_EASIER;
        else if (strcasecmp(szWidget, "widget_gym_harder") == 0)
            WidgetID = WIDGET_GYM_HARDER;
        else if (strcasecmp(szWidget, "widget_school_continue") == 0)
            WidgetID = WIDGET_SCHOOL_CONTINUE;
        else if (strcasecmp(szWidget, "widget_school_exit") == 0)
            WidgetID = WIDGET_SCHOOL_EXIT;
        else if (strcasecmp(szWidget, "widget_itb_exit") == 0)
            WidgetID = WIDGET_ITB_EXIT;
        else if (strcasecmp(szWidget, "widget_video_poker_exit") == 0)
            WidgetID = WIDGET_VIDEO_POKER_EXIT;
        else if (strcasecmp(szWidget, "widget_thumb_circle") == 0)
            WidgetID = WIDGET_THUMB_CIRCLE;
        else if (strcasecmp(szWidget, "widget_accelerate") == 0)
            WidgetID = MobileSettings::Get(MS_TouchLayout) == MobileSettings::TL_ADAPTED ? WIDGET_DRIVE_HYBRID
                                                                                         : WIDGET_ACCELERATE;
        else if (strcasecmp(szWidget, "widget_button_swim") == 0)
            WidgetID =
                MobileSettings::Get(MS_TouchLayout) == MobileSettings::TL_ADAPTED ? WIDGET_SPRINT : WIDGET_BUTTON_SWIM;
        else if (strcasecmp(szWidget, "widget_sprint") == 0)
            WidgetID = MobileSettings::Get(MS_TouchLayout) == MobileSettings::TL_ADAPTED ? WIDGET_SPRINT
                                                                                         : WIDGET_BUTTON_SPRINT;
        else if (strcasecmp(szWidget, "widget_vehicle_steer_left") == 0)
            WidgetID = m_pWidgets[WIDGET_VEHICLE_STEER_LEFT] == NULL ? WIDGET_PED_MOVE : WIDGET_VEHICLE_STEER_LEFT;
        else if (strcasecmp(szWidget, "widget_vehicle_steer_right") == 0)
            WidgetID = m_pWidgets[WIDGET_VEHICLE_STEER_RIGHT] == NULL ? WIDGET_PED_MOVE : WIDGET_VEHICLE_STEER_RIGHT;
        else
            return;

        if (m_pWidgets[WidgetID])
            m_pWidgets[WidgetID]->DrawHelpIcon(szWidget, fX, fY, fHeight, nAlpha);
    }
}

bool CTouchInterface::IsDoubleTapped(CTouchInterface::WidgetIDs WidgetID, bool bShowEffects, int nFrameCount)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            if (nFrameCount > 0)
            {
                m_pWidgets[WidgetID]->SetEnabled(true);
                m_pWidgets[WidgetID]->m_nFrameCount = CMaths::Max(nFrameCount, m_pWidgets[WidgetID]->m_nFrameCount);
            }

            bool bReturn = m_pWidgets[WidgetID]->IsDoubleTapped();

            if (bReturn == true && bShowEffects == true && !CHID::Implements(m_pWidgets[WidgetID]->GetHIDMapping()))
                new CTapEffect("hud_circle", GetTouchPosition(m_pWidgets[WidgetID]->GetTouchIndex()));

            return bReturn;
        }
    }

    return false;
}

float CTouchInterface::GetWidgetValue(CTouchInterface::WidgetIDs WidgetID)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            m_pWidgets[WidgetID]->SetEnabled(true);
            return m_pWidgets[WidgetID]->GetWidgetValue();
        }
    }

    return 0.0f;
}

void CTouchInterface::GetWidgetValue2(CTouchInterface::WidgetIDs WidgetID, float *pfValue0, float *pfValue1)
{
    // the widget test first: the line table's columns (28, then 7) fit `if ( m_pWidgets[WidgetID] && pfValue0 && ...`
    if (m_pWidgets[WidgetID] && pfValue0 && pfValue1)
    {
        if (CPad::GetPad(0)->DisablePlayerControls &&
            !(m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            *pfValue0 = 0.0f;
            *pfValue1 = 0.0f;
        }

        m_pWidgets[WidgetID]->SetEnabled(true);
        m_pWidgets[WidgetID]->GetWidgetValue2(pfValue0, pfValue1);
    }
}

void CTouchInterface::SetWidgetValue(CTouchInterface::WidgetIDs WidgetID, float fValue)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            m_pWidgets[WidgetID]->SetEnabled(true);
            m_pWidgets[WidgetID]->SetWidgetValue(fValue);
        }
    }
}

void CTouchInterface::SetWidgetValue2(CTouchInterface::WidgetIDs WidgetID, float fValue0, float fValue1)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            m_pWidgets[WidgetID]->SetEnabled(true);
            m_pWidgets[WidgetID]->SetWidgetValue2(fValue0, fValue1);
        }
    }
}

void CTouchInterface::SetWidgetValue3(CTouchInterface::WidgetIDs WidgetID, float fValue0, float fValue1, float fValue2)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            m_pWidgets[WidgetID]->SetEnabled(true);
            m_pWidgets[WidgetID]->SetWidgetValue3(fValue0, fValue1, fValue2);
        }
    }
}

void CTouchInterface::SetWidgetInfo(CTouchInterface::WidgetIDs WidgetID, char *pszText, float fValue, bool bTitle,
                                    bool bPercentage, bool bTime, bool bNumber, int nColor)
{
    if (m_pWidgets[WidgetID])
    {
        m_pWidgets[WidgetID]->SetEnabled(true);
        m_pWidgets[WidgetID]->SetWidgetInfo(pszText, fValue, bTitle, bPercentage, bTime, bNumber, nColor);
    }
}

void CTouchInterface::SetWidgetInfo2(CTouchInterface::WidgetIDs WidgetID, int nValue0, int nValue1, int nValue2,
                                     int nValue3, char *pszText0, char *pszText1)
{
    if (m_pWidgets[WidgetID])
    {
        m_pWidgets[WidgetID]->SetEnabled(true);
        m_pWidgets[WidgetID]->SetWidgetInfo2(nValue0, nValue1, nValue2, nValue3, pszText0, pszText1);
    }
}

void CTouchInterface::SetWidgetTexture(CTouchInterface::WidgetIDs WidgetID, char *pszTexture)
{
    if (m_pWidgets[WidgetID])
        m_pWidgets[WidgetID]->SetTexture(m_pWidgets[WidgetID]->GetSprite(), pszTexture, true);
}

void CTouchInterface::SetEquippedItem(CTouchInterface::WidgetIDs WidgetID, int nValue)
{
    if (m_pWidgets[WidgetID])
        m_pWidgets[WidgetID]->SetEquippedItem(nValue);
}

void CTouchInterface::SetSliderRange(CTouchInterface::WidgetIDs WidgetID, float fValue0, float fValue1)
{
    if (m_pWidgets[WidgetID])
    {
        if (CPad::GetPad(0)->DisablePlayerControls == 0 ||
            (m_pWidgets[WidgetID]->m_nFlags & WIDGET_FLAG_ENABLED_IN_CUTSCENE))
        {
            m_pWidgets[WidgetID]->SetEnabled(true);
            m_pWidgets[WidgetID]->SetSliderRange(fValue0, fValue1);
        }
    }
}

void CTouchInterface::AddWidgetFlag(CTouchInterface::WidgetIDs WidgetID, int nFlag)
{
    if (m_pWidgets[WidgetID])
        m_pWidgets[WidgetID]->m_nFlags |= nFlag;
}

void CTouchInterface::RemoveWidgetFlag(CTouchInterface::WidgetIDs WidgetID, int nFlag)
{
    if (m_pWidgets[WidgetID])
        m_pWidgets[WidgetID]->m_nFlags &= ~nFlag;
}

void CTouchInterface::AddButtonFlag(CTouchInterface::WidgetIDs WidgetID, int nFlag)
{
    if (m_pWidgets[WidgetID] && m_pWidgets[WidgetID]->IsButton() == true)
        ((CWidgetButton *)m_pWidgets[WidgetID])
            ->SetButtonFlags(((CWidgetButton *)m_pWidgets[WidgetID])->GetButtonFlags() | nFlag);
}

void CTouchInterface::RemoveButtonFlag(CTouchInterface::WidgetIDs WidgetID, int nFlag)
{
    if (m_pWidgets[WidgetID] && m_pWidgets[WidgetID]->IsButton() == true)
        ((CWidgetButton *)m_pWidgets[WidgetID])
            ->SetButtonFlags(((CWidgetButton *)m_pWidgets[WidgetID])->GetButtonFlags() & ~nFlag);
}

bool CTouchInterface::GetWidgetPosition(CTouchInterface::WidgetIDs WidgetID, float &fOriginX, float &fOriginY,
                                        float &fScaleX, float &fScaleY)
{
    if (m_pWidgets[WidgetID] == NULL)
        return false;

    fOriginX = m_pWidgets[WidgetID]->m_fOriginX;
    fOriginY = m_pWidgets[WidgetID]->m_fOriginY;
    fScaleX = m_pWidgets[WidgetID]->m_fScaleX;
    fScaleY = m_pWidgets[WidgetID]->m_fScaleY;
    return true;
}

void CTouchInterface::GetWidgetPosition(CTouchInterface::WidgetPositionIDs WidgetPositionID, float &fOriginX,
                                        float &fOriginY, float &fScaleX, float &fScaleY)
{
    fOriginX = m_WidgetPosition[WidgetPositionID].m_fOriginX;
    fOriginY = m_WidgetPosition[WidgetPositionID].m_fOriginY;
    fScaleX = m_WidgetPosition[WidgetPositionID].m_fScaleX;
    fScaleY = m_WidgetPosition[WidgetPositionID].m_fScaleY;
}

bool CTouchInterface::IsTouchDown(int nTouchIndex)
{
    OSPointerState state = LIB_PointerGetButton(nTouchIndex, 0);
    if (state == OSPS_ButtonPressed || state == OSPS_ButtonDown)
        return true;

    return false;
}

CVector2D CTouchInterface::GetTouchPosition(int nTouchIndex)
{
    return m_vecCachedPos[nTouchIndex];
}

CVector2D CTouchInterface::GetTouchDelta(int nTouchIndex)
{
    return m_vecCachedDelta[nTouchIndex];
}

int CTouchInterface::GetNumTouches()
{
    int nTouches = 0;

    for (int ndxTouch = 0; ndxTouch < m_nMaxTouches; ndxTouch++)
        nTouches += m_bTouchDown[ndxTouch];

    return nTouches;
}

void CTouchInterface::CreateListTextWidget(const char **pszEntries, int nNumEntries, CTouchInterface::WidgetIDs wId,
                                           bool bAlphabetize, bool bLocalize, bool bShowNumbers)
{
    if (m_pWidgets[wId])
    {
        delete m_pWidgets[wId];
        m_pWidgets[wId] = NULL;
    }
    float fWidth = wId != WIDGET_CAR_CHEATS ? 100.0f : 60.0f;
    WidgetPosition WidgetPos(320.0f, 220.0f, fWidth, 200.0f);
    m_pWidgets[wId] = new CWidgetListText(m_pszWidgetTextures[wId], WidgetPos, pszEntries, nNumEntries, bAlphabetize,
                                          bLocalize, bShowNumbers);
}

void CTouchInterface::CreateListTextWidget(const char **pszEntries, int nNumEntries, CTouchInterface::WidgetIDs wId,
                                           WidgetPosition &WidgetPos, bool bAlphabetize, bool bLocalize,
                                           bool bShowNumbers)
{
    if (m_pWidgets[wId])
    {
        delete m_pWidgets[wId];
        m_pWidgets[wId] = NULL;
    }
    m_pWidgets[wId] = new CWidgetListText(m_pszWidgetTextures[wId], WidgetPos, pszEntries, nNumEntries, bAlphabetize,
                                          bLocalize, bShowNumbers);
}

void CTouchInterface::CreateShopWidget(const char *pszTitle, const char **pszEntries, int nNumEntries,
                                       WidgetPosition &WidgetPos, bool bShowThumbs)
{
    if (m_pWidgets[WIDGET_SHOP])
    {
        delete m_pWidgets[WIDGET_SHOP];
        m_pWidgets[WIDGET_SHOP] = NULL;
    }
    m_pWidgets[WIDGET_SHOP] = new CWidgetListShop(pszTitle, m_pszWidgetTextures[WIDGET_SHOP], WidgetPos, pszEntries,
                                                  nNumEntries, bShowThumbs);
}

void CTouchInterface::CreateTapMeterWidget()
{
    DeleteWidget(WIDGET_TAP_METER);
    m_pWidgets[WIDGET_TAP_METER] =
        new CWidgetTapMeter(m_pszWidgetTextures[WIDGET_TAP_METER], m_WidgetPosition[WIDGET_POSITION_TAP_METER]);
}

void CTouchInterface::CreateThumbCircleWidget()
{
    DeleteWidget(WIDGET_THUMB_CIRCLE);
    m_pWidgets[WIDGET_THUMB_CIRCLE] = new CWidgetThumbCircle(m_pszWidgetTextures[WIDGET_THUMB_CIRCLE],
                                                             m_WidgetPosition[WIDGET_POSITION_THUMB_CIRCLE]);
}

void CTouchInterface::DeleteWidget(CTouchInterface::WidgetIDs WidgetID)
{
    if (m_pWidgets[WidgetID])
    {
        delete m_pWidgets[WidgetID];
        m_pWidgets[WidgetID] = NULL;
    }
}

TextureDatabaseRuntime *CTouchInterface::LoadTextureDB()
{
    TextureDatabaseRuntime *pMobileDB = TextureDatabaseRuntime::GetDatabase("mobile");
    TextureDatabaseRuntime::Register(pMobileDB);
    return pMobileDB;
}

void CTouchInterface::UnloadTextureDB(TextureDatabaseRuntime *pMobileDB)
{
    TextureDatabaseRuntime::Unregister(pMobileDB);
}

void CTouchInterface::LoadAllTextureDBs()
{
    TextureDatabaseRuntime *pMobileDB = TextureDatabaseRuntime::GetDatabase("mobile");

    TextureDatabaseRuntime::Register(pMobileDB);

    TextureDatabaseRuntime *pTXDDB = TextureDatabaseRuntime::GetDatabase("txd");

    TextureDatabaseRuntime::Register(pTXDDB);
}

void CTouchInterface::UnloadAllTextureDBs()
{
    TextureDatabaseRuntime *pMobileDB = TextureDatabaseRuntime::GetDatabase("mobile");

    TextureDatabaseRuntime::Unregister(pMobileDB);

    TextureDatabaseRuntime *pTXDDB = TextureDatabaseRuntime::GetDatabase("txd");

    TextureDatabaseRuntime::Unregister(pTXDDB);
}

void CTouchInterface::SetupLayoutObjects()
{
    DeleteWidget(WIDGET_ACCELERATE);
    DeleteWidget(WIDGET_BUTTON_CROUCH);
    DeleteWidget(WIDGET_BUTTON_SWIM);
    DeleteWidget(WIDGET_BUTTON_SPRINT);
    DeleteWidget(WIDGET_DRIVE_HYBRID);
    DeleteWidget(WIDGET_SPRINT);

    TextureDatabaseRuntime *pMobileDB = LoadTextureDB();

    switch (MobileSettings::Get(MS_TouchLayout))
    {
    case MobileSettings::TL_CLASSIC:
        m_pWidgets[WIDGET_ACCELERATE] = new CWidgetButton(
            m_pszWidgetTextures[WIDGET_ACCELERATE], m_WidgetPosition[WIDGET_POSITION_ACCELERATE],
            CWidgetButton::BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ALLLOW_SLIDING_TOUCH, HID_MAPPING_ACCELERATE);
        m_pWidgets[WIDGET_BUTTON_SWIM] = new CWidgetButtonSwim(
            m_pszWidgetTextures[WIDGET_BUTTON_SWIM], m_WidgetPosition[WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM]);
        m_pWidgets[WIDGET_BUTTON_SPRINT] = new CWidgetButtonSprint(
            m_pszWidgetTextures[WIDGET_BUTTON_SPRINT], m_WidgetPosition[WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM]);
        break;
    case MobileSettings::TL_ADAPTED:
        m_pWidgets[WIDGET_DRIVE_HYBRID] = new CWidgetRegionDriveHybrid(m_pszWidgetTextures[WIDGET_DRIVE_HYBRID],
                                                                       m_WidgetPosition[WIDGET_POSITION_DRIVE]);
        m_pWidgets[WIDGET_SPRINT] = new CWidgetRegionSprint(
            m_pszWidgetTextures[WIDGET_SPRINT], m_WidgetPosition[WIDGET_POSITION_SPRINT_AND_BASKETBALL_JUMP]);
        break;
    }

    UnloadTextureDB(pMobileDB);
}

void CTouchInterface::SetupSteeringMode()
{
    if (CPlayerPed *pPlayer = FindPlayerPed(-1))
    {
        int32 nSteeringMode = pPlayer->GetPadFromPlayer()->GetSteeringMode();
        if ((nSteeringMode == MobileSettings::SM_DIGITAL && m_pWidgets[WIDGET_VEHICLE_STEER_LEFT] == NULL) ||
            (nSteeringMode == MobileSettings::SM_ANALOG && m_pWidgets[WIDGET_VEHICLE_STEER_ANALOG] == NULL) ||
            (nSteeringMode == MobileSettings::SM_FLICK && m_pWidgets[WIDGET_VEHICLE_FLICK] == NULL))
        {
            TextureDatabaseRuntime *pMobileDB = LoadTextureDB();

            DeleteWidget(WIDGET_VEHICLE_STEER_LEFT);
            DeleteWidget(WIDGET_VEHICLE_STEER_RIGHT);
            DeleteWidget(WIDGET_VEHICLE_STEER_ANALOG);
            DeleteWidget(WIDGET_VEHICLE_FLICK);

            switch (nSteeringMode)
            {
            case MobileSettings::SM_DIGITAL:
                m_pWidgets[WIDGET_VEHICLE_STEER_LEFT] = new CWidgetButton(
                    m_pszWidgetTextures[WIDGET_VEHICLE_STEER_LEFT],
                    m_WidgetPosition[WIDGET_POSITION_VEHICLE_STEER_LEFT], CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                    WIDGET_FLAG_ALLLOW_SLIDING_TOUCH, HID_MAPPING_VEHICLE_STEER_LEFT);
                m_pWidgets[WIDGET_VEHICLE_STEER_RIGHT] = new CWidgetButton(
                    m_pszWidgetTextures[WIDGET_VEHICLE_STEER_RIGHT],
                    m_WidgetPosition[WIDGET_POSITION_VEHICLE_STEER_RIGHT], CWidgetButton::BUTTON_FLAGS_TURNS_RED,
                    WIDGET_FLAG_ALLLOW_SLIDING_TOUCH, HID_MAPPING_VEHICLE_STEER_RIGHT);
                break;
            case MobileSettings::SM_ANALOG:
                m_pWidgets[WIDGET_VEHICLE_STEER_ANALOG] =
                    new CWidgetRegionSteer(m_pszWidgetTextures[WIDGET_VEHICLE_STEER_ANALOG],
                                           m_WidgetPosition[WIDGET_POSITION_VEHICLE_STEER_ANALOG]);
                break;
            case MobileSettings::SM_FLICK:
                m_pWidgets[WIDGET_VEHICLE_FLICK] = new CWidgetRegionFlick(
                    m_pszWidgetTextures[WIDGET_VEHICLE_FLICK], m_WidgetPosition[WIDGET_POSITION_VEHICLE_FLICK]);
                break;
            }

            UnloadTextureDB(pMobileDB);
        }
    }
}

void CTouchInterface::DebugReload()
{
    CWidgetListShop::LoadFromFile();
    LoadTouchControls();
    CreateAll();
}

void CTouchInterface::MarketingHack(int nFrames)
{
    for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
    {
        if (m_pWidgets[ndx] && m_pWidgets[ndx]->m_nFrameCount > 0)
            m_pWidgets[ndx]->m_nFrameCount = nFrames;
    }
}

bool CTouchInterface::AnyWidgetsUsingAltBack()
{
    for (int ndx = 0; ndx < NUM_WIDGETS; ndx++)
    {
        if (m_pWidgets[ndx] && m_pWidgets[ndx]->GetEnabled() == true &&
            (m_pWidgets[ndx]->m_nFlags & WIDGET_FLAG_ALT_INPUT_BACK))
            return true;
    }

    return false;
}
