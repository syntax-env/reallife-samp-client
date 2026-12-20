#include "WidgetPool.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <string.h>

CWidgetPool::CWidgetPool(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
}

void CWidgetPool::Update()
{
    CWidget::Update();
    ManageAlpha();
}

void CWidgetPool::Draw()
{
    if (m_Color.alpha == 0)
        return;

    // the cells the script filled (SetWidgetInfo2): a label and an optional text, both text keys ("DUMMY" for none);
    // a cell without text shows its label centred
    int nDataCells = 0;
    for (int ndx = 0; ndx < 2; ndx++)
    {
        if (strlen(m_DataCell[ndx].m_szLabel) && strcasecmp(m_DataCell[ndx].m_szLabel, "DUMMY"))
            nDataCells++;
    }

    if (nDataCells == 0)
        return;

    float fGap = 1.0f;
    float fCellHeight = (m_RectScreen.Height() - fGap) / 2.0f;
    float fAlpha = m_Color.alpha / 255.0f;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetEdge(0);
    CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * 255.0f));
    CFont::SetWrapx(RsGlobal.screenWidth);
    CFont::SetCentreSize(RsGlobal.screenWidth);

    float fTextScale = fCellHeight * 0.0325f;
    CFont::SetScale(fTextScale);

    for (int ndx = 0; ndx < nDataCells; ndx++)
    {
        float fWidthLimit =
            ((strlen(m_DataCell[ndx].m_szText) && strcasecmp(m_DataCell[ndx].m_szText, "DUMMY")) ? 0.425f : 0.9f) *
            m_RectScreen.Width();

        if (strlen(m_DataCell[ndx].m_szLabel) && strcasecmp(m_DataCell[ndx].m_szLabel, "DUMMY"))
        {
            float fWidth = CFont::GetStringWidth(TheText.Get(m_DataCell[ndx].m_szLabel), true, false);

            if (fWidth > fWidthLimit)
            {
                fTextScale *= fWidthLimit / fWidth;
                CFont::SetScale(fTextScale);
            }
        }

        if (strlen(m_DataCell[ndx].m_szText) && strcasecmp(m_DataCell[ndx].m_szText, "DUMMY"))
        {
            float fWidth = CFont::GetStringWidth(TheText.Get(m_DataCell[ndx].m_szText), true, false);

            if (fWidth > fWidthLimit)
            {
                fTextScale *= fWidthLimit / fWidth;
                CFont::SetScale(fTextScale);
            }
        }
    }

    float fTop = m_RectScreen.bottom;

    for (int ndx = 0; ndx < nDataCells; ndx++)
    {
        CRect RectCell(m_RectScreen.left, fTop, m_RectScreen.right, fTop + fCellHeight);

        CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, fAlpha * 128.0f), CRGBA(0, 0, 0, fAlpha * 128.0f),
                            CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

        if (strlen(m_DataCell[ndx].m_szText) && strcasecmp(m_DataCell[ndx].m_szText, "DUMMY"))
        {
            CFont::SetOrientation(FO_LEFT);
            CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));
            CFont::PrintString(RectCell.left + RectCell.Width() * 0.03f,
                               RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                               TheText.Get(m_DataCell[ndx].m_szLabel));

            CFont::SetOrientation(FO_RIGHT);
            CFont::SetColor(CRGBA(93, 142, 190, fAlpha * 255.0f));
            CFont::PrintString(RectCell.right - RectCell.Width() * 0.03f,
                               RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                               TheText.Get(m_DataCell[ndx].m_szText));
            CFont::RenderFontBuffer();
        }
        else
        {
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetColor(CRGBA(93, 142, 190, fAlpha * 255.0f));
            CFont::PrintString(RectCell.GetCenter().x, RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                               TheText.Get(m_DataCell[ndx].m_szLabel));
        }

        fTop += fCellHeight + fGap;
    }
}

void CWidgetPool::SetWidgetInfo2(int nValue0, int nValue1, int nValue2, int nValue3, char *pszText0, char *pszText1)
{
    int nCell = nValue0;

    if (nCell >= 0 && nCell < 2)
        m_DataCell[nCell] = SDataCell(pszText0, pszText1, 0, 0, 0);
}
