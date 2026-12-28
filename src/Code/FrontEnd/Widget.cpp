#include "Widget.h"
#include "Frontend.h"
#include "HoldEffect.h"
#include "HID.h"
#include "TouchInterface.h"
#include "WidgetHelpText.h"
#include "../Renderer/font.h"
#include "../skeleton/skeleton.h"
#include "../../OSWrapper/OS_BASE/OS/OSKeyboard.h"
#include "../../OSWrapper/OS_BASE/OS/OSPointer.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"
#include "../../RWMBR/SDK/rq/RenderQueue.h"
#include <string.h>
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif

// name ours, not the original's (unconfirmed)
#define WIDGET_TAP_SLOP 10.0f  // a touch that strays no further than this from its anchor is still a tap

// defined elsewhere in the game (no header of theirs is known)
extern "C" int skipFrame;
OSPointerState LIB_KeyboardState(OSKeyboardKey key);
unsigned int OS_ScreenGetWidth();
void CorrectAspect(float &x, float &y, float &width, float &height);

#define RQ_QUEUE4(cmd, a, b, c, d) \
    renderQueue->QueueCommand(cmd); \
    { \
        const auto send = a; \
        renderQueue->QueueData(&send, sizeof(send)); \
    } \
    { \
        const auto send = b; \
        renderQueue->QueueData(&send, sizeof(send)); \
    } \
    { \
        const auto send = c; \
        renderQueue->QueueData(&send, sizeof(send)); \
    } \
    { \
        const auto send = d; \
        renderQueue->QueueData(&send, sizeof(send)); \
    } \
    renderQueue->ApplyQueued();

double CWidget::m_fTime;
double CWidget::m_fElapsedTime;
bool CWidget::m_bInsidePause;
CWidget *CWidget::m_pInitialTouchWidget[MAX_TOUCHES];
CWidget *CWidget::m_pReleasedWidget[MAX_TOUCHES];
CWidget *CWidget::m_pSwipedWidget[MAX_TOUCHES];
CWidget *CWidget::m_pPinchZoomWidget;
CVector2D CWidget::m_vecTouchAnchor[MAX_TOUCHES] = {CVector2D(0.0f, 0.0f)};
float CWidget::SWIPE_DISTANCE = RsGlobal.screenWidth * 0.015f;

CWidget::CWidget(const char *pszSprite, const WidgetPosition &WidgetPos, unsigned int nFlags, HIDMapping Mapping)
    : m_HIDMapping(Mapping),
      m_fOriginX(WidgetPos.m_fOriginX),
      m_fOriginY(WidgetPos.m_fOriginY),
      m_fScaleX(WidgetPos.m_fScaleX),
      m_fScaleY(WidgetPos.m_fScaleY),
      m_fFadeRate(768.0f),
      m_fExtraPaddingScale(1.0f),
      m_fTapHoldTime(0.0f),
      m_bTaphold(true),
      m_Color(255, 255, 255, 0),
      m_bEnabled(false),
      m_bCachedEnabled(false),
      m_nTouchIndex(0),
      m_nFrameCount(0),
      m_nFlags(nFlags),
      m_fUserData(0.0f),
      m_pHoldEffect(NULL),
      m_fHoldEffectPeriod(1.2f)
{
    if (pszSprite)
        SetTexture(m_Sprite, (char *)pszSprite, true);

    ClearTapHistory();
}

CWidget::~CWidget()
{
    for (int ndxTouch = 0; ndxTouch < MAX_TOUCHES; ndxTouch++)
    {
        if (m_pInitialTouchWidget[ndxTouch] == this)
            m_pInitialTouchWidget[ndxTouch] = NULL;

        if (m_pReleasedWidget[ndxTouch] == this)
            m_pReleasedWidget[ndxTouch] = NULL;

        if (m_pSwipedWidget[ndxTouch] == this)
            m_pSwipedWidget[ndxTouch] = NULL;
    }

    if (m_pPinchZoomWidget == this)
        m_pPinchZoomWidget = NULL;

    if (m_pHoldEffect)
    {
        delete m_pHoldEffect;
        m_pHoldEffect = NULL;
    }
}

void CWidget::Update()
{
    if (m_bTaphold && GetInitialTouchWidget(m_nTouchIndex) == this &&
        fabsf(CTouchInterface::GetTouchPosition(m_nTouchIndex).x - m_vecTouchAnchor[m_nTouchIndex].x) <
            WIDGET_TAP_SLOP &&
        fabsf(CTouchInterface::GetTouchPosition(m_nTouchIndex).y - m_vecTouchAnchor[m_nTouchIndex].y) < WIDGET_TAP_SLOP)
    {
        m_fTapHoldTime += m_fElapsedTime;
    }
    else if (CHID::Implements(m_HIDMapping) == true && CHID::IsPressed(m_HIDMapping, NULL) == true)
    {
        m_bTaphold = true;
        m_fTapHoldTime += m_fElapsedTime;
    }
    else
    {
        m_bTaphold = false;
        m_fTapHoldTime = 0.0f;
    }

    if (m_nFlags & WIDGET_FLAG_640_448_ASPECT)
    {
        float fScaleX = m_fScaleX;
        float fScaleY = m_fScaleY;
        float fOriginX = m_fOriginX;
        float fOriginY = m_fOriginY;

        CorrectAspect(fOriginX, fOriginY, fScaleX, fScaleY);

        m_RectScreen = CRect(fOriginX - fScaleX, fOriginY - fScaleY, fOriginX + fScaleX, fOriginY + fScaleY);

        m_RectPaddedScreen =
            CRect(fOriginX - fScaleX * m_fExtraPaddingScale, fOriginY - fScaleY * m_fExtraPaddingScale,
                  fOriginX + fScaleX * m_fExtraPaddingScale, fOriginY + fScaleY * m_fExtraPaddingScale);
    }
    else
    {
        float fScaleX = m_fScaleX * HUD_MULT_X;
        float fScaleY = m_fScaleY * ((m_nFlags & WIDGET_FLAG_PRESERVE_ASPECT) ? HUD_MULT_X : HUD_MULT_Y);

        m_RectScreen = CRect(m_fOriginX * HUD_MULT_X - fScaleX, m_fOriginY * HUD_MULT_Y - fScaleY,
                             m_fOriginX * HUD_MULT_X + fScaleX, m_fOriginY * HUD_MULT_Y + fScaleY);

        m_RectPaddedScreen = CRect(m_fOriginX * HUD_MULT_X - fScaleX * m_fExtraPaddingScale,
                                   m_fOriginY * HUD_MULT_Y - fScaleY * m_fExtraPaddingScale,
                                   m_fOriginX * HUD_MULT_X + fScaleX * m_fExtraPaddingScale,
                                   m_fOriginY * HUD_MULT_Y + fScaleY * m_fExtraPaddingScale);
    }

    if (m_nFlags & WIDGET_FLAG_ALLLOW_SLIDING_TOUCH)
    {
        for (int ndx = 0; ndx < MAX_TOUCHES; ndx++)
        {
#ifdef SAMP_BUILD
            // Never let a sliding button steal an active camera-look or movement-stick drag.
            CWidget *pInit = m_pInitialTouchWidget[ndx];
            if (pInit && (pInit == CTouchInterface::GetWidget(CTouchInterface::WIDGET_LOOK) ||
                          pInit == CTouchInterface::GetWidget(CTouchInterface::WIDGET_PED_MOVE)))
                continue;
#endif
            if (CTouchInterface::IsTouchDown(ndx) == true &&
                CoordsAreInsideWidget(CTouchInterface::GetTouchPosition(ndx), true) == true)
                m_nTouchIndex = ndx;
        }
    }

    if (m_nFlags & WIDGET_FLAG_PULSATE)
        Pulsate();

    // The hold effect starts filling a quarter of the period into the hold and is full at seven eighths
    if (m_pHoldEffect)
    {
        float fProgress = CMaths::Min(
            CMaths::Max(m_fTapHoldTime - m_fHoldEffectPeriod * 0.25f, 0.0f) / (m_fHoldEffectPeriod * 0.625f), 1.0f);

        if (!m_bEnabled)
            fProgress = 0.0f;

        m_pHoldEffect->SetProgress(fProgress);

        m_pHoldEffect->SetScreenCoords(m_RectScreen);
    }
}

// A debug view of the widget's touch area and state
void CWidget::Visualize()
{
    if (m_nFlags & WIDGET_FLAG_CIRCULAR)
    {
        if (m_fExtraPaddingScale > 1.0f)
        {
            CSprite2d::DrawCircleAtNearClip(CVector2D(m_RectScreen.GetCenter().x, m_RectScreen.GetCenter().y),
                                            m_fExtraPaddingScale * ((HUD_MULT_X - m_fScaleX) * 2.0f),
                                            CRGBA(255, 255, 0, 128), 15);
        }

        // original bug: the radius subtracts the scale where CoordsAreInsideWidget multiplies by it (both circles)
        CSprite2d::DrawCircleAtNearClip(CVector2D(m_RectScreen.GetCenter().x, m_RectScreen.GetCenter().y),
                                        (HUD_MULT_X - m_fScaleX) * 2.0f,
                                        m_bEnabled ? CRGBA(0, 255, 0, 128) : CRGBA(255, 0, 0, 128), 15);
    }
    else
    {
        if (m_fExtraPaddingScale > 1.0f)
            CSprite2d::DrawRect(CRect(m_RectPaddedScreen.left, m_RectPaddedScreen.bottom, m_RectPaddedScreen.right,
                                      m_RectPaddedScreen.top),
                                CRGBA(255, 255, 0, 128));

        CSprite2d::DrawRect(m_RectScreen, CRGBA(255, 255, 255, 128));
        CSprite2d::DrawRect(CRect(m_RectScreen.left + 2.0f, m_RectScreen.bottom + 2.0f, m_RectScreen.right - 2.0f,
                                  m_RectScreen.top - 2.0f),
                            m_bEnabled ? CRGBA(0, 255, 0, 128) : CRGBA(255, 0, 0, 128));
    }

    CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
    CFont::SetBackground(false, false);
    CFont::SetWrapx(RsGlobal.screenWidth);
    CFont::SetScale(0.75f);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetCentreSize(HUD_MULT_X * RsGlobal.screenWidth);
    CFont::SetProportional(true);
    CFont::SetColor(CRGBA(0, 0, 0, 255));
    CFont::SetDropColor(CRGBA(255, 255, 255, 255));
    CFont::SetEdge(0);

    GxtChar strGxt[256];
    AsciiToGxtChar(GetName(), strGxt);
    CFont::PrintString(m_fOriginX * HUD_MULT_X, m_fOriginY * HUD_MULT_Y, strGxt);
}

// Android's back key (Escape) presses the widgets flagged for it, unless the radar widget is enabled
bool CWidget::AndroidBackEnabled()
{
    CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR);
    return GetEnabled() && (m_nFlags & WIDGET_FLAG_ALT_INPUT_BACK) &&
           (pWidgetRadar == NULL || !pWidgetRadar->GetEnabled());
}

bool CWidget::IsTouched(CVector2D *pVecOut)
{
    if (AndroidBackEnabled() &&
        (LIB_KeyboardState(KK_ESCAPE) == OSPS_ButtonPressed || LIB_KeyboardState(KK_ESCAPE) == OSPS_ButtonDown) &&
        !skipFrame)
        return true;

    if (CHID::Replaces(m_HIDMapping) == true)
        return CHID::IsPressed(m_HIDMapping, NULL);

    if (CHID::Implements(m_HIDMapping) == true && CHID::IsPressed(m_HIDMapping, NULL))
        return true;

    if (m_nFlags & WIDGET_FLAG_ALLLOW_SLIDING_TOUCH)
    {
        if (CTouchInterface::IsTouchDown(m_nTouchIndex) == true &&
            CoordsAreInsideWidget(CTouchInterface::GetTouchPosition(m_nTouchIndex), true))
            return true;
    }

    if (m_nFlags & WIDGET_FLAG_ALLOW_EARLY_TOUCH)
    {
        if (GetInitialTouchWidget(m_nTouchIndex) && GetInitialTouchWidget(m_nTouchIndex)->IsButton())
            return false;

        if (GetInitialTouchWidget(m_nTouchIndex) == this)
            return true;

        if (CTouchInterface::IsTouchDown(m_nTouchIndex) == true &&
            CoordsAreInsideWidget(m_vecTouchAnchor[m_nTouchIndex], true))
            return true;
    }
    else if (GetInitialTouchWidget(m_nTouchIndex) == this && CTouchInterface::IsTouchDown(m_nTouchIndex) == true &&
             CoordsAreInsideWidget(CTouchInterface::GetTouchPosition(m_nTouchIndex), true))
        return true;

    return false;
}

bool CWidget::IsReleased(CVector2D *pVecOut)
{
    bool bReturn = false;

    if (AndroidBackEnabled() && LIB_KeyboardState(KK_ESCAPE) == OSPS_ButtonReleased && !skipFrame)
        bReturn = true;
    else if (CHID::Replaces(m_HIDMapping) == true)
        bReturn = CHID::IsReleased(m_HIDMapping);
    else if (CHID::Implements(m_HIDMapping) == true && CHID::IsReleased(m_HIDMapping))
        bReturn = true;
    else if (m_pReleasedWidget[m_nTouchIndex] == this)
        bReturn = true;

    if (bReturn)
    {
        if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_PHONE) == this)
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_ANSWER_PHONE);
        else if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_ATTACK) == this)
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_ATTACK);
        else if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_GRAB) == this)
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_GRAB);
    }

    return bReturn;
}

bool CWidget::IsPinchZooming(CVector2D *pVecOut)
{
    return m_pPinchZoomWidget == this;
}

bool CWidget::IsSwipedLeft()
{
    return m_pSwipedWidget[m_nTouchIndex] == this &&
           CTouchInterface::GetTouchPosition(m_nTouchIndex).x < m_vecTouchAnchor[m_nTouchIndex].x - SWIPE_DISTANCE;
}

bool CWidget::IsSwipedRight()
{
    return m_pSwipedWidget[m_nTouchIndex] == this &&
           CTouchInterface::GetTouchPosition(m_nTouchIndex).x > m_vecTouchAnchor[m_nTouchIndex].x + SWIPE_DISTANCE;
}

bool CWidget::IsSwipedDown()
{
    return m_pSwipedWidget[m_nTouchIndex] == this &&
           CTouchInterface::GetTouchPosition(m_nTouchIndex).y > m_vecTouchAnchor[m_nTouchIndex].y + SWIPE_DISTANCE;
}

bool CWidget::IsSwipedUp()
{
    return m_pSwipedWidget[m_nTouchIndex] == this &&
           CTouchInterface::GetTouchPosition(m_nTouchIndex).y < m_vecTouchAnchor[m_nTouchIndex].y - SWIPE_DISTANCE;
}

bool CWidget::CoordsAreInsideWidget(const CVector2D &vecCoords, bool bUseExtraPaddingScale)
{
    // no result local and no inlined CVector2D operator- in the DWARF: each branch returns, and the distance is built
    // from its components on one line (346)
    if (m_nFlags & WIDGET_FLAG_CIRCULAR)
    {
        CVector2D vecClickDistance(m_fOriginX * HUD_MULT_X - vecCoords.x, m_fOriginY * HUD_MULT_Y - vecCoords.y);

        return vecClickDistance.Magnitude() <
               (bUseExtraPaddingScale == true ? m_fScaleX * m_fExtraPaddingScale : m_fScaleX) * HUD_MULT_X;
    }
    // a temporary copy of vecCoords: the DWARF's inlined IsInside copies have no location for their parameter v, which
    // passing vecCoords itself gives one (r1); the copy is what loads both coordinates before the branch (#275).
    // CVector2D(vecCoords) gives the same code and DWARF
    else if (bUseExtraPaddingScale)
        return m_RectPaddedScreen.IsInside(CVector2D(vecCoords.x, vecCoords.y));
    else
        return m_RectScreen.IsInside(CVector2D(vecCoords.x, vecCoords.y));
}

void CWidget::SetInitialTouchWidget(int nTouchIndex, CWidget *pInitialTouchWidget)
{
    m_pInitialTouchWidget[nTouchIndex] = pInitialTouchWidget;

    if (pInitialTouchWidget)
    {
#ifdef SAMP_BUILD
        // Protect active camera-look / movement-stick finger so a stray second finger touching
        // empty screen during 3+ finger claw play never hijacks m_nTouchIndex.
        if (pInitialTouchWidget == CTouchInterface::GetWidget(CTouchInterface::WIDGET_LOOK) ||
            pInitialTouchWidget == CTouchInterface::GetWidget(CTouchInterface::WIDGET_PED_MOVE))
        {
            int cur = pInitialTouchWidget->m_nTouchIndex;
            if (cur >= 0 && cur < MAX_TOUCHES && cur != nTouchIndex &&
                CTouchInterface::IsTouchDown(cur) &&
                m_pInitialTouchWidget[cur] == pInitialTouchWidget)
            {
                return;
            }
        }
#endif
        pInitialTouchWidget->m_nTouchIndex = nTouchIndex;
        m_pInitialTouchWidget[nTouchIndex]->OnInitialTouch();
    }
}

void CWidget::SetReleasedWidget(int nTouchIndex, CWidget *pReleasedWidget)
{
    m_pReleasedWidget[nTouchIndex] = pReleasedWidget;

    if (pReleasedWidget)
        pReleasedWidget->OnReleasedTouch();
}

void CWidget::SetPinchZoomWidget(CWidget *pPinchZoomWidget)
{
    int nTotal = 0;
    for (unsigned int i = 0; i < MAX_TOUCHES; i++)
    {
        if (m_pInitialTouchWidget[i] == pPinchZoomWidget)
            nTotal++;
    }

    if (nTotal != 2)
        pPinchZoomWidget = NULL;

    m_pPinchZoomWidget = pPinchZoomWidget;

    if (m_pPinchZoomWidget)
        m_pPinchZoomWidget->OnPinchZoomStart();
}

void CWidget::SetSwipedWidget(int nTouchIndex, CWidget *pSwipedWidget)
{
    m_pSwipedWidget[nTouchIndex] = pSwipedWidget;

    if (pSwipedWidget)
        pSwipedWidget->OnSwipeTouch();
}

void CWidget::OnInitialTouch()
{
    m_bTaphold = true;
    m_fTapHoldTime = 0.0f;

    // The times of the last 10 taps, newest first (GetNumTapsInTime)
    for (int ndx = 9; ndx > 0; ndx--)
        m_fTapHistory[ndx] = m_fTapHistory[ndx - 1];

    m_fTapHistory[0] = m_fTime;
}

float CWidget::GetPinchDistance()
{
    CWidget *pWidget = m_pPinchZoomWidget;
    int nActiveTouches[2] = {-1, -1};

    for (unsigned int i = 0; i < MAX_TOUCHES; i++)
    {
        if (pWidget == m_pInitialTouchWidget[i])
        {
            if (nActiveTouches[0] == -1)
                nActiveTouches[0] = i;
            else if (nActiveTouches[1] == -1)
                nActiveTouches[1] = i;
        }
    }

    float fCurrentMag = 0.0f;
    if (nActiveTouches[0] != -1 && nActiveTouches[1] != -1)
        fCurrentMag = (CTouchInterface::GetTouchPosition(nActiveTouches[0]) -
                       CTouchInterface::GetTouchPosition(nActiveTouches[1]))
                          .Magnitude();

    return fCurrentMag;
}

int CWidget::GetNumTapsInTime(float fSeconds)
{
    int nTaps = 0;

    for (int ndx = 0; ndx < 10; ndx++)
    {
        if (m_fTapHistory[ndx] > 0.0f && m_fTime - m_fTapHistory[ndx] > 0.0 && m_fTime - m_fTapHistory[ndx] < fSeconds)
            nTaps++;
        else
            break;
    }

    return nTaps;
}

void CWidget::DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha)
{
    if (CHID::Implements(m_HIDMapping) == true)
        CHID::DrawHelpIcon(pszCharacters, m_HIDMapping, fX, fY, fHeight, nAlpha, false);
}

bool CWidget::IsDoubleTapped()
{
    if (CHID::Replaces(m_HIDMapping) == true)
        return CHID::IsDoubleTapped(m_HIDMapping);

    if (CHID::Implements(m_HIDMapping) == true && CHID::IsDoubleTapped(m_HIDMapping))
        return true;

    return GetNumTapsInTime(0.33f) > 1;
}

void CWidget::DecrementFrameCount()
{
    m_nFrameCount = CMaths::Max(m_nFrameCount - 1, 0.0f);

    if (m_nFrameCount == 0)
        SetEnabled(false);
}

unsigned int CWidget::GetScreenWidth()
{
    return OS_ScreenGetWidth();
}

CRGBA CWidget::GetGradientColor(float fLevel, int nAlpha)
{
    return CRGBA((1.0f - CMaths::Max(fLevel - 0.5f, 0.0f)) * 255.0f, CMaths::Min(fLevel * 2.0f, 1.0f) * 255.0f, 0,
                 nAlpha);
}

void CWidget::SetScreenRect(const CRect &Rect)
{
    m_RectScreen = Rect;

    m_fOriginX = m_RectScreen.GetCenter().x / HUD_MULT_X;
    m_fOriginY = m_RectScreen.GetCenter().y / HUD_MULT_Y;
    m_fScaleX = m_RectScreen.Width() / HUD_MULT_X * 0.5f;
    m_fScaleY = m_RectScreen.Height() / HUD_MULT_Y * 0.5f;

    if (m_nFlags & WIDGET_FLAG_PRESERVE_ASPECT)
        m_fScaleY = m_fScaleX;

    m_RectPaddedScreen = CRect(m_fOriginX * HUD_MULT_X - m_fScaleX * m_fExtraPaddingScale,
                               m_fOriginY * HUD_MULT_Y - m_fExtraPaddingScale * m_fScaleY,
                               m_fOriginX * HUD_MULT_X + m_fScaleX * m_fExtraPaddingScale,
                               m_fOriginY * HUD_MULT_Y + m_fExtraPaddingScale * m_fScaleY);
}

void CWidget::ClearTapHistory()
{
    for (int ndx = 0; ndx < 10; ndx++)
        m_fTapHistory[ndx] = 0.0f;
}

void CWidget::ManageAlpha()
{
    if (m_bEnabled)
        m_Color.alpha = CMaths::Min(m_Color.alpha + m_fElapsedTime * m_fFadeRate, 255.0f);
    else
        m_Color.alpha = CMaths::Max(m_Color.alpha - m_fElapsedTime * m_fFadeRate, 0.0f);
}

void CWidget::UpdateTiming()
{
    SWIPE_DISTANCE = RsGlobal.screenWidth * 0.015f;

    m_fElapsedTime = OS_TimeAccurate() - m_fTime;
    m_fTime = OS_TimeAccurate();
}

void CWidget::SetScissor(CRect &rectScissor)
{
    RQ_QUEUE4(rqTargetScissor, (unsigned int)rectScissor.left, (unsigned int)rectScissor.bottom,
              (unsigned int)rectScissor.Width(), (unsigned int)rectScissor.Height())
}

void CWidget::SetTexture(CSprite2d &Sprite, char *pszSprite, bool bForce)
{
    if (!m_bEnabled && bForce != true)
        return;

    if (pszSprite == NULL)
    {
        Sprite.SetTexture(NULL);
        return;
    }

    if (Sprite.mpTexture && strcasecmp(Sprite.mpTexture->name, pszSprite) == 0)
        return;

#ifdef SAMP_BUILD
    if (RwTexture *pCustom = (RwTexture *)SampHook_GetMobileIconTexture(pszSprite))
    {
        Sprite.Delete();
        Sprite.mpTexture = pCustom;
        RwTextureAddRef(pCustom);
        return;
    }
#endif

    TextureDatabaseRuntime *pMobileDB = CTouchInterface::LoadTextureDB();
    Sprite.SetTexture(pszSprite);
    CTouchInterface::UnloadTextureDB(pMobileDB);
}

void CWidget::SetTextureStatic(CSprite2d &Sprite, char *pszSprite)
{
#ifdef SAMP_BUILD
    if (pszSprite)
    {
        if (RwTexture *pCustom = (RwTexture *)SampHook_GetMobileIconTexture(pszSprite))
        {
            Sprite.Delete();
            Sprite.mpTexture = pCustom;
            RwTextureAddRef(pCustom);
            return;
        }
    }
#endif

    TextureDatabaseRuntime *pMobileDB = CTouchInterface::LoadTextureDB();
    Sprite.SetTexture(pszSprite);
    CTouchInterface::UnloadTextureDB(pMobileDB);
}

void CWidget::CreateHoldEffect(const char *pszSprite, bool bSquare, CRGBA Color, bool bExplicitRender)
{
    if (m_pHoldEffect)
    {
        delete m_pHoldEffect;
        m_pHoldEffect = NULL;
    }

    m_pHoldEffect = new CHoldEffect(pszSprite, bSquare, Color, bExplicitRender);
}

void CWidget::SetEnabled(bool bEnabled)
{
    m_bEnabled = bEnabled;
}

const bool CWidget::GetEnabled()
{
    return m_bEnabled;
}

bool CWidget::IsInsideRect(CVector2D vecTouch, CRect RectBox)
{
    return vecTouch.x > RectBox.left && vecTouch.x < RectBox.right && vecTouch.y > RectBox.bottom &&
           vecTouch.y < RectBox.top;
}

bool CWidget::IsInsideCircle(CVector2D vecTouch, CRect RectBox)
{
    return (vecTouch - RectBox.GetCenter()).Magnitude() < RectBox.Width() * 0.5f;
}

void CWidget::DrawTitleSafeArea()
{
}
