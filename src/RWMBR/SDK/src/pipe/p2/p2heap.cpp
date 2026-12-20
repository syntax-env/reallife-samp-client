#include "p2heap.h"
#include "../../plcore/baerr.h"
#include "../../plcore/balibtyp.h"

#include <string.h>

// names ours, not the original's (unconfirmed)
// How many free block entries the heap's table grows by
#define RXHEAPFREEBLOCKSGROW 32
// A super block's start is aligned to this plus one (the mask), and allocations are rounded up to this plus one
#define RXHEAPSUPERBLOCKALIGNMASK 127
#define RXHEAPALIGNMASK 31
// The least left over that splits a free block in two
#define RXHEAPMINSPLIT 256
// The smallest heap RxHeapCreate makes, and the smallest allocation in it
#define RXHEAPMINSIZE 1024
#define RXHEAPMINBLOCK 32

static rxHeapFreeBlock *HeapFreeBlocksNewEntry(RxHeap *heap)
{
    rxHeapFreeBlock *freeBlocks;
    RwUInt32 entriesUsed;

    freeBlocks = heap->freeBlocks;
    entriesUsed = heap->entriesUsed;

    if (heap->entriesAlloced <= entriesUsed)
    {
        freeBlocks = (rxHeapFreeBlock *)RwRealloc(
            freeBlocks, sizeof(rxHeapFreeBlock) * (heap->entriesAlloced += RXHEAPFREEBLOCKSGROW), 0);

        if (freeBlocks == NULL)
        {
            RWERROR((E_RW_NOMEM, sizeof(rxHeapFreeBlock) * heap->entriesAlloced));
            heap->entriesAlloced -= RXHEAPFREEBLOCKSGROW;
        }
        else
        {
            if ((freeBlocks != heap->freeBlocks) && entriesUsed > 0)
            {
                rxHeapFreeBlock *iter;

                iter = freeBlocks;
                do
                {
                    iter->ptr->freeEntry = iter;
                } while (iter++, --entriesUsed);
            }

            heap->freeBlocks = freeBlocks;
        }
    }

    if (freeBlocks)
    {
        freeBlocks = &freeBlocks[heap->entriesUsed++];
    }

    return freeBlocks;
}

static void HeapFreeBlocksDeleteEntry(RxHeap *heap, rxHeapFreeBlock *freeEntry)
{
    rxHeapFreeBlock *last = &heap->freeBlocks[heap->entriesUsed - 1];

    if (freeEntry != last)
    {
        *freeEntry = *last;

        freeEntry->ptr->freeEntry = freeEntry;
    }

    heap->entriesUsed--;
}

static rxHeapSuperBlockDescriptor *HeapSuperBlockCreate(RwUInt32 size)
{
    rxHeapSuperBlockDescriptor *superBlock;

    superBlock = (rxHeapSuperBlockDescriptor *)RwMalloc(
        sizeof(rxHeapSuperBlockDescriptor) + size + RXHEAPSUPERBLOCKALIGNMASK, 0);

    if (superBlock != NULL)
    {
        superBlock->start =
            (void *)(((uintptr_t)(superBlock + 1) + RXHEAPSUPERBLOCKALIGNMASK) & ~RXHEAPSUPERBLOCKALIGNMASK);
        superBlock->size = size;
        superBlock->next = NULL;
    }

    return superBlock;
}

static void HeapSuperBlockDestroy(rxHeapSuperBlockDescriptor *superBlock)
{
    RwFree(superBlock);
}

static RwBool HeapSuperBlockReset(rxHeapSuperBlockDescriptor *superBlock, rxHeapSuperBlockDescriptor *attach2SuperBlock,
                                  RxHeap *heap)
{
    rxHeapFreeBlock *freeEntry;

    freeEntry = HeapFreeBlocksNewEntry(heap);

    if (freeEntry == NULL)
    {
        return FALSE;
    }

    {
        rxHeapBlockHeader *blockHdrBeg = (rxHeapBlockHeader *)superBlock->start;
        rxHeapBlockHeader *blockHdrPrincipal = blockHdrBeg + 1;
        rxHeapBlockHeader *blockHdrEnd = (rxHeapBlockHeader *)((RwUInt8 *)superBlock->start + superBlock->size) - 1;

        blockHdrBeg->prev = NULL;
        blockHdrBeg->next = NULL;
        blockHdrBeg->size = 0;
        blockHdrBeg->freeEntry = NULL;

        *blockHdrEnd = *blockHdrBeg;

        blockHdrBeg->next = blockHdrPrincipal;
        blockHdrPrincipal->prev = blockHdrBeg;
        blockHdrPrincipal->next = blockHdrEnd;
        blockHdrEnd->prev = blockHdrPrincipal;

        blockHdrPrincipal->size = (RwUInt8 *)blockHdrEnd - (RwUInt8 *)(blockHdrPrincipal + 1);
        blockHdrPrincipal->freeEntry = freeEntry;

        freeEntry->ptr = blockHdrPrincipal;
        freeEntry->size = blockHdrPrincipal->size;

        if (attach2SuperBlock != NULL)
        {
            rxHeapBlockHeader *blockHdrAttach2 =
                (rxHeapBlockHeader *)((RwUInt8 *)attach2SuperBlock->start + attach2SuperBlock->size) - 1;

            blockHdrAttach2->next = blockHdrBeg;
            blockHdrBeg->prev = blockHdrAttach2;
        }
    }

    return TRUE;
}

static rxHeapBlockHeader *HeapGrow(RxHeap *heap, RwUInt32 toServiceAllocation)
{
    RwChar string[256];
    RwUInt32 superBlockSize;
    rxHeapSuperBlockDescriptor *superBlock;

    superBlockSize = toServiceAllocation + 3 * sizeof(rxHeapBlockHeader);

    if (superBlockSize < heap->superBlockSize)
    {
        superBlockSize = heap->superBlockSize;
    }

    superBlock = HeapSuperBlockCreate(superBlockSize);

    if (superBlock != NULL)
    {
        if (HeapSuperBlockReset(superBlock, heap->head, heap))
        {
            superBlock->next = heap->head;
            heap->head = superBlock;

            {
                RwUInt32 newSize = 0;
                rxHeapSuperBlockDescriptor *tempSuperBlock;

                for (tempSuperBlock = heap->head; tempSuperBlock != NULL; tempSuperBlock = tempSuperBlock->next)
                {
                    newSize += tempSuperBlock->size;
                }

                // a debug message: nothing reads it in this build
                rwsprintf(string, "Heap resized from %d to %d bytes", newSize - superBlockSize, newSize);
            }

            return (rxHeapBlockHeader *)superBlock->start + 1;
        }

        HeapSuperBlockDestroy(superBlock);
    }

    return NULL;
}

static void *HeapAllocFrom(RxHeap *heap, rxHeapFreeBlock *freeEntry, RwUInt32 size)
{
    RwUInt32 delta = freeEntry->size - size;

    // a free block is only split when at least 256 bytes would be left over (here, and when a block grows or
    // shrinks): a smaller remainder stays part of the allocation
    if (delta < RXHEAPMINSPLIT)
    {
        rxHeapBlockHeader *blockHdr = freeEntry->ptr;

        HeapFreeBlocksDeleteEntry(heap, freeEntry);
        blockHdr->freeEntry = NULL;

        return blockHdr + 1;
    }
    else
    {
        rxHeapBlockHeader *blockHdr = freeEntry->ptr;
        rxHeapBlockHeader *newBlock = (rxHeapBlockHeader *)((RwUInt8 *)(blockHdr + 1) + size);

        newBlock->size = delta - sizeof(rxHeapBlockHeader);
        newBlock->prev = blockHdr;
        newBlock->next = blockHdr->next;
        newBlock->freeEntry = freeEntry;

        blockHdr->size = size;
        blockHdr->next = newBlock;

        if (newBlock->next != NULL)
        {
            newBlock->next->prev = newBlock;
        }

        freeEntry->ptr = newBlock;
        freeEntry->size = newBlock->size;

        blockHdr->freeEntry = NULL;

        return blockHdr + 1;
    }
}

static void *HeapReallocLarger(RxHeap *heap, void *block, RwUInt32 newSize, rxHeapBlockHeader *blockHdr, RwInt32 delta)
{
    if (blockHdr->next != NULL && blockHdr->next->freeEntry != NULL &&
        blockHdr->next->size + sizeof(rxHeapBlockHeader) >= (RwUInt32)delta)
    {
        RwUInt32 newBlockSize = blockHdr->size + blockHdr->next->size + sizeof(rxHeapBlockHeader);
        RwUInt32 xs = newBlockSize - newSize;

        if (xs < RXHEAPMINSPLIT)
        {
            HeapFreeBlocksDeleteEntry(heap, blockHdr->next->freeEntry);

            blockHdr->size = newBlockSize;
            blockHdr->next = blockHdr->next->next;

            if (blockHdr->next != NULL)
            {
                blockHdr->next->prev = blockHdr;
            }
        }
        else
        {
            rxHeapBlockHeader *shiftedPartition = (rxHeapBlockHeader *)((RwUInt8 *)block + newSize);

            shiftedPartition->freeEntry = blockHdr->next->freeEntry;
            shiftedPartition->size = blockHdr->next->size - delta;
            shiftedPartition->prev = blockHdr;
            shiftedPartition->next = blockHdr->next->next;

            if (shiftedPartition->next != NULL)
            {
                shiftedPartition->next->prev = shiftedPartition;
            }

            blockHdr->size = newSize;
            blockHdr->next = shiftedPartition;

            shiftedPartition->freeEntry->ptr = shiftedPartition;
            shiftedPartition->freeEntry->size = shiftedPartition->size;
        }

        return block;
    }
    else
    {
        void *newBlock = RxHeapAlloc(heap, newSize);

        if (newBlock != NULL)
        {
            memcpy(newBlock, block, blockHdr->size);

            RxHeapFree(heap, block);

            return newBlock;
        }

        RWERROR((E_RW_NOMEM, newSize));
        return NULL;
    }
}

// delta comes in already negated: HeapRealloc passes -delta, as only a negation at the call leaves the inlined copy's
// delta without a location, as in the original's DWARF (the PC 1.0 build negates it once in here instead, #2415)
static void *HeapReallocSmaller(RxHeap *heap, void *block, RwUInt32 newSize, rxHeapBlockHeader *blockHdr, RwInt32 delta)
{
    if (delta >= RXHEAPMINSPLIT)
    {
        rxHeapBlockHeader *newBlock;
        rxHeapFreeBlock *freeEntry = HeapFreeBlocksNewEntry(heap);

        if (freeEntry == NULL)
        {
            return block;
        }

        newBlock = (rxHeapBlockHeader *)((RwUInt8 *)block + newSize);

        newBlock->size = delta - sizeof(rxHeapBlockHeader);
        newBlock->prev = blockHdr;
        newBlock->next = blockHdr->next;
        newBlock->freeEntry = freeEntry;

        blockHdr->size = newSize;
        blockHdr->next = newBlock;

        if (newBlock->next != NULL)
        {
            newBlock->next->prev = newBlock;
        }

        freeEntry->ptr = newBlock;
        freeEntry->size = newBlock->size;
    }

    return block;
}

static void *HeapRealloc(RxHeap *heap, void *block, RwUInt32 newSize, RwBool allowCopy)
{
    void *result;
    rxHeapBlockHeader *blockHdr = (rxHeapBlockHeader *)block - 1;
    RwInt32 delta;

    newSize = (newSize + RXHEAPALIGNMASK) & ~RXHEAPALIGNMASK;

    delta = newSize - blockHdr->size;

    if (delta > 0)
    {
        result = HeapReallocLarger(heap, block, newSize, blockHdr, delta);
    }
    else
    {
        result = HeapReallocSmaller(heap, block, newSize, blockHdr, -delta);
    }

    return result;
}

void RxHeapFree(RxHeap *heap, void *block)
{
    rxHeapBlockHeader *blockHdr = (rxHeapBlockHeader *)block - 1;
    RwBool mergeBack;
    RwBool mergeFwd;

    mergeBack = (blockHdr->prev != NULL) && (blockHdr->prev->freeEntry != NULL);

    mergeFwd = (blockHdr->next != NULL) && (blockHdr->next->freeEntry != NULL);

    if (mergeBack == TRUE)
    {
        if (mergeFwd == TRUE)
        {
            HeapFreeBlocksDeleteEntry(heap, blockHdr->next->freeEntry);

            blockHdr->prev->size += blockHdr->size + blockHdr->next->size + 2 * sizeof(rxHeapBlockHeader);

            blockHdr->prev->freeEntry->size = blockHdr->prev->size;
            blockHdr->prev->next = blockHdr->next->next;
            if (blockHdr->next->next != NULL)
            {
                blockHdr->next->next->prev = blockHdr->prev;
            }
        }
        else
        {
            blockHdr->prev->size += blockHdr->size + sizeof(rxHeapBlockHeader);

            blockHdr->prev->freeEntry->size = blockHdr->prev->size;
            blockHdr->prev->next = blockHdr->next;
            if (blockHdr->next != NULL)
            {
                blockHdr->next->prev = blockHdr->prev;
            }
        }
    }
    else if (mergeFwd == TRUE)
    {
        blockHdr->size += blockHdr->next->size + sizeof(rxHeapBlockHeader);
        blockHdr->freeEntry = blockHdr->next->freeEntry;
        blockHdr->next->freeEntry->ptr = blockHdr;
        blockHdr->next->freeEntry->size = blockHdr->size;
        blockHdr->next = blockHdr->next->next;
        if (blockHdr->next != NULL)
        {
            blockHdr->next->prev = blockHdr;
        }
    }
    else
    {
        rxHeapFreeBlock *freeEntry = HeapFreeBlocksNewEntry(heap);

        if (freeEntry != NULL)
        {
            freeEntry->ptr = blockHdr;
            freeEntry->size = blockHdr->size;

            blockHdr->freeEntry = freeEntry;
        }
    }
}

void *RxHeapAlloc(RxHeap *heap, RwUInt32 size)
{
    size = (size + RXHEAPALIGNMASK) & ~RXHEAPALIGNMASK;

    {
        // searches the free blocks newest first; original bug: with none left (entriesUsed 0), it starts at
        // freeBlocks[-1] and n wraps
        RwUInt32 n = heap->entriesUsed;
        rxHeapFreeBlock *freeEntry = &heap->freeBlocks[n - 1];

        do
        {
            if (freeEntry->size >= size)
            {
                heap->dirty = TRUE;
                return HeapAllocFrom(heap, freeEntry, size);
            }

            freeEntry--;
        } while (--n);

        {
            rxHeapBlockHeader *blockHdr = HeapGrow(heap, size);

            if (blockHdr != NULL)
            {
                heap->dirty = TRUE;
                return HeapAllocFrom(heap, blockHdr->freeEntry, size);
            }
        }
    }

    RWERROR((E_RW_NOMEM, size));
    return NULL;
}

void *RxHeapRealloc(RxHeap *heap, void *block, RwUInt32 newSize, RwBool allowCopy)
{
    void *result;

    result = HeapRealloc(heap, block, newSize, allowCopy);

    return result;
}

RwBool _rxHeapReset(RxHeap *heap)
{
    rxHeapSuperBlockDescriptor *prev;
    rxHeapSuperBlockDescriptor *iter;

    heap->entriesUsed = 0;

    prev = NULL;

    for (iter = heap->head->next; iter != NULL; iter = iter->next)
    {
        if (!HeapSuperBlockReset(iter, prev, heap))
        {
            return FALSE;
        }

        if (prev == NULL)
        {
            heap->headBlock = (rxHeapBlockHeader *)iter->start;
        }

        prev = iter;
    }

    iter = heap->head;

    if (!HeapSuperBlockReset(iter, prev, heap))
    {
        return FALSE;
    }

    if (prev == NULL)
    {
        heap->headBlock = (rxHeapBlockHeader *)iter->start;
    }

    heap->dirty = FALSE;

    return TRUE;
}

void RxHeapDestroy(RxHeap *heap)
{
    if (heap != NULL)
    {
        rxHeapSuperBlockDescriptor *superBlock;

        if (heap->freeBlocks != NULL)
        {
            RwFree(heap->freeBlocks);
            heap->freeBlocks = NULL;
        }

        superBlock = heap->head;

        while (superBlock != NULL)
        {
            rxHeapSuperBlockDescriptor *const next = superBlock->next;

            HeapSuperBlockDestroy(superBlock);
            superBlock = next;
        }

        RwFree(heap);
    }
}

RxHeap *RxHeapCreate(RwUInt32 size)
{
    RxHeap *heap;

    if (size < RXHEAPMINSIZE)
    {
        size = RXHEAPMINSIZE;
    }

    heap = (RxHeap *)RwMalloc(sizeof(RxHeap), 0);

    if (heap != NULL)
    {
        rxHeapSuperBlockDescriptor *superBlock;

        size = (size + RXHEAPALIGNMASK) & ~RXHEAPALIGNMASK;

        // 128 on armv7, 176 on arm64: three block headers (HeapSuperBlockReset's begin, principal and end) and the
        // smallest allocation. The spelling is ours; it's the one that gives both builds' numbers.
        if (size < 3 * sizeof(rxHeapBlockHeader) + RXHEAPMINBLOCK)
        {
            size = 3 * sizeof(rxHeapBlockHeader) + RXHEAPMINBLOCK;
        }

        superBlock = HeapSuperBlockCreate(size);

        if (superBlock != NULL)
        {
            heap->superBlockSize = size;
            heap->head = superBlock;

            heap->freeBlocks = NULL;
            heap->entriesAlloced = 0;

            heap->entriesUsed = 0;
            heap->dirty = TRUE;

            if (_rxHeapReset(heap))
            {
                return heap;
            }

            HeapSuperBlockDestroy(superBlock);
        }

        RwFree(heap);
    }

    return NULL;
}
