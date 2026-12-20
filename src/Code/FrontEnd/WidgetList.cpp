#include "WidgetList.h"
#include "Frontend.h"
#include "HID.h"
#include "TouchInterface.h"
#include "../Core/Pad.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <stdlib.h>
#include <string.h>

// name ours, not the original's (unconfirmed): scroll speeds in rows per second
#define LIST_PRESS_REPEAT_TIME 0.25  // seconds between steps while the stick is held
#define LIST_STEP_SPEED_ROWS 10.0f  // a step's (or a wheel notch's) scroll speed
#define LIST_WHEEL_NOTCH 120.0f  // the wheel amount of one notch
#define LIST_MAX_SPEED_ROWS 50.0f
#define LIST_DECELERATION_ROWS 35.0f  // per second

// defined in cheat.cpp (no header of theirs is known)
bool IsCheatMenuOpen();

CWidgetList::CWidgetList(const char *pszSprite, const WidgetPosition &WidgetPos, const char **pszEntries,
                         int nNumEntries, bool bAlphabetize, bool bLocalize, bool bShowNumbers)
    : CWidget(pszSprite, WidgetPos, 0, HID_MAPPING_UNKNOWN)
{
    m_nEntries = CMaths::Min(nNumEntries, 256.0f);

    m_bLocalize = bLocalize;
    m_bAlwaysHasSelection = false;
    m_fLastTouchPositionY = 0.0f;
    m_bScrolling = false;
    m_bShowNumbers = bShowNumbers;
    m_fLastPressTime = 0.0f;

    if (bAlphabetize)
        Alphebetize(pszEntries, nNumEntries);
    else
    {
        for (int ndx = 0; ndx < m_nEntries; ndx++)
            m_ItemData[ndx] =
                ItemData(pszEntries[ndx], NULL, CRect(0.0f, 0.0f, 1.0f, 1.0f), CRGBA(255, 255, 255, 255), false);
    }

    m_fRowHeight = SCALE_HUD_Y(15.0f);
    m_fScroll = 0.0f;
    m_fScrollVelocity = 0.0f;
    m_nSelectedItem = -1;
    m_nEquippedItem = -1;

    m_ColorBorder = CRGBA(255, 255, 255, 255);
    m_ColorSelectedItemLeft = CRGBA(192, 192, 192, 192);
    m_ColorSelectedItemRight = CRGBA(192, 192, 192, 192);
    m_ColorEvenItem = CRGBA(255, 0, 0, 192);
    m_ColorOddItem = CRGBA(192, 0, 0, 192);
    m_ColorEquippedItem = CRGBA(192, 192, 0, 255);
}

void CWidgetList::Update()
{
    static bool isLastInputJoystick;

    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        if (m_nSelectedItem == -1)
            m_nSelectedItem = 0;
    }

    CWidget::Update();

    ManageAlpha();

    m_RectClient = CRect(m_RectScreen.left + 2.0f, m_RectScreen.bottom - m_fScroll + 2.0f, m_RectScreen.right - 2.0f,
                         m_RectScreen.bottom - m_fScroll + 2.0f + m_nEntries * m_fRowHeight);

    m_RectScissor = m_RectScreen;

    float fScrollable = CMaths::Max(m_fRowHeight * m_nEntries - m_RectScreen.Height() + 4.0f, 0.0f);

    if (CHID::IsReleased(HID_MAPPING_MENU_DOWN) == true || (CHID::IsPressedPositive(HID_MAPPING_PED_MOVE_Y) == true &&
                                                            m_fTime - m_fLastPressTime > LIST_PRESS_REPEAT_TIME))
    {
        m_fLastPressTime = m_fTime;

        m_nSelectedItem++;

        if (m_RectClient.bottom + m_fRowHeight * (m_nSelectedItem + 1) > m_RectScreen.top + 2.0f)
            m_fScrollVelocity = m_fRowHeight * LIST_STEP_SPEED_ROWS;

        if (m_nSelectedItem >= m_nEntries)
        {
            m_nSelectedItem = 0;
            m_fScroll = 0.0f;
            m_fScrollVelocity = 0.0f;
        }
    }

    if (CHID::IsReleased(HID_MAPPING_MENU_UP) == true || (CHID::IsPressedNegative(HID_MAPPING_PED_MOVE_Y) == true &&
                                                          m_fTime - m_fLastPressTime > LIST_PRESS_REPEAT_TIME))
    {
        m_fLastPressTime = m_fTime;

        m_nSelectedItem--;

        if (m_RectClient.bottom + m_fRowHeight * m_nSelectedItem < m_RectScreen.bottom + 2.0f)
            m_fScrollVelocity = m_fRowHeight * -LIST_STEP_SPEED_ROWS;

        if (m_nSelectedItem < 0)
        {
            m_nSelectedItem = m_nEntries - 1;
            m_fScroll = fScrollable;
            m_fScrollVelocity = 0.0f;
        }
    }

    if (CTouchInterface::IsTouchDown(m_nTouchIndex) == true && this == m_pInitialTouchWidget[m_nTouchIndex])
    {
        isLastInputJoystick = false;

        float fScroll = CTouchInterface::GetTouchPosition(m_nTouchIndex).y - m_fLastTouchPositionY;

        if (ABS(fScroll) > RsGlobal.screenHeight * 0.01f || m_bScrolling)
        {
            if (m_bScrolling)
                m_fScroll -= fScroll;

            m_fLastTouchPositionY = CTouchInterface::GetTouchPosition(m_nTouchIndex).y;
            m_bScrolling = true;

            if (!m_bAlwaysHasSelection)
                m_nSelectedItem = -1;
        }
    }

    if (CPad::GetPad(0)->GetAmountWheelMoved() != 0.0f)
        m_fScrollVelocity +=
            CPad::GetPad(0)->GetAmountWheelMoved() / -LIST_WHEEL_NOTCH * m_fRowHeight * LIST_STEP_SPEED_ROWS;

    if (CPad::GetPad(0)->GetUpArrowJustDown() ||
        (IsCheatMenuOpen() == true && CPad::GetPad(0)->LeftShoulder1JustDown()))
        m_fScroll -= m_RectScreen.Height() * 0.5f;

    if (CPad::GetPad(0)->GetDownArrowJustDown() ||
        (IsCheatMenuOpen() == true && CPad::GetPad(0)->RightShoulder1JustDown()))
        m_fScroll += m_RectScreen.Height() * 0.5f;

    float fTerminalVelocity = m_fRowHeight * LIST_MAX_SPEED_ROWS;
    m_fScrollVelocity = CMaths::Min(CMaths::Max(m_fScrollVelocity, -fTerminalVelocity), fTerminalVelocity);

    if (m_fScrollVelocity > 0.0f)
        m_fScrollVelocity =
            CMaths::Max(m_fScrollVelocity - m_fRowHeight * LIST_DECELERATION_ROWS * m_fElapsedTime, 0.0f);
    else if (m_fScrollVelocity < 0.0f)
        m_fScrollVelocity =
            CMaths::Min(m_fScrollVelocity + m_fRowHeight * LIST_DECELERATION_ROWS * m_fElapsedTime, 0.0f);

    m_fScroll += m_fScrollVelocity * m_fElapsedTime;

    m_fScroll = CMaths::Min(CMaths::Max(m_fScroll, 0.0f), fScrollable);

    if (m_fScroll == 0.0f || m_fScroll == fScrollable)
        m_fScrollVelocity = 0.0f;

    if (IsCheatMenuOpen() == true &&
        (CPad::GetPad(0)->LeftShoulder1JustDown() || CPad::GetPad(0)->RightShoulder1JustDown()))
        isLastInputJoystick = true;

    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD && IsCheatMenuOpen() == true && isLastInputJoystick == true)
    {
        if (m_RectClient.bottom + m_fRowHeight * m_nSelectedItem < m_RectScreen.bottom - m_fRowHeight + 2.0f)
            m_nSelectedItem = (m_RectScreen.bottom - m_fRowHeight + 2.0f - m_RectClient.bottom) / m_fRowHeight + 2.0f;
        else if (m_RectClient.bottom + m_fRowHeight * (m_nSelectedItem + 1) > m_RectScreen.top + m_fRowHeight - 2.0f)
            m_nSelectedItem = (m_RectScreen.top + m_fRowHeight - 2.0f - m_RectClient.bottom) / m_fRowHeight - 2.0f;
    }
}

void CWidgetList::Draw()
{
    SetScissor(m_RectScissor);

    if (m_ColorBorder.alpha && m_Color.alpha)
        CSprite2d::DrawRect(m_RectScreen, CRGBA(m_ColorBorder.red, m_ColorBorder.green, m_ColorBorder.blue,
                                                m_ColorBorder.alpha * (m_Color.alpha / 255.0f)));

    CRect RectScissor(m_RectScissor.left + 2.0f, m_RectScissor.bottom + 2.0f, m_RectScissor.right - 2.0f,
                      m_RectScissor.top - 2.0f);

    SetScissor(RectScissor);

    for (int ndx = 0; ndx < m_nEntries; ndx++)
    {
        if (m_RectClient.bottom + m_fRowHeight * ndx > m_RectScreen.bottom - m_fRowHeight + 2.0f &&
            m_RectClient.bottom + m_fRowHeight * (ndx + 1) < m_RectScreen.top + m_fRowHeight - 2.0f)
        {
            float fAlpha = GetAlphaAtIndex(ndx);

            if (ndx == m_nEquippedItem)
            {
                CSprite2d::DrawRect(CRect(m_RectClient.left, m_RectClient.bottom + m_fRowHeight * ndx,
                                          m_RectClient.right, m_RectClient.bottom + m_fRowHeight * (ndx + 1)),
                                    CRGBA(m_ColorEquippedItem.red, m_ColorEquippedItem.green, m_ColorEquippedItem.blue,
                                          fAlpha * m_ColorEquippedItem.alpha * (m_Color.alpha / 255.0f)));
            }

            CRGBA ColorLeft =
                ndx == m_nSelectedItem
                    ? CRGBA(m_ColorSelectedItemLeft.red, m_ColorSelectedItemLeft.green, m_ColorSelectedItemLeft.blue,
                            fAlpha * m_ColorSelectedItemLeft.alpha * (m_Color.alpha / 255.0f))
                : ndx % 2 == 0 ? CRGBA(m_ColorEvenItem.red, m_ColorEvenItem.green, m_ColorEvenItem.blue,
                                       fAlpha * m_ColorEvenItem.alpha * (m_Color.alpha / 255.0f))
                               : CRGBA(m_ColorOddItem.red, m_ColorOddItem.green, m_ColorOddItem.blue,
                                       fAlpha * m_ColorOddItem.alpha * (m_Color.alpha / 255.0f));

            CRGBA ColorRight =
                ndx == m_nSelectedItem
                    ? CRGBA(m_ColorSelectedItemRight.red, m_ColorSelectedItemRight.green, m_ColorSelectedItemRight.blue,
                            fAlpha * m_ColorSelectedItemRight.alpha * (m_Color.alpha / 255.0f))
                    : ColorLeft;

            CSprite2d::DrawRect(CRect(m_RectClient.left + 1.0f, m_RectClient.bottom + m_fRowHeight * ndx + 1.0f,
                                      m_RectClient.right - 1.0f, m_RectClient.bottom + m_fRowHeight * (ndx + 1) - 1.0f),
                                ColorLeft, ColorRight, ColorLeft, ColorRight);
        }
    }

    RectScissor = CRect(0.0f, 0.0f, 0.0f, 0.0f);
    SetScissor(RectScissor);
}

void CWidgetList::OnInitialTouch()
{
    CWidget::OnInitialTouch();

    for (int ndx = 0; ndx < m_nEntries; ndx++)
    {
        CRect Rect(m_RectClient.left, CMaths::Max(m_RectClient.bottom + m_fRowHeight * ndx, m_RectScreen.bottom + 2.0f),
                   m_RectClient.right,
                   CMaths::Min(m_RectClient.bottom + m_fRowHeight * (ndx + 1), m_RectScreen.top - 2.0f));

        if (Rect.IsInside(m_vecTouchAnchor[m_nTouchIndex]))
        {
            m_nSelectedItem = ndx;
            break;
        }
    }

    m_fLastTouchPositionY = CTouchInterface::GetTouchPosition(m_nTouchIndex).y;
    m_bScrolling = false;
}

bool CWidgetList::IsSwipedLeft()
{
    return CWidget::IsSwipedLeft() == true &&
           !CoordsAreInsideWidget(CTouchInterface::GetTouchPosition(m_nTouchIndex), false);
}

bool CWidgetList::IsSwipedRight()
{
    return CWidget::IsSwipedRight() == true &&
           !CoordsAreInsideWidget(CTouchInterface::GetTouchPosition(m_nTouchIndex), false);
}

int CWidgetList::GetSelectedEntry(char *pszAsciiName)
{
    if (pszAsciiName && m_nSelectedItem != -1)
        strcpy(pszAsciiName, m_ItemData[m_nSelectedItem].m_szItemName);

    return m_nSelectedItem;
}

void CWidgetList::Alphebetize(const char **pszEntries, int nEntries)
{
    char szEntries[256][128];

    for (int ndx = 0; ndx < nEntries; ndx++)
        strcpy(szEntries[ndx], pszEntries[ndx]);

    qsort(szEntries, nEntries, 128, AlphabetizeSort);

    for (int ndx = 0; ndx < m_nEntries; ndx++)
        strcpy(m_ItemData[ndx].m_szItemName, szEntries[ndx]);
}

int CWidgetList::AlphabetizeSort(const void *pObj0, const void *pObj1)
{
    const char *pObject0 = (const char *)pObj0;
    const char *pObject1 = (const char *)pObj1;

    return strcmp(pObject0, pObject1) > 0 ? 1 : -1;
}

void CWidgetList::ShrinkTextToFit(float fWidthLimit)
{
    for (int ndx = 0; ndx < m_nEntries; ndx++)
    {
        float fLength = 0.0f;

        if (m_bLocalize)
        {
            GxtChar *pString = TheText.Get(m_ItemData[ndx].m_szItemName);
            if (pString)
                fLength = CFont::GetStringWidth(pString, true, false);
        }
        else
        {
            GxtChar String[128];
            AsciiToGxtChar(m_ItemData[ndx].m_szItemName, String);
            fLength = CFont::GetStringWidth(String, true, false);
        }

        if (fLength > fWidthLimit)
        {
            m_fTextScale = fWidthLimit / fLength * m_fTextScale;
            CFont::SetScale(m_fTextScale);
        }
    }
}

float CWidgetList::GetAlphaAtIndex(int ndx)
{
    float fAlpha = 1.0f;

    float fIndexTop = m_RectClient.bottom + m_fRowHeight * ndx;
    float fIndexBottom = m_RectClient.bottom + m_fRowHeight * (ndx + 1);

    if (fIndexTop < m_RectScreen.bottom)
        fAlpha = CMaths::Max(1.0f - 1.0f / m_fRowHeight * (m_RectScreen.bottom - fIndexTop), 0.0f);
    else if (fIndexBottom > m_RectScreen.top)
        fAlpha = CMaths::Max(1.0f - 1.0f / m_fRowHeight * (fIndexBottom - m_RectScreen.top), 0.0f);

    return fAlpha;
}

void CWidgetList::AddItem(const char *pszItemName, const char *pszItemPrice)
{
    m_ItemData[m_nEntries] =
        ItemData(pszItemName, pszItemPrice, CRect(0.0f, 0.0f, 1.0f, 1.0f), CRGBA(255, 255, 255, 255), false);
    m_nEntries++;
}

bool CWidgetList::IsReleased(CVector2D *pVecOut)
{
    if (m_nSelectedItem != -1)
        return CWidget::IsReleased(pVecOut);

    return false;
}

void CWidgetList::Visualize()
{
    CWidget::Visualize();
    CSprite2d::DrawRect(m_RectClient, CRGBA(0, 0, 255, 128));
}
