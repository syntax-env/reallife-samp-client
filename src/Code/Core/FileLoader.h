// Partial: declarations are added as decompiled units need them.
#pragma once

#include "Endianness.h"
#include "dma.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/babinary.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"
#include "../../RWMBR/SDK/world/baclump.h"

class CEntity;

class CFileObjectInstance
{
public:
    float posx;
    float posy;
    float posz;
    float quatx;
    float quaty;
    float quatz;
    float quatw;
    int32 instanceIndex;
    // aaf.flags
    enum
    {
        FLAG_NONE,
        FLAG_LOWPRIORITY,
        FLAG_FULLMATRIX,
        FLAG_UNDERWATER = 4,
        FLAG_TUNNEL = 8,
        FLAG_TUNNELTRANSITION = 16,
    };
    union
    {
        int32 areaCodeAndFlags;
        struct
        {
            int32 areacode : 8;
            int32 flags : 24;
        } aaf;
    };
    int32 lodIndex;
};

class CFileCarGenerator
{
public:
    float m_x;
    float m_y;
    float m_z;
    float m_r;
    int32 m_modelID;
    int32 m_col1;
    int32 m_col2;
    int32 m_flagVal;
    int32 m_alarmChance;
    int32 m_lockedChance;
    int32 m_minDelay;
    int32 m_maxDelay;
};

struct CIPLFileBinaryHeader
{
    int16 iNumObjectInstance;
    int16 iNumMultiBuilding;
    int16 iNumZone;
    int16 iNumCullZone;
    int16 iNumOcclusionVolume;
    int16 iNumEntryExit;
    int16 iNumGarage;
    int16 iNumPickup;
    int16 iNumCarGenerator;
    int16 iNumStuntJump;
    int16 iNumTimeCyclesMod;
    int16 iNumPath;
    CFileObjectInstance *pObjectInstances;
    void *pMultiBuildings;
    void *pZones;
    void *pCullZones;
    void *pOcclusionVolumes;
    void *pEntryExits;
    void *pGarages;
    void *pPickups;
    CFileCarGenerator *pCarGenerators;
    void *pStuntJumps;
    void *pTimeCyclesMods;
    void *pPaths;
};

class CBoundingBox;
class CColModel;

class CFileLoader
{
    friend class CIplStore;  // it loads instances and car generators; the friend isn't in the DWARF (unconfirmed)
    static char ms_line[512];
public:
    static void LoadObjectTypes(const char *pFilename);
    static void ReloadObjectTypes(const char *pFilename);
    static void ReloadPaths(const char *pFilename);
    static void LoadScene(const char *pFilename);
    static void LoadMapZones(const char *);
    static void LoadLevel(const char *pDatFilename);
    static void LoadCollisionFromDatFile(uint32);
    static void LoadAtomicFile(const char *pFilename);
    static RpClump *LoadAtomicFile2Return(const char *pFilename);
    static void LoadClumpFile(const char *pFilename);
    static bool LoadAtomicFile(RwStream *pStream, uint32 index);
    static bool LoadClumpFile(RwStream *pStream, uint32 index);
    static bool StartLoadClumpFile(RwStream *pStream, uint32 index);
    static bool FinishLoadClumpFile(RwStream *pStream, uint32 index);
    static RwTexDictionary *LoadTexDictionary(const char *pFilename);
    static void AddTexDictionaries(RwTexDictionary *pMasterTxd, RwTexDictionary *pTxd);
    static void LoadCollisionFile(const char *pFilename, uint8 level);
    static bool LoadCollisionFile(uint8 *pBuffer, uint32 size, uint8 level);
    static bool LoadCollisionFileFirstTime(uint8 *pBuffer, uint32 size, uint8 level);
    static bool LoadBBFromCollisionFile(uint8 *, uint32, uint8);
    static void SaveTexDictionary(RwTexDictionary *pTxd, const char *pFilename);
    static void LoadCollisionModel(uint8 *p, CColModel &colModel, const char *pColModelName);
    static void LoadCollisionModelVer2(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName);
    static void LoadCollisionModelVer3(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName);
    static void LoadCollisionModelVer4(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName);
    static char *LoadLine(u_native fid);
    static char *LoadLine(uint8 **ppData, int32 &size);
private:
    static RpAtomic *FindRelatedModelInfoCB(RpAtomic *pAtomic, void *data);
    static RpAtomic *SetRelatedModelInfoCB(RpAtomic *pAtomic, void *data);
    static void LoadBoundingBox(uint8 *p, CBoundingBox &boundingBox);
    static int32 LoadObject(const char *pLine);
    static int32 LoadTimeObject(const char *pLine);
    static int32 LoadMLO(const char *);
    static void LoadMLOInstance(int32, const char *);
    static int32 LoadWeaponObject(const char *pLine);
    static int32 LoadAnimatedClumpObject(const char *pLine);
    static int32 LoadClumpObject(const char *pLine);
    static int32 LoadVehicleObject(const char *pLine);
    static int32 LoadPedObject(const char *pLine);
    static void LoadXtraCompsObject(const char *);
    static int32 LoadPathHeader(const char *pLine, int32 &type);
    static void LoadPedPathNode(const char *pLine, int32 pathId, int32 nodeId);
    static void LoadCarPathNode(const char *pLine, int32 pathId, int32 nodeId, bool bOnWater);
    static void LoadGarage(const char *pLine);
    static void LoadEntryExit(const char *pLine);
    static void Load2dEffect(const char *pLine);
    static void LoadTXDParent(const char *pLine);
    static void LoadCullZone(const char *pLine);
    static void LoadOcclusionVolume(const char *pLine, const char *pFilename);
    static void LoadAudioZone(const char *pLine);
    static CEntity *LoadMultiBuilding(char *);
    static void ReloadObject(const char *);
    static CEntity *LoadObjectInstance(const char *pLine);
    static CEntity *LoadObjectInstance(CFileObjectInstance *pObject, const char *pName);
    static void LoadZone(const char *pLine);
    static void LoadPickup(const char *pLine);
    static void LoadCarGenerator(const char *pLine, int32 level);
    static void LoadCarGenerator(CFileCarGenerator *pFileCarGen, int32 level);
    static void LoadStuntJump(const char *pLine);
    static void LoadTimeCyclesModifier(const char *pLine);
};
