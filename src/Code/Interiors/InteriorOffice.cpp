#include "Interior.h"
#include "FurnitureManager.h"
#include "../Core/General.h"
#include "../Maths/Maths.h"
#include "../Renderer/2DEffect.h"

// The type, formation, pedChance and wall arguments the callees don't use are passed as undefined values in the
// original (LLVM's dead argument elimination), so what the source passed for them is unknown, except where the DWARF
// keeps a local's value (pedChance's 70 in Office_PlaceEdgeDesks and Office_PlaceDeskQuad).

void Interior_c::FurnishOffice()
{
    SetTilesStatus(0, 0, 2, 2, TILE_RESERVED, false);
    SetTilesStatus(0, m_box->m_depth - 2, 2, 2, TILE_RESERVED, false);
    SetTilesStatus(m_box->m_width - 2, 0, 2, 2, TILE_RESERVED, false);
    SetTilesStatus(m_box->m_width - 2, m_box->m_depth - 2, 2, 2, TILE_RESERVED, false);

    m_style = g_furnitureMan.GetRandomId(IT_OFFICE, OFFICE_DESKS, m_box->m_status);
    m_style2 = g_furnitureMan.GetRandomId(IT_OFFICE, OFFICE_CHAIRS, m_box->m_status);

    Office_FurnishEdges();
    Office_FurnishCenter();
    Shop_FurnishCeiling();
}

int32 Interior_c::Office_PlaceEdgeDesks(int32 type, int32 x, int32 y, int32 dir, int32 wall)
{
    int32 rand = CGeneral::GetRandomNumberInRange(0, 100);
    int32 busyness = CGeneral::GetRandomNumberInRange(30, 70);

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

    int32 pedChance = 70;
    int32 maxDesks = space / 2;
    int32 numDesks = MIN(maxDesks, CGeneral::GetRandomNumberInRange(2, 4));
    int32 len = 0;

    if (rand > busyness)
        return 1;

    for (int32 i = 0; i < numDesks; i++)
    {
        int32 deskDir = (dir + 2) & 3;
        bool8 check1 = false;  // unused: the DWARF lists them, with no use
        bool8 check2 = false;

        switch (wall)
        {
        case 0:
            len += Office_PlaceDesk(x + len, y - 1, deskDir, pedChance, false, m_style);
            break;

        case 3:
            len += Office_PlaceDesk(x - 1, y + len, deskDir, pedChance, false, m_style);
            break;

        case 1:
            len += Office_PlaceDesk(x, y + len, deskDir, pedChance, false, m_style);
            break;

        case 2:
            len += Office_PlaceDesk(x + len, y, deskDir, pedChance, false, m_style);
            break;
        }
    }

    return len + 1;
}

int32 Interior_c::Office_PlaceEdgeFillers(int32 type, int32 x, int32 y, int32 dir, int32 wall)
{
    static bool8 placedWater = false;
    int32 rand = CGeneral::GetRandomNumberInRange(0, 100);
    Furniture_c *pFurn;
    int32 w, d;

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

    if (space < 1)
        return 1;

    int32 attX = x;
    int32 attY = y;

    switch (dir)
    {
    case INTERIOR_DIR_POS_Y:
        attY = y + 1;
        break;

    case INTERIOR_DIR_NEG_Y:
        attY = y - 1;
        break;

    case INTERIOR_DIR_NEG_X:
        attX = x - 1;
        break;

    case INTERIOR_DIR_POS_X:
        attX = x + 1;
        break;
    }

    if (type == -1)
    {
        if (rand > 90 && !placedWater)
        {
            pFurn = g_furnitureMan.GetFurniture(IT_OFFICE, OFFICE_WATERCOOLERS, -1, m_box->m_status);
            if (pFurn)
            {
                AddInteriorInfo(INTINFO_OFFICE_UNIT, attX, attY, (dir + 2) & 3, NULL);
            }
            placedWater = true;
        }
        else if (rand > 75)
        {
            dir = CGeneral::GetRandomNumberInRange(0, 5);
            pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_PLANTS, -1, m_box->m_status);
        }
        else if (rand > 25)
        {
            pFurn = g_furnitureMan.GetFurniture(IT_OFFICE, OFFICE_FILINGCABS, -1, m_box->m_status);
            if (pFurn)
            {
                AddInteriorInfo(INTINFO_OFFICE_UNIT, attX, attY, (dir + 2) & 3, NULL);
            }
        }
        else
        {
            return 1;
        }
    }
    else
    {
        pFurn = g_furnitureMan.GetFurniture(IT_OFFICE, type, -1, m_box->m_status);
    }

    PlaceFurniture(pFurn, x, y, 0.0f, 1, dir, &w, &d, false);

    return w;
}

void Interior_c::Office_FurnishEdges()
{
    int32 bottom = 2;
    int32 top = m_box->m_depth - 3;

    int32 left = 2;
    int32 right = m_box->m_width - 3;

    for (int32 j = left; j <= right; j++)
    {
        SetTilesStatus(j, top, 1, 1, TILE_ROUTE, false);
        SetTilesStatus(j, bottom, 1, 1, TILE_ROUTE, false);
    }

    for (int32 j = bottom; j <= top; j++)
    {
        SetTilesStatus(left, j, 1, 1, TILE_ROUTE, false);
        SetTilesStatus(right, j, 1, 1, TILE_ROUTE, false);
    }

    AddGotoPt(left, bottom, 0.5f, 0.5f);
    AddGotoPt(left, top, 0.5f, -0.5f);
    AddGotoPt(right, bottom, -0.5f, 0.5f);
    AddGotoPt(right, top, -0.5f, -0.5f);

    right = m_box->m_width - 1;
    top = m_box->m_depth - 1;

    int32 currX, currY;

    SetTilesStatus(m_box->m_door - 2, 0, 4, 2, TILE_DOORWAY, false);

    for (currX = 1; currX < right;)
    {
        currX += Office_PlaceEdgeDesks(0, currX, 0, 2, 2);
    }

    for (currX = 1; currX < right;)
    {
        currX += Office_PlaceEdgeDesks(0, currX, top, 0, 0);
    }

    top--;

    for (currY = 1; currY <= top;)
    {
        currY += Office_PlaceEdgeDesks(0, 0, currY, 1, 1);
    }

    for (currY = 1; currY <= top;)
    {
        currY += Office_PlaceEdgeDesks(0, right, currY, 3, 3);
    }

    top++;

    for (currX = 1; currX < right;)
    {
        currX += Office_PlaceEdgeFillers(-1, currX, 0, 2, 2);
    }

    for (currX = 1; currX < right;)
    {
        currX += Office_PlaceEdgeFillers(-1, currX, top, 0, 0);
    }

    top--;

    for (currY = 1; currY <= top;)
    {
        currY += Office_PlaceEdgeFillers(-1, 0, currY, 1, 1);
    }

    for (currY = 1; currY <= top;)
    {
        currY += Office_PlaceEdgeFillers(-1, right, currY, 3, 3);
    }
}

void Interior_c::Office_FurnishCenter()
{
    int32 left = 3;
    int32 right = m_box->m_width - 3;

    int32 bottom = 3;
    int32 top = m_box->m_depth - 3;

    int32 width = right - left;
    int32 height = top - bottom;

    int32 numX = width / 6;
    int32 numY = height / 6;

    int32 offX = (width - numX * 6) / 2;
    int32 offY = (height - numY * 6) / 2;

    if (width > 0 && height > 0)
    {
        for (int32 i = 0; i < numX; i++)
        {
            for (int32 j = 0; j < numY; j++)
            {
                Office_PlaceDeskQuad(0, left + 3 + offX + i * 6, bottom + 3 + offY + j * 6, m_style);
            }
        }
    }
}

int32 Interior_c::Office_PlaceDeskQuad(int32 formation, int32 tileX, int32 tileY, int32 type)
{
    int32 pedChance = 70;

    Office_PlaceDesk(tileX, tileY - 2, 2, pedChance, false, type);
    Office_PlaceDesk(tileX, tileY, 0, pedChance, false, type);
    Office_PlaceDesk(tileX - 2, tileY, 0, pedChance, false, type);
    Office_PlaceDesk(tileX - 2, tileY - 2, 2, pedChance, false, type);

    SetTilesStatus(tileX - 3, tileY - 3, 6, 1, TILE_ROUTE, false);
    SetTilesStatus(tileX - 3, tileY + 2, 6, 1, TILE_ROUTE, false);

    SetTilesStatus(tileX - 3, tileY - 2, 1, 4, TILE_ROUTE, false);
    SetTilesStatus(tileX + 2, tileY - 2, 1, 4, TILE_ROUTE, false);

    return 6;
}

int32 Interior_c::Office_PlaceDesk(int32 tileX, int32 tileY, int32 dir, int32 pedChance, bool8 lShape, int32 type)
{
    int32 w, d;
    Furniture_c *pFurn;

    int32 furnDir = (dir + 2) & 3;

    int32 deskX = tileX;
    int32 deskY = tileY;

    if (dir == INTERIOR_DIR_POS_Y)
    {
        deskY = tileY + 1;
    }

    if (dir == INTERIOR_DIR_POS_X)
    {
        deskX = tileX + 1;
    }

    pFurn = g_furnitureMan.GetFurniture(IT_OFFICE, OFFICE_DESKS, type, m_box->m_status);

    CEntity *pDeskEntity = PlaceFurniture(pFurn, deskX, deskY, 0.0f, 1, furnDir, &w, &d, false);

    if (pDeskEntity == NULL)
        return 1;

    int32 chairX = tileX;
    int32 chairY = tileY;

    int32 bSideChairX = tileX;
    int32 bSideChairY = tileY;

    if (dir == INTERIOR_DIR_POS_Y)
    {
        chairX = tileX + 1;
    }
    else if (dir == INTERIOR_DIR_NEG_Y)
    {
        chairY = tileY + 1;
        bSideChairX = tileX + 1;
        bSideChairY = tileY + 1;
    }
    else if (dir == INTERIOR_DIR_NEG_X)
    {
        chairX = tileX + 1;
        chairY = tileY + 1;
        bSideChairX = tileX + 1;
    }
    else if (dir == INTERIOR_DIR_POS_X)
    {
        bSideChairY = tileY + 1;
    }

    pFurn = g_furnitureMan.GetFurniture(IT_OFFICE, OFFICE_CHAIRS, m_style2, m_box->m_status);
    CEntity *pChairEntity = PlaceFurniture(pFurn, chairX, chairY, 0.0f, 1, furnDir, &w, &d, true);

    float posX = chairX;
    float posY = chairY;

    switch (furnDir)
    {
    case 2:
        posY += 0.5f;
        break;

    case 0:
        posY -= 0.5f;
        break;

    case 3:
        posX -= 0.5f;
        break;

    case 1:
        posX += 0.5f;
        break;
    }

    AddInteriorInfo(INTINFO_DESK, posX, posY, (furnDir + 2) & 3, pChairEntity);

    SetTilesStatus(bSideChairX, bSideChairY, 1, 1, TILE_RESERVED, true);

    return 2;
}
