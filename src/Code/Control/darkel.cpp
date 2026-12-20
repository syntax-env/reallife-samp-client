#include "darkel.h"
#include "gamelogic.h"
#include "gangwars.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Debug.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/Widget.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/hud_colour.h"
#include "../Maths/Rect.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Peds/population.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include "../Core/ModelIndices.h"
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define DARKEL_SECS_TO_START_BEEPING 12  // the countdown beeps each second under this many seconds left
#define DARKEL_START_MESSAGE_DELAY 3000  // ms after the frenzy starts before its message shows
#define DARKEL_START_MESSAGE_END 11000  // ms after the start the message stops being shown
#define DARKEL_START_MESSAGE_END_NO_STANDARD 8000  // the same, without the standard sound and messages
#define DARKEL_PASSED_MESSAGE_END 5000  // ms after passing the frenzy its message stops being shown
#define DARKEL_BIG_MESSAGE_DURATION 3000  // ms each big message stays up
#define DARKEL_TIMER_FLASH_TIME 4000  // ms left under which the timer flashes
#define DARKEL_FADE_TIME 500  // CalcFade's fade in and fade out, in ms
#define DARKEL_FRENZY_AMMO 30000  // the ammo the frenzy gives with its weapon

UInt16 CDarkel::Status;
eWeaponType CDarkel::WeaponType;
Int32 CDarkel::ModelToKill;
Int32 CDarkel::ModelToKill2;
Int32 CDarkel::ModelToKill3;
Int32 CDarkel::ModelToKill4;
Int32 CDarkel::KillsNeeded;
Int32 CDarkel::TimeLimit;
Int32 CDarkel::PreviousTime;
UInt32 CDarkel::TimeOfFrenzyStart;
eWeaponType CDarkel::InterruptedWeaponTypeSelected;
eWeaponType CDarkel::InterruptedWeaponType;
Int32 CDarkel::AmmoInterruptedWeapon;
GxtChar *CDarkel::pStartMessage;
Int16 CDarkel::RegisteredKills[800][2];
bool CDarkel::bStandardSoundAndMessages;
bool CDarkel::bNeedHeadShot;
bool CDarkel::bProperKillFrenzy;

void CDarkel::Init()
{
    Status = DARKSTAT_INITIALLY;
}

void CDarkel::Update()
{
    Int32 TimeLeft;
    Int32 NewTimeInSeconds;

    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        TimeLeft = TimeLimit - (CTimer::GetTimeInMilliseconds() - TimeOfFrenzyStart);

        if ((TimeLimit >= 0 && TimeLeft < 1) || (Status == DARKSTAT_2PFRENZYONGOING && !CWorld::Players[1].pPed))
        {
            if (Status == DARKSTAT_2PFRENZYONGOING)
            {
                CGameLogic::GameState = CGameLogic::GAMESTATE_FAILEDMISSION;
                CGameLogic::TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }

            Status = DARKSTAT_FRENZYFAILED;
            CPopulation::m_AllRandomPedsThisType = -1;
            TimeOfFrenzyStart = CTimer::GetTimeInMilliseconds();

            DealWithWeaponChangeAtEndOfFrenzy();
        }
        else
        {
            NewTimeInSeconds = TimeLeft / 1000;

            if (NewTimeInSeconds != PreviousTime)
            {
                if (PreviousTime < DARKEL_SECS_TO_START_BEEPING)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_TIMER_COUNT, 0.0f, 1.0f);
                }
                PreviousTime = NewTimeInSeconds;
            }
        }

        if (KillsNeeded <= 0)
        {
            if (Status == DARKSTAT_2PFRENZYONGOING)
            {
                CGameLogic::GameState = CGameLogic::GAMESTATE_PASSEDMISSION;
                CGameLogic::TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }

            Status = DARKSTAT_FRENZYPASSED;
            CPopulation::m_AllRandomPedsThisType = -1;

            if (bProperKillFrenzy)
                CStats::IncrementStat(KILL_FRENZIES_PASSED, 1.0f);
            TimeOfFrenzyStart = CTimer::GetTimeInMilliseconds();
            FindPlayerPed(-1)->SetWantedLevel(0);

            DealWithWeaponChangeAtEndOfFrenzy();
        }
    }
}

void CDarkel::DrawMessages()
{
    UInt32 TimeExpired;

    switch (Status)
    {
    case DARKSTAT_FRENZYONGOING:
    case DARKSTAT_2PFRENZYONGOING:
    {
        // the line table has the timer read on its own line and the subtraction hoisted from both branches (no line
        // of its own); TimeExpired's location list has no range for the timer value alone (unconfirmed)
        TimeExpired = CTimer::GetTimeInMilliseconds();
        if (bStandardSoundAndMessages)
        {
            TimeExpired -= TimeOfFrenzyStart;
            if (TimeExpired >= DARKEL_START_MESSAGE_DELAY)
            {
                if (TimeExpired < DARKEL_START_MESSAGE_END && pStartMessage)
                    CMessages::AddBigMessage(pStartMessage, DARKEL_BIG_MESSAGE_DURATION, BIG_MESSAGE_COMPLETE);
            }
        }
        else
        {
            TimeExpired -= TimeOfFrenzyStart;
            if (TimeExpired < DARKEL_START_MESSAGE_END_NO_STANDARD)
            {
                if (pStartMessage)
                    CMessages::AddBigMessage(pStartMessage, DARKEL_BIG_MESSAGE_DURATION, BIG_MESSAGE_COMPLETE);
            }
        }

        CWidget *pWidget = CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_TIMERS);
        if (pWidget && !CHud::bDrawingVitalStats && TimeLimit > 0)
        {
            CRect RectScreen = pWidget->GetScreenRect();
            float fGap = 1.0f;
            float fAlpha = 1.0f;
            float fCellHeight = (RectScreen.Height() - fGap * 2.0f) / 3.0f;
            float fTop = RectScreen.bottom;

            CRect RectCell(RectScreen.left, fTop, RectScreen.right, fTop + fCellHeight);
            CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, 128), CRGBA(0, 0, 0, 128), CRGBA(0, 0, 0, 255),
                                CRGBA(0, 0, 0, 255));
            RectCell =
                CRect(RectScreen.left, fTop + fCellHeight + fGap, RectScreen.right, fTop + fCellHeight * 2.0f + fGap);
            CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, 128), CRGBA(0, 0, 0, 128), CRGBA(0, 0, 0, 255),
                                CRGBA(0, 0, 0, 255));

            CFont::SetBackground(false, false);
            CFont::SetProportional(true);
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetRightJustifyWrap(0.0f);
            CFont::SetEdge(0);
            CFont::SetWrapx(RsGlobal.screenWidth);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
            CFont::SetScale(fCellHeight * 0.0325f);

            CFont::SetOrientation(FO_LEFT);
            float fPadding = RectScreen.Width() * 0.03f;
            CFont::PrintString(RectScreen.left + fPadding, fTop + fCellHeight * 0.5f - CFont::GetHeight(false) * 0.5f,
                               TheText.Get("RAC_TIM"));

            CFont::SetOrientation(FO_RIGHT);
            UInt32 TimeLeft = TimeLimit - (CTimer::GetTimeInMilliseconds() - TimeOfFrenzyStart);
            sprintf(gString, "%d:%02d", TimeLeft / 60000, TimeLeft % 60000 / 1000);
            AsciiToGxtChar(gString, gGxtString);
            if (TimeLeft > DARKEL_TIMER_FLASH_TIME || FLASH_EVERY_N_FRAME(1))
            {
                CFont::PrintString(RectScreen.right - fPadding,
                                   fTop + fCellHeight * 0.5f - CFont::GetHeight(false) * 0.5f, gGxtString);
            }

            fTop += fCellHeight + fGap;

            CFont::SetOrientation(FO_LEFT);
            CFont::PrintString(RectScreen.left + fPadding, fTop + fCellHeight * 0.5f - CFont::GetHeight(false) * 0.5f,
                               TheText.Get("COOPKIL"));

            CFont::SetOrientation(FO_RIGHT);
            sprintf(gString, "%d", KillsNeeded > 0 ? KillsNeeded : 0);
            AsciiToGxtChar(gString, gGxtString);
            CFont::PrintString(RectScreen.right - fPadding, fTop + fCellHeight * 0.5f - CFont::GetHeight(false) * 0.5f,
                               gGxtString);
        }
        break;
    }
    case DARKSTAT_FRENZYPASSED:
        if (bStandardSoundAndMessages)
        {
            TimeExpired = CTimer::GetTimeInMilliseconds() - TimeOfFrenzyStart;
            if (TimeExpired < DARKEL_PASSED_MESSAGE_END)
            {
                CMessages::AddBigMessage(TheText.Get("KILLPA"), DARKEL_BIG_MESSAGE_DURATION, BIG_MESSAGE_COMPLETE);
            }
        }
        break;
    }
}

UInt16 CDarkel::ReadStatus()
{
    return Status;
}

bool CDarkel::FrenzyOnGoing()
{
    return Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING;
}

void CDarkel::ResetOnPlayerDeath()
{
    CHud::SetHelpMessage(NULL, NULL, true, false, false, 0);

    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        Status = DARKSTAT_FRENZYFAILED;
        CPopulation::m_AllRandomPedsThisType = -1;
        TimeOfFrenzyStart = CTimer::GetTimeInMilliseconds();

        DealWithWeaponChangeAtEndOfFrenzy();
    }
}

void CDarkel::FailKillFrenzy()
{
    if (Status == DARKSTAT_2PFRENZYONGOING)
    {
        CGameLogic::GameState = CGameLogic::GAMESTATE_FAILEDMISSION;
        CGameLogic::TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
    }

    ResetOnPlayerDeath();
}

void CDarkel::RegisterKillByPlayer(const CPed *pKilledPed, eWeaponType WeaponUsed, bool bHeadShot, Int32 PlayerNo)
{
    Bool8 bMatchFound = false;

    switch (pKilledPed->GetPedType())
    {
    case PEDTYPE_COP:
    case PEDTYPE_DEALER:
        CStats::IncrementStat(RESPECT, 1.5f);
        break;
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
        CStats::IncrementStat(RESPECT, 0.75f);
        CStats::IncrementStat(NUMBER_ENEMY_GANG_MEMBERS_KILLED, 1.0f);
        break;
    case PEDTYPE_GANG2:
        CStats::DecrementStat(RESPECT, 5.0f);
        CStats::IncrementStat(NUMBER_FRIENDLY_GANG_MEMBERS_KILLED, 1.0f);

        if (CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(
                pKilledPed) == true)
        {
            CStats::IncrementStat(RECRUITED_GANG_MEMBERS_KILLED, 1.0f);
            CStats::DisplayScriptStatUpdateMessage(false, GANG_MEMBER_COUNT, 1.0f);
        }
        break;
    }

    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        if (((WeaponType == WEAPONTYPE_ANYMELEE || WeaponType == WEAPONTYPE_ANYWEAPON) &&
             CheckDamagedWeaponType(WeaponUsed, WeaponType)) ||
            WeaponUsed == WeaponType || WeaponUsed == WEAPONTYPE_EXPLOSION ||
            (WeaponUsed == WEAPONTYPE_UZI_DRIVEBY && WeaponType == WEAPONTYPE_MICRO_UZI) ||
            (WeaponUsed == WEAPONTYPE_RAMMEDBYCAR && WeaponType == WEAPONTYPE_RUNOVERBYCAR) ||
            (WeaponUsed == WEAPONTYPE_RUNOVERBYCAR && WeaponType == WEAPONTYPE_RAMMEDBYCAR) ||
            (WeaponUsed == WEAPONTYPE_FLAMETHROWER && WeaponType == WEAPONTYPE_MOLOTOV))
        {
            if (ThisPedShouldBeKilledForFrenzy(pKilledPed))
            {
                if (!bNeedHeadShot || bHeadShot == true)
                {
                    KillsNeeded--;

                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
                }
            }

            if (pKilledPed->GetPedType() == PEDTYPE_COP)
            {
                CStats::IncrementStat(HIGHEST_POLICE_KILLS_ON_SPREE, 1.0f);
            }
            else
            {
                CStats::IncrementStat(HIGHEST_PED_KILLS_ON_SPREE, 1.0f);
            }
        }
    }

    RegisteredKills[pKilledPed->GetModelIndex()][PlayerNo]++;

    CStats::IncrementStat(PEOPLE_KILLED_BY_PLAYER, 1.0f);

    if (pKilledPed->m_nPedFlags.bChrisCriminal)
        CStats::PedsKilledOfThisType[PEDTYPE_CRIMINAL]++;
    else
        CStats::PedsKilledOfThisType[pKilledPed->GetPedType()]++;

    if (bHeadShot == true)
        CStats::IncrementStat(HEADS_POPPED, 1.0f);
    CStats::IncrementStat(KILLS_SINCE_LAST_CHECKPOINT, 1.0f);

    if (PlayerNo == 0 && !CWorld::Players[PlayerNo].pPed->m_nPedFlags.bInVehicle)
        CGangWars::AddKillToProvocation(pKilledPed->GetPedType());

    if (pKilledPed->m_nPedType >= PEDTYPE_DEALER)
        CPopCycle::PlayerKilledADealer();
}

bool CDarkel::CheckDamagedWeaponType(Int32 DamagedBy, Int32 GeneralWeaponType)
{
    if (DamagedBy == -1)
        return false;

    switch (GeneralWeaponType)
    {
    case WEAPONTYPE_ANYMELEE:
        switch (DamagedBy)
        {
        case WEAPONTYPE_UNARMED:
        case WEAPONTYPE_BRASSKNUCKLE:
        case WEAPONTYPE_GOLFCLUB:
        case WEAPONTYPE_NIGHTSTICK:
        case WEAPONTYPE_KNIFE:
        case WEAPONTYPE_BASEBALLBAT:
        case WEAPONTYPE_SHOVEL:
        case WEAPONTYPE_POOL_CUE:
        case WEAPONTYPE_KATANA:
        case WEAPONTYPE_CHAINSAW:
        case WEAPONTYPE_DILDO1:
        case WEAPONTYPE_DILDO2:
        case WEAPONTYPE_VIBE1:
        case WEAPONTYPE_VIBE2:
        case WEAPONTYPE_FLOWERS:
        case WEAPONTYPE_CANE:
            return true;
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_TEARGAS:
        case WEAPONTYPE_MOLOTOV:
        case WEAPONTYPE_ROCKET:
        case WEAPONTYPE_ROCKET_HS:
        case WEAPONTYPE_FREEFALL_BOMB:
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_ROCKETLAUNCHER:
        case WEAPONTYPE_ROCKETLAUNCHER_HS:
        case WEAPONTYPE_FLAMETHROWER:
        case WEAPONTYPE_MINIGUN:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        case WEAPONTYPE_DETONATOR:
        case WEAPONTYPE_SPRAYCAN:
        case WEAPONTYPE_EXTINGUISHER:
        case WEAPONTYPE_CAMERA:
        case WEAPONTYPE_NIGHTVISION:
        case WEAPONTYPE_INFRARED:
        case WEAPONTYPE_PARACHUTE:
        case WEAPONTYPE_LAST_WEAPONTYPE:
        case WEAPONTYPE_ARMOUR:
        case WEAPONTYPE_RAMMEDBYCAR:
        case WEAPONTYPE_RUNOVERBYCAR:
        case WEAPONTYPE_EXPLOSION:
        case WEAPONTYPE_UZI_DRIVEBY:
        case WEAPONTYPE_DROWNING:
        case WEAPONTYPE_FALL:
        case WEAPONTYPE_UNIDENTIFIED:
            return false;
        }
        // the types the melee switch doesn't list fall through to the any-weapon one (the original's code has
        // that path)
    case WEAPONTYPE_ANYWEAPON:
        switch (DamagedBy)
        {
        case WEAPONTYPE_UNARMED:
        case WEAPONTYPE_BRASSKNUCKLE:
        case WEAPONTYPE_GOLFCLUB:
        case WEAPONTYPE_NIGHTSTICK:
        case WEAPONTYPE_KNIFE:
        case WEAPONTYPE_BASEBALLBAT:
        case WEAPONTYPE_SHOVEL:
        case WEAPONTYPE_POOL_CUE:
        case WEAPONTYPE_KATANA:
        case WEAPONTYPE_CHAINSAW:
        case WEAPONTYPE_DILDO1:
        case WEAPONTYPE_DILDO2:
        case WEAPONTYPE_VIBE1:
        case WEAPONTYPE_VIBE2:
        case WEAPONTYPE_FLOWERS:
        case WEAPONTYPE_CANE:
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_TEARGAS:
        case WEAPONTYPE_MOLOTOV:
        case WEAPONTYPE_ROCKET:
        case WEAPONTYPE_ROCKET_HS:
        case WEAPONTYPE_FREEFALL_BOMB:
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_ROCKETLAUNCHER:
        case WEAPONTYPE_ROCKETLAUNCHER_HS:
        case WEAPONTYPE_FLAMETHROWER:
        case WEAPONTYPE_MINIGUN:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        case WEAPONTYPE_DETONATOR:
        case WEAPONTYPE_SPRAYCAN:
        case WEAPONTYPE_EXTINGUISHER:
        case WEAPONTYPE_CAMERA:
        case WEAPONTYPE_NIGHTVISION:
        case WEAPONTYPE_INFRARED:
        case WEAPONTYPE_EXPLOSION:
        case WEAPONTYPE_UZI_DRIVEBY:
            return true;
        case WEAPONTYPE_PARACHUTE:
        case WEAPONTYPE_LAST_WEAPONTYPE:
        case WEAPONTYPE_ARMOUR:
        case WEAPONTYPE_RAMMEDBYCAR:
        case WEAPONTYPE_RUNOVERBYCAR:
        case WEAPONTYPE_DROWNING:
        case WEAPONTYPE_FALL:
        case WEAPONTYPE_UNIDENTIFIED:
        case WEAPONTYPE_FLARE:
            return false;
        }
        break;
    }

    return false;
}

bool CDarkel::ThisPedShouldBeKilledForFrenzy(const CPed *pPed)
{
    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        if (ModelToKill == -1 || pPed->GetModelIndex() == ModelToKill || pPed->GetModelIndex() == ModelToKill2 ||
            pPed->GetModelIndex() == ModelToKill3 || pPed->GetModelIndex() == ModelToKill4)
        {
            if (pPed->GetPedType() != PEDTYPE_PLAYER1 && pPed->GetPedType() != PEDTYPE_PLAYER2)
                return true;
        }
    }
    return false;
}

void CDarkel::RegisterKillNotByPlayer(const CPed *pKilledPed, eWeaponType WeaponUsed)
{
    if (pKilledPed != FindPlayerPed(-1) &&
        CPedGroups::ms_groups[FindPlayerPed(-1)->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(
            pKilledPed) == true)
    {
        CStats::DecrementStat(RESPECT, 2.0f);
        CStats::IncrementStat(RECRUITED_GANG_MEMBERS_KILLED, 1.0f);
        CStats::DisplayScriptStatUpdateMessage(false, GANG_MEMBER_COUNT, 1.0f);
    }

    CStats::IncrementStat(PEOPLE_KILLED_BY_OTHERS, 1.0f);

    switch (pKilledPed->GetPedType())
    {
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
        CStats::IncrementStat(NUMBER_ENEMY_GANG_MEMBERS_KILLED, 1.0f);
        break;
    case PEDTYPE_GANG2:
        CStats::IncrementStat(NUMBER_FRIENDLY_GANG_MEMBERS_KILLED, 1.0f);
        break;
    }
}

void CDarkel::RegisterCarBlownUpByPlayer(CVehicle *pDestroyedAuto, Int32 Player)
{
    if (ThisVehicleShouldBeKilledForFrenzy(pDestroyedAuto))
    {
        KillsNeeded--;

        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
    }

    RegisteredKills[pDestroyedAuto->GetModelIndex()][Player]++;

    switch (pDestroyedAuto->GetVehicleAppearance())
    {
    case APR_BOAT:
        CStats::IncrementStat(BOATS_DESTROYED, 1.0f);
        break;
    case APR_CAR:
    case APR_BIKE:
        CStats::IncrementStat(CARS_DESTROYED, 1.0f);
        break;
    case APR_HELI:
    case APR_PLANE:
        CStats::IncrementStat(HELICOPTORS_DESTROYED, 1.0f);
        break;
    }

    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        if (pDestroyedAuto->GetModelIndex() == MODEL_RHINO)
        {
            CStats::IncrementStat(HIGHEST_TANKS_DESTROYED_ON_SPREE, 1.0f);
        }
        else if (pDestroyedAuto->IsLawEnforcementVehicle())
        {
            CStats::IncrementStat(HIGHEST_COP_VEHICLES_DESTROYED_ON_SPREE, 1.0f);
        }
        else
        {
            CStats::IncrementStat(HIGHEST_CIV_VEHICLES_DESTROYED_ON_SPREE, 1.0f);
        }
    }
}

bool CDarkel::ThisVehicleShouldBeKilledForFrenzy(const CVehicle *pVeh)
{
    if (Status == DARKSTAT_FRENZYONGOING || Status == DARKSTAT_2PFRENZYONGOING)
    {
        if (ModelToKill == -2 || pVeh->GetModelIndex() == ModelToKill || pVeh->GetModelIndex() == ModelToKill2 ||
            pVeh->GetModelIndex() == ModelToKill3 || pVeh->GetModelIndex() == ModelToKill4 ||
            (ModelToKill == -3 && pVeh->GetVehicleType() == VEHICLE_TYPE_BIKE))
            return true;
    }
    return false;
}

void CDarkel::StartFrenzy(eWeaponType ArgWeaponType, Int32 ArgTimeLimit, UInt16 NumKillsRequired, Int32 ArgModelToKill,
                          GxtChar *pArgStartMessage, Int32 Arg2ndModelToKill, Int32 Arg3rdModelToKill,
                          Int32 Arg4thModelToKill, bool ArgStandardSoundAndMessages, bool bArgNeedHeadShot)
{
    eWeaponType RealWeaponType;

    CGameLogic::ClearSkip(false);

    RealWeaponType = ArgWeaponType;
    if (ArgWeaponType == WEAPONTYPE_UZI_DRIVEBY)
        RealWeaponType = WEAPONTYPE_MICRO_UZI;

    if (CGameLogic::IsCoopGameGoingOn() == true)
    {
        Status = DARKSTAT_2PFRENZYONGOING;
        CGameLogic::DoWeaponStuffAtStartOf2PlayerGame(false);
    }
    else
    {
        Status = DARKSTAT_FRENZYONGOING;
    }

    WeaponType = ArgWeaponType;
    KillsNeeded = NumKillsRequired;
    ModelToKill = ArgModelToKill;
    ModelToKill2 = Arg2ndModelToKill;
    ModelToKill3 = Arg3rdModelToKill;
    ModelToKill4 = Arg4thModelToKill;
    pStartMessage = pArgStartMessage;

    if (pArgStartMessage == TheText.Get("PAGE_00"))
    {
        pStartMessage = NULL;
        bProperKillFrenzy = true;
    }
    else
    {
        bProperKillFrenzy = false;
    }

    bStandardSoundAndMessages = ArgStandardSoundAndMessages;
    bNeedHeadShot = bArgNeedHeadShot;
    TimeLimit = ArgTimeLimit;
    TimeOfFrenzyStart = CTimer::GetTimeInMilliseconds();
    PreviousTime = ArgTimeLimit / 1000;

    if (RealWeaponType < WEAPONTYPE_LAST_WEAPONTYPE)
    {
        InterruptedWeaponTypeSelected = FindPlayerPed(-1)->GetWeapon()->GetWeaponType();
        FindPlayerPed(-1)->RemoveWeaponAnims(InterruptedWeaponTypeSelected, -1000.0f);
        InterruptedWeaponType =
            FindPlayerPed(-1)
                ->m_WeaponSlots[CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot]
                .GetWeaponType();
        AmmoInterruptedWeapon =
            FindPlayerPed(-1)
                ->m_WeaponSlots[CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot]
                .m_nAmmoTotal;
        if (InterruptedWeaponType)
            CModelInfo::GetModelInfo(CWeaponInfo::GetWeaponInfo(InterruptedWeaponType, WEAPONSKILL_STD)->GetModelId())
                ->AddRef();

        for (Int32 Player = 0; Player < 2; Player++)
        {
            if (FindPlayerPed(Player))
            {
                FindPlayerPed(Player)->GiveWeapon(RealWeaponType, DARKEL_FRENZY_AMMO, true);
                FindPlayerPed(Player)->SetCurrentWeapon(RealWeaponType);
                FindPlayerPed(Player)->MakeChangesForNewWeapon(RealWeaponType);
            }
        }

        if (FindPlayerVehicle(-1, false))
        {
            FindPlayerPed(-1)->SetCurrentWeapon(FindPlayerPed(-1)->GetPlayerData()->m_nChosenWeapon);
            FindPlayerPed(-1)->GetWeapon()->m_nAmmoInClip = MIN(
                FindPlayerPed(-1)->GetWeapon()->m_nAmmoTotal,
                CWeaponInfo::GetWeaponInfo(FindPlayerPed(-1)->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->m_nAmmo);
            FindPlayerPed(-1)->ClearWeaponTarget();
        }
    }
}

void CDarkel::ResetModelsKilledByPlayer(Int32 PlayerIndex)
{
    Int16 MI;

    for (MI = 0; MI < 800; MI++)
    {
        RegisteredKills[MI][PlayerIndex] = 0;
    }
}

Int16 CDarkel::QueryModelsKilledByPlayer(Int32 ModelIndex, Int32 PlayerIndex)
{
    return RegisteredKills[ModelIndex][PlayerIndex];
}

Int32 CDarkel::FindTotalPedsKilledByPlayer(Int32 PlayerIndex)
{
    Int32 Result = 0;

    // the ped models come before the vehicles'
    for (Int32 MI = 0; MI < MODEL_VEHICLE_FIRST; MI++)
    {
        Result += RegisteredKills[MI][PlayerIndex];
    }

    return Result;
}

UInt8 CDarkel::CalcFade(UInt32 Time, UInt32 Start, UInt32 End)
{
    if (Time >= Start && Time <= End)
    {
        if (Time < Start + DARKEL_FADE_TIME)
            return 255 * (Time - Start) / DARKEL_FADE_TIME;
        if (Time > End - DARKEL_FADE_TIME)
            return 255 * (End - Time) / DARKEL_FADE_TIME;
        return 255;
    }
    return 0;
}

// The chosen slot's if/else has the SetCurrentWeapon call in both arms (the rows after the 950/955 stores carry those
// lines): sinking it late leaves a select of the two constants that InstCombine would otherwise rewrite to reuse the
// slot's weapon type as the 0
void CDarkel::DealWithWeaponChangeAtEndOfFrenzy()
{
    eWeaponType RealWeaponType = WeaponType;
    if (WeaponType == WEAPONTYPE_UZI_DRIVEBY)
        RealWeaponType = WEAPONTYPE_MICRO_UZI;

    if (InterruptedWeaponType && RealWeaponType < WEAPONTYPE_LAST_WEAPONTYPE)
        CModelInfo::GetModelInfo(CWeaponInfo::GetWeaponInfo(InterruptedWeaponType, WEAPONSKILL_STD)->GetModelId())
            ->RemoveRef();

    if (RealWeaponType < WEAPONTYPE_LAST_WEAPONTYPE)
    {
        UInt8 Slot = CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot;
        FindPlayerPed(-1)->RemoveWeaponModel(
            CWeaponInfo::GetWeaponInfo(FindPlayerPed(-1)->m_WeaponSlots[Slot].m_eWeaponType, WEAPONSKILL_STD)
                ->GetModelId());
        FindPlayerPed(-1)->m_WeaponSlots[Slot].m_eWeaponType = WEAPONTYPE_UNARMED;
        FindPlayerPed(-1)->m_WeaponSlots[Slot].m_nAmmoTotal = 0;
        FindPlayerPed(-1)->m_WeaponSlots[Slot].m_nAmmoInClip = 0;
        FindPlayerPed(-1)->m_WeaponSlots[Slot].m_eState = WEAPONSTATE_READY;
        FindPlayerPed(-1)->RemoveWeaponAnims(RealWeaponType, -1000.0f);
        if (CModelInfo::GetModelInfo(CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->GetModelId())
                ->GetNumRefs() > 0)
            CModelInfo::GetModelInfo(CWeaponInfo::GetWeaponInfo(RealWeaponType, WEAPONSKILL_STD)->GetModelId())
                ->RemoveRef();

        FindPlayerPed(-1)->GetPlayerData()->m_nChosenWeapon =
            CWeaponInfo::GetWeaponInfo(InterruptedWeaponTypeSelected, WEAPONSKILL_STD)->m_nWeaponSlot;
        FindPlayerPed(-1)->GiveWeapon(InterruptedWeaponType, AmmoInterruptedWeapon, true);
    }

    if (FindPlayerVehicle(-1, false))
    {
        FindPlayerPed(-1)->RemoveWeaponModel(
            CWeaponInfo::GetWeaponInfo(FindPlayerPed(-1)->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());

        // in a vehicle the player can only use the SMG slot's weapon (drive-bys)
        if (FindPlayerPed(-1)->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_UNARMED)
        {
            FindPlayerPed(-1)->GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_UNARMED;
            FindPlayerPed(-1)->SetCurrentWeapon(FindPlayerPed(-1)->GetPlayerData()->m_nChosenWeapon);
        }
        else
        {
            FindPlayerPed(-1)->GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_SMG;
            FindPlayerPed(-1)->SetCurrentWeapon(FindPlayerPed(-1)->GetPlayerData()->m_nChosenWeapon);
        }
        FindPlayerPed(-1)->MakeChangesForNewWeapon(FindPlayerPed(-1)->GetWeapon()->GetWeaponType());
    }
}
