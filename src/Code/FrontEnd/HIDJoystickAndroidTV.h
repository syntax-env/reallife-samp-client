#pragma once

#include "HID.h"
#include "HIDJoystick.h"

class CRect;

class CHIDJoystickAndroidTV : public CHIDJoystick
{
public:
    CHIDJoystickAndroidTV(const char *);
    virtual ~CHIDJoystickAndroidTV() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
};
