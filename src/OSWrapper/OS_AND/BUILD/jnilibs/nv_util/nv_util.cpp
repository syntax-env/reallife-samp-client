// OSWrapper/OS_AND/BUILD/jnilibs/nv_util/nv_util.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <android/log.h>
#include <jni.h>
#include <string.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_util/nv_util.h"

static jmethodID g_hasAppLocalValue;
static jmethodID g_getAppLocalValue;
static jmethodID g_setAppLocalValue;
static jmethodID g_getParameter;
static jobject g_globalThiz;

char StorageRootBuffer[512];
char StorageBaseRootBuffer[512];

void NvUtilInit()
{
    JNIEnv *jniEnv = NVThreadGetCurrentJNIEnv();
    jclass k = jniEnv->FindClass("com/nvidia/devtech/NvUtil");
    g_hasAppLocalValue = jniEnv->GetMethodID(k, "hasAppLocalValue", "(Ljava/lang/String;)Z");
    g_getAppLocalValue = jniEnv->GetMethodID(k, "getAppLocalValue", "(Ljava/lang/String;)Ljava/lang/String;");
    g_setAppLocalValue = jniEnv->GetMethodID(k, "setAppLocalValue", "(Ljava/lang/String;Ljava/lang/String;)V");
    g_getParameter = jniEnv->GetMethodID(k, "getParameter", "(Ljava/lang/String;)Ljava/lang/String;");
    jmethodID getInstance = jniEnv->GetStaticMethodID(k, "getInstance", "()Lcom/nvidia/devtech/NvUtil;");
    g_globalThiz = jniEnv->CallStaticObjectMethod(k, getInstance);
    NvUtilGetLocalAppValue(StorageRootBuffer, 512, "STORAGE_ROOT");
    NvUtilGetLocalAppValue(StorageBaseRootBuffer, 512, "STORAGE_ROOT_BASE");
    __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "Storage root is %s", StorageRootBuffer);
}

static void NvUtilGetStringValue(jmethodID method, char *buffer, int bufferLength, const char *name)
{
    JNIEnv *jniEnv = NVThreadGetCurrentJNIEnv();
    jstring nameJava = jniEnv->NewStringUTF(name);
    jstring valueJava = (jstring)jniEnv->CallObjectMethod(g_globalThiz, method, nameJava);
    int len = 0;
    if (valueJava)
    {
        const char *string = jniEnv->GetStringUTFChars(valueJava, NULL);
        len = strlen(string);
        if (len >= bufferLength)
            len = bufferLength - 1;
        strncpy(buffer, string, len);
        jniEnv->ReleaseStringUTFChars(valueJava, string);
    }
    buffer[len] = '\0';
}

void NvUtilGetLocalAppValue(char *buffer, int bufferLength, const char *name)
{
    NvUtilGetStringValue(g_getAppLocalValue, buffer, bufferLength, name);
}

bool NvUtilHasLocalAppValue(const char *name)
{
    JNIEnv *jniEnv = NVThreadGetCurrentJNIEnv();
    jstring nameJava = jniEnv->NewStringUTF(name);
    jboolean hasIt = jniEnv->CallBooleanMethod(g_globalThiz, g_hasAppLocalValue, nameJava);
    return hasIt == JNI_TRUE;
}

void NvUtilSetLocalAppValue(const char *name, const char *value)
{
    JNIEnv *jniEnv = NVThreadGetCurrentJNIEnv();
    jstring nameJava = jniEnv->NewStringUTF(name);
    jstring valueJava = jniEnv->NewStringUTF(value);
    jniEnv->CallVoidMethod(g_globalThiz, g_setAppLocalValue, nameJava, valueJava);
}

void NvUtilGetParameter(char *buffer, int bufferLength, const char *parameter)
{
    NvUtilGetStringValue(g_getParameter, buffer, bufferLength, parameter);
}
