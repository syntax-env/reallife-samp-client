#include "WidgetRegionHydraulics.h"
#include "TouchInterface.h"
#include "../Control/script.h"
#include "../Core/player.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include <math.h>
#include <string.h>
#include "../Core/ModelIds.h"

static bool bFirstTouchIsDown;
static bool bSecondTouchIsDown;

CWidgetRegionHydraulics::CWidgetRegionHydraulics(const char *pszSprite, const WidgetPosition &WidgetPos)
    : CWidgetRegion(pszSprite, WidgetPos, 0, HID_MAPPING_LOOK_X)
{
    m_eHydraulicState = INACTIVE;
    m_fDeltaX = 0.0f;
    m_fDeltaY = 0.0f;
    m_fFade = 0.0f;
    vLastTouchPos[0].Set(0.0f, 0.0f);
    vLastTouchPos[1].Set(0.0f, 0.0f);
    ResetHydraulicRegion();
    m_bLocked = false;
    SetTexture(m_Sprite, (char *)"fadeinbox", true);
    SetTexture(m_SpriteLock, (char *)"lock", true);
}

void CWidgetRegionHydraulics::Draw()
{
    if (m_bEnabled)
    {
        int nAlpha = m_fFade * 255.0f;

        float fSize = m_RectScreen.Width();

        CRect RectHydraulics(m_RectScreen.GetCenter().x - fSize * 0.5f, m_RectScreen.top - fSize * 0.625f,
                             m_RectScreen.GetCenter().x + fSize * 0.5, m_RectScreen.top);
        m_Sprite.Draw(RectHydraulics, CRGBA(255, 255, 255, nAlpha));

        m_RectLock = CRect(RectHydraulics.left, RectHydraulics.top - fSize * 0.175f,
                           RectHydraulics.left + fSize * 0.175f, RectHydraulics.top);
        m_SpriteLock.Draw(m_RectLock, m_bLocked ? CRGBA(255, 0, 0, 122) : CRGBA(255, 255, 255, nAlpha));
    }
}

void CWidgetRegionHydraulics::Update()
{
    CWidgetRegion::Update();

    if (CVehicle *pVeh = FindPlayerVehicle(-1, false))
    {
        bool bReverseHydraulics = false;
        bool bUsesHydraulicRegion = false;

        // a car with hydraulics, or a vehicle whose special controls use this region (some reversed)
        if (pVeh->hFlagsLocal & HF_HYDRAULICS_INSTALLED)
        {
            bUsesHydraulicRegion = true;
        }
        else
        {
            switch (pVeh->GetModelIndex())
            {
            case MODEL_HYDRA:
            case MODEL_FORKLIFT:
            case MODEL_ANDROM:
                bUsesHydraulicRegion = true;
                break;
            case MODEL_DUMPER:
            case MODEL_PACKER:
            case MODEL_DOZER:
                bReverseHydraulics = true;
                bUsesHydraulicRegion = true;
                break;
            case MODEL_TOWTRUCK:
            case MODEL_TRACTOR:
                bReverseHydraulics = true;
                bUsesHydraulicRegion = true;
                break;
            }
        }

        if (bUsesHydraulicRegion)
        {
            // a tap on the lock (a touch that starts and ends on it) toggles m_bLocked, which keeps the last state
            if (CTouchInterface::IsTouchDown(0) == true)
            {
                bFirstTouchIsDown = true;
                vLastTouchPos[0] = CTouchInterface::GetTouchPosition(0);
            }

            if (CTouchInterface::IsTouchDown(1) == true)
            {
                bSecondTouchIsDown = true;
                vLastTouchPos[1] = CTouchInterface::GetTouchPosition(1);
            }

            if (!CTouchInterface::IsTouchDown(0) && bFirstTouchIsDown == true)
            {
                if (m_RectLock.IsInside(m_vecTouchAnchor[0]) && m_RectLock.IsInside(vLastTouchPos[0]))
                    m_bLocked = !m_bLocked;
                bFirstTouchIsDown = false;
            }

            if (!CTouchInterface::IsTouchDown(1) && bSecondTouchIsDown == true)
            {
                if (m_RectLock.IsInside(m_vecTouchAnchor[1]) && m_RectLock.IsInside(vLastTouchPos[1]))
                    m_bLocked = !m_bLocked;
                bSecondTouchIsDown = false;
            }

            // unused: the DWARF lists both here (lines 113-114) with no location and no value
            float fScreenCenterX;
            float fScreenCenterY;

            if (IsTouched(NULL) == true)
            {
                m_fFade = m_fFade + m_fElapsedTime * 2.0 < 0.25 ? m_fFade + m_fElapsedTime * 2.0 : 0.25;

                if (!m_bActive)
                {
                    ResetHydraulicRegion();

                    if (FindPlayerPed(-1) && FindPlayerPed(-1)->m_nPedFlags.bInVehicle)
                    {
                        if (CoordsAreInsideWidget(m_vecTouchAnchor[0], false) == true)
                        {
                            m_bActive = true;
                            OldTouchPosition = m_vecTouchAnchor[0];
                        }
                        else if (CoordsAreInsideWidget(m_vecTouchAnchor[1], false) == true)
                        {
                            m_bActive = true;
                            OldTouchPosition = m_vecTouchAnchor[1];
                        }
                    }
                }
                else
                {
                    CVector2D TouchPosition = CTouchInterface::GetTouchPosition(m_nTouchIndex);

                    m_fDeltaX = TouchPosition.x - OldTouchPosition.x;
                    m_fDeltaY = TouchPosition.y - OldTouchPosition.y;

                    // a drag of more than 10 pixels picks the side or corner (m_eHydraulicState)
                    CVector2D Direction(0.0f, 0.0f);

                    if (fabsf(m_fDeltaX) > 10.0f)
                        Direction.x = m_fDeltaX > 0.0f ? 1.0f : -1.0f;

                    if (fabsf(m_fDeltaY) > 10.0f)
                        Direction.y = m_fDeltaY > 0.0f ? 1.0f : -1.0f;

                    if (bReverseHydraulics)
                        Direction *= -1.0f;

                    if ((Direction.x == -1.0f) & (Direction.y == 0.0f))
                        m_eHydraulicState = LEFT_2_ACTIVE;
                    else if ((Direction.x == -1.0f) & (Direction.y == -1.0f))
                        m_eHydraulicState = FRONT_LEFT_ACTIVE;
                    else if ((Direction.x == -1.0f) & (Direction.y == 1.0f))
                        m_eHydraulicState = BACK_LEFT_ACTIVE;
                    else if ((Direction.x == 1.0f) & (Direction.y == 0.0f))
                        m_eHydraulicState = RIGHT_2_ACTIVE;
                    else if ((Direction.x == 1.0f) & (Direction.y == -1.0f))
                        m_eHydraulicState = FRONT_RIGHT_ACTIVE;
                    else if ((Direction.x == 1.0f) & (Direction.y == 1.0f))
                        m_eHydraulicState = BACK_RIGHT_ACTIVE;
                    else if ((Direction.x == 0.0f) & (Direction.y == -1.0f))
                        m_eHydraulicState = FRONT_2_ACTIVE;
                    else if ((Direction.x == 0.0f) & (Direction.y == 1.0f))
                        m_eHydraulicState = BACK_2_ACTIVE;

                    OldTouchPosition = TouchPosition;
                }
            }
        }
    }

    if (IsTouched(NULL) != true ||
        (CTheScripts::pActiveScripts && !strcmp(CTheScripts::pActiveScripts->ScriptName, "lowgame")))
        ResetHydraulicRegion();

    if (!m_bEnabled)
        m_bLocked = false;

    if (!CTouchInterface::IsTouchDown(0))
    {
        bFirstTouchIsDown = false;
        vLastTouchPos[0].Set(0.0f, 0.0f);
    }

    if (!CTouchInterface::IsTouchDown(1))
    {
        bSecondTouchIsDown = false;
        vLastTouchPos[1].Set(0.0f, 0.0f);
    }
}

void CWidgetRegionHydraulics::ResetHydraulicRegion()
{
    m_bActive = false;
    m_fDeltaX = m_fDeltaY = 0.0f;

    m_fFade = m_fFade - m_fElapsedTime * 0.5 > 0.075f ? m_fFade - m_fElapsedTime * 0.5 : 0.075f;

    OldTouchPosition.x = 0.0f;
    OldTouchPosition.y = 0.0f;

    if (!m_bLocked)
        m_eHydraulicState = INACTIVE;
}
