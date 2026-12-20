#include "WidgetButtonAttack.h"
#include "../Core/player.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"

CWidgetButtonAttack::CWidgetButtonAttack(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_NOTIFY_ON_RELEASE, HID_MAPPING_ATTACK)
{
}

void CWidgetButtonAttack::Update()
{
    CWidgetButton::Update();

    SetTexture(m_Sprite, (char *)GetTextureName(), true);

    m_HIDMapping = CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && FindPlayerPed(-1) &&
                           FindPlayerPed(-1)->GetPedIntelligence()->GetTaskJetPack()
                       ? HID_MAPPING_FLIGHT_PRIMARY_ATTACK
                       : HID_MAPPING_ATTACK;
}

// The original tests the weapon type with an if/else-if chain (each test reading it again), not a switch: SimplifyCFG
// merges the chain into a switch only after the pass that turns switches into lookup tables, so it stays a jump
// table. The chain's order is the order of the unit's strings and literal pool, and the first test's value
// (hud_throw) is the one the switch reaches directly; pPlayer has its own lexical block (a condition declaration).
const char *CWidgetButtonAttack::GetTextureName()
{
    if (CPlayerPed *pPlayer = FindPlayerPed(-1))
    {
        if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_GRENADE ||
            pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_MOLOTOV ||
            pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
            return "hud_throw";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            return "hud_chainsaw";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_KNIFE)
            return "hud_knife";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_BASEBALLBAT)
            return "hud_bat";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_DETONATOR)
            return "hud_detonator";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_SPRAYCAN)
            return "hud_spraycan";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_TEARGAS)
            return "hud_teargas";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_EXTINGUISHER)
            return "hud_extinguisher";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_BRASSKNUCKLE)
            return "brassknuckle";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_FLAMETHROWER)
            return "flamethrower";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_SHOVEL)
            return "shovel";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_NIGHTVISION)
            return "goggles";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_INFRARED)
            return "goggles";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_DILDO1)
            return "hud_dildo1";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_DILDO2)
            return "hud_dildo1";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_VIBE1)
            return "hud_dildo2";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_VIBE2)
            return "hud_dildo2";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_FLOWERS)
            return "hud_flowers";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_CANE)
            return "hud_cane";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_POOL_CUE)
            return "hud_poolcue";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_GOLFCLUB)
            return "hud_golfclub";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_KATANA)
            return "hud_katana";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_NIGHTSTICK)
            return "hud_nightstick";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE)
            return "punch";
        else if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED)
            return "punch";
    }

    return "shoot";
}
