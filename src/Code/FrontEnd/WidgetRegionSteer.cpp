#include "WidgetRegionSteer.h"
#include "Frontend.h"
#include "MobileSettings.h"
#include "TouchInterface.h"
#include "../skeleton/skeleton.h"

CWidgetRegionSteer::CWidgetRegionSteer(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, WIDGET_FLAG_ALLOW_EARLY_TOUCH, HID_MAPPING_UNKNOWN)
{
    m_fTouchLimit = 0.275f;
    m_vecIndicatorOrigin = CVector2D(0.0f, 0.0f);
    m_vecTouchAnchorInternal = CVector2D(0.0f, 0.0f);
    SetTexture(m_SpriteIndicator, (char *)"hud_analognub", true);
}

void CWidgetRegionSteer::Update()
{
    CWidgetRegion::Update();

    m_fTouchLimit = MobileSettings::Get(MS_SteerAnalogScale) / -100.0f + 0.65f;

    ClampInternalTouchAnchor();

    if (m_bEnabled && CTouchInterface::IsTouchDown(m_nTouchIndex) == true &&
        CoordsAreInsideWidget(m_vecTouchAnchorInternal, false) == true)
        m_Color.alpha = 255;
    else if (CoordsAreInsideWidget(m_vecTouchAnchorInternal, false) == true)
        m_Color.alpha = CMaths::Max(m_Color.alpha - m_fElapsedTime * m_fFadeRate, 0.0f);
    else
        m_Color.alpha = 0;
}

void CWidgetRegionSteer::Draw()
{
    if (IsTouched(NULL) == true && m_Color.alpha)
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

bool CWidgetRegionSteer::IsTouched(CVector2D *pVecOut)
{
    if (CHID::Implements(HID_MAPPING_VEHICLE_STEER_X) || CHID::Implements(HID_MAPPING_VEHICLE_STEER_Y) == true)
    {
        CHID::IsPressed(HID_MAPPING_VEHICLE_STEER_X, (float *)pVecOut);
        CHID::IsPressed(HID_MAPPING_VEHICLE_STEER_Y, pVecOut ? &pVecOut->y : NULL);

        if (CHID::IsPressed(HID_MAPPING_VEHICLE_STEER_X, NULL) ||
            CHID::IsPressed(HID_MAPPING_VEHICLE_STEER_Y, NULL) == true)
        {
            if (pVecOut)
            {
                pVecOut->x *= 128.0f;
                pVecOut->y *= 128.0f;
            }
            return true;
        }
    }

    CVector2D vecMouseToAnchor = CTouchInterface::GetTouchPosition(m_nTouchIndex) - m_vecTouchAnchorInternal;

    if (vecMouseToAnchor.Magnitude() > m_fScaleX * HUD_MULT_X * m_fTouchLimit)
        vecMouseToAnchor /= vecMouseToAnchor.Magnitude() / (m_fScaleX * HUD_MULT_X * m_fTouchLimit);

    if (CTouchInterface::IsTouchDown(m_nTouchIndex) == true)
        m_vecIndicatorOrigin =
            CVector2D(vecMouseToAnchor.x + m_vecTouchAnchorInternal.x, vecMouseToAnchor.y + m_vecTouchAnchorInternal.y);

    if (pVecOut)
        *pVecOut =
            (m_vecIndicatorOrigin - m_vecTouchAnchorInternal) / (m_fScaleX * HUD_MULT_X * m_fTouchLimit) * 128.0f;

    return CWidget::IsTouched(pVecOut);
}

void CWidgetRegionSteer::OnInitialTouch()
{
    CWidget::OnInitialTouch();

    ClampInternalTouchAnchor();
    m_vecIndicatorOrigin = m_vecTouchAnchorInternal;
}

void CWidgetRegionSteer::ClampInternalTouchAnchor()
{
    float fBackgroundScale = m_fScaleX * HUD_MULT_X * m_fTouchLimit;
    m_vecTouchAnchorInternal =
        CVector2D(CMaths::Max(m_vecTouchAnchor[m_nTouchIndex].x, fBackgroundScale),
                  CMaths::Min(m_vecTouchAnchor[m_nTouchIndex].y, RsGlobal.screenHeight - fBackgroundScale));
}
