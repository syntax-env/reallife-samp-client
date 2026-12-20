#pragma once

#include "WidgetRegion.h"

class CWidgetRegionPoolEnglish : public CWidgetRegion
{
public:
    CWidgetRegionPoolEnglish(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionPoolEnglish() {}
    virtual const char *GetName() { return "Pool English"; }
    virtual void GetWidgetValue2(float *pfValue0, float *pfValue1);
    virtual bool IsTouched(CVector2D *pVecOut);
};
