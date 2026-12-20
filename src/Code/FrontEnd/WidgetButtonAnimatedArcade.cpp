#include "WidgetButtonAnimatedArcade.h"

CWidgetButtonAnimatedArcade::CWidgetButtonAnimatedArcade(const char *pszSprite, const char *pszSpriteDepressed,
                                                         const WidgetPosition &Position, unsigned int nButtonFlags,
                                                         unsigned int nFlags, const char *pszText, HIDMapping Mapping)
    : CWidgetButtonAnimated(pszSprite, pszSpriteDepressed, Position, nButtonFlags, nFlags, pszText, Mapping)
{
}

void CWidgetButtonAnimatedArcade::SetWidgetValue(float fValue)
{
    if (fValue == 0.0f)
    {
        SetTexture(m_Sprite, (char *)"ArcadeGreenReleased", true);
        SetTexture(m_SpriteDepressed, (char *)"ArcadeGreenPressed", true);
    }
    if (fValue == 1.0f)
    {
        SetTexture(m_Sprite, (char *)"ArcadeYellowReleased", true);
        SetTexture(m_SpriteDepressed, (char *)"ArcadeYellowPressed", true);
    }
    if (fValue == 2.0f)
    {
        SetTexture(m_Sprite, (char *)"ArcadeRedReleased", true);
        SetTexture(m_SpriteDepressed, (char *)"ArcadeRedPressed", true);
    }
    if (fValue == 3.0f)
    {
        SetTexture(m_Sprite, (char *)"ArcadeBlackReleased", true);
        SetTexture(m_SpriteDepressed, (char *)"ArcadeBlackPressed", true);
    }
}
