#pragma once

#include <stddef.h>
#include "../Core/Endianness.h"
#include "../Core/Entity.h"
#include "../Core/Physical.h"
#include "../Core/dma.h"
#include "../Maths/matrix.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RWMBR/SDK/src/batextur.h"

class CDummyObject;
class CEntity;
class CFire;
class CMatrix;
class CObject;
class CObjectInfo;
class CPhysical;
class CPtrNodeDoubleLink;
class CVector;

// ObjectCreatedBy values: the DWARF's anonymous enum of Object.h (line 36). RANDOM_OBJECT is CObject's default,
// GAME_OBJECT what game code makes (hand objects, projectiles, procedural objects), MISSION_BRAIN_OBJECT what the
// script commands make for streamed scripts and brains (script.cpp, script3.cpp)
enum
{
    UNUSED_OBJECT,
    RANDOM_OBJECT,
    MISSION_OBJECT,
    TEMP_OBJECT,
    CUTSCENE_OBJECT,
    GAME_OBJECT,
    MISSION_BRAIN_OBJECT
};

// m_nCollisionDamageEffect values: an anonymous enum in the DWARF (Object.h:42)
enum
{
    D_EFFECT_NONE = 0,
    D_EFFECT_CHANGE_MODEL = 1,
    D_EFFECT_SMASH_COMPLETELY = 20,
    D_EFFECT_CHANGE_THEN_SMASH = 21,
    D_EFFECT_BREAKABLE = 200,
    D_EFFECT_BREAKABLE_REMOVE = 202,
};

// CObjectInfo::m_nCollisionSpecial values: an anonymous enum in the DWARF (Object.h:57)
enum
{
    OB_COL_DEFAULT,
    OB_COL_LPOST,
    OB_COL_SMALLBOX,
    OB_COL_BIGBOX,
    OB_COL_FENCE,
    OB_COL_GRENADE,
    OB_COL_SWINGDOOR,
    OB_COL_LOCKDOOR,
    OB_COL_HANGING,
    OB_COL_POOLBALL,
};

// arm64 lays CObject's own members out with 4-byte alignment (its DWARF: m_pObjectInfo at 0x1c4, m_pFire at 0x1cc,
// 0x1f8 bytes), so the header packs it, as phones.h does CPhone; armv7 is the same either way. The classes deriving
// from it aren't packed (CHandObject::m_pTexture at 0x208).
#pragma pack(push, 4)
// CObjectInfo::m_CamAvoidThis (object.dat's camera column): whether the camera collides with the object, the DWARF's
// anonymous enum (Object.h:70)
enum
{
    CAMERA_DISALLOW_COLLISION,
    CAMERA_ALLOW_COLLISION_PED_ONLY,
    CAMERA_ALLOW_COLLISION,
    CAMERA_ALLOW_COLLISION_VEHICLE_ONLY,
};

class CObject : public CPhysical
{
public:
    enum
    {
        OBJECT_DOESNT_USE_SCRIPT_BRAIN,
        OBJECT_SCRIPT_BRAIN_NOT_LOADED,
        OBJECT_WAITING_FOR_SCRIPT_BRAIN_TO_LOAD,
        OBJECT_RUNNING_SCRIPT_BRAIN,
    };
    CPtrNodeDoubleLink *m_pControlListNode;
    UInt8 ObjectCreatedBy;
    UInt8 ObjectMessage;
    UInt16 ObjectMessageAmount;
    struct CObjectFlags
    {
        uint32 bIsPickUp : 1;
        uint32 bNoPickUpEffects : 1;
        uint32 bPickUpCostsMoney : 1;
        uint32 bPickUpOutOfStock : 1;
        uint32 bGlassShattered : 1;
        uint32 bGlassBrokenAltogether : 1;
        uint32 bHasExploded : 1;
        uint32 bParentIsACar : 1;
        uint32 bLampPostCollision : 1;
        uint32 bCanBeTargettedByPlayer : 1;
        uint32 bHasBeenShattered : 1;
        uint32 bTrainNearby : 1;
        uint32 bHasBeenPhotographed : 1;
        uint32 bIsStealable : 1;
        uint32 bWasDoorLocked : 1;
        uint32 bDoorOpenedEnough : 1;
        uint32 bReferencedCollision : 1;
        uint32 bScaled : 1;
        uint32 bWinchCanPickMeUp : 1;
        uint32 bLandedOnMovingCol : 1;
        uint32 ScriptBrainStatus : 2;
        uint32 bFadeOut : 1;
        uint32 bCalculateLighting : 1;
        uint32 bEnableDisabledAttractors : 1;
        uint32 bDoPreRenderButDontRender : 1;
    };
    CObject::CObjectFlags m_nObjectFlags;
    uint8 m_nCollisionDamageEffect;
    UInt8 m_nStoredCollisionDamageEffect;
    UInt8 KeepieUppyCounter;
    Int8 m_Garage;
    int8 LastDamagedWeaponType;
    uint8 m_storedCollisionLighting;
    int16 m_nParentModelIndex;
    uint8 m_colour1;
    uint8 m_colour2;
    uint8 m_colour3;
    uint8 m_colour4;
    uint32 m_nEndOfLifeTime;
    static uint16 nNoTempObjects;
    static int16 nBodyCastHealth;
    static float fDistToNearestTree;
    static bool bArea51SamSiteDisabled;
    static bool bAircraftCarrierSamSiteDisabled;
    float m_fHealth;
    float m_fOriginalAngle;
    float m_fScale;
    CObjectInfo *m_pObjectInfo;
    CFire *m_pFire;
    Int16 StreamedScriptBrainToLoad;
private:
    const char *m_remapTxdName;
    RwTexture *m_pRemapTexture;
    CDummyObject *m_pRelatedDummy;
    int32 m_burnTimer;
    float m_burnMult;
public:
    CObject();
    explicit CObject(int32, bool);
    CObject(CDummyObject *);
    virtual ~CObject();  // vtable 0
    static CObject *Create(int32 nModelIndex, bool CreateRWObject);
    static CObject *Create(CDummyObject *pDummy);
    static void *operator new(size_t nSize);
    static void *operator new(size_t nSize, int32 index);
    static void operator delete(void *pVoid);
    virtual bool SetupLighting();  // vtable 20
    virtual void RemoveLighting(bool reset);  // vtable 21
    virtual void CreateRwObject();  // vtable 8
    void Init();
    Bool8 CanBeDeleted();
    CDummyObject *GetRelatedDummy() { return m_pRelatedDummy; }
    void SetRelatedDummy(CDummyObject *pDummy);
    void SetDamageEffect(int nEffect) { m_nCollisionDamageEffect = nEffect; }
    virtual void ProcessControl();  // vtable 11
    void ProcessControlLogic();
    virtual void PreRender();  // vtable 18
    virtual void Render();  // vtable 19
    virtual void SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                                bool &bSkipCol, bool &bForceBuildingCol,
                                                bool &bForceSoftCol);  // vtable 16
    virtual uint8 SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed,
                                                  bool &bDoPreCheckAtHalfSpeed);  // vtable 17
    virtual void SetIsStatic(bool bIsStatic);  // vtable 5
    void ProcessSamSiteBehaviour();
    static void SetMatrixForTrainCrossing(CMatrix *pMatr, float Angle);
    void ProcessTrainCrossingBehaviour();
    void ProcessGarageDoorBehaviour();
    void ObjectDamage(float fImpulse, CVector *colPos, CVector *colNormal, CEntity *pEntityResponsible,
                      eWeaponType WeaponUsed);
    void ObjectFireDamage(float Amount, CEntity *pEntityResponsible);
    void GetLightingFromCollisionBelow();
    bool8 TryToExplode();
    void Explode();
    bool8 IsObjectDamaged()
    {
        if (m_nFlags.bRenderDamaged || !m_nFlags.bIsVisible)
            return TRUE;
        return FALSE;
    }
    void SetObjectTargettable(Bool8 bTargettable);
    Bool8 CanBeTargetted();
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 15
    void RefModelInfo(int32 nModelIdx);
    static void TryToFreeUpTempObjects(int32 num);
    static void DeleteAllTempObjects();
    static void DeleteAllTempObjectsInArea(CVector Centre, float Radius);
    static void DeleteAllMissionObjects();
    void SetRemapTexture(RwTexture *pTexture, const char *txdName);
    void AddToControlCodeList();
    void RemoveFromControlCodeList();
    void SetObjectScale(float scale) { m_fScale = scale; }
    float GetRopeHeight();
    void SetRopeHeight(float Val);
    CPhysical *GetObjectCarriedWithRope();
    void ReleaseObjectCarriedWithRope();
    void GrabObjectToCarryWithRope(CPhysical *pTarget);
    bool CanBeUsedToTakeCoverBehind();
    void ResetDoorAngle();
    void LockDoor();
    void DoBurnEffect();
    bool Save();
    bool Load();
};
#pragma pack(pop)

#pragma pack(push, 2)
class CObjectSaveStructure
{
public:
    CCompressedMatrix m_CompressedMatrix;
    UInt8 m_ObjMessage;
    UInt16 m_ObjMessageAmount;
    uint32 m_nEndOfLifeTime;
    CEntity::CFlags m_nEntityFlags;
    uint8 m_pad;
    CObject::CObjectFlags m_nObjectFlags;
    UInt8 m_ObjectCreatedBy;
    uint8 m_CollisionDamageEffect;
    UInt8 m_StoredCollisionDamageEffect;
    UInt8 m_FlagsNeededByScripts;
    Int16 StreamedScriptBrainToLoad;
    void Construct(CObject *pObject);
    void Extract(CObject *pObject);
};
#pragma pack(pop)
