#include "MobileMenu.h"
#include <stdio.h>
#include <string.h>
#include "Frontend.h"
#include "HID.h"
#include "MobileSettings.h"
#include "Radar.h"
#include "TouchInterface.h"
#include "WidgetHelpText.h"
#include "hud.h"
#include "loadingscreen.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/RadioStations.h"
#include "../Control/cheat.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/controllerconfig.h"
#include "../Core/Game.h"
#include "../Core/Pad.h"
#include "../Core/Renderer.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/fileMgr.h"
#include "../Effects/fx.h"
#include "../Renderer/font.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../SaveLoad/pcsave.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../win/GameState.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBArray.h"

// declared in other units' files (defined in Main.cpp, GameState.cpp, osw.cpp, MobileMenu.cpp,
// Telemetry.cpp, PCSave.cpp, ImplShader.cpp)
bool DoRWStuffStartOfFrame(Int16 TopRed, Int16 TopGreen, Int16 TopBlue, Int16 BottomRed, Int16 BottomGreen,
                           Int16 BottomBlue, Int16 alpha);
void DoRWStuffEndOfFrame(bool fromIdle);
extern "C" int skipFrame;
extern "C" int AllowMissionReplay;
extern "C" uint32 gGameState;
void SCSetCurrentLangauge(const char *lang);
void SaveTelemetry();
extern "C" char TopLineEmptyFile[27];
void emu_ShaderListCompile(unsigned int *buffer, unsigned int count);

bool AreSavesDirty = true;

void MobileMenu::InitGameVars()
{
    waypoint_blip = 0;
    m_WantsToRestartGame = false;
}

void SettingsBeforeStartingGame()
{
    for (int i = 0; i < NUM_RADIO_STATIONS; i++)
        CStats::FavoriteRadioStationList[i] = 0;

    AudioEngine.Reset();

    gMobileMenu.m_WantsToRestartGame = true;

    if (gMobileMenu.waypoint_blip)
    {
        CRadar::ClearBlip(gMobileMenu.waypoint_blip);
        gMobileMenu.waypoint_blip = 0;
    }

    CStats::UpdateRespectStat(true);

    CCheat::m_bHasPlayerCheated = false;

    CHud::SetZoneName(NULL, true);

    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(0.0f, CCamera::FADE_OUT);
    TheCamera.ProcessFade();
    TheCamera.Fade(2.0f, CCamera::FADE_IN);

    if (CWidgetHelpText *pWidgetHelpText =
            (CWidgetHelpText *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_HELP_TEXT))
        pWidgetHelpText->ClearQueue(true);

    CHID::RemoveQueuedText();

    CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_SHOP);
}

void SendLanguageToSC()
{
    switch (FrontEndMenuManager.m_PrefsLanguage)
    {
    case LANGUAGE_ENGLISH:
        SCSetCurrentLangauge("en");
        break;
    case LANGUAGE_ITALIAN:
        SCSetCurrentLangauge("it");
        break;
    case LANGUAGE_SPANISH:
        SCSetCurrentLangauge("es");
        break;
    case LANGUAGE_FRENCH:
        SCSetCurrentLangauge("fr");
        break;
    case LANGUAGE_GERMAN:
        SCSetCurrentLangauge("de");
        break;
    case LANGUAGE_RUSSIAN:
        SCSetCurrentLangauge("ru");
        break;
    case LANGUAGE_JAPANESE:
        SCSetCurrentLangauge("ja");
        break;
    }
}

void Menu_ApplyLanguage()
{
    if (FrontEndMenuManager.m_PrefsLanguage != MobileSettings::Get(MS_Language))
    {
        FrontEndMenuManager.m_PrefsLanguage = MobileSettings::Get(MS_Language);
        Char MissionTextToReload[8];
        TheText.GetNameOfLoadedMissionText(MissionTextToReload);
        TheText.Load(false);
        if (MissionTextToReload[0])
            TheText.LoadMissionText(MissionTextToReload);

        switch (MobileSettings::Get(MS_Language))
        {
        case LANGUAGE_ENGLISH:
        case LANGUAGE_FRENCH:
        case LANGUAGE_GERMAN:
        case LANGUAGE_ITALIAN:
        case LANGUAGE_SPANISH:
            CFont::AddEFIGSFont();
            break;
        case LANGUAGE_RUSSIAN:
            CFont::AddRussianTexture();
            break;
        case LANGUAGE_JAPANESE:
            CFont::AddJapaneseTexture();
            break;
        }
    }
}

void Menu_ApplyAudioSettings()
{
    AudioEngine.SetMusicMasterVolume(MobileSettings::Get(MS_MusicVolume));
    AudioEngine.SetEffectsMasterVolume(MobileSettings::Get(MS_SFXVolume));
    AudioEngine.SetBassEnhanceOnOff(false);
    AudioEngine.SetRadioAutoRetuneOnOff(MobileSettings::Get(MS_Autotune));
}

void Menu_SaveSettings()
{
    u_native fid;

    CFileMgr::SetDirMyDocuments();

    fid = CFileMgr::OpenFile("gta_sa.set", "w+b");
    if (fid)
    {
        Menu_WriteSetting(fid, &SETTINGS_VERSION_NUM, 1);
        Menu_WriteSetting(fid, &CCamera::m_fMouseAccelHorzntl, 1);
        Menu_WriteSetting(fid, &MousePointerStateHelper.m_bUpAndDownInverted, 1);
        Menu_WriteSetting(fid, &CVehicle::m_bEnableMouseSteering, 1);
        Menu_WriteSetting(fid, &CVehicle::m_bEnableMouseFlying, 1);
        {
            FxQuality_e SavedFxQuality = g_fx.GetFxQuality();
            Menu_WriteSetting(fid, &SavedFxQuality, 1);
        }

        MobileSettings::SaveToFile(fid);

        CFileMgr::CloseFile(fid);
    }

    CFileMgr::SetDir("");
}

void Menu_LoadSettings()
{
    FxQuality_e SavedfxQuality;
    u_native fid;
    bool check_controls = false;  // unused

    CFileMgr::SetDirMyDocuments();

    fid = CFileMgr::OpenFile("gta_sa.set", "rb");
    if (fid)
    {
        MousePointerStateHelper.SetUpAndDownInverted(true);

        int SettingsVersionNumber = 0;
        Menu_ReadSetting(fid, &SettingsVersionNumber, 1);

        if (SettingsVersionNumber >= SETTINGS_VERSION_NUM)
        {
            Menu_ReadSetting(fid, &CCamera::m_fMouseAccelHorzntl, 1);
            Menu_ReadSetting(fid, &MousePointerStateHelper.m_bUpAndDownInverted, 1);
            Menu_ReadSetting(fid, &CVehicle::m_bEnableMouseSteering, 1);
            Menu_ReadSetting(fid, &CVehicle::m_bEnableMouseFlying, 1);
            // Read to keep the file's layout, but mouse steering and flying are always off here
            CVehicle::m_bEnableMouseSteering = false;
            CVehicle::m_bEnableMouseFlying = false;
            Menu_ReadSetting(fid, (int *)&SavedfxQuality, 1);
            g_fx.SetFxQuality(SavedfxQuality);

            MobileSettings::LoadFromFile(fid);

            Menu_ApplyAudioSettings();
            Menu_ApplyLanguage();
        }

        CFileMgr::CloseFile(fid);
    }

    CFileMgr::SetDir("");
}

static UInt16 oldDisablePlayerControls;

void CachePlayerControls()
{
    oldDisablePlayerControls = CPad::GetPad(0)->DisablePlayerControls;
}

void RestorePlayerControls()
{
    CPad::GetPad(0)->DisablePlayerControls = oldDisablePlayerControls;
}

void Menu_SwitchOnFromGame()
{
    DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
    DoRWStuffEndOfFrame(false);

    CachePlayerControls();

    CPad::GetPad(0)->DisablePlayerControls = 1;

    CPad::GetPad(0)->Clear(false, true);
    CPad::GetPad(0)->ClearKeyBoardHistory();
    CPad::GetPad(0)->ClearMouseHistory();
}

void Menu_DrawLoadScreen(bool lastOne, int ChunksToLoad)
{
    CLoadingScreen::DoPCScreenChange(lastOne, !lastOne);
    skipFrame = 1;
}

bool Menu_LoadSlot(int slot);

// Reloads the resume save (slot 9, after the nine user slots); AllowMissionReplay's 6 has the
// script code restore the player's health once it's loaded
void Menu_RetryMission()
{
    AllowMissionReplay = 6;
    CTheScripts::MissionCleanUp.Process();
    Menu_LoadSlot(9);
}

void Menu_ShowMissionRetry()
{
    if (!gMobileMenu.IsActive())
        gMobileMenu.InitForRetry();
}

void Menu_ShowNag()
{
    if (!gMobileMenu.IsActive())
        gMobileMenu.InitForNag();
}

void ProcessShaderCache()
{
    u_native shaderFile =
        CFileMgr::OpenFile(MobileSettings::Get(MS_Visuals) ? "scache_small.txt" : "scache_small_low.txt", "r");
    OSArray<unsigned int> flags;

    if (shaderFile)
    {
        char buffer[256];
        while (CFileMgr::ReadLine(shaderFile, buffer, 256))
        {
            unsigned int flag = 0;
            sscanf(buffer, "%x", &flag);
            flags.Add(flag);
        }

        emu_ShaderListCompile(flags.dataPtr, flags.numEntries);

        CFileMgr::CloseFile(shaderFile);
    }
}

void Menu_SwitchOffToGame()
{
    static bool bInitWidgets = false;

    CHID::SetDeadFrames(1);

    if (!bInitWidgets)
    {
        CTouchInterface::CreateAll();
        bInitWidgets = true;
    }

    CPad::GetPad(0)->Clear(false, true);
    CPad::GetPad(0)->ClearKeyBoardHistory();
    CPad::GetPad(0)->ClearMouseHistory();

    CTimer::EndUserPause();
    CTimer::Update();

    SaveTelemetry();

    CPad::GetPad(0)->JustOutOfFrontEnd = true;

    CPad::GetPad(0)->LastTimeTouched = 0;
    CPad::GetPad(1)->LastTimeTouched = 0;

    RestorePlayerControls();

    CRenderer::SetLodDistanceScale((float)MobileSettings::Get(MS_DrawDistance) * 0.875f * 0.01f + 0.875f);
}

void Menu_NewGame()
{
    AllowMissionReplay = 0;
    SettingsBeforeStartingGame();
}

void Menu_PauseGame(bool pause)
{
    if (pause == true)
        CTimer::StartUserPause();
    else
        CTimer::EndUserPause();
}

// Continues from the resume save (slot 9, after the nine user slots)
void Menu_Resume()
{
    if (CGenericGameStorage::CheckSlotDataValid(9, true) == true)
    {
        gMobileMenu.SelectedSlot = 9;
        SettingsBeforeStartingGame();
        gMobileMenu.WantsToLoad = true;
    }
}

bool Menu_IsPlayingGame(bool checkThatGameIsResumable)
{
    return gGameState == GS_PLAYING_GAME;
}

bool Menu_LoadSlot(int slot)
{
    if (CGenericGameStorage::CheckSlotDataValid(slot, true) != true)
        return false;

    if (Menu_IsPlayingGame(false))
        SettingsBeforeStartingGame();

    CGame::bMissionPackGame = false;

    gMobileMenu.SelectedSlot = slot;
    gMobileMenu.WantsToLoad = true;
    if (AllowMissionReplay != 6)  // keep a retry's (Menu_RetryMission)
        AllowMissionReplay = 0;

    return true;
}

bool Menu_DeleteSlot(int slotIndex)
{
    return PcSaveHelper.DeleteSlot(slotIndex);
}

void Menu_ClearSlots()
{
    int SlotIndex;

    for (SlotIndex = 0; SlotIndex < 9; SlotIndex++)
    {
        CGenericGameStorage::ms_Slots[SlotIndex] = SLOT_FREE;
        CGenericGameStorage::ms_SlotFileName[SlotIndex][0] = 0;
        CGenericGameStorage::ms_SlotSaveDate[SlotIndex][0] = 0;
    }
}

void Menu_PopulateSaves(bool ForceUpdate)
{
    int SlotIndex;
    char FileToOpen[260];
    u_native FileHandle;
    char *TextPointer;
    bool FileDataNotCorrupt;
    GxtChar *TempCorruptedMessage;
    GxtChar MissionKeyUnicode[24];
    char *MissionKeyAscii;
    GxtChar *MissionText;
    char SlotTimeAndDateString[70];
    char *TempSaveDateMonth;

    Menu_ClearSlots();

    for (SlotIndex = 0; SlotIndex < 9; SlotIndex++)
    {
        PcSaveHelper.GenerateGameFilename(SlotIndex, FileToOpen);
        CFileMgr::SetDirMyDocuments();
        FileHandle = CFileMgr::OpenFile(FileToOpen, "rb");

        if (FileHandle)
        {
            CSimpleVariablesSaveStructure slotData;
            char tag[5];

            CFileMgr::Seek(FileHandle, 5, 0);  // past the first block's "BLOCK" tag
            CFileMgr::ReadEndian(FileHandle, &slotData, 1);

            int currentSlotVersionNumber = CGenericGameStorage::GetSavedVersionNumber(slotData.m_VersionNumber);
            if (currentSlotVersionNumber >= 2 && strncmp((char *)slotData.m_MissionName, TopLineEmptyFile, 26) != 0)
            {
                CGenericGameStorage::ms_Slots[SlotIndex] = SLOT_FILLED;

                memcpy(MissionKeyUnicode, slotData.m_MissionName, sizeof(MissionKeyUnicode));
                MissionKeyAscii = GxtCharToAscii(MissionKeyUnicode, 0);
                MissionText = TheText.Get(MissionKeyAscii);
                memcpy(CGenericGameStorage::ms_SlotFileName[SlotIndex], MissionText, 48);

                CGenericGameStorage::ms_SlotFileName[SlotIndex][24] = 0;  // cut the mission's name to 24 characters
            }

            CFileMgr::CloseFile(FileHandle);
        }

        if (CGenericGameStorage::ms_Slots[SlotIndex] == SLOT_FILLED)
        {
            FileDataNotCorrupt = CGenericGameStorage::CheckDataNotCorrupt(SlotIndex, FileToOpen);
            if (!FileDataNotCorrupt)
            {
                TempCorruptedMessage = TheText.Get("FEC_SLC");
                CMessages::InsertNumberInString(TempCorruptedMessage, SlotIndex + 1, -1, -1, -1, -1, -1,
                                                CGenericGameStorage::ms_SlotFileName[SlotIndex]);
            }
        }
    }

    CFileMgr::SetDir("");
}
