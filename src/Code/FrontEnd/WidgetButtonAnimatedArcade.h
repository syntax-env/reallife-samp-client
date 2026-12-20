#pragma once

#include "HID.h"
#include "WidgetButtonAnimated.h"

class CWidgetButtonAnimatedArcade : public CWidgetButtonAnimated
{
public:
    CWidgetButtonAnimatedArcade(const char *, const char *, const WidgetPosition &, unsigned int, unsigned int,
                                const char *, HIDMapping);
    virtual ~CWidgetButtonAnimatedArcade() {}
    virtual void SetWidgetValue(float fValue);
};
