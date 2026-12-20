// Partial: declarations are added as decompiled units need them.
#pragma once

#include "dma.h"
#include "../skeleton/skeleton.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"

class CControllerState;
class CMouseControllerState;

// the controls settings' version: older settings files are ignored (controllerconfig.h:8; also MobileMenuImpl.cpp's
// settings file)
const int SETTINGS_VERSION_NUM = 8;

enum eWhatThePedIsDoing
{
    NO_STATE_YET,
    PED_IS_DRIVING = 0,
    PED_IN_FIRSTPERSON,
    PED_IN_THIRDPERSON,
};

// the classic controls' actions, as the controller setup screen lists them
enum
{
    CONT_FIRE,
    CONT_FIRE_ALT,
    CONT_NEXT_WEP,
    CONT_PREV_WEP,
    CONT_FORWARD,
    CONT_BACKWARD,
    CONT_LEFT,
    CONT_RIGHT,
    CONT_UP,
    CONT_DOWN,
    CONT_CONVERSATION_YES,
    CONT_CONVERSATION_NO,
    CONT_GROUP_CONTROL_FWD,
    CONT_GROUP_CONTROL_BWD,
    CONT_ZOOM_IN,
    CONT_ZOOM_OUT,
    CONT_VEHICLE_ENTER_EXIT,
    CONT_CHANGE_RADIO_STATION_UP,
    CONT_CHANGE_RADIO_STATION_DN,
    CONT_RADIO_TRACK_SKIP,
    CONT_HORN,
    CONT_SUBMISSIONS,
    CONT_CAMERA,
    CONT_JUMPING,
    CONT_SPRINT,
    CONT_HANDBRAKE,
    CONT_TARGET,
    CONT_DUCK,
    CONT_ANSWER_PHONE,
    CONT_WALK,
    CONT_TURRETLEFT,
    CONT_TURRETRIGHT,
    CONT_TURRETUP,
    CONT_TURRETDOWN,
    CONT_LOOKBEHIND,
    CONT_MOUSELOOK,
    CONT_LOOKLEFT,
    CONT_LOOKRIGHT,
    CONT_1RST_PERSON_LOOK_UP,
    CONT_1RST_PERSON_LOOK_DN,
    CONT_NEXT_TARGET,
    CONT_PREV_TARGET,
    CONT_CAM_CENTRE,
    NUM_OF_CLASSIC_ACTIONS,
};

enum e_ControllerAction
{
    PED_FIREWEAPON,
    PED_FIREWEAPON_ALT,
    PED_CYCLE_WEAPON_RIGHT,
    PED_CYCLE_WEAPON_LEFT,
    GO_FORWARD,
    GO_BACK,
    GO_LEFT,
    GO_RIGHT,
    PED_SNIPER_ZOOM_IN,
    PED_SNIPER_ZOOM_OUT,
    VEHICLE_ENTER_EXIT,
    CAMERA_CHANGE_VIEW_ALL_SITUATIONS,
    PED_JUMPING,
    PED_SPRINT,
    PED_LOOKBEHIND,
    PED_DUCK,
    PED_ANSWER_PHONE,
    PED_WALK,
    VEHICLE_FIREWEAPON,
    VEHICLE_FIREWEAPON_ALT,
    VEHICLE_STEER_LEFT,
    VEHICLE_STEER_RIGHT,
    VEHICLE_STEER_UP,
    VEHICLE_STEER_DOWN,
    VEHICLE_ACCELERATE,
    VEHICLE_BRAKE,
    VEHICLE_RADIO_STATION_UP,
    VEHICLE_RADIO_STATION_DOWN,
    VEHICLE_RADIO_TRACK_SKIP,
    VEHICLE_HORN,
    TOGGLE_SUBMISSIONS,
    VEHICLE_HANDBRAKE,
    PED_1RST_PERSON_LOOK_LEFT,
    PED_1RST_PERSON_LOOK_RIGHT,
    VEHICLE_LOOKLEFT,
    VEHICLE_LOOKRIGHT,
    VEHICLE_LOOKBEHIND,
    VEHICLE_MOUSELOOK,
    VEHICLE_TURRETLEFT,
    VEHICLE_TURRETRIGHT,
    VEHICLE_TURRETUP,
    VEHICLE_TURRETDOWN,
    PED_CYCLE_TARGET_LEFT,
    PED_CYCLE_TARGET_RIGHT,
    PED_CENTER_CAMERA_BEHIND_PLAYER,
    PED_LOCK_TARGET,
    NETWORK_TALK,
    CONVERSATION_YES,
    CONVERSATION_NO,
    GROUP_CONTROL_FWD,
    GROUP_CONTROL_BWD,
    PED_1RST_PERSON_LOOK_UP,
    PED_1RST_PERSON_LOOK_DOWN,
    NUM_OF_1STPERSON_ACTIONS,
    TOGGLE_DPAD,
    SWITCH_DEBUG_CAM_ON,
    TAKE_SCREEN_SHOT,
    SHOW_MOUSE_POINTER_TOGGLE,
    SWITCH_CAM_DEBUG_MENU,
    widget_camera,
    widget_ped_move,
    widget_ped_move_left,
    widget_ped_move_right,
    widget_ped_move_up,
    widget_ped_move_down,
    widget_enter_car,
    widget_brake,
    widget_swipe_radio_up,
    widget_swipe_radio_down,
    widget_phone,
    widget_gift,
    widget_kiss,
    widget_attack,
    widget_swap_weapons,
    widget_player_info,
    widget_gang_follow,
    widget_look_left,
    widget_look_right,
    widget_gang_recruit,
    widget_gang_hold,
    widget_reply_yes,
    widget_reply_no,
    widget_black_jack_hit,
    widget_black_jack_stand,
    widget_black_jack_double,
    widget_black_jack_split,
    widget_mission_start,
    widget_mission_cancel,
    widget_mission_start_vigilante,
    widget_mission_cancel_vigilante,
    widget_minigame_start,
    widget_minigame_cancel,
    widget_skip_cutscene,
    widget_gambling_continue,
    widget_gambling_quit,
    widget_enter_targeting,
    widget_zoom_in,
    widget_zoom_out,
    widget_crane_up,
    widget_crane_down,
    widget_helicopter_magnet_up,
    widget_helicopter_magnet_down,
    widget_vc_shoot,
    widget_purchase,
    widget_store_accept,
    widget_store_cancel,
    widget_store_back,
    widget_store_buy,
    widget_roulette_up,
    widget_roulette_down,
    widget_roulette_left,
    widget_roulette_right,
    widget_place_bet,
    widget_remove_bet,
    widget_button_dive,
    widget_grab,
    widget_vehicle_bomb,
    widget_nitro,
    widget_magnet,
    widget_drop_item,
    widget_drop_crane,
    widget_race_left,
    widget_race_right,
    widget_vehicle_shoot_left,
    widget_vehicle_shoot_right,
    widget_vehicle_turret_left,
    widget_vehicle_turret_right,
    widget_horn,
    widget_stinger,
    widget_rocket,
    widget_basketball_shoot,
    widget_arcade_button,
    widget_arcade_power_off,
    widget_arcade_reset,
    widget_arcade_joystick,
    widget_train_next_station,
    widget_tap_meter_button,
    widget_handbrake,
    widget_auto_hydraulics,
    widget_radar,
    widget_rhythm_exit,
    widget_air_gun,
    widget_school_left,
    widget_school_right,
    widget_hydraulics,
    widget_gym_easier,
    widget_gym_harder,
    widget_school_continue,
    widget_school_exit,
    widget_itb_exit,
    widget_video_poker_exit,
    widget_vehicle_steer_left,
    widget_vehicle_steer_right,
    widget_explicit_bicycle,
    widget_explicit_extinguisher,
    widget_explicit_punch,
    widget_explicit_throw,
    widget_explicit_detonator,
    widget_explicit_shoot,
    widget_explicit_crouch,
    widget_explicit_NVG,
    widget_explicit_prev_weapon,
    widget_explicit_next_weapon,
    widget_explicit_look_back_keyboard,
    widget_explicit_flight_ascend,
    widget_explicit_flight_descend,
    widget_explicit_flight_primary_attack,
    widget_explicit_flight_secondary_attack,
    widget_explicit_camera_zoom_in,
    widget_explicit_camera_zoom_out,
    widget_explicit_bunny_hop,
    widget_explicit_accept,
    widget_explicit_look_x,
    widget_explicit_move_x,
    widget_explicit_take_cover_left,
    widget_explicit_take_cover_right,
    widget_explicit_alt_attack,
    widget_explicit_toggle_landing_gear,
    widget_explicit_jump,
    widget_accelerate,
    widget_button_swim,
    widget_sprint,
    NUM_OF_CONTROLLER_ACTIONS,
};

enum eMouseButtons
{
    NO_BUTTON,
    LEFT_MS_BUTTON,
    MIDDLE_MS_BUTTON,
    RIGHT_MS_BUTTON,
    WHEEL_MS_UP,
    WHEEL_MS_DOWN,
    FIRST_MS_X_BUTTON,
    SECOND_MS_X_BUTTON,
};

enum eControllerType
{
    KEYBOARD,
    OPTIONAL_EXTRA_KEY,
    MOUSE,
    JOY_STICK,
};

enum eContSetOrder
{
    NO_ORDER_SET,
    FIRST,
    SECOND,
    THIRD,
    FOURTH,
};

// the original's (controllerconfig.h:309, :310 and :317): the order states above, the joystick buttons (eJOY_BUTTONS),
// and a control's four ways (eControllerType)
const int NUM_OR_ORDER_STATES = 5;
const int MAX_NO_POSSIBLE_BUTTON_RESPONSES = 17;
const int MAX_WAYS_OF_CONTROL = 4;

#define CONTROLLER_ACTION_NAME_LENGTH \
    40  // an action name's GXT characters; name ours, not the original's (unconfirmed)

enum eJOY_BUTTONS
{
    NO_JOYBUTTONS,
    JOYBUTTON_ONE,
    JOYBUTTON_TWO,
    JOYBUTTON_THREE,
    JOYBUTTON_FOUR,
    JOYBUTTON_FIVE,
    JOYBUTTON_SIX,
    JOYBUTTON_SEVEN,
    JOYBUTTON_EIGHT,
    JOYBUTTON_NINE,
    JOYBUTTON_TEN,
    JOYBUTTON_ELEVEN,
    JOYBUTTON_TWELVE,
    JOYBUTTON_THIRTEEN,
    JOYBUTTON_FOURTEEN,
    JOYBUTTON_FIFTHTEEN,
    JOYBUTTON_SIXTEEN,
};

enum eACTION_TYPE
{
    FIRST_PERSON,
    THIRD_PERSON,
    IN_CAR,
    IN_CAR_THIRD_PERSON,
    COMMON_CONTROLS,
    FIRST_THIRD_PERSON,
    NO_ACTION_TYPE,
};

class CControllerConfig
{
public:
    UInt32 m_uiActionInitiator;
    eContSetOrder m_uiSetOrder;
    CControllerConfig()
    {
        m_uiActionInitiator = 0;
        m_uiSetOrder = NO_ORDER_SET;
    }
};

class CControllerConfigManager
{
public:
    bool m_bJoyJustInitialised;
    int m_OldJoyState;
    int m_NewJoyState;
    GxtChar m_arrControllerActionName[NUM_OF_CONTROLLER_ACTIONS][CONTROLLER_ACTION_NAME_LENGTH];
    bool m_arrJoyButtonState[2][MAX_NO_POSSIBLE_BUTTON_RESPONSES];
    CControllerConfig ConfigurationForAction[NUM_OF_CONTROLLER_ACTIONS][MAX_WAYS_OF_CONTROL];
    bool m_bStickL_X_Rgh_Lft_MovementBothDown[MAX_WAYS_OF_CONTROL];
    bool m_bStickL_Up_Dwn_MovementBothDown[MAX_WAYS_OF_CONTROL];
    bool m_bStickR_X_Rgh_Lft_MovementBothDown[MAX_WAYS_OF_CONTROL];
    bool m_bStickR_Up_Dwn_MovementBothDown[MAX_WAYS_OF_CONTROL];
    bool MouseFoundInitSet;
    CControllerConfigManager()
    {
        m_bJoyJustInitialised = false;
        MouseFoundInitSet = false;
        MakeControllerActionsBlank();
        InitDefaultControlConfiguration();
        InitialiseControllerActionNameArray();
    }
    eJOY_BUTTONS GetJoyButtonJustUp();
    eJOY_BUTTONS GetJoyButtonJustDown();
    void InitDefaultControlConfiguration();
    void InitDefaultControlConfigMouse(const CMouseControllerState &MouseSetUp, bool bMouseControls);
    void InitDefaultControlConfigJoyPad(UInt32 NumButtons);
    void InitialiseControllerActionNameArray();
    void StoreMouseButtonState(eMouseButtons MouseButton, bool ButtonState);
    void UpdateJoyInConfigMenus_ButtonDown(RwInt32 ButtonPress, int PadNumber);
    void AffectControllerStateOn_ButtonDown(RwInt32 ButtonPress, eControllerType ControllerType);
    void AffectControllerStateOn_ButtonDown_Driving(RwInt32 ButtonPress, eControllerType ControllerType,
                                                    CControllerState &ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_FirstPersonOnly(RwInt32 ButtonPress, eControllerType ControllerType,
                                                            CControllerState &ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_ThirdPersonOnly(RwInt32 ButtonPress, eControllerType ControllerType,
                                                            CControllerState &ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_FirstAndThirdPersonOnly(RwInt32 ButtonPress, eControllerType ControllerType,
                                                                    CControllerState &ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_VehicleAndThirdPersonOnly(RwInt32 ButtonPress,
                                                                      eControllerType ControllerType,
                                                                      CControllerState &ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_DebugStuff(RwInt32 ButtonPress, eControllerType ControllerType);
    void AffectControllerStateOn_ButtonDown_AllStates(RwInt32 ButtonPress, eControllerType ControllerType,
                                                      CControllerState &ControllerToUpdate);
    void ClearSimButtonPressCheckers();
    GxtChar *GetFirstKeyboardControllerText(e_ControllerAction Action);
    eACTION_TYPE GetActionType(e_ControllerAction Action);
    void UpdateJoyInConfigMenus_ButtonUp(RwInt32 ButtonPress, int PadNumber);
    void AffectControllerStateOn_ButtonUp(RwInt32 ButtonPress, eControllerType ControllerType);
    void AffectControllerStateOn_ButtonUp_All_Player_States(RwInt32 ButtonPress, eControllerType ControllerType,
                                                            CControllerState &ControllerToUpdate);
    void AffectControllerStateOn_ButtonUp_DebugStuff(RwInt32 ButtonPress, eControllerType ControllerType);
    void ClearSettingsAssociatedWithAction(e_ControllerAction Action, eControllerType ArrayToEnter);
    void ClearUniquePcButtons();
    void MakeControllerActionsBlank();
    void ReinitControls();
    bool GetIsActionAButtonCombo(e_ControllerAction Action);
    GxtChar *GetButtonComboText(e_ControllerAction Action);
    GxtChar *GetControllerSettingTextKeyBoard(e_ControllerAction Action, eControllerType ArrayToEnter);
    GxtChar *GetControllerSettingTextMouse(e_ControllerAction Action);
    GxtChar *GetControllerSettingTextJoystick(e_ControllerAction Action);
    void UpdateJoyButtonState(int PadID);
    UInt32 GetNumOfSettingsForAction(e_ControllerAction Action);
    void GetGxtStringOfCommandKeys(UInt16 KeyIndex, GxtChar *pStringToFill, UInt16 MaximumLength);
    GxtChar *GetControllerSettingTextWithOrderNumber(e_ControllerAction Action, eContSetOrder OrderSet);
    void LoadUserControlConfiguration();
    void SaveUserControlConfiguration();
    void SetControllerKeyAssociatedWithAction(e_ControllerAction Action, Int32 RwKeyCode,
                                              eControllerType ControllerArraytoEnter);
    Int32 GetControllerKeyAssociatedWithAction(e_ControllerAction Action, eControllerType ControllerArraytoEnter);
    void SetMouseButtonAssociatedWithAction(e_ControllerAction Action, Int32 MouseAction);
    Int32 GetMouseButtonAssociatedWithAction(e_ControllerAction Action);
    void DeleteMatchingActionInitiators(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                        eControllerType ControllerTypeToBeChecked);
    void AffectPadFromKeyBoard();
    void AffectPadFromMouse();
    bool GetIsKeyboardKeyDown(RsKeyCodes RwKeyCodeToCheck);
    bool GetIsMouseButtonJustUp(RsKeyCodes RwKeyCodeToCheck);
    bool GetIsMouseButtonDown(RsKeyCodes RwKeyCodeToCheck);
    bool GetIsMouseButtonUp(RsKeyCodes RwKeyCodeToCheck);
    void ResetSettingOrder(e_ControllerAction Action);
    void SaveSettings(int FileHandle);
    bool LoadSettings(int FileHandle);
protected:
    void DeleteMatchingCommonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                      eControllerType ControllerTypeToBeChecked);
    void DeleteMatching3rdPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                         eControllerType ControllerTypeToBeChecked);
    void DeleteMatchingVehicleControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                       eControllerType ControllerTypeToBeChecked);
    void DeleteMatchingVehicle_3rdPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                                 eControllerType ControllerTypeToBeChecked);
    void DeleteMatching1rstPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                          eControllerType ControllerTypeToBeChecked);
    void DeleteMatching1rst3rdPersonControls(e_ControllerAction Action, RwInt32 KeyToBeChecked,
                                             eControllerType ControllerTypeToBeChecked);
    bool GetIsKeyBlank(RwInt32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked);
public:
    bool GetIsKeyboardKeyJustDown(RsKeyCodes RwKeyCodeToCheck);
};

// defined in ControllerConfig.cpp
extern "C" CControllerConfigManager ControlsManager;
