#pragma once

#include "AEBasicDefinitions.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CAEAudioEntity;
class CAEPhysicallyPlayingSound;
class CAESound;
class CEntity;
class CPhysical;
class CVector;

// CAESound::m_Environment's bits, each tested by its accessor (GetFrontEnd, GetUncancellable...: the original's
// names). The macro names are ours, not the original's (unconfirmed); macros, as the original units' DWARF has no enum
// for them (an enum would add one). Callers pass them to CAESound::Initialise, SetEnvironment and
// SetIndividualEnvironment.
#define SOUND_FRONT_END 0x1
#define SOUND_UNCANCELLABLE 0x2
#define SOUND_REQUEST_UPDATES 0x4  // the owner's UpdateParameters is called with the sound on every update
#define SOUND_PLAY_PHYSICALLY 0x8
#define SOUND_UNPAUSABLE 0x10
#define SOUND_START_PERCENTAGE 0x20  // starts at the play time Initialise gets, as a percentage of the sample
#define SOUND_MUSIC_MASTERED 0x40
#define SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY 0x80  // follows RegisterWithPhysicalEntity's entity, stops when it goes
#define SOUND_UNDUCKABLE 0x100
#define SOUND_UNCOMPRESSABLE 0x200
#define SOUND_ROLLED_OFF 0x400
#define SOUND_SMOOTH_DUCKING 0x800
#define SOUND_FORCED_FRONT 0x1000

class CAESound
{
public:
    Int16 m_BankSlotID;
    Int16 m_SoundID;
    CAEAudioEntity *m_pAudioEntity;
    CEntity *m_pPhysicalEntity;
    tAudioEvent m_AudioEvent;
    float m_ClientVariable;
    float m_EmittedVolume;
    float m_RollOffFactor;
    float m_RelativeFrequency;
    float m_FrequencyVariance;
    CVector m_Position;
    CVector m_PositionLastFrame;
    UInt32 m_FramePositionLastUpdated;
    UInt32 m_TimePositionUpdated;
    UInt32 m_TimeLastPositionUpdated;
    float m_fDistanceFromCamera;
    float m_fDistanceFromCameraLastFrame;
    float m_Doppler;
    UInt8 m_FrameDelay;
    UInt16 m_Environment;
    Bool16 m_bCurrentlyInUse;
    Bool16 m_bAudioHardwareAware;
    Int16 m_nPlayTime;
    Bool16 m_bPhysicallyPlaying;
    float m_ListenerVolume;
    float m_RelativePlaybackFrequency;
    Bool16 m_bRequestedStopped;
    float m_fHeadroom;
    Int16 m_nLength;
    CAESound() { m_pPhysicalEntity = NULL; }
    CAESound(Int16, Int16, CAEAudioEntity *, CVector, float, float, float, float, UInt8, UInt16, float);
    CAESound(CAESound &);
    ~CAESound();
    CAESound &operator=(CAESound &CS);
    void Initialise(Int16 BankSlotID, Int16 SoundID, CAEAudioEntity *pAudioEntity, CVector Position, float Volume,
                    float RollOffFactor, float RelativeFrequency, float Doppler, UInt8 FrameDelay, UInt16 Environment,
                    float FrequencyVariance, Int16 PlayTime);
    void NewVPSLentry();
    void UpdateParameters(Int16 PlayTime);
    void StopSound();
    void StopSoundAndForget();
    Int16 GetSoundID() { return m_SoundID; }
    Int16 GetBankSlotID() { return m_BankSlotID; }
    CAEAudioEntity *GetpAudioEntity() { return m_pAudioEntity; }
    CEntity *GetpPhysicalEntity() { return m_pPhysicalEntity; }
    void RegisterWithPhysicalEntity(CEntity *pPhysicalEntity);
    void UnregisterWithPhysicalEntity();
    float GetEmittedVolume() { return m_EmittedVolume; }
    void SetEmittedVolume(float ev) { m_EmittedVolume = ev; }
    float GetRollOffFactor() { return m_RollOffFactor; }
    void SetRollOffFactor(float rof) { m_RollOffFactor = rof; }
    CVector *GetpPosition() { return &m_Position; }
    void SetPosition(CVector position);
    CVector *GetpPositionLastFrame() { return &m_PositionLastFrame; }
    float GetDistanceFromCamera() { return m_fDistanceFromCamera; }
    float GetDistanceFromCameraLastFrame() { return m_fDistanceFromCameraLastFrame; }
    float GetDoppler() { return m_Doppler; }
    void SetDoppler(float doppler) { m_Doppler = doppler; }
    UInt8 GetFrameDelay() { return m_FrameDelay; }
    void SetFrameDelay(UInt8 frameDelay) { m_FrameDelay = frameDelay; }
    float GetRelativeFrequency() { return m_RelativeFrequency; }
    void SetRelativeFrequency(float rf) { m_RelativeFrequency = rf; }
    float GetFrequencyVariance() { return m_FrequencyVariance; }
    void SetFrequencyVariance(float fv) { m_FrequencyVariance = fv; }
    float GetRelativePlaybackFrequency() { return m_RelativePlaybackFrequency; }
    float GetRelativePlaybackFrequencyWithDoppler();
    float GetSlowMoFrequencyScalingFactor();
    Bool16 GetUncancellable();
    Bool16 GetFrontEnd();
    Bool16 GetRequestUpdates();
    Bool16 GetUnpausable();
    Bool16 GetPlayPhysically();
    Bool16 GetStartPercentage();
    Bool16 GetMusicMastered();
    Bool16 GetLifespanTiedToPhysicalEntity();
    Bool16 GetUnduckable();
    Bool16 GetUncompressable();
    Bool16 GetRolledOff();
    Bool16 GetSmoothDucking();
    Bool16 GetForcedFront();
    UInt16 GetEnvironment() { return m_Environment; }
    void SetEnvironment(UInt16 environment) { m_Environment = environment; }
    void SetIndividualEnvironment(UInt16 environment, Bool16 tf);
    void SoundHasFinished();
    void CalculateVolume();
    void CalculateFrequency();
    void UpdateFrequency();
    void UpdatePlayTime(Int16 VirtualChannelSoundLength, Int16 VirtualChannelSoundLoopStartTime, Int16 TimeElapsed);
    void GetRelativePosition(CVector *pRelativePosition);
    Bool16 GetCurrentlyInUse() { return m_bCurrentlyInUse; }
    void SetCurrentlyInUse(Bool16 ciu) { m_bCurrentlyInUse = ciu; }
    Bool16 GetAudioHardwareAware() { return m_bAudioHardwareAware; }
    void SetAudioHardwareAware(Bool16 aha) { m_bAudioHardwareAware = aha; }
    Int16 GetPlayTime() { return m_nPlayTime; }
    void SetPlayTime(Int16 pp) { m_nPlayTime = pp; }
    Bool16 GetPhysicallyPlaying() { return m_bPhysicallyPlaying; }
    void SetPhysicallyPlaying(Bool16 pp) { m_bPhysicallyPlaying = pp; }
    float GetListenerVolume() { return m_ListenerVolume; }
    Bool16 GetRequestedStopped() { return m_bRequestedStopped; }
    void SetRequestedStopped(Bool16 rs) { m_bRequestedStopped = rs; }
    float GetHeadroom() { return m_fHeadroom; }
    void SetHeadroom(float);
    Int16 GetLength() { return m_nLength; }
    void SetLength(Int16 l) { m_nLength = l; }
    tAudioEvent GetAudioEvent() { return m_AudioEvent; }
    void SetAudioEvent(tAudioEvent ae) { m_AudioEvent = ae; }
    float GetClientVariable() { return m_ClientVariable; }
    void SetClientVariable(float cv) { m_ClientVariable = cv; }
};

class CAEPhysicallyPlayingSound
{
public:
    tSoundReference m_SoundReference;
    CAEPhysicallyPlayingSound() {}
    ~CAEPhysicallyPlayingSound() {}
    tSoundReference GetSoundReference() { return m_SoundReference; }
    void SetSoundReference(tSoundReference sr) { m_SoundReference = sr; }
};

// CAESoundManager::AreSoundsPlayingInBankSlot's result: from the DWARF, an anonymous enum (AESoundManager.h:50)
enum
{
    AE_SOUND_NOT_PLAYING,
    AE_SOUND_VIRTUALLY_PLAYING,
    AE_SOUND_PHYSICALLY_PLAYING,
};

// Name ours, not the original's (unconfirmed): capacity of the virtual-sound arrays and allocation ceiling. A macro:
// the original units' DWARF has no enum for it
#define MAX_VIRTUAL_SOUNDS 300

class CAESoundManager
{
    UInt16 m_AllocatedPhysicalChannels;
    Int16 m_AudioHardwareHandle;
    CAESound m_VirtuallyPlayingSoundList[MAX_VIRTUAL_SOUNDS];
    CAEPhysicallyPlayingSound *m_PhysicallyPlayingSoundList;
    Int16 *m_ChannelPosition;
    tSoundReference *m_PrioritisedSoundList;
    Int16 m_VirtualChannelSoundLengths[MAX_VIRTUAL_SOUNDS];
    Int16 m_VirtualChannelSoundLoopStartTimes[MAX_VIRTUAL_SOUNDS];
    UInt32 m_TimeLastCalled;
    Bool8 m_GamePausedLastFrame;
    Bool8 m_bManualPause;
    UInt32 m_TimeLastCalledUnpaused;
public:
    CAESoundManager() {}
    ~CAESoundManager() {}
    Bool8 Initialise();
    void Terminate();
    void Service();
    void Reset();
    void PauseManually(Bool8 On);
    CAESound *RequestNewSound(CAESound *pRequestedSound);
    Int16 AreSoundsPlayingInBankSlot(Int16 BankSlotID);
    Int16 AreSoundsOfThisEventPlayingForThisEntity(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity);
    Int16 AreSoundsOfThisEventPlayingForThisEntityAndPhysical(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity,
                                                              CPhysical *pPhysical);
    void CancelSoundsOfThisEventPlayingForThisEntity(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity);
    void CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity,
                                                                CPhysical *pPhysical);
    void CancelSoundsInBankSlot(Int16 BankSlotID, Bool8 Forget);
    void CancelSoundsOwnedByAudioEntity(CAEAudioEntity *pAudioEntity, Bool8 Forget);
    tSoundReference GetVirtualChannelForPhysicalChannel(tSoundReference PhysicalChannel);
};

extern CAESoundManager AESoundManager;
