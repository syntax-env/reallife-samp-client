#pragma once

#include "CUHL.h"

class TouchSense;

class TouchSense
{
    int m_hapticsLevel;
    bool m_ivtLoaded;
    int m_currentEffectPriority;
    int m_continuousEffectPriority;
    int m_delayedEffect;
    int m_delayedBuiltinEffect;
    int m_delayLength;
    bool m_stopThread;
    char *m_ivtBytes;
    VibeInt32 m_deviceHandle;
    VibeInt32 m_currentEffect;
    VibeInt32 m_continuousEffect;
public:
    static TouchSense *instance();
    static void deleteInstance();
    TouchSense();
    ~TouchSense();
    bool setIVTFile(const char *filename);
    bool playEffect(int level, int effectIndex, int delay, int priority);
    bool playEffect(int level, const char *effectName, int delay, int priority);
    int getEffectIndexFromName(const char *effectName);
    bool playBuiltinEffect(int level, int effectIndex, int delay, int priority);
    bool startContinuousBuiltinEffect(int level, int effectIndex, int delay, int priority);
    void stopContinuousEffect();
    void stopAllEffects();
    void setHapticsLevel(int level);
    bool hapticsEnabled();
    int getHapticsLevel();
private:
    static void *threadFunc(void *t);
    void run();
    bool playBuiltinEffectInternal(int effectIndex, int priority);
    bool playEffectInternal(int effectIndex, int priority);
};

// defined in TouchSenseImm.cpp
extern TouchSense *g_touchSense;
