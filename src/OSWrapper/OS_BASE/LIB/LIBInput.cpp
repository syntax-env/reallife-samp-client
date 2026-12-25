// OSWrapper/OS_BASE/LIB/LIBInput.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include "OSWrapper/OS_BASE/LIB/LIBArray.h"
#include "OSWrapper/OS_BASE/OS/OSEvent.h"
#include "OSWrapper/OS_BASE/OS/OSKeyboard.h"
#include "OSWrapper/OS_BASE/OS/OSPointer.h"
#include "OSWrapper/OS_BASE/OS/OSGamepad.h"
#include "OSWrapper/OS_BASE/OS/OSSystem.h"
#include "OSWrapper/OS_BASE/OS/OSTime.h"
#include "OSWrapper/OS_BASE/LIB/LIBInput.h"
#include <stdlib.h>
#if defined(GTASA_WINDOWS) || defined(SAMP_BUILD)
#include <pthread.h>
static pthread_mutex_t g_libInputMutex = PTHREAD_MUTEX_INITIALIZER;
struct LibInputLock {
    LibInputLock() { pthread_mutex_lock(&g_libInputMutex); }
    ~LibInputLock() { pthread_mutex_unlock(&g_libInputMutex); }
};
#define LIB_INPUT_LOCK() LibInputLock _libInputLockGuard
#else
#define LIB_INPUT_LOCK() ((void)0)
#endif

inline bool IsDownState(OSPointerState state)
{
    return state == OSPS_ButtonPressed || state == OSPS_ButtonDown;
}

struct ButtonStateChange
{
    int buttonIndex;
    OSPointerState state;
    int x;
    int y;
    double timeStamp;
    float force;

    ButtonStateChange(int _buttonIndex, OSPointerState _state, int _x, int _y, double _timeStamp, float _force)
    {
        buttonIndex = _buttonIndex;
        state = _state;
        x = _x;
        y = _y;
        timeStamp = _timeStamp;
        force = _force;
    }
};

int testIndex = -1;

// One input device's buttons: the pointers (3 buttons each), the keyboard (100 keys) and the gamepads (16 buttons
// each). Events queue their changes (pendingChanges, with the position at the time); Update applies them once a frame.
// A press shows as OSPS_ButtonPressed for one frame, then OSPS_ButtonDown; a release as OSPS_ButtonReleased, then
// OSPS_ButtonUp
template <int numButtons>
struct ButtonContainer
{
    OSPointerState curState[numButtons];
    int curX;
    int curY;
    float curForce;
    int systemX;
    int systemY;
    float systemForce;
    OSArray<ButtonStateChange> pendingChanges;
    float doubleClickDelay;
    bool doubleClicked[numButtons];
    double lastUp[numButtons];
    int lastUpX[numButtons];
    int lastUpY[numButtons];
    float AccumulatedWheelDelta;
    float WheelDelta;

    // The constructors are only in the static initialiser (_GLOBAL__sub_I_OSWrapperInt.cpp), which matches with them:
    // it leaves curState, curForce, lastUpX and lastUpY alone. Its line table puts the member stores on one line and
    // the two clears on the next two, so an initialiser list and one loop per array
    ButtonContainer()
        : curX(0),
          curY(0),
          systemX(0),
          systemY(0),
          systemForce(0.0f),
          doubleClickDelay(0.25f),
          AccumulatedWheelDelta(0.0f),
          WheelDelta(0.0f)
    {
        for (int i = 0; i < numButtons; i++)
            doubleClicked[i] = false;
        for (int i = 0; i < numButtons; i++)
            lastUp[i] = 0.0;
    }
    ButtonContainer(float withDoubleClickDelay)
        : curX(0),
          curY(0),
          systemX(0),
          systemY(0),
          systemForce(0.0f),
          doubleClickDelay(withDoubleClickDelay),
          AccumulatedWheelDelta(0.0f),
          WheelDelta(0.0f)
    {
        for (int i = 0; i < numButtons; i++)
            doubleClicked[i] = false;
        for (int i = 0; i < numButtons; i++)
            lastUp[i] = 0.0;
    }
    void HandleButton(OSPointerState newState, int buttonNum, double time, float force)
    {
        pendingChanges.Add(ButtonStateChange(buttonNum, newState, systemX, systemY, time, force));
    }
    void HandleMove(int newX, int newY, float force)
    {
        systemX = newX;
        systemY = newY;
        systemForce = force;
    }
    bool Update(bool clearInput);
};

// The pending-changes loop isn't in an else: the line table has stoppedIndex (line 116) and the loop (117) at the
// function's depth after the clear block, and both the clear loop and the clearInput == false branch jump to the
// loop. The normal exit (Clear at line 151, the copies at 152) comes before the stopped branch (158-161) in the
// lines, both a block deeper (column 9 for `curX =`). With an else, <100> laid out its blocks differently.
template <int numButtons>
bool ButtonContainer<numButtons>::Update(bool clearInput)
{
    WheelDelta = AccumulatedWheelDelta;
    AccumulatedWheelDelta = 0.0f;
    for (unsigned int i = 0; i < numButtons; i++)
    {
        if (curState[i] == OSPS_ButtonReleased || curState[i] == OSPS_ButtonInvalid)
            curState[i] = OSPS_ButtonUp;
        else if (curState[i] == OSPS_ButtonPressed)
            curState[i] = OSPS_ButtonDown;
        if (doubleClicked[i])
            doubleClicked[i] = false;
    }
    if (clearInput)
    {
        pendingChanges.Clear();
        for (unsigned int i = 0; i < numButtons; i++)
        {
            doubleClicked[i] = false;
            curState[i] = OSPS_ButtonUp;
        }
    }
    // A change that would cut a button's one-frame Pressed or Released short stops here: it and the ones after it wait
    // for the next frame, and the position is the last applied change's
    int stoppedIndex = -1;
    for (unsigned int i = 0; i < pendingChanges.n(); i++)
    {
        int button = pendingChanges[i].buttonIndex;
        if (curState[button] == pendingChanges[i].state)
            continue;
        if (curState[button] == OSPS_ButtonUp && pendingChanges[i].state == OSPS_ButtonReleased)
            continue;
        if (curState[button] == OSPS_ButtonDown)
        {
            if (pendingChanges[i].state == OSPS_ButtonPressed)
                continue;
        }
        else if (curState[button] == OSPS_ButtonReleased || curState[button] == OSPS_ButtonInvalid ||
                 curState[button] == OSPS_ButtonPressed)
        {
            stoppedIndex = i;
            break;
        }
        curState[button] = pendingChanges[i].state;
        // A double click: released within doubleClickDelay of the last release, less than a tenth of the screen's
        // width (on both axes) from where it was
        if (curState[button] == OSPS_ButtonReleased)
        {
            if ((float)(pendingChanges[i].timeStamp - lastUp[button]) < doubleClickDelay)
            {
                if (abs(curX - lastUpX[button]) < (int)OS_ScreenGetWidth() / 10 &&
                    abs(curY - lastUpY[button]) < (int)OS_ScreenGetWidth() / 10)
                    doubleClicked[button] = true;
            }
            lastUp[button] = pendingChanges[i].timeStamp;
            lastUpX[button] = curX;
            lastUpY[button] = curY;
        }
    }
    if (stoppedIndex == -1)
    {
        pendingChanges.Clear();
        curX = systemX;
        curY = systemY;
        curForce = systemForce;
        return true;
    }
    else
    {
#ifdef GTASA_WINDOWS
        if (stoppedIndex > 0)
        {
            curX = pendingChanges[stoppedIndex - 1].x;
            curY = pendingChanges[stoppedIndex - 1].y;
            curForce = pendingChanges[stoppedIndex - 1].force;
            pendingChanges.Remove(0, stoppedIndex);
        }
#else
        curX = pendingChanges[stoppedIndex - 1].x;
        curY = pendingChanges[stoppedIndex - 1].y;
        curForce = pendingChanges[stoppedIndex - 1].force;
        pendingChanges.Remove(0, stoppedIndex);
#endif
        return false;
    }
}

#ifdef SAMP_BUILD
#define LIB_MAX_POINTERS 10
#else
#define LIB_MAX_POINTERS 4
#endif

ButtonContainer<3> pointers[LIB_MAX_POINTERS];
ButtonContainer<KK_MAX> keys(0.5f);
ButtonContainer<16> gamepads[4];
bool inputUpdateFromApp;
bool clearInputNextUpdate;

// defined in ANDPointing.cpp (no header of it declares it)
extern bool resetPointer;

// Once a frame: from the app (fromApp), or from the OS wrapper until the app has called it
void LIB_InputUpdate(int fromApp)
{
    LIB_INPUT_LOCK();
    if (!fromApp && inputUpdateFromApp)
        return;
    inputUpdateFromApp = fromApp != 0;
    bool clear = clearInputNextUpdate;
    for (unsigned int i = 0; i < LIB_MAX_POINTERS; i++)
    {
        testIndex = i;
        pointers[i].Update(clear);
    }
    resetPointer = true;

    testIndex = -1;
    if (clearInputNextUpdate && clear)
        clearInputNextUpdate = false;
    keys.Update(false);
    for (unsigned int i = 0; i < 4; i++)
        gamepads[i].Update(false);
}

void LIB_InputEvent(OSEventType type, void *data)
{
    {
        LIB_INPUT_LOCK();
        switch (type)
        {
        case OSET_PointerButton:
        {
            const OS_PointerButtonEventInfo *info = (const OS_PointerButtonEventInfo *)data;
#ifdef SAMP_BUILD
            if (info->deviceId < 0 || info->deviceId >= LIB_MAX_POINTERS)
                break;
#endif
            ButtonContainer<3> &pointer = pointers[info->deviceId];
            pointer.HandleButton(info->state, info->buttonId, info->time, info->force);
            pointer.HandleMove(info->x, info->y, info->force);
            break;
        }
        case OSET_PointerMove:
        {
            const OS_PointerMoveEventInfo *info = (const OS_PointerMoveEventInfo *)data;
#ifdef SAMP_BUILD
            if (info->deviceId < 0 || info->deviceId >= LIB_MAX_POINTERS)
                break;
#endif
            ButtonContainer<3> &pointer = pointers[info->deviceId];
            pointer.HandleMove(info->x, info->y, info->force);
            break;
        }
        case OSET_PointerWheel:
        {
            const OS_PointerWheelInfo *info = (const OS_PointerWheelInfo *)data;
#ifdef SAMP_BUILD
            if (info->deviceId < 0 || info->deviceId >= LIB_MAX_POINTERS)
                break;
#endif
            ButtonContainer<3> &pointer = pointers[info->deviceId];
            pointer.AccumulatedWheelDelta += info->fWheelDelta;
            break;
        }
        case OSET_KeyboardDown:
        {
            const OS_KeyboardEventInfo *info = (const OS_KeyboardEventInfo *)data;
            keys.HandleButton(OSPS_ButtonPressed, info->key, OS_TimeAccurate(), 0.0f);
            break;
        }
        case OSET_KeyboardUp:
        {
            const OS_KeyboardEventInfo *info = (const OS_KeyboardEventInfo *)data;
            keys.HandleButton(OSPS_ButtonReleased, info->key, OS_TimeAccurate(), 0.0f);
            break;
        }
        case OSET_GamepadButtonDown:
        {
            const OS_GamepadButtonEventInfo *info = (const OS_GamepadButtonEventInfo *)data;
            gamepads[info->padId].HandleButton(OSPS_ButtonPressed, info->buttonId, OS_TimeAccurate(), 0.0f);
            break;
        }
        case OSET_GamepadButtonUp:
        {
            const OS_GamepadButtonEventInfo *info = (const OS_GamepadButtonEventInfo *)data;
            gamepads[info->padId].HandleButton(OSPS_ButtonReleased, info->buttonId, OS_TimeAccurate(), 0.0f);
            break;
        }
        default:
            break;
        }
    }
    OS_ApplicationEvent(type, data);
}

#ifdef GTASA_WINDOWS
void LIB_PointerSyncImmediate(int deviceIndex, int x, int y)
{
    if (deviceIndex >= 0 && deviceIndex < LIB_MAX_POINTERS)
    {
        LIB_INPUT_LOCK();
        pointers[deviceIndex].systemX = x;
        pointers[deviceIndex].systemY = y;
        pointers[deviceIndex].curX = x;
        pointers[deviceIndex].curY = y;
    }
}
#endif

// Only the first two of the four pointers can be read in stock GTA:SA; unlocked under SAMP_BUILD for mobile multi-touch
int LIB_PointerGetCoordinates(int deviceIndex, int *x, int *y, float *force)
{
#ifdef SAMP_BUILD
    if (deviceIndex >= 0 && deviceIndex < LIB_MAX_POINTERS)
#else
    if (deviceIndex < 2)
#endif
    {
        *x = pointers[deviceIndex].curX;
        *y = pointers[deviceIndex].curY;
        if (force)
            *force = pointers[deviceIndex].curForce;
        return 1;
    }
    return 0;
}

OSPointerState LIB_PointerGetButton(int deviceIndex, int buttonIndex)
{
#ifdef SAMP_BUILD
    if (deviceIndex < 0 || deviceIndex >= LIB_MAX_POINTERS || buttonIndex < 0 || buttonIndex > 2)
#else
    if (deviceIndex > 1 || buttonIndex > 2)
#endif
        return OSPS_ButtonInvalid;
    return pointers[deviceIndex].curState[buttonIndex];
}

float LIB_PointerGetWheel(int deviceIndex)
{
#ifdef SAMP_BUILD
    if (deviceIndex < 0 || deviceIndex >= LIB_MAX_POINTERS)
#else
    if (deviceIndex > 1)
#endif
        return 0.0f;
    return pointers[deviceIndex].WheelDelta;
}

void LIB_PointerSetDoubleClickDelay(float seconds)
{
    for (unsigned int i = 0; i < LIB_MAX_POINTERS; i++)
        pointers[i].doubleClickDelay = seconds;
}

int LIB_PointerDoubleClicked(int deviceIndex, int buttonIndex)
{
#ifdef SAMP_BUILD
    if (deviceIndex >= 0 && deviceIndex < LIB_MAX_POINTERS && buttonIndex >= 0 && buttonIndex <= 2)
#else
    if (deviceIndex <= 1 && buttonIndex <= 2)
#endif
    {
        if (pointers[deviceIndex].doubleClicked[buttonIndex])
            return 1;
    }
    return 0;
}

int LIB_KeyboardIsDown(OSKeyboardKey key)
{
    return IsDownState(keys.curState[key]);
}

OSPointerState LIB_KeyboardState(OSKeyboardKey key)
{
    return keys.curState[key];
}

int LIB_KeyboardPressed(OSKeyboardKey key)
{
    return keys.curState[key] == OSPS_ButtonPressed;
}

void LIB_KeyboardUpdateKey(OSKeyboardKey key)
{
    if (keys.curState[key] == OSPS_ButtonReleased || keys.curState[key] == OSPS_ButtonInvalid)
        keys.curState[key] = OSPS_ButtonUp;
    else if (keys.curState[key] == OSPS_ButtonPressed)
        keys.curState[key] = OSPS_ButtonDown;
}

int LIB_KeyboardComboPressed(OSKeyboardKey key1, OSKeyboardKey key2)
{
    if (IsDownState(keys.curState[key1]) && IsDownState(keys.curState[key2]))
        return keys.curState[key1] == OSPS_ButtonPressed || keys.curState[key2] == OSPS_ButtonPressed;
    return 0;
}

int LIB_KeyboardDoubleTapped(OSKeyboardKey key)
{
    return keys.doubleClicked[key];
}

OSPointerState LIB_GamepadState(int gamepad, int gamepadButton)
{
    return gamepads[gamepad].curState[gamepadButton];
}

void LIB_ClearInputNextUpdate()
{
    clearInputNextUpdate = true;
}
