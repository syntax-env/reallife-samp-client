#include "resmem.h"
#include "../../../../OSWrapper/arch64define.h"

#include <string.h>

enum rwResHeapBlockFlags
{
    rwRESHEAP_BLOCKUSED = 1,
    rwRESHEAPFLAGFORCEENUMSIZEINT = 2147483647,
};

typedef rwResHeapBlockFlags rwResHeapBlockFlags;

// names ours, not the original's (unconfirmed)
// Blocks and sizes are aligned to this plus one (the mask); a heap needs room for one block this big
#define rwRESHEAPALIGNMASK 31
#define rwRESHEAPMINBLOCK 32
// A block is split, or a reallocation moves, only with more than this left over
#define rwRESHEAPMINSPLIT 64

typedef struct rwResHeapBlockHeader rwResHeapBlockHeader;

typedef struct rwResHeapHeader rwResHeapHeader;

struct rwResHeapHeader
{
    rwResHeapBlockHeader *firstBlock;
    rwResHeapBlockHeader *firstFreeBlock;
};

struct rwResHeapBlockHeader
{
    rwResHeapHeader *heap;
    rwResHeapBlockHeader *next;
    rwResHeapBlockHeader *prev;
    RwUInt32 size;
    rwResHeapBlockFlags flags;
    RwUInt32 pad[3];
};

static void splitBlock(rwResHeapBlockHeader *block, RwUInt32 size)
{
    rwResHeapBlockHeader *newBlock = (rwResHeapBlockHeader *)((RwUInt8 *)block + size + sizeof(rwResHeapBlockHeader));

    if (block->next && !(block->next->flags & rwRESHEAP_BLOCKUSED))
    {
        newBlock->next = block->next->next;
        newBlock->size = block->size - size + block->next->size;
    }
    else
    {
        newBlock->next = block->next;
        newBlock->size = block->size - size - sizeof(rwResHeapBlockHeader);
    }

    block->next = newBlock;
    newBlock->flags = (rwResHeapBlockFlags)0;
    newBlock->prev = block;

    if (newBlock->next)
    {
        newBlock->next->prev = newBlock;
    }

    block->size = size;
    newBlock->heap = block->heap;
}

RwBool _rwResHeapInit(void *resHeap, RwUInt32 size)
{
    rwResHeapHeader *heapInfo = (rwResHeapHeader *)resHeap;
    rwResHeapBlockHeader *firstBlock;
    RwInt32 blockSize;

    u_native start = ((u_native)resHeap + sizeof(rwResHeapHeader) + rwRESHEAPALIGNMASK) & ~rwRESHEAPALIGNMASK;
    u_native end = ((u_native)resHeap + size) & ~rwRESHEAPALIGNMASK;

    blockSize = end - start - sizeof(rwResHeapBlockHeader);

    if (blockSize < rwRESHEAPMINBLOCK)
    {
        return FALSE;
    }

    firstBlock = (rwResHeapBlockHeader *)start;
    firstBlock->heap = heapInfo;
    firstBlock->prev = NULL;
    firstBlock->next = NULL;
    firstBlock->flags = (rwResHeapBlockFlags)0;
    firstBlock->size = blockSize;

    heapInfo->firstBlock = firstBlock;
    heapInfo->firstFreeBlock = firstBlock;

    return TRUE;
}

RwBool _rwResHeapClose(void *resHeap)
{
    return TRUE;
}

void _rwResHeapFree(void *memory)
{
    rwResHeapBlockHeader *block = (rwResHeapBlockHeader *)memory - 1;
    rwResHeapBlockHeader *prevBlock = block->prev;
    rwResHeapBlockHeader *nextBlock = block->next;

    block->flags = (rwResHeapBlockFlags)0;

    if (!block->heap->firstFreeBlock || block < block->heap->firstFreeBlock)
    {
        block->heap->firstFreeBlock = block;
    }

    if (prevBlock && !(prevBlock->flags & rwRESHEAP_BLOCKUSED))
    {
        prevBlock->next = nextBlock;

        if (nextBlock)
        {
            nextBlock->prev = prevBlock;
        }

        prevBlock->size += block->size + sizeof(rwResHeapBlockHeader);
        block = prevBlock;
    }

    if (nextBlock && !(nextBlock->flags & rwRESHEAP_BLOCKUSED))
    {
        block->next = nextBlock->next;

        if (nextBlock->next)
        {
            nextBlock->next->prev = block;
        }

        block->size += nextBlock->size + sizeof(rwResHeapBlockHeader);
    }
}

void *_rwResHeapAlloc(void *resHeap, RwUInt32 size)
{
    rwResHeapHeader *heapInfo = (rwResHeapHeader *)resHeap;
    rwResHeapBlockHeader *curBlock, *targetBlock;

    size = (size + rwRESHEAPALIGNMASK) & ~rwRESHEAPALIGNMASK;

    targetBlock = NULL;
    curBlock = heapInfo->firstFreeBlock;

    while (curBlock)
    {
        if (!(curBlock->flags & rwRESHEAP_BLOCKUSED) && curBlock->size >= size)
        {
            if (!targetBlock || curBlock->size < targetBlock->size)
            {
                targetBlock = curBlock;
            }
        }

        curBlock = curBlock->next;
    }

    if (!targetBlock)
    {
        return NULL;
    }

    if (targetBlock->size > size + rwRESHEAPMINSPLIT)
    {
        splitBlock(targetBlock, size);
    }

    if (targetBlock == heapInfo->firstFreeBlock)
    {
        curBlock = targetBlock;

        do
        {
            curBlock = curBlock->next;
            heapInfo->firstFreeBlock = curBlock;
        } while (curBlock && (curBlock->flags & rwRESHEAP_BLOCKUSED));
    }

    targetBlock->flags = rwRESHEAP_BLOCKUSED;

    return targetBlock + 1;
}

void *_rwResHeapCalloc(void *resHeap, RwUInt32 num, RwUInt32 size)
{
    void *mem = _rwResHeapAlloc(resHeap, num * size);

    if (mem)
    {
        memset(mem, 0, num * size);
    }

    return mem;
}

void *_rwResHeapRealloc(void *memory, RwUInt32 size)
{
    rwResHeapBlockHeader *block = (rwResHeapBlockHeader *)memory - 1;

    size = (size + rwRESHEAPALIGNMASK) & ~rwRESHEAPALIGNMASK;

    if (size <= block->size)
    {
        if (block->size > size + rwRESHEAPMINSPLIT)
        {
            rwResHeapHeader *heap = block->heap;

            splitBlock(block, size);

            if (!heap->firstFreeBlock || block->next < heap->firstFreeBlock)
            {
                heap->firstFreeBlock = block->next;
            }
        }
    }
    else
    {
        RwUInt32 sizeAfter;
        RwUInt32 sizeNeeded;

        sizeNeeded = size - block->size;
        sizeAfter = 0;

        if (block->next && !(block->next->flags & rwRESHEAP_BLOCKUSED))
        {
            sizeAfter = block->next->size + sizeof(rwResHeapBlockHeader);
        }

        if (sizeAfter >= sizeNeeded)
        {
            rwResHeapHeader *heap = block->heap;

            if (sizeNeeded + rwRESHEAPMINSPLIT >= sizeAfter)
            {
                if (block->next == heap->firstFreeBlock)
                {
                    do
                    {
                        heap->firstFreeBlock = heap->firstFreeBlock->next;
                    } while (heap->firstFreeBlock && (heap->firstFreeBlock->flags & rwRESHEAP_BLOCKUSED));
                }

                block->next = block->next->next;

                if (block->next)
                {
                    block->next->prev = block;
                }

                block->size += sizeAfter;
            }
            else
            {
                rwResHeapBlockHeader *newBlock;

                newBlock = (rwResHeapBlockHeader *)((RwUInt8 *)memory + size);

                newBlock->next = block->next->next;
                newBlock->prev = block;
                newBlock->size = sizeAfter - sizeNeeded - sizeof(rwResHeapBlockHeader);
                newBlock->heap = block->heap;
                newBlock->flags = (rwResHeapBlockFlags)0;

                if (block->next == heap->firstFreeBlock)
                {
                    heap->firstFreeBlock = newBlock;
                }

                block->next = newBlock;

                if (newBlock->next)
                {
                    newBlock->next->prev = newBlock;
                }

                /* Last in each branch: InstCombine merges the two stores into one at the join (the split path's has
                 * no line row of its own). The return here places that join right after this branch in the IR, as
                 * in the original; without it the join is the cleanup block at the end of the function, BranchFolder
                 * moves it after the other branch and the newBlock->next test isn't if-converted (2 bytes short).
                 * `memory = newMem;` in place of the copy path's `return newMem;` gives the same code and DWARF. */
                block->size = size;
            }

            return memory;
        }
        else
        {
            void *newMem = _rwResHeapAlloc(block->heap, size);

            if (!newMem)
            {
                return NULL;
            }

            {
                RwUInt32 numWords = block->size >> 2;
                RwUInt32 *src = (RwUInt32 *)memory;
                RwUInt32 *dst = (RwUInt32 *)newMem;

                while (numWords--)
                {
                    *dst++ = *src++;
                }

                _rwResHeapFree(memory);
            }

            return newMem;
        }
    }

    return memory;
}

RwBool _rwResHeapGetStats(void *resHeap, RwUInt32 *totalAllocated, RwUInt32 *totalFree, RwUInt32 *largestAllocated,
                          RwUInt32 *largestFree, RwUInt32 *smallestAllocated, RwUInt32 *smallestFree)
{
    rwResHeapHeader *heapInfo = (rwResHeapHeader *)resHeap;
    rwResHeapBlockHeader *curBlock;

    *totalAllocated = 0;
    *totalFree = 0;
    *largestAllocated = 0;
    *largestFree = 0;
    *smallestAllocated = 0xFFFFFFFF;
    *smallestFree = 0xFFFFFFFF;

    curBlock = heapInfo->firstBlock;

    while (curBlock)
    {
        if (curBlock->flags & rwRESHEAP_BLOCKUSED)
        {
            *totalAllocated += curBlock->size;

            if (curBlock->size < *smallestAllocated)
            {
                *smallestAllocated = curBlock->size;
            }

            if (curBlock->size > *largestAllocated)
            {
                *largestAllocated = curBlock->size;
            }
        }
        else
        {
            *totalFree += curBlock->size;

            if (curBlock->size < *smallestFree)
            {
                *smallestFree = curBlock->size;
            }

            if (curBlock->size > *largestFree)
            {
                *largestFree = curBlock->size;
            }
        }

        curBlock = curBlock->next;
    }

    return TRUE;
}
