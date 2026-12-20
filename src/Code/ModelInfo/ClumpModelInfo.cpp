#include "ClumpModelInfo.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/General.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Renderer/2DEffect.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../../RWMBR/SDK/tool/anim/rtanim.h"
#include <string.h>

// defined in NodeNamePlugin.cpp; which header declares it isn't in the DWARF
const char *GetFrameNodeName(RwFrame *pFrame);

void CheckBones(RpHAnimHierarchy *pHier)
{
}

void CClumpModelInfo::Init()
{
    CBaseModelInfo::Init();

    m_animFileIndex = -1;
}

void CClumpModelInfo::Shutdown()
{
    CBaseModelInfo::Shutdown();
}

void CClumpModelInfo::DeleteRwObject()
{
    if (m_pRwObject)
    {
        RpAtomic *pAtomic = Get2DEffectAtomic((RpClump *)m_pRwObject);
        if (pAtomic)
        {
            RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

            m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
        }

        RpClumpDestroy((RpClump *)m_pRwObject);
        m_pRwObject = NULL;

        RemoveTexDictionaryRef();
        if (GetAnimFileIndex() != -1)
            CAnimManager::RemoveAnimBlockRef(GetAnimFileIndex());

        if (GetWasCollisionStreamedWithModel())
            DeleteCollisionModel();
    }
}

static RpAtomic *SetHierarchyForSkinAtomic(RpAtomic *pAtomic, void *data)
{
    if (data)
    {
        RpSkinAtomicSetHAnimHierarchy(pAtomic, (RpHAnimHierarchy *)data);
        return NULL;
    }

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromFrame(RpAtomicGetFrame(pAtomic));

    RpSkinAtomicSetHAnimHierarchy(pAtomic, pHierarchy);

    return pAtomic;
}

static RpAtomic *SetAtomicPipeCB(RpAtomic *pAtomic, void *data)
{
    CClumpModelInfo *clumpMI = (CClumpModelInfo *)data;

    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
    {
        CCustomBuildingRenderer::AtomicSetup(pAtomic);
    }
    else if (CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
    {
        CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
    }

    return pAtomic;
}

void CClumpModelInfo::SetClump(RpClump *pClump)
{
    RpGeometry *pGeom;

    if (m_pRwObject)
    {
        RpAtomic *pAtomic = Get2DEffectAtomic((RpClump *)m_pRwObject);
        if (pAtomic)
        {
            pGeom = RpAtomicGetGeometry(pAtomic);

            m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
        }
    }

    m_pRwObject = (RwObject *)pClump;

    if (pClump)
    {
        RpAtomic *pAtomic = Get2DEffectAtomic(pClump);
        if (pAtomic)
        {
            pGeom = RpAtomicGetGeometry(pAtomic);

            m_num2dEffects += RpGeometryGetNum2dEffects(pGeom);
        }
    }

    CVisibilityPlugins::SetClumpModelInfo((RpClump *)m_pRwObject, this);

    AddTexDictionaryRef();
    if (GetAnimFileIndex() != -1)
        CAnimManager::AddAnimBlockRef(GetAnimFileIndex());

    RpClumpForAllAtomics(pClump, SetAtomicPipeCB, this);

    if (IsClumpSkinned(pClump))
    {
        if (GetHasComplexHierarchy())
        {
            RpClumpForAllAtomics(pClump, SetHierarchyForSkinAtomic, NULL);
            return;
        }

        RwFrame *pFrame;  // unused

        RpAtomic *pAtomic = GetFirstAtomic(pClump);
        RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
        RpGeometryGetMorphTarget(pGeom, 0)->boundingSphere.radius *= 1.2f;

        RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMCLUMP(pClump);
        RpClumpForAllAtomics(pClump, SetHierarchyForSkinAtomic, pHierarchy);

        pAtomic = GETATOMICFROMCLUMP(pClump);
        RpSkin *pSkin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));
        pGeom = RpAtomicGetGeometry(pAtomic);
        if (RpSkinGetVertexBoneWeights(pSkin))
        {
            for (int32 i = 0; i < pGeom->numVertices; i++)
            {
                RwMatrixWeights *pW = (RwMatrixWeights *)&RpSkinGetVertexBoneWeights(pSkin)[i];
                const float w = pW->w0 + pW->w1 + pW->w2 + pW->w3;
                pW->w0 /= w;
                pW->w1 /= w;
                pW->w2 /= w;
                pW->w3 /= w;
            }
        }

        pHierarchy->flags = rpHANIMHIERARCHYUPDATEMODELLINGMATRICES | rpHANIMHIERARCHYUPDATELTMS;
    }
}

RwObject *CClumpModelInfo::CreateInstance(RwMatrix *pMatrix)
{
    if (m_pRwObject == NULL)
        return NULL;

    RpClump *pClump = (RpClump *)CreateInstance();
    RwFrame *pFrame = RpClumpGetFrame(pClump);
    *RwFrameGetMatrix(pFrame) = *pMatrix;

    return (RwObject *)pClump;
}

RwObject *CClumpModelInfo::CreateInstance()
{
    if (m_pRwObject == NULL)
        return NULL;

    AddRef();

    RpClump *pClump = RpClumpClone((RpClump *)m_pRwObject);

    if (IsClumpSkinned(pClump) && !GetHasComplexHierarchy())
    {
        RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMCLUMP(pClump);
        RpClumpForAllAtomics(pClump, SetHierarchyForSkinAtomic, pHierarchy);

        RpHAnimAnimation *pAnim = RpAnimBlendCreateAnimationForHierarchy(pHierarchy);

        RtAnimInterpolatorSetCurrentAnim(pHierarchy->currentAnim, pAnim);

        pHierarchy->flags = rpHANIMHIERARCHYUPDATEMODELLINGMATRICES | rpHANIMHIERARCHYUPDATELTMS;
    }

    if (GetIsAnimated())
    {
        RpAnimBlendClumpInit(pClump);

        CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock(m_animFileIndex);

        CAnimBlendHierarchy *pHier = CAnimManager::GetAnimation(GetHashKey(), pAnimBlock);

        if (pHier)
            CAnimManager::BlendAnimation(pClump, pHier, ABA_FLAG_ISLOOPED, 1.0f);
    }

    RemoveRef();

    return (RwObject *)pClump;
}

void CClumpModelInfo::SetAnimFile(const char *pName)
{
    if (!strcasecmp(pName, "null"))
        return;

    // m_animFileIndex holds a copy of the name until ConvertAnimFileIndex swaps it for the animation block's index
    m_animFileIndex = (u_native) new char[strlen(pName) + 1];
    strcpy((char *)m_animFileIndex, pName);
}

void CClumpModelInfo::ConvertAnimFileIndex()
{
    if (m_animFileIndex == -1)
        return;

    int32 index = CAnimManager::GetAnimationBlockIndex((char *)m_animFileIndex);

    delete[] (char *)m_animFileIndex;
    m_animFileIndex = index;
}

RpAtomic *CClumpModelInfo::SetAtomicRendererCB(RpAtomic *pAtomic, void *pData)
{
    CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, (RpAtomicCallBackRender)pData);

    return pAtomic;
}

RwFrame *CClumpModelInfo::FindFrameFromNameCB(RwFrame *pFrame, void *pData)
{
    if (CGeneral::faststricmp(((RwObjectNameAssoc *)pData)->pName, GetFrameNodeName(pFrame)) == 0)
    {
        ((RwObjectNameAssoc *)pData)->pObject = (RwObject *)pFrame;
        return NULL;
    }

    RwFrameForAllChildren(pFrame, FindFrameFromNameCB, pData);
    if (((RwObjectNameAssoc *)pData)->pObject)
        return NULL;

    return pFrame;
}

RwFrame *CClumpModelInfo::FindFrameFromNameWithoutIdCB(RwFrame *pFrame, void *pData)
{
    if (CVisibilityPlugins::GetFrameHierarchyId(pFrame) == 0 &&
        CGeneral::faststricmp(((RwObjectNameAssoc *)pData)->pName, GetFrameNodeName(pFrame)) == 0)
    {
        ((RwObjectNameAssoc *)pData)->pObject = (RwObject *)pFrame;
        return NULL;
    }

    RwFrameForAllChildren(pFrame, FindFrameFromNameWithoutIdCB, pData);
    if (((RwObjectNameAssoc *)pData)->pObject)
        return NULL;

    return pFrame;
}

RwFrame *CClumpModelInfo::FindFrameFromIdCB(RwFrame *pFrame, void *pData)
{
    if (((RwObjectIdAssoc *)pData)->id == CVisibilityPlugins::GetFrameHierarchyId(pFrame))
    {
        ((RwObjectIdAssoc *)pData)->pObject = (RwObject *)pFrame;
        return NULL;
    }

    RwFrameForAllChildren(pFrame, FindFrameFromIdCB, pData);
    if (((RwObjectIdAssoc *)pData)->pObject)
        return NULL;

    return pFrame;
}

RwFrame *CClumpModelInfo::FillFrameArrayCB(RwFrame *pFrame, void *pData)
{
    int32 id = CVisibilityPlugins::GetFrameHierarchyId(pFrame);
    if (id > 0)
        ((RwFrame **)pData)[id] = pFrame;

    RwFrameForAllChildren(pFrame, FillFrameArrayCB, pData);

    return pFrame;
}

RwFrame *CClumpModelInfo::GetFrameFromId(RpClump *pClump, int32 id)
{
    RwObjectIdAssoc assoc;

    assoc.pObject = NULL;
    assoc.id = id;

    RwFrameForAllChildren(RpClumpGetFrame(pClump), FindFrameFromIdCB, &assoc);

    return (RwFrame *)assoc.pObject;
}

RwFrame *CClumpModelInfo::GetFrameFromName(RpClump *pClump, const char *pName)
{
    RwObjectNameAssoc assoc;

    assoc.pObject = NULL;
    assoc.pName = pName;

    RwFrameForAllChildren(RpClumpGetFrame(pClump), FindFrameFromNameCB, &assoc);

    return (RwFrame *)assoc.pObject;
}

void CClumpModelInfo::FillFrameArray(RpClump *pClump, RwFrame **ppFrame)
{
    RwFrameForAllChildren(RpClumpGetFrame(pClump), FillFrameArrayCB, ppFrame);
}

void CClumpModelInfo::SetFrameIds(RwObjectNameIdAssocation *pAssocArray)
{
    int32 i;

    for (i = 0; pAssocArray[i].pName != NULL; i++)
    {
        if (!(pAssocArray[i].flags & VEHCOMP_NO_FRAME_ID))
        {
            RwObjectNameAssoc nameAssoc;

            nameAssoc.pObject = NULL;
            nameAssoc.pName = pAssocArray[i].pName;

            RwFrameForAllChildren(RpClumpGetFrame((RpClump *)m_pRwObject), FindFrameFromNameWithoutIdCB, &nameAssoc);

            if (nameAssoc.pObject)
                CVisibilityPlugins::SetFrameHierarchyId((RwFrame *)nameAssoc.pObject, pAssocArray[i].hierId);
        }
    }
}
