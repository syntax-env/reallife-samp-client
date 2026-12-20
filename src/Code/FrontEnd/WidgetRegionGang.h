#pragma once

#include "WidgetRegion.h"
#include "../Maths/Rect.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionGang : public CWidgetRegion
{
    CRect mTitle;
    CSprite2d mGangTitle;
    CSprite2d mSpriteOverlay;

public:
    CWidgetRegionGang(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionGang() {}
    virtual const char *GetName() { return "Gang"; }
    virtual void Draw();
    virtual void Update();
    void BuildRects();
};
