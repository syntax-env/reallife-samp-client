#pragma once

#include "../Core/dma.h"

struct ChunkHeader
{
    Char Type[4];
    UInt32 Size;
};
