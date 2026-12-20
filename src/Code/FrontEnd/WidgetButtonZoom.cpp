#include "WidgetButtonZoom.h"

CWidgetButtonZoom::CWidgetButtonZoom(const char *pszSprite, const WidgetPosition &Position, HIDMapping Mapping)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED,
                    WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON, Mapping)
{
}

void CWidgetButtonZoom::Update()
{
    CWidgetButton::Update();

    m_nFlags |= WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON;

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        m_nFlags &= ~(WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON);
}
