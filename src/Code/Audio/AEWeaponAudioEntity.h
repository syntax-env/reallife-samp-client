#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "../Core/dma.h"
#include "../Weapons/WeaponInfo.h"

class CAESound;
class CPhysical;

class CAEWeaponAudioEntity : public CAEAudioEntity
{
    Bool8 m_bMiniGunSpinActive;
    Bool8 m_bMiniGunFireActive;
    Int8 m_nLastWeaponPlaneFrequencyIndex;
    Int8 m_nMiniGunState;
    Int8 m_nChainsawState;
    UInt32 m_nLastFlameThrowerFireTimeMs;
    UInt32 m_nLastSprayCanFireTimeMs;
    UInt32 m_nLastFireExtFireTimeMs;
    UInt32 m_nLastMiniGunFireTimeMs;
    UInt32 m_nLastChainsawEventTimeMs;
    UInt32 m_nLastGunFireTimeMs;
    CAESound *m_pFlameThrowerIdleGasLoopSound;
public:
    CAEWeaponAudioEntity()
        : m_nLastFlameThrowerFireTimeMs(0),
          m_nLastSprayCanFireTimeMs(0),
          m_nLastFireExtFireTimeMs(0),
          m_nLastMiniGunFireTimeMs(0),
          m_nLastChainsawEventTimeMs(0),
          m_nLastGunFireTimeMs(0),
          m_pFlameThrowerIdleGasLoopSound(NULL)
    {
        // three statements, as the line table has them (CPed's constructor merges the last two stores)
        m_nLastWeaponPlaneFrequencyIndex = 0;
        m_bMiniGunSpinActive = false;
        m_bMiniGunFireActive = false;
    }
    ~CAEWeaponAudioEntity() {}
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);  // vtable 0
    void Initialise();
    void Terminate();
    void Reset();
protected:
    void WeaponFire(eWeaponType WeaponType, CPhysical *pParentPhysical, tAudioEvent AudioEvent);
    void WeaponReload(eWeaponType WeaponType, CPhysical *pParentPhysical, tAudioEvent AudioEvent);
    void PlayFlameThrowerIdleGasLoop(CPhysical *pParentPhysical);
    void StopFlameThrowerIdleGasLoop();
    void ReportChainsawEvent(CPhysical *pParentPhysical, tAudioEvent AudioEvent);
    void ReportStealthKill(eWeaponType WeaponType, CPhysical *pParentPhysical, tAudioEvent AudioEvent);
private:
    void PlayGunSounds(CPhysical *pParentPhysical, Int16 DryFireID, Int16 SubID, Int16 MainLeftID, Int16 MainRightID,
                       Int16 TailID, tAudioEvent AudioEvent, float fVolumeOffsetdB,
                       float fPrimaryFrequencyScalingFactor, float fTailFrequencyScalingFactor);
    void PlayFlameThrowerSounds(CPhysical *pParentPhysical, Int16 DryFireID, Int16 FlameID, tAudioEvent AudioEvent,
                                float fVolumeOffsetdB, float fFrequencyScalingFactor);
    void PlayWeaponLoopSound(CPhysical *pParentPhysical, Int16 LoopSoundID, tAudioEvent AudioEvent,
                             float fVolumeOffsetdB, float fFrequencyScalingFactor, int SoundCategory);
    void PlayCameraSound(CPhysical *pParentPhysical, tAudioEvent AudioEvent, float fVolumeOffsetdB);
    void PlayMiniGunFireSounds(CPhysical *pParentPhysical, tAudioEvent AudioEvent);
    void PlayMiniGunStopSound(CPhysical *pParentPhysical);
    void PlayChainsawStopSound(CPhysical *pParentPhysical);
    void PlayGoggleSound(short SoundID, tAudioEvent AudioEvent);
};
