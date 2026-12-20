#pragma once

typedef enum
{
    OSGT_Xbox360,
    OSGT_XperiaPlay,
    OSGT_60beat,
    OSGT_Gamestop,
    OSGT_Moga,
    OSGT_Generic,
    OSGT_Nyko,
    OSGT_MogaPro,
    OSGT_PS3,
    OSGT_IOSExtended,
    OSGT_IOSSimple,
    OSGT_IOSMicro,
    OSGT_AmazonRemote,
    OSGT_AmazonGamepad,
    OSGT_AndroidTV,
} OSGamepadType;

// Gamepad button and axis IDs (LIB_GamepadState's buttons, OS_GamepadAxis's axes), every pad mapped onto the
// Xbox 360 layout. IDs below 16 are digital buttons; the axes start at 64.
enum
{
    OSX360_A,
    OSX360_B,
    OSX360_X,
    OSX360_Y,
    OSX360_START,
    OSX360_BACK,
    OSX360_L1,
    OSX360_R1,
    OSX360_DPADUP,
    OSX360_DPADDOWN,
    OSX360_DPADLEFT,
    OSX360_DPADRIGHT,
    OSX360_L3,
    OSX360_R3,
    OSX360_AXIS_X1 = 64,
    OSX360_AXIS_Y1,
    OSX360_AXIS_X2,
    OSX360_AXIS_Y2,
    OSX360_AXIS_L2,
    OSX360_AXIS_R2,
};

// The Xperia Play's buttons (the DWARF's anonymous enum, OSGamepad.h:55)
enum
{
    OSXP_X,
    OSXP_O,
    OSXP_SQ,
    OSXP_TRI,
    OSXP_START,
    OSXP_SELECT,
    OSXP_L1,
    OSXP_R1,
    OSXP_UP,
    OSXP_DOWN,
    OSXP_LEFT,
    OSXP_RIGHT,
    OSXP_MENU,
    OSXP_SEARCH,
    OSXP_BACK,
    OSXP_GP_MENU,
    OSXP_TOUCHPAD_1 = 128,
    OSXP_TOUCHPAD_2,
};

typedef struct
{
    int padId;
    OSGamepadType padType;
    int buttonId;
} OS_GamepadButtonEventInfo;

typedef struct
{
    int padId;
    OSGamepadType padType;
    int isConnected;
} OS_GamepadConnectionEventInfo;
