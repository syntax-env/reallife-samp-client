// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Core/fileMgr.h"
#include "../Maths/Vector2D.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBArray.h"
#include "../../OSWrapper/OS_BASE/OS/OSPointer.h"
#include "../../RWMBR/SDK/src/batextur.h"

class CRGBA;
class MenuScreen;

enum TextAlign
{
    TA_Left,
    TA_Center,
    TA_Right,
};

class MenuScreen
{
    RwTexture *arrowTex;

protected:
    float opacity;
    bool hasBack;

    MenuScreen(bool);
    virtual ~MenuScreen();
    float GetOpacity() const { return opacity; }
    virtual void Update(float deltaTime);
    virtual void Render(int stackPos) = 0;
    virtual void GainedFocus() {}
    static void PushScreen(MenuScreen *toPush, bool immediate);
    static void PopScreen(bool immediate);

public:
    virtual void SetPreviousScreen(MenuScreen *previous) {}
    virtual bool IsFlowScreen() { return false; }
    virtual bool IsPauseScreen() { return false; }
    virtual bool IsSaveLoadDeleteScreen() { return false; }
    void DrawQuad(CVector2D ul, CVector2D lr, CRGBA *col);
    void DrawQuad(CVector2D ul, CVector2D lr, CRGBA col);
    void DrawQuad(CVector2D *coords, CRGBA *col);
    void DrawSprite(RwTexture *texture, CVector2D *coords, CVector2D *uvs, CRGBA *col, bool ignoreOpacity);
    void DrawSprite(RwTexture *texture, CRGBA col, CVector2D ul, CVector2D lr, CVector2D uv1, CVector2D uv2);
    void DrawSprite(RwTexture *texture, CRGBA col, CVector2D ul, CVector2D lr, bool ignoreOpacity);
    bool DoesTextWrap(GxtChar *text, int style, CVector2D bounds);
    CVector2D DrawTextDirect(GxtChar *text, TextAlign alignment, int style, CRGBA color, bool shadow,
                             CVector2D position, CVector2D bounds, bool wrap, int *pnLines);
    CVector2D DrawText(const char *tag, TextAlign alignment, int style, CRGBA color, bool shadow, CVector2D position,
                       CVector2D bounds, bool wrap);
    CVector2D DrawText(GxtChar *pString, TextAlign alignment, int style, CRGBA color, bool shadow, CVector2D position,
                       CVector2D bounds, bool wrap);
    void DrawSlider(CVector2D ul, CVector2D lr, float percent, bool nub, uint8 alpha, bool isStat);
    virtual void OnBack();
    virtual void DrawBack(bool showAcceptButton);
    virtual bool IsFlow() { return false; }

    friend class MobileMenu;
};

class MobileMenu
{
    CVector2D bgUVSize;
    CVector2D bgTargetCoords;
    CVector2D bgCurCoords;
    CVector2D bgStartCoords;

protected:
    OSArray<MenuScreen *> screenStack;
    MenuScreen *pendingScreen;
    RwTexture *bgTex;
    RwTexture *sliderEmpty;
    RwTexture *sliderFull;
    RwTexture *sliderNub;
    RwTexture *controlsBack;
    RwTexture *controlsBack2;

    // MobileMenu.cpp's screens use the screen stack and the textures (how the original let them is unconfirmed)
    friend class MenuScreen;
    friend class SelectScreen;
    friend class CharSelectScreen;
    friend class ConfirmationScreen;
    friend class YesNoScreen;
    friend class CloudWaitScreen;
    friend class KeyboardControlsScreen;
    friend class AudioScreen;
    friend class SaveSelectScreen;
    friend class SaveScreen;
    friend class LoadScreen;
    friend class DeleteScreen;
    friend class DownloadScreen;
    friend class BriefScreen;
    friend class StatsScreen;
    friend class FlowScreen;
    friend class SettingsScreen;
    friend class StartGameScreen;
    friend class MainMenuScreen;

public:
    int32 waypoint_blip;
    bool8 m_WantsToRestartGame;
    bool WantsToLoad;
    int SelectedSlot;
    bool CurrentGameNotResumable;
    bool InitializedForSignOut;
    float NEW_MAP_SCALE;
    float MAP_OFFSET_X;
    float MAP_OFFSET_Y;
    float MAP_AREA_X;
    float MAP_AREA_Y;
    bool DisplayingMap;
    bool isMapMode;
    bool pointerMode;
    bool isMouse;
    CVector2D pointerCoords[4];
    OSPointerState pointerState[4];
    unsigned int pointerPress[4];


private:
    CVector2D GetRandomBGCoords();
    CVector2D CalcBGUVSize();
    void ClampBGCoords(CVector2D &toClamp);

protected:
    void AddScreen(MenuScreen *toAdd, bool immediate);
    void RemoveTopScreen(bool immediate, bool dontExit);
    static void PrepareToRender();
    void ProcessPending();

public:
    MobileMenu();
    void Initialize();
    void InitForTitle();
    void InitForDownload();
    void InitForSignedOut();
    void InitForPause();
#ifdef SAMP_BUILD
    void InitForPauseMap();
    void InitForClassicPause();
    void InitForAdjustableHUD();
#endif
    void InitForSave();
    void InitForRetry();
    void InitForNag();
    void LoadFailed();
    void SaveFailed();
    void Render();
    void Update();
    void Unload();
    void Load();
    void UpdateDownload(int percent, bool done);
    void Exit();
    float GetOpacity() { return screenStack.Last()->opacity; }
    bool IsActive() { return screenStack.n() != 0 || pendingScreen != NULL; }
    bool IsPauseScreenActive();
    bool IsMainMenuScreen();
    bool IsSaveLoadDeleteScreen();
    void PopAllScreens();
    void InitGameVars();
    static void DrawQuad(CVector2D ul, CVector2D lr, CRGBA *col);
    static void DrawQuad(CVector2D *coords, CRGBA *col);
    static void DrawSprite(RwTexture *texture, CVector2D *coords, CVector2D *uvs, CRGBA *col);
    static void DrawSprite(RwTexture *texture, CRGBA col, CVector2D ul, CVector2D lr, CVector2D uv1, CVector2D uv2);
    static void DrawSprite(RwTexture *texture, CRGBA col, CVector2D ul, CVector2D lr);
};

// defined in MobileMenu.cpp
extern "C" MobileMenu gMobileMenu;

template <typename T>
inline void Menu_ReadSetting(u_native handle, T *dest, int32 count)
{
    CFileMgr::ReadNoEndian(handle, dest, count);
}

template <typename T>
inline void Menu_WriteSetting(u_native handle, T *value, int32 count)
{
    CFileMgr::Write(handle, (char *)value, sizeof(T) * count);
}

// defined in MobileMenu.cpp; that this header declares it is unconfirmed
bool IsCloudSlot(int slotNum);
