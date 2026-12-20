#include "WidgetButtonVehicleShoot.h"
#include "MobileSettings.h"
#include "TouchInterface.h"

CWidgetButtonVehicleShoot::CWidgetButtonVehicleShoot(const char *pszSprite, const WidgetPosition &Position,
                                                     HIDMapping Mapping)
    : CWidgetButton(pszSprite, Position, BUTTON_FLAGS_TURNS_RED, 0, Mapping)
{
}

void CWidgetButtonVehicleShoot::Update()
{
    CWidgetButton::Update();

    UpdatePosition();
}

void CWidgetButtonVehicleShoot::UpdatePosition()
{
    float fOriginX = 0.0f, fOriginY = 0.0f, fScaleX = 0.0f, fScaleY = 0.0f;
    bool bAlt = MobileSettings::Get(MS_SteerType) != MobileSettings::SM_DIGITAL;

    switch (m_HIDMapping)
    {
    case HID_MAPPING_VEHICLE_LOOK_LEFT:
        CTouchInterface::GetWidgetPosition(bAlt ? CTouchInterface::WIDGET_POSITION_VEHICLE_STEER_LEFT
                                                : CTouchInterface::WIDGET_POSITION_VEHICLE_SHOOT_LEFT,
                                           fOriginX, fOriginY, fScaleX, fScaleY);
        break;

    case HID_MAPPING_VEHICLE_LOOK_RIGHT:
        CTouchInterface::GetWidgetPosition(bAlt ? CTouchInterface::WIDGET_POSITION_VEHICLE_STEER_RIGHT
                                                : CTouchInterface::WIDGET_POSITION_VEHICLE_SHOOT_RIGHT,
                                           fOriginX, fOriginY, fScaleX, fScaleY);
        break;
    }

    SetOriginAndScale(fOriginX, fOriginY, fScaleX, fScaleY);
}

bool CWidgetButtonVehicleShoot::IsTouched(CVector2D *pVecOut)
{
    if (CHID::Implements(m_HIDMapping) == true)
        return CHID::IsPressed(m_HIDMapping, NULL);

    return CWidget::IsTouched(pVecOut);
}

bool CWidgetButtonVehicleShoot::IsHeldDown()
{
    if (CHID::Implements(m_HIDMapping) == true && CHID::Implements(HID_MAPPING_ATTACK) == true)
    {
        if (CHID::IsPressed(m_HIDMapping, NULL) == true)
            return CHID::IsPressed(HID_MAPPING_ATTACK, NULL);

        return false;
    }

    return CWidget::IsTouched(NULL);
}
