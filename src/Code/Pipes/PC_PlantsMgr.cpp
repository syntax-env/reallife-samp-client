#include "PC_PlantsMgr.h"
#include "PC_GrassRenderer.h"
#include "../Collision/ColBox.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Core/Entity.h"
#include "../Core/General.h"
#include "../Core/Placeable.h"
#include "../Core/PtrList.h"
#include "../Core/Sector.h"
#include "../Core/SurfaceTable.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/ProcObjects.h"
#include "../Renderer/weather.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../VU/CustomGrassPipe/PlantSurfPropMgr.h"

// names ours, not the original's (unconfirmed)
#define PLANTS_MAX_DIST 340.0f  // the entities whose plants are kept, around the camera
#define PLANTS_NEAR_DIST 100.0f  // the triangles that get plants, around the camera

// Defined in Entity.cpp; which header declares it isn't in the DWARF
extern float WindTabel[16];

uint16 CPlantMgr::m_scanCode;
CRGBA CPlantMgr::m_AmbientColor(255, 255, 255, 255);
CPlantLocTri *CPlantMgr::m_UnusedLocTriListHead;
CPlantLocTri *CPlantMgr::m_CloseLocTriListHead[4];
CPlantLocTri CPlantMgr::m_LocTrisTab[256];
CPlantColEntEntry *CPlantMgr::m_UnusedColEntListHead;
CPlantColEntEntry *CPlantMgr::m_CloseColEntListHead;
CPlantColEntEntry CPlantMgr::m_ColEntCacheTab[40];
RwTexture *CPlantMgr::PC_PlantTextureTab0[4];
RwTexture *CPlantMgr::PC_PlantTextureTab1[4];
RwTexture *CPlantMgr::PC_PlantTextureTab2[4];
RwTexture *CPlantMgr::PC_PlantTextureTab3[4];
RwTexture **CPlantMgr::PC_PlantSlotTextureTab[4];
RpAtomic *CPlantMgr::PC_PlantModelsTab0[4];
RpAtomic *CPlantMgr::PC_PlantModelsTab1[4];
RpAtomic *CPlantMgr::PC_PlantModelsTab2[4];
RpAtomic *CPlantMgr::PC_PlantModelsTab3[4];
RpAtomic **CPlantMgr::PC_PlantModelSlotTab[4];

#define SAFE_DESTROY_ATOMIC(a) \
    if (a) \
    { \
        RwFrame *f = RpAtomicGetFrame(a); \
        if (f) \
        { \
            RpAtomicSetFrame(a, NULL); \
            RwFrameDestroy(f); \
        } \
        RpAtomicDestroy(a); \
        a = NULL; \
    }

#define SAFE_DESTROY_TEXTURE(t) \
    if (t) \
    { \
        RwTextureDestroy(t); \
        t = NULL; \
    }

CPlantMgr::CPlantMgr()
{
}

CPlantMgr::~CPlantMgr()
{
}

void CPlantMgr::Shutdown()
{
    UInt32 grassTxdId;

    {
        CPlantColEntEntry *pEntry = m_CloseColEntListHead;
        while (pEntry)
        {
            CPlantColEntEntry *pNextEntry = pEntry->m_pNextEntry;
            pEntry->ReleaseEntry();
            pEntry = pNextEntry;
        }
    }

    for (int32 i = 0; i < 4; i++)
    {
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab0[i]);
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab1[i]);
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab2[i]);
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab3[i]);
    }

    for (int32 i = 0; i < 4; i++)
    {
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab0[i]);
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab1[i]);
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab2[i]);
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab3[i]);
    }

    grassTxdId = CTxdStore::FindTxdSlot("grass_pc");
    if (grassTxdId != -1)
        CTxdStore::RemoveTxdSlot(grassTxdId);
}

bool8 CPlantMgr::PreUpdateOnceForNewCameraPos(const CVector &newCameraPos)
{
    float bending;

    AdvanceCurrentScanCode();
    CGrassRenderer::SetCurrentScanCode(GetCurrentScanCode());

    CGrassRenderer::SetGlobalCameraPos(newCameraPos);

    UpdateAmbientColor();

    bending = CalculateWindBending();
    CGrassRenderer::SetGlobalWindBending(bending);

    _ColEntityCache_Update(newCameraPos, false);

    _UpdateLocTris(newCameraPos, PLANTMGR_PROCESS_ALL_TRIS);

    return true;
}

bool8 CPlantMgr::Update(const CVector &cameraPos)
{
    static uint8 nUpdateEntCache = 0;
    static uint8 nLocTriSkipCounter = 0;
    float bending;

    AdvanceCurrentScanCode();
    CGrassRenderer::SetCurrentScanCode(GetCurrentScanCode());

    CGrassRenderer::SetGlobalCameraPos(cameraPos);

    UpdateAmbientColor();

    bending = CalculateWindBending();
    CGrassRenderer::SetGlobalWindBending(bending);

    // the entity cache is rebuilt every 32nd update, and an eighth of the triangles is processed each time
    if (!(++nUpdateEntCache & 31))
        _ColEntityCache_Update(cameraPos, false);
    else
        _ColEntityCache_Update(cameraPos, true);
    const int32 iTriProcessSkipMask = nLocTriSkipCounter++ & 7;
    _UpdateLocTris(cameraPos, iTriProcessSkipMask);

    return true;
}

void CPlantMgr::UpdateAmbientColor()
{
    CVector vecAmbientColor;

    vecAmbientColor.x = CTimeCycle::GetAmbientRed();
    vecAmbientColor.y = CTimeCycle::GetAmbientGreen();
    vecAmbientColor.z = CTimeCycle::GetAmbientBlue();
    vecAmbientColor *= 2.5f;

    uint16 ambientColorRed = (uint16)(vecAmbientColor.x * 255.0f) + 64;
    uint16 ambientColorGreen = (uint16)(vecAmbientColor.y * 255.0f) + 64;
    uint16 ambientColorBlue = (uint16)(vecAmbientColor.z * 255.0f) + 64;

    if (ambientColorRed > 255)
        ambientColorRed = 255;
    if (ambientColorGreen > 255)
        ambientColorGreen = 255;
    if (ambientColorBlue > 255)
        ambientColorBlue = 255;

    m_AmbientColor.red = ambientColorRed;
    m_AmbientColor.green = ambientColorGreen;
    m_AmbientColor.blue = ambientColorBlue;
}

float CPlantMgr::CalculateWindBending()
{
    static uint32 RandomSeed = CGeneral::GetRandomNumber();
    float bending;

    if (CWeather::Wind < 0.5f)
    {
        if (CWeather::Wind < 0.2f)
            bending = 0.005f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 4095) * (6.28f / 4096.0f));
        else
            bending = 0.008f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 4095) * (6.28f / 4096.0f));
    }
    else
    {
        uint32 TabelEntry65536 = ((CTimer::GetTimeInMilliseconds() * 8 + RandomSeed) & 0xFFFF);
        uint32 TabelEntry16 = TabelEntry65536 >> 12;
        float Inter = (TabelEntry65536 & 4095) / 4096.0f;
        float WindValue = 1.0f + (1.0f - Inter) * WindTabel[TabelEntry16] + Inter * WindTabel[(TabelEntry16 + 1) & 15];
        bending = WindValue * 0.015f * CWeather::Wind;
    }

    return bending;
}

void CPlantMgr::Render()
{
}

static float _CalcDistanceSqrToEntity(CEntity *pEntity, const CVector &pos)
{
    CColModel *pColModel = &pEntity->GetColModel();
    CVector vecSphereCenter;

    pEntity->TransformIntoWorldSpace(vecSphereCenter, pColModel->GetBoundOffset());

    CVector distVec = pos - vecSphereCenter;

    const float colRadius = pColModel->GetBoundRadius();
    float colDist = distVec.Magnitude();

    if (colDist > colRadius)
        colDist -= colRadius;

    const float colDistSqr = colDist * colDist;

    return colDistSqr;
}

bool8 CPlantMgr::_ColEntityCache_Update(const CVector &camPos, bool8 bQuickUpdate)
{
    if (bQuickUpdate)
    {
        CPlantColEntEntry *pEntry = m_CloseColEntListHead;
        while (pEntry)
        {
            CPlantColEntEntry *pNextEntry = pEntry->m_pNextEntry;
            if (!pEntry->m_pEntity)
                pEntry->ReleaseEntry();
            pEntry = pNextEntry;
        }
        return true;
    }

    {
        CPlantColEntEntry *pEntry = m_CloseColEntListHead;
        while (pEntry)
        {
            CPlantColEntEntry *pNextEntry = pEntry->m_pNextEntry;
            if (pEntry->m_pEntity)
            {
                const float distSqr = _CalcDistanceSqrToEntity(pEntry->m_pEntity, camPos);
                if (distSqr > PLANTS_MAX_DIST * PLANTS_MAX_DIST || !pEntry->m_pEntity->IsInCurrentArea())
                    pEntry->ReleaseEntry();
            }
            else
            {
                pEntry->ReleaseEntry();
            }
            pEntry = pNextEntry;
        }
    }

    if (!m_UnusedColEntListHead)
        return true;

    {
        const CVector vecCentre = camPos;
        const float Left = vecCentre.x - PLANTS_MAX_DIST;
        const float Bottom = vecCentre.y - PLANTS_MAX_DIST;
        const float Right = vecCentre.x + PLANTS_MAX_DIST;
        const float Top = vecCentre.y + PLANTS_MAX_DIST;

        const int32 nLeft = MAX((int32)CMaths::Floor(Left / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
        const int32 nBottom = MAX((int32)CMaths::Floor(Bottom / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
        const int32 nRight =
            MIN((int32)CMaths::Floor(Right / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
        const int32 nTop = MIN((int32)CMaths::Floor(Top / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

        CWorld::AdvanceCurrentScanCode();

        for (int32 Y = nBottom; Y <= nTop; Y++)
        {
            for (int32 X = nLeft; X <= nRight; X++)
            {
                CSector &Sector = CWorld::GetSector(X, Y);
                CPtrList &List = Sector.GetOverlapBuildingPtrList();
                CPtrNode *pNode = List.GetHeadPtr();

                while (pNode)
                {
                    CEntity *pEntity = (CEntity *)pNode->GetPtr();
                    pNode = pNode->GetNextPtr();

                    if (pEntity->m_nFlags.bIsProcObject)
                        continue;

                    if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                        continue;
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                    if (!pEntity->IsInCurrentArea())
                        continue;

                    CBaseModelInfo *pBaseModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                    CAtomicModelInfo *pAtomicModelInfo =
                        pBaseModelInfo->GetModelType() == MI_TYPE_ATOMIC ? (CAtomicModelInfo *)pBaseModelInfo : NULL;

                    if (pAtomicModelInfo && pAtomicModelInfo->GetIsPlantFriendly())
                    {
                        CPlantColEntEntry *pEntry = _ColEntityCache_FindInCache(pEntity);
                        if (!pEntry)
                        {
                            const float distSqr = _CalcDistanceSqrToEntity(pEntity, camPos);
                            if (distSqr <= PLANTS_MAX_DIST * PLANTS_MAX_DIST)
                            {
                                _ColEntityCache_Add(pEntity, false);
                                if (!m_UnusedColEntListHead)
                                    return false;
                            }
                        }
                    }
                }
            }
        }
    }

    return true;
}

CPlantColEntEntry *CPlantMgr::_ColEntityCache_FindInCache(CEntity *pEntity)
{
    for (CPlantColEntEntry *pEntry = m_CloseColEntListHead; pEntry; pEntry = pEntry->m_pNextEntry)
    {
        if (pEntry->m_pEntity == pEntity)
            return pEntry;
    }

    return NULL;
}

CPlantColEntEntry *CPlantMgr::_ColEntityCache_Add(CEntity *pEntity, bool8 bCheckCacheFirst)
{
    CPlantColEntEntry *pEntry;

    if (bCheckCacheFirst)
    {
        pEntry = _ColEntityCache_FindInCache(pEntity);
        if (pEntry)
            return pEntry;
    }

    pEntry = m_UnusedColEntListHead;
    if (pEntry)
    {
        if (pEntry->AddEntry(pEntity))
            return pEntry;
    }

    return NULL;
}

void CPlantMgr::_ColEntityCache_Remove(CEntity *pEntity)
{
    CPlantColEntEntry *pEntry = _ColEntityCache_FindInCache(pEntity);
    if (pEntry)
        pEntry->ReleaseEntry();
}

bool8 CPlantMgr::_ProcessEntryCollisionDataSections(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                    int32 iTriProcessSkipMask)
{
    CEntity *pEntity = pEntry->m_pEntity;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (!pColData)
        return false;

    if (pColData->m_nNoOfTriangles != pEntry->m_nNumTris)
        return false;

    const int32 numEntryColTris = pColData->m_nNoOfTriangles;

    _ProcessEntryCollisionDataSections_RemoveLocTris(pEntry, camPos, iTriProcessSkipMask, 0, numEntryColTris - 1);

    if (pColData->m_useColModelSections)
    {
        const int32 numSections = pColData->GetNoOfColModelSections();
        for (int32 i = 0; i < numSections; i++)
        {
            const CColModelSection &section = pColData->GetColModelSection(i);
            CVector bb[2] = {section.bb.m_vecMin, section.bb.m_vecMax};
            CVector tBB[2];

            TransformPoints(tBB, 2, pEntity->GetMatrix(), bb);

            CSphere rangeCamSphere;
            CBox sectionBBox;
            sectionBBox.Set(tBB[0], tBB[1]);
            sectionBBox.Recalc();
            rangeCamSphere.Set(PLANTS_NEAR_DIST, camPos);

            if (CCollision::TestSphereBox(rangeCamSphere, sectionBBox) == true)
                _ProcessEntryCollisionDataSections_AddLocTris(pEntry, camPos, iTriProcessSkipMask, section.startIndex,
                                                              section.endIndex);
        }
    }
    else
    {
        _ProcessEntryCollisionDataSections_AddLocTris(pEntry, camPos, iTriProcessSkipMask, 0, numEntryColTris - 1);
    }

    return true;
}

void CPlantMgr::_ProcessEntryCollisionDataSections_RemoveLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                                 int32 iTriProcessSkipMask, int32 colStartIndex,
                                                                 int32 colEndIndex)
{
    CEntity *pEntity = pEntry->m_pEntity;
    CColModel *pColModel = &pEntity->GetColModel();

    for (int32 i = colStartIndex; i <= colEndIndex; i++)
    {
        {
            CPlantLocTri *pLocTri = pEntry->m_LocTriArray[i];
            if (pLocTri && pLocTri->m_createsObjects && !pLocTri->m_createdObjects)
            {
                if (g_procObjMan.ProcessTriangleAdded(pLocTri))
                    pLocTri->m_createdObjects = true;
            }
        }

        if (iTriProcessSkipMask != PLANTMGR_PROCESS_ALL_TRIS)
        {
            if ((i & 7) != iTriProcessSkipMask)
                continue;
        }

        CPlantLocTri *pLocTri = pEntry->m_LocTriArray[i];
        if (pLocTri)
        {
            const CVector colDistV1 = camPos - pLocTri->m_V1;
            const CVector colDistV2 = camPos - pLocTri->m_V2;
            const CVector colDistV3 = camPos - pLocTri->m_V3;
            const CVector colDistV4 = camPos - pLocTri->m_Center;

            const float colDistSqr1 = colDistV1.MagnitudeSqr();
            const float colDistSqr2 = colDistV2.MagnitudeSqr();
            const float colDistSqr3 = colDistV3.MagnitudeSqr();
            const float colDistSqr4 = colDistV4.MagnitudeSqr();

            const CVector colDistMV12 = (colDistV1 + colDistV2) * 0.5f;
            const CVector colDistMV23 = (colDistV2 + colDistV3) * 0.5f;
            const CVector colDistMV31 = (colDistV3 + colDistV1) * 0.5f;

            const float colDistSqr5 = colDistMV12.MagnitudeSqr();
            const float colDistSqr6 = colDistMV23.MagnitudeSqr();
            const float colDistSqr7 = colDistMV31.MagnitudeSqr();

            if (colDistSqr1 >= PLANTS_NEAR_DIST * PLANTS_NEAR_DIST &&
                colDistSqr2 >= PLANTS_NEAR_DIST * PLANTS_NEAR_DIST &&
                colDistSqr3 >= PLANTS_NEAR_DIST * PLANTS_NEAR_DIST &&
                colDistSqr4 >= PLANTS_NEAR_DIST * PLANTS_NEAR_DIST &&
                colDistSqr5 >= PLANTS_NEAR_DIST * PLANTS_NEAR_DIST &&
                colDistSqr6 >= PLANTS_NEAR_DIST * PLANTS_NEAR_DIST &&
                colDistSqr7 >= PLANTS_NEAR_DIST * PLANTS_NEAR_DIST)
            {
                pLocTri->Release();
                pEntry->m_LocTriArray[i] = NULL;
            }
        }
    }
}

void CPlantMgr::_ProcessEntryCollisionDataSections_AddLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                              int32 iTriProcessSkipMask, int32 colStartIndex,
                                                              int32 colEndIndex)
{
    CEntity *pEntity = pEntry->m_pEntity;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (!pColData)
        return;

    for (int32 i = colStartIndex; i <= colEndIndex; i++)
    {
        if (iTriProcessSkipMask != PLANTMGR_PROCESS_ALL_TRIS)
        {
            if ((i & 7) != iTriProcessSkipMask)
                continue;
        }

        if (pEntry->m_LocTriArray[i])
            continue;

        if (!m_UnusedLocTriListHead)
            continue;

        CVector v[3];
        CVector tv[3];
        CColTriangle *pColTri = &pColData->m_pTriangleArray[i];

        pColData->GetTrianglePoint(v[0], pColTri->m_nIndex1);
        pColData->GetTrianglePoint(v[1], pColTri->m_nIndex2);
        pColData->GetTrianglePoint(v[2], pColTri->m_nIndex3);

        TransformPoints(tv, 3, pEntity->GetMatrix(), v);

        CVector colCenter = (tv[0] + tv[1] + tv[2]) * (1.0f / 3.0f);

        CVector colDistV1 = camPos - tv[0];
        CVector colDistV2 = camPos - tv[1];
        CVector colDistV3 = camPos - tv[2];
        CVector colDistV4 = camPos - colCenter;

        const float colDistSqr1 = colDistV1.MagnitudeSqr();
        const float colDistSqr2 = colDistV2.MagnitudeSqr();
        const float colDistSqr3 = colDistV3.MagnitudeSqr();
        const float colDistSqr4 = colDistV4.MagnitudeSqr();

        const CVector colDistMV12 = (colDistV1 + colDistV2) * 0.5f;
        const CVector colDistMV23 = (colDistV2 + colDistV3) * 0.5f;
        const CVector colDistMV31 = (colDistV3 + colDistV1) * 0.5f;

        const float colDistSqr5 = colDistMV12.MagnitudeSqr();
        const float colDistSqr6 = colDistMV23.MagnitudeSqr();
        const float colDistSqr7 = colDistMV31.MagnitudeSqr();

        if (colDistSqr1 < PLANTS_NEAR_DIST * PLANTS_NEAR_DIST || colDistSqr2 < PLANTS_NEAR_DIST * PLANTS_NEAR_DIST ||
            colDistSqr3 < PLANTS_NEAR_DIST * PLANTS_NEAR_DIST || colDistSqr4 < PLANTS_NEAR_DIST * PLANTS_NEAR_DIST ||
            colDistSqr5 < PLANTS_NEAR_DIST * PLANTS_NEAR_DIST || colDistSqr6 < PLANTS_NEAR_DIST * PLANTS_NEAR_DIST ||
            colDistSqr7 < PLANTS_NEAR_DIST * PLANTS_NEAR_DIST)
        {
            bool8 createsPlants = g_surfaceInfos.CreatesPlants(pColTri->m_nSurfaceType);
            bool8 createsObjects = g_surfaceInfos.CreatesObjects(pColTri->m_nSurfaceType);

            if (createsPlants || createsObjects)
            {
                CPlantLocTri *pLocTri = m_UnusedLocTriListHead;
                if (pLocTri->Add(tv[0], tv[1], tv[2], pColTri->m_nSurfaceType, pColTri->m_nLighting, createsPlants,
                                 createsObjects))
                {
                    pEntry->m_LocTriArray[i] = pLocTri;

                    if (pLocTri->m_createsObjects)
                    {
                        if (g_procObjMan.ProcessTriangleAdded(pLocTri))
                        {
                            pLocTri->m_createdObjects = true;
                        }
                        else if (!pLocTri->m_createsPlants)
                        {
                            pLocTri->Release();
                            pEntry->m_LocTriArray[i] = NULL;
                        }
                    }
                }
            }
        }
    }
}

bool8 CPlantMgr::_UpdateLocTris(const CVector &camPos, int32 iTriProcessSkipMask)
{
    CPlantColEntEntry *pEntry = m_CloseColEntListHead;

    while (pEntry)
    {
        _ProcessEntryCollisionDataSections(pEntry, camPos, iTriProcessSkipMask);
        pEntry = pEntry->m_pNextEntry;
    }

    return true;
}

bool8 CPlantMgr::DbgRenderLocTris()
{
    return true;
}

bool8 CPlantMgr::DbgRenderCachedEntities(uint32 *pCountAll)
{
    return true;
}

bool8 CPlantMgr::DbgCountLocTrisAndPlants(uint32 groupID, uint32 *pCountLocTris, uint32 *pCountPlants)
{
    return true;
}

bool8 CPlantMgr::DbgCountCachedEntities(uint32 *pCountAll)
{
    return true;
}

CPlantLocTri *CPlantMgr::MoveLocTriToList(CPlantLocTri **ppCurrentList, CPlantLocTri **ppNewList, CPlantLocTri *pTri)
{
    if (!pTri->m_pPrevTri)
    {
        *ppCurrentList = pTri->m_pNextTri;
        if (*ppCurrentList)
            (*ppCurrentList)->m_pPrevTri = NULL;
    }
    else if (pTri->m_pNextTri)
    {
        pTri->m_pNextTri->m_pPrevTri = pTri->m_pPrevTri;
        pTri->m_pPrevTri->m_pNextTri = pTri->m_pNextTri;
    }
    else
    {
        pTri->m_pPrevTri->m_pNextTri = NULL;
    }

    pTri->m_pNextTri = *ppNewList;
    pTri->m_pPrevTri = NULL;
    *ppNewList = pTri;

    if (pTri->m_pNextTri)
        pTri->m_pNextTri->m_pPrevTri = pTri;

    return pTri;
}

CPlantColEntEntry *CPlantMgr::MoveColEntToList(CPlantColEntEntry **ppCurrentList, CPlantColEntEntry **ppNewList,
                                               CPlantColEntEntry *pEntry)
{
    if (!pEntry->m_pPrevEntry)
    {
        *ppCurrentList = pEntry->m_pNextEntry;
        if (*ppCurrentList)
            (*ppCurrentList)->m_pPrevEntry = NULL;
    }
    else if (pEntry->m_pNextEntry)
    {
        pEntry->m_pNextEntry->m_pPrevEntry = pEntry->m_pPrevEntry;
        pEntry->m_pPrevEntry->m_pNextEntry = pEntry->m_pNextEntry;
    }
    else
    {
        pEntry->m_pPrevEntry->m_pNextEntry = NULL;
    }

    pEntry->m_pNextEntry = *ppNewList;
    pEntry->m_pPrevEntry = NULL;
    *ppNewList = pEntry;

    if (pEntry->m_pNextEntry)
        pEntry->m_pNextEntry->m_pPrevEntry = pEntry;

    return pEntry;
}

bool8 CPlantMgr::SetPlantFriendlyFlagInAtomicMI(CAtomicModelInfo *pModelInfo)
{
    CColModel *pColModel = &pModelInfo->GetColModel();

    pModelInfo->SetIsPlantFriendly(false);

    CCollisionData *pColData = pColModel->GetCollisionData();
    if (!pColData)
        return false;

    const int32 count = pColData->m_nNoOfTriangles;
    for (int32 i = 0; i < count; i++)
    {
        CColTriangle *pColTri = &pColData->m_pTriangleArray[i];

        if (g_surfaceInfos.CreatesPlants(pColTri->m_nSurfaceType))
        {
            pModelInfo->SetIsPlantFriendly(true);
            return true;
        }

        if (g_surfaceInfos.CreatesObjects(pColTri->m_nSurfaceType))
        {
            pModelInfo->SetIsPlantFriendly(true);
            return true;
        }
    }

    return false;
}

static float _CalcLocTriArea(CPlantLocTri *pLocTri)
{
    const CVector V1 = pLocTri->m_V2 - pLocTri->m_V1;
    const CVector V2 = pLocTri->m_V3 - pLocTri->m_V1;
    const CVector c = CrossProduct(V1, V2);
    const float area2 = c.Magnitude();
    return area2 * 0.5f;
}

CPlantLocTri *CPlantLocTri::Add(const RwV3d &v1, const RwV3d &v2, const RwV3d &v3, uint8 nSurfaceType, uint8 nLighting,
                                bool8 createsPlants, bool8 createsObjects)
{
    m_V1 = v1;
    m_V2 = v2;
    m_V3 = v3;
    m_nSurfaceType = nSurfaceType;
    m_nLighting = nLighting;
    m_createsPlants = createsPlants;
    m_createsObjects = createsObjects;
    m_createdObjects = false;

    const float _1_3 = 1.0f / 3.0f;
    m_Center = CVector(v1) + CVector(v2) + CVector(v3);
    m_Center *= _1_3;

    CVector vecSphRadius = m_Center - m_V1;
    m_SphereRadius = vecSphRadius.Magnitude() * 1.75f;

    // triangles that only create objects are kept in the last slot's list
    if (m_createsObjects && !m_createsPlants)
    {
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead, &CPlantMgr::m_CloseLocTriListHead[3], this);
        return this;
    }

    CPlantSurfProp *pSurfProp = CPlantSurfPropMgr::GetSurfProperties(nSurfaceType);
    if (pSurfProp)
    {
        const float triArea = _CalcLocTriArea(this);

        const uint16 maxNumPlants0 = triArea * pSurfProp->m_PlantData[0].m_fDensity;
        const uint16 maxNumPlants1 = triArea * pSurfProp->m_PlantData[1].m_fDensity;
        const uint16 maxNumPlants2 = triArea * pSurfProp->m_PlantData[2].m_fDensity;

        if (maxNumPlants0 + maxNumPlants1 + maxNumPlants2 > 0)
        {
            m_Seed[0] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            m_Seed[1] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            m_Seed[2] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);

            m_nMaxNumPlants[0] = maxNumPlants0;
            m_nMaxNumPlants[1] = maxNumPlants1;
            m_nMaxNumPlants[2] = maxNumPlants2;

            const uint32 slotID = pSurfProp->m_nPlantSlotID;
            CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead, &CPlantMgr::m_CloseLocTriListHead[slotID],
                                        this);
            return this;
        }

        if (m_createsObjects)
        {
            m_createsPlants = false;
            CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead, &CPlantMgr::m_CloseLocTriListHead[3], this);
            return this;
        }
    }

    return NULL;
}

void CPlantLocTri::Release()
{
    for (int32 n = 0; n < 3; n++)
        m_nMaxNumPlants[n] = 0;

    if (m_createdObjects)
        g_procObjMan.ProcessTriangleRemoved(this);

    if (m_createsObjects && !m_createsPlants)
    {
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_CloseLocTriListHead[3], &CPlantMgr::m_UnusedLocTriListHead, this);
        // not a surface type: marks the triangle released (0xFE an object-only one, 0xFF one with plants)
        m_nSurfaceType = 0xFE;
    }
    else
    {
        CPlantSurfProp *pSurfProp = CPlantSurfPropMgr::GetSurfProperties(m_nSurfaceType);
        const uint32 slotID = pSurfProp->m_nPlantSlotID;
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_CloseLocTriListHead[slotID], &CPlantMgr::m_UnusedLocTriListHead,
                                    this);
        m_nSurfaceType = 0xFF;
    }

    m_createsPlants = false;
    m_createsObjects = false;
    m_createdObjects = false;
}

CPlantColEntEntry *CPlantColEntEntry::AddEntry(CEntity *pEntity)
{
    m_pEntity = pEntity;
    REGREF(pEntity, &m_pEntity);

    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (pColData)
    {
        const int32 numTris = pColData->m_nNoOfTriangles;
        if (numTris > 0)
        {
            m_nNumTris = numTris;
            m_LocTriArray = (CPlantLocTri **)CMemoryMgr::Malloc(numTris * sizeof(CPlantLocTri *));

            for (int32 i = 0; i < numTris; i++)
                m_LocTriArray[i] = NULL;

            CPlantMgr::MoveColEntToList(&CPlantMgr::m_UnusedColEntListHead, &CPlantMgr::m_CloseColEntListHead, this);
            return this;
        }
    }

    return NULL;
}

void CPlantColEntEntry::ReleaseEntry()
{
    if (m_LocTriArray)
    {
        for (int32 i = 0; i < m_nNumTris; i++)
        {
            CPlantLocTri *pTri = m_LocTriArray[i];
            if (pTri)
                pTri->Release();
        }

        CMemoryMgr::Free(m_LocTriArray);
        m_LocTriArray = NULL;
        m_nNumTris = 0;
    }

    if (m_pEntity)
    {
        m_pEntity->CleanUpOldReference(&m_pEntity);
        m_pEntity = NULL;
    }

    CPlantMgr::MoveColEntToList(&CPlantMgr::m_CloseColEntListHead, &CPlantMgr::m_UnusedColEntListHead, this);
}
