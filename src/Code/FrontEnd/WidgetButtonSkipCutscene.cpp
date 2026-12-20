#include "WidgetButtonSkipCutscene.h"

CWidgetButtonSkipCutscene::CWidgetButtonSkipCutscene(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED,
                    WIDGET_FLAG_ENABLED_IN_CUTSCENE | WIDGET_FLAG_ALT_INPUT_BACK, HID_MAPPING_SKIP_CUTSCENE)
{
}

void CWidgetButtonSkipCutscene::Update()
{
    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
    {
        m_nFlags &= ~WIDGET_FLAG_DRAW_HELP_ICON;
    }
    else
    {
        m_nFlags |= WIDGET_FLAG_DRAW_HELP_ICON;
    }

    CWidgetButton::Update();
}
