#include "WidgetButtonHydraulics.h"
#include "HID.h"
#include "TouchInterface.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Vehicles/Vehicle.h"

CWidgetButtonHydraulics::CWidgetButtonHydraulics(const char *pszSprite, const WidgetPosition &WidgetPos)
    : CWidgetButton(pszSprite, WidgetPos, BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_LOCK_HYDRAULICS)
{
    m_eHydraulicState = INACTIVE;
    m_bLocked = false;
    m_bHasHydraulics = false;

    fRadians = fCurRadians = PI;

    vCurrAnchor.Set(0.0f, 0.0f);
    vCurrPoint.Set(0.0f, 0.0f);

    SetTexture(m_SpriteLock, (char *)"lock", true);
}

void CWidgetButtonHydraulics::Draw()
{
    if (m_bHasHydraulics)
    {
        CWidgetButton::Draw();

        // The lock over the button's middle half (shrinking m_RectScreen itself: CWidget::Update rebuilds it)
        if (m_bLocked)
        {
            m_RectScreen.left += m_RectScreen.Width() * 0.25f;
            m_RectScreen.right -= m_RectScreen.Width() * 0.25f;
            m_RectScreen.top -= m_RectScreen.Height() * 0.25f;
            m_RectScreen.bottom += m_RectScreen.Height() * 0.25f;

            m_SpriteLock.Draw(m_RectScreen, CRGBA(255, 255, 255, m_Color.alpha));
        }
    }
}

static int nLastTouch = -1;
static bool bAnchorSet;
static bool bMovementDetected;

void CWidgetButtonHydraulics::Update()
{
    CWidgetButton::Update();

    m_bHasHydraulics = true;

    if (CVehicle *pVeh = FindPlayerVehicle(-1, false))
    {
        if (!(pVeh->hFlagsLocal & HF_HYDRAULICS_INSTALLED))
        {
            m_bLocked = false;
            m_bHasHydraulics = false;
            m_eHydraulicState = INACTIVE;
            return;
        }
    }
    else
    {
        m_bLocked = false;
        m_bHasHydraulics = false;
        m_eHydraulicState = INACTIVE;
        return;
    }

    if (CPad::GetPad(0)->GetExitVehicle() == true)
    {
        m_bLocked = false;
        m_bHasHydraulics = false;
        m_eHydraulicState = INACTIVE;
    }

    // A tap toggles the lock (unlocking lets the car down). A drag from the button picks the wheels to raise, in eight
    // 45-degree sectors around it; holding the same direction for 2 seconds locks it.
    if (IsReleased(NULL) == true && (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH || GetNumTapsInTime(0.42f) > 0))
    {
        m_bLocked = !m_bLocked;

        if (!m_bLocked)
            m_eHydraulicState = INACTIVE;

        bAnchorSet = false;
        bMovementDetected = false;
        nLastTouch = -1;
        return;
    }

    if (IsTouched(NULL) || nLastTouch != -1)
    {
        if (!bAnchorSet)
        {
            nLastTouch = m_nTouchIndex;
            vCurrAnchor = m_RectScreen.GetCenter();
            bAnchorSet = true;
        }

        if (fabsf(CTouchInterface::GetTouchDelta(nLastTouch).x) > 2.5f ||
            fabsf(CTouchInterface::GetTouchDelta(nLastTouch).y) > 2.5f)
            bMovementDetected = true;

        if (IsTouched(NULL) != true || bMovementDetected == true)
        {
            vCurrPoint.x = CTouchInterface::GetTouchPosition(nLastTouch).x;
            vCurrPoint.y = CTouchInterface::GetTouchPosition(nLastTouch).y;

            CVector2D vDir = vCurrPoint - vCurrAnchor;

            static float fOldAngle;
            static float fSameAngleTimer;

            fRadians = atan2f(-vDir.x, vDir.y);

            float fAngle = fRadians * 180.0f / PI;

            if (fOldAngle != fAngle)
            {
                fOldAngle = fAngle;
                fSameAngleTimer = 0.0f;
            }
            else
            {
                fSameAngleTimer += CTimer::GetTimeStepInSeconds();

                if (fSameAngleTimer > 2.0f)
                    m_bLocked = true;
            }

            if (fAngle < 22.5f && fAngle > -22.5f)
                m_eHydraulicState = BACK_2_ACTIVE;
            else if (fAngle > 22.5f && fAngle < 67.5f)
                m_eHydraulicState = BACK_LEFT_ACTIVE;
            else if (fAngle > 67.5f && fAngle < 112.5f)
                m_eHydraulicState = LEFT_2_ACTIVE;
            else if (fAngle > 112.5f && fAngle < 157.5f)
                m_eHydraulicState = FRONT_LEFT_ACTIVE;
            else if (fAngle > 157.5f || fAngle < -157.5f)
                m_eHydraulicState = FRONT_2_ACTIVE;
            else if (fAngle > -157.5f && fAngle < -112.5f)
                m_eHydraulicState = FRONT_RIGHT_ACTIVE;
            else if (fAngle > -112.5f && fAngle < -67.5f)
                m_eHydraulicState = RIGHT_2_ACTIVE;
            else if (fAngle > -67.5f && fAngle < -22.5f)
                m_eHydraulicState = BACK_RIGHT_ACTIVE;
        }

        if (!IsTouched(NULL))
        {
            if (!CTouchInterface::IsTouchDown(nLastTouch))
            {
                if (!m_bLocked)
                    m_eHydraulicState = INACTIVE;

                bAnchorSet = false;
                bMovementDetected = false;
                nLastTouch = -1;
            }
        }
    }
}
