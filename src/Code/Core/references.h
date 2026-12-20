#pragma once

#include "dma.h"

class CReference
{
public:
    CReference *pNext;
    void **ppReferenceAddress;
};

class CReferences
{
public:
    static CReference *pEmptyList;
    static CReference aRefs[3000];
    static Int32 ListSize(CReference *pListHead);
    static void Init();
    static void RemoveReferencesToPlayer();
    static void PruneAllReferencesInWorld();
};

class CEntity;

// defined in references.cpp
void CheckReferences(CEntity *entity);
