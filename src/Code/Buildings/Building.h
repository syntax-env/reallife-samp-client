#pragma once

#include <stddef.h>
#include "../Core/Entity.h"
#include "../Core/dma.h"

class CBuilding : public CEntity
{
public:
    CBuilding();
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    void ReplaceWithNewModel(int32 index);
};

class CAnimatedBuilding : public CBuilding
{
public:
    CAnimatedBuilding() {}
    virtual void ProcessControl() {}  // vtable 11
    virtual void ProcessCollision() { SetIsInSafePosition(true); }  // vtable 12
    virtual void PreRender();  // vtable 18
};
