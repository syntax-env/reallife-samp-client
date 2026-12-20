// OSWrapper/OS_AND/ANDThread.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "OSWrapper/OS_BASE/OS/OSMutex.h"
#include "OSWrapper/OS_BASE/OS/OSSemaphore.h"
#include "OSWrapper/OS_BASE/OS/OSThread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"

pthread_key_t ANDThreadStorageKey;
bool ANDThread_Initted;

// Each thread's slot in ANDThreadStorageKey: the function it runs (NULL on the main thread: AND_ThreadOnMain) with its
// argument, and the value OS_ThreadSetValue keeps
struct ANDThreadData
{
    unsigned int (*func)(void *);
    void *functionData;
    void *tlsData;
    static void Destroy(void *toDestroy)
    {
        if (toDestroy)
            free(toDestroy);
    }
};

struct ANDThread
{
    char name[32];
    ANDThreadData *data;
    pthread_t threadHandle;
    pthread_attr_t threadAttr;
    bool isComplete;
    bool isRunning;
    unsigned int affinity;
};

void AND_ThreadInitialize()
{
    if (!ANDThread_Initted)
    {
        pthread_key_create(&ANDThreadStorageKey, ANDThreadData::Destroy);
        ANDThreadData *mainThreadTLS = (ANDThreadData *)malloc(sizeof(ANDThreadData));
        mainThreadTLS->func = NULL;
        mainThreadTLS->functionData = NULL;
        mainThreadTLS->tlsData = NULL;
        pthread_setspecific(ANDThreadStorageKey, mainThreadTLS);
        ANDThread_Initted = true;
    }
}

void AND_ThreadCleanup()
{
    pthread_key_delete(ANDThreadStorageKey);
}

// Pins the calling thread to the cpuNo-th CPU of its affinity mask, starting again from CPU 0 at the first CPU not in
// the mask; a single-CPU mask is left alone
void AND_CurrentThreadAffinityMask(const char *name, int cpuNo)
{
    pid_t pid = gettid();
    int curMask;
    int curBit;
    int err;
    int syscallres;
    curMask = 3;
    syscallres = syscall(__NR_sched_getaffinity, pid, sizeof(curMask), &curMask);
    if (curMask != 1)
    {
        curBit = -1;
        do
        {
            curBit++;
            if (!((1 << curBit) & curMask))
                curBit = 0;
            cpuNo--;
        } while (cpuNo);
        if (curBit < 16)
        {
            int mask = 1 << curBit;
            err = syscall(__NR_sched_setaffinity, pid, sizeof(mask), &mask);
        }
    }
}

void *ANDRunThread(void *data)
{
    ANDThread *thread = (ANDThread *)data;
    if (thread->affinity)
        AND_CurrentThreadAffinityMask(thread->name, thread->affinity);
    if (thread->name[0])
        pthread_setname_np(thread->threadHandle, thread->name);
    const ANDThreadData *threadData = thread->data;
    pthread_setspecific(ANDThreadStorageKey, threadData);
    thread->isRunning = true;
    unsigned int ret = threadData->func(threadData->functionData);
    thread->isComplete = true;
    thread->isRunning = false;
    return NULL;
}

OSThreadHandle OS_ThreadLaunch(OSThreadFunction function, void *functionData, unsigned int processorAffinity,
                               const char *threadName, int joinable, OSThreadPriority priority)
{
    ANDThread *thread = (ANDThread *)malloc(sizeof(ANDThread));
    ANDThreadData *threadData = (ANDThreadData *)malloc(sizeof(ANDThreadData));
    threadData->func = function;
    threadData->functionData = functionData;
    threadData->tlsData = NULL;
    if (threadName)
        strcpy(thread->name, threadName);
    else
        strcpy(thread->name, "AppThread");
    thread->data = threadData;
    thread->threadHandle = 0;
    thread->isComplete = false;
    thread->isRunning = false;
    thread->affinity = processorAffinity;
    size_t stackSize = 0;
    pthread_attr_init(&thread->threadAttr);
    pthread_attr_getstacksize(&thread->threadAttr, &stackSize);
    int minPrio = sched_get_priority_min(SCHED_OTHER);
    int maxPrio = sched_get_priority_max(SCHED_OTHER);
    sched_param schedParam;
    pthread_attr_getschedparam(&thread->threadAttr, &schedParam);
    switch (priority)
    {
    case OSTP_LOW:
        schedParam.sched_priority = minPrio;
        break;
    case OSTP_NORMAL:
        schedParam.sched_priority = minPrio + (maxPrio - minPrio) * 2 / 3;
        break;
    case OSTP_HIGH:
        schedParam.sched_priority = minPrio + (maxPrio - minPrio) * 4 / 5;
        break;
    case OSTP_MAX:
        schedParam.sched_priority = maxPrio;
        break;
    }
    pthread_attr_setschedparam(&thread->threadAttr, &schedParam);
    int ret = NVThreadSpawnJNIThread(&thread->threadHandle, &thread->threadAttr, thread->name, ANDRunThread, thread);
    pthread_setschedparam(thread->threadHandle, SCHED_OTHER, &schedParam);
    pthread_setname_np(thread->threadHandle, threadName);  // threadName, not thread->name: NULL if the caller gave none
    return thread;
}

void OS_ThreadSetValue(void *withValue)
{
    ANDThreadData *threadData = (ANDThreadData *)pthread_getspecific(ANDThreadStorageKey);
    if (threadData)
        threadData->tlsData = withValue;
}

void *OS_ThreadGetValue()
{
    ANDThreadData *threadData = (ANDThreadData *)pthread_getspecific(ANDThreadStorageKey);
    if (threadData)
        return threadData->tlsData;
    return NULL;
}

void OS_ThreadSetStackSize(unsigned int size)
{
}

bool OS_ThreadIsRunning(OSThreadHandle thread)
{
    if (!thread)
        return false;
    return ((ANDThread *)thread)->isRunning;
}

void OS_ThreadWait(OSThreadHandle untilFinished)
{
    if (untilFinished)
        pthread_join(((ANDThread *)untilFinished)->threadHandle, NULL);
}

void OS_ThreadClose(OSThreadHandle thread)
{
    pthread_attr_destroy(&((ANDThread *)thread)->threadAttr);
    free(thread);
}

struct ANDMutex
{
    pthread_mutex_t mutex;
    pthread_mutexattr_t attr;

    ANDMutex()
    {
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        {
            // The DWARF has ret in a block of its own (a checking macro's, perhaps)
            int ret = pthread_mutex_init(&mutex, &attr);
        }
    }
    ~ANDMutex()
    {
        pthread_mutex_destroy(&mutex);
        pthread_mutexattr_destroy(&attr);
    }
    void Obtain() { pthread_mutex_lock(&mutex); }
    void Release() { pthread_mutex_unlock(&mutex); }
};

OSMutex OS_MutexCreate(const char *name)
{
    ANDMutex *ret = new ANDMutex;
    return ret;
}

void OS_MutexDelete(OSMutex toDelete)
{
    if (toDelete)
        delete (ANDMutex *)toDelete;
}

void OS_MutexObtain(OSMutex onMutex)
{
    ((ANDMutex *)onMutex)->Obtain();
}

void OS_MutexRelease(OSMutex fromMutex)
{
    ((ANDMutex *)fromMutex)->Release();
}

bool AND_ThreadOnMain()
{
    ANDThreadData *threadData = (ANDThreadData *)pthread_getspecific(ANDThreadStorageKey);
    return threadData->func == NULL;
}

OSSemaphore OS_SemaphoreCreate()
{
    sem_t *newSem = (sem_t *)malloc(sizeof(sem_t));
    *newSem = sem_t();
    int ret = sem_init(newSem, 0, 0);
    return newSem;
}

void OS_SemaphoreDelete(OSSemaphore toDelete)
{
    sem_t *sem = (sem_t *)toDelete;
    sem_destroy(sem);
}

void OS_SemaphorePost(OSSemaphore onSem)
{
    int ret = sem_post((sem_t *)onSem);
}

void OS_SemaphoreWait(OSSemaphore forSem)
{
    int ret = sem_wait((sem_t *)forSem);
}

bool OS_SemaphoreTryWait(OSSemaphore forSem)
{
    int ret = sem_trywait((sem_t *)forSem);
    if (ret == -1 && errno == EAGAIN)
        return false;
    return true;
}

int OS_SemaphoreGet(OSSemaphore fromSem)
{
    int val = 0;
    int ret = sem_getvalue((sem_t *)fromSem, &val);
    return val;
}
