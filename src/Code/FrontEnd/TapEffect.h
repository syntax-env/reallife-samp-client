#pragma once

#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/sprite2d.h"

class CTapEffect
{
    static CTapEffect *m_pChainHead;
    static CTapEffect *m_pChainTail;
    CTapEffect *m_pPrev;
    CTapEffect *m_pNext;
    CSprite2d m_Sprite;
    CVector2D m_vecScreen;
    float m_fScale;
    float m_fRate;
    CRect m_RectScreen;
    void Update();
    void Draw();

public:
    CTapEffect(const char *pszSprite, CVector2D vecScreen);
    ~CTapEffect();
    static void UpdateAll();
    static void DrawAll();
};
