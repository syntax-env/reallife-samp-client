#include "WidgetRegionLook.h"
#include "Frontend.h"
#include "HoldEffect.h"
#include "TouchInterface.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Core/player.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Weapons/WeaponInfo.h"
#include "../skeleton/skeleton.h"
#include <math.h>
#include <string.h>

CWidgetRegionLook::CWidgetRegionLook(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, 0, HID_MAPPING_PED_LOOK_BACK)
{
    m_bLookBack = m_bDisableLookBack = false;

    CreateHoldEffect("hud_ticks", false, CRGBA(255, 255, 255, 64), false);
    m_fHoldEffectPeriod = 0.5f;
}

void CWidgetRegionLook::Update()
{
    CWidgetRegion::Update();

    CWidget *pSprint = CTouchInterface::GetWidget(CTouchInterface::WIDGET_SPRINT);

    if ((pSprint && pSprint->IsTouched(NULL)) || this == m_pPinchZoomWidget)
        m_fTapHoldTime = 0.0f;

    bool bTouchJetpack = false;

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH && FindPlayerPed(-1) && FindPlayerPed(-1)->GetPedIntelligence() &&
        FindPlayerPed(-1)->GetPedIntelligence()->GetTaskJetPack())
        bTouchJetpack = true;

    if (!bTouchJetpack)
    {
        if (TheCamera.Using1stPersonWeaponMode() || TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON)
            m_fTapHoldTime = 0.0f;
    }

    if (CTheScripts::pActiveScripts && !strcmp(CTheScripts::pActiveScripts->ScriptName, "pool2"))
        m_fTapHoldTime = 0.0f;

    if (m_bDisableLookBack)
        m_fTapHoldTime = 0.0f;

    if (FindPlayerPed(-1) && !FindPlayerVehicle(-1, false) && FindPlayerPed(-1)->m_nPedFlags.bIsInTheAir)
        m_fTapHoldTime = 0.0f;

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        m_fTapHoldTime = 0.0f;

#ifdef SAMP_BUILD
    // On foot in SA-MP PvP, holding the look area to aim/track enemies should never trigger
    // the 0.5s singleplayer 180-degree look-behind camera flip.
    if (!FindPlayerVehicle(-1, false))
        m_fTapHoldTime = 0.0f;
#endif

    // holding the region (where nothing above cancels the hold) looks back until the touch ends
    if (m_fTapHoldTime > 0.5f)
        m_bLookBack = true;
    else if (this != GetInitialTouchWidget(m_nTouchIndex))
        m_bLookBack = false;

    if (m_pHoldEffect)
    {
        float fProgress = CMaths::Min(
            CMaths::Max(m_fTapHoldTime - m_fHoldEffectPeriod * 0.25f, 0.0f) / (m_fHoldEffectPeriod * 0.625f), 1.0f);

        if (CHID::Implements(HID_MAPPING_PED_LOOK_BACK) == true &&
            CHID::IsPressed(HID_MAPPING_PED_LOOK_BACK, NULL) == true)
            m_pHoldEffect->SetProgress(0.0f);
        else
            m_pHoldEffect->SetProgress(!m_bLookBack && m_bEnabled ? fProgress : 0.0f);

        float fScale = SCALE_HUD_X(20.0f);
        CVector2D vecOrigin = CTouchInterface::GetTouchPosition(m_nTouchIndex);
        m_pHoldEffect->SetScreenCoords(
            CRect(vecOrigin.x - fScale, vecOrigin.y - fScale, vecOrigin.x + fScale, vecOrigin.y + fScale));
    }
}

bool CWidgetRegionLook::IsTouched(CVector2D *pVecOut)
{
    bool bUsingJetPack = FindPlayerPed(-1) && FindPlayerPed(-1)->GetPadFromPlayer()->bHasJetPack;

    if (CHID::Implements(HID_MAPPING_LOOK_X) == true && CHID::Implements(HID_MAPPING_LOOK_Y) == true)
    {
        if (pVecOut)
        {
            CHID::IsPressed(HID_MAPPING_LOOK_X, &pVecOut->x);
            CHID::IsPressed(HID_MAPPING_LOOK_Y, &pVecOut->y);
            pVecOut->x *= 128.0f;
            pVecOut->y *= 128.0f;
        }
        return true;
    }

    if (pVecOut && (!m_bLookBack || bUsingJetPack) && this != m_pPinchZoomWidget)
    {
        *pVecOut = CTouchInterface::GetTouchDelta(m_nTouchIndex) * 5.0f;
        pVecOut->x = CMaths::Min(CMaths::Max(pVecOut->x, -128.0f), 128.0f);
        pVecOut->y = CMaths::Min(CMaths::Max(pVecOut->y, -128.0f), 128.0f);
    }

    return this == m_pInitialTouchWidget[m_nTouchIndex] && this != m_pPinchZoomWidget;
}

void CWidgetRegionLook::OnInitialTouch()
{
    CWidget::OnInitialTouch();

    m_bDisableLookBack = false;

    // no looking back for a touch that starts near an enabled button (closer to its centre than its width)
    if (CTouchInterface::IsTouchDown(m_nTouchIndex) == true)
    {
        for (int ndx = 0; ndx < CTouchInterface::NUM_WIDGETS; ndx++)
        {
            CWidget *pWidget = CTouchInterface::GetWidget((CTouchInterface::WidgetIDs)ndx);
            if (pWidget && pWidget->IsButton() == true && pWidget->GetEnabled() == true)
            {
                float fASquared = powf(
                    CTouchInterface::GetTouchPosition(m_nTouchIndex).x - pWidget->GetScreenRect().GetCenter().x, 2.0f);
                float fBSquared = powf(
                    CTouchInterface::GetTouchPosition(m_nTouchIndex).y - pWidget->GetScreenRect().GetCenter().y, 2.0f);

                if (sqrtf(fASquared + fBSquared) < pWidget->GetScreenRect().Width())
                {
                    m_bDisableLookBack = true;
                    return;
                }
            }
        }
    }
}

// a tap (a touch released where it started) targets what's under it, with a weapon that can aim
void CWidgetRegionLook::OnReleasedTouch()
{
    if (fabsf(CTouchInterface::GetTouchPosition(m_nTouchIndex).x - m_vecTouchAnchor[m_nTouchIndex].x) <
            SWIPE_DISTANCE &&
        fabsf(CTouchInterface::GetTouchPosition(m_nTouchIndex).y - m_vecTouchAnchor[m_nTouchIndex].y) < SWIPE_DISTANCE)
    {
        CPlayerPed *pPlayerPed = FindPlayerPed(-1);
        if (pPlayerPed)
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);

            if ((pWeaponInfo->m_nFlags & WEAPONINFO_CANAIM) &&
                (pPlayerPed->GetPedState() == PED_AIMGUN || pPlayerPed->GetPedState() == PED_IDLE))
                pPlayerPed->HandleTapToTarget(CTouchInterface::GetTouchPosition(m_nTouchIndex).x,
                                              CTouchInterface::GetTouchPosition(m_nTouchIndex).y, false);
        }
    }
}

void CWidgetRegionLook::GetWidgetValue2(float *pfValue0, float *pfValue1)
{
    *pfValue0 = CTouchInterface::GetTouchDelta(m_nTouchIndex).x;
    *pfValue1 = CTouchInterface::GetTouchDelta(m_nTouchIndex).y;
}

bool CWidgetRegionLook::IsPinchZooming(CVector2D *pVecOut)
{
    if (CTheScripts::pActiveScripts && !strcmp(CTheScripts::pActiveScripts->ScriptName, "barb"))
        return false;

    if (CHID::Implements(HID_MAPPING_CAMERA_CLOSER) == true)
        return CHID::IsReleased(HID_MAPPING_CAMERA_CLOSER);

    return CWidget::IsPinchZooming(pVecOut);
}

bool CWidgetRegionLook::IsHeldDown()
{
    if (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPedState() == PED_DRIVING)
    {
        if (CHID::Implements(HID_MAPPING_VEHICLE_LOOK_LEFT) == true &&
            CHID::Implements(HID_MAPPING_VEHICLE_LOOK_RIGHT) == true &&
            CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_LEFT, NULL) == true &&
            CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_RIGHT, NULL))
            return true;

        if (CHID::Implements(HID_MAPPING_VEHICLE_LOOK_BACK) == true &&
            CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_BACK, NULL))
            return true;
    }
    else if (CHID::Implements(HID_MAPPING_PED_LOOK_BACK) == true && CHID::IsPressed(HID_MAPPING_PED_LOOK_BACK, NULL))
        return true;

    return m_bLookBack;
}

bool CWidgetRegionLook::IsSwipedLeft()
{
    if (CHID::Replaces(HID_MAPPING_PREV_TARGET) == true)
        return CHID::IsReleased(HID_MAPPING_PREV_TARGET);

    if (CHID::Implements(HID_MAPPING_PREV_TARGET) == true && CHID::IsReleased(HID_MAPPING_PREV_TARGET))
        return true;

    return CWidget::IsSwipedLeft();
}

bool CWidgetRegionLook::IsSwipedRight()
{
    if (CHID::Replaces(HID_MAPPING_NEXT_TARGET) == true)
        return CHID::IsReleased(HID_MAPPING_NEXT_TARGET);

    if (CHID::Implements(HID_MAPPING_NEXT_TARGET) == true && CHID::IsReleased(HID_MAPPING_NEXT_TARGET))
        return true;

    return CWidget::IsSwipedRight();
}

void CWidgetRegionLook::DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha)
{
    if (strstr(pszCharacters, "widget_look_left"))
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_VEHICLE_LOOK_LEFT, fX, fY, fHeight, nAlpha, false);
    else
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_VEHICLE_LOOK_RIGHT, fX, fY, fHeight, nAlpha, false);
}
