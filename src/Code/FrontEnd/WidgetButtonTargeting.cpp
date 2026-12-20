#include "WidgetButtonTargeting.h"

CWidgetButtonTargeting::CWidgetButtonTargeting(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_ENTER_AND_EXIT_TARGETING)
{
}

void CWidgetButtonTargeting::Update()
{
    CWidgetButton::Update();
}
