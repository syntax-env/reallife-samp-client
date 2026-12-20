#include "WidgetButtonHorn.h"
#include "TouchInterface.h"
#include "../Control/script.h"
#include <string.h>

CWidgetButtonHorn::CWidgetButtonHorn(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_HORN)
{
    SetupPositionAndScale();
}

static bool bRhythm;
static bool bOldRhythm;

void CWidgetButtonHorn::Update()
{
    CWidgetButton::Update();

    // The lowrider bounce minigame moves the horn button out of its way
    bRhythm = strcmp(CTheScripts::pActiveScripts->ScriptName, "lowgame") == 0;

    if (bRhythm != bOldRhythm)
        SetupPositionAndScale();

    bOldRhythm = bRhythm;
}

void CWidgetButtonHorn::SetupPositionAndScale()
{
    float fOriginX = 0.0f, fOriginY = 0.0f, fScaleX = 0.0f, fScaleY = 0.0f;
    CTouchInterface::GetWidgetPosition(bRhythm ? CTouchInterface::WIDGET_POSITION_HORN_ALT
                                               : CTouchInterface::WIDGET_POSITION_HORN,
                                       fOriginX, fOriginY, fScaleX, fScaleY);
    SetOriginAndScale(fOriginX, fOriginY, fScaleX, fScaleY);
}
