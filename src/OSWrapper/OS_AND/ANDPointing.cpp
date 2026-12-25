// OSWrapper/OS_AND/ANDPointing.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include "OSWrapper/OS_BASE/OS/OSEvent.h"
#include "OSWrapper/OS_BASE/OS/OSPointer.h"
#include "OSWrapper/OS_BASE/OS/OSTime.h"
#include "OSWrapper/OS_BASE/LIB/LIBInput.h"

bool lockPointer;
bool resetPointer;

struct AND_TouchPoint
{
    int x;
    int y;
    OSPointerState state;
    int clickIndex;
    float clickTime[2];
    int currentUpdateCount;

    AND_TouchPoint()
    {
        // only in the static initialiser; unchecked against it (needs the whole unit)
        x = -1;
        y = -1;
        state = OSPS_ButtonUp;
        clickIndex = 0;
        clickTime[0] = 0.0f;
        clickTime[1] = 0.0f;
        currentUpdateCount = 0;
    }
};

#ifdef SAMP_BUILD
#define AND_MAX_TOUCH_POINTS 10
#else
#define AND_MAX_TOUCH_POINTS 2
#endif

AND_TouchPoint Points[AND_MAX_TOUCH_POINTS];
int updateCount;
float doubleClickDelay;

void AND_TouchInitialize()
{
}

#ifdef SAMP_BUILD
#include "../../../port/samp/samp_engine_hooks.h"
#endif

// A touch of pointer trackNum: actionType 1 up, 2 down, 3 move, 4 cancel (NV_MULTITOUCH_*'s values)
void AND_TouchEvent(int actionType, int trackNum, int x, int y)
{
#ifdef SAMP_BUILD
    if (trackNum < 0 || trackNum >= AND_MAX_TOUCH_POINTS)
    {
        return;
    }
    if (SampHook_OnTouchEvent(actionType, trackNum, x, y))
    {
        return;
    }
#endif
    bool sendButton = false;
    switch (actionType)
    {
    case 2:
        Points[trackNum].x = Points[trackNum].y = -1;
        Points[trackNum].state = OSPS_ButtonPressed;
        sendButton = true;
        break;
    case 1:
    case 4:
        Points[trackNum].state = OSPS_ButtonReleased;
        Points[trackNum].clickTime[Points[trackNum].clickIndex] = OS_TimeAccurate();
        Points[trackNum].clickIndex = Points[trackNum].clickIndex == 0 ? 1 : 0;
        sendButton = true;
        break;
    }

    if (Points[trackNum].x != x || Points[trackNum].y != y)
    {
        OS_PointerMoveEventInfo info;
        info.deviceId = trackNum;
        info.lastX = Points[trackNum].x;
        info.lastY = Points[trackNum].y;
        info.x = x;
        info.y = y;
        info.time = OS_TimeAccurate();
        info.force = 0.0f;
        Points[trackNum].x = x;
        Points[trackNum].y = y;
        LIB_InputEvent(OSET_PointerMove, &info);
    }

    if (sendButton)
    {
        OS_PointerButtonEventInfo info;
        info.deviceId = trackNum;
        info.state = Points[trackNum].state;
        info.buttonId = 0;
        info.x = Points[trackNum].x;
        info.y = Points[trackNum].y;
        info.time = OS_TimeAccurate();
        info.force = 0.0f;
        LIB_InputEvent(OSET_PointerButton, &info);
    }
}

int OS_PointerGetNumber()
{
    return AND_MAX_TOUCH_POINTS;
}

void OS_PointerLock(bool bLock)
{
}

OSPointingDevice OS_PointerGetType(int deviceIndex)
{
    if (deviceIndex >= 0 && deviceIndex < AND_MAX_TOUCH_POINTS)
        return OSPD_TouchScreen;
    return OSPD_Invalid;
}
