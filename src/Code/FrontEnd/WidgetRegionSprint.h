#pragma once

#include "WidgetRegion.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionSprint : public CWidgetRegion
{
    bool m_bTouched;
    int m_nCornerAlpha;
    float m_fSprintEnergyPercentage;
    CSprite2d mSpriteCorner;
    CSprite2d mSpriteCornerIcon;

public:
    CWidgetRegionSprint(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionSprint() {}
    virtual const char *GetName() { return "Sprint"; }
    virtual bool IsDoubleTapped();
    virtual bool IsTouched(CVector2D *pVecOut);
    virtual void OnInitialTouch();
    virtual void Update();
    virtual void Draw();
};
