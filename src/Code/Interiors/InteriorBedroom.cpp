#include "Interior.h"
#include "FurnitureManager.h"
#include "../Core/General.h"
#include "../Renderer/2DEffect.h"

void Interior_c::FurnishBedroom()
{
    m_style = g_furnitureMan.GetRandomId(IT_BEDROOM, BEDROOM_TABLES, m_box->m_status);

    SetTilesStatus(m_box->m_door - 1, 0, 2, 2, TILE_DOORWAY, false);

    int32 wallId, pos, w, d;
    CEntity *pBedEntity =
        PlaceFurnitureOnWall(IT_BEDROOM, BEDROOM_BEDS, -1, 0.0f, 1, -1, -1, 0, &wallId, &pos, NULL, NULL, NULL, NULL);

    if (pos >= 1)
    {
        if (PlaceFurnitureOnWall(IT_BEDROOM, BEDROOM_TABLES, m_style, 0.0f, 1, wallId, pos - 1, 0, NULL, NULL, NULL,
                                 NULL, NULL, NULL))
        {
            int32 infoType, infoPosX, infoPosY, infoDir;
            int32 tileX, tileY;
            switch (wallId)
            {
            case 1:
                infoPosX = 1;
                infoPosY = pos - 1;
                infoType = INTINFO_BED_LEFT;
                infoDir = 2;
                tileX = 2;
                tileY = pos - 1;
                break;
            case 3:
                infoPosX = m_box->m_width - 2;
                infoPosY = pos - 1;
                infoType = INTINFO_BED_RIGHT;
                infoDir = 2;
                tileX = m_box->m_width - 3;
                tileY = pos - 1;
                break;
            case 0:
                infoPosX = pos - 1;
                infoPosY = m_box->m_depth - 2;
                infoType = INTINFO_BED_LEFT;
                infoDir = 1;
                tileX = pos - 1;
                tileY = m_box->m_depth - 3;
                break;
            case 2:
                infoPosX = pos - 1;
                infoPosY = 1;
                infoType = INTINFO_BED_RIGHT;
                infoDir = 1;
                tileX = pos - 1;
                tileY = 2;
                break;
            }

            AddInteriorInfo(infoType, infoPosX, infoPosY, infoDir, pBedEntity);
            SetTilesStatus(tileX, tileY, 1, 1, TILE_RESERVED, false);
        }
    }

    if (PlaceFurnitureOnWall(IT_BEDROOM, BEDROOM_TABLES, m_style, 0.0f, 1, wallId, pos + 2, 0, NULL, NULL, NULL, NULL,
                             NULL, NULL))
    {
        int32 infoType, infoPosX, infoPosY, infoDir;
        int32 tileX, tileY;
        switch (wallId)
        {
        case 1:
            infoPosX = 1;
            infoPosY = pos + 2;
            infoType = INTINFO_BED_RIGHT;
            infoDir = 0;
            tileX = 2;
            tileY = pos + 2;
            break;
        case 3:
            infoPosX = m_box->m_width - 2;
            infoPosY = pos + 2;
            infoType = INTINFO_BED_LEFT;
            infoDir = 0;
            tileX = m_box->m_width - 3;
            tileY = pos + 2;
            break;
        case 0:
            infoPosX = pos + 2;
            infoPosY = m_box->m_depth - 2;
            infoType = INTINFO_BED_RIGHT;
            infoDir = 3;
            tileX = pos + 2;
            tileY = m_box->m_depth - 3;
            break;
        case 2:
            infoPosX = pos + 2;
            infoPosY = 1;
            infoType = INTINFO_BED_LEFT;
            infoDir = 3;
            tileX = pos + 2;
            tileY = 2;
            break;
        }

        AddInteriorInfo(infoType, infoPosX, infoPosY, infoDir, pBedEntity);
        SetTilesStatus(tileX, tileY, 1, 1, TILE_RESERVED, false);
    }

    PlaceFurnitureOnWall(IT_BEDROOM, BEDROOM_WARDROBES, m_style, 0.0f, 1, -1, -1, 0, NULL, NULL, NULL, NULL, NULL,
                         NULL);

    PlaceFurnitureOnWall(IT_BEDROOM, BEDROOM_DRAWERS, m_style, 0.0f, 1, -1, -1, 0, NULL, NULL, NULL, NULL, NULL, NULL);

    int32 randNum, xPos, yPos;
    randNum = CGeneral::GetRandomNumberInRange(0, 100);
    if (randNum < 25)
    {
        if (PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_HIFI_TABLES, -1, 0.0f, 1, -1, -1, 0, &wallId, NULL, &xPos, &yPos,
                                 NULL, NULL))
            Bedroom_AddTableItem(IT_LOUNGE, LOUNGE_HIFIS, wallId, xPos, yPos, wallId);
    }
    else if (randNum < 50)
    {
        if (PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_HIFI_TABLES, -1, 0.0f, 1, -1, -1, 0, &wallId, NULL, &xPos, &yPos,
                                 NULL, NULL))
            Bedroom_AddTableItem(IT_LOUNGE, LOUNGE_TVS, wallId, xPos, yPos, wallId);
    }
    else if (randNum < 75)
    {
        if (PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_HIFI_TABLES, -1, 0.0f, 1, -1, -1, 0, &wallId, NULL, &xPos, &yPos,
                                 NULL, NULL))
            Bedroom_AddTableItem(IT_LOUNGE, LOUNGE_HIFIS, wallId, xPos, yPos, wallId);
        if (PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_HIFI_TABLES, -1, 0.0f, 1, -1, -1, 0, &wallId, NULL, &xPos, &yPos,
                                 NULL, NULL))
            Bedroom_AddTableItem(IT_LOUNGE, LOUNGE_TVS, wallId, xPos, yPos, wallId);
    }

    int32 randChance;
    if (m_box->m_status >= 75)
        randChance = CGeneral::GetRandomNumberInRange(0, 20);
    else if (m_box->m_status >= 50)
        randChance = CGeneral::GetRandomNumberInRange(20, 50);
    else
        randChance = CGeneral::GetRandomNumberInRange(50, 100);

    if (randChance > CGeneral::GetRandomNumberInRange(0, 60))
    {
        int32 rugX, rugY;
        if (FindEmptyTiles(2, 2, &rugX, &rugY))
        {
            Furniture_c *pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_RUGS, -1, m_box->m_status);
            PlaceObject(false, pFurn, rugX + 0.5f, rugY + 0.5f, 0.05f, 0.0f);
            SetTilesStatus(rugX, rugY, 2, 2, TILE_RESERVED, false);
        }
    }

    if (randChance > CGeneral::GetRandomNumberInRange(0, 100))
    {
        int32 magsX, magsY;
        if (FindEmptyTiles(1, 1, &magsX, &magsY))
        {
            Furniture_c *pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_MAGAZINES, -1, m_box->m_status);
            PlaceObject(false, pFurn, magsX + 0.5f, magsY + 0.5f, 0.05f, 0.0f);
            SetTilesStatus(magsX, magsY, 1, 1, TILE_RESERVED, false);
        }
    }

    if (randChance > CGeneral::GetRandomNumberInRange(0, 100))
    {
        int32 foodX, foodY;
        if (FindEmptyTiles(1, 1, &foodX, &foodY))
        {
            Furniture_c *pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_FOOD, -1, m_box->m_status);
            PlaceObject(false, pFurn, foodX + 0.5f, foodY + 0.5f, 0.05f, 0.0f);
            SetTilesStatus(foodX, foodY, 1, 1, TILE_RESERVED, false);
        }
    }

    if (randChance > CGeneral::GetRandomNumberInRange(0, 100))
    {
        int32 platesX, platesY;
        if (FindEmptyTiles(1, 1, &platesX, &platesY))
        {
            Furniture_c *pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_PLATES, -1, m_box->m_status);
            PlaceObject(false, pFurn, platesX + 0.5f, platesY + 0.5f, 0.05f, 0.0f);
            SetTilesStatus(platesX, platesY, 1, 1, TILE_RESERVED, false);
        }
    }

    if (randChance > CGeneral::GetRandomNumberInRange(0, 100))
    {
        int32 clothesX, clothesY;
        if (FindEmptyTiles(2, 2, &clothesX, &clothesY))
        {
            Furniture_c *pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_CLOTHES, -1, m_box->m_status);
            PlaceObject(false, pFurn, clothesX + 0.5f, clothesY + 0.5f, 0.05f, 0.0f);
            SetTilesStatus(clothesX, clothesY, 1, 1, TILE_RESERVED, false);
        }
    }

    Furniture_c *pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_LIGHTS, -1, m_box->m_status);

    float lightX = m_box->m_width * 0.5f - pFurn->m_width * 0.5f;
    float lightY = m_box->m_depth * 0.5f - pFurn->m_depth * 0.5f;

    PlaceFurniture(pFurn, lightX, lightY, 0.0f, 0, 0, &w, &d, false);
}

void Interior_c::Bedroom_AddTableItem(int32 interior, int32 subGroup, int32 wallId, int32 x, int32 y, int32 d)
{
    float xPos = x;
    float yPos = y;

    if (wallId == 0 || wallId == 2)
    {
        xPos += 0.5f;
    }
    else if (wallId == 1 || wallId == 3)
    {
        yPos += 0.5f;
    }

    Furniture_c *pFurnHifi = g_furnitureMan.GetFurniture(interior, subGroup, -1, m_box->m_status);
    PlaceObject(true, pFurnHifi, xPos + 0.5f, yPos + 0.5f, 0.5f, d * 90.0f);
}
