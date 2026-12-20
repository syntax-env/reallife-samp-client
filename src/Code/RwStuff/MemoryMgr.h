// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>
#include "../Core/dma.h"
#include "../Templates/gtastack.h"

class CMemoryMgr
{
    static uint32 m_minLargeAllocation;
    static uint32 m_largeAllocation;
    static int32 m_idCapture;
    static int32 m_memUsed;
    static CStack<int, 16> m_idStack;
    static int32 m_id;
    static int32 *m_pMemUsedArray;
    static int32 m_blocksUsed;
    static int32 *m_pBlockArray;
    static bool m_bMallocHintDebugging;

public:
    static void Init();
    static void Shutdown();
    static void *Malloc(size_t size);
    static void *Calloc(size_t numObj, size_t sizeObj);
    static void *Realloc(void *pMem, size_t size);
    static void *MallocAlign(size_t size, size_t align);
    static void Free(void *pMem);
    static void FreeAlign(void *pMem);
    static void InitScratchPad();
    static void *MallocFromScratchPad(size_t size);
    static void *MallocAlignFromScratchPad(size_t size, size_t align);
    static void LockScratchPad();
    static void ReleaseScratchPad();
    static void *MoveMemory(void *pMem);
    static void *MoveMemory(void *pMem, void **pMemAlign, int32 align);
    static void SetRestrictMemoryMove(bool bRestrict);
    static void InitMemoryTracking(int32 numIds);
    static int32 GetMemoryUsed(int32 id);
    static int32 GetBlocksUsed(int32 id);
    static void PushMemId(int32 id);
    static void PopMemId();
    static void PrintFrequencies();
    static uint32 GetLargestFreeBlock();
    static uint32 GetSizeOfHoles();

private:
    static void *InternalMalloc(size_t size);
    static void *InternalRealloc(void *pMem, size_t size);
    static void RegisterMalloc(void *pMem);
    static void RegisterFree(void *pMem);
};
