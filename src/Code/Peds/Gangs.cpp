#include "Gangs.h"
#include "PopCycle.h"
#include "population.h"
#include "../Control/carctrl.h"
#include "../Renderer/Streaming.h"

UInt8 gaGangColoursR[10] = {200, 70, 255, 0, 255, 200, 240, 0, 255, 255};
UInt8 gaGangColoursG[10] = {0, 200, 200, 0, 220, 200, 140, 200, 255, 255};
UInt8 gaGangColoursB[10] = {200, 0, 0, 200, 190, 200, 240, 255, 255, 255};

CGangInfo CGangs::Gang[10];
bool CGangs::GangAttackWithCops[10];

void CGangs::SetWillAttackPlayerWithCops(ePedType pedType, bool b)
{
    if (pedType >= PEDTYPE_GANG1 && pedType <= PEDTYPE_GANG10)
        GangAttackWithCops[pedType - PEDTYPE_GANG1] = b;
}

bool CGangs::GetWillAttackPlayerWithCops(ePedType pedType)
{
    if (pedType < PEDTYPE_GANG1 || pedType > PEDTYPE_GANG10)
        return false;
    return GangAttackWithCops[pedType - PEDTYPE_GANG1];
}

CGangInfo::CGangInfo()
{
    PedModelOverride = -1;
    FirstWeapon = WEAPONTYPE_UNARMED;
    SecondWeapon = WEAPONTYPE_UNARMED;
    ThirdWeapon = WEAPONTYPE_UNARMED;
}

CGangInfo::~CGangInfo()
{
}

void CGangs::Initialise()
{
    SetGangWeapons(0, WEAPONTYPE_PISTOL, WEAPONTYPE_MICRO_UZI, WEAPONTYPE_UNARMED);
    SetGangWeapons(1, WEAPONTYPE_PISTOL, WEAPONTYPE_UNARMED, WEAPONTYPE_UNARMED);
    SetGangWeapons(2, WEAPONTYPE_PISTOL, WEAPONTYPE_UNARMED, WEAPONTYPE_UNARMED);
    SetGangWeapons(4, WEAPONTYPE_PISTOL, WEAPONTYPE_MICRO_UZI, WEAPONTYPE_UNARMED);
    SetGangWeapons(5, WEAPONTYPE_DESERT_EAGLE, WEAPONTYPE_UNARMED, WEAPONTYPE_UNARMED);
    SetGangWeapons(6, WEAPONTYPE_PISTOL, WEAPONTYPE_AK47, WEAPONTYPE_UNARMED);
    SetGangWeapons(7, WEAPONTYPE_PISTOL, WEAPONTYPE_MICRO_UZI, WEAPONTYPE_UNARMED);
}

void CGangs::SetGangWeapons(Int16 GangIndex, Int32 FirstWeap, Int32 SecondWeap, Int32 ThirdWeap)
{
    CGangInfo *pGang = &Gang[GangIndex];
    if (FirstWeap >= 0)
        pGang->FirstWeapon = (eWeaponType)FirstWeap;
    if (SecondWeap >= 0)
        pGang->SecondWeapon = (eWeaponType)SecondWeap;
    if (ThirdWeap >= 0)
        pGang->ThirdWeapon = (eWeaponType)ThirdWeap;
}

void CGangs::SetGangPedModelOverride(Int16 GangIndex, Int8 PedModOverride)
{
    CGangInfo *pGang = &Gang[GangIndex];
    pGang->PedModelOverride = PedModOverride;
}

// A ped model of the gang's ped group that is loaded, tried in a random order (CCarCtrl's sequence), or -1. With an
// override set, the override's value isn't used: the group's first ped is returned. MI >= 0 is always true (it folds
// once GetPedGroupPed is inlined) and only shows in the branch it leaves: the if's own, with the condition's line and
// column (any test of MI that folds would do: the test itself is unconfirmed)
uint32 CGangs::ChooseGangPedModel(Int16 GangIndex)
{
    CGangInfo *pGang;
    int32 override;

    pGang = &Gang[GangIndex];
    override = pGang->PedModelOverride;

    if (override == -1)
    {
        CCarCtrl::InitSequence(CPopulation::GetNumPedsInGroup(GangIndex + POPCYCLE_TYPEGROUPS, 0));
        for (Int32 i = 0; i < CPopulation::GetNumPedsInGroup(GangIndex + POPCYCLE_TYPEGROUPS, 0); i++)
        {
            Int32 ModelInArray = CCarCtrl::FindSequenceElement(i);
            Int32 MI = CPopulation::GetPedGroupPed(GangIndex + POPCYCLE_TYPEGROUPS, ModelInArray,
                                                   CPopulation::CurrentWorldZone);
            if (MI >= 0 && CStreaming::HasModelLoaded(MI))
                return MI;
        }
        return -1;
    }
    else
    {
        return CPopulation::GetPedGroupPed(GangIndex + POPCYCLE_TYPEGROUPS, 0, CPopulation::CurrentWorldZone);
    }
}
