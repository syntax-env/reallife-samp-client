#pragma once

#include "WidgetRegion.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionMove : public CWidgetRegion
{
    float m_fRadians;
    float m_fTouchLimit;
    CSprite2d m_SpriteIndicator;
    CVector2D m_vecIndicatorOrigin;
    CVector2D m_vecTouchAnchorInternal;

    void ClampInternalTouchAnchor();

public:
    CWidgetRegionMove(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionMove() {}
    virtual const char *GetName() { return "Move"; }
    virtual void Draw();
    virtual void DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha);
    float GetRadians() { return m_fRadians; }
    virtual void GetWidgetValue2(float *pfValue0, float *pfValue1);
    virtual bool IsDoubleTapped();
    virtual bool IsTouched(CVector2D *pVecOut);
    virtual void OnInitialTouch();
    virtual void Update();
};
