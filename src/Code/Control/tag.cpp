#include "tag.h"
#include "garages.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Maths/Rect.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../RwStuff/VisibilityPlugins.h"

CTagManager::TagDesc CTagManager::ms_tagDesc[MAX_NUM_TAGS];
uint32 CTagManager::ms_numTags;
uint32 CTagManager::ms_numTagged;

void CTagManager::Init()
{
    ms_numTags = 0;
    ms_numTagged = 0;
}

void CTagManager::ShutdownForRestart()
{
    int32 i = ms_numTags;
    while (i--)
    {
        ms_tagDesc[i].m_alpha = 0;
    }
    ms_numTagged = 0;
}

CVector &CTagManager::GetTagPos(int32 i)
{
    return ms_tagDesc[i].m_pEntity->GetPosition();
}

void CTagManager::AddTag(CEntity *pEntity)
{
    ms_tagDesc[ms_numTags].m_pEntity = pEntity;
    ms_tagDesc[ms_numTags].m_alpha = 0;
    ms_numTags++;
}

CTagManager::TagDesc *CTagManager::FindTagDesc(CEntity *pEntity)
{
    int32 i = ms_numTags;
    while (i--)
    {
        if (ms_tagDesc[i].m_pEntity == pEntity)
            return &ms_tagDesc[i];
    }

    return NULL;
}

bool CTagManager::IsTag(const CEntity *pEntity)
{
    CAtomicModelInfo *pModelInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    if (pModelInfo->GetRwModelType() == rpATOMIC)
        return pModelInfo->GetIsTag() && !pModelInfo->AsAtomicModelInfoPtr()->GetIsUpgrade();

    return false;
}

void CTagManager::SetAlpha(CEntity *pEntity, uint8 alpha)
{
    bool bJustSprayed = false;

    if (pEntity->GetRwObject())
        SetAlpha((RpAtomic *)pEntity->GetRwObject(), alpha);

    TagDesc *pTag = FindTagDesc(pEntity);

    if (alpha > TAG_SPRAYED_ALPHA && pTag->m_alpha <= TAG_SPRAYED_ALPHA)
        bJustSprayed = true;

    pTag->m_alpha = alpha;
    UpdateNumTagged();

    if (bJustSprayed && !TheCamera.m_WideScreenOn)
    {
        if (ms_numTagged == ms_numTags)
            CGarages::TriggerMessage((char *)"TAG_ALL", -1, 5000, -1);
        else
            CGarages::TriggerMessage((char *)"TAG_ONE", ms_numTagged, 5000, ms_numTags);
    }
}

void CTagManager::SetAlpha(RpAtomic *pAtomic, uint8 alpha)
{
    CVisibilityPlugins::SetUserValue(pAtomic, alpha);
}

uint8 CTagManager::GetAlpha(CEntity *pEntity)
{
    if (pEntity->GetRwObject())
        return GetAlpha((RpAtomic *)pEntity->GetRwObject());
    else
    {
        TagDesc *pTag = FindTagDesc(pEntity);
        return pTag->m_alpha;
    }
}

uint8 CTagManager::GetAlpha(RpAtomic *pAtomic)
{
    return CVisibilityPlugins::GetUserValue(pAtomic);
}

void CTagManager::ResetAlpha(CEntity *pEntity)
{
    if (pEntity->GetRwObject())
        SetAlpha((RpAtomic *)pEntity->GetRwObject(), FindTagDesc(pEntity)->m_alpha);
}

void CTagManager::SetAlphaInArea(CRect &area, uint8 alpha)
{
    int32 i = ms_numTags;
    while (i--)
    {
        if (area.IsInside(ms_tagDesc[i].m_pEntity->GetPosition()))
        {
            if (ms_tagDesc[i].m_pEntity->GetRwObject())
                SetAlpha((RpAtomic *)ms_tagDesc[i].m_pEntity->GetRwObject(), alpha);
            ms_tagDesc[i].m_alpha = alpha;
        }
    }
    UpdateNumTagged();
}

int CTagManager::GetPercentageTaggedInArea(CRect &area)
{
    int32 numTagsInside = 0;
    int32 numTaggedInside = 0;

    int32 i = ms_numTags;
    while (i--)
    {
        if (area.IsInside(ms_tagDesc[i].m_pEntity->GetPosition()))
        {
            numTagsInside++;
            if (ms_tagDesc[i].m_alpha > TAG_SPRAYED_ALPHA)
                numTaggedInside++;
        }
    }

    return (float)numTaggedInside / (float)numTagsInside * 100.0f;
}

int CTagManager::GetPercentageTagged()
{
    return (float)ms_numTagged / (float)ms_numTags * 100.0f;
}

void CTagManager::UpdateNumTagged()
{
    ms_numTagged = 0;
    int32 i = ms_numTags;
    while (i--)
    {
        if (ms_tagDesc[i].m_alpha > TAG_SPRAYED_ALPHA)
            ms_numTagged++;
    }
}

CEntity *CTagManager::GetNearestTag(const CVector &posn)
{
    float nearestDist = FLT_MAX;
    int32 nearestTag = -1;
    int32 i = ms_numTags;

    while (i--)
    {
        const CVector &tagPosn = ms_tagDesc[i].m_pEntity->GetPosition();
        float dx = posn.x - tagPosn.x;
        float dy = posn.y - tagPosn.y;
        float dist = dx * dx + dy * dy;
        if (dist < nearestDist)
        {
            nearestDist = dist;
            nearestTag = i;
        }
    }

    return ms_tagDesc[nearestTag].m_pEntity;
}

void CTagManager::SetupAtomic(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeom, 1);

    pMaterial->pipeline = NULL;

    RwUInt32 flags = RpGeometryGetFlags(pGeom);
    flags |= rpGEOMETRYMODULATEMATERIALCOLOR;
    RpGeometrySetFlags(pGeom, flags);

    SetAlpha(pAtomic, 0);
}

void CTagManager::RenderTagForPC(RpAtomic *pAtomic)
{
    RwRGBA matCol;
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeom, 1);
    matCol = *RpMaterialGetColor(pMaterial);
    matCol.alpha = GetAlpha(pAtomic) * CVisibilityPlugins::GetUserValue(pAtomic) / 255;
    RpMaterialSetColor(pMaterial, &matCol);

    RpAtomicRender(pAtomic);
}
