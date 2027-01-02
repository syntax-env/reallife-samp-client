#include "VisibilityPlugins.h"
#include "handy.h"
#include "lights.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/Game.h"
#include "../Core/ModelIndices.h"
#include "../Core/World.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Core/Renderer.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIK.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RWMBR/SDK/gl2toes2/emuinternal.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../../RWMBR/SDK/src/plcore/bavector.h"
#include "../../RWMBR/SDK/world/bamateri.h"
#include "../../RWMBR/SDK/world/pipe/p2/mbr/openglpipe.h"
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif

// the sorted lists' sizes and the distance of their tail entry; names ours, not the original's (unconfirmed)
#define NUM_ALPHA_LIST_ENTRIES 20
#define NUM_ALPHA_BOAT_LIST_ENTRIES 20
#define NUM_ALPHA_ENTITY_LIST_ENTRIES 200
#define NUM_ALPHA_UNDERWATER_LIST_ENTRIES 100
#define NUM_ALPHA_DRAW_LAST_LIST_ENTRIES 50
#define NUM_WEAPON_PEDS_LIST_ENTRIES 100
#define ALPHA_LIST_TAIL_DIST 100000000.0f

#define SQR(x) ((x) * (x))

#define rwID_VISIBILITYATOMIC 0x0253F200
#define rwID_VISIBILITYCLUMP 0x0253F201
#define rwID_VISIBILITYFRAME 0x0253F202

typedef RwBool (*ClumpVisibilityCallback)(RpClump *);

// The plugins aren't structs: the DWARF has no plugin type, only the pointer types these casts retain (int16, uint16,
// u_native, ClumpVisibilityCallback, int32, in that order). The clump's alpha is at +4 on both architectures, inside
// the callback pointer on arm64 (the original's code; its registered size is 2 * plugInSize).
#define ATOMICPLGMODELID(atom) (*RWPLUGINOFFSET(int16, atom, ms_atomicPluginOffset))
#define ATOMICPLGFLAGS(atom) (RWPLUGINOFFSET(uint16, atom, ms_atomicPluginOffset)[1])
#define FRAMEPLGHIERARCHYID(frame) (*RWPLUGINOFFSET(u_native, frame, ms_framePluginOffset))
#define CLUMPPLGVISIBILITYCB(clump) (*RWPLUGINOFFSET(ClumpVisibilityCallback, clump, ms_clumpPluginOffset))
#define CLUMPPLGALPHA(clump) (RWPLUGINOFFSET(int32, clump, ms_clumpPluginOffset)[1])

RwInt32 CVisibilityPlugins::ms_atomicPluginOffset = -1;
RwInt32 CVisibilityPlugins::ms_framePluginOffset = -1;
RwInt32 CVisibilityPlugins::ms_clumpPluginOffset = -1;
RpAtomicCallBackRender CVisibilityPlugins::ms_defaultRenderer;
RwCamera *CVisibilityPlugins::ms_pCamera;
RwV3d *CVisibilityPlugins::ms_pCameraPosn;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaList;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaBoatAtomicList;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaEntityList;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaUnderwaterEntityList;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaReallyDrawLastList;
float CVisibilityPlugins::ms_vehicleLod0RenderMultiPassDist;
float CVisibilityPlugins::ms_vehicleLod0Dist;
float CVisibilityPlugins::ms_vehicleLod1Dist;
float CVisibilityPlugins::ms_bigVehicleLod0Dist;
float CVisibilityPlugins::ms_pedLodDist;
float CVisibilityPlugins::ms_pedFadeDist;
float CVisibilityPlugins::ms_cullCompsDist;
float CVisibilityPlugins::ms_cullBigCompsDist;
CLinkList<CPed *> CVisibilityPlugins::ms_weaponPedsForPC;

float gVehicleDistanceFromCamera;
bool preAlloc;
static float gAngleWithHorizontal;

inline float GetPedDistMult()
{
    return MobileSettings::Get(MS_Visuals) == 0 ? 0.75f : 1.0f;
}

inline void CVisibilityPlugins::RenderVehicleCB_ControlRenderMultiPassLOD(RpAtomic *pAtomic,
                                                                          float vehicleDistanceFromCamera)
{
    if (vehicleDistanceFromCamera < ms_vehicleLod0RenderMultiPassDist)
        ClearAtomicFlag(pAtomic, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD);
    else
        SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD);
}

void *CVisibilityPlugins::AtomicConstructor(void *atom, RwInt32 offset, RwInt32 size)
{
    ATOMICPLGMODELID(atom) = -1;
    ATOMICPLGFLAGS(atom) = 0;
    return atom;
}

void *CVisibilityPlugins::AtomicCopyConstructor(void *pDestAtom, const void *pSrcAtom, RwInt32 offset, RwInt32 size)
{
    ATOMICPLGMODELID(pDestAtom) = ATOMICPLGMODELID(pSrcAtom);
    ATOMICPLGFLAGS(pDestAtom) = ATOMICPLGFLAGS(pSrcAtom);
    return pDestAtom;
}

void *CVisibilityPlugins::AtomicDestructor(void *atom, RwInt32 offset, RwInt32 size)
{
    return atom;
}

void *CVisibilityPlugins::FrameConstructor(void *pFrame, RwInt32 offset, RwInt32 size)
{
    FRAMEPLGHIERARCHYID(pFrame) = 0;
    return pFrame;
}

void *CVisibilityPlugins::FrameCopyConstructor(void *pDestFrame, const void *pSrcFrame, RwInt32 offset, RwInt32 size)
{
    FRAMEPLGHIERARCHYID(pDestFrame) = FRAMEPLGHIERARCHYID(pSrcFrame);
    return pDestFrame;
}

void *CVisibilityPlugins::FrameDestructor(void *pFrame, RwInt32 offset, RwInt32 size)
{
    return pFrame;
}

void *CVisibilityPlugins::ClumpConstructor(void *pClump, RwInt32 offset, RwInt32 size)
{
    CLUMPPLGVISIBILITYCB(pClump) = DefaultVisibilityCB;
    CLUMPPLGALPHA(pClump) = 255;
    return pClump;
}

void *CVisibilityPlugins::ClumpCopyConstructor(void *pDestClump, const void *pSrcClump, RwInt32 offset, RwInt32 size)
{
    CLUMPPLGVISIBILITYCB(pDestClump) = CLUMPPLGVISIBILITYCB(pSrcClump);
    return pDestClump;
}

void *CVisibilityPlugins::ClumpDestructor(void *pClump, RwInt32 offset, RwInt32 size)
{
    return pClump;
}

RwBool CVisibilityPlugins::PluginAttach()
{
    int plugInSize = sizeof(void *);  // DWARF: const 4 (armv7), 8 (arm64)

    ms_atomicPluginOffset = RpAtomicRegisterPlugin(plugInSize, rwID_VISIBILITYATOMIC, AtomicConstructor,
                                                   AtomicDestructor, AtomicCopyConstructor);

    ms_framePluginOffset = RwFrameRegisterPlugin(plugInSize, rwID_VISIBILITYFRAME, FrameConstructor, FrameDestructor,
                                                 FrameCopyConstructor);

    ms_clumpPluginOffset = RpClumpRegisterPlugin(plugInSize * 2, rwID_VISIBILITYCLUMP, ClumpConstructor,
                                                 ClumpDestructor, ClumpCopyConstructor);

    return ms_atomicPluginOffset != -1 && ms_clumpPluginOffset != -1;
}

void CVisibilityPlugins::Initialise()
{
    m_alphaList.Init(NUM_ALPHA_LIST_ENTRIES);
    m_alphaList.GetFirst()->item.dist = 0.0f;
    m_alphaList.GetLast()->item.dist = ALPHA_LIST_TAIL_DIST;

    m_alphaBoatAtomicList.Init(NUM_ALPHA_BOAT_LIST_ENTRIES);
    m_alphaBoatAtomicList.GetFirst()->item.dist = 0.0f;
    m_alphaBoatAtomicList.GetLast()->item.dist = ALPHA_LIST_TAIL_DIST;

    m_alphaEntityList.Init(NUM_ALPHA_ENTITY_LIST_ENTRIES);
    m_alphaEntityList.GetFirst()->item.dist = 0.0f;
    m_alphaEntityList.GetLast()->item.dist = ALPHA_LIST_TAIL_DIST;

    m_alphaUnderwaterEntityList.Init(NUM_ALPHA_UNDERWATER_LIST_ENTRIES);
    m_alphaUnderwaterEntityList.GetFirst()->item.dist = 0.0f;
    m_alphaUnderwaterEntityList.GetLast()->item.dist = ALPHA_LIST_TAIL_DIST;

    m_alphaReallyDrawLastList.Init(NUM_ALPHA_DRAW_LAST_LIST_ENTRIES);
    m_alphaReallyDrawLastList.GetFirst()->item.dist = 0.0f;
    m_alphaReallyDrawLastList.GetLast()->item.dist = ALPHA_LIST_TAIL_DIST;

    ms_weaponPedsForPC.Init(NUM_WEAPON_PEDS_LIST_ENTRIES);
}

void CVisibilityPlugins::Shutdown()
{
    m_alphaList.Shutdown();
    m_alphaBoatAtomicList.Shutdown();
    m_alphaEntityList.Shutdown();
    m_alphaUnderwaterEntityList.Shutdown();
    m_alphaReallyDrawLastList.Shutdown();
    ms_weaponPedsForPC.Shutdown();
}

void CVisibilityPlugins::RenderWeaponPedsForPC()
{
    CLink<CPed *> *pLink = ms_weaponPedsForPC.GetLast()->GetPrevious();
    int32 boneTag;
    CPed *pPed;
    RwMatrix *pNodeMatrix;
    RwFrame *pWeaponFrame;
    RwMatrix *pWeaponMatrix;
    RpHAnimHierarchy *pHierarchy;

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)20);

    for (; pLink != ms_weaponPedsForPC.GetFirst(); pLink = pLink->GetPrevious())
    {
        pPed = pLink->item;

        if (pPed == NULL || pPed->m_pWeaponClump == NULL)
            continue;

        pPed->SetupLighting();

        // the weapon is held in the right hand; a parachute is worn on the back
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE)
            boneTag = BONETAG_SPINE1;
        else
            boneTag = BONETAG_R_HAND;

        pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
        pNodeMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, boneTag)];

        RwFrame *pWeaponFrame = RpClumpGetFrame(pPed->m_pWeaponClump);
        RwMatrix *pWeaponMatrix = RwFrameGetMatrix(pWeaponFrame);

        *pWeaponMatrix = *pNodeMatrix;

        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE)
        {
            static RwV3d parachuteOffset = {0.1f, -0.15f, 0.0f};
            RwMatrixTranslate(pWeaponMatrix, &parachuteOffset, rwCOMBINEPRECONCAT);
            RwMatrixRotate(pWeaponMatrix, &CPedIK::YaxisIK, 90.0f, rwCOMBINEPRECONCAT);
        }

        pPed->SetGunFlashAlpha(false);
        RwFrameUpdateObjects(pWeaponFrame);
#ifdef SAMP_BUILD
        if (!SampHook_OnRenderWeapon(pPed, pPed->m_pWeaponClump, pWeaponMatrix))
#endif
        RpClumpRender(pPed->m_pWeaponClump);

        if (CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill())
                ->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL))
        {
            // the second pistol, in the left hand
            boneTag = BONETAG_L_HAND;
            *pWeaponMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, boneTag)];

            static RwV3d axis = {1.0f, 0.0f, 0.0f};
            RwMatrixRotate(pWeaponMatrix, &axis, 180.0f, rwCOMBINEPRECONCAT);

            static RwV3d trans = {0.04f, -0.05f, 0.0f};
            RwMatrixTranslate(pWeaponMatrix, &trans, rwCOMBINEPRECONCAT);

            pPed->SetGunFlashAlpha(true);
            RwFrameUpdateObjects(pWeaponFrame);
#ifdef SAMP_BUILD
            if (!SampHook_OnRenderWeapon(pPed, pPed->m_pWeaponClump, pWeaponMatrix))
#endif
            RpClumpRender(pPed->m_pWeaponClump);
        }

        pPed->ResetGunFlashAlpha();
    }
}

void CVisibilityPlugins::SetModelInfoIndex(RpAtomic *pAtomic, int32 index)
{
    ATOMICPLGMODELID(pAtomic) = index;
}

int32 CVisibilityPlugins::GetModelInfoIndex(RpAtomic *pAtomic)
{
    return ATOMICPLGMODELID(pAtomic);
}

CBaseModelInfo *CVisibilityPlugins::GetModelInfo(RpAtomic *pAtomic)
{
    int32 index = ATOMICPLGMODELID(pAtomic);
    if (index == -1)
        return NULL;

    return CModelInfo::GetModelInfo(index);
}

void CVisibilityPlugins::SetAtomicId(RpAtomic *pAtomic, int32 id)
{
    ATOMICPLGFLAGS(pAtomic) = id;
}

void CVisibilityPlugins::SetAtomicFlag(RpAtomic *pAtomic, uint16 flag)
{
    ATOMICPLGFLAGS(pAtomic) |= flag;
}

static RpAtomic *setClumpForAllAtomicsFlagCB(RpAtomic *pAtomic, void *data)
{
    CVisibilityPlugins::SetAtomicFlag(pAtomic, (u_native)data);
    return pAtomic;
}

void CVisibilityPlugins::SetClumpForAllAtomicsFlag(RpClump *pClump, int32 id)
{
    RpClumpForAllAtomics(pClump, setClumpForAllAtomicsFlagCB, (void *)id);
}

void CVisibilityPlugins::ClearAtomicFlag(RpAtomic *pAtomic, uint16 flag)
{
    ATOMICPLGFLAGS(pAtomic) &= ~flag;
}

static RpAtomic *clearClumpForAllAtomicsFlagCB(RpAtomic *pAtomic, void *data)
{
    CVisibilityPlugins::ClearAtomicFlag(pAtomic, (u_native)data);
    return pAtomic;
}

void CVisibilityPlugins::ClearClumpForAllAtomicsFlag(RpClump *pClump, int32 id)
{
    RpClumpForAllAtomics(pClump, clearClumpForAllAtomicsFlagCB, (void *)id);
}

int32 CVisibilityPlugins::GetAtomicId(RpAtomic *pAtomic)
{
    return ATOMICPLGFLAGS(pAtomic);
}

void CVisibilityPlugins::SetUserValue(RpAtomic *pAtomic, uint16 value)
{
    ATOMICPLGFLAGS(pAtomic) = value;
}

uint16 CVisibilityPlugins::GetUserValue(RpAtomic *pAtomic)
{
    return ATOMICPLGFLAGS(pAtomic);
}

void CVisibilityPlugins::SetupVehicleVariables(RpClump *pClump)
{
    if (RwObjectGetType(pClump) != rpCLUMP)
        return;

    RwFrame *pCarFrame = RpClumpGetFrame(pClump);
    RwV3d result;

    gVehicleDistanceFromCamera = GetDistanceSquaredFromCamera(pCarFrame);

    RwV3dSub(&result, ms_pCameraPosn, RwMatrixGetPos(RwFrameGetMatrix(pCarFrame)));

    gAngleWithHorizontal = CMaths::ATan2(result.z, CMaths::Sqrt(result.x * result.x + result.y * result.y));
}

RpMaterial *SetAlphaCB(RpMaterial *pMaterial, void *pData)
{
    RpMaterialGetColor(pMaterial)->alpha = (RwUInt8)(u_native)pData;
    return pMaterial;
}

RpAtomic *CVisibilityPlugins::RenderWheelAtomicCB(RpAtomic *pAtomic)
{
    CAtomicModelInfo *pModelInfo;

    AtomicDefaultRenderCallBack(pAtomic);
    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderObjNormalAtomic(RpAtomic *pAtomic)
{
    RwMatrix *pAtomMatrix = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));
    RwV3d result;
    float len;

    RwV3dSub(&result, RwMatrixGetPos(pAtomMatrix), ms_pCameraPosn);

    len = RwV3dLength(&result);

    // Line 820's columns put the dot product test first (LLVM swaps the two tests).
    float dotProduct = RwV3dDotProduct(&result, RwMatrixGetUp(pAtomMatrix));
    if (dotProduct < -0.3f * len && len > 8.0f)
        return pAtomic;

    AtomicDefaultRenderCallBack(pAtomic);
    return pAtomic;
}

void CVisibilityPlugins::RenderAtomicWithAlpha(RpAtomic *pAtomic, int32 alpha)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    emu_EnableAlphaModulate(alpha / 255.0f);

    AtomicDefaultRenderCallBack(pAtomic);

    emu_DisableAlphaModulate();
}

int32 CVisibilityPlugins::CalculateFadingAtomicAlpha(CBaseModelInfo *pModelInfo, CEntity *pEntity, float dist)
{
    float fadeDist = GetFadeDistMult() * 22.0f;
    float lodDist = CMaths::Min(pModelInfo->GetLodDistance(),
                                CRenderer::ms_fFarClipPlane + pModelInfo->GetColModel().GetBoundRadius());

    float ratio;
    if (!pEntity->GetLod())
    {
        float lodDistUnscaled = CMaths::Min(pModelInfo->GetLodDistanceUnscaled(), lodDist);
        if (lodDistUnscaled > 150.0f)
            fadeDist = lodDistUnscaled / 15.0f + 10.0f;

        if (pEntity->m_nFlags.bIsBIGBuilding)
            lodDist *= CRenderer::GetLowLodDistanceScale();
    }

    ratio = (lodDist + GetFadeDistMult() * 22.0f - dist) / fadeDist * 0.8f;
    ratio = MIN(ratio, 1.0f);

    return ratio * pModelInfo->GetAlpha();
}

void CVisibilityPlugins::SetupRenderFadingAtomic(CBaseModelInfo *pModelInfo, int32 alpha)
{
    uint32 newAlphaTest;
    int32 alphaValue;

    if (pModelInfo->GetDrawAdditive())
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
}

void CVisibilityPlugins::ResetRenderFadingAtomic(CBaseModelInfo *pModelInfo)
{
    if (pModelInfo->GetDrawAdditive())
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

void CVisibilityPlugins::RenderFadingAtomic(CBaseModelInfo *pModelInfo, RpAtomic *pAtomic, int32 alpha)
{
    SetupRenderFadingAtomic(pModelInfo, alpha);
    RenderAtomicWithAlpha(pAtomic, alpha);
    ResetRenderFadingAtomic(pModelInfo);
}

RpAtomic *CVisibilityPlugins::RenderAtomicWithAlphaCB(RpAtomic *pAtomic, void *pAlpha)
{
    if (RpAtomicGetFlags(pAtomic) & rpATOMICRENDER)
        RenderAtomicWithAlpha(pAtomic, *(int32 *)pAlpha);

    return pAtomic;
}

void CVisibilityPlugins::RenderFadingClump(CBaseModelInfo *pModelInfo, RpClump *pClump, int32 alpha)
{
    SetupRenderFadingAtomic(pModelInfo, alpha);
    RpClumpForAllAtomics(pClump, RenderAtomicWithAlphaCB, &alpha);
    ResetRenderFadingAtomic(pModelInfo);
}

RpAtomic *CVisibilityPlugins::RenderVehicleReallyLowDetailCB(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera >= ms_vehicleLod0Dist)
    {
        SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD);

        RpClump *pClump = RpAtomicGetClump(pAtomic);
        uint32 alpha = GetClumpAlpha(pClump);

        if (alpha == 255)
            AtomicDefaultRenderCallBack(pAtomic);
        else
            RenderAtomicWithAlpha(pAtomic, alpha);
    }

    return pAtomic;
}

float CVisibilityPlugins::GetDotProductWithCameraVector(RwMatrix *pMatrix, RwMatrix *pCarMatrix, uint32 atomicId)
{
    RwV3d result;
    float dotProduct;
    float dotProduct2;

    RwV3dSub(&result, RwMatrixGetPos(pMatrix), ms_pCameraPosn);

    if (atomicId & (VEHICLE_ATOMIC_FRONT | VEHICLE_ATOMIC_REAR))
        dotProduct = RwV3dDotProduct(&result, RwMatrixGetUp(pCarMatrix));
    else if (atomicId & (VEHICLE_ATOMIC_LEFT | VEHICLE_ATOMIC_RIGHT))
        dotProduct = RwV3dDotProduct(&result, RwMatrixGetRight(pCarMatrix));
    else
        dotProduct = 0.0f;

    if (atomicId & (VEHICLE_ATOMIC_REAR | VEHICLE_ATOMIC_LEFT))
        dotProduct = -dotProduct;

    const float tailgatMul = 2.5f;
    const float doorsMul = 0.25f;
    if (atomicId & VEHICLE_ATOMIC_TOP)
    {
        if (atomicId & (VEHICLE_ATOMIC_REARDOOR | VEHICLE_ATOMIC_FRONTDOOR))
            dotProduct += doorsMul * RwV3dDotProduct(&result, RwMatrixGetAt(pCarMatrix));
        else
            dotProduct += tailgatMul * RwV3dDotProduct(&result, RwMatrixGetAt(pCarMatrix));
    }

    if (atomicId & (VEHICLE_ATOMIC_REARDOOR | VEHICLE_ATOMIC_FRONTDOOR))
    {
        if (atomicId & VEHICLE_ATOMIC_REARDOOR)
            dotProduct2 = -RwV3dDotProduct(&result, RwMatrixGetUp(pCarMatrix));
        else if (atomicId & VEHICLE_ATOMIC_FRONTDOOR)
            dotProduct2 = RwV3dDotProduct(&result, RwMatrixGetUp(pCarMatrix));

        if (dotProduct < 0.0f && dotProduct2 < 0.0f)
            dotProduct += dotProduct2;

        if (dotProduct > 0.0f && dotProduct2 > 0.0f)
            dotProduct += dotProduct2;
    }

    return dotProduct;
}

RpAtomic *CVisibilityPlugins::RenderVehicleHiDetailCB(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        RwFrame *pCarFrame = RpClumpGetFrame(RpAtomicGetClump(pAtomic));
        int32 atomicId = GetAtomicId(pAtomic);

        if (gVehicleDistanceFromCamera > ms_cullCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) &&
            gAngleWithHorizontal < 0.2f)
        {
            RwMatrix *pMatrix = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));
            float dotProduct = GetDotProductWithCameraVector(pMatrix, RwFrameGetLTM(pCarFrame), atomicId);

            if (dotProduct > 0.0f &&
                ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f))
                return pAtomic;
        }

        AtomicDefaultRenderCallBack(pAtomic);
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderVehicleHiDetailAlphaCB(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        RpClump *pClump = RpAtomicGetClump(pAtomic);
        RwFrame *pCarFrame = RpClumpGetFrame(pClump);
        RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

        RwMatrix *pMatrix = RwFrameGetLTM(pFrame);
        int32 atomicId = GetAtomicId(pAtomic);
        float dotProduct = GetDotProductWithCameraVector(pMatrix, RwFrameGetLTM(pCarFrame), atomicId);

        if (gVehicleDistanceFromCamera > ms_cullCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) &&
            gAngleWithHorizontal < 0.2f && dotProduct > 0.0f)
        {
            if ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f)
                return pAtomic;
        }

        if (atomicId & VEHICLE_ATOMIC_ALPHA)
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera - 0.0001f))
                AtomicDefaultRenderCallBack(pAtomic);
        }
        else
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct))
                AtomicDefaultRenderCallBack(pAtomic);
        }
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderHeliRotorAlphaCB(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        RpClump *pClump = RpAtomicGetClump(pAtomic);
        RwFrame *pCarFrame = RpClumpGetFrame(pClump);
        RwV3d result;
        float dotProduct;
        RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

        RwMatrix *pMatrix = RwFrameGetLTM(pFrame);
        RwMatrix *pCarMatrix = RwFrameGetLTM(pCarFrame);

        RwV3dSub(&result, RwMatrixGetPos(pMatrix), ms_pCameraPosn);
        dotProduct = RwV3dDotProduct(&result, RwMatrixGetAt(pCarMatrix));

        if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct * 20.0f))
            AtomicDefaultRenderCallBack(pAtomic);
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderHeliTailRotorAlphaCB(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        RpClump *pClump = RpAtomicGetClump(pAtomic);
        RwFrame *pCarFrame = RpClumpGetFrame(pClump);
        RwV3d result;
        float dotProduct;
        RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

        RwMatrix *pMatrix = RwFrameGetLTM(pFrame);
        RwMatrix *pCarMatrix = RwFrameGetLTM(pCarFrame);

        RwV3dSub(&result, RwMatrixGetPos(pMatrix), ms_pCameraPosn);
        dotProduct = -RwV3dDotProduct(&result, RwMatrixGetRight(pCarMatrix)) -
                     RwV3dDotProduct(&result, RwMatrixGetUp(pCarMatrix));

        if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct))
            AtomicDefaultRenderCallBack(pAtomic);
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderTrainHiDetailCB(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        RwFrame *pCarFrame = RpClumpGetFrame(RpAtomicGetClump(pAtomic));
        int32 atomicId = GetAtomicId(pAtomic);

        if (gVehicleDistanceFromCamera > ms_cullCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) &&
            gAngleWithHorizontal < 0.2f)
        {
            RwMatrix *pMatrix = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));
            float dotProduct = GetDotProductWithCameraVector(pMatrix, RwFrameGetLTM(pCarFrame), atomicId);

            if (dotProduct > 0.0f &&
                ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f))
                return pAtomic;
        }

        AtomicDefaultRenderCallBack(pAtomic);
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderTrainHiDetailAlphaCB(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        RpClump *pClump = RpAtomicGetClump(pAtomic);
        RwFrame *pCarFrame = RpClumpGetFrame(pClump);
        RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

        RwMatrix *pMatrix = RwFrameGetLTM(pFrame);
        int32 atomicId = GetAtomicId(pAtomic);
        float dotProduct = GetDotProductWithCameraVector(pMatrix, RwFrameGetLTM(pCarFrame), atomicId);

        if (gVehicleDistanceFromCamera > ms_cullCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) &&
            gAngleWithHorizontal < 0.2f && dotProduct > 0.0f)
        {
            if ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f)
                return pAtomic;
        }

        if (atomicId & VEHICLE_ATOMIC_ALPHA)
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera))
                AtomicDefaultRenderCallBack(pAtomic);
        }
        else
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct))
                AtomicDefaultRenderCallBack(pAtomic);
        }
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderVehicleReallyLowDetailCB_BigVehicle(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera >= ms_bigVehicleLod0Dist)
        AtomicDefaultRenderCallBack(pAtomic);

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderVehicleHiDetailCB_BigVehicle(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        RpClump *pClump = RpAtomicGetClump(pAtomic);
        RwFrame *pCarFrame = RpClumpGetFrame(pClump);

        if (gVehicleDistanceFromCamera > ms_cullBigCompsDist && !(GetAtomicId(pAtomic) & VEHICLE_ATOMIC_DONTCULL) &&
            gAngleWithHorizontal < 0.2f)
        {
            RwMatrix *pMatrix = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));

            if (GetDotProductWithCameraVector(pMatrix, RwFrameGetLTM(pCarFrame), GetAtomicId(pAtomic)) > 0.0f)
                return pAtomic;
        }

        AtomicDefaultRenderCallBack(pAtomic);
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_BigVehicle(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        RpClump *pClump = RpAtomicGetClump(pAtomic);
        RwFrame *pCarFrame = RpClumpGetFrame(pClump);
        RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

        RwMatrix *pMatrix = RwFrameGetLTM(pFrame);
        int32 atomicId = GetAtomicId(pAtomic);
        float dotProduct = GetDotProductWithCameraVector(pMatrix, RwFrameGetLTM(pCarFrame), atomicId);

        if (gVehicleDistanceFromCamera > ms_cullBigCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) &&
            gAngleWithHorizontal < 0.2f && dotProduct > 0.0f)
        {
            if ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f)
                return pAtomic;
        }

        if (atomicId & VEHICLE_ATOMIC_ALPHA)
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera - 0.0001f))
                AtomicDefaultRenderCallBack(pAtomic);
        }
        else
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct))
                AtomicDefaultRenderCallBack(pAtomic);
        }
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderVehicleLoDetailCB_Boat(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera >= ms_vehicleLod0Dist)
    {
        SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD);

        RpClump *pClump = RpAtomicGetClump(pAtomic);
        RwFrame *pCarFrame = RpClumpGetFrame(pClump);

        uint32 alpha = GetClumpAlpha(pClump);

        if (alpha == 255)
            AtomicDefaultRenderCallBack(pAtomic);
        else
            RenderAtomicWithAlpha(pAtomic, alpha);
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderVehicleHiDetailCB_Boat(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        AtomicDefaultRenderCallBack(pAtomic);
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_Boat(RpAtomic *pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        int32 atomicId = GetAtomicId(pAtomic);
        if (atomicId & VEHICLE_ATOMIC_ALPHA)
        {
            if (!InsertAtomicIntoBoatSortedList(pAtomic, gVehicleDistanceFromCamera))
                AtomicDefaultRenderCallBack(pAtomic);
        }
        else
        {
            AtomicDefaultRenderCallBack(pAtomic);
        }
    }

    return pAtomic;
}

RpMaterial *SetTextureCB(RpMaterial *pMaterial, void *pData)
{
    RpMaterialSetTexture(pMaterial, (RwTexture *)pData);
    return pMaterial;
}

RpAtomic *CVisibilityPlugins::RenderPlayerCB(RpAtomic *pAtomic)
{
    RwTexture *pTexture = CWorld::Players[0].m_pSkinTexture;
    if (pTexture)
        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), SetTextureCB, pTexture);

    AtomicDefaultRenderCallBack(pAtomic);
    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderPedCB(RpAtomic *pAtomic)
{
    RpClump *pClump = RpAtomicGetClump(pAtomic);
    float len = GetDistanceSquaredFromCamera(RpClumpGetFrame(pClump));

    if (len < ms_pedLodDist)
    {
        uint32 alpha = GetClumpAlpha(pClump);

        if (alpha == 255)
            AtomicDefaultRenderCallBack(pAtomic);
        else
            RenderAtomicWithAlpha(pAtomic, alpha);
    }

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderFadingClumpCB(RpAtomic *pAtomic)
{
    RpClump *pClump = RpAtomicGetClump(pAtomic);
    uint32 alpha = GetClumpAlpha(pClump);

    if (alpha == 255)
        AtomicDefaultRenderCallBack(pAtomic);
    else
        RenderAtomicWithAlpha(pAtomic, alpha);

    return pAtomic;
}

RpAtomic *CVisibilityPlugins::RenderWeaponCB(RpAtomic *pAtomic)
{
    RpClump *pClump = RpAtomicGetClump(pAtomic);
    CClumpModelInfo *pModelInfo = GetClumpModelInfo(pClump);
    float len = GetDistanceSquaredFromCamera(RpClumpGetFrame(pClump));
    float lodDist = pModelInfo->GetLodDistance();

    if (len < lodDist * lodDist)
        AtomicDefaultRenderCallBack(pAtomic);

    return pAtomic;
}

void CVisibilityPlugins::SetAtomicRenderCallback(RpAtomic *pAtomic, RpAtomicCallBackRender renderCB)
{
    if (renderCB == NULL)
        renderCB = AtomicDefaultRenderCallBack;

    RpAtomicSetRenderCallBack(pAtomic, renderCB);
}

void CVisibilityPlugins::SetRenderWareCamera(RwCamera *pCamera)
{
    ms_pCamera = pCamera;
    ms_pCameraPosn = RwMatrixGetPos(RwFrameGetMatrix(RwCameraGetFrame(pCamera)));

    ms_cullCompsDist = SQR(TheCamera.LODDistMultiplier * 20.0f);
    ms_cullBigCompsDist = SQR(TheCamera.LODDistMultiplier * 50.0f);

    ms_vehicleLod0RenderMultiPassDist = 2.0f * SQR(TheCamera.GenerationDistMultiplier * 45.0f);
    ms_vehicleLod0Dist = 2.0f * SQR(TheCamera.GenerationDistMultiplier * 70.0f);
    ms_vehicleLod1Dist = 2.0f * SQR(TheCamera.GenerationDistMultiplier * 150.0f);
    ms_bigVehicleLod0Dist = 2.0f * SQR(TheCamera.GenerationDistMultiplier * 150.0f);

    ms_pedLodDist = 2.0f * SQR(TheCamera.LODDistMultiplier * (60.0f * GetPedDistMult()));
    ms_pedFadeDist = 2.0f * SQR(TheCamera.LODDistMultiplier * (70.0f * GetPedDistMult()));
}

RwBool CVisibilityPlugins::IsAtomicVisible(RpAtomic *pAtomic)
{
    RwSphere sphere = *RpAtomicGetBoundingSphere(pAtomic);
    RwV3dTransformPoints(&sphere.center, &sphere.center, 1, RwFrameGetMatrix(RpAtomicGetFrame(pAtomic)));
    return RwCameraFrustumTestSphere(ms_pCamera, &sphere) != rwSPHEREOUTSIDE;
}

void CVisibilityPlugins::SetFrameHierarchyId(RwFrame *pFrame, u_native value)
{
    FRAMEPLGHIERARCHYID(pFrame) = value;
}

u_native CVisibilityPlugins::GetFrameHierarchyId(RwFrame *pFrame)
{
    return FRAMEPLGHIERARCHYID(pFrame);
}

RwBool CVisibilityPlugins::DefaultVisibilityCB(RpClump *pClump)
{
    return TRUE;
}

RwBool CVisibilityPlugins::FrustumSphereCB(RpClump *pClump)
{
    // The original's sphere is 16-aligned on the stack (the copy stores with :128 after realigning sp): the four
    // scalar copies are SLP-vectorised into a <4 x float> store, and InstCombine raises the alloca to the vector's
    // 16-byte preferred alignment. The radius comes first: GetColModel's surviving copy is on the line before
    // GetBoundOffset's (1575, 1576), GetBoundRadius leaves no code (its load joins the vector load), and the vector
    // store and load take the x copy's '=' and `.x` columns (1576:18, 1576:61), which the parentheses give
    RwSphere sphere;
    RwFrame *pFrame = RpClumpGetFrame(pClump);
    CClumpModelInfo *pModel = (CClumpModelInfo *)GetFrameHierarchyId(pFrame);

    sphere.radius = pModel->GetColModel().GetBoundRadius();
    sphere.center.x = (pModel->GetColModel().GetBoundOffset()).x;
    sphere.center.y = (pModel->GetColModel().GetBoundOffset()).y;
    sphere.center.z = (pModel->GetColModel().GetBoundOffset()).z;

    RwV3dTransformPoints(&sphere.center, &sphere.center, 1, RwFrameGetLTM(pFrame));

    return (RwCameraFrustumTestSphere(ms_pCamera, &sphere) != rwSPHEREOUTSIDE);
}

RwBool CVisibilityPlugins::VehicleVisibilityCB(RpClump *pClump)
{
    RwFrame *pFrame = RpClumpGetFrame(pClump);

    float len = GetDistanceSquaredFromCamera(pFrame);
    if (len > ms_vehicleLod1Dist)
        return FALSE;

    return FrustumSphereCB(pClump);
}

RwBool CVisibilityPlugins::VehicleVisibilityCB_BigVehicle(RpClump *pClump)
{
    RwFrame *pFrame = RpClumpGetFrame(pClump);

    return FrustumSphereCB(pClump);
}

void CVisibilityPlugins::SetClumpModelInfo(RpClump *pClump, CClumpModelInfo *pModelInfo)
{
    RwFrame *pFrame = RpClumpGetFrame(pClump);

    SetFrameHierarchyId(pFrame, (u_native)pModelInfo);

    if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        if (((CVehicleModelInfo *)pModelInfo)->GetVehicleClass() == VEHICLE_TYPE_TRAIN ||
            ((CVehicleModelInfo *)pModelInfo)->GetVehicleClass() == VEHICLE_TYPE_FAKE_PLANE)
            CLUMPPLGVISIBILITYCB(pClump) = VehicleVisibilityCB_BigVehicle;
        else
            CLUMPPLGVISIBILITYCB(pClump) = VehicleVisibilityCB;
    }
}

CClumpModelInfo *CVisibilityPlugins::GetClumpModelInfo(RpClump *pClump)
{
    RwFrame *pFrame = RpClumpGetFrame(pClump);

    return (CClumpModelInfo *)GetFrameHierarchyId(pFrame);
}

RwBool CVisibilityPlugins::IsClumpVisible(RpClump *pClump)
{
    return CLUMPPLGVISIBILITYCB(pClump)(pClump);
}

void CVisibilityPlugins::SetClumpAlpha(RpClump *pClump, int32 alpha)
{
    CLUMPPLGALPHA(pClump) = alpha;
}

int32 CVisibilityPlugins::GetClumpAlpha(RpClump *pClump)
{
    return CLUMPPLGALPHA(pClump);
}

void CVisibilityPlugins::InitAlphaAtomicList()
{
    m_alphaList.Clear();
}

void CVisibilityPlugins::InitAlphaEntityList()
{
    m_alphaEntityList.Clear();
    m_alphaBoatAtomicList.Clear();
    m_alphaUnderwaterEntityList.Clear();
    m_alphaReallyDrawLastList.Clear();
}

bool CVisibilityPlugins::InsertAtomicIntoSortedList(RpAtomic *pAtomic, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pAtomic;
    info.RenderFn = RenderAtomic;
    info.dist = dist;

    return m_alphaList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertAtomicIntoBoatSortedList(RpAtomic *pAtomic, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pAtomic;
    info.RenderFn = RenderAtomic;
    info.dist = dist;

    return m_alphaBoatAtomicList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertEntityIntoSortedList(CEntity *pEntity, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pEntity;
    info.RenderFn = RenderEntity;
    info.dist = dist;

    if (pEntity->GetModelIndex() == MI_GRASSHOUSE || pEntity->GetModelIndex() == MI_GASSTATION)
    {
        if (InsertEntityIntoReallyDrawLastList(pEntity, dist))
            return true;
    }

    if (pEntity->m_nFlags.bUnderwater)
        return m_alphaUnderwaterEntityList.InsertSorted(info) != NULL;

    return m_alphaEntityList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertEntityIntoUnderwaterList(CEntity *pEntity, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pEntity;
    info.RenderFn = RenderEntity;
    info.dist = dist;

    return m_alphaUnderwaterEntityList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertObjectIntoSortedList(void *pObj, float dist, RenderFunction fn)
{
    AlphaObjectInfo info;
    info.pObj = pObj;
    info.RenderFn = fn;
    info.dist = dist;

    return m_alphaEntityList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertAtomicIntoReallyDrawLastList(RpAtomic *pAtomic, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pAtomic;
    info.RenderFn = RenderAtomic;
    info.dist = dist;

    return m_alphaReallyDrawLastList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertEntityIntoReallyDrawLastList(CEntity *pEntity, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pEntity;
    info.RenderFn = RenderEntity;
    info.dist = dist;

    return m_alphaReallyDrawLastList.InsertSorted(info) != NULL;
}

void CVisibilityPlugins::RenderAlphaAtomics()
{
    RenderOrderedList(m_alphaList);
}

void CVisibilityPlugins::RenderBoatAlphaAtomics()
{
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RenderOrderedList(m_alphaBoatAtomicList);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
}

void CVisibilityPlugins::RenderAtomic(void *pObj, float dist)
{
    AtomicDefaultRenderCallBack((RpAtomic *)pObj);
}

void CVisibilityPlugins::RenderEntity(void *pObj, float dist)
{
    CBaseModelInfo *pModelInfo;
    CEntity *pEntity = (CEntity *)pObj;

    if (!pEntity->GetRwObject())
        return;

    pModelInfo = CModelInfo::GetModelInfo(pEntity->m_nModelIndex);
    if (pModelInfo->GetDontWriteZBuffer())
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

    if (pEntity->m_nFlags.bDistanceFade)
    {
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);

        bool bResetColours;
        int32 alpha = CalculateFadingAtomicAlpha(pModelInfo, pEntity, dist);

        pEntity->m_nFlags.bImBeingRendered = true;

        if (!pEntity->m_nFlags.bBackfaceCulled)
            RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

        bResetColours = pEntity->SetupLighting();

        if (RwObjectGetType(pEntity->GetRwObject()) == rpATOMIC)
            RenderFadingAtomic(pModelInfo, (RpAtomic *)pEntity->GetRwObject(), alpha);
        else
            RenderFadingClump(pModelInfo, (RpClump *)pEntity->GetRwObject(), alpha);

        pEntity->RemoveLighting(bResetColours);

        pEntity->m_nFlags.bImBeingRendered = false;

        if (!pEntity->m_nFlags.bBackfaceCulled)
            RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
    }
    else
    {
        if (CGame::currArea == AREA_MAIN_MAP && !pModelInfo->GetDontWriteZBuffer())
            RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)100);
        else
            RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);

        CRenderer::RenderOneNonRoad(pEntity);
    }

    if (pModelInfo->GetDontWriteZBuffer())
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
}

void CVisibilityPlugins::RenderOrderedList(CLinkList<AlphaObjectInfo> &list)
{
    CLink<AlphaObjectInfo> *pLink;

    for (pLink = list.GetLast()->GetPrevious(); pLink != list.GetFirst(); pLink = pLink->GetPrevious())
        pLink->item.RenderFn(pLink->item.pObj, pLink->item.dist);
}

void CVisibilityPlugins::RenderFadingEntities()
{
    if (MobileSettings::Get(MS_Visuals) == 3)
    {
        _rpSkipBlendRender(true);
        _rpSkipNonblendRender(false);

        RenderOrderedList(m_alphaEntityList);

        _rpSkipBlendRender(false);
        _rpSkipNonblendRender(true);

        RenderOrderedList(m_alphaEntityList);

        _rpSkipNonblendRender(false);
    }
    else
    {
        RenderOrderedList(m_alphaEntityList);
    }

    RenderBoatAlphaAtomics();
}

void CVisibilityPlugins::RenderFadingUnderwaterEntities()
{
    RenderOrderedList(m_alphaUnderwaterEntityList);
}

void CVisibilityPlugins::RenderReallyDrawLastObjects()
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    SetAmbientColours();
    DeActivateDirectional();

    RenderOrderedList(m_alphaReallyDrawLastList);

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
}

float CVisibilityPlugins::GetDistanceSquaredFromCamera(RwFrame *pFrame)
{
    RwV3d *pAtomPosn = RwMatrixGetPos(RwFrameGetLTM(pFrame));
    RwV3d result;

    RwV3dSub(&result, pAtomPosn, ms_pCameraPosn);
    return RwV3dDotProduct(&result, &result);
}

float CVisibilityPlugins::GetDistanceSquaredFromCamera(RwV3d *pVec)
{
    RwV3d result;

    RwV3dSub(&result, pVec, ms_pCameraPosn);
    return RwV3dDotProduct(&result, &result);
}
