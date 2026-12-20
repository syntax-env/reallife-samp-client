#include "WidgetButtonRocket.h"

CWidgetButtonRocket::CWidgetButtonRocket(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_FLIGHT_SECONDARY_ATTACK)
{
}

void CWidgetButtonRocket::Update()
{
    CWidgetButton::Update();
}
