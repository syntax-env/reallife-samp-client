#include "WidgetPlayerInfo.h"
#include "Frontend.h"
#include "HID.h"
#include "HoldEffect.h"
#include "MobileMenu.h"
#include "MobileSettings.h"
#include "TouchInterface.h"
#include "hud.h"
#include "hud_colour.h"
#include "../Control/darkel.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Debug.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../skeleton/skeleton.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include <stdio.h>
#include <string.h>

// name ours, not the original's (unconfirmed)
#define SWIPE_ARROW_TIME 0.66f  // seconds a swipe's arrow stays lit
#define MONEY_SMALL_TEXT_MIN 10000000  // money from this much up is printed smaller
#define BREATH_BAR_LINGER_MS 500  // the breath bar stays this long after the player last lost breath
#define AMMO_INFINITE 9999.0f  // a weapon with this much ammo or more shows no count

// defined in ImplEnvMap.cpp
void emu_GammaSet(unsigned char enabled);

CWidgetPlayerInfo::CWidgetPlayerInfo(const char *pszSprite, const WidgetPosition &Position)
    : CWidget(pszSprite, Position, WIDGET_FLAG_PRESERVE_ASPECT | WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID,
              HID_MAPPING_VITAL_STATS)
{
    m_LastWanted = 0;
    m_LastBreathTime = 0;

    m_fSwipeLeftTime = 0.0f;
    m_fSwipeRightTime = 0.0f;

    SetTexture(m_SpriteSwipe, (char *)"SwipeArrow", true);

    CreateHoldEffect("SquareTick", true, CRGBA(255, 255, 255, 255), true);
    m_fHoldEffectPeriod = 0.5f;

    m_bAltDrawingMode = false;
}

void CWidgetPlayerInfo::Update()
{
    CWidget::Update();

    ManageAlpha();

    float fScale;

    fScale = CDraw::GetAspectRatio() > 1.9 ? 0.35f : 0.4f;

    m_RectWeapon = CRect(m_RectScreen.left + m_RectScreen.Width() * (1.0f - fScale), m_RectScreen.bottom,
                         m_RectScreen.right, m_RectScreen.bottom + fScale * m_RectScreen.Width());

    if (m_pHoldEffect)
    {
        m_pHoldEffect->SetScreenCoords(CRect(m_RectWeapon.GetCenter().x - m_RectWeapon.Width() * 0.52f,
                                             m_RectWeapon.GetCenter().y - m_RectWeapon.Width() * 0.52f,
                                             m_RectWeapon.GetCenter().x + m_RectWeapon.Width() * 0.52f,
                                             m_RectWeapon.Width() * 0.52f + m_RectWeapon.GetCenter().y));

        if (m_fTapHoldTime >= 0.5f || CHID::Use360ClassicVitalStatsHack() == true)
            m_pHoldEffect->SetProgress(0.0f);
    }

    m_bAltDrawingMode = false;

    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_WAGER) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_WAGER)->GetEnabled() == true)
        m_bAltDrawingMode = true;
}

bool CWidgetPlayerInfo::CoordsAreInsideWidget(const CVector2D &vecCoords, bool bUseExtraPaddingScale)
{
#ifdef SAMP_BUILD
    // Stock GTA:SA top-right HUD (clock/money/HP/armour/weapon) is hidden in SA-MP;
    // do not intercept touches over the CEF HUD area.
    return false;
#endif
    return m_RectWeapon.IsInside(vecCoords);
}

void CWidgetPlayerInfo::Draw()
{
#ifdef SAMP_BUILD
    // Replaced by Real Life Roleplay CEF HUD (hide stock GTA:SA clock, money, HP/armour/breath, weapon & wanted HUD).
    return;
#endif
    emu_GammaSet(true);

    if (this == m_pInitialTouchWidget[m_nTouchIndex])
    {
        if (CTouchInterface::GetTouchPosition(m_nTouchIndex).x < m_vecTouchAnchor[m_nTouchIndex].x - SWIPE_DISTANCE)
            m_fSwipeLeftTime = SWIPE_ARROW_TIME;

        if (CTouchInterface::GetTouchPosition(m_nTouchIndex).x > m_vecTouchAnchor[m_nTouchIndex].x + SWIPE_DISTANCE)
            m_fSwipeRightTime = SWIPE_ARROW_TIME;
    }

    m_fSwipeLeftTime = CMaths::Max(m_fSwipeLeftTime - m_fElapsedTime, 0.0f);

    // the swipe arrows are red when the player can't switch weapons now (unarmed, aiming, on a jetpack...)
    bool bRed = true;
    bool bArmed = false;

    if (CPlayerPed *pPlayer = FindPlayerPed(-1))
    {
        for (int32 i = 0; i < 13; i++)  // every weapon slot (CPed::m_WeaponSlots)
        {
            if (pPlayer->m_WeaponSlots[i].m_eWeaponType != WEAPONTYPE_UNARMED)
            {
                bArmed = true;
                break;
            }
        }

        if (bArmed && pPlayer->IsPedShootable() == true && pPlayer->GetPedState() != PED_ANSWER_MOBILE &&
            !CWorld::Players[CWorld::FindPlayerSlotWithPedPointer(pPlayer)].pRemoteVehicle &&
            !CDarkel::FrenzyOnGoing() && !pPlayer->m_pAttachToEntity &&
            !pPlayer->GetPedIntelligence()->GetTaskJetPack() &&
#ifndef SAMP_BUILD
            !pPlayer->GetWeaponLockOnTarget() &&
            !pPlayer->GetPlayerData()->m_bFreeAiming && !pPlayer->GetPlayerData()->m_bDontAllowWeaponChange &&
#endif
            !pPlayer->GetPlayerData()->m_bInVehicleDontAllowWeaponChange &&
            TheCamera.PlayerWeaponMode.Mode != CCam::MODE_SNIPER &&
            TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER &&
            TheCamera.PlayerWeaponMode.Mode != CCam::MODE_M16_1STPERSON &&
            TheCamera.PlayerWeaponMode.Mode != CCam::MODE_SNIPER_RUNABOUT &&
            TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER_RUNABOUT &&
            TheCamera.PlayerWeaponMode.Mode != CCam::MODE_M16_1STPERSON_RUNABOUT &&
            TheCamera.PlayerWeaponMode.Mode != CCam::MODE_CAMERA &&
            TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER_HS &&
            TheCamera.PlayerWeaponMode.Mode != CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
            bRed = false;
    }

    if (m_fSwipeLeftTime > 0.0f)
    {
        CRect RectLeftSwipe(m_RectWeapon.left + m_RectWeapon.Width() * -0.2f,
                            m_RectWeapon.bottom + m_RectWeapon.Height() * 0.1f, m_RectWeapon.left,
                            m_RectWeapon.top - m_RectWeapon.Height() * 0.1f);
        m_SpriteSwipe.Draw(RectLeftSwipe, bRed ? CRGBA(255, 0, 0, m_fSwipeLeftTime * m_Color.alpha)
                                               : CRGBA(255, 255, 255, m_fSwipeLeftTime * m_Color.alpha));
    }

    m_fSwipeRightTime = CMaths::Max(m_fSwipeRightTime - m_fElapsedTime, 0.0f);

    if (m_fSwipeRightTime > 0.0f)
    {
        CRect RectRightSwipe(m_RectWeapon.right + m_RectWeapon.Width() * 0.2f,
                             m_RectWeapon.bottom + m_RectWeapon.Height() * 0.1f, m_RectWeapon.right,
                             m_RectWeapon.top - m_RectWeapon.Height() * 0.1f);
        m_SpriteSwipe.Draw(RectRightSwipe, bRed ? CRGBA(255, 0, 0, m_fSwipeRightTime * m_Color.alpha)
                                                : CRGBA(255, 255, 255, m_fSwipeRightTime * m_Color.alpha));
    }

    if (FrontEndMenuManager.m_PrefsDisplayHud && CTheScripts::bDisplayHud)
    {
        CPed *pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;

        char TempString[200];
        GxtChar GxtTempString[200];

        CFont::SetBackground(false, false);
        CFont::SetProportional(false);
        CFont::SetFontStyle(CFont::UsingEFIGSLanguage ? FO_FONT_STYLE_HEADING : FO_FONT_STYLE_HEADING_JAPAN);
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetRightJustifyWrap(0.0f);
        CFont::SetEdge(1);
        CFont::SetScale(m_RectScreen.Width() * 0.006);
        CFont::SetDropColor(CRGBA(0, 0, 0, m_Color.alpha));
        CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_WHITE, m_Color.alpha));

        sprintf(TempString, "%02d:%02d", CClock::GetGameClockHours(), CClock::GetGameClockMinutes());
        AsciiToGxtChar(TempString, GxtTempString);

        float fTextX = m_bAltDrawingMode ? m_RectScreen.right : m_RectScreen.left + m_RectScreen.Width() * 0.55f;
        CFont::PrintString(fTextX, m_RectScreen.bottom + m_RectScreen.Height() * 0.05f, GxtTempString);

        CFont::SetProportional(false);
        CFont::SetBackground(false, false);
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetRightJustifyWrap(0.0f);
        CFont::SetFontStyle(CFont::UsingEFIGSLanguage ? FO_FONT_STYLE_HEADING : FO_FONT_STYLE_HEADING_JAPAN);
        CFont::SetDropShadowPosition(0);
        CFont::SetDropColor(CRGBA(0, 0, 0, m_Color.alpha));
        CFont::SetEdge(1);
        CFont::SetScale(m_RectScreen.Width() * 0.00525f);

        if (CWorld::Players[CWorld::PlayerInFocus].DisplayScore >= 0)
        {
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_GREEN, m_Color.alpha));
        }
        else
        {
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_RED, m_Color.alpha));
        }

        sprintf(TempString, "$%d", CWorld::Players[CWorld::PlayerInFocus].DisplayScore);
        AsciiToGxtChar(TempString, GxtTempString);

        if (CWorld::Players[CWorld::PlayerInFocus].DisplayScore >= MONEY_SMALL_TEXT_MIN)
            CFont::SetScale(m_RectScreen.Width() * 0.00485f);

        CFont::PrintString(fTextX, m_RectScreen.bottom + m_RectScreen.Height() * 0.255f, GxtTempString);

        if (m_bAltDrawingMode)
            return;

        RenderHealthBar(CWorld::PlayerInFocus, m_RectScreen.bottom + m_RectScreen.Height() * 0.455f);
        RenderArmorBar(CWorld::PlayerInFocus, m_RectScreen.bottom + m_RectScreen.Height() * 0.565f);

        if (CWorld::Players[1].pPed)
        {
            RenderHealthBar(1, m_RectScreen.bottom + m_RectScreen.Height() * 1.455f);
            RenderArmorBar(1, m_RectScreen.bottom + m_RectScreen.Height() * 1.565f);
        }

        if (pPlayerPed->GetPedIntelligence()->GetTaskSwim() ||
            (pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle &&
             pPlayerPed->m_pMyVehicle->m_nPhysicalFlags.bIsInWater &&
             pPlayerPed->m_pMyVehicle->m_nVehicleFlags.bIsDrowning) ||
            (pPlayerPed->GetPlayerData()->m_fBreath <
                 CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER) &&
             m_LastBreathTime + BREATH_BAR_LINGER_MS > CTimer::GetTimeInMilliseconds()))
        {
            RenderBreathBar(CWorld::PlayerInFocus, m_RectScreen.bottom + m_RectScreen.Height() * 0.675f);
            m_LastBreathTime = CTimer::GetTimeInMilliseconds();
        }

        DrawWeaponIcon(pPlayerPed, m_RectWeapon, m_Color.alpha);

        if (CWorld::Players[1].pPed)
        {
            CRect rectPlayerTwoWeapon(m_RectWeapon.left, m_RectWeapon.bottom + m_RectScreen.Height(),
                                      m_RectWeapon.right, m_RectWeapon.top + m_RectScreen.Height());
            DrawWeaponIcon(CWorld::Players[1].pPed, rectPlayerTwoWeapon, m_Color.alpha);
        }

        if (m_pHoldEffect)
            m_pHoldEffect->ExplicitRender();

        DrawAmmo(pPlayerPed, m_RectWeapon, m_Color.alpha);

        if (CWorld::Players[1].pPed)
        {
            CRect rectPlayerTwoWeapon(m_RectWeapon.left, m_RectWeapon.bottom + m_RectScreen.Height(),
                                      m_RectWeapon.right, m_RectWeapon.top + m_RectScreen.Height());
            DrawAmmo(CWorld::Players[1].pPed, rectPlayerTwoWeapon, m_Color.alpha);
        }

        DrawWanted();
    }

    emu_GammaSet(false);
}

void CWidgetPlayerInfo::DrawWeaponIcon(CPed *pPlayerPed, CRect RectWeapon, float fWeaponAlpha)
{
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);

    if (pWeaponInfo->m_modelId > 0)
    {
        TextureDatabaseRuntime::Register(TextureDatabaseRuntime::GetDatabase("gta3"));

        char textureName[64];
        char modelName[32];

        strcpy(modelName, CModelInfo::GetModelInfo(pWeaponInfo->m_modelId)->GetModelName());
        snprintf(textureName, 64, "%sicon", modelName);
        RwTexture *pTexture = RwTextureRead(textureName, "");

        if (!pTexture)
        {
            rwstrupr(modelName);
            snprintf(textureName, 64, "%sicon", modelName);
            pTexture = RwTextureRead(textureName, "");
        }

        if (pTexture)
        {
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(pTexture));

            CSprite::RenderOneXLUSprite(RectWeapon.left + RectWeapon.Width() * 0.5f,
                                        RectWeapon.bottom + RectWeapon.Height() * 0.5f, 10.0f,
                                        RectWeapon.Width() * 0.5f, RectWeapon.Height() * 0.5f, 255, 255, 255, 255, 1.0f,
                                        (int)fWeaponAlpha, 0, 0, 0.0f, 0.0f);

            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
        }
    }
    else
    {
        CHud::Sprites[HUD_FIST].Draw(RectWeapon, CRGBA(255, 255, 255, fWeaponAlpha));
    }
}

void CWidgetPlayerInfo::DrawAmmo(CPed *pPlayerPed, CRect RectWeapon, float fWeaponAlpha)
{
    Int32 nAmmo = pPlayerPed->GetWeapon()->m_nAmmoTotal;

    // no count for infinite ammo (9999 or more), in a frenzy, or for weapons without ammo
    if (CMaths::Min(AMMO_INFINITE, nAmmo - pPlayerPed->GetWeapon()->GetWeaponAmmoInClip()) == AMMO_INFINITE ||
        CDarkel::FrenzyOnGoing() || pPlayerPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_UNARMED ||
        pPlayerPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_DETONATOR ||
        (pPlayerPed->GetWeapon()->m_eWeaponType >= WEAPONTYPE_DILDO1 &&
         pPlayerPed->GetWeapon()->m_eWeaponType < WEAPONTYPE_GRENADE) ||
        pPlayerPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_PARACHUTE ||
        CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() ==
            FIRETYPE_USE ||
        // slots 0 and 1, unarmed and melee: a number in the original, whose unit has no eWeaponSlot
        CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->m_eWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot < 2)
        return;

    int32 nClipSize =
        CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), pPlayerPed->GetWeaponSkill())->m_nAmmo;

    // "spare-clip" for weapons with a real clip (the flamethrower's in tenths), else the total
    if (nClipSize > 1 && nClipSize < 1000)
    {
        if (pPlayerPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_FLAMETHROWER)
            sprintf(gString, "%d-%d", (nAmmo - pPlayerPed->GetWeapon()->GetWeaponAmmoInClip()) / 10,
                    pPlayerPed->GetWeapon()->GetWeaponAmmoInClip() / 10);
        else
            sprintf(gString, "%d-%d", nAmmo - pPlayerPed->GetWeapon()->GetWeaponAmmoInClip(),
                    pPlayerPed->GetWeapon()->GetWeaponAmmoInClip());
    }
    else
    {
        sprintf(gString, "%d", nAmmo);
    }

    AsciiToGxtChar(gString, gGxtString);

    CFont::SetBackground(false, false);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetCentreSize(SCALE_HUD_X(640.0f));
    CFont::SetProportional(true);
    CFont::SetFontStyle(CFont::UsingEFIGSLanguage ? FO_FONT_STYLE_STANDARD : FO_FONT_STYLE_STANDARD_JAPAN);
    CFont::SetEdge(1);
    CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_LIGHTBLUE, fWeaponAlpha));
    CFont::SetDropColor(CRGBA(0, 0, 0, fWeaponAlpha));

    float fTextScale = m_RectScreen.Width() * 0.0055;
    CFont::SetScale(fTextScale);

    float fAvailableWidth = m_RectScreen.Width() * 0.425f;

    float fLength = CFont::GetStringWidth(gGxtString, true, false);

    if (fLength > fAvailableWidth)
    {
        fTextScale *= fAvailableWidth / fLength;
        CFont::SetScale(fTextScale);
    }

    CFont::PrintString(RectWeapon.left + RectWeapon.Width() * 0.5, RectWeapon.bottom + RectWeapon.Height() * 0.9f,
                       gGxtString);
}

void CWidgetPlayerInfo::RenderHealthBar(Int32 Player, float fTop)
{
    if (CHud::m_ItemToFlash == HUD_FLASH_HEALTH && !SHOULD_FLASH(200, 150))
        return;

    // flashing (hidden for 150 ms of every 350) when the script flashes it or the health is low
    if ((int32)CWorld::Players[Player].pPed->m_nHealth < 10 && !SHOULD_FLASH(200, 150))
        return;

    {
        float fMaxHealthPct = CMaths::Min(CStats::GetStatValue(MAX_HEALTH) / 1000.0f, 1.0f);
        uint16 nHealthBarSize = fMaxHealthPct * m_RectScreen.Width() * 0.55f;
        float fHealthBarValue = CWorld::Players[Player].pPed->m_nHealth / CWorld::Players[Player].MaxHealth * 100.0f;

        CSprite2d::DrawBarChart((int)(m_RectScreen.left + m_RectScreen.Width() * 0.55f - nHealthBarSize), (int)fTop,
                                nHealthBarSize, (int)(m_RectScreen.Height() * 0.095f), fHealthBarValue, 0, false, true,
                                HudColour.GetRGB(HUD_COLOUR_RED, m_Color.alpha), CRGBA(0, 0, 0, 0));
    }
}

void CWidgetPlayerInfo::RenderBreathBar(Int32 Player, float fTop)
{
    if (CHud::m_ItemToFlash == HUD_FLASH_BREATH && !SHOULD_FLASH(200, 150))
        return;

    {
        float fBreathRatio = CMaths::Min(CWorld::Players[Player].pPed->GetPlayerData()->m_fBreath /
                                             CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER),
                                         1.0f);

        CSprite2d::DrawBarChart((int)m_RectScreen.left, (int)fTop, (int)(m_RectScreen.Width() * 0.55f),
                                (int)(m_RectScreen.Height() * 0.095f), fBreathRatio * 100.0f, 0, false, true,
                                CRGBA(137, 162, 192, m_Color.alpha), CRGBA(0, 0, 0, 0));
    }
}

void CWidgetPlayerInfo::RenderArmorBar(Int32 Player, float fTop)
{
    // shown while the player has armour, or while the script flashes it
    if ((CHud::m_ItemToFlash != HUD_FLASH_ARMOUR || SHOULD_FLASH(200, 150)) &&
        (CHud::m_ItemToFlash == HUD_FLASH_ARMOUR || CWorld::Players[Player].pPed->m_nArmour > 1.0f))
    {
        uint16 nArmorBarSize =
            m_RectScreen.Width() * CMaths::Min(CWorld::Players[Player].MaxArmour / 150.0f, 1.0f) * 0.55f;
        float fArmorPct =
            CMaths::Min(CWorld::Players[Player].pPed->m_nArmour / CWorld::Players[Player].MaxArmour, 1.0f);

        CSprite2d::DrawBarChart((int)(m_RectScreen.left + m_RectScreen.Width() * 0.55f - nArmorBarSize), (int)fTop,
                                nArmorBarSize, (int)(m_RectScreen.Height() * 0.095f), fArmorPct * 100.0f, 0, false,
                                true, HudColour.GetRGB(HUD_COLOUR_WHITE, m_Color.alpha), CRGBA(0, 0, 0, 0));
    }
}

void CWidgetPlayerInfo::DrawWanted()
{
    bool8 wait_frame = true;

    int nWantedLevel = FindPlayerWanted(-1)->m_WantedLevel;
    int nWantedParole = FindPlayerWanted(-1)->m_WantedLevelBeforeParole;

    // the stars are hidden for the frame the wanted level changes in
    if (m_LastWanted != nWantedLevel)
    {
        m_LastWanted = nWantedLevel;
        wait_frame = false;
    }

    if ((nWantedLevel > 0 && wait_frame) || nWantedParole > 0)
    {
        CFont::SetBackground(false, false);
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetProportional(true);
        CFont::SetFontStyle(CFont::UsingEFIGSLanguage ? FO_FONT_STYLE_BANK : FO_FONT_STYLE_JAPAN_BANK);

        char TempString[20];
        GxtChar GxtTempString[20];

        strcpy(TempString, "]");  // the font's star
        AsciiToGxtChar(TempString, GxtTempString);

        float fTextX = m_RectScreen.right;

        float WantedStartY = m_RectScreen.top - CFont::GetHeight(false);
        if (CDraw::GetAspectRatio() > 1.9)
            WantedStartY -= 30.0f;

        // right to left: the wanted level's stars in yellow (flashing for 2 seconds after a change), the stars the
        // level drops back to after parole in a flashing dim yellow, and the rest as black outlines
        for (Int32 ndxStar = 0; ndxStar < WANTED_LEVEL6; ndxStar++)
        {
            CFont::SetEdge(1);
            CFont::SetDropColor(CRGBA(0, 0, 0, m_Color.alpha));
            CFont::SetScale(m_RectScreen.Width() * 0.007);

            if (nWantedLevel > ndxStar &&
                (CTimer::GetTimeInMilliseconds() > FindPlayerWanted(-1)->m_LastTimeWantedLevelChanged + 2000 ||
                 SHOULD_FLASH(200, 150)))
            {
                CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_YELLOW, m_Color.alpha));
                CFont::PrintString(fTextX, WantedStartY, GxtTempString);
                CFont::RenderFontBuffer();
            }
            else if (nWantedParole > ndxStar && SHOULD_FLASH(200, 150))
            {
                CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_YELLOW].red * 0.8f,
                                      HudColour.value[HUD_COLOUR_YELLOW].green * 0.8f,
                                      HudColour.value[HUD_COLOUR_YELLOW].blue * 0.8f, m_Color.alpha));
                CFont::PrintString(fTextX, WantedStartY, GxtTempString);
                CFont::RenderFontBuffer();
            }
            else if (nWantedLevel <= ndxStar)
            {
                CFont::SetEdge(0);
                CFont::SetColor(CRGBA(0, 0, 0, m_Color.alpha * 0.7f));
                CFont::SetScale(m_RectScreen.Width() * 0.0075);
                CFont::PrintString(fTextX, WantedStartY, GxtTempString);
                CFont::RenderFontBuffer();
            }

            fTextX -= m_RectScreen.Width() * 0.15f;
        }

        CFont::SetEdge(0);
    }
}

bool CWidgetPlayerInfo::PassesDisplayConditions()
{
    if (MobileSettings::Get(MS_DebugCam) && (CTimer::m_UserPause || CTimer::m_CodePause))
        return m_nFrameCount > 5;

    return FrontEndMenuManager.m_PrefsDisplayHud && CTheScripts::bDisplayHud && !CWeapon::ms_bTakePhoto &&
           !gMobileMenu.IsActive() && gbCineyCamProcessedOnFrame != CTimer::m_FrameCounter && !TheCamera.m_WideScreenOn;
}

bool CWidgetPlayerInfo::IsHeldDown()
{
    if (CHID::Implements(HID_MAPPING_VITAL_STATS))
        return GetTapHoldTime() >= GetHoldEffectPeriod();

    return GetTapHoldTime() >= GetHoldEffectPeriod();
}

bool CWidgetPlayerInfo::IsSwipedLeft()
{
    if (CHID::Replaces(HID_MAPPING_PREV_WEAPON) == true)
        return CHID::IsJustPressed(HID_MAPPING_PREV_WEAPON);

    if (CHID::Implements(HID_MAPPING_PREV_WEAPON) == true && CHID::IsJustPressed(HID_MAPPING_PREV_WEAPON))
        return true;

    return CWidget::IsSwipedLeft();
}

bool CWidgetPlayerInfo::IsSwipedRight()
{
    if (CHID::Replaces(HID_MAPPING_NEXT_WEAPON) == true)
        return CHID::IsJustPressed(HID_MAPPING_NEXT_WEAPON);

    if (CHID::Implements(HID_MAPPING_NEXT_WEAPON) == true && CHID::IsJustPressed(HID_MAPPING_NEXT_WEAPON))
        return true;

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH && IsReleased(NULL))
        return true;

    return CWidget::IsSwipedRight();
}

void CWidgetPlayerInfo::DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha)
{
    if (CHID::Implements(m_HIDMapping) == true)
        CHID::DrawHelpIcon(pszCharacters, m_HIDMapping, fX, fY, fHeight, nAlpha, false);
    else
    {
        CPlayerPed *pPlayer = FindPlayerPed(-1);
        if (pPlayer)
            DrawWeaponIcon(pPlayer, CRect(fX, fY, fX + fHeight, fY + fHeight), nAlpha);
    }
}
