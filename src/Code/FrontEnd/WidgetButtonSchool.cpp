#include "WidgetButtonSchool.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include <string.h>

CWidgetButtonSchool::CWidgetButtonSchool(const char *pszSprite, const WidgetPosition &Position, const char *pszText,
                                         int nFlags, HIDMapping Mapping)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, nFlags, Mapping)
{
    strcpy(m_szText, pszText ? pszText : "");
    SetFadeRate(2560.0f);
    m_nFlags &= ~WIDGET_FLAG_CIRCULAR;
}

void CWidgetButtonSchool::Draw()
{
    CWidgetButton::Draw();

    if (m_Color.alpha != 0 && strlen(m_szText) != 0)
    {
        CFont::SetBackground(false, false);
        CFont::SetProportional(true);
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetEdge(0);
        CFont::SetDropColor(CRGBA(0, 0, 0, m_Color.alpha));

        if (IsTouched(NULL) == true)
            CFont::SetColor(CRGBA(255, 0, 0, m_Color.alpha));
        else
            CFont::SetColor(CRGBA(255, 255, 255, m_Color.alpha));

        float fScale = m_RectScreen.Height() * 0.01;
        CFont::SetScale(fScale);

        float fLength = CFont::GetStringWidth(TheText.Get(m_szText), true, false);
        float fWidthLimit = m_RectScreen.Width() * 0.65f;

        if (fLength > fWidthLimit)
        {
            fScale = fWidthLimit / fLength * fScale;
            CFont::SetScale(fScale);
        }

        CFont::PrintString(m_RectScreen.GetCenter().x, m_RectScreen.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                           TheText.Get(m_szText));
    }
}
