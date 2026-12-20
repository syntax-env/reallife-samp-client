#pragma once

#include "Widget.h"

class CWidgetVitalStats : public CWidget
{
public:
    CWidgetVitalStats(const char *, const WidgetPosition &);
    virtual ~CWidgetVitalStats() {}
    virtual void Draw();
    virtual const char *GetName() { return "Vital Stats"; }
    virtual void Update();
};
