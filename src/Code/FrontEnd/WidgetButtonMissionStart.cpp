#include "WidgetButtonMissionStart.h"
#include "TouchInterface.h"

CWidgetButtonMissionStart::CWidgetButtonMissionStart(const char *pszSprite, const WidgetPosition &Position,
                                                     HIDMapping Mapping)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED,
                    WIDGET_FLAG_PULSATE | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON, Mapping)
{
}

void CWidgetButtonMissionStart::Update()
{
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_BOMB) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_BOMB)->GetEnabled() == true)
        SetEnabled(false);

    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_GRAB) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_GRAB)->GetEnabled() == true)
        SetEnabled(false);

    CWidgetButton::Update();
}
