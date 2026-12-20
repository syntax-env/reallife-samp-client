// OSWrapper/OS_AND/ANDTiming.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "OSWrapper/OS_BASE/OS/OSTime.h"
#include "OSWrapper/OS_BASE/OS/OSThread.h"

// names ours, not the original's (unconfirmed)
// What OS_TimeAccurate advances by on a bad tv_usec (s), and how often it reaches its (compiled out) print (s)
#define AND_TIME_BAD_USEC_STEP 0.00033
#define AND_TIME_PRINT_INTERVAL 5.0

#ifdef GTASA_WINDOWS
#include <windows.h>
static LARGE_INTEGER g_qpcFreq;
static LARGE_INTEGER g_qpcBase;
#endif

double base_time;
timeval last_tv;

void AND_TimeInitialize()
{
#ifdef GTASA_WINDOWS
    QueryPerformanceFrequency(&g_qpcFreq);
    QueryPerformanceCounter(&g_qpcBase);
#endif
    timeval tv;
    gettimeofday(&tv, NULL);
    base_time = tv.tv_sec + tv.tv_usec / 1000000.0;
}

unsigned int OS_TimeMS()
{
    double curTime = OS_TimeAccurate();
    return curTime * 1000.0;
}

double OS_TimeAccurate()
{
#ifdef GTASA_WINDOWS
    if (g_qpcFreq.QuadPart == 0)
    {
        QueryPerformanceFrequency(&g_qpcFreq);
        QueryPerformanceCounter(&g_qpcBase);
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)(now.QuadPart - g_qpcBase.QuadPart) / (double)g_qpcFreq.QuadPart;
#else
    timeval tv;
    gettimeofday(&tv, NULL);
    double current_time = tv.tv_sec;
    double usec = tv.tv_usec / 1000000.0;
    static double last_current_time = 0;
    // A bad tv_usec: the fraction of the last time returned, plus a third of a millisecond
    if (tv.tv_usec > 1000000 || tv.tv_usec < 0)
    {
        double new_usec = last_current_time - (unsigned int)last_current_time + AND_TIME_BAD_USEC_STEP;
        usec = new_usec;
    }
    current_time += usec;
    last_current_time = current_time;
    static double lastPrint = 0;
    if (current_time - lastPrint > AND_TIME_PRINT_INTERVAL)
    {
        // every 5 seconds (a debug print here is compiled out)
        lastPrint = current_time;
    }
    return current_time - base_time;
#endif
}

void OS_GetDateTime(DateTime *ret)
{
    timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    time_t time = now.tv_sec;
    tm timeInfo;
    localtime_r(&time, &timeInfo);
    ret->day = timeInfo.tm_mday;
    ret->month = timeInfo.tm_mon + 1;
    ret->year = timeInfo.tm_year + 1900;
    ret->hour = timeInfo.tm_hour;
    ret->minute = timeInfo.tm_min;
    ret->second = timeInfo.tm_sec;
    ret->centisecond = timeInfo.tm_sec / 100;  // original bug: always 0 (now.tv_nsec would give them)
}

void OS_ThreadSleep(int uS)
{
#ifdef GTASA_WINDOWS
    if (uS <= 0)
        SwitchToThread();
    else
        Sleep((DWORD)((uS + 999) / 1000));
#else
    usleep(uS);
#endif
}
