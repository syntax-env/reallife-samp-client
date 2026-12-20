// Partial: inline bodies are added as decompiled units need them.
#pragma once

#include "HID.h"
#include "TouchInterface.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/color.h"
#include "../Renderer/sprite2d.h"
#include "../../OSWrapper/OS_BASE/OS/OSSystem.h"
#include <string.h>

class CHoldEffect;
class CWidget;

inline bool IsWideAspect()
{
    return (float)OS_ScreenGetWidth() / (float)OS_ScreenGetHeight() > 1.9f;
}

// the button sizes the config files (Adjustable.cfg, the touch layouts) name, smaller on wide screens (names ours,
// not the original's (unconfirmed))
#define SCALE_WIDE_FACTOR (IsWideAspect() ? 0.85f : 1.0f)
#define SCALE_LARGEST_PHONE (42.0f * SCALE_WIDE_FACTOR)
#define SCALE_LARGEST (36.0f * SCALE_WIDE_FACTOR)
#define SCALE_LARGER (32.0f * SCALE_WIDE_FACTOR)
#define SCALE_LARGE (29.0f * SCALE_WIDE_FACTOR)
#define SCALE_MEDIUM (24.0f * SCALE_WIDE_FACTOR)
#define SCALE_SMALL (17.0f * SCALE_WIDE_FACTOR)
#define SCALE_SMALLER (14.0f * SCALE_WIDE_FACTOR)
#define SCALE_SMALLEST (11.5f * SCALE_WIDE_FACTOR)

struct SDataCell
{
    char m_szLabel[128];
    char m_szText[128];
    int m_nIntegerValue0;
    int m_nIntegerValue1;
    int m_nColor;
    SDataCell()
    {
        m_szLabel[0] = '\0';
        m_szText[0] = '\0';
        m_nIntegerValue0 = 0;
        m_nIntegerValue1 = 0;
        m_nColor = 0;
    }
    SDataCell(const char *pszLabel, const char *pszText, int nIntegerValue0, int nIntegerValue1, int nColor)
    {
        strcpy(m_szLabel, pszLabel ? pszLabel : "");
        strcpy(m_szText, pszText ? pszText : "");
        m_nIntegerValue0 = nIntegerValue0;
        m_nIntegerValue1 = nIntegerValue1;
        m_nColor = nColor;
    }
};

struct WidgetPosition
{
    float m_fOriginX;
    float m_fOriginY;
    float m_fScaleX;
    float m_fScaleY;
    ~WidgetPosition() {}
    WidgetPosition(const WidgetPosition &);
    WidgetPosition()
        : m_fOriginX(0.0f),
          m_fOriginY(0.0f),
          m_fScaleX(10.0f),
          m_fScaleY(10.0f)
    {
    }
    WidgetPosition(float fOriginX, float fOriginY, float fScaleX, float fScaleY)
        : m_fOriginX(fOriginX),
          m_fOriginY(fOriginY),
          m_fScaleX(fScaleX),
          m_fScaleY(fScaleY)
    {
    }
};

// The widget flags, from the DWARF: const unsigned ints at the original's Widget.h:61-74 (line 70, 0x200, isn't in
// the DWARF: nothing uses it).
const unsigned int WIDGET_FLAG_CIRCULAR = 1;
const unsigned int WIDGET_FLAG_PRESERVE_ASPECT = 2;
const unsigned int WIDGET_FLAG_ENABLED_IN_CUTSCENE = 4;
const unsigned int WIDGET_FLAG_INPUT_FALLS_THROUGH = 8;
const unsigned int WIDGET_FLAG_DRAW_AFTER_FADE = 16;
const unsigned int WIDGET_FLAG_ALLOW_EARLY_TOUCH = 32;
const unsigned int WIDGET_FLAG_ALLLOW_SLIDING_TOUCH = 64;
const unsigned int WIDGET_FLAG_PULSATE = 128;
const unsigned int WIDGET_FLAG_NOTIFY_ON_RELEASE = 256;
const unsigned int WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID = 1024;
const unsigned int WIDGET_FLAG_DRAW_HELP_ICON = 2048;
const unsigned int WIDGET_FLAG_640_448_ASPECT = 4096;
const unsigned int WIDGET_FLAG_ALT_INPUT_BACK = 8192;

class CWidget
{
    // CPad reads the hold-effect timers, CTouchInterface the flags and frame counts (friends: the DWARF records none)
    friend class CPad;
    friend class CTouchInterface;

protected:
    HIDMapping m_HIDMapping;
    static float SWIPE_DISTANCE;
    static CWidget *m_pInitialTouchWidget[MAX_TOUCHES];
    static CWidget *m_pReleasedWidget[MAX_TOUCHES];
    static CWidget *m_pSwipedWidget[MAX_TOUCHES];
    static CWidget *m_pPinchZoomWidget;
    static CVector2D m_vecTouchAnchor[MAX_TOUCHES];
    static double m_fTime;
    static double m_fElapsedTime;
    static bool m_bInsidePause;
    CSprite2d m_Sprite;
    float m_fOriginX;
    float m_fOriginY;
    float m_fScaleX;
    float m_fScaleY;
    float m_fFadeRate;
    CRect m_RectScreen;
    float m_fExtraPaddingScale;
    CRect m_RectPaddedScreen;
    float m_fTapHoldTime;
    bool m_bTaphold;
    CRGBA m_Color;
    bool m_bEnabled;
    bool m_bCachedEnabled;
    float m_fTapHistory[10];
    int m_nTouchIndex;
    int m_nFrameCount;
    unsigned int m_nFlags;
    float m_fUserData;
    CHoldEffect *m_pHoldEffect;
    float m_fHoldEffectPeriod;

public:
    CWidget(const char *, const WidgetPosition &, unsigned int, HIDMapping);
    virtual ~CWidget();
    void ClearTapHistory();
    void CreateHoldEffect(const char *pszSprite, bool bSquare, CRGBA Color, bool bExplicitRender);
    void DecrementFrameCount();
    bool AndroidBackEnabled();
    int GetAlpha() { return m_Color.alpha; }
    const bool GetCachedEnabled() { return m_bCachedEnabled; }
    const bool GetEnabled();
    unsigned int GetFlags() { return m_nFlags; }
    CRGBA GetGradientColor(float fLevel, int nAlpha);
    HIDMapping GetHIDMapping() { return m_HIDMapping; }
    CHoldEffect *GetHoldEffect() { return m_pHoldEffect; }
    float GetHoldEffectPeriod() { return m_fHoldEffectPeriod; }
    int GetNumTapsInTime(float fSeconds);
    CRect GetScreenRect() { return m_RectScreen; }
    CSprite2d &GetSprite() { return m_Sprite; }
    const char *GetSpriteTextureName() { return m_Sprite.mpTexture ? m_Sprite.mpTexture->name : NULL; }
    float GetTapHoldTime() { return m_fTapHoldTime; }
    int GetTouchIndex() { return m_nTouchIndex; }
    void ManageAlpha();
    void SetAlpha(int);
    void SetEnabled(bool bEnabled);
    void SetExtraPaddingScale(float fExtraPaddingScale) { m_fExtraPaddingScale = fExtraPaddingScale; }
    void SetFadeRate(float fFadeRate) { m_fFadeRate = fFadeRate; }
    void SetFlags(unsigned int nFlags) { m_nFlags = nFlags; }
    void SetOriginAndScale(float fOriginX, float fOriginY, float fScaleX, float fScaleY)
    {
        m_fOriginX = fOriginX;
        m_fOriginY = fOriginY;
        m_fScaleX = fScaleX;
        m_fScaleY = fScaleY;
    }
    void SetScreenRect(const CRect &Rect);
    void SetTexture(CSprite2d &Sprite, char *pszSprite, bool bForce);
    virtual const char *GetName() = 0;
    virtual bool CoordsAreInsideWidget(const CVector2D &vecCoords, bool bUseExtraPaddingScale);
    virtual void DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha);
    virtual void Draw() {}
    virtual float GetPinchDistance();
    virtual float GetWidgetValue() { return m_fUserData; }
    virtual void GetWidgetValue2(float *pfValue0, float *pfValue1) {}
    virtual bool IsButton() { return false; }
    virtual bool IsDoubleTapped();
    virtual bool IsHeldDown() { return false; }
    virtual bool IsPinchZooming(CVector2D *pVecOut);
    virtual bool IsReleased(CVector2D *pVecOut);
    virtual bool IsRegion() { return false; }
    virtual bool IsSwiped() { return IsSwipedLeft() || IsSwipedRight() || IsSwipedUp() || IsSwipedDown(); }
    virtual bool IsSwipedDown();
    virtual bool IsSwipedLeft();
    virtual bool IsSwipedRight();
    virtual bool IsSwipedUp();
    virtual bool IsTouched(CVector2D *pVecOut);
    virtual void OnInitialTouch();
    virtual void OnPinchZoomStart() {}
    virtual void OnReleasedTouch() {}
    virtual void OnSwipeTouch() {}
    virtual void Pulsate() {}
    virtual void SetEquippedItem(int nValue) {}
    virtual void SetSliderRange(float fValue0, float fValue1) {}
    virtual void SetWidgetValue(float fValue) { m_fUserData = fValue; }
    virtual void SetWidgetValue2(float fValue0, float fValue1) {}
    virtual void SetWidgetValue3(float fValue0, float fValue1, float fValue2) {}
    virtual void SetWidgetInfo(char *pszText, float fValue, bool bTitle, bool bPercentage, bool bTime, bool bNumber,
                               int nColor)
    {
    }
    virtual void SetWidgetInfo2(int nValue0, int nValue1, int nValue2, int nValue3, char *pszText0, char *pszText1) {}
    virtual void Update();
    virtual void Visualize();
    static void DrawTitleSafeArea();
    static double GetElapsedTime() { return m_fElapsedTime; }
    static CWidget *GetInitialTouchWidget(int nTouchIndex) { return m_pInitialTouchWidget[nTouchIndex]; }
    static unsigned int GetScreenWidth();
    static CVector2D GetTouchAnchor(int nTouchIndex) { return m_vecTouchAnchor[nTouchIndex]; }
    static bool IsInsideRect(CVector2D vecTouch, CRect RectBox);
    static bool IsInsideCircle(CVector2D vecTouch, CRect RectBox);
    static void SetInitialTouchWidget(int nTouchIndex, CWidget *pInitialTouchWidget);
    static void SetPinchZoomWidget(CWidget *pPinchZoomWidget);
    static void SetReleasedWidget(int nTouchIndex, CWidget *pReleasedWidget);
    static void SetScissor(CRect &rectScissor);
    static void SetSwipedWidget(int nTouchIndex, CWidget *pSwipedWidget);
    static void SetTextureStatic(CSprite2d &Sprite, char *pszSprite);
    static void SetTouchAnchor(int nTouchIndex, const CVector2D &vecTouchAnchor)
    {
        m_vecTouchAnchor[nTouchIndex] = vecTouchAnchor;
    }
    static void UpdateTiming();
};
