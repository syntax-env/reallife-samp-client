#pragma once

#include "WidgetButton.h"

class CWidgetButtonRocket : public CWidgetButton
{
public:
    CWidgetButtonRocket(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonRocket() {}
    virtual const char *GetName() { return "RKT"; }
    virtual void Update();
};
