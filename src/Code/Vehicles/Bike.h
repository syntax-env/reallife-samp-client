#pragma once

#include "../Collision/ColPoint.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"
#include "../Renderer/skidmarks.h"
#include "DamageMgr.h"
#include "Vehicle.h"
#include "handlingMgr.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RWMBR/SDK/src/baframe.h"

class CColModel;
class CColPoint;
class CEntity;
class CPed;
class CPhysical;
class CRideAnimData;
class CVector;
class CVehicle;

class CBike : public CVehicle
{
public:
    RwFrame *m_aBikeNodes[10];
    bool m_bLeanMatrix;
    CMatrix m_LeanMatrix;
    struct CBikeFlags
    {
        UInt8 bShouldNotChangeColour : 1;
        UInt8 bPanelsAreThougher : 1;
        UInt8 bWaterTight : 1;
        UInt8 bGettingPickedUp : 1;
        UInt8 bOnSideStand : 1;
        UInt8 bPlayerBoost : 1;
        UInt8 bEngineOnFire : 1;
        UInt8 bWheelieForCamera : 1;
    };
    CBike::CBikeFlags m_nBikeFlags;
    CVector m_vecAveGroundNormal;
    CVector m_vecGroundRight;
    CVector m_vecOldSpeedForPlayback;
    tBikeHandlingData *pBikeHandling;
    CRideAnimData RideAnimData;
    uint8 m_nWheelStatus[2];
    CColPoint m_aWheelColPoints[4];
    float m_aWheelRatios[4];
    float m_aRatioHistory[4];
    float m_aWheelCounts[4];
    float fBrakeCount;
    eSkidmarkType aWheelSkidmarkType[2];
    bool bWheelBloody[2];
    bool bMoreSkidMarks[2];
    float m_aWheelPitchAngles[2];
    float m_aWheelAngularVelocity[2];
    float m_aWheelSuspensionHeights[2];
    float m_aWheelOrigHeights[2];
    float m_fSuspensionLength[4];
    float m_fLineLength[4];
    float m_fHeightAboveRoad;
    float m_fExtraTractionMult;
    float m_fSwingArmLength;
    float m_fForkYOffset;
    float m_fForkZOffset;
    float m_fSteerAngleTan;
    UInt16 nBrakesOn;
    float m_fTyreTemp;
    float m_fBrakingSlide;
    uint8 m_nFixLeftHand;
    uint8 m_nFixRightHand;
    uint8 m_nTestPedCollision;
    float fPrevSpeed;
    float m_BlowUpTimer;
    CPhysical *m_aGroundPhysicalPtrs[4];
    CVector m_aGroundOffsets[4];
    CEntity *pEntityThatSetUsOnFire;
    UInt8 nNoOfContactWheels;
    UInt8 m_nDriveWheelsOnGround;
    UInt8 m_nDriveWheelsOnGroundLastFrame;
    float m_fGasPedalAudioRevs;
    tWheelState m_aWheelState[2];
    Bool8 GetAllWheelsOffGround();
    void ReduceHornCounter();
    void PlayHornIfNecessary();
    virtual void PlayCarHorn();  // vtable 55
    virtual int GetNumContactWheels() { return nNoOfContactWheels; }  // vtable 56
    CBike(int, UInt8);
    virtual ~CBike();  // vtable 0
    virtual void SetupSuspensionLines();  // vtable 49
    virtual float GetHeightAboveRoad() const { return m_fHeightAboveRoad; }  // vtable 54
    void ProcessBuoyancy();
    virtual void ProcessControl();  // vtable 11
    virtual bool ProcessAI(uint32 &nProcContFlags);  // vtable 67
    virtual void ProcessControlCollisionCheck(bool bDoMovement);  // vtable 24
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 25
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 15
    virtual void PreRender();  // vtable 18
    virtual void Render();  // vtable 19
    void ResetSuspension();
    virtual void GetComponentWorldPosition(int32 component, CVector &posn);  // vtable 26
    virtual bool IsComponentPresent(int32 component) const;  // vtable 27
    virtual void RemoveRefsToVehicle(CEntity *pEntity);  // vtable 41
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 42
    virtual bool SetUpWheelColModel(CColModel *pColModel);  // vtable 44
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce);  // vtable 45
    virtual void DoBurstAndSoftGroundRatios();  // vtable 53
    void DoSoftGroundResistance(uint32 &nProcContFlags);
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset);  // vtable 46
    virtual void ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim);  // vtable 47
    virtual CRideAnimData *GetRideAnimData() { return &RideAnimData; }  // vtable 48
    static void ProcessRiderAnims(CPed *pPed, CVehicle *pVehicle, CRideAnimData *pRideData,
                                  tBikeHandlingData *pBikeHandData, int16 nFlags);
    void FixHandsToBars(CPed *pPed);
    virtual void ProcessOpenDoor(CPed *pPed, uint32 nDoor, uint32 nimGroupId, uint32 nAnimId, float fCurrTime) {
    }  // vtable 29
    virtual bool IsDoorReady(eDoors DoorID) const { return true; }  // vtable 31
    virtual bool IsDoorFullyOpen(eDoors DoorID) const { return false; }  // vtable 32
    virtual bool IsDoorClosed(eDoors DoorID) const { return false; }  // vtable 33
    virtual bool IsDoorMissing(eDoors DoorID) const { return true; }  // vtable 34
    virtual bool IsDoorReady(uint32 iDoorID) const { return true; }  // vtable 36
    virtual bool IsDoorFullyOpen(uint32 iDoorID) const { return false; }  // vtable 37
    virtual bool IsDoorClosed(uint32 DoorID) const { return false; }  // vtable 38
    virtual bool IsDoorMissing(uint32 iDoorID) const { return true; }  // vtable 39
    virtual void Fix();  // vtable 51
    virtual void SetupDamageAfterLoad();  // vtable 52
    void CalculateLeanMatrix();
    CPed *KnockOffRider(eWeaponType nHitType, uint8 nLocalDirn, CPed *pPed, bool bBeingJacked);
    void SetRemoveAnimFlags(CPed *pPed);
    void RemoveOnBikeAnims(CPed *);
    void PlaceOnRoadProperly();
    void GetCorrectedWorldDoorPosition(CVector &vecPosToRunTo, CVector vecAnimOffset, CVector vecSeatPos);
    virtual float FindWheelWidth(bool bRear);  // vtable 64
    virtual void VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                               CVector *pVecDamageNormal, eWeaponType weaponType);  // vtable 57
    static bool DamageKnockOffRider(CVehicle *pVehicle, float fImpulse, uint16 nPieceType, CEntity *pDamageEntity,
                                    CVector &vecDamagePos, CVector &vecDamageNormal);
protected:
    virtual int32 ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints);  // vtable 23
    void SetupModelNodes();
    virtual void SetModelIndex(uint32 index);  // vtable 6
    void DebugCode();
private:
    void dmgDrawCarCollidingParticles(const CVector &DamagePosition, float fImpulse, eWeaponType weaponType);
};
