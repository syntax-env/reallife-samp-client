#pragma once

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <new>

template <typename Type>
struct SArray
{
    unsigned int numAlloced;
    unsigned int numEntries;
    Type *dataPtr;
    SArray()
        : numAlloced(0),
          numEntries(0),
          dataPtr(NULL)
    {
    }
    SArray(const SArray<Type> &);
    SArray(unsigned int);
    SArray<Type> &operator=(const SArray<Type> &);
    ~SArray() { Dealloc(); }
    void Preallocate(unsigned int);
    void Reserve(unsigned int);
    unsigned int Add(const Type &Item)
    {
        CheckSize(numEntries + 1);
        new (dataPtr + numEntries) Type(Item);
        return numEntries++;
    }
    unsigned int AddZeroed(unsigned int);
    unsigned int AddNeg(unsigned int);
    unsigned int AddUninit(unsigned int);
    unsigned int AddArray(const Type *, unsigned int);
    void Remove(unsigned int index)
    {
        memmove(&dataPtr[index], &dataPtr[index] + 1, (numEntries - 1 - index) * sizeof(Type));
        numEntries--;
    }
    void Remove(unsigned int, unsigned int);
    void RemoveUnordered(unsigned int);
    Type Pop();
    void Clear()
    {
        // the loop is the original's (its counter is in the DWARF, SArray.h:134); its body is unconfirmed: the
        // elements' destructors, which are all trivial here, so it leaves no code
        for (unsigned int i = 0; i < numEntries; i++)
            dataPtr[i].~Type();
        numEntries = 0;
    }
    void Dealloc()
    {
        Clear();
        if (dataPtr)
        {
            free(dataPtr);
            dataPtr = NULL;
        }
        numAlloced = 0;
    }
    int Find(const Type &);
    unsigned int n() const { return numEntries; }
    const Type &operator[](unsigned int index) const { return dataPtr[index]; }
    Type &operator[](unsigned int index) { return dataPtr[index]; }
    const Type &Last() const;
    Type &Last();
protected:
    void CheckSize(unsigned int neededSize)
    {
        if (neededSize > numAlloced)
            Realloc(neededSize * 4 / 3 + 3);
    }
    void Realloc(unsigned int newSize)
    {
        Type *newPtr = (Type *)malloc(newSize * sizeof(Type));
        if (dataPtr)
        {
            memmove(newPtr, dataPtr, numEntries * sizeof(Type));
            free(dataPtr);
        }
        numAlloced = newSize;
        dataPtr = newPtr;
    }
};
