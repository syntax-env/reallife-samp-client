#pragma once

#include "WidgetRegion.h"

class CWidgetRegionLook : public CWidgetRegion
{
    bool m_bLookBack;
    bool m_bDisableLookBack;

public:
    CWidgetRegionLook(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionLook() {}
    virtual void DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha);
    virtual const char *GetName() { return "Look"; }
    virtual void GetWidgetValue2(float *pfValue0, float *pfValue1);
    virtual bool IsHeldDown();
    virtual bool IsPinchZooming(CVector2D *pVecOut);
    virtual bool IsSwipedLeft();
    virtual bool IsSwipedRight();
    virtual bool IsTouched(CVector2D *pVecOut);
    virtual void OnInitialTouch();
    virtual void OnReleasedTouch();
    virtual void Update();
};
