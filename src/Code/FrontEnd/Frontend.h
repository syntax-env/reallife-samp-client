// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/Timer.h"
#include "../Core/controllerconfig.h"
#include "Menus.h"
#include "../Core/dma.h"
#include "../Renderer/sprite2d.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/baraster.h"

// the 640 x 448 screen the menus and HUD are laid out on (DEFAULT_HUD_WIDTH and DEFAULT_HUD_HEIGHT) and its scaling
// helpers are in Core/dma.h's shared helpers

inline UInt32 GETTIMEINMILLISECONDS()
{
    return CTimer::GetCurrentTimeInPauseMode();
}

enum LANGUAGE
{
    LANGUAGE_ENGLISH,
    LANGUAGE_FRENCH,
    LANGUAGE_GERMAN,
    LANGUAGE_ITALIAN,
    LANGUAGE_SPANISH,
    LANGUAGE_RUSSIAN,
    LANGUAGE_JAPANESE,
    LANGUAGE_KOREAN,
};

// m_PrefsPlayMode: the user tracks' play modes
enum
{
    AE_PLAY_MODE_RADIO,
    AE_PLAY_MODE_RANDOM,
    AE_PLAY_MODE_SEQUENTIAL,
    AE_NUM_PLAY_MODES,
};

// RedefiningControls: which controls the redefine screen edits
enum
{
    REDEFINE_FOOT,
    REDEFINE_CAR,
};

// m_PrefsAudioOutputMode's values, from the DWARF (Frontend.h:80)
enum eAudioOutputModes
{
    AE_OUTPUT_MODE_MONO,
    AE_OUTPUT_MODE_STEREO,
    AE_OUTPUT_MODE_PRO_LOGIC_II,
    AE_NUM_OUTPUT_MODES,
};

// DisplayWarningScreenForUnboundControls
enum
{
    REDEFINE_ERROR_UNBOUND_OK,
    REDEFINE_ERROR_UNBOUND_FOOT,
    REDEFINE_ERROR_UNBOUND_VEHICLE,
    REDEFINE_ERROR_UNBOUND_GENERAL,
};

// DrawWindow's swirls
enum
{
    SWIRLS_NONE,
    SWIRLS_LEFT,
    SWIRLS_RIGHT,
    SWIRLS_BOTH,
};

// CurrentHelperMessage: the helper texts
enum
{
    HELPER_NONE,
    HELPER_APPLY,
    HELPER_DEFAULTS,
    HELPER_ORIGINAL,
    HELPER_SCAN_FAILED,
    HELPER_SCAN_SUCCESS,
    HELPER_SAVED_STATS,
};

// MouseInBounds: what the mouse is over
enum
{
    STANDARD_MENU_ITEM = 2,
    BACK_MENU_ITEM,
    GAME_SELECTION,
    GAME_CLICK_SELECTION,
    BRIGHTNESS_UP_MENU_ITEM,
    BRIGHTNESS_DN_MENU_ITEM,
    LOD_UP_MENU_ITEM,
    LOD_DN_MENU_ITEM,
    MUSVOL_UP_MENU_ITEM,
    MUSVOL_DN_MENU_ITEM,
    SFXVOL_UP_MENU_ITEM,
    SFXVOL_DN_MENU_ITEM,
    MS_SPD_UP_MENU_ITEM,
    MS_SPD_DN_MENU_ITEM,
    NO_SELECTION,
};

// FrontEndSprites's indices
enum
{
    SPRITEI_MENU_ARROW,
    SPRITEI_FE_RADIO_1,
    SPRITEI_FE_RADIO_2,
    SPRITEI_FE_RADIO_3,
    SPRITEI_FE_RADIO_4,
    SPRITEI_FE_RADIO_5,
    SPRITEI_FE_RADIO_6,
    SPRITEI_FE_RADIO_7,
    SPRITEI_FE_RADIO_8,
    SPRITEI_FE_RADIO_9,
    SPRITEI_FE_RADIO_10,
    SPRITEI_FE_RADIO_11,
    SPRITEI_FE_RADIO_MP3,
    SPRITEI_MENU_BACKGROUND2,
    SPRITEI_MENU_BACKGROUND3,
    SPRITEI_MENU_BACKGROUND4,
    SPRITEI_MENU_BACKGROUND5,
    SPRITEI_MENU_BACKGROUND6,
    SPRITEI_MENU_BACKGROUND7,
    SPRITEI_MENU_BACKGROUND8,
    SPRITEI_MAP,
    SPRITEI_MENU_BACKGROUND8_A,
    SPRITEI_MENU_BACKGROUND8_B,
    SPRITEI_MOUSE_POINTER,
    SPRITEI_MOUSE_POINTER_CROSSHAIR,
    SPRITEI_MAX_NUM,
};

class CMenuManager
{
public:
    uint8 BriefDisplay;
    int32 CurrentGallerySelected;
    int32 CurrentMaxGalleryImages;
    int32 CurrentMaxRealPhotos;
    int32 CurrentSelectedRealPhoto;
    UInt32 ReloadImageTime;
    bool8 m_PrefsUseVibration;
    bool8 m_PrefsDisplayHud;
    int32 waypoint_blip;
    bool8 m_DisplayControllerOnFoot;
    bool8 bPauseWhenInWidescreen;
    bool8 m_bEnteredViaGallery;
    bool8 m_bFakeEnteredViaGallery;
    RwInt32 m_KeyPressedCode;
    float m_PrefsLOD;
    bool8 m_PrefsShowSubtitles;
    bool8 m_PrefsShowLegend;
    bool8 m_PrefsUseWideScreen;
    bool8 m_PrefsFrameLimiter;
    bool8 m_PrefsAutoRetune;
    Int8 m_PrefsAudioOutputMode;
    int8 m_PrefsSfxVolume;
    int8 m_PrefsMusicVolume;
    bool8 m_PrefsUseBass;
    Int8 m_PrefsRadioStation;
    bool8 recheckNumPhotos;
    Int32 CurrentOption;
    bool8 ExitToOS;
    bool8 InOptionsMenu;
    Int32 OS_Language;
    LANGUAGE m_PrefsKeyboardLanguage;
    int8 m_PrefsLanguage;
    int8 m_previousLanguage;
    LANGUAGE m_SystemLanguage;
    bool8 LoadedLanguage;
    Int32 ListSelection;
    Int32 RenderScreenOnce;
    char *gallery_image_buffer;
    RwRaster *gpJpgTex;
    bool8 m_bStartUpFrontEndRequestedForPads;
    int32 ScreenXOffset;
    int32 ScreenYOffset;
    uint32 m_PrefsLastUserTrackID;
    int8 m_PrefsPlayMode;
    bool m_PrefsJoyLeftXInvert;
    bool m_PrefsJoyLeftYInvert;
    bool m_PrefsJoyRightXInvert;
    bool m_PrefsJoyRightYInvert;
    bool m_PrefsJoyLeftAxisInvert;
    bool m_PrefsJoyRightAxisInvert;
    uint8 RedefiningControls;
    bool8 DisplayTheMouse;
    Int32 MousePosX;
    Int32 MousePosY;
    bool m_PrefsMipMap;
    bool m_PrefsAutoMediaScan;
    RwInt32 m_PrefsAntiAliasing;
    RwInt32 m_PrefsAntiAliasingDisp;
    Int8
        m_ControlMethod;  // 0 mouse and keyboard, 1 joypad (FEJ_TIT), 2 the default (shown as the mouse); no names in the DWARF
    RwInt32 m_PrefsResolution;
    RwInt32 m_PrefsResolutionDisp;
    int32 m_PrefsSubSystem;
    Int32 WinMousePosX;
    Int32 WinMousePosY;
    bool m_PrefsSavePhotosToGallery;
    bool8 m_MainMenu;
    bool8 m_PrefsMarketing;
    Int32 m_PrefsMobileEffects;
    bool8 m_UseDebugScripts;
    bool8 m_PrefsShowFPS;
private:
    uint8 CurrentPadInUse;
    bool8 bFrontEnd_ReloadObrTxtGxt;
    RwInt32 *pControlEdit;
    CSprite2d FrontEndSprites[SPRITEI_MAX_NUM];
    bool8 TexturesLoaded;
    Int8 CurrentScreen;
    Int8 PreviousScreen;
    uint8 CurrentSelectedMissionPack;
public:
    struct MissionPackStruct
    {
        uint8 id;
        char name[260];
    };
private:
    CMenuManager::MissionPackStruct MissionPack[25];
    eMouseButtons MouseButtonJustClicked;
    eJOY_BUTTONS JoyButtonJustClicked;
    bool8 MenuIsAbleToQuit;
    int8 DisplayWarningScreenForUnboundControls;
    bool DisplayWarningScreenForUserTrackScanning;
    Int32 DefaultsFadeCounter;
    bool8 key_pressed[5];
    Int32 oldMousePosX;
    Int32 oldMousePosY;
    Int32 MouseInBounds;
    Int32 CurrentMouseOption;
    bool m_bJustEnteredOption;
    bool8 m_EditingControlOptions;
    bool8 m_DeleteAllBoundControls;
    bool8 m_DeleteAllNextDefine;
    Int32 OptionToChange;
    Int32 OptionProcessing;
    bool8 CanBeDefined;
    bool8 JustExitedRedefine;
    int CurrentHelperMessage;
    uint32 TimeToStopPadShaking;
public:
    CMenuManager();
    ~CMenuManager();
    void Process();
    void DrawFrontEnd();
    void LoadAllTextures();
    void UnloadTextures();
    void MessageScreen(char *pMsg, bool bClearScreen, bool bLoadingScreen);
    void DrawWindow(const CRect &Rectangle, char *Header, uint8 FadedAmount, CRGBA colour, uint8 swirls,
                    bool8 background);
    void DrawWindowedText(float x, float y, float width, char *Header, char *Body, uint8 align);
    bool8 CheckFrontEndUpInput();
    bool8 CheckFrontEndDownInput();
    bool8 CheckFrontEndLeftInput();
    bool8 CheckFrontEndRightInput();
    bool8 HasLanguageChanged();
    bool8 CheckMissionPackValidMenu();
    void ChangeLanguage(int8 newLang);
    void LoadSettings();
    void ReinitControls();
    void ProcessMissionPackNewGame();
    void UserInput();
    Int32 DisplaySlider(float ScreenX, float ScreenY, float StartHeight, float EndHeight, float Length, float Value,
                        int seg_size);
    void SwitchMenuOnAndOff();
    void DrawBackground();
    void DrawStandardMenus(bool8 DrawingCurrentScreen);
    void PrintRadioStationList();
    void PrintStats();
    void SwapTexturesRound(bool8 loadMap);
    void PrintMap();
    void PrintBrief();
    void DoSettingsBeforeStartingAGame();
    void ScrollRadioStations(Int8 direction);
    void AdditionalOptionInput(bool8 *pGoUpMenu, bool8 *pGoDownMenu);
    void ProcessUserInput(bool8 GoDownMenu, bool8 GoUpMenu, bool8 EnterMenuOption, bool8 GoBackOneMenu, Int8 LeftRight);
    void ProcessStreaming(bool8 bLoadAllModels);
    void ProcessFileActions();
    void JumpToGenericMessageScreen(int8 NewScreen, const char *HeadingText, const char *ErrorText);
    void Initialise();
    float StretchX(float x);
    float StretchY(float y);
    void SmallMessageScreen(const char *pMsg);
    void SwitchToNewScreen(int8 newCurrentScreen);
    void ProcessMenuOptions(int8 LeftRight, bool8 *GoBackOneMenu, bool8 EnterMenuOption);
    void CheckSliderMovement(int8 LeftRight);
    void ProcessControllerInput();
    void InitialiseChangedLanguageSettings(bool ReInitControls);
    uint8 GetNumberOfMenuOptions();
    void SetFrontEndRenderStates();
    void SaveSettings();
    void DoGameResume();
    void SetDefaultPreferences(int8 ScreenToDefault);
    void RenderHeadingOptionsMenu(bool8);
    bool8 CheckRedefineControlInput();
    bool8 ProcessPCMenuOptions(int8 LeftRight, bool8 EnterMenuOption);
    void DrawControllerSetupScreen();
    void DrawContollerScreenExtraText(int StartingYPos);
    void DrawControllerBound(uint16 StartingYPos, bool bOppositeScreen);
    void CheckCodesForControls(int WhereInputHasCameFrom);
    void RedefineScreenUserInput(bool8 *EnterMenuOption, bool8 *GoBackOneMenu);
    void SaveLoadFileError_SetUpErrorScreen();
    void CentreMousePointer();
    void SetHelperText(int helper_type);
    void ResetHelperText();
    void DisplayHelperText(char *passedHelper);
    bool8 CheckHover(Int32 bleft, Int32 bright, Int32 btop, Int32 bbottom);
    void SaveStatsToFile();
    void DrawQuitGameScreen();
    const Int8 GetCurrentScreen() { return CurrentScreen; }
};

// defined in Frontend.cpp
extern CMenuManager FrontEndMenuManager;
