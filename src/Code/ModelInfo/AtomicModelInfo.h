#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "BaseModelInfo.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batype.h"
#include "../../RWMBR/SDK/world/baclump.h"

class CAtomicModelInfo;
class CDamageAtomicModelInfo;

// CBaseModelInfo::m_flags above the base bits, for atomics: not in the DWARF; values read from
// SetAtomicModelInfoFlags and the getters' users. The upgrade bits overlap the others.
#define MI_WET_ROAD_REFLECTION 0x100
#define MI_PLANT_FRIENDLY 0x200
#define MI_DONT_COLLIDE_WITH_FLYER 0x400
#define MI_ATOMIC_SPECIAL_MASK 0x7800
#define MI_ATOMIC_SPECIAL_SHIFT 11
#define MI_IS_UPGRADE 0x8000
#define MI_REPLACEMENT_UPGRADE 0x100
#define MI_UPGRADE_ID_SHIFT 10

// the special type in bits 11-14: macros (no compile unit's DWARF has an enum with these values, though the getters
// below are inlined into many; an enum here would add one); names ours, not the original's (unconfirmed)
#define MI_ATOMIC_NONE 0
#define MI_ATOMIC_TREE 1
#define MI_ATOMIC_PALMTREE 2
#define MI_ATOMIC_CODEGLASS 4
#define MI_ATOMIC_ARTISTGLASS 5
#define MI_ATOMIC_TAG 6
#define MI_ATOMIC_GARAGEDOOR 7
#define MI_ATOMIC_CRANE 9
#define MI_ATOMIC_DISPLAY_WET_ONLY 10
#define MI_ATOMIC_NO_COVER 11

class CAtomicModelInfo : public CBaseModelInfo
{
public:
    CAtomicModelInfo() {}
    virtual CAtomicModelInfo *AsAtomicModelInfoPtr() { return this; }  // vtable 2
    virtual void Init();  // vtable 7
    virtual RwObject *CreateInstance();  // vtable 11
    virtual RwObject *CreateInstance(RwMatrix *pMatrix);  // vtable 12
    virtual void DeleteRwObject();  // vtable 9
    virtual uint8 GetModelType() { return MI_TYPE_ATOMIC; }  // vtable 5
    virtual int32 GetRwModelType() { return rpATOMIC; }  // vtable 10
    virtual void SetAtomic(RpAtomic *pAtomic);  // vtable 16
    RpAtomic *GetAtomic() { return (RpAtomic *)m_pRwObject; }
    RpAtomic *GetAtomicFromDistance(float dist);
    uint32 GetWetRoadReflection() const { return m_flags & MI_WET_ROAD_REFLECTION; }
    void SetWetRoadReflection(uint32 useWetRoadReflection)
    {
        if (useWetRoadReflection)
            m_flags |= MI_WET_ROAD_REFLECTION;
        else
            m_flags &= ~MI_WET_ROAD_REFLECTION;
    }
    uint32 GetIsCodeGlass() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_CODEGLASS << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsCodeGlass(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_CODEGLASS << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsArtistGlass() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_ARTISTGLASS << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsArtistGlass(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_ARTISTGLASS << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsPlantFriendly() const { return m_flags & MI_PLANT_FRIENDLY; }
    void SetIsPlantFriendly(uint32 isPFriendly)
    {
        if (isPFriendly)
            m_flags |= MI_PLANT_FRIENDLY;
        else
            m_flags &= ~MI_PLANT_FRIENDLY;
    }
    uint32 GetIsTag() const { return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_TAG << MI_ATOMIC_SPECIAL_SHIFT; }
    void SetIsTag(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_TAG << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsGarageDoor() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_GARAGEDOOR << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsGarageDoor(uint32 isGarageDoor)
    {
        if (isGarageDoor)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_GARAGEDOOR << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsTree() const { return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_TREE << MI_ATOMIC_SPECIAL_SHIFT; }
    void SetIsTree(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_TREE << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsPalmTree() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_PALMTREE << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsPalmTree(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_PALMTREE << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetDontCollideWithFlyer() const { return m_flags & MI_DONT_COLLIDE_WITH_FLYER; }
    void SetDontCollideWithFlyer(uint32 isGeneric)
    {
        if (isGeneric)
            m_flags |= MI_DONT_COLLIDE_WITH_FLYER;
        else
            m_flags &= ~MI_DONT_COLLIDE_WITH_FLYER;
    }
    uint32 GetIsAnyTree() const { return GetIsTree() || GetIsPalmTree(); }
    uint32 GetIsCrane() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_CRANE << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsCrane(uint32);
    uint32 GetIsDisplayInWetOnly() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_DISPLAY_WET_ONLY << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetIsDisplayInWetOnly(uint32 isDisplayWet)
    {
        if (isDisplayWet)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_DISPLAY_WET_ONLY << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetDoesNotProvideCover() const
    {
        return (m_flags & MI_ATOMIC_SPECIAL_MASK) == MI_ATOMIC_NO_COVER << MI_ATOMIC_SPECIAL_SHIFT;
    }
    void SetDoesNotProvideCover(uint32 Arg)
    {
        if (Arg)
            m_flags = (m_flags & ~MI_ATOMIC_SPECIAL_MASK) | MI_ATOMIC_NO_COVER << MI_ATOMIC_SPECIAL_SHIFT;
    }
    uint32 GetIsUpgrade() const { return m_flags & MI_IS_UPGRADE; }
    uint32 GetIsReplacementUpgrade() const { return m_flags & MI_REPLACEMENT_UPGRADE; }
    // the mask before the shift: FindUpgradeCB tests it as `and 0x7c00; cmp lsr #10`
    uint32 GetUpgradeId() const { return (m_flags & 0x7c00) >> MI_UPGRADE_ID_SHIFT; }
    void SetupVehicleUpgradeFlags(const char *pName);
};

class CDamageAtomicModelInfo : public CAtomicModelInfo
{
protected:
    RpAtomic *m_pDamageAtomic;
    static bool m_bCreateDamagedVersion;
public:
    CDamageAtomicModelInfo() {}
    virtual CDamageAtomicModelInfo *AsDamageAtomicModelInfoPtr() { return this; }  // vtable 3
    virtual void Init();  // vtable 7
    void SetDamagedAtomic(RpAtomic *pAtomic);
    RpAtomic *GetDamagedAtomic();
    virtual RwObject *CreateInstance();  // vtable 11
    virtual RwObject *CreateInstance(RwMatrix *pMatrix);  // vtable 12
    virtual void DeleteRwObject();  // vtable 9
    static void SetCreateDamagedVersion(bool bDamaged) { m_bCreateDamagedVersion = bDamaged; }
};
