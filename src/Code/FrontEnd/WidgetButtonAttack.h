#pragma once

#include "WidgetButton.h"

class CWidgetButtonAttack : public CWidgetButton
{
public:
    CWidgetButtonAttack(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonAttack() {}
    virtual const char *GetName() { return "BTN ATK"; }
    virtual void Update();
    static const char *GetTextureName();
};
