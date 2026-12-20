#include "p2resort.h"

#include <stddef.h>

#define KEY(_p) (*(RwUInt32 *)((_p) + elementKeyOffset))

#define SWAPELEMENTS(_a, _b, _size) \
    { \
        RwUInt8 *_l = (_a); \
        RwUInt8 *_r = (_b); \
        RwUInt32 _elementSize = (_size); \
\
        while (_elementSize >= sizeof(RwUInt32)) \
        { \
            RwUInt32 t0, t1; \
\
            t0 = *(RwUInt32 *)_l; \
            t1 = *(RwUInt32 *)_r; \
            *(RwUInt32 *)_r = t0; \
            *(RwUInt32 *)_l = t1; \
            _l += sizeof(RwUInt32); \
            _r += sizeof(RwUInt32); \
            _elementSize -= sizeof(RwUInt32); \
        } \
    }

static RwUInt32 _msbitpos(RwUInt32 un)
{
    {
        RwUInt32 pos = 0;

        while (un >>= 1)
        {
            pos++;
        }

        return pos;
    }
}

typedef struct tagStackEntry StackEntry;
struct tagStackEntry
{
    RwUInt8 *l;
    RwUInt8 *r;
    RwUInt32 bit;
};

#define PUSH(_l, _r, _bit) \
    { \
        stackptr->l = (_l); \
        stackptr->r = (_r); \
        stackptr->bit = (_bit); \
        stackptr++; \
    }

#define POP(_l, _r, _bit) \
    { \
        stackptr--; \
        (_l) = stackptr->l; \
        (_r) = stackptr->r; \
        (_bit) = stackptr->bit; \
    }

// From the line table: the stack pushes and pops are one line each (107:5, 111:9, 169:21); the three loops are
// do-whiles (their branches carry the closing braces' columns: 149:13, 176:9, 182:5); the bit is shifted in the if's
// condition (153:17 and 153:34). The original's columns are one level shallower from the savel/saver block on, but
// the DWARF's block for them leaves out the pop (its ranges match this layout).
// A radix exchange sort: each partition is split on one key bit, from the highest down, with an explicit stack of
// deferred partitions; partitions of fewer than 6 elements are left for the insertion sort that follows.
static void _repartition(RwUInt8 *l, RwUInt8 *r, RwUInt32 elementSize, RwUInt32 elementKeyOffset,
                         RwUInt32 partitioningBit)
{
    StackEntry stack[32], *stackptr;

    stackptr = stack;
    PUSH(l, r, partitioningBit);

    do
    {
        POP(l, r, partitioningBit);

        {
            RwUInt8 *savel, *saver;

            savel = l;

            do
            {
                saver = r;

                do
                {
                    while (!(KEY(l) & partitioningBit))
                    {
                        l += elementSize;

                        if (l > r)
                        {
                            goto partitioned;
                        }
                    }

                    while (KEY(r) & partitioningBit)
                    {
                        r -= elementSize;

                        if (l > r)
                        {
                            goto partitioned;
                        }
                    }

                    SWAPELEMENTS(l, r, elementSize);

                    l += elementSize;
                    r -= elementSize;
                } while (l <= r);

            partitioned:
                if ((partitioningBit >>= 1) == 0)
                {
                    break;
                }

                {
                    RwUInt8 *defer_l = r + elementSize;
                    RwUInt8 *defer_r = saver;

                    if (defer_r >= defer_l + 5 * elementSize)
                    {
                        PUSH(defer_l, defer_r, partitioningBit);
                    }

                    r = l - elementSize;
                    l = savel;
                }
            } while (r >= savel + 5 * elementSize);
        }
    } while (stackptr != stack);
}

// One line holds the outer loop's += (column 21) and its decrement (column 37): the advance and the test are the
// while's condition, so the caller passes the whole count.
static void _insertionsort(RwUInt8 *elements, RwUInt32 numElements, RwUInt32 elementSize, RwUInt32 elementKeyOffset)
{
    while (elements += elementSize, --numElements)
    {
        RwUInt32 keyToPlace;
        RwUInt8 *p;

        keyToPlace = KEY(elements);

        p = elements;

        while (KEY(p - elementSize) > keyToPlace)
        {
            SWAPELEMENTS(p - elementSize, p, elementSize);
            p -= elementSize;
        }
    }
}

void _rx_rxRadixExchangeSort(void *elements, RwUInt32 numElements, RwUInt32 elementSize, RwUInt32 elementKeyOffset,
                             RwUInt32 keyLo, RwUInt32 keyHi)
{
    if (elements == NULL || elementKeyOffset + sizeof(RwUInt32) > elementSize || keyLo >= keyHi)
    {
        // Nothing here: the function has one return, at its end (the epilogue carries its line, column 5).
    }
    else
    {
        if (numElements >= 6)
        {
            _repartition((RwUInt8 *)elements, (RwUInt8 *)elements + (numElements - 1) * elementSize, elementSize,
                         elementKeyOffset, 1 << _msbitpos(keyHi));
        }

        if (numElements >= 2)
        {
            RwUInt32 i;
            RwUInt32 minKeyIndex, minKey;

            minKeyIndex = numElements - 1;
            if (minKeyIndex > 4)
            {
                minKeyIndex = 4;
            }

            minKey = KEY((RwUInt8 *)elements + minKeyIndex * elementSize);

            i = minKeyIndex - 1;

            do
            {
                RwUInt32 key;

                key = KEY((RwUInt8 *)elements + i * elementSize);

                if (key < minKey)
                {
                    minKey = key;
                    minKeyIndex = i;
                }
            } while (i--);

            if (minKeyIndex != 0)
            {
                SWAPELEMENTS((RwUInt8 *)elements, (RwUInt8 *)elements + minKeyIndex * elementSize, elementSize);
            }

            _insertionsort((RwUInt8 *)elements, numElements, elementSize, elementKeyOffset);
        }
    }

    return;
}

void _rxSelectionSort(void *elements, RwUInt32 numElements, RwUInt32 elementSize, RwUInt32 elementKeyOffset,
                      RwUInt32 keyLo, RwUInt32 keyHi)
{
    if (elements == NULL || elementKeyOffset + sizeof(RwUInt32) > elementSize || keyLo >= keyHi || numElements <= 1)
    {
        // As in _rx_rxRadixExchangeSort: one return, at the end.
    }
    else
    {
        RwUInt8 *elem = (RwUInt8 *)elements;

        do
        {
            RwUInt32 minKey = *(RwUInt32 *)(elem + elementKeyOffset);
            RwUInt8 *minKeyPtr = NULL;
            RwUInt8 *scan = elem;
            RwUInt32 n;

            // Counts down: the DWARF's location list for n starts in the register holding numElements - 1 (then its
            // spill slot), and the line table's columns fit `=` at 20 and `!=` at 41. An up-counting
            // `n < numElements - 1` can't give this code: IndVarSimplify's LFTR expands its limit (an IV of the outer
            // loop) literally, as a second outer IV, since its rewriter runs with canonical mode off (#1023). The PC
            // 1.0 build keeps scan at elem + elementSize and steps it at the end of the body (#2428); here that form
            // gives other code (8 bytes longer on armv7), so scan steps first.
            for (n = numElements - 1; n != 0; n--)
            {
                RwUInt32 key;

                scan += elementSize;
                key = *(RwUInt32 *)(scan + elementKeyOffset);

                if (key < minKey)
                {
                    minKey = key;
                    minKeyPtr = scan;
                }
            }

            if (minKeyPtr)
            {
                SWAPELEMENTS(minKeyPtr, elem, elementSize);
            }
        } while (elem += elementSize, --numElements);
    }

    return;
}
