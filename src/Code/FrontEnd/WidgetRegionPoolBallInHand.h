#pragma once

#include "WidgetRegion.h"

class CWidgetRegionPoolBallInHand : public CWidgetRegion
{
public:
    CWidgetRegionPoolBallInHand(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionPoolBallInHand() {}
    virtual const char *GetName() { return "Pool BIH"; }
    virtual void GetWidgetValue2(float *pfValue0, float *pfValue1);
    virtual bool IsTouched(CVector2D *pVecOut);
    virtual void SetWidgetValue3(float fValue0, float fValue1, float fValue2);
};
