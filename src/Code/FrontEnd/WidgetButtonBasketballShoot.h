#pragma once

#include "WidgetButton.h"

class CWidgetButtonBasketballShoot : public CWidgetButton
{
public:
    CWidgetButtonBasketballShoot(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonBasketballShoot() {}
    virtual const char *GetName() { return "Basketball Shoot"; }
    virtual void Update();
};
