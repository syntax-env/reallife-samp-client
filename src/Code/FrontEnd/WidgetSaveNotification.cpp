#include "WidgetSaveNotification.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"

CWidgetSaveNotification::CWidgetSaveNotification(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
    m_fTimeRemaining = m_fTimeEnabled = 0.0f;
}

void CWidgetSaveNotification::Update()
{
    CWidget::Update();

    m_fTimeRemaining = m_fTimeRemaining - m_fElapsedTime > 0.0f ? m_fTimeRemaining - m_fElapsedTime : 0.0f;

    if (m_fTimeRemaining > 0.0f)
        m_bEnabled = true;

    ManageAlpha();
}

void CWidgetSaveNotification::Draw()
{
    if (m_Color.alpha == 0)
        return;

    CRect RectCell(m_RectScreen.left, m_RectScreen.bottom, m_RectScreen.right, m_RectScreen.top);
    CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, m_Color.alpha * 0.5f), CRGBA(0, 0, 0, m_Color.alpha * 0.5f),
                        CRGBA(0, 0, 0, m_Color.alpha), CRGBA(0, 0, 0, m_Color.alpha));

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetEdge(0);
    CFont::SetColor(CRGBA(255, 255, 255, m_Color.alpha));
    CFont::SetDropColor(CRGBA(0, 0, 0, m_Color.alpha));
    CFont::SetWrapx(RsGlobal.screenWidth);
    CFont::SetCentreSize(RsGlobal.screenWidth);

    float fTextScale = m_RectScreen.Height() * 0.0325f;
    CFont::SetScale(fTextScale);

    float fWidthLimit = m_RectScreen.Width() * 0.875f;

    float fWidth = CFont::GetStringWidth(TheText.Get("SAV_GAM"), true, false);

    if (fWidth > fWidthLimit)
    {
        fTextScale *= fWidthLimit / fWidth;
        CFont::SetScale(fTextScale);
    }

    CFont::PrintString(m_RectScreen.GetCenter().x, m_RectScreen.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                       TheText.Get("SAV_GAM"));
}

void CWidgetSaveNotification::EndSave()
{
    float fElapsedTime = m_fTime - m_fTimeEnabled;

    if (fElapsedTime > 2.0f)
        m_fTimeRemaining = 0.0f;
    else
        m_fTimeRemaining = 2.0f - fElapsedTime;
}
