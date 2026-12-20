#pragma once

#include "WidgetRegion.h"
#include "../Maths/Rect.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionSteeringSelection : public CWidgetRegion
{
    int m_nCurrentSelection;
    int m_nInitialSelection;
    CRect mTitle;
    CSprite2d mSpriteOverlay;
    CRect mInfo;
    CRect mAnalogSelection;
    CSprite2d mSpriteNub;
    CSprite2d mSpriteCircle;
    CRect mDigitalSelection;
    CSprite2d mSpriteLeft;
    CSprite2d mSpriteRight;
    CRect mFlickSelection;
    CSprite2d mSpriteArrow;

public:
    CWidgetRegionSteeringSelection(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionSteeringSelection() {}
    virtual const char *GetName() { return "Steering Selection"; }
    virtual void Draw();
    virtual void Update();
    virtual bool IsReleased(CVector2D *pVecOut);
    void BuildRects();
    void DrawButtons();
    const int GetCurrentSelection() { return m_nCurrentSelection; }
    virtual void OnInitialTouch();
};
