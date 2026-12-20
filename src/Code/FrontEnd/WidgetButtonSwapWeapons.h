#pragma once

#include "WidgetButton.h"

class CWidgetButtonSwapWeapons : public CWidgetButton
{
public:
    CWidgetButtonSwapWeapons(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonSwapWeapons() {}
    virtual const char *GetName() { return "BTN SW"; }
    virtual void Update();
};
