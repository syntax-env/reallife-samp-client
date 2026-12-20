#include "HIDJoystickXbox360.h"
#include "../Maths/Rect.h"
#include <string.h>

CHIDJoystickXbox360::CHIDJoystickXbox360(const char *pszTextureName)
    : CHIDJoystick(pszTextureName)
{
    AddMapping(OSX360_A, HID_MAPPING_SPRINT);
    AddMapping(OSX360_A, HID_MAPPING_ACCELERATE);
    AddMapping(OSX360_B, HID_MAPPING_ATTACK);
    AddMapping(OSX360_X, HID_MAPPING_JUMP);
    AddMapping(OSX360_X, HID_MAPPING_BRAKE);
    AddMapping(OSX360_Y, HID_MAPPING_ENTER_CAR);
    AddMapping(OSX360_BACK, HID_MAPPING_CAMERA_CLOSER);
    AddMapping(OSX360_BACK, HID_MAPPING_CAMERA_FARTHER);
    AddMapping(OSX360_DPADUP, HID_MAPPING_RADIO_PREV_STATION);
    AddMapping(OSX360_DPADDOWN, HID_MAPPING_RADIO_NEXT_STATION);
    AddMapping(OSX360_DPADLEFT, HID_MAPPING_VITAL_STATS);
    AddMapping(OSX360_AXIS_L2, HID_MAPPING_PREV_WEAPON);
    AddMapping(OSX360_R1, HID_MAPPING_HANDBRAKE);
    AddMapping(OSX360_AXIS_R2, HID_MAPPING_NEXT_WEAPON);
    AddMapping(OSX360_L3, HID_MAPPING_CROUCH);
    AddMapping(OSX360_L3, HID_MAPPING_HORN);
    AddMapping(OSX360_R3, HID_MAPPING_PED_LOOK_BACK);
    AddMapping(OSX360_START, HID_MAPPING_RADAR);
    AddMapping(OSX360_AXIS_L2, HID_MAPPING_VEHICLE_LOOK_LEFT);
    AddMapping(OSX360_AXIS_R2, HID_MAPPING_VEHICLE_LOOK_RIGHT);
    AddMapping(OSX360_Y, HID_MAPPING_MISSION_START_AND_CANCEL);
    AddMapping(OSX360_R3, HID_MAPPING_MISSION_START_AND_CANCEL_VIGILANTE);
    AddMapping(OSX360_B, HID_MAPPING_AUTO_HYDRAULICS);
    AddMapping(OSX360_L1, HID_MAPPING_SWAP_WEAPONS_AND_PURCHASE);
    AddMapping(OSX360_AXIS_L2, HID_MAPPING_WEAPON_ZOOM_IN);
    AddMapping(OSX360_AXIS_R2, HID_MAPPING_WEAPON_ZOOM_OUT);
    AddMapping(OSX360_R1, HID_MAPPING_ENTER_AND_EXIT_TARGETING);
    AddMapping(OSX360_DPADLEFT, HID_MAPPING_VEHICLE_BOMB);
    AddMapping(OSX360_AXIS_L2, HID_MAPPING_TURRET_LEFT);
    AddMapping(OSX360_AXIS_R2, HID_MAPPING_TURRET_RIGHT);
    AddMapping(OSX360_AXIS_X1, HID_MAPPING_VEHICLE_STEER_X);
    AddMapping(OSX360_AXIS_Y1, HID_MAPPING_VEHICLE_STEER_Y);
    AddMapping(OSX360_AXIS_X2, HID_MAPPING_LOOK_X);
    AddMapping(OSX360_AXIS_Y2, HID_MAPPING_LOOK_Y);
    AddMapping(OSX360_AXIS_X1, HID_MAPPING_PED_MOVE_X);
    AddMapping(OSX360_AXIS_Y1, HID_MAPPING_PED_MOVE_Y);
    AddMapping(OSX360_B, HID_MAPPING_MAGNET);
    AddMapping(OSX360_START, HID_MAPPING_SKIP_CUTSCENE);
    AddMapping(OSX360_A, HID_MAPPING_SKIP_CUTSCENE);
    AddMapping(OSX360_DPADLEFT, HID_MAPPING_GANG_RECRUIT);
    AddMapping(OSX360_DPADRIGHT, HID_MAPPING_GANG_IGNORE);
    AddMapping(OSX360_DPADUP, HID_MAPPING_GANG_FOLLOW);
    AddMapping(OSX360_DPADDOWN, HID_MAPPING_GANG_HOLD_POSITION);
    AddMapping(OSX360_AXIS_Y1, HID_MAPPING_RHYTHM_UP);
    AddMapping(OSX360_AXIS_Y1, HID_MAPPING_RHYTHM_DOWN);
    AddMapping(OSX360_AXIS_X1, HID_MAPPING_RHYTHM_LEFT);
    AddMapping(OSX360_AXIS_X1, HID_MAPPING_RHYTHM_RIGHT);
    AddMapping(OSX360_B, HID_MAPPING_DROP_CRANE);
    AddMapping(OSX360_Y, HID_MAPPING_DROP_ITEM);
    AddMapping(OSX360_L1, HID_MAPPING_PHONE);
    AddMapping(OSX360_B, HID_MAPPING_NITRO);
    AddMapping(OSX360_X, HID_MAPPING_CRANE_UP);
    AddMapping(OSX360_A, HID_MAPPING_CRANE_DOWN);
    AddMapping(OSX360_A, HID_MAPPING_ACCEPT);
    AddMapping(OSX360_Y, HID_MAPPING_CANCEL);
    AddMapping(OSX360_L1, HID_MAPPING_GRAB);
    AddMapping(OSX360_B, HID_MAPPING_STINGER);
    AddMapping(OSX360_DPADDOWN, HID_MAPPING_MENU_DOWN);
    AddMapping(OSX360_DPADUP, HID_MAPPING_MENU_UP);
    AddMapping(OSX360_DPADLEFT, HID_MAPPING_MENU_LEFT);
    AddMapping(OSX360_DPADRIGHT, HID_MAPPING_MENU_RIGHT);
    AddMapping(OSX360_START, HID_MAPPING_MENU_ACCEPT);
    AddMapping(OSX360_A, HID_MAPPING_MENU_ACCEPT);
    AddMapping(OSX360_B, HID_MAPPING_MENU_BACK);
    AddMapping(OSX360_BACK, HID_MAPPING_MENU_MAP);
    AddMapping(OSX360_A, HID_MAPPING_ARCADE_BUTTON);
    AddMapping(OSX360_BACK, HID_MAPPING_ARCADE_RESET);
    AddMapping(OSX360_Y, HID_MAPPING_ARCADE_POWER_OFF);
    AddMapping(OSX360_AXIS_X1, HID_MAPPING_ARCADE_JOYSTICK);
    AddMapping(OSX360_A, HID_MAPPING_GYM_ACTION);
    AddMapping(OSX360_DPADLEFT, HID_MAPPING_GYM_EASIER_LEVEL);
    AddMapping(OSX360_DPADRIGHT, HID_MAPPING_GYM_HARDER_LEVEL);
    AddMapping(OSX360_R1, HID_MAPPING_BLACK_JACK_SPLIT);
    AddMapping(OSX360_X, HID_MAPPING_BLACK_JACK_DOUBLE);
    AddMapping(OSX360_A, HID_MAPPING_BLACK_JACK_HIT);
    AddMapping(OSX360_B, HID_MAPPING_BLACK_JACK_STAND);
    AddMapping(OSX360_B, HID_MAPPING_PLACE_BET);
    AddMapping(OSX360_X, HID_MAPPING_REMOVE_BET);
    AddMapping(OSX360_AXIS_L2, HID_MAPPING_PREV_TARGET);
    AddMapping(OSX360_AXIS_R2, HID_MAPPING_NEXT_TARGET);
    AddMapping(OSX360_A, HID_MAPPING_WAYPOINT_BLIP);
    AddMapping(OSX360_DPADLEFT, HID_MAPPING_HELICOPTER_MAGNET_UP);
    AddMapping(OSX360_DPADRIGHT, HID_MAPPING_HELICOPTER_MAGNET_DOWN);
    AddMapping(OSX360_R3, HID_MAPPING_LOCK_HYDRAULICS);
    AddMapping(OSX360_R1, HID_MAPPING_FLIGHT_PRIMARY_ATTACK);
    AddMapping(OSX360_B, HID_MAPPING_FLIGHT_SECONDARY_ATTACK);
    AddMapping(OSX360_B, HID_MAPPING_BASKETBALL_SHOOT);
    AddMapping(OSX360_L1, HID_MAPPING_BUNNY_HOP);
    AddMapping(OSX360_L1, HID_MAPPING_MAP_ZOOM_IN);
    AddMapping(OSX360_R1, HID_MAPPING_MAP_ZOOM_OUT);
    AddMapping(OSX360_A, HID_MAPPING_ALT_ATTACK);
    AddMapping(OSX360_X, HID_MAPPING_BLOCK);
    AddMapping(OSX360_AXIS_L2, HID_MAPPING_TAKE_COVER_LEFT);
    AddMapping(OSX360_AXIS_R2, HID_MAPPING_TAKE_COVER_RIGHT);
    AddMapping(OSX360_L3, HID_MAPPING_TOGGLE_LANDING_GEAR);
    AddMapping(OSX360_L1, HID_MAPPING_KISS);
    AddMapping(OSX360_Y, HID_MAPPING_DANCING_UP);
    AddMapping(OSX360_A, HID_MAPPING_DANCING_DOWN);
    AddMapping(OSX360_X, HID_MAPPING_DANCING_LEFT);
    AddMapping(OSX360_B, HID_MAPPING_DANCING_RIGHT);
}

CRect CHIDJoystickXbox360::FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated)
{
    float fUVScale = 0.125f;
    int nCellX = 0;
    int nCellY = 0;

    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            switch (m_Mappings[i].nButtonID)
            {
            case OSX360_A:
            case OSX360_B:
            case OSX360_X:
            case OSX360_Y:
                nCellX = m_Mappings[i].nButtonID;
                nCellY = 1;
                break;
            case OSX360_START:
                nCellX = 1;
                nCellY = 0;
                break;
            case OSX360_BACK:
                nCellX = 0;
                nCellY = 0;
                break;
            case OSX360_L1:
                nCellX = 2;
                nCellY = 2;
                break;
            case OSX360_R1:
                nCellX = 3;
                nCellY = 2;
                break;
            case OSX360_DPADUP:
                nCellX = 4;
                nCellY = 3;
                break;
            case OSX360_DPADDOWN:
                nCellX = 1;
                nCellY = 3;
                break;
            case OSX360_DPADLEFT:
                nCellX = 2;
                nCellY = 3;
                break;
            case OSX360_DPADRIGHT:
                nCellX = 3;
                nCellY = 3;
                break;
            case OSX360_L3:
                nCellX = 0;
                nCellY = 5;
                break;
            case OSX360_R3:
                nCellX = 0;
                nCellY = 6;
                break;
            case OSX360_AXIS_X1:
            case OSX360_AXIS_Y1:
                nCellX = 0;
                nCellY = 3;
                break;
            case OSX360_AXIS_X2:
            case OSX360_AXIS_Y2:
                nCellX = 0;
                nCellY = 4;
                break;
            case OSX360_AXIS_L2:
                nCellX = 0;
                nCellY = 2;
                break;
            case OSX360_AXIS_R2:
                nCellX = 1;
                nCellY = 2;
                break;
            }
        }
    }

    if (pszCharacters)
    {
        if (strstr(pszCharacters, "widget_ped_move_left"))
        {
            nCellX = 2;
            nCellY = 5;
        }
        else if (strstr(pszCharacters, "widget_ped_move_right"))
        {
            nCellX = 3;
            nCellY = 5;
        }
        else if (strstr(pszCharacters, "widget_vehicle_steer_left"))
        {
            nCellX = 2;
            nCellY = 5;
        }
        else if (strstr(pszCharacters, "widget_vehicle_steer_right"))
        {
            nCellX = 3;
            nCellY = 5;
        }
        else if (strstr(pszCharacters, "widget_ped_move_up"))
        {
            nCellX = 4;
            nCellY = 5;
        }
        else if (strstr(pszCharacters, "widget_ped_move_down"))
        {
            nCellX = 1;
            nCellY = 5;
        }
    }

    return CRect(nCellX * fUVScale, nCellY * fUVScale, (nCellX + 1) * fUVScale, (nCellY + 1) * fUVScale);
}
