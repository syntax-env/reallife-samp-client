#include "Interior.h"
#include "FurnitureManager.h"
#include "../Core/General.h"
#include "../Renderer/2DEffect.h"

// subType: the furniture group the units come from (Furnish passes IT_SHOP)
void Interior_c::FurnishShop(int32 subType)
{
    m_shopSubType = subType;

    int32 wallSize1 = m_box->m_door;
    int32 wallSize2 = m_box->m_width - m_box->m_door;

    if (wallSize1 <= 6 && wallSize2 <= 5)
    {
        return;
    }

    SetTilesStatus(0, 0, 1, 1, TILE_RESERVED, false);
    SetTilesStatus(0, m_box->m_depth - 1, 1, 1, TILE_RESERVED, false);
    SetTilesStatus(m_box->m_width - 1, 0, 1, 1, TILE_RESERVED, false);
    SetTilesStatus(m_box->m_width - 1, m_box->m_depth - 1, 1, 1, TILE_RESERVED, false);

    Shop_PlaceFixedUnits();
    Shop_FurnishEdges();
    Shop_FurnishAisles();
    Shop_FurnishCeiling();
}

// type: a unit's left piece (SHOP_UNITn_L), with its right and middle pieces at type + 1 and type + 2; facing
// down or left (dir 2 or 3), the right piece goes on the left
bool8 Interior_c::Shop_Place3PieceUnit(int32 type, int32 x, int32 y, int32 dir, int32 len)
{
    int32 w, d;
    Furniture_c *pFurnL;
    Furniture_c *pFurnM;
    Furniture_c *pFurnR;

    if (dir == INTERIOR_DIR_POS_Y || dir == INTERIOR_DIR_NEG_X)
    {
        pFurnL = g_furnitureMan.GetFurniture(m_shopSubType, type + 1, -1, m_box->m_status);
        pFurnR = g_furnitureMan.GetFurniture(m_shopSubType, type, pFurnL->m_refId, m_box->m_status);
    }
    else
    {
        pFurnL = g_furnitureMan.GetFurniture(m_shopSubType, type, -1, m_box->m_status);
        pFurnR = g_furnitureMan.GetFurniture(m_shopSubType, type + 1, pFurnL->m_refId, m_box->m_status);
    }

    pFurnM = g_furnitureMan.GetFurniture(m_shopSubType, type + 2, pFurnL->m_refId, m_box->m_status);

    if (dir == INTERIOR_DIR_NEG_Y || dir == INTERIOR_DIR_POS_Y)
    {
        PlaceFurniture(pFurnL, x, y, 0.0f, 1, dir, &w, &d, false);
        x += w;

        for (int32 i = 0; i < len - 2; i++)
        {
            PlaceFurniture(pFurnM, x, y, 0.0f, 1, dir, &w, &d, false);
            x += w;
        }

        PlaceFurniture(pFurnR, x, y, 0.0f, 1, dir, &w, &d, false);
    }
    else
    {
        PlaceFurniture(pFurnL, x, y, 0.0f, 1, dir, &w, &d, false);
        y += d;

        for (int32 i = 0; i < len - 2; i++)
        {
            PlaceFurniture(pFurnM, x, y, 0.0f, 1, dir, &w, &d, false);
            y += d;
        }

        PlaceFurniture(pFurnR, x, y, 0.0f, 1, dir, &w, &d, false);
    }

    return true;
}

int32 Interior_c::Shop_PlaceEdgeUnits(int32 type, int32 x, int32 y, int32 dir)
{
    int32 unitId;

    int32 dir2;

    if (dir == INTERIOR_DIR_NEG_Y || dir == INTERIOR_DIR_POS_Y)
    {
        dir2 = INTERIOR_DIR_POS_X;
    }
    else
    {
        dir2 = INTERIOR_DIR_POS_Y;
    }

    int32 space = GetNumEmptyTiles(x, y, dir2, 1);

    if (space < 2)
        return 1;

    int32 len = CGeneral::GetRandomNumberInRange(2, 5);

    if (space == 3)
    {
        len = 3;
    }
    else if (space - len < 0)
    {
        len = space;
    }
    else if (space - len == 1)
    {
        len--;
    }

    if (type == -1)
    {
        unitId = SHOP_UNIT4_L;
        Shop_Place3PieceUnit(unitId, x, y, dir, len);
    }
    else
    {
        Shop_Place3PieceUnit(type, x, y, dir, len);
    }

    return len;
}

int32 Interior_c::Shop_PlaceCounter(bool8 onLeft)
{
    int32 w, d;
    Furniture_c *pCheckout = g_furnitureMan.GetFurniture(IT_SHOP, SHOP_CHECKOUTS, -1, m_box->m_status);
    Furniture_c *pBasket = g_furnitureMan.GetFurniture(IT_SHOP, SHOP_BASKETS, -1, m_box->m_status);
    int32 dir = CGeneral::GetRandomNumberInRange(0, 4);

    if (onLeft)
    {
        int32 currX = m_box->m_door - 5;
        PlaceFurniture(pCheckout, currX, 1, 0.0f, 1, 0, &w, &d, false);
        SetTilesStatus(currX - 1, 0, w + 1, 1, TILE_RESERVED, false);
        PlaceFurniture(pBasket, m_box->m_door + 1, 0, 0.0f, 1, dir, &w, &d, true);
        return currX + 2;
    }
    else
    {
        int32 currX = m_box->m_door + 2;
        PlaceFurniture(pCheckout, currX, 1, 0.0f, 1, 0, &w, &d, false);
        SetTilesStatus(currX, 0, w + 1, 1, TILE_RESERVED, false);
        PlaceFurniture(pBasket, m_box->m_door - 2, 0, 0.0f, 1, dir, &w, &d, true);
        return currX + 2;
    }
}

void Interior_c::Shop_PlaceFixedUnits()
{
    if (m_box->m_door == -1)
        return;

    SetTilesStatus(m_box->m_door - 1, 0, 2, 1, TILE_DOORWAY, false);

    int32 shopKeeperX;
    int32 spaceL = m_box->m_door;
    int32 spaceR = m_box->m_width - m_box->m_door;

    if (spaceL >= 8 && spaceR >= 8)
    {
        shopKeeperX = Shop_PlaceCounter(CGeneral::GetRandomTrueFalse());
    }
    else if (spaceR >= 8)
    {
        shopKeeperX = Shop_PlaceCounter(false);
    }
    else if (spaceL >= 8)
    {
        shopKeeperX = Shop_PlaceCounter(true);
    }
    else
    {
        shopKeeperX = 0;
    }

    AddInteriorInfo(INTINFO_SHOP_COUNTER, shopKeeperX, 2.0f, 0, NULL);
    AddInteriorInfo(INTINFO_SHOPKEEPER, shopKeeperX, 0.0f, 2, NULL);
}

int32 Interior_c::Shop_GetRandomUnitType()
{
    int32 unitId = CGeneral::GetRandomNumberInRange(0, 100);

    if (unitId > 50)
    {
        unitId = SHOP_UNIT1_L;
    }
    else if (unitId > 25)
    {
        unitId = SHOP_UNIT2_L;
    }
    else if (unitId > 10)
    {
        unitId = SHOP_UNIT3_L;
    }
    else
    {
        unitId = SHOP_UNIT4_L;
    }

    return unitId;
}

void Interior_c::Shop_FurnishEdges()
{
    int32 left = 0;
    int32 right = m_box->m_width - 1;

    int32 bottom = 0;
    int32 top = m_box->m_depth - 1;

    int32 currX, currY, unitType;

    unitType = Shop_GetRandomUnitType();
    for (currX = 1; currX < right;)
    {
        currX += Shop_PlaceEdgeUnits(unitType, currX, top, 0);
    }

    unitType = Shop_GetRandomUnitType();
    top--;
    for (currY = 1; currY <= top;)
    {
        currY += Shop_PlaceEdgeUnits(unitType, left, currY, 1);
    }

    unitType = Shop_GetRandomUnitType();
    for (currY = 1; currY <= top;)
    {
        currY += Shop_PlaceEdgeUnits(unitType, right, currY, 3);
    }

    right--;

    for (int32 j = 1; j <= right; j++)
    {
        if (m_box->m_tDoorStart == -1 || j < m_box->m_tDoorStart || j > m_box->m_tDoorEnd)
        {
            Shop_AddShelfInfo(j, top, 2);
        }

        if (GetTileStatus(j, 1) == TILE_EMPTY)
        {
            SetTilesStatus(j, 1, 1, 1, TILE_RESERVED, false);
        }
    }

    top--;

    for (int32 j = 2; j <= top; j++)
    {
        if (m_box->m_lDoorStart == -1 || j < m_box->m_lDoorStart || j > m_box->m_lDoorEnd)
        {
            Shop_AddShelfInfo(1, j, 3);
        }

        if (m_box->m_rDoorStart == -1 || j < m_box->m_rDoorStart || j > m_box->m_rDoorEnd)
        {
            Shop_AddShelfInfo(right, j, 1);
        }
    }

    right--;

    for (int32 j = 2; j <= right; j++)
    {
        if (GetTileStatus(j, 2) == TILE_EMPTY)
        {
            SetTilesStatus(j, 2, 1, 1, TILE_RESERVED, false);
        }

        SetTilesStatus(j, top, 1, 1, TILE_ROUTE, false);
    }

    for (int32 j = 3; j < top; j++)
    {
        SetTilesStatus(2, j, 1, 1, TILE_ROUTE, false);
        SetTilesStatus(right, j, 1, 1, TILE_ROUTE, false);
    }

    SetTilesStatus(3, 3, right - 3, 1, TILE_ROUTE, false);
}

void Interior_c::Shop_FurnishAisles()
{
    int32 left = 3;
    int32 right = m_box->m_width - 4;

    int32 bottom = 4;
    int32 top = m_box->m_depth - 4;

    int32 width = right - left + 1;
    int32 height = top - bottom + 1;

    if (right < left || top < bottom)
    {
        return;
    }

    int32 aisleSize = 4;

    AddGotoPt(left - 1, bottom - 1, -0.5f, -0.5f);
    AddGotoPt(left - 1, top + 1, -0.5f, 0.5f);

    int32 i;
    for (i = 0; i < width; i++)
    {
        int32 currY = bottom;

        int32 unitType = Shop_GetRandomUnitType();

        if (i % aisleSize == 0)
        {
            if (i == width - 1)
            {
                // The original's lines here (502 to 508) left no code, but something was there: a loop the optimiser
                // deletes (its scope and variable go with it, so the DWARF has no trace of it) keeps case 0's test
                // from merging with its loop's guard until after GVN, which is what leaves the original's hoisted
                // `top < bottom` flag OR'd into the test. An empty branch, a `continue` or a plain dead statement
                // merges early and loses the flag. What the loop did is unknown; an empty body matches.
                for (int32 j = 0; j < height; j++)
                {
                }
            }
            else
            {
                for (int32 j = 0; j < height; j++)
                {
                    currY += Shop_PlaceEdgeUnits(unitType, left + i, currY, 3);
                }
            }
        }
        else if (i % aisleSize == 1)
        {
            for (int32 j = 0; j < height; j++)
            {
                currY += Shop_PlaceEdgeUnits(unitType, left + i, currY, 1);
            }
        }
        else if (i % aisleSize == 2)
        {
            for (int32 j = 0; j < height; j++)
            {
                Shop_AddShelfInfo(left + i, bottom + j, 3);
            }
        }
        else if (i % aisleSize == 3)
        {
            SetTilesStatus(left + i, bottom, 1, height, TILE_ROUTE, false);
            AddGotoPt(left + i, bottom - 1, -0.5f, -0.5f);
            AddGotoPt(left + i, top + 1, -0.5f, 0.5f);
        }
    }

    AddGotoPt(left + i, bottom - 1, 0.5f, -0.5f);
    AddGotoPt(left + i, top + 1, 0.5f, 0.5f);
}

void Interior_c::Shop_FurnishCeiling()
{
    // the original's body left no code, only these locals in the DWARF
    Furniture_c *pFurn;

    int32 left = 0;
    int32 right;

    int32 bottom = 0;  // unused
    int32 top;
}

void Interior_c::Shop_AddShelfInfo(int32 tileX, int32 tileY, int32 dir)
{
    static int32 lastPlacement = 2;

    if (lastPlacement > 1)
    {
        if (CGeneral::GetRandomNumberInRange(0, 100) > 60)
        {
            AddInteriorInfo(INTINFO_SHOP_SHELF, tileX, tileY, dir, NULL);
            lastPlacement = 0;
        }
    }

    lastPlacement++;
}
