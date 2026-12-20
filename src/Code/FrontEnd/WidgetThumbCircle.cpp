#include "WidgetThumbCircle.h"
#include "HID.h"
#include "TouchInterface.h"
#include <math.h>

CWidgetThumbCircle::CWidgetThumbCircle(const char *pszSprite, const WidgetPosition &WidgetPos)
    : CWidget(pszSprite, WidgetPos, WIDGET_FLAG_PRESERVE_ASPECT | WIDGET_FLAG_ENABLED_IN_CUTSCENE,
              HID_MAPPING_GYM_ACTION)
{
    SetTexture(m_SpriteIndicator, (char *)"hud_analognub", true);

    m_vecIndicatorOrigin = CVector2D(0.0f, 0.0f);
    m_vecMouseToOrigin = CVector2D(0.0f, 0.0f);

    m_fPower = 0.0f;
    m_fLosePowerRate = 0.5f;
    m_fGainPowerRate = 0.75f;
    m_nLastSubsection = 0;
    m_fDragDirection = 1.0f;
}

void CWidgetThumbCircle::Update()
{
    CWidget::Update();

    ManageAlpha();

    m_RectTop = CRect(m_RectScreen.left, m_RectScreen.bottom, m_RectScreen.right,
                      m_RectScreen.bottom + m_RectScreen.Height() * 0.225f);
    m_RectBottom = CRect(m_RectScreen.left, m_RectTop.top + 1.0f, m_RectScreen.right, m_RectScreen.top);

    float fSize = m_RectBottom.Height() * 0.75f;

    m_RectClient = CRect(m_RectBottom.GetCenter().x - fSize * 0.5f, m_RectBottom.GetCenter().y - fSize * 0.5f,
                         m_RectBottom.GetCenter().x + fSize * 0.5f, m_RectBottom.GetCenter().y + fSize * 0.5f);

    m_fPower = CMaths::Max(m_fPower - m_fElapsedTime * m_fLosePowerRate, 0.0f);

    if (this == m_pInitialTouchWidget[m_nTouchIndex] && CTouchInterface::IsTouchDown(m_nTouchIndex) == true)
        m_vecMouseToOrigin = CTouchInterface::GetTouchPosition(m_nTouchIndex) - m_RectScreen.GetCenter();

    if (m_vecMouseToOrigin == CVector2D(0.0f, 0.0f))
        m_vecMouseToOrigin = CVector2D(0.0f, -1.0f);

    m_vecMouseToOrigin.Normalise();
    m_vecMouseToOrigin *= m_RectClient.Width() * 0.5f;

    // the thumb's angle round the circle, split into eighths: each new eighth it reaches adds power
    float fRadians = atan2f(m_vecMouseToOrigin.y, m_vecMouseToOrigin.x) + HALFPI;

    if (fRadians < 0.0f)
        fRadians += TWOPI;

    int nSubsection = fRadians / (PI / 4.0f);

    if (m_nLastSubsection != nSubsection)
    {
        m_nLastSubsection = nSubsection;
        m_fPower = CMaths::Min(m_fPower + m_fGainPowerRate * 0.125f, 1.0f);
    }
}

void CWidgetThumbCircle::Draw()
{
    if (m_Color.alpha == 0 || CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
        return;

    CSprite2d::DrawRect(m_RectTop, CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 100.0),
                        CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 100.0), CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 255.0),
                        CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 255.0));
    CSprite2d::DrawRect(m_RectBottom, CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 100.0),
                        CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 100.0), CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 255.0),
                        CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 255.0));

    m_Sprite.Draw(m_RectClient, m_Color);

    float fIndicatorScale = m_RectClient.Width() * 0.175f;

    m_SpriteIndicator.Draw(CRect(m_RectClient.GetCenter().x + m_vecMouseToOrigin.x - fIndicatorScale,
                                 m_RectClient.GetCenter().y + m_vecMouseToOrigin.y - fIndicatorScale,
                                 m_RectClient.GetCenter().x + m_vecMouseToOrigin.x + fIndicatorScale,
                                 m_RectClient.GetCenter().y + m_vecMouseToOrigin.y + fIndicatorScale),
                           m_Color);

    float fPadding = m_RectTop.Height() * 0.125f;
    CRect RectMeter(m_RectTop.left + fPadding, m_RectTop.bottom + fPadding, m_RectTop.right - fPadding,
                    m_RectTop.top - fPadding);
    CSprite2d::DrawRect(RectMeter, CRGBA(255, 255, 255, m_Color.alpha / 255.0f * 40.0));

    fPadding = m_RectTop.Height() * 0.075f;

    CSprite2d::DrawRect(CRect(RectMeter.left + fPadding, RectMeter.bottom + fPadding,
                              RectMeter.left + fPadding + m_fPower * (RectMeter.Width() - 2.0f * fPadding),
                              RectMeter.top - fPadding),
                        CRGBA(0, 255, 0, m_Color.alpha), GetGradientColor(1.0f - m_fPower, m_Color.alpha),
                        CRGBA(0, 255, 0, m_Color.alpha), GetGradientColor(1.0f - m_fPower, m_Color.alpha));
}

float CWidgetThumbCircle::GetWidgetValue()
{
    return m_fPower;
}

void CWidgetThumbCircle::SetWidgetValue(float fValue)
{
    m_fLosePowerRate = fValue * 0.125f + 0.5f;
}
