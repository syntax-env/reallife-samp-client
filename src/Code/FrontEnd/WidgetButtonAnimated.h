#pragma once

#include "HID.h"
#include "WidgetButton.h"
#include "../Renderer/color.h"
#include "../Renderer/sprite2d.h"

class CWidgetButtonAnimated : public CWidgetButton
{
protected:
    static CWidgetButtonAnimated *m_pChainHead;
    static CWidgetButtonAnimated *m_pChainTail;
    CWidgetButtonAnimated *m_pPrev;
    CWidgetButtonAnimated *m_pNext;
    CSprite2d m_SpriteDepressed;
    char m_szText[256];
    CRGBA m_TextColor;
    float m_fTextPctY;
    HIDMapping m_HIDMappingInitial;

public:
    CWidgetButtonAnimated(const char *, const char *, const WidgetPosition &, unsigned int, unsigned int, const char *,
                          HIDMapping);
    virtual ~CWidgetButtonAnimated();
    virtual const char *GetName() { return "BTN AN"; }
    virtual void Draw();
    virtual float GetWidgetValue();
    virtual void SetWidgetValue(float fValue);
    virtual void SetWidgetValue2(float fValue0, float fValue1);
    virtual void Update();
    static bool AnyObjectEnabled();
};
