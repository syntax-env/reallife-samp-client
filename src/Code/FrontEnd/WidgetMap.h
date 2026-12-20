#pragma once

#include "Widget.h"

class CWidgetMap : public CWidget
{
public:
    CWidgetMap(const char *, const WidgetPosition &);
    virtual ~CWidgetMap() {}
    virtual const char *GetName() { return "Map"; }
    virtual bool IsTouched(CVector2D *pVecOut);
};
