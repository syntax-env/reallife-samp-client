// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "Automobile.h"
#include "DamageMgr.h"
#include "../Weapons/WeaponInfo.h"
class CColModel;
class CEntity;
class CPed;
class CVector;
class FxSystem_c;

class CPlane : public CAutomobile
{
public:
    // GenPlane_Status
    enum
    {
        PGEN_NOPLANE,
        PGEN_PLANEPENDING,
    };

    float m_fYawControl;
    float m_fPitchControl;
    float m_fRollControl;
    float m_fThrottleControl;
    float m_fScriptThrottleControl;
    float m_fPreviousRoll;
    uint32 m_nStallCounter;
    float m_TakeOffDirection;
    float m_LowestFlightHeight;
    float m_DesiredHeight;
    float m_MinHeightAboveTerrain;
    float m_FlightDirection;
    float m_FlightDirectionAvoidingTerrain;
    float m_OldTilt;
    UInt32 m_OnGroundTimer;
    float m_fEngineSpeed;
    float m_fPropellerAngle;
    float m_fLGearAngle;
    uint32 m_nDamageControlWaveCounter;
    FxSystem_c **m_GunflashFxPtrs;
    uint8 m_FiringRateMultiplier;
    uint32 m_FireMissilePressedTime;
    CEntity *m_pLastMissileTarget;
    uint32 m_LastHSMissileLOSTime : 31;
    uint32 m_bLastHSMissileLOS : 1;
    FxSystem_c *m_fxSysNozzle[4];
    FxSystem_c *m_fxSysFire;
    int32 m_fireTime;
    bool8 m_fxActive;
    static Int32 GenPlane_Status;
    static Int32 GenPlane_ModelIndex;
    static UInt32 GenPlane_LastTimeGenerated;
    static bool GenPlane_Active;
    static float ANDROM_COL_ANGLE_MULT;
    static int16 HARRIER_NOZZLE_ROTATE_LIMIT;
    static int16 HARRIER_NOZZLE_SWITCH_LIMIT;
    static float PLANE_MIN_PROP_SPEED;
    static float PLANE_STD_PROP_SPEED;
    static float PLANE_MAX_PROP_SPEED;
    static float PLANE_ROC_PROP_SPEED;
    CPlane(int, UInt8);
    virtual ~CPlane();  // vtable 0
    virtual void ProcessControl();  // vtable 11
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 25
    virtual void ProcessFlyingCarStuff();  // vtable 69
    virtual void PreRender();  // vtable 18
    virtual void Render();  // vtable 19
    void IsAlreadyFlying();
    virtual void VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                               CVector *pVecDamageNormal, eWeaponType weaponType);  // vtable 57
    void SetGearUp();
    void SetGearDown();
    virtual bool SetUpWheelColModel(CColModel *pColModel) { return false; }  // vtable 44
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce) { return false; }  // vtable 45
    virtual void OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio,
                          bool bPlaySoundSample);  // vtable 28
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 42
    virtual void Fix();  // vtable 51
    virtual void SetupDamageAfterLoad();  // vtable 52
    static void FindPlaneCreationCoors(CVector *pCoors, CVector *pTargetCoors, float *pPlaneOrientation,
                                       float *pFlightHeight, bool bBigPlane);
    static Int32 CountPlanesAndHelis();
    static bool AreWeInNoPlaneZone();
    static bool AreWeInNoBigPlaneZone();
    static void DoPlaneGenerationAndRemoval();
    static void InitPlaneGenerationAndRemoval();
    static void SwitchAmbientPlanes(bool bActive);
};
