#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Templates/LinkList.h"
#include "../IOP/cdstream/cdstream.h"

class CDirectory;
class CEntity;
class CLoadedCarGroup;
class CPtrList;
struct CStreamingFile;
class CStreamingInfo;
class CVector;

// where each kind of resource starts in the model ids (macros, not in the DWARF; values from the code, names from
// gta-reversed): textures, collision, IPLs, path regions, animations, car recordings, scripts
#ifdef SAMP_BUILD
#define RESOURCE_ID_TXD 20000
#define RESOURCE_ID_COL 25000
#define RESOURCE_ID_IPL 25512
#define RESOURCE_ID_DAT 25768
#define RESOURCE_ID_IFP 25832
#define RESOURCE_ID_RRR 26012
#define RESOURCE_ID_SCM 26487
#define RESOURCE_ID_LISTS 26569
#define NUM_RESOURCE_IDS 26573
#else
#define RESOURCE_ID_TXD 20000
#define RESOURCE_ID_COL 25000
#define RESOURCE_ID_IPL 25255
#define RESOURCE_ID_DAT 25511
#define RESOURCE_ID_IFP 25575
#define RESOURCE_ID_RRR 25755
#define RESOURCE_ID_SCM 26230
// after the scripts come the loaded and requested lists' head and tail entries (names ours, not the original's
// (unconfirmed))
#define RESOURCE_ID_LISTS 26312
#define NUM_RESOURCE_IDS 26316
#endif
#define NUM_STREAMED_SCRIPTS (RESOURCE_ID_LISTS - RESOURCE_ID_SCM)

// CStreamingInfo::m_status (an anonymous enum, streaming.h:89)
enum
{
    STRINFO_NOTLOADED,
    STRINFO_LOADED,
    STRINFO_LOADREQUESTED,
    STRINFO_LOADING,
    STRINFO_LOADING_LARGEFILE,
};
// old names, kept while users move to the DWARF's (remove once none is left)
#define STREAMING_LOADED STRINFO_LOADED

// CStreamingInfo::m_flags (an anonymous enum, streaming.h:107)
enum
{
    STRFLAG_ONHARDDRIVE = 0x1,
    STRFLAG_DONTDELETE = 0x2,
    STRFLAG_MISSION_REQUIRED = 0x4,
    STRFLAG_FORCE_LOAD = 0x8,
    STRFLAG_PRIORITY_LOAD = 0x10,
    STRFLAG_LOADSCENE = 0x20,
    STRFLAG_READFROMHD = 0x40,
    STRFLAG_CPU_TEXTURE = 0x80,
};
// old names, kept while users move to the DWARF's (remove once none is left)
#define STREAMING_GAME_REQUIRED STRFLAG_DONTDELETE
#define STREAMING_MISSION_REQUIRED STRFLAG_MISSION_REQUIRED
#define STREAMING_KEEP_IN_MEMORY STRFLAG_FORCE_LOAD
#define STREAMING_PRIORITY_REQUEST STRFLAG_PRIORITY_LOAD

class CStreamingInfo
{
    int16 m_nextIndex;
    int16 m_prevIndex;
    int16 m_nextModelOnCd;
    uint8 m_flags;
    uint8 m_image;
    uint32 m_cdPosn;
    uint32 m_cdSize;
    uint8 m_status;
    static CStreamingInfo *ms_pArrayBase;
    friend class CStreaming;  // CStreaming::Init2 sets the list ends' indices directly (unconfirmed)
public:
    void Init();
    int32 GetStatus() { return m_status; }
    void SetStatus(int32 status) { m_status = status; }
    void ClearFlags() { m_flags = 0; }
    uint8 GetFlags() { return m_flags; }
    void ClearFlag(int32 flag) { m_flags &= ~flag; }
    void SetFlag(int32 flag) { m_flags |= flag; }
    uint8 IsFlagSet(int32 flag) { return m_flags & flag; }
    void AddToList(CStreamingInfo *pListHead);
    void RemoveFromList();
    CStreamingInfo *GetNext();
    CStreamingInfo *GetPrev();
    void SetNext(CStreamingInfo *info);
    void SetPrev(CStreamingInfo *info);
    bool InList();
    uint32 GetCdPosn();
    uint32 GetCdSize();
    bool GetCdPosnAndSize(uint32 &posn, uint32 &size);
    void SetCdPosnAndSize(uint32 posn, uint32 size);
    int16 GetNextModelOnCd() { return m_nextModelOnCd; }
    void SetNextModelOnCd(int16 next) { m_nextModelOnCd = next; }
    void SetCdImage(int32 image) { m_image = image; }
    uint8 GetCdImage();
    static void SetArrayBase(CStreamingInfo *pBase) { ms_pArrayBase = pBase; }
};

struct CStreamingFile
{
    char m_name[40];
    bool m_bRegister;
    int32 m_lsn;
};

class CStreaming
{
    friend class CStreamingInfo;  // GetCdPosn reads ms_files (unconfirmed)
public:
    enum Status
    {
        STATUS_IDLE,
        STATUS_LOADING,
        STATUS_LOADING_LARGEFILE,
        STATUS_ERROR,
    };
    struct StreamChannel
    {
        int32 currentLoading[16];
        int32 bufferOffset[16];
        CStreaming::Status status;
        int32 loadTime;
        int32 loadStart;
        int32 loadSize;
        int32 attempts;
        int32 error;
    };
    static void Init();
    static void Init2();
    static void ReadIniFile();
    static void ReInit();
    static void Update();
    static bool IsInitialised();
    static void InitImageList();
    static int32 AddImageToList(const char *pImageName, bool bRegisterFiles);
    static void UpdateForAnimViewer();
    static void Shutdown();
    static void DisableStreaming() { ms_disableStreaming = true; }
    static void EnableStreaming() { ms_disableStreaming = false; }
    static bool IsStreamingDisabled() { return ms_disableStreaming; }
    static bool IsModelRequested(int32);
    static bool HasModelLoaded(int32 index) { return ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED; }
#ifdef SAMP_BUILD
    static bool HasValidStreamEntry(int32 index)
    {
        if (index < 0 || index >= NUM_RESOURCE_IDS) return false;
        CStreamingInfo &si = ms_aInfoForModel[index];
        uint32 posn = 0, size = 0;
        if (!si.GetCdPosnAndSize(posn, size) || size == 0) return false;
        uint8 img = si.m_image;
        if (img >= (sizeof(ms_files) / sizeof(ms_files[0]))) return false;
        return ms_files[img].m_name[0] != '\0' && ms_files[img].m_lsn != -1;
    }
#endif
    static uint32 GetModelFlags(int32 index) { return ms_aInfoForModel[index].GetFlags(); }
    static int32 GetModelSize(int32);
    static const char *GetModelCDName(int32 index);
    static void SetModelFlag(int32, uint32);
    static bool IsObjectInCdImage(int32 index);
    static int32 GetNumberModelsRequested() { return ms_numModelsRequested; }
    static int32 GetMemoryUsed();
    static void ClearFlagForAll(uint32 flag);
    static char *GetStreamingBuffer() { return ms_pStreamingBuffer[0]; }
    static int32 GetStreamingBufferSize() { return ms_streamingBufferSize; }
    static const char *GetObjectName(int32);
    static bool IsVeryBusy();
    static void DeleteFarAwayRwObjects(const CVector &posn);
    static void DeleteVeryFarAwayRwObjects(const CVector &);
    static void DeleteAllRwObjects();
    static void DeleteRwObjectsAfterDeath(const CVector &posn);
    static void AddModelsToRequestList(const CVector &posn, uint32 reqFlag);
    static void AddLodsToRequestList(const CVector &posn, uint32 reqFlag);
    static void InstanceLoadedModels(const CVector &posn);
    static void RequestModel(int32 index, int32 flags);
    static void LoadModel(int32, int32);
    static void RemoveModel(int32 index);
    static void RemoveAllUnusedModels();
    static void RemoveUnusedModelsInLoadedList();
    static void LoadAllRequestedModels(bool bPriorityRequestsOnly);
    static void LoadRequestedModels();
    static void RequestFilesInChannel(int32 ch);
    static void FlushChannels();
    static void FlushRequestList();
    static void LoadScene(const CVector &posn);
    static void LoadSceneCollision(const CVector &posn);
    static void SetModelIsDeletable(int32 index);
    static void SetModelTxdIsDeletable(int32 index);
    static void SetMissionDoesntRequireModel(int32 index);
    static void RequestSpecialModel(int32 index, const char *pName, int32 flags);
    static void RequestPlayerSection(int32 index, const char *pName, int32 flags);
    static void RequestFile(int32 index, int32 posn, int32 size, int32 image, int32 flags);
    static void MakeSpaceFor(int32 bytes);
    static void ImGonnaUseStreamingMemory();
    static void IHaveUsedStreamingMemory();
    static void UpdateMemoryUsed();
    static void RemoveBigBuildings();
    static void RequestBigBuildings(const CVector &posn);
    static void InstanceBigBuildings(const CVector &);
    static void RemoveBuildingsNotInArea(int32 area);
    static void RequestAllModels();
    static void RequestModelStream(int32 ch);
    static bool CheckImageSize(int32);
    static void AssertImageSize(int32);
    static void PurgeRequestList();
    static void EnableRequestListPurge(bool);
    static int32 GetDefaultCopModel();
    static int32 GetDefaultCopCarModel(Bool bNoBikes);
    static void StreamCopModels(int32 level);
    static void RemoveMotorcycleCopModels();
    static void DisableCopBikes(bool disable);
    static int32 GetDefaultMedicModel();
    static int32 GetDefaultAmbulanceModel();
    static int32 GetDefaultFiremanModel();
    static int32 GetDefaultFireEngineModel();
    static int32 GetDefaultCabDriverModel();
    static bool StreamAmbulanceAndMedic(bool bInMemory);
    static bool StreamFireEngineAndFireman(bool bInMemory);
    static void StreamZoneModels(const CVector &posn);
    static void StreamZoneModels_Gangs(const CVector &posn);
    static void LoadInitialPeds();
    static void RemoveInappropriatePedModels();
    static void RequestSpecialChar(int32 index, const char *pName, int32 flags);
    static bool HasSpecialCharLoaded(int32 index);
    static void SetSpecialCharIsDeletable(int32 index);
    static void SetMissionDoesntRequireSpecialChar(int32 index);
    static void ReclassifyLoadedCars();
    static bool IsCarModelNeededInCurrentZone(Int32 MI);
    static void RemoveCurrentZonesModels();
    static bool RemoveLoadedZoneModel();
    static void StreamPedsIntoRandomSlots(Int32 *pMI);
    static void RemoveDodgyPedsFromRandomSlots();
    static void LoadInitialVehicles();
    static void LoadZoneVehicle(const CVector &posn);
    static bool CarIsCandateForRemoval(Int32 MI);
    static bool RemoveLoadedVehicle();
    static void RemoveCarModel(Int32 modelId);
    static void SetLoadVehiclesInLoadScene(bool bLoad);
    static void LoadInitialWeapons();
    static void RequestCollisionModels(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_COL, flags); }
    static void RemoveCollisionModels(int32 index) { RemoveModel(index + RESOURCE_ID_COL); }
    static uint32 GetCollisionFlags(int32 index) { return GetModelFlags(index + RESOURCE_ID_COL); }
    static void RequestIpl(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_IPL, flags); }
    static void RemoveIpl(int32 index) { RemoveModel(index + RESOURCE_ID_IPL); }
    static uint32 GetIplFlags(int32 index) { return GetModelFlags(index + RESOURCE_ID_IPL); }
    static void RequestPathRegion(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_DAT, flags); }
    static void RemovePathRegion(int32 index) { RemoveModel(index + RESOURCE_ID_DAT); }
    static void RequestAnimations(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_IFP, flags); }
    static void RemoveAnimations(int32 index) { RemoveModel(index + RESOURCE_ID_IFP); }
    static void SetAnimationsAreDeletable(int32 index) { SetModelIsDeletable(index + RESOURCE_ID_IFP); }
    static void SetMissionDoesntRequireAnimations(int32 index)
    {
        SetMissionDoesntRequireModel(index + RESOURCE_ID_IFP);
    }
    static void RequestCarRecording(int32, int32);
    static void RemoveCarRecording(int32);
    static void RequestScript(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_SCM, flags); }
    static void RemoveScript(int32 index) { RemoveModel(index + RESOURCE_ID_SCM); }
    static bool HasScriptLoaded(int32 index) { return HasModelLoaded(index + RESOURCE_ID_SCM); }
    static void SetMissionDoesntRequireScript(int32 index) { SetMissionDoesntRequireModel(index + RESOURCE_ID_SCM); }
    static void RequestVehicleUpgrade(int32 modelId, int32 flags);
    static bool HasVehicleUpgradeLoaded(int32 modelId);
    static CLink<CEntity *> *AddEntity(CEntity *pEntity);
    static void RenderEntity(CLink<CEntity *> *pLink);
    static void StartRenderEntities();
    static void RemoveEntity(CLink<CEntity *> *pLink);
    static bool DeleteLeastUsedEntityRwObject(bool bVisibleOnly, uint32 ignoreFlags);
    static bool Save();
    static bool Load();
    static int32 GetDiscInDrive();
    static void ForceLayerToRead(int32 layer);
    static uint32 ms_memoryAvailable;
    static void PossiblyStreamCarOutAfterCreation(Int32 MI);
    static bool WeAreTryingToPhaseVehicleOut(Int32 MI);
    static void ClearSlots(Int32 SlotsToClear);
    static void StreamPedsForInterior(Int32 InteriorType);
    static Int32 FindMIPedSlotForInterior(Int32 Slot);
    static int32 GetGta3ImageIndex();
    static void LoadCdDirectory();
    static void LoadCdDirectory(const char *pDirName, int32 imgIndex);
private:
    static void DeleteRwObjectsInSectorList(CPtrList &list, Int32 x = -1, Int32 y = -1);
    static void DeleteRwObjectsInOverlapSectorList(CPtrList &, int32, int32);
    static void ProcessEntitiesInSectorList(CPtrList &list, float CenterX, float CenterY, float MinX, float MinY,
                                            float MaxX, float MaxY, float radius, uint32 reqFlag);
    static void ProcessEntitiesInSectorList(CPtrList &list, uint32 reqFlag);
    static void InstanceLoadedModelsInSectorList(CPtrList &list);
    static bool RemoveLeastUsedModel(uint32 ignoreFlags);
    static void DeleteRwObjectsBehindCamera(int32 memory);
    static bool DeleteRwObjectsBehindCameraInSectorList(CPtrList &list, int32 memory);
    static bool DeleteRwObjectsNotInFrustumInSectorList(CPtrList &list, int32 memory);
    static bool AreAnimsUsedByRequestedModels(int32 index);
    static void RemoveModelsNotVisibleFromCullzone();
    static void RemoveModelsNotVisibleFromCullzoneInSectorList(CPtrList &list);
    static int32 GetCdImageOffset(int32 cdPosn);
    static int32 GetNextFileOnCd(int32 cdPosn, bool bUsePriority);
    static bool ProcessLoadingChannel(int32 ch);
    static bool ConvertBufferToObject(char *pBuffer, int32 index, int32 ch);
    static bool FinishLoadingLargeFile(char *pBuffer, int32 index);
    static void RetryLoadFile(int32 ch);
    static void StreamOneNewCar();
    static bool PlayerIsFlyingFast();
    static void StreamVehiclesAndPeds_Always(const CVector &posn);
    static void StreamVehiclesAndPeds();
    static bool AddToLoadedVehiclesList(Int32 MI);
    static void RemoveFromLoadedVehiclesList(int32);
    static bool ms_disableStreaming;
    static CStreamingInfo ms_aInfoForModel[NUM_RESOURCE_IDS];
    static uint32 ms_imageOffsets[6];
    static uint32 ms_imageSizes[6];
    static uint32 ms_interiorImageOffsets[2];
    static uint32 ms_imageSize;
    static uint32 ms_lastImageRead;
    static CStreamingInfo *ms_pStartLoadedList;
    static CStreamingInfo *ms_pEndLoadedList;
    static CStreamingInfo *ms_pStartRequestedList;
    static CStreamingInfo *ms_pEndRequestedList;
    static int32 ms_numModelsRequested;
    static int32 ms_memoryUsed;
    static bool ms_bEnableRequestListPurge;
    static int32 desiredNumVehiclesLoaded;
    static Int32 ms_currentZoneType;
    static int16 ms_loadedGangs;
    static int16 ms_loadedGangCars;
    static int32 ms_lastCullZone;
    static int32 ms_numPriorityRequests;
    static bool m_bHarvesterModelsRequested;
    static int32 ms_oldSectorX;
    static int32 ms_oldSectorY;
    static int32 ms_channelError;
    static int32 ms_bIsInitialised;
    static CStreaming::StreamChannel ms_channel[2];
    static char *ms_pStreamingBuffer[2];
    static int32 ms_streamingBufferSize;
    static bool ms_bLoadingBigModel;
    static CDirectory *ms_pExtraObjectsDir;
    static CLinkList<CEntity *> ms_rwObjectInstances;
#ifdef SAMP_BUILD
#define NUM_STREAMING_FILES 16
#else
#define NUM_STREAMING_FILES 8
#endif
    static CStreamingFile ms_files[NUM_STREAMING_FILES];
    static bool m_bBoatsNeeded;
public:
    static int32 ms_numPedsLoaded;
    static Int32 ms_NextPedToLoadFromGroup[18];
    static Int32 ms_pedsLoaded[8];
    static bool m_bStreamHarvesterModelsThisFrame;
    static CLoadedCarGroup ms_vehiclesLoaded;
};
