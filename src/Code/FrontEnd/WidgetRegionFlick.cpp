#include "WidgetRegionFlick.h"
#include "TouchInterface.h"
#include "../Core/Pad.h"
#include "../skeleton/skeleton.h"

static bool bDrawRight;
static bool bDrawLeft;

CWidgetRegionFlick::CWidgetRegionFlick(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetRegion(pszSprite, Position, 0, HID_MAPPING_UNKNOWN)
{
    m_nSteerAmount = 0;
    SetTexture(mSpriteArrow, (char *)"Arrow", true);
}

void CWidgetRegionFlick::Update()
{
    CWidgetRegion::Update();

    if (CWidget::IsTouched(NULL) == true)
    {
        // a flick of the touch sideways steers fully that way until the touch ends
        if (m_nSteerAmount == 0)
        {
            CVector2D vTouch = CTouchInterface::GetTouchPosition(m_nTouchIndex);

            if (vTouch.x > GetTouchAnchor(m_nTouchIndex).x + RsGlobal.screenWidth * 0.004883f)
            {
                bDrawRight = true;
                bDrawLeft = false;
                m_nSteerAmount = 128;
            }
            else if (vTouch.x < GetTouchAnchor(m_nTouchIndex).x - RsGlobal.screenWidth * 0.004883f)
            {
                bDrawLeft = true;
                bDrawRight = false;
                m_nSteerAmount = -128;
            }
        }
    }
    else
    {
        bDrawRight = false;
        bDrawLeft = false;
        m_nSteerAmount = 0;
    }
}

void CWidgetRegionFlick::Draw()
{
    CWidgetRegion::Draw();

    if (CPad::GetPad(0)->DisablePlayerControls)
        return;

    if (CWidget::IsTouched(NULL) == true)
    {
        CVector2D vTouch = CTouchInterface::GetTouchPosition(m_nTouchIndex);

        if (bDrawRight)
        {
            CVector2D vector(vTouch.x + RsGlobal.screenWidth * 0.032227f, vTouch.y - RsGlobal.screenHeight * 0.065104f);
            CRect rect(vector, RsGlobal.screenWidth * 0.03125f);
            mSpriteArrow.Draw(rect, CRGBA(255, 255, 255, 255));
        }
        else if (bDrawLeft)
        {
            CVector2D vector(vTouch.x - RsGlobal.screenWidth * 0.032227f, vTouch.y - RsGlobal.screenHeight * 0.065104f);
            CRect rect(vector, RsGlobal.screenWidth * 0.03125f);
            mSpriteArrow.DrawRotated(rect, 3.14f, CRGBA(255, 255, 255, 255));
        }
    }
}

bool CWidgetRegionFlick::IsTouched(CVector2D *pVecOut)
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

    bool bReturn = CWidget::IsTouched(NULL);

    if (pVecOut)
    {
        pVecOut->x = m_nSteerAmount;
        pVecOut->y = 0.0f;
    }

    return bReturn;
}
