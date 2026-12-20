#pragma once

#include "WidgetRegion.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionSteer : public CWidgetRegion
{
    float m_fTouchLimit;
    CSprite2d m_SpriteIndicator;
    CVector2D m_vecIndicatorOrigin;
    CVector2D m_vecTouchAnchorInternal;

    void ClampInternalTouchAnchor();

public:
    CWidgetRegionSteer(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionSteer() {}
    virtual const char *GetName() { return "Steer"; }
    virtual void Draw();
    virtual bool IsTouched(CVector2D *pVecOut);
    virtual void OnInitialTouch();
    virtual void Update();
};
