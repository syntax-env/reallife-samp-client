#pragma once

#include "HID.h"
#include "HIDJoystick.h"

class CRect;

class CHIDJoystickMogaPro : public CHIDJoystick
{
public:
    CHIDJoystickMogaPro(const char *);
    virtual ~CHIDJoystickMogaPro() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
};
