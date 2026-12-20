#include "WidgetButton.h"
#include "Frontend.h"
#include "../Control/cheat.h"
#include "../skeleton/skeleton.h"
#include <math.h>

CSprite2d CWidgetButton::m_StaticSprite;

CWidgetButton::CWidgetButton(const char *pszSprite, const WidgetPosition &Position, unsigned int nButtonFlags,
                             unsigned int nFlags, HIDMapping Mapping)
    : CWidget(pszSprite, Position, nFlags | WIDGET_FLAG_CIRCULAR | WIDGET_FLAG_PRESERVE_ASPECT, Mapping)
{
    m_nButtonFlags = nButtonFlags;
    m_fPulssateTime = 0.0f;
    m_fFillLevel = 0.0f;
    m_fTVTop = 0.0f;
    m_fTVBottom = 1.0f;
}

void CWidgetButton::Update()
{
    CWidget::Update();

    // A pressed button is tinted (pale green, whatever the flag's name says)
    if (IsTouched(NULL) == true && (m_nButtonFlags & BUTTON_FLAGS_TURNS_RED))
    {
        m_Color.red = 153;
        m_Color.green = 204;
        m_Color.blue = 153;
    }
    else
    {
        m_Color.red = 255;
        m_Color.green = 255;
        m_Color.blue = 255;
    }

    ManageAlpha();
}

void CWidgetButton::Draw()
{
    if (m_Color.alpha == 0)
        return;

    if (m_Sprite.mpTexture)
        m_Sprite.Draw(m_RectScreen, m_Color);

    // A fill gauge: the fill sprite drawn plain above the level and tinted below it, m_fFillLevel mapped onto the
    // sprite's rows from m_fTVTop to m_fTVBottom (SetFillSprite)
    if (m_SpriteFill.mpTexture)
    {
        float fVisibleLevel = 1.0f - (m_fTVTop + (m_fTVBottom - m_fTVTop) * m_fFillLevel);

        CRect RectUnfilled(m_RectScreen.left, m_RectScreen.bottom, m_RectScreen.right,
                           m_RectScreen.bottom + fVisibleLevel * m_RectScreen.Height());
        m_SpriteFill.Draw(RectUnfilled, CRGBA(255, 255, 255, m_Color.alpha), 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                          fVisibleLevel, 1.0f, fVisibleLevel);

        CRect Rectfilled(m_RectScreen.left, m_RectScreen.bottom + fVisibleLevel * m_RectScreen.Height(),
                         m_RectScreen.right, m_RectScreen.top);
        m_SpriteFill.Draw(Rectfilled, CRGBA(153, 204, 153, m_Color.alpha), 0.0f, fVisibleLevel, 1.0f, fVisibleLevel,
                          0.0f, 1.0f, 1.0f, 1.0f);
    }

    if (CHID::Implements(m_HIDMapping) == true && ((m_nFlags & WIDGET_FLAG_DRAW_HELP_ICON) || CCheat::m_bShowMappings))
    {
        float fScale = m_RectScreen.Height() * 0.375f;
        CHID::DrawHelpIcon(NULL, m_HIDMapping, m_RectScreen.right - fScale, m_RectScreen.top - fScale, fScale,
                           m_Color.alpha, false);
    }
}

// Two quick bumps in size every 1.5 seconds
void CWidgetButton::Pulsate()
{
    m_fPulssateTime = fmodf(m_fPulssateTime + m_fElapsedTime, 1.5f);

    float fPhaseScale = m_fPulssateTime > 1.1f && m_fPulssateTime < 1.2f   ? (m_fPulssateTime - 1.1f) * 1.45f + 1.0f
                        : m_fPulssateTime > 1.3f && m_fPulssateTime < 1.4f ? (m_fPulssateTime - 1.3f) * 1.45f + 1.0f
                                                                           : 1.0f;

    float fScale = fPhaseScale * m_fScaleX * HUD_MULT_X;

    m_RectScreen = CRect(m_fOriginX * HUD_MULT_X - fScale, m_fOriginY * HUD_MULT_Y - fScale,
                         m_fOriginX * HUD_MULT_X + fScale, fScale + m_fOriginY * HUD_MULT_Y);
}

void CWidgetButton::SetFillSprite(const char *pszSprite, float fTVTop, float fTVBottom)
{
    m_fTVTop = fTVTop;
    m_fTVBottom = fTVBottom;

    SetTexture(m_SpriteFill, (char *)pszSprite, true);
}

void CWidgetButton::DrawHelpIcon(const char *pszCharacters, float fX, float fY, float fHeight, int nAlpha)
{
    if (CHID::Implements(m_HIDMapping) == true)
    {
        CHID::DrawHelpIcon(pszCharacters, m_HIDMapping, fX, fY, fHeight, nAlpha, false);
        return;
    }

    if (m_SpriteFill.mpTexture)
        m_SpriteFill.Draw(CRect(fX, fY, fX + fHeight, fY + fHeight), CRGBA(255, 255, 255, nAlpha));

    if (m_Sprite.mpTexture)
        m_Sprite.Draw(CRect(fX, fY, fX + fHeight, fY + fHeight), CRGBA(255, 255, 255, nAlpha));
}

void CWidgetButton::DrawHelpIconExplicit(HIDMapping Mapping, const char *pszCharacters, float fX, float fY,
                                         float fHeight, int nAlpha)
{
    if (CHID::Implements(Mapping) == true)
    {
        CHID::DrawHelpIcon(NULL, Mapping, fX, fY, fHeight, nAlpha, false);
        return;
    }

    SetTextureStatic(m_StaticSprite, (char *)pszCharacters);
    m_StaticSprite.Draw(CRect(fX, fY, fX + fHeight, fY + fHeight), CRGBA(255, 255, 255, nAlpha));
}

// in the original these are inline in WidgetButton.h, but the button units reference them out of line
inline const char *CWidgetButton::GetName()
{
    return "BTN";
}

inline bool CWidgetButton::IsButton()
{
    return true;
}
