#include "WidgetRadar.h"
#include "HID.h"
#include "HoldEffect.h"

CWidgetRadar::CWidgetRadar(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_PRESERVE_ASPECT | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID,
              HID_MAPPING_RADAR)
{
    CreateHoldEffect("hud_ticks", false, CRGBA(255, 255, 255, 255), true);
    m_fHoldEffectPeriod = 0.66f;

    mSpriteCrossHairs.SetTexture((char *)"crosshair", (char *)"crosshaira");
}

void CWidgetRadar::Update()
{
    CWidget::Update();

    ManageAlpha();

    if (m_pHoldEffect)
    {
        m_pHoldEffect->SetScreenCoords(CRect(m_RectScreen.GetCenter().x - m_RectScreen.Width() * 0.52f,
                                             m_RectScreen.GetCenter().y - m_RectScreen.Width() * 0.52f,
                                             m_RectScreen.GetCenter().x + m_RectScreen.Width() * 0.52f,
                                             m_RectScreen.Width() * 0.52f + m_RectScreen.GetCenter().y));
    }
}

bool CWidgetRadar::IsHeldDown()
{
    if (CHID::Implements(m_HIDMapping) == true)
    {
        if (GetTapHoldTime() >= GetHoldEffectPeriod())
            return CHID::IsPressed(m_HIDMapping, NULL);
        return false;
    }

    return GetTapHoldTime() >= GetHoldEffectPeriod();
}
