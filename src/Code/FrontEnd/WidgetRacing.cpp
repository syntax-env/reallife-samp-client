#include "WidgetRacing.h"
#include "hud.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>

CWidgetRacing::CWidgetRacing(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, 0, HID_MAPPING_UNKNOWN)
{
    m_nPlace = 0;
    m_nOpponents = 0;
    m_nCurrentLap = 0;
    m_nMaxLaps = 0;
    m_nTimeInSeconds = 0;
}

void CWidgetRacing::Update()
{
    if (CHud::bDrawingVitalStats)
        SetEnabled(false);

    CWidget::Update();
    ManageAlpha();
}

void CWidgetRacing::Draw()
{
    if (m_Color.alpha == 0)
        return;

    // position, lap (only in a race with laps) and time
    int nCells;
    if (m_nMaxLaps)
        nCells = 3;
    else
        nCells = 2;

    float fGap = 1.0f;
    float fCellHeight = (m_RectScreen.Height() - fGap * 2.0f) / 3.0f;
    float fAlpha = m_Color.alpha / 255.0f;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetEdge(0);
    CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));
    CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * 255.0f));
    CFont::SetWrapx(RsGlobal.screenWidth);

    float fTextScale = fCellHeight * 0.0325f;
    CFont::SetScale(fTextScale);

    float fWidthLimit = m_RectScreen.Width() * 0.6125f;

    float fWidth = CFont::GetStringWidth(TheText.Get("RAC_PTN"), true, false);
    if (fWidth > fWidthLimit)
    {
        fTextScale *= fWidthLimit / fWidth;
        CFont::SetScale(fTextScale);
    }

    fWidth = CFont::GetStringWidth(TheText.Get("RAC_LAP"), true, false);
    if (fWidth > fWidthLimit)
    {
        fTextScale *= fWidthLimit / fWidth;
        CFont::SetScale(fTextScale);
    }

    fWidth = CFont::GetStringWidth(TheText.Get("RAC_TIM"), true, false);
    if (fWidth > fWidthLimit)
    {
        fTextScale *= fWidthLimit / fWidth;
        CFont::SetScale(fTextScale);
    }

    float fTop = m_RectScreen.bottom;

    for (int ndx = 0; ndx < nCells; ndx++)
    {
        CRect RectCell(m_RectScreen.left, fTop, m_RectScreen.right, fTop + fCellHeight);

        CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, fAlpha * 128.0f), CRGBA(0, 0, 0, fAlpha * 128.0f),
                            CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

        char szTempString[256];

        if (nCells == 3)
        {
            switch (ndx)
            {
            case 0:
                sprintf(szTempString, "~f~%d~w~/%d", m_nPlace, m_nOpponents);
                RenderRowText("RAC_PTN", RectCell, szTempString, fTextScale);
                break;
            case 1:
                sprintf(szTempString, "~f~%d~w~/%d", m_nCurrentLap, m_nMaxLaps);
                RenderRowText("RAC_LAP", RectCell, szTempString, fTextScale);
                break;
            case 2:
                sprintf(szTempString, "%d:%.2d", m_nTimeInSeconds / 60, m_nTimeInSeconds % 60);
                RenderRowText("RAC_TIM", RectCell, szTempString, fTextScale);
                break;
            }
        }
        else
        {
            switch (ndx)
            {
            case 0:
                sprintf(szTempString, "~f~%d~w~/%d", m_nPlace, m_nOpponents);
                RenderRowText("RAC_PTN", RectCell, szTempString, fTextScale);
                break;
            case 1:
                sprintf(szTempString, "%d:%.2d", m_nTimeInSeconds / 60, m_nTimeInSeconds % 60);
                RenderRowText("RAC_TIM", RectCell, szTempString, fTextScale);
                break;
            }
        }

        fTop += fCellHeight + fGap;
    }
}

void CWidgetRacing::RenderRowText(const char *pszTitle, CRect RectCell, const char *pszStat, float fTextScale)
{
    CFont::SetScale(fTextScale);
    CFont::SetOrientation(FO_LEFT);
    CFont::PrintString(RectCell.left + RectCell.Width() * 0.03f,
                       RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f, TheText.Get(pszTitle));

    GxtChar GxtTempString[256];
    AsciiToGxtChar(pszStat, GxtTempString);

    float fWidth = CFont::GetStringWidth(GxtTempString, true, false);
    float fWidthLimit = RectCell.Width() * 0.275f;

    if (fWidth > fWidthLimit)
        CFont::SetScale(fWidthLimit / fWidth * fTextScale);

    CFont::SetOrientation(FO_RIGHT);
    CFont::PrintString(RectCell.right - RectCell.Width() * 0.03f,
                       RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f, GxtTempString);
    CFont::RenderFontBuffer();
}

void CWidgetRacing::SetWidgetValue2(float fValue0, float fValue1)
{
    m_nCurrentLap = fValue0;
    m_nMaxLaps = fValue1;
}

void CWidgetRacing::SetWidgetValue3(float fValue0, float fValue1, float fValue2)
{
    m_nPlace = fValue0;
    m_nOpponents = fValue1;
    m_nTimeInSeconds = fValue2;
}
