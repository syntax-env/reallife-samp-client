// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>
#include "pathfind.h"
#include "../Maths/Vector.h"
#include "../Task/TaskAnims.h"

class CPointRoute
{
    // the DWARF's anonymous enum in the class (Route.h line 34)
    enum
    {
        MAX_NUM_ROUTE_ELEMENTS = 8
    };

    int m_iRouteSize;
    CVector m_routePoints[MAX_NUM_ROUTE_ELEMENTS];
public:
    CPointRoute()
        : m_iRouteSize(0)
    {
    }
    CPointRoute(const CPointRoute &src) { From(src); }
    CPointRoute &operator=(const CPointRoute &src)
    {
        From(src);
        return *this;
    }
    // the body is a guess from the code its users left: only the used points are copied
    void From(const CPointRoute &src)
    {
        m_iRouteSize = src.m_iRouteSize;
        for (int i = 0; i < m_iRouteSize; i++)
            m_routePoints[i] = src.m_routePoints[i];
    }
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    bool operator==(const CPointRoute &src) const
    {
        if (m_iRouteSize != src.m_iRouteSize)
            return false;
        for (int i = 0; i < m_iRouteSize; i++)
        {
            if (m_routePoints[i] != src.m_routePoints[i])
                return false;
        }
        return true;
    }
    bool operator!=(const CPointRoute &src) const { return !(*this == src); }
    void Clear() { m_iRouteSize = 0; }
    bool Add(const CVector &routeElement)
    {
        if (m_iRouteSize < MAX_NUM_ROUTE_ELEMENTS)
        {
            m_routePoints[m_iRouteSize] = routeElement;
            m_iRouteSize++;
            return true;
        }
        return false;
    }
    const CVector &Get(const int i) const { return m_routePoints[i]; }
    int GetSize() const { return m_iRouteSize; }
    // the DWARF's shape (as CPatrolRoute's): i0 and i1 at function scope, a non-const a in the loop's block
    void Reverse()
    {
        int i0 = 0;
        int i1 = m_iRouteSize - 1;
        while (i0 < i1)
        {
            CVector a = m_routePoints[i0];
            m_routePoints[i0] = m_routePoints[i1];
            m_routePoints[i1] = a;
            i0++;
            i1--;
        }
    }
    void Remove(const int index)
    {
        for (int i = index; i < m_iRouteSize - 1; i++)
            m_routePoints[i] = m_routePoints[i + 1];
        m_iRouteSize--;
    }
};

class CPatrolRoute
{
    // the DWARF's anonymous enum in the class (Route.h line 211)
    enum
    {
        MAX_NUM_ROUTE_ELEMENTS = 8
    };

    int m_iRouteSize;
    CAnimNameDescriptor m_anims[MAX_NUM_ROUTE_ELEMENTS];
    CVector m_routePoints[MAX_NUM_ROUTE_ELEMENTS];
public:
    CPatrolRoute()
        : m_iRouteSize(0)
    {
        // the default constructors' clears are dead stores after these (no code of theirs is left)
        for (int i = 0; i < MAX_NUM_ROUTE_ELEMENTS; i++)
            m_anims[i].Clear();
    }
    ~CPatrolRoute() {}
    CPatrolRoute &operator=(const CPatrolRoute &src)
    {
        From(src);
        return *this;
    }
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    bool operator==(const CPatrolRoute &src) const
    {
        if (m_iRouteSize != src.m_iRouteSize)
            return false;
        for (int i = 0; i < m_iRouteSize; i++)
        {
            if (m_routePoints[i] != src.m_routePoints[i])
                return false;
            if (m_anims[i] != src.m_anims[i])
                return false;
        }
        return true;
    }
    bool operator!=(const CPatrolRoute &src) const { return !(*this == src); }
    void From(const CPatrolRoute &src)
    {
        m_iRouteSize = src.m_iRouteSize;
        for (int i = 0; i < m_iRouteSize; i++)
        {
            m_routePoints[i] = src.m_routePoints[i];
            m_anims[i] = src.m_anims[i];
        }
    }
    void Clear() { m_iRouteSize = 0; }
    bool Add(const CVector &routeElement, const CAnimNameDescriptor &animNameDescriptor)
    {
        if (m_iRouteSize >= MAX_NUM_ROUTE_ELEMENTS)
            return false;
        m_routePoints[m_iRouteSize] = routeElement;
        m_anims[m_iRouteSize] = animNameDescriptor;
        m_iRouteSize++;
        return true;
    }
    const CVector &Get(const int i) const { return m_routePoints[i]; }
    const CAnimNameDescriptor &GetAnim(const int i) const { return m_anims[i]; }
    int GetSize() const { return m_iRouteSize; }
    void Reverse()
    {
        int i0 = 0;
        int i1 = m_iRouteSize - 1;
        while (i0 < i1)
        {
            CVector a = m_routePoints[i0];
            m_routePoints[i0] = m_routePoints[i1];
            m_routePoints[i1] = a;
            CAnimNameDescriptor b = m_anims[i0];
            m_anims[i0] = m_anims[i1];
            m_anims[i1] = b;
            i0++;
            i1--;
        }
    }
};

class CNodeRoute
{
    // the DWARF's anonymous enum in the class (Route.h line 384)
    enum
    {
        MAX_NUM_ROUTE_ELEMENTS = 8
    };

    int m_iRouteSize;
    CNodeAddress m_routePoints[MAX_NUM_ROUTE_ELEMENTS];
public:
    CNodeRoute()
        : m_iRouteSize(0)
    {
    }
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    void Clear() { m_iRouteSize = 0; }
    bool Add(const CNodeAddress &routeElement)
    {
        if (m_iRouteSize < MAX_NUM_ROUTE_ELEMENTS)
        {
            m_routePoints[m_iRouteSize] = routeElement;
            m_iRouteSize++;
            return true;
        }
        return false;
    }
    const CNodeAddress &Get(const int i) const { return m_routePoints[i]; }
    int GetSize() const { return m_iRouteSize; }
    void SetSize(const int iSize)
    {
        if (iSize <= MAX_NUM_ROUTE_ELEMENTS)
            m_iRouteSize = iSize;
    }
    // the DWARF's shape (as CPatrolRoute's): i0 and i1 at function scope, a non-const a in the loop's block
    void Reverse()
    {
        int i0 = 0;
        int i1 = m_iRouteSize - 1;
        while (i0 < i1)
        {
            CNodeAddress a = m_routePoints[i0];
            m_routePoints[i0] = m_routePoints[i1];
            m_routePoints[i1] = a;
            i0++;
            i1--;
        }
    }
};
