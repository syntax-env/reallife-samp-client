#include "WidgetButtonHelpText.h"

CWidgetButtonHelpText::CWidgetButtonHelpText(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ENABLED_IN_CUTSCENE, HID_MAPPING_UNKNOWN)
{
}
