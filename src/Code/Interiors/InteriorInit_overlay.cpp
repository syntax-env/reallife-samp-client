#include "InteriorManager.h"
#include "FurnitureManager.h"
#include "../Collision/ColModel.h"
#include "../Core/FileLoader.h"
#include "../Core/fileMgr.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include <stdio.h>
#include <string.h>

bool8 InteriorManager_c::Init()
{
    m_freeze = false;
    m_active = true;
    m_activePeds = true;

    for (int32 i = 0; i < 8; i++)
    {
        g_interiorMan.ReturnInteriorToPool(&m_interiors[i]);
    }

    for (int32 i = 0; i < 8; i++)
    {
        m_interiorGroups[i].m_id = i;
        m_interiorGroupPool.AddItem(&m_interiorGroups[i]);
    }

    g_furnitureMan.Init();

    m_pEntryExit = NULL;

    m_numStealInfosIds = 0;
    m_numStealableObjects = 0;

    for (int32 i = 0; i < 16; i++)
    {
        m_pedsAlive[i] = true;
    }

    m_timeLastPickupsGenerated = -180000;

    return true;
}

int32 FurnitureManager_c::Init()
{
    g_currSubGroupId = 0;
    g_currFurnitureId = 0;

    for (int32 i = 0; i < 512; i++)
    {
        m_furnitureEntityPool.AddItem(&m_furnitureEntities[i]);
    }

    for (int32 i = 0; i < MAX_NUM_INTERIOR_TYPES; i++)
    {
        m_groups[i].Init();
    }

    LoadFurniture();

    return true;
}

void FurnitureManager_c::LoadFurniture()
{
    u_native fileId = CFileMgr::OpenFile("data\\furnitur.dat", "rb");

    char *pLine;
    int32 groupId = -1;
    int32 subGroupId = -1;

    while ((pLine = CFileLoader::LoadLine(fileId)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        char tag[32];
        sscanf(pLine, "%s", tag);

        if (strcmp(tag, "GROUP:") == 0)
        {
            char groupString[64];
            sscanf(pLine, "%s %s", tag, groupString);
            groupId = GetGroupId(groupString);
        }
        else if (strcmp(tag, "SUBGROUP:") == 0)
        {
            char subGroupString[64];
            int32 minW, maxW, minD, maxD, onWindow, isTall, isStealable;
            sscanf(pLine, "%s %s %d %d %d %d %d %d %d", tag, subGroupString, &minW, &minD, &maxW, &maxD, &onWindow,
                   &isTall, &isStealable);
            subGroupId = GetSubGroupId(subGroupString);
            m_groups[groupId].AddSubGroup(subGroupId, minW, minD, maxW, maxD, onWindow, isTall, isStealable);
        }
        else if (strcmp(tag, "ITEM:") == 0)
        {
            char filename[64];
            int32 id;
            int32 statusMin, statusMax, maxAngle;
            sscanf(pLine, "%s %s %d %d %d %d", tag, filename, &id, &statusMin, &statusMax, &maxAngle);

            int32 modelIndex;
            if (CModelInfo::GetModelInfo(filename, &modelIndex))
            {
                m_groups[groupId].AddFurniture(subGroupId, modelIndex, id, statusMin, statusMax, maxAngle);
            }
            else
            {
                char txt[128];
                sprintf(txt, "Cannot find model %s", filename);
            }
        }
    }

    CFileMgr::CloseFile(fileId);
}

int32 FurnitureManager_c::GetGroupId(char *groupString)
{
    if (strcmp(groupString, "IT_SHOP") == 0)
    {
        return IT_SHOP;
    }

    if (strcmp(groupString, "IT_OFFICE") == 0)
    {
        return IT_OFFICE;
    }

    if (strcmp(groupString, "IT_LOUNGE") == 0)
    {
        return IT_LOUNGE;
    }

    if (strcmp(groupString, "IT_BEDROOM") == 0)
    {
        return IT_BEDROOM;
    }

    if (strcmp(groupString, "IT_KITCHEN") == 0)
    {
        return IT_KITCHEN;
    }

    if (strcmp(groupString, "IT_MISC") == 0)
    {
        return IT_MISC;
    }

    return -1;
}

int32 FurnitureManager_c::GetSubGroupId(char *subGroupString)
{
    if (strcmp(subGroupString, "SHOP_UNIT1_L") == 0)
    {
        return SHOP_UNIT1_L;
    }

    if (strcmp(subGroupString, "SHOP_UNIT1_R") == 0)
    {
        return SHOP_UNIT1_R;
    }

    if (strcmp(subGroupString, "SHOP_UNIT1_M") == 0)
    {
        return SHOP_UNIT1_M;
    }

    if (strcmp(subGroupString, "SHOP_UNIT2_L") == 0)
    {
        return SHOP_UNIT2_L;
    }

    if (strcmp(subGroupString, "SHOP_UNIT2_R") == 0)
    {
        return SHOP_UNIT2_R;
    }

    if (strcmp(subGroupString, "SHOP_UNIT2_M") == 0)
    {
        return SHOP_UNIT2_M;
    }

    if (strcmp(subGroupString, "SHOP_UNIT3_L") == 0)
    {
        return SHOP_UNIT3_L;
    }

    if (strcmp(subGroupString, "SHOP_UNIT3_R") == 0)
    {
        return SHOP_UNIT3_R;
    }

    if (strcmp(subGroupString, "SHOP_UNIT3_M") == 0)
    {
        return SHOP_UNIT3_M;
    }

    if (strcmp(subGroupString, "SHOP_UNIT4_L") == 0)
    {
        return SHOP_UNIT4_L;
    }

    if (strcmp(subGroupString, "SHOP_UNIT4_R") == 0)
    {
        return SHOP_UNIT4_R;
    }

    if (strcmp(subGroupString, "SHOP_UNIT4_M") == 0)
    {
        return SHOP_UNIT4_M;
    }

    if (strcmp(subGroupString, "SHOP_CHECKOUTS") == 0)
    {
        return SHOP_CHECKOUTS;
    }

    if (strcmp(subGroupString, "SHOP_BASKETS") == 0)
    {
        return SHOP_BASKETS;
    }

    if (strcmp(subGroupString, "SHOP_LIGHTS") == 0)
    {
        return SHOP_LIGHTS;
    }

    if (strcmp(subGroupString, "OFFICE_DESKS") == 0)
    {
        return OFFICE_DESKS;
    }

    if (strcmp(subGroupString, "OFFICE_CHAIRS") == 0)
    {
        return OFFICE_CHAIRS;
    }

    if (strcmp(subGroupString, "OFFICE_WATERCOOLERS") == 0)
    {
        return OFFICE_WATERCOOLERS;
    }

    if (strcmp(subGroupString, "OFFICE_FILINGCABS") == 0)
    {
        return OFFICE_FILINGCABS;
    }

    if (strcmp(subGroupString, "LOUNGE_SOFAS") == 0)
    {
        return LOUNGE_SOFAS;
    }

    if (strcmp(subGroupString, "LOUNGE_CHAIRS") == 0)
    {
        return LOUNGE_CHAIRS;
    }

    if (strcmp(subGroupString, "LOUNGE_TVSTANDS") == 0)
    {
        return LOUNGE_TVSTANDS;
    }

    if (strcmp(subGroupString, "LOUNGE_TVS") == 0)
    {
        return LOUNGE_TVS;
    }

    if (strcmp(subGroupString, "LOUNGE_TABLES") == 0)
    {
        return LOUNGE_TABLES;
    }

    if (strcmp(subGroupString, "LOUNGE_LAMPS") == 0)
    {
        return LOUNGE_LAMPS;
    }

    if (strcmp(subGroupString, "LOUNGE_HIFI_TABLES") == 0)
    {
        return LOUNGE_HIFI_TABLES;
    }

    if (strcmp(subGroupString, "LOUNGE_VIDEOS") == 0)
    {
        return LOUNGE_VIDEOS;
    }

    if (strcmp(subGroupString, "LOUNGE_HIFIS") == 0)
    {
        return LOUNGE_HIFIS;
    }

    if (strcmp(subGroupString, "LOUNGE_CONSOLES") == 0)
    {
        return LOUNGE_CONSOLES;
    }

    if (strcmp(subGroupString, "BEDROOM_BEDS") == 0)
    {
        return BEDROOM_BEDS;
    }

    if (strcmp(subGroupString, "BEDROOM_TABLES") == 0)
    {
        return BEDROOM_TABLES;
    }

    if (strcmp(subGroupString, "BEDROOM_DRAWERS") == 0)
    {
        return BEDROOM_DRAWERS;
    }

    if (strcmp(subGroupString, "BEDROOM_WARDROBES") == 0)
    {
        return BEDROOM_WARDROBES;
    }

    if (strcmp(subGroupString, "KITCHEN_UNIT_L") == 0)
    {
        return KITCHEN_UNIT_L;
    }

    if (strcmp(subGroupString, "KITCHEN_UNIT_M") == 0)
    {
        return KITCHEN_UNIT_M;
    }

    if (strcmp(subGroupString, "KITCHEN_UNIT_R") == 0)
    {
        return KITCHEN_UNIT_R;
    }

    if (strcmp(subGroupString, "KITCHEN_UNIT_SINKS") == 0)
    {
        return KITCHEN_UNIT_SINKS;
    }

    if (strcmp(subGroupString, "KITCHEN_UNIT_FRIDGES") == 0)
    {
        return KITCHEN_UNIT_FRIDGES;
    }

    if (strcmp(subGroupString, "KITCHEN_UNIT_OVENS") == 0)
    {
        return KITCHEN_UNIT_OVENS;
    }

    if (strcmp(subGroupString, "KITCHEN_UNIT_WASHERS") == 0)
    {
        return KITCHEN_UNIT_WASHERS;
    }

    if (strcmp(subGroupString, "KITCHEN_UNIT_CORNERS") == 0)
    {
        return KITCHEN_UNIT_CORNERS;
    }

    if (strcmp(subGroupString, "KITCHEN_MICROWAVES") == 0)
    {
        return KITCHEN_MICROWAVES;
    }

    if (strcmp(subGroupString, "KITCHEN_TOASTERS") == 0)
    {
        return KITCHEN_TOASTERS;
    }

    if (strcmp(subGroupString, "KITCHEN_TVS") == 0)
    {
        return KITCHEN_TVS;
    }

    if (strcmp(subGroupString, "MISC_PLANTS") == 0)
    {
        return MISC_PLANTS;
    }

    if (strcmp(subGroupString, "MISC_LIGHTS") == 0)
    {
        return MISC_LIGHTS;
    }

    if (strcmp(subGroupString, "MISC_RUGS") == 0)
    {
        return MISC_RUGS;
    }

    if (strcmp(subGroupString, "MISC_PLATES") == 0)
    {
        return MISC_PLATES;
    }

    if (strcmp(subGroupString, "MISC_FOOD") == 0)
    {
        return MISC_FOOD;
    }

    if (strcmp(subGroupString, "MISC_MAGAZINES") == 0)
    {
        return MISC_MAGAZINES;
    }

    if (strcmp(subGroupString, "MISC_CLOTHES") == 0)
    {
        return MISC_CLOTHES;
    }

    return -1;
}

bool8 FurnitureGroup_c::AddFurniture(int32 subGroupId, uint16 modelIndex, int16 refId, uint8 minRating, uint8 maxRating,
                                     uint8 maxAngle)
{
    FurnitureSubGroup_c *pSubGroup = (FurnitureSubGroup_c *)m_subGroupList.GetHead();

    while (pSubGroup)
    {
        if (pSubGroup->m_id == subGroupId)
        {
            pSubGroup->AddFurniture(modelIndex, refId, minRating, maxRating, maxAngle);
        }

        pSubGroup = (FurnitureSubGroup_c *)m_subGroupList.GetNext(pSubGroup);
    }

    return true;
}

bool8 FurnitureSubGroup_c::AddFurniture(uint16 modelIndex, int16 refId, uint8 minRating, uint8 maxRating,
                                        uint8 maxAngle)
{
#ifdef SAMP_BUILD
    CBaseModelInfo *pMi = CModelInfo::GetModelInfo(modelIndex);
    if (!pMi || !pMi->HasColModel())
        return false;
#endif
    if (g_currFurnitureId < 256)
    {
        Furniture_c *pFurn = &g_furnitureStore[g_currFurnitureId++];

        pFurn->m_modelIndex = modelIndex;
        pFurn->m_refId = refId;

        if (m_isStealable)
        {
            CColModel &colModel = CModelInfo::GetColModel(modelIndex);
            CVector bbMin = colModel.GetBoundBoxMin();
            CVector bbMax = colModel.GetBoundBoxMax();

            float objWidthF = bbMax.x - bbMin.x;
            float objDepthF = bbMax.y - bbMin.y;

            Int32 castWidthF = (Int32)objWidthF;
            if (objWidthF - castWidthF >= 0.02f)
                pFurn->m_width = castWidthF + 1;
            else
                pFurn->m_width = castWidthF;

            Int32 castDepthF = (Int32)objDepthF;
            if (objDepthF - castDepthF >= 0.02f)
                pFurn->m_depth = castDepthF + 1;
            else
                pFurn->m_depth = castDepthF;
        }
        else
        {
            CColModel &colModel = CModelInfo::GetColModel(modelIndex);
            CVector bbMin = colModel.GetBoundBoxMin();
            CVector bbMax = colModel.GetBoundBoxMax();

            float objWidthF = bbMax.x + 0.5f;
            float objDepthF = bbMax.y + 0.5f;

            Int32 castWidthF = (Int32)objWidthF;
            if (objWidthF - castWidthF >= 0.02f)
                pFurn->m_width = castWidthF + 1;
            else
                pFurn->m_width = castWidthF;

            Int32 castDepthF = (Int32)objDepthF;
            if (objDepthF - castDepthF >= 0.02f)
                pFurn->m_depth = castDepthF + 1;
            else
                pFurn->m_depth = castDepthF;
        }

        pFurn->m_ratingMin = minRating;
        pFurn->m_ratingMax = maxRating;
        pFurn->m_maxAngle = maxAngle;

        pFurn->m_onWindowTile = m_onWindowTile;
        pFurn->m_isTall = m_isTall;

        pFurn->m_isStealable = m_isStealable;

        m_furnitureList.AddItem(pFurn);

        return true;
    }

    return false;
}
