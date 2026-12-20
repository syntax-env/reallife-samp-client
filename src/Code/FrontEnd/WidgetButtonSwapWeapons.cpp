#include "WidgetButtonSwapWeapons.h"
#include "TouchInterface.h"
#include "../Control/gamelogic.h"

CWidgetButtonSwapWeapons::CWidgetButtonSwapWeapons(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED,
                    WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID | WIDGET_FLAG_DRAW_HELP_ICON,
                    HID_MAPPING_SWAP_WEAPONS_AND_PURCHASE)
{
}

void CWidgetButtonSwapWeapons::Update()
{
    float fOriginX = 0.0f, fOriginY = 0.0f, fScaleX = 0.0f, fScaleY = 0.0f;

    if (CGameLogic::IsCoopGameGoingOn() == true)
        CTouchInterface::GetWidgetPosition(CTouchInterface::WIDGET_POSITION_TARGETING_AND_ATTACK, fOriginX, fOriginY,
                                           fScaleX, fScaleY);
    else
        CTouchInterface::GetWidgetPosition(CTouchInterface::WIDGET_POSITION_SWAP_WEAPONS, fOriginX, fOriginY, fScaleX,
                                           fScaleY);

    SetOriginAndScale(fOriginX, fOriginY, fScaleX, fScaleY);

    CWidgetButton::Update();
}
