// OSWrapper/OS_AND/BUILD/jnilibs/immersion/TouchSenseImm.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <android/log.h>
#include <errno.h>
#include <jni.h>
#include <pthread.h>
#include <stddef.h>
#include <sys/time.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/immersion/TouchSenseImm.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_event/nv_event.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"

// names ours, not the original's (unconfirmed)
// The effect priorities a new TouchSense starts with, and its delay before a delayed effect plays (ms)
#define TOUCHSENSE_DEFAULT_PRIORITY 100
#define TOUCHSENSE_DEFAULT_DELAY_MS 100
// The priority a delayed effect plays at once its delay is up
#define TOUCHSENSE_DELAYED_PRIORITY 20

bool UseTouchSense = true;
TouchSense *g_touchSense;
pthread_t g_thread;
pthread_mutex_t g_accessMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t g_cond = PTHREAD_COND_INITIALIZER;
jobject context;
JavaVM *vm;
JNIEnv *e;
int initializedTouchsense;

extern "C" jint Java_com_rockstargames_bully_bully_initTouchSense(JNIEnv *env, jobject ref, jobject c)
{
    if (initializedTouchsense)
        return 1;
    initializedTouchsense = 1;
    e = NVThreadGetCurrentJNIEnv();
    int rs = env->GetJavaVM(&vm);
    if (!c || rs != 0)
    {
        vm = NULL;
        return -1;
    }
    context = c;
    TouchSense::instance();
    return 0;
}

TouchSense *TouchSense::instance()
{
    if (!g_touchSense)
        g_touchSense = new TouchSense();
    return g_touchSense;
}

void TouchSense::deleteInstance()
{
    if (g_touchSense)
        delete g_touchSense;
    g_touchSense = NULL;
}

void *TouchSense::threadFunc(void *t)
{
    TouchSense *ts = (TouchSense *)t;
    ts->run();
    return NULL;
}

TouchSense::TouchSense()
{
    m_hapticsLevel = 2;
    m_ivtLoaded = false;
    m_currentEffectPriority = TOUCHSENSE_DEFAULT_PRIORITY;
    m_continuousEffectPriority = TOUCHSENSE_DEFAULT_PRIORITY;
    m_delayedEffect = -1;
    m_delayedBuiltinEffect = -1;
    m_delayLength = TOUCHSENSE_DEFAULT_DELAY_MS;
    m_stopThread = false;
    m_ivtBytes = NULL;
    m_currentEffect = -1;
    m_continuousEffect = -1;
    if (UseTouchSense)
    {
        JNIEnv *jniEnv = NVThreadGetCurrentJNIEnv();
        jobject activity = NVEventGetPlatformAppHandle();
        VibeStatus st = ImmVibeInitialize2(0, GetJavaVM(), activity);
        if (st < 0)
        {
            __android_log_print(ANDROID_LOG_ERROR, "TouchSense-GTA3", "FAILED TO INITIALIZE TOUCHSENSE!");
            m_hapticsLevel = 0;
            return;
        }
        st = ImmVibeOpenDevice(0, &m_deviceHandle);
        if (st < 0)
        {
            __android_log_print(ANDROID_LOG_ERROR, "TouchSense-GTA3", "FAILED TO OPEN TOUCHSENSE DEVICE!");
            m_hapticsLevel = 0;
            ImmVibeTerminate();
            return;
        }
        if (NVThreadSpawnJNIThread(&g_thread, NULL, "Touchsense", threadFunc, this) != 0)
        {
            m_hapticsLevel = 0;
            ImmVibeCloseDevice(m_deviceHandle);
            ImmVibeTerminate();
        }
    }
}

TouchSense::~TouchSense()
{
    if (UseTouchSense)
    {
        pthread_mutex_lock(&g_accessMutex);
        m_stopThread = true;
        pthread_cond_signal(&g_cond);
        pthread_mutex_unlock(&g_accessMutex);
        pthread_join(g_thread, NULL);
        if (m_ivtBytes)
            delete[] m_ivtBytes;
        ImmVibeCloseDevice(m_deviceHandle);
        ImmVibeTerminate();
    }
}

bool TouchSense::setIVTFile(const char *filename)
{
    if (!UseTouchSense)
        return true;
    NvFile *file = NvFOpen("GTA3/data/", filename, false, true);
    if (!file)
    {
        __android_log_print(ANDROID_LOG_ERROR, "TouchSense-GTA3", "Failed to open IVT file \"%s\"!", filename);
        return false;
    }
    m_ivtLoaded = false;
    int size = NvFSize(file);
    if (m_ivtBytes)
        delete[] m_ivtBytes;
    m_ivtBytes = new char[size];
    int rv = NvFRead(m_ivtBytes, 1, size, file);
    if (rv != size)
    {
        __android_log_print(ANDROID_LOG_ERROR, "TouchSense-GTA3", "Failed to read IVT data from \"%s\"!", filename);
        if (m_ivtBytes)
            delete[] m_ivtBytes;
        m_ivtBytes = NULL;
        return false;
    }
    m_ivtLoaded = true;
    return true;  // original bug: the file is never closed (no NvFClose, on either path)
}

bool TouchSense::playEffect(int level, int effectIndex, int delay, int priority)
{
    if (!UseTouchSense)
        return true;
    if (m_hapticsLevel < level)
        return false;
    pthread_mutex_lock(&g_accessMutex);
    m_delayedEffect = effectIndex;
    m_delayedBuiltinEffect = -1;
    m_delayLength = delay;
    pthread_cond_signal(&g_cond);
    pthread_mutex_unlock(&g_accessMutex);
    return true;
}

// The delayed IVT effect is never played: this only reports whether haptics are on
bool TouchSense::playEffectInternal(int effectIndex, int priority)
{
    return hapticsEnabled();
}

bool TouchSense::playEffect(int level, const char *effectName, int delay, int priority)
{
    if (!UseTouchSense)
        return true;
    if (getHapticsLevel() < level)
        return false;
    int index = getEffectIndexFromName(effectName);
    if (index >= 0)
    {
        // original bug: passes the effect index as the level and shifts the other arguments
        bool rv = playEffect(index, delay, priority, level);
        return rv;
    }
    return false;
}

int TouchSense::getEffectIndexFromName(const char *effectName)
{
    if (!UseTouchSense)
        return true;  // effect 1 (the original's)
    if (!m_ivtLoaded)
        setIVTFile("gta3.ivt");
    int index = -1;
    ImmVibeGetIVTEffectIndexFromName((VibeUInt8 *)m_ivtBytes, effectName, &index);
    return index;
}

bool TouchSense::startContinuousBuiltinEffect(int level, int effectIndex, int delay, int priority)
{
    VibeStatus st = -4;  // unused: the value is the DWARF's (VIBE_E_FAIL in ImmVibe's SDK, unconfirmed)
    if (!UseTouchSense)
        return true;
    if (getHapticsLevel() < level)
        return false;
    if (m_continuousEffect != -1)
    {
        VibeInt32 state;
        ImmVibeGetEffectState(m_deviceHandle, m_continuousEffect, &state);
        if (state == VIBE_EFFECT_STATE_PLAYING)
        {
            if (m_continuousEffectPriority <= priority)
                return false;
            ImmVibeStopPlayingEffect(m_deviceHandle, m_continuousEffect);
        }
        m_continuousEffect = -1;
    }
    ImmVibePlayUHLEffect(m_deviceHandle, effectIndex, &m_continuousEffect);
    m_continuousEffectPriority = priority;
    return true;
}

void TouchSense::stopContinuousEffect()
{
    VibeStatus st = -4;  // unused: the value is the DWARF's (VIBE_E_FAIL in ImmVibe's SDK, unconfirmed)
    if (UseTouchSense && m_continuousEffect != -1)
    {
        ImmVibeStopPlayingEffect(m_deviceHandle, m_continuousEffect);
        m_continuousEffect = -1;
    }
}

bool TouchSense::playBuiltinEffect(int level, int effectIndex, int delay, int priority)
{
    if (!UseTouchSense)
        return true;
    if (getHapticsLevel() < level)
        return false;
    if (m_delayedBuiltinEffect != -1)
        return false;
    pthread_mutex_lock(&g_accessMutex);
    m_delayedEffect = -1;
    m_delayedBuiltinEffect = effectIndex;
    m_delayLength = delay;
    pthread_cond_signal(&g_cond);
    pthread_mutex_unlock(&g_accessMutex);
    return true;
}

bool TouchSense::playBuiltinEffectInternal(int effectIndex, int priority)
{
    VibeStatus st = -4;  // unused: the value is the DWARF's (VIBE_E_FAIL in ImmVibe's SDK, unconfirmed)
    if (!UseTouchSense)
        return true;
    if (!hapticsEnabled())
        return false;
    if (m_currentEffect != -1)
    {
        VibeInt32 state;
        ImmVibeGetEffectState(m_deviceHandle, m_currentEffect, &state);
        if (state == VIBE_EFFECT_STATE_PLAYING)
        {
            if (m_currentEffectPriority < priority)
                return false;
            ImmVibeStopPlayingEffect(m_deviceHandle, m_currentEffect);
        }
        m_currentEffect = -1;
    }
    ImmVibePlayUHLEffect(m_deviceHandle, effectIndex, &m_currentEffect);
    m_currentEffectPriority = priority;
    return true;
}

void TouchSense::stopAllEffects()
{
    VibeStatus st = -4;  // unused: the value is the DWARF's (VIBE_E_FAIL in ImmVibe's SDK, unconfirmed)
    if (!UseTouchSense || !hapticsEnabled())
        return;
    stopContinuousEffect();
    if (m_currentEffect != -1)
    {
        VibeInt32 state;
        ImmVibeGetEffectState(m_deviceHandle, m_currentEffect, &state);
        if (state == VIBE_EFFECT_STATE_PLAYING)
            ImmVibeStopPlayingEffect(m_deviceHandle, m_currentEffect);
        m_currentEffect = -1;
    }
}

void TouchSense::setHapticsLevel(int level)
{
    m_hapticsLevel = level;
}

bool TouchSense::hapticsEnabled()
{
    return m_hapticsLevel > 0;
}

int TouchSense::getHapticsLevel()
{
    return m_hapticsLevel;
}

void TouchSense::run()
{
    struct timespec time;
    struct timeval tv;
    if (!UseTouchSense)
        return;
    pthread_mutex_lock(&g_accessMutex);
    // The haptics thread: it sleeps until playEffect or playBuiltinEffect signals g_cond, then waits the request's
    // m_delayLength milliseconds (starting over whenever another signal comes first, rv == 0) and plays the delayed
    // effect when the wait times out. A wake-up with no delayed effect (the destructor's) ends the thread.
    // The paths that only store to fields other than m_stopThread (no delayed effect left, m_delayedEffect played)
    // go back to waiting without testing it again: GVN knows it's still false there (#806)
    while (!m_stopThread)
    {
        pthread_cond_wait(&g_cond, &g_accessMutex);
        if (m_delayedEffect >= 0 || m_delayedBuiltinEffect >= 0)
        {
            int rv;
            do
            {
                gettimeofday(&tv, NULL);
                time.tv_sec = tv.tv_sec;
                time.tv_nsec = tv.tv_usec * 1000 + m_delayLength * 1000000;
                if (time.tv_nsec >= 1000000000)
                {
                    time.tv_sec++;
                    time.tv_nsec -= 1000000000;
                }
                rv = pthread_cond_timedwait(&g_cond, &g_accessMutex, &time);
            } while (rv == 0);
            if (m_stopThread)
                break;
            if (rv == ETIMEDOUT)
            {
                if (m_delayedEffect >= 0)
                {
                    playEffectInternal(m_delayedEffect, TOUCHSENSE_DELAYED_PRIORITY);
                    m_delayedEffect = -1;
                }
                else if (m_delayedBuiltinEffect >= 0)
                {
                    playBuiltinEffectInternal(m_delayedBuiltinEffect, TOUCHSENSE_DELAYED_PRIORITY);
                    m_delayedBuiltinEffect = -1;
                }
            }
            else
            {
                __android_log_print(ANDROID_LOG_ERROR, "TouchSense-GTA3", "pthread_cond_timedwait error %d", rv);
                m_stopThread = true;
            }
        }
        else
            m_stopThread = true;
    }
    __android_log_print(ANDROID_LOG_DEBUG, "TouchSense-GTA3", "haptics thread exiting");
    pthread_mutex_unlock(&g_accessMutex);
}

extern "C" jint Java_com_wardrumstudios_utils_WarMedia_setTouchSenseFilepath(JNIEnv *env, jobject clazz,
                                                                             jstring filepath)
{
    return 0;
}
