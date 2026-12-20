// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Effects/fxList.h"
#include "../Maths/Vector.h"

class CEntity;
class CPlantLocTri;

class EntityItem_c : public ListItem_c
{
public:
    CEntity *pData;
    CPlantLocTri *pLocTri;
    bool8 m_allocatedMatrix;
};

class ProcSurfaceInfo_c
{
    uint8 m_surfaceId;
    int32 m_modelIndex;
    float m_spacing;
    float m_density;
    float m_minDistSq;
    float m_minRot;
    float m_maxRot;
    float m_minScale;
    float m_maxScale;
    float m_minScaleZ;
    float m_maxScaleZ;
    float m_zOffMin;
    float m_zOffMax;
    bool8 m_alignObj;
    float m_useGrid;
    List_c m_entityList;
public:
    ProcSurfaceInfo_c();
    ~ProcSurfaceInfo_c();
    bool8 Init(char *surfaceName, char *objName, float spacing, float minDist, int32 minRot, int32 maxRot,
               float minScale, float maxScale, float minScaleZ, float maxScaleZ, float zOffMin, float zOffMax,
               bool8 alignObj, bool8 useGrid);
    void Exit();
    EntityItem_c *AddObject(CVector pos, CVector normal, uint8 lighting);
    int32 AddObjects(CPlantLocTri *pLocTri);
private:
    bool8 IsPtInTriangle2D(float x, float y, CVector v1, CVector v2, CVector v3, CVector normal, float *z);

    // ProcObjectMan_c reads the surface id and the entity list (friends aren't in the DWARF)
    friend class ProcObjectMan_c;
};

class ProcObjectMan_c
{
public:
    int32 m_numAllocatedMatrices;
private:
    int32 m_numProcSurfaceInfos;
    ProcSurfaceInfo_c m_procSurfaceInfos[128];
    EntityItem_c m_entityItems[512];
    List_c m_entityPool;
public:
    ProcObjectMan_c();
    ~ProcObjectMan_c();
    bool8 Init();
    void Exit();
    void Update();
    bool8 ProcessTriangleAdded(CPlantLocTri *pLocTri);
    void ProcessTriangleRemoved(CPlantLocTri *pLocTri);
    EntityItem_c *GetEntityFromPool();
    void ReturnEntityToPool(EntityItem_c *objItem);
private:
    void LoadDataFile();
};

// Defined in ProcObjects.cpp; that this header declares it is unconfirmed
extern ProcObjectMan_c g_procObjMan;
