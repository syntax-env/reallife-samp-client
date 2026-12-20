// Native iOS counterpart of Code/Android/OSWrapperInt.cpp.
// Reuses the POSIX OSWrapper files + ANDPointing.cpp (native 2-finger touch + SampHook_OnTouchEvent)
// and swaps the Android JNI/EGL layer for IOSBridge.cpp + IOSApp.mm (UIKit + EAGL + WKWebView).

#include "../../../src/OSWrapper/OS_AND/ANDDebug.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDFile.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDGamepad.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDLanguage.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDMain.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDMovie.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDPointing.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDSystem.cpp"

// Apple/Darwin shims for ANDThread.cpp (Linux gettid / sched_*affinity / 2-arg pthread_setname_np)
#include <pthread.h>
#ifndef __NR_sched_getaffinity
#define __NR_sched_getaffinity 0
#endif
#ifndef __NR_sched_setaffinity
#define __NR_sched_setaffinity 0
#endif
static inline pid_t gtasa_ios_gettid() { return (pid_t)pthread_mach_thread_np(pthread_self()); }
static inline long gtasa_ios_syscall_stub(int, ...) { return -1; }
static inline int gtasa_ios_pthread_setname_np(pthread_t t, const char *name)
{
    if (name && pthread_equal(t, pthread_self()))
        return pthread_setname_np(name);
    return 0;
}
#define gettid gtasa_ios_gettid
#define syscall gtasa_ios_syscall_stub
#define pthread_setname_np gtasa_ios_pthread_setname_np
#include "../../../src/OSWrapper/OS_AND/ANDThread.cpp"
#undef pthread_setname_np
#undef syscall
#undef gettid

#include "../../../src/OSWrapper/OS_AND/ANDTiming.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBZipFile.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBInput.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBStringUtils.cpp"
#include "../../../src/OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.cpp"
#include "IOSBridge.cpp"
