#pragma once

typedef enum
{
    OSPD_Mouse = 1,
    OSPD_TouchScreen,
    OSPD_Invalid = -1,
} OSPointingDevice;

typedef enum
{
    OSPS_ButtonReleased,
    OSPS_ButtonUp,
    OSPS_ButtonPressed,
    OSPS_ButtonDown,
    OSPS_ButtonInvalid = -1,
} OSPointerState;

typedef struct
{
    int deviceId;
    int lastX;
    int lastY;
    int x;
    int y;
    double time;
    float force;
} OS_PointerMoveEventInfo;

typedef struct
{
    int deviceId;
    int buttonId;
    int x;
    int y;
    double time;
    float force;
    OSPointerState state;
} OS_PointerButtonEventInfo;

typedef struct
{
    int deviceId;
    double time;
    float fWheelDelta;
} OS_PointerWheelInfo;

// defined in the OS wrapper; that this header declares it is unconfirmed
int OS_PointerGetNumber();
