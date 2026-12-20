// This unit's author mostly writes `if(` without a space, so an `if`'s condition starts at tabs+4 in the line table
// (DoSunGlare, DoTailLightEffect and DoVehicleLights have `if (`, at tabs+5).
#include "Vehicle.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "Automobile.h"
#include "Bike.h"
#include "Boat.h"
#include "Heli.h"
#include "Planes.h"
#include "Trailer.h"
#include "train.h"
#include "../Animation/AnimManager.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Renderer/specialfx.h"
#include "../Collision/ColTriangle.h"
#include "../Objects/Object.h"
#include "../Core/Camera.h"
#include "../Effects/fx.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Control/carctrl.h"
#include "../Control/darkel.h"
#include "../Core/Fire.h"
#include "../Core/ropes.h"
#include "../Effects/fxManager.h"
#include "../FrontEnd/Radar.h"
#include "../Peds/PlayerPed.h"
#include "../Control/script.h"
#include "../Core/Stats.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include <string.h>
#include "../Peds/PedIntelligence.h"
#include "../Event/Events.h"
#include "../Core/Crime.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Peds/copped.h"
#include "../Task/TaskTypes.h"
#include "../Task/TaskCar.h"
#include "../Renderer/Streaming.h"
#include "../Peds/population.h"
#include "../Control/garages.h"
#include "../Control/gamelogic.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/AERadioTrackManager.h"
#include "../Core/localisation.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Maths/Vector2D.h"
#include "WaterLevel.h"
#include "Floater.h"
#include "../Renderer/skidmarks.h"
#include "../Core/SurfaceTable.h"
#include "../Renderer/weather.h"
#include "../Core/TimeCycle.h"
#include "../Renderer/Coronas.h"
#include "VehicleAnimGroupData.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../Renderer/zonecull.h"
#include "../Core/ModelIndices.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../Core/Haptics.h"
#include "../FrontEnd/HID.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Weapons/WeaponEffects.h"
#include "../Clothes/clothes.h"
#include "../Core/Clock.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/Widget.h"
#include "../Peds/PopCycle.h"
#include "../Ragdoll/IKChain.h"
#include "../Weapons/Weapon.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/Shadows.h"
#include "../Task/TaskCarUtils.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/HierarchyIds.h"
#include "../Core/ModelIds.h"

float CVehicle::WHEELSPIN_TARGET_RATE = 1.0f;
float CVehicle::WHEELSPIN_INAIR_TARGET_RATE = 10.0f;
float CVehicle::WHEELSPIN_RISE_RATE = 0.95f;
float CVehicle::WHEELSPIN_FALL_RATE = 0.7f;
bool CVehicle::bDisableRemoteDetonation;
bool CVehicle::bDisableRemoteDetonationOnContact;
bool CVehicle::m_bEnableMouseSteering;
bool CVehicle::m_bEnableMouseFlying;
int CVehicle::m_nLastControlInput;
CColModel CVehicle::m_aSpecialColModel[4];
CVehicle *CVehicle::m_aSpecialColVehicle[4];
tHydraulicData CVehicle::m_aSpecialHydraulicData[4];
bool8 CVehicle::ms_forceVehicleLightsOff;
bool CVehicle::s_bPlaneGunsEjectShellCasings;
float CVehicle::m_fAirResistanceMult = 2.5f;
float CVehicle::ms_fRailTrackResistance = 0.003f;
float CVehicle::ms_fRailTrackResistanceDefault = 0.003f;

CRideAnimData::CRideAnimData()
{
    m_animGroup = ANIM_STD_PED;
    m_fBarSteerAngle = 0.0f;
    m_fLeanAngle = 0.0f;
    m_fDesiredLeanAngle = 0.0f;
    m_fLeanFwd = 0.0f;
    m_fAnimLeanLeft = 0.0f;
    m_fAnimLeanFwd = 0.0f;
}

CRideAnimData::~CRideAnimData()
{
}

// The 0x4b2 bitfield byte is read once (at OverrideLights, the original's line 297 col 17: `OverrideLights` is the
// first write of the byte) and written once (WinchType, line 400 col 12, `& 0x80`). BombOnBoard = 0 sits in between:
// with it next to the other two, GVN couldn't forward the store across the ~105 IR instructions before the memset
// (MemDep's 100-instruction scan limit) and reloaded the byte (28 bytes longer). Its exact line is unknown (it leaves
// no code); anywhere from pBombOwner to the AutoPilot fields matches, right after nUsedForCover doesn't. The shared
// `i`, SetUsesCollisionRecords at line 334, the timer before SetCollisionLighting (call_lines 404/406) and CAutoPilot's
// chained InvertDir stores (AutoPilot.h:209) are from the DWARF and fix the scheduling of the rest.
CVehicle::CVehicle(UInt8 CreatedBy)
    : CPhysical()
{
    int32 i;

    fSteer = 0.0f;

    m_fSteerAngle = 0.0f;
    m_f2ndSteerAngle = 0.0f;

    m_nCurrentGear = 1;
    m_fGearChangeCount = 0.0f;
    m_fWheelSpinForAudio = 0.0f;

    SetTypeVehicle();
    m_nFlags.bHasPreRenderEffects = true;

    VehicleCreatedBy = CreatedBy;
    ForcedRandomSeed = 0;

    m_nVehicleFlags.bIsLawEnforcer = false;
    m_nVehicleFlags.bIsAmbulanceOnDuty = false;
    m_nVehicleFlags.bIsFireTruckOnDuty = false;
    m_nVehicleFlags.bIsLocked = false;
    m_nVehicleFlags.bEngineOn = true;
    m_nVehicleFlags.bIsHandbrakeOn = true;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bFreebies = true;
    m_nVehicleFlags.bIsVan = false;
    m_nVehicleFlags.bIsBus = false;
    m_nVehicleFlags.bIsBig = false;
    m_nVehicleFlags.bLowVehicle = false;
    m_nVehicleFlags.bComedyControls = false;
    m_nVehicleFlags.bWarnedPeds = false;
    m_nVehicleFlags.bCraneMessageDone = false;
    m_nVehicleFlags.bTakeLessDamage = false;
    m_nVehicleFlags.bIsDamaged = false;
    m_nVehicleFlags.bHasBeenOwnedByPlayer = false;
    m_nVehicleFlags.bFadeOut = false;
    m_nVehicleFlags.bIsBeingCarJacked = false;
    m_nVehicleFlags.bCreateRoadBlockPeds = false;
    m_nVehicleFlags.bCanBeDamaged = true;
    m_nVehicleFlags.bOccupantsHaveBeenGenerated = false;
    m_nVehicleFlags.bGunSwitchedOff = false;
    m_nVehicleFlags.bVehicleColProcessed = false;
    m_nVehicleFlags.bIsCarParkVehicle = false;
    m_nVehicleFlags.bHasAlreadyBeenRecorded = false;
    m_nVehicleFlags.bPartOfConvoy = false;
    m_nVehicleFlags.bHeliMinimumTilt = false;
    m_nVehicleFlags.bAudioChangingGear = false;
    m_nVehicleFlags.bIsDrowning = false;
    m_nVehicleFlags.bTyresDontBurst = false;
    m_nVehicleFlags.bCreatedAsPoliceVehicle = false;
    m_nVehicleFlags.bRestingOnPhysical = false;
    m_nVehicleFlags.bParking = false;
    m_nVehicleFlags.bCanPark = CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 0.0f;
    m_nVehicleFlags.bFireGun = false;
    m_nVehicleFlags.bDriverLastFrame = false;
    m_nVehicleFlags.bNeverUseSmallerRemovalRange = false;
    m_nVehicleFlags.bIsRCVehicle = false;
    m_nVehicleFlags.bAlwaysSkidMarks = false;
    m_nVehicleFlags.bEngineBroken = false;
    m_nVehicleFlags.bVehicleCanBeTargetted = false;
    m_nVehicleFlags.bPartOfAttackWave = false;
    m_nVehicleFlags.bWinchCanPickMeUp = true;
    m_nVehicleFlags.bImpounded = false;
    m_nVehicleFlags.bVehicleCanBeTargettedByHS = true;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nVehicleFlags.bHasGangLeaningOn = false;
    m_nVehicleFlags.bGangMembersForRoadBlock = false;
    m_nVehicleFlags.bDoesProvideCover = true;
    m_nVehicleFlags.bMadDriver = false;
    m_nVehicleFlags.bUpgradedStereo = false;
    m_nVehicleFlags.bConsideredByPlayer = true;
    m_nVehicleFlags.bPetrolTankIsWeakPoint = true;
    m_nVehicleFlags.bDisableParticles = false;
    m_nVehicleFlags.bHasBeenResprayed = false;
    m_nVehicleFlags.bUseCarCheats = false;
    m_nVehicleFlags.bDontSetColourWhenRemapping = false;

    CCarCtrl::UpdateCarCount(this, false);

    ExtendedRemovalRange = 0;
    m_nHealth = 1000.0f;
    pDriver = NULL;
    m_nNumPassengers = 0;
    m_nNumGettingIn = 0;
    m_nGettingInFlags = 0;
    m_nGettingOutFlags = 0;
    m_nMaxPassengers = 8;
    for (i = 0; i < m_nMaxPassengers; i++)
        pPassengers[i] = NULL;

    PacMansCollected = 0;
    TimeOfLastShotFired = 0;
    m_nTimeOfDeath = 0;
    GetOutOfCarTimer = 0;
    DelayedExplosion = 0;
    pDelayedExplosionInflictor = NULL;
    m_pFire = NULL;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    nUsedForCover = 0;
    m_cHorn = 0;
    m_nHornPattern = 0;
    m_NoHornCount = 0;

    m_GunsCycleIndex = 0;
    m_OrdnanceCycleIndex = 0;

    NumOilSpillsToDo = 0;

    m_pTowingVehicle = NULL;
    m_pVehicleBeingTowed = NULL;

    m_nVehicleFlags.bDriverLastFrame = false;

    BombOnBoard = 0;
    pBombOwner = NULL;

    m_bFireAutoFlare = false;

    DontUseSmallerRemovalRange = 0;
    m_nVehicleFlags.bNeverUseSmallerRemovalRange = false;

    CarAlarmState = 0;

    m_eDoorLockState = CARLOCK_UNLOCKED;

    m_LastTimePrimaryFired = 0;
    m_LastTimeSecondaryFired = 0;

    m_LastTimeGunFired = 0;
    LastDamagedWeaponType = -1;
    pLastDamageEntity = NULL;

    SetUsesCollisionRecords(true);

    LastFrontHeight = 0.0f;
    LastRearHeight = 0.0f;

    m_nSpecialColModel = -1;
    pEntityWeAreOnForVisibilityCheck = NULL;

    m_nRainHitCount = 0;
    m_nSoundIndex = 0;

    ComedyControlsState = 0;

    StoredCollPolys[0].bValidPolyStored = false;
    StoredCollPolys[1].bValidPolyStored = false;

    pHandling = NULL;
    hFlagsLocal = 0;

    AutoPilot.Mission = 0;
    AutoPilot.TempAction = 0;
    AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
    AutoPilot.AvoidLevelTransitions = false;

    m_newRemapTxdName = NULL;
    m_remapTxdName = NULL;
    m_pRemapTexture = NULL;

    m_fxSysEngOverheat = NULL;
    m_fxSysEngFire = NULL;
    m_fxSysHeliDust = NULL;

    pCustomPlateTexture = NULL;

    for (i = 0; i < 15; i++)
        m_upgrades[i] = -1;
    m_wheelScale = 1.0f;
    m_windowsOpenFlags = 0;
    m_nNitroBoosts = 0;

    m_hassleStatus = 0;
    m_SelectedWeapon = SELECTEDWEAPON_NONE;

    WinchType = WINCHTYPE_NONE;

    SetBodyDirtLevel((float)(CGeneral::GetRandomNumber() % 15));
    m_TimeOfCreation = CTimer::GetTimeInMilliseconds();

    SetCollisionLighting(0x48);

    cachedTotalSteer = 0.0f;
}

CVehicle::~CVehicle()
{
    UInt16 passenger_loop;

    CarAlarmState = 0;

    CVehicle::DeleteRwObject();

    CRadar::ClearBlipForEntity(BLIPTYPE_CAR, CPools::GetVehiclePool().GetIndex(this));

    if (pDriver)
    {
        pDriver->FlagToDestroyWhenNextProcessed();
    }

    for (passenger_loop = 0; passenger_loop < m_nMaxPassengers; passenger_loop++)
    {
        if (pPassengers[passenger_loop])
        {
            pPassengers[passenger_loop]->FlagToDestroyWhenNextProcessed();
        }
    }

    if (m_pFire)
    {
        m_pFire->Extinguish();
        m_pFire = NULL;
    }

    CCarCtrl::UpdateCarCount(this, true);

    if (m_nVehicleFlags.bIsAmbulanceOnDuty)
    {
        CCarCtrl::NumAmbulancesOnDuty--;
        m_nVehicleFlags.bIsAmbulanceOnDuty = false;
    }
    if (m_nVehicleFlags.bIsFireTruckOnDuty)
    {
        CCarCtrl::NumFireTrucksOnDuty--;
        m_nVehicleFlags.bIsFireTruckOnDuty = false;
    }

    if (m_nSpecialColModel >= 0)
    {
        m_aSpecialColVehicle[m_nSpecialColModel] = NULL;
        m_nSpecialColModel = -1;
    }

    if (m_fxSysEngOverheat)
    {
        g_fxMan.DestroyFxSystem(m_fxSysEngOverheat);
        m_fxSysEngOverheat = NULL;
    }

    if (m_fxSysEngFire)
    {
        g_fxMan.DestroyFxSystem(m_fxSysEngFire);
        m_fxSysEngFire = NULL;
    }

    if (m_fxSysHeliDust)
    {
        g_fxMan.DestroyFxSystem(m_fxSysHeliDust);
        m_fxSysHeliDust = NULL;
    }

    CustomCarPlate_TextureDestroy();

    Int32 RopeIndex = CRopes::FindRope((u_native)this + 29);
    if (RopeIndex >= 0)
    {
        CRopes::aRopes[RopeIndex].Remove();
    }

    if (!m_nPhysicalFlags.bRenderScorched && m_nHealth < VEHICLE_HEALTH_ON_FIRE)
    {
        CDarkel::RegisterCarBlownUpByPlayer(this, 0);
    }
}

void CVehicle::Shutdown()
{
    int32 i;

    for (i = 0; i < 4; i++)
    {
        if (m_aSpecialColModel[i].GetCollisionData())
            m_aSpecialColModel[i].RemoveCollisionVolumes();
    }
}

void *CVehicle::operator new(size_t nSize)
{
    return CPools::GetVehiclePool().New();
}

void *CVehicle::operator new(size_t nSize, int32 index)
{
    return CPools::GetVehiclePool().New(index);
}

void CVehicle::operator delete(void *pVoid)
{
    CPools::GetVehiclePool().Delete((CVehicle *)pVoid);
}

void CVehicle::operator delete(void *pVoid, int32 index)
{
    CPools::GetVehiclePool().Delete((CVehicle *)pVoid);
}

void CVehicle::DeleteRwObject()
{
    SetRemapTexDictionary(NULL);
    RemoveAllUpgrades();
    CEntity::DeleteRwObject();
}

int32 CVehicle::GetRemapIndex()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    for (int32 i = 0; i < pModelInfo->GetNumRemaps(); i++)
    {
        if (pModelInfo->GetRemapTxdIndex(i) == m_remapTxdName)
            return i;
    }

    return -1;
}

void CVehicle::SetRemapTexDictionary(const char *name)
{
    if (name != m_remapTxdName)
    {
        if (name == NULL)
        {
            m_pRemapTexture = NULL;
            m_remapTxdName = NULL;
        }
        m_newRemapTxdName = name;
    }
}

void CVehicle::SetRemap(int32 index)
{
    const char *txdName;

    if (index == -1)
        SetRemapTexDictionary(NULL);
    else
    {
        txdName = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetRemapTxdIndex(index);
        SetRemapTexDictionary(txdName);
    }
}

void CVehicle::SetCollisionLighting(uint8 light)
{
    for (int32 i = 0; i < 4; i++)
        m_storedCollisionLighting[i] = light;
}

void CVehicle::UpdateLightingFromStoredPolys()
{
    m_storedCollisionLighting[0] = StoredCollPolys[0].lighting;
    m_storedCollisionLighting[1] = StoredCollPolys[0].lighting;
    m_storedCollisionLighting[2] = StoredCollPolys[1].lighting;
    m_storedCollisionLighting[3] = StoredCollPolys[1].lighting;
}

void CVehicle::CalculateLightingFromCollision()
{
    float lighting = 0.0f;
    float wheelLighting;
    for (int32 i = 0; i < 4; i++)
    {
        wheelLighting = CColTriangle::CalculateLighting(m_storedCollisionLighting[i], 0.5f);
        lighting += wheelLighting;
    }
    m_lightingFromCollision = lighting * 0.25f;
}

void CVehicle::PreRender()
{
    if (m_baseVehicleType != VEHICLE_TYPE_TRAIN)
        CalculateLightingFromCollision();

    PreRenderDriverAndPassengers();

    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
    if (pBaseModel->GetNum2dEffects() != 0)
        ProcessLightsForEntity();

    m_bLightOnFR = false;
    m_bLightOnFL = false;
    m_bLightOnRR = false;
    m_bLightOnRL = false;

    float envMapCoeff = GetLightingFromCol(false) * 0.4f;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    pModelInfo->SetEnvMapCoeff(envMapCoeff);
}

void CVehicle::SetupRender()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile *pAutomobile = (CAutomobile *)this;
        pAutomobile->CustomCarPlate_BeforeRenderingStart(pModelInfo);
    }

    if (m_newRemapTxdName)
    {
        if (m_pRemapTexture)
        {
            m_pRemapTexture = NULL;
        }
        m_remapTxdName = m_newRemapTxdName;
        m_newRemapTxdName = NULL;
        m_pRemapTexture = RwTextureRead(m_remapTxdName, NULL);
        if (!m_nVehicleFlags.bDontSetColourWhenRemapping)
            m_colour1 = 1;
    }
    else
    {
        m_nVehicleFlags.bDontSetColourWhenRemapping = false;
    }

    pModelInfo->SetVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4);
    CVehicleModelInfo::SetupLightFlags(this);
    CVehicleModelInfo::SetRemapTexture(m_pRemapTexture);
    CVehicleModelInfo::SetEditableMaterials((RpClump *)GetRwObject());
}

void CVehicle::ResetAfterRender()
{
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    CVehicleModelInfo::ResetEditableMaterials((RpClump *)GetRwObject());

    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
        CAutomobile *pAutomobile = (CAutomobile *)this;
        pAutomobile->CustomCarPlate_AfterRenderingStop(pModelInfo);
    }
}

float carLodLerp = -1.0f;

void CVehicle::Render()
{
    if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_SPHEREMAP)
        return;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    if (g_fx.GetFxQuality() >= FX_QUALITY_MEDIUM)
    {
        CCarFXRenderer::RemapDirt(pModelInfo, GetBodyDirtLevelUInt8());
    }

    if (MobileSettings::Get(MS_Visuals))
    {
        float dist = (TheCamera.GetPosition() - GetPosition()).Magnitude();
        switch (MobileSettings::Get(MS_Visuals))
        {
        case 1:
            carLodLerp = (dist - 5.0f) / 5.0f;
            break;
        case 2:
            carLodLerp = (dist - 10.0f) / 20.0f;
            break;
        case 3:
            carLodLerp = (dist - 20.0f) / 30.0f;
            break;
        }
    }
    else
        carLodLerp = 0.0f;

    CEntity::Render();
}
void CVehicle::SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                              bool &bSkipCol, bool &bForceBuildingCol, bool &bForceSoftCol)
{
    if (pPhysical->GetIsTypePed() && ((CPed *)pPhysical)->m_nPedFlags.bKnockedOffBike &&
        ((CPed *)pPhysical)->m_pMyVehicle == this)
    {
        bSkipTestEntirely = true;
    }
    else if (m_nPhysicalFlags.bFlyer && GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE &&
             pPhysical->DoesNotCollideWithFlyers())
    {
        bSkipTestEntirely = true;
    }
    else if (m_pNOCollisionVehicle == pPhysical || pPhysical->m_pNOCollisionVehicle == this)
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_pAttachToEntity == pPhysical)
    {
        bSkipCol = true;
    }
    else if (pPhysical->m_pAttachToEntity == this)
    {
        bSkipTestEntirely = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_nPhysicalFlags.bInfiniteMass && pPhysical->m_nPhysicalFlags.bInfiniteMass)
    {
        bSkipTestEntirely = true;
    }
    else if (GetIsStuck() && pPhysical->GetIsTypeVehicle() && pPhysical->m_nPhysicalFlags.bInfiniteMass &&
             !pPhysical->m_nPhysicalFlags.bInfiniteMassFixed)
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->m_nPhysicalFlags.bDoorPhysics || pPhysical->m_nPhysicalFlags.bHangingPhysics ||
             pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (bDoingShift)
            bSkipCol = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;
    }
    else if (pPhysical->GetIsTypeObject())
    {
        CObject *pObject = (CObject *)pPhysical;

        if (pObject->m_nObjectFlags.bLampPostCollision && pObject->GetMatrix().GetUp().z < 0.66f)
        {
            bSkipTestEntirely = true;
            pObject->m_pNOCollisionVehicle = this;
        }
        else if (pObject->GetModelIndex() >= 374 && pObject->GetModelIndex() <= 381)
        {
            bSkipTestEntirely = true;
        }
        else if (pObject->ObjectCreatedBy == TEMP_OBJECT || pObject->m_nObjectFlags.bHasExploded ||
                 !pObject->GetIsStatic())
        {
            if (GetModelIndex() == MODEL_DUMPER || GetModelIndex() == MODEL_FORKLIFT || GetModelIndex() == MODEL_DOZER)
            {
                if (GetIsStuck() || pObject->GetIsStuck())
                    bForceSoftCol = true;
            }
            else if (pObject->m_nCollisionDamageEffect < D_EFFECT_SMASH_COMPLETELY &&
                     GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
            {
                CColModel &objCol = pObject->GetColModel();
                if (objCol.GetBoundBoxMax().x < 1.0f && objCol.GetBoundBoxMax().y < 1.0f &&
                    objCol.GetBoundBoxMax().z < 1.0f)
                {
                    CMatrix matInv;
                    CVector vecCentre = objCol.GetBoundBoxMax() - objCol.GetBoundBoxMin();
                    vecCentre = pObject->GetMatrix() * vecCentre;
                    if (GetPosition().z > vecCentre.z)
                        bSkipCol = true;
                    else
                    {
                        matInv = Invert(GetMatrix(), matInv);
                        if ((matInv * vecCentre).z < 0.0f)
                            bSkipCol = true;
                    }
                }
            }
        }

        if (!bSkipCol && !bSkipTestEntirely && !bForceSoftCol && pObject->GetIsStuck())
            bForceBuildingCol = true;
    }
    else if (pPhysical->GetModelIndex() == MODEL_RCBANDIT || pPhysical->GetModelIndex() == MODEL_RCTIGER ||
             pPhysical->GetModelIndex() == MODEL_RCCAM ||
             ((GetModelIndex() == MODEL_RCBANDIT || GetModelIndex() == MODEL_RCTIGER ||
               GetModelIndex() == MODEL_RCCAM) &&
              (pPhysical->GetIsTypeVehicle() || pPhysical->GetIsTypePed())))
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_pTowingVehicle == pPhysical || m_pVehicleBeingTowed == pPhysical)
    {
        m_nPhysicalFlags.bSkipLineCol = true;
        bForceSoftCol = true;
    }
    else if (pPhysical->GetIsStuck())
    {
        bForceBuildingCol = true;
    }
}

uint8 CVehicle::SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed, bool &bDoPreCheckAtHalfSpeed)
{
    uint8 nNumChecks = 1;
    if (m_nPhysicalFlags.bInfiniteMass)
        return nNumChecks;

    float fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr();
    fStepDistSqr = CTimer::GetTimeStep() * (CTimer::GetTimeStep() * fStepDistSqr);
    if (fStepDistSqr >= 0.4f * 0.4f)
    {
        float fStepDist = CMaths::Sqrt(fStepDistSqr);
        if (TreatAsPlayerForCollisions())
        {
            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                nNumChecks = CMaths::Ceil(fStepDist / 0.15f);
            else
                nNumChecks = CMaths::Ceil(fStepDist / 0.2f);
        }
        else
        {
            if (fStepDistSqr > 2.0f * 0.4f * 0.4f)
                nNumChecks = CMaths::Ceil(fStepDist / 0.3f);
            else
                nNumChecks = CMaths::Ceil(fStepDist / 0.4f);
        }

        {
            CColModel &CarCol = GetColModel();
            float fDivisor = CTimer::GetTimeStep() * CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) /
                             (CarCol.GetBoundBoxMax().y - CarCol.GetBoundBoxMin().y);
            fDivisor =
                MAX(fDivisor, CTimer::GetTimeStep() * CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetRight())) /
                                  (CarCol.GetBoundBoxMax().x - CarCol.GetBoundBoxMin().x));
            fDivisor =
                MAX(fDivisor, CTimer::GetTimeStep() * CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetUp())) /
                                  (CarCol.GetBoundBoxMax().z - CarCol.GetBoundBoxMin().z));

            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                fDivisor *= 1.5f;

            if (fDivisor < 1.0f)
                bDoPreCheckAtFullSpeed = true;
            else if (fDivisor < 2.0f)
                bDoPreCheckAtHalfSpeed = true;
        }
    }
    return nNumChecks;
}

eVehicleAppearance CVehicle::GetVehicleAppearance() const
{
    switch (pHandling->mFlags & (MF_IS_BIKE | MF_IS_HELI | MF_IS_PLANE | MF_IS_BOAT))
    {
    case 0:
        return APR_CAR;
    case MF_IS_BIKE:
        return APR_BIKE;
    case MF_IS_HELI:
        return APR_HELI;
    case MF_IS_PLANE:
        return APR_PLANE;
    case MF_IS_BOAT:
        return APR_BOAT;
    }
    return APR_UNKNOWN;
}

void CVehicle::SetModelIndex(uint32 index)
{
    CEntity::SetModelIndex(index);

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(index);

    CustomCarPlate_TextureCreate(pModelInfo);
    CVehicleModelInfo::GetComponentsUsed(m_comp1, m_comp2);

    m_nMaxPassengers = CVehicleModelInfo::GetMaximumNumberOfPassengersFromNumberOfDoors(index);

    // the RC vehicles (rcbandit, rcbaron, rcraider, rcgoblin, rctiger)
    if (GetModelIndex() == MODEL_RCBANDIT || GetModelIndex() == MODEL_RCBARON || GetModelIndex() == MODEL_RCRAIDER ||
        GetModelIndex() == MODEL_RCTIGER || GetModelIndex() == MODEL_RCGOBLIN)
    {
        m_nVehicleFlags.bIsRCVehicle = true;
    }
    else
    {
        m_nVehicleFlags.bIsRCVehicle = false;
    }

    switch (GetModelIndex())
    {
    case MODEL_RUSTLER:
    case MODEL_STUNT:
        m_SelectedWeapon = SELECTEDWEAPON_GUNS;
        break;
    case MODEL_BEAGLE:
        m_SelectedWeapon = SELECTEDWEAPON_BOMBS;
        break;
    case MODEL_HYDRA:
    case MODEL_TORNADO:
        m_SelectedWeapon = SELECTEDWEAPON_HSMISSILES;
        break;
    }
}

bool8 CVehicle::CustomCarPlate_TextureCreate(CVehicleModelInfo *pModelInfo)
{
    pCustomPlateTexture = NULL;
    if (pModelInfo->CustomCarPlatingAvailable())
    {
        char *pPlateText = pModelInfo->GetCustomCarPlateText();
        if (pPlateText)
        {
            // a plate text set up for this model (a script's custom plate): render it once, then go back to the default
            const uint8 carplateDesign = pModelInfo->GetCustomCarPlateDesign();
            RwTexture *pTex = CCustomCarPlateMgr::CreatePlateTexture(pPlateText, carplateDesign);
            pCustomPlateTexture = pTex;
            pModelInfo->SetCustomCarPlateText(NULL);
            pModelInfo->SetCustomCarPlateDesign(CARPLATE_DESIGN_DEFAULT);
        }
        else
        {
            RwTexture *pTex = RpMaterialGetTexture(pModelInfo->pCustomPlateMaterial);
            RwTextureAddRef(pTex);
            pCustomPlateTexture = pTex;
        }
        return true;
    }
    return false;
}

void CVehicle::CustomCarPlate_TextureDestroy()
{
    if (pCustomPlateTexture)
    {
        RwTextureDestroy(pCustomPlateTexture);
        pCustomPlateTexture = NULL;
    }
}

Bool8 CVehicle::CanBeDeleted() const
{
    UInt16 passenger_loop;

    if (m_nNumGettingIn != 0)
        return false;
    if (m_nGettingOutFlags != 0)
        return false;

    if (pDriver && (pDriver->GetCharCreatedBy() == MISSION_CHAR ||
                    (pDriver->GetPedState() != PED_DRIVING && pDriver->GetPedState() != PED_DEAD)))
        return false;

    for (passenger_loop = 0; passenger_loop < 8; passenger_loop++)
    {
        if (pPassengers[passenger_loop] && (pPassengers[passenger_loop]->GetCharCreatedBy() == MISSION_CHAR ||
                                            (pPassengers[passenger_loop]->GetPedState() != PED_DRIVING &&
                                             pPassengers[passenger_loop]->GetPedState() != PED_DEAD)))
            return false;
    }

    // the cases that return true are needed: without them LLVM duplicates the false exit
    switch (VehicleCreatedBy)
    {
    case 1:
        return true;
    case 2:
        return false;
    case 3:
        return true;
    case 4:
        return false;
    }
    return true;
}

float CVehicle::ProcessWheelRotation(tWheelState WheelState, const CVector &vecForward, const CVector &WheelSpeed,
                                     float fRadius)
{
    float WheelPitchIncrement;
    if (WheelState == WS_SPINNING)
        WheelPitchIncrement = -1.1f;
    else if (WheelState == WS_LOCKED)
        WheelPitchIncrement = 0.0f;
    else
        WheelPitchIncrement = -DotProduct(WheelSpeed, vecForward) / fRadius;

    return WheelPitchIncrement;
}

float fBurstTyreMod = 0.13f;
float fBurstSpeedMax = 0.3f;
float CAR_NOS_EXTRA_SKID_LOSS = 0.9f;
float WS_TRAC_FRAC_LIMIT = 0.3f;
float WS_ALREADY_SPINNING_LOSS = 0.2f;

void CVehicle::ProcessWheel(CVector &vecForward, CVector &vecRight, CVector &vecSpeed, CVector &vecOffset,
                            int32 nNoOfContactWheels, float fDriveAcceleration, float fDriveDeceleration,
                            float fAdhesiveLimit, char WheelNum, float *pWheelPitchIncrement, tWheelState *pWheelState,
                            uint16 nWheelDamage)
{
    static bool bAlreadySkidding = false;
    static bool bBraking = false;
    static bool bDriving = false;
    float fStopSpeedAlongForward = 0.0f, fStopSpeedAlongRight = 0.0f;

    float fSpeedAlongForward = DotProduct(vecSpeed, vecForward);

    bBraking = fDriveDeceleration != 0.0f;

    bDriving = !bBraking && fDriveAcceleration != 0.0f;

    fAdhesiveLimit *= CTimer::GetTimeStep();

    if (*pWheelState != WS_ROLLING)
    {
        bAlreadySkidding = true;
        fAdhesiveLimit *= pHandling->fTractionLoss;
        if (*pWheelState == WS_SPINNING && (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE))
        {
            fAdhesiveLimit *= 1.0f - CMaths::Abs(m_fGasPedal) * WS_ALREADY_SPINNING_LOSS;
        }
    }

    *pWheelState = WS_ROLLING;

    float fSpeedAlongRight = DotProduct(vecSpeed, vecRight);
    if (fSpeedAlongRight != 0.0f)
    {
        fStopSpeedAlongRight = -fSpeedAlongRight / nNoOfContactWheels;

        if (nWheelDamage == 1)
            fStopSpeedAlongRight += MIN(fSpeedAlongForward, fBurstSpeedMax) *
                                    CGeneral::GetRandomNumberInRange(-fBurstTyreMod, fBurstTyreMod);
    }
    else
        fStopSpeedAlongRight = 0.0f;

    if (bDriving)
    {
        fStopSpeedAlongForward = fDriveAcceleration;

        if (fStopSpeedAlongRight > 0.0f)
        {
            if (fStopSpeedAlongRight > fAdhesiveLimit)
                fStopSpeedAlongRight = fAdhesiveLimit;
        }
        else
        {
            if (fStopSpeedAlongRight < -fAdhesiveLimit)
                fStopSpeedAlongRight = -fAdhesiveLimit;
        }
    }
    else if (fSpeedAlongForward != 0.0f)
    {
        fStopSpeedAlongForward = -fSpeedAlongForward / nNoOfContactWheels;

        if (!bBraking && CMaths::Abs(GetGasPedal()) < 0.01f)
        {
            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.6f / (pHandling->fMass + 200.0f);
            else if (GetVehicleType() == VEHICLE_TYPE_PLANE)
                fDriveDeceleration = 0.0f;
            else if (pHandling->fMass < 500.0f)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.1f / pHandling->fMass;
            else if (GetModelIndex() == MODEL_RCBANDIT)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.2f / pHandling->fMass;
            else
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction / pHandling->fMass;
        }

        if (fDriveDeceleration <= fAdhesiveLimit)
        {
            if (fStopSpeedAlongForward > 0.0f)
            {
                if (fStopSpeedAlongForward > fDriveDeceleration)
                    fStopSpeedAlongForward = fDriveDeceleration;
            }
            else
            {
                if (fStopSpeedAlongForward < -fDriveDeceleration)
                    fStopSpeedAlongForward = -fDriveDeceleration;
            }
        }
        else
        {
            if (CMaths::Abs(fSpeedAlongForward) > 0.005f)
                *pWheelState = WS_LOCKED;
        }
    }
    else
        fStopSpeedAlongForward = 0.0f;

    float fAdhesiveLimitSqr = CMaths::Sqr(fAdhesiveLimit);
    float fMagnitudeSqr = CMaths::Sqr(fStopSpeedAlongRight) + CMaths::Sqr(fStopSpeedAlongForward);

    if (fMagnitudeSqr > fAdhesiveLimitSqr)
    {
        if (*pWheelState != WS_LOCKED)
        {
            float fSpinupLimit = WS_TRAC_FRAC_LIMIT;
            if (fSpeedAlongForward > 0.15f && (WheelNum == 0 || WheelNum == 2))
                fSpinupLimit *= 2.0f;

            if (bDriving && CMaths::Abs(fStopSpeedAlongForward) > fAdhesiveLimit * fSpinupLimit)
                *pWheelState = WS_SPINNING;
            else
                *pWheelState = WS_SKIDDING;
        }

        float fPercentageUsed = pHandling->fTractionLoss;
        if (bAlreadySkidding)
            fPercentageUsed = 1.0f;
        else if (*pWheelState == WS_SPINNING && (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE))
            fPercentageUsed *= 1.0f - CMaths::Abs(m_fGasPedal) * WS_ALREADY_SPINNING_LOSS;

        float fMagnitude = fAdhesiveLimit / CMaths::Sqrt(fMagnitudeSqr) * fPercentageUsed;
        fStopSpeedAlongForward *= fMagnitude;
        fStopSpeedAlongRight *= fMagnitude;
    }

    if (fStopSpeedAlongRight != 0.0f || fStopSpeedAlongForward != 0.0f)
    {
        CVector vecSpeed = vecRight * fStopSpeedAlongRight + vecForward * fStopSpeedAlongForward;
        CVector vecRotSpeed = vecSpeed;
        bool bUseAltRotSpeed = false;

        if (pHandling->fSuspensionAntiDive > 0.0f)
        {
            if (bBraking)
            {
                bUseAltRotSpeed = true;
                vecRotSpeed -= fStopSpeedAlongForward * (vecForward * pHandling->fSuspensionAntiDive);
            }
            else if (bDriving)
            {
                bUseAltRotSpeed = true;
                vecRotSpeed -= fStopSpeedAlongForward * (vecForward * (pHandling->fSuspensionAntiDive * 0.5f));
            }
        }

        CVector vecNormalisedSpeed = vecSpeed;
        CVector vecNormalisedRotSpeed = vecRotSpeed;

        float fSpeedAlongNormal = vecSpeed.Magnitude();
        float fRotSpeedAlongNormal = fSpeedAlongNormal;
        if (bUseAltRotSpeed)
            fRotSpeedAlongNormal = vecRotSpeed.Magnitude();

        if (fSpeedAlongNormal > 0.0f)
            vecNormalisedSpeed = vecNormalisedSpeed / fSpeedAlongNormal;
        else
            vecNormalisedSpeed.x = 1.0f;

        if (!bUseAltRotSpeed)
            vecNormalisedRotSpeed = vecNormalisedSpeed;
        else if (fRotSpeedAlongNormal <= 0.0f)
            vecNormalisedRotSpeed.x = 1.0f;
        else
            vecNormalisedRotSpeed = vecNormalisedRotSpeed / fRotSpeedAlongNormal;

        float fMass = m_fMass;
        float fMassRot =
            1.0f / (1.0f / fMass + CrossProduct(vecOffset, vecNormalisedRotSpeed).MagnitudeSqr() / m_fTurnMass);

        float fImpulseMagnitude = fSpeedAlongNormal * fMass;
        float fImpulseMagnitudeRot = fRotSpeedAlongNormal * fMassRot;

        CVector vecForce = vecNormalisedSpeed * fImpulseMagnitude;
        CVector vecForceRot = vecNormalisedRotSpeed * fImpulseMagnitudeRot;

        ApplyMoveForce(vecForce);
        ApplyTurnForce(vecForceRot, vecOffset);
    }
}

float fBurstBikeTyreMod = 0.05f;
float fBurstBikeSpeedMax = 0.12f;
float fTweakBikeWheelTurnForce = 2.0f;

void CVehicle::ProcessBikeWheel(CVector &vecForward, CVector &vecRight, CVector &vecSpeed, CVector &vecOffset,
                                int32 nNoOfContactWheels, float fDriveAcceleration, float fDriveDeceleration,
                                float fAdhesiveLimit, float fSideAdhesiveMult, char WheelNum,
                                float *pWheelPitchIncrement, tWheelState *pWheelState, eBikeWheelSpecial WheelSp,
                                uint16 nWheelDamage)
{
    static bool bAlreadySkidding = false;
    static bool bBraking = false;
    static bool bDriving = false;
    static bool bReversing = false;
    float fStopSpeedAlongForward = 0.0f, fStopSpeedAlongRight = 0.0f;

    float fSpeedAlongForward = DotProduct(vecSpeed, vecForward);

    bBraking = fDriveDeceleration != 0.0f;

    if (bBraking)
    {
        bDriving = false;
        bReversing = false;
    }
    else
    {
        bDriving = fDriveAcceleration != 0.0f;
        bReversing = fDriveAcceleration < 0.0f;
    }

    if (*pWheelState != WS_ROLLING)
        bAlreadySkidding = true;

    *pWheelState = WS_ROLLING;

    fAdhesiveLimit *= CTimer::GetTimeStep();
    if (bAlreadySkidding)
        fAdhesiveLimit *= pHandling->fTractionLoss;

    float fSpeedAlongRight;
    if (WheelSp == BIKE_WHEEL_F_SLIP || WheelSp == BIKE_WHEEL_R_SLIP)
        fSpeedAlongRight = 0.0f;
    else
        fSpeedAlongRight = DotProduct(vecSpeed, vecRight);

    if (fSpeedAlongRight != 0.0f)
    {
        fStopSpeedAlongRight = -fSpeedAlongRight / nNoOfContactWheels;

        if (nWheelDamage == 1)
            fStopSpeedAlongRight += MIN(fSpeedAlongForward, fBurstBikeSpeedMax) *
                                    CGeneral::GetRandomNumberInRange(-fBurstBikeTyreMod, fBurstBikeTyreMod);
    }
    else
        fStopSpeedAlongRight = 0.0f;

    if (bDriving)
    {
        fStopSpeedAlongForward = fDriveAcceleration;

        if (fStopSpeedAlongRight > 0.0f)
        {
            if (fStopSpeedAlongRight > fAdhesiveLimit)
                fStopSpeedAlongRight = fAdhesiveLimit;
        }
        else
        {
            if (fStopSpeedAlongRight < -fAdhesiveLimit)
                fStopSpeedAlongRight = -fAdhesiveLimit;
        }
    }
    else if (fSpeedAlongForward != 0.0f)
    {
        fStopSpeedAlongForward = -fSpeedAlongForward / nNoOfContactWheels;

        if (!bBraking && ABS(GetGasPedal()) < 0.01f)
        {
            if (fStopSpeedAlongForward < 0.05f && fStopSpeedAlongForward > -0.05f &&
                GetVehicleType() == VEHICLE_TYPE_BMX)
            {
                if (!pDriver || !CPad::GetPad(0)->GetAccelerate())
                    fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.5f / (pHandling->fMass + 200.0f);
            }
            else if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.6f / (pHandling->fMass + 200.0f);
            else if (pHandling->fMass < 500.0f)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.2f / pHandling->fMass;
            else if (GetModelIndex() == MODEL_RCBANDIT)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.2f / pHandling->fMass;
            else
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction / pHandling->fMass;
        }

        if (fDriveDeceleration <= fAdhesiveLimit)
        {
            if (fStopSpeedAlongForward > 0.0f)
            {
                if (fStopSpeedAlongForward > fDriveDeceleration)
                    fStopSpeedAlongForward = fDriveDeceleration;
            }
            else
            {
                if (fStopSpeedAlongForward < -fDriveDeceleration)
                    fStopSpeedAlongForward = -fDriveDeceleration;
            }
        }
        else
        {
            if (CMaths::Abs(fSpeedAlongForward) > 0.005f)
                *pWheelState = WS_LOCKED;
        }
    }
    else
        fStopSpeedAlongForward = 0.0f;

    float fAdhesiveLimitSqr = CMaths::Sqr(fAdhesiveLimit);
    float fMagnitudeSqr = CMaths::Sqr(fStopSpeedAlongRight) + CMaths::Sqr(fStopSpeedAlongForward);

    if (fMagnitudeSqr > fAdhesiveLimitSqr)
    {
        if (*pWheelState != WS_LOCKED)
        {
            if (bDriving && fSpeedAlongForward < 0.1f)
                *pWheelState = WS_SPINNING;
            else
                *pWheelState = WS_SKIDDING;
        }

        float fPercentageUsed = pHandling->fTractionLoss;
        if (bAlreadySkidding)
            fPercentageUsed = 1.0f;

        float fMagnitude = fAdhesiveLimit / CMaths::Sqrt(fMagnitudeSqr) * fPercentageUsed;
        fStopSpeedAlongForward *= fMagnitude;
        fStopSpeedAlongRight *= fMagnitude;

        if (fSideAdhesiveMult < 1.0f)
            fStopSpeedAlongRight *= fSideAdhesiveMult;
    }
    else if (fSideAdhesiveMult < 1.0f)
    {
        if (!bAlreadySkidding)
            fSideAdhesiveMult *= pHandling->fTractionLoss;

        if (fMagnitudeSqr > fAdhesiveLimitSqr * fSideAdhesiveMult * fSideAdhesiveMult)
        {
            float fMagnitude = fAdhesiveLimit * fSideAdhesiveMult / CMaths::Sqrt(fMagnitudeSqr);
            fStopSpeedAlongRight *= fMagnitude;
        }
    }

    if (fStopSpeedAlongRight != 0.0f || fStopSpeedAlongForward != 0.0f)
    {
        CVector vecSpeed = vecRight * fStopSpeedAlongRight + vecForward * fStopSpeedAlongForward;
        CVector vecNormalisedSpeed = vecSpeed;
        vecNormalisedSpeed.Normalise();

        float fSpeedAlongNormal = vecSpeed.Magnitude();

        float fMass = m_fMass;
        float fMassRot =
            1.0f / (1.0f / fMass + CrossProduct(vecOffset, vecNormalisedSpeed).MagnitudeSqr() / m_fTurnMass);

        float fImpulseMagnitude = fSpeedAlongNormal * fMass;
        float fImpulseMagnitudeRot = fSpeedAlongNormal * fMassRot;

        CVector vecForce = vecNormalisedSpeed * fImpulseMagnitude;
        CVector vecForceRot = vecNormalisedSpeed * fImpulseMagnitudeRot;

        ApplyMoveForce(vecForce);

        float fRightForce = DotProduct(vecForceRot, GetMatrix().GetRight());
        float fRightOffset = DotProduct(GetMatrix().GetRight(), vecOffset);
        float fForwardOffset = DotProduct(vecOffset, GetMatrix().GetForward());

        if (WheelNum != 1 || (!bBraking && !bReversing))
            ApplyTurnForce(fTweakBikeWheelTurnForce * (vecForceRot - fRightForce * GetMatrix().GetRight()),
                           vecOffset - fRightOffset * GetMatrix().GetRight());

        ApplyTurnForce(fRightForce * GetMatrix().GetRight(), fForwardOffset * GetMatrix().GetForward());
    }
}

UInt32 CVehicle::FindTyreNearestPoint(float PointX, float PointY)
{
    UInt32 ReturnVal = 13;  // DWARF: const 13, unused (each branch returns its tyre)
    CVector Diff;
    float DotFront, DotRight;
    Diff.x = PointX - GetPosition().x;
    Diff.y = PointY - GetPosition().y;
    Diff.z = 0.0f;

    DotFront = DotProduct(Diff, GetMatrix().GetForward());
    DotRight = DotProduct(Diff, GetMatrix().GetRight());

    // the tyre's offset from the front left wheel's piece type (BurstTyre's callers add COLPOINT_PIECETYPE_FRONTLEFTWHEEL)
    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        if (DotFront > 0.0f)
            return 0;
        return 2;
    }

    if (DotFront > 0.0f)
    {
        if (DotRight > 0.0f)
            return 1;
        return 0;
    }
    else
    {
        if (DotRight > 0.0f)
            return 3;
        return 2;
    }
}

void CVehicle::ReduceVehicleDamage(float &fDamage)
{
    if (GetStatus() != STATUS_PLAYER)
        return;

    if (CTheScripts::pActiveScripts && !strcmp(CTheScripts::pActiveScripts->ScriptName, "strap3"))
        fDamage *= 0.25f;

    if (CStats::GetPercentageProgress() < 100.0f)
        fDamage *= 0.95f;
    else
        fDamage *= 0.42f;
}

// Two `if (...) return false;` tests (the line table's columns are the first `||` of each condition, 2056:29 and
// 2062:47): the model chain becomes a switch, all but its last compare (2071).
bool CVehicle::CanUseCameraHeightSetting()
{
    if (GetVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (m_nVehicleFlags.bIsVan || m_nVehicleFlags.bIsBus || m_nVehicleFlags.bIsBig)
            return false;
        if (GetModelIndex() == MODEL_FIRETRUK || GetModelIndex() == MODEL_AMBULAN ||
            GetModelIndex() == MODEL_ENFORCER || GetModelIndex() == MODEL_RHINO || GetModelIndex() == MODEL_FBIRANCH ||
            GetModelIndex() == MODEL_FBITRUCK || GetModelIndex() == MODEL_FORKLIFT || GetModelIndex() == MODEL_FIRELA ||
            GetModelIndex() == MODEL_SWATVAN || GetModelIndex() == MODEL_TUG)
            return false;
        return true;
    }
    return false;
}

Bool8 CVehicle::CanVehicleBeDamaged(CEntity *pInflictor, eWeaponType WeaponUsed, Bool8 *pBeingShotAt)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return false;

    if (GetStatus() != STATUS_PLAYER && m_nPhysicalFlags.bOnlyDamagedByPlayer && pInflictor != FindPlayerPed(-1) &&
        pInflictor != FindPlayerVehicle(-1, false))
        return false;

    if (FindPlayerPed(-1) && FindPlayerPed(-1) == pInflictor && FindPlayerPed(-1)->m_pAttachToEntity == this)
        return false;

    *pBeingShotAt = false;
    if (!CanPhysicalBeDamaged(WeaponUsed, pBeingShotAt))
        return false;

    if (*pBeingShotAt && GetStatus() == STATUS_PLAYER && m_nHealth < VEHICLE_HEALTH_ON_FIRE)
        return false;

    return true;
}

void CVehicle::InflictDamage(CEntity *pInflictor, eWeaponType WeaponUsed, float damage, CVector Pos)
{
    Bool8 bBeingShotAt = false;
    float OldHealth;

    if (!CanVehicleBeDamaged(pInflictor, WeaponUsed, &bBeingShotAt))
        return;

    ReduceVehicleDamage(damage);

    if (damage > 10.0f && (pInflictor == FindPlayerPed(-1) || pInflictor == FindPlayerVehicle(-1, false)))
    {
        if (GetStatus() != STATUS_WRECKED)
        {
            CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 2;
            CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 1.0f;
            CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % 20 + 5);
        }
    }

    if (pInflictor && pInflictor->GetIsTypePed() &&
        (GetBaseVehicleType() == VEHICLE_TYPE_CAR || GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
    {
        int32 nHitTyreChance = 0;
        // two case groups set 5: the original's jump table needs four case destinations (with three, LLVM uses bit
        // tests); which weapons share a group is a guess
        switch (WeaponUsed)
        {
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_SHOTGUN:
            nHitTyreChance = 5;
            break;
        case WEAPONTYPE_DESERT_EAGLE:
            nHitTyreChance = 64;
            break;
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_UZI_DRIVEBY:
            nHitTyreChance = 5;
            break;
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
            nHitTyreChance = 10;
            break;
        }

        if (((CPed *)pInflictor)->IsPlayer())
            nHitTyreChance = 0;

        if (((CPed *)pInflictor)->m_pMyVehicle &&
            ((CPed *)pInflictor)->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (nHitTyreChance > 0)
                nHitTyreChance = 1;
        }
        else if (GetModelIndex() == MODEL_COPBIKE && pDriver && pDriver->GetPedType() == PEDTYPE_COP)
        {
            nHitTyreChance = 0;
        }

        if (nHitTyreChance > 0 && !m_nVehicleFlags.bTyresDontBurst &&
            (CGeneral::GetRandomNumber() & 127) < nHitTyreChance)
        {
            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                BurstTyre(FindTyreNearestPoint(Pos.x, Pos.y) + COLPOINT_PIECETYPE_FRONTLEFTWHEEL, false);
            }
            else if (GetVehicleAppearance() == APR_CAR)
            {
                BurstTyre(FindTyreNearestPoint(Pos.x, Pos.y) + COLPOINT_PIECETYPE_FRONTLEFTWHEEL, true);
            }
        }
    }

    if (m_nVehicleFlags.bPetrolTankIsWeakPoint)
    {
        if (pInflictor && bBeingShotAt && pInflictor->GetIsTypePed() && ((CPed *)pInflictor)->IsPlayer())
        {
            CVector petrolCapPosL = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                                        ->GetPosnOnVehicle(VEHICLE_PETROLCAP_POSN);

            if (petrolCapPosL != CVector(0.0f, 0.0f, 0.0f))
            {
                CVector petrolCapPosW = GetMatrix() * petrolCapPosL;
                CVector diff = Pos - petrolCapPosW;

                if (diff.Magnitude() < 0.25f)
                    damage = CMaths::Min(m_nHealth, 1100.0f);
            }
        }
    }

    if ((GetVehicleType() == VEHICLE_TYPE_HELI || GetVehicleType() == VEHICLE_TYPE_PLANE) &&
        !m_nVehicleFlags.bIsRCVehicle)
    {
        if (WeaponUsed != WEAPONTYPE_GRENADE && WeaponUsed != WEAPONTYPE_ROCKET && WeaponUsed != WEAPONTYPE_ROCKET_HS &&
            WeaponUsed != WEAPONTYPE_EXPLOSION)
            damage *= 0.4f;
    }

    if (m_nHealth > 0.0f)
    {
        LastDamagedWeaponType = WeaponUsed;
        if (pInflictor)
        {
            pLastDamageEntity = pInflictor;
            REGREF(pInflictor, &pLastDamageEntity);
        }

        OldHealth = m_nHealth;
        if (m_nHealth > damage)
        {
            m_nHealth -= damage;

            switch (GetStatus())
            {
            case STATUS_PLAYER:
            case STATUS_SIMPLE:
            case STATUS_PHYSICS:
                if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
                {
                    if (pDriver)
                    {
                        CEventVehicleDamageWeapon event(this, pInflictor, WeaponUsed);
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                    }

                    for (int loop = 0; loop < m_nMaxPassengers; loop++)
                    {
                        if (pPassengers[loop])
                        {
                            CEventVehicleDamageWeapon event(this, pInflictor, WeaponUsed);
                            pPassengers[loop]->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                }
                break;
            }

            if (OldHealth >= VEHICLE_HEALTH_ON_FIRE && m_nHealth < VEHICLE_HEALTH_ON_FIRE)
            {
                if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    ((CAutomobile *)this)->Damage.SetEngineStatus(ENGINE_STATUS_ON_FIRE);
                    ((CAutomobile *)this)->pEntityThatSetUsOnFire = pInflictor;
                    if (pInflictor)
                        REGREF(pInflictor, &((CAutomobile *)this)->pEntityThatSetUsOnFire);
                }
            }
        }
        else
        {
            m_nHealth = 0.0f;

            if (pInflictor == FindPlayerPed(-1))
            {
                if (GetVehicleType() == VEHICLE_TYPE_HELI && !m_nVehicleFlags.bIsRCVehicle)
                    CCrime::ReportCrime(CRIME_DESTROY_HELI, this, (CPed *)pInflictor);
                else if (GetVehicleType() == VEHICLE_TYPE_PLANE && !m_nVehicleFlags.bIsRCVehicle)
                    CCrime::ReportCrime(CRIME_DESTROY_PLANE, this, (CPed *)pInflictor);
                else
                    CCrime::ReportCrime(CRIME_DESTROY_VEHICLE, this, (CPed *)pInflictor);
            }

            if (WeaponUsed == WEAPONTYPE_EXPLOSION)
            {
                DelayedExplosion = (CGeneral::GetRandomNumber() & 2047) + 1000;
                pDelayedExplosionInflictor = pInflictor;
                if (pInflictor)
                    REGREF(pInflictor, &pDelayedExplosionInflictor);
            }
            else
            {
                BlowUpCar(pInflictor, false);
            }
        }
    }

    if (GetIsLawEnforcer() && pInflictor == FindPlayerPed(-1))
    {
        FindPlayerPed(-1)->SetWantedLevelNoDrop(1);
    }
}

void CVehicle::ProcessDelayedExplosion()
{
    if (DelayedExplosion)
    {
        UInt32 OldDelayedExplosion = DelayedExplosion;
        UInt32 TimeExpired = CTimer::GetTimeStep() * (1000.0f / 60.0f);

        if (DelayedExplosion <= TimeExpired)
        {
            DelayedExplosion = 0;
        }
        else
        {
            DelayedExplosion -= TimeExpired;
        }

        if (DelayedExplosion == 0)
        {
            BlowUpCar(pDelayedExplosionInflictor, false);
        }
    }
}

bool CVehicle::AddPassenger(CPed *pPed)
{
    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ApplyTurnForce(-0.02f * pPed->m_fMass * GetMatrix().GetUp(), -0.1f * GetMatrix().GetForward());
    else
        ApplyTurnForce(0.0f, 0.0f, -0.2f * pPed->m_fMass,
                       pPed->GetMatrix().GetTranslate().x - GetMatrix().GetTranslate().x,
                       pPed->GetMatrix().GetTranslate().y - GetMatrix().GetTranslate().y, 0.0f);

    for (int i = 0; i < m_nMaxPassengers; i++)
    {
        if (pPassengers[i] == NULL)
        {
            pPassengers[i] = pPed;
            REGREF(pPassengers[i], (CEntity **)&pPassengers[i]);
            m_nNumPassengers++;
            return true;
        }
    }
    return false;
}

bool CVehicle::AddPassenger(CPed *pPed, uint8 nSeat)
{
    if (m_nVehicleFlags.bIsBus)
        return AddPassenger(pPed);

    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ApplyTurnForce(-0.02f * pPed->m_fMass * GetMatrix().GetUp(), -0.1f * GetMatrix().GetForward());
    else
        ApplyTurnForce(0.0f, 0.0f, -0.2f * pPed->m_fMass,
                       pPed->GetMatrix().GetTranslate().x - GetMatrix().GetTranslate().x,
                       pPed->GetMatrix().GetTranslate().y - GetMatrix().GetTranslate().y, 0.0f);

    if (nSeat < m_nMaxPassengers && pPassengers[nSeat] == NULL)
    {
        pPassengers[nSeat] = pPed;
        REGREF(pPassengers[nSeat], (CEntity **)&pPassengers[nSeat]);
        m_nNumPassengers++;
        return true;
    }
    return false;
}

void CVehicle::RemovePassenger(CPed *pPed)
{
    if (pPed == NULL)
        return;

    if (GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
    {
        for (int i = 0; i < 8; i++)
        {
            if (pPassengers[i] == pPed)
            {
                pPed->CleanUpOldReference((CEntity **)&pPassengers[i]);
                pPassengers[i] = NULL;
                m_nNumPassengers--;
                return;
            }
        }
    }
    else
    {
        for (int i = 0; i < m_nMaxPassengers; i++)
        {
            if (pPassengers[i] == pPed)
            {
                pPed->CleanUpOldReference((CEntity **)&pPassengers[i]);
                pPassengers[i] = NULL;
                m_nNumPassengers--;
                return;
            }
        }
    }
}

void CVehicle::SetDriver(CPed *pPed)
{
    TIDYREF(pDriver, (CEntity **)&pDriver);
    pDriver = pPed;
    REGREF(pDriver, (CEntity **)&pDriver);

    if (m_nVehicleFlags.bFreebies && pPed == FindPlayerPed(-1))
    {
        m_nVehicleFlags.bFreebies = false;
        switch (GetModelIndex())
        {
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
            CStreaming::RequestModel(MODEL_CHROMEGUN, STRFLAG_DONTDELETE);
            m_nVehicleFlags.bFreebies = true;
            break;
        case MODEL_TAXI:
        case MODEL_CABBIE:
            CWorld::Players[CWorld::PlayerInFocus].Score += 12;
            break;
        case MODEL_AMBULAN:  // ambulance
            CWorld::Players[0].AddHealth(20);
            break;
        case MODEL_ENFORCER:
            pPed->m_nArmour = MAX(pPed->m_nArmour, (float)CWorld::Players[0].MaxArmour);
            break;
        case MODEL_CADDY:
            if (!pPed->IsPlayer() || ((CPlayerPed *)pPed)->DoesPlayerWantNewWeapon(WEAPONTYPE_GOLFCLUB, true))
                CStreaming::RequestModel(MODEL_GOLFCLUB, STRFLAG_DONTDELETE);
            break;
        case MODEL_HOTDOG:
            CStats::IncrementStat(CALORIES, 40.0f);
            break;
        }
    }

    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ApplyMoveForce(-0.02f * pPed->m_fMass * GetMatrix().GetUp());
    else
        ApplyTurnForce(0.0f, 0.0f, -0.02f * pPed->m_fMass,
                       pPed->GetMatrix().GetTranslate().x - GetMatrix().GetTranslate().x,
                       pPed->GetMatrix().GetTranslate().y - GetMatrix().GetTranslate().y, 0.0f);
}

void CVehicle::RemoveDriver(bool bDontTurnOffEngine)
{
    SetStatus(STATUS_ABANDONED);
    if (!bDontTurnOffEngine)
    {
        if (pDriver == NULL || !pDriver->IsPlayer())
            m_nVehicleFlags.bEngineOn = false;
    }

    if (pDriver == FindPlayerPed(-1))
    {
        switch (GetModelIndex())
        {
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
            if (CStreaming::HasModelLoaded(MODEL_CHROMEGUN))
            {
                if (m_nVehicleFlags.bFreebies)
                {
                    if (((CPlayerPed *)pDriver)->DoesPlayerWantNewWeapon(WEAPONTYPE_SHOTGUN, true))
                        pDriver->GiveWeapon(WEAPONTYPE_SHOTGUN, 5, true);
                    else
                        pDriver->GrantAmmo(WEAPONTYPE_SHOTGUN, 5);
                    m_nVehicleFlags.bFreebies = false;
                }
                CStreaming::SetModelIsDeletable(MODEL_CHROMEGUN);
            }
            break;
        case MODEL_CADDY:
            if (CStreaming::HasModelLoaded(MODEL_GOLFCLUB))
            {
                if (((CPlayerPed *)pDriver)->DoesPlayerWantNewWeapon(WEAPONTYPE_GOLFCLUB, true))
                    pDriver->GiveWeapon(WEAPONTYPE_GOLFCLUB, 1, true);
                CStreaming::SetModelIsDeletable(MODEL_GOLFCLUB);
            }
            break;
        }
    }

    TIDYREF(pDriver, (CEntity **)&pDriver);
    pDriver = NULL;
}

CPed *CVehicle::SetUpDriver(Int32 CarRating, bool bMustBeMale, bool bCriminal)
{
    if (pDriver)
        return pDriver;
    if (VehicleCreatedBy != RANDOM_VEHICLE)
        return NULL;
    CPopulation::AddPedInCar(this, true, CarRating, 0, bMustBeMale, bCriminal);
    return pDriver;
}

CPed *CVehicle::SetupPassenger(int32 seat_num, Int32 CarRating, bool bMustBeMale, bool bCriminal)
{
    CPed *pNewPassenger = NULL;

    if (pPassengers[seat_num])
        return pPassengers[seat_num];

    bool bIsTaxi = GetModelIndex() == MODEL_CABBIE || GetModelIndex() == MODEL_TAXI;

    bool bIsLimo = false;
    if (GetModelIndex() == MODEL_STRETCH)
        bIsLimo = true;

    if ((bIsTaxi || bIsLimo) && seat_num == 0)
    {
        RemovePassenger(pPassengers[seat_num]);  // always NULL here (the original passes a constant NULL)
    }
    else
    {
        pNewPassenger = CPopulation::AddPedInCar(this, false, CarRating, seat_num, bMustBeMale, bCriminal);

        const int iModelIndex = pNewPassenger->GetModelIndex();

        if (pNewPassenger->GetPedType() != PEDTYPE_COP && pNewPassenger->GetPedType() != PEDTYPE_MEDIC &&
            pNewPassenger->GetPedType() != PEDTYPE_FIRE &&
            !(pNewPassenger->GetPedType() >= PEDTYPE_GANG1 && pNewPassenger->GetPedType() <= PEDTYPE_GANG10) &&
            !(CarRating >= 14 && CarRating <= 23 && pNewPassenger->GetPedType() == PEDTYPE_CRIMINAL))
        {
            if (pDriver && pDriver->GetModelIndex() == iModelIndex)
            {
                RemovePassenger(pNewPassenger);
                CPopulation::RemovePed(pNewPassenger);
                pNewPassenger = NULL;
            }
            else
            {
                for (int k = 0; k < seat_num; k++)
                {
                    CPed *pk = pPassengers[k];
                    // One condition (line 2711): the model compare sits at the condition's start and the pointer
                    // compare 3 columns on, at the first `&&` (`pk && ...`), as this order gives
                    if (pk && pNewPassenger && pk != pNewPassenger && pk->GetModelIndex() == iModelIndex)
                    {
                        RemovePassenger(pNewPassenger);
                        CPopulation::RemovePed(pNewPassenger);
                        pNewPassenger = NULL;
                    }
                }
            }
        }
    }

    return pNewPassenger;
}

bool CVehicle::IsPassenger(const CPed *pPed) const
{
    int i;

    if (pPed == NULL)
        return false;

    for (i = 0; i < 8; i++)
    {
        if (pPassengers[i] == pPed)
            return true;
    }
    return false;
}

bool CVehicle::IsPassenger(int iModelIndex) const
{
    int i;

    for (i = 0; i < 8; i++)
    {
        if (pPassengers[i] && pPassengers[i]->GetModelIndex() == iModelIndex)
            return true;
    }
    return false;
}

bool CVehicle::IsDriver(const CPed *pPed) const
{
    if (pPed == NULL)
        return false;
    return pDriver == pPed;
}

bool CVehicle::IsDriver(int iModelIndex) const
{
    if (pDriver && pDriver->GetModelIndex() == iModelIndex)
        return true;
    return false;
}

void CVehicle::KillPedsInVehicle()
{
    if (pDriver)
    {
        if (!CGameLogic::IsCoopGameGoingOn())
            CDarkel::RegisterKillByPlayer(pDriver, WEAPONTYPE_EXPLOSION, false, 0);
        CEventVehicleDied event(this);
        pDriver->GetPedIntelligence()->AddEvent(event, false);
    }

    for (Int32 Pass = 0; Pass < m_nMaxPassengers; Pass++)
    {
        if (pPassengers[Pass])
        {
            if (!CGameLogic::IsCoopGameGoingOn())
                CDarkel::RegisterKillByPlayer(pPassengers[Pass], WEAPONTYPE_EXPLOSION, false, 0);
            CEventVehicleDied event(this);
            pPassengers[Pass]->GetPedIntelligence()->AddEvent(event, false);
        }
    }
}

void CVehicle::KillPedsGettingInVehicle()
{
    CPedPool &pool = CPools::GetPedPool();
    int i = pool.GetSize();

    while (i--)
    {
        CPed *pPed = pool.GetSlot(i);
        if (pPed && !pPed->m_nPedFlags.bInVehicle && !pPed->GetUsesCollision())
        {
            CVehicle *pVehicle = NULL;
            CTask *pTask =
                pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
            if (pTask == NULL)
                pTask =
                    pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
            if (pTask)
            {
                CTaskComplexEnterCarAsPassenger *pTaskEnterCar = (CTaskComplexEnterCarAsPassenger *)pTask;
                pVehicle = pTaskEnterCar->GetTargetVehicle();
            }

            if (pVehicle == this)
            {
                CPedDamageResponseCalculator damageResponseCalculator(pPed, 1000.0f, WEAPONTYPE_EXPLOSION,
                                                                      PED_SPHERE_CHEST, false);
                CEventDamage event(pPed, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, 0,
                                   false, pPed->m_nPedFlags.bInVehicle);
                if (event.AffectsPed(pPed))
                    damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
                else
                    event.GetDamageResponseData().SetDamageCalculated();
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
        }
    }
}

Bool8 CVehicle::UsesSiren() const
{
    switch (GetModelIndex())
    {
    case MODEL_FIRETRUK:
    case MODEL_AMBULAN:
    case MODEL_MRWHOOP:
        return true;
    case MODEL_RHINO:
        return false;
    }
    return IsLawEnforcementVehicle();
}

Bool8 CVehicle::IsUpsideDown() const
{
    CVector vCarUp = GetMatrix().GetUp();

    if (vCarUp.z > -0.9f)
        return false;
    return true;
}

Bool8 CVehicle::IsOnItsSide() const
{
    CVector vCarUp = GetMatrix().GetUp();
    CVector vCarRight = GetMatrix().GetRight();

    if (vCarRight.z >= 0.8f || vCarRight.z <= -0.8f)
        return true;
    return false;
}

Bool8 CVehicle::CanPedOpenLocks(const CPed *pEnteringPed) const
{
    if (m_eDoorLockState == CARLOCK_LOCKED || m_eDoorLockState == CARLOCK_LOCKED_PLAYER_INSIDE ||
        m_eDoorLockState == CARLOCK_LOCKED_INITIALLY || m_eDoorLockState == CARLOCK_LOCKED_BUT_CAN_BE_DAMAGED)
        return false;
    if (pEnteringPed->IsPlayer() && m_eDoorLockState == CARLOCK_LOCKOUT_PLAYER_ONLY)
        return false;
    return true;
}

Bool8 CVehicle::CanDoorsBeDamaged() const
{
    if (m_eDoorLockState == CARLOCK_NONE || m_eDoorLockState == CARLOCK_UNLOCKED ||
        m_eDoorLockState == CARLOCK_LOCKED_BUT_CAN_BE_DAMAGED)
        return true;
    return false;
}

bool CVehicle::CanPedEnterCar() const
{
    CVector vecCarUp = GetMatrix().GetUp();

    if (GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
    {
        if (vecCarUp.z <= 0.1f && vecCarUp.z >= -0.1f)
            return false;
    }
    if (m_vecMoveSpeed.MagnitudeSqr() > 0.2f * 0.2f)
        return false;
    if (m_vecTurnSpeed.MagnitudeSqr() > 0.2f * 0.2f)
        return false;
    return true;
}

bool CVehicle::CanPedStepOutCar(bool bIgnoreSpeedCheck) const
{
    CVector vecCarUp = GetMatrix().GetUp();

    if (vecCarUp.z <= 0.1f && vecCarUp.z >= -0.1f)
    {
        if (CMaths::Abs(m_vecMoveSpeed.z) > 0.05f || m_vecMoveSpeed.Magnitude2D() > 0.01f ||
            m_vecTurnSpeed.MagnitudeSqr() > 0.02f * 0.02f)
            return false;
        return true;
    }
    if (GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return true;
    if (!bIgnoreSpeedCheck && (m_vecMoveSpeed.Magnitude2D() > 0.01f || CMaths::Abs(m_vecMoveSpeed.z) > 0.05f))
        return false;
    return m_vecTurnSpeed.MagnitudeSqr() <= 0.02f * 0.02f;
}

bool CVehicle::CanPedJumpOutCar(CPed *pPed) const
{
    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        if (pPassengers[0] && pPassengers[0] != pPed)
            return false;

        float fSpeedSqr = m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y;
        if (fSpeedSqr >= 0.07f)
            return true;
        ((CVehicle *)this)->m_vecTurnSpeed *= 0.9f;
        ((CVehicle *)this)->m_vecMoveSpeed *= 0.9f;
        return false;
    }
    else
    {
        float fSpeedSqr = m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y;
        if (GetVehicleType() == VEHICLE_TYPE_HELI || GetVehicleType() == VEHICLE_TYPE_PLANE ||
            (GetBaseVehicleType() == VEHICLE_TYPE_CAR && GetMatrix().GetUp().z < 0.3f &&
             m_LastCollisionTime > CTimer::GetTimeInMilliseconds() - 1000))
        {
            if (fSpeedSqr >= 0.1f)
                return true;
            if (CanPedStepOutCar(false))
                return false;

            ((CVehicle *)this)->m_vecTurnSpeed *= 0.9f;
            if (0.01f * m_vecMoveSpeed.MagnitudeSqr() > 0.008f * CTimer::GetTimeStep() * 0.008f * CTimer::GetTimeStep())
            {
                ((CVehicle *)this)->m_vecMoveSpeed *= 0.9f;
            }
            else
            {
                float fTempVelMag = CMaths::Sqrt(m_vecMoveSpeed.MagnitudeSqr());
                ((CVehicle *)this)->m_vecMoveSpeed *=
                    CMaths::Max(0.0f, 1.0f - 0.016f * CTimer::GetTimeStep() / fTempVelMag);
            }
            return false;
        }

        if (!(fSpeedSqr < 0.1f || fSpeedSqr > 0.5f))
            return true;
        ((CVehicle *)this)->m_vecTurnSpeed *= 0.9f;
        ((CVehicle *)this)->m_vecMoveSpeed *= 0.9f;
        return false;
    }
}

void CVehicle::ProcessCarAlarm()
{
    if (CarAlarmState == 0 || CarAlarmState == CAR_ALARM_PENDING)
        return;

    if (CarAlarmState < CTimer::GetTimeElapsedInMilliseconds())
    {
        CarAlarmState = 0;
        m_cHorn = 0;
    }
    else
        CarAlarmState -= CTimer::GetTimeElapsedInMilliseconds();
}

bool CVehicle::IsSphereTouchingVehicle(float CenterX, float CenterY, float CenterZ, float Radius)
{
    CVector Delta;
    float RelCoor;

    Delta.x = CenterX - GetPosition().x;
    Delta.y = CenterY - GetPosition().y;
    Delta.z = CenterZ - GetPosition().z;

    CColModel &colModel = GetColModel();

    RelCoor = DotProduct(Delta, GetMatrix().GetRight());
    if (RelCoor < colModel.GetBoundBoxMin().x - Radius)
        return false;
    if (RelCoor > colModel.GetBoundBox().m_vecMax.x + Radius)
        return false;

    RelCoor = DotProduct(Delta, GetMatrix().GetForward());
    if (RelCoor < colModel.GetBoundBoxMin().y - Radius)
        return false;
    if (RelCoor > colModel.GetBoundBox().m_vecMax.y + Radius)
        return false;

    RelCoor = DotProduct(Delta, GetMatrix().GetUp());
    if (RelCoor < colModel.GetBoundBoxMin().z - Radius)
        return false;
    if (RelCoor > colModel.GetBoundBox().m_vecMax.z + Radius)
        return false;

    return true;
}

void DestroyVehicleAndDriverAndPassengers(CVehicle *pVehicle)
{
    Int32 Passenger;

    if (pVehicle->pDriver)
    {
        if (!CGameLogic::IsCoopGameGoingOn())
            CDarkel::RegisterKillByPlayer(pVehicle->pDriver, WEAPONTYPE_UNIDENTIFIED, false, 0);
        pVehicle->pDriver->FlagToDestroyWhenNextProcessed();
    }

    for (Passenger = 0; Passenger < pVehicle->m_nMaxPassengers; Passenger++)
    {
        if (pVehicle->pPassengers[Passenger])
        {
            if (!CGameLogic::IsCoopGameGoingOn())
                CDarkel::RegisterKillByPlayer(pVehicle->pPassengers[Passenger], WEAPONTYPE_UNIDENTIFIED, false, 0);
            pVehicle->pPassengers[Passenger]->FlagToDestroyWhenNextProcessed();
        }
    }

    CWorld::Remove(pVehicle);
    delete pVehicle;
}

bool IsVehiclePointerValid_NotInWorld(CVehicle *pVehicle);

bool IsVehiclePointerValid(CVehicle *pVehicle)
{
    if (!IsVehiclePointerValid_NotInWorld(pVehicle))
        return false;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_FAKE_PLANE)
        return true;
    return pVehicle->m_listEntryInfo.GetHeadPtr() != NULL;
}

bool IsVehiclePointerValid_NotInWorld(CVehicle *pVehicle)
{
    return CPools::GetVehiclePool().IsValidPtr(pVehicle);
}

bool CVehicle::IsVehicleNormal() const
{
    CVehicleModelInfo *pModelInfo;
    bool bResult = false;

    if (pDriver && m_nNumPassengers == 0 && GetStatus() != STATUS_WRECKED)
    {
        pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
        if (pModelInfo->GetVehicleList() != -1)
            bResult = true;
    }
    return bResult;
}

void CVehicle::ChangeLawEnforcerState(Bool8 NewState)
{
    if (NewState)
    {
        if (!m_nVehicleFlags.bIsLawEnforcer)
        {
            m_nVehicleFlags.bIsLawEnforcer = true;
            CCarCtrl::NumLawEnforcerCars++;
        }
    }
    else
    {
        if (m_nVehicleFlags.bIsLawEnforcer)
        {
            m_nVehicleFlags.bIsLawEnforcer = false;
            CCarCtrl::NumLawEnforcerCars--;
        }
    }
}

Bool8 CVehicle::IsLawEnforcementVehicle() const
{
    switch (GetModelIndex())
    {
    case MODEL_ENFORCER:
    case MODEL_PREDATOR:
    case MODEL_RHINO:
    case MODEL_BARRACKS:
    case MODEL_FBIRANCH:
    case MODEL_COPBIKE:
    case MODEL_FBITRUCK:
    case MODEL_COPCARLA:
    case MODEL_COPCARSF:
    case MODEL_COPCARVG:
    case MODEL_COPCARRU:
    case MODEL_SWATVAN:
        return true;
    default:
        return false;
    }
}

bool CVehicle::ShufflePassengersToMakeSpace()
{
    return true;
}

void CVehicle::ExtinguishCarFire()
{
    if (GetStatus() != STATUS_WRECKED)
        m_nHealth = MAX(m_nHealth, 300.0f);

    if (m_pFire)
    {
        m_pFire->m_bCreatedByScript = false;
        m_pFire->Extinguish();
        m_pFire = NULL;
    }

    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (((CAutomobile *)this)->Damage.GetEngineStatus() >= ENGINE_STATUS_ON_FIRE)
            ((CAutomobile *)this)->Damage.SetEngineStatus(ENGINE_STATUS_FIRE_OUT);
        ((CAutomobile *)this)->m_BlowUpTimer = 0.0f;
    }
}

void CVehicle::ActivateBomb()
{
    switch (BombOnBoard)
    {
    case 1:
        BombOnBoard = 4;
        DelayedExplosion = 7000;
        pDelayedExplosionInflictor = FindPlayerPed(-1);
        CGarages::TriggerMessage("GA_12", -1, 3000, -1);
        break;
    case 2:
        BombOnBoard = 5;
        CGarages::TriggerMessage("GA_12", -1, 3000, -1);
        break;
    }
}

void CVehicle::ActivateBombWhenEntered()
{
    if (pDriver)
    {
        if (!m_nVehicleFlags.bDriverLastFrame && BombOnBoard == 5)
        {
            DelayedExplosion = 1000;
            pDelayedExplosionInflictor = pBombOwner;
            if (pDelayedExplosionInflictor)
                REGREF(pDelayedExplosionInflictor, &pDelayedExplosionInflictor);
        }
        m_nVehicleFlags.bDriverLastFrame = true;
    }
    else
        m_nVehicleFlags.bDriverLastFrame = false;
}

bool8 CVehicle::CarHasRoof() const
{
    if (pHandling->mFlags & MF_CONVERTIBLE)
    {
        if (m_comp1 == 0 || m_comp2 == 0)
            return true;
        return false;
    }
    return true;
}

float AUTOGYRO_ROTORSPIN_MULT = 0.006f;
float AUTOGYRO_ROTORSPIN_MULTLIMIT = 0.25f;
float AUTOGYRO_ROTORSPIN_DAMP = 0.997f;
float AUTOGYRO_ROTORLIFT_MULT = 4.5f;
float AUTOGYRO_ROTORLIFT_FALLOFF = 0.75f;
float AUTOGYRO_ROTORTILT_ANGLE = 0.25f;
static TweakFloat PLANE_STALL_ANGLE = 42.0f * PI / 180.0f;

float CVehicle::HeightAboveCeiling(float Height, eFlightModel nType)
{
    if (nType == FLIGHTMODEL_RCPLANE || nType == FLIGHTMODEL_RCHELI)
    {
        if (Height >= 500.0f)
        {
            if (Height < 950.0f)
                return Height - 500.0f;
            else if (Height >= 1500.0f)
                return Height - 1000.0f + 500.0f;
        }
    }
    else if (Height >= 800.0f)
        return Height - 800.0f;

    return -1.0f;
}

// Shapes from the DWARF's locals/inlined calls and the line table's columns (this author writes compact `a*b` and
// `if(`): the dodo case is `vecRudderArm = forward; ... *= -4` and `vecRudderForce = right/up; vecRudderForce *= ...`
// statements, its tail-plane lift is capped at 0.9 * 0.008f * time step * mass; the plane reuses fThrottleControl as the
// thrust (no fThrust local in the DWARF), the Skimmer's in-air test is `GetModelIndex() != 460 || !bIsInWater || ...`
// (columns 47 and 68), the Vortex yaw term is duplicated in both branches of `if(GetModelIndex()==539)` (line 0
// instructions), fRollOffset starts at 1 (a 4-entry phi), the pitch torque negates the pitch term (unary minus), the RC
// plane's form-lift limit is a static float (the DWARF puts it at function scope, before the parameters), and the
// ceiling's wing force is MAX(0.0f, ...) (the original branches on oge). The speed limits assign the squared magnitude
// to fLimitSpeedVals (its DWARF location is the MagnitudeSqr register) and compare with 2.25f and 0.04f (not 0.2f*0.2f,
// which folds to a different float).
void CVehicle::FlyingControl(eFlightModel nType, float fYawControl, float fPitchControl, float fRollControl,
                             float fThrottleControl)
{
    CVehicleModelInfo *pModelInfo;

    if (pFlyingHandling == NULL || CTimer::GetTimeStep() <= 0.0f)
        return;

    CPad *pPad = NULL;
    if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer())
        pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

    CVector vecAirSpeed(0.0f, 0.0f, 0.0f);
    if (VehicleCreatedBy != MISSION_VEHICLE)
        vecAirSpeed -= pFlyingHandling->fWindMult * CWeather::WindDir;

    vecAirSpeed += m_vecMoveSpeed;

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

    switch (nType)
    {
    case FLIGHTMODEL_DODO:
    {
        float fAngleOfAttack = -1.0f * DotProduct(vecAirSpeed, GetMatrix().GetRight()) / vecAirSpeed.Magnitude();

        CVector vecRudderArm = GetMatrix().GetForward();
        float fRudderForceMag = DotProduct(vecAirSpeed, GetMatrix().GetForward());
        fRudderForceMag = fRudderForceMag * (vecAirSpeed.MagnitudeSqr() * fRudderForceMag);
        CVector vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *=
            (fAngleOfAttack * 0.003 + m_fSteerAngle * 0.001) * fRudderForceMag * m_fTurnMass * CTimer::GetTimeStep();
        vecRudderArm *= -4.0f;
        ApplyTurnForce(vecRudderForce, vecRudderArm);

        vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *= fAngleOfAttack * 0.2f * fRudderForceMag * m_fMass * CTimer::GetTimeStep();
        ApplyMoveForce(vecRudderForce);
        ApplyTurnForce(vecRudderForce, 2.0f * GetMatrix().GetUp());

        fAngleOfAttack = -1.0f * DotProduct(vecAirSpeed, GetMatrix().GetUp()) / vecAirSpeed.Magnitude();

        float fTailPlane = 0.0f;
        if (pPad)
            fTailPlane = pPad->GetSteeringUpDown() * -(1.0f / 128.0f) * 0.001f;
        vecRudderForce = GetMatrix().GetUp();
        vecRudderForce *=
            (fAngleOfAttack * 0.002f + fTailPlane) * fRudderForceMag * m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, vecRudderArm);

        fRudderForceMag = (fAngleOfAttack * 3.5 + 0.5) * 0.05 * fRudderForceMag * m_fMass * CTimer::GetTimeStep();
        if ((GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE) &&
            fRudderForceMag > CTimer::GetTimeStep() * 0.008f * m_fMass &&
            HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
            // Capped at 90% of gravity: the original multiplies the double-converted time step by 0.9 * 0.008f folded
            // in double (0.0072000003) and the mass.
            fRudderForceMag = 0.9 * 0.008f * CTimer::GetTimeStep() * m_fMass;
        vecRudderForce = fRudderForceMag * GetMatrix().GetUp();
        vecRudderArm = 2.0f * GetMatrix().GetUp() + vecCOM;
        ApplyMoveForce(vecRudderForce);
        ApplyTurnForce(vecRudderForce, vecRudderArm);

        float fPow = CMaths::Pow(0.9f, CTimer::GetTimeStep());
        m_vecTurnSpeed.y *= fPow;
        break;
    }
    case FLIGHTMODEL_RCPLANE:
    case FLIGHTMODEL_PLANE:
    case FLIGHTMODEL_PLANE_LOWPOWER:
    case FLIGHTMODEL_PLANE_GLIDER:
    {
        if (fYawControl == FLYING_CONTROL_FROM_PAD)
        {
            if (pPad)
                fYawControl = pPad->GetSteeringLeftRight() / 128.0f;
            else
                fYawControl = 0.0f;
        }
        if (fPitchControl == FLYING_CONTROL_FROM_PAD)
        {
            if (pPad)
            {
                fPitchControl = pPad->GetSteeringUpDown() / 128.0f;
                if (CMaths::Abs(pPad->GetCarGunUpDown(false, NULL, 2500.0f, false)) > 1.0f)
                    fPitchControl = -pPad->GetCarGunUpDown(false, NULL, 2500.0f, false) / 128.0f;
            }
            else
                fPitchControl = 0.0f;
        }

        float fJoyTheta = CMaths::ATan2(fPitchControl, fYawControl);
        float fMaxMag = 1.0f;
        if (fJoyTheta > -(PI / 4.0f) && fJoyTheta <= (PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta);
        else if (fJoyTheta > (PI / 4.0f) && fJoyTheta <= (3.0f * PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta - HALFPI);
        else if (fJoyTheta > (3.0f * PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta - PI);
        else if (fJoyTheta <= -(3.0f * PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta + PI);
        else if (fJoyTheta > -(3.0f * PI / 4.0f) && fJoyTheta < -(PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta + HALFPI);
        fYawControl = fYawControl * fMaxMag;
        fPitchControl = fPitchControl * fMaxMag;

        CVector vecRudderArm = GetMatrix().GetForward();
        CVector vecTailOffset = vecRudderArm * GetColModel().GetBoundBoxMin().y;
        float fForwardSpd = DotProduct(vecAirSpeed, vecRudderArm);
        float fForwardSpdSqr = fForwardSpd * fForwardSpd;

        if (nType == FLIGHTMODEL_RCPLANE)
            ApplyMoveForce(CVector(0.0f, 0.0f, 0.004f) * m_fMass * CTimer::GetTimeStep());

        if (fThrottleControl == FLYING_CONTROL_FROM_PAD)
        {
            if (pPad)
                fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;
            else
                fThrottleControl = 0.0f;
        }

        bool bInAir = false;
        if (GetBaseVehicleType() != VEHICLE_TYPE_CAR ||
            (GetModelIndex() != MODEL_VORTEX && ((CAutomobile *)this)->m_aWheelRatios[0] == BILLS_EXTENSION_LIMIT &&
             ((CAutomobile *)this)->m_aWheelRatios[1] == BILLS_EXTENSION_LIMIT &&
             ((CAutomobile *)this)->m_aWheelRatios[2] == BILLS_EXTENSION_LIMIT &&
             ((CAutomobile *)this)->m_aWheelRatios[3] == BILLS_EXTENSION_LIMIT &&
             (GetModelIndex() != MODEL_SKIMMER || !m_nPhysicalFlags.bIsInWater || fForwardSpd > 0.2f ||
              fThrottleControl > 0.0f)))
            bInAir = true;

        if (bInAir || fThrottleControl > 0.0f)
        {
            if (GetModelIndex() == MODEL_VORTEX)
                fThrottleControl = pFlyingHandling->fThrust * fThrottleControl;
            else
                fThrottleControl = pFlyingHandling->fThrust * 0.5f * (fThrottleControl + 1.0f);
            if (fForwardSpd > 0.0f && pFlyingHandling->fThrustFallOff < 1.0f)
            {
                if (pFlyingHandling->fThrustFallOff >= 0.0f)
                    fThrottleControl *= MAX((fForwardSpd - pFlyingHandling->fThrustFallOff) *
                                                    ((fForwardSpd - pFlyingHandling->fThrustFallOff) * -0.65f) +
                                                1.0f,
                                            0.0f);
                else
                    fThrottleControl *= MAX((fForwardSpd + pFlyingHandling->fThrustFallOff) *
                                                    ((fForwardSpd + pFlyingHandling->fThrustFallOff) * -3.0f) +
                                                1.0f,
                                            0.0f);
            }
        }
        else if (fThrottleControl < 0.0f && DotProduct(GetMatrix().GetForward(), m_vecMoveSpeed) < 0.02f)
            fThrottleControl = pFlyingHandling->fThrust * MIN(fThrottleControl + fForwardSpd * -7.76f, 0.0f);
        else
            fThrottleControl = 0.0f;
        if (nType == FLIGHTMODEL_PLANE_LOWPOWER)
            fThrottleControl *= 0.3f;
        else if (nType == FLIGHTMODEL_PLANE_GLIDER)
            fThrottleControl *= 0.1f;

        CVector vecThrust = GetMatrix().GetForward();
        if (GetModelIndex() == MODEL_HYDRA)
        {
            float fNozzleAngle =
                ((CAutomobile *)this)->m_nSuspensionHydraulics * HALFPI / CPlane::HARRIER_NOZZLE_ROTATE_LIMIT;
            vecThrust = CMaths::Cos(fNozzleAngle) * vecThrust + CMaths::Sin(fNozzleAngle) * GetMatrix().GetUp();
        }
        ApplyMoveForce(fThrottleControl * (vecThrust * 0.008f) * m_fMass * CTimer::GetTimeStep());

        float fSideSlipAngle = -DotProduct(vecAirSpeed, GetMatrix().GetRight());
        CVector vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *= pFlyingHandling->fSideSlipMult * fSideSlipAngle * CMaths::Abs(fSideSlipAngle);
        ApplyMoveForce(vecRudderForce * m_fMass * CTimer::GetTimeStep());

        vecRudderForce = GetMatrix().GetRight();
        fSideSlipAngle = -DotProduct(GetSpeed(vecTailOffset), GetMatrix().GetRight());
        if (GetModelIndex() == MODEL_VORTEX)
        {
            float fTempFwdSpd = MAX(fForwardSpd, fThrottleControl);
            if (fForwardSpd <= 0.0f)
                fTempFwdSpd = MIN(fForwardSpd, fThrottleControl);
            vecRudderForce *= (pFlyingHandling->fYawMult * fYawControl * fTempFwdSpd +
                               pFlyingHandling->fYawStabilise * fSideSlipAngle * CMaths::Abs(fSideSlipAngle)) *
                              m_fTurnMass * CTimer::GetTimeStep();
        }
        else
            vecRudderForce *= (pFlyingHandling->fYawMult * fYawControl * fForwardSpd +
                               pFlyingHandling->fYawStabilise * fSideSlipAngle * CMaths::Abs(fSideSlipAngle)) *
                              m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, vecTailOffset + vecCOM);

        vecRudderForce = GetMatrix().GetRight();
        // two statements SimplifyCFG sinks into one: the products have no line rows in either DWARF (their merged
        // locations are empty) and the ApplyTurnForce call is five lines after the test
        if (fRollControl == FLYING_CONTROL_FROM_PAD)
            vecRudderForce *=
                fYawControl * pFlyingHandling->fRollMult * fForwardSpd * m_fTurnMass * CTimer::GetTimeStep();
        else
            vecRudderForce *=
                fRollControl * pFlyingHandling->fRollMult * fForwardSpd * m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, GetMatrix().GetUp() + vecCOM);

        vecRudderForce = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        float fRollOffset = 1.0f;
        if (GetMatrix().GetUp().z > 0.0f)
        {
            if (GetMatrix().GetRight().z > 0.0f)
                fRollOffset = -1.0f;
        }
        else
        {
            vecRudderForce *= -1.0f;
            if (GetMatrix().GetRight().z > 0.0f)
                fRollOffset = -1.0f;
        }
        fRollOffset *= 1.0f - DotProduct(GetMatrix().GetRight(), vecRudderForce);
        fRollOffset *= 1.0f - CMaths::Abs(GetMatrix().GetForward().z);
        ApplyTurnForce(pFlyingHandling->fRollStabilise * fRollOffset * m_fTurnMass * 0.5f * CTimer::GetTimeStep() *
                           GetMatrix().GetRight(),
                       GetMatrix().GetUp() + vecCOM);

        vecRudderForce = GetMatrix().GetUp();
        float fAngleOfAttack = -1.0f * DotProduct(GetSpeed(vecTailOffset), GetMatrix().GetUp());
        // A unary minus on the pitch term: the line table has fPitchMult's load (col 40) and its multiplies before the
        // operator (col 77, folded into the vsub) and fPitchStabilise (col 96) after it, and the original computes
        // stabilise minus pitch.
        vecRudderForce *= (-pFlyingHandling->fPitchMult * fPitchControl * fForwardSpd +
                           pFlyingHandling->fPitchStabilise * fAngleOfAttack * CMaths::Abs(fAngleOfAttack)) *
                          m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, vecTailOffset + vecCOM);

        fAngleOfAttack = DotProduct(vecAirSpeed, GetMatrix().GetUp()) / CMaths::Max(vecAirSpeed.Magnitude(), 0.01f);
        fAngleOfAttack = CMaths::ASin(CMaths::Max(CMaths::Min(fAngleOfAttack, 1.0f), -1.0f));
        if (GetVehicleType() == VEHICLE_TYPE_PLANE && fAngleOfAttack < -PLANE_STALL_ANGLE)
            ((CPlane *)this)->m_nStallCounter += CTimer::GetTimeElapsedInMilliseconds();

        float fFormLift = pFlyingHandling->fFormLiftMult;
        if (nType == FLIGHTMODEL_RCPLANE)
        {
            // A static: the DWARF lists it first among the function's own children, with no location (folded).
            static float LIMIT_RC_PLANE_FORM_LIFT = 0.004f;
            if (fFormLift * fForwardSpdSqr > LIMIT_RC_PLANE_FORM_LIFT)
                fFormLift = LIMIT_RC_PLANE_FORM_LIFT / fForwardSpdSqr;
        }
        else if (GetVehicleType() == VEHICLE_TYPE_PLANE && ((CPlane *)this)->m_fLGearAngle < 1.0f)
            fFormLift *= pFlyingHandling->fGearDownLiftMult;

        float fWingForce = (fFormLift - fAngleOfAttack * pFlyingHandling->fAttackLiftMult) * fForwardSpdSqr * m_fMass *
                           CTimer::GetTimeStep();
        if (fWingForce > CTimer::GetTimeStep() * 0.008f * m_fMass && HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
            fWingForce = MAX(0.0f, HeightAboveCeiling(GetPosition().z, nType) / -50.0f + 1.0f) * 0.008f *
                         CTimer::GetTimeStep() * m_fMass;
        vecRudderForce = fWingForce * GetMatrix().GetUp();
        ApplyMoveForce(vecRudderForce);
        break;
    }
    case FLIGHTMODEL_RCHELI:
    case FLIGHTMODEL_HELI:
    case FLIGHTMODEL_AUTOGYRO:
    {
        float fMoveResistance = CMaths::Pow(pFlyingHandling->fMoveRes, CTimer::GetTimeStep());
        m_vecMoveSpeed.x *= fMoveResistance;
        m_vecMoveSpeed.y *= fMoveResistance;
        m_vecMoveSpeed.z *= fMoveResistance;

        float fSpeedThroRotor, fThrottleMult;
        if (nType == FLIGHTMODEL_AUTOGYRO)
        {
            fSpeedThroRotor = DotProduct(vecAirSpeed, GetMatrix().GetForward());
            if (fThrottleControl == FLYING_CONTROL_FROM_PAD)
            {
                if (pPad)
                    fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;
                else
                    fThrottleControl = 0.0f;
            }
            if (fSpeedThroRotor > 0.0f || fThrottleControl > 0.0f)
                fThrottleMult =
                    pFlyingHandling->fThrust * (fThrottleControl - pFlyingHandling->fThrustFallOff * fSpeedThroRotor);
            else
                fThrottleMult =
                    pFlyingHandling->fThrust *
                    MIN(fThrottleControl + fSpeedThroRotor * (pFlyingHandling->fThrustFallOff * -8.0f), 0.0f);
            ApplyMoveForce(GetMatrix().GetForward() * fThrottleMult * m_fMass * CTimer::GetTimeStep());

            CVector vecRotorUp = GetMatrix().GetUp() - AUTOGYRO_ROTORTILT_ANGLE * GetMatrix().GetForward();
            vecRotorUp.Normalise();
            fSpeedThroRotor = DotProduct(vecAirSpeed, vecRotorUp);
            float fRotorRotationSpeed = 0.22f;
            if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                CAutomobile *pThisCar = (CAutomobile *)this;
                // macros: the DWARF has no inlined CMaths::Min/Max on this line
                fSpeedThroRotor = MIN(MAX(fSpeedThroRotor, -AUTOGYRO_ROTORSPIN_MULTLIMIT), 0.0f);
                // the arm64 line table's columns: the GOT load at 46, the product at 69 (no spaces)
                pThisCar->m_aWheelAngularVelocity[1] -=
                    AUTOGYRO_ROTORSPIN_MULT * fSpeedThroRotor * CTimer::GetTimeStep();
                pThisCar->m_aWheelAngularVelocity[1] *= CMaths::Pow(AUTOGYRO_ROTORSPIN_DAMP, CTimer::GetTimeStep());
                if (pThisCar->m_aWheelAngularVelocity[1] > 0.4f)
                    pThisCar->m_aWheelAngularVelocity[1] = 0.4f;
                else if (pThisCar->m_aWheelAngularVelocity[1] < 0.08f)
                    pThisCar->m_aWheelAngularVelocity[1] = 0.08f;
                fRotorRotationSpeed = pThisCar->m_aWheelAngularVelocity[1];
            }
            fRotorRotationSpeed *= AUTOGYRO_ROTORLIFT_MULT;
            fRotorRotationSpeed -= AUTOGYRO_ROTORLIFT_FALLOFF * fSpeedThroRotor;
            ApplyMoveForce(vecRotorUp * 0.008f * fRotorRotationSpeed * m_fMass * CTimer::GetTimeStep());
        }
        else
        {
            CVector vecLift = GetMatrix().GetUp();
            if (m_nVehicleFlags.bHeliMinimumTilt)
            {
                float fTempModLift = 4.0f;
                vecLift.x = CMaths::Sin(CMaths::ASin(vecLift.x) * fTempModLift);
                vecLift.y = CMaths::Sin(CMaths::ASin(vecLift.y) * fTempModLift);
                vecLift.z = CMaths::Cos(CMaths::ACos(vecLift.z) * fTempModLift);
            }
            else if (GetModelIndex() == MODEL_HYDRA)
            {
                float fNozzleAngle =
                    ((CAutomobile *)this)->m_nSuspensionHydraulics * HALFPI / CPlane::HARRIER_NOZZLE_ROTATE_LIMIT;
                vecLift = CMaths::Cos(fNozzleAngle) * GetMatrix().GetForward() + vecLift * CMaths::Sin(fNozzleAngle);
            }

            fSpeedThroRotor = DotProduct(vecAirSpeed, vecLift);
            if (fSpeedThroRotor > 0.0f)
                fSpeedThroRotor *= 2.0f;

            if (fThrottleControl == FLYING_CONTROL_FROM_PAD)
            {
                if (pPad)
                {
                    fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;
                    if (CMaths::Abs(pPad->GetCarGunUpDown(false, NULL, 2500.0f, false)) > 1.0f)
                        fThrottleControl = pPad->GetCarGunUpDown(false, NULL, 2500.0f, false) / 128.0f;
                }
                else
                    fThrottleControl = 0.0f;
            }

            fThrottleMult = fThrottleControl * pFlyingHandling->fThrust + 0.45f;
            // one product, the mass and time step last (arm64 loads m_fMass after the subtraction); the columns (the
            // subtraction at 51, m_fMass at 93) suggest more text before it: unconfirmed
            ApplyMoveForce((0.5f - m_vecMoveSpeed.z) * CVector(0.0f, 0.0f, 1.0f) * 0.008f * m_fMass *
                           CTimer::GetTimeStep());
            fThrottleMult -= fSpeedThroRotor * pFlyingHandling->fThrustFallOff;
            if (HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
                fThrottleMult *= 10.0f / (HeightAboveCeiling(GetPosition().z, nType) + 10.0f);
            ApplyMoveForce(vecLift * 0.008f * fThrottleMult * m_fMass * CTimer::GetTimeStep());
        }

        float fForceOffset = 0.0f;
        if (GetMatrix().GetUp().z > 0.0f)
        {
            CVector vecTempUp(0.0f, 0.0f, 1.0f);
            vecTempUp += pFlyingHandling->fWindMult * CWeather::WindDir;
            vecTempUp.Normalise();
            fForceOffset = -MIN(pFlyingHandling->fFormLiftMult,
                                MAX(-pFlyingHandling->fFormLiftMult, DotProduct(GetMatrix().GetRight(), vecTempUp)));
            ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() *
                               GetMatrix().GetUp(),
                           GetMatrix().GetRight() + vecCOM);
            fForceOffset = -MIN(pFlyingHandling->fFormLiftMult,
                                MAX(-pFlyingHandling->fFormLiftMult, DotProduct(GetMatrix().GetForward(), vecTempUp)));
            ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() *
                               GetMatrix().GetUp(),
                           GetMatrix().GetForward() + vecCOM);
        }
        else
        {
            fForceOffset =
                GetMatrix().GetRight().z < 0.0f ? pFlyingHandling->fFormLiftMult : -pFlyingHandling->fFormLiftMult;
            ApplyTurnForce(GetMatrix().GetUp() *
                               (pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep()),
                           GetMatrix().GetRight() + vecCOM);
            fForceOffset =
                GetMatrix().GetForward().z < 0.0f ? pFlyingHandling->fFormLiftMult : -pFlyingHandling->fFormLiftMult;
            ApplyTurnForce(GetMatrix().GetUp() *
                               (pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep()),
                           GetMatrix().GetForward() + vecCOM);
        }

        if (!CHeli::bHeliControlsCheat)
        {
            if (fPitchControl == FLYING_CONTROL_FROM_PAD)
            {
                if (pPad)
                    fPitchControl = pPad->GetSteeringUpDown() / 128.0f;
                else
                    fPitchControl = 0.0f;
            }
            if (fRollControl == FLYING_CONTROL_FROM_PAD)
            {
                if (pPad)
                    fRollControl = -pPad->GetSteeringLeftRight() / 128.0f;
                else
                    fRollControl = 0.0f;
            }
            if (fYawControl == FLYING_CONTROL_FROM_PAD)
            {
                if (pPad)
                {
                    fYawControl = pPad->GetLookRight(true);
                    if (pPad->GetLookLeft(true))
                        fYawControl = -1.0f;
                    float fCarGun = pPad->GetCarGunLeftRight(false, false);
                    if (CMaths::Abs(fCarGun) > 1.0f)
                        fYawControl = fCarGun / 128.0f;
                }
                else
                    fYawControl = 0.0f;
            }
        }
        else
        {
            if (fPitchControl == FLYING_CONTROL_FROM_PAD)
            {
                if (pPad)
                    fPitchControl = pPad->GetSteeringUpDown() / 128.0f;
                else
                    fPitchControl = 0.0f;
            }
            if (fRollControl == FLYING_CONTROL_FROM_PAD)
            {
                if (pPad)
                    fRollControl = pPad->GetLookLeft(true);
                else
                    fRollControl = 0.0f;
            }
            if (fYawControl == FLYING_CONTROL_FROM_PAD)
            {
                if (pPad)
                {
                    if (pPad->GetLookRight(true))
                        fRollControl = -1.0f;
                    fYawControl = pPad->GetSteeringLeftRight() / 128.0f;
                }
                else
                    fYawControl = 0.0f;
            }
        }

        if (m_nVehicleFlags.bHeliMinimumTilt)
        {
            float fTempAngle =
                CMaths::Sin(CMaths::ASin(pFlyingHandling->fPitchMult / pFlyingHandling->fAttackLiftMult) * 0.25f);
            float fControlRatio = pFlyingHandling->fAttackLiftMult * fTempAngle / pFlyingHandling->fPitchMult;
            fPitchControl *= fControlRatio;
            fRollControl *= fControlRatio;
        }

        ApplyTurnForce(fPitchControl * GetMatrix().GetUp() * pFlyingHandling->fPitchMult * m_fTurnMass *
                           CTimer::GetTimeStep(),
                       GetMatrix().GetForward() + vecCOM);
        ApplyTurnForce(fRollControl * GetMatrix().GetUp() * pFlyingHandling->fRollMult * m_fTurnMass *
                           CTimer::GetTimeStep(),
                       GetMatrix().GetRight() + vecCOM);

        float fSideSlipAngle = -DotProduct(vecAirSpeed, GetMatrix().GetRight());
        CVector vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *= pFlyingHandling->fSideSlipMult * fSideSlipAngle * CMaths::Abs(fSideSlipAngle);
        ApplyMoveForce(vecRudderForce * m_fMass * CTimer::GetTimeStep());

        vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *= (pFlyingHandling->fYawMult * fYawControl +
                           pFlyingHandling->fYawStabilise * fSideSlipAngle * CMaths::Abs(fSideSlipAngle)) *
                          m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, vecCOM - GetMatrix().GetForward());
        ApplyTurnForce(fYawControl * GetMatrix().GetForward() * pFlyingHandling->fYawMult * m_fTurnMass *
                           CTimer::GetTimeStep(),
                       GetMatrix().GetRight() + vecCOM);
        break;
    }
    }

    CVector vecSpeedDampForce;
    CVector vecResistance;
    vecResistance.x = CMaths::Pow(pFlyingHandling->vecTurnRes.x, CTimer::GetTimeStep());
    vecResistance.y = CMaths::Pow(pFlyingHandling->vecTurnRes.y, CTimer::GetTimeStep());
    vecResistance.z = CMaths::Pow(pFlyingHandling->vecTurnRes.z, CTimer::GetTimeStep());

    CVector m_vecTurnSpeedTemp = Multiply3x3(m_vecTurnSpeed, GetMatrix());

    float fSpeedDampingScale = 1.0f;
    if (nType == FLIGHTMODEL_PLANE || nType == FLIGHTMODEL_PLANE_LOWPOWER || nType == FLIGHTMODEL_PLANE_GLIDER)
        fSpeedDampingScale = m_vecMoveSpeed.Magnitude() * 2.0f;
    else if (nType == FLIGHTMODEL_RCPLANE)
        fSpeedDampingScale = m_vecMoveSpeed.Magnitude() * 6.0f;
    else if (nType == FLIGHTMODEL_HELI || nType == FLIGHTMODEL_AUTOGYRO)
        fSpeedDampingScale = m_vecMoveSpeed.Magnitude() + 1.0f;

    if (pFlyingHandling->vecSpeedRes.x > 0.0f)
        vecSpeedDampForce.x =
            m_vecTurnSpeedTemp.x *
                CMaths::Pow(vecResistance.x /
                                (m_vecTurnSpeedTemp.x * (pFlyingHandling->vecSpeedRes.x * m_vecTurnSpeedTemp.x) + 1.0f),
                            CTimer::GetTimeStep()) -
            m_vecTurnSpeedTemp.x;
    else
    {
        m_vecTurnSpeedTemp.x *= CMaths::Pow(vecResistance.x, fSpeedDampingScale);
        vecSpeedDampForce.x = 0.0f;
    }
    if (pFlyingHandling->vecSpeedRes.y > 0.0f)
        vecSpeedDampForce.y =
            m_vecTurnSpeedTemp.y *
                CMaths::Pow(vecResistance.y /
                                (m_vecTurnSpeedTemp.y * (pFlyingHandling->vecSpeedRes.y * m_vecTurnSpeedTemp.y) + 1.0f),
                            CTimer::GetTimeStep()) -
            m_vecTurnSpeedTemp.y;
    else
    {
        m_vecTurnSpeedTemp.y *= CMaths::Pow(vecResistance.y, fSpeedDampingScale);
        vecSpeedDampForce.y = 0.0f;
    }
    if (pFlyingHandling->vecSpeedRes.z > 0.0f)
        vecSpeedDampForce.z =
            m_vecTurnSpeedTemp.z *
                CMaths::Pow(vecResistance.z /
                                (m_vecTurnSpeedTemp.z * (pFlyingHandling->vecSpeedRes.z * m_vecTurnSpeedTemp.z) + 1.0f),
                            CTimer::GetTimeStep()) -
            m_vecTurnSpeedTemp.z;
    else
    {
        m_vecTurnSpeedTemp.z *= CMaths::Pow(vecResistance.z, fSpeedDampingScale);
        vecSpeedDampForce.z = 0.0f;
    }

    m_vecTurnSpeed = Multiply3x3(GetMatrix(), m_vecTurnSpeedTemp);
    vecSpeedDampForce.x *= fSpeedDampingScale;
    vecSpeedDampForce.y *= fSpeedDampingScale;
    vecSpeedDampForce.z *= fSpeedDampingScale;

    CVector TurnForce, TurnOffset;
    if (vecSpeedDampForce.x != 0.0f)
    {
        TurnForce = -(vecSpeedDampForce.x * GetMatrix().GetForward() * m_fTurnMass);
        TurnOffset = GetMatrix().GetUp() + vecCOM;
        ApplyTurnForce(TurnForce, TurnOffset);
    }
    if (vecSpeedDampForce.y != 0.0f)
    {
        TurnForce = -(vecSpeedDampForce.y * GetMatrix().GetUp() * m_fTurnMass);
        TurnOffset = GetMatrix().GetRight() + vecCOM;
        ApplyTurnForce(TurnForce, TurnOffset);
    }
    if (vecSpeedDampForce.z != 0.0f)
    {
        TurnForce = -(vecSpeedDampForce.z * GetMatrix().GetRight() * m_fTurnMass);
        TurnOffset = GetMatrix().GetForward() + vecCOM;
        ApplyTurnForce(TurnForce, TurnOffset);
    }

    float fLimitSpeedVals = 0.0f;
    if ((fLimitSpeedVals = m_vecMoveSpeed.MagnitudeSqr()) > 2.25f)
        m_vecMoveSpeed = 1.5f * m_vecMoveSpeed / CMaths::Sqrt(fLimitSpeedVals);
    if ((fLimitSpeedVals = m_vecTurnSpeed.MagnitudeSqr()) > 0.04f)
        m_vecTurnSpeed = 0.2f * m_vecTurnSpeed / CMaths::Sqrt(fLimitSpeedVals);
}

static CColModel TestBladeCol;
static CCollisionData TestBladeColData;
static CColSphere TestBladeColSphere;
float ROTOR_SEMI_THICKNESS = 0.05f;

bool CVehicle::DoBladeCollision(CVector vecPos, CMatrix &mat, int16 nAxisDirn, float fRadius, float fImpactMult)
{
    CVector vecMin(-fRadius, -fRadius, -fRadius);
    CVector vecMax(fRadius, fRadius, fRadius);

    switch (nAxisDirn)
    {
    case 1:
    case -1:
        vecMin.x = -ROTOR_SEMI_THICKNESS;
        vecMax.x = ROTOR_SEMI_THICKNESS;
        break;
    case 2:
    case -2:
        vecMin.y = -ROTOR_SEMI_THICKNESS;
        vecMax.y = ROTOR_SEMI_THICKNESS;
        break;
    case 3:
    case -3:
        vecMin.z = -ROTOR_SEMI_THICKNESS;
        vecMax.z = ROTOR_SEMI_THICKNESS;
        break;
    }

    vecMin += vecPos;
    vecMax += vecPos;

    TestBladeCol.GetBoundBox().Set(vecMin, vecMax);
    TestBladeCol.GetBoundSphere().Set(fRadius, vecPos);
    TestBladeCol.m_pColData = &TestBladeColData;

    TestBladeColSphere.Set(fRadius, vecPos, 0, 0, 255);
    TestBladeColData.m_pSphereArray = &TestBladeColSphere;
    TestBladeColData.m_nNoOfSpheres = 1;

    CVector vecCenterPos = mat * vecPos;

    bool bHitSomething = false;
    int32 nLeft = MAX((Int32)CMaths::Floor((vecCenterPos.x - fRadius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    int32 nBottom = MAX((Int32)CMaths::Floor((vecCenterPos.y - fRadius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    int32 nRight = MIN((Int32)CMaths::Floor((vecCenterPos.x + fRadius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET),
                       WORLD_NUM_SECTORS_X);
    int32 nTop = MIN((Int32)CMaths::Floor((vecCenterPos.y + fRadius) / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET),
                     WORLD_NUM_SECTORS_Y);

    CWorld::AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = CWorld::GetSector(x, y);
            CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

            BladeColSectorList(sector.GetOverlapBuildingPtrList(), TestBladeCol, mat, nAxisDirn, fImpactMult);

            BladeColSectorList(rsector.GetOverlapVehiclePtrList(), TestBladeCol, mat, nAxisDirn, fImpactMult);

            BladeColSectorList(rsector.GetOverlapPedPtrList(), TestBladeCol, mat, nAxisDirn, 0.0f);

            BladeColSectorList(rsector.GetOverlapObjectPtrList(), TestBladeCol, mat, nAxisDirn, fImpactMult);
        }
    }

    TestBladeColData.m_pSphereArray = NULL;
    TestBladeColData.m_nNoOfSpheres = 0;
    TestBladeCol.m_pColData = NULL;

    return bHitSomething;
}

static TweakFloat ROTOR_TURN_SPEED = 0.2f;
static TweakFloat ROTOR_DISGUARD_MULT = 0.3f;
static TweakFloat ROTOR_COL_ELASTICITY = 1.0f;
static TweakFloat ROTOR_COL_TURNMULT = -0.0005f;
static TweakFloat ROTOR_DEFAULT_DAMAGE = 100.0f;
static TweakFloat ROTOR_AUDIO_IMPACT_MAG = 0.15f;
static TweakFloat ROTOR_AUDIO_IMPACT_MAG_REMOTE = 0.15f;
static TweakFloat ROTOR_AUDIO_IMPACT_PLAYER_POS_OFFSET = 4.0f;
static uint32 ROTOR_LAST_COL_TIME;

bool CVehicle::BladeColSectorList(CPtrList &list, CColModel &TestColModel, CMatrix &mat, int16 nAxis, float fImpactMult)
{
    CPtrNode *pNode = list.GetHeadPtr();
    CColPoint TempColPoint;
    CColModel *pColModel;
    int32 nNoOfCollisions = 0;
    CVector vecRotorTurnSpeed(0.0f, 0.0f, 0.0f);
    CVector vecHubPos, vecAxis;

    switch (nAxis)
    {
    case 1:
        vecRotorTurnSpeed.x = ROTOR_TURN_SPEED;
        vecAxis = mat.GetRight();
        break;
    case -1:
        vecRotorTurnSpeed.x = -ROTOR_TURN_SPEED;
        vecAxis = -mat.GetRight();
        break;
    case 2:
        vecRotorTurnSpeed.y = ROTOR_TURN_SPEED;
        vecAxis = mat.GetForward();
        break;
    case -2:
        vecRotorTurnSpeed.y = -ROTOR_TURN_SPEED;
        vecAxis = -mat.GetForward();
        break;
    case 3:
        vecRotorTurnSpeed.z = ROTOR_TURN_SPEED;
        vecAxis = mat.GetUp();
        break;
    case -3:
        vecRotorTurnSpeed.z = -ROTOR_TURN_SPEED;
        vecAxis = -mat.GetUp();
        break;
    }

    vecRotorTurnSpeed = Multiply3x3(mat, vecRotorTurnSpeed);
    vecHubPos = TestColModel.GetBoundOffset();
    vecHubPos = mat * vecHubPos;

    while (pNode)
    {
        CEntity *pEntity8 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity8 != this && pEntity8->GetUsesCollision() && pEntity8->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity8->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity8->GetIsTypePed())
                pColModel = ((CPedModelInfo *)CModelInfo::GetModelInfo(pEntity8->m_nModelIndex))
                                ->AnimatePedColModelSkinned((RpClump *)pEntity8->m_pRwObject);
            else
                pColModel = &pEntity8->GetColModel();

            if (pEntity8->GetIsTypeObject() && ((CObject *)pEntity8)->ObjectCreatedBy == TEMP_OBJECT)
                pColModel = NULL;

            if (pColModel)
            {
                nNoOfCollisions = CCollision::ProcessColModels(mat, TestColModel, pEntity8->GetMatrix(), *pColModel,
                                                               CWorld::m_aTempColPts, NULL, NULL, false);

                if (nNoOfCollisions > 0 && pEntity8->GetIsTypePed())
                {
                    CPed *pPed = (CPed *)pEntity8;
                    CVector2D vec2DPedDist = GetPosition() - pPed->GetPosition();
                    vec2DPedDist.Normalise();
                    int32 dir = pPed->GetLocalDirection(vec2DPedDist);

                    if (pPed->m_pAttachToEntity == NULL)
                    {
                        pPed->SetIsStanding(false);
                        pPed->ApplyMoveForce(CVector(vec2DPedDist.x * -5.0f, vec2DPedDist.y * -5.0f, 5.0f));
                    }

                    CPedDamageResponseCalculator damageResponseCalculator(this, 1000.0f, WEAPONTYPE_RUNOVERBYCAR,
                                                                          PED_SPHERE_CHEST, false);
                    CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RUNOVERBYCAR, PED_SPHERE_CHEST,
                                       dir, false, false);
                    if (event.AffectsPed(pPed))
                        damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse, true);
                    else
                        event.m_pedDamageResponse.SetDamageCalculated();
                    pPed->GetPedIntelligence()->AddEvent(event, false);

                    if (CLocalisation::Blood())
                    {
                        uint8 magBlood = 16;
                        CVector vecBloodVel;
                        vecBloodVel.x = vec2DPedDist.x * 0.01f;
                        vecBloodVel.y = vec2DPedDist.y * 0.01f;
                        vecBloodVel.z = 0.01f;

                        CVector vecBloodPos = pPed->GetPosition();
                        vecBloodPos.x += vec2DPedDist.x * 0.35f;
                        vecBloodPos.y += vec2DPedDist.y * 0.35f;
                        vecBloodPos.z += 0.6f;

                        if (pPed->GetIsOnScreen())
                            g_fx.AddBlood(vecBloodPos, vecBloodVel, magBlood, pPed->m_lightingFromCollision);
                    }
                }
                else if (nNoOfCollisions > 0 && pEntity8->GetModelIndex() != MODEL_MISSILE)
                {
                    float fUnwantedVertOffset = 0.0f, fUnwantedHorizOffset = 0.0f;
                    float fImpulseMag = 0.0f;
                    float fOrigElasticity = m_fElasticity;
                    bool8 bPlayCollisionSound = false;

                    m_fElasticity = ROTOR_COL_ELASTICITY;

                    CVector vecRotorTipVel, vecRotorColPos;
                    for (int16 i = 0; i < nNoOfCollisions; i++)
                    {
                        vecRotorColPos = CWorld::m_aTempColPts[i].GetPosition();

                        fUnwantedVertOffset = DotProduct(vecRotorColPos - vecHubPos, vecAxis);
                        fUnwantedHorizOffset =
                            DotProduct(vecRotorColPos - vecHubPos, CWorld::m_aTempColPts[i].GetNormal());
                        if (CMaths::Abs(fUnwantedVertOffset) > 2.0f * ROTOR_SEMI_THICKNESS &&
                            CMaths::Abs(fUnwantedVertOffset) > CMaths::Abs(fUnwantedHorizOffset) * ROTOR_DISGUARD_MULT)
                            continue;

                        vecRotorColPos -= fUnwantedVertOffset * vecAxis;
                        vecRotorTipVel = vecRotorColPos - vecHubPos;
                        vecRotorTipVel = CrossProduct(vecRotorTurnSpeed, vecRotorTipVel);

                        CVector sparkDir = vecRotorTipVel + m_vecMoveSpeed;
                        float sparkSpeed = sparkDir.NormaliseAndMag() * 15.0f;
                        CVector vecMoveSpeed(0.0f, 0.0f, 0.0f);
                        g_fx.AddSparks(vecRotorColPos, sparkDir, sparkSpeed, 16, vecMoveSpeed, true, 0.2f, 1.0f);

                        if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                        {
                            CAutomobile *pCar = (CAutomobile *)this;
                            if (pCar->m_aWheelAngularVelocity[1] > 0.15f)
                            {
                                ApplySoftCollision(pEntity8, CWorld::m_aTempColPts[i], fImpulseMag);
                                ApplyTurnForce(vecRotorTipVel * (m_fTurnMass * ROTOR_COL_TURNMULT),
                                               vecRotorColPos - vecHubPos);
                                pCar->m_aWheelAngularVelocity[1] = 0.15f;
                            }
                            else if (pCar->m_aWheelAngularVelocity[1] < 0.075f &&
                                     pCar->m_aWheelAngularVelocity[1] > 0.0f)
                            {
                                pCar->m_aWheelAngularVelocity[1] = -pCar->m_aWheelAngularVelocity[1];
                            }
                        }

                        SetDamagedPieceRecord(MAX(m_fMass * ROTOR_DEFAULT_DAMAGE / 3000.0f, fImpulseMag) * fImpactMult,
                                              pEntity8, CWorld::m_aTempColPts[i], 1.0f);
                        bPlayCollisionSound = true;
                    }

                    if (bPlayCollisionSound && !pEntity8->GetIsTypePed())
                    {
                        if (CTimer::GetTimeInMilliseconds() > ROTOR_LAST_COL_TIME ||
                            CTimer::GetTimeInMilliseconds() < ROTOR_LAST_COL_TIME - 2000)
                        {
                            if (GetStatus() == STATUS_PLAYER)
                            {
                                vecRotorColPos = vecRotorColPos - *TheCamera.GetGameCamPosition();
                                vecRotorColPos.Normalise();
                                vecRotorColPos = *TheCamera.GetGameCamPosition() +
                                                 vecRotorColPos * ROTOR_AUDIO_IMPACT_PLAYER_POS_OFFSET;
                                AudioEngine.ReportCollision(this, pEntity8, SURFACE_TYPE_CAR_PANEL, SURFACE_TYPE_CAR,
                                                            vecRotorColPos, NULL, ROTOR_AUDIO_IMPACT_MAG, 1.0f, false,
                                                            false);
                            }
                            else if (GetStatus() == STATUS_PLAYER_REMOTE)
                                AudioEngine.ReportCollision(this, pEntity8, SURFACE_TYPE_CAR_PANEL, SURFACE_TYPE_CAR,
                                                            vecRotorColPos, NULL, ROTOR_AUDIO_IMPACT_MAG_REMOTE, 1.0f,
                                                            false, false);

                            ROTOR_LAST_COL_TIME =
                                CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(150, 250);
                        }
                    }

                    m_fElasticity = fOrigElasticity;
                }
            }
        }
    }

    return false;
}

RwObject *SetVehicleAtomicVisibilityCB(RwObject *pObject, void *data)
{
    if (CVisibilityPlugins::GetAtomicId((RpAtomic *)pObject) & VEHICLE_ATOMIC_MASK)
    {
        if ((CVisibilityPlugins::GetAtomicId((RpAtomic *)pObject) & VEHICLE_ATOMIC_MASK) == (u_native)data)
            RpAtomicSetFlags(pObject, rpATOMICRENDER);
        else
            RpAtomicSetFlags(pObject, 0);
    }

    return pObject;
}

RwFrame *SetVehicleAtomicVisibilityCB(RwFrame *pFrame, void *data)
{
    RwFrameForAllObjects(pFrame, SetVehicleAtomicVisibilityCB, data);
    RwFrameForAllChildren(pFrame, SetVehicleAtomicVisibilityCB, data);
    return pFrame;
}

void CVehicle::SetComponentVisibility(RwFrame *pFrame, uint32 flag)
{
    if (pFrame == NULL)
        return;

    if (flag == VEHICLE_ATOMIC_DAMAGED)
        m_nVehicleFlags.bIsDamaged = true;

    RwFrameForAllObjects(pFrame, SetVehicleAtomicVisibilityCB, (void *)flag);
    RwFrameForAllChildren(pFrame, SetVehicleAtomicVisibilityCB, (void *)flag);
}

void CVehicle::SetComponentRotation(RwFrame *pFrame, int32 nAxis, float fAngle, bool bSetRotate)
{
    if (pFrame == NULL)
        return;

    CMatrix matrix;
    CVector posn;
    matrix.Attach(RwFrameGetMatrix(pFrame), false);
    posn = matrix.GetTranslate();

    if (bSetRotate)
    {
        if (nAxis == ROT_AXIS_Z)
            matrix.SetRotateZ(fAngle);
        else if (nAxis == ROT_AXIS_Y)
            matrix.SetRotateY(fAngle);
        else if (nAxis == ROT_AXIS_X)
            matrix.SetRotateX(fAngle);
    }
    else
    {
        matrix.Translate(-posn);
        if (nAxis == ROT_AXIS_Z)
            matrix.RotateZ(fAngle);
        else if (nAxis == ROT_AXIS_Y)
            matrix.RotateY(fAngle);
        else if (nAxis == ROT_AXIS_X)
            matrix.RotateX(fAngle);
    }

    matrix.Translate(posn);
    matrix.UpdateRW();
}

void CVehicle::SetTransmissionRotation(RwFrame *pFrame, float fHeightLeft, float fHeightRight, CVector vecWheelPos,
                                       bool bFrontAxle)
{
    if (pFrame == NULL)
        return;

    CMatrix matrix;
    CVector posn;
    matrix.Attach(RwFrameGetMatrix(pFrame), false);
    posn = matrix.GetTranslate();

    float fAveWheelZ = 0.5f * (fHeightLeft + fHeightRight);
    float fDiffWheelZ = fHeightLeft - fHeightRight;

    float fAngX = CMaths::ATan2(fAveWheelZ - vecWheelPos.z, posn.y - vecWheelPos.y);
    float fAngY = CMaths::ATan2(fDiffWheelZ, 2.0f * CMaths::Abs(vecWheelPos.x));

    if (bFrontAxle)
        fAngX = PI - fAngX;
    else
        fAngX = -fAngX;

    matrix.SetRotateX(fAngX);
    matrix.RotateY(fAngY);
    matrix.Translate(posn);
    matrix.UpdateRW();
}

static TweakFloat SEAPLANE_UDOWN_MULT = 0.03f;
static TweakFloat SEAPLANE_H_BUOY_LIMIT = 0.4f;
static TweakFloat SEAPLANE_H_ANGLE_LIMIT = -0.5f;
static TweakFloat SEAPLANE_H_SPEED_LIMIT = -0.15f;
static TweakFloat SEAPLANE_H_TURN_MULT = -0.00017f;
static TweakFloat SEAPLANE_H_FWD_MULT = -0.5f;
static TweakFloat SEAPLANE_ENDO_TIME = 300.0f;
static TweakFloat BOAT_COLLISION_TURFORCEMULT = 0.4f;

// Boats (and the Skimmer and Vortex) read some of the car handling's fields with other meanings: fTractionBias scales
// the steering with speed, fTractionLoss is the rudder force, fTractionMultiplier the roll from thrust,
// fSuspensionBias the sideways drag, fSuspensionLowerLimit the handbrake's drag; fBrakeDeceleration caps the vertical
// speed a wave gives and fBrakeBias scales its drag (ApplyBoatWaterResistance: fSuspensionForce is the water's).
void CVehicle::ProcessBoatControl(tBoatHandlingData *pBoatHandling, float &fPrevVolume, bool bBoatHasHitWall,
                                  bool bBoatGrounded)
{
    CVector CentreOfBuoyancy(0.0f, 0.0f, 0.0f);
    CVector BuoyancyForce(0.0f, 0.0f, 0.0f);
    bool bBoatInWater = false;

    CBoat *pBoat = NULL;
    if (GetVehicleType() == VEHICLE_TYPE_BOAT)
        pBoat = (CBoat *)this;

    if (mod_Buoyancy.ProcessBuoyancyBoat(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce, bBoatHasHitWall))
    {
        if (BuoyancyForce.z > m_fMass * 0.1f * 0.008f * CTimer::GetTimeStep())
        {
            m_nPhysicalFlags.bIsInWater = true;

            if (GetMatrix().GetUp().z < -0.6f && CMaths::Abs(m_vecMoveSpeed.x) < 0.05 &&
                CMaths::Abs(m_vecMoveSpeed.y) < 0.05)
            {
                m_nVehicleFlags.bIsDrowning = true;
                if (pDriver)
                {
                    pDriver->m_nPhysicalFlags.bForceFullWaterCheck = true;

                    if (pDriver->IsPlayer())
                        ((CPlayerPed *)pDriver)->HandlePlayerBreath(true, 1.0f);
                    else
                    {
                        CPedDamageResponseCalculator damageResponseCalculator(
                            this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                        CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST,
                                           0, false, true);
                        if (event.AffectsPed(pDriver))
                            damageResponseCalculator.ComputeDamageResponse(pDriver, event.GetDamageResponseData(),
                                                                           true);
                        else
                            event.GetDamageResponseData().SetDamageCalculated();
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                    }
                }
            }
            else
                m_nVehicleFlags.bIsDrowning = false;
            bBoatInWater = true;
        }
        else
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }

        float fVolumeUnderWater = mod_Buoyancy.VolumeUnderWater;
        CVector vecCentreOfBuoyancy = CentreOfBuoyancy;

        if (GetModelIndex() == MODEL_SKIMMER && GetMatrix().GetUp().z < -0.5f && CMaths::Abs(m_vecMoveSpeed.x) < 0.2f &&
            CMaths::Abs(m_vecMoveSpeed.y) < 0.2f)
            ApplyMoveForce(SEAPLANE_UDOWN_MULT * BuoyancyForce);
        else
            ApplyMoveForce(BuoyancyForce);

        if (bBoatHasHitWall)
            ApplyTurnForce(BOAT_COLLISION_TURFORCEMULT * BuoyancyForce, vecCentreOfBuoyancy);

        if (GetModelIndex() == MODEL_SKIMMER &&
            (m_f2ndSteerAngle != 0.0f ||
             (GetMatrix().GetForward().z < SEAPLANE_H_ANGLE_LIMIT && GetMatrix().GetUp().z > -0.5f &&
              m_vecMoveSpeed.z < SEAPLANE_H_SPEED_LIMIT &&
              BuoyancyForce.z > m_fMass * 0.01f * 0.008f * CTimer::GetTimeStep() &&
              BuoyancyForce.z < m_fMass * SEAPLANE_H_BUOY_LIMIT * 0.008f * CTimer::GetTimeStep())))
        {
            ApplyTurnForce(GetMatrix().GetForward() * (GetMatrix().GetForward().z * SEAPLANE_H_TURN_MULT *
                                                       BuoyancyForce.z * m_fTurnMass * CTimer::GetTimeStep()),
                           GetMatrix().GetUp());
            float fHitForwardSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
            ApplyMoveForce(m_fMass * (fHitForwardSpeed * SEAPLANE_H_FWD_MULT) * GetMatrix().GetForward());

            // the Skimmer keeps the time its nose-over ends in m_f2ndSteerAngle
            if (m_f2ndSteerAngle == 0.0f)
                m_f2ndSteerAngle = CTimer::GetTimeInMilliseconds() + SEAPLANE_ENDO_TIME;
            else if (m_f2ndSteerAngle < CTimer::GetTimeInMilliseconds())
                m_f2ndSteerAngle = 0.0f;

            bBoatInWater = false;
        }

        if (!bBoatGrounded && bBoatInWater && GetMatrix().GetUp().z > 0.0f)
        {
            float fAquaplaneForce = pBoatHandling->fAquaplaneForce * BuoyancyForce.z * m_vecMoveSpeed.MagnitudeSqr() *
                                    CTimer::GetTimeStep() * 0.5f;

            if (GetModelIndex() == MODEL_SKIMMER)
                fAquaplaneForce *= m_fGasPedal + 1.0f;
            else if (GetGasPedal() > 0.05f)
                fAquaplaneForce *= GetGasPedal();
            else
                fAquaplaneForce = 0.0f;

            fAquaplaneForce =
                MIN(fAquaplaneForce, pBoatHandling->fAquaplaneLimit * 0.008f * m_fMass * CTimer::GetTimeStep());

            CVector vecAquaplaneForce = fAquaplaneForce * GetMatrix().GetUp();

            ApplyMoveForce(vecAquaplaneForce);
            ApplyTurnForce(vecAquaplaneForce,
                           CentreOfBuoyancy - pBoatHandling->fAquaplaneOffsetY * GetMatrix().GetForward());
        }

        CPad *pPad = NULL;
        if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer())
            pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

        float vec2DSpeed = 1.0f;
        if (GetMatrix().GetUp().z > -0.6f &&
            (CMaths::Abs(GetGasPedal()) > 0.05f || (vec2DSpeed = m_vecMoveSpeed.Magnitude2D()) > 0.01f))
        {
            if (pBoat && bBoatInWater && vec2DSpeed > 0.05)
            {
                CVector boatPos = GetPosition();
                CVector boatForward = GetMatrix().GetForward();
                float maxY = GetColModel().GetBoundBoxMax().y;
                CVector wakePos = boatPos + maxY * boatForward;
                pBoat->AddWakePoint(boatPos);
            }

            float fSpeedSteerMod = 1.0f;
            if (GetStatus() == STATUS_PLAYER)
            {
                fSpeedSteerMod = pHandling->fTractionBias * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
                if (pPad->GetHandBrake())
                    fSpeedSteerMod *= 0.5f;
                fSpeedSteerMod = 1.0f - fSpeedSteerMod;

                if (fSpeedSteerMod < 0.0f)
                    fSpeedSteerMod = 0.0f;
                else if (fSpeedSteerMod > 1.0f)
                    fSpeedSteerMod = 1.0f;
            }

            CVector vecThrustPos = GetColModel().GetBoundBoxMin();
            vecThrustPos.x = 0.0f;
            vecThrustPos.y *= pBoatHandling->fThrustOffsetY;
            vecThrustPos.z *= pBoatHandling->fThrustOffsetZ;

            vecThrustPos = Multiply3x3(GetMatrix(), vecThrustPos);

            CVector globalThrustPos = GetPosition() + vecThrustPos;

            const float fSin = CMaths::Sin(-(m_fSteerAngle * fSpeedSteerMod));
            const float fCos = CMaths::Cos(m_fSteerAngle * fSpeedSteerMod);

            float fTempHeight;
            CWaterLevel::GetWaterLevel(globalThrustPos.x, globalThrustPos.y, globalThrustPos.z, &fTempHeight, true,
                                       NULL);

            CVector vecForward;

            if (fTempHeight > globalThrustPos.z - 0.5f)
            {
                fTempHeight = fTempHeight - globalThrustPos.z + 0.5f;
                if (fTempHeight > 1.0f)
                    fTempHeight = 1.0f;
                else
                    fTempHeight *= fTempHeight;

                if (pBoat)
                    pBoat->m_nBoatFlags.bBoatEngineInWater = true;

                bool bDoRudderSteering = true;
                if (CMaths::Abs(m_fGasPedal) > 0.01f && GetModelIndex() != MODEL_SKIMMER)
                {
                    if (CMaths::Abs(GetGasPedal()) >= 0.5f)
                        bDoRudderSteering = false;

                    vecForward = fTempHeight * Multiply3x3(GetMatrix(), CVector(-fSin, fCos, -ABS(m_fSteerAngle))) *
                                 m_fGasPedal * 40.0f * pHandling->Transmission.m_fEngineAcceleration * m_fMass;

                    if (vecForward.z > 0.2f)
                        vecForward.z = (1.2f - vecForward.z) * (1.2f - vecForward.z) + 0.2f;

                    if (!bBoatGrounded)
                    {
                        ApplyMoveForce(vecForward * CTimer::GetTimeStep());
                        ApplyTurnForce(vecForward * CTimer::GetTimeStep(),
                                       vecThrustPos - pBoatHandling->fThrustAppOffsetZ * GetMatrix().GetUp());
                        float fRollHeight =
                            DotProduct(vecForward, GetMatrix().GetRight()) * pHandling->fTractionMultiplier;
                        ApplyTurnForce(-fRollHeight * GetMatrix().GetRight() * CTimer::GetTimeStep(),
                                       GetMatrix().GetUp());
                    }
                    else
                    {
                        if (GetGasPedal() < 0.0f)
                        {
                            vecForward.x *= 5.0f;
                            vecForward.y *= 5.0f;
                        }
                        vecForward.z = MAX(vecForward.z, 0.0f);
                        ApplyMoveForce(vecForward * CTimer::GetTimeStep());
                    }

                    // vecWaterJet, bSpecialCameraMode (DW_AT_const_value 1), posThrustJet, posWake and speedWake are in
                    // the original's DWARF with no location: whatever used them was compiled out, so their initialisers
                    // aren't known and they're left as the simplest declarations that keep the code and the DWARF
                    CVector vecWaterJet;
                    if (m_fGasPedal > 0.0f)
                    {
                        if (GetStatus() == STATUS_PLAYER)
                        {
                            bool8 bSpecialCameraMode = true;
                            CVector vecWakeOffset = GetColModel().GetBoundBoxMin();
                            vecWakeOffset.x = 0.0f;
                            vecWakeOffset.z = 0.0f;
                            vecWakeOffset = Multiply3x3(GetMatrix(), vecWakeOffset);
                            CVector posThrustJet;
                            CVector posWake;
                            CVector speedWake;
                        }
                    }
                }

                if (!bBoatGrounded && bDoRudderSteering)
                {
                    float fRudderForce =
                        pHandling->fTractionLoss * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
                    fRudderForce = MIN(fRudderForce, m_fTurnMass * 0.01f);

                    if (CMaths::Abs(GetGasPedal()) > 0.01f)
                    {
                        if (GetStatus() == STATUS_PLAYER)
                            fRudderForce *= (0.55f - CMaths::Abs(GetGasPedal())) * 2.6f;
                        else
                            fRudderForce *= (0.55f - CMaths::Abs(GetGasPedal())) * 5.0f;
                    }

                    if ((fRudderForce > 0.0f && GetGasPedal() < 0.0f) || (fRudderForce < 0.0f && GetGasPedal() > 0.0f))
                        fRudderForce = -fRudderForce;

                    vecForward = fTempHeight * Multiply3x3(GetMatrix(), CVector(-fSin, 0.0f, 0.0f) * fRudderForce);
                    ApplyMoveForce(vecForward * CTimer::GetTimeStep());
                    ApplyTurnForce(vecForward * CTimer::GetTimeStep(), vecThrustPos);

                    fTempHeight = fSin * fRudderForce * -0.75f / fSpeedSteerMod * MAX(CTimer::GetTimeStep(), 0.01f);
                    ApplyTurnForce(fTempHeight * GetMatrix().GetRight(), GetMatrix().GetUp());
                }
            }
            else
            {
                if (pBoat)
                    pBoat->m_nBoatFlags.bBoatEngineInWater = false;
            }
        }

        if (pHandling->fSuspensionBias != 0.0f)
        {
            CVector vecFlatSide = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
            float fSideSpeed = DotProduct(m_vecMoveSpeed, vecFlatSide);
            float fSideForce =
                pHandling->fSuspensionBias * 0.1f * m_fMass * fVolumeUnderWater * fSideSpeed * CTimer::GetTimeStep();
            vecFlatSide += 0.3f * CVector(-vecFlatSide.y, vecFlatSide.x, 0.0f);
            ApplyMoveForce(-fSideForce * vecFlatSide);
        }

        if (GetStatus() == STATUS_PLAYER && pPad->GetHandBrake())
        {
            float fForwardSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
            if (fForwardSpeed > 0.0f)
                ApplyMoveForce(
                    GetMatrix().GetForward() *
                    (fVolumeUnderWater * (m_fMass * (fForwardSpeed * pHandling->fSuspensionLowerLimit * -0.1f)) *
                     CTimer::GetTimeStep()));
        }

        if (bBoatInWater && !bBoatGrounded && !bBoatHasHitWall)
            ApplyBoatWaterResistance(pBoatHandling, fVolumeUnderWater);

        if ((GetModelIndex() != MODEL_SKIMMER || m_f2ndSteerAngle == 0.0f) && !bBoatHasHitWall)
        {
            CVector TurnResistance;
            TurnResistance.x = CMaths::Pow(pBoatHandling->vecTurnResistance.x, CTimer::GetTimeStep());
            TurnResistance.y = CMaths::Pow(pBoatHandling->vecTurnResistance.y, CTimer::GetTimeStep());
            TurnResistance.z = CMaths::Pow(pBoatHandling->vecTurnResistance.z, CTimer::GetTimeStep());

            m_vecTurnSpeed = Multiply3x3(m_vecTurnSpeed, GetMatrix());

            TurnResistance.x *= 1 / (1 + 1000 * m_vecTurnSpeed.x * m_vecTurnSpeed.x);
            float fTempTurnForce = m_vecTurnSpeed.x * TurnResistance.x - m_vecTurnSpeed.x;

            m_vecTurnSpeed.y *= TurnResistance.y;
            m_vecTurnSpeed.z *= TurnResistance.z;
            m_vecTurnSpeed = Multiply3x3(GetMatrix(), m_vecTurnSpeed);

            TurnResistance = fTempTurnForce * m_fTurnMass * GetMatrix().GetUp();

            CVector TurnOffset = GetMatrix().GetForward() + Multiply3x3(GetMatrix(), m_vecCOM);
            ApplyTurnForce(TurnResistance, TurnOffset);
        }

        int16 nWaveHit = (fVolumeUnderWater - fPrevVolume) * 10000.0f;

        if (!bBoatGrounded && bBoatInWater && GetMatrix().GetUp().z > 0.0f)
        {
            if (pBoatHandling->fWaveAudioMult * nWaveHit > 200.0f)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BOAT_HIT_WAVE, pBoatHandling->fWaveAudioMult * nWaveHit);

            if (nWaveHit > 200)
            {
                CVector vecTemp(0.0f, 0.0f, nWaveHit * 0.001f * m_vecMoveSpeed.MagnitudeSqr());
                if (m_vecMoveSpeed.z + vecTemp.z > pHandling->fBrakeDeceleration)
                    vecTemp.z = pHandling->fBrakeDeceleration - m_vecMoveSpeed.z;
                vecTemp.z = MAX(vecTemp.z, 0.0f);
                vecTemp += nWaveHit * -0.01f * pHandling->fBrakeBias * GetMatrix().GetForward() *
                           DotProduct(GetMatrix().GetForward(), m_vecMoveSpeed);
                vecTemp *= m_fMass;

                ApplyMoveForce(vecTemp);
                ApplyTurnForce(vecTemp, CentreOfBuoyancy);
            }
        }

        if (pBoat)
            pBoat->m_fxBuoyancyForce = BuoyancyForce;
        else if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            ((CAutomobile *)this)->GunElevation = BuoyancyForce.Magnitude();  // the Vortex keeps it in GunElevation

        fPrevVolume = fVolumeUnderWater;
    }
    else
    {
        m_nPhysicalFlags.bIsInWater = false;
    }

    if (pBoat)
        pBoat->m_nBoatFlags.bBoatInWater = bBoatInWater;
}

static TweakFloat fSeaPlaneWaterResistance = 30.0f;

void CVehicle::ApplyBoatWaterResistance(tBoatHandlingData *pBoatHandling, float fVolumeUnderWater)
{
    CVector vecDeltaV;

    // m_fMass last: its load and the last product are at columns 98 and 97
    float fWaterResistance = pHandling->fSuspensionForce * 0.001f * fVolumeUnderWater * fVolumeUnderWater * m_fMass;

    if (m_nModelIndex == MODEL_SKIMMER)
        fWaterResistance *= fSeaPlaneWaterResistance;

    float fDragDv = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
    fDragDv = fWaterResistance * (fDragDv * fDragDv + 0.05f);

    // the macro (no inlined CMaths::Abs in the DWARF): its compare is what lets the SLP vectoriser pair the dot
    // product's y and z products on arm64
    fDragDv = 1.0f / ABS(1.0f + fDragDv);

    vecDeltaV.x = CMaths::Pow(pBoatHandling->vecMoveResistance.x * fDragDv, 0.5f * CTimer::GetTimeStep());
    vecDeltaV.y = CMaths::Pow(pBoatHandling->vecMoveResistance.y * fDragDv, 0.5f * CTimer::GetTimeStep());
    vecDeltaV.z = CMaths::Pow(pBoatHandling->vecMoveResistance.z * fDragDv, 0.5f * CTimer::GetTimeStep());

    m_vecMoveSpeed = Multiply3x3(m_vecMoveSpeed, GetMatrix());
    m_vecMoveSpeed.x *= vecDeltaV.x;
    m_vecMoveSpeed.y *= vecDeltaV.y;
    m_vecMoveSpeed.z *= vecDeltaV.z;
    // the forward drag, kept for the pitching force below (fDragDv reused)
    fDragDv = (vecDeltaV.y - 1.0f) * m_vecMoveSpeed.y;
    m_vecMoveSpeed = Multiply3x3(GetMatrix(), m_vecMoveSpeed);

    ApplyTurnForce(fDragDv * m_fMass * GetMatrix().GetForward(), -1.0f * GetMatrix().GetUp());

    if (m_vecMoveSpeed.z > 0.0f)
        m_vecMoveSpeed.z *= vecDeltaV.z;
    else
    {
        float fTemp = 1.0f - vecDeltaV.z;
        m_vecMoveSpeed.z *= fTemp * 0.5 + vecDeltaV.z;
    }
}

static TweakFloat BOAT_SPLASH_FORCE_MULT = 0.075f;
static TweakFloat BOAT_SPLASH_FORCE_CAP = 1.0f;
static TweakFloat SEAPLANE_SPLASH_FORCE_MULT = 3.0f;
static TweakFloat SEAPLANE_SPLASH_FORCE_CAP = 0.5f;

void CVehicle::DoBoatSplashes(float fForceMag)
{
    float fMoveSpeed = m_vecMoveSpeed.MagnitudeSqr();

    if (fMoveSpeed > 0.05f * 0.05f && GetMatrix().GetUp().z > 0.0f && !TheCamera.GetLookingForwardFirstPerson() &&
        IsVisible() && (AutoPilot.Mission != CAutoPilot::MISSION_CRUISE || !(CTimer::m_FrameCounter & 2)))
    {
        CVector camToBoat = GetPosition() - TheCamera.GetPosition();
        camToBoat.z = 0.0f;
        float distToBoat = camToBoat.Magnitude();

        if (distToBoat < 80.0f)
        {
            fForceMag *= CMaths::Sqrt(fMoveSpeed) * BOAT_SPLASH_FORCE_MULT;

            if (GetModelIndex() == MODEL_SKIMMER)
            {
                fForceMag *= SEAPLANE_SPLASH_FORCE_MULT;
                if (fForceMag > SEAPLANE_SPLASH_FORCE_CAP)
                    fForceMag = SEAPLANE_SPLASH_FORCE_CAP;
            }
            else
            {
                if (fForceMag > BOAT_SPLASH_FORCE_CAP)
                    fForceMag = BOAT_SPLASH_FORCE_CAP;
            }

            if (EVERY_N_FRAMES(3) && fForceMag > 0.15f)
            {
                float mult = fForceMag * 0.75f;

                if (AutoPilot.Mission == CAutoPilot::MISSION_CRUISE)
                    mult = MIN(mult * 2.0f, 1.0f);

                uint8 alpha = mult * 128.0f + 0.0f;
                alpha = MIN(alpha, 64);
                float size = mult * 10.0f + 0.75f;
                float life = mult * 2.0f + 0.3f;
                life *= CGeneral::GetRandomNumberInRange(0.8f, 1.2f);

                if (distToBoat > 50.0f)
                {
                    float fade = (80.0f - distToBoat) / 30.0f;
                    alpha = alpha * fade;
                }

                FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f);
                fxMults.m_alpha = MIN(alpha / 255.0f, 1.0f);
                fxMults.m_size = MIN(size * 0.1f, 1.0f);
                fxMults.m_life = MIN(life * 0.2f, 1.0f);

                CVector bbMin = GetColModel().GetBoundBoxMin();
                CVector bbMax = GetColModel().GetBoundBoxMax();
                float fSidePosMultX = 0.7f;
                float fSidePosMultZ = 0.0f;
                if (GetModelIndex() == MODEL_SKIMMER)
                {
                    static float SEAPLANE_SPLASH_SIDE_POS_MULT_X = 0.25f;
                    static float SEAPLANE_SPLASH_SIDE_POS_MULT_Z = 0.85f;
                    fSidePosMultX = SEAPLANE_SPLASH_SIDE_POS_MULT_X;
                    fSidePosMultZ = SEAPLANE_SPLASH_SIDE_POS_MULT_Z;
                }

                CVector splashPosL(bbMin.x * fSidePosMultX, bbMax.y * 0.5f, bbMin.z * fSidePosMultZ);
                splashPosL = GetMatrix() * splashPosL;

                CVector velL = -GetMatrix().GetForward() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velL -= GetMatrix().GetRight() * CGeneral::GetRandomNumberInRange(0.3f, 0.7f);
                velL += GetMatrix().GetUp() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velL *= mult * 10.0f;

                g_fx.m_fxSysBoatSplash->AddParticle(&splashPosL, &velL, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);

                CVector splashPosR(bbMax.x * fSidePosMultX, bbMax.y * 0.5f, bbMin.z * fSidePosMultZ);
                splashPosR = GetMatrix() * splashPosR;

                CVector velR = -GetMatrix().GetForward() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velR += GetMatrix().GetRight() * CGeneral::GetRandomNumberInRange(0.3f, 0.7f);
                velR += GetMatrix().GetUp() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velR *= mult * 10.0f;

                g_fx.m_fxSysBoatSplash->AddParticle(&splashPosR, &velR, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
            }
        }
    }
}

RpMaterial *SetCompAlphaCB(RpMaterial *pMaterial, void *data)
{
    pMaterial->color.alpha = (RwUInt8)(u_native)data;
    return pMaterial;
}

void CVehicle::SetComponentAtomicAlpha(RpAtomic *pAtomic, int32 nAlpha)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    uint32 flags = RpGeometryGetFlags(pGeom);
    RpGeometrySetFlags(pGeom, flags | rpGEOMETRYMODULATEMATERIALCOLOR);
    RpGeometryForAllMaterials(pGeom, SetCompAlphaCB, (void *)nAlpha);
}

void CVehicle::UpdateClumpAlpha()
{
    int32 alpha = CVisibilityPlugins::GetClumpAlpha((RpClump *)GetRwObject());

    if (m_nVehicleFlags.bFadeOut)
    {
        alpha -= 8;
        if (alpha < 0)
            alpha = 0;
    }
    else if (alpha < 255)
    {
        alpha += 16;
        if (alpha > 255)
            alpha = 255;
    }

    CVisibilityPlugins::SetClumpAlpha((RpClump *)GetRwObject(), alpha);
}

// GetVehicleAppearance() is inlined from line 5566 (its DW_TAG_inlined_subroutine, which locals.py doesn't list),
// before the SunGlare test at 5568: an early return of its own. The body's statements are at two tabs, so the
// SunGlare test is the only `if` around them.
void CVehicle::DoSunGlare()
{
    if (m_nPhysicalFlags.bRenderScorched)
        return;
    if (GetMatrix().GetUp().z < 0.0f)
        return;
    if (GetVehicleAppearance() != APR_CAR)
        return;

    if (CWeather::SunGlare > 0.0f)
    {
        CVector Coors, CenterCoors;
        CVector SunCoors, ToSunVector, ToCamVector;
        CVector TriangleCoors[4];
        Int32 TriangleIndices[4], TestIndex;
        Int32 TranglesDone, PointsNotShared;
        float DistToCar;
        float Length;
        UInt8 ColourR, ColourG, ColourB;

        ToCamVector = TheCamera.GetPosition() - GetPosition();
        DistToCar = ToCamVector.Magnitude();
        ToCamVector *= 2.0f / DistToCar;
        SunCoors = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue] + ToCamVector;
        ToSunVector.x = DotProduct(GetMatrix().GetRight(), SunCoors);
        ToSunVector.y = DotProduct(GetMatrix().GetForward(), SunCoors);
        ToSunVector.z = 0.0f;
        ToSunVector.Normalise();

        CVector2D Vec1, Vec2;
        Vec1.x = GetMatrix().GetForward().x;
        Vec1.y = GetMatrix().GetForward().y;
        Vec1.Normalise();
        Vec2.x = ToCamVector.x;
        Vec2.y = ToCamVector.y;
        Vec2.Normalise();
        float Strength = ABS(Vec1.x * Vec2.x + Vec1.y * Vec2.y);
        if (Strength > 0.995f)
            Strength = 1.0f;
        else if (Strength > 0.99f)
            Strength = (Strength - 0.99f) * 200.0f;
        else
            return;

        if (DistToCar > 30.0f)
        {
        }
        else if (DistToCar > 13.0f)
            Strength *= (DistToCar - 13.0f) / 17.0f;
        else
            return;

        Strength *= 0.8f;

        ColourR = Strength * CWeather::SunGlare * (CTimeCycle::GetSunCoreRed() + 2 * 255) / 3.0f;
        ColourG = Strength * CWeather::SunGlare * (CTimeCycle::GetSunCoreGreen() + 2 * 255) / 3.0f;
        ColourB = Strength * CWeather::SunGlare * (CTimeCycle::GetSunCoreBlue() + 2 * 255) / 3.0f;

        CColModel *pColModel = &GetColModel();
        CCollisionData *pColData = pColModel->GetCollisionData();

        CCollision::CalculateTrianglePlanes(pColData);

        for (TranglesDone = 0; TranglesDone <= pColData->m_nNoOfTriangles - 2; TranglesDone += 2)
        {
            TriangleIndices[0] = pColData->m_pTriangleArray[TranglesDone].m_nIndex1;
            TriangleCoors[0].x = pColData->m_pTriCompressedVectorArray[TriangleIndices[0]].x;
            TriangleCoors[0].y = pColData->m_pTriCompressedVectorArray[TriangleIndices[0]].y;
            TriangleCoors[0].z = pColData->m_pTriCompressedVectorArray[TriangleIndices[0]].z;

            if (TriangleCoors[0].z > 0.0f)
            {
                TriangleIndices[1] = pColData->m_pTriangleArray[TranglesDone].m_nIndex2;
                TriangleCoors[1].x = pColData->m_pTriCompressedVectorArray[TriangleIndices[1]].x;
                TriangleCoors[1].y = pColData->m_pTriCompressedVectorArray[TriangleIndices[1]].y;
                TriangleCoors[1].z = pColData->m_pTriCompressedVectorArray[TriangleIndices[1]].z;
                TriangleIndices[2] = pColData->m_pTriangleArray[TranglesDone].m_nIndex3;
                TriangleCoors[2].x = pColData->m_pTriCompressedVectorArray[TriangleIndices[2]].x;
                TriangleCoors[2].y = pColData->m_pTriCompressedVectorArray[TriangleIndices[2]].y;
                TriangleCoors[2].z = pColData->m_pTriCompressedVectorArray[TriangleIndices[2]].z;

                PointsNotShared = 0;
                TestIndex = pColData->m_pTriangleArray[TranglesDone + 1].m_nIndex1;
                if (TestIndex != TriangleIndices[0] && TestIndex != TriangleIndices[1] &&
                    TestIndex != TriangleIndices[2])
                {
                    TriangleCoors[3].x = pColData->m_pTriCompressedVectorArray[TestIndex].x;
                    TriangleCoors[3].y = pColData->m_pTriCompressedVectorArray[TestIndex].y;
                    TriangleCoors[3].z = pColData->m_pTriCompressedVectorArray[TestIndex].z;
                    PointsNotShared++;
                }
                TestIndex = pColData->m_pTriangleArray[TranglesDone + 1].m_nIndex2;
                if (TestIndex != TriangleIndices[0] && TestIndex != TriangleIndices[1] &&
                    TestIndex != TriangleIndices[2])
                {
                    TriangleCoors[3].x = pColData->m_pTriCompressedVectorArray[TestIndex].x;
                    TriangleCoors[3].y = pColData->m_pTriCompressedVectorArray[TestIndex].y;
                    TriangleCoors[3].z = pColData->m_pTriCompressedVectorArray[TestIndex].z;
                    PointsNotShared++;
                }
                TestIndex = pColData->m_pTriangleArray[TranglesDone + 1].m_nIndex3;
                if (TestIndex != TriangleIndices[0] && TestIndex != TriangleIndices[1] &&
                    TestIndex != TriangleIndices[2])
                {
                    TriangleCoors[3].x = pColData->m_pTriCompressedVectorArray[TestIndex].x;
                    TriangleCoors[3].y = pColData->m_pTriCompressedVectorArray[TestIndex].y;
                    TriangleCoors[3].z = pColData->m_pTriCompressedVectorArray[TestIndex].z;
                    PointsNotShared++;
                }

                if (PointsNotShared == 1)
                {
                    CenterCoors = (TriangleCoors[0] + TriangleCoors[1] + TriangleCoors[2] + TriangleCoors[3]) * 0.25f;
                    Length =
                        MIN(ABS(CenterCoors.x - TriangleCoors[0].x), ABS(CenterCoors.y - TriangleCoors[0].y)) * 1.4f;
                    if (Length > 0.6f)
                    {
                        Coors = GetMatrix() * (CenterCoors + Length * ToSunVector);
                        Coors += ToCamVector;
                        CCoronas::RegisterCorona((u_native)this + 27 + TranglesDone, NULL, ColourR, ColourG, ColourB,
                                                 255, Coors, CWeather::SunGlare * 0.9f, 90.0f,
                                                 CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                                 CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF,
                                                 0.0f, false, 1.5f, false, 15.0f, false, false);
                    }
                }
            }
        }
    }
}

void CVehicle::UpdatePassengerList()
{
    bool bHasPassenger = false;
    if (m_nNumPassengers)
    {
        for (int i = 0; i < 8; i++)
        {
            if (pPassengers[i])
            {
                bHasPassenger = true;
                break;
            }
        }
    }
    if (!bHasPassenger)
        m_nNumPassengers = 0;
}

CPed *CVehicle::PickRandomPassenger()
{
    Int32 Random = CGeneral::GetRandomNumberInRange(0, 8);
    for (Int32 C = 0; C < 8; C++)
    {
        Int32 TestPassenger = (Random + C) % 8;
        if (pPassengers[TestPassenger])
            return pPassengers[TestPassenger];
    }
    return NULL;
}

float fSpeedMult[6] = {0.8f, 0.75f, 0.85f, 0.9f, 0.85f, 0.85f};
float fDamagePosSpeedShift = 0.4f;

void CVehicle::AddDamagedVehicleParticles()
{
    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        return;

    // the DWARF declares bElectric (const 0: its `= true` was speculated away) in the 650 test's block, before the
    // 250 test, and has no name local: each branch creates its own fx system
    if (m_nHealth < 650.0f)
    {
        bool bElectric = false;
        if (pHandling->Transmission.m_nEngineType == 'E')
            bElectric = true;

        if (m_nHealth >= VEHICLE_HEALTH_ON_FIRE && !m_nPhysicalFlags.bIsInWater)
        {
            RwMatrix *pParentMat = GetRwMatrix();
            if (pParentMat)
            {
                if (m_fxSysEngOverheat == NULL)
                {
                    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
                    CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);
                    if (bElectric)
                        m_fxSysEngOverheat =
                            g_fxMan.CreateFxSystem("overheat_car_electric", (RwV3d *)&engineOffset, pParentMat, false);
                    else
                        m_fxSysEngOverheat =
                            g_fxMan.CreateFxSystem("overheat_car", (RwV3d *)&engineOffset, pParentMat, false);
                    if (m_fxSysEngOverheat)
                        m_fxSysEngOverheat->Play();
                }
            }
            if (m_fxSysEngOverheat)
            {
                // the smoke thickens as the health falls from 650 to 250
                float ratio = 1.0f + (m_nHealth - VEHICLE_HEALTH_ON_FIRE) / -400.0f;
                m_fxSysEngOverheat->SetConstTime(true, ratio);
                RwV3d velAdd = m_vecMoveSpeed * 50.0f;
                m_fxSysEngOverheat->SetVelAdd(&velAdd);
            }
            return;
        }
    }
    if (m_fxSysEngOverheat)
    {
        m_fxSysEngOverheat->Kill();
        m_fxSysEngOverheat = NULL;
    }
}

void CVehicle::MakeDirty(CColPoint &WheelColPoint)
{
    if (g_surfaceInfos.IsWater(WheelColPoint.m_dataB.m_nSurfaceType) || CWeather::IsRaining())
    {
        if (nBodyDirtLevel > 1.0f)
            nBodyDirtLevel += CTimer::GetTimeStep() * -0.01f;
    }
    else if (g_surfaceInfos.MakesCarDirty(WheelColPoint.m_dataB.m_nSurfaceType))
    {
        if (m_vecMoveSpeed.Magnitude2D() > 0.06f)
            nBodyDirtLevel = MIN(nBodyDirtLevel + CTimer::GetTimeStep() * 0.003f, 15.0f);
    }
    else if (g_surfaceInfos.MakesCarClean(WheelColPoint.m_dataB.m_nSurfaceType))
    {
        if (m_vecMoveSpeed.Magnitude2D() > 0.04f)
        {
            if (nBodyDirtLevel > 4.0f)
                nBodyDirtLevel = MAX(nBodyDirtLevel + CTimer::GetTimeStep() * -0.02f, 4.0f);
        }
    }
}

bool32 CVehicle::AddWheelDirtAndWater(CColPoint &WheelColPoint, bool32 bProduceWheelDrops, bool8 bWheelsSpinning,
                                      bool8 bWheelInWater)
{
    // what the caller does next: burning rubber smoke where this added no particles (or gravel's)
    enum
    {
        ADD_BURNING_RUBBER = 1,
        NO_BURNING_RUBBER = 0
    };

    if (bProduceWheelDrops || g_surfaceInfos.IsSand(WheelColPoint.m_dataB.m_nSurfaceType))
    {
        if (bWheelInWater)
            g_fx.AddWheelSpray(this, WheelColPoint.m_vecPosition, bWheelsSpinning, true, m_lightingFromCollision);
        else if (g_surfaceInfos.CreatesWheelGrass(WheelColPoint.m_dataB.m_nSurfaceType))
            g_fx.AddWheelGrass(this, WheelColPoint.m_vecPosition, bWheelsSpinning, m_lightingFromCollision);
        else if (g_surfaceInfos.CreatesWheelGravel(WheelColPoint.m_dataB.m_nSurfaceType))
        {
            g_fx.AddWheelGravel(this, WheelColPoint.m_vecPosition, bWheelsSpinning, m_lightingFromCollision);
            return ADD_BURNING_RUBBER;
        }
        else if (g_surfaceInfos.CreatesWheelMud(WheelColPoint.m_dataB.m_nSurfaceType))
            g_fx.AddWheelMud(this, WheelColPoint.m_vecPosition, bWheelsSpinning, m_lightingFromCollision);
        else if (g_surfaceInfos.CreatesWheelDust(WheelColPoint.m_dataB.m_nSurfaceType))
        {
            if (CWeather::WetRoads <= 0.0f || CGeneral::GetRandomNumberInRange(CWeather::WetRoads, 1.01f) <= 0.5f)
                g_fx.AddWheelDust(this, WheelColPoint.m_vecPosition, bWheelsSpinning, m_lightingFromCollision);
        }
        else if (g_surfaceInfos.CreatesWheelSand(WheelColPoint.m_dataB.m_nSurfaceType))
        {
            if (CWeather::WetRoads <= 0.0f || CGeneral::GetRandomNumberInRange(CWeather::WetRoads, 1.01f) <= 0.5f)
                g_fx.AddWheelSand(this, WheelColPoint.m_vecPosition, bWheelsSpinning, m_lightingFromCollision);
        }
        else if (g_surfaceInfos.CreatesWheelSpray(WheelColPoint.m_dataB.m_nSurfaceType) && CWeather::WetRoads > 0.4f &&
                 !CCullZones::CamNoRain())
            g_fx.AddWheelSpray(this, WheelColPoint.m_vecPosition, bWheelsSpinning, false, m_lightingFromCollision);
        else
            return ADD_BURNING_RUBBER;
    }
    return NO_BURNING_RUBBER;
}

void CVehicle::AddWaterSplashParticles()
{
    CVector vec = TheCamera.GetPosition() - GetPosition();
    if (vec.MagnitudeSqr() > 100.0f)
        return;

    CVehicleModelInfo *pModelInfo;
    CColModel *pColModel = &GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    int32 numTr = pColData->m_nNoOfTriangles;
    for (int32 i = 0; i < numTr; i++)
    {
        CVector v1, v2, v3;
        pColData->GetTrianglePoint(v1, pColData->m_pTriangleArray[i].m_nIndex1);
        CVector p1 = GetMatrix() * v1;
        pColData->GetTrianglePoint(v2, pColData->m_pTriangleArray[i].m_nIndex2);
        CVector p2 = GetMatrix() * v2;
        pColData->GetTrianglePoint(v3, pColData->m_pTriangleArray[i].m_nIndex3);
        CVector p3 = GetMatrix() * v3;

        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.35f, 0.02f, 0.0f, 0.03f);

        CVector p12 = p2 - p1;
        CVector p23 = p3 - p2;
        int32 splashCount = 1 + int32(CWeather::Rain * 2.0f);
        for (int32 j = 0; j < splashCount; j++)
        {
            float alpha = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            float beta = CGeneral::GetRandomNumberInRange(0.0f, alpha);
            CVector pos = p1 + alpha * p12 + beta * p23;
            RwV3d zeroVec = {0.0f, 0.0f, 0.0f};
            g_fx.m_fxSysSplash->AddParticle(&pos, &zeroVec, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
        }
    }
}

void CVehicle::AddExhaustParticles()
{
    if (m_nFlags.bOffscreen)
        return;

    CVector vec = TheCamera.GetPosition() - GetPosition();
    float distSqr = vec.MagnitudeSqr();
    if (distSqr > 256.0f)
        return;
    if (distSqr > 64.0f && !((CTimer::m_FrameCounter + GetModelIndex()) & 1))
        return;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CVector exhaustPos = pModelInfo->GetPosnOnVehicle(VEHICLE_EXHAUST_POSN);
    CVector exhaustPos2 = pModelInfo->GetPosnOnVehicle(VEHICLE_EXHAUST_POSN);
    exhaustPos2.x = -exhaustPos2.x;
    CMatrix matrix(GetMatrix());

    bool bDoubleExhausts = GetHasDualExhausts();

    if (GetVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)this)->CalculateLeanMatrix();
        matrix = ((CBike *)this)->m_LeanMatrix;

        switch (GetModelIndex())
        {
        case MODEL_FCR900:
            if (m_comp1 == 1 || m_comp1 == 2)
                bDoubleExhausts = true;
            break;
        case MODEL_NRG500:
            if (m_comp1 == 0 || m_comp1 == 1)
                exhaustPos2 = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_C_POSN);
            break;
        case MODEL_BF400:
            if (m_comp1 == 2)
                bDoubleExhausts = true;
            break;
        }
    }

    float fDoExhaustLimitCar = 2.5f;
    float fDoExtraGasCar = 0.5f;

    if (exhaustPos != CVector(0.0f, 0.0f, 0.0f))
    {
        CVector prtVel;
        prtVel.z = 0.0f;

        if (DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) < 0.05f)
        {
            static float speed = CGeneral::GetRandomNumberInRange(-1.8f, -0.9f);
            prtVel.x = GetMatrix().GetForward().x * speed;
            prtVel.y = GetMatrix().GetForward().y * speed;
        }
        else
        {
            prtVel.x = m_vecMoveSpeed.x * 30.0f;
            prtVel.y = m_vecMoveSpeed.y * 30.0f;
        }

        CVector pos1 = matrix * exhaustPos;
        CVector pos2;

        bool8 inWater1 = false;
        bool8 inWater2 = false;
        if (m_nPhysicalFlags.bForceFullWaterCheck)
        {
            float waterLevel;
            if (CWaterLevel::GetWaterLevel(pos1.x, pos1.y, pos1.z, &waterLevel, true, NULL))
            {
                if (waterLevel >= pos1.z)
                    inWater1 = true;
            }
        }

        if (bDoubleExhausts)
        {
            pos2 = matrix * exhaustPos2;
            if (m_nPhysicalFlags.bForceFullWaterCheck)
            {
                float waterLevel;
                if (CWaterLevel::GetWaterLevel(pos2.x, pos2.y, pos2.z, &waterLevel, true, NULL))
                {
                    if (waterLevel >= pos2.z)
                        inWater2 = true;
                }
            }
        }

        if ((GetGasPedal() + 1.1f) * CGeneral::GetRandomNumberInRange(1.0f, 3.0f) > fDoExhaustLimitCar)
        {
            float fSpeed = m_vecMoveSpeed.Magnitude();
            float alpha = MAX(0.25f - fSpeed * 0.5f, 0.0f);
            float life = MAX(0.2f - fSpeed * 0.5f, 0.0f);

            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, alpha, 0.2f, 1.0f, life);

            for (int i = 0; i < 2; i++)
            {
                if (inWater1)
                {
                    fxMults.m_alpha = alpha * 0.5f;
                    fxMults.m_size = 0.6f;
                    g_fx.m_fxSysBubble->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, -1.0f, m_lightingFromCollision,
                                                    0.6f, false);
                }
                else
                    g_fx.m_fxSysSmoke2->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, -1.0f, m_lightingFromCollision,
                                                    0.6f, false);

                if (bDoubleExhausts)
                {
                    if (inWater2)
                    {
                        fxMults.m_alpha = alpha * 0.5f;
                        fxMults.m_size = 0.6f;
                        g_fx.m_fxSysBubble->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, -1.0f, m_lightingFromCollision,
                                                        0.6f, false);
                    }
                    else
                        g_fx.m_fxSysSmoke2->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, -1.0f, m_lightingFromCollision,
                                                        0.6f, false);
                }

                if (GetGasPedal() > fDoExtraGasCar && m_nCurrentGear < 3)
                {
                    if (CGeneral::GetRandomNumber() & 1)
                    {
                        if (inWater1)
                        {
                            fxMults.m_alpha = alpha * 0.5f;
                            fxMults.m_size = 0.6f;
                            g_fx.m_fxSysBubble->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, -1.0f,
                                                            m_lightingFromCollision, 0.6f, false);
                        }
                        else
                            g_fx.m_fxSysSmoke2->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, -1.0f,
                                                            m_lightingFromCollision, 0.6f, false);
                    }
                    else if (bDoubleExhausts)
                    {
                        if (inWater2)
                        {
                            fxMults.m_alpha = alpha * 0.5f;
                            fxMults.m_size = 0.6f;
                            g_fx.m_fxSysBubble->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, -1.0f,
                                                            m_lightingFromCollision, 0.6f, false);
                        }
                        else
                            g_fx.m_fxSysSmoke2->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, -1.0f,
                                                            m_lightingFromCollision, 0.6f, false);
                    }
                }
            }
        }
    }
}

// nOptionFlags: 2 leaves skidmarks even while the wheel grips, 4 adds nothing (smoke or skidmarks) while it skids
uint32 CVehicle::AddSingleWheelParticles(tWheelState nWheelState, uint32 nWheelStatus, float fSusRatio, float fSpeed,
                                         CColPoint *pColPoint, CVector *pVecPos, float fOutsideVec, int32 nWheelIndex,
                                         uint32 nSkidmarkType, bool *pBloody, uint32 nOptionFlags)
{
    CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);

    if (m_nFlags.bOffscreen)
        return 0;

    CVector vec = TheCamera.GetPosition() - GetPosition();
    float distSqr = vec.MagnitudeSqr();
    if (distSqr > 625.0f && !m_nVehicleFlags.bAlwaysSkidMarks)
        return 0;

    bool8 doRubberParticles = true;
    if (distSqr > 400.0f)
    {
        if ((CTimer::m_FrameCounter + GetModelIndex()) & 3)
            doRubberParticles = false;
    }
    else if (!pPlayerVehicle || distSqr > 64.0f)
    {
        if ((CTimer::m_FrameCounter + GetModelIndex()) & 1)
            doRubberParticles = false;
    }

    if (fSusRatio >= 1.0f)
        return 0;

    bool8 wheelInWater = false;
    if (g_surfaceInfos.IsWater(pColPoint->m_dataB.m_nSurfaceType))
        wheelInWater = true;
    else if (m_nPhysicalFlags.bForceFullWaterCheck)
    {
        float waterLevel;
        if (CWaterLevel::GetWaterLevel(pVecPos->x, pVecPos->y, pVecPos->z, &waterLevel, true, NULL) == true)
        {
            if (waterLevel >= pVecPos->z)
                wheelInWater = true;
        }
    }

    bool bProduceWheelDrops = fSpeed < 1.0f;

    if (nWheelStatus == DT_WHEEL_BURST && (nWheelState == WS_SPINNING || fSpeed > 0.1f) &&
        g_surfaceInfos.GetFrictionEffect(pColPoint->m_dataB.m_nSurfaceType) == FRICTION_FX_SPARKS)
    {
        float fSpeedAlongNormal;
        CVector vecSparkVel;
        CVector vecSparkPos;
        bool bSlowSpeedSpinning = nWheelState == WS_SPINNING && fSpeed < 0.2f;
        CVector sparkVel = m_vecMoveSpeed * -50.0f;
        float numParticles = fSpeed * 32.0f;
        if (bSlowSpeedSpinning)
        {
            sparkVel = GetGasPedal() * GetMatrix().GetForward() * -12.0f;
            numParticles = 10.0f;
        }
        CVector sparkDir = CVector(sparkVel.x, sparkVel.y, sparkVel.z + 2.5f);
        float sparkSpeed = sparkDir.NormaliseAndMag();
        CVector vecMoveSpeed = m_vecMoveSpeed;
        g_fx.AddSparks(*pVecPos, sparkDir, sparkSpeed, (int32)numParticles, vecMoveSpeed, true, 0.1f, 0.3f);
        AudioEngine.ReportCollision(this, FindPlayerPed(0), pColPoint->m_dataA.m_nSurfaceType,
                                    pColPoint->m_dataB.m_nSurfaceType, *pVecPos, NULL, 1.0f, 1.0f, false, true);
    }

    MakeDirty(*pColPoint);

    switch (nWheelState)
    {
    case WS_SPINNING:
        if (AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, true, wheelInWater) && doRubberParticles)
        {
            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, 0.5f, 1.0f, 1.0f, 0.5f);
            if (m_vecMoveSpeed.Magnitude() > 0.15f)
            {
                fxMults.m_alpha = 0.3f;
                fxMults.m_size = 0.5f;
            }
            int32 vehicleType = GetVehicleType();
            if (vehicleType == VEHICLE_TYPE_QUADBIKE || vehicleType == VEHICLE_TYPE_BIKE)
                fxMults.m_size *= 0.5f;
            else if (vehicleType == VEHICLE_TYPE_BMX)
            {
                fxMults.m_size *= 0.2f;
                fxMults.m_life *= 0.3f;
            }
            float absGasPedal = CMaths::Abs(m_fGasPedal);
            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, absGasPedal * m_vecMoveSpeed.x * -30.0f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, absGasPedal * m_vecMoveSpeed.y * -30.0f);
            vel.z = (rand() % 10000) * 0.0001f * 0.8f + 0.0f;
            fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
            fxMults.m_red = fxMults.m_green = fxMults.m_blue * 0.9f;
            g_fx.m_fxSysSmoke2->AddParticle(pVecPos, &vel, 0.0f, &fxMults, -1.0f, m_lightingFromCollision, 0.6f, false);
        }
        if (nWheelStatus != DT_WHEEL_BURST)
        {
            CVector wheelPos = *pVecPos;
            if (GetModelIndex() == MODEL_QUAD)
            {
                if (nWheelIndex < 2)
                    wheelPos += GetMatrix().GetRight() * 0.15f;
                else
                    wheelPos -= GetMatrix().GetRight() * 0.15f;
            }
            if (!wheelInWater)
                CSkidmarks::RegisterOne((u_native)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x,
                                        GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                        FindWheelWidth(nWheelIndex & 1));
        }
        break;
    case WS_SKIDDING:
        if (nOptionFlags & 4)
            break;
        if (fSpeed > 0.03f && AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, false, wheelInWater) &&
            doRubberParticles)
        {
            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, 0.5f, 0.7f, 1.0f, 0.3f);
            RwV3d vel = {0.0f, 0.0f, 0.5f};
            float particlesPerMeter = 2.0f;
            int32 vehicleType = GetVehicleType();
            if (vehicleType == VEHICLE_TYPE_QUADBIKE || vehicleType == VEHICLE_TYPE_BIKE)
            {
                fxMults.m_size *= 0.5f;
                particlesPerMeter = 3.0f;
            }
            else if (vehicleType == VEHICLE_TYPE_BMX)
            {
                fxMults.m_size *= 0.2f;
                fxMults.m_life *= 0.3f;
                particlesPerMeter = 3.0f;
            }
            CVector moveVec = m_vecMoveSpeed * CTimer::GetTimeStep();
            float vehSpeed = moveVec.Magnitude();
            int32 numParticles = (int32)(particlesPerMeter * vehSpeed);
            if (numParticles < 1)
                numParticles = 1;
            for (int32 i = 0; i < numParticles; i++)
            {
                fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
                fxMults.m_red = fxMults.m_green = fxMults.m_blue * 0.9f;
                CVector pos = *pVecPos - moveVec * (1.0f - (float)i / (float)numParticles);
                g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel, 0.3f, &fxMults, -1.0f, m_lightingFromCollision, 0.6f,
                                                false);
            }
        }
        if (nWheelStatus != DT_WHEEL_BURST)
        {
            CVector wheelPos = *pVecPos;
            if (GetModelIndex() == MODEL_QUAD)
            {
                if (nWheelIndex < 2)
                    wheelPos += GetMatrix().GetRight() * 0.15f;
                else
                    wheelPos -= GetMatrix().GetRight() * 0.15f;
            }
            if (!wheelInWater)
                CSkidmarks::RegisterOne((u_native)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x,
                                        GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                        FindWheelWidth(nWheelIndex & 1));
        }
        break;
    case WS_LOCKED:
        if (fSpeed > 0.03f && AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, false, wheelInWater) &&
            doRubberParticles)
        {
            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, 0.5f, 0.7f, 1.0f, 0.3f);
            RwV3d vel = {0.0f, 0.0f, 0.5f};
            float particlesPerMeter = 2.0f;
            int32 vehicleType = GetVehicleType();
            if (vehicleType == VEHICLE_TYPE_QUADBIKE || vehicleType == VEHICLE_TYPE_BIKE)
            {
                fxMults.m_size *= 0.5f;
                particlesPerMeter = 3.0f;
            }
            else if (vehicleType == VEHICLE_TYPE_BMX)
            {
                fxMults.m_size *= 0.2f;
                fxMults.m_life *= 0.3f;
                particlesPerMeter = 3.0f;
            }
            CVector moveVec = m_vecMoveSpeed * CTimer::GetTimeStep();
            float vehSpeed = moveVec.Magnitude();
            int32 numParticles = (int32)(particlesPerMeter * vehSpeed);
            if (numParticles < 1)
                numParticles = 1;
            for (int32 i = 0; i < numParticles; i++)
            {
                fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
                fxMults.m_red = fxMults.m_green = fxMults.m_blue * 0.9f;
                CVector pos = *pVecPos - moveVec * (1.0f - (float)i / (float)numParticles);
                g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel, 0.3f, &fxMults, -1.0f, m_lightingFromCollision, 0.6f,
                                                false);
            }
        }
        if (nWheelStatus != DT_WHEEL_BURST)
        {
            CVector wheelPos = *pVecPos;
            if (GetModelIndex() == MODEL_QUAD)
            {
                if (nWheelIndex < 2)
                    wheelPos += GetMatrix().GetRight() * 0.15f;
                else
                    wheelPos -= GetMatrix().GetRight() * 0.15f;
            }
            if (!wheelInWater)
                CSkidmarks::RegisterOne((u_native)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x,
                                        GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                        FindWheelWidth(nWheelIndex & 1));
        }
        break;
    default:
        if (fSpeed > 0.03f)
            AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, false, wheelInWater);
        if (((m_nVehicleFlags.bAlwaysSkidMarks && (nWheelIndex & 1) && m_vecMoveSpeed.Magnitude2D() > 0.04f) ||
             *pBloody || (nOptionFlags & 2)) &&
            nWheelStatus != DT_WHEEL_BURST)
        {
            CVector wheelPos = *pVecPos;
            if (GetModelIndex() == MODEL_QUAD)
            {
                if (nWheelIndex < 2)
                    wheelPos += GetMatrix().GetRight() * 0.15f;
                else
                    wheelPos -= GetMatrix().GetRight() * 0.15f;
            }
            if (!wheelInWater)
                CSkidmarks::RegisterOne((u_native)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x,
                                        GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                        FindWheelWidth(nWheelIndex & 1));
        }
        break;
    }
    return 0;
}

bool CVehicle::GetSpecialColModel()
{
    int32 i;

    if (m_nSpecialColModel >= 0 && m_aSpecialColVehicle[m_nSpecialColModel] == this)
        return true;

    for (i = 0; i < 4; i++)
    {
        if (m_aSpecialColVehicle[i] == NULL)
        {
            m_nSpecialColModel = i;
            m_nPhysicalFlags.bUsingSpecialColModel = true;
            m_aSpecialColVehicle[i] = this;
            RegisterReference((CEntity **)&m_aSpecialColVehicle[i]);
            CCollision::RemoveTrianglePlanes(&m_aSpecialColModel[i]);
            if (m_aSpecialColModel[i].GetCollisionData() == NULL)
                m_aSpecialColModel[i].AllocateData();
            m_aSpecialColModel[i] = CModelInfo::GetColModel(m_nModelIndex);
            m_aSpecialHydraulicData[i].fJackedUpper = 100.0f;
            m_aSpecialHydraulicData[i].aScriptControl[0] = 0.0f;
            m_aSpecialHydraulicData[i].aScriptControl[1] = 0.0f;
            m_aSpecialHydraulicData[i].aScriptControl[2] = 0.0f;
            m_aSpecialHydraulicData[i].aScriptControl[3] = 0.0f;
            return true;
        }
    }
    return false;
}

AnimationId aDriveAnimIdsLow[4] = {ANIM_STD_CAR_SIT_LO, ANIM_STD_CAR_DRIVE_LEFT_LO, ANIM_STD_CAR_DRIVE_RIGHT_LO,
                                   ANIM_STD_CAR_LOOKBEHIND};
AnimationId aDriveAnimIdsBoat[4] = {ANIM_STD_BOAT_DRIVE, ANIM_STD_BOAT_DRIVE_LEFT, ANIM_STD_BOAT_DRIVE_RIGHT,
                                    ANIM_STD_BOAT_LOOKBEHIND};
AnimationId aDriveAnimIdsBad[4] = {ANIM_STD_CAR_SIT_BAD, ANIM_STD_CAR_DRIVE_LEFT_BAD, ANIM_STD_CAR_DRIVE_RIGHT_BAD,
                                   ANIM_STD_CAR_LOOKBEHIND_BAD};
AnimationId aDriveAnimIdsBadSlow[4] = {ANIM_STD_CAR_SIT_BAD, ANIM_STD_CAR_DRIVE_LEFT_BAD_SLOW,
                                       ANIM_STD_CAR_DRIVE_RIGHT_BAD_SLOW, ANIM_STD_CAR_LOOKBEHIND_BAD};
AnimationId aDriveAnimIdsStd[4] = {ANIM_STD_CAR_SIT, ANIM_STD_CAR_DRIVE_LEFT, ANIM_STD_CAR_DRIVE_RIGHT,
                                   ANIM_STD_CAR_LOOKBEHIND};
AnimationId aDriveAnimIdsStdSlow[4] = {ANIM_STD_CAR_SIT, ANIM_STD_CAR_DRIVE_LEFT_SLOW, ANIM_STD_CAR_DRIVE_RIGHT_SLOW,
                                       ANIM_STD_CAR_LOOKBEHIND};
AnimationId aDriveAnimIdsPro[4] = {ANIM_STD_CAR_SIT_PRO, ANIM_STD_CAR_DRIVE_LEFT_PRO, ANIM_STD_CAR_DRIVE_RIGHT_PRO,
                                   ANIM_STD_CAR_LOOKBEHIND_PRO};
AnimationId aDriveAnimIdsProSlow[4] = {ANIM_STD_CAR_SIT_PRO, ANIM_STD_CAR_DRIVE_LEFT_PRO_SLOW,
                                       ANIM_STD_CAR_DRIVE_RIGHT_PRO_SLOW, ANIM_STD_CAR_LOOKBEHIND_PRO};
AnimationId aDriveAnimIdsTruck[4] = {ANIM_STD_CAR_SIT_TRUCK, ANIM_STD_CAR_DRIVE_LEFT_TRUCK,
                                     ANIM_STD_CAR_DRIVE_RIGHT_TRUCK, ANIM_STD_CAR_LOOKBEHIND_TRUCK};
AnimationId aDriveAnimIdsKart[4] = {ANIM_STD_CAR_SIT_KART, ANIM_STD_CAR_DRIVE_LEFT_KART, ANIM_STD_CAR_DRIVE_RIGHT_KART,
                                    ANIM_STD_CAR_LOOKBEHIND_KART};

void CVehicle::ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim)
{
    if (m_nFlags.bOffscreen)
        return;

    if (!pPed->IsPlayer())
        return;

    CAnimBlendAssociation *pAnimRadio =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_RADIO);
    if (playRadioAnim)
        pAnimRadio = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_RADIO, 4.0f);

    if (pAnimRadio)
        return;

    float vehSpeed = m_vecMoveSpeed.Magnitude();

    AnimationId *pAnimIds;
    if (m_nVehicleFlags.bLowVehicle)
        pAnimIds = aDriveAnimIdsLow;
    else if (GetBaseVehicleType() == VEHICLE_TYPE_BOAT && !(pHandling->mFlags & MF_SIT_IN_BOAT))
        pAnimIds = aDriveAnimIdsBoat;
    else if (CVehicleAnimGroupData::UseKartDriveAnims(pHandling->AnimGroup))
        pAnimIds = aDriveAnimIdsKart;
    else if (CVehicleAnimGroupData::UseTruckDriveAnims(pHandling->AnimGroup))
        pAnimIds = aDriveAnimIdsTruck;
    else if (CStats::GetStatValue(160) >= 50.0f)  // DRIVING_SKILL (the integer stats' enum isn't in the original's CU)
    {
        if (vehSpeed > 0.4f)
            pAnimIds = aDriveAnimIdsPro;
        else
            pAnimIds = aDriveAnimIdsProSlow;
    }
    else
    {
        if (vehSpeed > 0.4f)
            pAnimIds = aDriveAnimIdsStd;
        else
            pAnimIds = aDriveAnimIdsStdSlow;
    }

    CAnimBlendAssociation *pAnimDrive;
    CAnimBlendAssociation *pAnimLeft;
    CAnimBlendAssociation *pAnimRight;
    CAnimBlendAssociation *pAnimRev;
    CAnimBlendAssociation *pAnimDriveBy;
    float fBlendAmount;

    pAnimDrive = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, pAnimIds[0]);
    pAnimLeft = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, pAnimIds[1]);
    pAnimRight = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, pAnimIds[2]);
    pAnimRev = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, pAnimIds[3]);

    if (pAnimDrive == NULL)
    {
        if (RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_SIT))
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[0], 4.0f);
        return;
    }

    if (pAnimDrive->GetBlendAmount() < 1.0f)
        return;

    if (pAnimRev && TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON &&
        TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking == LOOKING_LEFT)
        pAnimRev->SetBlendDelta(-1000.0f);

    pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_LEFT);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_RIGHT);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_LEFT_LO);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_RIGHT_LO);

    if (!m_nVehicleFlags.bLowVehicle && m_fGasPedal < 0.0f && !pAnimDriveBy && GetVehicleAppearance() != APR_HELI &&
        GetVehicleAppearance() != APR_PLANE)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON &&
            TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking == LOOKING_LEFT)
            return;

        if (pAnimRev == NULL || (pAnimRev->GetBlendAmount() < 1.0f && pAnimRev->GetBlendDelta() <= 0.0f))
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[3], 4.0f);
    }
    else
    {
        if (m_fSteerAngle == 0.0f || pAnimDriveBy)
        {
            if (pAnimLeft)
                pAnimLeft->SetBlendDelta(-4.0f);
            if (pAnimRight)
                pAnimRight->SetBlendDelta(-4.0f);
            if (pAnimRev)
                pAnimRev->SetBlendDelta(-4.0f);
        }
        else if (m_fSteerAngle > 0.0f)
        {
            fBlendAmount = m_fSteerAngle / 0.61f;
            fBlendAmount = MAX(fBlendAmount, 0.0f);
            fBlendAmount = MIN(fBlendAmount, 1.0f);
            if (pAnimRight)
            {
                pAnimRight->SetBlendAmount(0.0f);
                pAnimRight->SetBlendDelta(0.0f);
            }
            if (pAnimLeft)
            {
                pAnimLeft->SetBlendAmount(fBlendAmount);
                pAnimLeft->SetBlendDelta(0.0f);
            }
            else
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[1], 4.0f);
            if (pAnimRev)
                pAnimRev->SetBlendDelta(-4.0f);
        }
        else
        {
            fBlendAmount = m_fSteerAngle / -0.61f;
            fBlendAmount = MAX(fBlendAmount, 0.0f);
            fBlendAmount = MIN(fBlendAmount, 1.0f);
            if (pAnimLeft)
            {
                pAnimLeft->SetBlendAmount(0.0f);
                pAnimLeft->SetBlendDelta(0.0f);
            }
            if (pAnimRight)
            {
                pAnimRight->SetBlendAmount(fBlendAmount);
                pAnimRight->SetBlendDelta(0.0f);
            }
            else
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[2], 4.0f);
            if (pAnimRev)
                pAnimRev->SetBlendDelta(-4.0f);
        }
    }
}

static RpClump *gpClumpToAddTo;

void CVehicle::SetGettingInFlags(uint8 nGettingIn)
{
    m_nGettingInFlags |= nGettingIn;
}

void CVehicle::SetGettingOutFlags(uint8 nGettingOut)
{
    m_nGettingOutFlags |= nGettingOut;
}

void CVehicle::ClearGettingInFlags(uint8 nGettingIn)
{
    m_nGettingInFlags &= ~nGettingIn;
}

void CVehicle::ClearGettingOutFlags(uint8 nGettingOut)
{
    m_nGettingOutFlags &= ~nGettingOut;
}

void CVehicle::SetWindowOpenFlag(uint8 nDoor)
{
    RwFrame *pFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, nDoor);
    if (pFrame)
        RwFrameForAllObjects(pFrame, CVehicleModelInfo::SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTRENDERALPHA);
}

void CVehicle::ClearWindowOpenFlag(uint8 nDoor)
{
    RwFrame *pFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, nDoor);
    if (pFrame)
        RwFrameForAllObjects(pFrame, CVehicleModelInfo::ClearAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTRENDERALPHA);
}

int32 CVehicle::AddVehicleUpgrade(int32 modelId)
{
    CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId);
    int32 replacing = -1;

    if (SetVehicleUpgradeFlags(modelId, pUpgradeInfo->GetUpgradeId(), replacing) != true)
    {
        int32 modelId2 = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(modelId);
        int32 id = pUpgradeInfo->GetUpgradeId();
        if (pUpgradeInfo->GetIsReplacementUpgrade())
        {
            replacing = GetReplacementUpgrade(id);
            AddReplacementUpgrade(modelId, id);
            // a replacement upgrade's id is the frame it replaces: wheels go on the front right and are copied to the
            // other three
            if (id == CAR_WHEEL_RF)
            {
                CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
                m_wheelScale = pVehicleModelInfo->m_wheelScale;
                AddReplacementUpgrade(modelId, CAR_WHEEL_LF);
                AddReplacementUpgrade(modelId, CAR_WHEEL_RR);
                AddReplacementUpgrade(modelId, CAR_WHEEL_LR);
                if (GetVehicleType() == VEHICLE_TYPE_CAR)
                {
                    CAutomobile *pCar = (CAutomobile *)this;
                    if (modelId == MI_OFFROAD_WHEEL)
                        pCar->hFlagsLocal |= HF_OFFROAD_ABILITIES;
                    else if (!(pCar->pHandling->hFlags & HF_OFFROAD_ABILITIES))
                        pCar->hFlagsLocal &= ~HF_OFFROAD_ABILITIES;
                }
            }
        }
        else
        {
            replacing = GetUpgrade(id);
            AddUpgrade(modelId, id);
        }
        if ((int16)modelId2 != -1)
        {
            pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId2);
            if (!pUpgradeInfo->GetIsReplacementUpgrade())
                AddUpgrade(modelId2, pUpgradeInfo->GetUpgradeId());
            else
                AddReplacementUpgrade(modelId2, pUpgradeInfo->GetUpgradeId());
        }
    }

    for (int32 i = 0; i < 15; i++)
    {
        if (m_upgrades[i] == replacing)
            m_upgrades[i] = -1;
        if (m_upgrades[i] == -1)
        {
            m_upgrades[i] = modelId;
            modelId = -1;
        }
    }
    return replacing;
}

void CVehicle::RemoveVehicleUpgrade(int32 modelId)
{
    CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId);

    if (ClearVehicleUpgradeFlags(modelId, pUpgradeInfo->GetUpgradeId()))
        return;

    int32 modelId2 = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(modelId);
    int32 id = pUpgradeInfo->GetUpgradeId();
    if (pUpgradeInfo->GetIsReplacementUpgrade())
    {
        RemoveReplacementUpgrade(id);
        if (id == CAR_WHEEL_RF)
        {
            m_wheelScale = 1.0f;
            RemoveReplacementUpgrade(CAR_WHEEL_LF);
            RemoveReplacementUpgrade(CAR_WHEEL_RR);
            RemoveReplacementUpgrade(CAR_WHEEL_LR);
        }
    }
    else
        RemoveUpgrade(id);
    if (modelId2 != -1)
    {
        pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId2);
        if (!pUpgradeInfo->GetIsReplacementUpgrade())
            RemoveUpgrade(pUpgradeInfo->GetUpgradeId());
        else
            RemoveReplacementUpgrade(pUpgradeInfo->GetUpgradeId());
    }

    for (int32 i = 0; i < 15; i++)
    {
        if (m_upgrades[i] == modelId)
            m_upgrades[i] = -1;
    }
}

bool CVehicle::SetVehicleUpgradeFlags(int32 modelId, int32 upgrade, int32 &replacing)
{
    switch (upgrade)
    {
    case VEH_UPGRADE_HYDRAULICS:
        if (hFlagsLocal & HF_HYDRAULICS_INSTALLED)
            replacing = modelId;
        hFlagsLocal |= HF_HYDRAULICS_INSTALLED;
        m_nNoOfStaticFrames = 0;
        m_vecMoveSpeed.z = 0.0f;
        return true;
    case VEH_UPGRADE_STEREO:
        if (m_VehicleAudioEntity.m_VehicleAudioSetting.RadioType == AE_RADIO && !m_nVehicleFlags.bUpgradedStereo)
        {
            if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == BASS_NORMAL)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = BASS_BOOST;
            else if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == BASS_BOOST)
                return true;
            else if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == BASS_CUT)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = BASS_NORMAL;

            AudioEngine.SetRadioBassSetting(m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting);
            m_nVehicleFlags.bUpgradedStereo = true;
        }
        else
            replacing = modelId;
        return true;
    case VEH_UPGRADE_NITRO:
        if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            int8 nBoosts = 2;
            if (modelId == MI_NITRO_BOTTLE_LARGE)
                nBoosts = 5;
            else if (modelId == MI_NITRO_BOTTLE_DOUBLE)
                nBoosts = 10;
            if (hFlagsLocal & HF_NOS_INSTALLED)
                replacing = MI_NITRO_BOTTLE_SMALL;
            ((CAutomobile *)this)->NitrousControl(nBoosts);
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
            UpgradePosnDesc *pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_NITRO);
            if (pUpgradeDesc->parentCompId < 0)
                return true;
        }
        break;
    }
    return false;
}

bool CVehicle::ClearVehicleUpgradeFlags(int32 modelId, int32 upgrade)
{
    switch (upgrade)
    {
    case VEH_UPGRADE_HYDRAULICS:
        if (hFlagsLocal & HF_HYDRAULICS_INSTALLED && m_nSpecialColModel >= 0)
        {
            m_aSpecialColVehicle[m_nSpecialColModel] = NULL;
            m_nSpecialColModel = -1;
            SetupSuspensionLines();
            m_nNoOfStaticFrames = 0;
            m_vecMoveSpeed.z = 0.02f;
        }
        hFlagsLocal &= ~HF_HYDRAULICS_INSTALLED;
        return true;
    case VEH_UPGRADE_STEREO:
        if (m_VehicleAudioEntity.m_VehicleAudioSetting.RadioType == AE_RADIO && m_nVehicleFlags.bUpgradedStereo)
        {
            if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == BASS_NORMAL)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = BASS_CUT;
            else if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == BASS_BOOST)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = BASS_NORMAL;

            AudioEngine.SetRadioBassSetting(m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting);
            m_nVehicleFlags.bUpgradedStereo = false;
        }
        return true;
    case VEH_UPGRADE_NITRO:
        if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            ((CAutomobile *)this)->NitrousControl(-1);
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
            UpgradePosnDesc *pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_NITRO);
            if (pUpgradeDesc->parentCompId < 0)
                return true;
        }
        break;
    }
    return false;
}

RpAtomic *RemoveUpgradeCB(RpAtomic *pAtomic, void *data)
{
    if (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UPGRADE)
    {
        CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CVisibilityPlugins::GetModelInfo(pAtomic);
        int32 upgrade = pUpgradeInfo->GetUpgradeId();
        if (!pUpgradeInfo->GetIsReplacementUpgrade() && upgrade == (u_native)data)
        {
            CBaseModelInfo *pModel = CVisibilityPlugins::GetModelInfo(pAtomic);
            RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
            RpClumpRemoveAtomic(RpAtomicGetClump(pAtomic), pAtomic);
            RpAtomicDestroy(pAtomic);
            RwFrameDestroy(pFrame);
            if (pModel)
                pModel->RemoveRef();
        }
    }
    return pAtomic;
}

RpAtomic *FindUpgradeCB(RpAtomic *pAtomic, void *data)
{
    if (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UPGRADE)
    {
        RwObjectIdAssoc *pAssoc = (RwObjectIdAssoc *)data;
        CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CVisibilityPlugins::GetModelInfo(pAtomic);
        int32 upgrade = pUpgradeInfo->GetUpgradeId();
        if (pAssoc->id == upgrade)
        {
            pAssoc->pObject = (RwObject *)pAtomic;
            return NULL;
        }
    }
    return pAtomic;
}

RwObject *RemoveObjectsCB(RwObject *pObject, void *pData)
{
    if (RwObjectGetType(pObject) == rpATOMIC)
    {
        RpAtomic *pAtomic = (RpAtomic *)pObject;
        *(int32 *)pData = CVisibilityPlugins::GetAtomicId(pAtomic);
        if (!(*(int32 *)pData & VEHICLE_ATOMIC_UPGRADE))
        {
            CBaseModelInfo *pModel = CVisibilityPlugins::GetModelInfo(pAtomic);
            RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
            RpClumpRemoveAtomic(RpAtomicGetClump(pAtomic), pAtomic);
            RpAtomicDestroy(pAtomic);
            if (CVisibilityPlugins::GetFrameHierarchyId(pFrame) == 0)
                RwFrameDestroy(pFrame);
            if (pModel)
                pModel->RemoveRef();
        }
    }
    return pObject;
}

RwFrame *RemoveObjectsCB(RwFrame *pFrame, void *pData)
{
    RwFrameForAllObjects(pFrame, RemoveObjectsCB, pData);
    RwFrameForAllChildren(pFrame, RemoveObjectsCB, pData);
    return pFrame;
}

RwObject *CopyObjectsCB(RwObject *pObject, void *pData)
{
    if (RwObjectGetType(pObject) == rpATOMIC)
    {
        RpAtomic *pAtomic = RpAtomicClone((RpAtomic *)pObject);
        RwFrame *pFrame = (RwFrame *)pData;
        RpClumpAddAtomic(gpClumpToAddTo, pAtomic);
        RpAtomicSetFrame(pAtomic, pFrame);
    }
    return pObject;
}

RwObject *FindReplacementUpgradeCB(RwObject *pObject, void *pData)
{
    if (RwObjectGetType(pObject) == rpATOMIC)
    {
        RpAtomic *pAtomic = (RpAtomic *)pObject;
        if (!(CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UPGRADE) &&
            CVisibilityPlugins::GetModelInfoIndex(pAtomic) != -1)
        {
            RwObjectIdAssoc *pAssoc = (RwObjectIdAssoc *)pData;
            pAssoc->pObject = pObject;
            return NULL;
        }
    }
    return pObject;
}

RpAtomic *RemoveAllUpgradesCB(RpAtomic *pAtomic, void *data)
{
    CBaseModelInfo *pModel = CVisibilityPlugins::GetModelInfo(pAtomic);
    if (pModel)
    {
        RpClumpRemoveAtomic(RpAtomicGetClump(pAtomic), pAtomic);
        RpAtomicDestroy(pAtomic);
        pModel->RemoveRef();
    }
    return pAtomic;
}

RpAtomic *CVehicle::CreateUpgradeAtomic(CBaseModelInfo *pUpgradeModel, const UpgradePosnDesc *pUpgradeDesc,
                                        RwFrame *pParentFrame, bool bDamaged)
{
    if (bDamaged)
        CDamageAtomicModelInfo::SetCreateDamagedVersion(true);
    RpAtomic *pAtomic = (RpAtomic *)pUpgradeModel->CreateInstance();
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    pUpgradeDesc->quat.Get(pMatrix);
    *RwMatrixGetPos(pMatrix) = *(const RwV3d *)&pUpgradeDesc->posn;
    RwMatrixUpdate(pMatrix);
    RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);
    RwFrameAddChild(pParentFrame, pFrame);
    pUpgradeModel->AddRef();
    if (!bDamaged)
        CVisibilityPlugins::SetAtomicId(pAtomic, VEHICLE_ATOMIC_OK);
    else
        CVisibilityPlugins::SetAtomicId(pAtomic, VEHICLE_ATOMIC_DAMAGED);
    CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_UPGRADE);
    CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_DONTCULL);
    bool hasAlpha = false;
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), CVehicleModelInfo::HasAlphaMaterialCB, &hasAlpha);
    if (hasAlpha)
    {
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_ALPHA);
    }
    else
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    CVehicleModelInfo::SetRenderPipelinesCB(pAtomic, NULL);
    CDamageAtomicModelInfo::SetCreateDamagedVersion(false);
    return pAtomic;
}

void CVehicle::AddUpgrade(int32 modelId, int32 upgrade)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CBaseModelInfo *pUpgradeModel = CModelInfo::GetModelInfo(modelId);
    UpgradePosnDesc *pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor((VehicleUpgradePosn)upgrade);
    RwFrame *pParentFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, pUpgradeDesc->parentCompId);

    RemoveUpgrade(upgrade);
    CreateUpgradeAtomic(pUpgradeModel, pUpgradeDesc, pParentFrame, false);

    if (pUpgradeDesc->parentCompId == 1)
        return;

    // Each part tests its own damaged descriptor (the line table's switch compare sits at line 8178's `&&`, column 35
    // after `\tif(upgrade == VEH_UPGRADE_BONNET `, and the one inlined GetUpgradeDescriptor left, line 8179, has the
    // constant BONNET_DAMAGED): SimplifyCFG turns the tests into a switch and sinks the five lookups into one
    if (upgrade == VEH_UPGRADE_BONNET &&
        pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_DAMAGED);
    else if (upgrade == VEH_UPGRADE_BONNET_LEFT &&
             pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_LEFT_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_LEFT_DAMAGED);
    else if (upgrade == VEH_UPGRADE_BONNET_RIGHT &&
             pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_RIGHT_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_RIGHT_DAMAGED);
    else if (upgrade == VEH_UPGRADE_SPOILER &&
             pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_SPOILER_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_SPOILER_DAMAGED);
    else if (upgrade == VEH_UPGRADE_FRONTLIGHTS &&
             pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_FRONTLIGHTS_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_FRONTLIGHTS_DAMAGED);
    CreateUpgradeAtomic(pUpgradeModel, pUpgradeDesc, pParentFrame, true);

    if (pParentFrame)
        SetComponentVisibility(pParentFrame, 1);

    CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade(
        (RpClump *)m_pRwObject, pVehicleModelInfo->GetCustomPlateMaterial(), pVehicleModelInfo->nCarplateDesign);
}

void CVehicle::RemoveUpgrade(int32 upgrade)
{
    RpClumpForAllAtomics((RpClump *)m_pRwObject, RemoveUpgradeCB, (void *)upgrade);
}

int32 CVehicle::GetUpgrade(int32 upgrade)
{
    RwObjectIdAssoc upgradeAssoc;
    upgradeAssoc.id = upgrade;
    upgradeAssoc.pObject = NULL;
    RpClumpForAllAtomics((RpClump *)m_pRwObject, FindUpgradeCB, &upgradeAssoc);
    if (upgradeAssoc.pObject)
        return CVisibilityPlugins::GetModelInfoIndex((RpAtomic *)upgradeAssoc.pObject);
    switch (upgrade)
    {
    case VEH_UPGRADE_HYDRAULICS:
        if (hFlagsLocal & HF_HYDRAULICS_INSTALLED)
            return MI_HYDRAULICS;
        break;
    case VEH_UPGRADE_STEREO:
        if (m_nVehicleFlags.bUpgradedStereo)
            return MI_STEREO_UPGRADE;
        break;
    case VEH_UPGRADE_NITRO:
        if (hFlagsLocal & HF_NOS_INSTALLED)
            return MI_NITRO_BOTTLE_SMALL;
        break;
    }
    return -1;
}

RpAtomic *CVehicle::CreateReplacementAtomic(CBaseModelInfo *pUpgradeModel, RwFrame *pParentFrame, int32 flags,
                                            bool bDamaged, bool bCreateFrame)
{
    if (bDamaged)
        CDamageAtomicModelInfo::SetCreateDamagedVersion(true);
    RpAtomic *pAtomic = (RpAtomic *)pUpgradeModel->CreateInstance();
    pUpgradeModel->AddRef();
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);
    if (bCreateFrame)
    {
        RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
        RwMatrixSetIdentityMacro(pMatrix);
        RwMatrixUpdate(pMatrix);
        CVisibilityPlugins::SetFrameHierarchyId(pFrame, 0);
        RwFrameAddChild(pParentFrame, pFrame);
    }
    else
    {
        RpAtomicSetFrame(pAtomic, pParentFrame);
        RwFrameDestroy(pFrame);
    }
    CVisibilityPlugins::SetAtomicId(pAtomic, flags & ~VEHICLE_ATOMIC_MASK);
    if (bDamaged)
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_DAMAGED);
    else
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_OK);
    bool hasAlpha = false;
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), CVehicleModelInfo::HasAlphaMaterialCB, &hasAlpha);
    if (hasAlpha)
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
    else
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    CVehicleModelInfo::SetRenderPipelinesCB(pAtomic, NULL);
    CDamageAtomicModelInfo::SetCreateDamagedVersion(false);
    return pAtomic;
}

void CVehicle::AddReplacementUpgrade(int32 modelId, int32 component)
{
    RwFrame *pParentFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, component);
    int32 flags = 0;
    RemoveObjectsCB(pParentFrame, &flags);
    CBaseModelInfo *pUpgradeModel = CModelInfo::GetModelInfo(modelId);
    CreateReplacementAtomic(pUpgradeModel, pParentFrame, flags, false, false);
    if (component == CAR_EXHAUST)
    {
        if (pHandling->mFlags & MF_DOUBLE_EXHAUST)
        {
            RpAtomic *pExtraAtomic = CreateReplacementAtomic(pUpgradeModel, pParentFrame, flags, false, true);
            RwFrame *pFrame = RpAtomicGetFrame(pExtraAtomic);
            RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
            float xOffset = -2.0f * RwFrameGetMatrix(pParentFrame)->pos.x;
            pMatrix->pos.x = xOffset;
            RwMatrixUpdate(pMatrix);
        }
    }
    else if (component == CAR_BUMPFRONT || component == CAR_BUMPREAR)  // the number plates
    {
        CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
        CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade(
            (RpClump *)m_pRwObject, pVehicleModelInfo->GetCustomPlateMaterial(), pVehicleModelInfo->nCarplateDesign);
    }
    if (pUpgradeModel->AsDamageAtomicModelInfoPtr())
    {
        CreateReplacementAtomic(pUpgradeModel, pParentFrame, flags, true, false);
        if (pParentFrame)
            SetComponentVisibility(pParentFrame, VEHICLE_ATOMIC_OK);
    }
}

void CVehicle::RemoveReplacementUpgrade(int32 component)
{
    RwFrame *pParentFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, component);
    int32 flags = 0;
    RemoveObjectsCB(pParentFrame, &flags);
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    RwFrame *pOrigFrame = CClumpModelInfo::GetFrameFromId(pModelInfo->GetClump(), component);
    gpClumpToAddTo = (RpClump *)m_pRwObject;
    RwFrameForAllObjects(pOrigFrame, CopyObjectsCB, pParentFrame);
}

int32 CVehicle::GetReplacementUpgrade(int32 component)
{
    RwFrame *pParentFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, component);
    RwObjectIdAssoc upgradeAssoc;
    upgradeAssoc.id = component;
    upgradeAssoc.pObject = NULL;
    RwFrameForAllObjects(pParentFrame, FindReplacementUpgradeCB, &upgradeAssoc);
    if (upgradeAssoc.pObject)
        return CVisibilityPlugins::GetModelInfoIndex((RpAtomic *)upgradeAssoc.pObject);
    return -1;
}

void CVehicle::RemoveAllUpgrades()
{
    RpClumpForAllAtomics((RpClump *)m_pRwObject, RemoveAllUpgradesCB, NULL);
    for (int32 i = 0; i < 15; i++)
        m_upgrades[i] = -1;
}

void CVehicle::SetupUpgradesAfterLoad()
{
    for (int32 i = 0; i < 15; i++)
    {
        int16 upgrade = m_upgrades[i];
        if (upgrade != -1)
        {
            m_upgrades[i] = -1;
            AddVehicleUpgrade(upgrade);
        }
    }
}

int32 CVehicle::GetSpareHasslePosId()
{
    int32 maxSlots;
    switch (GetVehicleType())
    {
    case VEHICLE_TYPE_CAR:
        maxSlots = 6;
        break;
    case VEHICLE_TYPE_QUADBIKE:
    case VEHICLE_TYPE_BIKE:
    case VEHICLE_TYPE_BMX:
        maxSlots = 2;
        break;
    default:
        return -1;
    }
    for (int32 i = 0; i < maxSlots; i++)
    {
        uint8 testBits = 1 << i;
        uint8 res = m_hassleStatus & testBits;
        if (!res)
            return i;
    }
    return -1;
}

void CVehicle::SetHasslePosId(int32 posId, bool used)
{
    if (used)
        m_hassleStatus |= 1 << posId;
    else
        m_hassleStatus ^= 1 << posId;
}

void CVehicle::InitWinch(Int32 ArgWinchType)
{
    WinchType = ArgWinchType;
}

void CVehicle::UpdateWinch()
{
    if (WinchType == WINCHTYPE_NONE)
        return;

    u_native RopeID = (u_native)this + 29;
    UInt32 FixedAtNode = 0;

    float RopeZOffset;
    if (WinchType == WINCHTYPE_RCHELI)
        RopeZOffset = -0.2f;
    else
        RopeZOffset = -0.6f;

    Int32 RopeIndex = CRopes::FindRope(RopeID);
    if (RopeIndex >= 0)
    {
        RopeZOffset += CRopes::aRopes[RopeIndex].m_fWinchHeight * CRopes::aRopes[RopeIndex].m_RopeLength -
                       (float)((Int32)(CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f)) *
                           CRopes::aRopes[RopeIndex].m_SegmentLength;
        FixedAtNode = (UInt32)(CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f);
    }
    CVector RopeBase = GetMatrix() * CVector(0.0f, 0.0f, RopeZOffset);
    CRopes::RegisterRope(RopeID, WinchType, RopeBase, false, FixedAtNode, true, this, 20000);
}

void CVehicle::RemoveWinch()
{
    // original bug: this + 29 is pointer arithmetic (29 vehicles on), not the winch's rope ID (u_native)this + 29
    // (UpdateWinch), so the winch's rope is never found and removed here
    Int32 RopeIndex = CRopes::FindRope((u_native)(this + 29));
    if (RopeIndex >= 0)
        CRopes::aRopes[RopeIndex].Remove();
    WinchType = WINCHTYPE_NONE;
}

// The winch's rope is registered under the vehicle's address + 29 (UpdateWinch); these assume it exists.
void CVehicle::ReleasePickedUpEntityWithWinch()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + 29);
    CRopes::aRopes[RopeIndex].ReleasePickedUpObject();
}

void CVehicle::PickUpEntityWithWinch(CEntity *pToBePickedUp)
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + 29);
    CRopes::aRopes[RopeIndex].PickUpObject(pToBePickedUp);
}

CPhysical *CVehicle::QueryPickedUpEntityWithWinch()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + 29);
    return CRopes::aRopes[RopeIndex].m_pWinchCarriedObject;
}

float CVehicle::GetRopeHeightForHeli()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + 29);
    return CRopes::aRopes[RopeIndex].m_fWinchHeight;
}

void CVehicle::SetRopeHeightForHeli(float RopeHeight)
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + 29);
    CRopes::aRopes[RopeIndex].m_fWinchHeight = RopeHeight;
}

bool CVehicle::GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    if (!bGenericPosOk)
        return false;
    vecResult.x = 0.0f;
    vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().y + 1.0f;
    vecResult.z = 0.0f;
    vecResult = GetMatrix() * vecResult;
    return true;
}

bool CVehicle::GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    if (!bGenericPosOk)
        return false;
    vecResult.x = 0.0f;
    vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y - 1.0f;
    vecResult.z = 0.0f;
    vecResult = GetMatrix() * vecResult;
    return true;
}

float DIFF_LIMIT = 0.8f;
float DIFF_SPRING_MULT_X = 0.05f;
float DIFF_SPRING_MULT_Y = 0.05f;
float DIFF_SPRING_MULT_Z = 0.1f;
float DIFF_SPRING_COMPRESS_MULT = 2.0f;
float DIFF_DAMP_MULT_X = -0.0f;
float DIFF_DAMP_MULT_Y = -0.1f;
float DIFF_DAMP_MULT_Z = -0.0f;
float ROT_DAMP_MULT_X = -0.02f;
float ROT_DAMP_MULT_Y = -0.0f;
float ROT_DAMP_MULT_Z = -0.03f;

extern uint16 TOWTRUCK_HOIST_DOWN_LIMIT;

// TOW_TRAILER_MAX_POS_DIFF is referenced in the original (the CU's DWARF has it) but no 1.0 in UpdateTrailerLink fits
// it: unplaced, so unused here
static TweakFloat TOW_TRAILER_MAX_POS_DIFF = 1.0f;
static TweakFloat TOW_TRAILER_APPLY_DIST_TO_VEL = 0.3f;

void CVehicle::UpdateTrailerLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed)
{
    CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

    if (m_pTowingVehicle == NULL || (GetStatus() != STATUS_TRAILER && GetStatus() != STATUS_SIMPLE_TRAILER) ||
        GetTowHitchPos(vecTowHitchPos, true, m_pTowingVehicle) != true ||
        !m_pTowingVehicle->GetTowBarPos(vecTowBarPos, true, this))
    {
        BreakTowLink();
        return;
    }

    CVector vecDelta = vecTowBarPos - vecTowHitchPos;

    if (vecDelta.Magnitude() > CMaths::Max(CTimer::GetTimeStep(), 0.7f) ||
        DotProduct(m_pTowingVehicle->GetMatrix().GetForward(), GetMatrix().GetForward()) < -0.4f ||
        DotProduct(m_pTowingVehicle->GetMatrix().GetUp(), GetMatrix().GetUp()) < 0.0f)
    {
        BreakTowLink();
        return;
    }

    if ((m_pTowingVehicle->GetModelIndex() == MODEL_TRACTOR || m_pTowingVehicle->GetModelIndex() == MODEL_TOWTRUCK) &&
        ((CAutomobile *)m_pTowingVehicle)->m_nSuspensionHydraulics > TOWTRUCK_HOIST_DOWN_LIMIT - 100)
        return;

    vecTowHitchPos -= GetPosition();
    vecTowBarPos -= m_pTowingVehicle->GetPosition();

    CVector vecTowHitchVel = GetSpeed(vecTowHitchPos);
    CVector vecTowBarVel = m_pTowingVehicle->GetSpeed(vecTowBarPos);

    CVector vecDeltaV = vecTowBarVel - vecTowHitchVel;
    if (bApplyDistToSpeed && !bApplyFullVelocityAtHookUp)
        vecDeltaV = TOW_TRAILER_APPLY_DIST_TO_VEL * vecDelta / CMaths::Max(1.0f, CTimer::GetTimeStep());

    if (GetVehicleType() == VEHICLE_TYPE_TRAILER && ((CTrailer *)this)->NoSupportRequired())
        vecDeltaV -= DotProduct(vecDeltaV, GetMatrix().GetUp()) * GetMatrix().GetUp();

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecDeltaVDirn = vecDeltaV;
    vecDeltaVDirn.Normalise();
    float fMass =
        1.0f / (1.0f / m_fMass + CrossProduct(vecTowHitchPos - vecCOM, vecDeltaVDirn).MagnitudeSqr() / m_fTurnMass);
    ApplyForce(vecDeltaV * fMass, vecTowHitchPos, true);
}

static TweakFloat TOW_TRACTOR_APPLY_VEL_RATIO = 0.5f;
static TweakFloat TOW_TRACTOR_APPLY_DIST_TO_VEL = 0.1f;

void CVehicle::UpdateTractorLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed)
{
    if (m_pVehicleBeingTowed == NULL)
        return;

    CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);
    if (m_pVehicleBeingTowed->GetTowHitchPos(vecTowHitchPos, true, this) != true)
        return;
    if (GetTowBarPos(vecTowBarPos, true, m_pVehicleBeingTowed) != true)
        return;

    CVector vecDelta = vecTowHitchPos - vecTowBarPos;

    if ((GetModelIndex() == MODEL_TRACTOR || GetModelIndex() == MODEL_TOWTRUCK) &&
        ((CAutomobile *)this)->m_nSuspensionHydraulics > TOWTRUCK_HOIST_DOWN_LIMIT - 100)
        return;

    vecTowHitchPos -= m_pVehicleBeingTowed->GetPosition();
    vecTowBarPos -= GetPosition();

    CVector vecTowHitchVel = m_pVehicleBeingTowed->GetSpeed(vecTowHitchPos);
    CVector vecTowBarVel = GetSpeed(vecTowBarPos);

    CVector vecDeltaV = vecTowHitchVel - vecTowBarVel;
    if (bApplyFullVelocityAtHookUp != true)
    {
        vecDeltaV *= TOW_TRACTOR_APPLY_VEL_RATIO * (1.0f - m_fMass / (m_fMass + m_pVehicleBeingTowed->m_fMass));
        if (bApplyDistToSpeed == true)
            vecDeltaV = TOW_TRACTOR_APPLY_DIST_TO_VEL * vecDelta / CMaths::Max(1.0f, CTimer::GetTimeStep());
    }

    if (m_pVehicleBeingTowed->GetVehicleType() == VEHICLE_TYPE_TRAILER &&
        ((CTrailer *)m_pVehicleBeingTowed)->NoSupportRequired())
        vecDeltaV -= DotProduct(vecDeltaV, m_pVehicleBeingTowed->GetMatrix().GetUp()) *
                     m_pVehicleBeingTowed->GetMatrix().GetUp();

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecDeltaVDirn = vecDeltaV;
    vecDeltaVDirn.Normalise();
    float fMass =
        1.0f / (1.0f / m_fMass + CrossProduct(vecTowBarPos - vecCOM, vecDeltaVDirn).MagnitudeSqr() / m_fTurnMass);
    ApplyForce(vecDeltaV * fMass, vecTowBarPos, true);

    m_nNoOfStaticFrames = 0;
}

float CVehicle::FindWheelWidth(bool bRear)
{
    return 0.25f;
}

void CVehicle::RenderDriverAndPassengers()
{
    if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_SPHEREMAP)
        return;

    if (pDriver && pDriver->DoesRenderAndPreRenderThroughVehicle())
        pDriver->Render();

    for (int32 i = 0; i < 8; i++)
    {
        if (pPassengers[i] && pPassengers[i]->DoesRenderAndPreRenderThroughVehicle())
            pPassengers[i]->Render();
    }
}

void CVehicle::PreRenderDriverAndPassengers()
{
    if (pDriver && pDriver->DoesRenderAndPreRenderThroughVehicle())
        pDriver->PreRenderAfterTest();

    for (int32 i = 0; i < 8; i++)
    {
        if (pPassengers[i] && pPassengers[i]->DoesRenderAndPreRenderThroughVehicle())
            pPassengers[i]->PreRenderAfterTest();
    }
}

void CVehicle::ProcessWeapons()
{
    CEntity *pTarget = NULL;

    if (m_vehicleType == VEHICLE_TYPE_PLANE && FindPlayerVehicle(-1, false) == this)
    {
        if (((CPlane *)this)->m_FireMissilePressedTime == 0)
            CWeaponEffects::ClearCrossHairImmediately(0);
    }

    if (m_nPhysicalFlags.bRenderScorched)
        return;

    bool bFireGun = false;
    eOrdnanceType iFireOrdnance = ORDNANCE_TYPE_NONE;

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE)
    {
        pTarget = GetPlaneWeaponFiringStatus(bFireGun, iFireOrdnance);
        SelectPlaneWeapon(bFireGun, iFireOrdnance);
    }
    else if (m_nVehicleFlags.bFireGun)
    {
        bFireGun = true;
        iFireOrdnance = ORDNANCE_TYPE_PRIMARY;

        if (GetModelIndex() == MODEL_HYDRA && m_SelectedWeapon == SELECTEDWEAPON_HSMISSILES)
        {
            iFireOrdnance = ORDNANCE_TYPE_SECONDARY;
        }
    }

    switch (m_SelectedWeapon)
    {
    case SELECTEDWEAPON_GUNS:
        if (bFireGun)
        {
            FirePlaneGuns();
        }
        break;
    case SELECTEDWEAPON_BOMBS:
        if (iFireOrdnance != ORDNANCE_TYPE_NONE)
        {
            PossiblyDropFreeFallBombForPlayer(iFireOrdnance, true);
        }
        break;
    case SELECTEDWEAPON_HSMISSILES:
        if (iFireOrdnance != ORDNANCE_TYPE_NONE)
        {
            if (GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE)
            {
                switch (AutoPilot.Mission)
                {
                case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER:
                case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE:
                case CAutoPilot::MISSION_PLANE_DOG_FIGHT_PLAYER:
                    pTarget = FindPlayerVehicle(-1, false);
                    break;
                default:
                    pTarget = AutoPilot.pTargetEntity;
                    break;
                }
            }
            if (pTarget)
            {
                FireHeatSeakingMissile(pTarget, iFireOrdnance, true);
            }
        }
        break;
    case SELECTEDWEAPON_MISSILES:
        if (iFireOrdnance != ORDNANCE_TYPE_NONE)
        {
            FireUnguidedMissile(iFireOrdnance, true);
        }
        break;
    }

    FxSystem_c **pGunflashFxPtrs = NULL;
    if (m_vehicleType == VEHICLE_TYPE_HELI)
        pGunflashFxPtrs = ((CHeli *)this)->m_GunflashFxPtrs;
    else if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        pGunflashFxPtrs = ((CPlane *)this)->m_GunflashFxPtrs;

    if (pGunflashFxPtrs)
    {
        int numGuns = GetPlaneNumGuns();
        for (int i = 0; i < numGuns; i++)
        {
            if (pGunflashFxPtrs[i])
                pGunflashFxPtrs[i]->SetMatrix(GetRwMatrix());
        }
    }
}

// Every model is its own case, in ascending order of angle (the planes, then the helicopters, by model): arm64 has
// three separate `fmov s0, #15; ret` blocks (476/520, 487/576, 497/548), which only separate case blocks give (two
// instructions are too short to tail-merge unless one block falls through into the other); grouped labels give one
// block. About 2% of the 10! orders give the arm64 code (the first label's value must be 10, 20 or 25, which the switch
// passes to the join directly); this is the only one of the regular orders tried that does besides the order of the
// gun-position statics with 564 among the planes. Unconfirmed: the line table only has the switch (9164) and the
// closing brace (9193), four lines more than this layout takes.
static const float s_HunterAutoAimAngle = 25.0f;
static const float s_SeaSparrowAutoAimAngle = 10.0f;
static const float s_MustangAutoAimAngle = 15.0f;
static const float s_HarrierAutoAimAngle = 15.0f;
static const float s_TornadoAutoAimAngle = 15.0f;
static const float s_MaverickAutoAimAngle = 15.0f;
static const float s_PoliceMaverickAutoAimAngle = 15.0f;
static const float s_CargoBobAutoAimAngle = 15.0f;
static const float s_RcTigerAutoAimAngle = 20.0f;
static const float s_RcBaronAutoAimAngle = 30.0f;

float CVehicle::GetPlaneGunsAutoAimAngle()
{
    switch (GetModelIndex())
    {
    case MODEL_SEASPAR:
        return s_SeaSparrowAutoAimAngle;
    case MODEL_RUSTLER:
        return s_MustangAutoAimAngle;
    case MODEL_HYDRA:
        return s_HarrierAutoAimAngle;
    case MODEL_TORNADO:
        return s_TornadoAutoAimAngle;
    case MODEL_MAVERICK:
        return s_MaverickAutoAimAngle;
    case MODEL_POLMAV:
        return s_PoliceMaverickAutoAimAngle;
    case MODEL_CARGOBOB:
        return s_CargoBobAutoAimAngle;
    case MODEL_RCTIGER:
        return s_RcTigerAutoAimAngle;
    case MODEL_HUNTER:
        return s_HunterAutoAimAngle;
    case MODEL_RCBARON:
        return s_RcBaronAutoAimAngle;
    default:
        return 0.0f;
    }
}

int CVehicle::GetPlaneNumGuns()
{
    switch (GetModelIndex())
    {
    case MODEL_HUNTER:
    case MODEL_SEASPAR:
    case MODEL_RCBARON:
    case MODEL_MAVERICK:
    case MODEL_POLMAV:
    case MODEL_CARGOBOB:
        return 1;
    case MODEL_RUSTLER:
        return 6;
    case MODEL_HYDRA:
    case MODEL_TORNADO:
        return 2;
    default:
        return 0;
    }
}

void CVehicle::SetFiringRateMultiplier(float val)
{
    if (val < 0.0f)
        val = 0.0f;
    else if (val > 15.9375f)
        val = 15.9375f;

    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        ((CPlane *)this)->m_FiringRateMultiplier = (uint8)(val * 16.0f);
    else if (GetVehicleType() == VEHICLE_TYPE_HELI)
        ((CHeli *)this)->m_FiringRateMultiplier = (uint8)(val * 16.0f);
}

float CVehicle::GetFiringRateMultiplier()
{
    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        return ((CPlane *)this)->m_FiringRateMultiplier / 16.0f;
    else if (GetVehicleType() == VEHICLE_TYPE_HELI)
        return ((CHeli *)this)->m_FiringRateMultiplier / 16.0f;
    return 1.0f;
}

// The case order can't be recovered from the binary: the case bodies leave no rows (the line table only says lines
// 9270-9301 hold ten groups of three lines, every model its own case with the default among them), and about 9,700 of
// the 10! orders of those ten cases give the same code and DWARF (counted with a model of the rules below; the five
// orders it predicted that were compiled all matched). What the code fixes (#735):
// - The first label's value is the one the switch block passes to the join directly: SimplifyCFG folds the first
//   empty case block into the phi, and the other values then keep their blocks. It has to be 60, preloaded before the
//   compares, so the default or a 60 case comes first.
// - The 60 cases (425, 487, 497) are then removed with SwitchInst::removeCase, which moves the last case into each
//   one's slot. Instruction selection visits the cases in reverse case-list order and numbers the literal pool in that
//   order (80, 45, 40, 100), so in the list left over, 548 comes before the later 40 case, which comes before 576,
//   which comes before 476.
// - The case blocks keep the source order (40, then 17, then 100 at the end). The first one after the switch isn't
//   520's or 548's: lowering moves the cluster whose block follows its compare block to the end of its chain, which
//   decides the if-converted case (548 then 576 in the original). 447 and 464 aren't adjacent, or their compares merge
//   into `it ne; cmpne` (seen once).
// Ascending, descending and the orders of the other model switches in this file all break the pool rule (and
// helis-then-planes didn't match when compiled). This order is ascending with two cases moved (520 and 576), the fewest
// moves of any that match. It isn't evidence.
// iMillisecs is an `int` (the DWARF's type, not int32), and its location list ends with the converted result in r0,
// so the result is assigned back to it before the return (line 9303 is the return, at column 2). The columns of line
// 9302 (the conversion at 15, the division at 36: 21 apart) don't fit `(int)(iMillisecs / fMultiplier)` (12 apart)
// or the implicit conversion (11 apart), so the original wrote the conversion some other way (unknown).
uint32 CVehicle::GetPlaneGunsRateOfFire()
{
    float fMultiplier = GetFiringRateMultiplier();
    int iMillisecs;
    switch (GetModelIndex())
    {
    default:
        iMillisecs = 60;
        break;
    case MODEL_HUNTER:
        iMillisecs = 60;
        break;
    case MODEL_SEASPAR:
        iMillisecs = 40;
        break;
    case MODEL_HYDRA:
        iMillisecs = 17;
        break;
    case MODEL_RCBARON:
        iMillisecs = 40;
        break;
    case MODEL_TORNADO:
        iMillisecs = 45;
        break;
    case MODEL_RUSTLER:
        iMillisecs = 80;
        break;
    case MODEL_MAVERICK:
        iMillisecs = 60;
        break;
    case MODEL_POLMAV:
        iMillisecs = 60;
        break;
    case MODEL_CARGOBOB:
        iMillisecs = 100;
        break;
    }
    iMillisecs = (int)(iMillisecs / fMultiplier);
    return iMillisecs;
}

static const CVector s_HunterGunPos(0.0f, 4.41f, -1.27f);
static const CVector s_MaverickGunPos(0.0f, 2.85f, -0.5f);
static const CVector s_PoliceMaverickGunPos(0.0f, 2.85f, -0.5f);
static const CVector s_SeaSparrowGunPos(-0.5f, 2.4f, -0.785f);
static const CVector s_CargoBobGunPos(0.0f, 6.87f, -1.65f);
static const CVector s_MustangGunPos1(2.19f, 1.5f, -0.58f);
static const CVector s_MustangGunOffset(0.2f, 0.0f, 0.0f);
static const CVector s_HarrierGunPos(1.48f, 0.44f, -0.52f);
static const CVector s_TornadoGunPos(0.0f, 0.0f, 0.0f);
static const CVector s_RCBaronGunPos(0.0f, 0.45f, 0.0f);

CVector CVehicle::GetPlaneGunsPosition(int num)
{
    CVehicleModelInfo *mi = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CVector pos = mi->GetPosnOnVehicle(VEHICLE_MISC_A_POSN);
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f)
    {
        switch (GetModelIndex())
        {
        case MODEL_HUNTER:
            pos = s_HunterGunPos;
            break;
        case MODEL_MAVERICK:
            pos = s_MaverickGunPos;
            break;
        case MODEL_POLMAV:
            pos = s_PoliceMaverickGunPos;
            break;
        case MODEL_CARGOBOB:
            pos = s_CargoBobGunPos;
            break;
        case MODEL_SEASPAR:
            pos = s_SeaSparrowGunPos;
            break;
        case MODEL_RUSTLER:
            pos = s_MustangGunPos1;
            break;
        case MODEL_HYDRA:
            pos = s_HarrierGunPos;
            break;
        case MODEL_TORNADO:
            pos = s_TornadoGunPos;
            break;
        case MODEL_RCBARON:
            pos = s_RCBaronGunPos;
            break;
        default:
            pos = CVector(0.0f, 0.0f, 0.0f);
            break;
        }
    }

    if (GetModelIndex() == MODEL_RUSTLER)
        pos += s_MustangGunOffset * (float)(num - 1);
    return pos;
}

uint32 CVehicle::GetPlaneOrdnanceRateOfFire(eOrdnanceType iType)
{
    float fMultiplier = GetFiringRateMultiplier();
    int iMillisecs;
    switch (GetModelIndex())
    {
    case MODEL_HUNTER:
        iMillisecs = 500;
        break;
    case MODEL_SEASPAR:
    case MODEL_RUSTLER:
        iMillisecs = 1000;
        break;
    case MODEL_HYDRA:
        iMillisecs = iType == ORDNANCE_TYPE_PRIMARY ? 500 : 1000;
        break;
    default:
        iMillisecs = 350;
        break;
    }
    return (int32)(iMillisecs / fMultiplier);
}

static const CVector s_HunterOrdnancePos(2.17f, 1.0f, -0.8f);
static const CVector s_SeaSparrowOrdnancePos(0.0f, 0.0f, 0.0f);
static const CVector s_MustangOrdnancePos(2.19f, 1.5f, -0.58f);
static const CVector s_HarrierOrdnancePos1(3.7f, 0.98f, -1.02f);
static const CVector s_HarrierOrdnancePos2(3.92f, 0.98f, -1.02f);
static const CVector s_TornadoOrdnancePos(0.0f, 0.0f, 0.0f);
static const CVector s_RCBaronOrdnancePos(0.0f, 0.0f, 0.0f);

CVector CVehicle::GetPlaneOrdnancePosition(eOrdnanceType iType)
{
    CVehicleModelInfo *mi = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CVector pos = mi->GetPosnOnVehicle(VEHICLE_MISC_A_POSN);
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f)
    {
        switch (GetModelIndex())
        {
        case MODEL_HUNTER:
            pos = s_HunterOrdnancePos;
            break;
        case MODEL_SEASPAR:
            pos = s_SeaSparrowOrdnancePos;
            break;
        case MODEL_RUSTLER:
            pos = s_MustangOrdnancePos;
            break;
        case MODEL_HYDRA:
            if (iType == ORDNANCE_TYPE_PRIMARY)
                pos = s_HarrierOrdnancePos1;
            else if (iType == ORDNANCE_TYPE_SECONDARY)
                pos = s_HarrierOrdnancePos2;
            break;
        case MODEL_TORNADO:
            pos = s_TornadoOrdnancePos;
            break;
        case MODEL_RCBARON:
            pos = s_RCBaronOrdnancePos;
            break;
        default:
            pos = CVector(0.0f, 0.0f, 0.0f);
            break;
        }
    }
    return pos;
}

// Every model is its own case (425/576 and 447/464 have identical bodies): the line table has the merged blocks at
// line 0 (tail merging), and grouped labels if-convert the bFireGun selects. Each statement is a select, as the
// columns show (9486:23 the condition, 9486:56 the loaded value); the 520 case's ordnance test is a switch (both
// compares on line 9492). Unconfirmed: the ten lines 9476-9485 look short for four separate cases.
void CVehicle::SelectPlaneWeapon(bool bFireGun, eOrdnanceType iFireOrdnance)
{
    switch (GetModelIndex())
    {
    case MODEL_HUNTER:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        m_SelectedWeapon = iFireOrdnance == ORDNANCE_TYPE_PRIMARY ? SELECTEDWEAPON_MISSILES : m_SelectedWeapon;
        break;
    case MODEL_TORNADO:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        m_SelectedWeapon = iFireOrdnance == ORDNANCE_TYPE_PRIMARY ? SELECTEDWEAPON_MISSILES : m_SelectedWeapon;
        break;
    case MODEL_SEASPAR:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        break;
    case MODEL_RCBARON:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        break;
    case MODEL_RUSTLER:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        m_SelectedWeapon = iFireOrdnance == ORDNANCE_TYPE_PRIMARY ? SELECTEDWEAPON_BOMBS : m_SelectedWeapon;
        break;
    case MODEL_HYDRA:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        switch (iFireOrdnance)
        {
        case ORDNANCE_TYPE_PRIMARY:
            m_SelectedWeapon = SELECTEDWEAPON_MISSILES;
            break;
        case ORDNANCE_TYPE_SECONDARY:
            m_SelectedWeapon = SELECTEDWEAPON_HSMISSILES;
            break;
        }
        break;
    }
}

CEntity *CVehicle::GetPlaneWeaponFiringStatus(bool &bFireGun, eOrdnanceType &iFireOrdnance)
{
    int32 playerindex = CWorld::FindPlayerSlotWithVehiclePointer(this);
    CPad *pad = CPad::GetPad(playerindex);

    switch (GetModelIndex())
    {
    case MODEL_RUSTLER:
        if (pad->GetCarGunFired(true, true) == 2)
        {
            CHaptics::PlayEffect(2, HAPTIC_EFFECT_PISTOL);
            bFireGun = true;
        }
        iFireOrdnance = ORDNANCE_TYPE_NONE;
        break;
    case MODEL_HUNTER:
    case MODEL_TORNADO:
    {
        bool bUsingWeapon = false;
        if (pad->GetCarGunFired(true, true) == 2)
        {
            CHaptics::PlayEffect(2, HAPTIC_EFFECT_PISTOL);
            bFireGun = true;
            bUsingWeapon = true;
        }
        if (pad->UseRocket() == true)
        {
            CHaptics::PlayEffect(2, HAPTIC_EFFECT_VEHICLE_ROCKET);
            iFireOrdnance = ORDNANCE_TYPE_PRIMARY;
            return NULL;
        }
        if (!bUsingWeapon)
        {
            bFireGun = false;
            iFireOrdnance = ORDNANCE_TYPE_NONE;
        }
        break;
    }
    case MODEL_HYDRA:
    {
        iFireOrdnance = ORDNANCE_TYPE_NONE;
        uint32 time_ms = CTimer::GetTimeInMilliseconds();
        CPlane *plane = (CPlane *)this;

        if (pad->FlareJustDown() || m_bFireAutoFlare)
        {
            if (CTimer::GetTimeInMilliseconds() > TimeOfLastShotFired + 2000)
            {
                CVector vecFirePos = GetPosition();
                CVector vecOffset = GetMatrix().GetForward() * -2.5f;
                vecOffset += GetMatrix().GetUp() * -1.0f;
                vecFirePos += vecOffset;
                CProjectileInfo::AddProjectile(this, WEAPONTYPE_FLARE, vecFirePos, 0.0f, &GetMatrix().GetForward(),
                                               NULL);
                TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();
            }
            m_bFireAutoFlare = false;
        }

        if (pad->UseRocket() == true)
        {
            CHaptics::PlayEffect(2, HAPTIC_EFFECT_VEHICLE_ROCKET);
            if (CWeaponEffects::IsLockedOn(0) && plane->m_FireMissilePressedTime)
            {
                CEntity *pTarget = ScanAndMarkTargetForHeatSeekingMissile(plane->m_pLastMissileTarget);
                uint32 delta_ms = time_ms - plane->m_FireMissilePressedTime;
                if (pTarget && pTarget == plane->m_pLastMissileTarget && delta_ms > 1500)
                {
                    iFireOrdnance = ORDNANCE_TYPE_SECONDARY;
                    gCrossHair[0].m_red = 255;
                    gCrossHair[0].m_green = 0;
                    gCrossHair[0].m_blue = 0;
                    gCrossHair[0].m_bLockedOn = 1.0f;
                    gCrossHair[0].clearTargetTimer = 0;
                    return pTarget;
                }
                else
                {
                    iFireOrdnance = ORDNANCE_TYPE_PRIMARY;
                }
            }
            else
            {
                iFireOrdnance = ORDNANCE_TYPE_PRIMARY;
            }
            return NULL;
        }

        if (pad->GetTarget(true) == true)
        {
            if (plane->m_FireMissilePressedTime == 0)
                plane->m_FireMissilePressedTime = time_ms;

            CEntity *pTarget = ScanAndMarkTargetForHeatSeekingMissile(plane->m_pLastMissileTarget);
            if (pTarget == NULL || pTarget != plane->m_pLastMissileTarget)
                plane->m_FireMissilePressedTime = time_ms;

            uint32 delta_ms = time_ms - plane->m_FireMissilePressedTime;
            if (delta_ms > 1500)
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 0;
                gCrossHair[0].m_blue = 0;
                gCrossHair[0].m_bLockedOn = 1.0f;
                gCrossHair[0].clearTargetTimer = 0;
            }
            else
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 255;
                gCrossHair[0].m_blue = 255;
                gCrossHair[0].m_bLockedOn = 0.0f;
                gCrossHair[0].clearTargetTimer = 0;
            }
            plane->m_pLastMissileTarget = pTarget;
        }
        else
        {
            plane->m_FireMissilePressedTime = 0;
            plane->m_pLastMissileTarget = NULL;
        }
        break;
    }
    case MODEL_SEASPAR:
    case MODEL_RCBARON:
        if (pad->GetCarGunFired(true, true) == 2)
            bFireGun = true;

        if (GetModelIndex() == MODEL_RCBARON && bDisableRemoteDetonation &&
            CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && pad->GetCarGunFired(false, false) == 1)
        {
            CHaptics::PlayEffect(2, HAPTIC_EFFECT_PISTOL);
            bFireGun = true;
        }
        iFireOrdnance = ORDNANCE_TYPE_NONE;
        break;
    default:
        bFireGun = false;
        iFireOrdnance = ORDNANCE_TYPE_NONE;
        break;
    }
    return NULL;
}

void CVehicle::DoPlaneGunFireFX(CWeapon *weapon, CVector &gunOffset, CVector &wsFirePos, int fxIndex)
{
    CVector offset(0.0f, 0.0f, 0.0f);

    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        CPlane *plane = (CPlane *)this;
        if (plane->m_GunflashFxPtrs == NULL)
        {
            plane->m_GunflashFxPtrs = new FxSystem_c *[GetPlaneNumGuns()];
            for (int i = 0; i < GetPlaneNumGuns(); i++)
                plane->m_GunflashFxPtrs[i] = NULL;
        }
        if (plane->m_GunflashFxPtrs)
        {
            if (plane->m_GunflashFxPtrs[fxIndex] == NULL)
                plane->m_GunflashFxPtrs[fxIndex] = g_fxMan.CreateFxSystem("gunflash", &offset, GetRwMatrix(), false);

            if (plane->m_GunflashFxPtrs[fxIndex])
            {
                plane->m_GunflashFxPtrs[fxIndex]->SetOffsetPos(&gunOffset);
                plane->m_GunflashFxPtrs[fxIndex]->Play();
            }
        }
    }
    else if (GetVehicleType() == VEHICLE_TYPE_HELI)
    {
        CHeli *heli = (CHeli *)this;
        if (heli->m_GunflashFxPtrs == NULL)
        {
            heli->m_GunflashFxPtrs = new FxSystem_c *[GetPlaneNumGuns()];
            for (int i = 0; i < GetPlaneNumGuns(); i++)
                heli->m_GunflashFxPtrs[i] = NULL;
        }
        if (heli->m_GunflashFxPtrs)
        {
            if (heli->m_GunflashFxPtrs[fxIndex] == NULL)
                heli->m_GunflashFxPtrs[fxIndex] = g_fxMan.CreateFxSystem("gunflash", &offset, GetRwMatrix(), false);

            if (heli->m_GunflashFxPtrs[fxIndex])
            {
                heli->m_GunflashFxPtrs[fxIndex]->SetOffsetPos(&gunOffset);
                heli->m_GunflashFxPtrs[fxIndex]->Play();
            }
        }
    }
    else
        return;

    if (s_bPlaneGunsEjectShellCasings)
        weapon->AddGunshell(this, wsFirePos, CVector2D(0.0f, 0.1f), 0.5f);

    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, wsFirePos, CVector(0.0f, 0.0f, 0.0f), 3.0f, 0.5f, 0.4f,
                           0.0f, CPointLights::FOGEFF_OFF, false, NULL);
}

void CVehicle::FirePlaneGuns()
{
    if (GetPlaneNumGuns() > 0 && CTimer::GetTimeInMilliseconds() > TimeOfLastShotFired + GetPlaneGunsRateOfFire())
    {
        eWeaponType iWeaponType = WEAPONTYPE_MINIGUN;
        bool bDualCannons = false;
        bool bSimultaneousFire = true;  // unused; the DWARF gives it 1
        int iShakeFreq = 160;

        switch (GetModelIndex())
        {
        case MODEL_HUNTER:
        case MODEL_CARGOBOB:
            break;
        case MODEL_SEASPAR:  // Sea Sparrow
        case MODEL_RCBARON:  // RC Baron
        case MODEL_MAVERICK:
        case MODEL_POLMAV:  // Police Maverick
            iWeaponType = WEAPONTYPE_M4;
            iShakeFreq = 92;
            break;
        case MODEL_RUSTLER:
            iWeaponType = WEAPONTYPE_M4;
            iShakeFreq = 224;
            m_GunsCycleIndex++;
            if (m_GunsCycleIndex >= 3)
                m_GunsCycleIndex = 0;
            bDualCannons = true;
            break;
        case MODEL_HYDRA:
        case MODEL_TORNADO:
            iShakeFreq = 128;
            bDualCannons = true;
            break;
        default:
            return;
        }

        CMatrix &mat = GetMatrix();
        CWeapon tempWeapon(iWeaponType, 5000);
        CVector gunOffset = GetPlaneGunsPosition(m_GunsCycleIndex);
        CVector vecFirePos = mat * gunOffset + m_vecMoveSpeed * CTimer::GetTimeStep();
        tempWeapon.FireInstantHit(this, &vecFirePos, &vecFirePos, NULL, NULL, NULL, false, false);

        if (bDualCannons)
        {
            DoPlaneGunFireFX(&tempWeapon, gunOffset, vecFirePos, m_GunsCycleIndex * 2);

            gunOffset = GetPlaneGunsPosition(m_GunsCycleIndex);
            gunOffset.x = -gunOffset.x;

            vecFirePos = mat * gunOffset + m_vecMoveSpeed * CTimer::GetTimeStep();
            tempWeapon.FireInstantHit(this, &vecFirePos, &vecFirePos, NULL, NULL, NULL, false, false);

            DoPlaneGunFireFX(&tempWeapon, gunOffset, vecFirePos, m_GunsCycleIndex * 2 + 1);
        }
        else
            DoPlaneGunFireFX(&tempWeapon, gunOffset, vecFirePos, m_GunsCycleIndex);

        if (GetStatus() == STATUS_PLAYER_REMOTE)
            CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
        else if (pDriver && pDriver->IsPlayer())
        {
            switch (pDriver->GetPedType())
            {
            case PEDTYPE_PLAYER1:
                CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
                break;
            case PEDTYPE_PLAYER2:
                CPad::GetPad(1)->StartShake(240, iShakeFreq, 0);
                break;
            }
        }

        if (iWeaponType == WEAPONTYPE_MINIGUN)
            iWeaponType = WEAPONTYPE_M4;

        AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE_PLANE, iWeaponType, this);

        TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();
    }
}

void CVehicle::FireUnguidedMissile(eOrdnanceType iType, bool bUseFiringRate)
{
    uint32 iLastTime = iType == ORDNANCE_TYPE_PRIMARY ? m_LastTimePrimaryFired : m_LastTimeSecondaryFired;

    if (!bUseFiringRate || CTimer::GetTimeInMilliseconds() > iLastTime + GetPlaneOrdnanceRateOfFire(iType))
    {
        eWeaponType iWeaponType = WEAPONTYPE_ROCKETLAUNCHER;
        bool bDualCannons = false;
        bool bSimultaneousFire = false;
        int iShakeFreq = 160;

        switch (GetModelIndex())
        {
        case MODEL_HUNTER:
        case MODEL_HYDRA:
        case MODEL_TORNADO:
            bDualCannons = true;
            break;
        default:
            return;
        }

        CWeapon tempWeapon(iWeaponType, 5000);
        CVector vecFirePos = GetPlaneOrdnancePosition(iType);

        vecFirePos = GetMatrix() * vecFirePos + MAX(0.0f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) *
                                                    GetMatrix().GetForward() * CTimer::GetTimeStep();
        tempWeapon.FireProjectile(this, &vecFirePos, NULL, NULL, 0.0f);

        if (bDualCannons)
        {
            vecFirePos = GetPlaneOrdnancePosition(iType);
            vecFirePos.x = -vecFirePos.x;

            vecFirePos = GetMatrix() * vecFirePos + MAX(0.0f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) *
                                                        GetMatrix().GetForward() * CTimer::GetTimeStep();
            tempWeapon.FireProjectile(this, &vecFirePos, NULL, NULL, 0.0f);
        }

        if (pDriver && pDriver->IsPlayer())
        {
            switch (pDriver->GetPedType())
            {
            case PEDTYPE_PLAYER1:
                CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
                break;
            case PEDTYPE_PLAYER2:
                CPad::GetPad(1)->StartShake(240, iShakeFreq, 0);
                break;
            }
        }

        if (iType == ORDNANCE_TYPE_PRIMARY)
            m_LastTimePrimaryFired = CTimer::GetTimeInMilliseconds();
        else
            m_LastTimeSecondaryFired = CTimer::GetTimeInMilliseconds();
    }
}

// The original reads CPlane's 31-bit LOS time as `time == 0` and stores `now > 1` into it (the code tests the field's
// low 31 bits for zero and stores 0 or 1; line 10017's column 48 is an operator after the member): kept as the binary
// has it, though it looks like a slip for the plain time; the exact spelling is unconfirmed. bLOS is set in both
// branches (line 10061 reads the plane's flag into it) and tested once at line 10069.
CEntity *CVehicle::ScanAndMarkTargetForHeatSeekingMissile(CEntity *pPreferredExistingTarget)
{
    CEntity *pTarget = CWeapon::PickTargetForHeatSeekingMissile(GetPosition(), GetMatrix().GetForward(), 1.2f, this,
                                                                true, pPreferredExistingTarget);
    uint32 iLastLosTime = 0;
    CPlane *plane = NULL;
    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        plane = (CPlane *)this;
        // original bug: reads (and below, stores) a flag instead of the time, so the 1-second line-of-sight recheck
        // runs every frame once the clock passes a second
        iLastLosTime = plane->m_LastHSMissileLOSTime == 0;
    }
    bool bLOS = true;
    if (pTarget && CTimer::GetTimeInMilliseconds() - iLastLosTime > 1000)
    {
        bool bThisUsesCollision = m_nFlags.bUsesCollision;
        bool bTargetUsesCollision = pTarget->m_nFlags.bUsesCollision;
        m_nFlags.bUsesCollision = false;
        pTarget->m_nFlags.bUsesCollision = false;
        bLOS = CWorld::GetIsLineOfSightClear(GetPosition(), pTarget->GetPosition(), true, true, false, true, false,
                                             true, false);
        m_nFlags.bUsesCollision = bThisUsesCollision;
        pTarget->m_nFlags.bUsesCollision = bTargetUsesCollision;
        if (plane)
        {
            plane->m_LastHSMissileLOSTime = CTimer::GetTimeInMilliseconds() > 1;
            plane->m_bLastHSMissileLOS = bLOS;
        }
    }
    else
    {
        if (plane)
            bLOS = plane->m_bLastHSMissileLOS;
    }

    if (!bLOS)
        pTarget = NULL;

    if (pTarget && GetStatus() == STATUS_PLAYER)
    {
        CWeaponEffects::MarkTarget(0, pTarget->GetPosition(), 255, 255, 255, 100, 1.3f, TARGET_FLIGHT);
    }
    else
    {
        CWeaponEffects::ClearCrossHairImmediately(0);
    }
    return pTarget;
}

void CVehicle::FireHeatSeakingMissile(CEntity *pTarget, eOrdnanceType iType, bool bUseFiringRate)
{
    uint32 iLastTime = iType == ORDNANCE_TYPE_PRIMARY ? m_LastTimePrimaryFired : m_LastTimeSecondaryFired;
    if (!bUseFiringRate || CTimer::GetTimeInMilliseconds() > iLastTime + GetPlaneOrdnanceRateOfFire(iType))
    {
        CVector vecFirePos = GetPosition();
        CVector vecOffset = GetPlaneOrdnancePosition(iType);
        if (m_OrdnanceCycleIndex)
            vecOffset.x = -vecOffset.x;
        m_OrdnanceCycleIndex = m_OrdnanceCycleIndex == 0;
        vecOffset += MAX(0.0f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) * GetMatrix().GetForward() *
                     CTimer::GetTimeStep();
        vecFirePos += vecOffset;
        CVector fireDir = GetMatrix().GetForward();
        CProjectileInfo::AddProjectile(this, WEAPONTYPE_ROCKET_HS, vecFirePos, 0.0f, &fireDir, pTarget);
        int iShakeFreq = 160;
        if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
            else if (pDriver->GetPedType() == PEDTYPE_PLAYER2)
                CPad::GetPad(1)->StartShake(240, iShakeFreq, 0);
        }
        if (iType == ORDNANCE_TYPE_PRIMARY)
            m_LastTimePrimaryFired = CTimer::GetTimeInMilliseconds();
        else
            m_LastTimeSecondaryFired = CTimer::GetTimeInMilliseconds();
    }
}

void CVehicle::PossiblyDropFreeFallBombForPlayer(eOrdnanceType iType, bool bUseFiringRate)
{
    uint32 iLastTime = iType == ORDNANCE_TYPE_PRIMARY ? m_LastTimePrimaryFired : m_LastTimeSecondaryFired;
    if (!bUseFiringRate || CTimer::GetTimeInMilliseconds() > iLastTime + GetPlaneOrdnanceRateOfFire(iType))
    {
        CVector vecFirePos = GetPosition();
        CVector vecOffset = GetPlaneOrdnancePosition(iType);
        if (m_OrdnanceCycleIndex)
            vecOffset.x = -vecOffset.x;
        m_OrdnanceCycleIndex = m_OrdnanceCycleIndex == 0;
        vecFirePos += vecOffset;
        CProjectileInfo::AddProjectile(this, WEAPONTYPE_FREEFALL_BOMB, vecFirePos, 0.0f, &GetMatrix().GetForward(),
                                       NULL);
        int iShakeFreq = 160;
        if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
            else if (pDriver->GetPedType() == PEDTYPE_PLAYER2)
                CPad::GetPad(1)->StartShake(240, iShakeFreq, 0);
        }
        if (iType == ORDNANCE_TYPE_PRIMARY)
            m_LastTimePrimaryFired = CTimer::GetTimeInMilliseconds();
        else
            m_LastTimeSecondaryFired = CTimer::GetTimeInMilliseconds();
    }
}

bool CVehicle::CanBeDriven() const
{
    if (GetVehicleType() == VEHICLE_TYPE_TRAILER)
        return false;
    if (GetVehicleType() == VEHICLE_TYPE_TRAIN && ((CTrain *)this)->TrainType != TTYPE_MAIN)
        return false;
    if (m_nVehicleFlags.bIsRCVehicle)
        return false;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    const CVector vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
    return vecLocalSeatPosition.MagnitudeSqr() > 0.0f;
}

void CVehicle::ReactToVehicleDamage(CPed *pInflictor)
{
    int32 time = CGeneral::GetRandomNumberInRange(2000, 5000);
    if (pDriver)
    {
        if (pPassengers[0])
        {
            if (CGeneral::GetRandomTrueFalse())
                g_ikChainMan.LookAt("ReactToVhclDam", pDriver, pPassengers[0], time, BONETAG_HEAD, NULL, false,
                                    IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
            else
                g_ikChainMan.LookAt("ReactToVhclDam", pDriver, pInflictor, time, BONETAG_HEAD, NULL, false,
                                    IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        }
        else
            g_ikChainMan.LookAt("ReactToVhclDam", pDriver, pInflictor, time, BONETAG_HEAD, NULL, false,
                                IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
    }
    time = CGeneral::GetRandomNumberInRange(2000, 5000);
    if (pPassengers[0])
    {
        if (CGeneral::GetRandomTrueFalse())
            g_ikChainMan.LookAt("ReactToVhclDam", pPassengers[0], pDriver, time, BONETAG_HEAD, NULL, false,
                                IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        else
            g_ikChainMan.LookAt("ReactToVhclDam", pPassengers[0], pInflictor, time, BONETAG_HEAD, NULL, false,
                                IK_LOOK_AT_SPEED, IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
    }
}

void CVehicle::ProcessSirenAndHorn(bool bHornAvailable)
{
    if (UsesSiren())
    {
        m_cHorn = 0;
        CWidget *pWidgetHorn = CTouchInterface::GetWidget(CTouchInterface::WIDGET_HORN);
        if (pWidgetHorn)
        {
            if (pWidgetHorn->GetTapHoldTime() > 0.2f && !m_nVehicleFlags.bSirenOrAlarm)
                m_cHorn = 1;
            if (Pads[0].HornJustDown())
            {
                if (pWidgetHorn->GetTapHoldTime() > 0.2f)
                    m_nVehicleFlags.bSirenOrAlarm = false;
                else
                    m_nVehicleFlags.bSirenOrAlarm = !m_nVehicleFlags.bSirenOrAlarm;
            }
        }
    }
    else if (bHornAvailable)
    {
        if (!IsAlarmActivated())
            m_cHorn = Pads[0].GetHorn(true);
    }
}

bool8 CVehicle::GetVehicleLightsStatus()
{
    bool8 lightsOn = false;
    if (CClock::GetGameClockHours() > 20 ||
        (CClock::GetGameClockHours() == 20 && CClock::GetGameClockMinutes() > (RandomSeed & 63)) ||
        CClock::GetGameClockHours() < 6 ||
        (CClock::GetGameClockHours() == 6 && CClock::GetGameClockMinutes() < (RandomSeed & 63)) ||
        CWeather::Foggyness > RandomSeed / 50000.0f || CWeather::WetRoads > RandomSeed / 50000.0f)
        lightsOn = true;
    if ((m_lightingFromCollision < 0.05f && CCullZones::CamNoRain()) || lightsOn)
    {
        if (pDriver)
        {
            switch (pDriver->GetPedType())
            {
            case PEDTYPE_GANG1:
            case PEDTYPE_GANG2:
            case PEDTYPE_GANG3:
            case PEDTYPE_GANG4:
            case PEDTYPE_GANG5:
            case PEDTYPE_GANG6:
            case PEDTYPE_GANG7:
            case PEDTYPE_GANG8:
            case PEDTYPE_GANG9:
            case PEDTYPE_GANG10:
                if ((pDriver->RandomSeed & 1) && CPopCycle::m_bCurrentZoneIsGangArea)
                    return false;
                return true;
            }
        }
        return true;
    }
    return false;
}

bool8 CVehicle::DoHeadLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff)
{
    CVector lightPosLcl = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                              ->GetPosnOnVehicle((VehiclePartPosn)(VEHICLE_HEADLIGHTS_POSN + lightId * 2));
    if (lightId == 1 && lightPosLcl.x == 0.0f && lightPosLcl.y == 0.0f && lightPosLcl.z == 0.0f)
        return false;
    if (!MobileSettings::Get(MS_Visuals))
        return false;

    CVector lightPos = lightPosLcl + GetForward() * 0.05f;
    if (!isRight)
    {
        lightPos.x += lightPosLcl.x * -2.0f;
    }

    CVector lightToCam = TheCamera.GetPosition() - matVehicle * lightPos;
    float lightToCamDist = lightToCam.NormaliseAndMag();

    float dotProd = DotProduct(lightToCam, matVehicle.GetForward());

    u_native lightFxId1 = (u_native)this + lightId * 2 + isRight + 4;
    u_native lightFxId2 = (u_native)this + lightId * 2 + isRight;

    if (!forcedOff && dotProd > 0.0f &&
        !(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON && FindPlayerVehicle(-1, false) == this))
    {
        int32 colR, colG, colB;
        dotProd = CMaths::Sqrt(dotProd);

        float dotProdTest = 0.9f;
        if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
            dotProdTest = 0.85f;

        if (lightToCamDist < 40.0f && dotProd > dotProdTest)
        {
            if (pHandling->hFlags & HF_HALOGEN_LIGHTS)
            {
                colR = colG = 150;
                colB = 195;
            }
            else
            {
                colR = colG = 160;
                colB = 140;
            }
            float lightSize = 0.075f;
            if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
                lightSize = 0.3f;
            CCoronas::RegisterCorona(lightFxId1, this, colR, colG, colB, 255, lightPos, lightSize,
                                     150.0f * TheCamera.LODDistMultiplier, 4, 0, 0, 0, 0, dotProd, false, 0.3f, false,
                                     15.0f, false, false);
        }

        float lightIntensity = dotProd * 0.5f + 0.3f;
        // unused (the corona's size multiplier is dotProd): the DWARF lists it at function scope with no location, as
        // it does block-scope statics that are optimised away; its initial value isn't recoverable
        static float lightSizeMult;
        float lightSize = (dotProd * 0.4f) * (lightToCamDist / -150.0f + 1.0f);
        if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
        {
            lightIntensity = MIN(lightIntensity * 2.0f, 1.0f);
            lightSize *= 4.0f;
        }
        if (pHandling->hFlags & HF_HALOGEN_LIGHTS)
        {
            colR = colG = lightIntensity * 190.0f;
            colB = lightIntensity * 255.0f;
        }
        else
        {
            colR = colG = lightIntensity * 210.0f;
            colB = lightIntensity * 195.0f;
        }
        CCoronas::RegisterCorona(lightFxId2, this, colR, colG, colB, 128, lightPos, lightSize,
                                 150.0f * TheCamera.LODDistMultiplier, 1, 0, 1, 0, 0, dotProd, false, 0.5f, false,
                                 15.0f, false, false);
    }
    return !forcedOff;
}

void CVehicle::DoHeadLightBeam(int32 lightId, CMatrix &matVehicle, bool8 isRight)
{
    CVector lightPosLcl = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                              ->GetPosnOnVehicle((VehiclePartPosn)(VEHICLE_HEADLIGHTS_POSN + lightId * 2));
    if (lightId == 1 && lightPosLcl.x == 0.0f && lightPosLcl.y == 0.0f && lightPosLcl.z == 0.0f)
        return;

    CVector lightPos = matVehicle * lightPosLcl;
    if (!isRight)
        lightPos -= 2.0f * lightPosLcl.x * matVehicle.GetRight();

    CVector lightToCam = TheCamera.GetPosition() - lightPos;
    float lightToCamDist = lightToCam.NormaliseAndMag();

    float dotProd = DotProduct(lightToCam, matVehicle.GetForward());

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);

    uint8 col = (1.0f - CMaths::Abs(dotProd)) * 32.0f;

    float tilt = 0.15f;
    if (GetModelIndex() == MODEL_FORKLIFT)
        tilt = 0.5f;

    CVector lightForward = matVehicle.GetForward() - tilt * matVehicle.GetUp();
    lightForward.Normalise();
    CVector lightUpVec = CrossProduct(lightForward, lightToCam);
    lightUpVec.Normalise();

    lightPos -= matVehicle.GetForward() * 0.1f;

    CVector verts[5];
    verts[0] = lightPos - lightUpVec * 0.05f;
    verts[1] = lightPos + lightUpVec * 0.05f;
    verts[2] = lightPos + lightForward * 3.0f - lightUpVec * 0.5f;
    verts[3] = lightPos + lightForward * 3.0f + lightUpVec * 0.5f;
    verts[4] = lightPos + lightForward * 0.2f;

    TempBufferRenderIndexList[0] = 0;
    TempBufferRenderIndexList[1] = 1;
    TempBufferRenderIndexList[2] = 4;

    TempBufferRenderIndexList[3] = 1;
    TempBufferRenderIndexList[4] = 3;
    TempBufferRenderIndexList[5] = 4;

    TempBufferRenderIndexList[6] = 2;
    TempBufferRenderIndexList[7] = 3;
    TempBufferRenderIndexList[8] = 4;

    TempBufferRenderIndexList[9] = 0;
    TempBufferRenderIndexList[10] = 2;
    TempBufferRenderIndexList[11] = 4;

    TempBufferIndicesStored = 12;

    for (int32 i = 0; i < 5; i++)
    {
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[i], verts[i].x, verts[i].y, verts[i].z);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[i], 255, 255, 255, (i == 2 || i == 3) ? 0 : col);
    }

    TempBufferVerticesStored = 5;

    if (RwIm3DTransform(TempVertexBuffer.m_3d, 5, NULL, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
    {
        RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
        RwIm3DEnd();
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
}

void CVehicle::DoHeadLightReflectionSingle(CMatrix &matVehicle, bool8 isRight)
{
    CVector lightPos =
        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
    if (!isRight)
        lightPos.x = -lightPos.x;

    CVector groundPos = GetPosition();
    float frontX = matVehicle.GetForward().x;
    float frontY = matVehicle.GetForward().y;
    float lengthR = frontX * frontX + frontY * frontY;
    if (lengthR != 0.0f)
        lengthR = CMaths::RecipSqrt(lengthR);
    frontX *= lengthR;
    frontY *= lengthR;

    float rightX = matVehicle.GetRight().x;
    float rightY = matVehicle.GetRight().y;
    lengthR = rightX * rightX + rightY * rightY;
    if (lengthR != 0.0f)
        lengthR = CMaths::RecipSqrt(lengthR);
    rightX *= lengthR;
    rightY *= lengthR;

    float lightWidth, lightDepth, lightShift;
    RwTexture *pTexture = gpShadowHeadLightsTex2;
    lightWidth = CMaths::Abs(lightPos.x) * 4.0f;
    if (GetVehicleType() == VEHICLE_TYPE_BIKE || GetModelIndex() == MODEL_QUAD)
        lightWidth = 1.25f;
    lightDepth = lightWidth * 2.0f;
    lightShift = lightDepth + 1.0f;

    groundPos.x += frontX * (lightPos.y + lightShift);
    groundPos.y += frontY * (lightPos.y + lightShift);
    groundPos.z += 2.0f;
    groundPos.x += lightPos.x * rightX;
    groundPos.y += lightPos.x * rightY;

    CShadows::StoreCarLightShadow(this, (u_native)this + 22, pTexture, &groundPos, frontX * lightDepth,
                                  frontY * lightDepth, frontY * lightWidth, -lightWidth * frontX, 45, 45, 45, 7.0f);
}

void CVehicle::DoHeadLightReflectionTwin(CMatrix &matVehicle)
{
    CVector lightPosFront =
        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
    CVector groundPos = GetPosition();
    float frontX = matVehicle.GetForward().x;
    float frontY = matVehicle.GetForward().y;
    float lengthR = frontX * frontX + frontY * frontY;
    if (lengthR != 0.0f)
        lengthR = CMaths::RecipSqrt(lengthR);
    frontX *= lengthR;
    frontY *= lengthR;

    float lightWidth = lightPosFront.x * 4.0f, lightDepth = lightWidth * 2.0f, lightShift = lightDepth + 1.0f;
    RwTexture *pTexture = gpShadowHeadLightsTex;

    groundPos.x += frontX * (lightPosFront.y + lightShift);
    groundPos.y += frontY * (lightPosFront.y + lightShift);
    groundPos.z += 2.0f;

    CShadows::StoreCarLightShadow(this, (u_native)this + 22, pTexture, &groundPos, frontX * lightDepth,
                                  frontY * lightDepth, lightWidth * frontY, -lightWidth * frontX, 45, 45, 45, 7.0f);
}

void CVehicle::DoHeadLightReflection(CMatrix &matVehicle, uint32 nLightFlags, bool8 doLeft, bool8 doRight)
{
    if (nLightFlags & 1)
    {
        if (doLeft && doRight)
            DoHeadLightReflectionTwin(matVehicle);
        else if (doLeft)
            DoHeadLightReflectionSingle(matVehicle, false);
        else if (doRight)
            DoHeadLightReflectionSingle(matVehicle, true);
    }
    else if (GetModelIndex() == MODEL_COMBINE)
        DoHeadLightReflectionTwin(matVehicle);
    else
        DoHeadLightReflectionSingle(matVehicle, true);
}

// colG and colB are set in each arm (their phis' order puts isLightOn's before colR's, as in the original); the
// columns (10794:14, 10806:13) give `colR = 128*lightIntensity` / `colR = 96*lightIntensity`.
bool8 CVehicle::DoTailLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff,
                                  uint32 nLightFlags, bool8 lightsOn)
{
    bool8 isLightOn = false;
    if (!MobileSettings::Get(MS_Visuals))
        return false;
    if (GetModelIndex() == MODEL_SABRE || GetModelIndex() == MODEL_STALLION)
    {
        CAutomobile *pAuto = (CAutomobile *)this;
        if (pAuto->Damage.GetPanelStatus(REAR_BUMPER) != DT_PANEL_INTACT)
            return false;
    }

    CVector lightPosLcl = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                              ->GetPosnOnVehicle((VehiclePartPosn)(VEHICLE_TAILLIGHTS_POSN + lightId * 2));
    if (lightId == 1 && lightPosLcl.x == 0.0f && lightPosLcl.y == 0.0f && lightPosLcl.z == 0.0f)
        return false;

    CVector lightPos = lightPosLcl;
    if (!isRight)
        lightPos.x += lightPos.x * -2.0f;

    CVector lightToCam = TheCamera.GetPosition() - matVehicle * lightPos;
    float lightToCamDist = lightToCam.NormaliseAndMag();
    float dotProd = DotProduct(lightToCam, -matVehicle.GetForward());
    u_native lightFxId = (u_native)this + lightId * 2 + isRight + 8;
    if (!forcedOff && dotProd > 0.0f &&
        !(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON && FindPlayerVehicle(-1, false) == this))
    {
        int32 colR, colG, colB;
        float lightIntensity = dotProd * 0.5f + 0.2f;
        static float lightSizeMult;  // unused, as in DoHeadLightEffect
        float lightSize = (dotProd * 0.2f) * (lightToCamDist / -150.0f + 1.0f);
        if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
        {
            lightIntensity = MIN(lightIntensity * 3.0f, 1.0f);
            lightSize *= 4.0f;
        }
        dotProd = CMaths::Sqrt(dotProd);
        if (m_fBrakePedal > 0.0f && !m_nVehicleFlags.bIsHandbrakeOn && pDriver)
        {
            colR = 128 * lightIntensity;
            colG = 0;
            colB = 0;
            isLightOn = true;
        }
        else if (lightsOn)
        {
            colR = 96 * lightIntensity;
            colG = 0;
            colB = 0;
            isLightOn = true;
        }
        else
        {
            colR = 0;
            colG = 0;
            colB = 0;
            isLightOn = false;
        }
        CCoronas::RegisterCorona(lightFxId, this, colR, colG, colB, 128, lightPos, lightSize,
                                 150.0f * TheCamera.LODDistMultiplier, 1, 0, 1, 0, 0, dotProd, false, 0.5f, false,
                                 15.0f, false, false);
    }
    return isLightOn && !forcedOff;
}

void CVehicle::DoReverseLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff,
                                    uint32 nLightFlags, bool8 lightsOn)
{
}

// lightPos is declared at 11054, in the `if (!bForcedOff)` block before the rear-light test (11055), not inside the
// brake test. The bUse* locals (10980-10983) carry DW_AT_const_value 0 although they're computed (as does
// bForcedOff); their exact spelling isn't confirmed by the columns. The rear lights both test RIGHT_TAIL_LIGHT, as
// in the original.
// the ZR350's pop-up headlights; the opening's rate stays 0.01f: with the name its statement wraps to a third line
// and the line table no longer matches the original's
static TweakFloat HEADLIGHT_ZR350_ANGLE = 40.0f * PI / 180.0f;
static TweakFloat HEADLIGHT_ZR350_RATE = 0.01f;

// nLightFlags (from the vehicles' PreRender): 1 the vehicle has left lights too (a pair), 4 its lights ignore damage,
// 16 no headlights, 32 no tail lights (cars also pass 2, which nothing here reads)
void CVehicle::DoVehicleLights(CMatrix &matVehicle, uint32 nLightFlags)
{
    if (ms_forceVehicleLightsOff)
        return;

    bool8 lightsShouldBeOn = GetVehicleLightsStatus();

    if (m_nVehicleFlags.bLightsOn != lightsShouldBeOn)
    {
        if (GetStatus() != STATUS_WRECKED)
        {
            if (GetStatus() != STATUS_ABANDONED || GetVehicleType() == VEHICLE_TYPE_TRAIN)
            {
                m_nVehicleFlags.bLightsOn = lightsShouldBeOn;
            }
            else if (m_nVehicleFlags.bLightsOn && ABS(TheCamera.GetPosition().x - GetPosition().x) +
                                                          ABS(TheCamera.GetPosition().y - GetPosition().y) >
                                                      100.0f)
            {
                m_nVehicleFlags.bLightsOn = false;
            }
        }
    }

    bool bForcedOn = false, bForcedOff = false;
    if (OverrideLights != NO_CAR_LIGHT_OVERRIDE)
    {
        if (OverrideLights == FORCE_CAR_LIGHTS_OFF)
            m_nVehicleFlags.bLightsOn = false;
        if (OverrideLights == FORCE_CAR_LIGHTS_ON)
            bForcedOn = true;
    }

    if (IsAlarmActivated())
    {
        if (CTimer::GetTimeInMilliseconds() & 256)
        {
            bForcedOn = true;
            bForcedOff = false;
        }
        else
        {
            bForcedOn = false;
            bForcedOff = true;
        }
    }

    if (GetModelIndex() == MODEL_ZR350 && GetStatus() != STATUS_WRECKED && m_nVehicleFlags.bEngineOn)
    {
        if (m_nVehicleFlags.bLightsOn || bForcedOn || IsAlarmActivated())
        {
            ((CAutomobile *)this)->PropRotate =
                CMaths::Min(HEADLIGHT_ZR350_ANGLE, ((CAutomobile *)this)->PropRotate + 0.01f * CTimer::GetTimeStep());
            if (((CAutomobile *)this)->PropRotate < HEADLIGHT_ZR350_ANGLE)
                return;
        }
        else if (((CAutomobile *)this)->PropRotate > 0.0f)
        {
            ((CAutomobile *)this)->PropRotate =
                CMaths::Max(0.0f, ((CAutomobile *)this)->PropRotate - HEADLIGHT_ZR350_RATE * CTimer::GetTimeStep());
        }
    }

    m_bLightOnFR = false;
    m_bLightOnFL = false;
    m_bLightOnRR = false;
    m_bLightOnRL = false;

    CAutomobile *pCar = GetBaseVehicleType() == VEHICLE_TYPE_CAR ? (CAutomobile *)this : NULL;

    bool bUseFR = (nLightFlags & 4) || (pCar && pCar->Damage.GetLightStatus(RIGHT_HEADLIGHT) == DT_LIGHT_OK);
    bool bUseFL = (nLightFlags & 1) &&
                  ((nLightFlags & 4) || (pCar && pCar->Damage.GetLightStatus(LEFT_HEADLIGHT) == DT_LIGHT_OK));
    bool bUseRR = (nLightFlags & 4) || (pCar && pCar->Damage.GetLightStatus(RIGHT_TAIL_LIGHT) == DT_LIGHT_OK);
    // original bug: the rear left light tests the right tail light's damage
    bool bUseRL = (nLightFlags & 1) &&
                  ((nLightFlags & 4) || (pCar && pCar->Damage.GetLightStatus(RIGHT_TAIL_LIGHT) == DT_LIGHT_OK));

    if (nLightFlags & 16)
    {
        bUseFR = false;
        bUseFL = false;
    }

    if (nLightFlags & 32)
    {
        bUseRR = false;
        bUseRL = false;
    }

    if (!m_nVehicleFlags.bEngineOn)
        return;

    if (m_nVehicleFlags.bLightsOn || bForcedOn || bForcedOff)
    {
        m_bLightOnFR = DoHeadLightEffect(0, matVehicle, true, bForcedOff || !bUseFR);
        m_bLightOnFL = DoHeadLightEffect(0, matVehicle, false, bForcedOff || !bUseFL);

        if (m_bLightOnFR)
            DoHeadLightEffect(1, matVehicle, true, bForcedOff || !bUseFR);

        if (m_bLightOnFL)
            DoHeadLightEffect(1, matVehicle, false, bForcedOff || !bUseFL);

        m_bLightOnRR = DoTailLightEffect(0, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, true);
        if (m_bLightOnRR)
            DoTailLightEffect(1, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, true);

        if (nLightFlags & 1)
        {
            m_bLightOnRL = DoTailLightEffect(0, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, true);
            if (m_bLightOnRL)
                DoTailLightEffect(1, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, true);
        }

        if (GetVehicleType() != VEHICLE_TYPE_TRAIN && !bForcedOff)
            DoHeadLightReflection(matVehicle, nLightFlags, bUseFL, bUseFR);

        if (!bForcedOff)
        {
            if (bUseFR || bUseFL)
            {
                if (m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y < 0.45f * 0.45f)
                    CPointLights::AddLight(CPointLights::PLTYPE_DIRECTIONAL, GetPosition(), matVehicle.GetForward(),
                                           20.0f, 1.0f, 1.0f, 1.0f, CPointLights::FOGEFF_ON, false, NULL);
                else
                    CPointLights::AddLight(CPointLights::PLTYPE_DIRECTIONAL, GetPosition(), matVehicle.GetForward(),
                                           20.0f, 1.0f, 1.0f, 1.0f, CPointLights::FOGEFF_OFF, false, NULL);
            }

            CVector lightPos = GetPosition() - 4.0f * matVehicle.GetForward();
            if (bUseRR || bUseRL)
            {
                if (m_fBrakePedal > 0.0f && !m_nVehicleFlags.bIsHandbrakeOn && pDriver)
                {
                    // statics: the DWARF lists them at function scope with no location (folded constants)
                    static float redLight = 0.1f;
                    static float greenLight = 0.02f;
                    static float blueLight = 0.02f;
                    CPointLights::AddLight(CPointLights::PLTYPE_DIRECTIONAL, lightPos, -matVehicle.GetForward(), 10.0f,
                                           redLight, greenLight, blueLight, CPointLights::FOGEFF_OFF, false, this);
                }
            }
        }
    }
    else
    {
        m_bLightOnRR = DoTailLightEffect(0, matVehicle, true, !bUseRR, nLightFlags, false);
        if (m_bLightOnRR)
            DoTailLightEffect(1, matVehicle, true, !bUseRR, nLightFlags, false);

        if (nLightFlags & 1)
        {
            m_bLightOnRL = DoTailLightEffect(0, matVehicle, false, !bUseRL, nLightFlags, false);
            if (m_bLightOnRL)
                DoTailLightEffect(1, matVehicle, false, !bUseRL, nLightFlags, false);
        }
    }
}

void CVehicle::FillVehicleWithPeds(bool bBigPeds)
{
    CPed *pNewPed;
    int32 i;
    bool bAddOne;
    int32 MI;
    CPlayerPed *pPlayer = CWorld::Players[0].pPed;
    if (bBigPeds)
    {
        CStats::SetStatValue(FAT, 1000.0f);
        pPlayer->GetPlayerData()->m_pClothes->SetModel("afro", CLOTHES_HEAD);
        CClothes::RebuildPlayer(pPlayer, false);
        MI = 0;
    }
    else
        MI = MODEL_WMOST;
    for (i = -1; i < m_nMaxPassengers; i++)
    {
        bAddOne = true;
        if (i == -1 && pDriver && pDriver == pPlayer)
            bAddOne = false;
        if (bAddOne)
        {
            if (CStreaming::HasModelLoaded(MI))
            {
                pNewPed = CPopulation::AddPed(PEDTYPE_CIVFEMALE, MI, GetPosition(), false);
                if (i == -1)
                {
                    if (pDriver)
                        delete pDriver;
                    CCarEnterExit::SetPedInCarDirect(pNewPed, this, 0, true);
                }
                else
                {
                    if (pPassengers[i])
                        delete pPassengers[i];
                    int door = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*this, i);
                    CCarEnterExit::SetPedInCarDirect(pNewPed, this, door, false);
                }
            }
            else
                CStreaming::RequestModel(MI, STRFLAG_FORCE_LOAD);
        }
    }
}

float CVehicle::GetDooorAngleOpenRatio(const eDoors doorId) const
{
    return 0.0f;
}
void CVehicle::ProcessOpenDoor(CPed *pPed, uint32 nDoor, uint32 nAnimGroupId, uint32 nAnimId, float fCurrTime)
{
    eDoors DoorId;
    switch (nDoor)
    {
    case CAR_DOOR_RF:
        DoorId = FRONT_RIGHT_DOOR;
        break;
    case CAR_DOOR_RR:
        DoorId = REAR_RIGHT_DOOR;
        break;
    case CAR_DOOR_LF:
        DoorId = FRONT_LEFT_DOOR;
        break;
    case CAR_DOOR_LR:
        DoorId = REAR_LEFT_DOOR;
        break;
    default:
        DoorId = FRONT_LEFT_DOOR;
        break;
    }

    if (IsDoorMissing(DoorId))
        return;

    float fTimeToBeginOpenDoor;
    float fTimeToEndOpenDoor;
    float fDurationOpenDoor;
    float fTimeToBeginCloseDoor;
    float fTimeToEndCloseDoor;
    float fDurationCloseDoor;
    float fTimeRatio;

    switch (nAnimId)
    {
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
        CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE,
                                                       fTimeToBeginOpenDoor, fTimeToEndOpenDoor);
        if (fCurrTime > fTimeToBeginOpenDoor && fCurrTime < fTimeToEndOpenDoor)
        {
            fDurationOpenDoor = fTimeToEndOpenDoor - fTimeToBeginOpenDoor;
            fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / fDurationOpenDoor;
            if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < fTimeToBeginOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, false);
        break;
    case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
    case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
        CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE,
                                                       fTimeToBeginCloseDoor, fTimeToEndCloseDoor);
        if (fCurrTime > fTimeToBeginCloseDoor && fCurrTime < fTimeToEndCloseDoor)
        {
            fDurationCloseDoor = fTimeToEndCloseDoor - fTimeToBeginCloseDoor;
            fTimeRatio = 1.0f - (fCurrTime - fTimeToBeginCloseDoor) / fDurationCloseDoor;
            if (GetDooorAngleOpenRatio(DoorId) > fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndCloseDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        else if (fCurrTime < fTimeToBeginCloseDoor)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        break;
    case ANIM_VEH_GETOUT_FRONT_LHS:
    case ANIM_VEH_GETOUT_FRONT_RHS:
    case ANIM_VEH_GETOUT_REAR_LHS:
    case ANIM_VEH_GETOUT_REAR_RHS:
        CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE,
                                                       fTimeToBeginOpenDoor, fTimeToEndOpenDoor);
        if (fCurrTime > fTimeToBeginOpenDoor && fCurrTime < fTimeToEndOpenDoor)
        {
            fDurationOpenDoor = fTimeToEndOpenDoor - fTimeToBeginOpenDoor;
            fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / fDurationOpenDoor;
            if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < fTimeToBeginOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
        CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE,
                                                       fTimeToBeginCloseDoor, fTimeToEndCloseDoor);
        if (fCurrTime > fTimeToBeginCloseDoor && fCurrTime < fTimeToEndCloseDoor)
        {
            fDurationCloseDoor = fTimeToEndCloseDoor - fTimeToBeginCloseDoor;
            fTimeRatio = 1.0f - (fCurrTime - fTimeToBeginCloseDoor) / fDurationCloseDoor;
            OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndCloseDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        else if (fCurrTime < fTimeToBeginCloseDoor)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        break;
    case ANIM_VEH_PULLOUT_LHS:
    case ANIM_VEH_PULLOUT_RHS:
    case ANIM_VEH_PULLOUT_WINDOW:
        if (nAnimGroupId == ANIM_VEH_STD || nAnimGroupId == ANIM_VEH_LOW || nAnimGroupId == ANIM_VEH_TRK ||
            nAnimGroupId == ANIM_VEH_COACH || nAnimGroupId == ANIM_VEH_BUS || nAnimGroupId == ANIM_VEH_CONVERTIBLE ||
            nAnimGroupId == ANIM_VEH_MTRUCK || nAnimGroupId == ANIM_VEH_STD_HIGH || nAnimGroupId == ANIM_VEH_BFINJ)
        {
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        }
        break;
    case ANIM_VEH_JUMPOUT_LHS:
    case ANIM_VEH_JUMPOUT_RHS:
        if (fCurrTime > 0.01f && fCurrTime < 0.1f)
        {
            fTimeRatio = (fCurrTime - 0.01f) / 0.09f;
            if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > 0.1f)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < 0.01f)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    case ANIM_VEH_CLOSE_DOOR_ROLLING:
        if (fCurrTime < 0.3f && fCurrTime > 0.05f)
        {
            fTimeRatio = (fCurrTime - 0.05f) / 0.15f;
            if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > 0.3f && fCurrTime < 0.475f)
        {
            fTimeRatio = 1.0f - (fCurrTime - 0.3f) / (0.475f - 0.3f);
            if (GetDooorAngleOpenRatio(DoorId) > fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > 0.475f)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    case ANIM_VEH_JACKED_LHS:
    case ANIM_VEH_JACKED_RHS:
        if (fCurrTime > 0.1f && fCurrTime < 0.4f)
        {
            fTimeRatio = (fCurrTime - 0.1f) / 0.3f;
            OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > 0.4f)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < 0.1f)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    case ANIM_VEH_FALL_OUT_LHS:
    case ANIM_VEH_FALL_OUT_RHS:
        if (fCurrTime > 0.1f && fCurrTime < 0.4f)
        {
            fTimeRatio = (fCurrTime - 0.1f) / 0.3f;
            OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > 0.4f)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < 0.1f)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    }
}

CEntity *CVehicle::m_pTappedGasTankVehicle;

bool CVehicle::CanPedLeanOut(CPed *pPed) const
{
    const int AnimGroup = pHandling->AnimGroup;
    switch (AnimGroup)
    {
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
        return false;
    case 13:
        return pPed == pPassengers[0] || pPed == pDriver;
    }
    if (GetVehicleType() == VEHICLE_TYPE_HELI || GetVehicleType() == VEHICLE_TYPE_PLANE ||
        GetVehicleType() == VEHICLE_TYPE_TRAIN || GetVehicleType() == VEHICLE_TYPE_BOAT)
        return false;
    return true;
}

void CVehicle::SetVehicleCreatedBy(Int32 NewVehicleCreatedBy, bool DontAdd)
{
    if (DontAdd)
    {
        VehicleCreatedBy = NewVehicleCreatedBy;
        return;
    }
    if (VehicleCreatedBy != NewVehicleCreatedBy)
    {
        CCarCtrl::UpdateCarCount(this, true);
        VehicleCreatedBy = NewVehicleCreatedBy;
        CCarCtrl::UpdateCarCount(this, false);
    }
}

float CVehicle::GetNewSteeringAmt()
{
    return 0.0f;
}

CVector CVehicle::GetGasTankPosition()
{
    CVector vecGasTank = GetPosition();
    if (m_nVehicleFlags.bPetrolTankIsWeakPoint)
    {
        CVector vecLocalGasTankPos =
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_PETROLCAP_POSN);
        if (vecLocalGasTankPos != CVector(0.0f, 0.0f, 0.0f))
            vecGasTank = GetMatrix() * vecLocalGasTankPos;
    }
    return vecGasTank;
}

void CVehicle::SetTappedGasTankVehicle(CEntity *pTappedGasTankVehicle)
{
    TIDYREF(m_pTappedGasTankVehicle, &m_pTappedGasTankVehicle);
    m_pTappedGasTankVehicle = pTappedGasTankVehicle;
    if (pTappedGasTankVehicle)
        REGREF(pTappedGasTankVehicle, &m_pTappedGasTankVehicle);
}

bool CVehicle::GetHasDualExhausts()
{
    return (pHandling->mFlags & MF_DOUBLE_EXHAUST) != 0;
}
