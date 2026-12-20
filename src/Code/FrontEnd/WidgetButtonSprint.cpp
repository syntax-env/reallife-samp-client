#include "WidgetButtonSprint.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"

CWidgetButtonSprint::CWidgetButtonSprint(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ALLLOW_SLIDING_TOUCH, HID_MAPPING_SPRINT)
{
    SetFillSprite("sprint", 0.12f, 0.88f);
}

void CWidgetButtonSprint::Update()
{
    CWidgetButton::Update();

    if (FindPlayerPed(-1))
    {
        float fMaxSprintEnergy = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_SPRINT_ENERGY);
        float fMinSprintEnergy = -150.0f;

        m_fFillLevel = 1.0f - (FindPlayerPed(-1)->GetPlayerData()->m_fSprintEnergy - fMinSprintEnergy) /
                                  (fMaxSprintEnergy - fMinSprintEnergy);
        m_fFillLevel = CMaths::Max(CMaths::Min(m_fFillLevel, 1.0f), 0.0f);
    }
}

bool CWidgetButtonSprint::IsDoubleTapped()
{
    if (CHID::Implements(HID_MAPPING_JUMP) == true)
        return CHID::IsReleased(HID_MAPPING_JUMP);

    return CWidget::IsDoubleTapped();
}

void CWidgetButtonSprint::DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha)
{
    if (CHID::Implements(HID_MAPPING_SPRINT) == true)
    {
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_SPRINT, fX, fY, fHeight, nAlpha, false);
        return;
    }

    CWidgetButton::DrawHelpIcon(pszCharacters, fX, fY, fHeight, nAlpha);
}
