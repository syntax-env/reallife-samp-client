#pragma once

#include "HID.h"
#include "HIDJoystick.h"

class CRect;

class CHIDJoystickXbox360Standard : public CHIDJoystick
{
public:
    CHIDJoystickXbox360Standard(const char *);
    virtual ~CHIDJoystickXbox360Standard() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
};
