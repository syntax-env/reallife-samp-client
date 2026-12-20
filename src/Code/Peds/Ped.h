#pragma once

#include <stddef.h>
#include "../Animation/AnimManagerData.h"
#include "../Audio/AEBasicDefinitions.h"
#include "../Audio/AEPedAudioEntity.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/AEPedWeaponAudioEntity.h"
#include "../Collision/StoredCollPoly.h"
#include "../Core/Endianness.h"
#include "../Core/Physical.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/HierarchyIds.h"
#include "PedIK.h"
#include "PedType.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"
#include "../../RWMBR/SDK/world/baclump.h"

// A ped's weapon slots (CPed::m_WeaponSlots), one per eWeaponSlot (name ours, not the original's (unconfirmed))
#define PED_NUM_WEAPON_SLOTS 13

struct AnimBlendFrameData;
class CAccident;
class CAnimBlendAssociation;
class CColPoint;
class CCoverPoint;
class CEntity;
class CEntryExit;
class CFire;
class CPed;
class CPedDamageResponse;
class CPedIntelligence;
class CPedStats;
class CPhysical;
class CPlayerPedData;
class CPtrList;
class CTaskSimpleHoldEntity;
class CVector;
class CVector2D;
class CVehicle;
class CWanted;
class CWeapon;

enum ePedState
{
    PED_NONE,
    PED_IDLE,
    PED_LOOK_ENTITY,
    PED_LOOK_HEADING,
    PED_WANDER_RANGE,
    PED_WANDER_PATH,
    PED_SEEK_POSITION,
    PED_SEEK_ENTITY,
    PED_FLEE_POSITION,
    PED_FLEE_ENTITY,
    PED_PURSUE,
    PED_FOLLOW_PATH,
    PED_SNIPER_MODE,
    PED_ROCKETLAUNCHER_MODE,
    PED_DUMMY,
    PED_PAUSE,
    PED_ATTACK,
    PED_FIGHT,
    PED_FACE_PHONE,
    PED_MAKE_PHONECALL,
    PED_CHAT,
    PED_MUG,
    PED_AIMGUN,
    PED_AI_CONTROL,
    PED_SEEK_CAR,
    PED_SEEK_BOAT_POSITION,
    PED_FOLLOW_ROUTE,
    PED_CPR,
    PED_SOLICIT,
    PED_BUY_ICE_CREAM,
    PED_INVESTIGATE_EVENT,
    PED_EVADE_STEP,
    PED_ON_FIRE,
    PED_SUNBATHE,
    PED_FLASH,
    PED_JOG,
    PED_ANSWER_MOBILE,
    PED_HANG_OUT,
    PED_STATES_NO_AI,
    PED_ABSEIL_FROM_HELI,
    PED_SIT,
    PED_JUMP,
    PED_FALL,
    PED_GETUP,
    PED_STAGGER,
    PED_EVADE_DIVE,
    PED_STATES_CAN_SHOOT,
    PED_ENTER_TRAIN,
    PED_EXIT_TRAIN,
    PED_ARREST_PLAYER,
    PED_DRIVING,
    PED_PASSENGER,
    PED_TAXI_PASSENGER,
    PED_OPEN_DOOR,
    PED_DIE,
    PED_DEAD,
    PED_DIE_BY_STEALTH,
    PED_CARJACK,
    PED_DRAGGED_FROM_CAR,
    PED_ENTER_CAR,
    PED_STEAL_CAR,
    PED_EXIT_CAR,
    PED_HANDS_UP,
    PED_ARRESTED,
    PED_DEPLOY_STINGER,
    PED_NUM_STATES,
};

enum eMoveState
{
    PEDMOVE_NONE,
    PEDMOVE_STILL,
    PEDMOVE_TURN_L,
    PEDMOVE_TURN_R,
    PEDMOVE_WALK,
    PEDMOVE_JOG,
    PEDMOVE_RUN,
    PEDMOVE_SPRINT,
};

enum eBulletHitType
{
    PED_MISS_HIT,
    PED_BODY_HIT,
    PED_HEAD_HIT,
};

class CPedFlags
{
public:
    unsigned int bIsStanding : 1;
    unsigned int bWasStanding : 1;
    unsigned int bIsLooking : 1;
    unsigned int bIsRestoringLook : 1;
    unsigned int bIsAimingGun : 1;
    unsigned int bIsRestoringGun : 1;
    unsigned int bCanPointGunAtTarget : 1;
    unsigned int bIsTalking : 1;
    unsigned int bInVehicle : 1;
    unsigned int bIsInTheAir : 1;
    unsigned int bIsLanding : 1;
    unsigned int bHitSomethingLastFrame : 1;
    unsigned int bIsNearCar : 1;
    unsigned int bRenderPedInCar : 1;
    unsigned int bUpdateAnimHeading : 1;
    unsigned int bRemoveHead : 1;
    unsigned int bFiringWeapon : 1;
    unsigned int bHasACamera : 1;
    unsigned int bPedIsBleeding : 1;
    unsigned int bStopAndShoot : 1;
    unsigned int bIsPedDieAnimPlaying : 1;
    unsigned int bStayInSamePlace : 1;
    unsigned int bKindaStayInSamePlace : 1;
    unsigned int bBeingChasedByPolice : 1;
    unsigned int bNotAllowedToDuck : 1;
    unsigned int bCrouchWhenShooting : 1;
    unsigned int bIsDucking : 1;
    unsigned int bGetUpAnimStarted : 1;
    unsigned int bDoBloodyFootprints : 1;
    unsigned int bDontDragMeOutCar : 1;
    unsigned int bStillOnValidPoly : 1;
    unsigned int bAllowMedicsToReviveMe : 1;
    unsigned int bResetWalkAnims : 1;
    unsigned int bOnBoat : 1;
    unsigned int bBusJacked : 1;
    unsigned int bFadeOut : 1;
    unsigned int bKnockedUpIntoAir : 1;
    unsigned int bHitSteepSlope : 1;
    unsigned int bCullExtraFarAway : 1;
    unsigned int bTryingToReachDryLand : 1;
    unsigned int bCollidedWithMyVehicle : 1;
    unsigned int bRichFromMugging : 1;
    unsigned int bChrisCriminal : 1;
    unsigned int bShakeFist : 1;
    unsigned int bNoCriticalHits : 1;
    unsigned int bHasAlreadyBeenRecorded : 1;
    unsigned int bUpdateMatricesRequired : 1;
    unsigned int bFleeWhenStanding : 1;
    unsigned int bMiamiViceCop : 1;
    unsigned int bMoneyHasBeenGivenByScript : 1;
    unsigned int bHasBeenPhotographed : 1;
    unsigned int bIsDrowning : 1;
    unsigned int bDrownsInWater : 1;
    unsigned int bHeadStuckInCollision : 1;
    unsigned int bDeadPedInFrontOfCar : 1;
    unsigned int bStayInCarOnJack : 1;
    unsigned int bDontFight : 1;
    unsigned int bDoomAim : 1;
    unsigned int bCanBeShotInVehicle : 1;
    unsigned int bPushedAlongByCar : 1;
    unsigned int bNeverEverTargetThisPed : 1;
    unsigned int bThisPedIsATargetPriority : 1;
    unsigned int bCrouchWhenScared : 1;
    unsigned int bKnockedOffBike : 1;
    unsigned int bDonePositionOutOfCollision : 1;
    unsigned int bDontRender : 1;
    unsigned int bHasBeenAddedToPopulation : 1;
    unsigned int bHasJustLeftCar : 1;
    unsigned int bIsInDisguise : 1;
    unsigned int bDoesntListenToPlayerGroupCommands : 1;
    unsigned int bIsBeingArrested : 1;
    unsigned int bHasJustSoughtCover : 1;
    unsigned int bKilledByStealth : 1;
    unsigned int bDoesntDropWeaponsWhenDead : 1;
    unsigned int bCalledPreRender : 1;
    unsigned int bBloodPuddleCreated : 1;
    unsigned int bPartOfAttackWave : 1;
    unsigned int bClearRadarBlipOnDeath : 1;
    unsigned int bNeverLeavesGroup : 1;
    unsigned int bTestForBlockedPositions : 1;
    unsigned int bRightArmBlocked : 1;
    unsigned int bLeftArmBlocked : 1;
    unsigned int bDuckRightArmBlocked : 1;
    unsigned int bMidriffBlockedForJump : 1;
    unsigned int bFallenDown : 1;
    unsigned int bUseAttractorInstantly : 1;
    unsigned int bDontAcceptIKLookAts : 1;
    unsigned int bHasAScriptBrain : 1;
    unsigned int bWaitingForScriptBrainToLoad : 1;
    unsigned int bHasGroupDriveTask : 1;
    unsigned int bCanExitCar : 1;
    unsigned int CantBeKnockedOffBike : 2;
    unsigned int bHasBeenRendered : 1;
    unsigned int bIsCached : 1;
    unsigned int bPushOtherPeds : 1;
    unsigned int bHasBulletProofVest : 1;
    unsigned int bUsingMobilePhone : 1;
    unsigned int bUpperBodyDamageAnimsOnly : 1;
    unsigned int bStuckUnderCar : 1;
    unsigned int bKeepTasksAfterCleanUp : 1;
    unsigned int bIsDyingStuck : 1;
    unsigned int bIgnoreHeightCheckOnGotoPointTask : 1;
    unsigned int bForceDieInCar : 1;
    unsigned int bCheckColAboveHead : 1;
    unsigned int bIgnoreWeaponRange : 1;
    unsigned int bDruggedUp : 1;
    unsigned int bWantedByPolice : 1;
    unsigned int bSignalAfterKill : 1;
    unsigned int bCanClimbOntoBoat : 1;
    unsigned int bPedHitWallLastFrame : 1;
    unsigned int bIgnoreHeightDifferenceFollowingNodes : 1;
    unsigned int bMoveAnimSpeedHasBeenSetByTask : 1;
    unsigned int bGetOutUpsideDownCar : 1;
    unsigned int bJustGotOffTrain : 1;
    unsigned int bDeathPickupsPersist : 1;
    unsigned int bTestForShotInVehicle : 1;
};

// CharCreatedBy values: the DWARF's anonymous enum of Ped.h (line 369)
enum
{
    UNUSED_CHAR,
    RANDOM_CHAR,
    MISSION_CHAR,
    REPLAY_CHAR,
};

// CantBeKnockedOffBike values: the DWARF's anonymous enum of Ped.h
enum
{
    KNOCKOFFBIKE_DEFAULT,
    KNOCKOFFBIKE_NEVER,
    KNOCKOFFBIKE_ALWAYSNORMAL,
    KNOCKOFFBIKE_EASY,
};

class CPed : public CPhysical
{
public:
    CAEPedAudioEntity m_PedAudioEntity;
    CAEPedSpeechAudioEntity m_PedSpeechAudioEntity;
    CAEPedWeaponAudioEntity m_PedWeaponAudioEntity;
protected:
    CPedIntelligence *m_pPedIntelligence;
    CPlayerPedData *m_pPlayerData;
    UInt8 CharCreatedBy;
private:
    ePedState m_nPedState;
    eMoveState m_eMoveState;
public:
    CStoredCollPoly m_storedCollPoly;
    float m_distTravelledSinceLastHeightCheck;
    CPedFlags m_nPedFlags;
    AnimBlendFrameData *m_aPedFrames[MAX_PED_NODES];
    AssocGroupId m_motionAnimGroup;
    CVector2D m_extractedVelocity;
    CAcquaintance m_acquaintances;
    RpClump *m_pWeaponClump;
    RwFrame *m_pWeaponFlashFrame;
    RpClump *m_pGogglesClump;
    bool *m_pbGogglesEffect;
    int16 m_nGunFlashBlendAmount;
    int16 m_nGunFlashBlendOutRate;
    int16 m_nGunFlashBlendAmount2;
    int16 m_nGunFlashBlendOutRate2;
    static uint16 m_sGunFlashBlendStart;
    static uint16 m_sGunFlashBlendOutRate;
    CPedIK m_ik;
    uint32 m_nAntiSpazTimer;
    eMoveState m_eMoveStateAnim;
    eMoveState m_eStoredMoveState;
    float m_nHealth;
    float m_nMaxHealth;
    float m_nArmour;
    UInt32 DontUseSmallerRemovalRange;
    CVector2D m_vecCurrentVelocity;
    float m_fCurrentHeading;
    float m_fDesiredHeading;
    float m_fHeadingChangeRate;
    float m_fHeadingChangeRateAccel;
    CPhysical *m_pGroundPhysical;
    CVector m_vecGroundOffset;
    CVector m_vecGroundNormal;
    CEntity *m_pEntityStandingOn;
    float m_fHitHeadHeight;
    CVehicle *m_pMyVehicle;
    CVehicle *m_pMyAccidentVehicle;
    CAccident *m_pAccident;
    int32 m_nPedType;
    CPedStats *m_pPedStats;
    CWeapon m_WeaponSlots[PED_NUM_WEAPON_SLOTS];
    eWeaponType m_eStoredWeapon;
    eWeaponType m_eDelayedWeapon;
    uint32 m_delayedAmmo;
    int8 m_nCurrentWeapon;
    uint8 m_nShootRate;
    uint8 m_nShootingAccuracy;
    CEntity *m_pEntLockOnTarget;
    CEntity *m_pEntMagnetizeTarget;
    CVector m_vecWeaponPrevPos;
    uint8 m_nWeaponSkill;
    uint8 m_nExtraMeleeCombo;
    uint8 m_nExtraMeleeComboFlags;
    UInt8 BleedingFrames;
    CFire *m_pFire;
    float FireDamageMultiplier;
    CEntity *m_pEntLookEntity;
    float m_fLookHeading;
    Int32 WeaponModelInHand;
    uint32 m_nUnconsciousTimer;
    uint32 m_nLookTimer;
    uint32 m_nAttackTimer;
    uint32 m_nTimeOfDeath;
    int8 m_nLimbRemoveIndex;
    UInt16 m_MoneyCarried;
    float m_wobble;
    float m_wobbleSpeed;
    static int32 nCloseBlockedLosWaitTime;
    static int32 nFarBlockedLosWaitTime;
    int8 LastDamagedWeaponType;
    CEntity *pLastDamageEntity;
    UInt32 LastDamagedTime;
    CVector m_vecAttachOffset;
    uint16 m_nAttachLookDirn;
    float m_fAttachHeadingLimit;
    float m_fAttachVerticalLimit;
    int32 m_nOriginalWeaponAmmo;
    CCoverPoint *m_pCoverPoint;
    CEntryExit *m_pLastEntryExit;
    float fRemoveRangeMultiplier;
    Int16 StreamedScriptBrainToLoad;
    UInt32 LastTalkSfx;
    UInt8 GetPedRadioCategory(UInt32);
    void SetRadioStation();
    void SetCharCreatedBy(const UInt8 a);
    UInt8 GetCharCreatedBy() const { return CharCreatedBy; }
    Bool8 GetPedTalking();
    void DisablePedSpeech(Int16 Curtail);
    void EnablePedSpeech();
    void DisablePedSpeechForScriptSpeech(Int16 Curtail);
    void EnablePedSpeechForScriptSpeech();
    Bool8 CanPedHoldConversation();
    void SayScript(tAudioEvent ScriptID, Bool8 OverideSilence, Bool8 bForceAudible, Bool8 bFrontEnd);
    Int16 Say(UInt16 Phrase, UInt32 StartTimeDelay, float Probability, Bool8 bOverideSilence, Bool8 bForceAudible,
              Bool8 bFrontEnd);
    void PlayHitSound(CPed *);
    Bool8 ServiceTalkingWhenDead();
    void ServiceTalking();
    explicit CPed(uint32);
    virtual ~CPed();  // vtable 0
    static void *operator new(size_t nSize);
    static void *operator new(size_t nSize, int32 index);
    static void operator delete(void *pVoid);
    static void operator delete(void *pVoid, int32 index);
    static void Initialise();
    static void Shutdown();
    virtual void DeleteRwObject();  // vtable 9
    virtual void SetModelIndex(uint32 index);  // vtable 6
    void SetPedStats(ePedStats nIndex);
    void SetPedDefaultDecisionMaker();
    virtual bool SetupLighting();  // vtable 20
    virtual void RemoveLighting(bool reset);  // vtable 21
    bool CanWeRunAndFireWithWeapon();
    static void Update();
    float WorkOutHeadingForMovingFirstPerson(float CurrentHeading);
    bool IsPointerValid();
    bool OurPedCanSeeThisEntity(CEntity *pEntity, bool bForTargetingPurposes);
    void SortPeds(CPed **apPeds, int32 nStartIndex, int32 nEndIndex);
    int32 GetLocalDirection(const CVector2D &dir);
    bool IsPedInControl();
    bool IsPedShootable();
    bool UseGroundColModel();
    bool CanSetPedState();
    bool CanBeArrested();
    bool CanStrafeOrMouseControl();
    void DoFootLanded(bool left, bool8 doWobble);
    void PlayFootSteps();
    void CalculateNewVelocity();
    void UpdatePosition();
    void CalculateNewOrientation();
    void ProcessBuoyancy();
    CWeapon *GetWeapon() { return &m_WeaponSlots[m_nCurrentWeapon]; }
    void SetShootingAccuracy(uint8 nShotAcc) { m_nShootingAccuracy = nShotAcc; }
    bool UseFreeAimMagnetize();
    CEntity *GetMagnetizeTarget() { return m_pEntMagnetizeTarget; }
    void SetWeaponLockOnTarget(CEntity *pEntLockOnTarget);
    CEntity *GetWeaponLockOnTarget() const { return m_pEntLockOnTarget; }
    void GetHeadAndFootPositions(CVector &vecPedHead, CVector &vecPedFeet, bool bOffset);
    void AddWeaponModel(int32 weaponId);
    void RemoveWeaponModel(int32 weaponId);
    void AddGogglesModel(int32 weaponId, bool *pbEffectFlag);
    void RemoveGogglesModel();
    void PutOnGoggles();
    void TakeOffGoggles();
    bool IsWearingGoggles() { return m_pGogglesClump != NULL; }
    void SetCurrentWeapon(int weaponSlot);
    void SetCurrentWeapon(eWeaponType weaponType);
    int32 GiveWeapon(eWeaponType weaponType, UInt32 ammoQuantity, bool GenerateOldWeaponPickup);
    void GiveDelayedWeapon(eWeaponType weaponType, UInt32 ammo);
    void RequestDelayedWeapon();
    int32 GetWeaponSlot(eWeaponType weaponType);
    void GrantAmmo(eWeaponType weaponType, UInt32 ammoQuantity);
    void SetAmmo(eWeaponType weaponType, UInt32 ammoQuantity);
    void ClearWeapon(eWeaponType weaponType);
    void ClearWeapons();
    bool DoWeHaveWeaponAvailable(eWeaponType weaponType);
    void RemoveWeaponWhenEnteringVehicle(int32 nVehicleType);
    void ReplaceWeaponWhenExitingVehicle();
    void RemoveWeaponForScriptedCutscene();
    void ReplaceWeaponForScriptedCutscene();
    bool DoGunFlash(int32 nDuration, bool bLHand);
    void SetGunFlashAlpha(bool bLHand);
    void ResetGunFlashAlpha();
    int8 GetWeaponSkill();
    int8 GetWeaponSkill(eWeaponType weaponType);
    void SetWeaponSkill(eWeaponType weaponType, int8 weaponSkill);
    float GetBikeRidingSkill();
    int32 GetPedState() const { return m_nPedState; }
    const char *GetPedStateString();
    void SetPedState(const ePedState pedState);
    void SetIdle();
    void SetLook(float fLookHeading);
    void SetLook(CEntity *pLookEntity);
    void SetLookTimer(uint32 nTime);
    void ClearLook();
    void Look();
    bool TurnBody();
    void SetAimFlag(float fLookHeading);
    void SetAimFlag(CEntity *pLookEntity);
    void ClearAimFlag();
    bool CanUseTorsoWhenLooking();
    void SetLookFlag(float fLookHeading, bool isPersistant, bool bOverride);
    void SetLookFlag(CEntity *pLookEntity, bool bIsPersistant, bool bOverride);
    void ClearLookFlag();
    void ClearAll();
    void SetMoveState(eMoveState MoveState);
    virtual void SetMoveAnim();  // vtable 24
    void SetMoveAnimSpeed(CAnimBlendAssociation *pAnim);
    void StopNonPartialAnims();
    void RestartNonPartialAnims();
    eMoveState GetMoveState() const { return m_eMoveState; }
    void SetPedType(int32 PedType) { m_nPedType = PedType; }
    int32 GetPedType() const { return m_nPedType; }
    void SetIsStanding(bool bIsStanding) { m_nPedFlags.bIsStanding = bIsStanding; }
    bool GetIsStanding() const { return m_nPedFlags.bIsStanding; }
    void SetWasStanding(bool bWasStanding) { m_nPedFlags.bWasStanding = bWasStanding; }
    bool GetWasStanding() const { return m_nPedFlags.bWasStanding; }
    virtual void ProcessControl();  // vtable 11
    virtual void PreRender();  // vtable 18
    void PreRenderAfterTest();
    virtual void Render();  // vtable 19
    virtual void SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                                bool &bSkipCol, bool &bForceBuildingCol,
                                                bool &bForceSoftCol);  // vtable 16
    virtual uint8 SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed,
                                                  bool &bDoPreCheckAtHalfSpeed);  // vtable 17
    Bool8 CanBeDeleted();
    Bool8 CanBeDeletedEvenInVehicle();
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 15
    void KillPedWithCar(CVehicle *pVehicle, float fImpulse, bool bAddAnims);
    bool CanSeeEntity(CEntity *pEntity, float viewAngle);
    void ReactToAttack(CEntity *);
    bool IsPlayer() const;
    void CreateDeadPedWeaponPickups();
    void CreateDeadPedPickupCoors(float *pResultX, float *pResultY, float *pResultZ);
    void SetPedPositionInCar();
    void SetPedPositionInTrain();
    void SetStayInSamePlaceFlag(bool bValue) { m_nPedFlags.bStayInSamePlace = bValue; }
    void SetKindaStayInSamePlaceFlag(bool bValue) { m_nPedFlags.bKindaStayInSamePlace = bValue; }
    void RemoveBodyPart(int32 index, int8 dirn);
    void SpawnFlyingComponent(int32 index, int8 dirn);
    uint8 DoesLOSBulletHitPed(CColPoint &colPoint);
    uint8 IsPedHeadAbovePos(float fTestHeight);
    void SetHeadingRate(float fRate) { m_fHeadingChangeRate = fRate; }
    void RestoreHeadingRate();
    static void RestoreHeadingRateCB(CAnimBlendAssociation *pAnim, void *pData);
    void CreateDeadPedMoney();
    void DeadPedMakesTyresBloody();
    void MakeTyresMuddySectorList(CPtrList &list);
    virtual void FlagToDestroyWhenNextProcessed();  // vtable 22
    void SetJump();
    void RemoveWeaponAnims(int32 nWeaponType, float fBlendDelta);
    bool PositionPedOutOfCollision(int nDoor, CVehicle *pVehicle, bool bUseNodes);
    bool PositionAnyPedOutOfCollision();
    static void FinishJumpCB(CAnimBlendAssociation *pAnim, void *pData);
    CEntity *AttachPedToEntity(CEntity *pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit,
                               eWeaponType nWeaponType);
    CEntity *AttachPedToBike(CEntity *pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit, float fVerticalLimit,
                             eWeaponType nWeaponType);
    void DettachPedFromEntity();
    void PositionAttachedPed();
    void Undress(char *ModelFilename);
    void Dress();
    void UpdateStatEnteringVehicle();
    void UpdateStatLeavingVehicle();
    CTaskSimpleHoldEntity *GetHoldingTask();
    CEntity *GetEntityThatThisPedIsHolding();
    void DropEntityThatThisPedIsHolding(bool8 deleteObj);
    bool8 CanThrowEntityThatThisPedIsHolding();
    // its copies record GetPedState (CVehicle::RenderDriverAndPassengers)
    bool DoesRenderAndPreRenderThroughVehicle() { return GetPedState() == PED_DRIVING; }
    bool PedIsInvolvedInConversation();
    bool PedIsReadyForConversation(bool bRandomConversation);
    bool PedCanPickUpPickUp();
    static void ShoulderBoneRotation(RpClump *pClump);
protected:
    virtual int32 ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints);  // vtable 23
public:
    CPlayerPedData *GetPlayerData() const { return m_pPlayerData; }
    CWanted *GetPlayerWanted() const;  // defined after the class: needs CPlayerPedData
    CPedIntelligence *GetPedIntelligence() const { return m_pPedIntelligence; }
    bool IsAlive() const;
    void SetDesiredHeading(const float fDesiredHeading) { m_fDesiredHeading = fDesiredHeading; }
    float GetDesireadHeading() const { return m_fDesiredHeading; }
    void SetCurrentHeading(const float fCurrentHeading) { m_fCurrentHeading = fCurrentHeading; }
    float GetCurrentHeading() const { return m_fCurrentHeading; }
    void SetHeadingChangeRate(const float fRate) { m_fHeadingChangeRate = fRate; }
    float GetHeadingChangeRate() const { return m_fHeadingChangeRate; }
    void SetHealth(const float);
    float GetHealth() const { return m_nHealth; }
    void SetArmour(const float);
    float GetArmour() const;
    void ApplyDamageResponse(const CPedDamageResponse &);
    void GetBonePosition(RwV3d &posn, uint32 boneTag, bool bCalledFromCamera);
    void GetTransformedBonePosition(RwV3d &posn, uint32 boneTag, bool bCalledFromCamera);
    void ReleaseCoverPoint();
    CEntity *GiveObjectToPedToHold(int32 modelIndex, bool8 dropCurrentObj);
    void GiveWeaponAtStartOfFight();
    void GiveWeaponWhenJoiningGang();
    bool8 IsPlayingHandSignal();
    void StopPlayingHandSignal();
    float GetWalkAnimSpeed();
    virtual bool Save();  // vtable 25
    virtual bool Load();  // vtable 26
};

class CPedSaveStructure
{
public:
    CVector m_Position;
    float m_heading;
    float m_nHealth;
    float m_nArmour;
    CWeaponSaveStructure m_WeaponSlots[PED_NUM_WEAPON_SLOTS];
    UInt8 m_CharCreatedBy;
    int8 m_nCurrentWeapon;
    uint8 m_nAreaCode;
    int32 m_lastEntryExit;
    uint8 m_nExtraMeleeCombo;
    uint8 m_nExtraMeleeComboFlags;
    CPedFlags m_nPedFlags;
    CPhysical::CPhysicalFlags m_nPhysicalFlags;
    void Construct(CPed *pPed);
    void Extract(CPed *pPed);
};

#include "../Core/player.h"

inline CWanted *CPed::GetPlayerWanted() const
{
    return m_pPlayerData ? m_pPlayerData->m_Wanted : NULL;
}

// defined in Ped.cpp; which header declares them isn't in the DWARF (this one, unconfirmed)
bool IsPedPointerValid(CPed *pPed);
bool IsPedPointerValid_NotInWorld(CPed *pPed);

// defined at the end of the header in the original (ped.h:1064): an out-of-line copy lands where its address is taken
inline void CPed::FinishJumpCB(CAnimBlendAssociation *pAnim, void *pData)
{
}
