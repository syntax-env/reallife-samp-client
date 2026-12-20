// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "HID.h"
#include "../Renderer/sprite2d.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBArray.h"
#include "../../OSWrapper/OS_BASE/OS/OSKeyboard.h"

class CRect;
class CSprite2d;
class CVector2D;
struct KeyPair;

struct QueuedText
{
    HIDMapping m_Mapping;
    float m_fX;
    float m_fY;
    float m_fHeight;
    int m_nAlpha;
    bool m_bNegated;
    QueuedText()
    {
        m_Mapping = (HIDMapping)-1;
        m_fX = 0.0f;
        m_fY = 0.0f;
        m_fHeight = 0.0f;
        m_nAlpha = 0;
        m_bNegated = false;
    }
    QueuedText(HIDMapping Mapping, float fX, float fY, float fHeight, int nAlpha, bool bNegated)
    {
        m_Mapping = Mapping;
        m_fX = fX;
        m_fY = fY;
        m_fHeight = fHeight;
        m_nAlpha = nAlpha;
        m_bNegated = bNegated;
    }
};

enum MouseButtons
{
    LEFT_MOUSE_BUTTON,
    RIGHT_MOUSE_BUTTON,
    MIDDLE_MOUSE_BUTTON,
    MOUSE_WHEEL_FORWARD,
    MOUSE_WHEEL_BACKWARD,
    NUM_MOUSE_BUTTON_MAPPINGS,
};

struct KeyboardButtonMapping
{
    OSKeyboardKey key;
    HIDMapping mapping;
    bool bNegate;
    MouseButtons MouseButton;
    float fLastReleaseTime;
};

struct KeyPair
{
    OSKeyboardKey m_key;
    char m_szTag[8];
    KeyPair(OSKeyboardKey key, const char *pszTag)
    {
        m_key = key;
        strcpy(m_szTag, pszTag);
    }
};

class CHIDKeyboard : public CHID
{
protected:
    OSArray<KeyboardButtonMapping> m_Mappings;
    CSprite2d m_Sprite;
    int m_nNumTextQueued;
    QueuedText m_QueuedText[100];
    static OSArray<KeyPair> m_KeyPairs;
    CHIDKeyboard(const char *);
    virtual ~CHIDKeyboard() {}  // vtable 0
    virtual void InternalCacheAnalogValues(unsigned int gamepadIndex);  // vtable 7
    virtual bool InternalImplements(HIDMapping Mapping);  // vtable 0
    virtual bool InternalReplaces(HIDMapping Mapping);  // vtable 1
    virtual bool InternalIsDoubleTapped(HIDMapping Mapping);  // vtable 2
    virtual bool InternalIsJustPressed(HIDMapping Mapping);  // vtable 3
    virtual bool InternalIsPressed(HIDMapping Mapping, float *pfValueOut);  // vtable 4
    virtual bool InternalIsReleased(HIDMapping Mapping);  // vtable 5
    virtual void InternalDrawHelpIcon(const char *pszCharacters, HIDMapping Mapping, float fX, float fY, float fHeight,
                                      int nAlpha, bool bNegated);  // vtable 8
    virtual CSprite2d *InternalGetHelpSprite(const char *pszCharacters, HIDMapping Mapping, CVector2D *pvecUVLeftTop,
                                             CVector2D *pvecUVRightBottom);  // vtable 9
    virtual HIDInputType InternalGetInputType() { return HID_INPUT_TYPE_KEYBOARD; }  // vtable 6
    void AddMapping(OSKeyboardKey key, HIDMapping Mapping, bool bNegate, MouseButtons MouseButton);
    virtual CRect FindUVsFromMapping(const char *, HIDMapping, bool) = 0;  // vtable 21
    virtual float InternalGetMappingWeight(HIDMapping Mapping);  // vtable 15
    virtual void InternalFlushQueuedText();  // vtable 16
    virtual void InternalRemoveQueuedText();  // vtable 17
    void QueueTextRender(HIDMapping Mapping, float fX, float fY, float fHeight, int nAlpha, bool bNegated);
    virtual void DoDefaultMappings() {}  // vtable 22
public:
    static GxtChar *GetMappingString(OSKeyboardKey key);
    GxtChar *GetMappingString(HIDMapping Mapping, bool bNegate);
    static const char *GetTagName(OSKeyboardKey key);
    void ReplaceMapping(HIDMapping Mapping, OSKeyboardKey key, bool bNegate, MouseButtons MouseButton);
    static void RestoreDefaultMappings();
    bool LoadMappingsFromDisk(bool bUserStorage);
    void SaveMappingsToDisk();
};
