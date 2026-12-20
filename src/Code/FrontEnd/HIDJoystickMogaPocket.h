#pragma once

#include "HID.h"
#include "HIDJoystick.h"

class CRect;

class CHIDJoystickMogaPocket : public CHIDJoystick
{
public:
    CHIDJoystickMogaPocket(const char *);
    virtual ~CHIDJoystickMogaPocket() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
};
