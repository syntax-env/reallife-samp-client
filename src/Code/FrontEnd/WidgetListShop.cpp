#include "WidgetListShop.h"
#include "Frontend.h"
#include "TouchInterface.h"
#include "../Core/FileLoader.h"
#include "../Core/fileMgr.h"
#include "../Core/player.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../skeleton/skeleton.h"
#include <stdio.h>
#include <string.h>

SFileEntry CWidgetListShop::m_FileEntry[MAX_SHOP_FILE_ENTRIES];

CWidgetListShop::CWidgetListShop(const char *pszTitle, const char *pszSprite, const WidgetPosition &Position,
                                 const char **ppszEntries, int nEntries, bool bShowThumbs)
    : CWidgetList(pszSprite, Position, ppszEntries, nEntries, false, true, false)
{
    m_nFlags |= WIDGET_FLAG_ENABLED_IN_CUTSCENE;

    m_bAlwaysHasSelection = true;
    m_nSelectedItem = 0;

    strcpy(m_szTitle, pszTitle ? pszTitle : "");

    m_fRowHeight = SCALE_HUD_Y(40.0f);
    m_ColorBorder = CRGBA(0, 0, 0, 0);
    m_ColorSelectedItemLeft = CRGBA(255, 255, 255, 64);
    m_ColorSelectedItemRight = CRGBA(255, 255, 255, 32);
    m_ColorEvenItem = CRGBA(255, 255, 255, 0);
    m_ColorOddItem = CRGBA(255, 255, 255, 0);
    m_bShowThumbs = bShowThumbs;

    AssignImages();
}

void CWidgetListShop::Update()
{
    SetEnabled(true);

    CWidgetList::Update();

    m_RectScissor = CRect(m_RectScreen.left + 2.0f, m_RectScreen.bottom + 2.0f - m_fRowHeight,
                          m_RectScreen.right - 2.0f, m_RectScreen.top - 2.0f + m_fRowHeight);
}

void CWidgetListShop::Draw()
{
    CFont::RenderFontBuffer();

    CSprite2d::DrawRect(CRect(m_RectScreen.left, 0.0f, m_RectScreen.right, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255),
                        CRGBA(0, 0, 0, 100), CRGBA(0, 0, 0, 255), CRGBA(0, 0, 0, 100));

    CFont::SetBackground(false, false);
    CFont::SetWrapx(RsGlobal.screenWidth);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetCentreSize(SCALE_HUD_X(DEFAULT_HUD_WIDTH));
    CFont::SetProportional(true);
    CFont::SetEdge(1);

    CWidgetList::Draw();

    float fThumbSize = m_fRowHeight * 0.875f;
    float fPadding = SCALE_HUD_X(3.0f);

    SetScissor(m_RectScissor);

    for (int ndx = 0; ndx < m_nEntries; ndx++)
    {
        float fItemYTop = m_RectClient.bottom + m_fRowHeight * ndx;

        if (fItemYTop > m_RectScreen.bottom - m_fRowHeight + 2.0f &&
            m_RectClient.bottom + m_fRowHeight * (ndx + 1) < m_RectScreen.top + m_fRowHeight - 2.0f)
        {
            float fAlpha = GetAlphaAtIndex(ndx);

            CRect RectScreen(
                CMaths::Max(m_RectClient.left + fPadding, RsGlobal.screenWidth * 0.0f),
                fItemYTop + (m_fRowHeight - fThumbSize) * 0.5f,
                CMaths::Max(m_RectClient.left + fPadding + fThumbSize, RsGlobal.screenWidth * 0.0f + fThumbSize),
                fItemYTop + (m_fRowHeight - fThumbSize) * 0.5f + fThumbSize);

            if (m_ItemData[ndx].m_Sprite.mpTexture && m_bShowThumbs)
            {
                if (m_ItemData[ndx].m_bBorder)
                {
                    CSprite2d::DrawRect(
                        RectScreen, CRGBA(0, 0, 0, m_Color.alpha * (m_ItemData[ndx].m_Color.alpha / 255.0f) * fAlpha));
                    RectScreen = CRect(RectScreen.left + fPadding, RectScreen.bottom + fPadding,
                                       RectScreen.right - fPadding, RectScreen.top - fPadding);
                }

                // the car colour items draw the player's car's colour instead of an image
                if (!strcasecmp(m_ItemData[ndx].m_szItemName, "CARCOL1") ||
                    !strcasecmp(m_ItemData[ndx].m_szItemName, "CARCOL2"))
                {
                    CPlayerPed *pPlayerPed = FindPlayerPed(0);
                    if (pPlayerPed && pPlayerPed->m_pMyVehicle)
                    {
                        RwRGBA CarColor =
                            CVehicleModelInfo::ms_vehicleColourTable[!strcasecmp(m_ItemData[ndx].m_szItemName,
                                                                                 "CARCOL1")
                                                                         ? pPlayerPed->m_pMyVehicle->m_colour1
                                                                         : pPlayerPed->m_pMyVehicle->m_colour2];
                        CSprite2d::DrawRect(RectScreen,
                                            CRGBA(CarColor.red, CarColor.green, CarColor.blue,
                                                  m_Color.alpha * (m_ItemData[ndx].m_Color.alpha / 255.0f) * fAlpha));
                    }
                }
                else
                {
                    CRGBA Color(m_Color.red * (m_ItemData[ndx].m_Color.red / 255.0f),
                                m_Color.green * (m_ItemData[ndx].m_Color.green / 255.0f),
                                m_Color.blue * (m_ItemData[ndx].m_Color.blue / 255.0f),
                                m_Color.alpha * (m_ItemData[ndx].m_Color.alpha / 255.0f) * fAlpha);

                    m_ItemData[ndx].m_Sprite.Draw(RectScreen, Color, m_ItemData[ndx].m_RectUVs.left,
                                                  m_ItemData[ndx].m_RectUVs.bottom, m_ItemData[ndx].m_RectUVs.right,
                                                  m_ItemData[ndx].m_RectUVs.bottom, m_ItemData[ndx].m_RectUVs.left,
                                                  m_ItemData[ndx].m_RectUVs.top, m_ItemData[ndx].m_RectUVs.right,
                                                  m_ItemData[ndx].m_RectUVs.top);
                }
            }

            CFont::SetColor(CRGBA(255, 255, 255, fAlpha * m_Color.alpha));
            CFont::SetDropColor(CRGBA(0, 0, 0, fAlpha * m_Color.alpha));
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);

            m_fTextScale = m_fRowHeight * 0.0225f;
            CFont::SetScale(m_fTextScale);
            ShrinkTextToFit(m_RectClient.right - RectScreen.right - fPadding * 4.0f);

            float fIndent = m_bShowThumbs ? fThumbSize : fThumbSize * 0.5f;

            // a free item shows its name alone, centred in the row; the others add the price below it
            if (!strcasecmp(m_ItemData[ndx].m_szItemPrice, "0"))
            {
                float fTextY = fItemYTop + m_fRowHeight * 0.5f - CFont::GetHeight(false) * 0.5f;
                CFont::PrintString(RectScreen.left + fIndent + fPadding * 2.0f, fTextY,
                                   TheText.Get(m_ItemData[ndx].m_szItemName));
                CFont::RenderFontBuffer();
            }
            else
            {
                float fSpacing = CFont::GetHeight(false) * 0.1f;
                float fTextY = fItemYTop + m_fRowHeight * 0.5f - CFont::GetHeight(false) - fSpacing;
                CFont::PrintString(RectScreen.left + fIndent + fPadding, fTextY,
                                   TheText.Get(m_ItemData[ndx].m_szItemName));
                CFont::RenderFontBuffer();

                CFont::SetColor(CRGBA(81, 156, 66, fAlpha * m_Color.alpha));

                GxtChar FullString[256];
                GxtCharStrcpy(FullString, TheText.Get("DOLLAR"));

                GxtChar Price[256];
                AsciiToGxtChar(m_ItemData[ndx].m_szItemPrice, Price);
                GxtCharStrcat(FullString, Price);

                fTextY = fItemYTop + m_fRowHeight * 0.5f + fSpacing;
                CFont::PrintString(RectScreen.left + fIndent + fPadding, fTextY, FullString);
            }
        }
    }

    CFont::RenderFontBuffer();
    CRect RectScissor(0.0f, 0.0f, 0.0f, 0.0f);
    SetScissor(RectScissor);

    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetColor(CRGBA(255, 255, 255, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));

    float fTitleLeft = CMaths::Max(m_RectClient.left + SCALE_HUD_X(5.0f), RsGlobal.screenWidth * 0.0f);

    m_fTextScale = m_fRowHeight * 0.08f;
    CFont::SetScale(m_fTextScale);

    if (GxtChar *pString = TheText.Get(m_szTitle))
    {
        float fLength = CFont::GetStringWidth(pString, true, false);

        if (fLength > m_RectClient.right - fTitleLeft - SCALE_HUD_X(10.0f))
        {
            m_fTextScale *= (m_RectClient.right - fTitleLeft - SCALE_HUD_X(10.0f)) / fLength;
            CFont::SetScale(m_fTextScale);
        }
    }

    float fTitleTop = RsGlobal.screenHeight * 0.1f - CFont::GetHeight(false) * 0.5f;
    CFont::PrintString(fTitleLeft, fTitleTop, TheText.Get(m_szTitle));
    CFont::RenderFontBuffer();
}

void CWidgetListShop::LoadFromFile()
{
    for (int ndx = 0; ndx < MAX_SHOP_FILE_ENTRIES; ndx++)
        m_FileEntry[ndx].Reset();

    CFileMgr::SetDir("data");
    u_native nFileID = CFileMgr::OpenFile("ShopUVs.dat", "r");
    CFileMgr::SetDir("");

    int nEntries = 0;
    char *pLine;

    // one item per line: its name, its texture, the UV rectangle, an RGBA colour and TRUE for a border; lines with a
    // ';' are comments, and only the first line for each name counts
    while ((pLine = CFileLoader::LoadLine(nFileID)) != NULL)
    {
        if (*pLine == '\0' || strchr(pLine, ';'))
            continue;

        char szItemName[256] = "";
        char szFileName[256] = "";
        float fUVS[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        int nColors[4] = {255, 255, 255, 255};
        char szBorder[256] = "";

        sscanf(pLine, "%s %s %f %f %f %f %d %d %d %d %s", szItemName, szFileName, &fUVS[0], &fUVS[1], &fUVS[2],
               &fUVS[3], &nColors[0], &nColors[1], &nColors[2], &nColors[3], szBorder);

        bool bUnique = true;
        for (int ndx = 0; ndx < nEntries; ndx++)
        {
            if (!strcasecmp(m_FileEntry[ndx].m_szItemName, szItemName))
            {
                bUnique = false;
                break;
            }
        }

        if (bUnique)
        {
            m_FileEntry[nEntries++] =
                SFileEntry(szItemName, szFileName, CRect(fUVS[0], fUVS[1], fUVS[2], fUVS[3]),
                           CRGBA(nColors[0], nColors[1], nColors[2], nColors[3]), !strcasecmp(szBorder, "TRUE"));
            if (nEntries == MAX_SHOP_FILE_ENTRIES)
                break;
        }
    }

    CFileMgr::CloseFile(nFileID);
}

void CWidgetListShop::AssignImages()
{
    for (int ndx = 0; ndx < m_nEntries; ndx++)
        AssignImage(ndx);
}

void CWidgetListShop::AssignImage(int nIndex)
{
    CTouchInterface::LoadAllTextureDBs();

    for (int ndx = 0; ndx < MAX_SHOP_FILE_ENTRIES; ndx++)
    {
        if (!strcasecmp(m_FileEntry[ndx].m_szItemName, m_ItemData[nIndex].m_szItemName))
        {
            m_ItemData[nIndex].m_Sprite.SetTexture(m_FileEntry[ndx].m_szFileName);
            m_ItemData[nIndex].m_RectUVs = m_FileEntry[ndx].m_RectUVs;
            m_ItemData[nIndex].m_Color = m_FileEntry[ndx].m_Color;
            m_ItemData[nIndex].m_bBorder = m_FileEntry[ndx].m_bBorder;
            break;
        }
    }

    CTouchInterface::UnloadAllTextureDBs();
}

void CWidgetListShop::AddItem(const char *pszItemName, const char *pszItemPrice)
{
    if (pszItemName && !strcasecmp("REMCLT", pszItemName))
        m_bShowThumbs = false;

    CWidgetList::AddItem(pszItemName, pszItemPrice);
    AssignImage(m_nEntries - 1);
}
