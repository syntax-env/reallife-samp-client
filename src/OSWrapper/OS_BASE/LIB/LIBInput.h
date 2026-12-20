// Partial: declarations are added as decompiled units need them. The functions are defined in LIBInput.cpp; that
// this header declares them is unconfirmed (it declares no types, so the DWARF doesn't show it).
#pragma once

#include "../OS/OSEvent.h"
#include "../OS/OSKeyboard.h"
#include "../OS/OSPointer.h"

int LIB_PointerGetCoordinates(int deviceIndex, int *x, int *y, float *force);
float LIB_PointerGetWheel(int deviceIndex);
OSPointerState LIB_PointerGetButton(int deviceIndex, int buttonIndex);
OSPointerState LIB_KeyboardState(OSKeyboardKey key);
int LIB_KeyboardIsDown(OSKeyboardKey key);
int LIB_KeyboardPressed(OSKeyboardKey key);
void LIB_InputUpdate(int fromApp);
void LIB_InputEvent(OSEventType type, void *data);
void LIB_PointerSetDoubleClickDelay(float seconds);
int LIB_PointerDoubleClicked(int deviceIndex, int buttonIndex);
void LIB_KeyboardUpdateKey(OSKeyboardKey key);
int LIB_KeyboardComboPressed(OSKeyboardKey key1, OSKeyboardKey key2);
int LIB_KeyboardDoubleTapped(OSKeyboardKey key);
OSPointerState LIB_GamepadState(int gamepad, int gamepadButton);
void LIB_ClearInputNextUpdate();
