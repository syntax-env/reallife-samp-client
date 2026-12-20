#include "HoldEffect.h"
#include "Widget.h"
#include "../Maths/Maths.h"
#include "../RwStuff/handy.h"
#include <math.h>

CHoldEffect *CHoldEffect::m_pChainHead;
CHoldEffect *CHoldEffect::m_pChainTail;

CHoldEffect::CHoldEffect(const char *pszSprite, bool bSquare, CRGBA color, bool bExplicitRender)
{
    m_pPrev = m_pChainTail;
    m_pNext = NULL;

    if (m_pPrev)
        m_pPrev->m_pNext = this;
    else
        m_pChainHead = this;

    m_pChainTail = this;

    m_fProgress = 0.0f;
    m_bSquare = bSquare;
    m_Color = color;
    m_bExplicitRender = bExplicitRender;

    if (pszSprite)
        CWidget::SetTextureStatic(m_Sprite, (char *)pszSprite);
}

CHoldEffect::~CHoldEffect()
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

void CHoldEffect::Draw()
{
    // The progress as a pie swept from 12 o'clock: up to 16 triangles of the circle (3 vertices of 2 floats each),
    // each vertex's UV its position within the widget's rectangle.
    if (m_fProgress > 0.0f && m_Sprite.mpTexture)
    {
        float fRadiansPerSegment = PI / 8.0f;
        int nSegmentsToDraw = CMaths::Max(m_fProgress * 16.0f, 1.0f);

        float fVertices[96];
        float fUVs[96];

        float fRadius = m_RectScreen.Width() * (m_bSquare ? 0.6f : 0.5f);

        for (int ndx = 0; ndx < nSegmentsToDraw; ndx++)
        {
            fVertices[ndx * 6 + 0] = (m_RectScreen.left + m_RectScreen.right) * 0.5f;
            fVertices[ndx * 6 + 1] = (m_RectScreen.top + m_RectScreen.bottom) * 0.5f;
            fUVs[ndx * 6 + 0] = 0.5f;
            fUVs[ndx * 6 + 1] = 0.5f;

            fVertices[ndx * 6 + 2] = fVertices[ndx * 6 + 0] + fRadius * cosf((ndx + 1) * fRadiansPerSegment - HALFPI);
            fVertices[ndx * 6 + 3] = fVertices[ndx * 6 + 1] + fRadius * sinf((ndx + 1) * fRadiansPerSegment - HALFPI);
            fUVs[ndx * 6 + 2] = (fVertices[ndx * 6 + 2] - m_RectScreen.left) / m_RectScreen.Width();
            fUVs[ndx * 6 + 3] = (fVertices[ndx * 6 + 3] - m_RectScreen.bottom) / m_RectScreen.Height();

            fVertices[ndx * 6 + 4] = fVertices[ndx * 6 + 0] + fRadius * cosf(ndx * fRadiansPerSegment - HALFPI);
            fVertices[ndx * 6 + 5] = fVertices[ndx * 6 + 1] + fRadius * sinf(ndx * fRadiansPerSegment - HALFPI);
            fUVs[ndx * 6 + 4] = (fVertices[ndx * 6 + 4] - m_RectScreen.left) / m_RectScreen.Width();
            fUVs[ndx * 6 + 5] = (fVertices[ndx * 6 + 5] - m_RectScreen.bottom) / m_RectScreen.Height();
        }

        SetVertices(nSegmentsToDraw * 3, fVertices, fUVs, m_Color);
        m_Sprite.SetRenderState();
        RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRILIST, maVertices, nSegmentsToDraw * 3);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    }
}

void CHoldEffect::UpdateAll()
{
    CHoldEffect *pHoldEffect = m_pChainHead;
    while (pHoldEffect)
    {
        CHoldEffect *pNext = pHoldEffect->m_pNext;
        pHoldEffect->Update();
        pHoldEffect = pNext;
    }
}

void CHoldEffect::DrawAll()
{
    CHoldEffect *pHoldEffect = m_pChainHead;
    while (pHoldEffect)
    {
        if (!pHoldEffect->m_bExplicitRender)
            pHoldEffect->Draw();
        pHoldEffect = pHoldEffect->m_pNext;
    }
}

void CHoldEffect::SetVertices(int32 number, float *pVert, float *pTc, const CRGBA &rgba)
{
    float fNearScreenZ = CSprite2d::NearScreenZ;

    // *(p + n), not p[n]: indexing compiles differently here
    for (int32 i = 0; i < number; i++)
    {
        RwIm2DVertexSetScreenX(&maVertices[i], *(pVert + i * 2));
        RwIm2DVertexSetScreenY(&maVertices[i], *(pVert + i * 2 + 1));
        RwIm2DVertexSetScreenZ(&maVertices[i], fNearScreenZ + 1.0f);
        RwIm2DVertexSetRecipCameraZ(&maVertices[i], CSprite2d::RecipNearClip);
        RwIm2DVertexSetU(&maVertices[i], *(pTc + i * 2), CSprite2d::RecipNearClip);
        RwIm2DVertexSetV(&maVertices[i], *(pTc + i * 2 + 1), CSprite2d::RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[i], rgba.red, rgba.green, rgba.blue, rgba.alpha);
    }
}
