#include "Planes.h"
#include "component.h"
#include "../Maths/Quaternion.h"
#include "../Renderer/Shadows.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColLine.h"
#include "Heli.h"
#include "../Collision/ColBox.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Control/carctrl.h"
#include "../Control/darkel.h"
#include "../Animation/CutsceneMgr.h"
#include "../Control/gamelogic.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/Fire.h"
#include "../Core/Stats.h"
#include "../Core/General.h"
#include "../Core/player.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Event/Events.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Renderer/specialfx.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Weapons/explosion.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define PLANE_GEAR_DOWN_HEIGHT 30.0f  // this close to the ground the landing gear comes down unless accelerating
#define PAD_PEDAL_DEADZONE 10  // accelerate and brake below this count as released
#define PLANE_DAMAGE_SMOKE_DIST_SQR 6400.0f  // damage smoke is drawn within this of the camera (always for the player)

bool CPlane::GenPlane_Active = true;
float CPlane::ANDROM_COL_ANGLE_MULT = 0.00015f;
int16 CPlane::HARRIER_NOZZLE_ROTATE_LIMIT = 5000;
int16 CPlane::HARRIER_NOZZLE_SWITCH_LIMIT = 3000;
float CPlane::PLANE_MIN_PROP_SPEED = 0.05f;
float CPlane::PLANE_STD_PROP_SPEED = 0.18f;
float CPlane::PLANE_MAX_PROP_SPEED = 0.34f;
float CPlane::PLANE_ROC_PROP_SPEED = 0.01f;

Int32 CPlane::GenPlane_Status;
Int32 CPlane::GenPlane_ModelIndex;
UInt32 CPlane::GenPlane_LastTimeGenerated;

float HARRIER_NOZZLE_ROTATERATE = 25.0f;

CVector vecRCBaronGunPos(0.0f, 0.45f, 0.0f);

CPlane::CPlane(int nModelIndex, UInt8 CreatedBy)
    : CAutomobile(nModelIndex, CreatedBy, true)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    m_vehicleType = VEHICLE_TYPE_PLANE;

    m_fYawControl = 0.0f;
    m_fPitchControl = 0.0f;
    m_fRollControl = 0.0f;
    m_fThrottleControl = 0.0f;
    m_fScriptThrottleControl = 1.0f;

    m_fEngineSpeed = 0.0f;
    m_fPropellerAngle = 0.0f;
    m_fLGearAngle = 0.0f;
    m_nStallCounter = 0;

    m_TakeOffDirection = 0.0f;
    m_FlightDirection = 0.0f;
    m_FlightDirectionAvoidingTerrain = 0.0f;
    m_LowestFlightHeight = 15.0f;
    m_DesiredHeight = 25.0f;
    m_MinHeightAboveTerrain = 20.0f;

    m_OldTilt = 0.0f;
    m_OnGroundTimer = 0;
    m_fPreviousRoll = 0.0f;

    if (GetModelIndex() != MODEL_VORTEX)
        m_nPhysicalFlags.bFlyer = true;

    ExtendedRemovalRange = 255;
    m_nVehicleFlags.bIsBig = true;

    m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;

    switch (nModelIndex)
    {
    case MODEL_RUSTLER:
    case MODEL_CROPDUST:
    case MODEL_HYDRA:
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(PI * 0.6f, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
        break;
    case MODEL_SHAMAL:
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.75f, 0.0f, DOOR_DIRN_POS_Z, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
        // the plane's model keeps parts it hides in the car's wheel frames
        RwObject *pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_LF]);
        pRwObject->flags = 0;
        break;
    }
    case MODEL_NEVADA:
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        break;
    case MODEL_VORTEX:
        if (BouncingPanels[0].GetCompIndex() == -1)
            BouncingPanels[0].SetPanel(21, 1, -0.25f);
        break;
    case MODEL_STUNT:
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(PI * 0.6f, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
        RwObject *pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_LR]);
        pRwObject->flags = 0;
        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_RR]);
        pRwObject->flags = 0;
        break;
    }
    }

    for (int i = 0; i < 4; i++)
    {
        CVector posn1, posn2;
        pModelInfo->GetWheelPosn(i, posn1, false);
        pModelInfo->GetWheelPosn(i, posn2, true);
        m_aWheelSuspensionHeights[i] = m_aWheelSuspensionHeights[i] - posn1.z + posn2.z;
    }

    m_nDamageControlWaveCounter = 0;
    m_GunflashFxPtrs = NULL;
    m_FiringRateMultiplier = 16;
    m_FireMissilePressedTime = 0;
    m_pLastMissileTarget = NULL;

    for (int32 i = 0; i < 4; i++)
        m_fxSysNozzle[i] = NULL;
    m_fxSysFire = NULL;

    if (GetModelIndex() == MODEL_HYDRA)
        m_nSuspensionHydraulics = HARRIER_NOZZLE_ROTATE_LIMIT;

    m_fxActive = false;
}

CPlane::~CPlane()
{
    if (m_GunflashFxPtrs)
    {
        for (int i = 0; i < GetPlaneNumGuns(); i++)
        {
            if (m_GunflashFxPtrs[i])
            {
                m_GunflashFxPtrs[i]->Kill();
                g_fxMan.DestroyFxSystem(m_GunflashFxPtrs[i]);
            }
        }

        delete[] m_GunflashFxPtrs;
        m_GunflashFxPtrs = NULL;
    }

    for (int32 i = 0; i < 4; i++)
    {
        if (m_fxSysNozzle[i])
        {
            m_fxSysNozzle[i]->Kill();
            m_fxSysNozzle[i] = NULL;
        }
    }

    if (m_fxSysFire)
    {
        m_fxSysFire->Kill();
        m_fxSysFire = NULL;
    }

    m_VehicleAudioEntity.Terminate();
}

void CPlane::ProcessControl()
{
    if (GetStatus() == STATUS_PLAYER && (GetModelIndex() == MODEL_CROPDUST || GetModelIndex() == MODEL_STUNT))
    {
        int32 playerId = 0;
        if (pDriver && pDriver->GetPedType() == PEDTYPE_PLAYER2)
            playerId = 1;
        CPad *pPad = CPad::GetPad(playerId);

        if (CHID::IsReleased(HID_MAPPING_TOGGLE_LANDING_GEAR) == true)
            m_fxActive = !m_fxActive;
    }

    if (m_fxActive)
    {
        if (!m_nVehicleFlags.bEngineOn || m_nVehicleFlags.bIsDrowning || pDriver == NULL)
            m_fxActive = false;
    }

    if (GetModelIndex() == MODEL_SKIMMER)
    {
        for (int i = 0; i < 4; i++)
            Damage.SetWheelStatus(i, DT_WHEEL_MISSING);
    }

    CAutomobile::ProcessControl();

    m_VehicleAudioEntity.m_nStallCounter = m_nStallCounter;
    if (m_nStallCounter)
        m_nStallCounter = 0;

    ProcessWeapons();

    if (GetModelIndex() == MODEL_VORTEX)
    {
        for (int i = 0; i < 4; i++)
            m_aWheelState[i] = WS_ROLLING;
    }

    if (m_fxSysFire)
    {
        m_fireTime -= CTimer::GetTimeElapsedInMilliseconds();

        RwMatrix fireMat;
        m_fxSysFire->GetCompositeMatrix(&fireMat);
        RwV3d *pFirePos = RwMatrixGetPos(&fireMat);

        CVector vel = -m_vecMoveSpeed * 5.0f;

        FxPrtMult_c fxMults(0.0f, 0.0f, 0.0f, 0.2f, 1.0f, 1.0f, 0.1f);
        g_fx.m_fxSysSmokeHuge->AddParticle(pFirePos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
        g_fx.m_fxSysSmokeHuge->AddParticle(pFirePos, &vel, 0.05f, &fxMults, -1.0f, 1.2f, 0.6f, false);

        if (m_fireTime <= 0 || m_nVehicleFlags.bIsDrowning)
        {
            m_fxSysFire->Kill();
            m_fxSysFire = NULL;
        }
    }
}

static TweakFloat PLANE_RETRACT_GEAR_RATE = 0.02f;  // m_fLGearAngle's change per time step

void CPlane::ProcessControlInputs(uint8 CtrlNum)
{
    float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
    float fRollControl = CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / 128.0f;
    float fPitchControl = CPad::GetPad(CtrlNum)->GetSteeringUpDown() / 128.0f;

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
    {
        float fStickX = CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x * 0.12f;
        float fStickY = CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y * 0.08f;

        if (CHID::IsPressed(HID_MAPPING_FLIGHT_ALT_LEFT, NULL))
            fStickX = -1.0f;

        if (CHID::IsPressed(HID_MAPPING_FLIGHT_ALT_RIGHT, NULL))
            fStickX = 1.0f;

        if (CHID::IsPressed(HID_MAPPING_FLIGHT_ALT_UP, NULL))
            fStickY = -1.0f;

        if (CHID::IsPressed(HID_MAPPING_FLIGHT_ALT_DOWN, NULL))
            fStickY = 1.0f;

        float fSensitivityX = MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.5f + 0.5f;
        float fSensitivityY = MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.5f + 0.5f;

        fRollControl = fStickX * fSensitivityX;
        fPitchControl = fStickY * fSensitivityY;

        if (GetModelIndex() == MODEL_STUNT)
        {
            fRollControl *= 0.75f;
            fPitchControl *= 0.75f;
        }
    }

    m_fRollControl += (fRollControl - m_fRollControl) * (CTimer::GetTimeStep() * 0.069f);
    m_fPitchControl += (fPitchControl - m_fPitchControl) * (CTimer::GetTimeStep() * 0.069f);

    m_fRollControl = MIN(MAX(m_fRollControl, -1.0f), 1.0f);
    m_fPitchControl = MIN(MAX(m_fPitchControl, -1.0f), 1.0f);

    float fYawControl = CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / 128.0f;
    if (GetModelIndex() == MODEL_VORTEX)
    {
        m_fYawControl = m_fYawControl + (CTimer::GetTimeStep() * 0.02f) * (fYawControl - m_fYawControl);
        m_fYawControl +=
            (CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / 128.0f - m_fYawControl) * 0.2f * CTimer::GetTimeStep();
    }
    else
    {
        m_fYawControl = m_fYawControl + (CTimer::GetTimeStep() * 0.069f) * (fYawControl - m_fYawControl);
    }

    m_fYawControl = MIN(MAX(m_fYawControl, -1.0f), 1.0f);

    SetSteerAngle(m_fYawControl * (pHandling->fSteeringLock * -PI / 180.0f) * MAX(0.1f, 1.0f - fSpeed));

    if (GetModelIndex() == MODEL_VORTEX && CPad::GetPad(CtrlNum)->GetHandBrake())
    {
        SetSteerAngle(GetSteerAngle() * 1.5f);
        m_fYawControl *= 1.5f;
    }

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
    {
        m_fThrottleControl = 0.0f;

        float fThrottle = 0.0f;

        if (CHID::IsPressed(HID_MAPPING_ACCELERATE, &fThrottle) == true)
            m_fThrottleControl = fThrottle;

        if (CHID::IsPressed(HID_MAPPING_BRAKE, &fThrottle) == true)
            m_fThrottleControl = -fThrottle;

        if (CHID::IsPressed(HID_MAPPING_ACCELERATE, NULL) == true && CHID::IsPressed(HID_MAPPING_BRAKE, NULL) == true)
            m_fThrottleControl = 0.0f;
    }
    else
    {
        m_fThrottleControl = (CPad::GetPad(CtrlNum)->GetAccelerate() - CPad::GetPad(CtrlNum)->GetBrake()) / 255.0f;
    }

    bool bToggleLandingGear = false;

    bool bGroundFound = false;
    float landlevel =
        CWorld::FindGroundZFor3DCoord(GetPosition().x, GetPosition().y, GetPosition().z, &bGroundFound, NULL);
    float fHeightFromGround = GetPosition().z - landlevel;

    if (bGroundFound && fHeightFromGround <= PLANE_GEAR_DOWN_HEIGHT)
    {
        if (!CPad::GetPad(CtrlNum)->GetAccelerate() && m_fLGearAngle == 1.0f)
            bToggleLandingGear = true;
    }
    else
    {
        if (m_fLGearAngle == 0.0f)
            bToggleLandingGear = true;
    }

    if ((CHID::IsReleased(HID_MAPPING_TOGGLE_LANDING_GEAR) == true || bToggleLandingGear) &&
        m_aWheelRatios[0] == 1.0f && m_aWheelRatios[1] == 1.0f && m_aWheelRatios[2] == 1.0f &&
        m_aWheelRatios[3] == 1.0f && pFlyingHandling->fGearUpResMult < 1.0f && GetModelIndex() != MODEL_RCBARON)
    {
        if (m_fLGearAngle == 0.0f)
        {
            m_fLGearAngle += CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;

            Damage.m_Wheel[0] = Damage.m_Wheel[1] = Damage.m_Wheel[2] = Damage.m_Wheel[3] = DT_WHEEL_MISSING;
        }
        else if (m_fLGearAngle == 1.0f)
        {
            m_fLGearAngle = CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE - 1.0f;
        }
        else
        {
            m_fLGearAngle = -m_fLGearAngle;
        }
    }
    else if (m_fLGearAngle < 0.0f)
    {
        m_fLGearAngle += CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;
        if (m_fLGearAngle >= 0.0f)
            SetGearDown();
    }
    else if (m_fLGearAngle > 0.0f && m_fLGearAngle < 1.0f)
    {
        m_fLGearAngle += CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;
        if (m_fLGearAngle >= 1.0f)
            SetGearUp();
    }

    static int nKeyboardSuspensionDirection = 1;

    if (GetModelIndex() == MODEL_HYDRA)
    {
        if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH || CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
        {
            if (fSpeed > 0.15f && CPad::GetPad(CtrlNum)->GetAccelerate())
            {
                m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
                // original bug (probably): the angle is subtracted from the step rather than the step from the
                // angle, so accelerating swings the nozzles back to (about) level at once
                m_nSuspensionHydraulics =
                    MAX(0.0f, -m_nSuspensionHydraulics + HARRIER_NOZZLE_ROTATERATE * CTimer::GetTimeStep());

                if (m_nSuspensionHydraulics > HARRIER_NOZZLE_ROTATE_LIMIT)
                    m_nSuspensionHydraulics = HARRIER_NOZZLE_ROTATE_LIMIT;
            }

            if (fSpeed < 0.88f && CPad::GetPad(CtrlNum)->GetBrake())
            {
                m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
                m_nSuspensionHydraulics =
                    MAX(0.0f, HARRIER_NOZZLE_ROTATERATE * CTimer::GetTimeStep() + m_nSuspensionHydraulics);
            }
        }
        else if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        {
            m_nSuspensionHydraulics =
                MIN(MAX(0.0f, m_nSuspensionHydraulics +
                                  CTimer::GetTimeStep() * (HARRIER_NOZZLE_ROTATERATE * nKeyboardSuspensionDirection)),
                    HARRIER_NOZZLE_ROTATE_LIMIT);

            if (CHID::IsReleased(HID_MAPPING_FLIGHT_DESCEND) == true)
                nKeyboardSuspensionDirection *= -1.0f;
        }

        if (m_nSuspensionHydraulics > HARRIER_NOZZLE_ROTATE_LIMIT)
            m_nSuspensionHydraulics = HARRIER_NOZZLE_ROTATE_LIMIT;
    }

    SetIsHandbrakeOn(false);

    SetGasPedal(0.0f);

    if (fSpeed > 0.0f && CPad::GetPad(CtrlNum)->GetBrake())
    {
        if (fSpeed > 0.35f)
            SetBrakePedal(CPad::GetPad(CtrlNum)->GetBrake() * 0.5f / 255.0f);
        else
            SetBrakePedal(CPad::GetPad(CtrlNum)->GetBrake() / 255.0f);
    }
    else if (m_vecMoveSpeed.Magnitude() < 0.1f && CPad::GetPad(CtrlNum)->GetBrake() < PAD_PEDAL_DEADZONE &&
             CPad::GetPad(CtrlNum)->GetAccelerate() < PAD_PEDAL_DEADZONE)
    {
        SetBrakePedal(0.5f);
    }
    else
    {
        SetBrakePedal(0.0f);
    }

    if (CPad::GetPad(CtrlNum)->DisablePlayerControls)
    {
        SetBrakePedal(1.0f);
        SetIsHandbrakeOn(true);
        SetGasPedal(0.0f);

        FindPlayerPed(-1)->KeepAreaAroundPlayerClear();

        float Speed = m_vecMoveSpeed.Magnitude();
        if (Speed > 0.28f)
            SetMoveSpeed(m_vecMoveSpeed * (0.28f / Speed));
    }
}

float PLANE_DAMAGE_WAVE_COUNTER_VAR = 0.75f;

void CPlane::ProcessFlyingCarStuff()
{
    if (CTimer::GetTimeStep() <= 0.0f)
        return;

    CVector vecSmokePosn;
    m_nDamageControlWaveCounter += (uint32)(CTimer::GetTimeElapsedInMilliseconds() *
                                            CGeneral::GetRandomNumberInRange(1.0f - PLANE_DAMAGE_WAVE_COUNTER_VAR,
                                                                             1.0f + PLANE_DAMAGE_WAVE_COUNTER_VAR));
    float fDamageControlSpeed = MIN(m_vecMoveSpeed.Magnitude() * 3.0f, 1.0f);

    float fApplyYawControl = m_fYawControl;
    float fApplyPitchControl = m_fPitchControl;
    float fApplyRollControl = m_fRollControl;

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && GetStatus() == STATUS_PLAYER)
    {
        Damage.SetAeroplaneCompStatus(PLANE_STATIC_PROP, DT_PLANE_MISSING);
        Damage.SetAeroplaneCompStatus(PLANE_MOVING_PROP, DT_PLANE_MISSING);

        fApplyYawControl += 0.5f;
        if (CMaths::Abs(GetRoll()) < 3.0f * PI / 4.0f)
            fApplyRollControl += 0.75f;
        if (CMaths::Abs(GetRoll()) > PI / 2.0f)
            fApplyPitchControl += 0.5f;
    }

    if (GetModelIndex() != MODEL_RCBARON)
    {
        for (int nComp = PLANE_STATIC_PROP; nComp < MAX_PLANE_NODES; nComp++)
        {
            float fDamageRatio = 0.0f;
            int nDamageLevel = Damage.GetAeroplaneCompStatus(nComp);

            // node test first: LLVM still tests the level first, but the greedy allocator then gives the loop the
            // original's registers (fDamageRatio in s19); the line table has the node load at the condition's start
            if (m_aCarNodes[nComp] && nDamageLevel > 0)
            {
                int nBounceIndex = -1;
                for (int i = 0; i < 4; i++)  // original bug: reads past BouncingPanels[2] into ChassisDoor
                {
                    if (BouncingPanels[i].m_nComponentIndex == nComp)
                    {
                        nBounceIndex = i;
                        break;
                    }
                }

                switch (nComp)
                {
                case PLANE_STATIC_PROP:
                case PLANE_MOVING_PROP:
                case PLANE_STATIC_PROP2:
                case PLANE_MOVING_PROP2:
                {
                    static float PLANE_THROTTLE_DAMAGE_MULT = 0.2f;
                    static float PLANE_THROTTLE_DAMAGE_VAR = 0.8f;
                    static uint32 PLANE_THROTTLE_WAVE_PERIOD = 2500;

                    if (m_fThrottleControl > 0.0f)
                    {
                        m_fThrottleControl +=
                            PLANE_THROTTLE_DAMAGE_MULT * nDamageLevel * nDamageLevel * CTimer::GetTimeStep() *
                            CGeneral::GetRandomNumberInRange(1.0f - PLANE_THROTTLE_DAMAGE_VAR,
                                                             1.0f + PLANE_THROTTLE_DAMAGE_VAR) *
                            (CMaths::Sin(m_nDamageControlWaveCounter * TWOPI / PLANE_THROTTLE_WAVE_PERIOD) - 1.0f);
                    }

                    fDamageRatio = 0.5f * nDamageLevel;
                    break;
                }
                case PLANE_RUDDER:
                {
                    static float PLANE_YAW_DAMAGE_VAR = 0.05f;
                    static float PLANE_YAW_DAMAGE_BOUNCEVAR = 0.002f;
                    static float PLANE_YAW_DAMAGE_BOUNCEMULT = -10.0f;

                    m_fYawControl *= (1.0f - 0.2f * nDamageLevel);
                    m_fYawControl += nDamageLevel * nDamageLevel * fDamageControlSpeed *
                                     CGeneral::GetRandomNumberInRange(-PLANE_YAW_DAMAGE_VAR, PLANE_YAW_DAMAGE_VAR) *
                                     CTimer::GetTimeStep();
                    fApplyYawControl = m_fYawControl;

                    if (nBounceIndex >= 0)
                    {
                        BouncingPanels[nBounceIndex].m_vecBounceTurnSpeed.y +=
                            nDamageLevel * nDamageLevel * fDamageControlSpeed *
                            CGeneral::GetRandomNumberInRange(-PLANE_YAW_DAMAGE_BOUNCEVAR, PLANE_YAW_DAMAGE_BOUNCEVAR) *
                            CTimer::GetTimeStep();

                        fApplyYawControl +=
                            PLANE_YAW_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                    }

                    fDamageRatio = 0.2f * nDamageLevel;
                    break;
                }
                case PLANE_ELEVATOR_L:
                case PLANE_ELEVATOR_R:
                {
                    static float PLANE_PITCH_DAMAGE_VAR = 0.05f;
                    static float PLANE_PITCH_DAMAGE_BOUNCEVAR = 0.002f;
                    static float PLANE_PITCH_DAMAGE_BOUNCEMULT = -10.0f;

                    m_fPitchControl *= (1.0f - 0.2f * nDamageLevel);
                    m_fPitchControl +=
                        nDamageLevel * nDamageLevel * fDamageControlSpeed *
                        CGeneral::GetRandomNumberInRange(-PLANE_PITCH_DAMAGE_VAR, PLANE_PITCH_DAMAGE_VAR) *
                        CTimer::GetTimeStep();
                    fApplyPitchControl = m_fPitchControl;

                    if (nBounceIndex >= 0)
                    {
                        BouncingPanels[nBounceIndex].m_vecBounceTurnSpeed.y +=
                            nDamageLevel * nDamageLevel * fDamageControlSpeed *
                            CGeneral::GetRandomNumberInRange(-PLANE_PITCH_DAMAGE_BOUNCEVAR,
                                                             PLANE_PITCH_DAMAGE_BOUNCEVAR) *
                            CTimer::GetTimeStep();

                        fApplyPitchControl +=
                            PLANE_PITCH_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                    }

                    fDamageRatio = 0.15f * nDamageLevel;
                    break;
                }
                case PLANE_AILERON_L:
                case PLANE_AILERON_R:
                {
                    static float PLANE_ROLL_DAMAGE_VAR = 0.05f;
                    static float PLANE_ROLL_DAMAGE_BOUNCEVAR = 0.002f;
                    static float PLANE_ROLL_DAMAGE_BOUNCEMULT = 10.0f;

                    m_fRollControl *= (1.0f - 0.2f * nDamageLevel);
                    m_fRollControl += nDamageLevel * nDamageLevel * fDamageControlSpeed *
                                      CGeneral::GetRandomNumberInRange(-PLANE_ROLL_DAMAGE_VAR, PLANE_ROLL_DAMAGE_VAR) *
                                      CTimer::GetTimeStep();
                    fApplyRollControl = m_fRollControl;

                    if (nBounceIndex >= 0)
                    {
                        BouncingPanels[nBounceIndex].m_vecBounceTurnSpeed.y +=
                            nDamageLevel * nDamageLevel * fDamageControlSpeed *
                            CGeneral::GetRandomNumberInRange(-PLANE_ROLL_DAMAGE_BOUNCEVAR,
                                                             PLANE_ROLL_DAMAGE_BOUNCEVAR) *
                            CTimer::GetTimeStep();

                        if (nComp == PLANE_AILERON_L)
                            fApplyRollControl +=
                                PLANE_ROLL_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                        else
                            fApplyRollControl -=
                                PLANE_ROLL_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                    }

                    fDamageRatio = 0.25f * nDamageLevel;
                    break;
                }
                }
            }

            if (fDamageRatio > 0.0f && !m_nVehicleFlags.bIsDrowning &&
                (fDamageControlSpeed > 0.3f || (CGeneral::GetRandomNumber() & 7) == 0))
            {
                CVector camToVeh = GetPosition() - TheCamera.GetPosition();
                float distToVehSqr = camToVeh.MagnitudeSqr();

                if ((distToVehSqr < PLANE_DAMAGE_SMOKE_DIST_SQR || GetStatus() == STATUS_PLAYER) && m_aCarNodes[nComp])
                {
                    vecSmokePosn = CVector(*RwMatrixGetPos(RwFrameGetMatrix(m_aCarNodes[nComp])));
                    vecSmokePosn = GetMatrix() * vecSmokePosn;

                    FxPrtMult_c fxMults(0.0f, 0.0f, 0.0f, 0.2f, 1.0f, 1.0f, fDamageRatio);
                    RwV3d velAdd = 0.25f * m_vecMoveSpeed * 50.0f;
                    velAdd.x *= CGeneral::GetRandomNumberInRange(0.9f, 1.1f);
                    velAdd.y *= CGeneral::GetRandomNumberInRange(0.9f, 1.1f);
                    velAdd.z *= CGeneral::GetRandomNumberInRange(0.9f, 1.1f);
                    fxMults.m_life = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    vecSmokePosn.x += CGeneral::GetRandomNumberInRange(-fDamageRatio, fDamageRatio);
                    vecSmokePosn.y += CGeneral::GetRandomNumberInRange(-fDamageRatio, fDamageRatio);
                    vecSmokePosn.z += CGeneral::GetRandomNumberInRange(-fDamageRatio, fDamageRatio);
                    g_fx.m_fxSysSmokeHuge->AddParticle(&vecSmokePosn, &velAdd, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f,
                                                       false);
                }
            }
        }
    }

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_PLAYER_REMOTE)
    {
        float fDesEngineSpeed = PLANE_STD_PROP_SPEED;
        if (m_fThrottleControl > 0.0f)
            fDesEngineSpeed += m_fThrottleControl * (PLANE_MAX_PROP_SPEED - PLANE_STD_PROP_SPEED);
        else if (m_fThrottleControl < 0.0f)
            fDesEngineSpeed += m_fThrottleControl * (PLANE_STD_PROP_SPEED - PLANE_MIN_PROP_SPEED);

        if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE)
        {
            eFlightModel nType = m_nModelIndex == MODEL_RCBARON ? FLIGHTMODEL_RCPLANE : FLIGHTMODEL_PLANE;
            if (HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
            {
                fDesEngineSpeed *= CMaths::Max(0.0f, HeightAboveCeiling(GetPosition().z, nType) / 50.0f);
                m_fThrottleControl =
                    CMaths::Max(-1.0f, m_fThrottleControl + HeightAboveCeiling(GetPosition().z, nType) / -25.0f);
            }
        }

        m_fEngineSpeed += (fDesEngineSpeed - m_fEngineSpeed) * PLANE_ROC_PROP_SPEED * CTimer::GetTimeStep();

        if (m_nVehicleFlags.bIsDrowning)
        {
            m_fEngineSpeed = 0.0f;
            m_fThrottleControl = 0.0f;
            m_nVehicleFlags.bEngineOn = false;
        }

        if (m_nModelIndex == MODEL_RCBARON)
        {
            if (m_nVehicleFlags.bEngineOn && !m_nVehicleFlags.bIsDrowning)
                FlyingControl(FLIGHTMODEL_RCPLANE, fApplyYawControl, fApplyPitchControl, fApplyRollControl,
                              m_fThrottleControl);
        }
        else if (m_nVehicleFlags.bEngineOn &&
                 (m_fEngineSpeed > PLANE_MIN_PROP_SPEED || m_vecMoveSpeed.MagnitudeSqr() > 0.05))
        {
            if (GetModelIndex() == MODEL_HYDRA && GetStatus() == STATUS_PLAYER &&
                m_nSuspensionHydraulics >= HARRIER_NOZZLE_SWITCH_LIMIT)
            {
                tFlyingHandlingData *pPlaneHandling = pFlyingHandling;
                CVehicleModelInfo *pHeliModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(MODEL_HUNTER);
                pFlyingHandling = mod_HandlingManager.GetFlyingPointer(pHeliModelInfo->m_handlingId);

                static float HARRIER_HOVER_THRUST_MULT = 0.25f;
                if (m_fThrottleControl > 0.0f || !(nNoOfContactWheels > 3 || m_nPhysicalFlags.bForceFullWaterCheck))
                    FlyingControl(FLIGHTMODEL_HELI, fApplyYawControl, fApplyPitchControl, -fApplyRollControl,
                                  HARRIER_HOVER_THRUST_MULT * m_fThrottleControl);

                pFlyingHandling = pPlaneHandling;
            }
            else
                FlyingControl(FLIGHTMODEL_PLANE, fApplyYawControl, fApplyPitchControl, fApplyRollControl,
                              m_fThrottleControl);
        }
    }
    else
    {
        if (m_fEngineSpeed > 0.001f * CTimer::GetTimeStep())
        {
            if (m_fEngineSpeed > PLANE_STD_PROP_SPEED)
                m_fEngineSpeed -= 0.003f * CTimer::GetTimeStep();
            else
                m_fEngineSpeed -= 0.001f * CTimer::GetTimeStep();

            m_nNoOfStaticFrames = 0;
        }
        else
        {
            m_fEngineSpeed = 0.0f;
            m_nVehicleFlags.bEngineOn = false;
        }
    }
}

// the control surfaces' full deflections (degrees) and the flaps
static TweakFloat PLANE_RUDDER_ANGLE = 40.0f;
static TweakFloat PLANE_ELEVATOR_ANGLE = 25.0f;
static TweakFloat PLANE_AILERON_ANGLE = -30.0f;
static TweakFloat PLANE_FLAPS_LENGTH_MULT = 0.5f;
static TweakFloat PLANE_FLAPS_ANGLE_MULT = 0.3f;
static TweakFloat PLANE_FLAPS_MOVE_FLAP_DIST = 0.03f;

// how far each plane's undercarriage turns when retracted (radians)
static TweakFloat MUSTANG_UNDERCARRIGE_ANGLE = 85.0f * PI / 180.0f;
static TweakFloat HARRIER_UNDERCARRIGE_ANGLE = -90.0f * PI / 180.0f;
static TweakFloat HARRIER_UNDERCARRIGE_ANGLE_F1 = -80.0f * PI / 180.0f;
static TweakFloat HARRIER_UNDERCARRIGE_ANGLE_F2 = 130.0f * PI / 180.0f;
static TweakFloat ANDROM_UNDERCARRIGE_ANGLE = 130.0f * PI / 180.0f;
static TweakFloat NEVADA_UNDERCARRIGE_ANGLE = 75.0f * PI / 180.0f;

void CPlane::PreRender()
{
    int32 alpha = 255;
    CQuaternion quat;
    CMatrix matrix;
    CVector posn;
    CVector vecDirn;
    CVector vecDamageSkewDirn;
    CVector vecDamageSkewPos;
    float fAngle;
    RpAtomic *pRotorAtomic = NULL;
    RpAtomic **ppAtomicData = &pRotorAtomic;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CColModel &colModel = GetColModel();

    CVehicle::PreRender();

    if (GetModelIndex() == MODEL_VORTEX)
        DoHoverSuspensionRatios();

    if (m_nVehicleFlags.bVehicleColProcessed)
    {
        DoBurstAndSoftGroundRatios();

        for (int32 i = 0; i < 4; i++)
        {
            float ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            ratio = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);

            pModelInfo->GetWheelPosn(i, posn, true);
            float fHeight = posn.z + pHandling->fSuspensionUpperLimit;

            if (ratio > 0.0f)
                fHeight -= ratio * m_fSuspensionLength[i];

            if (fHeight > m_aWheelSuspensionHeights[i] ||
                (m_nPhysicalFlags.bUsingSpecialColModel && (hFlagsLocal & HF_HYDRAULICS_INSTALLED)))
                m_aWheelSuspensionHeights[i] = fHeight;
            else
                m_aWheelSuspensionHeights[i] += (fHeight - m_aWheelSuspensionHeights[i]) * 0.75f;

            if (GetModelIndex() == MODEL_ANDROM)
            {
                if (m_aWheelRatios[i] < 1.0f)
                {
                    float fGroundNormalFwd = DotProduct(m_aWheelColPoints[i].GetNormal(), GetMatrix().GetForward());
                    m_aWheelPitchAngles[i] = -CMaths::ASin(MIN(MAX(fGroundNormalFwd, -1.0f), 1.0f));
                }
                else
                    m_aWheelPitchAngles[i] *= 0.95f;
            }
        }
    }

    int nWheelOptions = 1;
    UpdateWheelMatrix(CAR_WHEEL_RR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_LR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_RF, nWheelOptions);
    if (GetModelIndex() == MODEL_HYDRA)
        nWheelOptions = 3;
    UpdateWheelMatrix(CAR_WHEEL_LF, nWheelOptions);

    m_fPropellerAngle += m_fEngineSpeed * CTimer::GetTimeStep();
    while (m_fPropellerAngle > TWOPI)
        m_fPropellerAngle -= TWOPI;

    if (GetStatus() < STATUS_ABANDONED)
    {
        if (m_aCarNodes[PLANE_RUDDER])
        {
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_RUDDER]), false);
            matrix.UpdateRW();

            vecDirn = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_C_POSN);
            if (vecDirn.x == 0.0f && vecDirn.y == 0.0f && vecDirn.z == 0.0f)
                vecDirn.z = 1.0f;
            else
            {
                vecDirn -= matrix.GetTranslate();
                vecDirn.Normalise();
            }

            fAngle = m_fYawControl * (PLANE_RUDDER_ANGLE * PI / 180.0f);

            quat.Set((RwV3d *)&vecDirn, fAngle);
            quat.Get(matrix.GetRwMatrix());

            if (GetModelIndex() == MODEL_VORTEX && m_aCarNodes[PLANE_MISC_B])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_MISC_B]), false);
                matrix.UpdateRW();
                quat.Get(matrix.GetRwMatrix());
            }
        }

        if (m_aCarNodes[PLANE_AILERON_R])
        {
            float fExtendFlapsMult = 1.0f;
            float fExtendFlapAngle = 0.0f;
            if (pFlyingHandling->fGearDownLiftMult > 1.0f && CMaths::Abs(m_fLGearAngle) < 1.0f &&
                (m_aCarNodes[PLANE_GEAR_L] || m_aCarNodes[PLANE_GEAR_R]))
            {
                fExtendFlapsMult = 1.0f + PLANE_FLAPS_LENGTH_MULT * (1.0f - CMaths::Abs(m_fLGearAngle));
                fExtendFlapAngle = PLANE_FLAPS_ANGLE_MULT * (1.0f - CMaths::Abs(m_fLGearAngle));
            }

            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_AILERON_R]), false);
            matrix.UpdateRW();

            vecDirn = pModelInfo->GetPosnOnVehicle(VEHICLE_HOOKUP_POSN);
            if (vecDirn.x == 0.0f && vecDirn.y == 0.0f && vecDirn.z == 0.0f)
                vecDirn.x = 1.0f;
            else
            {
                vecDirn -= matrix.GetTranslate();
                vecDirn.Normalise();
            }

            fAngle = fExtendFlapAngle + m_fRollControl * (PLANE_AILERON_ANGLE * PI / 180.0f);

            quat.Set((RwV3d *)&vecDirn, fAngle);
            quat.Get(matrix.GetRwMatrix());
            if (fExtendFlapsMult > 1.0f)
            {
                matrix.Update();
                if (vecDirn.x == 1.0f)
                    matrix.GetForward().y *= fExtendFlapsMult;
                else if (pModelInfo->GetOriginalCompPosition(posn, PLANE_AILERON_R))
                {
                    posn.y +=
                        PLANE_FLAPS_MOVE_FLAP_DIST * colModel.GetBoundBox().m_vecMax.y * (1.0f - fExtendFlapsMult);
                    matrix.SetTranslateOnly(posn);
                }
                matrix.UpdateRW();
            }

            if (m_aCarNodes[PLANE_AILERON_L])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_AILERON_L]), false);
                matrix.UpdateRW();

                vecDirn.x = -vecDirn.x;

                fAngle = m_fRollControl * (PLANE_AILERON_ANGLE * PI / 180.0f) - fExtendFlapAngle;

                quat.Set((RwV3d *)&vecDirn, fAngle);
                quat.Get(matrix.GetRwMatrix());
                if (fExtendFlapsMult > 1.0f)
                {
                    matrix.Update();
                    if (vecDirn.x == -1.0f)
                        matrix.GetForward().y *= fExtendFlapsMult;
                    else if (pModelInfo->GetOriginalCompPosition(posn, PLANE_AILERON_L))
                    {
                        posn.y +=
                            PLANE_FLAPS_MOVE_FLAP_DIST * colModel.GetBoundBox().m_vecMax.y * (1.0f - fExtendFlapsMult);
                        matrix.SetTranslateOnly(posn);
                    }
                    matrix.UpdateRW();
                }
            }
        }

        if (m_aCarNodes[PLANE_ELEVATOR_R])
        {
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_ELEVATOR_R]), false);
            matrix.UpdateRW();

            vecDirn = pModelInfo->GetPosnOnVehicle(VEHICLE_PEDARM_POSN);
            if (vecDirn.x == 0.0f && vecDirn.y == 0.0f && vecDirn.z == 0.0f)
                vecDirn.x = 1.0f;
            else
            {
                vecDirn -= matrix.GetTranslate();
                vecDirn.Normalise();
            }

            fAngle = m_fPitchControl * (-PLANE_ELEVATOR_ANGLE * PI / 180.0f);

            quat.Set((RwV3d *)&vecDirn, fAngle);
            quat.Get(matrix.GetRwMatrix());

            if (m_aCarNodes[PLANE_ELEVATOR_L])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_ELEVATOR_L]), false);
                matrix.UpdateRW();

                fAngle = m_fPitchControl * (PLANE_ELEVATOR_ANGLE * PI / 180.0f);

                vecDirn.x = -vecDirn.x;
                quat.Set((RwV3d *)&vecDirn, fAngle);
                quat.Get(matrix.GetRwMatrix());
            }
        }
    }

    int32 nCompStatic = PLANE_STATIC_PROP;
    int32 nCompMoving = PLANE_MOVING_PROP;
    float fRotationDirn = 1.0f;
    while (nCompStatic < PLANE_RUDDER)  // both propeller pairs, PLANE_STATIC_PROP..PLANE_MOVING_PROP2
    {
        if (m_aCarNodes[nCompStatic])
        {
            SetComponentRotation(m_aCarNodes[nCompStatic], ROT_AXIS_Y, fRotationDirn * 2.0f * m_fPropellerAngle, true);

            pRotorAtomic = NULL;
            RwFrameForAllObjects(m_aCarNodes[nCompStatic], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, alpha);
        }

        if (m_aCarNodes[nCompMoving])
        {
            SetComponentRotation(m_aCarNodes[nCompMoving], ROT_AXIS_Y, -fRotationDirn * m_fPropellerAngle, true);

            pRotorAtomic = NULL;
            RwFrameForAllObjects(m_aCarNodes[nCompMoving], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, 0);
        }

        nCompStatic += 2;
        nCompMoving += 2;
        fRotationDirn = -fRotationDirn;
    }

    int nMainGearAxis = -1;
    int nSecondaryGearAxis = -1;
    float fRetractAngleL = 0.0f;
    float fRetractAngleR = 0.0f;
    float fSecondRetractAngleL = 0.0f;
    float fSecondRetractAngleR = 0.0f;
    switch (GetModelIndex())
    {
    case MODEL_RUSTLER:
        nMainGearAxis = ROT_AXIS_Y;
        fRetractAngleL = -MUSTANG_UNDERCARRIGE_ANGLE;
        fRetractAngleR = MUSTANG_UNDERCARRIGE_ANGLE;
        break;
    case MODEL_SHAMAL:
    case MODEL_AT400:
        nMainGearAxis = ROT_AXIS_Y;
        fRetractAngleL = -MUSTANG_UNDERCARRIGE_ANGLE;
        fRetractAngleR = MUSTANG_UNDERCARRIGE_ANGLE;
        nSecondaryGearAxis = ROT_AXIS_X;
        // 130 degrees: ANDROM_ or HARRIER_UNDERCARRIGE_ANGLE_F2, which (unconfirmed)
        fSecondRetractAngleL = ANDROM_UNDERCARRIGE_ANGLE;
        break;
    case MODEL_HYDRA:
        nMainGearAxis = ROT_AXIS_X;
        fRetractAngleL = HARRIER_UNDERCARRIGE_ANGLE;
        fRetractAngleR = HARRIER_UNDERCARRIGE_ANGLE;
        nSecondaryGearAxis = ROT_AXIS_X;
        fSecondRetractAngleL = HARRIER_UNDERCARRIGE_ANGLE_F1;
        fSecondRetractAngleR = HARRIER_UNDERCARRIGE_ANGLE_F2;
        break;
    // MODEL_ANDROM before MODEL_NEVADA (MODEL_RUSTLER first, MODEL_NEVADA last): the case blocks' order sets the coalescing of the phi copies
    case MODEL_ANDROM:
        nMainGearAxis = ROT_AXIS_X;
        fRetractAngleL = ANDROM_UNDERCARRIGE_ANGLE;
        fRetractAngleR = ANDROM_UNDERCARRIGE_ANGLE;
        nSecondaryGearAxis = ROT_AXIS_X;
        fSecondRetractAngleL = -ANDROM_UNDERCARRIGE_ANGLE;
        break;
    case MODEL_NEVADA:
        nMainGearAxis = ROT_AXIS_X;
        fRetractAngleL = NEVADA_UNDERCARRIGE_ANGLE;
        fRetractAngleR = NEVADA_UNDERCARRIGE_ANGLE;
        break;
    }

    if (nMainGearAxis >= 0)
    {
        SetComponentRotation(m_aCarNodes[PLANE_GEAR_L], nMainGearAxis, fRetractAngleL * CMaths::Abs(m_fLGearAngle),
                             true);
        SetComponentRotation(m_aCarNodes[PLANE_GEAR_R], nMainGearAxis, fRetractAngleR * CMaths::Abs(m_fLGearAngle),
                             true);
    }
    if (nSecondaryGearAxis >= 0)
    {
        SetComponentRotation(m_aCarNodes[PLANE_MISC_A], nSecondaryGearAxis,
                             fSecondRetractAngleL * CMaths::Abs(m_fLGearAngle), true);
        if (fSecondRetractAngleR > 0.0f)
            SetComponentRotation(m_aCarNodes[PLANE_MISC_B], nSecondaryGearAxis,
                                 fSecondRetractAngleR * CMaths::Abs(m_fLGearAngle), true);
    }

    if (GetModelIndex() == MODEL_ANDROM)
    {
        SetComponentRotation(m_aCarNodes[PLANE_MISC_B], ROT_AXIS_X, ANDROM_COL_ANGLE_MULT * m_nSuspensionHydraulics,
                             true);
    }
    else if (GetModelIndex() == MODEL_HYDRA)
    {
        float fNozzleAngle = m_nSuspensionHydraulics * HALFPI / HARRIER_NOZZLE_ROTATE_LIMIT;

        // the Harrier's nozzles are its middle-wheel frames
        SetComponentRotation(m_aCarNodes[CAR_WHEEL_LM], ROT_AXIS_X, fNozzleAngle, true);
        SetComponentRotation(m_aCarNodes[CAR_WHEEL_RM], ROT_AXIS_X, fNozzleAngle, true);

        if (m_nVehicleFlags.bEngineOn)
        {
            float thrust = (m_fThrottleControl + 1.0f) * 0.5f;

            if (m_nSuspensionHydraulics >= HARRIER_NOZZLE_SWITCH_LIMIT)
                DoHeliDustEffect(thrust, 2.0f);
            else if (m_fxSysHeliDust)
            {
                m_fxSysHeliDust->Kill();
                m_fxSysHeliDust = NULL;
                m_heliDustRatio = 0.0f;
            }

            RwMatrix *pNozzleMat1 = RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LM]);
            RwMatrix *pNozzleMat2 = RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RM]);

            for (int32 i = 0; i < 4; i++)
            {
                RwMatrix *pParentMat = GetRwMatrix();
                if (pParentMat && m_fxSysNozzle[i] == NULL)
                {
                    CVector offset(0.0f, 0.0f, 0.0f);
                    m_fxSysNozzle[i] = g_fxMan.CreateFxSystem("jetthrust", (RwV3d *)&offset, pParentMat, false);
                    if (m_fxSysNozzle[i])
                    {
                        m_fxSysNozzle[i]->Play();
                        m_fxSysNozzle[i]->SetLocalParticles(true);
                        m_fxSysNozzle[i]->CopyParentMatrix();
                    }
                }
            }

            if (m_fxSysNozzle[0])
            {
                CVector offset0(0.7f, -0.45f, 0.05f);
                // the original passes the frame's RwMatrix itself as operator*'s CMatrix (no conversion is called)
                CMatrix nozzleMat = GetMatrix() * *(CMatrix *)pNozzleMat1;
                m_fxSysNozzle[0]->SetMatrix((RwMatrix *)&nozzleMat);
                m_fxSysNozzle[0]->SetOffsetPos((RwV3d *)&offset0);
                m_fxSysNozzle[0]->SetConstTime(true, thrust);
            }

            if (m_fxSysNozzle[1])
            {
                CVector offset1(-0.82f, -0.45f, 0.05f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix *)pNozzleMat1;
                m_fxSysNozzle[1]->SetMatrix((RwMatrix *)&nozzleMat);
                m_fxSysNozzle[1]->SetOffsetPos((RwV3d *)&offset1);
                m_fxSysNozzle[1]->SetConstTime(true, thrust);
            }

            if (m_fxSysNozzle[2])
            {
                CVector offset2(0.63f, -0.45f, 0.07f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix *)pNozzleMat2;
                m_fxSysNozzle[2]->SetMatrix((RwMatrix *)&nozzleMat);
                m_fxSysNozzle[2]->SetOffsetPos((RwV3d *)&offset2);
                m_fxSysNozzle[2]->SetConstTime(true, thrust);
            }

            if (m_fxSysNozzle[3])
            {
                CVector offset3(-0.75f, -0.45f, 0.07f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix *)pNozzleMat2;
                m_fxSysNozzle[3]->SetMatrix((RwMatrix *)&nozzleMat);
                m_fxSysNozzle[3]->SetOffsetPos((RwV3d *)&offset3);
                m_fxSysNozzle[3]->SetConstTime(true, thrust);
            }
        }
        else
        {
            for (int32 i = 0; i < 4; i++)
            {
                if (m_fxSysNozzle[i])
                {
                    m_fxSysNozzle[i]->Kill();
                    m_fxSysNozzle[i] = NULL;
                }
            }

            if (m_fxSysHeliDust)
            {
                m_fxSysHeliDust->Kill();
                m_fxSysHeliDust = NULL;
                m_heliDustRatio = 0.0f;
            }
        }
    }
    else if (GetModelIndex() == MODEL_VORTEX)
    {
        if (m_aCarNodes[PLANE_MISC_A])
        {
            CColModel &colModel = GetColModel();
            CCollisionData *pColData = colModel.GetCollisionData();

            CVector wheelPosn;
            pModelInfo->GetWheelPosn(0, wheelPosn, false);
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_MISC_A]), false);

            static float SKIRT_DRAG_SHEAR_MULT = 2.0f;
            static float SKIRT_DRAG_SHEAR_LIMIT = 0.3f;
            matrix.GetUp().y = MAX(-SKIRT_DRAG_SHEAR_LIMIT,
                                   MIN(SKIRT_DRAG_SHEAR_LIMIT,
                                       SKIRT_DRAG_SHEAR_MULT * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())));
            matrix.GetUp().x = MAX(-SKIRT_DRAG_SHEAR_LIMIT,
                                   MIN(SKIRT_DRAG_SHEAR_LIMIT,
                                       SKIRT_DRAG_SHEAR_MULT * DotProduct(m_vecMoveSpeed, GetMatrix().GetRight())));

            static float SKIRT_LEAN_BLEND_RATE = 0.9f;
            float fRate = CMaths::Pow(SKIRT_LEAN_BLEND_RATE, CTimer::GetTimeStep());

            float fAveFwdDiffZ = ((m_aWheelSuspensionHeights[0] - m_aWheelSuspensionHeights[1]) +
                                  (m_aWheelSuspensionHeights[2] - m_aWheelSuspensionHeights[3])) *
                                 0.5f;
            fAveFwdDiffZ /= pColData->m_pLineArray[0].m_vecStart.y - pColData->m_pLineArray[1].m_vecStart.y;

            static float SKIRT_LEAN_SHEAR_FWD_LIMIT = 0.1f;
            if (fAveFwdDiffZ > SKIRT_LEAN_SHEAR_FWD_LIMIT)
                fAveFwdDiffZ = SKIRT_LEAN_SHEAR_FWD_LIMIT;
            else if (fAveFwdDiffZ < -SKIRT_LEAN_SHEAR_FWD_LIMIT)
                fAveFwdDiffZ = -SKIRT_LEAN_SHEAR_FWD_LIMIT;

            matrix.GetForward().z = fRate * matrix.GetForward().z + (1.0f - fRate) * fAveFwdDiffZ;

            float fAveRightDiffZ = ((m_aWheelSuspensionHeights[2] - m_aWheelSuspensionHeights[0]) +
                                    (m_aWheelSuspensionHeights[3] - m_aWheelSuspensionHeights[1])) *
                                   0.5f;
            fAveRightDiffZ /= pColData->m_pLineArray[3].m_vecStart.x - pColData->m_pLineArray[1].m_vecStart.x;

            static float SKIRT_LEAN_SHEAR_SIDE_LIMIT = 0.1f;
            if (fAveRightDiffZ > SKIRT_LEAN_SHEAR_SIDE_LIMIT)
                fAveRightDiffZ = SKIRT_LEAN_SHEAR_SIDE_LIMIT;
            else if (fAveRightDiffZ < -SKIRT_LEAN_SHEAR_SIDE_LIMIT)
                fAveRightDiffZ = -SKIRT_LEAN_SHEAR_SIDE_LIMIT;

            matrix.GetRight().z = fRate * matrix.GetRight().z + (1.0f - fRate) * fAveRightDiffZ;

            float fAveWheelZ = (m_aWheelSuspensionHeights[0] + m_aWheelSuspensionHeights[2] +
                                m_aWheelSuspensionHeights[1] + m_aWheelSuspensionHeights[3]) *
                               0.25f;
            fAveWheelZ = 1.0f + (fAveWheelZ - wheelPosn.z) / (-0.5f * pModelInfo->GetWheelScale(true));

            static float SKIRT_SCALE_Z_MAX_LIMIT = 1.3f;
            fAveWheelZ = MIN(fAveWheelZ, SKIRT_SCALE_Z_MAX_LIMIT);

            matrix.GetUp().z = fRate * matrix.GetUp().z + (1.0f - fRate) * fAveWheelZ;

            matrix.UpdateRW();
        }
    }

    static float PLANE_BOUNCE_PANEL_RETURN_MULT = 0.03f;
    static float PLANE_BOUNCE_PANEL_DAMP_MULT = 0.98f;
    for (int i = 0; i < 3; i++)
    {
        if (BouncingPanels[i].GetCompIndex() > -1)
            BouncingPanels[i].ProcessPanel(this, m_aCarNodes[BouncingPanels[i].GetCompIndex()], m_vecOldMoveSpeed,
                                           m_vecOldTurnSpeed, PLANE_BOUNCE_PANEL_RETURN_MULT,
                                           PLANE_BOUNCE_PANEL_DAMP_MULT);
    }

    m_vecOldMoveSpeed = m_vecMoveSpeed + m_vecMoveFriction;
    m_vecOldTurnSpeed = m_vecTurnSpeed + m_vecTurnFriction;

    if (GetModelIndex() == MODEL_VORTEX)
        CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_CAR);
    else if (GetModelIndex() == MODEL_AT400 || GetModelIndex() == MODEL_ANDROM)
        CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_HUGEPLANE);
    else
        CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_PLANE);

    if (!m_nVehicleFlags.bIsDrowning && GetModelIndex() != MODEL_RCBARON && GetModelIndex() != MODEL_VORTEX)
    {
        float dotProd = DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * (pFlyingHandling->fAttackLiftMult * 6400.0f);
        dotProd = CMaths::Abs(dotProd) - 32.0f;
        dotProd = MAX(dotProd, 0.0f);
        uint8 alpha = dotProd;

        CVector wingOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_D_POSN);
        CVector wingOffset2 = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_D_POSN);
        wingOffset2.x -= 0.1f;

        CVector wingPos1 = GetMatrix() * wingOffset;
        CVector wingPos2 = GetMatrix() * wingOffset2;
        CMotionBlurStreaks::RegisterStreak((u_native)this, 255, 255, 255, alpha, wingPos1, wingPos2);

        wingOffset.x = -wingOffset.x;
        wingOffset2.x = -wingOffset2.x;
        wingPos1 = GetMatrix() * wingOffset;
        wingPos2 = GetMatrix() * wingOffset2;
        CMotionBlurStreaks::RegisterStreak((u_native)this + 1, 255, 255, 255, alpha, wingPos1, wingPos2);
    }

    if (m_fxActive)
    {
        if (GetModelIndex() == MODEL_CROPDUST)
        {
            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.4f, 1.0f, 1.0f, 0.2f);
            CVector cropSprayOffset(0.0f, -0.5f, -0.5f);
            CVector pos = GetMatrix() * cropSprayOffset;
            CVector vel = m_vecMoveSpeed * 10.0f;
            vel.z -= 3.0f;
            g_fx.m_fxSysSmokeHuge->AddParticle((RwV3d *)&pos, (RwV3d *)&vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
        }
        else if (GetModelIndex() == MODEL_STUNT)
        {
            FxPrtMult_c fxMults(1.0f, 0.0f, 0.0f, 0.4f, 1.0f, 1.0f, 0.3f);
            CVector smokeOffset(0.0f, -5.0f, 0.0f);
            CVector pos = GetMatrix() * smokeOffset;
            CVector vel = m_vecMoveSpeed * 10.0f;
            g_fx.m_fxSysSmokeHuge->AddParticle((RwV3d *)&pos, (RwV3d *)&vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, false);
        }
    }

    if (GetModelIndex() == MODEL_SKIMMER && m_nPhysicalFlags.bIsInWater)
        DoBoatSplashes(GunElevation);
}

void CPlane::Render()
{
    DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 3000;

    CVehicle::Render();
}

void CPlane::IsAlreadyFlying()
{
    m_OnGroundTimer = CTimer::GetTimeInMilliseconds() - 20000;
}

void CPlane::Fix()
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
}

void CPlane::SetupDamageAfterLoad()
{
    m_nVehicleFlags.bIsDamaged = false;
}

float PLANE_DAMAGE_THRESHHOLD = 500.0f;
float PLANE_DAMAGE_SCALE_MASS = 10000.0f;
float PLANE_DAMAGE_DESTROY_THRESHHOLD = 5000.0f;

void CPlane::VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                           CVector *pVecDamageNormal, eWeaponType weaponType)
{
    bool bDamageDone = false;
    bool bExplosion = false;
    float fAffectHealthMult = 0.333f;
    float fDamageThreshhold = PLANE_DAMAGE_THRESHHOLD;
    float fDestroyThreshhold = PLANE_DAMAGE_DESTROY_THRESHHOLD;

    if (GetModelIndex() == MODEL_VORTEX)
    {
        CAutomobile::VehicleDamage(fImpulse, nPieceType, pDamageEntity, pVecDamagePos, pVecDamageNormal, weaponType);
        return;
    }

    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (GetStatus() != STATUS_PLAYER && m_nPhysicalFlags.bOnlyDamagedByPlayer &&
        GetDamageEntity() != FindPlayerPed(-1) && GetDamageEntity() != FindPlayerVehicle(-1, false))
        return;

    // !fImpulse, not == 0.0f: the original lays out the explosion arm (later in the source) first (#2514)
    if (!fImpulse)
    {
        fImpulse = GetDamageImpulseMagnitude();
        fAffectHealthMult = 1.0f;
        fDamageThreshhold *= CMaths::Max(1.0f, m_fMass / PLANE_DAMAGE_SCALE_MASS);
        fDestroyThreshhold *= m_fMass / PLANE_DAMAGE_SCALE_MASS;

        pDamageEntity = GetDamageEntity();
        pVecDamagePos = &m_vecDamagePos;

        if (fImpulse <= 0.0f)
            return;

        if (m_nPhysicalFlags.bNotDamagedByCollisions)
            return;

        if (pDamageEntity && pDamageEntity->GetIsTypePed())
            return;
    }
    else
    {
        bool8 bIgnore = false;
        if (!CanVehicleBeDamaged(pDamageEntity, weaponType, &bIgnore))
            return;

        // An early return: with if/else, the explosion arm's block holds only bExplosion's dbg.value and SimplifyCFG
        // drops it, where the original's location list has the true from that block on (the PC 1.0 build has the
        // if/else, #2514)
        if (weaponType != WEAPONTYPE_ROCKET && weaponType != WEAPONTYPE_ROCKET_HS &&
            weaponType != WEAPONTYPE_FREEFALL_BOMB && weaponType != WEAPONTYPE_EXPLOSION)
            return;

        bExplosion = true;
        fImpulse = 0.0f;
    }

    float fOldHealth = m_nHealth;
    float fHealthImpulse = fImpulse * pHandling->fCollisionDamageMultiplier;

    if (this == FindPlayerVehicle(-1, false))
    {
        if (m_nVehicleFlags.bTakeLessDamage)
            m_nHealth -= fHealthImpulse / 6.0f;
        else
            m_nHealth -= fHealthImpulse / 2.0f;
    }
    else if (m_nVehicleFlags.bTakeLessDamage)
    {
        m_nHealth -= fHealthImpulse / 12.0f;
    }
    else if (GetDamageEntity() && GetDamageEntity() == FindPlayerVehicle(-1, false))
    {
        m_nHealth -= fHealthImpulse / 1.5f;
    }
    else
    {
        m_nHealth -= fHealthImpulse / 4.0f;
    }

    if (m_nHealth <= 0.0f && fOldHealth > 0.0f)
        m_nHealth = 1.0f;

    if (fImpulse > fDestroyThreshhold || (m_nHealth <= 1.0f && fOldHealth > 0.0f))
    {
        BlowUpCar(this, false);
        return;
    }

    if ((fImpulse > fDamageThreshhold || bExplosion) && GetStatus() != STATUS_WRECKED && m_fMass > 1000.0f)
    {
        CVector vecDamageLocal = *pVecDamagePos - GetPosition();
        vecDamageLocal = Multiply3x3(vecDamageLocal, GetMatrix());
        CVector vecComponentPos;
        float fComponentDist;
        float fClosestDist = 1000.0f;
        int nClosestComponent = -1;
        for (int i = PLANE_STATIC_PROP; i < MAX_PLANE_NODES; i++)
        {
            if (m_aCarNodes[i])
            {
                vecComponentPos = CVector(*RwMatrixGetPos(RwFrameGetMatrix(m_aCarNodes[i])));
                fComponentDist = (vecComponentPos - vecDamageLocal).MagnitudeSqr();
                if (fComponentDist < fClosestDist * fClosestDist)
                {
                    fClosestDist = CMaths::Sqrt(fComponentDist);
                    nClosestComponent = i;
                }
            }
        }

        if (nClosestComponent > -1)
        {
            if (nClosestComponent == PLANE_RUDDER && CGeneral::GetRandomNumber() & 1)
            {
                if (m_aCarNodes[PLANE_ELEVATOR_L] && CGeneral::GetRandomNumber() & 1)
                    nClosestComponent = PLANE_ELEVATOR_L;
                else if (m_aCarNodes[PLANE_ELEVATOR_R])
                    nClosestComponent = PLANE_ELEVATOR_R;
            }

            if (Damage.ProgressAeroplaneDamage(nClosestComponent) == true)
            {
                if (Damage.GetAeroplaneCompStatus(nClosestComponent) == DT_PLANE_BASHED &&
                    nClosestComponent >= PLANE_RUDDER && nClosestComponent <= PLANE_GEAR_R)
                {
                    // the original walks four panels: the fourth reads past BouncingPanels into ChassisDoor
                    for (int i = 0; i < 4; i++)
                    {
                        if (BouncingPanels[i].GetCompIndex() == -1)
                        {
                            BouncingPanels[i].SetPanel(nClosestComponent, 0, -0.02f);
                            break;
                        }
                        else if (BouncingPanels[i].GetCompIndex() == nClosestComponent)
                        {
                            break;
                        }
                    }
                }
                else if (Damage.GetAeroplaneCompStatus(nClosestComponent) == DT_PLANE_MISSING)
                {
                    SetComponentVisibility(m_aCarNodes[nClosestComponent], VEHICLE_ATOMIC_DAMAGED);
                }
            }

            dmgDrawCarCollidingParticles(*pVecDamagePos, fAffectHealthMult * fImpulse, weaponType);

            vecComponentPos = CVector(*RwMatrixGetPos(RwFrameGetMatrix(m_aCarNodes[nClosestComponent])));

            if (m_fxSysFire)
            {
                m_fxSysFire->Kill();
                m_fxSysFire = NULL;
            }

            RwMatrix *pParentMat = GetRwMatrix();
            if (pParentMat)
            {
                m_fxSysFire = g_fxMan.CreateFxSystem("fire_med", &vecComponentPos, pParentMat, false);

                if (m_fxSysFire)
                {
                    m_fxSysFire->Play();
                    RwV3d velAdd = -m_vecMoveSpeed * 5.0f;
                    m_fxSysFire->SetVelAdd(&velAdd);
                    m_fxSysFire->SetLocalParticles(true);
                    m_fireTime = CGeneral::GetRandomNumberInRange(2000, 4000);
                }
            }
        }
    }
}

void CPlane::SetGearUp()
{
    m_fLGearAngle = 1.0f;
    m_fAirResistance = pFlyingHandling->fGearUpResMult * (pHandling->fDragCoeff * 0.5f / GAME_AIR_RESISTANCE_MASS);

    Damage.m_Wheel[0] = DT_WHEEL_MISSING;
    Damage.m_Wheel[1] = DT_WHEEL_MISSING;
    Damage.m_Wheel[2] = DT_WHEEL_MISSING;
    Damage.m_Wheel[3] = DT_WHEEL_MISSING;
}

void CPlane::SetGearDown()
{
    m_fLGearAngle = 0.0f;
    m_fAirResistance = pHandling->fDragCoeff * 0.5f / GAME_AIR_RESISTANCE_MASS;

    Damage.m_Wheel[0] = DT_WHEEL_INTACT;
    Damage.m_Wheel[1] = DT_WHEEL_INTACT;
    Damage.m_Wheel[2] = DT_WHEEL_INTACT;
    Damage.m_Wheel[3] = DT_WHEEL_INTACT;
}

void CPlane::OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    static bool TEST_SLIDE_DOOR_CODE = false;  // the DWARF lists it (no location); what it switched left no code

    CAutomobile::OpenDoor(pPed, index, DoorID, timeRatio, bPlaySoundSample);
}

void CPlane::FindPlaneCreationCoors(CVector *pCoors, CVector *pTargetCoors, float *pPlaneOrientation,
                                    float *pFlightHeight, bool bBigPlane)
{
    Int32 IncreasedHeight = 0;
    float CreateDist, BaseHeight;

    if (bBigPlane)
    {
        CreateDist = 340.0f;
        BaseHeight = 200.0f;
    }
    else
    {
        CreateDist = 140.0f;
        BaseHeight = 25.0f;
    }

    bool bClearRun = false;
    while (!bClearRun && IncreasedHeight < 500)
    {
        float RandomAngle;
        RandomAngle = (CGeneral::GetRandomNumber() % 360) * PI / 180.0f;
        *pCoors = FindPlayerCoors(-1);
        *pFlightHeight = BaseHeight + (CGeneral::GetRandomNumber() & 15) + IncreasedHeight;
        pCoors->x += CreateDist * CMaths::Cos(RandomAngle);
        pCoors->y += CreateDist * CMaths::Sin(RandomAngle);
        pCoors->z = *pFlightHeight + pCoors->z;
        *pTargetCoors = FindPlayerCoors(-1);
        *pTargetCoors += ((CGeneral::GetRandomNumber() & 31) + 20) * TheCamera.m_cameraMatrix.GetForward();
        pTargetCoors->z += *pFlightHeight;
        *pPlaneOrientation = CGeneral::GetATanOfXY(pTargetCoors->x - pCoors->x, pTargetCoors->y - pCoors->y);

        CVector VecEnd = *pTargetCoors + (*pTargetCoors - *pCoors);
        CWorld::AdvanceCurrentScanCode();
        CColBox NotUsed;
        CColSphere Sphere;
        Sphere.Set(15.0f, *pCoors, 0, 0, 255);
        if (CWorld::GetIsLineOfSightClear(*pCoors, VecEnd, true, false, false, false, false, false, false) == true &&
            CCollision::CheckCameraCollisionBuildings(pCoors->x, pCoors->y, &NotUsed, &Sphere, &Sphere, &Sphere) !=
                true)
            bClearRun = true;
        else
            IncreasedHeight += 10;
    }

    *pFlightHeight += 20.0f;
    pTargetCoors->z += 20.0f;
}

Int32 CPlane::CountPlanesAndHelis()
{
    Int32 Number = 0;
    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);
        if (pVehicle)
        {
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                Number++;
        }
    }
    return Number;
}

bool CPlane::AreWeInNoPlaneZone()
{
    CVector TestCoors = TheCamera.GetPosition();

    if ((TestCoors - CVector(-1073.0f, -675.0f, 50.0f)).Magnitude() < 200.0f)
        return true;

    if (TestCoors.x > -2743.0f && TestCoors.x < -2626.0f && TestCoors.y > 1300.0f && TestCoors.y < 2200.0f)
        return true;

    if (TestCoors.x > -1668.0f && TestCoors.x < -1122.0f && TestCoors.y > 541.0f && TestCoors.y < 1118.0f)
        return true;

    return false;
}

bool CPlane::AreWeInNoBigPlaneZone()
{
    CVector TestCoors = TheCamera.GetPosition();

    if ((TestCoors - CVector(1522.0f, -1237.0f, 0.0f)).Magnitude2D() < 800.0f)
        return true;

    if ((TestCoors - CVector(-1836.0f, 659.0f, 0.0f)).Magnitude2D() < 800.0f)
        return true;

    return false;
}

void CPlane::DoPlaneGenerationAndRemoval()
{
    if ((CTimer::m_FrameCounter & 31) == 30 && GenPlane_Active)
    {
        Int32 NumPlanesAndHelis = CountPlanesAndHelis();
        switch (GenPlane_Status)
        {
        case PGEN_NOPLANE:
            if (NumPlanesAndHelis <= 4 && CGame::currArea == AREA_MAIN_MAP && !AreWeInNoPlaneZone() &&
                !CCutsceneMgr::IsCutsceneProcessing())
            {
                if (FindPlayerPed(-1)->GetWantedLevel() >= 4 && FindPlayerVehicle(-1, false) &&
                    (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                     FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_HELI))
                {
                    if (FindPlayerVehicle(-1, false)->GetModelIndex() != MODEL_AT400 &&
                        FindPlayerVehicle(-1, false)->GetModelIndex() != MODEL_ANDROM)
                    {
                        if (CTimer::GetTimeInMilliseconds() > GenPlane_LastTimeGenerated + 60000)
                        {
                            Int32 NumPolicePlanes = 0;
                            CVehiclePool &VehPool = CPools::GetVehiclePool();
                            CVehicle *pVehicle;
                            int32 i = VehPool.GetSize();
                            while (i--)
                            {
                                pVehicle = VehPool.GetSlot(i);
                                if (pVehicle)
                                {
                                    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE)
                                        NumPolicePlanes++;
                                }
                            }

                            if (NumPolicePlanes < 1 ||
                                (NumPolicePlanes == 1 && FindPlayerPed(-1)->GetWantedLevel() >= 5))
                            {
                                GenPlane_ModelIndex = MODEL_HYDRA;
                                GenPlane_Status = PGEN_PLANEPENDING;
                            }
                        }
                    }
                }

                if (NumPlanesAndHelis <= 0)
                {
                    if (GenPlane_Status == PGEN_NOPLANE)
                    {
                        if ((CWeather::WeatherRegion == WEATHERREGION_DEFAULT ||
                             CWeather::WeatherRegion == WEATHERREGION_DESERT) &&
                            CWeather::OldWeatherType != WEATHER_SANDSTORM_DESERT &&
                            CWeather::NewWeatherType != WEATHER_SANDSTORM_DESERT &&
                            !(FindPlayerVehicle(-1, false) &&
                              (FindPlayerVehicle(-1, false)->GetVehicleAppearance() == APR_HELI ||
                               FindPlayerVehicle(-1, false)->GetVehicleAppearance() == APR_PLANE)) &&
                            CTimer::GetTimeInMilliseconds() > GenPlane_LastTimeGenerated + 120000)
                        {
                            switch (CGeneral::GetRandomNumber() & 7)
                            {
                            case 0:
                            case 1:
                            case 2:
                                GenPlane_ModelIndex = MODEL_RUSTLER;
                                break;
                            case 3:
                            case 4:
                                GenPlane_ModelIndex = MODEL_CROPDUST;
                                break;
                            case 5:
                            case 6:
                                GenPlane_ModelIndex = MODEL_BEAGLE;
                                break;
                            case 7:
                                GenPlane_ModelIndex = MODEL_RUSTLER;
                                break;
                            }
                            GenPlane_Status = PGEN_PLANEPENDING;
                        }
                    }

                    if (GenPlane_Status == PGEN_NOPLANE)
                    {
                        if (CPopCycle::m_bCurrentZoneIsGangArea && !CTheScripts::IsPlayerOnAMission())
                        {
                            if (CTimer::GetTimeInMilliseconds() > GenPlane_LastTimeGenerated + 350000)
                            {
                                GenPlane_Status = PGEN_PLANEPENDING;
                                GenPlane_ModelIndex = MODEL_POLMAV;
                            }
                        }
                    }

                    if (GenPlane_Status == PGEN_NOPLANE)
                    {
                        if (CGameLogic::LaRiotsActiveHere() == true)
                        {
                            GenPlane_Status = PGEN_PLANEPENDING;
                            GenPlane_ModelIndex = MODEL_POLMAV;
                        }
                    }
                    if (GenPlane_Status == PGEN_NOPLANE)
                    {
                        if (CWeather::WeatherRegion != WEATHERREGION_DEFAULT &&
                            CWeather::WeatherRegion != WEATHERREGION_DESERT && !CPopCycle::m_bCurrentZoneIsGangArea &&
                            CWeather::OldWeatherType != WEATHER_SANDSTORM_DESERT &&
                            CWeather::NewWeatherType != WEATHER_SANDSTORM_DESERT &&
                            CTimer::GetTimeInMilliseconds() > GenPlane_LastTimeGenerated + 200000 &&
                            !AreWeInNoBigPlaneZone() &&
                            !(FindPlayerVehicle(-1, false) &&
                              (FindPlayerVehicle(-1, false)->GetVehicleAppearance() == APR_HELI ||
                               FindPlayerVehicle(-1, false)->GetVehicleAppearance() == APR_PLANE)))
                        {
                            GenPlane_ModelIndex =
                                (CGeneral::GetRandomNumber() & MODEL_CSPLAY) == MODEL_NULL ? MODEL_AT400 : MODEL_ANDROM;
                            GenPlane_Status = PGEN_PLANEPENDING;
                        }
                    }
                }
            }
            else
                GenPlane_LastTimeGenerated = CTimer::GetTimeInMilliseconds();
            break;
        case PGEN_PLANEPENDING:
            if (!CStreaming::HasModelLoaded(GenPlane_ModelIndex))
            {
                CStreaming::RequestModel(GenPlane_ModelIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                if (GenPlane_ModelIndex == MODEL_POLMAV)
                {
                    CVector Coors, TargetCoors;
                    float PlaneOrientation, FlightHeight;
                    FindPlaneCreationCoors(&Coors, &TargetCoors, &PlaneOrientation, &FlightHeight, false);

                    CHeli *pHeli = new CHeli(GenPlane_ModelIndex, RANDOM_VEHICLE);
                    pHeli->SetPosition(Coors);
                    pHeli->SetMatrixForOrientation(PlaneOrientation);
                    CCarCtrl::JoinCarWithRoadSystem(pHeli);
                    pHeli->m_aWheelAngularVelocity[1] = 0.22f;
                    pHeli->SetStatus(STATUS_PHYSICS);

                    CWorld::Add(pHeli);

                    pHeli->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLYINDIRECTION;
                    pHeli->m_FlightDirection = PlaneOrientation;
                    pHeli->m_LowestFlightHeight = FlightHeight;
                    pHeli->m_MinHeightAboveTerrain = FlightHeight;
                    float FlightSpeed = 2.0f / 3.0f;
                    pHeli->SetMoveSpeed(CMaths::Cos(PlaneOrientation) * FlightSpeed,
                                        CMaths::Sin(PlaneOrientation) * FlightSpeed, 0.0f);
                    pHeli->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
                    pHeli->ExtendedRemovalRange = 255;
                    pHeli->AutoPilot.CruiseSpeed = 50;
                    pHeli->SetEngineOn(true);

                    Int32 Random = CGeneral::GetRandomNumber() % 2;
                    switch (Random)
                    {
                    case 0:
                    {
                        CVehicle *pVictimCar =
                            CWorld::FindUnsuspectingTargetCar(pHeli->GetPosition(), FindPlayerCoors(-1));
                        if (pVictimCar)
                        {
                            pHeli->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FOLLOW_ENTITY;
                            pHeli->AutoPilot.pTargetEntity = pVictimCar;
                            REGREF(pVictimCar, &pHeli->AutoPilot.pTargetEntity);
                            pHeli->m_nHeliFlags.bUseSearchLightOnTarget = true;
                            pHeli->AutoPilot.bWarnTargetEntity = true;
                            pHeli->AutoPilot.bLeaveAfterAWhile = true;
                        }
                        break;
                    }
                    case 1:
                    {
                        CPed *pVictimPed = CWorld::FindUnsuspectingTargetPed(pHeli->GetPosition(), FindPlayerCoors(-1));
                        if (pVictimPed)
                        {
                            pHeli->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FOLLOW_ENTITY;
                            pHeli->AutoPilot.pTargetEntity = pVictimPed;
                            REGREF(pVictimPed, &pHeli->AutoPilot.pTargetEntity);
                            pHeli->m_nHeliFlags.bUseSearchLightOnTarget = true;
                            pHeli->AutoPilot.bWarnTargetEntity = true;
                            pHeli->AutoPilot.bLeaveAfterAWhile = true;
                            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pVictimPed);
                            if (pPedGroup && pPedGroup->GetGroupCreatedBy() != CPedGroup::MISSION_GROUP)
                            {
                                CEventDanger eventDanger(pHeli, 200.0f);
                                eventDanger.SetResponseTaskType(CTaskTypes::TASK_GROUP_FLEE_THREAT);
                                pPedGroup->GetGroupIntelligence()->AddEvent(eventDanger);
                            }
                            else if (!pVictimPed->IsPlayer() && pVictimPed->GetCharCreatedBy() != MISSION_CHAR &&
                                     pVictimPed->GetPedType() != PEDTYPE_COP)
                            {
                                CEventDanger eventDanger(pHeli, 200.0f);
                                eventDanger.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY);
                                pVictimPed->GetPedIntelligence()->AddEvent(eventDanger, false);
                            }
                        }
                        break;
                    }
                    }
                }
                else
                {
                    CVector Coors, TargetCoors;
                    float PlaneOrientation, FlightHeight;
                    bool bBigPlane = GenPlane_ModelIndex == MODEL_AT400 || GenPlane_ModelIndex == MODEL_ANDROM;
                    FindPlaneCreationCoors(&Coors, &TargetCoors, &PlaneOrientation, &FlightHeight, bBigPlane);

                    CPlane *pPlane = new CPlane(GenPlane_ModelIndex, RANDOM_VEHICLE);
                    pPlane->SetPosition(Coors);
                    pPlane->m_TakeOffDirection = PlaneOrientation;
                    pPlane->SetMatrixForOrientation(PlaneOrientation);
                    CCarCtrl::JoinCarWithRoadSystem(pPlane);
                    pPlane->SetStatus(STATUS_PHYSICS);

                    CWorld::Add(pPlane);

                    pPlane->AutoPilot.Mission = CAutoPilot::MISSION_PLANE_FLYINDIRECTION;
                    pPlane->m_FlightDirection = PlaneOrientation;
                    pPlane->m_FlightDirectionAvoidingTerrain = PlaneOrientation;
                    pPlane->m_LowestFlightHeight = FlightHeight;
                    pPlane->m_MinHeightAboveTerrain = FlightHeight;
                    float FlightSpeed = 2.0f / 3.0f;
                    pPlane->SetMoveSpeed(CMaths::Cos(PlaneOrientation) * FlightSpeed,
                                         CMaths::Sin(PlaneOrientation) * FlightSpeed, 0.0f);
                    pPlane->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
                    if (bBigPlane || (GenPlane_ModelIndex == MODEL_HYDRA))
                    {
                        pPlane->ExtendedRemovalRange = 360;
                        if (bBigPlane)
                            pPlane->SetUsesCollision(false);
                    }
                    else
                    {
                        pPlane->ExtendedRemovalRange = 150;
                    }

                    if (GenPlane_ModelIndex == MODEL_HYDRA)
                    {
                        pPlane->AutoPilot.Mission = CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE;
                        pPlane->m_nSuspensionHydraulics = 0;
                    }
                    pPlane->SetGearUp();
                    pPlane->SetEngineOn(true);

                    CStreaming::SetModelIsDeletable(GenPlane_ModelIndex);
                    CStreaming::SetModelTxdIsDeletable(GenPlane_ModelIndex);
                }

                GenPlane_LastTimeGenerated = CTimer::GetTimeInMilliseconds();
                GenPlane_Status = PGEN_NOPLANE;
            }
            break;
        }
    }
}

void CPlane::InitPlaneGenerationAndRemoval()
{
    GenPlane_Status = PGEN_NOPLANE;
    GenPlane_LastTimeGenerated = 0;
    GenPlane_Active = true;
}

void CPlane::SwitchAmbientPlanes(bool bActive)
{
    if (GenPlane_Active && !bActive)
    {
        CVehiclePool &VehPool = CPools::GetVehiclePool();
        CVehicle *pVehicle;
        int32 i = VehPool.GetSize();
        while (i--)
        {
            pVehicle = VehPool.GetSlot(i);
            if (pVehicle)
            {
                if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                {
                    if (pVehicle->GetVehicleCreatedBy() == RANDOM_VEHICLE)
                    {
                        CWorld::Remove(pVehicle);
                        delete pVehicle;
                    }
                }
            }
        }
    }

    GenPlane_Active = bActive;
}

void CPlane::BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (GetStatus() != STATUS_PLAYER)
    {
        if (AutoPilot.Mission != CAutoPilot::MISSION_PLANE_CRASH_AND_BURN && GetModelIndex() != MODEL_RCBARON)
        {
            AutoPilot.Mission = CAutoPilot::MISSION_PLANE_CRASH_AND_BURN;
            m_nHealth = 0.0f;
            return;
        }
    }

    if (pCulprit == FindPlayerPed(-1) || pCulprit == FindPlayerVehicle(-1, false))
    {
        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 20;
        CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 10.0f;
        CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % 6000 + 4000);
    }

    if (GetStatus() == STATUS_PLAYER)
    {
        if (pDriver)
            pDriver->m_nPedFlags.bDontRender = true;

        for (int32 i = 0; i < 8; i++)
        {
            if (pPassengers[i])
                pPassengers[i]->m_nPedFlags.bDontRender = true;
        }

        m_nFlags.bUsesCollision = false;
        m_nFlags.bIsVisible = false;
        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
    }

    SetStatus(STATUS_WRECKED);

    m_nPhysicalFlags.bRenderScorched = true;
    m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    Damage.FuckCarCompletely(false);

    if (m_nModelIndex != MODEL_RCBARON)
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

        if (m_aCarNodes[CAR_WHEEL_LF])
        {
            RpAtomic *pCurrentAtomic = NULL;
            RpAtomic **ppAtomicData = &pCurrentAtomic;

            RwFrameForAllObjects(m_aCarNodes[CAR_WHEEL_LF], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pCurrentAtomic)
                RpAtomicSetFlags(pCurrentAtomic, 0);
        }
    }

    m_nHealth = 0.0f;
    DelayedExplosion = 0;
    BombOnBoard = 0;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    CVector Temp;
    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    m_fxActive = false;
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

    if (GetModelIndex() == MODEL_RCBARON)
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_TINY, GetPosition(), 0, true, -1.0f, false);
    else
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_HELI, GetPosition(), 0, true, -1.0f, false);
}
