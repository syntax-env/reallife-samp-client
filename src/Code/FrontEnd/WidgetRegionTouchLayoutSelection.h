#pragma once

#include "WidgetRegion.h"
#include "../Maths/Rect.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionTouchLayoutSelection : public CWidgetRegion
{
    int m_nCurrentSelection;
    int m_nInitialSelection;
    CRect mTitle;
    CSprite2d mSpriteOverlay;
    CRect mClassicSelection;
    CSprite2d mSpriteCrouch;
    CSprite2d mSpriteSprint;
    CSprite2d mSpriteSprintRim;
    CRect mAdvancedSelection;
    CSprite2d mSpriteRunningMan;
    CSprite2d mSpriteRunningManBack;
    CSprite2d mSpriteAttack;

public:
    CWidgetRegionTouchLayoutSelection(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionTouchLayoutSelection() {}
    virtual const char *GetName() { return "Touch Layout Selection"; }
    virtual void Draw();
    virtual void Update();
    virtual bool IsReleased(CVector2D *pVecOut);
    void BuildRects();
    void DrawClassicButtons();
    void DrawAdaptedButtons();
    const int GetCurrentSelection();
    virtual void OnInitialTouch();
};
