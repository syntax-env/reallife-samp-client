// Every function of the unit matches.
// Shapes found from the binary that a reviewer may want to know about (ConstructStatLine):
// - FindLeastFavoriteRadioStation's loop starts at 1, comparing List[1] with itself (folded away): the DWARF's `i` has
//   the constants 1 and 2, and LeastFavouriteStation is const 1. Starting at 2 gives the same standalone code, but
//   inlined into case LEAST_FAVORITE_RADIO_STATION (327) its extra dbg.value of LeastFavouriteStation moves the
//   AudioEngine GOT address's `add r0, pc` two instructions later. Both Find loops count with a plain `int`
//   (DW_OP_consts in the DWARF; Int32, a typedef, gives DW_OP_constu).
// - The STAT_*_LINE macros end in `Index++`, so a conditional one needs braces: the original only counts the line
//   when the condition holds (cases 252-257 and 173).
// - FindPlayerPed has a default argument (-1): the line table's columns fit `FindPlayerPed()`, not `(-1)` (lines 1351
//   and 1363). Case CURRENT_WEAPON_SKILL (328) initialises CurrentWeaponType with a `?:` (both calls on its
//   declaration's line), which gives the original's ldrh; an if/else assignment loads the full word.
// - Case WEAPON_SKILLS (329)'s loop counts lwt from 1 to 10: the DWARF gives lwt a DW_AT_const_value of 1 (its first
//   value; counting from 0 with `lwt + 1` everywhere gives the same code but const 0). 1383:33 is its `<=`.
// LoadActionReactionStats matches with a dead `c_num++` at the end of its loop (see there); it isn't a FAKEMATCH:
// c_num is in the DWARF (const 0, which our increment gives too) and lines 2071-2074 have no code. Line 2068 loads
// num at column 7 with no compare: an `if (num ...)` whose body leaves no code (unconfirmed, not reproduced).
#include "Stats.h"
#include "StatsDisplayList.h"
#include "Timer.h"
#include "World.h"
#include "player.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/RadioStations.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Weapons/WeaponInfo.h"
#include "../Control/gamelogic.h"
#include "../Control/cheat.h"
#include "../Control/gangwars.h"
#include "../Control/tag.h"
#include "../Control/stuntjump.h"
#include "../Peds/PedType.h"
#include "../FrontEnd/loadingscreen.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "fileMgr.h"
#include "FileLoader.h"
#include "../FrontEnd/hud.h"
#include "../Text/text.h"
#include "../Renderer/font.h"
#include "Debug.h"
#include "localisation.h"
#include <stdio.h>
#include <string.h>

extern char gString[];

// names ours, not the original's (unconfirmed):
#define INITIAL_MAX_HEALTH_STAT 569.0f  // MAX_HEALTH's value in a new game
#define MAX_TIME_LAST_EATEN 36.0f  // the player's TimeLastEaten goes no higher

sStatStruct StatsPlayerList[25] = {
    {FAT, NUMBER_IS_CHART, 1, 0},
    {STAMINA, NUMBER_IS_CHART, 1, 0},
    {RESPECT_TOTAL, NUMBER_IS_CHART, 1, 0},
    {UNDERWATER_BREATH_STAMINA, NUMBER_IS_CHART, 1, 0},
    {SEX_APPEAL, NUMBER_IS_CHART, 1, 0},
    {BODY_MUSCLE, NUMBER_IS_CHART, 1, 0},
    {DRIVING_SKILL, NUMBER_IS_CHART, 1, 0},
    {FLYING_SKILL, NUMBER_IS_CHART, 1, 0},
    {BIKE_SKILL, NUMBER_IS_CHART, 1, 0},
    {CYCLE_SKILL, NUMBER_IS_CHART, 1, 0},
    {ARMOUR, NUMBER_IS_INT, 1, 1},
    {GAMBLING, NUMBER_IS_CHART, 0, 0},
    {PILOT_RANKING, NUMBER_IS_INT, 1, 1},
    {TIMES_DROWNED, NUMBER_IS_INT, 1, 0},
    {TIMES_DIED, NUMBER_IS_INT, 1, 0},
    {CURRENT_GIRLFRIENDS, NUMBER_IS_INT, 0, 0},
    {GIRLS_DATED, NUMBER_IS_INT, 0, 0},
    {DATES, NUMBER_IS_INT, 0, 0},
    {BAD_DATES, NUMBER_IS_INT, 0, 0},
    {TIMES_SCORED_WITH_GIRL, NUMBER_IS_INT, 0, 0},
    {GIRLS_DUMPED, NUMBER_IS_INT, 0, 0},
    {TIMES_VISITED_PROSTITUTE, NUMBER_IS_INT, 0, 0},
    {MEALS_EATEN, NUMBER_IS_INT, 1, 0},
    {LUCK, NUMBER_IS_INT, 1, 0},
    {STAT_LIST_END, 0, 0, 0},
};
sStatStruct StatsMoneyList[20] = {
    {WAGE_BILL, NUMBER_IS_CASH, 0, 0},
    {WEAPON_BUDGET, NUMBER_IS_CASH, 1, 0},
    {FASHION_BUDGET, NUMBER_IS_CASH, 1, 0},
    {PROPERTY_BUDGET, NUMBER_IS_CASH, 1, 0},
    {SPRAYING_BUDGET, NUMBER_IS_CASH, 1, 0},
    {TATTOO_BUDGET, NUMBER_IS_CASH, 1, 0},
    {HAIRDRESSING_BUDGET, NUMBER_IS_CASH, 1, 0},
    {PROSTITUTE_BUDGET, NUMBER_IS_CASH, 1, 0},
    {STRIP_CLUB_BUDGET, NUMBER_IS_CASH, 1, 0},
    {CAR_MOD_BUDGET, NUMBER_IS_CASH, 1, 0},
    {FOOD_BUDGET, NUMBER_IS_CASH, 1, 0},
    {TOTAL_SHOPPING_BUDGET, NUMBER_IS_CASH, 1, 0},
    {MONEY_SPENT_GAMBLING, NUMBER_IS_CASH, 0, 0},
    {MONEY_WON_GAMBLING, NUMBER_IS_CASH, 0, 0},
    {MONEY_LOST_GAMBLING, NUMBER_IS_CASH, 0, 1},
    {BIGGEST_GAMBLING_WIN, NUMBER_IS_CASH, 0, 0},
    {BIGGEST_GAMBLING_LOSS, NUMBER_IS_CASH, 0, 0},
    {MONEY_MADE_BURGLARY, NUMBER_IS_CASH, 0, 0},
    {LARGEST_BURGLARY_SWAG, NUMBER_IS_CASH, 0, 0},
    {STAT_LIST_END, 0, 0, 0},
};
sStatStruct StatsWeaponList[6] = {
    {CURRENT_WEAPON_SKILL, NUMBER_IS_INT, 1, 1}, {WEAPON_SKILLS, NUMBER_IS_INT, 1, 1},
    {ROUNDS_FIRED, NUMBER_IS_INT, 1, 0},         {EXPLOSIVES_USED, NUMBER_IS_INT, 1, 0},
    {BULLETS_HIT, NUMBER_IS_INT, 1, 0},          {STAT_LIST_END, 0, 0, 0},
};
sStatStruct StatsCriminalList[25] = {
    {HOUSES_BURGLED, NUMBER_IS_INT, 0, 0},
    {SAFES_CRACKED, NUMBER_IS_INT, 0, 0},
    {POLICE_BRIBES, NUMBER_IS_INT, 0, 0},
    {CARS_STOLEN, NUMBER_IS_INT, 0, 0},
    {STOLEN_ITEMS_SOLD, NUMBER_IS_INT, 0, 0},
    {WANTED_STARS_ATTAINED, NUMBER_IS_INT, 1, 0},
    {WANTED_STARS_EVADED, NUMBER_IS_INT, 1, 0},
    {TIMES_ARRESTED, NUMBER_IS_INT, 1, 0},
    {ASSASSINATIONS, NUMBER_IS_INT, 0, 0},
    {DRUGS_SOLD, NUMBER_IS_INT, 0, 0},
    {DRUGS_BOUGHT, NUMBER_IS_INT, 0, 0},
    {CRIMINALS_WASTED, NUMBER_IS_INT, 1, 1},
    {GANG_MEMBERS_WASTED, NUMBER_IS_INT, 1, 1},
    {PEOPLE_KILLED_BY_OTHERS, NUMBER_IS_INT, 1, 0},
    {PEOPLE_KILLED_BY_PLAYER, NUMBER_IS_INT, 1, 0},
    {CARS_DESTROYED, NUMBER_IS_INT, 1, 0},
    {BOATS_DESTROYED, NUMBER_IS_INT, 1, 0},
    {HELICOPTORS_DESTROYED, NUMBER_IS_INT, 1, 0},
    {PROPERTY_DESTROYED, NUMBER_IS_CASH, 1, 0},
    {TYRES_POPPED, NUMBER_IS_INT, 1, 0},
    {HEADS_POPPED, NUMBER_IS_INT, 1, 0},
    {FIRES_STARTED, NUMBER_IS_INT, 1, 0},
    {KILLS_SINCE_LAST_CHECKPOINT, NUMBER_IS_INT, 0, 0},
    {TOTAL_LEGITIMATE_KILLS, NUMBER_IS_INT, 1, 0},
    {STAT_LIST_END, 0, 0, 0},
};
sStatStruct StatsGangList[14] = {
    {LEAST_FAVORITE_GANG, NUMBER_IS_INT, 1, 1},
    {TERRITORIES_TAKEN_OVER, NUMBER_IS_INT, 0, 0},
    {TERRITORIES_LOST, NUMBER_IS_INT, 0, 0},
    {TERRITORY_UNDER_CONTROL, NUMBER_IS_INT, 0, 1},
    {NUMBER_TERRITORIES_HELD, NUMBER_IS_INT, 0, 0},
    {HIGHEST_NUMBER_TERRITORIES_HELD, NUMBER_IS_INT, 0, 0},
    {NUMBER_GANG_MEMBERS_RECRUITED, NUMBER_IS_INT, 0, 0},
    {RECRUITED_GANG_MEMBERS_KILLED, NUMBER_IS_INT, 0, 0},
    {NUMBER_ENEMY_GANG_MEMBERS_KILLED, NUMBER_IS_INT, 0, 0},
    {NUMBER_FRIENDLY_GANG_MEMBERS_KILLED, NUMBER_IS_INT, 0, 0},
    {STRONGEST_GANG_1, NUMBER_IS_INT, 1, 1},
    {STRONGEST_GANG_2, NUMBER_IS_INT, 1, 1},
    {STRONGEST_GANG_3, NUMBER_IS_INT, 1, 1},
    {STAT_LIST_END, 0, 0, 0},
};
sStatStruct StatsAchievementList[50] = {
    {GIRLFRIEND_DENISE, NUMBER_IS_INT, 0, 1},
    {GIRLFRIEND_MICHELLE, NUMBER_IS_INT, 0, 1},
    {GIRLFRIEND_HELENA, NUMBER_IS_INT, 0, 1},
    {GIRLFRIEND_BARBARA, NUMBER_IS_INT, 0, 1},
    {GIRLFRIEND_KATIE, NUMBER_IS_INT, 0, 1},
    {GIRLFRIEND_MILLIE, NUMBER_IS_INT, 0, 1},
    {DIST_FOOT, NUMBER_IS_METERS, 0, 0},
    {DIST_SWIMMING, NUMBER_IS_METERS, 0, 0},
    {DIST_CAR, NUMBER_IS_METERS, 0, 0},
    {DIST_CYCLE, NUMBER_IS_METERS, 0, 0},
    {DIST_BIKE, NUMBER_IS_METERS, 0, 0},
    {DIST_BOAT, NUMBER_IS_METERS, 0, 0},
    {DIST_GOLF_CART, NUMBER_IS_METERS, 0, 0},
    {DIST_HELICOPTOR, NUMBER_IS_METERS, 0, 0},
    {DIST_PLANE, NUMBER_IS_METERS, 0, 0},
    {DIST_TREADMILL, NUMBER_IS_METERS, 0, 0},
    {FLIGHT_TIME, NUMBER_IS_INT, 1, 1},
    {FLIGHT_TIME_JETPACK, NUMBER_IS_INT, 1, 1},
    {LONGEST_TREADMILL_TIME, NUMBER_IS_SECONDS, 0, 0},
    {DIST_EXCERSISE_BIKE, NUMBER_IS_METERS, 0, 0},
    {LONGEST_EXCERSISE_BIKE_TIME, NUMBER_IS_SECONDS, 0, 0},
    {BEST_STUNT, NUMBER_IS_INT, 1, 1},
    {UNIQUE_JUMPS_FOUND, NUMBER_IS_INT, 1, 1},
    {UNIQUE_JUMPS_DONE, NUMBER_IS_INT, 1, 1},
    {LONGEST_WHEELIE_DIST, NUMBER_IS_METERS, 1, 0},
    {LONGEST_WHEELIE_TIME, NUMBER_IS_SECONDS, 1, 0},
    {LONGEST_STOPPIE_DIST, NUMBER_IS_METERS, 1, 0},
    {LONGEST_STOPPIE_TIME, NUMBER_IS_SECONDS, 1, 0},
    {LONGEST_2WHEEL_DIST, NUMBER_IS_METERS, 1, 0},
    {LONGEST_2WHEEL_TIME, NUMBER_IS_SECONDS, 1, 0},
    {MAX_JUMP_DISTANCE, NUMBER_IS_METERS, 1, 0},
    {MAX_JUMP_HEIGHT, NUMBER_IS_INT, 1, 0},
    {MAX_JUMP_FLIPS, NUMBER_IS_DEGREES, 1, 0},
    {MAX_JUMP_SPINS, NUMBER_IS_DEGREES, 1, 0},
    {LAST_CHASE_TIME, NUMBER_IS_SECONDS, 1, 0},
    {LONGEST_CHASE_TIME, NUMBER_IS_SECONDS, 1, 0},
    {LATEST_DANCE_SCORE, NUMBER_IS_INT, 0, 0},
    {LONGEST_BASKETBALL, NUMBER_IS_METERS, 0, 0},
    {HEAVIEST_WEIGHT_BENCH_PRESS, NUMBER_IS_WEIGHT, 0, 0},
    {HEAVIEST_WEIGHT_DUMBELLS, NUMBER_IS_WEIGHT, 0, 0},
    {HIGHEST_PED_KILLS_ON_SPREE, NUMBER_IS_INT, 0, 0},
    {HIGHEST_POLICE_KILLS_ON_SPREE, NUMBER_IS_INT, 0, 0},
    {HIGHEST_CIV_VEHICLES_DESTROYED_ON_SPREE, NUMBER_IS_INT, 0, 0},
    {HIGHEST_COP_VEHICLES_DESTROYED_ON_SPREE, NUMBER_IS_INT, 0, 0},
    {HIGHEST_TANKS_DESTROYED_ON_SPREE, NUMBER_IS_INT, 0, 0},
    {NUMBER_TAGS, NUMBER_IS_INT, 1, 1},
    {SNAPSHOTS_TAKEN, NUMBER_IS_INT, 1, 1},
    {OYSTERS_COLLECTED, NUMBER_IS_INT, 1, 1},
    {HORSESHOES_COLLECTED, NUMBER_IS_INT, 1, 1},
    {STAT_LIST_END, 0, 0, 0},
};
sStatStruct StatsMissionList[87] = {
    {MISSIONS_ATTEMPTED, NUMBER_IS_INT, 1, 0},
    {MISSIONS_PASSED, NUMBER_IS_INT, 1, 0},
    {VIGILANTE_LEVEL, NUMBER_IS_INT, 0, 0},
    {CRIMINALS_CAUGHT, NUMBER_IS_INT, 0, 0},
    {FIREFIGHTER_LEVEL, NUMBER_IS_INT, 0, 0},
    {FIRES_EXTINGUISHED, NUMBER_IS_INT, 0, 0},
    {AMBULANCE_LEVEL, NUMBER_IS_INT, 0, 0},
    {LIVES_SAVED, NUMBER_IS_INT, 0, 0},
    {TAXI_MONEY_MADE, NUMBER_IS_CASH, 0, 0},
    {PASSENGERS_DELIVERED_IN_TAXI, NUMBER_IS_INT, 0, 0},
    {TRUCK_MISSIONS_PASSED, NUMBER_IS_INT, 0, 0},
    {TRUCK_MONEY_MADE, NUMBER_IS_CASH, 0, 0},
    {PIMPING_LEVEL, NUMBER_IS_INT, 0, 0},
    {NUM_GIRLS_PIMPED, NUMBER_IS_INT, 0, 0},
    {MONEY_MADE_PIMPING, NUMBER_IS_CASH, 0, 0},
    {VEHICLES_EXPORTED, NUMBER_IS_INT, 0, 1},
    {VEHICLES_IMPORTED, NUMBER_IS_INT, 0, 0},
    {QUARRY_MONEY_MADE, NUMBER_IS_CASH, 0, 0},
    {QUARRY_COMPLETION_TIME, NUMBER_IS_SECONDS, 0, 0},
    {PIZZAS_DELIVERED, NUMBER_IS_INT, 0, 0},
    {PHOTOS_TAKEN, NUMBER_IS_INT, 0, 0},
    {KILL_FRENZIES_ATTEMPTED, NUMBER_IS_INT, 0, 1},
    {KILL_FRENZIES_PASSED, NUMBER_IS_INT, 0, 1},
    {P2_RAMPAGE_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {P2_CARS_RAMPAGE_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {P2_PEDS_RAMPAGE_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {P2_HELI_RAMPAGE_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {P2_BIKE_RAMPAGE_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {BEST_POSITION_HOTRING, NUMBER_IS_INT, 0, 0},
    {BEST_TIME_HOTRING, NUMBER_IS_SECONDS, 0, 0},
    {BEST_LAP_TIME_HOTRING, NUMBER_IS_SECONDS, 0, 0},
    {BEST_POSITION_DIRTTRACK, NUMBER_IS_INT, 0, 0},
    {BEST_TIME_DIRTTRACK, NUMBER_IS_SECONDS, 0, 0},
    {BEST_LAP_TIME_DIRTTRACK, NUMBER_IS_SECONDS, 0, 0},
    {BEST_TIME_BMX, NUMBER_IS_SECONDS, 0, 0},
    {BEST_TIME_NRG, NUMBER_IS_SECONDS, 0, 0},
    {SHOOTING_RANGE_SCORE, NUMBER_IS_INT, 0, 1},
    {VALET_CARS_PARKED, NUMBER_IS_INT, 0, 1},
    {BLOODRING_TIME, NUMBER_IS_SECONDS, 0, 0},
    {BLOODRING_KILLS, NUMBER_IS_INT, 0, 0},
    {KICKSTART_BEST_SCORE, NUMBER_IS_INT, 0, 0},
    {HIGHEST_SCORE_IN_BASKETBALL_CHALLENGE, NUMBER_IS_INT, 0, 0},
    {RACETOUR_0_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_0_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_1_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_1_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_2_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_2_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_3_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_3_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_4_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_4_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_5_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_5_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_6_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_6_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_7_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_7_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_8_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_8_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_9_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_9_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_10_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_10_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_11_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_11_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_12_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_12_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_13_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_13_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_14_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_14_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_15_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_15_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_16_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_16_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_17_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_17_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_18_BEST_POSITION, NUMBER_IS_INT, 0, 0},
    {RACETOUR_18_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_19_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_20_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_21_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_22_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_23_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {RACETOUR_24_BEST_TIME, NUMBER_IS_SECONDS, 0, 0},
    {STAT_LIST_END, 0, 0, 0},
};
sStatStruct StatsMiscList[13] = {
    {PROGRESS_MADE, NUMBER_IS_INT, 1, 1},
    {PLAYING_TIME, NUMBER_IS_INT, 1, 1},
    {DAYS_PASSED, NUMBER_IS_INT, 1, 0},
    {TIMES_SAVED, NUMBER_IS_INT, 1, 0},
    {TIMES_CHEATED, NUMBER_IS_INT, 0, 0},
    {SPRAYINGS, NUMBER_IS_INT, 1, 0},
    {MOST_FAVORITE_RADIO_STATION, NUMBER_IS_INT, 1, 1},
    {LEAST_FAVORITE_RADIO_STATION, NUMBER_IS_INT, 1, 1},
    {EIGHT_BALLS_IN_POOL, NUMBER_IS_INT, 0, 0},
    {WINS_IN_POOL, NUMBER_IS_INT, 0, 0},
    {LOSSES_IN_POOL, NUMBER_IS_INT, 0, 0},
    {VISITS_TO_GYM, NUMBER_IS_INT, 0, 0},
    {STAT_LIST_END, 0, 0, 0},
};

UInt32 CStats::DebugStatValue;
float CStats::StatTypesFloat[MAX_FLOAT_STATS];
Int32 CStats::StatTypesInt[NUM_INT_STATS];
float CStats::StatReactionValue[MAX_REACTION_STATS];
uint16 CStats::m_ThisStatIsABarChart;
UInt32 CStats::PedsKilledOfThisType[NUM_PEDS_KILLED_TYPES];
Int32 CStats::FavoriteRadioStationList[14];
Int32 CStats::TimesMissionAttempted[NUM_MISSIONS_ATTEMPTED];
Int32 CStats::FavouriteVehicle[NUM_FAVOURITE_VEHICLES];
Int32 CStats::FavouriteWeapon[57];
float CStats::MoneySpent[4];
float CStats::MoneyLost[4];
float CStats::BiggestWin[4];
float CStats::BiggestLoss[4];
bool CStats::bShowRespectStat;
bool CStats::bShowSexAppealStat;
bool8 CStats::bShowUpdateStats = true;
bool8 CStats::ShowChaseStatOnScreen;
Char CStats::LastMissionPassedName[8];
sStatMessageStruct CStats::StatMessage[NUM_STAT_MESSAGES];
uint32 CStats::TotalNumStatMessages;
bool CStats::usingSexCheat;
bool CStats::usingRespectCheat;
UInt32 CStats::m_SprintStaminaCounter;
UInt32 CStats::m_CycleStaminaCounter;
UInt32 CStats::m_CycleSkillCounter;
UInt32 CStats::m_SwimStaminaCounter;
UInt32 CStats::m_SwimUnderWaterCounter;
UInt32 CStats::m_DrivingCounter;
UInt32 CStats::m_FlyingCounter;
UInt32 CStats::m_BoatCounter;
UInt32 CStats::m_BikeCounter;
UInt32 CStats::m_FatCounter;
UInt32 CStats::m_RunningCounter;
UInt32 CStats::m_WeaponCounter;
UInt32 CStats::m_DeathCounter;
UInt32 CStats::m_MaxHealthCounter;
UInt32 CStats::m_AddToHealthCounter;
int32 CStats::m_LastWeaponTypeFired;

void CStats::Init()
{
    UInt32 C;

    CTimer::m_snTimeInMilliseconds = 0;

    for (C = 0; C < MAX_FLOAT_STATS; C++)
        StatTypesFloat[C] = 0.0f;

    for (C = 0; C < NUM_INT_STATS; C++)
        StatTypesInt[C] = 0;

    CheckForStatsMessage(true);

    SetStatValue(MAX_HEALTH, INITIAL_MAX_HEALTH_STAT);
    SetStatValue(STAMINA, 100.0f);

    for (C = 0; C < NUM_PEDS_KILLED_TYPES; C++)
        PedsKilledOfThisType[C] = 0;

    for (C = 0; C < NUM_MISSIONS_ATTEMPTED; C++)
        TimesMissionAttempted[C] = 0;

    memset(LastMissionPassedName, 0, 8);

    PopulateFavoriteRadioStationList();

    LoadActionReactionStats();
    LoadStatUpdateConditions();

    usingSexCheat = false;
    usingRespectCheat = false;

    m_SprintStaminaCounter = 0;
    m_CycleStaminaCounter = 0;
    m_SwimStaminaCounter = 0;
    m_DrivingCounter = 0;
    m_FlyingCounter = 0;
    m_BoatCounter = 0;
    m_BikeCounter = 0;
    m_FatCounter = 0;
    m_RunningCounter = 0;
}

char *CStats::GetStatID(UInt16 index)
{
    if (index < MAX_FLOAT_STATS)
        sprintf(gString, "stat_f_%d", index);
    else
        sprintf(gString, "stat_i_%d", index);

    return gString;
}

bool8 CStats::GetStatType(UInt16 index)
{
    if (index < MAX_FLOAT_STATS)
        return true;
    return false;
}

float CStats::GetStatValue(UInt16 index)
{
    if (index < MAX_FLOAT_STATS)
        return StatTypesFloat[index];
    return (float)StatTypesInt[index - FIRST_INT_STAT];
}

void CStats::ModifyStat(UInt16 index, float amount)
{
    if (amount >= 0.0f)
        IncrementStat(index, amount);
    else
        DecrementStat(index, -amount);
}

void CStats::IncrementStat(UInt16 index, float amount)
{
    if (amount <= 0.0f)
        return;

    if (index < MAX_FLOAT_STATS)
    {
        StatTypesFloat[index] += amount;
        if (IsStatCapped(index))
            StatTypesFloat[index] = CMaths::Min(StatTypesFloat[index], MAX_STAT_VALUE);
    }
    else
    {
        CPlayerInfo *pPlayer = &CWorld::Players[CWorld::PlayerInFocus];

        if (index == CALORIES)
        {
            int32 healthNeeded = CWorld::Players[CWorld::PlayerInFocus].MaxHealth - pPlayer->pPed->m_nHealth;
            IncrementStat(HEALTH, amount);
            if (healthNeeded < amount)
                IncrementStat(FAT, (amount - healthNeeded) * 0.5f);
        }
        else if (index == HEALTH)
        {
            pPlayer->TimeLastEaten =
                CMaths::Min(CMaths::Max(0.0f, pPlayer->TimeLastEaten + amount * -0.5f), MAX_TIME_LAST_EATEN);
            int32 healthNeeded = pPlayer->MaxHealth - pPlayer->pPed->m_nHealth;
            if (amount >= healthNeeded)
            {
                amount = healthNeeded;
                pPlayer->TimeLastEaten = 0;
            }
            pPlayer->pPed->m_nHealth += amount;
            UpdateStatsAddToHealth(amount);
        }
        else
        {
            StatTypesInt[index - FIRST_INT_STAT] += (Int32)amount;
            if (IsStatCapped(index))
                StatTypesInt[index - FIRST_INT_STAT] =
                    CMaths::Min(StatTypesInt[index - FIRST_INT_STAT], MAX_STAT_VALUE);
        }
    }

    ProcessReactionStatsOnIncrement(index);
    CheckForStatsMessage(false);
}

void CStats::DecrementStat(UInt16 index, float amount)
{
    if (amount <= 0.0f)
        return;

    if (index < MAX_FLOAT_STATS)
    {
        StatTypesFloat[index] = CMaths::Max(StatTypesFloat[index] - amount, 0.0f);
    }
    else
    {
        StatTypesInt[index - FIRST_INT_STAT] -= (Int32)amount;
        StatTypesInt[index - FIRST_INT_STAT] = CMaths::Max(StatTypesInt[index - FIRST_INT_STAT], 0.0f);
    }

    ProcessReactionStatsOnDecrement(index);
    CheckForStatsMessage(false);
}

void CStats::SetNewRecordStat(UInt16 index, float NewLevel)
{
    SetStatValue(index, CMaths::Max(GetStatValue(index), NewLevel));
}

void CStats::SetStatValue(UInt16 index, float NewValue)
{
    if (index < MAX_FLOAT_STATS)
    {
        StatTypesFloat[index] = NewValue;
        CheckForStatsMessage(false);
    }
    else
    {
        // Through Int16: where an integer reaches here inlined (RegisterFastestTime's first SetStatValue), the
        // original stores it sign-extended from 16 bits (sxth), which only an int16 conversion folds to.
        StatTypesInt[index - FIRST_INT_STAT] = (Int16)NewValue;
        CheckForStatsMessage(false);
    }
}

uint8 CStats::GetTimesMissionAttempted(UInt8 MissionNumber)
{
    return TimesMissionAttempted[MissionNumber];
}

void CStats::RegisterMissionAttempted(UInt8 MissionNumber)
{
    if (TimesMissionAttempted[MissionNumber] != -1)
        TimesMissionAttempted[MissionNumber]++;
}

void CStats::RegisterMissionPassed(UInt8 MissionNumber)
{
    TimesMissionAttempted[MissionNumber] = -1;
}

void CStats::RegisterFastestTime(Int32 StatIndex, Int32 NewTime)
{
    if (!GetStatValue(StatIndex))
        SetStatValue(StatIndex, NewTime);
    else
        SetStatValue(StatIndex, CMaths::Min(GetStatValue(StatIndex), NewTime));
}

void CStats::RegisterBestPosition(Int32 StatIndex, Int32 NewPosition)
{
    if (!GetStatValue(StatIndex))
        SetStatValue(StatIndex, NewPosition);
    else
        SetStatValue(StatIndex, CMaths::Min(GetStatValue(StatIndex), NewPosition));
}

bool8 CStats::PopulateFavoriteRadioStationList()
{
    Bool8 bStillZero = true;
    Int32 *pStationListenTimes = AudioEngine.GetRadioStationListenTimes();

    for (int i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        FavoriteRadioStationList[i] = pStationListenTimes[i];
        if (FavoriteRadioStationList[i] != 0)
            bStillZero = false;
    }

    return bStillZero;
}

float CStats::GetFavoriteRadioStationList(Int32 station)
{
    return 0.0f;
}

Int32 *CStats::GetFullFavoriteRadioStationList()
{
    return FavoriteRadioStationList;
}

Int32 CStats::FindMostFavoriteRadioStation()
{
    Int32 MaxListenTime = 0;
    Int32 FavouriteStation = RS_CLASSIC_HIP_HOP;

    // every station but the police band (and off)
    for (int i = RS_CLASSIC_HIP_HOP; i < RS_OFF; i++)
    {
        if (FavoriteRadioStationList[i] > MaxListenTime)
        {
            MaxListenTime = FavoriteRadioStationList[i];
            FavouriteStation = i;
        }
    }

    return FavouriteStation;
}

Int32 CStats::FindLeastFavoriteRadioStation()
{
    Int32 MinListenTime = FavoriteRadioStationList[RS_CLASSIC_HIP_HOP];
    Int32 LeastFavouriteStation = RS_CLASSIC_HIP_HOP;

    // the same without the user's tracks
    for (int i = RS_CLASSIC_HIP_HOP; i < RS_MP3; i++)
    {
        if (FavoriteRadioStationList[i] < MinListenTime)
        {
            MinListenTime = FavoriteRadioStationList[i];
            LeastFavouriteStation = i;
        }
    }

    return LeastFavouriteStation;
}

GxtChar *CStats::FindCriminalRatingString()
{
    Int32 CriminalRating;

    CriminalRating = FindCriminalRatingNumber();

    if (CriminalRating < 0)
    {
        if (CriminalRating > -500)
            return TheText.Get("RATNG53");
        else if (CriminalRating > -2000)
            return TheText.Get("RATNG54");
        else if (CriminalRating > -4000)
            return TheText.Get("RATNG55");
        else if (CriminalRating > -6000)
            return TheText.Get("RATNG56");
        else
            return TheText.Get("RATNG57");
    }
    else
    {
        if (CriminalRating < 20)
            return TheText.Get("RATNG1");
        else if (CriminalRating < 50)
            return TheText.Get("RATNG2");
        else if (CriminalRating < 75)
            return TheText.Get("RATNG3");
        else if (CriminalRating < 100)
            return TheText.Get("RATNG4");
        else if (CriminalRating < 120)
            return TheText.Get("RATNG5");
        else if (CriminalRating < 150)
            return TheText.Get("RATNG6");
        else if (CriminalRating < 200)
            return TheText.Get("RATNG7");
        else if (CriminalRating < 240)
            return TheText.Get("RATNG8");
        else if (CriminalRating < 270)
            return TheText.Get("RATNG9");
        else if (CriminalRating < 300)
            return TheText.Get("RATNG10");
        else if (CriminalRating < 335)
            return TheText.Get("RATNG11");
        else if (CriminalRating < 370)
            return TheText.Get("RATNG12");
        else if (CriminalRating < 400)
            return TheText.Get("RATNG13");
        else if (CriminalRating < 450)
            return TheText.Get("RATNG14");
        else if (CriminalRating < 500)
            return TheText.Get("RATNG15");
        else if (CriminalRating < 550)
            return TheText.Get("RATNG16");
        else if (CriminalRating < 600)
            return TheText.Get("RATNG17");
        else if (CriminalRating < 610)
            return TheText.Get("RATNG18");
        else if (CriminalRating < 650)
            return TheText.Get("RATNG19");
        else if (CriminalRating < 700)
            return TheText.Get("RATNG20");
        else if (CriminalRating < 850)
            return TheText.Get("RATNG21");
        else if (CriminalRating < 1000)
            return TheText.Get("RATNG22");
        else if (CriminalRating < 1005)
            return TheText.Get("RATNG23");
        else if (CriminalRating < 1150)
            return TheText.Get("RATNG24");
        else if (CriminalRating < 1300)
        {
            if (GetStatValue(TIMES_ARRESTED) > 0)
                return TheText.Get("RATNG25");
            else
                return TheText.Get("RATNG24");
        }
        else if (CriminalRating < 1500)
            return TheText.Get("RATNG26");
        else if (CriminalRating < 1700)
            return TheText.Get("RATNG27");
        else if (CriminalRating < 2000)
            return TheText.Get("RATNG28");
        else if (CriminalRating < 2100)
            return TheText.Get("RATNG29");
        else if (CriminalRating < 2300)
            return TheText.Get("RATNG30");
        else if (CriminalRating < 2500)
            return TheText.Get("RATNG31");
        else if (CriminalRating < 2750)
            return TheText.Get("RATNG32");
        else if (CriminalRating < 3000)
            return TheText.Get("RATNG33");
        else if (CriminalRating < 3500)
            return TheText.Get("RATNG34");
        else if (CriminalRating < 4000)
            return TheText.Get("RATNG35");
        else if (CriminalRating < 5000)
            return TheText.Get("RATNG36");
        else if (CriminalRating < 7500)
            return TheText.Get("RATNG37");
        else if (CriminalRating < 10000)
            return TheText.Get("RATNG38");
        else if (CriminalRating < 20000)
            return TheText.Get("RATNG39");
        else if (CriminalRating < 30000)
            return TheText.Get("RATNG40");
        else if (CriminalRating < 40000)
            return TheText.Get("RATNG41");
        else if (CriminalRating < 50000)
            return TheText.Get("RATNG42");
        else if (CriminalRating < 65000)
            return TheText.Get("RATNG43");
        else if (CriminalRating < 80000)
            return TheText.Get("RATNG44");
        else if (CriminalRating < 100000)
            return TheText.Get("RATNG45");
        else if (CriminalRating < 150000)
            return TheText.Get("RATNG46");
        else if (CriminalRating < 200000)
            return TheText.Get("RATNG47");
        else if (CriminalRating < 300000)
            return TheText.Get("RATNG48");
        else if (CriminalRating < 375000)
            return TheText.Get("RATNG49");
        else if (CriminalRating < 500000)
        {
            Int32 FlightHours = GetStatValue(FLIGHT_TIME) / 60000.0f / 60.0f;
            if (FlightHours > 10)
                return TheText.Get("RATNG50");
            else
                return TheText.Get("RATNG49");
        }
        else if (CriminalRating < 1000000)
            return TheText.Get("RATNG51");
        else if (CWorld::Players[CWorld::PlayerInFocus].DisplayScore > 10000000)
            return TheText.Get("RATNG52");
        else
            return TheText.Get("RATNG51");
    }
}

Int32 CStats::FindCriminalRatingNumber()
{
    Int32 CriminalRating = GetStatValue(TOTAL_LEGITIMATE_KILLS) - GetStatValue(TIMES_ARRESTED) * 3 -
                           GetStatValue(TIMES_DIED) * 3 + GetStatValue(HELICOPTORS_DESTROYED) * 30 +
                           GetStatValue(LIVES_SAVED) + GetStatValue(CRIMINALS_CAUGHT) +
                           GetStatValue(AMBULANCE_LEVEL) * 10 + GetStatValue(FIREFIGHTER_LEVEL) * 10 +
                           GetStatValue(FIRES_EXTINGUISHED) + CWorld::Players[CWorld::PlayerInFocus].Score / 5000;

    if (CCheat::m_bHasPlayerCheated || GetStatValue(TIMES_CHEATED) > 0)
    {
        CriminalRating -= GetStatValue(TIMES_CHEATED) * 10;
        CriminalRating = MAX(CriminalRating, -10000);
    }
    else if (CriminalRating <= 0)
        CriminalRating = 0;

    if (GetStatValue(ROUNDS_FIRED) > 100)
        CriminalRating += GetStatValue(BULLETS_HIT) / GetStatValue(ROUNDS_FIRED) * 500.0f;

    if (GetStatValue(TOTAL_PROGRESS) != 0)
        CriminalRating += GetStatValue(PROGRESS_MADE) / GetStatValue(TOTAL_PROGRESS) * 1000.0f;

    return CriminalRating;
}

float CStats::GetPercentageProgress()
{
    float Percentage;

    if (GetStatValue(TOTAL_PROGRESS) == 0.0f)
        Percentage = 0.0f;
    else
        Percentage = GetStatValue(PROGRESS_MADE) * 100.0f / GetStatValue(TOTAL_PROGRESS);

    Percentage = MIN(Percentage, 100.0f);
    return Percentage;
}

// Each of ConstructStatLine's lines keeps its locals, its index check and its BuildStatLine on one source line in
// the original (they're macros there; the DWARF doesn't keep their names or bodies, these are reconstructions).
#define STAT_HEADING_LINE() \
    if (Index == LineID) \
    { \
        BuildStatLine(gString, NULL, 0, NULL, 0); \
        return 0; \
    } \
    Index++
#define STAT_TEXT_LINE(key) \
    if (Index == LineID) \
    { \
        gGxtString[0] = 0; \
        GxtCharStrcpy(gGxtString2, TheText.Get(key)); \
        return 0; \
    } \
    Index++
#define STAT_NUMBER_LINE(type, value, format) \
    if (Index == LineID) \
    { \
        type num = value; \
        BuildStatLine(gString, &num, format, NULL, 0); \
        return 0; \
    } \
    Index++
#define STAT_TWO_NUMBER_LINE(value1, value2, kind) \
    if (Index == LineID) \
    { \
        int32 num1 = value1; \
        int32 num2 = value2; \
        BuildStatLine(gString, &num1, 0, &num2, kind); \
        return 0; \
    } \
    Index++

Int32 CStats::ConstructStatLine(Int32 LineID, uint8 CurrentCategory)
{
    Int32 Index = 0;
    sStatStruct *pCurrent_category;

    switch (CurrentCategory)
    {
    case 0:
        pCurrent_category = StatsPlayerList;
        break;
    case 1:
        pCurrent_category = StatsMoneyList;
        break;
    case 2:
        pCurrent_category = StatsWeaponList;
        break;
    case 3:
        pCurrent_category = StatsCriminalList;
        break;
    case 4:
        pCurrent_category = StatsGangList;
        break;
    case 5:
        pCurrent_category = StatsAchievementList;
        break;
    case 6:
        pCurrent_category = StatsMissionList;
        break;
    default:
        pCurrent_category = StatsMiscList;
        break;
    }

    uint16 co = 0;
    while (pCurrent_category[co].stat_num != STAT_LIST_END)
    {
        if (pCurrent_category[co].show || GetStatValue(pCurrent_category[co].stat_num) > 0.0f)
        {
            int stat_num = pCurrent_category[co].stat_num;

            if (stat_num < 10)
                sprintf(gString, "STAT00%d", stat_num);
            else if (stat_num < 100)
                sprintf(gString, "STAT0%d", stat_num);
            else
                sprintf(gString, "STAT%d", stat_num);

            if (SafeToShowThisStat(pCurrent_category[co].stat_num))
            {
                m_ThisStatIsABarChart = 0;

                if (!pCurrent_category[co].details)
                {
                    switch (pCurrent_category[co].type)
                    {
                    case NUMBER_IS_CHART:
                        m_ThisStatIsABarChart = stat_num;
                        STAT_NUMBER_LINE(int32, GetStatValue(stat_num), NUMBER_IS_INT);
                        break;
                    case NUMBER_IS_WEIGHT:
                        STAT_NUMBER_LINE(int32, GetStatValue(stat_num), NUMBER_IS_WEIGHT);
                        break;
                    case NUMBER_IS_CASH:
                        STAT_NUMBER_LINE(float, GetStatValue(stat_num), NUMBER_IS_CASH);
                        break;
                    case NUMBER_IS_DEGREES:
                        STAT_NUMBER_LINE(int32, GetStatValue(stat_num), NUMBER_IS_DEGREES);
                        break;
                    case NUMBER_IS_SECONDS:
                        STAT_TWO_NUMBER_LINE(ConvertToMins(GetStatValue(stat_num)),
                                             ConvertToSecs(GetStatValue(stat_num)), 1);
                        break;
                    case NUMBER_IS_FLOAT:
                        STAT_NUMBER_LINE(float, GetStatValue(stat_num), NUMBER_IS_FLOAT);
                        break;
                    case NUMBER_IS_MILES:
                        STAT_NUMBER_LINE(float, GetStatValue(stat_num), NUMBER_IS_MILES);
                        break;
                    case NUMBER_IS_METERS:
                        if (CLocalisation::Metric())
                        {
                            STAT_NUMBER_LINE(float, GetStatValue(stat_num), NUMBER_IS_METERS);
                        }
                        else
                        {
                            STAT_NUMBER_LINE(float, GetStatValue(stat_num), NUMBER_IS_FEET);
                        }
                        break;
                    default:
                        STAT_NUMBER_LINE(int32, GetStatValue(stat_num), NUMBER_IS_INT);
                        break;
                    }
                }
                else
                {
                    switch (stat_num)
                    {
                    case GIRLFRIEND_DENISE:
                    case GIRLFRIEND_MICHELLE:
                    case GIRLFRIEND_HELENA:
                    case GIRLFRIEND_BARBARA:
                    case GIRLFRIEND_KATIE:
                    case GIRLFRIEND_MILLIE:
                        if (GetStatValue(stat_num) > 0.0f)
                        {
                            STAT_NUMBER_LINE(float, GetStatValue(stat_num), NUMBER_IS_PERCENT);
                        }
                        break;
                    case ARMOUR:
                        STAT_NUMBER_LINE(int32, CWorld::Players[0].pPed->m_nArmour, NUMBER_IS_INT);
                        break;
                    case PROGRESS_MADE:
                        STAT_NUMBER_LINE(float, GetPercentageProgress(), NUMBER_IS_PERCENT);
                        break;
                    case NUMBER_TAGS:
                        STAT_TWO_NUMBER_LINE(CTagManager::GetNumTagged(), CTagManager::GetNumTags(), 0);
                        break;
                    case VEHICLES_EXPORTED:
                        STAT_TWO_NUMBER_LINE(GetStatValue(VEHICLES_EXPORTED), 30, 0);
                        break;
                    case SHOOTING_RANGE_SCORE:
                        STAT_TWO_NUMBER_LINE(GetStatValue(SHOOTING_RANGE_SCORE), 12, 0);
                        break;
                    case VALET_CARS_PARKED:
                        STAT_TWO_NUMBER_LINE(GetStatValue(VALET_CARS_PARKED), 25, 0);
                        break;
                    case SNAPSHOTS_TAKEN:
                        STAT_TWO_NUMBER_LINE(GetStatValue(SNAPSHOTS_TAKEN), GetStatValue(TOTAL_SNAPSHOTS), 0);
                        break;
                    case OYSTERS_COLLECTED:
                        STAT_TWO_NUMBER_LINE(GetStatValue(OYSTERS_COLLECTED), GetStatValue(TOTAL_OYSTERS), 0);
                        break;
                    case UNIQUE_JUMPS_FOUND:
                        STAT_TWO_NUMBER_LINE(GetStatValue(UNIQUE_JUMPS_FOUND), CStuntJumpManager::GetNumStuntJumps(),
                                             0);
                        break;
                    case UNIQUE_JUMPS_DONE:
                        STAT_TWO_NUMBER_LINE(GetStatValue(UNIQUE_JUMPS_DONE), CStuntJumpManager::GetNumStuntJumps(), 0);
                        break;
                    case HORSESHOES_COLLECTED:
                        STAT_TWO_NUMBER_LINE(GetStatValue(HORSESHOES_COLLECTED), GetStatValue(TOTAL_HORSESHOES), 0);
                        break;
                    case PLAYING_TIME:
                    {
                        Int32 Minutes, Hours;
                        Minutes = CTimer::GetTimeInMilliseconds() / 60000;
                        Hours = CTimer::GetTimeInMilliseconds() / 3600000;
                        Minutes = Minutes % 60;
                        STAT_TWO_NUMBER_LINE(Hours, Minutes, 1);
                        break;
                    }
                    case MONEY_LOST_GAMBLING:
                    {
                        float MoneyLostGambling;
                        MoneyLostGambling = GetStatValue(MONEY_SPENT_GAMBLING) - GetStatValue(MONEY_WON_GAMBLING);
                        if (MoneyLostGambling < 0.0f)
                            MoneyLostGambling = 0.0f;
                        STAT_NUMBER_LINE(float, MoneyLostGambling, NUMBER_IS_CASH);
                        break;
                    }
                    case LEAST_FAVORITE_GANG:
                    {
                        Int32 LeastFavoriteGang = 0;
                        Int32 LeastFavoriteGangCount = 0;
                        for (int32 C = PEDTYPE_GANG1; C <= PEDTYPE_GANG8; C++)
                        {
                            if (PedsKilledOfThisType[C] > LeastFavoriteGangCount)
                            {
                                LeastFavoriteGangCount = PedsKilledOfThisType[C];
                                LeastFavoriteGang = C;
                            }
                        }

                        if (LeastFavoriteGang != 0)
                        {
                            STAT_HEADING_LINE();

                            switch (LeastFavoriteGang)
                            {
                            case PEDTYPE_GANG1:
                                STAT_TEXT_LINE("ST_GNG0");
                                break;
                            case PEDTYPE_GANG2:
                                STAT_TEXT_LINE("ST_GNG1");
                                break;
                            case PEDTYPE_GANG3:
                                STAT_TEXT_LINE("ST_GNG2");
                                break;
                            case PEDTYPE_GANG4:
                                STAT_TEXT_LINE("ST_GNG3");
                                break;
                            case PEDTYPE_GANG5:
                                STAT_TEXT_LINE("ST_GNG4");
                                break;
                            case PEDTYPE_GANG6:
                                STAT_TEXT_LINE("ST_GNG5");
                                break;
                            case PEDTYPE_GANG7:
                                STAT_TEXT_LINE("ST_GNG6");
                                break;
                            case PEDTYPE_GANG8:
                                STAT_TEXT_LINE("ST_GNG7");
                                break;
                            }
                        }
                        break;
                    }
                    case GANG_MEMBERS_WASTED:
                        STAT_NUMBER_LINE(int32,
                                         PedsKilledOfThisType[PEDTYPE_GANG1] + PedsKilledOfThisType[PEDTYPE_GANG2] +
                                             PedsKilledOfThisType[PEDTYPE_GANG3] + PedsKilledOfThisType[PEDTYPE_GANG4] +
                                             PedsKilledOfThisType[PEDTYPE_GANG5] + PedsKilledOfThisType[PEDTYPE_GANG6] +
                                             PedsKilledOfThisType[PEDTYPE_GANG7] + PedsKilledOfThisType[PEDTYPE_GANG8] +
                                             PedsKilledOfThisType[PEDTYPE_GANG9],
                                         NUMBER_IS_INT);
                        break;
                    case TERRITORY_UNDER_CONTROL:
                        STAT_NUMBER_LINE(float, CGangWars::TerritoryUnderControlPercentage * 100.0f, NUMBER_IS_PERCENT);
                        break;
                    case CRIMINALS_WASTED:
                        STAT_NUMBER_LINE(int32, PedsKilledOfThisType[PEDTYPE_CRIMINAL], NUMBER_IS_INT);
                        break;
                    case BEST_STUNT:
                        STAT_HEADING_LINE();
                        switch ((Int32)GetStatValue(BEST_STUNT))
                        {
                        case 1:
                            STAT_TEXT_LINE("INSTUN");
                            break;
                        case 2:
                            STAT_TEXT_LINE("PRINST");
                            break;
                        case 3:
                            STAT_TEXT_LINE("DBINST");
                            break;
                        case 4:
                            STAT_TEXT_LINE("DBPINS");
                            break;
                        case 5:
                            STAT_TEXT_LINE("TRINST");
                            break;
                        case 6:
                            STAT_TEXT_LINE("PRTRST");
                            break;
                        case 7:
                            STAT_TEXT_LINE("QUINST");
                            break;
                        case 8:
                            STAT_TEXT_LINE("PQUINS");
                            break;
                        default:
                            STAT_TEXT_LINE("NOSTUC");
                            break;
                        }
                        break;
                    case FLIGHT_TIME:
                    {
                        Int32 FlightHours, FlightMinutes;
                        FlightMinutes = GetStatValue(FLIGHT_TIME) / 60000.0f;
                        FlightHours = FlightMinutes / 60;
                        FlightMinutes = FlightMinutes % 60;
                        STAT_TWO_NUMBER_LINE(FlightHours, FlightMinutes, 1);
                        break;
                    }
                    case FLIGHT_TIME_JETPACK:
                    {
                        Int32 FlightMinutes, FlightHours;
                        FlightMinutes = GetStatValue(FLIGHT_TIME_JETPACK) / 60000.0f;
                        FlightHours = FlightMinutes / 60;
                        FlightMinutes = FlightMinutes % 60;
                        if (FlightHours > 0 || FlightMinutes > 0)
                        {
                            STAT_TWO_NUMBER_LINE(FlightHours, FlightMinutes, 1);
                        }
                        break;
                    }
                    case PILOT_RANKING:
                    {
                        Int32 FlightMinutes, FlightHours;
                        FlightMinutes = GetStatValue(FLIGHT_TIME) / 60000.0f;
                        FlightHours = FlightMinutes / 60;
                        FlightMinutes = FlightMinutes % 60;

                        if (FlightHours > 0 || FlightMinutes >= 5)
                        {
                            STAT_HEADING_LINE();
                        }

                        if (FlightHours < 1 && FlightMinutes < 5)
                        {
                        }
                        else if (FlightHours < 1 && FlightMinutes < 10)
                        {
                            STAT_TEXT_LINE("ST_PR01");
                        }
                        else if (FlightHours < 1 && FlightMinutes < 20)
                        {
                            STAT_TEXT_LINE("ST_PR02");
                        }
                        else if (FlightHours < 1 && FlightMinutes < 30)
                        {
                            STAT_TEXT_LINE("ST_PR03");
                        }
                        else if (FlightHours < 2 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR04");
                        }
                        else if (FlightHours < 2 && FlightMinutes < 30)
                        {
                            STAT_TEXT_LINE("ST_PR05");
                        }
                        else if (FlightHours < 3 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR06");
                        }
                        else if (FlightHours < 3 && FlightMinutes < 30)
                        {
                            STAT_TEXT_LINE("ST_PR07");
                        }
                        else if (FlightHours < 4 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR08");
                        }
                        else if (FlightHours < 4 && FlightMinutes < 30)
                        {
                            STAT_TEXT_LINE("ST_PR09");
                        }
                        else if (FlightHours < 5 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR10");
                        }
                        else if (FlightHours < 6 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR11");
                        }
                        else if (FlightHours < 11 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR12");
                        }
                        else if (FlightHours < 21 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR13");
                        }
                        else if (FlightHours < 26 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR14");
                        }
                        else if (FlightHours < 31 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR15");
                        }
                        else if (FlightHours < 50 && FlightMinutes < 2)
                        {
                            STAT_TEXT_LINE("ST_PR16");
                        }
                        else if (FlightHours < 51 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR17");
                        }
                        else if (FlightHours < 101 && FlightMinutes < 0)
                        {
                            STAT_TEXT_LINE("ST_PR18");
                        }
                        else
                        {
                            STAT_TEXT_LINE("ST_PR19");
                        }
                        break;
                    }
                    case MOST_FAVORITE_RADIO_STATION:
                    {
                        bool8 no_pref = PopulateFavoriteRadioStationList();
                        if (!no_pref)
                        {
                            STAT_HEADING_LINE();
                            {
                                char KeyName[8];
                                AudioEngine.GetRadioStationNameKey(FindMostFavoriteRadioStation(), KeyName);
                                STAT_TEXT_LINE(KeyName);
                            }
                        }
                        break;
                    }
                    case LEAST_FAVORITE_RADIO_STATION:
                    {
                        bool8 no_pref = PopulateFavoriteRadioStationList();
                        if (!no_pref)
                        {
                            STAT_HEADING_LINE();
                            {
                                char KeyName[8];
                                AudioEngine.GetRadioStationNameKey(FindLeastFavoriteRadioStation(), KeyName);
                                STAT_TEXT_LINE(KeyName);
                            }
                        }
                        break;
                    }
                    case CURRENT_WEAPON_SKILL:
                    {
                        uint16 CurrentWeaponType = FindPlayerPed() ? FindPlayerPed()->GetWeapon()->GetWeaponType() : 0;

                        if (CurrentWeaponType == WEAPONTYPE_TEC9)
                            CurrentWeaponType = WEAPONTYPE_MICRO_UZI;

                        if (CurrentWeaponType >= WEAPONTYPE_PISTOL && CurrentWeaponType <= WEAPONTYPE_TEC9)
                        {
                            uint8 CurrentWeaponTypeDisplay = CurrentWeaponType - WEAPONTYPE_PISTOL + 1;
                            STAT_NUMBER_LINE(int32,
                                             GetStatValue(CurrentWeaponTypeDisplay + WEAPONTYPE_PISTOL_SKILL - 1),
                                             NUMBER_IS_INT);

                            if (FindPlayerPed() && FindPlayerPed()->GetWeapon()->GetWeaponType() == WEAPONTYPE_TEC9)
                                CurrentWeaponTypeDisplay = 11;

                            if (CurrentWeaponTypeDisplay < 10)
                                sprintf(gString, "STWE00%d", CurrentWeaponTypeDisplay);
                            else if (CurrentWeaponTypeDisplay < 100)
                                sprintf(gString, "STWE0%d", CurrentWeaponTypeDisplay);
                            else
                                sprintf(gString, "STWE%d", CurrentWeaponTypeDisplay);
                            STAT_TEXT_LINE(gString);
                        }
                        break;
                    }
                    case WEAPON_SKILLS:
                        STAT_HEADING_LINE();
                        for (uint16 lwt = 1; lwt <= 10; lwt++)
                        {
                            if (lwt < 10)
                                sprintf(gString, "STWE00%d", lwt);
                            else
                                sprintf(gString, "STWE0%d", lwt);

                            if (FindPlayerPed(-1))
                            {
                                switch (FindPlayerPed(-1)->GetWeaponSkill((eWeaponType)(lwt + WEAPONTYPE_PISTOL - 1)))
                                {
                                case WEAPONSKILL_STD:
                                    strcpy(gString2, "WS_STD");
                                    break;
                                case WEAPONSKILL_PRO:
                                    strcpy(gString2, "WS_PRO");
                                    break;
                                default:
                                    strcpy(gString2, "WS_POOR");
                                    break;
                                }
                            }

                            if (Index == LineID)
                            {
                                GxtCharStrcpy(gGxtString, TheText.Get(gString));
                                GxtCharStrcpy(gGxtString2, TheText.Get(gString2));
                                return 0;
                            }
                            Index++;
                        }
                        break;
                    case STRONGEST_GANG_1:
                    case STRONGEST_GANG_2:
                    case STRONGEST_GANG_3:
                    {
                        Int32 Gang = stat_num - 331;
                        Int32 GangStrength = CGangWars::GangRatingStrength[Gang];
                        if (CGangWars::GangRatings[Gang] >= 0)
                        {
                            sprintf(gString2, "ST_GNG%d", CGangWars::GangRatings[Gang]);
                            sprintf(gString, "ST_LAB%d", Gang);
                            {
                                GxtChar *LabelString = TheText.Get(gString);
                                if (Index == LineID)
                                {
                                    GxtCharStrcpy(gGxtString, LabelString);
                                    GxtCharStrcpy(gGxtString2, TheText.Get(gString2));
                                    return 0;
                                }
                                Index++;
                                sprintf(gString, "%d", GangStrength);
                                AsciiToGxtChar(gString, gGxtString2);
                                if (Index == LineID)
                                {
                                    gGxtString[0] = 0;
                                    GxtCharStrcpy(gGxtString2, gGxtString2);
                                    return 0;
                                }
                                Index++;
                            }
                        }
                        break;
                    }
                    }
                }
            }
        }
        co++;
    }

    return Index;
}

#undef STAT_HEADING_LINE
#undef STAT_TEXT_LINE
#undef STAT_NUMBER_LINE
#undef STAT_TWO_NUMBER_LINE

void CStats::BuildStatLine(char *TEXT, void *NumberPtr, Int32 bNumberIsFloat, void *NumberPtr2, Int32 Type)
{
    int32 inum1, inum2;
    float fnum1, fnum2;

    if (TEXT == NULL)
        return;

    gString2[0] = '\0';

    if (Type == 1)
    {
        int32 n1 = *(int32 *)NumberPtr;
        int32 n2 = *(int32 *)NumberPtr2;
        if (n2 < 10)
        {
            sprintf(gString2, "%d:0%d", n1, n2);
        }
        else
        {
            sprintf(gString2, "%d:%d", n1, n2);
        }
    }
    else if (NumberPtr2 != NULL)
    {
        switch (bNumberIsFloat)
        {
        case NUMBER_IS_INT:
            inum1 = *(Int32 *)NumberPtr;
            inum2 = *(Int32 *)NumberPtr2;
            sprintf(gString2, " %d %s %d", inum1, GxtCharToAscii(TheText.Get("FEST_OO"), 0), inum2);
            break;
        case NUMBER_IS_FLOAT:
            fnum1 = *(float *)NumberPtr;
            fnum2 = *(float *)NumberPtr2;
            sprintf(gString2, "%.2f %s %.2f", fnum1, GxtCharToAscii(TheText.Get("FEST_OO"), 0), fnum2);
            break;
        case NUMBER_IS_CASH:
            fnum1 = *(float *)NumberPtr;
            fnum2 = *(float *)NumberPtr2;
            sprintf(gString2, "$%.2f %s $%.2f", fnum1, GxtCharToAscii(TheText.Get("FEST_OO"), 0), fnum2);
            break;
        }
    }
    else if (NumberPtr != NULL)
    {
        switch (bNumberIsFloat)
        {
        case NUMBER_IS_INT:
            inum1 = *(Int32 *)NumberPtr;
            sprintf(gString2, "%d", inum1);
            break;
        case NUMBER_IS_FLOAT:
            fnum1 = *(float *)NumberPtr;
            sprintf(gString2, "%.2f", fnum1);
            break;
        case NUMBER_IS_PERCENT:
            fnum1 = *(float *)NumberPtr;
            sprintf(gString2, "%0.2f%%", fnum1);
            break;
        case NUMBER_IS_DEGREES:
            inum1 = *(Int32 *)NumberPtr;
            sprintf(gString2, "%d|", inum1);
            break;
        case NUMBER_IS_WEIGHT:
            inum1 = *(Int32 *)NumberPtr;
            if (CLocalisation::Metric())
                sprintf(gString2, "%dkgs", (Int32)(inum1 * 0.4536f));
            else
                sprintf(gString2, "%dlbs", inum1);
            break;
        case NUMBER_IS_CASH:
            fnum1 = *(float *)NumberPtr;
            sprintf(gString2, "$%.2f", fnum1);
            break;
        case NUMBER_IS_METERS:
            fnum1 = *(float *)NumberPtr;
            sprintf(gString2, "%.2f m", fnum1);
            break;
        case NUMBER_IS_FEET:
            fnum1 = *(float *)NumberPtr;
            sprintf(gString2, "%.2f ft", fnum1 / 0.3f);
            break;
        case NUMBER_IS_MILES:
            fnum1 = *(float *)NumberPtr;
            sprintf(gString2, "%.2f %s", fnum1, GxtCharToAscii(TheText.Get("ST_MILE"), 0));
            break;
        case NUMBER_IS_SECONDS:
            inum1 = *(Int32 *)NumberPtr;
            sprintf(gString2, "%d %s", inum1, GxtCharToAscii(TheText.Get("ST_SECS"), 0));
            break;
        }
    }

    GxtCharStrcpy(gGxtString, TheText.Get(TEXT));

    CFont::FilterOutTokensFromString(gGxtString);

    AsciiToGxtChar(gString2, gGxtString2);
}

Int32 CStats::ConvertToMins(Int32 TimeInSecs)
{
    Int32 theCurrentTime = 0;

    while (TimeInSecs >= 60)
    {
        TimeInSecs -= 60;
        theCurrentTime++;
    }

    return theCurrentTime;
}

Int32 CStats::ConvertToSecs(Int32 TimeInSecs)
{
    while (TimeInSecs >= 60)
        TimeInSecs -= 60;

    return ABS(TimeInSecs);
}

bool8 CStats::SafeToShowThisStat(uint8 index)
{
    if (CLocalisation::GermanGame())
    {
        switch (index)
        {
        case HIGHEST_PED_KILLS_ON_SPREE:
        case HIGHEST_POLICE_KILLS_ON_SPREE:
        case HIGHEST_CIV_VEHICLES_DESTROYED_ON_SPREE:
        case HIGHEST_COP_VEHICLES_DESTROYED_ON_SPREE:
        case HIGHEST_TANKS_DESTROYED_ON_SPREE:
        case KILL_FRENZIES_ATTEMPTED:
        case KILL_FRENZIES_PASSED:
        case TOTAL_LEGITIMATE_KILLS:
            return false;
        }
    }
    return true;
}

void CStats::ProcessReactionStatsOnIncrement(UInt8 index)
{
    switch (index)
    {
    case ENERGY:
        if (GetStatValue(ENERGY) > 1000.0f)
            IncrementStat(FAT, GetStatValue(ENERGY) - 1000.0f);
        break;
    case STAMINA:
    case UNDERWATER_BREATH_STAMINA:
        if (GetStatValue(ENERGY) < 0.0f)
            DecrementStat(FAT, 23.0f);
        break;
    }
}

bool8 CStats::CheckForThreshold(float *stored_value, float new_value)
{
    bool8 valid_new_value = false;

    // a change of more than 40 since the last value stored
    if (*stored_value + 40.0f < new_value || *stored_value - 40.0f > new_value)
    {
        *stored_value = new_value;
        return true;
    }
    return valid_new_value;
}

bool8 CStats::IsStatCapped(UInt16 index)
{
    switch (index)
    {
    case FAT:
    case STAMINA:
    case BODY_MUSCLE:
    case MAX_HEALTH:
    case SEX_APPEAL:
    case RESPECT_GIRLFRIEND:
    case RESPECT_CLOTHES:
    case RESPECT_FITNESS:
    case WEAPONTYPE_PISTOL_SKILL:
    case WEAPONTYPE_PISTOL_SILENCED_SKILL:
    case WEAPONTYPE_DESERT_EAGLE_SKILL:
    case WEAPONTYPE_SHOTGUN_SKILL:
    case WEAPONTYPE_SAWNOFF_SHOTGUN_SKILL:
    case WEAPONTYPE_SPAS12_SHOTGUN_SKILL:
    case WEAPONTYPE_MICRO_UZI_SKILL:
    case WEAPONTYPE_MP5_SKILL:
    case WEAPONTYPE_AK47_SKILL:
    case WEAPONTYPE_M4_SKILL:
    case WEAPONTYPE_SNIPERRIFLE_SKILL:
    case SEX_APPEAL_CLOTHES:
    case DRIVING_SKILL:
    case ARMOUR:
    case ENERGY:
    case FLYING_SKILL:
    case UNDERWATER_BREATH_STAMINA:
    case BIKE_SKILL:
    case CYCLE_SKILL:
    case LUCK:
    case HORSESHOES_COLLECTED:
    case TOTAL_HORSESHOES:
    case OYSTERS_COLLECTED:
    case TOTAL_OYSTERS:
        return true;
    }
    return false;
}

void CStats::ProcessReactionStatsOnDecrement(UInt8 index)
{
    switch (index)
    {
    case ENERGY:
        if (GetStatValue(ENERGY) < 0.0f)
            DecrementStat(FAT, 23.0f);
        break;
    }
}

void CStats::DisplayScriptStatUpdateMessage(bool8 IncOrDec, UInt32 StatIndex, float fValue)
{
    if (!bShowUpdateStats)
        return;

    if (IsStatCapped(StatIndex) && GetStatValue(StatIndex) >= 1000.0f)
        return;

    switch (StatIndex)
    {
    case RESPECT_TOTAL:
        CHud::SetHelpMessageStatUpdate(IncOrDec, StatIndex, fValue, 1000.0f);
        break;
    case GIRLFRIEND_DENISE:
    case GIRLFRIEND_MICHELLE:
    case GIRLFRIEND_HELENA:
    case GIRLFRIEND_BARBARA:
    case GIRLFRIEND_KATIE:
    case GIRLFRIEND_MILLIE:
        CHud::SetHelpMessageStatUpdate(IncOrDec, StatIndex, fValue, 100.0f);
        break;
    case PIMPING_LEVEL:
        CHud::SetHelpMessageStatUpdate(IncOrDec, StatIndex, fValue, 10.0f);
        break;
    case GANG_MEMBER_COUNT:
        if (FindPlayerPed(-1))
        {
            float max_members =
                MIN(FindMaxNumberOfGroupMembers(), FindPlayerPed(-1)->GetPlayerData()->m_nScriptLimitToGangSize);
            CHud::SetHelpMessageStatUpdate(IncOrDec, StatIndex, fValue, max_members);
        }
        break;
    case FAT:
    case STAMINA:
    case BODY_MUSCLE:
    case MAX_HEALTH:
    case SEX_APPEAL:
    case WEAPONTYPE_PISTOL_SKILL:
    case WEAPONTYPE_PISTOL_SILENCED_SKILL:
    case WEAPONTYPE_DESERT_EAGLE_SKILL:
    case WEAPONTYPE_SHOTGUN_SKILL:
    case WEAPONTYPE_SAWNOFF_SHOTGUN_SKILL:
    case WEAPONTYPE_SPAS12_SHOTGUN_SKILL:
    case WEAPONTYPE_MICRO_UZI_SKILL:
    case WEAPONTYPE_MP5_SKILL:
    case WEAPONTYPE_AK47_SKILL:
    case WEAPONTYPE_M4_SKILL:
    case WEAPONTYPE_SNIPERRIFLE_SKILL:
    case GAMBLING:
    case DRIVING_SKILL:
    case ARMOUR:
    case ENERGY:
    case FLYING_SKILL:
    case UNDERWATER_BREATH_STAMINA:
    case BIKE_SKILL:
    case CYCLE_SKILL:
    case LUCK:
        if (fValue > 1.0f)
            CHud::SetHelpMessageStatUpdate(IncOrDec, StatIndex, fValue, 1000.0f);
        break;
    }
}

void CStats::CheckForStatsMessage(bool bInitialize)
{
    if (!bShowUpdateStats)
        return;

    for (uint32 c = 0; c < 128 && c < TotalNumStatMessages; c++)
    {
        if (StatMessage[c].processed)
            continue;

        if (StatMessage[c].condition)
        {
            if (GetStatValue(StatMessage[c].stat_num) >= StatMessage[c].value)
            {
                StatMessage[c].processed = true;

                for (uint32 ndxToggle = 0; ndxToggle < 128 && ndxToggle < TotalNumStatMessages; ndxToggle++)
                {
                    if (c != ndxToggle && StatMessage[c].stat_num == StatMessage[ndxToggle].stat_num &&
                        StatMessage[c].value == StatMessage[ndxToggle].value)
                    {
                        if (StatMessage[c].condition != StatMessage[ndxToggle].condition)
                            StatMessage[ndxToggle].processed = false;
                    }
                }

                if (!bInitialize)
                    CHud::SetHelpMessage(StatMessage[c].TextLabel, TheText.Get(StatMessage[c].TextLabel), false, false,
                                         false, 0);
            }
        }
        else
        {
            if (GetStatValue(StatMessage[c].stat_num) <= StatMessage[c].value)
            {
                StatMessage[c].processed = true;

                for (uint32 ndxToggle = 0; ndxToggle < 128 && ndxToggle < TotalNumStatMessages; ndxToggle++)
                {
                    if (c != ndxToggle && StatMessage[c].stat_num == StatMessage[ndxToggle].stat_num &&
                        StatMessage[c].value == StatMessage[ndxToggle].value)
                    {
                        if (StatMessage[c].condition != StatMessage[ndxToggle].condition)
                            StatMessage[ndxToggle].processed = false;
                    }
                }

                if (!bInitialize)
                    CHud::SetHelpMessage(StatMessage[c].TextLabel, TheText.Get(StatMessage[c].TextLabel), false, false,
                                         false, 0);
            }
        }
    }
}

void CStats::LoadStatUpdateConditions()
{
    char name[80];
    char cond[9];
    char textid[8];
    float value = 0.0f;
    int32 num = 0;
    uint32 c;
    char *pLine;

    CFileMgr::SetDir("");
    u_native fid = CFileMgr::OpenFile("DATA\\STATDISP.DAT", "rb");

    TotalNumStatMessages = 0;
    c = 0;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine != '#' && *pLine != '\0')
        {
            sscanf(pLine, "%d %s %s %f %s", &num, name, cond, &value, textid);

            StatMessage[c].stat_num = num;

            if (!strcmp(cond, "lessthan"))
            {
                StatMessage[c].condition = 0;
                StatMessage[c].processed = true;
            }
            else if (!strcmp(cond, "morethan"))
            {
                StatMessage[c].condition = 1;
                StatMessage[c].processed = false;
            }

            StatMessage[c].value = value;
            strcpy(StatMessage[c].TextLabel, textid);

            c++;
        }
    }

    TotalNumStatMessages = c;

    CFileMgr::CloseFile(fid);
}

void CStats::LoadActionReactionStats()
{
    char name[80];
    float value = 0.0f;
    int32 num = 0;
    char *pLine;

    CFileMgr::SetDir("");
    u_native fid = CFileMgr::OpenFile("DATA\\AR_STATS.DAT", "rb");

    uint32 c_num = 0;
    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;
        sscanf(pLine, "%d %s %f", &num, name, &value);
        StatReactionValue[num] = value;

        // the DWARF has c_num as a constant 0: the increment is dead, but it gives the passes that don't
        // `continue` one tail (lines 2071-2074 have no code), which puts the loop's latch after the '#'/'\0' test
        c_num++;
    }
    CFileMgr::CloseFile(fid);
}

Int32 CStats::FindMaxNumberOfGroupMembers()
{
    float StatVal = GetStatValue(RESPECT_TOTAL);
    Int32 ReturnVal;

    if (StatVal < 10.0f)
        ReturnVal = 0;
    else if (StatVal < 60.0f)
        ReturnVal = 2;
    else if (StatVal < 160.0f)
        ReturnVal = 3;
    else if (StatVal < 330.0f)
        ReturnVal = 4;
    else if (StatVal < 540.0f)
        ReturnVal = 5;
    else if (StatVal < 800.0f)
        ReturnVal = 6;
    else
        ReturnVal = 7;

    return ReturnVal;
}

void CStats::UpdateRespectStat(bool8 reset)
{
    static float old_diff_value = -99.0f;
    static float oldRespect_Total = -99.0f;
    float Respect_Total = 0.0f;

    if (reset)
    {
        usingRespectCheat = false;
        oldRespect_Total = -99.0f;
        old_diff_value = -99.0f;
        return;
    }

    float Added_Running_Respect = GetStatValue(RESPECT);
    Respect_Total += Added_Running_Respect * 0.4f;

    float Added_Mission_Respect =
        GetStatValue(RESPECT_MISSION) * 1000.0f / CMaths::Max(1.0f, GetStatValue(RESPECT_MISSION_TOTAL));
    Respect_Total += Added_Mission_Respect * 0.36f;

    float Added_Girlfriend = GetStatValue(RESPECT_GIRLFRIEND);
    Respect_Total += Added_Girlfriend * 0.03f;

    float Added_Territory = CMaths::Max(0.0f, CGangWars::GetTerritoryUnderControlPercentage() - 0.2f) * 1000.0f / 0.8f;
    Respect_Total += Added_Territory * 0.05f;

    float Added_Money = CMaths::Min(1.0f, CWorld::Players[CWorld::PlayerInFocus].Score / 10000000.0f) * 1000.0f;
    Respect_Total += Added_Money * 0.05f;

    float Added_Muscle = GetStatValue(BODY_MUSCLE);
    Respect_Total += Added_Muscle * 0.03f;

    float Added_Clothes = GetStatValue(RESPECT_CLOTHES);
    Respect_Total += Added_Clothes * 0.03f;

    float Added_Tags = CTagManager::GetPercentageTagged() * 10;
    Respect_Total += Added_Tags * 0.05f;

    if (Respect_Total < 0.0f)
        Respect_Total = 0.0f;

    if (!CLoadingScreen::IsActive())
    {
        float _RespectTotal;

        if (CCheat::IsCheatActive(CCheat::RESPECT_CHEAT))
        {
            Respect_Total = 1000.0f;
            usingRespectCheat = true;
        }
        else if (usingRespectCheat)
        {
            usingRespectCheat = false;
        }
    }

    if ((Int32)oldRespect_Total != (Int32)Respect_Total)
    {
        SetStatValue(RESPECT_TOTAL, Respect_Total);

        if (Respect_Total > old_diff_value || oldRespect_Total < 2.0f)
        {
            if (oldRespect_Total != -99.0f && old_diff_value != -99.0f)
            {
                if (CheckForThreshold(&old_diff_value, Respect_Total) || oldRespect_Total < 2.0f)
                    DisplayScriptStatUpdateMessage(1, RESPECT_TOTAL, Respect_Total);
            }

            if (Respect_Total < oldRespect_Total)
                old_diff_value = Respect_Total;
        }
        else
        {
            if (oldRespect_Total != -99.0f && old_diff_value != -99.0f)
            {
                if (CheckForThreshold(&old_diff_value, Respect_Total) || Respect_Total < 2.0f)
                    DisplayScriptStatUpdateMessage(0, RESPECT_TOTAL, Respect_Total);
            }

            if (Respect_Total > oldRespect_Total)
                old_diff_value = Respect_Total;
        }

        oldRespect_Total = Respect_Total;
    }
}

void CStats::UpdateSexAppealStat()
{
    static CVehicle *pLastVehicle;

    float Sex_Appeal_Total;
    float Added_Sex_Appeal_Clothes = GetStatValue(SEX_APPEAL_CLOTHES) * 0.5f;
    Sex_Appeal_Total = 0.0f + Added_Sex_Appeal_Clothes;

    float Added_Car = 0.0f;
    if (FindPlayerVehicle(-1, false))
    {
        pLastVehicle = FindPlayerVehicle(-1, false);
        REGREF(pLastVehicle, (CEntity **)&pLastVehicle);
    }

    if (pLastVehicle && (pLastVehicle->GetPosition() - FindPlayerCoors(-1)).Magnitude2D() < 35.0f)
    {
        Added_Car = CMaths::Max(0.0f, CMaths::Min(1000.0f, pLastVehicle->m_nHealth * 2 - 1000.0f));

        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(pLastVehicle->GetModelIndex()))->GetVehicleList())
        {
        case 2:
        case 3:
        case 9:
            break;
        // a case label for the default: SimplifyCFG removes it and moves the last case into its slot, which gives the
        // original's 0.3/0.1 literal order (8, 0 or both: unconfirmed)
        case 8:
        default:
            Added_Car *= 0.5f;
            break;
        case 4:
        case 6:
        case 10:
            Added_Car *= 0.3f;
            break;
        case 1:
        case 5:
        case 7:
        case 11:
            Added_Car *= 0.1f;
            break;
        }
    }

    Sex_Appeal_Total = Sex_Appeal_Total + Added_Car * 0.5f;
    if (Sex_Appeal_Total < 0.0f)
        Sex_Appeal_Total = 0.0f;
    if (Sex_Appeal_Total > 1000.0f)
        Sex_Appeal_Total = 1000.0f;

    if (!CLoadingScreen::IsActive())
    {
        // the else-if arm assigning Sex_Appeal_Total too is what lets SimplifyCFG sink both usingSexCheat stores
        float _SexAppealTotal = Sex_Appeal_Total;
        if (CCheat::IsCheatActive(CCheat::SEXAPPEAL_CHEAT))
        {
            usingSexCheat = true;
            Sex_Appeal_Total = 1000.0f;
        }
        else if (usingSexCheat)
        {
            usingSexCheat = false;
            Sex_Appeal_Total = _SexAppealTotal;
        }
    }

    SetStatValue(SEX_APPEAL, Sex_Appeal_Total);
}

void CStats::UpdateFatAndMuscleStats(uint32 nExerciseRate)
{
    static uint8 dispMessage;

    if (m_FatCounter > StatReactionValue[STAT_TIMELIMIT_FAT_ADJUST] * 1000.0f)
    {
        m_FatCounter = 0;

        if (GetStatValue(FAT) > 0.0f)
        {
            DecrementStat(FAT, StatReactionValue[STAT_DEC_FAT]);
            IncrementStat(BODY_MUSCLE, StatReactionValue[STAT_INC_BODY_MUSCLE]);

            if (dispMessage == 1)
                dispMessage = 2;
            else
                dispMessage = 1;

            if (dispMessage == 1)
                DisplayScriptStatUpdateMessage(0, FAT, StatReactionValue[STAT_DEC_FAT]);
            else
                DisplayScriptStatUpdateMessage(1, BODY_MUSCLE, StatReactionValue[STAT_INC_BODY_MUSCLE]);
        }
        else
        {
            DecrementStat(BODY_MUSCLE, StatReactionValue[STAT_DEC_BODY_MUSCLE]);
            dispMessage = 3;
            DisplayScriptStatUpdateMessage(0, BODY_MUSCLE, StatReactionValue[STAT_DEC_BODY_MUSCLE]);
        }
    }
    else
        m_FatCounter += CTimer::GetTimeElapsedInMilliseconds() * nExerciseRate / 10;

    if (m_MaxHealthCounter > StatReactionValue[STAT_TIMELIMIT_MAX_HEALTH] * 1000.0f)
    {
        IncrementStat(MAX_HEALTH, StatReactionValue[STAT_INC_MAX_HEALTH]);
        DisplayScriptStatUpdateMessage(1, MAX_HEALTH, StatReactionValue[STAT_INC_MAX_HEALTH]);
        m_MaxHealthCounter = 0;
    }
    else
        m_MaxHealthCounter += CTimer::GetTimeElapsedInMilliseconds();
}

void CStats::UpdateStatsWhenSprinting()
{
    UpdateFatAndMuscleStats(StatReactionValue[STAT_EXERCISE_RATE_SPRINT]);

    if (m_SprintStaminaCounter > StatReactionValue[STAT_TIMELIMIT_SPRINT_STAMINA] * 1000.0f)
    {
        m_SprintStaminaCounter = 0;
        IncrementStat(STAMINA, StatReactionValue[STAT_INC_SPRINT_STAMINA]);
        DisplayScriptStatUpdateMessage(1, STAMINA, StatReactionValue[STAT_INC_SPRINT_STAMINA]);
    }
    else
        m_SprintStaminaCounter += CTimer::GetTimeElapsedInMilliseconds();
}

void CStats::UpdateStatsWhenRunning()
{
    UpdateFatAndMuscleStats(StatReactionValue[STAT_EXERCISE_RATE_RUN]);

    if (m_RunningCounter > StatReactionValue[STAT_TIMELIMIT_RUNNING] * 1000.0f)
    {
        m_RunningCounter = 0;
        IncrementStat(STAMINA, StatReactionValue[STAT_INC_RUNNING]);
        DisplayScriptStatUpdateMessage(1, STAMINA, StatReactionValue[STAT_INC_RUNNING]);
    }
    else
        m_RunningCounter += CTimer::GetTimeElapsedInMilliseconds();
}

static TweakFloat CYCLE_SKILL_SPEED_STD = 0.2f;
static TweakFloat CYCLE_SKILL_SPEED_INAIR = 0.05f;
static TweakFloat CYCLE_SKILL_INC_STD = 1.0f;
static TweakFloat CYCLE_SKILL_INC_SPRINT = 1.5f;
static TweakFloat CYCLE_SKILL_INC_SPECIAL = 3.0f;

void CStats::UpdateStatsWhenCycling(bool bSprinting, CBmx *pBmx)
{
    if (pBmx->m_fGasPedal != 0.0f || bSprinting == true)
    {
        UpdateFatAndMuscleStats(bSprinting ? StatReactionValue[STAT_EXERCISE_RATE_CYCLE_SPRINT]
                                           : StatReactionValue[STAT_EXERCISE_RATE_CYCLE]);

        if (m_CycleStaminaCounter > StatReactionValue[STAT_TIMELIMIT_CYCLE_STAMINA] * 1000.0f)
        {
            m_CycleStaminaCounter = 0;
            IncrementStat(STAMINA, StatReactionValue[STAT_INC_CYCLE_STAMINA]);
            DisplayScriptStatUpdateMessage(1, STAMINA, StatReactionValue[STAT_INC_CYCLE_STAMINA]);
        }
        else
            m_CycleStaminaCounter += CTimer::GetTimeElapsedInMilliseconds();
    }

    if (m_CycleSkillCounter > StatReactionValue[STAT_TIMELIMIT_CYCLE_SKILL] * 1000.0f)
    {
        m_CycleSkillCounter = 0;
        IncrementStat(CYCLE_SKILL, StatReactionValue[STAT_INC_CYCLE_SKILL]);
        DisplayScriptStatUpdateMessage(1, CYCLE_SKILL, StatReactionValue[STAT_INC_CYCLE_SKILL]);
    }
    else
    {
        float fIncMult;
        if (pBmx->nNoOfContactWheels < 2 &&
            pBmx->m_vecMoveSpeed.MagnitudeSqr() > CYCLE_SKILL_SPEED_INAIR * CYCLE_SKILL_SPEED_INAIR)
            fIncMult = CYCLE_SKILL_INC_SPECIAL;
        else if (pBmx->m_vecMoveSpeed.MagnitudeSqr() > CYCLE_SKILL_SPEED_STD * CYCLE_SKILL_SPEED_STD)
            fIncMult = bSprinting ? CYCLE_SKILL_INC_SPRINT : CYCLE_SKILL_INC_STD;
        else
            return;

        m_CycleSkillCounter += (UInt32)CMaths::Ceil(fIncMult * CTimer::GetTimeElapsedInMilliseconds());
    }
}

void CStats::UpdateStatsWhenSwimming(bool bUnderWater, bool bSprinting)
{
    UpdateFatAndMuscleStats((bUnderWater || bSprinting) ? StatReactionValue[STAT_EXERCISE_RATE_SWIM_SPRINT]
                                                        : StatReactionValue[STAT_EXERCISE_RATE_SWIM]);

    if (m_SwimStaminaCounter > StatReactionValue[STAT_TIMELIMIT_SWIM_STAMINA] * 1000.0f)
    {
        m_SwimStaminaCounter = 0;
        IncrementStat(STAMINA, StatReactionValue[STAT_INC_SWIM_STAMINA]);
        DisplayScriptStatUpdateMessage(1, STAMINA, StatReactionValue[STAT_INC_SWIM_STAMINA]);
    }
    else
        m_SwimStaminaCounter += CTimer::GetTimeElapsedInMilliseconds();

    if (bUnderWater == true)
    {
        if (m_SwimUnderWaterCounter > StatReactionValue[STAT_TIMELIMIT_BREATH_UNDERWATER] * 1000.0f)
        {
            m_SwimUnderWaterCounter = 0;
            IncrementStat(UNDERWATER_BREATH_STAMINA, StatReactionValue[STAT_INC_BREATH_UNDERWATER]);
            DisplayScriptStatUpdateMessage(1, UNDERWATER_BREATH_STAMINA, StatReactionValue[STAT_INC_BREATH_UNDERWATER]);
        }
        else
            m_SwimUnderWaterCounter += CTimer::GetTimeElapsedInMilliseconds();
    }
}

static TweakFloat DRIVING_STD_STAT_SPEED = 0.2f;
static TweakFloat DRIVING_STD_STAT_RATE = 0.5f;
static TweakFloat DRIVING_FAST_STAT_SPEED = 0.8f;
static TweakFloat DRIVING_FAST_STAT_RATE = 1.5f;

void CStats::UpdateStatsWhenDriving(CVehicle *pVehicle)
{
    CAutomobile *pCar = NULL;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        pCar = (CAutomobile *)pVehicle;

    if (m_DrivingCounter > StatReactionValue[STAT_TIMELIMIT_DRIVING_SKILL] * 1000.0f)
    {
        m_DrivingCounter = 0;
        IncrementStat(DRIVING_SKILL, StatReactionValue[STAT_INC_DRIVING_SKILL]);
        DisplayScriptStatUpdateMessage(1, DRIVING_SKILL, StatReactionValue[STAT_INC_DRIVING_SKILL]);
    }
    else
    {
        float fSpeed = pVehicle->m_vecMoveSpeed.Magnitude();
        if (fSpeed > DRIVING_FAST_STAT_SPEED || (pCar && pCar->nNoOfContactWheels == 0))
            m_DrivingCounter += DRIVING_FAST_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
        else if (fSpeed > DRIVING_STD_STAT_SPEED)
            m_DrivingCounter += DRIVING_STD_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
    }
}

static TweakFloat FLYING_STD_STAT_SPEED = 0.5f;
static TweakFloat FLYING_STD_STAT_RATE = 0.5f;
static TweakFloat FLYING_FAST_STAT_SPEED = 1.3f;
static TweakFloat FLYING_FAST_STAT_RATE = 1.5f;

void CStats::UpdateStatsWhenFlying(CVehicle *pVehicle)
{
    if (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_CAR)
        return;

    CAutomobile *pCar = (CAutomobile *)pVehicle;

    if (m_FlyingCounter > StatReactionValue[STAT_TIMELIMIT_FLYING_SKILL] * 1000.0f)
    {
        m_FlyingCounter = 0;
        IncrementStat(FLYING_SKILL, StatReactionValue[STAT_INC_FLYING_SKILL]);
        DisplayScriptStatUpdateMessage(1, FLYING_SKILL, StatReactionValue[STAT_INC_FLYING_SKILL]);
    }
    else if (pCar->nNoOfContactWheels == 0)
    {
        float fSpeed = pVehicle->m_vecMoveSpeed.Magnitude();
        if (fSpeed > FLYING_FAST_STAT_SPEED || pVehicle->GetMatrix().GetUp().z < 0.0f)
            m_FlyingCounter += FLYING_FAST_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
        else if (fSpeed > FLYING_STD_STAT_SPEED)
            m_FlyingCounter += FLYING_STD_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
    }
}

static TweakFloat MOTORBIKE_STD_STAT_SPEED = 0.2f;
static TweakFloat MOTORBIKE_STD_STAT_RATE = 0.5f;
static TweakFloat MOTORBIKE_FAST_STAT_SPEED = 0.6f;
static TweakFloat MOTORBIKE_FAST_STAT_RATE = 1.5f;
static TweakFloat MOTORBIKE_STD_STAT_SPEED_MIN = 0.1f;

void CStats::UpdateStatsWhenOnMotorBike(CBike *pBike)
{
    if (m_BikeCounter > StatReactionValue[STAT_TIMELIMIT_MOTORBIKE_SKILL] * 1000.0f)
    {
        m_BikeCounter = 0;
        IncrementStat(BIKE_SKILL, StatReactionValue[STAT_INC_MOTORBIKE_SKILL]);
        DisplayScriptStatUpdateMessage(1, BIKE_SKILL, StatReactionValue[STAT_INC_MOTORBIKE_SKILL]);
    }
    else
    {
        float fSpeed = pBike->m_vecMoveSpeed.Magnitude();
        if (fSpeed > MOTORBIKE_FAST_STAT_SPEED ||
            (fSpeed > MOTORBIKE_STD_STAT_SPEED_MIN && pBike->nNoOfContactWheels < 3))
            m_BikeCounter += MOTORBIKE_FAST_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
        else if (fSpeed > MOTORBIKE_STD_STAT_SPEED)
            m_BikeCounter += MOTORBIKE_STD_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
    }
}

void CStats::UpdateStatsWhenWeaponHit(int32 nWeaponType)
{
    int32 nStatIndex = CWeaponInfo::GetSkillStatIndex((eWeaponType)nWeaponType);
    int32 nWeaponIndex = nStatIndex - WEAPONTYPE_PISTOL_SKILL;
    float fOldSkill = GetStatValue(nStatIndex);

    if (!CGameLogic::IsCoopGameGoingOn() && fOldSkill < 1000.0f)
    {
        // nStatIndex - 57 is the skill's STAT_INC_*_SKILL row and nStatIndex - 23 its STAT_TIMELIMIT_*_SKILL row (the
        // AK47's and M4's time limits the other way round from their names)
        IncrementStat(nStatIndex, StatReactionValue[nStatIndex - 57]);

        if (m_LastWeaponTypeFired == nWeaponIndex)
        {
            if (m_WeaponCounter > StatReactionValue[nStatIndex - 23])
            {
                DisplayScriptStatUpdateMessage(1, nStatIndex, StatReactionValue[nStatIndex - 57] * m_WeaponCounter);
                m_WeaponCounter = 0;
            }
            else
                m_WeaponCounter++;
        }
        else
        {
            m_WeaponCounter = 0;
            m_LastWeaponTypeFired = nWeaponIndex;
        }
    }
}

void CStats::UpdateStatsWhenFighting()
{
    UpdateFatAndMuscleStats(StatReactionValue[STAT_EXERCISE_RATE_FIGHT]);
}

void CStats::UpdateStatsOnRespawn()
{
    if (m_DeathCounter > StatReactionValue[STAT_TIMELIMIT_DEATH_HEALTH])
    {
        if (GetStatValue(MAX_HEALTH) > 400.0f)
        {
            // original bug: a decrease (STAT_DEC_MAX_HEALTH, and a decrease message) made with IncrementStat
            IncrementStat(MAX_HEALTH, StatReactionValue[STAT_DEC_MAX_HEALTH]);
            DisplayScriptStatUpdateMessage(0, MAX_HEALTH, StatReactionValue[STAT_DEC_MAX_HEALTH]);
        }
        m_DeathCounter = 0;
    }
    else
        m_DeathCounter++;
}

void CStats::UpdateStatsAddToHealth(uint32 nAdd)
{
    m_AddToHealthCounter += nAdd;

    if (m_AddToHealthCounter > StatReactionValue[STAT_TIMELIMIT_ADD_TO_HEALTH])
    {
        IncrementStat(MAX_HEALTH, StatReactionValue[STAT_INC_MAX_HEALTH]);
        DisplayScriptStatUpdateMessage(1, MAX_HEALTH, StatReactionValue[STAT_INC_MAX_HEALTH]);
        m_AddToHealthCounter = 0;
    }
}

float CStats::GetFatAndMuscleModifier(eStatModAbilities nAbility)
{
    // The tuning values are non-const function statics (the DWARF: plain float, no location, listed before
    // fModifier, no lexical blocks for the cases): GlobalOpt folds them only after the early SimplifyCFG, which
    // keeps the clamps as branches (tail-merged) instead of vmax/vmin. The negative jump and take-damage muscle/fat
    // values with += give the original's operand order
    static float BASE_FAT_LEVEL = 200.0f;
    static float BASE_MUSCLE_LEVEL = 50.0f;
    static float MAX_HEALTH_MULT = 220.0f;

    float fModifier = 1.0f;

    switch (nAbility)
    {
    case STAT_MODIFIER_CLIMB_HEIGHT:
        if (GetStatValue(FAT) > 800.0f)
            fModifier = 2.0f;
        else if (GetStatValue(FAT) > 400.0f)
            fModifier = 1.0f;
        else
            fModifier = 0.0f;
        break;
    case STAT_MODIFIER_CLIMB_SPEED:
        static float CLIMB_FAT_MULT = 0.4f;
        static float CLIMB_MUSCLE_MULT = 0.2f;
        fModifier = 1.0f - CLIMB_FAT_MULT * CMaths::Max(0.0f, (GetStatValue(FAT) - BASE_FAT_LEVEL) / 800.0f);
        fModifier += (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * CLIMB_MUSCLE_MULT / 950.0f;
        if (fModifier < 0.7f)
            fModifier = 0.7f;
        break;
    case STAT_MODIFIER_JUMP_SPEED:
        static float JUMP_FAT_MULT = 0.2f;
        static float JUMP_MUSCLE_MULT = -0.1f;
        fModifier = 1.0f - JUMP_FAT_MULT * CMaths::Max(0.0f, (GetStatValue(FAT) - BASE_FAT_LEVEL) / 800.0f);
        fModifier += JUMP_MUSCLE_MULT * (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) / 950.0f;
        if (fModifier < 0.8f)
            fModifier = 0.8f;
        break;
    case STAT_MODIFIER_FIGHT_SPEED:
        static float FIGHT_FAT_MULT = 0.2f;
        static float FIGHT_MUSCLE_MULT = 0.1f;
        fModifier = 1.0f - (GetStatValue(FAT) - BASE_FAT_LEVEL) * FIGHT_FAT_MULT / 800.0f;
        fModifier -= (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * FIGHT_MUSCLE_MULT / 950.0f;
        if (fModifier < 0.8f)
            fModifier = 0.8f;
        break;
    case STAT_MODIFIER_FIGHT_DAMAGE:
        static float FIGHTDAM_FAT_MULT = 0.5f;
        static float FIGHTDAM_MUSCLE_MULT = 1.0f;
        fModifier = 1.0f + (GetStatValue(FAT) - BASE_FAT_LEVEL) * FIGHTDAM_FAT_MULT / 800.0f;
        fModifier += (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * FIGHTDAM_MUSCLE_MULT / 950.0f;
        if (fModifier > 2.0f)
            fModifier = 2.0f;
        break;
    case STAT_MODIFIER_BMX_SPRINT_SPEED:
        static float BMXSPRINT_FAT_MULT = 1.0f;
        static float BMXSPRINT_MUSCLE_MULT = 0.5f;
        static float BMXSPRINT_STAMINA_MULT = 0.5f;
        static float BMXSPRINT_SKILL_MULT = 1.0f;
        fModifier = 1.0f - (GetStatValue(FAT) - BASE_FAT_LEVEL) * BMXSPRINT_FAT_MULT / 800.0f;
        fModifier += (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * BMXSPRINT_MUSCLE_MULT / 950.0f;
        fModifier += GetStatValue(STAMINA) / 1000.0f * BMXSPRINT_STAMINA_MULT;
        fModifier += GetStatValue(CYCLE_SKILL) / 1000.0f * BMXSPRINT_SKILL_MULT;
        if (fModifier > 2.0f)
            fModifier = 2.0f;
        else if (fModifier < 0.25f)
            fModifier = 0.25f;
        break;
    case STAT_MODIFIER_BMX_BUNNYHOP:
        static float BMXHOP_FAT_MULT = 0.5f;
        static float BMXHOP_SKILL_MULT = 1.0f;
        fModifier = 1.0f - (GetStatValue(FAT) - BASE_FAT_LEVEL) * BMXHOP_FAT_MULT / 800.0f;
        fModifier += GetStatValue(CYCLE_SKILL) / 1000.0f * BMXHOP_SKILL_MULT;
        if (fModifier > 2.0f)
            fModifier = 2.0f;
        else if (fModifier < 0.5f)
            fModifier = 0.5f;
        break;
    case STAT_MODIFIER_SPRINT_ENERGY:
        static float SPRINT_MAX_TIME = 3000.0f;
        fModifier = GetStatValue(STAMINA) / 1000.0f * SPRINT_MAX_TIME + 150.0f;
        break;
    case STAT_MODIFIER_BREATH_UNDERWATER:
        static float BREATH_MAX_TIME = 3000.0f;
        // stat 225 first: arm64 loads it before stat 22 (InstCombine then puts the float operand first)
        fModifier =
            (GetStatValue(UNDERWATER_BREATH_STAMINA) + GetStatValue(STAMINA)) / 2000.0f * BREATH_MAX_TIME + 1000.0f;
        break;
    case STAT_MODIFIER_MAX_HEALTH:
        fModifier = GetStatValue(MAX_HEALTH) / 1000.0f * MAX_HEALTH_MULT;
        break;
    case STAT_MODIFIER_MAX_HEALTH_LIMIT:
        fModifier = MAX_HEALTH_MULT;
        break;
    case STAT_MODIFIER_BIKE_WHEELIE_MULT:
        static float BIKE_WHEELIE_FORCE_MULT = 0.5f;
        fModifier = 1.0f + CMaths::Min(1.0f, GetStatValue(BIKE_SKILL) / 1000.0f) * BIKE_WHEELIE_FORCE_MULT;
        break;
    case STAT_MODIFIER_BIKE_BALANCE_FORCE:
        static float BIKE_BALANCE_FORCE_MULT = 0.3f;
        fModifier = 1.0f + CMaths::Min(1.0f, GetStatValue(BIKE_SKILL) / 1000.0f) * BIKE_BALANCE_FORCE_MULT;
        break;
    case STAT_MODIFIER_BIKE_BALANCE_DAMPING:
        static float BIKE_BALANCE_DAMP_MULT = 0.25f;
        fModifier = 1.0f + CMaths::Min(1.0f, GetStatValue(BIKE_SKILL) / 1000.0f) * BIKE_BALANCE_DAMP_MULT;
        break;
    case STAT_MODIFIER_CAR_INAIR_BALANCE:
        static float INAIR_DRIVING_SKILL_MULT = 0.5f;
        static float INAIR_FAT_MULT = 0.5f;
        fModifier = 1.0f + GetStatValue(DRIVING_SKILL) / 1000.0f * INAIR_DRIVING_SKILL_MULT;
        fModifier += (GetStatValue(FAT) - BASE_FAT_LEVEL) * INAIR_FAT_MULT / 800.0f;
        if (fModifier > 1.0f)
            fModifier = 1.0f;
        break;
    case STAT_MODIFIER_TAKE_DAMAGE_MULT:
        static float TAKE_DAMAGE_FAT_MULT = -0.5f;
        static float TAKE_DAMAGE_MUSCLE_MULT = -0.25f;
        fModifier += TAKE_DAMAGE_FAT_MULT * (GetStatValue(FAT) - BASE_FAT_LEVEL) / 800.0f;
        fModifier += TAKE_DAMAGE_MUSCLE_MULT * (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) / 950.0f;
        static float TAKE_DAMAGE_MIN_MOD = 0.5f;
        if (fModifier < TAKE_DAMAGE_MIN_MOD)
            fModifier = TAKE_DAMAGE_MIN_MOD;
        break;
    }

    return fModifier;
}
