#include "PC_PlantsMgr.h"
#include "PC_GrassRenderer.h"
#include "../Renderer/color.h"
#include "../VU/CustomGrassPipe/PlantSurfPropMgr.h"

bool8 CPlantMgr::Initialise()
{
    ReloadConfig();

    return true;
}

bool8 CPlantMgr::ReloadConfig()
{
    CPlantSurfPropMgr::Initialise();

    for (int32 i = 0; i < 4; i++)
        m_CloseLocTriListHead[i] = NULL;

    m_UnusedLocTriListHead = &m_LocTrisTab[0];

    for (int32 i = 0; i < 256; i++)
    {
        CPlantLocTri *pLocTri = &m_LocTrisTab[i];

        pLocTri->m_V1.x = pLocTri->m_V1.y = pLocTri->m_V1.z = 0.0f;
        pLocTri->m_V2.x = pLocTri->m_V2.y = pLocTri->m_V2.z = 0.0f;
        pLocTri->m_V3.x = pLocTri->m_V3.y = pLocTri->m_V3.z = 0.0f;
        pLocTri->m_Center.x = pLocTri->m_Center.y = pLocTri->m_Center.z = 0.0f;

        pLocTri->m_nSurfaceType = 0;
        for (int32 n = 0; n < 3; n++)
            pLocTri->m_nMaxNumPlants[n] = 0;

        if (i == 0)
            m_LocTrisTab[i].m_pPrevTri = NULL;
        else
            m_LocTrisTab[i].m_pPrevTri = &m_LocTrisTab[i - 1];

        if (i == 255)
            m_LocTrisTab[i].m_pNextTri = NULL;
        else
            m_LocTrisTab[i].m_pNextTri = &m_LocTrisTab[i + 1];
    }

    m_CloseColEntListHead = NULL;
    m_UnusedColEntListHead = &m_ColEntCacheTab[0];

    for (int32 i = 0; i < 40; i++)
    {
        CPlantColEntEntry *pEntry = &m_ColEntCacheTab[i];

        pEntry->m_pEntity = NULL;
        pEntry->m_LocTriArray = NULL;
        pEntry->m_nNumTris = 0;

        if (i == 0)
            m_ColEntCacheTab[i].m_pPrevEntry = NULL;
        else
            m_ColEntCacheTab[i].m_pPrevEntry = &m_ColEntCacheTab[i - 1];

        if (i == 39)
            m_ColEntCacheTab[i].m_pNextEntry = NULL;
        else
            m_ColEntCacheTab[i].m_pNextEntry = &m_ColEntCacheTab[i + 1];
    }

    return true;
}

bool8 CPlantSurfPropMgr::Initialise()
{
    AllocSurfProperties(0, true);

    for (int32 i = 0; i < PLANTSURFPROP_NUM_SURFACE_TYPES; i++)
        m_SurfPropPtrTab[i] = NULL;

    for (int32 i = 0; i < PLANTSURFPROP_MAX_PROPS; i++)
    {
        CPlantSurfProp *pSurfProp = &m_SurfPropTab[i];

        pSurfProp->m_nPlantSlotID = 0;

        for (int32 n = 0; n < 3; n++)
        {
            pSurfProp->m_PlantData[n].m_nModelID = 0xFFFF;

            pSurfProp->m_PlantData[n].m_nTextureID = 0;
            pSurfProp->m_PlantData[n].m_rgbaColor = CRGBA(255, 255, 255, 255);

            pSurfProp->m_PlantData[n].m_nIntensity = 255;
            pSurfProp->m_PlantData[n].m_nIntensityVar = 0;

            pSurfProp->m_PlantData[n].m_fScaleXY = 1.0f;
            pSurfProp->m_PlantData[n].m_fScaleZ = 1.0f;

            pSurfProp->m_PlantData[n].m_fScaleVarXY = 0.0f;
            pSurfProp->m_PlantData[n].m_fScaleVarZ = 0.0f;
            pSurfProp->m_PlantData[n].m_fDensity = 0.0f;
            pSurfProp->m_PlantData[n].m_fWindBendScale = 0.0f;
            pSurfProp->m_PlantData[n].m_fWindBendVar = 0.0f;
        }
    }

    return true;
}

CPlantSurfProp *CPlantSurfPropMgr::AllocSurfProperties(uint16 nSurfaceType, bool8 restartAlloc)
{
    if (restartAlloc)
    {
        m_countSurfPropsAllocated = 0;
        return NULL;
    }

    if (m_countSurfPropsAllocated >= PLANTSURFPROP_MAX_PROPS)
    {
        return NULL;
    }

    CPlantSurfProp *pSurfProp = &m_SurfPropTab[m_countSurfPropsAllocated];
    m_countSurfPropsAllocated++;

    m_SurfPropPtrTab[nSurfaceType] = pSurfProp;

    return pSurfProp;
}

bool8 CPlantSurfPropMgr::LoadPlantsDat(const char *pFilename)
{
    return true;
}

bool CGrassRenderer::Initialise()
{
    return true;
}
