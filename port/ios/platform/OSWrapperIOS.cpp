// Native iOS counterpart of Code/Android/OSWrapperInt.cpp.
// Reuses the POSIX OSWrapper files + ANDPointing.cpp (unlocked 10-finger multi-touch + SampHook_OnTouchEvent)
// and swaps the Android JNI/EGL layer for IOSBridge.cpp + IOSApp.mm (UIKit + EAGL + WKWebView).

#include "../../../src/OSWrapper/OS_AND/ANDDebug.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDFile.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDGamepad.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDLanguage.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDMain.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDMovie.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDPointing.cpp"
#include "../../../src/OSWrapper/OS_AND/ANDSystem.cpp"

// Apple/Darwin shims for ANDThread.cpp:
// 1. Linux gettid / sched_*affinity / 2-arg pthread_setname_np
// 2. Unnamed POSIX semaphores (sem_init/sem_wait/sem_post return ENOSYS on iOS/Darwin!)
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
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

struct gtasa_ios_sem_t {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int count;
    gtasa_ios_sem_t() : count(0) {}
};

static inline int gtasa_ios_sem_init(gtasa_ios_sem_t *s, int /*pshared*/, unsigned int value)
{
    if (!s) return -1;
    pthread_mutex_init(&s->mutex, NULL);
    pthread_cond_init(&s->cond, NULL);
    s->count = (int)value;
    return 0;
}

static inline int gtasa_ios_sem_destroy(gtasa_ios_sem_t *s)
{
    if (!s) return -1;
    pthread_cond_destroy(&s->cond);
    pthread_mutex_destroy(&s->mutex);
    return 0;
}

static inline int gtasa_ios_sem_post(gtasa_ios_sem_t *s)
{
    if (!s) return -1;
    pthread_mutex_lock(&s->mutex);
    s->count++;
    pthread_cond_signal(&s->cond);
    pthread_mutex_unlock(&s->mutex);
    return 0;
}

static inline int gtasa_ios_sem_wait(gtasa_ios_sem_t *s)
{
    if (!s) return -1;
    pthread_mutex_lock(&s->mutex);
    while (s->count <= 0) {
        pthread_cond_wait(&s->cond, &s->mutex);
    }
    s->count--;
    pthread_mutex_unlock(&s->mutex);
    return 0;
}

static inline int gtasa_ios_sem_trywait(gtasa_ios_sem_t *s)
{
    if (!s) return -1;
    pthread_mutex_lock(&s->mutex);
    if (s->count > 0) {
        s->count--;
        pthread_mutex_unlock(&s->mutex);
        return 0;
    }
    pthread_mutex_unlock(&s->mutex);
    errno = EAGAIN;
    return -1;
}

static inline int gtasa_ios_sem_getvalue(gtasa_ios_sem_t *s, int *sval)
{
    if (!s || !sval) return -1;
    pthread_mutex_lock(&s->mutex);
    *sval = s->count;
    pthread_mutex_unlock(&s->mutex);
    return 0;
}

#define gettid gtasa_ios_gettid
#define syscall gtasa_ios_syscall_stub
#define pthread_setname_np gtasa_ios_pthread_setname_np
#define sem_t gtasa_ios_sem_t
#define sem_init gtasa_ios_sem_init
#define sem_destroy gtasa_ios_sem_destroy
#define sem_post gtasa_ios_sem_post
#define sem_wait gtasa_ios_sem_wait
#define sem_trywait gtasa_ios_sem_trywait
#define sem_getvalue gtasa_ios_sem_getvalue
#include "../../../src/OSWrapper/OS_AND/ANDThread.cpp"
#undef sem_getvalue
#undef sem_trywait
#undef sem_wait
#undef sem_post
#undef sem_destroy
#undef sem_init
#undef sem_t
#undef pthread_setname_np
#undef syscall
#undef gettid

#include "../../../src/OSWrapper/OS_AND/ANDTiming.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBZipFile.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBInput.cpp"
#include "../../../src/OSWrapper/OS_BASE/LIB/LIBStringUtils.cpp"
#include "../../../src/OSWrapper/OS_AND/BUILD/jnilibs/nv_file/nv_file.cpp"
#include "IOSBridge.cpp"
