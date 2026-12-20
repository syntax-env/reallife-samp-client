#include <strings.h>
#include "WeaponInfo.h"
#include "../Core/Entity.h"
#include "../Core/Stats.h"

CWeaponInfo aWeaponInfo[80];

tAnimAimOffsets CWeaponInfo::ms_aWeaponAimOffsets[21];

char *CWeaponInfo::ms_aWeaponNames[] = {
    "UNARMED",      "BRASSKNUCKLE", "GOLFCLUB",    "NIGHTSTICK",     "KNIFE",       "BASEBALLBAT",
    "SHOVEL",       "POOLCUE",      "KATANA",      "CHAINSAW",       "DILDO1",      "DILDO2",
    "VIBE1",        "VIBE2",        "FLOWERS",     "CANE",           "GRENADE",     "TEARGAS",
    "MOLOTOV",      "ROCKET",       "ROCKET_HS",   "FREEFALL_BOMB",  "PISTOL",      "PISTOL_SILENCED",
    "DESERT_EAGLE", "SHOTGUN",      "SAWNOFF",     "SPAS12",         "MICRO_UZI",   "MP5",
    "AK47",         "M4",           "TEC9",        "COUNTRYRIFLE",   "SNIPERRIFLE", "RLAUNCHER",
    "RLAUNCHER_HS", "FTHROWER",     "MINIGUN",     "SATCHEL_CHARGE", "DETONATOR",   "SPRAYCAN",
    "EXTINGUISHER", "CAMERA",       "NIGHTVISION", "INFRARED",       "PARACHUTE",   "",
    "ARMOUR",
};

void CWeaponInfo::Shutdown()
{
}

CWeaponInfo *CWeaponInfo::GetWeaponInfo(eWeaponType WeaponType, int8 nSkillLevel)
{
    // the skill levels' entries follow the standard ones: poor, pro and special for the 11 weapons from the pistol
    int16 WeaponTypeSlot = WEAPONTYPE_LAST_WEAPONTYPE;

    switch ((uint8)nSkillLevel)
    {
    case WEAPONSKILL_POOR:
        WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL;
        break;
    case WEAPONSKILL_STD:
        WeaponTypeSlot = WeaponType;
        break;
    case WEAPONSKILL_PRO:
        WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + NUM_WEAPON_TYPES_WITH_SKILL;
        break;
    case WEAPONSKILL_SPECIAL:
        WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + 2 * NUM_WEAPON_TYPES_WITH_SKILL;
        break;
    }

    return &aWeaponInfo[WeaponTypeSlot];
}

// The PC 1.0 build's form (#2425), with the same code on Android: the switch has no default (the range test leaves no
// weapon unhandled) and its country rifle case is dead. The original's rows fit it: the test on 145, nWeaponIndex
// declared on 148, the M4 test on 149 and the end on 168
int32 CWeaponInfo::GetSkillStatIndex(eWeaponType WeaponType)
{
    if (WeaponType < WEAPONTYPE_PISTOL || WeaponType > WEAPONTYPE_TEC9)
        return -1;

    int32 nWeaponIndex;
    if (WeaponType > WEAPONTYPE_M4)
    {
        // weapons that share another's skill stat
        switch (WeaponType)
        {
        case WEAPONTYPE_TEC9:
            nWeaponIndex = WEAPONTYPE_MICRO_UZI - WEAPONTYPE_PISTOL;
            break;
        case WEAPONTYPE_COUNTRYRIFLE:
            nWeaponIndex = WEAPONTYPE_SNIPERRIFLE - WEAPONTYPE_PISTOL;
            break;
        }
    }
    else
    {
        nWeaponIndex = WeaponType - WEAPONTYPE_PISTOL;
    }

    return nWeaponIndex + WEAPONTYPE_PISTOL_SKILL;
}

eWeaponType CWeaponInfo::FindWeaponType(const char *pString)
{
    for (int32 i = 0; i <= WEAPONTYPE_ARMOUR; i++)
    {
        if (!strcasecmp(pString, ms_aWeaponNames[i]))
            return (eWeaponType)i;
    }

    return WEAPONTYPE_UNARMED;
}

static TweakFloat HEAD_RANGE_MULT = 0.04f;

float CWeaponInfo::GetTargetHeadRange()
{
    return m_fWeaponRange * HEAD_RANGE_MULT * (m_SkillLevel + 2);
}

int32 CWeaponInfo::GetWeaponReloadTime()
{
    if (IsWeaponFlagSet(WEAPONINFO_RELOAD))
        return IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) ? 2000 : 1000;
    else if (IsWeaponFlagSet(WEAPONINFO_LONG_RELOAD))
        return 1000;
    else
    {
        int32 nMaxReloadSampleTime = 400;
        if (GetReloadSampleTimeA(false) + 100 > nMaxReloadSampleTime)
            nMaxReloadSampleTime = GetReloadSampleTimeA(false) + 100;
        else if (GetReloadSampleTimeA(true) + 100 > nMaxReloadSampleTime)
            nMaxReloadSampleTime = GetReloadSampleTimeA(true) + 100;
        else if (GetReloadSampleTimeB(false) + 100 > nMaxReloadSampleTime)
            nMaxReloadSampleTime = GetReloadSampleTimeB(false) + 100;
        else if (GetReloadSampleTimeB(true) + 100 > nMaxReloadSampleTime)
            nMaxReloadSampleTime = GetReloadSampleTimeB(true) + 100;

        return nMaxReloadSampleTime;
    }
}
