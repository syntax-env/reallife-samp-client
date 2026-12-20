#pragma once

#include "HID.h"
#include "HIDJoystick.h"

class CRect;

class CHIDJoystickIOSExtended : public CHIDJoystick
{
public:
    CHIDJoystickIOSExtended(const char *);
    virtual ~CHIDJoystickIOSExtended() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
};
