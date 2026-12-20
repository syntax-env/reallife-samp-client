#include "zones.h"
#include "Game.h"
#include "Timer.h"
#include "../Control/gangwars.h"
#include "../Control/script.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Peds/PopCycle.h"
#include "../Text/text.h"
#include <string.h>

// names ours, not the original's (unconfirmed)
#define ZONES_UNLOCK_CHECK_INTERVAL 5000  // ms between checks of the square the player is in
#define ZONES_VISITED_SQUARE_SIZE 600.0f  // the side of each ZonesVisited square

// defined in Peds/Gangs.cpp (its header isn't in the DWARF)
extern "C" UInt8 gaGangColoursR[10];
extern "C" UInt8 gaGangColoursG[10];
extern "C" UInt8 gaGangColoursB[10];

CVector FindPlayerCoors(int32 playerId);

CZone CTheZones::NavigationZoneArray[MAX_NUM_NAVIGATION_ZONES];
UInt16 CTheZones::TotalNumberOfNavigationZones;
bool8 CTheZones::ZonesVisited[ZONES_VISITED_GRID_SIZE][ZONES_VISITED_GRID_SIZE];
uint32 CTheZones::ZonesRevealed;
CZoneInfo CTheZones::ZoneInfoArray[MAX_NUM_NAVIGATION_ZONES];
UInt16 CTheZones::TotalNumberOfZoneInfos;
CZone CTheZones::MapZoneArray[MAX_NUM_MAP_ZONES];
UInt16 CTheZones::TotalNumberOfMapZones;
eLevelName CTheZones::m_CurrLevel;

GxtChar *CZone::GetTranslatedName()
{
    return TheText.Get((char *)&TextLabel);
}

void CTheZones::Init()
{
    UInt16 loop;
    float MaxZCoord;

    for (loop = 0; loop < MAX_NUM_NAVIGATION_ZONES; loop++)
    {
        NavigationZoneArray[loop].InfoLabel = 0;
        NavigationZoneArray[loop].TextLabel = 0;
        NavigationZoneArray[loop].x1 = 0;
        NavigationZoneArray[loop].y1 = 0;
        NavigationZoneArray[loop].z1 = 0;
        NavigationZoneArray[loop].x2 = 0;
        NavigationZoneArray[loop].y2 = 0;
        NavigationZoneArray[loop].z2 = 0;
        NavigationZoneArray[loop].ZoneInfoIndex = 0;
        NavigationZoneArray[loop].ZoneType = ZONE_NAVIGATION;
    }

    InitZonesPopulationSettings();

    TotalNumberOfNavigationZones = 1;
    TotalNumberOfZoneInfos = 1;

    ZonesRevealed = 0;

    for (int32 i = 0; i < ZONES_VISITED_GRID_SIZE; i++)
    {
        for (int32 j = 0; j < ZONES_VISITED_GRID_SIZE; j++)
        {
            ZonesVisited[i][j] = false;
        }
    }

    MaxZCoord = 2000.0f;

    strcpy((char *)&NavigationZoneArray[0].InfoLabel, "SAN_AND");
    strcpy((char *)&NavigationZoneArray[0].TextLabel, "SAN_AND");
    NavigationZoneArray[0].x1 = -3000;
    NavigationZoneArray[0].y1 = -3000;
    NavigationZoneArray[0].z1 = -3000 + 1000;
    NavigationZoneArray[0].x2 = 3000;
    NavigationZoneArray[0].y2 = 3000;
    NavigationZoneArray[0].z2 = MaxZCoord;
    NavigationZoneArray[0].Level = LEVEL_GENERIC;
    NavigationZoneArray[0].ZoneType = ZONE_NAVIGATION;

    m_CurrLevel = LEVEL_GENERIC;

    for (loop = 0; loop < MAX_NUM_MAP_ZONES; loop++)
    {
        MapZoneArray[loop].InfoLabel = 0;
        MapZoneArray[loop].TextLabel = 0;
        MapZoneArray[loop].x1 = 0;
        MapZoneArray[loop].y1 = 0;
        MapZoneArray[loop].z1 = 0;
        MapZoneArray[loop].x2 = 0;
        MapZoneArray[loop].y2 = 0;
        MapZoneArray[loop].z2 = 0;
        MapZoneArray[loop].ZoneType = ZONE_MAP;
        MapZoneArray[loop].ZoneInfoIndex = 0;
    }

    TotalNumberOfMapZones = 1;

    strcpy((char *)&MapZoneArray[0].InfoLabel, "THEMAP");
    strcpy((char *)&MapZoneArray[0].TextLabel, "THEMAP");
    MapZoneArray[0].x1 = -3000;
    MapZoneArray[0].y1 = -3000;
    MapZoneArray[0].z1 = -3000 + 1000;
    MapZoneArray[0].x2 = 3000;
    MapZoneArray[0].y2 = 3000;
    MapZoneArray[0].z2 = MaxZCoord;
    MapZoneArray[0].Level = LEVEL_GENERIC;
}

void CTheZones::InitZonesPopulationSettings()
{
    for (Int32 loop = 0; loop < MAX_NUM_NAVIGATION_ZONES; loop++)
    {
        // the order is the line table's: the bit fields' merged store takes the first statement's line (a 38-character
        // member: ZonePopulationType or ZonePopulationRace) and the last's (bNoCops), and the zeroed strengths the
        // gang loop's, which only comes out so with DealerStrength just before the loop (the first three's order is
        // unconfirmed)
        ZoneInfoArray[loop].ZonePopulationType = POPCYCLE_ZONE_RESIDENTIAL_AVERAGE;
        ZoneInfoArray[loop].RadarMode = RADARMODE_OFF;
        ZoneInfoArray[loop].ZonePopulationRace = POPRACE_HOWB;
        ZoneInfoArray[loop].DealerStrength = 0;
        for (Int32 C = 0; C < 10; C++)
        {
            ZoneInfoArray[loop].aGangStrengths[C] = 0;
        }

        ZoneInfoArray[loop].bNoCops = false;
    }
}

void CTheZones::Update()
{
    static uint32 CountSeconds = CTimer::GetTimeInMilliseconds() - ZONES_UNLOCK_CHECK_INTERVAL;

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (CTimer::GetTimeInMilliseconds() - CountSeconds > ZONES_UNLOCK_CHECK_INTERVAL)
        {
            SetCurrentZoneAsUnlocked();
            CountSeconds = CTimer::GetTimeInMilliseconds();
        }
    }
    else
    {
        CountSeconds = CTimer::GetTimeInMilliseconds();
    }
}

void CTheZones::ResetZonesRevealed()
{
    ZonesRevealed = 0;

    for (int32 i = 0; i < ZONES_VISITED_GRID_SIZE; i++)
    {
        for (int32 j = 0; j < ZONES_VISITED_GRID_SIZE; j++)
        {
            ZonesVisited[i][j] = false;
        }
    }
}

void CTheZones::SetCurrentZoneAsUnlocked()
{
    CVector playerPosn = FindPlayerCoors(-1);
    m_CurrLevel = GetLevelFromPosition(&playerPosn);

    if (!CTheScripts::bPlayerIsOffTheMap && CGame::currArea == AREA_MAIN_MAP)
    {
        if (!GetCurrentZoneLockedOrUnlocked(playerPosn.x, playerPosn.y))
        {
            CVector newPlayerPosn;
            newPlayerPosn.x = CMaths::Max(CMaths::Min(playerPosn.x, 2999.0f), -2999.0f);
            newPlayerPosn.y = CMaths::Max(CMaths::Min(playerPosn.y, 2999.0f), -2999.0f);

            UInt8 i = (newPlayerPosn.x + 3000.0f) / ZONES_VISITED_SQUARE_SIZE;
            UInt8 j = 9 - (UInt8)((newPlayerPosn.y + 3000.0f) / ZONES_VISITED_SQUARE_SIZE);

            ZonesVisited[i][j] = true;
            ZonesRevealed++;
        }
    }
}

bool8 CTheZones::GetCurrentZoneLockedOrUnlocked(float x, float y)
{
    x = CMaths::Max(CMaths::Min(x, 2999.0f), -2999.0f);
    y = CMaths::Max(CMaths::Min(y, 2999.0f), -2999.0f);

    return ZonesVisited[(UInt8)((x + 3000.0f) / ZONES_VISITED_SQUARE_SIZE)]
                       [9 - (UInt8)((y + 3000.0f) / ZONES_VISITED_SQUARE_SIZE)] != false;
}

void CTheZones::CreateZone(Char *pNewInfoLabel, eZoneType NewZoneType, float NewX1, float NewY1, float NewZ1,
                           float NewX2, float NewY2, float NewZ2, eLevelName level, Char *pTextLabel)
{
    float temp_float;
    UInt16 NameLength;
    UInt16 loop;
    Char InfoLabel[8], TextLabel[8];

    if (NewX1 > NewX2)
    {
        temp_float = NewX1;
        NewX1 = NewX2;
        NewX2 = temp_float;
    }

    if (NewY1 > NewY2)
    {
        temp_float = NewY1;
        NewY1 = NewY2;
        NewY2 = temp_float;
    }

    if (NewZ1 > NewZ2)
    {
        temp_float = NewZ1;
        NewZ1 = NewZ2;
        NewZ2 = temp_float;
    }

    NameLength = strlen(pNewInfoLabel);

    for (loop = 0; loop < NameLength; loop++)
    {
        if (pNewInfoLabel[loop] >= 'a' && pNewInfoLabel[loop] <= 'z')
            pNewInfoLabel[loop] -= 32;
    }

    strncpy(InfoLabel, pNewInfoLabel, 7);
    InfoLabel[7] = 0;

    NameLength = strlen(pTextLabel);

    for (loop = 0; loop < NameLength; loop++)
    {
        if (pTextLabel[loop] >= 'a' && pTextLabel[loop] <= 'z')
            pTextLabel[loop] -= 32;
    }

    strncpy(TextLabel, pTextLabel, 7);
    TextLabel[7] = 0;

    switch (NewZoneType)
    {
    case ZONE_NAVIGATION:
    case ZONE_LOCAL_NAVIGATION:
        strcpy((char *)&NavigationZoneArray[TotalNumberOfNavigationZones].InfoLabel, InfoLabel);
        strcpy((char *)&NavigationZoneArray[TotalNumberOfNavigationZones].TextLabel, TextLabel);

        NavigationZoneArray[TotalNumberOfNavigationZones].ZoneType = NewZoneType;

        NavigationZoneArray[TotalNumberOfNavigationZones].x1 = NewX1;
        NavigationZoneArray[TotalNumberOfNavigationZones].y1 = NewY1;
        NavigationZoneArray[TotalNumberOfNavigationZones].z1 = NewZ1;

        NavigationZoneArray[TotalNumberOfNavigationZones].x2 = NewX2;
        NavigationZoneArray[TotalNumberOfNavigationZones].y2 = NewY2;
        NavigationZoneArray[TotalNumberOfNavigationZones].z2 = NewZ2;

        NavigationZoneArray[TotalNumberOfNavigationZones].Level = level;

        AssignZoneInfoForThisZone(TotalNumberOfNavigationZones);

        TotalNumberOfNavigationZones++;
        break;
    case ZONE_MAP:
        strcpy((char *)&MapZoneArray[TotalNumberOfMapZones].InfoLabel, InfoLabel);
        strcpy((char *)&MapZoneArray[TotalNumberOfMapZones].TextLabel, TextLabel);

        MapZoneArray[TotalNumberOfMapZones].ZoneType = ZONE_MAP;

        MapZoneArray[TotalNumberOfMapZones].x1 = NewX1;
        MapZoneArray[TotalNumberOfMapZones].y1 = NewY1;
        MapZoneArray[TotalNumberOfMapZones].z1 = NewZ1;

        MapZoneArray[TotalNumberOfMapZones].x2 = NewX2;
        MapZoneArray[TotalNumberOfMapZones].y2 = NewY2;
        MapZoneArray[TotalNumberOfMapZones].z2 = NewZ2;

        MapZoneArray[TotalNumberOfMapZones].Level = level;

        TotalNumberOfMapZones++;
        break;
    }
}

void CTheZones::AssignZoneInfoForThisZone(UInt16 NewZoneIndex)
{
    UInt16 CurrZone = 0;
    Bool8 bFound = false;

    while (CurrZone < TotalNumberOfNavigationZones && !bFound)
    {
        if (CurrZone != NewZoneIndex)
        {
            if (NavigationZoneArray[CurrZone].InfoLabel == NavigationZoneArray[NewZoneIndex].InfoLabel)
                bFound = true;
            else
                CurrZone++;
        }
    }

    if (bFound)
    {
        NavigationZoneArray[NewZoneIndex].ZoneInfoIndex = NavigationZoneArray[CurrZone].ZoneInfoIndex;
    }
    else
    {
        NavigationZoneArray[NewZoneIndex].ZoneInfoIndex = TotalNumberOfZoneInfos;
        TotalNumberOfZoneInfos++;
    }
}

void CTheZones::CheckZonesForOverlap()
{
    // a debug check that leaves no code: the DWARF keeps its two UInt16 counters, loop starting at 1 (past the map's
    // first zone; loop2's start is unconfirmed); the call only places ZoneIsEntirelyContainedWithinOtherZone
    UInt16 loop, loop2;

    for (loop = 1; loop < TotalNumberOfNavigationZones; loop++)
    {
        for (loop2 = 1; loop2 < TotalNumberOfNavigationZones; loop2++)
        {
            if (loop != loop2 &&
                ZoneIsEntirelyContainedWithinOtherZone(&NavigationZoneArray[loop], &NavigationZoneArray[loop2]))
            {
            }
        }
    }
}

void CTheZones::PostZoneCreation()
{
}

Bool8 CTheZones::ZoneIsEntirelyContainedWithinOtherZone(CZone *pSmallZone, CZone *pBigZone)
{
    if (pSmallZone->x1 >= pBigZone->x1 && pSmallZone->x2 <= pBigZone->x2 && pSmallZone->y1 >= pBigZone->y1 &&
        pSmallZone->y2 <= pBigZone->y2 && pSmallZone->z1 >= pBigZone->z1 && pSmallZone->z2 <= pBigZone->z2)
    {
        return true;
    }

    return false;
}

Bool8 CTheZones::PointLiesWithinZone(const CVector *pPoint, CZone *pZone)
{
    if (pPoint->x >= pZone->x1 && pPoint->x <= pZone->x2 && pPoint->y >= pZone->y1 && pPoint->y <= pZone->y2 &&
        pPoint->z >= pZone->z1 && pPoint->z <= pZone->z2)
    {
        return true;
    }

    return false;
}

Bool8 CTheZones::DoesPointLieWithinZoneWithGivenName(const CVector *pPoint, UInt64 FindZoneInt, eZoneType ZType)
{
    CZone *CurrZone;  // unused (the DWARF's)
    UInt16 FindIndex;

    switch (ZType)
    {
    case ZONE_NAVIGATION:
        for (FindIndex = 0; FindIndex < TotalNumberOfNavigationZones; FindIndex++)
        {
            if (NavigationZoneArray[FindIndex].TextLabel == FindZoneInt)
            {
                if (PointLiesWithinZone(pPoint, GetNavigationZone(FindIndex)))
                    return true;
            }
        }
        break;
    case ZONE_INFORMATION:
        for (FindIndex = 0; FindIndex < TotalNumberOfNavigationZones; FindIndex++)
        {
            if (NavigationZoneArray[FindIndex].InfoLabel == FindZoneInt)
            {
                if (PointLiesWithinZone(pPoint, &NavigationZoneArray[FindIndex]))
                    return true;
            }
        }
        break;
    }

    return false;
}

Int16 CTheZones::FindZoneByLabelAndReturnIndex(Char *FindLabel, eZoneType ZType)
{
    CZone *CurrZone;
    UInt64 FindInt = 0;
    UInt16 FindIndex;

    strcpy((char *)&FindInt, FindLabel);

    switch (ZType)
    {
    case ZONE_INFORMATION:
        for (FindIndex = 0; FindIndex < TotalNumberOfNavigationZones; FindIndex++)
        {
            CurrZone = GetNavigationZone(FindIndex);
            if (CurrZone->InfoLabel == FindInt)
                return FindIndex;
        }
        break;
    }

    return -1;
}

eLevelName CTheZones::GetLevelFromPosition(const CVector *pPoint)
{
    CZone *pCurrentSmallestZone;
    UInt16 loop = 1;

    pCurrentSmallestZone = &MapZoneArray[0];
    // MapZoneArray[0] is the fallback: the first other map zone holding the point gives the level
    while (loop < TotalNumberOfMapZones)
    {
        if (PointLiesWithinZone(pPoint, &MapZoneArray[loop]))
        {
            pCurrentSmallestZone = &MapZoneArray[loop];
            break;
        }
        loop++;
    }

    return (eLevelName)pCurrentSmallestZone->Level;
}

CZone *CTheZones::FindSmallestZoneForPosition(const CVector *pPoint, Bool8 bCheckForNavigationZonesOnly)
{
    CZone *pSmallestZone = &NavigationZoneArray[0];
    UInt16 loop;
    UInt32 SmallestZoneSize, SizeOfCurrentZone;

    SmallestZoneSize = (NavigationZoneArray[0].x2 - NavigationZoneArray[0].x1) +
                       (NavigationZoneArray[0].y2 - NavigationZoneArray[0].y1);

    loop = 1;
    while (loop < TotalNumberOfNavigationZones)
    {
        // a compare with false, not a !: arm64's loop strength reduction picks another base with the !
        if (bCheckForNavigationZonesOnly == false || NavigationZoneArray[loop].ZoneType == ZONE_NAVIGATION)
        {
            if (PointLiesWithinZone(pPoint, &NavigationZoneArray[loop]))
            {
                SizeOfCurrentZone = (NavigationZoneArray[loop].x2 - NavigationZoneArray[loop].x1) +
                                    (NavigationZoneArray[loop].y2 - NavigationZoneArray[loop].y1);
                if (SizeOfCurrentZone < SmallestZoneSize)
                {
                    pSmallestZone = &NavigationZoneArray[loop];
                    SmallestZoneSize = SizeOfCurrentZone;
                }
            }
        }
        loop++;
    }

    return pSmallestZone;
}

CZoneInfo *CTheZones::GetZoneInfo(const CVector *pPoint, CZone **ppZoneReturn)
{
    CZone *pZone = FindSmallestZoneForPosition(pPoint, false);

    if (pZone)
    {
        if (ppZoneReturn)
            *ppZoneReturn = pZone;
        return &ZoneInfoArray[pZone->ZoneInfoIndex];
    }

    if (ppZoneReturn)
        *ppZoneReturn = &NavigationZoneArray[0];
    return &ZoneInfoArray[0];
}

void CTheZones::SetZoneRadarColours(const int32 ZoneIndex, const UInt8 ArgRadarMode, const UInt8 ArgRadarRed,
                                    const UInt8 ArgRadarGreen, const UInt8 ArgRadarBlue)
{
    CZoneInfo *pZoneInfo;
    CZone *pZone = GetNavigationZone(ZoneIndex);
    pZoneInfo = &ZoneInfoArray[pZone->ZoneInfoIndex];
    pZoneInfo->RadarMode = ArgRadarMode;
    pZoneInfo->RadarRed = ArgRadarRed;
    pZoneInfo->RadarGreen = ArgRadarGreen;
    pZoneInfo->RadarBlue = ArgRadarBlue;
}

void CTheZones::FillZonesWithGangColours(bool bSwitchOff)
{
    CZone *pSmallestZone;
    Int32 I;

    for (I = 0; I < TotalNumberOfZoneInfos; I++)
    {
        Int32 ResultR = 0, ResultG = 0, ResultB = 0;
        Int32 TotalGangStrength = 0;

        for (Int32 Gang = 0; Gang < 10; Gang++)
        {
            // only the first three gangs (PEDTYPE_GANG1-3: the Ballas, the Families and the Vagos) colour the map
            if (Gang == 0 || Gang == 1 || Gang == 2)
            {
                Int32 StrengthOfThisGang = ZoneInfoArray[I].aGangStrengths[Gang];

                TotalGangStrength += StrengthOfThisGang;
                ResultR += StrengthOfThisGang * gaGangColoursR[Gang];
                ResultG += StrengthOfThisGang * gaGangColoursG[Gang];
                ResultB += StrengthOfThisGang * gaGangColoursB[Gang];
            }
        }

        if (TotalGangStrength != 0 && !bSwitchOff && CGangWars::CanPlayerStartAGangWarHere(&ZoneInfoArray[I]) == true)
            ZoneInfoArray[I].RadarMode = RADARMODE_ON;
        else
            ZoneInfoArray[I].RadarMode = RADARMODE_OFF;

        ZoneInfoArray[I].RadarAlpha = MIN(TotalGangStrength * 3, 120);
        if (TotalGangStrength)
            ZoneInfoArray[I].RadarAlpha = MAX(ZoneInfoArray[I].RadarAlpha, 55);
        TotalGangStrength = MAX(TotalGangStrength, 1);
        ZoneInfoArray[I].RadarRed = ResultR / TotalGangStrength;
        ZoneInfoArray[I].RadarGreen = ResultG / TotalGangStrength;
        ZoneInfoArray[I].RadarBlue = ResultB / TotalGangStrength;
    }
}

CZone *CTheZones::GetNavigationZone(const UInt16 Index)
{
    return &NavigationZoneArray[Index];
}

CZone *CTheZones::GetMapZone(const UInt16 Index)
{
    return &MapZoneArray[Index];
}

float CTheZones::Calc2DDistanceBetween2Zones(CZone *pZone1, CZone *pZone2)
{
    float DistanceX = 0.0f, DistanceY = 0.0f;

    if (pZone1->x1 > pZone2->x2)
        DistanceX = pZone1->x1 - pZone2->x2;
    else if (pZone1->x2 < pZone2->x1)
        DistanceX = pZone2->x1 - pZone1->x2;

    if (pZone1->y1 > pZone2->y2)
        DistanceY = pZone1->y1 - pZone2->y2;
    else if (pZone1->y2 < pZone2->y1)
        DistanceY = pZone2->y1 - pZone1->y2;

    return CMaths::Sqrt(DistanceX * DistanceX + DistanceY * DistanceY);
}
