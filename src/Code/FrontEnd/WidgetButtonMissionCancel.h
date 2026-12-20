#pragma once

#include "WidgetButton.h"

class CWidgetButtonMissionCancel : public CWidgetButton
{
public:
    CWidgetButtonMissionCancel(const char *, const WidgetPosition &, HIDMapping);
    virtual ~CWidgetButtonMissionCancel() {}
    virtual const char *GetName() { return "BT Cancel"; }
    virtual void Update();
};
