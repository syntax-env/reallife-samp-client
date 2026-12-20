#pragma once

#include "WidgetButton.h"

class CWidgetButtonTargeting : public CWidgetButton
{
public:
    CWidgetButtonTargeting(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonTargeting() {}
    virtual const char *GetName() { return "TGT"; }
    virtual void Update();
};
