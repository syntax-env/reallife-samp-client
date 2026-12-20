#pragma once

#include "HID.h"
#include "WidgetRegion.h"

class CWidgetRegionArcadeStick : public CWidgetRegion
{
    int m_nCellX;
    int m_nCellY;

public:
    CWidgetRegionArcadeStick(const char *, const WidgetPosition &, int, HIDMapping);
    virtual ~CWidgetRegionArcadeStick() {}
    virtual const char *GetName() { return "STICK"; }
    virtual void Draw();
    virtual void GetWidgetValue2(float *pfValue0, float *pfValue1);
    virtual void SetWidgetValue(float fValue);
    virtual void Update();
};
