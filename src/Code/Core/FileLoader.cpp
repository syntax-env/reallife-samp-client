#include "FileLoader.h"
#include "KeyGen.h"
#include "ModelIndices.h"
#include "fileMgr.h"
#include "../Buildings/Building.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColStore.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/CollisionPlugin.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Renderer/glass.h"
#include "../RwStuff/ClumpLoad.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Vehicles/cargen.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ModelIds.h"

extern int PC_Scratch[16384];
void CheckForPump();
const char *GetFrameNodeName(RwFrame *pFrame);
void BitfieldError(char *str, char *file, int line);

// unconfirmed: the macro's name and shape are guesses; the error strings are "Bitfield Error:(%s %d) " and the
// expression, given the file and line. The field is read before the value (arm64's LoadCollisionModelVer3 extracts
// the field's bit first)
#define SET_BITFIELD(bf, val) \
    if (bf != (val)) \
        BitfieldError((char *)"Bitfield Error:(%s %d) " #val, (char *)__FILE__, __LINE__); \
    bf = (val);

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

typedef struct
{
    float radius;
    CVector centre;
    uint8 surfaceType;
    uint8 pieceType;
    uint8 audioType;
    uint8 lighting;
} FileColSphere;

typedef struct
{
    CVector min;
    CVector max;
    uint8 surfaceType;
    uint8 pieceType;
    uint8 audioType;
    uint8 lighting;
} FileColBox;

typedef struct
{
    int32 indices[3];
    uint8 surfaceType;
    uint8 pieceType;
    uint8 audioType;
    uint8 lighting;
} FileColTriangle;

char CFileLoader::ms_line[512];

static int32 gpRelatedModelInfoIndex;

char *CFileLoader::LoadLine(u_native fid)
{
    int32 linePosn;
    char *pLineStart = ms_line;

    if (!CFileMgr::ReadLine(fid, ms_line, 512))
        return NULL;

    CheckForPump();

    for (linePosn = 0; ms_line[linePosn] != '\0'; linePosn++)
    {
#if defined(GTASA_WINDOWS) || defined(GTASA_IOS)
        // On x86_64 Windows and arm64 iOS, char is signed, so Latin-1 0xA3 ('£', melee prefix in weapon.dat)
        // is negative (< ' ') and was being wiped to space, breaking ALL melee weapons & fist!
        if ((unsigned char)ms_line[linePosn] < ' ' || ms_line[linePosn] == ',')
#else
        if (ms_line[linePosn] < ' ' || ms_line[linePosn] == ',')
#endif
            ms_line[linePosn] = ' ';
    }

    // skip the leading blanks (the line table's columns fit a while loop)
#if defined(GTASA_WINDOWS) || defined(GTASA_IOS)
    while ((unsigned char)*pLineStart <= ' ' && *pLineStart != '\0')
#else
    while (*pLineStart <= ' ' && *pLineStart != '\0')
#endif
        pLineStart++;

    return pLineStart;
}

char *CFileLoader::LoadLine(uint8 **ppData, int32 &size)
{
    int32 linePosn = 0;
    char *pLineStart = (char *)PC_Scratch;
    uint8 *pData = *ppData;

    if (size <= 0 || *pData == '\0')
        return NULL;

    while (size > 0 && *pData != '\0' && *pData != '\n')
    {
        if (*pData < ' ' || *pData == ',')
            *pLineStart = ' ';
        else
            *pLineStart = *pData;
        pLineStart++;
        linePosn++;
        pData++;
        size--;
    }
    pData++;
    *ppData = pData;
    *pLineStart = '\0';

    pLineStart = (char *)PC_Scratch;
#if defined(GTASA_WINDOWS) || defined(GTASA_IOS)
    while ((unsigned char)*pLineStart <= ' ' && *pLineStart != '\0')
#else
    while (*pLineStart <= ' ' && *pLineStart != '\0')
#endif
        pLineStart++;

    return pLineStart;
}

RpClump *CFileLoader::LoadAtomicFile2Return(const char *pFilename)
{
    RwStream *pStream;
    RpClump *pClump = NULL;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
        pClump = RpClumpStreamRead(pStream);

    RwStreamClose(pStream, NULL);

    return pClump;
}

void GetNameAndDamage(const char *pName, char *pObjName, bool &bIsDamageModel)
{
#ifdef SAMP_BUILD
    if (!pName)
    {
        bIsDamageModel = false;
        pObjName[0] = '\0';
        return;
    }
    int32 len = (int32)strlen(pName);
    int32 copyLen = len;

    if (len >= 4 && pName[len - 4] == '_' && pName[len - 3] == 'd' && pName[len - 2] == 'a' && pName[len - 1] == 'm')
    {
        bIsDamageModel = true;
        copyLen = len - 4;
    }
    else if (len >= 3 && pName[len - 3] == '_' && (pName[len - 2] == 'L' || pName[len - 2] == 'l') && pName[len - 1] == '0')
    {
        bIsDamageModel = false;
        copyLen = len - 3;
    }
    else
    {
        bIsDamageModel = false;
    }

    if (copyLen < 0)
        copyLen = 0;
    if (copyLen > 127)
        copyLen = 127;
    memcpy(pObjName, pName, (size_t)copyLen);
    pObjName[copyLen] = '\0';
#else
    // the DWARF has pChar (pName's value throughout) and pExtension (never set): neither is used by the code that's
    // left, which ends at line 261 of the original's 287
    const char *pChar = pName;
    const char *pExtension;
    int32 len = strlen(pName);

    if (pName[len - 4] == '_' && pName[len - 3] == 'd' && pName[len - 2] == 'a' && pName[len - 1] == 'm')
    {
        bIsDamageModel = true;
        strncpy(pObjName, pName, len - 4);
        pObjName[len - 4] = '\0';
    }
    else if (pName[len - 3] == '_' && (pName[len - 2] == 'L' || pName[len - 2] == 'l') && pName[len - 1] == '0')
    {
        bIsDamageModel = false;
        strncpy(pObjName, pName, len - 3);
        pObjName[len - 3] = '\0';
    }
    else
    {
        bIsDamageModel = false;
        strcpy(pObjName, pName);
    }
#endif
}

RpAtomic *CFileLoader::SetRelatedModelInfoCB(RpAtomic *pAtomic, void *data)
{
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(gpRelatedModelInfoIndex)->AsAtomicModelInfoPtr();
    RpClump *pClump = (RpClump *)data;
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RwFrame *pNewFrame;
#ifdef SAMP_BUILD
    char objName[128];
#else
    char objName[21];
#endif
    bool bDamage;

    GetNameAndDamage(GetFrameNodeName(pFrame), objName, bDamage);

    CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);

    if (bDamage)
    {
        CDamageAtomicModelInfo *pDamageInfo = pModelInfo->AsDamageAtomicModelInfoPtr();
#ifdef SAMP_BUILD
        if (pDamageInfo)
            pDamageInfo->SetDamagedAtomic(pAtomic);
        else
            pModelInfo->SetAtomic(pAtomic);
#else
        pDamageInfo->SetDamagedAtomic(pAtomic);
#endif
    }
    else
    {
        pModelInfo->SetAtomic(pAtomic);
    }

    RpClumpRemoveAtomic(pClump, pAtomic);
    pNewFrame = RwFrameCreate();
    RpAtomicSetFrame(pAtomic, pNewFrame);

    CVisibilityPlugins::SetModelInfoIndex(pAtomic, gpRelatedModelInfoIndex);

    // the DWARF declares pGeom here (no location), with no code left between this and the return
    RpGeometry *pGeom;

    return pAtomic;
}

bool CFileLoader::LoadAtomicFile(RwStream *pStream, uint32 index)
{
    RpClump *pClump;
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(index)->AsAtomicModelInfoPtr();
    bool bIsUpgrade = false;

    if (pModelInfo && pModelInfo->GetIsUpgrade())
    {
        bIsUpgrade = true;
        CVehicleModelInfo::UseCommonVehicleTexDicationary();
    }

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        pClump = RpClumpStreamRead(pStream);

        if (pClump)
        {
            gpRelatedModelInfoIndex = index;
            RpClumpForAllAtomics(pClump, SetRelatedModelInfoCB, pClump);
            RpClumpDestroy(pClump);
        }
        else
        {
            if (bIsUpgrade == true)
                CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
            return false;
        }
    }

    if (pModelInfo->GetRwObject() == NULL)
        return false;

    if (bIsUpgrade == true)
        CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

    return true;
}

static RpAtomic *ClumpAtomicCloneAndAttach(RpAtomic *atomic, void *pData)
{
    RpClump *pClump = (RpClump *)pData;
    RpAtomic *newAtomic = RpAtomicClone(atomic);
    RwFrame *frame = RpAtomicGetFrame(atomic);

    RpAtomicSetFrame(newAtomic, frame->root);

    RpClumpAddAtomic(pClump, newAtomic);

    return atomic;
}

bool CFileLoader::LoadClumpFile(RwStream *pStream, uint32 index)
{
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
    RpClump *pClump;
    bool bIsVehicle = pModelInfo->GetModelType() == MI_TYPE_VEHICLE;

    if (pModelInfo->GetFlags() & MI_CLUMP_HAS_COMPLEX_HIERARCHY)
    {
        RpClump *pRootClump = RpClumpCreate();
        RwFrame *pRootFrame = RwFrameCreate();

        RpClumpSetFrame(pRootClump, pRootFrame);

        while (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
        {
            pClump = RpClumpStreamRead(pStream);

            if (pClump == NULL)
                return false;

            RwFrame *pNewFrame = _rwFrameCloneAndLinkClones(RpClumpGetFrame(pClump));
            RwFrameAddChild(pRootFrame, pNewFrame);
            RpClumpForAllAtomics(pClump, ClumpAtomicCloneAndAttach, pRootClump);

            RpClumpDestroy(pClump);
        }

        pModelInfo->SetClump(pRootClump);
    }
    else
    {
        if (!RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
            return false;

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(pModelInfo);
            CVehicleModelInfo::UseCommonVehicleTexDicationary();
        }

        pClump = RpClumpStreamRead(pStream);

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(NULL);
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
        }

        if (pClump == NULL)
            return false;

        pModelInfo->SetClump(pClump);

        if (index == MODEL_JOURNEY)
            ((CVehicleModelInfo *)pModelInfo)->SetNumberOfDoors(2);
    }

    return true;
}

bool CFileLoader::StartLoadClumpFile(RwStream *pStream, uint32 index)
{
    RpClump *pClump;
    bool rt;
    bool bIsVehicle = CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE;

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        if (bIsVehicle)
            CVehicleModelInfo::UseCommonVehicleTexDicationary();

        rt = RpClumpGtaStreamRead1(pStream);

        if (bIsVehicle)
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

        return rt;
    }

    return false;
}

bool CFileLoader::FinishLoadClumpFile(RwStream *pStream, uint32 index)
{
    bool bIsVehicle = CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE;
    RpClump *pClump;

    if (bIsVehicle)
        CVehicleModelInfo::UseCommonVehicleTexDicationary();

    pClump = RpClumpGtaStreamRead2(pStream);

    if (bIsVehicle)
        CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

    if (pClump)
    {
        CClumpModelInfo *pModel = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
        pModel->SetClump(pClump);
        return true;
    }

    return false;
}

// iCollType below: the version of a collision file's record, from its tag
enum
{
    COLLTYPE1,
    COLLTYPE2,
    COLLTYPE3,
    COLLTYPE4,
};

bool CFileLoader::LoadCollisionFile(uint8 *pBuffer, uint32 size, uint8 level)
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
        case MakeColTag("COL4"):
            iCollType = COLLTYPE4;
            break;
        default:
            return true;
        }

        // after the tag: the model's name (22 bytes) and its index (a uint16), 24 bytes the tag's size counts
        memcpy(colModelName, pBuffer, 22);
        uint16 index16 = *(uint16 *)(pBuffer + 22);
        pBuffer += 24;
        size -= sizeof(ColTag) + 24;

        if (index16 < NUM_MODEL_INFOS)
            pModel = CModelInfo::GetModelInfo(index16);

        if (pModel == NULL || pModel->GetHashKey() != CKeyGen::GetUppercaseKey(colModelName))
        {
#ifdef SAMP_BUILD
            int32 first = CColStore::GetFirstModel(level);
            int32 last = CColStore::GetLastModel(level);
            if (first > 0 && last >= first && last < NUM_MODEL_INFOS)
                pModel = CModelInfo::GetModelInfo(colModelName, first, last);
            else
                pModel = CModelInfo::GetModelInfo(colModelName, NULL);
#else
            pModel =
                CModelInfo::GetModelInfo(colModelName, CColStore::GetFirstModel(level), CColStore::GetLastModel(level));
#endif
        }

        if (pModel && pModel->DoesItOwnTheColModel())
        {
            CColModel *pColModel;
            if (!pModel->HasColModel())
            {
                pColModel = new CColModel;
                pModel->SetColModel(pColModel, true);
            }
            else
                pColModel = &pModel->GetColModel();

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
            case COLLTYPE4:
                LoadCollisionModelVer4(pBuffer, tag.size - 24, *pColModel, colModelName);
                break;
            }

            pColModel->SetLevel(level);

            if (pModel->GetModelType() == MI_TYPE_ATOMIC)
                CPlantMgr::SetPlantFriendlyFlagInAtomicMI((CAtomicModelInfo *)pModel);
        }

        pBuffer += tag.size - 24;
        size -= tag.size - 24;
    }

    return true;
}

void CFileLoader::LoadBoundingBox(uint8 *p, CBoundingBox &boundingBox)
{
    // the line table's columns fit GetBoundSphere()/GetBoundBox() and a member, not the SetBound* inlines
    boundingBox.GetBoundSphere().m_fRadius = *(float *)p;
    p += sizeof(float);
    boundingBox.GetBoundSphere().m_vecCentre = *(CVector *)p;
    p += sizeof(CVector);
    boundingBox.GetBoundBox().m_vecMin = *(CVector *)p;
    p += sizeof(CVector);
    boundingBox.GetBoundBox().m_vecMax = *(CVector *)p;
}

static uint32 GetNumOfShadTriangleVerts(const CCollisionData &cCol)
{
    uint32 nCompressedEntries = 0;

    if (cCol.m_nNoOfShadTriangles == 0)
        return 0;

    for (int32 i = 0; i < cCol.m_nNoOfShadTriangles; i++)
    {
        if (cCol.m_pShadTriangleArray[i].m_nIndex1 > nCompressedEntries)
            nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex1;
        if (cCol.m_pShadTriangleArray[i].m_nIndex2 > nCompressedEntries)
            nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex2;
        if (cCol.m_pShadTriangleArray[i].m_nIndex3 > nCompressedEntries)
            nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex3;
    }

    return nCompressedEntries + 1;
}

template <typename T>
void SwapEndianness(T *o);

template <>
void SwapEndianness<CColSphere>(CColSphere *o)
{
}

template <>
void SwapEndianness<CColBox>(CColBox *o)
{
}

template <>
void SwapEndianness<CColLine>(CColLine *o)
{
}

template <>
void SwapEndianness<CColTriangle>(CColTriangle *o)
{
}

template <>
void SwapEndianness<CSerializedColTriangle>(CSerializedColTriangle *o)
{
}

template <>
void SwapEndianness<CSerializedColTrianglePlane>(CSerializedColTrianglePlane *o)
{
}

template <>
void SwapEndianness<CColModelSection>(CColModelSection *o)
{
}

void SwapModelEndianness(CColModel &colModel)
{
}

CollisionVector *TranslationCollisionVectorFixup(CompressedVector *v, int num);
CollisionVector *NormalCollisionVectorFixup(CompressedVector *v, int num);

void CFileLoader::LoadCollisionModelVer4(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        uint8 m_hasShadowTris : 1;
        CColSphere *m_pSphereArray;
        CColBox *m_pBoxArray;
        CColLine *m_pLineArray;
        CompressedVector *m_pTriCompressedVectorArray;
        CSerializedColTriangle *m_pTriangleArray;
        CSerializedColTrianglePlane *m_pTrianglePlaneArray;
        int32 m_nNoOfShadTriangles;
        CompressedVector *m_pTriCompressedShadVectorArray;
        CSerializedColTriangle *m_pShadTriangleArray;
        uint16 *m_pShadEdges;
        CColModelFile() {}
    };

    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(size + sizeof(CCollisionData));
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    // the file's pointers are offsets from the record's size field, 28 bytes before CColModelFile: the size, the
    // model's name and its index
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;
    colModel.m_pColData->m_nNoOfShadTriangles = colModelFile.m_nNoOfShadTriangles;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = CSerializedColTriangle::Fixup(
            (CSerializedColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset),
            colModelFile.m_nNoOfTriangles);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    if (colModelFile.m_pShadTriangleArray)
        colModel.m_pColData->m_pShadTriangleArray = CSerializedColTriangle::Fixup(
            (CSerializedColTriangle *)((u_native)colModelFile.m_pShadTriangleArray + ptrOffset),
            colModelFile.m_nNoOfShadTriangles);
    else
        colModel.m_pColData->m_pShadTriangleArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
        colModel.m_pColData->m_pTriCompressedVectorArray = TranslationCollisionVectorFixup(
            (CompressedVector *)((u_native)colModelFile.m_pTriCompressedVectorArray + ptrOffset),
            colModel.m_pColData->GetNoVectors());
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriCompressedShadVectorArray)
        colModel.m_pColData->m_pTriCompressedShadVectorArray = TranslationCollisionVectorFixup(
            (CompressedVector *)((u_native)colModelFile.m_pTriCompressedShadVectorArray + ptrOffset),
            colModel.m_pColData->GetNoShadVectors());
    else
        colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;

    if (colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray &&
        colModelFile.m_nNoOfShadTriangles > 0)
        colModel.m_pColData->m_hasShadowTris = true;
    else
        colModel.m_pColData->m_hasShadowTris = false;

    colModel.m_pColData->m_modelSec = (int32 *)((u_native)colModelFile.m_pTriangleArray + ptrOffset - sizeof(int32));

    if (colModel.m_pColData->m_hasShadowTris)
        colModel.m_pColData->m_nNoOfShadTriangleVerts = GetNumOfShadTriangleVerts(*colModel.m_pColData);
    else
        colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_useSingleAlloc = true;
    colModel.m_deleteUncompressed = true;
}

void CFileLoader::LoadCollisionModelVer3(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        uint8 m_hasShadowTris : 1;
        fakePtr m_pSphereArray;
        fakePtr m_pBoxArray;
        fakePtr m_pLineArray;
        fakePtr m_pTriCompressedVectorArray;
        fakePtr m_pTriangleArray;
        fakePtr m_pTrianglePlaneArray;
        int32 m_nNoOfShadTriangles;
        fakePtr m_pTriCompressedShadVectorArray;
        fakePtr m_pShadTriangleArray;
        CColModelFile() {}
    };

    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    uint8 val = *((uint8 *)&colModelFile.m_level + 1);
    // BitfieldError gets the original's file name and line numbers
    // clang-format off
#line 1122 "../Core/FileLoader.cpp"
    SET_BITFIELD(colModelFile.m_useDisksNotLines, GetEndianBitfield(val,0x1,0))
    SET_BITFIELD(colModelFile.m_hasCollisionVolumes, GetEndianBitfield(val,0x1,1))
    SET_BITFIELD(colModelFile.m_useSingleAlloc, GetEndianBitfield(val,0x1,2))
    SET_BITFIELD(colModelFile.m_useColModelSections, GetEndianBitfield(val,0x1,3))
    SET_BITFIELD(colModelFile.m_hasShadowTris, GetEndianBitfield(val,0x1,4))
    // clang-format on

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    // our object has no DWARF for pAllocedData: it's declared after the #line above, and clang 5 drops a local whose
    // scope is another file's (a DILexicalBlockFile). The original declares it here too (line 1155, after val)
    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(size + sizeof(CCollisionData));
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    // the file's pointers are offsets from the record's size field, 28 bytes before CColModelFile: the size, the
    // model's name and its index
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;
    colModel.m_pColData->m_nNoOfShadTriangles = colModelFile.m_nNoOfShadTriangles;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)(colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)(colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)(colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = CSerializedColTriangle::Fixup(
            (CSerializedColTriangle *)(colModelFile.m_pTriangleArray + ptrOffset), colModelFile.m_nNoOfTriangles);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    if (colModelFile.m_pShadTriangleArray)
        colModel.m_pColData->m_pShadTriangleArray =
            CSerializedColTriangle::Fixup((CSerializedColTriangle *)(colModelFile.m_pShadTriangleArray + ptrOffset),
                                          colModelFile.m_nNoOfShadTriangles);
    else
        colModel.m_pColData->m_pShadTriangleArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
        colModel.m_pColData->m_pTriCompressedVectorArray =
            TranslationCollisionVectorFixup((CompressedVector *)(colModelFile.m_pTriCompressedVectorArray + ptrOffset),
                                            colModel.m_pColData->GetNoVectors());
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriCompressedShadVectorArray)
        colModel.m_pColData->m_pTriCompressedShadVectorArray = TranslationCollisionVectorFixup(
            (CompressedVector *)(colModelFile.m_pTriCompressedShadVectorArray + ptrOffset),
            colModel.m_pColData->GetNoShadVectors());
    else
        colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;

    colModel.m_pColData->m_modelSec = (int32 *)(colModelFile.m_pTriangleArray + ptrOffset - sizeof(int32));

    if (colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray &&
        colModelFile.m_nNoOfShadTriangles > 0)
        colModel.m_pColData->m_hasShadowTris = true;
    else
        colModel.m_pColData->m_hasShadowTris = false;

    if (colModel.m_pColData->m_hasShadowTris)
        colModel.m_pColData->m_nNoOfShadTriangleVerts = GetNumOfShadTriangleVerts(*colModel.m_pColData);
    else
        colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_useSingleAlloc = true;
    colModel.m_deleteUncompressed = true;
}

void CFileLoader::LoadCollisionModelVer2(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        fakePtr m_pSphereArray;
        fakePtr m_pBoxArray;
        fakePtr m_pLineArray;
        fakePtr m_pTriCompressedVectorArray;
        fakePtr m_pTriangleArray;
        fakePtr m_pTrianglePlaneArray;
        CColModelFile() {}
    };

    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    uint8 *val = (uint8 *)&colModelFile.m_level + 1;
    // clang-format off
#line 1311 "../Core/FileLoader.cpp"
    SET_BITFIELD(colModelFile.m_hasCollisionVolumes, GetEndianBitfield(*val,0x1,1))
    SET_BITFIELD(colModelFile.m_useSingleAlloc, GetEndianBitfield(*val,0x1,2))
    SET_BITFIELD(colModelFile.m_useColModelSections, GetEndianBitfield(*val,0x1,3))
    // clang-format on

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(size + sizeof(CCollisionData));
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    // the file's pointers are offsets from the record's size field, 28 bytes before CColModelFile: the size, the
    // model's name and its index
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_hasShadowTris = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)(colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)(colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)(colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = CSerializedColTriangle::Fixup(
            (CSerializedColTriangle *)(colModelFile.m_pTriangleArray + ptrOffset), colModelFile.m_nNoOfTriangles);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
        colModel.m_pColData->m_pTriCompressedVectorArray =
            TranslationCollisionVectorFixup((CompressedVector *)(colModelFile.m_pTriCompressedVectorArray + ptrOffset),
                                            colModel.m_pColData->GetNoVectors());
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    colModel.m_pColData->m_modelSec = (int32 *)(colModelFile.m_pTriangleArray + ptrOffset - sizeof(int32));

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_pColData->m_hasShadowTris = false;
    colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;
    colModel.m_pColData->m_pShadTriangleArray = NULL;
    colModel.m_pColData->m_nNoOfShadTriangles = 0;

    colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_useSingleAlloc = true;
    colModel.m_deleteUncompressed = true;
}

void CFileLoader::LoadCollisionModel(uint8 *p, CColModel &colModel, const char *pColModelName)
{
    int32 i;
    int32 index;
    int32 numDodgyTris = 0;  // unused
    int32 numDodgyTris2 = 0;  // unused

    // as in LoadBoundingBox
    colModel.GetBoundSphere().m_fRadius = *(float *)p;
    p += sizeof(float);
    colModel.GetBoundSphere().m_vecCentre = *(CVector *)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMin = *(CVector *)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMax = *(CVector *)p;
    p += sizeof(CVector);

    CCollisionData *pColData = new CCollisionData;
    colModel.m_pColData = pColData;

    pColData->m_nNoOfSpheres = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfSpheres > 0)
    {
        if (pColData->m_pSphereArray)
            RwFree(pColData->m_pSphereArray);
        pColData->m_pSphereArray = (CColSphere *)CMemoryMgr::Malloc(pColData->m_nNoOfSpheres * sizeof(CColSphere));

        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            FileColSphere *pSphere = (FileColSphere *)p;
            pColData->m_pSphereArray[i].Set(pSphere->radius, pSphere->centre, pSphere->surfaceType, pSphere->pieceType,
                                            pSphere->lighting);
            p += sizeof(FileColSphere);
        }
    }
    else
    {
        pColData->m_pSphereArray = NULL;
    }

    pColData->m_nNoOfLines = *(int32 *)p;
    p += sizeof(int32);
    // the lines (two CVectors each) are skipped: the game keeps none
    if (pColData->m_nNoOfLines > 0)
    {
        for (i = 0; i < pColData->m_nNoOfLines; i++)
            p += 2 * sizeof(CVector);
    }
    else
    {
        pColData->m_pLineArray = NULL;
    }
    pColData->m_nNoOfLines = 0;
    pColData->m_pLineArray = NULL;

    pColData->m_nNoOfBoxes = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfBoxes > 0)
    {
        if (pColData->m_pBoxArray)
            RwFree(pColData->m_pBoxArray);
        pColData->m_pBoxArray = (CColBox *)CMemoryMgr::Malloc(pColData->m_nNoOfBoxes * sizeof(CColBox));

        for (i = 0; i < pColData->m_nNoOfBoxes; i++)
        {
            FileColBox *pBox = (FileColBox *)p;
            pColData->m_pBoxArray[i].Set(pBox->min, pBox->max, pBox->surfaceType, pBox->pieceType, pBox->lighting);
            p += sizeof(FileColBox);
        }
    }
    else
    {
        pColData->m_pBoxArray = NULL;
    }

    int32 nNoOfTriangleVectors = *(int32 *)p;
    p += sizeof(int32);
    if (nNoOfTriangleVectors > 0)
    {
        if (pColData->m_pTriCompressedVectorArray)
            RwFree(pColData->m_pTriCompressedVectorArray);
        pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)CMemoryMgr::Malloc(nNoOfTriangleVectors * sizeof(CompressedVector));

        for (i = 0; i < nNoOfTriangleVectors; i++)
        {
            CompressTranslationVector(pColData->m_pTriCompressedVectorArray[i], *(CVector *)p);
            p += sizeof(CVector);
        }
    }
    else
    {
        pColData->m_pTriCompressedVectorArray = NULL;
    }

    pColData->m_nNoOfTriangles = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfTriangles > 0)
    {
        if (pColData->m_pTriangleArray)
            RwFree(pColData->m_pTriangleArray);
        pColData->m_pTriangleArray =
            (CColTriangle *)CMemoryMgr::Malloc(pColData->m_nNoOfTriangles * sizeof(CColTriangle));

        index = 0;
        for (i = 0; i < pColData->m_nNoOfTriangles; i++)
        {
            FileColTriangle *pTri = (FileColTriangle *)p;
            pColData->m_pTriangleArray[index].Set(pTri->indices[0], pTri->indices[1], pTri->indices[2],
                                                  pTri->surfaceType, pTri->lighting);
            index++;
            p += sizeof(FileColTriangle);
        }
        pColData->m_nNoOfTriangles = index;
    }
    else
    {
        pColData->m_pTriangleArray = NULL;
    }

    pColData->m_hasShadowTris = false;
    pColData->m_pTriCompressedShadVectorArray = NULL;
    pColData->m_pShadTriangleArray = NULL;
    colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    if (pColData->m_nNoOfSpheres != 0 || pColData->m_nNoOfBoxes != 0 || pColData->m_nNoOfTriangles != 0)
        colModel.m_hasCollisionVolumes = true;
}

CEntity *CFileLoader::LoadObjectInstance(const char *pLine)
{
    char name[21];
    CFileObjectInstance objectInstance;

    sscanf(pLine, "%d %s %d %f %f %f %f %f %f %f %d", &objectInstance.instanceIndex, name,
           &objectInstance.areaCodeAndFlags, &objectInstance.posx, &objectInstance.posy, &objectInstance.posz,
           &objectInstance.quatx, &objectInstance.quaty, &objectInstance.quatz, &objectInstance.quatw,
           &objectInstance.lodIndex);

    return LoadObjectInstance(&objectInstance, name);
}

// m_flagVal's bit 0 is high_priority, bit 1 ignore_population_limit (CreateCarGenerator's parameters)
void CFileLoader::LoadCarGenerator(CFileCarGenerator *pFileCarGen, int32 level)
{
    Int32 indexNew = CTheCarGenerators::CreateCarGenerator(
        pFileCarGen->m_x, pFileCarGen->m_y, pFileCarGen->m_z, pFileCarGen->m_r * 180.0f / PI, pFileCarGen->m_modelID,
        pFileCarGen->m_col1, pFileCarGen->m_col2, pFileCarGen->m_flagVal & 1, pFileCarGen->m_alarmChance,
        pFileCarGen->m_lockedChance, pFileCarGen->m_minDelay, pFileCarGen->m_maxDelay, level,
        pFileCarGen->m_flagVal & 2);

    if (indexNew >= 0)
    {
        CCarGenerator *p_cargen = CTheCarGenerators::GetCarGenerator(indexNew);
        p_cargen->SwitchOn();
    }
}

CEntity *CFileLoader::LoadObjectInstance(CFileObjectInstance *pObject, const char *pName)
{
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(pObject->instanceIndex);

    if (pModel == NULL)
        return NULL;

    // fixes for three instances in the map data, picked by model and position
    if (pObject->instanceIndex == 791 && fabs(pObject->posx - -607.875f) < 0.01f)
        pObject->posz -= 2.0f;
    else if (pObject->instanceIndex == 10442 && fabs(pObject->posx - -2573.1797f) < 0.01f)
        pObject->posz -= 0.2f;
    else if (pObject->instanceIndex == 17886 && fabs(pObject->posx - 2264.039f) < 0.01f)
        pObject->posx += 2.0f;

    CEntity *pEntity;

    if (pModel->IsDynamic())
    {
        pEntity = new CDummyObject;
        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);
        if (CGlass::IsObjectGlass(pEntity) && !CGlass::GlassObjectKeepsOwnModel(pEntity))
            pEntity->m_nFlags.bIsVisible = false;
    }
    else
    {
        if (pModel->GetModelType() == MI_TYPE_CLUMP && (pModel->GetFlags() & MI_CLUMP_IS_ANIMATED))
            pEntity = new CAnimatedBuilding;
        else
            pEntity = new CBuilding;

        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);

        if (pModel->GetDontCastShadowsOn())
            pEntity->m_nFlags.bDontCastShadowsOn = true;
        if (pModel->GetLodDistanceUnscaled() < 2.0f)
            pEntity->m_nFlags.bIsVisible = false;
    }

    if (CMaths::Abs(pObject->quatx) > 0.05f || CMaths::Abs(pObject->quaty) > 0.05f ||
        ((pObject->aaf.flags & CFileObjectInstance::FLAG_FULLMATRIX) && pObject->quatx != 0.0f &&
         pObject->quaty != 0.0f))
    {
        pObject->quatx = -pObject->quatx;
        pObject->quaty = -pObject->quaty;
        pObject->quatz = -pObject->quatz;
        pEntity->AllocateStaticMatrix();
        pEntity->GetMatrix().SetRotate(CQuaternion(pObject->quatx, pObject->quaty, pObject->quatz, pObject->quatw));
    }
    else
    {
        if (pObject->quatz < 0.0f)
            pEntity->SetHeading(2.0f * CMaths::ACos(pObject->quatw));
        else
            pEntity->SetHeading(-2.0f * CMaths::ACos(pObject->quatw));
    }

    pEntity->SetPosition(pObject->posx, pObject->posy, pObject->posz);

    if (pObject->aaf.flags & CFileObjectInstance::FLAG_UNDERWATER)
        pEntity->m_nFlags.bUnderwater = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNEL)
        pEntity->m_nFlags.bTunnel = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNELTRANSITION)
        pEntity->m_nFlags.bTunnelTransition = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_LOWPRIORITY)
        pEntity->SetIsUnimportantStream(true);

    pEntity->SetAreaCode(pObject->aaf.areacode);
    pEntity->SetLodIndex(pObject->lodIndex);

    if (pObject->instanceIndex == MI_TRAINCROSSING)
    {
        pEntity->GetMatrix();
        pEntity->AllocateStaticMatrix();
        CObject::SetMatrixForTrainCrossing(&pEntity->GetMatrix(), PI * 0.43f);
    }

    if (CModelInfo::GetModelInfo(pEntity->GetModelIndex())->HasColModel())
    {
        CColModel &colModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel();
        if (!colModel.m_hasCollisionVolumes)
            pEntity->SetUsesCollision(false);
        else if (colModel.GetLevel() != 0)
            CColStore::GetBoundingBox(colModel.GetLevel()) += pEntity->GetBoundRect();

        if (pEntity->GetPosition().z + pModel->GetBoundingBox().GetBoundBoxMin().z < 0.0f)
            pEntity->m_nFlags.bUnderwater = true;
    }

    return pEntity;
}

// compressed vectors are fixed point: positions in 1/128ths, normals in 1/4096ths
CollisionVector *TranslationCollisionVectorFixup(CompressedVector *v, int num)
{
    CollisionVector *ret = (CollisionVector *)malloc(num * sizeof(CollisionVector));
    for (int i = 0; i < num; i++)
    {
        ret[i].x = v[i].x / 128.0f;
        ret[i].y = v[i].y / 128.0f;
        ret[i].z = v[i].z / 128.0f;
    }
    return ret;
}

CollisionVector *NormalCollisionVectorFixup(CompressedVector *v, int num)
{
    CollisionVector *ret = (CollisionVector *)malloc(num * sizeof(CollisionVector));
    for (int i = 0; i < num; i++)
    {
        ret[i].x = v[i].x / 4096.0f;
        ret[i].y = v[i].y / 4096.0f;
        ret[i].z = v[i].z / 4096.0f;
    }
    return ret;
}

CColTriangle *CSerializedColTriangle::Fixup(CSerializedColTriangle *fromArray, int num)
{
    CColTriangle *ret = (CColTriangle *)malloc(num * sizeof(CColTriangle));
    for (int i = 0; i < num; i++)
    {
        ret[i].m_nIndex1 = fromArray[i].m_nIndex1;
        ret[i].m_nIndex2 = fromArray[i].m_nIndex2;
        ret[i].m_nIndex3 = fromArray[i].m_nIndex3;
        ret[i].m_nSurfaceType = fromArray[i].m_nSurfaceType;
        ret[i].m_nLighting = fromArray[i].m_nLighting;
    }
    return ret;
}

CColTrianglePlane *CSerializedColTrianglePlane::Fixup(CSerializedColTrianglePlane *fromArray, int num)
{
    CColTrianglePlane *ret = (CColTrianglePlane *)malloc(num * sizeof(CColTrianglePlane));
    for (int i = 0; i < num; i++)
    {
        ret[i].m_compressedNormal.x = DecompressNormalFloat(fromArray[i].m_compressedNormal.x);
        ret[i].m_compressedNormal.y = DecompressNormalFloat(fromArray[i].m_compressedNormal.y);
        ret[i].m_compressedNormal.z = DecompressNormalFloat(fromArray[i].m_compressedNormal.z);
        ret[i].m_compressedNormalOffset = fromArray[i].m_compressedNormalOffset;
        ret[i].m_nPrincipalAxis = fromArray[i].m_nPrincipalAxis;
    }
    return ret;
}
