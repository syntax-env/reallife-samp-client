// Builds from src/, every function matching.
// ProcessLoadingChannel's error code sits in its own `if (status != 0)` after the success block (an `else if` matches
// too): it adds no code, but with a plain `else` both arms start with `ms_channel[ch]` and SimplifyCFG hoists that GEP
// above `if (status == 0)`. The line table places the status store first and leaves lines 2317-2323 without code.
// Its MakeSpaceFor test is `!(index >= IPL && index < DAT)` (row column 10, the parenthesis), which gives the
// original's register order in the loop; the CDSTREAM_STATUS_READING and _QUEUED tests are two ifs (their row is the first condition's start,
// not the `||`), and the -1 stores are two copies InstCombine merges (the store has no row of its own).
// CompareRequest's range test checks a, then b, on the `const void *` parameters themselves: SimplifyCFG folds b's two
// tests into the a > end block (a cast on b would be one bitcast used by both, which stops the fold), and Reassociate's
// operand ranking turns or(or(a > end, b < sorted), b > end) into the original's test order (a < sorted, then b > end,
// b < sorted, a > end; #1381).
// The model flags and load states are the DWARF's STRFLAG_* and STRINFO_* (this compile unit has both enums). The
// group numbers the DWARF doesn't name are commented literals: car group 29 (boats), ped groups 28-32.
#include "Streaming.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"
#include "../../RWMBR/SDK/src/plcore/rwstring.h"
#include "../../RWMBR/SDK/src/plcore/babinary.h"
#include "../../RWMBR/SDK/tool/dict/rtdict.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include "../Animation/AnimManager.h"
#include "../Animation/CutsceneMgr.h"
#include "../Buildings/IplStore.h"
#include "../Collision/ColStore.h"
#include "../Control/pathfind.h"
#include "../Control/record.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Debug.h"
#include "../Core/Pad.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/TimeModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Core/Directory.h"
#include "../Buildings/Building.h"
#include "../Control/carctrl.h"
#include "../Control/cheat.h"
#include "../Control/gangwars.h"
#include "../Core/Dummy.h"
#include "../Core/Entity.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/zones.h"
#include "../FrontEnd/Radar.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/copped.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Core/fileMgr.h"
#include "../Core/FileLoader.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Wanted.h"
#include "../Core/KeyGen.h"
#include "../Core/LoadMonitor.h"
#include "../Core/PtrList.h"
#include "../Core/Renderer.h"
#include "../Core/Sector.h"
#include "../Core/Timer.h"
#include "weather.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Vehicles/Vehicle.h"
#include "../FrontEnd/MobileMenu.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/population.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"
#include "../../RWMBR/SDK/rq/RenderQueue.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Core/ModelIds.h"

// defined in eecdstream_osw.cpp
extern char gCdImageNames[32][64];
int32 CdStreamOpen(const char *pFilename, bool bLock);
int32 CdStreamRead(int32 ch, void *pBuffer, uint32 posn, uint32 size);
int32 CdStreamGetStatus(int32 ch);
int32 CdStreamSync(int32 ch);
int32 CdStreamGetLastPosn();

// defined in ClumpLoad.cpp
void RpClumpGtaCancelStream();

// defined in ImplArrays.cpp
void emu_ArraysShareResource(uint8 share);

// defined in native.cpp
extern bool modelForceColorAlpha;
extern bool modelNightBoost;

// defined in rpuvanim.cpp
extern RtDictSchema _rpUVAnimDictSchema;

CStreamingInfo *CStreamingInfo::ms_pArrayBase;
bool CStreaming::ms_disableStreaming;
CStreamingInfo CStreaming::ms_aInfoForModel[NUM_RESOURCE_IDS];
uint32 CStreaming::ms_imageOffsets[6];
uint32 CStreaming::ms_imageSizes[6];
uint32 CStreaming::ms_interiorImageOffsets[2];
uint32 CStreaming::ms_imageSize;
uint32 CStreaming::ms_lastImageRead;
CStreamingInfo *CStreaming::ms_pStartLoadedList;
CStreamingInfo *CStreaming::ms_pEndLoadedList;
CStreamingInfo *CStreaming::ms_pStartRequestedList;
CStreamingInfo *CStreaming::ms_pEndRequestedList;
int32 CStreaming::ms_numModelsRequested;
int32 CStreaming::ms_memoryUsed;
uint32 CStreaming::ms_memoryAvailable = 25600000;
bool CStreaming::ms_bEnableRequestListPurge;
CLoadedCarGroup CStreaming::ms_vehiclesLoaded;
int32 CStreaming::desiredNumVehiclesLoaded = 12;
Int32 CStreaming::ms_currentZoneType;
Int32 CStreaming::ms_pedsLoaded[8];
Int32 CStreaming::ms_NextPedToLoadFromGroup[18];
int32 CStreaming::ms_numPedsLoaded;
int16 CStreaming::ms_loadedGangs;
int16 CStreaming::ms_loadedGangCars;
int32 CStreaming::ms_lastCullZone;
int32 CStreaming::ms_numPriorityRequests;
bool CStreaming::m_bStreamHarvesterModelsThisFrame;
bool CStreaming::m_bHarvesterModelsRequested;
int32 CStreaming::ms_oldSectorX;
int32 CStreaming::ms_oldSectorY;
int32 CStreaming::ms_channelError;
int32 CStreaming::ms_bIsInitialised;
CStreaming::StreamChannel CStreaming::ms_channel[2];
int32 CStreaming::ms_streamingBufferSize;
char *CStreaming::ms_pStreamingBuffer[2];
bool CStreaming::ms_bLoadingBigModel;
CStreamingFile CStreaming::ms_files[NUM_STREAMING_FILES];
bool CStreaming::m_bBoatsNeeded;
CDirectory *CStreaming::ms_pExtraObjectsDir;
CLinkList<CEntity *> CStreaming::ms_rwObjectInstances;

bool bLoadingScene;

static bool bLoadVehiclesWhenLoadingScene = true;
static RwStream gStreamingStream;
static int32 gGta3ImageIndex;
static bool gGenerateCopsOnBikes;
static bool gDisableCopsOnBikes;
static int32 gTimeBeforeChangeVehicles;
static bool gbForceLayerRead;
static CLink<CEntity *> *pCurrentRenderLink;
// gCopList's and gCopCarList's entry after the levels' (LEVEL_*): the bike cop (name ours, not the original's
// (unconfirmed))
#define COPS_ON_BIKES 4
static const int32 gCopCarList[5] = {MODEL_COPCARRU, MODEL_COPCARLA, MODEL_COPCARSF, MODEL_COPCARVG, MODEL_COPBIKE};
static const int32 gCopList[5] = {MODEL_CSHER, MODEL_LAPD1, MODEL_SFPD1, MODEL_LVPD1, MODEL_LAPDM1};
static const int32 gAmbulanceList[4] = {-1, MODEL_AMBULAN, MODEL_AMBULAN, MODEL_AMBULAN};
static const int32 gMedicList[4] = {-1, MODEL_LAEMT1, MODEL_SFEMT1, MODEL_LVEMT1};
static const int32 gFireEngineList[4] = {-1, MODEL_FIRETRUK, MODEL_FIRETRUK, MODEL_FIRETRUK};
static const int32 gFiremanList[4] = {-1, MODEL_LAFD1, MODEL_SFFD1, MODEL_LVFD1};
static const int32 gCabDriverList[6] = {MODEL_BMOCD,  MODEL_WMYCD1, MODEL_SBMOCD,
                                        MODEL_SWMOCD, MODEL_VBMOCD, MODEL_VWMYCD};

void CStreamingInfo::Init()
{
    m_nextIndex = -1;
    m_prevIndex = -1;
    SetStatus(STRINFO_NOTLOADED);
    m_nextModelOnCd = -1;
    m_image = 0;
    m_cdPosn = 0;
    m_cdSize = 0;
}

void CStreamingInfo::AddToList(CStreamingInfo *pListHead)
{
    int32 thisIndex = this - ms_pArrayBase;
    int32 headIndex = pListHead - ms_pArrayBase;

    m_nextIndex = pListHead->m_nextIndex;
    m_prevIndex = headIndex;
    pListHead->m_nextIndex = thisIndex;
    ms_pArrayBase[m_nextIndex].m_prevIndex = thisIndex;
}

void CStreamingInfo::RemoveFromList()
{
    ms_pArrayBase[m_nextIndex].m_prevIndex = m_prevIndex;
    ms_pArrayBase[m_prevIndex].m_nextIndex = m_nextIndex;
    m_nextIndex = -1;
    m_prevIndex = -1;
}

CStreamingInfo *CStreamingInfo::GetNext()
{
    if (m_nextIndex == -1)
        return NULL;
    return &ms_pArrayBase[m_nextIndex];
}

CStreamingInfo *CStreamingInfo::GetPrev()
{
    if (m_prevIndex == -1)
        return NULL;
    return &ms_pArrayBase[m_prevIndex];
}

void CStreamingInfo::SetNext(CStreamingInfo *info)
{
    if (info == NULL)
        m_nextIndex = -1;
    else
        m_nextIndex = info - ms_pArrayBase;
}

void CStreamingInfo::SetPrev(CStreamingInfo *info)
{
    if (info == NULL)
        m_prevIndex = -1;
    else
        m_prevIndex = info - ms_pArrayBase;
}

bool CStreamingInfo::InList()
{
    return m_nextIndex != -1;
}

uint32 CStreamingInfo::GetCdPosn()
{
    return m_cdPosn + CStreaming::ms_files[m_image].m_lsn;
}

uint32 CStreamingInfo::GetCdSize()
{
    return m_cdSize;
}

bool CStreamingInfo::GetCdPosnAndSize(uint32 &posn, uint32 &size)
{
    if (m_cdSize == 0)
        return false;
    posn = m_cdPosn + CStreaming::ms_files[m_image].m_lsn;
    size = m_cdSize;
    return true;
}

void CStreamingInfo::SetCdPosnAndSize(uint32 posn, uint32 size)
{
    m_cdPosn = posn;
    m_cdSize = size;
}

const char *CStreaming::GetModelCDName(int32 index)
{
    uint32 posn, size;

    if (ms_aInfoForModel[index].GetCdPosnAndSize(posn, size))
    {
        int cd = posn >> CDSTREAM_IMAGE_SHIFT;
        static char name[64];
        strcpy(name, gCdImageNames[cd]);
        name[strlen(name) - 4] = '\0';
        rwstrlwr(name);
        return strchr(name, '\\') + 1;
    }

    return "txd";
}

bool CStreaming::IsInitialised()
{
    return ms_bIsInitialised != 0;
}

void CStreaming::InitImageList()
{
    for (int32 i = 0; i < NUM_STREAMING_FILES; i++)
    {
        ms_files[i].m_name[0] = '\0';
        ms_files[i].m_lsn = 0;
    }

#ifdef SAMP_BUILD
    // Register stock + SA-MP archives first (preserving GTA3=0 .. ANIM=4), then RealLife override archive.
    gGta3ImageIndex = AddImageToList("TEXDB\\GTA3.IMG", true);
    AddImageToList("TEXDB\\GTA_INT.IMG", true);
    AddImageToList("TEXDB\\SAMP.IMG", true);
    AddImageToList("TEXDB\\SAMPCOL.IMG", true);
    AddImageToList("ANIM\\ANIM.IMG", true);
    AddImageToList("TEXDB\\REALLIFE.IMG", true);
#else
    gGta3ImageIndex = AddImageToList("TEXDB\\GTA3.IMG", true);
    AddImageToList("TEXDB\\GTA_INT.IMG", true);
#endif
}

int32 CStreaming::AddImageToList(const char *pImageName, bool bRegisterFiles)
{
    for (int32 i = 0; i < NUM_STREAMING_FILES; i++)
    {
        if (ms_files[i].m_name[0] == '\0')
        {
#ifdef SAMP_BUILD
            int32 handle = CdStreamOpen(pImageName, false);
            if (handle == -1)
                return -1;
            strcpy(ms_files[i].m_name, pImageName);
            ms_files[i].m_lsn = handle;
            ms_files[i].m_bRegister = bRegisterFiles;
            return i;
#else
            strcpy(ms_files[i].m_name, pImageName);
            ms_files[i].m_lsn = CdStreamOpen(pImageName, false);
            ms_files[i].m_bRegister = bRegisterFiles;
            return i;
#endif
        }
    }
    return 0;
}

void CStreaming::Shutdown()
{
    CMemoryMgr::FreeAlign(ms_pStreamingBuffer[0]);
    ms_streamingBufferSize = 0;
    if (ms_pExtraObjectsDir)
        delete ms_pExtraObjectsDir;
}

void CStreaming::ReInit()
{
    CTheScripts::StreamedScripts.ReInitialise();
    FlushRequestList();
    DeleteAllRwObjects();
    RemoveAllUnusedModels();

    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
    {
        if (ms_aInfoForModel[i].IsFlagSet(STRFLAG_MISSION_REQUIRED))
            SetMissionDoesntRequireModel(i);
    }

    for (int32 i = 0; i < NUM_STREAMED_SCRIPTS; i++)
        RemoveScript(i);

    ms_disableStreaming = false;
    ms_currentZoneType = -1;
    m_bBoatsNeeded = false;

    gGenerateCopsOnBikes = false;
    gDisableCopsOnBikes = false;
    gTimeBeforeChangeVehicles = 0;

    for (int32 i = MODEL_SPECIAL01; i <= MODEL_SPECIAL10; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
    for (int32 i = MODEL_CLOTHES01; i <= MODEL_CLOTHES01_393; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
    for (int32 i = MODEL_CUTOBJ01; i <= MODEL_CUTOBJ20; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
}

void CStreaming::UpdateMemoryUsed()
{
}

void CStreaming::Update()
{
    bool bOnSubway = false;

    g_LoadMonitor.SetTimeForThisFrame(eNumStreamingRequests, ms_numModelsRequested);

    {
        static double lastTime;
        double curTime = OS_TimeAccurate();
        float delta = curTime - lastTime;
        lastTime = curTime;
        const bool shouldFlush = gMobileMenu.IsActive() && !gMobileMenu.isMapMode;
        TextureDatabaseRuntime::UpdateStreaming(delta < 0.1f ? delta : 0.1f, shouldFlush);
    }

    if (CTimer::m_UserPause || CTimer::m_CodePause)
        return;

    float height = TheCamera.CalculateGroundHeight(0);
    height = TheCamera.GetPosition().z - height;

    if (!ms_disableStreaming && !CRenderer::IsLoadingPriority())
    {
        if (height < 50.0f || CWorld::Players[0].pRemoteVehicle)
        {
            if (CRenderer::ms_bRenderOutsideTunnels)
                AddModelsToRequestList(TheCamera.GetPosition(), 0);
        }
        else if (CGame::currArea == AREA_MAIN_MAP)
            AddLodsToRequestList(TheCamera.GetPosition(), 0);
    }

    if ((CTimer::m_FrameCounter & 127) == 106)
    {
        m_bBoatsNeeded = false;
        if (TheCamera.GetPosition().z < 500.0f)
            m_bBoatsNeeded = ThePaths.IsWaterNodeNearby(TheCamera.GetPosition(), 80.0f);
    }

    // One condition over three lines (the line table's columns): `!ms_disableStreaming &&`, then
    // `!CCutsceneMgr::IsCutsceneProcessing() && height < 50.0f`, then `&& CGame::currArea == AREA_MAIN_MAP`.
    if (!ms_disableStreaming && !CCutsceneMgr::IsCutsceneProcessing() && height < 50.0f &&
        CGame::currArea == AREA_MAIN_MAP)
    {
        StreamVehiclesAndPeds_Always(FindPlayerCoors(-1));
        if (!IsVeryBusy())
        {
            StreamVehiclesAndPeds();
            StreamZoneModels(FindPlayerCoors(-1));
        }
    }

    LoadRequestedModels();

    const CVector playerPosn = FindPlayerCoors(-1);

    if (CWorld::Players[0].pRemoteVehicle)
    {
        CColStore::AddCollisionNeededAtPosn(playerPosn);
        CColStore::LoadCollision(CWorld::Players[0].pRemoteVehicle->GetPosition(), false);
        CColStore::EnsureCollisionIsInMemory(CWorld::Players[0].pRemoteVehicle->GetPosition());
        CIplStore::AddIplsNeededAtPosn(playerPosn);
        CIplStore::LoadIpls(CWorld::Players[0].pRemoteVehicle->GetPosition(), false);
        CIplStore::EnsureIplsAreInMemory(CWorld::Players[0].pRemoteVehicle->GetPosition());
    }
    else
    {
        CColStore::LoadCollision(playerPosn, false);
        CColStore::EnsureCollisionIsInMemory(playerPosn);
        CIplStore::LoadIpls(playerPosn, false);
        CIplStore::EnsureIplsAreInMemory(playerPosn);
    }

    if (ms_bEnableRequestListPurge)
        PurgeRequestList();
}

void CStreaming::PurgeRequestList()
{
    CStreamingInfo *pToDelete;
    CStreamingInfo *pPrev;
    int32 index;

    pToDelete = ms_pEndRequestedList->GetPrev();
    while (pToDelete != ms_pStartRequestedList)
    {
        index = pToDelete - ms_aInfoForModel;
        pPrev = pToDelete->GetPrev();
        // only the requests nobody insists on are dropped
        if (!pToDelete->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD |
                                  STRFLAG_PRIORITY_LOAD))
            RemoveModel(index);
        pToDelete = pPrev;
    }
}

bool CStreaming::IsVeryBusy()
{
    return CRenderer::IsLoadingPriority() || ms_numModelsRequested > 5;
}

void CStreaming::UpdateForAnimViewer()
{
    AddModelsToRequestList(CVector(0.0f, 0.0f, 0.0f), 0);
    LoadRequestedModels();
    sprintf(gString, "Requested %d, memory size %dK\n", ms_numModelsRequested, 2 * ms_memoryUsed);
}

void CStreaming::RetryLoadFile(int32 ch)
{
    int32 cdStreamStatus;

    CPad::StopPadsShaking();

    if (ms_channelError != -1)
        CLoadingScreen::Pause();

    while (ms_channelError != -1)
    {
        switch (ms_channel[ch].status)
        {
        case STATUS_ERROR:
            ms_channel[ch].attempts++;
#ifdef SAMP_BUILD
            if (ms_channel[ch].attempts > 3)
            {
                // Avoid infinite 100% CPU hang when an archive read permanently fails
                for (int32 k = 0; k < 16; k++)
                {
                    int32 mid = ms_channel[ch].currentLoading[k];
                    if (mid != -1)
                    {
                        RemoveModel(mid);
                        ms_channel[ch].currentLoading[k] = -1;
                    }
                }
                ms_channel[ch].status = STATUS_IDLE;
                ms_channel[ch].loadSize = 0;
                ms_channel[ch].attempts = 0;
                ms_channelError = -1;
                break;
            }
#endif
            cdStreamStatus = CdStreamGetStatus(ch);
            if (cdStreamStatus == CDSTREAM_STATUS_QUEUED)
                break;
            if (cdStreamStatus == CDSTREAM_STATUS_READING)
            {
                cdStreamStatus = CdStreamGetStatus(ch);
                if (cdStreamStatus == CDSTREAM_STATUS_READING)
                    break;
            }
            // nothing in flight: fall through and read again
        case STATUS_IDLE:
            CdStreamRead(ch, ms_pStreamingBuffer[ch], ms_channel[ch].loadStart, ms_channel[ch].loadSize);
            ms_channel[ch].status = STATUS_LOADING;
            ms_channel[ch].loadTime = -600;
            break;
        case STATUS_LOADING:
            if (ProcessLoadingChannel(ch))
            {
                if (ms_channel[ch].status == STATUS_LOADING_LARGEFILE)
                    ProcessLoadingChannel(ch);
                ms_channelError = -1;
            }
            break;
        default:
            break;
        }
    }

    CLoadingScreen::Continue();
}

int32 CStreaming::GetDiscInDrive()
{
    int32 status = CdStreamGetStatus(0);

    if (ms_channel[0].status == STATUS_LOADING)
    {
        CdStreamSync(0);
        ProcessLoadingChannel(0);
    }

    if (ms_channel[0].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(0);

    if (status != 0)
        return -1;

    CdStreamRead(0, ms_pStreamingBuffer[0], 0, 1);
    return 0;
}

void CStreaming::AddModelsToRequestList(const CVector &posn, uint32 reqFlag)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY, nDistX, nDistY;
    Int32 LoopX, LoopY;
    float radius = 80.0f;

    if (CGame::currArea != AREA_MAIN_MAP)
        radius = 40.0f;

    MinX = posn.x - radius;
    MaxX = posn.x + radius;
    MinY = posn.y - radius;
    MaxY = posn.y + radius;

    int32 visAreaSector = radius / WORLD_SECTOR_SIZE;

    nMiddleX = CMaths::Floor(posn.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nMiddleY = CMaths::Floor(posn.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nLeft = CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nLeft = nLeft > 0 ? nLeft : 0;
    nBottom = CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nBottom = nBottom > 0 ? nBottom : 0;
    nRight = CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nRight = nRight < WORLD_MAX_SECTOR_X ? nRight : WORLD_MAX_SECTOR_X;
    nTop = CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nTop = nTop < WORLD_MAX_SECTOR_Y ? nTop : WORLD_MAX_SECTOR_Y;

    CWorld::AdvanceCurrentScanCode();

    nDistY = nBottom - nMiddleY;
    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);
            nDistX = LoopX - nMiddleX;
            if (nDistX * nDistX + nDistY * nDistY <= (visAreaSector - 1) * (visAreaSector - 1))
            {
                ProcessEntitiesInSectorList(sector.GetOverlapBuildingPtrList(), reqFlag);
                ProcessEntitiesInSectorList(rsector.GetOverlapObjectPtrList(), reqFlag);
                ProcessEntitiesInSectorList(sector.GetOverlapDummyPtrList(), reqFlag);
            }
            else if (nDistX * nDistX + nDistY * nDistY <= (visAreaSector + 2) * (visAreaSector + 2))
            {
                ProcessEntitiesInSectorList(sector.GetOverlapBuildingPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                            radius, reqFlag);
                ProcessEntitiesInSectorList(rsector.GetOverlapObjectPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                            radius, reqFlag);
                ProcessEntitiesInSectorList(sector.GetOverlapDummyPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                            radius, reqFlag);
            }
        }
        nDistY++;
    }
}

void CStreaming::ProcessEntitiesInSectorList(CPtrList &list, float CenterX, float CenterY, float MinX, float MinY,
                                             float MaxX, float MaxY, float radius, uint32 reqFlag)
{
    float DistanceSqr;
    CBaseModelInfo *pModelInfo;
    CTimeInfo *pTimeInfo;
    float maxDist;
    float radiusSqr = radius * radius;

    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
            continue;
        pEntity->SetScanCode(CWorld::GetCurrentScanCode());

        if (!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) && !pEntity->m_nFlags.bStreamingDontDelete &&
            pEntity->IsInCurrentArea() && pEntity->m_nFlags.bIsVisible && !pEntity->m_nFlags.bDontStream)
        {
            pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
                continue;

            maxDist = CMaths::Min(radiusSqr, pModelInfo->GetLodDistance() * pModelInfo->GetLodDistance());

            if (pEntity->GetPosition().x > MinX && pEntity->GetPosition().x < MaxX && pEntity->GetPosition().y > MinY &&
                pEntity->GetPosition().y < MaxY)
            {
                DistanceSqr = (CenterX - pEntity->GetPosition().x) * (CenterX - pEntity->GetPosition().x) +
                              (CenterY - pEntity->GetPosition().y) * (CenterY - pEntity->GetPosition().y);
                if (DistanceSqr < maxDist)
                {
                    if (pModelInfo->GetRwObject() && !pEntity->GetRwObject())
                        pEntity->CreateRwObject();
                    RequestModel(pEntity->GetModelIndex(), reqFlag);
                }
            }
        }
    }
}

void CStreaming::ProcessEntitiesInSectorList(CPtrList &list, uint32 reqFlag)
{
    CBaseModelInfo *pModelInfo;
    CTimeInfo *pTimeInfo;

    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
            continue;
        pEntity->SetScanCode(CWorld::GetCurrentScanCode());

        // One condition, an operand per line: the columns of its first two lines fit
        // `if(!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) &&` and
        // `!pEntity->m_nFlags.bStreamingDontDelete &&` exactly; IsInCurrentArea is called on the third line, the
        // bitfields are tested on the fourth.
        if (!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) && !pEntity->m_nFlags.bStreamingDontDelete &&
            pEntity->IsInCurrentArea() && pEntity->m_nFlags.bIsVisible && !pEntity->m_nFlags.bDontStream)
        {
            pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
                continue;

            if (pModelInfo->GetRwObject() && !pEntity->GetRwObject())
                pEntity->CreateRwObject();
            RequestModel(pEntity->GetModelIndex(), reqFlag);
        }
    }
}

void CStreaming::AddLodsToRequestList(const CVector &posn, uint32 reqFlag)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY, nDistX, nDistY;
    Int32 LoopX, LoopY;
    float radius = CRenderer::ms_fFarClipPlane;

    MinX = posn.x - radius;
    MaxX = radius + posn.x;
    MinY = posn.y - radius;
    MaxY = radius + posn.y;

    int32 visAreaSector;

    nLeft = MinX / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
    nLeft = nLeft > 0 ? nLeft : 0;
    nBottom = MinY / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
    nBottom = nBottom > 0 ? nBottom : 0;
    nRight = MaxX / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
    nRight = nRight < 29 ? nRight : 29;
    nTop = MaxY / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
    nTop = nTop < 29 ? nTop : 29;

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            ProcessEntitiesInSectorList(CWorld::GetLodPtrList(LoopX, LoopY), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                        radius, reqFlag);
        }
    }
}

void CStreaming::InstanceLoadedModels(const CVector &posn)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY;
    Int32 LoopX, LoopY;
    float radius = 80.0f;

    if (CGame::currArea != AREA_MAIN_MAP)
        radius = 40.0f;

    MinX = posn.x - radius;
    MaxX = posn.x + radius;
    MinY = posn.y - radius;
    MaxY = posn.y + radius;

    nLeft = CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nLeft = nLeft > 0 ? nLeft : 0;
    nBottom = CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nBottom = nBottom > 0 ? nBottom : 0;
    nRight = CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nRight = nRight < WORLD_MAX_SECTOR_X ? nRight : WORLD_MAX_SECTOR_X;
    nTop = CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nTop = nTop < WORLD_MAX_SECTOR_Y ? nTop : WORLD_MAX_SECTOR_Y;

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);
            InstanceLoadedModelsInSectorList(sector.GetOverlapBuildingPtrList());
            InstanceLoadedModelsInSectorList(rsector.GetOverlapObjectPtrList());
            InstanceLoadedModelsInSectorList(sector.GetOverlapDummyPtrList());
        }
    }
}

void CStreaming::InstanceLoadedModelsInSectorList(CPtrList &list)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->IsInCurrentArea() && !pEntity->GetRwObject())
            pEntity->CreateRwObject();
    }
}

bool CStreaming::IsObjectInCdImage(int32 index)
{
    uint32 posn, size;
    return ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);
}

void CStreaming::RequestModel(int32 index, int32 flags)
{
#ifdef SAMP_BUILD
    if (index < 0 || index >= RESOURCE_ID_LISTS)
        return;
    // Never enqueue a model slot with no CBaseModelInfo or missing IMG entry;
    // GetNextFileOnCd / RequestModelStream dereference pModelInfo unconditionally.
    if (index < RESOURCE_ID_TXD && !CModelInfo::GetModelInfo(index))
        return;
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_NOTLOADED &&
        !(index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL) &&
        ms_aInfoForModel[index].GetCdSize() == 0)
        return;
#endif
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADREQUESTED)
    {
        if ((flags & STRFLAG_PRIORITY_LOAD) && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            ms_numPriorityRequests++;
            ms_aInfoForModel[index].SetFlag(STRFLAG_PRIORITY_LOAD);
        }
    }
    else if (ms_aInfoForModel[index].GetStatus() != STRINFO_NOTLOADED)
        flags &= ~STRFLAG_PRIORITY_LOAD;

    ms_aInfoForModel[index].SetFlag(flags);

    switch (ms_aInfoForModel[index].GetStatus())
    {
    case STRINFO_LOADED:
        if (ms_aInfoForModel[index].InList())
        {
            ms_aInfoForModel[index].RemoveFromList();
            if (index >= RESOURCE_ID_TXD || (CModelInfo::GetModelInfo(index)->GetModelType() != MI_TYPE_PED &&
                                             CModelInfo::GetModelInfo(index)->GetModelType() != MI_TYPE_VEHICLE))
            {
                if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                    ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
            }
        }
        break;
    case STRINFO_LOADREQUESTED:
    case STRINFO_LOADING:
    case STRINFO_LOADING_LARGEFILE:
        break;
    case STRINFO_NOTLOADED:
        if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL)
        {
            ms_aInfoForModel[index].SetStatus(STRINFO_LOADED);
            break;
        }
        if (index < RESOURCE_ID_TXD)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
#ifdef SAMP_BUILD
            if (pModelInfo)
            {
                int32 animFileIndex = pModelInfo->GetAnimFileIndex();
                if (animFileIndex >= 0 && animFileIndex < (RESOURCE_ID_RRR - RESOURCE_ID_IFP))
                    RequestAnimations(animFileIndex, STRFLAG_FORCE_LOAD);
            }
#else
            int32 animFileIndex = pModelInfo->GetAnimFileIndex();
            if (animFileIndex != -1)
                RequestAnimations(animFileIndex, STRFLAG_FORCE_LOAD);
#endif
        }
        ms_aInfoForModel[index].AddToList(ms_pStartRequestedList);
        ms_numModelsRequested++;
        if (flags & STRFLAG_PRIORITY_LOAD)
            ms_numPriorityRequests++;
        // fall through: a newly requested model takes the request's flags only
    default:
        ms_aInfoForModel[index].ClearFlags();
        ms_aInfoForModel[index].SetFlag(flags);
        ms_aInfoForModel[index].SetStatus(STRINFO_LOADREQUESTED);
        break;
    }
}

void CStreaming::RemoveModel(int32 index)
{
#ifdef SAMP_BUILD
    if (index < 0 || index >= RESOURCE_ID_LISTS)
        return;
#endif
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_NOTLOADED)
        return;

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
    {
        if (index < RESOURCE_ID_TXD)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
#ifdef SAMP_BUILD
            if (pModelInfo)
            {
                pModelInfo->DeleteRwObject();
                if (pModelInfo->GetModelType() == MI_TYPE_PED)
                {
                    for (int32 i = 0; i < 8; i++)
                    {
                        if (ms_pedsLoaded[i] == index)
                        {
                            ms_pedsLoaded[i] = -1;
                            ms_numPedsLoaded--;
                        }
                    }
                }
                if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                    RemoveCarModel(index);
            }
#else
            pModelInfo->DeleteRwObject();
            if (pModelInfo->GetModelType() == MI_TYPE_PED)
            {
                for (int32 i = 0; i < 8; i++)
                {
                    if (ms_pedsLoaded[i] == index)
                    {
                        ms_pedsLoaded[i] = -1;
                        ms_numPedsLoaded--;
                    }
                }
            }
            if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                RemoveCarModel(index);
#endif
        }
        else if (index < RESOURCE_ID_COL)
            CTxdStore::RemoveTxd(index - RESOURCE_ID_TXD);
        else if (index < RESOURCE_ID_IPL)
            CColStore::RemoveCol(index - RESOURCE_ID_COL);
        else if (index < RESOURCE_ID_DAT)
            CIplStore::RemoveIpl(index - RESOURCE_ID_IPL);
        else if (index < RESOURCE_ID_IFP)
            ThePaths.UnLoadPathFindData(index - RESOURCE_ID_DAT);
        else if (index < RESOURCE_ID_RRR)
            CAnimManager::RemoveAnimBlock(index - RESOURCE_ID_IFP);
        else if (index < RESOURCE_ID_SCM)
        {
        }
        else
            CTheScripts::StreamedScripts.RemoveStreamedScriptFromMemory(index - RESOURCE_ID_SCM);

        ms_memoryUsed -= ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
    }

    if (ms_aInfoForModel[index].InList())
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADREQUESTED)
        {
            ms_numModelsRequested--;
            if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
            {
                ms_aInfoForModel[index].ClearFlag(STRFLAG_PRIORITY_LOAD);
                ms_numPriorityRequests--;
            }
        }
        ms_aInfoForModel[index].RemoveFromList();
    }
    else if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING)
    {
        for (int32 i = 0; i < 16; i++)
        {
            if (ms_channel[0].currentLoading[i] == index)
                ms_channel[0].currentLoading[i] = -1;
            if (ms_channel[1].currentLoading[i] == index)
                ms_channel[1].currentLoading[i] = -1;
        }
    }

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING_LARGEFILE)
    {
        if (index < RESOURCE_ID_TXD)
            RpClumpGtaCancelStream();
        else if (index < RESOURCE_ID_COL)
            CTxdStore::RemoveTxd(index - RESOURCE_ID_TXD);
        else if (index < RESOURCE_ID_IPL)
            CColStore::RemoveCol(index - RESOURCE_ID_COL);
        else if (index < RESOURCE_ID_DAT)
            CIplStore::RemoveIpl(index - RESOURCE_ID_IPL);
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
            CAnimManager::RemoveAnimBlock(index - RESOURCE_ID_IFP);
        else if (index >= RESOURCE_ID_SCM)
            CTheScripts::StreamedScripts.RemoveStreamedScriptFromMemory(index - RESOURCE_ID_SCM);
    }

    ms_aInfoForModel[index].SetStatus(STRINFO_NOTLOADED);
}

void CStreaming::RequestVehicleUpgrade(int32 modelId, int32 flags)
{
    RequestModel(modelId, flags);

    int32 otherModelId = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(modelId);
    if (otherModelId != -1)
        RequestModel(otherModelId, flags);
}

bool CStreaming::HasVehicleUpgradeLoaded(int32 modelId)
{
    bool hasLoaded = HasModelLoaded(modelId);

    // a linked upgrade (one half of a pair) also needs its other half
    if (hasLoaded)
    {
        Int32 otherModelId = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(modelId);
        if (otherModelId != -1)
            hasLoaded = HasModelLoaded(otherModelId);
    }
    return hasLoaded;
}

bool CStreaming::ConvertBufferToObject(char *pBuffer, int32 index, int32 ch)
{
    CBaseModelInfo *pModelInfo;
    CStreamingInfo *pHasLoaded = &ms_aInfoForModel[index];
    RwMemory memInfo;
    int32 size;
    bool fail = false, rt;

    size = pHasLoaded->GetCdSize() * CDSTREAM_SECTOR_SIZE;
    memInfo.start = (RwUInt8 *)pBuffer;
    memInfo.length = size;

    RwStream *pStream = _rwStreamInitialize(&gStreamingStream, FALSE, rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);

    if (index < RESOURCE_ID_TXD)
    {
        pModelInfo = CModelInfo::GetModelInfo(index);
        int32 animBlockIndex = pModelInfo->GetAnimFileIndex();

        modelNightBoost = index == MODEL_DES_CN2_DETAIL4 || index == MODEL_CUNTWCRIDGE || index == MODEL_CUNTWROAD29;
        modelForceColorAlpha = index == MODEL_CUNTELUNGRDJ;

        if (animBlockIndex == -1 || CAnimManager::GetAnimationBlock(animBlockIndex)->m_loaded)
        {
            if (animBlockIndex != -1)
                CAnimManager::AddAnimBlockRef(animBlockIndex);

            CTxdStore::SetCurrentTxd(pModelInfo->GetTexDictionary(), GetModelCDName(index));

            if (pModelInfo->GetRwModelType() == rpATOMIC)
            {
                RtDict *pUVDict = NULL;
                RwChunkHeaderInfo chunkHeader;

                RwStreamReadChunkHeaderInfo(pStream, &chunkHeader);
                if (chunkHeader.type == rwID_UVANIMDICT)
                {
                    pUVDict = RtDictSchemaStreamReadDict(&_rpUVAnimDictSchema, pStream);
                    RtDictSchemaSetCurrentDict(&_rpUVAnimDictSchema, pUVDict);
                }
                RwStreamClose(pStream, &memInfo);
                RwStream *pStream =
                    _rwStreamInitialize(&gStreamingStream, FALSE, rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);
                rt = CFileLoader::LoadAtomicFile(pStream, index);
                if (pUVDict)
                    RtDictDestroy(pUVDict);
            }
            else
            {
                if (pModelInfo->GetModelType() == MI_TYPE_PED)
                {
                }
                rt = CFileLoader::LoadClumpFile(pStream, index);
            }

            if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING_LARGEFILE)
            {
                if (animBlockIndex != -1)
                    CAnimManager::RemoveAnimBlockRefWithoutDelete(animBlockIndex);
                if (rt == true && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                    AddToLoadedVehiclesList(index);
            }

            if (!rt)
            {
                RemoveModel(index);
                RequestModel(index, ms_aInfoForModel[index].GetFlags());
                RwStreamClose(pStream, &memInfo);
                return false;
            }
        }
        else
        {
            RemoveModel(index);
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_COL && index < RESOURCE_ID_IPL)
    {
        if (!CColStore::LoadCol(index - RESOURCE_ID_COL, (uint8 *)pBuffer, size))
        {
            RemoveModel(index);
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_IPL && index < RESOURCE_ID_DAT)
    {
        if (!CIplStore::LoadIpl(index - RESOURCE_ID_IPL, (uint8 *)pBuffer, size))
        {
            RemoveModel(index);
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_DAT && index < RESOURCE_ID_IFP)
    {
        ThePaths.LoadPathFindData(pStream, index - RESOURCE_ID_DAT);
    }
    else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
    {
        if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD) &&
            !AreAnimsUsedByRequestedModels(index - RESOURCE_ID_IFP))
        {
            RemoveModel(index);
            RwStreamClose(pStream, &memInfo);
            return false;
        }
#ifdef SAMP_BUILD
        int32 prevAnimBlocks = CAnimManager::GetNumAnimBlocks();
        int32 ifpSlot = index - RESOURCE_ID_IFP;
#endif
        CAnimManager::LoadAnimFile(pStream, true, NULL);
#ifdef SAMP_BUILD
        // If a custom IFP's internal ANP3 library name (e.g. "NEWTHINGS") differs from its .ifp
        // filename (e.g. "REALLIFE.ifp"), alias the requested streaming block to the loaded anims
        // so both library names resolve cleanly without re-streaming on every ApplyAnimation RPC.
        if (CAnimBlock *reqBlk = CAnimManager::GetAnimationBlock(ifpSlot))
        {
            if (!reqBlk->m_loaded && CAnimManager::GetNumAnimBlocks() > prevAnimBlocks)
            {
                CAnimBlock *loadedBlk = CAnimManager::GetAnimationBlock(CAnimManager::GetNumAnimBlocks() - 1);
                if (loadedBlk && loadedBlk->m_loaded)
                {
                    reqBlk->m_animIndex = loadedBlk->m_animIndex;
                    reqBlk->m_numAnims = loadedBlk->m_numAnims;
                    reqBlk->m_firstAssocGroup = loadedBlk->m_firstAssocGroup;
                    reqBlk->m_loaded = true;
                }
            }
        }
#endif
        CAnimManager::CreateAnimAssocGroups();
    }
    else if (index >= RESOURCE_ID_RRR && index < RESOURCE_ID_SCM)
    {
        CVehicleRecording::Load(pStream, index - RESOURCE_ID_RRR, size);
    }
    else if (index >= RESOURCE_ID_SCM)
    {
        CTheScripts::StreamedScripts.LoadStreamedScript(pStream, index - RESOURCE_ID_SCM);
    }

    RwStreamClose(pStream, &memInfo);

    if (index < RESOURCE_ID_TXD)
    {
        if (pModelInfo->GetModelType() != MI_TYPE_VEHICLE && pModelInfo->GetModelType() != MI_TYPE_PED)
        {
            CAtomicModelInfo *pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
            if (pAtomicModelInfo)
                pAtomicModelInfo->SetAlpha(pHasLoaded->GetFlags() & (STRFLAG_LOADSCENE | STRFLAG_MISSION_REQUIRED) ? 255
                                                                                                                   : 0);
            if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                pHasLoaded->AddToList(ms_pStartLoadedList);
        }
    }
    else if (index < RESOURCE_ID_COL || (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR) ||
             index >= RESOURCE_ID_SCM)
    {
        if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
            pHasLoaded->AddToList(ms_pStartLoadedList);
    }

    if (pHasLoaded->GetStatus() != STRINFO_LOADING_LARGEFILE)
    {
        pHasLoaded->SetStatus(STRINFO_LOADED);
        ms_memoryUsed += ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
    }

    return true;
}

bool CStreaming::FinishLoadingLargeFile(char *pBuffer, int32 index)
{
    CStreamingInfo *pHasLoaded = &ms_aInfoForModel[index];
    RwMemory memInfo;
    int32 size;
    bool fail = false, rt;
    CBaseModelInfo *pModelInfo;

    if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING_LARGEFILE)
    {
        if (index < RESOURCE_ID_TXD)
            CModelInfo::GetModelInfo(index)->RemoveRef();
        return false;
    }

    size = ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
    memInfo.start = (RwUInt8 *)pBuffer;
    memInfo.length = size;

    RwStream *pStream = _rwStreamInitialize(&gStreamingStream, FALSE, rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);

    if (index < RESOURCE_ID_TXD)
    {
        pModelInfo = CModelInfo::GetModelInfo(index);
        CTxdStore::SetCurrentTxd(pModelInfo->GetTexDictionary(), NULL);
        rt = CFileLoader::FinishLoadClumpFile(pStream, index);
        if (rt == true)
            rt = AddToLoadedVehiclesList(index);
        pModelInfo->RemoveRef();
        CTxdStore::RemoveRefWithoutDelete(pModelInfo->GetTexDictionary());
        if (pModelInfo->GetAnimFileIndex() != -1)
            CAnimManager::RemoveAnimBlockRefWithoutDelete(pModelInfo->GetAnimFileIndex());
    }
    else if (index < RESOURCE_ID_COL)
    {
        CTxdStore::AddRef(index - RESOURCE_ID_TXD);
        rt = CTxdStore::FinishLoadTxd(index - RESOURCE_ID_TXD, pStream);
        CTxdStore::RemoveRefWithoutDelete(index - RESOURCE_ID_TXD);
    }

    RwStreamClose(pStream, &memInfo);

    pHasLoaded->SetStatus(STRINFO_LOADED);
    ms_memoryUsed += pHasLoaded->GetCdSize() * CDSTREAM_SECTOR_SIZE;

    if (!rt)
    {
        RemoveModel(index);
        RequestModel(index, pHasLoaded->GetFlags());
        return false;
    }

    return true;
}

bool CStreaming::ProcessLoadingChannel(int32 ch)
{
    int32 status = CdStreamGetStatus(ch);
    int32 index;
    int32 i;
    int32 size;
    int32 txd;

    if (status == CDSTREAM_STATUS_READING)
        return false;
    if (status == CDSTREAM_STATUS_QUEUED)
        return false;

    if (status == 0)
    {
        if (ms_channel[ch].status == STATUS_LOADING_LARGEFILE)
        {
            index = ms_channel[ch].currentLoading[0];
            ms_channel[ch].status = STATUS_IDLE;
            FinishLoadingLargeFile(&ms_pStreamingBuffer[ch][ms_channel[ch].bufferOffset[0] * CDSTREAM_SECTOR_SIZE],
                                   index);
            ms_channel[ch].currentLoading[0] = -1;
        }
        else
        {
            ms_channel[ch].status = STATUS_IDLE;
            for (i = 0; i < 16; i++)
            {
                if (ms_channel[ch].currentLoading[i] != -1)
                {
                    index = ms_channel[ch].currentLoading[i];

                    size = ms_aInfoForModel[index].GetCdSize();

                    if (index < RESOURCE_ID_TXD && CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE &&
                        ms_vehiclesLoaded.CountMembers() >= desiredNumVehiclesLoaded && !RemoveLoadedVehicle() &&
                        !ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                    {
                        RemoveModel(index);
                        if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                            RequestModel(index, ms_aInfoForModel[index].GetFlags());
                        continue;
                    }

                    if (!(index >= RESOURCE_ID_IPL && index < RESOURCE_ID_DAT))
                        MakeSpaceFor(size * CDSTREAM_SECTOR_SIZE);

                    emu_ArraysShareResource(1);
                    ConvertBufferToObject(
                        &ms_pStreamingBuffer[ch][ms_channel[ch].bufferOffset[i] * CDSTREAM_SECTOR_SIZE], index, ch);
                    emu_ArraysShareResource(0);

                    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING_LARGEFILE)
                    {
                        ms_channel[ch].status = STATUS_LOADING_LARGEFILE;
                        ms_channel[ch].bufferOffset[0] = ms_channel[ch].bufferOffset[i];
                        ms_channel[ch].currentLoading[0] = index;
                        if (i != 0)
                            ms_channel[ch].currentLoading[i] = -1;
                    }
                    else
                        ms_channel[ch].currentLoading[i] = -1;
                }
            }
        }

        if (ms_bLoadingBigModel && ms_channel[ch].status != STATUS_LOADING_LARGEFILE)
        {
            ms_bLoadingBigModel = false;
            for (i = 0; i < 16; i++)
                ms_channel[1].currentLoading[i] = -1;
        }
    }

    if (status != 0)
    {
        ms_channel[ch].status = STATUS_ERROR;
        ms_channel[ch].error = status;
        if (ms_channelError != -1)
            return false;
        ms_channelError = ch;
        RetryLoadFile(ch);
    }

    return true;
}

int32 CStreaming::GetNextFileOnCd(int32 cdPosn, bool bUsePriority)
{
    CStreamingInfo *pRequest, *pNextRequest;
    uint32 nextPosnOnCd = -1;
    uint32 firstPosnOnCd = -1;
    int32 firstOnCdIndex = -1;
    int32 nextOnCdIndex = -1;
    int32 index;
    uint32 posn;

    pRequest = ms_pStartRequestedList->GetNext();
#ifdef SAMP_BUILD
    while (pRequest && pRequest != ms_pEndRequestedList)
#else
    while (pRequest != ms_pEndRequestedList)
#endif
    {
        index = (int32)(pRequest - ms_aInfoForModel);
        pNextRequest = pRequest->GetNext();

        if (bUsePriority && ms_numPriorityRequests != 0 && !pRequest->IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            pRequest = pNextRequest;
            continue;
        }

        if (index < RESOURCE_ID_TXD)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
#ifdef SAMP_BUILD
            if (!pModelInfo)
            {
                RemoveModel(index);
                pRequest = pNextRequest;
                continue;
            }
            int32 status;
            int32 animIndex = pModelInfo->GetAnimFileIndex();
            if (animIndex >= 0 && animIndex < (RESOURCE_ID_RRR - RESOURCE_ID_IFP))
            {
                status = ms_aInfoForModel[animIndex + RESOURCE_ID_IFP].GetStatus();
                if (status != STRINFO_LOADED && status != STRINFO_LOADING)
                {
                    RequestModel(animIndex + RESOURCE_ID_IFP, STRFLAG_FORCE_LOAD);
                    pRequest = pNextRequest;
                    continue;
                }
            }
#else
            int32 status;
            int32 animIndex = pModelInfo->GetAnimFileIndex();
            if (animIndex != -1)
            {
                status = ms_aInfoForModel[animIndex + RESOURCE_ID_IFP].GetStatus();
                if (status != STRINFO_LOADED && status != STRINFO_LOADING)
                {
                    RequestModel(animIndex + RESOURCE_ID_IFP, STRFLAG_FORCE_LOAD);
                    pRequest = pNextRequest;
                    continue;
                }
            }
#endif
        }
        else if (index < RESOURCE_ID_COL)
        {
#ifdef SAMP_BUILD
            int32 txdSlot = index - RESOURCE_ID_TXD;
            int32 parentTxd = CTxdStore::IsValidSlot(txdSlot) ? CTxdStore::GetParentTxdSlot(txdSlot) : -1;
            if (parentTxd >= 0 && parentTxd < (RESOURCE_ID_COL - RESOURCE_ID_TXD))
#else
            int32 parentTxd = CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD);
            if (parentTxd != -1)
#endif
            {
                int32 status = ms_aInfoForModel[parentTxd + RESOURCE_ID_TXD].GetStatus();
                if (status != STRINFO_LOADED && status != STRINFO_LOADING)
                {
                    RequestModel(parentTxd + RESOURCE_ID_TXD, STRFLAG_FORCE_LOAD);
                    pRequest = pNextRequest;
                    continue;
                }
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            // the anims wait for MODEL_MALE01
            if (CCutsceneMgr::IsCutsceneProcessing() || ms_aInfoForModel[MODEL_MALE01].GetStatus() != STRINFO_LOADED)
            {
                pRequest = pNextRequest;
                continue;
            }
        }

        posn = ms_aInfoForModel[index].GetCdPosn();
        if (posn < firstPosnOnCd)
        {
            firstPosnOnCd = posn;
            firstOnCdIndex = index;
        }
        if (posn < nextPosnOnCd && posn >= cdPosn)
        {
            nextPosnOnCd = posn;
            nextOnCdIndex = index;
        }
        pRequest = pNextRequest;
    }

    if (nextOnCdIndex == -1)
        nextOnCdIndex = firstOnCdIndex;

    if (nextOnCdIndex == -1 && ms_numPriorityRequests != 0)
    {
        ms_numPriorityRequests = 0;
        return GetNextFileOnCd(cdPosn, false);
    }

    return nextOnCdIndex;
}

int32 CStreaming::GetCdImageOffset(int32 cdPosn)
{
    int32 nearestImg = -1;
    int32 nearestDist = 0x7fffffff;
    int32 dist;
    int32 i;

    if (cdPosn > ms_imageOffsets[ms_lastImageRead] && cdPosn <= ms_imageOffsets[ms_lastImageRead] + ms_imageSize)
        return ms_imageOffsets[ms_lastImageRead];

    if (CFileMgr::IsDVDDualLayer())
    {
        for (i = 0; i < 6; i++)
        {
            if (ms_imageOffsets[i] != -1)
            {
                if (cdPosn <= ms_imageOffsets[i])
                    dist = ms_imageOffsets[i] - cdPosn;
                else
                    dist = cdPosn - ms_imageOffsets[i] - ms_imageSize;

                if (!(cdPosn < CFileMgr::ms_layerStart && ms_imageOffsets[i] > CFileMgr::ms_layerStart) &&
                    !(cdPosn > CFileMgr::ms_layerStart && ms_imageOffsets[i] < CFileMgr::ms_layerStart))
                {
                    if (dist < nearestDist)
                    {
                        nearestImg = i;
                        nearestDist = dist;
                    }
                }
            }
        }
    }

    if (nearestImg == -1)
    {
        for (i = 0; i < 6; i++)
        {
            if (ms_imageOffsets[i] != -1)
            {
                if (cdPosn <= ms_imageOffsets[i])
                    dist = ms_imageOffsets[i] - cdPosn;
                else
                    dist = cdPosn - ms_imageOffsets[i] - ms_imageSize;

                if (dist < nearestDist)
                {
                    nearestImg = i;
                    nearestDist = dist;
                }
            }
        }
    }

    ms_lastImageRead = nearestImg;
    return ms_imageOffsets[nearestImg];
}

void CStreaming::ForceLayerToRead(int32 layer)
{
    gbForceLayerRead = true;
}

void CStreaming::RequestModelStream(int32 ch)
{
    CStreamingInfo *pToLoad;
    uint32 startPosn;
    uint32 posn, size;
    int32 index;
    int32 totalSize = 0;
    int32 i;
    int32 txdIndex;
    int32 cdPosn = CdStreamGetLastPosn();
    bool bIsLoadingPed = false;
    bool bIsLoadingLargeFile = false;
    bool bOnHardDrive = false;
    bool bCopyToHardDrive = false;
    int32 aIndex[16];
    int32 numIndex = 0;

    index = GetNextFileOnCd(cdPosn, true);
    if (index != -1)
    {
        while (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD) &&
               index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR &&
               !AreAnimsUsedByRequestedModels(index - RESOURCE_ID_IFP))
        {
            RemoveModel(index);
            ms_aInfoForModel[index].GetCdPosnAndSize(startPosn, size);
            index = GetNextFileOnCd(startPosn + size, true);
            if (index == -1)
                return;
        }

        ms_aInfoForModel[index].GetCdPosnAndSize(startPosn, size);

        if (size > ms_streamingBufferSize)
        {
            if (ch == 1 || ms_channel[1].status != STATUS_IDLE)
                return;
            ms_bLoadingBigModel = true;
        }

        for (i = 0; i < 16 && index != -1; i++)
        {
            if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADREQUESTED)
                break;

            ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);

            if (ms_numPriorityRequests != 0 && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
                break;

            if (index < RESOURCE_ID_TXD)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
#ifdef SAMP_BUILD
                if (!pModelInfo)
                    break;
#endif
                if (bIsLoadingPed && pModelInfo->GetModelType() == MI_TYPE_PED)
                    break;
                if (bIsLoadingLargeFile && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                    break;

                int32 animIndex = pModelInfo->GetAnimFileIndex();
#ifdef SAMP_BUILD
                if (animIndex >= 0 && animIndex < (RESOURCE_ID_RRR - RESOURCE_ID_IFP))
#else
                if (animIndex != -1)
#endif
                {
                    if (ms_aInfoForModel[animIndex + RESOURCE_ID_IFP].GetStatus() != STRINFO_LOADED &&
                        ms_aInfoForModel[animIndex + RESOURCE_ID_IFP].GetStatus() != STRINFO_LOADING)
                        break;
                }
            }
            else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
            {
                if (CCutsceneMgr::IsCutsceneProcessing() ||
                    ms_aInfoForModel[MODEL_MALE01].GetStatus() != STRINFO_LOADED)
                    break;
            }
            // a non-model resource over 200 sectors counts as a large file, as a vehicle does
            else if (bIsLoadingLargeFile && size > 200)
                break;

            ms_channel[ch].currentLoading[i] = index;
            ms_channel[ch].bufferOffset[i] = totalSize;

            // Unconfirmed: dead PS2 hard-drive code (folded away after mem2reg). The DWARF declares the locals it used
            // (bOnHardDrive, bCopyToHardDrive and numIndex as constant 0, aIndex without a location), and the
            // original's loop phi order (index, totalSize, bIsLoadingLargeFile, bIsLoadingPed, i) needs each of the
            // three stored in a block of its own, so that mem2reg takes the phi path for them before reaching i
            // (docs/decompiling.md §4.9, dead stores to const locals). What the statements were and where they stood
            // can't be recovered: this block before the outer `if`, before or after the loop, or at the top, middle
            // or end of its body all give the same code and the same DWARF (#1105).
            if (bCopyToHardDrive)
            {
                aIndex[numIndex++] = index;
                bOnHardDrive = true;
                bCopyToHardDrive = false;
            }

            totalSize += size;

            if (totalSize > ms_streamingBufferSize && i > 0)
            {
                totalSize -= size;
                break;
            }

            if (index < RESOURCE_ID_TXD)
            {
                if (CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_PED)
                    bIsLoadingPed = true;
                if (CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE)
                    bIsLoadingLargeFile = true;
            }
            else
            {
                if (size > 200)
                    bIsLoadingLargeFile = true;
            }

            ms_aInfoForModel[index].SetStatus(STRINFO_LOADING);
            ms_aInfoForModel[index].RemoveFromList();
            ms_numModelsRequested--;
            if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
            {
                ms_aInfoForModel[index].ClearFlag(STRFLAG_PRIORITY_LOAD);
                ms_numPriorityRequests--;
            }

            index = ms_aInfoForModel[index].GetNextModelOnCd();
        }

        for (; i < 16; i++)
            ms_channel[ch].currentLoading[i] = -1;

        CdStreamRead(ch, ms_pStreamingBuffer[ch], startPosn, totalSize);

        ms_channel[ch].status = STATUS_LOADING;
        ms_channel[ch].loadTime = 0;
        ms_channel[ch].loadStart = startPosn;
        ms_channel[ch].loadSize = totalSize;
        ms_channel[ch].attempts = 0;

        if (gbForceLayerRead == true)
            gbForceLayerRead = false;
    }
}

void CStreaming::LoadRequestedModels()
{
    static int32 currentChannel;

    if (ms_bLoadingBigModel)
        currentChannel = 0;

    if (ms_channel[currentChannel].status != STATUS_IDLE)
        ProcessLoadingChannel(currentChannel);

    if (!ms_bLoadingBigModel)
    {
        if (ms_channel[1 - currentChannel].status == STATUS_IDLE)
            RequestModelStream(1 - currentChannel);
        if (ms_channel[currentChannel].status == STATUS_IDLE && !ms_bLoadingBigModel)
            RequestModelStream(currentChannel);
    }

    if (ms_channel[currentChannel].status != STATUS_LOADING_LARGEFILE)
        currentChannel = 1 - currentChannel;
}

CStreamingInfo **sorted;
int numberOfEntries;
bool hasSortError;

// original bug: qsort passes pointers to sorted's elements (CStreamingInfo **), but they're read as the
// CStreamingInfos themselves
int CompareRequest(const void *a, const void *b)
{
    CStreamingInfo *A = (CStreamingInfo *)a;
    CStreamingInfo *B = (CStreamingInfo *)b;

    if (a < sorted || a > sorted + numberOfEntries || b < sorted || b > sorted + numberOfEntries)
    {
        hasSortError = true;
        return 0;
    }

    return A->GetCdPosn() < B->GetCdPosn() ? -1 : 1;
}

void SortRequests(CStreamingInfo **start, CStreamingInfo **end)
{
    static bool inSort;

    if (inSort)
        return;
    inSort = true;

    int count = 0;
    CStreamingInfo *cur;

    for (cur = *start; cur != *end; cur = cur->GetNext())
        count++;

    numberOfEntries = count;

    if (count > 2)
    {
        sorted = (CStreamingInfo **)malloc((count + 2) * sizeof(CStreamingInfo *));
        memset(sorted, 0, (count + 2) * sizeof(CStreamingInfo *));
        cur = *start;
        for (int i = 0; i < count; i++)
        {
            sorted[i] = cur;
            cur = cur->GetNext();
        }
        sorted[count] = cur;

        qsort(sorted + 1, count - 1, sizeof(CStreamingInfo *), CompareRequest);

        if (!hasSortError)
        {
            for (int i = 0; i < count; i++)
            {
                sorted[i + 1]->SetPrev(sorted[i]);
                sorted[i]->SetNext(sorted[i + 1]);
            }
            *end = sorted[count];
            (*end)->SetNext(NULL);
        }
        hasSortError = false;
        free(sorted);
        sorted = NULL;
    }

    inSort = false;
}

void CStreaming::LoadAllRequestedModels(bool bPriorityRequestsOnly)
{
    static bool bInsideLoadAll;
    int32 ch = 0;
    int32 numRequests;

    if (bInsideLoadAll)
        return;

    bInsideLoadAll = true;

    FlushChannels();

    numRequests = 2 * ms_numModelsRequested > 10 ? 2 * ms_numModelsRequested : 10;

    while ((ms_pEndRequestedList->GetPrev() != ms_pStartRequestedList || ms_channel[0].status != STATUS_IDLE ||
            ms_channel[1].status != STATUS_IDLE) &&
           numRequests > 0)
    {
        if (ms_bLoadingBigModel)
            ch = 0;

        if (ms_channel[ch].status != STATUS_IDLE)
        {
            CdStreamSync(ch);
            ms_channel[ch].loadTime = 100;
        }

        if (ms_channel[ch].status == STATUS_LOADING)
        {
            ProcessLoadingChannel(ch);
            if (ms_channel[ch].status == STATUS_LOADING_LARGEFILE)
                ProcessLoadingChannel(ch);
        }

        if (bPriorityRequestsOnly && ms_numPriorityRequests == 0)
            break;

        if (!ms_bLoadingBigModel)
        {
            if (ms_channel[1 - ch].status == STATUS_IDLE)
                RequestModelStream(1 - ch);
            if (ms_channel[ch].status == STATUS_IDLE && !ms_bLoadingBigModel)
                RequestModelStream(ch);
        }

        if (ms_channel[0].status == STATUS_IDLE && ms_channel[1].status == STATUS_IDLE)
            break;

        ch = 1 - ch;
        numRequests--;
    }

    FlushChannels();
    bInsideLoadAll = false;

#ifdef SAMP_BUILD
    TextureDatabaseRuntime::UpdateStreaming(0.0f, !bPriorityRequestsOnly);
#else
    TextureDatabaseRuntime::UpdateStreaming(0.0f, true);
#endif
}

void CStreaming::SetLoadVehiclesInLoadScene(bool bLoad)
{
    bLoadVehiclesWhenLoadingScene = bLoad;
}

void CStreaming::RequestFilesInChannel(int32 ch)
{
    for (int32 i = 0; i < 16; i++)
    {
        int32 index = ms_channel[ch].currentLoading[i];
        if (index != -1)
        {
            int32 flags = ms_aInfoForModel[index].GetFlags();
            RemoveModel(index);
            RequestModel(index, flags);
        }
    }
}

void CStreaming::FlushChannels()
{
    renderQueue->QueueCommand(rqCleanup);
    renderQueue->ApplyQueued();

    if (ms_channel[1].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(1);

    if (ms_channel[0].status == STATUS_LOADING)
    {
        CdStreamSync(0);
        ms_channel[0].loadTime = 100;
        ProcessLoadingChannel(0);
    }
    if (ms_channel[0].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(0);

    if (ms_channel[1].status == STATUS_LOADING)
    {
        CdStreamSync(1);
        ms_channel[1].loadTime = 100;
        ProcessLoadingChannel(1);
    }
    if (ms_channel[1].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(1);

    TextureDatabaseRuntime::UpdateStreaming(0.0f, true);
}

void CStreaming::FlushRequestList()
{
    CStreamingInfo *pRequest;
    CStreamingInfo *pNextRequest;

    pRequest = ms_pStartRequestedList->GetNext();
    while (pRequest != ms_pEndRequestedList)
    {
        pNextRequest = pRequest->GetNext();
        RemoveModel(pRequest - ms_aInfoForModel);
        pRequest = pNextRequest;
    }
    FlushChannels();
}

void CStreaming::LoadScene(const CVector &posn)
{
    eLevelName level = CTheZones::GetLevelFromPosition(&posn);
    CVector playerCoors(0.0f, 0.0f, 0.0f);

    bLoadingScene = true;

    if (CWorld::Players[0].pPed)
        playerCoors = FindPlayerCoors(-1);

    CStreamingInfo *pToDelete, *pPrev;
    int32 index;

    pToDelete = ms_pEndRequestedList->GetPrev();
    while (pToDelete != ms_pStartRequestedList)
    {
        pPrev = pToDelete->GetPrev();
        index = pToDelete - ms_aInfoForModel;
        if (!pToDelete->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD |
                                  STRFLAG_PRIORITY_LOAD | STRFLAG_LOADSCENE))
            RemoveModel(index);
        pToDelete = pPrev;
    }

    CRenderer::SetIsLoadingPriority(false);
    DeleteAllRwObjects();
    RequestBigBuildings(posn);
    CIplStore::LoadIpls(posn, true);
    LoadAllRequestedModels(false);
    AddModelsToRequestList(posn, STRFLAG_LOADSCENE);
    CRadar::StreamRadarSections(posn);
    ThePaths.LoadSceneForPathNodes(posn);

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (bLoadVehiclesWhenLoadingScene &&
            CTheZones::GetZoneInfo(&posn, NULL) != CTheZones::GetZoneInfo(&playerCoors, NULL))
        {
            for (int32 i = 0; i < 5; i++)
                LoadZoneVehicle(posn);
        }
        StreamCopModels(level);
    }

    LoadAllRequestedModels(false);
    InstanceLoadedModels(posn);
    ClearFlagForAll(STRFLAG_LOADSCENE);
    bLoadingScene = false;

    if (CWorld::Players[0].pPed)
        CPopulation::ManageAllPopulation();
}

void CStreaming::ClearFlagForAll(uint32 flag)
{
    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
        ms_aInfoForModel[i].ClearFlag(flag);
}

void CStreaming::LoadSceneCollision(const CVector &posn)
{
    CColStore::LoadCollision(posn, true);
    CIplStore::LoadIpls(posn, true);
    LoadAllRequestedModels(false);
}

void CStreaming::DeleteFarAwayRwObjects(const CVector &posn)
{
}

void CStreaming::DeleteAllRwObjects()
{
    CVector cameraPosn;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 i;

    for (i = 0; i < WORLD_NUM_SECTORS_X; i++)
    {
        for (int32 j = 0; j < WORLD_NUM_SECTORS_X; j++)
        {
            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList());
        }
    }
}

void CStreaming::DeleteRwObjectsAfterDeath(const CVector &posn)
{
    CVector cameraPosn;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 i;

    posnSectorX = CMaths::Floor(posn.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    posnSectorY = CMaths::Floor(posn.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    for (i = 0; i < WORLD_NUM_SECTORS_X; i++)
    {
        for (int32 j = 0; j < WORLD_NUM_SECTORS_X; j++)
        {
            if (CMaths::Abs(posnSectorX - i) > 3.0f && CMaths::Abs(posnSectorY - j) > 3.0f)
            {
                DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList());
                DeleteRwObjectsInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList());
                DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList());
            }
        }
    }
}

void CStreaming::DeleteRwObjectsInSectorList(CPtrList &list, Int32 x, Int32 y)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (x < 0 || pEntity->LivesInThisNonOverlapSector(x, y))
        {
            if (pEntity->m_nFlags.bImBeingRendered || pEntity->m_nFlags.bStreamingDontDelete)
                continue;

            pEntity->DeleteRwObject();
        }
    }
}

void CStreaming::RemoveBigBuildings()
{
    CBuildingPool &pool = CPools::GetBuildingPool();
    CEntity *pEntity;
    int32 i;

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->m_nFlags.bIsBIGBuilding)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            if (!pEntity->m_nFlags.bImBeingRendered)
            {
                pEntity->DeleteRwObject();
                if (pModelInfo->GetNumRefs() == 0)
                    RemoveModel(pEntity->GetModelIndex());
            }
        }
    }
}

void CStreaming::RequestBigBuildings(const CVector &posn)
{
    int32 i;

    CBuildingPool &pool = CPools::GetBuildingPool();
    CEntity *pEntity;
    i = pool.GetSize();
    float farPlane = RwCameraGetFarClipPlane(TheCamera.m_pRwCamera);

    while (i--)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->m_nFlags.bIsBIGBuilding)
        {
            if (CRenderer::ShouldModelBeStreamed(pEntity, posn, farPlane))
                RequestModel(pEntity->GetModelIndex(), 0);
        }
    }
}

void CStreaming::RemoveBuildingsNotInArea(int32 area)
{
    int32 i;
    CBuildingPool &pool = CPools::GetBuildingPool();
    CEntity *pEntity;

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->GetRwObject())
        {
            if (!pEntity->IsInArea(area) && !pEntity->m_nFlags.bIsBIGBuilding && !pEntity->m_nFlags.bImBeingRendered)
            {
                CBaseModelInfo *pModelInfo;
                pEntity->DeleteRwObject();
            }
        }
    }

    CObjectPool &pool3 = CPools::GetObjectPool();
    CObject *pObject;

    for (i = pool3.GetSize(); i--;)
    {
        pObject = pool3.GetSlot(i);
        if (pObject && pObject->GetRwObject())
        {
            if (!pObject->IsInArea(area) && !pObject->m_nFlags.bImBeingRendered &&
                pObject->ObjectCreatedBy == RANDOM_OBJECT)
            {
                CBaseModelInfo *pModelInfo;
                pObject->DeleteRwObject();
            }
        }
    }

    CDummyPool &pool4 = CPools::GetDummyPool();

    for (i = pool4.GetSize(); i--;)
    {
        pEntity = pool4.GetSlot(i);
        if (pEntity && pEntity->GetRwObject())
        {
            if (!pEntity->IsInArea(area) && !pEntity->m_nFlags.bImBeingRendered)
            {
                CBaseModelInfo *pModelInfo;
                pEntity->DeleteRwObject();
            }
        }
    }
}

void CStreaming::RequestAllModels()
{
    CEntity *pEntity;
    int32 i;
    CBuildingPool &pool = CPools::GetBuildingPool();
    CDummyPool &pool3 = CPools::GetDummyPool();

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity)
            RequestModel(pEntity->GetModelIndex(), 0);
    }

    for (i = pool3.GetSize(); i--;)
    {
        pEntity = pool3.GetSlot(i);
        if (pEntity)
            RequestModel(pEntity->GetModelIndex(), 0);
    }
}

void CStreaming::RemoveAllUnusedModels()
{
    bool bOnHardDrive = false;  // unused (the original's DWARF has it)

    for (int32 i = 0; i < 50; i++)
        RemoveLoadedVehicle();

    for (int32 i = 1000; i < RESOURCE_ID_TXD; i++)
    {
        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED && CModelInfo::GetModelInfo(i)->GetNumRefs() == 0)
        {
            RemoveModel(i);
            ms_aInfoForModel[i].ClearFlags();
        }
    }
}

void CStreaming::RemoveUnusedModelsInLoadedList()
{
}

bool CStreaming::RemoveLeastUsedModel(uint32 ignoreFlags)
{
    CStreamingInfo *pToDelete;
    int32 index;

    pToDelete = ms_pEndLoadedList->GetPrev();
    while (pToDelete != ms_pStartLoadedList)
    {
        index = pToDelete - ms_aInfoForModel;
        if (!pToDelete->IsFlagSet(ignoreFlags))
        {
            if (index < RESOURCE_ID_TXD)
            {
                if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                {
                    RemoveModel(index);
                    return true;
                }
            }
            else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
            {
                if (CAnimManager::GetNumRefsToAnimBlock(index - RESOURCE_ID_IFP) == 0 &&
                    !AreAnimsUsedByRequestedModels(index - RESOURCE_ID_IFP))
                {
                    RemoveModel(index);
                    return true;
                }
            }
            else if (index >= RESOURCE_ID_SCM)
            {
                if (CTheScripts::StreamedScripts.GetNumUsersOfStreamedScript(index - RESOURCE_ID_SCM) == 0)
                {
                    RemoveModel(index);
                    return true;
                }
            }
        }
        pToDelete = pToDelete->GetPrev();
    }

    if (TheCamera.GetPosition().z - TheCamera.CalculateGroundHeight(0) > 50.0f)
    {
        if (ms_numPedsLoaded >= 5 && RemoveLoadedZoneModel())
            return true;
        if (ms_vehiclesLoaded.CountMembers() >= 5 && RemoveLoadedVehicle())
            return true;
    }

    if (!bLoadingScene)
    {
        if (DeleteLeastUsedEntityRwObject(false, ignoreFlags))
            return true;
        if (ms_numPedsLoaded >= 5 && RemoveLoadedZoneModel())
            return true;
        if ((ms_vehiclesLoaded.CountMembers() > 7 ||
             (CGame::currArea != AREA_MAIN_MAP && ms_vehiclesLoaded.CountMembers() >= 5)) &&
            RemoveLoadedVehicle())
            return true;
    }

    if (DeleteLeastUsedEntityRwObject(true, ignoreFlags))
        return true;
    if ((ms_vehiclesLoaded.CountMembers() > 7 ||
         (CGame::currArea != AREA_MAIN_MAP && ms_vehiclesLoaded.CountMembers() >= 5)) &&
        RemoveLoadedVehicle())
        return true;
    if (ms_numPedsLoaded >= 5 && RemoveLoadedZoneModel())
        return true;

    return false;
}

void CStreaming::MakeSpaceFor(int32 bytes)
{
    // never assigned: the DWARF has it constant 0 over the whole function, and the test calls RemoveLeastUsedModel
    bool deleted = false;

    while (ms_memoryUsed >= ms_memoryAvailable - bytes)
    {
        if (!RemoveLeastUsedModel(STRFLAG_LOADSCENE))
        {
            DeleteRwObjectsBehindCamera(ms_memoryAvailable - bytes);
            return;
        }
    }
}

CLink<CEntity *> *CStreaming::AddEntity(CEntity *pEntity)
{
    if (pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle())
        return NULL;

    CLink<CEntity *> *pLink = ms_rwObjectInstances.Insert(pEntity);
    if (pLink == NULL)
    {
        CLink<CEntity *> *pLastLink = ms_rwObjectInstances.GetLast()->GetPrevious();
        while (pLastLink != ms_rwObjectInstances.GetFirst())
        {
            if (!pLastLink->item->m_nFlags.bImBeingRendered && !pLastLink->item->m_nFlags.bStreamingDontDelete)
            {
                pLastLink->item->DeleteRwObject();
                break;
            }
            pLastLink = pLastLink->GetPrevious();
        }
        pLink = ms_rwObjectInstances.Insert(pEntity);
    }
    return pLink;
}

void CStreaming::StartRenderEntities()
{
    pCurrentRenderLink = ms_rwObjectInstances.GetFirst();
}

void CStreaming::RenderEntity(CLink<CEntity *> *pLink)
{
    if (pLink && pLink != pCurrentRenderLink)
    {
        pLink->Remove();
        pCurrentRenderLink->Insert(pLink);
        pCurrentRenderLink = pLink;
    }
}

void CStreaming::RemoveEntity(CLink<CEntity *> *pLink)
{
    if (pLink)
    {
        if (pCurrentRenderLink == pLink)
            pCurrentRenderLink = pLink->GetPrevious();
        ms_rwObjectInstances.Remove(pLink);
    }
}

bool CStreaming::DeleteLeastUsedEntityRwObject(bool bVisibleOnly, uint32 ignoreFlags)
{
    CLink<CEntity *> *pLastLink = ms_rwObjectInstances.GetLast()->GetPrevious();
    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    float farPlane = RwCameraGetFarClipPlane(TheCamera.m_pRwCamera);

    while (pLastLink != ms_rwObjectInstances.GetFirst())
    {
        CEntity *pEntity = pLastLink->item;
        pLastLink = pLastLink->GetPrevious();

        if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete)
        {
            int32 index = pEntity->GetModelIndex();
            float lodDist = CModelInfo::GetModelInfo(index)->GetLodDistance();
            if (pEntity->m_nFlags.bIsBIGBuilding)
                lodDist *= CRenderer::GetLowLodDistanceScale();

            CVector distV;
            CEntity *pLod = pEntity->GetLod();
            if (!pLod)
                pLod = pEntity;

            distV = pLod->GetPosition();
            distV -= TheCamera.GetPosition();

            float dist = distV.Magnitude();

            pLod = pEntity;
            while (pLod->m_pLod)
                pLod = pLod->m_pLod;

            if (bLoadingScene || (bVisibleOnly && !pLod->GetIsOnScreen()) || !pEntity->IsInCurrentArea() ||
                dist > lodDist + 22.0f * GetFadeDistMult() + (22.0f * GetFadeDistMult() + 10.0f) ||
                dist > farPlane + pEntity->GetBoundRadius())
            {
                if (ms_aInfoForModel[index].InList() && !ms_aInfoForModel[index].IsFlagSet(ignoreFlags))
                {
                    if (pPlayerPed == NULL || pPlayerPed->m_nPedFlags.bInVehicle ||
                        pPlayerPed->m_pEntityStandingOn != pEntity)
                    {
                        pEntity->DeleteRwObject();
                        if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                        {
                            RemoveModel(index);
                            return true;
                        }
                    }
                }
            }
        }
    }

    return false;
}

// Frees memory down to `memory` by deleting entities' RW objects along the camera's main axis: first in the sectors
// 2 to 10 behind the camera, then, from 10 ahead back to 2 behind, those not in the frustum and then any
void CStreaming::DeleteRwObjectsBehindCamera(int32 memory)
{
    float dirY, dirX;
    int32 i, j;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 nStart, nEnd;
    int32 direction;

    if (ms_memoryUsed < memory)
        return;

    posnSectorX = CMaths::Floor(TheCamera.GetPosition().x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    posnSectorY = CMaths::Floor(TheCamera.GetPosition().y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    dirX = TheCamera.m_cameraMatrix.GetForward().x;
    dirY = TheCamera.m_cameraMatrix.GetForward().y;

    if (CMaths::Abs(dirX) > CMaths::Abs(dirY))
    {
        nBottom = posnSectorY - 10 > 0 ? posnSectorY - 10 : 0;
        nTop = posnSectorY + 10 < WORLD_MAX_SECTOR_Y ? posnSectorY + 10 : WORLD_MAX_SECTOR_Y;

        if (dirX > 0.0f)
        {
            nStart = posnSectorX - 10 > 0 ? posnSectorX - 10 : 0;
            nEnd = posnSectorX - 2 > 0 ? posnSectorX - 2 : 0;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorX + 2 < WORLD_MAX_SECTOR_X ? posnSectorX + 2 : WORLD_MAX_SECTOR_X;
            nStart = posnSectorX + 10 < WORLD_MAX_SECTOR_X ? posnSectorX + 10 : WORLD_MAX_SECTOR_X;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nStart; i != nEnd; i += direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        if (dirX > 0.0f)
        {
            nEnd = posnSectorX - 2 > 0 ? posnSectorX - 2 : 0;
            nStart = posnSectorX + 10 < WORLD_MAX_SECTOR_X ? posnSectorX + 10 : WORLD_MAX_SECTOR_X;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorX + 2 < WORLD_MAX_SECTOR_X ? posnSectorX + 2 : WORLD_MAX_SECTOR_X;
            nStart = posnSectorX - 10 > 0 ? posnSectorX - 10 : 0;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nStart; i != nEnd; i -= direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nStart; i != nEnd; i -= direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }
    }
    else
    {
        nLeft = posnSectorX - 10 > 0 ? posnSectorX - 10 : 0;
        nRight = posnSectorX + 10 < WORLD_MAX_SECTOR_X ? posnSectorX + 10 : WORLD_MAX_SECTOR_X;

        if (dirY > 0.0f)
        {
            nStart = posnSectorY - 10 > 0 ? posnSectorY - 10 : 0;
            nEnd = posnSectorY - 2 > 0 ? posnSectorY - 2 : 0;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorY + 2 < WORLD_MAX_SECTOR_Y ? posnSectorY + 2 : WORLD_MAX_SECTOR_Y;
            nStart = posnSectorY + 10 < WORLD_MAX_SECTOR_Y ? posnSectorY + 10 : WORLD_MAX_SECTOR_Y;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (j = nStart; j != nEnd; j += direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        if (dirY > 0.0f)
        {
            nEnd = posnSectorY - 2 > 0 ? posnSectorY - 2 : 0;
            nStart = posnSectorY + 10 < WORLD_MAX_SECTOR_Y ? posnSectorY + 10 : WORLD_MAX_SECTOR_Y;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorY + 2 < WORLD_MAX_SECTOR_Y ? posnSectorY + 2 : WORLD_MAX_SECTOR_Y;
            nStart = posnSectorY - 10 > 0 ? posnSectorY - 10 : 0;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (j = nStart; j != nEnd; j -= direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        // original bug: unlike the x-axis case, the scan code isn't advanced first, so this pass skips every entity
        // the previous one visited and deletes nothing
        for (j = nStart; j != nEnd; j -= direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }
    }

    while (ms_memoryUsed >= memory && RemoveLeastUsedModel(0))
        ;
}

bool CStreaming::DeleteRwObjectsBehindCameraInSectorList(CPtrList &list, int32 memory)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete && pEntity->m_pRwObject)
            {
                int32 index = pEntity->GetModelIndex();
                if (ms_aInfoForModel[index].InList() && FindPlayerPed(-1)->m_pEntityStandingOn != pEntity)
                {
                    pEntity->DeleteRwObject();
                    if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                    {
                        RemoveModel(index);
                        if (ms_memoryUsed < memory)
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

bool CStreaming::DeleteRwObjectsNotInFrustumInSectorList(CPtrList &list, int32 memory)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete &&
                pEntity->m_pRwObject && (!pEntity->IsVisible() || pEntity->m_nFlags.bOffscreen))
            {
                int32 index = pEntity->GetModelIndex();
                if (ms_aInfoForModel[index].InList())
                {
                    pEntity->DeleteRwObject();
                    if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                    {
                        RemoveModel(index);
                        if (ms_memoryUsed < memory)
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

bool CStreaming::AreAnimsUsedByRequestedModels(int32 index)
{
    CBaseModelInfo *pModelInfo;
    CStreamingInfo *pRequest = ms_pStartRequestedList->GetNext();
    int32 i;

    while (pRequest != ms_pEndRequestedList)
    {
        i = pRequest - ms_aInfoForModel;
        if (i < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo(i);
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
        pRequest = pRequest->GetNext();
    }

    for (i = 0; i < 16; i++)
    {
        if (ms_channel[0].currentLoading[i] != -1 && ms_channel[0].currentLoading[i] < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo(ms_channel[0].currentLoading[i]);
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
        if (ms_channel[1].currentLoading[i] != -1 && ms_channel[1].currentLoading[i] < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo(ms_channel[1].currentLoading[i]);
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
    }

    return false;
}

void CStreaming::RemoveModelsNotVisibleFromCullzone()
{
}

void CStreaming::RemoveModelsNotVisibleFromCullzoneInSectorList(CPtrList &list)
{
}

void CStreaming::ImGonnaUseStreamingMemory()
{
}

void CStreaming::IHaveUsedStreamingMemory()
{
}

// The flag test is an `&&` whose operator starts a continuation line (the surviving test's branch has column 3 on
// the line after the `if`, here and in SetMissionDoesntRequireModel), one operand being the flag just cleared. Read
// through GetModelFlags, the tests' loads reach instruction selection unforwarded, so the cleared flags are computed
// before the old ones are tested, as in the original. All-IsFlagSet operands also match, but only with the other
// flag first in each function (the columns rule the same order out); plain m_flags reads don't (unconfirmed which).
void CStreaming::SetModelIsDeletable(int32 index)
{
    ms_aInfoForModel[index].ClearFlag(STRFLAG_DONTDELETE);
    if (!(GetModelFlags(index) & STRFLAG_DONTDELETE) && !(GetModelFlags(index) & STRFLAG_MISSION_REQUIRED))
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
        {
            if (!ms_aInfoForModel[index].InList())
                ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
        }
        else if (!(GetModelFlags(index) & STRFLAG_FORCE_LOAD))
            RemoveModel(index);
    }
}

void CStreaming::SetModelTxdIsDeletable(int32 index)
{
}

void CStreaming::SetMissionDoesntRequireModel(int32 index)
{
    ms_aInfoForModel[index].ClearFlag(STRFLAG_MISSION_REQUIRED);
    if (!(GetModelFlags(index) & STRFLAG_DONTDELETE) && !(GetModelFlags(index) & STRFLAG_MISSION_REQUIRED))
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
        {
            if (!ms_aInfoForModel[index].InList())
                ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
        }
        else if (!(GetModelFlags(index) & STRFLAG_FORCE_LOAD))
            RemoveModel(index);
    }

    if (index < RESOURCE_ID_TXD)
    {
        int32 txdIndex = CModelInfo::GetModelInfo(index)->GetTexDictionary();
        SetMissionDoesntRequireModel(txdIndex + RESOURCE_ID_TXD);
    }
}

void CStreaming::RequestSpecialModel(int32 index, const char *pName, int32 flags)
{
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
    uint32 size, posn;
    int32 txdIndex;
    bool rt;
    int32 PoolIndex;
    CPed *pPed;
    CObject *pObj;

    if (CKeyGen::GetUppercaseKey(pName) == pModelInfo->GetHashKey() &&
        ms_aInfoForModel[index].GetCdPosnAndSize(posn, size))
    {
        RequestModel(index, flags);
        return;
    }

    if (pModelInfo->GetNumRefs() > 0)
    {
        PoolIndex = CPools::GetPedPool().GetSize();

        while ((PoolIndex--) && pModelInfo->GetNumRefs() > 0)
        {
            pPed = CPools::GetPedPool().GetSlot(PoolIndex);
            // Nested ifs, each a level deeper (line table); `== false` from the IsPlayer call's column.
            if (pPed)
            {
                if (pPed->GetModelIndex() == index)
                {
                    if (pPed->IsPlayer() == false)
                    {
                        if (pPed->CanBeDeletedEvenInVehicle())
                            CTheScripts::RemoveThisPed(pPed);
                    }
                }
            }
        }

        PoolIndex = CPools::GetObjectPool().GetSize();

        while ((PoolIndex--) && pModelInfo->GetNumRefs() > 0)
        {
            pObj = CPools::GetObjectPool().GetSlot(PoolIndex);
            if (pObj)
            {
                if (pObj->GetModelIndex() == index)
                {
                    if (pObj->CanBeDeleted())
                    {
                        CWorld::Remove(pObj);
                        CWorld::RemoveReferencesToDeletedObject(pObj);
                        delete pObj;
                    }
                }
            }
        }
    }

    uint32 oldHashKey = pModelInfo->GetHashKey();
    pModelInfo->SetModelName(pName);

    CBaseModelInfo *pOtherModelInfo = NULL;
    for (int32 i = 0; i < 1000; i++)
    {
        if (CModelInfo::GetModelInfo(i) && CModelInfo::GetModelInfo(i)->GetHashKey() == oldHashKey)
            pOtherModelInfo = CModelInfo::GetModelInfo(i);
    }

    if (pOtherModelInfo)
    {
        txdIndex = pOtherModelInfo->GetTexDictionary();
        if (txdIndex != -1 && CTxdStore::GetTxd(txdIndex))
        {
            CTxdStore::AddRef(txdIndex);
            RemoveModel(index);
            CTxdStore::RemoveRefWithoutDelete(txdIndex);
        }
        else
            RemoveModel(index);
    }
    else
        RemoveModel(index);

    rt = ms_pExtraObjectsDir->FindItem(pName, posn, size);

    pModelInfo->ClearTexDictionary();
    if (CTxdStore::FindTxdSlot(pName) == -1)
        pModelInfo->SetTexDictionary("generic", "txd");
    else
        pModelInfo->SetTexDictionary(pName, "gta3");

    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(posn >> CDSTREAM_IMAGE_SHIFT);
    ms_aInfoForModel[index].SetNextModelOnCd(-1);
    RequestModel(index, flags);
}

void CStreaming::RequestPlayerSection(int32 index, const char *pName, int32 flags)
{
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
    uint32 size, posn;
    bool rt;

    if (CKeyGen::GetUppercaseKey(pName) != pModelInfo->GetHashKey())
    {
        RemoveModel(index);
        pModelInfo->SetModelName(pName);
        pModelInfo->SetHasComplexHierarchy(true);
        rt = ms_pExtraObjectsDir->FindItem(pName, posn, size);
        ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
        ms_aInfoForModel[index].SetCdImage(posn >> CDSTREAM_IMAGE_SHIFT);
    }
    RequestModel(index, flags);
}

void CStreaming::RequestFile(int32 index, int32 posn, int32 size, int32 image, int32 flags)
{
    uint32 oldSize, oldPosn;

    // a CD position keeps its image's index in the top byte
    posn |= image << CDSTREAM_IMAGE_SHIFT;

    if (ms_aInfoForModel[index].GetCdPosnAndSize(oldPosn, oldSize))
    {
        if (oldPosn == posn && oldSize == size)
        {
            RequestModel(index, flags);
            return;
        }
    }

    RemoveModel(index);
    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(image);
    RequestModel(index, flags);
}

void CStreaming::LoadInitialPeds()
{
    RequestModel(MODEL_MALE01, STRFLAG_DONTDELETE);
    StreamCopModels(LEVEL_LOSANGELES);
}

void CStreaming::LoadInitialWeapons()
{
    RequestModel(MODEL_COLT45, STRFLAG_DONTDELETE);
    RequestModel(MODEL_NITESTICK, STRFLAG_DONTDELETE);
    RequestModel(MODEL_MISSILE, STRFLAG_DONTDELETE);
}

int32 CStreaming::GetDefaultCopModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    int32 desiredCop = gCopList[level];

    if (HasModelLoaded(desiredCop))
        return desiredCop;

    for (int32 i = 0; i < 4; i++)
    {
        if (HasModelLoaded(gCopList[i]))
            return gCopList[i];
    }
    return -1;
}

int32 CStreaming::GetDefaultCopCarModel(Bool bNoBikes)
{
    int32 level = CTheZones::GetLevelPlayerIsIn();

    int32 desiredCop = gCopList[COPS_ON_BIKES];
    int32 desiredCopCar = gCopCarList[COPS_ON_BIKES];

    if (!bNoBikes && gGenerateCopsOnBikes)
    {
        if (HasModelLoaded(desiredCop) && HasModelLoaded(desiredCopCar))
            return desiredCopCar;
    }

    desiredCop = gCopList[level];
    desiredCopCar = gCopCarList[level];

    if (HasModelLoaded(desiredCop) && HasModelLoaded(desiredCopCar))
        return desiredCopCar;

    Int32 LoopMax = COPS_ON_BIKES + 1;
    if (bNoBikes)
        LoopMax = COPS_ON_BIKES;

    for (int32 i = 0; i < LoopMax; i++)
    {
        if (HasModelLoaded(gCopList[i]) && HasModelLoaded(gCopCarList[i]))
            return gCopCarList[i];
    }
    return -1;
}

void CStreaming::StreamCopModels(int32 level)
{
    if (CGame::currArea != AREA_MAIN_MAP)
        return;

    if (FindPlayerWanted(-1) && FindPlayerWanted(-1)->GetWantedLevel() < WANTED_LEVEL3 && level != LEVEL_GENERIC &&
        !gDisableCopsOnBikes)
    {
        if (gTimeBeforeChangeVehicles < CTimer::GetTimeInMilliseconds())
        {
            gGenerateCopsOnBikes = !gGenerateCopsOnBikes;
            gTimeBeforeChangeVehicles =
                CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(30000, 50000);
        }
        if (gGenerateCopsOnBikes)
            level = COPS_ON_BIKES;
    }
    else
        gGenerateCopsOnBikes = false;

    bool bLoaded = HasModelLoaded(gCopList[level]);
    bool bCarLoaded = HasModelLoaded(gCopCarList[level]);

    if (bLoaded && bCarLoaded)
    {
        for (int32 i = 0; i < 4; i++)
        {
            if (i != level)
            {
                if (level != COPS_ON_BIKES)
                    SetModelIsDeletable(gCopList[i]);
                SetModelIsDeletable(gCopCarList[i]);
            }
        }
    }

    RequestModel(gCopList[level], STRFLAG_DONTDELETE);
    RequestModel(gCopCarList[level], STRFLAG_DONTDELETE);
}

void CStreaming::DisableCopBikes(bool disable)
{
    gDisableCopsOnBikes = disable;
}

int32 CStreaming::GetDefaultMedicModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gMedicList[level];
}

int32 CStreaming::GetDefaultAmbulanceModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gAmbulanceList[level];
}

int32 CStreaming::GetDefaultFiremanModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gFiremanList[level];
}

int32 CStreaming::GetDefaultCabDriverModel()
{
    static int32 lastCabbie;

    if (ms_aInfoForModel[gCabDriverList[lastCabbie]].GetStatus() != STRINFO_NOTLOADED)
        return gCabDriverList[lastCabbie];

    int32 level = CTheZones::GetLevelPlayerIsIn();
    if (level == LEVEL_GENERIC)
        return gCabDriverList[lastCabbie];

    lastCabbie = CGeneral::GetRandomNumberInRange(0, 2);
    lastCabbie += (level - 1) * 2;
    return gCabDriverList[lastCabbie];
}

int32 CStreaming::GetDefaultFireEngineModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gFireEngineList[level];
}

bool CStreaming::StreamAmbulanceAndMedic(bool bInMemory)
{
    int32 level;
    int32 medic;
    int32 ambulance;

    level = CTheZones::GetLevelPlayerIsIn();

    SetModelIsDeletable(gMedicList[1]);
    SetModelIsDeletable(gMedicList[2]);
    SetModelIsDeletable(gMedicList[3]);
    SetModelIsDeletable(gAmbulanceList[1]);
    SetModelIsDeletable(gAmbulanceList[2]);
    SetModelIsDeletable(gAmbulanceList[3]);

    if (level == LEVEL_GENERIC || !bInMemory)
        return false;
    medic = gMedicList[level];
    RequestModel(medic, STRFLAG_FORCE_LOAD);
    ambulance = gAmbulanceList[level];
    RequestModel(ambulance, STRFLAG_FORCE_LOAD);
    if (HasModelLoaded(medic) && HasModelLoaded(ambulance))
        return true;
    return false;
}

// medic and ambulance hold the fireman and the fire engine: the DWARF's names, from StreamAmbulanceAndMedic
bool CStreaming::StreamFireEngineAndFireman(bool bInMemory)
{
    int32 level;
    int32 medic;
    int32 ambulance;

    level = CTheZones::GetLevelPlayerIsIn();

    SetModelIsDeletable(gFiremanList[1]);
    SetModelIsDeletable(gFiremanList[2]);
    SetModelIsDeletable(gFiremanList[3]);
    SetModelIsDeletable(gFireEngineList[1]);
    SetModelIsDeletable(gFireEngineList[2]);
    SetModelIsDeletable(gFireEngineList[3]);

    if (level == LEVEL_GENERIC || !bInMemory)
        return false;
    medic = gFiremanList[level];
    RequestModel(medic, STRFLAG_FORCE_LOAD);
    ambulance = gFireEngineList[level];
    RequestModel(ambulance, STRFLAG_FORCE_LOAD);
    if (HasModelLoaded(medic) && HasModelLoaded(ambulance))
        return true;
    return false;
}

Int32 timeBeforeNextLoad;
Int32 timeBeforeNextGangLoad;
Int32 CurrentGangMemberToLoad;

void CStreaming::StreamZoneModels(const CVector &posn)
{
    int32 IndexToBeRemoved, index, i, index2;

    if (!CPopCycle::m_pCurrZoneInfo)
        return;

    if (CCheat::IsPopulationCheatActive())
        return;

    if (CPopCycle::m_pCurrZoneInfo->ZonePopulationType != ms_currentZoneType)
    {
        int32 pedsLoaded = ms_numPedsLoaded;

        for (i = 0; i < 8; i++)
        {
            if (ms_pedsLoaded[i] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[i]);
                SetModelTxdIsDeletable(ms_pedsLoaded[i]);
                ms_pedsLoaded[i] = -1;
            }
        }

        ms_currentZoneType = CPopCycle::m_pCurrZoneInfo->ZonePopulationType;
        ms_numPedsLoaded = 0;

        if (pedsLoaded < 4)
            pedsLoaded = 4;
        for (i = 0; i < pedsLoaded; i++)
        {
            index = CPopCycle::PickPedMIToStreamInForCurrentZone();
            if (index >= 0)
            {
                RequestModel(index, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
                ms_aInfoForModel[index].ClearFlag(STRFLAG_DONTDELETE);
                ms_pedsLoaded[i] = index;
                ms_numPedsLoaded++;
            }
            else
                ms_pedsLoaded[i] = -1;
        }

        timeBeforeNextLoad = 300;
    }

    if (timeBeforeNextLoad < 0)
    {
        IndexToBeRemoved = -1;
        for (i = 0; i < 8; i++)
        {
            index = ms_pedsLoaded[i];
            if (index == -1 || CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
            {
                IndexToBeRemoved = i;
                break;
            }
        }

        if (IndexToBeRemoved != -1)
        {
            index2 = CPopCycle::PickPedMIToStreamInForCurrentZone();
            if (index2 != index && index2 >= 0)
            {
                RequestModel(index2, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
                ms_aInfoForModel[index2].ClearFlag(STRFLAG_DONTDELETE);
                if (ms_numPedsLoaded == 8)
                {
                    SetModelIsDeletable(index);
                    SetModelTxdIsDeletable(index);
                    ms_pedsLoaded[IndexToBeRemoved] = -1;
                }
                else
                {
                    ms_numPedsLoaded++;
                }

                i = 0;
                while (ms_pedsLoaded[i] >= 0)
                    i++;
                ms_pedsLoaded[i] = index2;
                timeBeforeNextLoad = 300;
            }
        }
    }
    else
        timeBeforeNextLoad--;

    if (timeBeforeNextGangLoad < 0)
    {
        timeBeforeNextGangLoad = 550;
        Int32 OldGangMemberToLoad = CurrentGangMemberToLoad;
        CurrentGangMemberToLoad = (OldGangMemberToLoad + 1) % 21;

        // ped groups 18 to 27: the gangs (unnamed)
        for (i = 0; i < 10; i++)
        {
            int32 mask = 1 << i;
            if (ms_loadedGangs & mask)
            {
                Int32 NumPedsInGroup = CPopulation::GetNumPedsInGroup(i + POPCYCLE_TYPEGROUPS, POP_WORLD_ZONE_DEFAULT);
                Int32 OldInMemory1 = OldGangMemberToLoad % NumPedsInGroup;
                Int32 OldInMemory2 = (OldGangMemberToLoad + 1) % NumPedsInGroup;
                Int32 NewInMemory1 = CurrentGangMemberToLoad % NumPedsInGroup;
                Int32 NewInMemory2 = (CurrentGangMemberToLoad + 1) % NumPedsInGroup;

                for (Int32 Index = 0; Index < NumPedsInGroup; Index++)
                {
                    if ((Index == OldInMemory1 || Index == OldInMemory2) &&
                        !(Index == NewInMemory1 || Index == NewInMemory2))
                    {
                        SetModelIsDeletable(
                            CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, Index, POP_WORLD_ZONE_DEFAULT));
                        SetModelTxdIsDeletable(
                            CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, Index, POP_WORLD_ZONE_DEFAULT));
                    }
                    else if ((Index == NewInMemory1 || Index == NewInMemory2) &&
                             !(Index == OldInMemory1 || Index == OldInMemory2))
                        RequestModel(
                            CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, Index, POP_WORLD_ZONE_DEFAULT),
                            STRFLAG_DONTDELETE);
                }
            }
        }
    }
    else
        timeBeforeNextGangLoad--;
}

// Gang i's ped and car groups are i + 18 (POPCYCLE_TYPEGROUPS + i), world zone 0 (POP_WORLD_ZONE_DEFAULT): spelled as
// numbers here, as the names make clang-format split these calls over more lines than the DWARF's inlined calls have
void CStreaming::StreamZoneModels_Gangs(const CVector &posn)
{
    Int32 i;

    if (!CPopCycle::m_pCurrZoneInfo)
        return;

    int32 requiredGangs = 0;
    int32 requiredGangCars = 0;

    // ped and car groups 18 to 27: the gangs (unnamed)
    for (i = 0; i < 10; i++)
    {
        if (CPopCycle::m_pCurrZoneInfo->aGangStrengths[i])
            requiredGangs |= 1 << i;
    }

    if (CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
        requiredGangs |= 0xff;

    CGangWars::TellStreamingWhichGangsAreNeeded(&requiredGangs);

    requiredGangCars = requiredGangs;

    if (requiredGangs != ms_loadedGangs || requiredGangCars != ms_loadedGangCars)
    {
        for (i = 0; i < 10; i++)
        {
            int32 mask = 1 << i;

            if ((requiredGangs & mask) && !(ms_loadedGangs & mask))
            {
                RequestModel(CPopulation::GetPedGroupPed(
                                 i + 18, CurrentGangMemberToLoad % CPopulation::GetNumPedsInGroup(i + 18, 0), 0),
                             STRFLAG_FORCE_LOAD);
                RequestModel(CPopulation::GetPedGroupPed(
                                 i + 18, (CurrentGangMemberToLoad + 1) % CPopulation::GetNumPedsInGroup(i + 18, 0), 0),
                             STRFLAG_FORCE_LOAD);
                ms_loadedGangs |= mask;
            }
            else if (!(requiredGangs & mask) && (ms_loadedGangs & mask))
            {
                for (Int32 C = 0; C < CPopulation::GetNumPedsInGroup(i + 18, 0); C++)
                {
                    SetModelIsDeletable(CPopulation::GetPedGroupPed(i + 18, C, 0));
                    SetModelTxdIsDeletable(CPopulation::GetPedGroupPed(i + 18, C, 0));
                }
                ms_loadedGangs &= ~mask;
            }

            if (CPopulation::m_LoadedGangCars[i].CountMembers() > 0)
                continue;

            if ((requiredGangCars & mask) && !(ms_loadedGangCars & mask))
            {
                Int32 RandomIndex = CGeneral::GetRandomNumber() % CPopulation::GetNumCarsInGroup(i + 18);
                Int32 MI = CPopulation::GetCarGroupCar(i + 18, RandomIndex);
                if (!HasModelLoaded(MI))
                    RequestModel(MI, STRFLAG_FORCE_LOAD);
            }
            else if (!(requiredGangCars & mask) && (ms_loadedGangCars & mask))
            {
                CLoadedCarGroup TempList = CPopulation::m_LoadedGangCars[i];
                for (Int32 C = 0; C < TempList.CountMembers(); C++)
                {
                    Int32 ToBeRemovedMI = TempList.GetMember(C);
                    bool bStillNeeded = false;

                    for (Int32 A = 0; A < CPopulation::m_AppropriateLoadedCars.CountMembers(); A++)
                    {
                        if (ToBeRemovedMI == CPopulation::m_AppropriateLoadedCars.GetMember(A))
                            bStillNeeded = true;
                    }

                    for (Int32 GangLoop = 0; GangLoop < 10; GangLoop++)
                    {
                        if (GangLoop != i)
                        {
                            if (ms_loadedGangs & (1 << GangLoop))
                            {
                                for (Int32 K = 0; K < 23; K++)
                                {
                                    if (!CPopulation::GetCarGroupCarIsEmpty(GangLoop + 18, K))
                                    {
                                        if (CPopulation::GetCarGroupCar(GangLoop + 18, K) == ToBeRemovedMI)
                                            bStillNeeded = true;
                                    }
                                }
                            }
                        }
                    }

                    if (!bStillNeeded)
                    {
                        SetModelIsDeletable(ToBeRemovedMI);
                        SetModelTxdIsDeletable(ToBeRemovedMI);
                    }
                }
            }
        }

        ms_loadedGangCars = requiredGangCars;
    }
}

void CStreaming::ReclassifyLoadedCars()
{
    CLoadedCarGroup Temp1 = CPopulation::m_AppropriateLoadedCars;
    CLoadedCarGroup Temp2 = CPopulation::m_InAppropriateLoadedCars;

    CPopulation::m_AppropriateLoadedCars.Clear();
    CPopulation::m_InAppropriateLoadedCars.Clear();

    for (Int32 C = 0; C < Temp1.CountMembers(); C++)
    {
        Int32 MI = Temp1.GetMember(C);
        if (IsCarModelNeededInCurrentZone(MI))
            CPopulation::m_AppropriateLoadedCars.AddMember(MI);
        else
            CPopulation::m_InAppropriateLoadedCars.AddMember(MI);
    }

    for (Int32 C = 0; C < Temp2.CountMembers(); C++)
    {
        Int32 MI = Temp2.GetMember(C);
        if (IsCarModelNeededInCurrentZone(MI))
            CPopulation::m_AppropriateLoadedCars.AddMember(MI);
        else
            CPopulation::m_InAppropriateLoadedCars.AddMember(MI);
    }
}

bool CStreaming::IsCarModelNeededInCurrentZone(Int32 MI)
{
    if (!CPopCycle::m_pCurrZoneInfo)
        return false;

    if (CCheat::IsCheatActive(CCheat::BEACHPARTY_CHEAT))
        return CPopulation::IsCarInCarGroup(POPCYCLE_GROUP_BEACHFOLK, MI);
    if (CCheat::IsCheatActive(CCheat::COUNTRYSIDEINVASION_CHEAT))
        return CPopulation::IsCarInCarGroup(POPCYCLE_GROUP_FARMERS, MI);
    // car groups 30 to 33: the cheats' own (unnamed)
    if (CCheat::IsCheatActive(CCheat::ALLCARSARESHIT_CHEAT))
        return CPopulation::IsCarInCarGroup(30, MI);
    if (CCheat::IsCheatActive(CCheat::ALLCARSAREGREAT_CHEAT))
        return CPopulation::IsCarInCarGroup(31, MI);
    if (CCheat::IsCheatActive(CCheat::NINJA_CHEAT))
        return CPopulation::IsCarInCarGroup(32, MI);
    if (CCheat::IsCheatActive(CCheat::FUNHOUSE_CHEAT))
        return CPopulation::IsCarInCarGroup(33, MI);

    for (Int32 PopGroup = 0; PopGroup < POPCYCLE_TYPEGROUPS; PopGroup++)
    {
        if (CPopCycle::m_nPercTypeGroup[CPopCycle::m_nCurrentTimeIndex][CPopCycle::m_nCurrentTimeOfWeek]
                                       [CPopCycle::m_pCurrZoneInfo->ZonePopulationType][PopGroup] &&
            CPopulation::IsCarInCarGroup(PopGroup, MI))
            return true;
    }

    for (Int32 Gang = 0; Gang < 10; Gang++)
    {
        if (CPopCycle::m_pCurrZoneInfo->aGangStrengths[Gang] &&
            CPopulation::IsCarInCarGroup(Gang + POPCYCLE_TYPEGROUPS, MI))
            return true;
    }

    return false;
}

void CStreaming::RemoveCurrentZonesModels()
{
    int32 i;

    for (i = 0; i < 8; i++)
    {
        if (ms_pedsLoaded[i] >= 0)
        {
            SetModelIsDeletable(ms_pedsLoaded[i]);
            SetModelTxdIsDeletable(ms_pedsLoaded[i]);
            ms_pedsLoaded[i] = -1;
        }
    }
    ms_numPedsLoaded = 0;

    RequestModel(MODEL_MALE01, STRFLAG_DONTDELETE);

    for (i = 0; i < 10; i++)
    {
        for (Int32 C = 0; C < 5; C++)
        {
            if (!CPopulation::GetPedGroupPedIsEmpty(i + POPCYCLE_TYPEGROUPS, C, POP_WORLD_ZONE_DEFAULT))
            {
                SetModelIsDeletable(
                    CPopulation::m_PedGroups[CPopulation::m_TranslationArray[i + POPCYCLE_TYPEGROUPS][0]][C]);
                SetModelTxdIsDeletable(
                    CPopulation::m_PedGroups[CPopulation::m_TranslationArray[i + POPCYCLE_TYPEGROUPS][0]][C]);
            }
        }
    }

    ms_currentZoneType = -1;
    ms_loadedGangs = 0;
    ms_loadedGangCars = 0;
}

bool CStreaming::RemoveLoadedZoneModel()
{
    Int32 i, MI;

    if (ms_currentZoneType == -1)
        return false;

    if (CCheat::IsPopulationCheatActive())
        return false;

    for (i = 0; i < 8; i++)
    {
        MI = ms_pedsLoaded[i];
        if (MI >= 0)
        {
            if (HasModelLoaded(MI) && !ms_aInfoForModel[MI].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED) &&
                CModelInfo::GetModelInfo(MI)->GetNumRefs() == 0)
            {
                RemoveModel(MI);
                return true;
            }
        }
    }

    return false;
}

void CStreaming::RemoveInappropriatePedModels()
{
    if (CPopCycle::m_pCurrZoneInfo)
    {
        for (Int32 i = 0; i < 8; i++)
        {
            if (ms_pedsLoaded[i] >= 0 && !CPopCycle::IsPedAppropriateForCurrentZone(ms_pedsLoaded[i]))
            {
                SetModelIsDeletable(ms_pedsLoaded[i]);
                SetModelTxdIsDeletable(ms_pedsLoaded[i]);
                ms_pedsLoaded[i] = -1;
                ms_numPedsLoaded--;
            }
        }
    }
    else
    {
        for (Int32 i = 0; i < 8; i++)
        {
            if (ms_pedsLoaded[i] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[i]);
                SetModelTxdIsDeletable(ms_pedsLoaded[i]);
                ms_pedsLoaded[i] = -1;
            }
        }
        ms_numPedsLoaded = 0;
    }
}

void CStreaming::RequestSpecialChar(int32 index, const char *pName, int32 flags)
{
    RequestSpecialModel(index + MODEL_SPECIAL01, pName, flags);
}

bool CStreaming::HasSpecialCharLoaded(int32 index)
{
    return HasModelLoaded(index + MODEL_SPECIAL01);
}

void CStreaming::SetSpecialCharIsDeletable(int32 index)
{
    SetModelIsDeletable(index + MODEL_SPECIAL01);
}

void CStreaming::SetMissionDoesntRequireSpecialChar(int32 index)
{
    SetMissionDoesntRequireModel(index + MODEL_SPECIAL01);
}

void CStreaming::LoadInitialVehicles()
{
}

void CStreaming::LoadZoneVehicle(const CVector &posn)
{
    if (CPopCycle::m_pCurrZoneInfo)
    {
        CZoneInfo *pCurrZoneInfo = CTheZones::GetZoneInfo(&posn, NULL);
        int32 CarModel = CCarCtrl::ChooseCarModelToLoad(CPopCycle::PickARandomGroupOfOtherPeds());
        if (CarModel >= 0)
            RequestModel(CarModel, STRFLAG_FORCE_LOAD);
    }
}

void CStreaming::StreamOneNewCar()
{
    Int32 MI;

    if (!CPopCycle::m_pCurrZoneInfo)
        return;

    if (CCheat::IsCheatActive(CCheat::BEACHPARTY_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POPCYCLE_GROUP_BEACHFOLK);
    else if (CCheat::IsCheatActive(CCheat::COUNTRYSIDEINVASION_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POPCYCLE_GROUP_FARMERS);
    // car groups 30 to 33: the cheats' own (unnamed)
    else if (CCheat::IsCheatActive(CCheat::ALLCARSARESHIT_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(30);
    else if (CCheat::IsCheatActive(CCheat::ALLCARSAREGREAT_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(31);
    else if (CCheat::IsCheatActive(CCheat::NINJA_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(32);
    else if (CCheat::IsCheatActive(CCheat::FUNHOUSE_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(33);
    else
    {
        MI = -1;
        if (m_bBoatsNeeded)
        {
            if (CPopulation::m_LoadedBoats.CountMembers() < 2 ||
                (CPopulation::m_LoadedBoats.CountMembers() <= 2 && (CGeneral::GetRandomNumber() & 7) == 3))
            {
                // car group 29: the boats (unnamed)
                MI = CCarCtrl::ChooseCarModelToLoad(29);
            }
        }

        if (MI < 0)
        {
            static UInt32 LastLoadedTaxi;
            Int32 TaxiToLoad = -1;

            if (!HasModelLoaded(MODEL_TAXI) && !HasModelLoaded(MODEL_CABBIE))
            {
                if (LastLoadedTaxi == MODEL_TAXI)
                {
                    if (IsCarModelNeededInCurrentZone(MODEL_CABBIE))
                        TaxiToLoad = MODEL_CABBIE;
                    else if (IsCarModelNeededInCurrentZone(MODEL_TAXI))
                        TaxiToLoad = MODEL_TAXI;
                }
                else
                {
                    if (IsCarModelNeededInCurrentZone(MODEL_TAXI))
                        TaxiToLoad = MODEL_TAXI;
                    else if (IsCarModelNeededInCurrentZone(MODEL_CABBIE))
                        TaxiToLoad = MODEL_CABBIE;
                }

                if (TaxiToLoad != -1)
                {
                    MI = TaxiToLoad;
                    LastLoadedTaxi = TaxiToLoad;
                }
            }

            if (MI < 0)
            {
                Int32 Group = CPopCycle::PickARandomGroupOfOtherPeds();
                MI = CCarCtrl::ChooseCarModelToLoad(Group);
            }
        }
    }

    if (MI >= 0)
    {
        RequestModel(MI, STRFLAG_FORCE_LOAD);
        CPopulation::LoadSpecificDriverModelsForCar(MI);
    }
}

bool CStreaming::PlayerIsFlyingFast()
{
    CVehicle *pVeh = FindPlayerVehicle(-1, false);

    if (pVeh)
    {
        if (pVeh->GetVehicleType() == VEHICLE_TYPE_PLANE ||
            (pVeh->GetVehicleType() == VEHICLE_TYPE_HELI && pVeh->GetMoveSpeed().Magnitude2D() > 0.1f))
            return true;
    }
    return false;
}

void CStreaming::StreamVehiclesAndPeds_Always(const CVector &posn)
{
    if (PlayerIsFlyingFast())
        return;

    if (EVERY_N_FRAMES(64))
    {
        if (CPopulation::m_AppropriateLoadedCars.CountMembers() < 3)
            StreamOneNewCar();
    }

    StreamZoneModels_Gangs(posn);

    static Int32 LoadCarPopType;
    if (CPopCycle::m_pCurrZoneInfo && CPopCycle::m_pCurrZoneInfo->ZonePopulationType != LoadCarPopType)
    {
        ReclassifyLoadedCars();
        LoadCarPopType = CPopCycle::m_pCurrZoneInfo->ZonePopulationType;
    }
}

void CStreaming::StreamVehiclesAndPeds()
{
    static int32 timeBeforeNextLoad;
    int32 modelQualityClass;
    int32 time;

    // ped group 28: the dealers
    StreamCopModels(CTheZones::GetLevelPlayerIsIn());

    if (FindPlayerWanted(-1)->AreSwatRequired())
    {
        RequestModel(MODEL_ENFORCER, STRFLAG_DONTDELETE);
        RequestModel(MODEL_SWAT, STRFLAG_DONTDELETE);
    }
    else
    {
        SetModelIsDeletable(MODEL_ENFORCER);
        SetModelTxdIsDeletable(MODEL_ENFORCER);
        if (!HasModelLoaded(MODEL_ENFORCER))
        {
            SetModelIsDeletable(MODEL_SWAT);
            SetModelTxdIsDeletable(MODEL_SWAT);
        }
    }

    if (FindPlayerWanted(-1)->AreFbiRequired())
    {
        RequestModel(MODEL_FBIRANCH, STRFLAG_DONTDELETE);
        RequestModel(MODEL_FBI, STRFLAG_DONTDELETE);
    }
    else
    {
        SetModelIsDeletable(MODEL_FBIRANCH);
        SetModelTxdIsDeletable(MODEL_FBIRANCH);
        if (!HasModelLoaded(MODEL_FBIRANCH))
        {
            SetModelIsDeletable(MODEL_FBI);
            SetModelTxdIsDeletable(MODEL_FBI);
        }
    }

    if (FindPlayerWanted(-1)->AreArmyRequired())
    {
        RequestModel(MODEL_RHINO, STRFLAG_DONTDELETE);
        RequestModel(MODEL_BARRACKS, STRFLAG_DONTDELETE);
        RequestModel(MODEL_ARMY, STRFLAG_DONTDELETE);
    }
    else
    {
        SetModelIsDeletable(MODEL_BARRACKS);
        SetModelTxdIsDeletable(MODEL_BARRACKS);
        SetModelIsDeletable(MODEL_RHINO);
        SetModelTxdIsDeletable(MODEL_RHINO);
        if (!HasModelLoaded(MODEL_BARRACKS) && !HasModelLoaded(MODEL_RHINO))
        {
            SetModelIsDeletable(MODEL_ARMY);
            SetModelTxdIsDeletable(MODEL_ARMY);
        }
    }

    if (FindPlayerWanted(-1)->NumOfHelisRequired() > 0)
    {
        RequestModel(MODEL_POLMAV, STRFLAG_DONTDELETE);
        if (FindPlayerWanted(-1)->NumOfHelisRequired() > 1 && CWanted::bUseNewsHeliInAdditionToPolice)
            RequestModel(MODEL_VCNMAV, STRFLAG_DONTDELETE);
        else
        {
            SetModelIsDeletable(MODEL_VCNMAV);
            SetModelTxdIsDeletable(MODEL_VCNMAV);
        }
    }
    else
    {
        SetModelIsDeletable(MODEL_VCNMAV);
        SetModelTxdIsDeletable(MODEL_VCNMAV);
        SetModelIsDeletable(MODEL_POLMAV);
        SetModelTxdIsDeletable(MODEL_POLMAV);
    }

    Int32 WhichDealer = -1;
    if (CPopCycle::ShouldDealerBeStreamedIn())
    {
        if (CWeather::WeatherRegion == WEATHERREGION_SF)
            WhichDealer = 3;
        else if (CPopCycle::m_pCurrZoneInfo)
        {
            if (CPopCycle::m_pCurrZoneInfo->ZonePopulationRace & POPRACE_B)
                WhichDealer = 0;
            else if (CPopCycle::m_pCurrZoneInfo->ZonePopulationRace & POPRACE_W)
                WhichDealer = 1;
            else
                WhichDealer = 2;
        }
    }

    // ped group 28 is the dealers' (POPCYCLE_TYPEGROUPS + 10, after the gangs' groups)
    for (Int32 C = 0; C < CPopulation::GetNumPedsInGroup(28, POP_WORLD_ZONE_DEFAULT); C++)
    {
        if (C == WhichDealer)
            RequestModel(CPopulation::GetPedGroupPed(28, C, POP_WORLD_ZONE_DEFAULT), STRFLAG_DONTDELETE);
        else
        {
            SetModelIsDeletable(CPopulation::GetPedGroupPed(28, C, POP_WORLD_ZONE_DEFAULT));
            SetModelTxdIsDeletable(CPopulation::GetPedGroupPed(28, C, POP_WORLD_ZONE_DEFAULT));
        }
    }

    if (timeBeforeNextLoad < 0)
    {
        if (ms_vehiclesLoaded.CountMembers() <= desiredNumVehiclesLoaded && CPopCycle::m_pCurrZoneInfo)
        {
            StreamOneNewCar();
            timeBeforeNextLoad = 350;
        }
    }
    else
        timeBeforeNextLoad--;

    if (m_bStreamHarvesterModelsThisFrame)
    {
        RequestModel(MI_HARVESTERBODYPART1, STRFLAG_DONTDELETE);
        RequestModel(MI_HARVESTERBODYPART2, STRFLAG_DONTDELETE);
        RequestModel(MI_HARVESTERBODYPART3, STRFLAG_DONTDELETE);
        RequestModel(MI_HARVESTERBODYPART4, STRFLAG_DONTDELETE);
        m_bHarvesterModelsRequested = true;
    }
    else if (m_bHarvesterModelsRequested)
    {
        RemoveModel(MI_HARVESTERBODYPART1);
        RemoveModel(MI_HARVESTERBODYPART2);
        RemoveModel(MI_HARVESTERBODYPART3);
        RemoveModel(MI_HARVESTERBODYPART4);
        m_bHarvesterModelsRequested = false;
    }
    m_bStreamHarvesterModelsThisFrame = false;
}

void CStreaming::PossiblyStreamCarOutAfterCreation(Int32 MI)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(MI);

    if (pModelInfo->GetFlag(VEHICLE_MODINFO_FLAGS_STREAM_OUT_QUICKLY))
    {
        if (CGeneral::GetRandomNumber() & 1)
        {
            SetModelIsDeletable(MI);
            SetModelTxdIsDeletable(MI);
        }
    }
}

bool CStreaming::WeAreTryingToPhaseVehicleOut(Int32 MI)
{
    // loaded but in a list (the loaded list): deletable, so on its way out
    return ms_aInfoForModel[MI].GetStatus() == STRINFO_LOADED &&
           (ms_aInfoForModel[MI].m_nextIndex > -1 || ms_aInfoForModel[MI].m_prevIndex > -1);
}

void CStreaming::ClearSlots(Int32 SlotsToClear)
{
    for (Int32 C = 0; C < SlotsToClear; C++)
    {
        if (ms_pedsLoaded[C] >= 0)
        {
            SetModelIsDeletable(ms_pedsLoaded[C]);
            SetModelTxdIsDeletable(ms_pedsLoaded[C]);
            ms_pedsLoaded[C] = -1;
            ms_numPedsLoaded--;
        }
    }
}

void CStreaming::StreamPedsForInterior(Int32 InteriorType)
{
    // ped groups 29 to 32: the shop keepers, office workers, husbands and wives (unnamed); InteriorType 0 is a home
    // (a husband and his wife), 1 a shop (a shop keeper), 2 an office (eight office workers)
    switch (InteriorType)
    {
    case 0:
    {
        Int32 IndexHusband = CGeneral::GetRandomNumber() % CPopulation::GetNumPedsInGroup(31, POP_WORLD_ZONE_DEFAULT);
        Int32 IndexWife = IndexHusband - CGeneral::GetRandomNumberInRange(-3, 3);
        if (IndexWife < 0)
            IndexWife = 0;
        if (IndexWife >= CPopulation::GetNumPedsInGroup(32, POP_WORLD_ZONE_DEFAULT))
            IndexWife = CPopulation::GetNumPedsInGroup(32, POP_WORLD_ZONE_DEFAULT) - 1;
        Int32 HusbandMI = CPopulation::GetPedGroupPed(31, IndexHusband, CPopulation::CurrentWorldZone);
        Int32 WifeMI = CPopulation::GetPedGroupPed(32, IndexWife, CPopulation::CurrentWorldZone);

        ClearSlots(2);

        RequestModel(HusbandMI, STRFLAG_FORCE_LOAD);
        ms_pedsLoaded[0] = HusbandMI;
        ms_numPedsLoaded++;

        RequestModel(WifeMI, STRFLAG_FORCE_LOAD);
        ms_pedsLoaded[1] = WifeMI;
        ms_numPedsLoaded++;
        break;
    }
    case 1:
    {
        Int32 IndexShopKeeper =
            CGeneral::GetRandomNumber() % CPopulation::GetNumPedsInGroup(29, POP_WORLD_ZONE_DEFAULT);
        Int32 ShopKeeperMI = CPopulation::GetPedGroupPed(29, IndexShopKeeper, CPopulation::CurrentWorldZone);

        ClearSlots(1);

        RequestModel(ShopKeeperMI, STRFLAG_FORCE_LOAD);
        ms_pedsLoaded[0] = ShopKeeperMI;
        ms_numPedsLoaded++;
        break;
    }
    case 2:
    {
        ClearSlots(8);

        Int32 RandomIndex =
            CGeneral::GetRandomNumberInRange(0, CPopulation::GetNumPedsInGroup(30, POP_WORLD_ZONE_DEFAULT));
        for (Int32 C = 0; C < 8; C++)
        {
            Int32 OfficeWorkerMI = CPopulation::GetPedGroupPed(
                30, (RandomIndex + C) % CPopulation::GetNumPedsInGroup(30, POP_WORLD_ZONE_DEFAULT),
                CPopulation::CurrentWorldZone);
            RequestModel(OfficeWorkerMI, STRFLAG_FORCE_LOAD);
            ms_pedsLoaded[C] = OfficeWorkerMI;
            ms_numPedsLoaded++;
        }
        break;
    }
    }
}

Int32 CStreaming::FindMIPedSlotForInterior(Int32 Slot)
{
    for (Int32 C = 0; C < 8; C++)
    {
        Int32 MI = ms_pedsLoaded[(Slot + C) % 8];
        if (MI >= 0 && HasModelLoaded(MI))
            return MI;
    }
    return 7;
}

bool CStreaming::AddToLoadedVehiclesList(Int32 MI)
{
    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->ResetNumTimesUsed();

    // car group 29: the boats (unnamed)
    if (CPopulation::IsCarInCarGroup(29, MI))
        CPopulation::m_LoadedBoats.AddMember(MI);
    else if (IsCarModelNeededInCurrentZone(MI))
        CPopulation::m_AppropriateLoadedCars.AddMember(MI);
    else
        CPopulation::m_InAppropriateLoadedCars.AddMember(MI);

    for (Int32 Gang = 0; Gang < 10; Gang++)
    {
        if (CPopulation::IsCarInCarGroup(Gang + POPCYCLE_TYPEGROUPS, MI))
            CPopulation::m_LoadedGangCars[Gang].AddMember(MI);
    }

    ms_vehiclesLoaded.AddMember(MI);
    return true;
}

// pMI has a model per slot: -1 leaves the slot alone, -2 empties it
void CStreaming::StreamPedsIntoRandomSlots(Int32 *pMI)
{
    for (Int32 C = 0; C < 8; C++)
    {
        if (pMI[C] >= 0)
        {
            if (ms_pedsLoaded[C] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[C]);
                SetModelTxdIsDeletable(ms_pedsLoaded[C]);
                ms_pedsLoaded[C] = -1;
                ms_numPedsLoaded--;
            }
            RequestModel(pMI[C], STRFLAG_FORCE_LOAD);
            ms_pedsLoaded[C] = pMI[C];
            ms_numPedsLoaded++;
        }
        else if (pMI[C] == -2)
        {
            if (ms_pedsLoaded[C] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[C]);
                SetModelTxdIsDeletable(ms_pedsLoaded[C]);
                ms_pedsLoaded[C] = -1;
                ms_numPedsLoaded--;
            }
        }
    }
}

void CStreaming::RemoveDodgyPedsFromRandomSlots()
{
    for (Int32 i = 0; i < 8; i++)
    {
        switch (ms_pedsLoaded[i])
        {
        case MODEL_VWFYST1:
        case MODEL_VBFYST2:
        case MODEL_VHFYST3:
        case MODEL_SBFYSTR:
        case MODEL_SWFYSTR:
            SetModelIsDeletable(ms_pedsLoaded[i]);
            SetModelTxdIsDeletable(ms_pedsLoaded[i]);
            ms_pedsLoaded[i] = -1;
            ms_numPedsLoaded--;
            break;
        }
    }
}

bool CStreaming::CarIsCandateForRemoval(Int32 MI)
{
    return CModelInfo::GetModelInfo(MI)->GetNumRefs() == 0 &&
           !ms_aInfoForModel[MI].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED) && HasModelLoaded(MI);
}

bool CStreaming::RemoveLoadedVehicle()
{
    for (Int32 C = 0; C < CPopulation::m_InAppropriateLoadedCars.CountMembers(); C++)
    {
        Int32 MI = CPopulation::m_InAppropriateLoadedCars.GetMember(C);
        if (CarIsCandateForRemoval(MI))
        {
            RemoveModel(MI);
            return true;
        }
    }

    Int32 NumBoatsWanted = 0;
    if (m_bBoatsNeeded)
        NumBoatsWanted = 2;

    if (CPopulation::m_LoadedBoats.CountMembers() > NumBoatsWanted)
    {
        for (Int32 C = 0; C < CPopulation::m_LoadedBoats.CountMembers(); C++)
        {
            Int32 MI = CPopulation::m_LoadedBoats.GetMember(C);
            if (CarIsCandateForRemoval(MI))
            {
                RemoveModel(MI);
                return true;
            }
        }
    }

    CLoadedCarGroup Temp = CPopulation::m_AppropriateLoadedCars;
    Temp.SortBasedOnUsage();
    for (Int32 C = 0; C < Temp.CountMembers(); C++)
    {
        Int32 MI = Temp.GetMember(C);
        if (CarIsCandateForRemoval(MI))
        {
            RemoveModel(MI);
            return true;
        }
    }

    return false;
}

void CStreaming::RemoveCarModel(Int32 modelId)
{
    CPopulation::m_AppropriateLoadedCars.RemoveMember(modelId);
    CPopulation::m_InAppropriateLoadedCars.RemoveMember(modelId);
    CPopulation::m_LoadedBoats.RemoveMember(modelId);
    for (Int32 C = 0; C < 11; C++)
        CPopulation::m_LoadedGangCars[C].RemoveMember(modelId);
    ms_vehiclesLoaded.RemoveMember(modelId);
    CPopulation::RemoveSpecificDriverModelsForCar(modelId);
}

int32 CStreaming::GetGta3ImageIndex()
{
    return gGta3ImageIndex;
}
