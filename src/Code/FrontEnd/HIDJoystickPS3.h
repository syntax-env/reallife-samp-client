#pragma once

#include "HID.h"
#include "HIDJoystick.h"

class CRect;

class CHIDJoystickPS3 : public CHIDJoystick
{
public:
    CHIDJoystickPS3(const char *);
    virtual ~CHIDJoystickPS3() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
};
