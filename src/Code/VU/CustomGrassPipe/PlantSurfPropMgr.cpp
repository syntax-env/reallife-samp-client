#include "PlantSurfPropMgr.h"

CPlantSurfProp *CPlantSurfPropMgr::m_SurfPropPtrTab[PLANTSURFPROP_NUM_SURFACE_TYPES];
CPlantSurfProp CPlantSurfPropMgr::m_SurfPropTab[PLANTSURFPROP_MAX_PROPS] = {};
uint32 CPlantSurfPropMgr::m_countSurfPropsAllocated;

CPlantSurfPropMgr::CPlantSurfPropMgr()
{
}

CPlantSurfPropMgr::~CPlantSurfPropMgr()
{
}

void CPlantSurfPropMgr::Shutdown()
{
}

CPlantSurfProp *CPlantSurfPropMgr::GetSurfProperties(uint16 nSurfaceType)
{
    if (nSurfaceType < PLANTSURFPROP_NUM_SURFACE_TYPES)
        return m_SurfPropPtrTab[nSurfaceType];

    return NULL;
}
