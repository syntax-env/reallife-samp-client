#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Renderer/sprite2d.h"

// defined in streaming.cpp
extern "C" bool bLoadingScene;
// defined in Main.cpp
void Pump_SwapBuffers();

class CLoadingScreen
{
    static volatile bool m_bActive;
    static volatile bool m_bWantToPause;
    static volatile bool m_bPaused;
    static volatile bool m_bForceShutdown;
    static CSprite2d m_aSplashes[2];
    static int32 m_currDisplayedSplash;
    static bool m_bFading;
    static bool m_bLegalScreen;
    static bool m_bFadeInNextSplashFromBlack;
    static bool m_bFadeOutCurrSplashToBlack;
    static uint8 m_FadeAlpha;
    static float m_StartFadeTime;
    static float m_ClockTimeOnPause;
    static float m_PauseTime;
    static float m_PercentLoaded;
    static float m_TimeStartedLoading;
    static float m_TimeBarAppeared;
    static GxtChar m_LoadingGxtMsg1[80];
    static GxtChar m_LoadingGxtMsg2[80];
    static char m_PopUpMessage[10];
    static volatile bool m_bSignalDelete;
    static bool m_bReadyToDelete;
    static int m_numChunksLoaded;
    static int m_nChunksToLoad;
    static int m_chunkBarAppeared;
    static float m_timeSinceLastScreen;
public:
    static void LoadSplashes(bool8 use_splash_id, uint8 id);
    static bool IsActive() { return m_bActive; }
    static bool IsPaused();
    static void Init(bool bLegalScreen, bool dont_reload);
    static void Shutdown(bool bForce);
    static bool Paused();
    static void Pause();
    static void Continue();
    static void SetLoadingBarMsg(const char *pMsg, const char *pMsg2);
    static void DisplayMessage(const char *pMsg);
    static void DisplayNextSplash();
    static void RenderSplash();
    static void NewChunkLoaded();
    static void Pump()
    {
#ifdef GTASA_WINDOWS
        if (m_bActive)
        {
            float now = GetClockTime(true);
            if (now - m_timeSinceLastScreen >= 0.033f)
            {
                m_timeSinceLastScreen = now;
                DisplayPCScreen();
            }
        }
#else
        if (m_bActive)
            DisplayPCScreen();
        else if (bLoadingScene)
            Pump_SwapBuffers();
#endif
    }
    static void SetChunksToLoad(int num, bool AddTo);
    static void DoPCTitleFadeIn();
    static void DoPCTitleFadeOut();
    static void DoPCScreenChange(Bool bLastOne, Bool change);
private:
    static void DisplayPCScreen();
    static void RenderLoadingBar();
    static void Update();
    static void StartFading();
    static float GetClockTime(bool bRealTime);
};
