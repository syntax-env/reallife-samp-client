#include "Entity.h"
#include "General.h"
#include "../Renderer/specialfx.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Control/tag.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../Animation/RpAnimBlend.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Renderer/Streaming.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../RwStuff/handy.h"
#include "Physical.h"
#include "PtrList.h"
#include "World.h"
#include "Camera.h"
#include "Timer.h"
#include "ModelIndices.h"
#include "../Maths/Rect.h"
#include "../Objects/Object.h"
#include "../Renderer/glass.h"
#include "../Renderer/2DEffect.h"
#include "../Control/trafficlights.h"
#include "../Vehicles/Vehicle.h"
#include "../Buildings/Building.h"
#include "../Peds/Ped.h"
#include "../Peds/PedAttractor.h"
#include "Dummy.h"
#include "../Effects/fx.h"
#include "../Control/script.h"
#include "../Control/entryexits.h"
#include "../Renderer/fluff.h"
#include "Clock.h"
#include "../Renderer/weather.h"
#include "../Renderer/windmodifiers.h"
#include "TimeCycle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Control/pickups.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/CustomRoadsignMgr.h"
#include "ModelIds.h"

// RenderWare's UV animation plugin (rpuvanim.h, not hand-written yet)
RwBool RpMaterialUVAnimExists(const RpMaterial *material);
RpMaterial *RpMaterialUVAnimAddAnimTime(RpMaterial *material, RwReal deltaTime);
RpMaterial *RpMaterialUVAnimApplyUpdate(RpMaterial *material);
// RenderWare's MatFX plugin (rpmatfx.h, not hand-written yet)
RwBool RpMatFXAtomicQueryEffects(RpAtomic *atomic);

// defined in Building.cpp, Vehicle.cpp and Object.cpp; where they're declared is unknown
bool IsBuildingPointerValid(CBuilding *pBuilding);
bool IsVehiclePointerValid(CVehicle *pVehicle);
bool IsObjectPointerValid(CObject *pObject);

float WindTabel[16] = {1.0f, 0.5f, 0.2f, 0.7f, 0.4f, 1.0f, 0.5f, 0.3f, 0.2f, 0.1f, 0.7f, 0.6f, 0.3f, 1.0f, 0.5f, 0.2f};

float BannerWindTabel[32] = {0.0f,  0.3f,  0.6f,  0.85f, 0.99f, 0.97f, 0.65f, 0.15f, -0.1f,  0.0f,  0.35f,
                             0.57f, 0.55f, 0.35f, 0.45f, 0.67f, 0.73f, 0.45f, 0.25f, 0.35f,  0.35f, 0.11f,
                             0.13f, 0.21f, 0.28f, 0.28f, 0.22f, 0.1f,  0.0f,  -0.1f, -0.17f, -0.12f};

int32 gBuildings;
int32 numBBfailed;

CEntity::CEntity()
{
    SetType(ENTITY_TYPE_NOTHING);
    m_info.nStatus = STATUS_ABANDONED;
    m_nFlags.bUsesCollision = false;
    m_nFlags.bCollisionProcessed = false;
    m_nFlags.bIsStatic = false;
    m_nFlags.bHasContacted = false;
    m_nFlags.bIsStuck = false;
    m_nFlags.bIsInSafePosition = false;
    m_nFlags.bWasPostponed = false;
    m_nFlags.bIsVisible = true;
    m_nFlags.bIsBIGBuilding = false;
    m_nFlags.bRenderDamaged = false;
    m_nFlags.bStreamingDontDelete = false;
    m_nFlags.bRemoveFromWorld = false;
    m_nFlags.bHasHitWall = false;
    m_nFlags.bImBeingRendered = false;
    m_nFlags.bDrawLast = false;
    m_nFlags.bDistanceFade = false;
    m_nFlags.bDontCastShadowsOn = false;
    m_nFlags.bOffscreen = false;
    m_nFlags.bIsStaticWaitingForCollision = false;
    m_nFlags.bDontStream = false;
    m_nFlags.bUnderwater = false;
    m_nFlags.bHasPreRenderEffects = false;
    m_nFlags.bIsTempBuilding = false;
    m_nFlags.bDontUpdateHierarchy = false;
    m_nFlags.bHasRoadsignText = false;
    m_nFlags.bDisplayedSuperLowLOD = false;
    m_nFlags.bIsProcObject = false;
    m_nFlags.bBackfaceCulled = true;
    m_nFlags.bLightObject = false;
    m_nFlags.bUnimportantStream = false;
    m_nFlags.bTunnel = false;
    m_nFlags.bTunnelTransition = false;

    m_nScanCode = 0;
    m_nModelIndex = -1;
    m_pRwObject = NULL;
    m_iplIndex = 0;
    m_areaCode = 0;
    RandomSeed = CGeneral::GetRandomNumber();
    pReferences = NULL;
    m_pLastRenderedLink = NULL;
    numLodChildren = 0;
    numLodChildrenRendered = 0;
    m_pLod = NULL;
}

CEntity::~CEntity()
{
    if (m_pLod)
        m_pLod->RemoveLodChild();
    DeleteRwObject();
    ResolveReferences();
}

void CEntity::SetModelIndex(uint32 index)
{
    SetModelIndexNoCreate(index);
    CreateRwObject();
}

void CEntity::SetModelIndexNoCreate(uint32 index)
{
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);

    m_nModelIndex = index;

    m_nFlags.bHasPreRenderEffects = HasPreRenderEffects();

    if (pModelInfo->GetDrawLast())
        m_nFlags.bDrawLast = true;

    if (!pModelInfo->GetIsBackFaceCulled())
        m_nFlags.bBackfaceCulled = false;

    if (pModelInfo->AsAtomicModelInfoPtr() && !pModelInfo->AsAtomicModelInfoPtr()->GetIsUpgrade() &&
        pModelInfo->AsAtomicModelInfoPtr()->GetIsTag())
        CTagManager::AddTag(this);
}

void CEntity::CreateEffects()
{
    m_nFlags.bHasRoadsignText = false;

    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);

    const int32 numEffects = pBaseModel->GetNum2dEffects();
    for (int32 C = 0; C < numEffects; C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);

        switch (pEffect->m_type)
        {
        case ET_PEDQUEUE:
            if (pEffect->attr.q.m_type == QT_TRIGGER_SCRIPT)
                CTheScripts::ScriptsForBrains.RequestAttractorScriptBrainWithThisName(pEffect->attr.q.m_scriptName);
            break;
        case ET_PARTICLE:
        {
            FxSystem_c *fxSysPtr;
            g_fx.CreateEntityFx(this, pEffect->attr.p.m_name, &pEffect->m_posn, GetRwMatrix());
            break;
        }
        case ET_ROADSIGN:
        {
            m_nFlags.bHasRoadsignText = true;

            char *textTabPtr = pEffect->attr.rs.textTabPtr;

            // the sign's four lines, 16 characters each
            char *pText1 = textTabPtr;
            char *pText2 = textTabPtr + 16;
            char *pText3 = textTabPtr + 32;
            char *pText4 = textTabPtr + 48;

            RpAtomic *rsAtomic = CCustomRoadsignMgr::CreateRoadsignAtomic(
                pEffect->attr.rs.width, pEffect->attr.rs.height,
                C2dEffect::Roadsign_GetNumLinesFromFlags(pEffect->attr.rs.rsFlags), pText1, pText2, pText3, pText4,
                C2dEffect::Roadsign_GetNumLettersFromFlags(pEffect->attr.rs.rsFlags),
                C2dEffect::Roadsign_GetPaletteIDFromFlags(pEffect->attr.rs.rsFlags));

            RwFrame *rsFrame = RpAtomicGetFrame(rsAtomic);

            RwFrameSetIdentity(rsFrame);

            static const RwV3d axisX = {1.0f, 0.0f, 0.0f};
            static const RwV3d axisY = {0.0f, 1.0f, 0.0f};
            static const RwV3d axisZ = {0.0f, 0.0f, 1.0f};

            RwFrameRotate(rsFrame, &axisZ, pEffect->attr.rs.rotZ, rwCOMBINEREPLACE);
            RwFrameRotate(rsFrame, &axisX, pEffect->attr.rs.rotX, rwCOMBINEPOSTCONCAT);
            RwFrameRotate(rsFrame, &axisY, pEffect->attr.rs.rotY, rwCOMBINEPOSTCONCAT);

            RwV3d trans;
            trans.x = pEffect->m_posn.x;
            trans.y = pEffect->m_posn.y;
            trans.z = pEffect->m_posn.z;
            RwFrameTranslate(rsFrame, &trans, rwCOMBINEPOSTCONCAT);

            RwFrameUpdateObjects(rsFrame);

            pEffect->attr.rs.m_rsAtomic = rsAtomic;
            break;
        }
        case ET_ENTRYEXIT:
        {
            CEntryExitAttr &ee = pEffect->attr.e;
            CVector posn;
            CVector spawn = CVector(ee.spawnx, ee.spawny, ee.spawnz) + pEffect->m_posn;
            TransformIntoWorldSpace(posn, pEffect->m_posn);
            spawn = TransformIntoWorldSpace(spawn);

            // extra flag 4 (0x400 once shifted into AddOne's flags): AddOne closes the entry-exit on a coin toss. Seeding the
            // random numbers with the game day and the entity gives the same toss all day long; a day that starts at the
            // opening time if the entry-exit opens later than it shuts (open over midnight)
            if (ee.extraFlags & 4)
            {
                uint32 day = CClock::GetGameClockDays();
                if (ee.openTime > ee.shutTime && CClock::GetGameClockHours() < ee.shutTime)
                    day--;
                CGeneral::SetRandomSeed((day - 1) & (u_native)this);
            }

            int32 eeIndex = CEntryExitManager::AddOne(
                posn.x, posn.y, posn.z, ee.prot + GetHeading() * 180.0f / PI, ee.wx, ee.wy, 0.0f, spawn.x, spawn.y,
                spawn.z, ee.spawnrot + GetHeading() * 180.0f / PI, ee.areacode, ee.flags | ee.extraFlags << 8,
                ee.extracol, ee.openTime, ee.shutTime, 0, ee.cTitle);

            if (eeIndex != -1)
            {
                // 0x4000 is the enabled flag: disabled if the entry-exit it links to is
                CEntryExit *pEE = CEntryExitManager::GetEntryExit(eeIndex);
                if (pEE->pLink && !(pEE->pLink->flags & 0x4000))
                    pEE->flags &= ~0x4000;
            }
            break;
        }
        case ET_ESCALATOR:
        {
            CVector vCrs1, vCrs2, vCrs3, vCrs4;
            TransformIntoWorldSpace(vCrs1, pEffect->m_posn);
            TransformIntoWorldSpace(
                vCrs2, CVector(pEffect->attr.es.Coors1X, pEffect->attr.es.Coors1Y, pEffect->attr.es.Coors1Z));
            TransformIntoWorldSpace(
                vCrs3, CVector(pEffect->attr.es.Coors2X, pEffect->attr.es.Coors2Y, pEffect->attr.es.Coors2Z));
            TransformIntoWorldSpace(
                vCrs4, CVector(pEffect->attr.es.Coors3X, pEffect->attr.es.Coors3Y, pEffect->attr.es.Coors3Z));
            CEscalators::AddOne(vCrs1, vCrs2, vCrs3, vCrs4, !pEffect->attr.es.bGoingUp, this);
            break;
        }
        case ET_LIGHT:
            m_nFlags.bHasPreRenderEffects = true;
            break;
        }
    }
}

void CEntity::DestroyEffects()
{
    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);

    const int32 numEffects = pBaseModel->GetNum2dEffects();
    for (int32 C = 0; C < numEffects; C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);

        switch (pEffect->m_type)
        {
        case ET_PEDQUEUE:
            if (pEffect->attr.q.m_type == QT_TRIGGER_SCRIPT)
                CTheScripts::ScriptsForBrains.MarkAttractorScriptBrainWithThisNameAsNoLongerNeeded(
                    pEffect->attr.q.m_scriptName);
            break;
        case ET_PARTICLE:
            g_fx.DestroyEntityFx(this);
            break;
        case ET_ROADSIGN:
        {
            RpAtomic *pAtomic = pEffect->attr.rs.m_rsAtomic;
            if (pAtomic)
            {
                DESTROYATOMIC(pAtomic);
                pEffect->attr.rs.m_rsAtomic = NULL;
            }
            break;
        }
        case ET_ENTRYEXIT:
        {
            CVector posn;
            TransformIntoWorldSpace(posn, pEffect->m_posn);
            int32 eeIndex = CEntryExitManager::FindNearestEntryExit(CVector2D(posn), 1.5f, -1);
            if (eeIndex != -1)
            {
                // one in use for a warp (0x2000) is only marked for deletion (0x8000): TransitionFinished and
                // ShutdownForRestart delete it
                CEntryExit *pEE = CEntryExitManager::GetEntryExit(eeIndex);
                if (pEE->flags & 0x2000)
                    pEE->flags |= 0x8000;
                else
                    CEntryExitManager::DeleteOne(eeIndex);
            }
            break;
        }
        }
    }
}

void CEntity::CreateRwObject()
{
    if (!m_nFlags.bIsVisible)
        return;

    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(m_nModelIndex);

    if (m_nFlags.bRenderDamaged)
    {
        CDamageAtomicModelInfo::SetCreateDamagedVersion(true);
        m_pRwObject = pModel->CreateInstance();
        CDamageAtomicModelInfo::SetCreateDamagedVersion(false);
    }
    else
        m_pRwObject = pModel->CreateInstance();

    if (!m_pRwObject)
        return;

    if (GetIsTypeBuilding())
        gBuildings++;

    if (HasFullTransform())
        m_pMat->UpdateRwMatrix(RwFrameGetMatrix((RwFrame *)rwObjectGetParent(m_pRwObject)));
    else
        m_transform.UpdateRwMatrix(RwFrameGetMatrix((RwFrame *)rwObjectGetParent(m_pRwObject)));

    switch (RwObjectGetType(m_pRwObject))
    {
    case rpATOMIC:
        if (CTagManager::IsTag(this))
            CTagManager::ResetAlpha(this);
        break;
    case rpCLUMP:
        if (((CClumpModelInfo *)pModel)->GetIsAnimated())
        {
            if (GetIsTypeObject())
            {
                if (!((CPhysical *)this)->m_pMovingListNode)
                    ((CPhysical *)this)->AddToMovingList();
                SetIsStatic(false);
            }
            else
            {
                CPtrNodeDoubleLink *pMovingListNode = new CPtrNodeDoubleLink(this);
                pMovingListNode->Add(CWorld::ms_listMovingEntityPtrs);
            }

            if (m_pLod && m_pLod->m_pRwObject && RwObjectGetType(m_pLod->m_pRwObject) == rpCLUMP)
            {
                CAnimBlendAssociation *pLodAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pLod->m_pRwObject);
                if (pLodAnim)
                {
                    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject);
                    if (pAnim)
                        pAnim->SetCurrentTime(pLodAnim->GetCurrentTime());
                }
            }
        }
        break;
    }

    pModel->AddRef();

    m_pLastRenderedLink = CStreaming::AddEntity(this);

    CreateEffects();

    RpAtomic *pAtomic;
    if (RwObjectGetType(m_pRwObject) == rpATOMIC)
        pAtomic = (RpAtomic *)m_pRwObject;
    else
        pAtomic = GetFirstAtomic((RpClump *)m_pRwObject);

    if (!CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
        m_nFlags.bLightObject = true;
}

void CEntity::AttachToRwObject(RwObject *pObj, bool bUpdateMatrix)
{
    if (!m_nFlags.bIsVisible)
        return;

    m_pRwObject = pObj;
    if (m_pRwObject)
    {
        if (bUpdateMatrix)
            GetMatrix().UpdateMatrix(RwFrameGetMatrix((RwFrame *)rwObjectGetParent(m_pRwObject)));

        if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        {
            CClumpModelInfo *pModel = (CClumpModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
            if (pModel->GetIsAnimated())
            {
                if (GetIsTypeObject())
                {
                    if (!((CPhysical *)this)->m_pMovingListNode)
                        ((CPhysical *)this)->AddToMovingList();
                    SetIsStatic(false);
                }
                else
                {
                    CPtrNodeDoubleLink *pMovingListNode = new CPtrNodeDoubleLink(this);
                    pMovingListNode->Add(CWorld::ms_listMovingEntityPtrs);
                }
            }
        }

        CModelInfo::GetModelInfo(m_nModelIndex)->AddRef();

        m_pLastRenderedLink = CStreaming::AddEntity(this);

        CreateEffects();
    }
}

void CEntity::DetachFromRwObject()
{
    if (m_pRwObject)
    {
        CModelInfo::GetModelInfo(m_nModelIndex)->RemoveRef();

        CStreaming::RemoveEntity(m_pLastRenderedLink);
        m_pLastRenderedLink = NULL;

        CBaseModelInfo *pModel = CModelInfo::GetModelInfo(m_nModelIndex);
        if (pModel->GetModelType() == MI_TYPE_CLUMP && ((CClumpModelInfo *)pModel)->GetIsAnimated() &&
            !GetIsTypeObject())
            CWorld::ms_listMovingEntityPtrs.Remove(this);

        DestroyEffects();
    }
    m_pRwObject = NULL;
}

void CEntity::DeleteRwObject()
{
    if (m_pRwObject)
    {
        switch (RwObjectGetType(m_pRwObject))
        {
        case rpATOMIC:
        {
            RpAtomic *pAtomic = (RpAtomic *)m_pRwObject;
            RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
            RpAtomicDestroy(pAtomic);
            RwFrameDestroy(pFrame);
            break;
        }
        case rpCLUMP:
        {
            RpClump *pClump = (RpClump *)m_pRwObject;
            if (IsClumpSkinned(pClump))
                RpClumpForAllAtomics(pClump, AtomicRemoveAnimFromSkinCB, NULL);
            RpClumpDestroy(pClump);
            break;
        }
        }

        m_pRwObject = NULL;
        CModelInfo::GetModelInfo(m_nModelIndex)->RemoveRef();

        CStreaming::RemoveEntity(m_pLastRenderedLink);
        m_pLastRenderedLink = NULL;

        if (GetIsTypeBuilding())
            gBuildings--;

        CBaseModelInfo *pModel = CModelInfo::GetModelInfo(m_nModelIndex);
        if (pModel->GetModelType() == MI_TYPE_CLUMP && ((CClumpModelInfo *)pModel)->GetIsAnimated() &&
            !GetIsTypeObject())
            CWorld::ms_listMovingEntityPtrs.Remove(this);

        DestroyEffects();

        RemoveEscalatorsForEntity();
    }
}

CRect CEntity::GetBoundRect() const
{
    CRect rect;
#ifdef SAMP_BUILD
    CBaseModelInfo *mi = CModelInfo::GetModelInfo(m_nModelIndex);
    if (!mi || !mi->HasColModel())
    {
        CVector p = GetPosition();
        rect.Add(p.x - 1.0f, p.y - 1.0f);
        rect.Add(p.x + 1.0f, p.y + 1.0f);
        return rect;
    }
#endif
    CVector boundBoxMin = CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundBoxMin();
    CVector boundBoxMax = CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundBoxMax();
    CVector result;
    float TempBuf;

    TransformIntoWorldSpace(result, boundBoxMin);
    rect.Add(result.x, result.y);
    TransformIntoWorldSpace(result, boundBoxMax);
    rect.Add(result.x, result.y);

    TempBuf = boundBoxMin.x;
    boundBoxMin.x = boundBoxMax.x;
    boundBoxMax.x = TempBuf;

    TransformIntoWorldSpace(result, boundBoxMin);
    rect.Add(result.x, result.y);
    TransformIntoWorldSpace(result, boundBoxMax);
    rect.Add(result.x, result.y);

    return rect;
}

CVector CEntity::GetBoundCentre() const
{
#ifdef SAMP_BUILD
    CBaseModelInfo *pMi = CModelInfo::GetModelInfo(m_nModelIndex);
    if (!pMi || !pMi->HasColModel())
        return GetPosition();
#endif
    CVector result;
    TransformIntoWorldSpace(result, CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundOffset());
    return result;
}

void CEntity::GetBoundCentre(CVector &centre) const
{
#ifdef SAMP_BUILD
    CBaseModelInfo *pMi = CModelInfo::GetModelInfo(m_nModelIndex);
    if (!pMi || !pMi->HasColModel())
    {
        centre = GetPosition();
        return;
    }
#endif
    TransformIntoWorldSpace(centre, CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundOffset());
}

void CEntity::UpdateRwFrame()
{
    if (m_pRwObject)
        RwFrameUpdateObjects((RwFrame *)rwObjectGetParent(m_pRwObject));
}

void CEntity::UpdateRpHAnim()
{
    if (IsClumpSkinned((RpClump *)m_pRwObject))
    {
        if (!m_nFlags.bDontUpdateHierarchy)
            RpHAnimHierarchyUpdateMatrices(GETANIMHIERARCHYFROMSKINCLUMP((RpClump *)m_pRwObject));
    }
}

void CEntity::UpdateAnim()
{
    m_nFlags.bDontUpdateHierarchy = false;

    if (m_pRwObject)
    {
        if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        {
            if (RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject))
            {
                if (GetIsTypeObject() && ((CObject *)this)->ObjectCreatedBy == CUTSCENE_OBJECT)
                    RpAnimBlendClumpUpdateAnimations((RpClump *)m_pRwObject, CTimer::GetTimeStepInSecondsNonClipped(),
                                                     true);
                else
                {
                    if (!m_nFlags.bOffscreen)
                        m_nFlags.bOffscreen = !GetIsOnScreen();
                    RpAnimBlendClumpUpdateAnimations((RpClump *)m_pRwObject, CTimer::GetTimeStepInSeconds(),
                                                     !m_nFlags.bOffscreen);
                }
            }
        }
    }
}

bool CEntity::HasPreRenderEffects()
{
    if (((CAtomicModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetIsAnyTree() ||
        ((CAtomicModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetIsCrane())
        return true;

    if (m_nModelIndex == MI_COLLECTABLE1 || m_nModelIndex == MI_MONEY || m_nModelIndex == MI_CARMINE ||
        m_nModelIndex == MI_NAUTICALMINE || m_nModelIndex == MI_BRIEFCASE || m_nModelIndex == MODEL_GRENADE ||
        m_nModelIndex == MODEL_MOLOTOV || m_nModelIndex == MODEL_MISSILE || m_nModelIndex == MI_BEACHBALL ||
        m_nModelIndex == MI_MAGNOCRANE_HOOK || m_nModelIndex == MI_WRECKING_BALL || m_nModelIndex == MI_CRANE_MAGNET ||
        m_nModelIndex == MI_MINI_MAGNET || m_nModelIndex == MI_CRANE_HARNESS || m_nModelIndex == MI_WINDSOCK ||
        m_nModelIndex == MI_FLARE || CGlass::IsObjectGlass(this) ||
        (GetIsTypeObject() && ((CObject *)this)->m_nObjectFlags.bIsPickUp) ||
        CTrafficLights::IsMITrafficLight(m_nModelIndex) || m_nModelIndex == MI_SINGLESTREETLIGHTS1 ||
        m_nModelIndex == MI_SINGLESTREETLIGHTS2 || m_nModelIndex == MI_SINGLESTREETLIGHTS3 ||
        m_nModelIndex == MI_DOUBLESTREETLIGHTS)
        return true;

    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
    for (Int32 C = 0; C < pBaseModel->GetNum2dEffects(); C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);
        if (pEffect->m_type == ET_LIGHT)
            return true;
    }

    return false;
}

bool CEntity::DoesNotCollideWithFlyers()
{
    return ((CAtomicModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetIsAnyTree() ||
           ((CAtomicModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetDontCollideWithFlyer();
}

RpMaterial *MaterialUpdateUVAnimCB(RpMaterial *pMaterial, void *pData)
{
    if (RpMaterialUVAnimExists(pMaterial))
    {
        RpMaterialUVAnimAddAnimTime(pMaterial, CTimer::GetTimeStepInSeconds());
        RpMaterialUVAnimApplyUpdate(pMaterial);
    }
    return pMaterial;
}

void CEntity::PreRender()
{
    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
    CAtomicModelInfo *pAtomicModel = pBaseModel->AsAtomicModelInfoPtr();

    if (pBaseModel->GetNum2dEffects())
        ProcessLightsForEntity();

    if (!pBaseModel->GetHasBeenPreRendered())
    {
        pBaseModel->SetHasBeenPreRendered(true);

        if (pAtomicModel)
        {
            RpAtomic *pAtomic = pAtomicModel->GetAtomic();
            if (pAtomic && RpMatFXAtomicQueryEffects(pAtomic))
            {
                RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
                if (pGeom)
                    RpGeometryForAllMaterials(pGeom, MaterialUpdateUVAnimCB, NULL);
            }
        }

        pBaseModel->IncreaseAlpha();
    }

    if (!m_nFlags.bHasPreRenderEffects)
        return;

    if (pAtomicModel && pAtomicModel->GetIsAnyTree() &&
        !(GetIsTypeObject() && ((CObject *)this)->m_nObjectFlags.bHasExploded))
    {
        float Distance =
            CMaths::Sqrt((TheCamera.GetPosition().x - GetPosition().x) * (TheCamera.GetPosition().x - GetPosition().x) +
                         (TheCamera.GetPosition().y - GetPosition().y) * (TheCamera.GetPosition().y - GetPosition().y));
        CObject::fDistToNearestTree = MIN(CObject::fDistToNearestTree, Distance);
        ModifyMatrixForTreeInWind();
    }

    switch (m_info.nType)
    {
    case ENTITY_TYPE_BUILDING:
        if (pAtomicModel && pAtomicModel->GetIsCrane())
            ModifyMatrixForCrane();
        break;

    case ENTITY_TYPE_OBJECT:
        if (m_nModelIndex == MI_COLLECTABLE1)
        {
            CPickups::DoCollectableEffects(this);
            UpdateRwMatrix();
            UpdateRwFrame();
        }
        else if (m_nModelIndex == MI_MONEY)
        {
            CPickups::DoMoneyEffects(this);
            UpdateRwMatrix();
            UpdateRwFrame();
        }
        else if (m_nModelIndex == MI_CARMINE || m_nModelIndex == MI_NAUTICALMINE || m_nModelIndex == MI_BRIEFCASE)
        {
            if (((CObject *)this)->m_nObjectFlags.bIsPickUp)
            {
                CPickups::DoMineEffects(this);
                UpdateRwMatrix();
                UpdateRwFrame();
            }
        }
        else if (m_nModelIndex == MODEL_MISSILE)  // the missile
        {
            CVector TempCoors = GetPosition();
            float I = (CGeneral::GetRandomNumber() & 15) * 0.0625f;
            CShadows::StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &TempCoors, 8.0f, 0.0f, 0.0f,
                                              -8.0f, 255, I * 200.0f, I * 160.0f, I * 120.0f, 20.0f, false, 1.0f, NULL,
                                              false);
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, TempCoors, CVector(0.0f, 0.0f, 0.0f), 8.0f, I,
                                   I * 0.8f, I * 0.6f, CPointLights::FOGEFF_OFF, true, NULL);
            CCoronas::RegisterCorona((u_native)this, NULL, I * 255.0f, I * 220.0f, I * 190.0f, 255, TempCoors, I * 6.0f,
                                     300.0f, gpCoronaTexture[CCoronas::CORONATYPE_SHINYSTAR], CCoronas::FLARETYPE_NONE,
                                     CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF, 0, 0.0f, false, 1.5f, false,
                                     15.0f, false, false);
        }
        else if (m_nModelIndex == MI_FLARE)
        {
            CVector TempCoors = GetPosition();
            float I = CMaths::Max((CGeneral::GetRandomNumber() & 15) * 0.0625f, 0.5f);
            CShadows::StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &TempCoors, 8.0f, 0.0f, 0.0f,
                                              -8.0f, 255, I * 200.0f, I * 200.0f, I * 200.0f, 20.0f, false, 1.0f, NULL,
                                              false);
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, TempCoors, CVector(0.0f, 0.0f, 0.0f), 32.0f, I, I,
                                   I, CPointLights::FOGEFF_OFF, true, NULL);
            CCoronas::RegisterCorona((u_native)this, NULL, I * 255.0f, I * 255.0f, I * 255.0f, 255, TempCoors, I * 6.0f,
                                     300.0f, gpCoronaTexture[CCoronas::CORONATYPE_SHINYSTAR], CCoronas::FLARETYPE_NONE,
                                     CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF, 0, 0.0f, false, 1.5f, false,
                                     15.0f, false, false);
        }
        else if (CGlass::IsObjectGlass(this))
        {
            PreRenderForGlassWindow();
        }
        else if (((CObject *)this)->m_nObjectFlags.bIsPickUp)
        {
            CPickups::DoPickUpEffects(this);
            UpdateRwMatrix();
            UpdateRwFrame();
        }
        else
        {
            if (m_nModelIndex == MODEL_GRENADE)  // the grenade
            {
                CVector PointLeft, PointRight;
                PointLeft = GetPosition() - TheCamera.m_cameraMatrix.GetRight() * 0.07f;
                PointRight = GetPosition() + TheCamera.m_cameraMatrix.GetRight() * 0.07f;
                if (((CPhysical *)this)->m_vecMoveSpeed.Magnitude2D() > 0.03f)
                    CMotionBlurStreaks::RegisterStreak((u_native)this, 100, 100, 100, 255, PointLeft, PointRight);
            }
            else if (m_nModelIndex == MODEL_MOLOTOV)  // the molotov
            {
                CVector PointLeft, PointRight;
                PointLeft = GetPosition() - TheCamera.m_cameraMatrix.GetRight() * 0.07f;
                PointRight = GetPosition() + TheCamera.m_cameraMatrix.GetRight() * 0.07f;
                if (((CPhysical *)this)->m_vecMoveSpeed.Magnitude2D() > 0.03f)
                {
                    bool8 doStreak = true;
                    float waterLevel;
                    if (CWaterLevel::GetWaterLevelNoWaves(GetPosition().x, GetPosition().y, GetPosition().z,
                                                          &waterLevel, NULL, NULL))
                    {
                        if (GetPosition().z <= waterLevel)
                            doStreak = false;
                    }
                    if (doStreak)
                        CMotionBlurStreaks::RegisterStreak((u_native)this, 255, 160, 100, 255, PointLeft, PointRight);
                }
            }
            else if (m_nModelIndex == MI_BEACHBALL)
            {
                if ((TheCamera.GetPosition() - GetPosition()).Magnitude() < 50.0f)
                {
                    CVector Temp = GetPosition();
                    CShadows::StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, &Temp, 0.4f, 0.0f, 0.0f, -0.4f,
                                                      CTimeCycle::GetShadowStrength(), CTimeCycle::GetShadowStrength(),
                                                      CTimeCycle::GetShadowStrength(), CTimeCycle::GetShadowStrength(),
                                                      20.0f, false, 1.0f, NULL, false);
                }
            }
            else if (m_nModelIndex == MI_MAGNOCRANE_HOOK || m_nModelIndex == MI_WRECKING_BALL ||
                     m_nModelIndex == MI_CRANE_MAGNET || m_nModelIndex == MI_MINI_MAGNET ||
                     m_nModelIndex == MI_CRANE_HARNESS)
            {
                if ((TheCamera.GetPosition() - GetPosition()).Magnitude() < 110.0f)
                {
                    CVector Temp = GetPosition();
                    CShadows::StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, &Temp, 2.0f, 0.0f, 0.0f, -2.0f,
                                                      128, 128, 128, 128, 50.0f, false, 1.0f, NULL, false);
                }
            }
            else if (m_nModelIndex == MI_WINDSOCK)
            {
                BuildWindSockMatrix();
            }
        }
        // fall through: objects can be traffic lights and street lights too

    case ENTITY_TYPE_DUMMY:
        if (m_nModelIndex == MI_TRAFFICLIGHTS)
        {
            CTrafficLights::DisplayActualLight(this);
            CShadows::StoreShadowForPole(this, 2.957f, 0.147f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_VERTICAL)
        {
            CTrafficLights::DisplayActualLight(this);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_MIAMI)
        {
            CTrafficLights::DisplayActualLight(this);
            CShadows::StoreShadowForPole(this, 4.81f, 0.0f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_TWOVERTICAL)
        {
            CTrafficLights::DisplayActualLight(this);
            CShadows::StoreShadowForPole(this, 7.503f, 0.0f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_3)
        {
            CTrafficLights::DisplayActualLight(this);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_4 || m_nModelIndex == MI_TRAFFICLIGHTS_GAY)
        {
            CTrafficLights::DisplayActualLight(this);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_5)
        {
            CTrafficLights::DisplayActualLight(this);
        }
        else if (m_nModelIndex == MI_SINGLESTREETLIGHTS1)
        {
            CShadows::StoreShadowForPole(this, 0.744f, 0.0f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_SINGLESTREETLIGHTS2)
        {
            CShadows::StoreShadowForPole(this, 0.043f, 0.0f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_SINGLESTREETLIGHTS3)
        {
            CShadows::StoreShadowForPole(this, 1.143f, 0.145f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_DOUBLESTREETLIGHTS)
        {
            CShadows::StoreShadowForPole(this, 0.0f, -0.048f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_VEGAS)
        {
            CTrafficLights::DisplayActualLight(this);
            CShadows::StoreShadowForPole(this, 7.5f, 0.2f, 0.0f, 16.0f, 0.4f, 0);
        }
        break;
    }
}

void CEntity::BuildWindSockMatrix()
{
    CVector Forward = CWeather::WindDir;
    Forward.x += 0.01f;
    Forward.y += 0.01f;
    Forward.z = -0.1f;
    Forward = -Forward;

    Forward.Normalise();

    CVector Side;
    Side = CrossProduct(CVector(0.0f, 0.0f, 1.0f), Forward);
    Side.Normalise();
    CVector Up;
    Up = CrossProduct(Forward, Side);

    GetMatrix().xx = Side.x;
    GetMatrix().yx = Side.y;
    GetMatrix().zx = Side.z;
    GetMatrix().xy = Forward.x;
    GetMatrix().yy = Forward.y;
    GetMatrix().zy = Forward.z;
    GetMatrix().xz = Up.x;
    GetMatrix().yz = Up.y;
    GetMatrix().zz = Up.z;

    UpdateRwMatrix();
    UpdateRwFrame();
}

void CEntity::RenderEffects()
{
    if (m_nFlags.bHasRoadsignText)
    {
        CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
        const int32 numEffects = pBaseModel->GetNum2dEffects();
        for (int32 i = 0; i < numEffects; i++)
        {
            C2dEffect *pEffect = pBaseModel->Get2dEffect(i);
            if (pEffect->m_type == ET_ROADSIGN)
                CCustomRoadsignMgr::RenderRoadsignAtomic(pEffect->attr.rs.m_rsAtomic, TheCamera.GetPosition());
        }
    }
}

void CEntity::Render()
{
    if (!m_pRwObject)
        return;

    if (RwObjectGetType(m_pRwObject) == rpATOMIC)
    {
        if (CTagManager::IsTag(this))
        {
            CTagManager::RenderTagForPC((RpAtomic *)m_pRwObject);
            return;
        }
    }

    uint32 currAlphaRef = 0;
    if (GetModelIndex() == MI_JELLYFISH || GetModelIndex() == MI_JELLYFISH01)
    {
        RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTIONREF, &currAlphaRef);
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
    }

    m_nFlags.bImBeingRendered = true;
    if (RwObjectGetType(m_pRwObject) == rpATOMIC)
        RpAtomicRender((RpAtomic *)m_pRwObject);
    else
        RpClumpRender((RpClump *)m_pRwObject);

    CStreaming::RenderEntity(m_pLastRenderedLink);

    RenderEffects();

    if (GetModelIndex() == MI_JELLYFISH || GetModelIndex() == MI_JELLYFISH01)
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)currAlphaRef);

    m_nFlags.bImBeingRendered = false;
}

bool CEntity::GetIsTouching(CEntity *pEntity) const
{
    CVector vecCentreA;
    GetBoundCentre(vecCentreA);
    CVector vecCentreB;
    pEntity->GetBoundCentre(vecCentreB);
    float radius = GetBoundRadius() + pEntity->GetBoundRadius();
    return (vecCentreA - vecCentreB).MagnitudeSqr() < radius * radius;
}

bool CEntity::GetIsTouching(const CVector &centre, float radius) const
{
    CVector vecCentreB;
    GetBoundCentre(vecCentreB);
    radius += GetBoundRadius();
    vecCentreB -= centre;
    return vecCentreB.MagnitudeSqr() < radius * radius;
}

bool CEntity::IsVisible()
{
    return m_pRwObject && m_nFlags.bIsVisible && GetIsOnScreen();
}

bool CEntity::GetIsOnScreen()
{
    CVector centre;
    GetBoundCentre(centre);
    return TheCamera.IsSphereVisible(centre, GetBoundRadius());
}

bool CEntity::GetIsBoundingBoxOnScreen()
{
    const int32 NUM_REJECTION_PLANES = 2;

    CVector entitySpaceNormals[NUM_REJECTION_PLANES];
    CVector nearestCorner;
    CVector bbExtents[2] = {CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundBoxMin(),
                            CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundBoxMax()};

    if (HasFullTransform())
    {
        CMatrix matInv;
        // GetMatrix(): its inlined `if (!m_pMat)` body folds away (the DWARF lists no inlined call that left no code),
        // but until then it uses &m_transform, which is where arm64 computes it (before the Invert call).
        Invert(GetMatrix(), matInv);
        TransformVectors(entitySpaceNormals, NUM_REJECTION_PLANES, matInv, TheCamera.m_vecFrustumWorldNormals);
    }
    else
    {
        CSimpleTransform tInv;
        tInv.Invert(m_transform);
        TransformVectors(entitySpaceNormals, NUM_REJECTION_PLANES, tInv, TheCamera.m_vecFrustumWorldNormals);
    }

    for (int32 i = 0; i < NUM_REJECTION_PLANES; i++)
    {
        CVector &normal = entitySpaceNormals[i];
        // the index is the normal's sign bit, read from its bits
        nearestCorner.x = bbExtents[*(uint32 *)&normal.x >> 31].x;
        nearestCorner.y = bbExtents[*(uint32 *)&normal.y >> 31].y;
        nearestCorner.z = bbExtents[*(uint32 *)&normal.z >> 31].z;

        nearestCorner = TransformIntoWorldSpace(nearestCorner);

        if (DotProduct(TheCamera.m_vecFrustumWorldNormals[i], nearestCorner) > TheCamera.m_fFrustumPlaneOffsets[i])
        {
            if (!TheCamera.m_bMirrorActive || DotProduct(TheCamera.m_vecFrustumWorldNormals_Mirror[i], nearestCorner) >
                                                  TheCamera.m_fFrustumPlaneOffsets_Mirror[i])
            {
                numBBfailed++;
                return false;
            }
        }
    }
    return true;
}

void CEntity::Add()
{
    CRect rect = GetBoundRect();
    Add(rect);
}

void CEntity::Add(const CRect &unclippedRect)
{
    // clipped to the world, 6000 units square; then the sectors it covers: 200-unit LOD sectors (30 by 30) for big
    // buildings, else 50-unit sectors (120 by 120)
    CRect clippedRect = unclippedRect;

    if (clippedRect.left < -3000.0f)
        clippedRect.left = -3000.0f;
    if (clippedRect.right >= 3000.0f)
        clippedRect.right = 2999.0f;
    if (clippedRect.bottom < -3000.0f)
        clippedRect.bottom = -3000.0f;
    if (clippedRect.top > 3000.0f)
        clippedRect.top = 2999.0f;

    if (m_nFlags.bIsBIGBuilding)
    {
        int32 nLeft = clippedRect.left / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
        int32 nBottom = clippedRect.bottom / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
        int32 nRight = clippedRect.right / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;
        int32 nTop = clippedRect.top / WORLD_LOD_SECTOR_SIZE + WORLD_LOD_SECTOR_OFFSET;

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CPtrListSingleLink &list = CWorld::GetLodPtrList(x, y);
                list.Add(this);
            }
        }
    }
    else
    {
        int32 nLeft = CMaths::Floor(clippedRect.left / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
        int32 nBottom = CMaths::Floor(clippedRect.bottom / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
        int32 nRight = CMaths::Floor(clippedRect.right / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
        int32 nTop = CMaths::Floor(clippedRect.top / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CPtrListDoubleLink *pList = NULL;
                CPtrListSingleLink *pList2 = NULL;

                switch (m_info.nType)
                {
                case ENTITY_TYPE_BUILDING:
                    pList2 = &CWorld::GetSector(x, y).GetOverlapBuildingPtrList();
                    pList2->Add(this);
                    continue;
                case ENTITY_TYPE_VEHICLE:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapVehiclePtrList();
                    break;
                case ENTITY_TYPE_PED:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapPedPtrList();
                    break;
                case ENTITY_TYPE_OBJECT:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapObjectPtrList();
                    break;
                case ENTITY_TYPE_DUMMY:
                    pList = &CWorld::GetSector(x, y).GetOverlapDummyPtrList();
                    break;
                }

                pList->Add(this);
            }
        }
    }
}

void CEntity::Remove()
{
    CRect unclippedRect = GetBoundRect();
    CRect clippedRect = unclippedRect;

    if (clippedRect.left < -3000.0f)
        clippedRect.left = -3000.0f;
    if (clippedRect.right >= 3000.0f)
        clippedRect.right = 2999.0f;
    if (clippedRect.bottom < -3000.0f)
        clippedRect.bottom = -3000.0f;
    if (clippedRect.top > 3000.0f)
        clippedRect.top = 2999.0f;

    if (m_nFlags.bIsBIGBuilding)
    {
        int32 nLeft = clippedRect.left / 200.0f + 15.0f;
        int32 nBottom = clippedRect.bottom / 200.0f + 15.0f;
        int32 nRight = clippedRect.right / 200.0f + 15.0f;
        int32 nTop = clippedRect.top / 200.0f + 15.0f;

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CPtrListSingleLink &list = CWorld::GetLodPtrList(x, y);
                list.Remove(this);
            }
        }
    }
    else
    {
        int32 nLeft = CMaths::Floor(clippedRect.left / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
        int32 nBottom = CMaths::Floor(clippedRect.bottom / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
        int32 nRight = CMaths::Floor(clippedRect.right / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
        int32 nTop = CMaths::Floor(clippedRect.top / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CPtrListDoubleLink *pList = NULL;
                CPtrListSingleLink *pList2 = NULL;

                switch (m_info.nType)
                {
                case ENTITY_TYPE_BUILDING:
                    pList2 = &CWorld::GetSector(x, y).GetOverlapBuildingPtrList();
                    pList2->Remove(this);
                    continue;
                case ENTITY_TYPE_VEHICLE:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapVehiclePtrList();
                    break;
                case ENTITY_TYPE_PED:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapPedPtrList();
                    break;
                case ENTITY_TYPE_OBJECT:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapObjectPtrList();
                    break;
                case ENTITY_TYPE_DUMMY:
                    pList = &CWorld::GetSector(x, y).GetOverlapDummyPtrList();
                    break;
                }

                pList->Remove(this);
            }
        }
    }
}

// name ours, not the original's (unconfirmed): the original's rows for each of the six sector lines are all at the
// start of the right-hand side (CMaths::Floor inlined on the two midpoints), so a macro computes the sector; the PC
// 1.0 build needs the bracket round its argument (#2617)
#define SECTOR_FROM_COORD(f) CMaths::Floor((f) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET)

bool CEntity::LivesInThisNonOverlapSector(Int32 x, Int32 y)
{
    CRect rect = GetBoundRect();

    int32 nLeft = SECTOR_FROM_COORD(rect.left);
    int32 nBottom = SECTOR_FROM_COORD(rect.bottom);
    int32 nRight = SECTOR_FROM_COORD(rect.right);
    int32 nTop = SECTOR_FROM_COORD(rect.top);

    int32 nMiddleX = SECTOR_FROM_COORD((rect.left + rect.right) * 0.5f);
    int32 nMiddleY = SECTOR_FROM_COORD((rect.bottom + rect.top) * 0.5f);

    return (x == nMiddleX) && (y == nMiddleY);
}

float CEntity::GetDistanceFromCentreOfMassToBaseOfModel()
{
    float LowestZ;

    CColModel &ColMod = GetColModel();
    LowestZ = ColMod.GetBoundBoxMin().z;
    return -LowestZ;
}

void CEntity::SetupBigBuilding()
{
    SetUsesCollision(false);
    m_nFlags.bIsBIGBuilding = true;
    m_nFlags.bDontCastShadowsOn = true;
    CModelInfo::GetModelInfo(m_nModelIndex)->SetIsLod(true);
}

void CEntity::ModifyMatrixForTreeInWind()
{
    if (!CTimer::m_UserPause && !CTimer::m_CodePause)
    {
        RwMatrix *pRwMatrix = GetRwMatrix();
        if (!pRwMatrix)
            return;

        if (CWeather::Wind < 0.5f)
        {
            if (CWeather::Wind < 0.2f)
                pRwMatrix->at.x =
                    CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (u_native)this) & 4095) * (6.28f / 4096.0f)) *
                    0.005f;
            else
                pRwMatrix->at.x =
                    CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (u_native)this) & 4095) * (6.28f / 4096.0f)) *
                    0.008f;
        }
        else
        {
            uint32 TabelEntry65536 = ((CTimer::GetTimeInMilliseconds() << 3) + RandomSeed) & 0xFFFF;
            uint32 TabelEntry16 = TabelEntry65536 >> 12;

            float Inter = (TabelEntry65536 & 4095) / 4096.0f;
            float WindValue =
                1.0f + (1.0f - Inter) * WindTabel[TabelEntry16] + Inter * WindTabel[(TabelEntry16 + 1) & 15];

            pRwMatrix->at.x = WindValue * 0.015f * CWeather::Wind;
        }

        if (((CAtomicModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetIsPalmTree())
            pRwMatrix->at.x += CWeather::Wind * 0.03f;

        pRwMatrix->at.y = pRwMatrix->at.x;

        pRwMatrix->at.x *= CWeather::WindDir.x;
        pRwMatrix->at.y *= CWeather::WindDir.y;

        CWindModifiers::FindWindModifier(GetPosition(), &RwMatrixGetAt(pRwMatrix)->x, &RwMatrixGetAt(pRwMatrix)->y);

        UpdateRwFrame();
    }
}

void CEntity::ModifyMatrixForCrane()
{
    if (!CTimer::m_UserPause && !CTimer::m_CodePause)
    {
        RwMatrix *pRwMatrix = GetRwMatrix();
        if (pRwMatrix)
        {
            CMatrix CraneMat(GetRwMatrix(), false);
            CraneMat.SetRotateZOnly((CTimer::GetTimeInMilliseconds() & 1023) * 0.0061328127f);
            CraneMat.UpdateRW();
            UpdateRwFrame();
        }
    }
}

void CEntity::ModifyMatrixForBannerInWind()
{
    float WindAmplitude, ZMult;
    float Inter, WindValue;
    UInt16 TabelEntry65536, TabelEntry32;
    UInt16 OffsetVal;

    if (!CTimer::m_UserPause && !CTimer::m_CodePause)
    {
        OffsetVal = GetPosition().x + GetPosition().y;
        TabelEntry65536 = (OffsetVal << 10) + (CTimer::GetTimeInMilliseconds() << 4);
        TabelEntry32 = TabelEntry65536 >> 11;
        Inter = (TabelEntry65536 & 2047) / 2048.0f;
        WindValue = BannerWindTabel[TabelEntry32] * (1.0f - Inter) + BannerWindTabel[(TabelEntry32 + 1) & 31] * Inter;

        if (CWeather::Wind < 0.1f)
            WindAmplitude = 0.2f;
        else if (CWeather::Wind < 0.8f)
            WindAmplitude = 0.43f;
        else
            WindAmplitude = 0.66f;

        ZMult = WindAmplitude * WindValue;

        WindValue = CMaths::Sqrt(1.0f - ZMult * ZMult);

        CVector TempRight = CrossProduct(GetMatrix().GetForward(), GetMatrix().GetUp());
        TempRight.z = 0.0f;
        TempRight.Normalise();
        CVector TempUp = TempRight * ZMult;
        TempUp.z = WindValue;
        TempRight = CrossProduct(GetMatrix().GetForward(), TempUp);

        GetMatrix().xx = TempRight.x;
        GetMatrix().yx = TempRight.y;
        GetMatrix().zx = TempRight.z;

        GetMatrix().xz = TempUp.x;
        GetMatrix().yz = TempUp.y;
        GetMatrix().zz = TempUp.z;

        UpdateRwMatrix();
        UpdateRwFrame();
    }
}

void CEntity::PreRenderForGlassWindow()
{
    if (!CGlass::GlassObjectKeepsOwnModel(this))
    {
        CGlass::AskForObjectToBeRenderedInGlass(this);
        m_nFlags.bIsVisible = false;
    }
}

static RpMaterial *SetCompAlphaCB(RpMaterial *pMaterial, void *data)
{
    pMaterial->color.alpha = (RwUInt8)(u_native)data;
    return pMaterial;
}

static RpAtomic *SetAtomicAlpha(RpAtomic *pAtomic, void *data)
{
    int32 nAlpha = (int32)(u_native)data;
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    uint32 flags = RpGeometryGetFlags(pGeom);
    RpGeometrySetFlags(pGeom, flags | rpGEOMETRYMODULATEMATERIALCOLOR);
    RpGeometryForAllMaterials(pGeom, SetCompAlphaCB, (void *)nAlpha);
    return pAtomic;
}

void CEntity::SetRwObjectAlpha(int32 nAlpha)
{
    RwObject *pRwObject = m_pRwObject;
    if (pRwObject)
    {
        switch (RwObjectGetType(pRwObject))
        {
        case rpATOMIC:
            SetAtomicAlpha((RpAtomic *)pRwObject, (void *)nAlpha);
            break;
        case rpCLUMP:
            RpClumpForAllAtomics((RpClump *)pRwObject, SetAtomicAlpha, (void *)nAlpha);
            break;
        }
    }
}

bool IsEntityPointerValid(CEntity *pEntity)
{
    if (pEntity == NULL)
        return false;

    switch (pEntity->GetType())
    {
    case ENTITY_TYPE_BUILDING:
        return IsBuildingPointerValid((CBuilding *)pEntity);
    case ENTITY_TYPE_VEHICLE:
        return IsVehiclePointerValid((CVehicle *)pEntity);
    case ENTITY_TYPE_PED:
        return IsPedPointerValid((CPed *)pEntity);
    case ENTITY_TYPE_OBJECT:
        return IsObjectPointerValid((CObject *)pEntity);
    case ENTITY_TYPE_DUMMY:
        return IsDummyPointerValid((CDummy *)pEntity);
    case ENTITY_TYPE_NOTINPOOLS:
        break;
    default:
        return false;
    }
    return true;
}

CColModel &CEntity::GetColModel()
{
    return m_info.nType == ENTITY_TYPE_VEHICLE && ((CVehicle *)this)->m_nSpecialColModel >= 0
               ? CVehicle::m_aSpecialColModel[((CVehicle *)this)->m_nSpecialColModel]
               : CModelInfo::GetColModel(m_nModelIndex);
}

CVector CEntity::FindTriggerPointCoors(Int32 ArgIndex)
{
    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);

    Int32 numEffects = pBaseModel->GetNum2dEffects();

    for (Int32 C = 0; C < numEffects; C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);
        if (pEffect->m_type == ET_TRIGGERPOINT && pEffect->attr.t.Index == ArgIndex)
            return GetMatrix() * pEffect->m_posn;
    }

    return CVector(0.0f, 0.0f, 0.0f);
}

void CEntity::CalculateBBProjection(CVector *pPoint1, CVector *pPoint2, CVector *pPoint3, CVector *pPoint4)
{
    float LengthXProj = CMaths::Sqrt(GetMatrix().xx * GetMatrix().xx + GetMatrix().yx * GetMatrix().yx);
    float LengthYProj = CMaths::Sqrt(GetMatrix().xy * GetMatrix().xy + GetMatrix().yy * GetMatrix().yy);
    float LengthZProj = CMaths::Sqrt(GetMatrix().xz * GetMatrix().xz + GetMatrix().yz * GetMatrix().yz);

    float SizeBBX = MAX(-CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().x,
                        CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().x);
    float SizeBBY = MAX(-CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y,
                        CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().y);
    float SizeBBZ = MAX(-CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().z,
                        CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z);

    float TotalSizeX = LengthXProj * SizeBBX * 2.0f;
    float TotalSizeY = LengthYProj * SizeBBY * 2.0f;
    float TotalSizeZ = LengthZProj * SizeBBZ * 2.0f;

    // The declaration order on each line sets the order of the merge block's phis, and so Reassociate's rank for
    // OffsetLength: declared before its parts, the MainVec.x * OffsetLength product below comes out commuted. The DWARF
    // only gives the lines; parts first on both is one of the orders that match
    float OffsetLength1, OffsetLength2, OffsetLength;
    float OffsetWidth1, OffsetWidth2, OffsetWidth;
    CVector MainVec, MainVecPerp;
    CVector HigherPoint, LowerPoint;

    if (TotalSizeX > TotalSizeY && TotalSizeX > TotalSizeZ)
    {
        MainVec = CVector(GetMatrix().xx, GetMatrix().yx, 0.0f);
        HigherPoint = GetPosition() + SizeBBX * MainVec;
        LowerPoint = GetPosition() - SizeBBX * MainVec;
        MainVec.Normalise();

        OffsetLength1 = SizeBBY * (MainVec.y * GetMatrix().yy + MainVec.x * GetMatrix().xy);
        OffsetWidth1 = SizeBBY * (MainVec.x * GetMatrix().yy - MainVec.y * GetMatrix().xy);
        OffsetLength2 = SizeBBZ * (MainVec.y * GetMatrix().yz + MainVec.x * GetMatrix().xz);
        OffsetWidth2 = SizeBBZ * (MainVec.x * GetMatrix().yz - MainVec.y * GetMatrix().xz);
    }
    else if (TotalSizeY > TotalSizeZ)
    {
        MainVec = CVector(GetMatrix().xy, GetMatrix().yy, 0.0f);
        HigherPoint = GetPosition() + SizeBBY * MainVec;
        LowerPoint = GetPosition() - SizeBBY * MainVec;
        MainVec.Normalise();

        OffsetLength1 = SizeBBX * (MainVec.y * GetMatrix().yx + MainVec.x * GetMatrix().xx);
        OffsetWidth1 = SizeBBX * (MainVec.x * GetMatrix().yx - MainVec.y * GetMatrix().xx);
        OffsetLength2 = SizeBBZ * (MainVec.y * GetMatrix().yz + MainVec.x * GetMatrix().xz);
        OffsetWidth2 = SizeBBZ * (MainVec.x * GetMatrix().yz - MainVec.y * GetMatrix().xz);
    }
    else
    {
        MainVec = CVector(GetMatrix().xz, GetMatrix().yz, 0.0f);
        HigherPoint = GetPosition() + SizeBBZ * MainVec;
        LowerPoint = GetPosition() - SizeBBZ * MainVec;
        MainVec.Normalise();

        OffsetLength1 = SizeBBX * (MainVec.y * GetMatrix().yx + MainVec.x * GetMatrix().xx);
        OffsetWidth1 = SizeBBX * (MainVec.x * GetMatrix().yx - MainVec.y * GetMatrix().xx);
        OffsetLength2 = SizeBBY * (MainVec.y * GetMatrix().yy + MainVec.x * GetMatrix().xy);
        OffsetWidth2 = SizeBBY * (MainVec.x * GetMatrix().yy - MainVec.y * GetMatrix().xy);
    }

    MainVecPerp = CVector(MainVec.y, -MainVec.x, 0.0f);

    OffsetLength = ABS(OffsetLength1) + ABS(OffsetLength2);
    OffsetWidth = ABS(OffsetWidth1) + ABS(OffsetWidth2);

    *pPoint1 = HigherPoint + OffsetLength * MainVec - OffsetWidth * MainVecPerp;
    *pPoint2 = HigherPoint + OffsetLength * MainVec + OffsetWidth * MainVecPerp;
    *pPoint3 = LowerPoint - OffsetLength * MainVec + OffsetWidth * MainVecPerp;
    *pPoint4 = LowerPoint - OffsetLength * MainVec - OffsetWidth * MainVecPerp;

    pPoint1->z = pPoint2->z = pPoint3->z = pPoint4->z = GetPosition().z;
}

C2dEffect *CEntity::GetRandom2dEffect(int32 effectType, bool8 mustBeFree)
{
    int32 numCandidates = 0;
    C2dEffect *pCandidates[32];

    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
    for (int32 j = 0; j < pBaseModel->GetNum2dEffects(); j++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(j);
        if (pEffect->m_type == effectType)
        {
            if (!mustBeFree || GetPedAttractorManager()->HasEmptySlot(pEffect, this))
            {
                if (numCandidates < 32)
                {
                    pCandidates[numCandidates] = pEffect;
                    numCandidates++;
                }
            }
        }
    }

    if (numCandidates)
        return pCandidates[CGeneral::GetRandomNumberInRange(0, numCandidates)];

    return NULL;
}
