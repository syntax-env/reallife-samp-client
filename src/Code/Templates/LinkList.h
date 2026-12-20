#pragma once

#include <stddef.h>
#include "../Core/dma.h"

template <typename T>
class CLinkList;

template <typename T>
class CLink
{
public:
    void Insert(CLink<T> *pLink)
    {
        pLink->m_pNext = m_pNext;
        m_pNext->m_pPrev = pLink;
        pLink->m_pPrev = this;
        m_pNext = pLink;
    }
    void Remove()
    {
        m_pNext->m_pPrev = m_pPrev;
        m_pPrev->m_pNext = m_pNext;
    }
    CLink<T> *GetPrevious() const { return m_pPrev; }
    CLink<T> *GetNext() const { return m_pNext; }
    T item;
private:
    friend class CLinkList<T>;
    CLink<T> *m_pPrev;
    CLink<T> *m_pNext;
};

template <typename T>
class CLinkList
{
public:
    CLinkList() { m_pStore = NULL; }
    void Init(int32 size)
    {
        m_pStore = new CLink<T>[size];
        m_firstLink.m_pNext = &m_lastLink;
        m_lastLink.m_pPrev = &m_firstLink;
        m_firstFreeLink.m_pNext = &m_lastFreeLink;
        m_lastFreeLink.m_pPrev = &m_firstFreeLink;
        while (size--)
            m_firstFreeLink.Insert(&m_pStore[size]);
    }
    void Shutdown()
    {
        delete[] m_pStore;
        m_pStore = NULL;
    }
    // its copies record the local pLink (LinkList.h:128) and no GetNext (CVisibilityPlugins::InitAlphaAtomicList)
    void Clear()
    {
        CLink<T> *pLink = m_firstLink.m_pNext;
        while (pLink != &m_lastLink)
        {
            Remove(pLink);
            pLink = m_firstLink.m_pNext;
        }
    }
    // its copies record the local pNewLink (LinkList.h:140) and no GetNext (CPed::Render)
    CLink<T> *Insert(const T &item)
    {
        CLink<T> *pNewLink = m_firstFreeLink.m_pNext;
        if (pNewLink == &m_lastFreeLink)
            return NULL;
        pNewLink->item = item;
        pNewLink->Remove();
        m_firstLink.Insert(pNewLink);
        return pNewLink;
    }
    CLink<T> *InsertSorted(const T &item)
    {
        CLink<T> *pLink;
        for (pLink = m_firstLink.m_pNext; pLink != &m_lastLink; pLink = pLink->m_pNext)
        {
            if (pLink->item >= item)
                break;
        }
        CLink<T> *pNewLink = m_firstFreeLink.m_pNext;
        if (pNewLink != &m_lastFreeLink)
        {
            pNewLink->item = item;
            pNewLink->Remove();
            pLink->m_pPrev->Insert(pNewLink);
            return pNewLink;
        }
        return NULL;
    }
    void Remove(CLink<T> *pLink)
    {
        pLink->Remove();
        m_firstFreeLink.Insert(pLink);
    }
    CLink<T> *GetFirst() { return &m_firstLink; }
    CLink<T> *GetLast() { return &m_lastLink; }
    int32 GetNumFree();
    int32 GetNumUsed();
private:
    CLink<T> m_firstLink;
    CLink<T> m_lastLink;
    CLink<T> m_firstFreeLink;
    CLink<T> m_lastFreeLink;
    CLink<T> *m_pStore;
};
