#pragma once

#include "WidgetButton.h"

class CWidgetButtonDrop : public CWidgetButton
{
public:
    CWidgetButtonDrop(const char *, const WidgetPosition &, HIDMapping);
    virtual ~CWidgetButtonDrop() {}
    virtual const char *GetName() { return "BTN DROP"; }
};
