// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Maths/Vector2D.h"

// name ours, not the original's (unconfirmed)
#ifdef SAMP_BUILD
#define MAX_TOUCHES 10  // unlocked multi-touch slots for mobile players
#else
#define MAX_TOUCHES 4  // the touches tracked at once, each by its index
#endif

class CWidget;
struct TextureDatabaseRuntime;
struct WidgetPosition;

class CTouchInterface
{
public:
    static void CreateAll();
    enum WidgetIDs
    {
        WIDGET_ENTER_CAR,
        WIDGET_ATTACK,
        WIDGET_ACCELERATE,
        WIDGET_BRAKE,
        WIDGET_HANDBRAKE,
        WIDGET_VEHICLE_STEER_LEFT,
        WIDGET_VEHICLE_STEER_RIGHT,
        WIDGET_HORN,
        WIDGET_PHONE,
        WIDGET_GIFT,
        WIDGET_KISS,
        WIDGET_CAR_SHOOT,
        WIDGET_HYDRAULICS,
        WIDGET_AUTO_HYDRAULICS,
        WIDGET_DROP_CRANE,
        WIDGET_DROP_ITEM,
        WIDGET_VEHICLE_SHOOT_LEFT,
        WIDGET_VEHICLE_SHOOT_RIGHT,
        WIDGET_CAM_TOGGLE,
        WIDGET_ENTER_TARGETING,
        WIDGET_EXIT_TARGETING,
        WIDGET_VC_SHOOT,
        WIDGET_VC_SHOOT_ALT,
        WIDGET_AIR_GUN,
        WIDGET_ROCKET,
        WIDGET_VEHICLE_BOMB,
        WIDGET_VEHICLE_TURRET_LEFT,
        WIDGET_VEHICLE_TURRET_RIGHT,
        WIDGET_PURCHASE,
        WIDGET_SWAP_WEAPONS,
        WIDGET_NITRO,
        WIDGET_BUTTON_SPRINT,
        WIDGET_BUTTON_CROUCH,
        WIDGET_BUTTON_DIVE,
        WIDGET_BUTTON_SWIM,
        WIDGET_POOL_ENGLISH,
        WIDGET_POOL_BALL_IN_HAND,
        WIDGET_ARCADE_BUTTON,
        WIDGET_ARCADE_POWER_OFF,
        WIDGET_ARCADE_RESET,
        WIDGET_ARCADE_JOYSTICK,
        WIDGET_SKIP_CUTSCENE,
        WIDGET_TRAIN_NEXT_STATION,
        WIDGET_TAP_METER_BUTTON,
        WIDGET_CRANE_UP,
        WIDGET_CRANE_DOWN,
        WIDGET_HELICOPTER_MAGNET_UP,
        WIDGET_HELICOPTER_MAGNET_DOWN,
        WIDGET_GYM_EASIER,
        WIDGET_GYM_HARDER,
        WIDGET_ZOOM_IN,
        WIDGET_ZOOM_OUT,
        WIDGET_RACE_LEFT,
        WIDGET_RACE_RIGHT,
        WIDGET_STORE_ACCEPT,
        WIDGET_STORE_CANCEL,
        WIDGET_STORE_BACK,
        WIDGET_STORE_BUY,
        WIDGET_ROULETTE_UP,
        WIDGET_ROULETTE_DOWN,
        WIDGET_ROULETTE_LEFT,
        WIDGET_ROULETTE_RIGHT,
        WIDGET_PLACE_BET,
        WIDGET_REMOVE_BET,
        WIDGET_STEERING_SELECTION,
        WIDGET_TOUCH_LAYOUT_SELECTION,
        WIDGET_GRAB,
        WIDGET_MAGNET,
        WIDGET_STINGER,
        WIDGET_MISSION_START,
        WIDGET_MISSION_START_VIGILANTE,
        WIDGET_MISSION_CANCEL,
        WIDGET_MISSION_CANCEL_VIGILANTE,
        WIDGET_MINIGAME_START,
        WIDGET_MINIGAME_CANCEL,
        WIDGET_SCHOOL_EXIT,
        WIDGET_SCHOOL_LEFT,
        WIDGET_SCHOOL_RIGHT,
        WIDGET_SCHOOL_START,
        WIDGET_SCHOOL_CONTINUE,
        WIDGET_SCHOOL_TITLE_BACKGROUND,
        WIDGET_SCHOOL_AWARD,
        WIDGET_SCHOOL_RESULTS,
        WIDGET_SCHOOL_FRAME_ONE,
        WIDGET_SCHOOL_FRAME_TWO,
        WIDGET_SCHOOL_FRAME_THREE,
        WIDGET_SCHOOL_FRAME_FOUR,
        WIDGET_BASKETBALL_SHOOT,
        WIDGET_BASKETBALL_TRICK,
        WIDGET_GAMBLING_QUIT,
        WIDGET_GAMBLING_CONTINUE,
        WIDGET_BLACK_JACK_SPLIT,
        WIDGET_BLACK_JACK_DOUBLE,
        WIDGET_BLACK_JACK_HIT,
        WIDGET_BLACK_JACK_STAND,
        WIDGET_BLACK_JACK_REGION,
        WIDGET_MENU_SLIDER,
        WIDGET_RHYTHM_UP,
        WIDGET_RHYTHM_DOWN,
        WIDGET_RHYTHM_LEFT,
        WIDGET_RHYTHM_RIGHT,
        WIDGET_RHYTHM_SELECT,
        WIDGET_RHYTHM_EXIT,
        WIDGET_PLAYER_SCORE,
        WIDGET_OPPOSITION_SCORE,
        WIDGET_GANG_REGION,
        WIDGET_GANG_RECRUIT,
        WIDGET_GANG_IGNORE,
        WIDGET_GANG_FOLLOW,
        WIDGET_GANG_HOLD_POSITION,
        WIDGET_POSITIVE,
        WIDGET_NEGATIVE,
        WIDGET_COLOR_PICKER,
        WIDGET_VEHICLE_SLIDER_LEFT_BUTTON,
        WIDGET_VEHICLE_SLIDER_RIGHT_BUTTON,
        WIDGET_WOF_FIRST_BET,
        WIDGET_WOF_SECOND_BET,
        WIDGET_WOF_THIRD_BET,
        WIDGET_WOF_FOURTH_BET,
        WIDGET_WOF_FIFTH_BET,
        WIDGET_WOF_SIXTH_BET,
        WIDGET_VIDEO_POKER_ADD_COIN,
        WIDGET_VIDEO_POKER_REMOVE_COIN,
        WIDGET_VIDEO_POKER_DEAL,
        WIDGET_VIDEO_POKER_HOLD_FIRST_CARD,
        WIDGET_VIDEO_POKER_HOLD_SECOND_CARD,
        WIDGET_VIDEO_POKER_HOLD_THIRD_CARD,
        WIDGET_VIDEO_POKER_HOLD_FOURTH_CARD,
        WIDGET_VIDEO_POKER_HOLD_FIFTH_CARD,
        WIDGET_VIDEO_POKER_HOLD_FIRST_CARD_REGION,
        WIDGET_VIDEO_POKER_HOLD_SECOND_CARD_REGION,
        WIDGET_VIDEO_POKER_HOLD_THIRD_CARD_REGION,
        WIDGET_VIDEO_POKER_HOLD_FOURTH_CARD_REGION,
        WIDGET_VIDEO_POKER_HOLD_FIFTH_CARD_REGION,
        WIDGET_VIDEO_POKER_EXIT,
        WIDGET_ITB_FIRST_HORSE,
        WIDGET_ITB_SECOND_HORSE,
        WIDGET_ITB_THIRD_HORSE,
        WIDGET_ITB_FOURTH_HORSE,
        WIDGET_ITB_FIFTH_HORSE,
        WIDGET_ITB_FIRST_BET,
        WIDGET_ITB_SECOND_BET,
        WIDGET_ITB_THIRD_BET,
        WIDGET_ITB_FOURTH_BET,
        WIDGET_ITB_FIFTH_BET,
        WIDGET_ITB_SIXTH_BET,
        WIDGET_ITB_SEVENTH_BET,
        WIDGET_ITB_EIGHTH_BET,
        WIDGET_ITB_PLACE_BET,
        WIDGET_ITB_EXIT,
        WIDGET_MAP,
        WIDGET_WEAPON_SLOT_CHEATS,
        WIDGET_CAR_CHEATS,
        WIDGET_MISSION_SKIP,
        WIDGET_CHEATS,
        WIDGET_CHEAT_MENU,
        WIDGET_SHOP,
        WIDGET_RESPONSE,
        WIDGET_DRIVE_HYBRID,
        WIDGET_REPLAY,
        WIDGET_PLAYER_INFO,
        WIDGET_RADAR,
        WIDGET_HELP_TEXT,
        WIDGET_TAP_METER,
        WIDGET_THUMB_CIRCLE,
        WIDGET_MENU,
        WIDGET_SWIPE_RADIO,
        WIDGET_PED_MOVE,
        WIDGET_SPRINT,
        WIDGET_BASKETBALL_JUMP,
        WIDGET_SHOOT_LOOK,
        WIDGET_VEHICLE_LANECORRECTION,
        WIDGET_VEHICLE_STEER_ANALOG,
        WIDGET_VEHICLE_FLICK,
        WIDGET_CHEATS_RECT,
        WIDGET_LOOK,
        WIDGET_MISSION_TIMERS,
        WIDGET_RACING,
        WIDGET_RACE_RESULTS,
        WIDGET_HORSE_RESULTS,
        WIDGET_WAGER,
        WIDGET_POOL,
        WIDGET_POKER_PAYOUT,
        WIDGET_VITAL_STATS,
        WIDGET_ROULETTE_SPIN,
        WIDGET_AIRPORT_LEFT,
        WIDGET_AIRPORT_RIGHT,
        WIDGET_PARACHUTE,
        WIDGET_TATTOO_PREVIEW,
        WIDGET_SAVE_NOTIFICATION,
        NUM_WIDGETS,
    };

    enum WidgetPositionIDs
    {
        WIDGET_POSITION_ENTER_CAR,
        WIDGET_POSITION_CAR_SHOOT,
        WIDGET_POSITION_ACCELERATE,
        WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM,
        WIDGET_POSITION_BRAKE,
        WIDGET_POSITION_VEHICLE_STEER_LEFT,
        WIDGET_POSITION_VEHICLE_STEER_RIGHT,
        WIDGET_POSITION_HORN,
        WIDGET_POSITION_HORN_ALT,
        WIDGET_POSITION_PHONE,
        WIDGET_POSITION_VEHICLE_SHOOT_LEFT,
        WIDGET_POSITION_VEHICLE_SHOOT_RIGHT,
        WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT,
        WIDGET_POSITION_CAM_TOGGLE,
        WIDGET_POSITION_TARGETING_AND_ATTACK,
        WIDGET_POSITION_VC_SHOOT,
        WIDGET_POSITION_VC_SHOOT_ALT,
        WIDGET_POSITION_SWAP_WEAPONS,
        WIDGET_POSITION_PLACE_BET,
        WIDGET_POSITION_REMOVE_BET,
        WIDGET_POSITION_NEGATIVE,
        WIDGET_POSITION_POSITIVE,
        WIDGET_POSITION_POOL_ENGLISH,
        WIDGET_POSITION_ARCADE_BUTTON,
        WIDGET_POSITION_ARCADE_POWER_OFF,
        WIDGET_POSITION_ARCADE_RESET,
        WIDGET_POSITION_ARCADE_JOYSTICK,
        WIDGET_POSITION_SKIP_CUTSCENE,
        WIDGET_POSITION_RACE_LEFT,
        WIDGET_POSITION_RACE_RIGHT,
        WIDGET_POSITION_STORE_ACCEPT,
        WIDGET_POSITION_STORE_CANCEL,
        WIDGET_POSITION_STORE_BUY,
        WIDGET_POSITION_STEERING_SELECTION,
        WIDGET_POSITION_TOUCH_LAYOUT_SELECTION,
        WIDGET_POSITION_THUMB_CIRCLE,
        WIDGET_POSITION_TAP_METER,
        WIDGET_POSITION_TAP_METER_BUTTON,
        WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL,
        WIDGET_POSITION_MISSION_CANCEL_ALT,
        WIDGET_POSITION_SCHOOL_EXIT,
        WIDGET_POSITION_SCHOOL_LEFT,
        WIDGET_POSITION_SCHOOL_RIGHT,
        WIDGET_POSITION_SCHOOL_START,
        WIDGET_POSITION_SCHOOL_CONTINUE,
        WIDGET_POSITION_SCHOOL_TITLE_BACKGROUND,
        WIDGET_POSITION_SCHOOL_AWARD,
        WIDGET_POSITION_SCHOOL_RESULTS,
        WIDGET_POSITION_SCHOOL_FRAME_ONE,
        WIDGET_POSITION_SCHOOL_FRAME_TWO,
        WIDGET_POSITION_SCHOOL_FRAME_THREE,
        WIDGET_POSITION_SCHOOL_FRAME_FOUR,
        WIDGET_POSITION_BASKETBALL_SHOOT,
        WIDGET_POSITION_BASKETBALL_TRICK,
        WIDGET_POSITION_GAMBLING_QUIT,
        WIDGET_POSITION_GAMBLING_CONTINUE,
        WIDGET_POSITION_BLACK_JACK_SPLIT,
        WIDGET_POSITION_BLACK_JACK_DOUBLE,
        WIDGET_POSITION_BLACK_JACK_HIT,
        WIDGET_POSITION_BLACK_JACK_STAND,
        WIDGET_POSITION_BLACK_JACK_REGION,
        WIDGET_POSITION_BLACK_JACK_SLIDER,
        WIDGET_POSITION_RHYTHM_UP,
        WIDGET_POSITION_RHYTHM_DOWN,
        WIDGET_POSITION_RHYTHM_LEFT,
        WIDGET_POSITION_RHYTHM_RIGHT,
        WIDGET_POSITION_RHYTHM_SELECT,
        WIDGET_POSITION_RHYTHM_EXIT,
        WIDGET_POSITION_PLAYER_SCORE,
        WIDGET_POSITION_OPPOSITION_SCORE,
        WIDGET_POSITION_GANG_REGION,
        WIDGET_POSITION_COLOR_PICKER,
        WIDGET_POSITION_COLOR_PICKER_PHONES,
        WIDGET_POSITION_WOF_FIRST_BET,
        WIDGET_POSITION_WOF_SECOND_BET,
        WIDGET_POSITION_WOF_THIRD_BET,
        WIDGET_POSITION_WOF_FOURTH_BET,
        WIDGET_POSITION_WOF_FIFTH_BET,
        WIDGET_POSITION_WOF_SIXTH_BET,
        WIDGET_POSITION_VIDEO_POKER_ADD_COIN,
        WIDGET_POSITION_VIDEO_POKER_REMOVE_COIN,
        WIDGET_POSITION_VIDEO_POKER_HOLD_FIRST_CARD,
        WIDGET_POSITION_VIDEO_POKER_HOLD_SECOND_CARD,
        WIDGET_POSITION_VIDEO_POKER_HOLD_THIRD_CARD,
        WIDGET_POSITION_VIDEO_POKER_HOLD_FOURTH_CARD,
        WIDGET_POSITION_VIDEO_POKER_HOLD_FIFTH_CARD,
        WIDGET_POSITION_VIDEO_POKER_HOLD_FIRST_CARD_REGION,
        WIDGET_POSITION_VIDEO_POKER_HOLD_SECOND_CARD_REGION,
        WIDGET_POSITION_VIDEO_POKER_HOLD_THIRD_CARD_REGION,
        WIDGET_POSITION_VIDEO_POKER_HOLD_FOURTH_CARD_REGION,
        WIDGET_POSITION_VIDEO_POKER_HOLD_FIFTH_CARD_REGION,
        WIDGET_POSITION_VIDEO_POKER_EXIT,
        WIDGET_POSITION_VIDEO_POKER_DEAL,
        WIDGET_POSITION_ITB_FIRST_HORSE,
        WIDGET_POSITION_ITB_SECOND_HORSE,
        WIDGET_POSITION_ITB_THIRD_HORSE,
        WIDGET_POSITION_ITB_FOURTH_HORSE,
        WIDGET_POSITION_ITB_FIFTH_HORSE,
        WIDGET_POSITION_ITB_FIRST_BET,
        WIDGET_POSITION_ITB_SECOND_BET,
        WIDGET_POSITION_ITB_THIRD_BET,
        WIDGET_POSITION_ITB_FOURTH_BET,
        WIDGET_POSITION_ITB_FIFTH_BET,
        WIDGET_POSITION_ITB_SIXTH_BET,
        WIDGET_POSITION_ITB_SEVENTH_BET,
        WIDGET_POSITION_ITB_EIGHTH_BET,
        WIDGET_POSITION_ITB_PLACE_BET,
        WIDGET_POSITION_ITB_EXIT,
        WIDGET_POSITION_MAP,
        WIDGET_POSITION_RESPONSE,
        WIDGET_POSITION_HYDRAULICS,
        WIDGET_POSITION_DRIVE,
        WIDGET_POSITION_PLAYER_INFO,
        WIDGET_POSITION_RADAR,
        WIDGET_POSITION_HELP_TEXT,
        WIDGET_POSITION_HELP_TEXT_ALT,
        WIDGET_POSITION_HELP_TEXT_ALT_SHOPS,
        WIDGET_POSITION_SWIPE_RADIO,
        WIDGET_POSITION_PED_MOVE,
        WIDGET_POSITION_SPRINT_AND_BASKETBALL_JUMP,
        WIDGET_POSITION_SHOOT_LOOK,
        WIDGET_POSITION_VEHICLE_STEER_ANALOG,
        WIDGET_POSITION_VEHICLE_FLICK,
        WIDGET_POSITION_LOOK,
        WIDGET_POSITION_MISSION_TIMERS,
        WIDGET_POSITION_RACING,
        WIDGET_POSITION_RACE_RESULTS,
        WIDGET_POSITION_HORSE_RESULTS,
        WIDGET_POSITION_WAGER,
        WIDGET_POSITION_POOL,
        WIDGET_POSITION_POKER_PAYOUT,
        WIDGET_POSITION_VITAL_STATS,
        WIDGET_POSITION_MINIGAME_CANCEL,
        WIDGET_POSITION_AIRPORT_LEFT,
        WIDGET_POSITION_AIRPORT_RIGHT,
        WIDGET_POSITION_TATTOO_PREVIEW,
        WIDGET_POSITION_SAVE_NOTIFICATION,
        WIDGET_POSITION_REPLAY,
        NUM_WIDGET_POSITIONS,
    };

private:
    static CWidget *m_pWidgets[190];
    static char m_pszWidgetTextures[190][128];
    static WidgetPosition m_WidgetPosition[138];
    static const char *m_pszWidgetPositionNames[138];
    static bool m_bPinchZoom;
    static int m_nMaxTouches;
    static bool m_bTouchDown[MAX_TOUCHES];
    static CVector2D m_vecCachedPos[MAX_TOUCHES];
    static CVector2D m_vecCachedDelta[MAX_TOUCHES];

public:
    static bool AnyWidgetsUsingAltBack();
    static void LoadAllTextureDBs();
    static TextureDatabaseRuntime *LoadTextureDB();
    static CVector2D GetTouchPosition(int nTouchIndex);
    static CVector2D GetTouchDelta(int nTouchIndex);
    static bool IsTouchDown(int nTouchIndex);
    static bool IsHeldDown(CTouchInterface::WidgetIDs WidgetID, int nFrameCount);
    static bool IsReleased(CTouchInterface::WidgetIDs WidgetID, CVector2D *pVecOut, int nFrameCount);
    static bool IsPinchZooming(CTouchInterface::WidgetIDs WidgetID, CVector2D *pVecOut, int nFrameCount);
    static int GetNumTouches();
    static void DrawAll(bool bAfterFade);
    static void DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha);
    static void VisualizeAll(bool bShowDisabled);
    static bool IsTouched(CTouchInterface::WidgetIDs WidgetID, CVector2D *pVecOut, int nFrameCount);
    static bool IsDoubleTapped(CTouchInterface::WidgetIDs WidgetID, bool bShowEffects, int nFrameCount);
    static void UnloadAllTextureDBs();
    static void UnloadTextureDB(TextureDatabaseRuntime *pMobileDB);
    static bool GetWidgetPosition(CTouchInterface::WidgetIDs WidgetID, float &fOriginX, float &fOriginY, float &fScaleX,
                                  float &fScaleY);
    static void GetWidgetPosition(CTouchInterface::WidgetPositionIDs WidgetPositionID, float &fOriginX, float &fOriginY,
                                  float &fScaleX, float &fScaleY);
    static CWidget *GetWidget(CTouchInterface::WidgetIDs WidgetID) { return m_pWidgets[WidgetID]; }
    static const char *GetWidgetPositionName(CTouchInterface::WidgetPositionIDs WidgetPositionID)
    {
        return m_pszWidgetPositionNames[WidgetPositionID];
    }
    static const char *GetWidgetTextureName(CTouchInterface::WidgetIDs WidgetID)
    {
        return m_pszWidgetTextures[WidgetID];
    }
    static void LoadDefaultConfigFile();
    static void LoadFromFile(const char *pszFilename, bool bFullLoad);
    static void RepositionAdjustableWidgets();
    static void CreateListTextWidget(const char **pszEntries, int nNumEntries, CTouchInterface::WidgetIDs wId,
                                     bool bAlphabetize, bool bLocalize, bool bShowNumbers);
    static void DeleteWidget(CTouchInterface::WidgetIDs WidgetID);
    static void ClearTapHistory(CTouchInterface::WidgetIDs WidgetID);
    static void CreateListTextWidget(const char **pszEntries, int nNumEntries, CTouchInterface::WidgetIDs wId,
                                     WidgetPosition &WidgetPos, bool bAlphabetize, bool bLocalize, bool bShowNumbers);
    static void AddButtonFlag(CTouchInterface::WidgetIDs WidgetID, int nFlag);
    static void AddWidgetFlag(CTouchInterface::WidgetIDs WidgetID, int nFlag);
    static void CreateShopWidget(const char *pszTitle, const char **pszEntries, int nNumEntries,
                                 WidgetPosition &WidgetPos, bool bShowThumbs);
    static float GetWidgetValue(CTouchInterface::WidgetIDs WidgetID);
    static void GetWidgetValue2(CTouchInterface::WidgetIDs WidgetID, float *pfValue0, float *pfValue1);
    static bool IsSwiped(CTouchInterface::WidgetIDs WidgetID, int nFrameCount)
    {
        return IsSwipedLeft(WidgetID, nFrameCount) || IsSwipedRight(WidgetID, nFrameCount);
    }
    static bool IsSwipedLeft(CTouchInterface::WidgetIDs WidgetID, int nFrameCount);
    static bool IsSwipedRight(CTouchInterface::WidgetIDs WidgetID, int nFrameCount);
    static void RemoveButtonFlag(CTouchInterface::WidgetIDs WidgetID, int nFlag);
    static void RemoveWidgetFlag(CTouchInterface::WidgetIDs WidgetID, int nFlag);
    static void SetEquippedItem(CTouchInterface::WidgetIDs WidgetID, int nValue);
    static void SetSliderRange(CTouchInterface::WidgetIDs WidgetID, float fValue0, float fValue1);
    static void SetWidgetTexture(CTouchInterface::WidgetIDs WidgetID, char *pszTexture);
    static void SetWidgetValue(CTouchInterface::WidgetIDs WidgetID, float fValue);
    static void SetWidgetValue2(CTouchInterface::WidgetIDs WidgetID, float fValue0, float fValue1);
    static void SetWidgetValue3(CTouchInterface::WidgetIDs WidgetID, float fValue0, float fValue1, float fValue2);
    static void SetWidgetInfo(CTouchInterface::WidgetIDs WidgetID, char *pszText, float fValue, bool bTitle,
                              bool bPercentage, bool bTime, bool bNumber, int nColor);
    static void SetWidgetInfo2(CTouchInterface::WidgetIDs WidgetID, int nValue0, int nValue1, int nValue2, int nValue3,
                               char *pszText0, char *pszText1);
    static void Clear();
    static void CreateTapMeterWidget();
    static void CreateThumbCircleWidget();
    static void DebugReload();
    static void DeleteAll();
    static bool IsSwipedDown(CTouchInterface::WidgetIDs WidgetID, int nFrameCount);
    static bool IsSwipedUp(CTouchInterface::WidgetIDs WidgetID, int nFrameCount);
    static void MarketingHack(int nFrames);
    static void LoadTouchControls();
    static void Update();
    static void SetupLayoutObjects();
    static void SetupSteeringMode();
};
