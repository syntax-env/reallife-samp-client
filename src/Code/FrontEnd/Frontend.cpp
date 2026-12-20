#include "Frontend.h"
#include "CloudSaves.h"
#include "Menus.h"
#include "hud_colour.h"
#include "MobileMenu.h"
#include "MobileSettings.h"
#include "../Audio/AEAudioUtility.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/RadioStations.h"
#include "../Core/Camera.h"
#include "../Core/Debug.h"
#include "../Core/Game.h"
#include "../Core/Pad.h"
#include "../Core/Renderer.h"
#include "../Core/fileMgr.h"
#include "../Maths/Maths.h"
#include "../Core/localisation.h"
#include "../Effects/fx.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/sprite2d.h"
#include "../skeleton/skeleton.h"
#include "../Renderer/color.h"
#include "../Renderer/font.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/setup.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../SaveLoad/pcsave.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../../OSWrapper/OS_BASE/OS/OSLanguage.h"
#include "../../OSWrapper/OS_BASE/OS/OSSystem.h"

// defined in the GL ES emulation (gl2toes2/EmuRenderTarget.cpp)
int emu_IsAltRenderTarget();
void emu_FlushAltRenderTarget();
void emu_SetAltRenderTarget(int width, int height);
// defined in RwStuff/handy.cpp
void DefinedState2d();
// defined in the OS wrapper
void OS_ServiceOpenLink(const char *pURL);
bool IsPlayingGame();

CRGBA CloudColor(0x4c, 0xc4, 0xe8, 0xff);
CMousePointerStateHelper MousePointerStateHelper;
bool SaveGameFromMenu;
CMenuManager FrontEndMenuManager;
bool gbModelViewer;
bool bSaveSettings;

char *FrontEndFilenames[25][2] = {
    {"arrow", "arrowA"},
    {"radio_playback", ""},
    {"radio_krose", ""},
    {"radio_KDST", ""},
    {"radio_bounce", ""},
    {"radio_SFUR", ""},
    {"radio_RLS", ""},
    {"radio_RADIOX", ""},
    {"radio_csr", ""},
    {"radio_kjah", ""},
    {"radio_mastersounds", ""},
    {"radio_WCTR", ""},
    {"radio_TPLAYER", ""},
    {"back2", ""},
    {"back3", ""},
    {"back4", ""},
    {"back5", ""},
    {"back6", ""},
    {"back7", ""},
    {"back8", ""},
    {"map", ""},
    {"back8_top", ""},
    {"back8_right", ""},
    {"mouse", "mousea"},
    {"crosshair", "crosshaira"},
};

CMenuManager::CMenuManager()
{
    m_DeleteAllBoundControls = false;
    m_DeleteAllNextDefine = false;
    m_PrefsSubSystem = 0;
    SetDefaultPreferences(SCR_DISPLAY_ADVANCED);
    SetDefaultPreferences(SCR_CONTROLLER_CONFIG_PC);
    pControlEdit = NULL;
    OS_Language = OSLC_English_US;
    m_PrefsLastUserTrackID = 0;
    ListSelection = 0;
    m_MainMenu = true;
    MousePosX = WinMousePosX;
    MousePosY = WinMousePosY;
    oldMousePosX = 0;
    oldMousePosY = 0;
    DisplayTheMouse = false;
    MouseInBounds = NO_SELECTION;
    bPauseWhenInWidescreen = false;
    SetDefaultPreferences(SCR_AUDIO);
    SetDefaultPreferences(SCR_DISPLAY);
    m_PrefsRadioStation = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_KeyPressedCode = -1;
    bFrontEnd_ReloadObrTxtGxt = false;
    m_PrefsLanguage = LANGUAGE_ENGLISH;
    m_PrefsKeyboardLanguage = LANGUAGE_ENGLISH;
    m_previousLanguage = LANGUAGE_ENGLISH;
    m_SystemLanguage = LANGUAGE_ENGLISH;
    m_PrefsUseVibration = true;
    m_DisplayControllerOnFoot = false;
    m_UseDebugScripts = false;
    m_PrefsMarketing = false;
}

CMenuManager::~CMenuManager()
{
    UnloadTextures();
}

void CMenuManager::Initialise()
{
    bSaveSettings = false;
    emu_SetAltRenderTarget(OS_ScreenGetWidth(), OS_ScreenGetHeight());
    TimeToStopPadShaking = 0;
    CurrentOption = 0;
    gMobileMenu.SelectedSlot = 0;
    BriefDisplay = 3;
    CPad::StopPadsShaking();
    CurrentScreen = SCR_MAIN;
    InOptionsMenu = true;
    oldMousePosX = 0;
    oldMousePosY = 0;
    DisplayTheMouse = false;
    m_PrefsRadioStation = AudioEngine.GetCurrentRadioStationID();
    CFileMgr::SetDir("");
    PcSaveHelper.PopulateSlotInfo();
    CTimer::StartUserPause();
}

void CMenuManager::LoadAllTextures()
{
    int32 FrontEndTxdId;

    if (TexturesLoaded)
        return;

    CTimer::Stop();
    CStreaming::MakeSpaceFor(0x21000);
    CStreaming::ImGonnaUseStreamingMemory();
    CGame::TidyUpMemory(false, true);
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend1");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend1", "txd", false);
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS\\FRONTEN1.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId, NULL);
    for (int32 Counter = SPRITEI_MENU_ARROW; Counter < SPRITEI_MENU_BACKGROUND2; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
    }
    CTxdStore::PopCurrentTxd();
    CStreaming::IHaveUsedStreamingMemory();

    CStreaming::MakeSpaceFor(0x3000);
    CStreaming::ImGonnaUseStreamingMemory();
    CGame::TidyUpMemory(false, true);
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend_pc");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend_pc", "txd", false);
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN_pc.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId, NULL);
    for (int32 Counter = SPRITEI_MOUSE_POINTER; Counter < SPRITEI_MAX_NUM; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
    }
    CTxdStore::PopCurrentTxd();
    CStreaming::IHaveUsedStreamingMemory();

    CStreaming::MakeSpaceFor(0x4c000);
    CStreaming::ImGonnaUseStreamingMemory();
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend2", "txd", false);
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS\\FRONTEN2.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId, NULL);
    for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
    }
    CTxdStore::PopCurrentTxd();
    CStreaming::IHaveUsedStreamingMemory();

    TexturesLoaded = true;
    CTimer::Update();
}

void CMenuManager::UnloadTextures()
{
    int32 FrontEndTxdId;

    if (!TexturesLoaded)
        return;

    SwapTexturesRound(false);
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend1");
    for (int32 Counter = SPRITEI_MENU_ARROW; Counter < SPRITEI_MENU_BACKGROUND2; Counter++)
        FrontEndSprites[Counter].Delete();
    CTxdStore::RemoveTxd(FrontEndTxdId);

    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend_pc");
    for (int32 Counter = SPRITEI_MOUSE_POINTER; Counter < SPRITEI_MAX_NUM; Counter++)
        FrontEndSprites[Counter].Delete();
    CTxdStore::RemoveTxd(FrontEndTxdId);

    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
    for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
        FrontEndSprites[Counter].Delete();
    CTxdStore::RemoveTxd(FrontEndTxdId);

    TexturesLoaded = false;
}

void CMenuManager::SwapTexturesRound(bool8 loadMap)
{
    static bool8 TexturesSwapped;
    if (TexturesSwapped == loadMap)
        return;
    TexturesSwapped = loadMap;

    int32 FrontEndTxdId;

    if (!loadMap && CTxdStore::FindTxdSlot("frontend3"))
    {
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend3");
        for (int32 Counter = SPRITEI_MENU_BACKGROUND8_A; Counter < SPRITEI_MOUSE_POINTER; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        CStreaming::MakeSpaceFor(0x4c000);
        CStreaming::ImGonnaUseStreamingMemory();
        CTxdStore::PushCurrentTxd();
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
        if (FrontEndTxdId == -1)
            FrontEndTxdId = CTxdStore::AddTxdSlot("frontend2", "txd", false);
        CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN2.TXD");
        CTxdStore::AddRef(FrontEndTxdId);
        CTxdStore::SetCurrentTxd(FrontEndTxdId, NULL);
        for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
        {
            FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
            FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
        }
    }
    else
    {
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
        for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        CStreaming::MakeSpaceFor(0x6800);
        CStreaming::ImGonnaUseStreamingMemory();
        CTxdStore::PushCurrentTxd();
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend3");
        if (FrontEndTxdId == -1)
            FrontEndTxdId = CTxdStore::AddTxdSlot("frontend3", "txd", false);
        CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN3.TXD");
        CTxdStore::AddRef(FrontEndTxdId);
        CTxdStore::SetCurrentTxd(FrontEndTxdId, NULL);
        for (int32 Counter = SPRITEI_MENU_BACKGROUND8_A; Counter < SPRITEI_MOUSE_POINTER; Counter++)
        {
            FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
            FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
        }
    }
    CTxdStore::PopCurrentTxd();
    CStreaming::IHaveUsedStreamingMemory();
}

void CMenuManager::InitialiseChangedLanguageSettings(bool ReInitControls)
{
    Char MissionTextToReload[8];

    if (bFrontEnd_ReloadObrTxtGxt)
    {
        bFrontEnd_ReloadObrTxtGxt = false;
        CTimer::Stop();
        TheText.GetNameOfLoadedMissionText(MissionTextToReload);
        if (CGame::bMissionPackGame)
            TheText.Load(true);
        else
            TheText.Load(false);
        if (MissionTextToReload[0])
            TheText.LoadMissionText(MissionTextToReload);
        CTimer::Update();

        if (m_SystemLanguage != LANGUAGE_FRENCH && m_SystemLanguage != LANGUAGE_GERMAN)
        {
            // The French case between two groups that call SetNormalGame: their tail merge then leaves French,
            // Russian and Japanese before the join on arm64 (`docs/symptoms/arm64-case-order-splits-a-tail-merged-group.md`).
            // Several groupings give these bytes: this one fits the original's lines (cases from 608, French's call at
            // 614), unconfirmed
            switch (m_PrefsLanguage)
            {
            case LANGUAGE_ENGLISH:
            case LANGUAGE_GERMAN:
            case LANGUAGE_ITALIAN:
                CLocalisation::SetNormalGame();
                break;
            case LANGUAGE_FRENCH:
                CLocalisation::SetFrenchGame();
                break;
            case LANGUAGE_SPANISH:
                CLocalisation::SetNormalGame();
                break;
            case LANGUAGE_RUSSIAN:
                CFont::AddRussianTexture();
                break;
            case LANGUAGE_JAPANESE:
                CFont::AddJapaneseTexture();
                break;
            }
        }
        if (m_PrefsLanguage != LANGUAGE_RUSSIAN && m_PrefsLanguage != LANGUAGE_JAPANESE &&
            m_PrefsLanguage != LANGUAGE_KOREAN)
            CFont::AddEFIGSFont();
        if (m_SystemLanguage == LANGUAGE_FRENCH)
            CLocalisation::SetFrenchGame();
        if (ReInitControls == true)
            ControlsManager.ReinitControls();
    }
}

void CMenuManager::DrawFrontEnd()
{
    if (emu_IsAltRenderTarget())
        emu_FlushAltRenderTarget();
    SCCloudSaveStateUpdate();
    CFont::SetAlphaFade(255.0f);
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    DefinedState2d();
    SetFrontEndRenderStates();
    MenuIsAbleToQuit = true;
    if (AudioEngine.IsRadioRetuneInProgress())
        MenuIsAbleToQuit = false;
    if (CurrentScreen == SCR_MAIN)
        CurrentScreen = m_MainMenu ? 34 : 42;
    if (CurrentOption == 0 && aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
        CurrentOption = 1;
    DrawBackground();
}

void CMenuManager::DrawBackground()
{
    if (!TexturesLoaded)
        return;

    static uint8 backgroundToDraw;

    // The PC executable (1.0, DrawBackground at 0x57b750) still has this code. It picks backgroundToDraw from
    // CurrentScreen (stored to the static at 0xba8298) and default-constructs BackGroundBox (the +-1e6 stores at
    // 0x57b7ac). It then sets the box by this switch, StretchX before StretchY (0x57b7e8-0x57b846), and, after the
    // DrawRect, calls PrintMap when CurrentScreen is SCR_MAP. Nothing writes the static here, so it folds to 0 and the
    // switch leaves no code, as the original's lines 738-772 leave none. Its calls still give the original's function
    // order: StretchX, StretchY, then PrintMap before DrawStandardMenus.
    CRect BackGroundBox;
    if (backgroundToDraw)
    {
        switch (backgroundToDraw)
        {
        case SPRITEI_MENU_BACKGROUND2:
            BackGroundBox =
                CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND3:
            BackGroundBox =
                CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND4:
            BackGroundBox =
                CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND5:
            BackGroundBox = CRect(RsGlobal.screenWidth / 2 - StretchX(128.0f), 0.0f,
                                  RsGlobal.screenWidth / 2 + StretchX(128.0f), StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND6:
            BackGroundBox =
                CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND7:
            BackGroundBox =
                CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND8:
            BackGroundBox =
                CRect(RsGlobal.screenWidth - StretchX(300.0f), 0.0f, RsGlobal.screenWidth, StretchY(200.0f));
            break;
        }
    }

    CSprite2d::DrawRect(CRect(-5.0f, -5.0f, RsGlobal.screenWidth + 5, RsGlobal.screenHeight + 5), CRGBA(0, 0, 0, 255));

    if (CurrentScreen == SCR_MAP)
        PrintMap();

    if (CurrentScreen == SCR_MAINMENU)
    {
        GxtChar outputString[256];
        AsciiToGxtChar("v1.01", outputString);
        CFont::SetScale(StretchY(0.5f));
        CFont::SetColor(CRGBA(255, 255, 255, 100));
        CFont::PrintStringFromBottom(StretchX(590.0f), RsGlobal.screenHeight - StretchY(10.0f), outputString);
    }

    switch (CurrentScreen)
    {
    case SCR_CONTROLLER_REDEFINE:
        DrawControllerSetupScreen();
        break;
    case SCR_QUITTING_TO_OS:
        DrawQuitGameScreen();
        break;
    default:
        DrawStandardMenus(true);
        break;
    }

    if (DisplayWarningScreenForUnboundControls)
    {
        static UInt32 LastFrame = GETTIMEINMILLISECONDS();
        static bool8 GetNewTime;
        if (GetNewTime == true)
        {
            GetNewTime = false;
            LastFrame = GETTIMEINMILLISECONDS();
        }

        switch (DisplayWarningScreenForUnboundControls)
        {
        case REDEFINE_ERROR_UNBOUND_FOOT:
            MessageScreen("FEC_ER3", false, false);
            break;
        case REDEFINE_ERROR_UNBOUND_VEHICLE:
            MessageScreen("FEC_ER2", false, false);
            break;
        default:
            MessageScreen("FEC_ERI", false, false);
            break;
        }

        CFont::RenderFontBuffer();
        if (GETTIMEINMILLISECONDS() - LastFrame > 7000 ||
            (CPad::GetPad(0)->GetEscapeJustDown() == true && GETTIMEINMILLISECONDS() - LastFrame > 1000))
        {
            DisplayWarningScreenForUnboundControls = REDEFINE_ERROR_UNBOUND_OK;
            GetNewTime = true;
        }
    }
    else if (DisplayWarningScreenForUserTrackScanning)
    {
        static UInt32 LastFrame = GETTIMEINMILLISECONDS();
        static bool8 GetNewTime;
        bool ScanFinished;
        MessageScreen("FEA_SMP", false, false);

        static int anim_x = 320;
        static int dir = -1;
        if (FLASH_EVERY_N_FRAME(4))
        {
            anim_x -= dir;
            if (anim_x >= 370)
                dir = 1;
            else if (anim_x <= 270)
                dir = -1;
        }
        CSprite2d::DrawRect(CRect(StretchX(270.0f), StretchY(245.0f), StretchX(375.0f), StretchY(250.0f)),
                            CRGBA(50, 50, 50, 255));
        CSprite2d::DrawRect(CRect(StretchX(anim_x), StretchY(245.0f), StretchX(anim_x + 5), StretchY(250.0f)),
                            CRGBA(225, 225, 225, 255));
        CFont::RenderFontBuffer();
        ResetHelperText();
        if (!GetNewTime)
            GetNewTime = true;
    }
}

void CMenuManager::DrawStandardMenus(bool8 DrawingCurrentScreen)
{
    float Y;
    Int32 OptionLoop;
    GxtChar *pMainString, *pExtraString;
    GxtChar PrintString[64];
    bool OptionHighlighted;
    UInt32 PIXELSPERLINE = 29;

    Y = 0.0f;
    OptionHighlighted = true;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetWrapx(RsGlobal.screenWidth - 10);
    CFont::SetRightJustifyWrap(10.0f);
    CFont::SetCentreSize(RsGlobal.screenWidth);

    if (DrawingCurrentScreen && aScreens[CurrentScreen].m_szTitle[0] != '\0')
    {
        if (CurrentScreen != SCR_MAP || !InOptionsMenu)
        {
            CFont::SetOrientation(FO_LEFT);
            CFont::SetFontStyle(FO_FONT_STYLE_BANK);
            CFont::SetScale(StretchY(2.1f));
            CFont::SetEdge(1);
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
            CFont::SetDropColor(HudColour.GetRGBA(HUD_COLOUR_BLACK));
            CFont::PrintString(StretchX(40.0f), StretchY(28.0f), TheText.Get(aScreens[CurrentScreen].m_szTitle));
        }
    }

    if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
    {
        CFont::SetWrapx(RsGlobal.screenWidth - 40);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetScale(StretchY(1.2f));
        CFont::SetOrientation(FO_LEFT);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetColor(CRGBA(74, 90, 107, 255));
        switch (CurrentScreen)
        {
        case SCR_NEWGAME:
            if (m_MainMenu)
                pMainString = TheText.Get("FESZ_QQ");
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        case SCR_QUIT:
            if (m_MainMenu)
                pMainString = TheText.Get("FEQ_SRW");
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        case SCR_SAVEGAMEPROCEED:
            switch (CGenericGameStorage::GetSlot(gMobileMenu.SelectedSlot))
            {
            case SLOT_FILLED:
                pMainString = TheText.Get("FESZ_QO");
                break;
            case SLOT_CORRUPTED:
                pMainString = TheText.Get("FESZ_QC");
                break;
            default:
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
                break;
            }
            break;
        case SCR_SURETOLOAD:
            if (m_MainMenu)
                pMainString = TheText.Get("FES_LCG");
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        case SCR_SURETODELETE:
            pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        default:
            pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        }
        CFont::PrintString(StretchX(60.0f), StretchY(97.0f), pMainString);
        CFont::SetWrapx(RsGlobal.screenWidth - 10);
        CFont::SetRightJustifyWrap(10.0f);
    }

    if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
    {
        if (m_EditingControlOptions)
            OptionHighlighted = false;
        DrawContollerScreenExtraText(-8);
    }

    Int32 MenuOptionStartingX = 320;
    Int32 MenuOptionStartingY = 130;
    Int32 MenuOptionTextSpace = 30;
    int16 ArrowPosition = 0;
    Int32 starting_count;
    if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
        starting_count = 1;
    else
        starting_count = 0;
    for (OptionLoop = 0; OptionLoop < 12; OptionLoop++)
    {
        pMainString = NULL;
        pExtraString = NULL;
        ArrowPosition = 0;

        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType >= TI_SLOT1 &&
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType <= TI_SLOTCP1)
        {
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetEdge(1);
            CFont::SetScale(StretchY(0.95f));
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        }
        else
        {
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetScale(StretchY(1.0f));
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        }

        if (OptionLoop == CurrentOption && InOptionsMenu)
            CFont::SetColor(CRGBA(172, 203, 241, 255));
        else
            CFont::SetColor(CRGBA(74, 90, 107, 255));

        if (CurrentScreen == SCR_PAUSEMENU && !IsPlayingGame())
        {
            if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTargetMenu == SCR_SAVEGAMELIST ||
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTargetMenu == SCR_MAP)
                CFont::SetColor(CRGBA(50, 50, 50, 255));
        }

        // m_Unknown10[0] is the entry's alignment: 1 left, 2 right, anything else centred
        switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_Unknown10[0])
        {
        case 1:
            CFont::SetOrientation(FO_LEFT);
            break;
        case 2:
            CFont::SetOrientation(FO_RIGHT);
            break;
        default:
            CFont::SetOrientation(FO_CENTRE);
            break;
        }

        // an entry with no position goes below the one before it (the first one at the top of the list)
        if ((aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX == 0 &&
             aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY == 0) ||
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType == TI_MPACK)
        {
            if (OptionLoop == 0 || (OptionLoop == 1 && starting_count == 1))
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = MenuOptionStartingX;
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY = MenuOptionStartingY;
            }
            else
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX =
                    aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nX;
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY =
                    aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nY + MenuOptionTextSpace;
            }
        }

        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction != MENU_SUBTITLE &&
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName[0] != '\0')
        {
            bool IsCloudSlot = false;
            if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType >= TI_SLOT1 &&
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType <= TI_SLOTCP1)
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = 80;
                CFont::SetOrientation(FO_LEFT);

                // the entry's save slot (as ProcessMenuOptions picks it); slots 6 and 7 are the Social Club cloud's
                int tempOptionLoop;
                tempOptionLoop = OptionLoop == 1 ? 8 : OptionLoop - 2;
                IsCloudSlot = tempOptionLoop == 6 || tempOptionLoop == 7;
                if ((tempOptionLoop == 6 || tempOptionLoop == 7) && IsSCCloudAvailable() == true)
                {
                    if (NewSCCloudSaveAvailable(tempOptionLoop - 6) == true)
                        PcSaveHelper.PopulateSlotInfo();
                }
                if (CGenericGameStorage::GetSlot(tempOptionLoop) == SLOT_FILLED)
                {
                    static GxtChar pEmpty[1];
                    if (CurrentScreen == SCR_SAVEGAMELIST && !IsSCCloudAvailable() &&
                        (tempOptionLoop == 6 || tempOptionLoop == 7))
                        pMainString = pEmpty;
                    else
                        pMainString = CGenericGameStorage::GetNameOfSavedGame(tempOptionLoop);
                    if (GxtCharStrlen(pMainString) >= 254)
                    {
                        AsciiToGxtChar("...", gGxtString2);
                        GxtCharStrcat(pMainString, gGxtString2);
                    }
                    pExtraString = GetSavedGameDateAndTime(tempOptionLoop);
                }
                else if (CGenericGameStorage::GetSlot(tempOptionLoop) == SLOT_CORRUPTED)
                    pMainString = TheText.Get("FESZ_CS");

                if (pMainString == NULL || !pMainString[0])
                {
                    if (tempOptionLoop == 6 || tempOptionLoop == 7)
                    {
                        if (IsSCCloudAvailable() == true)
                            sprintf(gString, "FEM_CS%d", tempOptionLoop + 1);
                        else
                            sprintf(gString, "FEM_NC", tempOptionLoop);
                        if (OptionLoop != CurrentOption)
                            CFont::SetColor(CRGBA(76, 196, 232, 255));
                    }
                    else
                        sprintf(gString, "FEM_SL%d", tempOptionLoop + 1);
                    CFont::SetOrientation(FO_CENTRE);
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = 320;
                    pMainString = TheText.Get(gString);
                    ArrowPosition = StretchX(40.0f);
                }

                if ((tempOptionLoop == 8 || tempOptionLoop == 9) && OptionLoop != CurrentOption)
                    CFont::SetColor(CRGBA(0, 204, 255, 255));
                else if (IsCloudSlot && OptionLoop != CurrentOption)
                    CFont::SetColor(CloudColor);
            }
            else if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType == TI_MPACK)
            {
                if (MissionPack[OptionLoop - 2].id != 0)
                {
                    AsciiToGxtChar(MissionPack[OptionLoop - 2].name, gGxtString);
                    pMainString = gGxtString;
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction = MENUOPT_CHOOSE_MISSIONPACK;
                }
                else
                {
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction = MENUOPT_SKIP;
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY =
                        aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nY;
                }
            }
            else if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType == TI_MOUSEJOYPAD)
            {
                if (m_ControlMethod == 0)
                    pMainString = TheText.Get("FEC_MOU");
                else if (m_ControlMethod == 1)
                    pMainString = TheText.Get("FEJ_TIT");
                else if (m_ControlMethod == 2)
                    pMainString = TheText.Get("FEC_MOU");
            }
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName);

            switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
            {
            case MENUOPT_AUTO_RETUNE:
                if (m_PrefsAutoRetune)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_BASS:
                if (m_PrefsUseBass)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_LEGEND:
                if (m_PrefsShowLegend)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_SUBTITLES:
                if (m_PrefsShowSubtitles)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_WIDESCREEN:
                if (m_PrefsUseWideScreen)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_LANGUAGE:
                switch (m_PrefsLanguage)
                {
                case LANGUAGE_ENGLISH:
                    pExtraString = TheText.Get("FEL_ENG");
                    break;
                case LANGUAGE_FRENCH:
                    pExtraString = TheText.Get("FEL_FRE");
                    break;
                case LANGUAGE_GERMAN:
                    pExtraString = TheText.Get("FEL_GER");
                    break;
                case LANGUAGE_ITALIAN:
                    pExtraString = TheText.Get("FEL_ITA");
                    break;
                case LANGUAGE_SPANISH:
                    pExtraString = TheText.Get("FEL_SPA");
                    break;
                case LANGUAGE_RUSSIAN:
                    pExtraString = TheText.Get("FEL_RUS");
                    break;
                case LANGUAGE_JAPANESE:
                    pExtraString = TheText.Get("FEL_JPN");
                    break;
                case LANGUAGE_KOREAN:
                    pExtraString = TheText.Get("FEL_KOR");
                    break;
                }
                break;
            case MENUOPT_HUD_MODE:
                if (m_PrefsDisplayHud)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_GALLERY:
                if (m_PrefsSavePhotosToGallery)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_PLAY_MODE:
                switch (m_PrefsPlayMode)
                {
                case AE_PLAY_MODE_RADIO:
                    pExtraString = TheText.Get("FEA_PR1");
                    break;
                case AE_PLAY_MODE_RANDOM:
                    pExtraString = TheText.Get("FEA_PR2");
                    break;
                case AE_PLAY_MODE_SEQUENTIAL:
                    pExtraString = TheText.Get("FEA_PR3");
                    break;
                }
                break;
            case MENUOPT_FX_QUALITY:
                switch (g_fx.GetFxQuality())
                {
                case FX_QUALITY_LOW:
                    pExtraString = TheText.Get("FED_FXL");
                    break;
                case FX_QUALITY_MEDIUM:
                    pExtraString = TheText.Get("FED_FXM");
                    break;
                case FX_QUALITY_HIGH:
                    pExtraString = TheText.Get("FED_FXH");
                    break;
                case FX_QUALITY_VERY_HIGH:
                    pExtraString = TheText.Get("FED_FXV");
                    break;
                }
                break;
            case MENUOPT_ONOFF_FRAME:
                if (m_PrefsFrameLimiter)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_MIPMAP:
                if (m_PrefsMipMap)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                if (!m_MainMenu)
                    CFont::SetColor(CRGBA(14, 30, 47, 255));
                break;
            case MENUOPT_ONOFF_MP3_MEDIA_SCAN:
                if (m_PrefsAutoMediaScan)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_MS_Y_INVERSION:
                if (MousePointerStateHelper.m_bUpAndDownInverted)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_LEFT_X_INVERSION:
                if (m_PrefsJoyLeftXInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_LEFT_Y_INVERSION:
                if (m_PrefsJoyLeftYInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_RIGHT_X_INVERSION:
                if (m_PrefsJoyRightXInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_RIGHT_Y_INVERSION:
                if (m_PrefsJoyRightYInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_LEFT_AXIS_INVERSION:
                if (m_PrefsJoyLeftAxisInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_RIGHT_AXIS_INVERSION:
                if (m_PrefsJoyRightAxisInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_MOUSE_STEERING:
                pExtraString = TheText.Get("FEM_OFF");
                if (m_ControlMethod == 1)
                    CFont::SetColor(CRGBA(14, 30, 47, 255));
                break;
            case MENUOPT_MOUSE_FLYING:
                pExtraString = TheText.Get("FEM_OFF");
                if (m_ControlMethod == 1)
                    CFont::SetColor(CRGBA(14, 30, 47, 255));
                break;
            case MENUOPT_ANTIALIASING:
            {
                RwChar *pStr = (RwChar *)CMemoryMgr::Calloc(100, 1);
                if (m_PrefsAntiAliasingDisp >= 2)
                {
                    RWSRCGLOBAL(stringFuncs).vecSprintf(pStr, "%d", m_PrefsAntiAliasingDisp - 1);
                    AsciiToGxtChar(pStr, PrintString);
                    pExtraString = PrintString;
                }
                else
                    pExtraString = TheText.Get("FEM_OFF");
                CMemoryMgr::Free(pStr);
                break;
            }
            case MENUOPT_CONTROLMETHOD:
                switch (m_ControlMethod)
                {
                case 0:
                    pExtraString = TheText.Get("FET_SCN");
                    break;
                case 1:
                    pExtraString = TheText.Get("FET_CCN");
                    break;
                case 2:
                    pExtraString = TheText.Get("FET_TCH");
                    break;
                }
                break;
            case MENUOPT_ONOFF_MARKETING:
                if (FrontEndMenuManager.m_PrefsMarketing)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_VISUALS:
            case MENUOPT_STEERING_MODE:
            case MENUOPT_TRAFFIC_MODE:
            case MENUOPT_SHADOWS:
            case MENUOPT_LANECORRECTION:
            case MENUOPT_TARGETING_MODE:
            case MENUOPT_CAR_REFLECTIONS:
            case MENUOPT_ACCELEROMETER:
            case MENUOPT_TOUCH_LAYOUT:
            case MENUOPT_CAM_HEIGHT:
            {
                MobileSetting curSetting =
                    (MobileSetting)(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction - MENUOPT_VISUALS);
                pExtraString = TheText.Get(MobileSettings::GetValueName(curSetting));
                if (curSetting == MS_SteerType && MobileSettings::Get(MS_SteerType) == -1)
                    pExtraString = TheText.Get("FET_NOT");
                break;
            }
            }

            if (pMainString)
                CFont::PrintString(StretchX(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX),
                                   StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY), pMainString);

            if (pExtraString)
            {
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetEdge(1);
                CFont::SetOrientation(FO_RIGHT);
                if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType >= TI_SLOT1 &&
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType <= TI_SLOTCP1)
                    CFont::SetScale(StretchY(0.95f));
                else
                    CFont::SetScale(StretchY(1.0f));
                CFont::PrintString(RsGlobal.screenWidth - StretchX(40.0f),
                                   StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY), pExtraString);
            }

            if (pMainString && OptionLoop == CurrentOption)
            {
                if (CurrentScreen != SCR_BRIEF && CurrentScreen != SCR_MAP)
                {
                    if (ArrowPosition == 0)
                    {
                        switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_Unknown10[0])
                        {
                        case 1:
                            ArrowPosition =
                                HUD_MULT_X * aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX - StretchX(40.0f);
                            break;
                        case 2:
                            ArrowPosition =
                                HUD_MULT_X * aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX + StretchX(40.0f);
                            break;
                        default:
                            ArrowPosition = HUD_MULT_X * aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX -
                                            StretchX(40.0f) - CFont::GetStringWidth(pMainString, true, false) / 2;
                            break;
                        }
                    }
                    if (InOptionsMenu && CurrentScreen != SCR_LOAD_WARNING && CurrentScreen != SCR_DELETE_WARNING &&
                        CurrentScreen != SCR_SAVE_WARNING_SCR)
                        FrontEndSprites[SPRITEI_MENU_ARROW].Draw(
                            CRect(ArrowPosition,
                                  HUD_MULT_Y * aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY - StretchX(5.0f),
                                  StretchX(32.0f) + ArrowPosition,
                                  HUD_MULT_Y * aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY + StretchX(47.0f)),
                            CRGBA(255, 255, 255, 255));
                }
            }

            if (m_PrefsResolutionDisp == m_PrefsResolution &&
                !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_RES"))
            {
                if (CurrentHelperMessage == HELPER_APPLY)
                    ResetHelperText();
            }
            if (m_PrefsAntiAliasingDisp == m_PrefsAntiAliasing &&
                !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_AAS"))
            {
                if (CurrentHelperMessage == HELPER_APPLY)
                    ResetHelperText();
            }
            if (m_PrefsResolutionDisp != m_PrefsResolution &&
                !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_RES"))
                SetHelperText(HELPER_APPLY);
            if (m_PrefsAntiAliasingDisp != m_PrefsAntiAliasing &&
                !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_AAS"))
                SetHelperText(HELPER_APPLY);
            if (m_PrefsAntiAliasingDisp != m_PrefsAntiAliasing &&
                strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_AAS"))
            {
                if (CurrentScreen == SCR_DISPLAY_ADVANCED || CurrentScreen == SCR_DISPLAY)
                {
                    m_PrefsAntiAliasingDisp = m_PrefsAntiAliasing;
                    SetHelperText(HELPER_ORIGINAL);
                }
            }
            if (m_PrefsResolutionDisp != m_PrefsResolution &&
                strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_RES"))
            {
                if (CurrentScreen == SCR_DISPLAY_ADVANCED || CurrentScreen == SCR_DISPLAY)
                {
                    m_PrefsResolutionDisp = m_PrefsResolution;
                    SetHelperText(HELPER_ORIGINAL);
                }
            }

            // the sliders take 0 to 1: volumes run to 64, the draw distance from 0.875 to 1.75
            Int32 xbound = 0;
            int8 y_pos = 0;
            switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
            {
            case MENUOPT_SLIDER_MUSICVOLUME:
                y_pos = 95;
                xbound = DisplaySlider(StretchX(500.0f), StretchY(y_pos), StretchY(4.0f), StretchY(20.0f),
                                       StretchX(100.0f), m_PrefsMusicVolume / 64.0f, StretchX(3.0f));
                if (OptionLoop == CurrentOption && OptionHighlighted)
                {
                    if (CheckHover(0, xbound - StretchX(3.0f), StretchY(y_pos), StretchY(y_pos + 25)))
                        MouseInBounds = MUSVOL_DN_MENU_ITEM;
                    else if (CheckHover(xbound + StretchX(3.0f), StretchX(RsGlobal.screenWidth), StretchY(y_pos),
                                        StretchY(y_pos + 25)))
                    {
                        MouseInBounds = MUSVOL_UP_MENU_ITEM;
                        if (MousePosX < StretchX(500.0f) || MousePosY < StretchY(y_pos) ||
                            MousePosY > StretchY(y_pos + 25))
                            MouseInBounds = NO_SELECTION;
                    }
                    else
                        MouseInBounds = NO_SELECTION;
                }
                break;
            case MENUOPT_SLIDER_SFXVOLUME:
                y_pos = 125;
                xbound = DisplaySlider(StretchX(500.0f), StretchY(y_pos), StretchY(4.0f), StretchY(20.0f),
                                       StretchX(100.0f), m_PrefsSfxVolume / 64.0f, StretchX(3.0f));
                if (OptionLoop == CurrentOption && OptionHighlighted)
                {
                    if (CheckHover(0, xbound - StretchX(3.0f), StretchY(y_pos), StretchY(y_pos + 25)))
                        MouseInBounds = SFXVOL_DN_MENU_ITEM;
                    else if (CheckHover(xbound + StretchX(3.0f), StretchX(RsGlobal.screenWidth), StretchY(y_pos),
                                        StretchY(y_pos + 25)))
                    {
                        MouseInBounds = SFXVOL_UP_MENU_ITEM;
                        if (MousePosX < StretchX(500.0f) || MousePosY < StretchY(y_pos) ||
                            MousePosY > StretchY(y_pos + 25))
                            MouseInBounds = NO_SELECTION;
                    }
                    else
                        MouseInBounds = NO_SELECTION;
                }
                break;
            case MENUOPT_SLIDER_LOD:
                y_pos = 125;
                xbound = DisplaySlider(StretchX(500.0f), StretchY(y_pos), StretchY(4.0f), StretchY(20.0f),
                                       StretchX(100.0f), (m_PrefsLOD - 0.875f) / 0.875f, StretchX(3.0f));
                if (OptionLoop == CurrentOption && OptionHighlighted)
                {
                    if (CheckHover(0, xbound - StretchX(3.0f), StretchY(y_pos), StretchY(y_pos + 25)))
                        MouseInBounds = LOD_DN_MENU_ITEM;
                    else if (CheckHover(xbound + StretchX(3.0f), StretchX(RsGlobal.screenWidth), StretchY(y_pos),
                                        StretchY(y_pos + 25)))
                    {
                        MouseInBounds = LOD_UP_MENU_ITEM;
                        if (MousePosX < StretchX(500.0f) || MousePosY < StretchY(y_pos) ||
                            MousePosY > StretchY(y_pos + 25))
                            MouseInBounds = NO_SELECTION;
                    }
                    else
                        MouseInBounds = NO_SELECTION;
                }
                break;
            case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                y_pos = 125;
                xbound =
                    DisplaySlider(StretchX(500.0f), StretchY(y_pos), StretchY(4.0f), StretchY(20.0f), StretchX(100.0f),
                                  CCamera::m_fMouseAccelHorzntl / MAX_HORIZ_MOUSE_ACCEL, StretchX(3.0f));
                if (OptionLoop == CurrentOption && OptionHighlighted)
                {
                    if (CheckHover(0, xbound - StretchX(3.0f), StretchY(y_pos), StretchY(y_pos + 25)))
                        MouseInBounds = MS_SPD_DN_MENU_ITEM;
                    else if (CheckHover(xbound + StretchX(3.0f), StretchX(RsGlobal.screenWidth), StretchY(y_pos),
                                        StretchY(y_pos + 25)))
                    {
                        MouseInBounds = MS_SPD_UP_MENU_ITEM;
                        if (MousePosX < StretchX(500.0f))
                            MouseInBounds = NO_SELECTION;
                    }
                    else
                        MouseInBounds = NO_SELECTION;
                }
                break;
            }

            if (pMainString)
                Y += CFont::GetNumberLines(60.0f, Y, pMainString) * PIXELSPERLINE;

            if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction == MENUOPT_CHANNEL)
                Y += 70.0f;
        }
    }
}

void CMenuManager::PrintRadioStationList()
{
    for (uint8 c = RS_CLASSIC_HIP_HOP; c < RS_OFF; c++)
    {
        if (c != m_PrefsRadioStation)
            FrontEndSprites[c].Draw(StretchX(47 * c - 3), StretchY(300.0f), StretchX(35.0f), StretchY(35.0f),
                                    CRGBA(255, 255, 255, 30));
    }
    if (m_PrefsRadioStation > RS_POLICE_BAND && m_PrefsRadioStation < RS_OFF)
        FrontEndSprites[m_PrefsRadioStation].Draw(StretchX(47 * m_PrefsRadioStation - 15), StretchY(290.0f),
                                                  StretchX(60.0f), StretchY(60.0f), CRGBA(255, 255, 255, 255));
}

void CMenuManager::PrintStats()
{
}

void CMenuManager::PrintMap()
{
}

void CMenuManager::PrintBrief()
{
}

Int32 CMenuManager::DisplaySlider(float ScreenX, float ScreenY, float StartHeight, float EndHeight, float Length,
                                  float Value, int seg_size)
{
    int32 SEGMENTS_IN_SLIDER = 16;
    int32 SLIDER_BAR_WIDTH = seg_size;

    Int32 Segment;
    float BarX;
    float BarHeight;
    CRGBA Colour;

    Int32 xpos_value = 0;
    for (Segment = 0; Segment < SEGMENTS_IN_SLIDER; Segment++)
    {
        BarX = Segment * Length / SEGMENTS_IN_SLIDER + ScreenX;
        BarHeight = (Segment * EndHeight + (SEGMENTS_IN_SLIDER - Segment) * StartHeight) / SEGMENTS_IN_SLIDER;
        if (Segment / (float)SEGMENTS_IN_SLIDER + 1.0f / (SEGMENTS_IN_SLIDER * 2) < Value)
        {
            Colour = CRGBA(172, 203, 241, 255);
            xpos_value = BarX;
        }
        else
            Colour = CRGBA(74, 90, 107, 255);
        CSprite2d::DrawRect(
            CRect(BarX + StretchX(2.0f), (MAX(StartHeight, EndHeight) + ScreenY) - BarHeight + StretchY(2.0f),
                  BarX + SLIDER_BAR_WIDTH + StretchX(2.0f), (MAX(StartHeight, EndHeight) + ScreenY) + StretchY(2.0f)),
            CRGBA(0, 0, 0, 200));
        CSprite2d::DrawRect(CRect(BarX, (MAX(StartHeight, EndHeight) + ScreenY) - BarHeight, BarX + SLIDER_BAR_WIDTH,
                                  (MAX(StartHeight, EndHeight) + ScreenY)),
                            Colour);
    }
    return xpos_value;
}

void CMenuManager::JumpToGenericMessageScreen(int8 NewScreen, const char *HeadingText, const char *ErrorText)
{
    SwitchToNewScreen(NewScreen);
    // the message's OK entry goes back to where the load or save started
    switch (NewScreen)
    {
    case SCR_LOAD_INFO:
        aScreens[CurrentScreen].m_aEntries[1].m_nTargetMenu = SCR_GAME;
        break;
    case SCR_SAVE_INFO:
        aScreens[CurrentScreen].m_aEntries[1].m_nTargetMenu = SCR_SAVEGAMELIST;
        break;
    }
    strncpy(aScreens[CurrentScreen].m_szTitle, HeadingText, 8);
    strncpy(aScreens[CurrentScreen].m_aEntries[0].m_szName, ErrorText, 8);
}

void CMenuManager::ChangeLanguage(int8 newLang)
{
    m_PrefsLanguage = newLang;
    bFrontEnd_ReloadObrTxtGxt = true;
}

void CMenuManager::Process()
{
    InitialiseChangedLanguageSettings(false);
    UserInput();
    ProcessFileActions();
    if (CurrentScreen == SCR_LINK)
    {
        OS_ServiceOpenLink("http://www.rockstarwarehouse.com/");
        CurrentScreen = SCR_MAIN;
    }
}

void CMenuManager::ProcessUserInput(bool8 GoDownMenu, bool8 GoUpMenu, bool8 EnterMenuOption, bool8 GoBackOneMenu,
                                    Int8 LeftRight)
{
    if (CurrentScreen == SCR_QUITTING_TO_OS)
        return;
    if (CheckRedefineControlInput())
        return;

    Int32 old_CurrentOption = CurrentOption;
    if (GetNumberOfMenuOptions() > 1 && GoDownMenu)
    {
        if (CurrentScreen != SCR_MAP)
            CurrentOption++;
        while (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_SKIP)
            CurrentOption++;
        if (CurrentOption > 11 || aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_NONE)
            CurrentOption = aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE ? 1 : 0;
    }

    if (GetNumberOfMenuOptions() > 1 && GoUpMenu)
    {
        Int32 starting_option = aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE ? 1 : 0;
        if (CurrentOption > starting_option)
        {
            do
                CurrentOption--;
            while (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_SKIP);
        }
        else
        {
            while (CurrentOption < 11 &&
                   aScreens[CurrentScreen].m_aEntries[CurrentOption + 1].m_nAction != MENUOPT_NONE)
                CurrentOption++;
            while (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_SKIP)
                CurrentOption--;
        }
    }

    if (EnterMenuOption)
    {
        if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
        {
            m_bJustEnteredOption = true;
            m_EditingControlOptions = true;
            pControlEdit = &m_KeyPressedCode;
            MouseInBounds = NO_SELECTION;
        }
        ProcessMenuOptions(0, &GoBackOneMenu, EnterMenuOption);
    }

    if (LeftRight)
    {
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType == TI_OPTION)
        {
            ProcessMenuOptions(LeftRight, &GoBackOneMenu, false);
            CheckSliderMovement(LeftRight);
        }
    }
}

void CMenuManager::SwitchMenuOnAndOff()
{
}

void CMenuManager::DoSettingsBeforeStartingAGame()
{
}

// StretchX and StretchY read the screen size through a macro: the original puts each read and its test at one location,
// the operand's start (the name is unconfirmed: macros leave nothing in the DWARF; #1106)
#define RS_SCREEN_WIDTH (RsGlobal.screenWidth)
#define RS_SCREEN_HEIGHT (RsGlobal.screenHeight)

float CMenuManager::StretchX(float x)
{
    if (RS_SCREEN_WIDTH == 640)
        return x;
    else
    {
        float new_size = x / DEFAULT_HUD_WIDTH * RS_SCREEN_WIDTH;
        return new_size;
    }
}

float CMenuManager::StretchY(float y)
{
    if (RS_SCREEN_HEIGHT == 448)
        return y;
    else
    {
        float new_size = y / DEFAULT_HUD_HEIGHT * RS_SCREEN_HEIGHT;
        return new_size;
    }
}

void CMenuManager::ProcessMenuOptions(int8 LeftRight, bool8 *GoBackOneMenu, bool8 EnterMenuOption)
{
    bool8 action_done = false;
    int y_pos = aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nY;

    if (DisplayTheMouse)
    {
        if (!CheckHover(0, StretchX(DEFAULT_HUD_WIDTH), StretchY(y_pos), StretchY(y_pos + 25)))
            return;
    }
    if (ProcessPCMenuOptions(LeftRight, EnterMenuOption))
        return;

    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
    case MENUOPT_BACK:
        *GoBackOneMenu = true;
        break;
    case MENUOPT_ONOFF_SUBTITLES:
        m_PrefsShowSubtitles = !m_PrefsShowSubtitles;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_LEGEND:
        m_PrefsShowLegend = !m_PrefsShowLegend;
        break;
    case MENUOPT_ONOFF_WIDESCREEN:
        m_PrefsUseWideScreen = !m_PrefsUseWideScreen;
        SaveSettings();
        break;
    case MENUOPT_HUD_MODE:
        m_PrefsDisplayHud = !m_PrefsDisplayHud;
        SaveSettings();
        break;
    // two empty cases, here (lines 2061-2062 are free) and before case 3 (2098-2105): SimplifyCFG drops them and
    // moves the last cases (70, then 14) into their slots, which gives the original's literal pool order; unconfirmed
    // which values they were (any unhandled ones match)
    case MENUOPT_RADAR_MODE:
        break;
    case MENUOPT_ONOFF_CONTDISPLAY:
        m_DisplayControllerOnFoot = !m_DisplayControllerOnFoot;
        break;
    case MENUOPT_AUTO_RETUNE:
        m_PrefsAutoRetune = !m_PrefsAutoRetune;
        AudioEngine.SetRadioAutoRetuneOnOff(m_PrefsAutoRetune);
        SaveSettings();
        break;
    case MENUOPT_ONOFF_BASS:
        m_PrefsUseBass = !m_PrefsUseBass;
        AudioEngine.SetBassEnhanceOnOff(m_PrefsUseBass);
        SaveSettings();
        break;
    case MENUOPT_CHANNEL:
        ScrollRadioStations(LeftRight);
        break;
    case MENUOPT_LANGUAGE:
        // the store in both arms: no row of its own in the original (the merged store has no location) and the
        // constants load in the original's order, where one before or after the `if` changes one or the other
        // cycles through the first five languages; -99 is no language, so HasLanguageChanged reports a change
        if (LeftRight > 0)
        {
            if (m_PrefsLanguage == LANGUAGE_SPANISH)
                m_PrefsLanguage = LANGUAGE_ENGLISH;
            else
                m_PrefsLanguage++;
            m_previousLanguage = -99;
        }
        else
        {
            if (m_PrefsLanguage == LANGUAGE_ENGLISH)
                m_PrefsLanguage = LANGUAGE_SPANISH;
            else
                m_PrefsLanguage--;
            m_previousLanguage = -99;
        }
        // after the new language: arm64's line table stores it at 2094, just before the call (2095)
        bFrontEnd_ReloadObrTxtGxt = true;
        InitialiseChangedLanguageSettings(false);
        SaveSettings();
        break;
    case MENUOPT_SCAN:
        break;
    case MENUOPT_YES:
    case MENUOPT_NO:
    case MENUOPT_JUMP:
        SwitchToNewScreen(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTargetMenu);
        break;
    case MENUOPT_CHOOSE_MISSIONPACK:
        CurrentSelectedMissionPack = MissionPack[CurrentOption - 2].id;
        SwitchToNewScreen(SCR_LOADMISSION);
        break;
    case MENUOPT_CHOOSE_NEWGAME:
        ProcessMissionPackNewGame();
        break;
    case MENUOPT_SELECTGAMESLOT:
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= TI_SLOT1 &&
            aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= TI_SLOTCP1)
        {
            // the slot list's first entry (option 1) is slot 8, the others slots 0 on from option 2
            gMobileMenu.SelectedSlot = CurrentOption == 1 ? 8 : CurrentOption - 2;
            switch (CurrentScreen)
            {
            case SCR_LOADGAME:
                if (CGenericGameStorage::GetSlot(gMobileMenu.SelectedSlot) != SLOT_FREE &&
                    CGenericGameStorage::GetSlot(gMobileMenu.SelectedSlot) != SLOT_CORRUPTED)
                    SwitchToNewScreen(SCR_SURETOLOAD);
                break;
            case SCR_DELETEGAME:
                if (CGenericGameStorage::GetSlot(gMobileMenu.SelectedSlot) != SLOT_FREE)
                    SwitchToNewScreen(SCR_SURETODELETE);
                break;
            }
        }
        break;
    case MENUOPT_SELECTSAVESLOT:
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= TI_SLOT1 &&
            aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= TI_SLOTCP1)
        {
            gMobileMenu.SelectedSlot = CurrentOption == 1 ? 8 : CurrentOption - 2;
            SwitchToNewScreen(SCR_SAVEGAMEPROCEED);
        }
        break;
    case MENUOPT_LOAD_MISSION:
        CGame::bMissionPackGame = CurrentSelectedMissionPack;
        break;
    case MENUOPT_NEWGAME:
        CGame::bMissionPackGame = 0;
        break;
    case MENUOPT_ONOFF_MARKETING:
        m_PrefsMarketing = !m_PrefsMarketing;
        break;
    }
}

void CMenuManager::CheckSliderMovement(int8 LeftRight)
{
    // SaveSettings in every case: the tail merge joins the copies (line 0 in the original), and each case's register
    // copy for the call counts in its scheduling region (`docs/symptoms/arm64-merged-tail-call-counts-in-the-scheduler.md`)
    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
    case MENUOPT_SLIDER_MUSICVOLUME:
        m_PrefsMusicVolume += LeftRight * 4;
        if (m_PrefsMusicVolume < 0)
            m_PrefsMusicVolume = 0;
        if (m_PrefsMusicVolume > 64)
            m_PrefsMusicVolume = 64;
        AudioEngine.SetMusicMasterVolume(m_PrefsMusicVolume);
        SaveSettings();
        break;
    case MENUOPT_SLIDER_SFXVOLUME:
        m_PrefsSfxVolume += LeftRight * 4;
        if (m_PrefsSfxVolume < 0)
            m_PrefsSfxVolume = 0;
        if (m_PrefsSfxVolume > 64)
            m_PrefsSfxVolume = 64;
        AudioEngine.SetEffectsMasterVolume(m_PrefsSfxVolume);
        SaveSettings();
        break;
    case MENUOPT_SLIDER_LOD:
        m_PrefsLOD += LeftRight > 0 ? 0.0546875f : -0.0546875f;
        if (m_PrefsLOD > 1.75f)
            m_PrefsLOD = 1.75f;
        if (m_PrefsLOD < 0.875f)
            m_PrefsLOD = 0.875f;
        CRenderer::SetLodDistanceScale(m_PrefsLOD);
        SaveSettings();
        break;
    case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
        CCamera::m_fMouseAccelHorzntl += LeftRight * MAX_HORIZ_MOUSE_ACCEL / 15.0f;
        CCamera::m_fMouseAccelHorzntl = MAX(CCamera::m_fMouseAccelHorzntl, MIN_HORIZONTAL_ACCEL);
        CCamera::m_fMouseAccelHorzntl = MIN(CCamera::m_fMouseAccelHorzntl, MAX_HORIZ_MOUSE_ACCEL);
        SaveSettings();
        break;
    }
}

void CMenuManager::SwitchToNewScreen(int8 newCurrentScreen)
{
    if (newCurrentScreen == SCR_SAVEGAMELIST || newCurrentScreen == SCR_MAP)
    {
        if (IsPlayingGame() != true)
            return;
        if (newCurrentScreen == SCR_SAVEGAMELIST && CurrentScreen == SCR_PAUSEMENU)
            SaveGameFromMenu = true;
    }

    PreviousScreen = CurrentScreen;
    DisplayWarningScreenForUnboundControls = REDEFINE_ERROR_UNBOUND_OK;
    ResetHelperText();
    if (CurrentScreen == SCR_DISPLAY)
    {
        m_PrefsAntiAliasingDisp = m_PrefsAntiAliasing;
        m_PrefsResolutionDisp = m_PrefsResolution;
    }

    // the && is at column 23 (with tabs), right after `newCurrentScreen`: the truthiness test comes first. It and
    // the `!newCurrentScreen` below are one compare after CSE, which keeps clang from folding these tests into one
    // switch with the -2/0 ones below
    if (newCurrentScreen && newCurrentScreen != -2)
    {
        CurrentOption = 0;
        CurrentScreen = newCurrentScreen;
    }

    if (newCurrentScreen == -2)
    {
        if (m_MainMenu)
        {
            // case 1 first: its block comes right after the dispatch, so it's compared last (35, 33, then 1, as in the
            // original)
            switch (CurrentScreen)
            {
            case SCR_GAME:
                CurrentOption = 0;
                break;
            case SCR_OPTIONS:
                CurrentOption = 1;
                break;
            case SCR_QUIT:
                CurrentOption = 2;
                break;
            default:
                CurrentOption = aScreens[CurrentScreen].m_nParentOption;
                break;
            }
        }
        else
            CurrentOption = aScreens[CurrentScreen].m_nParentOption;
        CurrentScreen = aScreens[CurrentScreen].m_nParentScreen;
    }
    // the line table has this test at the start of its own line (column 6 with tabs): the original likely had the
    // `else` on the line before. Two separate `if`s keep the -2 path's re-test of newCurrentScreen
    else if (!newCurrentScreen)
    {
        CurrentScreen = aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTargetMenu;
        CurrentOption = 0;
    }

    if (CurrentScreen == SCR_SAVEGAMELIST)
        CurrentOption = 9;

    if (m_MainMenu)
    {
        switch (CurrentScreen)
        {
        case SCR_NEWGAME:
            CGame::bMissionPackGame = 0;
            break;
        case SCR_LOADMISSION:
            CGame::bMissionPackGame = CurrentSelectedMissionPack;
            break;
        case SCR_SURETOLOAD:
            CurrentScreen = SCR_LOAD_WARNING;
            break;
        }
    }
}

bool8 CMenuManager::CheckFrontEndUpInput()
{
    return CPad::GetPad(0)->GetUpArrowJustDown() || CPad::GetPad(0)->DPadUpJustDown();
}

bool8 CMenuManager::CheckFrontEndDownInput()
{
    if (CPad::GetPad(0)->GetDownArrowJustDown() || CPad::GetPad(0)->DPadDownJustDown())
        return true;
    return false;
}

bool8 CMenuManager::CheckFrontEndLeftInput()
{
    return CPad::GetPad(0)->GetLeftArrowJustDown() || CPad::GetPad(0)->DPadLeftJustDown();
}

bool8 CMenuManager::CheckFrontEndRightInput()
{
    return CPad::GetPad(0)->GetRightArrowJustDown() || CPad::GetPad(0)->DPadRightJustDown();
}

void CMenuManager::ScrollRadioStations(Int8 direction)
{
    if (m_PrefsRadioStation && !AudioEngine.IsCutsceneTrackActive())
    {
        m_PrefsRadioStation += direction;
        if (m_PrefsRadioStation < RS_CLASSIC_HIP_HOP)
            m_PrefsRadioStation = RS_OFF;
        if (m_PrefsRadioStation > RS_OFF)
            m_PrefsRadioStation = RS_CLASSIC_HIP_HOP;
        SaveSettings();
    }
}

void CMenuManager::AdditionalOptionInput(bool8 *pGoUpMenu, bool8 *pGoDownMenu)
{
    if (CurrentScreen == SCR_BRIEF)
    {
        if (CheckFrontEndUpInput())
        {
            if (BriefDisplay < 19 && CMessages::PreviousBriefs[BriefDisplay + 1].pMessage)
            {
                BriefDisplay++;
                *pGoUpMenu = true;
            }
        }
        if (CheckFrontEndDownInput())
        {
            if (BriefDisplay > 3)
            {
                BriefDisplay--;
                *pGoDownMenu = true;
            }
        }
    }
}

void CMenuManager::ProcessFileActions()
{
    bool8 action_done = false;

    // each action waits a frame (the Currently* flags), so its warning screen is drawn before the slow work starts
    switch (CurrentScreen)
    {
    case SCR_DELETE_WARNING:
        static bool8 CurrentlyDeleting = false;
        if (!CurrentlyDeleting)
            CurrentlyDeleting = true;
        else
        {
            bool DeleteSuccessFull = false;
            if (PcSaveHelper.DeleteSlot(gMobileMenu.SelectedSlot) == true)
            {
                PcSaveHelper.PopulateSlotInfo();
                SwitchToNewScreen(SCR_DELETE_SUCCESS);
                CurrentOption = 1;
            }
            else
                JumpToGenericMessageScreen(SCR_LOAD_INFO, "FES_DEL", "FES_DEE");
            CurrentlyDeleting = false;
        }
        break;
    case SCR_SAVE_WARNING_SCR:
        static bool8 CurrentlySaving = false;
        if (!CurrentlySaving)
            CurrentlySaving = true;
        else
        {
            Int8 SaveSucessFull = 0;
            bool8 found_pack = true;
            if (CGame::bMissionPackGame)
            {
                CFileMgr::SetDirMyDocuments();
                sprintf(gString, "MPACK//MPACK%d//SCR.SCM", CGame::bMissionPackGame);
                u_native fid = CFileMgr::OpenFile(gString, "rb");
                if (fid)
                {
                    CFileMgr::CloseFile(fid);
                    found_pack = true;
                }
                else
                    found_pack = false;
            }
            if (found_pack || CGame::bMissionPackGame == 0)
            {
                SaveSucessFull = PcSaveHelper.SaveSlot(gMobileMenu.SelectedSlot, SaveGameFromMenu);
                PcSaveHelper.PopulateSlotInfo();
            }
            // the line table's columns (this && at 43, the || at 58) fit NO_ERR_SUCCESS here, not 0
            if (SaveSucessFull == NO_ERR_SUCCESS && (found_pack || CGame::bMissionPackGame == 0))
                SwitchToNewScreen(SCR_SAVE_SUCCESS);
            // The pack test first and `!found_pack` put FES_NIM's aScreens entry first in the literal pool;
            // `found_pack == false && ...` swaps them unless bMissionPackGame is spelt `!= 0`. The original's `&&` is
            // at column 39 (the found_pack test's row; the pack test has line 0), which fits a 23-character left
            // operand better than `found_pack == false` (#702)
            else if (CGame::bMissionPackGame && !found_pack)
                JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", "FES_NIM");
            else
                JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", "FES_CMP");
            CurrentlySaving = false;
        }
        break;
    case SCR_LOAD_WARNING:
        static bool8 CurrentlyLoading = false;
        if (!CurrentlyLoading)
            CurrentlyLoading = true;
        else
        {
            if (CGenericGameStorage::CheckSlotDataValid(gMobileMenu.SelectedSlot, true) == true)
            {
                CGame::bMissionPackGame = 0;
                gMobileMenu.WantsToLoad = true;
            }
            else
                JumpToGenericMessageScreen(SCR_LOAD_INFO, "FET_LG", "FES_LCE");
            CurrentlyLoading = false;
        }
        break;
    }
}

void CMenuManager::SetFrontEndRenderStates()
{
}

void CMenuManager::SetDefaultPreferences(int8 ScreenToDefault)
{
    switch (ScreenToDefault)
    {
    case SCR_AUDIO:
        m_PrefsAudioOutputMode = AE_OUTPUT_MODE_STEREO;
        m_PrefsSfxVolume = 64;
        m_PrefsMusicVolume = 64;
        m_PrefsUseBass = true;
        m_PrefsAutoRetune = true;
        m_PrefsAutoMediaScan = false;
        m_PrefsPlayMode = AE_PLAY_MODE_RADIO;
        AudioEngine.SetMusicMasterVolume(FrontEndMenuManager.m_PrefsMusicVolume);
        AudioEngine.SetEffectsMasterVolume(FrontEndMenuManager.m_PrefsSfxVolume);
        AudioEngine.SetBassEnhanceOnOff(FrontEndMenuManager.m_PrefsUseBass);
        AudioEngine.SetRadioAutoRetuneOnOff(FrontEndMenuManager.m_PrefsAutoRetune);
        break;
    case SCR_DISPLAY:
    case SCR_DISPLAY_ADVANCED:
        g_fx.SetFxQuality(FX_QUALITY_HIGH);
        m_PrefsLOD = 1.25f;
        CRenderer::SetLodDistanceScale(m_PrefsLOD);
        m_PrefsUseWideScreen = false;
        m_PrefsShowLegend = false;
        m_PrefsFrameLimiter = true;
        m_PrefsShowFPS = false;
        m_PrefsDisplayHud = true;
        m_PrefsSavePhotosToGallery = true;
        m_PrefsMipMap = true;
        m_PrefsAntiAliasing = 1;
        m_PrefsAntiAliasingDisp = 1;
        m_PrefsResolutionDisp = m_PrefsResolution;
        m_PrefsShowSubtitles = true;
        m_PrefsMobileEffects = 2;
        break;
    case SCR_CONTROLLER_CONFIG_PC:
        m_ControlMethod = 2;
        MousePointerStateHelper.SetUpAndDownInverted(false);
        CVehicle::m_bEnableMouseSteering = false;
        CVehicle::m_bEnableMouseFlying = false;
        CCamera::m_fMouseAccelHorzntl = 0.0025f;
        m_PrefsJoyLeftXInvert = false;
        m_PrefsJoyLeftYInvert = false;
        m_PrefsJoyRightXInvert = false;
        m_PrefsJoyRightYInvert = false;
        m_PrefsJoyLeftAxisInvert = false;
        m_PrefsJoyRightAxisInvert = false;
        break;
    }
}

bool8 CMenuManager::HasLanguageChanged()
{
    if (m_previousLanguage == m_PrefsLanguage)
        return false;
    m_previousLanguage = m_PrefsLanguage;
    return true;
}

void CMenuManager::ProcessStreaming(bool8 bLoadAllModels)
{
}

uint8 CMenuManager::GetNumberOfMenuOptions()
{
    static int32 oldCurrentScreen = -99;
    static uint8 num_options = 0;

    if (CurrentScreen == SCR_BRIEF || CurrentScreen == SCR_MAP)
        return 2;
    if (oldCurrentScreen == CurrentScreen)
        return num_options;

    num_options = 0;
    for (uint8 c = 0; c < 12; c++)
    {
        if (aScreens[CurrentScreen].m_aEntries[c].m_nAction == MENUOPT_NONE)
            break;
        if (aScreens[CurrentScreen].m_aEntries[c].m_nAction != MENU_SUBTITLE &&
            aScreens[CurrentScreen].m_aEntries[c].m_nAction != MENUOPT_SKIP)
            num_options++;
    }
    oldCurrentScreen = CurrentScreen;
    return num_options;
}

void CMenuManager::DrawWindow(const CRect &Rectangle, char *Header, uint8 FadedAmount, CRGBA colour, uint8 swirls,
                              bool8 background)
{
    float pos;

    if (background)
        CSprite2d::DrawRect(Rectangle, colour);
    if (Header && Header[0])
    {
        CFont::SetWrapx(Rectangle.right);
        CFont::SetColor(CRGBA(225 - FadedAmount, 225 - FadedAmount, 225 - FadedAmount, 255));
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetEdge(2);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetFontStyle(FO_FONT_STYLE_BANK);
        CFont::SetScale(SCALE_HUD_Y(1.4f));
        CFont::SetProportional(true);
        // the DWARF's `pos` (2756); the test is on its own line (2777:17, the bottom's column)
        if (Rectangle.bottom < Rectangle.top)
            pos = Rectangle.bottom;
        else
            pos = Rectangle.top;
        CFont::PrintString(Rectangle.left + SCALE_HUD_X(10.0f), pos + SCALE_HUD_Y(-16.0f), TheText.Get(Header));
    }
}

void CMenuManager::DrawWindowedText(float x, float y, float width, char *Header, char *Body, uint8 align)
{
    CRect TextBox;

    CFont::SetWrapx(x + width - SCALE_HUD_X(10.0f));
    CFont::SetRightJustifyWrap(x - width + SCALE_HUD_X(10.0f));
    CFont::SetCentreSize(width + HUD_MULT_X * 10.0f * -2.0f);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetOrientation(align);
    CFont::SetScale(StretchY(1.0f));
    CFont::GetTextRect(&TextBox, x, y, TheText.Get(Body));
    TextBox.left -= 4.0f;
    TextBox.bottom += StretchY(22.0f);
    CSprite2d::DrawRect(TextBox, CRGBA(0, 0, 0, 190));

    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetEdge(2);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetScale(SCALE_HUD_Y(1.4f));
    CFont::SetWrapx(TextBox.right);
    if (Header && Header[0])
        CFont::PrintString(TextBox.left + SCALE_HUD_X(20.0f), TextBox.top - SCALE_HUD_Y(16.0f), TheText.Get(Header));

    if (Body && Body[0])
    {
        CFont::SetWrapx(x + width - SCALE_HUD_X(10.0f));
        CFont::SetRightJustifyWrap(x - width + SCALE_HUD_X(10.0f));
        CFont::SetCentreSize(width + HUD_MULT_X * 10.0f * -2.0f);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetOrientation(align);
        CFont::SetScale(StretchY(1.0f));
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
        CFont::SetDropShadowPosition(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::PrintString(x, SCALE_HUD_Y(15.0f) + y, TheText.Get(Body));
    }
}

void CMenuManager::MessageScreen(char *pMsg, bool bClearScreen, bool bLoadingScreen)
{
    if (!bLoadingScreen)
    {
        if (!RsCameraBeginUpdate(Scene.camera))
            return;
        if (bClearScreen)
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
    }
    CSprite2d::SetRecipNearClip();
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    DefinedState2d();
    CRect ScreenRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight);  // unused: line 2873 left no code
    CRGBA ScreenColor(255, 255, 255, 255);
    if (bClearScreen)
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
    SmallMessageScreen(pMsg);
    CFont::RenderFontBuffer();
}

void CMenuManager::SmallMessageScreen(const char *pMsg)
{
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetCentreSize(SCALE_HUD_X(430.0f));
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
    CFont::SetDropShadowPosition(0);
    CFont::SetScale(StretchY(1.0f));
    DrawWindow(CRect(StretchX(95.0f), StretchY(125.0f), RsGlobal.screenWidth - StretchX(95.0f),
                     RsGlobal.screenHeight - StretchY(165.0f)),
               NULL, 0, CRGBA(0, 0, 0, 255), SWIRLS_NONE, true);

    Int32 num_lines = CFont::GetNumberLines(StretchX(320.0f), StretchY(135.0f), TheText.Get(pMsg));
    Int32 y_position;
    if (num_lines > 1)
        y_position = StretchY(200.0f) - num_lines * StretchY(9.0f);
    else
        y_position = StretchY(190.0f);

    GxtChar *pMessageString = TheText.Get(pMsg);
    if (!TheText.IsBasicTextLoaded())
    {
        if (strcasecmp("NOCD", pMsg) || strcasecmp("OPENCD", pMsg) || strcasecmp("WRONGCD", pMsg) ||
            strcasecmp("CDERROR", pMsg))
            AsciiToGxtChar(TheText.GetLoadedCDErrorText(), pMessageString);
    }
    CFont::PrintString(StretchX(320.0f), y_position, pMessageString);
}
