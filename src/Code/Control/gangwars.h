#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CZone;
class CZoneInfo;

class CGangWars
{
public:
    // Gang indices (Gang1, Gang2, CZoneInfo::aGangStrengths) count from PEDTYPE_GANG1: 1 is the player's gang
    // (PEDTYPE_GANG2), 0 and 2 the enemy gangs that hold territory.

    // From the DWARF: two anonymous enums in the original's CGangWars (gangwars.h lines 59 and 61), State's and
    // State2's values
    enum
    {
        GW_INACTIVE,
        GW_CLEARINGSTREETS,
        GW_WAVE1,
        GW_WAIT_FOR_WAVE2,
        GW_WAVE2,
        GW_WAIT_FOR_WAVE3,
        GW_WAVE3,
    };
    enum
    {
        GW2_INACTIVE,
        GW2_WAITINGFORPLAYER,
        GW2_FIGHT,
    };

    static bool bGangWarsActive;
    static bool bTrainingMission;
    static Int32 ZoneInfoForTraining;
    static Int32 State;
    static UInt32 TimeStarted;
    static float Provocation;
    static CZoneInfo *pZoneInfoToFightOver;
    static CZone *pZoneToFightOver;
    static CVector CoorsOfPlayerAtStartOfWar;
    static Int32 Gang1;
    static Int32 Gang2;
    static Int32 WarFerocity;
    static UInt32 LastTimeInArea;
    static Int32 State2;
    static float TimeTillNextAttack;
    static CVector PointOfAttack;
    static Int32 FightTimer;
    static Int32 RadarBlip;
    static bool bPlayerIsCloseby;
    static bool bCanTriggerGangWarWhenOnAMission;
    static float TerritoryUnderControlPercentage;
    static float Difficulty;
    static Int32 NumSpecificZones;
    static Int32 aSpecificZones[6];
    static Int32 GangRatings[3];
    static Int32 GangRatingStrength[3];
    static bool bIsPlayerOnAMission;
    static void CheerVictory();
    static void InitAtStartOfGame();
    static void StartOffensiveGangWar();
    static void StartDefensiveGangWar();
    static void DoStuffWhenPlayerVictorious();
    static void Update();
    static void AddKillToProvocation(Int32 PedType);
    static bool DontCreateCivilians();
    static void EndGangWar(const bool bMakePedsWanderAway);
    static void ClearTheStreets();
    static void TellGangMembersTo(Int32 ToDoWhat);  // 0: attack the player, 1: go back to wandering
    static bool PedStreamedInForThisGang(Int32 Gang);
    static bool PickStreamedInPedForThisGang(Int32 Gang, Int32 *pMI);
    static bool CreateAttackWave(Int32 Ferocity, Int32 Number);
    static bool CreateDefendingGroup(Int32 Ferocity);
    static bool AttackWaveOvercome();
    static Int32 ReleasePedsInAttackWave(bool bKillAllBlips, const bool bMakePedsWanderAway);
    static void ReleaseCarsInAttackWave();
    static void SetGangWarsActive(bool bActive);
    static void SwitchGangWarsActive();
    static bool GangWarGoingOn();
    static bool GangWarFightingGoingOn();
    static bool MakePlayerGainInfluenceInZone(float Perc);
    static void MakeEnemyGainInfluenceInZone(Int32 Gang, Int32 Points);
    static void StrengthenPlayerInfluenceInZone(Int32 Amount);
    static bool DoesPlayerControlThisZone(CZoneInfo *pZoneInfo);
    static bool PickZoneToAttack();
    static void TellStreamingWhichGangsAreNeeded(Int32 *pRequiredGangs);
    static UInt32 CalculateTimeTillNextAttack();
    static float GetTerritoryUnderControlPercentage() { return TerritoryUnderControlPercentage; }
    static void UpdateTerritoryUnderControlPercentage();
    static bool CanPlayerStartAGangWarHere(CZoneInfo *pZoneToTest);
    static void ClearSpecificZonesToTriggerGangWar();
    static void SetSpecificZoneToTriggerGangWar(Int32 Zone);
    static bool Save();
    static bool Load();
};

class CGangWarsSaveStructure
{
public:
    bool m_bGangWarsActive;
    Int32 m_State;
    UInt32 m_TimeStarted;
    Int32 m_ZoneInfoToFightOver;
    Int32 m_ZoneToFightOver;
    CVector m_CoorsOfPlayerAtStartOfWar;
    Int32 m_Gang1;
    Int32 m_Gang2;
    Int32 m_WarFerocity;
    UInt32 m_LastTimeInArea;
    Int32 m_State2;
    float m_TimeTillNextAttack;
    CVector m_PointOfAttack;
    Int32 m_FightTimer;
    Int32 m_RadarBlip;
    bool m_bPlayerIsCloseby;
    float m_TerritoryUnderControlPercentage;
    float m_Difficulty;
    bool m_CanTriggerGangWarWhenOnAMission;
    bool m_bTrainingMission;
    Int32 m_ZoneInfoForTraining;
    void Construct();
    void Extract();
};
