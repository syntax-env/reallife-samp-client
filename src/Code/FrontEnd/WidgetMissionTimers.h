#pragma once

#include "Widget.h"

class CWidgetMissionTimers : public CWidget
{
public:
    CWidgetMissionTimers(const char *, const WidgetPosition &);
    virtual ~CWidgetMissionTimers() {}
    virtual void Draw();
    virtual const char *GetName() { return "Timers"; }
    virtual void Update();
};
