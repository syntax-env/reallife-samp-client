#include "WidgetHorseResults.h"
#include "../Renderer/font.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>

CWidgetHorseResults::CWidgetHorseResults(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE, HID_MAPPING_UNKNOWN)
{
}

void CWidgetHorseResults::Update()
{
    CWidget::Update();
    ManageAlpha();
}

// The race's results, shown only once all seven cells are set (SetWidgetInfo2): a title row, the first five horses
// (each with its colour square, from the cell's first value, and its place), and a last row with the winnings
void CWidgetHorseResults::Draw()
{
    if (m_Color.alpha == 0)
        return;

    int nDataCells = 0;
    for (int ndx = 0; ndx < 7; ndx++)
    {
        if (strlen(m_DataCell[ndx].m_szLabel) && strcasecmp(m_DataCell[ndx].m_szLabel, "DUMMY"))
            nDataCells++;
    }

    if (nDataCells != 7)
        return;

    float fGap = 1.0f;
    float fAlpha = m_Color.alpha / 255.0f;

    float fClientHeight = m_RectScreen.Height() - fGap * 6.0f;
    float fCellHeight = fClientHeight / 8.0f;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetEdge(0);
    CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * 255.0f));
    CFont::SetWrapx(RsGlobal.screenWidth);

    char szTempString[256];
    GxtChar GxtTempString[256];

    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);

    float fTextScale = fCellHeight * 0.021f;
    CFont::SetScale(fTextScale);

    for (int ndx = 0; ndx < nDataCells; ndx++)
    {
        float fWidthLimit = m_RectScreen.Width() * 0.625f;

        if (strlen(m_DataCell[ndx].m_szLabel) && strcasecmp(m_DataCell[ndx].m_szLabel, "DUMMY"))
        {
            float fWidth = CFont::GetStringWidth(TheText.Get(m_DataCell[ndx].m_szLabel), true, false);

            if (fWidth > fWidthLimit)
            {
                fTextScale *= fWidthLimit / fWidth;
                CFont::SetScale(fTextScale);
            }
        }
    }

    float fTop = m_RectScreen.bottom;

    for (int ndx = 0; ndx < 7; ndx++)
    {
        CRect RectCell(m_RectScreen.left, fTop, m_RectScreen.right, fTop + fCellHeight);

        if (ndx == 0 || ndx == 6)
            RectCell = CRect(m_RectScreen.left, fTop, m_RectScreen.right, fTop + fCellHeight * 1.5f);

        CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, fAlpha * 128.0f), CRGBA(0, 0, 0, fAlpha * 128.0f),
                            CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

        CRect RectColoredSquare(0.0f, 0.0f, 0.0f, 0.0f);

        if (ndx > 0 && ndx < 6)
        {
            CRGBA Color;

            if (m_DataCell[ndx].m_nIntegerValue0 == 0)
                Color = CRGBA(42, 96, 228, fAlpha * 255.0f);
            if (m_DataCell[ndx].m_nIntegerValue0 == 1)
                Color = CRGBA(209, 116, 116, fAlpha * 255.0f);
            if (m_DataCell[ndx].m_nIntegerValue0 == 2)
                Color = CRGBA(222, 185, 103, fAlpha * 255.0f);
            if (m_DataCell[ndx].m_nIntegerValue0 == 3)
                Color = CRGBA(133, 65, 190, fAlpha * 255.0f);
            if (m_DataCell[ndx].m_nIntegerValue0 == 4)
                Color = CRGBA(65, 190, 151, fAlpha * 255.0f);

            float fPadding = RectCell.Height() * 0.15f;
            float fSize = RectCell.Height() - fPadding * 2.0f;

            RectColoredSquare = CRect(RectCell.left + fPadding, RectCell.bottom + fPadding,
                                      RectCell.left + fPadding + fSize, RectCell.top - fPadding);

            CSprite2d::DrawRect(RectColoredSquare, Color);

            CFont::SetScale(fTextScale);
            CFont::SetOrientation(FO_LEFT);
            CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));
            CFont::PrintString(RectColoredSquare.right + m_RectScreen.Width() * 0.03f,
                               RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                               TheText.Get(m_DataCell[ndx].m_szLabel));

            switch (ndx - 1)
            {
            case 0:
                GxtCharStrcpy(GxtTempString, TheText.Get("FIRST"));
                break;
            case 1:
                GxtCharStrcpy(GxtTempString, TheText.Get("SECOND"));
                break;
            case 2:
                GxtCharStrcpy(GxtTempString, TheText.Get("THIRD"));
                break;
            case 3:
                CMessages::InsertNumberInString(TheText.Get("NTH"), 4, -1, -1, -1, -1, -1, GxtTempString);
                break;
            case 4:
                CMessages::InsertNumberInString(TheText.Get("NTH"), 5, -1, -1, -1, -1, -1, GxtTempString);
                break;
            }

            CFont::SetOrientation(FO_RIGHT);
            CFont::PrintString(RectCell.right - RectCell.Width() * 0.03f,
                               RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f, GxtTempString);
            CFont::RenderFontBuffer();
        }
        else
        {
            GxtCharStrcpy(GxtTempString, TheText.Get(m_DataCell[ndx].m_szLabel));

            GxtChar GxtTemp[256];
            strcpy(szTempString, "~g~ ");
            AsciiToGxtChar(szTempString, GxtTemp);
            GxtCharStrcat(GxtTempString, GxtTemp);

            GxtCharStrcat(GxtTempString, TheText.Get("DOLLAR"));

            sprintf(szTempString, "%d", m_DataCell[ndx].m_nIntegerValue0);
            AsciiToGxtChar(szTempString, GxtTemp);
            GxtCharStrcat(GxtTempString, GxtTemp);

            CFont::SetScale(fTextScale * 1.5f);
            CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));
            CFont::SetOrientation(FO_CENTRE);
            CFont::PrintString(RectCell.GetCenter().x, RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                               GxtTempString);
            CFont::RenderFontBuffer();
        }

        if (ndx == 0 || ndx == 6)
            fTop += fCellHeight * 1.5f + fGap;
        else
            fTop += fCellHeight + fGap;
    }
}

void CWidgetHorseResults::SetWidgetInfo2(int nValue0, int nValue1, int nValue2, int nValue3, char *pszText0,
                                         char *pszText1)
{
    int nCell = nValue0;

    if (nCell >= 0 && nCell < 7)
        m_DataCell[nCell] = SDataCell(pszText0, pszText1, nValue1, nValue2, nValue3);
}
