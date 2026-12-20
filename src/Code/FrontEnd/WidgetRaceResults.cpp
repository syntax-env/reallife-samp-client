#include "WidgetRaceResults.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>

CWidgetRaceResults::CWidgetRaceResults(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
    strcpy(m_szTitle, "WTF");  // a placeholder text key: nothing sets another title
}

void CWidgetRaceResults::Update()
{
    CWidget::Update();
    ManageAlpha();
}

void CWidgetRaceResults::Draw()
{
    if (m_Color.alpha == 0)
        return;

    // the rows the script filled (SetWidgetInfo2), from the top: a label, and a value shown as cash (m_nColor 1), a
    // time in minutes and seconds (m_nIntegerValue1 1) or a number
    int nDataCells = 0;
    for (int ndx = 0; ndx < 5; ndx++)
    {
        if (strlen(m_DataCell[ndx].m_szLabel) && strcasecmp(m_DataCell[ndx].m_szLabel, "DUMMY"))
            nDataCells++;
    }

    if (nDataCells == 0)
        return;

    float fGap = 1.0f;
    float fCellHeight = (m_RectScreen.Height() - nDataCells * fGap) / 6.5f;
    float fAlpha = m_Color.alpha / 255.0f;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetEdge(0);
    CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * 255.0f));
    CFont::SetWrapx(RsGlobal.screenWidth);

    CRect RectTitleCell(m_RectScreen.left, m_RectScreen.bottom, m_RectScreen.right,
                        m_RectScreen.bottom + fCellHeight * 1.5f);
    CSprite2d::DrawRect(RectTitleCell, CRGBA(0, 0, 0, fAlpha * 128.0f), CRGBA(0, 0, 0, fAlpha * 128.0f),
                        CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

    RenderTitleText(RectTitleCell, fAlpha);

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

        fWidthLimit = m_RectScreen.Width() * 0.25f;

        if (m_DataCell[ndx].m_nColor == 1)
            sprintf(szTempString, "$~1~%d", m_DataCell[ndx].m_nIntegerValue0);
        else
            sprintf(szTempString, "%d", m_DataCell[ndx].m_nIntegerValue0);

        AsciiToGxtChar(szTempString, GxtTempString);

        float fWidth = CFont::GetStringWidth(GxtTempString, true, false);

        if (fWidth > fWidthLimit)
        {
            fTextScale *= fWidthLimit / fWidth;
            CFont::SetScale(fTextScale);
        }
    }

    float fTop = RectTitleCell.top + fGap;

    for (int ndx = 0; ndx < nDataCells; ndx++)
    {
        CRect RectCell(m_RectScreen.left, fTop, m_RectScreen.right, fTop + fCellHeight);

        CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, fAlpha * 128.0f), CRGBA(0, 0, 0, fAlpha * 128.0f),
                            CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

        CFont::SetOrientation(FO_LEFT);
        CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));
        CFont::PrintString(RectCell.left + RectCell.Width() * 0.03f,
                           RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                           TheText.Get(m_DataCell[ndx].m_szLabel));

        if (m_DataCell[ndx].m_nColor == 1)
        {
            CFont::SetColor(CRGBA(0, 103, 0, fAlpha * 255.0f));
            sprintf(szTempString, "$~1~%d", m_DataCell[ndx].m_nIntegerValue0);
        }
        else if (m_DataCell[ndx].m_nIntegerValue1 == 1)
        {
            CFont::SetColor(CRGBA(93, 142, 190, fAlpha * 255.0f));
            sprintf(szTempString, "%d:%.2d", m_DataCell[ndx].m_nIntegerValue0 / 60,
                    m_DataCell[ndx].m_nIntegerValue0 % 60);
        }
        else
        {
            CFont::SetColor(CRGBA(93, 142, 190, fAlpha * 255.0f));
            sprintf(szTempString, "%d", m_DataCell[ndx].m_nIntegerValue0);
        }

        AsciiToGxtChar(szTempString, GxtTempString);

        CFont::SetOrientation(FO_RIGHT);
        CFont::PrintString(RectCell.right - RectCell.Width() * 0.03f,
                           RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f, GxtTempString);
        CFont::RenderFontBuffer();

        fTop += fCellHeight + fGap;
    }
}

void CWidgetRaceResults::RenderTitleText(CRect RectCell, float fAlpha)
{
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));

    float fTextScale = RectCell.Height() * 0.0325f;
    CFont::SetScale(fTextScale);

    float fWidth = CFont::GetStringWidth(TheText.Get(m_szTitle), true, false);
    float fWidthLimit = RectCell.Width() * 0.875f;

    if (fWidth > fWidthLimit)
        CFont::SetScale(fTextScale * (fWidthLimit / fWidth));

    CFont::PrintString(RectCell.GetCenter().x, RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                       TheText.Get(m_szTitle));
    CFont::RenderFontBuffer();
}

void CWidgetRaceResults::SetWidgetInfo2(int nValue0, int nValue1, int nValue2, int nValue3, char *pszText0,
                                        char *pszText1)
{
    int nCell = nValue0;

    if (nCell >= 0 && nCell < 5)
        m_DataCell[nCell] = SDataCell(pszText0, pszText1, nValue1, nValue2, nValue3);
}
