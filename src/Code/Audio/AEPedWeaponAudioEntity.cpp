#include "AEPedWeaponAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Weapons/Weapon.h"

void CAEPedWeaponAudioEntity::AddAudioEvent(tAudioEvent AudioEvent)
{
    if (!m_bInitialised)
    {
        return;
    }

    if (m_pParentPed == NULL)
    {
        return;
    }

    CWeapon *pWeapon = m_pParentPed->GetWeapon();

    switch (AudioEvent)
    {
    case AUDIO_EVENT_WEAPON_FIRE:
    case AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO:
    case AUDIO_EVENT_WEAPON_FIRE_MINIGUN_NO_AMMO:
        WeaponFire(pWeapon->m_eWeaponType, m_pParentPed, AudioEvent);
        break;
    case AUDIO_EVENT_WEAPON_STEALTH_KILL:
        ReportStealthKill(pWeapon->m_eWeaponType, m_pParentPed, AudioEvent);
        break;
    case AUDIO_EVENT_WEAPON_RELOAD_A:
    case AUDIO_EVENT_WEAPON_RELOAD_B:
        WeaponReload(pWeapon->m_eWeaponType, m_pParentPed, AudioEvent);
        break;
    case AUDIO_EVENT_WEAPON_CHAINSAW_IDLE:
    case AUDIO_EVENT_WEAPON_CHAINSAW_ACTIVE:
    case AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING:
        ReportChainsawEvent(m_pParentPed, AudioEvent);
        break;
    }
}

void CAEPedWeaponAudioEntity::Initialise(CEntity *pPed)
{
    m_pParentPed = (CPed *)pPed;
    CAEWeaponAudioEntity::Initialise();
    m_bInitialised = TRUE;
}

void CAEPedWeaponAudioEntity::Terminate()
{
    m_bInitialised = FALSE;
    m_pParentPed = NULL;
    CAEWeaponAudioEntity::Terminate();
}

void CAEPedWeaponAudioEntity::Service()
{
    Bool8 bFlameThrowerActive = FALSE;

    if (m_pParentPed)
    {
        if (!m_pParentPed->m_nPedFlags.bInVehicle && !m_pParentPed->GetPedIntelligence()->GetTaskSwim())
        {
            CWeapon *pWeapon = m_pParentPed->GetWeapon();

            if (pWeapon)
            {
                if (pWeapon->m_eWeaponType == WEAPONTYPE_FLAMETHROWER)
                {
                    bFlameThrowerActive = TRUE;
                }
            }
        }
    }

    if (bFlameThrowerActive)
    {
        PlayFlameThrowerIdleGasLoop(m_pParentPed);
    }
    else
    {
        StopFlameThrowerIdleGasLoop();
    }
}
