#include "PtrList.h"
#include "Pools.h"

void *CPtrNodeSingleLink::operator new(size_t nSize)
{
    return CPools::GetPtrNodeSingleLinkPool().New();
}

void CPtrNodeSingleLink::operator delete(void *pVoid)
{
    CPools::GetPtrNodeSingleLinkPool().Delete((CPtrNodeSingleLink *)pVoid);
}

void *CPtrNodeDoubleLink::operator new(size_t nSize)
{
    return CPools::GetPtrNodeDoubleLinkPool().New();
}

void CPtrNodeDoubleLink::operator delete(void *pVoid)
{
    CPools::GetPtrNodeDoubleLinkPool().Delete((CPtrNodeDoubleLink *)pVoid);
}

void CPtrListSingleLink::Flush()
{
    CPtrNodeSingleLink *pNode = (CPtrNodeSingleLink *)m_pHead;
    while (pNode)
    {
        CPtrNodeSingleLink *pOldNode = pNode;
        pNode = (CPtrNodeSingleLink *)pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}

void CPtrListDoubleLink::Flush()
{
    CPtrNodeDoubleLink *pNode = (CPtrNodeDoubleLink *)m_pHead;
    while (pNode)
    {
        CPtrNodeDoubleLink *pOldNode = pNode;
        pNode = (CPtrNodeDoubleLink *)pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}

Int32 CPtrList::CountElements()
{
    Int32 Result = 0;
    CPtrNode *pNode;

    for (pNode = GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
        Result++;
    return Result;
}

bool CPtrList::IsMemberOfList(void *pMember)
{
    CPtrNode *pNode;

    for (pNode = GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
    {
        if (pNode->GetPtr() == pMember)
            return true;
    }
    return false;
}
