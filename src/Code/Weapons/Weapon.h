#pragma once

#include "../Core/dma.h"
#include "../ModelInfo/PedModelInfo.h"
#include "WeaponInfo.h"

class CColModel;
class CColPoint;
class CEntity;
class CMatrix;
class CMsgFlameThrowerShot;
class CMsgGunShotFired;
class CPed;
class CVector;
class CVector2D;
class CVehicle;
class FxSystem_c;

// Types used here whose definition isn't in the DWARF: CMsgFlameThrowerShot, CMsgGunShotFired

enum eWeaponState
{
    WEAPONSTATE_READY,
    WEAPONSTATE_FIRING,
    WEAPONSTATE_RELOADING,
    WEAPONSTATE_OUT_OF_AMMO,
    WEAPONSTATE_MELEE_MADECONTACT,
};

class CWeaponSaveStructure
{
public:
    eWeaponType m_eWeaponType;
    eWeaponState m_eState;
    int32 m_nAmmoInClip;
    int32 m_nAmmoTotal;
    uint32 m_nTimer;
    bool m_bFirstPersonWeaponModeSelected;
    bool m_bDontPlaceInHand;
    uint32 m_pWeaponFxSys;
};

class CWeapon
{
public:
    eWeaponType m_eWeaponType;
    eWeaponState m_eState;
    int32 m_nAmmoInClip;
    int32 m_nAmmoTotal;
    uint32 m_nTimer;
    bool m_bFirstPersonWeaponModeSelected;
    bool m_bDontPlaceInHand;
    FxSystem_c *m_pWeaponFxSys;
    static bool ms_bPhotographHasBeenTaken;
    static bool ms_bTakePhoto;
    static int m_nTakePhotoFrames;
    static CColModel ms_PelletTestCol;
    static float ms_fExtinguisherAimAngle;
    static void StaticUpdate();
    // clang-format off
    // on one line, as the original's line table has it (SetFirstPersonWeaponMode inlined from the constructor's line)
    CWeapon() { SetFirstPersonWeaponMode(false); m_bDontPlaceInHand = false; m_pWeaponFxSys = NULL; }
    // clang-format on
    CWeapon(eWeaponType, int32);
    ~CWeapon() {}
    static void InitialiseWeapons();
    static void ShutdownWeapons();
    static void UpdateWeapons();
    void Initialise(eWeaponType WeaponType, int32 nAmmoTotal, CPed *pOwnerPed);
    void Shutdown();
    void SetWeaponType(eWeaponType);
    eWeaponType GetWeaponType() { return m_eWeaponType; }
    bool IsTypeMelee() const;
    bool IsType2Handed();
    bool IsTypeProjectile();
    bool CanBeUsedFor2Player();
    static bool CanBeUsedFor2Player(eWeaponType WeaponType);
    void SetWeaponState(eWeaponState);
    eWeaponState GetWeaponState() { return m_eState; }
    void SetWeaponAmmoInClip(int32 nAmmoInClip) { m_nAmmoInClip = nAmmoInClip; }
    int32 GetWeaponAmmoInClip() { return m_nAmmoInClip; }
    void SetWeaponAmmoTotal(int32 nAmmoTotal) { m_nAmmoTotal = nAmmoTotal; }
    int32 GetWeaponAmmoTotal() { return m_nAmmoTotal; }
    void SetTimer(uint32);
    uint32 GetTimer();
    // clang-format off
    // the body on its own line, as the original's line table has it (two lines below the declaration)
    void SetFirstPersonWeaponMode(bool OnOrOff)
    {
        m_bFirstPersonWeaponModeSelected = OnOrOff;
    }
    // clang-format on
    bool GetFirstPersonWeaponMode() { return m_bFirstPersonWeaponModeSelected; }
    bool Fire(CEntity *pEntity, CVector *pStartPosn, CVector *pBarrelPosn, CEntity *pTargetEnt, CVector *pTargetPosn,
              CVector *pAltPosn);
    bool FireFromCar(CVehicle *pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes);
    void Reload(CPed *pOwnerPed);
    void Update(CPed *pOwnerPed);
    bool FireInstantHit(CEntity *pEntity, CVector *pStartPosn, CVector *pBarrelPosn, CEntity *pTargetEnt,
                        CVector *pTargetPosn, CVector *pAltPosn, bool bCrossHairGun, bool bCreateGunFx);
    void DoBulletImpact(CEntity *pEntity, CEntity *pHitEntity, CVector *pShotOrigin, CVector *pShotTarget,
                        CColPoint *pColPoint, int nIncrementalHit);
    bool FireProjectile(CEntity *pEntity, CVector *pPosn, CEntity *pTargetEnt, CVector *pTargetPosn, float fThrowForce);
    bool FireAreaEffect(CEntity *pEntity, CVector *pPosn, CEntity *pTargetEnt, CVector *pTargetPosn);
    static void ProcessFlameThrowerMessage_ForClient(CMsgFlameThrowerShot *);
    static void ProcessFlameThrowerMessage_ForServer(CMsgFlameThrowerShot *);
    bool FireSniper(CPed *pEntity, CEntity *pTargetEnt, CVector *pTargetPosn);
    bool TakePhotograph(CEntity *pEntity, CVector *cameraPos);
    bool FireM16_1stPerson(CPed *pEntity);
    void SetUpPelletCol(int nNumPellets, CEntity *pEntity, CEntity *pHitEntity, CVector &vecStart, CColPoint &colPoint,
                        CMatrix &testMat);
    bool FireInstantHitFromCar(CVehicle *pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes);
    void FireInstantHitFromCar2(CVector vecShotOrigin, CVector vecShotTarget, CVehicle *pVehicle, CEntity *pShotOwner);
    static void DoDoomAiming(CEntity *pEntity, CVector *pShotOrigin, CVector *pShotTarget);
    static void DoTankDoomAiming(CEntity *pTankEntity, CEntity *pDriverEntity, CVector *pShotOrigin,
                                 CVector *pShotTarget);
    static void DoDriveByAutoAiming(CEntity *pEntity, CVehicle *pVehicle, CVector *pShotOrigin, CVector *pShotTarget,
                                    bool bDoVehicles);
    void AddGunshell(CEntity *pEntity, const CVector &posGunshell, const CVector2D &dirGunshell, float fGunshellSize);
    bool HasWeaponAmmoToBeUsed();
    static void CheckForShootingVehicleOccupant(CEntity **ppHitEntity, CColPoint *pColPoint, eWeaponType nWeaponType,
                                                const CVector &vecShotStart, const CVector &vecShotEnd);
    static bool ProcessLineOfSight(const CVector &vecShotOrigin, const CVector &vecShotVector, CColPoint &colPoint,
                                   CEntity *&pHitEntity, eWeaponType WeaponType, CEntity *pOwner, bool bCheckBuildings,
                                   bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                   bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera);
    static void ProcessGunShotMessage(CMsgGunShotFired *);
    bool LaserScopeDot(CVector *ScreenCoords, float *fScale);
    static bool WeaponGroupSharesAmmo(Int32 nSlot)
    {
        return nSlot >= 3 && nSlot <= 5;
    }  // the shotgun, SMG and rifle slots
    static bool WeaponGroupDontCreatePickUpsWithoutAmmo(Int32);
    static bool8 GenerateDamageEvent(CPed *pHitPed, CEntity *pEntity, eWeaponType WeaponType, Int32 WeaponDamage,
                                     ePedPieceTypes PieceType, Int32 dir);
    static CEntity *FindNearestTargetEntityWithScreenCoors(float ScreenX, float ScreenY, float fRange,
                                                           CVector vecSource, float *pTargetScreenX,
                                                           float *pTargetScreenY);
    static CEntity *PickTargetForHeatSeekingMissile(CVector Origin, CVector AimingVector, float Tolerance,
                                                    CEntity *pException, bool bPlanesPriority,
                                                    CEntity *pPreferredExistingTarget);
    static float EvaluateTargetForHeatSeekingMissile(CEntity *pPotentialTarget, CVector &vOrigin,
                                                     CVector &vAimingVector, float fTolerance, bool bPlanesPriority,
                                                     CEntity *pPreferredExistingTarget);
    static float TargetWeaponRangeMultiplier(CEntity *pTarget, CEntity *pOwner);
    void DoWeaponEffect(CVector shotOrigin, CVector shotVector);
    void StopWeaponEffect();
};

void FireOneInstantHitRound(CVector *pStartCoors, CVector *pEndCoors, Int32 Damage);
