#include "AEStreamTransformer.h"

void CAEStreamTransformer::Initialise()
{
    // The key, last byte first. The original's copy loop was vectorized into one 16-byte iteration (the DWARF's `i` is
    // 0, then 1 after the store), so its load and store can't share a stride: a same-stride copy (`key[i] = temp[i]`)
    // becomes a memcpy in loop idiom, loaded from .rodata. A reversed copy is one form that fits, with the store at
    // the `=`'s column (20:10); the binary can't tell it from another transform of `temp[i]` or from this file built
    // with -fno-builtin, which give the same code and DWARF.
    unsigned char temp[16] = {0xf1, 0xff, 0xe8, 0x9d, 0x23, 0xd7, 0xb0, 0x48,
                              0xf3, 0x14, 0xa8, 0x9a, 0xa1, 0xc4, 0x3a, 0xea};

    for (int i = 0; i < 16; i++)
    {
        key[i] = temp[15 - i];
    }
}

void CAEStreamTransformer::TransformBuffer(void *buffer, unsigned long bufferSize, unsigned long virtualOffset)
{
    unsigned long offset = virtualOffset;
    for (unsigned long i = 0; i < bufferSize; i++)
    {
        ((unsigned char *)buffer)[i] ^= key[offset & 0xf];
        offset++;
    }
}
