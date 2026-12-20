#include "TapEffect.h"
#include "Frontend.h"
#include "Widget.h"
#include "../Maths/Maths.h"
#include "../Renderer/color.h"
#include "../skeleton/skeleton.h"

CTapEffect *CTapEffect::m_pChainHead;
CTapEffect *CTapEffect::m_pChainTail;

CTapEffect::CTapEffect(const char *pszSprite, CVector2D vecScreen)
{
    m_pPrev = m_pChainTail;
    m_pNext = NULL;

    if (m_pPrev)
        m_pPrev->m_pNext = this;
    else
        m_pChainHead = this;

    m_pChainTail = this;

    // Kept in the 640x448 base screen, scaled to the real one when drawn.
    m_vecScreen = CVector2D(vecScreen.x / RsGlobal.screenWidth * DEFAULT_HUD_WIDTH,
                            vecScreen.y / RsGlobal.screenHeight * DEFAULT_HUD_HEIGHT);
    m_fScale = 0.0f;
    m_fRate = 200.0f;

    if (pszSprite)
        CWidget::SetTextureStatic(m_Sprite, (char *)pszSprite);
}

CTapEffect::~CTapEffect()
{
    if (m_pPrev)
        m_pPrev->m_pNext = m_pNext;
    else
        m_pChainHead = m_pNext;

    if (m_pNext)
        m_pNext->m_pPrev = m_pPrev;
    else
        m_pChainTail = m_pPrev;
}

// The ripple grows, slowing down, and removes itself once its radius passes 60 (in 640-wide screen units),
// fading out over the last 30 (Draw).
void CTapEffect::Update()
{
    m_fScale += CWidget::GetElapsedTime() * m_fRate;
    m_fRate = CMaths::Max(m_fRate - 250.0 * CWidget::GetElapsedTime(), 25.0f);

    float fScale = HUD_MULT_X * m_fScale;

    m_RectScreen = CRect(m_vecScreen.x * HUD_MULT_X - fScale, m_vecScreen.y * HUD_MULT_Y - fScale,
                         m_vecScreen.x * HUD_MULT_X + fScale, fScale + m_vecScreen.y * HUD_MULT_Y);

    if (m_fScale > 60.0f)
        delete this;
}

void CTapEffect::Draw()
{
    if (m_Sprite.mpTexture)
    {
        float fAlpha = 128.0f;
        if (m_fScale > 30.0f)
            fAlpha = (1.0f - (m_fScale - 30.0f) / 30.0f) * 128.0f;
        m_Sprite.Draw(m_RectScreen, CRGBA(255, 255, 255, fAlpha));
    }
}

void CTapEffect::UpdateAll()
{
    CTapEffect *pTapEffect = m_pChainHead;
    while (pTapEffect)
    {
        CTapEffect *pNext = pTapEffect->m_pNext;  // Update() may delete the effect
        pTapEffect->Update();
        pTapEffect = pNext;
    }
}

void CTapEffect::DrawAll()
{
    CTapEffect *pTapEffect;

    for (pTapEffect = m_pChainHead; pTapEffect; pTapEffect = pTapEffect->m_pNext)
        pTapEffect->Draw();
}
