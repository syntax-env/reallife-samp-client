#include "WidgetWager.h"
#include "TouchInterface.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Text/text.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

CWidgetWager::CWidgetWager(const char *pszSprite, const WidgetPosition &WidgetPos)
    : CWidget(pszSprite, WidgetPos, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
    strcpy(m_szTitle, "WAGER1");

    m_bExtraCell = false;

    for (int ndx = 0; ndx < 4; ndx++)
        m_DataCell[ndx] = SDataCell(NULL, NULL, 0, 0, 0);
}

void CWidgetWager::Update()
{
    CWidget::Update();
    ManageAlpha();
}

void CWidgetWager::Draw()
{
    if (m_Color.alpha == 0)
        return;

    int nDataCells = 0;

    for (int ndx = 0; ndx < 4; ndx++)
    {
        if (strlen(m_DataCell[ndx].m_szLabel) && strcasecmp(m_DataCell[ndx].m_szLabel, "DUMMY"))
            nDataCells++;
    }

    if (nDataCells == 0)
        return;

    float fGap = 1.0f;
    float fCellHeight = (m_RectScreen.Height() - fGap * nDataCells) / 5.25f;
    float fBottom = m_RectScreen.top;
    float fAlpha = m_Color.alpha / 255.0f;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetEdge(0);
    CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * 255.0f));

    float fTextScale = fCellHeight * 0.0175f;
    CFont::SetScale(fTextScale);

    for (int ndx = 0; ndx < nDataCells; ndx++)
    {
        float fWidthLimit = m_RectScreen.Width() - m_RectScreen.Width() * 0.0675f * 2.0f;

        float fWidth = CFont::GetStringWidth(TheText.Get(m_DataCell[ndx].m_szLabel), true, false);

        if (fWidth > fWidthLimit)
        {
            fTextScale *= fWidthLimit / fWidth;
            CFont::SetScale(fTextScale);
        }

        if (strlen(m_DataCell[ndx].m_szLabel) && strcasecmp(m_DataCell[ndx].m_szText, "DUMMY"))
            fWidth = CFont::GetStringWidth(TheText.Get(m_DataCell[ndx].m_szText), true, false);
        else
        {
            char szTempString[256];
            GxtChar GxtTempString[256];

            if (m_DataCell[ndx].m_nColor == 1)
                sprintf(szTempString, "$~1~%d", m_DataCell[ndx].m_nIntegerValue0);
            else
                sprintf(szTempString, "%d", m_DataCell[ndx].m_nIntegerValue0);

            AsciiToGxtChar(szTempString, GxtTempString);

            fWidth = CFont::GetStringWidth(GxtTempString, true, false);
        }

        if (fWidth > fWidthLimit)
        {
            fTextScale *= fWidthLimit / fWidth;
            CFont::SetScale(fTextScale);
        }
    }

    if (m_bExtraCell)
    {
        CRect RectRoulette(m_RectScreen.left, fBottom - fCellHeight * 2.5f, m_RectScreen.right, fBottom);
        CSprite2d::DrawRect(RectRoulette, CRGBA(0, 0, 0, fAlpha * 128.0f), CRGBA(0, 0, 0, fAlpha * 128.0f),
                            CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

        float fSize = RectRoulette.Height() * 0.425f;
        float fPadding = RectRoulette.Height() * 0.05f;

        if (CWidget *pWidget = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ROULETTE_LEFT))
            pWidget->SetScreenRect(CRect(RectRoulette.left + fPadding, RectRoulette.GetCenter().y - fSize * 0.5f,
                                         RectRoulette.left + fPadding + fSize,
                                         RectRoulette.GetCenter().y + fSize * 0.5f));

        if (CWidget *pWidget = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ROULETTE_RIGHT))
            pWidget->SetScreenRect(CRect(RectRoulette.right - fPadding - fSize,
                                         RectRoulette.GetCenter().y - fSize * 0.5f, RectRoulette.right - fPadding,
                                         RectRoulette.GetCenter().y + fSize * 0.5f));

        if (CWidget *pWidget = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ROULETTE_UP))
            pWidget->SetScreenRect(CRect(RectRoulette.GetCenter().x - fSize * 0.5f, RectRoulette.bottom + fPadding,
                                         RectRoulette.GetCenter().x + fSize * 0.5f,
                                         RectRoulette.bottom + fPadding + fSize));

        if (CWidget *pWidget = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ROULETTE_DOWN))
            pWidget->SetScreenRect(CRect(RectRoulette.GetCenter().x - fSize * 0.5f, RectRoulette.top - fPadding - fSize,
                                         RectRoulette.GetCenter().x + fSize * 0.5f, RectRoulette.top - fPadding));

        fSize = RectRoulette.Height() * 0.85f;

        if (CWidget *pWidget = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ROULETTE_SPIN))
            pWidget->SetScreenRect(
                CRect(RectRoulette.GetCenter().x - fSize * 0.5f, RectRoulette.GetCenter().y - fSize * 0.5f,
                      RectRoulette.GetCenter().x + fSize * 0.5f, RectRoulette.GetCenter().y + fSize * 0.5f));

        fBottom -= fCellHeight * 2.5f;
    }

    char szTempString[256];
    GxtChar GxtTempString[256];

    for (int ndx = nDataCells - 1; ndx >= 0; ndx--)
    {
        CRect RectCell(m_RectScreen.left, fBottom - fCellHeight, m_RectScreen.right, fBottom);
        CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, fAlpha * 128.0f), CRGBA(0, 0, 0, fAlpha * 128.0f),
                            CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

        if (strlen(m_DataCell[ndx].m_szLabel) && strcasecmp(m_DataCell[ndx].m_szText, "DUMMY"))
        {
            if (!strcasecmp(m_DataCell[ndx].m_szText, "BJ_OR2"))
            {
                char szTempString[256];
                sprintf(szTempString, "%d/%d", m_DataCell[ndx].m_nIntegerValue0, m_DataCell[ndx].m_nIntegerValue1);
                AsciiToGxtChar(szTempString, GxtTempString);
                RenderRowText(TheText.Get(m_DataCell[ndx].m_szLabel), GxtTempString, RectCell, m_DataCell[ndx].m_nColor,
                              fAlpha);
            }
            else
                RenderRowText(TheText.Get(m_DataCell[ndx].m_szLabel), TheText.Get(m_DataCell[ndx].m_szText), RectCell,
                              m_DataCell[ndx].m_nColor, fAlpha);
        }
        else
        {
            if (m_DataCell[ndx].m_nColor == 1)
                sprintf(szTempString, "$~1~%d", m_DataCell[ndx].m_nIntegerValue0);
            else
                sprintf(szTempString, "%d", m_DataCell[ndx].m_nIntegerValue0);

            AsciiToGxtChar(szTempString, GxtTempString);

            RenderRowText(TheText.Get(m_DataCell[ndx].m_szLabel), GxtTempString, RectCell, m_DataCell[ndx].m_nColor,
                          fAlpha);
        }

        fBottom -= fCellHeight + fGap;
    }

    CRect RectCell(m_RectScreen.left, fBottom - fCellHeight * 1.25f, m_RectScreen.right, fBottom);
    CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, fAlpha * 128.0f), CRGBA(0, 0, 0, fAlpha * 128.0f),
                        CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

    RenderTitleText(RectCell, fAlpha);
}

void CWidgetWager::RenderTitleText(CRect RectCell, float fAlpha)
{
    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));

    float fTextScale = RectCell.Height() * 0.0325f;
    CFont::SetScale(fTextScale);

    float fWidth = CFont::GetStringWidth(TheText.Get(m_szTitle), true, false);
    float fWidthLimit = RectCell.Width() * 0.875f;

    if (fWidth > fWidthLimit)
    {
        fTextScale *= fWidthLimit / fWidth;
        CFont::SetScale(fTextScale);
    }

    CFont::PrintString(RectCell.left + RectCell.Width() * 0.0675f,
                       RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f, TheText.Get(m_szTitle));
    CFont::RenderFontBuffer();
}

void CWidgetWager::RenderRowText(GxtChar *pGxtTop, GxtChar *pGxtBottom, CRect RectCell, int nColorIndex, float fAlpha)
{
    CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));
    CFont::PrintString(RectCell.left + RectCell.Width() * 0.0675f,
                       RectCell.GetCenter().y - CFont::GetHeight(false) * 1.25f, pGxtTop);
    CFont::RenderFontBuffer();

    // the value's colour: 1 green (money, as the "$~1~" prefix in Draw), 2 blue, else white
    CRGBA Color(255, 255, 255, 255);

    if (nColorIndex == 1)
        Color = CRGBA(0, 103, 0, 255);
    else if (nColorIndex == 2)
        Color = CRGBA(93, 142, 190, 255);

    CFont::SetColor(CRGBA(Color.red, Color.green, Color.blue, Color.alpha * fAlpha));
    CFont::PrintString(RectCell.left + RectCell.Width() * 0.0675f,
                       RectCell.GetCenter().y + CFont::GetHeight(false) * 0.25f, pGxtBottom);
    CFont::RenderFontBuffer();
}

void CWidgetWager::SetWidgetInfo2(int nValue0, int nValue1, int nValue2, int nValue3, char *pszText0, char *pszText1)
{
    int nCell = nValue0;

    if (nCell >= 0 && nCell < 4)
        m_DataCell[nCell] = SDataCell(pszText0, pszText1, nValue1, nValue2, nValue3);
}
