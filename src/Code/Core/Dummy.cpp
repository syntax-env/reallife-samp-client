#include "Dummy.h"
#include "Pools.h"

CDummy::CDummy()
{
    SetTypeDummy();
}

CDummy::~CDummy()
{
}

void *CDummy::operator new(size_t nSize)
{
    return CPools::GetDummyPool().New();
}

void CDummy::operator delete(void *pVoid)
{
    CPools::GetDummyPool().Delete((CDummy *)pVoid);
}

// original bug: both checks accept GetSize() itself, one slot past the pool (<= rather than <)
bool IsDummyPointerValid(CDummy *pDummy)
{
    if (!IsDummyPointerValid_NotInWorld(pDummy))
        return false;
    return true;
}

bool IsDummyPointerValid_NotInWorld(CDummy *pDummy)
{
    if (!pDummy)
        return false;
    Int32 Index = CPools::GetDummyPool().GetJustIndex(pDummy);
    return Index >= 0 && Index <= CPools::GetDummyPool().GetSize();
}
