#include "WidgetButtonAutoHydraulics.h"
#include "../Control/script.h"
#include "../Core/player.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/ModelIds.h"

CWidgetButtonAutoHydraulics::CWidgetButtonAutoHydraulics(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED,
                    WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON, HID_MAPPING_AUTO_HYDRAULICS)
{
    m_bIsPlayerOnAMission = false;
}

void CWidgetButtonAutoHydraulics::Update()
{
    CWidgetButton::Update();

    if (m_bIsPlayerOnAMission != CTheScripts::IsPlayerOnAMission() && CTheScripts::IsPlayerOnAMission())
        m_fUserData = 0.0f;

    m_bIsPlayerOnAMission = CTheScripts::IsPlayerOnAMission();

    if (CVehicle *pVeh = FindPlayerVehicle(-1, false))
    {
        // 531 and 525: the tractor and the tow truck
        if (pVeh->GetModelIndex() == MODEL_TRACTOR || pVeh->GetModelIndex() == MODEL_TOWTRUCK)
        {
            if (m_fUserData > 0.0f)
                SetTexture(m_Sprite, (char *)"menu_up", false);
            else
                SetTexture(m_Sprite, (char *)"menu_down", false);
        }
        else
        {
            if (m_fUserData > 0.0f)
                SetTexture(m_Sprite, (char *)"menu_down", false);
            else
                SetTexture(m_Sprite, (char *)"menu_up", false);
        }
    }
}
