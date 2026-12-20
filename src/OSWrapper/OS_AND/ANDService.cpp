// OSWrapper/OS_AND/ANDService.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <jni.h>
#include <stdio.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_media/war_media.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_utils/war_http.h"

bool OS_ServiceIsAppInstalled(const char *appName)
{
    return AND_IsAppInstalled(appName);
}

void OS_ServiceOpenLink(const char *link)
{
    AND_OpenLink(link);
}

void OS_ServiceRateApp(const char *appId)
{
    char urlBuff[512];
    snprintf(urlBuff, sizeof(urlBuff), "market://details?id=%s", appId);
    AND_OpenLink(urlBuff);
}

void OS_ServiceUpdateApp(const char *appId)
{
    char urlBuff[512];
    snprintf(urlBuff, sizeof(urlBuff), "market://details?id=%s", appId);
    AND_OpenLink(urlBuff);
}

static bool AdMobInitialized;
static jobject WarService_thiz;
static jobject WarAdMob_thiz;
static jmethodID s_showAdPopup;
static jmethodID s_getAdState;
static jmethodID s_LocalPushNotification;
static jmethodID s_LocalPushNotificationCancel;

void OS_ServiceShowAd()
{
    if (AdMobInitialized)
    {
        JNIEnv *env = NVThreadGetCurrentJNIEnv();
        env->CallVoidMethod(WarAdMob_thiz, s_showAdPopup);
    }
}

int OS_ServiceGetAdState(int adResultType)
{
    if (AdMobInitialized)
    {
        JNIEnv *env = NVThreadGetCurrentJNIEnv();
        return env->CallIntMethod(WarAdMob_thiz, s_getAdState, adResultType);
    }
    return 0;
}

extern "C" void Java_com_wardrumstudios_utils_WarService_jniWarService(JNIEnv *env, jobject clazz)
{
    jclass WarService_class = env->FindClass("com/wardrumstudios/utils/WarService");
    WarService_thiz = env->NewGlobalRef(clazz);
    s_LocalPushNotification =
        env->GetMethodID(WarService_class, "LocalPushNotification", "(ILjava/lang/String;Ljava/lang/String;)V");
    s_LocalPushNotificationCancel = env->GetMethodID(WarService_class, "LocalPushNotificationCancel", "()V");
}

extern "C" void Java_com_wardrumstudios_utils_WarAdMob_jniWarAdMob(JNIEnv *env, jobject clazz)
{
    WarAdMob_thiz = env->NewGlobalRef(clazz);
    jclass WarAdMob_class = env->FindClass("com/wardrumstudios/utils/WarAdMob");
    s_showAdPopup = env->GetMethodID(WarAdMob_class, "ShowAdPopup", "()V");
    s_getAdState = env->GetMethodID(WarAdMob_class, "GetAdState", "(I)I");
    AdMobInitialized = true;
}

void OS_ServiceLocalNotification(int secondsToFire, const char *title, const char *message)
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring jTitle = env->NewStringUTF(title);
    jstring jMessage = env->NewStringUTF(message);
    env->CallVoidMethod(WarService_thiz, s_LocalPushNotification, secondsToFire, jTitle, jMessage);
}

void OS_ServiceLocalNotificationAskPermission()
{
}

void OS_ServiceLocalNotificationCancel()
{
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(WarService_thiz, s_LocalPushNotificationCancel);
}

void OS_ServiceCancelAd()
{
}

const char *OS_HTTPPost(const char *url)
{
    return War_HttpPost(url);
}

const char *OS_HTTPGet(const char *url)
{
    return War_HttpGet(url);
}

unsigned int OS_HTTPGetData(const char *url, char **intoData)
{
    return War_HttpGetData(url, intoData);
}
