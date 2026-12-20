#pragma once

#include "WidgetButton.h"

class CWidgetButtonHelpText : public CWidgetButton
{
public:
    CWidgetButtonHelpText(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonHelpText() {}
    virtual void Draw() {}
    virtual const char *GetName() { return "BTN HLP"; }
};
