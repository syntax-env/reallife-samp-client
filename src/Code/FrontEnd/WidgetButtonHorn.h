#pragma once

#include "WidgetButton.h"

class CWidgetButtonHorn : public CWidgetButton
{
public:
    CWidgetButtonHorn(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonHorn() {}
    virtual const char *GetName() { return "BT Horn"; }
    virtual void Update();
    void SetupPositionAndScale();
};
