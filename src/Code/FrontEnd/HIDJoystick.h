// Partial: declarations are added as decompiled units need them.
#pragma once

#include "HID.h"
#include "../Renderer/sprite2d.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBArray.h"

class CRect;
class CSprite2d;
class CVector2D;

struct JoystickButtonMapping
{
    int nButtonID;
    HIDMapping mapping;
    bool bAnalogPressedThisFrame;
    bool bAnalogReleasedThisFrame;
    float fLastAnalogValue;
    float fLastReleaseTime;
};

class CHIDJoystick : public CHID
{
protected:
    static bool m_bInstanceEverCreated;
    OSArray<JoystickButtonMapping> m_Mappings;
    CSprite2d m_Sprite;
    bool m_bContextButtonActive;
    CHIDJoystick(const char *);
    virtual ~CHIDJoystick() {}  // vtable 0
    virtual void InternalCacheAnalogValues(unsigned int gamepadIndex);  // vtable 7
    virtual bool InternalImplements(HIDMapping Mapping);  // vtable 0
    virtual bool InternalReplaces(HIDMapping Mapping);  // vtable 1
    virtual bool InternalIsDoubleTapped(HIDMapping Mapping);  // vtable 2
    virtual bool InternalIsJustPressed(HIDMapping Mapping);  // vtable 3
    virtual bool InternalIsPressed(HIDMapping Mapping, float *pfValueOut);  // vtable 4
    virtual bool InternalIsReleased(HIDMapping Mapping);  // vtable 5
    virtual bool InternalIsReleasedPositive(HIDMapping Mapping);  // vtable 10
    virtual bool InternalIsReleasedNegative(HIDMapping Mapping);  // vtable 11
    virtual bool InternalIsPressedPositive(HIDMapping Mapping);  // vtable 12
    virtual bool InternalIsPressedNegative(HIDMapping Mapping);  // vtable 13
    virtual bool InternalMappingIsAnalog(HIDMapping Mapping);  // vtable 14
    virtual void InternalDrawHelpIcon(const char *pszCharacters, HIDMapping Mapping, float fX, float fY, float fHeight,
                                      int nAlpha, bool bNegated);  // vtable 8
    virtual CSprite2d *InternalGetHelpSprite(const char *pszCharacters, HIDMapping Mapping, CVector2D *pvecUVLeftTop,
                                             CVector2D *pvecUVRightBottom);  // vtable 9
    virtual HIDInputType InternalGetInputType() { return HID_INPUT_TYPE_JOYPAD; }  // vtable 6
    void AddMapping(int button, HIDMapping Mapping);
    virtual CRect FindUVsFromMapping(const char *, HIDMapping, bool) = 0;  // vtable 21
    virtual void InternalUpdate();  // vtable 18
public:
    int GetButtonID(HIDMapping Mapping);
    bool MappingHasButtonID(int nButtonID);
    static bool InstanceEverCreated();
};
