#include "WidgetRouletteSpin.h"
#include "../Renderer/font.h"
#include <stdio.h>

CWidgetRouletteSpin::CWidgetRouletteSpin()
    : CWidget(NULL, WidgetPosition(), WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_DRAW_AFTER_FADE,
              HID_MAPPING_UNKNOWN)
{
    m_nBallNumber = 0;
    SetTexture(m_SpriteBallColor, (char *)"roulred", true);
}

void CWidgetRouletteSpin::Update()
{
    CWidget::Update();
    ManageAlpha();
}

void CWidgetRouletteSpin::Draw()
{
    if (m_Color.alpha == 0)
        return;

    m_SpriteBallColor.Draw(m_RectScreen, m_Color);

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetEdge(0);
    CFont::SetColor(CRGBA(255, 255, 255, m_Color.alpha));
    CFont::SetScale(m_RectScreen.Height() * 0.0175f);

    GxtChar String[256];
    char szNumber[256];
    sprintf(szNumber, "%d", m_nBallNumber);
    AsciiToGxtChar(szNumber, String);

    CFont::PrintString(m_RectScreen.GetCenter().x, m_RectScreen.GetCenter().y - CFont::GetHeight(false) * 0.5f, String);
}

// fValue0 is the ball's colour (1 black, 2 red, 3 green), fValue1 its number
void CWidgetRouletteSpin::SetWidgetValue2(float fValue0, float fValue1)
{
    if (fValue0 == 1.0f)
        SetTexture(m_SpriteBallColor, (char *)"roulbla", true);
    if (fValue0 == 2.0f)
        SetTexture(m_SpriteBallColor, (char *)"roulred", true);
    if (fValue0 == 3.0f)
        SetTexture(m_SpriteBallColor, (char *)"roulgre", true);

    m_nBallNumber = fValue1;
}
