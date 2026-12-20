#include "MemoryHeap.h"
#include "../Core/fileMgr.h"
#include "../Core/Timer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" uint32 memMoved;

void ScratchPadMemcpy(void *dest, void *src, size_t size);

uint32 memMoved;

void CommonSize::Init(int32 size)
{
    m_startBlock.m_pNextFreeBlock = &m_endBlock;
    m_endBlock.m_pPrevFreeBlock = &m_startBlock;
    m_size = size;
    m_count = 0;
    m_free = 0;
}

HeapBlockDesc *CommonSize::Malloc()
{
    HeapFreeBlockDesc *pFreeBlock = m_startBlock.m_pNextFreeBlock;

    if (pFreeBlock != &m_endBlock)
    {
        m_free--;
        pFreeBlock->RemoveHeapFreeBlock();
        return &pFreeBlock->hb;
    }
    m_count++;
    return NULL;
}

void CommonSize::Free(HeapFreeBlockDesc *pData)
{
    m_startBlock.InsertHeapFreeBlock(pData);
    m_free++;
}

void HeapBlockDesc::InsertHeapBlock(HeapBlockDesc *pBlock)
{
}

void HeapFreeBlockDesc::InsertHeapFreeBlock(HeapFreeBlockDesc *pBlock)
{
    pBlock->m_pNextFreeBlock = m_pNextFreeBlock;
    m_pNextFreeBlock->m_pPrevFreeBlock = pBlock;
    pBlock->m_pPrevFreeBlock = this;
    m_pNextFreeBlock = pBlock;
}

HeapFreeBlockDesc *HeapFreeBlockDesc::FindSmallestFreeBlock(int32 size)
{
    HeapFreeBlockDesc *pBlock = m_pNextFreeBlock;

    while (pBlock->hb.blockSize < size)
        pBlock = pBlock->m_pNextFreeBlock;
    return pBlock;
}

void HeapFreeBlockDesc::InsertOrderedHeapFreeBlock(HeapFreeBlockDesc *pBlock)
{
    HeapFreeBlockDesc *pBlock2 = FindSmallestFreeBlock(pBlock->hb.blockSize);

    pBlock2->m_pPrevFreeBlock->InsertHeapFreeBlock(pBlock);
}

void HeapFreeBlockDesc::RemoveHeapFreeBlock()
{
    m_pNextFreeBlock->m_pPrevFreeBlock = m_pPrevFreeBlock;
    m_pPrevFreeBlock->m_pNextFreeBlock = m_pNextFreeBlock;
}

void HeapFreeBlockDesc::ReplaceHeapFreeBlock(HeapFreeBlockDesc *pBlock)
{
    pBlock->m_pNextFreeBlock = m_pNextFreeBlock;
    m_pNextFreeBlock->m_pPrevFreeBlock = pBlock;
    pBlock->m_pPrevFreeBlock = m_pPrevFreeBlock;
    m_pPrevFreeBlock->m_pNextFreeBlock = pBlock;
}

CMemoryHeap::CMemoryHeap()
    : m_pHeap(NULL)
{
}

void CMemoryHeap::Init(void *pBuffer, size_t size, bool bIncludeCommonSizes)
{
    m_memUsed = 0;
    m_id = -1;
    m_restrictMemoryMove = true;

    m_pHeap = (uint8 *)pBuffer;

    // the end marker block
    m_pHeapEnd = (HeapBlockDesc *)(m_pHeap + (size - sizeof(HeapBlockDesc)));
    m_pHeapEnd->isAllocated = true;
    m_pHeapEnd->refId = -1;
    m_pHeapEnd->blockSize = 0;
    m_pHeapEnd->m_pPrevBlock = (HeapBlockDesc *)m_pHeap;

    // one free block covering the heap
    ((HeapBlockDesc *)m_pHeap)->blockSize = size - 2 * sizeof(HeapBlockDesc);
    ((HeapBlockDesc *)m_pHeap)->isAllocated = false;
    ((HeapBlockDesc *)m_pHeap)->m_pPrevBlock = NULL;

    m_startFreeBlock.m_pNextFreeBlock = &m_endFreeBlock;
    m_endFreeBlock.m_pPrevFreeBlock = &m_startFreeBlock;
    m_endFreeBlock.hb.blockSize = 0x7fffffff;
    m_startFreeBlock.InsertHeapFreeBlock((HeapFreeBlockDesc *)m_pHeap);

    if (bIncludeCommonSizes)
    {
        m_pCommonSizes = NULL;
        m_pCommonSizes = (CommonSize *)Malloc(sizeof(CommonSize) * 64);

        for (int32 i = 0; i < 64; i++)
            m_pCommonSizes[i].Init((i + 1) * 16);
    }
}

void CMemoryHeap::Shutdown()
{
    PrintMemoryLeaks();

    free(m_pHeap);
    m_pHeap = NULL;
}

inline HeapFreeBlockDesc *CMemoryHeap::AppendFreeBlocks(HeapFreeBlockDesc *pBlock)
{
    HeapBlockDesc *pNextBlock = GetNextHeapBlock(&pBlock->hb);
    HeapBlockDesc *pPrevBlock = pBlock->hb.m_pPrevBlock;

    if (pNextBlock->isAllocated == false)
    {
        ((HeapFreeBlockDesc *)pNextBlock)->RemoveHeapFreeBlock();
        pNextBlock = GetNextHeapBlock(pNextBlock);
    }

    if (pPrevBlock && pPrevBlock->isAllocated == false)
    {
        ((HeapFreeBlockDesc *)pPrevBlock)->RemoveHeapFreeBlock();
        pBlock = (HeapFreeBlockDesc *)pPrevBlock;
    }

    pBlock->hb.blockSize = (uint8 *)pNextBlock - (uint8 *)pBlock - sizeof(HeapBlockDesc);
    pNextBlock->m_pPrevBlock = &pBlock->hb;
    return pBlock;
}

inline void CMemoryHeap::FillInBlockData(HeapBlockDesc *pBlock, HeapBlockDesc *pNextBlock, const size_t size)
{
    HeapFreeBlockDesc *pNewBlock;

    pBlock->blockSize = size;

    pNewBlock = (HeapFreeBlockDesc *)GetNextHeapBlock(pBlock);

    if ((HeapBlockDesc *)pNewBlock < pNextBlock - 1)
    {
        RegisterMalloc(pBlock);

        pNewBlock->hb.blockSize = (uint8 *)pNextBlock - (uint8 *)pNewBlock - sizeof(HeapBlockDesc);
        pNewBlock->hb.isAllocated = false;
        pNewBlock->hb.m_pPrevBlock = pBlock;

        pNextBlock->m_pPrevBlock = &pNewBlock->hb;

        pNewBlock = AppendFreeBlocks(pNewBlock);

        if (m_pCommonSizes && pNewBlock->hb.blockSize <= 1024)
        {
            int32 index = (pNewBlock->hb.blockSize >> 4) - 1;
            m_pCommonSizes[index].Free(pNewBlock);
        }
        else
        {
            m_startFreeBlock.InsertOrderedHeapFreeBlock(pNewBlock);
        }
    }
    else
    {
        if ((HeapBlockDesc *)pNewBlock < pNextBlock)
            pBlock->blockSize = (uint8 *)pNextBlock - (uint8 *)pBlock - sizeof(HeapBlockDesc);

        pNextBlock->m_pPrevBlock = pBlock;
        RegisterMalloc(pBlock);
    }
}

void *CMemoryHeap::Malloc(size_t size)
{
    HeapFreeBlockDesc *pBlock;

    // sizes are rounded up to 16 bytes; up to 1024 bytes, a free block of the common sizes' lists (one list per
    // multiple of 16, Init's 64) is taken first, the size's own or the next larger one that has a block
    if (size & 0xf)
        size = (size + 16) & ~0xf;

    if (size <= 1024 && m_pCommonSizes)
    {
        int32 index = (int32)(size >> 4);
        for (index = index - 1; index < 64; index++)
        {
            HeapBlockDesc *pSmallBlock = m_pCommonSizes[index].Malloc();
            if (pSmallBlock)
            {
                RegisterMalloc(pSmallBlock);
                return (void *)(pSmallBlock + 1);
            }
        }
    }

    for (pBlock = m_startFreeBlock.m_pNextFreeBlock; pBlock != &m_endFreeBlock; pBlock = pBlock->m_pNextFreeBlock)
    {
        if (pBlock->hb.blockSize >= size)
        {
            pBlock->RemoveHeapFreeBlock();
            FillInBlockData(&pBlock->hb, GetNextHeapBlock(&pBlock->hb), size);
            return GetMemPtrFromHeapBlock(&pBlock->hb);
        }
    }

    return NULL;
}

void CMemoryHeap::Free(void *pMem)
{
    if (pMem == NULL)
        return;

    HeapFreeBlockDesc *pDesc = (HeapFreeBlockDesc *)((HeapBlockDesc *)pMem - 1);

    RegisterFree(pDesc);
    pDesc->hb.isAllocated = false;

    pDesc = AppendFreeBlocks(pDesc);

    if (m_pCommonSizes && pDesc->hb.blockSize <= 1024)
    {
        int32 index = (pDesc->hb.blockSize >> 4) - 1;
        m_pCommonSizes[index].Free(pDesc);
    }
    else
    {
        m_startFreeBlock.InsertOrderedHeapFreeBlock(pDesc);
    }
}

void *CMemoryHeap::Realloc(void *pMem, size_t size)
{
    if (pMem == NULL)
        return Malloc(size);

    HeapBlockDesc *pDesc = (HeapBlockDesc *)pMem - 1;

    if (size & 0xf)
        size = (size + 16) & ~0xf;

    if (size <= pDesc->blockSize)
    {
        RegisterFree((HeapFreeBlockDesc *)pDesc);
        FillInBlockData(pDesc, GetNextHeapBlock(pDesc), size);
        return pMem;
    }

    HeapBlockDesc *pNextDesc = GetNextHeapBlock(pDesc);

    if (pNextDesc->isAllocated == false)
    {
        HeapFreeBlockDesc *pNextFreeDesc = (HeapFreeBlockDesc *)pNextDesc;
        HeapBlockDesc *pNextNextDesc = GetNextHeapBlock(pNextDesc);

        if (pDesc->blockSize + pNextDesc->blockSize + sizeof(HeapBlockDesc) >= size)
        {
            pNextFreeDesc->RemoveHeapFreeBlock();
            RegisterFree((HeapFreeBlockDesc *)pDesc);
            FillInBlockData(pDesc, pNextNextDesc, size);
            return pMem;
        }
    }

    void *pNewMem = Malloc(size);
    if (pNewMem == NULL)
        return NULL;
    memcpy(pNewMem, pMem, pDesc->blockSize);
    Free(pMem);
    return pNewMem;
}

void CMemoryHeap::PrintMemoryLeaks()
{
}

void CMemoryHeap::IntegrityCheck() const
{
    HeapFreeBlockDesc *pFreeBlock = m_startFreeBlock.m_pNextFreeBlock;
    HeapBlockDesc *pBlock;
    int32 freeListSize = 0;
    int32 freeListCount = 0;
    int32 size = 0, count = 0;
    int32 allocatedSize = 0;
    int32 allocatedSize2 = 0;
    int32 numBlocks = 0, numBlocks2 = 0;
    int32 i;
    int32 blockMemUsed[20];

    // totals the free lists and the heap's blocks (walked forwards, then back through m_pPrevBlock); nothing checks
    // them in this build

    while (pFreeBlock != &m_endFreeBlock)
    {
        freeListSize += pFreeBlock->hb.blockSize;
        freeListCount++;
        pFreeBlock = pFreeBlock->m_pNextFreeBlock;
    }

    if (m_pCommonSizes)
    {
        for (int32 i = 0; i < 64; i++)
        {
            HeapFreeBlockDesc *pFreeBlock = m_pCommonSizes[i].m_startBlock.m_pNextFreeBlock;
            while (pFreeBlock != &m_pCommonSizes[i].m_endBlock)
            {
                freeListSize += pFreeBlock->hb.blockSize;
                freeListCount++;
                pFreeBlock = pFreeBlock->m_pNextFreeBlock;
            }
        }
    }

    for (i = 0; i < 20; i++)
        blockMemUsed[i] = 0;

    pBlock = (HeapBlockDesc *)m_pHeap;
    while (pBlock != m_pHeapEnd)
    {
        size = pBlock->blockSize + sizeof(HeapBlockDesc);
        if (pBlock->isAllocated)
        {
            allocatedSize += size;
            numBlocks++;
            if (pBlock->refId != -1)
                blockMemUsed[pBlock->refId] += pBlock->blockSize + sizeof(HeapBlockDesc);
        }
        else
            count++;
        pBlock = GetNextHeapBlock(pBlock);
    }

    while (pBlock->m_pPrevBlock)
    {
        pBlock = pBlock->m_pPrevBlock;
        if (pBlock->isAllocated)
        {
            allocatedSize2 += pBlock->blockSize;
            numBlocks2++;
        }
    }
}

int32 CMemoryHeap::GetSizeOfHoles() const
{
    HeapFreeBlockDesc *pBlock = m_startFreeBlock.m_pNextFreeBlock;
    int32 size = 0;
    int32 count = 0;

    // the ordered free list's last block, the largest, isn't a hole
    while ((pBlock != &m_endFreeBlock) & (pBlock->m_pNextFreeBlock != &m_endFreeBlock))
    {
        size += pBlock->hb.blockSize;
        count++;
        pBlock = pBlock->m_pNextFreeBlock;
    }

    if (m_pCommonSizes)
    {
        for (int32 i = 0; i < 64; i++)
        {
            pBlock = m_pCommonSizes[i].m_startBlock.m_pNextFreeBlock;
            while (pBlock != &m_pCommonSizes[i].m_endBlock)
            {
                size += pBlock->hb.blockSize;
                count++;
                pBlock = pBlock->m_pNextFreeBlock;
            }
        }
    }

    return size;
}

void CMemoryHeap::ParseHeap() const
{
    HeapFreeBlockDesc *pFreeBlock;
    HeapBlockDesc *pBlock;
    int32 size;
    int32 totalSize = 0;
    char c;
    char str[16];
    u_native fd = CFileMgr::OpenFileForWriting("heap.txt");

    CTimer::Stop();

    // a map of the heap in heap.txt: per block a '#' for its header, then one character per 16 bytes, the owner's
    // id as a letter ('*' for id 0); 64 characters (1K) per line
    pBlock = (HeapBlockDesc *)m_pHeap;
    while (pBlock < m_pHeapEnd)
    {
        size = pBlock->blockSize >> 4;
        c = pBlock->refId;
        if (c == 0)
            c = '*';
        else
            c += '@';

        if (totalSize % 64 == 0)
        {
            sprintf(str, "\n%5dK:", totalSize / 64);
            CFileMgr::Write(fd, str, 8);
        }
        CFileMgr::Write(fd, "#", 1);
        totalSize++;

        while (size--)
        {
            if (totalSize % 64 == 0)
            {
                sprintf(str, "\n%5dK:", totalSize / 64);
                CFileMgr::Write(fd, str, 8);
            }
            CFileMgr::Write(fd, &c, 1);
            totalSize++;
        }
        pBlock = GetNextHeapBlock(pBlock);
    }

    CTimer::Update();

    CFileMgr::CloseFile(fd);
}

void CMemoryHeap::RegisterMalloc(HeapBlockDesc *pBlock)
{
    pBlock->isAllocated = true;
    pBlock->refId = m_id;
    m_memUsed += pBlock->blockSize + sizeof(HeapBlockDesc);
}

void CMemoryHeap::RegisterFree(HeapFreeBlockDesc *pBlock)
{
    m_memUsed -= pBlock->hb.blockSize + sizeof(HeapBlockDesc);
}

void CMemoryHeap::SetDebugInfo(void *pMem, uint32 info)
{
    HeapBlockDesc *pDesc = (HeapBlockDesc *)pMem - 1;
    pDesc->m_debugInfo = info;
}

uint32 CMemoryHeap::GetDebugInfo(void *pMem)
{
    HeapBlockDesc *pDesc = (HeapBlockDesc *)pMem - 1;
    return pDesc->m_debugInfo;
}

void ScratchPadMemcpy(void *dest, void *src, size_t size)
{
    memcpy(dest, src, size);
}

char *CMemoryHeap::MoveHeapBlock(HeapFreeBlockDesc *pNewBlock, HeapBlockDesc *pOldBlock)
{
    int32 id = m_id;
    m_id = pOldBlock->refId;
    pNewBlock->RemoveHeapFreeBlock();
    FillInBlockData(&pNewBlock->hb, GetNextHeapBlock(&pNewBlock->hb), pOldBlock->blockSize);
    m_id = id;

    memcpy(GetMemPtrFromHeapBlock(&pNewBlock->hb), GetMemPtrFromHeapBlock(pOldBlock), pOldBlock->blockSize);

    memMoved += pOldBlock->blockSize;

    Free(GetMemPtrFromHeapBlock(pOldBlock));

    return (char *)GetMemPtrFromHeapBlock(&pNewBlock->hb);
}

HeapFreeBlockDesc *CMemoryHeap::WhereShouldMemoryMove(void *pMem)
{
    HeapBlockDesc *pBlock = (HeapBlockDesc *)pMem - 1;
    HeapBlockDesc *pNextBlock;
    HeapFreeBlockDesc *pNewBlock;
    int32 totalSize = (int32)pBlock->blockSize;

    // the block's size once merged with its free neighbours: only worth moving if a free block elsewhere fits it
    // without taking the whole hole
    pNextBlock = GetNextHeapBlock(pBlock);

    if (!pNextBlock->isAllocated)
        totalSize += pNextBlock->blockSize + sizeof(HeapBlockDesc);
    if (!pBlock->m_pPrevBlock->isAllocated)
        totalSize += pBlock->m_pPrevBlock->blockSize + sizeof(HeapBlockDesc);

    if (totalSize == pBlock->blockSize)
        return NULL;

    pNewBlock = m_startFreeBlock.FindSmallestFreeBlock(pBlock->blockSize);
    if (pNewBlock->hb.blockSize < totalSize - sizeof(HeapBlockDesc) &&
        (m_restrictMemoryMove == false || pNewBlock->hb.blockSize < pBlock->blockSize * 1.25f + sizeof(HeapBlockDesc)))
        return pNewBlock;

    return NULL;
}

void *CMemoryHeap::MoveMemory(void *pMem)
{
    HeapFreeBlockDesc *pNewBlock = WhereShouldMemoryMove(pMem);
    if (pNewBlock)
        return MoveHeapBlock(pNewBlock, (HeapBlockDesc *)pMem - 1);
    return pMem;
}

void *CMemoryHeap::MoveMemory(void *pMem, void **ppMemAlign, int32 align)
{
    void *pMemAlign = *ppMemAlign;

    HeapFreeBlockDesc *pNewBlock = WhereShouldMemoryMove(pMem);
    if (pNewBlock)
    {
        HeapBlockDesc *pBlock = (HeapBlockDesc *)pMem - 1;
        int32 unalignedSize = (uint8 *)pMemAlign - (uint8 *)pMem;
        int32 alignedSize = (uint8 *)pMem - (uint8 *)pMemAlign + pBlock->blockSize;
        uint8 *pNewMem = (uint8 *)GetMemPtrFromHeapBlock(&pNewBlock->hb);
        int32 offset;

        alignedSize &= -align;

        int32 id = m_id;
        m_id = pBlock->refId;
        pNewBlock->RemoveHeapFreeBlock();
        FillInBlockData(&pNewBlock->hb, GetNextHeapBlock(&pNewBlock->hb), pBlock->blockSize);
        m_id = id;

        memcpy(pNewMem, pMem, unalignedSize);

        pMemAlign = pNewMem + pBlock->blockSize - alignedSize;
        pMemAlign = (void *)((u_native)pMemAlign & -(u_native)align);
        memcpy(pMemAlign, *ppMemAlign, alignedSize);

        *ppMemAlign = pMemAlign;

        memMoved += pBlock->blockSize;

        Free(pMem);

        return pNewMem;
    }
    return pMem;
}
