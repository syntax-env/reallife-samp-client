#pragma once

#include "Endianness.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"

enum eLevelName
{
    LEVEL_GENERIC,
    LEVEL_LOSANGELES,
    LEVEL_SANFRANCISCO,
    LEVEL_LASVEGAS,
    MAX_LEVELS,
};

enum eVisibleArea
{
    AREA_MAIN_MAP,
    AREA_HOTEL,
    AREA_MANSION,
    AREA_BANK,
    AREA_MALL,
    AREA_STRIP_CLUB,
    AREA_LAWYERS,
    AREA_COFFEE_SHOP,
    AREA_CONCERT_HALL,
    AREA_STUDIO,
    AREA_RIFLE_RANGE,
    AREA_BIKER_BAR,
    AREA_POLICE_STATION,
    AREA_EVERYWHERE,
    AREA_DIRT,
    AREA_BLOOD,
    AREA_OVALRING,
    AREA_MALIBU_CLUB,
    AREA_PRINT_WORKS,
    MAX_VISIBLE_AREAS,
};

class CGame
{
public:
    static uint8 bMissionPackGame;
    static eLevelName currLevel;
    static eVisibleArea currArea;
    static char aDatFile[32];
    static RwMatrix *m_pWorkingMatrix1;
    static RwMatrix *m_pWorkingMatrix2;
    static bool InitialiseOnceBeforeRW();
    static bool InitialiseRenderWare();
    static bool InitialiseEssentialsAfterRW();
    static bool InitialiseCoreDataAfterRW();
    static void ShutdownRenderWare();
    static void FinalShutdown();
    static bool Initialise(const char *pDatFile);
    static bool Init1(const char *pDatFile);
    static bool Init2(const char *pDatFile);
    static bool Init3(const char *pDatFile);
    static void ReloadIPLs();
    static bool Shutdown();
    static void Process();
    static void ShutDownForRestart();
    static void InitialiseWhenRestarting();
    static void ReInitGameObjectVariables();
    static void GameResetSpecialStuff();
    static void GenerateTempPedAtStartOfNetworkGame();
    static void ProcessTidyUpMemory();
    static void TidyUpMemory(bool bMoveTextures, bool bWait);
    static void DrasticTidyUpMemory(bool bWait);
    static bool CanSeeOutSideFromCurrArea();
    static bool CanSeeWaterFromCurrArea();
};
