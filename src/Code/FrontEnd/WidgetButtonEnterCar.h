#pragma once

#include "WidgetButton.h"
#include "../Maths/Rect.h"
#include "../Renderer/sprite2d.h"

class CVector;

class CWidgetButtonEnterCar : public CWidgetButton
{
    float m_fRadians;
    CRect m_RectDot;
    CSprite2d m_SpriteIndicator;

public:
    CWidgetButtonEnterCar(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonEnterCar() {}
    virtual const char *GetName() { return "BTN EC"; }
    virtual void Draw();
    void SetEnterCarVehicleType(int nVehicleType, int hFlagsLocal, bool bEntering, const CVector &vecVehicle,
                                int nModelIndex);
};
