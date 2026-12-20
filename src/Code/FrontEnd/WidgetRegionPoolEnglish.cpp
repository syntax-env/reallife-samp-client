#include "WidgetRegionPoolEnglish.h"
#include "TouchInterface.h"

CWidgetRegionPoolEnglish::CWidgetRegionPoolEnglish(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
}

void CWidgetRegionPoolEnglish::GetWidgetValue2(float *pfValue0, float *pfValue1)
{
    *pfValue0 = CTouchInterface::GetTouchDelta(m_nTouchIndex).x;
    *pfValue1 = CTouchInterface::GetTouchDelta(m_nTouchIndex).y;
}

bool CWidgetRegionPoolEnglish::IsTouched(CVector2D *pVecOut)
{
    return this == m_pInitialTouchWidget[m_nTouchIndex];
}
