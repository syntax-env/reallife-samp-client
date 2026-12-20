#include "WidgetButtonAnimated.h"
#include "Frontend.h"
#include "../Control/cheat.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <string.h>

CWidgetButtonAnimated *CWidgetButtonAnimated::m_pChainHead;
CWidgetButtonAnimated *CWidgetButtonAnimated::m_pChainTail;

CWidgetButtonAnimated::CWidgetButtonAnimated(const char *pszSprite, const char *pszSpriteDepressed,
                                             const WidgetPosition &Position, unsigned int nButtonFlags,
                                             unsigned int nFlags, const char *pszText, HIDMapping Mapping)
    : CWidgetButton(pszSprite, Position, nButtonFlags, nFlags | WIDGET_FLAG_CIRCULAR | WIDGET_FLAG_PRESERVE_ASPECT,
                    Mapping)
{
    m_HIDMappingInitial = m_HIDMapping;

    m_pPrev = m_pChainTail;
    m_pNext = NULL;

    if (m_pChainTail == NULL)
        m_pChainHead = this;
    else
        m_pChainTail->m_pNext = this;

    m_pChainTail = this;

    m_nFlags &= ~WIDGET_FLAG_CIRCULAR;

    if (pszSpriteDepressed)
        SetTexture(m_SpriteDepressed, (char *)pszSpriteDepressed, true);

    strcpy(m_szText, pszText ? pszText : "");

    m_TextColor = CRGBA(255, 255, 255, 255);

    m_fTextPctY = 0.5f;
}

CWidgetButtonAnimated::~CWidgetButtonAnimated()
{
    if (m_pPrev == NULL)
        m_pChainHead = m_pNext;
    else
        m_pPrev->m_pNext = m_pNext;

    if (m_pNext == NULL)
        m_pChainTail = m_pPrev;
    else
        m_pNext->m_pPrev = m_pPrev;
}

void CWidgetButtonAnimated::Update()
{
    CWidgetButton::Update();

    if ((m_nButtonFlags & BUTTON_FLAG_CAN_STICK_DOWN) && m_bEnabled && IsReleased(NULL) == true)
    {
        if (m_nButtonFlags & BUTTON_FLAG_IS_STUCK_DOWN)
            m_nButtonFlags &= ~BUTTON_FLAG_IS_STUCK_DOWN;
        else
            m_nButtonFlags |= BUTTON_FLAG_IS_STUCK_DOWN;
    }

    if (m_nButtonFlags & BUTTON_FLAG_MAPPING_DISABLED)
        m_HIDMapping = HID_MAPPING_UNKNOWN;
    else
        m_HIDMapping = m_HIDMappingInitial;
}

void CWidgetButtonAnimated::Draw()
{
    if (m_Color.alpha == 0)
        return;

    if (m_SpriteDepressed.mpTexture && (IsTouched(NULL) || (m_nButtonFlags & BUTTON_FLAG_IS_STUCK_DOWN)))
        m_SpriteDepressed.Draw(m_RectScreen, m_Color);
    else if (m_Sprite.mpTexture && !IsTouched(NULL))
        m_Sprite.Draw(m_RectScreen, m_Color);

    if (m_nButtonFlags & BUTTON_FLAG_IS_HIGHLIGHTED)
    {
        CRect RectHighlight(m_RectScreen.GetCenter().x - m_RectScreen.Width() * 0.5f,
                            m_RectScreen.GetCenter().y - m_RectScreen.Height() * 0.5f,
                            m_RectScreen.GetCenter().x + m_RectScreen.Width() * 0.5f,
                            m_RectScreen.GetCenter().y + m_RectScreen.Height() * 0.5f);

        m_Sprite.Draw(RectHighlight, CRGBA(0, 255, 0, m_Color.alpha * 0.3f));
    }

    if (strlen(m_szText) != 0)
    {
        CFont::SetBackground(false, false);
        CFont::SetProportional(true);
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetEdge(0);
        CFont::SetDropColor(CRGBA(0, 0, 0, m_Color.alpha));
        CFont::SetColor(
            CRGBA(m_TextColor.red, m_TextColor.green, m_TextColor.blue, m_TextColor.alpha / 255.0f * m_Color.alpha));

        float fScale = m_RectScreen.Height() * 0.01;
        CFont::SetScale(fScale);

        float fLength = CFont::GetStringWidth(TheText.Get(m_szText), true, false);
        float fWidthLimit = m_RectScreen.Width() * 0.65f;

        if (fLength > fWidthLimit)
        {
            fScale = fWidthLimit / fLength * fScale;
            CFont::SetScale(fScale);
        }

        // Pressed, the text moves with the button's face: 1% of its width right and down
        if (IsTouched(NULL) == true)
            CFont::PrintString(m_RectScreen.GetCenter().x + m_RectScreen.Width() * 0.01f,
                               m_RectScreen.Width() * 0.01f +
                                   (m_RectScreen.bottom + m_RectScreen.Height() * m_fTextPctY) -
                                   CFont::GetHeight(false) * 0.5f,
                               TheText.Get(m_szText));
        else
            CFont::PrintString(m_RectScreen.GetCenter().x,
                               m_RectScreen.bottom + m_RectScreen.Height() * m_fTextPctY -
                                   CFont::GetHeight(false) * 0.5f,
                               TheText.Get(m_szText));
    }

    if (CHID::Implements(m_HIDMapping) == true && ((m_nFlags & WIDGET_FLAG_DRAW_HELP_ICON) || CCheat::m_bShowMappings))
    {
        float fScale = SCALE_HUD_X(18.0f);
        CHID::DrawHelpIcon(NULL, m_HIDMapping, m_RectScreen.right - fScale, m_RectScreen.top - fScale, fScale,
                           m_Color.alpha, false);
    }
}

bool CWidgetButtonAnimated::AnyObjectEnabled()
{
    CWidgetButtonAnimated *pObject = m_pChainHead;
    while (pObject)
    {
        if (pObject->GetEnabled() == true)
            return true;
        pObject = pObject->m_pNext;
    }

    return false;
}

void CWidgetButtonAnimated::SetWidgetValue2(float fValue0, float fValue1)
{
    if (fValue0 == 1.0f)
        m_TextColor = CRGBA(0, 0, 0, 255);

    m_fTextPctY = fValue1;
}

void CWidgetButtonAnimated::SetWidgetValue(float fValue)
{
    if (fValue == 1.0f)
        m_nButtonFlags |= BUTTON_FLAG_IS_STUCK_DOWN;
    else
        m_nButtonFlags &= ~BUTTON_FLAG_IS_STUCK_DOWN;
}

float CWidgetButtonAnimated::GetWidgetValue()
{
    if (m_nButtonFlags & BUTTON_FLAG_IS_STUCK_DOWN)
        return 1.0f;

    return 0.0f;
}
