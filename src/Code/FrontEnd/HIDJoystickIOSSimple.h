#pragma once

#include "HID.h"
#include "HIDJoystick.h"

class CRect;

class CHIDJoystickIOSSimple : public CHIDJoystick
{
public:
    CHIDJoystickIOSSimple(const char *);
    virtual ~CHIDJoystickIOSSimple() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
};
