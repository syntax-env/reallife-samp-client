#include "WidgetButtonDrop.h"

CWidgetButtonDrop::CWidgetButtonDrop(const char *pszSprite, const WidgetPosition &Position, HIDMapping Mapping)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED,
                    WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON, Mapping)
{
}
