#pragma once

#include "WidgetList.h"
#include "../Maths/Rect.h"
#include "../Renderer/color.h"

// the size of CWidgetListShop::m_FileEntry (ShopUVs.dat's items); name ours, not the original's (unconfirmed)
#define MAX_SHOP_FILE_ENTRIES 800

struct SFileEntry
{
    char m_szItemName[32];
    char m_szFileName[32];
    CRect m_RectUVs;
    CRGBA m_Color;
    bool m_bBorder;

    SFileEntry() { Reset(); }

    SFileEntry(const char *pszItemName, const char *pszFileName, const CRect &RectUVs, const CRGBA &Color, bool bBorder)
    {
        strcpy(m_szItemName, pszItemName);
        strcpy(m_szFileName, pszFileName);
        m_RectUVs = RectUVs;
        m_Color = Color;
        m_bBorder = bBorder;
    }

    void Reset()
    {
        m_szItemName[0] = '\0';
        m_szFileName[0] = '\0';
        m_RectUVs = CRect(0.0f, 0.0f, 1.0f, 1.0f);
        m_Color = CRGBA(255, 255, 255, 255);
        m_bBorder = false;
    }
};

class CWidgetListShop : public CWidgetList
{
    static SFileEntry m_FileEntry[MAX_SHOP_FILE_ENTRIES];
    char m_szTitle[256];
    bool m_bShowThumbs;

public:
    CWidgetListShop(const char *, const char *, const WidgetPosition &, const char **, int, bool);
    virtual ~CWidgetListShop() {}
    virtual void AddItem(const char *pszItemName, const char *pszItemPrice);
    void AssignImage(int nIndex);
    void AssignImages();
    virtual void Draw();
    virtual const char *GetName() { return "ListShop"; }
    static void LoadFromFile();
    virtual void Update();
};
