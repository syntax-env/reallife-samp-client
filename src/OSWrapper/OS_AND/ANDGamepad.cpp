// OSWrapper/OS_AND/ANDGamepad.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include "OSWrapper/OS_BASE/OS/OSEvent.h"
#include "OSWrapper/OS_BASE/OS/OSGamepad.h"
#include "OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_gamepad/war_gamepad.h"

float lastGamepadAxis[4][6];
int lastGamepadMask[4];
int lastGamepadType[4] = {-1};
float accelerometerValues[3];

void AND_GamepadInitialize()
{
    for (int padId = 0; padId < 4; padId++)
    {
        for (int i = 0; i < 6; i++)
        {
            lastGamepadAxis[padId][i] = 0.0f;
        }
    }
}

void AND_GamepadUpdate()
{
    for (int padId = 0; padId < 4; padId++)
    {
        int curGamepadType = WarGamepad_GetGamepadType(padId);
        if (curGamepadType != lastGamepadType[padId])
        {
            OS_GamepadConnectionEventInfo info;
            info.padId = 0;  // always pad 0 (the button events below give padId)
            info.isConnected = curGamepadType != -1;
            info.padType = (OSGamepadType)(curGamepadType == -1 ? lastGamepadType[padId] : curGamepadType);
            lastGamepadType[padId] = WarGamepad_GetGamepadType(padId);
            OS_ApplicationEvent(OSET_GamepadConnection, &info);
        }
        // A pad not connected ends the update: the pads after it aren't polled
        if (curGamepadType == -1)
            return;
        int curGamepadMask = WarGamepad_GetGamepadButtons(padId);
        if (curGamepadMask != lastGamepadMask[padId])
        {
            int maskXor = lastGamepadMask[padId] ^ curGamepadMask;
            OS_GamepadButtonEventInfo info;
            info.padId = padId;
            info.padType = (OSGamepadType)lastGamepadType[padId];
            for (int i = 0; i < 16; i++)
            {
                if (maskXor & (1 << i))
                {
                    info.buttonId = i;
                    if (curGamepadMask & (1 << i))
                        LIB_InputEvent(OSET_GamepadButtonDown, &info);
                    else
                        LIB_InputEvent(OSET_GamepadButtonUp, &info);
                }
            }
            lastGamepadMask[padId] = curGamepadMask;
        }
        for (int i = 0; i < 6; i++)
        {
            lastGamepadAxis[padId][i] = WarGamepad_GetGamepadAxis(padId, i);
        }
    }
}

bool OS_GamepadIsConnected(unsigned int padId, OSGamepadType *setType)
{
    if (lastGamepadType[padId] == -1)
        return false;
    if (setType)
        *setType = (OSGamepadType)lastGamepadType[padId];
    return true;
}

bool OS_GamepadButton(unsigned int padId, unsigned int buttonId)
{
    if (buttonId < 32 && lastGamepadType[padId] != -1)
        return (lastGamepadMask[padId] & (1 << buttonId)) != 0;
    return false;
}

float OS_GamepadAxis(unsigned int padId, unsigned int axisId)
{
    axisId -= 64;
    if (axisId >= 6 || lastGamepadType[padId] == -1)
        return 0.0f;
    return lastGamepadAxis[padId][axisId];
}

// The condition's columns (131:6, then the && at 131:48) put the gamepad type check first; clang still tests
// touchId first.
bool OS_GamepadTouchpad(unsigned int padId, unsigned int touchId, float *x, float *y)
{
    if (lastGamepadType[padId] == OSGT_XperiaPlay && touchId < 2)
    {
        int gamePadX, gamePadY;
        WarGamepad_GetGamepadTrack(padId, touchId, &gamePadX, &gamePadY);

        *x = gamePadX;
        *y = gamePadY;

        return (*x != 0 && *y != 0);
    }
    return false;
}

void AND_GamepadUpdateAccelerometer(float x, float y, float z)
{
    accelerometerValues[0] = x;
    accelerometerValues[1] = y;
    accelerometerValues[2] = z;
}

void OS_GamepadAccelerometer(float *x, float *y, float *z)
{
    *x = accelerometerValues[0];
    *y = accelerometerValues[1];
    *z = accelerometerValues[2];
}
