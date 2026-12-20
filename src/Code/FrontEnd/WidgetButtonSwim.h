#pragma once

#include "WidgetButton.h"

class CWidgetButtonSwim : public CWidgetButton
{
public:
    CWidgetButtonSwim(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonSwim() {}
    virtual const char *GetName() { return "BTN SWIM"; }
    virtual void Update();
};
