#include "WidgetRegion.h"
#include "Frontend.h"
#include "../skeleton/skeleton.h"

CWidgetRegion::CWidgetRegion(const char *pszSprite, const WidgetPosition &Position, int nFlags, HIDMapping Mapping)
    : CWidget(pszSprite, Position, nFlags, Mapping)
{
}

void CWidgetRegion::Update()
{
    CWidget::Update();
}

void CWidgetRegion::Draw()
{
    if (m_Sprite.mpTexture && m_Color.alpha)
        m_Sprite.Draw(m_RectScreen, m_Color);
}

float CWidgetRegion::StretchX(float x)
{
    if (RsGlobal.screenWidth == 640)
        return x;
    else
    {
        float new_size = x / DEFAULT_HUD_WIDTH * RsGlobal.screenWidth;
        return new_size;
    }
}

float CWidgetRegion::StretchY(float y)
{
    if (RsGlobal.screenHeight == 448)
        return y;
    else
    {
        float new_size = y / DEFAULT_HUD_HEIGHT * RsGlobal.screenHeight;
        return new_size;
    }
}

// rect drawn as a nine-slice frame of the sprite (its thirds): fixed corners of fCornerSize (at most half the rect),
// stretched edges and middle
void CWidgetRegion::DrawFrame(float fCornerSize, CRect rect, float fAlpha)
{
    CRGBA color(255, 255, 255, fAlpha);

    float cornerSize = fCornerSize;

    float halfWidth = rect.Width() * 0.5f;
    float halfHeight = rect.Height() * 0.5f;

    // unused
    bool skipMiddleWidth = cornerSize > halfWidth;
    bool skipMiddleHeight = cornerSize > halfHeight;

    float widthSize = MIN(halfWidth, cornerSize);
    float heightSize = MIN(halfHeight, cornerSize);

    CRect TopLeft;
    TopLeft.left = rect.left;
    TopLeft.bottom = rect.bottom;
    TopLeft.right = rect.left + widthSize;
    TopLeft.top = rect.bottom + heightSize;

    CRect TopMid;
    TopMid.left = rect.left + widthSize;
    TopMid.bottom = rect.bottom;
    TopMid.right = rect.right - widthSize;
    TopMid.top = rect.bottom + heightSize;

    CRect TopRight;
    TopRight.left = rect.right - widthSize;
    TopRight.bottom = rect.bottom;
    TopRight.right = rect.right;
    TopRight.top = rect.bottom + heightSize;

    m_Sprite.Draw(TopLeft, color, 0.0f, 0.0f, 0.33f, 0.0f, 0.0f, 0.33f, 0.33f, 0.33f);
    m_Sprite.Draw(TopMid, color, 0.33f, 0.0f, 0.66f, 0.0f, 0.33f, 0.33f, 0.66f, 0.33f);
    m_Sprite.Draw(TopRight, color, 0.66f, 0.0f, 1.0f, 0.0f, 0.66f, 0.33f, 1.0f, 0.33f);

    CRect MidLeft;
    MidLeft.left = rect.left;
    MidLeft.bottom = rect.bottom + heightSize;
    MidLeft.right = rect.left + widthSize;
    MidLeft.top = rect.top - heightSize;

    CRect MidMid;
    MidMid.left = rect.left + widthSize;
    MidMid.bottom = rect.bottom + heightSize;
    MidMid.right = rect.right - widthSize;
    MidMid.top = rect.top - heightSize;

    CRect MidRight;
    MidRight.left = rect.right - widthSize;
    MidRight.bottom = rect.bottom + heightSize;
    MidRight.right = rect.right;
    MidRight.top = rect.top - heightSize;

    m_Sprite.Draw(MidLeft, color, 0.0f, 0.33f, 0.33f, 0.33f, 0.0f, 0.66f, 0.33f, 0.66f);
    m_Sprite.Draw(MidMid, color, 0.33f, 0.33f, 0.66f, 0.33f, 0.33f, 0.66f, 0.66f, 0.66f);
    m_Sprite.Draw(MidRight, color, 0.66f, 0.33f, 1.0f, 0.33f, 0.66f, 0.66f, 1.0f, 0.66f);

    CRect BottomLeft;
    BottomLeft.left = rect.left;
    BottomLeft.bottom = rect.top - heightSize;
    BottomLeft.right = rect.left + widthSize;
    BottomLeft.top = rect.top;

    CRect BottomMid;
    BottomMid.left = rect.left + widthSize;
    BottomMid.bottom = rect.top - heightSize;
    BottomMid.right = rect.right - widthSize;
    BottomMid.top = rect.top;

    CRect BottomRight;
    BottomRight.left = rect.right - widthSize;
    BottomRight.bottom = rect.top - heightSize;
    BottomRight.right = rect.right;
    BottomRight.top = rect.top;

    m_Sprite.Draw(BottomLeft, color, 0.0f, 0.66f, 0.33f, 0.66f, 0.0f, 1.0f, 0.33f, 1.0f);
    m_Sprite.Draw(BottomMid, color, 0.33f, 0.66f, 0.66f, 0.66f, 0.33f, 1.0f, 0.66f, 1.0f);
    m_Sprite.Draw(BottomRight, color, 0.66f, 0.66f, 1.0f, 0.66f, 0.66f, 1.0f, 1.0f, 1.0f);
}
