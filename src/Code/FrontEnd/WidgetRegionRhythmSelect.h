#pragma once

#include "WidgetButton.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/color.h"
#include "../Renderer/sprite2d.h"

class CWidgetRegionRhythmSelect : public CWidgetButton
{
    int nCurrDir;
    int nPrevDir;
    int nSpritePrevAlpha;
    bool bRhythm;
    float fRadians;
    float fCurRadians;
    CRGBA SpriteNextColor;
    CRGBA SpritePrevColor;
    CVector2D vCurrAnchor;
    CVector2D vCurrPoint;
    CSprite2d mSpriteNext;
    CSprite2d mSpritePrev;
    CSprite2d mSpriteCurrent;

public:
    CWidgetRegionRhythmSelect(const char *, const WidgetPosition &);
    virtual ~CWidgetRegionRhythmSelect() {}
    const int GetCurrDir();
    const int GetPrevDir();
    const bool GetIsRhythm();
    virtual const char *GetName() { return "Rhythm"; }
    virtual void Update();
    virtual void Draw();
};
