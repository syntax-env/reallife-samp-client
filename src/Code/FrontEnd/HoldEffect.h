// Partial: inline bodies are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "../Renderer/color.h"
#include "../Renderer/sprite2d.h"
#include "../../RWMBR/SDK/driver/mbr/drvmodel.h"

class CHoldEffect
{
    static CHoldEffect *m_pChainHead;
    static CHoldEffect *m_pChainTail;
    CHoldEffect *m_pPrev;
    CHoldEffect *m_pNext;
    CSprite2d m_Sprite;
    CRect m_RectScreen;
    float m_fProgress;
    bool m_bSquare;
    CRGBA m_Color;
    bool m_bExplicitRender;
    RwIm2DVertex maVertices[48];
    void Update() {}
    void Draw();
public:
    CHoldEffect(const char *, bool, CRGBA, bool);
    ~CHoldEffect();
    static void UpdateAll();
    static void DrawAll();
    void ExplicitRender() { Draw(); }
    void SetScreenCoords(const CRect &RectScreen) { m_RectScreen = RectScreen; }
    void SetProgress(float fProgress) { m_fProgress = fProgress; }
    void SetVertices(int32 number, float *pVert, float *pTc, const CRGBA &rgba);
};
