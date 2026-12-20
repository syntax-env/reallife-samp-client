#pragma once

#include "Endianness.h"
#include "Placeable.h"
#include "Game.h"
#include "dma.h"
#include "../Templates/LinkList.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batype.h"
#include "../../RWMBR/SDK/src/baframe.h"

class C2dEffect;
class CColModel;
class CEntity;
class CPhysical;
class CRect;
class CReference;
class CVector;

typedef const float TweakFloat;

typedef const uint32 TweakUInt32;

typedef const int32 TweakInt32;

// entity types (m_info.nType) and statuses (m_info.nStatus): the DWARF's anonymous enums (the original's Entity.h,
// lines 52 and 32), names and values as here
enum
{
    ENTITY_TYPE_NOTHING,
    ENTITY_TYPE_BUILDING,
    ENTITY_TYPE_VEHICLE,
    ENTITY_TYPE_PED,
    ENTITY_TYPE_OBJECT,
    ENTITY_TYPE_DUMMY,
    ENTITY_TYPE_NOTINPOOLS,  // 6: IsEntityPointerValid takes it as valid
};
enum
{
    STATUS_PLAYER,
    STATUS_PLAYER_PLAYBACKFROMBUFFER,
    STATUS_SIMPLE,
    STATUS_PHYSICS,
    STATUS_ABANDONED,
    STATUS_WRECKED,
    STATUS_TRAIN_MOVING,  // 6 and 7 are the trains' statuses (train.cpp)
    STATUS_TRAIN_NOT_MOVING,
    STATUS_PLAYER_REMOTE,
    STATUS_PLAYER_DISABLED,
    STATUS_TRAILER,
    STATUS_SIMPLE_TRAILER,
    STATUS_GHOST,
};
#define AREA_CODE_ALL 13  // visible in every area
#define LOD_CHILD_CANNOT_RENDER -128  // numLodChildrenRendered

class CEntity : public CPlaceable
{
public:
    RwObject *m_pRwObject;
    struct CFlags
    {
        uint32 bUsesCollision : 1;
        uint32 bCollisionProcessed : 1;
        uint32 bIsStatic : 1;
        uint32 bHasContacted : 1;
        uint32 bIsStuck : 1;
        uint32 bIsInSafePosition : 1;
        uint32 bWasPostponed : 1;
        uint32 bIsVisible : 1;
        uint32 bIsBIGBuilding : 1;
        uint32 bRenderDamaged : 1;
        uint32 bStreamingDontDelete : 1;
        uint32 bRemoveFromWorld : 1;
        uint32 bHasHitWall : 1;
        uint32 bImBeingRendered : 1;
        uint32 bDrawLast : 1;
        uint32 bDistanceFade : 1;
        uint32 bDontCastShadowsOn : 1;
        uint32 bOffscreen : 1;
        uint32 bIsStaticWaitingForCollision : 1;
        uint32 bDontStream : 1;
        uint32 bUnderwater : 1;
        uint32 bHasPreRenderEffects : 1;
        uint32 bIsTempBuilding : 1;
        uint32 bDontUpdateHierarchy : 1;
        uint32 bHasRoadsignText : 1;
        uint32 bDisplayedSuperLowLOD : 1;
        uint32 bIsProcObject : 1;
        uint32 bBackfaceCulled : 1;
        uint32 bLightObject : 1;
        uint32 bUnimportantStream : 1;
        uint32 bTunnel : 1;
        uint32 bTunnelTransition : 1;
        uint32 bdummy : 32;  // a full-width bitfield: CFlags then is one 64-bit unit, as the original's writes show
    };
    CEntity::CFlags m_nFlags;
    uint16 RandomSeed;
    int16 m_nModelIndex;
    CReference *pReferences;
protected:
    CLink<CEntity *> *m_pLastRenderedLink;
    uint16 m_nScanCode;
    uint8 m_iplIndex;
    uint8 m_areaCode;
    CEntity *m_pLod;
    uint8 numLodChildren;
    int8 numLodChildrenRendered;
public:
    struct CEntityInfo
    {
        uint8 nType : 3;
        uint8 nStatus : 5;
    };
protected:
    CEntity::CEntityInfo m_info;
public:
    CEntity();
    virtual ~CEntity();  // vtable 0
    virtual void Add();  // vtable 2
    virtual void Add(const CRect &unclippedRect);  // vtable 3
    virtual void Remove();  // vtable 4
    void SetTypeBuilding() { m_info.nType = ENTITY_TYPE_BUILDING; }
    void SetTypeVehicle() { m_info.nType = ENTITY_TYPE_VEHICLE; }
    void SetTypePed() { m_info.nType = ENTITY_TYPE_PED; }
    void SetTypeObject() { m_info.nType = ENTITY_TYPE_OBJECT; }
    void SetTypeDummy() { m_info.nType = ENTITY_TYPE_DUMMY; }
    bool GetIsTypeBuilding() const { return m_info.nType == ENTITY_TYPE_BUILDING; }
    bool GetIsTypeVehicle() const { return m_info.nType == ENTITY_TYPE_VEHICLE; }
    bool GetIsTypePed() const { return m_info.nType == ENTITY_TYPE_PED; }
    bool GetIsTypeObject() const { return m_info.nType == ENTITY_TYPE_OBJECT; }
    bool GetIsTypeDummy() const { return m_info.nType == ENTITY_TYPE_DUMMY; }
    // reads the type itself: the original's copies record no GetIsType* in it (CWorld::Remove)
    bool GetIsPhysical() const
    {
        return m_info.nType == ENTITY_TYPE_VEHICLE || m_info.nType == ENTITY_TYPE_PED ||
               m_info.nType == ENTITY_TYPE_OBJECT;
    }
    void SetType(int32 nType) { m_info.nType = nType; }
    int32 GetType() const { return m_info.nType; }
    void SetStatus(int32 nStatus) { m_info.nStatus = nStatus; }
    int32 GetStatus() const { return m_info.nStatus; }
    // no GetStatus in its copies (the PC 1.0 build has `GetStatus() == STATUS_PLAYER ? true : false` here, #2413)
    bool TreatAsPlayerForCollisions() { return m_info.nStatus == STATUS_PLAYER; }
    void SetUsesCollision(bool bUsesCollision) { m_nFlags.bUsesCollision = bUsesCollision; }
    bool GetUsesCollision() const { return m_nFlags.bUsesCollision; }
    void SetCollisionProcessed(bool bCollisionProcessed) { m_nFlags.bCollisionProcessed = bCollisionProcessed; }
    bool GetCollisionProcessed() const;
    virtual void SetIsStatic(bool bIsStatic) { m_nFlags.bIsStatic = bIsStatic; }  // vtable 5
    // inline (Entity.h line 211 in the DWARF): its users test bIsStatic and bIsStaticWaitingForCollision together
    bool GetIsStatic() const { return m_nFlags.bIsStatic || m_nFlags.bIsStaticWaitingForCollision; }
    void SetHasContacted(bool bHasContacted) { m_nFlags.bHasContacted = bHasContacted; }
    bool GetHasContacted() const { return m_nFlags.bHasContacted; }
    void SetIsStuck(bool bIsStuck) { m_nFlags.bIsStuck = bIsStuck; }
    bool GetIsStuck() const { return m_nFlags.bIsStuck; }
    void SetIsInSafePosition(bool bIsInSafePosition) { m_nFlags.bIsInSafePosition = bIsInSafePosition; }
    bool GetIsInSafePosition() const { return m_nFlags.bIsInSafePosition; }
    void SetWasPostponed(bool bWasPostponed) { m_nFlags.bWasPostponed = bWasPostponed; }
    bool GetWasPostponed() const { return m_nFlags.bWasPostponed; }
    void SetIsVisible(bool bIsVisible) { m_nFlags.bIsVisible = bIsVisible; }
    bool GetIsVisible() const { return m_nFlags.bIsVisible; }
    void SetHasHitWall(bool bHitWall) { m_nFlags.bHasHitWall = bHitWall; }
    bool GetHasHitWall() const { return m_nFlags.bHasHitWall; }
    void SetIsBackfaceCulled(bool bBackfaceCulled) { m_nFlags.bBackfaceCulled = bBackfaceCulled; }
    bool GetIsBackfaceCulled() const;
    void SetIsUnimportantStream(bool bUnimportantStream) { m_nFlags.bUnimportantStream = bUnimportantStream; }
    void SetScanCode(uint16 nScanCode) { m_nScanCode = nScanCode; }
    uint16 GetScanCode() const { return m_nScanCode; }
    void SetAreaCode(uint8 areaCode) { m_areaCode = areaCode; }
    uint8 GetAreaCode() const { return m_areaCode; }
    void SetIplIndex(uint8 index) { m_iplIndex = index; }
    // CIplStore reads m_iplIndex directly (no inline accessor in its DWARF)
    friend class CIplStore;
    // CStreaming::DeleteLeastUsedEntityRwObject walks m_pLod directly (no inlined GetLod in its LOD loop)
    friend class CStreaming;
    uint8 GetIplIndex() { return m_iplIndex; }
    virtual void SetModelIndex(uint32 index);  // vtable 6
    virtual void SetModelIndexNoCreate(uint32 index);  // vtable 7
    uint32 GetModelIndex() const { return m_nModelIndex; }
    RwObject *GetRwObject() const { return m_pRwObject; }
    virtual void CreateRwObject();  // vtable 8
    void AttachToRwObject(RwObject *pObj, bool bUpdateMatrix);
    void DetachFromRwObject();
    virtual void DeleteRwObject();  // vtable 9
    RwMatrix *GetRwMatrix()
    {
        if (m_pRwObject)
            return &((RwFrame *)m_pRwObject->parent)->modelling;
        return NULL;
    }
    // the DWARF records a local pRwMatrix in its inlined copies (CEscalator::Update); computed in place, not through
    // GetRwMatrix (no inlined GetRwMatrix in its users: CWorld::Add only matches so)
    void UpdateRwMatrix()
    {
        if (m_pRwObject)
        {
            RwMatrix *pRwMatrix = &((RwFrame *)m_pRwObject->parent)->modelling;
            if (m_pMat)
                m_pMat->UpdateRwMatrix(pRwMatrix);
            else
                m_transform.UpdateRwMatrix(pRwMatrix);
        }
    }
    CVector GetBoundCentre() const;
    void GetBoundCentre(CVector &centre) const;
    float GetBoundRadius() const;  // defined after the class: needs CModelInfo
    virtual CRect GetBoundRect() const;  // vtable 10
    CColModel &GetColModel();
    bool GetIsTouching(CEntity *pEntity) const;
    bool GetIsTouching(const CVector &centre, float radius) const;
    bool GetIsOnScreen();
    bool GetIsBoundingBoxOnScreen();
    bool IsEntityOccluded();
    // Body: currArea compared first, the reverse of the test order in the code (_ColEntityCache_Update in PC_PlantsMgr.cpp)
    bool IsInCurrentArea() { return m_areaCode == CGame::currArea || m_areaCode == AREA_CODE_ALL ? true : false; }
    bool IsInArea(int32 area) { return (GetAreaCode() == area || GetAreaCode() == AREA_CODE_ALL) ? true : false; }
    bool IsVisible();
    bool IsVisibleComplex();
    virtual void ProcessControl() {}  // vtable 11
    virtual void ProcessCollision() {}  // vtable 12
    virtual void ProcessShift() {}  // vtable 13
    virtual bool TestCollision(bool bApplySpeed) { return false; }  // vtable 14
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation) {}  // vtable 15
    virtual void SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                                bool &bSkipCol, bool &bForceBuildingCol, bool &bForceSoftCol)
    {
    }  // vtable 16
    virtual uint8 SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed, bool &bDoPreCheckAtHalfSpeed)
    {
        return 1;
    }  // vtable 17
    void UpdateRwFrame();
    void UpdateRpHAnim();
    bool HasPreRenderEffects();
    bool DoesNotCollideWithFlyers();
    virtual void PreRender();  // vtable 18
    virtual void Render();  // vtable 19
    void UpdateAnim();
    void BuildWindSockMatrix();
    bool LivesInThisNonOverlapSector(Int32 x, Int32 y);
    float GetDistanceFromCentreOfMassToBaseOfModel();
    void ProcessLightsForEntity();
    void RemoveEscalatorsForEntity();
    virtual bool SetupLighting();  // vtable 20
    virtual void RemoveLighting(bool reset);  // vtable 21
    void SetupBigBuilding();
    void RegisterReference(CEntity **ppAddress);
    void CleanUpOldReference(CEntity **ppAddress);
    void ResolveReferences();
    void PruneReferences();
    void ModifyMatrixForTreeInWind();
    void ModifyMatrixForBannerInWind();
    void ModifyMatrixForCrane();
    void PreRenderForGlassWindow();
    virtual void FlagToDestroyWhenNextProcessed() {}  // vtable 22
    void SetRwObjectAlpha(int32 nAlpha);
    void CreateEffects();
    void DestroyEffects();
    void RenderEffects();
    void SetLodIndex(u_native index) { m_pLod = (CEntity *)index; }
    u_native GetLodIndex() { return (u_native)m_pLod; }
    void SetLod(CEntity *pEntity) { m_pLod = pEntity; }
    CEntity *GetLod() { return m_pLod; }
    void AddLodChild() { numLodChildren++; }
    void RemoveLodChild() { numLodChildren--; }
    int32 GetNumLodChildren() { return numLodChildren; }
    void AddLodChildRendered() { numLodChildrenRendered++; }
    void ResetLodRenderedCounter() { numLodChildrenRendered = 0; }
    bool HasLodChildBeenRendered() { return numLodChildrenRendered > 0; }
    int32 GetNumLodChildrenRendered() { return numLodChildrenRendered; }
    void SetLodChildCannotRender() { numLodChildrenRendered = LOD_CHILD_CANNOT_RENDER; }
    bool CanLodChildRender() { return numLodChildrenRendered != LOD_CHILD_CANNOT_RENDER; }
    CVector FindTriggerPointCoors(Int32 ArgIndex);
    void CalculateBBProjection(CVector *pPoint1, CVector *pPoint2, CVector *pPoint3, CVector *pPoint4);
    C2dEffect *GetRandom2dEffect(int32 effectType, bool8 mustBeFree);
};

#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../Collision/ColModel.h"

inline float CEntity::GetBoundRadius() const
{
#ifdef SAMP_BUILD
    CBaseModelInfo *pMi = CModelInfo::GetModelInfo(m_nModelIndex);
    if (!pMi || !pMi->HasColModel())
        return 1.0f;
#endif
    return CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundRadius();
}
