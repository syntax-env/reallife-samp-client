#pragma once

#include "WidgetRegion.h"

class CWidgetRegionColorPicker : public CWidgetRegion
{
public:
    CWidgetRegionColorPicker(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionColorPicker() {}
    virtual const char *GetName() { return "Color Pick"; }
    virtual float GetWidgetValue();
};
