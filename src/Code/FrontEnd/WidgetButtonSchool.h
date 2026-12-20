#pragma once

#include "HID.h"
#include "WidgetButton.h"

class CWidgetButtonSchool : public CWidgetButton
{
    char m_szText[256];

public:
    CWidgetButtonSchool(const char *, const WidgetPosition &, const char *, int, HIDMapping);
    virtual ~CWidgetButtonSchool() {}
    virtual const char *GetName() { return "BTN SCHOOL"; }
    virtual void Draw();
};
