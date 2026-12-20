// OSWrapper/OS_AND/ANDKeyboard.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <jni.h>
#include <string.h>
#include "OSWrapper/OS_BASE/OS/OSEvent.h"
#include "OSWrapper/OS_BASE/OS/OSGamepad.h"
#include "OSWrapper/OS_BASE/OS/OSKeyboard.h"
#include "OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_event/nv_event.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_gamepad/war_gamepad.h"

// defined in ANDGamepad.cpp (no OS wrapper header declares it)
bool OS_GamepadIsConnected(unsigned int padId, OSGamepadType *setType);

jmethodID s_ShowKeyboard;
jmethodID s_IsKeyboardShown;
jclass WarKeyboard_class;

void WarKeyboardInit(JNIEnv *env)
{
    WarKeyboard_class = env->FindClass("com/wardrumstudios/utils/WarMedia");
    s_ShowKeyboard = env->GetMethodID(WarKeyboard_class, "ShowKeyboard", "(I)V");
    s_IsKeyboardShown = env->GetMethodID(WarKeyboard_class, "IsKeyboardShown", "()Z");
}

OSKeyboardKey NVtoKK[255];
unsigned char KKDown[KK_MAX];
char KKtoChar[KK_MAX];
char KKtoShiftedChar[KK_MAX];

// The macros are a guess (the DWARF has a local CurrentKey, line 60): one line per key, in OSKeyboardKey order
#define ADDKEY(nvKey, kkKey, ch, shiftedCh) \
    CurrentKey = kkKey; \
    NVtoKK[nvKey] = (OSKeyboardKey)CurrentKey; \
    KKtoChar[CurrentKey] = ch; \
    KKtoShiftedChar[CurrentKey] = shiftedCh
#define ADDCHAR(kkKey, ch, shiftedCh) \
    CurrentKey = kkKey; \
    KKtoChar[CurrentKey] = ch; \
    KKtoShiftedChar[CurrentKey] = shiftedCh

void AND_KeyboardInitialize()
{
    for (int i = 0; i < 255; i++)
        NVtoKK[i] = KK_MAX;

    memset(KKDown, 0, sizeof(KKDown));

    unsigned int CurrentKey;

    ADDKEY(NV_KEYCODE_BACK, KK_ESCAPE, 0, 0);
    ADDKEY(NV_KEYCODE_MENU, KK_F1, 0, 0);
    ADDKEY(NV_KEYCODE_ENDCALL, KK_F2, 0, 0);
    ADDKEY(NV_KEYCODE_NUM, KK_F3, 0, 0);
    ADDCHAR(KK_F4, 0, 0);
    ADDCHAR(KK_F5, 0, 0);
    ADDCHAR(KK_F6, 0, 0);
    ADDCHAR(KK_F7, 0, 0);
    ADDCHAR(KK_F8, 0, 0);
    ADDCHAR(KK_F9, 0, 0);
    ADDCHAR(KK_F10, 0, 0);
    ADDCHAR(KK_F11, 0, 0);
    ADDCHAR(KK_F12, 0, 0);
    ADDKEY(NV_KEYCODE_GRAVE, KK_TILDE, '`', '~');
    ADDKEY(NV_KEYCODE_0, KK_0, '0', ')');
    ADDKEY(NV_KEYCODE_1, KK_1, '1', '!');
    ADDKEY(NV_KEYCODE_2, KK_2, '2', '@');
    ADDKEY(NV_KEYCODE_3, KK_3, '3', '#');
    ADDKEY(NV_KEYCODE_4, KK_4, '4', '$');
    ADDKEY(NV_KEYCODE_5, KK_5, '5', '%');
    ADDKEY(NV_KEYCODE_6, KK_6, '6', '^');
    ADDKEY(NV_KEYCODE_7, KK_7, '7', '&');
    ADDKEY(NV_KEYCODE_8, KK_8, '8', '*');
    ADDKEY(NV_KEYCODE_9, KK_9, '9', '(');
    ADDKEY(NV_KEYCODE_MINUS, KK_MINUS, '-', '_');
    ADDKEY(NV_KEYCODE_EQUALS, KK_EQUALS, '=', '+');
    ADDKEY(NV_KEYCODE_DEL, KK_BACKSPACE, 0, 0);
    ADDKEY(NV_KEYCODE_TAB, KK_TAB, '\t', '\t');
    ADDKEY(NV_KEYCODE_Q, KK_Q, 'q', 'Q');
    ADDKEY(NV_KEYCODE_W, KK_W, 'w', 'W');
    ADDKEY(NV_KEYCODE_E, KK_E, 'e', 'E');
    ADDKEY(NV_KEYCODE_R, KK_R, 'r', 'R');
    ADDKEY(NV_KEYCODE_T, KK_T, 't', 'T');
    ADDKEY(NV_KEYCODE_Y, KK_Y, 'y', 'Y');
    ADDKEY(NV_KEYCODE_U, KK_U, 'u', 'U');
    ADDKEY(NV_KEYCODE_I, KK_I, 'i', 'I');
    ADDKEY(NV_KEYCODE_O, KK_O, 'o', 'O');
    ADDKEY(NV_KEYCODE_P, KK_P, 'p', 'P');
    ADDKEY(NV_KEYCODE_LEFT_BRACKET, KK_LEFTBRACKET, '[', '{');
    ADDKEY(NV_KEYCODE_RIGHT_BRACKET, KK_RIGHTBRACKET, ']', '}');
    ADDKEY(NV_KEYCODE_BACKSLASH, KK_BACKSLASH, '\\', '|');
    ADDCHAR(KK_CAPSLOCK, 0, 0);
    ADDKEY(NV_KEYCODE_A, KK_A, 'a', 'A');
    ADDKEY(NV_KEYCODE_S, KK_S, 's', 'S');
    ADDKEY(NV_KEYCODE_D, KK_D, 'd', 'D');
    ADDKEY(NV_KEYCODE_F, KK_F, 'f', 'F');
    ADDKEY(NV_KEYCODE_G, KK_G, 'g', 'G');
    ADDKEY(NV_KEYCODE_H, KK_H, 'h', 'H');
    ADDKEY(NV_KEYCODE_J, KK_J, 'j', 'J');
    ADDKEY(NV_KEYCODE_K, KK_K, 'k', 'K');
    ADDKEY(NV_KEYCODE_L, KK_L, 'l', 'L');
    ADDKEY(NV_KEYCODE_SEMICOLON, KK_SEMICOLON, ';', ':');
    ADDKEY(NV_KEYCODE_APOSTROPHE, KK_APOSTROPHE, '\'', '"');
    ADDKEY(NV_KEYCODE_ENTER, KK_ENTER, '\r', '\r');
    ADDKEY(NV_KEYCODE_SHIFT_LEFT, KK_LEFTSHIFT, 0, 0);
    ADDKEY(NV_KEYCODE_Z, KK_Z, 'z', 'Z');
    ADDKEY(NV_KEYCODE_X, KK_X, 'x', 'X');
    ADDKEY(NV_KEYCODE_C, KK_C, 'c', 'C');
    ADDKEY(NV_KEYCODE_V, KK_V, 'v', 'V');
    ADDKEY(NV_KEYCODE_B, KK_B, 'b', 'B');
    ADDKEY(NV_KEYCODE_N, KK_N, 'n', 'N');
    ADDKEY(NV_KEYCODE_M, KK_M, 'm', 'M');
    ADDKEY(NV_KEYCODE_COMMA, KK_COMMA, ',', '<');
    ADDKEY(NV_KEYCODE_PERIOD, KK_PERIOD, '.', '>');
    ADDKEY(NV_KEYCODE_SLASH, KK_FORWARDSLASH, '/', '?');
    ADDKEY(NV_KEYCODE_SHIFT_RIGHT, KK_RIGHTSHIFT, 0, 0);
    ADDCHAR(KK_LEFTCONTROL, 0, 0);
    ADDKEY(NV_KEYCODE_ALT_LEFT, KK_LEFTALT, 0, 0);
    ADDKEY(NV_KEYCODE_SPACE, KK_SPACE, ' ', ' ');
    ADDKEY(NV_KEYCODE_ALT_RIGHT, KK_RIGHTALT, 0, 0);
    ADDCHAR(KK_RIGHTCONTROL, 0, 0);
    ADDCHAR(KK_PRINTSCREEN, 0, 0);
    ADDCHAR(KK_PAUSE, 0, 0);
    ADDCHAR(KK_INSERT, 0, 0);
    ADDCHAR(KK_DELETE, 0, 0);
    ADDKEY(NV_KEYCODE_HOME, KK_HOME, 0, 0);
    ADDCHAR(KK_END, 0, 0);
    ADDCHAR(KK_PAGEUP, 0, 0);
    ADDCHAR(KK_PAGEDOWN, 0, 0);
    ADDKEY(NV_KEYCODE_DPAD_UP, KK_ARROWUP, 0, 0);
    ADDKEY(NV_KEYCODE_DPAD_DOWN, KK_ARROWDOWN, 0, 0);
    ADDKEY(NV_KEYCODE_DPAD_LEFT, KK_ARROWLEFT, 0, 0);
    ADDKEY(NV_KEYCODE_DPAD_RIGHT, KK_ARROWRIGHT, 0, 0);
    ADDCHAR(KK_NPDIVIDE, '/', '/');
    ADDKEY(NV_KEYCODE_STAR, KK_NPMULTIPLY, '*', '*');
    ADDCHAR(KK_NPMINUS, '-', '-');
    ADDCHAR(KK_NP7, '7', '7');
    ADDCHAR(KK_NP8, '8', '8');
    ADDCHAR(KK_NP9, '9', '9');
    ADDKEY(NV_KEYCODE_PLUS, KK_PLUS, '+', '+');
    ADDCHAR(KK_NP4, '4', '4');
    ADDCHAR(KK_NP5, '5', '5');
    ADDCHAR(KK_NP6, '6', '6');
    ADDCHAR(KK_NP1, '1', '1');
    ADDCHAR(KK_NP2, '2', '2');
    ADDCHAR(KK_NP3, '3', '3');
    ADDCHAR(KK_NP0, '0', '0');
    ADDCHAR(KK_NPPERIOD, '.', '.');
    ADDKEY(NV_KEYCODE_AT, KK_AT, '@', '@');
    ADDKEY(NV_KEYCODE_BACKSPACE, KK_BACKSPACE1, 26, 26);
}

// setUpper is the key event's meta state: any modifier (but -1) picks the shifted character
unsigned int AND_KeyboardGetChar(OSKeyboardKey key, int setUpper)
{
    unsigned int ret = 0;
    bool keyToUpper = false;  // never set: the DWARF keeps it as a constant 0

    if (setUpper != 0 && setUpper != -1)
        ret = KKtoShiftedChar[key];
    else if (key == KK_BACKSPACE)
        ret = KK_BACKSPACE;
    else
        ret = KKtoChar[key];
    return ret;
}

void AND_KeyboardEvent(bool pressed, int keyCode, int metaState, bool forceHandle)
{
    OSKeyboardKey key = NVtoKK[keyCode];
    // An Xperia Play's slide-out pad sends its buttons as key events too: those are the gamepad's
    OSGamepadType type;
    if (!forceHandle && OS_GamepadIsConnected(0, &type) && type == OSGT_XperiaPlay)
        return;
    if (keyCode == NV_KEYCODE_CAPS_LOCK && !pressed)
    {
        OS_KeyboardEventInfo info;
        info.key = KK_CAPSLOCK;
        info.keyChar = 0;
        LIB_InputEvent(OSET_KeyboardUp, &info);
        LIB_InputEvent(OSET_KeyboardDown, &info);
        LIB_InputEvent(OSET_KeyboardUp, &info);
    }
    if (key != KK_MAX)
    {
        OS_KeyboardEventInfo info;
        info.key = key;
        info.keyChar = AND_KeyboardGetChar(key, metaState);
        KKDown[key] = pressed ? 1 : 0;
        LIB_InputEvent(pressed ? OSET_KeyboardDown : OSET_KeyboardUp, &info);
    }
}

static int KeyboardWasVisible;

void OS_KeyboardRequest(int show)
{
    int isShown = OS_KeyboardIsSoftVisible();
    if (isShown == show)
        return;
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(GetThiz(), s_ShowKeyboard, show);
    KeyboardWasVisible = isShown;
    {
        OS_KeyboardSoftEventInfo info;
        info.visible = isShown;  // the state before the request
        OS_ApplicationEvent(OSET_KeyboardSoft, &info);
    }
}

bool OS_KeyboardIsSoftVisible()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    int ret = env->CallBooleanMethod(GetThiz(), s_IsKeyboardShown);
    if (!ret && KeyboardWasVisible)
    {
        OS_KeyboardSoftEventInfo info;
        info.visible = ret;
        OS_ApplicationEvent(OSET_KeyboardSoft, &info);
    }
    KeyboardWasVisible = ret;
    return ret;
}

void AND_KeyboardSoftClosed()
{
    KeyboardWasVisible = 0;
    OS_KeyboardSoftEventInfo info;
    info.visible = 0;
    OS_ApplicationEvent(OSET_KeyboardSoft, &info);
}
