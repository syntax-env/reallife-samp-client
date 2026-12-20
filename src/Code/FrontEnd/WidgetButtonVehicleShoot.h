#pragma once

#include "HID.h"
#include "WidgetButton.h"

class CWidgetButtonVehicleShoot : public CWidgetButton
{
    void UpdatePosition();

public:
    CWidgetButtonVehicleShoot(const char *, const WidgetPosition &, HIDMapping);
    virtual ~CWidgetButtonVehicleShoot() {}
    virtual void Update();
    virtual bool IsTouched(CVector2D *pVecOut);
    virtual const char *GetName() { return "BTN VEH SHOOT"; }
    virtual bool IsHeldDown();
};
