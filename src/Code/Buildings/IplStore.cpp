#include "IplStore.h"
#include "Building.h"
#include "../Collision/ColAccel.h"
#include "../Control/script.h"
#include "../Core/Arch64Serialize.h"
#include "../Core/Camera.h"
#include "../Core/Dummy.h"
#include "../Core/Entity.h"
#include "../Core/FileLoader.h"
#include "../Core/Game.h"
#include "../Core/Pools.h"
#include "../Core/QuadTree.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/Frontend.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/copped.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/cargen.h"

#include <new>
#include <string.h>
#include <strings.h>

// names ours, not the original's (unconfirmed)
#define NUM_IPL_FILES 256  // the IPL pool's size (CColAccel::MAX_IPLDEFS, not in this unit's DWARF)
#define IPL_NO_FIRST_INDEX 32767  // an IPL's first and last building and dummy before it has any
#define IPL_NO_LAST_INDEX -32768

CPool<IplDef, IplDef> *CIplStore::ms_pPool;
bool CIplStore::m_onlyBB;
CQuadTreeNode *CIplStore::ms_pQuadTree;

static CVector gIplPosn;
static bool gCheckIplPosn;
static int32 numEntityIndexArrays;
static CEntity **ppEntityArrayToUpdate;
static CEntity **ppEntityIndexArray[40];
static int32 entityAreaCode;

void CIplStore::Initialise()
{
    CRect worldBB(-3000.0f, -3000.0f, 3000.0f, 3000.0f);

    gCheckIplPosn = false;
    if (ms_pPool == NULL)
        ms_pPool = new CPool<IplDef, IplDef>(NUM_IPL_FILES, "IPL Files");

    AddIplSlot("generic");

    ms_pQuadTree = new CQuadTreeNode(worldBB, 3);

    numEntityIndexArrays = 0;
    ppEntityArrayToUpdate = NULL;
}

void CIplStore::Shutdown()
{
    RemoveAllIpls();

    for (int32 i = 0; i < NUM_IPL_FILES; i++)
    {
        if (IsValidSlot(i))
            RemoveIplSlot(i);
    }

    delete ms_pPool;
    ms_pPool = NULL;

    for (int32 i = 0; i < numEntityIndexArrays; i++)
        delete[] ppEntityIndexArray[i];

    numEntityIndexArrays = 0;

    delete ms_pQuadTree;
    ms_pQuadTree = NULL;
}

int32 CIplStore::AddIplSlot(const char *pName)
{
    IplDef *pIplDef = ms_pPool->New();

    pIplDef->required = false;
    pIplDef->bb.Init();
    pIplDef->firstBuilding = IPL_NO_FIRST_INDEX;
    pIplDef->lastBuilding = IPL_NO_LAST_INDEX;
    pIplDef->firstDummy = IPL_NO_FIRST_INDEX;
    pIplDef->lastDummy = IPL_NO_LAST_INDEX;
    pIplDef->staticIplIndex = -1;
    pIplDef->interior = false;
    pIplDef->loaded = false;
    pIplDef->largeIpl = false;
    strcpy(pIplDef->name, pName);
    pIplDef->ignore = true;
    pIplDef->ignoreWhenDeleted = false;

    return ms_pPool->GetJustIndex(pIplDef);
}

void CIplStore::RemoveIplSlot(int32 index)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);

    if (pIplDef->loaded)
        RemoveIpl(index);

    ms_pQuadTree->DeleteItem(ms_pPool->GetSlot(index));
    ms_pPool->Delete(ms_pPool->GetSlot(index));
}

const char *CIplStore::GetIplName(int32 index)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);
    return pIplDef->name;
}

void CIplStore::SetIsInterior(int32 index, bool bInterior)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);
    pIplDef->interior = bInterior;
}

int32 CIplStore::FindIplSlot(const char *pName)
{
    IplDef *pIplDef;
    for (int32 i = 0; i < ms_pPool->GetSize(); i++)
    {
        pIplDef = ms_pPool->GetSlot(i);
        if (pIplDef && !strcasecmp(pName, pIplDef->name))
            return i;
    }

    return -1;
}

bool CIplStore::LoadIpl(int32 index, uint8 *pData, int32 size)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);

    if (pIplDef->bb.IsInvalid())
    {
        bool rt = LoadIplBoundingBox(index, pData, size);

        if (pIplDef->largeIpl)
            pIplDef->bb.Grow(350.0f, 350.0f);
        else
            pIplDef->bb.Grow(200.0f, 200.0f);

        CColAccel::setIplDef(index, *pIplDef);
        ms_pQuadTree->AddItem(pIplDef, pIplDef->bb);
        pIplDef->loaded = true;

        return true;
    }

    // the original declares this enum in each of LoadIpl and LoadIplBoundingBox (IplStore.cpp:283 and 434)
    enum IPLLoadingStatus
    {
        LOADING_NOTHING,
        LOADING_INSTANCES,
    };

    char *pLine;
    IPLLoadingStatus status;
    CEntity **pEntityArray;
    CEntity *pEntity;

    if (pIplDef->staticIplIndex != -1)
        pEntityArray = GetIplEntityIndexArray(pIplDef->staticIplIndex);
    else
        pEntityArray = NULL;

    if (strncmp((char *)pData, "bnry", 4) == 0)
    {
#if defined(__aarch64__) || defined(__x86_64__)
        // The file stores the offsets as 32-bit values: widen them into a header of pointers (arm64 DWARF and line
        // table, lines 298-312 and 355)
        CIPLFileBinaryHeaderSerialize *p_HeaderSerialize = (CIPLFileBinaryHeaderSerialize *)(pData + 4);
        CIPLFileBinaryHeader *p_Header = (CIPLFileBinaryHeader *)malloc(sizeof(CIPLFileBinaryHeader));
        memcpy(p_Header, p_HeaderSerialize, 12 * sizeof(int16));
        p_Header->pObjectInstances = (CFileObjectInstance *)(u_native)p_HeaderSerialize->pObjectInstances;
        p_Header->pMultiBuildings = (void *)(u_native)p_HeaderSerialize->pMultiBuildings;
        p_Header->pZones = (void *)(u_native)p_HeaderSerialize->pZones;
        p_Header->pCullZones = (void *)(u_native)p_HeaderSerialize->pCullZones;
        p_Header->pOcclusionVolumes = (void *)(u_native)p_HeaderSerialize->pOcclusionVolumes;
        p_Header->pEntryExits = (void *)(u_native)p_HeaderSerialize->pEntryExits;
        p_Header->pGarages = (void *)(u_native)p_HeaderSerialize->pGarages;
        p_Header->pPickups = (void *)(u_native)p_HeaderSerialize->pPickups;
        p_Header->pCarGenerators = (CFileCarGenerator *)(u_native)p_HeaderSerialize->pCarGenerators;
        p_Header->pStuntJumps = (void *)(u_native)p_HeaderSerialize->pStuntJumps;
        p_Header->pTimeCyclesMods = (void *)(u_native)p_HeaderSerialize->pTimeCyclesMods;
        p_Header->pPaths = (void *)(u_native)p_HeaderSerialize->pPaths;
#else
        CIPLFileBinaryHeader *p_Header = (CIPLFileBinaryHeader *)(pData + 4);
#endif

        if (p_Header->iNumObjectInstance > 0)
        {
            p_Header->pObjectInstances =
                (CFileObjectInstance *)((u_native)pData + (u_native)p_Header->pObjectInstances);

            for (UInt32 i = 0; i < p_Header->iNumObjectInstance; i++)
            {
                pEntity = CFileLoader::LoadObjectInstance(&p_Header->pObjectInstances[i], NULL);
                pEntity->SetIplIndex(index);

                if (pEntity->GetLodIndex() != -1)
                {
                    CEntity *pLod = pEntityArray[pEntity->GetLodIndex()];
                    pEntity->SetLod(pLod);
                    pLod->AddLodChild();
                }
                else
                {
                    pEntity->SetLod(NULL);
                }

                pEntity->Add();
                IncludeEntity(index, pEntity);
            }
        }

        if (p_Header->iNumCarGenerator > 0)
        {
            p_Header->pCarGenerators = (CFileCarGenerator *)((u_native)pData + (u_native)p_Header->pCarGenerators);

            for (UInt32 i = 0; i < p_Header->iNumCarGenerator; i++)
                CFileLoader::LoadCarGenerator(&p_Header->pCarGenerators[i], index);
        }

#if defined(__aarch64__) || defined(__x86_64__)
        free(p_Header);
#endif
    }
    else
    {
        status = LOADING_NOTHING;

        while ((pLine = CFileLoader::LoadLine(&pData, size)) != NULL)
        {
            if (*pLine == '\0' || *pLine == '#')
                continue;

            if (status == LOADING_NOTHING)
            {
                if (pLine[0] == 'i' && pLine[1] == 'n' && pLine[2] == 's' && pLine[3] == 't')
                    status = LOADING_INSTANCES;
            }
            else if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
            {
                status = LOADING_NOTHING;
            }
            else if (status == LOADING_INSTANCES)
            {
                pEntity = CFileLoader::LoadObjectInstance(pLine);
                pEntity->SetIplIndex(index);

                if (pEntity->GetLodIndex() != -1)
                {
                    CEntity *pLod = pEntityArray[pEntity->GetLodIndex()];
                    pEntity->SetLod(pLod);
                    pLod->AddLodChild();
                }
                else
                {
                    pEntity->SetLod(NULL);
                }

                pEntity->Add();
                IncludeEntity(index, pEntity);
            }
        }
    }

    pIplDef->loaded = true;

    return true;
}

bool CIplStore::LoadIplBoundingBox(int32 index, uint8 *pData, int32 size)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);
    CRect rect;
    CEntity *pEntity;

    enum IPLLoadingStatus
    {
        LOADING_NOTHING,
        LOADING_INSTANCES,
    };

    char *pLine;
    CEntity **pEntityArray;
    IPLLoadingStatus status;
    CBaseModelInfo *pModelInfo;

    if (pIplDef->staticIplIndex != -1)
        pEntityArray = GetIplEntityIndexArray(pIplDef->staticIplIndex);
    else
        pEntityArray = NULL;

    if (strncmp((char *)pData, "bnry", 4) == 0)
    {
        CIPLFileBinaryHeader *p_Header = (CIPLFileBinaryHeader *)(pData + 4);

        if (p_Header->iNumObjectInstance > 0)
        {
            p_Header->pObjectInstances =
                (CFileObjectInstance *)((u_native)pData + (u_native)p_Header->pObjectInstances);

            for (UInt32 i = 0; i < p_Header->iNumObjectInstance; i++)
            {
                pEntity = CFileLoader::LoadObjectInstance(&p_Header->pObjectInstances[i], NULL);
                pEntity->SetIplIndex(index);

                if (pEntity->GetLodIndex() != -1)
                {
                    CEntity *pLod = pEntityArray[pEntity->GetLodIndex()];
                    pEntity->SetLod(pLod);
                    pLod->AddLodChild();

                    if (ppEntityArrayToUpdate)
                    {
                        *ppEntityArrayToUpdate = pEntity;
                        ppEntityArrayToUpdate++;
                    }
                }
                else
                {
                    pEntity->SetLod(NULL);
                }

                pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                if (pModelInfo->GetLodDistanceUnscaled() > 150.0f)
                    pIplDef->largeIpl = true;

                pEntity->Add();
                IncludeEntity(index, pEntity);

                pIplDef->bb += pEntity->GetBoundRect();
            }
        }
    }
    else
    {
        status = LOADING_NOTHING;

        while ((pLine = CFileLoader::LoadLine(&pData, size)) != NULL)
        {
            if (*pLine == '\0' || *pLine == '#')
                continue;

            if (status == LOADING_NOTHING)
            {
                if (pLine[0] == 'i' && pLine[1] == 'n' && pLine[2] == 's' && pLine[3] == 't')
                    status = LOADING_INSTANCES;
            }
            else if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
            {
                status = LOADING_NOTHING;
            }
            else if (status == LOADING_INSTANCES)
            {
                pEntity = CFileLoader::LoadObjectInstance(pLine);
                pEntity->SetIplIndex(index);

                if (pEntity->GetLodIndex() != -1)
                {
                    CEntity *pLod = pEntityArray[pEntity->GetLodIndex()];
                    pEntity->SetLod(pLod);
                    pLod->AddLodChild();

                    if (ppEntityArrayToUpdate)
                    {
                        *ppEntityArrayToUpdate = pEntity;
                        ppEntityArrayToUpdate++;
                    }
                }
                else
                {
                    pEntity->SetLod(NULL);
                }

                pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                if (pModelInfo->GetLodDistanceUnscaled() > 150.0f)
                    pIplDef->largeIpl = true;

                pEntity->Add();
                IncludeEntity(index, pEntity);

                pIplDef->bb += pEntity->GetBoundRect();
            }
        }
    }

    return true;
}

void CIplStore::RemoveIpl(int32 index)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);
    CBuildingPool &buildingPool = CPools::GetBuildingPool();
    CDummyPool &dummyPool = CPools::GetDummyPool();
    CObjectPool &objectPool = CPools::GetObjectPool();
    CEntity *pEntity;
    int32 i;

    pIplDef->loaded = false;

    for (i = pIplDef->firstBuilding; i <= pIplDef->lastBuilding; i++)
    {
        pEntity = buildingPool.GetSlot(i);
        if (pEntity && pEntity->m_iplIndex == index)
        {
            CWorld::Remove(pEntity);
            delete pEntity;
        }
    }

    for (i = 0; i < objectPool.GetSize(); i++)
    {
        pEntity = objectPool.GetSlot(i);
        if (pEntity && pEntity->m_iplIndex == index)
        {
            CObject *pObject = (CObject *)pEntity;
            if (pObject->GetRelatedDummy())
                CWorld::Add(pObject->GetRelatedDummy());
            CWorld::Remove(pObject);
            delete pObject;
        }
    }

    for (i = pIplDef->firstDummy; i <= pIplDef->lastDummy; i++)
    {
        pEntity = dummyPool.GetSlot(i);
        if (pEntity && pEntity->m_iplIndex == index)
        {
            CWorld::Remove(pEntity);
            delete pEntity;
        }
    }

    CTheCarGenerators::RemoveCarGenerators(index);
}

CRect &CIplStore::GetBoundingBox(int32 index)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);
    return pIplDef->bb;
}

void CIplStore::IncludeEntity(int32 index, CEntity *pEntity)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);

    if (pEntity->GetIsTypeBuilding())
    {
        int32 index = CPools::GetBuildingPool().GetJustIndex((CBuilding *)pEntity);
        if (index < pIplDef->firstBuilding)
            pIplDef->firstBuilding = index;
        if (index > pIplDef->lastBuilding)
            pIplDef->lastBuilding = index;
    }
    else if (pEntity->GetIsTypeDummy())
    {
        int32 index = CPools::GetDummyPool().GetJustIndex((CDummy *)pEntity);
        if (index < pIplDef->firstDummy)
            pIplDef->firstDummy = index;
        if (index > pIplDef->lastDummy)
            pIplDef->lastDummy = index;
    }
}

void CIplStore::AddIplsNeededAtPosn(const CVector &posn)
{
    gCheckIplPosn = true;
    gIplPosn = posn;
}

void CIplStore::ClearIplsNeededAtPosn()
{
    gCheckIplPosn = false;
}

void CIplStore::EnableDynamicStreaming(int32 index, bool bEnable)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);
    pIplDef->ignore = !bEnable;
}

int32 CIplStore::FindRelatedIplSlot(const char *pFilename)
{
    const char *pName;
    char name[32];

    pName = strrchr(pFilename, '\\');
    if (pName == NULL)
        return -1;

    const char *pDot = strchr(pName, '.');
    if (pDot == NULL)
        return -1;

    int32 i = 0;
    pName++;
    while (pName != pDot)
        name[i++] = *pName++;
    strcpy(&name[i], "_stream");
    return FindIplSlot(name);
}

int32 CIplStore::SetupRelatedIpls(const char *pFilename, int32 index, CEntity **ppLoadedBuildingsArray)
{
    bool bInterior;
    const char *pName;
    char name[32];

    pName = strrchr(pFilename, '\\');
    if (pName == NULL)
        return 0;

    const char *pDot = strchr(pName, '.');
    if (pDot == NULL)
        return 0;

    int32 i = 0;
    pName++;
    while (pName != pDot)
        name[i++] = *pName++;
    name[i] = '\0';

    bInterior = false;
    if (!strcasecmp(name, "gen_int1") || !strcasecmp(name, "gen_int2") || !strcasecmp(name, "gen_int3") ||
        !strcasecmp(name, "gen_int4") || !strcasecmp(name, "gen_int5") || !strcasecmp(name, "gen_intb") ||
        !strcasecmp(name, "savehous") || !strcasecmp(name, "stadint") || !strcasecmp(name, "int_la") ||
        !strcasecmp(name, "int_sf") || !strcasecmp(name, "int_veg") || !strcasecmp(name, "int_cont") ||
        !strcasecmp(name, "levelmap"))
        bInterior = true;

    strcpy(&name[i], "_stream");

    ppEntityArrayToUpdate = ppLoadedBuildingsArray;

    if (CColAccel::isCacheLoading())
    {
        for (int32 i = 0; i < ms_pPool->GetSize(); i++)
        {
            IplDef *pIplDef = ms_pPool->GetSlot(i);
            if (pIplDef && !strncasecmp(name, pIplDef->name, strlen(name)))
            {
                *pIplDef = CColAccel::getIplDef(i);
                pIplDef->staticIplIndex = index;
                pIplDef->interior = bInterior;
                pIplDef->loaded = false;
                ms_pQuadTree->AddItem(pIplDef, pIplDef->bb);
            }
        }
    }
    else
    {
        for (int32 i = 0; i < ms_pPool->GetSize(); i++)
        {
            IplDef *pIplDef = ms_pPool->GetSlot(i);
            if (pIplDef && !strncasecmp(name, pIplDef->name, strlen(name)))
            {
                pIplDef->staticIplIndex = index;
                pIplDef->interior = bInterior;
                EnableDynamicStreaming(i, true);
                CStreaming::RequestIpl(i, STRFLAG_FORCE_LOAD);
            }
        }

        CStreaming::LoadAllRequestedModels(false);
    }

    int32 num = ppEntityArrayToUpdate - ppLoadedBuildingsArray;
    ppEntityArrayToUpdate = NULL;

    return num;
}

void CIplStore::RemoveRelatedIpls(int32 index)
{
    for (int32 i = 0; i < ms_pPool->GetSize(); i++)
    {
        IplDef *pIplDef = ms_pPool->GetSlot(i);
        if (pIplDef && pIplDef->staticIplIndex == index)
            CStreaming::RemoveIpl(i);
    }
}

void SetIfIplIsRequired(const CVector2D &posn, void *data)
{
    IplDef *pIplDef = (IplDef *)data;

    if (pIplDef->interior)
    {
        if (entityAreaCode != AREA_MAIN_MAP && pIplDef->bb.DoesIntersect(posn, -140.0f))
            pIplDef->required = true;
    }
    else
    {
        if (pIplDef->bb.IsInside(posn))
            pIplDef->required = true;
    }
}

void SetIfInteriorIplIsRequired(const CVector2D &posn, void *data)
{
    IplDef *pIplDef = (IplDef *)data;

    if (pIplDef->interior && pIplDef->bb.DoesIntersect(posn, -140.0f))
        pIplDef->required = true;
}

void SetIfIplIsRequiredReducedBB(const CVector2D &posn, void *data)
{
    IplDef *pIplDef = (IplDef *)data;

    if (pIplDef->bb.DoesIntersect(posn, -160.0f))
    {
        if (entityAreaCode != AREA_MAIN_MAP)
        {
            if (!pIplDef->interior)
                return;
        }
        else if (pIplDef->interior)
        {
            return;
        }

        pIplDef->required = true;
    }
}

void CIplStore::SetIplsRequired(const CVector &posn, int32 areaCode)
{
    if (areaCode == -1)
    {
        CPlayerPed *pPlayer = FindPlayerPed(-1);
        if (pPlayer)
            areaCode = pPlayer->GetAreaCode();
        else
            areaCode = CGame::currArea;
    }

    entityAreaCode = areaCode;

    if (areaCode != AREA_MAIN_MAP && posn.z >= 900.0f)
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfInteriorIplIsRequired);
    else if (areaCode == CGame::currArea)
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfIplIsRequired);
    else
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfIplIsRequiredReducedBB);
}

void CIplStore::LoadIpls(CVector posn, bool bLoadScene)
{
    if (CStreaming::IsStreamingDisabled())
        return;

    CEntity *pPlayer = FindPlayerPed(-1);
    if (pPlayer && !bLoadScene)
    {
        CVehicle *pVehicle = FindPlayerVehicle(-1, false);
        if (pVehicle)
        {
            CVector vel = pVehicle->GetMoveSpeed();
            posn.x += CMaths::Min(40.0f, vel.x * 80.0f);
            posn.y += CMaths::Min(40.0f, vel.y * 80.0f);
        }
    }

    SetIplsRequired(posn, -1);

    if (gCheckIplPosn == true)
        SetIplsRequired(gIplPosn, CGame::currArea);

    cleanup_entity_struct *pMissionEntities = CTheScripts::MissionCleanUp.GetMissionEntities();

    for (int32 j = 0; j < 75; j++)
    {
        cleanup_entity_struct *pMissionEntity = &pMissionEntities[j];
        CPhysical *pEntity = NULL;

        switch (pMissionEntity->Type)
        {
        case CLEANUP_CAR:
            pEntity = CPools::GetVehiclePool().GetAt(pMissionEntity->Id);
            if (pEntity)
            {
                if (pEntity->m_pAttachToEntity)
                    continue;
                if (pEntity->GetStatus() != STATUS_SIMPLE && pEntity->GetStatus() != STATUS_PHYSICS &&
                    pEntity->GetStatus() != STATUS_ABANDONED)
                    continue;
            }
            break;
        case CLEANUP_CHAR:
        {
            CPed *pPed = CPools::GetPedPool().GetAt(pMissionEntity->Id);
            if (pPed)
            {
                if (pPed->m_pAttachToEntity)
                    continue;
                if (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD)
                    continue;
            }
            pEntity = pPed;
            break;
        }
        default:
            continue;
        }

        if (pEntity && !pEntity->m_nPhysicalFlags.bCoorsFrozenByScript && !pEntity->m_nPhysicalFlags.bDontLoadCollision)
        {
            entityAreaCode = pEntity->GetAreaCode();
            ms_pQuadTree->ForAllMatching(CVector2D(pEntity->GetPosition()), SetIfIplIsRequiredReducedBB);
        }
    }

    for (int32 i = 1; i < NUM_IPL_FILES; i++)
    {
        if (IsValidSlot(i))
        {
            IplDef *pIplDef = ms_pPool->GetSlot(i);
            if (!pIplDef->ignore)
            {
                if (pIplDef->required)
                {
                    if (!pIplDef->loaded)
                        CStreaming::RequestIpl(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                    pIplDef->required = false;
                }
                else if (pIplDef->loaded)
                {
                    CStreaming::RemoveIpl(i);
                    if (pIplDef->ignoreWhenDeleted)
                        pIplDef->ignore = true;
                }
            }
        }
    }

    if (!bLoadScene)
        gCheckIplPosn = false;
}

void CIplStore::EnsureIplsAreInMemory(const CVector &posn)
{
    if (CStreaming::IsStreamingDisabled())
        return;

    int32 areaCode;
    CEntity *pPlayer = FindPlayerPed(-1);
    if (pPlayer)
    {
        areaCode = FindPlayerPed(-1)->GetAreaCode();
        if (areaCode != CGame::currArea)
            return;
    }

    SetIplsRequired(posn, -1);

    for (int32 i = 1; i < NUM_IPL_FILES; i++)
    {
        IplDef *pIplDef = ms_pPool->GetSlot(i);

        if (pIplDef == NULL || pIplDef->ignore)
            continue;

        if (pIplDef->required)
        {
            if (pIplDef->bb.DoesIntersect(CVector2D(posn), -190.0f) && !CStreaming::HasModelLoaded(i + RESOURCE_ID_IPL))
            {
                CStreaming::RequestIpl(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                if (TheCamera.GetScreenFadeStatus() == CLEAR_SCREEN)
                    FrontEndMenuManager.MessageScreen((char *)"LOADCOL", false, false);
                CTimer::Suspend();
                CStreaming::LoadAllRequestedModels(true);
                CTimer::Resume();
            }
            pIplDef->required = false;
        }
    }
}

void CIplStore::RequestIpls(const CVector &posn, int32 areaCode)
{
    SetIplsRequired(posn, areaCode);

    for (int32 i = 1; i < 256; i++)
    {
        IplDef *pIplDef = ms_pPool->GetSlot(i);

        if (pIplDef && pIplDef->required)
        {
            if (pIplDef->bb.DoesIntersect(CVector2D(posn), -190.0f))
                CStreaming::RequestIpl(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
            pIplDef->required = false;
        }
    }
}

bool CIplStore::HaveIplsLoaded(const CVector &posn, int32 areaCode)
{
    SetIplsRequired(posn, areaCode);

    for (int32 i = 1; i < 256; i++)
    {
        IplDef *pIplDef = ms_pPool->GetSlot(i);

        if (pIplDef && pIplDef->required)
        {
            if (pIplDef->bb.DoesIntersect(CVector2D(posn), -190.0f) && !pIplDef->loaded && !pIplDef->ignore)
            {
                for (; i < 256; i++)
                {
                    pIplDef = ms_pPool->GetSlot(i);
                    if (pIplDef)
                        pIplDef->required = false;
                }
                return false;
            }
            pIplDef->required = false;
        }
    }

    return true;
}

void CIplStore::RemoveAllIpls()
{
    for (int32 i = 1; i < 256; i++)
    {
        if (IsValidSlot(i))
        {
            if (!(CStreaming::GetIplFlags(i) & (STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED)))
                CStreaming::RemoveIpl(i);
        }
    }
}

void CIplStore::LoadAllRemainingIpls()
{
    for (int32 i = 1; i < 256; i++)
    {
        IplDef *pIplDef = ms_pPool->GetSlot(i);

        if (pIplDef && pIplDef->bb.IsInvalid())
        {
            if (CColAccel::isCacheLoading() == true)
            {
                *pIplDef = CColAccel::getIplDef(i);
                pIplDef->loaded = false;
                ms_pQuadTree->AddItem(pIplDef, pIplDef->bb);
            }
            else
            {
                CStreaming::RequestIpl(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                CStreaming::LoadAllRequestedModels(true);
                CStreaming::RemoveIpl(i);
            }
        }
    }
}

void CIplStore::RequestIplAndIgnore(int32 index)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);
    CStreaming::RequestIpl(index, STRFLAG_FORCE_LOAD);
    pIplDef->ignore = true;
    pIplDef->ignoreWhenDeleted = false;
}

void CIplStore::RemoveIplAndIgnore(int32 index)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);
    CStreaming::RemoveIpl(index);
    pIplDef->ignore = true;
    pIplDef->ignoreWhenDeleted = false;
}

void CIplStore::RemoveIplWhenFarAway(int32 index)
{
    IplDef *pIplDef = ms_pPool->GetSlot(index);
    pIplDef->ignore = false;
    pIplDef->ignoreWhenDeleted = true;
}

int32 CIplStore::GetNewIplEntityIndexArray(int32 size)
{
    ppEntityIndexArray[numEntityIndexArrays] = new CEntity *[size];
    numEntityIndexArrays++;
    return numEntityIndexArrays - 1;
}

CEntity **CIplStore::GetIplEntityIndexArray(int32 ipl)
{
    return ppEntityIndexArray[ipl];
}
