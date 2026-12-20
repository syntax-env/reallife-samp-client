#include "Pools.h"
#include "EntryInfoNode.h"
#include "PtrList.h"
#include "World.h"
#include "../Buildings/Building.h"
#include "../Collision/ColModel.h"
#include "../Event/Events.h"
#include "../Objects/CutsceneObject.h"
#include "../Peds/copped.h"
#include "../Peds/PedAttractor.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/Task.h"
#include "../Task/TaskAllocator/taskallocator.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Weapons/ProjectileInfo.h"
#include "Dummy.h"
#include "../Control/Route.h"

CPtrNodeSingleLinkPool *CPools::ms_pPtrNodeSingleLinkPool;
CPtrNodeDoubleLinkPool *CPools::ms_pPtrNodeDoubleLinkPool;
CEntryInfoNodePool *CPools::ms_pEntryInfoNodePool;
CPedPool *CPools::ms_pPedPool;
CVehiclePool *CPools::ms_pVehiclePool;
CBuildingPool *CPools::ms_pBuildingPool;
CObjectPool *CPools::ms_pObjectPool;
CDummyPool *CPools::ms_pDummyPool;
CColModelPool *CPools::ms_pColModelPool;
CTaskPool *CPools::ms_pTaskPool;
CEventPool *CPools::ms_pEventPool;
CPointRoutePool *CPools::ms_pPointRoutePool;
CPatrolRoutePool *CPools::ms_pPatrolRoutePool;
CNodeRoutePool *CPools::ms_pNodeRoutePool;
CTaskAllocatorPool *CPools::ms_pTaskAllocatorPool;
CPedIntelligencePool *CPools::ms_pPedIntelligencePool;
CPedAttractorPool *CPools::ms_pPedAttractorPool;

void CPools::Initialise()
{
#ifdef SAMP_BUILD
    ms_pPtrNodeSingleLinkPool = new CPtrNodeSingleLinkPool(200000, "PtrNode SingleLink");
    ms_pPtrNodeDoubleLinkPool = new CPtrNodeDoubleLinkPool(64000, "PtrNode DoubleLink");
    ms_pEntryInfoNodePool = new CEntryInfoNodePool(32000, "EntryInfoNode");
    ms_pPedPool = new CPedPool(240, "Peds");
    ms_pVehiclePool = new CVehiclePool(300, "Vehicles");
    ms_pBuildingPool = new CBuildingPool(14000, "Buildings");
    ms_pObjectPool = new CObjectPool(4000, "Objects");
    ms_pDummyPool = new CDummyPool(3500, "Dummys");
    ms_pColModelPool = new CColModelPool(20000, "ColModel");
    ms_pTaskPool = new CTaskPool(1000, "Task");
    ms_pEventPool = new CEventPool(400, "Event");
    ms_pPointRoutePool = new CPointRoutePool(64, "PointRoute");
    ms_pPatrolRoutePool = new CPatrolRoutePool(32, "PatrolRoute");
    ms_pNodeRoutePool = new CNodeRoutePool(64, "NodeRoute");
    ms_pTaskAllocatorPool = new CTaskAllocatorPool(16, "TaskAllocator");
    ms_pPedIntelligencePool = new CPedIntelligencePool(240, "PedIntelligence");
    ms_pPedAttractorPool = new CPedAttractorPool(64, "PedAttractors");
#else
    ms_pPtrNodeSingleLinkPool = new CPtrNodeSingleLinkPool(75000, "PtrNode SingleLink");
    ms_pPtrNodeDoubleLinkPool = new CPtrNodeDoubleLinkPool(6000, "PtrNode DoubleLink");
    ms_pEntryInfoNodePool = new CEntryInfoNodePool(500, "EntryInfoNode");
    ms_pPedPool = new CPedPool(140, "Peds");
    ms_pVehiclePool = new CVehiclePool(110, "Vehicles");
    ms_pBuildingPool = new CBuildingPool(14000, "Buildings");
    ms_pObjectPool = new CObjectPool(350, "Objects");
    ms_pDummyPool = new CDummyPool(3500, "Dummys");
    ms_pColModelPool = new CColModelPool(10150, "ColModel");
    ms_pTaskPool = new CTaskPool(500, "Task");
    ms_pEventPool = new CEventPool(200, "Event");
    ms_pPointRoutePool = new CPointRoutePool(64, "PointRoute");
    ms_pPatrolRoutePool = new CPatrolRoutePool(32, "PatrolRoute");
    ms_pNodeRoutePool = new CNodeRoutePool(64, "NodeRoute");
    ms_pTaskAllocatorPool = new CTaskAllocatorPool(16, "TaskAllocator");
    ms_pPedIntelligencePool = new CPedIntelligencePool(140, "PedIntelligence");
    ms_pPedAttractorPool = new CPedAttractorPool(64, "PedAttractors");
#endif
}

void CPools::ShutDown()
{
    int32 spaces = ms_pPtrNodeSingleLinkPool->GetNoOfUsedSpaces();

    delete ms_pPtrNodeSingleLinkPool;
    delete ms_pPtrNodeDoubleLinkPool;
    delete ms_pEntryInfoNodePool;
    delete ms_pPedPool;
    delete ms_pVehiclePool;
    delete ms_pBuildingPool;
    delete ms_pObjectPool;
    delete ms_pDummyPool;
    delete ms_pColModelPool;
    delete ms_pTaskPool;
    delete ms_pEventPool;
    delete ms_pPointRoutePool;
    delete ms_pPatrolRoutePool;
    delete ms_pNodeRoutePool;
    delete ms_pTaskAllocatorPool;
    delete ms_pPedIntelligencePool;
    delete ms_pPedAttractorPool;
}

void CPools::CheckPoolsEmpty()
{
}

int32 CPools::GetPedRef(CPed *pPed)
{
    return ms_pPedPool->GetIndex(pPed);
}

CPed *CPools::GetPed(int32 nRef)
{
    return ms_pPedPool->GetAt(nRef);
}

int32 CPools::GetVehicleRef(CVehicle *pVehicle)
{
    return ms_pVehiclePool->GetIndex(pVehicle);
}

CVehicle *CPools::GetVehicle(int32 nRef)
{
    return ms_pVehiclePool->GetAt(nRef);
}

int32 CPools::GetObjectRef(CObject *pObject)
{
    return ms_pObjectPool->GetIndex(pObject);
}

CObject *CPools::GetObject(int32 nRef)
{
    return ms_pObjectPool->GetAt(nRef);
}

void CPools::MakeSureSlotInObjectPoolIsEmpty(Int32 Slot)
{
    if (!GetObjectPool().GetIsFree(Slot))
    {
        CObject *pOldObject = GetObjectPool().GetSlot(Slot);
        if (pOldObject->ObjectCreatedBy == TEMP_OBJECT)
        {
            CWorld::Remove(pOldObject);
            delete pOldObject;
        }
        else if (!CProjectileInfo::RemoveIfThisIsAProjectile(pOldObject))
        {
            CObject *pNewObject = new CObject(pOldObject->GetModelIndex(), false);
            CWorld::Remove(pOldObject);
            // copies a whole pool slot (the size of its largest type, CCutsceneObject), not sizeof(CObject), through
            // pointers of unknown alignment (__aeabi_memcpy, not memcpy4): any explicit cast does it. How the source
            // spelled either is unconfirmed
            memcpy((void *)pNewObject, (void *)pOldObject, sizeof(CCutsceneObject));
            CWorld::Add(pNewObject);
            pOldObject->m_pRwObject = NULL;
            delete pOldObject;
            pNewObject->pReferences = NULL;
        }
    }
}

Int32 CPools::CheckBuildingAtomics()
{
    CBuildingPool &pool = GetBuildingPool();
    CEntity *pEntity;

    for (int32 i = 0; i < pool.GetSize(); i++)
    {
        pEntity = pool.GetSlot(i);
    }

    return -1;
}
