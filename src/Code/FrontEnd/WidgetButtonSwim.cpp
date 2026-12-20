#include "WidgetButtonSwim.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"

CWidgetButtonSwim::CWidgetButtonSwim(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, WIDGET_FLAG_ALLLOW_SLIDING_TOUCH, HID_MAPPING_SPRINT)
{
    SetFillSprite("hud_swim", 0.25f, 0.8f);
}

void CWidgetButtonSwim::Update()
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
