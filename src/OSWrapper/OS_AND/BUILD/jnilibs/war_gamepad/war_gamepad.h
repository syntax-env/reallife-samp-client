// Partial: declarations are added as decompiled units need them. The functions are defined in war_gamepad.cpp; the
// header's name is unconfirmed (it declares no types, so the DWARF doesn't show it).
#pragma once

#include <jni.h>

jobject GetThiz();
void WarGamepadInit(JNIEnv *env);
void WarGamepadShutdown();
int WarGamepad_GetGamepadType(int padId);
int WarGamepad_GetGamepadButtons(int padId);
float WarGamepad_GetGamepadAxis(int padId, int axisID);
void WarGamepad_GetGamepadTrack(int padId, int trackId, int *x, int *y);
