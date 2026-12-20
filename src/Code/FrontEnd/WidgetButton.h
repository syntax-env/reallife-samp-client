// Partial: inline bodies are added as decompiled units need them.
#pragma once

#include "HID.h"
#include "Widget.h"
#include "../Renderer/sprite2d.h"

class CWidgetButton : public CWidget
{
protected:
    static CSprite2d m_StaticSprite;
    unsigned int m_nButtonFlags;
    float m_fPulssateTime;
    CSprite2d m_SpriteFill;
    float m_fFillLevel;
    float m_fTVTop;
    float m_fTVBottom;

public:
    static const int BUTTON_FLAGS_TURNS_RED = 1;
    static const int BUTTON_FLAG_CAN_STICK_DOWN = 2;
    static const int BUTTON_FLAG_IS_STUCK_DOWN = 4;
    static const int BUTTON_FLAG_IS_HIGHLIGHTED = 8;
    static const int BUTTON_FLAG_MAPPING_DISABLED = 16;
    CWidgetButton(const char *, const WidgetPosition &, unsigned int, unsigned int, HIDMapping);
    virtual ~CWidgetButton() {}
    virtual void Draw();
    virtual void DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha);
    static void DrawHelpIconExplicit(HIDMapping Mapping, const char *pszCharacters, float fX, float fY, float fHeight,
                                     int nAlpha);
    unsigned int GetButtonFlags() { return m_nButtonFlags; }
    const char *GetFillSpriteTextureName();
    virtual const char *GetName();
    virtual bool IsButton();
    virtual void Pulsate();
    void SetButtonFlags(unsigned int nButtonFlags) { m_nButtonFlags = nButtonFlags; }
    void SetFillSprite(const char *pszSprite, float fTVTop, float fTVBottom);
    virtual void Update();
};
