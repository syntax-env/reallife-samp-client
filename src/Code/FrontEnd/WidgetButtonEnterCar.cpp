#include "WidgetButtonEnterCar.h"
#include "TouchInterface.h"
#include "../Core/Camera.h"
#include "../Core/player.h"
#include "../Maths/Vector2D.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/ModelIds.h"

CWidgetButtonEnterCar::CWidgetButtonEnterCar(const char *pszSprite, const WidgetPosition &Position)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, 0, HID_MAPPING_ENTER_CAR)
{
    m_fRadians = 0.0f;
    m_RectDot = CRect(0.0f, 0.0f, 0.0f, 0.0f);
    SetTexture(m_SpriteIndicator, (char *)"hud_arrow", true);

    CVector vecVehicle(0.0f, 0.0f, 0.0f);
    SetEnterCarVehicleType(VEHICLE_TYPE_CAR, 0, false, vecVehicle, -1);
}

void CWidgetButtonEnterCar::Draw()
{
    CWidgetButton::Draw();

    if (m_RectDot != CRect(0.0f, 0.0f, 0.0f, 0.0f))
        m_SpriteIndicator.DrawRotated(m_RectDot, m_fRadians - PI / 2.0f, m_Color);
}

void CWidgetButtonEnterCar::SetEnterCarVehicleType(int nVehicleType, int hFlagsLocal, bool bEntering,
                                                   const CVector &vecVehicle, int nModelIndex)
{
    TextureDatabaseRuntime *pMobileDB = CTouchInterface::LoadTextureDB();

    m_RectDot = CRect(0.0f, 0.0f, 0.0f, 0.0f);

    if (bEntering == true)
    {
        if (nModelIndex == MODEL_VORTEX)  // the Vortex hovercraft
            SetTexture(m_Sprite, (char *)"hud_boat", true);
        else
        {
            switch (nVehicleType)
            {
            case VEHICLE_TYPE_NONE:
                SetTexture(m_Sprite, (char *)"hud_car", true);
                break;
            case VEHICLE_TYPE_NOT_USED:
                SetTexture(m_Sprite, (char *)"hud_car", true);
                break;
            case VEHICLE_TYPE_CAR:
                SetTexture(m_Sprite, (char *)"hud_car", true);
                break;
            case VEHICLE_TYPE_MONSTERTRUCK:
                SetTexture(m_Sprite, (char *)"hud_monstertruck", true);
                break;
            case VEHICLE_TYPE_QUADBIKE:
                SetTexture(m_Sprite, (char *)"hud_bike", true);
                break;
            case VEHICLE_TYPE_BIKE:
                SetTexture(m_Sprite, (char *)"hud_bike", true);
                break;
            case VEHICLE_TYPE_HELI:
                SetTexture(m_Sprite, (char *)"hud_chopper", true);
                break;
            case VEHICLE_TYPE_PLANE:
                SetTexture(m_Sprite, (char *)"hud_plane", true);
                break;
            case VEHICLE_TYPE_BOAT:
                SetTexture(m_Sprite, (char *)"hud_boat", true);
                break;
            case VEHICLE_TYPE_TRAIN:
                SetTexture(m_Sprite, (char *)"hud_train", true);
                break;
            case VEHICLE_TYPE_FAKE_PLANE:
                SetTexture(m_Sprite, (char *)"hud_plane", true);
                break;
            case VEHICLE_TYPE_BMX:
                SetTexture(m_Sprite, (char *)"hud_bicycle", true);
                break;
            case VEHICLE_TYPE_TRAILER:
                SetTexture(m_Sprite, (char *)"hud_trailer", true);
                break;
            default:
                SetTexture(m_Sprite, (char *)"hud_car", true);
                break;
            }
        }

        if (nVehicleType == VEHICLE_TYPE_CAR && (hFlagsLocal & HF_HYDRAULICS_INSTALLED))
            SetTexture(m_Sprite, (char *)"hydraulicCar", true);

        // An arrow on the button's rim showing where the vehicle is, seen from the camera
        if (CVector2D(vecVehicle) != CVector2D(0.0f, 0.0f))
        {
            CPlayerPed *pPlayerPed = FindPlayerPed(-1);
            if (pPlayerPed)
            {
                CVector vecPlayerToVehicle = pPlayerPed->GetPosition() - vecVehicle;

                CVector vecTransformed(DotProduct(vecPlayerToVehicle, TheCamera.GetRight()),
                                       DotProduct(vecPlayerToVehicle, TheCamera.GetForward()), 0.0f);

                m_fRadians = atan2f(vecTransformed.y, vecTransformed.x);

                CVector2D vecBullshitOrigin(m_RectScreen.GetCenter().x + m_RectScreen.Width() * -0.0075f,
                                            m_RectScreen.GetCenter().y + m_RectScreen.Height() * -0.005f);

                CVector2D vecCenter(vecBullshitOrigin.x + m_RectScreen.Width() * cosf(m_fRadians) * 0.51f,
                                    vecBullshitOrigin.y + sinf(m_fRadians) * m_RectScreen.Height() * 0.51f);

                float fScale = m_RectScreen.Width() * 0.11f;
                m_RectDot =
                    CRect(vecCenter.x - fScale, vecCenter.y - fScale, vecCenter.x + fScale, vecCenter.y + fScale);
            }
        }
    }
    else
    {
        if (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPedIntelligence()->GetTaskJetPack())
            SetTexture(m_Sprite, (char *)"hud_drop_jetpack", true);
        else if (FindPlayerVehicle(-1, false) &&
                 FindPlayerVehicle(-1, false)->GetModelIndex() == MODEL_VORTEX)  // the Vortex
            SetTexture(m_Sprite, (char *)"hud_boat", true);
        else
        {
            switch (nVehicleType)
            {
            case VEHICLE_TYPE_NONE:
                SetTexture(m_Sprite, (char *)"hud_car", true);
                break;
            case VEHICLE_TYPE_NOT_USED:
                SetTexture(m_Sprite, (char *)"hud_car", true);
                break;
            case VEHICLE_TYPE_CAR:
                SetTexture(m_Sprite, (char *)"hud_car", true);
                break;
            case VEHICLE_TYPE_MONSTERTRUCK:
                SetTexture(m_Sprite, (char *)"hud_monstertruck", true);
                break;
            case VEHICLE_TYPE_QUADBIKE:
                SetTexture(m_Sprite, (char *)"hud_bike", true);
                break;
            case VEHICLE_TYPE_BIKE:
                SetTexture(m_Sprite, (char *)"hud_bike", true);
                break;
            case VEHICLE_TYPE_HELI:
                SetTexture(m_Sprite, (char *)"hud_chopper", true);
                break;
            case VEHICLE_TYPE_PLANE:
                SetTexture(m_Sprite, (char *)"hud_plane", true);
                break;
            case VEHICLE_TYPE_BOAT:
                SetTexture(m_Sprite, (char *)"hud_boat", true);
                break;
            case VEHICLE_TYPE_TRAIN:
                SetTexture(m_Sprite, (char *)"hud_train", true);
                break;
            case VEHICLE_TYPE_FAKE_PLANE:
                SetTexture(m_Sprite, (char *)"hud_plane", true);
                break;
            case VEHICLE_TYPE_BMX:
                SetTexture(m_Sprite, (char *)"hud_bicycle", true);
                break;
            case VEHICLE_TYPE_TRAILER:
                SetTexture(m_Sprite, (char *)"hud_trailer", true);
                break;
            default:
                SetTexture(m_Sprite, (char *)"hud_car", true);
                break;
            }
        }
    }

    CTouchInterface::UnloadTextureDB(pMobileDB);
}
