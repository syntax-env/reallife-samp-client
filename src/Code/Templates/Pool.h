#pragma once

#include <stddef.h>
#include "../Core/Endianness.h"
#include "../Core/dma.h"

template <typename T, typename S>
class CPool
{
public:
    typedef T ReturnType;
    typedef uint8 StorageType[sizeof(S)];
protected:
    StorageType *m_aStorage;
    uint8 *m_aFlags;
    int32 m_nSize;
    int32 m_nFreeIndex;
    bool m_bOwnsArrays;
    bool m_bDealWithNoMemory;
public:
    CPool(const char *pName)
    {
        m_aStorage = NULL;
        m_aFlags = NULL;
        m_nSize = 0;
        m_nFreeIndex = 0;
    }
    CPool(int32 nSize, const char *pName)
    {
        m_aStorage = new StorageType[nSize];
        m_aFlags = new uint8[nSize];
        m_bOwnsArrays = true;
        m_nSize = nSize;
        m_nFreeIndex = -1;
        for (int32 i = 0; i < nSize; i++)
        {
            SetIsFree(i, true);
            SetReference(i, 0);
        }
    }
    CPool(int32, ReturnType *, uint8 *, const char *);
    ~CPool() { Flush(); }
    void SavePool();
    void LoadPool();
    static int32 GetStorageSize();
    int32 GetSize() { return m_nSize; }
    int32 GetFreeIndex();
    int32 GetNoOfUsedSpaces()
    {
        int32 nNoOfUsedSpaces = 0;
        for (int32 i = 0; i < m_nSize; i++)
        {
            if (!GetIsFree(i))
                nNoOfUsedSpaces++;
        }
        return nNoOfUsedSpaces;
    }
    // the DWARF records GetNoOfUsedSpaces inlined in it (CEscalator::Update)
    int32 GetNoOfFreeSpaces() { return m_nSize - GetNoOfUsedSpaces(); }
    void Init(int32 nSize, ReturnType *pPool, uint8 *pFlags)
    {
        m_aStorage = (StorageType *)pPool;
        m_aFlags = pFlags;
        m_bOwnsArrays = false;
        m_nSize = nSize;
        m_nFreeIndex = -1;
        for (int32 i = 0; i < nSize; i++)
        {
            SetIsFree(i, true);
            SetReference(i, 0);
        }
    }
    void Flush()
    {
        if (m_nSize > 0)
        {
            if (m_bOwnsArrays)
            {
                delete[] m_aStorage;
                delete[] m_aFlags;
            }
            m_aStorage = NULL;
            m_aFlags = NULL;
            m_nSize = 0;
            m_nFreeIndex = 0;
        }
    }
    void Empty()
    {
        for (Int32 C = 0; C < m_nSize; C++)
        {
            SetIsFree(C, true);
            SetReference(C, 0);
        }
    }
    T *New()
    {
        bool wrap = false;
        do
        {
            if (++m_nFreeIndex == m_nSize)
            {
                m_nFreeIndex = 0;
                if (wrap)
                    return NULL;
                wrap = true;
            }
        } while (!GetIsFree(m_nFreeIndex));
        SetIsFree(m_nFreeIndex, false);
        SetReference(m_nFreeIndex, GetReference(m_nFreeIndex) + 1);
        return (T *)&m_aStorage[m_nFreeIndex];
    }
    T *New(int32 index)
    {
        StorageType *pT = &m_aStorage[index >> 8];
        SetNotFreeAt(index);
        return (T *)pT;
    }
    void Delete(T *pT)
    {
        int32 index = (StorageType *)pT - m_aStorage;
        SetIsFree(index, true);
        if (index < m_nFreeIndex)
            m_nFreeIndex = index;
    }
    // The test is `index >= 0` around the rest, not an early return for `index < 0`: CCarGenerator::Process compares
    // with -1 and shifts the slot unsigned (lsrs), which only this shape gives. One condition with `&&` and no local
    // for the slot: the DWARF's GetAt has no locals, and the line table puts the whole test on one line (pool.h:357,
    // the `&&` at column 17, m_aFlags at 20, the `==` at 41). With a `slot` local, ProcessCommands1800To1899 case
    // 1891 (GetAt then GetIndex) tests `cmp #-1; ble` and reloads m_aFlags instead of hoisting it above the test
    T *GetAt(int32 index)
    {
        if (index >= 0 && m_aFlags[index >> 8] == (index & 0xff))
            return (T *)&m_aStorage[index >> 8];
        return NULL;
    }
    // the DWARF's SetNotFreeAt has no slot local, and a FreeIndexSet that nothing reads (always false)
    void SetNotFreeAt(int32 index)
    {
        SetIsFree(index >> 8, false);
        SetReference(index >> 8, index & 0x7f);

        bool FreeIndexSet = false;
        for (m_nFreeIndex = 0; !GetIsFree(m_nFreeIndex); m_nFreeIndex++)
            ;
    }
    int32 GetIndex(T *pT)
    {
        int32 index = (StorageType *)pT - m_aStorage;
        return (index << 8) | m_aFlags[index];
    }
    int32 GetJustIndex(T *pT)
    {
        int32 index = (StorageType *)pT - m_aStorage;
        return index;
    }
    int32 GetJustIndex_NoFreeAssert(T *pT)
    {
        int32 index = (StorageType *)pT - m_aStorage;
        return index;
    }
    void SetFlagsValue(Int32, UInt8);
    void StoreInMem(UInt8 **, UInt8 **);
    void CopyBackFromMem(UInt8 **, UInt8 **);
    void RemoveTempMem(UInt8 **, UInt8 **);
    T *GetSlot(int32 index);
    bool GetIsFree(int32 index) { return (m_aFlags[index] & 0x80) != 0; }
    int32 GetReference(int32 index) { return m_aFlags[index] & 0x7f; }
    UInt8 GetFlags(int32);
    bool IsValidPtr(T *pPtr)
    {
        int32 index = (StorageType *)pPtr - m_aStorage;
        if (index < 0 || index >= m_nSize)
            return false;
        return !GetIsFree(index);
    }
    void SetCanDealWithNoMemory(bool b) { m_bDealWithNoMemory = b; }
protected:
    void SetIsFree(int32 index, bool bIsFree)
    {
        if (bIsFree)
            m_aFlags[index] |= 0x80;
        else
            m_aFlags[index] &= ~0x80;
    }
    void SetReference(int32 index, int32 nReference)
    {
        m_aFlags[index] = (m_aFlags[index] & 0x80) | (nReference & 0x7f);
    }
};

template <typename T, typename S>
inline T *CPool<T, S>::GetSlot(int32 index)
{
    if (m_aFlags[index] & 0x80)
        return NULL;
    else
        return (ReturnType *)&m_aStorage[index];
}
