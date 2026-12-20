#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batype.h"
#include <string.h>
#include "../Core/Camera.h"
#include "../Core/KeyGen.h"
#include "../Collision/ColModel.h"

class C2dEffect;
class CAtomicModelInfo;
class CBoundingBox;
class CColModel;
class CDamageAtomicModelInfo;
class CLodAtomicModelInfo;
class CTimeInfo;

enum ModelInfoType
{
    MI_TYPE_NONE,
    MI_TYPE_ATOMIC,
    MI_TYPE_MLO,
    MI_TYPE_TIME,
    MI_TYPE_WEAPON,
    MI_TYPE_CLUMP,
    MI_TYPE_VEHICLE,
    MI_TYPE_PED,
    MI_TYPE_LOD,
    MI_TYPE_XTRACOMPS,
};

// m_flags bits: not in the DWARF; values from the code (SetBaseModelInfoFlags, CBaseModelInfo::Shutdown)
#define MI_HAS_BEEN_PRERENDERED 0x1
#define MI_DRAW_LAST 0x2
#define MI_DRAW_ADDITIVE 0x4
#define MI_DONT_WRITE_ZBUFFER 0x8
#define MI_DONT_CAST_SHADOWS 0x10
#define MI_IS_LOD 0x20
#define MI_IS_BACKFACE_CULLED 0x40
#define MI_OWNS_COLMODEL 0x80

class CBaseModelInfo
{
protected:
    uint32 m_hashKey;
    char m_modelName[21];
    int16 m_numRefs;
    int16 m_txdIndex;
    uint8 m_alpha;
    uint8 m_num2dEffects;
    int16 m_n2dEffects;
    int16 m_dynamicIndex;
    uint16 m_flags;
    CColModel *m_pColModel;
    float m_lodDistance;
    RwObject *m_pRwObject;
public:
    CBaseModelInfo();
    virtual ~CBaseModelInfo() {}  // vtable 0
    virtual CAtomicModelInfo *AsAtomicModelInfoPtr() { return NULL; }  // vtable 2
    virtual CDamageAtomicModelInfo *AsDamageAtomicModelInfoPtr() { return NULL; }  // vtable 3
    virtual CLodAtomicModelInfo *AsLodAtomicModelInfoPtr() { return NULL; }  // vtable 4
    virtual uint8 GetModelType() = 0;  // vtable 5
    void SetModelName(const char *pName)
    {
        m_hashKey = CKeyGen::GetUppercaseKey(pName);
        strcpy(m_modelName, pName);
    }
    uint32 GetHashKey() { return m_hashKey; }
    const char *GetModelName() { return m_modelName; }
    float GetLodDistance() { return m_lodDistance * TheCamera.LODDistMultiplier; }
    float GetLodDistanceUnscaled() { return m_lodDistance; }
    void SetLodDistance(float dist) { m_lodDistance = dist; }
    // the original's body scales m_lodDistance itself (no GetLodDistance inlined in its one user)
    bool IsVisibleFromDistance(float dist) { return m_lodDistance * TheCamera.LODDistMultiplier > dist; }
    void SetAlpha(uint8 alpha) { m_alpha = alpha; }
    uint8 GetAlpha() { return m_alpha; }
    void IncreaseAlpha()
    {
        // the increment is the then-branch (arm64's line table: BaseModelInfo.h:222 after the test at 220)
        if (m_alpha < 239)
            m_alpha += 16;
        else
            m_alpha = 255;
    }
    uint16 GetFlags() { return m_flags; }
    uint32 GetHasBeenPreRendered() { return m_flags & MI_HAS_BEEN_PRERENDERED; }
    void SetHasBeenPreRendered(uint32 preRender)
    {
        if (preRender)
            m_flags |= MI_HAS_BEEN_PRERENDERED;
        else
            m_flags &= ~MI_HAS_BEEN_PRERENDERED;
    }
    uint32 GetDrawLast() { return m_flags & MI_DRAW_LAST; }
    void SetDrawLast(uint32 drawLast)
    {
        if (drawLast)
            m_flags |= MI_DRAW_LAST;
        else
            m_flags &= ~MI_DRAW_LAST;
    }
    uint32 GetDrawAdditive() { return m_flags & MI_DRAW_ADDITIVE; }
    void SetDrawAdditive(uint32 additive)
    {
        if (additive)
            m_flags |= MI_DRAW_ADDITIVE;
        else
            m_flags &= ~MI_DRAW_ADDITIVE;
    }
    uint32 GetDontWriteZBuffer() { return m_flags & MI_DONT_WRITE_ZBUFFER; }
    void SetDontWriteZBuffer(uint32 dontWrite)
    {
        if (dontWrite)
            m_flags |= MI_DONT_WRITE_ZBUFFER;
        else
            m_flags &= ~MI_DONT_WRITE_ZBUFFER;
    }
    uint32 GetDontCastShadowsOn() { return m_flags & MI_DONT_CAST_SHADOWS; }
    void SetDontCastShadowsOn(uint32 dontWrite)
    {
        if (dontWrite)
            m_flags |= MI_DONT_CAST_SHADOWS;
        else
            m_flags &= ~MI_DONT_CAST_SHADOWS;
    }
    uint32 GetIsLod() { return m_flags & MI_IS_LOD; }
    void SetIsLod(uint32 lod)
    {
        if (lod)
            m_flags |= MI_IS_LOD;
        else
            m_flags &= ~MI_IS_LOD;
    }
    uint32 GetIsBackFaceCulled() { return m_flags & MI_IS_BACKFACE_CULLED; }
    void SetIsBackFaceCulled(uint32 coll)
    {
        if (coll)
            m_flags |= MI_IS_BACKFACE_CULLED;
        else
            m_flags &= ~MI_IS_BACKFACE_CULLED;
    }
    uint32 GetOwnsColModel() { return m_flags & MI_OWNS_COLMODEL; }
    void SetOwnsColModel(uint32 coll)
    {
        if (coll)
            m_flags |= MI_OWNS_COLMODEL;
        else
            m_flags &= ~MI_OWNS_COLMODEL;
    }
    bool HasColModel() { return m_pColModel != NULL; }
    bool DoesItOwnTheColModel() { return (m_flags & MI_OWNS_COLMODEL) != 0; }
    CColModel &GetColModel() { return *m_pColModel; }
    CBoundingBox &GetBoundingBox() { return *m_pColModel; }
    void SetColModel(CColModel *pColModel, bool bOwnColModel);
    void DeleteCollisionModel();
    bool IsDynamic() { return m_dynamicIndex != -1; }
    int32 GetDynamicIndex() { return m_dynamicIndex; }
    void SetDynamicIndex(int32 index) { m_dynamicIndex = index; }
    int32 GetNum2dEffects() { return m_num2dEffects; }
    C2dEffect *Get2dEffect(int32 i);
    void Add2dEffect(C2dEffect *pEffect);
    void Init2dEffects();
    void AddRef();
    void RemoveRef();
    int32 GetNumRefs() { return m_numRefs; }
    void SetTexDictionary(const char *pName, const char *dbName);
    int32 GetTexDictionary() { return m_txdIndex; }
    void ClearTexDictionary();
    void AddTexDictionaryRef();
    void RemoveTexDictionaryRef();
    virtual CTimeInfo *GetTimeInfo() { return NULL; }  // vtable 6
    virtual void Init();  // vtable 7
    virtual void Shutdown();  // vtable 8
    virtual void DeleteRwObject() = 0;  // vtable 9
    virtual int32 GetRwModelType() = 0;  // vtable 10
    virtual RwObject *CreateInstance() = 0;  // vtable 11
    virtual RwObject *CreateInstance(RwMatrix *) = 0;  // vtable 12
    RwObject *GetRwObject() { return m_pRwObject; }
    virtual void SetAnimFile(const char *pName) {}  // vtable 13
    virtual void ConvertAnimFileIndex() {}  // vtable 14
    virtual u_native GetAnimFileIndex() { return -1; }  // vtable 15
};
