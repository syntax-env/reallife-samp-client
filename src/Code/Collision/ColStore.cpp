#include "ColStore.h"
#include "ColAccel.h"
#include "ColModel.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/FileLoader.h"
#include "../Core/Game.h"
#include "../Core/Pools.h"
#include "../Core/QuadTree.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/Frontend.h"
#include "../Maths/Vector2D.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"

#include <strings.h>

CPool<ColDef, ColDef> *CColStore::ms_pColPool;
bool CColStore::m_onlyBB;
CQuadTreeNode *CColStore::ms_pQuadTree;

bool displayCollisionInMemory;
static CVector gCollisionPosn;
static bool gCheckCollisionPosn;
static int32 entityAreaCode;

void CColStore::Initialise()
{
    CRect worldBB(-3000.0f, -3000.0f, 3000.0f, 3000.0f);

    gCheckCollisionPosn = false;
    if (ms_pColPool == NULL)
        ms_pColPool = new CPool<ColDef, ColDef>(NUM_COL_SLOTS, "CollisionFiles");

    AddColSlot("generic");

    ms_pQuadTree = new CQuadTreeNode(worldBB, 3);
}

void CColStore::Shutdown()
{
    for (int32 i = 0; i < NUM_COL_SLOTS; i++)
    {
        if (IsValidSlot(i))
            RemoveColSlot(i);
    }

    delete ms_pColPool;
    ms_pColPool = NULL;

    delete ms_pQuadTree;
    ms_pQuadTree = NULL;
}

int32 CColStore::AddColSlot(const char *pName)
{
    ColDef *pColDef = ms_pColPool->New();
#ifdef SAMP_BUILD
    if (!pColDef)
        return -1;
#endif

    pColDef->loaded = false;
    pColDef->required = false;
    pColDef->inMemoryAlways = false;
    pColDef->interior = false;
    // CRect::Init() before the models: the arm64 line table (ColStore.cpp:84, CRect::Init inlined; 85 the models, 87
    // refCount) and its store order
    pColDef->bb.Init();
    pColDef->firstModel = 32767;
    pColDef->lastModel = -32768;
    pColDef->refCount = 0;

    if (!strcasecmp(pName, "procobj") || !strcasecmp(pName, "proc_int") || !strcasecmp(pName, "proc_int2"))
        pColDef->inMemoryAlways = true;

    if (!strncasecmp(pName, "int_la", 6) || !strncasecmp(pName, "int_sf", 6) || !strncasecmp(pName, "int_veg", 7) ||
        !strncasecmp(pName, "int_cont", 8) || !strncasecmp(pName, "gen_int1", 8) ||
        !strncasecmp(pName, "gen_int2", 8) || !strncasecmp(pName, "gen_int3", 8) ||
        !strncasecmp(pName, "gen_int4", 8) || !strncasecmp(pName, "gen_int5", 8) ||
        !strncasecmp(pName, "gen_intb", 8) || !strncasecmp(pName, "savehous", 8) || !strcasecmp(pName, "props") ||
        !strcasecmp(pName, "props2") || !strncasecmp(pName, "levelmap", 8) || !strncasecmp(pName, "stadint", 7))
        pColDef->interior = true;

    return ms_pColPool->GetJustIndex(pColDef);
}

void CColStore::RemoveColSlot(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    if (pColDef->loaded)
        RemoveCol(index);

    ms_pQuadTree->DeleteItem(ms_pColPool->GetSlot(index));
    ms_pColPool->Delete(ms_pColPool->GetSlot(index));
}

int32 CColStore::FindColSlot(const char *pName)
{
    return -1;
}

void CColStore::LoadCol(int32 index, const char *pFilename)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    CFileLoader::LoadCollisionFile(pFilename, index);
    pColDef->loaded = true;
}

bool CColStore::LoadCol(int32 index, uint8 *pBuffer, int32 size)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    {
        bool rt;

        if (pColDef->firstModel > pColDef->lastModel)
            rt = CFileLoader::LoadCollisionFileFirstTime(pBuffer, size, index);
        else
            rt = CFileLoader::LoadCollisionFile(pBuffer, size, index);

        if (!rt)
            return false;
    }

    pColDef->loaded = true;
    return true;
}

void CColStore::RemoveCol(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    pColDef->loaded = false;

#ifdef SAMP_BUILD
    int32 first = pColDef->firstModel < 0 ? 0 : pColDef->firstModel;
    int32 last = pColDef->lastModel >= NUM_MODEL_INFOS ? (NUM_MODEL_INFOS - 1) : pColDef->lastModel;
    for (int32 i = first; i <= last; i++)
#else
    for (int32 i = pColDef->firstModel; i <= pColDef->lastModel; i++)
#endif
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo)
        {
            if (pModelInfo->HasColModel() && pModelInfo->DoesItOwnTheColModel())
            {
                CColModel &pColModel = pModelInfo->GetColModel();
                if (pColModel.GetLevel() == index)
                    pColModel.RemoveCollisionVolumes();
            }
        }
    }
}

void CColStore::AddRef(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    pColDef->refCount++;
}

void CColStore::RemoveRef(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    pColDef->refCount--;
}

CRect &CColStore::GetBoundingBox(int32 index)
{
    ColDef *pColDef = ms_pColPool->GetSlot(index);
    return pColDef->bb;
}

void CColStore::IncludeModelIndex(int32 index, int32 modelIndex)
{
#ifdef SAMP_BUILD
    if (modelIndex < 0 || modelIndex >= NUM_MODEL_INFOS)
        return;
#endif
    ColDef *pColDef = ms_pColPool->GetSlot(index);

    if (modelIndex < pColDef->firstModel)
        pColDef->firstModel = modelIndex;
    if (modelIndex > pColDef->lastModel)
        pColDef->lastModel = modelIndex;
}

void CColStore::AddCollisionNeededAtPosn(const CVector &posn)
{
    gCheckCollisionPosn = true;
    gCollisionPosn = posn;
}

void SetIfCollisionIsRequired(const CVector2D &posn, void *data)
{
    ColDef *pColDef = (ColDef *)data;

    if ((entityAreaCode != 0 || !pColDef->interior) && pColDef->bb.IsInside(posn))
        pColDef->required = true;
}

void SetIfInteriorCollisionIsRequired(const CVector2D &posn, void *data)
{
    ColDef *pColDef = (ColDef *)data;

    if (pColDef->interior && pColDef->bb.IsInside(posn))
        pColDef->required = true;
}

void SetIfCollisionIsRequiredReducedBB(const CVector2D &posn, void *data)
{
    ColDef *pColDef = (ColDef *)data;

    if (pColDef->bb.DoesIntersect(posn, -80.0f))
    {
        if (entityAreaCode != 0)
        {
            if (!pColDef->interior)
                return;
        }
        else if (pColDef->interior)
        {
            return;
        }

        pColDef->required = true;
    }
}

void CColStore::SetCollisionRequired(const CVector &posn, int32 areaCode)
{
    // Each branch stores entityAreaCode itself, and the test reads it back (the original's line table: both stores'
    // right-hand sides at column 21, after three tabs and `entityAreaCode = `; no row of its own for a shared store)
    if (areaCode == -1)
    {
        CPlayerPed *pPlayer = FindPlayerPed(-1);
        if (pPlayer)
            entityAreaCode = pPlayer->GetAreaCode();
        else
            entityAreaCode = CGame::currArea;
    }
    else
        entityAreaCode = areaCode;

    if (entityAreaCode == CGame::currArea)
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfCollisionIsRequired);
    else
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfCollisionIsRequiredReducedBB);
}

void CColStore::LoadCollision(CVector posn, bool bLoadScene)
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
            posn.x += vel.x * 20.0f;
            posn.y += vel.y * 20.0f;
        }
    }

    SetCollisionRequired(posn, -1);

    if (gCheckCollisionPosn == true)
        SetCollisionRequired(gCollisionPosn, CGame::currArea);

    cleanup_entity_struct *pMissionEntities = CTheScripts::MissionCleanUp.GetMissionEntities();

    for (int32 j = 0; j < 75; j++)
    {
        cleanup_entity_struct *pMissionEntity = &pMissionEntities[j];
        CPhysical *pEntity = NULL;

        switch (pMissionEntity->Type)
        {
        case CLEANUP_CAR:
            pEntity = CPools::GetVehiclePool().GetAt(pMissionEntity->Id);
            if (pEntity && pEntity->GetStatus() == STATUS_WRECKED)
                continue;
            break;
        case CLEANUP_CHAR:
        {
            CPed *pPed = CPools::GetPedPool().GetAt(pMissionEntity->Id);
            if (pPed && (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD))
                continue;
            pEntity = pPed;
            break;
        }
        default:
            continue;
        }

        if (pEntity && !pEntity->m_nPhysicalFlags.bCoorsFrozenByScript && !pEntity->m_nPhysicalFlags.bDontLoadCollision)
        {
            entityAreaCode = pEntity->GetAreaCode();
            ms_pQuadTree->ForAllMatching(CVector2D(pEntity->GetPosition()), SetIfCollisionIsRequiredReducedBB);
        }
    }

    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        if (IsValidSlot(i))
        {
            ColDef *pColDef = ms_pColPool->GetSlot(i);
            if (pColDef->required || pColDef->inMemoryAlways || pColDef->refCount > 0)
            {
                if (!pColDef->loaded)
                    CStreaming::RequestCollisionModels(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                pColDef->required = false;
            }
            else if (pColDef->loaded)
            {
                CStreaming::RemoveCollisionModels(i);
            }
        }
    }

    if (!bLoadScene)
        gCheckCollisionPosn = false;
}

void CColStore::EnsureCollisionIsInMemory(const CVector &posn)
{
    if (CStreaming::IsStreamingDisabled())
        return;

    int32 entityAreaCode;
    CEntity *pPlayer = FindPlayerPed(-1);
    if (pPlayer)
    {
        entityAreaCode = FindPlayerPed(-1)->GetAreaCode();
        if (entityAreaCode != CGame::currArea)
            return;
    }

    SetCollisionRequired(posn, -1);

    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        ColDef *pColDef = ms_pColPool->GetSlot(i);

        if (pColDef && pColDef->required)
        {
            if (pColDef->bb.DoesIntersect(CVector2D(posn), -110.0f) && !CStreaming::HasModelLoaded(i + RESOURCE_ID_COL))
            {
                CStreaming::RequestCollisionModels(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                if (TheCamera.GetScreenFadeStatus() == 0)
                    FrontEndMenuManager.MessageScreen((char *)"LOADCOL", false, false);
                CTimer::Suspend();
                CStreaming::LoadAllRequestedModels(true);
                CTimer::Resume();
            }
            pColDef->required = false;
        }
    }
}

void CColStore::RequestCollision(const CVector &posn, int32 areaCode)
{
    SetCollisionRequired(posn, areaCode);

    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        ColDef *pColDef = ms_pColPool->GetSlot(i);

        if (pColDef && pColDef->required)
        {
            if (pColDef->bb.DoesIntersect(CVector2D(posn), -110.0f))
                CStreaming::RequestCollisionModels(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
            pColDef->required = false;
        }
    }
}

bool CColStore::HasCollisionLoaded(const CVector &posn, int32 areaCode)
{
    SetCollisionRequired(posn, areaCode);

    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        ColDef *pColDef = ms_pColPool->GetSlot(i);

        if (pColDef && pColDef->required)
        {
            pColDef->required = false;
            if (pColDef->bb.DoesIntersect(CVector2D(posn), -110.0f) && !pColDef->loaded)
            {
                for (; i < NUM_COL_SLOTS; i++)
                {
                    pColDef = ms_pColPool->GetSlot(i);
                    if (pColDef)
                        pColDef->required = false;
                }
                return false;
            }
        }
    }

    return true;
}

void CColStore::RemoveAllCollision()
{
    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        if (IsValidSlot(i))
        {
            if (!(CStreaming::GetCollisionFlags(i) & (STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED)))
                CStreaming::RemoveCollisionModels(i);
        }
    }
}

void CColStore::LoadAllBoundingBoxes()
{
    if (CColAccel::isCacheLoading())
        CColAccel::cacheLoadCol();
    else
        LoadAllCollision();
}

void CColStore::LoadAllCollision()
{
    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        if (IsValidSlot(i))
        {
            CStreaming::RequestCollisionModels(i, STRFLAG_PRIORITY_LOAD);
            CStreaming::LoadAllRequestedModels(true);
            CStreaming::RemoveCollisionModels(i);
        }
    }
}

void CColStore::BoundingBoxesPostProcess()
{
    for (int32 i = 1; i < NUM_COL_SLOTS; i++)
    {
        if (IsValidSlot(i))
        {
            ColDef *pColDef = ms_pColPool->GetSlot(i);

            if (CColAccel::isCacheLoading())
            {
                CColAccel::getColDef(*pColDef);
            }
            else
            {
                pColDef->bb.Grow(120.0f, 120.0f);
                CColAccel::addColDef(*pColDef);
            }

            ms_pQuadTree->AddItem(pColDef, pColDef->bb);
        }
    }
}
