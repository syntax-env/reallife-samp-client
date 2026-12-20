#pragma once

#include "Endianness.h"
#include "dma.h"
#include "Game.h"

class CVector;
class CZone;
class CZoneInfo;

enum eZoneType
{
    ZONE_NAVIGATION,
    ZONE_LOCAL_NAVIGATION,
    ZONE_INFORMATION,
    ZONE_MAP,
};

// CZoneInfo's RadarMode
enum
{
    RADARMODE_OFF,
    RADARMODE_ON,
    RADARMODE_FLASHING,
};

// CZoneInfo's ZonePopulationRace: which races' peds the zone gets, one bit each (H, O, W, B: presumably Hispanic,
// Oriental, White and Black, unconfirmed): the DWARF's anonymous enum (zones.h:56)
enum
{
    POPRACE_NONE,
    POPRACE_B,
    POPRACE_W,
    POPRACE_WB,
    POPRACE_O,
    POPRACE_OB,
    POPRACE_OW,
    POPRACE_OWB,
    POPRACE_H,
    POPRACE_HB,
    POPRACE_HW,
    POPRACE_HWB,
    POPRACE_HO,
    POPRACE_HOB,
    POPRACE_HOW,
    POPRACE_HOWB,
};

class CZoneInfo
{
public:
    UInt8 aGangStrengths[10];
    UInt8 DealerStrength;
    UInt8 RadarRed;
    UInt8 RadarGreen;
    UInt8 RadarBlue;
    UInt8 RadarAlpha;
    UInt8 ZonePopulationType : 5;
    UInt8 RadarMode : 2;
    UInt8 bNoCops : 1;
    UInt8 ZonePopulationRace : 4;
};

class CZone
{
public:
    UInt64 InfoLabel;
    UInt64 TextLabel;
    Int16 x1;
    Int16 y1;
    Int16 z1;
    Int16 x2;
    Int16 y2;
    Int16 z2;
    UInt16 ZoneInfoIndex;
    UInt8 ZoneType;
    UInt8 Level;
    GxtChar *GetTranslatedName();
};

// names ours, not the original's (unconfirmed)
#define MAX_NUM_NAVIGATION_ZONES 380  // also ZoneInfoArray's size
#define MAX_NUM_MAP_ZONES 39
#define ZONES_VISITED_GRID_SIZE 10  // ZonesVisited's squares along each side of the map

class CTheZones
{
public:
    static eLevelName m_CurrLevel;
    static CZone NavigationZoneArray[MAX_NUM_NAVIGATION_ZONES];
    static CZoneInfo ZoneInfoArray[MAX_NUM_NAVIGATION_ZONES];
    static UInt16 TotalNumberOfNavigationZones;
    static UInt16 TotalNumberOfZoneInfos;
    static CZone MapZoneArray[MAX_NUM_MAP_ZONES];
    static UInt16 TotalNumberOfMapZones;
    static bool8 ZonesVisited[ZONES_VISITED_GRID_SIZE][ZONES_VISITED_GRID_SIZE];
    static uint32 ZonesRevealed;
private:
    static Bool8 ZoneIsEntirelyContainedWithinOtherZone(CZone *pSmallZone, CZone *pBigZone);
public:
    // inline: its users' copies are at zones.h:169
    static eLevelName GetLevelPlayerIsIn() { return m_CurrLevel; }
    static void Init();
    static void InitZonesPopulationSettings();
    static void Update();
    static void ResetZonesRevealed();
    static void SetCurrentZoneAsUnlocked();
    static bool8 GetCurrentZoneLockedOrUnlocked(float x, float y);
    static void CreateZone(Char *pNewInfoLabel, eZoneType NewZoneType, float NewX1, float NewY1, float NewZ1,
                           float NewX2, float NewY2, float NewZ2, eLevelName level, Char *pTextLabel);
    static void AssignZoneInfoForThisZone(UInt16 NewZoneIndex);
    static void CheckZonesForOverlap();
    static void PostZoneCreation();
    static Bool8 PointLiesWithinZone(const CVector *pPoint, CZone *pZone);
    static Bool8 DoesPointLieWithinZoneWithGivenName(const CVector *pPoint, UInt64 FindZoneInt, eZoneType ZType);
    static Int16 FindZoneByLabelAndReturnIndex(Char *FindLabel, eZoneType ZType);
    static eLevelName GetLevelFromPosition(const CVector *pPoint);
    static CZone *FindSmallestZoneForPosition(const CVector *pPoint, Bool8 bCheckForNavigationZonesOnly);
    static CZoneInfo *GetZoneInfo(const CVector *pPoint, CZone **ppZoneReturn);
    static void SetZoneRadarColours(const int32 ZoneIndex, const UInt8 ArgRadarMode, const UInt8 ArgRadarRed,
                                    const UInt8 ArgRadarGreen, const UInt8 ArgRadarBlue);
    static CZone *GetNavigationZone(const UInt16 Index);
    static CZone *GetMapZone(const UInt16 Index);
    static bool Save();
    static bool Load();
    static void FillZonesWithGangColours(bool bSwitchOff);
    static float PickZoneToAttack();
    static float Calc2DDistanceBetween2Zones(CZone *pZone1, CZone *pZone2);
};
