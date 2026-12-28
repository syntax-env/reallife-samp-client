#include "loadingscreen.h"
#include "Frontend.h"
#include "hud_colour.h"
#include "Widget.h"
#include "../Audio/AudioEngine.h"
#include "../Core/fileMgr.h"
#include "../Core/General.h"
#include "../Renderer/font.h"
#include "../RwStuff/setup.h"
#include "../RwStuff/TxdStore.h"
#include "../skeleton/skeleton.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"

#include <stdio.h>
#include <string.h>
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
static bool g_usingCustomLoadingSplash = false;
#endif

void DefinedState2d();
void emu_GammaSet(unsigned char enabled);
void emu_DropAltRenderTarget();

volatile bool CLoadingScreen::m_bActive;
volatile bool CLoadingScreen::m_bWantToPause;
volatile bool CLoadingScreen::m_bPaused;
volatile bool CLoadingScreen::m_bForceShutdown;
CSprite2d CLoadingScreen::m_aSplashes[2];
int32 CLoadingScreen::m_currDisplayedSplash = -1;
bool CLoadingScreen::m_bFading;
bool CLoadingScreen::m_bLegalScreen;
bool CLoadingScreen::m_bFadeInNextSplashFromBlack;
bool CLoadingScreen::m_bFadeOutCurrSplashToBlack;
uint8 CLoadingScreen::m_FadeAlpha;
float CLoadingScreen::m_StartFadeTime;
float CLoadingScreen::m_ClockTimeOnPause;
float CLoadingScreen::m_PauseTime;
float CLoadingScreen::m_PercentLoaded;
float CLoadingScreen::m_TimeStartedLoading;
float CLoadingScreen::m_TimeBarAppeared;
GxtChar CLoadingScreen::m_LoadingGxtMsg1[80];
GxtChar CLoadingScreen::m_LoadingGxtMsg2[80];
char CLoadingScreen::m_PopUpMessage[10];
volatile bool CLoadingScreen::m_bSignalDelete;
bool CLoadingScreen::m_bReadyToDelete;
int CLoadingScreen::m_numChunksLoaded = -1;
int CLoadingScreen::m_nChunksToLoad = 140;
int CLoadingScreen::m_chunkBarAppeared = -1;
float CLoadingScreen::m_timeSinceLastScreen;

void CLoadingScreen::Init(bool bLegalScreen, bool dont_reload)
{
    if (m_bActive)
        return;

    if (!dont_reload)
        LoadSplashes(false, 0);

    m_currDisplayedSplash = -1;
    m_timeSinceLastScreen = GetClockTime(true);

    m_bActive = true;
}

void CLoadingScreen::Shutdown(bool bForce)
{
    m_bActive = false;
#ifdef SAMP_BUILD
    g_usingCustomLoadingSplash = false;
#endif

    for (int32 i = 0; i < 2; i++)
    {
        if (m_aSplashes[i].mpTexture)
            m_aSplashes[i].Delete();
    }

    Int32 txdId = CTxdStore::FindTxdSlot("loadscs");
    if (txdId != -1)
    {
        CTxdStore::RemoveTxd(txdId);
        CTxdStore::RemoveTxdSlot(txdId);
    }
}

void CLoadingScreen::Pause()
{
}

void CLoadingScreen::Continue()
{
    if (!m_bActive)
        return;

    m_bWantToPause = false;

    if (m_bPaused)
    {
        m_bPaused = false;
        m_PauseTime += GetClockTime(true) - m_ClockTimeOnPause;
    }
}

void CLoadingScreen::NewChunkLoaded()
{
    if (!m_bActive)
        return;

    m_numChunksLoaded++;

    m_chunkBarAppeared = 1;

    int TotalChunckCount = 139;  // DWARF: const 139, unused

    m_PercentLoaded = (m_numChunksLoaded - 1) * 99.999f / m_nChunksToLoad;

#ifdef GTASA_WINDOWS
    {
        float now = GetClockTime(true);
        if (now - m_timeSinceLastScreen >= 0.033f || m_numChunksLoaded <= 1)
        {
            m_timeSinceLastScreen = now;
            DisplayPCScreen();
        }
    }
#else
    DisplayPCScreen();
#endif
}

void CLoadingScreen::RenderSplash()
{
    CSprite2d::InitPerFrame();

    CRect ScreenRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight);

    if (!m_currDisplayedSplash || !m_aSplashes[1].mpTexture)
    {
        LoadSplashes(false, 0);
        m_currDisplayedSplash = 1;
    }

    CRGBA ScreenColorBlack(0, 0, 0, 255);
    CSprite2d::DrawRect(ScreenRect, ScreenColorBlack);

    // The loading screens are 4:3. On a screen from 4:3 to 17:9 the picture fills the width and is cropped
    // vertically, each screen at its own height (cropPercent: 0 keeps its top edge, 1 its bottom, 0.5 its middle);
    // on any other screen (and for the title splash) it's drawn whole, centred, at the screen's height.
#ifdef SAMP_BUILD
    if (g_usingCustomLoadingSplash)
    {
        // Full-screen 16:9 cover fit (zero black bars, zero stretching on any aspect ratio)
        const float sw = (float)RsGlobal.screenWidth;
        const float sh = (float)RsGlobal.screenHeight;
        const float imgAspect = 16.0f / 9.0f;
        const float screenAspect = (sh > 0.0f) ? (sw / sh) : imgAspect;
        if (screenAspect >= imgAspect)
        {
            float drawH = sw / imgAspect;
            float padY = (sh - drawH) * 0.5f;
            ScreenRect.left = 0.0f;
            ScreenRect.right = sw;
            ScreenRect.bottom = padY;
            ScreenRect.top = sh - padY;
        }
        else
        {
            float drawW = sh * imgAspect;
            float padX = (sw - drawW) * 0.5f;
            ScreenRect.left = padX;
            ScreenRect.right = sw - padX;
            ScreenRect.bottom = 0.0f;
            ScreenRect.top = sh;
        }
    }
    else
#endif
    if (!m_currDisplayedSplash || SCREEN_WIDTH / RsGlobal.screenHeight < 4.0f / 3.0f ||
        SCREEN_WIDTH / RsGlobal.screenHeight > 17.0f / 9.0f)
    {
        float width = ScreenRect.Height() * 2.0f / 3.0f;
        ScreenRect.left = RsGlobal.screenWidth * 0.5f - width;
        ScreenRect.right = RsGlobal.screenWidth * 0.5f + width;
    }
    else
    {
        int screenNum = -1;
        sscanf(m_aSplashes[m_currDisplayedSplash].mpTexture->name, "mobilesc%d", &screenNum);

        float cropPercent = 0.5f;
        switch (screenNum)
        {
        case 0:
        case 1:
        case 2:
            cropPercent = 0.0f;
            break;
        case 3:
        case 4:
            cropPercent = 0.5f;
            break;
        case 5:
            cropPercent = 1.0f;
            break;
        }

        float imageHeight = ScreenRect.Width() * 3.0f / 4.0f;
        float screenHeight = ScreenRect.Height();
        ScreenRect.bottom = cropPercent * (screenHeight - imageHeight);
        ScreenRect.top = screenHeight + (cropPercent - 1.0f) * (screenHeight - imageHeight);
    }

    CRGBA ScreenColor(255, 255, 255, 255);

    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    emu_GammaSet(false);

    if (!m_bReadyToDelete)
        m_aSplashes[m_currDisplayedSplash].Draw(ScreenRect, ScreenColor);
}

void CLoadingScreen::DoPCTitleFadeIn()
{
    UInt32 i;

    m_bFadeInNextSplashFromBlack = true;
    m_currDisplayedSplash = 0;
    m_bFading = true;

    for (i = 0; i < 50; i++)
    {
        m_FadeAlpha = i * 5.0f;
    #ifndef GTASA_WINDOWS
    DisplayPCScreen();
#endif
    }

    m_FadeAlpha = 255;
#ifndef GTASA_WINDOWS
    DisplayPCScreen();
#endif

    m_bFading = false;
}

void CLoadingScreen::DoPCTitleFadeOut()
{
    UInt32 i;

    m_bFadeInNextSplashFromBlack = true;
    m_currDisplayedSplash = 0;
    m_bFading = true;

    for (i = 0; i < 200; i++)
    {
        m_FadeAlpha = 255;
    #ifndef GTASA_WINDOWS
    DisplayPCScreen();
#endif
    }

    for (i = 50; i > 0; i--)
    {
        m_FadeAlpha = i * 5.0f;
    #ifndef GTASA_WINDOWS
    DisplayPCScreen();
#endif
    }

    m_bFadeInNextSplashFromBlack = true;
}

void CLoadingScreen::SetChunksToLoad(int num, bool AddTo)
{
    m_nChunksToLoad = AddTo ? num + 140 : num;
}

void CLoadingScreen::DoPCScreenChange(Bool bLastOne, Bool change)
{
    UInt32 i;

    m_bFading = true;
    m_bActive = true;

    m_PercentLoaded = 0.0f;
    if (!bLastOne)
        m_numChunksLoaded = -1;
    m_nChunksToLoad = 140;

    if (bLastOne)
        m_bFadeOutCurrSplashToBlack = true;
    else if (change)
    {
        if (m_currDisplayedSplash + 1 < 2)
            m_currDisplayedSplash++;
    }

    m_FadeAlpha = 255;
    m_timeSinceLastScreen = GetClockTime(true);
    DisplayPCScreen();

    m_bFadeInNextSplashFromBlack = false;
    m_bFading = false;

    if (bLastOne)
        Shutdown(false);
}

void CLoadingScreen::DisplayPCScreen()
{
    if (RwCameraBeginUpdate(Scene.camera))
    {
        DefinedState2d();

        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

        emu_DropAltRenderTarget();
        RenderSplash();

        if (m_currDisplayedSplash > 0 && (m_currDisplayedSplash != 1 || !m_bFading))
            RenderLoadingBar();

        RwCameraEndUpdate(Scene.camera);
        RsCameraShowRaster(Scene.camera);
    }
}

void CLoadingScreen::RenderLoadingBar()
{
#ifdef SAMP_BUILD
    if (!m_bLegalScreen && m_PercentLoaded >= 0.0f && m_PercentLoaded <= 100.0f)
    {
        const float sw = (float)RsGlobal.screenWidth;
        const float sh = (float)RsGlobal.screenHeight;
        const float marginX = sw * 0.04f;
        float barH = sh * 0.0055f;
        if (barH < 4.0f) barH = 4.0f;
        if (barH > 8.0f) barH = 8.0f;
        const float barBottom = sh - sh * 0.032f;
        const float barTop = barBottom - barH;
        const float barW = sw - marginX * 2.0f;
        float pct = m_PercentLoaded * 0.01f;
        if (pct < 0.0f) pct = 0.0f;
        if (pct > 1.0f) pct = 1.0f;

        CSprite2d::DrawRect(CRect(marginX, barTop, marginX + barW, barBottom), CRGBA(0, 0, 0, 120));
        if (pct > 0.001f)
            CSprite2d::DrawRect(CRect(marginX, barTop, marginX + barW * pct, barBottom), CRGBA(255, 255, 255, 245));

        if (m_TimeBarAppeared == 0.0f)
            m_TimeBarAppeared = GetClockTime(false);
    }
    return;
#endif

    CRGBA BarColor;

    BarColor.red = HudColour.GetRGBA(HUD_COLOUR_WHITE).red;
    BarColor.green = HudColour.GetRGBA(HUD_COLOUR_WHITE).green;
    BarColor.blue = HudColour.GetRGBA(HUD_COLOUR_WHITE).blue;
    BarColor.alpha = 255;

    float barXPos = RsGlobal.screenWidth * 0.0f + SCALE_HUD_Y(10.0f);
    float barYPos = RsGlobal.screenHeight - RsGlobal.screenHeight * 0.0f - SCALE_HUD_Y(14.0f);
    int32 barWidth = SCALE_HUD_X(DEFAULT_HUD_WIDTH) - barXPos * 2.0f;
    int32 barHeight = SCALE_HUD_Y(10.0f);

    CWidget::DrawTitleSafeArea();

    if (!m_bLegalScreen && m_PercentLoaded >= 0.0f && m_PercentLoaded <= 100.0f)
    {
        CSprite2d::DrawBarChart(barXPos, barYPos, barWidth, barHeight, m_PercentLoaded, 0, false, true, BarColor,
                                CRGBA(0, 0, 0, 0));

        if (m_TimeBarAppeared == 0.0f)
            m_TimeBarAppeared = GetClockTime(false);
    }
}

void CLoadingScreen::LoadSplashes(bool8 use_splash_id, uint8 id)
{
#ifdef SAMP_BUILD
    if (!use_splash_id)
    {
        if (RwTexture *pCustom = (RwTexture *)SampHook_GetLoadingScreenTexture())
        {
            m_aSplashes[0].SetTexture(nullptr);
            m_aSplashes[1].Delete();
            m_aSplashes[1].mpTexture = pCustom;
            g_usingCustomLoadingSplash = true;
            return;
        }
        g_usingCustomLoadingSplash = false;
    }
#endif

    uint8 splashOrder[7];
    uint8 choices[7];
    int32 i, j;
    int32 sizeOfChoicesArray;
    int32 choice;
    char texName[20];
    int32 txdId;

    CFileMgr::SetDir("MODELS\\TXD\\");

    txdId = CTxdStore::AddTxdSlot("loadscs", "txd", false);
    CTxdStore::LoadTxd(txdId, "loadscs.txd");

    CTxdStore::AddRef(txdId);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(txdId, nullptr);

    // a random order of the seven loading screens (the first stays first); only splashOrder[1] is used
    for (i = 0; i < 7; i++)
        choices[i] = i;
    sizeOfChoicesArray = 7;

    TextureDatabaseRuntime *menuDB = TextureDatabaseRuntime::GetDatabase("menu");
    TextureDatabaseRuntime::Register(menuDB);

    for (i = 0; i < 7; i++)
    {
        if (i == 0)
            choice = 0;
        else
            choice = CGeneral::GetRandomNumberInRange(0, sizeOfChoicesArray);

        splashOrder[i] = choices[choice];
        for (j = choice; j < sizeOfChoicesArray - 1; j++)
            choices[j] = choices[j + 1];
        sizeOfChoicesArray--;
    }

    splashOrder[6] = choices[0];

    // the PC's logo splashes: the name is chosen but no texture is set from it
    if (use_splash_id)
    {
        if (id == 1)
            strcpy(texName, "nvidia");
        else
            strcpy(texName, "eax");
    }
    else
    {
        // splash 0 is the title screen's (empty here), splash 1 the loading screen
        m_aSplashes[0].SetTexture(nullptr);

        sprintf(texName, "mobilesc%d", splashOrder[1]);

        m_aSplashes[1].SetTexture(texName);
    }

    CTxdStore::PopCurrentTxd();

    TextureDatabaseRuntime::Unregister(menuDB);

    CFileMgr::SetDir("");
}

void CLoadingScreen::DisplayNextSplash()
{
    if (m_currDisplayedSplash == 1 || m_bFading)
        return;

    m_FadeAlpha = 255;
    if (RwCameraBeginUpdate(Scene.camera))
    {
        DefinedState2d();
        RenderSplash();
        RenderLoadingBar();
        RwCameraEndUpdate(Scene.camera);
        RsCameraShowRaster(Scene.camera);
    }

    m_currDisplayedSplash++;
}

void CLoadingScreen::DisplayMessage(const char *pMsg)
{
    strcpy(m_PopUpMessage, pMsg);
}

void CLoadingScreen::SetLoadingBarMsg(const char *pMsg, const char *pMsg2)
{
    if (pMsg)
        AsciiToGxtChar(pMsg, m_LoadingGxtMsg1);
    else
        m_LoadingGxtMsg1[0] = 0;

    if (pMsg2)
        AsciiToGxtChar(pMsg2, m_LoadingGxtMsg2);
    else
        m_LoadingGxtMsg2[0] = 0;
}

void CLoadingScreen::Update()
{
    float fLoadingTuneFadeVolume;

    if (m_TimeBarAppeared > 0.0f)
    {
        float clockTime = GetClockTime(false);
        m_PercentLoaded =
            (clockTime - m_TimeBarAppeared) * 100.0f / (36.0f - (m_TimeBarAppeared - m_TimeStartedLoading));
        m_PercentLoaded = MIN(m_PercentLoaded, 100.0f);
    }

    if (!m_bReadyToDelete)
    {
        if (m_bLegalScreen)
        {
            if (GetClockTime(false) - m_TimeStartedLoading > 5.5f)
                DisplayNextSplash();
        }

        if (m_bSignalDelete && !m_bFading && m_PercentLoaded >= 100.0f)
        {
            m_bReadyToDelete = true;
            m_bFadeOutCurrSplashToBlack = true;
            StartFading();
        }
    }

    if (m_bFading)
    {
        float timePassed = GetClockTime(false) - m_StartFadeTime;
        float fadeTime = 2.0f;
        if (m_currDisplayedSplash >= 0 && (m_bLegalScreen || m_bFadeInNextSplashFromBlack))
            fadeTime = 0.6f;

        if (timePassed > fadeTime)
        {
            m_bFading = false;
            m_FadeAlpha = 255;

            if (m_bLegalScreen && m_bFadeOutCurrSplashToBlack)
            {
                m_bFadeOutCurrSplashToBlack = false;
                m_bFadeInNextSplashFromBlack = true;
                m_bLegalScreen = false;
                DisplayNextSplash();
            }
            else
            {
                m_bFadeInNextSplashFromBlack = false;
                m_bFadeOutCurrSplashToBlack = false;
            }
        }
        else
        {
            m_FadeAlpha = timePassed / fadeTime * 255.0f;
        }
    }
    else
    {
        m_FadeAlpha = 255;
    }

    if (!m_bLegalScreen)
    {
        if (m_bFadeInNextSplashFromBlack)
            fLoadingTuneFadeVolume = m_FadeAlpha / 255.0f;
        else if (m_bFadeOutCurrSplashToBlack)
            fLoadingTuneFadeVolume = (255.0f - m_FadeAlpha) / 255.0f;
        else
            fLoadingTuneFadeVolume = 1.0f;

        AudioEngine.ServiceLoadingTune(fLoadingTuneFadeVolume);
    }
}

void CLoadingScreen::StartFading()
{
    m_bFading = true;
    m_FadeAlpha = 0;
    m_StartFadeTime = GetClockTime(false);
}

float CLoadingScreen::GetClockTime(bool bRealTime)
{
    // clang-format off
    float time = (RsTimer()/1000.0f);
    // clang-format on

    if (!bRealTime)
        time = time - m_PauseTime;

    return time;
}
