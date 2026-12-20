// OSWrapper/OS_AND/BUILD/jnilibs/war_utils/war_http.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <android/log.h>
#include <jni.h>
#include <stdlib.h>
#include <string.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_gamepad/war_gamepad.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_utils/war_http.h"

// the original logs __LINE__ (lines 49, 81, 103 and 126 of war_http.cpp): the line is passed explicitly here, so
// the draft's own line numbers don't change the code
#define CHECK_JNI_EXCEPTION(env, line) \
    if (env->ExceptionCheck()) \
    { \
        __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "JNI Exception (line %d):", line); \
        env->ExceptionDescribe(); \
    }

jobject s_warHttp;
jclass s_warHttp_class;
jmethodID s_warHttpGet;
jmethodID s_warHttpPost;
jmethodID s_warHttpGetData;
jmethodID s_warAddLineFeeds;
jmethodID s_warHttp_ctor;

void WarHttpInit(JNIEnv *env)
{
    s_warHttp_class = env->FindClass("com/wardrumstudios/utils/WarHttp");
    s_warHttp_class = (jclass)env->NewGlobalRef(s_warHttp_class);
    s_warHttp_ctor = env->GetMethodID(s_warHttp_class, "<init>", "(Lcom/wardrumstudios/utils/WarBase;)V");
    s_warHttpGet = env->GetMethodID(s_warHttp_class, "HttpGet", "(Ljava/lang/String;)Ljava/lang/String;");
    s_warHttpPost = env->GetMethodID(s_warHttp_class, "HttpPost", "(Ljava/lang/String;)Ljava/lang/String;");
    s_warHttpGetData = env->GetMethodID(s_warHttp_class, "HttpGetData", "(Ljava/lang/String;)[B");
    s_warAddLineFeeds = env->GetMethodID(s_warHttp_class, "AddHttpGetLineFeeds", "(Z)V");
}

void WarHttp_EnsureInitialized()
{
    if (s_warHttp == NULL)
    {
        JNIEnv *env = NVThreadGetCurrentJNIEnv();
        s_warHttp = env->NewObject(s_warHttp_class, s_warHttp_ctor, GetThiz());
        s_warHttp = env->NewGlobalRef(s_warHttp);
        CHECK_JNI_EXCEPTION(env, 49)
    }
}

void War_AddHttpGetLineFeeds(bool value)
{
    WarHttp_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    env->CallVoidMethod(s_warHttp, s_warAddLineFeeds, value);
}

const char *War_HttpPost(const char *url)
{
    WarHttp_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring urlString = env->NewStringUTF(url);
    jstring str = (jstring)env->CallObjectMethod(s_warHttp, s_warHttpPost, urlString);
    env->DeleteLocalRef(urlString);
    const char *stringData = env->GetStringUTFChars(str, NULL);
    int len = strlen(stringData);
    // an int length (the DWARF's local): malloc gets it sign-extended on arm64
    char *buffer = (char *)malloc(len + 1);
    strcpy(buffer, stringData);
    env->ReleaseStringUTFChars(str, stringData);
    CHECK_JNI_EXCEPTION(env, 81)
    return buffer;
}

const char *War_HttpGet(const char *url)
{
    WarHttp_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring urlString = env->NewStringUTF(url);
    jstring str = (jstring)env->CallObjectMethod(s_warHttp, s_warHttpGet, urlString);
    env->DeleteLocalRef(urlString);
    const char *stringData = env->GetStringUTFChars(str, NULL);
    int len = strlen(stringData);
    // an int length (the DWARF's local): malloc gets it sign-extended on arm64
    char *buffer = (char *)malloc(len + 1);
    strcpy(buffer, stringData);
    env->ReleaseStringUTFChars(str, stringData);
    CHECK_JNI_EXCEPTION(env, 103)
    return buffer;
}

unsigned int War_HttpGetData(const char *url, char **intoData)
{
    WarHttp_EnsureInitialized();
    JNIEnv *env = NVThreadGetCurrentJNIEnv();
    jstring urlString = env->NewStringUTF(url);
    jbyteArray byteArray = (jbyteArray)env->CallObjectMethod(s_warHttp, s_warHttpGetData, urlString);
    env->DeleteLocalRef(urlString);
    int len = 0;
    if (byteArray)
    {
        len = env->GetArrayLength(byteArray);
        jbyte *bytes = env->GetByteArrayElements(byteArray, NULL);
        *intoData = (char *)malloc(len);
        memcpy(*intoData, bytes, len);
        env->ReleaseByteArrayElements(byteArray, bytes, JNI_ABORT);
    }
    CHECK_JNI_EXCEPTION(env, 126)
    return len;
}
