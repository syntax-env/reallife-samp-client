#include "WidgetRegionBasketBallJump.h"
#include "TouchInterface.h"

CWidgetRegionBasketBallJump::CWidgetRegionBasketBallJump(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, 0, HID_MAPPING_UNKNOWN)
{
    m_bTouched = false;
    m_nFlags |= WIDGET_FLAG_ENABLED_IN_CUTSCENE;
}

void CWidgetRegionBasketBallJump::Update()
{
    CWidgetRegion::Update();

    if (!CTouchInterface::IsTouchDown(m_nTouchIndex))
        m_bTouched = false;
}

void CWidgetRegionBasketBallJump::OnInitialTouch()
{
    CWidget::OnInitialTouch();
    m_bTouched = true;
}

bool CWidgetRegionBasketBallJump::IsTouched(CVector2D *pVecOut)
{
    return m_bTouched;
}
