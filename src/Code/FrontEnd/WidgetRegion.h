#pragma once

#include "HID.h"
#include "Widget.h"

class CWidgetRegion : public CWidget
{
public:
    CWidgetRegion(const char *, const WidgetPosition &, int, HIDMapping);
    virtual ~CWidgetRegion() {}
    virtual void Draw();
    void DrawFrame(float fCornerSize, CRect rect, float fAlpha);
    virtual const char *GetName() { return "RGN"; }
    virtual bool IsRegion() { return true; }
    float StretchX(float x);
    float StretchY(float y);
    virtual void Update();
};
