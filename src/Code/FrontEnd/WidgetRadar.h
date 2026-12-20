#pragma once

#include "Widget.h"
#include "../Renderer/sprite2d.h"

class CWidgetRadar : public CWidget
{
public:
    CSprite2d mSpriteCrossHairs;

    CWidgetRadar(const char *, const WidgetPosition &);
    virtual ~CWidgetRadar() {}
    virtual const char *GetName() { return "Radar"; }
    virtual bool IsHeldDown();
    virtual void Update();
};
