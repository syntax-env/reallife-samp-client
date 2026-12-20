// OSWrapper/OS_AND/BUILD/jnilibs/war_gamepad/war_gamepad.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <android/log.h>
#include <jni.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_event/nv_event.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_gamepad/war_gamepad.h"

jmethodID s_getGamepadType;
jmethodID s_getGamepadButtons;
jmethodID s_getGamepadAxis;
jmethodID s_getGamepadTrack;

jobject GetThiz()
{
    return NVEventGetPlatformAppHandle();
}

jboolean WarGamepad_ProcessTouchpadAsPointer(JNIEnv *env, jobject clazz, jobject viewRoot, jboolean processTouchpad);

void WarGamepadInit(JNIEnv *env)
{
    __android_log_print(ANDROID_LOG_DEBUG, "WarGamepad", "JNI Init");
    jclass WarGamepad_class = env->FindClass("com/wardrumstudios/utils/WarGamepad");
    JNINativeMethod methods[] = {
        {"processTouchpadAsPointer", "(Landroid/view/ViewParent;Z)Z", (void *)WarGamepad_ProcessTouchpadAsPointer},
    };
    env->RegisterNatives(WarGamepad_class, methods, 1);
    s_getGamepadType = env->GetMethodID(WarGamepad_class, "GetGamepadType", "(I)I");
    s_getGamepadButtons = env->GetMethodID(WarGamepad_class, "GetGamepadButtons", "(I)I");
    s_getGamepadAxis = env->GetMethodID(WarGamepad_class, "GetGamepadAxis", "(II)F");
    s_getGamepadTrack = env->GetMethodID(WarGamepad_class, "GetGamepadTrack", "(III)I");
    __android_log_print(ANDROID_LOG_DEBUG, "WarGamepad", "JNI Done Init");
}

void WarGamepadShutdown()
{
}

int WarGamepad_GetGamepadType(int padId)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallIntMethod(GetThiz(), s_getGamepadType, padId);
}

int WarGamepad_GetGamepadButtons(int padId)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallIntMethod(GetThiz(), s_getGamepadButtons, padId);
}

float WarGamepad_GetGamepadAxis(int padId, int axisID)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    return env->CallFloatMethod(GetThiz(), s_getGamepadAxis, padId, axisID);
}

// The touchpad's position: GetGamepadTrack's last argument picks the coordinate (0: x, 1: y)
void WarGamepad_GetGamepadTrack(int padId, int trackId, int *x, int *y)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    *x = env->CallIntMethod(GetThiz(), s_getGamepadTrack, padId, trackId, 0);
    *y = env->CallIntMethod(GetThiz(), s_getGamepadTrack, padId, trackId, 1);
}

jboolean WarGamepad_ProcessTouchpadAsPointer(JNIEnv *env, jobject clazz, jobject viewRoot, jboolean processTouchpad)
{
    jclass viewRootClass = env->FindClass("android/view/ViewRoot");
    if (!viewRootClass)
        return false;
    jmethodID viewRootClassProcessTouchpad = env->GetMethodID(viewRootClass, "setProcessPositionEvents", "(Z)V");
    if (!viewRootClassProcessTouchpad)
    {
        if (env->ExceptionCheck())
        {
            __android_log_print(ANDROID_LOG_DEBUG, "WarGamepad",
                                "%s - GetMethodID( 'setProcessPositionEvents' ) threw exception!",
                                "WarGamepad_ProcessTouchpadAsPointer");
            env->ExceptionClear();
        }
        return false;
    }
    env->CallVoidMethod(viewRoot, viewRootClassProcessTouchpad, processTouchpad);
    if (env->ExceptionCheck())
    {
        __android_log_print(ANDROID_LOG_DEBUG, "WarGamepad", "%s - setProcessPositionEvents() threw exception!",
                            "WarGamepad_ProcessTouchpadAsPointer");
        env->ExceptionClear();
        return false;
    }
    return true;
}
