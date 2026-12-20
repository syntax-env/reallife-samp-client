#pragma once

#include "WidgetButton.h"

class CWidgetButtonZoom : public CWidgetButton
{
public:
    CWidgetButtonZoom(const char *, const WidgetPosition &, HIDMapping);
    virtual ~CWidgetButtonZoom() {}
    virtual const char *GetName() { return "BT Zoom"; }
    virtual void Update();
};
