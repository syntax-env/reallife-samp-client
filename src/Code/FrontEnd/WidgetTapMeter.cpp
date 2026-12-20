#include "WidgetTapMeter.h"
#include "TouchInterface.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Renderer/sprite2d.h"

CWidgetTapMeter::CWidgetTapMeter(const char *pszSprite, const WidgetPosition &WidgetPos)
    : CWidget(pszSprite, WidgetPos, WIDGET_FLAG_PRESERVE_ASPECT | WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
    m_nState = STATE_ANIMATING;
    m_fStateTime = CTimer::GetTimeInMilliseconds() / 1000.0f;
    m_fLevel = 0.0f;
    m_fLevelInc = 1.0f;
    m_fLevelRate = 1.0f;
    m_fSuccessLevelMin = 0.0f;
    m_fSuccessLevelMax = 0.1f;
}

void CWidgetTapMeter::Update()
{
    CWidget::Update();

    m_RectClient =
        CRect(m_RectScreen.left + 3.0f, m_RectScreen.bottom + 3.0f, m_RectScreen.right - 3.0f, m_RectScreen.top - 3.0f);

    ManageAlpha();

    // the success band (levels 0 up to m_fSuccessLevelMax) widens from 0.1 to 0.3 with the player's muscle (float
    // stat 23, 50-1000)
    float fMuscle = CMaths::Min(CMaths::Max((CStats::GetStatValue(BODY_MUSCLE) - 50.0f) / 950.0f, 0.0f), 1.0f);
    m_fSuccessLevelMax = fMuscle * (0.3f - 0.1f) + 0.1f;

    switch (m_nState)
    {
    case STATE_ANIMATING:
        m_fLevel = CMaths::Min(CMaths::Max(m_fLevel + m_fLevelInc * m_fElapsedTime * m_fLevelRate, 0.0f), 1.0f);

        if (m_fLevel == 0.0f || m_fLevel == 1.0f)
            m_fLevelInc = -m_fLevelInc;
        break;
    case STATE_DISPLAYING_RESULTS:
        m_nState = STATE_ANIMATING;
        break;
    }
}

void CWidgetTapMeter::Draw()
{
    if (m_Color.alpha)
    {
        CSprite2d::DrawRect(m_RectScreen, CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 100.0),
                            CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 100.0),
                            CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 255.0),
                            CRGBA(0, 0, 0, m_Color.alpha / 255.0f * 255.0));

        CSprite2d::DrawRect(
            CRect(m_RectClient.left + 3.0f, m_RectClient.top - 3.0f - m_fLevel * (m_RectClient.Height() - 6.0f),
                  m_RectClient.right - 3.0f, m_RectClient.top - 3.0f),
            CRGBA(0, 255, 0, m_Color.alpha), CRGBA(0, 255, 0, m_Color.alpha),
            GetGradientColor(1.0f - m_fLevel, m_Color.alpha), GetGradientColor(1.0f - m_fLevel, m_Color.alpha));

        CSprite2d::DrawRect(CRect(m_RectScreen.left + 1.0f, m_RectClient.top - 1.0f, m_RectScreen.right - 1.0f,
                                  m_RectClient.top - 3.0f - (m_RectClient.Height() - 6.0f) * m_fSuccessLevelMax),
                            CRGBA(128, 128, 128, m_Color.alpha * 0.75f));
    }
}

bool CWidgetTapMeter::RespondToTap()
{
    if (m_nState == STATE_ANIMATING)
    {
        bool bSuccess = m_fLevel >= m_fSuccessLevelMin && m_fLevel <= m_fSuccessLevelMax;

        if (bSuccess)
        {
            m_nState = STATE_DISPLAYING_RESULTS;
            m_fStateTime = CTimer::GetTimeInMilliseconds() / 1000.0f;
        }

        return bSuccess;
    }

    return false;
}

bool CWidgetTapMeter::IsReleased(CVector2D *pVecOut)
{
    if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_TAP_METER_BUTTON, NULL, 1) ||
        this == m_pReleasedWidget[m_nTouchIndex])
        return RespondToTap();

    return false;
}

void CWidgetTapMeter::SetWidgetValue(float fValue)
{
    m_fLevelRate = fValue * 0.125f + 1.0f;
}
