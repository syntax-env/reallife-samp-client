#include "WidgetRegionColorPicker.h"
#include "TouchInterface.h"

CWidgetRegionColorPicker::CWidgetRegionColorPicker(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
}

// the touched cell of an 8 x 8 grid, row by row from the top
float CWidgetRegionColorPicker::GetWidgetValue()
{
    if (IsTouched(NULL) == true)
    {
        float fPctX = (CTouchInterface::GetTouchPosition(m_nTouchIndex).x - m_RectScreen.left) / m_RectScreen.Width();
        float fPctY =
            (CTouchInterface::GetTouchPosition(m_nTouchIndex).y - m_RectScreen.bottom) / m_RectScreen.Height();

        int nColumn = fPctX * 8.0f;
        int nRow = fPctY * 8.0f;

        return nColumn + nRow * 8;
    }

    return 0.0f;
}
