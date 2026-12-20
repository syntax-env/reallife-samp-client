#include "WidgetRegionSprint.h"
#include "TouchInterface.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Floater.h"
#include "../skeleton/skeleton.h"

CWidgetRegionSprint::CWidgetRegionSprint(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, 0, HID_MAPPING_SPRINT)
{
    m_bTouched = false;
    m_nCornerAlpha = 0;
    SetTexture(mSpriteCorner, (char *)"CornerGradient", true);
    SetTexture(mSpriteCornerIcon, (char *)"sprint", true);
    m_nFlags |= WIDGET_FLAG_INPUT_FALLS_THROUGH;
}

void CWidgetRegionSprint::Update()
{
    CWidgetRegion::Update();

    // original bug: reads FindPlayerPed(-1) before the null tests below
    if (FindPlayerPed(-1)->GetPedIntelligence()->GetTaskSwim())
        SetTexture(mSpriteCornerIcon, (char *)"hud_swim", false);
    else
        SetTexture(mSpriteCornerIcon, (char *)"sprint", false);

    if (!CTouchInterface::IsTouchDown(m_nTouchIndex))
        m_bTouched = false;

    // the corner icon (0-100) fades in while the player moves holding the region, not under water
    if (m_bTouched)
    {
        if (FindPlayerPed(-1) && (FindPlayerPed(-1)->GetPadFromPlayer()->GetPedWalkLeftRight() ||
                                  FindPlayerPed(-1)->GetPadFromPlayer()->GetPedWalkUpDown()))
        {
            CVector vecMouthPos(0.0f, 0.0f, 0.1f);
            FindPlayerPed(-1)->GetTransformedBonePosition(vecMouthPos, BONETAG_HEAD, false);
            bool bUnderWater = vecMouthPos.z < mod_Buoyancy.GetWaterLevel();

            if (!bUnderWater)
                m_nCornerAlpha = CMaths::Min(m_nCornerAlpha + m_fElapsedTime * m_fFadeRate * 0.39f, 100.0f);
        }
        else
            m_nCornerAlpha = CMaths::Max(m_nCornerAlpha - m_fElapsedTime * m_fFadeRate * 0.69f, 0.0f);
    }
    else
        m_nCornerAlpha = CMaths::Max(m_nCornerAlpha - m_fElapsedTime * m_fFadeRate * 0.69f, 0.0f);

    if (FindPlayerPed(-1))
    {
        float fMinSprintEnergy = -150.0f;
        float fMaxSprintEnergy = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_SPRINT_ENERGY);
        m_fSprintEnergyPercentage = (FindPlayerPed(-1)->GetPlayerData()->m_fSprintEnergy - fMinSprintEnergy) /
                                    (fMaxSprintEnergy - fMinSprintEnergy);
    }
}

void CWidgetRegionSprint::OnInitialTouch()
{
    CWidget::OnInitialTouch();
    m_bTouched = true;
}

bool CWidgetRegionSprint::IsTouched(CVector2D *pVecOut)
{
    if (CHID::Implements(HID_MAPPING_SPRINT) == true)
        return CWidget::IsTouched(pVecOut);

    return m_bTouched;
}

bool CWidgetRegionSprint::IsDoubleTapped()
{
    if (CHID::Implements(HID_MAPPING_JUMP) == true)
        return CHID::IsReleased(HID_MAPPING_JUMP);

    return CWidget::IsDoubleTapped();
}

void CWidgetRegionSprint::Draw()
{
    CWidgetRegion::Draw();

    if (m_bEnabled && m_nCornerAlpha > 1)
    {
        CRect icon;

        float fWidth = RsGlobal.screenWidth * 0.1f;

        CVector2D vPos(RsGlobal.screenWidth - RsGlobal.screenWidth * 0.015f,
                       RsGlobal.screenHeight - RsGlobal.screenHeight * 0.02f);

        // the icon fills from the bottom with the sprint energy left: white for the energy, green for the rest
        icon.top = vPos.y;
        icon.top -= fWidth * (1.0 - m_fSprintEnergyPercentage);
        icon.bottom = icon.top - fWidth * m_fSprintEnergyPercentage;
        icon.right = vPos.x;
        icon.left = vPos.x - fWidth;

        mSpriteCornerIcon.Draw(icon, CRGBA(255, 255, 255, m_nCornerAlpha * 2.55f), 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                               m_fSprintEnergyPercentage, 1.0f, m_fSprintEnergyPercentage);

        icon.bottom = icon.top;
        icon.top = vPos.y;
        icon.right = vPos.x;
        icon.left = vPos.x - fWidth;

        mSpriteCornerIcon.Draw(icon, CRGBA(0x99, 0xcc, 0x99, m_nCornerAlpha * 2.55f), 0.0f, m_fSprintEnergyPercentage,
                               1.0f, m_fSprintEnergyPercentage, 0.0f, 1.0f, 1.0f, 1.0f);

        CRect rect;
        rect.right = RsGlobal.screenWidth;
        rect.top = RsGlobal.screenHeight;
        rect.left = RsGlobal.screenWidth - RsGlobal.screenWidth * 0.125f;
        rect.bottom = RsGlobal.screenHeight - RsGlobal.screenWidth * 0.125f;

        mSpriteCorner.Draw(rect, CRGBA(255, 255, 255, m_nCornerAlpha));
    }
}
