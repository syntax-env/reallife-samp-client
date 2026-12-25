// Partial: declarations are added as decompiled units need them (NVIDIA NvEvent, older samples pack; docs/third-party.md).
// Types from the DWARF of OSWrapperInt.cpp.
#pragma once

#include <jni.h>
#include <stdint.h>

typedef jobject NVEventPlatformAppHandle;

// NVEventGetNextEvent's and NVEventWaitForEvents' waitMSecs: block until an event comes (the DWARF's anonymous enum,
// nv_event.h:55)
enum
{
    NV_EVENT_WAIT_FOREVER = -1,
};

enum NVEventType
{
    NV_EVENT_KEY = 1,
    NV_EVENT_CHAR,
    NV_EVENT_TOUCH,
    NV_EVENT_MULTITOUCH,
    NV_EVENT_ACCEL,
    NV_EVENT_WINDOW_SIZE,
    NV_EVENT_QUIT,
    NV_EVENT_PAUSE,
    NV_EVENT_RESUME,
    NV_EVENT_LOMEM,
#ifdef SAMP_BUILD
    NV_EVENT_MULTITOUCH4,
    NV_EVENT_TOUCH_SLOT,
#endif
    NV_EVENT_NUM_EVENT_DUMMY_DONTUSEME,
    NV_EVENT_NUM_EVENTS = 10,
    NV_EVENT_FORCE_32BITS = 2147483647,
};

enum NVTouchEventType
{
    NV_TOUCHACTION_UP,
    NV_TOUCHACTION_DOWN,
    NV_TOUCHACTION_MOVE,
    NV_TOUCHACTION_FORCE_32BITS = 2147483647,
};

enum NVMultiTouchEventType
{
    NV_MULTITOUCH_UP = 1,
    NV_MULTITOUCH_DOWN,
    NV_MULTITOUCH_MOVE,
    NV_MULTITOUCH_CANCEL,
    NV_MULTITOUCH_POINTER_MASK = 65280,
    NV_MULTITOUCH_POINTER_SHIFT = 8,
    NV_MULTITOUCH_ACTION_MASK = 255,
    NV_MULTITOUCH_FORCE_32BITS = 2147483647,
};

enum NVKeyEventType
{
    NV_KEYACTION_UP,
    NV_KEYACTION_DOWN,
    NV_KEYACTION_FORCE_32BITS = 2147483647,
};

enum NVKeyCode
{
    NV_KEYCODE_NULL,
    NV_KEYCODE_BACK,
    NV_KEYCODE_TAB,
    NV_KEYCODE_ENTER,
    NV_KEYCODE_DEL,
    NV_KEYCODE_SPACE,
    NV_KEYCODE_ENDCALL,
    NV_KEYCODE_HOME,
    NV_KEYCODE_MENU,
    NV_KEYCODE_STAR,
    NV_KEYCODE_PLUS,
    NV_KEYCODE_MINUS,
    NV_KEYCODE_NUM,
    NV_KEYCODE_DPAD_LEFT,
    NV_KEYCODE_DPAD_UP,
    NV_KEYCODE_DPAD_RIGHT,
    NV_KEYCODE_DPAD_DOWN,
    NV_KEYCODE_0,
    NV_KEYCODE_1,
    NV_KEYCODE_2,
    NV_KEYCODE_3,
    NV_KEYCODE_4,
    NV_KEYCODE_5,
    NV_KEYCODE_6,
    NV_KEYCODE_7,
    NV_KEYCODE_8,
    NV_KEYCODE_9,
    NV_KEYCODE_A,
    NV_KEYCODE_B,
    NV_KEYCODE_C,
    NV_KEYCODE_D,
    NV_KEYCODE_E,
    NV_KEYCODE_F,
    NV_KEYCODE_G,
    NV_KEYCODE_H,
    NV_KEYCODE_I,
    NV_KEYCODE_J,
    NV_KEYCODE_K,
    NV_KEYCODE_L,
    NV_KEYCODE_M,
    NV_KEYCODE_N,
    NV_KEYCODE_O,
    NV_KEYCODE_P,
    NV_KEYCODE_Q,
    NV_KEYCODE_R,
    NV_KEYCODE_S,
    NV_KEYCODE_T,
    NV_KEYCODE_U,
    NV_KEYCODE_V,
    NV_KEYCODE_W,
    NV_KEYCODE_X,
    NV_KEYCODE_Y,
    NV_KEYCODE_Z,
    NV_KEYCODE_ALT_LEFT,
    NV_KEYCODE_ALT_RIGHT,
    NV_KEYCODE_SHIFT_LEFT,
    NV_KEYCODE_SHIFT_RIGHT,
    NV_KEYCODE_APOSTROPHE,
    NV_KEYCODE_SEMICOLON,
    NV_KEYCODE_EQUALS,
    NV_KEYCODE_COMMA,
    NV_KEYCODE_PERIOD,
    NV_KEYCODE_SLASH,
    NV_KEYCODE_GRAVE,
    NV_KEYCODE_BACKSLASH,
    NV_KEYCODE_LEFT_BRACKET,
    NV_KEYCODE_RIGHT_BRACKET,
    NV_KEYCODE_CAPS_LOCK,
    NV_KEYCODE_AT,
    NV_KEYCODE_BACKSPACE,
    NV_KEYCODE_FORCE_32BIT = 2147483647,
};

struct NVEventTouch
{
    NVTouchEventType m_action;  // 0x0
    float m_x;  // 0x4
    float m_y;  // 0x8
};

typedef struct NVEventTouch NVEventTouch;

struct NVEventMultiTouch
{
    NVMultiTouchEventType m_action;  // 0x0
    float m_x1;  // 0x4
    float m_y1;  // 0x8
    float m_x2;  // 0xc
    float m_y2;  // 0x10
};

typedef struct NVEventMultiTouch NVEventMultiTouch;

#ifdef SAMP_BUILD
struct NVEventMultiTouch4
{
    int32_t m_action;      // low 8 bits: 0=move, 1=up, 2=down, 4=cancel; bits 8..11: target slot (0..3)
    int32_t m_activeMask;  // bitmask of currently active slots (bits 0..3)
    int32_t m_x[4];
    int32_t m_y[4];
};
typedef struct NVEventMultiTouch4 NVEventMultiTouch4;

struct NVEventTouchSlot
{
    int32_t m_action;  // 1=up, 2=down, 3=move, 4=cancel (matches AND_TouchEvent)
    int32_t m_slot;    // 0..9
    int32_t m_x;
    int32_t m_y;
};
typedef struct NVEventTouchSlot NVEventTouchSlot;
#endif

struct NVEventKey
{
    NVKeyEventType m_action;  // 0x0
    NVKeyCode m_code;  // 0x4
    int metaState;  // 0x8
};

typedef struct NVEventKey NVEventKey;

struct NVEventChar
{
    int32_t m_unichar;  // 0x0
};

typedef struct NVEventChar NVEventChar;

struct NVEventAccel
{
    float m_x;  // 0x0
    float m_y;  // 0x4
    float m_z;  // 0x8
};

typedef struct NVEventAccel NVEventAccel;

struct NVEventWindowSize
{
    int32_t m_w;  // 0x0
    int32_t m_h;  // 0x4
};

typedef struct NVEventWindowSize NVEventWindowSize;

struct NVEvent
{
    NVEventType m_type;  // 0x0
    union NVEventData
    {
        NVEventTouch m_touch;  // 0x0
        NVEventMultiTouch m_multi;  // 0x0
#ifdef SAMP_BUILD
        NVEventMultiTouch4 m_multi4;
        NVEventTouchSlot m_touchSlot;
#endif
        NVEventKey m_key;  // 0x0
        NVEventChar m_char;  // 0x0
        NVEventAccel m_accel;  // 0x0
        NVEventWindowSize m_size;  // 0x0
    };
    NVEvent::NVEventData m_data;  // 0x4
};

typedef struct NVEvent NVEvent;

// defined in nv_event.cpp
const char *NVEventGetEventStr(NVEventType eventType);
int NVEventGetOrientation();
char *NVEventLoadFile(const char *file);
void *NVEventGetTextureData(const char *filename, unsigned char *&pixels, unsigned int &width, unsigned int &height,
                            unsigned int &format, unsigned int &type);
void NVEventReleaseTextureData(void *data, unsigned char *pixels);
int32_t NVEventGetNextEvent(NVEvent *ev, int waitMSecs);
int32_t NVEventWaitForEvents(const int *eventTypes, int numEvents, int waitMSecs);
void NVEventUnhandledEvent(NVEvent *ev);
bool NVEventEGLInit();
void NVEventEGLMakeCurrent();
void NVEventEGLUnmakeCurrent();
void NVEventEGLSwapBuffers();
NVEventPlatformAppHandle NVEventGetPlatformAppHandle();
void NVImeClosed();
extern "C" JavaVM *GetJavaVM();

// defined in the application (OS_AND/ANDMain.cpp)
int32_t NVEventAppInit(int32_t argc, char **argv);
int32_t NVEventAppMain(int32_t argc, char **argv);
