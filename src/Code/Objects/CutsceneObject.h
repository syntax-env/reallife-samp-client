// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "Object.h"

#include "../../RWMBR/SDK/src/baframe.h"

class CCutsceneObject : public CObject
{
    union
    {
        int32 m_boneIndex;
        RwFrame *m_pFrame;
    };
    CCutsceneObject *m_pObj;
    CVector m_vecInitialPos;
    CVector m_vecAddPos;
public:
    CCutsceneObject();
    virtual ~CCutsceneObject();  // vtable 0
    virtual void SetModelIndex(uint32 index);  // vtable 6
    virtual void ProcessControl();  // vtable 11
    void AttachToFrame(RwFrame *pFrame)
    {
        m_pFrame = pFrame;
        m_pObj = NULL;
    }
    void AttachToBone(CCutsceneObject *pObj, uint32 boneIndex)
    {
        m_pObj = pObj;
        m_boneIndex = boneIndex;
    }
    bool IsAttachedToMatrix() { return m_pFrame != NULL; }
    virtual void PreRender();  // vtable 18
    void SetInitialPos(CVector &r_vecPos) { m_vecInitialPos = r_vecPos; }
    virtual bool SetupLighting();  // vtable 20
    virtual void RemoveLighting(bool reset);  // vtable 21
};
