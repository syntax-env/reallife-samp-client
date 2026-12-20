// CPickups::CreatePickupCoorsCloseToCoors: the original adds z*z last in the Magnitude (`vadd s6, s6, s10`), which
// takes a write to memory between `Temp.z += 0.3f` and Temp2's line: the dead `Temp2 = PickUpCoors;` (DSE deletes
// it after Reassociate, so it leaves no code or line rows, as the original's lines 3763-3764 have none). Without it
// EarlyCSE forwards the `+=` store into the Magnitude's Temp.z read while Temp.x/y stay loads (the copy from
// StartCoors stores them as i32), so z*z ranks below x*x + y*y and Reassociate swaps the add; with it all three
// stay loads and the ranks tie. Any write there gives the same code (`Temp2 = Temp;` or `= StartCoors;` too): which
// one the original had is unconfirmed. Its x/y are `+=` on a copy of StartCoors (the line table puts the add and
// the store at the `+=`, the multiply at `1.5f *`); the loop's `++` column suggests a 5-character bound, maybe a
// macro.
// CPickup::Update's shapes from the binary and the line table: the tests after line 1100 use the DWARF's
// `ModelIndex` (the sign-extended model index kept in a register), the frenzy test is `weaponType >= 0 && ...`
// (unsigned compare; its `&&` at column 27), the empty-ammo slot test is the slots *other* than melee, shotgun, SMG and rifle, the
// touch-release and last-firing tests are siblings (the timer `if` at 8 tabs, not nested in `bPickedUp == true`),
// and the camera test reads the model first (`== MI_PICKUP_CAMERA && pPlayerVehicle`, MI at column 47).
// The empty `case PICKUP_IN_SHOP_OUT_OF_STOCK:` / `case PICKUP_SNAPSHOT:` labels give the type switch the original's
// case order (literal pool and block layout; docs/decompiling.md 4.1); the values are unknowable, the places are
// line-table gaps.
// GenerateNewOne's shapes come from the line table: the search condition is `!(Type != A && Type != B &&
// bPingOutOfPlayer == false)` (its first `&&` sits at column 46 behind `if (!(`, the bPingOutOfPlayer test at the
// condition's column 6), and the timeouts are separate braced `if`s (an `if (` at 719:6, statements 4 lines apart),
// not a switch: a switch or an `||` condition lets SimplifyCFG sink the adds / test bPingOutOfPlayer first.
#include "pickups.h"
#include "cheat.h"
#include "darkel.h"
#include "gamelogic.h"
#include "garages.h"
#include "script.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Core/Camera.h"
#include "../Maths/Vector2D.h"
#include "../Core/Clock.h"
#include "../Core/Debug.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Event/Events.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/hud.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/font.h"
#include "../Renderer/specialfx.h"
#include "../Task/TaskJumpFall.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/explosion.h"
#include "../Weapons/Weapon.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed):
#define PICKUP_UPDATE_BATCHES 32  // Update goes through the pickups a 32nd per frame...
#define PICKUP_COLLECT_BATCHES 6  // ...and the collision checks a 6th per frame
#define PICKUP_REGEN_TIME_TIMEOUT_MS 20000  // a PICKUP_ONCE_TIMEOUT pickup disappears after this
#define PICKUP_REGEN_TIME_TIMEOUT_SLOW_MS 120000  // a PICKUP_ONCE_TIMEOUT_SLOW one after this
#define PICKUP_REGEN_TIME_MONEY_MS 30000  // a PICKUP_MONEY one after this
#define PICKUP_REGEN_TIME_ON_STREET_MS 30000  // a PICKUP_ON_STREET pickup comes back after this
#define PICKUP_REGEN_TIME_ON_STREET_SLOW_MS 360000  // a PICKUP_ON_STREET_SLOW one after this...
#define PICKUP_REGEN_TIME_BRIBE_MS 300000  // ...or this for a bribe
#define MINE_ARM_TIME_MS 1500  // a new mine's RegenerationTime
#define MINE_ARMED_TIMEOUT_MS 10000  // the RegenerationTime a mine gets when it arms
#define PICKUP_SAME_PLACE_DIST 5.5f  // a pickup this close with the same model is the same one
#define PICKUP_GROUND_PROBE_HEIGHT 5.0f  // the ground under a pickup is looked for from this high above it
#define PICKUP_HEIGHT_ABOVE_GROUND 0.6f  // and the pickup put this high above it
#define WEAPON_PICKUP_FIRING_DELAY_MS 1500  // no weapon pickups this soon after the player fired
#define ASSET_REVENUE_ACCRUE_DIST 10.0f  // an asset's revenue only grows with the player further than this
#define ASSET_REVENUE_DAY_MS 1440000.0f  // MoneyPerDay accrues over this many ms
#define ASSET_REVENUE_MIN_VALUE 10.0f  // less revenue than this can't be collected
#define PICKUP_MESSAGE_DIST 14.0f  // a pickup's message shows within this distance of the camera
#define COLLECTABLE_GLOW_DIST 14.0f  // a collectable glows within this distance
#define MINE_GLOW_DIST 20.0f  // a mine glows within this distance
#define PICKUP_SCATTER_RADIUS 1.5f  // dropped money and weapons land this far from the ped
#define ADRENALINE_TIME_MS 20000  // how long the adrenaline pickup lasts
#define COLLECTABLE_SCORE 100  // the score for a collectable...
#define ALL_COLLECTABLES_SCORE 100000  // ...and for the last of them
#define COLLECTABLE_MESSAGE_TIME_MS 5000  // how long the collectables' messages show

typedef struct
{
    uint8 r;
    uint8 g;
    uint8 b;
    float scale;
} WeaponPickupDisplay;

CPickup CPickups::aPickUps[NUMPICKUPS];
CPickupMessage CPickups::aMessages[NUMPICKUPMESSAGES];
UInt16 CPickups::NumMessages;
Int32 CPickups::aPickUpsCollected[NUMCOLLECTEDPICKUPS];
UInt16 CPickups::CollectedPickUpIndex;
bool CPickups::bPickUpcamActivated;
CEntity *CPickups::pPlayerVehicle;
CVector CPickups::StaticCamCoors;
UInt32 CPickups::StaticCamStartTime;
Int32 CPickups::PlayerOnWeaponPickup;
uint8 CPickups::DisplayHelpMessage = 10;
extern "C" Int32 CollectPickupBuffer;
Int32 CollectPickupBuffer;

extern "C" UInt16 AmmoForWeapon_OnStreet[47];
UInt16 AmmoForWeapon_OnStreet[47] = {0,  1,  1,  1, 1, 1,   1,   1,  1,  1,   1,   1,  1,  1,  1,  1,
                                     8,  8,  8,  8, 4, 4,   30,  10, 10, 15,  10,  10, 60, 60, 80, 80,
                                     60, 20, 10, 4, 3, 100, 500, 5,  1,  500, 500, 36, 0,  0,  1};

static WeaponPickupDisplay aWeaponDisplay[54] = {
    {128, 128, 128, 1.0f}, {128, 128, 128, 1.0f}, {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},
    {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},
    {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},
    {97, 97, 97, 1.0f},    {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},
    {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},   {149, 194, 24, 1.0f},  {149, 194, 24, 1.0f},  {149, 194, 24, 1.0f},
    {45, 155, 90, 1.0f},   {45, 155, 90, 1.0f},   {45, 155, 90, 1.0f},   {255, 227, 79, 1.0f},  {255, 227, 79, 1.0f},
    {254, 137, 0, 1.0f},   {254, 137, 0, 1.0f},   {255, 227, 79, 1.0f},  {249, 131, 215, 1.0f}, {249, 131, 215, 1.0f},
    {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},
    {164, 40, 178, 1.0f},  {97, 194, 247, 1.0f},  {69, 69, 69, 1.0f},    {69, 69, 69, 1.0f},    {69, 69, 69, 1.0f},
    {69, 69, 69, 1.0f},    {69, 69, 69, 1.0f},    {255, 100, 100, 1.0f}, {128, 255, 128, 1.0f}, {100, 100, 255, 1.0f},
    {255, 255, 100, 1.0f}, {255, 100, 100, 1.0f}, {54, 104, 44, 1.0f},   {54, 104, 44, 1.0f}};

void CPickups::Init()
{
    Int32 C;
    NumMessages = 0;
    for (C = 0; C < NUMPICKUPS; C++)
    {
        aPickUps[C].Type = CPickup::PICKUP_NONE;
        aPickUps[C].ReferenceIndex = 1;
        aPickUps[C].pObject = NULL;
    }

    for (C = 0; C < NUMCOLLECTEDPICKUPS; C++)
    {
        aPickUpsCollected[C] = 0;
    }
    CollectedPickUpIndex = 0;

    DisplayHelpMessage = 10;
}

void CPickups::ReInit()
{
    Int32 C;

    NumMessages = 0;
    for (C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != CPickup::PICKUP_NONE)
            aPickUps[C].Remove();
    }

    Init();
}

void CPickups::Update()
{
    Int32 Batch, Index;

    Batch = CTimer::m_FrameCounter % PICKUP_UPDATE_BATCHES;
    for (Index = Batch * NUMPICKUPS / PICKUP_UPDATE_BATCHES; Index < (Batch + 1) * NUMPICKUPS / PICKUP_UPDATE_BATCHES;
         Index++)
    {
        if (aPickUps[Index].Type != CPickup::PICKUP_NONE)
        {
            if (aPickUps[Index].IsPickUpCloseEnoughForObjects())
            {
                aPickUps[Index].bIsPickupNearby = true;
                if (aPickUps[Index].State == CPickup::PUSTATE_ON && !aPickUps[Index].pObject)
                {
                    aPickUps[Index].GiveUsAPickUpObject(&aPickUps[Index].pObject, -1);
                    if (aPickUps[Index].pObject)
                        CWorld::Add(aPickUps[Index].pObject);
                }
            }
            else
            {
                aPickUps[Index].bIsPickupNearby = false;
                if (aPickUps[Index].pObject)
                    aPickUps[Index].GetRidOfObjects();
            }
        }
    }

    if (CPad::GetPad(0)->CollectPickupJustDown())
        CollectPickupBuffer = 6;
    else
        CollectPickupBuffer = MAX(CollectPickupBuffer - 1, 0);

    if (PlayerOnWeaponPickup)
        PlayerOnWeaponPickup = MAX(PlayerOnWeaponPickup - 1, 0);

    if (CPad::GetPad(0)->GetTarget(false) == true)
        CollectPickupBuffer = 0;

    bool bPlayer1CanPickUp = false, bPlayer0CanPickUp;
    bPlayer0CanPickUp = CWorld::Players[0].pPed->PedCanPickUpPickUp();
    if (CWorld::Players[1].pPed)
        bPlayer1CanPickUp = CWorld::Players[1].pPed->PedCanPickUpPickUp();

    Batch = CTimer::m_FrameCounter % PICKUP_COLLECT_BATCHES;
    for (Index = Batch * NUMPICKUPS / PICKUP_COLLECT_BATCHES; Index < (Batch + 1) * NUMPICKUPS / PICKUP_COLLECT_BATCHES;
         Index++)
    {
        if (aPickUps[Index].Type != CPickup::PICKUP_NONE && aPickUps[Index].bIsPickupNearby)
        {
            if (bPlayer0CanPickUp == true &&
                aPickUps[Index].Update(FindPlayerPed(-1), FindPlayerVehicle(-1, false), CWorld::PlayerInFocus) == true)
            {
                AddToCollectedPickupsArray(Index);
            }
            else if (bPlayer1CanPickUp == true && aPickUps[Index].Type != CPickup::PICKUP_NONE &&
                     aPickUps[Index].bIsPickupNearby)
            {
                if (aPickUps[Index].Update(FindPlayerPed(1), FindPlayerVehicle(1, false), 1) == true)
                    AddToCollectedPickupsArray(Index);
            }
        }
    }
}

Int32 CPickups::GenerateNewOne(CVector Coors, UInt32 ModelIndex, UInt8 Type, UInt32 ArgMonetaryValue,
                               UInt32 ArgMoneyPerDay, bool bPingOutOfPlayer, char *pString)
{
    Int32 FreeSlot;
    bool bFoundFreeSlot = false;

    if (!(Type != CPickup::PICKUP_NAUTICAL_MINE_INACTIVE && Type != CPickup::PICKUP_FLOATINGPACKAGE &&
          bPingOutOfPlayer == false))
    {
        FreeSlot = NUMPICKUPS - 1;
        while (FreeSlot >= 0 && aPickUps[FreeSlot].Type != CPickup::PICKUP_NONE)
            FreeSlot--;
        if (FreeSlot >= 0)
            bFoundFreeSlot = true;
    }

    if (!bFoundFreeSlot)
    {
        FreeSlot = 0;
        while (FreeSlot < NUMPICKUPS && aPickUps[FreeSlot].Type != CPickup::PICKUP_NONE)
            FreeSlot++;
        if (FreeSlot < NUMPICKUPS)
            bFoundFreeSlot = true;
    }

    if (!bFoundFreeSlot)
    {
        FreeSlot = 0;
        while (FreeSlot < NUMPICKUPS && aPickUps[FreeSlot].Type != CPickup::PICKUP_MONEY)
            FreeSlot++;

        if (FreeSlot >= NUMPICKUPS)
        {
            FreeSlot = 0;
            while (FreeSlot < NUMPICKUPS && aPickUps[FreeSlot].Type != CPickup::PICKUP_ONCE_TIMEOUT &&
                   aPickUps[FreeSlot].Type != CPickup::PICKUP_ONCE_TIMEOUT_SLOW)
                FreeSlot++;
        }

        if (FreeSlot < NUMPICKUPS)
            aPickUps[FreeSlot].GetRidOfObjects();
    }

    if (FreeSlot >= NUMPICKUPS)
        return -1;

    aPickUps[FreeSlot].Type = Type;
    aPickUps[FreeSlot].State = CPickup::PUSTATE_ON;
    aPickUps[FreeSlot].MonetaryValue = ArgMonetaryValue;
    aPickUps[FreeSlot].MoneyPerDay = ArgMoneyPerDay;
    aPickUps[FreeSlot].CurrentValue = 0.0f;
    aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds();
    aPickUps[FreeSlot].bHelpMessageDisplayed = false;
    aPickUps[FreeSlot].bNoAmmo = bPingOutOfPlayer;

    if (Type == CPickup::PICKUP_ONCE_TIMEOUT)
    {
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + PICKUP_REGEN_TIME_TIMEOUT_MS;
    }
    if (Type == CPickup::PICKUP_ONCE_TIMEOUT_SLOW)
    {
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + PICKUP_REGEN_TIME_TIMEOUT_SLOW_MS;
    }
    if (Type == CPickup::PICKUP_MONEY)
    {
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + PICKUP_REGEN_TIME_MONEY_MS;
    }
    if (Type == CPickup::PICKUP_MINE_INACTIVE || Type == CPickup::PICKUP_MINE_ARMED)
    {
        aPickUps[FreeSlot].Type = CPickup::PICKUP_MINE_INACTIVE;
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + MINE_ARM_TIME_MS;
    }

    if (Type == CPickup::PICKUP_NAUTICAL_MINE_INACTIVE || Type == CPickup::PICKUP_NAUTICAL_MINE_ARMED)
    {
        aPickUps[FreeSlot].Type = CPickup::PICKUP_NAUTICAL_MINE_INACTIVE;
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + MINE_ARM_TIME_MS;
    }

    aPickUps[FreeSlot].MI = ModelIndex;

    aPickUps[FreeSlot].TextIndex = CPickup::FindTextIndexForString(pString);

    aPickUps[FreeSlot].SetCoors(Coors);

    aPickUps[FreeSlot].bIsPickupNearby = aPickUps[FreeSlot].IsPickUpCloseEnoughForObjects();
    aPickUps[FreeSlot].pObject = NULL;

    if (aPickUps[FreeSlot].bIsPickupNearby)
    {
        aPickUps[FreeSlot].GiveUsAPickUpObject(&aPickUps[FreeSlot].pObject, -1);
        if (aPickUps[FreeSlot].pObject)
            CWorld::Add(aPickUps[FreeSlot].pObject);
    }

    return GetNewUniquePickupIndex(FreeSlot);
}

Int32 CPickups::GenerateNewOne_WeaponType(CVector Coors, eWeaponType WeaponType, UInt8 Type, UInt32 Value,
                                          bool bPingOutOfPlayer, char *pString)
{
    return GenerateNewOne(Coors, ModelForWeapon(WeaponType), Type, Value, 0, bPingOutOfPlayer, pString);
}

bool CPickups::TryToMerge_WeaponType(CVector Coors, eWeaponType WeaponType, UInt8 Type, UInt32 Value,
                                     bool bPingOutOfPlayer)
{
    Int32 MI = ModelForWeapon(WeaponType);
    Int32 C;

    for (C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type == Type && aPickUps[C].MI == MI)
        {
            if ((aPickUps[C].GetCoors() - Coors).Magnitude() < PICKUP_SAME_PLACE_DIST)
            {
                aPickUps[C].MonetaryValue += Value;
                return true;
            }
        }
    }
    return false;
}

Int32 CPickups::ModelForWeapon(eWeaponType WeaponType)
{
    return CWeaponInfo::GetWeaponInfo(WeaponType, WEAPONSKILL_STD)->GetModelId();
}

eWeaponType CPickups::WeaponForModel(Int32 MI)
{
    if (MI == MI_PICKUP_BODYARMOUR)
        return WEAPONTYPE_ARMOUR;
    if (MI == MI_PICKUP_HEALTH)
        return WEAPONTYPE_LAST_WEAPONTYPE;
    if (MI == MI_PICKUP_ADRENALINE)
        return WEAPONTYPE_ARMOUR;
    CBaseModelInfo *pModelInfo;
    if (MI != -1)
    {
        if (MI == MODEL_JETPACK)
            return WEAPONTYPE_LAST_WEAPONTYPE;

        pModelInfo = CModelInfo::GetModelInfo(MI);
        if (pModelInfo->GetModelType() == MI_TYPE_WEAPON)
            return (eWeaponType)((CWeaponModelInfo *)pModelInfo)->GetWeaponInfo();
    }
    return WEAPONTYPE_UNARMED;
}

bool CPickups::IsPickUpPickedUp(Int32 PickUpNum)
{
    UInt32 loop;
    for (loop = 0; loop < NUMCOLLECTEDPICKUPS; loop++)
    {
        if (aPickUpsCollected[loop] == PickUpNum)
        {
            aPickUpsCollected[loop] = 0;
            return true;
        }
    }
    return false;
}

void CPickups::RemovePickUp(Int32 PickUpNum)
{
    Int32 ActualIndex = GetActualPickupIndex(PickUpNum);
    if (ActualIndex == -1)
        return;
    aPickUps[ActualIndex].Remove();
}

void CPickups::UpdateMoneyPerDay(Int32 PickUpNum, UInt16 NewVal)
{
    Int32 ActualIndex = GetActualPickupIndex(PickUpNum);
    if (ActualIndex == -1)
        return;
    aPickUps[ActualIndex].MoneyPerDay = NewVal;
}

void CPickups::DetonateMinesHitByGunShot(CVector *pStart, CVector *pEnd)
{
    Int32 Index;
    for (Index = 0; Index < NUMPICKUPS; Index++)
    {
        if (aPickUps[Index].Type == CPickup::PICKUP_NAUTICAL_MINE_ARMED)
            aPickUps[Index].ProcessGunShot(pStart, pEnd);
    }
}

void ModifyStringLabelForControlSetting(char *pTextLabel)
{
    Int32 Length = strlen(pTextLabel);

    if (Length >= 3 && pTextLabel[Length - 2] == '_')
        pTextLabel[Length - 1] = 'L';
}

bool CPickup::Update(CPlayerPed *pPlayerPed, CVehicle *pPlayerVehicle, Int32 PlayerNum)
{
    float DistanceSqr, TempZ;
    bool bMineExplodes;
    CVehicle *pVeh;
    Int32 i;
    bool ReturnValue = false;

    if (pObject)
        pObject->SetPosition(GetCoors());

    if (Type == PICKUP_ASSET_REVENUE)
    {
        UInt32 TimeExpired = CTimer::GetTimeInMilliseconds() - RegenerationTime;
        RegenerationTime = CTimer::GetTimeInMilliseconds();

        if ((FindPlayerCoors(-1) - GetCoors()).Magnitude() > ASSET_REVENUE_ACCRUE_DIST)
            CurrentValue += (MoneyPerDay * TimeExpired) / ASSET_REVENUE_DAY_MS;

        CurrentValue = CMaths::Min(CurrentValue, MonetaryValue);
        if (pObject)
        {
            if (CurrentValue < ASSET_REVENUE_MIN_VALUE)
                pObject->ObjectMessageAmount = 0;
            else
                pObject->ObjectMessageAmount = CurrentValue / 5.0f;
        }
    }

    if (State == PUSTATE_ON)
    {
        if (pObject == NULL)
        {
            GiveUsAPickUpObject(&pObject, -1);
            if (pObject)
                CWorld::Add(pObject);
        }

        if (pObject)
        {
            uint32 ModelIndex = pObject->GetModelIndex();

            if (Type >= PICKUP_MINE_INACTIVE && Type <= PICKUP_FLOATINGPACKAGE_FLOATING)
            {
                switch (Type)
                {
                case PICKUP_MINE_INACTIVE:
                    if (pPlayerVehicle &&
                        !pPlayerVehicle->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y,
                                                                 pObject->GetPosition().z, 2.0f))
                    {
                        Type = PICKUP_MINE_ARMED;
                        RegenerationTime = CTimer::GetTimeInMilliseconds() + MINE_ARMED_TIMEOUT_MS;
                    }
                    break;
                case PICKUP_NAUTICAL_MINE_ARMED:
                    if (CWaterLevel::GetWaterLevel(
                            pObject->GetMatrix().GetTranslate().x, pObject->GetMatrix().GetTranslate().y,
                            pObject->GetMatrix().GetTranslate().z + PICKUP_GROUND_PROBE_HEIGHT, &TempZ, true, NULL))
                        pObject->GetMatrix().GetTranslate().z = TempZ + PICKUP_HEIGHT_ABOVE_GROUND;

                    pObject->UpdateRwMatrix();
                    pObject->UpdateRwFrame();
                case PICKUP_MINE_ARMED:
                {
                    bMineExplodes = CTimer::GetTimeInMilliseconds() > RegenerationTime;

                    CVehiclePool &VehiclePool = CPools::GetVehiclePool();

                    i = VehiclePool.GetSize();
                    while (i--)
                    {
                        pVeh = VehiclePool.GetSlot(i);
                        if (pVeh)
                            bMineExplodes |= pVeh->IsSphereTouchingVehicle(
                                pObject->GetPosition().x, pObject->GetPosition().y, pObject->GetPosition().z, 1.5f);
                    }

                    if (bMineExplodes)
                    {
                        CExplosion::AddExplosion(NULL, NULL, EXP_TYPE_MINE, pObject->GetPosition(), 0, true, -1.0f,
                                                 false);
                        Remove();
                    }
                    break;
                }
                case PICKUP_NAUTICAL_MINE_INACTIVE:
                {
                    if (CWaterLevel::GetWaterLevel(
                            pObject->GetMatrix().GetTranslate().x, pObject->GetMatrix().GetTranslate().y,
                            pObject->GetMatrix().GetTranslate().z + PICKUP_GROUND_PROBE_HEIGHT, &TempZ, true, NULL))
                        pObject->GetMatrix().GetTranslate().z = TempZ + PICKUP_HEIGHT_ABOVE_GROUND;

                    pObject->UpdateRwMatrix();
                    pObject->UpdateRwFrame();

                    CVehiclePool &VehiclePool2 = CPools::GetVehiclePool();
                    bool bTouchingSomeOne = false;
                    i = VehiclePool2.GetSize();
                    while (i--)
                    {
                        pVeh = VehiclePool2.GetSlot(i);
                        if (pVeh)
                            bTouchingSomeOne |= pVeh->IsSphereTouchingVehicle(
                                pObject->GetPosition().x, pObject->GetPosition().y, pObject->GetPosition().z, 2.0f);
                    }

                    if (!bTouchingSomeOne)
                    {
                        Type = PICKUP_NAUTICAL_MINE_ARMED;
                        RegenerationTime = CTimer::GetTimeInMilliseconds() + MINE_ARMED_TIMEOUT_MS;
                    }
                    break;
                }
                case PICKUP_FLOATINGPACKAGE:
                    pObject->m_vecMoveSpeed.z -= CTimer::GetTimeStep() * 0.01f;
                    pObject->SetPosition(pObject->GetPosition() + pObject->m_vecMoveSpeed * CTimer::GetTimeStep());
                    pObject->UpdateRwMatrix();
                    pObject->UpdateRwFrame();

                    if (CWaterLevel::GetWaterLevel(pObject->GetMatrix().GetTranslate().x,
                                                   pObject->GetMatrix().GetTranslate().y,
                                                   pObject->GetMatrix().GetTranslate().z + PICKUP_GROUND_PROBE_HEIGHT,
                                                   &TempZ, true, NULL) == true)
                    {
                        if (TempZ >= pObject->GetMatrix().GetTranslate().z)
                            Type = PICKUP_FLOATINGPACKAGE_FLOATING;
                    }
                    break;
                case PICKUP_FLOATINGPACKAGE_FLOATING:
                    if (CWaterLevel::GetWaterLevel(pObject->GetMatrix().GetTranslate().x,
                                                   pObject->GetMatrix().GetTranslate().y,
                                                   pObject->GetMatrix().GetTranslate().z + PICKUP_GROUND_PROBE_HEIGHT,
                                                   &TempZ, true, NULL) == true)
                        pObject->GetMatrix().GetTranslate().z = TempZ;

                    pObject->UpdateRwMatrix();
                    pObject->UpdateRwFrame();

                    if (pPlayerVehicle &&
                        pPlayerVehicle->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y,
                                                                pObject->GetPosition().z, 2.0f) == true)
                    {
                        Remove();
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_DRUGS, 0.0f, 1.0f);
                        ReturnValue = true;
                    }
                    break;
                }
            }
            else
            {
                bool bPickedUp = false;

                if (ModelIndex == MI_PICKUP_BRIBE)
                {
                    if (pPlayerVehicle)
                    {
                        if (pPlayerVehicle->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y,
                                                                    pObject->GetPosition().z, 2.0f))
                            bPickedUp = true;
                    }
                    else
                    {
                        if (ABS(pPlayerPed->GetPosition().z - pObject->GetPosition().z) < 2.0f &&
                            (pPlayerPed->GetPosition().x - pObject->GetPosition().x) *
                                        (pPlayerPed->GetPosition().x - pObject->GetPosition().x) +
                                    (pPlayerPed->GetPosition().y - pObject->GetPosition().y) *
                                        (pPlayerPed->GetPosition().y - pObject->GetPosition().y) <
                                1.8f)
                            bPickedUp = true;
                    }
                }
                else if (ModelIndex == MI_PICKUP_CAMERA)
                {
                    bPickedUp = false;
                }
                else if ((ModelIndex == MI_PICKUP_SAVEGAME || ModelIndex == MI_PICKUP_2P_KILLFRENZY ||
                          ModelIndex == MI_PICKUP_2P_COOP) &&
                         (!pPlayerPed->CanPlayerStartMission() || pPlayerVehicle))
                {
                    bPickedUp = false;
                }
                else
                {
                    if (pPlayerVehicle == NULL && pPlayerPed->IsAlive() == true)
                    {
                        if (ABS(pPlayerPed->GetPosition().z - pObject->GetPosition().z) < 2.0f)
                            if ((pPlayerPed->GetPosition().x - pObject->GetPosition().x) *
                                        (pPlayerPed->GetPosition().x - pObject->GetPosition().x) +
                                    (pPlayerPed->GetPosition().y - pObject->GetPosition().y) *
                                        (pPlayerPed->GetPosition().y - pObject->GetPosition().y) <
                                1.8f)
                                bPickedUp = true;
                    }
                }

                if (pObject->m_nObjectFlags.bDoPreRenderButDontRender)
                    bPickedUp = false;

                if (pPlayerPed->GetPadFromPlayer() && pPlayerPed->GetPadFromPlayer()->IsDisabled() &&
                    ModelIndex == MODEL_JETPACK)
                    bPickedUp = false;

                if (bPickedUp)
                {
                    if (Type != PICKUP_COLLECTABLE1 && Type != PICKUP_MONEY && Type != PICKUP_MINE_INACTIVE &&
                        Type != PICKUP_MINE_ARMED && Type != PICKUP_NAUTICAL_MINE_INACTIVE &&
                        Type != PICKUP_FLOATINGPACKAGE && Type != PICKUP_FLOATINGPACKAGE_FLOATING &&
                        Type != PICKUP_ASSET_REVENUE && Type != PICKUP_PROPERTY_LOCKED &&
                        Type != PICKUP_PROPERTY_FORSALE && Type != PICKUP_MONEY_DOESNTDISAPPEAR)
                    {
                        eWeaponType weaponType = CPickups::WeaponForModel(ModelIndex);

                        if (weaponType >= 0 && weaponType < WEAPONTYPE_LAST_WEAPONTYPE &&
                            CDarkel::FrenzyOnGoing() == true)
                        {
                            bHelpMessageDisplayed = false;
                            bPickedUp = false;
                        }
                        else if (weaponType > WEAPONTYPE_UNARMED && weaponType < WEAPONTYPE_LAST_WEAPONTYPE)
                        {
                            Int32 Slot = CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->m_nWeaponSlot;
                            Int32 PlayersWeaponInSlot = pPlayerPed->m_WeaponSlots[Slot].m_eWeaponType;

                            if (PlayersWeaponInSlot != weaponType)
                            {
                                if (CStreaming::HasModelLoaded(ModelIndex) != true)
                                {
                                    bPickedUp = false;
                                }
                                else if (PlayersWeaponInSlot == WEAPONTYPE_UNARMED ||
                                         (pPlayerPed->m_WeaponSlots[Slot].m_nAmmoTotal == 0 &&
                                          Slot != WEAPONSLOT_TYPE_MELEE && Slot != WEAPONSLOT_TYPE_SHOTGUN &&
                                          Slot != WEAPONSLOT_TYPE_SMG && Slot != WEAPONSLOT_TYPE_RIFLE))
                                {
                                    if (CTimer::GetTimeInMilliseconds() -
                                                pPlayerPed->GetPlayerData()->m_LastTimeFiring <
                                            WEAPON_PICKUP_FIRING_DELAY_MS ||
                                        !CPickups::PlayerCanPickUpThisWeaponTypeAtThisMoment(weaponType))
                                    {
                                        CPickups::PlayerOnWeaponPickup = 6;
                                        bPickedUp = false;
                                    }
                                }
                                else
                                {
                                    CPickups::PlayerOnWeaponPickup = 6;

                                    if (CWeapon::WeaponGroupSharesAmmo(Slot) &&
                                        (Type == PICKUP_ON_STREET || Type == PICKUP_ONCE ||
                                         Type == PICKUP_ONCE_TIMEOUT || Type == PICKUP_ONCE_FOR_MISSION))
                                    {
                                        ExtractAmmoFromPickup(pPlayerPed);
                                        pPlayerPed->m_WeaponSlots[Slot].Reload(NULL);
                                    }

                                    bPickedUp = CPickups::PlayerCanPickUpThisWeaponTypeAtThisMoment(weaponType);
                                    if (bPickedUp)
                                    {
                                        if (!CPad::GetPad(0)->GetTarget(false) && CPickups::DisplayHelpMessage &&
                                            !bHelpMessageDisplayed)
                                        {
                                            if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
                                                CHud::SetHelpMessage("PU_CF1", TheText.Get("PU_CF1"), false, false,
                                                                     false, 0);
                                            else
                                                CHud::SetHelpMessage("PU_HID", TheText.Get("PU_HID"), false, false,
                                                                     false, 0);

                                            if (CPickups::DisplayHelpMessage)
                                                CPickups::DisplayHelpMessage--;
                                            bHelpMessageDisplayed = true;
                                        }
                                    }

                                    CVector2D vecOut(0.0f, 0.0f);
                                    if (CollectPickupBuffer == 0)
                                        bPickedUp &= CTouchInterface::IsReleased(CTouchInterface::WIDGET_SWAP_WEAPONS,
                                                                                 &vecOut, 6);

                                    if (CTimer::GetTimeInMilliseconds() -
                                            pPlayerPed->GetPlayerData()->m_LastTimeFiring <
                                        WEAPON_PICKUP_FIRING_DELAY_MS)
                                        bPickedUp = false;
                                }
                            }
                        }
                    }
                }

                if (bPickedUp)
                {
                    if ((ModelIndex == MI_PICKUP_BODYARMOUR &&
                         pPlayerPed->m_nArmour > CWorld::Players[PlayerNum].MaxArmour - 0.2f) ||
                        (ModelIndex == MI_PICKUP_HEALTH &&
                         pPlayerPed->m_nHealth > CWorld::Players[PlayerNum].MaxHealth - 0.2f) ||
                        (ModelIndex == MI_PICKUP_BRIBE &&
                         FindPlayerPed(0)->GetPlayerWanted()->m_WantedLevel == WANTED_CLEAN) ||
                        (ModelIndex == MI_PICKUP_KILLFRENZY &&
                         (CTheScripts::IsPlayerOnAMission() || CDarkel::FrenzyOnGoing() ||
                          !CLocalisation::KillFrenzy())) ||
                        (ModelIndex == MODEL_JETPACK && pPlayerPed->GetPedIntelligence()->GetTaskJetPack()) ||
                        (Type == PICKUP_ASSET_REVENUE && CurrentValue < ASSET_REVENUE_MIN_VALUE) ||
                        (Type == PICKUP_2P && CTheScripts::IsPlayerOnAMission()))
                        bPickedUp = false;
                }

                if (bPickedUp)
                {
                    if (ModelIndex != MI_PICKUP_PROPERTY && ModelIndex != MI_PICKUP_PROPERTY_FORSALE &&
                        Type != PICKUP_2P)
                        CPad::GetPad(0)->StartShake(120, 100, 0);

                    eWeaponType weaponType = CPickups::WeaponForModel(ModelIndex);

                    switch (Type)
                    {
                    // Two empty cases (lines 1455-1464 and 1648-1659 are free): SimplifyCFG drops them and moves the last
                    // cases (PICKUP_2P, then PICKUP_PROPERTY_FORSALE) into their slots, the original's case order.
                    case PICKUP_IN_SHOP_OUT_OF_STOCK:
                        break;
                    case PICKUP_ON_STREET:
                    case PICKUP_ON_STREET_SLOW:
                        if (!CPickups::GivePlayerGoodiesWithPickUpMI(pObject->GetModelIndex(), PlayerNum))
                        {
                            if (pPlayerPed->DoesPlayerWantNewWeapon(weaponType, false) != true)
                                break;

                            if (weaponType != WEAPONTYPE_UNARMED)
                            {
                                if (MonetaryValue != 0)
                                {
                                    pPlayerPed->GiveDelayedWeapon(weaponType, MonetaryValue);

                                    if (pPlayerPed->GetPlayerData()->m_nChosenWeapon ==
                                        pPlayerPed->GetWeaponSlot(WEAPONTYPE_UNARMED))
                                        pPlayerPed->GetPlayerData()->m_nChosenWeapon =
                                            pPlayerPed->GetWeaponSlot(weaponType);
                                }
                                else
                                {
                                    if (!bNoAmmo)
                                        pPlayerPed->GiveDelayedWeapon(weaponType, AmmoForWeapon_OnStreet[weaponType]);
                                    else
                                        pPlayerPed->GiveDelayedWeapon(weaponType, 0);

                                    if (pPlayerPed->GetPlayerData()->m_nChosenWeapon ==
                                        pPlayerPed->GetWeaponSlot(WEAPONTYPE_UNARMED))
                                        pPlayerPed->GetPlayerData()->m_nChosenWeapon =
                                            pPlayerPed->GetWeaponSlot(weaponType);
                                }

                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
                            }
                            else if (pObject->GetModelIndex() == MI_PICKUP_CAMERA && pPlayerVehicle)
                            {
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);

                                CPickups::bPickUpcamActivated = true;
                                CPickups::pPlayerVehicle = FindPlayerVehicle(-1, false);
                                CPickups::StaticCamCoors = pObject->GetPosition();
                                CPickups::StaticCamStartTime = CTimer::GetTimeInMilliseconds();
                            }
                        }

                        if (Type == PICKUP_ON_STREET)
                            RegenerationTime = CTimer::GetTimeInMilliseconds() + PICKUP_REGEN_TIME_ON_STREET_MS;
                        else if (Type == PICKUP_ON_STREET_SLOW)
                        {
                            if (pObject->GetModelIndex() == MI_PICKUP_BRIBE)
                                RegenerationTime = CTimer::GetTimeInMilliseconds() + PICKUP_REGEN_TIME_BRIBE_MS;
                            else
                                RegenerationTime =
                                    CTimer::GetTimeInMilliseconds() + PICKUP_REGEN_TIME_ON_STREET_SLOW_MS;
                        }

                        GetRidOfObjects();
                        State = PUSTATE_OFF;
                        ReturnValue = true;
                        break;
                    case PICKUP_ONCE:
                    case PICKUP_ONCE_TIMEOUT:
                    case PICKUP_ONCE_TIMEOUT_SLOW:
                    case PICKUP_ONCE_FOR_MISSION:
                        if (!CPickups::GivePlayerGoodiesWithPickUpMI(pObject->GetModelIndex(), PlayerNum))
                        {
                            if (!pPlayerPed->DoesPlayerWantNewWeapon(weaponType, false))
                            {
                                ExtractAmmoFromPickup(pPlayerPed);
                                break;
                            }

                            if (weaponType != WEAPONTYPE_UNARMED)
                            {
                                if (MonetaryValue == 0)
                                {
                                    if (bNoAmmo)
                                        pPlayerPed->GiveDelayedWeapon(weaponType, 0);
                                    else
                                        pPlayerPed->GiveDelayedWeapon(weaponType, AmmoForWeapon_OnStreet[weaponType]);
                                }
                                else
                                    pPlayerPed->GiveDelayedWeapon(weaponType, MonetaryValue);

                                if (pPlayerPed->GetPlayerData()->m_nChosenWeapon ==
                                    pPlayerPed->GetWeaponSlot(WEAPONTYPE_UNARMED))
                                    pPlayerPed->GetPlayerData()->m_nChosenWeapon =
                                        pPlayerPed->GetWeaponSlot(weaponType);
                            }

                            if (pObject->GetModelIndex() != MI_PICKUP_SAVEGAME)
                            {
                                CHud::SetHelpMessage(NULL, NULL, true, false, false, 0);
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
                            }
                        }
                        Remove();
                        ReturnValue = true;
                        break;
                    case PICKUP_MONEY:
                    case PICKUP_MONEY_DOESNTDISAPPEAR:
                        CWorld::Players[0].Score += MonetaryValue;
                        Remove();
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
                        pPlayerPed->Say(CONTEXT_GLOBAL_PICKUP_CASH, 0, 1.0f, false, false, false);
                        ReturnValue = true;
                        break;
                    // The second empty case (see above).
                    case PICKUP_SNAPSHOT:
                        break;
                    case PICKUP_ASSET_REVENUE:
                        CWorld::Players[PlayerNum].Score += CurrentValue;
                        CurrentValue = 0.0f;
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
                        break;
                    case PICKUP_PROPERTY_LOCKED:
                        if (!bHelpMessageDisplayed)
                        {
                            bHelpMessageDisplayed = true;
                            CHud::SetHelpMessage(FindStringForTextIndex(TextIndex),
                                                 TheText.Get(FindStringForTextIndex(TextIndex)), false, false, false,
                                                 0);
                        }
                        break;
                    case PICKUP_PROPERTY_FORSALE:
                    {
                        char txtLabel[8];
                        strcpy(txtLabel, FindStringForTextIndex(TextIndex));
                        ModifyStringLabelForControlSetting(txtLabel);
                        CMessages::InsertNumberInString(TheText.Get(txtLabel), MonetaryValue, 0, 0, 0, 0, 0,
                                                        gGxtString);
                        CHud::SetHelpMessage(txtLabel, gGxtString, false, false, false, 0);

                        CVector2D vecOut(0.0f, 0.0f);
                        if (CollectPickupBuffer ||
                            CTouchInterface::IsReleased(CTouchInterface::WIDGET_PURCHASE, &vecOut, 6) == true)
                        {
                            if (CTheScripts::IsPlayerOnAMission())
                            {
                                CHud::SetHelpMessage("PROP_2", TheText.Get("PROP_2"), true, false, false, 0);
                            }
                            else if (CWorld::Players[CWorld::PlayerInFocus].Score < MonetaryValue)
                            {
                                CHud::SetHelpMessage("PROP_1", TheText.Get("PROP_1"), true, false, false, 0);
                            }
                            else
                            {
                                CWorld::Players[CWorld::PlayerInFocus].Score -= MonetaryValue;
                                CHud::SetHelpMessage(NULL, NULL, true, false, false, 0);
                                Remove();
                                ReturnValue = true;
                            }
                        }
                        break;
                    }
                    case PICKUP_2P:
                        if (CPad::GetPad(1)->InputHowLongAgo() < 500)
                        {
                            CHud::m_Wants_To_Draw_Hud = true;
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
                            Remove();
                            CHud::SetHelpMessage(NULL, NULL, true, false, false, 0);
                            CGameLogic::vec2PlayerStartLocation = FindPlayerCoors(-1);
                            CGameLogic::f2PlayerStartHeading = FindPlayerPed(-1)->GetHeading();
                            ReturnValue = true;
                        }
                        else if (!bHelpMessageDisplayed)
                        {
                            bHelpMessageDisplayed = true;
                            CHud::SetHelpMessage("PU_2PLN", TheText.Get("PU_2PLN"), true, false, true, 0);
                        }
                        break;
                    }
                }
            }

            if (State == PUSTATE_ON)
            {
                if ((Type == PICKUP_ONCE_TIMEOUT || Type == PICKUP_ONCE_TIMEOUT_SLOW || Type == PICKUP_MONEY) &&
                    CTimer::GetTimeInMilliseconds() > RegenerationTime)
                    Remove();
            }
        }
    }
    else if (CTimer::GetTimeInMilliseconds() > RegenerationTime)
    {
        DistanceSqr = (FindPlayerCoors(-1).x - GetCoorsX()) * (FindPlayerCoors(-1).x - GetCoorsX()) +
                      (FindPlayerCoors(-1).y - GetCoorsY()) * (FindPlayerCoors(-1).y - GetCoorsY());

        if (DistanceSqr > 100.0f || (Type == PICKUP_IN_SHOP && DistanceSqr > 2.4f))
        {
            GiveUsAPickUpObject(&pObject, -1);
            if (pObject)
            {
                CWorld::Add(pObject);
                State = PUSTATE_ON;
            }
        }
    }

    return ReturnValue;
}

void CPickup::Remove()
{
    Int32 UniqueIndex, ActualIndex;

    ActualIndex = this - CPickups::aPickUps;
    UniqueIndex = CPickups::GetUniquePickupIndex(ActualIndex);

    CRadar::ClearBlipForEntity(BLIPTYPE_PICKUP, UniqueIndex);
    GetRidOfObjects();
    Type = PICKUP_NONE;
    State = PUSTATE_OFF;
}

void CPickup::ExtractAmmoFromPickup(CPlayerPed *pPlayerPed)
{
    eWeaponType weaponType = CPickups::WeaponForModel(pObject->GetModelIndex());
    int32 slot = CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->m_nWeaponSlot;

    if (Type != PICKUP_IN_SHOP && CWeapon::WeaponGroupSharesAmmo(slot))
    {
        if (MonetaryValue)
        {
            pPlayerPed->GrantAmmo(weaponType, MonetaryValue);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
        }
        else if (!bNoAmmo)
        {
            pPlayerPed->GrantAmmo(weaponType, AmmoForWeapon_OnStreet[weaponType]);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
        }
        MonetaryValue = 0;
        bNoAmmo = true;
    }
}

bool CPickup::IsPickUpCloseEnoughForObjects()
{
    return (TheCamera.GetPosition() - GetCoors()).Magnitude2D() < 100.0f;
}

void CPickup::GetRidOfObjects()
{
    if (pObject)
    {
        CWorld::Remove(pObject);
        delete pObject;
        pObject = NULL;
    }
}

bool CPickup::PickUpShouldBeInvisible()
{
    if (CCutsceneMgr::IsCutsceneRunning())
        return true;

    if (MI == MI_PICKUP_KILLFRENZY)
    {
        if (CTheScripts::IsPlayerOnAMission() || CDarkel::FrenzyOnGoing() || !CLocalisation::KillFrenzy())
            return true;
    }

    if (Type == PICKUP_2P && FindPlayerPed(1))
        return true;

    if (MI == MI_PICKUP_2P_KILLFRENZY && CLocalisation::GermanGame())
    {
        if ((GetCoors() - CVector(1479.0f, -1658.0f, 0.0f)).Magnitude2D() < 10.0f)
            return true;
        if ((GetCoors() - CVector(2511.0f, 1208.0f, 0.0f)).Magnitude2D() < 10.0f)
            return true;
    }

    if (TheCamera.m_WideScreenOn && Type != PICKUP_ASSET_REVENUE && MI != MODEL_FIRE_EX)
        return true;

    if (CGameLogic::IsCoopGameGoingOn() == true)
    {
        eWeaponType weaponType = CPickups::WeaponForModel(MI);
        if (CWeapon::CanBeUsedFor2Player(weaponType) != true)
            return true;
    }

    return false;
}

void CPickups::DoPickUpEffects(CEntity *pEntity)
{
    // the original's function-scope locals (its DWARF, lines 2143-2148): Coors and bDoLightEffect unused, bShine set
    // but never read (false, then true once the camera pickup is seen through the camera)
    CVector Coors;
    Int16 Index;  // into aWeaponDisplay: a weapon type, or one of the slots past the weapons for the other pickups
    float a, ca, sa;
    float Distance;
    bool bDoLightEffect = true;
    bool bShine = false;

    CPickup *pPickUp = FindPickUpForThisObject((CObject *)pEntity);

    if (pEntity->GetModelIndex() == MI_PICKUP_CAMERA)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA)
        {
            ((CObject *)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender = false;
            bShine = true;
        }
        else
        {
            ((CObject *)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender = true;

            if (CClock::GetGameClockHours() < 5 || CPostEffects::IsVisionFXActive() == true)
            {
                Int32 Colour = CGeneral::GetRandomNumberInRange(100, 150);
                float Size = (CMaths::Sin((CTimer::GetTimeInMilliseconds() & 8191) * (6.28f / 8192.0f)) + 1.7f) * 3.7f;
                // original bug: the corona's ID is the address of the local pPickUp, not of the pickup
                CCoronas::RegisterCorona((UInt32)(u_native)&pPickUp + 29, NULL, Colour, Colour * 0.7f, Colour * 0.7f,
                                         255, pEntity->GetPosition(), Size, 100.0f, CCoronas::CORONATYPE_HEADLIGHT,
                                         CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, 0,
                                         0.0f, false, 1.5f, false, 15.0f, false, false);
            }
        }
    }
    else
    {
        ((CObject *)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender = pPickUp->PickUpShouldBeInvisible();
    }

    // the line table: this test at depth 1 (2181:6) and the rest after it at depth 1 too (SizeX and the others are
    // function-scope locals in the DWARF)
    if (((CObject *)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender)
        return;

    if (pEntity->GetModelIndex() == MI_PICKUP_ADRENALINE)
    {
        Index = WEAPONTYPE_LAST_WEAPONTYPE;  // the first slot past the weapons
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_BODYARMOUR)
    {
        Index = WEAPONTYPE_ARMOUR;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_BRIBE)
    {
        Index = 0;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_INFO || pEntity->GetModelIndex() == MI_PICKUP_KILLFRENZY)
    {
        Index = 0;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_HEALTH || pEntity->GetModelIndex() == MI_PICKUP_BONUS)
    {
        Index = WEAPONTYPE_LAST_WEAPONTYPE;  // the first slot past the weapons
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_PROPERTY)
    {
        Index = 0;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_PROPERTY_FORSALE)
    {
        Index = WEAPONTYPE_LAST_WEAPONTYPE;  // the first slot past the weapons
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_REVENUE)
    {
        Index = 53;  // aWeaponDisplay's last slot
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_SAVEGAME)
    {
        Index = 0;
    }
    else if (pEntity->GetModelIndex() == MI_PICKUP_CLOTHES)
    {
        Index = WEAPONTYPE_LAST_WEAPONTYPE;  // the first slot past the weapons
    }
    else
    {
        Index = WeaponForModel(pEntity->GetModelIndex());
    }

    if (((CObject *)pEntity)->m_nObjectFlags.bPickUpCostsMoney ||
        ((CObject *)pEntity)->m_nObjectFlags.bPickUpOutOfStock || ((CObject *)pEntity)->ObjectMessage ||
        ((CObject *)pEntity)->ObjectMessageAmount)
    {
        Distance = CMaths::Sqrt((TheCamera.GetPosition().x - pEntity->GetPosition().x) *
                                    (TheCamera.GetPosition().x - pEntity->GetPosition().x) +
                                (TheCamera.GetPosition().y - pEntity->GetPosition().y) *
                                    (TheCamera.GetPosition().y - pEntity->GetPosition().y));
        if (Distance < PICKUP_MESSAGE_DIST)
        {
            if (NumMessages < NUMPICKUPMESSAGES)
            {
                RwV3d ScreenCoors, In;
                float ScaleX, ScaleY;

                In.x = pEntity->GetPosition().x;
                In.y = pEntity->GetPosition().y;
                In.z = pEntity->GetPosition().z + 0.7f;

                if (CSprite::CalcScreenCoors(In, &ScreenCoors, &ScaleX, &ScaleY, true, true) == true)
                {
                    aMessages[NumMessages].ScreenX = ScreenCoors.x;
                    aMessages[NumMessages].ScreenY = ScreenCoors.y;
                    aMessages[NumMessages].ScaleX = ScaleX;
                    aMessages[NumMessages].ScaleY = ScaleY;
                    aMessages[NumMessages].WeaponType = WeaponForModel(pEntity->GetModelIndex());
                    aMessages[NumMessages].R = aWeaponDisplay[Index].r;
                    aMessages[NumMessages].G = aWeaponDisplay[Index].g;
                    aMessages[NumMessages].B = aWeaponDisplay[Index].b;
                    aMessages[NumMessages].A = (1.0f - Distance / PICKUP_MESSAGE_DIST) * 255.0f;
                    if (((CObject *)pEntity)->m_nObjectFlags.bPickUpOutOfStock)
                    {
                        aMessages[NumMessages].bOutOfStock = true;
                    }
                    else
                    {
                        aMessages[NumMessages].bOutOfStock = false;
                    }

                    aMessages[NumMessages].MessageNumber = ((CObject *)pEntity)->ObjectMessage;
                    aMessages[NumMessages].Amount = ((CObject *)pEntity)->ObjectMessageAmount * 5;

                    if (pEntity->GetModelIndex() == MI_PICKUP_PROPERTY)
                    {
                        aMessages[NumMessages].pGxtString = TheText.Get(
                            CPickup::FindStringForTextIndex(FindPickUpForThisObject((CObject *)pEntity)->TextIndex));
                        aMessages[NumMessages].bInsertAmountInString = false;
                    }
                    else if (pEntity->GetModelIndex() == MI_PICKUP_PROPERTY_FORSALE)
                    {
                        aMessages[NumMessages].pGxtString = TheText.Get(
                            CPickup::FindStringForTextIndex(FindPickUpForThisObject((CObject *)pEntity)->TextIndex));
                        aMessages[NumMessages].bInsertAmountInString = true;
                    }
                    else
                    {
                        aMessages[NumMessages].pGxtString = NULL;
                        aMessages[NumMessages].bInsertAmountInString = false;
                    }

                    NumMessages++;
                }
            }
        }
    }

    float SizeX = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.x -
                  CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.x;
    float SizeY = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.y -
                  CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.y;
    float SizeZ = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.z -
                  CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
    float Size = MAX(SizeX, MAX(SizeY, SizeZ));

    float Scale = 1.0f;
    if (1.2f / Size >= 1.0f)
        Scale = (1.2f / Size - 1.0f) * 0.6f + 1.0f;

    if (pEntity->GetModelIndex() == MODEL_MINIGUN)
        Scale = 1.2f;

    a = (CTimer::GetTimeInMilliseconds() & 2047) * (6.26f / 2048.0f);
    ca = CMaths::Cos(a) * Scale;
    sa = Scale * CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = Scale;
}

void CPickups::DoCollectableEffects(CEntity *pEntity)
{
    CVector Coors;
    float Brightness, ColourMult, a, ca, sa;
    float DistToPlayer;

    Coors = pEntity->GetPosition();

    DistToPlayer = (TheCamera.GetPosition() - Coors).Magnitude();

    if (DistToPlayer < COLLECTABLE_GLOW_DIST)
    {
        Brightness = 0.5f + 0.5f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (UInt32)(u_native)pEntity) & 2047) *
                                               (6.28f / 2048.0f));
        ColourMult = (COLLECTABLE_GLOW_DIST - DistToPlayer) * Brightness / COLLECTABLE_GLOW_DIST;
        CShadows::StoreStaticShadow((UInt32)(u_native)pEntity, SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &Coors, 2.0f,
                                    0.0f, 0.0f, -2.0f, 0, (UInt8)(ColourMult * 255.0f), (UInt8)(ColourMult * 255.0f),
                                    (UInt8)(ColourMult * 255.0f), 4.0f, 1.0f, 40.0f, false, 0.0f);
        CCoronas::RegisterCorona((UInt32)(u_native)pEntity, NULL, (UInt8)(ColourMult * 255.0f),
                                 (UInt8)(ColourMult * 255.0f), (UInt8)(ColourMult * 255.0f), 255, Coors, 0.6f, 40.0f,
                                 CCoronas::CORONATYPE_TORUS, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                 CCoronas::LOSCHECK_OFF, 0, 0.0f, false, 1.5f, false, 15.0f, false, false);
    }

    a = (CTimer::GetTimeInMilliseconds() & 4095) * (6.26f / 4096.0f);
    ca = CMaths::Cos(a);
    sa = CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = 1.0f;
}

void CPickups::DoMoneyEffects(CEntity *pEntity)
{
    CVector Coors;
    float a, ca, sa;

    a = (CTimer::GetTimeInMilliseconds() & 2047) * (6.26f / 2048.0f);
    ca = CMaths::Cos(a);
    sa = CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = 1.0f;
}

void CPickups::DoMineEffects(CEntity *pEntity)
{
    CVector Coors;
    float Brightness, ColourMult, a, ca, sa;
    float DistToPlayer;

    Coors = pEntity->GetPosition();

    DistToPlayer = (TheCamera.GetPosition() - Coors).Magnitude();

    if (DistToPlayer < MINE_GLOW_DIST)
    {
        Brightness = 0.5f + 0.5f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (UInt32)(u_native)pEntity) & 511) *
                                               (6.28f / 512.0f));
        ColourMult = (MINE_GLOW_DIST - DistToPlayer) * Brightness / MINE_GLOW_DIST;
        CShadows::StoreStaticShadow((UInt32)(u_native)pEntity, SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &Coors, 2.0f,
                                    0.0f, 0.0f, -2.0f, 0, (UInt8)(ColourMult * 64.0f), 0, 0, 4.0f, 1.0f, 40.0f, false,
                                    0.0f);
        CCoronas::RegisterCorona((UInt32)(u_native)pEntity, NULL, (UInt8)(ColourMult * 64.0f), 0, 0, 255, Coors, 0.6f,
                                 60.0f, CCoronas::CORONATYPE_TORUS, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                 CCoronas::LOSCHECK_OFF, 0, 0.0f, false, 1.5f, false, 15.0f, false, false);
    }

    a = (CTimer::GetTimeInMilliseconds() & 1023) * (6.26f / 1024.0f);
    ca = CMaths::Cos(a);
    sa = CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = 1.0f;
}

void CPickups::RenderPickUpText()
{
    Int16 Index;
    GxtChar *StringToPrint;
    CPickupMessage *pPickUpMsg;

    if (NumMessages != 0)
    {
        pPickUpMsg = aMessages;
        for (Index = 0; Index < NumMessages; Index++, pPickUpMsg++)
        {
            if (pPickUpMsg->Amount)
            {
                sprintf(gString, "$%d", pPickUpMsg->Amount);
                AsciiToGxtChar(gString, gGxtString);
                StringToPrint = gGxtString;
            }
            else if (pPickUpMsg->pGxtString)
            {
                StringToPrint = pPickUpMsg->pGxtString;
                if (pPickUpMsg->bInsertAmountInString)
                {
                    CMessages::InsertNumberInString(StringToPrint, pPickUpMsg->Amount, 0, 0, 0, 0, 0, gGxtString);
                    StringToPrint = gGxtString;
                }
            }
            else
                continue;

            CFont::SetProportional(true);
            CFont::SetBackground(false, false);
            CFont::SetScale(MIN((float)(RsGlobal.screenWidth / 640), pPickUpMsg->ScaleY / 30.0f));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetCentreSize(RsGlobal.screenWidth);
            CFont::SetColor(CRGBA(pPickUpMsg->R, pPickUpMsg->G, pPickUpMsg->B, pPickUpMsg->A));
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::PrintString(pPickUpMsg->ScreenX, pPickUpMsg->ScreenY, StringToPrint);
        }

        NumMessages = 0;
    }
}

void CPickup::ProcessGunShot(CVector *pStart, CVector *pEnd)
{
    CColLine TempLine(*pStart, *pEnd);
    CColSphere TempSphere;

    if (pObject)
    {
        TempSphere.m_vecCentre = pObject->GetPosition();
        TempSphere.m_fRadius = 4.0f;

        if (CCollision::TestLineSphere(TempLine, TempSphere) == true)
        {
            CExplosion::AddExplosion(NULL, NULL, EXP_TYPE_MINE, pObject->GetPosition(), 0, true, -1.0f, false);
            Remove();
        }
    }
}

CPickup *CPickups::FindPickUpForThisObject(CObject *pObj)
{
    Int32 C;
    for (C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != CPickup::PICKUP_NONE && aPickUps[C].pObject == pObj)
            return &aPickUps[C];
    }
    return aPickUps;  // none: the first pickup (the callers don't check)
}

void CPickups::RemoveUnnecessaryPickups(const CVector &Centre, float Radius)
{
    Int32 Pickup;
    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        if (aPickUps[Pickup].Type == CPickup::PICKUP_MONEY || aPickUps[Pickup].Type == CPickup::PICKUP_ONCE_TIMEOUT)
        {
            if ((aPickUps[Pickup].GetCoors() - Centre).Magnitude() < Radius)
                aPickUps[Pickup].Remove();
        }
    }
}

void CPed::CreateDeadPedMoney()
{
    CVector PickUpCoors;

    if (!CLocalisation::StealFromDeadPed())
        return;

    if (GetPedType() == PEDTYPE_COP || GetPedType() == PEDTYPE_MEDIC || GetPedType() == PEDTYPE_FIRE)
        return;

    if (CharCreatedBy == MISSION_CHAR && !m_nPedFlags.bMoneyHasBeenGivenByScript)
        return;

    if (m_nPedFlags.bInVehicle)
        return;

    if (m_MoneyCarried >= 10)
    {
        PickUpCoors = GetPosition();
        CPickups::CreateSomeMoney(PickUpCoors, m_MoneyCarried);
        m_MoneyCarried = 0;
    }
}

void CPickups::CreateSomeMoney(CVector PickUpCoors, Int32 Amount)
{
    Int32 Number, i;
    bool bOnGround;

    Number = Amount / 20 + 1;
    Number = MIN(Number, 7);
    Amount /= Number;  // each pickup's share

    for (i = 0; i < Number; i++)
    {
        PickUpCoors.x += CMaths::Sin((CGeneral::GetRandomNumber() & 255) * (TWOPI / 256.0f)) * PICKUP_SCATTER_RADIUS;
        PickUpCoors.y += CMaths::Cos((CGeneral::GetRandomNumber() & 255) * (TWOPI / 256.0f)) * PICKUP_SCATTER_RADIUS;
        PickUpCoors.z =
            CWorld::FindGroundZFor3DCoord(PickUpCoors.x, PickUpCoors.y, PickUpCoors.z, &bOnGround, NULL) + 0.5f;

        if (bOnGround)
        {
            GenerateNewOne(PickUpCoors, MI_MONEY, CPickup::PICKUP_MONEY, Amount + (CGeneral::GetRandomNumber() & 3), 0,
                           false, NULL);
        }
    }
}

void CPed::CreateDeadPedWeaponPickups()
{
    Int16 WeaponIndex;
    CVector PickUpCoors, Temp, Temp2;

    if (m_nPedFlags.bInVehicle || m_nPedFlags.bDoesntDropWeaponsWhenDead)
        return;

    for (WeaponIndex = 0; WeaponIndex < PED_NUM_WEAPON_SLOTS; WeaponIndex++)
    {
        if (m_WeaponSlots[WeaponIndex].m_eWeaponType != WEAPONTYPE_UNARMED &&
            m_WeaponSlots[WeaponIndex].m_eWeaponType != WEAPONTYPE_DETONATOR &&
            (m_WeaponSlots[WeaponIndex].m_nAmmoTotal != 0 || m_WeaponSlots[WeaponIndex].IsTypeMelee() == true))
        {
            CreateDeadPedPickupCoors(&PickUpCoors.x, &PickUpCoors.y, &PickUpCoors.z);
            PickUpCoors.z += 0.3f;

            if (!CPickups::TryToMerge_WeaponType(
                    PickUpCoors, m_WeaponSlots[WeaponIndex].m_eWeaponType, CPickup::PICKUP_ONCE_TIMEOUT,
                    MIN(m_WeaponSlots[WeaponIndex].m_nAmmoTotal,
                        AmmoForWeapon_OnStreet[m_WeaponSlots[WeaponIndex].m_eWeaponType] / 2),
                    false))
            {
                if (!m_nPedFlags.bDeathPickupsPersist)
                {
                    CPickups::GenerateNewOne_WeaponType(
                        PickUpCoors, m_WeaponSlots[WeaponIndex].m_eWeaponType, CPickup::PICKUP_ONCE_TIMEOUT,
                        MIN(m_WeaponSlots[WeaponIndex].m_nAmmoTotal,
                            AmmoForWeapon_OnStreet[m_WeaponSlots[WeaponIndex].m_eWeaponType] / 2),
                        false, NULL);
                }
                else
                {
                    CPickups::GenerateNewOne_WeaponType(
                        PickUpCoors, m_WeaponSlots[WeaponIndex].m_eWeaponType, CPickup::PICKUP_ONCE_FOR_MISSION,
                        MIN(m_WeaponSlots[WeaponIndex].m_nAmmoTotal,
                            AmmoForWeapon_OnStreet[m_WeaponSlots[WeaponIndex].m_eWeaponType] / 2),
                        false, NULL);
                }
            }
        }
    }

    ClearWeapons();
}

void CPed::CreateDeadPedPickupCoors(float *pResultX, float *pResultY, float *pResultZ)
{
    CPickups::CreatePickupCoorsCloseToCoors(GetPosition().x, GetPosition().y, GetPosition().z, pResultX, pResultY,
                                            pResultZ);
}

void CPickups::CreatePickupCoorsCloseToCoors(float InX, float InY, float InZ, float *pResultX, float *pResultY,
                                             float *pResultZ)
{
    const CVector StartCoors(InX, InY, InZ);
    CVector Temp, Temp2, PickUpCoors;
    Int32 i = 0;
    float RandomAngle, Dist;
    bool bOnGround;

    for (i = 0; i < 32; i++)
    {
        PickUpCoors = StartCoors;
        RandomAngle = (CGeneral::GetRandomNumber() & 255) * (TWOPI / 256.0f);
        PickUpCoors.x += PICKUP_SCATTER_RADIUS * CMaths::Sin(RandomAngle);
        PickUpCoors.y += PICKUP_SCATTER_RADIUS * CMaths::Cos(RandomAngle);

        PickUpCoors.z = 0.5f + CWorld::FindGroundZFor3DCoord(PickUpCoors.x, PickUpCoors.y, InZ, &bOnGround, NULL);

        if (bOnGround)
        {
            Temp = StartCoors;
            Temp.z += 0.3f;

            Temp2 = PickUpCoors;
            Temp2 = Temp + (PickUpCoors - Temp) *
                               (((PickUpCoors - Temp).Magnitude() + 0.4f) / (PickUpCoors - Temp).Magnitude());

            Dist = CMaths::Sqrt((PickUpCoors.x - FindPlayerCoors(-1).x) * (PickUpCoors.x - FindPlayerCoors(-1).x) +
                                (PickUpCoors.y - FindPlayerCoors(-1).y) * (PickUpCoors.y - FindPlayerCoors(-1).y));

            if (i > 16 || Dist > 2.0f)
            {
                if (i > 16 || !TestForPickupsInBubble(PickUpCoors, 1.3f))
                {
                    if (CWorld::GetIsLineOfSightClear(Temp2, Temp, true, i < 16, false, i < 16, false, false, false) ==
                        true)
                    {
                        if (i > 16 || !CWorld::TestSphereAgainstWorld(PickUpCoors, 1.2f, NULL, false, true, false,
                                                                      false, false, false))
                        {
                            *pResultX = PickUpCoors.x;
                            *pResultY = PickUpCoors.y;
                            *pResultZ = PickUpCoors.z;
                            return;
                        }
                    }
                }
            }
        }
    }

    *pResultX = InX;
    *pResultY = InY;
    *pResultZ = InZ + 0.4f;
}

bool CPickups::TestForPickupsInBubble(CVector TestCoors, float Radius)
{
    Int32 Pickup;
    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        if ((aPickUps[Pickup].GetCoors() - TestCoors).Magnitude() < Radius)
            return true;
    }
    return false;
}

bool CPickups::GivePlayerGoodiesWithPickUpMI(UInt16 MI, Int32 Player)
{
    CPlayerPed *pPlayerPed;

    if (Player > 0)
        pPlayerPed = CWorld::Players[Player].pPed;
    else
        pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;

    if (MI == MI_PICKUP_ADRENALINE)
    {
        pPlayerPed->GetPlayerData()->m_bAdrenaline = true;
        pPlayerPed->GetPlayerData()->m_AdrenalineEndTime = CTimer::GetTimeInMilliseconds() + ADRENALINE_TIME_MS;
        pPlayerPed->ResetSprintEnergy();
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_ADRENALINE, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_BODYARMOUR)
    {
        pPlayerPed->m_nArmour = CWorld::Players[Player].MaxArmour;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_BODY_ARMOUR, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_INFO)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_HEALTH)
    {
        CStats::UpdateStatsAddToHealth(CWorld::Players[Player].MaxHealth - pPlayerPed->m_nHealth);
        pPlayerPed->m_nHealth = CWorld::Players[Player].MaxHealth;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_HEALTH, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_BONUS)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_BRIBE)
    {
        FindPlayerPed(0)->SetWantedLevel(MAX(0, FindPlayerPed(-1)->GetWantedLevel() - 1));
        CStats::IncrementStat(POLICE_BRIBES, 1.0f);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_PICKUP_KILLFRENZY)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MODEL_JETPACK)
    {
        CTask *pTask = new CTaskSimpleJetPack(NULL, 10.0f, 0, NULL);
        CEventScriptCommand cEvent(CTaskManager::TASK_PRIORITY_PRIMARY, pTask, false);
        pPlayerPed->GetPedIntelligence()->AddEvent(cEvent, false);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MI_OYSTER)
    {
        PickedUpOyster();
        return true;
    }
    else if (MI == MI_HORSESHOE)
    {
        PickedUpHorseShoe();
        return true;
    }

    return false;
}

void CPickups::PassTime(UInt32 MilliSeconds)
{
    Int32 PickUp;
    for (PickUp = 0; PickUp < NUMPICKUPS; PickUp++)
    {
        if (aPickUps[PickUp].Type != CPickup::PICKUP_NONE && aPickUps[PickUp].Type != CPickup::PICKUP_ASSET_REVENUE)
        {
            if (aPickUps[PickUp].RegenerationTime > MilliSeconds)
                aPickUps[PickUp].RegenerationTime -= MilliSeconds;
            else
                aPickUps[PickUp].RegenerationTime = 0;
        }
    }
}

void CPickup::GiveUsAPickUpObject(CObject **ppObject, Int32 ForcedObjectIndex)
{
    *ppObject = NULL;

    int16 MI2 = -1;

    if (CCutsceneMgr::IsCutsceneLoaded())
        return;

    if (CModelInfo::GetModelInfo(MI)->GetModelType() == MI_TYPE_WEAPON)
    {
        CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(
            (eWeaponType)((CWeaponModelInfo *)CModelInfo::GetModelInfo(MI))->GetWeaponInfo(), WEAPONSKILL_STD);
    }

    if (ForcedObjectIndex >= 0)
    {
        CPools::MakeSureSlotInObjectPoolIsEmpty(ForcedObjectIndex);
        if (*ppObject == NULL)
            *ppObject = new (ForcedObjectIndex << 8) CObject(MI, false);
    }
    else
    {
        *ppObject = CObject::Create(MI, false);
    }

    if (*ppObject)
    {
        (*ppObject)->ObjectCreatedBy = GAME_OBJECT;
        (*ppObject)->SetPosition(GetCoors());
        if ((*ppObject)->GetModelIndex() == MI_OYSTER)
            (*ppObject)->m_nFlags.bUnderwater = true;
        (*ppObject)->SetOrientation(0.0f, 0.0f, -HALFPI);
        (*ppObject)->UpdateRwMatrix();
        (*ppObject)->UpdateRwFrame();
        (*ppObject)->m_nPhysicalFlags.bDoGravity = false;
        (*ppObject)->SetIgnoresExplosions(true);
        (*ppObject)->m_nFlags.bUsesCollision = false;
        (*ppObject)->m_nObjectFlags.bIsPickUp = true;
        (*ppObject)->m_nObjectFlags.bNoPickUpEffects = bNoAmmo;
        (*ppObject)->m_nFlags.bHasPreRenderEffects = true;
        (*ppObject)->m_nObjectFlags.bDoPreRenderButDontRender = PickUpShouldBeInvisible();
        (*ppObject)->m_nFlags.bTunnelTransition = true;

        REGREF(*ppObject, (CEntity **)ppObject);

        if (MI == MI_PICKUP_BONUS || MI == MI_PICKUP_CLOTHES)
            (*ppObject)->ObjectMessage = MonetaryValue;
        else
            (*ppObject)->ObjectMessage = 0;

        switch (Type)
        {
        case PICKUP_IN_SHOP_OUT_OF_STOCK:
            (*ppObject)->m_nObjectFlags.bPickUpOutOfStock = true;
            (*ppObject)->m_nPhysicalFlags.bRenderScorched = true;
            break;
        case PICKUP_PROPERTY_FORSALE:
            (*ppObject)->m_nObjectFlags.bPickUpCostsMoney = true;
            (*ppObject)->ObjectMessageAmount = MonetaryValue / 5;
            break;
        }
    }
}

void CPickups::AddToCollectedPickupsArray(int32 ArrayIndex)
{
    Int32 UniqueIndex = ArrayIndex | (aPickUps[ArrayIndex].ReferenceIndex << 16);
    aPickUpsCollected[CollectedPickUpIndex] = UniqueIndex;
    CollectedPickUpIndex++;
    if (CollectedPickUpIndex >= NUMCOLLECTEDPICKUPS)
        CollectedPickUpIndex = 0;
}

int32 CPickups::GetNewUniquePickupIndex(int32 ArrayIndex)
{
    if (aPickUps[ArrayIndex].ReferenceIndex < 0xfffe)
        aPickUps[ArrayIndex].ReferenceIndex++;
    else
        aPickUps[ArrayIndex].ReferenceIndex = 1;

    return GetUniquePickupIndex(ArrayIndex);
}

int32 CPickups::GetUniquePickupIndex(int32 ArrayIndex)
{
    int32 UniqueId = ArrayIndex | (aPickUps[ArrayIndex].ReferenceIndex << 16);
    return UniqueId;
}

int32 CPickups::GetActualPickupIndex(int32 Index)
{
    if (Index == -1)
        return -1;

    UInt32 ReferenceIndexOfThisPickup = (UInt32)Index >> 16;
    int32 ArrayIndex = (UInt16)Index;

    if (aPickUps[ArrayIndex].ReferenceIndex != ReferenceIndexOfThisPickup)
        return -1;

    return ArrayIndex;
}

void CPickups::PictureTaken()
{
    Int32 PickUpToBeRemoved = -1;
    float ToBeRemovedDist = 999999.9f, Dist;

    for (Int32 Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        if (aPickUps[Pickup].Type == CPickup::PICKUP_SNAPSHOT)
        {
            Dist = (aPickUps[Pickup].GetCoors() - TheCamera.GetPosition()).Magnitude();
            if (Dist < 90.0f / TheCamera.FindCamFOV() * 20.0f)
            {
                if (TheCamera.IsSphereVisible(aPickUps[Pickup].GetCoors(), 0.2f))
                    if (Dist < ToBeRemovedDist)
                    {
                        ToBeRemovedDist = Dist;
                        PickUpToBeRemoved = Pickup;
                    }
            }
        }
    }

    if (PickUpToBeRemoved > -1)
    {
        aPickUps[PickUpToBeRemoved].Remove();

        CWorld::Players[0].Score += COLLECTABLE_SCORE;

        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_COLLECTABLE1, 0.0f, 1.0f);

        CStats::IncrementStat(SNAPSHOTS_TAKEN, 1.0f);

        if (CStats::GetStatValue(SNAPSHOTS_TAKEN) == CStats::GetStatValue(TOTAL_SNAPSHOTS))
        {
            CGarages::TriggerMessage("SN_ALL", -1, COLLECTABLE_MESSAGE_TIME_MS, -1);
            CWorld::Players[CWorld::PlayerInFocus].Score += ALL_COLLECTABLES_SCORE;
        }
        else
        {
            CGarages::TriggerMessage("SN_ONE", CStats::GetStatValue(SNAPSHOTS_TAKEN), COLLECTABLE_MESSAGE_TIME_MS,
                                     CStats::GetStatValue(TOTAL_SNAPSHOTS));
        }
    }
}

void CPickups::PickedUpOyster()
{
    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_COLLECTABLE1, 0.0f, 1.0f);

    CStats::IncrementStat(OYSTERS_COLLECTED, 1.0f);

    CWorld::Players[0].Score += COLLECTABLE_SCORE;

    if (CStats::GetStatValue(OYSTERS_COLLECTED) == CStats::GetStatValue(TOTAL_OYSTERS))
    {
        CGarages::TriggerMessage("OY_ALL", -1, COLLECTABLE_MESSAGE_TIME_MS, -1);
        CWorld::Players[0].Score += ALL_COLLECTABLES_SCORE;
    }
    else
    {
        CGarages::TriggerMessage("OY_ONE", CStats::GetStatValue(OYSTERS_COLLECTED), COLLECTABLE_MESSAGE_TIME_MS,
                                 CStats::GetStatValue(TOTAL_OYSTERS));
    }
}

void CPickups::PickedUpHorseShoe()
{
    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_COLLECTABLE1, 0.0f, 1.0f);

    CStats::IncrementStat(HORSESHOES_COLLECTED, 1.0f);
    CStats::IncrementStat(LUCK, 1000.0f / CStats::GetStatValue(TOTAL_HORSESHOES));

    CWorld::Players[0].Score += COLLECTABLE_SCORE;

    if (CStats::GetStatValue(HORSESHOES_COLLECTED) == CStats::GetStatValue(TOTAL_HORSESHOES))
    {
        CGarages::TriggerMessage("HO_ALL", -1, COLLECTABLE_MESSAGE_TIME_MS, -1);
        CWorld::Players[0].Score += ALL_COLLECTABLES_SCORE;
    }
    else
    {
        CGarages::TriggerMessage("HO_ONE", CStats::GetStatValue(HORSESHOES_COLLECTED), COLLECTABLE_MESSAGE_TIME_MS,
                                 CStats::GetStatValue(TOTAL_HORSESHOES));
    }
}

void CPickups::RemovePickupObjects()
{
    for (Int32 C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != CPickup::PICKUP_NONE)
        {
            if (aPickUps[C].pObject)
            {
                aPickUps[C].GetRidOfObjects();
                aPickUps[C].bIsPickupNearby = false;
            }
        }
    }
}

bool CPickups::PlayerCanPickUpThisWeaponTypeAtThisMoment(eWeaponType WeaponType)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(WeaponType, WEAPONSKILL_STD);

    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        if (FindPlayerPed(-1)->GetPedIntelligence()->GetTaskJetPack())
            return false;
    }
    return true;
}

Int32 CPickup::FindTextIndexForString(char *pString)
{
    if (pString == NULL)
        return 0;

    if (!strcasecmp("PROP_3", pString))
        return 1;
    if (!strcasecmp("PROP_3X", pString))
        return 1;
    if (!strcasecmp("PROP_4", pString))
        return 2;

    return 0;
}

char *CPickup::FindStringForTextIndex(Int32 TextIndex)
{
    switch (TextIndex)
    {
    case 1:
        return CHID::GetInputType() == HID_INPUT_TYPE_TOUCH ? (char *)"PROP_3" : (char *)"PROP_3X";
    case 2:
        return (char *)"PROP_4";
    }
    return (char *)"FESZ_CA";
}

// original bug: it tests player 0's tasks whichever ped it's called for (CPickups::Update asks for both players)
bool CPed::PedCanPickUpPickUp()
{
    if (CWorld::Players[0].pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER))
        return false;
    if (CWorld::Players[0].pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE))
        return false;
    return true;
}

void CPickups::RemovePickUpsInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
    for (Int32 C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != CPickup::PICKUP_NONE)
        {
            if (aPickUps[C].GetCoorsX() >= MinX && aPickUps[C].GetCoorsX() <= MaxX && aPickUps[C].GetCoorsY() >= MinY &&
                aPickUps[C].GetCoorsY() <= MaxY && aPickUps[C].GetCoorsZ() >= MinZ && aPickUps[C].GetCoorsZ() <= MaxZ)
            {
                aPickUps[C].Remove();
            }
        }
    }
}

void CPickups::RemoveMissionPickUps()
{
    for (Int32 C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type == CPickup::PICKUP_ONCE_FOR_MISSION)
            aPickUps[C].Remove();
    }
}
