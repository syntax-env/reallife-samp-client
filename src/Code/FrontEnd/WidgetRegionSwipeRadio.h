#pragma once

#include "WidgetRegion.h"

class CWidgetRegionSwipeRadio : public CWidgetRegion
{
public:
    CWidgetRegionSwipeRadio(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionSwipeRadio() {}
    virtual void DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha);
    virtual const char *GetName() { return "Radio"; }
    virtual bool IsSwipedLeft();
    virtual bool IsSwipedRight();
};
