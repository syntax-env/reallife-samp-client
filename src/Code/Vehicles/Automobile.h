#pragma once

#include "../Collision/ColPoint.h"
#include "../Core/Endianness.h"
#include "../Core/Entity.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Renderer/skidmarks.h"
#include "DamageMgr.h"
#include "Vehicle.h"
#include "door.h"
#include "handlingMgr.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../Renderer/HierarchyIds.h"

class CColModel;
class CColPoint;
class CEntity;
class CFire;
class CPed;
class CPhysical;
class CPtrList;
class CVector;
class CVehicle;
class CVehicleModelInfo;
class FxSystem_c;

static const float BILLS_EXTENSION_LIMIT = 1.0f;  // Automobile.h:30

class CAutomobile : public CVehicle
{
public:
    CDamageManager Damage;
    CDoor Door[6];
    RwFrame *m_aCarNodes[25];
    CBouncingPanel BouncingPanels[3];
    CDoor ChassisDoor;
    CColPoint m_aWheelColPoints[4];
    float m_aWheelRatios[4];
    float m_aRatioHistory[4];
    float m_aWheelCounts[4];
    float fBrakeCount;
    float m_fEngineRevs;
    float m_fEngineForce;
    eSkidmarkType aWheelSkidmarkType[4];
    bool bWheelBloody[4];
    bool bMoreSkidMarks[4];
    float m_aWheelPitchAngles[4];
    float m_aWheelSuspensionHeights[4];
    float m_aWheelAngularVelocity[4];
    float m_aWheelLongitudinalSlip[4];
    struct CAutomobileFlags
    {
        UInt8 bTaxiLight : 1;
        UInt8 bShouldNotChangeColour : 1;
        UInt8 bWaterTight : 1;
        UInt8 bDoesNotGetDamagedUpsideDown : 1;
        UInt8 bCanBeVisiblyDamaged : 1;
        UInt8 bTankExplodesCars : 1;
        UInt8 bIsBoggedDownInSand : 1;
        UInt8 bIsMonsterTruck : 1;
    };
    CAutomobile::CAutomobileFlags m_nAutomobileFlags;
    UInt16 nBrakesOn;
    UInt16 m_nSuspensionHydraulics;
    UInt16 m_nOldSuspensionHydraulics;
    UInt32 m_nBusDoorTimer;
    UInt32 m_nBusDoorStart;
    float m_fSuspensionLength[4];
    float m_fLineLength[4];
    float m_fHeightAboveRoad;
    float m_fRearHeightAboveRoad;
    float m_fExtraTractionMult;
    float m_fTyreTemp;
    float ZRot;
    float ZRotSpeed;
    float fPrevSpeed;
    CVector m_vecOldMoveSpeed;
    CVector m_vecOldTurnSpeed;
    float DoorRotation[6];
    float m_BlowUpTimer;
    CPhysical *m_aGroundPhysicalPtrs[4];
    CVector m_aGroundOffsets[4];
    CEntity *pEntityThatSetUsOnFire;
    float m_fTransformPosition;
    int16 m_nTransformState;
    float m_fBasePositions[4];
    float LeftDoorOpenForDriveBys;
    float RightDoorOpenForDriveBys;
    float GunOrientation;
    float GunElevation;
    float HeliRequestedOrientation;
    float PropRotate;
    float CumulativeDamage;
    UInt8 nNoOfContactWheels;
    UInt8 m_nDriveWheelsOnGround;
    UInt8 m_nDriveWheelsOnGroundLastFrame;
    float m_fGasPedalAudioRevs;
    tWheelState m_aWheelState[4];
    FxSystem_c *m_pFxSysNitro1;
    FxSystem_c *m_pFxSysNitro2;
    UInt8 m_HarvesterTimer;
    uint8 m_statusWhenEngineBlown;
    static Bool8 m_sAllTaxiLights;
    static CVector vecHunterGunPos;
protected:
    float m_heliDustRatio;
public:
    Bool8 GetAllWheelsOffGround() const;
    void ReduceHornCounter();
    void PlayHornIfNecessary();
    virtual void PlayCarHorn();  // vtable 55
    virtual int GetNumContactWheels() { return nNoOfContactWheels; }  // vtable 56
    bool16 RcbanditCheckHitWheels() const;
    bool16 RcbanditCheck1CarWheels(CPtrList &list) const;
    CAutomobile(int, UInt8, UInt8);
    virtual ~CAutomobile();  // vtable 0
    static const TweakInt32 GetJackedCounter();
    void HydraulicControl();
    virtual void SetupSuspensionLines();  // vtable 49
    virtual float GetHeightAboveRoad() const { return m_fHeightAboveRoad; }  // vtable 54
    float GetRearHeightAboveRoad() const { return m_fRearHeightAboveRoad; }
    bool UpdateMovingCollision(float fScriptControl);
    virtual CVector AddMovingCollisionSpeed(CVector &vecOffset);  // vtable 50
    float GetMovingCollisionOffset();
    void ProcessBuoyancy();
    virtual void ProcessControl();  // vtable 11
    virtual bool ProcessAI(uint32 &nProcContFlags);  // vtable 67
    virtual void ProcessControlCollisionCheck(bool bDoMovement);  // vtable 24
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 25
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 15
    void UpdateWheelMatrix(int32 nWheelIndex, int32 nOptionFlags);
    virtual void PreRender();  // vtable 18
    virtual void Render();  // vtable 19
    void ShowAllComps();
    void HideAllComps();
    void SetBumperDamage(ePanels PanelID, bool bDontSpawnStuff);
    void SetPanelDamage(ePanels PanelID, bool bDontSpawnStuff);
    void SetDoorDamage(eDoors DoorID, bool bDontSpawnStuff);
    void SetRandomDamage(bool bLotsOfDamage);
    void SetTotalDamage(bool bRemoveStuff);
    void FixTyre(eWheels tyre);
    void FixDoor(int32 index, eDoors iDoor);
    void PopDoor(int32 index, eDoors iDoor, bool bSpawnStuff);
    void FixPanel(int32 index, ePanels iPanel);
    void PopPanel(int32 index, ePanels iPanel, bool bSpawnStuff);
    void ProcessSwingingDoor(int32 index, eDoors DoorID);
    CPhysical *SpawnFlyingComponent(int32 index, uint32 type);
    CPhysical *RemoveBonnetInPedCollision();
    virtual void ResetSuspension();  // vtable 68
    virtual void GetComponentWorldPosition(int32 component, CVector &posn);  // vtable 26
    virtual bool IsComponentPresent(int32 component) const;  // vtable 27
    virtual void OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample);  // vtable 28
    virtual float GetDooorAngleOpenRatio(const eDoors DoorId) const;  // vtable 30
    virtual bool IsDoorReady(eDoors DoorID) const;  // vtable 31
    virtual bool IsDoorFullyOpen(eDoors DoorID) const;  // vtable 32
    virtual bool IsDoorClosed(eDoors DoorID) const;  // vtable 33
    virtual bool IsDoorMissing(eDoors DoorID) const;  // vtable 34
    // vtable 35
    virtual float GetDooorAngleOpenRatio(uint32 iDoorIndex) const
    {
        float f = 0.0f;
        switch (iDoorIndex)
        {
        case CAR_DOOR_RF:
            return GetDooorAngleOpenRatio(FRONT_RIGHT_DOOR);
        case CAR_DOOR_RR:
            return GetDooorAngleOpenRatio(REAR_RIGHT_DOOR);
        case CAR_DOOR_LF:
            return GetDooorAngleOpenRatio(FRONT_LEFT_DOOR);
        case CAR_DOOR_LR:
            return GetDooorAngleOpenRatio(REAR_LEFT_DOOR);
        }
        return f;
    }
    // vtable 36
    virtual bool IsDoorReady(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
        case CAR_DOOR_RF:
            return IsDoorReady(FRONT_RIGHT_DOOR);
        case CAR_DOOR_RR:
            return IsDoorReady(REAR_RIGHT_DOOR);
        case CAR_DOOR_LF:
            return IsDoorReady(FRONT_LEFT_DOOR);
        case CAR_DOOR_LR:
            return IsDoorReady(REAR_LEFT_DOOR);
        case CAR_WINDSCREEN:
            b = true;
            break;
        }
        return b;
    }
    // vtable 37
    virtual bool IsDoorFullyOpen(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
        case CAR_DOOR_RF:
            return IsDoorFullyOpen(FRONT_RIGHT_DOOR);
        case CAR_DOOR_RR:
            return IsDoorFullyOpen(REAR_RIGHT_DOOR);
        case CAR_DOOR_LF:
            return IsDoorFullyOpen(FRONT_LEFT_DOOR);
        case CAR_DOOR_LR:
            return IsDoorFullyOpen(REAR_LEFT_DOOR);
        }
        return b;
    }
    // vtable 38
    virtual bool IsDoorClosed(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
        case CAR_DOOR_RF:
            return IsDoorClosed(FRONT_RIGHT_DOOR);
        case CAR_DOOR_RR:
            return IsDoorClosed(REAR_RIGHT_DOOR);
        case CAR_DOOR_LF:
            return IsDoorClosed(FRONT_LEFT_DOOR);
        case CAR_DOOR_LR:
            return IsDoorClosed(REAR_LEFT_DOOR);
        }
        return b;
    }
    // vtable 39
    virtual bool IsDoorMissing(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
        case CAR_DOOR_RF:
            return IsDoorMissing(FRONT_RIGHT_DOOR);
        case CAR_DOOR_RR:
            return IsDoorMissing(REAR_RIGHT_DOOR);
        case CAR_DOOR_LF:
            return IsDoorMissing(FRONT_LEFT_DOOR);
        case CAR_DOOR_LR:
            return IsDoorMissing(REAR_LEFT_DOOR);
        case CAR_WINDSCREEN:
            b = true;
            break;
        }
        return b;
    }
    virtual bool IsOpenTopCar() const;  // vtable 40
    virtual void RemoveRefsToVehicle(CEntity *pEntity);  // vtable 41
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 42
    virtual void BlowUpCarCutSceneNoExtras(bool bDontShakeCam, bool bDontSpawnStuff, bool bNoExplosion,
                                           bool bMakeSound);  // vtable 43
    virtual bool SetUpWheelColModel(CColModel *pColModel);  // vtable 44
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce);  // vtable 45
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset);  // vtable 46
    virtual void Fix();  // vtable 51
    virtual void SetupDamageAfterLoad();  // vtable 52
    void SetTaxiLight(bool State);
    static void SetAllTaxiLights(bool State);
    bool HasCarStoppedBecauseOfLight() const;
    void ScanForCrimes();
    void FireTruckControl(CFire *pFire);
    void TankControl();
    void BlowUpCarsInPath();
    void BoostJumpControl();
    void NitrousControl(int8 nGiveBoosts);
    void StopNitroEffect();
    void DoNitroEffect(float keyframeTime);
    void TowTruckControl();
    virtual bool GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 60
    virtual bool GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh);  // vtable 61
    virtual bool SetTowLink(CVehicle *pTractor, bool bWarpPosition);  // vtable 62
    virtual bool BreakTowLink();  // vtable 63
    void SetBusDoorTimer(uint32 nTime, uint8 nStatus);
    void ProcessAutoBusDoors();
    void PlaceOnRoadProperly();
    void ProcessCarOnFireAndExplode(bool8 forceExplode);
    virtual void VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                               CVector *pVecDamageNormal, eWeaponType weaponType);  // vtable 57
    void TellHeliToGoToCoors(float TargetX, float TargetY, float TargetZ, float MinHeightAboveTerrain,
                             float LowestFlightHeight);
    void SetHeliOrientation(float Orientation);
    void ClearHeliOrientation();
    void TellPlaneToGoToCoors(float TargetX, float TargetY, float TargetZ, float MinHeightAboveTerrain,
                              float LowestFlightHeight);
    virtual void ProcessFlyingCarStuff();  // vtable 69
    CPed *KnockPedOutCar(eWeaponType nHitType, uint16 nDoor, CPed *pPed);
    void PopBoot();
    void PopBootUsingPhysics();
    void CloseBoot();
    void CloseAllDoors();
    virtual void DoHoverSuspensionRatios();  // vtable 70
    virtual void DoBurstAndSoftGroundRatios();  // vtable 53
    virtual void ProcessSuspension();  // vtable 71
    void DoSoftGroundResistance(uint32 &nProcContFlags);
    void ProcessCarWheelPair(int32 nWheel1, int32 nWheel2, float fSteerAngle, CVector *aWheelSpeeds,
                             CVector *aWheelOffsets, float fAdhesiveScalar, float fDriveForce, float fFrictionForce,
                             bool bFrontWheels);
    float GetCarRoll();
    float GetCarPitch();
    void ProcessHarvester();
    virtual float FindWheelWidth(bool bRear);  // vtable 64
    virtual bool Save();  // vtable 65
    virtual bool Load();  // vtable 66
protected:
    virtual int32 ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints);  // vtable 23
    void SetupModelNodes();
    virtual void SetModelIndex(uint32 index);  // vtable 6
    void DebugCode();
    void dmgDrawCarCollidingParticles(const CVector &DamagePosition, float fImpulse, eWeaponType weaponType);
    void DoHeliDustEffect(float power, float radiusMult);
public:
    void CustomCarPlate_BeforeRenderingStart(CVehicleModelInfo *pModelInfo);
    void CustomCarPlate_AfterRenderingStop(CVehicleModelInfo *pModelInfo);
private:
    bool8 IsInAir();
};

// defined in Automobile.cpp
RwObject *GetCurrentAtomicObjectCB(RwObject *pObject, void *data);
