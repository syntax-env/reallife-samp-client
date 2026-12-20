#include "WidgetRegionArcadeStick.h"
#include "TouchInterface.h"

CWidgetRegionArcadeStick::CWidgetRegionArcadeStick(const char *pszSprite, const WidgetPosition &Position, int nFlags,
                                                   HIDMapping Mapping)
    : CWidgetRegion(pszSprite, Position, nFlags, Mapping)
{
    m_nCellX = m_nCellY = 1;
}

void CWidgetRegionArcadeStick::Update()
{
    CWidgetRegion::Update();
    ManageAlpha();
}

void CWidgetRegionArcadeStick::Draw()
{
    if (m_Color.alpha == 0)
        return;

    // the knob's cell in the sprite's 3 x 3 grid, by where the touch has moved from its anchor (1, 1 the centre)
    m_nCellX = m_nCellY = 1;

    if (CTouchInterface::IsTouchDown(m_nTouchIndex) == true && this == m_pInitialTouchWidget[m_nTouchIndex])
    {
        CVector2D vecAnchorToTouch = CTouchInterface::GetTouchPosition(m_nTouchIndex) - m_vecTouchAnchor[m_nTouchIndex];

        if (vecAnchorToTouch.x < m_RectScreen.Width() * -0.1f)
            m_nCellX = 0;
        if (vecAnchorToTouch.x > m_RectScreen.Width() * 0.1f)
            m_nCellX = 2;
        if (vecAnchorToTouch.y < m_RectScreen.Height() * -0.1f)
            m_nCellY = 0;
        if (vecAnchorToTouch.y > m_RectScreen.Height() * 0.1f)
            m_nCellY = 2;
    }

    float fScale = m_RectScreen.Height() * 0.75f;
    CRect RectJoystick(m_RectScreen.GetCenter().x - fScale * 0.5f, m_RectScreen.top - fScale,
                       fScale * 0.5f + m_RectScreen.GetCenter().x, m_RectScreen.top);

    m_Sprite.Draw(RectJoystick, m_Color, m_nCellX * 0.333f, m_nCellY * 0.333f, (m_nCellX + 1) * 0.333f,
                  m_nCellY * 0.333f, m_nCellX * 0.333f, (m_nCellY + 1) * 0.333f, (m_nCellX + 1) * 0.333f,
                  (m_nCellY + 1) * 0.333f);
}

void CWidgetRegionArcadeStick::GetWidgetValue2(float *pfValue0, float *pfValue1)
{
    *pfValue0 = m_nCellX;
    *pfValue1 = m_nCellY;
}

// the knob's colour
void CWidgetRegionArcadeStick::SetWidgetValue(float fValue)
{
    if (fValue == 0.0f)
        SetTexture(m_Sprite, (char *)"ArcadeJoystick_Knob", true);
    if (fValue == 1.0f)
        SetTexture(m_Sprite, (char *)"ArcadeJoystick_Knob_orange", true);
    if (fValue == 2.0f)
        SetTexture(m_Sprite, (char *)"ArcadeJoystick_Knob_Teal", true);
    if (fValue == 3.0f)
        SetTexture(m_Sprite, (char *)"ArcadeJoystick_Knob_white", true);
}
