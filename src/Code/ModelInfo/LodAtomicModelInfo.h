#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "AtomicModelInfo.h"

class CLodAtomicModelInfo;

class CLodAtomicModelInfo : public CAtomicModelInfo
{
protected:
    int16 numChildren;
    int16 numChildrenRendered;
public:
    CLodAtomicModelInfo()
    {
        numChildren = 0;
        numChildrenRendered = 0;
    }
    virtual uint8 GetModelType() { return MI_TYPE_LOD; }  // vtable 5
    virtual CLodAtomicModelInfo *AsLodAtomicModelInfoPtr() { return this; }  // vtable 4
    virtual void Init();  // vtable 7
    void AddLodChild();
    int32 GetNumLodChildren();
    void AddLodChildRendered();
    void ResetLodRenderedCounter();
    bool HasLodChildBeenRendered();
};
