#include "MemoryMgr.h"
#include "../Animation/MemoryHeap.h"
#include "../Maths/Maths.h"
#include <stdlib.h>
#include <string.h>

// defined elsewhere in the game (no header of theirs is known)
extern uint8 PC_Scratch[];

// the largest block the small heap takes (name ours, not the original's (unconfirmed))
#define SMALL_HEAP_MAX_ALLOC 2048

static CMemoryHeap gMainHeap;
static CMemoryHeap gSmallHeap;
static CMemoryHeap gScratchPadHeap;

int32 CMemoryMgr::m_memUsed;
bool CMemoryMgr::m_bMallocHintDebugging;
uint32 CMemoryMgr::m_minLargeAllocation;
uint32 CMemoryMgr::m_largeAllocation;
CStack<int, 16> CMemoryMgr::m_idStack;
int32 CMemoryMgr::m_id;
int32 *CMemoryMgr::m_pMemUsedArray;
int32 CMemoryMgr::m_blocksUsed;
int32 *CMemoryMgr::m_pBlockArray;
int32 CMemoryMgr::m_idCapture;

void CMemoryMgr::Init()
{
}

void CMemoryMgr::Shutdown()
{
}

inline bool InHeap(void *pAddr, const CMemoryHeap &heap)
{
    return pAddr >= heap.GetHeapBase() && pAddr < heap.GetHeapEnd();
}

void *CMemoryMgr::InternalMalloc(size_t size)
{
    void *pMem;

    if (size <= SMALL_HEAP_MAX_ALLOC)
    {
        pMem = gSmallHeap.Malloc(size);
        if (pMem)
            return pMem;
    }

    return gMainHeap.Malloc(size);
}

void *CMemoryMgr::InternalRealloc(void *pMem, size_t size)
{
    void *pNewMem;

    if (InHeap(pMem, gScratchPadHeap))
    {
        return gScratchPadHeap.Realloc(pMem, size);
    }

    if (InHeap(pMem, gSmallHeap))
    {
        if (size <= SMALL_HEAP_MAX_ALLOC)
        {
            return gSmallHeap.Realloc(pMem, size);
        }

        pNewMem = InternalMalloc(size);

        if (pNewMem)
        {
            memcpy(pNewMem, pMem, CMaths::Min(size, CMemoryHeap::GetMemorySize(pMem)));
            Free(pMem);
        }

        return pNewMem;
    }
    else
    {
        if (size > SMALL_HEAP_MAX_ALLOC)
        {
            return gMainHeap.Realloc(pMem, size);
        }

        pNewMem = InternalMalloc(size);

        if (pNewMem)
        {
            memcpy(pNewMem, pMem, CMaths::Min(size, CMemoryHeap::GetMemorySize(pMem)));
            Free(pMem);
        }

        return pNewMem;
    }
}

void *CMemoryMgr::Malloc(size_t size)
{
    return malloc(size);
}

void CMemoryMgr::Free(void *pMem)
{
    free(pMem);
}

void *CMemoryMgr::Realloc(void *pMem, size_t size)
{
    return realloc(pMem, size);
}

void *CMemoryMgr::Calloc(size_t numObj, size_t sizeObj)
{
    return calloc(numObj, sizeObj);
}

void CMemoryMgr::InitScratchPad()
{
    gScratchPadHeap.Init(PC_Scratch, 16384, false);
}

void *CMemoryMgr::MallocFromScratchPad(size_t size)
{
    void *pMem = gScratchPadHeap.Malloc(size);

    RegisterMalloc(pMem);

    return pMem;
}

void *CMemoryMgr::MallocAlignFromScratchPad(size_t size, size_t align)
{
    void *memAddr = MallocFromScratchPad(size + align);

    void *pAlignedMem = (void *)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void **)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void CMemoryMgr::LockScratchPad()
{
}

void CMemoryMgr::ReleaseScratchPad()
{
}

void *CMemoryMgr::MallocAlign(size_t size, size_t align)
{
    void *memAddr = Malloc(size + align);

    void *pAlignedMem = (void *)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void **)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void CMemoryMgr::FreeAlign(void *pMem)
{
    void *pAddr = *((void **)pMem - 1);

    Free(pAddr);
}

void *CMemoryMgr::MoveMemory(void *pMem)
{
    return pMem;
}

void *CMemoryMgr::MoveMemory(void *pMem, void **pMemAlign, int32 align)
{
    return pMem;
}

void CMemoryMgr::SetRestrictMemoryMove(bool bRestrict)
{
    gMainHeap.SetRestrictMemoryMove(bRestrict);
    gSmallHeap.SetRestrictMemoryMove(bRestrict);
}

uint32 CMemoryMgr::GetLargestFreeBlock()
{
    return gMainHeap.GetLargestFreeBlock();
}

uint32 CMemoryMgr::GetSizeOfHoles()
{
    return gMainHeap.GetSizeOfHoles() + gSmallHeap.GetSizeOfHoles();
}

void CMemoryMgr::PrintFrequencies()
{
}

void CMemoryMgr::InitMemoryTracking(int32 numIds)
{
    m_memUsed = 0;

    PushMemId(1);
    PushMemId(1);

    m_pMemUsedArray = (int32 *)Malloc(numIds * sizeof(int32));
    m_pBlockArray = (int32 *)Malloc(numIds * sizeof(int32));

    PopMemId();

    for (int32 i = 0; i < numIds; i++)
    {
        m_pMemUsedArray[i] = 0;
        m_pBlockArray[i] = 0;
    }
}

void CMemoryMgr::RegisterMalloc(void *pMem)
{
    int32 size = CMemoryHeap::GetBlockSize(pMem);
    int32 id = CMemoryHeap::GetBlockId(pMem);

    m_memUsed += size;
    m_blocksUsed++;

    if (id != -1)
    {
        m_pMemUsedArray[id] += size;
        m_pBlockArray[id]++;
    }
}

void CMemoryMgr::RegisterFree(void *pMem)
{
    if (pMem == NULL)
        return;

    int32 size = CMemoryHeap::GetBlockSize(pMem);
    int32 id = CMemoryHeap::GetBlockId(pMem);

    m_memUsed -= size;
    m_blocksUsed--;

    if (id != -1)
    {
        m_pMemUsedArray[id] -= size;
        m_pBlockArray[id]--;
    }
}

int32 CMemoryMgr::GetMemoryUsed(int32 id)
{
    return m_pMemUsedArray[id];
}

int32 CMemoryMgr::GetBlocksUsed(int32 id)
{
    return m_pBlockArray[id];
}

void CMemoryMgr::PushMemId(int32 id)
{
    m_idStack.push(m_id);
    m_id = id;
    gMainHeap.SetMemId(id);
    gSmallHeap.SetMemId(id);
}

void CMemoryMgr::PopMemId()
{
    m_id = m_idStack.pop();
    gMainHeap.SetMemId(m_id);
    gSmallHeap.SetMemId(m_id);
}

void *mallocAlignPC(int32 size, int32 align)
{
    void *memAddr = CMemoryMgr::Malloc(size + align);

    // the mask in 64 bits on arm64 (`neg x8, x8` of the sign-extended align)
    void *pAlignedMem = (void *)(((uintptr_t)memAddr + align) & ~((uintptr_t)align - 1));
    *((void **)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void freeAlignPC(void *pMem)
{
    CMemoryMgr::Free(*((void **)pMem - 1));
}
