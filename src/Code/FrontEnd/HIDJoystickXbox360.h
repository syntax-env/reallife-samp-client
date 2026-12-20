#pragma once

#include "HID.h"
#include "HIDJoystick.h"

class CRect;

class CHIDJoystickXbox360 : public CHIDJoystick
{
public:
    CHIDJoystickXbox360(const char *);
    virtual ~CHIDJoystickXbox360() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
};
