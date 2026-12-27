#include "Renderer.h"
#include "Camera.h"
#include "Clock.h"
#include "Entity.h"
#include "Game.h"
#include "General.h"
#include "Physical.h"
#include "PtrList.h"
#include "TimeCycle.h"
#include "World.h"
#include "player.h"
#include "../../RWMBR/SDK/rq/RenderQueue.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/src/plcore/bavector.h"
#include "../../RWMBR/SDK/world/pipe/p2/mbr/openglpipe.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/TimeModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/glass.h"
#include "../Renderer/occlusion.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/specialfx.h"
#ifdef SAMP_BUILD
#include "../Renderer/weather.h"
#endif
#include "../Renderer/zonecull.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include <stdlib.h>
#include "ModelIds.h"

// names ours, not the original's (unconfirmed): an entity out of view still goes on the invisible list within these
#define RENDERER_INVISIBLE_ENTITY_DIST 30.0f
#define RENDERER_INVISIBLE_SKIDMARKS_DIST 200.0f  // a vehicle that always leaves skid marks

// Renderer.cpp.h
struct EntityInfo
{
    CEntity *pEntity;
    float dist;
};

// osw.cpp
extern "C" int PC_Scratch[16384];
// WorldScan.cpp
class CWorldScan
{
public:
    static void ScanWorld(RwV2d *pPoints, int32 numPoints, void (*pFunc)(int32, int32));
};
// emu_Arrays.cpp
u_native emu_ArraysGetID(u_native vertexRef);
// the first person camera (camera code)
extern bool gbFirstPersonRunThisFrame;

CVector CRenderer::ms_vecCameraPosition;
float CRenderer::ms_fCameraHeading;
float CRenderer::ms_fFarClipPlane;
int32 CRenderer::ms_nNoOfVisibleEntities;
int32 CRenderer::ms_nNoOfVisibleLods;
int32 CRenderer::ms_nNoOfInVisibleEntities;
int32 CRenderer::ms_nNoOfVisibleSuperLods;
u_native CRenderer::ms_aVisibleEntityPtrs[MAX_VISIBLE_ENTITY_PTRS] __attribute__((aligned(64)));
u_native CRenderer::ms_aVisibleLodPtrs[MAX_VISIBLE_LOD_PTRS] __attribute__((aligned(64)));
u_native CRenderer::ms_aVisibleSuperLodPtrs[MAX_VISIBLE_SUPERLOD_PTRS] __attribute__((aligned(64)));
u_native CRenderer::ms_aInVisibleEntityPtrs[MAX_INVISIBLE_ENTITY_PTRS] __attribute__((aligned(64)));
bool CRenderer::m_loadingPriority;
bool CRenderer::ms_bInTheSky;
CEntity *CRenderer::m_pFirstPersonVehicle;
EntityInfo *CRenderer::ms_pLodRenderList;
EntityInfo *CRenderer::ms_pLodDontRenderList;
bool CRenderer::ms_bRenderOutsideTunnels;
bool CRenderer::ms_bRenderTunnels;
static int32 gStreamingFlags;
static CEntity **gpEntityList;
float CRenderer::ms_lodDistScale = 1.2f;
float CRenderer::ms_lowLodDistScale = 1.0f;
float FadeDistMult = 1.0f;

bool AllowDistanceFog()
{
    return MobileSettings::Get(MS_Visuals) != 0;
}

void CRenderer::Init()
{
}

void CRenderer::Shutdown()
{
}

// The list for the reflections: as ConstructRenderList, but seen from the player's position with the camera's heading
// reversed, and without the mirror setup and the LOD scale for the camera's height.
void CRenderer::ConstructReflectionList()
{
    Int32 TunnelAttrFlags = CCullZones::FindTunnelAttributesForCoors(TheCamera.GetPosition());

    // 0x800 is zonecull.h's ATTRZONE_TUNNEL and 0x80 ATTRZONE_TUNNELTRANSITION, numbers here: those names are ours
    // and the unit's DWARF has no enum for them
    ms_bRenderTunnels = (TunnelAttrFlags & 0x880) != 0;
    ms_bRenderOutsideTunnels = (TunnelAttrFlags & 0x80) || !(TunnelAttrFlags & 0x800);

    ms_bInTheSky = false;
    ms_lowLodDistScale = CTimeCycle::GetLODMultiplier() * 10.0f;

    COcclusion::ProcessBeforeRendering();

    ms_nNoOfVisibleEntities = 0;
    ms_nNoOfVisibleLods = 0;
    ms_nNoOfInVisibleEntities = 0;

    ms_vecCameraPosition = FindPlayerPed(-1)->GetPosition();
    ms_fCameraHeading = TheCamera.GetReverseHeading();
    ms_fFarClipPlane = RwCameraGetFarClipPlane((RwCamera *)TheCamera);

    ResetLodRenderLists();

    ScanWorld();
    ProcessLodRenderLists();
    CStreaming::StartRenderEntities();
}

void CRenderer::ConstructRenderList()
{
    Int32 TunnelAttrFlags = CCullZones::FindTunnelAttributesForCoors(TheCamera.GetPosition());

    // 0x800 is zonecull.h's ATTRZONE_TUNNEL and 0x80 ATTRZONE_TUNNELTRANSITION, numbers here: those names are ours
    // and the unit's DWARF has no enum for them
    ms_bRenderTunnels = (TunnelAttrFlags & 0x880) != 0;
    ms_bRenderOutsideTunnels = (TunnelAttrFlags & 0x80) || !(TunnelAttrFlags & 0x800);

    ms_lowLodDistScale = 1.0f;
    ms_bInTheSky = false;

    CPed *pPlayer = FindPlayerPed(-1);
    if (pPlayer && pPlayer->GetAreaCode() == AREA_MAIN_MAP)
    {
        float groundHeight = TheCamera.CalculateGroundHeight(0);
        float buildingHeight = TheCamera.CalculateGroundHeight(2);
        bool inRemotePlane = IsPlayerRemotePlane();
        if (pPlayer->GetPosition().z - groundHeight > 50.0f && pPlayer->GetPosition().z - buildingHeight > 10.0f &&
            FindPlayerVehicle(-1, false) && !inRemotePlane)
            ms_bInTheSky = true;

        float height = TheCamera.GetPosition().z;

        if (height > 80.0f && !inRemotePlane)
        {
            float ratio = (height - 80.0f) / 170.0f;
            if (ratio > 1.0f)
                ratio = 1.0f;

            ms_lowLodDistScale = ratio * 1.2f + 1.0f;
        }
    }

    ms_lowLodDistScale = CTimeCycle::GetLODMultiplier() * ms_lowLodDistScale;

    CMirrors::BeforeConstructRenderList();

    COcclusion::ProcessBeforeRendering();

    ms_nNoOfVisibleEntities = 0;
    ms_nNoOfVisibleLods = 0;
    ms_nNoOfInVisibleEntities = 0;

    ms_vecCameraPosition = TheCamera.GetPosition();
    ms_fCameraHeading = TheCamera.GetHeading();
    ms_fFarClipPlane = RwCameraGetFarClipPlane((RwCamera *)TheCamera);

    ResetLodRenderLists();

    ScanWorld();

    ProcessLodRenderLists();

    CStreaming::StartRenderEntities();
}

void CRenderer::PreRender()
{
    FadeDistMult = 1.0f;

    if (RQHasCap(RQC_ATC) || RQHasCap(RQC_PVR) || RQHasCap(RQC_SlowGPU))
    {
        switch (MobileSettings::Get(MS_Visuals))
        {
        case 0:
            FadeDistMult = 0.0f;
            break;
        case 1:
            FadeDistMult = 0.25f;
            break;
        case 2:
            FadeDistMult = 0.6f;
            break;
        default:
            break;
        }
    }
    else
    {
        switch (MobileSettings::Get(MS_Visuals))
        {
        case 0:
            FadeDistMult = 0.0f;
            break;
        case 1:
            FadeDistMult = 0.5f;
            break;
        default:
            break;
        }
    }

    for (int32 i = 0; i < ms_nNoOfVisibleLods; i++)
        ((CEntity *)ms_aVisibleLodPtrs[i])->PreRender();

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
        ((CEntity *)ms_aVisibleEntityPtrs[i])->PreRender();

    for (int32 i = 0; i < ms_nNoOfVisibleSuperLods; i++)
        ((CEntity *)ms_aVisibleSuperLodPtrs[i])->PreRender();

    for (int32 i = 0; i < ms_nNoOfInVisibleEntities; i++)
        ((CEntity *)ms_aInVisibleEntityPtrs[i])->PreRender();

    CLink<CVisibilityPlugins::AlphaObjectInfo> *pLink;

    for (pLink = CVisibilityPlugins::m_alphaEntityList.GetFirst()->GetNext();
         pLink != CVisibilityPlugins::m_alphaEntityList.GetLast(); pLink = pLink->GetNext())
    {
        if (pLink->item.RenderFn == CVisibilityPlugins::RenderEntity)
        {
            ((CEntity *)pLink->item.pObj)->m_nFlags.bOffscreen = false;
            ((CEntity *)pLink->item.pObj)->PreRender();
        }
    }

    for (pLink = CVisibilityPlugins::m_alphaUnderwaterEntityList.GetFirst()->GetNext();
         pLink != CVisibilityPlugins::m_alphaUnderwaterEntityList.GetLast(); pLink = pLink->GetNext())
    {
        if (pLink->item.RenderFn == CVisibilityPlugins::RenderEntity)
        {
            ((CEntity *)pLink->item.pObj)->m_nFlags.bOffscreen = false;
            ((CEntity *)pLink->item.pObj)->PreRender();
        }
    }

    if (MobileSettings::Get(MS_Shadows) != MS_SHADOWS_HIGH)
        CShadows::RenderExtraPlayerShadows();
}

#ifdef SAMP_BUILD
extern void SetReflMap(float shininess);
extern void ResetEnvMap();
#endif

// The roads are the buildings whose model has the wet road reflection flag; RenderEverythingBarRoads leaves them out.
void CRenderer::RenderRoads()
{
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    DeActivateDirectional();
    SetAmbientColours();

#ifdef SAMP_BUILD
    // Rain water & Ultra wet-road reflections:
    // - On Ultra (MS_Visuals == 3): always active (0.24 dry sheen -> 0.36 mirror-wet in rain)
    // - On High (MS_Visuals == 2): active automatically whenever roads are wet from rain
    int visLvl = MobileSettings::Get(MS_Visuals);
    float rainWet = CWeather::WetRoads;
    bool ultraWetRoads = (!CMirrors::bRenderingReflection && CMirrors::reflBuffer[0] != NULL &&
                          (visLvl == 3 || (visLvl == 2 && rainWet > 0.05f)));
    if (ultraWetRoads)
    {
        float roadShininess = (visLvl == 3) ? (0.24f + 0.12f * rainWet) : (0.30f * rainWet);
        SetReflMap(roadShininess);
    }
#endif

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity *pEntity = (CEntity *)ms_aVisibleEntityPtrs[i];
        if (pEntity->GetIsTypeBuilding() &&
            ((CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex()))->GetWetRoadReflection())
            RenderOneRoad(pEntity);
    }

#ifdef SAMP_BUILD
    if (ultraWetRoads)
    {
        ResetEnvMap();
    }
#endif
}

void CRenderer::RenderFadingInEntities()
{
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    DeActivateDirectional();
    SetAmbientColours();

    CVisibilityPlugins::RenderFadingEntities();
}

void CRenderer::RenderFadingInUnderwaterEntities()
{
    DeActivateDirectional();
    SetAmbientColours();

    CVisibilityPlugins::RenderFadingUnderwaterEntities();
}

// The vertex buffer of the entity's atomic (a clump's first one), 0 if there's nothing instanced to take it from.
u_native GetBufferID(CEntity *ent)
{
    if (ent->m_pRwObject)
    {
        RpAtomic *atomic = (RpAtomic *)ent->m_pRwObject;
        if (RwObjectGetType(atomic) != rpATOMIC)
            atomic = GetFirstAtomic((RpClump *)atomic);
        RpGeometry *geom = RpAtomicGetGeometry(atomic);
        if (geom)
        {
            RwResEntry *entry = geom->repEntry;
            if (entry)
            {
                RxOpenGLResEntryHeader *resEntryHeader = (RxOpenGLResEntryHeader *)(entry + 1);
                RxOpenGLMeshInstanceData *instanceData = (RxOpenGLMeshInstanceData *)(resEntryHeader + 1);
                return emu_ArraysGetID(instanceData->vertexBufferRef);
            }
        }
    }
    return 0;
}

// qsort's order for the LODs: by vertex buffer, highest first, which puts those sharing a buffer next to each other.
int sortLODs(const void *A, const void *B)
{
    CEntity *aEnt = *(CEntity **)A;
    CEntity *bEnt = *(CEntity **)B;

    u_native id1 = GetBufferID(aEnt);
    u_native id2 = GetBufferID(bEnt);
    if (id1 > id2)
        return -1;
    if (id1 < id2)
        return 1;
    return 0;
}

// The visible entities by kind: the player, what isn't a vehicle, ped or object (nor a road), the other peds, the
// objects, the vehicles; the LODs last. Peds with a faded clump, cutscene objects and vehicles go through the alpha
// lists when those take them, and are drawn here when they don't.
void CRenderer::RenderEverythingBarRoads()
{
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    if (CGame::currArea == AREA_MAIN_MAP)
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)140);

    bool InCutScene = false;
    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FLYBY ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FIXED)
        InCutScene = true;

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity *pEntity = (CEntity *)ms_aVisibleEntityPtrs[i];
        if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->IsPlayer() == true)
        {
            if (CVisibilityPlugins::GetClumpAlpha((RpClump *)pEntity->GetRwObject()) == 255 ||
                !CVisibilityPlugins::InsertEntityIntoSortedList(
                    pEntity, (ms_vecCameraPosition - pEntity->GetPosition()).Magnitude()))
                RenderOneNonRoad(pEntity);
        }
    }

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity *pEntity = (CEntity *)ms_aVisibleEntityPtrs[i];
        if (!(pEntity->GetIsTypeVehicle() || pEntity->GetIsTypePed() || pEntity->GetIsTypeObject()) &&
            !((CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex()))->GetWetRoadReflection())
            RenderOneNonRoad(pEntity);
    }

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity *pEntity = (CEntity *)ms_aVisibleEntityPtrs[i];
        if (pEntity->GetIsTypePed() && !((CPed *)pEntity)->IsPlayer())
        {
            if (CVisibilityPlugins::GetClumpAlpha((RpClump *)pEntity->GetRwObject()) == 255 ||
                !CVisibilityPlugins::InsertEntityIntoSortedList(
                    pEntity, (ms_vecCameraPosition - pEntity->GetPosition()).Magnitude()))
                RenderOneNonRoad(pEntity);
        }
    }

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity *pEntity = (CEntity *)ms_aVisibleEntityPtrs[i];
        if (pEntity->GetIsTypeObject())
        {
            if (InCutScene == true && CVisibilityPlugins::InsertEntityIntoSortedList(
                                          pEntity, (ms_vecCameraPosition - pEntity->GetPosition()).Magnitude()))
                continue;
            RenderOneNonRoad(pEntity);
        }
    }

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity *pEntity = (CEntity *)ms_aVisibleEntityPtrs[i];
        if (pEntity->GetIsTypeVehicle())
        {
            // the underwater list, despite the DWARF's name, also holds other vehicles: those with the flag set
            bool bPutInBoatList = false;
            if (((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                // not from the wheel camera, from first person looking to the side, or while the boat is faded
                if (!(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_WHEELCAM ||
                      (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON &&
                       TheCamera.GetLookDirection() != LOOKING_FORWARD &&
                       TheCamera.GetLookDirection() != LOOKING_BEHIND) ||
                      CVisibilityPlugins::GetClumpAlpha((RpClump *)pEntity->GetRwObject()) != 255))
                    bPutInBoatList = true;
            }
            else
                bPutInBoatList = ((CPhysical *)pEntity)->m_nPhysicalFlags.bForceFullWaterCheck;

            if (bPutInBoatList)
            {
                if (!CVisibilityPlugins::InsertEntityIntoUnderwaterList(
                        pEntity, (ms_vecCameraPosition - pEntity->GetPosition()).Magnitude()))
                    RenderOneNonRoad(pEntity);
            }
            else
            {
                if (!CVisibilityPlugins::InsertEntityIntoSortedList(
                        pEntity, (ms_vecCameraPosition - pEntity->GetPosition()).Magnitude()))
                    RenderOneNonRoad(pEntity);
            }
        }
    }

    float superLodZMultiplier;  // unused (the DWARF's, line 688)

    // the LODs are drawn with the camera pulled back a little along its view, so they lose the depth test to the
    // detailed models in front of them (less with a 24-bit depth buffer)
    const float zShiftAmt = RQHasCap(RQC_Depth24) ? 0.05f : 0.2f;

    RwCameraEndUpdate(Scene.camera);

    RwMatrix *pMatrix2;
    RwFrame *pFrame = RwCameraGetFrame(Scene.camera);
    pMatrix2 = RwFrameGetMatrix(pFrame);

    pMatrix2->pos.x -= zShiftAmt * pMatrix2->at.x;
    pMatrix2->pos.y -= zShiftAmt * pMatrix2->at.y;
    pMatrix2->pos.z -= zShiftAmt * pMatrix2->at.z;

    RwMatrixUpdate(pMatrix2);
    RwFrameUpdateObjects(pFrame);
    RwFrameOrthoNormalize(pFrame);

    RwCameraBeginUpdate(Scene.camera);

    qsort(ms_aVisibleLodPtrs, ms_nNoOfVisibleLods, sizeof(u_native), sortLODs);
    for (int32 i = 0; i < ms_nNoOfVisibleLods; i++)
    {
        CEntity *pEntity = (CEntity *)ms_aVisibleLodPtrs[i];
        RenderOneNonRoad(pEntity);
    }

    RwCameraEndUpdate(Scene.camera);

    pMatrix2->pos.x += zShiftAmt * pMatrix2->at.x;
    pMatrix2->pos.y += zShiftAmt * pMatrix2->at.y;
    pMatrix2->pos.z += zShiftAmt * pMatrix2->at.z;

    RwMatrixUpdate(pMatrix2);
    RwFrameUpdateObjects(pFrame);
    RwFrameOrthoNormalize(pFrame);

    RwCameraBeginUpdate(Scene.camera);
}

void CRenderer::RenderFirstPersonVehicle()
{
    if (m_pFirstPersonVehicle)
    {
        bool bDontDrawWindows = false;
        CPlayerPed *pPlayer = CWorld::Players[0].pPed;
        if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_MICRO_UZI)
        {
            bDontDrawWindows = true;
            RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)80);
        }

        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        RenderOneNonRoad(m_pFirstPersonVehicle);

        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

        if (bDontDrawWindows)
            RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
    }
}

void CRenderer::RenderOneRoad(CEntity *pEntity)
{
    if (CPostEffects::IsVisionFXActive() == true)
    {
        CPostEffects::FilterFX_StoreAndSetDayNightBalance();
        pEntity->Render();
        CPostEffects::FilterFX_RestoreDayNightBalance();
    }
    else
    {
        pEntity->Render();
    }
}

void CRenderer::RenderOneNonRoad(CEntity *pEntity)
{
    bool ResetColours;

    if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->GetPedState() == PED_DRIVING)
        return;

    ResetColours = pEntity->SetupLighting();

    if (pEntity->GetIsTypeVehicle())
    {
        CVisibilityPlugins::SetupVehicleVariables((RpClump *)pEntity->GetRwObject());
        CVisibilityPlugins::InitAlphaAtomicList();
        CVehicle *pVehicle = (CVehicle *)pEntity;
        pVehicle->RenderDriverAndPassengers();
        pVehicle->SetupRender();
    }
    else if (!pEntity->m_nFlags.bBackfaceCulled)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    }

    if (CPostEffects::IsVisionFXActive() == true)
    {
        if (CPostEffects::m_bNightVision)
            CPostEffects::NightVisionSetLights();
        if (CPostEffects::m_bInfraredVision)
            CPostEffects::InfraredVisionSetLightsForDefaultObjects();
        CPostEffects::FilterFX_StoreAndSetDayNightBalance();
        pEntity->Render();
        CPostEffects::FilterFX_RestoreDayNightBalance();
    }
    else
    {
        pEntity->Render();
    }

    if (pEntity->GetIsTypeVehicle())
    {
        pEntity->m_nFlags.bImBeingRendered = true;
        CVisibilityPlugins::RenderAlphaAtomics();
        pEntity->m_nFlags.bImBeingRendered = false;
        ((CVehicle *)pEntity)->ResetAfterRender();
    }
    else if (!pEntity->m_nFlags.bBackfaceCulled)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
    }

    pEntity->RemoveLighting(ResetColours);
}

const float TEST_BASE_LIGHTING_VAL = 0.05f;

bool CEntity::SetupLighting()
{
    if (m_nFlags.bLightObject)
    {
        ActivateDirectional();
        float LightMult = CPointLights::GenerateLightsAffectingObject(&GetPosition(), NULL, this) * 0.5f;
        SetLightColoursForPedsCarsAndObjects(LightMult);
        return true;
    }
    return false;
}

void CEntity::RemoveLighting(bool reset)
{
    if (reset)
    {
        SetAmbientColours();
        DeActivateDirectional();
        CPointLights::RemoveLightsAffectingObject();
    }
}

bool CObject::SetupLighting()
{
    if (m_nPhysicalFlags.bRenderScorched)
    {
        WorldReplaceNormalLightsWithScorched(Scene.world, 0.18f);
        return true;
    }
    if (m_nFlags.bLightObject)
    {
        ActivateDirectional();
        return CRenderer::SetupVehiclePedLights(this);
    }
    return false;
}

void CObject::RemoveLighting(bool reset)
{
    if (reset)
    {
        CRenderer::RemoveVehiclePedLights(this, reset);
        SetAmbientColours();
        DeActivateDirectional();
    }
}

inline bool CRenderer::SetupVehiclePedLights(CPhysical *pEntity)
{
    float LightMult;

    CCarFXRenderer::SetFxEnvMapLightMult(1.0f);
    if (pEntity->m_nPhysicalFlags.bRenderScorched)
    {
        WorldReplaceNormalLightsWithScorched(Scene.world, 0.18f);
        return false;
    }
    else
    {
        CVector Temp = pEntity->GetPosition();
        pEntity->m_lightingFromPointLights = 0.0f;
        LightMult = CPointLights::GenerateLightsAffectingObject(&Temp, &pEntity->m_lightingFromPointLights, pEntity);
        LightMult =
            CMaths::MultNorm(LightMult, TEST_BASE_LIGHTING_VAL + CMaths::MultNorm(pEntity->GetLightingFromCol(true),
                                                                                  1.0f - TEST_BASE_LIGHTING_VAL));
    }

    CCarFXRenderer::SetFxEnvMapLightMult(LightMult);
    SetLightColoursForPedsCarsAndObjects(LightMult);
    return true;
}

void CRenderer::RemoveVehiclePedLights(CPhysical *pEntity, bool ResetColours)
{
    if (!pEntity->m_nPhysicalFlags.bRenderScorched)
        CPointLights::RemoveLightsAffectingObject();
}

bool CPed::SetupLighting()
{
    ActivateDirectional();
    return CRenderer::SetupVehiclePedLights(this);
}

void CPed::RemoveLighting(bool reset)
{
    CRenderer::RemoveVehiclePedLights(this, reset);
    SetAmbientColours();
    DeActivateDirectional();
}

bool CVehicle::SetupLighting()
{
    ActivateDirectional();
    return CRenderer::SetupVehiclePedLights(this);
}

void CVehicle::RemoveLighting(bool reset)
{
    CRenderer::RemoveVehiclePedLights(this, reset);
    SetAmbientColours();
    DeActivateDirectional();
}

bool CCutsceneObject::SetupLighting()
{
    ActivateDirectional();
    return CRenderer::SetupVehiclePedLights(this);
}

void CCutsceneObject::RemoveLighting(bool reset)
{
    CRenderer::RemoveVehiclePedLights(this, reset);
    SetAmbientColours();
    DeActivateDirectional();
}

float CalcNewDelta(RwV2d *pStartPoint, RwV2d *pEndPoint)
{
    return (pEndPoint->x - pStartPoint->x) / (pEndPoint->y - pStartPoint->y);
}

void LimitFrustumVector(CVector &vec, const CVector &origin, float minZ)
{
    float ratio = (minZ - origin.z) / (vec.z - origin.z);

    vec = origin + (vec - origin) * ratio;
}

// world coordinates to sector indices on the two grids (50 unit sectors with the map's centre at 60, 200 unit ones with
// it at 15): macros in the original, whose instructions share one column (#2679); names ours, not the original's
// (unconfirmed): the PC repository's
#define WORLD_TO_SECTOR(x) (((x) / WORLD_SECTOR_SIZE) + WORLD_SECTOR_OFFSET)
#define WORLD_TO_LOD_SECTOR(x) (((x) / 200.0f) + 15.0f)

// Scans the sectors the camera's view covers, on two grids: the map's sectors (50 units) up to 300 units away, and the
// big buildings' (200 units) up to the far plane.
void CRenderer::ScanWorld()
{
    static CVector oldCameraPosn;
    static CVector oldCameraView;
    const RwV2d *pVw = RwCameraGetViewWindow(TheCamera.m_pRwCamera);
    float farPlane = RwCameraGetFarClipPlane((RwCamera *)TheCamera);
    RwV3d frustumPoints[13] = {
        {0.0f, 0.0f, 0.0f},
        {-pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
        {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
    };
    RwV2d frustumTri[5];
    RwFrame *pFrame = RwCameraGetFrame((RwCamera *)TheCamera);
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);

    m_pFirstPersonVehicle = NULL;

    CVisibilityPlugins::InitAlphaEntityList();

    CWorld::AdvanceCurrentScanCode();

    oldCameraPosn = TheCamera.GetPosition();
    oldCameraView = TheCamera.m_cameraMatrix.GetForward();

    // 0 is the camera, 1-4 the far plane's corners; 5, 6, 9 and 10 the same corners 300 units away, and 7, 8, 11 and 12
    // those pulled towards the view's axis (not used after this)
    frustumPoints[5] = CVector(frustumPoints[1]) * 300.0f / farPlane;
    frustumPoints[6] = CVector(frustumPoints[2]) * 300.0f / farPlane;
    frustumPoints[7] = frustumPoints[5];
    frustumPoints[8] = frustumPoints[6];
    frustumPoints[7].x *= 0.2f;
    frustumPoints[8].x *= 0.2f;
    frustumPoints[7].y *= 0.2f;
    frustumPoints[8].y *= 0.2f;
    frustumPoints[9] = CVector(frustumPoints[3]) * 300.0f / farPlane;
    frustumPoints[10] = CVector(frustumPoints[4]) * 300.0f / farPlane;
    frustumPoints[11] = frustumPoints[9];
    frustumPoints[12] = frustumPoints[10];
    frustumPoints[11].x *= 0.2f;
    frustumPoints[12].x *= 0.2f;
    frustumPoints[11].y *= 0.2f;
    frustumPoints[12].y *= 0.2f;

    RwV3dTransformPoints(frustumPoints, frustumPoints, 13, pMatrix);

    m_loadingPriority = false;

    // in grid coordinates: 50 unit sectors with the map's centre at 60
    {
        frustumTri[0].x = WORLD_TO_SECTOR(frustumPoints[0].x);
        frustumTri[0].y = WORLD_TO_SECTOR(frustumPoints[0].y);
        frustumTri[1].x = WORLD_TO_SECTOR(frustumPoints[5].x);
        frustumTri[1].y = WORLD_TO_SECTOR(frustumPoints[5].y);
        frustumTri[2].x = WORLD_TO_SECTOR(frustumPoints[6].x);
        frustumTri[2].y = WORLD_TO_SECTOR(frustumPoints[6].y);
        frustumTri[3].x = WORLD_TO_SECTOR(frustumPoints[9].x);
        frustumTri[3].y = WORLD_TO_SECTOR(frustumPoints[9].y);
        frustumTri[4].x = WORLD_TO_SECTOR(frustumPoints[10].x);
        frustumTri[4].y = WORLD_TO_SECTOR(frustumPoints[10].y);

        CWorldScan::ScanWorld(frustumTri, 5, ScanSectorList);
    }

    // and 200 unit sectors with the map's centre at 15
    {
        frustumTri[0].x = WORLD_TO_LOD_SECTOR(frustumPoints[0].x);
        frustumTri[0].y = WORLD_TO_LOD_SECTOR(frustumPoints[0].y);
        frustumTri[1].x = WORLD_TO_LOD_SECTOR(frustumPoints[1].x);
        frustumTri[1].y = WORLD_TO_LOD_SECTOR(frustumPoints[1].y);
        frustumTri[2].x = WORLD_TO_LOD_SECTOR(frustumPoints[2].x);
        frustumTri[2].y = WORLD_TO_LOD_SECTOR(frustumPoints[2].y);
        frustumTri[3].x = WORLD_TO_LOD_SECTOR(frustumPoints[3].x);
        frustumTri[3].y = WORLD_TO_LOD_SECTOR(frustumPoints[3].y);
        frustumTri[4].x = WORLD_TO_LOD_SECTOR(frustumPoints[4].x);
        frustumTri[4].y = WORLD_TO_LOD_SECTOR(frustumPoints[4].y);

        CWorldScan::ScanWorld(frustumTri, 5, ScanBigBuildingList);
    }
}

// A faded entity, or one drawn last, goes on the sorted alpha list if that takes it; if not, or for any other, on the
// visible LOD list when it has LOD children (and isn't underwater), on the visible list otherwise.
void CRenderer::AddEntityToRenderList(CEntity *pEntity, float dist)
{
    CModelInfo::GetModelInfo(pEntity->GetModelIndex())->SetHasBeenPreRendered(false);

    if (!pEntity->m_nFlags.bDistanceFade)
    {
        if (pEntity->m_nFlags.bDrawLast && CVisibilityPlugins::InsertEntityIntoSortedList(pEntity, dist))
        {
            pEntity->m_nFlags.bDistanceFade = false;
            return;
        }
    }
    else if (CVisibilityPlugins::InsertEntityIntoSortedList(pEntity, dist))
        return;

    if (pEntity->GetNumLodChildren() && !pEntity->m_nFlags.bUnderwater)
    {
        ms_aVisibleLodPtrs[ms_nNoOfVisibleLods] = (u_native)pEntity;
        ms_nNoOfVisibleLods++;
    }
    else
    {
        ms_aVisibleEntityPtrs[ms_nNoOfVisibleEntities] = (u_native)pEntity;
        ms_nNoOfVisibleEntities++;
    }
}

// The fade distance is a macro: line 1500's multiply and load share the initialiser's column (19), and lines
// 1534/1543/1639 subtract the unchanged 22 * GetFadeDistMult() where fadeDist may have changed (the name is ours; line
// 1639's `<` at column 41 says it is 15 characters long).
#define LOD_FADE_LENGTH (22.0f * GetFadeDistMult())

// What the scan does with a map entity at distance dist (from its LOD's position), its draw distance lodDist and the
// fade band fadeDist beyond it:
// - inside the draw distance with a model loaded: VISIBLE if on screen (into the LOD render list instead when its LOD
//   has several children, and counted as a rendered child of its LOD), OFFSCREEN if not;
// - in the fade band with a model: added to the render list here, faded (bDistanceFade), and INVISIBLE to the caller;
// - a little further out (and visible): STREAM_MODEL, to have the model requested before it comes into range;
// - a model not loaded for an entity whose LOD has several children: put on the LOD render list so the LOD stands in
//   (ProcessLodRenderLists), and its model requested.
inline CRenderer::VisibilityState CRenderer::SetupMapEntityVisibility(CEntity *pEntity, CBaseModelInfo *pModelInfo,
                                                                      float dist, bool doStream)
{
    RwObject *pRwObject = pModelInfo->GetRwObject();
    CEntity *pLod = pEntity->GetLod();
    float fadeDist = LOD_FADE_LENGTH;
#ifdef SAMP_BUILD
    float boundRadius = pModelInfo->HasColModel() ? pModelInfo->GetColModel().GetBoundRadius() : 5.0f;
    float lodDist = CMaths::Min(pModelInfo->GetLodDistance(), ms_fFarClipPlane + boundRadius);
#else
    float lodDist =
        CMaths::Min(pModelInfo->GetLodDistance(), ms_fFarClipPlane + pModelInfo->GetColModel().GetBoundRadius());
#endif

    if (!pEntity->m_nFlags.bTunnelTransition)
    {
        if (!ms_bRenderTunnels && pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
        if (!ms_bRenderOutsideTunnels && !pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
    }

    if (pLod == NULL)
    {
        float lodDistUnscaled = CMaths::Min(pModelInfo->GetLodDistanceUnscaled(), lodDist);
        if (lodDistUnscaled > 150.0f)
            fadeDist = (lodDistUnscaled / 15.0f) + 10.0f;
        if (pEntity->m_nFlags.bIsBIGBuilding)
            lodDist *= ms_lowLodDistScale;
    }

    if (pRwObject == NULL && pLod && pLod->GetNumLodChildren() > 1)
    {
        if (dist + fadeDist - LOD_FADE_LENGTH < lodDist)
        {
            AddToLodRenderList(pEntity, dist);
            return ENTITY_STREAM_MODEL;
        }
    }

    if (pRwObject && dist + fadeDist - LOD_FADE_LENGTH < lodDist)
    {
        if (pEntity->GetRwObject() == NULL)
            pEntity->CreateRwObject();
        if (pEntity->GetRwObject() == NULL || !pEntity->m_nFlags.bIsVisible)
            return ENTITY_INVISIBLE;
        if (pEntity->GetIsOnScreen() && !pEntity->IsEntityOccluded())
        {
            if (pModelInfo->GetAlpha() != 255)
                pEntity->m_nFlags.bDistanceFade = true;
            else
                pEntity->m_nFlags.bDistanceFade = false;
            if (pLod)
            {
                if (pModelInfo->GetAlpha() == 255)
                    pLod->AddLodChildRendered();
                if (pLod->GetNumLodChildren() > 1)
                {
                    AddToLodRenderList(pEntity, dist);
                    return ENTITY_INVISIBLE;
                }
            }
            return ENTITY_VISIBLE;
        }
        else
        {
            if (!pModelInfo->GetHasBeenPreRendered())
                pModelInfo->SetAlpha(255);
            pModelInfo->SetHasBeenPreRendered(false);
            return ENTITY_OFFSCREEN;
        }
    }

    if (pEntity->m_nFlags.bDontStream)
        return ENTITY_INVISIBLE;

    if (pRwObject && dist - LOD_FADE_LENGTH < lodDist)
    {
        if (pEntity->GetRwObject() == NULL)
            pEntity->CreateRwObject();
        if (pEntity->GetRwObject() == NULL || !pEntity->m_nFlags.bIsVisible)
            return ENTITY_INVISIBLE;
        else if (pEntity->GetIsOnScreen() && !pEntity->IsEntityOccluded())
        {
            pEntity->m_nFlags.bDistanceFade = true;
            if (pEntity->GetLod() && pEntity->GetLod()->GetNumLodChildren() > 1)
            {
                AddToLodRenderList(pEntity, dist);
                return ENTITY_INVISIBLE;
            }
            AddEntityToRenderList(pEntity, dist);
            return ENTITY_INVISIBLE;
        }
        else
        {
            if (!pModelInfo->GetHasBeenPreRendered())
                pModelInfo->SetAlpha(255);
            pModelInfo->SetHasBeenPreRendered(false);
            return ENTITY_INVISIBLE;
        }
    }

    if (dist - (LOD_FADE_LENGTH + (LOD_FADE_LENGTH + 10.0f)) < lodDist && doStream && pEntity->m_nFlags.bIsVisible)
    {
        if (pEntity->GetRwObject() == NULL)
            pEntity->CreateRwObject();
        return ENTITY_STREAM_MODEL;
    }

    return ENTITY_INVISIBLE;
}

CRenderer::VisibilityState CRenderer::SetupEntityVisibility(CEntity *pEntity, float &dist)
{
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    CAtomicModelInfo *pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
    int32 otherModel;
    bool doStream = true;

    if (pEntity->GetIsTypeVehicle() && !pEntity->m_nFlags.bTunnelTransition)
    {
        if (!ms_bRenderTunnels && pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
        if (!ms_bRenderOutsideTunnels && !pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
    }

    if (pAtomicModelInfo == NULL)
    {
        if (pModelInfo->GetModelType() != MI_TYPE_CLUMP && pModelInfo->GetModelType() != MI_TYPE_WEAPON)
        {
            // the player's vehicle in first person: hidden, or left to RenderFirstPersonVehicle
            if (FindPlayerVehicle(-1, false) == pEntity)
            {
                CCam *pCam = &TheCamera.Cams[TheCamera.ActiveCam];

                if (gbFirstPersonRunThisFrame)
                {
                    int32 lastCam = pCam->DirectionWasLooking;
                    if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() != VEHICLE_TYPE_BIKE ||
                        !((CBike *)FindPlayerVehicle(-1, false))->m_nBikeFlags.bWheelieForCamera)
                    {
                        if (lastCam == LOOKING_FORWARD)
                            return ENTITY_OFFSCREEN;
                        if (pEntity->GetModelIndex() == MODEL_RHINO || pEntity->GetModelIndex() == MODEL_COACH ||
                            TheCamera.m_bInATunnelAndABigVehicle)
                            return ENTITY_OFFSCREEN;
                        // Line 1728 has the lastCam test at an `&&` column with pHandling 25 columns later, and
                        // line 1738 is the only m_pFirstPersonVehicle store; the flags test's own column (1724:14)
                        // is unexplained.
                        if (lastCam == LOOKING_BEHIND &&
                            (((CVehicle *)pEntity)->pHandling->mFlags & MF_NO_1STPERSON_LOOKBEHIND))
                            return ENTITY_OFFSCREEN;
                        if (lastCam != LOOKING_BEHIND ||
                            ((CVehicle *)pEntity)->GetBaseVehicleType() != VEHICLE_TYPE_BOAT ||
                            pEntity->GetModelIndex() == MODEL_PREDATOR || pEntity->GetModelIndex() == MODEL_REEFER ||
                            pEntity->GetModelIndex() == MODEL_TROPIC || pEntity->GetModelIndex() == MODEL_SKIMMER)
                        {
                            m_pFirstPersonVehicle = pEntity;
                            return ENTITY_OFFSCREEN;
                        }
                    }
                }
            }

            if (pEntity->GetRwObject() == NULL)
                return ENTITY_INVISIBLE;
            if (!pEntity->m_nFlags.bIsVisible &&
                !(CMirrors::TypeOfMirror != CMirrors::MIRTYPE_NONE && pEntity->GetModelIndex() == 0))
                return ENTITY_INVISIBLE;
            if (!pEntity->IsInCurrentArea() && pEntity->GetIsTypeVehicle())
                return ENTITY_INVISIBLE;
            if (!pEntity->GetIsOnScreen() || pEntity->IsEntityOccluded())
                return ENTITY_OFFSCREEN;
            if (!pEntity->m_nFlags.bDrawLast)
                return ENTITY_VISIBLE;
            pEntity->m_nFlags.bDistanceFade = false;
            AddEntityToRenderList(pEntity, (pEntity->GetPosition() - ms_vecCameraPosition).Magnitude());
            return ENTITY_INVISIBLE;
        }
    }
    else if (pModelInfo->GetModelType() == MI_TYPE_TIME)
    {
        CTimeInfo *pTimeInfo = pModelInfo->GetTimeInfo();
        otherModel = pTimeInfo->GetOtherTimeModel();
        if (!CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
        {
            if (otherModel == -1 || CModelInfo::GetModelInfo(otherModel)->GetRwObject())
            {
                pEntity->DeleteRwObject();
                return ENTITY_INVISIBLE;
            }
            doStream = false;
        }
        else
        {
            if (otherModel != -1 && CModelInfo::GetModelInfo(otherModel)->GetRwObject())
                pModelInfo->SetAlpha(255);
        }
    }
    else if (pEntity->m_nFlags.bDontStream)
    {
        if (pEntity->GetRwObject() == NULL)
            return ENTITY_INVISIBLE;
        if (!pEntity->m_nFlags.bIsVisible &&
            !(CMirrors::TypeOfMirror != CMirrors::MIRTYPE_NONE && pEntity->GetModelIndex() == 0))
            return ENTITY_INVISIBLE;
        if (!pEntity->GetIsOnScreen() || pEntity->IsEntityOccluded())
            return ENTITY_OFFSCREEN;
        if (pEntity->m_nFlags.bDrawLast)
        {
            CVisibilityPlugins::InsertEntityIntoSortedList(pEntity,
                                                           (pEntity->GetPosition() - ms_vecCameraPosition).Magnitude());
            pEntity->m_nFlags.bDistanceFade = false;
            return ENTITY_INVISIBLE;
        }
        return ENTITY_VISIBLE;
    }

    if (!pEntity->IsInCurrentArea())
        return ENTITY_INVISIBLE;

    CVector distV;
    CEntity *pLod = pEntity->GetLod();
    if (pLod == NULL)
        pLod = pEntity;
    distV = pLod->GetPosition();
    distV -= ms_vecCameraPosition;
    dist = distV.Magnitude();

    if (dist > 300.0f && pModelInfo->GetLodDistance() > 300.0f)
    {
        if (dist < pModelInfo->GetLodDistance() + LOD_FADE_LENGTH)
            dist += pModelInfo->GetLodDistance() - 300.0f;
    }

    return SetupMapEntityVisibility(pEntity, pModelInfo, dist, doStream);
}

CRenderer::VisibilityState CRenderer::SetupBigBuildingVisibility(CEntity *pEntity, float &dist)
{
    CLodAtomicModelInfo *pModelInfo = (CLodAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    int32 otherModel;
    bool doStream = true;

    if (!pEntity->IsInCurrentArea())
        return ENTITY_INVISIBLE;

    if (pModelInfo->GetModelType() == MI_TYPE_TIME)
    {
        CTimeInfo *pTimeInfo = pModelInfo->GetTimeInfo();
        otherModel = pTimeInfo->GetOtherTimeModel();
        if (!CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
        {
            if (otherModel == -1 || CModelInfo::GetModelInfo(otherModel)->GetRwObject())
            {
                pEntity->DeleteRwObject();
                return ENTITY_INVISIBLE;
            }
            doStream = false;
        }
        else
        {
            if (otherModel != -1 && CModelInfo::GetModelInfo(otherModel)->GetRwObject())
                pModelInfo->SetAlpha(255);
        }
    }
    else if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        if (pEntity->IsVisible() && !pEntity->IsEntityOccluded())
            return ENTITY_VISIBLE;
        return ENTITY_INVISIBLE;
    }

    CVector distV;
    CEntity *pLod = pEntity->GetLod();
    distV = (pLod ? pLod : pEntity)->GetPosition();
    distV -= ms_vecCameraPosition;
    dist = distV.Magnitude();

    if (pEntity->HasLodChildBeenRendered())
    {
        if (pLod)
            pLod->AddLodChildRendered();
        if (pEntity->GetNumLodChildren() > 1)
            AddToLodRenderList(pEntity, dist);
        else
            pEntity->ResetLodRenderedCounter();
        if (pEntity->GetRwObject() == NULL)
            pEntity->CreateRwObject();
        return ENTITY_STREAM_MODEL;
    }

    VisibilityState rt = SetupMapEntityVisibility(pEntity, pModelInfo, dist, doStream);
    if (rt == ENTITY_VISIBLE && pEntity->GetNumLodChildren() > 1)
    {
        if (pLod && pModelInfo->GetAlpha() == 255)
            pLod->AddLodChildRendered();
        AddToLodRenderList(pEntity, dist);
        return ENTITY_INVISIBLE;
    }
    return rt;
}

// Leaves the sector's 5 lists at the start of PC_Scratch. Outside the map only the repeat sector's exist: the building
// and dummy lists are NULL.
inline void CRenderer::ConstructPtrList(Int32 BlockX, Int32 BlockY)
{
    CRepeatSector *pRSector = &CWorld::GetRepeatSector(BlockX, BlockY);
    CPtrList **ppPtrList = (CPtrList **)PC_Scratch;

    if (BlockX >= 0 && BlockY >= 0 && BlockX < WORLD_NUM_SECTORS_X && BlockY < WORLD_NUM_SECTORS_Y)
    {
        CSector *pSector = &CWorld::GetSector(BlockX, BlockY);
        ppPtrList[0] = &pSector->GetOverlapBuildingPtrList();
        ppPtrList[1] = &pRSector->GetOverlapObjectPtrList();
        ppPtrList[2] = &pRSector->GetOverlapVehiclePtrList();
        ppPtrList[3] = &pRSector->GetOverlapPedPtrList();
        ppPtrList[4] = &pSector->GetOverlapDummyPtrList();
    }
    else
    {
        ppPtrList[0] = NULL;
        ppPtrList[1] = &pRSector->GetOverlapObjectPtrList();
        ppPtrList[2] = &pRSector->GetOverlapVehiclePtrList();
        ppPtrList[3] = &pRSector->GetOverlapPedPtrList();
        ppPtrList[4] = NULL;
    }
}

void CRenderer::ScanSectorList(Int32 BlockX, Int32 BlockY)
{
    int32 i = 5;
    float DiffX, DiffY;
    VisibilityState visState;
    CPtrNode *pNode;
    float distance;
    bool bPrioritySector = false;

    // a sector near the camera or ahead of it (within about 20 degrees of its heading) gets its models streamed first
    float sectorCentreX = (BlockX - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE + 25.0f;
    float sectorCentreY = (BlockY - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE + 25.0f;
    float diffX = sectorCentreX - ms_vecCameraPosition.x;
    float diffY = sectorCentreY - ms_vecCameraPosition.y;
    float distSqr = diffX * diffX + diffY * diffY;

    if (distSqr < 10000.0f)
        bPrioritySector = true;
    else
    {
        float angle = CMaths::ATan2(-diffX, diffY) - ms_fCameraHeading;
        if (CMaths::Abs(CGeneral::LimitRadianAngle(angle)) < 0.36f)
            bPrioritySector = true;
    }

    ConstructPtrList(BlockX, BlockY);

    CPtrList **ppPtrListArray = (CPtrList **)PC_Scratch;
    while (i--)
    {
        if (*ppPtrListArray != NULL)
        {
            pNode = (*ppPtrListArray)->GetHeadPtr();
            while (pNode)
            {
                CEntity *pEntity = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                    continue;
                pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                pEntity->m_nFlags.bOffscreen = false;

                visState = SetupEntityVisibility(pEntity, distance);
                switch (visState)
                {
                case ENTITY_STREAM_MODEL:
                    if (!CStreaming::IsStreamingDisabled() && pEntity->GetIsOnScreen() && !ms_bInTheSky)
                    {
                        bool bPriorityEntity = false;
                        if (CStreaming::HasModelLoaded(pEntity->GetModelIndex()))
                            bPriorityEntity = bPrioritySector;
                        else
                        {
                            if (pEntity->IsEntityOccluded() == false)
                                bPriorityEntity = bPrioritySector;
                            if (bPriorityEntity)
                                m_loadingPriority = true;
                        }
                        if (bPriorityEntity || !m_loadingPriority || CStreaming::GetNumberModelsRequested() <= 0)
                            CStreaming::RequestModel(pEntity->GetModelIndex(), 0);
                    }
                    break;
                case ENTITY_VISIBLE:
                    AddEntityToRenderList(pEntity, distance);
                    break;
                case ENTITY_INVISIBLE:
                    if (!CGlass::IsObjectGlass(pEntity))
                        break;
                    // invisible glass still gets its pre-render effects, like an entity off screen
                case ENTITY_OFFSCREEN:
                    pEntity->m_nFlags.bOffscreen = true;
                    // close enough (and the list not full), its pre-render effects still run: see PreRender
                    if (pEntity->m_nFlags.bHasPreRenderEffects)
                    {
                        float DistNotVisible;
                        DiffX = ms_vecCameraPosition.x - pEntity->GetPosition().x;
                        DistNotVisible = RENDERER_INVISIBLE_ENTITY_DIST;
                        if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->m_nVehicleFlags.bAlwaysSkidMarks)
                            DistNotVisible = RENDERER_INVISIBLE_SKIDMARKS_DIST;
                        if (DiffX > -DistNotVisible && DiffX < DistNotVisible)
                        {
                            DiffY = ms_vecCameraPosition.y - pEntity->GetPosition().y;
                            if (DiffY > -DistNotVisible && DiffY < DistNotVisible)
                            {
                                if (ms_nNoOfInVisibleEntities < 149)
                                {
                                    ms_aInVisibleEntityPtrs[ms_nNoOfInVisibleEntities] = (u_native)pEntity;
                                    ms_nNoOfInVisibleEntities++;
                                }
                            }
                        }
                    }
                    break;
                }
            }
        }
        ppPtrListArray++;
    }
}

// a LOD sector index's world coordinate (its lower edge): a macro in the original, whose instructions share one
// column (#2565); name ours, not the original's (unconfirmed): the PC repository's, though the original's use is 31
// characters long
#define LOD_SECTOR_TO_WORLD(n) (((n) - 15) * 200.0f)

void CRenderer::ScanBigBuildingList(Int32 BlockX, Int32 BlockY)
{
    if (BlockX >= 0 && BlockY >= 0 && BlockX < 30 && BlockY < 30)
    {
        CPtrList *pList = &CWorld::GetLodPtrList(BlockX, BlockY);
        VisibilityState visState;
        CPtrNode *pNode = pList->GetHeadPtr();
        int32 time;
        float distance;
        bool bPrioritySector = false;

        float sectorCentreX = LOD_SECTOR_TO_WORLD(BlockX) + 100.0f;
        float sectorCentreY = LOD_SECTOR_TO_WORLD(BlockY) + 100.0f;
        float diffX = sectorCentreX - ms_vecCameraPosition.x;
        float diffY = sectorCentreY - ms_vecCameraPosition.y;
        float distSqr = diffX * diffX + diffY * diffY;

        // bPrioritySector (the DWARF's name) means the opposite of ScanSectorList's here: it marks a far sector off to
        // the side of or behind the camera (more than 0.7 radians off its heading), whose LODs aren't requested
        if (distSqr >= 80000.0f)
        {
            float angle = CMaths::ATan2(-diffX, diffY) - ms_fCameraHeading;
            if (CMaths::Abs(CGeneral::LimitRadianAngle(angle)) > 0.7f)
                bPrioritySector = true;
        }

        while (pNode)
        {
            CEntity *pEntity = (CEntity *)pNode->GetPtr();
            if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
            {
                pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                visState = SetupBigBuildingVisibility(pEntity, distance);

                switch (visState)
                {
                case ENTITY_STREAM_MODEL:
                    if (!CStreaming::IsStreamingDisabled() && !bPrioritySector)
                    {
                        bool bPriorityEntity;  // unused (the DWARF's, line 2199)
                        CStreaming::RequestModel(pEntity->GetModelIndex(), 0);
                    }
                    break;
                case ENTITY_VISIBLE:
                    AddEntityToRenderList(pEntity, distance + 0.01f);
                    pEntity->m_nFlags.bOffscreen = false;
                    break;
                }
            }
            pNode = pNode->GetNextPtr();
        }
    }
}

void CRenderer::ScanSectorList_RequestModels(Int32 BlockX, Int32 BlockY)
{
    CSector *pSector;
    CRepeatSector *pRSector;

    if (BlockX >= 0 && BlockY >= 0 && BlockX < WORLD_NUM_SECTORS_X && BlockY < WORLD_NUM_SECTORS_Y)
    {
        pRSector = &CWorld::GetRepeatSector(BlockX, BlockY);
        pSector = &CWorld::GetSector(BlockX, BlockY);
        ScanPtrList_RequestModels(pSector->GetOverlapBuildingPtrList());
        ScanPtrList_RequestModels(pSector->GetOverlapDummyPtrList());
        ScanPtrList_RequestModels(pRSector->GetOverlapObjectPtrList());
    }
}

void CRenderer::ScanPtrList_RequestModels(CPtrList &ptrList)
{
    CPtrNode *pNode = ptrList.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (ShouldModelBeStreamed(pEntity, ms_vecCameraPosition, ms_fFarClipPlane) == true)
                CStreaming::RequestModel(pEntity->GetModelIndex(), gStreamingFlags);
        }
    }
}

// Requests what a camera at posn with that heading would see. flags isn't used: the request is always a load scene's.
void CRenderer::RequestObjectsInDirection(const CVector &posn, float heading, int32 flags)
{
    RwMatrix matrix;
    RwV3d xAxis = {1.0f, 0.0f, 0.0f};
    RwV3d zAxis = {0.0f, 0.0f, 1.0f};

    RwMatrixSetIdentityMacro(&matrix);
    RwMatrixRotate(&matrix, &xAxis, 90.0f, rwCOMBINEREPLACE);
    RwMatrixRotate(&matrix, &zAxis, heading * 180.0f / PI + 180.0f, rwCOMBINEPOSTCONCAT);
    RwMatrixTranslate(&matrix, &posn, rwCOMBINEPOSTCONCAT);

    RequestObjectsInFrustum(&matrix, STRFLAG_LOADSCENE);
}

void CRenderer::RequestObjectsInFrustum(RwMatrix *pMatrix, int32 flags)
{
    const RwV2d *pVw = &TheCamera.m_pRwCamera->viewWindow;
    float farPlane = RwCameraGetFarClipPlane((RwCamera *)TheCamera);
    RwV3d frustumPoints[13] = {
        {0.0f, 0.0f, 0.0f},
        {-pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
        {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
    };
    RwV2d frustumTri[4];

    CWorld::AdvanceCurrentScanCode();

    if (pMatrix == NULL)
    {
        RwFrame *pFrame = RwCameraGetFrame(TheCamera.m_pRwCamera);
        pMatrix = RwFrameGetMatrix(pFrame);
    }

    ms_vecCameraPosition = *RwMatrixGetPos(pMatrix);
    ms_fFarClipPlane = 300.0f;
    gStreamingFlags = flags;

    uint32 camMode;  // unused (the DWARF's, line 2513)

    // a camera looking up takes the far plane's other two corners for the triangle
    if (RwMatrixGetAt(pMatrix)->z <= 0.0f)
    {
        frustumPoints[5] = CVector(frustumPoints[1]) * 300.0f / farPlane;
        frustumPoints[6] = CVector(frustumPoints[2]) * 300.0f / farPlane;
    }
    else
    {
        frustumPoints[5] = CVector(frustumPoints[4]) * 300.0f / farPlane;
        frustumPoints[6] = CVector(frustumPoints[3]) * 300.0f / farPlane;
    }

    RwV3dTransformPoints(frustumPoints, frustumPoints, 13, pMatrix);

    frustumTri[0].x = frustumPoints[0].x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[0].y = frustumPoints[0].y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[1].x = frustumPoints[5].x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[1].y = frustumPoints[5].y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[2].x = frustumPoints[6].x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[2].y = frustumPoints[6].y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;

    CWorldScan::ScanWorld(frustumTri, 3, ScanSectorList_RequestModels);
}

void CRenderer::ScanSectorList_ListModels(Int32 BlockX, Int32 BlockY)
{
    int32 i = 5;
    CPtrNode *pNode;

    ConstructPtrList(BlockX, BlockY);

    CPtrList **ppPtrListArray = (CPtrList **)PC_Scratch;

    while (i--)
    {
        if (*ppPtrListArray)
        {
            for (pNode = (*ppPtrListArray)->GetHeadPtr(); pNode;)
            {
                CEntity *pEntity = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();
                if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    if (pEntity->IsInCurrentArea())
                    {
                        *gpEntityList = pEntity;
                        gpEntityList++;
                    }
                }
            }
        }
        ppPtrListArray++;
    }
}

void CRenderer::ScanSectorList_ListModelsVisible(Int32 BlockX, Int32 BlockY)
{
    int32 i = 5;
    CPtrNode *pNode;

    ConstructPtrList(BlockX, BlockY);

    CPtrList **ppPtrListArray = (CPtrList **)PC_Scratch;

    while (i--)
    {
        if (*ppPtrListArray)
        {
            pNode = (*ppPtrListArray)->GetHeadPtr();
            // original bug: this only moves past a list that isn't NULL, so outside the map (a NULL first list, see
            // ConstructPtrList) the repeat sector's lists aren't reached
            ppPtrListArray++;

            while (pNode)
            {
                CEntity *pEntity = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    if (pEntity->IsInCurrentArea() && pEntity->IsVisible())
                    {
                        *gpEntityList = pEntity;
                        gpEntityList++;
                    }
                }
            }
        }
    }
}

// Lists the current area's entities in the frustum into pEntityList and returns how many: with a matrix all of them,
// for the camera's own (pMatrix NULL) only the visible ones.
int32 CRenderer::GetObjectsInFrustum(CEntity **pEntityList, float farPlane, RwMatrix *pMatrix)
{
    const RwV2d *pVw = &TheCamera.m_pRwCamera->viewWindow;
    RwV3d frustumPoints[13] = {
        {0.0f, 0.0f, 0.0f},
        {-pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
        {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
    };
    RwV2d frustumTri[4];

    CWorld::AdvanceCurrentScanCode();

    RwMatrix *pMatrix2 = pMatrix;
    if (pMatrix == NULL)
    {
        RwFrame *pFrame = RwCameraGetFrame(TheCamera.m_pRwCamera);
        pMatrix2 = RwFrameGetMatrix(pFrame);
    }

    ms_vecCameraPosition = TheCamera.GetPosition();
    ms_fFarClipPlane = 300.0f;

    // as in RequestObjectsInFrustum: a camera looking up takes the far plane's other two corners
    if (RwMatrixGetAt(pMatrix2)->z > 0.0f)
    {
        frustumPoints[1] = frustumPoints[4];
        frustumPoints[2] = frustumPoints[3];
    }

    RwV3dTransformPoints(frustumPoints, frustumPoints, 13, pMatrix2);

    frustumTri[0].x = frustumPoints[0].x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[0].y = frustumPoints[0].y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[1].x = frustumPoints[1].x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[1].y = frustumPoints[1].y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[2].x = frustumPoints[2].x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;
    frustumTri[2].y = frustumPoints[2].y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET;

    gpEntityList = pEntityList;

    if (pMatrix)
        CWorldScan::ScanWorld(frustumTri, 3, ScanSectorList_ListModels);
    else
        CWorldScan::ScanWorld(frustumTri, 3, ScanSectorList_ListModelsVisible);

    return gpEntityList - pEntityList;
}

bool CRenderer::ShouldModelBeStreamed(CEntity *pEntity, const CVector &posn, float farPlane)
{
    if (!pEntity->IsInCurrentArea())
        return false;

    CAtomicModelInfo *pModelInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    CTimeInfo *pTimeInfo = pModelInfo->GetTimeInfo();
    if (pTimeInfo && CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()) != true)
        return false;

    CVector distV = pEntity->GetPosition();
    float dist;

    distV -= posn;
    dist = distV.Magnitude();
    if (dist > pEntity->GetBoundRadius() + farPlane)
        return false;
    return pModelInfo->GetLodDistance() > dist;
}

EntityInfo *CRenderer::GetLodRenderListBase()
{
    // in ints: 96 and 32768 bytes on both builds (arm64's EntityInfo is twice armv7's)
    return (EntityInfo *)&PC_Scratch[24];
}

EntityInfo *CRenderer::GetLodDontRenderListBase()
{
    return (EntityInfo *)&PC_Scratch[8192];
}

void CRenderer::ResetLodRenderLists()
{
    ms_pLodRenderList = GetLodRenderListBase();
    ms_pLodDontRenderList = GetLodDontRenderListBase();
}

void CRenderer::AddToLodRenderList(CEntity *pEntity, float dist)
{
    ms_pLodRenderList->pEntity = pEntity;
    ms_pLodRenderList->dist = dist;
    ms_pLodRenderList++;
}

void CRenderer::AddToLodDontRenderList(CEntity *pEntity, float dist)
{
    ms_pLodDontRenderList->pEntity = pEntity;
    ms_pLodDontRenderList->dist = dist;
    ms_pLodDontRenderList++;
}

// The LOD render list holds the entities seen this frame whose LOD has several children (they're drawn all together
// or the LOD instead) and the big buildings with several children:
// 1. Invisible entries are dropped.
// 2. Repeated until nothing changes: an entry all of whose children rendered is dropped (they replace it); an entry
//    still fading in makes its LOD count its children again if that LOD was drawn as the super low LOD; an entry
//    whose model isn't loaded is dropped, keeps its LOD's children from rendering (so the LOD is drawn) and has its
//    model requested.
// 3. Entries some of whose children rendered are dropped.
// 4. The rest are drawn (faded when their model's alpha isn't full) and marked as drawn as the super low LOD.
void CRenderer::ProcessLodRenderLists()
{
    EntityInfo *pDoRenderList;
    CEntity *pEntity;
    CEntity *pLod;
    bool bAction;

    pDoRenderList = GetLodRenderListBase();
    while (pDoRenderList != ms_pLodRenderList)
    {
        pEntity = pDoRenderList->pEntity;
        if (pEntity)
        {
            if (!pEntity->m_nFlags.bIsVisible)
            {
                pEntity->ResetLodRenderedCounter();
                pDoRenderList->pEntity = NULL;
            }
        }
        pDoRenderList++;
    }

    do
    {
        bAction = false;
        pDoRenderList = GetLodRenderListBase();
        while (pDoRenderList != ms_pLodRenderList)
        {
            pEntity = pDoRenderList->pEntity;
            if (pEntity)
            {
                if (pEntity->GetNumLodChildren() > 0 &&
                    pEntity->GetNumLodChildrenRendered() == pEntity->GetNumLodChildren())
                {
                    pEntity->ResetLodRenderedCounter();
                    pDoRenderList->pEntity = NULL;
                    bAction = true;
                    pDoRenderList++;
                    continue;
                }

                pLod = pEntity->GetLod();
                if (pLod)
                {
                    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                    if (pModelInfo->GetAlpha() < 255 && pLod->CanLodChildRender() &&
                        pLod->m_nFlags.bDisplayedSuperLowLOD)
                        pLod->ResetLodRenderedCounter();
                    if (pEntity->GetRwObject() == NULL)
                    {
                        if (pLod->m_nFlags.bDisplayedSuperLowLOD)
                            pLod->SetLodChildCannotRender();
                        pDoRenderList->pEntity = NULL;
                        pEntity->ResetLodRenderedCounter();
                        CStreaming::RequestModel(pEntity->GetModelIndex(), 0);
                    }
                }
            }
            pDoRenderList++;
        }
    } while (bAction);

    pDoRenderList = GetLodRenderListBase();
    while (pDoRenderList != ms_pLodRenderList)
    {
        pEntity = pDoRenderList->pEntity;
        if (pEntity)
        {
            if (pEntity->GetNumLodChildrenRendered() > 0)
            {
                pEntity->m_nFlags.bDisplayedSuperLowLOD = false;
                pEntity->ResetLodRenderedCounter();
                pDoRenderList->pEntity = NULL;
            }
        }
        pDoRenderList++;
    }

    pDoRenderList = GetLodRenderListBase();
    while (pDoRenderList != ms_pLodRenderList)
    {
        pEntity = pDoRenderList->pEntity;
        if (pEntity)
        {
            if (!pEntity->CanLodChildRender() || pEntity->GetNumLodChildrenRendered() == 0)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                pEntity->m_nFlags.bDisplayedSuperLowLOD = true;
                if (pModelInfo->GetAlpha() < 255)
                    pEntity->m_nFlags.bDistanceFade = true;
                AddEntityToRenderList(pEntity, pDoRenderList->dist);
            }
            pEntity->ResetLodRenderedCounter();
        }
        pDoRenderList++;
    }
}
