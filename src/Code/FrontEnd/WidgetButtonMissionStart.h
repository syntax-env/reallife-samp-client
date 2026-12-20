#pragma once

#include "WidgetButton.h"

class CWidgetButtonMissionStart : public CWidgetButton
{
public:
    CWidgetButtonMissionStart(const char *, const WidgetPosition &, HIDMapping);
    virtual ~CWidgetButtonMissionStart() {}
    virtual const char *GetName() { return "BT Start"; }
    virtual void Update();
};
