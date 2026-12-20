#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Clothes/clothes.h"
#include "Endianness.h"
#include "dma.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/world/baclump.h"

class CAutomobile;
class CCopPed;
class CEntity;
class CObject;
class CPad;
class CPed;
class CPedClothesDesc;
class CPlayerInfo;
class CPlayerPed;
class CPlayerPedData;
class CPtrList;
class CVector;
class CVehicle;
class CWanted;

class CPlayerPedData
{
public:
    CWanted *m_Wanted;
    CPedClothesDesc *m_pClothes;
    CCopPed *m_ArrestingOfficer;
    CVector2D m_vecFightMovement;
    float m_moveBlendRatio;
    float m_fSprintEnergy;
    float m_fSprintControlCounter;
    int8 m_nChosenWeapon;
    uint8 m_nCarDangerCounter;
    int32 m_nStandStillTimer;
    uint32 m_nHitAnimDelayTimer;
    float m_fAttackButtonCounter;
    CAutomobile *m_pDangerCar;
    uint32 m_bStoppedMoving : 1;
    uint32 m_bAdrenaline : 1;
    uint32 m_bHaveTargetSelected : 1;
    uint32 m_bFreeAiming : 1;
    uint32 bCanBeDamaged : 1;
    uint32 bAllMeleeAttackPtsBlocked : 1;
    uint32 m_JustBeenSnacking : 1;
    uint32 m_bRequireHandleBreath : 1;
    uint32 m_GroupStuffDisabled : 1;
    uint32 m_GroupAlwaysFollow : 1;
    uint32 m_GroupNeverFollow : 1;
    uint32 m_bInVehicleDontAllowWeaponChange : 1;
    uint32 m_bRenderWeapon : 1;
    Int32 m_PlayerGroup;
    UInt32 m_AdrenalineEndTime;
    UInt8 m_nDrunkenness;
    Bool8 m_bFadeDrunkenness;
    UInt8 m_nDrugLevel;
    UInt8 m_nScriptLimitToGangSize;
    float m_fBreath;
    AssocGroupId m_MeleeWeaponAnimReferenced;
    AssocGroupId m_MeleeWeaponAnimReferencedExtra;
    float m_fFPSMoveHeading;
    float m_fLookPitch;
    float m_fSkateBoardSpeed;
    float m_fSkateBoardLean;
    RpAtomic *m_pSpecialAtomic;
    float m_fGunSpinSpeed;
    float m_fGunSpinAngle;
    UInt32 m_LastTimeFiring;
    uint32 m_nTargetBone;
    CVector m_vecTargetBoneOffset;
    UInt32 m_busFaresCollected;
    bool m_bPlayerSprintDisabled;
    bool m_bDontAllowWeaponChange;
    bool m_bForceInteriorLighting;
    UInt16 m_DPadDownPressedInMilliseconds;
    UInt16 m_DPadUpPressedInMilliseconds;
    int8 m_wetness;
    bool8 m_playersGangActive;
    uint8 m_waterCoverPerc;
    float m_waterHeight;
    uint32 m_FireHSMissilePressedTime;
    CEntity *m_LastHSMissileTarget;
    Int32 m_nModelIndexOfLastBuildingShot;
    uint32 m_LastHSMissileLOSTime : 31;
    uint32 m_bLastHSMissileLOS : 1;
    CPed *m_pCurrentProstitutePed;
    CPed *m_pLastProstituteShagged;
    CPlayerPedData();
    ~CPlayerPedData();
    void SetInitialState();
    void AllocateData();
    void DeAllocateData();
};

class CPlayerPedDataSaveStructure
{
public:
    int32 m_nWantedLevel;
    uint8 m_WantedLevel;
    CPedClothesDesc m_Clothes;
    int8 m_nChosenWeapon;
    float m_fMultiplier;
    void Construct(CPlayerPedData *pPlayerPedData);
    void Extract(CPlayerPedData *pPlayerPedData);
};

class CPlayerCrossHair
{
public:
    bool bActivated;
    float TargetX;
    float TargetY;
    void SwitchCrossHairOn();
    void SwitchCrossHairOff() { bActivated = false; }
    void Update(Int32 PlayerIndex, CPad *pPad);
    void Render(Int32 PlayerIndex);
};

class CPlayerInfo
{
public:
    // PlayerState: playing, or why the player is being restarted. From the DWARF: an anonymous enum in the
    // original's CPlayerInfo (player.h line 204)
    enum
    {
        PLAYERSTATE_PLAYING,
        PLAYERSTATE_HASDIED,
        PLAYERSTATE_HASBEENARRESTED,
        PLAYERSTATE_FAILEDMISSION,
        PLAYERSTATE_LEFTGAME,
    };

    CPlayerPed *pPed;
    CPlayerPedData PlayerPedData;
    CVehicle *pRemoteVehicle;
    CVehicle *pSpecCar;
    Int32 Score;
    Int32 DisplayScore;
    Int32 CollectablesPickedUp;
    Int32 TotalNumCollectables;
    UInt32 nLastBumpPlayerCarTimer;
    UInt32 TaxiTimer;
    UInt32 vehicle_time_counter;
    Bool8 bTaxiTimerScore;
    Bool8 m_bTryingToExitCar;
    CVehicle *pLastTargetVehicle;
    UInt8 PlayerState;  // PLAYERSTATE_*
    bool bAfterRemoteVehicleExplosion;
    bool bCreateRemoteVehicleExplosion;
    bool bFadeAfterRemoteVehicleExplosion;
    UInt32 TimeOfRemoteVehicleExplosion;
    UInt32 LastTimeEnergyLost;
    UInt32 LastTimeArmourLost;
    UInt32 LastTimeBigGunFired;
    UInt32 TimesUpsideDownInARow;
    UInt32 TimesStuckInARow;
    UInt32 nCarTwoWheelCounter;
    float fCarTwoWheelDist;
    UInt32 nCarLess3WheelCounter;
    UInt32 nBikeRearWheelCounter;
    float fBikeRearWheelDist;
    UInt32 nBikeFrontWheelCounter;
    float fBikeFrontWheelDist;
    UInt32 nTempBufferCounter;
    UInt32 nBestCarTwoWheelsTimeMs;
    float fBestCarTwoWheelsDistM;
    UInt32 nBestBikeWheelieTimeMs;
    float fBestBikeWheelieDistM;
    UInt32 nBestBikeStoppieTimeMs;
    float fBestBikeStoppieDistM;
    UInt16 CarDensityForCurrentZone;
    float RoadDensityAroundPlayer;
    UInt32 TimeOfLastCarExplosionCaused;
    Int32 ExplosionMultiplier;
    Int32 HavocCaused;
    Int16 TimeLastEaten;
    float CurrentChaseValue;
    bool DoesNotGetTired;
    bool FastReload;
    bool FireProof;
    UInt8 MaxHealth;
    UInt8 MaxArmour;
    bool bGetOutOfJailFree;
    bool bFreeHealthCare;
    bool bCanDoDriveBy;
    UInt8 m_nBustedAudioStatus;
    UInt16 m_nLastBustMessageNumber;
    CPlayerCrossHair CrossHair;
    bool bGetOject;
    char m_skinName[32];
    RwTexture *m_pSkinTexture;
    bool m_bParachuteReferenced;
    uint32 m_nRequireParachuteTimer;
    CPlayerInfo();
    void Clear();
    void Process(Int32 PlayerNumber);
    bool IsPlayerInRemoteMode();
    void FindClosestCarSectorList(CPtrList &list, CPed *pPed, float MinX, float MinY, float MaxX, float MaxY,
                                  float *pCloseness, CVehicle **ppClosestVehicle);
    void EvaluateCarPosition(CEntity *pEntity, CPed *pPed, float Distance, float *pCloseness,
                             CVehicle **ppClosestVehicle);
    CObject *FindObjectToSteal(CPed *pPed);
    CVector GetSpeed();
    CVector GetPos();
    Bool8 IsRestartingAfterDeath();
    Bool8 IsRestartingAfterArrest();
    Bool8 IsRestartingAfterMissionFailed();
    bool Save();
    bool Load();
    void KillPlayer();
    void ArrestPlayer();
    void WorkOutEnergyFromHunger();
    void PlayerFailedCriticalMission();
    void CancelPlayerEnteringCars(CVehicle *pSpecificCar);
    void MakePlayerSafe(bool bSafeState, float ExtinguishRange);
    void BlowUpRCBuggy(bool bCauseExplosion);
    void AwardMoneyForExplosion(CVehicle *);
    void SetPlayerSkin(const char *pSkinName);
    void LoadPlayerSkin();
    void DeletePlayerSkin();
    void ResetHavocCaused();
    Int32 ReturnHavocCaused();
    void AddHealth(Int32 Amount);
    void SetLastTargetVehicle(CVehicle *pTargetVehicle);
    CVehicle *GetLastTargetVehicle() const { return pLastTargetVehicle; }
    void StreamParachuteWeapon(bool bAllowParachute);
    void GivePlayerParachute();
};

class CPlayerInfoSaveStructure
{
public:
    Int32 m_Score;
    UInt16 m_CarDensityForCurrentZone;
    UInt8 m_PlayerState;
    float m_RoadDensityAroundPlayer;
    Int32 m_DisplayScore;
    UInt8 m_TimeLastEaten;
    Int32 m_CollectablesPickedUp;
    Int32 m_TotalNumCollectables;
    bool m_DoesNotGetTired;
    bool m_FastReload;
    bool m_FireProof;
    UInt8 m_MaxHealth;
    UInt8 m_MaxArmour;
    bool m_bGetOutOfJailFree;
    bool m_bFreeHealthCare;
    bool m_bCanDoDriveBy;
    UInt8 m_nBustedAudioStatus;
    UInt16 m_nLastBustMessageNumber;
    void Construct(CPlayerInfo *pPlayerInfo);
    void Extract(CPlayerInfo *pPlayerInfo);
};

// Defined in player.cpp. Where the original declared them isn't in the DWARF; default arguments unknown.
CVector FindPlayerCoors(Int32 Player);
const CVector &FindPlayerSpeed(Int32 Player);
CVehicle *FindPlayerVehicle(Int32 Player, bool bReturnRemoteVehicle);
bool IsPlayerRemotePlane();
CEntity *FindPlayerEntity(Int32 Player);
CVehicle *FindPlayerTrain(Int32 Player);
CPlayerPed *FindPlayerPed(Int32 Player = -1);
CWanted *FindPlayerWanted(Int32 Player);
const CVector &FindPlayerCentreOfWorld(Int32 Player);
const CVector &FindPlayerCentreOfWorld_NoSniperShift(Int32 Player);
CVector FindPlayerCentreOfWorldForMap(Int32 Player);
float FindPlayerHeading(Int32 Player);
float FindPlayerHeight();
