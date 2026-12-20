#pragma once

#include <string.h>

#include "../../OSWrapper/OS_BASE/LIB/LIBArray.h"
#include "../../OSWrapper/OS_BASE/OS/OSGamepad.h"

class CHID;
class CSprite2d;
class CVector2D;
struct MappingPair;

enum HIDMapping
{
    HID_MAPPING_UNKNOWN,
    HID_MAPPING_ATTACK,
    HID_MAPPING_SPRINT,
    HID_MAPPING_JUMP,
    HID_MAPPING_CROUCH,
    HID_MAPPING_ENTER_CAR,
    HID_MAPPING_BRAKE,
    HID_MAPPING_HANDBRAKE,
    HID_MAPPING_ACCELERATE,
    HID_MAPPING_CAMERA_CLOSER,
    HID_MAPPING_CAMERA_FARTHER,
    HID_MAPPING_HORN,
    HID_MAPPING_RADIO_PREV_STATION,
    HID_MAPPING_RADIO_NEXT_STATION,
    HID_MAPPING_VITAL_STATS,
    HID_MAPPING_NEXT_WEAPON,
    HID_MAPPING_PREV_WEAPON,
    HID_MAPPING_RADAR,
    HID_MAPPING_PED_LOOK_BACK,
    HID_MAPPING_VEHICLE_LOOK_LEFT,
    HID_MAPPING_VEHICLE_LOOK_RIGHT,
    HID_MAPPING_VEHICLE_LOOK_BACK,
    HID_MAPPING_MISSION_START_AND_CANCEL,
    HID_MAPPING_MISSION_START_AND_CANCEL_VIGILANTE,
    HID_MAPPING_VEHICLE_STEER_X,
    HID_MAPPING_VEHICLE_STEER_Y,
    HID_MAPPING_VEHICLE_STEER_LEFT,
    HID_MAPPING_VEHICLE_STEER_RIGHT,
    HID_MAPPING_LOOK_X,
    HID_MAPPING_LOOK_Y,
    HID_MAPPING_PED_MOVE_X,
    HID_MAPPING_PED_MOVE_Y,
    HID_MAPPING_AUTO_HYDRAULICS,
    HID_MAPPING_SWAP_WEAPONS_AND_PURCHASE,
    HID_MAPPING_WEAPON_ZOOM_IN,
    HID_MAPPING_WEAPON_ZOOM_OUT,
    HID_MAPPING_ENTER_AND_EXIT_TARGETING,
    HID_MAPPING_VEHICLE_BOMB,
    HID_MAPPING_TURRET_LEFT,
    HID_MAPPING_TURRET_RIGHT,
    HID_MAPPING_MAGNET,
    HID_MAPPING_SKIP_CUTSCENE,
    HID_MAPPING_GANG_RECRUIT,
    HID_MAPPING_GANG_IGNORE,
    HID_MAPPING_GANG_FOLLOW,
    HID_MAPPING_GANG_HOLD_POSITION,
    HID_MAPPING_RHYTHM_UP,
    HID_MAPPING_RHYTHM_DOWN,
    HID_MAPPING_RHYTHM_LEFT,
    HID_MAPPING_RHYTHM_RIGHT,
    HID_MAPPING_DROP_CRANE,
    HID_MAPPING_DROP_ITEM,
    HID_MAPPING_PHONE,
    HID_MAPPING_NITRO,
    HID_MAPPING_CRANE_UP,
    HID_MAPPING_CRANE_DOWN,
    HID_MAPPING_ACCEPT,
    HID_MAPPING_CANCEL,
    HID_MAPPING_GRAB,
    HID_MAPPING_STINGER,
    HID_MAPPING_MENU_DOWN,
    HID_MAPPING_MENU_UP,
    HID_MAPPING_MENU_LEFT,
    HID_MAPPING_MENU_RIGHT,
    HID_MAPPING_MENU_ACCEPT,
    HID_MAPPING_MENU_BACK,
    HID_MAPPING_MENU_MAP,
    HID_MAPPING_ARCADE_BUTTON,
    HID_MAPPING_ARCADE_POWER_OFF,
    HID_MAPPING_ARCADE_RESET,
    HID_MAPPING_ARCADE_JOYSTICK,
    HID_MAPPING_GYM_ACTION,
    HID_MAPPING_GYM_EASIER_LEVEL,
    HID_MAPPING_GYM_HARDER_LEVEL,
    HID_MAPPING_BLACK_JACK_SPLIT,
    HID_MAPPING_BLACK_JACK_DOUBLE,
    HID_MAPPING_BLACK_JACK_HIT,
    HID_MAPPING_BLACK_JACK_STAND,
    HID_MAPPING_PLACE_BET,
    HID_MAPPING_REMOVE_BET,
    HID_MAPPING_NEXT_TARGET,
    HID_MAPPING_PREV_TARGET,
    HID_MAPPING_WAYPOINT_BLIP,
    HID_MAPPING_HELICOPTER_MAGNET_UP,
    HID_MAPPING_HELICOPTER_MAGNET_DOWN,
    HID_MAPPING_LOCK_HYDRAULICS,
    HID_MAPPING_FLIGHT_ASCEND,
    HID_MAPPING_FLIGHT_DESCEND,
    HID_MAPPING_FLIGHT_PRIMARY_ATTACK,
    HID_MAPPING_FLIGHT_SECONDARY_ATTACK,
    HID_MAPPING_FLIGHT_ALT_LEFT,
    HID_MAPPING_FLIGHT_ALT_RIGHT,
    HID_MAPPING_FLIGHT_ALT_UP,
    HID_MAPPING_FLIGHT_ALT_DOWN,
    HID_MAPPING_BASKETBALL_SHOOT,
    HID_MAPPING_BUNNY_HOP,
    HID_MAPPING_MAP_ZOOM_IN,
    HID_MAPPING_MAP_ZOOM_OUT,
    HID_MAPPING_ALT_ATTACK,
    HID_MAPPING_BLOCK,
    HID_MAPPING_TAKE_COVER_LEFT,
    HID_MAPPING_TAKE_COVER_RIGHT,
    HID_MAPPING_TOGGLE_LANDING_GEAR,
    HID_MAPPING_KISS,
    HID_MAPPING_DANCING_UP,
    HID_MAPPING_DANCING_DOWN,
    HID_MAPPING_DANCING_LEFT,
    HID_MAPPING_DANCING_RIGHT,
    HID_MAPPING_REPLAY,
    NUM_HID_MAPPINGS,
};

enum HIDInputType
{
    HID_INPUT_TYPE_TOUCH,
    HID_INPUT_TYPE_JOYPAD,
    HID_INPUT_TYPE_KEYBOARD,
    NUM_HID_INPUT_TYPES,
};

struct MappingPair
{
    HIDMapping m_Mapping;
    char m_szMapping[128];
    MappingPair();
    MappingPair(HIDMapping Mapping, const char *pszMapping)
    {
        m_Mapping = Mapping;
        strcpy(m_szMapping, pszMapping);
    }
};

class CHID
{
protected:
    static CHID *m_pInstance[4];
    static OSArray<MappingPair> m_MappingPairs;
    static int m_nDeadFrames;
    static int currentInstanceIndex;
private:
    static OSGamepadType m_GamepadType[4];
public:
    static bool bAllowKeyboardInstance;
private:
    virtual bool InternalImplements(HIDMapping) = 0;  // vtable 0
    virtual bool InternalReplaces(HIDMapping) = 0;  // vtable 1
    virtual bool InternalIsDoubleTapped(HIDMapping) = 0;  // vtable 2
    virtual bool InternalIsJustPressed(HIDMapping) = 0;  // vtable 3
    virtual bool InternalIsPressed(HIDMapping, float *) = 0;  // vtable 4
    virtual bool InternalIsReleased(HIDMapping) = 0;  // vtable 5
    virtual HIDInputType InternalGetInputType() = 0;  // vtable 6
    virtual void InternalCacheAnalogValues(unsigned int gamepadIndex) {}  // vtable 7
    virtual void InternalDrawHelpIcon(const char *pszCharacters, HIDMapping Mapping, float fX, float fY, float fHeight,
                                      int nAlpha, bool bNegated)
    {
    }  // vtable 8
    virtual CSprite2d *InternalGetHelpSprite(const char *pszCharacters, HIDMapping Mapping, CVector2D *pvecUVLeftTop,
                                             CVector2D *pvecUVRightBottom)
    {
        return NULL;
    }  // vtable 9
    virtual bool InternalIsReleasedPositive(HIDMapping Mapping) { return false; }  // vtable 10
    virtual bool InternalIsReleasedNegative(HIDMapping Mapping) { return false; }  // vtable 11
    virtual bool InternalIsPressedPositive(HIDMapping Mapping) { return false; }  // vtable 12
    virtual bool InternalIsPressedNegative(HIDMapping Mapping) { return false; }  // vtable 13
    virtual bool InternalMappingIsAnalog(HIDMapping Mapping) { return false; }  // vtable 14
    virtual float InternalGetMappingWeight(HIDMapping Mapping) { return 1.0f; }  // vtable 15
    virtual void InternalFlushQueuedText() {}  // vtable 16
    virtual void InternalRemoveQueuedText() {}  // vtable 17
    virtual void InternalUpdate() {}  // vtable 18
protected:
    CHID();
    virtual ~CHID() {}  // vtable 0
public:
    static void CheckForInputChange();
    static CHID *GetInstance() { return m_pInstance[currentInstanceIndex]; }
    static const char *GetMappingName(HIDMapping Mapping) { return m_MappingPairs[Mapping].m_szMapping; }
    static HIDMapping GetMappingByName(const char *pszMapping);
    static bool Implements(HIDMapping Mapping);
    static bool Replaces(HIDMapping Mapping);
    static bool IsDoubleTapped(HIDMapping Mapping);
    static bool IsJustPressed(HIDMapping Mapping);
    static bool IsPressed(HIDMapping Mapping, float *pfValueOut);
    static bool IsReleased(HIDMapping Mapping);
    static bool IsReleasedPositive(HIDMapping Mapping);
    static bool IsReleasedNegative(HIDMapping Mapping);
    static bool IsPressedPositive(HIDMapping Mapping);
    static bool IsPressedNegative(HIDMapping Mapping);
    static bool MappingIsAnalog(HIDMapping Mapping);
    static float GetMappingWeight(HIDMapping Mapping);
    static HIDInputType GetInputType();
    static void DrawHelpIcon(const char *pszCharacters, HIDMapping Mapping, float fX, float fY, float fHeight,
                             int nAlpha, bool bNegated);
    static CSprite2d *GetHelpSprite(const char *pszCharacters, HIDMapping Mapping, CVector2D *pvecUVLeftTop,
                                    CVector2D *pvecUVRightBottom);
    static void FlushQueuedText();
    static void RemoveQueuedText();
    static bool Use360ClassicSchemeSniperHack();
    static bool Use360ClassicVitalStatsHack();
    static void SetDeadFrames(unsigned int nDeadFrames)
    {
        if (m_pInstance[0])
            m_nDeadFrames = nDeadFrames;
    }
    static void Update();
    static void SetInstanceIndex(int index) { currentInstanceIndex = index; }
    static int GetInstanceIndex() { return currentInstanceIndex; }
};
