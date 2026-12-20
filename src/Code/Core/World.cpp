#include "World.h"
#include "Debug.h"
#include "Entity.h"
#include "Physical.h"
#include "Pools.h"
#include "player.h"
#include "../Animation/CutsceneMgr.h"
#include "../Buildings/IplStore.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Control/garages.h"
#include "../Control/pickups.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../Peds/population.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColBox.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Objects/CutsceneObject.h"
#include "../Peds/copped.h"
#include "Timer.h"
#include "LoadMonitor.h"
#include "references.h"
#include "../Event/EventGroup.h"
#include "../FrontEnd/HID.h"
#include "../Ragdoll/IKChain.h"
#include "../Control/record.h"
#include "../Peds/PedTaskRecord.h"
#include "../Text/messages.h"
#include "ModelIndices.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Weapons/explosion.h"
#include "../Renderer/Shadows.h"
#include "Wanted.h"
#include "../Peds/PedGroup.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskManager.h"
#include "../Event/Events.h"
#include "../Control/carctrl.h"
#include "../Peds/PedType.h"
#include "../Task/Task.h"
#include "../Task/TaskTypes.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PlayerPed.h"
#include "Dummy.h"
#include "../Control/tag.h"
#include "../Control/pathfind.h"
#include "Fire.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/glass.h"
#include "../Effects/fx.h"
#include "Crime.h"
#include <stdio.h>

// names ours, not the original's (unconfirmed):
#define GROUND_PROBE_HEIGHT 1000.0f  // the ground is looked for down from this height (or up from below it)
#define GROUND_Z_NOT_FOUND 20.0f  // FindGroundZ*'s answer when there's no ground

extern uint8 gCurCamColVars;

CPlayerInfo CWorld::Players[2];
uint8 CWorld::PlayerInFocus;
bool8 CWorld::bDoingCarCollisions;
bool8 CWorld::bNoMoreCollisionTorque;
bool8 CWorld::bIncludeDeadPeds;
bool8 CWorld::bIncludeCarTyres;
bool8 CWorld::bIncludeBikers;
bool8 CWorld::bForceProcessControl;
bool8 CWorld::bProcessCutsceneOnly;
bool8 CWorld::bSecondShift;
CEntity *CWorld::pIgnoreEntity;
float CWorld::fWeaponSpreadRate;
uint32 CWorld::ms_iProcessLineNumCrossings;
CVector CWorld::SnookerTableMax(2497.7925f, -1670.3999f, 13.19f);
CVector CWorld::SnookerTableMin(2495.8525f, -1671.4099f, 12.9f);
// The world's entity lists, in three grids (GetSector, GetRepeatSector, GetLodPtrList): 120x120 sectors of 50 units
// for buildings and dummies, clamped at the edge; 16x16 repeat sectors for vehicles, peds and objects, wrapping so that
// every 16th sector shares a list; 30x30 LOD lists of 200 units. An entity is in the list of every sector it overlaps,
// so a search stamps what it visits with the current scan code, to look at each entity once.
CSector CWorld::ms_aSectors[WORLD_NUM_SECTORS];
CRepeatSector CWorld::ms_aRepeatSectors[WORLD_NUM_REPEAT_SECTORS];
CPtrListSingleLink CWorld::ms_aLodPtrLists[WORLD_NUM_LOD_SECTORS];
CPtrListDoubleLink CWorld::ms_listMovingEntityPtrs;
CPtrListDoubleLink CWorld::ms_listObjectsWithControlCode;
uint16 CWorld::ms_nCurrentScanCode;
CColPoint CWorld::m_aTempColPts[32];

int FilledColPointIndex;

void CWorld::ResetLineTestOptions()
{
    bIncludeDeadPeds = false;
    bIncludeCarTyres = false;
    bIncludeBikers = false;
    pIgnoreEntity = NULL;
    fWeaponSpreadRate = 0.0f;
}

void CWorld::Initialise()
{
    bDoingCarCollisions = false;
    bNoMoreCollisionTorque = false;
    bIncludeDeadPeds = false;
    bIncludeCarTyres = false;
    bIncludeBikers = false;
    bForceProcessControl = false;
    bProcessCutsceneOnly = false;
    bSecondShift = false;
    pIgnoreEntity = NULL;
    fWeaponSpreadRate = 0.0f;
    CIplStore::Initialise();
}

void CWorld::ShutDown()
{
    CPtrNode *pNode;
    CPtrNode *pNextNode;

    CIplStore::Shutdown();

    for (int32 i = 0; i < WORLD_NUM_LOD_SECTORS; i++)
    {
        pNode = ms_aLodPtrLists[i].GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }
    }

    for (int32 i = 0; i < WORLD_NUM_REPEAT_SECTORS; i++)
    {
        CRepeatSector &sector = ms_aRepeatSectors[i];

        pNode = sector.GetOverlapVehiclePtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapPedPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapObjectPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }
    }

    for (int32 i = 0; i < WORLD_NUM_SECTORS; i++)
    {
        CSector &sector = ms_aSectors[i];

        pNode = sector.GetOverlapBuildingPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapDummyPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        sector.GetOverlapBuildingPtrList().Flush();
        sector.GetOverlapDummyPtrList().Flush();
    }

    for (int32 i = 0; i < WORLD_NUM_SECTORS; i++)
    {
        CSector &sector = ms_aSectors[i];

        if (sector.GetOverlapBuildingPtrList().GetHeadPtr())
        {
            sprintf(gString, "Building overlap list %d,%d not empty\n", i % WORLD_NUM_SECTORS_X,
                    i / WORLD_NUM_SECTORS_X);
            sector.GetOverlapBuildingPtrList().Flush();
        }
        if (sector.GetOverlapDummyPtrList().GetHeadPtr())
        {
            sprintf(gString, "Dummy overlap list %d,%d not empty\n", i % WORLD_NUM_SECTORS_X, i / WORLD_NUM_SECTORS_X);
            sector.GetOverlapDummyPtrList().Flush();
        }
    }

    for (int32 i = 0; i < WORLD_NUM_REPEAT_SECTORS; i++)
    {
        CRepeatSector &sector = ms_aRepeatSectors[i];

        if (sector.GetOverlapVehiclePtrList().GetHeadPtr())
        {
            // original bug: these three use the sector grid's 120 for the 16x16 repeat sectors
            sprintf(gString, "Vehicle overlap list %d,%d not empty\n", i % WORLD_NUM_SECTORS_X,
                    i / WORLD_NUM_SECTORS_X);
            sector.GetOverlapVehiclePtrList().Flush();
        }
        if (sector.GetOverlapPedPtrList().GetHeadPtr())
        {
            sprintf(gString, "Ped overlap list %d,%d not empty\n", i % WORLD_NUM_SECTORS_X, i / WORLD_NUM_SECTORS_X);
            sector.GetOverlapPedPtrList().Flush();
        }
        if (sector.GetOverlapObjectPtrList().GetHeadPtr())
        {
            sprintf(gString, "Object overlap list %d,%d not empty\n", i % WORLD_NUM_SECTORS_X, i / WORLD_NUM_SECTORS_X);
            sector.GetOverlapObjectPtrList().Flush();
        }
    }

    ms_listMovingEntityPtrs.Flush();
    ms_listObjectsWithControlCode.Flush();

    for (UInt32 i = 0; i < 2; i++)
        Players[i].PlayerPedData.DeAllocateData();
}

void CWorld::ClearForRestart()
{
    CPtrNode *pNode;
    CPtrNode *pNextNode;

    if (CCutsceneMgr::IsCutsceneLoaded())
        CCutsceneMgr::DeleteCutsceneData();

    CProjectileInfo::RemoveAllProjectiles();

    CObject::DeleteAllTempObjects();
    CObject::DeleteAllMissionObjects();
    CPopulation::ConvertAllObjectsToDummyObjects();

    for (int32 i = 0; i < WORLD_NUM_REPEAT_SECTORS; i++)
    {
        CRepeatSector &sector = ms_aRepeatSectors[i];

        pNode = sector.GetOverlapPedPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapVehiclePtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }
    }

    CPickups::ReInit();

    CPools::CheckPoolsEmpty();
}

void CWorld::Add(CEntity *pEntity)
{
    pEntity->UpdateRwMatrix();
    pEntity->UpdateRwFrame();

    pEntity->Add();

    if (!pEntity->GetIsTypeBuilding() && !pEntity->GetIsTypeDummy() && !pEntity->GetIsStatic())
        ((CPhysical *)pEntity)->AddToMovingList();
}

void CWorld::Remove(CEntity *pEntity)
{
    pEntity->Remove();

    if (pEntity->GetIsPhysical())
        ((CPhysical *)pEntity)->RemoveFromMovingList();
}

// Walks the sectors under the line until one blocks it. A line within a row or a column of sectors is a plain loop;
// otherwise DiCo, the line's slope, gives the Y at which it leaves each column, and that column's run of Y tiles is
// tested. ProcessLineOfSight walks the same way.
bool CWorld::GetIsLineOfSightClear(const CVector &vecStart, const CVector &vecEnd, bool bCheckBuildings,
                                   bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                   bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera)
{
    AdvanceCurrentScanCode();

    int32 nStartX = CMaths::Floor(vecStart.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nStartY = CMaths::Floor(vecStart.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nEndX = CMaths::Floor(vecEnd.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nEndY = CMaths::Floor(vecEnd.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    if (nStartX == nEndX && nStartY == nEndY)
    {
        bool ret = GetIsLineOfSightSectorClear(
            GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY), CColLine(vecStart, vecEnd), bCheckBuildings,
            bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera);
        return ret;
    }
    else if (nStartX == nEndX)
    {
        if (nStartY < nEndY)
        {
            for (int32 y = nStartY; y <= nEndY; y++)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(nStartX, y), GetRepeatSector(nStartX, y),
                                                 CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles,
                                                 bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                                 bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
        else
        {
            for (int32 y = nStartY; y >= nEndY; y--)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(nStartX, y), GetRepeatSector(nStartX, y),
                                                 CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles,
                                                 bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                                 bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
    }
    else if (nStartY == nEndY)
    {
        if (nStartX < nEndX)
        {
            for (int32 x = nStartX; x <= nEndX; x++)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(x, nStartY), GetRepeatSector(x, nStartY),
                                                 CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles,
                                                 bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                                 bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
        else
        {
            for (int32 x = nStartX; x >= nEndX; x--)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(x, nStartY), GetRepeatSector(x, nStartY),
                                                 CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles,
                                                 bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                                 bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
    }
    else
    {
        if (vecEnd.x > vecStart.x)
        {
            float DiCo = (vecEnd.y - vecStart.y) / (vecEnd.x - vecStart.x);

            int32 StartTileX = CMaths::Floor(vecStart.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 EndTileX = CMaths::Floor(vecEnd.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 CurrentYTile = CMaths::Floor(vecStart.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 LastYTile = CMaths::Floor(vecEnd.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

            float YWithThisX =
                vecStart.y + ((StartTileX + 1 - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE - vecStart.x) * DiCo;
            int32 NextYTile = CMaths::Floor(YWithThisX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile),
                                                     GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile),
                                                     GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX + 1; LoopXTile < EndTileX; LoopXTile++)
            {
                YWithThisX =
                    vecStart.y + ((LoopXTile + 1 - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE - vecStart.x) * DiCo;
                NextYTile = CMaths::Floor(YWithThisX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        if (!GetIsLineOfSightSectorClear(
                                GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        if (!GetIsLineOfSightSectorClear(
                                GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (CurrentYTile < LastYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile),
                                                     GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile),
                                                     GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
        }
        else
        {
            float DiCo = (vecEnd.y - vecStart.y) / (vecEnd.x - vecStart.x);

            int32 StartTileX = CMaths::Floor(vecStart.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 EndTileX = CMaths::Floor(vecEnd.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 CurrentYTile = CMaths::Floor(vecStart.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 LastYTile = CMaths::Floor(vecEnd.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

            float YWithThisX =
                vecStart.y + ((StartTileX - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE - vecStart.x) * DiCo;
            int32 NextYTile = CMaths::Floor(YWithThisX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile),
                                                     GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile),
                                                     GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX - 1; LoopXTile > EndTileX; LoopXTile--)
            {
                YWithThisX = vecStart.y + ((LoopXTile - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE - vecStart.x) * DiCo;
                NextYTile = CMaths::Floor(YWithThisX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        if (!GetIsLineOfSightSectorClear(
                                GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        if (!GetIsLineOfSightSectorClear(
                                GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (CurrentYTile < LastYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile),
                                                     GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile),
                                                     GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd),
                                                     bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                     bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
        }
    }

    return true;
}

// The nearest hit along the line: every sector is searched, as fRatio (the hit's position along the line) keeps the
// nearest one, and colPoint and refEntityPtr are that hit's.
bool CWorld::ProcessLineOfSight(const CVector &vecStart, const CVector &vecEnd, CColPoint &colPoint,
                                CEntity *&refEntityPtr, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff)
{
    AdvanceCurrentScanCode();

    ms_iProcessLineNumCrossings = 0;
    refEntityPtr = NULL;

    int32 nStartX = CMaths::Floor(vecStart.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nStartY = CMaths::Floor(vecStart.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nEndX = CMaths::Floor(vecEnd.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nEndY = CMaths::Floor(vecEnd.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    float fRatio = 1.0f;

    if (nStartX == nEndX && nStartY == nEndY)
    {
        bool ret = ProcessLineOfSightSector(GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY),
                                            CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr, bCheckBuildings,
                                            bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff,
                                            bIgnoreSomeObjectsForCamera, bShootThroughStuff);
        return ret;
    }
    else if (nStartX == nEndX)
    {
        if (nStartY < nEndY)
        {
            for (int32 y = nStartY; y <= nEndY; y++)
            {
                ProcessLineOfSightSector(GetSector(nStartX, y), GetRepeatSector(nStartX, y), CColLine(vecStart, vecEnd),
                                         colPoint, fRatio, refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                         bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                         bShootThroughStuff);
            }
        }
        else
        {
            for (int32 y = nStartY; y >= nEndY; y--)
            {
                ProcessLineOfSightSector(GetSector(nStartX, y), GetRepeatSector(nStartX, y), CColLine(vecStart, vecEnd),
                                         colPoint, fRatio, refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                         bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                         bShootThroughStuff);
            }
        }
        return fRatio < 1.0f;
    }
    else if (nStartY == nEndY)
    {
        if (nStartX < nEndX)
        {
            for (int32 x = nStartX; x <= nEndX; x++)
            {
                ProcessLineOfSightSector(GetSector(x, nStartY), GetRepeatSector(x, nStartY), CColLine(vecStart, vecEnd),
                                         colPoint, fRatio, refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                         bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                         bShootThroughStuff);
            }
        }
        else
        {
            for (int32 x = nStartX; x >= nEndX; x--)
            {
                ProcessLineOfSightSector(GetSector(x, nStartY), GetRepeatSector(x, nStartY), CColLine(vecStart, vecEnd),
                                         colPoint, fRatio, refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                         bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                         bShootThroughStuff);
            }
        }
        return fRatio < 1.0f;
    }
    else
    {
        if (vecEnd.x > vecStart.x)
        {
            float DiCo = (vecEnd.y - vecStart.y) / (vecEnd.x - vecStart.x);

            int32 StartTileX = CMaths::Floor(vecStart.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 EndTileX = CMaths::Floor(vecEnd.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 CurrentYTile = CMaths::Floor(vecStart.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 LastYTile = CMaths::Floor(vecEnd.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

            float YWithThisX =
                vecStart.y + ((StartTileX + 1 - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE - vecStart.x) * DiCo;
            int32 NextYTile = CMaths::Floor(YWithThisX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX + 1; LoopXTile < EndTileX; LoopXTile++)
            {
                YWithThisX =
                    vecStart.y + ((LoopXTile + 1 - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE - vecStart.x) * DiCo;
                NextYTile = CMaths::Floor(YWithThisX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

                if (CurrentYTile < NextYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                                 CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                 bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                                 CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                 bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (CurrentYTile < LastYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
        }
        else
        {
            float DiCo = (vecEnd.y - vecStart.y) / (vecEnd.x - vecStart.x);

            int32 StartTileX = CMaths::Floor(vecStart.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 EndTileX = CMaths::Floor(vecEnd.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 CurrentYTile = CMaths::Floor(vecStart.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
            int32 LastYTile = CMaths::Floor(vecEnd.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

            float YWithThisX =
                vecStart.y + ((StartTileX - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE - vecStart.x) * DiCo;
            int32 NextYTile = CMaths::Floor(YWithThisX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX - 1; LoopXTile > EndTileX; LoopXTile--)
            {
                YWithThisX = vecStart.y + ((LoopXTile - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE - vecStart.x) * DiCo;
                NextYTile = CMaths::Floor(YWithThisX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

                if (CurrentYTile < NextYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                                 CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                 bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile),
                                                 CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                                 bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (CurrentYTile < LastYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile),
                                             CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies,
                                             bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
                }
            }
        }
    }

    return fRatio < 1.0f;
}

bool CWorld::ProcessLineOfSightSector(CSector &sector, CRepeatSector &rsector, const CColLine &line,
                                      CColPoint &colPoint, float &fCollisionRatio, CEntity *&refEntityPtr,
                                      bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                      bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera,
                                      bool bShootThroughStuff)
{
    float fRatio = fCollisionRatio;

    // The line test options only apply to some lists: the weapon spread to all but the buildings, dead peds and bikers
    // to the ped list. They're back as they were at the end.
    bool bDeadPeds = bIncludeDeadPeds;
    bool bBikers = bIncludeBikers;
    float fSpread = fWeaponSpreadRate;
    bIncludeDeadPeds = false;
    bIncludeBikers = false;

    fWeaponSpreadRate = 0.0f;

    if (bCheckBuildings)
    {
        ProcessLineOfSightSectorList(sector.GetOverlapBuildingPtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, false, bShootThroughStuff);
    }

    if (fSpread > 0.0f)
        fWeaponSpreadRate = fSpread;

    if (bCheckVehicles)
    {
        ProcessLineOfSightSectorList(rsector.GetOverlapVehiclePtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, false, bShootThroughStuff);
    }

    if (bCheckPeds)
    {
        if (bDeadPeds)
            bIncludeDeadPeds = true;
        if (bBikers)
            bIncludeBikers = true;
        ProcessLineOfSightSectorList(rsector.GetOverlapPedPtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, false, bShootThroughStuff);
        bIncludeDeadPeds = false;
        bIncludeBikers = false;
    }

    if (bCheckObjects)
    {
        ProcessLineOfSightSectorList(rsector.GetOverlapObjectPtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
    }

    if (bCheckDummies)
    {
        ProcessLineOfSightSectorList(sector.GetOverlapDummyPtrList(), line, colPoint, fRatio, refEntityPtr,
                                     bSeeThroughStuff, false, bShootThroughStuff);
    }

    bIncludeDeadPeds = bDeadPeds;
    bIncludeBikers = bBikers;

    if (fRatio < fCollisionRatio)
    {
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

bool CWorld::ProcessLineOfSightSectorList(CPtrList &list, const CColLine &line, CColPoint &colPoint,
                                          float &fCollisionRatio, CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                          bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff)
{
    float fRatio = fCollisionRatio;
    bool8 bProcessDeadPeds = false;
    bool8 bProcessBikers = false;
    CPtrNode *pNode = list.GetHeadPtr();

    CColPoint TempColPoint;
    bool bDoingCarTyres = false;
    CColModel TempCol;
    CCollisionData TempColData;
    CColSphere TempColSpheres[6];

    // A list holds one kind of entity, so its head tells which. Tyres are a col model of their own, of six spheres that
    // SetUpWheelColModel fills in for each vehicle.
    if (pNode && bIncludeCarTyres && ((CEntity *)pNode->GetPtr())->GetIsTypeVehicle())
    {
        bDoingCarTyres = true;
        TempCol.m_pColData = &TempColData;
        TempColData.m_pSphereArray = TempColSpheres;
        TempColData.m_nNoOfSpheres = 6;
        TempColData.m_nNoOfLines = 0;
        TempColData.m_nNoOfBoxes = 0;
        TempColData.m_nNoOfTriangles = 0;
    }

    if (pNode && bIncludeDeadPeds && ((CEntity *)pNode->GetPtr())->GetIsTypePed())
        bProcessDeadPeds = true;
    if (pNode && bIncludeBikers && ((CEntity *)pNode->GetPtr())->GetIsTypePed())
        bProcessBikers = true;

    while (pNode)
    {
        CEntity *pEntity8 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity8->GetScanCode() != GetCurrentScanCode() && pEntity8 != pIgnoreEntity &&
            (pEntity8->GetUsesCollision() || bProcessDeadPeds || bProcessBikers))
        {
            if (!(bIgnoreSomeObjectsForCamera && CameraToIgnoreThisObject(pEntity8)))
            {
                CColModel *pColModel;
                float fStoredRatio;

                pEntity8->SetScanCode(GetCurrentScanCode());
                fStoredRatio = fRatio;

                // A ped is tested against its animated spheres; the options reach peds with their collision off
                if (pEntity8->GetIsTypePed())
                {
                    if (pEntity8->GetUsesCollision() || ((CPed *)pEntity8)->m_pAttachToEntity ||
                        (bProcessDeadPeds && !((CPed *)pEntity8)->IsAlive()) ||
                        (bProcessBikers && ((CPed *)pEntity8)->m_nPedFlags.bTestForShotInVehicle))
                        pColModel = ((CPedModelInfo *)CModelInfo::GetModelInfo(pEntity8->m_nModelIndex))
                                        ->AnimatePedColModelSkinned((RpClump *)pEntity8->m_pRwObject);
                    else
                        pColModel = NULL;
                }
                else if (pEntity8->GetUsesCollision())
                    pColModel = &pEntity8->GetColModel();
                else
                    pColModel = NULL;

                CCollisionData *pColData = pColModel ? pColModel->GetCollisionData() : NULL;

                if (pColData)
                {
                    float fConeRadius = 0.0f;
                    // Weapon spread makes the shot a cone: the model grows by the cone's radius at the
                    // entity's distance while the line is tested, and shrinks back after
                    if (fWeaponSpreadRate > 0.0f)
                    {
                        fConeRadius = fWeaponSpreadRate * (pEntity8->GetPosition() - line.m_vecStart).Magnitude();
                        pColModel->m_boxBound.m_vecMin.x -= fConeRadius;
                        pColModel->m_boxBound.m_vecMin.y -= fConeRadius;
                        pColModel->m_boxBound.m_vecMin.z -= fConeRadius;
                        pColModel->m_boxBound.m_vecMax.x += fConeRadius;
                        pColModel->m_boxBound.m_vecMax.y += fConeRadius;
                        pColModel->m_boxBound.m_vecMax.z += fConeRadius;
                        pColModel->m_sphereBound.m_fRadius += fConeRadius;
                        for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
                            pColData->m_pSphereArray[i].m_fRadius += fConeRadius;
                    }

                    if (CCollision::ProcessLineOfSight(line, pEntity8->GetMatrix(), *pColModel, colPoint, fRatio,
                                                       bSeeThroughStuff, bShootThroughStuff) == true)
                    {
                        refEntityPtr = pEntity8;
                        ms_iProcessLineNumCrossings += CCollision::ms_iProcessLineNumCrossings;
                    }

                    if (fConeRadius > 0.0f)
                    {
                        pColModel->m_boxBound.m_vecMin.x += fConeRadius;
                        pColModel->m_boxBound.m_vecMin.y += fConeRadius;
                        pColModel->m_boxBound.m_vecMin.z += fConeRadius;
                        pColModel->m_boxBound.m_vecMax.x -= fConeRadius;
                        pColModel->m_boxBound.m_vecMax.y -= fConeRadius;
                        pColModel->m_boxBound.m_vecMax.z -= fConeRadius;
                        pColModel->m_sphereBound.m_fRadius -= fConeRadius;
                        for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
                            pColData->m_pSphereArray[i].m_fRadius -= fConeRadius;
                    }
                }

                if (bDoingCarTyres == true && ((CVehicle *)pEntity8)->SetUpWheelColModel(&TempCol) == true)
                {
                    if (CCollision::ProcessLineOfSight(line, pEntity8->GetMatrix(), TempCol, TempColPoint, fStoredRatio,
                                                       false, bShootThroughStuff) == true)
                    {
                        ms_iProcessLineNumCrossings += CCollision::ms_iProcessLineNumCrossings;

                        if (fStoredRatio < fRatio)
                        {
                            fRatio = fStoredRatio;
                            colPoint = TempColPoint;
                            refEntityPtr = pEntity8;
                        }
                        else
                        {
                            // A tyre behind what the shot hit still counts if it's on the side the shot comes
                            // from, and the shot comes in at least 30 degrees off the car's length
                            float fDotProdShot =
                                DotProduct(line.m_vecEnd - line.m_vecStart, pEntity8->GetMatrix().GetRight());
                            float fDotProdHit = DotProduct(TempColPoint.GetPosition() - pEntity8->GetPosition(),
                                                           pEntity8->GetMatrix().GetRight());
                            if ((fDotProdShot < 0.0f && fDotProdHit > 0.0f) ||
                                (fDotProdShot > 0.0f && fDotProdHit < 0.0f))
                            {
                                if (CMaths::Abs(fDotProdShot) / (line.m_vecEnd - line.m_vecStart).Magnitude() > 0.5f)
                                {
                                    fRatio = fStoredRatio;
                                    colPoint = TempColPoint;
                                    refEntityPtr = pEntity8;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    TempCol.m_pColData = NULL;

    if (fRatio < fCollisionRatio)
    {
        fCollisionRatio = fRatio;
        return true;
    }

    return false;
}

bool CWorld::ProcessVerticalLine(const CVector &vecStart, float zEnd, CColPoint &colPoint, CEntity *&refEntityPtr,
                                 bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                 bool bCheckDummies, bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly)
{
    AdvanceCurrentScanCode();

    ms_iProcessLineNumCrossings = 0;

    int32 nStartX = CMaths::Floor(vecStart.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nStartY = CMaths::Floor(vecStart.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    bool ret = ProcessVerticalLineSector(GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY),
                                         CColLine(vecStart, CVector(vecStart.x, vecStart.y, zEnd)), colPoint,
                                         refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects,
                                         bCheckDummies, bSeeThroughStuff, pStoredPoly);

    return ret;
}

bool CWorld::ProcessVerticalLine_FillGlobeColPoints(const CVector &vecStart, float zEnd, CEntity *&refEntityPtr,
                                                    bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                    bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                                    CStoredCollPoly *pStoredPoly)
{
    AdvanceCurrentScanCode();

    int32 nStartX = CMaths::Floor(vecStart.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nStartY = CMaths::Floor(vecStart.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    FilledColPointIndex = 0;

    return ProcessVerticalLineSector_FillGlobeColPoints(GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY),
                                                        CColLine(vecStart, CVector(vecStart.x, vecStart.y, zEnd)),
                                                        refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds,
                                                        bCheckObjects, bCheckDummies, bSeeThroughStuff, pStoredPoly);
}

bool CWorld::ProcessVerticalLineSector_FillGlobeColPoints(CSector &sector, CRepeatSector &rsector, const CColLine &Line,
                                                          CEntity *&refEntityPtr, bool bCheckBuildings,
                                                          bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                                          bool bCheckDummies, bool bSeeThroughStuff,
                                                          CStoredCollPoly *pStoredPoly)
{
    float fRatio = 1.0f;
    bool result = false;
    bool collided = false;

    if (bCheckBuildings)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(sector.GetOverlapBuildingPtrList(), Line,
                                                                  refEntityPtr, bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    if (bCheckVehicles)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(rsector.GetOverlapVehiclePtrList(), Line,
                                                                  refEntityPtr, bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    if (bCheckPeds)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(rsector.GetOverlapPedPtrList(), Line, refEntityPtr,
                                                                  bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    if (bCheckObjects)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(rsector.GetOverlapObjectPtrList(), Line, refEntityPtr,
                                                                  bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    if (bCheckDummies)
    {
        result = ProcessVerticalLineSectorList_FillGlobeColPoints(sector.GetOverlapDummyPtrList(), Line, refEntityPtr,
                                                                  bSeeThroughStuff, pStoredPoly);
        if (result)
            collided = true;
    }

    return collided;
}

bool CWorld::ProcessVerticalLineSector(CSector &sector, CRepeatSector &rsector, const CColLine &Line,
                                       CColPoint &colPoint, CEntity *&refEntityPtr, bool bCheckBuildings,
                                       bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                       bool bSeeThroughStuff, CStoredCollPoly *pStoredPoly)
{
    float fRatio = 1.0f;

    if (bCheckBuildings)
    {
        ProcessVerticalLineSectorList(sector.GetOverlapBuildingPtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckVehicles)
    {
        ProcessVerticalLineSectorList(rsector.GetOverlapVehiclePtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckPeds)
    {
        ProcessVerticalLineSectorList(rsector.GetOverlapPedPtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckObjects)
    {
        ProcessVerticalLineSectorList(rsector.GetOverlapObjectPtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckDummies)
    {
        ProcessVerticalLineSectorList(sector.GetOverlapDummyPtrList(), Line, colPoint, fRatio, refEntityPtr,
                                      bSeeThroughStuff, pStoredPoly);
    }

    return fRatio < 1.0f;
}

bool CWorld::ProcessVerticalLineSectorList(CPtrList &list, const CColLine &Line, CColPoint &colPoint,
                                           float &fCollisionRatio, CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                           CStoredCollPoly *pStoredPoly)
{
    float fRatio = fCollisionRatio;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity9 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity9->GetScanCode() != GetCurrentScanCode() && pEntity9->GetUsesCollision() &&
            pEntity9 != pIgnoreEntity)
        {
            pEntity9->SetScanCode(GetCurrentScanCode());

#ifdef SAMP_BUILD
            CBaseModelInfo *pMi9 = CModelInfo::GetModelInfo(pEntity9->GetModelIndex());
            if (!pMi9 || !pMi9->HasColModel())
                continue;
#endif
            if (CCollision::ProcessVerticalLine(Line, pEntity9->GetMatrix(), pEntity9->GetColModel(), colPoint, fRatio,
                                                bSeeThroughStuff, false, pStoredPoly))
            {
                refEntityPtr = pEntity9;
                ms_iProcessLineNumCrossings += CCollision::ms_iProcessLineNumCrossings;
            }
        }
    }

    if (fRatio < fCollisionRatio)
    {
        fCollisionRatio = fRatio;
        return true;
    }

    return false;
}

void CWorld::TriggerExplosion(const CVector &vecPosition, float fEffectRadius, float fImpulseMagnitude,
                              CEntity *pExplodingEntity, CEntity *pExplosionOwner, bool BlowUpQuick,
                              float DamagePercentage)
{
    int32 nLeft = CMaths::Floor((vecPosition.x - fEffectRadius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor((vecPosition.y - fEffectRadius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor((vecPosition.x + fEffectRadius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor((vecPosition.y + fEffectRadius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = GetRepeatSector(x, y);

            TriggerExplosionSectorList(rsector.GetOverlapVehiclePtrList(), vecPosition, fEffectRadius,
                                       fImpulseMagnitude, pExplodingEntity, pExplosionOwner, BlowUpQuick,
                                       DamagePercentage);
            TriggerExplosionSectorList(rsector.GetOverlapPedPtrList(), vecPosition, fEffectRadius, fImpulseMagnitude,
                                       pExplodingEntity, pExplosionOwner, BlowUpQuick, DamagePercentage);
            TriggerExplosionSectorList(rsector.GetOverlapObjectPtrList(), vecPosition, fEffectRadius, fImpulseMagnitude,
                                       pExplodingEntity, pExplosionOwner, BlowUpQuick, DamagePercentage);
        }
    }
}

void CWorld::TriggerExplosionSectorList(CPtrList &list, const CVector &vecPosition, float fEffectRadius,
                                        float fImpulseMagnitude, CEntity *pExplodingEntity, CEntity *pExplosionOwner,
                                        bool BlowUpQuick, float DamagePercentage)
{
    float LocalStrength;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CPhysical *pPhysical = (CPhysical *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        CVector vecPhysicalPosition = pPhysical->GetPosition();
        CVector vecDistance = pPhysical->GetPosition() - vecPosition;
        float fDistance = vecDistance.Magnitude();

        if (fDistance < fEffectRadius)
        {
            if (pPhysical->GetIsTypeObject())
            {
                ((CObject *)pPhysical)->TryToExplode();
            }

            if (!pPhysical->GetIgnoresExplosions())
            {
                if (!pPhysical->GetIsTypePed() || !((CPed *)pPhysical)->m_nPedFlags.bInVehicle)
                {
                    if (pPhysical->GetIsStatic())
                    {
                        if (pPhysical->GetIsTypeObject())
                        {
                            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass &&
                                (((CObject *)pPhysical)->m_pObjectInfo->m_fUprootLimit < fImpulseMagnitude ||
                                 pPhysical->GetModelIndex() == MI_FENCE || pPhysical->GetModelIndex() == MI_FENCE2))
                            {
                                if (CGlass::IsObjectGlass(pPhysical))
                                {
                                    CGlass::WindowRespondsToExplosion(pPhysical, vecPosition);
                                }
                                else
                                {
                                    pPhysical->SetIsStatic(false);
                                    pPhysical->AddToMovingList();

                                    if (pPhysical->GetModelIndex() == MI_FIRE_HYDRANT &&
                                        !((CObject *)pPhysical)->m_nObjectFlags.bHasExploded)
                                    {
                                        g_fx.TriggerWaterHydrant(pPhysical->GetPosition());
                                        ((CObject *)pPhysical)->m_nObjectFlags.bHasExploded = true;
                                    }
                                    else if (pPhysical->GetIsTypeObject() &&
                                             !((CObject *)pPhysical)->m_pObjectInfo->m_causesExplosion)
                                    {
                                        ((CObject *)pPhysical)->m_nObjectFlags.bHasExploded = true;
                                    }
                                }
                            }

                            if (pPhysical->m_nModelIndex == MI_ATM && pExplosionOwner == FindPlayerPed(-1))
                            {
                                // original bug: LocalStrength isn't set for this entity yet, so this is whatever the
                                // last entity left in it, or garbage for the first
                                ((CObject *)pPhysical)->m_fHealth -= 2.0f * LocalStrength;
                            }

                            if (pPhysical->GetIsStatic())
                            {
                                LocalStrength = MIN(2.0f * (fEffectRadius - fDistance) / fEffectRadius, 1.0f);
                                ((CObject *)pPhysical)
                                    ->ObjectDamage(LocalStrength * 300.0f, NULL, NULL, pExplosionOwner,
                                                   WEAPONTYPE_EXPLOSION);
                            }
                        }
                        else if (pPhysical->m_nFlags.bUsesCollision)
                        {
                            pPhysical->SetIsStatic(false);
                            pPhysical->AddToMovingList();
                        }
                    }

                    if (!pPhysical->GetIsStatic() && pPhysical->m_nFlags.bUsesCollision)
                    {
                        LocalStrength = MIN(2.0f * (fEffectRadius - fDistance) / fEffectRadius, 1.0f);
                        float fForce = LocalStrength * fImpulseMagnitude * (pPhysical->m_fMass / 1400.0f);

                        CVector vecForce = vecDistance / CMaths::Max(0.01f, fDistance);
                        if (vecForce.z < 0.0f)
                            vecForce.z = 0.0f;

                        if (pPhysical->GetIsTypeVehicle())
                        {
                            CVehicle *pVehicle = (CVehicle *)pPhysical;

                            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
                            {
                                if (pVehicle->pDriver)
                                {
                                    CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, vecForce, 0.0f, 0.0f,
                                                             WEAPONTYPE_EXPLOSION, 0, 0, NULL, true, false);
                                    pVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);

                                    int32 dir = pVehicle->pDriver->GetLocalDirection(CVector2D(vecForce));
                                    CWeapon::GenerateDamageEvent(pVehicle->pDriver, pVehicle, WEAPONTYPE_EXPLOSION,
                                                                 (int32)(LocalStrength * 1100.0f * DamagePercentage),
                                                                 PED_SPHERE_CHEST, dir);
                                }
                            }

                            if (pVehicle->GetStatus() == STATUS_SIMPLE)
                            {
                                CCarCtrl::SwitchVehicleToRealPhysics(pVehicle);
                            }

                            pVehicle->InflictDamage(pExplosionOwner, WEAPONTYPE_EXPLOSION,
                                                    LocalStrength * 1100.0f * DamagePercentage,
                                                    CVector(0.0f, 0.0f, 0.0f));

                            if (BlowUpQuick)
                            {
                                if (pVehicle->DelayedExplosion)
                                {
                                    pVehicle->DelayedExplosion = pVehicle->DelayedExplosion / 10 + 1;
                                }
                            }

                            // The force acts where a sphere around the explosion, reaching the car's origin, meets
                            // the car's box (both in the car's axes), not at the car's centre
                            CColSphere sphere;
                            sphere.Set(fDistance, Multiply3x3(-vecDistance, pVehicle->GetMatrix()), 0, 0, 255);
                            CColBox box;
                            box.Set(pVehicle->GetColModel().GetBoundBoxMin(), pVehicle->GetColModel().GetBoundBoxMax(),
                                    0, 0, 255);
                            float fDistanceSqr = 100000.0f;
                            CColPoint colPoint;

                            CVector vecApplyPoint(0.0f, 0.0f, 0.0f);
                            if (CCollision::ProcessSphereBox(sphere, box, colPoint, fDistanceSqr))
                            {
                                vecApplyPoint = Multiply3x3(pVehicle->GetMatrix(), colPoint.m_vecPosition);
                                vecForce = Multiply3x3(pVehicle->GetMatrix(), -colPoint.m_vecNormal);

                                if (vecForce.z < -0.2f)
                                    vecForce.z = -0.2f;
                                else if (vecForce.z < 0.2f && vecForce.z > 0.0f)
                                    vecForce.z += 0.2f;

                                fDistance = (vecApplyPoint + pVehicle->GetPosition() - vecPosition).Magnitude();
                                LocalStrength = CMaths::Min((fEffectRadius - fDistance) * 2.0f / fEffectRadius, 1.0f);

                                static float VEHICLE_EXPLOSION_THIS_EXPLODING_MULT = 0.2f;
                                if (pVehicle == pExplodingEntity)
                                    LocalStrength *= VEHICLE_EXPLOSION_THIS_EXPLODING_MULT;

                                static float VEHICLE_EXPLOSION_STD_MASS = 3000.0f;
                                LocalStrength = CMaths::Min(1.0f, pVehicle->m_fMass / VEHICLE_EXPLOSION_STD_MASS) *
                                                fImpulseMagnitude * LocalStrength;

                                float fDrag =
                                    DotProduct(pVehicle->GetSpeed(vecApplyPoint), vecForce) * pVehicle->m_fMass;
                                if (fDrag > LocalStrength * 3.0f)
                                {
                                    LocalStrength = CMaths::Max(0.0f, LocalStrength - fDrag);
                                }

                                vecForce *= LocalStrength;

                                if (!pVehicle->m_nPhysicalFlags.bInfiniteMass)
                                {
                                    pVehicle->ApplyForce(vecForce, vecApplyPoint, true);
                                }
                            }

                            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                            {
                                vecApplyPoint += pVehicle->GetPosition();
                                CVector vecNormal = -colPoint.m_vecNormal;

                                pVehicle->VehicleDamage(1000.0f, 0, pExplosionOwner, &vecApplyPoint, &vecNormal,
                                                        WEAPONTYPE_EXPLOSION);
                            }
                        }
                        else if (pPhysical->GetIsTypePed())
                        {
                            CPed *pPed = (CPed *)pPhysical;
                            int32 dir = pPed->GetLocalDirection(CVector2D(-vecForce.x, -vecForce.y));

                            if (pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                                pPed->m_pAttachToEntity->GetStatus() == STATUS_WRECKED)
                            {
                                CPedDamageResponseCalculator damageResponseCalculator(
                                    pExplosionOwner, 1000.0f, WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, false);
                                CEventDamage event(pExplosionOwner, CTimer::GetTimeInMilliseconds(),
                                                   WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, dir, false,
                                                   pPed->m_nPedFlags.bInVehicle);
                                if (event.AffectsPed(pPed))
                                {
                                    damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse,
                                                                                   true);
                                }
                                else
                                {
                                    event.m_pedDamageResponse.SetDamageCalculated();
                                }
                                pPed->GetPedIntelligence()->AddEvent(event, false);
                            }
                            else
                            {
                                if (pPed->m_pAttachToEntity == NULL)
                                {
                                    if (fForce > pPed->m_fMass * 0.25f)
                                        fForce = pPed->m_fMass * 0.25f;

                                    float fDrag = pPed->m_fMass * DotProduct(pPed->m_vecMoveSpeed, vecForce);
                                    if (fDrag > 2.0f * fForce)
                                    {
                                        fForce = CMaths::Max(0.0f, fForce - fDrag);
                                    }

                                    vecForce *= fForce;

                                    if (pPed->GetIsStanding() && pPed->GetUsesCollision())
                                    {
                                        vecForce.z += 4.0f;
                                        pPed->SetIsStanding(false);
                                    }
                                    else
                                    {
                                        vecForce.z += pPed->m_fMass * GRAVITY * CTimer::GetTimeStep();
                                    }

                                    pPed->ApplyMoveForce(vecForce);
                                }

                                CPedDamageResponseCalculator damageResponseCalculator(
                                    pExplosionOwner, LocalStrength * 250.0f, WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST,
                                    false);
                                CEventDamage event(pExplosionOwner, CTimer::GetTimeInMilliseconds(),
                                                   WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, dir, false,
                                                   pPed->m_nPedFlags.bInVehicle);
                                if (event.AffectsPed(pPed))
                                {
                                    damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse,
                                                                                   true);
                                }
                                else
                                {
                                    event.m_pedDamageResponse.SetDamageCalculated();
                                }
                                pPed->GetPedIntelligence()->AddEvent(event, false);
                            }

                            if (pExplosionOwner && pExplosionOwner->GetIsTypePed())
                            {
                                if (pPed->m_nPedType == PEDTYPE_COP)
                                {
                                    CCrime::ReportCrime(CRIME_SHOOT_COP, pPed, (CPed *)pExplosionOwner);
                                }
                                else
                                {
                                    CCrime::ReportCrime(CRIME_SHOOT_PED, pPed, (CPed *)pExplosionOwner);
                                }
                            }
                        }
                        else if (pPhysical->GetIsTypeObject())
                        {
                            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass &&
                                !pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
                            {
                                if (vecForce.z < 0.1f)
                                    vecForce.z = 0.2f;

                                float fDrag = pPhysical->m_fMass * DotProduct(pPhysical->m_vecMoveSpeed, vecForce);
                                if (fDrag > fForce * 4.0f)
                                {
                                    fForce = CMaths::Max(0.0f, fForce - fDrag);
                                }

                                vecForce *= fForce;
                                pPhysical->ApplyMoveForce(vecForce);

                                float fHeight = pPhysical->GetBoundRadius() * 0.5f;
                                CVector vecOffset(0.0f, 0.0f, fHeight);

                                vecForce *= CMaths::Min(1.0f, pPhysical->m_fTurnMass / pPhysical->m_fMass);
                                pPhysical->ApplyTurnForce(vecForce, vecOffset);
                            }

                            ((CObject *)pPhysical)
                                ->ObjectDamage(LocalStrength * 300.0f, NULL, NULL, pExplosionOwner,
                                               WEAPONTYPE_EXPLOSION);
                        }
                    }
                }
            }
        }
    }
}

void CWorld::CastShadow(float xmin, float ymin, float xmax, float ymax)
{
    int32 nLeft = MAX((int32)CMaths::Floor(xmin / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    int32 nBottom = MAX((int32)CMaths::Floor(ymin / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    int32 nRight = MIN((int32)CMaths::Floor(xmax / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_NUM_SECTORS_X);
    int32 nTop = MIN((int32)CMaths::Floor(ymax / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_NUM_SECTORS_Y);

    AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);

            CastShadowSectorList(sector.GetOverlapBuildingPtrList(), xmin, ymin, xmax, ymax);
        }
    }
}

void CWorld::CastShadowSectorList(CPtrList &list, float xmin, float ymin, float xmax, float ymax)
{
    // Nothing's cast here: the walk only stamps the entities
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity10 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity10->GetScanCode() != GetCurrentScanCode() && pEntity10->GetUsesCollision())
        {
            pEntity10->SetScanCode(GetCurrentScanCode());
        }
    }
}

void CWorld::ProcessForAnimViewer()
{
    CPtrNode *pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    CEntity *pEntity;

    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->m_nFlags.bRemoveFromWorld)
        {
            pEntity->UpdateAnim();
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();
        }
    }
}

float WORLD_PLAYER_SHIFT_DAMPING = 0.707f;

void CWorld::Process()
{
    CPtrNode *pNode;
    CEntity *pEntity;
    CObject *pObj;

    // Out of the global event group, into every ped's and group's own events
    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pPed = (CPed *)pEntity;
            GetEventGlobalGroup()->AddEventsToPed(pPed);
        }
    }

    for (int32 i = 0; i < CPedGroups::MAX_NUM_GROUPS; i++)
    {
        if (CPedGroups::ms_activeGroups[i])
        {
            CPedGroup *pPedGroup = &CPedGroups::ms_groups[i];
            GetEventGlobalGroup()->AddEventsToGroup(pPedGroup);
        }
    }

    CInformFriendsEventQueue::Process();

    CInformGroupEventQueue::Process();

    GetEventGlobalGroup()->Flush(false);

    // Every 64 frames
    if (EVERY_N_FRAMES(64))
        CReferences::PruneAllReferencesInWorld();

    // Only the cutscene's objects run, those in the world (on a sector's list)
    if (bProcessCutsceneOnly && CCutsceneMgr::IsCutsceneRunning())
    {
        CObject *pObject;
        for (int32 i = 0; i < 50; i++)
        {
            pObject = CCutsceneMgr::GetCutsceneObject(i);
            if (pObject && pObject->m_listEntryInfo.GetHeadPtr())
            {
                pObject->UpdateAnim();
                pObject->ProcessControl();
                pObject->ProcessCollision();
                pObject->UpdateRwMatrix();
                pObject->UpdateRwFrame();
            }
        }
        return;
    }

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->m_nFlags.bRemoveFromWorld)
            pEntity->UpdateAnim();
    }

    // A player's vehicle reads that player's pad while it's processed: PEDTYPE_PLAYER1 and 2 are 0 and 1, the HID
    // instances
    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->m_nFlags.bRemoveFromWorld)
        {
            RemoveEntityInsteadOfProcessingIt(pEntity);
        }
        else
        {
            if (pEntity->GetType() == ENTITY_TYPE_VEHICLE && ((CVehicle *)pEntity)->pDriver &&
                (((CVehicle *)pEntity)->pDriver->GetPedType() == PEDTYPE_PLAYER1 ||
                 ((CVehicle *)pEntity)->pDriver->GetPedType() == PEDTYPE_PLAYER2))
                CHID::SetInstanceIndex(((CVehicle *)pEntity)->pDriver->GetPedType());

            pEntity->ProcessControl();

            if (pEntity->GetType() == ENTITY_TYPE_VEHICLE && ((CVehicle *)pEntity)->pDriver &&
                (((CVehicle *)pEntity)->pDriver->GetPedType() == PEDTYPE_PLAYER1 ||
                 ((CVehicle *)pEntity)->pDriver->GetPedType() == PEDTYPE_PLAYER2))
                CHID::SetInstanceIndex(0);

            if (pEntity->GetIsStatic())
                ((CPhysical *)pEntity)->RemoveFromMovingList();
        }
    }

    // Again for the entities ProcessControl postponed, which it can't do this time
    bForceProcessControl = true;

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetWasPostponed())
        {
            if (pEntity->m_nFlags.bRemoveFromWorld)
            {
                RemoveEntityInsteadOfProcessingIt(pEntity);
            }
            else
            {
                pEntity->ProcessControl();

                if (pEntity->GetIsStatic())
                    ((CPhysical *)pEntity)->RemoveFromMovingList();
            }
        }
    }

    bForceProcessControl = false;

    pNode = ms_listObjectsWithControlCode.GetHeadPtr();
    while (pNode)
    {
        pObj = (CObject *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        pObj->ProcessControlLogic();
    }

    g_LoadMonitor.StartTimer(eCollision);

    // Collision: a pass with torque, up to four more without for what isn't in a safe position yet, and a last one that
    // marks those as stuck
    bNoMoreCollisionTorque = false;

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->GetIsInSafePosition())
        {
            pEntity->ProcessCollision();
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();
        }
    }

    bNoMoreCollisionTorque = true;

    for (int32 i = 0; i < 4; i++)
    {
        pNode = ms_listMovingEntityPtrs.GetHeadPtr();
        while (pNode)
        {
            pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            if (!pEntity->GetIsInSafePosition())
            {
                pEntity->ProcessCollision();
                pEntity->UpdateRwMatrix();
                pEntity->UpdateRwFrame();
            }
        }
    }

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->GetIsInSafePosition())
        {
            pEntity->SetIsStuck(true);
            pEntity->ProcessCollision();
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();

            if (!pEntity->GetIsInSafePosition())
                pEntity->SetIsStuck(true);
        }
    }

    // Then two passes pushing out what's still colliding. What the second can't free is stuck, and a player stuck there
    // also slows down
    bSecondShift = false;

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->GetIsInSafePosition())
        {
            pEntity->ProcessShift();
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();

            if (!pEntity->GetIsInSafePosition())
                pEntity->SetIsStuck(true);
        }
    }

    bSecondShift = true;

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->GetIsInSafePosition())
        {
            pEntity->ProcessShift();
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();

            if (!pEntity->GetIsInSafePosition())
            {
                pEntity->SetIsStuck(true);

                if (pEntity->TreatAsPlayerForCollisions())
                {
                    CPhysical *pPhysicalTemp = (CPhysical *)pEntity;
                    pPhysicalTemp->m_vecMoveSpeed *= CMaths::Pow(WORLD_PLAYER_SHIFT_DAMPING, CTimer::GetTimeStep());
                    pPhysicalTemp->ApplyMoveSpeed();
                    pPhysicalTemp->ApplyTurnSpeed();
                }
            }
        }
    }

    g_LoadMonitor.EndTimer(eCollision);

    CVehicleRecording::SaveOrRetrieveDataForThisFrame();

    g_ikChainMan.Update(CTimer::GetTimeStepInSeconds());

    ProcessAttachedEntities();

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pPed = (CPed *)pEntity;
            pPed->GetPedIntelligence()->ProcessAfterProcCol();

            if (pPed->m_pAttachToEntity)
            {
                pPed->m_pNOCollisionVehicle = pPed->m_pAttachToEntity;
                pPed->PositionAttachedPed();
                pPed->UpdateRwMatrix();
                pPed->UpdateRwFrame();
            }
        }
    }

    CMessages::Process();

    for (Int32 ndx = 0; ndx < 2; ndx++)
    {
        if (Players[ndx].pPed)
        {
            CHID::SetInstanceIndex(ndx);
            Players[ndx].Process(ndx);
        }
    }
    CHID::SetInstanceIndex(0);

    CPedScriptedTaskRecord::Process();

    CPedGroups::Process();

    // Each every 8 frames, on frames of their own
    if ((CTimer::m_FrameCounter & 7) == 1)
        RemoveFallenPeds();
    else if ((CTimer::m_FrameCounter & 7) == 5)
        RemoveFallenCars();
}

void CWorld::ProcessAttachedEntities()
{
    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->m_pAttachToEntity)
        {
            pVehicle->m_pNOCollisionVehicle = pVehicle->m_pAttachToEntity;
            pVehicle->PositionAttachedEntity();
            pVehicle->UpdateRwMatrix();
            pVehicle->UpdateRwFrame();
        }
    }

    CObjectPool &ObjPool = CPools::GetObjectPool();
    CObject *pObject;
    i = ObjPool.GetSize();
    while (i--)
    {
        pObject = ObjPool.GetSlot(i);

        if (pObject && pObject->m_pAttachToEntity)
        {
            // Out of the world while it moves, to land in the lists of the sectors it ends up in
            Remove(pObject);

            pObject->PositionAttachedEntity();
            pObject->UpdateRwMatrix();
            pObject->UpdateRwFrame();

            Add(pObject);
        }
    }
}

void CWorld::ProcessPedsAfterPreRender()
{
    if (CTimer::bSkipProcessThisFrame)
        return;

    CPtrNode *pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pPed = (CPed *)pEntity;
            pPed->GetPedIntelligence()->ProcessAfterPreRender();
        }
    }
}

// For when the scan code wraps (AdvanceCurrentScanCode), so that an old stamp can't pass for the new code
void CWorld::ClearScanCodes()
{
    for (int32 i = 0; i < WORLD_NUM_SECTORS; i++)
    {
        CSector &sector = ms_aSectors[i];

        CPtrNode *pNode = sector.GetOverlapBuildingPtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }

        pNode = sector.GetOverlapDummyPtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }
    }

    for (int32 i = 0; i < WORLD_NUM_REPEAT_SECTORS; i++)
    {
        CRepeatSector &rsector = ms_aRepeatSectors[i];

        CPtrNode *pNode = rsector.GetOverlapVehiclePtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }

        pNode = rsector.GetOverlapPedPtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }

        pNode = rsector.GetOverlapObjectPtrList().GetHeadPtr();
        while (pNode)
        {
            ((CEntity *)pNode->GetPtr())->SetScanCode(0);
            pNode = pNode->GetNextPtr();
        }
    }
}

bool CWorld::GetIsLineOfSightSectorClear(CSector &sector, CRepeatSector &rsector, const CColLine &line,
                                         bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                         bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera)
{
    if (bCheckBuildings)
    {
        if (!GetIsLineOfSightSectorListClear(sector.GetOverlapBuildingPtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    if (bCheckVehicles)
    {
        if (!GetIsLineOfSightSectorListClear(rsector.GetOverlapVehiclePtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    if (bCheckPeds)
    {
        if (!GetIsLineOfSightSectorListClear(rsector.GetOverlapPedPtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    if (bCheckObjects)
    {
        if (!GetIsLineOfSightSectorListClear(rsector.GetOverlapObjectPtrList(), line, bSeeThroughStuff,
                                             bIgnoreSomeObjectsForCamera))
            return false;
    }

    if (bCheckDummies)
    {
        if (!GetIsLineOfSightSectorListClear(sector.GetOverlapDummyPtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    return true;
}

bool CWorld::GetIsLineOfSightSectorListClear(CPtrList &list, const CColLine &line, bool bSeeThroughStuff,
                                             bool bIgnoreSomeObjectsForCamera)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity7 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity7->GetScanCode() != GetCurrentScanCode() && pEntity7->GetUsesCollision())
        {
            pEntity7->SetScanCode(GetCurrentScanCode());

            if (pEntity7 != pIgnoreEntity)
            {
                if (!(bIgnoreSomeObjectsForCamera && CameraToIgnoreThisObject(pEntity7)))
                {
#ifdef SAMP_BUILD
                    CBaseModelInfo *pMi7 = CModelInfo::GetModelInfo(pEntity7->GetModelIndex());
                    if (!pMi7 || !pMi7->HasColModel())
                        continue;
#endif
                    if (CCollision::TestLineOfSight(line, pEntity7->GetMatrix(), pEntity7->GetColModel(),
                                                    bSeeThroughStuff, false))
                        return false;
                }
            }
        }
    }

    return true;
}

void CWorld::FindObjectsInRange(const CVector &Coors, float Range, bool Dist2D, Int16 *pNum, Int16 MaxNum,
                                CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = CMaths::Floor((Coors.x - Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor((Coors.y - Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor((Coors.x + Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor((Coors.y + Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings == true)
            {
                FindObjectsInRangeSectorList(sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
            if (bCheckVehicles == true)
            {
                FindObjectsInRangeSectorList(rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
            if (bCheckPeds == true)
            {
                FindObjectsInRangeSectorList(rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
            if (bCheckObjects == true)
            {
                FindObjectsInRangeSectorList(rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
            if (bCheckDummies == true)
            {
                FindObjectsInRangeSectorList(sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                             ppResults);
            }
        }
    }
}

void CWorld::FindObjectsInRangeSectorList(CPtrList &list, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                          Int16 MaxNum, CEntity **ppResults)
{
    float Distance;
    CVector Diff;

    Range = Range * Range;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity11 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity11->GetScanCode() != GetCurrentScanCode())
        {
            pEntity11->SetScanCode(GetCurrentScanCode());

            Diff = Coors - pEntity11->GetPosition();

            if (Dist2D)
                Distance = Diff.Magnitude2DSqr();
            else
                Distance = Diff.MagnitudeSqr();

            if (Distance < Range && *pNum < MaxNum)
            {
                if (ppResults)
                    ppResults[*pNum] = pEntity11;

                (*pNum)++;
            }
        }
    }
}

void CWorld::FindObjectsOfTypeInRange(uint32 ModelIndx, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                      Int16 MaxNum, CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                      bool bCheckPeds, bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = CMaths::Floor((Coors.x - Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor((Coors.y - Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor((Coors.x + Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor((Coors.y + Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings == true)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
            if (bCheckVehicles == true)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
            if (bCheckPeds == true)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
            if (bCheckObjects == true)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
            if (bCheckDummies == true)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D,
                                                   pNum, MaxNum, ppResults);
            }
        }
    }
}

void CWorld::FindLodOfTypeInRange(uint32 ModelIndx, const CVector &Coors, float Range, bool Dist2D, Int16 *pNum,
                                  Int16 MaxNum, CEntity **ppResults)
{
    int32 nLeft = (Coors.x - Range) / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
    int32 nBottom = (Coors.y - Range) / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
    int32 nRight = (Coors.x + Range) / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
    int32 nTop = (Coors.y + Range) / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            FindObjectsOfTypeInRangeSectorList(ModelIndx, GetLodPtrList(x, y), Coors, Range, Dist2D, pNum, MaxNum,
                                               ppResults);
        }
    }
}

void CWorld::FindObjectsOfTypeInRangeSectorList(uint32 ModelIndx, CPtrList &list, const CVector &Coors, float Range,
                                                bool Dist2D, Int16 *pNum, Int16 MaxNum, CEntity **ppResults)
{
    float Distance;
    CVector Diff;

    Range = Range * Range;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity11 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity11->GetScanCode() != GetCurrentScanCode())
        {
            pEntity11->SetScanCode(GetCurrentScanCode());

            if (pEntity11->GetModelIndex() == ModelIndx)
            {
                Diff = Coors - pEntity11->GetPosition();

                if (Dist2D)
                    Distance = Diff.Magnitude2DSqr();
                else
                    Distance = Diff.MagnitudeSqr();

                if (Distance < Range && *pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity11;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindObjectsKindaColliding(const CVector &Coors, float Range, bool Dist2D, Int16 *pNum, Int16 MaxNum,
                                       CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                       bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = CMaths::Floor((Coors.x - Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor((Coors.y - Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor((Coors.x + Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor((Coors.y + Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings == true)
            {
                FindObjectsKindaCollidingSectorList(sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D, pNum,
                                                    MaxNum, ppResults);
            }
            if (bCheckVehicles == true)
            {
                FindObjectsKindaCollidingSectorList(rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D, pNum,
                                                    MaxNum, ppResults);
            }
            if (bCheckPeds == true)
            {
                FindObjectsKindaCollidingSectorList(rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                                    ppResults);
            }
            if (bCheckObjects == true)
            {
                FindObjectsKindaCollidingSectorList(rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D, pNum,
                                                    MaxNum, ppResults);
            }
            if (bCheckDummies == true)
            {
                FindObjectsKindaCollidingSectorList(sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D, pNum, MaxNum,
                                                    ppResults);
            }
        }
    }
}

void CWorld::FindObjectsKindaCollidingSectorList(CPtrList &list, const CVector &Coors, float Range, bool Dist2D,
                                                 Int16 *pNum, Int16 MaxNum, CEntity **ppResults)
{
    float Distance;
    CVector Diff;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity11 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity11->GetScanCode() != GetCurrentScanCode())
        {
            pEntity11->SetScanCode(GetCurrentScanCode());

            Diff = Coors - pEntity11->GetBoundCentre();

            if (Dist2D)
                Distance = Diff.Magnitude2D();
            else
                Distance = Diff.Magnitude();

            {
                float Temp = pEntity11->GetBoundRadius();
                if (Distance < pEntity11->GetBoundRadius() + Range)
                {
                    if (*pNum < MaxNum)
                    {
                        if (ppResults)
                            ppResults[*pNum] = pEntity11;

                        (*pNum)++;
                    }
                }
            }
        }
    }
}

void CWorld::FindObjectsIntersectingCube(const CVector &CoorsMin, const CVector &CoorsMax, Int16 *pNum, Int16 MaxNum,
                                         CEntity **ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                         bool bCheckPeds, bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = CMaths::Floor(CoorsMin.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor(CoorsMin.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor(CoorsMax.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor(CoorsMax.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings == true)
            {
                FindObjectsIntersectingCubeSectorList(sector.GetOverlapBuildingPtrList(), CoorsMin, CoorsMax, pNum,
                                                      MaxNum, ppResults);
            }
            if (bCheckVehicles == true)
            {
                FindObjectsIntersectingCubeSectorList(rsector.GetOverlapVehiclePtrList(), CoorsMin, CoorsMax, pNum,
                                                      MaxNum, ppResults);
            }
            if (bCheckPeds == true)
            {
                FindObjectsIntersectingCubeSectorList(rsector.GetOverlapPedPtrList(), CoorsMin, CoorsMax, pNum, MaxNum,
                                                      ppResults);
            }
            if (bCheckObjects == true)
            {
                FindObjectsIntersectingCubeSectorList(rsector.GetOverlapObjectPtrList(), CoorsMin, CoorsMax, pNum,
                                                      MaxNum, ppResults);
            }
            if (bCheckDummies == true)
            {
                FindObjectsIntersectingCubeSectorList(sector.GetOverlapDummyPtrList(), CoorsMin, CoorsMax, pNum, MaxNum,
                                                      ppResults);
            }
        }
    }
}

void CWorld::FindObjectsIntersectingCubeSectorList(CPtrList &list, const CVector &CoorsMin, const CVector &CoorsMax,
                                                   Int16 *pNum, Int16 MaxNum, CEntity **ppResults)
{
    CVector Diff;
    CEntity *pEntity;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            if (pEntity->GetPosition().x + pEntity->GetBoundRadius() >= CoorsMin.x &&
                pEntity->GetPosition().x - pEntity->GetBoundRadius() <= CoorsMax.x &&
                pEntity->GetPosition().y + pEntity->GetBoundRadius() >= CoorsMin.y &&
                pEntity->GetPosition().y - pEntity->GetBoundRadius() <= CoorsMax.y &&
                pEntity->GetPosition().z + pEntity->GetBoundRadius() >= CoorsMin.z &&
                pEntity->GetPosition().z - pEntity->GetBoundRadius() <= CoorsMax.z)
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindObjectsIntersectingAngledCollisionBox(const CBox &Box, const CMatrix &RotationOfBoxMatrix,
                                                       const CVector &BoxCentre, float MinX, float MinY, float MaxX,
                                                       float MaxY, Int16 *pNum, Int16 MaxNum, CEntity **ppResults,
                                                       bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                       bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft, nBottom, nRight, nTop;
    int32 y, x;

    nLeft = CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nBottom = CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nRight = CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nTop = CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (y = nBottom; y <= nTop; y++)
    {
        for (x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings == true)
            {
                FindObjectsIntersectingAngledCollisionBoxSectorList(
                    sector.GetOverlapBuildingPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            }
            if (bCheckVehicles == true)
            {
                FindObjectsIntersectingAngledCollisionBoxSectorList(
                    rsector.GetOverlapVehiclePtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            }
            if (bCheckPeds == true)
            {
                FindObjectsIntersectingAngledCollisionBoxSectorList(
                    rsector.GetOverlapPedPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            }
            if (bCheckObjects == true)
            {
                FindObjectsIntersectingAngledCollisionBoxSectorList(
                    rsector.GetOverlapObjectPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            }
            if (bCheckDummies == true)
            {
                FindObjectsIntersectingAngledCollisionBoxSectorList(
                    sector.GetOverlapDummyPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            }
        }
    }
}

void CWorld::FindObjectsIntersectingAngledCollisionBoxSectorList(CPtrList &list, const CBox &Box,
                                                                 const CMatrix &RotationOfBoxMatrix,
                                                                 const CVector &BoxCentre, Int16 *pNum, Int16 MaxNum,
                                                                 CEntity **ppResults)
{
    CEntity *pEntity;
    CColSphere Sphere;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            // The entity's bounding sphere, in the box's axes
            Sphere.m_vecCentre = pEntity->GetPosition();
            Sphere.m_fRadius = pEntity->GetBoundRadius();
            Sphere.m_vecCentre -= BoxCentre;

            Sphere.m_vecCentre = Multiply3x3(Sphere.m_vecCentre, RotationOfBoxMatrix);

            if (CCollision::TestSphereBox(Sphere, Box))
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindMissionEntitiesIntersectingCube(const CVector &CoorsMin, const CVector &CoorsMax, Int16 *pNum,
                                                 Int16 MaxNum, CEntity **ppResults, bool bCheckVehicles,
                                                 bool bCheckPeds, bool bCheckObjects)
{
    int32 nLeft = CMaths::Floor(CoorsMin.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor(CoorsMin.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor(CoorsMax.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor(CoorsMax.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckVehicles == true)
            {
                FindMissionEntitiesIntersectingCubeSectorList(rsector.GetOverlapVehiclePtrList(), CoorsMin, CoorsMax,
                                                              pNum, MaxNum, ppResults, true, false, false);
            }
            if (bCheckPeds == true)
            {
                FindMissionEntitiesIntersectingCubeSectorList(rsector.GetOverlapPedPtrList(), CoorsMin, CoorsMax, pNum,
                                                              MaxNum, ppResults, false, true, false);
            }
            if (bCheckObjects == true)
            {
                FindMissionEntitiesIntersectingCubeSectorList(rsector.GetOverlapObjectPtrList(), CoorsMin, CoorsMax,
                                                              pNum, MaxNum, ppResults, false, false, true);
            }
        }
    }
}

void CWorld::FindMissionEntitiesIntersectingCubeSectorList(CPtrList &list, const CVector &CoorsMin,
                                                           const CVector &CoorsMax, Int16 *pNum, Int16 MaxNum,
                                                           CEntity **ppResults, bool EntitiesAreVehicles,
                                                           bool EntitiesArePeds, bool EntitiesAreObjects)
{
    CVector Diff;
    CEntity *pEntity;
    Bool8 IsAMissionEntity;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            IsAMissionEntity = FALSE;
            if (EntitiesAreVehicles)
            {
                if (((CVehicle *)pEntity)->GetVehicleCreatedBy() == MISSION_VEHICLE)
                    IsAMissionEntity = TRUE;
            }
            else if (EntitiesArePeds)
            {
                if (((CPed *)pEntity)->GetCharCreatedBy() == MISSION_CHAR)
                    IsAMissionEntity = TRUE;
            }
            else
            {
                if (((CObject *)pEntity)->ObjectCreatedBy == MISSION_OBJECT ||
                    ((CObject *)pEntity)->ObjectCreatedBy == MISSION_BRAIN_OBJECT)
                    IsAMissionEntity = TRUE;
            }

            if (IsAMissionEntity)
            {
                if (pEntity->GetPosition().x + pEntity->GetBoundRadius() >= CoorsMin.x &&
                    pEntity->GetPosition().x - pEntity->GetBoundRadius() <= CoorsMax.x &&
                    pEntity->GetPosition().y + pEntity->GetBoundRadius() >= CoorsMin.y &&
                    pEntity->GetPosition().y - pEntity->GetBoundRadius() <= CoorsMax.y &&
                    pEntity->GetPosition().z + pEntity->GetBoundRadius() >= CoorsMin.z &&
                    pEntity->GetPosition().z - pEntity->GetBoundRadius() <= CoorsMax.z)
                {
                    if (*pNum < MaxNum)
                    {
                        if (ppResults)
                            ppResults[*pNum] = pEntity;

                        (*pNum)++;
                    }
                }
            }
        }
    }
}

CEntity *CWorld::FindNearestObjectOfType(Int32 ModelIndex, const CVector &Coors, float Range, bool Dist2D,
                                         bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                         bool bCheckDummies)
{
    int32 nLeft = CMaths::Floor((Coors.x - Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor((Coors.y - Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor((Coors.x + Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor((Coors.y + Range) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    AdvanceCurrentScanCode();

    CEntity *pResult = NULL;
    float NearestDist = Range;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings == true)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D,
                                                  &pResult, &NearestDist);
            }
            if (bCheckVehicles == true)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D,
                                                  &pResult, &NearestDist);
            }
            if (bCheckPeds == true)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D,
                                                  &pResult, &NearestDist);
            }
            if (bCheckObjects == true)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D,
                                                  &pResult, &NearestDist);
            }
            if (bCheckDummies == true)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D,
                                                  &pResult, &NearestDist);
            }
        }
    }

    return pResult;
}

void CWorld::FindNearestObjectOfTypeSectorList(Int32 ModelIndex, CPtrList &list, const CVector &Coors, float Range,
                                               bool Dist2D, CEntity **ppResult, float *pNearestDist)
{
    float Distance;
    CVector Diff;

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            if (pEntity->GetModelIndex() == ModelIndex || ModelIndex < 0)
            {
                Diff = Coors - pEntity->GetPosition();

                if (Dist2D)
                    Distance = Diff.Magnitude2D();
                else
                    Distance = Diff.Magnitude();

                if (Distance < *pNearestDist)
                {
                    *pNearestDist = Distance;
                    *ppResult = pEntity;
                }
            }
        }
    }
}

float CWorld::FindGroundZForCoord(float x, float y)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors.x = x;
    TestCoors.y = y;
    TestCoors.z = GROUND_PROBE_HEIGHT;

    ReturnValue = ProcessVerticalLine(TestCoors, -GROUND_PROBE_HEIGHT, TestColPoint, TestEntity, true, false, false,
                                      false, true, false, NULL);

    if (ReturnValue == false)
        return GROUND_Z_NOT_FOUND;

    return TestColPoint.m_vecPosition.z;
}

float CWorld::FindGroundZFor3DCoord(float x, float y, float z, bool *pBool, CEntity **ppEnt)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors = CVector(x, y, z);

    ReturnValue = ProcessVerticalLine(TestCoors, -GROUND_PROBE_HEIGHT, TestColPoint, TestEntity, true, false, false,
                                      false, false, false, NULL);

    if (ReturnValue == false)
    {
        if (pBool)
            *pBool = false;
        if (ppEnt)
            *ppEnt = NULL;
        return 0.0f;
    }
    else
    {
        if (pBool)
            *pBool = true;
        if (ppEnt)
            *ppEnt = TestEntity;
        return TestColPoint.m_vecPosition.z;
    }
}

// Up from the point: the first surface above it
float CWorld::FindRoofZFor3DCoord(float x, float y, float z, bool *pBool)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors = CVector(x, y, z);

    ReturnValue = ProcessVerticalLine(TestCoors, GROUND_PROBE_HEIGHT, TestColPoint, TestEntity, true, false, false,
                                      false, true, false, NULL);

    if (ReturnValue == false)
    {
        if (pBool)
            *pBool = false;
        return GROUND_Z_NOT_FOUND;
    }
    else
    {
        if (pBool)
            *pBool = true;
        return TestColPoint.m_vecPosition.z;
    }
}

// Up from below the world: the lowest surface at x, y
float CWorld::FindLowestZForCoord(float x, float y)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue = false;

    TestCoors.x = x;
    TestCoors.y = y;
    TestCoors.z = -GROUND_PROBE_HEIGHT;

    ReturnValue = ProcessVerticalLine(TestCoors, GROUND_PROBE_HEIGHT, TestColPoint, TestEntity, true, false, false,
                                      false, true, false, NULL);

    if (ReturnValue == false)
        return GROUND_Z_NOT_FOUND;

    return TestColPoint.m_vecPosition.z;
}

void CWorld::CheckBlockListIntegrity()
{
}

void CWorld::RemoveReferencesToDeletedObject(CEntity *pToBeDeletedEntity)
{
    CPedPool &PedPool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = PedPool.GetSize();
    while (i--)
    {
        pPed = PedPool.GetSlot(i);

        if (pPed && pPed != pToBeDeletedEntity)
        {
            pPed->RemoveRefsToEntity(pToBeDeletedEntity);

            if (pPed->m_pGroundPhysical == pToBeDeletedEntity)
                pPed->m_pGroundPhysical = NULL;
        }
    }

    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle != pToBeDeletedEntity)
        {
            pVehicle->RemoveRefsToEntity(pToBeDeletedEntity);
            pVehicle->RemoveRefsToVehicle(pToBeDeletedEntity);
        }
    }

    CObjectPool &ObjPool = CPools::GetObjectPool();
    CObject *pObject;
    i = ObjPool.GetSize();
    while (i--)
    {
        pObject = ObjPool.GetSlot(i);

        if (pObject && pObject != pToBeDeletedEntity)
        {
            pObject->RemoveRefsToEntity(pToBeDeletedEntity);
        }
    }
}

void CWorld::SetPedsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit)
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);

        if (pPed && pPed->GetPedState() != PED_DEAD && !pPed->m_nPedFlags.bInVehicle && !pPed->m_pFire &&
            !pPed->m_nPhysicalFlags.bNotDamagedByFlames)
        {
            if (ABS(pPed->GetPosition().z - CenterZ) < 5.0f)
            {
                float RadiusMultiplier = 1.0f;
                if (pPed == pCulprit)
                    RadiusMultiplier = 0.5f;

                if (ABS(pPed->GetPosition().x - CenterX) < Radius * RadiusMultiplier &&
                    ABS(pPed->GetPosition().y - CenterY) < Radius * RadiusMultiplier)
                {
                    if (!pCulprit || !pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer ||
                        (pCulprit->GetIsTypePed() && ((CPed *)pCulprit)->IsPlayer()))
                    {
                        gFireManager.StartFire(pPed, pCulprit, 0.8f, true, 7000, 2);
                    }
                }
            }
        }
    }
}

void CWorld::SetPedsChoking(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit)
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);

        if (pPed && pPed->GetPedState() != PED_DEAD && !pPed->m_nPedFlags.bInVehicle && !pPed->m_pFire &&
            !pPed->m_nPhysicalFlags.bNotDamagedByFlames && pPed->GetCharCreatedBy() != MISSION_CHAR)
        {
            if (ABS(pPed->GetPosition().z - CenterZ) < 5.0f && ABS(pPed->GetPosition().x - CenterX) < Radius &&
                ABS(pPed->GetPosition().y - CenterY) < Radius)
            {
                CVector teargasPos;
                teargasPos.x = pPed->GetPosition().x - CenterX;
                teargasPos.y = pPed->GetPosition().y - CenterY;
                int32 dir = pPed->GetLocalDirection(CVector2D(teargasPos));
                CWeapon::GenerateDamageEvent(pPed, pCulprit, WEAPONTYPE_TEARGAS, 1, PED_SPHERE_CHEST, dir);
            }
        }
    }
}

void CWorld::SetCarsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);

        if (pVehicle && pVehicle->GetStatus() != STATUS_WRECKED && !pVehicle->m_pFire &&
            !pVehicle->m_nPhysicalFlags.bNotDamagedByFlames)
        {
            if (ABS(pVehicle->GetPosition().z - CenterZ) < 5.0f && ABS(pVehicle->GetPosition().x - CenterX) < Radius &&
                ABS(pVehicle->GetPosition().y - CenterY) < Radius)
            {
                gFireManager.StartFire(pVehicle, pCulprit, 0.8f, true, 7000, 100);
            }
        }
    }
}

void CWorld::SetWorldOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity *pCulprit)
{
    CVector pos(CenterX, CenterY, CenterZ);

    CEntity *colEntity = TestSphereAgainstWorld(pos, Radius, NULL, true, false, false, true, false, false);

    if (colEntity)
    {
        if (gFireManager.GetNumFiresInRange(&pos, 2.0f) == 0)
        {
            gFireManager.StartFire(pos, 0.8f, true, NULL, 7000, 100, true);
        }
    }
}

// Paints the tags in reach, handing back the last one's facing in vecHitNormal: 0 if there was none, 1 if one was
// painted, 2 if one finished this frame.
int CWorld::SprayPaintWorld(CVector &vecPos, CVector &vecHitNormal, float fRadius, bool bFadeUp)
{
    CEntity *pFoundEntity;
    CEntity *ppResults[16];
    int16 nOldAlpha, nAlpha;
    int16 nNum, i;
    bool bHitSomething = false, bFinishedTaggingThisFrame = false;

    FindObjectsInRange(vecPos, fRadius, false, &nNum, 15, ppResults, true, false, false, false, false);

    for (i = 0; i < nNum; i++)
    {
        if (CTagManager::IsTag(ppResults[i]) == true)
        {
            vecHitNormal = ppResults[i]->GetMatrix().GetForward();

            nOldAlpha = CTagManager::GetAlpha(ppResults[i]);
            // original bug: nAlpha is never set when bFadeUp is false (ShotInfo.cpp, the only caller here, passes true)
            if (bFadeUp == true)
                nAlpha = MIN(nOldAlpha + 8, 255);

            if (nOldAlpha != 255 && nAlpha == 255)
                bFinishedTaggingThisFrame = true;

            CTagManager::SetAlpha(ppResults[i], nAlpha);

            bHitSomething = true;
        }
    }

    if (bFinishedTaggingThisFrame)
        return 2;

    return bHitSomething;
}

void CWorld::RemoveFallenPeds()
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);

        if (pPed)
        {
            // Fell through the world: random peds go, the others are put back
            if (pPed->GetPosition().z < -100.0f)
            {
                if (pPed->GetCharCreatedBy() == RANDOM_CHAR && !pPed->IsPlayer())
                {
                    CPopulation::RemovePed(pPed);
                }
                else
                {
                    // SetMoveSpeed in both branches: the original tail-merges the teleport branch into the other one's
                    // call, and the inlined SetMoveSpeed it keeps is on line 4071, before the Teleport (4075), so it
                    // isn't one call after the if/else as in RemoveFallenCars (4118, after its Teleport on 4116)
                    CNodeAddress NearestNode = ThePaths.FindNodeClosestToCoors(pPed->GetPosition(), 1, 999999.9f, false,
                                                                               false, false, false, false);
                    if (NearestNode.IsEmpty())
                    {
                        pPed->GetMatrix().tz = -95.0f;
                        pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                    }
                    else
                    {
                        pPed->Teleport(CVector(ThePaths.FindNodePointer(NearestNode)->GetCoors().x,
                                               ThePaths.FindNodePointer(NearestNode)->GetCoors().y,
                                               ThePaths.FindNodePointer(NearestNode)->GetCoors().z + 2.0f),
                                       false);
                        pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                    }
                }
            }
        }
    }
}

void CWorld::RemoveFallenCars()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);

        if (pVehicle)
        {
            // Fell through the world: the cars that matter are put back, random and parked ones go
            if (pVehicle->GetPosition().z < -100.0f)
            {
                if ((pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE &&
                     !pVehicle->m_nPhysicalFlags.bRenderScorched) ||
                    FindPlayerVehicle(-1, false) == pVehicle || (pVehicle->pDriver && pVehicle->pDriver->IsPlayer()))
                {
                    CNodeAddress NearestNode = ThePaths.FindNodeClosestToCoors(pVehicle->GetPosition(), 0, 999999.9f,
                                                                               false, false, false, false, false);
                    if (NearestNode.IsEmpty())
                    {
                        pVehicle->Teleport(CVector(pVehicle->GetPosition().x, pVehicle->GetPosition().y, 0.0f), true);
                    }
                    else
                    {
                        pVehicle->Teleport(CVector(ThePaths.FindNodePointer(NearestNode)->GetCoors().x,
                                                   ThePaths.FindNodePointer(NearestNode)->GetCoors().y,
                                                   ThePaths.FindNodePointer(NearestNode)->GetCoors().z + 3.0f),
                                           true);
                    }
                    pVehicle->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                }
                else if (pVehicle->GetVehicleCreatedBy() == RANDOM_VEHICLE ||
                         pVehicle->GetVehicleCreatedBy() == PARKED_VEHICLE)
                {
                    Remove(pVehicle);
                    delete pVehicle;
                }
            }
        }
    }
}

void CWorld::RepositionCertainDynamicObjects()
{
    CDummyPool &DummyPool = CPools::GetDummyPool();
    CDummy *pDummy;
    Int32 i = DummyPool.GetSize();
    while (i--)
    {
        pDummy = DummyPool.GetSlot(i);

        if (pDummy)
            RepositionOneObject(pDummy);
    }
}

// Drops street furniture to the ground under it, its col model's bottom on the ground. Street lights are measured
// from their lowest col box or sphere, not their position, and buoys float.
void CWorld::RepositionOneObject(CEntity *pEntity)
{
    if (pEntity->GetModelIndex() == MI_PARKINGMETER || pEntity->GetModelIndex() == MI_PHONEBOOTH1 ||
        pEntity->GetModelIndex() == MI_WASTEBIN || pEntity->GetModelIndex() == MI_BIN ||
        pEntity->GetModelIndex() == MI_POSTBOX1 || pEntity->GetModelIndex() == MI_NEWSSTAND ||
        pEntity->GetModelIndex() == MI_TRAFFICCONE || pEntity->GetModelIndex() == MI_DUMP1 ||
        pEntity->GetModelIndex() == MI_ROADWORKBARRIER1 || pEntity->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR1 ||
        pEntity->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR2 || pEntity->GetModelIndex() == MI_BUSSIGN1 ||
        pEntity->GetModelIndex() == MI_NOPARKINGSIGN1 || pEntity->GetModelIndex() == MI_PHONESIGN ||
        pEntity->GetModelIndex() == MI_FIRE_HYDRANT || pEntity->GetModelIndex() == MI_BOLLARDLIGHT ||
        pEntity->GetModelIndex() == MI_PARKTABLE || pEntity->GetModelIndex() == MI_PARKINGMETER2 ||
        pEntity->GetModelIndex() == MI_TELPOLE02 || pEntity->GetModelIndex() == MI_PARKBENCH ||
        pEntity->GetModelIndex() == MI_BARRIER1 ||
        ((CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex()))->GetIsAnyTree())
    {
        float ObjectHeight = CModelInfo::GetColModel(pEntity->GetModelIndex()).m_boxBound.m_vecMax.z -
                             CModelInfo::GetColModel(pEntity->GetModelIndex()).m_boxBound.m_vecMin.z;
        ObjectHeight = MAX(ObjectHeight, 2.0f);

        pEntity->GetMatrix().tz = FindGroundZFor3DCoord(pEntity->GetMatrix().tx, pEntity->GetMatrix().ty,
                                                        pEntity->GetMatrix().tz + ObjectHeight, NULL, NULL) -
                                  CModelInfo::GetColModel(pEntity->GetModelIndex()).m_boxBound.m_vecMin.z;
        pEntity->UpdateRwMatrix();
        pEntity->UpdateRwFrame();
    }
    else if (pEntity->GetModelIndex() == MI_SINGLESTREETLIGHTS1 || pEntity->GetModelIndex() == MI_SINGLESTREETLIGHTS2 ||
             pEntity->GetModelIndex() == MI_SINGLESTREETLIGHTS3 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_MIAMI ||
             pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_VEGAS ||
             pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_TWOVERTICAL ||
             pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_3 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_4 ||
             pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_5 || pEntity->GetModelIndex() == MI_MLAMPPOST ||
             pEntity->GetModelIndex() == MI_STREETLAMP1 || pEntity->GetModelIndex() == MI_STREETLAMP2)
    {
        float ObjectHeight = CModelInfo::GetColModel(pEntity->GetModelIndex()).m_boxBound.m_vecMax.z -
                             CModelInfo::GetColModel(pEntity->GetModelIndex()).m_boxBound.m_vecMin.z;
        ObjectHeight = MAX(ObjectHeight, 2.0f);

        CVector vecBestPos = pEntity->GetPosition();
        CColModel *pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
        CCollisionData *pColData = pColModel->GetCollisionData();
        if (pColData)
        {
            if (pColData->m_nNoOfBoxes == 1)
            {
                vecBestPos.x = (pColData->m_pBoxArray[0].m_vecMin.x + pColData->m_pBoxArray[0].m_vecMax.x) * 0.5f;
                vecBestPos.y = (pColData->m_pBoxArray[0].m_vecMin.y + pColData->m_pBoxArray[0].m_vecMax.y) * 0.5f;
                vecBestPos.z = pColData->m_pBoxArray[0].m_vecMin.z;
                vecBestPos = pEntity->GetMatrix() * vecBestPos;
            }
            else if (pColData->m_nNoOfSpheres > 0)
            {
                vecBestPos.z = 1000.0f;
                for (int32 n = 0; n < pColData->m_nNoOfSpheres; n++)
                {
                    if (pColData->m_pSphereArray[n].m_vecCentre.z < vecBestPos.z)
                        vecBestPos = pColData->m_pSphereArray[n].m_vecCentre;
                }

                if (vecBestPos.z < 1000.0f)
                    vecBestPos = pEntity->GetMatrix() * vecBestPos;
            }

            pEntity->GetMatrix().tz =
                FindGroundZFor3DCoord(vecBestPos.x, vecBestPos.y, pEntity->GetMatrix().tz + ObjectHeight, NULL, NULL) -
                CModelInfo::GetColModel(pEntity->GetModelIndex()).m_boxBound.m_vecMin.z;
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();
        }
    }

    if (pEntity->GetModelIndex() == MI_BUOY)
    {
        // What picked the level isn't in this build: the ground test's results go unused and the level ends up a
        // constant (the initial values, assignments and block are the DWARF's: its location lists, cCol's scope)
        bool bOnGround = false;
        float fWaterLevel = 0.0f;
        float fGroundLevel = -100.0f;

        fGroundLevel = FindGroundZFor3DCoord(pEntity->GetMatrix().tx, pEntity->GetMatrix().ty,
                                             pEntity->GetMatrix().tz + 2.0f, &bOnGround, NULL);

        fWaterLevel = 6.0f;

        {
            CColModel &cCol = CModelInfo::GetColModel(pEntity->GetModelIndex());

            pEntity->GetMatrix().tz = fWaterLevel - 0.5f * (cCol.GetBoundBoxMax().z - cCol.GetBoundBoxMin().z) +
                                      0.2f * (cCol.GetBoundBoxMax().z - cCol.GetBoundBoxMin().z);
        }
    }
}

void CWorld::UseDetonator(CEntity *pUser)
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    Int32 i = VehiclePool.GetSize();
    Int16 Count = 0;
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);

        if (pVeh)
        {
            if (pVeh->BombOnBoard == 3 /* remote */ && pVeh->pBombOwner == pUser)
            {
                pVeh->BombOnBoard = 0;
                pVeh->DelayedExplosion = 500;
                pVeh->pDelayedExplosionInflictor = pUser;
                if (pUser)
                    REGREF(pUser, &pVeh->pDelayedExplosionInflictor);
            }
        }
    }

    CProjectileInfo::RemoveDetonatorProjectiles();
}

CEntity *CWorld::TestSphereAgainstWorld(CVector Coors, float Radius, CEntity *pException, bool bCheckBuildings,
                                        bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                        bool bCamIgnoreCertainObjects)
{
    CEntity *pColEnt;
    int32 nLeft = CMaths::Floor((Coors.x - Radius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor((Coors.y - Radius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor((Coors.x + Radius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor((Coors.y + Radius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = GetSector(x, y);
            CRepeatSector &rsector = GetRepeatSector(x, y);

            if (bCheckBuildings == true)
            {
                pColEnt =
                    TestSphereAgainstSectorList(sector.GetOverlapBuildingPtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckVehicles == true)
            {
                pColEnt =
                    TestSphereAgainstSectorList(rsector.GetOverlapVehiclePtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckPeds == true)
            {
                pColEnt = TestSphereAgainstSectorList(rsector.GetOverlapPedPtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckObjects == true)
            {
                pColEnt = TestSphereAgainstSectorList(rsector.GetOverlapObjectPtrList(), Coors, Radius, pException,
                                                      bCamIgnoreCertainObjects);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckDummies == true)
            {
                pColEnt =
                    TestSphereAgainstSectorList(sector.GetOverlapDummyPtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
        }
    }

    return NULL;
}

CColPoint gaTempSphereColPoints[32];

CEntity *CWorld::TestSphereAgainstSectorList(CPtrList &list, CVector Coors, float Radius, CEntity *pException,
                                             bool bCamIgnoreCertainObjects)
{
    float Distance;
    CVector Diff;
    int32 NumCols;
    CMatrix OurMat;
    CColModel OurColModel;
    CCollisionData OurColData;
    CColSphere OurColSphere;

    // The sphere as a col model of one sphere at Coors, for ProcessColModels
    OurColModel.m_sphereBound.m_vecCentre.x = 0.0f;
    OurColModel.m_sphereBound.m_vecCentre.y = 0.0f;
    OurColModel.m_sphereBound.m_vecCentre.z = 0.0f;
    OurColModel.m_sphereBound.m_fRadius = Radius;

    OurColModel.m_pColData = &OurColData;

    OurColModel.m_boxBound.m_vecMin.x = -Radius;
    OurColModel.m_boxBound.m_vecMin.y = -Radius;
    OurColModel.m_boxBound.m_vecMin.z = -Radius;
    OurColModel.m_boxBound.m_vecMax.x = Radius;
    OurColModel.m_boxBound.m_vecMax.y = Radius;
    OurColModel.m_boxBound.m_vecMax.z = Radius;

    OurColSphere.m_vecCentre = CVector(0.0f, 0.0f, 0.0f);
    OurColSphere.m_fRadius = Radius;

    OurColData.m_nNoOfSpheres = 1;
    OurColData.m_pSphereArray = &OurColSphere;

    OurMat.SetTranslate(Coors);

    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            // One condition over two lines, the body one level deeper (the line table's `&&` columns, the camera
            // test on the next line, the final branch at the condition's start). The original has lines its
            // closing braces don't need after this block, and puts the loop's latch right after the scan-code
            // test: the `else continue;` (through pEntity's lifetime cleanup) makes this test's false edge the
            // loop header's oldest one, so LoopSimplify puts the backedge block after it (#639)
            if (pEntity != pException && pEntity->GetUsesCollision() &&
                !(bCamIgnoreCertainObjects && CameraToIgnoreThisObject(pEntity)))
            {
                Diff = Coors - pEntity->GetBoundCentre();
                Distance = Diff.Magnitude();

                if (Distance < pEntity->GetBoundRadius() + Radius)
                {
#ifdef SAMP_BUILD
                    CBaseModelInfo *pMiSph = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                    if (!pMiSph || !pMiSph->HasColModel())
                        continue;
#endif
                    NumCols =
                        CCollision::ProcessColModels(OurMat, OurColModel, pEntity->GetMatrix(), pEntity->GetColModel(),
                                                     gaTempSphereColPoints, NULL, NULL, false);
                    if (NumCols)
                    {
                        OurColModel.m_pColData = NULL;
                        return pEntity;
                    }
                }
            }
            else
                continue;
        }
    }

    OurColModel.m_pColData = NULL;
    return NULL;
}

// Every hit along the line goes in gaTempSphereColPoints (FilledColPointIndex counts them, up to 32), not just the
// nearest: after a hit the entity's scan code is put back and the test runs on from just past the hit, until the line
// ends or the entity has no more. refEntityPtr and pStoredPoly aren't used.
bool CWorld::ProcessVerticalLineSectorList_FillGlobeColPoints(CPtrList &list, const CColLine &Line,
                                                              CEntity *&refEntityPtr, bool bSeeThroughStuff,
                                                              CStoredCollPoly *pStoredPoly)
{
    float fCollisionRatio = 1.0f;
    CColPoint colPoint;
    CPtrNode *pNode = list.GetHeadPtr();
    CColLine LocalLine = Line;
    bool KeepUsingThisEntity = false;
    CEntity *pEntity9 = NULL;
    int Sign = -1;

    if (LocalLine.m_vecEnd.z - LocalLine.m_vecStart.z >= 0.0f)
        Sign = 1;

    while (pNode || KeepUsingThisEntity)
    {
        if (!KeepUsingThisEntity)
        {
            pEntity9 = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            LocalLine = Line;
        }
        KeepUsingThisEntity = false;

        if (pEntity9->GetScanCode() != GetCurrentScanCode() && pEntity9->GetUsesCollision())
        {
            pEntity9->SetScanCode(GetCurrentScanCode());
            fCollisionRatio = 1.0f;
#ifdef SAMP_BUILD
            CBaseModelInfo *pMi9g = CModelInfo::GetModelInfo(pEntity9->GetModelIndex());
            if (!pMi9g || !pMi9g->HasColModel())
                continue;
#endif
            if (CCollision::ProcessVerticalLine(LocalLine, pEntity9->GetMatrix(), pEntity9->GetColModel(), colPoint,
                                                fCollisionRatio, bSeeThroughStuff, false, NULL))
            {
                if (FilledColPointIndex < 32)
                {
                    LocalLine.m_vecStart = colPoint.m_vecPosition;
                    if (Sign > 0)
                    {
                        if (LocalLine.m_vecEnd.z - LocalLine.m_vecStart.z > 0.0f)
                        {
                            pEntity9->SetScanCode(GetCurrentScanCode() - 1);
                            gaTempSphereColPoints[FilledColPointIndex] = colPoint;
                            FilledColPointIndex++;
                            KeepUsingThisEntity = true;
                        }
                    }
                    else
                    {
                        if (LocalLine.m_vecEnd.z - LocalLine.m_vecStart.z < 0.0f)
                        {
                            pEntity9->SetScanCode(GetCurrentScanCode() - 1);
                            gaTempSphereColPoints[FilledColPointIndex] = colPoint;
                            FilledColPointIndex++;
                            KeepUsingThisEntity = true;
                        }
                    }

                    LocalLine.m_vecStart.z += Sign * 0.1f;
                }
            }
        }
    }

    return FilledColPointIndex > 0;
}

static UInt32 MIs[110];

// The printing is gone: all that's left keeps MIs up to date
void CWorld::PrintCarChanges()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    Int32 i = VehiclePool.GetSize();
    Int16 Count = 0;
    UInt32 MINow;
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);

        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            MINow = pVeh->GetModelIndex();
        else
            MINow = 0;

        if (MINow != MIs[i])
            MIs[i] = MINow;
    }
}

void CWorld::RemoveStaticObjects()
{
    CPtrNode *pNode;
    CPtrNode *pNextNode;

    for (int32 i = 0; i < 14400; i++)
    {
        CSector &sector = ms_aSectors[i];

        pNode = sector.GetOverlapBuildingPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapDummyPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }

        sector.GetOverlapBuildingPtrList().Flush();
        sector.GetOverlapDummyPtrList().Flush();
    }

    for (int32 i = 0; i < 256; i++)
    {
        CRepeatSector &rsector = ms_aRepeatSectors[i];

        pNode = rsector.GetOverlapObjectPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity *)pNode->GetPtr());
            delete (CEntity *)pNode->GetPtr();
            pNode = pNextNode;
        }
    }
}

void CWorld::TestForBuildingsOnTopOfEachOther()
{
}

// The comparison is compiled out: only the walk over the pairs is left
void CWorld::TestForBuildingsOnTopOfEachOther(CPtrList &list)
{
    CPtrNode *pNode = list.GetHeadPtr();
    CPtrNode *pCompare;

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        CVector posn = pEntity->GetPosition();

        pCompare = pNode->GetNextPtr();
        while (pCompare)
        {
            CEntity *pEntity2 = (CEntity *)pCompare->GetPtr();
            CVector posn2 = pEntity2->GetPosition();

            pCompare = pCompare->GetNextPtr();
        }

        pNode = pNode->GetNextPtr();
    }
}

// A debug check: nothing reads the counts
void CWorld::TestForUnusedModels()
{
    int32 modelCounts[20000];

    for (int32 i = 0; i < 20000; i++)
        modelCounts[i] = 0;

    AdvanceCurrentScanCode();

    for (int32 y = 0; y < WORLD_NUM_SECTORS_Y; y++)
    {
        for (int32 x = 0; x < WORLD_NUM_SECTORS_X; x++)
        {
            CSector &sector = GetSector(x, y);
            TestForUnusedModels(sector.GetOverlapBuildingPtrList(), modelCounts);
            TestForUnusedModels(sector.GetOverlapDummyPtrList(), modelCounts);
        }
    }
}

void CWorld::TestForUnusedModels(CPtrList &list, int32 *modelCounts)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());
            modelCounts[pEntity->GetModelIndex()]++;
        }

        pNode = pNode->GetNextPtr();
    }
}

void CWorld::RemoveEntityInsteadOfProcessingIt(CEntity *pEntityToRemove)
{
    if (pEntityToRemove->GetType() == ENTITY_TYPE_PED)
    {
        if (FindPlayerPed(-1) == pEntityToRemove)
            Remove(pEntityToRemove);
        else
            CPopulation::RemovePed((CPed *)pEntityToRemove);
    }
    else
    {
        Remove(pEntityToRemove);
        delete pEntityToRemove;
    }
}

void CWorld::ClearExcitingStuffFromArea(const CVector &Centre, float Radius, Bool8 bRemoveProjectiles)
{
    int32 nPoolSize;
    int32 loop;
    float DistSqr;
    CVector vecPos;
    CPed *pPed;
    CPedPool &pPedPool = CPools::GetPedPool();
    CVehicle *pVehicle;
    CVehiclePool &pVehPool = CPools::GetVehiclePool();
    CDummyPool &pDummyPool = CPools::GetDummyPool();
    CDummy *pDummy;

    nPoolSize = pPedPool.GetSize();
    for (loop = 0; loop < nPoolSize; loop++)
    {
        pPed = pPedPool.GetSlot(loop);

        if (pPed)
        {
            if (!pPed->IsPlayer() && pPed->CanBeDeleted())
            {
                vecPos = pPed->GetPosition();
                DistSqr = (vecPos.x - Centre.x) * (vecPos.x - Centre.x) + (vecPos.y - Centre.y) * (vecPos.y - Centre.y);

                if (DistSqr < Radius * Radius)
                {
                    CPedGroup *pPlayerGroup = CPedGroups::GetPedsGroup(FindPlayerPed(-1));
                    if (!pPlayerGroup || !pPlayerGroup->GetGroupMembership()->IsFollower(pPed))
                        CPopulation::RemovePed(pPed);
                }
            }
        }
    }

    nPoolSize = pVehPool.GetSize();
    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
        {
            bool bIsInPlayerGroup = false;
            CPedGroup *pPlayerGroup = CPedGroups::GetPedsGroup(FindPlayerPed(-1));
            int i;
            for (i = 0; i < pVehicle->m_nMaxPassengers; i++)
            {
                CPed *pPassenger = pVehicle->pPassengers[i];
                if (pPlayerGroup && pPassenger && pPlayerGroup->GetGroupMembership()->IsFollower(pPassenger))
                {
                    bIsInPlayerGroup = true;
                    break;
                }
            }

            // Stays: a car with the player's followers in it, or a boat the player's standing on
            if (!bIsInPlayerGroup)
            {
                if (FindPlayerPed(-1)->m_pEntityStandingOn != pVehicle ||
                    pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
                {
                    vecPos = pVehicle->GetPosition();
                    DistSqr =
                        (vecPos.x - Centre.x) * (vecPos.x - Centre.x) + (vecPos.y - Centre.y) * (vecPos.y - Centre.y);

                    if (DistSqr < Radius * Radius)
                    {
                        if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                        {
                            if (!CGarages::IsPointWithinHideOutGarage(pVehicle->GetPosition()))
                            {
                                if (pVehicle->pDriver)
                                {
                                    CPopulation::RemovePed(pVehicle->pDriver);
                                    TIDYREF(pVehicle->pDriver, (CEntity **)&pVehicle->pDriver);
                                    pVehicle->pDriver = NULL;
                                }

                                for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
                                {
                                    if (pVehicle->pPassengers[i])
                                    {
                                        CPed *pTempPed = pVehicle->pPassengers[i];
                                        pVehicle->RemovePassenger(pTempPed);
                                        CPopulation::RemovePed(pTempPed);
                                    }
                                }

                                if (CCarCtrl::IsThisVehicleInteresting(pVehicle))
                                    CGarages::StoreCarInNearestImpoundingGarage(pVehicle);

                                CCarCtrl::RemoveFromInterestingVehicleList(pVehicle);

                                Remove(pVehicle);
                                delete pVehicle;
                            }
                        }
                    }
                }
            }
        }
    }

    CObject::DeleteAllTempObjectsInArea(Centre, Radius);

    gFireManager.ExtinguishPoint(Centre, Radius);

    ExtinguishAllCarFiresInArea(Centre, Radius);

    CExplosion::RemoveAllExplosionsInArea(Centre, Radius);

    if (bRemoveProjectiles)
    {
        CProjectileInfo::RemoveAllProjectiles();
        CShadows::TidyUpShadows();
    }

    CPickups::RemoveUnnecessaryPickups(Centre, Radius);
}

void CWorld::ClearCarsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ)
{
    int32 nPoolSize;
    int32 loop;
    CVector vecPos;
    CVehicle *pVehicle;
    CVehiclePool &pVehPool = CPools::GetVehiclePool();

    nPoolSize = pVehPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
        {
            // A boat the player's standing on stays
            if (FindPlayerPed(-1)->m_pEntityStandingOn != pVehicle ||
                pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
            {
                vecPos = pVehicle->GetPosition();

                if (vecPos.x >= MinX && vecPos.x <= MaxX && vecPos.y >= MinY && vecPos.y <= MaxY && vecPos.z >= MinZ &&
                    vecPos.z <= MaxZ)
                {
                    if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                    {
                        if (pVehicle->pDriver)
                        {
                            CPopulation::RemovePed(pVehicle->pDriver);
                            TIDYREF(pVehicle->pDriver, (CEntity **)&pVehicle->pDriver);
                            pVehicle->pDriver = NULL;
                        }

                        for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
                        {
                            if (pVehicle->pPassengers[i])
                            {
                                CPed *pTempPed = pVehicle->pPassengers[i];
                                pVehicle->RemovePassenger(pTempPed);
                                CPopulation::RemovePed(pTempPed);
                            }
                        }

                        if (CCarCtrl::IsThisVehicleInteresting(pVehicle))
                            CGarages::StoreCarInNearestImpoundingGarage(pVehicle);

                        CCarCtrl::RemoveFromInterestingVehicleList(pVehicle);

                        Remove(pVehicle);
                        delete pVehicle;
                    }
                }
            }
        }
    }
}

void CWorld::ClearPedsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ)
{
    int32 nPoolSize;
    int32 loop;
    CVector vecPos;
    CPed *pPed;
    CPedPool &pPedPool = CPools::GetPedPool();

    nPoolSize = pPedPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pPed = pPedPool.GetSlot(loop);

        if (pPed)
        {
            if (!pPed->IsPlayer() && pPed->CanBeDeleted())
            {
                vecPos = pPed->GetPosition();

                if (vecPos.x >= MinX && vecPos.x <= MaxX && vecPos.y >= MinY && vecPos.y <= MaxY && vecPos.z >= MinZ &&
                    vecPos.z <= MaxZ)
                {
                    CPopulation::RemovePed(pPed);
                }
            }
        }
    }
}

void CWorld::SetAllCarsCanBeDamaged(bool DmgeFlag)
{
    int32 nPoolSize;
    int32 loop;
    CVehicle *pVehicle;
    CVehiclePool &pVehPool = CPools::GetVehiclePool();

    nPoolSize = pVehPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
            pVehicle->SetCanBeDamaged(DmgeFlag);
    }
}

void CWorld::ExtinguishAllCarFiresInArea(CVector Centre, float Radius)
{
    int32 nPoolSize;
    int32 loop;
    CVehicle *pVehicle;
    CVehiclePool &pVehPool = CPools::GetVehiclePool();
    float DistSqr;

    nPoolSize = pVehPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
        {
            DistSqr = (Centre.x - pVehicle->GetPosition().x) * (Centre.x - pVehicle->GetPosition().x) +
                      (Centre.y - pVehicle->GetPosition().y) * (Centre.y - pVehicle->GetPosition().y) +
                      (Centre.z - pVehicle->GetPosition().z) * (Centre.z - pVehicle->GetPosition().z);

            if (DistSqr < Radius * Radius)
            {
                pVehicle->ExtinguishCarFire();
            }
        }
    }
}

// Calls off the chases in an area: the sector walk reaches 10 units past it for the cops about to enter
void CWorld::CallOffChaseForArea(float MinX, float MinY, float MaxX, float MaxY)
{
    float BiggerMinX, BiggerMinY, BiggerMaxX, BiggerMaxY;

    BiggerMinX = MinX - 10.0f;
    BiggerMaxX = MaxX + 10.0f;
    BiggerMinY = MinY - 10.0f;
    BiggerMaxY = MaxY + 10.0f;

    int32 nLeft = CMaths::Floor(BiggerMinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor(BiggerMinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor(BiggerMaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor(BiggerMaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = GetRepeatSector(x, y);

            CallOffChaseForAreaSectorListVehicles(rsector.GetOverlapVehiclePtrList(), MinX, MinY, MaxX, MaxY,
                                                  BiggerMinX, BiggerMinY, BiggerMaxX, BiggerMaxY);
            CallOffChaseForAreaSectorListPeds(rsector.GetOverlapPedPtrList(), MinX, MinY, MaxX, MaxY, BiggerMinX,
                                              BiggerMinY, BiggerMaxX, BiggerMaxY);
        }
    }
}

void CWorld::CallOffChaseForAreaSectorListVehicles(CPtrList &list, float MinX, float MinY, float MaxX, float MaxY,
                                                   float BiggerMinX, float BiggerMinY, float BiggerMaxX,
                                                   float BiggerMaxY)
{
    CPtrNode *pNode = list.GetHeadPtr();
    CEntity *pEntity;
    CVehicle *pVehicle;
    bool bTouching = false;
    Int32 ColSphere;
    CColModel *pColModel;
    CCollisionData *pColData;
    CVector Center;

    while (pNode)
    {
        pVehicle = (CVehicle *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pVehicle->GetScanCode() != GetCurrentScanCode())
        {
            pVehicle->SetScanCode(GetCurrentScanCode());

            if (pVehicle != FindPlayerVehicle(-1, false))
            {
                if (pVehicle->GetPosition().x > BiggerMinX && pVehicle->GetPosition().x < BiggerMaxX &&
                    pVehicle->GetPosition().y > BiggerMinY && pVehicle->GetPosition().y < BiggerMaxY)
                {
                    if (pVehicle->GetIsLawEnforcer())
                    {
                        if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_FARAWAY ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_CLOSE ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_DO_DRIVEBY_CLOSE ||
                            pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_DO_DRIVEBY_FARAWAY)
                        {
                            // The cop waits for two seconds and, if touching the area, can't move further into it
                            pVehicle->AutoPilot.TempAction = CAutoPilot::TEMPACT_WAIT;
                            pVehicle->AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 2000;

                            pColModel = &pVehicle->GetColModel();
                            pColData = pColModel->GetCollisionData();

                            bTouching = false;
                            for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                            {
                                Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;
                                if (Center.x + pColData->GetSphere(ColSphere).m_fRadius > MinX &&
                                    Center.x - pColData->GetSphere(ColSphere).m_fRadius < MaxX &&
                                    Center.y + pColData->GetSphere(ColSphere).m_fRadius > MinY &&
                                    Center.y - pColData->GetSphere(ColSphere).m_fRadius < MaxY)
                                    bTouching = true;
                            }

                            if (bTouching)
                            {
                                if (pVehicle->GetPosition().x > (MinX + MaxX) * 0.5f)
                                    pVehicle->m_vecMoveSpeed.x = MAX(pVehicle->m_vecMoveSpeed.x, 0.0f);
                                else
                                    pVehicle->m_vecMoveSpeed.x = MIN(pVehicle->m_vecMoveSpeed.x, 0.0f);

                                if (pVehicle->GetPosition().y > (MinY + MaxY) * 0.5f)
                                    pVehicle->m_vecMoveSpeed.y = MAX(pVehicle->m_vecMoveSpeed.y, 0.0f);
                                else
                                    pVehicle->m_vecMoveSpeed.y = MIN(pVehicle->m_vecMoveSpeed.y, 0.0f);
                            }
                        }
                    }
                }
            }
        }
    }
}

void CWorld::CallOffChaseForAreaSectorListPeds(CPtrList &list, float MinX, float MinY, float MaxX, float MaxY,
                                               float BiggerMinX, float BiggerMinY, float BiggerMaxX, float BiggerMaxY)
{
    CPtrNode *pNode = list.GetHeadPtr();
    CEntity *pEntity;
    CPed *pPed;

    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            pPed = (CPed *)pEntity;

            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
            CPed *pLeader = pPedGroup ? pPedGroup->GetGroupMembership()->GetLeader() : NULL;

            if (pPed != FindPlayerPed(-1) && pLeader != FindPlayerPed(-1))
            {
                if (pPed->GetPosition().x > MinX && pPed->GetPosition().x < MaxX && pPed->GetPosition().y > MinY &&
                    pPed->GetPosition().y < MaxY)
                {
                    // Those after the player or the player's vehicle stand still
                    CTaskComplexKillPedOnFoot *pTaskKill =
                        (CTaskComplexKillPedOnFoot *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
                    CPed *pObjectivePed = pTaskKill ? pTaskKill->GetTargetPed() : NULL;

                    CTaskComplexDestroyCar *pTaskDestroy =
                        (CTaskComplexDestroyCar *)pPed->GetPedIntelligence()->FindTaskActiveByType(
                            CTaskTypes::TASK_COMPLEX_DESTROY_CAR);
                    CVehicle *pObjectiveVehicle = pTaskDestroy ? pTaskDestroy->GetTargetVehicle() : NULL;

                    if (pObjectivePed == FindPlayerPed(-1) ||
                        (pObjectiveVehicle && pObjectiveVehicle == FindPlayerVehicle(-1, false)))
                    {
                        if (pPed->IsAlive() == true)
                        {
                            if (pPed->GetPedType() == PEDTYPE_COP)
                                FindPlayerWanted(-1)->RemovePursuitCop((CCopPed *)pPed);

                            {
                                CTaskSimpleStandStill *pTaskStandStill =
                                    new CTaskSimpleStandStill(0, true, false, 8.0f);
                                CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pTaskStandStill, false);
                                pPed->GetPedIntelligence()->AddEvent(event, false);
                            }
                        }
                    }
                }
            }
        }
    }
}

void CWorld::HandleCollisionZoneChange(eLevelName OldZone, eLevelName NewZone)
{
}

void CWorld::DoZoneTestForChaser(CPhysical *pPhysical)
{
}

void CWorld::StopAllLawEnforcersInTheirTracks()
{
    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    Int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->GetIsLawEnforcer())
            pVehicle->SetMoveSpeed(0.0f, 0.0f, 0.0f);
    }
}

// Whether the camera passes through an object: doors never, the others as object.dat's camera column says
bool CWorld::CameraToIgnoreThisObject(CEntity *pObject)
{
    CObject *ObTest;

    if (CGarages::IsModelIndexADoor(pObject->GetModelIndex()))
    {
        return false;
    }
    else
    {
        uint8 flagCollide = ((CObject *)pObject)->m_pObjectInfo->m_CamAvoidThis;

        bool bPedMode = gCurCamColVars < CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE;

        switch (flagCollide)
        {
        case CAMERA_DISALLOW_COLLISION:
            return true;
        case CAMERA_ALLOW_COLLISION_PED_ONLY:
            if (bPedMode)
                return false;
            return true;
        case CAMERA_ALLOW_COLLISION:
            return false;
        case CAMERA_ALLOW_COLLISION_VEHICLE_ONLY:
            if (bPedMode)
                return true;
            return false;
        }
        return true;
    }
}

Int32 CWorld::FindPlayerSlotWithPedPointer(void *pPlayersPed)
{
    Int32 C;

    for (C = 0; C < 2; C++)
    {
        if (Players[C].pPed == pPlayersPed)
            return C;
    }
    return -1;
}

Int32 CWorld::FindPlayerSlotWithRemoteVehiclePointer(void *pRemote)
{
    Int32 C;

    for (C = 0; C < 2; C++)
    {
        if (Players[C].pRemoteVehicle == pRemote)
            return C;
    }
    return -1;
}

Int32 CWorld::FindPlayerSlotWithVehiclePointer(CEntity *pVehicle)
{
    Int32 C;

    for (C = 0; C < 2; C++)
    {
        if (Players[C].pPed && Players[C].pPed->m_pMyVehicle == pVehicle)
            return C;
    }
    return 0;  // the first player, not the other two's -1
}

// The nearest random car facing AimTowardsCoors
CVehicle *CWorld::FindUnsuspectingTargetCar(CVector Coors, CVector AimTowardsCoors)
{
    CVehicle *pCar = NULL;
    float ClosestDist = 9999.9f;

    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR &&
            pVehicle->GetVehicleCreatedBy() == RANDOM_VEHICLE &&
            (pVehicle->GetStatus() == STATUS_SIMPLE || pVehicle->GetStatus() == STATUS_PHYSICS))
        {
            float Dist = (Coors - pVehicle->GetPosition()).Magnitude2D();

            if (Dist < ClosestDist)
            {
                float DotPr = DotProduct(AimTowardsCoors - pVehicle->GetPosition(), pVehicle->GetMatrix().GetForward());

                if (DotPr > 0.0f)
                {
                    ClosestDist = Dist;
                    pCar = pVehicle;
                }
            }
        }
    }

    return pCar;
}

// The nearest random civilian or gang member facing AimTowardsCoors, not wandering
CPed *CWorld::FindUnsuspectingTargetPed(CVector Coors, CVector AimTowardsCoors)
{
    CPed *pClosestPed = NULL;
    float ClosestDist = 9999.9f;

    CPedPool &PedPool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = PedPool.GetSize();
    while (i--)
    {
        pPed = PedPool.GetSlot(i);

        if (pPed && pPed->GetCharCreatedBy() == RANDOM_CHAR && pPed->IsAlive())
        {
            Int32 PedType = pPed->GetPedType();

            if (PedType == PEDTYPE_CIVMALE || (PedType >= PEDTYPE_GANG1 && PedType <= PEDTYPE_GANG10))
            {
                CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();

                if (!pTaskActive || pTaskActive->GetTaskType() != CTaskTypes::TASK_COMPLEX_WANDER)
                {
                    float Dist = (Coors - pPed->GetPosition()).Magnitude2D();

                    if (Dist < ClosestDist)
                    {
                        float DotPr = DotProduct(AimTowardsCoors - pPed->GetPosition(), pPed->GetMatrix().GetForward());

                        if (DotPr > 0.0f)
                        {
                            ClosestDist = Dist;
                            pClosestPed = pPed;
                        }
                    }
                }
            }
        }
    }

    return pClosestPed;
}
