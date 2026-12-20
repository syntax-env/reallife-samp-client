// Partial: declarations are added as decompiled units need them (NVIDIA's nv_thread, from the Tegra samples pack;
// docs/third-party.md). Types and names from the DWARF of OSWrapperInt.cpp.
#pragma once

#include <jni.h>
#include <pthread.h>

void NVThreadInit(JavaVM *vm);
JNIEnv *NVThreadGetCurrentJNIEnv();
int NVThreadSpawnJNIThread(pthread_t *thread, const pthread_attr_t *attr, const char *name,
                           void *(*start_routine)(void *), void *arg);
int NVThreadSleep(unsigned long millisec);
