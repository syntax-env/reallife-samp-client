#pragma once

#include "HID.h"
#include "HIDKeyboard.h"

class CRect;

class CHIDKeyboardPC : public CHIDKeyboard
{
public:
    CHIDKeyboardPC(const char *);
    virtual ~CHIDKeyboardPC() {}  // vtable 0
    virtual CRect FindUVsFromMapping(const char *pszCharacters, HIDMapping Mapping, bool bNegated);  // vtable 21
    virtual void DoDefaultMappings();  // vtable 22
};
