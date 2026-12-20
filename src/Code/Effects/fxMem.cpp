#include "fxMem.h"
#include "../RwStuff/MemoryMgr.h"

#include <string.h>

#define FX_MEMORY_POOL_SIZE (512 * 1024)  // name ours, not the original's (unconfirmed)

FxMemoryPool_c::FxMemoryPool_c()
{
}

FxMemoryPool_c::~FxMemoryPool_c()
{
}

bool8 FxMemoryPool_c::Init()
{
    m_size = FX_MEMORY_POOL_SIZE;
    m_currByte = 0;

    m_pMem = (uint8 *)CMemoryMgr::Malloc(m_size);

    if (m_pMem == NULL)
        return false;

    memset(m_pMem, 0, m_size);

    return true;
}

void FxMemoryPool_c::Exit()
{
    if (m_pMem)
        CMemoryMgr::Free(m_pMem);
}

void FxMemoryPool_c::Reset()
{
    m_currByte = 0;
}

uint8 *FxMemoryPool_c::GetMem(int32 numBytes, int32 alignment)
{
    int32 rem = m_currByte % alignment;
    if (rem > 0)
        m_currByte += alignment - rem;

    // The line table has this sum on its own line (123, between the alignment and pMem) on both architectures, and
    // arm64's code keeps that order: a check whose body compiles to nothing in this build (unconfirmed what it held).
    if (m_currByte + numBytes > m_size)
    {
    }

    uint8 *pMem = &m_pMem[m_currByte];
    m_currByte += numBytes;

    return pMem;
}

void FxMemoryPool_c::Optimise()
{
}
