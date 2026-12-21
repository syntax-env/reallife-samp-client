#include "HID.h"
#include <math.h>
#include "HIDJoystickAmazon.h"
#include "HIDJoystickAndroidTV.h"
#include "HIDJoystickIOSExtended.h"
#include "HIDJoystickIOSSimple.h"
#include "HIDJoystickMogaPocket.h"
#include "HIDJoystickMogaPro.h"
#include "HIDJoystickPS3.h"
#include "HIDJoystickXbox360.h"
#include "HIDKeyboardPC.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../../OSWrapper/OS_BASE/OS/OSPointer.h"

OSPointingDevice OS_PointerGetType(int deviceIndex);
bool OS_GamepadIsConnected(unsigned int padId, OSGamepadType *pType);
float OS_GamepadAxis(unsigned int padId, unsigned int axisId);
OSPointerState LIB_GamepadState(int gamepad, int gamepadButton);

CHID *CHID::m_pInstance[4];
OSGamepadType CHID::m_GamepadType[4] = {(OSGamepadType)-1};
int CHID::m_nDeadFrames;
OSArray<MappingPair> CHID::m_MappingPairs;
int CHID::currentInstanceIndex;
bool CHID::bAllowKeyboardInstance = true;

// The mappings' names, in HIDMapping's order: GetMappingByName returns a name's index as the mapping. A few of the
// later names keep the HID_ prefix, as the original spells them
CHID::CHID()
{
    m_nDeadFrames = 0;
    m_MappingPairs.Clear();
    m_MappingPairs.Add(MappingPair(HID_MAPPING_UNKNOWN, "MAPPING_UNKNOWN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ATTACK, "MAPPING_ATTACK"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_SPRINT, "MAPPING_SPRINT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_JUMP, "MAPPING_JUMP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_CROUCH, "MAPPING_CROUCH"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ENTER_CAR, "MAPPING_ENTER_CAR"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_BRAKE, "MAPPING_BRAKE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_HANDBRAKE, "MAPPING_HANDBRAKE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ACCELERATE, "MAPPING_ACCELERATE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_CAMERA_CLOSER, "MAPPING_CAMERA_CLOSER"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_CAMERA_FARTHER, "MAPPING_CAMERA_FARTHER"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_HORN, "MAPPING_HORN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_RADIO_PREV_STATION, "MAPPING_RADIO_PREV_STATION"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_RADIO_NEXT_STATION, "MAPPING_RADIO_NEXT_STATION"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_VITAL_STATS, "MAPPING_VITAL_STATS"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_NEXT_WEAPON, "MAPPING_NEXT_WEAPON"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_PREV_WEAPON, "MAPPING_PREV_WEAPON"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_RADAR, "MAPPING_RADAR"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_PED_LOOK_BACK, "MAPPING_PED_LOOK_BACK"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_VEHICLE_LOOK_LEFT, "MAPPING_VEHICLE_LOOK_LEFT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_VEHICLE_LOOK_RIGHT, "MAPPING_VEHICLE_LOOK_RIGHT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_VEHICLE_LOOK_BACK, "MAPPING_VEHICLE_LOOK_BACK"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MISSION_START_AND_CANCEL, "MAPPING_MISSION_START_AND_CANCEL"));
    m_MappingPairs.Add(
        MappingPair(HID_MAPPING_MISSION_START_AND_CANCEL_VIGILANTE, "MAPPING_MISSION_START_AND_CANCEL_VIGILANTE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_VEHICLE_STEER_X, "MAPPING_VEHICLE_STEER_X"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_VEHICLE_STEER_Y, "MAPPING_VEHICLE_STEER_Y"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_VEHICLE_STEER_LEFT, "MAPPING_VEHICLE_STEER_LEFT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_VEHICLE_STEER_RIGHT, "MAPPING_VEHICLE_STEER_RIGHT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_LOOK_X, "MAPPING_LOOK_X"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_LOOK_Y, "MAPPING_LOOK_Y"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_PED_MOVE_X, "MAPPING_PED_MOVE_X"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_PED_MOVE_Y, "MAPPING_PED_MOVE_Y"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_AUTO_HYDRAULICS, "MAPPING_AUTO_HYDRAULICS"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_SWAP_WEAPONS_AND_PURCHASE, "MAPPING_SWAP_WEAPONS_AND_PURCHASE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_WEAPON_ZOOM_IN, "MAPPING_WEAPON_ZOOM_IN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_WEAPON_ZOOM_OUT, "MAPPING_WEAPON_ZOOM_OUT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ENTER_AND_EXIT_TARGETING, "MAPPING_ENTER_AND_EXIT_TARGETING"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_VEHICLE_BOMB, "MAPPING_VEHICLE_BOMB"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_TURRET_LEFT, "MAPPING_TURRET_LEFT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_TURRET_RIGHT, "MAPPING_TURRET_RIGHT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MAGNET, "MAPPING_MAGNET"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_SKIP_CUTSCENE, "MAPPING_SKIP_CUTSCENE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_GANG_RECRUIT, "MAPPING_GANG_RECRUIT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_GANG_IGNORE, "MAPPING_GANG_IGNORE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_GANG_FOLLOW, "MAPPING_GANG_FOLLOW"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_GANG_HOLD_POSITION, "MAPPING_GANG_HOLD_POSITION"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_RHYTHM_UP, "MAPPING_RHYTHM_UP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_RHYTHM_DOWN, "MAPPING_RHYTHM_DOWN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_RHYTHM_LEFT, "MAPPING_RHYTHM_LEFT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_RHYTHM_RIGHT, "MAPPING_RHYTHM_RIGHT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_DROP_CRANE, "MAPPING_DROP_CRANE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_DROP_ITEM, "MAPPING_DROP_ITEM"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_PHONE, "MAPPING_PHONE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_NITRO, "MAPPING_NITRO"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_CRANE_UP, "MAPPING_CRANE_UP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_CRANE_DOWN, "MAPPING_CRANE_DOWN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ACCEPT, "MAPPING_ACCEPT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_CANCEL, "MAPPING_CANCEL"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_GRAB, "MAPPING_GRAB"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_STINGER, "MAPPING_STINGER"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MENU_DOWN, "MAPPING_MENU_DOWN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MENU_UP, "MAPPING_MENU_UP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MENU_LEFT, "MAPPING_MENU_LEFT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MENU_RIGHT, "MAPPING_MENU_RIGHT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MENU_ACCEPT, "MAPPING_MENU_ACCEPT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MENU_BACK, "MAPPING_MENU_BACK"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MENU_MAP, "MAPPING_MENU_MAP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ARCADE_BUTTON, "MAPPING_ARCADE_BUTTON"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ARCADE_POWER_OFF, "MAPPING_ARCADE_POWER_OFF"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ARCADE_RESET, "MAPPING_ARCADE_RESET"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ARCADE_JOYSTICK, "MAPPING_ARCADE_JOYSTICK"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_GYM_ACTION, "MAPPING_GYM_ACTION"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_GYM_EASIER_LEVEL, "MAPPING_GYM_EASIER_LEVEL"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_GYM_HARDER_LEVEL, "MAPPING_GYM_HARDER_LEVEL"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_BLACK_JACK_SPLIT, "MAPPING_BLACK_JACK_SPLIT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_BLACK_JACK_DOUBLE, "MAPPING_BLACK_JACK_DOUBLE"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_BLACK_JACK_HIT, "MAPPING_BLACK_JACK_HIT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_BLACK_JACK_STAND, "MAPPING_BLACK_JACK_STAND"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_PLACE_BET, "MAPPING_PLACE_BET"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_REMOVE_BET, "MAPPING_REMOVE_BET"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_NEXT_TARGET, "MAPPING_NEXT_TARGET"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_PREV_TARGET, "MAPPING_PREV_TARGET"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_WAYPOINT_BLIP, "MAPPING_WAYPOINT_BLIP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_HELICOPTER_MAGNET_UP, "MAPPING_HELICOPTER_MAGNET_UP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_HELICOPTER_MAGNET_DOWN, "MAPPING_HELICOPTER_MAGNET_DOWN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_LOCK_HYDRAULICS, "MAPPING_LOCK_HYDRAULICS"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_FLIGHT_ASCEND, "MAPPING_FLIGHT_ASCEND"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_FLIGHT_DESCEND, "MAPPING_FLIGHT_DESCEND"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_FLIGHT_PRIMARY_ATTACK, "MAPPING_FLIGHT_PRIMARY_ATTACK"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_FLIGHT_SECONDARY_ATTACK, "MAPPING_FLIGHT_SECONDARY_ATTACK"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_FLIGHT_ALT_LEFT, "MAPPING_FLIGHT_ALT_LEFT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_FLIGHT_ALT_RIGHT, "MAPPING_FLIGHT_ALT_RIGHT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_FLIGHT_ALT_UP, "MAPPING_FLIGHT_ALT_UP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_FLIGHT_ALT_DOWN, "MAPPING_FLIGHT_ALT_DOWN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_BASKETBALL_SHOOT, "MAPPING_BASKETBALL_SHOOT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_BUNNY_HOP, "MAPPING_BUNNY_HOP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MAP_ZOOM_IN, "MAPPING_MAP_ZOOM_IN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_MAP_ZOOM_OUT, "MAPPING_MAP_ZOOM_OUT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_ALT_ATTACK, "HID_MAPPING_ALT_ATTACK"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_BLOCK, "HID_MAPPING_BLOCK"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_TAKE_COVER_LEFT, "HID_MAPPING_TAKE_COVER_LEFT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_TAKE_COVER_RIGHT, "HID_MAPPING_TAKE_COVER_RIGHT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_TOGGLE_LANDING_GEAR, "HID_MAPPING_TOGGLE_LANDING_GEAR"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_KISS, "HID_MAPPING_KISS"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_DANCING_UP, "MAPPING_DANCING_UP"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_DANCING_DOWN, "MAPPING_DANCING_DOWN"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_DANCING_LEFT, "MAPPING_DANCING_LEFT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_DANCING_RIGHT, "MAPPING_DANCING_RIGHT"));
    m_MappingPairs.Add(MappingPair(HID_MAPPING_REPLAY, "MAPPING_REPLAY"));
}

HIDMapping CHID::GetMappingByName(const char *pszMapping)
{
    for (int ndx = 0; ndx < m_MappingPairs.n(); ndx++)
    {
        if (!strcasecmp(pszMapping, m_MappingPairs[ndx].m_szMapping))
            return (HIDMapping)ndx;
    }
    return HID_MAPPING_UNKNOWN;
}

bool CHID::Implements(HIDMapping Mapping)
{
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalImplements(Mapping);
    return false;
}

bool CHID::Replaces(HIDMapping Mapping)
{
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalReplaces(Mapping);
    return false;
}

bool CHID::IsDoubleTapped(HIDMapping Mapping)
{
    if (m_nDeadFrames > 0)
        return false;
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalIsDoubleTapped(Mapping);
    return false;
}

bool CHID::Use360ClassicVitalStatsHack()
{
    return false;
}

// m_nDeadFrames counts down the frames for which every press and release query answers false
void CHID::Update()
{
    m_nDeadFrames--;
    if (m_nDeadFrames < 0)
        m_nDeadFrames = 0;
    if (m_pInstance[currentInstanceIndex])
        m_pInstance[currentInstanceIndex]->InternalUpdate();
}

bool CHID::IsJustPressed(HIDMapping Mapping)
{
    if (m_nDeadFrames > 0)
        return false;
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalIsJustPressed(Mapping);
    return false;
}

bool CHID::IsPressed(HIDMapping Mapping, float *pfValueOut)
{
    if (m_nDeadFrames > 0)
        return false;
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalIsPressed(Mapping, pfValueOut);
    return false;
}

bool CHID::IsReleased(HIDMapping Mapping)
{
    if (m_nDeadFrames > 0)
        return false;
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalIsReleased(Mapping);
    return false;
}

float CHID::GetMappingWeight(HIDMapping Mapping)
{
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalGetMappingWeight(Mapping);
    return 1.0f;
}

bool CHID::IsReleasedPositive(HIDMapping Mapping)
{
    if (m_nDeadFrames > 0)
        return false;
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalIsReleasedPositive(Mapping);
    return false;
}

bool CHID::IsReleasedNegative(HIDMapping Mapping)
{
    if (m_nDeadFrames > 0)
        return false;
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalIsReleasedNegative(Mapping);
    return false;
}

bool CHID::IsPressedPositive(HIDMapping Mapping)
{
    if (m_nDeadFrames > 0)
        return false;
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalIsPressedPositive(Mapping);
    return false;
}

bool CHID::IsPressedNegative(HIDMapping Mapping)
{
    if (m_nDeadFrames > 0)
        return false;
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalIsPressedNegative(Mapping);
    return false;
}

bool CHID::MappingIsAnalog(HIDMapping Mapping)
{
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalMappingIsAnalog(Mapping);
    return false;
}

void CHID::DrawHelpIcon(const char *pszCharacters, HIDMapping Mapping, float fX, float fY, float fHeight, int nAlpha,
                        bool bNegated)
{
    if (m_pInstance[currentInstanceIndex])
        m_pInstance[currentInstanceIndex]->InternalDrawHelpIcon(pszCharacters, Mapping, fX, fY, fHeight, nAlpha,
                                                                bNegated);
}

CSprite2d *CHID::GetHelpSprite(const char *pszCharacters, HIDMapping Mapping, CVector2D *pvecUVLeftTop,
                               CVector2D *pvecUVRightBottom)
{
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalGetHelpSprite(pszCharacters, Mapping, pvecUVLeftTop,
                                                                        pvecUVRightBottom);
    return NULL;
}

void CHID::FlushQueuedText()
{
    if (m_pInstance[currentInstanceIndex])
        m_pInstance[currentInstanceIndex]->InternalFlushQueuedText();
}

void CHID::RemoveQueuedText()
{
    if (m_pInstance[currentInstanceIndex])
        m_pInstance[currentInstanceIndex]->InternalRemoveQueuedText();
}

// Switch the input device to whatever was used last (m_GamepadType -1 means no gamepad):
//   a touch on any pointer but the first drops the current instance (back to touch);
//   a mouse click or any key but Escape, F1 and Backspace makes it the PC keyboard;
//   F11/F12 toggles the keyboard by hand and turns the touch/keyboard switching above off for good;
//   a connected gamepad gets its own instance on its first button or a stick past 0.75 (or when its type changes),
//   and loses it when disconnected
void CHID::CheckForInputChange()
{
#ifdef GTASA_WINDOWS
    if (!m_pInstance[currentInstanceIndex] && bAllowKeyboardInstance)
    {
        m_GamepadType[currentInstanceIndex] = (OSGamepadType)-1;
        m_pInstance[currentInstanceIndex] = new CHIDKeyboardPC("ButtonsKeyboard");
    }
#endif
    if (GetInputType() != HID_INPUT_TYPE_TOUCH && bAllowKeyboardInstance)
    {
        for (int ndx = 1; ndx < OS_PointerGetNumber(); ndx++)
        {
            if (LIB_PointerGetButton(ndx, 0) == OSPS_ButtonPressed)
            {
                if (m_pInstance[currentInstanceIndex])
                {
                    delete m_pInstance[currentInstanceIndex];
                    m_pInstance[currentInstanceIndex] = NULL;
                }
                m_GamepadType[currentInstanceIndex] = (OSGamepadType)-1;
                return;
            }
        }
    }

    if (GetInputType() != HID_INPUT_TYPE_KEYBOARD && bAllowKeyboardInstance)
    {
        for (int ndx = 0; ndx < 4; ndx++)
        {
            if (LIB_PointerGetButton(ndx, 0) == OSPS_ButtonPressed && OS_PointerGetType(ndx) == OSPD_Mouse)
            {
                if (m_pInstance[currentInstanceIndex])
                {
                    delete m_pInstance[currentInstanceIndex];
                    m_pInstance[currentInstanceIndex] = NULL;
                }
                m_GamepadType[currentInstanceIndex] = (OSGamepadType)-1;
                m_pInstance[currentInstanceIndex] = new CHIDKeyboardPC("ButtonsKeyboard");
                break;
            }
        }
    }

    for (int ndx = 0; ndx < KK_MAX; ndx++)
    {
        if (LIB_KeyboardPressed((OSKeyboardKey)ndx))
        {
            if (ndx == KK_F11 || ndx == KK_F12)
            {
                m_GamepadType[currentInstanceIndex] = (OSGamepadType)-1;
                if (GetInputType() != HID_INPUT_TYPE_KEYBOARD)
                {
                    if (m_pInstance[currentInstanceIndex])
                    {
                        delete m_pInstance[currentInstanceIndex];
                        m_pInstance[currentInstanceIndex] = NULL;
                    }
                    m_pInstance[currentInstanceIndex] = new CHIDKeyboardPC("ButtonsKeyboard");
                }
                else
                {
                    if (m_pInstance[currentInstanceIndex])
                    {
                        delete m_pInstance[currentInstanceIndex];
                        m_pInstance[currentInstanceIndex] = NULL;
                    }
                }
                bAllowKeyboardInstance = false;
            }
            else if (ndx != KK_ESCAPE && ndx != KK_F1 && ndx != KK_BACKSPACE)
            {
                if (GetInputType() != HID_INPUT_TYPE_KEYBOARD && bAllowKeyboardInstance)
                {
                    if (m_pInstance[currentInstanceIndex])
                    {
                        delete m_pInstance[currentInstanceIndex];
                        m_pInstance[currentInstanceIndex] = NULL;
                    }
                    m_GamepadType[currentInstanceIndex] = (OSGamepadType)-1;
                    m_pInstance[currentInstanceIndex] = new CHIDKeyboardPC("ButtonsKeyboard");
                }
            }
        }
    }

    for (int gamepadID = 0; gamepadID < 4; gamepadID++)
    {
        OSGamepadType GamepadType = (OSGamepadType)-1;
        if (OS_GamepadIsConnected(gamepadID, &GamepadType) == true)
        {
            if (!m_pInstance[gamepadID] || GamepadType != m_GamepadType[gamepadID])
            {
                bool bAxis = false;
                if (fabsf(OS_GamepadAxis(gamepadID, OSX360_AXIS_X1)) > 0.75f ||
                    fabsf(OS_GamepadAxis(gamepadID, OSX360_AXIS_Y1)) > 0.75f ||
                    fabsf(OS_GamepadAxis(gamepadID, OSX360_AXIS_X2)) > 0.75f ||
                    fabsf(OS_GamepadAxis(gamepadID, OSX360_AXIS_Y2)) > 0.75f ||
                    fabsf(OS_GamepadAxis(gamepadID, OSX360_AXIS_L2)) > 0.75f ||
                    fabsf(OS_GamepadAxis(gamepadID, OSX360_AXIS_R2)) > 0.75f)
                    bAxis = true;

                for (int ndx = 0; ndx < 16; ndx++)
                {
                    OSPointerState state = LIB_GamepadState(gamepadID, ndx);
                    if (bAxis || state == OSPS_ButtonPressed || state == OSPS_ButtonDown)
                    {
                        if (m_pInstance[gamepadID])
                        {
                            delete m_pInstance[gamepadID];
                            m_pInstance[gamepadID] = NULL;
                        }
                        switch (GamepadType)
                        {
                        case OSGT_AmazonRemote:
                        case OSGT_AmazonGamepad:
                            m_pInstance[gamepadID] = new CHIDJoystickAmazon("ButtonsXbox360");
                            break;
                        case OSGT_AndroidTV:
                            m_pInstance[gamepadID] = new CHIDJoystickAndroidTV("ButtonsXbox360");
                            break;
                        case OSGT_Xbox360:
                        case OSGT_Generic:
                        case OSGT_Nyko:
                            m_pInstance[gamepadID] = new CHIDJoystickXbox360("ButtonsXbox360");
                            break;
                        case OSGT_PS3:
                            m_pInstance[gamepadID] = new CHIDJoystickPS3("ButtonsPS3");
                            break;
                        case OSGT_Moga:
                            m_pInstance[gamepadID] = new CHIDJoystickMogaPocket("ButtonsMogaPocket");
                            break;
                        case OSGT_MogaPro:
                            m_pInstance[gamepadID] = new CHIDJoystickMogaPro("ButtonsMogaPro");
                            break;
                        case OSGT_IOSExtended:
                            m_pInstance[gamepadID] = new CHIDJoystickIOSExtended("ButtonsMoga");
                            break;
                        case OSGT_IOSSimple:
                            m_pInstance[gamepadID] = new CHIDJoystickIOSSimple("ButtonsIOSSimple");
                            break;
                        default:
                            break;
                        }
                        m_GamepadType[gamepadID] = GamepadType;
                        break;
                    }
                }
            }
        }
        else if (m_pInstance[gamepadID] && !OS_GamepadIsConnected(gamepadID, &GamepadType) &&
                 m_GamepadType[gamepadID] != (OSGamepadType)-1)
        {
            if (m_pInstance[gamepadID])
            {
                delete m_pInstance[gamepadID];
                m_pInstance[gamepadID] = NULL;
            }
            m_GamepadType[gamepadID] = (OSGamepadType)-1;
        }

        if (m_pInstance[gamepadID])
            m_pInstance[gamepadID]->InternalCacheAnalogValues(gamepadID);
    }
}

HIDInputType CHID::GetInputType()
{
    if (m_pInstance[currentInstanceIndex])
        return m_pInstance[currentInstanceIndex]->InternalGetInputType();
    return HID_INPUT_TYPE_TOUCH;
}
