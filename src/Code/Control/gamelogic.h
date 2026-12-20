// Partial: from the DWARF; declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

#define NUM_WEAPON_SLOTS 13  // SavedWeaponSlots: name ours, not the original's (unconfirmed)

class CPed;
class CPlayerPed;
class CVector;
class CVehicle;
class CWeapon;

class CGameLogic
{
public:
    // From the DWARF: an anonymous enum in the original's CGameLogic (gamelogic.h line 32), GameState's values
    enum
    {
        GAMESTATE_PLAYING,
        GAMESTATE_DEATH,
        GAMESTATE_ARREST,
        GAMESTATE_FAILEDMISSION,
        GAMESTATE_PASSEDMISSION,
    };

    // From the DWARF: an anonymous enum in the original's CGameLogic (gamelogic.h line 88), SkipState's values
    enum
    {
        SK_INACTIVE,
        SK_READY_TO_GO,
        SK_FADEOUT,
        SK_FADEIN,
        SK_READY_TO_GO_AFTER_MISSION,
        SK_WAITING_FOR_SCRIPT_TO_FADE_IN,
    };

    static UInt8 ActivePlayers;
    static UInt8 GameState;
    static UInt32 TimeOfLastEvent;
    static bool bScriptCoopGameGoingOn;
    static CVector SkipDestination;
    static float SkipDestinationOrientation;
    static Int32 SkipState;
    static UInt32 SkipTimer;
    static CVehicle *SkipVehicle;
    static bool SkipToBeFinishedByScript;
    static bool bPenaltyForDeathApplies;
    static bool bPenaltyForArrestApplies;
    static Int32 NumAfterDeathStartPoints;
    static CVector AfterDeathStartPoints[16];
    static float AfterDeathStartPointOrientations[16];
    static CVector ShortCutDropOffForMission;
    static float ShortCutDropOffOrientationForMission;
    static bool MissionDropOffReadyToBeUsed;
    static bool bLimitPlayerDistance;
    static float MaxPlayerDistance;
    static bool bPlayersCannotTargetEachother;
    static bool bPlayersCanBeInSeparateCars;
    static CVector vec2PlayerStartLocation;
    static float f2PlayerStartHeading;
    static uint32 n2PlayerPedInFocus;
    static uint32 nPrintFocusHelpTimer;
    static uint32 nPrintFocusHelpCounter;
    static CWeapon SavedWeaponSlots[NUM_WEAPON_SLOTS];
    static void InitAtStartOfGame();
    static void ResetStuffUponResurrection();
    static void Update();
    static void ForceDeathRestart();
    static void StopPlayerMovingFromDirection(Int32 Player, CVector VecToOther);
    static bool IsPlayerAllowedToGoInThisDirection(CPlayerPed *pPlayerPed, CVector Dir, float fExtraDist);
    static bool IsPlayerUse2PlayerControls(CPlayerPed *pPlayerPed);
    static float FindNearestLegalDirection(CPlayerPed *, float);
    static bool IsCoopGameGoingOn();
    static bool IsScriptCoopGameGoingOn();
    static void Remove2ndPlayerIfPresent();
    static bool Disable2ndControllerForDebug();
    static void SortOutStreamingAndMemory(const CVector &posn, float heading);
    static void RestorePlayerStuffDuringResurrection(CPlayerPed *pPlayerPed, CVector NewCoors, float NewHeading);
    static void PlayerFailedCriticalMission();
    static void PassTime(UInt32 GameMinutes);
    static void SetUpSkip(CVector DestCoors, float DestOrientation, bool bAfterMission, CVehicle *pSpecificVehicle,
                          bool bScriptToFinish);
    static void ClearSkip(bool bLeaveAfterMission);
    static bool SkipCanBeActivated();
    static void UpdateSkip();
    static bool IsSkipWaitingForScriptToFadeIn();
    static bool Save();
    static bool Load();
    static bool IsPointWithinLineArea(CVector *pPointArray, Int32 NumPoints, CVector TestPoint);
    static void SetPlayerWantedLevelForForbiddenTerritories(bool bAlways);
    static float CalcDistanceToForbiddenTrainCrossing(CVector Point, CVector Forward, bool bIgnoreSpeed,
                                                      CVector *pVecToBarrier);
    static Int32 FindCityClosestToPoint(CVector Point);
    static bool LaRiotsActiveHere();
    static void DoWeaponStuffAtStartOf2PlayerGame(bool bGivePlayer2Weapons);
    static void StorePedsWeapons(CPed *pPed);
    static void RestorePedsWeapons(CPed *pPed);
};

// GameLogic.cpp globals (read by CCarCtrl::GenerateOneRandomCar)
extern bool gbLARiots;
extern bool gbLARiots_NoPoliceCars;
