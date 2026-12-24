#include "../Core/dma.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Core/Game.h"
#include "../Core/controllerconfig.h"
#include "../Audio/AudioEngine.h"
#include "../Control/cheat.h"
#include "../Control/script.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/MobileMenu.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/loadingscreen.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../SaveLoad/pcsave.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "GameState.h"

// defined in osw.cpp (no header of theirs is known)
extern uint32 gGameState;
extern int32 startupDeactivate;
extern RwBool RwInitialized;
extern int32 WasForegroundApp;
extern bool bFirstTime;
void CheckAniso();
void UpdateInput();

// defined elsewhere in the game (no header of theirs is known)
extern int32 SkipBankLoader;
bool NeedsAmazonDownload();
bool ProcessDataDownload();
void SendLanguageToSC();
void InitialiseGame();
void OS_ThreadSleep(int);
bool OS_ServiceAppCommand(const char *cmd, const char *args);

int AllowMissionReplay;

bool SkipIntroCutscene;

bool IsPlayingGame()
{
    return gGameState == GS_PLAYING_GAME;
}

#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif

void DoGameState()
{
    static bool needsDownload;
    bool isInDownload;
    int curPercent;
    bool InitInMovie;
    bool InitIsDone;

    switch (gGameState)
    {
    case GS_START_UP:
    {
        gMobileMenu.Initialize();

        gGameState = GS_INIT_ONCE;

        break;
    }

    case GS_INIT_LOGO_MPEG:
    {
        gGameState = GS_LOGO_MPEG;

        break;
    }

    case GS_LOGO_MPEG:
    {
        CPad::UpdatePads();

        if (startupDeactivate || ControlsManager.GetJoyButtonJustDown() || CPad::GetPad(0)->NewState.CheckForInput() ||
            CPad::GetPad(0)->GetLeftMouseButtonJustDown() || CPad::GetPad(0)->GetReturnJustDown() ||
            CPad::GetPad(0)->GetKeyJustDown(' ') || CPad::GetPad(0)->GetAltJustDown() ||
            CPad::GetPad(0)->GetTabJustDown())
        {
            gGameState++;
        }

        break;
    }

    case GS_INIT_INTRO_MPEG:
    {
        gGameState = GS_INTRO_MPEG;

        break;
    }

    case GS_INTRO_MPEG:
    {
        CPad::UpdatePads();

        if (startupDeactivate || ControlsManager.GetJoyButtonJustDown() || CPad::GetPad(0)->NewState.CheckForInput() ||
            CPad::GetPad(0)->GetLeftMouseButtonJustDown() || CPad::GetPad(0)->GetReturnJustDown() ||
            CPad::GetPad(0)->GetKeyJustDown(' ') || CPad::GetPad(0)->GetAltJustDown() ||
            CPad::GetPad(0)->GetTabJustDown())
        {
            gGameState++;
        }

        break;
    }

    case GS_INIT_ONCE:
    {
        if (!CGame::InitialiseEssentialsAfterRW())
        {
            RsGlobal.quit = TRUE;
        }

        CGame::InitialiseCoreDataAfterRW();

#ifdef SAMP_BUILD
        SampHook_OnGameInitOnce();
        if (SampHook_WantSkipFrontend())
        {
            SkipBankLoader = 0;
            gGameState = GS_INIT_PLAYING_GAME;
        }
        else
        {
            gGameState = GS_INIT_FRONTEND;
        }
#else
        gGameState = GS_INIT_FRONTEND;
#endif

        CheckAniso();

        break;
    }

    case GS_INIT_FRONTEND:
    {
        needsDownload = NeedsAmazonDownload();

        if (!needsDownload)
        {
            gMobileMenu.InitForTitle();
        }
        else
        {
            gMobileMenu.InitForDownload();
        }

        SkipBankLoader = 0;
        gGameState = GS_FRONTEND;

        SendLanguageToSC();

        break;
    }

    case GS_FRONTEND:
    {
        RsGlobal.maxFPS = 30;

        RsEventHandler(rsFRONTENDIDLE, NULL);

        if (needsDownload)
        {
            needsDownload = ProcessDataDownload();
        }

        if (!gMobileMenu.WantsToLoad)
        {
            break;
        }
    }

    case GS_INIT_PLAYING_GAME:
    {
        AudioEngine.StartLoadingTune();

        CLoadingScreen::DoPCScreenChange(0, 1);

        if (gMobileMenu.WantsToLoad)
        {
            CLoadingScreen::SetChunksToLoad(30, true);
        }

        InitialiseGame();

        gGameState = GS_PLAYING_GAME;
        FrontEndMenuManager.m_MainMenu = false;

        AudioEngine.InitialisePostLoading();

        if (!gMobileMenu.WantsToLoad)
        {
            CLoadingScreen::Shutdown(false);
        }

        break;
    }

    case GS_PLAYING_GAME:
    {
        RsGlobal.maxFPS = (!gMobileMenu.IsActive() && MobileSettings::Get(MS_FrameLimiter)) ? 20 : 30;
#ifdef SAMP_BUILD
        RsGlobal.maxFPS = SampHook_GetMaxFps(RsGlobal.maxFPS);
#endif

        float microsecondsPassed = CTimer::GetCurrentTimeInCycles() / (CTimer::GetCyclesPerMillisecond() * 0.001f);
#ifdef SAMP_BUILD
        float targetUs = (RsGlobal.maxFPS > 0) ? (1000000.0f / RsGlobal.maxFPS) : 0.0f;

        if (RwInitialized && (targetUs <= 0.0f || microsecondsPassed >= targetUs))
#else
        float targetUs = 1000000.0f / RsGlobal.maxFPS;

        if (RwInitialized && microsecondsPassed >= targetUs)
#endif
        {
            UpdateInput();

            RsEventHandler(rsIDLE, (void *)TRUE);
        }
        else
        {
#ifdef GTASA_WINDOWS
            float remainUs = targetUs - microsecondsPassed;
            if (remainUs > 2000.0f)
                OS_ThreadSleep(1000);
            else
                OS_ThreadSleep(0);
#else
            OS_ThreadSleep(100);
#endif
        }

        break;
    }
    }

    if (!WasForegroundApp)
    {
        WasForegroundApp = TRUE;
    }
}

bool DoGameRestart()
{
    RwInitialized = FALSE;

    FrontEndMenuManager.UnloadTextures();

    if (gMobileMenu.m_WantsToRestartGame)
    {
        CCheat::ResetCheats();
        CPad::StopPadsShaking();

        CTimer::Stop();

        if (gMobileMenu.WantsToLoad)
        {
            CGame::ShutDownForRestart();
            CGame::InitialiseWhenRestarting();

            gMobileMenu.WantsToLoad = false;
        }
        else if (bFirstTime)
        {
            CTimer::Stop();

            gGameState = GS_INIT_PLAYING_GAME;
        }
        else
        {
            CCheat::ResetCheats();

            CGame::ShutDownForRestart();
            CTimer::Stop();

            CGame::InitialiseWhenRestarting();
            gMobileMenu.m_WantsToRestartGame = false;
        }

        bFirstTime = false;
        gMobileMenu.m_WantsToRestartGame = false;

        CLoadingScreen::Shutdown(false);

        return true;
    }

    if (gGameState == GS_PLAYING_GAME)
    {
#ifdef SAMP_BUILD
        SampHook_OnGameShutdown();
#endif
        CGame::Shutdown();
    }

    if (!NeedsAmazonDownload())
    {
        AudioEngine.Shutdown();
    }

    return false;
}

void SaveCheckpoint(const char *Scriptname, int index)
{
}

eSaveTypes SaveGameStateType = eNormalSave;
int missionReplaySetting;
int IsOddJob;
int CPIndex;
char lastScriptname[16];

bool SaveGameForPause(eSaveTypes state, char *Scriptname)
{
    CTimer::Suspend();

    if (state == eStartmissionSave)
    {
        OS_ServiceAppCommand("Analytic", Scriptname);
    }

    SaveGameStateType = state;

    bool DidSave = false;
    int saveSlot = 8;

    if (state == eCheckpointSave || state == eOddjobSave || state == eStartmissionSave ||
        !CTheScripts::bAlreadyRunningAMissionScript)
    {
        saveSlot = 9;
    }

    // The original's columns (the `!=` at 11, the `&&` at 24 of `\tif(state != ...`, line 531) and its two lines (533
    // starts the next test) fit an if/else with both branches on line 532, which leaves no row of its own: the same
    // rows as the original on both builds
    if (state != eExitSave && saveSlot == 8)
    {
        saveSlot = 8;
    }
    else
    {
        saveSlot = 9;
    }

    if (state == eTeminateSave && !CTheScripts::bAlreadyRunningAMissionScript)
    {
        saveSlot = 8;
    }

    if (state == eAutoSave && !CTheScripts::bAlreadyRunningAMissionScript)
    {
        saveSlot = 8;
    }

    if (gGameState == GS_PLAYING_GAME && (state == eCheckpointSave || state == eStartmissionSave ||
                                          (state == eOddjobSave && !CTheScripts::bAlreadyRunningAMissionScript) ||
                                          (state == eAutoSave && !CTheScripts::bAlreadyRunningAMissionScript) ||
                                          (state == eTeminateSave && !CTheScripts::bAlreadyRunningAMissionScript) ||
                                          (state == eExitSave && !CTheScripts::bAlreadyRunningAMissionScript)))
    {
        if (state == eCheckpointSave || state == eOddjobSave)
        {
            GxtChar *pString = TheText.Get("CKP_SAV");
            CHud::SetHelpMessage("CKP_SAV", pString, false, false, false, 0);
        }

        PcSaveHelper.SaveSlot(saveSlot, true);

        if (CGenericGameStorage::GetStorageFailed())
        {
            CGenericGameStorage::SetStorageFailed(false);
            gMobileMenu.SaveFailed();
        }

        PcSaveHelper.PopulateSlotInfo();

        CTimer::Resume();

        return true;
    }

    CTimer::Resume();

    return DidSave;
}

bool IsSaveGameForPause()
{
    return CGenericGameStorage::CheckSlotDataValid(9, false);
}
