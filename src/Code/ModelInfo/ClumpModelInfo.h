#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "BaseModelInfo.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batype.h"
#include "../../RWMBR/SDK/world/baclump.h"

class CBoundingBox;

typedef struct
{
    char *pName;
    int32 hierId;
    uint32 flags;
} RwObjectNameIdAssocation;

// RwObjectNameIdAssocation::flags, for the vehicles' frames (VehicleModelInfo.cpp's tables): not in the DWARF; names
// ours, not the original's (unconfirmed), from their use in CClumpModelInfo::SetFrameIds,
// CVehicleModelInfo::PreprocessHierarchy and SetVehicleComponentFlags
#define VEHCOMP_NO_FRAME_ID 0x1  // SetFrameIds gives the frame no hierarchy id
#define VEHCOMP_DAMAGEABLE 0x2  // has an _ok and a _dam atomic
#define VEHCOMP_WHEEL 0x4  // gets a copy of the VEHCOMP_PARENT_WHEEL frame's atomic
#define VEHCOMP_POSITION 0x8  // a dummy: its position is kept (CVehicleStructure::m_positions) and the frame destroyed
#define VEHCOMP_DOOR 0x10  // counted in m_numDoors
#define VEHCOMP_LEFT 0x20  // VEHICLE_ATOMIC_LEFT
#define VEHCOMP_RIGHT 0x40  // VEHICLE_ATOMIC_RIGHT
#define VEHCOMP_FRONT 0x80  // VEHICLE_ATOMIC_FRONT
#define VEHCOMP_REAR 0x100  // VEHICLE_ATOMIC_REAR
#define VEHCOMP_EXTRA 0x200  // an extra (CVehicleStructure::m_pXtraAtomic)
#define VEHCOMP_ALPHA 0x400  // VEHICLE_ATOMIC_ALPHA
#define VEHCOMP_WINDSCREEN 0x800  // only on windscreens; nothing we have reads it
#define VEHCOMP_FLAT 0x1000  // VEHICLE_ATOMIC_FLAT
#define VEHCOMP_REARDOOR 0x2000  // VEHICLE_ATOMIC_REARDOOR
#define VEHCOMP_FRONTDOOR 0x4000  // VEHICLE_ATOMIC_FRONTDOOR
#define VEHCOMP_TOP 0x8000  // VEHICLE_ATOMIC_TOP
#define VEHCOMP_PARENT_WHEEL 0x10000  // the wheel whose atomic the VEHCOMP_WHEEL frames copy
#define VEHCOMP_UPGRADE_POSN 0x20000  // an upgrade's position (CVehicleStructure::m_upgrades)
#define VEHCOMP_UNIQUE_MATERIALS 0x40000  // VEHICLE_ATOMIC_UNIQUE_MATERIALS
#define VEHCOMP_PARENT_CLONE 0x100000  // the frame whose atomic the VEHCOMP_CLONE frames copy
#define VEHCOMP_CLONE 0x200000  // gets a copy of the VEHCOMP_PARENT_CLONE frame's atomic
#define VEHCOMP_DONTCULL 0x400000  // VEHICLE_ATOMIC_DONTCULL

typedef struct
{
    const char *pName;
    RwObject *pObject;
} RwObjectNameAssoc;

typedef struct
{
    int32 id;
    RwObject *pObject;
} RwObjectIdAssoc;

// CBaseModelInfo::m_flags above the base bits, for clumps: not in the DWARF; values from SetClumpModelInfoFlags,
// CFileLoader::LoadAnimatedClumpObject, CClothesBuilder::RequestGeometry and ClumpCollisionStreamRead
#define MI_CLUMP_IS_ANIMATED 0x100
#define MI_CLUMP_HAS_COMPLEX_HIERARCHY 0x200
#define MI_CLUMP_IS_DOOR 0x400
#define MI_CLUMP_COLLISION_STREAMED_WITH_MODEL 0x800

class CClumpModelInfo : public CBaseModelInfo
{
protected:
    u_native m_animFileIndex;
public:
    CClumpModelInfo() {}
    virtual void Init();  // vtable 7
    virtual void Shutdown();  // vtable 8
    virtual CBoundingBox &GetBoundingBox() { return GetColModel(); }  // vtable 16
    virtual uint8 GetModelType() { return MI_TYPE_CLUMP; }  // vtable 5
    virtual int32 GetRwModelType() { return rpCLUMP; }  // vtable 10
    virtual RwObject *CreateInstance();  // vtable 11
    virtual RwObject *CreateInstance(RwMatrix *pMatrix);  // vtable 12
    virtual void DeleteRwObject();  // vtable 9
    virtual void SetClump(RpClump *pClump);  // vtable 17
    RpClump *GetClump() { return (RpClump *)m_pRwObject; }
    virtual void SetAnimFile(const char *pName);  // vtable 13
    virtual void ConvertAnimFileIndex();  // vtable 14
    virtual u_native GetAnimFileIndex() { return m_animFileIndex; }  // vtable 15
    uint32 GetIsAnimated() const { return m_flags & MI_CLUMP_IS_ANIMATED; }
    void SetIsAnimated(uint32 bIsAnimated)
    {
        if (bIsAnimated)
            m_flags |= MI_CLUMP_IS_ANIMATED;
        else
            m_flags &= ~MI_CLUMP_IS_ANIMATED;
    }
    uint32 GetHasComplexHierarchy() const { return m_flags & MI_CLUMP_HAS_COMPLEX_HIERARCHY; }
    void SetHasComplexHierarchy(uint32 bIsComplex)
    {
        if (bIsComplex)
            m_flags |= MI_CLUMP_HAS_COMPLEX_HIERARCHY;
        else
            m_flags &= ~MI_CLUMP_HAS_COMPLEX_HIERARCHY;
    }
    uint32 GetIsDoor() const { return m_flags & MI_CLUMP_IS_DOOR; }
    void SetIsDoor(uint32 isDoor)
    {
        if (isDoor)
            m_flags |= MI_CLUMP_IS_DOOR;
        else
            m_flags &= ~MI_CLUMP_IS_DOOR;
    }
    uint32 GetWasCollisionStreamedWithModel() { return m_flags & MI_CLUMP_COLLISION_STREAMED_WITH_MODEL; }
    void SetCollisionWasStreamedWithModel(uint32 coll)
    {
        if (coll)
            m_flags |= MI_CLUMP_COLLISION_STREAMED_WITH_MODEL;
        else
            m_flags &= ~MI_CLUMP_COLLISION_STREAMED_WITH_MODEL;
    }
    static RwFrame *GetFrameFromId(RpClump *pClump, int32 id);
    static RwFrame *GetFrameFromName(RpClump *pClump, const char *pName);
    static void FillFrameArray(RpClump *pClump, RwFrame **ppFrame);
    static RpAtomic *SetAtomicRendererCB(RpAtomic *pAtomic, void *pData);
protected:
    void SetFrameIds(RwObjectNameIdAssocation *pAssocArray);
    static RwFrame *FindFrameFromNameCB(RwFrame *pFrame, void *pData);
    static RwFrame *FindFrameFromNameWithoutIdCB(RwFrame *pFrame, void *pData);
    static RwFrame *FindFrameFromIdCB(RwFrame *pFrame, void *pData);
    static RwFrame *FillFrameArrayCB(RwFrame *pFrame, void *pData);
};
