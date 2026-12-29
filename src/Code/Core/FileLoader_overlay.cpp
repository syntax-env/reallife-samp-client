#include "FileLoader.h"
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#include "reallife/ImgCrypto.h"
#endif
#include "Debug.h"
#include "fileMgr.h"
#include "Game.h"
#include "../Buildings/IplStore.h"
#include "../Collision/ColStore.h"
#include "../FrontEnd/loadingscreen.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/TimeModelInfo.h"
#include "../Peds/PedType.h"
#include "../Peds/PopCycle.h"
#include "../Peds/population.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Animation/AnimManager.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../Collision/TempColModels.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/train.h"
#include "../Control/garages.h"
#include "../Control/pickups.h"
#include "zones.h"
#include "../Renderer/2DEffect.h"
#include "ModelIndices.h"
#include "../Effects/fxManager.h"
#include "Directory.h"
#include "../ModelInfo/modelinfoaccel.h"
#include "../Control/record.h"
#include "../Control/script.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"
#include "World.h"
#include "../Pipes/CarFXRenderer.h"
#include "Camera.h"
#include "../RwStuff/MemoryMgr.h"
#include "../../RWMBR/SDK/src/baimras.h"
#include "KeyGen.h"
#include "../Collision/ColAccel.h"
#include "../Collision/ColModel.h"
#include "../Audio/audiozones.h"
#include "../Control/entryexits.h"
#include "../Renderer/occlusion.h"
#include "../Renderer/zonecull.h"
#include "../Control/stuntjump.h"
#include "TimeCycle.h"
#include "../Vehicles/handlingMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../../RWMBR/SDK/src/babintex.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ModelIds.h"

// names ours, not the original's (unconfirmed):
#define PATH_NODE_LINES 12  // a path in the paths section is its header line and this many node lines
#define MIN_LOD_DISTANCE \
    4.0f  // a fourth field under this is the other line format's LOD count (1 to 3), not a distance

typedef struct
{
    char tag[4];
    int32 size;
} ColTag;

// A tag's four characters as the little-endian word the collision file loaders switch on: names ours, not the
// original's (unconfirmed). The reader takes `&tag`, which the original's code needs (see LoadCollisionFile); MakeColTag
// builds the case labels from the strings at compile time.
static uint32 GetTagId(const ColTag *tag)
{
    return *(const uint32 *)tag->tag;
}

static constexpr uint32 MakeColTag(const char *tag)
{
    return (uint32)(uint8)tag[0] | (uint32)(uint8)tag[1] << 8 | (uint32)(uint8)tag[2] << 16 |
           (uint32)(uint8)tag[3] << 24;
}

// defined in ModelInfoAccel.cpp
extern CModelInfoAccelerator gModelInfoAccelerator;
// defined in RenderQueue.cpp
bool IsLowSpecDevice();
// defined in FileLoader.cpp
void GetNameAndDamage(const char *pName, char *pObjName, bool &bDamage);
// defined in NodeNamePlugin.cpp
const char *GetFrameNodeName(RwFrame *pFrame);
// defined in TxdLoad.cpp
RwTexDictionary *RwTexDictionaryGtaStreamRead(RwStream *pStream);
// defined in Loadingscreen.cpp
void LoadingScreen(const char *pMsg, const char *pMsg2, const char *pSplashName);

const char *GetFilename(const char *pPath)
{
    const char *pLastSlash = strrchr(pPath, '\\');
    return pLastSlash ? pLastSlash + 1 : pPath;
}

void LoadingScreenLoadingFile(const char *pFilename)
{
    sprintf(gString, "Loading %s", GetFilename(pFilename));
    LoadingScreen("Loading the Game", gString, NULL);
}

void PrintGapsInModelInfoArray()
{
    // the DWARF has i and start as the constants 0 and -1; whatever used them left no code
    int32 i = 0;
    int32 start = -1;
}

void MatchAllModelStrings();
static void AddBuildingInstancesToWorld(uint32 extra);

void CFileLoader::LoadLevel(const char *pDatFilename)
{
    u_native fd;
    char *pLine;
    char filename[64];
    char *pFilename;
    RwTexDictionary *pCurrentTxd = RwTexDictionaryGetCurrent();
    RwTexDictionary *pTxd;
    bool startedLoadingIPLs = false;
    eLevelName oldLevel;
    char *pSplash;

    if (pCurrentTxd == NULL)
    {
        pCurrentTxd = RwTexDictionaryCreate();
        RwTexDictionarySetCurrent(pCurrentTxd);
    }

    fd = CFileMgr::OpenFile(pDatFilename, "r");
#ifdef SAMP_BUILD
    if (!fd)
        printf("[GTASA] ERROR: CFileLoader::LoadLevel failed to open '%s'\n", pDatFilename ? pDatFilename : "(null)");
#endif

    while ((pLine = LoadLine(fd)) != NULL)
    {
        if (*pLine == '#')
            continue;

        if (!strncmp("EXIT", pLine, 4))
            break;

        if (!strncmp("TEXDICTION", pLine, 10))
        {
            strcpy(filename, pLine + 11);
            LoadingScreenLoadingFile(filename);
            pTxd = LoadTexDictionary(filename);
            AddTexDictionaries(pCurrentTxd, pTxd);
            RwTexDictionaryDestroy(pTxd);
        }
        else if (!strncmp("IMG", pLine, 3))
        {
            pFilename = pLine + 4;
            if (strcmp(pFilename, "MODELS\\GTA_INT.IMG"))
            {
                // the models' archives are read from TEXDB instead: "MODELS\X.IMG" becomes "TEXDB\X.IMG"
                if (!strncmp(pFilename, "MODELS", 6))
                {
                    pFilename++;
                    strncpy(pFilename, "TEXDB", 5);
                }
                if (!strcmp(pFilename, "DATA\\SCRIPT\\SCRIPT.IMG"))
#ifdef SAMP_BUILD
                    CStreaming::AddImageToList(SampHook_GetScriptImgPath(), true);
#else
                    CStreaming::AddImageToList("DATA\\SCRIPT\\SCRIPTV1.IMG", true);
#endif
                else
                    CStreaming::AddImageToList(pFilename, true);
            }
        }
        else if (!strncmp("COLFILE", pLine, 7))
        {
            pFilename = pLine + 10;  // past "COLFILE n ": the level number is ignored
            LoadingScreenLoadingFile(pFilename);
            LoadCollisionFile(pFilename, LEVEL_GENERIC);
        }
        else if (!strncmp("MODELFILE", pLine, 9))
        {
            pFilename = pLine + 10;
            LoadingScreenLoadingFile(pFilename);
            LoadAtomicFile(pFilename);
        }
        else if (!strncmp("HIERFILE", pLine, 8))
        {
            pFilename = pLine + 9;
            LoadingScreenLoadingFile(pFilename);
            LoadClumpFile(pFilename);
        }
        else if (!strncmp("IDE", pLine, 3))
        {
            pFilename = pLine + 4;
            LoadingScreenLoadingFile(pFilename);
            LoadObjectTypes(pFilename);
        }
        else if (!strncmp("IPL", pLine, 3))
        {
            strcpy(filename, pLine + 4);

            if (!startedLoadingIPLs)
            {
#ifdef SAMP_BUILD
                if (u_native rlIde = CFileMgr::OpenFile("SAMP\\reallife.ide", "rb"))
                {
                    CFileMgr::CloseFile(rlIde);
                    LoadingScreenLoadingFile("SAMP\\reallife.ide");
                    LoadObjectTypes("SAMP\\reallife.ide");
                }
#endif
                MatchAllModelStrings();
            }

            if (!startedLoadingIPLs)
            {
                LoadingScreenLoadingFile("Object Data");
                CObjectData::Initialise("DATA\\OBJECT.DAT", false);
                LoadingScreenLoadingFile("Setup vehicle info data");
                CVehicleModelInfo::SetupCommonData();
                LoadingScreenLoadingFile("Streaming Init");
                CStreaming::Init();
                CLoadingScreen::NewChunkLoaded();
                LoadingScreenLoadingFile("Collision");
                CColStore::LoadAllBoundingBoxes();

                for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
                {
                    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(i);
                    if (pModelInfo)
                        pModelInfo->ConvertAnimFileIndex();
                }
            }

            LoadingScreenLoadingFile(filename);
            LoadScene(filename);
            startedLoadingIPLs = true;
        }
    }

    CFileMgr::CloseFile(fd);

    RwTexDictionarySetCurrent(pCurrentTxd);

    if (startedLoadingIPLs)
    {
        CIplStore::LoadAllRemainingIpls();
        CColStore::BoundingBoxesPostProcess();
#ifndef SAMP_BUILD
        CTrain::InitTrains();
#endif
        CColStore::RemoveAllCollision();
#ifdef SAMP_BUILD
        extern void LoadReallifeColSlots();
        LoadReallifeColSlots();
#endif
    }
}

RwTexDictionary *CFileLoader::LoadTexDictionary(const char *pFilename)
{
    RwTexDictionary *pTxd = NULL;
    RwStream *pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);

    if (pStream)
    {
        if (RwStreamFindChunk(pStream, rwID_TEXDICTIONARY, NULL, NULL))
            pTxd = RwTexDictionaryGtaStreamRead(pStream);
        RwStreamClose(pStream, NULL);
    }

    if (pTxd == NULL)
        pTxd = RwTexDictionaryCreate();
    return pTxd;
}

void CFileLoader::SaveTexDictionary(RwTexDictionary *pTxd, const char *pFilename)
{
    RwStream *pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, pFilename);

    if (pStream)
    {
        RwTexDictionaryStreamWrite(pTxd, pStream);
        RwStreamClose(pStream, NULL);
    }
}

static RwTexture *MoveTexturesCB(RwTexture *pTexture, void *pData)
{
    RwTexDictionary *pTxd = (RwTexDictionary *)pData;
    RwTexDictionaryAddTexture(pTxd, pTexture);
    return pTexture;
}

void CFileLoader::AddTexDictionaries(RwTexDictionary *pMasterTxd, RwTexDictionary *pTxd)
{
    RwTexDictionaryForAllTextures(pTxd, MoveTexturesCB, pMasterTxd);
}

RpAtomic *CFileLoader::FindRelatedModelInfoCB(RpAtomic *pAtomic, void *data)
{
    RpClump *pClump = (RpClump *)data;
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RwFrame *pNewFrame;
#ifdef SAMP_BUILD
    char objName[128];
#else
    char objName[21];
#endif
    int32 index;
    CBaseModelInfo *pModel;
    bool bDamage;

    GetNameAndDamage(GetFrameNodeName(pFrame), objName, bDamage);
    pModel = CModelInfo::GetModelInfo(objName, &index);
    if (pModel)
    {
        CAtomicModelInfo *pAtomicModel = pModel->AsAtomicModelInfoPtr();
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);
        if (bDamage)
        {
            CDamageAtomicModelInfo *pDamageModel = pAtomicModel->AsDamageAtomicModelInfoPtr();
            pDamageModel->SetDamagedAtomic(pAtomic);
        }
        else
            pAtomicModel->SetAtomic(pAtomic);

        RpGeometry *pGeom;  // unused: the DWARF declares it here, with no location

        RpClumpRemoveAtomic(pClump, pAtomic);
        pNewFrame = RwFrameCreate();
        RpAtomicSetFrame(pAtomic, pNewFrame);
        CVisibilityPlugins::SetModelInfoIndex(pAtomic, index);
    }
    return pAtomic;
}

void CFileLoader::LoadAtomicFile(const char *pFilename)
{
    RwStream *pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);
    RpClump *pClump;

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        pClump = RpClumpStreamRead(pStream);
        if (pClump)
        {
            RpClumpForAllAtomics(pClump, FindRelatedModelInfoCB, pClump);
            RpClumpDestroy(pClump);
        }
    }
    RwStreamClose(pStream, NULL);
}

void CFileLoader::LoadClumpFile(const char *pFilename)
{
    RwStream *pStream;
    RpClump *pClump;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);
    while (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        pClump = RpClumpStreamRead(pStream);
        if (pClump)
        {
            RwFrame *pFrame = RpClumpGetFrame(pClump);
            CClumpModelInfo *pModel = (CClumpModelInfo *)CModelInfo::GetModelInfo(GetFrameNodeName(pFrame), NULL);
            if (pModel)
                pModel->SetClump(pClump);
            else
                RpClumpDestroy(pClump);
        }
    }
    RwStreamClose(pStream, NULL);
}

void CFileLoader::LoadObjectTypes(const char *pFilename)
{
    enum IDELoadingStatus
    {
        LOADING_NOTHING,
        LOADING_OBJECTS,
        LOADING_MLO,
        LOADING_TIMEOBJS,
        LOADING_WEAPONS,
        LOADING_CLUMP,
        LOADING_ANIMATED_CLUMP,
        LOADING_VEHICLES,
        LOADING_PEDS,
        LOADING_PATHS,
        LOADING_2DEFFECTS,
        LOADING_TXDPARENTS,
    };

    char *pLine;
    int32 lineNum = 0;
    IDELoadingStatus status = LOADING_NOTHING;
    int32 currentMlo = 0;
    int32 pathNode = -1, pathId;
    int32 pathType;
    enum PathTypeEnum
    {
        LOADING_PED_PATH,
        LOADING_CAR_PATH,
        LOADING_WATER_PATH,
    };
    int32 maxIndex = -1;
    int32 minIndex = 0x7ffffff;
    int32 index;

    u_native id = CFileMgr::OpenFile(pFilename, "rb");
#ifdef SAMP_BUILD
    if (!id)
        printf("[GTASA] ERROR: CFileLoader::LoadObjectTypes failed to open '%s'\n", pFilename ? pFilename : "(null)");
#endif

    char strFilename[255];
    strcpy(strFilename, pFilename);

    while ((pLine = LoadLine(id)) != NULL)
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        if (status == LOADING_NOTHING)
        {
            if (pLine[0] == 'o' && pLine[1] == 'b' && pLine[2] == 'j' && pLine[3] == 's')
                status = LOADING_OBJECTS;
            else if (pLine[0] == 't' && pLine[1] == 'o' && pLine[2] == 'b' && pLine[3] == 'j')
                status = LOADING_TIMEOBJS;
            else if (pLine[0] == 'w' && pLine[1] == 'e' && pLine[2] == 'a' && pLine[3] == 'p')
                status = LOADING_WEAPONS;
            else if (pLine[0] == 'h' && pLine[1] == 'i' && pLine[2] == 'e' && pLine[3] == 'r')
                status = LOADING_CLUMP;
            else if (pLine[0] == 'a' && pLine[1] == 'n' && pLine[2] == 'i' && pLine[3] == 'm')
                status = LOADING_ANIMATED_CLUMP;
            else if (pLine[0] == 'c' && pLine[1] == 'a' && pLine[2] == 'r' && pLine[3] == 's')
                status = LOADING_VEHICLES;
            else if (pLine[0] == 'p' && pLine[1] == 'e' && pLine[2] == 'd' && pLine[3] == 's')
                status = LOADING_PEDS;
            else if (pLine[0] == 'p' && pLine[1] == 'a' && pLine[2] == 't' && pLine[3] == 'h')
                status = LOADING_PATHS;
            else if (pLine[0] == '2' && pLine[1] == 'd' && pLine[2] == 'f' && pLine[3] == 'x')
                status = LOADING_2DEFFECTS;
            else if (pLine[0] == 't' && pLine[1] == 'x' && pLine[2] == 'd' && pLine[3] == 'p')
                status = LOADING_TXDPARENTS;
        }
        else if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
        {
            status = LOADING_NOTHING;
        }
        else
        {
            // index, minIndex and maxIndex: the DWARF has them as constants (-1, 0x7ffffff, -1, index's first
            // value late in the loop), and the model loaders' calls sit after `index = ` (column 14). The
            // tracking is dead code (nothing reads maxIndex or minIndex), so its exact shape is a reconstruction;
            // without it the "end" test isn't if-converted as in the original.
            index = -1;
            switch (status)
            {
            case LOADING_OBJECTS:
                index = LoadObject(pLine);
                break;
            case LOADING_TIMEOBJS:
                index = LoadTimeObject(pLine);
                break;
            case LOADING_WEAPONS:
                index = LoadWeaponObject(pLine);
                break;
            case LOADING_CLUMP:
                index = LoadClumpObject(pLine);
                break;
            case LOADING_ANIMATED_CLUMP:
                index = LoadAnimatedClumpObject(pLine);
                break;
            case LOADING_VEHICLES:
                index = LoadVehicleObject(pLine);
                break;
            case LOADING_PEDS:
                index = LoadPedObject(pLine);
                break;
            case LOADING_PATHS:
                if (pathNode == -1)
                {
                    pathId = LoadPathHeader(pLine, pathType);
                    pathNode = 0;
                }
                else
                {
                    if (pathType == LOADING_PED_PATH)
                        LoadPedPathNode(pLine, pathId, pathNode);
                    else if (pathType == LOADING_CAR_PATH)
                        LoadCarPathNode(pLine, pathId, pathNode, false);
                    else if (pathType == LOADING_WATER_PATH)
                        LoadCarPathNode(pLine, pathId, pathNode, true);
                    pathNode++;
                    // a path is its header line and 12 node lines
                    if (pathNode == PATH_NODE_LINES)
                        pathNode = -1;
                }
                break;
            case LOADING_2DEFFECTS:
                Load2dEffect(pLine);
                break;
            case LOADING_TXDPARENTS:
                LoadTXDParent(pLine);
                break;
            }
            if (index > maxIndex)
                maxIndex = index;
            if (index < minIndex)
                minIndex = index;
        }
    }

    CFileMgr::CloseFile(id);
}

void CFileLoader::ReloadObjectTypes(const char *pFilename)
{
}

void CFileLoader::ReloadPaths(const char *pFilename)
{
    enum IDELoadingStatus
    {
        LOADING_NOTHING,
        LOADING_PATHS,
    };

    char *pLine;
    int32 lineNum = 0;
    IDELoadingStatus status = LOADING_NOTHING;
    int32 currentMlo = 0;
    int32 pathNode = -1, pathId;
    int32 pathType;
    enum PathTypeEnum
    {
        LOADING_PED_PATH,
        LOADING_CAR_PATH,
        LOADING_WATER_PATH,
    };

    u_native id = CFileMgr::OpenFile(pFilename, "r");

    while ((pLine = LoadLine(id)) != NULL)
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        if (status == LOADING_NOTHING)
        {
            if (*pLine == 'p' && *(pLine + 1) == 'a' && *(pLine + 2) == 't' && *(pLine + 3) == 'h')
            {
                status = LOADING_PATHS;
                ThePaths.AllocatePathFindInfoMem();
            }
        }
        else
        {
            if (*pLine == 'e' && *(pLine + 1) == 'n' && *(pLine + 2) == 'd')
            {
                status = LOADING_NOTHING;
            }
            else
            {
                switch (status)
                {
                case LOADING_PATHS:
                    if (pathNode == -1)
                    {
                        pathId = LoadPathHeader(pLine, pathType);
                        pathNode = 0;
                    }
                    else
                    {
                        if (pathType == LOADING_PED_PATH)
                            LoadPedPathNode(pLine, pathId, pathNode);
                        else if (pathType == LOADING_CAR_PATH)
                            LoadCarPathNode(pLine, pathId, pathNode, false);
                        else if (pathType == LOADING_WATER_PATH)
                            LoadCarPathNode(pLine, pathId, pathNode, true);
                        pathNode++;
                        if (pathNode == PATH_NODE_LINES)
                            pathNode = -1;
                    }
                    break;
                }
            }
            // A dead count (the DWARF has lineNum as a constant 0 and no code on the lines after the loop's last
            // statement): InstCombine deletes it, but until then its phi changes the CFG passes' decisions, and with
            // it the "end" test's block placement, the '\0'/'#' test's if-conversion and the phi order match. Its
            // place is a reconstruction: at the end of the case (before `break`) matches too, after the switch or
            // at the end of the loop body doesn't.
            lineNum++;
        }
    }

    CFileMgr::CloseFile(id);
}

void SetBaseModelInfoFlags(CBaseModelInfo *pModelInfo, uint32 flags)
{
    pModelInfo->SetDrawLast(flags & 0xc);  // 4 draws last; 8, additive, draws last too
    pModelInfo->SetDrawAdditive(flags & 8);
    pModelInfo->SetDontWriteZBuffer(flags & 0x40);
    pModelInfo->SetDontCastShadowsOn(flags & 0x80);
    pModelInfo->SetIsBackFaceCulled(!(flags & 0x200000));
}

void SetAtomicModelInfoFlags(CAtomicModelInfo *pModelInfo, uint32 flags)
{
    SetBaseModelInfoFlags(pModelInfo, flags);
    pModelInfo->SetWetRoadReflection(flags & 1);
    pModelInfo->SetIsCodeGlass(flags & 0x200);
    pModelInfo->SetIsArtistGlass(flags & 0x400);
    pModelInfo->SetIsGarageDoor(flags & 0x800);
    pModelInfo->SetIsTree(flags & 0x2000);
    pModelInfo->SetIsPalmTree(flags & 0x4000);
    pModelInfo->SetDontCollideWithFlyer(flags & 0x8000);
    pModelInfo->SetIsTag(flags & 0x100000);
    pModelInfo->SetDoesNotProvideCover(flags & 0x400000);
    pModelInfo->SetIsDisplayInWetOnly(flags & 0x80000);
}

void SetClumpModelInfoFlags(CClumpModelInfo *pModelInfo, uint32 flags)
{
    SetBaseModelInfoFlags(pModelInfo, flags);
    pModelInfo->SetIsDoor(flags & 0x20);
}

int32 CFileLoader::LoadObject(const char *pLine)
{
    int32 modelIndex;
    char name[21];
    char txdName[21];
    float lodDist;
    uint32 flags;

    if (sscanf(pLine, "%d %s %s %f %d", &modelIndex, name, txdName, &lodDist, &flags) != 5 ||
        lodDist < MIN_LOD_DISTANCE)
    {
        int32 numberLod;
        float lodDists[2];

        if (sscanf(pLine, "%d %s %s %d", &modelIndex, name, txdName, &numberLod) != 4)
            return -1;

        switch (numberLod)
        {
        case 1:
            sscanf(pLine, "%d %s %s %d %f %d", &modelIndex, name, txdName, &numberLod, &lodDist, &flags);
            break;
        case 2:
            sscanf(pLine, "%d %s %s %d %f %f %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0],
                   &flags);
            break;
        case 3:
            sscanf(pLine, "%d %s %s %d %f %f %f %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0],
                   &lodDists[1], &flags);
            break;
        }
    }

    CAtomicModelInfo *pModelInfo;
    if (flags & 0x1000)  // a damageable object: a second atomic for its damaged state
        pModelInfo = CModelInfo::AddDamageAtomicModel(modelIndex);
    else
        pModelInfo = CModelInfo::AddAtomicModel(modelIndex);

    pModelInfo->SetLodDistance(lodDist);
    pModelInfo->SetModelName(name);
    pModelInfo->SetTexDictionary(txdName, CStreaming::GetModelCDName(modelIndex));
    SetAtomicModelInfoFlags(pModelInfo, flags);

    return modelIndex;
}

int32 CFileLoader::LoadTimeObject(const char *pLine)
{
    int32 modelIndex;
    char name[21];
    char txdName[21];
    float lodDist;
    uint32 flags;
    int32 timeOn, timeOff;

    if (sscanf(pLine, "%d %s %s %f %d %d %d", &modelIndex, name, txdName, &lodDist, &flags, &timeOn, &timeOff) != 7 ||
        lodDist < MIN_LOD_DISTANCE)
    {
        int32 numberLod;
        float lodDists[2];

        if (sscanf(pLine, "%d %s %s %d", &modelIndex, name, txdName, &numberLod) != 4)
            return -1;

        switch (numberLod)
        {
        case 1:
            sscanf(pLine, "%d %s %s %d %f %d %d %d", &modelIndex, name, txdName, &numberLod, &lodDist, &flags, &timeOn,
                   &timeOff);
            break;
        case 2:
            sscanf(pLine, "%d %s %s %d %f %f %d %d %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0],
                   &flags, &timeOn, &timeOff);
            break;
        case 3:
            sscanf(pLine, "%d %s %s %d %f %f %f %d %d %d", &modelIndex, name, txdName, &numberLod, &lodDist,
                   &lodDists[0], &lodDists[1], &flags, &timeOn, &timeOff);
            break;
        }
    }

    CAtomicModelInfo *pModelInfo = CModelInfo::AddTimeModel(modelIndex);
    CTimeInfo *pTimeInfo = pModelInfo->GetTimeInfo();

    pModelInfo->SetLodDistance(lodDist);
    pModelInfo->SetModelName(name);
    pModelInfo->SetTexDictionary(txdName, CStreaming::GetModelCDName(modelIndex));

    pTimeInfo->SetTimes(timeOn, timeOff);

    SetAtomicModelInfoFlags(pModelInfo, flags);

    CTimeInfo *pOtherTimeInfo = pTimeInfo->FindOtherTimeModel(name);
    if (pOtherTimeInfo)
        pOtherTimeInfo->SetOtherTimeModel(modelIndex);

    return modelIndex;
}

int32 CFileLoader::LoadWeaponObject(const char *pLine)
{
    volatile int32 index;  // volatile in the DWARF too (each use reloads it from the stack)
    char name[21];
    char txdName[21];
    char animFileName[16];
    int32 numLods;
    float lodDist;

    sscanf(pLine, "%d %s %s %s %d %f", (int32 *)&index, name, txdName, animFileName, &numLods, &lodDist);

    CWeaponModelInfo *pModelInfo = CModelInfo::AddWeaponModel(index);
    pModelInfo->SetModelName(name);
    pModelInfo->SetLodDistance(lodDist);
    pModelInfo->SetTexDictionary(txdName, CStreaming::GetModelCDName(index));
    pModelInfo->SetAnimFile(animFileName);
    pModelInfo->SetColModel(&CTempColModels::ms_colModelWeapon, false);

    return index;
}

int32 CFileLoader::LoadClumpObject(const char *pLine)
{
    int32 id = -1;
    char name[24];
    char txdname[24];
    char animFileName[16];
    CClumpModelInfo *pModel;
    float lodDistance = 2000.0f;  // DWARF: 2000.0f, unused

    if (sscanf(pLine, "%d %s %s", &id, name, txdname) == 3)
    {
        pModel = CModelInfo::AddClumpModel(id);
        pModel->SetModelName(name);
        pModel->SetTexDictionary(txdname, CStreaming::GetModelCDName(id));
        pModel->SetColModel(&CTempColModels::ms_colModelBBox, false);
        return id;
    }

    return -1;
}

int32 CFileLoader::LoadAnimatedClumpObject(const char *pLine)
{
    int32 id = -1;
    char name[24];
    char txdname[24];
    char animFileName[16] = "null";
    CClumpModelInfo *pModel;
    float lodDistance = 2000.0f;
    int flags;

    if (sscanf(pLine, "%d %s %s %s %f %d", &id, name, txdname, animFileName, &lodDistance, &flags) == 6)
    {
        pModel = CModelInfo::AddClumpModel(id);
        pModel->SetModelName(name);
        pModel->SetTexDictionary(txdname, CStreaming::GetModelCDName(id));
        pModel->SetLodDistance(lodDistance);
        pModel->SetAnimFile(animFileName);

        SetClumpModelInfoFlags(pModel, flags);

        if (strcmp(animFileName, "null"))
            pModel->SetIsAnimated(true);
        return id;
    }

    return -1;
}

int32 CFileLoader::LoadVehicleObject(const char *pLine)
{
    int32 vehicleId = -1;
    char name[24];
    char txdName[24];
    char typeString[8];
    char handlingString[16];
    char animFileName[16];
    char gameName[32];
    CVehicleModelInfo *pModel;
    int32 wheelId = 0;
    float wheelScale = 1.0f, wheelScaleRear = 1.0f;
    int32 wheelClass = -1;
    int32 handlingId;
    char rating[16];
    int32 freq;
    char *pChar;
    int32 flags;
    uint32 rules;
    int32 vehicleTxdSlot = CTxdStore::FindTxdSlot("vehicle");

    if (vehicleTxdSlot == -1)
        vehicleTxdSlot = CTxdStore::AddTxdSlot("vehicle", "txd", true);

    sscanf(pLine, "%d %s %s %s %s %s %s %s %d %d %x %d %f %f %d", &vehicleId, name, txdName, typeString, handlingString,
           gameName, animFileName, rating, &freq, &flags, &rules, &wheelId, &wheelScale, &wheelScaleRear, &wheelClass);

    pModel = CModelInfo::AddVehicleModel(vehicleId);
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdName, CStreaming::GetModelCDName(vehicleId));
    CTxdStore::SetParentTxdSlot(pModel->GetTexDictionary(), vehicleTxdSlot);
    pModel->SetAnimFile(animFileName);

    // underscores in the game name become spaces; the pointer moves before the test, so the first character is never
    // checked (harmless with the game's names)
    pChar = gameName;
    while (*pChar++)
    {
        if (*pChar == '_')
            *pChar = ' ';
    }
    pModel->SetGameName(gameName);
    pModel->SetFlags(flags);
    pModel->SetComponentRulesMask(rules);

    if (!strcmp(typeString, "car"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_CAR);
    }
    else if (!strcmp(typeString, "mtruck"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_MONSTERTRUCK);
    }
    else if (!strcmp(typeString, "quad"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_QUADBIKE);
    }
    else if (!strcmp(typeString, "heli"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_HELI);
    }
    else if (!strcmp(typeString, "plane"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_PLANE);
    }
    else if (!strcmp(typeString, "boat"))
    {
        pModel->SetVehicleClass(VEHICLE_TYPE_BOAT);
    }
    else if (!strcmp(typeString, "train"))
    {
        pModel->SetVehicleClass(VEHICLE_TYPE_TRAIN);
    }
    else if (!strcmp(typeString, "f_heli"))
    {
        pModel->SetVehicleClass(VEHICLE_TYPE_HELI);
    }
    else if (!strcmp(typeString, "f_plane"))
    {
        pModel->SetWheels(wheelId, 1.0f, 1.0f);
        pModel->SetVehicleClass(VEHICLE_TYPE_FAKE_PLANE);
    }
    else if (!strcmp(typeString, "bike"))
    {
        pModel->SetBikeVars(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_BIKE);
    }
    else if (!strcmp(typeString, "bmx"))
    {
        pModel->SetBikeVars(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_BMX);
    }
    else if (!strcmp(typeString, "trailer"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_TRAILER);
    }

    handlingId = mod_HandlingManager.GetHandlingId(handlingString);

    pModel->SetHandlingId(handlingId);
    pModel->SetWheelUpgradeClass(wheelClass);

    if (!strcmp(rating, "normal"))
        pModel->SetVehicleList(0);
    else if (!strcmp(rating, "poorfamily"))
        pModel->SetVehicleList(1);
    else if (!strcmp(rating, "richfamily"))
        pModel->SetVehicleList(2);
    else if (!strcmp(rating, "executive"))
        pModel->SetVehicleList(3);
    else if (!strcmp(rating, "worker"))
        pModel->SetVehicleList(4);
    else if (!strcmp(rating, "big"))
        pModel->SetVehicleList(5);
    else if (!strcmp(rating, "taxi"))
        pModel->SetVehicleList(6);
    else if (!strcmp(rating, "moped"))
        pModel->SetVehicleList(7);
    else if (!strcmp(rating, "motorbike"))
        pModel->SetVehicleList(8);
    else if (!strcmp(rating, "leisureboat"))
        pModel->SetVehicleList(9);
    else if (!strcmp(rating, "workerboat"))
        pModel->SetVehicleList(10);
    else if (!strcmp(rating, "bicycle"))
        pModel->SetVehicleList(11);
    else if (!strcmp(rating, "ignore"))
    {
        pModel->SetVehicleList(-1);
        return vehicleId;
    }

    pModel->SetVehicleFreq(freq);

    return vehicleId;
}

int32 CFileLoader::LoadPedObject(const char *pLine)
{
    int32 id = -1;
    char name[24];
    char txdname[24];
    char animtype[24];
    char animFileName[16];
    char pedtype[24];
    char pedstats[24];
    CPedModelInfo *pModel;
    AssocGroupId animGrp = (AssocGroupId)CAnimManager::GetNumAnimAssocDefinitions();
    uint32 bDrivesCars, Flags;
    int32 radio1, radio2;
    char audioPedType[20];
    Int16 audioPedTypeNum;
    char firstVoice[60];
    char lastVoice[60];

    sscanf(pLine, "%d %s %s %s %s %s %x %x %s %d %d %s %s %s", &id, name, txdname, pedtype, pedstats, animtype,
           &bDrivesCars, &Flags, animFileName, &radio1, &radio2, audioPedType, firstVoice, lastVoice);

    pModel = CModelInfo::AddPedModel(id);
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdname, CStreaming::GetModelCDName(id));
    pModel->SetAnimFile(animFileName);
    pModel->SetColModel(&CTempColModels::ms_colModelPed1, false);

    pModel->SetDefaultPedType(CPedType::FindPedType(pedtype));
    pModel->SetDefaultPedStats(CPedStats::GetPedStatType(pedstats));

    for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
    {
        if (!strcmp(animtype, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
        {
            animGrp = (AssocGroupId)i;
            break;
        }
    }

    pModel->SetMotionAnimGroup(animGrp);
    pModel->SetCanDriveCars(bDrivesCars);
    pModel->SetFlags(Flags);
    pModel->SetRadioStations(radio1 + 1, radio2 + 1);
    pModel->SetRace(CPopulation::FindPedRaceFromName(name));

    audioPedTypeNum = CAEPedSpeechAudioEntity::GetAudioPedType(audioPedType);
    pModel->SetAudioPedType(audioPedTypeNum);
    pModel->SetFirstVoice(CAEPedSpeechAudioEntity::GetVoice(firstVoice, audioPedTypeNum));
    pModel->SetLastVoice(CAEPedSpeechAudioEntity::GetVoice(lastVoice, audioPedTypeNum));
    pModel->SetNextVoice(pModel->GetFirstVoice());

    return id;
}

int32 CFileLoader::LoadPathHeader(const char *pLine, int32 &type)
{
    char *PathName[21];  // the DWARF's type: an array of pointers, used as the name's (large enough) buffer
    int32 nPathIndex;

    sscanf(pLine, "%d %d %s", &type, &nPathIndex, PathName);
    return nPathIndex;
}

void CFileLoader::LoadPedPathNode(const char *pLine, int32 pathId, int32 nodeId)
{
    int32 type, linkedTo, linkType, lanesIn, lanesOut, speed, flags, special;
    float x, y, z, width, density;
    int32 numArgs;

    density = 1.0f;
    special = 0;

    numArgs = sscanf(pLine, "%d %d %d %f %f %f %f %d %d %d %d %f %d", &type, &linkedTo, &linkType, &x, &y, &z, &width,
                     &lanesIn, &lanesOut, &speed, &flags, &density, &special);

    if (pathId == -1)
        ThePaths.StoreDetachedNodeInfoPed(nodeId, type, linkedTo, (int32)x, (int32)y, (int32)z, width, linkType,
                                          flags & 1, flags & 4, density * 15.0f, flags & 0x800, special, false);
    else
        ThePaths.StoreNodeInfoPed(pathId, nodeId, type, linkedTo, x, y, z, width, linkType, density * 15.0f, special,
                                  0);
}

void CFileLoader::LoadCarPathNode(const char *pLine, int32 pathId, int32 nodeId, bool bOnWater)
{
    int32 type, linkedTo, linkType, lanesIn, lanesOut, speed, flags, special;
    float x, y, z, islandWidth, density;
    int32 numArgs;

    density = 1.0f;
    special = 0;

    numArgs = sscanf(pLine, "%d %d %d %f %f %f %f %d %d %d %d %f %d", &type, &linkedTo, &linkType, &x, &y, &z,
                     &islandWidth, &lanesIn, &lanesOut, &speed, &flags, &density, &special);

    if (pathId == -1)
        ThePaths.StoreDetachedNodeInfoCar(nodeId, type, linkedTo, (int32)x, (int32)y, (int32)z, islandWidth, lanesIn,
                                          lanesOut, flags & 1, flags & 4, speed, flags & 2, bOnWater, density * 15.0f,
                                          false, special);
    else
        ThePaths.StoreNodeInfoCar(pathId, nodeId, type, linkedTo, x, y, z, islandWidth, lanesIn, lanesOut, flags & 1,
                                  flags & 4, speed, flags & 2, bOnWater, density * 15.0f, special);
}

void CFileLoader::LoadTXDParent(const char *pLine)
{
    char txdName[32];
    char txdParentName[32];

    sscanf(pLine, "%s %s", txdName, txdParentName);

    int32 txdSlot = CTxdStore::FindTxdSlot(txdName);
    if (txdSlot == -1)
        txdSlot = CTxdStore::AddTxdSlot(txdName, "cutscene", false);

    int32 txdParentSlot = CTxdStore::FindTxdSlot(txdParentName);
    if (txdParentSlot == -1)
        txdParentSlot = CTxdStore::AddTxdSlot(txdParentName, "gta3", false);

    CTxdStore::SetParentTxdSlot(txdSlot, txdParentSlot);
}

void CFileLoader::Load2dEffect(const char *pLine)
{
    int32 id;
    int32 type;
    float x, y, z;

    sscanf(pLine, "%d %f %f %f %d", &id, &x, &y, &z, &type);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"), NULL);

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(id);

    C2dEffect *pEffect = CModelInfo::Get2dEffectStore().GetNextItem();

    pModelInfo->Add2dEffect(pEffect);
    pEffect->m_posn.x = x;
    pEffect->m_posn.y = y;
    pEffect->m_posn.z = z;
    pEffect->m_type = type;

    switch (type)
    {
    case ET_ROADSIGN:
    {
        float rsWidth, rsHeight, rsRotX, rsRotY, rsRotZ;
        uint32 flags32;
        char text1[33] = " ";
        char text2[33] = " ";
        char text3[33] = " ";
        char text4[33] = " ";

        sscanf(pLine, "%d %f %f %f %d %f %f %f %f %f %d %s %s %s %s", &id, &x, &y, &z, &type, &rsWidth, &rsHeight,
               &rsRotX, &rsRotY, &rsRotZ, &flags32, text1, text2, text3, text4);

        pEffect->attr.rs.width = rsWidth;
        pEffect->attr.rs.height = rsHeight;
        pEffect->attr.rs.rotX = rsRotX;
        pEffect->attr.rs.rotY = rsRotY;
        pEffect->attr.rs.rotZ = rsRotZ;
        pEffect->attr.rs.flags = flags32;

        // the sign's four lines, 16 characters each, in one table
        char *textTabPtr = (char *)CMemoryMgr::Malloc(64);
        pEffect->attr.rs.textTabPtr = textTabPtr;
        char *dstText1 = textTabPtr;
        char *dstText2 = textTabPtr + 16;
        char *dstText3 = textTabPtr + 32;
        char *dstText4 = textTabPtr + 48;
        memcpy(dstText1, text1, 16);
        memcpy(dstText2, text2, 16);
        memcpy(dstText3, text3, 16);
        memcpy(dstText4, text4, 16);

        pEffect->attr.rs.m_rsAtomic = NULL;
        break;
    }
    case ET_LIGHT:
    {
        char coronaName[32];
        char shadowName[32];
        char *pName;
        int32 shadowAlpha, flashiness, reflectionType, lensFlareType, flags;
        int32 colR, colG, colB, colA, shadowDepth, lightDirX, lightDirY, lightDirZ;

        sscanf(pLine, "%d %f %f %f %d %d %d %d %d", &id, &x, &y, &z, &type, &colR, &colG, &colB, &colA);

        while (*pLine++ != '"')
            ;
        pName = coronaName;
        while (*pLine != '"')
            *pName++ = *pLine++;
        *pName = '\0';
        pLine++;
        while (*pLine++ != '"')
            ;
        pName = shadowName;
        while (*pLine != '"')
            *pName++ = *pLine++;
        *pName = '\0';
        pLine++;

        sscanf(pLine, "%f %f %f %f %d %d %d %d %d %d %d %d %d", &pEffect->attr.l.m_lodDistance, &pEffect->attr.l.m_size,
               &pEffect->attr.l.m_coronaSize, &pEffect->attr.l.m_shadowSize, &shadowAlpha, &flashiness, &reflectionType,
               &lensFlareType, &flags, &shadowDepth, &lightDirX, &lightDirY, &lightDirZ);

        pEffect->attr.l.m_colour.red = colR;
        pEffect->attr.l.m_colour.green = colG;
        pEffect->attr.l.m_colour.blue = colB;
        pEffect->attr.l.m_colour.alpha = colA;
        pEffect->attr.l.m_shadowAlpha = shadowAlpha;
        pEffect->attr.l.m_flashiness = flashiness;
        pEffect->attr.l.m_reflectionType = reflectionType;
        pEffect->attr.l.m_lensFlareType = lensFlareType;
        pEffect->attr.l.m_flags = flags;
        pEffect->attr.l.m_shadowDepth = shadowDepth;
        pEffect->attr.l.m_lightDirX = lightDirX;
        pEffect->attr.l.m_lightDirY = lightDirY;
        pEffect->attr.l.m_lightDirZ = lightDirZ;

        pEffect->attr.l.m_pCoronaTex = RwTextureRead(coronaName, NULL);
        pEffect->attr.l.m_pShadowTex = RwTextureRead(shadowName, NULL);

        if (flags & 4)
            pEffect->attr.l.m_flags &= ~2;
        break;
    }
    case ET_PARTICLE:
        sscanf(pLine, "%d %f %f %f %d %s", &id, &x, &y, &z, &type, pEffect->attr.p.m_name);
        break;
    case ET_PEDQUEUE:
    {
        int32 lookatType;
        int32 interest, lookAt;
        char scriptName[128];

        sscanf(pLine, "%d %f %f %f %d %d %f %f %f %f %f %f %f %f %f %d %d %s", &id, &x, &y, &z, &type, &lookatType,
               &pEffect->attr.q.m_queueDir.x, &pEffect->attr.q.m_queueDir.y, &pEffect->attr.q.m_queueDir.z,
               &pEffect->attr.q.m_useDir.x, &pEffect->attr.q.m_useDir.y, &pEffect->attr.q.m_useDir.z,
               &pEffect->attr.q.m_forwardDir.x, &pEffect->attr.q.m_forwardDir.y, &pEffect->attr.q.m_forwardDir.z,
               &interest, &lookAt, scriptName);

        pEffect->attr.q.m_type = lookatType;

        strcpy(pEffect->attr.q.m_scriptName, scriptName);
        pEffect->attr.q.m_interest = interest;
        pEffect->attr.q.m_lookAt = lookAt;
        break;
    }
    case ET_INTERIOR:
    {
        float width, depth, height;
        int32 seed, door;
        int32 group = -1;
        int32 status = 50;
        int32 lDoorStart = -1;
        int32 lDoorEnd = -1;
        int32 tDoorStart = -1;
        int32 tDoorEnd = -1;
        int32 rDoorStart = -1;
        int32 rDoorEnd = -1;
        int32 lWindowStart = -1;
        int32 lWindowEnd = -1;
        int32 tWindowStart = -1;
        int32 tWindowEnd = -1;
        int32 rWindowStart = -1;
        int32 rWindowEnd = -1;
        int32 m_type = 0;

        int32 noGoLeft[3] = {-1, -1, -1};
        int32 noGoBottom[3] = {-1, -1, -1};
        int32 noGoWidth[3] = {-1, -1, -1};
        int32 noGoDepth[3] = {-1, -1, -1};

        sscanf(
            pLine,
            "%d %f %f %f %d %d %f %f %f %f %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d  %d %d %d %d  %d %d %d %d "
            " %d %d %d %d",
            &id, &x, &y, &z, &type, &m_type, &width, &depth, &height, &pEffect->attr.i.m_rot, &door, &seed, &group,
            &status, &lDoorStart, &lDoorEnd, &tDoorStart, &tDoorEnd, &rDoorStart, &rDoorEnd, &lWindowStart, &lWindowEnd,
            &tWindowStart, &tWindowEnd, &rWindowStart, &rWindowEnd, &noGoLeft[0], &noGoBottom[0], &noGoWidth[0],
            &noGoDepth[0], &noGoLeft[1], &noGoBottom[1], &noGoWidth[1], &noGoDepth[1], &noGoLeft[2], &noGoBottom[2],
            &noGoWidth[2], &noGoDepth[2]);

        pEffect->attr.i.m_type = m_type;
        pEffect->attr.i.m_width = width;
        pEffect->attr.i.m_depth = depth;
        pEffect->attr.i.m_height = height;
        pEffect->attr.i.m_door = door;
        pEffect->attr.i.m_seed = seed;

        pEffect->attr.i.m_group = group;
        pEffect->attr.i.m_status = status;
        pEffect->attr.i.m_lDoorStart = lDoorStart;
        pEffect->attr.i.m_lDoorEnd = lDoorEnd;
        pEffect->attr.i.m_tDoorStart = tDoorStart;
        pEffect->attr.i.m_tDoorEnd = tDoorEnd;
        pEffect->attr.i.m_rDoorStart = rDoorStart;
        pEffect->attr.i.m_rDoorEnd = rDoorEnd;
        pEffect->attr.i.m_lWindowStart = lWindowStart;
        pEffect->attr.i.m_lWindowEnd = lWindowEnd;
        pEffect->attr.i.m_tWindowStart = tWindowStart;
        pEffect->attr.i.m_tWindowEnd = tWindowEnd;
        pEffect->attr.i.m_rWindowStart = rWindowStart;
        pEffect->attr.i.m_rWindowEnd = rWindowEnd;

        pEffect->attr.i.m_noGoLeft[0] = noGoLeft[0];
        pEffect->attr.i.m_noGoBottom[0] = noGoBottom[0];
        pEffect->attr.i.m_noGoWidth[0] = noGoWidth[0];
        pEffect->attr.i.m_noGoDepth[0] = noGoDepth[0];

        pEffect->attr.i.m_noGoLeft[1] = noGoLeft[1];
        pEffect->attr.i.m_noGoBottom[1] = noGoBottom[1];
        pEffect->attr.i.m_noGoWidth[1] = noGoWidth[1];
        pEffect->attr.i.m_noGoDepth[1] = noGoDepth[1];

        pEffect->attr.i.m_noGoLeft[2] = noGoLeft[2];
        pEffect->attr.i.m_noGoBottom[2] = noGoBottom[2];
        pEffect->attr.i.m_noGoWidth[2] = noGoWidth[2];
        pEffect->attr.i.m_noGoDepth[2] = noGoDepth[2];
        break;
    }
    case ET_ENTRYEXIT:
    {
        int32 areacode;
        int32 flags;
        int32 extracol;
        char name[16];

        sscanf(pLine, "%d %f %f %f %d %f %f %f %f %f %f %f %d %d %s %d", &id, &x, &y, &z, &type, &pEffect->attr.e.prot,
               &pEffect->attr.e.wx, &pEffect->attr.e.wy, &pEffect->attr.e.spawnx, &pEffect->attr.e.spawny,
               &pEffect->attr.e.spawnz, &pEffect->attr.e.spawnrot, &areacode, &flags, name, &extracol);

        pEffect->attr.e.areacode = areacode;
        pEffect->attr.e.flags = flags;
        pEffect->attr.e.extracol = extracol;
        strncpy(pEffect->attr.e.cTitle, name, 8);
        break;
    }
    // An empty label here (2 or ET_SUNGLARE, both go to the end in the jump table; which one is unconfirmed): SimplifyCFG
    // drops it and moves the last case (escalator) into its slot, which gives the original's literal pool order.
    case ET_SUNGLARE:
        break;
    case ET_TRIGGERPOINT:
        Int32 ArgIndex;
        sscanf(pLine, "%d %f %f %f %d %d", &id, &x, &y, &z, &type, &ArgIndex);
        pEffect->attr.t.Index = ArgIndex;
        break;
    case ET_COVERPOINT:
        Int32 Usage;
        float DirX, DirY;
        sscanf(pLine, "%d %f %f %f %d %f %f %d", &id, &x, &y, &z, &type, &DirX, &DirY, &Usage);
        pEffect->attr.c.DirOfCoverX = DirX;
        pEffect->attr.c.DirOfCoverY = DirY;
        pEffect->attr.c.Usage = Usage;
        break;
    case ET_ESCALATOR:
        float Crs1X, Crs1Y, Crs1Z, Crs2X, Crs2Y, Crs2Z, Crs3X, Crs3Y, Crs3Z;
        Int32 GoingUp;
        sscanf(pLine, "%d %f %f %f %d %f %f %f %f %f %f %f %f %f %d", &id, &x, &y, &z, &type, &Crs1X, &Crs1Y, &Crs1Z,
               &Crs2X, &Crs2Y, &Crs2Z, &Crs3X, &Crs3Y, &Crs3Z, &GoingUp);
        pEffect->attr.es.Coors1X = Crs1X;
        pEffect->attr.es.Coors1Y = Crs1Y;
        pEffect->attr.es.Coors1Z = Crs1Z;
        pEffect->attr.es.Coors2X = Crs2X;
        pEffect->attr.es.Coors2Y = Crs2Y;
        pEffect->attr.es.Coors2Z = Crs2Z;
        pEffect->attr.es.Coors3X = Crs3X;
        pEffect->attr.es.Coors3Y = Crs3Y;
        pEffect->attr.es.Coors3Z = Crs3Z;
        pEffect->attr.es.bGoingUp = GoingUp != 0;
        break;
    // A label after the escalator case: without it the case's locals aren't bypassed by any jump, get lifetime
    // markers and share stack slots with other cases' (a frame 0x28 bytes smaller than the original's).
    default:
        break;
    }

    CTxdStore::PopCurrentTxd();
}

static int32 gNumLoadedBuildings;
static CEntity *gpLoadedBuildings[4096];

// The LoadLine call's column 18, one more than ReloadPaths' 17, is only a space: `while ((` against `while((`.
void CFileLoader::LoadScene(const char *pFilename)
{
    enum IPLLoadingStatus
    {
        LOADING_NOTHING,
        LOADING_IGNORE,
        LOADING_INSTANCES,
        LOADING_MULTIBUILDINGS,
        LOADING_ZONES,
        LOADING_CULLZONES,
        LOADING_OCCLUSION,
        LOADING_PATHS,
        LOADING_GARAGE,
        LOADING_ENTRYEXIT,
        LOADING_PICKUPS,
        LOADING_CARGENERATORS,
        LOADING_STUNTJUMPS,
        LOADING_TIMECYCLEMODS,
        LOADING_AUDIOZONES,
    };

    char *pLine;
    IPLLoadingStatus status = LOADING_NOTHING;
    int32 pathNode = -1;
    int32 pathType;
    enum PathTypeEnum
    {
        LOADING_PED_PATH,
        LOADING_CAR_PATH,
        LOADING_WATER_PATH,
    };
    CEntity *pEntity;
    u_native id;

    gNumLoadedBuildings = 0;

    id = CFileMgr::OpenFile(pFilename, "rb");

    while ((pLine = LoadLine(id)) != NULL)
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        if (status == LOADING_NOTHING)
        {
            if (*pLine == 'i' && *(pLine + 1) == 'n' && *(pLine + 2) == 's' && *(pLine + 3) == 't')
                status = LOADING_INSTANCES;

            if (*pLine == 'm' && *(pLine + 1) == 'u' && *(pLine + 2) == 'l' && *(pLine + 3) == 't')
                status = LOADING_MULTIBUILDINGS;
            else if (*pLine == 'z' && *(pLine + 1) == 'o' && *(pLine + 2) == 'n' && *(pLine + 3) == 'e')
                status = LOADING_ZONES;
            else if (*pLine == 'c' && *(pLine + 1) == 'u' && *(pLine + 2) == 'l' && *(pLine + 3) == 'l')
                status = LOADING_CULLZONES;
            else if (*pLine == 'p' && *(pLine + 1) == 'a' && *(pLine + 2) == 't' && *(pLine + 3) == 'h')
                status = LOADING_IGNORE;
            else if (*pLine == 'o' && *(pLine + 1) == 'c' && *(pLine + 2) == 'c' && *(pLine + 3) == 'l')
                status = LOADING_OCCLUSION;
            else if (*pLine == 'g' && *(pLine + 1) == 'r' && *(pLine + 2) == 'g' && *(pLine + 3) == 'e')
                status = LOADING_GARAGE;
            else if (*pLine == 'e' && *(pLine + 1) == 'n' && *(pLine + 2) == 'e' && *(pLine + 3) == 'x')
                status = LOADING_ENTRYEXIT;
            else if (*pLine == 'p' && *(pLine + 1) == 'i' && *(pLine + 2) == 'c' && *(pLine + 3) == 'k')
                status = LOADING_PICKUPS;
            else if (*pLine == 'c' && *(pLine + 1) == 'a' && *(pLine + 2) == 'r' && *(pLine + 3) == 's')
                status = LOADING_CARGENERATORS;
            else if (*pLine == 'j' && *(pLine + 1) == 'u' && *(pLine + 2) == 'm' && *(pLine + 3) == 'p')
                status = LOADING_STUNTJUMPS;
            else if (*pLine == 't' && *(pLine + 1) == 'c' && *(pLine + 2) == 'y' && *(pLine + 3) == 'c')
                status = LOADING_TIMECYCLEMODS;
            else if (*pLine == 'a' && *(pLine + 1) == 'u' && *(pLine + 2) == 'z' && *(pLine + 3) == 'o')
                status = LOADING_AUDIOZONES;
        }
        else
        {
            if (*pLine == 'e' && *(pLine + 1) == 'n' && *(pLine + 2) == 'd')
                status = LOADING_NOTHING;
            else
            {
                switch (status)
                {
                case LOADING_INSTANCES:
                    pEntity = LoadObjectInstance(pLine);
                    gpLoadedBuildings[gNumLoadedBuildings++] = pEntity;
                    break;
                case LOADING_MULTIBUILDINGS:
                    break;
                case LOADING_ZONES:
                    LoadZone(pLine);
                    break;
                case LOADING_CULLZONES:
                    LoadCullZone(pLine);
                    break;
                case LOADING_OCCLUSION:
                    LoadOcclusionVolume(pLine, pFilename);
                    break;
                case LOADING_AUDIOZONES:
                    LoadAudioZone(pLine);
                    break;
                case LOADING_ENTRYEXIT:
                    LoadEntryExit(pLine);
                    break;
                case LOADING_GARAGE:
                    LoadGarage(pLine);
                    break;
                case LOADING_PATHS:
                    if (pathNode == -1)
                    {
                        LoadPathHeader(pLine, pathType);
                        pathNode = 0;
                    }
                    else
                    {
                        if (pathType == LOADING_PED_PATH)
                            LoadPedPathNode(pLine, -1, pathNode);
                        else if (pathType == LOADING_CAR_PATH)
                            LoadCarPathNode(pLine, -1, pathNode, false);
                        else if (pathType == LOADING_WATER_PATH)
                            LoadCarPathNode(pLine, -1, pathNode, true);
                        pathNode++;
                        if (pathNode == PATH_NODE_LINES)
                            pathNode = -1;
                    }
                    break;
                case LOADING_PICKUPS:
                    LoadPickup(pLine);
                    break;
                case LOADING_CARGENERATORS:
                    LoadCarGenerator(pLine, 0);
                    break;
                case LOADING_STUNTJUMPS:
                    LoadStuntJump(pLine);
                    break;
                case LOADING_TIMECYCLEMODS:
                    LoadTimeCyclesModifier(pLine);
                    break;
                }

                if (status == LOADING_IGNORE)
                    break;
            }
        }
    }

    CFileMgr::CloseFile(id);

    {
        int32 iplIndex = -1;
        if (gNumLoadedBuildings > 0)
        {
            iplIndex = CIplStore::GetNewIplEntityIndexArray(gNumLoadedBuildings);
            {
                CEntity **pEntityArray = CIplStore::GetIplEntityIndexArray(iplIndex);
                for (int32 i = 0; i < gNumLoadedBuildings; i++)
                    pEntityArray[i] = gpLoadedBuildings[i];
            }
        }

        int32 num = CIplStore::SetupRelatedIpls(pFilename, iplIndex, &gpLoadedBuildings[gNumLoadedBuildings]);
        AddBuildingInstancesToWorld(num);
        CIplStore::RemoveRelatedIpls(iplIndex);
    }
}

void CFileLoader::LoadEntryExit(const char *pLine)
{
    float px, py, pz, prot;
    float wx, wy, wz;
    float spawnx, spawny, spawnz, spawnrot;
    int32 areacode, flags, extracol;
    char cTemp[32];
    char *p_cIndex;
    float posX, posY, posZ;
    float normX, normY, normZ;
    int32 numRandomPeds = 2;
    int32 openTime = 0;
    int32 shutTime = 24;

    posX = posY = posZ = 0.0f;
    normX = normY = normZ = 0.0f;

    int32 iNumVals = sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %d %d %s %d %d %d %d", &px, &py, &pz, &prot, &wx,
                            &wy, &wz, &spawnx, &spawny, &spawnz, &spawnrot, &areacode, &flags, cTemp, &extracol,
                            &numRandomPeds, &openTime, &shutTime);

    p_cIndex = strrchr(cTemp, '"');
    if (p_cIndex)
    {
        *p_cIndex = '\0';
        p_cIndex = &cTemp[1];
    }

    int32 index = CEntryExitManager::AddOne(px, py, pz, prot, wx, wy, wz, spawnx, spawny, spawnz, spawnrot, areacode,
                                            flags, extracol, openTime, shutTime, numRandomPeds, p_cIndex);

    CEntryExit *pEE = CEntryExitManager::GetEntryExit(index);

    // AddOne has stored the flags already: setting the low byte's bits again changes nothing

    if (flags & EEFLAG_RUBBISH_VISIBLE)
        pEE->SetFlag(EEFLAG_RUBBISH_VISIBLE);
    if (flags & EEFLAG_SKIP_WALK_IN)
        pEE->SetFlag(EEFLAG_SKIP_WALK_IN);
    if (flags & EEFLAG_LINK_TO_PAIR)
        pEE->SetFlag(EEFLAG_LINK_TO_PAIR);
    if (flags & EEFLAG_SHOP)
        pEE->SetFlag(EEFLAG_SHOP);
    if (flags & EEFLAG_LEAVE_SHOP)
        pEE->SetFlag(EEFLAG_LEAVE_SHOP);
    if (flags & EEFLAG_CARS_ALLOWED)
        pEE->SetFlag(EEFLAG_CARS_ALLOWED);
    if (flags & EEFLAG_BIKES_ALLOWED)
        pEE->SetFlag(EEFLAG_BIKES_ALLOWED);
    if (flags & 0x80)  // a bit nothing else tests
        pEE->SetFlag(0x80);
}

void CFileLoader::LoadGarage(const char *pLine)
{
    float x1, y1, z1;
    float x2, y2;
    float x3, y3;
    float ztop;
    int32 flag;
    int32 type;
    char cBuffer[8];

    if (sscanf(pLine, "%f %f %f %f %f %f %f %f %d %d %s", &x1, &y1, &z1, &x2, &y2, &x3, &y3, &ztop, &flag, &type,
               cBuffer) == 11)
        CGarages::AddOne(x1, y1, z1, x2, y2, x3, y3, ztop, type, 0, cBuffer, flag);
}

void CFileLoader::LoadTimeCyclesModifier(const char *pLine)
{
    CBox bBox;
    Int32 farClip;
    Int32 index;
    float fPercentage;
    float fRange = 100.0f, fDirLightMult = 1.0f, fLODMult = 1.0f;
    float fMinX, fMinY, fMinZ, fMaxX, fMaxY, fMaxZ;

    Int32 NumArgs = sscanf(pLine, "%f %f %f %f %f %f %d %d %f %f %f %f", &fMinX, &fMinY, &fMinZ, &fMaxX, &fMaxY, &fMaxZ,
                           &farClip, &index, &fPercentage, &fRange, &fDirLightMult, &fLODMult);

    if (NumArgs < 12)
        fLODMult = fDirLightMult;

    bBox.Set(CVector(fMinX, fMinY, fMinZ), CVector(fMaxX, fMaxY, fMaxZ));

    CTimeCycle::AddOne(bBox, farClip, index, fPercentage, fRange, fLODMult);
}

void CFileLoader::LoadStuntJump(const char *pLine)
{
    float fCamX, fCamY, fCamZ;
    float fStartMinX, fStartMinY, fStartMinZ;
    float fStartMaxX, fStartMaxY, fStartMaxZ;
    float fEndMinX, fEndMinY, fEndMinZ;
    float fEndMaxX, fEndMaxY, fEndMaxZ;
    int32 iScore;

    if (sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %d", &fStartMinX, &fStartMinY, &fStartMinZ,
               &fStartMaxX, &fStartMaxY, &fStartMaxZ, &fEndMinX, &fEndMinY, &fEndMinZ, &fEndMaxX, &fEndMaxY, &fEndMaxZ,
               &fCamX, &fCamY, &fCamZ, &iScore) == 16)
    {
        CStuntJumpManager::AddOne(
            CBoundBox(CVector(fStartMinX, fStartMinY, fStartMinZ), CVector(fStartMaxX, fStartMaxY, fStartMaxZ)),
            CBoundBox(CVector(fEndMinX, fEndMinY, fEndMinZ), CVector(fEndMaxX, fEndMaxY, fEndMaxZ)),
            CVector(fCamX, fCamY, fCamZ), iScore);
    }
}

void CFileLoader::LoadCarGenerator(const char *pLine, int32 level)
{
    CFileCarGenerator carGen;

    if (sscanf(pLine, "%f %f %f %f %d %d %d %d %d %d %d %d", &carGen.m_x, &carGen.m_y, &carGen.m_z, &carGen.m_r,
               &carGen.m_modelID, &carGen.m_col1, &carGen.m_col2, &carGen.m_flagVal, &carGen.m_alarmChance,
               &carGen.m_lockedChance, &carGen.m_minDelay, &carGen.m_maxDelay) == 12)
        LoadCarGenerator(&carGen, level);
}

void CFileLoader::LoadPickup(const char *pLine)
{
    float x, y, z;
    int32 type;

    if (sscanf(pLine, "%d %f %f %f", &type, &x, &y, &z) != 4)
        return;

    CVector vecSetPos(x, y, z);
    int32 iModeID = -1;

    // unconfirmed: the original's first case goes to the default (its lookup table's holes hold the last case's
    // MODEL_GUN_PARA: SimplifyCFG removes that case and moves the last one into its slot); its value is a guess
    switch (type)
    {
    case 0:
        break;
    case 4:
        iModeID = MODEL_BRASSKNUCKLE;
        break;
    case 5:
        iModeID = MODEL_NITESTICK;
        break;
    case 6:
        iModeID = MODEL_KNIFECUR;
        break;
    case 9:
        iModeID = MODEL_GOLFCLUB;
        break;
    case 10:
        iModeID = MODEL_BAT;
        break;
    case 11:
        iModeID = MODEL_SHOVEL;
        break;
    case 12:
        iModeID = MODEL_POOLCUE;
        break;
    case 13:
        iModeID = MODEL_KATANA;
        break;
    case 14:
        iModeID = MODEL_CHNSAW;
        break;
    case 15:
        iModeID = MODEL_MOLOTOV;
        break;
    case 16:
        iModeID = MODEL_GRENADE;
        break;
    case 17:
        iModeID = MODEL_SATCHEL;
        break;
    case 18:
        iModeID = MODEL_COLT45;
        break;
    case 19:
        iModeID = MODEL_SILENCED;
        break;
    case 20:
        iModeID = MODEL_DESERT_EAGLE;
        break;
    case 21:
        iModeID = MODEL_CHROMEGUN;
        break;
    case 22:
        iModeID = MODEL_SHOTGSPA;
        break;
    case 23:
        iModeID = MODEL_TEC9;
        break;
    case 24:
        iModeID = MODEL_MICRO_UZI;
        break;
    case 25:
        iModeID = MODEL_MP5LNG;
        break;
    case 26:
        iModeID = MODEL_AK47;
        break;
    case 27:
        iModeID = MODEL_M4;
        break;
    case 28:
        iModeID = MODEL_CUNTGUN;
        break;
    case 29:
        iModeID = MODEL_SNIPER;
        break;
    case 31:
        iModeID = MODEL_FLAME;
        break;
    case 32:
        iModeID = MODEL_MINIGUN;
        break;
    case 33:
        iModeID = MODEL_GUN_DILDO1;
        break;
    case 34:
        iModeID = MODEL_GUN_DILDO2;
        break;
    case 35:
        iModeID = MODEL_GUN_VIBE1;
        break;
    case 36:
        iModeID = MODEL_GUN_VIBE2;
        break;
    case 37:
        iModeID = MODEL_FLOWERA;
        break;
    case 38:
        iModeID = MODEL_GUN_CANE;
        break;
    case 39:
        iModeID = MODEL_GUN_BOXWEE;
        break;
    case 40:
        iModeID = MODEL_GUN_BOXBIG;
        break;
    case 41:
        iModeID = MODEL_CELLPHONE;
        break;
    case 43:
        iModeID = MODEL_TEARGAS;
        break;
    case 44:
        iModeID = MODEL_MINIGUN;
        break;
    case 45:
        iModeID = MODEL_SHOTGSPA;
        break;
    case 46:
        iModeID = MODEL_ROCKETLA;
        break;
    case 47:
        iModeID = MODEL_HEATSEEK;
        break;
    case 48:
        iModeID = MODEL_BOMB;
        break;
    case 49:
        iModeID = MODEL_SPRAYCAN;
        break;
    case 50:
        iModeID = MODEL_FIRE_EX;
        break;
    case 51:
        iModeID = MODEL_CAMERA;
        break;
    case 52:
        iModeID = MODEL_NVGOGGLES;
        break;
    case 53:
        iModeID = MODEL_IRGOGGLES;
        break;
    case 54:
        iModeID = MODEL_JETPACK;
        break;
    case 55:
        iModeID = MODEL_GUN_PARA;
        break;
    }

    if (iModeID != -1)
        CPickups::GenerateNewOne(vecSetPos, iModeID, CPickup::PICKUP_ON_STREET, 0, 0, false, NULL);
}

void CFileLoader::LoadZone(const char *pLine)
{
    char name[21];
    char text_label[10];
    RwV3d min, max;
    int32 type;
    int32 level;

    if (sscanf(pLine, "%s %d %f %f %f %f %f %f %d %s", name, &type, &min.x, &min.y, &min.z, &max.x, &max.y, &max.z,
               &level, text_label) == 10)
        CTheZones::CreateZone(name, (eZoneType)type, min.x, min.y, min.z, max.x, max.y, max.z, (eLevelName)level,
                              text_label);
}

void CFileLoader::LoadCullZone(const char *pLine)
{
    CVector posn;
    float Vec1X, Vec1Y, MinZ, Vec2X, Vec2Y, MaxZ;
    int32 Flags;
    int32 wantedLevelDrop = 0;
    float MirrorNormalX, MirrorNormalY, MirrorNormalZ, MirrorV;

    if (sscanf(pLine, "%f %f %f %f %f %f %f %f %f %d %f %f %f %f", &posn.x, &posn.y, &posn.z, &Vec1X, &Vec1Y, &MinZ,
               &Vec2X, &Vec2Y, &MaxZ, &Flags, &MirrorNormalX, &MirrorNormalY, &MirrorNormalZ, &MirrorV) == 14)
    {
        CCullZones::AddMirrorAttributeZone(posn, Vec1X, Vec1Y, MinZ, Vec2X, Vec2Y, MaxZ, Flags, MirrorV, MirrorNormalX,
                                           MirrorNormalY, MirrorNormalZ);
    }
    else
    {
        sscanf(pLine, "%f %f %f %f %f %f %f %f %f %d %d", &posn.x, &posn.y, &posn.z, &Vec1X, &Vec1Y, &MinZ, &Vec2X,
               &Vec2Y, &MaxZ, &Flags, &wantedLevelDrop);
        CCullZones::AddCullZone(posn, Vec1X, Vec1Y, MinZ, Vec2X, Vec2Y, MaxZ, Flags, wantedLevelDrop);
    }
}

void CFileLoader::LoadOcclusionVolume(const char *pLine, const char *pFilename)
{
    CVector posn;
    float width, length, height;
    float zRot, yRot = 0.0f, xRot = 0.0f;
    Int32 flags = 0;

    sscanf(pLine, "%f %f %f %f %f %f %f %f %f %d ", &posn.x, &posn.y, &posn.z, &width, &length, &height, &zRot, &yRot,
           &xRot, &flags);

    posn.z += height * 0.5f;

    bool bInterior = false;

    Int32 StrLength = strlen(pFilename);
    if (pFilename[StrLength - 7] == 'i' && pFilename[StrLength - 6] == 'n' && pFilename[StrLength - 5] == 't')
        bInterior = true;

    COcclusion::AddOne(posn.x, posn.y, posn.z, width, length, height, zRot, yRot, xRot, flags, bInterior);
}

void CFileLoader::LoadAudioZone(const char *pLine)
{
    char Name[16];
    Int32 Sound, Active;
    float MinCoorsX, MinCoorsY, MinCoorsZ;
    float MaxCoorsX, MaxCoorsY, MaxCoorsZ;
    float Range;

    if (sscanf(pLine, "%s %d %d %f %f %f %f %f %f", Name, &Sound, &Active, &MinCoorsX, &MinCoorsY, &MinCoorsZ,
               &MaxCoorsX, &MaxCoorsY, &MaxCoorsZ) == 9)
    {
        CAudioZones::RegisterAudioBox(Name, Sound, Active != 0, MinCoorsX, MinCoorsY, MinCoorsZ, MaxCoorsX, MaxCoorsY,
                                      MaxCoorsZ);
    }
    else
    {
        sscanf(pLine, "%s %d %d %f %f %f %f", Name, &Sound, &Active, &MinCoorsX, &MinCoorsY, &MinCoorsZ, &Range);
        CAudioZones::RegisterAudioSphere(Name, Sound, Active != 0, MinCoorsX, MinCoorsY, MinCoorsZ, Range);
    }
}

// iCollType below: the version of a collision file's record, from its tag. The DWARF's anonymous enum declared in
// this file (FileLoader_overlay.cpp:3060); FileLoader.cpp has its own, with a COLLTYPE4
enum
{
    COLLTYPE1,
    COLLTYPE2,
    COLLTYPE3,
};

void CFileLoader::LoadCollisionFile(const char *pFilename, uint8 level)
{
    static uint8 tempBuffer[32768];
    ColTag tag;
    u_native fileId;
    CBaseModelInfo *pModel;
    char colModelName[24];
    int32 iCollType;

    fileId = CFileMgr::OpenFile(pFilename, "rb");

    while (CFileMgr::ReadEndian(fileId, &tag, 1))
    {
        switch (*(uint32 *)tag.tag)
        {
        case MakeColTag("COLL"):
            iCollType = COLLTYPE1;
            break;
        case MakeColTag("COL2"):
            iCollType = COLLTYPE2;
            break;
        case MakeColTag("COL3"):
            iCollType = COLLTYPE3;
            break;
        }

        CFileMgr::ReadBytes(fileId, colModelName, 24);
        CFileMgr::Read_old(fileId, (char *)tempBuffer, tag.size - 24);

        pModel = CModelInfo::GetModelInfo(colModelName, NULL);
        if (pModel)
        {
            if (pModel->DoesItOwnTheColModel())
            {
                // The new CColModel goes into a second pColModel, so the outer one stays NULL on that path (the
                // original sets r11 to 0 after SetColModel and passes it on). The DWARF has HasColModel's load and no
                // GetColModel: GetColModel is only on the other path, where its load folds into HasColModel's.
                CColModel *pColModel = NULL;
                if (!pModel->HasColModel())
                {
                    CColModel *pColModel = new CColModel;
                    pModel->SetColModel(pColModel, true);
                }
                else
                    pColModel = &pModel->GetColModel();

                switch (iCollType)
                {
                case COLLTYPE1:
                    LoadCollisionModel(tempBuffer, *pColModel, colModelName);
                    break;
                case COLLTYPE2:
                    LoadCollisionModelVer2(tempBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                case COLLTYPE3:
                    LoadCollisionModelVer3(tempBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                }

                pColModel->SetLevel(level);
            }
        }
    }

    CFileMgr::CloseFile(fileId);
}

bool CFileLoader::LoadCollisionFileFirstTime(uint8 *pBuffer, uint32 size, uint8 level)
{
    ColTag tag;
    CBaseModelInfo *pModel = NULL;
    char colModelName[24];
    int32 index;
    int32 iCollType;

    while (size > 8)
    {
        // The original copies the tag with one 64-bit load (arm64 keeps it in x27 and takes the size as
        // `(tag - (24 << 32)) >> 32`), and its `tag` has no DWARF location: `&tag` escapes the first SROA and the copy
        // only becomes an i64 load/store in InstCombine; without such a use SROA splits it into two 32-bit loads. The
        // inlined reader below is that use and leaves no code (an empty swap of the tag fits too; neither binary shows
        // which). Maintainer's choice, unconfirmed (#2025).
        memcpy(&tag, pBuffer, sizeof(ColTag));
        pBuffer += sizeof(ColTag);

        switch (GetTagId(&tag))
        {
        case MakeColTag("COLL"):
            iCollType = COLLTYPE1;
            break;
        case MakeColTag("COL2"):
            iCollType = COLLTYPE2;
            break;
        case MakeColTag("COL3"):
            iCollType = COLLTYPE3;
            break;
        default:
            return true;
        }

        memcpy(colModelName, pBuffer, 22);
        uint16 index16 = *(uint16 *)(pBuffer + 22);
        index = index16;
        pBuffer += 24;
        size -= sizeof(ColTag) + 24;

        if (index16 < NUM_MODEL_INFOS)
            pModel = CModelInfo::GetModelInfo(index16);

        if (pModel == NULL || pModel->GetHashKey() != CKeyGen::GetUppercaseKey(colModelName))
            pModel = CModelInfo::GetModelInfo(colModelName, &index);

        if (pModel)
        {
            CColStore::IncludeModelIndex(level, index);

            if (pModel->DoesItOwnTheColModel())
            {
                CColModel *pColModel = new CColModel;

                switch (iCollType)
                {
                case COLLTYPE1:
                    LoadCollisionModel(pBuffer, *pColModel, colModelName);
                    break;
                case COLLTYPE2:
                    LoadCollisionModelVer2(pBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                case COLLTYPE3:
                    LoadCollisionModelVer3(pBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                }

                pColModel->SetLevel(level);
                pModel->SetColModel(pColModel, true);
                CColAccel::addCacheCol(index, *pColModel);
            }
        }

        pBuffer += tag.size - 24;
        size -= tag.size - 24;
    }

    return true;
}

static void AddBuildingInstancesToWorld(uint32 extra)
{
    int32 i;
    CEntity *pEntity;
    CEntity *pLod;

    // an instance's LOD index counts this file's instances
    for (i = 0; i < gNumLoadedBuildings; i++)
    {
        pEntity = gpLoadedBuildings[i];
        if (pEntity->GetLodIndex() != -1)
        {
            pEntity->SetLod(gpLoadedBuildings[pEntity->GetLodIndex()]);
            pEntity->GetLod()->AddLodChild();
        }
        else
            pEntity->SetLod(NULL);
    }

    // extra: the related IPLs' instances SetupRelatedIpls put after this file's
    for (i = 0; i < gNumLoadedBuildings + extra; i++)
    {
        if (!CColAccel::isCacheLoading() || i < gNumLoadedBuildings)
        {
            if (i >= gNumLoadedBuildings)
                CColAccel::addIPLEntity(gpLoadedBuildings, gNumLoadedBuildings, i);

            pEntity = gpLoadedBuildings[i];

            if (pEntity->GetNumLodChildren() > 0 ||
                CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetLodDistance() > 300.0f)
                pEntity->SetupBigBuilding();

            pLod = pEntity->GetLod();
            if (pLod)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                CBaseModelInfo *pLodModelInfo = CModelInfo::GetModelInfo(pLod->GetModelIndex());

                // a LOD standing for one building takes on its water flag and its collision
                if (pLod->GetNumLodChildren() == 1)
                {
                    if (pEntity->m_nFlags.bUnderwater)
                        pLod->m_nFlags.bUnderwater = true;

                    if (pModelInfo->HasColModel() &&
                        (!pLodModelInfo->HasColModel() || &pLodModelInfo->GetColModel() != &pModelInfo->GetColModel()))
                    {
                        pLodModelInfo->DeleteCollisionModel();
                        pLodModelInfo->SetColModel(&pModelInfo->GetColModel(), false);
                    }
                }
                else if (pModelInfo->GetIsLod())
                    pModelInfo->SetLodDistance(400.0f);
                else
                {
                    pLod->RemoveLodChild();
                    pEntity->SetLod(NULL);
                }
            }
        }
    }

    CColAccel::cacheIPLSection(gpLoadedBuildings, gNumLoadedBuildings);

    for (i = 0; i < gNumLoadedBuildings; i++)
    {
        pEntity = gpLoadedBuildings[i];
        {
            // the DWARF has pModel (line 3418) in a block of its own here, with no code left
            CBaseModelInfo *pModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
        }
        CWorld::Add(pEntity);
    }
}

// Defined in the original's source order (DWARF line 3431, before ScaleLODDistance and MatchAllModelStrings): the
// functions come out in the order of their first reference (LoadLevel's calls), but each one's string literals in the
// order the bodies are compiled, and this sscanf format precedes MatchAllModelStrings' names in .rodata.
void CObjectData::Initialise(char *pFilename, bool bReload)
{
    UInt32 loop;
    Bool8 bFound;

    ms_aObjectInfo[0].m_fMass = 99999.0f;
    ms_aObjectInfo[0].m_fTurnMass = 99999.0f;
    ms_aObjectInfo[0].m_fAirResistance = 0.99f;
    ms_aObjectInfo[0].m_fElasticity = 0.1f;
    ms_aObjectInfo[0].m_fBuoyancyConstant = 99999.0f * 0.008f * (100.0f / 50.0f);
    ms_aObjectInfo[0].m_fUprootLimit = 0.0f;
    ms_aObjectInfo[0].m_fCollisionDamageMultiplier = 1.0f;
    ms_aObjectInfo[0].m_nCollisionDamageEffect = 0;
    ms_aObjectInfo[0].m_nCollisionSpecial = OB_COL_DEFAULT;
    ms_aObjectInfo[0].m_CamAvoidThis = CAMERA_ALLOW_COLLISION;

    // presets 1-4: the default with the camera's collision disallowed, a fence, both, and OB_COL_GRENADE
    ms_aObjectInfo[1] = ms_aObjectInfo[0];
    ms_aObjectInfo[1].m_CamAvoidThis = CAMERA_DISALLOW_COLLISION;

    ms_aObjectInfo[2] = ms_aObjectInfo[0];
    ms_aObjectInfo[2].m_nCollisionSpecial = OB_COL_FENCE;

    ms_aObjectInfo[3] = ms_aObjectInfo[0];
    ms_aObjectInfo[3].m_nCollisionSpecial = OB_COL_FENCE;
    ms_aObjectInfo[3].m_CamAvoidThis = CAMERA_DISALLOW_COLLISION;

    ms_aObjectInfo[4] = ms_aObjectInfo[0];
    ms_aObjectInfo[4].m_nCollisionSpecial = OB_COL_GRENADE;

    u_native fid;
    char *pLine;

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile(pFilename, "rb");

    int32 nObjectIndex = 5;

    for (pLine = CFileLoader::LoadLine(fid); pLine; pLine = CFileLoader::LoadLine(fid))
    {
        if (*pLine == '\0' || *pLine == ';')
            continue;

        if (*pLine == '*')
            break;

        // No reference to the new entry: the DWARF has no such local, and the columns (memset's address at 3476:11,
        // each sscanf argument's member at 34 on its own line) spell ms_aObjectInfo[nObjectIndex] out every time. A
        // reference changes the search loop's pointer base (Loop Strength Reduction's entry + 0x50, not + 0x28).
        memset(&ms_aObjectInfo[nObjectIndex], 0, sizeof(CObjectInfo));

        char name[256];
        char fxName[256];
        int32 fxMode;
        int32 causesExplosion;
        float fPercentSubmerged;
        UInt32 Num1, Num2, CamAvoid, produceSparks = 0;

        sscanf(pLine, "%s %f %f %f %f %f %f %f %d %d %d %d %d %f %f %f %s %f %f %f %f %f %d %d", name,
               &ms_aObjectInfo[nObjectIndex].m_fMass, &ms_aObjectInfo[nObjectIndex].m_fTurnMass,
               &ms_aObjectInfo[nObjectIndex].m_fAirResistance, &ms_aObjectInfo[nObjectIndex].m_fElasticity,
               &fPercentSubmerged, &ms_aObjectInfo[nObjectIndex].m_fUprootLimit,
               &ms_aObjectInfo[nObjectIndex].m_fCollisionDamageMultiplier, &Num1, &Num2, &CamAvoid, &causesExplosion,
               &fxMode, &ms_aObjectInfo[nObjectIndex].m_fxOffset.x, &ms_aObjectInfo[nObjectIndex].m_fxOffset.y,
               &ms_aObjectInfo[nObjectIndex].m_fxOffset.z, fxName, &ms_aObjectInfo[nObjectIndex].m_smashMult,
               &ms_aObjectInfo[nObjectIndex].m_breakVelX, &ms_aObjectInfo[nObjectIndex].m_breakVelY,
               &ms_aObjectInfo[nObjectIndex].m_breakVelZ, &ms_aObjectInfo[nObjectIndex].m_breakVelRand,
               &ms_aObjectInfo[nObjectIndex].m_gunBreakMode, &produceSparks);

        ms_aObjectInfo[nObjectIndex].m_pFxSysBP = NULL;
        ms_aObjectInfo[nObjectIndex].m_fxMode = fxMode;
        if (fxMode > 0)
            ms_aObjectInfo[nObjectIndex].m_pFxSysBP = g_fxMan.FindFxSystemBP(fxName);

        ms_aObjectInfo[nObjectIndex].m_fBuoyancyConstant =
            ms_aObjectInfo[nObjectIndex].m_fMass * 0.008f * (100.0f / fPercentSubmerged);
        ms_aObjectInfo[nObjectIndex].m_nCollisionDamageEffect = Num1;
        ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial = Num2;
        ms_aObjectInfo[nObjectIndex].m_CamAvoidThis = CamAvoid;
        ms_aObjectInfo[nObjectIndex].m_causesExplosion = causesExplosion;
        ms_aObjectInfo[nObjectIndex].m_produceSparks = produceSparks;

        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(name, NULL);
        if (pModelInfo)
        {
            if (ms_aObjectInfo[nObjectIndex].m_fMass == ms_aObjectInfo[0].m_fMass &&
                ms_aObjectInfo[nObjectIndex].m_fCollisionDamageMultiplier ==
                    ms_aObjectInfo[0].m_fCollisionDamageMultiplier &&
                ms_aObjectInfo[nObjectIndex].m_nCollisionDamageEffect == ms_aObjectInfo[0].m_nCollisionDamageEffect &&
                (ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[0].m_nCollisionSpecial ||
                 ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[2].m_nCollisionSpecial))
            {
                if (ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[0].m_nCollisionSpecial)
                {
                    // SetDynamicIndex(1) is inlined at 3558 and (0) at 3560 (and (3) at 3565, (2) at 3567): the test is
                    // for zero (`!` instead keeps the second pair from being if-converted)
                    if (ms_aObjectInfo[nObjectIndex].m_CamAvoidThis == CAMERA_DISALLOW_COLLISION)
                        pModelInfo->SetDynamicIndex(1);
                    else
                        pModelInfo->SetDynamicIndex(0);
                }
                else
                {
                    if (ms_aObjectInfo[nObjectIndex].m_CamAvoidThis == CAMERA_DISALLOW_COLLISION)
                        pModelInfo->SetDynamicIndex(3);
                    else
                        pModelInfo->SetDynamicIndex(2);
                }
            }
            else
            {
                // share an earlier entry with the same data, or keep this one as a new entry
                bFound = false;
                // The columns put the while (3574:32 is its `&&`) at four tabs and the if at five; `bFound = true;`
                // sits at 3600, before SetDynamicIndex(loop) (3601): only then does the DWARF's constant 1 for bFound
                // come back.
                loop = 0;
                while (loop < nObjectIndex && !bFound)
                {
                    if ((ms_aObjectInfo[nObjectIndex].m_fMass == ms_aObjectInfo[loop].m_fMass) &&
                        (ms_aObjectInfo[nObjectIndex].m_fTurnMass == ms_aObjectInfo[loop].m_fTurnMass) &&
                        (ms_aObjectInfo[nObjectIndex].m_fAirResistance == ms_aObjectInfo[loop].m_fAirResistance) &&
                        (ms_aObjectInfo[nObjectIndex].m_fElasticity == ms_aObjectInfo[loop].m_fElasticity) &&
                        (ms_aObjectInfo[nObjectIndex].m_fBuoyancyConstant ==
                         ms_aObjectInfo[loop].m_fBuoyancyConstant) &&
                        (ms_aObjectInfo[nObjectIndex].m_fUprootLimit == ms_aObjectInfo[loop].m_fUprootLimit) &&
                        (ms_aObjectInfo[nObjectIndex].m_fCollisionDamageMultiplier ==
                         ms_aObjectInfo[loop].m_fCollisionDamageMultiplier) &&
                        (ms_aObjectInfo[nObjectIndex].m_nCollisionDamageEffect ==
                         ms_aObjectInfo[loop].m_nCollisionDamageEffect) &&
                        (ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial ==
                         ms_aObjectInfo[loop].m_nCollisionSpecial) &&
                        (ms_aObjectInfo[nObjectIndex].m_CamAvoidThis == ms_aObjectInfo[loop].m_CamAvoidThis) &&
                        (ms_aObjectInfo[nObjectIndex].m_causesExplosion == ms_aObjectInfo[loop].m_causesExplosion) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxMode == ms_aObjectInfo[loop].m_fxMode) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxOffset.x == ms_aObjectInfo[loop].m_fxOffset.x) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxOffset.y == ms_aObjectInfo[loop].m_fxOffset.y) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxOffset.z == ms_aObjectInfo[loop].m_fxOffset.z) &&
                        (ms_aObjectInfo[nObjectIndex].m_pFxSysBP == ms_aObjectInfo[loop].m_pFxSysBP) &&
                        (ms_aObjectInfo[nObjectIndex].m_smashMult == ms_aObjectInfo[loop].m_smashMult) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelX == ms_aObjectInfo[loop].m_breakVelX) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelY == ms_aObjectInfo[loop].m_breakVelY) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelZ == ms_aObjectInfo[loop].m_breakVelZ) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelRand == ms_aObjectInfo[loop].m_breakVelRand) &&
                        (ms_aObjectInfo[nObjectIndex].m_gunBreakMode == ms_aObjectInfo[loop].m_gunBreakMode) &&
                        (ms_aObjectInfo[nObjectIndex].m_produceSparks == ms_aObjectInfo[loop].m_produceSparks))
                    {
                        bFound = true;
                        pModelInfo->SetDynamicIndex(loop);
                    }
                    else
                        loop++;
                }

                if (!bFound)
                {
                    pModelInfo->SetDynamicIndex(nObjectIndex);
                    nObjectIndex++;
                }
            }
        }
    }

    CFileMgr::CloseFile(fid);
}

void ScaleLODDistance(UInt16 index)
{
    CBaseModelInfo *info = CModelInfo::GetModelInfo(index);
    if (info)
        info->SetLodDistance(info->GetLodDistance() * 1.5f);
}

void MatchAllModelStrings()
{
    CModelInfo::GetModelInfoUInt16("fire_hydrant", &MI_FIRE_HYDRANT);
    CModelInfo::GetModelInfoUInt16("phonesign", &MI_PHONESIGN);
    CModelInfo::GetModelInfoUInt16("noparkingsign1", &MI_NOPARKINGSIGN1);
    CModelInfo::GetModelInfoUInt16("bussign1", &MI_BUSSIGN1);
    CModelInfo::GetModelInfoUInt16("DYN_ROADBARRIER_6", &MI_ROADWORKBARRIER1);
    CModelInfo::GetModelInfoUInt16("la_fuckcar1", &MI_ROADBLOCKFUCKEDCAR1);
    CModelInfo::GetModelInfoUInt16("la_fuckcar2", &MI_ROADBLOCKFUCKEDCAR2);
    CModelInfo::GetModelInfoUInt16("dump1", &MI_DUMP1);
    CModelInfo::GetModelInfoUInt16("trafficcone", &MI_TRAFFICCONE);
    CModelInfo::GetModelInfoUInt16("newsstand1", &MI_NEWSSTAND);
    CModelInfo::GetModelInfoUInt16("postbox1", &MI_POSTBOX1);
    CModelInfo::GetModelInfoUInt16("bin1", &MI_BIN);
    CModelInfo::GetModelInfoUInt16("wastebin", &MI_WASTEBIN);
    CModelInfo::GetModelInfoUInt16("phonebooth1", &MI_PHONEBOOTH1);
    CModelInfo::GetModelInfoUInt16("parkingmeter", &MI_PARKINGMETER);
    CModelInfo::GetModelInfoUInt16("parkingmeterg", &MI_PARKINGMETER2);
    CModelInfo::GetModelInfoUInt16("mall_fans", &MI_MALLFAN);
    CModelInfo::GetModelInfoUInt16("htl_fan_rotate_nt", &MI_HOTELFAN_NIGHT);
    CModelInfo::GetModelInfoUInt16("htl_fan_rotate_dy", &MI_HOTELFAN_DAY);
    CModelInfo::GetModelInfoUInt16("hotroomfan", &MI_HOTROOMFAN);
    CModelInfo::GetModelInfoUInt16("trafficlight1", &MI_TRAFFICLIGHTS);
    CModelInfo::GetModelInfoUInt16("MTraffic4", &MI_TRAFFICLIGHTS_VERTICAL);
    CModelInfo::GetModelInfoUInt16("MTraffic1", &MI_TRAFFICLIGHTS_MIAMI);
    CModelInfo::GetModelInfoUInt16("vgsstriptlights1", &MI_TRAFFICLIGHTS_VEGAS);
    CModelInfo::GetModelInfoUInt16("MTraffic2", &MI_TRAFFICLIGHTS_TWOVERTICAL);
    CModelInfo::GetModelInfoUInt16("lamppost1", &MI_SINGLESTREETLIGHTS1);
    CModelInfo::GetModelInfoUInt16("lamppost2", &MI_SINGLESTREETLIGHTS2);
    CModelInfo::GetModelInfoUInt16("lamppost3", &MI_SINGLESTREETLIGHTS3);
    CModelInfo::GetModelInfoUInt16("doublestreetlght1", &MI_DOUBLESTREETLIGHTS);
    CModelInfo::GetModelInfoUInt16("Streetlamp1", &MI_STREETLAMP1);
    CModelInfo::GetModelInfoUInt16("Streetlamp2", &MI_STREETLAMP2);
    CModelInfo::GetModelInfoUInt16("doc_crane_cab0", &MODELID_CRANE_1);
    CModelInfo::GetModelInfoUInt16("doc_crane_cab01", &MODELID_CRANE_2);
    CModelInfo::GetModelInfoUInt16("doc_crane_cab02", &MODELID_CRANE_3);
    CModelInfo::GetModelInfoUInt16("doc_crane_cab03", &MODELID_CRANE_4);
    CModelInfo::GetModelInfoUInt16("boatcranelg0", &MODELID_CRANE_5);
    CModelInfo::GetModelInfoUInt16("LODnetopa0", &MODELID_CRANE_6);
    CModelInfo::GetModelInfoUInt16("package1", &MI_COLLECTABLE1);
    CModelInfo::GetModelInfoUInt16("Money", &MI_MONEY);
    CModelInfo::GetModelInfoUInt16("barrel1", &MI_CARMINE);
    CModelInfo::GetModelInfoUInt16("barrel2", &MI_NAUTICALMINE);
    CModelInfo::GetModelInfoUInt16("DYN_TV_2", &MI_TELLY);
    CModelInfo::GetModelInfoUInt16("briefcase", &MI_BRIEFCASE);
    CModelInfo::GetModelInfoUInt16("wglasssmash", &MI_GLASS1);
    CModelInfo::GetModelInfoUInt16("glassfx_composh", &MI_GLASS8);
    CModelInfo::GetModelInfoUInt16("adrenaline", &MI_PICKUP_ADRENALINE);
    CModelInfo::GetModelInfoUInt16("bodyarmour", &MI_PICKUP_BODYARMOUR);
    CModelInfo::GetModelInfoUInt16("info", &MI_PICKUP_INFO);
    CModelInfo::GetModelInfoUInt16("health", &MI_PICKUP_HEALTH);
    CModelInfo::GetModelInfoUInt16("bonus", &MI_PICKUP_BONUS);
    CModelInfo::GetModelInfoUInt16("bribe", &MI_PICKUP_BRIBE);
    CModelInfo::GetModelInfoUInt16("killfrenzy", &MI_PICKUP_KILLFRENZY);
    CModelInfo::GetModelInfoUInt16("camerapickup", &MI_PICKUP_CAMERA);
    CModelInfo::GetModelInfoUInt16("gun_para", &MI_PICKUP_PARACHUTE);
    CModelInfo::GetModelInfoUInt16("para_pack", &MI_PARACHUTE_BACKPACK);
    CModelInfo::GetModelInfoUInt16("bigdollar", &MI_PICKUP_REVENUE);
    CModelInfo::GetModelInfoUInt16("pickupsave", &MI_PICKUP_SAVEGAME);
    CModelInfo::GetModelInfoUInt16("property_locked", &MI_PICKUP_PROPERTY);
    CModelInfo::GetModelInfoUInt16("property_fsale", &MI_PICKUP_PROPERTY_FORSALE);
    CModelInfo::GetModelInfoUInt16("clothesp", &MI_PICKUP_CLOTHES);
    CModelInfo::GetModelInfoUInt16("killfrenzy2plyr", &MI_PICKUP_2P_KILLFRENZY);
    CModelInfo::GetModelInfoUInt16("2player", &MI_PICKUP_2P_COOP);
    CModelInfo::GetModelInfoUInt16("bollardlight", &MI_BOLLARDLIGHT);
    CModelInfo::GetModelInfoUInt16("bar_barrier10", &MI_FENCE);
    CModelInfo::GetModelInfoUInt16("bar_barrier12", &MI_FENCE2);
    CModelInfo::GetModelInfoUInt16("bouy", &MI_BUOY);
    CModelInfo::GetModelInfoUInt16("parktable1", &MI_PARKTABLE);
    CModelInfo::GetModelInfoUInt16("CJ_OYSTER", &MI_OYSTER);
    CModelInfo::GetModelInfoUInt16("cj_horse_Shoe", &MI_HORSESHOE);
    CModelInfo::GetModelInfoUInt16("wheel_or1", &MI_OFFROAD_WHEEL);
    CModelInfo::GetModelInfoUInt16("nto_b_s", &MI_NITRO_BOTTLE_SMALL);
    CModelInfo::GetModelInfoUInt16("nto_b_l", &MI_NITRO_BOTTLE_LARGE);
    CModelInfo::GetModelInfoUInt16("nto_b_tw", &MI_NITRO_BOTTLE_DOUBLE);
    CModelInfo::GetModelInfoUInt16("lamppost1", &MI_LAMPPOST1);
    CModelInfo::GetModelInfoUInt16("veg_palm04", &MI_VEG_PALM01);
    CModelInfo::GetModelInfoUInt16("veg_palwee02", &MI_VEG_PALM02);
    CModelInfo::GetModelInfoUInt16("veg_palmkbb11", &MI_VEG_PALM03);
    CModelInfo::GetModelInfoUInt16("veg_palmkb4", &MI_VEG_PALM04);
    CModelInfo::GetModelInfoUInt16("veg_palm02", &MI_VEG_PALM05);
    CModelInfo::GetModelInfoUInt16("veg_palmkb3", &MI_VEG_PALM06);
    CModelInfo::GetModelInfoUInt16("veg_palmbig14", &MI_VEG_PALM07);
    CModelInfo::GetModelInfoUInt16("veg_palm01", &MI_VEG_PALM08);
    CModelInfo::GetModelInfoUInt16("mlamppost", &MI_MLAMPPOST);
    CModelInfo::GetModelInfoUInt16("roadworkbarrier1", &MI_BARRIER1);
    CModelInfo::GetModelInfoUInt16("littleha_police", &MI_LITTLEHA_POLICE);
    CModelInfo::GetModelInfoUInt16("telgrphpole02", &MI_TELPOLE02);
    CModelInfo::GetModelInfoUInt16("trafficlight1", &MI_TRAFFICLIGHT01);
    CModelInfo::GetModelInfoUInt16("parkbench1", &MI_PARKBENCH);
    CModelInfo::GetModelInfoUInt16("Money", &MI_MONEY);
    CModelInfo::GetModelInfoUInt16("od_lightbeam", &MI_LIGHTBEAM);
    CModelInfo::GetModelInfoUInt16("ap_radar1_01", &MI_AIRPORTRADAR);
    CModelInfo::GetModelInfoUInt16("rcbomb", &MI_RCBOMB);
    CModelInfo::GetModelInfoUInt16("beachball", &MI_BEACHBALL);
    CModelInfo::GetModelInfoUInt16("sandcastle1", &MI_SANDCASTLE1);
    CModelInfo::GetModelInfoUInt16("sandcastle2", &MI_SANDCASTLE2);
    CModelInfo::GetModelInfoUInt16("jellyfish", &MI_JELLYFISH);
    CModelInfo::GetModelInfoUInt16("jellyfish01", &MI_JELLYFISH01);
    CModelInfo::GetModelInfoUInt16("fish1single", &MI_FISH1SINGLE);
    CModelInfo::GetModelInfoUInt16("fish1s", &MI_FISH1S);
    CModelInfo::GetModelInfoUInt16("fish2single", &MI_FISH2SINGLE);
    CModelInfo::GetModelInfoUInt16("fish2s", &MI_FISH2S);
    CModelInfo::GetModelInfoUInt16("fish3single", &MI_FISH3SINGLE);
    CModelInfo::GetModelInfoUInt16("fish3s", &MI_FISH3S);
    CModelInfo::GetModelInfoUInt16("turtle", &MI_TURTLE);
    CModelInfo::GetModelInfoUInt16("dolphin", &MI_DOLPHIN);
    CModelInfo::GetModelInfoUInt16("shark", &MI_SHARK);
    CModelInfo::GetModelInfoUInt16("submarine", &MI_SUBMARINE);
    CModelInfo::GetModelInfoUInt16("Esc_step", &MI_ESCALATORSTEP);
    CModelInfo::GetModelInfoUInt16("Esc_step8", &MI_ESCALATORSTEP8);
    CModelInfo::GetModelInfoUInt16("lounge_wood_up", &MI_LOUNGE_WOOD_UP);
    CModelInfo::GetModelInfoUInt16("lounge_towel_up", &MI_LOUNGE_TOWEL_UP);
    CModelInfo::GetModelInfoUInt16("lounge_wood_dn", &MI_LOUNGE_WOOD_DN);
    CModelInfo::GetModelInfoUInt16("lotion", &MI_LOTION);
    CModelInfo::GetModelInfoUInt16("beachtowel01", &MI_BEACHTOWEL01);
    CModelInfo::GetModelInfoUInt16("beachtowel02", &MI_BEACHTOWEL02);
    CModelInfo::GetModelInfoUInt16("beachtowel03", &MI_BEACHTOWEL03);
    CModelInfo::GetModelInfoUInt16("beachtowel04", &MI_BEACHTOWEL04);
    CModelInfo::GetModelInfoUInt16("blimp_night", &MI_BLIMP_NIGHT);
    CModelInfo::GetModelInfoUInt16("blimp_day", &MI_BLIMP_DAY);
    CModelInfo::GetModelInfoUInt16("yt_main_body", &MI_YT_MAIN_BODY);
    CModelInfo::GetModelInfoUInt16("yt_main_body2", &MI_YT_MAIN_BODY2);
    CModelInfo::GetModelInfoUInt16("mil_samsite", &MI_SAMSITE);
    CModelInfo::GetModelInfoUInt16("samsite_SFXRF", &MI_SAMSITE2);
    CModelInfo::GetModelInfoUInt16("traincross2", &MI_TRAINCROSSING);
    CModelInfo::GetModelInfoUInt16("traincross1", &MI_TRAINCROSSING1);
    CModelInfo::GetModelInfoUInt16("MagnoCrane_03", &MI_MAGNOCRANE);
    CModelInfo::GetModelInfoUInt16("TwrCrane_M_02", &MI_CRANETROLLEY);
    CModelInfo::GetModelInfoUInt16("quarry_cranearm", &MI_QUARRYCRANE_ARM);
    CModelInfo::GetModelInfoUInt16("kmb_container_red", &MI_OBJECTFORMAGNOCRANE1);
    CModelInfo::GetModelInfoUInt16("kmb_container_yel", &MI_OBJECTFORMAGNOCRANE2);
    CModelInfo::GetModelInfoUInt16("kmb_container_blue", &MI_OBJECTFORMAGNOCRANE3);
    CModelInfo::GetModelInfoUInt16("barrel4", &MI_OBJECTFORMAGNOCRANE4);
    CModelInfo::GetModelInfoUInt16("kmb_container_open", &MI_OBJECTFORMAGNOCRANE5);
    CModelInfo::GetModelInfoUInt16("blockpallet", &MI_OBJECTFORBUILDINGSITECRANE1);
    CModelInfo::GetModelInfoUInt16("magnocrane5_SFS", &MI_MAGNOCRANE_HOOK);
    CModelInfo::GetModelInfoUInt16("kmb_deadarm", &MI_HARVESTERBODYPART1);
    CModelInfo::GetModelInfoUInt16("kmb_deadleg", &MI_HARVESTERBODYPART2);
    CModelInfo::GetModelInfoUInt16("kmb_deadhead", &MI_HARVESTERBODYPART3);
    CModelInfo::GetModelInfoUInt16("kmb_deadtorso", &MI_HARVESTERBODYPART4);
    CModelInfo::GetModelInfoUInt16("grasshouse", &MI_GRASSHOUSE);
    CModelInfo::GetModelInfoUInt16("sw_gas01", &MI_GASSTATION);
    CModelInfo::GetModelInfoUInt16("grassplant", &MI_GRASSPLANT);
    CModelInfo::GetModelInfoUInt16("INDUS_MAGNET", &MI_CRANE_MAGNET);
    CModelInfo::GetModelInfoUInt16("CJ_PLAYER_HARNESS", &MI_CRANE_HARNESS);
    CModelInfo::GetModelInfoUInt16("dyn_quarryrock01", &MI_QUARY_ROCK1);
    CModelInfo::GetModelInfoUInt16("dyn_quarryrock02", &MI_QUARY_ROCK2);
    CModelInfo::GetModelInfoUInt16("dyn_quarryrock03", &MI_QUARY_ROCK3);
    CModelInfo::GetModelInfoUInt16("KMB_ATM3", &MI_ATM);
    CModelInfo::GetModelInfoUInt16("dead_tied_cop", &MI_DEAD_TIED_COP);
    CModelInfo::GetModelInfoUInt16("bonyrd_windsock", &MI_WINDSOCK);
    CModelInfo::GetModelInfoUInt16("DYN_WREKING_BALL", &MI_WRECKING_BALL);
    CModelInfo::GetModelInfoUInt16("bomb", &MI_FREEFALL_BOMB);
    CModelInfo::GetModelInfoUInt16("mini_magnet", &MI_MINI_MAGNET);
    CModelInfo::GetModelInfoUInt16("ab_carcass", &MI_HANGING_CARCASS);
    CModelInfo::GetModelInfoUInt16("wong_dish", &MI_WONG_DISH);
    CModelInfo::GetModelInfoUInt16("CJ_BEAR_BOTTLE", &MI_GANG_DRINK);
    CModelInfo::GetModelInfoUInt16("CJ_CIGGY", &MI_GANG_SMOKE);
    CModelInfo::GetModelInfoUInt16("CJ_TRAFFIC_LIGHT3", &MI_TRAFFICLIGHTS_3);
    CModelInfo::GetModelInfoUInt16("CJ_TRAFFIC_LIGHT4", &MI_TRAFFICLIGHTS_4);
    CModelInfo::GetModelInfoUInt16("CJ_TRAFFIC_LIGHT5", &MI_TRAFFICLIGHTS_5);
    CModelInfo::GetModelInfoUInt16("GAY_TRAFFIC_LIGHT", &MI_TRAFFICLIGHTS_GAY);
    CModelInfo::GetModelInfoUInt16("imy_shash_wall", &MI_IMY_SHASH_WALL);
    CModelInfo::GetModelInfoUInt16("flare", &MI_FLARE);
    CModelInfo::GetModelInfoUInt16("hydralics", &MI_HYDRAULICS);
    CModelInfo::GetModelInfoUInt16("stereo", &MI_STEREO_UPGRADE);
    CModelInfo::GetModelInfoUInt16("BBALL_COL", &MI_BASKETBALL);
    CModelInfo::GetModelInfoUInt16("k_poolballcue", &MI_POOL_CUE_BALL);
    CModelInfo::GetModelInfoUInt16("punchbagnu", &MI_PUNCHBAG);
    CModelInfo::GetModelInfoUInt16("imy_bbox", &MI_IMY_GRAY_CRATE);
}

void MatchModelStringUint16(char *pName, UInt16 ModelIndex)
{
}

void CStreaming::Init()
{
    Init2();
}

// With Init2 defined here, the assembler resolves CStreaming::Init's tail branch to it: Init only matches while
// every function between them has the original's size.
void CStreaming::Init2()
{
    int32 i;

    for (i = 0; i < NUM_RESOURCE_IDS; i++)
        ms_aInfoForModel[i].Init();

    CStreamingInfo::SetArrayBase(ms_aInfoForModel);

    ms_pStartLoadedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 0];
    ms_pEndLoadedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 1];
    ms_pStartRequestedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 2];
    ms_pEndRequestedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 3];

    ms_pStartLoadedList->m_nextIndex = RESOURCE_ID_LISTS + 1;
    ms_pStartLoadedList->m_prevIndex = -1;
    ms_pEndLoadedList->m_nextIndex = -1;
    ms_pEndLoadedList->m_prevIndex = RESOURCE_ID_LISTS;

    ms_pStartRequestedList->m_nextIndex = RESOURCE_ID_LISTS + 3;
    ms_pStartRequestedList->m_prevIndex = -1;
    ms_pEndRequestedList->m_nextIndex = -1;
    ms_pEndRequestedList->m_prevIndex = RESOURCE_ID_LISTS + 2;

    ms_oldSectorX = 0;
    ms_oldSectorY = 0;

    // the models CModelInfo::Initialise adds itself (MODELID_CAR_DOOR to MODELID_BODYPART_2) are always loaded
    ms_aInfoForModel[374].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[375].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[376].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[377].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[378].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[379].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[380].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[381].SetStatus(STRINFO_LOADED);

    ms_streamingBufferSize = 0;
    ms_disableStreaming = false;
    ms_memoryUsed = 0;
    ms_channelError = -1;
    ms_bLoadingBigModel = false;
    ms_bEnableRequestListPurge = true;
    m_bStreamHarvesterModelsThisFrame = false;
    m_bHarvesterModelsRequested = false;

    ms_channel[0].status = STATUS_IDLE;
    ms_channel[1].status = STATUS_IDLE;

    for (i = 0; i < 16; i++)
    {
        ms_channel[0].currentLoading[i] = -1;
        ms_channel[1].currentLoading[i] = -1;
    }

    // what's already loaded (the level's model and texture files) stays loaded
    for (i = 0; i < NUM_MODEL_INFOS; i++)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo && pModelInfo->GetRwObject())
        {
            CAtomicModelInfo *pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
            // The original stores a plain STRFLAG_DONTDELETE (2): its SetFlag ORs into a known zero. Line 4178, between the virtual call
            // (4177) and SetFlag (4179), left no code (a dead store).
            ms_aInfoForModel[i].ClearFlags();
            ms_aInfoForModel[i].SetFlag(STRFLAG_DONTDELETE);
            ms_aInfoForModel[i].SetStatus(STRINFO_LOADED);
            if (pAtomicModelInfo)
                pAtomicModelInfo->SetAlpha(255);
        }
    }

    for (i = 0; i < TXDSTORE_SIZE; i++)
    {
        if (CTxdStore::IsValidSlot(i) && CTxdStore::GetTxd(i))
            ms_aInfoForModel[i + RESOURCE_ID_TXD].SetStatus(STRINFO_LOADED);
    }

    ms_vehiclesLoaded.Clear();
    ms_numPedsLoaded = 0;

    for (i = 0; i < 8; i++)
        ms_pedsLoaded[i] = -1;

    for (i = 0; i < POPCYCLE_TYPEGROUPS; i++)
        ms_NextPedToLoadFromGroup[i] = 0;

    ms_pExtraObjectsDir = new CDirectory(550);
    ms_currentZoneType = -1;
    ms_loadedGangs = 0;
    ms_lastCullZone = -1;
    ms_numPriorityRequests = 0;

    CTheScripts::StreamedScripts.Initialise();

    gModelInfoAccelerator.Begin("MODELS\\MINFO.BIN");
    LoadCdDirectory();
    gModelInfoAccelerator.End("MODELS\\MINFO.BIN");

    if (ms_streamingBufferSize & 1)
        ms_streamingBufferSize++;

    // two buffers (one per channel) of half the largest file's sectors each, rounded up to even; sectors are 2048 bytes
    ms_pStreamingBuffer[0] =
        (char *)CMemoryMgr::MallocAlign(ms_streamingBufferSize * CDSTREAM_SECTOR_SIZE, CDSTREAM_SECTOR_SIZE);
    ms_streamingBufferSize /= 2;
    ms_pStreamingBuffer[1] = ms_pStreamingBuffer[0] + ms_streamingBufferSize * CDSTREAM_SECTOR_SIZE;

#ifdef SAMP_BUILD
#ifdef GTASA_WINDOWS
    ms_memoryAvailable = 512 * 1024 * 1024;
#elif defined(GTASA_IOS)
    ms_memoryAvailable = 128 * 1024 * 1024;
#else
    ms_memoryAvailable = 256 * 1024 * 1024;
#endif
    desiredNumVehiclesLoaded = 22;
#else
    if (IsLowSpecDevice())
    {
        ms_memoryAvailable = 15 * 1024 * 1024;
        desiredNumVehiclesLoaded = 16;
    }
    else
    {
        ms_memoryAvailable = 50 * 1024 * 1024;
        desiredNumVehiclesLoaded = 22;
    }
#endif

    ms_rwObjectInstances.Init(1500);

    ms_bIsInitialised = true;
}

void CStreaming::LoadCdDirectory()
{
    int32 prevModel = -1;
    int32 i;

    ms_imageOffsets[0] = 0;
    for (i = 1; i < 6; i++)
        ms_imageOffsets[i] = -1;

    // original bug: the name is read before the bound is tested, so with all eight images in use it reads past
    // ms_files
    i = 0;
#ifdef SAMP_BUILD
    while (i < NUM_STREAMING_FILES && ms_files[i].m_name[0] != '\0')
#else
    while (ms_files[i].m_name[0] != '\0' && i < 8)
#endif
    {
        if (ms_files[i].m_bRegister)
            LoadCdDirectory(ms_files[i].m_name, i);
        i++;

        CLoadingScreen::Pump();
    }

    ms_lastImageRead = 0;
    ms_imageSize /= CDSTREAM_SECTOR_SIZE;
}

#ifdef SAMP_BUILD
static int32 gReallifeColSlots[64];
static int32 gNumReallifeColSlots = 0;

void LoadReallifeColSlots()
{
    printf("[GTASASamp] LoadReallifeColSlots: count=%d\n", gNumReallifeColSlots);
    if (gNumReallifeColSlots <= 0)
        return;
    for (int32 i = 0; i < gNumReallifeColSlots; i++)
    {
        CColStore::AddRef(gReallifeColSlots[i]);
        CStreaming::RequestCollisionModels(gReallifeColSlots[i], STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
    }
    CStreaming::LoadAllRequestedModels(false);
    CBaseModelInfo *testMi = CModelInfo::GetModelInfo(15704);
    printf("[GTASASamp] LoadReallifeColSlots done: model 15704 hasCol=%d\n", testMi ? (testMi->HasColModel() ? 1 : 0) : -1);
}
#endif

void CStreaming::LoadCdDirectory(const char *pDirName, int32 imgIndex)
{
    u_native fid;
    uint32 posn, size;
    int32 index;
    char *pDot;
    CBaseModelInfo *pModelInfo;
    int32 prevModel = -1;
    bool isValid;
#ifdef SAMP_BUILD
    bool isReallifeImg = (strstr(pDirName, "REALLIFE.IMG") != NULL || strstr(pDirName, "reallife.img") != NULL);
#endif

    fid = CFileMgr::OpenFile(pDirName, "rb");

    if (fid == 0)
        return;

    char tag[5] = "";
    int32 numEntries = 0;
    CFileMgr::ReadBytes(fid, tag, 4);
#ifdef SAMP_BUILD
    bool isEncryptedImg = false;
    uint8_t imgNonce[RlImgCrypto::kNonceSize] = {};
    if (RlImgCrypto::IsEncryptedMagic(tag))
    {
        uint8_t prefix[20];
        memcpy(prefix, tag, 4);
        if (CFileMgr::ReadBytes(fid, (char *)(prefix + 4), 16) != 16 ||
            !RlImgCrypto::ParseHeaderPrefix(prefix, imgNonce))
        {
            CFileMgr::CloseFile(fid);
            return;
        }
        isEncryptedImg = true;
        OS_FileSetPosition((OSFile)fid, (int)RlImgCrypto::kHeaderSize);

        uint8_t encHdr[8];
        if (CFileMgr::ReadBytes(fid, (char *)encHdr, 8) != 8)
        {
            CFileMgr::CloseFile(fid);
            return;
        }
        RlImgCrypto::XorStream(encHdr, 8, imgNonce, 0);
        memcpy(tag, encHdr, 4);
        memcpy(&numEntries, encHdr + 4, 4);
        if (memcmp(tag, "VER2", 4) != 0 || numEntries <= 0 || numEntries > 1000000)
        {
            printf("[GTASASamp] LoadCdDirectory: invalid encrypted IMG header in %s (numEntries=%d)\n", pDirName,
                   numEntries);
            CFileMgr::CloseFile(fid);
            return;
        }
    }
    else
    {
        CFileMgr::ReadEndian(fid, &numEntries, 1);
    }
#else
    CFileMgr::ReadEndian(fid, &numEntries, 1);
#endif

    unsigned int lastPump = OS_TimeMS();

    CDirectory::DirectoryInfo *infos =
        (CDirectory::DirectoryInfo *)malloc(numEntries * sizeof(CDirectory::DirectoryInfo));
    CFileMgr::ReadEndian(fid, infos, numEntries);
#ifdef SAMP_BUILD
    if (isEncryptedImg)
    {
        RlImgCrypto::XorStream(infos, (size_t)numEntries * sizeof(CDirectory::DirectoryInfo), imgNonce, 8);
    }
#endif
    int32 i = 0;
    CFileMgr::CloseFile(fid);

    while (numEntries--)
    {
        CDirectory::DirectoryInfo &info = infos[i++];

        if (OS_TimeMS() - lastPump >= 34)
        {
            CLoadingScreen::Pump();
            lastPump = OS_TimeMS();
        }

        if (info.size > ms_streamingBufferSize)
            ms_streamingBufferSize = info.size;

        info.name[23] = '\0';
        pDot = strchr(info.name, '.');

        // not a name with an extension in its first 21 characters: skipped (the negated form is the original's
        // shape: `pDot == NULL || ... >= 21` gives other code)
        if (!(pDot != NULL && pDot - info.name < 21))
        {
            info.name[23] = '\0';
            prevModel = -1;
            continue;
        }

        *pDot = '\0';

        if (!strncasecmp(pDot + 1, "DFF", 3))
        {
#ifdef SAMP_BUILD
            if (isReallifeImg)
                pModelInfo = CModelInfo::GetModelInfo(info.name, &index);
            else
                gModelInfoAccelerator.GetEntry(&pModelInfo, &index, info.name);
#else
            gModelInfoAccelerator.GetEntry(&pModelInfo, &index, info.name);
#endif
            if (pModelInfo == NULL)
            {
                info.posn |= imgIndex << CDSTREAM_IMAGE_SHIFT;  // the image's index in the position's top byte
                ms_pExtraObjectsDir->AddItem(info);
                prevModel = -1;
                continue;
            }
        }
        else if (!strncasecmp(pDot + 1, "TXD", 3))
        {
            index = CTxdStore::FindTxdSlot(info.name);
            if (index == -1)
                index = CTxdStore::AddTxdSlot(info.name, pDirName, false);
            index += RESOURCE_ID_TXD;
        }
        else if (!strncasecmp(pDot + 1, "COL", 3))
        {
            index = CColStore::FindColSlot(info.name);
            if (index == -1)
                index = CColStore::AddColSlot(info.name);
#ifdef SAMP_BUILD
            if (index < 0)
            {
                prevModel = -1;
                continue;
            }
            if (isReallifeImg && index >= 0 && gNumReallifeColSlots < 64)
                gReallifeColSlots[gNumReallifeColSlots++] = index;
#endif
            index += RESOURCE_ID_COL;
        }
        else if (!strncasecmp(pDot + 1, "IPL", 3))
        {
            index = CIplStore::FindIplSlot(info.name);
            if (index == -1)
                index = CIplStore::AddIplSlot(info.name);
            index += RESOURCE_ID_IPL;
        }
        else if (!strncasecmp(pDot + 1, "DAT", 3))
        {
            sscanf(&info.name[5], "%d", &index);  // the path region's number, after "nodes"
            index += RESOURCE_ID_DAT;
        }
        else if (!strncasecmp(pDot + 1, "IFP", 3))
        {
            index = CAnimManager::RegisterAnimBlock(info.name) + RESOURCE_ID_IFP;
        }
        else if (!strncasecmp(pDot + 1, "RRR", 3))
        {
            index = CVehicleRecording::RegisterRecordingFile(info.name) + RESOURCE_ID_RRR;
        }
        else if (!strncasecmp(pDot + 1, "SCM", 3))
        {
            index = CTheScripts::StreamedScripts.RegisterScript(info.name) + RESOURCE_ID_SCM;
        }
        else
        {
            *pDot = '.';
            prevModel = -1;
            continue;
        }

#ifdef SAMP_BUILD
        if (isReallifeImg || !ms_aInfoForModel[index].GetCdPosnAndSize(posn, size))
#else
        if (!ms_aInfoForModel[index].GetCdPosnAndSize(posn, size))
#endif
        {
            ms_aInfoForModel[index].SetCdImage(imgIndex);
            if (info.realSize != 0)
                info.size = info.realSize;
            ms_aInfoForModel[index].SetCdPosnAndSize(info.posn, info.size);
            ms_aInfoForModel[index].ClearFlags();
            if (prevModel != -1)
                ms_aInfoForModel[prevModel].SetNextModelOnCd(index);
            prevModel = index;
        }
        else
            prevModel = -1;
    }

    free(infos);
}

struct RemapInfo
{
    const char *name;
    const char *texture;
};

void CVehicleModelInfo::SetupCommonData()
{
    LoadVehicleColours();
    CLoadingScreen::NewChunkLoaded();

    LoadVehicleUpgrades();
    CLoadingScreen::NewChunkLoaded();

    LoadEnvironmentMaps();
    CLoadingScreen::NewChunkLoaded();

    int32 txdSlot = CTxdStore::FindTxdSlot("vehicle");
    if (txdSlot == -1)
        txdSlot = CTxdStore::AddTxdSlot("vehicle", "txd", true);
    CTxdStore::LoadTxd(txdSlot, "MODELS\\GENERIC\\VEHICLE.TXD");
    CTxdStore::AddRef(txdSlot);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(txdSlot, NULL);
    ms_pLightsTexture = RwTextureRead("vehiclelights128", NULL);
    ms_pLightsOnTexture = RwTextureRead("vehiclelightson128", NULL);
    CTxdStore::PopCurrentTxd();

    CLoadingScreen::NewChunkLoaded();

    CVehicleStructure::m_pInfoPool = new CPool<CVehicleStructure, CVehicleStructure>(50, "VehicleStruct");

    CCarFXRenderer::InitialiseDirtTexture();

    // Not static or const: the DWARF gives infos no location and the original has no symbol for it, so it's a
    // local whose initialiser LLVM reads in place (a static or const one becomes a local symbol in .data).
    RemapInfo infos[36] = {
        {"blade", "blade92body256a"},       {"blade", "blade92body256b"},       {"blade", "blade92body256c"},
        {"broadway", "broadway92body256a"}, {"broadway", "broadway92body256b"}, {"camper", "camper1"},
        {"elegy", "elegy1body256"},         {"elegy", "elegy2body256"},         {"elegy", "elegy3body256"},
        {"flash", "flash1body256"},         {"flash", "flash2body256"},         {"flash", "flash3body256"},
        {"jester", "jester1body256"},       {"jester", "jester2body256"},       {"jester", "jester3body256"},
        {"remingtn", "remington1body"},     {"remingtn", "remington2body"},     {"remingtn", "remington3body"},
        {"savanna", "savanna92body256a"},   {"savanna", "savanna92body256b"},   {"savanna", "savanna92body256c"},
        {"slamvan", "slamvan8bit2561"},     {"slamvan", "slamvan8bit2562"},     {"slamvan", "slamvan8bit2563"},
        {"stratum", "stratum1body256"},     {"stratum", "stratum2body256"},     {"stratum", "stratum3body256"},
        {"sultan", "sultan1body"},          {"sultan", "sultan2body256"},       {"sultan", "sultan3body256"},
        {"tornado", "tornado92body256a"},   {"tornado", "tornado92body256b"},   {"tornado", "tornado92body256c"},
        {"uranus", "uranus1body256"},       {"uranus", "Uranus2body256"},       {"uranus", "Uranus3body256"},
    };

    for (int i = 0; i < 36; i++)
    {
        CBaseModelInfo *pModel = CModelInfo::GetModelInfo(infos[i].name, MODEL_VEHICLE_FIRST, 630);
#ifdef SAMP_BUILD
        if (pModel)
            ((CVehicleModelInfo *)pModel)->AddRemap(infos[i].texture);
        else
            printf("[GTASA] WARNING: SetupCommonData: vehicle model '%s' not found in 400..630 (check data/default.dat & data/vehicles.ide)\n", infos[i].name);
#else
        ((CVehicleModelInfo *)pModel)->AddRemap(infos[i].texture);
#endif
    }
}

RwTexture *CreateCarColourTexture(uint8 r, uint8 g, uint8 b)
{
    RwImage *pImage = RwImageCreate(2, 2, 32);
    int32 w, h, d, f;
    uint8 *pPixels = (uint8 *)CMemoryMgr::Malloc(16);
    int32 i;

    for (i = 0; i < 4; i++)
    {
        pPixels[i * 4 + 0] = r;
        pPixels[i * 4 + 1] = g;
        pPixels[i * 4 + 2] = b;
        pPixels[i * 4 + 3] = 255;
    }

    // RenderWare's macros (the arm64 line table: both stores at column 2, the pixels first)
    RwImageSetPixels(pImage, pPixels);
    RwImageSetStride(pImage, 8);

    RwImageFindRasterFormat(pImage, rwRASTERTYPETEXTURE, &w, &h, &d, &f);

    RwRaster *pRaster = RwRasterCreate(w, h, d, f);

    RwRasterSetFromImage(pRaster, pImage);

    RwImageDestroy(pImage);
    CMemoryMgr::Free(pPixels);

    RwTexture *pTexture = RwTextureCreate(pRaster);

    return pTexture;
}

void CVehicleModelInfo::LoadVehicleUpgrades()
{
    enum ModLoadingState
    {
        LOADING_NOTHING,
        LOADING_LINKS,
        LOADING_MODS,
        LOADING_WHEELS,
    };

    ModLoadingState loadingState = LOADING_NOTHING;
    char *pLine;
    static const char whitespace[] = " \t,";
    u_native fd;
    char *pToken;
    int32 i;

    fd = CFileMgr::OpenFile("DATA\\CARMODS.DAT", "r");

    for (i = 0; i < 4; i++)
        ms_numWheelUpgrades[i] = 0;

    for (pLine = CFileLoader::LoadLine(fd); pLine; pLine = CFileLoader::LoadLine(fd))
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        if (loadingState == LOADING_NOTHING)
        {
            if (!strncmp("link", pLine, 4))
                loadingState = LOADING_LINKS;
            else if (!strncmp("mods", pLine, 4))
                loadingState = LOADING_MODS;
            else if (!strncmp("wheel", pLine, 5))
                loadingState = LOADING_WHEELS;
        }
        else
        {
            if (!strncmp("end", pLine, 3))
                loadingState = LOADING_NOTHING;

            switch (loadingState)
            {
            case LOADING_MODS:
                pToken = strtok(pLine, whitespace);
                if (pToken)
                {
                    int32 index = -1;
                    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pToken, &index);

                    i = 0;
                    for (pToken = strtok(NULL, whitespace); pToken; pToken = strtok(NULL, whitespace))
                    {
                        CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pToken, &index);
                        pUpgradeInfo->SetupVehicleUpgradeFlags(pToken);
                        ((CVehicleModelInfo *)pModelInfo)->SetVehicleUpgrade(i++, index);
                    }

                    // every vehicle in the list can also take the hydraulics and the stereo
                    CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo("hydralics", &index);
                    pUpgradeInfo->SetupVehicleUpgradeFlags("hydralics");
                    ((CVehicleModelInfo *)pModelInfo)->SetVehicleUpgrade(i++, index);
                    pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo("stereo", &index);
                    pUpgradeInfo->SetupVehicleUpgradeFlags("stereo");
                    ((CVehicleModelInfo *)pModelInfo)->SetVehicleUpgrade(i++, index);
                }
                break;
            case LOADING_LINKS:
            {
                int32 id1 = -1, id2 = -1;
                pToken = strtok(pLine, whitespace);
                if (pToken)
                {
                    CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pToken, &id1);
                    pUpgradeInfo->SetupVehicleUpgradeFlags(pToken);
                    pToken = strtok(NULL, whitespace);
                    pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pToken, &id2);
                    pUpgradeInfo->SetupVehicleUpgradeFlags(pToken);
                    ms_linkedUpgrades.AddUpgradeLink(id1, id2);
                }
                break;
            }
            case LOADING_WHEELS:
            {
                int32 wheelClass;
                int32 index = -1;
                sscanf(pLine, "%d", &wheelClass);
                strtok(pLine, whitespace);
                for (pToken = strtok(NULL, whitespace); pToken; pToken = strtok(NULL, whitespace))
                {
                    CAtomicModelInfo *pWheelInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pToken, &index);
                    pWheelInfo->SetupVehicleUpgradeFlags(pToken);
                    AddWheelUpgrade(wheelClass, index);
                }
                break;
            }
            }
        }
    }

    CFileMgr::CloseFile(fd);
}

void CVehicleModelInfo::LoadVehicleColours()
{
    enum ColLoadingState
    {
        COLLOAD_NOTHING,
        COLLOAD_COLOURS,
        COLLOAD_CARS,
        COLLOAD_CARS4,
    };

    ColLoadingState status = COLLOAD_NOTHING;
    u_native fd;
    char line[1024];
    int32 lineStart;
    int32 colNum = 0;
    int32 r, g, b;
    char carName[64];
    int32 index[8][4];
    CVehicleModelInfo *pModelInfo;
    int32 num;
    int32 i;
    char *tempStr;

    fd = CFileMgr::OpenFile("DATA\\CARCOLS.DAT", "r");

    while (CFileMgr::ReadLine(fd, line, 1024) == true)
    {
        for (lineStart = 0; line[lineStart] != '\n' && line[lineStart] <= ' ' && line[lineStart] != '\0'; lineStart++)
            ;

        for (i = lineStart; line[i] != '\0' && line[i] != '\n'; i++)
        {
            if (line[i] == ',' || line[i] == '\r')
                line[i] = ' ';
        }
        line[i] = '\0';

        if (line[lineStart] == '\0' || line[lineStart] == '#')
            continue;

        if (status == COLLOAD_NOTHING)
        {
            if (line[lineStart] == 'c' && line[lineStart + 1] == 'o' && line[lineStart + 2] == 'l')
                status = COLLOAD_COLOURS;
            else if (line[lineStart] == 'c' && line[lineStart + 1] == 'a' && line[lineStart + 2] == 'r' &&
                     line[lineStart + 3] == '4')
                status = COLLOAD_CARS4;
            else if (line[lineStart] == 'c' && line[lineStart + 1] == 'a' && line[lineStart + 2] == 'r')
                status = COLLOAD_CARS;
        }
        else if (line[lineStart] == 'e' && line[lineStart + 1] == 'n' && line[lineStart + 2] == 'd')
        {
            status = COLLOAD_NOTHING;
        }
        else if (status == COLLOAD_COLOURS)
        {
            sscanf(line, "%d %d %d", &r, &g, &b);
            ms_vehicleColourTable[colNum].red = r;
            ms_vehicleColourTable[colNum].green = g;
            ms_vehicleColourTable[colNum].blue = b;
            ms_vehicleColourTable[colNum].alpha = 255;

            // finds the colour's comment (its name), but nothing uses it. original bug: a line without a '#' runs past
            // its end
            for (i = lineStart; line[i] != '#'; i++)
                ;

            colNum++;
        }
        else if (status == COLLOAD_CARS)
        {
            num = sscanf(line, "%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", carName, &index[0][0],
                         &index[0][1], &index[1][0], &index[1][1], &index[2][0], &index[2][1], &index[3][0],
                         &index[3][1], &index[4][0], &index[4][1], &index[5][0], &index[5][1], &index[6][0],
                         &index[6][1], &index[7][0], &index[7][1]);

            pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(carName, NULL);

            num = num - 1;  // the values after the name, two colours per variation
            pModelInfo->m_numPossibleColours = num / 2;

            for (i = 0; i < pModelInfo->m_numPossibleColours; i++)
            {
                pModelInfo->m_possibleColours[0][i] = index[i][0];
                pModelInfo->m_possibleColours[1][i] = index[i][1];
                pModelInfo->m_possibleColours[2][i] = 0;
                pModelInfo->m_possibleColours[3][i] = 0;
            }
        }
        else if (status == COLLOAD_CARS4)
        {
            num = sscanf(
                line,
                "%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
                carName, &index[0][0], &index[0][1], &index[0][2], &index[0][3], &index[1][0], &index[1][1],
                &index[1][2], &index[1][3], &index[2][0], &index[2][1], &index[2][2], &index[2][3], &index[3][0],
                &index[3][1], &index[3][2], &index[3][3], &index[4][0], &index[4][1], &index[4][2], &index[4][3],
                &index[5][0], &index[5][1], &index[5][2], &index[5][3], &index[6][0], &index[6][1], &index[6][2],
                &index[6][3], &index[7][0], &index[7][1], &index[7][2], &index[7][3]);

            pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(carName, NULL);

            num = num - 1;  // the values after the name, four colours per variation
            pModelInfo->m_numPossibleColours = num / 4;

            for (i = 0; i < pModelInfo->m_numPossibleColours; i++)
            {
                pModelInfo->m_possibleColours[0][i] = index[i][0];
                pModelInfo->m_possibleColours[1][i] = index[i][1];
                pModelInfo->m_possibleColours[2][i] = index[i][2];
                pModelInfo->m_possibleColours[3][i] = index[i][3];
            }
        }
    }

    CFileMgr::CloseFile(fd);
}

Int32 CPopulation::FindPedRaceFromName(char *NameString)
{
    // The DWARF has CharToInspect as a char at function scope and C as an Int32 in the loop's block: C is the
    // counter (NameString[C] at 5687:19).
    char CharToInspect;

    for (Int32 C = 0; C < 2; C++)
    {
        CharToInspect = NameString[C];

        if (CharToInspect >= 'a' && CharToInspect <= 'z')
            CharToInspect += 'A' - 'a';

        switch (CharToInspect)
        {
        case 'B':
            return RACE_BLACK;
        case 'W':
            return RACE_WHITE;
        case 'I':
        case 'O':
            return RACE_ORIENTAL;
        case 'H':
            return RACE_HISPANIC;
        }
    }
    return RACE_UNKNOWN;
}
