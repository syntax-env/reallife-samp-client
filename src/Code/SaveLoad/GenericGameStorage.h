// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/Game.h"
#include "../Core/Wanted.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../../OSWrapper/arch64define.h"
#include <stdlib.h>
#include <string.h>

GxtChar *GetSavedGameDateAndTime(int SlotNumber);

// the work buffer's size: a save is written and read in pieces this big, its checksum in the last piece's last 4
// bytes; name ours, not the original's (unconfirmed)
#define SAVE_WORK_BUFFER_SIZE 65000

// defined in savegame_overlay.cpp; that this header declares them is unconfirmed
extern bool IsMissionSave;
extern bool UseDataFence;
extern const bool ShowSaveLog;  // external in the DWARF (savegame_overlay.cpp:114)
void ResetFenceCount();
void AddDataFence();
void ReadDataFence();
void SaveBriefs();
void LoadBriefs();

class CGenericGameStorage
{
    static int m_currentSlotVersionNumber;
public:
    // inline: CRadar::Load calls it (GenericGameStorage.h:148)
    static int GetCurrentSlotVersionNumber() { return m_currentSlotVersionNumber; }
    // inline: CloudSaves.cpp reads ms_Slots directly (GenericGameStorage.h:140)
    static int GetSlot(int32 i) { return ms_Slots[i]; }
    // inline (GenericGameStorage.h:203): MobileMenu.cpp's SaveSelection::GetSaveName
    static GxtChar *GetSlotFileNamePC(int slotNum) { return ms_SlotFileName[slotNum]; }
    // inline (GenericGameStorage.h:204): GetSavedGameDateAndTime
    static GxtChar *GetSlotSaveDatePC(int slotNum) { return ms_SlotSaveDate[slotNum]; }
    enum eBlocks
    {
        BLOCK_SIMPLE_VARIABLES,
        BLOCK_SCRIPTS,
        BLOCK_POOLS,
        BLOCK_GARAGES,
        BLOCK_GAMELOGIC,
        BLOCK_PATHS,
        BLOCK_PICKUPS,
        BLOCK_PHONEINFO,
        BLOCK_RESTART,
        BLOCK_RADAR,
        BLOCK_ZONES,
        BLOCK_GANGS,
        BLOCK_CARGENERATORS,
        BLOCK_PEDGENERATORS,
        BLOCK_AUDIOSCRIPTOBJECT,
        BLOCK_PLAYERINFO,
        BLOCK_STATS,
        BLOCK_SETPIECES,
        BLOCK_STREAMING,
        BLOCK_PEDTYPE,
        BLOCK_TAGS,
        BLOCK_IPLS,
        BLOCK_SHOPPING,
        BLOCK_GANGWARS,
        BLOCK_STUNTJUMPS,
        BLOCK_ENTRYEXIT,
        BLOCK_RADIO,
        BLOCK_USER_3DMARKERS,
        BLOCK_POSTEFFECTS,
        BLOCK_NUMBLOCKS,
    };
    enum eSaveLoadError
    {
        SLERROR_SAVE,
        SLERROR_LOAD,
        SLERROR_SYNC,
    };
    static bool GenericSave(int SlotNum);
    static bool GenericLoad(bool &bWrongVersion);
    static bool CheckDataNotCorrupt(int SlotNumber, char *FileName);
    static GxtChar *GetNameOfSavedGame(int SlotNumber);
    static bool CheckSlotDataValid(int SlotNumber, bool DeleteRwObjects);
    static bool RestoreForStartLoad();
    static void InitNewSettingsAfterLoad();
    static void DoGameSpecificStuffBeforeSave();
    static void DoGameSpecificStuffAfterSucessLoad();
    static void DoAnytimeSavingStuffAfterSucessLoad();
    static void MakeValidSaveName(int SlotNumber);
    static void InitRadioStationPositionList();
    static UInt32 GetSavedRadioStationPosition(Int32 i);
    static uint32 GetCurrentVersionNumber();
    static uint32 GetSavedVersionNumber(uint32 savedKey);
public:
    // their bodies aren't in the DWARF: from the code they left in GenericSave and GenericLoad (lines 160-190).
    // Copying only types wider than a byte is unconfirmed: the char instance has no copy
    template <typename T>
    static bool SaveDataToWorkBuffer(T *pData, int32 size)
    {
        T *pDataCopy = pData;
        if (sizeof(T) > 1)
        {
            pDataCopy = (T *)malloc(size);
            memcpy((void *)pDataCopy, (void *)pData, size);
        }
        bool result = _SaveDataToWorkBuffer(pDataCopy, size);
        if (sizeof(T) > 1)
            free(pDataCopy);
        return result;
    }
    template <typename T>
    static bool LoadDataFromWorkBuffer(T *pData, int32 size)
    {
        bool result = _LoadDataFromWorkBuffer(pData, size);
        return result;
    }

private:
    // not in the DWARF (friends never are): these read the private statics
    friend GxtChar *GetSavedGameDateAndTime(int SlotNumber);
    friend class C_PcSave;
    friend void Menu_ClearSlots();
    friend void Menu_PopulateSaves(bool ForceUpdate);
    static UInt32 ms_CheckSum;
    static char ms_LoadFileName[260];
    static char ms_LoadFileNameWithPath[260];
    static char ms_ValidSaveName[260];
    static char ms_SaveFileNameJustSaved[260];
    static char ms_BlockTagName[6];
    static int32 ms_Slots[9];
    static GxtChar ms_SlotFileName[9][260];
    static GxtChar ms_SlotSaveDate[9][70];
    static eLevelName ms_LevelToLoad;
    static EndianBuffer ms_WorkBuffer;
    static uint8 *_ms_WorkBuffer;
    static uint32 ms_WorkBufferPos;
    static uint32 ms_WorkBufferSize;
    static u_native ms_FileHandle;
    static UInt32 ms_FilePos;
    static UInt32 ms_FileSize;
    static bool ms_bFailed;
    static bool ms_bLoading;
    static bool OpenFileForReading(char *FileName, UInt32 SlotNumber);
    static bool OpenFileForWriting();
    static bool CloseFile();
    static bool SaveWorkBuffer(bool bWithChecksum);
    static bool LoadWorkBuffer();
    static void ReportError(CGenericGameStorage::eBlocks block, CGenericGameStorage::eSaveLoadError error);
    static bool _SaveDataToWorkBuffer(void *pData, int32 SizeOfData);
    static bool _LoadDataFromWorkBuffer(void *pData, int32 SizeOfData);

public:
    static void SetStorageFailed(bool failed) { ms_bFailed = failed; }
    static bool GetStorageFailed() { return ms_bFailed; }
};

// ms_Slots' states (anonymous in the DWARF, GenericGameStorage.h:263)
enum
{
    SLOT_FILLED,
    SLOT_FREE,
    SLOT_CORRUPTED,
    SLOT_DATA_OLD,
};

class CDate
{
public:
    UInt32 Sec;
    UInt32 Min;
    UInt32 Hour;
    UInt32 Day;
    UInt32 Month;
    UInt32 Year;
    CDate();
    void PopulateDateFields(const char &SecPara, const char &MinPara, const char &HourPara, const char &DayPara,
                            const char &MonthPara, const short YearPara);
    bool operator<(const CDate &RhsDate) const;
    bool operator>(const CDate &RhsDate) const;
    bool operator==(const CDate &RhsDate) const;
};

class CSimpleVariablesSaveStructure
{
public:
    uint32 m_VersionNumber;
    GxtChar m_MissionName[100];
    uint8 m_MissionPackGame;
    eLevelName m_CurrLevel;
    CVector m_CameraPosition;
    UInt32 m_MillisecondsPerGameMinute;
    UInt32 m_LastClockTick;
    UInt8 m_GameClockMonths;
    UInt8 m_GameClockDays;
    UInt8 m_GameClockHours;
    UInt8 m_GameClockMinutes;
    UInt8 m_CurrentDay;
    UInt8 m_StoredGameClockMonths;
    UInt8 m_StoredGameClockDays;
    UInt8 m_StoredGameClockHours;
    UInt8 m_StoredGameClockMinutes;
    UInt8 m_ClockStored;
    UInt16 m_PadMode;
    bool m_bHasPlayerCheated;
    UInt32 m_TimeInMilliseconds;
    float m_TimeScale;
    float m_TimeStep;
    float m_TimeStepNonClipped;
    UInt32 m_FrameCounter;
    UInt16 m_OldWeatherType;
    UInt16 m_NewWeatherType;
    UInt16 m_ForcedWeatherType;
    float m_InterpolationValue;
    Int32 m_WeatherTypeInList;
    float m_Rain;
    Int32 m_CarZoom;
    Int32 m_PedZoom;
    eVisibleArea m_CurrArea;
    bool m_InvertLook4Pad;
    Int32 m_ExtraColour;
    bool m_ExtraColourOn;
    float m_ExtraColourInter;
    Int32 m_ExtraColourWeatherType;
    Int32 m_WaterConfiguration;
    bool m_bLARiots;
    bool m_bLARiots_NoPoliceCars;
    eWantedLevel m_MaximumWantedLevel;
    int32 m_nMaximumWantedLevel;
    bool8 m_frenchGame;
    bool8 m_germanGame;
    bool8 m_nastyGame;
    UInt32 m_SavedRadioPosition[11];
    int8 m_bCineyCamMessageDisplayed;
    bool m_BlurOn;
    Int8 m_PrefsMusicVolume;
    Int8 m_PrefsSfxVolume;
    bool8 m_PrefsUseVibration;
    Int8 m_PrefsRadioStation;
    bool8 m_PrefsShowSubtitles;
    int8 m_PrefsLanguage;
    bool8 m_PrefsUseWideScreen;
    int32 m_ScreenXOffset;
    int32 m_ScreenYOffset;
    bool8 m_PrefsDisplayHud;
    Int32 m_PrefsRadarMode;
    bool8 m_PrefsUseBass;
    bool8 m_PrefsAutoRetune;
    Int8 m_PrefsAudioOutputMode;
    int32 m_waypoint_blip;
    bool m_bHasDisplayedPlayerQuitEnterCarHelpText;
    bool m_bTaxiNitroCheat;
    bool m_bPimpCheat;
    int m_CPIndex;
    void Construct();
    void Extract(uint32 &versionNum);
};
