// OSWrapper/OS_AND/ANDDebug.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <android/log.h>
#include "OSWrapper/OS_BASE/OS/OSDebug.h"

void OS_DebugOut(const char *str)
{
    __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "%s", str);
}

void OS_DebugBreak()
{
    __android_log_print(ANDROID_LOG_DEBUG, "OSWrapper", "HALT");
    __builtin_trap();
}
