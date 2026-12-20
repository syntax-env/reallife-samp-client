#include <stdlib.h>
#include <string.h>
#include "RenderQueue.h"
#include "RQBuffer.h"
#include "../../../OSWrapper/OS_BASE/OS/OSSemaphore.h"
#include "../../../OSWrapper/OS_BASE/OS/OSThread.h"

// defined in src/texdb/batexdb_runtime.cpp
bool IsLowSpecDevice();
// defined in OS_AND/ANDMain.cpp
extern "C" int IsAndroidPaused;

#define RQCOMMAND(name, size) void RQ_Command_##name(char *&qData);
#include "RQCommands.inl"
#undef RQCOMMAND

bool commandLog;
OSThreadHandle GraphicsThreadHandle;
OSSemaphore GraphicsFlushSemaphore;
OSSemaphore GraphicsFinishSemaphore;
bool KillGraphicsThread;
RenderQueue *renderQueue;

RenderQueue::RenderQueue()
    : multiThread(true),
      useMutex(true)
{
    commandMutex = OS_MutexCreate("RenderCommand");
#ifdef SAMP_BUILD
    // High-poly custom SA-MP / Binco skinned meshes can exceed 1 MB per vertex buffer.
    // Start with an 8 MB command ring buffer (and allow GrowTo() if an even larger upload arrives).
    const size_t initialQueueBytes = 0x800000;
    queueStart = (char *)malloc(initialQueueBytes);
    queueEnd = queueStart + initialQueueBytes;
#else
    // 512 KB of commands on low-spec devices, else 1 MB
    queueStart = (char *)malloc(IsLowSpecDevice() ? 0x80000 : 0x100000);
    queueEnd = queueStart + (IsLowSpecDevice() ? 0x80000 : 0x100000);
#endif
    renderPointer = queueStart;
    mainPointer = queueStart;
    mainWorkPointer = queueStart;
    flushQueue = false;
    finishQueue = false;
#define RQCOMMAND(name, size) \
    commands[name] = RQ_Command_##name; \
    commandSizes[name] = size; \
    commandNames[name] = #name;
#include "RQCommands.inl"
#undef RQCOMMAND
}

RenderQueue::~RenderQueue()
{
    free(queueStart);
    queueStart = queueEnd = NULL;
}

char *RenderQueue::ProcessCommand(char *curPointer)
{
    unsigned int command = *(unsigned int *)curPointer;
    curPointer += sizeof(unsigned int);
    unsigned short flags = command >> 16;
    RQCommand cmd = (RQCommand)(command & 0xffff);
    commands[cmd](curPointer);
    return curPointer;
}

void RenderQueue::Reset()
{
    if (useMutex)
        OS_MutexObtain(commandMutex);
    __sync_fetch_and_sub((u_native *)&mainPointer, mainPointer - queueStart);
    __sync_fetch_and_sub((u_native *)&mainWorkPointer, mainWorkPointer - queueStart);
    __sync_fetch_and_sub((u_native *)&renderPointer, renderPointer - queueStart);
    if (useMutex)
        OS_MutexRelease(commandMutex);
}

bool RenderQueue::Process()
{
    bool ret = false;
    while (true)
    {
        if (useMutex)
            OS_MutexObtain(commandMutex);
        if (renderPointer >= mainPointer)
        {
            if (useMutex)
                OS_MutexRelease(commandMutex);
            break;
        }
        if (useMutex)
            OS_MutexRelease(commandMutex);
        renderPointer = ProcessCommand(renderPointer);
        ret = true;
    }
    return ret;
}

void RenderQueue::Flush()
{
    if (multiThread)
    {
        flushQueue = true;
        OS_SemaphoreWait(GraphicsFlushSemaphore);
    }
    else
        Reset();
}

#ifdef SAMP_BUILD
void RenderQueue::GrowTo(unsigned int minCapacity)
{
    Flush();
    if (useMutex)
        OS_MutexObtain(commandMutex);
    size_t curCap = (size_t)(queueEnd - queueStart);
    if (minCapacity > curCap)
    {
        char *newBuf = (char *)malloc(minCapacity);
        if (newBuf)
        {
            free(queueStart);
            queueStart = newBuf;
            queueEnd = newBuf + minCapacity;
            renderPointer = newBuf;
            mainPointer = newBuf;
            mainWorkPointer = newBuf;
        }
    }
    if (useMutex)
        OS_MutexRelease(commandMutex);
}
#endif

void RenderQueue::Finish()
{
    if (multiThread)
    {
        finishQueue = true;
        OS_SemaphoreWait(GraphicsFinishSemaphore);
    }
}

unsigned int GraphicsThread(void *data)
{
    OS_ThreadMakeCurrent();
    OS_ThreadSetValue(renderQueue);
    while (!KillGraphicsThread)
    {
        if (IsAndroidPaused)
        {
            OS_ThreadUnmakeCurrent();
            while (IsAndroidPaused)
                OS_ThreadSleep(10000);
            OS_ThreadMakeCurrent();
        }
        bool processed = renderQueue->Process();
        if (renderQueue->flushQueue)
        {
            renderQueue->Process();
            RQIndexBuffer::SetSafe();
            RQVertexBuffer::SetSafe();
            renderQueue->Reset();
            renderQueue->flushQueue = false;
            OS_SemaphorePost(GraphicsFlushSemaphore);
        }
        if (renderQueue->finishQueue)
        {
            renderQueue->Process();
            renderQueue->finishQueue = false;
            OS_SemaphorePost(GraphicsFinishSemaphore);
        }
        if (!processed)
            OS_ThreadSleep(30);
    }
    OS_ThreadUnmakeCurrent();
    return 0;
}

void RenderQueue::Initialize()
{
    renderQueue = new RenderQueue();
    if (renderQueue->multiThread)
    {
        OS_ThreadUnmakeCurrent();
        GraphicsFlushSemaphore = OS_SemaphoreCreate();
        GraphicsFinishSemaphore = OS_SemaphoreCreate();
        GraphicsThreadHandle = OS_ThreadLaunch(GraphicsThread, NULL, 2, "RenderQueue", 0, OSTP_MAX);
    }
}

void RenderQueue::Kill()
{
    if (renderQueue->multiThread)
    {
        KillGraphicsThread = true;
        OS_ThreadWait(GraphicsThreadHandle);
        OS_ThreadClose(GraphicsThreadHandle);
        GraphicsThreadHandle = NULL;
    }
    delete renderQueue;
}

void RQ_CheckThread()
{
}

void RQ_Command_rqFree(char *&qData)
{
    void *ptr = RQ_PopFromQueue<void *>(qData);
    free(ptr);
}

void RQ_Command_rqCopy(char *&qData)
{
    void *destPtr = RQ_PopFromQueue<void *>(qData);
    void *srcPtr = RQ_PopFromQueue<void *>(qData);
    unsigned int size = RQ_PopFromQueue<unsigned int>(qData);
    memcpy(destPtr, srcPtr, size);
}
