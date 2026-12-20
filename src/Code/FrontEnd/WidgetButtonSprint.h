#pragma once

#include "WidgetButton.h"

class CWidgetButtonSprint : public CWidgetButton
{
public:
    CWidgetButtonSprint(const char *, const WidgetPosition &);
    virtual ~CWidgetButtonSprint() {}
    virtual void DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha);
    virtual const char *GetName() { return "BTN SPRINT"; }
    virtual bool IsDoubleTapped();
    virtual void Update();
};
