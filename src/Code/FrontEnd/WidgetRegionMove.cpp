#include "WidgetRegionMove.h"
#include "Frontend.h"
#include "TouchInterface.h"
#include "../Core/Pad.h"
#include "../skeleton/skeleton.h"
#include <math.h>
#include <string.h>

CWidgetRegionMove::CWidgetRegionMove(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, WIDGET_FLAG_ALLOW_EARLY_TOUCH, HID_MAPPING_PED_MOVE_X)
{
    m_fRadians = 0.0f;
    m_fTouchLimit = 0.45f;
    m_vecIndicatorOrigin = CVector2D(0.0f, 0.0f);
    m_vecTouchAnchorInternal = CVector2D(0.0f, 0.0f);
    SetTexture(m_SpriteIndicator, (char *)"hud_analognub", true);
}

void CWidgetRegionMove::Update()
{
    CWidgetRegion::Update();

    m_fTouchLimit = CPad::GetPad(0)->bHasJetPack ? 0.495f : 0.45f;

    ClampInternalTouchAnchor();

    if (m_bEnabled && CTouchInterface::IsTouchDown(m_nTouchIndex) == true &&
        CoordsAreInsideWidget(m_vecTouchAnchorInternal, false) == true)
        m_Color.alpha = 255;
    else if (CoordsAreInsideWidget(m_vecTouchAnchorInternal, false) == true)
        m_Color.alpha = CMaths::Max(m_Color.alpha - m_fElapsedTime * m_fFadeRate, 0.0f);
    else
        m_Color.alpha = 0;

    // the nub follows the touch, held within the stick's radius (m_fTouchLimit of the widget's scaled size)
    CVector2D vecMouseToAnchor = CTouchInterface::GetTouchPosition(m_nTouchIndex) - m_vecTouchAnchorInternal;

    if (vecMouseToAnchor.Magnitude() > m_fScaleX * HUD_MULT_X * m_fTouchLimit)
        vecMouseToAnchor /= vecMouseToAnchor.Magnitude() / (m_fScaleX * HUD_MULT_X * m_fTouchLimit);

    if (CTouchInterface::IsTouchDown(m_nTouchIndex) == true)
        m_vecIndicatorOrigin =
            CVector2D(vecMouseToAnchor.x + m_vecTouchAnchorInternal.x, vecMouseToAnchor.y + m_vecTouchAnchorInternal.y);

    if (vecMouseToAnchor == CVector2D(0.0f, 0.0f))
    {
        m_fRadians = 0.0f;
    }
    else
    {
        m_fRadians = atan2f(vecMouseToAnchor.y, vecMouseToAnchor.x) + HALFPI;

        if (m_fRadians < 0.0f)
            m_fRadians += TWOPI;
    }
}

void CWidgetRegionMove::Draw()
{
    if (m_Color.alpha)
    {
        float fBackgroundScale = m_fScaleX * HUD_MULT_X * m_fTouchLimit;
        m_Sprite.Draw(
            CRect(m_vecTouchAnchorInternal.x - fBackgroundScale, m_vecTouchAnchorInternal.y - fBackgroundScale,
                  m_vecTouchAnchorInternal.x + fBackgroundScale, m_vecTouchAnchorInternal.y + fBackgroundScale),
            m_Color);

        float fIndicatorScale = m_fScaleX * HUD_MULT_X * 0.15f;
        m_SpriteIndicator.Draw(CRect(m_vecIndicatorOrigin.x - fIndicatorScale, m_vecIndicatorOrigin.y - fIndicatorScale,
                                     m_vecIndicatorOrigin.x + fIndicatorScale,
                                     m_vecIndicatorOrigin.y + fIndicatorScale),
                               m_Color);
    }
}

bool CWidgetRegionMove::IsTouched(CVector2D *pVecOut)
{
    if (CHID::Implements(HID_MAPPING_PED_MOVE_X) == true && CHID::Implements(HID_MAPPING_PED_MOVE_Y) == true)
    {
        CHID::IsPressed(HID_MAPPING_PED_MOVE_X, (float *)pVecOut);
        CHID::IsPressed(HID_MAPPING_PED_MOVE_Y, pVecOut ? &pVecOut->y : NULL);

        if (CHID::IsPressed(HID_MAPPING_PED_MOVE_X, NULL) || CHID::IsPressed(HID_MAPPING_PED_MOVE_Y, NULL) == true)
        {
            if (pVecOut)
            {
                pVecOut->x *= 128.0f;
                pVecOut->y *= 128.0f;
            }
            return true;
        }
    }

    if (pVecOut)
        *pVecOut =
            (m_vecIndicatorOrigin - m_vecTouchAnchorInternal) / (m_fScaleX * HUD_MULT_X * m_fTouchLimit) * 128.0f;

    return CWidget::IsTouched(pVecOut);
}

bool CWidgetRegionMove::IsDoubleTapped()
{
    if (CHID::Replaces(HID_MAPPING_CROUCH) == true)
        return CHID::IsReleased(HID_MAPPING_CROUCH);

    if (CHID::Implements(HID_MAPPING_CROUCH) == true && CHID::IsReleased(HID_MAPPING_CROUCH))
        return true;

    return GetNumTapsInTime(0.33f) > 1;
}

void CWidgetRegionMove::DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha)
{
    if (strstr(pszCharacters, "widget_ped_move_left") || strstr(pszCharacters, "widget_vehicle_steer_left"))
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_PED_MOVE_X, fX, fY, fHeight, nAlpha, true);
    else if (strstr(pszCharacters, "widget_ped_move_right") || strstr(pszCharacters, "widget_vehicle_steer_right"))
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_PED_MOVE_X, fX, fY, fHeight, nAlpha, false);
    else if (strstr(pszCharacters, "widget_ped_move_up"))
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_PED_MOVE_Y, fX, fY, fHeight, nAlpha, true);
    else if (strstr(pszCharacters, "widget_ped_move_down"))
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_PED_MOVE_Y, fX, fY, fHeight, nAlpha, false);
    else if (strstr(pszCharacters, "widget_ped_move"))
        CHID::DrawHelpIcon(pszCharacters, HID_MAPPING_PED_MOVE_X, fX, fY, fHeight, nAlpha, false);
}

void CWidgetRegionMove::OnInitialTouch()
{
    CWidget::OnInitialTouch();

    ClampInternalTouchAnchor();
    m_vecIndicatorOrigin = m_vecTouchAnchorInternal;
}

// keeps the stick's base on screen: at least its radius from the left and bottom edges
void CWidgetRegionMove::ClampInternalTouchAnchor()
{
    float fBackgroundScale = m_fScaleX * HUD_MULT_X * m_fTouchLimit;
    m_vecTouchAnchorInternal =
        CVector2D(CMaths::Max(m_vecTouchAnchor[m_nTouchIndex].x, fBackgroundScale),
                  CMaths::Min(m_vecTouchAnchor[m_nTouchIndex].y, RsGlobal.screenHeight - fBackgroundScale));
}

void CWidgetRegionMove::GetWidgetValue2(float *pfValue0, float *pfValue1)
{
    if (IsTouched(NULL) == true)
    {
        *pfValue0 = CTouchInterface::GetTouchPosition(m_nTouchIndex).x - m_vecTouchAnchorInternal.x;
        *pfValue1 = CTouchInterface::GetTouchPosition(m_nTouchIndex).y - m_vecTouchAnchorInternal.y;
    }
    else
    {
        *pfValue0 = 0.0f;
        *pfValue1 = 0.0f;
    }
}
