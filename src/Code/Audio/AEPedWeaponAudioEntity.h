#pragma once

#include "AEBasicDefinitions.h"
#include "AEWeaponAudioEntity.h"
#include "../Core/dma.h"

class CEntity;
class CPed;

class CAEPedWeaponAudioEntity : public CAEWeaponAudioEntity
{
    Bool8 m_bInitialised;
    CPed *m_pParentPed;
public:
    // Body assignments on one line in the original (line 45): columns 43 and 66 are the `=`s of m_pParentPed, then
    // m_bInitialised
    CAEPedWeaponAudioEntity()
    {
        m_pParentPed = NULL;
        m_bInitialised = false;
    }
    ~CAEPedWeaponAudioEntity() {}
    void AddAudioEvent(tAudioEvent AudioEvent);
    void Initialise(CEntity *pPed);
    void Terminate();
    void Service();
};
