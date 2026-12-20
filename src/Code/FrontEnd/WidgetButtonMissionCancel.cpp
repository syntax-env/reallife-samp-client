#include "WidgetButtonMissionCancel.h"
#include "TouchInterface.h"
#include "../Control/script.h"
#include <string.h>

CWidgetButtonMissionCancel::CWidgetButtonMissionCancel(const char *pszSprite, const WidgetPosition &Position,
                                                       HIDMapping Mapping)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED,
                    WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON | WIDGET_FLAG_ALT_INPUT_BACK,
                    Mapping)
{
}

void CWidgetButtonMissionCancel::Update()
{
    CWidgetButton::Update();

    CTouchInterface::GetWidgetPosition(CTouchInterface::WIDGET_POSITION_MISSION_START_AND_MISSION_CANCEL, m_fOriginX,
                                       m_fOriginY, m_fScaleX, m_fScaleY);

    SetTexture(m_Sprite, (char *)"hud_x", false);

    // In the basketball and shooting range minigames the button quits them (drawn as the drop icon); the shooting
    // range has it where the enter-car button goes

    if (CTheScripts::pActiveScripts && (strcmp(CTheScripts::pActiveScripts->ScriptName, "bball") == 0 ||
                                        strcmp(CTheScripts::pActiveScripts->ScriptName, "bbchal") == 0 ||
                                        strcmp(CTheScripts::pActiveScripts->ScriptName, "shrange") == 0))
        SetTexture(m_Sprite, (char *)"hud_drop_jetpack", false);

    if (CTheScripts::pActiveScripts && strcmp(CTheScripts::pActiveScripts->ScriptName, "shrange") == 0)
        CTouchInterface::GetWidgetPosition(CTouchInterface::WIDGET_POSITION_ENTER_CAR, m_fOriginX, m_fOriginY,
                                           m_fScaleX, m_fScaleY);
}
