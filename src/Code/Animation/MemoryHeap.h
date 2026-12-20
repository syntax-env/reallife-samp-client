// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>
#include "../Core/dma.h"

class CMemoryHeap;

struct HeapBlockDesc
{
    size_t blockSize;  // 0x0
    uint8 isAllocated;  // 0x4
    uint8 pad;  // 0x5
    int16 refId;  // 0x6
    uint32 m_debugInfo;  // 0x8
    HeapBlockDesc *m_pPrevBlock;  // 0xc
    void InsertHeapBlock(HeapBlockDesc *pBlock);
};

struct HeapFreeBlockDesc
{
    HeapBlockDesc hb;  // 0x0
    HeapFreeBlockDesc *m_pNextFreeBlock;  // 0x10
    HeapFreeBlockDesc *m_pPrevFreeBlock;  // 0x14
    HeapFreeBlockDesc *FindSmallestFreeBlock(int32 size);
    void InsertHeapFreeBlock(HeapFreeBlockDesc *pBlock);
    void InsertOrderedHeapFreeBlock(HeapFreeBlockDesc *pBlock);
    void RemoveHeapFreeBlock();
    void ReplaceHeapFreeBlock(HeapFreeBlockDesc *pBlock);
};

struct CommonSize
{
    HeapFreeBlockDesc m_startBlock;  // 0x0
    HeapFreeBlockDesc m_endBlock;  // 0x18
    int32 m_size;  // 0x30
    int32 m_count;  // 0x34
    int32 m_free;  // 0x38
    void Init(int32 size);
    HeapBlockDesc *Malloc();
    void Free(HeapFreeBlockDesc *pData);
};

class CMemoryHeap
{
    uint8 *m_pHeap;  // 0x0
    HeapBlockDesc *m_pHeapEnd;  // 0x4
    HeapFreeBlockDesc m_startFreeBlock;  // 0x8
    HeapFreeBlockDesc m_endFreeBlock;  // 0x20
    CommonSize *m_pCommonSizes;  // 0x38
    bool m_restrictMemoryMove;  // 0x3c
    int32 m_memUsed;  // 0x40
    int32 m_id;  // 0x44

public:
    CMemoryHeap();
    void Init(void *pBuffer, size_t size, bool bIncludeCommonSizes);
    void Shutdown();
    void PrintMemoryLeaks();
    void *Malloc(size_t size);
    void Free(void *pMem);
    void *Realloc(void *pMem, size_t size);
    void *GetHeapBase() const { return m_pHeap; }
    void *GetHeapEnd() const { return m_pHeapEnd; }
    void *MoveMemory(void *pMem);
    void *MoveMemory(void *pMem, void **ppMemAlign, int32 align);
    void SetRestrictMemoryMove(bool bRestrict) { m_restrictMemoryMove = bRestrict; }
    void SetMemId(int32 id) { m_id = id; }
    void IntegrityCheck() const;
    void ParseHeap() const;
    int32 GetSizeOfHoles() const;
    int32 GetLargestFreeBlock() const { return m_endFreeBlock.m_pPrevFreeBlock->hb.blockSize; }

private:
    HeapFreeBlockDesc *AppendFreeBlocks(HeapFreeBlockDesc *pBlock);
    void FillInBlockData(HeapBlockDesc *pBlock, HeapBlockDesc *pNextBlock, const size_t size);
    void RegisterMalloc(HeapBlockDesc *pBlock);
    void RegisterFree(HeapFreeBlockDesc *pBlock);
    static void SetDebugInfo(void *pMem, uint32 info);
    static uint32 GetDebugInfo(void *pMem);
    char *MoveHeapBlock(HeapFreeBlockDesc *pNewBlock, HeapBlockDesc *pOldBlock);
    HeapFreeBlockDesc *WhereShouldMemoryMove(void *pMem);

public:
    static int32 GetMemorySize(void *pMem) { return ((HeapBlockDesc *)pMem - 1)->blockSize; }
    static int32 GetBlockSize(void *pMem) { return ((HeapBlockDesc *)pMem - 1)->blockSize + sizeof(HeapBlockDesc); }
    static int32 GetBlockId(void *pMem) { return ((HeapBlockDesc *)pMem - 1)->refId; }

private:
    static void *GetMemPtrFromHeapBlock(HeapBlockDesc *p) { return p + 1; }
    static HeapBlockDesc *GetNextHeapBlock(HeapBlockDesc *pB)
    {
        return (HeapBlockDesc *)((uint8 *)pB + pB->blockSize + sizeof(HeapBlockDesc));
    }
};
