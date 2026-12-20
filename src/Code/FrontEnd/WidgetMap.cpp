#include "WidgetMap.h"
#include "TouchInterface.h"

CWidgetMap::CWidgetMap(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
}

bool CWidgetMap::IsTouched(CVector2D *pVecOut)
{
    if (pVecOut)
        *pVecOut = CTouchInterface::GetTouchDelta(m_nTouchIndex);

    return this == m_pInitialTouchWidget[m_nTouchIndex];
}
