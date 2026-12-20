#pragma once

#include "WidgetRegion.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionDriveHybrid : public CWidgetRegion
{
    int m_nCornerAlpha;
    CSprite2d mSpriteCorner;
    CSprite2d mSpriteCornerIcon;

public:
    CWidgetRegionDriveHybrid(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionDriveHybrid() {}
    virtual const char *GetName() { return "Drive Hybrid"; }
    virtual void Update();
    virtual void Draw();
    virtual bool IsTouched(CVector2D *pVecOut);
};
