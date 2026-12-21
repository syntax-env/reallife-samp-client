#include "Object.h"
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif
#include "BreakObject.h"
#include "CutsceneObject.h"
#include "DummyObject.h"
#include "ObjectData.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColStore.h"
#include "../Control/pathfind.h"
#include "../Control/script.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Camera.h"
#include "../Core/Fire.h"
#include "../Core/TimeCycle.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/Shadows.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/player.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/train.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Weapons/explosion.h"
#include "../Core/PtrList.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/ropes.h"
#include "../Control/garages.h"
#include "../FrontEnd/Radar.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/specialfx.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/Floater.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterCreatures.h"
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define OBJECT_FULL_HEALTH 1000.0f
#define OBJECT_NO_ORIGINAL_ANGLE -1001.0f  // m_fOriginalAngle until a door's angle is stored
#define OBJECT_ORIGINAL_ANGLE_SET -1000.0f  // above this, it is
#define OBJECT_MISSILE_RANGE 120.0f  // ProcessSamSiteBehaviour: how near the target must be
#define OBJECT_MISSILE_INTERVAL_MS 4000  // and the time between missiles

uint16 CObject::nNoTempObjects;
int16 CObject::nBodyCastHealth = 1000;
float CObject::fDistToNearestTree = 999999.9f;
bool CObject::bArea51SamSiteDisabled;
bool CObject::bAircraftCarrierSamSiteDisabled = true;

CObject::CObject()
{
    m_pRelatedDummy = NULL;
    Init();

    ObjectCreatedBy = UNUSED_OBJECT;
}

CObject::CObject(int32 nModelIndex, bool CreateRWObject)
{
    m_pRelatedDummy = NULL;
    if (CreateRWObject == true)
        SetModelIndex(nModelIndex);
    else
        SetModelIndexNoCreate(nModelIndex);

    Init();
}

CObject::CObject(CDummyObject *pDummy)
{
    SetModelIndexNoCreate(pDummy->GetModelIndex());

    if (pDummy->m_pRwObject)
        AttachToRwObject(pDummy->GetRwObject(), true);
    else
        SetMatrix(pDummy->GetMatrix());

    pDummy->DetachFromRwObject();

    Init();

    SetIplIndex(pDummy->GetIplIndex());
    SetAreaCode(pDummy->GetAreaCode());
    m_nFlags.bRenderDamaged = pDummy->m_nFlags.bRenderDamaged;

    if (m_pRwObject)
    {
        RpAtomic *pAtomic;
        if (RwObjectGetType(m_pRwObject) == rpATOMIC)
            pAtomic = (RpAtomic *)m_pRwObject;
        else
            pAtomic = GetFirstAtomic((RpClump *)m_pRwObject);

        if (!CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
            m_nFlags.bLightObject = true;
    }
}

CObject::~CObject()
{
    if (m_nObjectFlags.ScriptBrainStatus != OBJECT_DOESNT_USE_SCRIPT_BRAIN)
    {
        if (StreamedScriptBrainToLoad > -1)
        {
            CStreaming::SetMissionDoesntRequireScript(
                CTheScripts::ScriptsForBrains.ScriptBrainArray[StreamedScriptBrainToLoad].StreamedScriptIndex);
            CTheScripts::RemoveFromWaitingForScriptBrainArray(this, StreamedScriptBrainToLoad);
        }

        m_nObjectFlags.ScriptBrainStatus = OBJECT_DOESNT_USE_SCRIPT_BRAIN;
        StreamedScriptBrainToLoad = -1;
    }

    if (m_nObjectFlags.bReferencedCollision)
    {
        CColModel &colModel = CModelInfo::GetColModel(m_nModelIndex);
        CColStore::RemoveRef(colModel.GetLevel());
    }

    CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(this));

    if (m_nParentModelIndex != -1)
        CModelInfo::GetModelInfo(m_nParentModelIndex)->RemoveRef();

    if (m_remapTxdName && m_pRemapTexture)
        RwTextureDestroy(m_pRemapTexture);

    if (ObjectCreatedBy == TEMP_OBJECT && nNoTempObjects != 0)
        nNoTempObjects--;

    RemoveFromControlCodeList();

    if (GetModelIndex() == MI_TRAINCROSSING1)
    {
        CVector posn = m_pRelatedDummy->GetPosition();
        ThePaths.SetLinksBridgeLights(posn.x - 12.0f, posn.x + 12.0f, posn.y - 12.0f, posn.y + 12.0f, false);
    }

    if (m_pFire)
        m_pFire->Extinguish();
}

void *CObject::operator new(size_t nSize)
{
    return CPools::GetObjectPool().New();
}

void *CObject::operator new(size_t nSize, int32 index)
{
    return CPools::GetObjectPool().New(index);
}

void CObject::operator delete(void *pVoid)
{
    CPools::GetObjectPool().Delete((CObject *)pVoid);
}

CObject *CObject::Create(int32 nModelIndex, bool CreateRWObject)
{
    CPools::GetObjectPool().SetCanDealWithNoMemory(true);
    CObject *pObject = new CObject(nModelIndex, false);
    CPools::GetObjectPool().SetCanDealWithNoMemory(false);

    if (pObject == NULL)
    {
        TryToFreeUpTempObjects(5);
        g_waterCreatureMan.TryToFreeUpWaterCreatures(5);
        pObject = new CObject(nModelIndex, false);
    }

    return pObject;
}

CObject *CObject::Create(CDummyObject *pDummy)
{
    CPools::GetObjectPool().SetCanDealWithNoMemory(true);
    CObject *pObject = new CObject(pDummy);
    CPools::GetObjectPool().SetCanDealWithNoMemory(false);

    if (pObject == NULL)
    {
        TryToFreeUpTempObjects(5);
        g_waterCreatureMan.TryToFreeUpWaterCreatures(5);
        pObject = new CObject(pDummy);
    }

    return pObject;
}

void CObject::Init()
{
    SetTypeObject();

    m_pObjectInfo = &CObjectData::ms_aObjectInfo[0];
    m_nCollisionDamageEffect = D_EFFECT_NONE;
    m_nStoredCollisionDamageEffect = D_EFFECT_NONE;

    ObjectCreatedBy = RANDOM_OBJECT;

    SetIsStatic(true);

    m_nObjectFlags.bIsPickUp = false;
    m_nObjectFlags.bNoPickUpEffects = false;
    m_nObjectFlags.bPickUpCostsMoney = false;
    m_nObjectFlags.bPickUpOutOfStock = false;
    m_nObjectFlags.bGlassShattered = false;
    m_nObjectFlags.bGlassBrokenAltogether = false;
    m_nObjectFlags.bHasExploded = false;
    m_nObjectFlags.bParentIsACar = false;
    m_nObjectFlags.bLampPostCollision = false;
    m_nObjectFlags.bCanBeTargettedByPlayer = false;
    m_nObjectFlags.bHasBeenShattered = false;
    m_nObjectFlags.bTrainNearby = false;
    m_nObjectFlags.bHasBeenPhotographed = false;
    m_nObjectFlags.bIsStealable = false;
    m_nObjectFlags.bWasDoorLocked = false;
    m_nObjectFlags.bDoorOpenedEnough = false;
    m_nObjectFlags.bReferencedCollision = false;
    m_nObjectFlags.bScaled = false;
    m_nObjectFlags.bWinchCanPickMeUp = true;
    m_nObjectFlags.bLandedOnMovingCol = false;
    m_nObjectFlags.ScriptBrainStatus = OBJECT_DOESNT_USE_SCRIPT_BRAIN;
    m_nObjectFlags.bFadeOut = false;
    m_nObjectFlags.bCalculateLighting = false;
    m_nObjectFlags.bEnableDisabledAttractors = false;
    m_nObjectFlags.bDoPreRenderButDontRender = false;

    if (m_nModelIndex != -1 && CModelInfo::GetModelInfo(m_nModelIndex)->HasColModel())
    {
        CObjectData::SetObjectData(m_nModelIndex, *this);

        CColModel &colModel = CModelInfo::GetColModel(m_nModelIndex);
        if (colModel.m_hasCollisionVolumes)
        {
            CColStore::AddRef(colModel.GetLevel());
            m_nObjectFlags.bReferencedCollision = true;
        }

        CAtomicModelInfo *pAtomicModel = CModelInfo::GetModelInfo(m_nModelIndex)->AsAtomicModelInfoPtr();
        if (pAtomicModel && pAtomicModel->GetIsAnyTree() && !m_nPhysicalFlags.bInfiniteMass)
        {
            m_vecCOM.z =
                (colModel.GetBoundBoxMax().z - colModel.GetBoundBoxMin().z) * 0.2f + colModel.GetBoundBoxMin().z;
        }
    }
    else
    {
        m_nObjectFlags.bReferencedCollision = false;
    }

    if (m_nPhysicalFlags.bDoorPhysics)
    {
        CCollisionData *pColData = GetColModel().GetCollisionData();
        if (pColData)
            pColData->m_nNoOfSpheres = 0;
    }

    m_fHealth = OBJECT_FULL_HEALTH;
    m_fOriginalAngle = OBJECT_NO_ORIGINAL_ANGLE;
    m_nEndOfLifeTime = 0;

    ObjectMessage = 0;
    ObjectMessageAmount = 0;
    m_colour1 = m_colour2 = 0;
    m_nParentModelIndex = -1;
    m_Garage = -1;
    LastDamagedWeaponType = -1;

    m_pFire = NULL;

    if (m_nModelIndex == MI_BUOY)
        m_nPhysicalFlags.bForceFullWaterCheck = true;

    if (m_nModelIndex != -1 && CModelInfo::GetModelInfo(m_nModelIndex)->GetModelType() == MI_TYPE_WEAPON)
        m_nFlags.bLightObject = true;

    if (m_nModelIndex == MI_TRAFFICLIGHTS_MIAMI || m_nModelIndex == MI_MLAMPPOST ||
        m_nModelIndex == MI_SINGLESTREETLIGHTS1 || m_nModelIndex == MI_SINGLESTREETLIGHTS2 ||
        m_nModelIndex == MI_SINGLESTREETLIGHTS3 || m_nModelIndex == MI_DOUBLESTREETLIGHTS ||
        m_nModelIndex == MI_TRAFFICLIGHTS_TWOVERTICAL || m_nModelIndex == MI_TRAFFICLIGHTS_VEGAS)
    {
        m_nObjectFlags.bLampPostCollision = true;
    }
    else if (m_nModelIndex != -1 && CModelInfo::GetModelInfo(m_nModelIndex)->AsAtomicModelInfoPtr() &&
             CModelInfo::GetModelInfo(m_nModelIndex)->AsAtomicModelInfoPtr()->GetIsAnyTree())
    {
        m_nObjectFlags.bLampPostCollision = true;
    }
    else
    {
        m_nObjectFlags.bLampPostCollision = false;
    }

    m_areaCode = AREA_EVERYWHERE;
    m_nObjectFlags.bCanBeTargettedByPlayer = false;
    // m_remapTxdName is line 451 (armv7's line table) and m_pRemapTexture 456: arm64 then stores both with one stp
    // before m_pControlListNode
    m_remapTxdName = NULL;
    SetNeverGoStatic(false);

    m_pRemapTexture = NULL;

    m_pControlListNode = NULL;
    if (GetModelIndex() == MI_SAMSITE || m_nModelIndex == MI_SAMSITE2 || m_nModelIndex == MI_TRAINCROSSING ||
        m_nModelIndex == MI_TRAINCROSSING1 || m_nModelIndex == MI_MAGNOCRANE || m_nModelIndex == MI_CRANETROLLEY ||
        m_nModelIndex == MI_QUARRYCRANE_ARM || CGarages::IsModelIndexADoor(m_nModelIndex) == true)
    {
        AddToControlCodeList();
    }

    m_burnTimer = 0;
    m_fScale = 1.0f;

    // day 8, night 4 (CColTriangle::CalculateLighting's nibbles, of 15) until GetLightingFromCollisionBelow
    m_storedCollisionLighting = 0x48;

    StreamedScriptBrainToLoad = -1;
}

void CObject::CreateRwObject()
{
    CEntity::CreateRwObject();
}

Bool8 CObject::CanBeDeleted()
{
    switch (ObjectCreatedBy)
    {
    case RANDOM_OBJECT:
        return true;
    case MISSION_OBJECT:
        return false;
    case TEMP_OBJECT:
        return true;
    case CUTSCENE_OBJECT:
        return false;
    case GAME_OBJECT:
        return false;
    case MISSION_BRAIN_OBJECT:
        return false;
    }

    return true;
}

void CObject::SetRelatedDummy(CDummyObject *pDummy)
{
    m_pRelatedDummy = pDummy;
    REGREF(pDummy, (CEntity **)&m_pRelatedDummy);
}

static TweakFloat BOMB_TAIL_FORCEMULT = -0.05f;
static TweakFloat BOMB_TAIL_DAMPMULT = 0.2f;
static TweakFloat OBJECT_AUTO_ATTACH_SPEED = 0.0001f;
static TweakFloat OBJECT_AUTO_ATTACH_ROTSPEED = 0.0001f;
static TweakFloat DOOR_MIN_OPEN_ANGLE = 0.5235988f;  // PI / 6

void CObject::ProcessControl()
{
    bool bIsAnimated = false;

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(m_nModelIndex);
    if (pModelInfo->GetRwModelType() == rpCLUMP && ((CClumpModelInfo *)pModelInfo)->GetIsAnimated() && GetRwObject())
        bIsAnimated = true;

    if (GetDamageImpulseMagnitude() > 0.0f && m_nObjectFlags.bLandedOnMovingCol && m_pAttachToEntity == NULL &&
        !IsMIMagnet(GetModelIndex()) && !m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics &&
        GetDamageEntity() &&
        (GetDamageEntity()->GetModelIndex() == MODEL_FORKLIFT || GetDamageEntity()->GetModelIndex() == MODEL_DUMPER) &&
        !CRopes::IsCarriedByRope(this))
    {
        if (m_nCollisionDamageEffect && GetDamageImpulseMagnitude() > 5.0f)
            ObjectDamage(GetDamageImpulseMagnitude(), &m_vecDamagePos, &m_vecDamageNormal, GetDamageEntity(),
                         WEAPONTYPE_RAMMEDBYCAR);

        if (m_vecDamageNormal.z > 0.3f)
        {
            CVehicle *pCar = (CVehicle *)GetDamageEntity();
            m_nNoOfStaticFrames = 0;
            CVector vecOffset = GetPosition() - pCar->GetPosition();
            CVector vecSpeed = pCar->GetSpeed(vecOffset) - m_vecMoveSpeed;
            if (vecSpeed.MagnitudeSqr() < OBJECT_AUTO_ATTACH_SPEED &&
                m_vecTurnSpeed.MagnitudeSqr() < OBJECT_AUTO_ATTACH_ROTSPEED)
            {
                AttachEntityToEntity(pCar, (CVector *)NULL, (RtQuat *)NULL);
                SetElasticity(0.2f);
            }
        }
    }

    m_nObjectFlags.bLandedOnMovingCol = false;

    // GetIsStuck first: the original's DWARF gives the flags load to the inlined GetIsStuck, and its line table puts
    // the first `&&` at column 20 (`if (!GetIsStuck() &&`)
    if (!GetIsStuck() && !GetIsStatic() && !m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics &&
        !m_nPhysicalFlags.bPoolBallPhysics)
    {
        m_vecAverageMoveSpeed = (m_vecAverageMoveSpeed + m_vecMoveSpeed) / 2.0f;
        m_vecAverageTurnSpeed = (m_vecAverageTurnSpeed + m_vecTurnSpeed) / 2.0f;
        if (m_vecAverageMoveSpeed.MagnitudeSqr() < CMaths::Sqr(0.003f * CTimer::GetTimeStep()) &&
            m_vecAverageTurnSpeed.MagnitudeSqr() < CMaths::Sqr(0.003f * CTimer::GetTimeStep()))
        {
            m_nNoOfStaticFrames++;
            if (m_nNoOfStaticFrames > 10 && !GetNeverGoStatic())
            {
                m_nNoOfStaticFrames = 10;

                if (!bIsAnimated)
                    SetIsStatic(true);

                m_vecMoveFriction = m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                m_vecTurnFriction = m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                return;
            }
        }
        else
        {
            m_nNoOfStaticFrames = 0;
        }
    }

    if (!GetIsStatic())
        CPhysical::ProcessControl();

    if (bIsAnimated == true)
        SetIsStatic(false);

    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;
    if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce) == true)
    {
        m_nPhysicalFlags.bForceFullWaterCheck = true;
        m_nPhysicalFlags.bIsInWater = true;

        SetIsStatic(false);

        ApplyMoveForce(BuoyancyForce);
        ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);

        float fPow = CMaths::Pow(0.97f, CTimer::GetTimeStep());
        m_vecMoveSpeed *= fPow;
        m_vecTurnSpeed *= fPow;
    }
    else if (m_nModelIndex != MI_BUOY)
    {
        m_nPhysicalFlags.bForceFullWaterCheck = false;
    }

    if (m_pObjectInfo->m_causesExplosion)
    {
        if (m_nObjectFlags.bHasExploded && m_nFlags.bIsVisible)
        {
            // an exploded object vanishes at random, one chance in 32 a frame
            if ((CGeneral::GetRandomNumber() & 31) == 10)
            {
                m_nPhysicalFlags.bIgnoresExplosions = true;
                m_nFlags.bIsVisible = false;
                m_nFlags.bUsesCollision = false;
                SetMoveSpeed(0.0f, 0.0f, 0.0f);
                m_nPhysicalFlags.bDoGravity = false;

                DeleteRwObject();
            }
        }
    }

    if (GetModelIndex() == MI_RCBOMB)
    {
        ApplyTurnForce(m_fTurnMass * BOMB_TAIL_FORCEMULT * m_vecMoveSpeed, -GetMatrix().GetForward());
        m_vecMoveSpeed *=
            CMaths::Pow(m_vecMoveSpeed.MagnitudeSqr() * -BOMB_TAIL_DAMPMULT + 1.0f, CTimer::GetTimeStep());
    }

    if (m_nFlags.bIsBIGBuilding)
        SetIsInSafePosition(true);

    // statics, as the DWARF shows (a variable at function scope with no location: the compiler folded them away),
    // like PreRender's scale and SpecialEntityCalcCollisionSteps' TEST_STEALABLE_SPEED_LIMIT_MULT
    static float DOOR_PHYSICS_SPRING_ANGLE_LIMIT = 0.3f;
    static float DOOR_PHYSICS_SPRING_ROT_SPEED_LIMIT = 0.02f;
    static float DOOR_PHYSICS_SPRING_ROT_FORCE = 0.002f;

    // a swinging door springs back towards its original angle
    if (m_nPhysicalFlags.bDoorPhysics && m_fOriginalAngle > OBJECT_ORIGINAL_ANGLE_SET)
    {
        float fSwingSpring = GetHeading();
        if (fSwingSpring > m_fOriginalAngle + PI)
            fSwingSpring -= TWOPI;
        else if (fSwingSpring < m_fOriginalAngle - PI)
            fSwingSpring += TWOPI;
        fSwingSpring = m_fOriginalAngle - fSwingSpring;

        if (CMaths::Abs(fSwingSpring) > DOOR_MIN_OPEN_ANGLE)
            m_nObjectFlags.bDoorOpenedEnough = true;

        if (fSwingSpring > DOOR_PHYSICS_SPRING_ANGLE_LIMIT)
            fSwingSpring = DOOR_PHYSICS_SPRING_ANGLE_LIMIT;
        else if (fSwingSpring < -DOOR_PHYSICS_SPRING_ANGLE_LIMIT)
            fSwingSpring = -DOOR_PHYSICS_SPRING_ANGLE_LIMIT;

        if ((fSwingSpring > 0.0f && m_vecTurnSpeed.z < DOOR_PHYSICS_SPRING_ROT_SPEED_LIMIT) ||
            (fSwingSpring < 0.0f && m_vecTurnSpeed.z > -DOOR_PHYSICS_SPRING_ROT_SPEED_LIMIT))
        {
            m_vecTurnSpeed.z += fSwingSpring * DOOR_PHYSICS_SPRING_ROT_FORCE * CTimer::GetTimeStep();
        }

        if (fSwingSpring != 0.0f && m_nObjectFlags.bWasDoorLocked)
            AudioEngine.ReportDoorMovement(this);

        if (GetIsStatic() || GetIsStuck())
            return;

        if (CMaths::Abs(fSwingSpring) < 0.01f &&
            (m_nObjectFlags.bWasDoorLocked || CMaths::Abs(m_vecTurnSpeed.z) < 0.01f))
        {
            SetIsStatic(true);
            m_vecMoveFriction = m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_vecTurnFriction = m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

            if (m_nObjectFlags.bWasDoorLocked && m_nObjectFlags.bDoorOpenedEnough)
                LockDoor();
        }
    }
}

void CObject::ProcessControlLogic()
{
    if (GetModelIndex() == MI_SAMSITE || GetModelIndex() == MI_SAMSITE2)
        ProcessSamSiteBehaviour();

    if (GetModelIndex() == MI_TRAINCROSSING || GetModelIndex() == MI_TRAINCROSSING1)
        ProcessTrainCrossingBehaviour();

    if (GetModelIndex() == MI_MAGNOCRANE || GetModelIndex() == MI_CRANETROLLEY || GetModelIndex() == MI_QUARRYCRANE_ARM)
    {
        float RopeZOffset = 0.0f;
        UInt32 FixedAtNode = 0;
        Int32 RopeIndex = CRopes::FindRope((u_native)this), RopeType;
        CVector RopeOffset(0.0f, 0.0f, 0.0f);

        // the winch height (a fraction of the rope) fixes the rope at that node of its 32, and the part of a segment
        // left over moves the rope's base
        if (RopeIndex >= 0)
        {
            RopeZOffset =
                CRopes::aRopes[RopeIndex].m_fWinchHeight * CRopes::aRopes[RopeIndex].m_RopeLength -
                CRopes::aRopes[RopeIndex].m_SegmentLength * (Int32)(CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f) +
                RopeZOffset;
            FixedAtNode = CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f;
        }

        if (GetModelIndex() == MI_MAGNOCRANE)
        {
            RopeOffset = CVector(0.0f, 36.64f, -1.69f);
            RopeType = ROPETYPE_CRANEDOCKS;
        }
        else if (GetModelIndex() == MI_CRANETROLLEY)
        {
            if (GetPosition().x < 0.0f)
                RopeType = ROPETYPE_CRANEBUILDINGSITE;
            else
                RopeType = ROPETYPE_CRANELASVEGAS;
        }
        else
        {
            RopeType = ROPETYPE_CRANEQUARRY;
            RopeOffset = CVector(0.0f, 0.0f, 59.0f);
        }

        CVector RopeBase = GetMatrix() * RopeOffset;
        RopeBase.z += RopeZOffset;
        CRopes::RegisterRope((u_native)this, RopeType, RopeBase, false, FixedAtNode, true, this, 20000);
    }

    if (CGarages::IsModelIndexADoor(GetModelIndex()) == true)
        ProcessGarageDoorBehaviour();
}

void CObject::DoBurnEffect()
{
    CVector bbMin = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin();
    CVector bbMax = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax();

    float volume = (bbMax.x - bbMin.x) * (bbMax.y - bbMin.y) * (bbMax.z - bbMin.z);

    int32 numParticles = m_burnMult * volume / 20.0f;

    for (int32 i = 0; i < numParticles; i++)
    {
        CVector randPos;
        randPos.x = CGeneral::GetRandomNumberInRange(bbMin.x, bbMax.x);
        randPos.y = CGeneral::GetRandomNumberInRange(bbMin.y, bbMax.y);
        randPos.z = CGeneral::GetRandomNumberInRange(bbMin.z, bbMax.z);

        randPos = GetMatrix() * randPos;

        FxPrtMult_c fxMults;
        fxMults = FxPrtMult_c(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.4f);

        CVector vel(0.0f, 0.0f, 0.02f);

        g_fx.m_fxSysSmoke2->AddParticle(&randPos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, 0);
    }
}

void CObject::GetLightingFromCollisionBelow()
{
    CColPoint TestColPoint;
    CEntity *pTestEntity;

    if (CWorld::ProcessVerticalLine(GetPosition(), -1000.0f, TestColPoint, pTestEntity, true, false, false, false, true,
                                    false, NULL) == true)
    {
        m_storedCollisionLighting = TestColPoint.GetLightingB();
    }
}

void CObject::PreRender()
{
    if (m_nObjectFlags.bCalculateLighting)
        GetLightingFromCollisionBelow();

    if (m_burnTimer > CTimer::GetTimeInMilliseconds())
        DoBurnEffect();

    if ((m_nModelIndex == MODEL_BLACKBAG2 || m_nModelIndex == MODEL_CARDBOARDBOX) &&
        (TheCamera.GetPosition() - GetPosition()).Magnitude() < 50.0f)
    {
        static float scale = 0.6f;
        CVector Temp = GetPosition();
        CShadows::StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, &Temp, scale, 0.0f, 0.0f, -scale,
                                          CTimeCycle::GetShadowStrength(), CTimeCycle::GetShadowStrength(),
                                          CTimeCycle::GetShadowStrength(), CTimeCycle::GetShadowStrength(), 20.0f,
                                          false, 1.0f, NULL, false);
    }

    if (m_pAttachToEntity == NULL)
        m_lightingFromCollision = CColTriangle::CalculateLighting(m_storedCollisionLighting, 0.5f);

    if (GetRwObject() && RwObjectGetType(GetRwObject()) == rpCLUMP && m_nObjectFlags.bFadeOut)
    {
        int32 alpha = CVisibilityPlugins::GetClumpAlpha((RpClump *)GetRwObject());
        alpha -= 16;
        if (alpha < 0)
            alpha = 0;

        CVisibilityPlugins::SetClumpAlpha((RpClump *)GetRwObject(), alpha);
    }

    CEntity::PreRender();

    if (m_fScale != 1.0f || m_nObjectFlags.bScaled)
    {
        RwV3d scale;
        scale.x = m_fScale;
        scale.y = m_fScale;
        scale.z = m_fScale;
        RwFrame *pFrame = RwFrameGetParent(m_pRwObject);
        RwMatrix *pRwMatrix = RwFrameGetMatrix(pFrame);
        UpdateRwMatrix();
        RwMatrixScale(pRwMatrix, &scale, rwCOMBINEPRECONCAT);
        RwFrameUpdateObjects(pFrame);
        m_nObjectFlags.bScaled = false;
    }

    if (m_pRwObject && RwObjectGetType(GetRwObject()) == rpCLUMP)
        UpdateRpHAnim();
}

void CObject::Render()
{
    if (m_nObjectFlags.bDoPreRenderButDontRender)
        return;

    if (m_nParentModelIndex != -1 && ObjectCreatedBy == TEMP_OBJECT && m_nObjectFlags.bParentIsACar)
    {
        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nParentModelIndex);
        pModelInfo->SetRemapTexture(m_pRemapTexture);
        pModelInfo->SetVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4);

        if (RwObjectGetType(m_pRwObject) == rpATOMIC)
        {
            static uint32 gStoredMaterials[512];
            uint32 *pData = gStoredMaterials;
            CVehicleModelInfo::SetEditableMaterialsCB((RpAtomic *)m_pRwObject, &pData);
        }
    }

#ifdef SAMP_BUILD
    SampHook_OnPreRenderObject(this);
#endif
    CEntity::Render();
#ifdef SAMP_BUILD
    SampHook_OnPostRenderObject(this);
#endif
}

void CObject::SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                             bool &bSkipCol, bool &bForceBuildingCol, bool &bForceSoftCol)
{
    if (m_pNOCollisionVehicle == pPhysical || pPhysical->m_pNOCollisionVehicle == this)
    {
        bSkipCol = true;
    }
    else if (m_pAttachToEntity == pPhysical || pPhysical->m_pAttachToEntity == this ||
             (m_pAttachToEntity && m_pAttachToEntity == pPhysical->m_pAttachToEntity))
    {
        bSkipTestEntirely = true;
    }
    else if (m_nPhysicalFlags.bPoolBallPhysics && !m_nPhysicalFlags.bDoGravity &&
             !pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
    {
        bSkipTestEntirely = true;
    }
    else if (m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (bDoingShift == true)
            bSkipTestEntirely = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;
    }
    else if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics)
    {
        if (bDoingShift || GetIsStuck())
            bSkipTestEntirely = true;
        else if (pPhysical->GetIsStuck())
        {
            if (pPhysical->m_nFlags.bHasHitWall)
                bForceBuildingCol = true;
            else
                bForceSoftCol = true;
        }
    }
    else if (m_nObjectFlags.bLampPostCollision && (GetMatrix().zz < 0.66f || GetIsStuck()) &&
             (pPhysical->GetIsTypeVehicle() || pPhysical->GetIsTypePed()))
    {
        bSkipCol = true;
        if (pPhysical->GetIsTypeVehicle())
            m_pNOCollisionVehicle = pPhysical;
    }
    else if (pPhysical->GetIsTypeVehicle())
    {
        if (GetModelIndex() >= 374 && GetModelIndex() <= 381)
        {
            bSkipTestEntirely = true;
        }
        else if (ObjectCreatedBy == TEMP_OBJECT || m_nObjectFlags.bHasExploded || !GetIsStatic())
        {
            if (pPhysical->GetModelIndex() == MODEL_DUMPER || pPhysical->GetModelIndex() == MODEL_FORKLIFT ||
                pPhysical->GetModelIndex() == MODEL_DOZER)
            {
                if (GetIsStuck() || pPhysical->GetIsStuck())
                    bForceSoftCol = true;
            }
            else if (m_nCollisionDamageEffect < D_EFFECT_SMASH_COMPLETELY)
            {
                CColModel &objCol = GetColModel();
                if (objCol.GetBoundBoxMax().x < 1.0f && objCol.GetBoundBoxMax().y < 1.0f &&
                    objCol.GetBoundBoxMax().z < 1.0f)
                {
                    CMatrix matInv;
                    // original bug: max - min is the box's size, not its centre ((max + min) / 2)
                    CVector vecCentre = objCol.GetBoundBoxMax() - objCol.GetBoundBoxMin();
                    vecCentre = GetMatrix() * vecCentre;
                    if (vecCentre.z < pPhysical->GetPosition().z)
                    {
                        bSkipCol = true;
                        m_pNOCollisionVehicle = pPhysical;
                    }
                    else
                    {
                        matInv = Invert(pPhysical->GetMatrix(), matInv);
                        if ((matInv * vecCentre).z < 0.0f)
                        {
                            bSkipCol = true;
                            m_pNOCollisionVehicle = pPhysical;
                        }
                    }
                }
            }
        }
    }
    else if (GetModelIndex() == MODEL_GRENADE && pPhysical->GetIsTypePed())
    {
        if (GetMatrix().tz < pPhysical->GetMatrix().tz)
            bSkipTestEntirely = true;
    }
    else if (pPhysical->GetIsTypeObject())
    {
        CObject *pOtherObject = (CObject *)pPhysical;
        if (pOtherObject->m_pObjectInfo->m_fUprootLimit > 0.0f && pOtherObject->m_pAttachToEntity == NULL &&
            !(pOtherObject->m_nPhysicalFlags.bInfiniteMass && !pOtherObject->m_nPhysicalFlags.bInfiniteMassFixed) &&
            m_fMass < pOtherObject->m_fMass * 10.0f)
        {
            bForceBuildingCol = true;
        }
    }

    if (bSkipCol == false && (bDoingShift || GetIsStuck()))
        bForceSoftCol = true;
}

uint8 CObject::SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed, bool &bDoPreCheckAtHalfSpeed)
{
    uint8 nNumChecks = 1;
    float fStepDistSqr, fStepDist;

    if (m_nPhysicalFlags.bPoolBallPhysics || m_pObjectInfo->m_nCollisionSpecial == OB_COL_GRENADE)
    {
        if ((fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) <
            GetBoundRadius() * GetBoundRadius())
            nNumChecks = 1;
        else
            nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / GetBoundRadius());
    }
    else if (m_nPhysicalFlags.bDoorPhysics)
    {
        // fStepDist and fStepDistSqr hold the door's furthest extents from its hinge here (the DWARF has no other
        // locals in this branch; the line table's columns put `fStepDist = MAX(` and `fStepDistSqr = MIN(` on the
        // original's lines 1284 and 1285)
        fStepDist = MAX(GetColModel().GetBoundBoxMax().x, GetColModel().GetBoundBoxMax().y);
        fStepDistSqr = MIN(GetColModel().GetBoundBoxMin().x, GetColModel().GetBoundBoxMin().y);
        if (fStepDist < -fStepDistSqr)
            fStepDist = fStepDistSqr;

        if ((fStepDist = CMaths::Abs(m_vecTurnSpeed.z * fStepDist)) > 0.1f)
            nNumChecks = CMaths::Ceil(fStepDist / 0.1f);
    }
    else if (m_nPhysicalFlags.bHangingPhysics)
    {
        CVector vecSpeed = Multiply3x3(GetMatrix(), GetColModel().GetBoundBoxMin());
        vecSpeed = GetSpeed(vecSpeed);
        if ((fStepDistSqr = vecSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) < 0.0225f)
            nNumChecks = 1;
        else
            nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / 0.15f);
    }
    else if (ObjectCreatedBy == TEMP_OBJECT && !m_nObjectFlags.bIsStealable)
    {
        nNumChecks = 1;
    }
    else
    {
        // always 0 in the original's DWARF: whatever read it left no code
        uint8 nFastLamp = 0;
        if (m_pObjectInfo->m_nCollisionSpecial == OB_COL_LPOST)
        {
            // the faster-moving of the lamp post's top and bottom sets the step
            CColModel &LampCol = CModelInfo::GetColModel(GetModelIndex());
            CVector vecTemp(0.0f, 0.0f, 0.0f);
            CVector vecTemp2 = vecTemp;
            vecTemp.z = LampCol.GetBoundBoxMax().z;
            vecTemp2.z = LampCol.GetBoundBoxMin().z;
            vecTemp = Multiply3x3(GetMatrix(), vecTemp);
            vecTemp2 = Multiply3x3(GetMatrix(), vecTemp2);
            vecTemp = GetSpeed(vecTemp);
            vecTemp2 = GetSpeed(vecTemp2);
            fStepDistSqr =
                MAX(vecTemp.MagnitudeSqr(), vecTemp2.MagnitudeSqr()) * CTimer::GetTimeStep() * CTimer::GetTimeStep();
            if (fStepDistSqr < 0.09f)
                nNumChecks = 1;
            else
                nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / 0.3f);
        }
        else if (m_nObjectFlags.bIsStealable || m_pObjectInfo->m_nCollisionSpecial == OB_COL_FENCE ||
                 m_pObjectInfo->m_nCollisionSpecial == OB_COL_SMALLBOX)
        {
            // steps no longer than half the object's smallest dimension
            CColModel &col = GetColModel();
            float fMinDimension = col.GetBoundBoxMax().x - col.GetBoundBoxMin().x;
            if (col.GetBoundBoxMax().y - col.GetBoundBoxMin().y < fMinDimension)
                fMinDimension = col.GetBoundBoxMax().y - col.GetBoundBoxMin().y;
            if (col.GetBoundBoxMax().z - col.GetBoundBoxMin().z < fMinDimension)
                fMinDimension = col.GetBoundBoxMax().z - col.GetBoundBoxMin().z;

            static float TEST_STEALABLE_SPEED_LIMIT_MULT = 0.5f;
            fMinDimension *= TEST_STEALABLE_SPEED_LIMIT_MULT;

            if ((fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) <
                fMinDimension * fMinDimension)
            {
                nNumChecks = 1;
            }
            else
            {
                float fNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / fMinDimension);
                nNumChecks = CMaths::Min(fNumChecks, 255.0f);
            }
        }
        else
        {
            fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep();
            if (fStepDistSqr < 0.09f)
                nNumChecks = 1;
            else
                nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / 0.3f);
        }
    }

    return nNumChecks;
}

void CObject::SetIsStatic(bool bIsStatic)
{
    CEntity::SetIsStatic(bIsStatic);

    if (m_nPhysicalFlags.bDoorPhysics && !bIsStatic && m_fOriginalAngle < OBJECT_ORIGINAL_ANGLE_SET)
        m_fOriginalAngle = GetHeading();

    m_nPhysicalFlags.bDoorHitEndStop = false;
}

void CObject::ProcessSamSiteBehaviour()
{
    float DeltaRot;
    CPhysical *pPotentialTarget;

    if (m_nObjectFlags.bHasBeenShattered)
        return;

    if (GetPosition().x < -1000.0f)
    {
        if (bAircraftCarrierSamSiteDisabled)
            return;
    }
    else
    {
        if (bArea51SamSiteDisabled)
            return;
    }

    float ZRot = CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y);

    if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetVehicleAppearance() != APR_BIKE &&
        FindPlayerVehicle(-1, false)->GetVehicleAppearance() != APR_CAR)
    {
        pPotentialTarget = FindPlayerVehicle(-1, false);
    }
    else if (FindPlayerPed(-1)->GetPedIntelligence()->GetTaskJetPack())
    {
        pPotentialTarget = FindPlayerPed(-1);
    }
    else
    {
        pPotentialTarget = NULL;
    }

    if (pPotentialTarget && pPotentialTarget->GetPosition().z < this->GetPosition().z - 2.0f)
        pPotentialTarget = NULL;

    if (pPotentialTarget && pPotentialTarget->GetPosition().y > 2100.0f)
        pPotentialTarget = NULL;

    if (pPotentialTarget)
    {
        float DeltaX = pPotentialTarget->GetPosition().x - GetPosition().x;
        float DeltaY = pPotentialTarget->GetPosition().y - GetPosition().y;
        float ReqZRot = CGeneral::GetATanOfXY(DeltaX, DeltaY);
        DeltaRot = ReqZRot - ZRot;
        while (DeltaRot > PI)
            DeltaRot -= TWOPI;
        while (DeltaRot < -PI)
            DeltaRot += TWOPI;

        float MaxChange = CTimer::GetTimeStep() * 0.05f;
        if (ABS(DeltaRot) > MaxChange)
        {
            if (DeltaRot < 0.0f)
                ZRot -= MaxChange;
            else
                ZRot += MaxChange;
        }
        else
        {
            ZRot = ReqZRot;
        }
    }
    else
    {
        ZRot += CTimer::GetTimeStep() * 0.005f;
    }

    GetMatrix().SetRotateZOnly(ZRot - HALFPI);
    UpdateRwMatrix();
    UpdateRwFrame();

    if (pPotentialTarget)
    {
        float Dist = (GetPosition() - pPotentialTarget->GetPosition()).Magnitude2D();
        // in range and aimed: fires once every 4 seconds
        if (Dist < OBJECT_MISSILE_RANGE && ABS(DeltaRot) < 0.1f &&
            CTimer::GetTimeInMilliseconds() / OBJECT_MISSILE_INTERVAL_MS !=
                CTimer::GetPreviousTimeInMilliseconds() / OBJECT_MISSILE_INTERVAL_MS)
        {
            CVector Speed = GetMatrix().GetForward() + GetMatrix().GetUp();
            CProjectileInfo::AddProjectile(this, WEAPONTYPE_ROCKET_HS, GetMatrix() * CVector(0.0f, 2.0f, 4.0f), 0.0f,
                                           &Speed, pPotentialTarget);
        }
    }
}

void CObject::SetMatrixForTrainCrossing(CMatrix *pMatr, float Angle)
{
    CVector TempForward = CrossProduct(CVector(0.0f, 0.0f, 1.0f), pMatr->GetRight());
    CVector Forward = CVector(0.0f, 0.0f, 1.0f) * CMaths::Sin(Angle) + TempForward * CMaths::Cos(Angle);
    CVector TempUp = CrossProduct(pMatr->GetRight(), Forward);

    pMatr->xz = TempUp.x;
    pMatr->yz = TempUp.y;
    pMatr->zz = TempUp.z;
    pMatr->xy = Forward.x;
    pMatr->yy = Forward.y;
    pMatr->zy = Forward.z;
}

void CObject::ProcessTrainCrossingBehaviour()
{
    // looks for trains on alternate runs of 16 frames, staggered by each object's random seed
    if (!((CTimer::m_FrameCounter + RandomSeed) & 16))
    {
        CTrain *pTrain = CTrain::FindNearestTrain(GetPosition(), true);

        bool oldTrainNearby = m_nObjectFlags.bTrainNearby;
        m_nObjectFlags.bTrainNearby = false;
        if (pTrain)
        {
            if ((pTrain->GetPosition() - GetPosition()).Magnitude2D() < 120.0f)
                m_nObjectFlags.bTrainNearby = true;
        }

        if (GetModelIndex() == MI_TRAINCROSSING1)
        {
            CVector posn;
            if (oldTrainNearby && !m_nObjectFlags.bTrainNearby)
            {
                posn = m_pRelatedDummy->GetPosition();
                ThePaths.SetLinksBridgeLights(posn.x - 12.0f, posn.x + 12.0f, posn.y - 12.0f, posn.y + 12.0f, false);
            }
            else if (!oldTrainNearby && m_nObjectFlags.bTrainNearby)
            {
                posn = m_pRelatedDummy->GetPosition();
                ThePaths.SetLinksBridgeLights(posn.x - 12.0f, posn.x + 12.0f, posn.y - 12.0f, posn.y + 12.0f, true);
            }
        }
    }

    if (GetModelIndex() == MI_TRAINCROSSING1)
        return;

    // the barrier lowers while a train is near and rises again after
    float Angle = CMaths::ACos(GetMatrix().zz);

    // MAX and MIN: arm64's line table has each branch on one line, at the macro's column (1530:11, 1534:11)
    if (m_nObjectFlags.bTrainNearby)
    {
        Angle = MAX(Angle - CTimer::GetTimeStep() * 0.005f, 0.0f);
    }
    else
    {
        Angle = MIN(Angle + CTimer::GetTimeStep() * 0.005f, 1.3508849f);
    }

    SetMatrixForTrainCrossing(&GetMatrix(), Angle);
    UpdateRwMatrix();
    UpdateRwFrame();
}

void CObject::ObjectDamage(float fImpulse, CVector *colPos, CVector *colNormal, CEntity *pEntityResponsible,
                           eWeaponType WeaponUsed)
{
    if (!GetUsesCollision())
        return;

    if (pEntityResponsible && WeaponUsed == WEAPONTYPE_UNIDENTIFIED && pEntityResponsible->GetIsTypeVehicle())
        WeaponUsed = WEAPONTYPE_RUNOVERBYCAR;

    if (!CanPhysicalBeDamaged(WeaponUsed, NULL))
        return;

    m_fHealth -= m_pObjectInfo->m_fCollisionDamageMultiplier * fImpulse;
    m_fHealth = MAX(m_fHealth, 0.0f);

    if (m_nCollisionDamageEffect == D_EFFECT_NONE)
        return;

    if (m_nPhysicalFlags.bOnlyDamagedByPlayer && pEntityResponsible != FindPlayerPed(-1) &&
        pEntityResponsible != FindPlayerVehicle(-1, false))
    {
        return;
    }

    if (GetModelIndex() == MI_IMY_SHASH_WALL)
    {
        CPed *pPedResponsible = NULL;
        CVehicle *pVehicleResponsible = NULL;

        Bool8 bContinue = false;

        if (pEntityResponsible)
        {
            if (pEntityResponsible->GetIsTypePed())
            {
                pPedResponsible = (CPed *)pEntityResponsible;
                if (pPedResponsible->m_nPedFlags.bInVehicle)
                    pVehicleResponsible = pPedResponsible->m_pMyVehicle;
            }
            else if (pEntityResponsible->GetIsTypeVehicle())
                pVehicleResponsible = (CVehicle *)pEntityResponsible;

            if (pVehicleResponsible && pVehicleResponsible->GetModelIndex() == MODEL_SWATVAN)
                bContinue = true;
        }

        if (!bContinue)
            return;
    }

    if (pEntityResponsible && pEntityResponsible->GetModelIndex() == MODEL_FORKLIFT)
        return;

    LastDamagedWeaponType = WeaponUsed;

    uint8 nFrameGen;
    bool8 nForceSwitch = false;
    int32 fxSystemHitType = 0;

    if (fImpulse * m_pObjectInfo->m_fCollisionDamageMultiplier > 150.0f || nForceSwitch || m_fHealth == 0.0f)
    {
        switch (m_nCollisionDamageEffect)
        {
        case D_EFFECT_BREAKABLE:
        case D_EFFECT_BREAKABLE_REMOVE:
        {
            RwV3d vel = {m_pObjectInfo->m_breakVelX, m_pObjectInfo->m_breakVelY, m_pObjectInfo->m_breakVelZ};
            if (fImpulse * m_pObjectInfo->m_fCollisionDamageMultiplier > m_pObjectInfo->m_smashMult * 150.0f)
                g_breakMan.Add(this, &vel, m_pObjectInfo->m_breakVelRand, BREAKSTYLE_SMASH);
            else
                g_breakMan.Add(this, &vel, m_pObjectInfo->m_breakVelRand, BREAKSTYLE_GROUPS);

            m_nFlags.bIsVisible = false;
            m_nFlags.bUsesCollision = false;
            if (!GetIsStatic())
                RemoveFromMovingList();
            m_nFlags.bIsStatic = true;
            SetIgnoresExplosions(true);
            m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_nObjectFlags.bHasBeenShattered = true;

            DeleteRwObject();
            fxSystemHitType = 1;
            break;
        }
        case D_EFFECT_CHANGE_MODEL:
            if (!m_nFlags.bRenderDamaged)
            {
                DeleteRwObject();
                fxSystemHitType = 1;
            }
            m_nFlags.bRenderDamaged = true;
            break;
        case D_EFFECT_SMASH_COMPLETELY:
            m_nFlags.bIsVisible = false;
            m_nFlags.bUsesCollision = false;
            if (!GetIsStatic())
                RemoveFromMovingList();
            m_nFlags.bIsStatic = true;
            SetIgnoresExplosions(true);
            m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            DeleteRwObject();
            fxSystemHitType = 1;
            break;
        case D_EFFECT_CHANGE_THEN_SMASH:
            if (m_nFlags.bRenderDamaged)
            {
                m_nFlags.bIsVisible = false;
                m_nFlags.bUsesCollision = false;
                if (!GetIsStatic())
                    RemoveFromMovingList();
                m_nFlags.bIsStatic = true;
                SetIgnoresExplosions(true);
                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                DeleteRwObject();
                fxSystemHitType = 1;
            }
            else
            {
                DeleteRwObject();
                m_nFlags.bRenderDamaged = true;
            }
            break;
        }

        if (!m_nFlags.bUsesCollision && !m_nFlags.bIsVisible)
            m_fHealth = 0.0f;
    }

    bool8 hasExploded = false;
    if (fxSystemHitType == 1)
    {
        hasExploded = TryToExplode();
        AudioEngine.ReportObjectDestruction(this);
        if (hasExploded)
            return;
    }

    // the object's effect: m_fxMode 1 plays it on a hard enough hit that didn't break it, 2 when it breaks, 3 on
    // any damage
    if (m_pObjectInfo->m_fxMode != 0 &&
        (m_pObjectInfo->m_fxMode == 3 || (fxSystemHitType == 0 && m_pObjectInfo->m_fxMode == 1 && fImpulse > 30.0f) ||
         (fxSystemHitType == 1 && m_pObjectInfo->m_fxMode == 2)))
    {
        FxSystem_c *pFxSys;
        if (m_pObjectInfo->m_fxOffset.x < -500.0f)
        {
            if (colPos == NULL)
                return;

            RwMatrix mat;
            g_fx.CreateMatFromVec(&mat, colPos, colNormal);
            pFxSys = g_fxMan.CreateFxSystem(m_pObjectInfo->m_pFxSysBP, &mat, NULL, false);
        }
        else
        {
            CVector fxPos;
            CMatrix objMat(GetMatrix());
            fxPos = Multiply3x3(objMat, CVector(m_pObjectInfo->m_fxOffset));
            fxPos += GetPosition();
            pFxSys = g_fxMan.CreateFxSystem(m_pObjectInfo->m_pFxSysBP, &fxPos, NULL, false);
        }

        if (pFxSys)
            pFxSys->PlayAndKill();
    }
}

bool8 CObject::TryToExplode()
{
    if (m_pObjectInfo->m_causesExplosion && !m_nObjectFlags.bHasExploded)
    {
        m_nObjectFlags.bHasExploded = true;
        Explode();
        return true;
    }

    return false;
}

void CObject::Explode()
{
    CVector Coors;
    Coors = GetPosition();
    Coors.z += 0.5f;
    CExplosion::AddExplosion(this, FindPlayerPed(-1), EXP_TYPE_OBJECT, Coors, 100, true, -1.0f, false);

    if (m_nCollisionDamageEffect == D_EFFECT_BREAKABLE || m_nCollisionDamageEffect == D_EFFECT_BREAKABLE_REMOVE)
    {
        Coors.z -= 1.0f;
        CVector vecUp(0.0f, 0.0f, 1.0f);
        ObjectDamage(10000.0f, &Coors, &vecUp, this, WEAPONTYPE_EXPLOSION);
    }
    else if (!m_nPhysicalFlags.bInfiniteMass)
    {
        m_vecMoveSpeed.z += 0.5f;
        m_vecMoveSpeed.x += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.0002f;
        m_vecMoveSpeed.y += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.0002f;

        if (GetIsStatic())
        {
            SetIsStatic(false);
            AddToMovingList();
        }
    }

    if (m_pObjectInfo->m_fxMode == 2)
    {
        FxSystem_c *pFxSys;
        CVector fxPos;
        CMatrix objMat(GetMatrix());
        fxPos = Multiply3x3(objMat, CVector(m_pObjectInfo->m_fxOffset));
        fxPos += GetPosition();

        pFxSys = g_fxMan.CreateFxSystem(m_pObjectInfo->m_pFxSysBP, &fxPos, NULL, false);
        if (pFxSys)
            pFxSys->PlayAndKill();
    }
}

void CObject::ObjectFireDamage(float Amount, CEntity *pEntityResponsible)
{
    if (GetModelIndex() == MI_GRASSPLANT || GetModelIndex() == MI_GRASSHOUSE)
    {
        m_fHealth -= Amount;
        m_fHealth = MAX(m_fHealth, 0.0f);

        if (m_nCollisionDamageEffect)
        {
            if (m_nPhysicalFlags.bOnlyDamagedByPlayer && pEntityResponsible != FindPlayerPed(-1) &&
                pEntityResponsible != FindPlayerVehicle(-1, false))
            {
                return;
            }

            if (GetModelIndex() == MI_GRASSPLANT)
            {
                m_burnTimer = CTimer::GetTimeInMilliseconds() + 3000;
                m_burnMult = m_fHealth / -2000.0f + 1.0f;
            }

            if (m_fHealth == 0.0f)
            {
                m_burnTimer = 0;

                switch (m_nCollisionDamageEffect)
                {
                case D_EFFECT_CHANGE_MODEL:
                    if (!m_nFlags.bRenderDamaged)
                    {
                        m_nFlags.bRenderDamaged = true;
                        DeleteRwObject();
                        CVector TempCoors = GetPosition();
                        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowHeliTex, &TempCoors, 3.0f, 0.0f, 0.0f,
                                                     -3.0f, 200, 0, 0, 0, 10.0f, 30000, 1.0f);
                    }
                    break;
                case D_EFFECT_BREAKABLE:
                case D_EFFECT_BREAKABLE_REMOVE:
                {
                    if (!m_nObjectFlags.bHasBeenShattered)
                        AudioEngine.ReportObjectDestruction(this);

                    RwV3d vel = {m_pObjectInfo->m_breakVelX, m_pObjectInfo->m_breakVelY, m_pObjectInfo->m_breakVelZ};
                    g_breakMan.Add(this, &vel, m_pObjectInfo->m_breakVelRand, BREAKSTYLE_SMASH);

                    m_nFlags.bUsesCollision = false;
                    m_nFlags.bIsVisible = false;
                    if (!GetIsStatic())
                        RemoveFromMovingList();
                    m_nFlags.bIsStatic = true;
                    SetIgnoresExplosions(true);
                    m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                    m_nObjectFlags.bHasBeenShattered = true;

                    DeleteRwObject();
                    break;
                }
                }
            }
        }
    }
}

void CObject::SetObjectTargettable(Bool8 bTargettable)
{
    m_nObjectFlags.bCanBeTargettedByPlayer = bTargettable;
}

Bool8 CObject::CanBeTargetted()
{
    return m_nObjectFlags.bCanBeTargettedByPlayer;
}

void CObject::RefModelInfo(int32 nModelIdx)
{
    m_nParentModelIndex = nModelIdx;
    CModelInfo::GetModelInfo(nModelIdx)->AddRef();
}

void CObject::SetRemapTexture(RwTexture *pTexture, const char *txdName)
{
    m_pRemapTexture = pTexture;
    m_remapTxdName = txdName;
    if (txdName)
        pTexture->refCount++;
}

void CObject::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);
    SetPosition(NewCoors);
    UpdateRwMatrix();
    UpdateRwFrame();
    CWorld::Add(this);
}

void CObject::TryToFreeUpTempObjects(int32 num)
{
    CObject *pObj;
    CObjectPool &pObjPool = CPools::GetObjectPool();
    int32 i = pObjPool.GetSize();

    while (num > 0 && i)
    {
        i--;
        pObj = pObjPool.GetSlot(i);
        if (pObj)
        {
            if (pObj->ObjectCreatedBy == TEMP_OBJECT && !pObj->IsVisible())
            {
                CWorld::Remove(pObj);
                delete pObj;
                num--;
            }
        }
    }
}

void CObject::DeleteAllTempObjects()
{
    CObject *pObj;
    CObjectPool &pObjPool = CPools::GetObjectPool();
    int32 nPoolSize = pObjPool.GetSize();

    for (int32 i = 0; i < nPoolSize; i++)
    {
        pObj = pObjPool.GetSlot(i);
        if (pObj)
        {
            if (pObj->ObjectCreatedBy == TEMP_OBJECT)
            {
                CWorld::Remove(pObj);
                delete pObj;
            }
        }
    }
}

void CObject::DeleteAllMissionObjects()
{
    CObject *pObj;
    CObjectPool &pObjPool = CPools::GetObjectPool();
    int32 nPoolSize = pObjPool.GetSize();

    for (int32 i = 0; i < nPoolSize; i++)
    {
        pObj = pObjPool.GetSlot(i);
        if (pObj)
        {
            if (pObj->ObjectCreatedBy == MISSION_OBJECT || pObj->ObjectCreatedBy == MISSION_BRAIN_OBJECT)
            {
                CWorld::Remove(pObj);
                delete pObj;
            }
        }
    }
}

void CObject::DeleteAllTempObjectsInArea(CVector Centre, float Radius)
{
    CObject *pObj;
    CObjectPool &pObjPool = CPools::GetObjectPool();
    int32 nPoolSize = pObjPool.GetSize();
    float DistSqr;

    for (int32 i = 0; i < nPoolSize; i++)
    {
        pObj = pObjPool.GetSlot(i);
        if (pObj)
        {
            if (pObj->ObjectCreatedBy == TEMP_OBJECT)
            {
                DistSqr = (Centre.x - pObj->GetPosition().x) * (Centre.x - pObj->GetPosition().x) +
                          (Centre.y - pObj->GetPosition().y) * (Centre.y - pObj->GetPosition().y) +
                          (Centre.z - pObj->GetPosition().z) * (Centre.z - pObj->GetPosition().z);

                if (DistSqr < Radius * Radius)
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
            }
        }
    }
}

float CObject::GetRopeHeight()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);

    return CRopes::aRopes[RopeIndex].m_fWinchHeight;
}

void CObject::SetRopeHeight(float Val)
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);

    CRopes::aRopes[RopeIndex].m_fWinchHeight = Val;
}

CPhysical *CObject::GetObjectCarriedWithRope()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);

    return CRopes::aRopes[RopeIndex].m_pWinchCarriedObject;
}

void CObject::ReleaseObjectCarriedWithRope()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);

    CRopes::aRopes[RopeIndex].ReleasePickedUpObject();
}

void CObject::GrabObjectToCarryWithRope(CPhysical *pTarget)
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);

    CRopes::aRopes[RopeIndex].ReleasePickedUpObject();
    CRopes::aRopes[RopeIndex].m_pWinchCarriedObject = pTarget;
    REGREF(pTarget, (CEntity **)&CRopes::aRopes[RopeIndex].m_pWinchCarriedObject);

    CRopes::aRopes[RopeIndex].m_pWinchHookObject->SetPosition(
        CRopes::aRopes[RopeIndex].m_pWinchCarriedObject->GetMatrix() *
        CVector(0.0f, 0.0f, CRopes::FindPickUpHeight(pTarget)));
    CRopes::aRopes[RopeIndex].m_pWinchHookObject->SetUsesCollision(false);
}

void CObject::AddToControlCodeList()
{
    m_pControlListNode = new CPtrNodeDoubleLink(this);
    m_pControlListNode->Add(CWorld::ms_listObjectsWithControlCode);
}

void CObject::RemoveFromControlCodeList()
{
    if (m_pControlListNode)
    {
        m_pControlListNode->Remove(CWorld::ms_listObjectsWithControlCode);
        delete m_pControlListNode;
        m_pControlListNode = NULL;
    }
}

bool CObject::CanBeUsedToTakeCoverBehind()
{
    if (ObjectCreatedBy == MISSION_OBJECT)
        return false;

    if (GetModelIndex() == MI_FIRE_HYDRANT)
        return true;

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(GetModelIndex());
    if (pModelInfo->AsAtomicModelInfoPtr() && pModelInfo->AsAtomicModelInfoPtr()->GetDoesNotProvideCover())
        return false;

    float BoundingBoxHeight = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z -
                              CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().z;

    if (BoundingBoxHeight < 1.25f && BoundingBoxHeight > 0.75f && GetMatrix().zz > 0.9f)
        return true;

    return false;
}

void CObject::ResetDoorAngle()
{
    if (m_nPhysicalFlags.bDoorPhysics && m_fOriginalAngle > -1000.0f)
    {
        SetHeading(m_fOriginalAngle);
        SetIsStatic(true);
        m_vecMoveFriction = m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnFriction = m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        UpdateRwMatrix();
        UpdateRwFrame();
    }
}

void CObject::LockDoor()
{
    m_nPhysicalFlags.bInfiniteMass = true;
    m_nPhysicalFlags.bInfiniteMassFixed = true;
    m_nObjectFlags.bDoorOpenedEnough = false;
    ResetDoorAngle();
}

bool IsObjectPointerValid_NotInWorld(CObject *pObject);

// valid: a live object in the pool, and in the world (in a sector's list) unless it's a big building
bool IsObjectPointerValid(CObject *pObject)
{
    if (!IsObjectPointerValid_NotInWorld(pObject))
        return false;

    if (pObject->m_nFlags.bIsBIGBuilding)
        return true;

    return pObject->m_listEntryInfo.GetHeadPtr() != NULL;
}

bool IsObjectPointerValid_NotInWorld(CObject *pObject)
{
    return CPools::GetObjectPool().IsValidPtr(pObject);
}
