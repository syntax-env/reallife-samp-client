#include "HandObject.h"
#include "../Animation/RpAnimBlend.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Renderer/specialfx.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../../RWMBR/SDK/src/plcore/rwstring.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include "../../RWMBR/SDK/world/bamateri.h"
#include <string.h>

CHandObject::CHandObject(int32 modelId, CPed *pPed, bool bLeft)
{
    RpClump *pClump = (RpClump *)pPed->GetRwObject();

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);

    m_pOwner = pPed;
    pPed->UpdateRpHAnim();

    m_boneIndex = RpHAnimIDGetIndex(pHierarchy, bLeft ? BONETAG_L_FOREARM : BONETAG_R_FOREARM);

    SetModelIndex(modelId);

    RpAnimBlendClumpInit((RpClump *)m_pRwObject);

    CTxdStore::SetCurrentTxd(CModelInfo::GetModelInfo(pPed->GetModelIndex())->GetTexDictionary(), NULL);
    char buff[64];
    strcpy(buff, CModelInfo::GetModelInfo(pPed->GetModelIndex())->GetModelName());
    m_pTexture = RwTextureRead(buff, NULL);
    if (m_pTexture == NULL)
    {
        rwstrlwr(buff);
        m_pTexture = RwTextureRead(buff, NULL);
    }

    SetStatus(STATUS_SIMPLE);
    SetUsesCollision(false);
    m_nFlags.bStreamingDontDelete = true;
    m_nFlags.bLightObject = true;
    ObjectCreatedBy = GAME_OBJECT;
    SetIsStatic(false);

    CModelInfo::GetModelInfo(modelId)->SetAlpha(255);

    m_firstFrame = true;
}

void CHandObject::ProcessControl()
{
    RpClump *pClump = (RpClump *)m_pOwner->GetRwObject();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);

    RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[m_boneIndex];
    GetMatrix() = CMatrix(pMatrix, false);

    SetIsInSafePosition(true);
    RemoveAndAdd();
}

void CHandObject::PreRender()
{
    RpClump *pClump = (RpClump *)m_pOwner->GetRwObject();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);

    m_pOwner->UpdateRpHAnim();
    m_pOwner->m_nFlags.bDontUpdateHierarchy = true;

    RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[m_boneIndex];
    GetMatrix() = CMatrix(pMatrix, false);

    int32 index = m_boneIndex;

    if (m_firstFrame)
    {
        m_firstFrame = false;
    }
    else
    {
        int32 stackDepth = 0;
        do
        {
            index++;
            pMatrix++;

            RwV3d zeroScale = {0.0f, 0.0f, 0.0f};
            *RwMatrixGetAt(pMatrix) = zeroScale;
            *RwMatrixGetUp(pMatrix) = zeroScale;
            *RwMatrixGetRight(pMatrix) = zeroScale;

            if (pHierarchy->pNodeInfo[index].flags & rpHANIMPUSHPARENTMATRIX)
                stackDepth++;
            else if (pHierarchy->pNodeInfo[index].flags & rpHANIMPOPPARENTMATRIX)
                stackDepth--;
        } while (stackDepth >= 0);
    }

    m_lightingFromCollision = m_pOwner->m_lightingFromCollision;

    UpdateRwMatrix();
    UpdateRwFrame();
    UpdateRpHAnim();
}

void CHandObject::Render()
{
    if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_SPHEREMAP)
        return;

    RpAtomic *pAtomic = GetFirstAtomic((RpClump *)m_pRwObject);
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeometry, 0);

    RpMaterialSetTexture(pMaterial, m_pTexture);

    CObject::Render();
}
