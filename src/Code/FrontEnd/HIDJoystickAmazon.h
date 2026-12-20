#pragma once

#include "HID.h"
#include "HIDJoystick.h"

class CRect;

class CHIDJoystickAmazon : public CHIDJoystick
{
public:
    CHIDJoystickAmazon(const char *);
    virtual ~CHIDJoystickAmazon() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
};
