#include "WidgetSlider.h"
#include "Frontend.h"
#include "../Renderer/font.h"
#include "../skeleton/skeleton.h"
#include <math.h>
#include <stdio.h>

CWidgetSlider::CWidgetSlider(const char *pszSprite, const WidgetPosition &WidgetPos, unsigned int nSliderFlags,
                             unsigned int nWidgetFlags, unsigned int nNotches,
                             CTouchInterface::WidgetIDs LeftControlButtonID,
                             CTouchInterface::WidgetIDs RightControlButtonID)
    : CWidget(pszSprite, WidgetPos, nWidgetFlags, HID_MAPPING_UNKNOWN)
{
    for (int ndx = 0; ndx < 100; ndx++)
        m_fNotchValues[ndx] = 0.0f;

    m_nSliderFlags = nSliderFlags;

    m_ColorBar = CRGBA(0, 0, 255, 255);
    m_ColorThumb = CRGBA(255, 0, 0, 255);

    m_fSliderPosition = 0.0f;
    m_nCurrentNotch = 0;
    m_LeftControlButtonID = LeftControlButtonID;
    m_RightControlButtonID = RightControlButtonID;

    SetupNotches(nNotches, 1.0f, 100.0f);

    SetTexture(m_SpriteThumb, (char *)"SliderThumb", true);
    SetTexture(m_SpriteNotch, (char *)"White", true);
}

void CWidgetSlider::Update()
{
    CWidget::Update();

    float fValuePerNotch = 1.0f / (m_nNotches - 1.0f);

    if (this == m_pInitialTouchWidget[m_nTouchIndex])
    {
        m_fSliderPosition = CMaths::Min(
            CMaths::Max((CTouchInterface::GetTouchPosition(m_nTouchIndex).x - m_RectBar.left) / m_RectBar.Width(),
                        0.0f),
            1.0f);
        m_nCurrentNotch = m_fSliderPosition / fValuePerNotch;
    }
    else if (!(m_nSliderFlags & SLIDER_FLAGS_ALLOW_RANDOM_ACCESS))
    {
        m_nCurrentNotch = floor(m_fSliderPosition / fValuePerNotch + 0.5f);

        if (m_fSliderPosition - fValuePerNotch * m_nCurrentNotch >= fValuePerNotch * 0.5f)
            m_nCurrentNotch++;

        m_fSliderPosition = fValuePerNotch * m_nCurrentNotch;
    }

    ManageAlpha();

    if (m_bEnabled && (m_nSliderFlags & SLIDER_FLAGS_HAS_CONTROL_BUTTONS))
    {
        float fButtonSize = m_RectScreen.Height() * 0.75f;

        if (CWidget *pLeftButton = CTouchInterface::GetWidget(m_LeftControlButtonID))
        {
            pLeftButton->SetScreenRect(CRect(m_RectBar.left, m_RectScreen.bottom, m_RectBar.left - fButtonSize,
                                             m_RectScreen.bottom + fButtonSize));
        }

        if (CWidget *pRightButton = CTouchInterface::GetWidget(m_RightControlButtonID))
        {
            pRightButton->SetScreenRect(CRect(m_RectBar.right, m_RectScreen.bottom, m_RectBar.right + fButtonSize,
                                              m_RectScreen.bottom + fButtonSize));
        }

        if (CTouchInterface::IsTouched(m_LeftControlButtonID, NULL, 1) == true)
        {
            m_fSliderPosition = CMaths::Max(m_fSliderPosition - m_fElapsedTime * 0.4f, 0.0f);
            m_nCurrentNotch = m_fSliderPosition / fValuePerNotch;
        }

        if (CTouchInterface::IsTouched(m_RightControlButtonID, NULL, 1) == true)
        {
            m_fSliderPosition = CMaths::Min(m_fSliderPosition + m_fElapsedTime * 0.4f, 1.0f);
            m_nCurrentNotch = m_fSliderPosition / fValuePerNotch;
        }
    }
}

void CWidgetSlider::Draw()
{
    if (!m_Color.alpha)
        return;

    float fThumbSize = CMaths::Max(GetScreenWidth() * 0.0125f, 5.5f);

    m_RectBar = CRect(m_RectScreen.left + fThumbSize, m_RectScreen.bottom - m_RectScreen.Height() * 0.2f,
                      m_RectScreen.right - fThumbSize, m_RectScreen.top - m_RectScreen.Height() * 0.2f);

    if (m_Sprite.mpTexture)
    {
        CRGBA BackgroundColor(0, 0, 0, m_Color.alpha);
        m_Sprite.Draw(
            CRect(m_RectBar.left - 2.0f, m_RectBar.bottom - 2.0f, m_RectBar.right + 2.0f, m_RectBar.top + 2.0f),
            BackgroundColor);

        CRGBA BarColor(m_ColorBar.red, m_ColorBar.green, m_ColorBar.blue, m_ColorBar.alpha / 255.0f * m_Color.alpha);
        m_Sprite.Draw(m_RectBar, BarColor);
    }

    if (m_nSliderFlags & SLIDER_FLAGS_SHOW_NOTCHES)
    {
        float fNotchDistance = m_RectBar.Width() / (m_nNotches - 1);
        float fNotchWidth = 2.5f;

        for (int ndx = 0; ndx < m_nNotches; ndx++)
        {
            // one argument per line, as in the original's line table
            // clang-format off
            CRect RectNotch(m_RectBar.left + fNotchDistance * ndx - fNotchWidth,
                            m_RectBar.bottom - m_RectScreen.Height() * 0.2f,
                            m_RectBar.left + fNotchDistance * ndx + fNotchWidth,
                            m_RectBar.bottom + m_RectScreen.Height() * 0.2f);
            // clang-format on

            m_SpriteNotch.Draw(RectNotch, m_Color);
        }
    }

    float fOrigin = m_RectBar.left + m_fSliderPosition * m_RectBar.Width();

    CRect RectThumb(fOrigin - fThumbSize, m_RectBar.bottom + m_RectBar.Height() * 0.5f, fOrigin + fThumbSize,
                    m_RectBar.bottom + m_RectBar.Height() * 0.5f + fThumbSize * 2.0f);

    CRGBA BackgroundColor(0, 0, 0, m_Color.alpha);
    m_SpriteThumb.Draw(
        CRect(RectThumb.left - 2.0f, RectThumb.bottom - 2.0f, RectThumb.right + 2.0f, RectThumb.top + 2.0f),
        BackgroundColor);

    CRGBA ThumbColor(m_ColorThumb.red, m_ColorThumb.green, m_ColorThumb.blue,
                     m_ColorThumb.alpha / 255.0f * m_Color.alpha);
    m_SpriteThumb.Draw(RectThumb, ThumbColor);

    if (!(m_nSliderFlags & SLIDER_FLAGS_SHOW_NONE))
    {
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetBackground(false, false);
        CFont::SetScale(HUD_MULT_Y);
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetCentreSize(SCALE_HUD_X(DEFAULT_HUD_WIDTH));
        CFont::SetProportional(true);
        CFont::SetColor(CRGBA(255, 255, 255, m_Color.alpha));
        CFont::SetDropColor(CRGBA(0, 0, 0, m_Color.alpha));
        CFont::SetEdge(0);

        GxtChar String[256];
        char szText[256];

        if (m_nSliderFlags & SLIDER_FLAGS_ALLOW_RANDOM_ACCESS)
        {
            if (m_nSliderFlags & SLIDER_FLAGS_SHOW_PCT)
                sprintf(szText, "%d%%", (int)GetTweenedValue());
            else if (m_nSliderFlags & SLIDER_FLAGS_SHOW_FLOATS)
                sprintf(szText, "%.2f", GetTweenedValue());
            else if (m_nSliderFlags & SLIDER_FLAGS_SHOW_INTS)
                sprintf(szText, "%d", (int)GetTweenedValue());
            else
                szText[0] = '\0';
        }
        else
        {
            if (m_nSliderFlags & SLIDER_FLAGS_SHOW_PCT)
                sprintf(szText, "%d%%", (int)GetNotchedValue());
            else if (m_nSliderFlags & SLIDER_FLAGS_SHOW_FLOATS)
                sprintf(szText, "%.2f", GetNotchedValue());
            else if (m_nSliderFlags & SLIDER_FLAGS_SHOW_INTS)
                sprintf(szText, "%d", (int)GetNotchedValue());
            else
                szText[0] = '\0';
        }

        AsciiToGxtChar(szText, String);
        CFont::PrintString(RectThumb.GetCenter().x, RectThumb.top, String);
    }
}

float CWidgetSlider::GetNotchedValue()
{
    if (m_fSliderPosition == 1.0f)
        return m_fNotchValues[m_nNotches - 1];

    return m_fNotchValues[m_nCurrentNotch];
}

float CWidgetSlider::GetTweenedValue()
{
    if (m_fSliderPosition == 1.0f)
        return m_fNotchValues[m_nCurrentNotch];

    float fPerNotch = 1.0f / (m_nNotches - 1.0f);
    float fTween = fmodf(m_fSliderPosition, fPerNotch) * (1.0f / fPerNotch);

    float fDiff = m_fNotchValues[m_nCurrentNotch + 1] - m_fNotchValues[m_nCurrentNotch];
    return m_fNotchValues[m_nCurrentNotch] + fDiff * fTween;
}

void CWidgetSlider::SetupNotches(int nNotches, float fMin, float fMax)
{
    m_nNotches = nNotches;

    float fStep = (fMax - fMin) / (nNotches - 1);

    for (int ndx = 0; ndx < m_nNotches; ndx++)
        m_fNotchValues[ndx] = fStep * ndx + fMin;
}

void CWidgetSlider::SetWidgetValue(float fValue)
{
    for (int ndx = 0; ndx < m_nNotches - 1; ndx++)
    {
        if (m_fNotchValues[ndx] <= fValue && m_fNotchValues[ndx + 1] >= fValue)
        {
            float fNotchDiff = m_fNotchValues[ndx + 1] - m_fNotchValues[ndx];
            float fFraction = (fValue - m_fNotchValues[ndx]) / fNotchDiff;

            m_fSliderPosition = (fFraction + ndx) / (m_nNotches - 1.0f);
            return;
        }
    }
}

void CWidgetSlider::SetSliderRange(float fMinValue, float fMaxValue)
{
    if (fMinValue == 50.0f)
        m_nNotches = 96;

    float fIncrement = (fMaxValue - fMinValue) / (m_nNotches - 1.0f);

    for (int ndx = 0; ndx < 100; ndx++)
        m_fNotchValues[ndx] = CMaths::Min(fIncrement * ndx + fMinValue, fMaxValue);
}
