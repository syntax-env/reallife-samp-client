#pragma once

#include "../Core/dma.h"

template <typename T, int SIZE>
class CStore
{
public:
    CStore() { m_nextItem = 0; }
    void Init() { m_nextItem = 0; }
    T *GetNextItem() { return &m_storeArray[m_nextItem++]; }
    T &operator[](int32 i) { return m_storeArray[i]; }
    int32 GetItemsUsed() { return m_nextItem; }
    void SetItemsUsed(int32 num) { m_nextItem = num; }
    void ForAllItemsUsed(void (T::*func)())
    {
        for (int32 i = 0; i < m_nextItem; i++)
            (m_storeArray[i].*func)();
    }
    void ForAllItems(void (T::*func)());
    T *FirstElement() { return m_storeArray; }
private:
    int32 m_nextItem;
    T m_storeArray[SIZE];
};
