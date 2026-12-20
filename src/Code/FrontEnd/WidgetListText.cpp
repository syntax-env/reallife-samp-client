#include "WidgetListText.h"
#include "Frontend.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>

float CWidgetListText::m_fLastScroll;

CWidgetListText::CWidgetListText(const char *pszSprite, const WidgetPosition &WidgetPos, const char **pszEntries,
                                 int nNumEntries, bool bAlphabetize, bool bLocalize, bool bShowNumbers)
    : CWidgetList(pszSprite, WidgetPos, pszEntries, nNumEntries, bAlphabetize, bLocalize, bShowNumbers)
{
    m_fRowHeight = SCALE_HUD_Y(22.0f);
    m_fScroll = m_fLastScroll;
    m_fTextScale = m_fRowHeight * 0.045f;
}

void CWidgetListText::Update()
{
    CWidgetList::Update();
    m_fLastScroll = m_fScroll;
}

void CWidgetListText::Draw()
{
    CWidgetList::Draw();

    SetScissor(m_RectScissor);

    for (int ndx = 0; ndx < m_nEntries; ndx++)
    {
        if (m_RectClient.bottom + m_fRowHeight * ndx > m_RectScreen.bottom - m_fRowHeight + 2.0f &&
            m_RectClient.bottom + m_fRowHeight * (ndx + 1) < m_RectScreen.top + m_fRowHeight - 2.0f)
        {
            float fAlpha = GetAlphaAtIndex(ndx);

            CFont::SetWrapx(RsGlobal.screenWidth);
            CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
            CFont::SetBackground(false, false);
            CFont::SetScale(m_fTextScale);
            CFont::SetOrientation(FO_LEFT);
            CFont::SetCentreSize(SCALE_HUD_X(DEFAULT_HUD_WIDTH));
            CFont::SetProportional(true);
            CFont::SetColor(CRGBA(255, 255, 255, fAlpha * m_Color.alpha));
            CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * m_Color.alpha));
            CFont::SetEdge(0);

            GxtChar gxtNine = '9';
            float fNinetyNineLength = CFont::GetCharacterSize(gxtNine, false) * 3.0f;

            if (fNinetyNineLength < 10.0f)
                fNinetyNineLength = 30.0f;

            ShrinkTextToFit((m_bShowNumbers ? m_RectClient.Width() - fNinetyNineLength : m_RectClient.Width()) - 2.0f);

            GxtChar String[128];

            if (m_bLocalize)
                GxtCharStrcpy(String, TheText.Get(m_ItemData[ndx].m_szItemName));
            else
                AsciiToGxtChar(m_ItemData[ndx].m_szItemName, String);

            float fY = m_RectClient.bottom + m_fRowHeight * ndx + m_fRowHeight * 0.5f - CFont::GetHeight(false) * 0.5f;

            if (m_bShowNumbers)
            {
                char szNumber[16];
                sprintf(szNumber, "%d\n", ndx + 1);

                GxtChar gxtNumber[16];
                AsciiToGxtChar(szNumber, gxtNumber);

                CFont::PrintString(m_RectClient.left + 1.0f, fY, gxtNumber);
                CFont::PrintString(fNinetyNineLength + (m_RectClient.left + 1.0f), fY, String);
            }
            else
                CFont::PrintString(m_RectClient.left + 1.0f, fY, String);
        }
    }

    CFont::RenderFontBuffer();

    CRect RectScissor(0.0f, 0.0f, 0.0f, 0.0f);
    SetScissor(RectScissor);
}
