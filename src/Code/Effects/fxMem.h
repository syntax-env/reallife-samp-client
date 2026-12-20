// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"

class FxMemoryPool_c
{
    uint8 *m_pMem;
    uint32 m_size;
    uint32 m_currByte;
public:
    FxMemoryPool_c();
    ~FxMemoryPool_c();
    bool8 Init();
    void Exit();
    uint8 *GetMem(int32 numBytes, int32 alignment);
    void Optimise();
    void Reset();
};
