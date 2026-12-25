// Update: the line table's columns show pPlayerInfo-> in the P loop and all three restart cases (assigned
// &CWorld::Players[0] before the switch here, unconfirmed: a constant leaves no trace). Each case clears the driver's
// reference with TIDYREF (Core/dma.h): the test and the call share the statement's row, and the `if`'s join
// makes GVN PRE the next line's Players[0].pPed load (a row-less load after the call), which in the WASTED and BUSTED
// cases leaves the vehicle and status byte reloaded before SetStatus(STATUS_ABANDONED).
// DWARF differences left (same bytes; tools/dwcmp.py): the static initializer's calls. The original's unit also has
// CTaskTypes' eTaskType, which no expression here uses (its use left no code; Update's pTaskSimplest is unused).
#include "gamelogic.h"
#include "carctrl.h"
#include "cheat.h"
#include "entryexits.h"
#include "garages.h"
#include "pickups.h"
#include "restart.h"
#include "script.h"
#include "shopping.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Audio/audiozones.h"
#include "../Clothes/clothes.h"
#include "../Collision/Collision.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Fire.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Renderer.h"
#include "../Core/Stats.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/references.h"
#include "../FrontEnd/hud.h"
#include "../Maths/Maths.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/mblur.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponEffects.h"
#include "../Weapons/WeaponInfo.h"

// names ours, not the original's (unconfirmed):
#define RESTART_CLEAR_AREA_RADIUS 4000.0f  // ClearExcitingStuffFromArea's radius round the restart point
#define RESTART_PASS_TIME_MINUTES 720  // the game time a restart passes, in minutes
#define RESTART_COUNTDOWN_TO_CARS_AND_PEDS 10  // frames until the cars and peds are made after a restart
#define RESTART_FADE_OUT_DELAY_MS 3000  // the fade out starts this long after the player died or was arrested
#define BUSTED_RESTART_DELAY_MS 4000  // the arrested player restarts this long after it
#define RESTART_FADE_IN_TIME 3.0f  // the fade in after a restart, in seconds
#define BUSTED_MESSAGE_TIME_MS 5000  // how long BUSTED shows
#define SCORE_PENALTY 100  // taken off the score
#define TWO_PLAYER_MAX_DIST 100.0f  // two players further apart than this fail the mission
#define TWO_PLAYER_WARNING_DIST 85.0f  // further apart than this they're warned
#define FOCUS_HELP_FIRST_DELAY_MS 15000  // the focus help messages' delays
#define FOCUS_HELP_REPEAT_DELAY_MS 60000
#define FOCUS_HELP_DELAY_MS 30000
#define SKIP_DESTINATION_DIST 25.0f  // a skip is ready to go within this distance of its destination
#define SKIP_TIMEOUT_MS 35000  // a skip gives up after this
#define ABOVE_MAP_Z 950.0f  // a player above this height is in none of the map's areas

#define DEGTORAD(x) ((x) * PI / 180.0f)
#define RADTODEG(x) ((x) * 180.0f / PI)

// riots.cpp (no header declares it)
extern bool gbLARiots;

UInt8 CGameLogic::ActivePlayers;
UInt8 CGameLogic::GameState;
UInt32 CGameLogic::TimeOfLastEvent;
bool CGameLogic::bScriptCoopGameGoingOn;
CVector CGameLogic::SkipDestination;
float CGameLogic::SkipDestinationOrientation;
Int32 CGameLogic::SkipState;
UInt32 CGameLogic::SkipTimer;
CVehicle *CGameLogic::SkipVehicle;
bool CGameLogic::SkipToBeFinishedByScript;
bool CGameLogic::bPenaltyForDeathApplies = true;
bool CGameLogic::bPenaltyForArrestApplies = true;
Int32 CGameLogic::NumAfterDeathStartPoints;
CVector CGameLogic::AfterDeathStartPoints[16];
float CGameLogic::AfterDeathStartPointOrientations[16];
CVector CGameLogic::ShortCutDropOffForMission;
float CGameLogic::ShortCutDropOffOrientationForMission;
bool CGameLogic::MissionDropOffReadyToBeUsed;
bool CGameLogic::bLimitPlayerDistance = true;
float CGameLogic::MaxPlayerDistance = 20.0f;
bool CGameLogic::bPlayersCannotTargetEachother;
bool CGameLogic::bPlayersCanBeInSeparateCars;
CVector CGameLogic::vec2PlayerStartLocation;
float CGameLogic::f2PlayerStartHeading;
uint32 CGameLogic::n2PlayerPedInFocus = 2;
uint32 CGameLogic::nPrintFocusHelpTimer;
uint32 CGameLogic::nPrintFocusHelpCounter;
CWeapon CGameLogic::SavedWeaponSlots[NUM_WEAPON_SLOTS];

void CGameLogic::InitAtStartOfGame()
{
    ActivePlayers = 1;

    SkipState = SK_INACTIVE;

    NumAfterDeathStartPoints = 0;

    GameState = GAMESTATE_PLAYING;
    TimeOfLastEvent = 0;
    nPrintFocusHelpTimer = 0;
    nPrintFocusHelpCounter = 0;
    bScriptCoopGameGoingOn = false;
}

void CGameLogic::ResetStuffUponResurrection()
{
    CPlayerInfo *pPlayerInfo = &CWorld::Players[CWorld::PlayerInFocus];

    CMessages::ClearMessages(false);
    CCarCtrl::ClearInterestingVehicleList();
    CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RADIUS, true);
    PassTime(RESTART_PASS_TIME_MINUTES);
    RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, pPlayerInfo->pPed->GetPosition(),
                                         RADTODEG(pPlayerInfo->pPed->m_fCurrentHeading));
    SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
    TheCamera.ResetCamShakeForce();
    TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
    CPad::GetPad(0)->StopShaking(0);
    CReferences::RemoveReferencesToPlayer();
    CCarCtrl::CountDownToCarsAtStart = RESTART_COUNTDOWN_TO_CARS_AND_PEDS;
    CPopulation::m_CountDownToPedsAtStart = RESTART_COUNTDOWN_TO_CARS_AND_PEDS;
    CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;
    GameState = GAMESTATE_PLAYING;
    TimeOfLastEvent = 0;
}

void CGameLogic::Update()
{
    CPlayerInfo *pPlayerInfo;
    UInt32 TimeSinceEvent, OldTimeSinceEvent;
    float NewHeading;
    CVector vCurrentPos;

    CStats::UpdateRespectStat(0);
    CStats::UpdateSexAppealStat();
    SetPlayerWantedLevelForForbiddenTerritories(false);

    if (CCutsceneMgr::IsCutsceneProcessing())
        return;

    if (!IsCoopGameGoingOn())
    {
        UpdateSkip();
    }
    else
    {
        float DistBetweenPlayers =
            (CWorld::Players[0].pPed->GetPosition() - CWorld::Players[1].pPed->GetPosition()).Magnitude2D();
        static float OldDistBetweenPlayers;

        if (DistBetweenPlayers > TWO_PLAYER_MAX_DIST)
        {
            if (GameState != GAMESTATE_FAILEDMISSION)
            {
                GameState = GAMESTATE_FAILEDMISSION;
                TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }
        }
        else if (DistBetweenPlayers > TWO_PLAYER_WARNING_DIST && OldDistBetweenPlayers <= TWO_PLAYER_WARNING_DIST)
        {
            CHud::SetHelpMessage("WRN_2P", TheText.Get("WRN_2P"), false, false, false, 0);
        }
        else if (DistBetweenPlayers > MaxPlayerDistance && nPrintFocusHelpCounter < 5)
        {
            if (OldDistBetweenPlayers <= MaxPlayerDistance && CTimer::GetTimeInMilliseconds() > nPrintFocusHelpTimer)
            {
                CHud::SetHelpMessage("WRN1_2P", TheText.Get("WRN1_2P"), false, false, false, 0);
                nPrintFocusHelpTimer = CTimer::GetTimeInMilliseconds() + FOCUS_HELP_FIRST_DELAY_MS;
                nPrintFocusHelpCounter++;
            }
            else if (CTimer::GetTimeInMilliseconds() > nPrintFocusHelpTimer)
            {
                CHud::SetHelpMessage("WRN2_2P", TheText.Get("WRN2_2P"), false, false, false, 0);
                nPrintFocusHelpTimer = CTimer::GetTimeInMilliseconds() + FOCUS_HELP_REPEAT_DELAY_MS;
                nPrintFocusHelpCounter++;
            }
        }

        if (n2PlayerPedInFocus != 2 && nPrintFocusHelpTimer != 0)
            nPrintFocusHelpTimer = CTimer::GetTimeInMilliseconds() + FOCUS_HELP_DELAY_MS;

        OldDistBetweenPlayers = DistBetweenPlayers;
    }

    for (Int32 P = 0; P < 2; P++)
    {
        pPlayerInfo = &CWorld::Players[P];
        if (pPlayerInfo->pPed && pPlayerInfo->PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
        {
            const CTask *pTaskSimplest = pPlayerInfo->pPed->GetPedIntelligence()->GetTaskActiveSimplest();

#ifndef SAMP_BUILD
            if (pPlayerInfo->pPed->GetPedState() == PED_DEAD ||
                (pPlayerInfo->pPed->GetPedState() == PED_DIE && pPlayerInfo->pPed->m_nPedFlags.bIsDyingStuck))
            {
                pPlayerInfo->pPed->ClearAdrenaline();
                pPlayerInfo->KillPlayer();
                GameState = GAMESTATE_DEATH;
                TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }
            if (pPlayerInfo->pPed->GetPedState() == PED_ARRESTED)
            {
                pPlayerInfo->pPed->ClearAdrenaline();
                pPlayerInfo->ArrestPlayer();
                pPlayerInfo->pPed->Say(CONTEXT_GLOBAL_ARRESTED, 2300, 1.0f, true, true, true);
                GameState = GAMESTATE_ARREST;
                TimeOfLastEvent = CTimer::GetTimeInMilliseconds();

                // BIG_MESSAGE_WASTED is the WASTED/BUSTED row
                if (P == 1 && CHud::m_BigMessage[BIG_MESSAGE_WASTED][0] == 0)
                {
                    GxtChar *pText = TheText.Get("BUSTED");
                    CMessages::AddBigMessage(pText, BUSTED_MESSAGE_TIME_MS, BIG_MESSAGE_WASTED);
                }
            }
#endif
        }
    }

    pPlayerInfo = &CWorld::Players[0];
    switch (GameState)
    {
    case GAMESTATE_PLAYING:
        break;
    case GAMESTATE_DEATH:
    {
        CWeaponEffects::ClearCrossHairs();

        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfLastEvent;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfLastEvent;

        if (OldTimeSinceEvent <= RESTART_FADE_OUT_DELAY_MS && TimeSinceEvent > RESTART_FADE_OUT_DELAY_MS)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(2.0f, CCamera::FADE_OUT);
        }

        if (TimeSinceEvent > RESTART_FADE_OUT_DELAY_MS && !TheCamera.m_bFading)
        {
            CVector Temp;

            if (!IsCoopGameGoingOn())
            {
                if (bPenaltyForDeathApplies)
                {
                    if (pPlayerInfo->bFreeHealthCare)
                    {
                        pPlayerInfo->bFreeHealthCare = false;
                    }
                    else
                    {
                        if (pPlayerInfo->Score > 0)
                        {
                            pPlayerInfo->Score = MAX(0, pPlayerInfo->Score - SCORE_PENALTY);
                        }
                    }
                }
            }

            pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            GameState = GAMESTATE_PLAYING;

            if (pPlayerInfo->pPed->m_nPedFlags.bInVehicle && pPlayerInfo->pPed->m_pMyVehicle)
            {
                if (pPlayerInfo->pPed->m_pMyVehicle->pDriver == pPlayerInfo->pPed)
                {
                    TIDYREF(pPlayerInfo->pPed->m_pMyVehicle->pDriver,
                            (CEntity **)&pPlayerInfo->pPed->m_pMyVehicle->pDriver);
                    pPlayerInfo->pPed->m_pMyVehicle->pDriver = NULL;

                    if (pPlayerInfo->pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                    {
                        pPlayerInfo->pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    }
                }
                else
                {
                    pPlayerInfo->pPed->m_pMyVehicle->RemovePassenger(pPlayerInfo->pPed);
                }
            }

            CMessages::ClearMessages(false);
            CHud::SetHelpMessage(NULL, NULL, true, false, false, 0);
            CCarCtrl::ClearInterestingVehicleList();
            CGarages::CloseHideOutGaragesBeforeSave();
            CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RADIUS, true);

            vCurrentPos = pPlayerInfo->pPed->GetPosition();
            if (pPlayerInfo->pPed->m_pLastEntryExit)
            {
                pPlayerInfo->pPed->m_pLastEntryExit->GetPositionRelativeToOutsideWorld(vCurrentPos);
            }

            CRestart::FindClosestHospitalRestartPoint(vCurrentPos, &Temp, &NewHeading);

            if (IsCoopGameGoingOn())
            {
                Temp = vec2PlayerStartLocation;
                NewHeading = RADTODEG(f2PlayerStartHeading);
                RestorePedsWeapons(FindPlayerPed(0));
            }
            Remove2ndPlayerIfPresent();

            PassTime(RESTART_PASS_TIME_MINUTES);

            CWorld::Players[CWorld::PlayerInFocus].TimeLastEaten = 0;

            RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, Temp, NewHeading);

            SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
            TheCamera.ResetCamShakeForce();
            TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
            CPad::GetPad(0)->StopShaking(0);

            CReferences::RemoveReferencesToPlayer();

            CCarCtrl::CountDownToCarsAtStart = RESTART_COUNTDOWN_TO_CARS_AND_PEDS;
            CPopulation::m_CountDownToPedsAtStart = RESTART_COUNTDOWN_TO_CARS_AND_PEDS;
            CPopulation::m_bIsHospital = true;

            CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;

            if (CRestart::bFadeInAfterNextDeath)
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(RESTART_FADE_IN_TIME, CCamera::FADE_IN);
            }
            else
            {
                CRestart::bFadeInAfterNextDeath = true;
            }
        }
        break;
    }
    case GAMESTATE_ARREST:
    {
        CWeaponEffects::ClearCrossHairs();

        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfLastEvent;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfLastEvent;

        if (OldTimeSinceEvent <= RESTART_FADE_OUT_DELAY_MS && TimeSinceEvent > RESTART_FADE_OUT_DELAY_MS)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(2.0f, CCamera::FADE_OUT);
        }

        // once per arrest off a mission: one time in four, status 1 and the next of the 28 bust messages (1-28),
        // else status 2
        if (!CTheScripts::IsPlayerOnAMission() && !pPlayerInfo->m_nBustedAudioStatus)
        {
            Int32 RandomInt = CGeneral::GetRandomNumberInRange(0, 4);
            if (RandomInt == 0)
            {
                pPlayerInfo->m_nBustedAudioStatus = 1;
                pPlayerInfo->m_nLastBustMessageNumber = (pPlayerInfo->m_nLastBustMessageNumber % 28) + 1;
            }
            else
            {
                pPlayerInfo->m_nBustedAudioStatus = 2;
            }
        }

        if (TimeSinceEvent >= BUSTED_RESTART_DELAY_MS && !TheCamera.m_bFading)
        {
            CVector Temp;

            pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            GameState = GAMESTATE_PLAYING;

            if (!IsCoopGameGoingOn())
            {
                Int32 Bribe;
                switch (pPlayerInfo->PlayerPedData.m_Wanted->m_WantedLevel)
                {
                case WANTED_LEVEL2:
                    Bribe = 200;
                    break;
                case WANTED_LEVEL3:
                    Bribe = 400;
                    break;
                case WANTED_LEVEL4:
                    Bribe = 600;
                    break;
                case WANTED_LEVEL5:
                    Bribe = 900;
                    break;
                case WANTED_LEVEL6:
                    Bribe = 1500;
                    break;
                default:
                    Bribe = 100;
                    break;
                }

                if (bPenaltyForArrestApplies)
                {
                    if (pPlayerInfo->bGetOutOfJailFree)
                    {
                        pPlayerInfo->bGetOutOfJailFree = false;
                    }
                    else
                    {
                        if (pPlayerInfo->Score > 0)
                        {
                            pPlayerInfo->Score = MAX(pPlayerInfo->Score - Bribe, 0);
                        }
                        pPlayerInfo->pPed->ClearWeapons();
                    }
                }
            }

            if (pPlayerInfo->pPed->m_nPedFlags.bInVehicle && pPlayerInfo->pPed->m_pMyVehicle)
            {
                if (pPlayerInfo->pPed->m_pMyVehicle->pDriver == pPlayerInfo->pPed)
                {
                    TIDYREF(pPlayerInfo->pPed->m_pMyVehicle->pDriver,
                            (CEntity **)&pPlayerInfo->pPed->m_pMyVehicle->pDriver);
                    pPlayerInfo->pPed->m_pMyVehicle->pDriver = NULL;

                    if (pPlayerInfo->pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                    {
                        pPlayerInfo->pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    }
                }
                else
                {
                    pPlayerInfo->pPed->m_pMyVehicle->RemovePassenger(pPlayerInfo->pPed);
                }
            }

            CMessages::ClearMessages(false);
            CHud::SetHelpMessage(NULL, NULL, true, false, false, 0);
            CCarCtrl::ClearInterestingVehicleList();
            CGarages::CloseHideOutGaragesBeforeSave();
            CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RADIUS, true);

            vCurrentPos = pPlayerInfo->pPed->GetPosition();
            if (pPlayerInfo->pPed->m_pLastEntryExit)
            {
                pPlayerInfo->pPed->m_pLastEntryExit->GetPositionRelativeToOutsideWorld(vCurrentPos);
            }

            CRestart::FindClosestPoliceRestartPoint(vCurrentPos, &Temp, &NewHeading);

            if (IsCoopGameGoingOn())
            {
                Temp = vec2PlayerStartLocation;
                NewHeading = RADTODEG(f2PlayerStartHeading);
                RestorePedsWeapons(FindPlayerPed(0));
            }
            Remove2ndPlayerIfPresent();

            PassTime(RESTART_PASS_TIME_MINUTES);

            RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, Temp, NewHeading);

            SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
            TheCamera.ResetCamShakeForce();
            TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
            CPad::GetPad(0)->StopShaking(0);

            CReferences::RemoveReferencesToPlayer();

            CCarCtrl::CountDownToCarsAtStart = RESTART_COUNTDOWN_TO_CARS_AND_PEDS;
            CPopulation::m_CountDownToPedsAtStart = RESTART_COUNTDOWN_TO_CARS_AND_PEDS;

            CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;

            if (CRestart::bFadeInAfterNextArrest)
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(RESTART_FADE_IN_TIME, CCamera::FADE_IN);
            }
            else
            {
                CRestart::bFadeInAfterNextArrest = true;
            }
        }
        break;
    }
    case GAMESTATE_FAILEDMISSION:
    case GAMESTATE_PASSEDMISSION:
    {
        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfLastEvent;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfLastEvent;

        if (OldTimeSinceEvent <= RESTART_FADE_OUT_DELAY_MS && TimeSinceEvent > RESTART_FADE_OUT_DELAY_MS)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(2.0f, CCamera::FADE_OUT);
        }

        if (TimeSinceEvent > RESTART_FADE_OUT_DELAY_MS && !TheCamera.m_bFading)
        {
            CVector Temp;

            pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            GameState = GAMESTATE_PLAYING;

            if (pPlayerInfo->pPed->m_nPedFlags.bInVehicle && pPlayerInfo->pPed->m_pMyVehicle)
            {
                if (pPlayerInfo->pPed->m_pMyVehicle->pDriver == pPlayerInfo->pPed)
                {
                    TIDYREF(pPlayerInfo->pPed->m_pMyVehicle->pDriver,
                            (CEntity **)&pPlayerInfo->pPed->m_pMyVehicle->pDriver);
                    pPlayerInfo->pPed->m_pMyVehicle->pDriver = NULL;

                    if (pPlayerInfo->pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                    {
                        pPlayerInfo->pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    }
                }
                else
                {
                    pPlayerInfo->pPed->m_pMyVehicle->RemovePassenger(pPlayerInfo->pPed);
                }
            }

            CMessages::ClearMessages(false);
            CCarCtrl::ClearInterestingVehicleList();
            CGarages::CloseHideOutGaragesBeforeSave();
            CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RADIUS, true);

            vCurrentPos = pPlayerInfo->pPed->GetPosition();
            if (pPlayerInfo->pPed->m_pLastEntryExit)
            {
                pPlayerInfo->pPed->m_pLastEntryExit->GetPositionRelativeToOutsideWorld(vCurrentPos);
            }

            CRestart::FindClosestPoliceRestartPoint(vCurrentPos, &Temp, &NewHeading);

            if (IsCoopGameGoingOn())
            {
                Temp = vec2PlayerStartLocation;
                NewHeading = RADTODEG(f2PlayerStartHeading);
                RestorePedsWeapons(FindPlayerPed(0));
            }
            Remove2ndPlayerIfPresent();

            RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, Temp, NewHeading);

            SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
            TheCamera.ResetCamShakeForce();
            TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
            CPad::GetPad(0)->StopShaking(0);

            CReferences::RemoveReferencesToPlayer();

            CCarCtrl::CountDownToCarsAtStart = RESTART_COUNTDOWN_TO_CARS_AND_PEDS;
            CPopulation::m_CountDownToPedsAtStart = RESTART_COUNTDOWN_TO_CARS_AND_PEDS;

            CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;

            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(RESTART_FADE_IN_TIME, CCamera::FADE_IN);
        }
        break;
    }
    }

    if (bLimitPlayerDistance && CWorld::Players[0].pPed && CWorld::Players[1].pPed)
    {
        CVector VecToOther;
        float PlayerDist;

        PlayerDist =
            CMaths::Sqrt((CWorld::Players[0].pPed->GetPosition().x - CWorld::Players[1].pPed->GetPosition().x) *
                             (CWorld::Players[0].pPed->GetPosition().x - CWorld::Players[1].pPed->GetPosition().x) +
                         (CWorld::Players[0].pPed->GetPosition().y - CWorld::Players[1].pPed->GetPosition().y) *
                             (CWorld::Players[0].pPed->GetPosition().y - CWorld::Players[1].pPed->GetPosition().y));

        if (PlayerDist > MaxPlayerDistance)
        {
            VecToOther = CWorld::Players[1].pPed->GetPosition() - CWorld::Players[0].pPed->GetPosition();
            VecToOther.Normalise();

            StopPlayerMovingFromDirection(0, VecToOther);
            VecToOther = -VecToOther;
            StopPlayerMovingFromDirection(1, VecToOther);
        }
    }
}

void CGameLogic::ForceDeathRestart()
{
    CPlayerInfo *pPlayerInfo = &CWorld::Players[CWorld::PlayerInFocus];

    pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_HASDIED;
    GameState = GAMESTATE_DEATH;
    TimeOfLastEvent = CTimer::GetTimeInMilliseconds() - 3001;  // past Update's 3 s wait (and its fade: done here)
    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(4.0f, CCamera::FADE_OUT);
}

void CGameLogic::StopPlayerMovingFromDirection(Int32 Player, CVector VecToOther)
{
    CPhysical *pPlayerPhysical = CWorld::Players[Player].pPed;
    float DotPr;
    CVector Speed;

    if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle && CWorld::Players[Player].pPed->m_pMyVehicle)
    {
        pPlayerPhysical = CWorld::Players[Player].pPed->m_pMyVehicle;
    }
    else if (!CWorld::Players[Player].pPed->GetIsStanding() &&
             !CWorld::Players[Player].pPed->GetPedIntelligence()->GetTaskJetPack())
    {
        return;
    }

    VecToOther.z = MAX(VecToOther.z, 0.0f);

    Speed = pPlayerPhysical->GetMoveSpeed();
    DotPr = DotProduct(Speed, VecToOther);
    if (DotPr < 0.0f)
    {
        Speed -= DotPr * VecToOther;
    }
    pPlayerPhysical->SetMoveSpeed(Speed);
}

bool CGameLogic::IsPlayerAllowedToGoInThisDirection(CPlayerPed *pPlayerPed, CVector Dir, float fExtraDist)
{
    if (!IsCoopGameGoingOn() || !bLimitPlayerDistance)
        return true;

    if (n2PlayerPedInFocus <= 1)
    {
        if (CWorld::Players[n2PlayerPedInFocus].pPed == pPlayerPed)
            return true;

        CVector vecThisPedsHead(0.0f, 0.0f, 0.2f);
        pPlayerPed->GetTransformedBonePosition(vecThisPedsHead, BONETAG_HEAD, false);

        if (!pPlayerPed->GetIsOnScreen() ||
            !CWorld::GetIsLineOfSightClear(*TheCamera.GetGameCamPosition(), vecThisPedsHead, true, false, false, false,
                                           false, true, false))
            return false;
    }

    float PlayerDist =
        CMaths::Sqrt((CWorld::Players[0].pPed->GetPosition().x - CWorld::Players[1].pPed->GetPosition().x) *
                         (CWorld::Players[0].pPed->GetPosition().x - CWorld::Players[1].pPed->GetPosition().x) +
                     (CWorld::Players[0].pPed->GetPosition().y - CWorld::Players[1].pPed->GetPosition().y) *
                         (CWorld::Players[0].pPed->GetPosition().y - CWorld::Players[1].pPed->GetPosition().y));

    if (PlayerDist < MaxPlayerDistance + fExtraDist)
        return true;

    float DotPr = DotProduct(Dir, CWorld::Players[0].pPed->GetPosition() - CWorld::Players[1].pPed->GetPosition());

    if (CWorld::Players[0].pPed == pPlayerPed)
    {
        return DotPr < 0.0f;
    }
    return DotPr > 0.0f;
}

bool CGameLogic::IsPlayerUse2PlayerControls(CPlayerPed *pPlayerPed)
{
    if (!IsCoopGameGoingOn())
        return false;

    if (n2PlayerPedInFocus == 2)
        return true;

    return CWorld::Players[n2PlayerPedInFocus].pPed != pPlayerPed;
}

bool CGameLogic::IsCoopGameGoingOn()
{
    return CWorld::Players[0].pPed && CWorld::Players[1].pPed;
}

bool CGameLogic::IsScriptCoopGameGoingOn()
{
    return bScriptCoopGameGoingOn;
}

void CGameLogic::Remove2ndPlayerIfPresent()
{
    if (CWorld::Players[1].pPed)
    {
        CWorld::Remove(CWorld::Players[1].pPed);
        delete CWorld::Players[1].pPed;
        CWorld::Players[1].pPed = NULL;

        CClothes::RebuildPlayer(CWorld::Players[0].pPed, false);
        CWorld::Players[0].pPed->m_nPedFlags.CantBeKnockedOffBike = KNOCKOFFBIKE_DEFAULT;
    }
    n2PlayerPedInFocus = 2;
}

bool CGameLogic::Disable2ndControllerForDebug()
{
    return true;
}

void CGameLogic::SortOutStreamingAndMemory(const CVector &posn, float heading)
{
    CTimer::Stop();
    float farClip = CTimeCycle::FindFarClipForCoors(posn);
    RwCameraSetFarClipPlane(TheCamera, farClip);
    CStreaming::FlushRequestList();
    CStreaming::DeleteRwObjectsAfterDeath(posn);
    CStreaming::RemoveUnusedModelsInLoadedList();
    CGame::DrasticTidyUpMemory(true);
    CStreaming::LoadSceneCollision(posn);
    CRenderer::RequestObjectsInDirection(posn, heading, STRFLAG_LOADSCENE);
    CStreaming::LoadScene(posn);
    CTimer::Update();
}

void CGameLogic::RestorePlayerStuffDuringResurrection(CPlayerPed *pPlayerPed, CVector NewCoors, float NewHeading)
{
    CPlayerInfo *pPlayer;

    ClearSkip(false);

    if (pPlayerPed->m_nHealth <= 0.0f)
        CStats::UpdateStatsOnRespawn();

    pPlayer = pPlayerPed->GetPlayerInfoForThisPlayerPed();
    pPlayerPed->m_nHealth = pPlayer->MaxHealth;
    pPlayerPed->m_nArmour = 0.0f;
    pPlayerPed->m_nFlags.bIsVisible = true;
    pPlayerPed->m_nTimeOfDeath = 0;
    pPlayerPed->m_nPedFlags.bDoBloodyFootprints = false;
    pPlayerPed->m_nPhysicalFlags.bRenderScorched = false;

    pPlayerPed->GetPlayerData()->m_nDrunkenness = 0;
    pPlayerPed->GetPlayerData()->m_bFadeDrunkenness = false;
    CMBlur::ClearDrunkBlur();
    pPlayerPed->GetPlayerData()->m_nDrugLevel = 0;

    pPlayerPed->ClearAdrenaline();
    pPlayerPed->ResetSprintEnergy();

    if (pPlayerPed->m_pFire)
    {
        pPlayerPed->m_pFire->m_bCreatedByScript = false;
        pPlayerPed->m_pFire->Extinguish();
        pPlayerPed->m_pFire = NULL;
    }

    pPlayerPed->m_PedAudioEntity.TurnOffJetPack();

    pPlayerPed->m_nPedFlags.bInVehicle = false;
    TIDYREF(pPlayerPed->m_pMyVehicle, (CEntity **)&pPlayerPed->m_pMyVehicle);
    pPlayerPed->m_pMyVehicle = NULL;

    pPlayerPed->GetPlayerWanted()->Reset();

    pPlayerPed->RestartNonPartialAnims();

    pPlayer->MakePlayerSafe(false, 10000.0f);

    pPlayerPed->m_nFlags.bRemoveFromWorld = false;
    pPlayerPed->ClearWeaponTarget();
    pPlayerPed->SetInitialState(false);
    pPlayerPed->m_acquaintances = CPedType::GetPedTypeAcquaintances(pPlayerPed->GetPedType());

    CCarCtrl::ClearInterestingVehicleList();

    pPlayerPed->Teleport(NewCoors + CVector(0.0f, 0.0f, 1.0f), false);
    pPlayerPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);

    pPlayerPed->m_fCurrentHeading = DEGTORAD(NewHeading);
    pPlayerPed->m_fDesiredHeading = pPlayerPed->m_fCurrentHeading;
    pPlayerPed->SetHeading(DEGTORAD(NewHeading));

    CTheScripts::ClearSpaceForMissionEntity(NewCoors, pPlayerPed);
    CWorld::ClearExcitingStuffFromArea(NewCoors, RESTART_CLEAR_AREA_RADIUS, true);
    pPlayerPed->RestoreHeadingRate();

    pPlayerPed->SetAreaCode(AREA_MAIN_MAP);
    pPlayerPed->m_pLastEntryExit = NULL;
    CEntryExitManager::ClearEntryExitStack();

    CGame::currArea = AREA_MAIN_MAP;
    CPopulation::bInPoliceStation = false;
    CStreaming::RemoveBuildingsNotInArea(AREA_MAIN_MAP);

    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
    TheCamera.RestoreWithJumpCut();

    CReferences::RemoveReferencesToPlayer();
    CGarages::PlayerArrestedOrDied();
    CStats::SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);

    CShopping::RemoveLoadedShop();

    CWorld::Remove(pPlayerPed);
    CWorld::Add(pPlayerPed);

    CHud::ResetWastedText();

    CStreaming::StreamZoneModels(NewCoors);
    CPostEffects::m_waterEnable = false;

    CTimeCycle::StopExtraColour(false);
    CPostEffects::EffectsOff();

    bool bRebuildPlayer = false;
    CPedClothesDesc *pClothes = pPlayerPed->GetPlayerData()->m_pClothes;

    if (pClothes->GetModel(CLOTHES_EXTRA1))
    {
        pClothes->SetTextureAndModel((UInt32)0, (UInt32)0, CLOTHES_TEX_EXTRA1);
        CClothes::RebuildPlayer(pPlayerPed, false);
    }
    else
        CClothes::RebuildPlayerIfNeeded(pPlayerPed);

    CAudioZones::Update(true, NewCoors);
    AudioEngine.StopPoliceScanner(true);
    CWaterLevel::FindNearestWaterAndItsFlow();
    TheCamera.DistanceToWater = 99999.9f;
}

void CGameLogic::PassTime(UInt32 GameMinutes)
{
    Int32 Minutes = CClock::GetGameClockMinutes() + GameMinutes;
    Int32 Hours = CClock::GetGameClockHours();
    int32 Days = CClock::CurrentDay;

    while (Minutes >= 60)
    {
        Minutes -= 60;
        Hours++;
    }

    while (Hours >= 24)
    {
        Hours -= 24;
        Days++;
        if (Days > 7)
            Days = 1;
        CStats::IncrementStat(DAYS_PASSED, 1.0f);
    }

    CClock::SetGameClock(Hours, Minutes, Days);
    CPickups::PassTime(GameMinutes * 1000);
}

void CGameLogic::SetUpSkip(CVector DestCoors, float DestOrientation, bool bAfterMission, CVehicle *pSpecificVehicle,
                           bool bScriptToFinish)
{
    ClearSkip(false);

    SkipState = bAfterMission ? SK_READY_TO_GO_AFTER_MISSION : SK_READY_TO_GO;
    SkipDestination = DestCoors;
    SkipDestinationOrientation = DestOrientation;
    SkipTimer = CTimer::GetTimeInMilliseconds();
    SkipVehicle = pSpecificVehicle;
    if (pSpecificVehicle)
        REGREF(pSpecificVehicle, (CEntity **)&SkipVehicle);
    SkipToBeFinishedByScript = bScriptToFinish;
}

void CGameLogic::ClearSkip(bool bLeaveAfterMission)
{
    if (SkipState == SK_READY_TO_GO_AFTER_MISSION && bLeaveAfterMission)
        return;

    if (SkipState == SK_FADEOUT)
    {
        TheCamera.SetFadeColour(0, 0, 0);
        TheCamera.Fade(0.5f, CCamera::FADE_IN);
    }

    SkipState = SK_INACTIVE;

    CPad::GetPad(0)->EnableControlsShortCut();
}

bool CGameLogic::SkipCanBeActivated()
{
    if (CGame::currArea != AREA_MAIN_MAP)
        return false;

    if (TheCamera.m_bFading)
        return false;

    if (SkipState == SK_READY_TO_GO_AFTER_MISSION || SkipState == SK_READY_TO_GO)
    {
        if (FindPlayerVehicle(-1, false) && (!SkipVehicle || SkipVehicle == FindPlayerVehicle(-1, false)))
        {
            if (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BIKE ||
                FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_CAR ||
                FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK ||
                FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_QUADBIKE ||
                FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BMX)
                return true;
        }
    }
    if (SkipState == SK_READY_TO_GO_AFTER_MISSION && FindPlayerPed(-1)->GetPedIntelligence()->GetTaskSwim())
        return true;

    return false;
}

void CGameLogic::UpdateSkip()
{
    if (SkipState == SK_READY_TO_GO && (FindPlayerCoors(-1) - SkipDestination).Magnitude2D() < SKIP_DESTINATION_DIST)
    {
        SkipState = SK_INACTIVE;
    }

    if ((SkipState == SK_READY_TO_GO || SkipState == SK_READY_TO_GO_AFTER_MISSION) &&
        CTimer::GetTimeInMilliseconds() > SkipTimer + SKIP_TIMEOUT_MS)
    {
        SkipState = SK_INACTIVE;
    }

    // SK_READY_TO_GO(_AFTER_MISSION) while a trip skip is on offer (SetUpSkip; it lapses after 35 s or near the
    // destination); SK_FADEOUT once it was taken: teleport when SkipTimer passes, then SK_FADEIN (back to SK_INACTIVE
    // 1.5 s later) or, when the script finishes the skip, SK_WAITING_FOR_SCRIPT_TO_FADE_IN (until
    // IsSkipWaitingForScriptToFadeIn is asked)
    switch (SkipState)
    {
    case SK_INACTIVE:  // empty: gives the switch the original's case-list order (literal pool); the value (0 or 5) is
        // unconfirmed
        break;
    case SK_READY_TO_GO:
    case SK_READY_TO_GO_AFTER_MISSION:
        SkipCanBeActivated();
        break;
    case SK_FADEOUT:
        if (CTimer::GetTimeInMilliseconds() > SkipTimer)
        {
            float Distance = 0.0f;
            CVector2D Temp;

            CTimer::Suspend();
            CStreaming::LoadSceneCollision(SkipDestination);
            CStreaming::LoadScene(SkipDestination);
            Distance = (SkipDestination - FindPlayerCoors(-1)).Magnitude2D();

            if (FindPlayerVehicle(-1, false))
            {
                CTheScripts::ClearSpaceForMissionEntity(SkipDestination, FindPlayerVehicle(-1, false));
                FindPlayerVehicle(-1, false)->Teleport(SkipDestination, false);
                FindPlayerVehicle(-1, false)->SetHeading(DEGTORAD(SkipDestinationOrientation));
                if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                {
                    ((CBike *)FindPlayerVehicle(-1, false))->PlaceOnRoadProperly();
                }
                else if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    ((CAutomobile *)FindPlayerVehicle(-1, false))->PlaceOnRoadProperly();
                }
                FindPlayerVehicle(-1, false)->SetMoveSpeed(FindPlayerVehicle(-1, false)->GetMatrix().GetForward() *
                                                           0.4f);
                TheCamera.Cams[TheCamera.ActiveCam].Beta = FindPlayerVehicle(-1, false)->GetHeading() - HALFPI;
            }
            else
            {
                CTheScripts::ClearSpaceForMissionEntity(SkipDestination, FindPlayerPed(-1));
                FindPlayerPed(-1)->Teleport(SkipDestination, false);
                FindPlayerPed(-1)->GetPosition().z =
                    CWorld::FindGroundZForCoord(SkipDestination.x, SkipDestination.y) + 1.0f;
            }

            SkipTimer = CTimer::GetTimeInMilliseconds() + 1500;
            CHud::SetMessage(NULL);
            CTimer::Resume();
            PassTime(Distance / 20.0f + 23.0f);
            if (SkipToBeFinishedByScript)
            {
                SkipState = SK_WAITING_FOR_SCRIPT_TO_FADE_IN;
                CPad::GetPad(0)->EnableControlsShortCut();
            }
            else
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(1.5f, CCamera::FADE_IN);
                SkipState = SK_FADEIN;
            }
        }
        break;
    case SK_FADEIN:
        if (CTimer::GetTimeInMilliseconds() > SkipTimer)
        {
            SkipState = SK_INACTIVE;
            CPad::GetPad(0)->EnableControlsShortCut();
        }
        break;
    }
}

bool CGameLogic::IsSkipWaitingForScriptToFadeIn()
{
    if (SkipState == SK_WAITING_FOR_SCRIPT_TO_FADE_IN)
    {
        SkipState = SK_INACTIVE;
        return true;
    }
    return false;
}

bool CGameLogic::IsPointWithinLineArea(CVector *pPointArray, Int32 NumPoints, CVector TestPoint)
{
    Int32 NumTimesLineCrossed = 0;

    for (Int32 C = 0; C < NumPoints; C++)
    {
        if (CCollision::Test2DLineAgainst2DLine(TestPoint.x, TestPoint.y, 1000000.0f, 0.0f, pPointArray[C].x,
                                                pPointArray[C].y, pPointArray[(C + 1) % NumPoints].x - pPointArray[C].x,
                                                pPointArray[(C + 1) % NumPoints].y - pPointArray[C].y))
            NumTimesLineCrossed++;
    }

    return NumTimesLineCrossed & 1;
}

static CVector AreaSanFran[9] = {
    CVector(28.0f, -3000.0f, 0.0f),   CVector(-30.0f, -1280.0f, 0.0f),  CVector(-148.0f, -911.0f, 0.0f),
    CVector(-487.0f, -372.0f, 0.0f),  CVector(-1028.0f, -424.0f, 0.0f), CVector(-1145.0f, 479.0f, 0.0f),
    CVector(-1461.0f, 1488.0f, 0.0f), CVector(-3000.0f, 1668.0f, 0.0f), CVector(-3000.0f, -3000.0f, 0.0f),
};

static CVector AreaLasVegas[10] = {
    CVector(3000.0f, 535.0f, 0.0f),   CVector(1759.0f, 576.0f, 0.0f),   CVector(989.0f, 693.0f, 0.0f),
    CVector(-128.0f, 490.0f, 0.0f),   CVector(-845.0f, 707.0f, 0.0f),   CVector(-1477.0f, 1677.0f, 0.0f),
    CVector(-2154.0f, 2497.0f, 0.0f), CVector(-2971.0f, 2180.0f, 0.0f), CVector(-3000.0f, 3000.0f, 0.0f),
    CVector(3000.0f, 3000.0f, 0.0f),
};

void CGameLogic::SetPlayerWantedLevelForForbiddenTerritories(bool bAlways)
{
    if (bAlways || (CTimer::m_FrameCounter & 31) == 18)
    {
        if (FindPlayerCoors(-1).z > ABOVE_MAP_Z)
            return;

        if (FindPlayerPed(-1)->GetPedIntelligence()->GetTaskSwim())
            return;

        if (FindPlayerPed(-1)->GetWantedLevel() > WANTED_LEVEL3)
            return;

        if (CStats::GetStatValue(CITIES_PASSED) <= 1.0f)
        {
            if (IsPointWithinLineArea(AreaLasVegas, 10, FindPlayerCoors(-1)))
            {
                FindPlayerPed(-1)->SetWantedLevel(WANTED_LEVEL4);
                if (bAlways == true)
                    FindPlayerWanted(-1)->m_LastTimeWantedLevelChanged = 0;
            }
        }
        if (CStats::GetStatValue(CITIES_PASSED) <= 0.0f)
        {
            if (IsPointWithinLineArea(AreaSanFran, 9, FindPlayerCoors(-1)))
            {
                FindPlayerPed(-1)->SetWantedLevel(WANTED_LEVEL4);
                if (bAlways == true)
                    FindPlayerWanted(-1)->m_LastTimeWantedLevelChanged = 0;
            }
        }
    }
}

float CGameLogic::CalcDistanceToForbiddenTrainCrossing(CVector Point, CVector Forward, bool bIgnoreSpeed,
                                                       CVector *pVecToBarrier)
{
    float MinDistance = 100000.0f, Dist;
    CVector Bridge;

    // the train crossings on the borders the player may not cross yet (by CITIES_PASSED): the closest one ahead of
    // Point (any of them with bIgnoreSpeed), and the vector to it
    if (CStats::GetStatValue(CITIES_PASSED) == 0.0f)
    {
        Bridge = CVector(82.0f, -1021.0f, 0.0f);
        if (DotProduct(Bridge - Point, Forward) > 0.0f || bIgnoreSpeed == true)
        {
            Dist = (Point - Bridge).Magnitude2D();
            if (Dist < MinDistance)
            {
                MinDistance = Dist;
                *pVecToBarrier = Bridge - Point;
            }
        }
    }

    if (CStats::GetStatValue(CITIES_PASSED) == 1.0f)
    {
        Bridge = CVector(-1568.0f, 537.0f, 0.0f);
        if (DotProduct(Bridge - Point, Forward) > 0.0f || bIgnoreSpeed == true)
        {
            Dist = (Point - Bridge).Magnitude2D();
            if (Dist < MinDistance)
            {
                MinDistance = Dist;
                *pVecToBarrier = Bridge - Point;
            }
        }
    }

    if (CStats::GetStatValue(CITIES_PASSED) <= 1.0f)
    {
        Bridge = CVector(2770.0f, 277.0f, 0.0f);
        if (DotProduct(Bridge - Point, Forward) > 0.0f || bIgnoreSpeed == true)
        {
            Dist = (Point - Bridge).Magnitude2D();
            if (Dist < MinDistance)
            {
                MinDistance = Dist;
                *pVecToBarrier = Bridge - Point;
            }
        }
    }

    return MinDistance;
}

Int32 CGameLogic::FindCityClosestToPoint(CVector Point)
{
    float NearestDist = (Point - CVector(1670.0f, -1137.0f, 0.0f)).Magnitude2D();
    Int32 NearestCity = LEVEL_LOSANGELES;

    float TestDist = (Point - CVector(2161.0f, 2140.0f, 0.0f)).Magnitude2D();
    if (TestDist < NearestDist)
    {
        NearestDist = TestDist;
        NearestCity = LEVEL_LASVEGAS;
    }

    TestDist = (Point - CVector(-1810.0f, 884.0f, 0.0f)).Magnitude2D();
    if (TestDist < NearestDist)
    {
        NearestDist = TestDist;
        NearestCity = LEVEL_SANFRANCISCO;
    }

    return NearestCity;
}

bool CGameLogic::LaRiotsActiveHere()
{
    if (FindPlayerCoors(-1).z > ABOVE_MAP_Z)
        return false;

    if (CCheat::IsCheatActive(CCheat::RIOT_CHEAT))
        return true;

    if (!gbLARiots)
        return false;

    CVector TestCoors = FindPlayerCoors(-1);
    if (TestCoors.x > 1620.0f && TestCoors.x < 2824.0f && TestCoors.y > -2178.0f && TestCoors.y < -1067.0f)
        return true;
    if (TestCoors.x > 157.0f && TestCoors.x < 1630.0f && TestCoors.y > -1950.0f && TestCoors.y < -1192.0f)
        return true;

    return false;
}

void CGameLogic::DoWeaponStuffAtStartOf2PlayerGame(bool bGivePlayer2Weapons)
{
    StorePedsWeapons(FindPlayerPed(0));

    if (bGivePlayer2Weapons == true)
    {
        for (Int32 Slot = 0; Slot < NUM_WEAPON_SLOTS; Slot++)
        {
            if (FindPlayerPed(0)->m_WeaponSlots[Slot].m_eWeaponType)
            {
                FindPlayerPed(1)->GiveWeapon(FindPlayerPed(0)->m_WeaponSlots[Slot].m_eWeaponType,
                                             FindPlayerPed(0)->m_WeaponSlots[Slot].m_nAmmoTotal, true);
            }
        }

        FindPlayerPed(0)->PickWeaponAllowedFor2Player();
        FindPlayerPed(1)->GetPlayerData()->m_nChosenWeapon = FindPlayerPed(0)->GetPlayerData()->m_nChosenWeapon;
    }
}

void CGameLogic::StorePedsWeapons(CPed *pPed)
{
    for (Int32 Slot = 0; Slot < NUM_WEAPON_SLOTS; Slot++)
        SavedWeaponSlots[Slot] = pPed->m_WeaponSlots[Slot];
}

void CGameLogic::RestorePedsWeapons(CPed *pPed)
{
    pPed->ClearWeapons();

    Int32 Slot;

    for (Slot = 0; Slot < NUM_WEAPON_SLOTS; Slot++)
    {
        int32 id = CWeaponInfo::GetWeaponInfo(SavedWeaponSlots[Slot].m_eWeaponType, WEAPONSKILL_STD)->GetModelId();
        int32 id2 = CWeaponInfo::GetWeaponInfo(SavedWeaponSlots[Slot].m_eWeaponType, WEAPONSKILL_STD)->GetModelId2();

        // original bug: the second test checks id's model again, not id2's
        if ((id == -1 || CStreaming::HasModelLoaded(id)) && (id2 == -1 || CStreaming::HasModelLoaded(id)))
        {
            pPed->GiveWeapon(SavedWeaponSlots[Slot].m_eWeaponType, SavedWeaponSlots[Slot].m_nAmmoTotal, true);
        }
    }
}
