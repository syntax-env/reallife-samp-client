// Partial: declarations are added as decompiled units need them.
#pragma once

#include "PedType.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Core/zones.h"

// The DWARF's three anonymous enums of PopCycle.h (lines 13, 20 and 45): the population tables' dimensions. The gang
// ped and car groups follow the type groups (CPopulation's group POPCYCLE_TYPEGROUPS + gang).
enum
{
    POPCYCLE_WEEKDAY,
    POPCYCLE_WEEKEND,
    POPCYCLE_TIMESOFWEEK
};

enum
{
    POPCYCLE_ZONE_BUSINESS,
    POPCYCLE_ZONE_DESERT,
    POPCYCLE_ZONE_ENTERTAINMENT,
    POPCYCLE_ZONE_COUNTRYSIDE,
    POPCYCLE_ZONE_RESIDENTIAL_RICH,
    POPCYCLE_ZONE_RESIDENTIAL_AVERAGE,
    POPCYCLE_ZONE_RESIDENTIAL_POOR,
    POPCYCLE_ZONE_GANGLAND,
    POPCYCLE_ZONE_BEACH,
    POPCYCLE_ZONE_SHOPPING,
    POPCYCLE_ZONE_PARK,
    POPCYCLE_ZONE_INDUSTRY,
    POPCYCLE_ZONE_ENTERTAINMENT_BUSY,
    POPCYCLE_ZONE_SHOPPING_BUSY,
    POPCYCLE_ZONE_SHOPPING_POSH,
    POPCYCLE_ZONE_RESIDENTIAL_RICH_SECLUDED,
    POPCYCLE_ZONE_AIRPORT,
    POPCYCLE_ZONE_GOLF_CLUB,
    POPCYCLE_ZONE_OUT_OF_TOWN_FACTORY,
    POPCYCLE_ZONE_AIRPORT_RUNWAY,
    POPCYCLE_ZONETYPES
};

enum
{
    POPCYCLE_GROUP_WORKERS,
    POPCYCLE_GROUP_BUSINESS,
    POPCYCLE_GROUP_CLUBBERS,
    POPCYCLE_GROUP_FARMERS,
    POPCYCLE_GROUP_BEACHFOLK,
    POPCYCLE_GROUP_PARKFOLK,
    POPCYCLE_GROUP_CASUAL_RICH,
    POPCYCLE_GROUP_CASUAL_AVERAGE,
    POPCYCLE_GROUP_CASUAL_POOR,
    POPCYCLE_GROUP_PROSTITUTES,
    POPCYCLE_GROUP_CRIMINALS,
    POPCYCLE_GROUP_GOLFERS,
    POPCYCLE_GROUP_SERVANTS,
    POPCYCLE_GROUP_AIRCREW,
    POPCYCLE_GROUP_ENTERTAINERS,
    POPCYCLE_GROUP_OUT_OF_TOWN_FACTORY_WORKERS,
    POPCYCLE_GROUP_DESERT_FOLK,
    POPCYCLE_GROUP_AIRCREW_RUNWAY,
    POPCYCLE_TYPEGROUPS
};

class CPopCycle
{
public:
    static uint8 m_nMaxNumPeds[12][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
    static uint8 m_nMaxNumCars[12][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
    static uint8 m_nPercDealers[12][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
    static uint8 m_nPercGang[12][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
    static uint8 m_nPercCops[12][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
    static uint8 m_nPercOther[12][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
    static uint8 m_nPercTypeGroup[12][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES][POPCYCLE_TYPEGROUPS];
    static Int32 m_nCurrentTimeIndex;
    static Int32 m_nCurrentTimeOfWeek;
    static Int32 m_nCurrentZoneType;
    static float m_fCurrentZoneDodgyness;
    static bool m_bCurrentZoneIsGangArea;
    static CZoneInfo *m_pCurrZoneInfo;
    static CZone *m_pCurrZone;
    static float m_fPercDealers;
    static float m_fPercGangs;
    static float m_fPercCops;
    static float m_fPercOther;
    static float m_NumDealers_Peds;
    static float m_NumGangs_Peds;
    static float m_NumCops_Peds;
    static float m_NumOther_Peds;
    static float m_NumDealers_Cars;
    static float m_NumGangs_Cars;
    static float m_NumCops_Cars;
    static float m_NumOther_Cars;
    static void Initialise();
    static void Update();
    static void Display();
    static ePedType PickGangToCreateMembersOf();
    static bool FindNewPedType(ePedType *pNewPedType, Int32 *pNewPedMI, bool bNoGangs, bool bNoCops);
    static void UpdatePercentages();
    static Int32 PickPedMIToStreamInForCurrentZone();
    static bool IsPedAppropriateForCurrentZone(Int32 PedMI);
    static bool IsPedInGroup(Int32 PedMI, Int32 PopGroup);
    static Int32 GetCurrentMaxNumPeds();
    static Int32 GetCurrentMaxNumCars();
    static Int32 GetCurrentPercDealers();
    static Int32 GetCurrentPercGangs();
    static Int32 GetCurrentPercCops();
    static Int32 GetCurrentPercOther_Peds();
    static Int32 GetCurrentPercOther_Cars();
    static Int32 GetCurrentPercTypeGroup(Int32 TypeGroup);
    // the body is from its inlined copy (CStreaming::StreamVehiclesAndPeds)
    static bool ShouldDealerBeStreamedIn() { return m_NumDealers_Peds > 0.03f; }
    static Int32 PickARandomGroupOfOtherPeds();
    static void PlayerKilledADealer();
    static void UpdateDealerStrengths();
    static void UpdateAreaDodgyness();
    static void UpdateIsGangArea();
    static bool PedIsAcceptableInCurrentZone(Int32 MI);
};
