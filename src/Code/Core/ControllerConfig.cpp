#include "controllerconfig.h"
#include "Pad.h"
#include "fileMgr.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/MobileMenu.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../Text/text.h"
#include "../Text/messages.h"
#include "../win/win.h"
#include "../Renderer/font.h"
#include "Camera.h"
#include "player.h"
#include "../Peds/PlayerPed.h"
#include <stdio.h>
#include <string.h>

// what a file that was never saved starts with (PCSave.cpp)
extern "C" char TopLineEmptyFile[27];
extern "C" CJoySticks AllValidWinJoys;

CControllerConfigManager ControlsManager;

void CControllerConfigManager::MakeControllerActionsBlank()
{
    int TypeOfController;
    int ActionNum;

    for (TypeOfController = KEYBOARD; TypeOfController <= JOY_STICK; TypeOfController++)
    {
        for (ActionNum = 0; ActionNum < NUM_OF_CONTROLLER_ACTIONS; ActionNum++)
        {
            ClearSettingsAssociatedWithAction((e_ControllerAction)ActionNum, (eControllerType)TypeOfController);
        }
    }
}

eJOY_BUTTONS CControllerConfigManager::GetJoyButtonJustUp()
{
    // bit N of the joy states is button N + 1
    for (int ButtonNo = 0; ButtonNo < JOYBUTTON_SIXTEEN; ButtonNo++)
    {
        if (!(m_NewJoyState & (1 << ButtonNo)) && (m_OldJoyState & (1 << ButtonNo)))
            return (eJOY_BUTTONS)(ButtonNo + 1);
    }
    return NO_JOYBUTTONS;
}

eJOY_BUTTONS CControllerConfigManager::GetJoyButtonJustDown()
{
    // bit N of the joy states is button N + 1
    for (int ButtonNo = 0; ButtonNo < JOYBUTTON_SIXTEEN; ButtonNo++)
    {
        if ((m_NewJoyState & (1 << ButtonNo)) && !(m_OldJoyState & (1 << ButtonNo)))
            return (eJOY_BUTTONS)(ButtonNo + 1);
    }
    return NO_JOYBUTTONS;
}

// Each setting goes out as the action's number and its CControllerConfig; LoadSettings checks the numbers.
void CControllerConfigManager::SaveSettings(int FileHandle)
{
    if (FileHandle)
    {
        int ControllerAction;
        int ControlNum;

        for (ControlNum = KEYBOARD; ControlNum <= JOY_STICK; ControlNum++)
        {
            for (ControllerAction = 0; ControllerAction < NUM_OF_CONTROLLER_ACTIONS; ControllerAction++)
            {
                CFileMgr::Write(FileHandle, (char *)&ControllerAction, sizeof(ControllerAction));
                CFileMgr::Write(FileHandle,
                                (char *)&ControlsManager.ConfigurationForAction[ControllerAction][ControlNum],
                                sizeof(CControllerConfig));
            }
        }
    }
}

bool CControllerConfigManager::LoadSettings(int FileHandle)
{
    bool FileIsValid = true;
    int SettingsVersionNumber = 0;

    if (FileHandle)
    {
        char FirstLine[50];
        CFileMgr::ReadBytes(FileHandle, FirstLine, 29);
        if (strncmp(FirstLine, TopLineEmptyFile, sizeof(TopLineEmptyFile) - 1) == 0)
        {
            FileIsValid = false;
        }
        else
        {
            CFileMgr::Seek(FileHandle, 0, SEEK_SET);
            CFileMgr::ReadEndian(FileHandle, &SettingsVersionNumber, 1);
        }
    }

    if (FileIsValid && SettingsVersionNumber >= SETTINGS_VERSION_NUM)
    {
        int ControllerAction;
        int CheckControllerAction = 0;
        int ControlNum;

        // first walk the file checking its action numbers, so a bad file leaves the controls alone
        for (ControlNum = KEYBOARD; ControlNum <= JOY_STICK; ControlNum++)
        {
            for (ControllerAction = 0; ControllerAction < NUM_OF_CONTROLLER_ACTIONS; ControllerAction++)
            {
                CFileMgr::ReadEndian(FileHandle, &CheckControllerAction, 1);
                if (ControllerAction != CheckControllerAction)
                    return false;
                CFileMgr::Seek(FileHandle, sizeof(CControllerConfig), SEEK_CUR);
            }
        }

        // back to the first setting, past the version number
        CFileMgr::Seek(FileHandle, sizeof(SettingsVersionNumber), SEEK_SET);
        ControlsManager.MakeControllerActionsBlank();

        for (ControlNum = KEYBOARD; ControlNum <= JOY_STICK; ControlNum++)
        {
            for (ControllerAction = 0; ControllerAction < NUM_OF_CONTROLLER_ACTIONS; ControllerAction++)
            {
                CFileMgr::Seek(FileHandle, sizeof(ControllerAction), SEEK_CUR);
                CFileMgr::ReadEndian(FileHandle, &ControlsManager.ConfigurationForAction[ControllerAction][ControlNum],
                                     1);
            }
        }

        // saved with no pad set up: give it the default pad controls (the 32 is capped to the 16 buttons there are)
        if (ControlsManager.ConfigurationForAction[PED_FIREWEAPON][JOY_STICK].m_uiActionInitiator == NO_JOYBUTTONS)
            ControlsManager.InitDefaultControlConfigJoyPad(32);
    }

    return true;
}

void CControllerConfigManager::ReinitControls()
{
    ControlsManager.MakeControllerActionsBlank();
    ControlsManager.InitDefaultControlConfiguration();
    ControlsManager.InitDefaultControlConfigMouse(MousePointerStateHelper.GetMouseSetUp(), false);
}

void CControllerConfigManager::InitDefaultControlConfiguration()
{
    SetControllerKeyAssociatedWithAction(GO_FORWARD, rsUP, KEYBOARD);
    SetControllerKeyAssociatedWithAction(GO_BACK, rsDOWN, KEYBOARD);
    SetControllerKeyAssociatedWithAction(GO_LEFT, rsLEFT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(GO_RIGHT, rsRIGHT, KEYBOARD);

    // German keyboards swap Z and Y and French ones are AZERTY, so some keys depend on the keyboard's language
    if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_GERMAN)
    {
        SetControllerKeyAssociatedWithAction(CONVERSATION_YES, 'Z', KEYBOARD);
        SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, 'Y', OPTIONAL_EXTRA_KEY);
    }
    else
    {
        SetControllerKeyAssociatedWithAction(CONVERSATION_YES, 'Y', KEYBOARD);
        SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, 'X', OPTIONAL_EXTRA_KEY);
    }

    if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_FRENCH)
    {
        SetControllerKeyAssociatedWithAction(GO_FORWARD, 'Z', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(GO_LEFT, 'Q', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, 'A', KEYBOARD);
        SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, 'W', OPTIONAL_EXTRA_KEY);
    }
    else
    {
        SetControllerKeyAssociatedWithAction(GO_FORWARD, 'W', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(GO_LEFT, 'A', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, 'Q', KEYBOARD);
        SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, 'Z', OPTIONAL_EXTRA_KEY);
    }

    SetControllerKeyAssociatedWithAction(GO_BACK, 'S', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(GO_RIGHT, 'D', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, 'E', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, rsNUMPAD_ENTER, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, rsNUMPAD_DOT, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_FIREWEAPON, rsNUMPAD_ZERO, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_FIREWEAPON, rsLCTRL, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, rsPGUP, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, rsPGDN, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, '\\', KEYBOARD);
    SetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, 'G', KEYBOARD);
    SetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, 'H', KEYBOARD);
    SetControllerKeyAssociatedWithAction(CONVERSATION_NO, 'N', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, 'F', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, rsENTER, KEYBOARD);
    SetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, 'V', KEYBOARD);
    SetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, rsHOME, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_JUMPING, rsLSHIFT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_JUMPING, rsRCTRL, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_SPRINT, ' ', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_DUCK, 'C', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, rsTAB, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_WALK, rsLALT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, rsDEL, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, rsCAPSLK, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_LEFT, rsNUMPAD_FOUR, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_RIGHT, rsNUMPAD_SIX, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_UP, rsNUMPAD_TWO, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_DOWN, rsNUMPAD_EIGHT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_CENTER_CAMERA_BEHIND_PLAYER, '#', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, rsNUMPAD_ONE, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_UP, rsUP, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_DOWN, rsDOWN, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, rsINS, KEYBOARD);

    if (FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_FRENCH)
    {
        SetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, 'Q', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, 'A', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, '`', OPTIONAL_EXTRA_KEY);
        // 233: an e with an acute accent, AZERTY's '2' key
        SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, 233, KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, 'Z', KEYBOARD);
    }
    else
    {
        SetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, 'A', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, 'Q', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, '4', OPTIONAL_EXTRA_KEY);
        SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, '2', KEYBOARD);
        SetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, 'W', KEYBOARD);
    }

    SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, rsNUMPAD_PLUS_SIGN, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, rsRCTRL, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, rsLALT, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, rsLCTRL, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, rsNUMPAD_ZERO, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, 'S', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_RIGHT, 'D', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, rsLEFT, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_STEER_RIGHT, rsRIGHT, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_HORN, rsCAPSLK, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_HORN, 'H', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, ' ', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, rsRCTRL, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, 'E', KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETLEFT, rsNUMPAD_FOUR, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETRIGHT, rsNUMPAD_SIX, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETUP, rsNUMPAD_TWO, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETDOWN, rsNUMPAD_EIGHT, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETUP, rsEND, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_TURRETDOWN, rsDEL, OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_TRACK_SKIP, rsF5, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, rsDEL, KEYBOARD);
    SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, 'R', OPTIONAL_EXTRA_KEY);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_TARGET_LEFT, '[', KEYBOARD);
    SetControllerKeyAssociatedWithAction(PED_CYCLE_TARGET_RIGHT, ']', KEYBOARD);

    // the touch widgets all get the one key
    for (int ndx = widget_camera; ndx < NUM_OF_CONTROLLER_ACTIONS; ndx++)
        SetControllerKeyAssociatedWithAction((e_ControllerAction)ndx, rsF8, KEYBOARD);

    int ControllerType;

    for (ControllerType = 0; ControllerType < MAX_WAYS_OF_CONTROL; ControllerType++)
    {
        m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = false;
        m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = false;
        m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = false;
        m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = false;
    }
}

void CControllerConfigManager::InitDefaultControlConfigMouse(const CMouseControllerState &MouseSetUp,
                                                             bool bMouseControls)
{
    if (MouseSetUp.m_bLeftButton)
    {
        MouseFoundInitSet = true;
        SetMouseButtonAssociatedWithAction(PED_FIREWEAPON, LEFT_MS_BUTTON);
        SetMouseButtonAssociatedWithAction(VEHICLE_FIREWEAPON, LEFT_MS_BUTTON);
    }
    if (MouseSetUp.m_bRightButton)
    {
        SetMouseButtonAssociatedWithAction(PED_LOCK_TARGET, RIGHT_MS_BUTTON);
        SetMouseButtonAssociatedWithAction(VEHICLE_MOUSELOOK, RIGHT_MS_BUTTON);
    }
    if (MouseSetUp.m_bMiddleButton)
    {
        SetMouseButtonAssociatedWithAction(VEHICLE_LOOKBEHIND, MIDDLE_MS_BUTTON);
        SetMouseButtonAssociatedWithAction(PED_LOOKBEHIND, MIDDLE_MS_BUTTON);
    }
    if (MouseSetUp.m_bWheelMovedUp || MouseSetUp.m_bWheelMovedDown)
    {
        SetMouseButtonAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, WHEEL_MS_UP);
        SetMouseButtonAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, WHEEL_MS_DOWN);

        SetMouseButtonAssociatedWithAction(VEHICLE_RADIO_STATION_UP, WHEEL_MS_UP);
        SetMouseButtonAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, WHEEL_MS_DOWN);

        SetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_IN, WHEEL_MS_UP);
        SetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_OUT, WHEEL_MS_DOWN);
    }
}

void CControllerConfigManager::InitDefaultControlConfigJoyPad(UInt32 NumButtons)
{
    m_bJoyJustInitialised = true;
    if (NumButtons > JOYBUTTON_SIXTEEN)
        NumButtons = JOYBUTTON_SIXTEEN;

    // Both switches fall through on purpose: a pad gets the actions of all the buttons it has, from its last down to
    // JOYBUTTON_ONE. This pad's first four buttons go in another order than other pads' (as the two face-button
    // switches in UpdateJoyInConfigMenus_ButtonDown/Up show).
    if (AllValidWinJoys.JoyStickNum[0].wVendorID == 0x3427 && AllValidWinJoys.JoyStickNum[0].wProductID == 0x1190)
    {
        switch (NumButtons)
        {
        case 16:
            SetControllerKeyAssociatedWithAction(CONVERSATION_NO, JOYBUTTON_SIXTEEN, JOY_STICK);
        case 15:
            SetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, JOYBUTTON_FIFTHTEEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, JOYBUTTON_FIFTHTEEN, JOY_STICK);
        case 14:
            SetControllerKeyAssociatedWithAction(CONVERSATION_YES, JOYBUTTON_FOURTEEN, JOY_STICK);
        case 13:
            SetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, JOYBUTTON_THIRTEEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, JOYBUTTON_THIRTEEN, JOY_STICK);
        case 12:
        case 11:
            SetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, JOYBUTTON_ELEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, JOYBUTTON_ELEVEN, JOY_STICK);
        case 10:
            SetControllerKeyAssociatedWithAction(VEHICLE_HORN, JOYBUTTON_TEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_DUCK, JOYBUTTON_TEN, JOY_STICK);
        case 9:
            SetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, JOYBUTTON_NINE, JOY_STICK);
        case 8:
            SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, JOYBUTTON_EIGHT, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, JOYBUTTON_EIGHT, JOY_STICK);
        case 7:
            SetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, JOYBUTTON_SEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);
        case 6:
            SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, JOYBUTTON_SIX, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, JOYBUTTON_SIX, JOY_STICK);
        case 5:
            SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, JOYBUTTON_FIVE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, JOYBUTTON_FIVE, JOY_STICK);
        case 4:
            SetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, JOYBUTTON_FOUR, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_JUMPING, JOYBUTTON_FOUR, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, JOYBUTTON_FOUR, JOY_STICK);
        case 3:
            SetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, JOYBUTTON_THREE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SPRINT, JOYBUTTON_THREE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, JOYBUTTON_THREE, JOY_STICK);
        case 2:
            SetControllerKeyAssociatedWithAction(PED_FIREWEAPON, JOYBUTTON_TWO, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, JOYBUTTON_TWO, JOY_STICK);
        case 1:
            SetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, JOYBUTTON_ONE, JOY_STICK);
        }
    }
    else
    {
        switch (NumButtons)
        {
        case 16:
            SetControllerKeyAssociatedWithAction(CONVERSATION_NO, JOYBUTTON_SIXTEEN, JOY_STICK);
        case 15:
            SetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, JOYBUTTON_FIFTHTEEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, JOYBUTTON_FIFTHTEEN, JOY_STICK);
        case 14:
            SetControllerKeyAssociatedWithAction(CONVERSATION_YES, JOYBUTTON_FOURTEEN, JOY_STICK);
        case 13:
            SetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, JOYBUTTON_THIRTEEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, JOYBUTTON_THIRTEEN, JOY_STICK);
        case 12:
        case 11:
            SetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, JOYBUTTON_ELEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, JOYBUTTON_ELEVEN, JOY_STICK);
        case 10:
            SetControllerKeyAssociatedWithAction(VEHICLE_HORN, JOYBUTTON_TEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_DUCK, JOYBUTTON_TEN, JOY_STICK);
        case 9:
            SetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, JOYBUTTON_NINE, JOY_STICK);
        case 8:
            SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, JOYBUTTON_EIGHT, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, JOYBUTTON_EIGHT, JOY_STICK);
        case 7:
            SetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, JOYBUTTON_SEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);
        case 6:
            SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, JOYBUTTON_SIX, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, JOYBUTTON_SIX, JOY_STICK);
        case 5:
            SetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, JOYBUTTON_FIVE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, JOYBUTTON_FIVE, JOY_STICK);
        case 4:
            SetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, JOYBUTTON_FOUR, JOY_STICK);
        case 3:
            SetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, JOYBUTTON_THREE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_JUMPING, JOYBUTTON_THREE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, JOYBUTTON_THREE, JOY_STICK);
        case 2:
            SetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, JOYBUTTON_TWO, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SPRINT, JOYBUTTON_TWO, JOY_STICK);
            SetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, JOYBUTTON_TWO, JOY_STICK);
        case 1:
            SetControllerKeyAssociatedWithAction(PED_FIREWEAPON, JOYBUTTON_ONE, JOY_STICK);
            SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, JOYBUTTON_ONE, JOY_STICK);
        }
    }
}

void CControllerConfigManager::InitialiseControllerActionNameArray()
{
    GxtChar TempGxtString[CONTROLLER_ACTION_NAME_LENGTH];

    AsciiToGxtChar("PED_LOOKBEHIND", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_LOOKBEHIND], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_CYCLE_WEAPON_LEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CYCLE_WEAPON_LEFT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_CYCLE_WEAPON_RIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CYCLE_WEAPON_RIGHT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_LOCK_TARGET", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_LOCK_TARGET], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_JUMPING", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_JUMPING], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_SPRINT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_SPRINT], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("SNEAK_ABOUT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_WALK], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_CYCLE_TARGET_LEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CYCLE_TARGET_LEFT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_CYCLE_TARGET_RIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CYCLE_TARGET_RIGHT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_LOCK_TARGET", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_LOCK_TARGET], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_CENTER_CAMERA_BEHIND_PLAYER", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_CENTER_CAMERA_BEHIND_PLAYER], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_LOOKBEHIND", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_LOOKBEHIND], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_DUCK", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_DUCK], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_ANSWER_PHONE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_ANSWER_PHONE], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_STEERLEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_STEER_LEFT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_STEERRIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_STEER_RIGHT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_STEERUP", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_STEER_UP], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_STEERDOWN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_STEER_DOWN], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_LOOKLEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_LOOKLEFT], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_LOOKRIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_LOOKRIGHT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_MOUSELOOK", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_MOUSELOOK], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_HORN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_HORN], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_HANDBRAKE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_HANDBRAKE], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_ACCELERATE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_ACCELERATE], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_BRAKE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_BRAKE], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_RADIO_STATION_UP", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_RADIO_STATION_UP], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_RADIO_STATION_DOWN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_RADIO_STATION_DOWN], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("TOGGLE_SUBMISSIONS", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[TOGGLE_SUBMISSIONS], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_SNIPER_ZOOM_IN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_SNIPER_ZOOM_IN], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_SNIPER_ZOOM_OUT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_SNIPER_ZOOM_OUT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_1RST_PERSON_LOOK_LEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_1RST_PERSON_LOOK_LEFT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_1RST_PERSON_LOOK_RIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_1RST_PERSON_LOOK_RIGHT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_1RST_PERSON_LOOK_UP", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_1RST_PERSON_LOOK_UP], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_1RST_PERSON_LOOK_DOWN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_1RST_PERSON_LOOK_DOWN], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("SHOW_MOUSE_POINTER_TOGGLE", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[SHOW_MOUSE_POINTER_TOGGLE], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("CAMERA_CHANGE_VIEW_ALL_SITUATIONS", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[CAMERA_CHANGE_VIEW_ALL_SITUATIONS], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_FIREWEAPON", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_FIREWEAPON], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("PED_FIREWEAPON_ALT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[PED_FIREWEAPON_ALT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_FIREWEAPON", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_FIREWEAPON], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_FIREWEAPON_ALT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_FIREWEAPON_ALT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_ENTER_EXIT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_ENTER_EXIT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("CONVERSATION_NO", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[CONVERSATION_NO], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("CONVERSATION_YES", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[CONVERSATION_YES], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("GROUP_CONTROL_FWD", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GROUP_CONTROL_FWD], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("GROUP_CONTROL_BWD", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GROUP_CONTROL_BWD], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("GO_LEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GO_LEFT], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("GO_RIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GO_RIGHT], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("GO_FORWARD", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GO_FORWARD], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("GO_BACK", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[GO_BACK], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_TURRETLEFT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_TURRETLEFT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_TURRETRIGHT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_TURRETRIGHT], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_TURRETUP", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_TURRETUP], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("VEHICLE_TURRETDOWN", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[VEHICLE_TURRETDOWN], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("NETWORK_TALK", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[NETWORK_TALK], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("TOGGLE_DPAD", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[TOGGLE_DPAD], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("SWITCH_DEBUG_CAM_ON", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[SWITCH_DEBUG_CAM_ON], TempGxtString,
                             CONTROLLER_ACTION_NAME_LENGTH);

    AsciiToGxtChar("TAKE_SCREEN_SHOT", TempGxtString);
    CMessages::GxtStringCopy(m_arrControllerActionName[TAKE_SCREEN_SHOT], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);

    const char *pszNames[NUM_OF_CONTROLLER_ACTIONS - widget_camera] = {
        "widget_camera",
        "widget_ped_move",
        "widget_ped_move_left",
        "widget_ped_move_right",
        "widget_ped_move_up",
        "widget_ped_move_down",
        "widget_enter_car",
        "widget_brake",
        "widget_swipe_radio_up",
        "widget_swipe_radio_down",
        "widget_phone",
        "widget_gift",
        "widget_kiss",
        "widget_attack",
        "widget_swap_weapons",
        "widget_player_info",
        "widget_gang_follow",
        "widget_look_left",
        "widget_look_right",
        "widget_gang_recruit",
        "widget_gang_hold",
        "widget_reply_yes",
        "widget_reply_no",
        "widget_black_jack_hit",
        "widget_black_jack_stand",
        "widget_black_jack_double",
        "widget_black_jack_split",
        "widget_mission_start",
        "widget_mission_cancel",
        "widget_mission_start_vigilante",
        "widget_mission_cancel_vigilante",
        "widget_minigame_start",
        "widget_minigame_cancel",
        "widget_skip_cutscene",
        "widget_gambling_continue",
        "widget_gambling_quit",
        "widget_enter_targeting",
        "widget_zoom_in",
        "widget_zoom_out",
        "widget_crane_up",
        "widget_crane_down",
        "widget_helicopter_magnet_up",
        "widget_helicopter_magnet_down",
        "widget_vc_shoot",
        "widget_purchase",
        "widget_store_accept",
        "widget_store_cancel",
        "widget_store_back",
        "widget_store_buy",
        "widget_roulette_up",
        "widget_roulette_down",
        "widget_roulette_left",
        "widget_roulette_right",
        "widget_place_bet",
        "widget_remove_bet",
        "widget_button_dive",
        "widget_grab",
        "widget_vehicle_bomb",
        "widget_nitro",
        "widget_magnet",
        "widget_drop_item",
        "widget_drop_crane",
        "widget_race_left",
        "widget_race_right",
        "widget_vehicle_shoot_left",
        "widget_vehicle_shoot_right",
        "widget_vehicle_turret_left",
        "widget_vehicle_turret_right",
        "widget_horn",
        "widget_stinger",
        "widget_rocket",
        "widget_basketball_shoot",
        "widget_arcade_button",
        "widget_arcade_power_off",
        "widget_arcade_reset",
        "widget_arcade_joystick",
        "widget_train_next_station",
        "widget_tap_meter_button",
        "widget_handbrake",
        "widget_auto_hydraulics",
        "widget_radar",
        "widget_rhythm_exit",
        "widget_air_gun",
        "widget_school_left",
        "widget_school_right",
        "widget_hydraulics",
        "widget_gym_easier",
        "widget_gym_harder",
        "widget_school_continue",
        "widget_school_exit",
        "widget_itb_exit",
        "widget_video_poker_exit",
        "widget_vehicle_steer_left",
        "widget_vehicle_steer_right",
        "widget_explicit_bicycle",
        "widget_explicit_extinguisher",
        "widget_explicit_punch",
        "widget_explicit_throw",
        "widget_explicit_detonator",
        "widget_explicit_shoot",
        "widget_explicit_crouch",
        "widget_explicit_NVG",
        "widget_explicit_prev_weapon",
        "widget_explicit_next_weapon",
        "widget_explicit_look_back_keyboard",
        "widget_explicit_flight_ascend",
        "widget_explicit_flight_descend",
        "widget_explicit_flight_primary_attack",
        "widget_explicit_flight_secondary_attack",
        "widget_explicit_camera_zoom_in",
        "widget_explicit_camera_zoom_out",
        "widget_explicit_bunny_hop",
        "widget_explicit_accept",
        "widget_explicit_look_x",
        "widget_explicit_move_x",
        "widget_explicit_take_cover_left",
        "widget_explicit_take_cover_right",
        "widget_explicit_alt_attack",
        "widget_explicit_toggle_landing_gear",
        "widget_explicit_jump",
        "widget_accelerate",
        "widget_button_swim",
        "widget_sprint",
    };

    // The DWARF's ndx starts at widget_camera (59)
    for (int ndx = widget_camera; ndx < NUM_OF_CONTROLLER_ACTIONS; ndx++)
    {
        AsciiToGxtChar(pszNames[ndx - widget_camera], TempGxtString);
        CMessages::GxtStringCopy(m_arrControllerActionName[ndx], TempGxtString, CONTROLLER_ACTION_NAME_LENGTH);
    }
}

void CControllerConfigManager::StoreMouseButtonState(eMouseButtons MouseButton, bool ButtonState)
{
    switch (MouseButton)
    {
    case LEFT_MS_BUTTON:
        CPad::PCTempMouseControllerState.m_bLeftButton = ButtonState;
        break;
    case MIDDLE_MS_BUTTON:
        CPad::PCTempMouseControllerState.m_bMiddleButton = ButtonState;
        break;
    case RIGHT_MS_BUTTON:
        CPad::PCTempMouseControllerState.m_bRightButton = ButtonState;
        break;
    case WHEEL_MS_UP:
        CPad::PCTempMouseControllerState.m_bWheelMovedUp = ButtonState;
        break;
    case WHEEL_MS_DOWN:
        CPad::PCTempMouseControllerState.m_bWheelMovedDown = ButtonState;
        break;
    case FIRST_MS_X_BUTTON:
        CPad::PCTempMouseControllerState.m_bMsFirstXButton = ButtonState;
        break;
    case SECOND_MS_X_BUTTON:
        CPad::PCTempMouseControllerState.m_bMsSecondXButton = ButtonState;
        break;
    }
}

// Presses a joypad button (held at 255) in the pad's state, for the config menus' sake. Button up clears it.
void CControllerConfigManager::UpdateJoyInConfigMenus_ButtonDown(RwInt32 ButtonPress, int PadNumber)
{
    if (ButtonPress != NO_JOYBUTTONS)
    {
        CPad *pPad = CPad::GetPad(PadNumber);
        if (pPad)
        {
            switch (ButtonPress)
            {
            case JOYBUTTON_SIXTEEN:
                pPad->PCTempJoyState.DPadLeft = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_FIFTHTEEN:
                pPad->PCTempJoyState.DPadDown = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_FOURTEEN:
                pPad->PCTempJoyState.DPadRight = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_THIRTEEN:
                pPad->PCTempJoyState.DPadUp = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_TWELVE:
                if (PadNumber == 1)
                    pPad->PCTempJoyState.Start = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_ELEVEN:
                pPad->PCTempJoyState.ShockButtonR = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_TEN:
                pPad->PCTempJoyState.ShockButtonL = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_NINE:
                pPad->PCTempJoyState.Select = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_EIGHT:
                pPad->PCTempJoyState.RightShoulder1 = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_SEVEN:
                pPad->PCTempJoyState.LeftShoulder1 = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_SIX:
                pPad->PCTempJoyState.RightShoulder2 = PAD_BUTTON_PRESSED;
                break;
            case JOYBUTTON_FIVE:
                pPad->PCTempJoyState.LeftShoulder2 = PAD_BUTTON_PRESSED;
                break;
            }

            // The face-button switches count down like the first switch (whose lines go 16 to 5); only the else
            // switch's order shows in the code: case 1 has to be last, or the early exits branch to another return.
            if (AllValidWinJoys.JoyStickNum[0].wVendorID == 0x3427 &&
                AllValidWinJoys.JoyStickNum[0].wProductID == 0x1190)
            {
                switch (ButtonPress)
                {
                case JOYBUTTON_FOUR:
                    pPad->PCTempJoyState.ButtonSquare = PAD_BUTTON_PRESSED;
                    break;
                case JOYBUTTON_THREE:
                    pPad->PCTempJoyState.ButtonCross = PAD_BUTTON_PRESSED;
                    break;
                case JOYBUTTON_TWO:
                    pPad->PCTempJoyState.ButtonCircle = PAD_BUTTON_PRESSED;
                    break;
                case JOYBUTTON_ONE:
                    pPad->PCTempJoyState.ButtonTriangle = PAD_BUTTON_PRESSED;
                    break;
                }
            }
            else
            {
                switch (ButtonPress)
                {
                case JOYBUTTON_FOUR:
                    pPad->PCTempJoyState.ButtonTriangle = PAD_BUTTON_PRESSED;
                    break;
                case JOYBUTTON_THREE:
                    pPad->PCTempJoyState.ButtonSquare = PAD_BUTTON_PRESSED;
                    break;
                case JOYBUTTON_TWO:
                    pPad->PCTempJoyState.ButtonCross = PAD_BUTTON_PRESSED;
                    break;
                case JOYBUTTON_ONE:
                    pPad->PCTempJoyState.ButtonCircle = PAD_BUTTON_PRESSED;
                    break;
                }
            }
        }
    }
}

// Turns a key or button held down into the pad state its action maps to, by what the player's doing.
void CControllerConfigManager::AffectControllerStateOn_ButtonDown(RwInt32 ButtonPress, eControllerType ControllerType)
{
    bool CanUpdate = true;

    if (ControllerType == KEYBOARD || ControllerType == OPTIONAL_EXTRA_KEY)
    {
        if (ButtonPress == rsNULL)
            CanUpdate = false;
    }
    if (ControllerType == JOY_STICK)
    {
        if (ButtonPress == NO_JOYBUTTONS)
            CanUpdate = false;
    }
    if (ControllerType == MOUSE)
    {
        if (ButtonPress == NO_BUTTON)
            CanUpdate = false;
    }

    if (CanUpdate)
    {
        CPad *pPad0 = CPad::GetPad(0);
        bool PlayerDriving = false;
        bool InFirstPersonMode = false;

        if (FindPlayerVehicle(-1, false))
        {
            CPlayerPed *pPlayerPed = FindPlayerPed(-1);
            if (pPlayerPed)
            {
                if (pPlayerPed->GetPedState() == PED_DRIVING)
                {
                    if (pPad0->DisablePlayerControls == 0)
                        PlayerDriving = true;
                }
            }
        }

        // the aiming and first-person camera modes (the unit's DWARF has the camera modes' anonymous enum, camera.h:101)
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS)
        {
            InFirstPersonMode = true;
        }

        CControllerState *ControllerToUpdate = NULL;
        switch (ControllerType)
        {
        case KEYBOARD:
        case OPTIONAL_EXTRA_KEY:
            ControllerToUpdate = &CPad::GetPad(0)->PCTempKeyState;
            break;
        case MOUSE:
            ControllerToUpdate = &CPad::GetPad(0)->PCTempMouseState;
            break;
        case JOY_STICK:
            ControllerToUpdate = &CPad::GetPad(0)->PCTempJoyState;
            break;
        }

        if (pPad0)
        {
            eWhatThePedIsDoing CurrentPedState = NO_STATE_YET;
            if (PlayerDriving == true)
            {
                AffectControllerStateOn_ButtonDown_Driving(ButtonPress, ControllerType, *ControllerToUpdate);
                AffectControllerStateOn_ButtonDown_VehicleAndThirdPersonOnly(ButtonPress, ControllerType,
                                                                             *ControllerToUpdate);
            }
            else
            {
                AffectControllerStateOn_ButtonDown_FirstAndThirdPersonOnly(ButtonPress, ControllerType,
                                                                           *ControllerToUpdate);
                if (InFirstPersonMode == true)
                {
                    AffectControllerStateOn_ButtonDown_FirstPersonOnly(ButtonPress, ControllerType,
                                                                       *ControllerToUpdate);
                }
                else
                {
                    AffectControllerStateOn_ButtonDown_ThirdPersonOnly(ButtonPress, ControllerType,
                                                                       *ControllerToUpdate);
                    AffectControllerStateOn_ButtonDown_VehicleAndThirdPersonOnly(ButtonPress, ControllerType,
                                                                                 *ControllerToUpdate);
                }
            }
            AffectControllerStateOn_ButtonDown_AllStates(ButtonPress, ControllerType, *ControllerToUpdate);
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_Driving(RwInt32 ButtonPress,
                                                                          eControllerType ControllerType,
                                                                          CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCircle = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_LOOKBEHIND, ControllerType) == ButtonPress)
    {
        ControllerToUpdate.LeftShoulder2 = PAD_BUTTON_PRESSED;
        ControllerToUpdate.RightShoulder2 = PAD_BUTTON_PRESSED;
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder2 = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, ControllerType) == ButtonPress)
        ControllerToUpdate.RightShoulder2 = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_MOUSELOOK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bVehicleMouseLook = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_HORN, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonL = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, ControllerType) == ButtonPress)
        ControllerToUpdate.RightShoulder1 = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCross = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonSquare = PAD_BUTTON_PRESSED;
    // original bug: both directions held should centre the stick, but the left stick's tests lack the right stick's
    // check of the opposite end (below), so nothing ever sets m_bStickL_*: the last key read wins. Same on foot.
    if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_UP, ControllerType) == ButtonPress)
    {
        if (m_bStickL_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickY = 0;
            m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickY = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_DOWN, ControllerType) == ButtonPress)
    {
        if (m_bStickL_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickY = 0;
            m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickY = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, ControllerType) == ButtonPress)
    {
        if (m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickX = 0;
            m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickX = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_RIGHT, ControllerType) == ButtonPress)
    {
        if (m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickX = 0;
            m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickX = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, ControllerType) == ButtonPress)
        ControllerToUpdate.DPadUp = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, ControllerType) == ButtonPress)
        ControllerToUpdate.DPadDown = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_TRACK_SKIP, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bRadioTrackSkip = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonR = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETLEFT, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickX == PAD_STICK_MAX || m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickX = 0;
            m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickX = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETRIGHT, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickX == -PAD_STICK_MAX || m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickX = 0;
            m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickX = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETUP, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickY == -PAD_STICK_MAX || m_bStickR_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickY = 0;
            m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickY = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETDOWN, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickY == PAD_STICK_MAX || m_bStickR_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickY = 0;
            m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickY = -PAD_STICK_MAX;
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_FirstPersonOnly(RwInt32 ButtonPress,
                                                                                  eControllerType ControllerType,
                                                                                  CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonSquare = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCross = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_DUCK, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonL = PAD_BUTTON_PRESSED;
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_ThirdPersonOnly(RwInt32 ButtonPress,
                                                                                  eControllerType ControllerType,
                                                                                  CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonR = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_JUMPING, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonSquare = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder2 = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, ControllerType) == ButtonPress)
        ControllerToUpdate.RightShoulder2 = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_SPRINT, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCross = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_DUCK, ControllerType) == ButtonPress)
        ControllerToUpdate.ShockButtonL = PAD_BUTTON_PRESSED;
    if (FrontEndMenuManager.m_ControlMethod == 1)  // the joypad
    {
        if (GetControllerKeyAssociatedWithAction(PED_CENTER_CAMERA_BEHIND_PLAYER, ControllerType) == ButtonPress)
            ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_PRESSED;
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_FirstAndThirdPersonOnly(
    RwInt32 ButtonPress, eControllerType ControllerType, CControllerState &ControllerToUpdate)
{
    CPad *pPad0 = CPad::GetPad(0);

    if (GetControllerKeyAssociatedWithAction(PED_FIREWEAPON, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonCircle = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, ControllerType) == ButtonPress)
        ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, ControllerType) == ButtonPress)
        ControllerToUpdate.RightShoulder1 = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(GO_FORWARD, ControllerType) == ButtonPress)
    {
        if (m_bStickL_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickY = 0;
            m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickY = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(GO_BACK, ControllerType) == ButtonPress)
    {
        if (m_bStickL_Up_Dwn_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickY = 0;
            m_bStickL_Up_Dwn_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickY = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(GO_LEFT, ControllerType) == ButtonPress)
    {
        if (m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickX = 0;
            m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickX = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(GO_RIGHT, ControllerType) == ButtonPress)
    {
        if (m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.LeftStickX = 0;
            m_bStickL_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.LeftStickX = PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(PED_WALK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bPedWalk = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.DPadDown)
        {
            ControllerToUpdate.DPadDown = 0;
            ControllerToUpdate.DPadUp = 0;
        }
        else
        {
            ControllerToUpdate.DPadUp = PAD_BUTTON_PRESSED;
        }
    }
    if (GetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.DPadUp)
        {
            ControllerToUpdate.DPadDown = 0;
            ControllerToUpdate.DPadUp = 0;
        }
        else
        {
            ControllerToUpdate.DPadDown = PAD_BUTTON_PRESSED;
        }
    }
    if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_LEFT, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickX == PAD_STICK_MAX || m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickX = 0;
            m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickX = -PAD_STICK_MAX;
        }
    }
    if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_RIGHT, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.RightStickX == -PAD_STICK_MAX || m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType])
        {
            ControllerToUpdate.RightStickX = 0;
            m_bStickR_X_Rgh_Lft_MovementBothDown[ControllerType] = true;
        }
        else
        {
            ControllerToUpdate.RightStickX = PAD_STICK_MAX;
        }
    }
    if (FrontEndMenuManager.m_ControlMethod == 1)  // the joypad
    {
        if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_UP, ControllerType) == ButtonPress)
        {
            if (ControllerToUpdate.RightStickY == -PAD_STICK_MAX || m_bStickR_Up_Dwn_MovementBothDown[ControllerType])
            {
                ControllerToUpdate.RightStickY = 0;
                m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = true;
            }
            else
            {
                ControllerToUpdate.RightStickY = PAD_STICK_MAX;
            }
        }
        if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_DOWN, ControllerType) == ButtonPress)
        {
            if (ControllerToUpdate.RightStickY == PAD_STICK_MAX || m_bStickR_Up_Dwn_MovementBothDown[ControllerType])
            {
                ControllerToUpdate.RightStickY = 0;
                m_bStickR_Up_Dwn_MovementBothDown[ControllerType] = true;
            }
            else
            {
                ControllerToUpdate.RightStickY = -PAD_STICK_MAX;
            }
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_AllStates(RwInt32 ButtonPress,
                                                                            eControllerType ControllerType,
                                                                            CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, ControllerType) == ButtonPress)
        ControllerToUpdate.Select = PAD_BUTTON_PRESSED;
    if (GetControllerKeyAssociatedWithAction(CONVERSATION_NO, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.DPadRight)
        {
            ControllerToUpdate.DPadLeft = 0;
            ControllerToUpdate.DPadRight = 0;
        }
        else
        {
            ControllerToUpdate.DPadLeft = PAD_BUTTON_PRESSED;
        }
    }
    if (GetControllerKeyAssociatedWithAction(CONVERSATION_YES, ControllerType) == ButtonPress)
    {
        if (ControllerToUpdate.DPadLeft)
        {
            ControllerToUpdate.DPadLeft = 0;
            ControllerToUpdate.DPadRight = 0;
        }
        else
        {
            ControllerToUpdate.DPadRight = PAD_BUTTON_PRESSED;
        }
    }
    if (GetControllerKeyAssociatedWithAction(NETWORK_TALK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bChatIndicated = PAD_BUTTON_PRESSED;
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_VehicleAndThirdPersonOnly(
    RwInt32 ButtonPress, eControllerType ControllerType, CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, ControllerType) == ButtonPress)
        ControllerToUpdate.ButtonTriangle = PAD_BUTTON_PRESSED;
}

void CControllerConfigManager::AffectControllerStateOn_ButtonDown_DebugStuff(RwInt32 ButtonPress,
                                                                             eControllerType ControllerType)
{
}

void CControllerConfigManager::UpdateJoyInConfigMenus_ButtonUp(RwInt32 ButtonPress, int PadNumber)
{
    if (ButtonPress != NO_JOYBUTTONS)
    {
        CPad *pPad = CPad::GetPad(PadNumber);
        if (pPad)
        {
            switch (ButtonPress)
            {
            case JOYBUTTON_SIXTEEN:
                pPad->PCTempJoyState.DPadLeft = 0;
                break;
            case JOYBUTTON_FIFTHTEEN:
                pPad->PCTempJoyState.DPadDown = 0;
                break;
            case JOYBUTTON_FOURTEEN:
                pPad->PCTempJoyState.DPadRight = 0;
                break;
            case JOYBUTTON_THIRTEEN:
                pPad->PCTempJoyState.DPadUp = 0;
                break;
            case JOYBUTTON_TWELVE:
                if (PadNumber == 1)
                    pPad->PCTempJoyState.Start = 0;
                break;
            case JOYBUTTON_ELEVEN:
                pPad->PCTempJoyState.ShockButtonR = 0;
                break;
            case JOYBUTTON_TEN:
                pPad->PCTempJoyState.ShockButtonL = 0;
                break;
            case JOYBUTTON_NINE:
                pPad->PCTempJoyState.Select = 0;
                break;
            case JOYBUTTON_EIGHT:
                pPad->PCTempJoyState.RightShoulder1 = 0;
                break;
            case JOYBUTTON_SEVEN:
                pPad->PCTempJoyState.LeftShoulder1 = 0;
                break;
            case JOYBUTTON_SIX:
                pPad->PCTempJoyState.RightShoulder2 = 0;
                break;
            case JOYBUTTON_FIVE:
                pPad->PCTempJoyState.LeftShoulder2 = 0;
                break;
            }

            // The face-button switches count down like the first switch (whose lines go 16 to 5); only the else
            // switch's order shows in the code: case 1 has to be last, or the early exits branch to another return.
            if (AllValidWinJoys.JoyStickNum[0].wVendorID == 0x3427 &&
                AllValidWinJoys.JoyStickNum[0].wProductID == 0x1190)
            {
                switch (ButtonPress)
                {
                case JOYBUTTON_FOUR:
                    pPad->PCTempJoyState.ButtonSquare = 0;
                    break;
                case JOYBUTTON_THREE:
                    pPad->PCTempJoyState.ButtonCross = 0;
                    break;
                case JOYBUTTON_TWO:
                    pPad->PCTempJoyState.ButtonCircle = 0;
                    break;
                case JOYBUTTON_ONE:
                    pPad->PCTempJoyState.ButtonTriangle = 0;
                    break;
                }
            }
            else
            {
                switch (ButtonPress)
                {
                case JOYBUTTON_FOUR:
                    pPad->PCTempJoyState.ButtonTriangle = 0;
                    break;
                case JOYBUTTON_THREE:
                    pPad->PCTempJoyState.ButtonSquare = 0;
                    break;
                case JOYBUTTON_TWO:
                    pPad->PCTempJoyState.ButtonCross = 0;
                    break;
                case JOYBUTTON_ONE:
                    pPad->PCTempJoyState.ButtonCircle = 0;
                    break;
                }
            }
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonUp(RwInt32 ButtonPress, eControllerType ControllerType)
{
    bool CanUpdate = true;

    if (ControllerType == KEYBOARD || ControllerType == OPTIONAL_EXTRA_KEY)
    {
        if (ButtonPress == rsNULL)
            CanUpdate = false;
    }
    if (ControllerType == JOY_STICK)
    {
        if (ButtonPress == NO_JOYBUTTONS)
            CanUpdate = false;
    }
    if (ControllerType == MOUSE)
    {
        if (ButtonPress == NO_BUTTON)
            CanUpdate = false;
    }

    CControllerState *ControllerToUpdate = NULL;
    switch (ControllerType)
    {
    case KEYBOARD:
    case OPTIONAL_EXTRA_KEY:
        ControllerToUpdate = &CPad::GetPad(0)->PCTempKeyState;
        break;
    case MOUSE:
        ControllerToUpdate = &CPad::GetPad(0)->PCTempMouseState;
        break;
    case JOY_STICK:
        ControllerToUpdate = &CPad::GetPad(0)->PCTempJoyState;
        break;
    }

    if (CanUpdate == true)
    {
        CPad *pPad0 = CPad::GetPad(0);

        if (pPad0)
        {
            if (!gMobileMenu.IsActive())
                AffectControllerStateOn_ButtonUp_All_Player_States(ButtonPress, ControllerType, *ControllerToUpdate);
        }
    }
}

void CControllerConfigManager::AffectControllerStateOn_ButtonUp_All_Player_States(RwInt32 ButtonPress,
                                                                                  eControllerType ControllerType,
                                                                                  CControllerState &ControllerToUpdate)
{
    if (GetControllerKeyAssociatedWithAction(NETWORK_TALK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bChatIndicated = 0;
    if (GetControllerKeyAssociatedWithAction(VEHICLE_MOUSELOOK, ControllerType) == ButtonPress)
        ControllerToUpdate.m_bVehicleMouseLook = 0;
}

void CControllerConfigManager::AffectControllerStateOn_ButtonUp_DebugStuff(RwInt32 ButtonPress,
                                                                           eControllerType ControllerType)
{
}

void CControllerConfigManager::AffectPadFromKeyBoard()
{
    int ActionNumber;
    RwInt32 KeyFromArrayZero = 0;
    RwInt32 KeyFromArrayOne = 0;
    bool ProcessKeyDown = false;
    RsKeyStatus ks;

    if (!CPad::GetMapPadOneToPadTwo())
    {
        if (!gMobileMenu.IsActive())
            ProcessKeyDown = true;
    }

    for (ActionNumber = 0; ActionNumber < NUM_OF_CONTROLLER_ACTIONS; ActionNumber++)
    {
        KeyFromArrayZero = GetControllerKeyAssociatedWithAction((e_ControllerAction)ActionNumber, KEYBOARD);
        if (GetIsKeyboardKeyDown((RsKeyCodes)KeyFromArrayZero))
        {
            // while the menu's up, or pad one is mapped to pad two, a key held goes into ks and no further
            if (ProcessKeyDown == false)
                ks.keyCharCode = KeyFromArrayZero;
            else
                AffectControllerStateOn_ButtonDown(KeyFromArrayZero, KEYBOARD);
        }

        KeyFromArrayOne = GetControllerKeyAssociatedWithAction((e_ControllerAction)ActionNumber, OPTIONAL_EXTRA_KEY);
        if (GetIsKeyboardKeyDown((RsKeyCodes)KeyFromArrayOne))
        {
            if (ProcessKeyDown == false)
                ks.keyCharCode = KeyFromArrayOne;
            else
                AffectControllerStateOn_ButtonDown(KeyFromArrayOne, OPTIONAL_EXTRA_KEY);
        }

        if (!GetIsKeyboardKeyDown((RsKeyCodes)KeyFromArrayZero))
            AffectControllerStateOn_ButtonUp(KeyFromArrayZero, KEYBOARD);
        else if (!GetIsKeyboardKeyDown((RsKeyCodes)KeyFromArrayOne))
            AffectControllerStateOn_ButtonUp(KeyFromArrayOne, OPTIONAL_EXTRA_KEY);
    }
}

void CControllerConfigManager::AffectPadFromMouse()
{
    int ActionNumber;
    RwInt32 KeyFromArrayMouse = 0;
    bool ProcessMouseDown = false;

    for (ActionNumber = 0; ActionNumber < NUM_OF_CONTROLLER_ACTIONS; ActionNumber++)
    {
        KeyFromArrayMouse = GetControllerKeyAssociatedWithAction((e_ControllerAction)ActionNumber, MOUSE);
        // Nothing sets ProcessMouseDown, so only a button's release reaches the pad here. What this if's body held
        // can't be told: it left no code, only the (exported, so kept) call and the local's constant location.
        if (GetIsMouseButtonDown((RsKeyCodes)KeyFromArrayMouse))
        {
            if (ProcessMouseDown)
                AffectControllerStateOn_ButtonDown(KeyFromArrayMouse, MOUSE);
        }
        if (GetIsMouseButtonUp((RsKeyCodes)KeyFromArrayMouse) == true)
            AffectControllerStateOn_ButtonUp(KeyFromArrayMouse, MOUSE);
    }
}

void CControllerConfigManager::ClearSimButtonPressCheckers()
{
    int ArrToEnter;

    for (ArrToEnter = 0; ArrToEnter < MAX_WAYS_OF_CONTROL; ArrToEnter++)
    {
        m_bStickL_X_Rgh_Lft_MovementBothDown[ArrToEnter] = false;
        m_bStickL_Up_Dwn_MovementBothDown[ArrToEnter] = false;
        m_bStickR_X_Rgh_Lft_MovementBothDown[ArrToEnter] = false;
        m_bStickR_Up_Dwn_MovementBothDown[ArrToEnter] = false;
    }
}

bool CControllerConfigManager::GetIsKeyboardKeyDown(RsKeyCodes RwKeyCodeToCheck)
{
    OSKeyboardKey key = RsKeyToOSWKey(RwKeyCodeToCheck);
    if (key == KK_MAX)
        return false;
    return LIB_KeyboardIsDown(key);
}

bool CControllerConfigManager::GetIsKeyboardKeyJustDown(RsKeyCodes RwKeyCodeToCheck)
{
    OSKeyboardKey key = RsKeyToOSWKey(RwKeyCodeToCheck);
    if (key == KK_MAX)
        return false;
    return LIB_KeyboardPressed(key);
}

// RwKeyCodeToCheck holds an eMouseButtons in these three, despite its type (the mangled names have RsKeyCodes)
bool CControllerConfigManager::GetIsMouseButtonDown(RsKeyCodes RwKeyCodeToCheck)
{
    switch (RwKeyCodeToCheck)
    {
    case LEFT_MS_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bLeftButton)
            return true;
        break;
    case MIDDLE_MS_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bMiddleButton)
            return true;
        break;
    case RIGHT_MS_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bRightButton)
            return true;
        break;
    case WHEEL_MS_UP:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedUp)
            return true;
        break;
    case WHEEL_MS_DOWN:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedDown)
            return true;
        break;
    case FIRST_MS_X_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bMsFirstXButton)
            return true;
        break;
    case SECOND_MS_X_BUTTON:
        if (CPad::GetPad(0)->NewMouseControllerState.m_bMsSecondXButton)
            return true;
        break;
    }
    return false;
}

bool CControllerConfigManager::GetIsMouseButtonUp(RsKeyCodes RwKeyCodeToCheck)
{
    switch (RwKeyCodeToCheck)
    {
    case LEFT_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bLeftButton)
            return true;
        break;
    case MIDDLE_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMiddleButton)
            return true;
        break;
    case RIGHT_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bRightButton)
            return true;
        break;
    case WHEEL_MS_UP:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedUp)
            return true;
        break;
    case WHEEL_MS_DOWN:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedDown)
            return true;
        break;
    case FIRST_MS_X_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMsFirstXButton)
            return true;
        break;
    case SECOND_MS_X_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMsSecondXButton)
            return true;
        break;
    }
    return false;
}

// original bug: this tests the right button for MIDDLE_MS_BUTTON and the middle one for RIGHT_MS_BUTTON (unlike
// GetIsMouseButtonDown/Up)
bool CControllerConfigManager::GetIsMouseButtonJustUp(RsKeyCodes RwKeyCodeToCheck)
{
    switch (RwKeyCodeToCheck)
    {
    case LEFT_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bLeftButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bLeftButton)
            return true;
        break;
    case MIDDLE_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bRightButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bRightButton)
            return true;
        break;
    case RIGHT_MS_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMiddleButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bMiddleButton)
            return true;
        break;
    case WHEEL_MS_UP:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedUp &&
            CPad::GetPad(0)->OldMouseControllerState.m_bWheelMovedUp)
            return true;
        break;
    case WHEEL_MS_DOWN:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bWheelMovedDown &&
            CPad::GetPad(0)->OldMouseControllerState.m_bWheelMovedDown)
            return true;
        break;
    case FIRST_MS_X_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMsFirstXButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bMsFirstXButton)
            return true;
        break;
    case SECOND_MS_X_BUTTON:
        if (!CPad::GetPad(0)->NewMouseControllerState.m_bMsSecondXButton &&
            CPad::GetPad(0)->OldMouseControllerState.m_bMsSecondXButton)
            return true;
        break;
    }
    return false;
}

// The DeleteMatching* functions take a key away from each action in their group that has it, when a new action gets
// that key (DeleteMatchingActionInitiators picks the groups).
void CControllerConfigManager::DeleteMatchingCommonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                            eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (GetControllerKeyAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, ControllerTypeToBeChecked) ==
            KeyToBeChecked)
            ClearSettingsAssociatedWithAction(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(NETWORK_TALK, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(NETWORK_TALK, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(SWITCH_DEBUG_CAM_ON, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(SWITCH_DEBUG_CAM_ON, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(TOGGLE_DPAD, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(TOGGLE_DPAD, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(TAKE_SCREEN_SHOT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(TAKE_SCREEN_SHOT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(SHOW_MOUSE_POINTER_TOGGLE, ControllerTypeToBeChecked) ==
            KeyToBeChecked)
            ClearSettingsAssociatedWithAction(SHOW_MOUSE_POINTER_TOGGLE, ControllerTypeToBeChecked);
    }
}

void CControllerConfigManager::DeleteMatching3rdPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                               eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (GetControllerKeyAssociatedWithAction(GO_LEFT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(GO_LEFT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(GO_RIGHT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(GO_RIGHT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(GROUP_CONTROL_FWD, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(GROUP_CONTROL_BWD, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(CONVERSATION_NO, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(CONVERSATION_NO, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(CONVERSATION_YES, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(CONVERSATION_YES, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_CYCLE_WEAPON_LEFT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_CYCLE_WEAPON_RIGHT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(PED_JUMPING, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_JUMPING, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(PED_SPRINT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_SPRINT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(PED_LOOKBEHIND, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_LOOKBEHIND, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(PED_DUCK, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_DUCK, ControllerTypeToBeChecked);
        // on a joypad these two share a button (InitDefaultControlConfigJoyPad): one mustn't clear the other
        if (GetControllerKeyAssociatedWithAction(PED_ANSWER_PHONE, ControllerTypeToBeChecked) == KeyToBeChecked)
        {
            if ((Action != PED_FIREWEAPON_ALT && FrontEndMenuManager.m_ControlMethod == 1) ||
                FrontEndMenuManager.m_ControlMethod == 0)
                ClearSettingsAssociatedWithAction(PED_ANSWER_PHONE, ControllerTypeToBeChecked);
        }
        if (GetControllerKeyAssociatedWithAction(PED_WALK, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_WALK, ControllerTypeToBeChecked);
        if (FrontEndMenuManager.m_ControlMethod == 1)
        {
            if (GetControllerKeyAssociatedWithAction(PED_CENTER_CAMERA_BEHIND_PLAYER, ControllerTypeToBeChecked) ==
                KeyToBeChecked)
                ClearSettingsAssociatedWithAction(PED_CENTER_CAMERA_BEHIND_PLAYER, ControllerTypeToBeChecked);
        }
    }
}

void CControllerConfigManager::DeleteMatching1rst3rdPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                                   eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        // on a joypad these two share a button (InitDefaultControlConfigJoyPad): one mustn't clear the other
        if (GetControllerKeyAssociatedWithAction(PED_FIREWEAPON_ALT, ControllerTypeToBeChecked) == KeyToBeChecked)
        {
            if ((Action != PED_ANSWER_PHONE && FrontEndMenuManager.m_ControlMethod == 1) ||
                FrontEndMenuManager.m_ControlMethod == 0)
                ClearSettingsAssociatedWithAction(PED_FIREWEAPON_ALT, ControllerTypeToBeChecked);
        }
        if (GetControllerKeyAssociatedWithAction(PED_FIREWEAPON, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_FIREWEAPON, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(PED_LOCK_TARGET, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_LOCK_TARGET, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(GO_FORWARD, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(GO_FORWARD, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(GO_BACK, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(GO_BACK, ControllerTypeToBeChecked);
        if (FrontEndMenuManager.m_ControlMethod == 1)
        {
            if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_LEFT, ControllerTypeToBeChecked) ==
                KeyToBeChecked)
                ClearSettingsAssociatedWithAction(PED_1RST_PERSON_LOOK_LEFT, ControllerTypeToBeChecked);
            if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_RIGHT, ControllerTypeToBeChecked) ==
                KeyToBeChecked)
                ClearSettingsAssociatedWithAction(PED_1RST_PERSON_LOOK_RIGHT, ControllerTypeToBeChecked);
            if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_DOWN, ControllerTypeToBeChecked) ==
                KeyToBeChecked)
                ClearSettingsAssociatedWithAction(PED_1RST_PERSON_LOOK_DOWN, ControllerTypeToBeChecked);
            if (GetControllerKeyAssociatedWithAction(PED_1RST_PERSON_LOOK_UP, ControllerTypeToBeChecked) ==
                KeyToBeChecked)
                ClearSettingsAssociatedWithAction(PED_1RST_PERSON_LOOK_UP, ControllerTypeToBeChecked);
        }
    }
}

void CControllerConfigManager::DeleteMatchingVehicleControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                             eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_FIREWEAPON, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_LEFT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_STEER_LEFT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_RIGHT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_STEER_RIGHT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_UP, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_STEER_UP, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_STEER_DOWN, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_STEER_DOWN, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_ACCELERATE, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_ACCELERATE, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_BRAKE, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_BRAKE, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_RADIO_STATION_UP, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, ControllerTypeToBeChecked) ==
            KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_RADIO_TRACK_SKIP, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_RADIO_TRACK_SKIP, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_HORN, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_HORN, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(TOGGLE_SUBMISSIONS, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(TOGGLE_SUBMISSIONS, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_HANDBRAKE, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_LOOKLEFT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_LOOKLEFT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_LOOKRIGHT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_LOOKRIGHT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_LOOKBEHIND, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_LOOKBEHIND, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_MOUSELOOK, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_MOUSELOOK, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETLEFT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_TURRETLEFT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETRIGHT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_TURRETRIGHT, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETUP, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_TURRETUP, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(VEHICLE_TURRETDOWN, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_TURRETDOWN, ControllerTypeToBeChecked);
    }
}

void CControllerConfigManager::DeleteMatchingVehicle_3rdPersonControls(e_ControllerAction Action,
                                                                       RwInt32 KeyToBeChecked,
                                                                       eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (GetControllerKeyAssociatedWithAction(VEHICLE_ENTER_EXIT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(VEHICLE_ENTER_EXIT, ControllerTypeToBeChecked);
    }
}

void CControllerConfigManager::DeleteMatching1rstPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                                eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        if (GetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_IN, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_SNIPER_ZOOM_IN, ControllerTypeToBeChecked);
        if (GetControllerKeyAssociatedWithAction(PED_SNIPER_ZOOM_OUT, ControllerTypeToBeChecked) == KeyToBeChecked)
            ClearSettingsAssociatedWithAction(PED_SNIPER_ZOOM_OUT, ControllerTypeToBeChecked);
    }
}

// Frees a key for Action: from the groups of actions that can be used in the same situations as it.
void CControllerConfigManager::DeleteMatchingActionInitiators(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                              eControllerType ControllerTypeToBeChecked)
{
    if (!GetIsKeyBlank(KeyToBeChecked, ControllerTypeToBeChecked))
    {
        switch (GetActionType(Action))
        {
        case THIRD_PERSON:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rst3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicle_3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        case IN_CAR:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicleControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicle_3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        case IN_CAR_THIRD_PERSON:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rst3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicleControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        case FIRST_THIRD_PERSON:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rstPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rst3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicle_3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        case COMMON_CONTROLS:
            DeleteMatchingCommonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rstPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching1rst3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatching3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicleControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            DeleteMatchingVehicle_3rdPersonControls(Action, KeyToBeChecked, ControllerTypeToBeChecked);
            break;
        default:
            break;
        }
    }
}

bool CControllerConfigManager::GetIsKeyBlank(RwInt32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked)
{
    switch (ControllerTypeToBeChecked)
    {
    case KEYBOARD:
    case OPTIONAL_EXTRA_KEY:
        if (KeyToBeChecked != rsNULL)
            return false;
        break;
    case JOY_STICK:
        if (KeyToBeChecked != NO_JOYBUTTONS)
            return false;
        break;
    case MOUSE:
        if (KeyToBeChecked != NO_BUTTON)
            return false;
        break;
    }
    return true;
}

eACTION_TYPE CControllerConfigManager::GetActionType(e_ControllerAction Action)
{
    // The case groups are in DeleteMatchingActionInitiators' order (its line table has them), after one label
    // that returns NO_ACTION_TYPE: SimplifyCFG drops that case with removeCase, which moves the last case
    // (COMMON_CONTROLS's) into its slot, and the inlined switch's case order sets that function's literal pool.
    // The label's value can't be told from the binary (this copy is a lookup table): any action without a type
    // gives the same code (#678).
    switch (Action)
    {
    case NUM_OF_1STPERSON_ACTIONS:
        return NO_ACTION_TYPE;
    case PED_CYCLE_WEAPON_RIGHT:
    case PED_CYCLE_WEAPON_LEFT:
    case PED_JUMPING:
    case PED_SPRINT:
    case PED_LOOKBEHIND:
    case PED_DUCK:
    case PED_ANSWER_PHONE:
    case PED_WALK:
    case PED_CYCLE_TARGET_LEFT:
    case PED_CYCLE_TARGET_RIGHT:
    case PED_CENTER_CAMERA_BEHIND_PLAYER:
    case CONVERSATION_YES:
    case CONVERSATION_NO:
    case GROUP_CONTROL_FWD:
    case GROUP_CONTROL_BWD:
        return THIRD_PERSON;
    case VEHICLE_FIREWEAPON:
    case VEHICLE_FIREWEAPON_ALT:
    case VEHICLE_STEER_LEFT:
    case VEHICLE_STEER_RIGHT:
    case VEHICLE_STEER_UP:
    case VEHICLE_STEER_DOWN:
    case VEHICLE_ACCELERATE:
    case VEHICLE_BRAKE:
    case VEHICLE_RADIO_STATION_UP:
    case VEHICLE_RADIO_STATION_DOWN:
    case VEHICLE_RADIO_TRACK_SKIP:
    case VEHICLE_HORN:
    case TOGGLE_SUBMISSIONS:
    case VEHICLE_HANDBRAKE:
    case VEHICLE_LOOKLEFT:
    case VEHICLE_LOOKRIGHT:
    case VEHICLE_LOOKBEHIND:
    case VEHICLE_MOUSELOOK:
    case VEHICLE_TURRETLEFT:
    case VEHICLE_TURRETRIGHT:
    case VEHICLE_TURRETUP:
    case VEHICLE_TURRETDOWN:
        return IN_CAR;
    case VEHICLE_ENTER_EXIT:
        return IN_CAR_THIRD_PERSON;
    case PED_FIREWEAPON:
    case PED_FIREWEAPON_ALT:
    case GO_FORWARD:
    case GO_BACK:
    case GO_LEFT:
    case GO_RIGHT:
    case PED_SNIPER_ZOOM_IN:
    case PED_SNIPER_ZOOM_OUT:
    case PED_1RST_PERSON_LOOK_LEFT:
    case PED_1RST_PERSON_LOOK_RIGHT:
    case PED_LOCK_TARGET:
    case PED_1RST_PERSON_LOOK_UP:
    case PED_1RST_PERSON_LOOK_DOWN:
        return FIRST_THIRD_PERSON;
    case CAMERA_CHANGE_VIEW_ALL_SITUATIONS:
    case NETWORK_TALK:
    case TOGGLE_DPAD:
    case SWITCH_DEBUG_CAM_ON:
    case TAKE_SCREEN_SHOT:
    case SHOW_MOUSE_POINTER_TOGGLE:
        return COMMON_CONTROLS;
    default:
        return NO_ACTION_TYPE;
    }
}

void CControllerConfigManager::ClearSettingsAssociatedWithAction(e_ControllerAction Action,
                                                                 eControllerType ArrayToEnter)
{
    switch (ArrayToEnter)
    {
    case KEYBOARD:
        ConfigurationForAction[Action][ArrayToEnter].m_uiActionInitiator = rsNULL;
        ConfigurationForAction[Action][ArrayToEnter].m_uiSetOrder = NO_ORDER_SET;
        break;
    case OPTIONAL_EXTRA_KEY:
        ConfigurationForAction[Action][ArrayToEnter].m_uiActionInitiator = rsNULL;
        ConfigurationForAction[Action][ArrayToEnter].m_uiSetOrder = NO_ORDER_SET;
        break;
    case MOUSE:
        ConfigurationForAction[Action][ArrayToEnter].m_uiActionInitiator = NO_BUTTON;
        ConfigurationForAction[Action][ArrayToEnter].m_uiSetOrder = NO_ORDER_SET;
        break;
    case JOY_STICK:
        ConfigurationForAction[Action][ArrayToEnter].m_uiActionInitiator = NO_JOYBUTTONS;
        ConfigurationForAction[Action][ArrayToEnter].m_uiSetOrder = NO_ORDER_SET;
        break;
    }
    ResetSettingOrder(Action);
}

GxtChar *CControllerConfigManager::GetControllerSettingTextWithOrderNumber(e_ControllerAction Action,
                                                                           eContSetOrder OrderSet)
{
    int ControllerTypes;

    for (ControllerTypes = KEYBOARD; ControllerTypes <= JOY_STICK; ControllerTypes++)
    {
        if (ConfigurationForAction[Action][ControllerTypes].m_uiSetOrder == OrderSet)
        {
            switch (ControllerTypes)
            {
            case KEYBOARD:
            case OPTIONAL_EXTRA_KEY:
                return GetControllerSettingTextKeyBoard(Action, (eControllerType)ControllerTypes);
            case MOUSE:
                return GetControllerSettingTextMouse(Action);
            case JOY_STICK:
                return GetControllerSettingTextJoystick(Action);
            }
        }
    }
    return NULL;
}

GxtChar *CControllerConfigManager::GetFirstKeyboardControllerText(e_ControllerAction Action)
{
    int ControllerTypes;

    ResetSettingOrder(Action);

    for (ControllerTypes = KEYBOARD; ControllerTypes <= OPTIONAL_EXTRA_KEY; ControllerTypes++)
    {
        if (ConfigurationForAction[Action][ControllerTypes].m_uiSetOrder != NO_ORDER_SET)
            return GetControllerSettingTextKeyBoard(Action, (eControllerType)ControllerTypes);
    }
    return NULL;
}

GxtChar *CControllerConfigManager::GetControllerSettingTextKeyBoard(e_ControllerAction Action,
                                                                    eControllerType ArrayToEnter)
{
    static GxtChar ActionText[50];
    unsigned char AsciiText[5];

    int i;

    ActionText[0] = 0;

    for (i = 0; i < 50; i++)
        ActionText[i] = 0;

    if (GetControllerKeyAssociatedWithAction(Action, ArrayToEnter) != rsNULL)
    {
        // up to 255 a key's code is its character
        if (GetControllerKeyAssociatedWithAction(Action, ArrayToEnter) >= 0 &&
            GetControllerKeyAssociatedWithAction(Action, ArrayToEnter) <= 255)
        {
            AsciiText[0] = GetControllerKeyAssociatedWithAction(Action, ArrayToEnter);
            AsciiText[1] = 0;

            switch (AsciiText[0])
            {
            case '*':
                return TheText.Get("FEC_AST");
            case ' ':
                return TheText.Get("FEC_SPC");
            }

            if (AsciiText[0] == '^' && FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_GERMAN)
            {
                ActionText[0] = '|';
                ActionText[1] = 0;
                return ActionText;
            }

            ActionText[0] = CFont::character_code(AsciiText[0]);
            if (ActionText[0] == 0)
                ActionText[0] = CFont::character_code('#');
            ActionText[1] = 0;
            return ActionText;
        }
        else
        {
            static GxtChar NewStringWithNumber[30];

            switch (ConfigurationForAction[Action][ArrayToEnter].m_uiActionInitiator)
            {
            case rsF1:
            case rsF2:
            case rsF3:
            case rsF4:
            case rsF5:
            case rsF6:
            case rsF7:
            case rsF8:
            case rsF9:
            case rsF10:
            case rsF11:
            case rsF12:
                // rsF1 comes right after rsESC, so this is the key's number
                CMessages::InsertNumberInString(TheText.Get("FEC_FNC"),
                                                GetControllerKeyAssociatedWithAction(Action, ArrayToEnter) - rsESC, -1,
                                                -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsINS:
                return TheText.Get("FEC_IRT");
            case rsDEL:
                return TheText.Get("FEC_DLL");
            case rsHOME:
                return TheText.Get("FEC_HME");
            case rsEND:
                return TheText.Get("FEC_END");
            case rsPGUP:
                return TheText.Get("FEC_PGU");
            case rsPGDN:
                return TheText.Get("FEC_PGD");
            case rsUP:
                return TheText.Get("FEC_UPA");
            case rsDOWN:
                return TheText.Get("FEC_DWA");
            case rsLEFT:
                return TheText.Get("FEC_LFA");
            case rsRIGHT:
                return TheText.Get("FEC_RFA");
            case rsNUMPAD_FRW_SLASH:
                return TheText.Get("FEC_FWS");
            case rsNUMPAD_STAR:
                return TheText.Get("FECSTAR");
            case rsNUMPAD_PLUS_SIGN:
                return TheText.Get("FEC_PLS");
            case rsNUMPAD_MINUS:
                return TheText.Get("FEC_MIN");
            case rsNUMPAD_DOT:
                return TheText.Get("FEC_DOT");
            case rsNUMPAD_ONE:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 1, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_TWO:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 2, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_THREE:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 3, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_FOUR:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 4, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_FIVE:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 5, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMLOCK:
                return TheText.Get("FEC_NLK");
            case rsNUMPAD_SIX:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 6, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_SEVEN:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 7, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_EIGHT:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 8, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_NINE:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 9, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_ZERO:
                CMessages::InsertNumberInString(TheText.Get("FEC_NMN"), 0, -1, -1, -1, -1, -1, NewStringWithNumber);
                return NewStringWithNumber;
            case rsNUMPAD_ENTER:
                return TheText.Get("FEC_ETR");
            case rsSCROLL_LOCK:
                return TheText.Get("FEC_SLK");
            case rsPAUSE_BREAK:
                return TheText.Get("FEC_PSB");
            case rsBACKSP:
                return TheText.Get("FEC_BSP");
            case rsTAB:
                return TheText.Get("FEC_TAB");
            case rsCAPSLK:
                return TheText.Get("FEC_CLK");
            case rsENTER:
                return TheText.Get("FEC_RTN");
            case rsLSHIFT:
                return TheText.Get("FEC_LSF");
            case rsRSHIFT:
                return TheText.Get("FEC_RSF");
            case rsLCTRL:
                return TheText.Get("FEC_LCT");
            case rsRCTRL:
                return TheText.Get("FEC_RCT");
            case rsLALT:
                return TheText.Get("FEC_LAL");
            case rsRALT:
                return TheText.Get("FEC_RAL");
            case rsLEFT_WINDOW_KEY:
                return TheText.Get("FEC_LWD");
            case rsRIGHT_WINDOW_KEY:
                return TheText.Get("FEC_RWD");
            case rsRIGHT_CLICK_MENU:
                return TheText.Get("FEC_WRC");
            case rsSHIFT:
                return TheText.Get("FEC_SFT");
            }
        }
    }
    return NULL;
}

GxtChar *CControllerConfigManager::GetControllerSettingTextMouse(e_ControllerAction Action)
{
    switch (ConfigurationForAction[Action][MOUSE].m_uiActionInitiator)
    {
    case LEFT_MS_BUTTON:
        return TheText.Get("FEC_MSL");
    case MIDDLE_MS_BUTTON:
        return TheText.Get("FEC_MSM");
    case RIGHT_MS_BUTTON:
        return TheText.Get("FEC_MSR");
    case WHEEL_MS_UP:
        return TheText.Get("FEC_MWF");
    case WHEEL_MS_DOWN:
        return TheText.Get("FEC_MWB");
    case FIRST_MS_X_BUTTON:
        return TheText.Get("FEC_MXO");
    case SECOND_MS_X_BUTTON:
        return TheText.Get("FEC_MXT");
    }
    return NULL;
}

GxtChar *CControllerConfigManager::GetControllerSettingTextJoystick(e_ControllerAction Action)
{
    static GxtChar NewStringWithNumber[30];

    if (ConfigurationForAction[Action][JOY_STICK].m_uiActionInitiator == NO_JOYBUTTONS)
        return NULL;
    CMessages::InsertNumberInString(TheText.Get("FEC_JBO"),
                                    ConfigurationForAction[Action][JOY_STICK].m_uiActionInitiator, -1, -1, -1, -1, -1,
                                    NewStringWithNumber);
    return NewStringWithNumber;
}

UInt32 CControllerConfigManager::GetNumOfSettingsForAction(e_ControllerAction Action)
{
    UInt32 NumOfActions = 0;

    if (ConfigurationForAction[Action][KEYBOARD].m_uiActionInitiator != rsNULL)
        NumOfActions++;
    if (ConfigurationForAction[Action][OPTIONAL_EXTRA_KEY].m_uiActionInitiator != rsNULL)
        NumOfActions++;
    if (ConfigurationForAction[Action][MOUSE].m_uiActionInitiator != NO_BUTTON)
        NumOfActions++;
    if (ConfigurationForAction[Action][JOY_STICK].m_uiActionInitiator != NO_JOYBUTTONS)
        NumOfActions++;
    return NumOfActions;
}

void CControllerConfigManager::GetGxtStringOfCommandKeys(UInt16 KeyIndex, GxtChar *pStringToFill, UInt16 MaximumLength)
{
    UInt32 TotalNumberOfOptions, OptionOrderToDisplay, NumOfOptionsFoundWithOrder;
    GxtChar *ControllerActionText;
    Int8 controlMethod = FrontEndMenuManager.m_ControlMethod;
    GxtChar *pRetString = NULL;

    // the text of the first setting found: the control method's device, the keys, then any other device
    if (controlMethod)
        pRetString = GetControllerSettingTextJoystick((e_ControllerAction)KeyIndex);
    else
        pRetString = GetControllerSettingTextMouse((e_ControllerAction)KeyIndex);

    if (pRetString == NULL)
        pRetString = GetControllerSettingTextKeyBoard((e_ControllerAction)KeyIndex, KEYBOARD);

    if (pRetString == NULL)
        pRetString = GetControllerSettingTextKeyBoard((e_ControllerAction)KeyIndex, OPTIONAL_EXTRA_KEY);

    if (pRetString == NULL)
        pRetString = GetControllerSettingTextJoystick((e_ControllerAction)KeyIndex);

    if (pRetString == NULL)
        pRetString = GetControllerSettingTextMouse((e_ControllerAction)KeyIndex);

    // original bug: GxtStringCopy's limit takes the string's own length off, cutting strings longer than half of
    // MaximumLength that would fit
    UInt16 BigStringLength = pRetString ? CMessages::GetGxtStringLength(pRetString) : 0;
    CMessages::GxtStringCopy(pStringToFill, pRetString, MaximumLength - BigStringLength);
}

Int32 CControllerConfigManager::GetControllerKeyAssociatedWithAction(e_ControllerAction Action,
                                                                     eControllerType ControllerArraytoEnter)
{
    return ConfigurationForAction[Action][ControllerArraytoEnter].m_uiActionInitiator;
}

// Copies m_NewJoyState's bits to the pad's m_arrJoyButtonState: entry N is button N + 1, as in the joy states
void CControllerConfigManager::UpdateJoyButtonState(int PadID)
{
    int Button;

    for (Button = 0; Button < MAX_NO_POSSIBLE_BUTTON_RESPONSES; Button++)
        m_arrJoyButtonState[PadID][Button] = false;

    for (int ButtonNo = 0; ButtonNo < MAX_NO_POSSIBLE_BUTTON_RESPONSES; ButtonNo++)
        m_arrJoyButtonState[PadID][ButtonNo] = (m_NewJoyState >> ButtonNo) & 1;
}

bool CControllerConfigManager::GetIsActionAButtonCombo(e_ControllerAction Action)
{
    return false;
}

GxtChar *CControllerConfigManager::GetButtonComboText(e_ControllerAction Action)
{
    switch (Action)
    {
    case VEHICLE_LOOKBEHIND:
        return TheText.Get("FEC_LBC");
    default:
        return NULL;
    }
}

// The new setting goes last in the action's order (and so do the mouse's, below).
void CControllerConfigManager::SetControllerKeyAssociatedWithAction(e_ControllerAction Action, Int32 RwKeyCode,
                                                                    eControllerType ControllerArraytoEnter)
{
    ResetSettingOrder(Action);
    UInt32 SetOrder = GetNumOfSettingsForAction(Action) + 1;
    ConfigurationForAction[Action][ControllerArraytoEnter].m_uiActionInitiator = RwKeyCode;
    ConfigurationForAction[Action][ControllerArraytoEnter].m_uiSetOrder = (eContSetOrder)SetOrder;
}

Int32 CControllerConfigManager::GetMouseButtonAssociatedWithAction(e_ControllerAction Action)
{
    return ConfigurationForAction[Action][MOUSE].m_uiActionInitiator;
}

void CControllerConfigManager::SetMouseButtonAssociatedWithAction(e_ControllerAction Action, Int32 MouseAction)
{
    UInt32 SetOrder = GetNumOfSettingsForAction(Action) + 1;
    ConfigurationForAction[Action][MOUSE].m_uiActionInitiator = MouseAction;
    ConfigurationForAction[Action][MOUSE].m_uiSetOrder = (eContSetOrder)SetOrder;
}

// Closes the gaps a cleared setting left in the action's order: an order nothing has goes to the setting with the
// lowest order above it, so the settings are numbered from FIRST.
void CControllerConfigManager::ResetSettingOrder(e_ControllerAction Action)
{
    int OrderToSet;
    int ArrayIn = KEYBOARD;
    int ArrayOfLowestOrderSoFar = KEYBOARD;
    bool FoundMatch = false;
    bool FoundLower = false;

    for (OrderToSet = FIRST; OrderToSet < NUM_OR_ORDER_STATES; OrderToSet++)
    {
        FoundMatch = false;
        for (ArrayIn = KEYBOARD; ArrayIn <= JOY_STICK; ArrayIn++)
        {
            if (ConfigurationForAction[Action][ArrayIn].m_uiSetOrder == OrderToSet)
                FoundMatch = true;
        }
        if (!FoundMatch)
        {
            FoundLower = false;
            for (ArrayIn = KEYBOARD; ArrayIn <= JOY_STICK; ArrayIn++)
            {
                if (ConfigurationForAction[Action][ArrayIn].m_uiSetOrder > OrderToSet &&
                    ConfigurationForAction[Action][ArrayIn].m_uiSetOrder != NO_ORDER_SET)
                {
                    if (FoundLower)
                    {
                        if (ConfigurationForAction[Action][ArrayIn].m_uiSetOrder <
                            ConfigurationForAction[Action][ArrayOfLowestOrderSoFar].m_uiSetOrder)
                            ArrayOfLowestOrderSoFar = ArrayIn;
                    }
                    else
                    {
                        ArrayOfLowestOrderSoFar = ArrayIn;
                        FoundLower = true;
                    }
                }
            }
            if (FoundLower)
                ConfigurationForAction[Action][ArrayOfLowestOrderSoFar].m_uiSetOrder = (eContSetOrder)OrderToSet;
        }
    }
}
