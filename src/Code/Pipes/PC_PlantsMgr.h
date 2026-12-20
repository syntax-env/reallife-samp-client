// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Renderer/color.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"
#include "../../RWMBR/SDK/world/baclump.h"

// the triangle skip mask that processes every triangle (else only those whose index & 7 equals the mask) (name ours,
// not the original's (unconfirmed))
#define PLANTMGR_PROCESS_ALL_TRIS 0xFAFAFAFA

class CAtomicModelInfo;
class CEntity;
class CPlantLocTri;

struct PPTriPlant
{
    CVector V1;
    CVector V2;
    CVector V3;
    CVector center;
    uint16 model_id;
    uint16 num_plants;
    RwV2d scale;
    RwTexture *texture_ptr;
    RwRGBA color;
    uint8 intensity;
    uint8 intensity_var;
    float seed;
    float scale_var_xy;
    float scale_var_z;
    float wind_bend_scale;
    float wind_bend_var;
};

class CPlantColEntEntry
{
public:
    CEntity *m_pEntity;
    CPlantLocTri **m_LocTriArray;
    uint16 m_nNumTris;
private:
    CPlantColEntEntry *m_pNextEntry;
    CPlantColEntEntry *m_pPrevEntry;
public:
    CPlantColEntEntry() {}
    ~CPlantColEntEntry() {}
    CPlantColEntEntry *AddEntry(CEntity *pEntity);
    void ReleaseEntry();

    friend class CPlantMgr;
};

class CPlantLocTri
{
public:
    CVector m_V1;
    CVector m_V2;
    CVector m_V3;
    CVector m_Center;
    float m_SphereRadius;
    float m_Seed[3];
    uint16 m_nMaxNumPlants[3];
    uint8 m_nSurfaceType;
    uint8 m_nLighting;
    bool8 m_createsPlants : 1;
    bool8 m_createsObjects : 1;
    bool8 m_createdObjects : 1;
    uint8 m_pad : 5;
private:
    CPlantLocTri *m_pNextTri;
    CPlantLocTri *m_pPrevTri;
public:
    CPlantLocTri() {}
    ~CPlantLocTri() {}
    CPlantLocTri *Add(const RwV3d &v1, const RwV3d &v2, const RwV3d &v3, uint8 nSurfaceType, uint8 nLighting,
                      bool8 createsPlants, bool8 createsObjects);
    void Release();

    friend class CPlantMgr;
};

class CPlantMgr
{
    static CPlantColEntEntry *m_UnusedColEntListHead;
    static CPlantColEntEntry *m_CloseColEntListHead;
    static CPlantColEntEntry m_ColEntCacheTab[40];
    static CPlantLocTri *m_UnusedLocTriListHead;
    static CPlantLocTri *m_CloseLocTriListHead[4];
    static CPlantLocTri m_LocTrisTab[256];
    static uint16 m_scanCode;
    static CRGBA m_AmbientColor;
public:
    static RwTexture *PC_PlantTextureTab0[4];
    static RwTexture *PC_PlantTextureTab1[4];
    static RwTexture *PC_PlantTextureTab2[4];
    static RwTexture *PC_PlantTextureTab3[4];
    static RwTexture **PC_PlantSlotTextureTab[4];
    static RpAtomic *PC_PlantModelsTab0[4];
    static RpAtomic *PC_PlantModelsTab1[4];
    static RpAtomic *PC_PlantModelsTab2[4];
    static RpAtomic *PC_PlantModelsTab3[4];
    static RpAtomic **PC_PlantModelSlotTab[4];
    CPlantMgr();
    ~CPlantMgr();
    static bool8 Initialise();
    static void Shutdown();
    static bool8 ReloadConfig();
    static bool8 Update(const CVector &cameraPos);
    static bool8 PreUpdateOnceForNewCameraPos(const CVector &newCameraPos);
    static void Render();
    static void UpdateAmbientColor();
private:
    static float CalculateWindBending();
public:
    static bool8 SetPlantFriendlyFlagInAtomicMI(CAtomicModelInfo *pModelInfo);
private:
    static bool8 _ColEntityCache_Update(const CVector &camPos, bool8 bQuickUpdate);
    static CPlantColEntEntry *_ColEntityCache_FindInCache(CEntity *pEntity);
    static CPlantColEntEntry *_ColEntityCache_Add(CEntity *pEntity, bool8 bCheckCacheFirst);
    static void _ColEntityCache_Remove(CEntity *pEntity);
    static bool8 _UpdateLocTris(const CVector &camPos, int32 iTriProcessSkipMask);
    static bool8 _ProcessEntryCollisionDataSections(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                    int32 iTriProcessSkipMask);
    static void _ProcessEntryCollisionDataSections_AddLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                              int32 iTriProcessSkipMask, int32 colStartIndex,
                                                              int32 colEndIndex);
    static void _ProcessEntryCollisionDataSections_RemoveLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                                 int32 iTriProcessSkipMask, int32 colStartIndex,
                                                                 int32 colEndIndex);
    static bool8 DbgRenderLocTris();
    static bool8 DbgRenderCachedEntities(uint32 *pCountAll);
    static bool8 DbgCountLocTrisAndPlants(uint32 groupID, uint32 *pCountLocTris, uint32 *pCountPlants);
    static bool8 DbgCountCachedEntities(uint32 *pCountAll);
    static CPlantColEntEntry *MoveColEntToList(CPlantColEntEntry **ppCurrentList, CPlantColEntEntry **ppNewList,
                                               CPlantColEntEntry *pEntry);
    static CPlantLocTri *MoveLocTriToList(CPlantLocTri **ppCurrentList, CPlantLocTri **ppNewList, CPlantLocTri *pTri);
    // The inline bodies aren't in the DWARF; from their uses (PC_PlantsMgr.cpp)
    static void AdvanceCurrentScanCode() { m_scanCode++; }
    static uint16 GetCurrentScanCode() { return m_scanCode; }

    friend class CPlantColEntEntry;
    friend class CPlantLocTri;
};
