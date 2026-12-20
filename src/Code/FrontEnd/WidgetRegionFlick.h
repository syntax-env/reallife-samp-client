#pragma once

#include "WidgetRegion.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionFlick : public CWidgetRegion
{
    int m_nSteerAmount;
    CSprite2d mSpriteArrow;

public:
    CWidgetRegionFlick(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionFlick() {}
    virtual void Draw();
    virtual const char *GetName() { return "Flick Steer"; }
    virtual bool IsTouched(CVector2D *pVecOut);
    virtual void Update();
};
