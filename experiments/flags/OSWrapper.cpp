// Flag-verification sample: small OS wrapper functions from OS_AND/ANDThread.cpp and OS_AND/ANDFile.cpp.
// Not the final source layout; ANDFileSketch is a stand-in for the real file struct. Check with:
//   tools/cc.sh experiments/flags/OSWrapper.cpp build/obj/experiments/OSWrapper.o
//   python tools/funcdiff.py lib/armeabi-v7a/libGTASA.so build/obj/experiments/OSWrapper.o
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>

typedef void *OSMutex;
typedef void *OSSemaphore;
typedef void *OSFile;

typedef enum
{
    OSFE_NoError,
    OSFE_FileNotFound,
    OSFE_EndOfFile,
    OSFE_UnknownError,
    OSFE_IOPending,
    OSFE_IOStillInProgress,
    OSFE_MAX
} OSFileError;

struct ANDMutex
{
    pthread_mutex_t mutex;
    pthread_mutexattr_t attr;

    ANDMutex()
    {
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_init(&mutex, &attr);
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

void OS_MutexDelete(OSMutex mutex)
{
    delete (ANDMutex *)mutex;
}

void OS_MutexObtain(OSMutex mutex)
{
    ((ANDMutex *)mutex)->Obtain();
}

void OS_MutexRelease(OSMutex mutex)
{
    ((ANDMutex *)mutex)->Release();
}

OSSemaphore OS_SemaphoreCreate()
{
    sem_t *sem = (sem_t *)malloc(sizeof(sem_t));
    *sem = sem_t();
    sem_init(sem, 0, 0);
    return sem;
}

void OS_SemaphoreDelete(OSSemaphore forSem)
{
    sem_destroy((sem_t *)forSem);
}

int OS_SemaphoreGet(OSSemaphore forSem)
{
    int value = 0;
    sem_getvalue((sem_t *)forSem, &value);
    return value;
}

bool OS_SemaphoreTryWait(OSSemaphore forSem)
{
    int ret = sem_trywait((sem_t *)forSem);
    if (ret == -1 && errno == EAGAIN)
        return false;
    return true;
}

struct ANDFileSketch
{
    int unk0;
    FILE *fp;
    bool async;
    bool unk9;
    int pending;
};

OSFileError OS_FileWrite(OSFile file, const void *buffer, int numBytes)
{
    ANDFileSketch *f = (ANDFileSketch *)file;
    int ret = fwrite(buffer, 1, numBytes, f->fp);
    f->unk9 = false;
    return ret == numBytes ? OSFE_NoError : OSFE_UnknownError;
}

OSFileError OS_FileGetState(OSFile file)
{
    ANDFileSketch *f = (ANDFileSketch *)file;
    if (!f->async)
        return OSFE_NoError;
    return f->pending ? OSFE_IOPending : OSFE_NoError;
}
