#include "WidgetVitalStats.h"
#include "../Core/Clock.h"
#include "../Core/Debug.h"
#include "../Core/Stats.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include <stdio.h>
#include <strings.h>

CWidgetVitalStats::CWidgetVitalStats(const char *pszSprite, const WidgetPosition &WidgetPos)
    : CWidget(pszSprite, WidgetPos, 0, HID_MAPPING_UNKNOWN)
{
    m_fFadeRate = 2048.0f;
}

void CWidgetVitalStats::Update()
{
    CWidget::Update();
    ManageAlpha();
}

void CWidgetVitalStats::Draw()
{
    if (m_Color.alpha == 0)
        return;

    eWeaponType CurrentWeaponType =
        FindPlayerPed(-1) ? FindPlayerPed(-1)->GetWeapon()->GetWeaponType() : WEAPONTYPE_UNARMED;

    if (CurrentWeaponType == WEAPONTYPE_TEC9)
        CurrentWeaponType = WEAPONTYPE_MICRO_UZI;

    int nItemsToDraw = 5;

    const char *pszStrings[6] = {"STAT068", "STAT022", "STAT023", "STAT021", "STAT025", "STAT225"};

    // the rows' float stats; in a vehicle the second shows its driving skill instead of stamina, and the sixth row
    // (shown only when swimming or holding a gun) the breath or the current weapon's skill
    int nStats[6] = {RESPECT_TOTAL, STAMINA, BODY_MUSCLE, FAT, SEX_APPEAL, UNDERWATER_BREATH_STAMINA};

    if (FindPlayerVehicle(-1, false))
    {
        if (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_PLANE ||
            FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_HELI)
        {
            pszStrings[1] = "STAT223";
            nStats[1] = FLYING_SKILL;
        }
        else if (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BIKE)
        {
            pszStrings[1] = "STAT229";
            nStats[1] = BIKE_SKILL;
        }
        else if (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BMX)
        {
            pszStrings[1] = "STAT230";
            nStats[1] = CYCLE_SKILL;
        }
        else
        {
            pszStrings[1] = "STAT160";
            nStats[1] = DRIVING_SKILL;
        }
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedIntelligence()->GetTaskSwim())
    {
        pszStrings[5] = "STAT225";
        nItemsToDraw = 6;
    }
    else if (CurrentWeaponType >= WEAPONTYPE_PISTOL && CurrentWeaponType <= WEAPONTYPE_TEC9)
    {
        pszStrings[5] = "CURWSKL";
        nItemsToDraw = 6;
    }

    float fAlpha = m_Color.alpha / 255.0f;

    CRect RectTitle(m_RectScreen.left, m_RectScreen.bottom, m_RectScreen.right,
                    m_RectScreen.bottom + m_RectScreen.Height() * 0.2f);
    CSprite2d::DrawRect(RectTitle, CRGBA(0, 0, 0, fAlpha * 120.0f), CRGBA(0, 0, 0, fAlpha * 120.0f),
                        CRGBA(0, 0, 0, fAlpha * 220.0f), CRGBA(0, 0, 0, fAlpha * 220.0f));

    float fGap = CMaths::Max(m_RectScreen.Height() * 0.01f, 2.0f);
    CRect RectClient(m_RectScreen.left, RectTitle.top + fGap, m_RectScreen.right,
                     RectTitle.top + fGap + nItemsToDraw / 6.0f * m_RectScreen.Height());
    CSprite2d::DrawRect(RectClient, CRGBA(0, 0, 0, fAlpha * 120.0f), CRGBA(0, 0, 0, fAlpha * 120.0f),
                        CRGBA(0, 0, 0, fAlpha * 220.0f), CRGBA(0, 0, 0, fAlpha * 220.0f));

    float fEdge = RectClient.Height() * 0.075f;

    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetEdge(1);
    CFont::SetColor(CRGBA(255, 255, 255, fAlpha * 255.0f));
    CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * 255.0f));
    CFont::SetProportional(true);

    CFont::SetScale(RectTitle.Height() * 0.035f);

    CFont::PrintString(RectTitle.left + fEdge, RectTitle.GetCenter().y - CFont::GetHeight(false) * 0.5f,
                       TheText.Get("FEH_STA"));
    CFont::RenderFontBuffer();

    CFont::SetOrientation(FO_RIGHT);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetScale(RectTitle.Height() * 0.0275f);

    sprintf(gString, "DAY_%d", CClock::CurrentDay);
    GxtChar *gxtDayName = TheText.Get(gString);

    CFont::PrintString(RectTitle.right - fEdge, RectTitle.GetCenter().y - CFont::GetHeight(false) * 0.5f, gxtDayName);
    CFont::RenderFontBuffer();

    CRect RectItems(RectClient.left + fEdge, RectClient.bottom + fEdge, RectClient.right - fEdge,
                    RectClient.top - fEdge);

    float fCellHeight = RectItems.Height() / nItemsToDraw;

    float fTextScale = fCellHeight * 0.04f;
    CFont::SetScale(fTextScale);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetWrapx(RectItems.left + RectItems.Width() * 0.5f);

    float fAvailableWidth = RectItems.Width() * 0.5f;

    for (int ndx = 0; ndx < nItemsToDraw; ndx++)
    {
        float fLength = CFont::GetStringWidth(TheText.Get(pszStrings[ndx]), true, false);

        if (fLength > fAvailableWidth)
        {
            fTextScale *= fAvailableWidth / fLength;
            CFont::SetScale(fTextScale);
        }
    }

    for (int ndx = 0; ndx < nItemsToDraw; ndx++)
    {
        // the stats run to 1000; the bar takes a percentage
        float fBarChartValue = CStats::GetStatValue(nStats[ndx]) / 1000.0f * 100.0f;

        if (ndx == 5 && !strcasecmp(pszStrings[ndx], "CURWSKL"))
        {
            int nWeaponStatIndex = CWeaponInfo::GetSkillStatIndex(CurrentWeaponType);

            float fWeaponStatIncrement =
                CStats::StatReactionValue[nWeaponStatIndex - WEAPONTYPE_PISTOL_SKILL + STAT_TIMELIMIT_PISTOL_SKILL] *
                CStats::StatReactionValue[nWeaponStatIndex - WEAPONTYPE_PISTOL_SKILL + STAT_INC_PISTOL_SKILL];
            float fSkillRatio = CStats::GetStatValue(nWeaponStatIndex);

            if (fSkillRatio > 999.0f)
                fSkillRatio = 1.0f;
            else
            {
                fSkillRatio +=
                    CStats::StatReactionValue[nWeaponStatIndex - WEAPONTYPE_PISTOL_SKILL + STAT_INC_PISTOL_SKILL] *
                    0.1f;
                fSkillRatio = CMaths::Floor(fSkillRatio / fWeaponStatIncrement);
                fSkillRatio = fWeaponStatIncrement / 1000.0f * fSkillRatio;
            }

            fBarChartValue = fSkillRatio * 100.0f;
        }

        float fTop = RectItems.bottom + fCellHeight * ndx + (fCellHeight - CFont::GetHeight(false)) * 0.5f;

        CFont::PrintString(RectItems.left, fTop, TheText.Get(pszStrings[ndx]));

        CSprite2d::DrawBarChart((int)(RectItems.left + RectItems.Width() * 0.55f), (int)(fTop + 2.0f),
                                (int)(RectItems.Width() * 0.44f), (int)(CFont::GetHeight(false) - 2.0f), fBarChartValue,
                                0, false, true, CRGBA(200, 200, 200, fAlpha * 255.0f), CRGBA(0, 0, 0, 0));
    }
}
