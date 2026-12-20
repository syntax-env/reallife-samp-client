#include "WidgetRegionPoolBallInHand.h"
#include "TouchInterface.h"
#include "../Maths/Vector.h"
#include "../Renderer/Sprite.h"

CWidgetRegionPoolBallInHand::CWidgetRegionPoolBallInHand(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
}

void CWidgetRegionPoolBallInHand::GetWidgetValue2(float *pfValue0, float *pfValue1)
{
    *pfValue0 = CTouchInterface::GetTouchDelta(m_nTouchIndex).x * 0.2 * (1024.0f / GetScreenWidth());
    *pfValue1 = CTouchInterface::GetTouchDelta(m_nTouchIndex).y * -0.2 * (1024.0f / GetScreenWidth());
}

bool CWidgetRegionPoolBallInHand::IsTouched(CVector2D *pVecOut)
{
    return this == m_pInitialTouchWidget[m_nTouchIndex];
}

void CWidgetRegionPoolBallInHand::SetWidgetValue3(float fValue0, float fValue1, float fValue2)
{
    CVector ScreenCoors(0.0f, 0.0f, 0.0f);
    CSprite::CalcScreenCoors(CVector(fValue0, fValue1, fValue2), &ScreenCoors, NULL, NULL, true, true);

    // centred on the ball's screen position (width and height swapped: the same for a square widget)
    SetScreenRect(CRect(ScreenCoors.x - m_RectScreen.Width() * 0.5f, ScreenCoors.y - m_RectScreen.Width() * 0.5f,
                        ScreenCoors.x + m_RectScreen.Height() * 0.5f, ScreenCoors.y + m_RectScreen.Height() * 0.5f));
}
