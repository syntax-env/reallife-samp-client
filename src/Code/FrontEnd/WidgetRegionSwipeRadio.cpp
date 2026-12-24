#include "WidgetRegionSwipeRadio.h"
#include "HID.h"
#include <string.h>

CWidgetRegionSwipeRadio::CWidgetRegionSwipeRadio(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, 0, HID_MAPPING_UNKNOWN)
{
}

bool CWidgetRegionSwipeRadio::IsSwipedLeft()
{
#ifdef SAMP_BUILD
    return false;
#endif
    if (CHID::Replaces(HID_MAPPING_RADIO_PREV_STATION) == true)
        return CHID::IsReleased(HID_MAPPING_RADIO_PREV_STATION);

    if (CHID::Implements(HID_MAPPING_RADIO_PREV_STATION) == true && CHID::IsReleased(HID_MAPPING_RADIO_PREV_STATION))
        return true;

    return CWidget::IsSwipedLeft();
}

bool CWidgetRegionSwipeRadio::IsSwipedRight()
{
#ifdef SAMP_BUILD
    return false;
#endif
    if (CHID::Replaces(HID_MAPPING_RADIO_NEXT_STATION) == true)
        return CHID::IsReleased(HID_MAPPING_RADIO_NEXT_STATION);

    if (CHID::Implements(HID_MAPPING_RADIO_NEXT_STATION) == true && CHID::IsReleased(HID_MAPPING_RADIO_NEXT_STATION))
        return true;

    return CWidget::IsSwipedRight();
}

void CWidgetRegionSwipeRadio::DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha)
{
    if (strstr(pszCharacters, "widget_swipe_radio_up"))
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_RADIO_PREV_STATION, fX, fY, fHeight, nAlpha, false);
    else
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_RADIO_NEXT_STATION, fX, fY, fHeight, nAlpha, false);
}
