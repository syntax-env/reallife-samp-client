#pragma once

#include "Widget.h"
#include "../Renderer/sprite2d.h"

class CWidgetRouletteSpin : public CWidget
{
    CSprite2d m_SpriteBallColor;
    int m_nBallNumber;

public:
    CWidgetRouletteSpin();
    virtual ~CWidgetRouletteSpin() {}
    virtual void Draw();
    virtual const char *GetName() { return "Rte Spin"; }
    virtual void SetWidgetValue2(float fValue0, float fValue1);
    virtual void Update();
};
