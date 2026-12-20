#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "AETwinLoopSoundManager.h"
#include "../Core/dma.h"
#include "../Vehicles/handlingMgr.h"

class CAESound;
class CEntity;
class CPhysical;
class CPlayerPed;
class CVector;
class CVehicle;
class cTransmission;
class cVehicleParams;

enum
{
    AE_SOUND_ENGINE_OFF,
    AE_SOUND_CAR_REV,
    AE_SOUND_CAR_ID,
    AE_SOUND_PLAYER_CRZ,
    AE_SOUND_PLAYER_AC,
    AE_SOUND_PLAYER_OFF,
    AE_SOUND_PLAYER_REVERSE,
    AE_SOUND_NITRO1,
    AE_SOUND_NITRO2,
    AE_SOUND_STEAM,
    AE_SOUND_FUCKED,
    AE_SOUND_MOVING_PARTS,
    AE_SOUND_ENGINE_MAX
};

enum
{
    AE_VEHICLE_AUDIO_TYPE_CAR,
    AE_VEHICLE_AUDIO_TYPE_BIKE,
    AE_VEHICLE_AUDIO_TYPE_GENERIC
};

// tVehicleAudioSettings::RadioType: from the DWARF, an anonymous enum (AEVehicleAudioEntity.h:39)
enum
{
    AE_RADIO,
    AE_RADIO_NONE,
    AE_RADIO_OFF,
    AE_RADIO_ES,
    AE_RADIO_TAXI,
};

typedef struct
{
    Int8 VehicleAudioType;
    short PlayerBank;
    short DummyBank;
    Int8 BassSetting;
    float BassFactor;
    float EnginePitch;
    Int8 HornType;
    float HornPitch;
    Int8 DoorType;
    Int8 EngineUpgrade;
    Int8 RadioStation;
    Int8 RadioType;
    Int8 VehicleAudioTypeForName;
    float EngineVolumeOffset;
} tVehicleAudioSettings;

typedef struct
{
    Int16 EngineSoundType;
    CAESound *SoundPtr;
} tEngineSound;

typedef struct
{
    Int16 BankId;
    Int16 NumberOfUsers;
} tDummyEngineSlot;

class cVehicleParams
{
public:
    Int32 nSpecificVehicleType;
    int32 nBaseVehicleType;
    Bool8 bDistanceCalculated;
    float fDistSqr;
    CVehicle *pVehicle;
    cTransmission *pTransmission;
    UInt32 nModelIndexMinusOffset;
    float fSpeed;
    Int16 ThisAccel;
    Int16 ThisBrake;
    float fAbsSpeed;
    float fZOverSpeed;
    float fSpeedRatio;
    float *p_fGasPedalAudioRevs;
    float fPrevSpeed;
    UInt8 RealGear;
    Bool8 bHandbrakeOn;
    float fRealRevsRatio;
    float fWheelSpin;
    Int16 NumGears;
    UInt8 NumDriveWheelsOnGround;
    UInt8 NumDriveWheelsOnGroundLastFrame;
    tWheelState *pWheelState;
    cVehicleParams()
    {
        nSpecificVehicleType = -1;
        nBaseVehicleType = -1;
        bDistanceCalculated = FALSE;
        fDistSqr = 0.0f;
        pVehicle = NULL;
        pTransmission = NULL;
        nModelIndexMinusOffset = 0;
        fSpeed = 0.0f;
        ThisAccel = 0;
        ThisBrake = 0;
        fAbsSpeed = 0.0f;
        fSpeedRatio = 0.0f;
        p_fGasPedalAudioRevs = NULL;
        fPrevSpeed = 0.0f;
        RealGear = 0;
        bHandbrakeOn = FALSE;
        fRealRevsRatio = 0.0f;
        fWheelSpin = 0.0f;
    }
};

class CAEVehicleAudioEntity : public CAEAudioEntity
{
public:
    Int16 m_nStallCounter;
    static CPlayerPed *s_pPlayerDriver;
    static CPlayerPed *s_pPlayerAttachedForRadio;
    tVehicleAudioSettings m_VehicleAudioSetting;
    static tDummyEngineSlot s_DummyEngineSlots[10];
    static tVehicleAudioSettings *s_pVehicleAudioSettingsForRadio;
    static Int16 s_NextDummyEngineSlot;
private:
    Bool8 m_bInitialised;
    Bool8 m_bPlayerDriven;
    Bool8 m_bPlayerOnlyAttached;
    Bool8 m_bPlayerDriverAboutToExit;
    Bool8 m_bWreckedVehicle;
    Int8 m_State;
    UInt8 m_AudioGear;
    float m_CrzCount;
    Bool8 m_bSingleGear;
    Int16 m_nRainHitCount;
    Int16 m_nStalledCount;
    UInt32 m_nSwapStalledTime;
    Bool8 m_bSilentStalled;
    Bool8 m_bHelicoptorDisabled;
    Bool8 m_bHornOn;
    Bool8 m_bSirenOn;
    Bool8 m_bFastSirenOn;
    float m_HornVolume;
    Bool8 m_bUsesSiren;
    UInt32 m_TimeSplashLastTriggered;
    UInt32 m_TimeBeforeAllowAccelerate;
    UInt32 m_TimeBeforeAllowCruise;
    float m_fEventVolume;
    Int16 m_DummyEngineBank;
    Int16 m_PlayerEngineBank;
    Int16 m_DummySlot;
    tEngineSound m_EngineSounds[12];
    UInt32 m_TimeLastServiced;
    Int16 m_ACPlayPositionThisFrame;
    Int16 m_ACPlayPositionLastFrame;
    Int16 m_FramesAgoACLooped;
    Int16 m_ACPlayPercentWhenStopped;
    UInt32 m_TimeACStopped;
    Int16 m_ACPlayPositionWhenStopped;
    Int16 m_SurfaceSoundID;
    CAESound *m_SurfaceSoundPtr;
    Int16 m_RoadNoiseSoundID;
    CAESound *m_RoadNoiseSoundPtr;
    Int16 m_FlatTyreSoundID;
    CAESound *m_FlatTyreSoundPtr;
    Int16 m_ReverseSoundID;
    CAESound *m_ReverseSoundPtr;
    Int16 m_HornSoundID;
    CAESound *m_HornSoundPtr;
    CAESound *m_SirenSoundPtr;
    CAESound *m_FastSirenSoundPtr;
    CAETwinLoopSoundEntity m_SkidSound;
    float m_CurrentRotorFrequency;
    float m_CurrentDummyEngineVolume;
    float m_CurrentDummyEngineFrequency;
    float m_fMovingPartSmoothedSpeed;
    float m_fFadeIn;
    float m_fFadeOut;
    Bool8 m_bNitroOnLastFrame;
    float m_CurrentNitroRatio;
    static Bool8 s_HelicoptorsDisabled;
public:
    CAEVehicleAudioEntity();
    ~CAEVehicleAudioEntity()
    {
        if (m_bInitialised)
            Terminate();
    }
    void AddAudioEvent(tAudioEvent AudioEvent, float fParam1);
    void AddAudioEvent(tAudioEvent AudioEvent, CEntity *pEntity);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);  // vtable 0
    static void StaticInitialise();
    static void StaticService();
    static tVehicleAudioSettings *StaticGetPlayerVehicleAudioSettingsForRadio();
    static void DisableHelicoptors();
    static void EnableHelicoptors();
    void Initialise(CEntity *pVehicle);
    void Terminate();
    void Service();
    Int16 GetVehicleTypeForAudio();
    UInt8 GetAudioGear();
    Int16 GetPlayerEngineBank();
    UInt32 GetTimeACStopped() { return m_TimeACStopped; }
    Int16 GetACPlayPositionWhenStopped();
    Int16 GetACPlayPercentWhenStopped() { return m_ACPlayPercentWhenStopped; }
    void PlayerAboutToExitVehicleAsDriver();
    void DisableHelicoptor();
    void EnableHelicoptor();
    void TurnOnRadioForVehicle();
    void TurnOffRadioForVehicle();
private:
    void ProcessVehicle(CPhysical *pObject);
    void ProcessDummyVehicleEngine(cVehicleParams &VehicleParams);
    void ProcessPlayerVehicleEngine(cVehicleParams &vp);
    void ProcessDummyStateTransition(Int16 NewState, float fRatio, cVehicleParams &vp);
    void ProcessVehicleSkidding(cVehicleParams &VehicleParams);
    void ProcessVehicleRoadNoise(cVehicleParams &VehicleParams);
    void ProcessVehicleFlatTyre(cVehicleParams &VehicleParams);
    void ProcessReverseGear(cVehicleParams &VehicleParams);
    void CancelVehicleEngineSound(Int16 SoundType);
    void UpdateVehicleEngineSound(Int16 SoundType, float Frequency, float VehicleRelativeVolume);
    void StartVehicleEngineSound(Int16 SoundType, float Frequency, float Volume);
    float GetVolumeForDummyIdle(float fRatio, float fFadeRatio);
    float GetFrequencyForDummyIdle(float fRatio, float fFadeRatio);
    float GetVolumeForDummyRev(float fRatio, float fFadeRatio);
    float GetFrequencyForDummyRev(float fRatio, float fFadeRatio);
    void PlaySkidSound(Int16 SurfaceSoundID, float Frequency, float VehicleRelativeVolume);
    void PlayRoadNoiseSound(Int16 RoadNoiseSoundID, float Frequency, float VehicleRelativeVolume);
    void PlayFlatTyreSound(Int16 FlatTyreSoundID, float Frequency, float VehicleRelativeVolume);
    void PlayReverseSound(Int16 ReverseSoundID, float Frequency, float VehicleRelativeVolume);
    void UpdateGasPedalAudio(CVehicle *pVehicle, Int32 nVehicleType);
    Int16 RequestNewPlayerCarEngineSound(Int16 SoundType, float Frequency, float VehicleRelativeVolume);
    void JustGotInVehicleAsDriver();
    void JustGotOutOfVehicleAsDriver();
    void JustWreckedVehicle();
    Bool8 CopHeli();
    void GetAccelAndBrake(cVehicleParams &vp);
    Bool8 JustFinishedAccelerationLoop();
    tVehicleAudioSettings GetVehicleAudioSettings(Int16 ModelId);
    float GetFreqForPlayerEngineSound(cVehicleParams &vp, Int16 SoundType);
    float GetFreqForIdle(float fRatio);
    float GetVolForPlayerEngineSound(cVehicleParams &vp, Int16 SoundType);
    float GetVehicleDriveWheelSkidValue(CVehicle *pVehicle, int32 WheelState, float fGasPedalAudioRevs,
                                        cTransmission *pTransmission, float fSpeed);
    float GetVehicleNonDriveWheelSkidValue(CVehicle *pVehicle, int32 WheelState, cTransmission *pTransmission,
                                           float fSpeed);
    Bool8 IsAccInhibitedBackwards(cVehicleParams &vp);
    Bool8 IsAccInhibited(cVehicleParams &vp);
    Bool8 IsAccInhibitedForLowSpeed(cVehicleParams &vp);
    Bool8 IsAccInhibitedForTime();
    void InhibitAccForTime(UInt32 Time);
    Bool8 IsCrzInhibitedForTime();
    void InhibitCrzForTime(UInt32 Time);
    void ProcessRainOnVehicle(cVehicleParams &VehicleParams);
    void ProcessNitro(cVehicleParams &vp);
    void ProcessAircraft(cVehicleParams &vp);
    CVector GetAircraftNearPosition();
    void PlayAircraftSound(Int16 SoundType, Int16 SlotID, Int16 SoundID, float Volume, float Frequency);
    void ProcessPlayerJet(cVehicleParams &vp);
    void ProcessPlayerProp(cVehicleParams &vp);
    void ProcessPlayerHeli(cVehicleParams &vp);
    void ProcessPlayerSeaPlane(cVehicleParams &vp);
    void ProcessDummyJet(cVehicleParams &vp);
    void ProcessDummyProp(cVehicleParams &vp);
    void ProcessAIProp(cVehicleParams &vp);
    void ProcessDummyHeli(cVehicleParams &vp);
    void ProcessAIHeli(cVehicleParams &vp);
    void ProcessDummySeaPlane(cVehicleParams &vp);
    void ProcessGenericJet(Bool8 bEngineOn, cVehicleParams &vp, float fEngineSpeed, float fAccelRatio,
                           float fBrakeRatio, float fStalledVolume, float fStalledFrequency);
    void ProcessPlayerBicycle(cVehicleParams &vp);
    void ProcessDummyBicycle(cVehicleParams &vp);
    void PlayBicycleSound(Int16 SoundType, Int16 SlotID, Int16 SoundID, float Volume, float Frequency);
    float GetBaseVolumeForBicycleTyre(float fRatio);
    float GetFlyingMetalVolume(CPhysical *pPhysical);
    void ProcessVehicleSirenAlarmHorn(cVehicleParams &VehicleParams);
    void GetHornState(Bool8 *pbHornOn, cVehicleParams &VehicleParams);
    void GetSirenState(Bool8 *pbSirenOn, Bool8 *pbFastSirenOn, cVehicleParams &VehicleParams);
    void PlayHornOrSiren(Bool8 bHornOn, Bool8 bSirenOn, Bool8 bFastSirenOn, cVehicleParams &VehicleParams);
    void ProcessBoatEngine(cVehicleParams &VehicleParams);
    void UpdateBoatSound(Int16 SoundType, Int16 SlotID, Int16 SoundID, float Frequency, float Volume);
    void StopGenericEngineSound(Int16 SoundType);
    void ProcessBoatMovingOverWater(cVehicleParams &VehicleParams);
    void ProcessDummyTrainEngine(cVehicleParams &VehicleParams);
    void ProcessPlayerTrainEngine(cVehicleParams &VehicleParams);
    void UpdateTrainSound(Int16 SoundType, Int16 SlotID, Int16 SoundID, float Frequency, float Volume);
    void ProcessTrainTrackSound(cVehicleParams &VehicleParams);
    void ProcessPlayerTrainBrakes(cVehicleParams &VehicleParams);
    void PlayTrainBrakeSound(Int16 SurfaceSoundID, float Frequency, float VehicleRelativeVolume);
    void ProcessSpecialVehicle(cVehicleParams &VehicleParams);
    void ProcessDummyRCPlane(cVehicleParams &vp);
    void ProcessPlayerRCPlane(cVehicleParams &vp);
    void ProcessDummyRCHeli(cVehicleParams &vp);
    void ProcessPlayerRCHeli(cVehicleParams &vp);
    void ProcessDummyRCCar(cVehicleParams &vp);
    void ProcessPlayerRCCar(cVehicleParams &vp);
    void ProcessDummyHovercraft(cVehicleParams &vp);
    void ProcessPlayerHovercraft(cVehicleParams &vp);
    void ProcessDummyGolfCart(cVehicleParams &vp);
    void ProcessPlayerGolfCart(cVehicleParams &vp);
    void ProcessPlayerCombine(cVehicleParams &vp);
    void ProcessEngineDamage(cVehicleParams &vp);
    void UpdateGenericVehicleSound(Int16 SoundType, Int16 SlotID, Int16 BankID, Int16 SoundID, float fFrequency,
                                   float fVolume, float fRollOff);
    void ProcessMovingParts(cVehicleParams &vp);
    static Int16 RequestBankSlot(Int16 BankId);
    static void StoppedUsingBankSlot(Int16 AbsoluteBankSlotId);
    static Bool8 DoesBankSlotContainThisBank(Int16 AbsoluteBankSlotId, Int16 DummyEngineBank);
    static Int16 DemandBankSlot(Int16 BankId);
};
