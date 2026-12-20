#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "PC_PlantsMgr.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/world/baclump.h"

class CGrassRenderer
{
    static CVector m_vecCameraPos;
    static float m_closeDist;
    static float m_farDist;
    static float m_windBending;

public:
    CGrassRenderer();
    ~CGrassRenderer();
    static bool Initialise();
    static void Shutdown();
    static void AddTriPlant(PPTriPlant *pSrcPlant, uint32 ePlantModelSet);
    static void FlushTriPlantBuffer();
    static RwBool DrawTriPlants(PPTriPlant *triPlants, RwInt32 numTriPlants, RpAtomic **plantModelsTab, RwMatrix *pLTM);

private:
    static void GenPointInTriangle(CVector *pRes, const CVector *V1, const CVector *V2, const CVector *V3, float s,
                                   float t);

public:
    static bool8 SetPlantModelsTab(uint32 index, RpAtomic **plantModels);
    static RpAtomic **GetPlantModelsTab(uint32 index);
    static void SetGlobalCameraPos(const CVector &camPos);
    static void SetCloseFarAlphaDist(float closeDist, float farDist);
    static void SetGlobalWindBending(float bending);
    static void SetCurrentScanCode(uint16 currScanCode);
};

// The plant model sets (CPPTriPlantBuffer's m_pPlantModelsTab), from the DWARF (an anonymous enum)
enum
{
    PPPLANTBUF_MODEL_SET0,
    PPPLANTBUF_MODEL_SET1,
    PPPLANTBUF_MODEL_SET2,
    PPPLANTBUF_MODEL_SET3,
};

// the plants CPPTriPlantBuffer holds before it draws them (name ours, not the original's (unconfirmed))
#define PPTRIPLANT_BUFFER_SIZE 32

class CPPTriPlantBuffer
{
    int32 m_currentIndex;
    PPTriPlant m_Buffer[PPTRIPLANT_BUFFER_SIZE];
    int32 m_plantModelsSet;
    RpAtomic **m_pPlantModelsTab[4];

public:
    CPPTriPlantBuffer();
    ~CPPTriPlantBuffer();
    void Flush();
    PPTriPlant *GetPPTriPlantPtr(int32 amountToAdd);
    void ChangeCurrentPlantModelsSet(int32 newSet);
    void IncreaseBufferIndex(int32 pipeMode, int32 amount);
    void SetPlantModelsSet(int32 set) { m_plantModelsSet = set; }
    int32 GetPlantModelsSet() { return m_plantModelsSet; }
    bool8 SetPlantModelsTab(uint32 index, RpAtomic **pPlantModels);
    RpAtomic **GetPlantModelsTab(uint32 index);
};

inline void CGrassRenderer::GenPointInTriangle(CVector *pRes, const CVector *V1, const CVector *V2, const CVector *V3,
                                               float s, float t)
{
    if (s + t > 1.0f)
    {
        s = 1.0f - s;
        t = 1.0f - t;
    }

    const float a = 1.0f - s - t;
    const float b = s;
    const float c = t;

    pRes->x = a * V1->x + b * V2->x + c * V3->x;
    pRes->y = a * V1->y + b * V2->y + c * V3->y;
    pRes->z = a * V1->z + b * V2->z + c * V3->z;
}
