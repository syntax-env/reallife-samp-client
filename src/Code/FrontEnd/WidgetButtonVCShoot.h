#pragma once

#include "WidgetButton.h"

class CWidgetButtonVCShoot : public CWidgetButton
{
public:
    CWidgetButtonVCShoot(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonVCShoot() {}
    virtual const char *GetName() { return "VC Shoot"; }
    virtual void Update();
};
