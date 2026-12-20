#pragma once

#include "dma.h"
#include "../Templates/Pool.h"

class CBuilding;
class CColModel;
class CCopPed;
class CCutsceneObject;
class CDummy;
class CEntryInfoNode;
class CEvent;
class CHeli;
class CPlane;
class CNodeRoute;
class CObject;
class CPatrolRoute;
class CPed;
class CPedAttractor;
class CPedIntelligence;
class CPointRoute;
class CPtrNodeDoubleLink;
class CPtrNodeSingleLink;
class CTask;
class CTaskAllocator;
class CTaskAllocatorPlayerCommandAttack;
class CVehicle;

// Types used here whose definition isn't in the DWARF: char [128], char [236], char [68]

typedef class CPool<CPtrNodeSingleLink, CPtrNodeSingleLink> CPtrNodeSingleLinkPool;

typedef class CPool<CPtrNodeDoubleLink, CPtrNodeDoubleLink> CPtrNodeDoubleLinkPool;

typedef class CPool<CEntryInfoNode, CEntryInfoNode> CEntryInfoNodePool;

typedef class CPool<CPed, CCopPed> CPedPool;

// Each pool's second argument is its largest class, which the arm64 build's 8-byte pointers change. The original has
// these typedefs on the same lines in both builds (57, 91 and 92), so it chose them elsewhere, by a macro or an
// earlier conditional; which one, and the macro it tested, is unconfirmed (here __aarch64__)
#if !defined(__aarch64__) && !defined(__x86_64__)
typedef class CPool<CVehicle, CHeli> CVehiclePool;
#else
typedef class CPool<CVehicle, CPlane> CVehiclePool;
#endif

typedef class CPool<CBuilding, CBuilding> CBuildingPool;

typedef class CPool<CObject, CCutsceneObject> CObjectPool;

typedef class CPool<CDummy, CDummy> CDummyPool;

typedef class CPool<CColModel, CColModel> CColModelPool;

#if !defined(__aarch64__) && !defined(__x86_64__)
typedef class CPool<CTask, char[128]> CTaskPool;

typedef class CPool<CEvent, char[68]> CEventPool;
#else
typedef class CPool<CTask, char[168]> CTaskPool;

typedef class CPool<CEvent, char[88]> CEventPool;
#endif

typedef class CPool<CPointRoute, CPointRoute> CPointRoutePool;

typedef class CPool<CPatrolRoute, CPatrolRoute> CPatrolRoutePool;

typedef class CPool<CNodeRoute, CNodeRoute> CNodeRoutePool;

typedef class CPool<CTaskAllocator, CTaskAllocatorPlayerCommandAttack> CTaskAllocatorPool;

typedef class CPool<CPedIntelligence, CPedIntelligence> CPedIntelligencePool;

typedef class CPool<CPedAttractor, char[236]> CPedAttractorPool;

class CPools
{
public:
    static CPtrNodeSingleLinkPool *ms_pPtrNodeSingleLinkPool;
    static CPtrNodeDoubleLinkPool *ms_pPtrNodeDoubleLinkPool;
    static CEntryInfoNodePool *ms_pEntryInfoNodePool;
    static CPedPool *ms_pPedPool;
    static CVehiclePool *ms_pVehiclePool;
    static CBuildingPool *ms_pBuildingPool;
    static CObjectPool *ms_pObjectPool;
    static CDummyPool *ms_pDummyPool;
    static CColModelPool *ms_pColModelPool;
    static CTaskPool *ms_pTaskPool;
    static CEventPool *ms_pEventPool;
    static CPointRoutePool *ms_pPointRoutePool;
    static CPatrolRoutePool *ms_pPatrolRoutePool;
    static CNodeRoutePool *ms_pNodeRoutePool;
    static CTaskAllocatorPool *ms_pTaskAllocatorPool;
    static CPedIntelligencePool *ms_pPedIntelligencePool;
    static CPedAttractorPool *ms_pPedAttractorPool;
    static bool Save();
    static bool Load();
    static bool SavePedPool();
    static bool LoadPedPool();
    static bool SaveVehiclePool();
    static bool LoadVehiclePool();
    static bool SaveObjectPool();
    static bool LoadObjectPool();
    static bool SavePedTasks();
    static bool LoadPedTasks();
    static void MakeSureSlotInObjectPoolIsEmpty(Int32 Slot);
    static Int32 CheckBuildingAtomics();
    static void Initialise();
    static void ShutDown();
    static void CheckPoolsEmpty();
    static CPtrNodeSingleLinkPool &GetPtrNodeSingleLinkPool() { return *ms_pPtrNodeSingleLinkPool; }
    static CPtrNodeDoubleLinkPool &GetPtrNodeDoubleLinkPool() { return *ms_pPtrNodeDoubleLinkPool; }
    static CEntryInfoNodePool &GetEntryInfoNodePool() { return *ms_pEntryInfoNodePool; }
    static CPedPool &GetPedPool() { return *ms_pPedPool; }
    static CVehiclePool &GetVehiclePool() { return *ms_pVehiclePool; }
    static CBuildingPool &GetBuildingPool() { return *ms_pBuildingPool; }
    static CObjectPool &GetObjectPool() { return *ms_pObjectPool; }
    static CDummyPool &GetDummyPool() { return *ms_pDummyPool; }
    static CColModelPool &GetColModelPool() { return *ms_pColModelPool; }
    static CTaskPool &GetTaskPool() { return *ms_pTaskPool; }
    static CEventPool &GetEventPool() { return *ms_pEventPool; }
    static CPointRoutePool &GetPointRoutePool() { return *ms_pPointRoutePool; }
    static CPatrolRoutePool &GetPatrolRoutePool() { return *ms_pPatrolRoutePool; }
    static CNodeRoutePool &GetNodeRoutePool() { return *ms_pNodeRoutePool; }
    static CTaskAllocatorPool &GetTaskAllocatorPool() { return *ms_pTaskAllocatorPool; }
    static CPedIntelligencePool &GetPedIntelligencePool() { return *ms_pPedIntelligencePool; }
    static CPedAttractorPool &GetPedAttractorPool() { return *ms_pPedAttractorPool; }
    static int32 GetPedRef(CPed *pPed);
    static CPed *GetPed(int32 nRef);
    static int32 GetVehicleRef(CVehicle *pVehicle);
    static CVehicle *GetVehicle(int32 nRef);
    static int32 GetObjectRef(CObject *pObject);
    static CObject *GetObject(int32 nRef);
};
