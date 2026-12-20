#pragma once

#include "TouchInterface.h"
#include "Widget.h"
#include "../Maths/Rect.h"
#include "../Renderer/color.h"
#include "../Renderer/sprite2d.h"

class CWidgetSlider : public CWidget
{
    int m_nNotches;
    float m_fNotchValues[100];
    float m_fSliderPosition;
    int m_nCurrentNotch;
    unsigned int m_nSliderFlags;
    CSprite2d m_SpriteThumb;
    CSprite2d m_SpriteNotch;
    CRect m_RectBar;
    CTouchInterface::WidgetIDs m_LeftControlButtonID;
    CTouchInterface::WidgetIDs m_RightControlButtonID;
    CRGBA m_ColorBar;
    CRGBA m_ColorThumb;

public:
    static const int SLIDER_FLAGS_SHOW_NOTCHES = 1;
    static const int SLIDER_FLAGS_ALLOW_RANDOM_ACCESS = 2;
    static const int SLIDER_FLAGS_SHOW_FLOATS = 4;
    static const int SLIDER_FLAGS_SHOW_INTS = 8;
    static const int SLIDER_FLAGS_SHOW_PCT = 16;
    static const int SLIDER_FLAGS_SHOW_NONE = 32;
    static const int SLIDER_FLAGS_HAS_CONTROL_BUTTONS = 64;

private:
    virtual void Draw();
    virtual const char *GetName() { return "Slider"; }
    float GetNotchedValue();
    float GetTweenedValue();
    virtual float GetWidgetValue()
    {
        return (m_nSliderFlags & SLIDER_FLAGS_ALLOW_RANDOM_ACCESS) ? GetTweenedValue() : GetNotchedValue();
    }
    void SetupNotches(int nNotches, float fMin, float fMax);
    virtual void Update();

public:
    CWidgetSlider(const char *, const WidgetPosition &, unsigned int, unsigned int, unsigned int,
                  CTouchInterface::WidgetIDs, CTouchInterface::WidgetIDs);
    virtual ~CWidgetSlider() {}
    void SetColors(CRGBA, CRGBA);
    virtual void SetSliderRange(float fMinValue, float fMaxValue);
    virtual void SetWidgetValue(float fValue);
};
