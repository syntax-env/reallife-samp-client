#include "handy.h"
#include "../Core/KeyGen.h"
#include "../Core/TimeCycle.h"
#include "../Maths/Vector.h"
#include "../Renderer/2DEffect.h"
#include "../../RWMBR/SDK/include/mbr/rpskin.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/bavector.h"
#include "../../RWMBR/SDK/tool/anim/rtanim.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include "../../RWMBR/SDK/world/bamateri.h"
#include "../../RWMBR/SDK/world/bamesh.h"
#include <string.h>

void CreateDebugFont()
{
}

void DestroyDebugFont()
{
}

void ObrsPrintfString(const char *pString, short X, short Y)
{
}

void FlushObrsPrintfs()
{
}

void DefinedState()
{
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
    RwRenderStateSet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEBORDERCOLOR, (void *)RWRGBALONG(0, 0, 0, 255));
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEFOGCOLOR, (void *)RWRGBALONG(CTimeCycle::GetFogRed(), CTimeCycle::GetFogGreen(),
                                                               CTimeCycle::GetFogBlue(), 255));
    RwRenderStateSet(rwRENDERSTATEFOGTYPE, (void *)rwFOGTYPELINEAR);

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)2);
}

void DefinedState2d()
{
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
    RwRenderStateSet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEBORDERCOLOR, (void *)RWRGBALONG(0, 0, 0, 255));
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)2);
}

RpAtomic *GetFirstAtomicCallback(RpAtomic *pAtomic, void *pData)
{
    *(RpAtomic **)pData = pAtomic;
    return NULL;
}

RpAtomic *GetFirstAtomic(RpClump *pClump)
{
    RpAtomic *pAtomic = NULL;

    RpClumpForAllAtomics(pClump, GetFirstAtomicCallback, &pAtomic);
    return pAtomic;
}

RpAtomic *Get2DEffectAtomicCallback(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    if (RpGeometryGetNum2dEffects(pGeom) != 0)
    {
        *(RpAtomic **)pData = pAtomic;
        return NULL;
    }

    return pAtomic;
}

RpAtomic *Get2DEffectAtomic(RpClump *pClump)
{
    RpAtomic *pAtomic = NULL;

    RpClumpForAllAtomics(pClump, Get2DEffectAtomicCallback, &pAtomic);
    return pAtomic;
}

RwObject *GetFirstObjectCallback(RwObject *pObject, void *pData)
{
    *(RwObject **)pData = pObject;
    return NULL;
}

RwObject *GetFirstObject(RwFrame *pFrame)
{
    RwObject *pObject = NULL;

    RwFrameForAllObjects(pFrame, GetFirstObjectCallback, &pObject);
    return pObject;
}

RwObject *GetSecondObjectCallback(RwObject *pObject, void *pData)
{
    if (*(RwObject **)pData)
    {
        *(RwObject **)pData = pObject;
        return NULL;
    }

    *(RwObject **)pData = pObject;
    return pObject;
}

RwObject *GetSecondObject(RwFrame *pFrame)
{
    RwObject *pObject = NULL;

    RwFrameForAllObjects(pFrame, GetSecondObjectCallback, &pObject);
    return pObject;
}

RwFrame *GetFirstFrameCallback(RwFrame *pFrame, void *pData)
{
    *(RwFrame **)pData = pFrame;
    return NULL;
}

RwFrame *GetFirstChild(RwFrame *pFrame)
{
    RwFrame *pChild = NULL;

    RwFrameForAllChildren(pFrame, GetFirstFrameCallback, &pChild);
    return pChild;
}

RwTexture *GetFirstTextureCallback(RwTexture *pTexture, void *pData)
{
    *(RwTexture **)pData = pTexture;
    return NULL;
}

RwTexture *GetFirstTexture(RwTexDictionary *pTxd)
{
    RwTexture *pTexture = NULL;

    RwTexDictionaryForAllTextures(pTxd, GetFirstTextureCallback, &pTexture);
    return pTexture;
}

static bool b_cbsUseLTM = true;

static RpAtomic *cbsCalcMeanBSphereCenterCB(RpAtomic *pAtomic, void *data)
{
    CVector *pCenter = (CVector *)data;
    RpClump *pClump = pAtomic->clump;
    CVector AtomicCenter;

    if (b_cbsUseLTM)
    {
        RwV3dTransformPoints(&AtomicCenter, &RpAtomicGetBoundingSphere(pAtomic)->center, 1,
                             RwFrameGetLTM(RpClumpGetFrame(pClump)));
    }
    else
    {
        RwV3dTransformPoints(&AtomicCenter, &RpAtomicGetBoundingSphere(pAtomic)->center, 1,
                             RwFrameGetMatrix(RpClumpGetFrame(pClump)));
    }

    *pCenter += AtomicCenter;

    return pAtomic;
}

static RpAtomic *cbsCalcMeanBSphereRadiusCB(RpAtomic *pAtomic, void *data)
{
    RwSphere *TestSphere = (RwSphere *)data;
    RpClump *pClump = pAtomic->clump;
    RwSphere *AtomicSphere = RpAtomicGetBoundingSphere(pAtomic);
    CVector AtomicCenter;

    if (b_cbsUseLTM)
    {
        RwV3dTransformPoints(&AtomicCenter, &RpAtomicGetBoundingSphere(pAtomic)->center, 1,
                             RwFrameGetLTM(RpClumpGetFrame(pClump)));
    }
    else
    {
        RwV3dTransformPoints(&AtomicCenter, &RpAtomicGetBoundingSphere(pAtomic)->center, 1,
                             RwFrameGetMatrix(RpClumpGetFrame(pClump)));
    }

    CVector PQ = AtomicCenter - CVector(TestSphere->center);
    const float PQlen = PQ.Magnitude() + AtomicSphere->radius;

    if (TestSphere->radius < PQlen)
    {
        TestSphere->radius = PQlen;
    }

    return pAtomic;
}

RpClump *RpClumpGetBoundingSphere(RpClump *pClump, RwSphere *pSphere, bool bUseLTM)
{
    b_cbsUseLTM = bUseLTM;

    if (pClump == NULL || pSphere == NULL)
        return NULL;

    memset(pSphere, 0, sizeof(RwSphere));

    float NumAtomics = RpClumpGetNumAtomics(pClump);
    if (NumAtomics <= 0)
        return NULL;

    CVector CenterOfSphere(0.0f, 0.0f, 0.0f);
    RpClumpForAllAtomics(pClump, cbsCalcMeanBSphereCenterCB, &CenterOfSphere);
    CenterOfSphere /= NumAtomics;

    RwSphere TestSphere;
    TestSphere.center = CenterOfSphere;
    TestSphere.radius = 0.0f;
    RpClumpForAllAtomics(pClump, cbsCalcMeanBSphereRadiusCB, &TestSphere);

    RwMatrix matW2L;
    if (b_cbsUseLTM)
        RwMatrixInvert(&matW2L, RwFrameGetLTM(RpClumpGetFrame(pClump)));
    else
        RwMatrixInvert(&matW2L, RwFrameGetMatrix(RpClumpGetFrame(pClump)));

    RwV3dTransformPoints(&TestSphere.center, &TestSphere.center, 1, &matW2L);

    pSphere->radius = TestSphere.radius;
    pSphere->center = TestSphere.center;

    return pClump;
}

static RpAtomic *GetSkinHierarchy(RpAtomic *pAtomic, void *data)
{
    *(RpHAnimHierarchy **)data = RpSkinAtomicGetHAnimHierarchy(pAtomic);
    return NULL;
}

RpHAnimHierarchy *GetAnimHierarchyFromSkinClump(RpClump *pClump)
{
    RpHAnimHierarchy *pHierarchy = NULL;

    RpClumpForAllAtomics(pClump, GetSkinHierarchy, &pHierarchy);
    return pHierarchy;
}

static RwFrame *GetChildFrameHierarchy(RwFrame *pFrame, void *data)
{
    RpHAnimHierarchy *hierarchy = RpHAnimFrameGetHierarchy(pFrame);

    if (hierarchy == NULL)
    {
        RwFrameForAllChildren(pFrame, GetChildFrameHierarchy, data);
    }
    else
    {
        *(RpHAnimHierarchy **)data = hierarchy;
        pFrame = NULL;
    }

    return pFrame;
}

RpHAnimHierarchy *GetAnimHierarchyFromFrame(RwFrame *pFrame)
{
    RpHAnimHierarchy *pHierarchy = NULL;

    GetChildFrameHierarchy(pFrame, &pHierarchy);

    if (pHierarchy)
    {
        return pHierarchy;
    }

    RwFrameForAllChildren(pFrame, GetChildFrameHierarchy, &pHierarchy);

    return pHierarchy;
}

RpHAnimHierarchy *GetAnimHierarchyFromClump(RpClump *pClump)
{
    return GetAnimHierarchyFromFrame(RpClumpGetFrame(pClump));
}

static void SkinGetSkinToBoneMatrix(RwMatrix *target, RpSkin *pSkin, int32 index)
{
    const RwMatrix *const SkinToBoneMatrices = RpSkinGetSkinToBoneMatrices(pSkin);

    *target = SkinToBoneMatrices[index];
}

static void SkinGetBoneToSkinMatrix(RwMatrix *target, RpSkin *pSkin, int32 index)
{
    RwMatrix SkinToBone;

    SkinGetSkinToBoneMatrix(&SkinToBone, pSkin, index);

    RwMatrixInvert(target, &SkinToBone);
}

struct _boneTranslation
{
    RwUInt32 parent;  // 0x0
    RwV3d offset;  // 0x4
};

static _boneTranslation BoneTranslations[64];

void SkinGetBonePositions(RpClump *pClump)
{
    static bool bBoneTranslationsExtracted = false;

    if (bBoneTranslationsExtracted)
        return;

    bBoneTranslationsExtracted = true;

    RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
    RpSkin *pSkin = GETSKINFROMATOMIC(pAtomic);
    RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    uint32 stack[32];
    uint32 nStack = 0;
    int32 parentIndex = 0;

    BoneTranslations[0].offset.x = 0.0f;
    BoneTranslations[0].offset.y = 0.0f;
    BoneTranslations[0].offset.z = 0.0f;
    BoneTranslations[0].parent = -1;

    const int32 numBones = RpSkinGetNumBones(pSkin);

    for (int32 currentIndex = 1; currentIndex < numBones; currentIndex++)
    {
        RwMatrix currentBoneToSkin;
        RwMatrix parentSkinToBone;

        SkinGetBoneToSkinMatrix(&currentBoneToSkin, pSkin, currentIndex);
        SkinGetSkinToBoneMatrix(&parentSkinToBone, pSkin, parentIndex);

        RwV3dTransformPoints(&BoneTranslations[currentIndex].offset, RwMatrixGetPos(&currentBoneToSkin), 1,
                             &parentSkinToBone);

        BoneTranslations[currentIndex].parent = parentIndex;

        uint32 flags = pHierarchy->pNodeInfo[currentIndex].flags;

        if (flags & rpHANIMPUSHPARENTMATRIX)
            stack[++nStack] = parentIndex;

        if (flags & rpHANIMPOPPARENTMATRIX)
            parentIndex = stack[nStack--];
        else
            parentIndex = currentIndex;
    }
}

void SkinSetBonePositions(RpClump *pClump)
{
    RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
    RpSkin *pSkin = GETSKINFROMATOMIC(pAtomic);
    RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    RwMatrix *const matrices = RpHAnimHierarchyGetMatrixArray(pHierarchy);

    const int32 numBones = RpSkinGetNumBones(pSkin);

    for (int32 i = 1; i < numBones; i++)
    {
        RwV3dTransformPoints(&matrices[i].pos, &BoneTranslations[i].offset, 1, &matrices[BoneTranslations[i].parent]);
    }
}

void SkinGetBonePositionsToTable(RpClump *pClump, RwV3d *TransTable)
{
    if (TransTable == NULL)
        return;

    RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
    RpSkin *pSkin = GETSKINFROMATOMIC(pAtomic);
    RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    uint32 stack[32];
    uint32 nStack = 0;
    int32 parentIndex = 0;

    TransTable[0].x = 0.0f;
    TransTable[0].y = 0.0f;
    TransTable[0].z = 0.0f;

    int32 numBones = RpSkinGetNumBones(pSkin);

    for (int32 currentIndex = 1; currentIndex < numBones; currentIndex++)
    {
        RwMatrix currentBoneToSkin;
        RwMatrix parentSkinToBone;

        SkinGetBoneToSkinMatrix(&currentBoneToSkin, pSkin, currentIndex);
        SkinGetSkinToBoneMatrix(&parentSkinToBone, pSkin, parentIndex);

        RwV3dTransformPoints(&TransTable[currentIndex], RwMatrixGetPos(&currentBoneToSkin), 1, &parentSkinToBone);

        uint32 flags = pHierarchy->pNodeInfo[currentIndex].flags;

        if (flags & rpHANIMPUSHPARENTMATRIX)
            stack[++nStack] = parentIndex;

        if (flags & rpHANIMPOPPARENTMATRIX)
            parentIndex = stack[nStack--];
        else
            parentIndex = currentIndex;
    }
}

RpAtomic *AtomicRemoveAnimFromSkinCB(RpAtomic *pAtomic, void *data)
{
    RpSkin *pSkin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));

    if (pSkin)
    {
        RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMATOMIC(pAtomic);

        if (pHierarchy)
        {
            if (pHierarchy->currentAnim->pCurrentAnim)
                RtAnimAnimationDestroy(pHierarchy->currentAnim->pCurrentAnim);
            pHierarchy->currentAnim->pCurrentAnim = NULL;
        }
    }

    return pAtomic;
}

bool8 RpAtomicConvertGeometryToTL(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    uint32 flags = RpGeometryGetFlags(pGeom);

    if ((flags & (rpGEOMETRYTRISTRIP | rpGEOMETRYNATIVE)) != rpGEOMETRYTRISTRIP)
    {
        return false;
    }

    pGeom = RpGeometryLock(pGeom, rpGEOMETRYLOCKALL);

    flags &= ~rpGEOMETRYTRISTRIP;
    RpGeometrySetFlags(pGeom, flags);

    RpGeometryUnlock(pGeom);

    return true;
}

bool8 RpAtomicConvertGeometryToTS(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    uint32 flags = RpGeometryGetFlags(pGeom);

    if (flags & (rpGEOMETRYTRISTRIP | rpGEOMETRYNATIVE))
    {
        return false;
    }

    pGeom = RpGeometryLock(pGeom, rpGEOMETRYLOCKALL);

    flags |= rpGEOMETRYTRISTRIP;
    RpGeometrySetFlags(pGeom, flags);

    RpGeometryUnlock(pGeom);

    return true;
}

static RpAtomic *atomicConvertToTLcb(RpAtomic *atomic, void *pData)
{
    bool8 *pretval = (bool8 *)pData;

    if (!RpAtomicConvertGeometryToTL(atomic))
    {
        *pretval = false;
    }

    return atomic;
}

bool8 RpClumpConvertGeometryToTL(RpClump *pClump)
{
    bool8 retval = true;

    RpClumpForAllAtomics(pClump, atomicConvertToTLcb, &retval);
    return retval;
}

static RpAtomic *atomicConvertToTScb(RpAtomic *atomic, void *pData)
{
    bool8 *pretval = (bool8 *)pData;

    if (!RpAtomicConvertGeometryToTS(atomic))
    {
        *pretval = false;
    }

    return atomic;
}

bool8 RpClumpConvertGeometryToTS(RpClump *pClump)
{
    bool8 retval = true;

    RpClumpForAllAtomics(pClump, atomicConvertToTScb, &retval);
    return retval;
}

RpMaterial *forceLinearFilteringMatTexturesCB(RpMaterial *pMaterial, void *data)
{
    RwTexture *pTexture = pMaterial->texture;

    if (pTexture)
    {
        RwTextureSetFilterMode(pTexture, (RwTextureFilterMode)(uintptr_t)data);
    }

    return pMaterial;
}

bool8 SetFilterModeOnAtomicsTextures(RpAtomic *pAtomic, RwTextureFilterMode filterMode)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, forceLinearFilteringMatTexturesCB, (void *)filterMode);
    return true;
}

RpAtomic *forceLinearFilteringAtomicsCB(RpAtomic *pAtomic, void *data)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, forceLinearFilteringMatTexturesCB, data);
    return pAtomic;
}

bool8 SetFilterModeOnClumpsTextures(RpClump *pClump, RwTextureFilterMode filterMode)
{
    RpClumpForAllAtomics(pClump, forceLinearFilteringAtomicsCB, (void *)filterMode);
    return true;
}

bool8 RpGeometryReplaceOldMaterialWithNewMaterial(RpGeometry *pGeometry, RpMaterial *pOldMaterial,
                                                  RpMaterial *pNewMaterial)
{
    RpMesh *pMesh = (RpMesh *)(pGeometry->mesh + 1);
    bool8 retval = false;

    const int32 numMeshes = pGeometry->mesh->numMeshes;
    for (int32 i = 0; i < numMeshes; i++, pMesh++)
    {
        if (pMesh->material == pOldMaterial)
        {
            const int32 index = _rpMaterialListFindMaterialIndex(&pGeometry->matList, pOldMaterial);

            RpMaterialDestroy(pMesh->material);

            pGeometry->matList.materials[index] = pNewMaterial;
            pMesh->material = pNewMaterial;

            pNewMaterial->refCount++;

            retval = true;
        }
    }

    return retval;
}

RwTexture *RwTexDictionaryFindHashNamedTexture(RwTexDictionary *pTxd, uint32 hashKey)
{
    RwTexture *result;
    RwLLLink *end, *cur;

    cur = rwLinkListGetFirstLLLink(&pTxd->texturesInDict);
    end = rwLinkListGetTerminator(&pTxd->texturesInDict);

    while (cur != end)
    {
        result = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        if (CKeyGen::GetUppercaseKey(result->name) == hashKey)
        {
            return result;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

RwBool RwIm2DRenderPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices)
{
    return RwIm2DRenderPrimitive(primType, vertices, numVertices);
}

RwBool RwIm2DRenderIndexedPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices,
                                           RwImVertexIndex *indices, RwInt32 numIndices)
{
    return RwIm2DRenderIndexedPrimitive(primType, vertices, numVertices, indices, numIndices);
}

RwBool RwIm2DRenderTriangle_BUGFIX(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2,
                                   RwInt32 vert3)
{
    return RwIm2DRenderTriangle(vertices, numVertices, vert1, vert2, vert3);
}

RwBool RwIm2DRenderLine_BUGFIX(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2)
{
    return RwIm2DRenderLine(vertices, numVertices, vert1, vert2);
}
