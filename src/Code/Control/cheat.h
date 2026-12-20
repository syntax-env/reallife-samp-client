#pragma once

#include "../Core/dma.h"

class CVehicle;

// names ours, not the original's (unconfirmed):
#define CHEAT_STRING_LENGTH 30  // m_CheatString: the last keys typed, newest first
#define CHEAT_MIN_TESTED_LENGTH 5  // AddToCheatString tests the typed keys' prefixes longer than this

typedef void (*CheatFunction)();

class CCheat
{
public:
    static bool8 m_bHasPlayerCheated;
    static int m_nLastScriptBypasstime;
    static bool m_bShowMappings;
    static const char *CheatLabel[111];
protected:
    static bool8 m_aCheatsActive[111];
    static char m_CheatString[CHEAT_STRING_LENGTH];
    static uint32 m_aCheatHashKeys[111];
    static CheatFunction m_aCheatFunctions[111];
    static const char *m_aCheatStrings[111];
public:
    static void DoCheats();
    static void ResetCheats();
    static void AddToCheatString(char NewChar);
    static void ActivateCheat(uint32 ch)
    {
        if (m_aCheatFunctions[ch])
            m_aCheatFunctions[ch]();
        else
            m_aCheatsActive[ch] = !m_aCheatsActive[ch];
    }
    static bool8 IsCheatActive(uint32 ch) { return m_aCheatsActive[ch]; }
    static void ClearCheat(uint32 ch) { m_aCheatsActive[ch] = false; }
    // inline: the original has no out-of-line copy (CPopCycle::PedIsAcceptableInCurrentZone inlines it)
    static bool8 IsPopulationCheatActive()
    {
        return m_aCheatsActive[ELVISLIVES_CHEAT] || m_aCheatsActive[VILLAGEPEOPLE_CHEAT] ||
               m_aCheatsActive[BEACHPARTY_CHEAT] || m_aCheatsActive[GANGS_CHEAT] || m_aCheatsActive[NINJA_CHEAT] ||
               m_aCheatsActive[LOVECONQUERSALL_CHEAT] || m_aCheatsActive[FUNHOUSE_CHEAT] ||
               m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT];
    }
    // the body is from its inlined copies (CPlayerPed::MakeThisPedJoinOurGroup)
    static bool8 IsRecruitCheatActive()
    {
        return m_aCheatsActive[RECRUITME_CHEAT] || m_aCheatsActive[RECRUITME_AK47_CHEAT] ||
               m_aCheatsActive[RECRUITME_ROCKET_CHEAT];
    }
    static void HealthCheat();
    static CVehicle *VehicleCheat(int32 modelId);
    static void WeaponCheat1();
    static void WeaponCheat2();
    static void WeaponCheat3();
    static void WeaponCheat4();
    static void TimeTravelCheat();
    static void ScriptBypassCheat();
    static void ShowMappingsCheat();
    static void TogglePlayerInvincibility();
    static void ToggleShowTapToTarget();
    static void ToggleShowTargeting();
    static void MoneyArmourHealthCheat();
    static void WantedLevelUpCheat();
    static void WantedLevelDownCheat();
    static void SunnyWeatherCheat();
    static void ExtraSunnyWeatherCheat();
    static void CloudyWeatherCheat();
    static void RainyWeatherCheat();
    static void FoggyWeatherCheat();
    static void FastTimeCheat();
    static void SlowTimeCheat();
    static void MayhemCheat();
    static void EverybodyAttacksPlayerCheat();
    static void TankCheat();
    static void StockCarCheat();
    static void StockCar2Cheat();
    static void StockCar3Cheat();
    static void StockCar4Cheat();
    static void HearseCheat();
    static void LovefistCheat();
    static void TrashmasterCheat();
    static void GolfcartCheat();
    static void BlowUpCarsCheat();
    static void PinkCarsCheat();
    static void BlackCarsCheat();
    static void ShowChaseStatCheat();
    static void SuicideCheat();
    static void FatCheat();
    static void MuscleCheat();
    static void TheGamblerCheat();
    static void SkinnyCheat();
    static void ElvisLivesCheat();
    static void VillagePeopleCheat();
    static void BeachPartyCheat();
    static void GangsCheat();
    static void GangLandCheat();
    static void NinjaCheat();
    static void LoveConquersAllCheat();
    static void AllCarsAreShitCheat();
    static void AllCarsAreGreatCheat();
    static void FlyboyCheat();
    static void VortexCheat();
    static void FixCarCheat();
    static void MidnightCheat();
    static void DuskCheat();
    static void StormCheat();
    static void SandstormCheat();
    static void PredatorCheat();
    static void ParachuteCheat();
    static void JetpackCheat();
    static void NotWantedCheat();
    static void WantedCheat();
    static void RiotCheat();
    static void FunhouseCheat();
    static void AdrenalineCheat();
    static void DrivebyCheat();
    static void CountrysideInvasionCheat();
    static void StaminaCheat();
    static void WeaponSkillsCheat();
    static void VehicleSkillsCheat();
    static void ApacheCheat();
    static void QuadCheat();
    static void TankerCheat();
    static void DozerCheat();
    static void StuntPlaneCheat();
    static void MonsterTruckCheat();
    static void WeaponSlotCheat();
    static void xboxHelperCheat();
    static int FindCheatIndex(const char *label);
protected:
    static void GenerateCheatHashKeys();
    static void DoDebugCheats();
public:
    enum eCheat
    {
        WEAPON1_CHEAT,
        WEAPON2_CHEAT,
        WEAPON3_CHEAT,
        WEAPON4_CHEAT,
        TIMETRAVEL_CHEAT,
        SCRIPTBYPASS_CHEAT,
        SHOWMAPPINGS_CHEAT,
        INVINCIBILITY_CHEAT,
        SHOWTAPTOTARGET_CHEAT,
        SHOWTARGETING_CHEAT,
        MONEYARMOURHEALTH_CHEAT,
        WANTEDLEVELUP_CHEAT,
        WANTEDLEVELDOWN_CHEAT,
        SUNNYWEATHER_CHEAT,
        EXTRASUNNYWEATHER_CHEAT,
        CLOUDYWEATHER_CHEAT,
        RAINYWEATHER_CHEAT,
        FOGGYWEATHER_CHEAT,
        FASTWEATHER_CHEAT,
        FASTTIME_CHEAT,
        SLOWTIME_CHEAT,
        MAYHEM_CHEAT,
        EVERYBODYATTACKSPLAYER_CHEAT,
        WEAPONSFORALL_CHEAT,
        TANK_CHEAT,
        STOCKCAR_CHEAT,
        STOCKCAR2_CHEAT,
        STOCKCAR3_CHEAT,
        STOCKCAR4_CHEAT,
        HEARSE_CHEAT,
        LOVEFIST_CHEAT,
        TRASHMASTER_CHEAT,
        GOLFCART_CHEAT,
        BLOWUPCARS_CHEAT,
        ONLYRENDERWHEELS_CHEAT,
        STRONGGRIP_CHEAT,
        SUICIDE_CHEAT,
        TRAFFICLIGHTS_CHEAT,
        MADDRIVERS_CHEAT,
        PINKCARS_CHEAT,
        BLACKCARS_CHEAT,
        BACKTOTHEFUTURE_CHEAT,
        FLYINGFISH_CHEAT,
        FAT_CHEAT,
        MUSCLE_CHEAT,
        THE_GAMBLER_CHEAT,
        SKINNY_CHEAT,
        ELVISLIVES_CHEAT,
        VILLAGEPEOPLE_CHEAT,
        BEACHPARTY_CHEAT,
        GANGS_CHEAT,
        GANGLAND_CHEAT,
        NINJA_CHEAT,
        LOVECONQUERSALL_CHEAT,
        ALLCARSARESHIT_CHEAT,
        ALLCARSAREGREAT_CHEAT,
        FLYINGCARS_CHEAT,
        CJPHONEHOME_CHEAT,
        FLYBOY_CHEAT,
        VORTEX_CHEAT,
        VEHICLEOFDEATH_CHEAT,
        NITRO_CHEAT,
        SUPERPOWERCAR_CHEAT,
        MIDNIGHT_CHEAT,
        DUSK_CHEAT,
        STORM_CHEAT,
        SANDSTORM_CHEAT,
        PREDATOR_CHEAT,
        HIGHJUMP_CHEAT,
        BULLETPROOF_CHEAT,
        SCUBA_CHEAT,
        PARACHUTE_CHEAT,
        JETPACK_CHEAT,
        NOTWANTED_CHEAT,
        WANTED_CHEAT,
        SUPERPUNCH_CHEAT,
        NOFOOD_CHEAT,
        RIOT_CHEAT,
        FUNHOUSE_CHEAT,
        ADRENALINE_CHEAT,
        AMMO_CHEAT,
        DRIVEBY_CHEAT,
        WASTELAND_CHEAT,
        COUNTRYSIDEINVASION_CHEAT,
        RECRUITME_CHEAT,
        RECRUITME_AK47_CHEAT,
        RECRUITME_ROCKET_CHEAT,
        RESPECT_CHEAT,
        SEXAPPEAL_CHEAT,
        STAMINA_CHEAT,
        WEAPONSKILLS_CHEAT,
        VEHICLESKILLS_CHEAT,
        APACHE_CHEAT,
        QUAD_CHEAT,
        TANKER_CHEAT,
        DOZER_CHEAT,
        STUNTPLANE_CHEAT,
        MONSTERTRUCK_CHEAT,
        PIMP_CHEAT,
        TAXINITRO_CHEAT,
        SLOT_MELEE,
        SLOT_HANDGUN,
        SLOT_SMG,
        SLOT_SHOTGUN,
        SLOT_ASSAULT_RIFLES,
        SLOT_LONG_RIFLES,
        SLOT_THROWN,
        SLOT_HEAVY_ARTILLERY,
        SLOT_EQUIPMENT,
        SLOT_OTHER,
        XBOX_HELPER,
        NUM_CHEATS,
    };
protected:
    static void ClearVehiclePopulationCheats(CCheat::eCheat thisCheat)
    {
        if (m_aCheatsActive[BEACHPARTY_CHEAT] && thisCheat != BEACHPARTY_CHEAT)
            BeachPartyCheat();
        if (m_aCheatsActive[ALLCARSARESHIT_CHEAT] && thisCheat != ALLCARSARESHIT_CHEAT)
            AllCarsAreShitCheat();
        if (m_aCheatsActive[ALLCARSAREGREAT_CHEAT] && thisCheat != ALLCARSAREGREAT_CHEAT)
            AllCarsAreGreatCheat();
        if (m_aCheatsActive[FUNHOUSE_CHEAT] && thisCheat != FUNHOUSE_CHEAT)
            FunhouseCheat();
        if (m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT] && thisCheat != COUNTRYSIDEINVASION_CHEAT)
            CountrysideInvasionCheat();
    }
    static void HandleGameCheats();
    static void HandleCarCheat();
    static void HandleMissionJump(bool TriggerMissionJumpWidget, int MissionPage);
    static void HandleCheatMenu(bool force);
    static void ProcessWeaponSlotCheats();
    static void ProcessDebugCarCheats();
    static void ProcessDebugMissionSkip();
    static bool ProcessCheats();
    static void ProcessCheatMenu();
    static void ClearMissionSkip();
    static void ClearGameCheatsList();
public:
    static void ProcessAllCheats();
    static void HandleAllCheats();
private:
    static void StartPause();
    static void EndPause();
};
