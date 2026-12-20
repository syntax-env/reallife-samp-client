// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "Object.h"
#include "../../RWMBR/SDK/src/batextur.h"

class CPed;

class CHandObject : public CObject
{
    CPed *m_pOwner;
    int32 m_boneIndex;
    RwTexture *m_pTexture;
    bool8 m_firstFrame;
public:
    CHandObject(int32, CPed *, bool);
    virtual void ProcessControl();  // vtable 11
    virtual void PreRender();  // vtable 18
    virtual void Render();  // vtable 19
};
