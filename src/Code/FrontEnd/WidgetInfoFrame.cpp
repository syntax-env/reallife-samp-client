#include "WidgetInfoFrame.h"
#include "hud.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>

CWidgetInfoFrame *CWidgetInfoFrame::m_pChainHead;
CWidgetInfoFrame *CWidgetInfoFrame::m_pChainTail;

CWidgetInfoFrame::CWidgetInfoFrame(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE, HID_MAPPING_UNKNOWN)
{
    m_pPrev = m_pChainTail;
    m_pNext = NULL;

    if (m_pChainTail == NULL)
        m_pChainHead = this;
    else
        m_pChainTail->m_pNext = this;

    m_pChainTail = this;

    TextLabel[0] = '\0';
    m_nValue = 0;
    m_bHasTitle = false;
    m_bIsPercentage = false;
    m_bIsTime = false;
    m_bIsNumber = false;
    m_nColorType = WHITE;
}

CWidgetInfoFrame::~CWidgetInfoFrame()
{
    if (m_pPrev == NULL)
        m_pChainHead = m_pNext;
    else
        m_pPrev->m_pNext = m_pNext;

    if (m_pNext == NULL)
        m_pChainTail = m_pPrev;
    else
        m_pNext->m_pPrev = m_pPrev;
}

void CWidgetInfoFrame::Update()
{
    if (CHud::bDrawingVitalStats)
        SetEnabled(false);

    CWidget::Update();
    ManageAlpha();
}

void CWidgetInfoFrame::Draw()
{
    if (m_Color.alpha == 0)
        return;

    float fCellHeight = m_RectScreen.Height();
    float fTop = m_RectScreen.bottom;
    float fAlpha = m_Color.alpha / 255.0f;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetEdge(0);
    CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));
    CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * 255.0f));

    float fTextScale = fCellHeight * 0.02f;
    CFont::SetScale(fTextScale);

    float fWidthLimit = m_RectScreen.Width() * 0.6125f;
    float fWidth = CFont::GetStringWidth(TheText.Get(TextLabel), true, false);

    if (fWidth > fWidthLimit)
    {
        fTextScale *= fWidthLimit / fWidth;
        CFont::SetScale(fTextScale);
    }

    CRect RectCell(m_RectScreen.left, fTop, m_RectScreen.right, fTop + fCellHeight);
    CSprite2d::DrawRect(RectCell, CRGBA(0, 0, 0, fAlpha * 100.0f), CRGBA(0, 0, 0, fAlpha * 100.0f),
                        CRGBA(0, 0, 0, fAlpha * 255.0f), CRGBA(0, 0, 0, fAlpha * 255.0f));

    char szTempString[256];
    GxtChar *pTemp = TheText.Get(TextLabel);

    if (m_bIsTime)
        sprintf(szTempString, "%d:%.2d", m_nValue / 60, m_nValue % 60);
    else if (m_bIsPercentage)
        sprintf(szTempString, "%d%%", m_nValue);
    else
        sprintf(szTempString, "%d", m_nValue);

    if (m_bHasTitle)
        RenderRowText(RectCell, szTempString, fTextScale);
}

void CWidgetInfoFrame::RenderRowText(CRect RectCell, const char *pszStat, float fTextScale)
{
    CFont::SetWrapx(RsGlobal.screenWidth);
    CFont::SetScale(fTextScale);
    CFont::SetOrientation(FO_LEFT);
    CFont::PrintString(RectCell.left + RectCell.Width() * 0.055f,
                       RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f, TheText.Get(TextLabel));

    if (m_bIsPercentage || m_bIsTime || m_bIsNumber)
    {
        float fAlpha = m_Color.alpha / 255.0f;

        switch (m_nColorType)
        {
        case BLUE:
            CFont::SetColor(CRGBA(93, 142, 190, fAlpha * 255.0f));
            break;
        case GREEN:
        case MONEY:
            CFont::SetColor(CRGBA(154, 204, 151, fAlpha * 255.0f));
            break;
        case RED:
            CFont::SetColor(CRGBA(255, 0, 0, fAlpha * 255.0f));
            break;
        }

        char szTempString[256];
        if (m_nColorType == MONEY)
            sprintf(szTempString, "$~1~%s", pszStat);
        else
            strcpy(szTempString, pszStat);

        GxtChar GxtTempString[256];
        AsciiToGxtChar(szTempString, GxtTempString);

        float fWidth = CFont::GetStringWidth(GxtTempString, true, false);
        float fWidthLimit = RectCell.Width() * 0.275f;

        if (fWidth > fWidthLimit)
            CFont::SetScale(fWidthLimit / fWidth * fTextScale);

        CFont::SetOrientation(FO_RIGHT);
        CFont::PrintString(RectCell.right - RectCell.Width() * 0.052f,
                           RectCell.GetCenter().y - CFont::GetHeight(false) * 0.5f, GxtTempString);
        CFont::RenderFontBuffer();
    }
}

void CWidgetInfoFrame::SetWidgetInfo(char *pszText, float fValue, bool bTitle, bool bPercentage, bool bTime,
                                     bool bNumber, int nColor)
{
    strcpy(TextLabel, pszText);
    m_nValue = bTime ? fValue / 1000.0f : fValue;
    m_bHasTitle = bTitle;
    m_bIsPercentage = bPercentage;
    m_bIsTime = bTime;
    m_bIsNumber = bNumber;
    m_nColorType = nColor;

    // the frame stays up for two frames unless it's set again (CWidget::DecrementFrameCount disables it at 0)
    m_nFrameCount = 2;
}

bool CWidgetInfoFrame::AnyObjectEnabled()
{
    CWidgetInfoFrame *pObject = m_pChainHead;
    while (pObject)
    {
        if (pObject->GetEnabled() == true)
            return true;
        pObject = pObject->m_pNext;
    }

    return false;
}
