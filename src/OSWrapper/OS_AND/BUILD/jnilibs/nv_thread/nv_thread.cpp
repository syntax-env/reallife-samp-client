// OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see
// its first comment). NVIDIA's helper from the Tegra samples pack (SDK v10.10; third-party, not counted), decompiled
// from the binary rather than taken from thirdparty/ like the other helpers: the pack's nv_thread.c is C, and War
// Drum rewrote it as C++ (JNI calls through env->, the "OSWrapper" log tag) and added thread naming in
// NVThreadSpawnProc. __sleep is the pack's, verbatim.
#include <android/log.h>
#include <jni.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"

static JavaVM *s_vm = NULL;
static pthread_key_t s_jniEnvKey = 0;

void NVThreadInit(JavaVM *vm)
{
    s_vm = vm;
}

// The calling thread's JNIEnv: attached to the JVM on first use, then kept in the thread's s_jniEnvKey slot
JNIEnv *NVThreadGetCurrentJNIEnv()
{
    JNIEnv *env = NULL;
    if (s_jniEnvKey)
    {
        env = (JNIEnv *)pthread_getspecific(s_jniEnvKey);
    }
    else
    {
        pthread_key_create(&s_jniEnvKey, NULL);
    }

    if (!env)
    {
        if (!s_vm)
        {
            __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "Error - could not find JVM!");
            return NULL;
        }

        int error = s_vm->AttachCurrentThread(&env, NULL);
        __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "AttachCurrentThread: %d, 0x%p", error, env);
        if (error || !env)
        {
            __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "Error - could not attach thread to JVM!");
            return NULL;
        }
        pthread_setspecific(s_jniEnvKey, env);
    }
    return env;
}

typedef struct NVThreadInitStruct
{
    void *m_arg;
    void *(*m_startRoutine)(void *);
    char name[32];
} NVThreadInitStruct;

// A spawned thread's start: attaches it to the JVM, names its Java thread (Thread.currentThread().setName), runs it
// and detaches it
static void *NVThreadSpawnProc(void *arg)
{
    NVThreadInitStruct *init = (NVThreadInitStruct *)arg;
    void *(*start_routine)(void *) = init->m_startRoutine;
    void *data = init->m_arg;
    void *ret;

    NVThreadGetCurrentJNIEnv();

    if (init->name[0])
    {
        JNIEnv *env = (JNIEnv *)pthread_getspecific(s_jniEnvKey);
        jclass cls = env->FindClass("java/lang/Thread");
        jmethodID method1 = env->GetStaticMethodID(cls, "currentThread", "()Ljava/lang/Thread;");
        jmethodID method2 = env->GetMethodID(cls, "setName", "(Ljava/lang/String;)V");
        jobject thread = env->CallStaticObjectMethod(cls, method1);
        jstring nameString = env->NewStringUTF(init->name);
        env->CallVoidMethod(thread, method2, nameString);
        env->DeleteLocalRef(nameString);
    }

    free(arg);

    ret = start_routine(data);

    if (s_vm)
        s_vm->DetachCurrentThread();

    return ret;
}

int NVThreadSpawnJNIThread(pthread_t *thread, const pthread_attr_t *attr, const char *name,
                           void *(*start_routine)(void *), void *arg)
{
    if (!start_routine)
        return -1;

    NVThreadInitStruct *initData = (NVThreadInitStruct *)malloc(sizeof(NVThreadInitStruct));
    initData->m_startRoutine = start_routine;
    initData->m_arg = arg;
    strncpy(initData->name, name, 31);  // original bug: name[31] is never set, so a long name isn't terminated

    int err = pthread_create(thread, attr, NVThreadSpawnProc, initData);
    if (err)
        free(initData);
    return err;
}

inline int __sleep(const struct timespec *req, struct timespec *rem)
{
    int ret = 1;
    int i;
    static const int sleepTries = 2;

    struct timespec req_tmp = {0}, rem_tmp = {0};

    rem_tmp = *req;
    for (i = 0; i < sleepTries; ++i)
    {
        req_tmp = rem_tmp;
        int ret = nanosleep(&req_tmp, &rem_tmp);  // original bug (the pack's): hides the outer ret, so 1 is returned
        if (ret == 0)
        {
            ret = 0;
            break;
        }
    }
    if (rem)
        *rem = rem_tmp;
    return ret;
}

int NVThreadSleep(unsigned long millisec)
{
    struct timespec req = {0}, rem = {0};
    time_t sec = (int)(millisec / 1000);
    millisec = millisec - (sec * 1000);
    req.tv_sec = sec;
    req.tv_nsec = millisec * 1000000L;
    return __sleep(&req, &rem);
}
