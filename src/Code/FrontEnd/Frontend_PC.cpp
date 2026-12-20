#include "Frontend.h"
#include "Menus.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Debug.h"
#include "../Core/Game.h"
#include "../Effects/fx.h"
#include "../Core/Pad.h"
#include "../Core/fileMgr.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "AdjustableHUD.h"
#include "hud_colour.h"
#include "MobileMenu.h"
#include "MobileSettings.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../SaveLoad/pcsave.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../../RWMBR/SDK/src/plcore/balibtyp.h"
#include "../../RWMBR/SDK/src/plcore/rwstring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool WasDoingResumeBeforeRate;
bool AlreadyAsked;

// the actions the redefine screens list, in order (CONT_*: rows of the controls list)
static const int ControllerActionsAvailableOnFoot[28] = {CONT_FIRE,
                                                         CONT_NEXT_WEP,
                                                         CONT_PREV_WEP,
                                                         CONT_GROUP_CONTROL_FWD,
                                                         CONT_GROUP_CONTROL_BWD,
                                                         CONT_CONVERSATION_NO,
                                                         CONT_CONVERSATION_YES,
                                                         CONT_FORWARD,
                                                         CONT_BACKWARD,
                                                         CONT_LEFT,
                                                         CONT_RIGHT,
                                                         CONT_ZOOM_IN,
                                                         CONT_ZOOM_OUT,
                                                         CONT_VEHICLE_ENTER_EXIT,
                                                         CONT_CAMERA,
                                                         CONT_JUMPING,
                                                         CONT_SPRINT,
                                                         CONT_TARGET,
                                                         CONT_DUCK,
                                                         CONT_ANSWER_PHONE,
                                                         CONT_WALK,
                                                         CONT_LOOKBEHIND,
                                                         CONT_LOOKLEFT,
                                                         CONT_LOOKRIGHT,
                                                         CONT_1RST_PERSON_LOOK_UP,
                                                         CONT_1RST_PERSON_LOOK_DN,
                                                         CONT_CAM_CENTRE,
                                                         CONT_FIRE_ALT};

static const int ControllerActionsAvailableInCar[25] = {CONT_FIRE,
                                                        CONT_FIRE_ALT,
                                                        CONT_FORWARD,
                                                        CONT_BACKWARD,
                                                        CONT_LEFT,
                                                        CONT_RIGHT,
                                                        CONT_UP,
                                                        CONT_DOWN,
                                                        CONT_VEHICLE_ENTER_EXIT,
                                                        CONT_CONVERSATION_YES,
                                                        CONT_CHANGE_RADIO_STATION_UP,
                                                        CONT_CHANGE_RADIO_STATION_DN,
                                                        CONT_RADIO_TRACK_SKIP,
                                                        CONT_HORN,
                                                        CONT_SUBMISSIONS,
                                                        CONT_CAMERA,
                                                        CONT_HANDBRAKE,
                                                        CONT_LOOKBEHIND,
                                                        CONT_MOUSELOOK,
                                                        CONT_LOOKLEFT,
                                                        CONT_LOOKRIGHT,
                                                        CONT_TURRETLEFT,
                                                        CONT_TURRETRIGHT,
                                                        CONT_TURRETUP,
                                                        CONT_TURRETDOWN};

void Menu_SaveSettings();
void Menu_LoadSettings();
// defined in Main.cpp
bool DoRWStuffStartOfFrame(Int16 TopRed, Int16 TopGreen, Int16 TopBlue, Int16 BottomRed, Int16 BottomGreen,
                           Int16 BottomBlue, Int16 alpha);
void DoRWStuffEndOfFrame(bool fromIdle);
// defined in GameState.cpp
bool IsPlayingGame();
// defined in ANDService.cpp
void OS_ServiceRateApp(const char *appId);

void CMenuManager::UserInput()
{
    if (DisplayWarningScreenForUserTrackScanning || DisplayWarningScreenForUnboundControls)
        return;

    Int8 LeftRight;
    bool8 GoDownMenu, GoUpMenu, EnterMenuOption, GoBackOneMenu;

    GoDownMenu = GoUpMenu = EnterMenuOption = GoBackOneMenu = false;

    if (!DisplayTheMouse && oldMousePosX && oldMousePosY)
    {
        if (oldMousePosX != MousePosX || oldMousePosY != MousePosY)
            DisplayTheMouse = true;
    }

    static Int8 oldOption = -99;  // .data: 0x9d
    Int8 oldMouseOption;

    oldOption = CurrentOption;

    for (Int8 OptionLoop = 0; OptionLoop < 12; OptionLoop++)
    {
        // an option the mouse can pick: not MENUOPT_NONE or a MENU_SUBTITLE
        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction >= 2)
        {
            Int32 text_size = CFont::GetStringWidth(
                TheText.Get(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName), true, false);

            if (MousePosY > StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY) &&
                MousePosY < StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY + 26))
            {
                static Int32 oldScreen = CurrentScreen;

                CurrentMouseOption = OptionLoop;

                if (oldMousePosX && oldMousePosY && (oldMousePosX != MousePosX || oldMousePosY != MousePosY))
                {
                    CurrentOption = OptionLoop;
                    DisplayTheMouse = true;
                }

                switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
                {
                case MENUOPT_SLIDER_BRIGHTNESS:
                case MENUOPT_SLIDER_MUSICVOLUME:
                case MENUOPT_SLIDER_SFXVOLUME:
                case MENUOPT_SLIDER_LOD:
                case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                    break;
                default:
                    MouseInBounds = STANDARD_MENU_ITEM;
                    break;
                }
                break;
            }
            else if (DisplayTheMouse)
            {
                CurrentMouseOption = oldOption;
                CurrentOption = oldOption;
            }
        }
    }

    if (DisplayTheMouse && oldOption != CurrentOption)
    {
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENU_SUBTITLE)
        {
            CurrentOption++;
            CurrentMouseOption++;
        }

        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
    }

    oldMousePosX = MousePosX;
    oldMousePosY = MousePosY;

    MousePosX = WinMousePosX;
    MousePosY = WinMousePosY;

    if (MousePosX < 0)
        MousePosX = 0;
    if (MousePosX > RsGlobal.screenWidth)
        MousePosX = RsGlobal.screenWidth;
    if (MousePosY < 0)
        MousePosY = 0;
    if (MousePosY > RsGlobal.screenHeight)
        MousePosY = RsGlobal.screenHeight;

    if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
    {
        if (!DisplayWarningScreenForUnboundControls)
            RedefineScreenUserInput(&EnterMenuOption, &GoBackOneMenu);
    }
    else
    {
        if (GetNumberOfMenuOptions() >= 2)
        {
            AdditionalOptionInput(&GoUpMenu, &GoDownMenu);

            if (CheckFrontEndDownInput())
            {
                DisplayTheMouse = false;
                GoDownMenu = true;
            }
            else if (CheckFrontEndUpInput())
            {
                DisplayTheMouse = false;
                GoUpMenu = true;
            }
        }

        if (CurrentOption == 0 && CurrentScreen == SCR_PAUSEMENU)
        {
            if (CPad::GetPad(0)->GetReturnJustUp() || CPad::GetPad(0)->ButtonCrossJustUp())
            {
                DisplayTheMouse = false;
                EnterMenuOption = true;
            }
        }
        else
        {
            if (CPad::GetPad(0)->GetReturnJustDown() || CPad::GetPad(0)->ButtonCrossJustDown())
            {
                DisplayTheMouse = false;
                EnterMenuOption = true;
            }
        }

        if (CPad::GetPad(0)->GetLeftMouseButtonJustUp())
        {
            if (MouseInBounds == STANDARD_MENU_ITEM)
            {
                if (CurrentScreen == SCR_MAP)
                {
                    if (MousePosY > StretchY(388.0f))
                        EnterMenuOption = true;
                }
                else if (DisplayTheMouse)
                    EnterMenuOption = true;
            }
        }

        if (CPad::GetPad(0)->GetLeftMouseButtonOn())
        {
            switch (MouseInBounds)
            {
            case BRIGHTNESS_UP_MENU_ITEM:
            case LOD_UP_MENU_ITEM:
            case MUSVOL_UP_MENU_ITEM:
            case SFXVOL_UP_MENU_ITEM:
            case MS_SPD_UP_MENU_ITEM:
                CheckSliderMovement(1);
                break;
            case BRIGHTNESS_DN_MENU_ITEM:
            case LOD_DN_MENU_ITEM:
            case MUSVOL_DN_MENU_ITEM:
            case SFXVOL_DN_MENU_ITEM:
            case MS_SPD_DN_MENU_ITEM:
                CheckSliderMovement(-1);
                break;
            }
        }

        if (CPad::GetPad(0)->GetLeftMouseButtonJustDown() || CPad::GetPad(0)->GetLeftArrowJustDown() ||
            CPad::GetPad(0)->GetRightArrowJustDown() || CPad::GetPad(0)->DPadLeftJustDown() ||
            CPad::GetPad(0)->DPadRightJustDown() || CPad::GetPad(0)->GetMouseWheelForwardJustDown() ||
            CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_SLIDER_SFXVOLUME:
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_NOISE_TEST, 0.0f, 1.0f);
                break;
            case MENUOPT_SLIDER_BRIGHTNESS:
            case MENUOPT_SLIDER_MUSICVOLUME:
            case MENUOPT_SLIDER_LOD:
            case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                break;
            }
        }

        if (CPad::GetPad(0)->ButtonTriangleJustDown() || CPad::GetPad(0)->GetEscapeJustDown())
        {
            if (CurrentScreen != SCR_DELETE_WARNING && CurrentScreen != SCR_SAVEGAMELIST &&
                CurrentScreen != SCR_SAVE_WARNING_SCR && CurrentScreen != SCR_SAVE_AND_CHEAT_SCR &&
                CurrentScreen != SCR_MAINMENU && CurrentScreen != SCR_PAUSEMENU && CurrentScreen != SCR_QUITTING_TO_OS)
            {
                DisplayTheMouse = false;
                GoBackOneMenu = true;
            }
        }

        if (GoDownMenu || GoUpMenu || EnterMenuOption)
            GoBackOneMenu = false;
    }

    LeftRight = 0;

    // the original calls GetPad(0) twice for the walk input, as calling the static GetPad through a pad does
    if (LIB_KeyboardIsDown(KK_ARROWLEFT) || CPad::GetPad(0)->GetPad(0)->GetPedWalkLeftRight() < 0 ||
        CPad::GetPad(0)->DPadLeftDown())
    {
        static UInt32 LastKeyPress;

        if (GETTIMEINMILLISECONDS() - LastKeyPress > 200)
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_SCROLL_STATS:
            case MENUOPT_SLIDER_BRIGHTNESS:
            case MENUOPT_SLIDER_MUSICVOLUME:
            case MENUOPT_SLIDER_SFXVOLUME:
            case MENUOPT_SLIDER_LOD:
            case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                LeftRight = -1;
                break;
            }
            LastKeyPress = GETTIMEINMILLISECONDS();
        }
    }
    else if (LIB_KeyboardIsDown(KK_ARROWRIGHT) || CPad::GetPad(0)->GetPad(0)->GetPedWalkLeftRight() > 0 ||
             CPad::GetPad(0)->DPadRightDown())
    {
        static UInt32 LastKeyPress;

        if (GETTIMEINMILLISECONDS() - LastKeyPress > 200)
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_SCROLL_STATS:
            case MENUOPT_SLIDER_BRIGHTNESS:
            case MENUOPT_SLIDER_MUSICVOLUME:
            case MENUOPT_SLIDER_SFXVOLUME:
            case MENUOPT_SLIDER_LOD:
            case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                LeftRight = 1;
                break;
            }
            LastKeyPress = GETTIMEINMILLISECONDS();
        }
    }

    if (CPad::GetPad(0)->GetMouseWheelForwardJustDown())
    {
        if (CurrentScreen != SCR_MAP)
            LeftRight = 1;
    }
    else if (CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
    {
        if (CurrentScreen != SCR_MAP)
            LeftRight = -1;
    }

    if (CheckFrontEndRightInput())
    {
        LeftRight = 1;
        DisplayTheMouse = false;
    }
    else if (CheckFrontEndLeftInput())
    {
        LeftRight = -1;
        DisplayTheMouse = false;
    }

    ProcessUserInput(GoDownMenu, GoUpMenu, EnterMenuOption, GoBackOneMenu, LeftRight);
}

void CMenuManager::RedefineScreenUserInput(bool8 *EnterMenuOption, bool8 *GoBackOneMenu)
{
    if (m_EditingControlOptions)
        return;

    uint8 max_list_items;

    if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
    {
        if (RedefiningControls)
            max_list_items = 25;
        else if (m_ControlMethod)
            max_list_items = 28;
        else
            max_list_items = 22;
    }

    if (CPad::GetPad(0)->GetReturnJustDown() || CPad::GetPad(0)->ButtonCrossJustDown())
    {
        DisplayTheMouse = false;
        *EnterMenuOption = true;
    }

    if (CPad::GetPad(0)->GetBackspaceJustDown() && CurrentScreen == SCR_CONTROLLER_REDEFINE && !JustExitedRedefine)
    {
        MouseInBounds = NO_SELECTION;
        m_EditingControlOptions = true;
        m_bJustEnteredOption = true;
        m_DeleteAllBoundControls = true;
        pControlEdit = &m_KeyPressedCode;
    }
    else
        JustExitedRedefine = false;

    static UInt32 LastPressed;

    if (GETTIMEINMILLISECONDS() - LastPressed > 200)
    {
        for (Int8 counta = 0; counta < 5; counta++)
            key_pressed[counta] = false;

        LastPressed = GETTIMEINMILLISECONDS();
    }

    bool8 CursorMovement = false;

    if (LIB_KeyboardIsDown(KK_ARROWUP) || CPad::GetPad(0)->DPadUpJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = false;
    }
    else if (CPad::GetPad(0)->GetMouseWheelForwardJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = true;
    }

    if (CursorMovement)
    {
        if (!key_pressed[2])
        {
            key_pressed[2] = true;
            LastPressed = GETTIMEINMILLISECONDS();

            if (ListSelection == 0)
                ListSelection = max_list_items - 1;
            else if (ListSelection > 0)
                ListSelection--;
        }
    }
    else
        key_pressed[2] = false;

    CursorMovement = false;

    if (LIB_KeyboardIsDown(KK_ARROWDOWN) || CPad::GetPad(0)->DPadDownJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = false;
    }
    else if (CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = true;
    }

    if (CursorMovement)
    {
        if (!key_pressed[3])
        {
            key_pressed[3] = true;
            LastPressed = GETTIMEINMILLISECONDS();

            if (ListSelection == max_list_items - 1)
                ListSelection = 0;
            else if (ListSelection < max_list_items - 1)
                ListSelection++;
        }
    }
    else
        key_pressed[3] = false;

    if (CPad::GetPad(0)->GetEscapeJustDown() || CPad::GetPad(0)->ButtonTriangleJustDown())
    {
        DisplayTheMouse = false;
        *GoBackOneMenu = true;
    }

    if (CPad::GetPad(0)->GetLeftMouseButtonJustDown())
    {
        if (MouseInBounds == BACK_MENU_ITEM)
            *GoBackOneMenu = true;
    }

    if (CPad::GetPad(0)->GetLeftMouseButtonJustDown())
    {
        if (MouseInBounds == GAME_SELECTION)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
            MouseInBounds = GAME_CLICK_SELECTION;
        }
    }

    if (*GoBackOneMenu)
    {
        if (!MenuIsAbleToQuit)
            DisplayWarningScreenForUnboundControls = REDEFINE_ERROR_UNBOUND_GENERAL;
        else
        {
            // check the other screen's controls too: bOppositeScreen counts its unbound actions without drawing
            RedefiningControls = !RedefiningControls;

            DrawControllerBound(69, true);

            if (!MenuIsAbleToQuit)
                DisplayWarningScreenForUnboundControls =
                    !RedefiningControls ? REDEFINE_ERROR_UNBOUND_FOOT : REDEFINE_ERROR_UNBOUND_VEHICLE;
        }
    }
}

void CMenuManager::DrawQuitGameScreen()
{
    DisplayTheMouse = false;

    CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));

    SaveSettings();

    RsEventHandler(rsQUITAPP, NULL);
}

void CMenuManager::DrawControllerSetupScreen()
{
    GxtChar *ControllerList[44];

    ControllerList[CONT_FIRE] = TheText.Get("FEC_FIR");
    ControllerList[CONT_FIRE_ALT] = TheText.Get("FEC_FIA");
    ControllerList[CONT_NEXT_WEP] = TheText.Get("FEC_NWE");
    ControllerList[CONT_PREV_WEP] = TheText.Get("FEC_PWE");

    if (RedefiningControls == REDEFINE_FOOT)
    {
        ControllerList[CONT_FORWARD] = TheText.Get("FEC_FOR");
        ControllerList[CONT_BACKWARD] = TheText.Get("FEC_BAC");
        ControllerList[CONT_CONVERSATION_YES] = TheText.Get("FEC_COY");
    }
    else
    {
        ControllerList[CONT_FORWARD] = TheText.Get("FEC_ACC");
        ControllerList[CONT_BACKWARD] = TheText.Get("FEC_BRA");
        ControllerList[CONT_CONVERSATION_YES] = TheText.Get("FEC_TSK");
    }

    ControllerList[CONT_LEFT] = TheText.Get("FEC_LEF");
    ControllerList[CONT_RIGHT] = TheText.Get("FEC_RIG");
    ControllerList[CONT_UP] = TheText.Get("FEC_PLU");
    ControllerList[CONT_DOWN] = TheText.Get("FEC_PLD");
    ControllerList[CONT_CONVERSATION_NO] = TheText.Get("FEC_CON");
    ControllerList[CONT_GROUP_CONTROL_FWD] = TheText.Get("FEC_GPF");
    ControllerList[CONT_GROUP_CONTROL_BWD] = TheText.Get("FEC_GPB");
    ControllerList[CONT_ZOOM_IN] = TheText.Get("FEC_ZIN");
    ControllerList[CONT_ZOOM_OUT] = TheText.Get("FEC_ZOT");
    ControllerList[CONT_VEHICLE_ENTER_EXIT] = TheText.Get("FEC_EEX");
    ControllerList[CONT_CHANGE_RADIO_STATION_UP] = TheText.Get("FEC_RSC");
    ControllerList[CONT_CHANGE_RADIO_STATION_DN] = TheText.Get("FEC_RSP");
    ControllerList[CONT_RADIO_TRACK_SKIP] = TheText.Get("FEC_RTS");
    ControllerList[CONT_HORN] = TheText.Get("FEC_HRN");
    ControllerList[CONT_SUBMISSIONS] = TheText.Get("FEC_SUB");
    ControllerList[CONT_CAMERA] = TheText.Get("FEC_CMR");
    ControllerList[CONT_JUMPING] = TheText.Get("FEC_JMP");
    ControllerList[CONT_SPRINT] = TheText.Get("FEC_SPN");
    ControllerList[CONT_HANDBRAKE] = TheText.Get("FEC_HND");
    ControllerList[CONT_TARGET] = TheText.Get("FEC_TAR");
    ControllerList[CONT_DUCK] = TheText.Get("FEC_CRO");
    ControllerList[CONT_ANSWER_PHONE] = TheText.Get("FEC_ANS");
    ControllerList[CONT_WALK] = TheText.Get("FEC_PDW");
    ControllerList[CONT_TURRETLEFT] = TheText.Get("FEC_TFL");
    ControllerList[CONT_TURRETRIGHT] = TheText.Get("FEC_TFR");
    ControllerList[CONT_TURRETUP] = TheText.Get("FEC_TFU");
    ControllerList[CONT_TURRETDOWN] = TheText.Get("FEC_TFD");
    ControllerList[CONT_LOOKBEHIND] = TheText.Get("FEC_LBA");
    ControllerList[CONT_MOUSELOOK] = TheText.Get("FEC_VML");
    ControllerList[CONT_LOOKLEFT] = TheText.Get("FEC_LOL");
    ControllerList[CONT_LOOKRIGHT] = TheText.Get("FEC_LOR");
    ControllerList[CONT_1RST_PERSON_LOOK_DN] = TheText.Get("FEC_LUD");
    ControllerList[CONT_1RST_PERSON_LOOK_UP] = TheText.Get("FEC_LDU");
    ControllerList[CONT_CAM_CENTRE] = TheText.Get("FEC_CEN");
    ControllerList[NUM_OF_CLASSIC_ACTIONS] = NULL;

    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetScale(StretchY(1.7f));
    CFont::SetEdge(0);
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
    CFont::SetOrientation(FO_RIGHT);

    if (m_ControlMethod == 0)
        CFont::PrintString(RsGlobal.screenWidth - StretchX(48.0f), StretchY(11.0f), TheText.Get("FET_SCN"));
    else
        CFont::PrintString(RsGlobal.screenWidth - StretchX(48.0f), StretchY(11.0f), TheText.Get("FET_CCN"));

    CFont::SetOrientation(FO_LEFT);

    uint8 NewLineSize;

    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        CFont::PrintString(StretchX(48.0f), StretchY(11.0f), TheText.Get("FET_CFT"));

        if (m_ControlMethod == 0)
            NewLineSize = 15;
        else
            NewLineSize = 11;
        break;
    case REDEFINE_CAR:
        CFont::PrintString(StretchX(48.0f), StretchY(11.0f), TheText.Get("FET_CCR"));
        NewLineSize = 13;
        break;
    default:
        NewLineSize = 0;
        break;
    }

    CSprite2d::DrawRect(CRect(StretchX(20.0f), StretchY(50.0f), RsGlobal.screenWidth - StretchX(20.0f),
                              RsGlobal.screenHeight - StretchY(50.0f)),
                        CRGBA(49, 101, 148, 100));

    // ypos counts the rows beside i (both const 0 in the DWARF): IndVars merges the two counters, which leaves
    // ypos's uses zero-extending the counter in their own blocks (uxtb + smlabb), as in the original.
    uint8 ypos = 0;

    int max_action;

    if (RedefiningControls)
        max_action = 25;
    else
    {
        if (m_ControlMethod == 0)
            max_action = 22;
        else
            max_action = 28;
    }

    for (uint8 i = 0; i < max_action; i++)
    {
        if (!m_EditingControlOptions && MousePosX > StretchX(20.0f) && MousePosX < StretchX(600.0f) &&
            MousePosY > StretchY(ypos * NewLineSize + 69) &&
            MousePosY < StretchY(ypos * NewLineSize + NewLineSize + 69))
        {
            CurrentMouseOption = i;

            if (oldMousePosX != MousePosX || oldMousePosY != MousePosY)
                ListSelection = i;

            if (MouseInBounds == GAME_CLICK_SELECTION)
            {
                if (ListSelection == i)
                {
                    MouseInBounds = NO_SELECTION;
                    m_EditingControlOptions = true;
                    m_bJustEnteredOption = true;
                    pControlEdit = &m_KeyPressedCode;
                }
            }
            else
                MouseInBounds = NO_SELECTION;
        }

        // the same colour either way, as in the original
        if (ypos != ListSelection)
            CFont::SetColor(CRGBA(74, 90, 107, 255));
        else
            CFont::SetColor(CRGBA(74, 90, 107, 255));

        CFont::SetScale(StretchY(0.6f));
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetWrapx(RsGlobal.screenWidth + StretchX(100.0f));

        switch (RedefiningControls)
        {
        case REDEFINE_FOOT:
            CFont::PrintString(StretchX(40.0f), StretchY(ypos * NewLineSize + 69),
                               ControllerList[ControllerActionsAvailableOnFoot[i]]);
            break;
        case REDEFINE_CAR:
            CFont::PrintString(StretchX(40.0f), StretchY(ypos * NewLineSize + 69),
                               ControllerList[ControllerActionsAvailableInCar[i]]);
            break;
        }

        ypos++;
    }

    DrawControllerBound(69, false);

    if (!m_EditingControlOptions)
    {
        CFont::SetScale(StretchY(1.0f));

        if (MousePosX < StretchX(35.0f) + StretchX(CFont::GetStringWidth(TheText.Get("FEDS_TB"), true, false)) &&
            MousePosX > StretchX(15.0f) && MousePosY > RsGlobal.screenHeight - StretchY(33.0f) &&
            MousePosY < RsGlobal.screenHeight - StretchY(10.0f))
            MouseInBounds = BACK_MENU_ITEM;
        else if (MousePosX > StretchX(20.0f) && MousePosX < StretchX(600.0f) && MousePosY > StretchY(48.0f) &&
                 MousePosY < RsGlobal.screenHeight - StretchY(33.0f))
            MouseInBounds = GAME_SELECTION;
        else
            MouseInBounds = NO_SELECTION;
    }

    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetScale(StretchY(1.0f));
    CFont::SetOrientation(FO_LEFT);
    CFont::SetEdge(0);
    CFont::SetColor(CRGBA(74, 90, 107, 255));
    CFont::PrintString(StretchX(33.0f), RsGlobal.screenHeight - StretchY(38.0f), TheText.Get("FEDS_TB"));
}

void CMenuManager::DrawContollerScreenExtraText(int StartingYPos)
{
    int x_pos;
    uint32 NumOptions = 0;
    int OptionToDisplay;
    int CurrentYPos = StartingYPos;
    GxtChar *ControllerActionText;

    uint8 NewLineSize;

    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        if (m_ControlMethod == 0)
        {
            NewLineSize = 15;
            NumOptions = 22;
        }
        else
        {
            NewLineSize = 11;
            NumOptions = 28;
        }
        break;
    case REDEFINE_CAR:
        NewLineSize = 13;
        NumOptions = 25;
        break;
    default:
        return;
    }

    for (OptionToDisplay = 0; OptionToDisplay < NumOptions; OptionToDisplay++)
    {
        x_pos = StretchX(240.0f);
        GxtChar *NoOptionSetText;
        UInt32 TimeForFlash = 1500;  // DWARF: const 1500, unused
        int8 OptionOrderToDisplay;
        int8 NumOfOptionsFoundWithOrder;

        for (OptionOrderToDisplay = FIRST; OptionOrderToDisplay < NUM_OR_ORDER_STATES; OptionOrderToDisplay++)
        {
            ControllerActionText = ControlsManager.GetControllerSettingTextWithOrderNumber(
                (e_ControllerAction)OptionToDisplay, (eContSetOrder)OptionOrderToDisplay);

            if (ControllerActionText)
            {
                CFont::PrintString(x_pos, StretchY(CurrentYPos), ControllerActionText);
                x_pos += StretchX(75.0f);
            }
        }

        if (OptionToDisplay == CurrentOption)
        {
            if (m_EditingControlOptions)
            {
                static bool ColourSwitch = false;
                static UInt32 LastFlash = 0;

                if (GETTIMEINMILLISECONDS() - LastFlash > 150)
                {
                    ColourSwitch = !ColourSwitch;
                    LastFlash = GETTIMEINMILLISECONDS();
                }

                if (ColourSwitch)
                {
                    CFont::SetColor(CRGBA(0, 0, 0, 255));
                    NoOptionSetText = TheText.Get("FEC_QUE");
                    CFont::PrintString(x_pos, CurrentYPos, NoOptionSetText);
                    CFont::SetColor(CRGBA(74, 90, 107, 255));
                }
            }
        }

        CurrentYPos += NewLineSize;
    }

    GxtChar *ErrText;  // from the DWARF (line 992, no location): its use isn't in the code
}

void CMenuManager::DrawControllerBound(uint16 StartingYPos, bool bOppositeScreen)
{
    uint8 NewLineSize;

    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        if (m_ControlMethod == 0)
            NewLineSize = 15;
        else
            NewLineSize = 11;
        break;
    // default before case 1: the DWARF's NewLineSize is DW_AT_const_value 13, the one constant dbg.value left;
    // SimplifyCFG drops the dbg.value of whichever empty case block comes first (0 is left with case 1 first)
    default:
        NewLineSize = 0;
        break;
    case REDEFINE_CAR:
        NewLineSize = 13;
        break;
    }

    int x_pos;
    int OptionToDisplay = 0;
    int OptionProcessing = 0;
    int CurrentYPos = StretchY(StartingYPos);
    GxtChar *ControllerActionText;
    uint8 NumOptions;

    // rows of ControllerActionsAvailableOnFoot/InCar to list: with mouse and keyboard (m_ControlMethod 0) the
    // on-foot screen stops before the last six (the look actions, CONT_CAM_CENTRE and CONT_FIRE_ALT: the mouse does those)
    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        if (m_ControlMethod == 0)
            NumOptions = 22;
        else
            NumOptions = 28;
        break;
    case REDEFINE_CAR:
        NumOptions = 25;
        break;
    }

    // a second OptionProcessing = 0 before line 1067's call: the DWARF's OptionProcessing has a constant-0 location
    // in the tail-call path that skips the loop (a dbg.value after the call would be dropped with the tail call)
    OptionProcessing = 0;

    StretchY(StartingYPos);

    while (OptionProcessing < NumOptions)
    {
        x_pos = StretchX(270.0f);
        GxtChar *NoOptionSetText;
        UInt32 TimeForFlash = 1500;
        int OptionOrderToDisplay;
        int NumOfOptionsFoundWithOrder;

        CFont::SetColor(CRGBA(255, 255, 255, 255));

        switch (RedefiningControls)
        {
        case REDEFINE_FOOT:
            switch (ControllerActionsAvailableOnFoot[OptionProcessing])
            {
            case CONT_FIRE:
                OptionToDisplay = PED_FIREWEAPON;
                break;
            case CONT_FIRE_ALT:
                OptionToDisplay = PED_FIREWEAPON_ALT;
                break;
            case CONT_NEXT_WEP:
                OptionToDisplay = PED_CYCLE_WEAPON_RIGHT;
                break;
            case CONT_PREV_WEP:
                OptionToDisplay = PED_CYCLE_WEAPON_LEFT;
                break;
            case CONT_FORWARD:
                OptionToDisplay = GO_FORWARD;
                break;
            case CONT_BACKWARD:
                OptionToDisplay = GO_BACK;
                break;
            case CONT_LEFT:
                OptionToDisplay = GO_LEFT;
                break;
            case CONT_RIGHT:
                OptionToDisplay = GO_RIGHT;
                break;
            case CONT_CONVERSATION_YES:
                OptionToDisplay = CONVERSATION_YES;
                break;
            case CONT_CONVERSATION_NO:
                OptionToDisplay = CONVERSATION_NO;
                break;
            case CONT_GROUP_CONTROL_FWD:
                OptionToDisplay = GROUP_CONTROL_FWD;
                break;
            case CONT_GROUP_CONTROL_BWD:
                OptionToDisplay = GROUP_CONTROL_BWD;
                break;
            case CONT_ZOOM_IN:
                OptionToDisplay = PED_SNIPER_ZOOM_IN;
                break;
            case CONT_ZOOM_OUT:
                OptionToDisplay = PED_SNIPER_ZOOM_OUT;
                break;
            case CONT_VEHICLE_ENTER_EXIT:
                OptionToDisplay = VEHICLE_ENTER_EXIT;
                break;
            case CONT_CHANGE_RADIO_STATION_UP:
                OptionToDisplay = -1;
                break;
            case CONT_CHANGE_RADIO_STATION_DN:
                OptionToDisplay = -1;
                break;
            case CONT_RADIO_TRACK_SKIP:
                OptionToDisplay = -1;
                break;
            case CONT_HORN:
                OptionToDisplay = -1;
                break;
            case CONT_SUBMISSIONS:
                OptionToDisplay = -1;
                break;
            case CONT_CAMERA:
                OptionToDisplay = CAMERA_CHANGE_VIEW_ALL_SITUATIONS;
                break;
            case CONT_JUMPING:
                OptionToDisplay = PED_JUMPING;
                break;
            case CONT_SPRINT:
                OptionToDisplay = PED_SPRINT;
                break;
            case CONT_HANDBRAKE:
                OptionToDisplay = -1;
                break;
            case CONT_TARGET:
                OptionToDisplay = PED_LOCK_TARGET;
                break;
            case CONT_DUCK:
                OptionToDisplay = PED_DUCK;
                break;
            case CONT_ANSWER_PHONE:
                OptionToDisplay = PED_ANSWER_PHONE;
                break;
            case CONT_WALK:
                OptionToDisplay = PED_WALK;
                break;
            case CONT_TURRETLEFT:
                OptionToDisplay = -1;
                break;
            case CONT_TURRETRIGHT:
                OptionToDisplay = -1;
                break;
            case CONT_TURRETUP:
                OptionToDisplay = -1;
                break;
            case CONT_TURRETDOWN:
                OptionToDisplay = -1;
                break;
            case CONT_LOOKBEHIND:
                OptionToDisplay = PED_LOOKBEHIND;
                break;
            case CONT_MOUSELOOK:
                OptionToDisplay = -1;
                break;
            case CONT_LOOKLEFT:
                // if/else, not a ternary: the original's OptionToDisplay has no location for the select (a ternary's
                // store adds a register location before the phi's spill)
                if (m_ControlMethod == 0)
                    OptionToDisplay = -1;
                else
                    OptionToDisplay = PED_1RST_PERSON_LOOK_LEFT;
                break;
            case CONT_LOOKRIGHT:
                if (m_ControlMethod == 0)
                    OptionToDisplay = -1;
                else
                    OptionToDisplay = PED_1RST_PERSON_LOOK_RIGHT;
                break;
            case CONT_1RST_PERSON_LOOK_UP:
                OptionToDisplay = PED_1RST_PERSON_LOOK_UP;
                break;
            case CONT_1RST_PERSON_LOOK_DN:
                OptionToDisplay = PED_1RST_PERSON_LOOK_DOWN;
                break;
            case CONT_CAM_CENTRE:
                OptionToDisplay = PED_CENTER_CAMERA_BEHIND_PLAYER;
                break;
            }
            break;
        case REDEFINE_CAR:
            switch (ControllerActionsAvailableInCar[OptionProcessing])
            {
            case CONT_FIRE:
                OptionToDisplay = VEHICLE_FIREWEAPON;
                break;
            case CONT_FIRE_ALT:
                OptionToDisplay = VEHICLE_FIREWEAPON_ALT;
                break;
            case CONT_NEXT_WEP:
                OptionToDisplay = -1;
                break;
            case CONT_PREV_WEP:
                OptionToDisplay = -1;
                break;
            case CONT_FORWARD:
                OptionToDisplay = VEHICLE_ACCELERATE;
                break;
            case CONT_BACKWARD:
                OptionToDisplay = VEHICLE_BRAKE;
                break;
            case CONT_LEFT:
                OptionToDisplay = VEHICLE_STEER_LEFT;
                break;
            case CONT_RIGHT:
                OptionToDisplay = VEHICLE_STEER_RIGHT;
                break;
            case CONT_UP:
                OptionToDisplay = VEHICLE_STEER_UP;
                break;
            case CONT_DOWN:
                OptionToDisplay = VEHICLE_STEER_DOWN;
                break;
            case CONT_CONVERSATION_YES:
                OptionToDisplay = CONVERSATION_YES;
                break;
            case CONT_CONVERSATION_NO:
                OptionToDisplay = -1;
                break;
            case CONT_GROUP_CONTROL_FWD:
                OptionToDisplay = -1;
                break;
            case CONT_GROUP_CONTROL_BWD:
                OptionToDisplay = -1;
                break;
            case CONT_ZOOM_IN:
                OptionToDisplay = -1;
                break;
            case CONT_ZOOM_OUT:
                OptionToDisplay = -1;
                break;
            case CONT_VEHICLE_ENTER_EXIT:
                OptionToDisplay = VEHICLE_ENTER_EXIT;
                break;
            case CONT_CHANGE_RADIO_STATION_UP:
                OptionToDisplay = VEHICLE_RADIO_STATION_UP;
                break;
            case CONT_CHANGE_RADIO_STATION_DN:
                OptionToDisplay = VEHICLE_RADIO_STATION_DOWN;
                break;
            case CONT_RADIO_TRACK_SKIP:
                OptionToDisplay = VEHICLE_RADIO_TRACK_SKIP;
                break;
            case CONT_HORN:
                OptionToDisplay = VEHICLE_HORN;
                break;
            case CONT_SUBMISSIONS:
                OptionToDisplay = TOGGLE_SUBMISSIONS;
                break;
            case CONT_CAMERA:
                OptionToDisplay = CAMERA_CHANGE_VIEW_ALL_SITUATIONS;
                break;
            case CONT_JUMPING:
                OptionToDisplay = -1;
                break;
            case CONT_SPRINT:
                OptionToDisplay = -1;
                break;
            case CONT_HANDBRAKE:
                OptionToDisplay = VEHICLE_HANDBRAKE;
                break;
            case CONT_TARGET:
                OptionToDisplay = -1;
                break;
            case CONT_DUCK:
                OptionToDisplay = -1;
                break;
            case CONT_ANSWER_PHONE:
                OptionToDisplay = -1;
                break;
            case CONT_WALK:
                OptionToDisplay = -1;
                break;
            case CONT_TURRETLEFT:
                OptionToDisplay = VEHICLE_TURRETLEFT;
                break;
            case CONT_TURRETRIGHT:
                OptionToDisplay = VEHICLE_TURRETRIGHT;
                break;
            case CONT_TURRETUP:
                OptionToDisplay = VEHICLE_TURRETDOWN;
                break;
            case CONT_TURRETDOWN:
                OptionToDisplay = VEHICLE_TURRETUP;
                break;
            case CONT_LOOKBEHIND:
                OptionToDisplay = VEHICLE_LOOKBEHIND;
                break;
            case CONT_MOUSELOOK:
                OptionToDisplay = VEHICLE_MOUSELOOK;
                break;
            case CONT_LOOKLEFT:
                OptionToDisplay = VEHICLE_LOOKLEFT;
                break;
            case CONT_LOOKRIGHT:
                OptionToDisplay = VEHICLE_LOOKRIGHT;
                break;
            case CONT_1RST_PERSON_LOOK_UP:
                OptionToDisplay = -1;
                break;
            case CONT_1RST_PERSON_LOOK_DN:
                OptionToDisplay = -1;
                break;
            case CONT_CAM_CENTRE:
                OptionToDisplay = -1;
                break;
            }
            break;
        }

        // textcolour is never read: the DWARF's location list is 255 from line 1184's test, 0 from the join after it
        Int32 textcolour = 255;

        if (ListSelection == OptionProcessing && !bOppositeScreen)
        {
            // ListSelection, not OptionProcessing (equal here): GVN replaces the load with OptionProcessing only after
            // InstCombine has removed the latch's merge phi, so the mul becomes the counter's newest use and LSR
            // bases the row IV on StartingYPos + 1 as the original does (OptionProcessing gives StartingYPos)
            Int16 TopBox = StartingYPos + ListSelection * NewLineSize + 1;

            CSprite2d::DrawRect(CRect(StretchX(260.0f), StretchY(TopBox), RsGlobal.screenWidth - StretchX(20.0f),
                                      StretchY(TopBox + 10)),
                                CRGBA(172, 203, 241, 255));
            CFont::SetColor(CRGBA(255, 255, 255, 255));
        }

        textcolour = 0;

        CFont::SetOrientation(FO_LEFT);
        CFont::SetScale(StretchY(0.6f));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetWrapx(RsGlobal.screenWidth + StretchX(100.0f));

        NumOfOptionsFoundWithOrder = 0;

        for (OptionOrderToDisplay = FIRST; OptionOrderToDisplay < NUM_OR_ORDER_STATES && OptionToDisplay != -1 &&
                                           !(m_DeleteAllNextDefine && OptionProcessing == ListSelection);
             OptionOrderToDisplay++)
        {
            ControllerActionText = ControlsManager.GetControllerSettingTextWithOrderNumber(
                (e_ControllerAction)OptionToDisplay, (eContSetOrder)OptionOrderToDisplay);

            if (ControllerActionText)
                NumOfOptionsFoundWithOrder++;

            if (ControllerActionText)
            {
                if (!bOppositeScreen)
                    CFont::PrintString(x_pos, CurrentYPos, ControllerActionText);

                x_pos += StretchX(75.0f);
            }
        }

        // OptionToDisplay -1: an action this screen lists without bindings; -2 is never set here, so FEC_CMP's branch
        // is dead
        if (OptionToDisplay != -1)
        {
            if (OptionToDisplay == -2)
            {
                CFont::SetColor(CRGBA(0, 0, 0, 255));

                if (!bOppositeScreen)
                    CFont::PrintString(x_pos, CurrentYPos, TheText.Get("FEC_CMP"));
            }
            else if (NumOfOptionsFoundWithOrder == 0)
            {
                MenuIsAbleToQuit = false;

                if (OptionProcessing != ListSelection)
                {
                    CFont::SetColor(CRGBA(200, 50, 50, 255));

                    if (!bOppositeScreen)
                        CFont::PrintString(x_pos, CurrentYPos, TheText.Get("FEC_UNB"));
                }
                else if (!m_EditingControlOptions)
                {
                    CFont::SetColor(CRGBA(200, 50, 50, 255));

                    if (!bOppositeScreen)
                        CFont::PrintString(x_pos, CurrentYPos, TheText.Get("FEC_UNB"));
                }
            }
        }

        // line 1248's columns: ListSelection loaded at 25, the branch at the && at 39 (OptionProcessing==ListSelection
        // && ..., depth 2); the -1 and -2 paths load ListSelection on this line and compare it on FET_EIG's (1285:7),
        // so FET_EIG is this if's else. The rest of the condition folds away (unconfirmed: any test that is false
        // for -1 and -2 and known true after the != -1, != -2 tests above gives the same code)
        if (OptionProcessing == ListSelection && OptionToDisplay != -1 && OptionToDisplay != -2)
        {
            OptionToChange = OptionToDisplay;

            if (m_EditingControlOptions)
            {
                static bool8 ColourSwitch = false;
                static UInt32 LastFlash = 0;

                if (GETTIMEINMILLISECONDS() - LastFlash > 150)
                {
                    ColourSwitch = !ColourSwitch;
                    LastFlash = GETTIMEINMILLISECONDS();
                }

                if (ColourSwitch)
                {
                    CFont::SetColor(CRGBA(0, 0, 0, 255));
                    NoOptionSetText = TheText.Get("FEC_QUE");

                    if (!bOppositeScreen)
                        CFont::PrintString(x_pos, CurrentYPos, NoOptionSetText);
                }

                if (!m_DeleteAllBoundControls)
                    DisplayHelperText((char *)"FET_RIG");
                else
                    DisplayHelperText((char *)"FET_CIG");

                CanBeDefined = true;
            }
            else
            {
                DisplayHelperText((char *)"FET_CIG");
                CanBeDefined = false;
                m_DeleteAllBoundControls = false;
            }
        }
        else if (OptionProcessing == ListSelection)
            DisplayHelperText((char *)"FET_EIG");

        OptionProcessing++;

        CurrentYPos = StretchY(StartingYPos + OptionProcessing * NewLineSize);
    }
}

void CMenuManager::CheckCodesForControls(int WhereInputHasCameFrom)
{
    int NumOfKeyBoardSettingsAlreadyFound = 0;
    int NumOfMouseSettingsAlreadyFound = 0;
    int NumOfJoySettingsAlreadyFound = 0;
    bool EnterSettingPart;
    bool EscapeKeyPressed = false;
    bool RestrictedKeyPressed = false;

    int Action = OptionToChange;

    eControllerType ArrayToEnter;

    if (WhereInputHasCameFrom == KEYBOARD)
    {
        switch (*pControlEdit)
        {
        case rsESC:
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
            EscapeKeyPressed = true;
            break;
        case 0:
        case rsF1:
        case rsF2:
        case rsF3:
        case rsF9:
        case rsRALT:
        case rsLEFT_WINDOW_KEY:
        case rsRIGHT_WINDOW_KEY:
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
            RestrictedKeyPressed = true;
            break;
        default:
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
            EnterSettingPart = true;
            ArrayToEnter = KEYBOARD;

            if (ControlsManager.GetControllerKeyAssociatedWithAction((e_ControllerAction)Action, KEYBOARD) != rsNULL)
            {
                if (ControlsManager.GetControllerKeyAssociatedWithAction((e_ControllerAction)Action, KEYBOARD) !=
                    *pControlEdit)
                    ArrayToEnter = OPTIONAL_EXTRA_KEY;
            }
            break;
        }
    }
    else if (WhereInputHasCameFrom == MOUSE)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        EnterSettingPart = true;
        ArrayToEnter = MOUSE;
    }
    else if (WhereInputHasCameFrom == JOY_STICK)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        EnterSettingPart = true;
        ArrayToEnter = JOY_STICK;
    }

    if (!EscapeKeyPressed && !RestrictedKeyPressed)
    {
        if (m_DeleteAllNextDefine)
        {
            for (int ArraytoClear = 0; ArraytoClear < MAX_WAYS_OF_CONTROL; ArraytoClear++)
                ControlsManager.ClearSettingsAssociatedWithAction((e_ControllerAction)OptionToChange,
                                                                  (eControllerType)ArraytoClear);

            m_DeleteAllNextDefine = false;
        }

        ControlsManager.ClearSettingsAssociatedWithAction((e_ControllerAction)Action, ArrayToEnter);

        if (WhereInputHasCameFrom == KEYBOARD)
        {
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, *pControlEdit, KEYBOARD);
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, *pControlEdit,
                                                           OPTIONAL_EXTRA_KEY);
            ControlsManager.SetControllerKeyAssociatedWithAction((e_ControllerAction)Action, *pControlEdit,
                                                                 ArrayToEnter);
        }
        else if (WhereInputHasCameFrom == MOUSE)
        {
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, MouseButtonJustClicked, MOUSE);
            ControlsManager.SetControllerKeyAssociatedWithAction((e_ControllerAction)Action, MouseButtonJustClicked,
                                                                 ArrayToEnter);
        }
        else if (WhereInputHasCameFrom == JOY_STICK)
        {
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, JoyButtonJustClicked, JOY_STICK);
            ControlsManager.SetControllerKeyAssociatedWithAction((e_ControllerAction)Action, JoyButtonJustClicked,
                                                                 ArrayToEnter);
        }

        m_KeyPressedCode = -1;
        pControlEdit = NULL;
        m_bJustEnteredOption = false;
        m_EditingControlOptions = false;

        SaveSettings();
    }

    else if (EscapeKeyPressed)
    {
        m_DeleteAllNextDefine = false;
        pControlEdit = NULL;
        m_KeyPressedCode = -1;
        m_bJustEnteredOption = false;
        m_EditingControlOptions = false;
    }
}

// PcSaveHelper's error codes come in groups, each with its own error screen
void CMenuManager::SaveLoadFileError_SetUpErrorScreen()
{
    switch (PcSaveHelper.GetErrorCode())
    {
    case DELETE_NOT_SUCCESS_OPEN_ERR:
    case DELETE_NOT_SUCCESS_WRITE_ERR:
    case DELETE_NOT_SUCCESS_CLOSE_ERR:
        SwitchToNewScreen(SCR_ERRORDELETING);
        break;
    case SAVE_NOT_SUCCESS_OPEN_ERR:
    case SAVE_NOT_SUCCESS_WRITE_ERR:
    case SAVE_NOT_SUCCESS_CLOSE_ERR:
        SwitchToNewScreen(SCR_ERRORSAVE_PC);
        break;
    case LOAD_NOT_SUCCESS_OPEN_ERR:
    case LOAD_NOT_SUCCESS_READ_ERR:
    case LOAD_NOT_SUCCESS_CLOSE_ERR:
        SwitchToNewScreen(SCR_ERRORLOAD_PC);
        break;
    case LOAD_NOT_SUCCESS_FILE_CORRUPT:
        SwitchToNewScreen(SCR_ERROR_LOAD_CORRUPT);
        break;
    }
}

bool8 CMenuManager::CheckHover(Int32 bleft, Int32 bright, Int32 btop, Int32 bbottom)
{
    if (MousePosX > bleft && MousePosX < bright && MousePosY > btop && MousePosY < bbottom)
        return true;

    return false;
}

void CMenuManager::CentreMousePointer()
{
    RwV2d CenterOfScreen;  // from the DWARF (no location): the body isn't in the Android build
}

void CMenuManager::SaveSettings()
{
    Menu_SaveSettings();
}

void CMenuManager::LoadSettings()
{
    Menu_LoadSettings();
}

void CMenuManager::SaveStatsToFile()
{
    Char *StatsString;
    char StatsDate[9];
    GxtChar *MissionName;
    FILE *fid;

    CFileMgr::SetDirMyDocuments();

    strcpy(StatsDate, "NO_DATE");

    if (CStats::LastMissionPassedName[0])
        MissionName = TheText.Get(CStats::LastMissionPassedName);
    else
        MissionName = TheText.Get("ITBEG");

    fid = fopen("stats.html", "w");

    if (fid)
    {
        fprintf(fid, "<title>Grand Theft Auto San Andreas Stats</title>\n");
        fprintf(
            fid,
            "<body bgcolor=\"#000000\" leftmargin=\"10\" topmargin=\"10\" marginwidth=\"10\" marginheight=\"10\">\n");
        fprintf(fid, "<table width=\"560\" align=\"center\" border=\"0\" cellpadding=\"5\" cellspacing=\"0\">\n");
        fprintf(fid, "<tr align=\"center\" valign=\"top\"> \n");
        fprintf(
            fid,
            "<td height=\"59\" colspan=\"2\" bgcolor=\"#000000\"><div align=\"center\"><font color=\"#FFFFFF\" size=\"5\" face=\"Arial, \n");
        fprintf(
            fid,
            "Helvetica, sans-serif\">-------------------------------------------------------------------</font><font \n");
        fprintf(fid, "size=\"5\" face=\"Arial, Helvetica, sans-serif\"><br>\n");
        fprintf(fid, "<strong><font color=\"#FFFFFF\">GRAND THEFT AUTO SAN ANDREAS ");
        fprintf(fid, "%s</font></strong><br><font\n", rwstrupr(GxtCharToAscii(TheText.Get("FEH_STA"), 0)));
        fprintf(
            fid,
            "color=\"#FFFFFF\">-------------------------------------------------------------------</font></font></div></td> </tr>\n");
        fprintf(
            fid,
            "<tr align=\"center\" valign=\"top\" bgcolor=\"#000000\">     <td height=\"22\" colspan=\"2\">&nbsp;</td>  </tr>\n");
        fprintf(fid, "<tr align=\"center\" valign=\"top\" bgcolor=\"#000000\"> \n");
        fprintf(
            fid,
            "<td height=\"40\" colspan=\"2\"> <p><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><strong><font color=\"#F0000C\" size=\"1\">%s: \n",
            GxtCharToAscii(TheText.Get("FES_DAT"), 0));
        fprintf(fid, "%s</font><br>        %s: </strong>", StatsDate, GxtCharToAscii(TheText.Get("FES_CMI"), 0));
        fprintf(fid, "%s<strong><br></strong> </font></p></td></tr>\n", rwstrupr(GxtCharToAscii(MissionName, 0)));
        fprintf(
            fid,
            "<tr align=\"center\" valign=\"top\" bgcolor=\"#000000\"> <td height=\"5\" colspan=\"2\"></td> </tr> <tr align=\"center\" valign=\"top\" bgcolor=\"#000000\"> \n");
        fprintf(
            fid,
            "<td height=\"10\" colspan=\"2\"></td> </tr> <tr align=\"center\" valign=\"top\" bgcolor=\"#000000\"> \n");
        fprintf(
            fid,
            "<td height=\"20\" colspan=\"2\"><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><strong>%s</strong>\n",
            GxtCharToAscii(TheText.Get("CRIMRA"), 0));

        GxtCharStrcpy(gGxtString, CStats::FindCriminalRatingString());
        StatsString = GxtCharToAscii(gGxtString, 0);

        fprintf(
            fid,
            "%s (%d)</font></td>  </tr>  <tr align=\"left\" valign=\"top\" bgcolor=\"#000000\"><td height=\"10\" colspan=\"2\"></td>  </tr>\n",
            StatsString, CStats::FindCriminalRatingNumber());

        for (uint8 CurrentStatOption = 0; CurrentStatOption < 8; CurrentStatOption++)
        {
            Int32 LinesWithStuff = CStats::ConstructStatLine(99999, CurrentStatOption);

            fprintf(
                fid,
                "</font></strong></div></td> </tr> <tr align=\"left\" valign=\"top\" bgcolor=\"#000000\">  <td height=\"25\" colspan=\"2\"></td> </tr>\n");
            fprintf(
                fid,
                "<tr align=\"left\" valign=\"top\"><td height=\"30\" bgcolor=\"#000000\"><font color=\"#009900\" size=\"4\" face=\"Arial, Helvetica, sans-serif\"><strong>\n");

            switch (CurrentStatOption)
            {
            case 0:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_PLA"), 0));
                break;
            case 1:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_MON"), 0));
                break;
            case 2:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_WEA"), 0));
                break;
            case 3:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_GAN"), 0));
                break;
            case 4:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_CRI"), 0));
                break;
            case 5:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_ACH"), 0));
                break;
            case 6:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_MIS"), 0));
                break;
            case 7:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_MSC"), 0));
                break;
            }

            fprintf(
                fid,
                "</strong></font></td> <td width=\"500\" align=\"right\" valign=\"middle\" bgcolor=\"#000000\"> <div align=\"right\"><strong><font color=\"#FF0CCC\">\n");

            for (Int32 Line = 0; Line < LinesWithStuff; Line++)
            {
                CStats::ConstructStatLine(Line, CurrentStatOption);

                StatsString = GxtCharToAscii(gGxtString, 0);

                if (StatsString[0])
                    fprintf(
                        fid,
                        "</font></strong></div></td> </tr> <tr align=\"left\" valign=\"top\" bgcolor=\"#000000\">  <td height=\"10\" colspan=\"2\"></td> </tr>\n");

                fprintf(
                    fid,
                    "<tr align=\"left\" valign=\"top\"><td width=\"500\" height=\"22\" bgcolor=\"#555555\"><font color=\"#FFFFFF\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><strong>\n");

                if (StatsString[0])
                    fprintf(fid, "%s", StatsString);
                else
                    fprintf(fid, " ");

                fprintf(
                    fid,
                    "</strong></font></td> <td width=\"500\" align=\"right\" valign=\"middle\" bgcolor=\"#555555\"> <div align=\"right\"><strong><font color=\"#FFFFFF\">\n");

                StatsString = GxtCharToAscii(gGxtString2, 0);

                if (CStats::m_ThisStatIsABarChart)
                {
                    float perc_value = atoi(StatsString);
                    perc_value = CMaths::Min(perc_value / 1000.0f * 100.0f, 100.0f);
                    sprintf(StatsString, "%0.0f%%", perc_value);
                }

                uint32 letter_count;

                for (uint32 letter_count = 0; StatsString[letter_count] != '\0'; letter_count++)
                {
                    if (StatsString[letter_count] == '|')
                        StatsString[letter_count] = 0xba;
                }

                fprintf(fid, "%s", StatsString);
            }
        }

        fprintf(
            fid,
            "</font></strong></div></td> </tr> <tr align=\"left\" valign=\"top\" bgcolor=\"#000000\">  <td height=\"10\" colspan=\"2\"></td> </tr>\n");
        fprintf(
            fid,
            "</table><br><table width=\"560\" border=\"0\"  align=\"center\" cellspacing=\"0\" cellpadding=\"5\"><tr align=\"center\" valign=\"middle\" bgcolor=\"#000000\">");
        fprintf(
            fid,
            "<td><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><a href=\"http://www.rockstargames.com/sanandreas\">rockstargames.com/sanandreas</a></font></td>\n");
        fprintf(
            fid,
            "<td><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><a href=\"http://www.rockstargames.com\">rockstargames.com</a></font></td>\n");
        fprintf(
            fid,
            "<td><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\">&nbsp;<a href=\"http://www.rockstarnorth.com\">rockstarnorth.com</a></font></td></tr>\n");
        fprintf(fid, "</table>\n</body>\n");

        fclose(fid);
    }

    CFileMgr::SetDir("");

    SetHelperText(HELPER_SAVED_STATS);
}

void CMenuManager::SetHelperText(int helper_type)
{
    CurrentHelperMessage = helper_type;
    DefaultsFadeCounter = 300;
}

void CMenuManager::ResetHelperText()
{
    CurrentHelperMessage = HELPER_NONE;
    DefaultsFadeCounter = 300;
}

void CMenuManager::DisplayHelperText(char *passedHelper)
{
    GxtChar *pHelperString;
    static bool ColourSwitch = false;
    static UInt32 LastFlash = 0;
    int fade_value = 255;

    if (CurrentScreen != SCR_MAP)
        CFont::SetScale(StretchY(0.6f));
    else
        CFont::SetScale(StretchY(0.5f));

    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetOrientation(FO_RIGHT);
    CFont::SetEdge(0);

    if (passedHelper)
    {
        pHelperString = TheText.Get(passedHelper);
        CFont::SetColor(CRGBA(255, 255, 255, 255));
        CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
    }
    else
    {
        // helper messages 0 and 1 stay; the others fade out from DefaultsFadeCounter (300, set with the message), 2
        // every 10 ms, and reset to 0 when it runs out
        if (CurrentHelperMessage == HELPER_NONE || CurrentHelperMessage == HELPER_APPLY)
            fade_value = 255;
        else
        {
            if (GETTIMEINMILLISECONDS() - LastFlash > 10)
            {
                LastFlash = GETTIMEINMILLISECONDS();
                DefaultsFadeCounter -= 2;
            }

            if (DefaultsFadeCounter <= 0)
                ResetHelperText();

            if (DefaultsFadeCounter > 255)
                fade_value = 255;
            else
                fade_value = DefaultsFadeCounter;
        }

        CFont::SetColor(CRGBA(255, 255, 255, fade_value));

        switch (CurrentHelperMessage)
        {
        case HELPER_SCAN_SUCCESS:
            pHelperString = TheText.Get("FEA_SCS");
            CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
            break;
        case HELPER_SCAN_FAILED:
            pHelperString = TheText.Get("FEA_SCF");
            CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
            break;
        case HELPER_DEFAULTS:
            pHelperString = TheText.Get("FET_HRD");
            CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
            break;
        case HELPER_ORIGINAL:
            pHelperString = TheText.Get("FET_RSO");
            CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
            break;
        case HELPER_SAVED_STATS:
            pHelperString = TheText.Get("FET_STS");
            CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
            break;
        case HELPER_APPLY:
            pHelperString = TheText.Get("FET_APP");
            CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
            break;
        default:
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_SCAN:
                pHelperString = TheText.Get("FEH_SNC");
                CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
                break;
            case MENUOPT_JUMP:
            case MENUOPT_JUMP_MOUSEJOYPAD:
            case MENUOPT_JUMP_CONTROLS_FOOT:
            case MENUOPT_JUMP_CONTROLS_CAR:
                pHelperString = TheText.Get("FEH_JMP");
                CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
                break;
            case MENUOPT_BACK:
                pHelperString = TheText.Get("FEH_BPO");
                CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
                break;
            case MENUOPT_RESOLUTION:
                pHelperString = TheText.Get("FET_MIG");
                CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f), pHelperString);
                break;
            default:
                pHelperString = TheText.Get(CurrentScreen == SCR_STATS ? "FEH_SSA" : "FET_MIG");

                if (CurrentScreen == SCR_MAP)
                    CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(2.0f),
                                                 pHelperString);
                else
                    CFont::PrintStringFromBottom(StretchX(610.0f), RsGlobal.screenHeight - StretchY(10.0f),
                                                 pHelperString);
                break;
            }
            break;
        }
    }
}

bool8 CMenuManager::ProcessPCMenuOptions(int8 LeftRight, bool8 EnterMenuOption)
{
    bool8 action_done = true;

    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
    case MENUOPT_ONOFF_MS_Y_INVERSION:
        MousePointerStateHelper.SetUpAndDownInverted(!MousePointerStateHelper.m_bUpAndDownInverted);
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_LEFT_X_INVERSION:
        m_PrefsJoyLeftXInvert = !m_PrefsJoyLeftXInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_LEFT_Y_INVERSION:
        m_PrefsJoyLeftYInvert = !m_PrefsJoyLeftYInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_RIGHT_X_INVERSION:
        m_PrefsJoyRightXInvert = !m_PrefsJoyRightXInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_RIGHT_Y_INVERSION:
        m_PrefsJoyRightYInvert = !m_PrefsJoyRightYInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_LEFT_AXIS_INVERSION:
        m_PrefsJoyLeftAxisInvert = !m_PrefsJoyLeftAxisInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_RIGHT_AXIS_INVERSION:
        m_PrefsJoyRightAxisInvert = !m_PrefsJoyRightAxisInvert;
        SaveSettings();
        break;
    case MENUOPT_MOUSE_FLYING:
        if (m_ControlMethod == 0)
            SaveSettings();
        break;
    case MENUOPT_ONOFF_FRAME:
        m_PrefsFrameLimiter = !m_PrefsFrameLimiter;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_MIPMAP:
        if (m_MainMenu)
        {
            m_PrefsMipMap = !m_PrefsMipMap;
            RwTextureSetMipmapping(m_PrefsMipMap);
            SaveSettings();
        }
        break;
    case MENUOPT_ONOFF_MP3_MEDIA_SCAN:
        m_PrefsAutoMediaScan = !m_PrefsAutoMediaScan;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_GALLERY:
        m_PrefsSavePhotosToGallery = !m_PrefsSavePhotosToGallery;
        SaveSettings();
        break;
    case MENUOPT_ADJUSTABLE_HUD:
        CAdjustableHUD::Toggle();
        break;
    case MENUOPT_CONTROLMETHOD:
        SaveSettings();
        break;
    case MENUOPT_ANTIALIASING:
    case MENUOPT_RESOLUTION:
    case MENUOPT_MOUSE_STEERING:
    case MENUOPT_SC:
        break;
    case MENUOPT_FX_QUALITY:
        if (g_fx.GetFxQuality() == FX_QUALITY_VERY_HIGH)
            g_fx.SetFxQuality(FX_QUALITY_LOW);
        else if (g_fx.GetFxQuality() == FX_QUALITY_HIGH)
            g_fx.SetFxQuality(FX_QUALITY_VERY_HIGH);
        else if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM)
            g_fx.SetFxQuality(FX_QUALITY_HIGH);
        else if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
            g_fx.SetFxQuality(FX_QUALITY_MEDIUM);
        SaveSettings();
        break;
    case MENUOPT_PLAY_MODE:
        m_PrefsPlayMode += LeftRight;
        if (m_PrefsPlayMode < 0)
            m_PrefsPlayMode = AE_PLAY_MODE_SEQUENTIAL;
        if (m_PrefsPlayMode > AE_PLAY_MODE_SEQUENTIAL)
            m_PrefsPlayMode = AE_PLAY_MODE_RADIO;
        SaveSettings();
        break;
    case MENUOPT_RESUME:
        // the resume save's slot, after the user slots. TI_SLOTAUTO (9) is our guess: the original compile unit lists
        // the TI_* enum and no other literal here fits it (unconfirmed)
        if (!IsPlayingGame() && CGenericGameStorage::CheckSlotDataValid(TI_SLOTAUTO, true) == true)
        {
            gMobileMenu.SelectedSlot = TI_SLOTAUTO;
            CurrentScreen = SCR_LOAD_WARNING;
        }
        break;
    case MENUOPT_DEFAULT:
        SetDefaultPreferences(aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu);

        if (aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu == SCR_CONTROLLER_CONFIG_PC)
            ControlsManager.ReinitControls();

        SaveSettings();
        SwitchToNewScreen(aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu);
        SetHelperText(HELPER_DEFAULTS);
        break;
    case MENUOPT_JUMP_MOUSEJOYPAD:
        if (m_ControlMethod == 1)
            SwitchToNewScreen(SCR_CONTROLLER_JOYPADSETTINGS);
        else
            SwitchToNewScreen(SCR_CONTROLLER_MOUSESETTINGS);
        break;
    case MENUOPT_JUMP_CONTROLS_FOOT:
        RedefiningControls = REDEFINE_FOOT;
        SwitchToNewScreen(SCR_CONTROLLER_REDEFINE);
        ListSelection = 0;
        break;
    case MENUOPT_JUMP_CONTROLS_CAR:
        RedefiningControls = REDEFINE_CAR;
        SwitchToNewScreen(SCR_CONTROLLER_REDEFINE);
        ListSelection = 0;
        break;
    case MENUOPT_CONTROL_CONFIGURATOR:
        OptionToChange = CurrentOption;
        CanBeDefined = true;
        m_bJustEnteredOption = true;
        m_EditingControlOptions = true;
        pControlEdit = &m_KeyPressedCode;
        break;
    case MENUOPT_QUITGAME:
        SwitchToNewScreen(SCR_QUITTING_TO_OS);
        break;
    case MENUOPT_NOSELECTED:
        SwitchToNewScreen(-2);  // back to the parent screen
        break;
    case MENUOPT_SCAN:
        DisplayWarningScreenForUserTrackScanning = true;
        break;
    case MENUOPT_LANGUAGE_FRENCH:
        if (m_PrefsLanguage != LANGUAGE_FRENCH)
        {
            m_PrefsLanguage = LANGUAGE_FRENCH;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_GERMAN:
        if (m_PrefsLanguage != LANGUAGE_GERMAN)
        {
            m_PrefsLanguage = LANGUAGE_GERMAN;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_ITALIAN:
        if (m_PrefsLanguage != LANGUAGE_ITALIAN)
        {
            m_PrefsLanguage = LANGUAGE_ITALIAN;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_SPANISH:
        if (m_PrefsLanguage != LANGUAGE_SPANISH)
        {
            m_PrefsLanguage = LANGUAGE_SPANISH;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_ENGLISH:
        if (m_PrefsLanguage != LANGUAGE_ENGLISH)
        {
            m_PrefsLanguage = LANGUAGE_ENGLISH;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_RUSSIAN:
        if (m_PrefsLanguage != LANGUAGE_RUSSIAN)
        {
            m_PrefsLanguage = LANGUAGE_RUSSIAN;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_JAPANESE:
        if (m_PrefsLanguage != LANGUAGE_JAPANESE)
        {
            m_PrefsLanguage = LANGUAGE_JAPANESE;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_KOREAN:
        if (m_PrefsLanguage != LANGUAGE_KOREAN)
        {
            m_PrefsLanguage = LANGUAGE_KOREAN;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_VISUALS:
    case MENUOPT_STEERING_MODE:
    case MENUOPT_TRAFFIC_MODE:
    case MENUOPT_SHADOWS:
    case MENUOPT_LANECORRECTION:
    case MENUOPT_TARGETING_MODE:
    case MENUOPT_CAR_REFLECTIONS:
    case MENUOPT_ACCELEROMETER:
    case MENUOPT_TOUCH_LAYOUT:
    case MENUOPT_CAM_HEIGHT:
    {
        MobileSetting curSetting =
            (MobileSetting)(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction - MENUOPT_VISUALS);
        MobileSettings::Toggle(curSetting);
        SaveSettings();
        break;
    }
    case MENUOPT_RATE:
        OS_ServiceRateApp("");
        // fall through: leave the rate screen as its return option does
    case MENUOPT_RATERETURN:
        CurrentScreen = PreviousScreen;

        if (WasDoingResumeBeforeRate)
        {
            if (!IsPlayingGame() && CGenericGameStorage::CheckSlotDataValid(TI_SLOTAUTO, true) == true)
            {
                gMobileMenu.SelectedSlot = TI_SLOTAUTO;
                CurrentScreen = SCR_LOAD_WARNING;
            }
        }
        else
            DoSettingsBeforeStartingAGame();
        break;
    default:
        action_done = false;
        break;
    }

    return action_done;
}

bool8 CMenuManager::CheckRedefineControlInput()
{
    if (m_EditingControlOptions)
    {
        if (m_bJustEnteredOption)
            m_bJustEnteredOption = false;
        else
        {
            pControlEdit = CPad::EditCodesForControls(pControlEdit, 1);
            MouseButtonJustClicked = NO_BUTTON;
            JoyButtonJustClicked = (eJOY_BUTTONS)0;

            if (CPad::GetPad(0)->GetLeftMouseButtonJustDown())
                MouseButtonJustClicked = LEFT_MS_BUTTON;
            else if (CPad::GetPad(0)->GetRightMouseButtonJustDown())
                MouseButtonJustClicked = RIGHT_MS_BUTTON;
            else if (CPad::GetPad(0)->GetMiddleMouseButtonJustDown())
                MouseButtonJustClicked = MIDDLE_MS_BUTTON;
            else if (CPad::GetPad(0)->GetMouseWheelForwardJustDown())
                MouseButtonJustClicked = WHEEL_MS_UP;
            else if (CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
                MouseButtonJustClicked = WHEEL_MS_DOWN;
            else if (CPad::GetPad(0)->GetFirstXButtonMouseButtonJustDown())
                MouseButtonJustClicked = FIRST_MS_X_BUTTON;
            else if (CPad::GetPad(0)->GetSecondXButtonMouseButtonJustDown())
                MouseButtonJustClicked = SECOND_MS_X_BUTTON;

            JoyButtonJustClicked = ControlsManager.GetJoyButtonJustDown();

            eControllerType ControllerTypeJustUsed;

            if (MouseButtonJustClicked == NO_BUTTON)
                ControllerTypeJustUsed = JOY_STICK;
            else
                ControllerTypeJustUsed = MOUSE;

            // the parentheses are from the line table: the compare, the dereference and the load are a column apart
            if ((*pControlEdit) != rsNULL)
                ControllerTypeJustUsed = KEYBOARD;

            if (CanBeDefined)
            {
                if (m_DeleteAllBoundControls)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);

                    int ArraytoClear = 0;  // from the DWARF (line 2289, constant 0): its use isn't in the code

                    CanBeDefined = false;
                    m_DeleteAllNextDefine = true;
                    m_DeleteAllBoundControls = false;
                }
                else
                {
                    // The or's column (2301:35) is the first `||`'s, 25 columns after the condition's start (column
                    // 10): the first operand is 24 characters, which only `(MouseButtonJustClicked)` gives, in the
                    // parenthesised style of line 2277's `if ((*pControlEdit) != rsNULL)`; Joy first doesn't match.
                    // The order of the other two is undecidable: both give the same code on armv7 and arm64 (#847).
                    if ((MouseButtonJustClicked) || (JoyButtonJustClicked) || ((*pControlEdit) != rsNULL))
                        CheckCodesForControls(ControllerTypeJustUsed);

                    JustExitedRedefine = true;
                }
            }
            else
            {
                pControlEdit = NULL;
                m_EditingControlOptions = false;
                m_KeyPressedCode = -1;
                m_bJustEnteredOption = false;
            }
        }
    }

    return pControlEdit != NULL;
}

// List the mission packs (MPACK//MPACK<n>//MPACK.DAT in the user's documents, n up to 24): each file holds
// '#'-separated fields, alternately a pack's id and its name. Then the pack list screen, or a "none found" one
void CMenuManager::ProcessMissionPackNewGame()
{
    uint8 c;
    bool8 packFound = false;
    u_native fid;
    char mpname[256];

    for (c = 0; c < 25; c++)
        MissionPack[c].id = 0;

    uint8 CurrentMissionPackNum = 0;

    for (uint8 d = 0; d < 25; d++)
    {
        CFileMgr::SetDirMyDocuments();

        sprintf(gString, "MPACK//MPACK%d//MPACK.DAT", d);
        fid = CFileMgr::OpenFile(gString, "rb");

        if (fid)
        {
            int32 ends = CFileMgr::GetTotalSize(fid);
            bool8 doing_id = true;
            char tempname;
            uint8 count = 0;

            // original bug: a uint8 counter, so a file over 255 bytes never ends the loop
            for (uint8 c = 0; c < ends; c++)
            {
                CFileMgr::ReadBytes(fid, &tempname, 1);

                if (tempname != '\n' && tempname != '\r')
                {
                    if (tempname == '#')
                    {
                        if (count)
                        {
                            mpname[count] = '\0';

                            if (doing_id)
                                MissionPack[CurrentMissionPackNum].id = atoi(mpname);
                            else
                            {
                                strcpy(MissionPack[CurrentMissionPackNum].name, mpname);
                                CurrentMissionPackNum++;
                            }

                            doing_id = !doing_id;
                        }
                        count = 0;
                    }
                    else
                    {
                        mpname[count] = tempname;
                        count++;
                    }
                }
            }

            CFileMgr::CloseFile(fid);
            packFound = true;
        }
    }

    if (packFound)
        SwitchToNewScreen(SCR_MISSIONPACKLIST);
    else
    {
        SwitchToNewScreen(SCR_NEWGAME);

        if (CGame::bMissionPackGame)
            strcpy(aScreens[CurrentScreen].m_aEntries[0].m_szName, "FESZ_MR");
        else
            strcpy(aScreens[CurrentScreen].m_aEntries[0].m_szName, "FESZ_QR");
    }
}

// A mission pack needs its script and its text: without them, show NO_PAK until the player confirms and go back to
// the main game
bool8 CMenuManager::CheckMissionPackValidMenu()
{
    u_native fid1, fid2;

    CFileMgr::SetDirMyDocuments();

    sprintf(gString, "MPACK//MPACK%d//SCR.SCM", CGame::bMissionPackGame);
    fid1 = CFileMgr::OpenFile(gString, "rb");

    sprintf(gString, "MPACK//MPACK%d//TEXT.GXT", CGame::bMissionPackGame);
    fid2 = CFileMgr::OpenFile(gString, "rb");

    CFileMgr::SetDir("");

    if (fid1 && fid2)
    {
        CFileMgr::CloseFile(fid1);
        CFileMgr::CloseFile(fid2);
        return true;
    }

    if (fid1)
        CFileMgr::CloseFile(fid1);
    if (fid2)
        CFileMgr::CloseFile(fid2);

    CTimer::StartUserPause();

    while (true)
    {
        CPad::UpdatePads();
        FrontEndMenuManager.MessageScreen((char *)"NO_PAK", true, false);
        DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 0);
        DoRWStuffEndOfFrame(false);

        if (CPad::GetPad(0)->GetReturnJustDown() || CPad::GetPad(0)->ButtonCrossJustDown())
            break;
    }

    CTimer::EndUserPause();

    CGame::bMissionPackGame = 0;
    FrontEndMenuManager.DoSettingsBeforeStartingAGame();

    return false;
}
