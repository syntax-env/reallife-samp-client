// All 133 functions match with the original's compiler, the Windows NDK's clang.exe (tools/cc.sh). The Linux
// ndk-clang (GTASA_CLANG=linux) gets UpdateWheelMatrix 48 bytes longer, and so the offsets of NitrousControl's and
// SetupDamageAfterLoad's tail calls: the host's qsort decides it (see UpdateWheelMatrix's comment and
// docs/symptoms/host-qsort-order-changes-phi-uses.md).
#include "Automobile.h"
#include "Bike.h"
#include "Boat.h"
#include "Heli.h"
#include "Planes.h"
#include "Trailer.h"
#include "MonsterTruck.h"
#include "handlingMgr.h"
#include "../Animation/AnimManager.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Camera.h"
#include "../Core/Crime.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/PtrList.h"
#include "../Control/carctrl.h"
#include "../Control/script.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/Streaming.h"
#include "../Task/TaskTypes.h"
#include <string.h>
#include "../Control/gamelogic.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/handy.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Haptics.h"
#include "../Core/SurfaceTable.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Control/cheat.h"
#include "../Event/EventGroup.h"
#include "../Weapons/explosion.h"
#include "../Objects/CutsceneObject.h"
#include "../Renderer/glass.h"
#include "../Core/TimeCycle.h"
#include "Floater.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../../RWMBR/SDK/plugin/matfx/rpmatfx.h"
#include "../Control/garages.h"
#include "../Control/carai.h"
#include "../Renderer/weather.h"
#include "../Core/Game.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/zonecull.h"
#include "../Core/Wanted.h"
#include "../Control/darkel.h"
#include "../Core/localisation.h"
#include "../Peds/copped.h"
#include "../Control/record.h"
#include "../Control/remote.h"
#include "../FrontEnd/HID.h"
#include "WaterLevel.h"
#include "../Weapons/Weapon.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/ColLine.h"
#include "../Core/ModelIds.h"

float CAR_BALANCE_MULT = 0.08f;

static const float BRAKE_TO_REVERSE_DURATION = 20.0f;  // line 126
static const float DAMAGED_DOOR_MAX_ANGLE = 0.15f;  // line 127

uint16 TOWTRUCK_HOIST_DOWN_LIMIT = 20000;
uint16 TOWTRUCK_HOIST_UP_LIMIT = 10000;
int16 DEFAULT_COLLISION_EXTENDLIMIT = 2500;
float TOWTRUCK_ROT_ANGLE = 0.4f;
float TOWTRUCK_WIRE_LENGTH = 1.0f;

Bool8 CAutomobile::m_sAllTaxiLights;

RwObject *GetCurrentAtomicObjectCB(RwObject *pObject, void *data)
{
    if (RpAtomicGetFlags(pObject) & rpATOMICRENDER)
        *(RpAtomic **)data = (RpAtomic *)pObject;

    return pObject;
}

CAutomobile::CAutomobile(int nModelIndex, UInt8 CreatedBy, UInt8 DoSuspensionLines)
    : CVehicle(CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);
    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    m_baseVehicleType = m_vehicleType = VEHICLE_TYPE_CAR;
    m_BlowUpTimer = 0.0f;
    nBrakesOn = 0;

    // the original normalises the value to 0/1 (cmp; movne): a conversion to bool
    m_nAutomobileFlags.bTaxiLight = m_sAllTaxiLights ? true : false;
    m_nAutomobileFlags.bShouldNotChangeColour = false;
    m_nAutomobileFlags.bWaterTight = false;
    m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown = false;
    m_nAutomobileFlags.bCanBeVisiblyDamaged = true;
    m_nAutomobileFlags.bTankExplodesCars = true;
    m_nAutomobileFlags.bIsBoggedDownInSand = false;
    m_nAutomobileFlags.bIsMonsterTruck = false;

    SetModelIndex(nModelIndex);

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    if ((hFlagsLocal & HF_HYDRAULICS_GEOMETRY) && (CGeneral::GetRandomNumber() & 3) == 0)
    {
        AddVehicleUpgrade(MI_HYDRAULICS);
    }

    pFlyingHandling = mod_HandlingManager.GetFlyingPointer(nHandlingIndex);

    fBrakeCount = BRAKE_TO_REVERSE_DURATION;
    m_fGasPedalAudioRevs = 0.0f;
    m_fEngineRevs = 0.0f;
    m_fEngineForce = 0.0f;

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_nVehicleFlags.bIsVan = false;
    m_nVehicleFlags.bIsBus = false;
    m_nVehicleFlags.bIsBig = false;
    m_nVehicleFlags.bLowVehicle = false;

    if (pHandling->mFlags & MF_IS_VAN)
        m_nVehicleFlags.bIsVan = true;
    if (pHandling->mFlags & MF_IS_BIG)
        m_nVehicleFlags.bIsBig = true;
    if (pHandling->mFlags & MF_IS_BUS)
        m_nVehicleFlags.bIsBus = true;
    if (pHandling->mFlags & MF_IS_LOW)
        m_nVehicleFlags.bLowVehicle = true;

    if (m_nVehicleFlags.bIsBus)
    {
        Door[FRONT_LEFT_DOOR].Init(-HALFPI, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(HALFPI, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    if (GetModelIndex() == MODEL_RHINO)
    {
        Door[REAR_LEFT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
        Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);

        RwObject *pRwObject;

        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_LM]);
        rwObjectSetFlags(pRwObject, 0);
        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_RM]);
        rwObjectSetFlags(pRwObject, 0);
    }
    else if (m_nVehicleFlags.bIsVan)
    {
        Door[REAR_LEFT_DOOR].Init(-HALFPI, 0.0f, DOOR_DIRN_POS_X, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[REAR_RIGHT_DOOR].Init(HALFPI, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[REAR_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[REAR_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    if (pHandling->mFlags & MF_REVERSE_BONNET)
        Door[BONNET].Init(-PI * 0.3f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_X, DOOR_FLAG_BONNET);
    else
        Door[BONNET].Init(PI * 0.3f, 0.0f, DOOR_DIRN_POS_Y, DOOR_AXIS_X, DOOR_FLAG_BONNET);

    if (pHandling->mFlags & MF_HANGING_BOOT)
        Door[BOOT].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Z, DOOR_AXIS_X, DOOR_FLAG_LATCHES);
    else if (pHandling->mFlags & MF_TAILGATE_BOOT)
        Door[BOOT].Init(HALFPI, 0.0f, DOOR_DIRN_POS_Z, DOOR_AXIS_X, DOOR_FLAG_LATCHES);
    else
        Door[BOOT].Init(-PI * 0.3f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_X, DOOR_FLAG_LATCHES);

    if (pHandling->mFlags & MF_NO_DOORS)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);
    }

    for (int i = 0; i < MAX_DOORS; i++)
        DoorRotation[i] = CGeneral::GetRandomNumberInRange(-DAMAGED_DOOR_MAX_ANGLE, DAMAGED_DOOR_MAX_ANGLE);

    if (GetModelIndex() == MODEL_TOWTRUCK && m_aCarNodes[CAR_MISC_B])
    {
        if (BouncingPanels[0].GetCompIndex() == -1)
            BouncingPanels[0].SetPanel(CAR_MISC_B, 2, 1.0f);
    }
    else if (GetModelIndex() == MODEL_TRACTOR && m_aCarNodes[CAR_BOOT])
    {
        if (BouncingPanels[0].GetCompIndex() == -1)
            BouncingPanels[0].SetPanel(CAR_BOOT, 1, 1.0f);
    }

    if (hFlagsLocal & HF_SWINGING_CHASSIS)
    {
        ChassisDoor.m_nDoorState = 1;

        float fMaxAngle = 0.02f;
        if (GetModelIndex() == MODEL_ESPERANT || GetModelIndex() == MODEL_COPCARVG)
            fMaxAngle = 0.03f;
        else if (GetModelIndex() == MODEL_STRETCH)
            fMaxAngle = 0.01f;

        ChassisDoor.Init(fMaxAngle * PI, fMaxAngle * -PI, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z,
                         DOOR_FLAG_SPRING | DOOR_FLAG_KEEP_STATE);
    }
    else if (GetModelIndex() == MODEL_FIRELA)
    {
        ChassisDoor.Init(PI * 0.1f, -PI * 0.1f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_KEEP_STATE | DOOR_FLAG_SLOW);
        ChassisDoor.m_nDoorState = 1;
    }

    m_vecOldMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecOldTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.05f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff * 0.5f / GAME_AIR_RESISTANCE_MASS;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    ZRot = ZRotSpeed = 0.0f;

    m_fSteerAngle = 0.0f;
    m_fGasPedal = 0.0f;
    m_fBrakePedal = 0.0f;

    pEntityThatSetUsOnFire = NULL;

    m_fGasPedalAudioRevs = 0.0f;
    m_cHorn = 0;
    m_nHornPattern = 0;

    fPrevSpeed = 0.0f;
    m_nSuspensionHydraulics = m_nOldSuspensionHydraulics = 0;
    m_nBusDoorTimer = m_nBusDoorStart = 0;

    for (int32 i = 0; i < 4; i++)
    {
        m_aGroundPhysicalPtrs[i] = NULL;
        m_aGroundOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        m_aRatioHistory[i] = BILLS_EXTENSION_LIMIT;
        m_aWheelCounts[i] = 0.0f;
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelAngularVelocity[i] = 0.0f;
        m_aWheelLongitudinalSlip[i] = 0.0f;
        m_aWheelState[i] = WS_ROLLING;

        aWheelSkidmarkType[i] = SKIDMARKTYPE_DEFAULT;
        bWheelBloody[i] = false;
    }

    nNoOfContactWheels = 0;
    m_nDriveWheelsOnGround = 0;
    m_nDriveWheelsOnGroundLastFrame = 0;
    m_fHeightAboveRoad = 0.0f;
    m_fRearHeightAboveRoad = 0.0f;
    m_fExtraTractionMult = 1.0f;
    m_fTyreTemp = 1.0f;

    if (DoSuspensionLines)
        SetupSuspensionLines();

    m_nNumPassengers = 0;
    SetStatus(STATUS_SIMPLE);

    if (m_eDoorLockState == CARLOCK_UNLOCKED)
    {
        if (IsLawEnforcementVehicle())
            m_eDoorLockState = CARLOCK_LOCKED_INITIALLY;
    }

    PropRotate = 0.0f;
    HeliRequestedOrientation = -1.0f;
    m_HarvesterTimer = 0;
    LeftDoorOpenForDriveBys = 0.0f;
    RightDoorOpenForDriveBys = 0.0f;
    GunOrientation = 0.0f;
    GunElevation = 0.05f;

    // Model -2 isn't a real model, so this test is dead code in the original
    if (m_nModelIndex == -2)
    {
        RwObject *pWheel = GetFirstObject(m_aCarNodes[CAR_WHEEL_LF]);
        rwObjectSetFlags(pWheel, 0);

        if (m_nModelIndex == -2)
        {
            CMatrix matrix;
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RF]), false);
            CMatrix mat2(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LF]), false);
            CVector vecFLeft = mat2.GetTranslate();
            vecFLeft.y = 0.0f;
            vecFLeft.x += 0.1f;
            matrix.SetTranslate(vecFLeft);
            matrix.UpdateRW();
        }
    }
    else if (m_nModelIndex == MODEL_RHINO)
    {
        m_nPhysicalFlags.bNotDamagedByBullets = true;
        m_nPhysicalFlags.bIgnoresExplosions = true;
    }

    m_pFxSysNitro1 = NULL;
    m_pFxSysNitro2 = NULL;

    m_VehicleAudioEntity.Initialise(this);

    m_heliDustRatio = 0.0f;
    m_statusWhenEngineBlown = 0;
}

CAutomobile::~CAutomobile()
{
    if (m_fxSysEngFire)
    {
        m_fxSysEngFire->Kill();
        m_fxSysEngFire = NULL;
    }

    StopNitroEffect();

    m_VehicleAudioEntity.Terminate();
}

void CAutomobile::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);
    SetupModelNodes();
}

void CAutomobile::SetupModelNodes()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    for (int32 i = 0; i < MAX_CAR_NODES; i++)
        m_aCarNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((RpClump *)m_pRwObject, m_aCarNodes);
}

void CAutomobile::SetupSuspensionLines()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    bool bFirstTime = false;
    if (pColData->m_pLineArray == NULL)
    {
        if (GetModelIndex() == MODEL_RHINO)
            pColData->m_nNoOfLines = 12;
        else
            pColData->m_nNoOfLines = 4;

        pColData->m_pLineArray = (CColLine *)CMemoryMgr::Malloc(pColData->m_nNoOfLines * sizeof(CColLine));
        bFirstTime = true;
    }

    int16 i;
    bool bFrontWheel = true;  // unused
    for (i = 0; i < 4; i++)
    {
        CVector posn;

        pModelInfo->GetWheelPosn(i, posn, false);

        if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            posn.x += (posn.x > 0.0f ? 0.15f : -0.15f);
        }

        m_aWheelSuspensionHeights[i] = posn.z;

        posn.z += pHandling->fSuspensionUpperLimit;
        pColData->m_pLineArray[i].m_vecStart = posn;
        // clang-format off
        posn.z += -pHandling->fSuspensionUpperLimit + pHandling->fSuspensionLowerLimit - pModelInfo->GetWheelScale(i==0 || i==2)*0.5f;
        // clang-format on
        pColData->m_pLineArray[i].m_vecEnd = posn;

        m_fSuspensionLength[i] = pHandling->fSuspensionUpperLimit - pHandling->fSuspensionLowerLimit;
        m_fLineLength[i] = pColData->m_pLineArray[i].m_vecStart.z - pColData->m_pLineArray[i].m_vecEnd.z;
    }

    // only the calls are left (line 667): the original's body here was compiled out; which appearances it tests
    // besides APR_PLANE (5) is unknown
    if (GetVehicleAppearance() == APR_PLANE || GetVehicleAppearance() == APR_HELI)
    {
    }

    float fStart = pColData->m_pLineArray[0].m_vecStart.z;
    float fLength = m_fSuspensionLength[0];
    // clang-format off
    fLength *= 1.0f - 1.0f/(4.0f*pHandling->fSuspensionForce);
    m_fHeightAboveRoad = -fStart + fLength + pModelInfo->GetWheelScale(true)*0.5f;
    fStart = pColData->m_pLineArray[3].m_vecStart.z;
    fLength = m_fSuspensionLength[3];
    fLength *= 1.0f - 1.0f/(4.0f*pHandling->fSuspensionForce);
    m_fRearHeightAboveRoad = -fStart + fLength + pModelInfo->GetWheelScale(false)*0.5f;

    for (i = 0; i < 4; i++)
        m_aWheelSuspensionHeights[i] = -m_fHeightAboveRoad + pModelInfo->GetWheelScale(i==0 || i==2)*0.5f;
    // clang-format on

    if (pColData->m_pLineArray[0].m_vecEnd.z < colModel.GetBoundBox().m_vecMin.z)
        colModel.GetBoundBox().m_vecMin.z = pColData->m_pLineArray[0].m_vecEnd.z;

    // fLength's location list holds the MAX here, and the columns (697: 31, 698: 39, 702: 39) fit
    // GetBoundSphere().m_fRadius, not the radius accessors
    fLength = MAX(colModel.GetBoundBox().m_vecMin.Magnitude(), colModel.GetBoundBox().m_vecMax.Magnitude());
    if (colModel.GetBoundSphere().m_fRadius < fLength)
        colModel.GetBoundSphere().m_fRadius = fLength;

    if (GetModelIndex() == MODEL_RCBANDIT)
    {
        colModel.GetBoundSphere().m_fRadius = 2.0f;
        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
            pColData->m_pSphereArray[i].m_fRadius = 0.3f;
    }

    if ((pHandling->mFlags & MF_FORCE_GRND_CLEARANCE) && bFirstTime)
    {
        float MIN_CLEARANCE_ON_MODEL = 0.25f;
        if (m_nModelIndex == MODEL_KART)
            MIN_CLEARANCE_ON_MODEL = 0.12f;

        float fMinPos = MIN_CLEARANCE_ON_MODEL - m_fHeightAboveRoad;
        for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius < fMinPos)
            {
                if (pColData->m_pSphereArray[i].m_fRadius > 0.4f)
                    pColData->m_pSphereArray[i].m_fRadius =
                        CMaths::Max(0.4f, pColData->m_pSphereArray[i].m_vecCentre.z - fMinPos);

                pColData->m_pSphereArray[i].m_vecCentre.z = fMinPos + pColData->m_pSphereArray[i].m_fRadius;
            }
        }
    }

    if (GetModelIndex() == MODEL_RHINO)
    {
        for (int nSide = 0; nSide < 2; nSide++)
        {
            for (int nLine = 0; nLine < 4; nLine++)
            {
                float fMinMult = (nLine + 1) * 0.2f;
                float fMaxMult = 1.0f - fMinMult;
                pColData->m_pLineArray[4 + nSide * 4 + nLine].m_vecStart =
                    fMaxMult * pColData->m_pLineArray[nSide * 2].m_vecStart +
                    fMinMult * pColData->m_pLineArray[nSide * 2 + 1].m_vecStart;
                pColData->m_pLineArray[4 + nSide * 4 + nLine].m_vecEnd =
                    fMaxMult * pColData->m_pLineArray[nSide * 2].m_vecEnd +
                    fMinMult * pColData->m_pLineArray[nSide * 2 + 1].m_vecEnd;
            }
        }
    }
}

static TweakFloat MAX_RESTING_SPEED = 0.02f;
static TweakFloat MAX_LOWER_SPEED = 0.01f;
static TweakInt32 CRAWL_COUNTER = 20;
static TweakInt32 ACTIVE_COUNTER = 60;
static TweakInt32 JACKED_COUNTER = 500;
static TweakFloat HYDRAULIC_CRAWL_LENGTH_MULT = 0.7f;
static TweakFloat HYDRAULIC_MIN_OVERLAP = 0.1f;
static TweakFloat HYDRAULIC_MIN_JACKED_OVERLAP = 0.0f;
static TweakFloat HYDRAULIC_STICK_CONTROL_MULT = 1.5f;
static TweakFloat HYDRAULIC_DAMPING = 0.1f;
static TweakFloat HYDRAULIC_FORCE_MULT = 1.0f;
static TweakFloat HYDRAULIC_JACKED_MOVE_DIFF = 0.2f;
static TweakFloat LOWRIDER_HYDRAULIC_FORCE_MULT = 1.5f;
static TweakFloat LOWRIDER_HYDRAULIC_JACKED_MOVE_DIFF = 0.4f;

const TweakInt32 CAutomobile::GetJackedCounter()
{
    return JACKED_COUNTER;
}

void CAutomobile::HydraulicControl()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModelDefault = pModelInfo->GetColModel();  // unused (no location in the DWARF)
    float fWheelRad = pModelInfo->m_wheelScale * 0.5f;
    float aWheelColPts[4];

    if (GetStatus() != STATUS_PLAYER)
    {
        if (GetStatus() != STATUS_PHYSICS || VehicleCreatedBy != MISSION_VEHICLE || m_nSpecialColModel < 0)
            return;
    }

    if (hFlagsLocal & HF_HYDRAULICS_NOT_AVAILABLE)
        return;

    float fStdUpper, fStdLower, fStdLength;
    float fJackedUpper, fJackedLower, fJackedLength;
    uint16 i;
    uint16 setting = 0;  // unused
    CVector posn;

    CPlayerPed *pPlayerPed = NULL;
    if (GetStatus() == STATUS_PLAYER)
    {
        if (pDriver && pDriver->IsPlayer())
            pPlayerPed = (CPlayerPed *)pDriver;

        if (CGameLogic::GameState != CGameLogic::GAMESTATE_PLAYING)
            return;
    }

    if (!GetSpecialColModel())
        return;

    CColModel &colModel = CVehicle::m_aSpecialColModel[m_nSpecialColModel];
    CCollisionData *pColData = colModel.GetCollisionData();

    if (m_aSpecialHydraulicData[m_nSpecialColModel].fJackedUpper >= 100.0f)
    {
        float fLowestSphereZ = 0.0f;
        for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius < fLowestSphereZ)
                fLowestSphereZ = pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius;
        }

        pModelInfo->GetWheelPosn(0, posn, false);
        fLowestSphereZ -= posn.z;

        fStdUpper = pHandling->fSuspensionUpperLimit;
        fStdLower = pHandling->fSuspensionLowerLimit;
        fStdLength = fStdUpper - fStdLower;
        if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
            fStdLength *= LOWRIDER_HYDRAULIC_FORCE_MULT;
        else
            fStdLength *= HYDRAULIC_FORCE_MULT;

        fStdUpper = fStdLower + fStdLength;

        m_aSpecialHydraulicData[m_nSpecialColModel].fStdUpper = fStdUpper;
        m_aSpecialHydraulicData[m_nSpecialColModel].fStdLower = fStdLower;

        if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
        {
            fJackedUpper = fStdUpper - LOWRIDER_HYDRAULIC_JACKED_MOVE_DIFF;
            fJackedLower = fStdLower - LOWRIDER_HYDRAULIC_JACKED_MOVE_DIFF;
        }
        else
        {
            fJackedUpper = fStdUpper - HYDRAULIC_JACKED_MOVE_DIFF;
            fJackedLower = fStdLower - HYDRAULIC_JACKED_MOVE_DIFF;
        }

        fJackedUpper = MAX(fJackedUpper, fLowestSphereZ + HYDRAULIC_MIN_JACKED_OVERLAP);
        fJackedLength = fJackedUpper - fJackedLower;

        m_aSpecialHydraulicData[m_nSpecialColModel].fJackedUpper = fJackedUpper;
        m_aSpecialHydraulicData[m_nSpecialColModel].fJackedLower = fJackedLower;

        m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedUpper = fStdUpper - fStdLength * 0.15f;
        m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower = fStdLower + fStdLength * 0.15f;

        fLowestSphereZ = fWheelRad + fLowestSphereZ;
        if (m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower > fLowestSphereZ - HYDRAULIC_MIN_OVERLAP)
        {
            float fMoveDown =
                m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower - (fLowestSphereZ - HYDRAULIC_MIN_OVERLAP);
            m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedUpper -= fMoveDown;
            m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower -= fMoveDown;
        }
    }
    else
    {
        fStdUpper = m_aSpecialHydraulicData[m_nSpecialColModel].fStdUpper;
        fStdLower = m_aSpecialHydraulicData[m_nSpecialColModel].fStdLower;
        fStdLength = fStdUpper - fStdLower;
        fJackedUpper = m_aSpecialHydraulicData[m_nSpecialColModel].fJackedUpper;
        fJackedLower = m_aSpecialHydraulicData[m_nSpecialColModel].fJackedLower;
        fJackedLength = fJackedUpper - fJackedLower;
    }

    bool bResetHistory = false;
    if (m_nSuspensionHydraulics < CRAWL_COUNTER && fPrevSpeed > MAX_RESTING_SPEED && GetGasPedal() != 0.0f)
    {
        if (m_nSuspensionHydraulics == 0)
        {
            m_nSuspensionHydraulics = CRAWL_COUNTER;
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_ON, 0.0f);
            bResetHistory = true;
        }
        else
            m_nSuspensionHydraulics++;
    }
    else if (m_nSuspensionHydraulics > 0 && m_nSuspensionHydraulics <= ACTIVE_COUNTER && fPrevSpeed < MAX_LOWER_SPEED)
    {
        m_nSuspensionHydraulics--;
        if (m_nSuspensionHydraulics == 0)
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_OFF, 0.0f);
    }

    if (pPlayerPed && pPlayerPed->GetPadFromPlayer()->HornJustDown())
    {
        if (m_nSuspensionHydraulics < JACKED_COUNTER)
            m_nSuspensionHydraulics = JACKED_COUNTER;
        else
            m_nSuspensionHydraulics = ACTIVE_COUNTER;

        if (m_nSuspensionHydraulics >= JACKED_COUNTER)
        {
            for (i = 0; i < 4; i++)
            {
                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fJackedUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fJackedLength;
                pColData->m_pLineArray[i].m_vecEnd = posn;
                m_fSuspensionLength[i] = fJackedLength;
                m_fLineLength[i] = fWheelRad + fJackedLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }

            bResetHistory = true;
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_TRIGGER, 0.0f);
        }
        else
        {
            for (i = 0; i < 4; i++)
            {
                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fStdUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fStdLength;
                pColData->m_pLineArray[i].m_vecEnd = posn;
                m_fSuspensionLength[i] = fStdLength;
                m_fLineLength[i] = fWheelRad + fStdLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }

            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC, 0.0f);
        }
    }
    else
    {
        float fControlArray[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        float fNewUpper, fNewLength;
        float fOldLowerPos;
        float fMaxLineEndDelta = 0.0f;

        if (GetStatus() == STATUS_PHYSICS)
        {
            fControlArray[0] = m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[0];
            fControlArray[1] = m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[1];
            fControlArray[2] = m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[2];
            fControlArray[3] = m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[3];
        }
        else if (pPlayerPed && !pPlayerPed->GetPadFromPlayer()->GetHydraulicJump())
        {
            float fGunLR = pPlayerPed->GetPadFromPlayer()->GetCarGunLeftRight(true, true);
            float fGunUD = pPlayerPed->GetPadFromPlayer()->GetCarGunUpDown(true, NULL, 2500.0f, true);

            float fStickMag = CMaths::Sqrt(fGunLR * fGunLR + fGunUD * fGunUD) * HYDRAULIC_STICK_CONTROL_MULT / 128.0f;
            static float HYDRAULIC_STICK_ROTATE_ANGLE = -PI / 4.0f;
            float fStickAngle = CMaths::ATan2(fGunLR, fGunUD) + HYDRAULIC_STICK_ROTATE_ANGLE;

            float fControl_3_0 = CMaths::Cos(fStickAngle) * fStickMag;
            float fControl_2_1 = CMaths::Sin(fStickAngle) * fStickMag;

            fControlArray[0] = CMaths::Max(0.0f, -fControl_3_0);
            fControlArray[1] = CMaths::Max(0.0f, -fControl_2_1);
            fControlArray[2] = CMaths::Max(0.0f, fControl_2_1);
            fControlArray[3] = CMaths::Max(0.0f, fControl_3_0);
        }

        if (m_nSuspensionHydraulics >= JACKED_COUNTER)
        {
            if (m_nSuspensionHydraulics < JACKED_COUNTER + 4)
                m_nSuspensionHydraulics++;

            for (i = 0; i < 4; i++)
            {
                if (fControlArray[i] > 1.0f)
                    fControlArray[i] = 1.0f;

                fNewUpper = fJackedUpper + (fStdUpper - fJackedUpper) * fControlArray[i];
                fNewLength = fJackedLength + (fStdLength - fJackedLength) * fControlArray[i];

                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fNewUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fNewLength;

                if (CMaths::Abs(posn.z - pColData->m_pLineArray[i].m_vecEnd.z) > CMaths::Abs(fMaxLineEndDelta))
                    fMaxLineEndDelta = posn.z - pColData->m_pLineArray[i].m_vecEnd.z;

                pColData->m_pLineArray[i].m_vecEnd = posn;

                m_fSuspensionLength[i] = fNewLength;
                m_fLineLength[i] = fWheelRad + fNewLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }
        }
        else
        {
            if (fControlArray[0] != 0.0f || fControlArray[1] != 0.0f || fControlArray[2] != 0.0f ||
                fControlArray[3] != 0.0f)
            {
                if (m_nSuspensionHydraulics == 0)
                {
                    fControlArray[0] = 0.0f;
                    fControlArray[1] = 0.0f;
                    fControlArray[2] = 0.0f;
                    fControlArray[3] = 0.0f;
                }
                m_nSuspensionHydraulics = ACTIVE_COUNTER;
            }
            else if (m_nSuspensionHydraulics == 0)
            {
                fStdUpper = m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedUpper;
                fStdLower = m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower;
                fStdLength = fStdUpper - fStdLower;
            }

            for (i = 0; i < 4; i++)
            {
                if (fControlArray[i] > 1.0f)
                    fControlArray[i] = 1.0f;

                fNewUpper = fStdUpper + (fJackedUpper - fStdUpper) * fControlArray[i];
                fNewLength = fStdLength + (fJackedLength - fStdLength) * fControlArray[i];

                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fNewUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fNewLength;

                if (CMaths::Abs(posn.z - pColData->m_pLineArray[i].m_vecEnd.z) > CMaths::Abs(fMaxLineEndDelta))
                    fMaxLineEndDelta = posn.z - pColData->m_pLineArray[i].m_vecEnd.z;

                pColData->m_pLineArray[i].m_vecEnd = posn;

                m_fSuspensionLength[i] = fNewLength;
                m_fLineLength[i] = fWheelRad + fNewLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }
        }

        if (fJackedLower - fStdLower != 0.0f && CMaths::Abs(fMaxLineEndDelta / (fJackedLower - fStdLower)) > 0.01)
        {
            fOldLowerPos = (fMaxLineEndDelta + (fJackedLower - fStdLower)) * 0.5f / (fJackedLower - fStdLower);
            if (fOldLowerPos < 0.0f)
                fOldLowerPos = 0.0f;
            else if (fOldLowerPos > 1.0f)
                fOldLowerPos = 1.0f;

            if (fOldLowerPos < 0.4f || fOldLowerPos > 0.6f)
                bResetHistory = true;

            static float TRIGGER_MOVEMENT_DOWN = 0.05f;
            static float TRIGGER_MOVEMENT_UP = 0.05f;
            static float TRIGGER_MOVEMENT_UP_SLOW = 0.025f;
            if (fOldLowerPos < 0.5f - CTimer::GetTimeStep() * TRIGGER_MOVEMENT_DOWN)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC, 0.0f);
            else if (fOldLowerPos > CTimer::GetTimeStep() * TRIGGER_MOVEMENT_UP + 0.5f)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_TRIGGER, 0.0f);
            else if (fOldLowerPos > CTimer::GetTimeStep() * TRIGGER_MOVEMENT_UP_SLOW + 0.5f)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC, 0.0f);
        }
    }

    if (bResetHistory)
    {
        for (i = 0; i < 4; i++)
        {
            float tempRatio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            m_aRatioHistory[i] = (m_aWheelRatios[i] - tempRatio) / (1.0f - tempRatio);
        }
    }

    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[0] = 0.0f;
    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[1] = 0.0f;
    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[2] = 0.0f;
    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[3] = 0.0f;
}

static TweakFloat DEFAULT_COLLISION_MOVERATE = 10.0f;
CVector PACKER_COL_PIVOT(0.0f, 0.0f, 2.0f);
static TweakFloat PACKER_COL_ANGLEMULT = -0.0001f;
CVector DOZER_COL_PIVOT(0.0f, 1.0f, -0.5f);
static TweakFloat DOZER_COL_ANGLEMULT = 0.0002f;
static TweakFloat FORKLIFT_MOVE_MULT = 0.0006f;
static TweakFloat FORKLIFT_COLLISION_MOVERATE = 10.0f;
static TweakFloat FORKLIFT_COLLISION_RETURNRATE = 20.0f;

bool CAutomobile::UpdateMovingCollision(float fScriptControl)
{
    CPad *pPad = NULL;

    if (GetModelIndex() == MODEL_DUMPER || GetModelIndex() == MODEL_PACKER || GetModelIndex() == MODEL_DOZER ||
        GetModelIndex() == MODEL_CEMENT || GetModelIndex() == MODEL_ANDROM || GetModelIndex() == MODEL_FORKLIFT)
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
    }

    if (GetStatus() != STATUS_PLAYER)
    {
        // VehicleCreatedBy first, although the code tests fScriptControl first (the other order keeps the r5 = 0
        // for the returns in a block of its own). The columns agree: the whole test is at 1229:40, the "||", and
        // with "if(" at two tabs (line 1226's merged test is at its condition's column 5, so "if(" without a space)
        // that puts the "||" 34 characters into the condition, "VehicleCreatedBy!=MISSION_VEHICLE " and not
        // "fScriptControl < 0.0f "
        if (VehicleCreatedBy != MISSION_VEHICLE || fScriptControl < 0.0f)
        {
            return false;
        }
        if (GetModelIndex() != MODEL_CEMENT && GetModelIndex() != MODEL_FORKLIFT && GetModelIndex() != MODEL_FIRELA &&
            GetModelIndex() != MODEL_ANDROM && GetModelIndex() != MODEL_DUMPER && GetModelIndex() != MODEL_PACKER &&
            GetModelIndex() != MODEL_DOZER)
        {
            return false;
        }
    }
    else
    {
        if (pDriver == NULL || pDriver->IsPlayer() != true || CGameLogic::GameState != CGameLogic::GAMESTATE_PLAYING)
        {
            return false;
        }
        pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();
    }

    if (GetModelIndex() == MODEL_FIRELA || GetModelIndex() == MODEL_CEMENT)
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
        if (fScriptControl >= 0.0f)
        {
            m_nSuspensionHydraulics = DEFAULT_COLLISION_EXTENDLIMIT * fScriptControl;
        }
        else if (pPad)
        {
            if (pPad->GetCarGunUpDown(false, NULL, 2500.0f, false) < -10)
            {
                m_nSuspensionHydraulics =
                    CMaths::Min((float)DEFAULT_COLLISION_EXTENDLIMIT,
                                (float)(m_nSuspensionHydraulics -
                                        (int32)(2 * pPad->GetCarGunUpDown(false, NULL, 2500.0f, false) *
                                                DEFAULT_COLLISION_MOVERATE * CTimer::GetTimeStep() / 128.0f)));
            }
            else if (m_nSuspensionHydraulics)
            {
                m_nSuspensionHydraulics =
                    CMaths::Max(0.0f, (float)(m_nSuspensionHydraulics -
                                              (int32)((pPad->GetCarGunUpDown(false, NULL, 2500.0f, false) + 100) *
                                                      DEFAULT_COLLISION_MOVERATE * CTimer::GetTimeStep() / 128.0f)));
            }
        }
        return false;
    }

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CColModel &colModelDefault = pModelInfo->GetColModel();
    CCollisionData *pColDataDefault = colModelDefault.GetCollisionData();

    if (GetSpecialColModel() != true)
    {
        return false;
    }

    CColModel &colModel = m_aSpecialColModel[m_nSpecialColModel];
    CCollisionData *pColData = colModel.GetCollisionData();

    int32 i;
    bool bMovedStuff = false;
    CVector vecTempVertex;
    CVector vecPivot;

    float fCarGunUpDown = pPad ? pPad->GetCarGunUpDown(true, this, DEFAULT_COLLISION_EXTENDLIMIT, false) : 0.0f;

    if (fScriptControl >= 0.0f || (pPad && CMaths::Abs(fCarGunUpDown) > 10.0f))
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
        if (fScriptControl >= 0.0f)
        {
            m_nSuspensionHydraulics = DEFAULT_COLLISION_EXTENDLIMIT * fScriptControl;
        }
        else
        {
            float fMoveRate = DEFAULT_COLLISION_MOVERATE;
            float fHydraulics;  // unused: the DWARF has it with no location
            if (GetModelIndex() == MODEL_FORKLIFT)
            {
                fMoveRate = fCarGunUpDown > 0.0f ? FORKLIFT_COLLISION_MOVERATE : FORKLIFT_COLLISION_RETURNRATE;
            }

            m_nSuspensionHydraulics = MIN(
                MAX(m_nSuspensionHydraulics + (int32)(fCarGunUpDown * fMoveRate * CTimer::GetTimeStep() / 128.0f), 0),
                DEFAULT_COLLISION_EXTENDLIMIT);
        }

        CMatrix matRot;

        if (GetModelIndex() == MODEL_DOZER && m_aCarNodes[CAR_MISC_A])
        {
            matRot.SetRotateX(DOZER_COL_ANGLEMULT * m_nSuspensionHydraulics);
            vecPivot = *RwMatrixGetPos(&m_aCarNodes[CAR_MISC_A]->modelling);
        }
        else if (GetModelIndex() == MODEL_DUMPER && GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK &&
                 m_aCarNodes[CAR_MISC_C])
        {
            matRot.SetRotateX(CMonsterTruck::DUMPER_COL_ANGLEMULT * m_nSuspensionHydraulics);
            vecPivot = *RwMatrixGetPos(&m_aCarNodes[CAR_MISC_C]->modelling);
        }
        else if (GetModelIndex() == MODEL_ANDROM && m_aCarNodes[CAR_MISC_E])
        {
            matRot.SetRotateX(CPlane::ANDROM_COL_ANGLE_MULT * m_nSuspensionHydraulics);
            vecPivot = *RwMatrixGetPos(&m_aCarNodes[CAR_MISC_E]->modelling);
        }
        else if (GetModelIndex() == MODEL_PACKER && m_aCarNodes[CAR_MISC_A])
        {
            matRot.SetRotateX(PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics);
            vecPivot = *RwMatrixGetPos(&m_aCarNodes[CAR_MISC_A]->modelling);
        }
        else if (GetModelIndex() == MODEL_FORKLIFT && m_aCarNodes[CAR_MISC_A])
        {
            matRot.SetTranslate(0.0f, 0.0f, FORKLIFT_MOVE_MULT * m_nSuspensionHydraulics);
            vecPivot = CVector(0.0f, 0.0f, 0.0f);
        }

        float fMaxMovedColZ = -1000.0f;
        float fMinMovedColZ = 1000.0f;

        for (i = 0; i < pColData->m_nNoOfTriangles; i++)
        {
            if (pColData->m_pTriangleArray[i].m_nSurfaceType == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            {
                DecompressTranslationVector(
                    vecTempVertex,
                    pColDataDefault->m_pTriCompressedVectorArray[pColDataDefault->m_pTriangleArray[i].m_nIndex1]);
                vecTempVertex = matRot * (vecTempVertex - vecPivot) + vecPivot;
                CompressTranslationVector(
                    pColData->m_pTriCompressedVectorArray[pColData->m_pTriangleArray[i].m_nIndex1], vecTempVertex);
                if (vecTempVertex.z > fMaxMovedColZ)
                {
                    fMaxMovedColZ = vecTempVertex.z;
                }
                else if (vecTempVertex.z < fMinMovedColZ)
                {
                    fMinMovedColZ = vecTempVertex.z;
                }

                DecompressTranslationVector(
                    vecTempVertex,
                    pColDataDefault->m_pTriCompressedVectorArray[pColDataDefault->m_pTriangleArray[i].m_nIndex2]);
                vecTempVertex = matRot * (vecTempVertex - vecPivot) + vecPivot;
                CompressTranslationVector(
                    pColData->m_pTriCompressedVectorArray[pColData->m_pTriangleArray[i].m_nIndex2], vecTempVertex);
                if (vecTempVertex.z > fMaxMovedColZ)
                {
                    fMaxMovedColZ = vecTempVertex.z;
                }
                else if (vecTempVertex.z < fMinMovedColZ)
                {
                    fMinMovedColZ = vecTempVertex.z;
                }

                DecompressTranslationVector(
                    vecTempVertex,
                    pColDataDefault->m_pTriCompressedVectorArray[pColDataDefault->m_pTriangleArray[i].m_nIndex3]);
                vecTempVertex = matRot * (vecTempVertex - vecPivot) + vecPivot;
                CompressTranslationVector(
                    pColData->m_pTriCompressedVectorArray[pColData->m_pTriangleArray[i].m_nIndex3], vecTempVertex);
                if (vecTempVertex.z > fMaxMovedColZ)
                {
                    fMaxMovedColZ = vecTempVertex.z;
                }
                else if (vecTempVertex.z < fMinMovedColZ)
                {
                    fMinMovedColZ = vecTempVertex.z;
                }
            }
        }

        if (pColData->m_pTrianglePlaneArray)
        {
            for (i = 0; i < pColData->m_nNoOfTriangles; i++)
            {
                pColData->m_pTrianglePlaneArray[i].Set(pColData->m_pTriCompressedVectorArray,
                                                       pColData->m_pTriangleArray[i]);
            }
        }

        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_data.m_nSurfaceType == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            {
                pColData->m_pSphereArray[i].m_vecCentre =
                    matRot * (pColDataDefault->m_pSphereArray[i].m_vecCentre - vecPivot) + vecPivot;
                if (pColData->m_pSphereArray[i].m_vecCentre.z + pColData->m_pSphereArray[i].m_fRadius > fMaxMovedColZ)
                {
                    fMaxMovedColZ = pColData->m_pSphereArray[i].m_vecCentre.z + pColData->m_pSphereArray[i].m_fRadius;
                }
                else if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius <
                         fMinMovedColZ)
                {
                    fMinMovedColZ = pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius;
                }
            }
        }

        if (fMaxMovedColZ > colModelDefault.GetBoundBoxMax().z)
        {
            // only z is stored: x and y are stored back where they were read from
            colModel.SetBoundBoxMax(CVector(colModel.GetBoundBoxMax().x, colModel.GetBoundBoxMax().y, fMaxMovedColZ));
        }
        if (fMinMovedColZ < colModelDefault.GetBoundBoxMin().z)
        {
            colModel.SetBoundBoxMin(CVector(colModel.GetBoundBoxMin().x, colModel.GetBoundBoxMin().y, fMinMovedColZ));
        }
        bMovedStuff = true;
    }
    else
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
    }

    return bMovedStuff;
}

CVector CAutomobile::AddMovingCollisionSpeed(CVector &vecOffset)
{
    CVector vecResult(0.0f, 0.0f, 0.0f);
    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_DISABLED ||
        (VehicleCreatedBy == MISSION_VEHICLE && (m_nSuspensionHydraulics != 0 || m_nOldSuspensionHydraulics != 0)))
    {
        float fAngleMult = 0.0f;
        float fAngleSpeed = 0.0f;
        CVector vecPivot(0.0f, 0.0f, 0.0f);

        if (m_nSuspensionHydraulics - m_nOldSuspensionHydraulics > 100 ||
            m_nSuspensionHydraulics - m_nOldSuspensionHydraulics < -100)
        {
            return vecResult;
        }

        if (GetModelIndex() == MODEL_DUMPER && m_aCarNodes[CAR_MISC_C])
        {
            fAngleMult = CMonsterTruck::DUMPER_COL_ANGLEMULT;
            vecPivot = *RwMatrixGetPos(&m_aCarNodes[CAR_MISC_C]->modelling);
        }
        else if (GetModelIndex() == MODEL_PACKER)
        {
            fAngleMult = PACKER_COL_ANGLEMULT;
            vecPivot = PACKER_COL_PIVOT;
        }
        else if (GetModelIndex() == MODEL_DOZER && m_aCarNodes[CAR_MISC_A])
        {
            fAngleMult = DOZER_COL_ANGLEMULT;
            vecPivot = *RwMatrixGetPos(&m_aCarNodes[CAR_MISC_A]->modelling);
        }
        else if (GetModelIndex() == MODEL_ANDROM && m_aCarNodes[CAR_MISC_E])
        {
            fAngleMult = CPlane::ANDROM_COL_ANGLE_MULT;
            vecPivot = *RwMatrixGetPos(&m_aCarNodes[CAR_MISC_E]->modelling);
        }

        if (GetModelIndex() == MODEL_FORKLIFT)
        {
            static float TEST_FORKLIFT_VEL_MULT = 0.0012f;
            fAngleSpeed = (float)m_nSuspensionHydraulics - (float)m_nOldSuspensionHydraulics;
            fAngleSpeed *= TEST_FORKLIFT_VEL_MULT / CTimer::GetTimeStep();
            vecResult = fAngleSpeed * GetMatrix().GetUp();
        }
        else if (fAngleMult != 0.0f)
        {
            fAngleSpeed = (float)m_nSuspensionHydraulics - (float)m_nOldSuspensionHydraulics;
            fAngleSpeed *= fAngleMult / CTimer::GetTimeStep();

            vecResult.x = fAngleSpeed;
            vecResult = Multiply3x3(GetMatrix(), vecResult);
            vecResult = CrossProduct(vecResult, vecOffset - Multiply3x3(GetMatrix(), vecPivot));
        }
    }
    return vecResult;
}

float CAutomobile::GetMovingCollisionOffset()
{
    if (m_nSuspensionHydraulics != 0)
    {
        if (GetModelIndex() == MODEL_DUMPER && m_aCarNodes[CAR_MISC_C])
        {
            return CMonsterTruck::DUMPER_COL_ANGLEMULT * m_nSuspensionHydraulics;
        }
        else if (GetModelIndex() == MODEL_PACKER)
        {
            return PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics;
        }
        else if (GetModelIndex() == MODEL_DOZER && m_aCarNodes[CAR_MISC_A])
        {
            return DOZER_COL_ANGLEMULT * m_nSuspensionHydraulics;
        }
        else if (GetModelIndex() == MODEL_ANDROM && m_aCarNodes[CAR_MISC_E])
        {
            return CPlane::ANDROM_COL_ANGLE_MULT * m_nSuspensionHydraulics;
        }
        else if (GetModelIndex() == MODEL_FORKLIFT)
        {
            return FORKLIFT_MOVE_MULT * m_nSuspensionHydraulics;
        }
    }
    return 0.0f;
}

void CAutomobile::GetComponentWorldPosition(int32 component, CVector &posn)
{
    RwMatrix *pMatrix;
    if (m_aCarNodes[component])
    {
        pMatrix = RwFrameGetLTM(m_aCarNodes[component]);
        posn = *RwMatrixGetPos(pMatrix);
    }
}

bool CAutomobile::IsComponentPresent(int32 component) const
{
    return m_aCarNodes[component] != NULL;
}

void CAutomobile::OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
    CVector posn = matrix.GetTranslate();
    float orien[3] = {0.0f, 0.0f, 0.0f};
    // false, then set after the call: the DWARF gives bClosedAtStart DW_AT_const_value 0 (the true's dbg.value is
    // lost), and the IsClosed call is the condition at line 1594's start
    bool bClosedAtStart = false;

    if (Door[DoorID].IsClosed())
    {
        RwFrameForAllObjects(m_aCarNodes[index], CVehicleModelInfo::ClearAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTCULL);
        bClosedAtStart = true;
    }

    Door[DoorID].Open(timeRatio);

    if (bClosedAtStart == true)
    {
        if (Door[DoorID].RetDoorAngle() != Door[DoorID].RetAngleWhenClosed())
        {
            RwFrameForAllObjects(m_aCarNodes[index], CVehicleModelInfo::SetAtomicFlagCB,
                                 (void *)VEHICLE_ATOMIC_DONTCULL);

            if (bPlaySoundSample == true)
            {
                m_VehicleAudioEntity.AddAudioEvent(DoorID + AUDIO_EVENT_CAR_BONNET_OPEN, 0.0f);

                if (pPed)
                {
                    CEventSoundQuiet eventFootstepNoise(pPed, 60.0f, -1, CVector(0.0f, 0.0f, 0.0f));
                    GetEventGlobalGroup()->Add(eventFootstepNoise, false);
                }
            }
        }
    }
    else if (timeRatio == 0.0f)
    {
        if (Damage.GetDoorStatus(DoorID) == DT_DOOR_SWINGING_FREE)
        {
            Damage.SetDoorStatus(DoorID, DT_DOOR_INTACT);
        }
        else if (Damage.GetDoorStatus(DoorID) == DT_DOOR_BASHED_AND_SWINGING_FREE)
        {
            Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
        }

        if (bPlaySoundSample == true)
        {
            m_VehicleAudioEntity.AddAudioEvent(DoorID + AUDIO_EVENT_CAR_BONNET_CLOSE, 0.0f);

            if (FindPlayerVehicle(-1, false) == this)
            {
                CHaptics::PlayEffect(2, HAPTIC_EFFECT_CAR_DOOR_SLAM);
            }

            if (pPed)
            {
                CEventSoundQuiet eventFootstepNoise(pPed, 120.0f, -1, CVector(0.0f, 0.0f, 0.0f));
                GetEventGlobalGroup()->Add(eventFootstepNoise, false);
            }
        }
    }

    orien[Door[DoorID].m_nAxis] = Door[DoorID].RetDoorAngle();
    matrix.SetRotate(orien[0], orien[1], orien[2]);
    matrix.Translate(posn);
    matrix.UpdateRW();

    // The original lays HideAllComps and ShowAllComps out right after OpenDoor on armv7 and arm64 alike (functions are
    // emitted in order of first reference), so OpenDoor calls them; they're empty, so the calls leave no code. Where
    // in the body is undecidable: calls at the start or the end give the same code and line table on both builds
    HideAllComps();
    ShowAllComps();
}

float CAutomobile::GetDooorAngleOpenRatio(const eDoors DoorId) const
{
    return Door[DoorId].GetAngleOpenRatio();
}

bool CAutomobile::IsDoorReady(eDoors DoorID) const
{
    if (Door[DoorID].IsClosed() || IsDoorMissing(DoorID))
    {
        return true;
    }
    return false;
}

bool CAutomobile::IsDoorFullyOpen(eDoors DoorID) const
{
    if (Door[DoorID].IsFullyOpen() || IsDoorMissing(DoorID))
    {
        return true;
    }
    return false;
}

bool CAutomobile::IsDoorClosed(eDoors DoorID) const
{
    return Door[DoorID].IsClosed();
}

bool CAutomobile::IsDoorMissing(eDoors DoorID) const
{
    uint8 Status = Damage.GetDoorStatus(DoorID);
    if (Status == DT_DOOR_MISSING)
    {
        return true;
    }
    return false;
}

bool CAutomobile::IsOpenTopCar() const
{
    if (GetModelIndex() == MODEL_COMET && m_comp1 != 0 && m_comp2 != 0)
    {
        return true;
    }
    if (GetModelIndex() == MODEL_STALLION && m_comp1 != 0 && m_comp2 != 0)
    {
        return true;
    }
    return false;
}

void CAutomobile::dmgDrawCarCollidingParticles(const CVector &DamagePosition, float fImpulse, eWeaponType weaponType)
{
    if (GetIsOnScreen() == true)
    {
        int32 iImpulse = (int32)fImpulse;

        if (fImpulse > 45.0f)
        {
            CHaptics::PlayEffect(1, HAPTIC_EFFECT_CAR_HARD_HIT);
        }
        else
        {
            CHaptics::PlayEffect(2, HAPTIC_EFFECT_CAR_SOFT_HIT);
        }

        if (weaponType != WEAPONTYPE_UNARMED && weaponType != WEAPONTYPE_FLOWERS)
        {
            CVector sparkDir = m_vecMoveSpeed;
            float sparkSpeed = sparkDir.NormaliseAndMag();
            sparkSpeed *= -10.0f;
            CVector pos = DamagePosition;
            g_fx.AddSparks(pos, sparkDir, sparkSpeed, (iImpulse / 10 + 4) & 63, m_vecMoveSpeed, true, 0.3f, 1.0f);
        }

        FxPrtMult_c fxMults(0.4f, 0.4f, 0.4f, 0.6f, 0.4f, 1.0f, 0.1f);

        CVector vel(0.0f, 0.0f, 0.0f);

        CVector carToDamage = DamagePosition - GetPosition();
        CVector pos = GetPosition() + carToDamage * 0.7f;

        CVector moveVec = m_vecMoveSpeed * CTimer::GetTimeStep();
        float vehSpeed = moveVec.Magnitude();
        int32 numParticles = (int32)(vehSpeed * 4.0f);
        if (numParticles < 1)
        {
            numParticles = 1;
        }

        for (int32 i = 0; i < numParticles; i++)
        {
            CVector pos2 = pos;
            g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, 0);
        }

        if (m_vecMoveSpeed.MagnitudeSqr() > 0.25f * 0.25f)
        {
            RwRGBA col = CVehicleModelInfo::GetVehicleColour(m_colour1);
            col.red = m_lightingFromCollision * col.red;
            col.green = m_lightingFromCollision * col.green;
            col.blue = m_lightingFromCollision * col.blue;
            g_fx.AddDebris(pos, col, 0.06f, iImpulse / 100 + 1);
        }
    }
}

void CAutomobile::ProcessCarOnFireAndExplode(bool8 forceExplode)
{
    uint8 EngineDamage = Damage.GetEngineStatus();

    // ... 2482-2524

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && GetStatus() != STATUS_WRECKED && !m_nVehicleFlags.bIsDrowning)
    {
        int32 triggerFire = 0;  // 1: start the small "fire_car" effect, 2: the bigger "fire_large"

        if (m_fxSysEngFire == NULL && GetVehicleType() != VEHICLE_TYPE_PLANE && GetVehicleType() != VEHICLE_TYPE_HELI)
            triggerFire = 1;

        if (GetVehicleType() == VEHICLE_TYPE_HELI || GetVehicleType() == VEHICLE_TYPE_PLANE)
        {
            // 1: blown on the ground (it burns out at full speed), 2: in the air (five times slower)
            if (m_statusWhenEngineBlown == 0)
            {
                if (IsInAir())
                    m_statusWhenEngineBlown = 2;
                else
                    m_statusWhenEngineBlown = 1;
            }

            if (forceExplode)
            {
                BlowUpCar(pEntityThatSetUsOnFire, false);
            }
            else
            {
                bool8 isRC = false;
                if (GetModelIndex() == MODEL_RCBANDIT || GetModelIndex() == MODEL_RCBARON ||
                    GetModelIndex() == MODEL_RCRAIDER || GetModelIndex() == MODEL_RCTIGER ||
                    GetModelIndex() == MODEL_RCGOBLIN)
                    isRC = true;

                if (m_statusWhenEngineBlown == 1 || isRC)
                {
                    m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
                }
                else
                {
                    m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds() * 0.2f;
                }

                if (m_BlowUpTimer > 5000.0f)
                {
                    BlowUpCar(pEntityThatSetUsOnFire, false);
                }
                else
                {
                    FxPrtMult_c fxMults(0.0f, 0.0f, 0.0f, 0.4f, 1.0f, 1.0f, 0.3f);

                    if (isRC)
                    {
                        if (GetStatus() == STATUS_PLAYER_REMOTE)
                        {
                            fxMults.m_alpha = 0.5f;
                            fxMults.m_size = 0.1f;
                            fxMults.m_life = 0.1f;
                        }
                        else
                        {
                            fxMults.m_alpha = 0.15f;
                            fxMults.m_size = 0.3f;
                            fxMults.m_life = 0.3f;
                        }
                    }

                    if (EVERY_N_FRAMES(2))
                    {
                        CVector pos = GetPosition();
                        CVector vel;

                        if (isRC)
                        {
                            vel.x = CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                            vel.y = CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                            vel.z = CGeneral::GetRandomNumberInRange(0.0f, 0.4f);
                            pos.x += CGeneral::GetRandomNumberInRange(-0.7f, 0.7f);
                            pos.y += CGeneral::GetRandomNumberInRange(-0.7f, 0.7f);
                        }
                        else
                        {
                            vel.x = CGeneral::GetRandomNumberInRange(-1.5f, 1.5f);
                            vel.y = CGeneral::GetRandomNumberInRange(-1.5f, 1.5f);
                            vel.z = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                            pos.x += CGeneral::GetRandomNumberInRange(-2.0f, 2.0f);
                            pos.y += CGeneral::GetRandomNumberInRange(-2.0f, 2.0f);
                        }

                        g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
                    }
                }

                if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE)
                {
                    if (m_fxSysEngFire == NULL && m_BlowUpTimer > 2500.0f)
                        triggerFire = 2;
                }
                else if (GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != MODEL_RCBARON &&
                         GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN &&
                         GetModelIndex() != MODEL_RCTIGER)
                {
                    if (CGeneral::GetRandomNumberInRange(0, 250) < 3)
                    {
                        CExplosion::AddExplosion(this, pEntityThatSetUsOnFire, EXP_TYPE_ROCKET, GetPosition(), 0, true,
                                                 -1.0f, false);
                    }
                }
            }
        }
        else
        {
            m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
            if (m_BlowUpTimer > 5000.0f)
                BlowUpCar(pEntityThatSetUsOnFire, false);
        }

        if (triggerFire)
        {
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
            CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);
            RwMatrix *pParentMat = GetRwMatrix();

            if (pParentMat)
            {
                if (triggerFire == 1)
                    m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_car", &engineOffset, pParentMat, false);
                else if (triggerFire == 2)
                    m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_large", &engineOffset, pParentMat, false);
            }

            if (m_fxSysEngFire)
            {
                m_fxSysEngFire->Play();
                CEventVehicleOnFire event(this);
                GetEventGlobalGroup()->Add(event, false);
            }
        }

        if (m_fxSysEngFire)
        {
            RwV3d velAdd = GetMoveSpeed() * 50.0f;
            m_fxSysEngFire->SetVelAdd(&velAdd);
        }
    }
    else
    {
        m_BlowUpTimer = 0.0f;

        if (m_fxSysEngFire)
        {
            m_fxSysEngFire->Kill();
            m_fxSysEngFire = NULL;
        }
    }

    if (EngineDamage > ENGINE_STATUS_ON_FIRE && m_nHealth > VEHICLE_HEALTH_ON_FIRE)
    {
        m_nHealth -= 2.0f;
    }

    ProcessDelayedExplosion();
}

float FRONT_DAMAGE_MAG_MIN_BONNET = 0.3f;
float FRONT_DAMAGE_MAG_MIN_WSCREEN = 0.2f;
float FRONT_DAMAGE_MAG_MIN_WING = 0.35f;

// fPanelDamageMultiplier's DWARF location says 1.0f until after the switch and 4.0f after it, though every
// ApplyDamage call multiplies by 4.0f (unconfirmed how the source assigns it)
void CAutomobile::VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                                CVector *pVecDamageNormal, eWeaponType weaponType)
{
    float fPanelDamageMultiplier = 4.0f;
    bool bDamageDone = false;
    float fAffectHealthMult = 1.0f;
    float fDamageThreshhold = 25.0f;

    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (fImpulse != 0.0f)
    {
        bool8 bIgnore = false;
        if (!CanVehicleBeDamaged(pDamageEntity, weaponType, &bIgnore))
            return;

        fAffectHealthMult = 0.333f;
    }
    else
    {
        fImpulse = GetDamageImpulseMagnitude();
        nPieceType = GetDamagedPieceType();

        fDamageThreshhold = m_fMass / 1500.0f * 25.0f;

        pDamageEntity = GetDamageEntity();

        pVecDamagePos = &m_vecDamagePos;
        pVecDamageNormal = &m_vecDamageNormal;

        if (GetMatrix().GetUp().z < 0.0f && this != FindPlayerVehicle(-1, false))
        {
            if (m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown || GetStatus() == STATUS_PLAYER_REMOTE ||
                m_nPhysicalFlags.bIsInWater)
                return;

            if (GetStatus() != STATUS_WRECKED)
                m_nHealth = MAX(m_nHealth - 4.0f * CTimer::GetTimeStep(), 0.0f);
        }

        if (fImpulse == 0.0f)
            return;

        if (m_nPhysicalFlags.bNotDamagedByCollisions)
            return;

        if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            if (CBike::DamageKnockOffRider(this, GetDamageImpulseMagnitude(), GetDamagedPieceType(), GetDamageEntity(),
                                           *pVecDamagePos, *pVecDamageNormal))
                return;
        }

        static float VEH_DAMAGE_TEMPACT_DOTLIM = 0.4f;
        static float VEH_DAMAGE_TEMPACT_IMPLIM = 0.1f;
        float fDamageFwd = DotProduct(m_vecDamageNormal, GetMatrix().GetForward());

        if (GetStatus() == STATUS_PHYSICS && fDamageFwd < -VEH_DAMAGE_TEMPACT_DOTLIM &&
            VehicleCreatedBy != MISSION_VEHICLE && fImpulse / m_fMass > VEH_DAMAGE_TEMPACT_IMPLIM)
        {
            AutoPilot.TempAction = CAutoPilot::TEMPACT_HEADON_COLLISION;
            AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 4000;
        }

        if (CGame::currArea != AREA_MAIN_MAP && CMaths::Abs(fDamageFwd) > VEH_DAMAGE_TEMPACT_DOTLIM && pDamageEntity &&
            pDamageEntity->GetIsTypeVehicle())
            fImpulse *= 0.333f;

        if (pDamageEntity && pDamageEntity->GetIsTypePed() && ((CPed *)pDamageEntity)->GetIsStanding())
        {
            CPed *pHitPed = (CPed *)pDamageEntity;
            float fPedVelAlongCol =
                DotProduct(pHitPed->m_extractedVelocity.y * pHitPed->GetMatrix().GetForward(), m_vecDamageNormal);
            if (fPedVelAlongCol < 0.0f)
                fImpulse = MAX(fImpulse + fPedVelAlongCol * pHitPed->m_fMass, 0.0f);
        }
    }

    if (pDamageEntity && pDamageEntity->GetIsTypeBuilding() &&
        DotProduct(*pVecDamageNormal, GetMatrix().GetUp()) > 0.6f)
        return;

    if (GetStatus() != STATUS_PLAYER)
    {
        if (m_nPhysicalFlags.bOnlyDamagedByPlayer && pDamageEntity && pDamageEntity != FindPlayerPed(-1) &&
            pDamageEntity != FindPlayerVehicle(-1, false))
            return;
    }

    ReduceVehicleDamage(fImpulse);

    CVector DamagePosition;
    UInt32 LightDamage[4];

    if (pDamageEntity && (pDamageEntity == m_pTowingVehicle || pDamageEntity == m_pVehicleBeingTowed))
        return;

    if (fImpulse > fDamageThreshhold && GetStatus() != STATUS_WRECKED)
    {
        if (GetIsLawEnforcer() && FindPlayerVehicle(-1, false) && pDamageEntity == FindPlayerVehicle(-1, false) &&
            GetStatus() != STATUS_ABANDONED &&
            m_vecMoveSpeed.Magnitude() <= FindPlayerVehicle(-1, false)->m_vecMoveSpeed.Magnitude() &&
            FindPlayerVehicle(-1, false)->m_vecMoveSpeed.Magnitude() > 0.1f)
        {
            FindPlayerPed(-1)->SetWantedLevelNoDrop(WANTED_LEVEL1);
        }

        if (GetStatus() == STATUS_PLAYER && fImpulse > 50.0f)
        {
            uint8 nFreq = MIN(fImpulse * 0.4f * 2000.0f / m_fMass + 100.0f, 250.0f);
            uint16 nLength = 40000 / nFreq;

            CPad::GetPad(0)->StartShake(nLength, nFreq, 2000);
        }

        if (pDamageEntity)
        {
            if (pDamageEntity->GetIsTypeVehicle())
            {
                LastDamagedWeaponType = WEAPONTYPE_RAMMEDBYCAR;
                pLastDamageEntity = pDamageEntity;

                REGREF(pLastDamageEntity, &pLastDamageEntity);
            }
        }

        for (int32 iLight = 0; iLight < 4; iLight++)
        {
            LightDamage[iLight] = Damage.GetLightStatus((eLights)iLight);
        }

        if (GetStatus() == STATUS_PLAYER)
        {
            CWorld::Players[CWorld::PlayerInFocus].vehicle_time_counter = CTimer::GetTimeInMilliseconds();
        }

        float speedSqr = m_vecMoveSpeed.MagnitudeSqr();

        if (speedSqr > 0.0004f)
        {
            dmgDrawCarCollidingParticles(*pVecDamagePos, fAffectHealthMult * fImpulse, weaponType);
        }

        if (GetMatrix().GetUp().z > 0.0f || speedSqr > 0.3f)
        {
            // the front bumper's hit spreads to what's behind it, one bit each: 1 the bonnet, 2 the windscreen, 4 the
            // left wing, 8 the right wing (none set: only the piece hit takes damage)
            uint32 nDamageChoices = 0;
            float fSideForce = 0.0f;
            float fSideOffset = 0.0f;

            switch (nPieceType)
            {
            case COLPOINT_PIECETYPE_FRONTBUMPER:
                Damage.ApplyDamage(this, CT_PANEL_FRONT_BUMPER, fImpulse * fPanelDamageMultiplier,
                                   pHandling->fCollisionDamageMultiplier);

                fSideForce = DotProduct(*pVecDamageNormal, GetMatrix().GetRight());
                fSideOffset = DotProduct(*pVecDamagePos - GetPosition(), GetMatrix().GetRight()) /
                              GetColModel().GetBoundBox().m_vecMax.x;

                if (fSideOffset > 0.7f ||
                    (fSideForce < -0.5f && fSideOffset > 0.5f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass))
                    nDamageChoices = 8;
                else if (fSideOffset < -0.7f ||
                         (fSideForce > 0.5f && fSideOffset < -0.5f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass))
                    nDamageChoices = 4;

                if (Damage.GetPanelStatus(FRONT_BUMPER) != DT_PANEL_INTACT &&
                    (fImpulse > FRONT_DAMAGE_MAG_MIN_BONNET * m_fMass ||
                     (weaponType < WEAPONTYPE_LAST_WEAPONTYPE && 0 == (CGeneral::GetRandomNumber() & 3))))
                    nDamageChoices |= 1;
                if (Damage.GetPanelStatus(FRONT_BUMPER) >= DT_PANEL_BASHED2 &&
                    fImpulse > FRONT_DAMAGE_MAG_MIN_WSCREEN * m_fMass)
                    nDamageChoices |= 2;

                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_BONNET:
                if (nDamageChoices == 0 || (nDamageChoices & 1))
                {
                    Damage.ApplyDamage(this, CT_DOOR_BONNET, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_FRONTLEFTWING:
                if (nDamageChoices == 0 || (nDamageChoices & 4))
                {
                    Damage.ApplyDamage(this, CT_PANEL_FRONT_LEFT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_FRONTRIGHTWING:
                if (nDamageChoices == 0 || (nDamageChoices & 8))
                {
                    Damage.ApplyDamage(this, CT_PANEL_FRONT_RIGHT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_WINDSCREEN:
                if (nDamageChoices == 0 || (nDamageChoices & 2))
                {
                    Damage.ApplyDamage(this, CT_PANEL_WINDSCREEN, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                break;

            case COLPOINT_PIECETYPE_REARBUMPER:
                Damage.ApplyDamage(this, CT_PANEL_REAR_BUMPER, fImpulse * fPanelDamageMultiplier,
                                   pHandling->fCollisionDamageMultiplier);

                // fSideForce is unused here, but the DWARF has this DotProduct inlined at line 3002 (as in the front bumper
                // case), and its loads of the right vector set the fSideOffset DotProduct's operand order
                fSideForce = DotProduct(*pVecDamageNormal, GetMatrix().GetRight());
                fSideOffset = DotProduct(*pVecDamagePos - GetPosition(), GetMatrix().GetRight()) /
                              GetColModel().GetBoundBox().m_vecMax.x;

                // the rear bumper's spread: 0x10 the boot, 0x20 the rear left door, 0x40 the rear right door (vans)
                if (m_nVehicleFlags.bIsVan && fSideOffset > 0.1f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass)
                    nDamageChoices = 0x40;
                else if (m_nVehicleFlags.bIsVan && fSideOffset < -0.1f &&
                         fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass)
                    nDamageChoices = 0x20;

                if (Damage.GetPanelStatus(REAR_BUMPER) < DT_PANEL_BASHED2)
                    nDamageChoices |= 0x10;

                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_TRUNK:
                if (nDamageChoices == 0 || (nDamageChoices & 0x10))
                {
                    Damage.ApplyDamage(this, CT_DOOR_BOOT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_REARLEFTDOOR:
                if (nDamageChoices == 0 || (nDamageChoices & 0x20))
                {
                    Damage.ApplyDamage(this, CT_DOOR_REAR_LEFT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_REARRIGHTDOOR:
                if (nDamageChoices == 0 || (nDamageChoices & 0x40))
                {
                    Damage.ApplyDamage(this, CT_DOOR_REAR_RIGHT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                break;

            case COLPOINT_PIECETYPE_FRONTLEFTDOOR:
                Damage.ApplyDamage(this, CT_DOOR_FRONT_LEFT, fImpulse * fPanelDamageMultiplier,
                                   pHandling->fCollisionDamageMultiplier);
                break;

            case COLPOINT_PIECETYPE_FRONTRIGHTDOOR:
                Damage.ApplyDamage(this, CT_DOOR_FRONT_RIGHT, fImpulse * fPanelDamageMultiplier,
                                   pHandling->fCollisionDamageMultiplier);
                break;
            }
        }

        fImpulse -= fDamageThreshhold;
        fImpulse *= pHandling->fCollisionDamageMultiplier;
        fImpulse *= 0.6f;

        fImpulse = fAffectHealthMult * fImpulse;

        if (m_nModelIndex == MODEL_SECURICA)
        {
            if (GetDamageEntity() && GetDamageEntity()->GetStatus() == STATUS_PLAYER)
                fImpulse *= 7.0f;
        }
        else if (m_nModelIndex == MODEL_RCRAIDER || m_nModelIndex == MODEL_RCGOBLIN ||
                 m_nModelIndex == MODEL_RCTIGER)  // rcraider, rcgoblin, rctiger
        {
            fImpulse *= 30.0f;
        }

        if (GetDamageEntity() && GetDamageEntity()->m_nModelIndex == MODEL_RHINO)
            fImpulse *= 15.0f;

        if (fImpulse > 0.0f)
        {
            if (GetDamageEntity() && GetDamageEntity()->GetIsTypeVehicle() &&
                ((CVehicle *)GetDamageEntity())->pDriver && pDriver && fImpulse > 5.0f)
            {
                CVehicle *pVehicle = this;
                CVehicle *pOtherVehicle = (CVehicle *)GetDamageEntity();
                CVector v;
                v.FromSubtract(pOtherVehicle->m_vecMoveSpeed, m_vecMoveSpeed);
                const CVector &n = m_vecDamageNormal;

                if (DotProduct(n, v) >= 0.0f)
                {
                    pVehicle = pOtherVehicle;
                    pOtherVehicle = this;
                }

                CEventVehicleDamageCollision event(pVehicle, pOtherVehicle, WEAPONTYPE_RAMMEDBYCAR);
                pVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);
                ReactToVehicleDamage(pVehicle->pDriver);
            }

            if (fImpulse > 5.0f)
            {
                CEntity *pEnt = GetDamageEntity();

                // The original tests this->pDriver alone first (3186: the merged branch at the condition's start,
                // col 9, pDriver's load at col 15) and pEnt in the inner if (or on the same line: the code and line
                // table are the same). SimplifyCFG folds the two tests into one `and` branch before the first
                // JumpThreading, so the edge to line 3215's block carries no known pEnt and its FindPlayerVehicle
                // call isn't copied; with "pEnt && pDriver" that edge is pEnt's own test, and the block's cost, 6,
                // is the threshold
                if (this->pDriver)
                {
                    if (pEnt && pEnt->GetIsTypeVehicle())
                    {
                        if (!(FindPlayerVehicle(-1, false) == this &&
                              ((CVehicle *)pEnt)->GetVehicleCreatedBy() == MISSION_VEHICLE))
                        {
                            if (((CVehicle *)pEnt)->pDriver)
                            {
                                switch (m_VehicleAudioEntity.GetVehicleTypeForAudio())
                                {
                                case AE_VEHICLE_AUDIO_TYPE_CAR:
                                    pDriver->Say(CONTEXT_GLOBAL_CRASH_CAR, 0, 0.66f, false, false, false);
                                    break;
                                case AE_VEHICLE_AUDIO_TYPE_BIKE:
                                    pDriver->Say(CONTEXT_GLOBAL_CRASH_BIKE, 0, 0.66f, false, false, false);
                                    break;
                                default:
                                    pDriver->Say(CONTEXT_GLOBAL_CRASH_GENERIC, 0, 0.66f, false, false, false);
                                    break;
                                }
                            }
                        }
                    }
                }

                if (this == FindPlayerVehicle(-1, false) && pEnt)
                {
                    CPed *pPassenger = PickRandomPassenger();
                    if (pPassenger)
                    {
                        if (pEnt->GetIsTypePed())
                            pPassenger->Say(CONTEXT_GLOBAL_CAR_HIT_PED, 0, 1.0f, false, false, false);
                        else
                            pPassenger->Say(CONTEXT_GLOBAL_CAR_CRASH, 0, 1.0f, false, false, false);
                    }
                }

                g_InterestingEvents.Add(CInterestingEvents::ECarCrash, this);
            }

            Int16 OldHealth;
            OldHealth = m_nHealth;  // separate statement: line 3242, m_nHealth at column 16

            if (this == FindPlayerVehicle(-1, false))
            {
                m_nHealth -= m_nVehicleFlags.bTakeLessDamage ? fImpulse / 6.0f : fImpulse / 2.0f;
            }
            else
            {
                if (!m_nVehicleFlags.bTakeLessDamage)
                {
                    if (GetDamageEntity() && GetDamageEntity() == FindPlayerVehicle(-1, false))
                        m_nHealth -= fImpulse / 1.5f;
                    else
                        m_nHealth -= fImpulse * 0.25f;
                }
                else
                {
                    m_nHealth -= fImpulse / 12.0f;
                }
            }

            if (CCheat::IsCheatActive(CCheat::VEHICLEOFDEATH_CHEAT) && GetDamageEntity() &&
                GetDamageEntity() == FindPlayerVehicle(-1, false))
            {
                BlowUpCar(GetDamageEntity(), false);
            }
            // the original loads m_nHealth before testing OldHealth (GVN load PRE, line 0), so it is the first operand; the
            // '&&' column says the first operand is 14 characters long
            else if (m_nHealth <= 0 && OldHealth > 0)
            {
                m_nHealth = 1.0f;

                if (GetDamageEntity() && GetDamageEntity()->m_nModelIndex == MODEL_RHINO &&
                    FindPlayerVehicle(-1, false) != this)
                    BlowUpCar(GetDamageEntity(), false);
            }
        }

        for (int32 iLight = 0; iLight < 4; iLight++)
        {
            if (LightDamage[iLight] != DT_LIGHT_SMASHED && Damage.GetLightStatus((eLights)iLight) == DT_LIGHT_SMASHED)
            {
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_LIGHT_SMASH, 0.0f);
                break;
            }
        }
    }

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE)
    {
        if (Damage.GetEngineStatus() < ENGINE_STATUS_ON_FIRE)
        {
            Damage.SetEngineStatus(ENGINE_STATUS_ON_FIRE);
            m_BlowUpTimer = 0.0f;

            pEntityThatSetUsOnFire = GetDamageEntity();
            if (pEntityThatSetUsOnFire)
                REGREF(pEntityThatSetUsOnFire, &pEntityThatSetUsOnFire);

            CPed *pPassenger = PickRandomPassenger();
            if (pPassenger)
                pPassenger->Say(CONTEXT_GLOBAL_CAR_FIRE, 1500, 1.0f, false, false, false);
        }
    }
    else if (m_nModelIndex == MODEL_BFINJECT)
    {
        if (m_nHealth < 400.0f)
            Damage.SetEngineStatus(200);
        else if (m_nHealth < 600.0f)
            Damage.SetEngineStatus(100);
    }
}

void CAutomobile::TellHeliToGoToCoors(float TargetX, float TargetY, float TargetZ, float MinHeightAboveTerrain,
                                      float LowestFlightHeight)
{
    AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLYTOCOORS;
    AutoPilot.TargetCoors.x = TargetX;
    AutoPilot.TargetCoors.y = TargetY;
    AutoPilot.TargetCoors.z = TargetZ;
    AutoPilot.CruiseSpeed = 100;
    ((CHeli *)this)->m_MinHeightAboveTerrain = MinHeightAboveTerrain;
    ((CHeli *)this)->m_LowestFlightHeight = LowestFlightHeight;
    SetStatus(STATUS_PHYSICS);

    if (ZRot == 0.0f)
    {
        ZRot = CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y) + PI;
        while (ZRot > TWOPI)
            ZRot -= TWOPI;
    }
}

void CAutomobile::SetHeliOrientation(float Orientation)
{
    HeliRequestedOrientation = Orientation;
}

void CAutomobile::ClearHeliOrientation()
{
    HeliRequestedOrientation = -1.0f;
}

void CAutomobile::TellPlaneToGoToCoors(float TargetX, float TargetY, float TargetZ, float MinHeightAboveTerrain,
                                       float LowestFlightHeight)
{
    AutoPilot.Mission = CAutoPilot::MISSION_PLANE_FLYTOCOORS;
    AutoPilot.TargetCoors.x = TargetX;
    AutoPilot.TargetCoors.y = TargetY;
    AutoPilot.TargetCoors.z = TargetZ;
    AutoPilot.CruiseSpeed = 0;
    ((CPlane *)this)->m_MinHeightAboveTerrain = MinHeightAboveTerrain;
    ((CPlane *)this)->m_LowestFlightHeight = MAX(LowestFlightHeight, TargetZ);
    SetStatus(STATUS_PHYSICS);

    if (ZRot == 0.0f)
    {
        ZRot = CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y);
    }

    m_nVehicleFlags.bEngineOn = true;
}

// The three tests are speculated into one block and the code tests them cheat, time step, speed whatever their order;
// only the literal pool (GOT entries in scheduling order) shows the time step test written last.
void CAutomobile::ProcessFlyingCarStuff()
{
    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE || GetStatus() == STATUS_PHYSICS)
    {
        if (CCheat::IsCheatActive(CCheat::FLYINGCARS_CHEAT) && GetMoveSpeed().Magnitude() > 0.0f &&
            CTimer::GetTimeStep() > 0.0f)
        {
            FlyingControl(FLIGHTMODEL_PLANE, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD,
                          FLYING_CONTROL_FROM_PAD);
        }
    }
}

void CAutomobile::HideAllComps()
{
}

void CAutomobile::ShowAllComps()
{
}

void CAutomobile::SetBumperDamage(ePanels PanelID, bool bDontSpawnStuff)
{
    uint8 Status = Damage.GetPanelStatus(PanelID);
    int32 index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);

    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    if (!((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
    {
        return;
    }

    switch (Status)
    {
    case DT_PANEL_BASHED2:
        if (pHandling->mFlags & MF_NO_PANEL_BOUNCING)
        {
            break;
        }
        // the original loops over 4 panels: BouncingPanels has 3, so the last reads ChassisDoor (original bug)
        for (int i = 0; i < 4; i++)
        {
            if (BouncingPanels[i].GetCompIndex() == -1)
            {
                BouncingPanels[i].SetPanel(index, 0, CGeneral::GetRandomNumberInRange(-0.2f, -0.5f));
                break;
            }
            if (BouncingPanels[i].GetCompIndex() == index)
            {
                break;
            }
        }
        break;
    case DT_PANEL_BASHED:
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        break;
    case DT_PANEL_MISSING:
        if (!bDontSpawnStuff)
            SpawnFlyingComponent(index, CG_BUMPER);
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
        break;
    }
}

void CAutomobile::SetPanelDamage(ePanels PanelID, bool bDontSpawnStuff)
{
    uint8 Status = Damage.GetPanelStatus(PanelID);

    int32 index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);

    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    if (!((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
    {
        return;
    }

    switch (Status)
    {
    case DT_PANEL_BASHED2:
        if (pHandling->mFlags & MF_NO_PANEL_BOUNCING)
        {
            break;
        }
        // the original loops over 4 panels: BouncingPanels has 3, so the last reads ChassisDoor (original bug)
        for (int i = 0; i < 4; i++)
        {
            if (BouncingPanels[i].GetCompIndex() == -1)
            {
                if (index != CAR_WING_RF && index != CAR_WING_LF && index != CAR_WINDSCREEN)
                {
                    BouncingPanels[i].SetPanel(index, 1, CGeneral::GetRandomNumberInRange(-0.2f, -0.5f));
                }
                break;
            }
            if (BouncingPanels[i].GetCompIndex() == index)
            {
                break;
            }
        }
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        break;
    case DT_PANEL_BASHED:
        if (PanelID == WINDSCREEN_PANEL)
        {
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_WINDSCREEN_SHATTER, 0.0f);
        }
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        break;
    case DT_PANEL_MISSING:
        if (!bDontSpawnStuff)
            SpawnFlyingComponent(index, CG_PANEL);
        else if (PanelID == WINDSCREEN_PANEL)
            CGlass::CarWindscreenShatters(this, false);
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
        break;
    }
}

void CAutomobile::SetDoorDamage(eDoors DoorID, bool bDontSpawnStuff)
{
    uint8 Status = Damage.GetDoorStatus(DoorID);

    int32 index = CDamageManager::GetCarNodeIndexFromDoor(DoorID);

    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    if (!CanDoorsBeDamaged() && Status > DT_DOOR_BASHED && DoorID != BONNET && DoorID != BOOT)
    {
        Door[DoorID].Open(0.0f);
        Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
        return;
    }

    if (DoorID == BOOT && (pHandling->mFlags & MF_NOSWING_BOOT))
    {
        switch (Status)
        {
        case DT_DOOR_SWINGING_FREE:
            Status = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index)
                         ? DT_DOOR_BASHED
                         : DT_DOOR_MISSING;
            break;
        case DT_DOOR_BASHED_AND_SWINGING_FREE:
            Status = DT_DOOR_MISSING;
            break;
        }

        Damage.SetDoorStatus(DoorID, Status);
    }

    switch (Status)
    {
    case DT_DOOR_BASHED:
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
        {
            SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        }

        if (Door[DoorID].m_fPrevAngle != 0.0f)
        {
            Door[DoorID].m_fAngle = 0.0f;
            Door[DoorID].m_fPrevAngle = 0.0f;
            Door[DoorID].m_fAngVel = 0.0f;

            CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
            CVector posn = matrix.GetTranslate();
            matrix.SetRotate(0.0f, 0.0f, 0.0f);
            matrix.Translate(posn);
            matrix.UpdateRW();

            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_CAR_BONNET_CLOSE + DoorID, 0.0f);
        }
        break;
    case DT_DOOR_MISSING:
        if (!bDontSpawnStuff)
        {
            if (DoorID == BONNET)
            {
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER,
                                                   SpawnFlyingComponent(index, CG_BONNET));
            }
            else if (DoorID == BOOT)
                SpawnFlyingComponent(index, CG_BOOT);
            else
                SpawnFlyingComponent(index, CG_DOOR);
        }
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
        break;
    case DT_DOOR_SWINGING_FREE:
    case DT_DOOR_BASHED_AND_SWINGING_FREE:
        RwFrameForAllObjects(m_aCarNodes[index], CVehicleModelInfo::SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTCULL);
        if (DoorID == BONNET)
            Door[DoorID].m_fAngVel = 0.2f;
        break;
    }
}

void CAutomobile::SetRandomDamage(bool bLotsOfDamage)
{
    // nonDamaged declared before door: the door loop's phis (and so its rotation) follow the declaration order; the
    // DWARF lists door first, as it does for two locals first set at the same address in reverse source order
    int32 i, numDamagedDoors, nonDamaged, numDamagedPanels, rand, door, index, panel;
    bool DamagedDoors[MAX_DOORS];
    bool DamagedPanels[MAX_PANELS];
    eDoors DoorID;
    ePanels PanelID;

    DamagedDoors[BONNET] = false;
    DamagedDoors[BOOT] = false;
    DamagedDoors[FRONT_LEFT_DOOR] = false;
    DamagedDoors[FRONT_RIGHT_DOOR] = false;
    DamagedDoors[REAR_LEFT_DOOR] = false;
    DamagedDoors[REAR_RIGHT_DOOR] = false;
    DamagedPanels[FRONT_LEFT_PANEL] = false;
    DamagedPanels[FRONT_RIGHT_PANEL] = false;
    DamagedPanels[REAR_LEFT_PANEL] = true;
    DamagedPanels[REAR_RIGHT_PANEL] = true;
    DamagedPanels[WINDSCREEN_PANEL] = true;
    DamagedPanels[FRONT_BUMPER] = false;
    DamagedPanels[REAR_BUMPER] = false;

    if (bLotsOfDamage == true)
    {
        numDamagedDoors = CGeneral::GetRandomNumberInRange(0, 6);
        if (numDamagedDoors == 0)
            numDamagedPanels = CGeneral::GetRandomNumberInRange(1, 4);
        else
            numDamagedPanels = CGeneral::GetRandomNumberInRange(0, 4);
    }
    else
    {
        numDamagedDoors = CGeneral::GetRandomNumberInRange(0, 1);
        if (numDamagedDoors == 0)
            numDamagedPanels = 1;
        else
            numDamagedPanels = CGeneral::GetRandomNumberInRange(0, 1);
    }

    for (i = 0; i < numDamagedDoors; i++)
    {
        rand = CGeneral::GetRandomNumberInRange(0, MAX_DOORS - i);

        if (i == 0)
        {
            door = rand;
        }
        else
        {
            nonDamaged = -1;
            door = -1;
            while (nonDamaged < rand && door < MAX_DOORS)
            {
                door++;
                if (!DamagedDoors[door])
                    nonDamaged++;
            }
        }

        DoorID = (eDoors)door;
        index = CDamageManager::GetCarNodeIndexFromDoor(DoorID);
        if (Damage.GetDoorStatus(DoorID) == DT_DOOR_INTACT &&
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
        {
            Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
            SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        }
        DamagedDoors[door] = true;
    }

    for (i = 0; i < numDamagedPanels; i++)
    {
        rand = CGeneral::GetRandomNumberInRange(0, 4 - i);

        nonDamaged = -1;
        panel = -1;
        while (nonDamaged < rand && panel < MAX_PANELS)
        {
            panel++;
            if (!DamagedPanels[panel])
                nonDamaged++;
        }

        PanelID = (ePanels)panel;
        index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);
        if (Damage.GetPanelStatus(PanelID) == DT_PANEL_INTACT &&
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
        {
            Damage.SetPanelStatus(PanelID, DT_PANEL_BASHED);
            SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        }
        DamagedPanels[panel] = true;
    }
}

void CAutomobile::SetTotalDamage(bool bRemoveStuff)
{
    int32 door, index, panel;
    eDoors DoorID;
    ePanels PanelID;

    for (door = 0; door < MAX_DOORS; door++)
    {
        DoorID = (eDoors)door;
        index = CDamageManager::GetCarNodeIndexFromDoor(DoorID);

        if (m_aCarNodes[index])
        {
            if (bRemoveStuff == true && CGeneral::GetRandomNumberInRange(0, 3) == 0)
            {
                Damage.SetDoorStatus(DoorID, DT_DOOR_MISSING);
                SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
            }
            else if (Damage.GetDoorStatus(DoorID) == DT_DOOR_INTACT &&
                     ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                         ->IsCompDamageModelAvailable(index))
            {
                Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
                SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
            }
        }
    }

    for (panel = 0; panel < MAX_PANELS; panel++)
    {
        if (panel >= REAR_LEFT_PANEL && panel <= REAR_RIGHT_PANEL)
            continue;

        PanelID = (ePanels)panel;
        index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);

        if (m_aCarNodes[index])
        {
            if (bRemoveStuff == true && CGeneral::GetRandomNumberInRange(0, 3) == 0)
            {
                Damage.SetPanelStatus(PanelID, DT_PANEL_MISSING);
                SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
            }
            else if (Damage.GetPanelStatus(PanelID) == DT_PANEL_INTACT &&
                     ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                         ->IsCompDamageModelAvailable(index))
            {
                Damage.SetPanelStatus(PanelID, DT_PANEL_BASHED);
                SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
            }
        }
    }
}

RpMaterial *DisableMatFx(RpMaterial *pMaterial, void *data)
{
    RpMatFXMaterialSetEffects(pMaterial, rpMATFXEFFECTNULL);
    return pMaterial;
}

static TweakFloat CAR_DEBRIS_TOWARDCAM_MULT = 5.0f;

CPhysical *CAutomobile::SpawnFlyingComponent(int32 index, uint32 type)
{
    if (CObject::nNoTempObjects >= 150)
        return NULL;

    if (m_aCarNodes[index] == NULL)
        return NULL;

    RpAtomic *pCurrentAtomic = NULL;
    RpAtomic **ppAtomicData = &pCurrentAtomic;

    RwFrameForAllObjects(m_aCarNodes[index], GetCurrentAtomicObjectCB, ppAtomicData);
    if (pCurrentAtomic == NULL)
        return NULL;

    CPools::GetObjectPool().SetCanDealWithNoMemory(true);
    CObject *pComponent = new CObject();
    CPools::GetObjectPool().SetCanDealWithNoMemory(false);

    if (pComponent == NULL)
        return NULL;

    RwMatrix *pMatrix = RwFrameGetLTM(m_aCarNodes[index]);

    if (index == CAR_WINDSCREEN)
    {
        pComponent->SetModelIndexNoCreate(377);
    }
    else
    {
        switch (type)
        {
        case CG_WHEEL:
            pComponent->SetModelIndexNoCreate(379);
            break;
        case CG_BONNET:
            pComponent->SetModelIndexNoCreate(377);
            pComponent->SetCentreOfMass(0.0f, 0.4f, 0.0f);
            break;
        case CG_BOOT:
            pComponent->SetModelIndexNoCreate(378);
            pComponent->SetCentreOfMass(0.0f, -0.3f, 0.0f);
            break;
        case CG_DOOR:
            pComponent->SetModelIndexNoCreate(374);
            pComponent->SetCentreOfMass(0.0f, -0.5f, 0.0f);
            pComponent->m_nFlags.bDrawLast = true;
            break;
        case CG_BUMPER:
            pComponent->SetModelIndexNoCreate(375);
            {
                CMatrix matBumperTemp(pMatrix, false);
                float fSidePos = DotProduct(matBumperTemp.GetTranslate() - GetPosition(), GetMatrix().GetRight());
                pComponent->SetCentreOfMass(-fSidePos, 0.0f, 0.0f);
            }
            break;
        default:
            pComponent->SetModelIndexNoCreate(376);
            break;
        }
    }

    pComponent->RefModelInfo(m_nModelIndex);

    RwFrame *pFrame = RwFrameCreate();

    pCurrentAtomic = RpAtomicClone(pCurrentAtomic);
    *RwFrameGetMatrix(pFrame) = *pMatrix;
    RpAtomicSetFrame(pCurrentAtomic, pFrame);

    CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);

    pComponent->AttachToRwObject((RwObject *)pCurrentAtomic, true);

    pComponent->m_nFlags.bDontStream = true;
    pComponent->SetMass(10.0f);
    pComponent->SetTurnMass(25.0f);
    pComponent->SetAirResistance(0.97f);
    pComponent->SetElasticity(0.1f);
    pComponent->SetBuoyancyConstant(0.008f * 10.0f / 0.75f);

    pComponent->ObjectCreatedBy = TEMP_OBJECT;
    pComponent->SetIsStatic(false);
    pComponent->m_nObjectFlags.bIsPickUp = false;
    pComponent->m_nObjectFlags.bParentIsACar = true;
    pComponent->m_colour1 = m_colour1;
    pComponent->m_colour2 = m_colour2;

    pComponent->SetRemapTexture(m_pRemapTexture, m_remapTxdName);

    CObject::nNoTempObjects++;
    if (CObject::nNoTempObjects > 20)
        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 4000.0f;
    else if (CObject::nNoTempObjects > 10)
        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 10000.0f;
    else
        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 20000;

    pComponent->m_vecMoveSpeed = m_vecMoveSpeed;
    if (pComponent->m_vecMoveSpeed.z > 0.0f)
        pComponent->m_vecMoveSpeed.z *= 1.5f;
    else if (GetMatrix().GetUp().z > 0.0f && (index == CAR_WINDSCREEN || type == CG_BONNET || type == CG_BOOT))
        pComponent->m_vecMoveSpeed.z = pComponent->m_vecMoveSpeed.z * -1.5f + 0.04f;
    else
        pComponent->m_vecMoveSpeed.z *= 0.25f;
    pComponent->m_vecMoveSpeed.x *= 0.75f;
    pComponent->m_vecMoveSpeed.y *= 0.75f;

    pComponent->m_vecTurnSpeed = m_vecTurnSpeed * 2.0f;

    CVector vecTemp = pComponent->GetPosition() - GetPosition();
    vecTemp.Normalise();

    if (index == CAR_WINDSCREEN || type == CG_BONNET || type == CG_BOOT)
    {
        vecTemp += GetMatrix().GetUp();
        // zz rather than GetUp().z (both are CMatrix members in the DWARF): through another address, EarlyCSE doesn't
        // merge this load with the Translate's up.z, so Reassociate ranks that one after fTemp and puts fTemp first in
        // its product (vmul s0, s6, s0). arm64 agrees: GetUp().z swaps that product's operands there too (fmadd), zz
        // gives the original's (#811)
        if (GetMatrix().zz > 0.0f)
        {
            float fTemp = CMaths::Sqrt(m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y);
            pComponent->GetMatrix().Translate(fTemp * GetMatrix().GetUp());
        }
    }

    pComponent->ApplyMoveForce(vecTemp);

    if (type == CG_WHEEL)
    {
        // the order of the inlined setters' call lines (4037, 4039) around the store's line (4038)
        pComponent->SetTurnMass(5.0f);
        pComponent->m_vecTurnSpeed.x = 0.5f;
        pComponent->SetAirResistance(0.99f);
    }

    if (GetStatus() == STATUS_WRECKED && IsVisible() == true &&
        DotProduct(TheCamera.GetPosition() - GetPosition(), vecTemp) > -0.5f)
    {
        vecTemp = TheCamera.GetPosition() - GetPosition();
        vecTemp.Normalise();
        vecTemp.z += 0.3f;
        pComponent->ApplyMoveForce(CAR_DEBRIS_TOWARDCAM_MULT * vecTemp);
    }

    if (CCollision::ProcessColModels(pComponent->GetMatrix(), CModelInfo::GetColModel(pComponent->GetModelIndex()),
                                     GetMatrix(), GetColModel(), CWorld::m_aTempColPts, NULL, NULL, false) > 0)
    {
        pComponent->m_pNOCollisionVehicle = this;
    }

    if (m_nPhysicalFlags.bRenderScorched)
        pComponent->m_nPhysicalFlags.bRenderScorched = true;

    CWorld::Add(pComponent);

    return pComponent;
}

void CAutomobile::ReduceHornCounter()
{
    if (m_cHorn != 0)
    {
        m_cHorn--;
    }
}

float MOVE_UNDERWATER_CAR_COB = -0.3f;
float MOVE_UNDERWATER_BUBBLE_MOVESPDSQR = 0.02f;

void CAutomobile::ProcessBuoyancy()
{
    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;
    bool bMessingAboutInWater = false;

    const CRGBA dummyColor(0, 0, 0, 0);
    // The DWARF gives COLOR_SCALE 0.45f (114.75f is 0.45f * 255); where it's used is a guess
    const float COLOR_SCALE = 0.45f;
    uint8 Red = (CTimeCycle::GetAmbientRed_Obj() + CTimeCycle::GetDirectionalRed() * 0.5f) * (COLOR_SCALE * 255.0f);
    uint8 Green =
        (CTimeCycle::GetAmbientGreen_Obj() + CTimeCycle::GetDirectionalGreen() * 0.5f) * (COLOR_SCALE * 255.0f);
    uint8 Blue = (CTimeCycle::GetAmbientBlue_Obj() + CTimeCycle::GetDirectionalBlue() * 0.5f) * (COLOR_SCALE * 255.0f);

    uint8 Alpha = CGeneral::GetRandomNumberInRange(128, 160);
    const CRGBA rgbaSplashWaterColor(Red, Green, Blue, Alpha);

    if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
    {
        if (GetVehicleType() == VEHICLE_TYPE_PLANE && m_vecMoveSpeed.z < -1.0f)
        {
            BlowUpCar(this, false);
        }

        m_nPhysicalFlags.bForceFullWaterCheck = true;

        float fBuoyancyFraction =
            BuoyancyForce.z / (m_fMass * 0.008f * (CTimer::GetTimeStep() > 0.01f ? CTimer::GetTimeStep() : 0.01f));

        if (m_fBuoyancyConstant < m_fMass * 0.008f)
        {
            fBuoyancyFraction *= m_fMass * 0.008f * 1.05f / m_fBuoyancyConstant;
        }

        if (m_nPhysicalFlags.bExtraHeavy)
            fBuoyancyFraction *= 1.5f;

        float fPow = CMaths::Pow(CMaths::Max(0.5f, 1.0f - 0.05f * fBuoyancyFraction), CTimer::GetTimeStep());

        if (GetModelIndex() == MODEL_VORTEX && GetMatrix().GetUp().z > 0.3f && !m_nVehicleFlags.bIsDrowning)
        {
            // the vortex hovercraft keeps its speed on water
        }
        else
        {
            m_vecMoveSpeed *= fPow;
            m_vecTurnSpeed *= fPow;
        }

        bool bDoBigHeliSplash = false;
        // a heli's m_aWheelAngularVelocity[1] is its rotor speed (it flies above 0.15f, Heli.cpp)
        if ((pHandling->mFlags & MF_IS_HELI) && m_aWheelAngularVelocity[1] > 0.15f)
        {
            if (GetModelIndex() != MODEL_LEVIATHN && GetModelIndex() != MODEL_SEASPAR)
            {
                float fSuckDownMult = MAX(8.0f * fBuoyancyFraction, 1.0f);
                ApplyMoveForce(-2.0f * BuoyancyForce / fSuckDownMult);
                m_vecTurnSpeed *= fPow;

                if (fBuoyancyFraction > 0.9f)
                {
                    m_aWheelAngularVelocity[1] = 0.0f;
                    bDoBigHeliSplash = true;
                }
                else
                {
                    return;
                }
            }
            else if (fBuoyancyFraction > 3.0f)
            {
                m_aWheelAngularVelocity[1] = 0.0f;
                bDoBigHeliSplash = true;
            }
        }

        m_nPhysicalFlags.bForceFullWaterCheck = true;
        ApplyMoveForce(BuoyancyForce);
        ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);

        CVector vecOldMoveSpeed;  // unused: the DWARF has it here (line 4270), with no location

        // the line table's columns put the GetUp().z test (55) before the 0.6f one (65)
        if ((GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_LEVIATHN) && fBuoyancyFraction < 3.0f &&
            (GetMatrix().GetUp().z > -0.5f || fBuoyancyFraction < 0.6f))
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
        else if ((CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) || GetModelIndex() == MODEL_VORTEX) &&
                 GetStatus() == STATUS_PLAYER && GetMatrix().GetUp().z > 0.3f && !m_nVehicleFlags.bIsDrowning)
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
        else if (bDoBigHeliSplash || fBuoyancyFraction >= 1.0f ||
                 (fBuoyancyFraction > 0.6f &&
                  (m_aWheelRatios[0] == BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] == BILLS_EXTENSION_LIMIT ||
                   m_aWheelRatios[2] == BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] == BILLS_EXTENSION_LIMIT)))
        {
            m_nPhysicalFlags.bIsInWater = true;
            m_nVehicleFlags.bIsDrowning = true;
            if (m_vecMoveSpeed.z < -0.1f)
                m_vecMoveSpeed.z = -0.1f;

            if (m_fBuoyancyConstant > m_fMass * 0.008f * 100.0f / 125.0f)
                m_fBuoyancyConstant -= m_fMass * 0.001f * 0.008f;

            if (m_fBuoyancyConstant < m_fMass * 0.008f)
                m_nVehicleFlags.bEngineOn = false;

            if (pDriver)
            {
                pDriver->m_nPhysicalFlags.bForceFullWaterCheck = true;
                if (pDriver->IsPlayer() || !m_nAutomobileFlags.bWaterTight)
                {
                    if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE && m_aWheelRatios[0] == BILLS_EXTENSION_LIMIT &&
                        m_aWheelRatios[1] == BILLS_EXTENSION_LIMIT && m_aWheelRatios[2] == BILLS_EXTENSION_LIMIT &&
                        m_aWheelRatios[3] == BILLS_EXTENSION_LIMIT)
                    {
                        CVector vecNorm = -m_vecMoveSpeed;
                        vecNorm.Normalise();
                        CEventKnockOffBike event(this, m_vecMoveSpeed, vecNorm, m_fMass * m_vecMoveSpeed.Magnitude(),
                                                 0.0f, WEAPONTYPE_DROWNING, 0, 0, NULL, false, false);
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                        if (pDriver->IsPlayer() == true)
                            ((CPlayerPed *)pDriver)->HandlePlayerBreath(true, 1.0f);
                        m_nVehicleFlags.bEngineOn = false;
                    }
                    else if (pDriver->IsPlayer() == true)
                    {
                        ((CPlayerPed *)pDriver)->HandlePlayerBreath(true, 1.0f);
                    }
                    else
                    {
                        CPedDamageResponseCalculator damageResponseCalculator(
                            this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                        CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST,
                                           0, false, true);
                        if (event.AffectsPed(pDriver) == true)
                            damageResponseCalculator.ComputeDamageResponse(pDriver, event.GetDamageResponseData(),
                                                                           true);
                        else
                            event.GetDamageResponseData().SetDamageCalculated();
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                    }
                }
            }

            for (int32 i = 0; i < m_nMaxPassengers; i++)
            {
                if (pPassengers[i])
                {
                    pPassengers[i]->m_nPhysicalFlags.bForceFullWaterCheck = true;
                    if (pPassengers[i]->IsPlayer() || !m_nAutomobileFlags.bWaterTight)
                    {
                        if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE && m_aWheelRatios[0] == BILLS_EXTENSION_LIMIT &&
                            m_aWheelRatios[1] == BILLS_EXTENSION_LIMIT && m_aWheelRatios[2] == BILLS_EXTENSION_LIMIT &&
                            m_aWheelRatios[3] == BILLS_EXTENSION_LIMIT)
                        {
                            CVector vecNorm = -m_vecMoveSpeed;
                            vecNorm.Normalise();
                            CEventKnockOffBike event(this, m_vecMoveSpeed, vecNorm,
                                                     m_fMass * m_vecMoveSpeed.Magnitude(), 0.0f, WEAPONTYPE_DROWNING, 0,
                                                     0, NULL, false, false);
                            pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
                            if (pPassengers[i]->IsPlayer() == true)
                                ((CPlayerPed *)pPassengers[i])->HandlePlayerBreath(true, 1.0f);
                        }
                        else if (pPassengers[i]->IsPlayer() == true)
                        {
                            ((CPlayerPed *)pPassengers[i])->HandlePlayerBreath(true, 1.0f);
                        }
                        else
                        {
                            CPedDamageResponseCalculator damageResponseCalculator(
                                this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                            CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING,
                                               PED_SPHERE_CHEST, 0, false, true);
                            if (event.AffectsPed(pPassengers[i]) == true)
                                damageResponseCalculator.ComputeDamageResponse(pPassengers[i],
                                                                               event.GetDamageResponseData(), true);
                            else
                                event.GetDamageResponseData().SetDamageCalculated();
                            pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                }
            }
        }
        else
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
    }
    else
    {
        m_nPhysicalFlags.bIsInWater = false;
        m_nVehicleFlags.bIsDrowning = false;
        m_nPhysicalFlags.bForceFullWaterCheck = false;

        m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

        const CRGBA rgbaSplashWaterColor(155, 155, 185, 196);
        const CRGBA rgbaSplashWaterColor2(255, 255, 255, 255);
        CVector vecWheelSpeed;
        CVector vecWheelPos;
        float fTemp = 0.0f;
        float radius = 0.0f;

        for (int32 i = 0; i < 4; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT &&
                g_surfaceInfos.IsWater(m_aWheelColPoints[i].GetSurfaceTypeB()))
            {
                vecWheelPos = m_aWheelColPoints[i].GetPosition() + 0.3f * GetMatrix().GetUp() - GetPosition();
                vecWheelSpeed = GetSpeed(vecWheelPos);
                // the rest of the loop body (splash particles, using fTemp and radius) left no code
            }
        }
    }
}

static TweakFloat BURNOUT_STEER_MULT = -0.002f;
static TweakFloat GEARCHANGE_MULT = -0.008f;
static TweakUInt32 GEARCHANGE_INTERVAL = 1000;
static TweakFloat SAND_WHEEL_MOVERES_MULT = 0.005f;
static TweakFloat SAND_WHEEL_BOGDOWN_LIMIT = 0.3f;
bool bHeliControl;

// unconfirmed: the name and where the original defines it; ProcessControl's line table has the steering lock's load,
// its multiply by PI and its divide by 180 all at one column, as a macro's expansion gives (#2530)
#define DEGTORAD(x) ((x) * PI / 180.0f)
// name ours, not the original's (unconfirmed): GetCarRoll's line table has the multiply by 180 and the divide by PI at
// one column, as a macro's expansion gives (#2666); gamelogic.cpp defines the same
#define RADTODEG(x) ((x) * 180.0f / PI)

void CAutomobile::ProcessControl()
{
    bool8 forceExplode = false;
    static float fThrust;
    float fDriveForce = 0.0f;
    float fFriction = 0.0f;
    // nCarFlags (ProcessAI's nProcContFlags): 1 extra grip and drive force (the car cheats, AI cars chasing a wanted
    // player, the rc bandit), 2 more of both (a chaser far behind), 8 bogged down in soft ground (no bump shakes),
    // 0x10 the taxi boost
    uint32 nCarFlags = 0;

    if (m_nVehicleFlags.bUseCarCheats)
        nCarFlags |= 1;

    CColModel *pColModel = &GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    bool bSkipPhysics = false;

    m_nVehicleFlags.bWarnedPeds = false;
    nBrakesOn = 0;
    m_nAutomobileFlags.bIsBoggedDownInSand = false;
    m_nVehicleFlags.bRestingOnPhysical = false;

    m_VehicleAudioEntity.Service();

    // MI_TAXI, MI_CABBIE: the light goes off when any other car is upside down (as the original does)
    if (GetModelIndex() != MODEL_TAXI && GetModelIndex() != MODEL_CABBIE)
    {
        if (GetMatrix().GetUp().z < 0.0f)
            SetTaxiLight(false);
    }

    if (GetVehicleType() == VEHICLE_TYPE_HELI || GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        if (AutoPilot.Mission == CAutoPilot::MISSION_PLANE_CRASH_AND_BURN ||
            AutoPilot.Mission == CAutoPilot::MISSION_HELI_CRASH_AND_BURN ||
            (GetStatus() == STATUS_PLAYER && m_nHealth < VEHICLE_HEALTH_ON_FIRE &&
             m_statusWhenEngineBlown == 2 /* in the air */))
        {
            if (GetStatus() != STATUS_WRECKED)
            {
                if ((GetDamageImpulseMagnitude() > 0.0f && m_vecDamageNormal.z > 0.0f) || !IsInAir())
                {
                    if (m_vecMoveSpeed.z >= 0.0f || m_nPhysicalFlags.bIsInWater)
                        forceExplode = true;
                }
            }
        }
    }

    if (CCheat::IsCheatActive(CCheat::TAXINITRO_CHEAT) && GetStatus() == STATUS_PLAYER &&
        (GetModelIndex() == MODEL_CABBIE || GetModelIndex() == MODEL_TAXI))
    {
        nCarFlags |= 0x10;  // taxi boost: nitro, boost jump (horn) and no horn
    }

    if (CCheat::IsCheatActive(CCheat::NITRO_CHEAT) || (nCarFlags & 0x10))
    {
        hFlagsLocal |= HF_NOS_INSTALLED;
        m_nNitroBoosts = 101;
    }

    if (m_nVehicleFlags.bIsBus)
        ProcessAutoBusDoors();

    ProcessCarAlarm();

    UpdateClumpAlpha();

    UpdatePassengerList();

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
    {
        m_nVehicleFlags.bDriverLastFrame = false;
    }

    if (m_nNumPassengers && IsUpsideDown() && CanPedEnterCar())
    {
        // the original keeps only the calls: whatever was here compiled to nothing
    }

    if (ProcessAI(nCarFlags))
        return;

    if (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED)
    {
        bool bForceStatic = false;
        // arm64's columns: the flag's "==" eight columns before its "&&" ("==false &&"), the ratio's load two columns
        // after the line's "&& " ("!(") and its "==" at the constant. The "!(... == ...)" form branches to the join on
        // the oeq test, which places the bForceStatic = true block out of line as in the original (with "!=" the
        // floating-point branch heuristic makes it the likely successor). The ratio test's branch sits on a column
        // after "1.0f" (an "&&" whose right side left no code, unconfirmed)
        if (m_nVehicleFlags.bVehicleColProcessed == false && m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f &&
            m_vecMoveSpeed.z == 0.0f && !(m_aRatioHistory[3] == BILLS_EXTENSION_LIMIT))
            bForceStatic = true;

        float fMoveSpeedLimit, fTurnSpeedLimit, fDistanceLimit;
        if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        {
            if (GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() && GetDamageEntity()->GetIsTypeVehicle())
            {
                fMoveSpeedLimit = 0.003f;
                fTurnSpeedLimit = 0.003f;
                fDistanceLimit = 0.1f;
            }
            else
            {
                fMoveSpeedLimit = 0.009f;
                fTurnSpeedLimit = 0.003f;
                fDistanceLimit = 0.1f;
            }
        }
        else if (GetStatus() == STATUS_WRECKED)
        {
            fMoveSpeedLimit = 0.006f;
            fTurnSpeedLimit = 0.0015f;
            fDistanceLimit = 0.015f;
        }
        else
        {
            fMoveSpeedLimit = 0.003f;
            fTurnSpeedLimit = 0.003f * 0.3f;  // the original's constant is 0.003f * 0.3f folded (one ulp above 0.0009f)
            fDistanceLimit = 0.005f;
        }

        m_vecAverageMoveSpeed = (m_vecAverageMoveSpeed + m_vecMoveSpeed) / 2.0f;
        m_vecAverageTurnSpeed = (m_vecAverageTurnSpeed + m_vecTurnSpeed) / 2.0f;
        // the bracketed MagnitudeSqr calls give the multiplies the original's columns (#2569)
        if (((m_vecAverageMoveSpeed.MagnitudeSqr()) <= CMaths::Sqr(fMoveSpeedLimit * CTimer::GetTimeStep()) &&
             (m_vecAverageTurnSpeed.MagnitudeSqr()) <= CMaths::Sqr(fTurnSpeedLimit * CTimer::GetTimeStep()) &&
             GetDistanceTravelled() < fDistanceLimit &&
             !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() && GetDamageEntity()->GetIsTypePed()) &&
             !(m_nPhysicalFlags.bIsInWater && (GetPosition() - TheCamera.GetPosition()).MagnitudeSqr() < 2500.0f)) ||
            bForceStatic)
        {
            m_nNoOfStaticFrames++;
            if (m_nNoOfStaticFrames > 10 || bForceStatic)
            {
                if (!CCarCtrl::MapCouldMoveInThisArea(GetPosition().x, GetPosition().y))
                {
                    if (!bForceStatic || m_nNoOfStaticFrames > 10)
                        m_nNoOfStaticFrames = 10;

                    bSkipPhysics = true;
                    m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                }
            }
        }
        else
        {
            m_nNoOfStaticFrames = 0;
        }

        if ((pHandling->mFlags & MF_IS_HELI) && m_aWheelAngularVelocity[1] > 0.0f)
        {
            bSkipPhysics = false;
            m_nNoOfStaticFrames = 0;
        }
        else if ((GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_LEVIATHN) && nNoOfContactWheels == 0 &&
                 GetDamageImpulseMagnitude() <= 0.0f)
        {
            bSkipPhysics = false;
            m_nNoOfStaticFrames = 0;
        }
        else if ((GetModelIndex() == MODEL_VORTEX || CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT)) &&
                 ((m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT &&
                   m_aWheelColPoints[0].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                  (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT &&
                   m_aWheelColPoints[1].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                  (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT &&
                   m_aWheelColPoints[2].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                  (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT &&
                   m_aWheelColPoints[3].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW)))
        {
            bSkipPhysics = false;
            m_nNoOfStaticFrames = 0;
        }
    }

    for (int32 i = 0; i < 4; i++)
    {
        if (m_aGroundPhysicalPtrs[i])
        {
            m_nVehicleFlags.bRestingOnPhysical = true;
            if (!CWorld::bForceProcessControl && m_aGroundPhysicalPtrs[i]->GetIsInSafePosition())
            {
                SetWasPostponed(true);
                return;
            }
        }
    }

    if (m_nVehicleFlags.bRestingOnPhysical)
    {
        bSkipPhysics = false;
        m_nNoOfStaticFrames = 0;
    }

    VehicleDamage(0.0f, 0, NULL, NULL, NULL, WEAPONTYPE_RAMMEDBYCAR);

    if (GetStatus() == STATUS_PLAYER && (GetModelIndex() == MODEL_SWATVAN || GetModelIndex() == MODEL_FIRETRUK))
    {
        FireTruckControl(NULL);
    }
    else
    {
        switch (GetModelIndex())
        {
        case MODEL_RHINO:
        case MODEL_RCTIGER:
            TankControl();
            break;
        case MODEL_PACKER:
        case MODEL_DOZER:
        case MODEL_DUMPER:
        case MODEL_FORKLIFT:
        case MODEL_CEMENT:
        case MODEL_ANDROM:
            if (UpdateMovingCollision(-1.0f))
                bSkipPhysics = false;
            break;
        case MODEL_TOWTRUCK:
        case MODEL_TRACTOR:
            TowTruckControl();
            break;
        default:
            if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) || (GetStatus() == STATUS_PLAYER && (nCarFlags & 0x10)))
            {
                if (nCarFlags & 0x10)
                {
                    BoostJumpControl();

                    if (!(hFlagsLocal & HF_HYDRAULICS_INSTALLED))
                        hFlagsLocal |= HF_HYDRAULICS_INSTALLED;
                }

                HydraulicControl();
            }
            else if (CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT) && GetStatus() == STATUS_PLAYER &&
                     m_vecMoveSpeed.MagnitudeSqr() > 0.2f * 0.2f)
            {
                BoostJumpControl();
            }
            break;
        }
    }

    if (hFlagsLocal & HF_NOS_INSTALLED)
        NitrousControl(0);
    else
        StopNitroEffect();

    // BombOnBoard: 1 a timed bomb and 2 an ignition bomb, both unarmed (the bomb button arms them: 4 the timed bomb
    // ticking, 5 the ignition bomb, which goes off when a driver gets in, above); 3 is a remote bomb (World.cpp)
    if (FindPlayerVehicle(-1, false) == this)
    {
        switch (BombOnBoard)
        {
        case 1:
            if (CPad::GetPad(0)->UseBomb() == true)
            {
                BombOnBoard = 4;
                DelayedExplosion = 7000;
                pDelayedExplosionInflictor = FindPlayerPed(-1);
                CGarages::TriggerMessage("GA_12", -1, 3000, -1);
            }
            break;
        case 2:
            if (CPad::GetPad(0)->UseBomb() == true)
            {
                BombOnBoard = 5;
                CGarages::TriggerMessage("GA_12", -1, 3000, -1);
            }
            break;
        }
    }

    if (bSkipPhysics == true)
    {
        SkipPhysics();
        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;
        m_fTyreTemp = 1.0f;
    }
    else
    {
        if (!m_nVehicleFlags.bVehicleColProcessed)
            ProcessControlCollisionCheck(true);

        bool bPreviouslyInWater = m_nPhysicalFlags.bIsInWater;
        bool bHasHitWall = GetHasHitWall();
        bool bGrounded = false;
        if (GetDamageImpulseMagnitude() > 0.0f && m_vecDamageNormal.z > 0.1f)
            bGrounded = true;

        CPhysical::ProcessControl();

        if (GetModelIndex() == MODEL_SKIMMER)
        {
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
            int32 nHandlingIndex = pModelInfo->m_handlingId;
            ProcessBoatControl(mod_HandlingManager.GetBoatPointer(nHandlingIndex), GunOrientation, bHasHitWall,
                               bGrounded);
            if (m_nPhysicalFlags.bIsInWater)
                m_nPhysicalFlags.bForceFullWaterCheck = true;
            else
                m_nPhysicalFlags.bForceFullWaterCheck = false;
        }
        else
        {
            ProcessBuoyancy();
        }

        if (!bPreviouslyInWater && m_nPhysicalFlags.bIsInWater)
        {
            if (pDriver && pDriver->IsPlayer())
            {
                ((CPlayerPed *)pDriver)->ResetPlayerBreath();
            }
            else
            {
                for (int32 i = 0; i < m_nMaxPassengers; i++)
                {
                    if (pPassengers[i] && pPassengers[i]->IsPlayer() == true)
                        ((CPlayerPed *)pPassengers[i])->ResetPlayerBreath();
                }
            }
        }

        if (GetModelIndex() == MODEL_RCBARON)
            ProcessFlyingCarStuff();

        float ratio;
        if (!m_nAutomobileFlags.bIsMonsterTruck)
        {
            for (int32 i = 0; i < 4; i++)
            {
                ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                m_aWheelRatios[i] = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);
            }
        }

        CVector aWheelSpeeds[4];
        CVector aWheelOffsets[4];

        ProcessSuspension();

        for (int32 i = 0; i < 4; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            {
                bMoreSkidMarks[i] = false;
                aWheelSkidmarkType[i] = g_surfaceInfos.GetSkidmarkType(m_aWheelColPoints[i].GetSurfaceTypeB());
                if (aWheelSkidmarkType[i] == SKIDMARKTYPE_SANDY)
                    bMoreSkidMarks[i] = true;

                aWheelOffsets[i] = m_aWheelColPoints[i].m_vecPosition - GetPosition();
            }
            else if (pColData->m_useDisksNotLines)
            {
                aWheelOffsets[i] = pColData->GetDisk(i).m_vecCentre;
                aWheelOffsets[i].z -= pColData->GetDisk(i).m_fRadius;
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), aWheelOffsets[i]);
            }
            else
            {
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), pColData->GetLine(i).m_vecEnd);
            }
        }

        for (int32 i = 0; i < 4; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
            {
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
                m_aGroundPhysicalPtrs[i] = NULL;
            }
        }

        float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());

        // the line table's columns put the brake test before fSpeed; the compiler folds fSpeed > 0.15f into the brake
        // test's block and moves it first, as in the original
        if (m_nVehicleFlags.bAudioChangingGear && GetGasPedal() > 0.4f && GetBrakePedal() < 0.1f && fSpeed > 0.15f &&
            this == FindPlayerVehicle(-1, false) && TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_1STPERSON)
        {
            bool bOkToChange = false;
            if (GetStatus() == STATUS_PLAYER && !(pHandling->mFlags & MF_IS_BUS))
            {
                if (m_nBusDoorTimer)
                {
                    if (m_nBusDoorTimer > CTimer::GetTimeElapsedInMilliseconds())
                        m_nBusDoorTimer -= CTimer::GetTimeElapsedInMilliseconds();
                    else
                        m_nBusDoorTimer = 0;
                }
                else
                {
                    bOkToChange = true;
                    m_nBusDoorTimer = GEARCHANGE_INTERVAL;  // the bus door timer doubles as the gear change timer
                }
            }

            if ((m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
                 m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT) &&
                (m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
                 m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT))
            {
                ApplyTurnForce(GEARCHANGE_MULT * CMaths::Min(m_fTurnMass, 2500.0f) * GetMatrix().GetUp(),
                               -1.0f * GetMatrix().GetForward());
            }
        }

        fFriction = GetBrakePedal() * pHandling->fBrakeDeceleration * CTimer::GetTimeStep();

        nNoOfContactWheels = 0;
        m_nDriveWheelsOnGroundLastFrame = m_nDriveWheelsOnGround;
        m_nDriveWheelsOnGround = 0;

        for (int32 i = 0; i < 4; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                m_aWheelCounts[i] = 4.0f;
            else
                m_aWheelCounts[i] = MAX(m_aWheelCounts[i] - CTimer::GetTimeStep(), 0.0f);

            if (m_aWheelCounts[i] > 0.0f)
            {
                nNoOfContactWheels++;
                switch (pHandling->Transmission.m_nDriveType)
                {
                case '4':
                    m_nDriveWheelsOnGround++;
                    break;
                case 'F':
                    if (i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL)
                        m_nDriveWheelsOnGround++;
                    break;
                case 'R':
                    if (i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL)
                        m_nDriveWheelsOnGround++;
                    break;
                }
            }
        }

        uint8 nDriveForceCheat = 0;
        if ((hFlagsLocal & HF_NOS_INSTALLED) && m_fTyreTemp < 0.0f)
            nDriveForceCheat = 2;
        else if ((nCarFlags & 1) || CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
            nDriveForceCheat = 1;

        if (m_nVehicleFlags.bEngineOn && !(pHandling->mFlags & (MF_IS_HELI | MF_IS_PLANE)))
        {
            // Columns: the call at 5573:42 and the vdiv at 5574:16 (`/=`) with the mass at 19 fit these two
            // statements at three tabs. The static fThrust is only declared (the DWARF lists it, with no location):
            // storing the call's result in it keeps a store to its global in the early passes (until the first
            // GlobalOpt), which changes arm64's wheel loop registers (#2066).
            fDriveForce = pHandling->Transmission.CalculateDriveAcceleration(
                m_fGasPedal, m_nCurrentGear, m_fGearChangeCount, fSpeed, &m_fEngineRevs, &m_fEngineForce,
                m_nDriveWheelsOnGround, nDriveForceCheat);
            fDriveForce /= m_fMassMultiplier;
        }

        float fAdhesiveScalar;
        if (GetStatus() == STATUS_PHYSICS)
            fAdhesiveScalar = m_fExtraTractionMult * G_fGravity * pHandling->fTractionMultiplier;
        else
            fAdhesiveScalar = G_fGravity * pHandling->fTractionMultiplier;
        // G_fGravity (handlingMgr.h, 0x3B83126E: one ulp below 0.004f) and nNumWheels are in the original CU's DWARF,
        // which only lists the constants code uses; G_fGravity is the only use of its value here, the adhesion shared
        // out over the four wheels the likeliest of nNumWheels' (unconfirmed: any 4 compiles the same).
        // m_fMassMultiplier is the DWARF's name for the field at 0x98
        fAdhesiveScalar = fAdhesiveScalar / nNumWheels / m_fMassMultiplier;

        if (CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
            fAdhesiveScalar *= 4.0f;
        else if (GetModelIndex() == MODEL_VORTEX && ((CPlane *)this)->m_fThrottleControl == 0.0f)
            fAdhesiveScalar *= 4.0f;

        if (this != FindPlayerVehicle(-1, false))
        {
            if ((nCarFlags & 1) || CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
            {
                fAdhesiveScalar *= 1.2f;
                fDriveForce *= 1.4f;
                if ((nCarFlags & 2) || CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
                {
                    fAdhesiveScalar *= 1.3f;
                    fDriveForce *= 1.4f;
                }
            }
        }

        static float fDoSpeepSteerFrac;

        {
            float fSteerLimitNotSkid = 1.0f;
            if (fSpeed > 0.01f && (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f) &&
                GetStatus() == STATUS_PLAYER)
            {
                float fRightDotProd = DotProduct(m_vecMoveSpeed, GetMatrix().GetRight());

                CColPoint colTempPoint;
                colTempPoint.SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                colTempPoint.SetSurfaceTypeB(SURFACE_TYPE_TARMAC);
                float fAdhesiveLimit = fAdhesiveScalar * 16.0f * g_surfaceInfos.GetAdhesiveLimit(colTempPoint);

                fSteerLimitNotSkid = CMaths::Min(1.0f, fAdhesiveLimit / (fSpeed * fSpeed));
                fSteerLimitNotSkid = CMaths::ASin(fSteerLimitNotSkid) / DEGTORAD(pHandling->fSteeringLock);

                if ((m_fSteerAngle < 0.0f && fRightDotProd > 0.05f) ||
                    (m_fSteerAngle > 0.0f && fRightDotProd < -0.05f) || GetIsHandbrakeOn())
                    fSteerLimitNotSkid = 1.0f;

                fSteerLimitNotSkid = CMaths::Min(1.0f, fSteerLimitNotSkid);
            }
            m_fSteerAngle *= fSteerLimitNotSkid;
        }

        bool bDoRearWheelsFirst = hFlagsLocal & HF_PROCESS_REARWHEEL_1ST;
        float fUseSteerAngle;
        if (!bDoRearWheelsFirst)
        {
            if (hFlagsLocal & HF_STEER_REARWHEELS)
                fUseSteerAngle = -999.0f;
            else
                fUseSteerAngle = m_fSteerAngle;

            ProcessCarWheelPair(FRONT_LEFT_WHEEL, FRONT_RIGHT_WHEEL, fUseSteerAngle, aWheelSpeeds, aWheelOffsets,
                                fAdhesiveScalar, fDriveForce, fFriction, true);
        }

        if (hFlagsLocal & HF_STEER_REARWHEELS)
            fUseSteerAngle = -m_fSteerAngle;
        else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER)
            fUseSteerAngle = m_f2ndSteerAngle;
        else
            fUseSteerAngle = -999.0f;

        ProcessCarWheelPair(REAR_LEFT_WHEEL, REAR_RIGHT_WHEEL, fUseSteerAngle, aWheelSpeeds, aWheelOffsets,
                            fAdhesiveScalar, fDriveForce, fFriction, false);

        if (bDoRearWheelsFirst)
        {
            if (hFlagsLocal & HF_STEER_REARWHEELS)
                fUseSteerAngle = -999.0f;
            else
                fUseSteerAngle = m_fSteerAngle;

            ProcessCarWheelPair(FRONT_LEFT_WHEEL, FRONT_RIGHT_WHEEL, fUseSteerAngle, aWheelSpeeds, aWheelOffsets,
                                fAdhesiveScalar, fDriveForce, fFriction, true);
        }

        if (GetStatus() == STATUS_PLAYER)
        {
            ProcessSirenAndHorn(!(hFlagsLocal & HF_HYDRAULICS_INSTALLED) &&
                                !CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT) && !(nCarFlags & 0x10));
        }
        else if (!IsAlarmActivated())
        {
            ReduceHornCounter();
        }

        if (GetModelIndex() != MODEL_RCBARON)
            ProcessFlyingCarStuff();
    }

    ProcessCarOnFireAndExplode(forceExplode);

    if (m_nVehicleFlags.bSirenOrAlarm && (CTimer::m_FrameCounter & 7) == 5 && UsesSiren() &&
        GetModelIndex() != MODEL_MRWHOOP && FindPlayerVehicle(-1, false) == this)
    {
        CCarAI::MakeWayForCarWithSiren(this);
    }

    float fBumpShakePad = 0.0f;
    float fSurfaceShakePad = 0.0f;
    float fVelSqr = m_vecMoveSpeed.MagnitudeSqr();
    float fCountWheelSpin = 0.0f;
    for (int32 i = 0; i < 4; i++)
    {
        float fWheelRatioDiff = m_aRatioHistory[i] - m_aWheelRatios[i];
        // columns: the flags test comes before fVelSqr in the source (the compiler moves fVelSqr first)
        if (fWheelRatioDiff > 0.3f && !(nCarFlags & 8) && fVelSqr > 0.2f * 0.2f)
        {
            if (Damage.GetWheelStatus(i) == DT_WHEEL_BURST)
            {
                // the original keeps only the call: whatever was here compiled to nothing
            }

            if (fWheelRatioDiff > fBumpShakePad)
                fBumpShakePad = fWheelRatioDiff;
        }

        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && GetStatus() == STATUS_PLAYER)
        {
            float fShake = g_surfaceInfos.GetRoughness(m_aWheelColPoints[i].GetSurfaceTypeB()) * 0.1f;
            fSurfaceShakePad = CMaths::Max(fSurfaceShakePad, fShake);
        }

        if (m_aWheelCounts[i] <= 0.0f && (GetGasPedal() > 0.5f || GetGasPedal() < -0.5f) &&
            (((i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) &&
              mod_HandlingManager.IsFrontWheelDrive(pHandling->nVehicleID)) ||
             ((i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL) &&
              mod_HandlingManager.IsRearWheelDrive(pHandling->nVehicleID))))
            fCountWheelSpin += CVehicle::WHEELSPIN_INAIR_TARGET_RATE;
        else if (m_aWheelState[i] == WS_SPINNING)
            fCountWheelSpin += CVehicle::WHEELSPIN_TARGET_RATE;

        m_aRatioHistory[i] = m_aWheelRatios[i];
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
    }

    if (pHandling->Transmission.m_nDriveType == '4')
        fCountWheelSpin /= 4.0f;
    else
        fCountWheelSpin /= 2.0f;

    float fDampRate = 0.0f;  // the DWARF's location lists start fDampRate and fTempMoveSpeed at 0
    if (fCountWheelSpin < m_fWheelSpinForAudio)
        fDampRate = CMaths::Pow(CVehicle::WHEELSPIN_FALL_RATE, CTimer::GetTimeStep());
    else
        fDampRate = CMaths::Pow(CVehicle::WHEELSPIN_RISE_RATE, CTimer::GetTimeStep());
    m_fWheelSpinForAudio = m_fWheelSpinForAudio * fDampRate + fCountWheelSpin * (1.0f - fDampRate);

    if ((CTimer::GetTimeInMilliseconds() & 2047) > 800)
    {
        if (fSurfaceShakePad >= 0.29f)
            fBumpShakePad = 0.0f;
        fSurfaceShakePad = 0.0f;
    }

    float fTempMoveSpeed = 0.0f;
    if (!(nCarFlags & 8) && (fBumpShakePad > 0.0f || fSurfaceShakePad > 0.0f) && GetStatus() == STATUS_PLAYER &&
        m_vecMoveSpeed.MagnitudeSqr() > 0.1f * 0.1f)
    {
        fTempMoveSpeed = CMaths::Sqrt(m_vecMoveSpeed.MagnitudeSqr());
        if (fBumpShakePad > 0.0f)
        {
            uint8 nFreq = MIN(250.0f, 100.0f + fBumpShakePad * 200.0f * fTempMoveSpeed * 2000.0f / m_fMass);
            uint16 nLength = 20000.0f * CTimer::GetTimeStep() / nFreq;
            CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
        }
        else
        {
            uint8 nFreq = MIN(150.0f, 40.0f + fSurfaceShakePad * 200.0f * fTempMoveSpeed * 2000.0f / m_fMass);
            uint16 nLength = 5000.0f * CTimer::GetTimeStep() / nFreq;
            CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
        }
    }

    m_nVehicleFlags.bVehicleColProcessed = false;
    m_nVehicleFlags.bAudioChangingGear = false;

    if (!m_nVehicleFlags.bWarnedPeds)
        CCarCtrl::ScanForPedDanger(this);

    if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) && m_vecMoveSpeed.Magnitude() < 0.2f)
    {
        bool bDoDamping = false;
        if (GetStatus() == STATUS_PHYSICS && m_nSpecialColModel != -1 &&
            ((CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[0] > 0.5f &&
              CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[1] > 0.5f) ||
             (CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[2] > 0.5f &&
              CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[3] > 0.5f)))
        {
            bDoDamping = true;
        }
        else if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer() == true)
        {
            CPad *pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();
            if (CMaths::Abs(pPad->GetCarGunLeftRight(true, true)) > 50.0f &&
                CMaths::Abs(pPad->GetCarGunUpDown(true, NULL, 2500.0f, true)) < 50.0f)
                bDoDamping = true;
        }

        static float HYDRAULIC_Y_ROTATION_DAMPING = 0.985f;
        static float HYDRAULIC_Y_ROTATION_SPEED_DAMPING = 5.0f;
        if (bDoDamping)
        {
            float fYRotationResistance = CMaths::Pow(HYDRAULIC_Y_ROTATION_DAMPING, CTimer::GetTimeStep());
            float fYRotationSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetForward());
            float fYRotationDampForce =
                fYRotationResistance / (1.0f + HYDRAULIC_Y_ROTATION_SPEED_DAMPING * fYRotationSpeed * fYRotationSpeed);
            fYRotationDampForce = CMaths::Pow(fYRotationDampForce, CTimer::GetTimeStep());
            fYRotationDampForce = fYRotationSpeed * fYRotationDampForce - fYRotationSpeed;

            CVector vecTurnForce = -1.0f * GetMatrix().GetUp() * fYRotationDampForce * m_fTurnMass;
            CVector vecTurnOffset = GetMatrix().GetRight() + Multiply3x3(GetMatrix(), m_vecCOM);  // a DWARF local
            ApplyTurnForce(vecTurnForce, vecTurnOffset);
        }
    }

    if (m_pTowingVehicle)
    {
        if (GetStatus() == STATUS_TRAILER)
        {
            bool bApplyToTractor = false;
            if (m_pTowingVehicle->m_vecMoveSpeed.x != 0.0f || m_pTowingVehicle->m_vecMoveSpeed.y != 0.0f ||
                m_pTowingVehicle->m_vecMoveSpeed.z != 0.0f || m_vecMoveSpeed.MagnitudeSqr() > 0.1f * 0.1f)
            {
                bApplyToTractor = true;
                m_pTowingVehicle->UpdateTractorLink(false, false);
            }
            UpdateTrailerLink(false, false);

            if (m_pTowingVehicle && GetStatus() == STATUS_TRAILER)
            {
                if (bApplyToTractor == true)
                    m_pTowingVehicle->UpdateTractorLink(false, true);
                UpdateTrailerLink(false, true);
            }
        }
        else
        {
            BreakTowLink();
        }
    }
    else if (m_pVehicleBeingTowed)
    {
        if (m_pVehicleBeingTowed->GetStatus() != STATUS_TRAILER)
        {
            m_pVehicleBeingTowed->CleanUpOldReference((CEntity **)&m_pVehicleBeingTowed);
            m_pVehicleBeingTowed = NULL;
        }
        else if (m_pVehicleBeingTowed->m_pTowingVehicle == this)
        {
            RemoveFromMovingList();
            AddToMovingList();
        }
    }

    if (m_nPhysicalFlags.bInfiniteMass && m_nPhysicalFlags.bInfiniteMassFixed)
    {
        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);
    }
    else if (!bSkipPhysics && (GetGasPedal() == 0.0f || GetStatus() == STATUS_WRECKED) &&
             CMaths::Abs(m_vecMoveSpeed.x) < 0.005f && CMaths::Abs(m_vecMoveSpeed.y) < 0.005f &&
             CMaths::Abs(m_vecMoveSpeed.z) < 0.005f &&
             !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() == FindPlayerPed(-1)))
    {
        // "!(... && ... != 0.0f)": on arm64 the plane's throttle test branches away on "!=" (b.ne, then b), and the
        // branch frequencies move forceExplode's reload into the wheel count loop as in the original
        if (!(GetVehicleType() == VEHICLE_TYPE_PLANE && ((CPlane *)this)->m_fThrottleControl != 0.0f) &&
            !(GetVehicleType() == VEHICLE_TYPE_HELI && ((CHeli *)this)->m_fThrottleControl != 0.0f))
        {
            if (m_nSuspensionHydraulics == 0 || m_nSuspensionHydraulics == m_nOldSuspensionHydraulics)
            {
                if (!m_nPhysicalFlags.bIsInWater)
                {
                    // A moving tractor skips the rest, with an empty then-arm: line 6016's columns have the
                    // m_pTowingVehicle load at the condition's start (no "!"), its branch at the operator one space
                    // after the name, the x load one "(" after the next operator, and each component's branch 8
                    // columns after its load ("x!=0.0f ||"). Written as "!m_pTowingVehicle || (x == 0 && ...)" the
                    // z test is if-converted (other branch weights)
                    if (m_pTowingVehicle &&
                        (m_pTowingVehicle->m_vecMoveSpeed.x != 0.0f || m_pTowingVehicle->m_vecMoveSpeed.y != 0.0f ||
                         m_pTowingVehicle->m_vecMoveSpeed.z != 0.0f))
                    {
                    }
                    else
                    {
                        if (m_aRatioHistory[0] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT ||
                            m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[3] < BILLS_EXTENSION_LIMIT)
                        {
                            if ((GetModelIndex() == MODEL_VORTEX ||
                                 CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT)) &&
                                ((m_aRatioHistory[0] < BILLS_EXTENSION_LIMIT &&
                                  m_aWheelColPoints[0].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                                 (m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT &&
                                  m_aWheelColPoints[1].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                                 (m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT &&
                                  m_aWheelColPoints[2].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                                 (m_aRatioHistory[3] < BILLS_EXTENSION_LIMIT &&
                                  m_aWheelColPoints[3].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW)))
                            {
                                m_nNoOfStaticFrames = 0;
                            }
                            else
                            {
                                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                                m_vecTurnSpeed.z = 0.0f;
                            }
                        }
                    }
                }
            }
        }
    }

    if (CWeather::Earthquake > 0.0f)
    {
        CVector EPos = GetPosition();
        EPos.z += CGeneral::GetRandomNumberInRange(0.0f, CWeather::Earthquake * 0.5f);
        SetPosition(EPos);
    }

    if (GetModelIndex() == MODEL_COMBINE)
        ProcessHarvester();

    if (GetModelIndex() == MODEL_RHINO &&
        (m_vecMoveSpeed.x != 0.0f || m_vecMoveSpeed.y != 0.0f || m_vecMoveSpeed.z != 0.0f || m_vecTurnSpeed.x != 0.0f ||
         m_vecTurnSpeed.y != 0.0f || m_vecTurnSpeed.z != 0.0f))
    {
        Door[REAR_LEFT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
        Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
    }
}

static TweakFloat CAR_INAIR_ROTF = 0.0007f;
static TweakFloat MTRUCK_INAIR_ROTF = 0.0025f;
static TweakFloat CAR_INAIR_ROTLIM = 0.02f;
static TweakFloat CAR_INAIR_MOUSE_MULT = 0.02f;

bool CAutomobile::ProcessAI(uint32 &nProcContFlags)
{
    CColModel *pColModel = &GetColModel();

    AutoPilot.SlowingDownForCar = false;
    AutoPilot.SlowingDownForPed = false;

    if (AutoPilot.RecordingNumber >= 0 && !CVehicleRecording::bUseCarAI[AutoPilot.RecordingNumber])
        return false;

    if (FindPlayerVehicle(-1, false) && this != FindPlayerVehicle(-1, false) &&
        FindPlayerPed(-1)->GetWantedLevel() >= WANTED_LEVEL4 &&
        AutoPilot.Mission >= CAutoPilot::MISSION_RAMPLAYER_FARAWAY &&
        AutoPilot.Mission <= CAutoPilot::MISSION_BLOCKPLAYER_CLOSE && FindPlayerSpeed(-1).Magnitude() > 0.3f)
    {
        nProcContFlags |= 1;

        if ((FindPlayerSpeed(-1).Magnitude() > 0.4f && m_vecMoveSpeed.Magnitude() < 0.3f) ||
            (GetPosition() - FindPlayerCoors(-1)).Magnitude() > 50.0f)
        {
            nProcContFlags |= 2;
        }
    }
    else if (GetModelIndex() == MODEL_RCBANDIT && GetStatus() != STATUS_PLAYER_REMOTE)
    {
        nProcContFlags |= 1;
    }

    if ((nProcContFlags & 1) || CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
    {
        // arm64 loads m_fHeightAboveRoad first (column 22, the product at 47-48); armv7 matches either way
        m_vecCOM.z = -m_fHeightAboveRoad + 0.3f * m_fSuspensionLength[0];
    }
    else if (GetStatus() == STATUS_PHYSICS)
    {
        if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
        {
            if (AutoPilot.Mission != CAutoPilot::MISSION_NONE && pColModel->GetCollisionData() &&
                pColModel->GetCollisionData()->m_nNoOfLines > 0)
            {
                m_vecCOM.y = 0.5f * (pColModel->GetCollisionData()->m_pLineArray[0].m_vecStart.y +
                                     pColModel->GetCollisionData()->m_pLineArray[1].m_vecStart.y);
                hFlagsLocal |= HF_NPC_NEUTRAL_HANDLING;
            }
            else
            {
                m_vecCOM = pHandling->CentreOfMass;
                hFlagsLocal &= ~HF_NPC_NEUTRAL_HANDLING;
            }
        }

        if (hFlagsLocal & HF_NPC_ANTI_ROLL)
            m_vecCOM.z = pHandling->CentreOfMass.z + (pColModel->GetBoundBoxMin().z - pHandling->CentreOfMass.z) * 0.4f;
    }
    else
    {
        m_vecCOM = pHandling->CentreOfMass;
    }

    if (GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_ABANDONED && GetStatus() != STATUS_WRECKED &&
        GetStatus() != STATUS_PLAYER_REMOTE && GetStatus() != STATUS_PLAYER_DISABLED)
    {
        if (GetIsLawEnforcer())
            ScanForCrimes();
    }

    if (m_nVehicleFlags.bCanPark && !m_nVehicleFlags.bParking && VehicleCreatedBy != MISSION_VEHICLE &&
        AutoPilot.Mission == CAutoPilot::MISSION_CRUISE && ((CTimer::m_FrameCounter + RandomSeed) & 15) == 0 &&
        GetModelIndex() != MODEL_TAXI && GetModelIndex() != MODEL_CABBIE)
    {
        const CVector &vPos = GetPosition();
        const CVector &vForward = GetMatrix().GetForward();
        const CVector &vRight = GetMatrix().GetRight();
        const float fForwardDist = 10.0f;
        const float fRightDist = 3.0f;
        CVector vTargetPos = vPos + vForward * fForwardDist + vRight * fRightDist;

        CColPoint colPoint;
        CEntity *pHitEntity = NULL;
        if (CWorld::ProcessLineOfSight(vPos, vTargetPos, colPoint, pHitEntity, true, true, true, false, false, false,
                                       false, false))
        {
            if (pHitEntity == this)
                CCarAI::GetCarToParkAtCoors(this, &vTargetPos);
        }
        else
        {
            // the two calls are tail-merged into one (the line table puts it on the pHitEntity test's line)
            CCarAI::GetCarToParkAtCoors(this, &vTargetPos);
        }
    }

    bool bPlayerRemote = false;
    Int32 IndexOfRemotePlayer = -1;

    switch (GetStatus())
    {
    case STATUS_PLAYER_REMOTE:
        if (!CVehicle::bDisableRemoteDetonation && CPad::GetPad(0)->CarGunJustDown())
        {
            BlowUpCar(FindPlayerPed(-1), false);
            CRemote::TakeRemoteControlledCarFromPlayer(true);
        }

        if (GetModelIndex() == MODEL_RCBANDIT && !CVehicle::bDisableRemoteDetonationOnContact)
        {
            CVector Temp, Temp2 = FindPlayerCoors(-1);  // both unused

            if (RcbanditCheckHitWheels() || m_nPhysicalFlags.bIsInWater)
            {
                // blow up the rc bandit
                CRemote::TakeRemoteControlledCarFromPlayer(true);
                BlowUpCar(FindPlayerPed(-1), false);
            }
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle == this)
            bPlayerRemote = true;
        // fall through
    case STATUS_PLAYER:
    {
        if (!bPlayerRemote && (pDriver == NULL || pDriver->GetPedState() == PED_DRAGGED_FROM_CAR ||
                               pDriver->GetPedState() == PED_EXIT_CAR || pDriver->GetPedState() == PED_ARRESTED))
            break;

        CPad *pPad = NULL;
        if (pDriver)
            pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

        PruneReferences();

        if (bPlayerRemote)
        {
            IndexOfRemotePlayer = CWorld::FindPlayerSlotWithRemoteVehiclePointer(this);
            if (IndexOfRemotePlayer >= 0)
                ProcessControlInputs(IndexOfRemotePlayer);
        }
        else if (pDriver->GetPedType() == PEDTYPE_PLAYER1 || pDriver->GetPedType() == PEDTYPE_PLAYER2)
        {
            ProcessControlInputs(pDriver->GetPedType());
        }

        if (GetStatus() == STATUS_PLAYER && GetVehicleType() != VEHICLE_TYPE_HELI &&
            (GetModelIndex() == MODEL_VORTEX || GetVehicleType() != VEHICLE_TYPE_PLANE) &&
            GetModelIndex() != MODEL_RHINO && GetModelIndex() != MODEL_SWATVAN)
        {
            DoDriveByShootings();
        }

        if (CWorld::Players[CWorld::PlayerInFocus].nCarLess3WheelCounter > 500 &&
            GetVehicleType() != VEHICLE_TYPE_HELI && GetVehicleType() != VEHICLE_TYPE_PLANE)
        {
            float fCountScale = MIN(CWorld::Players[CWorld::PlayerInFocus].nCarLess3WheelCounter - 500, 1000) / 500.0f;
            // the matrix test before pPad: picked from the bytes (the registers of the compare), unconfirmed
            if (GetMatrix().GetUp().z > -0.4f && pPad)
            {
                if (GetMatrix().GetRight().z <= 0.0f)
                    fCountScale *= -1.0f;

                m_vecCOM.z = pHandling->CentreOfMass.z + fCountScale * CAR_BALANCE_MULT *
                                                             (pPad->GetSteeringLeftRight() / 128.0f) *
                                                             pColModel->GetBoundBoxMax().z;
            }
            else
            {
                m_vecCOM.z = pHandling->CentreOfMass.z - 0.5f * CAR_BALANCE_MULT * pColModel->GetBoundBoxMax().z;
            }
        }
        else
        {
            m_vecCOM.z = pHandling->CentreOfMass.z;
        }

        // the wheels test first: SimplifyCFG then merges it with the pPad test into one condition, whose two
        // branches share one column in the original (6339:30); the merged branch's probability places the
        // strong-grip else above after the in-air code on arm64
        if (nNoOfContactWheels == 0 && pPad && GetVehicleType() != VEHICLE_TYPE_HELI &&
            GetVehicleType() != VEHICLE_TYPE_PLANE)
        {
            float fRotSpeed;
            float fRotForce;
            if (GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK)
                fRotForce = MTRUCK_INAIR_ROTF;
            else
                fRotForce = CAR_INAIR_ROTF * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_CAR_INAIR_BALANCE);

            fRotForce *= m_fTurnMass * CMaths::Min(1.0f, 3000.0f / m_fTurnMass);

            float fStickX = pPad->GetSteeringLeftRight() / 128.0f;
            float fStickY = pPad->GetSteeringUpDown() / 128.0f;

            if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && CMaths::Abs(fStickX) < 0.05f &&
                CMaths::Abs(fStickY) < 0.05f)
            {
                fStickX = CMaths::Min(1.5f, CMaths::Max(-1.5f, pPad->GetAmountMouseMoved().x * CAR_INAIR_MOUSE_MULT));
                fStickY = CMaths::Min(1.5f, CMaths::Max(-1.5f, pPad->GetAmountMouseMoved().y * CAR_INAIR_MOUSE_MULT));
            }

            if (pPad->GetHandBrake())
            {
                fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetUp());
                if ((fStickX < 0.0f && fRotSpeed < CAR_INAIR_ROTLIM) ||
                    (fStickX > 0.0f && fRotSpeed > -CAR_INAIR_ROTLIM))
                {
                    ApplyTurnForce(fRotForce * (fStickX * CTimer::GetTimeStep()) * GetMatrix().GetRight(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }
            else if (!pPad->GetAccelerate())
            {
                fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetForward());
                if ((fStickX < 0.0f && fRotSpeed < CAR_INAIR_ROTLIM) ||
                    (fStickX > 0.0f && fRotSpeed > -CAR_INAIR_ROTLIM))
                {
                    ApplyTurnForce(fRotForce * (fStickX * CTimer::GetTimeStep()) * GetMatrix().GetRight(),
                                   m_vecCOM + GetMatrix().GetUp());
                }
            }

            if (!pPad->GetAccelerate())
            {
                fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetRight());
                if ((fStickY < 0.0f && fRotSpeed < CAR_INAIR_ROTLIM) ||
                    (fStickY > 0.0f && fRotSpeed > -CAR_INAIR_ROTLIM))
                {
                    ApplyTurnForce(fRotForce * (fStickY * CTimer::GetTimeStep()) * GetMatrix().GetUp(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }
        }

        DoSoftGroundResistance(nProcContFlags);
        break;
    }
    case STATUS_SIMPLE:
    {
        CCarAI::UpdateCarAI(this);
        CPhysical::ProcessControl();
        CCarCtrl::UpdateCarOnRails(this);

        nNoOfContactWheels = 4;
        m_nDriveWheelsOnGroundLastFrame = m_nDriveWheelsOnGround;
        m_nDriveWheelsOnGround = 4;

        pHandling->Transmission.CalculateGearForSimpleCar(AutoPilot.ActualSpeed / 50.0f, m_nCurrentGear);

        // four statements, no loop: the DWARF has no counter in ProcessAI
        float wheelRot = ProcessWheelRotation(WS_ROLLING, GetMatrix().GetForward(), m_vecMoveSpeed, 0.35f);
        m_aWheelPitchAngles[FRONT_LEFT_WHEEL] += wheelRot;
        m_aWheelPitchAngles[REAR_LEFT_WHEEL] += wheelRot;
        m_aWheelPitchAngles[FRONT_RIGHT_WHEEL] += wheelRot;
        m_aWheelPitchAngles[REAR_RIGHT_WHEEL] += wheelRot;

        PlayHornIfNecessary();
        ReduceHornCounter();

        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;
        return true;
    }
    case STATUS_PHYSICS:
    case STATUS_GHOST:
        CCarAI::UpdateCarAI(this);
        CCarCtrl::SteerAICarWithPhysics(this);
        CCarCtrl::ReconsiderRoute(this);
        PlayHornIfNecessary();

        if (m_nVehicleFlags.bIsBeingCarJacked)
        {
            SetGasPedal(0.0f);
            SetBrakePedal(1.0f);
            SetIsHandbrakeOn(true);
        }

        if ((m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT &&
             g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[0].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
            (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT &&
             g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[1].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
            (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT &&
             g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[2].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
            (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT &&
             g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[3].GetSurfaceTypeB()) == ADHESION_GROUP_SAND))
        {
            if (GetModelIndex() != MODEL_BFINJECT && GetModelIndex() != MODEL_RCBANDIT &&
                GetModelIndex() != MODEL_SANDKING)
            {
                m_nAutomobileFlags.bIsBoggedDownInSand = true;

                if (CWeather::WetRoads > 0.0f)
                    ApplyMoveForce(-SAND_WHEEL_MOVERES_MULT * (1.0f - CWeather::WetRoads) * m_fMass *
                                   CTimer::GetTimeStep() * m_vecMoveSpeed);
                else
                    ApplyMoveForce(-SAND_WHEEL_MOVERES_MULT * m_fMass * CTimer::GetTimeStep() * m_vecMoveSpeed);
            }
        }
        break;
    case STATUS_ABANDONED:
        for (int w = 0; w < 4; w++)
        {
            if (m_aGroundPhysicalPtrs[w])
                m_nVehicleFlags.bRestingOnPhysical = true;
        }

        if (GetVehicleType() == VEHICLE_TYPE_HELI ||
            (GetVehicleType() == VEHICLE_TYPE_PLANE && m_vecMoveSpeed.MagnitudeSqr() < 0.1f))
            SetBrakePedal(1.0f);

        if (m_nVehicleFlags.bRestingOnPhysical)
        {
            SetBrakePedal(0.5f);
        }
        else
        {
            if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f)
                SetBrakePedal(0.2f);
            else
                SetBrakePedal(0.0f);
        }
        SetIsHandbrakeOn(false);
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);

        if (!IsAlarmActivated())
            m_cHorn = 0;

        if (m_nVehicleFlags.bIsBeingCarJacked)
        {
            SetGasPedal(0.0f);
            SetIsHandbrakeOn(true);
            SetBrakePedal(1.0f);
        }
        break;
    case STATUS_PLAYER_DISABLED:
        if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f ||
            (pDriver && pDriver->IsPlayer() &&
             (pDriver->GetPedState() == PED_ARRESTED ||
              pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT) ||
              pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_QUICK_BE_DRAGGED_OUT) ||
              pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN))))
        {
            SetIsHandbrakeOn(true);
            SetBrakePedal(1.0f);
            SetGasPedal(0.0f);
        }
        else
        {
            SetBrakePedal(0.0f);
            SetIsHandbrakeOn(false);
        }
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);

        if (!IsAlarmActivated())
            m_cHorn = 0;
        break;
    case STATUS_WRECKED:  // after STATUS_PLAYER_DISABLED: the inlined calls' lines (6525-6529)
        SetBrakePedal(0.05f);
        SetIsHandbrakeOn(true);
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);

        if (!IsAlarmActivated())
            m_cHorn = 0;
        break;
    case STATUS_TRAILER:
        // the order of the inlined setters' lines in the arm64 DWARF (6537-6540)
        SetBrakePedal(0.0f);
        SetIsHandbrakeOn(false);
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);

        if (m_pTowingVehicle == NULL)
            BreakTowLink();
        break;
    }

    return false;
}

void CAutomobile::ProcessControlCollisionCheck(bool bDoMovement)
{
    CMatrix matOld(GetMatrix());

    SetIsStuck(false);

    SkipPhysics();

    m_fTrueDistanceTravelled = 0.0f;
    m_nPhysicalFlags.bSkipLineCol = false;
    m_nPhysicalFlags.bHalfSpeedCollision = false;

    for (int i = 0; i < 4; i++)
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;

    if (bDoMovement)
    {
        ApplyMoveSpeed();
        ApplyTurnSpeed();

        for (uint16 nCounter = 0; CheckCollision() == true && nCounter < 5; nCounter++)
        {
            GetMatrix() = matOld;
            ApplyMoveSpeed();
            ApplyTurnSpeed();
        }
    }
    else
    {
        bool bUsesCollision = GetUsesCollision();
        SetUsesCollision(false);
        CheckCollision();
        SetUsesCollision(bUsesCollision);
    }

    SetIsInSafePosition(true);
    SetIsStuck(false);
}

void CAutomobile::ProcessHarvester()
{
    if (GetStatus() != STATUS_PLAYER)
        return;

    // make sure the harvester's body parts are streamed in
    CStreaming::m_bStreamHarvesterModelsThisFrame = true;

    const CMatrix &mat = GetMatrix();
    if (m_vecMoveSpeed.Magnitude2D() > 0.01f)
    {
        if (CTimer::m_FrameCounter & 1)
        {
            CPedPool &pool = CPools::GetPedPool();
            CPed *pPed;
            int32 i = pool.GetSize();

            while (i--)
            {
                pPed = pool.GetSlot(i);
                if (pPed && !pPed->IsPlayer())
                {
                    // is the ped in front of the blades?
                    CVector RelCoors = pPed->GetPosition() - GetPosition();
                    float Forward = DotProduct(RelCoors, mat.GetForward());
                    if (Forward > 4.0f && Forward < 5.0f)
                    {
                        float Side = DotProduct(RelCoors, mat.GetRight());
                        if (ABS(Side) < 4.0f)
                        {
                            float Up = DotProduct(RelCoors, mat.GetUp());
                            if (ABS(Up) < 4.0f)
                            {
                                pPed->FlagToDestroyWhenNextProcessed();
                                m_HarvesterTimer = 20;
                                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BODY_HARVEST, 0.0f);
                            }
                        }
                    }
                }
            }
        }
        else
        {
            // the flag, not GetIsVisible(): line 6663's columns (129, then the "&&" at 140) fit m_nFlags.bIsVisible
            CObjectPool &pool = CPools::GetObjectPool();
            CObject *pObject;
            int32 i = pool.GetSize();

            while (i--)
            {
                pObject = pool.GetSlot(i);
                if (pObject &&
                    (pObject->GetModelIndex() == MI_GRASSHOUSE || pObject->GetModelIndex() == MI_GRASSPLANT) &&
                    pObject->m_nFlags.bIsVisible && !pObject->m_nFlags.bRenderDamaged)
                {
                    CVector RelCoors = pObject->GetPosition() - GetPosition();
                    float Forward = DotProduct(RelCoors, mat.GetForward());
                    if (Forward > 4.0f && Forward < 5.0f)
                    {
                        float Side = DotProduct(RelCoors, mat.GetRight());
                        if (ABS(Side) < 4.0f)
                        {
                            float Up = DotProduct(RelCoors, mat.GetUp());
                            if (ABS(Up) < 4.0f)
                            {
                                pObject->ObjectDamage(99999.0f, NULL, NULL, this, WEAPONTYPE_RUNOVERBYCAR);
                            }
                        }
                    }
                }
            }
        }
    }

    if (m_HarvesterTimer)
    {
        Int32 MI = -1;

        CVector ObjectCoors = mat * CVector(-1.2f, -3.8f, 1.5f);
        CVector ObjectSpeed = mat.GetForward() * -0.1f;
        ObjectSpeed.x += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);
        ObjectSpeed.y += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);

        switch (m_HarvesterTimer)
        {
        case 1:
            MI = MI_HARVESTERBODYPART1;
            break;
        case 2:
            MI = MI_HARVESTERBODYPART2;
            break;
        case 3:
            MI = MI_HARVESTERBODYPART3;
            break;
        case 4:
            MI = MI_HARVESTERBODYPART2;
            break;
        case 6:
            MI = MI_HARVESTERBODYPART4;
            break;
        case 7:
            MI = MI_HARVESTERBODYPART1;
            break;
        }

        if (!CLocalisation::ShootLimbs())
            MI = -1;

        if (MI >= 0)
        {
            CObject *pObj = new CObject(MI, true);
            pObj->SetMatrix(mat);
            pObj->SetPosition(ObjectCoors);
            pObj->SetMoveSpeed(ObjectSpeed);
            pObj->SetTurnSpeed(CGeneral::GetRandomNumberInRange(-0.04f, 0.04f),
                               CGeneral::GetRandomNumberInRange(-0.04f, 0.04f),
                               CGeneral::GetRandomNumberInRange(-0.04f, 0.04f));
            pObj->ObjectCreatedBy = TEMP_OBJECT;
            pObj->UpdateRwMatrix();
            pObj->UpdateRwFrame();
            pObj->SetIsStatic(false);

            CObject::nNoTempObjects++;

            CWorld::Add(pObj);
        }
        m_HarvesterTimer--;

        if (CLocalisation::Blood() && m_HarvesterTimer % 3 == 0)
        {
            FxPrtMult_c fxMults;
            fxMults.SetUp(0.15f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f);

            g_fx.m_fxSysSmoke2->AddParticle(&ObjectCoors, &ObjectSpeed, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
        }
    }
}

void CAutomobile::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);

    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    SetTurnSpeed(0.0f, 0.0f, 0.0f);

    ResetSuspension();
    CWorld::Add(this);
}

void CAutomobile::ProcessSwingingDoor(int32 index, eDoors DoorID)
{
    uint8 Status = Damage.GetDoorStatus(DoorID);

    if (m_aCarNodes[index] && (Status == DT_DOOR_SWINGING_FREE || Status == DT_DOOR_BASHED_AND_SWINGING_FREE ||
                               (Status <= DT_DOOR_BASHED && GetDamageImpulseMagnitude() > 100.0f && DoorID > BONNET &&
                                (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS))))
    {
        CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
        CVector posn = matrix.GetTranslate();
        float orien[3];

        if ((Status == DT_DOOR_INTACT || Status == DT_DOOR_BASHED) && CanDoorsBeDamaged())
        {
            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            if (Door[DoorID].ProcessImpact(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset) == true)
            {
                Status++;  // intact or bashed to the same, swinging free
                Damage.SetDoorStatus(DoorID, Status);
            }
        }

        if (Status == DT_DOOR_SWINGING_FREE || Status == DT_DOOR_BASHED_AND_SWINGING_FREE)
        {
            CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
            CVector posn = matrix.GetTranslate();
            float orien[3] = {0.0f, 0.0f, 0.0f};

            if (DoorID == BONNET && (Door[BONNET].m_nDirn & DOOR_DIRN_MASK) == DOOR_DIRN_POS_Y)
            {
                static float BONNET_DRAG_MULT = 0.05f;
                Door[BONNET].m_fAngVel += DotProduct(m_vecMoveSpeed, (CMaths::Sin(Door[BONNET].m_fAngle) + 0.1f) *
                                                                         BONNET_DRAG_MULT * GetMatrix().GetForward());
            }

            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            if (Door[DoorID].Process(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset) == true)
            {
                Status--;  // latched shut again
                Damage.SetDoorStatus(DoorID, Status);

                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_CAR_BONNET_CLOSE + DoorID, 0.0f);
            }

            orien[Door[DoorID].m_nAxis] = Door[DoorID].RetDoorAngle();
            matrix.SetRotate(orien[0], orien[1], orien[2]);
            matrix.Translate(posn);
            matrix.UpdateRW();

            // a bonnet slammed open while driving fast flies off
            if (DoorID == BONNET && Door[DoorID].m_nDoorState == DOOR_STATE_HIT_OPEN &&
                DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) > 0.4f)
            {
                CPhysical *pBonnet = SpawnFlyingComponent(CAR_BONNET, CG_DOOR);

                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER, pBonnet);

                SetComponentVisibility(m_aCarNodes[CAR_BONNET], VEHICLE_ATOMIC_NONE);
                Damage.SetDoorStatus(BONNET, DT_DOOR_MISSING);

                if (pBonnet)
                {
                    if (CGeneral::GetRandomNumber() & 1)
                        pBonnet->SetMoveSpeed(0.4f * m_vecMoveSpeed + 0.1f * GetMatrix().GetRight() +
                                              0.5f * GetMatrix().GetUp());
                    else
                        pBonnet->SetMoveSpeed(0.4f * m_vecMoveSpeed - 0.1f * GetMatrix().GetRight() +
                                              0.5f * GetMatrix().GetUp());
                    pBonnet->ApplyTurnForce(10.0f * GetMatrix().GetUp(), GetMatrix().GetForward());
                }
            }
        }
    }
}

CPhysical *CAutomobile::RemoveBonnetInPedCollision()
{
    if (m_aCarNodes[CAR_BONNET] && (Damage.GetDoorStatus(BONNET) == DT_DOOR_SWINGING_FREE ||
                                    Damage.GetDoorStatus(BONNET) == DT_DOOR_BASHED_AND_SWINGING_FREE))
    {
        if (Door[BONNET].RetDoorAngle() > Door[BONNET].RetAngleWhenOpen() * 0.4f)
        {
            CPhysical *pBonnet = SpawnFlyingComponent(CAR_BONNET, CG_DOOR);

            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER, pBonnet);

            SetComponentVisibility(m_aCarNodes[CAR_BONNET], VEHICLE_ATOMIC_NONE);
            Damage.SetDoorStatus(BONNET, DT_DOOR_MISSING);
            return pBonnet;
        }
    }

    return NULL;
}

void CAutomobile::ResetSuspension()
{
    for (int32 i = 0; i < 4; i++)
    {
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        m_aWheelCounts[i] = 0.0f;
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelState[i] = WS_ROLLING;
    }
}

static TweakFloat PLAYERCAR_WHEELTILT_MULT = -1.0f;
static TweakFloat PLAYERCAR_WHEELSTEER_MULT = 0.6f;
static TweakFloat KART_WHEEL_WIDTH_MULT = 3.0f;

// Matches with clang.exe, the original's compiler (tools/cc.sh); with the Linux ndk-clang it's 2112 bytes of the
// original's 2064 (ratio 0.836). The source is right: the difference is the host's qsort. The original was
// compiled on Windows (DW_AT_comp_dir "C:\Projects\GTASANew\Code\AndNSight"), where LLVM's array_pod_sort (a plain
// qsort) isn't stable; glibc's qsort is a stable mergesort (an MSVC-CRT-style qsort preloaded into ndk-clang also
// matches: selection "shortsort" up to 8 elements, median-of-three quicksort above). Only 16-byte elements matter
// here (preloading the MSVC sort for that width alone also matches): instcombine's SliceUpIllegalIntegerPHI sorts its
// PHIUsageRecords {PHIId, Shift, Inst} (equal keys for all the users of one bool PHI) and replaces the truncs in that
// order, which sets the use-list order of the new i1 PHI of bFrontWheel, and so the order jump threading's
// SSAUpdater rewrites its uses in (shortsort moves the first record to the end). Old analysis (ndk-clang), from
// before that was known: after the wheel-width chain (HF_WHEEL_*) ours keeps
// bFrontWheel in a register as a PHI with constants (the original reloads its spill slot [sp, #0x18] at every use),
// so the chain's tails (the 0.65/0.8/1.1 multiplies) don't merge as in the original. Mechanism (from
// -print-after-all): the first jump threading threads the switch's merge block (the cases where fAckermanSteer
// stays 0 skip the line-6960 test); its SSAUpdater rewrites bFrontWheel's uses oldest first, and when the
// front-chain test (line 7050) comes first, the later walks from below the chain see several "def" blocks with the
// same value and leave a trivial PHI at the chain's join; value propagation (right after) fills true/false into it on
// the front-chain edges before instcombine can delete it. The original must have rewritten a use below the join
// first (use-list order). Tried without effect: `== true` on any of the bool tests, the operand order of the
// line-7076 SOLID tests, the 6994 select as if/else, `if (fAckermanSteer)`, the 6960 shape.
// The NOTILT tests are bool first: the line table puts the F_NOTILT flag test at 7142 column 20 and the R_NOTILT one
// at 7143 column 19, the columns of the `&&` in "\t\t&& !(bFrontWheel && ..." / "\t\t&& !(bRearWheel && ..."
// (the condition starts on line 7141). Bool first keeps clang from folding them before GVN, so the folded `or` keeps
// its own `xor` and is split back into branches at isel as in the original (flag first, `cmp rN, #1` on line 0).
// The REVERSETILT test (7147) is bool first for the same reason; its first test sits at column 20, the `&&` of
// "\t\tif ((bFrontWheel && ...".
// nOptionFlags: 1 no suspension tilt, 2 no steering, 4 no turning the wheel flat on water (the hover cheat and the
// vortex), 8 no splashes from it (the rhino passes 7, the planes and helis their own)
void CAutomobile::UpdateWheelMatrix(int32 nWheelIndex, int32 nOptionFlags)
{
    if (m_aCarNodes[nWheelIndex] == NULL)
        return;

    bool bFrontWheel = false;
    bool bRearWheel = false;
    bool bSteeringWheel = false;
    int32 nWheelNumber;
    float fRhsWheel;
    float fAckermanSteer = 0.0f;
    CMatrix matrix;
    CVector posn, pos;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    const CRGBA rgbaSplashWaterColor(255, 255, 255, 32);

    switch (nWheelIndex)
    {
    case CAR_WHEEL_LF:
        bFrontWheel = true;
        nWheelNumber = FRONT_LEFT_WHEEL;
        fRhsWheel = -1.0f;
        if (!(hFlagsLocal & HF_STEER_REARWHEELS))
            fAckermanSteer = m_fSteerAngle;
        break;
    case CAR_WHEEL_RF:
        bFrontWheel = true;
        nWheelNumber = FRONT_RIGHT_WHEEL;
        fRhsWheel = 1.0f;
        if (!(hFlagsLocal & HF_STEER_REARWHEELS))
            fAckermanSteer = m_fSteerAngle;
        break;
    case CAR_WHEEL_LM:
    case CAR_WHEEL_LR:
        bRearWheel = true;
        nWheelNumber = REAR_LEFT_WHEEL;
        fRhsWheel = -1.0f;
        if (hFlagsLocal & HF_STEER_REARWHEELS)
            fAckermanSteer = -m_fSteerAngle;
        else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER)
            fAckermanSteer = m_f2ndSteerAngle;
        break;
    case CAR_WHEEL_RM:
    case CAR_WHEEL_RR:
        bRearWheel = true;
        nWheelNumber = REAR_RIGHT_WHEEL;
        fRhsWheel = 1.0f;
        if (hFlagsLocal & HF_STEER_REARWHEELS)
            fAckermanSteer = -m_fSteerAngle;
        else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER)
            fAckermanSteer = m_f2ndSteerAngle;
        break;
    default:
        return;
    }

    if (!(nOptionFlags & 2) && fAckermanSteer != 0.0f)
    {
        if (fRhsWheel < 0.0f)
        {
            if (bRearWheel == true)
            {
                if (fAckermanSteer > 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }
            else
            {
                if (fAckermanSteer < 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }

            fAckermanSteer += PI;
        }
        else
        {
            if (bRearWheel == true)
            {
                if (fAckermanSteer < 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }
            else
            {
                if (fAckermanSteer > 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }
        }
    }
    else
        fAckermanSteer = (fRhsWheel < 0.0f) ? PI : 0.0f;

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[nWheelIndex]), false);
    posn = matrix.GetTranslate();
    posn.z = m_aWheelSuspensionHeights[nWheelNumber];

    float fScale = m_wheelScale;
    float fWidth = 1.0f;
    if (pModelInfo->GetWheelModelId() == -1)
    {
        if (bRearWheel)
            fScale *= pModelInfo->m_wheelScaleRear / pModelInfo->m_wheelScale;

        fWidth = pModelInfo->m_wheelScale / (m_wheelScale * 0.7f);
    }
    else
    {
        if (bRearWheel)
            fScale = pModelInfo->m_wheelScaleRear;
        else
            fScale = pModelInfo->m_wheelScale;
    }

    if (GetModelIndex() == MODEL_COMBINE && (nWheelIndex == CAR_WHEEL_LM || nWheelIndex == CAR_WHEEL_RM))
    {
        static float COMBINE_MIDDLE_WHEEL_SIZE = 1.7f;
        static float COMBINE_MIDDLE_WHEEL_POS = 0.45f;

        fScale = COMBINE_MIDDLE_WHEEL_SIZE / pModelInfo->m_wheelScale;
        posn.z += (COMBINE_MIDDLE_WHEEL_SIZE - pModelInfo->m_wheelScaleRear) * COMBINE_MIDDLE_WHEEL_POS;
        if (fRhsWheel < 0.0f)
            fAckermanSteer -= PI;
        fAckermanSteer *= 0.5f;
        if (fRhsWheel < 0.0f)
            fAckermanSteer += PI;
    }
    else if (GetModelIndex() == MODEL_STUNT && nWheelIndex == CAR_WHEEL_LF)
        fAckermanSteer = 0.0f;

    if (GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK || GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        fWidth = 1.0f;
    else if (bRearWheel &&
             (hFlagsLocal & (HF_WHEEL_R_NARROW_X2 | HF_WHEEL_R_NARROW | HF_WHEEL_R_WIDE | HF_WHEEL_R_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_R_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_R_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE_X2)
            fWidth *= 1.25f;
    }
    else if (bFrontWheel &&
             (hFlagsLocal & (HF_WHEEL_F_NARROW_X2 | HF_WHEEL_F_NARROW | HF_WHEEL_F_WIDE | HF_WHEEL_F_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_F_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_F_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE_X2)
            fWidth *= 1.25f;
    }

    if (GetModelIndex() == MODEL_KART)
        fWidth *= KART_WHEEL_WIDTH_MULT;

    matrix.SetScale(fScale * fWidth, fScale, fScale);

    if (GetVehicleType() == VEHICLE_TYPE_HELI)
        matrix.Rotate(0.0f, 0.0f, fAckermanSteer);
    else if (Damage.GetWheelStatus(nWheelNumber) == DT_WHEEL_BURST)
        matrix.Rotate(fRhsWheel * m_aWheelPitchAngles[nWheelNumber], 0.0f,
                      fAckermanSteer + 0.3f * CMaths::Sin(fRhsWheel * m_aWheelPitchAngles[nWheelNumber]));
    else
        matrix.Rotate(fRhsWheel * m_aWheelPitchAngles[nWheelNumber], 0.0f, fAckermanSteer);

    if (m_nAutomobileFlags.bIsMonsterTruck ||
        ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) || ((pHandling->mFlags & MF_AXLE_F_SOLID) && bFrontWheel) ||
         ((pHandling->mFlags & MF_AXLE_R_SOLID) && bRearWheel)))
    {
        int32 nOppositeWheel;
        nOppositeWheel = nWheelNumber > 1 ? nWheelNumber - 2 : nWheelNumber + 2;

        float fTiltAngle = m_aWheelSuspensionHeights[nWheelNumber] - m_aWheelSuspensionHeights[nOppositeWheel];
        matrix.RotateY(CMaths::ATan2(PLAYERCAR_WHEELTILT_MULT * fRhsWheel * fTiltAngle, 2.0f * CMaths::Abs(posn.y)));
    }
    else if ((CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) || GetModelIndex() == MODEL_VORTEX) &&
             m_aRatioHistory[nWheelNumber] < BILLS_EXTENSION_LIMIT && !m_nVehicleFlags.bIsDrowning)
    {
        if (!(nOptionFlags & 4))
            matrix.RotateY(fRhsWheel * -HALFPI);

        if (!(nOptionFlags & 8))
        {
            FxPrtMult_c fxMultsWater(1.0f, 1.0f, 1.0f, 0.2f, 0.5f, 0.0f, 0.05f);

            CVector pos = m_aWheelColPoints[nWheelNumber].m_vecPosition;
            CVector vel = 0.5f * m_vecMoveSpeed + fRhsWheel * GetMatrix().GetRight();

            if (g_surfaceInfos.IsWater(m_aWheelColPoints[nWheelNumber].GetSurfaceTypeB()))
            {
                if (EVERY_N_FRAMES(2))
                {
                    vel.z += 2.0f;
                    g_fx.m_fxSysWaterSplash->AddParticle(&pos, &vel, 0.0f, &fxMultsWater, -1.0f, 1.2f, 0.6f, false);
                }
                else
                {
                    g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMultsWater, -1.0f, 1.2f, 0.6f, false);
                }
            }
            else if (g_surfaceInfos.IsSand(m_aWheelColPoints[nWheelNumber].GetSurfaceTypeB()))
            {
                FxPrtMult_c fxMultsSand(0.81f, 0.67f, 0.57f, 0.35f, 0.5f, 0.0f, 0.05f);

                g_fx.m_fxSysSand->AddParticle(&pos, &vel, 0.0f, &fxMultsSand, -1.0f, 1.2f, 0.6f, false);
            }
        }
    }
    else if (!(nOptionFlags & 1) && !(bFrontWheel && (pHandling->mFlags & MF_AXLE_F_NOTILT)) &&
             !(bRearWheel && (pHandling->mFlags & MF_AXLE_R_NOTILT)))
    {
        float fNewOffset = m_fHeightAboveRoad + posn.z - 0.5f * pModelInfo->GetWheelScale(bFrontWheel);

        if ((bFrontWheel && (pHandling->mFlags & MF_AXLE_F_REVERSETILT)) ||
            (bRearWheel && (pHandling->mFlags & MF_AXLE_R_REVERSETILT)))
            matrix.RotateY(-CMaths::ASin(MIN(1.0f, MAX(-1.0f, -fRhsWheel * fNewOffset))));
        else
            matrix.RotateY(CMaths::ASin(MIN(1.0f, MAX(-1.0f, -fRhsWheel * fNewOffset))));
    }

    matrix.Translate(posn);
    matrix.UpdateRW();
}

float fTestRotateAngle;
int16 nTestRotateAxis = 1;
static TweakFloat CEMENT_TILT_ANGLE = -0.17453294f;
static TweakFloat CEMENT_ROT_SPEED_MULT = 0.02f;

void CAutomobile::PreRender()
{
    CVector SirenCoors, SirenCoorsL, SirenCoorsR;
    UInt8 SirenNum, SirenState;
    UInt8 Red1 = 0, Green1 = 0, Blue1 = 0, Red2 = 0, Green2 = 0, Blue2 = 0;

    CVehicle::PreRender();

    if (CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT))
    {
        DoHoverSuspensionRatios();
    }

    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (m_nVehicleFlags.bVehicleColProcessed && GetVehicleType() != VEHICLE_TYPE_MONSTERTRUCK)
    {
        DoBurstAndSoftGroundRatios();

        for (int32 i = 0; i < 4; i++)
        {
            float ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            ratio = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);

            float fHeight = pColData->m_pLineArray[i].m_vecStart.z;
            if (ratio > 0.0f)
                fHeight -= m_fSuspensionLength[i] * ratio;

            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && fHeight > m_aWheelSuspensionHeights[i])
            {
                m_aWheelSuspensionHeights[i] = fHeight;
            }
            else
            {
                m_aWheelSuspensionHeights[i] += (fHeight - m_aWheelSuspensionHeights[i]) * 0.75f;
            }
        }
    }

    {
        float fAutomobileSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) / GAME_VELOCITY_CONST;
        float fTempSpeed = m_vecMoveSpeed.Magnitude();

        // the original compares the model index with -2 (no model has that index; why is unknown)
        if (GetModelIndex() != -2 && GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != MODEL_VORTEX)
        {
            if (GetStatus() == STATUS_SIMPLE)
            {
                const float WHEEL_SCALE = 1.5f;
                CMatrix matrix;
                CVector posn, pos;

                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR]), false);
                posn = matrix.GetTranslate();
                posn.z = m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL] * WHEEL_SCALE;
                pos = GetMatrix() * posn;
                m_aWheelColPoints[REAR_RIGHT_WHEEL].SetPosition(pos);
                m_aWheelColPoints[REAR_RIGHT_WHEEL].SetSurfaceTypeB(SURFACE_TYPE_DEFAULT);

                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR]), false);
                posn = matrix.GetTranslate();
                posn.z = m_aWheelSuspensionHeights[REAR_LEFT_WHEEL] * WHEEL_SCALE;
                pos = GetMatrix() * posn;
                m_aWheelColPoints[REAR_LEFT_WHEEL].SetPosition(pos);
                m_aWheelColPoints[REAR_LEFT_WHEEL].SetSurfaceTypeB(SURFACE_TYPE_DEFAULT);

                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RF]), false);
                posn = matrix.GetTranslate();
                posn.z = m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL] * WHEEL_SCALE;
                pos = GetMatrix() * posn;
                m_aWheelColPoints[FRONT_RIGHT_WHEEL].SetPosition(pos);
                m_aWheelColPoints[FRONT_RIGHT_WHEEL].SetSurfaceTypeB(SURFACE_TYPE_DEFAULT);

                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LF]), false);
                posn = matrix.GetTranslate();
                posn.z = m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] * WHEEL_SCALE;
                pos = GetMatrix() * posn;
                m_aWheelColPoints[FRONT_LEFT_WHEEL].SetPosition(pos);
                m_aWheelColPoints[FRONT_LEFT_WHEEL].SetSurfaceTypeB(SURFACE_TYPE_DEFAULT);
            }

            bool32 bProduceWheelDrops;  // unused: declared here in the DWARF (line 7326), with no location

            if (GetStatus() <= STATUS_PHYSICS)
            {
                // true while a rear wheel skids: only then do the front wheels make skid smoke and marks (otherwise
                // they get flag 4). The location list has `=0` then `=1`; `!bDoFrontSkidSmoke` instead of `== false`
                // below gives other code (#2576)
                bool8 bDoFrontSkidSmoke = false;
                if (m_aWheelState[REAR_LEFT_WHEEL] == WS_SKIDDING || m_aWheelState[REAR_RIGHT_WHEEL] == WS_SKIDDING)
                    bDoFrontSkidSmoke = true;

                // initialised although both branches below set it: its location list starts with `=1f`
                float fOutsideVector = 1.0f;
                uint32 nWheelParticleFlags;

                // AddSingleWheelParticles' flags: 1 the wheel is bloody, 2 skid marks even while it grips, 4 no skid
                // smoke or marks while it skids
                for (int32 i = 0; i < 4; i++)
                {
                    nWheelParticleFlags = 0;
                    if ((i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) && bDoFrontSkidSmoke == false)
                        nWheelParticleFlags |= 4;

                    if (bWheelBloody[i])
                        nWheelParticleFlags |= 1;

                    if (bMoreSkidMarks[i])
                        nWheelParticleFlags |= 2;

                    if (i == FRONT_LEFT_WHEEL || i == REAR_LEFT_WHEEL)
                        fOutsideVector = -1.0f;
                    else
                        fOutsideVector = 1.0f;

                    AddSingleWheelParticles(m_aWheelState[i], Damage.GetWheelStatus(i), m_aRatioHistory[i], fTempSpeed,
                                            &m_aWheelColPoints[i], &m_aWheelColPoints[i].GetPosition(), fOutsideVector,
                                            i, aWheelSkidmarkType[i], &bWheelBloody[i], nWheelParticleFlags);
                }
            }
        }

        if (m_aCarNodes[CAR_WHEEL_RM])
        {
            uint32 nWheelParticleFlags = 0;
            if (bWheelBloody[REAR_LEFT_WHEEL])
                nWheelParticleFlags |= 1;
            if (bMoreSkidMarks[REAR_LEFT_WHEEL])
                nWheelParticleFlags |= 2;

            CVector vecColPosition = m_aWheelColPoints[REAR_LEFT_WHEEL].GetPosition() + GetMatrix().GetForward() * 2.0f;
            AddSingleWheelParticles(m_aWheelState[REAR_LEFT_WHEEL], Damage.GetWheelStatus(REAR_LEFT_WHEEL),
                                    m_aRatioHistory[REAR_LEFT_WHEEL], fTempSpeed, &m_aWheelColPoints[REAR_LEFT_WHEEL],
                                    &vecColPosition, 1.0f, 5, aWheelSkidmarkType[REAR_LEFT_WHEEL],
                                    &bWheelBloody[REAR_LEFT_WHEEL], nWheelParticleFlags);

            nWheelParticleFlags = 0;
            if (bWheelBloody[REAR_RIGHT_WHEEL])
                nWheelParticleFlags |= 1;
            if (bMoreSkidMarks[REAR_RIGHT_WHEEL])
                nWheelParticleFlags |= 2;

            vecColPosition = m_aWheelColPoints[REAR_RIGHT_WHEEL].GetPosition() + GetMatrix().GetForward() * 2.0f;
            AddSingleWheelParticles(m_aWheelState[REAR_RIGHT_WHEEL], Damage.GetWheelStatus(REAR_RIGHT_WHEEL),
                                    m_aRatioHistory[REAR_RIGHT_WHEEL], fTempSpeed, &m_aWheelColPoints[REAR_RIGHT_WHEEL],
                                    &vecColPosition, 1.0f, 6, aWheelSkidmarkType[REAR_RIGHT_WHEEL],
                                    &bWheelBloody[REAR_RIGHT_WHEEL], nWheelParticleFlags);
        }

        if (!CCullZones::CamNoRain() && !CCullZones::PlayerNoRain())
        {
            if (CMaths::Abs(fAutomobileSpeed) < 20.0f && CWeather::Rain > 0.02f && CGame::currArea == AREA_MAIN_MAP)
                AddWaterSplashParticles();
        }

        const float SPEED_LIMIT_NO_EXHAUSTS = 130.0f;
        // the line table's columns put the handling flag right after bEngineOn (its && splits bEngineOn from the
        // bIsDrowning | bDisableParticles test the compiler merges)
        if (m_nVehicleFlags.bEngineOn && !(pHandling->mFlags & MF_NO_EXHAUST) &&
            fAutomobileSpeed < SPEED_LIMIT_NO_EXHAUSTS && !m_nVehicleFlags.bIsDrowning &&
            !m_nVehicleFlags.bDisableParticles)
        {
            AddExhaustParticles();
        }
    }

    AddDamagedVehicleParticles();

    switch (GetModelIndex())
    {
    case MODEL_FIRETRUK:
    case MODEL_AMBULAN:
    case MODEL_ENFORCER:
    case MODEL_COPCARLA:
    case MODEL_COPCARSF:
    case MODEL_COPCARVG:
    case MODEL_COPCARRU:
        if (m_nVehicleFlags.bSirenOrAlarm)
        {
            // SirenCoorsL is the one at +x: the order of the products below fixes which is which
            switch (GetModelIndex())
            {
            // One more case than the outer switch lets through, first in the list: SimplifyCFG's removeCase moves the
            // last case, 427, into its slot, so on arm64 407's 3.2 comes before 427's -0.55 in .rodata.cst4, as in the
            // original. clang.exe confirms the slot: the label before 599, 407, 416 or 427 (or none) gives another
            // order. Its value and body can't be read (#2196): 0, 400 and 9999, an empty case, one with its own
            // body, or a first label of 596's group give the same objects and DWARF on both builds. 400 is ours
            case 400:
                break;
            case 596:
            case 597:
            case 598:
                SirenCoorsL = CVector(0.7f, -0.4f, 1.0f);
                SirenCoorsR = CVector(-0.7f, -0.4f, 1.0f);
                Red1 = 255;
                Green1 = 0;
                Blue1 = 0;
                Red2 = 0;
                Green2 = 0;
                Blue2 = 255;
                break;
            case 599:
                SirenCoorsL = CVector(0.7f, -0.1f, 1.2f);
                SirenCoorsR = CVector(-0.7f, -0.1f, 1.2f);
                Red1 = 255;
                Green1 = 0;
                Blue1 = 0;
                Red2 = 0;
                Green2 = 0;
                Blue2 = 255;
                break;
            case 407:
                SirenCoorsL = CVector(0.9f, 3.2f, 1.3f);
                SirenCoorsR = CVector(-0.9f, 3.2f, 1.3f);
                Red1 = 255;
                Green1 = 0;
                Blue1 = 0;
                Red2 = 255;
                Green2 = 255;
                Blue2 = 0;
                break;
            case 416:
                SirenCoorsL = CVector(0.6f, 0.9f, 1.2f);
                SirenCoorsR = CVector(-0.6f, 0.9f, 1.2f);
                Red1 = 255;
                Green1 = 0;
                Blue1 = 0;
                Red2 = 255;
                Green2 = 255;
                Blue2 = 255;
                break;
            case 427:
                SirenCoorsL = CVector(0.55f, 1.1f, 1.4f);
                SirenCoorsR = CVector(-0.55f, 1.1f, 1.4f);
                Red1 = 255;
                Green1 = 0;
                Blue1 = 0;
                Red2 = 0;
                Green2 = 0;
                Blue2 = 255;
                break;
            }

            {
                UInt32 TimeVal;
                UInt8 Red, Green, Blue;

                TimeVal = CTimer::GetTimeInMilliseconds() & 1023;
                if (TimeVal < 512)
                {
                    Red = Red1 / 6;
                    Green = Green1 / 6;
                    Blue = Blue1 / 6;
                }
                else
                {
                    Red = Red2 / 6;
                    Green = Green2 / 6;
                    Blue = Blue2 / 6;
                }

                // compound assignments (arm64 converts TimeVal after loading the constant: the right-hand side is
                // evaluated first), as the columns show (`*=` at 10, `TimeVal` at 13, `/` at 21 on line 7489); the
                // second test is an `if` of its own (its compare is at column 9, two lines after the closing brace)
                TimeVal = TimeVal & 511;
                if (TimeVal < 100)
                {
                    Red *= TimeVal / 100.0f;
                    Green *= TimeVal / 100.0f;
                    Blue *= TimeVal / 100.0f;
                }

                if (TimeVal > 412)
                {
                    Red *= (512 - TimeVal) / 100.0f;
                    Green *= (512 - TimeVal) / 100.0f;
                    Blue *= (512 - TimeVal) / 100.0f;
                }

                // Temp is the position (GetPosition is inlined on its line); the offset is added in the call (line
                // 7510's inlined operator* and operator+)
                CVector Temp = GetPosition();
                float Angle;
                float Sinus;
                float Cosinus;

                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp + 2.0f * GetMatrix().GetUp(),
                                       CVector(0.0f, 0.0f, 0.0f), 10.0f, Red / 200.0f, Green / 200.0f, Blue / 200.0f,
                                       CPointLights::FOGEFF_OFF, true, NULL);

                Red1 = Red1 * CTimeCycle::GetSpriteBrightness();
                Green1 = Green1 * CTimeCycle::GetSpriteBrightness();
                Blue1 = Blue1 * CTimeCycle::GetSpriteBrightness();
                Red2 = Red2 * CTimeCycle::GetSpriteBrightness();
                Green2 = Green2 * CTimeCycle::GetSpriteBrightness();
                Blue2 = Blue2 * CTimeCycle::GetSpriteBrightness();

                for (SirenNum = 0; SirenNum < 4; SirenNum++)
                {
                    SirenState = (CTimer::GetTimeInMilliseconds() + SirenNum * 64) >> 8;

                    SirenCoors = (SirenCoorsL * SirenNum + SirenCoorsR * (3.0f - SirenNum)) * (1.0f / 3.0f);
                    switch (SirenState & 3)
                    {
                    case 0:
                        CCoronas::RegisterCorona((u_native)this + 21 + SirenNum, this, Red1, Green1, Blue1, 255,
                                                 SirenCoors, 0.4f, TheCamera.LODDistMultiplier * 150.0f,
                                                 CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                                 CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF,
                                                 0.0f, false, 1.5f, false, 15.0f, false, true);
                        break;
                    case 2:
                        CCoronas::RegisterCorona((u_native)this + 21 + SirenNum, this, Red2, Green2, Blue2, 255,
                                                 SirenCoors, 0.4f, TheCamera.LODDistMultiplier * 150.0f,
                                                 CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                                 CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF,
                                                 0.0f, false, 1.5f, false, 15.0f, false, true);
                        break;
                    }
                }
            }
        }
        break;
    case MODEL_TAXI:
        if (m_nAutomobileFlags.bTaxiLight && MobileSettings::Get(MS_Visuals) >= 2)
        {
            CVector offset(0.0f, -0.4f, 0.95f);
            CVector posWld = GetMatrix() * offset;
            CCoronas::RegisterCorona((u_native)this + 17, this, CTimeCycle::GetSpriteBrightness() * 100.0f,
                                     CTimeCycle::GetSpriteBrightness() * 100.0f, 0, 255, offset, 0.8f,
                                     TheCamera.LODDistMultiplier * 150.0f, CCoronas::CORONATYPE_HEADLIGHT,
                                     CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF,
                                     CCoronas::TRAIL_OFF, 0.0f, false, 1.5f, false, 15.0f, false, true);
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, posWld, CVector(0.0f, 0.0f, 0.0f), 10.0f, 0.1f,
                                   0.1f, 0.05f, CPointLights::FOGEFF_OFF, true, NULL);
        }
        break;
    case MODEL_CABBIE:
        if (m_nAutomobileFlags.bTaxiLight)
        {
            CVector offset(0.0f, 0.0f, 0.85f);
            CVector posWld = GetMatrix() * offset;
            CCoronas::RegisterCorona((u_native)this + 17, this, CTimeCycle::GetSpriteBrightness() * 100.0f,
                                     CTimeCycle::GetSpriteBrightness() * 100.0f, 0, 255, offset, 0.8f,
                                     TheCamera.LODDistMultiplier * 150.0f, CCoronas::CORONATYPE_HEADLIGHT,
                                     CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF,
                                     CCoronas::TRAIL_OFF, 0.0f, false, 1.5f, false, 15.0f, false, true);
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, posWld, CVector(0.0f, 0.0f, 0.0f), 10.0f, 0.1f,
                                   0.1f, 0.05f, CPointLights::FOGEFF_OFF, true, NULL);
        }
        break;
    case MODEL_FBIRANCH:
        if (m_nVehicleFlags.bSirenOrAlarm)
        {
            CVector offset(0.0f, 1.2f, 0.5f);
            if ((CTimer::GetTimeInMilliseconds() & 256) &&
                DotProduct(GetMatrix().GetForward(), TheCamera.GetForward()) < 0.0f)
            {
                CCoronas::RegisterCorona((u_native)this + 21, this, 0, 0, 255, 255, offset, 0.4f,
                                         TheCamera.LODDistMultiplier * 150.0f, CCoronas::CORONATYPE_SHINYSTAR,
                                         CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF,
                                         CCoronas::TRAIL_OFF, 0.0f, false, 1.5f, false, 15.0f, false, true);
            }
        }
        break;
    }

    // the original compares the model index with -2 (no model has that index; why is unknown)
    if (GetModelIndex() != -2 && GetModelIndex() != MODEL_RHINO && GetModelIndex() != MODEL_RCBANDIT &&
        !m_nVehicleFlags.bIsRCVehicle && GetVehicleAppearance() != APR_HELI)
    {
        if (GetModelIndex() == MODEL_COMBINE || GetModelIndex() == MODEL_QUAD)
            DoVehicleLights(GetMatrix(), 0);
        else
            DoVehicleLights(GetMatrix(), 3);
    }

    if (this != FindPlayerVehicle(-1, false) || !TheCamera.GetLookingForwardFirstPerson())
    {
        if (m_nVehicleFlags.bIsRCVehicle && GetVehicleType() != VEHICLE_TYPE_CAR)
            CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_RCBARON);
        else
            CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_CAR);
    }

    CMatrix matrix;
    CVector posn;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CVector aWheelDirections[4];
    CVector aWheelSpeeds[4];
    CVector aWheelOffsets[4];

    if (GetModelIndex() == MODEL_RHINO)
        SetComponentRotation(m_aCarNodes[CAR_BONNET], ROT_AXIS_Z, GunOrientation, true);

    bool bIgnoreRearWheels = false;
    if (pHandling->mFlags & MF_IS_HELI)
        bIgnoreRearWheels = true;

    CVector vecFrontForward =
        Multiply3x3(GetMatrix(), CVector(-CMaths::Sin(m_fSteerAngle), CMaths::Cos(m_fSteerAngle), 0.0f));
    CVector vecRearForward = GetMatrix().GetForward();

    if (hFlagsLocal & HF_STEER_REARWHEELS)
    {
        vecFrontForward = GetMatrix().GetForward();
        vecRearForward =
            Multiply3x3(GetMatrix(), CVector(CMaths::Sin(m_fSteerAngle), CMaths::Cos(m_fSteerAngle), 0.0f));
    }
    else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER && m_f2ndSteerAngle != 0.0f)
    {
        vecRearForward =
            Multiply3x3(GetMatrix(), CVector(-CMaths::Sin(m_f2ndSteerAngle), CMaths::Cos(m_f2ndSteerAngle), 0.0f));
    }

    for (uint16 i = 0; i < 4; i++)
    {
        if (m_aWheelCounts[i] > 0.0f && (!bIgnoreRearWheels || i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL))
        {
            // through aWheelOffsets, as the line table shows: the difference on its own line (7714), the call on the
            // next with the argument at column 31
            aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL)
                m_aWheelAngularVelocity[i] = ProcessWheelRotation(
                    m_aWheelState[i], vecFrontForward, aWheelSpeeds[i],
                    pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f);
            else
                m_aWheelAngularVelocity[i] = ProcessWheelRotation(
                    m_aWheelState[i], vecRearForward, aWheelSpeeds[i],
                    pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f);

            m_aWheelPitchAngles[i] += m_aWheelAngularVelocity[i] * CTimer::GetTimeStep();
        }
    }

    int nFlags = 0;
    if (GetModelIndex() == MODEL_RHINO)
        nFlags = 7;

    UpdateWheelMatrix(CAR_WHEEL_RF, nFlags);

    UpdateWheelMatrix(CAR_WHEEL_LF, nFlags);

    UpdateWheelMatrix(CAR_WHEEL_RR, nFlags);

    UpdateWheelMatrix(CAR_WHEEL_LR, nFlags);

    if (m_aCarNodes[CAR_WHEEL_RM])
        UpdateWheelMatrix(CAR_WHEEL_RM, nFlags);

    if (m_aCarNodes[CAR_WHEEL_LM])
        UpdateWheelMatrix(CAR_WHEEL_LM, nFlags);

    if (GetModelIndex() != MODEL_RHINO)
    {
        ProcessSwingingDoor(CAR_DOOR_LF, FRONT_LEFT_DOOR);
        ProcessSwingingDoor(CAR_DOOR_RF, FRONT_RIGHT_DOOR);
        ProcessSwingingDoor(CAR_DOOR_LR, REAR_LEFT_DOOR);
        ProcessSwingingDoor(CAR_DOOR_RR, REAR_RIGHT_DOOR);
        ProcessSwingingDoor(CAR_BONNET, BONNET);
        ProcessSwingingDoor(CAR_BOOT, BOOT);

        for (int i = 0; i < 3; i++)
        {
            if (BouncingPanels[i].GetCompIndex() >= 0)
            {
                BouncingPanels[i].ProcessPanel(this, m_aCarNodes[BouncingPanels[i].GetCompIndex()], m_vecOldMoveSpeed,
                                               m_vecOldTurnSpeed, -1.0f, -1.0f);
            }
        }

        // the frame that swings (MODEL_FIRELA swings its CAR_MISC_B); a one-armed if, as the original's
        // DW_AT_const_value 21 shows (the speculated store's debug value is the one kept)
        uint32 nChassisComponent = CAR_CHASSIS;
        if (GetModelIndex() == MODEL_FIRELA)
            nChassisComponent = CAR_MISC_B;

        // state 1 is set by the constructor (HF_SWINGING_CHASSIS cars, MODEL_FIRELA) and a script command, not by Process
        // (DOOR_FLAG_KEEP_STATE)
        if (ChassisDoor.m_nDoorState == 1 && m_aCarNodes[nChassisComponent])
        {
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[nChassisComponent]), false);
            posn = matrix.GetTranslate();

            float orien[3] = {0.0f, 0.0f, 0.0f};
            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            ChassisDoor.Process(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset);
            orien[ChassisDoor.m_nAxis] = ChassisDoor.RetDoorAngle();

            matrix.SetRotate(orien[0], orien[1], orien[2]);

            if (GetModelIndex() == MODEL_FIRELA)
                matrix.RotateX(m_nSuspensionHydraulics * -0.0001f);

            matrix.Translate(posn);
            matrix.UpdateRW();
        }
    }

    m_vecOldMoveSpeed = m_vecMoveSpeed + m_vecMoveFriction;
    m_vecOldTurnSpeed = m_vecTurnSpeed + m_vecTurnFriction;

    // an if/else chain, not a switch (SimplifyCFG makes the jump table): the line table puts the first test at 7790:5
    // and the forklift's node test at 7880:10, each condition's start after `if(` and `else if(` at one tab. The
    // forklift's node load is at 7880:51, so its model test is about 15 characters longer than ours (spelling unknown)
    if (GetModelIndex() == MODEL_BFINJECT)
    {
        float fRotSpeed = 0.0f;
        if (GetGasPedal() != 0.0f)
            fRotSpeed = 0.5f;
        else
            fRotSpeed = 0.3f;

        fRotSpeed = CTimer::GetTimeStep() * fRotSpeed;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Y, fRotSpeed, false);
        SetComponentRotation(m_aCarNodes[CAR_MISC_E], ROT_AXIS_Y, fRotSpeed * 1.5f, false);

        static uint32 aBuggySuspensionComponents[3] = {CAR_MISC_B, CAR_MISC_C, CAR_MISC_D};
        CColModel &colModel = GetColModel();
        for (int i = 0; i < 2; i++)
        {
            if (m_aCarNodes[aBuggySuspensionComponents[i]])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[aBuggySuspensionComponents[i]]), false);
                posn = matrix.GetTranslate();
                float fSuspensionWidth = pColData->m_pLineArray[i * 2].m_vecStart.y - posn.y;
                float fSuspensionHeight =
                    m_aWheelSuspensionHeights[i * 2] -
                    (pColData->m_pLineArray[i * 2].m_vecStart.z - pHandling->fSuspensionUpperLimit);

                matrix.GetForward().z = fSuspensionHeight / fSuspensionWidth;
                matrix.UpdateRW();
            }
        }

        pModelInfo->GetWheelPosn(1, posn, false);
        SetTransmissionRotation(m_aCarNodes[aBuggySuspensionComponents[2]], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL],
                                m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], posn, false);
    }
    else if (GetModelIndex() == MODEL_DOZER)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, m_nSuspensionHydraulics * 0.0002f, true);
    }
    else if (GetModelIndex() == MODEL_CEMENT)
    {
        if (GetStatus() != STATUS_WRECKED)
        {
            SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, CEMENT_TILT_ANGLE, true);

            // the columns: `+` at 24 before the hydraulics at 32, the product with the multiplier at 94
            PropRotate += (0.5f + m_nSuspensionHydraulics / (float)DEFAULT_COLLISION_EXTENDLIMIT) *
                          CEMENT_ROT_SPEED_MULT * CTimer::GetTimeStep();
            SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_Y, PropRotate, true);
            SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, CEMENT_TILT_ANGLE, false);
        }
    }
    else if (GetModelIndex() == MODEL_PACKER)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, m_nSuspensionHydraulics * -0.0001f, true);
    }
    else if (GetModelIndex() == MODEL_TOWTRUCK)
    {
        float fRotAngle = TOWTRUCK_ROT_ANGLE * m_nSuspensionHydraulics / TOWTRUCK_HOIST_DOWN_LIMIT;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, fRotAngle, true);
        if (m_pVehicleBeingTowed)
        {
            fRotAngle *= -1.0f;
            CVector vecDelta, vecTemp;

            if (m_pVehicleBeingTowed->GetTowHitchPos(vecDelta, true, this) &&
                GetTowBarPos(vecTemp, true, m_pVehicleBeingTowed))
            {
                vecDelta -= vecTemp;
                float fTempDist = DotProduct(vecDelta, GetMatrix().GetForward());
                fRotAngle += CMaths::ASin(fTempDist / TOWTRUCK_WIRE_LENGTH);
                SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, fRotAngle, true);

                fTempDist = DotProduct(vecDelta, GetMatrix().GetRight());
                fTempDist = CMaths::ASin(-fTempDist / TOWTRUCK_WIRE_LENGTH);
                SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_Y, fTempDist, false);
            }
        }
        else
        {
            SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, -fRotAngle, true);
            if (BouncingPanels[0].GetCompIndex() == CAR_MISC_B)
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_MISC_B]), false);
                matrix.GetUp().y += BouncingPanels[0].m_vecBounceAngle.x;
                matrix.GetUp().x += BouncingPanels[0].m_vecBounceAngle.y;
                matrix.UpdateRW();
            }
        }
    }
    else if (GetModelIndex() == MODEL_TRACTOR)
    {
        float fRotAngle = TOWTRUCK_ROT_ANGLE * m_nSuspensionHydraulics / TOWTRUCK_HOIST_DOWN_LIMIT;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, fRotAngle, true);
    }
    else if (GetModelIndex() == MODEL_FORKLIFT && m_aCarNodes[CAR_MISC_A])
    {
        // GetModelIndex() (its inlined copy indexes the table with the model test's register)
        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
        RwFrame *pTempFrame = CClumpModelInfo::GetFrameFromId((RpClump *)pModelInfo->GetRwObject(), CAR_MISC_A);
        CVector vecMovedPos(*RwMatrixGetPos(RwFrameGetMatrix(pTempFrame)));
        vecMovedPos.z += m_nSuspensionHydraulics * 0.0006f;

        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_MISC_A]), false);
        matrix.SetTranslateOnly(vecMovedPos);
        matrix.UpdateRW();
    }
    else if (GetModelIndex() == MODEL_COMBINE)
    {
        float fRotCarbAngle = 0.0f;
        if (PropRotate > TWOPI)
            PropRotate -= TWOPI;

        // one line in the original: every compare of the clamp has one column (a macro), the store's column is
        // that of the second '=', and fRotCarbAngle's location is the new PropRotate up to the call
        fRotCarbAngle = PropRotate =
            PropRotate -
            MAX(0.0f, MIN(0.1f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()))) * CTimer::GetTimeStep();
        SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, fRotCarbAngle, true);

        CVector wheelPosn;
        pModelInfo->GetWheelPosn(0, wheelPosn, false);
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_MISC_A]), false);
        posn = matrix.GetTranslate();

        float fAveWheelZ =
            (m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] + m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL]) * 0.5f;
        float fDiffWheelZ = m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] - m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL];

        float fAngX = CMaths::ATan2(fAveWheelZ - wheelPosn.z, posn.y - wheelPosn.y);
        float fAngY = CMaths::ATan2(fDiffWheelZ, 2.0f * CMaths::Abs(wheelPosn.x));

        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, PI - fAngX, true);
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Y, fAngY, false);

        float fChassisRollAngle = 0.0f;
        if (GetMatrix().GetUp().z > 0.0f && !m_nGettingInFlags && !m_nGettingOutFlags)
        {
            fChassisRollAngle = CMaths::ASin(GetMatrix().GetRight().z);
            static float COMBINE_CHASSIS_ROLL_LIMIT = PI / 6.0f;
            if (fChassisRollAngle > COMBINE_CHASSIS_ROLL_LIMIT)
                fChassisRollAngle = COMBINE_CHASSIS_ROLL_LIMIT;
            else if (fChassisRollAngle < -COMBINE_CHASSIS_ROLL_LIMIT)
                fChassisRollAngle = -COMBINE_CHASSIS_ROLL_LIMIT;
        }

        static float COMBINE_CHASSIS_ROLL_SPEED = 0.95f;
        float fRate = CMaths::Pow(COMBINE_CHASSIS_ROLL_SPEED, CTimer::GetTimeStep());
        GunOrientation = fRate * GunOrientation + fChassisRollAngle * (1.0f - fRate);

        SetComponentRotation(m_aCarNodes[CAR_CHASSIS], ROT_AXIS_Y, GunOrientation, true);
    }
    else if (GetModelIndex() == MODEL_BANDITO || GetModelIndex() == MODEL_HOTKNIFE)
    {
        static uint32 aBanditoSuspensionComponents[4] = {CAR_MISC_A, CAR_MISC_C, CAR_MISC_B, CAR_MISC_D};
        CColModel &colModel = GetColModel();
        for (int i = 0; i < 4; i++)
        {
            if (m_aCarNodes[aBanditoSuspensionComponents[i]])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[aBanditoSuspensionComponents[i]]), false);
                posn = matrix.GetTranslate();
                float fSuspensionWidth = pColData->m_pLineArray[i].m_vecStart.x - posn.x;
                float fSuspensionHeight = m_aWheelSuspensionHeights[i] -
                                          (pColData->m_pLineArray[i].m_vecStart.z - pHandling->fSuspensionUpperLimit);

                matrix.GetRight().z = fSuspensionHeight / fSuspensionWidth;
                matrix.UpdateRW();
            }
        }

        float fRotSpeed = 0.0f;
        if (GetGasPedal() != 0.0f)
            fRotSpeed = 0.5f;
        else
            fRotSpeed = 0.3f;

        SetComponentRotation(m_aCarNodes[CAR_MISC_E], ROT_AXIS_Y, CTimer::GetTimeStep() * fRotSpeed, false);
    }
    else if (GetModelIndex() == MODEL_RHINO || GetModelIndex() == MODEL_SWATVAN)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Z, GunOrientation, true);
        SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, GunElevation, true);
    }
    else if (GetModelIndex() == MODEL_FIRETRUK)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, GunElevation, true);
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Z, GunOrientation, false);
    }
    else if (GetModelIndex() == MODEL_ZR350)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, PropRotate, true);
    }

    if (GetModelIndex() == MODEL_SANDKING || ((hFlagsLocal & (HF_HYDRAULICS_GEOMETRY | HF_HYDRAULICS_INSTALLED)) ==
                                                  (HF_HYDRAULICS_GEOMETRY | HF_HYDRAULICS_INSTALLED) &&
                                              GetVehicleType() != VEHICLE_TYPE_MONSTERTRUCK))
    {
        pModelInfo->GetWheelPosn(0, posn, false);
        SetTransmissionRotation(m_aCarNodes[CAR_MISC_A], m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL],
                                m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL], posn, true);
        pModelInfo->GetWheelPosn(1, posn, false);
        SetTransmissionRotation(m_aCarNodes[CAR_MISC_B], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL],
                                m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], posn, false);
    }
}

void CAutomobile::Render()
{
    CVehicleModelInfo *pModelInfo;

    DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 3000;

    UInt32 alphaTestRef = 1;
    RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTIONREF, &alphaTestRef);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)1);

    if (CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
    {
        RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_RR]));
        RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_LR]));

        RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_RF]));
        RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_LF]));

        if (m_aCarNodes[CAR_WHEEL_RM])
            RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_RM]));
        if (m_aCarNodes[CAR_WHEEL_LM])
            RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_LM]));
    }
    else
    {
        CVehicle::Render();
    }

    if (GetModelIndex() == MODEL_RHINO)
    {
        CColModel &rhinoCol = GetColModel();
        CCollisionData *pRhinoColData = rhinoCol.GetCollisionData();

        // the rhino's extra wheels (suspension lines 4-11): their ratios are kept in the rear doors' CDoor data, and
        // each is drawn by moving the rear wheel's frame there and back
        float aLineRatios[12];
        Door[REAR_LEFT_DOOR].GetExtraWheelPositions(aLineRatios[4], aLineRatios[5], aLineRatios[6], aLineRatios[7]);
        Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(aLineRatios[8], aLineRatios[9], aLineRatios[10], aLineRatios[11]);

        for (int nExtraWheel = 4; nExtraWheel < 12; nExtraWheel++)
        {
            float ratio = CMaths::Max(0.0f, aLineRatios[nExtraWheel] -
                                                (m_fLineLength[0] - m_fSuspensionLength[0]) / m_fLineLength[0]);
            CVector vecTempWheelOffset = ratio * pRhinoColData->m_pLineArray[nExtraWheel].m_vecEnd +
                                         (1.0f - ratio) * pRhinoColData->m_pLineArray[nExtraWheel].m_vecStart;

            if (nExtraWheel < 8)
            {
                vecTempWheelOffset -= CVector(*RwMatrixGetPos(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR])));
                RwMatrixTranslate(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR]), &vecTempWheelOffset,
                                  rwCOMBINEPOSTCONCAT);
                RwFrameUpdateObjects(m_aCarNodes[CAR_WHEEL_LR]);
                RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_LR]));
                vecTempWheelOffset *= -1.0f;
                RwMatrixTranslate(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR]), &vecTempWheelOffset,
                                  rwCOMBINEPOSTCONCAT);
            }
            else
            {
                vecTempWheelOffset -= CVector(*RwMatrixGetPos(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR])));
                RwMatrixTranslate(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR]), &vecTempWheelOffset,
                                  rwCOMBINEPOSTCONCAT);
                RwFrameUpdateObjects(m_aCarNodes[CAR_WHEEL_RR]);
                RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_RR]));
                vecTempWheelOffset *= -1.0f;
                RwMatrixTranslate(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR]), &vecTempWheelOffset,
                                  rwCOMBINEPOSTCONCAT);
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)alphaTestRef);

    if (GetModelIndex() != -2 && GetModelIndex() != MODEL_RHINO && GetModelIndex() != MODEL_RCBANDIT &&
        !m_nVehicleFlags.bIsRCVehicle && GetVehicleAppearance() != APR_HELI)
    {
        if (m_bLightOnFR)
        {
            DoHeadLightBeam(0, GetMatrix(), true);
        }

        if (m_bLightOnFL)
        {
            DoHeadLightBeam(0, GetMatrix(), false);
        }
    }
}

static RwTexture *pOldMatTexture;

void CAutomobile::CustomCarPlate_BeforeRenderingStart(CVehicleModelInfo *pModelInfo)
{
    if (pModelInfo->CustomCarPlatingAvailable())
    {
        RpMaterial *pMaterial = pModelInfo->GetCustomPlateMaterial();
        pOldMatTexture = RpMaterialGetTexture(pMaterial);
        RwTextureAddRef(pOldMatTexture);
        RpMaterialSetTexture(pMaterial, pCustomPlateTexture);
    }
}

void CAutomobile::CustomCarPlate_AfterRenderingStop(CVehicleModelInfo *pModelInfo)
{
    if (pModelInfo->CustomCarPlatingAvailable())
    {
        RpMaterial *pMaterial = pModelInfo->GetCustomPlateMaterial();
        RpMaterialSetTexture(pMaterial, pOldMatTexture);
        RwTextureDestroy(pOldMatTexture);
        pOldMatTexture = NULL;
    }
}

CColPoint aAutomobileColPoints[12];

// The TEST_CAR_LINE_COL_* values are inferred (0.1/0.3/0.2 from the literal pool, DEPTH_MULT assumed 1.0)
int32 CAutomobile::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    if (GetStatus() != STATUS_SIMPLE)
    {
        m_nVehicleFlags.bVehicleColProcessed = true;
    }

    // the DWARF puts everything from here on in a lexical block (from line 8155): a bare one
    {
        CColModel &ColModel = GetColModel();
        CCollisionData *pColData = ColModel.GetCollisionData();

        int32 nNoOfLines = pColData->m_nNoOfLines;
        int32 nNoOfCollisions = 0;
        int32 nNoOfWheelCollisions = 0;

        float aWheelRatios[12];
        float aOldWheelRatios[12];
        for (int i = 0; i < 4; i++)
        {
            aWheelRatios[i] = m_aWheelRatios[i];
            aOldWheelRatios[i] = m_aWheelRatios[i];
        }

        if (GetModelIndex() == MODEL_RHINO)
        {
            Door[REAR_LEFT_DOOR].GetExtraWheelPositions(aWheelRatios[4], aWheelRatios[5], aWheelRatios[6],
                                                        aWheelRatios[7]);
            Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(aWheelRatios[8], aWheelRatios[9], aWheelRatios[10],
                                                         aWheelRatios[11]);
            for (int e = 4; e < 12; e++)
            {
                aOldWheelRatios[e] = aWheelRatios[e];
            }
        }

        // bHalfSpeedCollision first: the flags load is at column 43, the first "||" after its 36 characters (and the line's
        // last "||", the branch, at column 103, fits "\tif (" and these names exactly).
        // The model test before the type test on line 8178 is picked by the code: written the other way round the "&&" is
        // folded into the flags test's branch and the compare becomes "(flags & 0x9000) == 0", whose zero-compare
        // heuristic lays the pEntity type tests out of line (8 bytes over on armv7, 4 on arm64: both builds pick this
        // order). The line table agrees: the original's type-and-model compare sequence is all at 8178:39, a single
        // location as this order gives (the "&&"), where the other order spreads it over the model "==" (#811)
        if (m_nPhysicalFlags.bHalfSpeedCollision || m_nPhysicalFlags.bSkipLineCol || pEntity->GetIsTypePed() ||
            (m_nModelIndex == -2 && pEntity->GetIsTypeVehicle()))
        {
            pColData->m_nNoOfLines = 0;
        }

        int32 nNoOfTris = -1;
        int32 nOtherNoOfTris = -1;
        if (m_pTowingVehicle == pEntity || m_pVehicleBeingTowed == pEntity)
        {
            nNoOfTris = pColData->m_nNoOfTriangles;
            pColData->m_nNoOfTriangles = 0;
            nOtherNoOfTris = pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles;
            pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles = 0;
        }

        if (GetStatus() == STATUS_GHOST)
        {
            nNoOfCollisions = 0;
        }
        else
        {
            nNoOfCollisions =
                CCollision::ProcessColModels(GetMatrix(), ColModel, pEntity->GetMatrix(), pEntity->GetColModel(),
                                             aColPoints, aAutomobileColPoints, aWheelRatios, false);
        }

        if (nOtherNoOfTris >= 0)
        {
            pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles = nOtherNoOfTris;
        }
        if (nNoOfTris >= 0)
        {
            pColData->m_nNoOfTriangles = nNoOfTris;
        }

        if (pColData->m_nNoOfLines == 0)
        {
            pColData->m_nNoOfLines = nNoOfLines;
        }
        else
        {
            for (int32 i = 0; i < 4; i++)
            {
                if (aWheelRatios[i] < 1.0f && aWheelRatios[i] < m_aWheelRatios[i])
                {
                    m_aWheelRatios[i] = aWheelRatios[i];
                    m_aWheelColPoints[i] = aAutomobileColPoints[i];
                    nNoOfWheelCollisions++;

                    m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                    if (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject())
                    {
                        m_aGroundPhysicalPtrs[i] = (CPhysical *)pEntity;
                        REGREF(pEntity, (CEntity **)&m_aGroundPhysicalPtrs[i]);
                        m_aGroundOffsets[i] = m_aWheelColPoints[i].GetPosition() - pEntity->GetPosition();

                        if (pEntity->GetIsTypeVehicle())
                        {
                            m_storedCollisionLighting[i] = ((CVehicle *)pEntity)->m_storedCollisionLighting[i];
                        }
                    }

                    m_LastMaterialToHaveBeenStandingOn = m_aWheelColPoints[i].GetSurfaceTypeB();

                    if (pEntity->GetIsTypeBuilding())
                    {
                        pEntityWeAreOnForVisibilityCheck = pEntity;
                        m_nFlags.bTunnel = pEntity->m_nFlags.bTunnel;
                        m_nFlags.bTunnelTransition = pEntity->m_nFlags.bTunnelTransition;
                    }
                }
            }

            if (GetModelIndex() == MODEL_RHINO)
            {
                for (int f = 4; f < 12; f++)
                {
                    aWheelRatios[f] = CMaths::Min(aWheelRatios[f], aOldWheelRatios[f]);
                }
                Door[REAR_LEFT_DOOR].SetExtraWheelPositions(aWheelRatios[4], aWheelRatios[5], aWheelRatios[6],
                                                            aWheelRatios[7]);
                Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(aWheelRatios[8], aWheelRatios[9], aWheelRatios[10],
                                                             aWheelRatios[11]);
            }
        }

        if (GetModelIndex() == MODEL_FORKLIFT && nNoOfCollisions > 0 &&
            (pEntity->GetIsTypeObject() && m_nSuspensionHydraulics == 0 && m_nOldSuspensionHydraulics == 0))
        {
            for (int i = 0; i < nNoOfCollisions; i++)
            {
                if (aColPoints[i].GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
                {
                    // the original skips i-- when nothing is moved, and line 8312 holds both the compare (column 9) and a
                    // "- 1" (column 29); the decrement itself leaves no code of its own
                    if (i < nNoOfCollisions - 1)
                    {
                        for (int j = i; j < nNoOfCollisions - 1; j++)
                        {
                            aColPoints[j] = aColPoints[j + 1];
                        }
                        i--;
                    }
                    nNoOfCollisions--;
                }
            }
        }

        if (nNoOfCollisions > 0 || nNoOfWheelCollisions > 0)
        {
            AddCollisionRecord(pEntity);
            if (!pEntity->GetIsTypeBuilding())
            {
                ((CPhysical *)pEntity)->AddCollisionRecord(this);
            }

            if (nNoOfCollisions > 0)
            {
                if (pEntity->GetIsTypeBuilding() ||
                    (pEntity->GetIsTypeObject() && ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass))
                {
                    SetHasHitWall(true);
                }
            }
        }

        if (nNoOfWheelCollisions > 0 && pEntity->GetIsTypeBuilding() && pHandling->fSuspensionHighSpdComDamp > 0.0f)
        {
            // static: the DWARF has these at the function's scope with no location, where LLVM 5 puts a block's static
            // locals (an automatic one would be in its block); as locals their four allocas change mem2reg's processing
            // order, and nNoOfTris/nOtherNoOfTris's phis then need the declarations swapped against the DWARF's lines
            static float TEST_CAR_LINE_COL_MIN_CHANGE = 0.1f;
            static float TEST_CAR_LINE_COL_SUB_CHANGE = 0.3f;
            static float TEST_CAR_LINE_COL_MAX_CHANGE = 0.2f;
            static float TEST_CAR_LINE_COL_DEPTH_MULT = 1.0f;

            for (int32 i = 0; i < 4; i++)
            {
                float oldRatio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                oldRatio = oldRatio + (1.0f - oldRatio) * m_aRatioHistory[i];
                oldRatio = MIN(aOldWheelRatios[i], oldRatio);

                if ((oldRatio - m_aWheelRatios[i]) * m_fLineLength[i] > TEST_CAR_LINE_COL_MIN_CHANGE &&
                    Damage.GetWheelStatus(i) == DT_WHEEL_INTACT &&
                    g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[i].GetSurfaceTypeB()) != ADHESION_GROUP_SAND &&
                    m_aWheelColPoints[i].GetSurfaceTypeB() != SURFACE_TYPE_RAILTRACK)
                {
                    aColPoints[nNoOfCollisions] = m_aWheelColPoints[i];

                    float fChange =
                        MIN((oldRatio - m_aWheelRatios[i]) * m_fLineLength[i], TEST_CAR_LINE_COL_MAX_CHANGE);
                    fChange *= CMaths::Abs(DotProduct(aColPoints[nNoOfCollisions].GetNormal(), GetMatrix().GetUp())) *
                               MIN(CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())),
                                   TEST_CAR_LINE_COL_SUB_CHANGE) /
                               TEST_CAR_LINE_COL_SUB_CHANGE;
                    aColPoints[nNoOfCollisions].SetDepth(TEST_CAR_LINE_COL_DEPTH_MULT *
                                                         pHandling->fSuspensionHighSpdComDamp * fChange);

                    switch (i)
                    {
                    case FRONT_LEFT_WHEEL:
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_FRONTLEFTWHEEL);
                        break;
                    case REAR_LEFT_WHEEL:
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_REARLEFTWHEEL);
                        break;
                    case FRONT_RIGHT_WHEEL:
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_FRONTRIGHTWHEEL);
                        break;
                    default:
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_REARRIGHTWHEEL);
                        break;
                    }

                    aColPoints[nNoOfCollisions].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                    aColPoints[nNoOfCollisions].SetSurfaceTypeB(SURFACE_TYPE_WHEELBASE);

                    // aColPoints holds 32 (CPhysical::ProcessCollisionSectorList's static array)
                    if (nNoOfCollisions < 31)
                    {
                        nNoOfCollisions++;
                    }
                }
            }
        }

        return nNoOfCollisions;
    }
}

static TweakFloat CAR_STEER_SMOOTH_RATE = 0.2f;

// The gas-pedal direction checks (lines 8529/8533) are after the whole if/else-if chain, bForceBrake included (their
// column 6 is depth 1, and the original keeps &m_fGasPedal live from the force-brake path on); `ABS` at 8455 (no
// inlined CMaths::Abs there, and its '<' is 12 columns after the call) and `this->pDriver` (its column) follow the
// line table.
void CAutomobile::ProcessControlInputs(uint8 CtrlNum)
{
    float Forwardness;
    float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
    bool bForceBrake = false;

    if (pDriver && !pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT) &&
        (pDriver->GetPedState() == PED_ARRESTED ||
         pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT) ||
         pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_QUICK_BE_DRAGGED_OUT) ||
         pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN) ||
         CPad::GetPad(CtrlNum)->GetExitVehicle()))
    {
        SetIsHandbrakeOn(true);
        bForceBrake = true;
    }
    else
    {
        SetIsHandbrakeOn(CPad::GetPad(CtrlNum)->GetHandBrake() != 0);
    }

    fSteer += (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / 128.0f - fSteer) * CAR_STEER_SMOOTH_RATE *
              CTimer::GetTimeStep();

    fSteer += GetNewSteeringAmt();

    fSteer = CMaths::Clamp(fSteer, -1.0f, 1.0f);

    Forwardness = (CPad::GetPad(CtrlNum)->GetAccelerate() - CPad::GetPad(CtrlNum)->GetBrake()) / 255.0f;

    if (Forwardness == 0.0f && pDriver && pDriver->GetPedIntelligence()->GetTaskActiveSimplest() &&
        pDriver->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY &&
        TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON_FROMCAR)
    {
        Forwardness =
            (CPad::GetPad(CtrlNum)->NewState.RightShoulder2 - CPad::GetPad(CtrlNum)->NewState.LeftShoulder2) / 255.0f;
    }

    if (m_nModelIndex == -2 && Forwardness < 0.0f)
    {
        Forwardness *= 0.3f;
    }

    if (!m_nVehicleFlags.bEngineOn && m_nVehicleFlags.bIsDrowning)
    {
        Forwardness = 0.0f;
    }

    if (bForceBrake)
    {
        SetBrakePedal(1.0f);
        SetGasPedal(0.0f);
    }
    else if (ABS(fSpeed) < 0.01f)
    {
        if (CPad::GetPad(CtrlNum)->GetAccelerate() > 150 && CPad::GetPad(CtrlNum)->GetBrake() > 150)
        {
            SetGasPedal(CPad::GetPad(CtrlNum)->GetAccelerate() / 255.0f);
            SetBrakePedal(CPad::GetPad(CtrlNum)->GetBrake() / 255.0f);
            nBrakesOn = 1;
        }
        else
        {
            // gas first: arm64 tail-merges this block with the two other `SetGasPedal(Forwardness);
            // SetBrakePedal(0.0f);` ones
            SetGasPedal(Forwardness);
            SetBrakePedal(0.0f);
        }
    }
    else
    {
        if (fSpeed >= 0.0f)
        {
            if (Forwardness >= 0.0f)
            {
                SetGasPedal(Forwardness);
                SetBrakePedal(0.0f);
            }
            else
            {
                SetGasPedal(0.0f);
                SetBrakePedal(-Forwardness);
            }
        }
        else
        {
            if (Forwardness >= 0.0f)
            {
                if (GetGasPedal() > 0.5f && fSpeed > -0.15f)
                {
                    SetGasPedal(Forwardness);
                    SetBrakePedal(0.0f);
                }
                else
                {
                    SetGasPedal(0.0f);
                    SetBrakePedal(Forwardness);
                }
            }
            else
            {
                SetGasPedal(Forwardness);
                SetBrakePedal(0.0f);
            }
        }
    }

    if (GetGasPedal() > 0.0f && this->pDriver &&
        !CGameLogic::IsPlayerAllowedToGoInThisDirection((CPlayerPed *)pDriver, GetMatrix().GetForward(), 0.0f))
    {
        SetGasPedal(0.0f);
    }
    if (GetGasPedal() < 0.0f && this->pDriver &&
        !CGameLogic::IsPlayerAllowedToGoInThisDirection((CPlayerPed *)pDriver, GetMatrix().GetForward() * -1.0f, 0.0f))
    {
        SetGasPedal(0.0f);
    }

    SetSteerAngle(fSteer * (pHandling->fSteeringLock * PI / 180.0f));

    if (pHandling->hFlags & HF_HANDBRAKE_REARWHEELSTEER)
    {
        // Both 0.9f: the original's two arms multiply by one 0.9 constant, and (1.0f-TURN) gives the 0.100000024f it
        // subtracts (a vmul by its negation only after instruction selection). Reassociate would give an added negative
        // product the mul's location, and the fadd/fmadd is at the '-'s column. Static: the DWARF has both at the
        // function's scope with no location, in a static's attribute order
        static float HB_REARSTEER_TURN_FRAC = 0.9f;
        static float HB_REARSTEER_RETURN_FRAC = 0.9f;

        // The two getters leave no inlined copy here, in the original or in ours (every row and location is the same
        // with or without them), but they're the only reads that give the original's code, and both are real methods
        // (GetIsHandbrakeOn() is inlined elsewhere in this file, GetSteerAngle() in CPlane::ProcessControlInputs). The
        // original's select is select(icmp ne (flags & 32), 0), then, else), so it forms in the SimplifyCFG
        // right after inlining, before the next instcombine inverts the branch's one-use compare. That takes
        // GetIsHandbrakeOn(), which hides the test from the first instcombine, and GetSteerAngle(), whose load EarlyCSE
        // forwards from SetSteerAngle()'s store: both go through CVehicle. Reading the bitfield or m_fSteerAngle
        // directly gives the inverted select; arm64's code is the same either way
        if (GetIsHandbrakeOn())
            Set2ndSteerAngle(HB_REARSTEER_TURN_FRAC * Get2ndSteerAngle() -
                             (1.0f - HB_REARSTEER_TURN_FRAC) * GetSteerAngle());
        else
            Set2ndSteerAngle(HB_REARSTEER_RETURN_FRAC * Get2ndSteerAngle());
    }

    if (m_nVehicleFlags.bComedyControls)
    {
        UInt16 RandNum = CGeneral::GetRandomNumber() % 10;

        // 0 normal, 1 drifting one way (the steering angle creeps up), 2 the other; each step can switch at random
        switch (ComedyControlsState)
        {
        case 0:
            if (RandNum < 2)
            {
                ComedyControlsState = 1;
            }
            else if (RandNum < 4)
            {
                ComedyControlsState = 2;
            }
            break;
        case 1:
            m_fSteerAngle += 0.05f;
            if (RandNum < 2)
            {
                ComedyControlsState = 0;
            }
            break;
        case 2:
            m_fSteerAngle -= 0.05f;
            if (RandNum < 2)
            {
                ComedyControlsState = 0;
            }
            break;
        }
    }
    else
    {
        ComedyControlsState = 0;
    }

    if ((CPad::GetPad(0)->DisablePlayerControls && CGameLogic::SkipState != CGameLogic::SK_FADEOUT) ||
        CPad::GetPad(0)->bApplyBrakes)
    {
        SetBrakePedal(1.0f);
        SetIsHandbrakeOn(true);
        SetGasPedal(0.0f);

        FindPlayerPed(-1)->KeepAreaAroundPlayerClear();

        float Speed = m_vecMoveSpeed.Magnitude();
        if (Speed > 0.28f)
        {
            SetMoveSpeed(m_vecMoveSpeed * (0.28f / Speed));
        }
    }

    if (m_nVehicleFlags.bEngineBroken)
    {
        SetBrakePedal(0.05f);
        SetIsHandbrakeOn(false);
        SetGasPedal(0.0f);
    }

    // Declared here in the original (line 8638, no location); nothing shows what it was set to, if anything
    float fSteerAngle;
}

Bool8 CAutomobile::GetAllWheelsOffGround() const
{
    return m_nDriveWheelsOnGround == 0;
}

void CAutomobile::DebugCode()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    if ((FindPlayerVehicle(-1, false) == this && CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle == NULL) ||
        CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle == this)
    {
        int32 nHandlingIndex = pModelInfo->GetHandlingId();

        tHandlingData *pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

        m_fMass = pHandling->fMass;
        m_fTurnMass = pHandling->fTurnMass;
        m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

        if (pHandling->fDragCoeff > 0.01f)
        {
            m_fAirResistance = pHandling->fDragCoeff * 0.5f / GAME_AIR_RESISTANCE_MASS;
        }
        else
        {
            m_fAirResistance = pHandling->fDragCoeff;
        }
    }
}

void CAutomobile::BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
    {
        return;
    }

    if (pCulprit == FindPlayerPed(-1) || pCulprit == FindPlayerVehicle(-1, false))
    {
        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 20;
        CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 10.0f;
        CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % 6000 + 4000);
    }

    if (GetModelIndex() == MODEL_VCNMAV)
    {
        CWanted::bUseNewsHeliInAdditionToPolice = false;
    }

    m_vecMoveSpeed.z += 0.13f;

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;
    m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    Damage.FuckCarCompletely(false);

    // m_nModelIndex, not GetModelIndex(): the DWARF has no inlined GetModelIndex here (and the original loads it with
    // ldrh)
    if (m_nModelIndex != MODEL_RCBANDIT && m_nModelIndex != MODEL_RCTIGER)
    {
        SetBumperDamage(FRONT_BUMPER, false);
        SetBumperDamage(REAR_BUMPER, false);

        SetDoorDamage(BONNET, false);
        SetDoorDamage(BOOT, false);

        SetDoorDamage(FRONT_LEFT_DOOR, false);
        SetDoorDamage(FRONT_RIGHT_DOOR, false);
        SetDoorDamage(REAR_LEFT_DOOR, false);
        SetDoorDamage(REAR_RIGHT_DOOR, false);

        SpawnFlyingComponent(CAR_WHEEL_LF, CG_WHEEL);

        RpAtomic *pCurrentAtomic = NULL;
        // passed through ppAtomicData: the DWARF has it in the call's argument register (r2)
        RpAtomic **ppAtomicData = &pCurrentAtomic;

        RwFrameForAllObjects(m_aCarNodes[CAR_WHEEL_LF], GetCurrentAtomicObjectCB, ppAtomicData);
        if (pCurrentAtomic)
        {
            RpAtomicSetFlags(pCurrentAtomic, 0);
        }
    }

    m_nHealth = 0.0f;
    DelayedExplosion = 0;
    BombOnBoard = 0;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    CVector Temp;

    KillPedsInVehicle();
    KillPedsGettingInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nAutomobileFlags.bTaxiLight = false;

    if (m_nVehicleFlags.bIsAmbulanceOnDuty)
    {
        m_nVehicleFlags.bIsAmbulanceOnDuty = false;
        CCarCtrl::NumAmbulancesOnDuty--;
    }

    if (m_nVehicleFlags.bIsFireTruckOnDuty)
    {
        m_nVehicleFlags.bIsFireTruckOnDuty = false;
        CCarCtrl::NumFireTrucksOnDuty--;
    }

    ChangeLawEnforcerState(false);

    gFireManager.StartFire(this, pCulprit, 0.8f, true, 7000, 0);

    CDarkel::RegisterCarBlownUpByPlayer(this, 0);

    CVector vecExplosionPos = GetPosition();
    // initialised at its declaration: the DWARF lists fOffsetRange first among the locals (first DBG_VALUE)
    float fOffsetRange = 0.1f;
    if (GetVehicleType() == VEHICLE_TYPE_CAR || GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        fOffsetRange = 0.75f;

    vecExplosionPos += CGeneral::GetRandomNumberInRange(-fOffsetRange, fOffsetRange) *
                       GetColModel().GetBoundBoxMax().x * GetMatrix().GetRight();
    vecExplosionPos += CGeneral::GetRandomNumberInRange(-fOffsetRange, fOffsetRange) *
                       GetColModel().GetBoundBoxMax().y * GetMatrix().GetForward();
    vecExplosionPos.z -= CGeneral::GetRandomNumberInRange(0.5f, 1.5f) * GetColModel().GetBoundBoxMax().z;

    if (m_nModelIndex == MODEL_RCTIGER || m_nModelIndex == MODEL_RCBANDIT)
    {
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_CAR_QUICK, vecExplosionPos, 0, true, -1.0f, bInACutscene);
    }
    else
    {
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_CAR, vecExplosionPos, 0, true, -1.0f, bInACutscene);
    }
}

void CAutomobile::BlowUpCarCutSceneNoExtras(bool bDontShakeCam, bool bDontSpawnStuff, bool bNoExplosion,
                                            bool bMakeSound)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
    {
        return;
    }

    if (GetVehicleType() == VEHICLE_TYPE_PLANE && GetStatus() != STATUS_PLAYER)
    {
        switch (AutoPilot.Mission)
        {
        case CAutoPilot::MISSION_PLANE_FLYTOCOORS:
        case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER:
        case CAutoPilot::MISSION_PLANE_FLYINDIRECTION:
        case CAutoPilot::MISSION_PLANE_FOLLOW_ENTITY:
        case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE:
        case CAutoPilot::MISSION_PLANE_DOG_FIGHT_ENTITY:
        case CAutoPilot::MISSION_PLANE_DOG_FIGHT_PLAYER:
            AutoPilot.Mission = CAutoPilot::MISSION_PLANE_CRASH_AND_BURN;
            return;
        }
    }

    if (GetModelIndex() == MODEL_VCNMAV)
    {
        CWanted::bUseNewsHeliInAdditionToPolice = false;
    }

    if (!bNoExplosion)
    {
        m_vecMoveSpeed.z += 0.13f;
    }

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;
    m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    if (bNoExplosion)
    {
        Damage.FuckCarCompletely(true);
    }
    else
    {
        Damage.FuckCarCompletely(false);
    }

    if (m_nModelIndex != MODEL_RCBANDIT)
    {
        SetBumperDamage(FRONT_BUMPER, bDontSpawnStuff);
        SetBumperDamage(REAR_BUMPER, bDontSpawnStuff);

        SetDoorDamage(BONNET, bDontSpawnStuff);
        SetDoorDamage(BOOT, bDontSpawnStuff);

        SetDoorDamage(FRONT_LEFT_DOOR, bDontSpawnStuff);
        SetDoorDamage(FRONT_RIGHT_DOOR, bDontSpawnStuff);
        SetDoorDamage(REAR_LEFT_DOOR, bDontSpawnStuff);
        SetDoorDamage(REAR_RIGHT_DOOR, bDontSpawnStuff);

        if (!bDontSpawnStuff)
        {
            SpawnFlyingComponent(CAR_WHEEL_LF, CG_WHEEL);
        }

        RpAtomic *pCurrentAtomic = NULL;
        RpAtomic **ppAtomicData;

        if (!bNoExplosion)
        {
            RwFrameForAllObjects(m_aCarNodes[CAR_WHEEL_LF], GetCurrentAtomicObjectCB, &pCurrentAtomic);
            if (pCurrentAtomic)
            {
                RpAtomicSetFlags(pCurrentAtomic, 0);
            }
        }
    }

    m_nHealth = 0.0f;
    DelayedExplosion = 0;
    BombOnBoard = 0;

    if (!bDontShakeCam)
    {
        TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);
    }

    // Temp is unused; assigning it lets the position address be shared with AddExplosion's
    CVector Temp = GetPosition();

    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nAutomobileFlags.bTaxiLight = false;

    if (m_nVehicleFlags.bIsAmbulanceOnDuty)
    {
        m_nVehicleFlags.bIsAmbulanceOnDuty = false;
        CCarCtrl::NumAmbulancesOnDuty--;
    }

    if (m_nVehicleFlags.bIsFireTruckOnDuty)
    {
        m_nVehicleFlags.bIsFireTruckOnDuty = false;
        CCarCtrl::NumFireTrucksOnDuty--;
    }

    ChangeLawEnforcerState(false);

    if (!bNoExplosion)
    {
        CDarkel::RegisterCarBlownUpByPlayer(this, 0);

        gFireManager.StartFire(this, NULL, 0.8f, true, 7000, 0);
        CExplosion::AddExplosion(this, NULL, EXP_TYPE_MOLOTOV, GetPosition(), 0, bMakeSound, -1.0f, false);
    }
}

void CAutomobile::RemoveRefsToVehicle(CEntity *pEntity)
{
    for (int32 i = 0; i < 4; i++)
    {
        if (m_aGroundPhysicalPtrs[i] == pEntity)
        {
            m_aGroundPhysicalPtrs[i] = NULL;
        }
    }
}

bool CAutomobile::SetUpWheelColModel(CColModel *pColModel)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = GetColModel();
    CCollisionData *pColData;
    CCollisionData *pColData2 = pColModel->GetCollisionData();

    if (GetModelIndex() == MODEL_TRACTOR || GetModelIndex() == MODEL_COMBINE || GetModelIndex() == MODEL_KART)
    {
        return false;
    }

    pColModel->GetBoundSphere() = colModel.GetBoundSphere();
    pColModel->GetBoundBox() = colModel.GetBoundBox();

    CMatrix matrix;

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LF]), false);
    pColData2->m_pSphereArray[0].Set(pModelInfo->m_wheelScale * 0.5f, matrix.GetTranslate(), SURFACE_TYPE_RUBBER,
                                     COLPOINT_PIECETYPE_FRONTLEFTWHEEL, 255);

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR]), false);
    pColData2->m_pSphereArray[1].Set(pModelInfo->m_wheelScaleRear * 0.5f, matrix.GetTranslate(), SURFACE_TYPE_RUBBER,
                                     COLPOINT_PIECETYPE_REARLEFTWHEEL, 255);

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RF]), false);
    pColData2->m_pSphereArray[2].Set(pModelInfo->m_wheelScale * 0.5f, matrix.GetTranslate(), SURFACE_TYPE_RUBBER,
                                     COLPOINT_PIECETYPE_FRONTRIGHTWHEEL, 255);

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR]), false);
    pColData2->m_pSphereArray[3].Set(pModelInfo->m_wheelScaleRear * 0.5f, matrix.GetTranslate(), SURFACE_TYPE_RUBBER,
                                     COLPOINT_PIECETYPE_REARRIGHTWHEEL, 255);

    if (m_aCarNodes[CAR_WHEEL_LM] && m_aCarNodes[CAR_WHEEL_RM])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LM]), false);
        pColData2->m_pSphereArray[4].Set(pModelInfo->m_wheelScaleRear * 0.5f, matrix.GetTranslate(),
                                         SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARLEFTWHEEL, 255);

        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RM]), false);
        pColData2->m_pSphereArray[5].Set(pModelInfo->m_wheelScaleRear * 0.5f, matrix.GetTranslate(),
                                         SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARRIGHTWHEEL, 255);

        pColData2->m_nNoOfSpheres = 6;
    }
    else
    {
        pColData2->m_nNoOfSpheres = 4;
    }

    return true;
}

float fBurstForceMult = 0.03f;

bool CAutomobile::BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
{
    if (GetModelIndex() == MODEL_RHINO)
        return false;

    if (m_nVehicleFlags.bTyresDontBurst || m_nPhysicalFlags.bRenderScorched)
        return false;

    switch (nWheelPieceType)
    {
    case COLPOINT_PIECETYPE_FRONTLEFTWHEEL:
        nWheelPieceType = FRONT_LEFT_WHEEL;
        break;
    case COLPOINT_PIECETYPE_FRONTRIGHTWHEEL:
        nWheelPieceType = FRONT_RIGHT_WHEEL;
        break;
    case COLPOINT_PIECETYPE_REARLEFTWHEEL:
        nWheelPieceType = REAR_LEFT_WHEEL;
        break;
    case COLPOINT_PIECETYPE_REARRIGHTWHEEL:
        nWheelPieceType = REAR_RIGHT_WHEEL;
        break;
    }

    if (Damage.GetWheelStatus(nWheelPieceType) == DT_WHEEL_INTACT)
    {
        Damage.SetWheelStatus(nWheelPieceType, DT_WHEEL_BURST);

        CStats::IncrementStat(TYRES_POPPED, 1.0f);

        m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TYRE_BURST, 0.0f);

        if (GetStatus() == STATUS_SIMPLE)
        {
            CCarCtrl::SwitchVehicleToRealPhysics(this);
        }

        if (bApplyForce)
        {
            ApplyMoveForce(CGeneral::GetRandomNumberInRange(-fBurstForceMult, fBurstForceMult) * m_fMass *
                           GetMatrix().GetRight());
            ApplyTurnForce(CGeneral::GetRandomNumberInRange(-fBurstForceMult, fBurstForceMult) * m_fTurnMass *
                               GetMatrix().GetRight(),
                           GetMatrix().GetForward());
            m_nNoOfStaticFrames = 0;
        }
        return true;
    }

    return false;
}

void CAutomobile::Fix()
{
    Damage.ResetDamageStatus();

    if (pHandling->mFlags & MF_NO_DOORS)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);
    }

    m_nVehicleFlags.bIsDamaged = false;

    RpClumpForAllAtomics((RpClump *)m_pRwObject, CVehicleModelInfo::HideAllComponentsAtomicCB,
                         (void *)VEHICLE_ATOMIC_DAMAGED);

    for (int32 i = CAR_DOOR_RF; i < MAX_CAR_NODES; i++)
    {
        if (m_aCarNodes[i])
        {
            CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[i]), false);
            matrix.SetTranslate(matrix.GetTranslate());
            matrix.UpdateRW();
        }
    }

    Damage.SetWheelStatus(FRONT_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_RIGHT_WHEEL, DT_WHEEL_INTACT);

    for (int i = 0; i < 3; i++)
    {
        BouncingPanels[i].m_nComponentIndex = -1;
    }
}

void CAutomobile::FixTyre(eWheels tyre)
{
    Damage.SetWheelStatus(tyre, DT_WHEEL_INTACT);
}

void CAutomobile::FixDoor(int32 index, eDoors iDoor)
{
    if (pHandling->mFlags & MF_NO_DOORS)
    {
        return;
    }

    Door[iDoor].Open(0.0f);
    Damage.SetDoorStatus(iDoor, DT_DOOR_INTACT);

    if (m_aCarNodes[index])
    {
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_OK);

        CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
        matrix.SetTranslate(matrix.GetTranslate());
        matrix.UpdateRW();
    }
}

void CAutomobile::PopDoor(int32 index, eDoors iDoor, bool bSpawnStuff)
{
    uint8 Status = Damage.GetDoorStatus(iDoor);

    if (Status == DT_DOOR_MISSING)
    {
        return;
    }

    if (bSpawnStuff)
    {
        // the original compares the frame index with eDoors values
        switch (index)
        {
        case BOOT:
            SpawnFlyingComponent(index, CG_BOOT);
            break;
        case BONNET:
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER,
                                               SpawnFlyingComponent(index, CG_BONNET));
            break;
        default:
            SpawnFlyingComponent(index, CG_DOOR);
            break;
        }
    }

    Damage.SetDoorStatus(iDoor, DT_DOOR_MISSING);
    SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
}

void CAutomobile::FixPanel(int32 index, ePanels iPanel)
{
    Damage.SetPanelStatus(iPanel, DT_PANEL_INTACT);

    for (int i = 0; i < 3; i++)
    {
        if (BouncingPanels[i].m_nComponentIndex == index)
        {
            BouncingPanels[i].m_nComponentIndex = -1;
        }
    }

    if (m_aCarNodes[index])
    {
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_OK);

        CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
        matrix.SetTranslate(matrix.GetTranslate());
        matrix.UpdateRW();
    }
}

void CAutomobile::PopPanel(int32 index, ePanels iPanel, bool bSpawnStuff)
{
    uint8 Status = Damage.GetPanelStatus(iPanel);

    if (Status == DT_PANEL_MISSING)
    {
        return;
    }

    if (bSpawnStuff)
    {
        // the original compares the frame index with ePanels values
        if (index == FRONT_BUMPER || index == REAR_BUMPER)
        {
            SpawnFlyingComponent(index, CG_BUMPER);
        }
        else
        {
            SpawnFlyingComponent(index, CG_PANEL);
        }
    }

    Damage.SetPanelStatus(iPanel, DT_PANEL_MISSING);
    SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
}

void CAutomobile::SetupDamageAfterLoad()
{
    if (m_aCarNodes[CAR_BUMPFRONT])
        SetBumperDamage(FRONT_BUMPER, false);
    if (m_aCarNodes[CAR_BONNET])
        SetDoorDamage(BONNET, false);
    if (m_aCarNodes[CAR_BUMPREAR])
        SetBumperDamage(REAR_BUMPER, false);
    if (m_aCarNodes[CAR_BOOT])
        SetDoorDamage(BOOT, false);
    if (m_aCarNodes[CAR_DOOR_LF])
        SetDoorDamage(FRONT_LEFT_DOOR, false);
    if (m_aCarNodes[CAR_DOOR_RF])
        SetDoorDamage(FRONT_RIGHT_DOOR, false);
    if (m_aCarNodes[CAR_DOOR_LR])
        SetDoorDamage(REAR_LEFT_DOOR, false);
    if (m_aCarNodes[CAR_DOOR_RR])
        SetDoorDamage(REAR_RIGHT_DOOR, false);
    if (m_aCarNodes[CAR_WING_LF])
        SetPanelDamage(FRONT_LEFT_PANEL, false);
    if (m_aCarNodes[CAR_WING_RF])
        SetPanelDamage(FRONT_RIGHT_PANEL, false);
}

void CAutomobile::SetTaxiLight(bool State)
{
    m_nAutomobileFlags.bTaxiLight = State;
}

void CAutomobile::SetAllTaxiLights(bool State)
{
    m_sAllTaxiLights = State;
}

void CAutomobile::PlayCarHorn()
{
    UInt32 r;

    if (IsAlarmActivated())
    {
        return;
    }

    if (m_cHorn != 0)
    {
        return;
    }

    if (m_NoHornCount)
    {
        m_NoHornCount--;
        return;
    }

    m_NoHornCount = (CGeneral::GetRandomNumber() & 127) + 150;

    r = m_NoHornCount & 7;

    if (r < 2)
    {
        m_cHorn = 45;
    }
    else if (r < 4)
    {
        if (pDriver && AutoPilot.SlowingDownForCar)
        {
            pDriver->Say(CONTEXT_GLOBAL_BLOCKED, 0, 1.0f, false, false, false);
        }
        m_cHorn = 45;
    }
    else
    {
        if (pDriver)
        {
            pDriver->Say(CONTEXT_GLOBAL_BLOCKED, 0, 1.0f, false, false, false);
        }
    }
}

void CAutomobile::PlayHornIfNecessary()
{
    if ((AutoPilot.SlowingDownForCar || AutoPilot.SlowingDownForPed) && !HasCarStoppedBecauseOfLight())
    {
        PlayCarHorn();
    }
}

void CAutomobile::ScanForCrimes()
{
    CVector vecEvent;

    if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (FindPlayerVehicle(-1, false)->IsAlarmActivated())
        {
            CVector Dist = FindPlayerVehicle(-1, false)->GetPosition() - GetPosition();
            if (Dist.MagnitudeSqr() < 20.0f * 20.0f)
            {
                CWorld::Players[CWorld::PlayerInFocus].pPed->SetWantedLevelNoDrop(WANTED_LEVEL1);
            }
        }
    }
}

bool CAutomobile::IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset)
{
    return true;
}

bool16 CAutomobile::RcbanditCheckHitWheels() const
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;

    MinX = GetPosition().x - 2.0f;
    MaxX = GetPosition().x + 2.0f;
    MinY = GetPosition().y - 2.0f;
    MaxY = GetPosition().y + 2.0f;

    nLeft = MAX((Int32)CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nTop = MAX((Int32)CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
    nBottom = MIN((Int32)CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nTop; LoopY <= nBottom; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            if (RcbanditCheck1CarWheels(rsector.GetOverlapVehiclePtrList()))
            {
                return true;
            }
        }
    }

    return false;
}

bool16 CAutomobile::RcbanditCheck1CarWheels(CPtrList &list) const
{
    CColModel &colModel = CModelInfo::GetColModel(GetModelIndex());
    CPtrNode *pNode = list.GetHeadPtr();
    CEntity *pEntity;
    CAutomobile *pCar;
    CVehicleModelInfo *pModelInfo;
    CVector WheelOffset;
    Int32 i;
    CColSphere WheelSphere;
    static CMatrix matW2B;

    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pCar = (CAutomobile *)pEntity;
        pNode = pNode->GetNextPtr();

        if (pCar != this && pCar->GetBaseVehicleType() == VEHICLE_TYPE_CAR && pCar->GetModelIndex() != MODEL_RCBANDIT)
        {
            if (pCar->GetScanCode() != CWorld::GetCurrentScanCode())
            {
                pCar->SetScanCode(CWorld::GetCurrentScanCode());

                if (ABS(GetPosition().x - pCar->GetPosition().x) < 10.0f &&
                    ABS(GetPosition().y - pCar->GetPosition().y) < 10.0f)
                {
                    pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pCar->GetModelIndex());

                    for (i = 0; i < 4; i++)
                    {
                        if (pCar->m_aRatioHistory[i] < BILLS_EXTENSION_LIMIT || pCar->GetStatus() == STATUS_SIMPLE)
                        {
                            pModelInfo->GetWheelPosn(i, WheelOffset, false);

                            matW2B = Invert(GetMatrix(), matW2B);
                            WheelSphere.m_vecCentre = matW2B * (pCar->GetMatrix() * WheelOffset);
                            WheelSphere.m_fRadius = pModelInfo->m_wheelScale * 0.25f;

                            if (CCollision::TestSphereBox(WheelSphere, colModel.GetBoundBox()))
                            {
                                return true;
                            }
                        }
                    }
                }
            }
        }
    }

    return false;
}

void CPed::DeadPedMakesTyresBloody()
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;

    MinX = GetPosition().x - 2.0f;
    MaxX = GetPosition().x + 2.0f;
    MinY = GetPosition().y - 2.0f;
    MaxY = GetPosition().y + 2.0f;

    nLeft = MAX((Int32)CMaths::Floor(MinX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nTop = MAX((Int32)CMaths::Floor(MinY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
    nBottom = MIN((Int32)CMaths::Floor(MaxY / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nTop; LoopY <= nBottom; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            MakeTyresMuddySectorList(rsector.GetOverlapVehiclePtrList());
        }
    }
}

// pCar and pBike are assigned from pEntity, not pVehicle. Each case's GetModelIndex() casts them back to CEntity *, so
// the first InstCombine, while their phis' incoming values are still casts from CEntity *, gives each of those casts
// its own copy of the phis (optimizeBitCastFromPhi): the original's separate loop-carried copy per case, which GVN's
// null propagation after if (pCar) doesn't reach.
void CPed::MakeTyresMuddySectorList(CPtrList &list)
{
    CPtrNode *pNode;
    CEntity *pEntity;
    CVehicle *pVehicle;
    CAutomobile *pCar = NULL;
    CBike *pBike = NULL;
    CVector WheelOffset, WheelOffsetXFormed;
    Int32 i;
    float DistSqr;

    for (pNode = list.GetHeadPtr(); pNode;)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pVehicle = (CVehicle *)pEntity;
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (ABS(GetPosition().x - pVehicle->GetPosition().x) < 10.0f &&
                ABS(GetPosition().y - pVehicle->GetPosition().y) < 10.0f)
            {
                if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    pCar = (CAutomobile *)pEntity;
                    pBike = NULL;
                }
                else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                {
                    pBike = (CBike *)pEntity;
                    pCar = NULL;
                }

                if (pVehicle->m_vecMoveSpeed.x * pVehicle->m_vecMoveSpeed.x +
                        pVehicle->m_vecMoveSpeed.y * pVehicle->m_vecMoveSpeed.y >
                    0.05f)
                {
                    if (pCar)
                    {
                        for (i = 0; i < 4; i++)
                        {
                            if (!pCar->bWheelBloody[i])
                            {
                                if (pCar->m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                                {
                                    switch (i)
                                    {
                                    case FRONT_LEFT_WHEEL:
                                        WheelOffset = CVector(
                                            -CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().y, 0.0f);
                                        break;
                                    case REAR_LEFT_WHEEL:
                                        WheelOffset = CVector(
                                            -CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMin().y, 0.0f);
                                        break;
                                    case FRONT_RIGHT_WHEEL:
                                        WheelOffset = CVector(
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().y, 0.0f);
                                        break;
                                    case REAR_RIGHT_WHEEL:
                                        WheelOffset = CVector(
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMin().y, 0.0f);
                                        break;
                                    }

                                    WheelOffsetXFormed = pCar->GetMatrix() * WheelOffset;

                                    if (ABS(WheelOffsetXFormed.z - GetPosition().z) < 2.0f)
                                    {
                                        DistSqr = (WheelOffsetXFormed.x - GetPosition().x) *
                                                      (WheelOffsetXFormed.x - GetPosition().x) +
                                                  (WheelOffsetXFormed.y - GetPosition().y) *
                                                      (WheelOffsetXFormed.y - GetPosition().y);
                                        if (DistSqr < 1.0f)
                                        {
                                            if (CLocalisation::Blood())
                                            {
                                                pCar->bWheelBloody[i] = true;
                                                pCar->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_DRIVE_OVER,
                                                                                         0.0f);
                                            }

                                            if (pCar->m_fMass > 500.0f)
                                            {
                                                pCar->ApplyMoveForce(0.0f, 0.0f, MIN(m_fMass / 1000.0f, 1.0f) * 50.0f);
                                                pCar->ApplyTurnForce(0.0f, 0.0f,
                                                                     MIN(m_fTurnMass / 2000.0f, 1.0f) * 50.0f,
                                                                     WheelOffsetXFormed.x - pCar->GetPosition().x,
                                                                     WheelOffsetXFormed.y - pCar->GetPosition().y,
                                                                     WheelOffsetXFormed.z - pCar->GetPosition().z);

                                                if (pCar == FindPlayerVehicle(-1, false))
                                                    CPad::GetPad(0)->StartShake(300, 70, 0);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else if (pBike)
                    {
                        for (i = 0; i < 2; i++)
                        {
                            if (!pBike->bWheelBloody[i])
                            {
                                if (pBike->m_aWheelRatios[i * 2] < BILLS_EXTENSION_LIMIT)
                                {
                                    switch (i)
                                    {
                                    case 0:
                                        WheelOffset = CVector(
                                            0.0f,
                                            CModelInfo::GetColModel(pBike->GetModelIndex()).GetBoundBoxMax().y * 0.8f,
                                            0.0f);
                                        break;
                                    case 1:
                                        WheelOffset = CVector(
                                            0.0f,
                                            CModelInfo::GetColModel(pBike->GetModelIndex()).GetBoundBoxMin().y * 0.8f,
                                            0.0f);
                                        break;
                                    }

                                    WheelOffsetXFormed = pBike->GetMatrix() * WheelOffset;

                                    if (ABS(WheelOffsetXFormed.z - GetPosition().z) < 2.0f)
                                    {
                                        DistSqr = (WheelOffsetXFormed.x - GetPosition().x) *
                                                      (WheelOffsetXFormed.x - GetPosition().x) +
                                                  (WheelOffsetXFormed.y - GetPosition().y) *
                                                      (WheelOffsetXFormed.y - GetPosition().y);
                                        if (DistSqr < 1.0f)
                                        {
                                            if (CLocalisation::Blood())
                                            {
                                                pBike->bWheelBloody[i] = true;
                                                pBike->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_DRIVE_OVER,
                                                                                          0.0f);
                                            }

                                            if (pBike->m_fMass > 100.0f)
                                            {
                                                pBike->ApplyMoveForce(0.0f, 0.0f, 10.0f);
                                                pBike->ApplyTurnForce(0.0f, 0.0f, 10.0f,
                                                                      WheelOffsetXFormed.x - pBike->GetPosition().x,
                                                                      WheelOffsetXFormed.y - pBike->GetPosition().y,
                                                                      WheelOffsetXFormed.z - pBike->GetPosition().z);

                                                if (pBike == FindPlayerVehicle(-1, false))
                                                    CPad::GetPad(0)->StartShake(300, 70, 0);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void CAutomobile::SetBusDoorTimer(uint32 nTime, uint8 nStatus)
{
    if (nTime < 1000)
        nTime = 1000;

    if (nStatus == 0)
        m_nBusDoorStart = CTimer::GetTimeInMilliseconds();
    else
        m_nBusDoorStart = CTimer::GetTimeInMilliseconds() - 500;

    m_nBusDoorTimer = m_nBusDoorStart + nTime;
}

// m_nGettingInFlags has a bit per door someone is getting in at: the front doors' (CAR_DOOR_FLAG_LF, _RF) keep them as
// they are
void CAutomobile::ProcessAutoBusDoors()
{
    if (m_nBusDoorTimer > CTimer::GetTimeInMilliseconds())
    {
        float fRatioOpen;

        if (CTimer::GetTimeInMilliseconds() > m_nBusDoorTimer - 500)
        {
            if (!IsDoorMissing(FRONT_LEFT_DOOR) && !(m_nGettingInFlags & CAR_DOOR_FLAG_LF))
            {
                if (!IsDoorClosed(FRONT_LEFT_DOOR))
                    fRatioOpen = 1.0f - (CTimer::GetTimeInMilliseconds() + 500 - m_nBusDoorTimer) / 500.0f;
                else
                {
                    fRatioOpen = 0.0f;
                    m_nBusDoorTimer = CTimer::GetTimeInMilliseconds();
                }

                OpenDoor(NULL, CAR_DOOR_LF, FRONT_LEFT_DOOR, fRatioOpen, true);
            }

            if (!IsDoorMissing(FRONT_RIGHT_DOOR) && !(m_nGettingInFlags & CAR_DOOR_FLAG_RF))
            {
                if (!IsDoorClosed(FRONT_RIGHT_DOOR))
                    fRatioOpen = 1.0f - (CTimer::GetTimeInMilliseconds() + 500 - m_nBusDoorTimer) / 500.0f;
                else
                {
                    fRatioOpen = 0.0f;
                    m_nBusDoorTimer = CTimer::GetTimeInMilliseconds();
                }

                OpenDoor(NULL, CAR_DOOR_RF, FRONT_RIGHT_DOOR, fRatioOpen, true);
            }
        }
    }
    else if (m_nBusDoorStart)
    {
        if (!IsDoorMissing(FRONT_LEFT_DOOR) && !(m_nGettingInFlags & CAR_DOOR_FLAG_LF))
            OpenDoor(NULL, CAR_DOOR_LF, FRONT_LEFT_DOOR, 0.0f, true);
        if (!IsDoorMissing(FRONT_RIGHT_DOOR) && !(m_nGettingInFlags & CAR_DOOR_FLAG_RF))
            OpenDoor(NULL, CAR_DOOR_RF, FRONT_RIGHT_DOOR, 0.0f, true);

        m_nBusDoorStart = 0;
        m_nBusDoorTimer = 0;
    }
}

static const CVector vecTURRET_CENTRE(0.0f, -1.394f, 2.296f);
static const CVector vecBARREL_END(0.0f, 2.95f, 2.97f);
static const CVector vecTURBAR = vecBARREL_END - vecTURRET_CENTRE;
CVector TIGER_GUN_POS(0.0f, 0.5f, 0.2f);
uint32 TIGER_GUNFIRE_RATE = 60;
static TweakFloat TANK_GUN_ELEVATION = 0.2617994f;
static TweakFloat TANK_ROTATE_RATE = 0.015f;
static TweakFloat TANK_ELEVATE_RATE = 0.005f;
static TweakFloat TANK_ELEVATE_MAX = 0.6108653f;
static TweakFloat TANK_ELEVATE_MIN = -0.122173056f;
static TweakFloat TANK_ELEVATE_MIN_REVERSE = -0.05235988f;
static TweakFloat TANK_RECOIL_FORCE_MULT = -0.1f;

void CAutomobile::TankControl()
{
    if (GetModelIndex() == MODEL_RCTIGER && GetStatus() == STATUS_PLAYER_REMOTE)
    {
        if (CPad::GetPad(0)->CarGunJustDown() &&
            CTimer::GetTimeInMilliseconds() > TimeOfLastShotFired + TIGER_GUNFIRE_RATE)
        {
            CWeapon tempWeapon(WEAPONTYPE_MINIGUN, 5000);
            CVector vecFirePos = TIGER_GUN_POS;
            vecFirePos = GetMatrix() * vecFirePos + m_vecMoveSpeed * CTimer::GetTimeStep();

            tempWeapon.FireInstantHit(this, &vecFirePos, &vecFirePos, NULL, NULL, NULL, false, true);
            tempWeapon.AddGunshell(this, vecFirePos, CVector2D(0.0f, 0.1f), 0.025f);

            AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, WEAPONTYPE_MINIGUN, this);

            TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();
        }
    }
    else if (GetStatus() == STATUS_PLAYER && GetModelIndex() == MODEL_RHINO &&
             CGameLogic::GameState == CGameLogic::GAMESTATE_PLAYING)  // rhino
    {
        if (pDriver && pDriver->IsPlayer())
        {
            CPad *pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();
            if (pPad == NULL)
                return;

            float OldGunOrientation = GunOrientation;
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING)
            {
                CVector vecForward = TheCamera.Cams[TheCamera.ActiveCam].Front;
                vecForward = Multiply3x3(vecForward, GetMatrix());

                float fDesGunOrientation = CMaths::ATan2(-vecForward.x, vecForward.y);
                float fDesGunElevation = CMaths::ATan2(vecForward.z, vecForward.Magnitude2D()) + TANK_GUN_ELEVATION;

                if (fDesGunOrientation > GunOrientation + PI)
                    fDesGunOrientation -= TWOPI;
                else if (fDesGunOrientation < GunOrientation - PI)
                    fDesGunOrientation += TWOPI;

                float fMove = fDesGunOrientation - GunOrientation;
                if (fMove > TANK_ROTATE_RATE * CTimer::GetTimeStep())
                    GunOrientation += TANK_ROTATE_RATE * CTimer::GetTimeStep();
                else if (fMove < -TANK_ROTATE_RATE * CTimer::GetTimeStep())
                    GunOrientation -= TANK_ROTATE_RATE * CTimer::GetTimeStep();
                else
                    GunOrientation = fDesGunOrientation;

                fMove = fDesGunElevation - GunElevation;
                if (fMove > TANK_ELEVATE_RATE * CTimer::GetTimeStep())
                    GunElevation += TANK_ELEVATE_RATE * CTimer::GetTimeStep();
                else if (fMove < -TANK_ELEVATE_RATE * CTimer::GetTimeStep())
                    GunElevation -= TANK_ELEVATE_RATE * CTimer::GetTimeStep();
                else
                    GunElevation = fDesGunElevation;
            }
            else
            {
                GunOrientation +=
                    -TANK_ROTATE_RATE * CTimer::GetTimeStep() * pPad->GetCarGunLeftRight(false, false) / 128.0f;
                GunElevation += TANK_ELEVATE_RATE * CTimer::GetTimeStep() *
                                pPad->GetCarGunUpDown(false, NULL, 2500.0f, false) / 128.0f;
            }

            if (GunOrientation < -PI)
                GunOrientation += TWOPI;
            else if (GunOrientation > PI)
                GunOrientation -= TWOPI;

            if (GunElevation > TANK_ELEVATE_MAX)
                GunElevation = TANK_ELEVATE_MAX;
            else if (GunOrientation > HALFPI || GunOrientation < -HALFPI)
            {
                float fSmoothRearMin = TANK_ELEVATE_MIN + (TANK_ELEVATE_MIN - TANK_ELEVATE_MIN_REVERSE) *
                                                              CMaths::Max(-1.0f, CMaths::Cos(GunOrientation) * 1.3f);
                if (GunElevation < fSmoothRearMin)
                    GunElevation = fSmoothRearMin;
            }
            else if (GunElevation < TANK_ELEVATE_MIN)
                GunElevation = TANK_ELEVATE_MIN;

            if (pPad->CarGunJustDown())
            {
                if (CTimer::GetTimeInMilliseconds() > CWorld::Players[CWorld::PlayerInFocus].LastTimeBigGunFired + 800)
                {
                    CWorld::Players[CWorld::PlayerInFocus].LastTimeBigGunFired = CTimer::GetTimeInMilliseconds();

                    CVector ShotVector(CMaths::Sin(-GunOrientation), CMaths::Cos(GunOrientation),
                                       CMaths::Sin(GunElevation));
                    ShotVector = Multiply3x3(GetMatrix(), ShotVector);

                    CVector ShotOrigin;
                    CVector Offset;
                    if (m_aCarNodes[CAR_MISC_C])
                    {
                        ShotOrigin = *RwMatrixGetPos(RwFrameGetLTM(m_aCarNodes[CAR_MISC_C]));

                        Offset = ShotOrigin - GetPosition();
                        Offset = GetSpeed(Offset);
                        ShotOrigin += Offset * CTimer::GetTimeStep();
                    }
                    else
                    {
                        const float sinx = CMaths::Sin(GunOrientation);
                        const float cosx = CMaths::Cos(GunOrientation);
                        Offset.x = cosx * vecTURBAR.x - sinx * vecTURBAR.y;
                        Offset.y = sinx * vecTURBAR.x + cosx * vecTURBAR.y;
                        Offset.z = vecTURBAR.z - 1.0f;
                        Offset += vecTURRET_CENTRE;
                        // the original's bug: this ShotOrigin hides the outer one, which stays unset
                        CVector ShotOrigin = GetMatrix() * Offset;
                    }

                    Offset = ShotOrigin - GetPosition();
                    ApplyForce(TANK_RECOIL_FORCE_MULT * m_fMass * ShotVector, Offset, true);

                    CVector ShotTarget = ShotOrigin + ShotVector * 60.0f;

                    CWeapon::DoTankDoomAiming(this, pDriver, &ShotOrigin, &ShotTarget);

                    CColPoint colPoint;
                    CEntity *pHitEntity = NULL;
                    CWorld::pIgnoreEntity = this;
                    CWorld::ProcessLineOfSight(ShotOrigin, ShotTarget, colPoint, pHitEntity, true, true, true, true,
                                               true, true, false, false);
                    CWorld::pIgnoreEntity = NULL;

                    // one AddExplosion per branch: the original's call has line 0 (two calls merged by sinking), and
                    // with a single call after the if its argument loads pair into an ldrd
                    if (pHitEntity)
                    {
                        ShotTarget = colPoint.m_vecPosition;
                        ShotTarget -= (ShotTarget - ShotOrigin) * 0.04f;
                        CExplosion::AddExplosion(NULL, FindPlayerPed(-1), EXP_TYPE_TANK_GRENADE, ShotTarget, 0, true,
                                                 -1.0f, false);
                    }
                    else
                    {
                        CExplosion::AddExplosion(NULL, FindPlayerPed(-1), EXP_TYPE_TANK_GRENADE, ShotTarget, 0, true,
                                                 -1.0f, false);
                    }

                    CVector fireDir = ShotTarget - ShotOrigin;
                    g_fx.TriggerTankFire(ShotOrigin, fireDir);
                }
            }
        }
    }
}

void CAutomobile::BlowUpCarsInPath()
{
    Int32 Collision;

    if (m_vecMoveSpeed.Magnitude() > 0.1f && m_nAutomobileFlags.bTankExplodesCars)
    {
        for (Collision = 0; Collision < m_nNoOfCollisionRecords; Collision++)
        {
            if (m_aCollisionRecordPtrs[Collision])
            {
                if (m_aCollisionRecordPtrs[Collision]->GetIsTypeVehicle())
                {
                    if (m_aCollisionRecordPtrs[Collision]->GetModelIndex() != MODEL_RHINO)
                    {
                        if (!((CVehicle *)m_aCollisionRecordPtrs[Collision])->m_nPhysicalFlags.bRenderScorched)
                        {
                            if (this == FindPlayerVehicle(-1, false))
                                CCrime::ReportCrime(CRIME_CAUSE_EXPLOSION, m_aCollisionRecordPtrs[Collision],
                                                    FindPlayerPed(-1));

                            ((CVehicle *)m_aCollisionRecordPtrs[Collision])->BlowUpCar(this, false);
                        }
                    }
                }
            }
        }
    }
}

void CAutomobile::BoostJumpControl()
{
    if (pDriver && pDriver->IsPlayer() && FindPlayerPed(-1)->GetPadFromPlayer()->GetJump())
    {
        if (m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT)
        {
            ApplyMoveForce(m_fMass * 0.15f * CVector(0.0f, 0.0f, 1.0f));
            ApplyTurnForce(m_fTurnMass * 0.01f * GetMatrix().GetUp(), GetMatrix().GetForward());
        }
    }
}

void CAutomobile::DoNitroEffect(float keyframeTime)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CVector exhaustPos = pModelInfo->GetPosnOnVehicle(VEHICLE_EXHAUST_POSN);
    CVector exhaustPos2;
    bool8 inWater1 = false;
    bool8 inWater2 = false;

    if (m_nPhysicalFlags.bForceFullWaterCheck)
    {
        CVector exhaustPosWld = GetMatrix() * exhaustPos;
        float waterLevel;
        if (CWaterLevel::GetWaterLevel(exhaustPosWld.x, exhaustPosWld.y, exhaustPosWld.z, &waterLevel, true, NULL) ==
            true)
        {
            if (waterLevel >= exhaustPosWld.z)
                inWater1 = true;
        }
    }

    if (GetHasDualExhausts() == true)
    {
        exhaustPos2 = exhaustPos;
        exhaustPos2.x = -exhaustPos2.x;

        if (m_nPhysicalFlags.bForceFullWaterCheck)
        {
            CVector exhaustPos2Wld = GetMatrix() * exhaustPos2;
            float waterLevel;
            if (CWaterLevel::GetWaterLevel(exhaustPos2Wld.x, exhaustPos2Wld.y, exhaustPos2Wld.z, &waterLevel, true,
                                           NULL) == true)
            {
                if (waterLevel >= exhaustPos2Wld.z)
                    inWater2 = true;
            }
        }
    }

    RwMatrix *pParentMat = GetRwMatrix();

    if (m_pFxSysNitro1 == NULL)
    {
        if (!inWater1 && pParentMat)
        {
            m_pFxSysNitro1 = g_fxMan.CreateFxSystem("nitro", &exhaustPos, pParentMat, true);
            if (m_pFxSysNitro1)
            {
                m_pFxSysNitro1->SetLocalParticles(true);
                m_pFxSysNitro1->Play();
            }
        }
    }
    else
    {
        m_pFxSysNitro1->SetConstTime(true, CMaths::Abs(keyframeTime));

        if (m_pFxSysNitro1->GetPlayStatus() == FX_PLAYING && inWater1)
            m_pFxSysNitro1->Stop();
        else if (m_pFxSysNitro1->GetPlayStatus() == FX_STOPPED && !inWater1)
            m_pFxSysNitro1->Play();
    }

    if (GetHasDualExhausts() == true)
    {
        if (m_pFxSysNitro2 == NULL)
        {
            if (!inWater1 && pParentMat)
            {
                m_pFxSysNitro2 = g_fxMan.CreateFxSystem("nitro", &exhaustPos2, pParentMat, true);
                if (m_pFxSysNitro2)
                {
                    m_pFxSysNitro2->SetLocalParticles(true);
                    m_pFxSysNitro2->Play();
                }
            }
        }
        else
        {
            m_pFxSysNitro2->SetConstTime(true, CMaths::Abs(keyframeTime));

            if (m_pFxSysNitro2->GetPlayStatus() == FX_PLAYING && inWater2)
                m_pFxSysNitro2->Stop();
            else if (m_pFxSysNitro2->GetPlayStatus() == FX_STOPPED && !inWater2)
                m_pFxSysNitro2->Play();
        }
    }
}

void CAutomobile::StopNitroEffect()
{
    if (m_pFxSysNitro1)
    {
        m_pFxSysNitro1->Kill();
        m_pFxSysNitro1 = NULL;
    }

    if (m_pFxSysNitro2)
    {
        m_pFxSysNitro2->Kill();
        m_pFxSysNitro2 = NULL;
    }
}

static TweakFloat NOS_USE_RATE = 0.001f;
static TweakFloat NOS_COOL_RATE = 0.001f;

// Matches but for the tail call to DoNitroEffect: the original's b.w reaches it far away, ours is a short b to it in
// the same section (docs/symptoms/branch-to-a-function-of-the-same-unit.md)
// m_fTyreTemp is the nitro's state: 1 ready, below 0 firing (it falls to -1 over the boost), between 0 and 1 recharging
// (it climbs back to 1). nGiveBoosts > 0 fits nitro with that many boosts (more than 100 never run out), < 0 removes it
void CAutomobile::NitrousControl(int8 nGiveBoosts)
{
    CPad *pPad = NULL;
    if (GetStatus() == STATUS_PLAYER && pDriver->IsPlayer())
        pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

    bool8 killNitroEffect = false;

    if (nGiveBoosts > 0)
    {
        hFlagsLocal |= HF_NOS_INSTALLED;
        m_fTyreTemp = 1.0f;
        m_nNitroBoosts = nGiveBoosts;
        killNitroEffect = true;
    }
    else if (nGiveBoosts < 0)
    {
        hFlagsLocal &= ~HF_NOS_INSTALLED;
        m_fTyreTemp = 1.0f;
        m_nNitroBoosts = 0;
        killNitroEffect = true;
    }
    else if (m_fTyreTemp == 1.0f && m_nNitroBoosts > 0)
    {
        if (GetStatus() == STATUS_PHYSICS || (pPad && pPad->GetNitroFired() && !pPad->GetLookLeft(true) &&
                                              !pPad->GetLookRight(true) && !pPad->GetLookBehindForCar()))
        {
            m_fTyreTemp = -0.000001f;
            if (m_nNitroBoosts <= 100)
                m_nNitroBoosts--;
        }
        killNitroEffect = true;
    }
    else if (m_fTyreTemp < 0.0f)
    {
        m_fTyreTemp -= CTimer::GetTimeStep() * NOS_USE_RATE;

        if (m_fTyreTemp < -1.0f)
        {
            m_fTyreTemp = 0.000001f;

            if (m_nNitroBoosts == 0)
            {
                hFlagsLocal &= ~HF_NOS_INSTALLED;
                RemoveUpgrade(VEH_UPGRADE_NITRO);
                m_fTyreTemp = 1.0f;
            }
        }

        if (m_fGasPedal > 0.0f)
        {
            float keyTime = CMaths::Abs(m_fGasPedal) * 0.5f + 0.5f;
            DoNitroEffect(keyTime);
        }
        else
        {
            DoNitroEffect(0.5f);
        }
    }
    else
    {
        m_fTyreTemp += CTimer::GetTimeStep() * NOS_COOL_RATE * CMaths::Max(0.25f, 1.0f - m_fGasPedal);
        m_fTyreTemp = MIN(m_fTyreTemp, 1.0f);

        float keyTime = (1.0f - m_fTyreTemp) * 0.5f;
        DoNitroEffect(keyTime);
    }

    if (killNitroEffect)
        StopNitroEffect();
}

static TweakFloat TOWTRUCK_HOIST_SPEED_DOWN = 6.0f;
static TweakFloat TOWTRUCK_HOIST_SPEED_UP = 2.0f;
static TweakFloat TOWTRUCK_PICKUP_LIMIT_XY = 0.5f;
static TweakFloat TOWTRUCK_PICKUP_LIMIT_Z = 1.0f;

void CAutomobile::TowTruckControl()
{
    if (GetStatus() != STATUS_PLAYER)
        return;

    CPad *pPad;
    // the columns (10596: 8, 16, 28, 39, 64, 74, 6) fit "if (!(pDriver && ..." with the return on its own line
    if (!(pDriver && pDriver->IsPlayer() && (pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer()) != NULL))
        return;

    float fHydraulics = pPad->GetCarGunUpDown(true, this, (float)TOWTRUCK_HOIST_DOWN_LIMIT, false);

    if (CMaths::Abs(fHydraulics) > 10.0f)
    {
        float fMoveRate = fHydraulics > 0.0f ? TOWTRUCK_HOIST_SPEED_DOWN : TOWTRUCK_HOIST_SPEED_UP;
        m_nSuspensionHydraulics = CMaths::Min(
            CMaths::Max(m_nSuspensionHydraulics + (int32)(fMoveRate * fHydraulics * CTimer::GetTimeStep()), 0.0f),
            (float)TOWTRUCK_HOIST_DOWN_LIMIT);
    }

    if (m_pVehicleBeingTowed)
        m_nSuspensionHydraulics = CMaths::Max((float)m_nSuspensionHydraulics, (float)TOWTRUCK_HOIST_UP_LIMIT);

    if (m_nSuspensionHydraulics == TOWTRUCK_HOIST_DOWN_LIMIT && m_pVehicleBeingTowed == NULL)
    {
        CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

        if (!GetTowBarPos(vecTowBarPos, false, this))
            return;

        CEntity *ppResults[16];
        CEntity *pFoundEntity;
        int16 nNum, i;
        CWorld::FindObjectsInRange(vecTowBarPos, 10.0f, true, &nNum, 16, ppResults, false, true, false, false, false);

        CVehicle *pVehicle;
        CVector vecDiff;
        for (i = 0; i < nNum; i++)
        {
            pVehicle = (CVehicle *)ppResults[i];
            if (pVehicle != this && pVehicle->GetTowHitchPos(vecTowHitchPos, true, this) == true &&
                !pVehicle->m_nVehicleFlags.bIsLocked)
            {
                CVector vecDiff = vecTowHitchPos - vecTowBarPos;
                if (vecDiff.Magnitude2D() < TOWTRUCK_PICKUP_LIMIT_XY &&
                    CMaths::Abs(vecDiff.z) < TOWTRUCK_PICKUP_LIMIT_Z)
                {
                    pVehicle->SetTowLink(this, false);
                    m_nSuspensionHydraulics -= 100;
                    return;
                }
            }
        }
    }
}

static TweakFloat CAR_TOWBAR_OFFSET_Y = -0.5f;
static TweakFloat TOWTRUCK_OFFSET_Y = -1.05f;
static TweakFloat TOWTRUCK_OFFSET_Z = 1.0f;
static TweakFloat TRACTOR_OFFSET_Y = -0.6f;
static TweakFloat TRACTOR_OFFSET_Z = 0.5f;

bool CAutomobile::GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    if (bGenericPosOk)
    {
        vecResult.x = 0.0f;
        vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y + -0.5f;
        vecResult.z = 0.5f - m_fHeightAboveRoad;

        vecResult = GetMatrix() * vecResult;
        return true;
    }

    return false;
}

bool CAutomobile::GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    switch (GetModelIndex())
    {
    case MODEL_TOWTRUCK:
    case MODEL_TRACTOR:
    {
        float fOffsetY = TOWTRUCK_OFFSET_Y;
        float fOffsetZ = TOWTRUCK_OFFSET_Z;
        if (GetModelIndex() == MODEL_TRACTOR)
        {
            fOffsetY = TRACTOR_OFFSET_Y;
            fOffsetZ = TRACTOR_OFFSET_Z;
            if (pVeh && pVeh->GetVehicleType() == VEHICLE_TYPE_TRAILER && pVeh->GetModelIndex() != MODEL_FARMTR1)
                return false;
        }
        else if (pVeh && pVeh->GetVehicleType() == VEHICLE_TYPE_TRAILER)
            return false;

        vecResult.x = 0.0f;
        vecResult.y = fOffsetY + CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y;
        vecResult.z = 0.5f * (1.0f - (float)m_nSuspensionHydraulics / (float)TOWTRUCK_HOIST_DOWN_LIMIT) + 0.5f -
                      m_fHeightAboveRoad;
        vecResult = GetMatrix() * vecResult;
        return true;
    }
    case MODEL_LINERUN:
    case MODEL_PETRO:
    case MODEL_RDTRAIN:
    case MODEL_ARTICT3:
    default:
    {
        bool bUseMiscA = false;
        if (GetModelIndex() == MODEL_LINERUN || GetModelIndex() == MODEL_PETRO || GetModelIndex() == MODEL_RDTRAIN ||
            GetModelIndex() == MODEL_ARTICT3)
            bUseMiscA = true;
        else if (pVeh && GetModelIndex() == MODEL_UTILITY && pVeh->GetModelIndex() == MODEL_UTILTR1)
            bUseMiscA = true;
        else if (GetModelIndex() == MODEL_BAGGAGE || GetModelIndex() == MODEL_TUG || GetModelIndex() == MODEL_BAGBOXA ||
                 GetModelIndex() == MODEL_BAGBOXB)
        {
            if (pVeh && (pVeh->GetModelIndex() == MODEL_BAGBOXA || pVeh->GetModelIndex() == MODEL_BAGBOXB ||
                         pVeh->GetModelIndex() == MODEL_TUGSTAIR))
                bUseMiscA = true;
        }

        if (bUseMiscA && m_aCarNodes[CAR_MISC_A])
        {
            vecResult = *RwMatrixGetPos(RwFrameGetLTM(m_aCarNodes[CAR_MISC_A]));
            return true;
        }

        if (bGenericPosOk)
        {
            vecResult.x = 0.0f;
            vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y + CAR_TOWBAR_OFFSET_Y;
            vecResult.z = 0.5f - m_fHeightAboveRoad;
            vecResult = GetMatrix() * vecResult;
            return true;
        }
    }
    }

    return false;
}

// Matches once PlaceOnRoadProperly isn't an empty stub (checked with a noinline one): the stub gets inlined here
bool CAutomobile::SetTowLink(CVehicle *pTractor, bool bWarpPosition)
{
    if (pTractor == NULL || m_pTowingVehicle)
        return false;

    if (GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_SIMPLE ||
        GetStatus() == STATUS_TRAILER)
    {
        if (GetStatus() == STATUS_SIMPLE)
            CCarCtrl::SwitchVehicleToRealPhysics(this);

        SetStatus(STATUS_TRAILER);
        m_pTowingVehicle = pTractor;
        REGREF(pTractor, (CEntity **)&m_pTowingVehicle);

        pTractor->m_pVehicleBeingTowed = this;
        RegisterReference((CEntity **)&pTractor->m_pVehicleBeingTowed);

        RemoveFromMovingList();
        m_pTowingVehicle->RemoveFromMovingList();

        AddToMovingList();
        m_pTowingVehicle->AddToMovingList();

        if (bWarpPosition == true)
        {
            // Bar first: the original's stack has the hitch below the bar, which only this order gives (checked with a
            // non-empty PlaceOnRoadProperly; the empty stub here is inlined and shortens this function). The DWARF's
            // listing (hitch first, both line 10777) doesn't record the order on a shared line: either declaration
            // order gives that same listing here
            CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

            if (pTractor->GetModelIndex() == MODEL_TRACTOR || pTractor->GetModelIndex() == MODEL_TOWTRUCK)
                ((CAutomobile *)m_pTowingVehicle)->m_nSuspensionHydraulics = TOWTRUCK_HOIST_UP_LIMIT;

            SetHeading(pTractor->GetHeading());

            if (GetTowHitchPos(vecTowHitchPos, true, this) != true)
                return false;

            if (pTractor->GetTowBarPos(vecTowBarPos, true, this) != true)
                return false;

            vecTowHitchPos -= GetPosition();
            SetPosition(vecTowBarPos - vecTowHitchPos);

            PlaceOnRoadProperly();
        }
        else
        {
            UpdateTrailerLink(true, false);
        }

        return true;
    }

    return false;
}

bool CAutomobile::BreakTowLink()
{
    if (m_pTowingVehicle)
    {
        if (m_pTowingVehicle->m_pVehicleBeingTowed)
        {
            m_pTowingVehicle->m_pVehicleBeingTowed->CleanUpOldReference(
                (CEntity **)&m_pTowingVehicle->m_pVehicleBeingTowed);
            m_pTowingVehicle->m_pVehicleBeingTowed = NULL;
        }
        m_pTowingVehicle->CleanUpOldReference((CEntity **)&m_pTowingVehicle);
        m_pTowingVehicle = NULL;
    }

    if (GetStatus() == STATUS_TRAILER || GetStatus() == STATUS_SIMPLE_TRAILER)
    {
        if (pDriver)
        {
            if (pDriver->IsPlayer())
                SetStatus(STATUS_PLAYER);
            else
                SetStatus(STATUS_PHYSICS);
        }
        else if (m_nHealth < 1.0f)
            SetStatus(STATUS_WRECKED);
        else
            SetStatus(STATUS_ABANDONED);

        return true;
    }

    return false;
}

void CAutomobile::PlaceOnRoadProperly()
{
    CVector FrontPoint, RearPoint;
    CVector VecAlongLength, ResultCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector Up;
    bool bHeightFound;
    float HeightFound;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    float CarLengthFront = pColData->m_pLineArray[FRONT_LEFT_WHEEL].m_vecStart.y;
    float CarLengthRear = -pColData->m_pLineArray[REAR_RIGHT_WHEEL].m_vecStart.y;

    // front wheels
    VecAlongLength = GetMatrix().GetForward();

    RearPoint.x = GetPosition().x - CarLengthRear * VecAlongLength.x;
    RearPoint.y = GetPosition().y - CarLengthRear * VecAlongLength.y;

    FrontPoint.x = GetPosition().x + CarLengthFront * VecAlongLength.x;
    FrontPoint.y = GetPosition().y + CarLengthFront * VecAlongLength.y;

    FrontPoint.z = GetPosition().z;

    bHeightFound = false;
    if (CWorld::ProcessVerticalLine(FrontPoint, FrontPoint.z + 5.0f, TestColPoint, TestEntity, true, false, false,
                                    false, false, false, NULL))
    {
        bHeightFound = true;
        HeightFound = TestColPoint.GetPosition().z;
        pEntityWeAreOnForVisibilityCheck = TestEntity;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    if (CWorld::ProcessVerticalLine(FrontPoint, FrontPoint.z - 5.0f, TestColPoint, TestEntity, true, false, false,
                                    false, false, false, NULL))
    {
        if (bHeightFound)
        {
            if (CMaths::Abs(FrontPoint.z - HeightFound) > CMaths::Abs(FrontPoint.z - TestColPoint.GetPosition().z))
            {
                HeightFound = TestColPoint.GetPosition().z;
                pEntityWeAreOnForVisibilityCheck = TestEntity;

                m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            }
        }
        else
        {
            bHeightFound = true;
            HeightFound = TestColPoint.GetPosition().z;
            pEntityWeAreOnForVisibilityCheck = TestEntity;

            m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
        }
    }

    if (bHeightFound)
    {
        FrontPoint.z = HeightFound;
        StoredCollPolys[0].lighting = TestColPoint.GetLightingB();
    }

    // rear wheels
    RearPoint.z = GetPosition().z;

    bHeightFound = false;
    if (CWorld::ProcessVerticalLine(RearPoint, RearPoint.z + 5.0f, TestColPoint, TestEntity, true, false, false, false,
                                    false, false, NULL))
    {
        bHeightFound = true;
        HeightFound = TestColPoint.GetPosition().z;
        pEntityWeAreOnForVisibilityCheck = TestEntity;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    if (CWorld::ProcessVerticalLine(RearPoint, RearPoint.z - 5.0f, TestColPoint, TestEntity, true, false, false, false,
                                    false, false, NULL))
    {
        if (bHeightFound)
        {
            if (CMaths::Abs(RearPoint.z - HeightFound) > CMaths::Abs(RearPoint.z - TestColPoint.GetPosition().z))
            {
                HeightFound = TestColPoint.GetPosition().z;
                pEntityWeAreOnForVisibilityCheck = TestEntity;

                m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            }
        }
        else
        {
            bHeightFound = true;
            HeightFound = TestColPoint.GetPosition().z;
            pEntityWeAreOnForVisibilityCheck = TestEntity;

            m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
        }
    }

    if (bHeightFound)
    {
        RearPoint.z = HeightFound;
        StoredCollPolys[1].lighting = TestColPoint.GetLightingB();
    }

    FrontPoint.z += GetHeightAboveRoad();
    RearPoint.z += GetRearHeightAboveRoad();

    // set the matrix
    GetMatrix().GetRight().x = (FrontPoint.y - RearPoint.y) / (CarLengthFront + CarLengthRear);
    GetMatrix().GetRight().y = -(FrontPoint.x - RearPoint.x) / (CarLengthFront + CarLengthRear);
    GetMatrix().GetRight().z = 0.0f;

    CVector FrontVec = FrontPoint - RearPoint;
    FrontVec.Normalise();
    GetMatrix().GetForward().x = FrontVec.x;
    GetMatrix().GetForward().y = FrontVec.y;
    GetMatrix().GetForward().z = FrontVec.z;

    Up = CrossProduct(GetMatrix().GetRight(), GetMatrix().GetForward());
    GetMatrix().GetUp().x = Up.x;
    GetMatrix().GetUp().y = Up.y;
    GetMatrix().GetUp().z = Up.z;

    ResultCoors = (FrontPoint * CarLengthRear + RearPoint * CarLengthFront) / (CarLengthFront + CarLengthRear);
    SetPosition(ResultCoors);

    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        ((CPlane *)this)->m_TakeOffDirection =
            CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y);
    }
}

CPed *CAutomobile::KnockPedOutCar(eWeaponType nHitType, uint16 nDoor, CPed *pPed)
{
    return pPed;
}

void CAutomobile::PopBoot()
{
    switch (Damage.GetDoorStatus(BOOT))
    {
    case DT_DOOR_INTACT:
    case DT_DOOR_BASHED:
    {
        Door[BOOT].m_fAngle = Door[BOOT].m_fOpenAngle;

        CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[CAR_BOOT]), false);
        CVector posn = matrix.GetTranslate();
        float orien[3] = {0.0f, 0.0f, 0.0f};

        orien[Door[BOOT].m_nAxis] = Door[BOOT].RetDoorAngle();

        matrix.SetRotate(orien[0], orien[1], orien[2]);
        matrix.Translate(posn);
        matrix.UpdateRW();
        break;
    }
    }
}

void CAutomobile::PopBootUsingPhysics()
{
    switch (Damage.GetDoorStatus(BOOT))
    {
    case DT_DOOR_INTACT:
        Damage.SetDoorStatus(BOOT, DT_DOOR_SWINGING_FREE);
        // no break, as in the original: an intact boot ends up bashed and swinging free too
    case DT_DOOR_BASHED:
        Damage.SetDoorStatus(BOOT, DT_DOOR_BASHED_AND_SWINGING_FREE);
        break;
    }

    Door[BOOT].m_fAngVel = -2.0f;
}

void CAutomobile::CloseBoot()
{
    Door[BOOT].m_fAngle = Door[BOOT].m_fClosedAngle;

    CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[CAR_BOOT]), false);
    CVector posn = matrix.GetTranslate();
    float orien[3] = {0.0f, 0.0f, 0.0f};

    orien[Door[BOOT].m_nAxis] = Door[BOOT].RetDoorAngle();

    matrix.SetRotate(orien[0], orien[1], orien[2]);
    matrix.Translate(posn);
    matrix.UpdateRW();
}

void CAutomobile::CloseAllDoors()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    if (!IsDoorMissing(FRONT_LEFT_DOOR))
        OpenDoor(NULL, CAR_DOOR_LF, FRONT_LEFT_DOOR, 0.0f, true);

    if (pModelInfo->GetNumberOfDoors() > 1)
    {
        if (!IsDoorMissing(FRONT_RIGHT_DOOR))
            OpenDoor(NULL, CAR_DOOR_RF, FRONT_RIGHT_DOOR, 0.0f, true);

        if (pModelInfo->GetNumberOfDoors() > 2)
        {
            if (!IsDoorMissing(REAR_LEFT_DOOR))
                OpenDoor(NULL, CAR_DOOR_LR, REAR_LEFT_DOOR, 0.0f, true);

            if (!IsDoorMissing(REAR_RIGHT_DOOR))
                OpenDoor(NULL, CAR_DOOR_RR, REAR_RIGHT_DOOR, 0.0f, true);
        }
    }
}

void CAutomobile::DoHoverSuspensionRatios()
{
    if (GetMatrix().GetUp().z < 0.3f || m_nVehicleFlags.bIsDrowning)
        return;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    CVector vecLineStartPos, vecLineEndPos;
    float fWaterLevel, fGroundLevel;

    for (int32 i = 0; i < 4; i++)
    {
        vecLineStartPos = GetMatrix() * pColData->m_pLineArray[i].m_vecStart;
        vecLineEndPos = GetMatrix() * pColData->m_pLineArray[i].m_vecEnd;

        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            fGroundLevel = m_aWheelColPoints[i].GetPosition().z;
        else
            fGroundLevel = -100.0f;

        if (CWaterLevel::GetWaterLevel(vecLineEndPos.x, vecLineEndPos.y, vecLineEndPos.z, &fWaterLevel, false, NULL) &&
            fWaterLevel > fGroundLevel && fWaterLevel > vecLineEndPos.z - 1.0f)
        {
            if (fWaterLevel <= vecLineEndPos.z)
                m_aWheelRatios[i] = 0.99999f;
            else if (fWaterLevel > vecLineStartPos.z)
                m_aWheelRatios[i] = 0.0f;
            else
                m_aWheelRatios[i] = (vecLineStartPos.z - fWaterLevel) / (vecLineStartPos.z - vecLineEndPos.z);

            vecLineEndPos = vecLineStartPos + m_aWheelRatios[i] * (vecLineEndPos - vecLineStartPos);
            vecLineEndPos.z = fWaterLevel;
            m_aWheelColPoints[i].SetPosition(vecLineEndPos);
            m_aWheelColPoints[i].SetNormal(0.0f, 0.0f, 1.0f);
            m_aWheelColPoints[i].SetSurfaceTypeB(SURFACE_TYPE_WATER_SHALLOW);
        }
    }
}

static TweakFloat WHEEL_RATIO_BURST_MULT = 0.25f;
static TweakFloat WHEEL_RATIO_SINK_IN_SAND = 0.3f;
static TweakFloat WHEEL_RATIO_SINK_IN_SAND_OA1 = 0.2f;
static TweakFloat WHEEL_RATIO_SINK_IN_SAND_OA2 = 0.15f;
static TweakFloat WHEEL_RATIO_RAILTRACK_BUMP_MULT = 0.3f;
static TweakFloat WHEEL_RATIO_RAILTRACK_BUMP_DIST = 1.5f;
static TweakFloat WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED = 0.3f;

void CAutomobile::DoBurstAndSoftGroundRatios()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    float fForwardSpeed = CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()));

    for (int32 i = 0; i < 4; i++)
    {
        if (Damage.GetWheelStatus(i) == DT_WHEEL_MISSING)
        {
            m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        }
        else if (Damage.GetWheelStatus(i) == DT_WHEEL_BURST)
        {
            if (CGeneral::GetRandomNumberInRange(0, 98 + (uint8)(40.0f * fForwardSpeed)) < 100)
            {
                m_aWheelRatios[i] +=
                    WHEEL_RATIO_BURST_MULT * (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i];
                if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                    m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
            }
        }
        else if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT &&
                 g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[i].GetSurfaceTypeB()) == ADHESION_GROUP_SAND &&
                 GetModelIndex() != MODEL_RHINO)
        {
            float fSinkRatio = WHEEL_RATIO_SINK_IN_SAND;
            if (hFlagsLocal & HF_OFFROAD_ABILITIES_X2)
                fSinkRatio = WHEEL_RATIO_SINK_IN_SAND_OA2;
            else if (hFlagsLocal & HF_OFFROAD_ABILITIES)
                fSinkRatio = WHEEL_RATIO_SINK_IN_SAND_OA1;

            // sinks less the faster the car goes and the wetter the sand (at least 0.4 of fSinkRatio); the 0.3 divisor
            // could as well be SAND_WHEEL_BOGDOWN_LIMIT, which has the same value
            m_aWheelRatios[i] +=
                fSinkRatio *
                (1.0f - 0.7f * fForwardSpeed / WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED - 0.7f * CWeather::WetRoads > 0.4f
                     ? 1.0f - 0.7f * fForwardSpeed / WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED - 0.7f * CWeather::WetRoads
                     : 0.4f) *
                (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i];
            if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        }
        else if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT &&
                 m_aWheelColPoints[i].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK)
        {
            float fBumpAngle = WHEEL_RATIO_RAILTRACK_BUMP_DIST /
                               (0.5f * pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL));
            if (fForwardSpeed > WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED)
                fBumpAngle *= fForwardSpeed / WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED;

            float fWheelAngleFrac = m_aWheelPitchAngles[i] / fBumpAngle;
            fWheelAngleFrac -= CMaths::Floor(fWheelAngleFrac);

            float fNewWheelAngleFrac =
                (m_aWheelPitchAngles[i] + m_aWheelAngularVelocity[i] * CTimer::GetTimeStep()) / fBumpAngle;
            fNewWheelAngleFrac -= CMaths::Floor(fNewWheelAngleFrac);

            if ((m_aWheelAngularVelocity[i] > 0.0f && fNewWheelAngleFrac < fWheelAngleFrac) ||
                (m_aWheelAngularVelocity[i] < 0.0f && fNewWheelAngleFrac > fWheelAngleFrac))
            {
                float fWheelRatioAdd =
                    -WHEEL_RATIO_RAILTRACK_BUMP_MULT * (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i];

                m_aWheelRatios[i] = CMaths::Max(m_aWheelRatios[i] + fWheelRatioAdd, 0.2f);
            }
        }
    }
}

void CAutomobile::DoSoftGroundResistance(uint32 &nProcContFlags)
{
    if (((m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[0].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
         (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[1].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
         (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[2].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
         (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[3].GetSurfaceTypeB()) == ADHESION_GROUP_SAND)) &&
        GetModelIndex() != MODEL_RHINO && GetModelIndex() != MODEL_RCBANDIT)
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();
        // above SAND_WHEEL_BOGDOWN_LIMIT the speed resisted is capped at it and the resistance falls with speed;
        // below it the car is bogged down (the name is the original CU's, its use here inferred from the value)
        float fSpeedDampingMult;
        if (vecThisSpeed.MagnitudeSqr() > SAND_WHEEL_BOGDOWN_LIMIT * SAND_WHEEL_BOGDOWN_LIMIT)
        {
            fSpeedDampingMult = CMaths::Sqrt(vecThisSpeed.MagnitudeSqr());
            vecThisSpeed = SAND_WHEEL_BOGDOWN_LIMIT * vecThisSpeed / fSpeedDampingMult;
            fSpeedDampingMult =
                0.005f * (1.0f - 2.0f * fSpeedDampingMult < 0.2f ? 0.2f : 1.0f - 2.0f * fSpeedDampingMult);
        }
        else
        {
            m_nAutomobileFlags.bIsBoggedDownInSand = true;
            fSpeedDampingMult = 0.005f;
        }

        if (hFlagsLocal & HF_OFFROAD_ABILITIES_X2)
            fSpeedDampingMult *= 0.3f;
        else if (hFlagsLocal & HF_OFFROAD_ABILITIES)
            fSpeedDampingMult *= 0.6f;

        if (CWeather::WetRoads > 0.2f)
            fSpeedDampingMult *= 1.2f - CWeather::WetRoads;

        ApplyMoveForce(-fSpeedDampingMult * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);

        nProcContFlags |= 8;
    }
    else if (((m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT &&
               m_aWheelColPoints[0].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
              (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT &&
               m_aWheelColPoints[1].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
              (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT &&
               m_aWheelColPoints[2].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
              (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT &&
               m_aWheelColPoints[3].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK)) &&
             GetModelIndex() != MODEL_RHINO && GetModelIndex() != MODEL_RCBANDIT)
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();

        ApplyMoveForce(-CVehicle::ms_fRailTrackResistance * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);
    }
}

float ROLL_ONTO_WHEELS_FORCE = 0.0025f;

void CAutomobile::ProcessSuspension()
{
    float aWheelSpringForces[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float aWheelRatios[4] = {m_aWheelRatios[0], m_aWheelRatios[1], m_aWheelRatios[2], m_aWheelRatios[3]};
    CVector aWheelSpeeds[4];
    CVector aWheelDirections[4];
    CVector aWheelOffsets[4];

    float fForwardSpeed = CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()));

    int32 nLoops = 1;
    bool bRealWheel = true;  // unused
    // the rhino runs the suspension three times, the second and third with its middle wheels (the rear doors' extra
    // wheel positions and collision lines 5-10, below)
    if (GetModelIndex() == MODEL_RHINO)
        nLoops = 3;

    while (nLoops > 0)
    {
        for (int32 i = 0; i < 4; i++)
        {
            aWheelDirections[i] = -1.0f * GetMatrix().GetUp();

            if (aWheelRatios[i] < 1.0f)
                aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
            else
                aWheelOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
        }

        for (int32 i = 0; i < 4; i++)
        {
            if (aWheelRatios[i] < 1.0f)
            {
                float fSusBias = pHandling->fSuspensionBias;
                if (i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL)
                    fSusBias = 1.0f - fSusBias;

                if ((hFlagsLocal & (HF_HYDRAULICS_INSTALLED | HF_HYDRAULICS_GEOMETRY | HF_NPC_NEUTRAL_HANDLING)) ==
                        (HF_HYDRAULICS_INSTALLED | HF_HYDRAULICS_GEOMETRY | HF_NPC_NEUTRAL_HANDLING) &&
                    GetStatus() == STATUS_PHYSICS)
                    fSusBias = 0.5f;

                float fSusForce = pHandling->fSuspensionForce;
                if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) && fForwardSpeed < 0.15f)
                {
                    if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
                        fSusForce *= 1.5f;
                }
                else if (GetModelIndex() == MODEL_VORTEX)
                {
                    fSusForce *= 1.0f + 0.25f * CMaths::Abs(((CPlane *)this)->m_fThrottleControl);
                }

                if (CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) || GetModelIndex() == MODEL_VORTEX)
                    ApplySpringCollision(fSusForce, aWheelDirections[i], aWheelOffsets[i], aWheelRatios[i], fSusBias,
                                         aWheelSpringForces[i]);
                else
                    ApplySpringCollisionAlt(fSusForce, aWheelDirections[i], aWheelOffsets[i], aWheelRatios[i], fSusBias,
                                            m_aWheelColPoints[i].GetNormal(), aWheelSpringForces[i]);
            }
        }

        for (int32 i = 0; i < 4; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
            {
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
            }

            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[i].GetNormal().z > 0.35f)
                aWheelDirections[i] = -m_aWheelColPoints[i].GetNormal();
        }

        for (int32 i = 0; i < 4; i++)
        {
            float fSusDamping = pHandling->fSuspensionDamping;
            if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) && fSusDamping > HYDRAULIC_DAMPING && fForwardSpeed < 0.15f)
                fSusDamping = HYDRAULIC_DAMPING;

            if (aWheelRatios[i] < 0.99999f && !m_nAutomobileFlags.bIsMonsterTruck)
                ApplySpringDampening(fSusDamping, aWheelSpringForces[i], aWheelDirections[i], aWheelOffsets[i],
                                     aWheelSpeeds[i]);
        }

        nLoops--;

        // the model test comes first: the line table has one row for the whole condition (the two tests were folded
        // into one branch, so the rhino test's false edges reach the loop test instead of being threaded past it)
        if (GetModelIndex() == MODEL_RHINO && nLoops > 0)
        {
            CColModel &colModel = GetColModel();
            CCollisionData *pColData = colModel.GetCollisionData();
            float fDummy1, fDummy2;
            int nLineIndex[4] = {4, 7, 8, 11};

            if (nLoops == 2)
            {
                Door[REAR_LEFT_DOOR].GetExtraWheelPositions(aWheelRatios[0], fDummy1, fDummy2, aWheelRatios[1]);
                Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(aWheelRatios[2], fDummy1, fDummy2, aWheelRatios[3]);
            }
            else if (nLoops == 1)
            {
                Door[REAR_LEFT_DOOR].GetExtraWheelPositions(fDummy1, aWheelRatios[0], aWheelRatios[1], fDummy2);
                Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(fDummy1, aWheelRatios[2], aWheelRatios[3], fDummy2);
                nLineIndex[0] = 5;
                nLineIndex[1] = 6;
                nLineIndex[2] = 9;
                nLineIndex[3] = 10;
            }
            else
                continue;  // the original skips the wheel loop here and goes back to the loop test

            for (int i = 0; i < 4; i++)
            {
                aWheelOffsets[i] = pColData->m_pLineArray[nLineIndex[i]].m_vecStart +
                                   CVector(0.0f, 0.0f, -aWheelRatios[i] * m_fLineLength[i]);
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), aWheelOffsets[i]);
                fDummy1 = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                aWheelRatios[i] = (aWheelRatios[i] - fDummy1) / (1.0f - fDummy1);
            }
        }
    }

    float fRoll = -1111.1f;  // the DWARF's location list starts with this value: "no roll"
    float fSpeedLimit = 0.02f;
    float fRollForce = ROLL_ONTO_WHEELS_FORCE;
    if (GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE)
    {
        fSpeedLimit = 0.04f;
        fRollForce *= 2.0f;
    }

    // roll a car stuck on its side (only one side's wheels touching, nearly stopped) back onto its wheels
    if (fForwardSpeed < fSpeedLimit && m_aWheelRatios[0] == BILLS_EXTENSION_LIMIT &&
        m_aWheelRatios[1] == BILLS_EXTENSION_LIMIT &&
        (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT))
    {
        fRoll = 1.0f;
    }
    else if (fForwardSpeed < fSpeedLimit && m_aWheelRatios[2] == BILLS_EXTENSION_LIMIT &&
             m_aWheelRatios[3] == BILLS_EXTENSION_LIMIT &&
             (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT))
    {
        fRoll = -1.0f;
    }

    // vecTempRight is in a block of its own in the DWARF (from line 11501, 21 lines after fRollForce's): the test
    // of fRoll fits those lines, and jump threading folds it into the two tests above
    if (fRoll != -1111.1f)
    {
        CVector vecTempRight = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        if (CMaths::Abs(DotProduct(GetMatrix().GetRight(), vecTempRight)) < 0.6f)
        {
            CVector vecRollForce = fRollForce * fRoll * m_fTurnMass * GetMatrix().GetUp();
            CVector vecRollPoint =
                CModelInfo::GetBoundingBox(GetModelIndex()).GetBoundBoxMax().x * GetMatrix().GetRight();
            ApplyTurnForce(vecRollForce, vecRollPoint);
            vecRollForce =
                fRollForce * fRoll * m_fMass * CrossProduct(CVector(0.0f, 0.0f, 1.0f), GetMatrix().GetForward());
            ApplyMoveForce(vecRollForce);
        }
    }
}

void CAutomobile::ProcessCarWheelPair(int32 nWheel1, int32 nWheel2, float fSteerAngle, CVector *aWheelSpeeds,
                                      CVector *aWheelOffsets, float fAdhesiveScalar, float fDriveForce,
                                      float fFrictionForce, bool bFrontWheels)
{
    bool bDriveWheels = false;
    if (bFrontWheels && mod_HandlingManager.IsFrontWheelDrive(pHandling->nVehicleID))
        bDriveWheels = true;
    else if (!bFrontWheels && mod_HandlingManager.IsRearWheelDrive(pHandling->nVehicleID))
        bDriveWheels = true;

    float fTempSuspensionBias = 2.0f * pHandling->fSuspensionBias;
    if (!bFrontWheels)
        fTempSuspensionBias = 2.0f - fTempSuspensionBias;

    if (!bFrontWheels)
    {
        if (GetIsHandbrakeOn() && !(hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER))
        {
            fFrictionForce = 20000.0f;
        }
        else if (bDriveWheels && nBrakesOn)
        {
            float fBurnoutRotForce = BURNOUT_STEER_MULT * m_fTurnMass * CMaths::Min(1.0f, 3000.0f / m_fTurnMass);
            // the force and the point are swapped (kept as the original has them)
            ApplyTurnForce(aWheelOffsets[nWheel1], m_fSteerAngle * fBurnoutRotForce * GetMatrix().GetRight());
            fFrictionForce = 0.0f;
            fAdhesiveScalar = 0.0f;
        }
        else if (!(hFlagsLocal & HF_NOS_INSTALLED) && mod_HandlingManager.IsRearWheelDrive(pHandling->nVehicleID))
        {
            fAdhesiveScalar *= m_fTyreTemp;
        }
    }

    if (m_aWheelCounts[nWheel1] > 0.0f || m_aWheelCounts[nWheel2] > 0.0f)
    {
        float fSin, fCos;
        float fThrust, fAdhesiveLimit;
        float BRAKE_BIAS, TRACTION_BIAS;
        CVector vecForward, vecRight, vecTempStore;
        bool bSteeringWheels = false;
        tWheelState fTempWheelState;

        // a steering angle of -100 or less: these wheels don't steer (ProcessControl passes one for the fixed pair)
        if (fSteerAngle > -100.0f)
        {
            fSin = CMaths::Sin(fSteerAngle);
            fCos = CMaths::Cos(fSteerAngle);
            bSteeringWheels = true;
        }

        bool bNeutralHandling = GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE &&
                                (hFlagsLocal & HF_NPC_NEUTRAL_HANDLING);
        if (bFrontWheels)
        {
            BRAKE_BIAS = bNeutralHandling ? 1.0f : 2.0f * pHandling->fBrakeBias;
            TRACTION_BIAS = bNeutralHandling ? 1.0f : 2.0f * pHandling->fTractionBias;
        }
        else
        {
            BRAKE_BIAS = bNeutralHandling ? 1.0f : 2.0f - 2.0f * pHandling->fBrakeBias;
            TRACTION_BIAS = bNeutralHandling ? 1.0f : 2.0f - 2.0f * pHandling->fTractionBias;
        }

        if (m_aWheelCounts[nWheel1] > 0.0f)
        {
            fThrust = bDriveWheels ? fDriveForce : 0.0f;

            vecForward = GetMatrix().GetForward();
            float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nWheel1].GetNormal());
            vecForward -= fAlongNormal * m_aWheelColPoints[nWheel1].GetNormal();
            vecForward.Normalise();
            vecRight = CrossProduct(vecForward, m_aWheelColPoints[nWheel1].GetNormal());
            vecRight.Normalise();

            if (bSteeringWheels && GetModelIndex() != MODEL_HYDRA)
            {
                vecTempStore = fCos * vecForward - fSin * vecRight;
                vecRight = fSin * vecForward + fCos * vecRight;
                vecForward = vecTempStore;
            }

            m_aWheelColPoints[nWheel1].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nWheel1]);
            if (TreatAsPlayerForCollisions())
            {
                fAdhesiveLimit *= g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nWheel1].GetSurfaceTypeB());
                fAdhesiveLimit *= CMaths::Min(2.0f, fTempSuspensionBias * (4.0f * (1.0f - m_aWheelRatios[nWheel1]) *
                                                                           pHandling->fSuspensionForce));

                if ((hFlagsLocal & HF_OFFROAD_ABILITIES_X2) &&
                    g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel1].GetSurfaceTypeB()) > ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.4f;
                else if ((hFlagsLocal & HF_OFFROAD_ABILITIES) &&
                         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel1].GetSurfaceTypeB()) >
                             ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.15f;
            }

            fTempWheelState = m_aWheelState[nWheel1];

            if (Damage.GetWheelStatus(nWheel1) == DT_WHEEL_BURST)
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel1], aWheelOffsets[nWheel1], nNoOfContactWheels,
                             fThrust, fFrictionForce * BRAKE_BIAS,
                             TRACTION_BIAS * (fAdhesiveLimit * Damage.fWheelDamageEffect), nWheel1,
                             &m_aWheelLongitudinalSlip[nWheel1], &fTempWheelState, DT_WHEEL_BURST);
            else
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel1], aWheelOffsets[nWheel1], nNoOfContactWheels,
                             fThrust, fFrictionForce * BRAKE_BIAS, TRACTION_BIAS * fAdhesiveLimit, nWheel1,
                             &m_aWheelLongitudinalSlip[nWheel1], &fTempWheelState, DT_WHEEL_INTACT);

            if (bDriveWheels && m_fGasPedal < 0.0f && fTempWheelState == WS_SPINNING)
                m_aWheelState[nWheel1] = WS_ROLLING;
            else
                m_aWheelState[nWheel1] = fTempWheelState;
        }

        if (m_aWheelCounts[nWheel2] > 0.0f)
        {
            fThrust = bDriveWheels ? fDriveForce : 0.0f;

            vecForward = GetMatrix().GetForward();
            float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nWheel2].GetNormal());
            vecForward -= fAlongNormal * m_aWheelColPoints[nWheel2].GetNormal();
            vecForward.Normalise();
            vecRight = CrossProduct(vecForward, m_aWheelColPoints[nWheel2].GetNormal());
            vecRight.Normalise();

            if (bSteeringWheels)
            {
                vecTempStore = fCos * vecForward - fSin * vecRight;
                vecRight = fSin * vecForward + fCos * vecRight;
                vecForward = vecTempStore;
            }

            m_aWheelColPoints[nWheel2].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nWheel2]);
            if (TreatAsPlayerForCollisions())
            {
                fAdhesiveLimit *= g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nWheel2].GetSurfaceTypeB());
                fAdhesiveLimit *=
                    MIN(fTempSuspensionBias * (4.0f * (1.0f - m_aWheelRatios[nWheel2]) * pHandling->fSuspensionForce),
                        2.0f);

                if ((hFlagsLocal & HF_OFFROAD_ABILITIES_X2) &&
                    g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel2].GetSurfaceTypeB()) > ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.4f;
                else if ((hFlagsLocal & HF_OFFROAD_ABILITIES) &&
                         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel2].GetSurfaceTypeB()) >
                             ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.15f;
            }

            fTempWheelState = m_aWheelState[nWheel2];

            if (Damage.GetWheelStatus(nWheel2) == DT_WHEEL_BURST)
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel2], aWheelOffsets[nWheel2], nNoOfContactWheels,
                             fThrust, fFrictionForce * BRAKE_BIAS,
                             TRACTION_BIAS * (fAdhesiveLimit * Damage.fWheelDamageEffect), nWheel2,
                             &m_aWheelLongitudinalSlip[nWheel2], &fTempWheelState, DT_WHEEL_BURST);
            else
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel2], aWheelOffsets[nWheel2], nNoOfContactWheels,
                             fThrust, fFrictionForce * BRAKE_BIAS, TRACTION_BIAS * fAdhesiveLimit, nWheel2,
                             &m_aWheelLongitudinalSlip[nWheel2], &fTempWheelState, DT_WHEEL_INTACT);

            if (bDriveWheels && m_fGasPedal < 0.0f && fTempWheelState == WS_SPINNING)
                m_aWheelState[nWheel2] = WS_ROLLING;
            else
                m_aWheelState[nWheel2] = fTempWheelState;
        }
    }

    // without nitro, m_fTyreTemp is the rear tyres' heat: a burnout (brakes on, drive wheels spinning) raises it up
    // to 3, and it falls back to 1 (it scales the rear drive wheels' grip, above)
    if (!bFrontWheels && !(hFlagsLocal & HF_NOS_INSTALLED))
    {
        if (nBrakesOn && bDriveWheels &&
            (m_aWheelState[REAR_LEFT_WHEEL] == WS_SPINNING || m_aWheelState[REAR_RIGHT_WHEEL] == WS_SPINNING))
        {
            m_fTyreTemp += CTimer::GetTimeStep() * 0.001f;
            if (m_fTyreTemp > 3.0f)
                m_fTyreTemp = 3.0f;
        }
        else if (m_fTyreTemp > 1.0f)
        {
            m_fTyreTemp = (m_fTyreTemp - 1.0f) * CMaths::Pow(0.995f, CTimer::GetTimeStep()) + 1.0f;
        }
    }

    if (!(pHandling->mFlags & MF_IS_HELI))
    {
        if (m_aWheelCounts[nWheel1] <= 0.0f)
        {
            if (bDriveWheels && fDriveForce != 0.0f)
            {
                if (fDriveForce > 0.0f)
                {
                    if (m_aWheelAngularVelocity[nWheel1] < 1.0f)
                        m_aWheelAngularVelocity[nWheel1] -= 0.1f;
                }
                else
                {
                    if (m_aWheelAngularVelocity[nWheel1] > -1.0f)
                        m_aWheelAngularVelocity[nWheel1] += 0.05f;
                }
            }
            else
            {
                m_aWheelAngularVelocity[nWheel1] *= 0.95f;
            }

            m_aWheelPitchAngles[nWheel1] += m_aWheelAngularVelocity[nWheel1] * CTimer::GetTimeStep();
        }

        if (m_aWheelCounts[nWheel2] <= 0.0f)
        {
            if (bDriveWheels && fDriveForce != 0.0f)
            {
                if (fDriveForce > 0.0f)
                {
                    if (m_aWheelAngularVelocity[nWheel2] < 1.0f)
                        m_aWheelAngularVelocity[nWheel2] -= 0.1f;
                }
                else
                {
                    if (m_aWheelAngularVelocity[nWheel2] > -1.0f)
                        m_aWheelAngularVelocity[nWheel2] += 0.05f;
                }
            }
            else
            {
                m_aWheelAngularVelocity[nWheel2] *= 0.95f;
            }

            m_aWheelPitchAngles[nWheel2] += m_aWheelAngularVelocity[nWheel2] * CTimer::GetTimeStep();
        }
    }
}

float CAutomobile::GetCarRoll()
{
    float fRoll = GetMatrix().GetRight().Magnitude2D();

    // one line in the original (11793: the load at 25, the test at 5, the vneg at 46, which fits
    // `if(GetMatrix().GetUp().z < 0.0f) fRoll = -1 * fRoll;`; the spelling of the negation is unconfirmed)
    // clang-format off
    if (GetMatrix().GetUp().z < 0.0f) fRoll = -1 * fRoll;
    // clang-format on
    fRoll = CMaths::ATan2(GetMatrix().GetRight().z, fRoll);
    fRoll = RADTODEG(fRoll);

    return fRoll;
}

float CAutomobile::GetCarPitch()
{
    // the line table's columns (11804: 25, 5, 42) fit `if(GetMatrix().GetUp().z < 0.0f) fPitch = -fPitch;`
    float fPitch = GetMatrix().GetForward().Magnitude2D();

    if (GetMatrix().GetUp().z < 0.0f)
        fPitch = -fPitch;
    return CMaths::ATan2(GetMatrix().GetForward().z, fPitch);
}

static TweakFloat KART_WHEEL_SKID_MULT = 1.5f;

float CAutomobile::FindWheelWidth(bool bRear)
{
    float fWidth = 0.25f;
    fWidth *= ((CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetWheelScale(!bRear) / 0.7f;

    if (bRear && (hFlagsLocal & (HF_WHEEL_R_NARROW_X2 | HF_WHEEL_R_NARROW | HF_WHEEL_R_WIDE | HF_WHEEL_R_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_R_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_R_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE_X2)
            fWidth *= 1.25f;
    }
    else if (!bRear &&
             (hFlagsLocal & (HF_WHEEL_F_NARROW_X2 | HF_WHEEL_F_NARROW | HF_WHEEL_F_WIDE | HF_WHEEL_F_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_F_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_F_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE_X2)
            fWidth *= 1.25f;
    }

    if (m_nModelIndex == MODEL_KART)
        fWidth *= KART_WHEEL_SKID_MULT;

    return fWidth;
}

void CAutomobile::DoHeliDustEffect(float power, float radiusMult)
{
    // a heli's m_aWheelAngularVelocity[1] is its rotor speed (it flies above 0.15): the dust starts at three quarters
    // of that. The constant is 0x3de66667 (0.15f * 0.75f), not 0.1125f (0x3de66666): its real spelling is unconfirmed
    if (GetVehicleType() == VEHICLE_TYPE_PLANE ||
        (GetVehicleType() == VEHICLE_TYPE_HELI && m_aWheelAngularVelocity[1] > 0.15f * 0.75f))
    {
        bool bGround = false;  // unused
        float waterlevel = -1000.0f;

        CColPoint testColPoint;
        CEntity *testEntity;
        bool returnVal = CWorld::ProcessVerticalLine(GetPosition(), -1000.0f, testColPoint, testEntity, true, false,
                                                     false, false, false, false, NULL);
        float landlevel = testColPoint.GetPosition().z;
        uint8 surfaceType = testColPoint.GetSurfaceTypeB();
        bool8 isSand = g_surfaceInfos.IsSand(surfaceType);

        bool8 isWater = false;
        if (CWaterLevel::GetWaterLevel(GetPosition().x, GetPosition().y, GetPosition().z, &waterlevel, false, NULL))
        {
            if (waterlevel > landlevel)
            {
                landlevel = waterlevel;
                isWater = true;
            }
        }

        float fRadius = 30.0f;
        if (GetModelIndex() == MODEL_RCGOBLIN || GetModelIndex() == MODEL_RCRAIDER)
            fRadius = 3.0f;

        fRadius *= radiusMult;

        float distToCamSqr = (GetPosition() - TheCamera.GetPosition()).MagnitudeSqr();
        if (distToCamSqr < 50.0f * 50.0f && GetPosition().z - landlevel < fRadius)
        {
            if (EVERY_N_FRAMES(20))
            {
                float fleeRange = 20.0f;
                if (GetModelIndex() == MODEL_HYDRA)
                    fleeRange = 30.0f;

                if (GetPosition().z - landlevel < fleeRange)
                {
                    CEventDanger event(this, fleeRange);
                    GetEventGlobalGroup()->Add(event, false);
                }
            }

            if (m_fxSysHeliDust == NULL)
            {
                CVector offsetPos(0.0f, 0.0f, 0.0f);
                m_fxSysHeliDust = g_fxMan.CreateFxSystem("heli_dust", &offsetPos, NULL, true);
                if (m_fxSysHeliDust)
                {
                    m_fxSysHeliDust->SetLocalParticles(true);
                    m_fxSysHeliDust->Play();
                }
            }

            if (m_fxSysHeliDust)
            {
                float playTime = (fRadius - (GetPosition().z - landlevel)) / fRadius;
                playTime *= power;
                playTime = playTime * playTime;

                if (playTime > m_heliDustRatio)
                    m_heliDustRatio = m_heliDustRatio + 0.04f < playTime ? m_heliDustRatio + 0.04f : playTime;
                else if (playTime < m_heliDustRatio)
                    m_heliDustRatio = m_heliDustRatio - 0.04f > playTime ? m_heliDustRatio - 0.04f : playTime;

                m_fxSysHeliDust->SetConstTime(true, m_heliDustRatio);

                CVector effectPos = GetPosition();
                effectPos.z = landlevel;

                m_fxSysHeliDust->SetOffsetPos(&effectPos);

                // heli_dust's three prims: 0 dust, 1 sand, 2 spray
                if (isWater)
                {
                    m_fxSysHeliDust->EnablePrim(0, false);
                    m_fxSysHeliDust->EnablePrim(1, false);
                    m_fxSysHeliDust->EnablePrim(2, true);
                }
                else if (isSand)
                {
                    m_fxSysHeliDust->EnablePrim(0, false);
                    m_fxSysHeliDust->EnablePrim(1, true);
                    m_fxSysHeliDust->EnablePrim(2, false);
                }
                else
                {
                    m_fxSysHeliDust->EnablePrim(0, true);
                    m_fxSysHeliDust->EnablePrim(1, false);
                    m_fxSysHeliDust->EnablePrim(2, false);
                }
            }
            return;
        }
    }

    if (m_fxSysHeliDust)
    {
        m_fxSysHeliDust->Kill();
        m_fxSysHeliDust = NULL;
        m_heliDustRatio = 0.0f;
    }
}

bool8 CAutomobile::IsInAir()
{
    if (m_nPhysicalFlags.bCoorsFrozenByScript)
        return true;

    if (m_nPhysicalFlags.bIsInWater || m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT ||
        m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT ||
        m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT ||
        (GetMoveSpeed().x == 0.0f && GetMoveSpeed().y == 0.0f && GetMoveSpeed().z == 0.0f))
        return false;

    return true;
}
