#pragma once

#include "AEWeaponAudioEntity.h"
#include "../Core/Physical.h"

class CAEGlobalWeaponAudioEntity : public CAEWeaponAudioEntity
{
    CPhysical *m_pGunFirePhysical;
    int8 m_nLastMissileFrequencyIndex;

public:
    CAEGlobalWeaponAudioEntity()
    {
        m_nLastMissileFrequencyIndex = 0;
        m_pGunFirePhysical = new CPhysical();
    }
    ~CAEGlobalWeaponAudioEntity()
    {
        if (m_pGunFirePhysical)
            delete m_pGunFirePhysical;
    }
    void AddAudioEvent(tAudioEvent AudioEvent, eWeaponType WeaponType, CPhysical *pParentPhysical);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);  // vtable 0
    void ServiceAmbientGunFire();
    void PickAmbientGunFire(Int32 &GunShots, eWeaponType &Weapon, Int32 &Delay);

private:
    void ProjectileFire(eWeaponType WeaponType, CPhysical *pParentPhysical, tAudioEvent AudioEvent);
};
