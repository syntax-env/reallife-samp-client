#pragma once

#include "Widget.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/sprite2d.h"

class CWidgetThumbCircle : public CWidget
{
    CSprite2d m_SpriteIndicator;
    CVector2D m_vecIndicatorOrigin;
    CVector2D m_vecMouseToOrigin;
    CRect m_RectClient;
    CRect m_RectTop;
    CRect m_RectBottom;
    float m_fPower;
    float m_fLosePowerRate;
    float m_fGainPowerRate;
    float m_fDragDirection;
    int m_nLastSubsection;

public:
    CWidgetThumbCircle(const char *, const WidgetPosition &);
    virtual ~CWidgetThumbCircle() {}
    virtual void Draw();
    virtual const char *GetName() { return "Circle"; }
    virtual float GetWidgetValue();
    virtual void OnInitialTouch()
    {
        CWidget::OnInitialTouch();
        m_vecIndicatorOrigin = m_vecTouchAnchor[m_nTouchIndex];
    }
    virtual void SetWidgetValue(float fValue);
    virtual void Update();
};
