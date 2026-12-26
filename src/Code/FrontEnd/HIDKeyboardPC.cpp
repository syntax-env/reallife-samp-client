#include "HIDKeyboardPC.h"
#include "../Maths/Rect.h"

CHIDKeyboardPC::CHIDKeyboardPC(const char *pszTextureName)
    : CHIDKeyboard(pszTextureName)
{
    DoDefaultMappings();
    LoadMappingsFromDisk(true);
#ifdef GTASA_WINDOWS
    if (m_Mappings.n() == 0)
        DoDefaultMappings();
#endif
}

void CHIDKeyboardPC::DoDefaultMappings()
{
    m_Mappings.Clear();

#ifdef GTASA_WINDOWS
    // Standard PC GTA:SA / SA-MP 0.3.7 default keybindings
    // Movement (on-foot & vehicle)
    AddMapping(KK_W, HID_MAPPING_PED_MOVE_Y, true, (MouseButtons)-1);
    AddMapping(KK_S, HID_MAPPING_PED_MOVE_Y, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_PED_MOVE_X, true, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_PED_MOVE_X, false, (MouseButtons)-1);
    AddMapping(KK_ARROWUP, HID_MAPPING_PED_MOVE_Y, true, (MouseButtons)-1);
    AddMapping(KK_ARROWDOWN, HID_MAPPING_PED_MOVE_Y, false, (MouseButtons)-1);
    AddMapping(KK_ARROWLEFT, HID_MAPPING_PED_MOVE_X, true, (MouseButtons)-1);
    AddMapping(KK_ARROWRIGHT, HID_MAPPING_PED_MOVE_X, false, (MouseButtons)-1);

    AddMapping(KK_W, HID_MAPPING_ACCELERATE, false, (MouseButtons)-1);
    AddMapping(KK_S, HID_MAPPING_BRAKE, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_VEHICLE_STEER_X, true, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_VEHICLE_STEER_X, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_VEHICLE_STEER_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_VEHICLE_STEER_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWLEFT, HID_MAPPING_VEHICLE_STEER_X, true, (MouseButtons)-1);
    AddMapping(KK_ARROWRIGHT, HID_MAPPING_VEHICLE_STEER_X, false, (MouseButtons)-1);
    AddMapping(KK_ARROWLEFT, HID_MAPPING_VEHICLE_STEER_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWRIGHT, HID_MAPPING_VEHICLE_STEER_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWUP, HID_MAPPING_VEHICLE_STEER_Y, true, (MouseButtons)-1);
    AddMapping(KK_ARROWDOWN, HID_MAPPING_VEHICLE_STEER_Y, false, (MouseButtons)-1);
    AddMapping(KK_NP8, HID_MAPPING_VEHICLE_STEER_Y, true, (MouseButtons)-1);
    AddMapping(KK_NP2, HID_MAPPING_VEHICLE_STEER_Y, false, (MouseButtons)-1);
    AddMapping(KK_NP4, HID_MAPPING_TURRET_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_NP6, HID_MAPPING_TURRET_RIGHT, false, (MouseButtons)-1);

    // Core on-foot & combat (Space=Sprint, Shift=Jump, LMB/LCtrl=Fire, RMB=Aim, Q/E/Wheel=Weapons, C=Crouch)
    AddMapping(KK_SPACE, HID_MAPPING_SPRINT, false, (MouseButtons)-1);
    AddMapping(KK_LEFTSHIFT, HID_MAPPING_JUMP, false, (MouseButtons)-1);
    AddMapping(KK_RIGHTSHIFT, HID_MAPPING_JUMP, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_CROUCH, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_ATTACK, false, LEFT_MOUSE_BUTTON);
    AddMapping(KK_LEFTCONTROL, HID_MAPPING_ATTACK, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_ENTER_AND_EXIT_TARGETING, false, RIGHT_MOUSE_BUTTON);
    AddMapping(KK_DELETE, HID_MAPPING_ENTER_AND_EXIT_TARGETING, false, (MouseButtons)-1);
    AddMapping(KK_Q, HID_MAPPING_PREV_WEAPON, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_NEXT_WEAPON, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_NEXT_WEAPON, false, MOUSE_WHEEL_FORWARD);
    AddMapping(KK_MAX, HID_MAPPING_PREV_WEAPON, false, MOUSE_WHEEL_BACKWARD);
    AddMapping(KK_MAX, HID_MAPPING_WEAPON_ZOOM_IN, false, MOUSE_WHEEL_FORWARD);
    AddMapping(KK_MAX, HID_MAPPING_WEAPON_ZOOM_OUT, false, MOUSE_WHEEL_BACKWARD);

    // Enter / Exit Vehicle (F and Enter — G passenger is handled by SA-MP client)
    AddMapping(KK_F, HID_MAPPING_ENTER_CAR, false, (MouseButtons)-1);
    AddMapping(KK_ENTER, HID_MAPPING_ENTER_CAR, false, (MouseButtons)-1);

    // Vehicle controls (Space=Handbrake, H/CapsLock=Horn, V=Camera, Q/E=Look L/R, MMB=Look Back, 2/+=Sub-mission, LMB/LCtrl=Nitro)
    AddMapping(KK_SPACE, HID_MAPPING_HANDBRAKE, false, (MouseButtons)-1);
    AddMapping(KK_H, HID_MAPPING_HORN, false, (MouseButtons)-1);
    AddMapping(KK_CAPSLOCK, HID_MAPPING_HORN, false, (MouseButtons)-1);
    AddMapping(KK_V, HID_MAPPING_CAMERA_CLOSER, false, (MouseButtons)-1);
    AddMapping(KK_Q, HID_MAPPING_VEHICLE_LOOK_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_VEHICLE_LOOK_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_PED_LOOK_BACK, false, MIDDLE_MOUSE_BUTTON);
    AddMapping(KK_MAX, HID_MAPPING_VEHICLE_LOOK_BACK, false, MIDDLE_MOUSE_BUTTON);
    AddMapping(KK_MAX, HID_MAPPING_NITRO, false, LEFT_MOUSE_BUTTON);
    AddMapping(KK_LEFTCONTROL, HID_MAPPING_NITRO, false, (MouseButtons)-1);
    AddMapping(KK_LEFTALT, HID_MAPPING_NITRO, false, (MouseButtons)-1);
    AddMapping(KK_2, HID_MAPPING_MISSION_START_AND_CANCEL, false, (MouseButtons)-1);
    AddMapping(KK_2, HID_MAPPING_MISSION_START_AND_CANCEL_VIGILANTE, false, (MouseButtons)-1);
    AddMapping(KK_PLUS, HID_MAPPING_MISSION_START_AND_CANCEL, false, (MouseButtons)-1);
    AddMapping(KK_2, HID_MAPPING_TOGGLE_LANDING_GEAR, false, (MouseButtons)-1);
    AddMapping(KK_PLUS, HID_MAPPING_TOGGLE_LANDING_GEAR, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_RADIO_NEXT_STATION, false, (MouseButtons)-1);
    AddMapping(KK_4, HID_MAPPING_RADIO_NEXT_STATION, false, (MouseButtons)-1);
    AddMapping(KK_3, HID_MAPPING_RADIO_PREV_STATION, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_AUTO_HYDRAULICS, false, (MouseButtons)-1);
    AddMapping(KK_H, HID_MAPPING_LOCK_HYDRAULICS, false, (MouseButtons)-1);
    AddMapping(KK_LEFTCONTROL, HID_MAPPING_VEHICLE_BOMB, false, (MouseButtons)-1);

    // Misc / Actions / Menus / Flight
    AddMapping(KK_TAB, HID_MAPPING_SWAP_WEAPONS_AND_PURCHASE, false, (MouseButtons)-1);
    AddMapping(KK_TAB, HID_MAPPING_PHONE, false, (MouseButtons)-1);
    AddMapping(KK_TAB, HID_MAPPING_VITAL_STATS, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_MAGNET, false, (MouseButtons)-1);
    AddMapping(KK_SPACE, HID_MAPPING_SKIP_CUTSCENE, false, (MouseButtons)-1);
    AddMapping(KK_ENTER, HID_MAPPING_SKIP_CUTSCENE, false, (MouseButtons)-1);
    AddMapping(KK_G, HID_MAPPING_GANG_RECRUIT, false, (MouseButtons)-1);
    AddMapping(KK_H, HID_MAPPING_GANG_IGNORE, false, (MouseButtons)-1);
    AddMapping(KK_G, HID_MAPPING_GANG_FOLLOW, false, (MouseButtons)-1);
    AddMapping(KK_H, HID_MAPPING_GANG_HOLD_POSITION, false, (MouseButtons)-1);
    AddMapping(KK_ARROWUP, HID_MAPPING_RHYTHM_UP, false, (MouseButtons)-1);
    AddMapping(KK_ARROWDOWN, HID_MAPPING_RHYTHM_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_ARROWLEFT, HID_MAPPING_RHYTHM_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWRIGHT, HID_MAPPING_RHYTHM_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_DROP_CRANE, false, (MouseButtons)-1);
    AddMapping(KK_F, HID_MAPPING_DROP_ITEM, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_CRANE_UP, false, (MouseButtons)-1);
    AddMapping(KK_Z, HID_MAPPING_CRANE_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_SPACE, HID_MAPPING_ACCEPT, false, (MouseButtons)-1);
    AddMapping(KK_ENTER, HID_MAPPING_ACCEPT, false, (MouseButtons)-1);
    AddMapping(KK_ESCAPE, HID_MAPPING_CANCEL, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_GRAB, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_STINGER, false, (MouseButtons)-1);
    AddMapping(KK_S, HID_MAPPING_MENU_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_ARROWDOWN, HID_MAPPING_MENU_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_W, HID_MAPPING_MENU_UP, false, (MouseButtons)-1);
    AddMapping(KK_ARROWUP, HID_MAPPING_MENU_UP, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_MENU_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWLEFT, HID_MAPPING_MENU_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_MENU_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWRIGHT, HID_MAPPING_MENU_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_SPACE, HID_MAPPING_MENU_ACCEPT, false, (MouseButtons)-1);
    AddMapping(KK_ENTER, HID_MAPPING_MENU_ACCEPT, false, (MouseButtons)-1);
    AddMapping(KK_ESCAPE, HID_MAPPING_MENU_BACK, false, (MouseButtons)-1);
    AddMapping(KK_BACKSPACE, HID_MAPPING_MENU_BACK, false, (MouseButtons)-1);
    AddMapping(KK_SPACE, HID_MAPPING_GYM_ACTION, false, (MouseButtons)-1);
    AddMapping(KK_Z, HID_MAPPING_GYM_EASIER_LEVEL, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_GYM_HARDER_LEVEL, false, (MouseButtons)-1);
    AddMapping(KK_W, HID_MAPPING_BLACK_JACK_SPLIT, false, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_BLACK_JACK_DOUBLE, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_BLACK_JACK_HIT, false, (MouseButtons)-1);
    AddMapping(KK_S, HID_MAPPING_BLACK_JACK_STAND, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_PLACE_BET, false, (MouseButtons)-1);
    AddMapping(KK_Z, HID_MAPPING_REMOVE_BET, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_HELICOPTER_MAGNET_UP, false, (MouseButtons)-1);
    AddMapping(KK_Z, HID_MAPPING_HELICOPTER_MAGNET_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_W, HID_MAPPING_FLIGHT_ASCEND, false, (MouseButtons)-1);
    AddMapping(KK_S, HID_MAPPING_FLIGHT_DESCEND, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_FLIGHT_PRIMARY_ATTACK, false, LEFT_MOUSE_BUTTON);
    AddMapping(KK_LEFTCONTROL, HID_MAPPING_FLIGHT_PRIMARY_ATTACK, false, (MouseButtons)-1);
    AddMapping(KK_SPACE, HID_MAPPING_FLIGHT_SECONDARY_ATTACK, false, (MouseButtons)-1);
    AddMapping(KK_Q, HID_MAPPING_FLIGHT_ALT_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_FLIGHT_ALT_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWUP, HID_MAPPING_FLIGHT_ALT_UP, false, (MouseButtons)-1);
    AddMapping(KK_ARROWDOWN, HID_MAPPING_FLIGHT_ALT_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_TAKE_COVER_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_TAKE_COVER_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_KISS, false, (MouseButtons)-1);
    return;
#endif

    AddMapping(KK_LEFTSHIFT, HID_MAPPING_SPRINT, false, (MouseButtons)-1);
    AddMapping(KK_W, HID_MAPPING_ACCELERATE, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_ATTACK, false, LEFT_MOUSE_BUTTON);
    AddMapping(KK_SPACE, HID_MAPPING_JUMP, false, (MouseButtons)-1);
    AddMapping(KK_S, HID_MAPPING_BRAKE, false, (MouseButtons)-1);
    AddMapping(KK_TAB, HID_MAPPING_ENTER_CAR, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_CAMERA_CLOSER, false, MOUSE_WHEEL_FORWARD);
    AddMapping(KK_MAX, HID_MAPPING_CAMERA_FARTHER, false, MOUSE_WHEEL_BACKWARD);
    AddMapping(KK_3, HID_MAPPING_RADIO_PREV_STATION, false, (MouseButtons)-1);
    AddMapping(KK_4, HID_MAPPING_RADIO_NEXT_STATION, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_RADIO_NEXT_STATION, false, MIDDLE_MOUSE_BUTTON);
    AddMapping(KK_LEFTCONTROL, HID_MAPPING_VITAL_STATS, false, (MouseButtons)-1);
    AddMapping(KK_1, HID_MAPPING_PREV_WEAPON, false, (MouseButtons)-1);
    AddMapping(KK_2, HID_MAPPING_NEXT_WEAPON, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_NEXT_WEAPON, false, RIGHT_MOUSE_BUTTON);
    AddMapping(KK_MAX, HID_MAPPING_HANDBRAKE, false, RIGHT_MOUSE_BUTTON);
    AddMapping(KK_C, HID_MAPPING_CROUCH, false, (MouseButtons)-1);
    AddMapping(KK_V, HID_MAPPING_HORN, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_PED_LOOK_BACK, false, MIDDLE_MOUSE_BUTTON);
    AddMapping(KK_Q, HID_MAPPING_VEHICLE_LOOK_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_VEHICLE_LOOK_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_SPACE, HID_MAPPING_VEHICLE_LOOK_BACK, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_MISSION_START_AND_CANCEL, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_MISSION_START_AND_CANCEL_VIGILANTE, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_AUTO_HYDRAULICS, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_SWAP_WEAPONS_AND_PURCHASE, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_WEAPON_ZOOM_IN, false, MOUSE_WHEEL_FORWARD);
    AddMapping(KK_MAX, HID_MAPPING_WEAPON_ZOOM_OUT, false, MOUSE_WHEEL_BACKWARD);
    AddMapping(KK_Q, HID_MAPPING_ENTER_AND_EXIT_TARGETING, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_VEHICLE_BOMB, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_VEHICLE_STEER_X, true, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_VEHICLE_STEER_X, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_VEHICLE_STEER_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_VEHICLE_STEER_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_PED_MOVE_X, true, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_PED_MOVE_X, false, (MouseButtons)-1);
    AddMapping(KK_S, HID_MAPPING_PED_MOVE_Y, false, (MouseButtons)-1);
    AddMapping(KK_W, HID_MAPPING_PED_MOVE_Y, true, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_MAGNET, false, (MouseButtons)-1);
    AddMapping(KK_SPACE, HID_MAPPING_SKIP_CUTSCENE, false, (MouseButtons)-1);
    AddMapping(KK_ENTER, HID_MAPPING_SKIP_CUTSCENE, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_GANG_RECRUIT, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_GANG_IGNORE, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_GANG_FOLLOW, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_GANG_HOLD_POSITION, false, (MouseButtons)-1);
    AddMapping(KK_ARROWUP, HID_MAPPING_RHYTHM_UP, false, (MouseButtons)-1);
    AddMapping(KK_ARROWDOWN, HID_MAPPING_RHYTHM_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_ARROWLEFT, HID_MAPPING_RHYTHM_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWRIGHT, HID_MAPPING_RHYTHM_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_DROP_CRANE, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_DROP_ITEM, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_PHONE, false, (MouseButtons)-1);
    AddMapping(KK_X, HID_MAPPING_NITRO, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_CRANE_UP, false, (MouseButtons)-1);
    AddMapping(KK_Z, HID_MAPPING_CRANE_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_SPACE, HID_MAPPING_ACCEPT, false, (MouseButtons)-1);
    AddMapping(KK_ENTER, HID_MAPPING_ACCEPT, false, (MouseButtons)-1);
    AddMapping(KK_ESCAPE, HID_MAPPING_CANCEL, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_GRAB, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_STINGER, false, (MouseButtons)-1);
    AddMapping(KK_S, HID_MAPPING_MENU_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_ARROWDOWN, HID_MAPPING_MENU_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_W, HID_MAPPING_MENU_UP, false, (MouseButtons)-1);
    AddMapping(KK_ARROWUP, HID_MAPPING_MENU_UP, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_MENU_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWLEFT, HID_MAPPING_MENU_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_MENU_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWRIGHT, HID_MAPPING_MENU_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_SPACE, HID_MAPPING_MENU_ACCEPT, false, (MouseButtons)-1);
    AddMapping(KK_ENTER, HID_MAPPING_MENU_ACCEPT, false, (MouseButtons)-1);
    AddMapping(KK_ESCAPE, HID_MAPPING_MENU_BACK, false, (MouseButtons)-1);
    AddMapping(KK_BACKSPACE, HID_MAPPING_MENU_BACK, false, (MouseButtons)-1);
    AddMapping(KK_E, HID_MAPPING_GYM_ACTION, false, (MouseButtons)-1);
    AddMapping(KK_Z, HID_MAPPING_GYM_EASIER_LEVEL, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_GYM_HARDER_LEVEL, false, (MouseButtons)-1);
    AddMapping(KK_W, HID_MAPPING_BLACK_JACK_SPLIT, false, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_BLACK_JACK_DOUBLE, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_BLACK_JACK_HIT, false, (MouseButtons)-1);
    AddMapping(KK_S, HID_MAPPING_BLACK_JACK_STAND, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_PLACE_BET, false, (MouseButtons)-1);
    AddMapping(KK_Z, HID_MAPPING_REMOVE_BET, false, (MouseButtons)-1);
    AddMapping(KK_C, HID_MAPPING_HELICOPTER_MAGNET_UP, false, (MouseButtons)-1);
    AddMapping(KK_Z, HID_MAPPING_HELICOPTER_MAGNET_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_LEFTSHIFT, HID_MAPPING_LOCK_HYDRAULICS, false, (MouseButtons)-1);
    AddMapping(KK_RIGHTSHIFT, HID_MAPPING_LOCK_HYDRAULICS, false, (MouseButtons)-1);
    AddMapping(KK_MAX, HID_MAPPING_FLIGHT_ASCEND, false, LEFT_MOUSE_BUTTON);
    AddMapping(KK_MAX, HID_MAPPING_FLIGHT_DESCEND, false, RIGHT_MOUSE_BUTTON);
    AddMapping(KK_E, HID_MAPPING_FLIGHT_PRIMARY_ATTACK, false, (MouseButtons)-1);
    AddMapping(KK_Q, HID_MAPPING_FLIGHT_SECONDARY_ATTACK, false, (MouseButtons)-1);
    AddMapping(KK_ARROWLEFT, HID_MAPPING_FLIGHT_ALT_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWRIGHT, HID_MAPPING_FLIGHT_ALT_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_ARROWUP, HID_MAPPING_FLIGHT_ALT_UP, false, (MouseButtons)-1);
    AddMapping(KK_ARROWDOWN, HID_MAPPING_FLIGHT_ALT_DOWN, false, (MouseButtons)-1);
    AddMapping(KK_A, HID_MAPPING_TAKE_COVER_LEFT, false, (MouseButtons)-1);
    AddMapping(KK_D, HID_MAPPING_TAKE_COVER_RIGHT, false, (MouseButtons)-1);
    AddMapping(KK_R, HID_MAPPING_KISS, false, (MouseButtons)-1);
}

CRect CHIDKeyboardPC::FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated)
{
    float fUVScale = 0.33333f;
    int nCellX = 0;
    int nCellY = 0;

    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            switch (m_Mappings[i].MouseButton)
            {
            case LEFT_MOUSE_BUTTON:
                nCellX = 1;
                nCellY = 0;
                break;
            case RIGHT_MOUSE_BUTTON:
                nCellX = 2;
                nCellY = 0;
                break;
            case MIDDLE_MOUSE_BUTTON:
                nCellX = 0;
                nCellY = 1;
                break;
            case MOUSE_WHEEL_FORWARD:
                nCellX = 1;
                nCellY = 1;
                break;
            case MOUSE_WHEEL_BACKWARD:
                nCellX = 1;
                nCellY = 1;
                break;
            }
        }
    }

    return CRect(nCellX * fUVScale, nCellY * fUVScale, (nCellX + 1) * fUVScale, (nCellY + 1) * fUVScale);
}
