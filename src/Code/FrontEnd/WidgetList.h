#pragma once

#include "Widget.h"
#include "../Maths/Rect.h"
#include "../Renderer/color.h"
#include "../Renderer/sprite2d.h"
#include <string.h>

struct ItemData
{
    char m_szItemName[128];
    char m_szItemPrice[128];
    CSprite2d m_Sprite;
    CRect m_RectUVs;
    CRGBA m_Color;
    bool m_bBorder;

    ItemData() { Reset(); }

    ItemData(const char *pszItemName, const char *pszItemPrice, const CRect &RectUVs, const CRGBA &Color, bool bBorder)
    {
        strcpy(m_szItemName, pszItemName ? pszItemName : "0");
        strcpy(m_szItemPrice, pszItemPrice ? pszItemPrice : "0");
        m_RectUVs = RectUVs;
        m_Color = Color;
        m_bBorder = bBorder;
    }

    void Reset()
    {
        strcpy(m_szItemName, "0");
        strcpy(m_szItemPrice, "0");
        m_RectUVs = CRect(0.0f, 0.0f, 1.0f, 1.0f);
        m_Color = CRGBA(255, 255, 255, 255);
        m_bBorder = false;
    }
};

class CWidgetList : public CWidget
{
protected:
    ItemData m_ItemData[256];
    CRect m_RectClient;
    CRect m_RectScissor;
    int m_nEntries;
    float m_fRowHeight;
    float m_fScroll;
    float m_fScrollVelocity;
    int m_nSelectedItem;
    int m_nEquippedItem;
    float m_fTextScale;
    float m_fLastPressTime;
    float m_fLastTouchPositionY;
    bool m_bScrolling;
    bool m_bLocalize;
    bool m_bAlwaysHasSelection;
    bool m_bShowNumbers;
    CRGBA m_ColorBorder;
    CRGBA m_ColorSelectedItemLeft;
    CRGBA m_ColorSelectedItemRight;
    CRGBA m_ColorEvenItem;
    CRGBA m_ColorOddItem;
    CRGBA m_ColorEquippedItem;

public:
    CWidgetList(const char *, const WidgetPosition &, const char **, int, bool, bool, bool);
    virtual ~CWidgetList() {}
    virtual void AddItem(const char *pszItemName, const char *pszItemPrice);
    void Alphebetize(const char **pszEntries, int nEntries);
    static int AlphabetizeSort(const void *pObj0, const void *pObj1);
    virtual void Draw();
    float GetAlphaAtIndex(int ndx);
    int GetSelectedEntry(char *pszAsciiName);
    virtual float GetWidgetValue() { return m_nSelectedItem; }
    virtual bool IsReleased(CVector2D *pVecOut);
    virtual bool IsSwiped() { return IsSwipedLeft() || IsSwipedRight(); }
    virtual bool IsSwipedLeft();
    virtual bool IsSwipedRight();
    virtual void OnInitialTouch();
    virtual void SetEquippedItem(int nValue) { m_nEquippedItem = nValue; }
    virtual void SetWidgetValue(float fValue) { m_nSelectedItem = fValue; }
    void ShrinkTextToFit(float fWidthLimit);
    virtual void Update();
    virtual void Visualize();
};
