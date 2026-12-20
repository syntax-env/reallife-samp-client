#include "ClothesBuilder.h"
#include "OctTree.h"
#include "clothes.h"
#include "../Core/Directory.h"
#include "../Core/KeyGen.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#include "../Maths/Maths.h"
#include "../../RWMBR/SDK/src/plcore/babinary.h"
#include "../Renderer/color.h"
#include "../../RWMBR/SDK/src/baimage.h"
#include "../../RWMBR/SDK/src/baimras.h"
#include "../../RWMBR/SDK/src/baraster.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include "../../RWMBR/SDK/tool/png/rtpng.h"
#include <stdio.h>
#include <string.h>
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define CLOTHES_MAX_BONES 64  // gBoneIndices' bones per model, -1 ending a shorter list
#define IGNORE_LIST_EMPTY 0xffffffff  // an unused slot of the texture ignore list

// defined in win/osw.cpp, FrontEnd/MobileMenu.cpp, RwStuff/NodeNamePlugin.cpp and driver/mbr/baintogl.cpp; which
// headers declare them is unconfirmed
extern "C" int PC_Scratch[16384];
bool UseHiDetailPlayer();
const char *GetFrameNodeName(RwFrame *pFrame);
void RwRasterSetKeepCPU(bool keep);

typedef struct
{
    uint8 b0;
    uint8 b1;
    uint8 b2;
    uint8 b3;
} BoneIndices;

struct ClothesID
{
    const char *name;
    uint32 key;
};

const char *torsoDffName = "torso";
const char *headDffName = "head";
const char *handsDffName = "hands";
const char *legsDffName = "legs";
const char *feetDffName = "feet";
const char *torsoTxdName = "player_torso";
const char *legsTxdName = "player_legs";
const char *faceTxdName = "player_face";
const char *feetTxdName = "player_feet";
const char *torsoTex = "torso";
const char *fatTorsoTex = "torso_fat";
const char *rippedTorsoTex = "torso_ripped";
const char *legsTex = "legs";
const char *fatLegsTex = "legs_fat";
const char *rippedLegsTex = "legs_ripped";
const char *faceTex = "face";
const char *fatFaceTex = "face_fat";
// each clothes model's texture name, by ePlayerClothesModels (the hands use the torso's)
const char *clothesTextureNames[CLOTHES_MAX_MODELS] = {"torso",    "head",  "torso",   "legs", "feet",
                                                       "necklace", "watch", "glasses", "hat",  "extra1"};

static COctTreeBase gOctTree;
static char directoryBuffer[17600];
static CDirectory gPlayerImageDir;

// each clothes model's bone IDs (StoreBoneArray), -1 after the last one
int16 gBoneIndices[CLOTHES_MAX_MODELS][CLOTHES_MAX_BONES];

const CPedClothesDesc *CClothesBuilder::ms_pOldClothesState;
bool CClothesBuilder::ms_ratiosHaveChanged = true;
bool CClothesBuilder::ms_geometryHasChanged = true;
bool CClothesBuilder::ms_textureHasChanged = true;

void WriteRaster(RwRaster *pRaster, const char *pFilename)
{
    RwImage *pImage = RwImageCreate(RwRasterGetWidth(pRaster), RwRasterGetHeight(pRaster), pRaster->depth);
    RwImageAllocatePixels(pImage);
    RwImageSetFromRaster(pImage, pRaster);
    RtPNGImageWrite(pImage, pFilename);
    RwImageDestroy(pImage);
}

void CClothesBuilder::LoadCdDirectory()
{
    gPlayerImageDir.Init(550, directoryBuffer);
    gPlayerImageDir.ReadDirFile("TEXDB\\PLAYER.IMG");
}

void CClothesBuilder::RequestGeometry(int32 index, uint32 key)
{
    uint32 posn, size;
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);

    pModelInfo->SetHasComplexHierarchy(true);
    key = CKeyGen::AppendStringToKey(key, ".DFF");
    gPlayerImageDir.FindItem(key, posn, size);
    CStreaming::RequestFile(index, posn, size, CClothes::ms_clothesImageId, STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
}

static void WorkOutRatios(CPedClothesDesc &clothesDesc, float &normal, float &fatness, float &strength)
{
    float fatStat = clothesDesc.GetFatStat();
    float muscleStat = CStats::GetStatValue(BODY_MUSCLE);

    fatStat -= 200.0f;

    if (muscleStat < 0.0f)
        muscleStat = 0.0f;

    if (fatStat < 0.0f)
        fatStat = 0.0f;

    // `>= 0.0f`, not `< 0.0f` with the arms swapped: InstSimplify threads a `fatStat < 0.0f` through the clamp's select
    // (the same compare as its condition) and folds it, so only 800 would be left; the original keeps the test.
    if (fatStat >= 0.0f)
        fatness = fatStat / 800.0f;
    else
        fatness = fatStat / 1600.0f;
    strength = muscleStat / 1000.0f;

    if (fatness > 1.0f)
        fatness = 1.0f;

    if (strength > 1.0f)
        strength = 1.0f;

    normal = 1.0f - (fatness + strength);
    if (fatness + strength > 1.0f)
    {
        float total = fatness + strength;
        fatness /= total;
        strength /= total;
        normal = 0.0f;
    }
}

static RpAtomic *InstanceAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpAtomicInstance(pAtomic);
    return pAtomic;
}

RpClump *PreInstanceClump(RpClump *pClump)
{
    RwFrame *pFrame = RpClumpGetFrame(pClump);

    CStreaming::FlushChannels();

    RwV3d vec = {0.0f, 0.0f, 0.0f};
    RwFrameScale(pFrame, &vec, rwCOMBINEREPLACE);

    RwCameraBeginUpdate(Scene.camera);
    RpClumpForAllAtomics(pClump, InstanceAtomicCB, NULL);
    RwCameraEndUpdate(Scene.camera);

    RwStream *pPreInstStream;
    RwMemory BufferData;
    BufferData.start = (RwUInt8 *)CStreaming::GetStreamingBuffer();
    BufferData.length = CStreaming::GetStreamingBufferSize() << 12;
    pPreInstStream = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMAPPEND, &BufferData);
    if (pPreInstStream)
    {
        pPreInstStream->Type.memory.position = 0;
        RpClumpStreamWrite(pClump, pPreInstStream);
        RwStreamClose(pPreInstStream, &BufferData);
    }
    RpClumpDestroy(pClump);

    pPreInstStream = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &BufferData);
    pClump = NULL;
    if (pPreInstStream)
    {
        if (RwStreamFindChunk(pPreInstStream, rwID_CLUMP, NULL, NULL))
            pClump = RpClumpStreamRead(pPreInstStream);
        RwStreamClose(pPreInstStream, NULL);
    }
    return pClump;
}

static RwTexture *RemoveTexturesCB(RwTexture *pTexture, void *data)
{
    RwTexDictionaryRemoveTexture(pTexture);
    RwTextureDestroy(pTexture);
    return pTexture;
}

void CClothesBuilder::PreprocessClothesDesc(CPedClothesDesc &clothesDesc, bool bCutscene)
{
    int32 i, k, j;
    uint32 ignoreList[8];
    bool ignoreListState[8];
    uint32 key;
    uint32 replace;
    uint32 tex;
    int32 comp;

    for (i = 0; i < 8; i++)
        ignoreList[i] = IGNORE_LIST_EMPTY;

    i = 0;
    while (i < CClothes::ms_numRuleTags)
    {
        int32 rule = CClothes::ms_clothesRules[i++];
        comp = -1;

        switch (rule)
        {
        case IGNORE_ADD:
            for (k = 0; k < 8; k++)
            {
                if (ignoreList[k] == IGNORE_LIST_EMPTY)
                {
                    ignoreList[k] = CClothes::ms_clothesRules[i++];
                    ignoreListState[k] = true;
                    break;
                }
            }
            break;

        case IGNORE_REMOVE:
            key = CClothes::ms_clothesRules[i++];
            for (k = 0; k < 8; k++)
            {
                if (ignoreList[k] == key)
                {
                    ignoreList[k] = IGNORE_LIST_EMPTY;
                    ignoreListState[k] = true;
                    break;
                }
            }
            break;

        case EXCLUSIVE_ADD:
            for (k = 0; k < 8; k++)
            {
                if (ignoreList[k] == IGNORE_LIST_EMPTY)
                {
                    ignoreList[k] = CClothes::ms_clothesRules[i++];
                    ignoreListState[k] = false;
                    break;
                }
            }
            break;

        case EXCLUSIVE_REMOVE:
            key = CClothes::ms_clothesRules[i++];
            for (k = 0; k < 8; k++)
            {
                if (ignoreList[k] == key)
                {
                    ignoreList[k] = IGNORE_LIST_EMPTY;
                    ignoreListState[k] = false;
                    break;
                }
            }
            break;

        case CUTSCENE_REPLACE:
            key = CClothes::ms_clothesRules[i++];
            replace = CClothes::ms_clothesRules[i++];
            break;

        case CLOTHES_REPLACE:
            key = CClothes::ms_clothesRules[i++];
            comp = CClothes::ms_clothesRules[i++];
            replace = CClothes::ms_clothesRules[i++];
            tex = CClothes::ms_clothesRules[i++];
            break;

        case CLOTHES_TEXTURE:
            key = CClothes::ms_clothesRules[i++];
            tex = CClothes::ms_clothesRules[i++];
            break;

        case HIDE_CLOTHES:
            key = CClothes::ms_clothesRules[i++];
            comp = CClothes::ms_clothesRules[i++];
            break;
        }

        for (j = 0; j < CLOTHES_MAX_MODELS; j++)
        {
            bool bIgnore = false;
            int32 compToChange = comp == -1 ? j : comp;

            for (k = 0; k < 8; k++)
            {
                if (ignoreList[k] != IGNORE_LIST_EMPTY &&
                    (clothesDesc.GetModel(compToChange) == ignoreList[k]) == ignoreListState[k])
                {
                    bIgnore = true;
                    break;
                }
            }
            if (bIgnore)
                continue;

            switch (rule)
            {
            case CUTSCENE_REPLACE:
                if (bCutscene == true)
                {
                    if (clothesDesc.GetModel(j) == key)
                    {
                        clothesDesc.SetModel(replace, j);
                    }
                }
                break;
            case CLOTHES_REPLACE:
                if (clothesDesc.GetModel(j) == key)
                {
                    if (comp != CLOTHES_HANDS)
                    {
                        if (tex == 0)
                            tex = clothesDesc.GetTexture(CClothes::GetDependentTexture(comp));
                        if (replace == 0)
                            replace = clothesDesc.GetModel(comp);
                        clothesDesc.SetTextureAndModel(tex, replace, CClothes::GetDependentTexture(comp));
                    }
                    else
                        clothesDesc.SetModel(replace, CLOTHES_HANDS);
                }
                break;
            case CLOTHES_TEXTURE:
                if (clothesDesc.GetModel(j) == key)
                    clothesDesc.SetTextureAndModel(tex, key, CClothes::GetDependentTexture(j));
                break;
            case HIDE_CLOTHES:
                if (clothesDesc.GetModel(j) == key)
                    clothesDesc.SetModel((uint32)0, comp);
                break;
            }
        }
    }
}

RpClump *CClothesBuilder::CreateSkinnedClump(RpClump *pBones, RwTexDictionary *pTxd, CPedClothesDesc &clothesDesc,
                                             const CPedClothesDesc *pOldClothesDesc, bool bCutsceneVersion)
{
    RpMaterial *materialArray[CLOTHES_MAX_MODELS];
    RpGeometry *geomArray[CLOTHES_MAX_MODELS];
    float normal, fatness, strength;
    CPedClothesDesc clothesDescCopy;

    LoadCdDirectory();

    if (clothesDesc.GetModel(CLOTHES_SHIRT) == 0)
        clothesDesc.SetModel(torsoDffName, CLOTHES_SHIRT);
    if (clothesDesc.GetModel(CLOTHES_HEAD) == 0)
        clothesDesc.SetModel(headDffName, CLOTHES_HEAD);
    if (clothesDesc.GetModel(CLOTHES_HANDS) == 0)
        clothesDesc.SetModel(handsDffName, CLOTHES_HANDS);
    if (clothesDesc.GetModel(CLOTHES_TROUSERS) == 0)
        clothesDesc.SetModel(legsDffName, CLOTHES_TROUSERS);
    if (clothesDesc.GetModel(CLOTHES_SHOES) == 0)
        clothesDesc.SetModel(feetDffName, CLOTHES_SHOES);

    ms_pOldClothesState = pOldClothesDesc;
    if (pOldClothesDesc == NULL)
    {
        ms_ratiosHaveChanged = true;
        ms_geometryHasChanged = true;
        ms_textureHasChanged = true;
    }
    else
    {
        ms_geometryHasChanged = false;
        ms_textureHasChanged = false;
        if (clothesDesc.GetFatStat() != pOldClothesDesc->GetFatStat() ||
            clothesDesc.GetStrengthStat() != pOldClothesDesc->GetStrengthStat())
        {
            ms_ratiosHaveChanged = true;
            ms_geometryHasChanged = true;
        }
        else
            ms_ratiosHaveChanged = false;

        for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
        {
            if (clothesDesc.GetModel(i) != pOldClothesDesc->GetModel(i))
            {
                ms_geometryHasChanged = true;
                break;
            }
        }
        for (int32 i = 0; i < CLOTHES_MAX_TEXTURES; i++)
        {
            if (clothesDesc.GetTexture(i) != pOldClothesDesc->GetTexture(i))
            {
                ms_textureHasChanged = true;
                break;
            }
        }
    }

    if (!ms_ratiosHaveChanged && !ms_geometryHasChanged && !ms_textureHasChanged)
        return NULL;

    clothesDescCopy = clothesDesc;
    PreprocessClothesDesc(clothesDescCopy, bCutsceneVersion);
    WorkOutRatios(clothesDescCopy, normal, fatness, strength);

    if ((ms_textureHasChanged || ms_ratiosHaveChanged) && !bCutsceneVersion)
    {
        RwTexDictionaryForAllTextures(pTxd, RemoveTexturesCB, NULL);
        ConstructTextures(pTxd, clothesDescCopy.GetTextureKeyArray(), normal, fatness, strength);
    }

    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        RwTexture *pTexture = RwTexDictionaryFindNamedTexture(pTxd, clothesTextureNames[i]);
        if (pTexture)
        {
            CRGBA white(255, 255, 255, 255);
            materialArray[i] = RpMaterialCreate();
            RpMaterialSetColor(materialArray[i], (RwRGBA *)&white);
            RpMaterialSetTexture(materialArray[i], pTexture);
        }
        else
            materialArray[i] = NULL;
    }

    ConstructGeometryArray(geomArray, clothesDescCopy.GetModelKeyArray(), normal, fatness, strength);

    RpAtomic *pBoneAtomic = GETATOMICFROMCLUMP(pBones);
    RpGeometry *pBoneGeometry = RpAtomicGetGeometry(pBoneAtomic);
    RpSkin *pBoneSkin = RpSkinGeometryGetSkin(pBoneGeometry);
    RpHAnimHierarchy *pBoneHier = RpSkinAtomicGetHAnimHierarchy(pBoneAtomic);

    RpGeometry *pGeometry;
    RwMatrixWeights *pWeights;
    uint32 *pIndices;
    ConstructGeometryAndSkinArrays(pBoneHier, &pGeometry, &pWeights, &pIndices, CLOTHES_MAX_MODELS, geomArray,
                                   materialArray);

    int32 numVerts = pGeometry->numVertices;
    int32 numTris;
    int32 numBones = RpSkinGetNumBones(pBoneSkin);
    RpSkin *pSkin =
        RpSkinCreate(numVerts, numBones, pWeights, pIndices, (RwMatrixTag *)RpSkinGetSkinToBoneMatrices(pBoneSkin));
    RpSkinGeometrySetSkin(pGeometry, pSkin);
    DestroySkinArrays(pWeights, pIndices);

    RpHAnimHierarchy *pHier = RpHAnimHierarchyCreateFromHierarchy(pBoneHier, (RpHAnimHierarchyFlag)pBoneHier->flags,
                                                                  pBoneHier->currentAnim->maxInterpKeyFrameSize);
    RwFrame *pFrame = RwFrameCreate();
    RpHAnimFrameSetHierarchy(pFrame, pHier);

    RpAtomic *pAtomic = RpAtomicCreate();
    RpAtomicSetGeometry(pAtomic, pGeometry, 0);
    RpSkinAtomicSetHAnimHierarchy(pAtomic, pHier);
    RpAtomicSetFrame(pAtomic, pFrame);
    RpSkinAtomicSetType(pAtomic, rpSKINTYPEGENERIC);

    RwFrame *pParentFrame = RwFrameCreate();
    RwFrameAddChild(pParentFrame, pFrame);

    RpClump *pClump = RpClumpCreate();
    RpClumpSetFrame(pClump, pParentFrame);
    RpClumpAddAtomic(pClump, pAtomic);
    RpGeometryDestroy(pGeometry);  // only drops this function's reference: the atomic keeps the geometry

    uint32 geomFlags = RpGeometryGetFlags(pGeometry);
    RpGeometrySetFlags(pGeometry, geomFlags | rpGEOMETRYPOSITIONS);

    RwTexDictionarySetCurrent(pTxd);

    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        if (geomArray[i])
            RpGeometryDestroy(geomArray[i]);
        if (materialArray[i])
            RpMaterialDestroy(materialArray[i]);
    }
    return pClump;
}

void CClothesBuilder::ReleaseGeometry(int32 num)
{
    // the clothes models' streaming slots (ConstructGeometryArray)
    while (num--)
        CStreaming::SetModelIsDeletable(num + MODEL_CLOTHES01);
}

void AddPlayerTexture(RwTexDictionary *pTargetTxd, RwTexture *pTexture)
{
    RwTexDictionaryAddTexture(pTargetTxd, pTexture);
}

void CClothesBuilder::ConstructTextures(RwTexDictionary *pTargetTxd, uint32 *pTextureKeys, float normal, float fatness,
                                        float strength)
{
    int32 i;
    RwTexture *pTattoos = NULL;

    for (i = CLOTHES_TEX_TATTOOS1; i <= CLOTHES_TEX_TATTOOS9; i++)
        pTattoos = PutOnClothes(pTattoos, GetClothesTexture(pTextureKeys[i], NULL), true);

    int32 legsTxdIndex;
    int32 faceTxdIndex;
    int32 feetTxdIndex;

    if (fatness < 0.0f)
    {
        normal += fatness;
        fatness = 0.0f;
    }

    RwTexture *pTexture;

    // torso
    RwTexture *pNormal = GetClothesTexture(CKeyGen::GetUppercaseKey(torsoTxdName), torsoTex);
    RwTexture *pFat = GetClothesTexture(CKeyGen::GetUppercaseKey(torsoTxdName), fatTorsoTex);
    RwTexture *pRipped = GetClothesTexture(CKeyGen::GetUppercaseKey(torsoTxdName), rippedTorsoTex);
    pTexture = CopyTexture(pNormal);
    if (pTattoos)
    {
        BlendTextures(pTexture, pFat, pRipped, normal, fatness, strength, 0, pTattoos);
        RwTextureDestroy(pTattoos);
    }
    else
        BlendTextures(pTexture, pFat, pRipped, normal, fatness, strength, 0);
    PutOnClothes(pTexture, GetClothesTexture(pTextureKeys[CLOTHES_TEX_SHIRT], NULL), false);
    RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_SHIRT]);
    AddPlayerTexture(pTargetTxd, pTexture);

    // legs
    pNormal = GetClothesTexture(CKeyGen::GetUppercaseKey(legsTxdName), legsTex);
    pFat = GetClothesTexture(CKeyGen::GetUppercaseKey(legsTxdName), fatLegsTex);
    pRipped = GetClothesTexture(CKeyGen::GetUppercaseKey(legsTxdName), rippedLegsTex);
    pTexture = CopyTexture(pNormal);
    BlendTextures(pTexture, pFat, pRipped, normal, fatness, strength, 0);
    PutOnClothes(pTexture, GetClothesTexture(pTextureKeys[CLOTHES_TEX_TROUSERS], NULL), false);
    RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_TROUSERS]);
    AddPlayerTexture(pTargetTxd, pTexture);

    // face
    uint32 faceKey = pTextureKeys[CLOTHES_TEX_HEAD];
    if (faceKey == 0)
        faceKey = CKeyGen::GetUppercaseKey(faceTxdName);
    pNormal = GetClothesTexture(faceKey, faceTex);
    pFat = GetClothesTexture(faceKey, fatFaceTex);
    if (pNormal)
    {
        pTexture = CopyTexture(pNormal);
        if (pFat)
            BlendTextures(pTexture, pFat, (normal + strength) / (normal + (fatness + strength)),
                          fatness / (fatness + (normal + strength)), 0);
    }
    else
        pTexture = CopyTexture(GetClothesTexture(faceKey, NULL));
    RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_HEAD]);
    AddPlayerTexture(pTargetTxd, pTexture);

    // feet
    faceKey = pTextureKeys[CLOTHES_TEX_SHOES];
    if (faceKey == 0)
        faceKey = CKeyGen::GetUppercaseKey(feetTxdName);
    pTexture = PutOnClothes(NULL, GetClothesTexture(faceKey, NULL), false);
    RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_SHOES]);
    AddPlayerTexture(pTargetTxd, pTexture);

    // accessories
    pTexture = PutOnClothes(NULL, GetClothesTexture(pTextureKeys[CLOTHES_TEX_NECKLACE], NULL), false);
    if (pTexture)
    {
        RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_NECKLACE]);
        AddPlayerTexture(pTargetTxd, pTexture);
    }

    pTexture = PutOnClothes(NULL, GetClothesTexture(pTextureKeys[CLOTHES_TEX_WATCH], NULL), false);
    if (pTexture)
    {
        RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_WATCH]);
        AddPlayerTexture(pTargetTxd, pTexture);
    }

    pTexture = PutOnClothes(NULL, GetClothesTexture(pTextureKeys[CLOTHES_TEX_GLASSES], NULL), false);
    if (pTexture)
    {
        RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_GLASSES]);
        AddPlayerTexture(pTargetTxd, pTexture);
    }

    pTexture = PutOnClothes(NULL, GetClothesTexture(pTextureKeys[CLOTHES_TEX_HAT], NULL), false);
    if (pTexture)
    {
        RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_HAT]);
        AddPlayerTexture(pTargetTxd, pTexture);
    }

    pTexture = PutOnClothes(NULL, GetClothesTexture(pTextureKeys[CLOTHES_TEX_EXTRA1], NULL), false);
    if (pTexture)
    {
        RwTextureSetName(pTexture, clothesTextureNames[CLOTHES_EXTRA1]);
        AddPlayerTexture(pTargetTxd, pTexture);
    }
}

RpAtomic *FindAtomicFromNameCB(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    if (!strcasecmp(((RwObjectNameAssoc *)pData)->pName, GetFrameNodeName(pFrame)))
    {
        ((RwObjectNameAssoc *)pData)->pObject = (RwObject *)pAtomic;
        return NULL;
    }
    return pAtomic;
}

RpAtomic *GetAtomicWithName(RpClump *pClump, const char *pName)
{
    RwObjectNameAssoc nameAssoc;
    nameAssoc.pObject = NULL;
    nameAssoc.pName = pName;
    RpClumpForAllAtomics(pClump, FindAtomicFromNameCB, &nameAssoc);
    return (RpAtomic *)nameAssoc.pObject;
}

inline void AddBoneWeight(float *pWeights, uint8 *pIndices, float weight, int32 index)
{
    int32 i;

    if (weight == 0.0f)
        return;
    for (i = 0; i < 8; i++)
    {
        if (pWeights[i] == 0.0f)
        {
            pIndices[i] = index;
            pWeights[i + 1] = 0.0f;
            break;
        }
        if (pIndices[i] == index)
            break;
    }
    pWeights[i] += weight;
}

void CClothesBuilder::StoreBoneArray(RpClump *pClump, int32 num)
{
    RpAtomic *pAtomic = GetAtomicWithName(pClump, "normal");
    RpHAnimHierarchy *pHier = RpSkinAtomicGetHAnimHierarchy(pAtomic);
    int32 i;

    for (i = 0; i < pHier->numNodes; i++)
    {
        uint32 boneId = pHier->pNodeInfo[i].nodeID;
        gBoneIndices[num][i] = boneId;
    }
    if (i < CLOTHES_MAX_BONES)
        gBoneIndices[num][i] = -1;
}

RpGeometry *CClothesBuilder::BlendGeometry(RpClump *pClump, const char *pName1, const char *pName2, const char *pName3,
                                           float r1, float r2, float r3)
{
    RpAtomic *atomics[3];
    RpGeometry *morphTargets[3];
    RwV3d *mtVerts[3];
    RwV3d *mtNormals[3];
    RwTexCoords *mtTexCoords[3];
    BoneIndices *mtBoneIndices[3];
    RwMatrixWeights *mtVertexWeights[3];
    float boneWeights[9];
    uint8 boneIndices[9];
    int32 i;

    atomics[0] = GetAtomicWithName(pClump, pName1);
    atomics[1] = GetAtomicWithName(pClump, pName2);
    atomics[2] = GetAtomicWithName(pClump, pName3);

    for (i = 0; i < 3; i++)
    {
        morphTargets[i] = RpAtomicGetGeometry(atomics[i]);
        RpMorphTarget *pMT = RpGeometryGetMorphTarget(morphTargets[i], 0);
        RpSkin *pSkin = RpSkinGeometryGetSkin(morphTargets[i]);
        mtVerts[i] = RpMorphTargetGetVertices(pMT);
        mtNormals[i] = pMT->normals;
        mtTexCoords[i] = RpGeometryGetVertexTexCoords(morphTargets[i], rwTEXTURECOORDINATEINDEX0);
        mtBoneIndices[i] = (BoneIndices *)RpSkinGetVertexBoneIndices(pSkin);
        mtVertexWeights[i] = (RwMatrixWeights *)RpSkinGetVertexBoneWeights(pSkin);
    }

    RpGeometryLock(morphTargets[0], rpGEOMETRYLOCKALL);
    for (i = 0; i < RpGeometryGetNumVertices(morphTargets[0]); i++)
    {
        mtVerts[0]->x = mtVerts[0]->x * r1 + mtVerts[1]->x * r2 + mtVerts[2]->x * r3;
        mtVerts[0]->y = mtVerts[0]->y * r1 + mtVerts[1]->y * r2 + mtVerts[2]->y * r3;
        mtVerts[0]->z = mtVerts[0]->z * r1 + mtVerts[1]->z * r2 + mtVerts[2]->z * r3;

        mtNormals[0]->x = mtNormals[0]->x * r1 + mtNormals[1]->x * r2 + mtNormals[2]->x * r3;
        mtNormals[0]->y = mtNormals[0]->y * r1 + mtNormals[1]->y * r2 + mtNormals[2]->y * r3;
        mtNormals[0]->z = mtNormals[0]->z * r1 + mtNormals[1]->z * r2 + mtNormals[2]->z * r3;
        RwV3dNormalize(mtNormals[0], mtNormals[0]);

        mtTexCoords[0]->u = mtTexCoords[0]->u * r1 + mtTexCoords[1]->u * r2 + mtTexCoords[2]->u * r3;
        mtTexCoords[0]->v = mtTexCoords[0]->v * r1 + mtTexCoords[1]->v * r2 + mtTexCoords[2]->v * r3;

        // the three meshes' bone weights, scaled by their ratios and merged per bone; the vertex keeps the first four
        // bones, renormalised when there were more (a fifth weight)
        boneWeights[0] = 0.0f;
        boneWeights[1] = 0.0f;
        boneWeights[2] = 0.0f;
        boneWeights[3] = 0.0f;
        boneWeights[4] = 0.0f;
        boneIndices[0] = 0;
        boneIndices[1] = 0;
        boneIndices[2] = 0;
        boneIndices[3] = 0;

        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w0 * r1, mtBoneIndices[0]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w1 * r1, mtBoneIndices[0]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w2 * r1, mtBoneIndices[0]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w3 * r1, mtBoneIndices[0]->b3);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w0 * r2, mtBoneIndices[1]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w1 * r2, mtBoneIndices[1]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w2 * r2, mtBoneIndices[1]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w3 * r2, mtBoneIndices[1]->b3);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[2]->w0 * r3, mtBoneIndices[2]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[2]->w1 * r3, mtBoneIndices[2]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[2]->w2 * r3, mtBoneIndices[2]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[2]->w3 * r3, mtBoneIndices[2]->b3);

        for (int32 j = 0; j < 4; j++)
        {
            (&(mtBoneIndices[0]->b0))[j] = boneIndices[j];
            (&(mtVertexWeights[0]->w0))[j] = boneWeights[j];
        }

        if (boneWeights[4] != 0.0f)
        {
            float n = boneWeights[0] + boneWeights[1] + boneWeights[2] + boneWeights[3];
            mtVertexWeights[0]->w0 /= n;
            mtVertexWeights[0]->w1 /= n;
            mtVertexWeights[0]->w2 /= n;
            mtVertexWeights[0]->w3 /= n;
        }

        mtVerts[0]++;
        mtVerts[1]++;
        mtVerts[2]++;
        mtNormals[0]++;
        mtNormals[1]++;
        mtNormals[2]++;
        mtTexCoords[0]++;
        mtTexCoords[1]++;
        mtTexCoords[2]++;
        mtBoneIndices[0]++;
        mtBoneIndices[1]++;
        mtBoneIndices[2]++;
        mtVertexWeights[0]++;
        mtVertexWeights[1]++;
        mtVertexWeights[2]++;
    }
    RpGeometryUnlock(morphTargets[0]);
    _rpGeometryAddRef(morphTargets[0]);
    return morphTargets[0];
}

RpGeometry *CClothesBuilder::BlendGeometry(RpClump *pClump, const char *pName1, const char *pName2, float r1, float r2)
{
    RpAtomic *atomics[2];
    RpGeometry *morphTargets[2];
    RwV3d *mtVerts[2];
    RwV3d *mtNormals[2];
    RwTexCoords *mtTexCoords[2];
    BoneIndices *mtBoneIndices[2];
    RwMatrixWeights *mtVertexWeights[2];
    float boneWeights[9];
    uint8 boneIndices[9];
    int32 i;

    atomics[0] = GetAtomicWithName(pClump, pName1);
    atomics[1] = GetAtomicWithName(pClump, pName2);

    for (i = 0; i < 2; i++)
    {
        morphTargets[i] = RpAtomicGetGeometry(atomics[i]);
        RpMorphTarget *pMT = RpGeometryGetMorphTarget(morphTargets[i], 0);
        RpSkin *pSkin = RpSkinGeometryGetSkin(morphTargets[i]);
        mtVerts[i] = RpMorphTargetGetVertices(pMT);
        mtNormals[i] = pMT->normals;
        mtTexCoords[i] = RpGeometryGetVertexTexCoords(morphTargets[i], rwTEXTURECOORDINATEINDEX0);
        mtBoneIndices[i] = (BoneIndices *)RpSkinGetVertexBoneIndices(pSkin);
        mtVertexWeights[i] = (RwMatrixWeights *)RpSkinGetVertexBoneWeights(pSkin);
    }

    RpGeometryLock(morphTargets[0], rpGEOMETRYLOCKALL);
    for (i = 0; i < RpGeometryGetNumVertices(morphTargets[0]); i++)
    {
        mtVerts[0]->x = mtVerts[0]->x * r1 + mtVerts[1]->x * r2;
        mtVerts[0]->y = mtVerts[0]->y * r1 + mtVerts[1]->y * r2;
        mtVerts[0]->z = mtVerts[0]->z * r1 + mtVerts[1]->z * r2;

        mtNormals[0]->x = mtNormals[0]->x * r1 + mtNormals[1]->x * r2;
        mtNormals[0]->y = mtNormals[0]->y * r1 + mtNormals[1]->y * r2;
        mtNormals[0]->z = mtNormals[0]->z * r1 + mtNormals[1]->z * r2;
        RwV3dNormalize(mtNormals[0], mtNormals[0]);

        mtTexCoords[0]->u = mtTexCoords[0]->u * r1 + mtTexCoords[1]->u * r2;
        mtTexCoords[0]->v = mtTexCoords[0]->v * r1 + mtTexCoords[1]->v * r2;

        boneWeights[0] = 0.0f;
        boneWeights[1] = 0.0f;
        boneWeights[2] = 0.0f;
        boneWeights[3] = 0.0f;
        boneWeights[4] = 0.0f;

        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w0 * r1, mtBoneIndices[0]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w1 * r1, mtBoneIndices[0]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w2 * r1, mtBoneIndices[0]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w3 * r1, mtBoneIndices[0]->b3);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w0 * r2, mtBoneIndices[1]->b0);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w1 * r2, mtBoneIndices[1]->b1);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w2 * r2, mtBoneIndices[1]->b2);
        AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[1]->w3 * r2, mtBoneIndices[1]->b3);

        for (int32 j = 0; j < 4; j++)
        {
            (&(mtBoneIndices[0]->b0))[j] = boneIndices[j];
            (&(mtVertexWeights[0]->w0))[j] = boneWeights[j];
        }

        if (boneWeights[4] != 0.0f)
        {
            float n = boneWeights[0] + boneWeights[1] + boneWeights[2] + boneWeights[3];
            mtVertexWeights[0]->w0 /= n;
            mtVertexWeights[0]->w1 /= n;
            mtVertexWeights[0]->w2 /= n;
            mtVertexWeights[0]->w3 /= n;
        }

        mtVerts[0]++;
        mtVerts[1]++;
        mtNormals[0]++;
        mtNormals[1]++;
        mtTexCoords[0]++;
        mtTexCoords[1]++;
        mtBoneIndices[0]++;
        mtBoneIndices[1]++;
        mtVertexWeights[0]++;
        mtVertexWeights[1]++;
    }
    RpGeometryUnlock(morphTargets[0]);
    _rpGeometryAddRef(morphTargets[0]);
    return morphTargets[0];
}

RpGeometry *CClothesBuilder::CopyGeometry(RpClump *pClump, const char *pName1, const char *pName2)
{
    RpAtomic *atomics[2];
    RpGeometry *morphTargets[2];
    RwV3d *mtVerts[2];
    RwV3d *mtNormals[2];
    RwTexCoords *mtTexCoords[2];
    BoneIndices *mtBoneIndices[2];
    RwMatrixWeights *mtVertexWeights[2];
    int32 i;

    atomics[0] = GetAtomicWithName(pClump, pName1);
    atomics[1] = GetAtomicWithName(pClump, pName2);

    for (i = 0; i < 2; i++)
    {
        RpMorphTarget *pMT;
        RpSkin *pSkin;
        morphTargets[i] = RpAtomicGetGeometry(atomics[i]);
        pMT = RpGeometryGetMorphTarget(morphTargets[i], 0);
        pSkin = RpSkinGeometryGetSkin(morphTargets[i]);
        mtVerts[i] = RpMorphTargetGetVertices(pMT);
        mtNormals[i] = pMT->normals;
        mtTexCoords[i] = RpGeometryGetVertexTexCoords(morphTargets[i], rwTEXTURECOORDINATEINDEX0);
        mtBoneIndices[i] = (BoneIndices *)RpSkinGetVertexBoneIndices(pSkin);
        mtVertexWeights[i] = (RwMatrixWeights *)RpSkinGetVertexBoneWeights(pSkin);
    }

    RpGeometryLock(morphTargets[0], rpGEOMETRYLOCKALL);
    for (i = 0; i < RpGeometryGetNumVertices(morphTargets[0]); i++)
    {
        mtVerts[0]->x = mtVerts[1]->x;
        mtVerts[0]->y = mtVerts[1]->y;
        mtVerts[0]->z = mtVerts[1]->z;
        mtNormals[0]->x = mtNormals[1]->x;
        mtNormals[0]->y = mtNormals[1]->y;
        mtNormals[0]->z = mtNormals[1]->z;
        mtTexCoords[0]->u = mtTexCoords[1]->u;
        mtTexCoords[0]->v = mtTexCoords[1]->v;
        // the columns give 28- and 30-character left-hand sides: the extra parentheses
        for (int32 j = 0; j < 4; j++)
        {
            (&(mtBoneIndices[0]->b0))[j] = (&(mtBoneIndices[1]->b0))[j];
            (&(mtVertexWeights[0]->w0))[j] = (&(mtVertexWeights[1]->w0))[j];
        }
        mtVerts[0]++;
        mtVerts[1]++;
        mtNormals[0]++;
        mtNormals[1]++;
        mtTexCoords[0]++;
        mtTexCoords[1]++;
        mtBoneIndices[0]++;
        mtBoneIndices[1]++;
        mtVertexWeights[0]++;
        mtVertexWeights[1]++;
    }
    RpGeometryUnlock(morphTargets[0]);

    for (i = 0; i < 2; i++)
    {
        RpMorphTarget *pMT;
        RpSkin *pSkin;
        morphTargets[i] = RpAtomicGetGeometry(atomics[i]);
        pMT = RpGeometryGetMorphTarget(morphTargets[i], 0);
        pSkin = RpSkinGeometryGetSkin(morphTargets[i]);
        mtVerts[i] = RpMorphTargetGetVertices(pMT);
        mtNormals[i] = pMT->normals;
        mtTexCoords[i] = RpGeometryGetVertexTexCoords(morphTargets[i], rwTEXTURECOORDINATEINDEX0);
        mtBoneIndices[i] = (BoneIndices *)RpSkinGetVertexBoneIndices(pSkin);
        mtVertexWeights[i] = (RwMatrixWeights *)RpSkinGetVertexBoneWeights(pSkin);
    }
    // a loop of its own i (the DWARF's block at line 1637)
    for (int32 i = 0; i < RpGeometryGetNumVertices(morphTargets[0]); i++)
    {
        mtVerts[0]++;
        mtVerts[1]++;
        mtNormals[0]++;
        mtNormals[1]++;
        mtTexCoords[0]++;
        mtTexCoords[1]++;
        mtBoneIndices[0]++;
        mtBoneIndices[1]++;
        mtVertexWeights[0]++;
        mtVertexWeights[1]++;
    }

    _rpGeometryAddRef(morphTargets[0]);
    return morphTargets[0];
}

void CClothesBuilder::ConstructGeometryArray(RpGeometry **ppGeometry, uint32 *pModelKeys, float normal, float fatness,
                                             float strength)
{
    int32 i;

    // clothes model i streams into model slot 384 + i, from player.img; the next one is requested while this one is
    // blended, and each is removed once blended (ReleaseGeometry frees the same slots)
    for (i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        if (pModelKeys[i])
        {
            RequestGeometry(i + MODEL_CLOTHES01, pModelKeys[i]);
            CStreaming::LoadAllRequestedModels(true);
            if (i < CLOTHES_MAX_MODELS - 1 && pModelKeys[i + 1])
            {
                RequestGeometry(i + MODEL_CLOTHES01_385, pModelKeys[i + 1]);
                CStreaming::LoadRequestedModels();
            }
            CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(i + MODEL_CLOTHES01);
            ppGeometry[i] = BlendGeometry(pModelInfo->GetClump(), "normal", "fat", "ripped", normal, fatness, strength);
            StoreBoneArray(pModelInfo->GetClump(), i);
            CStreaming::RemoveModel(i + MODEL_CLOTHES01);
        }
        else
            ppGeometry[i] = NULL;
    }
}

// merges the clothes models' geometries into one, with their skin's bone indices converted to the bone hierarchy's
void CClothesBuilder::ConstructGeometryAndSkinArrays(RpHAnimHierarchy *pBoneHier, RpGeometry **ppGeometry,
                                                     RwMatrixWeights **ppWeights, uint32 **ppIndices, uint32 numModels,
                                                     RpGeometry **pGeometrys, RpMaterial **pMaterials)
{
    int32 vertOffset;
    int32 numVerts = 0;
    int32 numTris = 0;
    int32 i, j;
    uint8 conversionTable[64];

    for (i = 0; i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        RpGeometry *pSrcGeometry = pGeometrys[i];

        numVerts += pSrcGeometry->numVertices;
        numTris += pSrcGeometry->numTriangles;
    }

    *ppGeometry = RpGeometryCreate(numVerts, numTris,
                                   rpGEOMETRYTRISTRIP | rpGEOMETRYTEXTURED | rpGEOMETRYNORMALS | rpGEOMETRYLIGHT);
    RpGeometry *pGeometry = *ppGeometry;
    RpMorphTarget *pMorphTarget = RpGeometryGetMorphTarget(pGeometry, 0);
    RwV3d *pVerts = RpMorphTargetGetVertices(pMorphTarget);
    RwV3d *pNormals = pMorphTarget->normals;
    RwTexCoords *pTexCoords = RpGeometryGetVertexTexCoords(pGeometry, rwTEXTURECOORDINATEINDEX0);
    RpTriangle *pTri = RpGeometryGetTriangles(pGeometry);

    vertOffset = 0;
    for (i = 0; i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        RpGeometry *pSrcGeometry = pGeometrys[i];
        int32 numSrcVerts = pSrcGeometry->numVertices;
        int32 numSrcTris = pSrcGeometry->numTriangles;
        RpMorphTarget *pSrcMorphTarget = RpGeometryGetMorphTarget(pSrcGeometry, 0);

        for (j = 0; j < numSrcVerts; j++)
        {
            *pVerts++ = RpMorphTargetGetVertices(pSrcMorphTarget)[j];
            *pNormals++ = pSrcMorphTarget->normals[j];
            *pTexCoords++ = RpGeometryGetVertexTexCoords(pSrcGeometry, rwTEXTURECOORDINATEINDEX0)[j];
        }

        RpTriangle *pSrcTri = RpGeometryGetTriangles(pSrcGeometry);
        for (j = 0; j < numSrcTris; j++)
        {
            RpGeometryTriangleSetVertexIndices(pGeometry, pTri, pSrcTri->vertIndex[0] + vertOffset,
                                               pSrcTri->vertIndex[1] + vertOffset, pSrcTri->vertIndex[2] + vertOffset);
            RpGeometryTriangleSetMaterial(pGeometry, pTri, pMaterials[i]);
            pSrcTri++;
            pTri++;
        }
        vertOffset += numSrcVerts;
    }

    RwSphere boundingSphere;
    RpMorphTargetCalcBoundingSphere(pMorphTarget, &boundingSphere);
    RpMorphTargetSetBoundingSphere(pMorphTarget, &boundingSphere);
    RpGeometryUnlock(pGeometry);

    *ppWeights = new RwMatrixWeights[numVerts];
    *ppIndices = new uint32[numVerts];

    BoneIndices *pIndices = (BoneIndices *)*ppIndices;
    RwMatrixWeights *pWeights = *ppWeights;
    for (i = 0; i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        RpGeometry *pSrcGeometry = pGeometrys[i];
        RpSkin *pSrcSkin = RpSkinGeometryGetSkin(pSrcGeometry);
        int32 numSrcVerts = pSrcGeometry->numVertices;

        BuildBoneIndexConversionTable(conversionTable, pBoneHier, i);
        for (j = 0; j < numSrcVerts; j++)
        {
            BoneIndices *pSrc = (BoneIndices *)RpSkinGetVertexBoneIndices(pSrcSkin);
            pIndices->b0 = conversionTable[pSrc[j].b0];
            pIndices->b1 = conversionTable[pSrc[j].b1];
            pIndices->b2 = conversionTable[pSrc[j].b2];
            pIndices->b3 = conversionTable[pSrc[j].b3];
            *pWeights = *(RpSkinGetVertexBoneWeights(pSrcSkin) + j);
            pIndices++;
            pWeights++;
        }
    }
}

void CClothesBuilder::DestroySkinArrays(RwMatrixWeights *pWeights, uint32 *pBones)
{
    if (pWeights)
        delete[] pWeights;
    if (pBones)
        delete[] pBones;
}

void CClothesBuilder::BuildBoneIndexConversionTable(uint8 *pTable, RpHAnimHierarchy *pSkinHier, int32 index)
{
    for (int32 i = 0; i < 64; i++)
    {
        uint32 boneId = gBoneIndices[index][i];
        if (boneId == -1)
            break;
        uint8 index = RpHAnimIDGetIndex(pSkinHier, boneId);
        if (index == 0xff)
            index = 0;
        pTable[i] = index;
    }
}

RwTexture *CClothesBuilder::CopyTexture(RwTexture *pSrc)
{
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    uint32 format;

    format = RwRasterGetFormat(pSrcRaster);
    format &= rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8 | rwRASTERFORMATPIXELFORMATMASK;

    RwRasterSetKeepCPU(true);
    RwRaster *pDestRaster = RwRasterCreate(RwRasterGetWidth(pSrcRaster), RwRasterGetHeight(pSrcRaster),
                                           pSrcRaster->depth, format | rwRASTERTYPETEXTURE);
    RwRasterSetKeepCPU(false);

    uint8 *pSrcPixels = RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREAD);
    uint8 *pDestPixels = RwRasterLock(pDestRaster, 0, rwRASTERLOCKWRITE);
    memcpy(pDestPixels, pSrcPixels, RwRasterGetStride(pSrcRaster) * RwRasterGetHeight(pSrcRaster));
    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pDestRaster);

    RwTexture *pDestTexture = RwTextureCreate(pDestRaster);
    RwTextureSetFilterMode(pDestTexture, rwFILTERLINEAR);
    return pDestTexture;
}

void CClothesBuilder::PlaceTextureOnTopOfTexture(RwTexture *pDest, RwTexture *pSrc, bool isTattoo)
{
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    RwRaster *pDestRaster = RwTextureGetRaster(pDest);
    uint32 format;
    int32 i;

    uint32 *pSrcPixels = (uint32 *)RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREADWRITE);
    uint32 *pDestPixels2 = (uint32 *)RwRasterLock(pDestRaster, 0, rwRASTERLOCKREADWRITE);

    for (i = 0; i < RwRasterGetWidth(pSrcRaster) * RwRasterGetHeight(pSrcRaster); i++, pSrcPixels++, pDestPixels2++)
    {
        float alpha = (*pSrcPixels >> 24) / 255.0f;
        if (alpha > 0.98f || (isTattoo && alpha > 0.0f))
            *pDestPixels2 = *pSrcPixels;
        else if (alpha != 0.0f)
        {
            RwRGBA *dest = (RwRGBA *)pDestPixels2;
            RwRGBA *src = (RwRGBA *)pSrcPixels;
            dest->red = MIN((1.0f - alpha) * dest->red + alpha * src->red, 255.0f);
            dest->green = MIN((1.0f - alpha) * dest->green + alpha * src->green, 255.0f);
            dest->blue = MIN((1.0f - alpha) * dest->blue + alpha * src->blue, 255.0f);
        }
    }

    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pDestRaster);
}

void CClothesBuilder::ReducePaletteSize(RwTexture *pTex, int32 size)
{
    RwRaster *pRaster = RwTextureGetRaster(pTex);
    uint32 format;
    int32 i;

    CTimer::Suspend();
    CMemoryMgr::LockScratchPad();

    uint8 *pPixels = RwRasterLock(pRaster, 0, rwRASTERLOCKREAD);
    uint8 *pPixels2 = pPixels;
    RwRGBA *pPalette = (RwRGBA *)RwRasterLockPalette(pRaster, rwRASTERLOCKREAD);

    InitPaletteOctTree(256);
    for (i = 0; i < RwRasterGetStride(pRaster) * RwRasterGetHeight(pRaster); i++, pPixels++)
        AddColour(&pPalette[*pPixels]);
    ReducePaletteOctTree(256 - size);

    RwRGBA *pTempPalette = (RwRGBA *)PC_Scratch;
    FillPalette(pTempPalette);
    for (i = 0; i < RwRasterGetStride(pRaster) * RwRasterGetHeight(pRaster); i++, pPixels2++)
        *pPixels2 = FindNearestColour(&pPalette[*pPixels2]);
    for (i = 0; i < 256; i++)
        pPalette[i] = pTempPalette[i];

    RwRasterUnlock(pRaster);
    RwRasterUnlockPalette(pRaster);
    ShutdownPaletteOctTree();
    CMemoryMgr::ReleaseScratchPad();
    CTimer::Resume();
}

void CClothesBuilder::BlendTextures(RwTexture *pDest, RwTexture *pSrc, float r1, float r2, int32 numColours)
{
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    RwRaster *pDestRaster = RwTextureGetRaster(pDest);
    uint32 format;
    int32 i;
    RwRGBA destColour;
    RwRGBA srcColour;

    CTimer::Suspend();
    uint8 *pSrcPixels = RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREAD);
    uint8 *pDestPixels = RwRasterLock(pDestRaster, 0, rwRASTERLOCKREADWRITE);
    uint8 *pSrcPixels2 = pSrcPixels;
    uint8 *pDestPixels2 = pDestPixels;

    for (i = 0; i < RwRasterGetWidth(pSrcRaster) * RwRasterGetHeight(pSrcRaster); i++)
    {
        destColour.red = pDestPixels2[0];
        destColour.green = pDestPixels2[1];
        destColour.blue = pDestPixels2[2];
        // pDestPixels, not the walked pDestPixels2: every pixel gets the first pixel's alpha (as in the original)
        destColour.alpha = pDestPixels[3];
        srcColour.red = pSrcPixels2[0];
        srcColour.green = pSrcPixels2[1];
        srcColour.blue = pSrcPixels2[2];
        destColour.red = destColour.red * r1 + srcColour.red * r2;
        destColour.green = destColour.green * r1 + srcColour.green * r2;
        destColour.blue = destColour.blue * r1 + srcColour.blue * r2;
        pDestPixels2[0] = destColour.red;
        pDestPixels2[1] = destColour.green;
        pDestPixels2[2] = destColour.blue;
        pDestPixels2[3] = destColour.alpha;
        pSrcPixels2 += 4;
        pDestPixels2 += 4;
    }

    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pDestRaster);
    CTimer::Resume();
}

void CClothesBuilder::BlendTextures(RwTexture *pDest, RwTexture *pSrc, RwTexture *pSrc2, float r1, float r2, float r3,
                                    int32 numColours)
{
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    RwRaster *pSrc2Raster = RwTextureGetRaster(pSrc2);
    RwRaster *pDestRaster = RwTextureGetRaster(pDest);
    uint32 format;
    int32 i;
    RwRGBA destColour;
    RwRGBA srcColour;
    RwRGBA src2Colour;

    CTimer::Suspend();
    uint8 *pSrcPixels = RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREAD);
    uint8 *pSrc2Pixels = pSrc == pSrc2 ? pSrcPixels : RwRasterLock(pSrc2Raster, 0, rwRASTERLOCKREAD);
    uint8 *pDestPixels = RwRasterLock(pDestRaster, 0, rwRASTERLOCKREADWRITE);
    uint8 *pSrcPixels2 = pSrcPixels;
    uint8 *pSrc2Pixels2 = pSrc2Pixels;
    uint8 *pDestPixels2 = pDestPixels;

    for (i = 0; i < RwRasterGetWidth(pSrcRaster) * RwRasterGetHeight(pSrcRaster); i++)
    {
        destColour.red = pDestPixels2[0];
        destColour.green = pDestPixels2[1];
        destColour.blue = pDestPixels2[2];
        srcColour.red = pSrcPixels2[0];
        srcColour.green = pSrcPixels2[1];
        srcColour.blue = pSrcPixels2[2];
        src2Colour.red = pSrc2Pixels2[0];
        src2Colour.green = pSrc2Pixels2[1];
        src2Colour.blue = pSrc2Pixels2[2];
        destColour.red = destColour.red * r1 + srcColour.red * r2 + src2Colour.red * r3;
        destColour.green = destColour.green * r1 + srcColour.green * r2 + src2Colour.green * r3;
        destColour.blue = destColour.blue * r1 + srcColour.blue * r2 + src2Colour.blue * r3;
        pDestPixels2[0] = destColour.red;
        pDestPixels2[1] = destColour.green;
        pDestPixels2[2] = destColour.blue;
        pSrcPixels2 += 4;
        pSrc2Pixels2 += 4;
        pDestPixels2 += 4;
    }

    RwRasterUnlock(pSrcRaster);
    if (pSrc != pSrc2)
        RwRasterUnlock(pSrc2Raster);
    RwRasterUnlock(pDestRaster);
    CTimer::Resume();
}

void CClothesBuilder::BlendTextures(RwTexture *pDest, RwTexture *pSrc, RwTexture *pSrc2, float r1, float r2, float r3,
                                    int32 numColours, RwTexture *pTattoos)
{
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    RwRaster *pSrc2Raster = RwTextureGetRaster(pSrc2);
    RwRaster *pDestRaster = RwTextureGetRaster(pDest);
    RwRaster *pTattooRaster = RwTextureGetRaster(pTattoos);
    uint32 format;
    int32 i;
    RwRGBA destColour;
    RwRGBA srcColour;
    RwRGBA src2Colour;
    RwRGBA tattooColour;

    CTimer::Suspend();
    uint8 *pSrcPixels = RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREAD);
    uint8 *pSrc2Pixels = RwRasterLock(pSrc2Raster, 0, rwRASTERLOCKREAD);
    uint8 *pDestPixels = RwRasterLock(pDestRaster, 0, rwRASTERLOCKREADWRITE);
    uint8 *pTattooPixels = RwRasterLock(pTattooRaster, 0, rwRASTERLOCKREAD);
    uint8 *pSrcPixels2 = pSrcPixels;
    uint8 *pSrc2Pixels2 = pSrc2Pixels;
    uint8 *pDestPixels2 = pDestPixels;
    uint8 *pTattooPixels2 = pTattooPixels;

    for (i = 0; i < RwRasterGetWidth(pSrcRaster) * RwRasterGetHeight(pSrcRaster); i++)
    {
        destColour.red = pDestPixels2[0];
        destColour.green = pDestPixels2[1];
        destColour.blue = pDestPixels2[2];
        srcColour.red = pSrcPixels2[0];
        srcColour.green = pSrcPixels2[1];
        srcColour.blue = pSrcPixels2[2];
        src2Colour.red = pSrc2Pixels2[0];
        src2Colour.green = pSrc2Pixels2[1];
        src2Colour.blue = pSrc2Pixels2[2];
        tattooColour.red = pTattooPixels2[0];
        tattooColour.green = pTattooPixels2[1];
        tattooColour.blue = pTattooPixels2[2];
        tattooColour.alpha = pTattooPixels2[3];
        destColour.red = destColour.red * r1 + srcColour.red * r2 + src2Colour.red * r3;
        destColour.green = destColour.green * r1 + srcColour.green * r2 + src2Colour.green * r3;
        destColour.blue = destColour.blue * r1 + srcColour.blue * r2 + src2Colour.blue * r3;
        uint8 alpha = tattooColour.alpha;
        destColour.red += ((tattooColour.red - destColour.red) * alpha / 255.0f);
        destColour.green += ((tattooColour.green - destColour.green) * alpha / 255.0f);
        destColour.blue += ((tattooColour.blue - destColour.blue) * alpha / 255.0f);
        pDestPixels2[0] = destColour.red;
        pDestPixels2[1] = destColour.green;
        pDestPixels2[2] = destColour.blue;
        pSrcPixels2 += 4;
        pSrc2Pixels2 += 4;
        pDestPixels2 += 4;
        pTattooPixels2 += 4;
    }

    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pSrc2Raster);
    RwRasterUnlock(pDestRaster);
    RwRasterUnlock(pTattooRaster);
    CTimer::Resume();
}

void CClothesBuilder::InitPaletteOctTree(int32 size)
{
    // the oct tree's node pool: 0x3c00 bytes of the scratch pad, 4 KB in (past ReducePaletteSize's temporary palette)
    COctTree::InitPool(&PC_Scratch[1024], 0x3c00);
    gOctTree.Init(size);
}

void CClothesBuilder::ShutdownPaletteOctTree()
{
    COctTree::ShutdownPool();
}

void CClothesBuilder::ReducePaletteOctTree(int32 size)
{
    gOctTree.ReduceBranches(size);
}

void CClothesBuilder::AddColour(RwRGBA *pRGBA)
{
    if (pRGBA->alpha == 0)
        gOctTree.IncludeAlpha();
    gOctTree.Insert(pRGBA->red, pRGBA->green, pRGBA->blue);
}

void CClothesBuilder::FillPalette(RwRGBA *pRGBA)
{
    gOctTree.FillPalette((uint8 *)pRGBA);
}

int32 CClothesBuilder::FindNearestColour(RwRGBA *pRGBA)
{
    if (pRGBA->alpha == 0)
        return 0;
    return gOctTree.FindNearestColour(pRGBA->red, pRGBA->green, pRGBA->blue);
}

RwTexture *CClothesBuilder::PutOnClothes(RwTexture *pDest, RwTexture *source, bool isTattoo)
{
    if (source)
    {
        if (pDest)
            PlaceTextureOnTopOfTexture(pDest, source, isTattoo);
        else
            pDest = CopyTexture(source);
    }
    return pDest;
}

ClothesID clothesIDs[] = {
    {"10ls", 0},
    {"10ls2", 0},
    {"10ls3", 0},
    {"10ls4", 0},
    {"10ls5", 0},
    {"10og", 0},
    {"10weed", 0},
    {"11dice", 0},
    {"11dice2", 0},
    {"11godsgift", 0},
    {"11grove", 0},
    {"11grove2", 0},
    {"11grove3", 0},
    {"11jail", 0},
    {"12angels", 0},
    {"12bandit", 0},
    {"12cross7", 0},
    {"12dagger", 0},
    {"12mayabird", 0},
    {"12mayaface", 0},
    {"4nation", 0},
    {"4rip", 0},
    {"4spider", 0},
    {"4weed", 0},
    {"5cross", 0},
    {"5cross2", 0},
    {"5cross3", 0},
    {"5gun", 0},
    {"6africa", 0},
    {"6aztec", 0},
    {"6clown", 0},
    {"6crown", 0},
    {"7cross", 0},
    {"7cross2", 0},
    {"7cross3", 0},
    {"7mary", 0},
    {"8gun", 0},
    {"8poker", 0},
    {"8sa", 0},
    {"8sa2", 0},
    {"8sa3", 0},
    {"8santos", 0},
    {"8westside", 0},
    {"9bullet", 0},
    {"9crown", 0},
    {"9gun", 0},
    {"9gun2", 0},
    {"9homeboy", 0},
    {"9rasta", 0},
    {"afro", 0},
    {"afrobeard", 0},
    {"afroblond", 0},
    {"afrogoatee", 0},
    {"afrotash", 0},
    {"balaclava", 0},
    {"bald", 0},
    {"baldbeard", 0},
    {"baldgoatee", 0},
    {"baldtash", 0},
    {"bandanablu", 0},
    {"bandanaflag", 0},
    {"bandanagang", 0},
    {"bandanaleaf", 0},
    {"bandanared", 0},
    {"bandanaskull", 0},
    {"bandblack", 0},
    {"bandblack2", 0},
    {"bandblack3", 0},
    {"bandblue", 0},
    {"bandblue2", 0},
    {"bandblue3", 0},
    {"bandgang", 0},
    {"bandgang2", 0},
    {"bandgang3", 0},
    {"bandgang4", 0},
    {"bandits", 0},
    {"bandred", 0},
    {"bandred2", 0},
    {"bandred3", 0},
    {"bask1eris", 0},
    {"bask1problk", 0},
    {"bask1prowht", 0},
    {"bask2heatband", 0},
    {"bask2heatwht", 0},
    {"bask2semi", 0},
    {"baskballdrib", 0},
    {"baskballloc", 0},
    {"baskballrim", 0},
    {"bballjackrstar", 0},
    {"bbjack", 0},
    {"bbjackrim", 0},
    {"bbjersey", 0},
    {"bbshortred", 0},
    {"bbshortwht", 0},
    {"beard", 0},
    {"beretblk", 0},
    {"beretred", 0},
    {"biegetr", 0},
    {"biker", 0},
    {"bikerhelmet", 0},
    {"boater", 0},
    {"boaterblk", 0},
    {"bowler", 0},
    {"bowlerblue", 0},
    {"bowlergang", 0},
    {"bowlerred", 0},
    {"bowleryellow", 0},
    {"bowling", 0},
    {"boxingcap", 0},
    {"boxingshoe", 0},
    {"boxshort", 0},
    {"capblk", 0},
    {"capblkback", 0},
    {"capblkover", 0},
    {"capblkside", 0},
    {"capblkup", 0},
    {"capblue", 0},
    {"capblueback", 0},
    {"capblueover", 0},
    {"capblueside", 0},
    {"capblueup", 0},
    {"capgang", 0},
    {"capgangback", 0},
    {"capgangover", 0},
    {"capgangside", 0},
    {"capgangup", 0},
    {"capgrey", 0},
    {"capgreyback", 0},
    {"capgreyup", 0},
    {"capknitblk", 0},
    {"capknitgrn", 0},
    {"capnband", 0},
    {"capnbandgang", 0},
    {"capovergang", 0},
    {"capoverred", 0},
    {"cappolice", 0},
    {"capred", 0},
    {"capredback", 0},
    {"capredover", 0},
    {"capredside", 0},
    {"capredup", 0},
    {"captruck", 0},
    {"capzip", 0},
    {"capzipback", 0},
    {"capzipover", 0},
    {"capzipside", 0},
    {"capzipup", 0},
    {"chinosbiege", 0},
    {"chinosblack", 0},
    {"chinosblue", 0},
    {"chinoskhaki", 0},
    {"chongerblue", 0},
    {"chongergang", 0},
    {"chongergrey", 0},
    {"chongerred", 0},
    {"chucksblack", 0},
    {"coach", 0},
    {"coachsemi", 0},
    {"convheatblk", 0},
    {"convheatorn", 0},
    {"convheatred", 0},
    {"convproblk", 0},
    {"convproblu", 0},
    {"convprogrn", 0},
    {"cornrows", 0},
    {"cornrowsb", 0},
    {"country", 0},
    {"countrytr", 0},
    {"cowboy", 0},
    {"cowboyboot", 0},
    {"cowboyboot2", 0},
    {"croupier", 0},
    {"cutoffchinos", 0},
    {"cutoffchinosblue", 0},
    {"cutoffdenims", 0},
    {"denimfade", 0},
    {"denimsgang", 0},
    {"denimsred", 0},
    {"dogtag", 0},
    {"dustmask", 0},
    {"elvishair", 0},
    {"eyepatch", 0},
    {"feet", 0},
    {"fez", 0},
    {"field", 0},
    {"flattop", 0},
    {"flipflop", 0},
    {"foot", 0},
    {"garageleg", 0},
    {"garagetop", 0},
    {"gimp", 0},
    {"gimpleg", 0},
    {"gimpmask", 0},
    {"gimpshoe", 0},
    {"glasses01", 0},
    {"glasses01dark", 0},
    {"glasses03", 0},
    {"glasses03blue", 0},
    {"glasses03dark", 0},
    {"glasses03red", 0},
    {"glasses04", 0},
    {"glasses04dark", 0},
    {"glasses05", 0},
    {"glasses05dark", 0},
    {"glassesx", 0},
    {"goatee", 0},
    {"groovecut", 0},
    {"groucho", 0},
    {"hairblond", 0},
    {"hairblue", 0},
    {"hairgreen", 0},
    {"hairpink", 0},
    {"hairred", 0},
    {"hands", 0},
    {"hatmancblk", 0},
    {"hatmancplaid", 0},
    {"hattiger", 0},
    {"hawaiired", 0},
    {"hawaiiwht", 0},
    {"head", 0},
    {"helmet", 0},
    {"highafro", 0},
    {"highfade", 0},
    {"hitop", 0},
    {"hockey", 0},
    {"hockeytop", 0},
    {"hoodjackbeige", 0},
    {"hoodyabase5", 0},
    {"hoodyablack", 0},
    {"hoodyablue", 0},
    {"hoodyagreen", 0},
    {"hoodyamerc", 0},
    {"hoodyarockstar", 0},
    {"hoodyb", 0},
    {"jeansdenim", 0},
    {"jhericurl", 0},
    {"leather", 0},
    {"leathertr", 0},
    {"leathertrchaps", 0},
    {"legs", 0},
    {"legsblack", 0},
    {"legsboxerswht", 0},
    {"legsheart", 0},
    {"legspantsgrey", 0},
    {"letter", 0},
    {"medic", 0},
    {"medictr", 0},
    {"mohawk", 0},
    {"mohawkbeard", 0},
    {"mohawkblond", 0},
    {"mohawkpink", 0},
    {"moto", 0},
    {"neckafrica", 0},
    {"neckcross", 0},
    {"neckdollar", 0},
    {"neckgold", 0},
    {"neckhash", 0},
    {"neckls", 0},
    {"neckropeg", 0},
    {"neckropes", 0},
    {"necksaints", 0},
    {"necksilver", 0},
    {"painter", 0},
    {"pimp", 0},
    {"pimpshoe", 0},
    {"pimptr", 0},
    {"player_face", 0},
    {"player_feet", 0},
    {"player_legs", 0},
    {"player_torso", 0},
    {"policeshirt", 0},
    {"policetr", 0},
    {"sandal", 0},
    {"sandalsock", 0},
    {"shadesblk", 0},
    {"shellsuit", 0},
    {"shellsuittr", 0},
    {"shirtablue", 0},
    {"shirtagrey", 0},
    {"shirtayellow", 0},
    {"shirtbblue", 0},
    {"shirtbcheck", 0},
    {"shirtbgang", 0},
    {"shirtbplaid", 0},
    {"shoedressblk", 0},
    {"shoedressbrn", 0},
    {"shoesandal", 0},
    {"shoespatz", 0},
    {"shortsgang", 0},
    {"shortsgrey", 0},
    {"shortskhaki", 0},
    {"sixtyniners", 0},
    {"skullyblk", 0},
    {"skullygrn", 0},
    {"sleevtbrown", 0},
    {"slope", 0},
    {"snakeskin", 0},
    {"sneakerbincblk", 0},
    {"sneakerbincblu", 0},
    {"sneakerbincgang", 0},
    {"sneakerheatblk", 0},
    {"sneakerheatgry", 0},
    {"sneakerheatwht", 0},
    {"sneakerproblu", 0},
    {"sneakerprored", 0},
    {"sneakerprowht", 0},
    {"sportjack", 0},
    {"stopwatch", 0},
    {"suit1blk", 0},
    {"suit1blue", 0},
    {"suit1gang", 0},
    {"suit1grey", 0},
    {"suit1red", 0},
    {"suit1trblk", 0},
    {"suit1trblk2", 0},
    {"suit1trblue", 0},
    {"suit1trgang", 0},
    {"suit1trgreen", 0},
    {"suit1trgrey", 0},
    {"suit1trred", 0},
    {"suit1tryellow", 0},
    {"suit1yellow", 0},
    {"suit2grn", 0},
    {"sweatrstar", 0},
    {"tash", 0},
    {"timberfawn", 0},
    {"timbergrey", 0},
    {"timberhike", 0},
    {"timberred", 0},
    {"torso", 0},
    {"tracktr", 0},
    {"tracktrblue", 0},
    {"tracktrblustr", 0},
    {"tracktreris", 0},
    {"tracktrgang", 0},
    {"tracktrpro", 0},
    {"tracktrwhstr", 0},
    {"trackytop1pro", 0},
    {"trackytop2eris", 0},
    {"tramline", 0},
    {"trilbydrk", 0},
    {"trilbylght", 0},
    {"tshirt", 0},
    {"tshirt2", 0},
    {"tshirt2horiz", 0},
    {"tshirtbase5", 0},
    {"tshirtblunts", 0},
    {"tshirtbobomonk", 0},
    {"tshirtbobored", 0},
    {"tshirterisorn", 0},
    {"tshirterisyell", 0},
    {"tshirtheatwht", 0},
    {"tshirtilovels", 0},
    {"tshirtlocgrey", 0},
    {"tshirtmaddgrey", 0},
    {"tshirtmaddgrn", 0},
    {"tshirtmercgry", 0},
    {"tshirtmercred", 0},
    {"tshirtmercwht", 0},
    {"tshirtproblk", 0},
    {"tshirtprored", 0},
    {"tshirtprowh", 0},
    {"tshirtsuburb", 0},
    {"tshirtwhite", 0},
    {"tshirtzipcrm", 0},
    {"tshirtzipgry", 0},
    {"tuxedo", 0},
    {"valet", 0},
    {"vest", 0},
    {"vestblack", 0},
    {"visor", 0},
    {"watchcro", 0},
    {"watchcro2", 0},
    {"watchgno", 0},
    {"watchgno2", 0},
    {"watchpink", 0},
    {"watchpro", 0},
    {"watchpro2", 0},
    {"watchsub1", 0},
    {"watchsub2", 0},
    {"watchyellow", 0},
    {"watchzip1", 0},
    {"watchzip2", 0},
    {"wcoatblue", 0},
    {"wedge", 0},
    {"worktrcamogrn", 0},
    {"worktrcamogry", 0},
    {"worktrgrey", 0},
    {"worktrkhaki", 0},
    {"zorro", 0},
    {NULL, 0},
};

void ResolveClothesIDs()
{
    ClothesID *curId;

    for (curId = clothesIDs; curId->name; curId++)
        curId->key = CKeyGen::GetUppercaseKey(curId->name);
}

RwTexture *CClothesBuilder::GetClothesTexture(uint32 key, const char *name)
{
    const char *txdName;
    ClothesID *curId;
    RwTexture *ret;

    if (clothesIDs[0].key == 0)
        ResolveClothesIDs();
    if (key == 0)
        return NULL;

    txdName = NULL;
    for (curId = clothesIDs; curId->key; curId++)
    {
        if (curId->key == key)
        {
            txdName = curId->name;
            break;
        }
    }

    TextureDatabaseRuntime *texDB = TextureDatabaseRuntime::GetDatabase(UseHiDetailPlayer() ? "playerhi" : "player");
    TextureDatabaseRuntime::Register(texDB);
    if (name)
    {
        char buffer[256];
        snprintf(buffer, 256, "%s_%s", txdName, name);
        ret = TextureDatabaseRuntime::GetTexture(buffer);
    }
    else
    {
        ret = NULL;
        for (unsigned int i = 0; i < texDB->entries.n(); i++)
        {
            if (!strncmp(texDB->entries[i].name, txdName, strlen(txdName)) &&
                texDB->entries[i].name[strlen(txdName)] == '_')
            {
                ret = TextureDatabaseRuntime::GetTexture(texDB->entries[i].name);
                break;
            }
        }
    }
    TextureDatabaseRuntime::Unregister(texDB);
    return ret;
}
