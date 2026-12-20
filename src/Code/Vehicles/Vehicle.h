#pragma once

#include <stddef.h>
#include "../Animation/AnimManagerData.h"
#include "../Audio/AEVehicleAudioEntity.h"
#include "../Collision/StoredCollPoly.h"
#include "../Control/autopilot.h"
#include "../Core/Endianness.h"
#include "../Core/Physical.h"
#include "../Core/dma.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "DamageMgr.h"
#include "handlingMgr.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/world/baclump.h"

class CBaseModelInfo;
class CColModel;
class CColPoint;
class CEntity;
class CFire;
class CMatrix;
class CPed;
class CPhysical;
class CPtrList;
class CRideAnimData;
class CVector;
class CVehicle;
class CVehicleModelInfo;
class CWeapon;
class FxSystem_c;
struct UpgradePosnDesc;

enum eBikeWheelSpecial
{
    BIKE_WHEEL_F_STD,
    BIKE_WHEEL_R_STD,
    BIKE_WHEEL_F_SLIP,
    BIKE_WHEEL_R_SLIP,
    BIKE_WHEEL_R_HBRAKE,
    BIKE_WHEEL_R_SLIPBRAKE,
};

enum eCarLockState
{
    CARLOCK_NONE,
    CARLOCK_UNLOCKED,
    CARLOCK_LOCKED,
    CARLOCK_LOCKOUT_PLAYER_ONLY,
    CARLOCK_LOCKED_PLAYER_INSIDE,
    CARLOCK_LOCKED_INITIALLY,
    CARLOCK_FORCE_SHUT_DOORS,
    CARLOCK_LOCKED_BUT_CAN_BE_DAMAGED,
};

// Name ours, not the original's (unconfirmed): FlyingControl's controls given as this are read from the pad
#define FLYING_CONTROL_FROM_PAD -9999.99f

enum eFlightModel
{
    FLIGHTMODEL_DODO,
    FLIGHTMODEL_RCPLANE,
    FLIGHTMODEL_RCHELI,
    FLIGHTMODEL_PLANE,
    FLIGHTMODEL_PLANE_LOWPOWER,
    FLIGHTMODEL_PLANE_GLIDER,
    FLIGHTMODEL_HELI,
    FLIGHTMODEL_HELI2,
    FLIGHTMODEL_AUTOGYRO,
};

enum eVehicleAppearance
{
    APR_UNKNOWN,
    APR_CAR,
    APR_BIKE,
    APR_HELI,
    APR_BOAT,
    APR_PLANE,
};

// CVehicle::m_SelectedWeapon (the DWARF's anonymous enum, Vehicle.h:165)
enum
{
    SELECTEDWEAPON_NONE,
    SELECTEDWEAPON_GUNS,
    SELECTEDWEAPON_BOMBS,
    SELECTEDWEAPON_HSMISSILES,
    SELECTEDWEAPON_MISSILES,
};

enum eOrdnanceType
{
    ORDNANCE_TYPE_NONE,
    ORDNANCE_TYPE_PRIMARY,
    ORDNANCE_TYPE_SECONDARY,
};

// Name ours, not the original's (unconfirmed): a vehicle with less health than this is on fire (its engine fire,
// smoke and blow-up timer)
#define VEHICLE_HEALTH_ON_FIRE 250.0f

// CarAlarmState's values besides the time left (names ours, not the original's (unconfirmed))
#define CAR_ALARM_PENDING 0xffff  // an armed alarm (a generated car's), set off when the car is hit or entered
#define CAR_ALARM_DURATION_MS 15000  // and how long it then sounds

// m_nGettingInFlags and m_nGettingOutFlags bits, one per door (CCarEnterExit::ComputeDoorFlag), and the pairs a
// bike's or tandem vehicle's seat, or a car with no passenger seats, takes (names ours, not the original's
// (unconfirmed))
#define CAR_DOOR_FLAG_LF 1
#define CAR_DOOR_FLAG_LR 2
#define CAR_DOOR_FLAG_LEFT 3  // LF and LR
#define CAR_DOOR_FLAG_RF 4
#define CAR_DOOR_FLAG_FRONT 5  // LF and RF
#define CAR_DOOR_FLAG_RR 8
#define CAR_DOOR_FLAG_REAR 10  // LR and RR

// who created the vehicle (anonymous in the DWARF, Vehicle.h:109)
enum
{
    UNUSED_VEHICLE,
    RANDOM_VEHICLE,
    MISSION_VEHICLE,
    PARKED_VEHICLE,
    PERMANENT_VEHICLE,
};

// CVehicle::WinchType, the DWARF's anonymous enum (Vehicle.h:156)
enum
{
    WINCHTYPE_NONE,
    WINCHTYPE_MAGNET,
    WINCHTYPE_PEOPLEPICKUP,
    WINCHTYPE_RCHELI,
};

// SetComponentRotation's axis (anonymous in the DWARF, Vehicle.h:199)
enum
{
    ROT_AXIS_X,
    ROT_AXIS_Y,
    ROT_AXIS_Z,
};

// OverrideLights (anonymous in the DWARF, Vehicle.h:201)
enum
{
    NO_CAR_LIGHT_OVERRIDE,
    FORCE_CAR_LIGHTS_OFF,
    FORCE_CAR_LIGHTS_ON,
};

class CRideAnimData
{
public:
    AssocGroupId m_animGroup;
    float m_fBarSteerAngle;
    float m_fLeanAngle;
    float m_fDesiredLeanAngle;
    float m_fLeanFwd;
    float m_fAnimLeanLeft;
    float m_fAnimLeanFwd;
    CRideAnimData();
    ~CRideAnimData();
};

typedef struct
{
    float fStdUpper;
    float fStdLower;
    float fJackedUpper;
    float fJackedLower;
    float fStoppedUpper;
    float fStoppedLower;
    float aScriptControl[4];
} tHydraulicData;

class CVehicle : public CPhysical
{
public:
    CAEVehicleAudioEntity m_VehicleAudioEntity;
    tHandlingData *pHandling;
    tFlyingHandlingData *pFlyingHandling;
    uint32 hFlagsLocal;
    CAutoPilot AutoPilot;
    struct CVehicleFlags
    {
        UInt8 bIsLawEnforcer : 1;
        UInt8 bIsAmbulanceOnDuty : 1;
        UInt8 bIsFireTruckOnDuty : 1;
        UInt8 bIsLocked : 1;
        UInt8 bEngineOn : 1;
        UInt8 bIsHandbrakeOn : 1;
        UInt8 bLightsOn : 1;
        UInt8 bFreebies : 1;
        UInt8 bIsVan : 1;
        UInt8 bIsBus : 1;
        UInt8 bIsBig : 1;
        UInt8 bLowVehicle : 1;
        UInt8 bComedyControls : 1;
        UInt8 bWarnedPeds : 1;
        UInt8 bCraneMessageDone : 1;
        UInt8 bTakeLessDamage : 1;
        UInt8 bIsDamaged : 1;
        UInt8 bHasBeenOwnedByPlayer : 1;
        UInt8 bFadeOut : 1;
        UInt8 bIsBeingCarJacked : 1;
        UInt8 bCreateRoadBlockPeds : 1;
        UInt8 bCanBeDamaged : 1;
        UInt8 bOccupantsHaveBeenGenerated : 1;
        UInt8 bGunSwitchedOff : 1;
        UInt8 bVehicleColProcessed : 1;
        UInt8 bIsCarParkVehicle : 1;
        UInt8 bHasAlreadyBeenRecorded : 1;
        UInt8 bPartOfConvoy : 1;
        UInt8 bHeliMinimumTilt : 1;
        UInt8 bAudioChangingGear : 1;
        UInt8 bIsDrowning : 1;
        UInt8 bTyresDontBurst : 1;
        UInt8 bCreatedAsPoliceVehicle : 1;
        UInt8 bRestingOnPhysical : 1;
        UInt8 bParking : 1;
        UInt8 bCanPark : 1;
        UInt8 bFireGun : 1;
        UInt8 bDriverLastFrame : 1;
        UInt8 bNeverUseSmallerRemovalRange : 1;
        UInt8 bIsRCVehicle : 1;
        UInt8 bAlwaysSkidMarks : 1;
        UInt8 bEngineBroken : 1;
        UInt8 bVehicleCanBeTargetted : 1;
        UInt8 bPartOfAttackWave : 1;
        UInt8 bWinchCanPickMeUp : 1;
        UInt8 bImpounded : 1;
        UInt8 bVehicleCanBeTargettedByHS : 1;
        UInt8 bSirenOrAlarm : 1;
        UInt8 bHasGangLeaningOn : 1;
        UInt8 bGangMembersForRoadBlock : 1;
        UInt8 bDoesProvideCover : 1;
        UInt8 bMadDriver : 1;
        UInt8 bUpgradedStereo : 1;
        UInt8 bConsideredByPlayer : 1;
        UInt8 bPetrolTankIsWeakPoint : 1;
        UInt8 bDisableParticles : 1;
        UInt8 bHasBeenResprayed : 1;
        UInt8 bUseCarCheats : 1;
        UInt8 bDontSetColourWhenRemapping : 1;
    };
    CVehicle::CVehicleFlags m_nVehicleFlags;
    UInt32 m_TimeOfCreation;
    uint8 m_colour1;
    uint8 m_colour2;
    uint8 m_colour3;
    uint8 m_colour4;
    int8 m_comp1;
    int8 m_comp2;
    int16 m_upgrades[15];
    float m_wheelScale;
    UInt16 CarAlarmState;
    UInt16 ForcedRandomSeed;
    CPed *pDriver;
    CPed *pPassengers[8];
    uint8 m_nNumPassengers;
    uint8 m_nNumGettingIn;
    uint8 m_nGettingInFlags;
    uint8 m_nGettingOutFlags;
    uint8 m_nMaxPassengers;
    uint8 m_windowsOpenFlags;
    int8 m_nNitroBoosts;
    int8 m_nSpecialColModel;
    CEntity *pEntityWeAreOnForVisibilityCheck;
    CFire *m_pFire;
    float m_fSteerAngle;
    float m_f2ndSteerAngle;
    float m_fGasPedal;
    float m_fBrakePedal;
protected:
    UInt8 VehicleCreatedBy;
    float cachedTotalSteer;
public:
    Int16 ExtendedRemovalRange;
    UInt8 BombOnBoard : 3;
    UInt8 OverrideLights : 2;
    UInt8 WinchType : 2;
    UInt8 m_GunsCycleIndex : 2;
    UInt8 m_OrdnanceCycleIndex : 2;
    UInt8 nUsedForCover;
    UInt8 AmmoInClip;
    UInt8 PacMansCollected;
    UInt8 PedsPositionForRoadBlock;
    UInt8 NumPedsForRoadBlock;
    float nBodyDirtLevel;
    uint8 m_nCurrentGear;
    float m_fGearChangeCount;
    float m_fWheelSpinForAudio;
    static float WHEELSPIN_TARGET_RATE;
    static float WHEELSPIN_INAIR_TARGET_RATE;
    static float WHEELSPIN_RISE_RATE;
    static float WHEELSPIN_FALL_RATE;
    float m_nHealth;
    CVehicle *m_pTowingVehicle;
    CVehicle *m_pVehicleBeingTowed;
    bool m_bFireAutoFlare;
    CEntity *pBombOwner;
    UInt32 DontUseSmallerRemovalRange;
    UInt32 TimeOfLastShotFired;
    uint32 m_nTimeOfDeath;
    UInt16 GetOutOfCarTimer;
    UInt16 DelayedExplosion;
    CEntity *pDelayedExplosionInflictor;
    float LastFrontHeight;
    float LastRearHeight;
    UInt8 NumOilSpillsToDo;
    float OilSpillLastX;
    float OilSpillLastY;
    eCarLockState m_eDoorLockState;
    uint32 m_LastTimePrimaryFired;
    uint32 m_LastTimeSecondaryFired;
    UInt32 m_LastTimeGunFired;
    int8 LastDamagedWeaponType;
    CEntity *pLastDamageEntity;
    UInt8 m_nRadioStation;
    UInt8 m_nRainHitCount;
    UInt8 m_nSoundIndex;
    UInt8 m_SelectedWeapon;
    UInt32 m_cHorn;
    UInt8 m_nHornPattern;
    UInt8 m_NoHornCount;
    UInt8 ComedyControlsState;
    uint8 m_hassleStatus;
    CStoredCollPoly StoredCollPolys[2];
    uint8 m_storedCollisionLighting[4];
    FxSystem_c *m_fxSysEngOverheat;
    FxSystem_c *m_fxSysEngFire;
    FxSystem_c *m_fxSysHeliDust;
    uint8 m_bLightOnFR : 1;
    uint8 m_bLightOnFL : 1;
    uint8 m_bLightOnRR : 1;
    uint8 m_bLightOnRL : 1;
    static bool8 ms_forceVehicleLightsOff;
    static bool s_bPlaneGunsEjectShellCasings;
    static float m_fAirResistanceMult;
    static float ms_fRailTrackResistance;
    static float ms_fRailTrackResistanceDefault;
    static bool bDisableRemoteDetonation;
    static bool bDisableRemoteDetonationOnContact;
    static bool m_bEnableMouseSteering;
    static bool m_bEnableMouseFlying;
    static int m_nLastControlInput;
    static CColModel m_aSpecialColModel[4];
    static CVehicle *m_aSpecialColVehicle[4];
    static tHydraulicData m_aSpecialHydraulicData[4];
    static CEntity *m_pTappedGasTankVehicle;
protected:
    RwTexture *pCustomPlateTexture;
    float fSteer;
    int32 m_baseVehicleType;
    int32 m_vehicleType;
    const char *m_remapTxdName;
    const char *m_newRemapTxdName;
    RwTexture *m_pRemapTexture;
public:
    bool GetHasDualExhausts();
protected:
    float GetNewSteeringAmt();
public:
    static void *operator new(size_t nSize);
    static void *operator new(size_t nSize, int32 index);
    static void operator delete(void *pVoid);
    static void operator delete(void *pVoid, int32 index);
    explicit CVehicle(UInt8);
    virtual ~CVehicle();  // vtable 0
    static void Shutdown();
    virtual void SetModelIndex(uint32 index);  // vtable 6
    virtual bool SetupLighting();  // vtable 20
    virtual void RemoveLighting(bool reset);  // vtable 21
    virtual void PreRender();  // vtable 18
    virtual void Render();  // vtable 19
    void SetupRender();
    void ResetAfterRender();
    virtual void DeleteRwObject();  // vtable 9
    virtual void SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                                bool &bSkipCol, bool &bForceBuildingCol,
                                                bool &bForceSoftCol);  // vtable 16
    virtual uint8 SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed,
                                                  bool &bDoPreCheckAtHalfSpeed);  // vtable 17
    virtual void ProcessControlCollisionCheck(bool bDoMovement) {}  // vtable 24
    Bool8 CanBeDeleted() const;
    virtual void ProcessControlInputs(uint8 CtrlNum) {}  // vtable 25
    virtual void GetComponentWorldPosition(int32 component, CVector &posn) {}  // vtable 26
    virtual bool IsComponentPresent(int32 component) const { return false; }  // vtable 27
    virtual void OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample) {
    }  // vtable 28
    virtual void ProcessOpenDoor(CPed *pPed, uint32 nDoor, uint32 nAnimGroupId, uint32 nAnimId,
                                 float fCurrTime);  // vtable 29
    virtual float GetDooorAngleOpenRatio(const eDoors doorId) const;  // vtable 30
    virtual bool IsDoorReady(eDoors DoorID) const { return false; }  // vtable 31
    virtual bool IsDoorFullyOpen(eDoors DoorID) const { return false; }  // vtable 32
    virtual bool IsDoorClosed(eDoors DoorID) const { return false; }  // vtable 33
    virtual bool IsDoorMissing(eDoors DoorID) const { return false; }  // vtable 34
    virtual float GetDooorAngleOpenRatio(uint32 iDoorID) const { return 0.0f; }  // vtable 35
    virtual bool IsDoorReady(uint32 iDoorID) const { return false; }  // vtable 36
    virtual bool IsDoorFullyOpen(uint32 iDoorID) const { return false; }  // vtable 37
    virtual bool IsDoorClosed(uint32 DoorID) const { return false; }  // vtable 38
    virtual bool IsDoorMissing(uint32 iDoorID) const { return false; }  // vtable 39
    void SetRemapTexDictionary(const char *name);
    int32 GetRemapIndex();
    void SetRemap(int32 index);
    virtual bool IsOpenTopCar() const { return false; }  // vtable 40
    virtual void RemoveRefsToVehicle(CEntity *pEntity) {}  // vtable 41
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene) {}  // vtable 42
    virtual void BlowUpCarCutSceneNoExtras(bool bDontShakeCam, bool bDontSpawnStuff, bool bNoExplosion, bool bMakeSound)
    {
    }  // vtable 43
    virtual bool SetUpWheelColModel(CColModel *pColModel) { return false; }  // vtable 44
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce) { return false; }  // vtable 45
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset) { return false; }  // vtable 46
    virtual void ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim);  // vtable 47
    virtual CRideAnimData *GetRideAnimData() { return NULL; }  // vtable 48
    void DoDriveByShootings();
    virtual void SetupSuspensionLines() {}  // vtable 49
    virtual CVector AddMovingCollisionSpeed(CVector &vecOffset) { return CVector(0.0f, 0.0f, 0.0f); }  // vtable 50
    void UpdateClumpAlpha();
    void KillPedsInVehicle();
    void KillPedsGettingInVehicle();
    void ActivateBomb();
    void ActivateBombWhenEntered();
    virtual void Fix() {}  // vtable 51
    virtual void SetupDamageAfterLoad() {}  // vtable 52
    virtual void DoBurstAndSoftGroundRatios() {}  // vtable 53
    virtual float GetHeightAboveRoad() const
    {
        return -CModelInfo::GetColModel(m_nModelIndex).GetBoundBoxMin().z;
    }  // vtable 54
    virtual void PlayCarHorn() {}  // vtable 55
    virtual int GetNumContactWheels() { return 4; }  // vtable 56
    void ProcessDelayedExplosion();
    void SetGettingInFlags(uint8 nGettingIn);
    void SetGettingOutFlags(uint8 nGettingOut);
    void ClearGettingInFlags(uint8 nGettingIn);
    void ClearGettingOutFlags(uint8 nGettingOut);
    void SetIsHandbrakeOn(bool bNewIsHandbrakeOn) { m_nVehicleFlags.bIsHandbrakeOn = bNewIsHandbrakeOn; }
    bool GetIsHandbrakeOn() const { return m_nVehicleFlags.bIsHandbrakeOn; }
    uint8 GetCurrentGear() const { return m_nCurrentGear; }
    bool ClutchDisengaged() const;
    void SetSteerAngle(float fAngle) { m_fSteerAngle = fAngle; }
    float GetSteerAngle() const { return m_fSteerAngle; }
    void Set2ndSteerAngle(float fAngle) { m_f2ndSteerAngle = fAngle; }
    float Get2ndSteerAngle() const { return m_f2ndSteerAngle; }
    void SetGasPedal(float fPedal) { m_fGasPedal = fPedal; }
    float GetGasPedal() const { return m_fGasPedal; }
    void SetBrakePedal(float fPedal) { m_fBrakePedal = fPedal; }
    float GetBrakePedal() const { return m_fBrakePedal; }
    bool AddPassenger(CPed *pPed);
    bool AddPassenger(CPed *pPed, uint8 nSeat);
    void RemovePassenger(CPed *pPed);
    void SetDriver(CPed *pPed);
    void RemoveDriver(bool bDontTurnOffEngine);
    CPed *SetUpDriver(Int32 CarRating, bool bMustBeMale, bool bCriminal);
    CPed *SetupPassenger(int32 seat_num, Int32 CarRating, bool bMustBeMale, bool bCriminal);
    void FillVehicleWithPeds(bool bBigPeds);
    bool IsPassenger(const CPed *pPed) const;
    bool IsPassenger(int iModelIndex) const;
    bool IsDriver(const CPed *pPed) const;
    bool IsDriver(int iModelIndex) const;
    void UpdatePassengerList();
    CPed *PickRandomPassenger();
    float ProcessWheelRotation(tWheelState WheelState, const CVector &vecForward, const CVector &WheelSpeed,
                               float fRadius);
    void SetCollisionLighting(uint8 light);
    void UpdateLightingFromStoredPolys();
    void CalculateLightingFromCollision();
    UInt32 FindTyreNearestPoint(float PointX, float PointY);
    int32 GetVehicleType() const { return m_vehicleType; }
    int32 GetBaseVehicleType() const { return m_baseVehicleType; }
    void ReduceVehicleDamage(float &fDamage);
    bool CanUseCameraHeightSetting();
    Bool8 CanVehicleBeDamaged(CEntity *pInflictor, eWeaponType WeaponUsed, Bool8 *pBeingShotAt);
    void InflictDamage(CEntity *pInflictor, eWeaponType WeaponUsed, float damage, CVector Pos);
    virtual void VehicleDamage(float fWeaponHitImpulse, uint16 nWeaponHitPieceType, CEntity *pDamageEntity,
                               CVector *pVecDamagePos, CVector *pVecDamageNormal, eWeaponType weaponType)
    {
    }  // vtable 57
    Bool8 IsUpsideDown() const;
    Bool8 IsOnItsSide() const;
    Bool8 UsesSiren() const;
    bool8 CarHasRoof() const;
    bool UsesTandemSeating() const { return pHandling->mFlags & MF_TANDEM_SEATING; }
    void SetCarDoorLocks(eCarLockState NewLockState) { m_eDoorLockState = NewLockState; }
    Bool8 CanPedOpenLocks(const CPed *pEnteringPed) const;
    Bool8 CanDoorsBeDamaged() const;
    bool CanPedEnterCar() const;
    virtual bool CanPedStepOutCar(bool bIgnoreSpeedCheck) const;  // vtable 58
    virtual bool CanPedJumpOutCar(CPed *pPed) const;  // vtable 59
    bool IsSphereTouchingVehicle(float CenterX, float CenterY, float CenterZ, float Radius);
    // one line, as the original's (Vehicle.h:638 has the definition and the GetStatus call)
    bool IsAlarmActivated() const
    {
        return CarAlarmState && CarAlarmState != CAR_ALARM_PENDING && GetStatus() != STATUS_WRECKED;
    }
    void ProcessCarAlarm();
    void DoFixedMachineGuns();
    bool IsVehicleNormal() const;
    virtual void FlagToDestroyWhenNextProcessed() {}  // vtable 22
    void ChangeLawEnforcerState(Bool8 NewState);
    Bool8 IsLawEnforcementVehicle() const;
    bool ShufflePassengersToMakeSpace();
    void SetCanBeDamaged(bool DamageFlag) { m_nVehicleFlags.bCanBeDamaged = DamageFlag; }
    void ExtinguishCarFire();
    void FlyingControl(eFlightModel nType, float fYawControl, float fPitchControl, float fRollControl,
                       float fThrottleControl);
    float HeightAboveCeiling(float Height, eFlightModel nType);
    bool DoBladeCollision(CVector vecPos, CMatrix &mat, int16 nAxisDirn, float fRadius, float fImpactMult);
    bool BladeColSectorList(CPtrList &list, CColModel &TestColModel, CMatrix &mat, int16 nAxis, float fImpactMult);
    static void SetComponentAtomicAlpha(RpAtomic *pAtomic, int32 nAlpha);
    void SetComponentVisibility(RwFrame *pFrame, uint32 flag);
    void SetComponentRotation(RwFrame *pFrame, int32 nAxis, float fAngle, bool bSetRotate);
    void SetTransmissionRotation(RwFrame *pFrame, float fHeightLeft, float fHeightRight, CVector vecWheelPos,
                                 bool bFrontAxle);
    void ProcessBoatControl(tBoatHandlingData *pBoatHandling, float &fPrevVolume, bool bBoatHasHitWall,
                            bool bBoatGrounded);
    void ApplyBoatWaterResistance(tBoatHandlingData *pBoatHandling, float fVolumeUnderWater);
    void DoBoatSplashes(float fForceMag);
    void SetEngineOn(bool bValue)
    {
        if (m_nVehicleFlags.bEngineBroken)
            m_nVehicleFlags.bEngineOn = false;
        else
            m_nVehicleFlags.bEngineOn = bValue;
    }
    void FireFixedMachineGuns();
    static void HeliDustGenerate(CEntity *, float, float, int32);
    void DoSunGlare();
    eVehicleAppearance GetVehicleAppearance() const;
    void AddDamagedVehicleParticles();
    void MakeDirty(CColPoint &WheelColPoint);
    bool32 AddWheelDirtAndWater(CColPoint &WheelColPoint, bool32 bProduceWheelDrops, bool8 bWheelsSpinning,
                                bool8 bWheelInWater);
    void AddWaterSplashParticles();
    void AddExhaustParticles();
    uint32 AddSingleWheelParticles(tWheelState nWheelState, uint32 nWheelStatus, float fSusRatio, float fSpeed,
                                   CColPoint *pColPoint, CVector *pVecPos, float fOutsideVec, int32 nWheelIndex,
                                   uint32 nSkidmarkType, bool *pBloody, uint32 nOptionFlags);
    bool8 GetVehicleLightsStatus();
    bool8 DoHeadLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff);
    void DoHeadLightBeam(int32 lightId, CMatrix &matVehicle, bool8 isRight);
    void DoHeadLightReflectionSingle(CMatrix &matVehicle, bool8 isRight);
    void DoHeadLightReflectionTwin(CMatrix &matVehicle);
    void DoHeadLightReflection(CMatrix &matVehicle, uint32 nLightFlags, bool8 doLeft, bool8 doRight);
    bool8 DoTailLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff, uint32 nLightFlags,
                            bool8 lightsOn);
    void DoReverseLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff, uint32 nLightFlags,
                              bool8 lightsOn);
    void DoVehicleLights(CMatrix &matVehicle, uint32 nLightFlags);
    bool GetSpecialColModel();
    int32 AddVehicleUpgrade(int32 modelId);
    void RemoveVehicleUpgrade(int32 modelId);
    void RemoveAllUpgrades();
    void SetupUpgradesAfterLoad();
    int32 GetUpgrade(int32 upgrade);
    int32 GetReplacementUpgrade(int32 component);
    int16 *GetVehicleUpgradeArray();
    void SetWindowOpenFlag(uint8 nDoor);
    void ClearWindowOpenFlag(uint8 nDoor);
    int32 GetSpareHasslePosId();
    void SetHasslePosId(int32 posId, bool used);
    void InitWinch(Int32 ArgWinchType);
    void UpdateWinch();
    void RemoveWinch();
    void ReleasePickedUpEntityWithWinch();
    void PickUpEntityWithWinch(CEntity *pToBePickedUp);
    CPhysical *QueryPickedUpEntityWithWinch();
    float GetRopeHeightForHeli();
    void SetRopeHeightForHeli(float RopeHeight);
    void RenderDriverAndPassengers();
    void PreRenderDriverAndPassengers();
    CVehicle *GetVehicleTowedByThisOne() { return m_pVehicleBeingTowed; }
    virtual bool GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 60
    virtual bool GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 61
    virtual bool SetTowLink(CVehicle *pTractor, bool bWarpPosition) { return false; }  // vtable 62
    virtual bool BreakTowLink() { return false; }  // vtable 63
    virtual float FindWheelWidth(bool bRear);  // vtable 64
    void ProcessWeapons();
    CEntity *GetPlaneWeaponFiringStatus(bool &bFireGun, eOrdnanceType &iFireOrdnance);
    void SelectPlaneWeapon(bool bFireGun, eOrdnanceType iFireOrdnance);
    void DoPlaneGunFireFX(CWeapon *weapon, CVector &gunOffset, CVector &wsFirePos, int fxIndex);
    void FirePlaneGuns();
    void FireUnguidedMissile(eOrdnanceType iType, bool bUseFiringRate);
    CEntity *ScanAndMarkTargetForHeatSeekingMissile(CEntity *pPreferredExistingTarget);
    void FireHeatSeakingMissile(CEntity *pTarget, eOrdnanceType iType, bool bUseFiringRate);
    void PossiblyDropFreeFallBombForPlayer(eOrdnanceType iType, bool bUseFiringRate);
    int GetPlaneNumGuns();
    float GetPlaneGunsAutoAimAngle();
    uint32 GetPlaneGunsRateOfFire();
    CVector GetPlaneGunsPosition(int num);
    uint32 GetPlaneOrdnanceRateOfFire(eOrdnanceType iType);
    CVector GetPlaneOrdnancePosition(eOrdnanceType iType);
    void SetFiringRateMultiplier(float val);
    float GetFiringRateMultiplier();
    bool CanBeDriven() const;
    void UpdateTrailerLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed);
    void UpdateTractorLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed);
    void ReactToVehicleDamage(CPed *pInflictor);
    void ProcessSirenAndHorn(bool bHornAvailable);
    Int32 GetVehicleCreatedBy() const { return VehicleCreatedBy; }
    void SetVehicleCreatedBy(Int32 NewVehicleCreatedBy, bool DontAdd);
    bool GetIsLawEnforcer() const { return m_nVehicleFlags.bIsLawEnforcer; }
    bool CanPedLeanOut(CPed *pPed) const;
    virtual bool Save();  // vtable 65
    virtual bool Load();  // vtable 66
    CVector GetGasTankPosition();
    static CEntity *GetTappedGasTankVehicle() { return m_pTappedGasTankVehicle; }
    static void SetTappedGasTankVehicle(CEntity *pTappedGasTankVehicle);
    uint8 GetBodyDirtLevelUInt8();
    float GetBodyDirtLevel() { return nBodyDirtLevel; }
    void SetBodyDirtLevel(float dirtLevel) { nBodyDirtLevel = dirtLevel; }
    void SetMatrixForOrientation(float Orientation)
    {
        CMatrix &mat = GetMatrix();
        mat.xx = CMaths::Sin(Orientation);
        mat.yx = -CMaths::Cos(Orientation);
        mat.zx = 0.0f;
        mat.xy = CMaths::Cos(Orientation);
        mat.yy = CMaths::Sin(Orientation);
        mat.zy = 0.0f;
        mat.xz = 0.0f;
        mat.yz = 0.0f;
        mat.zz = 1.0f;
    }
protected:
    bool8 CustomCarPlate_TextureCreate(CVehicleModelInfo *pModelInfo);
    void CustomCarPlate_TextureDestroy();
    void ProcessWheel(CVector &vecForward, CVector &vecRight, CVector &vecSpeed, CVector &vecOffset,
                      int32 nNoOfContactWheels, float fDriveAcceleration, float fDriveDeceleration,
                      float fAdhesiveLimit, char WheelNum, float *pWheelPitchIncrement, tWheelState *pWheelState,
                      uint16 nWheelDamage);
    void ProcessBikeWheel(CVector &vecForward, CVector &vecRight, CVector &vecSpeed, CVector &vecOffset,
                          int32 nNoOfContactWheels, float fDriveAcceleration, float fDriveDeceleration,
                          float fAdhesiveLimit, float fSideAdhesiveMult, char WheelNum, float *pWheelPitchIncrement,
                          tWheelState *pWheelState, eBikeWheelSpecial WheelSp, uint16 nWheelDamage);
    RpAtomic *CreateUpgradeAtomic(CBaseModelInfo *pUpgradeModel, const UpgradePosnDesc *pUpgradeDesc,
                                  RwFrame *pParentFrame, bool bDamaged);
    RpAtomic *CreateReplacementAtomic(CBaseModelInfo *pUpgradeModel, RwFrame *pParentFrame, int32 flags, bool bDamaged,
                                      bool bCreateFrame);
    void AddUpgrade(int32 modelId, int32 upgrade);
    void RemoveUpgrade(int32 upgrade);
    void AddReplacementUpgrade(int32 modelId, int32 component);
    void RemoveReplacementUpgrade(int32 component);
    bool SetVehicleUpgradeFlags(int32 modelId, int32 upgrade, int32 &replacing);
    bool ClearVehicleUpgradeFlags(int32 modelId, int32 upgrade);
};

class CVehicleSaveStructure
{
public:
    // per architecture: the arm64 DWARF declares m_Matrix as CMatrixSerialize on line 846, armv7's as CMatrix on line
    // 848 (m_VehicleCreatedBy is on 850 in both), so the original chose with a conditional, 64-bit first; which macro
    // it tested is unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
    CMatrixSerialize m_Matrix;
#else
    CMatrix m_Matrix;
#endif
    UInt8 m_VehicleCreatedBy;
    uint8 m_Colour1;
    uint8 m_Colour2;
    uint8 m_Colour3;
    uint8 m_Colour4;
    UInt16 m_CarAlarmState;
    uint8 m_nMaxPassengers;
    float m_fSteerAngle;
    float m_fGasPedal;
    float m_fBrakePedal;
    CVehicle::CVehicleFlags m_nVehicleFlags;
    float m_nHealth;
    eCarLockState m_eDoorLockState;
    CPhysical::CPhysicalFlags m_nPhysicalFlags;
    float m_fMass;
    float m_fTurnMass;
    float m_fBuoyancyConstant;
    void Construct(CVehicle *pVehicle);
    void Extract(CVehicle *pVehicle);
};

// GetBodyDirtLevelUInt8: declared in the class and defined after it, with the mask (the original's DWARF: the definition
// at Vehicle.h:1011; its rows in CVehicle::Render at 1013:23, 1013:17 and 1013:38 are the `nBodyDirtLevel` after
// `this->`, the cast's `(` and the `&`)
inline uint8 CVehicle::GetBodyDirtLevelUInt8()
{
    return (uint32)this->nBodyDirtLevel & 0xF;
}
