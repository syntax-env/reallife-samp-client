#pragma once

#include "WidgetRegion.h"

class CWidgetRegionBasketBallJump : public CWidgetRegion
{
    bool m_bTouched;

public:
    CWidgetRegionBasketBallJump(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionBasketBallJump() {}
    virtual const char *GetName() { return "BB Jump"; }
    virtual bool IsTouched(CVector2D *pVecOut);
    virtual void OnInitialTouch();
    virtual void Update();
};
