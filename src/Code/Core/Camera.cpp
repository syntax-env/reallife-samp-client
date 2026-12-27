// Every function of the unit matches. Notes on CamControl (13356 bytes):
// - CamControl (its locals' scopes,
//   initial values, stack frame and location lists (but DoorWeAreUnder's) follow the DWARF, except five folded
//   function-scope statics at the original's lines 10007-10011, MinDistBetweenPlayerDeadCrim...MaxPlayerToCameraDist,
//   whose values aren't recoverable). `if (m_bIdleOn == false)` gives the block at 10112:3 that normalises
//   PretendPlayerInAGarage (`cmp r10, #0; movne r10, #1`): InstCombine's DFS worklist pops the last successor first, so
//   it visits the code after the idle `if` (PretendPlayerInAGarage's last use) before the vehicle and ped blocks; that
//   use's trunc becomes an `icmp ne i8`, folds into the phi (FoldOpIntoPhi) and the i8 phi is never sliced
//   (SliceUpIllegalIntegerPHI, which `!m_bIdleOn` lets run). The garage cameras follow the binary: the original never
//   reads pDoor2's position (CenterOfDoorTwo keeps only z), copies x and y of a door/entity position into
//   CenterOfDoorOne as integers (ldrd), sets the garage centre with CVector(x, y, 0) (columns 35/64/96), holds the
//   player's position as the vehicle zone path's garage centre, and shares one `CenterOfDoorOne = vecTestExitPos`
//   between both line-of-sight tests. The vehicle garage tests pZoneLikeAGarage, not PretendPlayerInAGarage, at 9236
//   and 9435 (cmp r8). 9993 tests the ped state before ReqMode (columns: PlayerInFocus at +16, the first `&&` at +75),
//   which makes it one block with the `mov.w sl, #0` at its top and settles the 9101/9995 tail merge. 10731 is
//   `if (m_bWaitForInterpolToFinish) SafeToInterpolate = false;` and 10736 tests SafeToInterpolate alone (its branch at
//   the condition's start column, the load from 10731): the extra block keeps the early JumpThreading's available-
//   load scan (6 instructions) from threading the !m_bLookingAtPlayer edge, so GVN doesn't PRE ReqMode into a phi
//   (the original's sxth at 10706 and ldrsh at 10738); SafeToInterpolate stays const_value 1 in the DWARF.
//   At 9983, `PretendPlayerInAGarage == false` and the redundant inner garage guard keep the tests separate until
//   after inlining and EarlyCSE. See docs/journal/2026-11-02-camcontrol-early-fold-investigation.md.
//   Both garage cameras' last paths set CenterOfDoorTwo.z, not One's (arm64's 9288:29). In the second camera, the door 2
//   path's dead read of the door's position keeps that block in the way of the pre-inlining SimplifyCFG, which would
//   otherwise sink the z store through a phi of addresses before SROA runs: see that path's comment.
// Nearly every function only matches with its same-unit callees' bodies in the file: dead argument elimination
// passes undef for parameters and `this` they don't use, and readonly/nocapture inference changes the callers. Statics
// that nothing writes fold away, so measure a function in the whole file, not alone.
#include "Camera.h"
#include "Entity.h"
#include "General.h"
#include "Game.h"
#include "ModelIndices.h"
#include "Pad.h"
#include "Pools.h"
#include "Renderer.h"
#include "Stats.h"
#include "TimeCycle.h"
#include "Timer.h"
#include "World.h"
#include "controllerconfig.h"
#include "player.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/AudioEngine.h"
#include "../Clothes/clothes.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Control/gamelogic.h"
#include "../Control/garages.h"
#include "../Control/script.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/WidgetRegionLook.h"
#include "../FrontEnd/hud.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/color.h"
#include "../Renderer/mblur.h"
#include "../Renderer/sprite2d.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskGangs.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskManager.h"
#include "../Task/TaskPolice.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/handlingMgr.h"
#include "../Vehicles/train.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponEffects.h"
#include "../Weapons/WeaponInfo.h"
#include "../../RWMBR/SDK/rq/RenderQueue.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskTypes.h"
#include "../FrontEnd/Frontend.h"
#include "ModelIds.h"

// names ours, not the original's (unconfirmed):
#define CAM_ZOOM_SMOOTH_SPEED 0.12f  // the car and ped zooms' smoothed values move this much per time step
#define CAM_NEAR_CLIP_DEFAULT 0.3f  // the near clip plane Process starts each frame with
#define CAM_NEAR_CLIP_SMALL 0.15f  // a closer near clip plane
#define CAM_NEAR_CLIP_CLOSE 0.05f  // the closest
#define CAM_FRONT_MIN_XY 0.0001f  // Front's x and y when it points straight up or down, so it keeps a heading
#define CAM_DEFAULT_FOV 70.0f  // the field of view most modes set, return to and clamp zooms against
#define CAM_STICK_FOV 80.0f  // the FOV the stick's turn rate is scaled to (FOV / CAM_STICK_FOV)
#define CAM_DISTANCE_RESET 1000.0f  // Distance on a reset of the follow cameras, past any collision distance
#define CAM_ANGLE_SPEED_MIN 0.0001f  // the follow cameras' Alpha and Beta speeds below this stop

// Process_FollowCar_SA (names ours, not the original's (unconfirmed)):
#define CAR_CAM_TARGET_HEIGHT 1.3f  // CARCAM_SET[FOLLOW_CAR_INCAR]'s target height
#define CAR_CAM_TARGET_HEIGHT_RAISED 3.0f  // that, with the camera height setting on a vehicle that can use it
#define CAR_CAM_HEIGHT_SETTING_COL_DROP 0.425f  // and the target is this lower for the collision tests
#define CAR_CAM_ZOOM_ONE_FOLLOW_MULT 0.65f  // the minimum follow distance's scale at ZOOM_ONE in a car or on a bike
#define CAR_CAM_MIN_DISTANCE 3.5f  // CA_MIN_DISTANCE
#define CAR_CAM_MAX_FOV 100.0f  // the most the speed widens the FOV to (also the two-player in-car camera)
#define CAR_CAM_HEADING_MIN_SPEED 0.02f  // the camera follows the direction of travel above this speed
#define CAR_CAM_SLOW_SPEED 0.2f  // below this speed (on its wheels) the up limit comes from the bounds (STICK_DOWN_*)
#define CAR_CAM_STICK_SENS 0.0006f  // the stick's turn rate

// Process_FollowPedWithMouse (names ours, not the original's (unconfirmed)):
#define MOUSECAM_ALPHA_RETURN_STEP 0.05f  // Alpha's step back to its default while the controls are faded or disabled
#define MOUSECAM_NEAR_CLIP_MIN 0.1f  // the nearest its sphere tests pull the near clip plane
#define MOUSECAM_NEAR_CLIP_MAX_TESTS 5  // how many times it repeats them

// the movie cameras' limits (IsItTimeForNewcam ends a camera past them, TryToStartNewCamMode doesn't start one that
// would be; MOVIECAM15 to MOVIECAM19 use the original's HELI_CAM_* constants above, whose values they share) and
// where TryToStartNewCamMode puts the fixed cameras, relative to the player's heading:
// names ours, not the original's (unconfirmed):
#define MOVIECAM0_DURATION_MS 5000
#define MOVIECAM1_MAX_DIST 40.0f
#define MOVIECAM1_MIN_DIST 4.5f
#define MOVIECAM1_DIST_AHEAD 20.0f
#define MOVIECAM1_DIST_SIDE 3.0f
#define MOVIECAM1_HEIGHT 1.5f  // above the ground found under it
#define MOVIECAM2_MAX_DIST 29.0f
#define MOVIECAM2_MIN_DIST 2.0f  // also where IsItTimeForNewcam starts pulling the near clip plane in
#define MOVIECAM2_DIST_AHEAD 16.0f
#define MOVIECAM2_DIST_SIDE 2.5f
#define MOVIECAM2_HEIGHT 0.5f
#define MOVIECAM3_MAX_DIST 48.0f
#define MOVIECAM3_DIST_AHEAD 30.0f
#define MOVIECAM3_DIST_SIDE 8.0f
#define MOVIECAM3_HEIGHT 16.0f  // above the player
#define MOVIECAM4_DURATION_MS 3000
#define MOVIECAM5_MAX_DIST 38.0f
#define MOVIECAM5_DIST_AHEAD 30.0f
#define MOVIECAM5_DIST_SIDE 6.0f  // on the other side from MOVIECAM1-3
#define MOVIECAM5_HEIGHT 3.5f
#define MOVIECAM6_DURATION_MS 3000
#define MOVIECAM7_MIN_DURATION_MS 2000  // then it ends once the player's vehicle is off screen
#define MOVIECAM8_DURATION_MS 1000
#define MOVIECAM_LAST_RESORT_DURATION_MS 5000
#define MOVIECAM_GROUND_PROBE_HEIGHT 5.0f  // the ground (or roof) under a fixed camera is searched from this above it
#define MOVIECAM_COP_CAR_RANGE 30.0f  // MOVIECAM7 and 8 follow a police car closer than this to the player
#define MOVIECAM_COP_CAR_MIN_ALIGNMENT 0.8f  // and heading the player's way (the dot product of their forwards)

// Process_AimWeapon (names ours, not the original's (unconfirmed)): AIMWEAPON_SETTINGS's columns
#define AIMWEAPON_SETTING_DIST 0  // the camera's distance behind the aim point (and the most added for the target)
#define AIMWEAPON_SETTING_DIST_ALPHA 1  // added to it, scaled by the cosine of Alpha
#define AIMWEAPON_SETTING_ALPHA_DIST_MULT 2  // Alpha's multiplier in that cosine when the camera looks up
#define AIMWEAPON_SETTING_ALPHA_DEFAULT 3  // the Alpha a reset starts with, and added to a vehicle's
#define AIMWEAPON_SETTING_HEIGHT 4  // the aim point's height over the ped's position (plus 0.5f)
#define AIMWEAPON_SETTING_ALPHA_MAX 5  // Alpha's limits: up to this
#define AIMWEAPON_SETTING_ALPHA_MIN 6  // and down to minus this
// and its other values:
#define AIMWEAPON_SIDE_OFFSET 0.2f  // how far to the camera's right the aim point moves
#define AIMWEAPON_SIDE_OFFSET_HAIRCUT 0.3f  // that, aiming without the arm with a visible new haircut
#define AIMWEAPON_ZOOM_EXTRA_OFFSET 0.1f  // the most a rifle zoom adds to the aim point's height and side offset
#define FREEAIM_PEDHEADING_NONE -1001.0f  // ACQUIRED_FREEAIM_PEDHEADING without a heading
#define FREEAIM_PEDHEADING_SET_MIN -1000.0f  // a heading below this is FREEAIM_PEDHEADING_NONE
#define FREEAIM_INCAR_IDLE_COUNTER_RESET 60000  // a reset counts as idle longer than both ACQUIRED_FREEAIM_STATIC_LIMs
#define MELEE_LOS_RECHECK_TIME 100.0f  // time steps before the melee line of sight is tested again (its sign: clear)
#define AIM_CAM_DIRECTION_NONE -101.0f  // CamDirection when nothing gives the ped a heading
#define AIM_CAM_DIRECTION_SET_MIN -100.0f  // and a CamDirection above this was set
#define CAM_TOUCH_STICK_SCALE -0.075f  // a touch on the ped move widget as stick movement (aim and 1st person modes)

// Process_AimWeapon's lines 1961-1962 put every operation of `x * PI / 180.0f` at the expression's first column: a macro
// (its name is unconfirmed; PedIK.cpp's has the same body)
#define DEGTORAD(x) ((x) * PI / 180.0f)

// the two-player cameras (names ours, not the original's (unconfirmed)):
#define TWOPLAYER_CAM_ALPHA -0.5235988f  // Process_Cam_TwoPlayer's fixed Alpha
#define TWOPLAYER_CAM_NUM_BETA_TESTS 21  // the Betas it tries for a clear line of sight, alternating either side
#define TWOPLAYER_CAM_BETA_TEST_STEP 0.15f  // how far apart they are, and how far ahead a turn is tested
#define TWOPLAYER_CAM_BETA_TEST_MIN 0.01f  // a turn bigger than this is tested first
#define TWOPLAYER_FOCUS_HELP_INTERVAL_MS 60000  // the time between the "WRN2_2P" help messages
#define TWOPLAYER_FOCUS_HELP_MAX_TIMES 6  // and how many are shown
#define TWOPLAYER_CAM_DIST_MULT 0.67f  // the camera's distance: the players' distance apart times this
#define TWOPLAYER_CAM_DIST_MIN 7.0f  // plus this
#define TWOPLAYER_CAM_HEIGHT_MULT 0.1f  // and it's raised by that distance times this
#define TWOPLAYER_TARGETTING_LIMIT 0.9f  // the second player's crosshair keeps within this; past it the camera turns
#define TWOPLAYER_TARGETTING_Y_REST 0.4f  // the crosshair returns to this far below the middle when the stick is idle
#define TWOPLAYER_TARGETTING_RETURN_RATE 0.002f  // that fast per time step
#define TWOPLAYER_LOCKON_STICK_DEADZONE 0.1f  // a stick moved more than this drops the lock-on target
#define TWOPLAYER_SEPARATE_CARS_FOV 80.0f  // the separate-cars cameras' FOV
#define TWOPLAYER_SEPARATE_CARS_DIST_BEHIND 6.0f  // each car's camera position, this far behind it from the other car

// defined further down (Camera.cpp:16228-16229), used earlier
extern uint8 gCurCamColVars;
extern float gCurDistForCam;

// the DW cinematic cameras (names ours, not the original's (unconfirmed)):
#define CAM_LAMPPOST_MIN_UP_Z 0.9f  // an object counts as an upright lamp post with its up vector's z above this
#define PLANESPOTTER_PROBE_DEPTH 100.0f  // Process_DW_PlaneSpotterCam looks for ground this far below the plane
#define PLANESPOTTER_PROBE_OFFSET_MIN 50.0f  // and between these two distances away in x and in y
#define PLANESPOTTER_PROBE_OFFSET_MAX 100.0f
#define PLANESPOTTER_HEIGHT 2.0f  // the camera stands this far above the ground it hits
#define PLANESPOTTER_MIN_DIST 5.0f  // and the camera ends when the plane is closer than this, across the ground
#define DW_PLANECAM1_MIN_DIST_TO_GROUND 30.0f  // Process_DW_PlaneCam1 ends lower than this over the ground

// (compiler-generated from the file-scope definitions below, in definition order; it matches with: gHandShaker's
// CHandShaker() { SetDefaults(); } inline in Camera.h, currentPad = CPad::GetPad(0), CIdleCam() { Init(); },
// vecPedPosEst/vecPedPosTrend/LookatOffset/vecHeadCamOffset/vecWheelCamBoatOffset(Alt) given their values,
// CHeliCamSettings() { SetDefault(); } / ~CHeliCamSettings() {} and gpCamColVars = &gCamColVars[gCurCamColVars])

const char *CINCAM = "CINCAMT";

bool gbFirstPersonRunThisFrame;

CHandShaker gHandShaker[6];

// (compiler-generated: destroys gHandShaker[])

bool gPlayerPedVisible = true;

int8 gbCineyCamMessageDisplayed = 2;

static int32 DirectionIsLooking = LOOKING_FORWARD;

static int32 gLastCamMode = -1;

static uint32 gLastTime2PlayerCameraWasOK;

static uint32 gLastTime2PlayerCameraCollided;

CVector gTargetCoordsForLookingBehind;

bool gAllowScriptedFixedCameraCollision;

bool bDidWeProcessAnyCinemaCam;

float fRangePlayerRadius = 0.5f;

float fCloseNearClipLimit = 0.15f;

float PLAYERPED_LEVEL_SMOOTHING_CONST_INV = 0.6f;

float PLAYERPED_TREND_SMOOTHING_CONST_INV = 0.8f;

float PLAYERFIGHT_LEVEL_SMOOTHING_CONST = 0.9f;

float PLAYERFIGHT_TREND_SMOOTHING_CONST = 0.5f;

static const int HELI_CAM_DIST_AWAY_ONE = 34;

static const int HELI_CAM_DIST_AWAY_TWO = 30;

static const int HELI_CAM_DIST_AWAY_THREE = 25;

static const int HELI_CAM_DIST_AWAY_FOUR = 23;

static const int HELI_CAM_MAX_DIST_AWAY_ONE = 44;

static const int HELI_CAM_MAX_DIST_AWAY_TWO = 50;

static const int HELI_CAM_MAX_DIST_AWAY_THREE = 50;

static const int HELI_CAM_MAX_DIST_AWAY_FOUR = 57;

static const int HELI_CAM_MAX_DIST_AWAY_FIVE = 36;

static const int HELI_CAM_DIST_TOO_CLOSE_ONE = 3;

static const int HELI_CAM_DIST_TOO_CLOSE_TWO = 3;

static const int HELI_CAM_DIST_TOO_CLOSE_THREE = 2;

static const int HELI_CAM_DIST_TOO_CLOSE_FOUR = 1;

static const int HELI_CAM_DIST_TOO_CLOSE_FIVE = 2;

float TiltTopSpeed[5] = {0.035f, 0.035f, 0.001f, 0.005f, 0.035f};

float TiltSpeedStep[5] = {0.016f, 0.016f, 0.0002f, 0.0014f, 0.016f};

float TiltOverShoot[5] = {1.05f, 1.05f, 0.0f, 0.0f, 1.0f};

float ZOOM_ONE_DISTANCE[5] = {-1.0f, -0.2f, -3.2f, 0.05f, -2.41f};

float ZOOM_TWO_DISTANCE[5] = {1.0f, 1.4f, 0.65f, 1.9f, 6.49f};

float ZOOM_THREE_DISTANCE[5] = {6.0f, 6.0f, 15.9f, 15.9f, 15.0f};

float ZmOneAlphaOffset[5] = {0.08f, 0.08f, 0.15f, 0.08f, 0.08f};

float ZmTwoAlphaOffset[5] = {0.07f, 0.08f, 0.3f, 0.08f, 0.08f};

float ZmThreeAlphaOffset[5] = {0.055f, 0.05f, 0.15f, 0.06f, 0.08f};

float INIT_SYPHON_GROUND_DIST = 2.419f;

float INIT_SYPHON_ALPHA_OFFSET = -0.052399f;

float INIT_SYPHON_DEGREE_OFFSET = -0.523658f;

float FrontOffsetSyphon = -0.445058f;

float INIT_SYPHON_Z_OFFSET = -0.5f;

float MAX_ANGLE_BEFORE_AIMWEAPON_JUMPCUT = 30.0f;

bool TEST_FOLLOW_CAR_USING_FOLLOW_PED_CODE = true;

static float DrunkRotation;

// bool JustGoneIntoObbeCamera; (in the DWARF without a location or value: unused, or folded away)

CPad *currentPad = CPad::GetPad(0);

CPad *GetCurrentCameraPad()
{
    if (currentPad == NULL)
        return CPad::GetPad(0);
    return currentPad;
}

CCamera TheCamera;

int8 gCinematicModeSwitchDir = 1;

// the static members (no declaration line in the DWARF; the CCam ones are in .data, the CCamera ones in .bss)
Int32 CCam::CAM_BUMPED_SWING_PERIOD = 800;
Int32 CCam::CAM_BUMPED_END_TIME = 600;
float CCam::CAM_BUMPED_DAMP_RATE = 0.95f;
float CCam::CAM_BUMPED_MOVE_MULT = 0.1f;
float CCamera::m_fMouseAccelHorzntl;
float CCamera::m_fMouseAccelVertical;
float CCamera::m_f3rdPersonCHairMultX;
float CCamera::m_f3rdPersonCHairMultY;

bool PrintDebugCode = true;

int32 gDWLastModeForCineyCam = -1;

static float AvoidTheWallsFraction;

static float AvoidTheWallsFractionSpeed;

int32 gbCineyCamProcessedOnFrame;

class CIdleCam
{
public:
    // zoomState's values: the DWARF's anonymous enum (camera.cpp:420)
    enum
    {
        ZOOMING_IN,
        ZOOMING_OUT,
        ZOOMED_IN,
        ZOOMED_OUT,
    };

    CEntity *pTarget;
    CVector positionToSlerpFrom;
    float timeSlerpStarted;
    float slerpDuration;
    CVector lastIdlePos;
    float slerpTime;
    float timeControlsIdleForIdleToKickIn;
    float timeIdleCamStarted;
    int32 lastFrameProcessed;
    float timeLastTargetSelected;
    float timeMinimumToLookAtSomething;
    float timeTargetEntityWasLastVisible;
    float timeToConsiderNonVisibleEntityAsOccluded;
    float distTooClose;
    float distStartFOVZoom;
    float distTooFar;
    int32 targetLOSFramestoReject;
    int32 targetLOSCounter;
    int32 zoomState;
    float zoomFrom;
    float zoomTo;
    float timeZoomStarted;
    float zoomNearest;
    float zoomFarthest;
    float curFOV;
    float durationFOVZoom;
    bool bForceAZoomOut;
    bool bHasZoomedIn;
    float timeBeforeNewZoomIn;
    float timeLastZoomIn;
    float increaseMinimumTimeFactorforZoomedIn;
    float degreeShakeIdleCam;
    float shakeBuildUpTime;
    int32 lastTimePadTouched;
    int32 idleTickerFrames;
    CCam *pCam;
    CIdleCam() { Init(); }
    void Init();
    void Reset(bool bResetControls);
    void IdleCamGeneralProcess();
    bool Process();
    void Run();
    void ProcessTargetSelection();
    float ProcessSlerp(float *pAngX, float *pAngZ);
    void ProcessFOVZoom(float t);
    bool IsItTimeForIdleCam();
    void GetLookAtPositionOnTarget(CEntity *pTest, CVector *pVec);
    void SetTargetPlayer();
    void SetTarget(CEntity *pEntity);
    void FinaliseIdleCamera(float curAngleX, float curAngleZ, float shakeDegree);
    void VectorToAnglesRotXRotZ(CVector *pV, float *pA, float *pB);
    bool IsTargetValid(CEntity *pTest);
    void ProcessIdleCamTicker();
};

CIdleCam gIdleCam;

void CheckValidCam()
{
}

static CVector vecPedPosEst(0.0f, 0.0f, 10000.0f);

static CVector vecPedPosTrend(0.0f, 0.0f, 0.0f);

void CCam::Process()
{
    gIdleCam.IdleCamGeneralProcess();

    CVector ThisCamsTarget;
    float SpeedVarDesired = 0.0f;
    float Multiplier = 0.0f, Length = 0.0f;
    float FrontX = 0.0f, FrontY = 0.0f, SpeedX = 0.0f, SpeedY = 0.0f;
    float TargetOrientation = 0.0f;

    if (CamTargetEntity == NULL)
    {
        CamTargetEntity = TheCamera.pTargetEntity;
        REGREF(CamTargetEntity, &CamTargetEntity);
    }

    if (gCrossHair[0].m_type == TARGET_FLIGHT)
    {
        CPlayerPed *player = FindPlayerPed(-1);
        if (!player || !player->m_pMyVehicle || player->m_pMyVehicle->GetModelIndex() != MODEL_HYDRA)  // the Hydra
        {
            CWeaponEffects::ClearCrossHairImmediately(0);
        }
    }

    if (m_iFrameNumWereAt < m_iDoCollisionCheckEveryNumOfFrames)
        m_iFrameNumWereAt++;
    else
        m_iFrameNumWereAt = 1;
    m_bCollisionChecksOn = m_iFrameNumWereAt == m_iDoCollisionChecksOnFrameNum;

    if (!m_bCamLookingAtVector)
    {
        if (CamTargetEntity->GetIsTypeVehicle())
        {
            ThisCamsTarget = CamTargetEntity->GetPosition();

            if (CamTargetEntity->GetMatrix().GetForward().x == 0.0f &&
                CamTargetEntity->GetMatrix().GetForward().y == 0.0f)
                TargetOrientation = 0.0f;
            else
                TargetOrientation = CGeneral::GetATanOfXY(CamTargetEntity->GetMatrix().GetForward().x,
                                                          CamTargetEntity->GetMatrix().GetForward().y);

            CVector TempFront(0.0f, 0.0f, 0.0f);
            TempFront.x = CamTargetEntity->GetMatrix().GetForward().x;
            TempFront.y = CamTargetEntity->GetMatrix().GetForward().y;
            TempFront.Normalise();
            Length = CMaths::Sqrt(TempFront.x * TempFront.x + TempFront.y * TempFront.y);
            if (Length != 0.0f)
            {
                TempFront.x = TempFront.x / Length;
                TempFront.y = TempFront.y / Length;
            }

            SpeedX = TempFront.x * ((CPhysical *)CamTargetEntity)->GetMoveSpeed().x;
            SpeedY = TempFront.y * ((CPhysical *)CamTargetEntity)->GetMoveSpeed().y;

            if (SpeedX + SpeedY > 0.0f)
            {
                SpeedVarDesired = MIN(1.0f, CMaths::Sqrt(SpeedX * SpeedX + SpeedY * SpeedY) / 0.9f);
            }
            else
            {
                SpeedVarDesired = -MIN(CMaths::Sqrt(SpeedX * SpeedX + SpeedY * SpeedY) / 1.8f, 0.5f);
            }

            Multiplier = 0.895f;
            SpeedVar = (1.0f - Multiplier) * SpeedVarDesired + Multiplier * SpeedVar;

            if (DirectionWasLooking != LOOKING_FORWARD &&
                !(GetCurrentCameraPad()->GetLookBehindForCar() && !GetCurrentCameraPad()->GetLookLeft(false) &&
                  !GetCurrentCameraPad()->GetLookRight(false)))
            {
                TheCamera.SetCamDirectlyBehind(true);
            }
        }
        else
        {
            if (CamTargetEntity == FindPlayerPed(-1))
            {
                CVector vecTargetPedPos = FindPlayerPed(-1)->GetPosition();
                if (FindPlayerPed(-1)->GetPedIntelligence()->GetTaskClimb())
                    FindPlayerPed(-1)->GetPedIntelligence()->GetTaskClimb()->GetCameraTargetPos(FindPlayerPed(-1),
                                                                                                vecTargetPedPos);

                CVector vecNewPosEstimate, vecNewTrendEstimate;
                float fTimeScaledLevelSmooth, fTimeScaledTrendSmooth;

                if ((vecPedPosEst - vecTargetPedPos).MagnitudeSqr() > 3.0f * 3.0f || CTimer::GetTimeStep() < 0.2f ||
                    Using3rdPersonMouseCam() || TheCamera.GetCamDirectlyBehind() || TheCamera.m_bCamDirectlyInFront)
                {
                    vecNewPosEstimate = vecTargetPedPos;
                    vecNewTrendEstimate = CVector(0.0f, 0.0f, 0.0f);
                }
                else if (FindPlayerPed(-1)->GetPedIntelligence()->GetTaskFighting() && Mode == MODE_AIMWEAPON)
                {
                    fTimeScaledLevelSmooth = CMaths::Pow(PLAYERFIGHT_LEVEL_SMOOTHING_CONST, CTimer::GetTimeStep());
                    vecNewPosEstimate =
                        fTimeScaledLevelSmooth * vecPedPosEst + (1.0f - fTimeScaledLevelSmooth) * vecTargetPedPos;
                    vecNewTrendEstimate = CVector(0.0f, 0.0f, 0.0f);
                }
                else
                {
                    fTimeScaledLevelSmooth =
                        1.0f - CMaths::Pow(PLAYERPED_LEVEL_SMOOTHING_CONST_INV, CTimer::GetTimeStep());
                    fTimeScaledTrendSmooth =
                        1.0f - CMaths::Pow(PLAYERPED_TREND_SMOOTHING_CONST_INV, CTimer::GetTimeStep());

                    vecNewPosEstimate =
                        fTimeScaledLevelSmooth * vecTargetPedPos +
                        (1.0f - fTimeScaledLevelSmooth) * (vecPedPosEst + vecPedPosTrend * CTimer::GetTimeStep());
                    vecNewPosEstimate.z = vecTargetPedPos.z;

                    vecNewTrendEstimate = fTimeScaledTrendSmooth * (vecNewPosEstimate - vecPedPosEst) /
                                              CMaths::Max(1.0f, CTimer::GetTimeStep()) +
                                          (1.0f - fTimeScaledTrendSmooth) * vecPedPosTrend;
                    vecNewTrendEstimate.z = 0.0f;
                }

                ThisCamsTarget = vecNewPosEstimate;

                vecPedPosEst = vecNewPosEstimate;
                vecPedPosTrend = vecNewTrendEstimate;
            }
            else
            {
                ThisCamsTarget = CamTargetEntity->GetPosition();
            }

            if (CamTargetEntity->GetMatrix().GetForward().x == 0.0f &&
                CamTargetEntity->GetMatrix().GetForward().y == 0.0f)
                TargetOrientation = 0.0f;
            else
                TargetOrientation = CGeneral::GetATanOfXY(CamTargetEntity->GetMatrix().GetForward().x,
                                                          CamTargetEntity->GetMatrix().GetForward().y);

            SpeedVar = 0.0f;
            SpeedVarDesired = 0.0f;
        }
    }
    else
    {
        ThisCamsTarget = m_cvecCamFixedModeVector;
    }

    DirectionWasLooking = DirectionIsLooking;
    DirectionIsLooking = LOOKING_FORWARD;

    if (this == &TheCamera.Cams[TheCamera.ActiveCam])
    {
        bool bNotTransitioning = TheCamera.m_uiTransitionState == 0;

        if ((Mode == MODE_BEHINDCAR || Mode == MODE_1STPERSON || Mode == MODE_CAM_ON_A_STRING ||
             Mode == MODE_BEHINDBOAT) &&
            CamTargetEntity->GetIsTypeVehicle())
        {
            bool bIgnoreLeftRight =
                CamTargetEntity && (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_HELI ||
                                    ((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_PLANE);

            // an int ternary (FALSE, or a plain 0: the code can't tell) converted to bool: its `!= 0` reaches
            // InstCombine as an icmp, which inverts the chain's branch and folds into the phi as the original's
            // `eor r6, r1, #1` (!bLookLeft, look-right block first); `false` keeps bLookLeft and the look-left block first
            bool bLookLeft = bIgnoreLeftRight ? FALSE : GetCurrentCameraPad()->GetLookLeft(true);
            bool bLookRight = bIgnoreLeftRight ? FALSE : GetCurrentCameraPad()->GetLookRight(true);

            if (GetCurrentCameraPad()->GetLookBehindForCar())
            {
                TheCamera.m_uiTransitionState = 0;
                TheCamera.m_vecDoingSpecialInterPolation = false;
                TheCamera.m_bWaitForInterpolToFinish = false;

                if (DirectionWasLooking != LOOKING_BEHIND)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_BEHIND;
            }
            else if (bLookLeft)
            {
                TheCamera.m_uiTransitionState = 0;
                TheCamera.m_vecDoingSpecialInterPolation = false;
                TheCamera.m_bWaitForInterpolToFinish = false;

                if (DirectionWasLooking != LOOKING_LEFT)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_LEFT;
            }
            else if (bLookRight)
            {
                TheCamera.m_uiTransitionState = 0;
                TheCamera.m_vecDoingSpecialInterPolation = false;
                TheCamera.m_bWaitForInterpolToFinish = false;

                if (DirectionWasLooking != LOOKING_RIGHT)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_RIGHT;
            }
            else
            {
                if (DirectionWasLooking != LOOKING_FORWARD)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_FORWARD;
            }
        }
        else if (Mode == MODE_FOLLOWPED && CamTargetEntity->GetIsTypePed())
        {
            if (GetCurrentCameraPad()->GetLookBehindForPed())
            {
                if (DirectionWasLooking != LOOKING_BEHIND && bNotTransitioning)
                    TheCamera.m_bJust_Switched = true;
                DirectionIsLooking = LOOKING_BEHIND;
            }
            else
            {
                if (DirectionWasLooking != LOOKING_FORWARD)
                    gCurDistForCam = 1.0f;
                DirectionIsLooking = LOOKING_FORWARD;
            }
        }
        else if (Mode == MODE_AIMWEAPON)
        {
            if (DirectionWasLooking != LOOKING_FORWARD)
                gCurDistForCam = 1.0f;
            DirectionIsLooking = LOOKING_FORWARD;
        }
    }

    if (TheCamera.m_bJust_Switched)
    {
        gCurDistForCam = 1.0f;
        TheCamera.m_bResetOldMatrix = true;
    }

    if (Mode != MODE_BEHINDCAR && Mode != MODE_1STPERSON && Mode != MODE_CAM_ON_A_STRING && Mode != MODE_BEHINDBOAT &&
        Mode != MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        CPostEffects::SpeedFXDisableForThisFrame();
    }

    gbFirstPersonRunThisFrame = false;

    switch (Mode)
    {
    case MODE_BEHINDCAR:
    case MODE_CAM_ON_A_STRING:
    case MODE_BEHINDBOAT:
        Process_FollowCar_SA(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, false);
        break;
    case MODE_FOLLOWPED:
    {
        static bool USE_FOLLOWPED_SA_WITH_MOUSE = true;
        if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && !USE_FOLLOWPED_SA_WITH_MOUSE)
            Process_FollowPedWithMouse(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        else
            Process_FollowPed_SA(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, false);
        break;
    }
    case MODE_SNIPER:
    case MODE_M16_1STPERSON:
    case MODE_HELICANNON_1STPERSON:
    case MODE_CAMERA:
        Process_M16_1stPerson(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_ROCKETLAUNCHER:
        Process_Rocket(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, false);
        break;
    case MODE_ROCKETLAUNCHER_HS:
        Process_Rocket(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired, true);
        break;
    case MODE_AIMWEAPON:
    case MODE_AIMWEAPON_FROMCAR:
    case MODE_AIMWEAPON_ATTACHED:
        Process_AimWeapon(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_WHEELCAM:
        Process_WheelCam(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_FIXED:
        Process_Fixed(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_SPECIAL_FIXED_FOR_SYPHON:
        Process_SpecialFixedForSyphon(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_1STPERSON:
        Process_1stPerson(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_FLYBY:
        Process_FlyBy(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_PED_DEAD_BABY:
        ProcessPedsDeadBaby();
        TheCamera.m_bPlayerIsInGarage = false;
        TheCamera.m_bJustCameOutOfGarage = false;
        break;
    case MODE_TWOPLAYER:
        Process_Cam_TwoPlayer();
        break;
    case MODE_TWOPLAYER_IN_CAR_AND_SHOOTING:
        Process_Cam_TwoPlayer_InCarAndShooting();
        break;
    case MODE_TWOPLAYER_SEPARATE_CARS:
        Process_Cam_TwoPlayer_Separate_Cars();
        break;
    case MODE_TWOPLAYER_SEPARATE_CARS_TOPDOWN:
        Process_Cam_TwoPlayer_Separate_Cars_TopDown();
        break;
    case MODE_EDITOR:
        Process_Editor(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_SNIPER_RUNABOUT:
    case MODE_ROCKETLAUNCHER_RUNABOUT:
    case MODE_1STPERSON_RUNABOUT:
    case MODE_M16_1STPERSON_RUNABOUT:
    case MODE_FIGHT_CAM_RUNABOUT:
    case MODE_ROCKETLAUNCHER_RUNABOUT_HS:
        Process_1rstPersonPedOnPC(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired);
        break;
    case MODE_ARRESTCAM_ONE:
        ProcessArrestCamOne();
        break;
    case MODE_ARRESTCAM_TWO:
        break;
    case MODE_ATTACHCAM:
        Process_AttachedCam();
        break;
    case MODE_DW_HELI_CHASE:
        Process_DW_HeliChaseCam(false);
        break;
    case MODE_DW_CAM_MAN:
        Process_DW_CamManCam(false);
        break;
    case MODE_DW_BIRDY:
        Process_DW_BirdyCam(false);
        break;
    case MODE_DW_PLANE_SPOTTER:
        Process_DW_PlaneSpotterCam(false);
        break;
    case MODE_DW_DOG_FIGHT:
        Process_DW_DogFightCam(false);
        break;
    case MODE_DW_FISH:
        Process_DW_FishCam(false);
        break;
    case MODE_DW_PLANECAM1:
        Process_DW_PlaneCam1(false);
        break;
    case MODE_DW_PLANECAM2:
        Process_DW_PlaneCam2(false);
        break;
    case MODE_DW_PLANECAM3:
        Process_DW_PlaneCam3(false);
        break;
    default:
        Source = CVector(0.0f, 0.0f, 0.0f);
        Front = CVector(0.0f, 1.0f, 0.0f);
        Up = CVector(0.0f, 0.0f, 1.0f);
        break;
    }

    if (Mode < MODE_DW_HELI_CHASE || Mode > MODE_DW_PLANECAM3)
    {
        gDWLastModeForCineyCam = -1;
    }

    gLastCamMode = Mode;

    CVector VecForBetaAlpha = Source - m_cvecTargetCoorsForFudgeInter;
    float DistOnGround = CMaths::Sqrt(VecForBetaAlpha.x * VecForBetaAlpha.x + VecForBetaAlpha.y * VecForBetaAlpha.y);
    m_fTrueBeta = CGeneral::GetATanOfXY(VecForBetaAlpha.x, VecForBetaAlpha.y);
    m_fTrueAlpha = CGeneral::GetATanOfXY(DistOnGround, VecForBetaAlpha.z);

    if (TheCamera.m_uiTransitionState == 0)
    {
        KeepTrackOfTheSpeed(Source, m_cvecTargetCoorsForFudgeInter, Up, m_fTrueAlpha, m_fTrueBeta, FOV);
    }

    LookingBehind = LookingLeft = LookingRight = false;
    SourceBeforeLookBehind = Source;

    if (this == &TheCamera.Cams[TheCamera.ActiveCam])
    {
        if (DirectionIsLooking == LOOKING_BEHIND)
        {
            LookBehind();
        }
        else if (DirectionIsLooking == LOOKING_LEFT)
        {
            LookRight(false);
        }
        else if (DirectionIsLooking == LOOKING_RIGHT)
        {
            LookRight(true);
        }

        DirectionWasLooking = DirectionIsLooking;
    }

    if (TheCamera.m_bFOVScript)
    {
        FOV = TheCamera.m_MyFOV;
        TheCamera.m_bFOVScript = false;
    }

    if (TheCamera.m_bVectorMoveScript)
    {
        Source = TheCamera.m_VectorMoveScript;
        TheCamera.m_bVectorMoveScript = false;
    }

    if (TheCamera.m_bVectorTrackScript)
    {
        Front = TheCamera.m_VectorTrackScript - Source;
        Front.Normalise();
        GetVectorsReadyForRW();
        TheCamera.m_bVectorTrackScript = false;
    }
}

bool bIsLampPost(int32 idx)
{
    return idx == MI_SINGLESTREETLIGHTS1 || idx == MI_SINGLESTREETLIGHTS2 || idx == MI_SINGLESTREETLIGHTS3 ||
           idx == MI_BOLLARDLIGHT || idx == MI_MLAMPPOST || idx == MI_STREETLAMP1 || idx == MI_STREETLAMP2 ||
           idx == MI_TELPOLE02 || idx == MI_TRAFFICLIGHTS_MIAMI || idx == MI_TRAFFICLIGHTS_TWOVERTICAL ||
           idx == MI_TRAFFICLIGHTS_3 || idx == MI_TRAFFICLIGHTS_4 || idx == MI_TRAFFICLIGHTS_GAY ||
           idx == MI_TRAFFICLIGHTS_5;
}

void WellBufferMe(float TheTarget, float *TheValueToChange, float *ValueSpeedSoFar, float TopSpeed, float SpeedStep,
                  bool IsAnAngle)
{
    float DeltaChange = 0.0f;
    float ReqSpeed;

    DeltaChange = TheTarget - *TheValueToChange;

    if (IsAnAngle)
    {
        while (DeltaChange >= PI)
            DeltaChange -= TWOPI;
        while (DeltaChange < -PI)
            DeltaChange += TWOPI;
    }

    ReqSpeed = DeltaChange * TopSpeed;

    if (ReqSpeed - *ValueSpeedSoFar > 0.0f)
        *ValueSpeedSoFar += SpeedStep * CMaths::Abs(ReqSpeed - *ValueSpeedSoFar) * CTimer::GetTimeStep();
    else
        *ValueSpeedSoFar -= SpeedStep * CMaths::Abs(ReqSpeed - *ValueSpeedSoFar) * CTimer::GetTimeStep();

    if (ReqSpeed < 0.0f && *ValueSpeedSoFar < ReqSpeed)
        *ValueSpeedSoFar = ReqSpeed;
    else if (ReqSpeed > 0.0f && *ValueSpeedSoFar > ReqSpeed)
        *ValueSpeedSoFar = ReqSpeed;

    *TheValueToChange += *ValueSpeedSoFar * MIN(10.0f, CTimer::GetTimeStep());
}

void MakeAngleLessThan180(float &AngleToChange)
{
    while (AngleToChange >= PI)
        AngleToChange -= TWOPI;
    while (AngleToChange < -PI)
        AngleToChange += TWOPI;
}

// line 1202 (inline, no out-of-line copy)
inline void CCam::ClipBeta()
{
    if (Beta > PI)
        Beta -= TWOPI;
    else if (Beta < -PI)
        Beta += TWOPI;
}

bool CCam::GetBoatLook_L_R_HeightOffset(float &HeightOffset)
{
    int nModelIndex = 0;
    if (CamTargetEntity)
    {
        nModelIndex = CamTargetEntity->GetModelIndex();
    }
    else
    {
        return false;
    }

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    int32 nHandlingIndex = pModelInfo->m_handlingId;

    tBoatHandlingData *pBoatHandlingData = mod_HandlingManager.GetBoatPointer(nHandlingIndex);
    if (pBoatHandlingData)
    {
        HeightOffset = pBoatHandlingData->Look_L_R_CamHeight;
        return true;
    }

    return false;
}

void CCam::GetVectorsReadyForRW()
{
    CVector TempRight;
    Up = CVector(0.0f, 0.0f, 1.0f);
    Front.Normalise();
    if (Front.x == 0.0f && Front.y == 0.0f)
    {
        Front.x = CAM_FRONT_MIN_XY;
        Front.y = CAM_FRONT_MIN_XY;
    }

    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);
}

bool CCam::GetWeaponFirstPersonOn()
{
    if (CamTargetEntity && CamTargetEntity->GetIsTypePed())
        return ((CPed *)CamTargetEntity)->GetWeapon()->GetFirstPersonWeaponMode();
    return false;
}

void CCam::Init()
{
    // Statement order from the line table: BetaSpeed after m_fRealGroundDist (its store merges into Beta's strd),
    // DistanceSpeed right after Distance (one vst with CA_MIN/MAX_DISTANCE), m_bFixingBeta after m_fTiltSpeed.
    gIdleCam.Reset(true);

    Mode = MODE_FOLLOWPED;

    Front = CVector(0.0f, 0.0f, -1.0f);
    Up = CVector(0.0f, 0.0f, 1.0f);

    Rotating = false;
    m_iDoCollisionChecksOnFrameNum = 1;
    m_iDoCollisionCheckEveryNumOfFrames = 9;
    m_iFrameNumWereAt = 0;
    m_bCollisionChecksOn = true;
    m_fRealGroundDist = 0.0f;
    BetaSpeed = 0.0f;
    AlphaSpeed = 0.0f;

    m_fCameraHeightMultiplier = 0.75f;
    Distance = 30.0f;
    DistanceSpeed = 0.0f;
    m_pLastCarEntered = NULL;
    m_pLastPedLookedAt = NULL;
    ResetStatics = true;
    ResetKeyboardStatics = true;
    Beta = 0.0f;
    m_fTilt = 0.0f;
    m_fTiltSpeed = 0.0f;
    m_bFixingBeta = false;
    CA_MIN_DISTANCE = 0.0f;
    CA_MAX_DISTANCE = 0.0f;

    LookingBehind = false;
    LookingLeft = false;
    LookingRight = false;
    m_fPlayerInFrontSyphonAngleOffSet = 20.0f * PI / 180.0f;
    m_fSyphonModeTargetZOffSet = 0.5f;
    m_fRadiusForDead = 1.5f;
    DirectionWasLooking = LOOKING_FORWARD;
    LookBehindCamWasInFront = false;
    m_fCloseInPedHeightOffset = 0.0f;
    m_fCloseInPedHeightOffsetSpeed = 0.0f;
    m_fCloseInCarHeightOffset = 0.0f;
    m_fCloseInCarHeightOffsetSpeed = 0.0f;
    m_fDimensionOfHighestNearCar = 0.0f;
    m_fPedBetweenCameraHeightOffset = 0.0f;

    Beta_Targeting = 0.0f;
    X_Targetting = 0.0f;
    Y_Targetting = 0.0f;
    CarWeAreFocussingOn = 0;
    CarWeAreFocussingOnI = 0.0f;
    m_fCamBumpedHorz = 1.0f;
    m_fCamBumpedVert = 0.0f;
    m_nCamBumpedTime = 0;

    for (int i = 0; i < 4; i++)
    {
        m_aTargetHistoryPos[i] = CVector(0.0f, 0.0f, 0.0f);
        m_nTargetHistoryTime[i] = 0;
    }
    m_nCurrentHistoryPoints = 0;

    gPlayerPedVisible = true;
    gbCineyCamMessageDisplayed = 2;
    DirectionIsLooking = LOOKING_FORWARD;
    gLastCamMode = -1;

    gLastTime2PlayerCameraWasOK = 0;
    gLastTime2PlayerCameraCollided = 0;

    TheCamera.m_bForceCinemaCam = false;
}

bool CCam::LookBehind()
{
    CColPoint colPoint;
    CVector TestVector;
    CVector TargetCoors;

    bool bIsCar = (Mode == MODE_BEHINDCAR || Mode == MODE_CAM_ON_A_STRING || Mode == MODE_BEHINDBOAT) &&
                  CamTargetEntity->GetIsTypeVehicle();
    bool bIsPed = CamTargetEntity->GetIsTypePed();
    bool bIsFPCar = Mode == MODE_1STPERSON && CamTargetEntity->GetIsTypeVehicle();

    if (!bIsCar && !bIsFPCar && !bIsPed)
        return false;

    TargetCoors = CamTargetEntity->GetPosition();
    Front = CamTargetEntity->GetPosition() - Source;

    if (bIsCar)
    {
        TargetCoors = gTargetCoordsForLookingBehind;

        LookingBehind = true;

        bool ViewNotClear = false;
        float GroundDistance = 0.0f;

        if (Mode == MODE_CAM_ON_A_STRING)
            GroundDistance = CA_MAX_DISTANCE;
        else
            GroundDistance = 15.5f;

        Source = CamTargetEntity->GetMatrix().GetForward();

        Source.z += 0.2f;
        Source = TargetCoors + GroundDistance * Source;

        CVector TempSource;
        CVector TempTarget = TargetCoors;

        CWorld::pIgnoreEntity = CamTargetEntity;
        TheCamera.CameraGenericModeSpecialCases(NULL);
        TheCamera.CameraVehicleModeSpecialCases((CVehicle *)CamTargetEntity);
        TheCamera.CameraColDetAndReact(&Source, &TempTarget);

        Front = CamTargetEntity->GetPosition() - Source;
        GetVectorsReadyForRW();

        TheCamera.ImproveNearClip((CVehicle *)CamTargetEntity, NULL, &Source, &TempTarget);
        CWorld::pIgnoreEntity = NULL;
    }

    if (bIsFPCar)
    {
        LookingBehind = true;

        float DistanceInFront;
        RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_CLOSE);

        Front = CamTargetEntity->GetMatrix().GetForward();
        Front.Normalise();
        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            Source.z -= 0.5f;
        }

        if (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_BIKE)
        {
            static float gDistanceInFront = 2.3f;

            Source += gDistanceInFront * Front;

            Front = -Front;

            GetVectorsReadyForRW();
        }
        else if (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_HELI)
        {
            Front = -1.0f * CamTargetEntity->GetMatrix().GetUp();
            Up = CamTargetEntity->GetMatrix().GetForward();
            Source += 0.25f * Front;
        }
        else
        {
            Source += 0.25f * Front;
            Front = -Front;
        }
    }

    if (bIsPed)
    {
        static float extraPedLookBackDist = 2.0f;

        Source = CVector(-CMaths::Cos(Beta), -CMaths::Sin(Beta), 0.0f);
        Source.z -= DotProduct(((CPed *)CamTargetEntity)->m_vecGroundNormal, Source);
        Source.z += 0.3f;
        Source.Normalise();
        Source = Source * MAX(TheCamera.m_fPedZoomSmoothed + extraPedLookBackDist, 0.6f) + TargetCoors;

        CVector TestTarget;

        CVector TempSource;

        static float gLookBackNearZModSource[3] = {0.6f, 0.0f, 0.0f};
        static float gLookBackNearZModTarget[3] = {0.6f, 0.6f, 0.6f};

        // unused: the DWARF lists them without a location, so their values aren't in the binary
        static float gLookBackZModColModSource[3];
        static float gLookBackZModColModTarget[3];

        static float gScaleWhenLookingBackSwimming[3] = {-1.0f, -1.0f, -1.0f};
        static float gExtraHeightWhenLookingBackSwimming[3] = {0.0f, 1.0f, 1.0f};

        float scaleOfCollision;
        int idx = TheCamera.m_nPedZoom - 1;
        float zDeltaSrc = gLookBackNearZModSource[idx];
        float zDeltaDst = gLookBackNearZModTarget[idx];
        float zColModSrc = gLookBackZModColModSource[idx];  // unused
        float zColModDst = gLookBackZModColModTarget[idx];  // unused

        if (((CPed *)CamTargetEntity)->GetPedIntelligence()->GetTaskSwim())
        {
            float scale = gScaleWhenLookingBackSwimming[idx];
            float extraHeight = gExtraHeightWhenLookingBackSwimming[idx];

            CVector ToTarget = TargetCoors - Source;
            Source = TargetCoors + ToTarget * scale;
            Source.z += extraHeight;
        }

        Source.z += zDeltaSrc;
        TargetCoors.z += zDeltaDst;

        TheCamera.HandleCameraMotionForDucking((CPed *)CamTargetEntity, &Source, &TargetCoors, false);

        TheCamera.CameraGenericModeSpecialCases((CPed *)CamTargetEntity);
        TheCamera.CameraPedModeSpecialCases((CPed *)CamTargetEntity);
        TheCamera.CameraColDetAndReact(&Source, &TargetCoors);

        Front = TargetCoors - Source;
        GetVectorsReadyForRW();

        TheCamera.ImproveNearClip(NULL, (CPed *)CamTargetEntity, &Source, &TargetCoors);

        float nc = RwCameraGetNearClipPlane(Scene.camera);
        if (nc > 0.05f && TheCamera.m_nPedZoom == ZOOM_ONE)
        {
            RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_CLOSE);
        }
    }

    GetVectorsReadyForRW();

    return true;
}

float BOAT_1STPERSON_LR_OFFSETZ = 0.2f;

float BOAT_1STPERSON_L_OFFSETX = 0.7f;

float BOAT_1STPERSON_R_OFFSETX = 0.3f;

bool CCam::LookLeft()
{
    return LookRight(false);
}

bool CCam::LookRight(bool bIsRight)
{
    bool bIsCar = (Mode == MODE_BEHINDCAR || Mode == MODE_CAM_ON_A_STRING || Mode == MODE_BEHINDBOAT) &&
                  CamTargetEntity->GetIsTypeVehicle();
    bool bIsPed = CamTargetEntity->GetIsTypePed();
    bool bIsFPCar = Mode == MODE_1STPERSON && CamTargetEntity->GetIsTypeVehicle();

    float signForLeftRightSwitch;

    if (!bIsRight)
    {
        signForLeftRightSwitch = -1.0f;
        LookingLeft = true;
    }
    else
    {
        signForLeftRightSwitch = 1.0f;
        LookingRight = true;
    }

    if (!bIsCar && !bIsFPCar && !bIsPed)
        return false;

    if (bIsCar)
    {
        CVector TargetCoors;
        CColPoint colPoint;

        float Offset = HALFPI;

        bool ViewNotClear = false;
        TargetCoors = CamTargetEntity->GetPosition();

        float GroundDistance = 0.0f;
        if (Mode == MODE_CAM_ON_A_STRING)
        {
            GroundDistance = CA_MAX_DISTANCE;
        }
        else if (Mode == MODE_BEHINDBOAT)
        {
            GroundDistance = 9.0f;
            float BoatLookLeftAndRightOffset = 0.0f;
            if (GetBoatLook_L_R_HeightOffset(BoatLookLeftAndRightOffset) && !CCullZones::Cam1stPersonForPlayer())
            {
                Source.z = TargetCoors.z + BoatLookLeftAndRightOffset;
            }
        }
        else
        {
            GroundDistance = 9.0f;
        }

        CVector CarForward = CamTargetEntity->GetMatrix().GetForward();
        CarForward.Normalise();
        float CarAngle = CGeneral::GetATanOfXY(CarForward.x, CarForward.y);

        // Offset's location list is HALFPI (its initial value) and then the product
        Offset *= signForLeftRightSwitch;
        CarAngle += Offset;

        Source.x = TargetCoors.x + GroundDistance * CMaths::Cos(CarAngle);
        Source.y = TargetCoors.y + GroundDistance * CMaths::Sin(CarAngle);

        CColModel &TargetColModel = CamTargetEntity->GetColModel();
        CVector TempSource;
        CVector TempTarget = TargetCoors;
        float fOriginalHeight = Source.z;
        float VehicleWidth;

        CWorld::pIgnoreEntity = CamTargetEntity;
        TheCamera.CameraGenericModeSpecialCases(NULL);
        TheCamera.CameraVehicleModeSpecialCases((CVehicle *)CamTargetEntity);
        TheCamera.CameraColDetAndReact(&Source, &TempTarget);
        CWorld::pIgnoreEntity = NULL;

        CVector vecRightSideHeight = CamTargetEntity->GetPosition();
        if (bIsRight)
            vecRightSideHeight += CamTargetEntity->GetMatrix().GetRight() * TargetColModel.GetBoundBox().m_vecMin.x;
        else
            vecRightSideHeight += CamTargetEntity->GetMatrix().GetRight() * TargetColModel.GetBoundBoxMax().x;

        vecRightSideHeight += CamTargetEntity->GetMatrix().GetUp() * TargetColModel.GetBoundBoxMax().z;
        float fLimitHeight = MIN(fOriginalHeight, MAX(m_cvecTargetCoorsForFudgeInter.z, vecRightSideHeight.z) + 0.1f);
        Source.z = MAX(fLimitHeight, Source.z);

        Front = CamTargetEntity->GetPosition() - Source;
        Front.z += 1.1f;

        if (Mode == MODE_BEHINDBOAT)
            Front.z += 1.2f;

        GetVectorsReadyForRW();
    }
    else if (bIsFPCar)
    {
        if (!bIsRight)
            LookingLeft = true;
        else
            LookingRight = true;

        float fpClipInCar;
        RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_CLOSE);

        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (((CVehicle *)CamTargetEntity)->pDriver)
            {
                CVector vecShoulderHeight(0.0f, 0.0f, 0.0f);
                CPed *pPed = ((CVehicle *)CamTargetEntity)->pDriver;

                pPed->SetPedPositionInCar();
                pPed->UpdateRwMatrix();
                pPed->UpdateRwFrame();
                pPed->UpdateRpHAnim();

                pPed->GetBonePosition(vecShoulderHeight, BONETAG_NECK, true);

                if (bIsRight)
                    vecShoulderHeight += BOAT_1STPERSON_L_OFFSETX * CamTargetEntity->GetMatrix().GetRight();
                else
                    vecShoulderHeight += BOAT_1STPERSON_R_OFFSETX * CamTargetEntity->GetMatrix().GetRight();
                vecShoulderHeight += BOAT_1STPERSON_LR_OFFSETZ * CamTargetEntity->GetMatrix().GetUp();
                Source = vecShoulderHeight;
            }
            else
            {
                Source.z -= 0.5f;
            }
        }

        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
            Source -= 0.35f * CamTargetEntity->GetMatrix().GetRight();

        Up = CamTargetEntity->GetMatrix().GetUp();
        Up.Normalise();
        Front = CamTargetEntity->GetMatrix().GetForward();
        Front.Normalise();

        if (bIsRight)
            Front = CrossProduct(Front, Up);
        else
            Front = CrossProduct(Up, Front);

        Front.Normalise();

        if (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_BIKE)
            Source -= 1.45f * Front;
    }

    return true;
}

void CCam::KeepTrackOfTheSpeed(const CVector &TheSource, const CVector &TheTargetToLookAt, const CVector &TheUpVector,
                               const float &TrueAlpha, const float &TrueBeta, const float &TheFOV)
{
    static CVector PreviousSource = TheSource;
    static CVector PreviousTarget = TheTargetToLookAt;
    static CVector PreviousUp = TheUpVector;

    static float PreviousBeta = TrueBeta;
    static float PreviousAlpha = TrueAlpha;
    static float PreviousFov = TheFOV;

    if (TheCamera.m_bJust_Switched)
    {
        PreviousSource = TheSource;
        PreviousTarget = TheTargetToLookAt;
        PreviousUp = TheUpVector;
    }

    m_cvecSourceSpeedOverOneFrame = TheSource - PreviousSource;
    m_cvecTargetSpeedOverOneFrame = TheTargetToLookAt - PreviousTarget;
    m_cvecUpOverOneFrame = TheUpVector - PreviousUp;
    m_fFovSpeedOverOneFrame = TheFOV - PreviousFov;
    m_fBetaSpeedOverOneFrame = TrueBeta - PreviousBeta;
    MakeAngleLessThan180(m_fBetaSpeedOverOneFrame);
    m_fAlphaSpeedOverOneFrame = TrueAlpha - PreviousAlpha;
    MakeAngleLessThan180(m_fAlphaSpeedOverOneFrame);

    PreviousSource = TheSource;
    PreviousTarget = TheTargetToLookAt;
    PreviousUp = TheUpVector;
    PreviousBeta = TrueBeta;
    PreviousAlpha = TrueAlpha;
    PreviousFov = TheFOV;
}

float FTrunc(float n, int digits)
{
    float doComplete5i;
    float doComplete5;
    float result;
    doComplete5 = n * powf(10.0f, digits + 1);
    if (n < 0.0f)
        doComplete5 -= 5.0f;
    else
        doComplete5 += 5.0f;
    doComplete5 /= 10.0f;
    modff(doComplete5, &doComplete5i);
    result = doComplete5i / powf(10.0f, digits);
    return result;
}

void VecTrunc(CVector *pV, int digits)
{
    pV->x = FTrunc(pV->x, digits);
    pV->y = FTrunc(pV->y, digits);
    pV->z = FTrunc(pV->z, digits);
}

float AIMWEAPON_STICK_SENS = 0.007f;

float AIMWEAPON_FREETARGET_SENS = 0.1f;

float AIMWEAPON_DRIVE_SENS_MULT = 0.25f;

float AIMWEAPON_DRIVE_CLOSE_ENOUGH = 0.17453294f;

float AIMWEAPON_RIFLE1_ZOOM = 50.0f;

float AIMWEAPON_RIFLE2_ZOOM = 35.0f;

// AIMWEAPON_SETTINGS's rows and Process_AimWeapon's nAimType: the DWARF's anonymous enum (camera.cpp:1794)
enum
{
    AIMWEAPON_ONFOOT,
    AIMWEAPON_ONBIKE,
    AIMWEAPON_INCAR,
    AIMWEAPON_MELEE,
};

float AIMWEAPON_SETTINGS[4][7] = {
    {1.0f, 1.6f, 1.0f, -0.12f, 0.0f, 0.7853982f, 1.553343f},
    {3.5f, 0.7f, 1.0f, -0.16f, 0.2f, DEGTORAD(35.0f), DEGTORAD(70.0f)},
    {6.0f, 0.7f, 1.0f, -0.16f, 0.4f, DEGTORAD(35.0f), DEGTORAD(70.0f)},
    {2.5f, 0.7f, 1.0f, -0.12f, 0.15f, 0.7853982f, 0.79412484f},
};

static bool ACQUIRED_FREEAIM_DIRECTION;

static int32 ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER;

static float ACQUIRED_FREEAIM_PEDHEADING = FREEAIM_PEDHEADING_NONE;

// uint32 FREEAIM_INCAR_TARGET_TAP_TIME; (in the DWARF without a location or value: unused, or folded away)

int32 ACQUIRED_FREEAIM_STATIC_LIM_A = 5000;

int32 ACQUIRED_FREEAIM_STATIC_LIM_B = 2000;

static TweakFloat fTweakFOV = 1.1f;

static TweakFloat fMouseAvoidGeomReturnRate = 0.92f;

static TweakFloat fTweakPedAimDirn = -0.05f;

static TweakFloat AIMWEAPON_FOV_ZOOM_RATE = 1.0f;

static TweakFloat AIMWEAPON_EXTRA_MELEE_TARGETING_ALPHA = 3.0f;

static TweakFloat AIMWEAPON_EXTRA_MELEE_TARGETING_BETA = 20.0f;

static TweakFloat AIMWEAPON_EXTRA_MELEE_FIGHTING_ALPHA = 0.0f;

static TweakFloat AIMWEAPON_EXTRA_MELEE_FIGHTING_BETA = 70.0f;

static TweakFloat AIMWEAPON_EXTRA_MELEE_ANGLE_RATE = 0.96f;

// Line 2255 is its own `if` with an empty body (its test re-reads m_pMyVehicle and line 2259's columns repeat
// bInVehicle: `else if (bInVehicle && m_pMyVehicle && ...->pDriver == pPed)`).
void CCam::Process_AimWeapon(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                             float SpeedVarDesired)
{
    static CVector vecWeaponTargetPos(0.0f, 0.0f, 0.0f);
    CVector vecTargetCoords, vecIdealSource;
    float fStickX, fStickY;
    float StickAlphaOffset = 0.0f;
    float StickBetaOffset = 0.0f;

    if (!CamTargetEntity->GetIsTypePed())
        return;

    if (!((CPed *)CamTargetEntity)->IsPlayer())
        return;

    CPed *pPed = (CPed *)CamTargetEntity;
    CWeaponInfo *pWeaponInfo;
    if (pPed->GetPedIntelligence()->GetTaskUseGun())
        pWeaponInfo = pPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo();
    else
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), 1);

    int nAimType;
    if (pPed->m_nPedFlags.bInVehicle)
    {
        if (pPed->m_pMyVehicle && (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
                                   pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
        {
            nAimType = AIMWEAPON_ONBIKE;
        }
        else
        {
            nAimType = AIMWEAPON_INCAR;
        }
    }
    else if (pPed->GetPedIntelligence()->GetTaskJetPack())
        nAimType = AIMWEAPON_ONBIKE;
    else
        nAimType = pPed->GetWeapon()->IsTypeMelee() ? AIMWEAPON_MELEE : AIMWEAPON_ONFOOT;

    float fDesiredFOV = CAM_DEFAULT_FOV;
    if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_AK47 || pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_M4)
        fDesiredFOV = AIMWEAPON_RIFLE1_ZOOM;
    else if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_COUNTRYRIFLE)
        fDesiredFOV = AIMWEAPON_RIFLE2_ZOOM;

    if (!TheCamera.m_uiTransitionState)
    {
        if (ResetStatics && pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_COUNTRYRIFLE)
        {
            FOV = fDesiredFOV;
        }
        else
        {
            float fRate = AIMWEAPON_FOV_ZOOM_RATE * CTimer::GetTimeStep();
            if (fDesiredFOV > FOV + fRate)
                FOV += fRate;
            else if (fDesiredFOV < FOV - fRate)
                FOV -= fRate;
            else
                FOV = fDesiredFOV;
        }
    }

    float fAspectR;

    float fAimAngleBeta, fAimAngleAlpha;
    static float FIGHT_AIM_TOWARD_TARGET = 0.0f;
    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
    {
        static float FIGHT_AIM_ANGLE_ALPHA = 3.0f;
        static float FIGHT_AIM_ANGLE_BETA = 20.0f;
        float fDesFightAimAngleAlpha = AIMWEAPON_EXTRA_MELEE_TARGETING_ALPHA;
        float fDesFightAimAngleBeta = AIMWEAPON_EXTRA_MELEE_TARGETING_BETA;
        float fDesFightAimTowardTarget = 0.0f;
        if (pPed->GetPedIntelligence()->GetTaskFighting() && pPed->GetMoveState() < PEDMOVE_WALK &&
            pPed->GetWeaponLockOnTarget())
        {
            static float sAimWeaponMeleeLOSCounter = 0.0f;
            if (sAimWeaponMeleeLOSCounter > CTimer::GetTimeStep())
                sAimWeaponMeleeLOSCounter -= CTimer::GetTimeStep();
            else if (sAimWeaponMeleeLOSCounter < -CTimer::GetTimeStep())
                sAimWeaponMeleeLOSCounter += CTimer::GetTimeStep();
            else
            {
                CVector vecTestPos = pPed->GetPosition() + CVector(0.0f, 0.0f, 0.75f);
                CVector vecOffset = CrossProduct(pPed->GetWeaponLockOnTarget()->GetPosition() - pPed->GetPosition(),
                                                 CVector(0.0f, 0.0f, 1.0f));
                vecOffset *= 2.0f / CMaths::Max(0.7f, vecOffset.Magnitude());
                if (CWorld::GetIsLineOfSightClear(vecTestPos, vecTestPos + vecOffset, true, true, false, true, false,
                                                  true, true))
                    sAimWeaponMeleeLOSCounter = MELEE_LOS_RECHECK_TIME;
                else
                    sAimWeaponMeleeLOSCounter = -MELEE_LOS_RECHECK_TIME;
            }

            if (sAimWeaponMeleeLOSCounter >= 0.0f)
            {
                fDesFightAimAngleAlpha = AIMWEAPON_EXTRA_MELEE_FIGHTING_ALPHA;
                fDesFightAimAngleBeta = AIMWEAPON_EXTRA_MELEE_FIGHTING_BETA;
                fDesFightAimTowardTarget = 1.0f;
            }
        }

        if (ResetStatics)
        {
            FIGHT_AIM_ANGLE_ALPHA = fDesFightAimAngleAlpha;
            FIGHT_AIM_ANGLE_BETA = fDesFightAimAngleBeta;
            FIGHT_AIM_TOWARD_TARGET = 0.0f;
        }
        else if (!TheCamera.m_uiTransitionState)
        {
            float fRate = CMaths::Pow(AIMWEAPON_EXTRA_MELEE_ANGLE_RATE, CTimer::GetTimeStep());
            FIGHT_AIM_ANGLE_ALPHA = fRate * FIGHT_AIM_ANGLE_ALPHA + (1.0f - fRate) * fDesFightAimAngleAlpha;
            FIGHT_AIM_ANGLE_BETA = fRate * FIGHT_AIM_ANGLE_BETA + (1.0f - fRate) * fDesFightAimAngleBeta;
            FIGHT_AIM_TOWARD_TARGET = fRate * FIGHT_AIM_TOWARD_TARGET + (1.0f - fRate) * fDesFightAimTowardTarget;
        }

        // the statics are read into the locals first, alpha first (the DWARF has fAimAngleBeta in the static's register
        // from the merge block's start, and alpha's load must come first for GVN to insert its reload on the
        // ResetStatics-false, transition path first: that sets the merged values' register order), then converted
        fAimAngleAlpha = FIGHT_AIM_ANGLE_ALPHA;
        fAimAngleBeta = FIGHT_AIM_ANGLE_BETA;

        fAimAngleBeta = DEGTORAD(fAimAngleBeta);
        fAimAngleAlpha = DEGTORAD(fAimAngleAlpha);
    }
    else
    {
        float fScreenAngle, fScreenPosMult;
        fScreenAngle = FOV * 0.5f * PI / 180.0f;
        fScreenPosMult = (CCamera::m_f3rdPersonCHairMultX - 0.5f) * 2.0f;
        fAimAngleBeta = CMaths::ATan(CMaths::Tan(fScreenAngle) * fScreenPosMult);

        fScreenPosMult = (0.5f - CCamera::m_f3rdPersonCHairMultY) * 2.0f;
        fAimAngleAlpha = CMaths::ATan(CMaths::Tan(fScreenAngle) * (fScreenPosMult * (1.0f / CDraw::GetAspectRatio())));

        FIGHT_AIM_TOWARD_TARGET = 0.0f;
    }

    if (ResetStatics)
    {
        TheCamera.ResetDuckingSystem(pPed);

        Rotating = false;
        m_bCollisionChecksOn = true;
        ACQUIRED_FREEAIM_DIRECTION = true;
        ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = FREEAIM_INCAR_IDLE_COUNTER_RESET;
        ACQUIRED_FREEAIM_PEDHEADING = FREEAIM_PEDHEADING_NONE;

        AlphaSpeed = 0.0f;
        BetaSpeed = 0.0f;

        if (CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD || pPed->GetWeaponLockOnTarget())
        {
            Alpha = AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_ALPHA_DEFAULT];

            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                Beta = pPed->m_fCurrentHeading - HALFPI - fAimAngleBeta;
                Alpha += CMaths::ASin(MAX(-1.0f, MIN(1.0f, pPed->m_pMyVehicle->GetMatrix().GetForward().z)));
            }
            else if (!pPed->GetWeaponLockOnTarget())
            {
                Beta = pPed->m_fCurrentHeading - HALFPI + fAimAngleBeta;

                if (pPed->GetIsStanding())
                {
                    float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
                    Alpha -= CMaths::ASin(MIN(MAX(fGroundNormalFwd, -1.0f), 1.0f));

                    if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_EXTINGUISHER)
                        Alpha += CWeapon::ms_fExtinguisherAimAngle;
                }
            }
        }
    }

    if (CTheScripts::fCameraHeadingStepWhenPlayerIsAttached > 0.0f)
    {
        float fDiff = Beta - CTheScripts::fCameraHeadingWhenPlayerIsAttached;
        if (fDiff < 0.0f)
            fDiff += TWOPI;

        float fDiff2 = TWOPI - fDiff;

        if (fDiff < CTheScripts::fCameraHeadingStepWhenPlayerIsAttached ||
            fDiff2 < CTheScripts::fCameraHeadingStepWhenPlayerIsAttached)
        {
            Beta = CTheScripts::fCameraHeadingWhenPlayerIsAttached;
            CTheScripts::fCameraHeadingStepWhenPlayerIsAttached = 0.0f;
        }
        else
        {
            if (fDiff > fDiff2)
                Beta += CTheScripts::fCameraHeadingStepWhenPlayerIsAttached;
            else
                Beta -= CTheScripts::fCameraHeadingStepWhenPlayerIsAttached;
        }
    }

    vecTargetCoords = ThisCamsTarget;

    float MOVED_Z = vecTargetCoords.z;
    CVector vecCamTargetPosZ;

    pPed->UpdateRpHAnim();

    vecCamTargetPosZ.z =
        (pPed->GetPosition() + CVector(0.0f, 0.0f, 0.5f)).z + AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_HEIGHT];
    if (FOV < CAM_DEFAULT_FOV)
        vecCamTargetPosZ.z += CMaths::Min(1.0f, (CAM_DEFAULT_FOV - FOV) / (CAM_DEFAULT_FOV - AIMWEAPON_RIFLE1_ZOOM)) *
                              AIMWEAPON_ZOOM_EXTRA_OFFSET;

    vecTargetCoords.z = vecCamTargetPosZ.z;

    MOVED_Z = vecTargetCoords.z - MOVED_Z;

    float fSide;
    if (!(pWeaponInfo->m_nFlags & WEAPONINFO_AIMWITHARM) && pPed->GetPlayerData()->m_pClothes->HasVisibleNewHairCut(1))
        fSide = AIMWEAPON_SIDE_OFFSET_HAIRCUT;
    else if (FOV < CAM_DEFAULT_FOV)
        fSide = CMaths::Min(1.0f, (CAM_DEFAULT_FOV - FOV) / (CAM_DEFAULT_FOV - AIMWEAPON_RIFLE2_ZOOM)) *
                    AIMWEAPON_ZOOM_EXTRA_OFFSET +
                AIMWEAPON_SIDE_OFFSET;
    else
        fSide = AIMWEAPON_SIDE_OFFSET;

    static bool TEST_POSITION_AIM_CAM_USING_CAM = true;
    if (TEST_POSITION_AIM_CAM_USING_CAM)
    {
        CVector vecTempRight = CrossProduct(Front, Up);
        float fSideMult2;
        fSideMult2 =
            CMaths::ACos(CMaths::Max(0.0f, CMaths::Min(1.0f, DotProduct(vecTempRight, pPed->GetMatrix().GetRight())))) /
                -HALFPI +
            1.0f;
        vecTargetCoords += (fSide * fSideMult2) * vecTempRight;
    }

    if (pPed->GetWeaponLockOnTarget())
    {
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_LOOK, NULL, 1);

        {
            CPad *pPad = CPad::GetPad(0);
            if (pPad && pPed->IsPlayer())
            {
                if (pPad->ShiftTargetLeftJustDown())
                    ((CPlayerPed *)pPed)->FindNextWeaponLockOnTarget(pPed->GetWeaponLockOnTarget(), true);
                if (pPad->ShiftTargetRightJustDown())
                    ((CPlayerPed *)pPed)->FindNextWeaponLockOnTarget(pPed->GetWeaponLockOnTarget(), false);
            }
        }

        CVector vecTempTarget(0.0f, 0.0f, 0.0f);
        if (pPed->GetWeaponLockOnTarget()->GetIsTypePed() && pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE)
            ((CPed *)pPed->GetWeaponLockOnTarget())->GetBonePosition(vecTempTarget, BONETAG_SPINE1, true);
        else
            vecTempTarget = pPed->GetWeaponLockOnTarget()->GetPosition();

        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
        {
            static float TWEAK_MELEE_TARGETZ = 0.75f;
            vecTempTarget.z += MOVED_Z * TWEAK_MELEE_TARGETZ;
        }

        if (ResetStatics || !pPed->GetPedIntelligence()->GetTaskFighting())
            vecWeaponTargetPos = vecTempTarget;
        else
        {
            float fSmooth = CMaths::Pow(PLAYERFIGHT_LEVEL_SMOOTHING_CONST, CTimer::GetTimeStep());
            vecWeaponTargetPos = fSmooth * vecWeaponTargetPos + (1.0f - fSmooth) * vecTempTarget;
        }

        CVector vecDelta = vecWeaponTargetPos - vecTargetCoords;
        float fTargetBeta = CMaths::ATan2(-vecDelta.x, vecDelta.y) - HALFPI;
        float fTargetAlpha = CMaths::ATan2(vecDelta.z, vecDelta.Magnitude2D());

        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
        {
            fTargetAlpha *= CMaths::Cos(fAimAngleBeta);
        }
        else
        {
            float fDistToCam =
                MIN((vecTargetCoords - Source).Magnitude(), AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_DIST]);
            float fDistToPed = vecDelta.Magnitude();
            float fDistCamToPed = fDistToPed + fDistToCam;

            fAimAngleAlpha *= fDistCamToPed / fDistToPed;
            fAimAngleBeta *= fDistCamToPed / fDistToPed;
        }

        fTargetBeta += fAimAngleBeta;
        fTargetAlpha -= fAimAngleAlpha;

        if (fTargetAlpha < -PI)
            fTargetAlpha += TWOPI;
        else if (fTargetAlpha > PI)
            fTargetAlpha -= TWOPI;

        static float AIMWEAPON_TARGET_SENS = 0.033f;
        float fTargetRate = CTimer::GetTimeStep() * AIMWEAPON_TARGET_SENS;

        float fTargetDiff = fTargetAlpha - Alpha;

        if (CMaths::Abs(fTargetDiff) < fTargetRate)
            Alpha = fTargetAlpha;
        else if (fTargetDiff < 0.0f)
            Alpha -= fTargetRate;
        else
            Alpha += fTargetRate;

        if (fTargetBeta - Beta > PI)
            fTargetBeta -= TWOPI;
        else if (fTargetBeta - Beta < -PI)
            fTargetBeta += TWOPI;

        fTargetDiff = fTargetBeta - Beta;

        if (CMaths::Abs(fTargetDiff) < fTargetRate)
            Beta = fTargetBeta;
        else if (fTargetDiff < 0.0f)
            Beta -= fTargetRate;
        else
            Beta += fTargetRate;

        AlphaSpeed = 0.0f;
        BetaSpeed = 0.0f;
    }
    else if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && !GetCurrentCameraPad()->DisablePlayerControls)
    {
        RwV2d vecMouseMovement = GetCurrentCameraPad()->GetAmountMouseMoved();
        fStickX = -vecMouseMovement.x;
        fStickY = -vecMouseMovement.y;

        if (Mode == MODE_AIMWEAPON_ATTACHED || Mode == MODE_AIMWEAPON_FROMCAR)
        {
            CVector2D vecTouch(0.0f, 0.0f);
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1))
            {
                fStickX = vecTouch.x * CAM_TOUCH_STICK_SCALE;
                fStickY = vecTouch.y * CAM_TOUCH_STICK_SCALE;
            }
        }

        if (MobileSettings::Get(MS_InvertLook))
            fStickY = -fStickY;

#ifdef GTASA_WINDOWS
        // True GTA:SA / SA-MP PC 1:1 mouse sensitivity (0.0025 rad/px at 50% default, equal X/Y)
        float fSensitivityX = MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.0040f + 0.0005f;
        float fSensitivityY = MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.0040f + 0.0005f;
#else
        float fSensitivityX = MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.01f + 0.0005f;
        float fSensitivityY = MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.0075 + 0.0005f;
#endif

        fStickX = fStickX * fSensitivityX * (FOV / CAM_STICK_FOV);
        fStickY = fStickY * fSensitivityY * (FOV / CAM_STICK_FOV);

        Beta += fStickX;
        Alpha += fStickY;

        BetaSpeed = 0.0f;
        AlphaSpeed = 0.0f;
    }
    else
    {
        fStickX = -GetCurrentCameraPad()->AimWeaponLeftRight(pPed, NULL);
        fStickY = GetCurrentCameraPad()->AimWeaponUpDown(pPed, NULL);

        if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
        {
            fStickX *= 0.000625f;
            fStickY *= 0.000625f;

            StickBetaOffset = fStickX * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
            StickAlphaOffset = fStickY * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
        }
        else if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
        {
            float fSensitivityX = MobileSettings::Get(MS_JoypadLookX) / 100.0f * 0.0004f + 0.0004f;
            float fSensitivityY = MobileSettings::Get(MS_JoypadLookY) / 100.0f * 0.0003 + 0.0004f;

            StickBetaOffset = fSensitivityX * fStickX * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
            StickAlphaOffset = fStickY * fSensitivityY * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
        }
        else
        {
            StickBetaOffset = 0.0f;
            StickAlphaOffset = 0.0f;
        }

        static float AIM_WEAPON_STICK_RATE_UP = 0.5f;
        static float AIM_WEAPON_STICK_RATE_DOWN = 0.8f;
        float fRate;
        if (CMaths::Abs(fStickX) < 2.0f && CMaths::Abs(fStickY) < 2.0f)
            fRate = CMaths::Pow(AIM_WEAPON_STICK_RATE_UP, CTimer::GetTimeStep());
        else
            fRate = CMaths::Pow(AIM_WEAPON_STICK_RATE_DOWN, CTimer::GetTimeStep());

        BetaSpeed = StickBetaOffset = fRate * BetaSpeed + (1.0f - fRate) * StickBetaOffset;
        AlphaSpeed = StickAlphaOffset = fRate * AlphaSpeed + (1.0f - fRate) * StickAlphaOffset;

        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver != pPed)
        {
        }
        else if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
        {
            if (fStickX != 0.0f || fStickY != 0.0f)
                ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 0;
            else if (!GetCurrentCameraPad()->GetWeapon(pPed, true))
                ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER += CTimer::GetTimeElapsedInMilliseconds();

            if (ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER > ACQUIRED_FREEAIM_STATIC_LIM_A)
            {
                ACQUIRED_FREEAIM_DIRECTION = false;
                ACQUIRED_FREEAIM_PEDHEADING = pPed->m_fCurrentHeading - HALFPI + fAimAngleBeta;
            }
            else if (ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER > ACQUIRED_FREEAIM_STATIC_LIM_B)
            {
                float fAngleDiff = pPed->m_fCurrentHeading - HALFPI - fAimAngleBeta - Beta;
                if (fAngleDiff > TWOPI)
                    fAngleDiff -= TWOPI;
                else if (fAngleDiff < -TWOPI)
                    fAngleDiff += TWOPI;

                if (fAngleDiff < (PI / 6.0f))
                {
                    ACQUIRED_FREEAIM_DIRECTION = false;
                    ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = ACQUIRED_FREEAIM_STATIC_LIM_A + 1;
                    ACQUIRED_FREEAIM_PEDHEADING = pPed->m_fCurrentHeading - HALFPI + fAimAngleBeta;
                }
                else
                    ACQUIRED_FREEAIM_DIRECTION = true;
            }
            else
            {
                ACQUIRED_FREEAIM_DIRECTION = true;

                if (GetCurrentCameraPad()->GetWeapon(pPed, true))
                    ACQUIRED_FREEAIM_INCAR_IDLE_COUNTER = 0;
            }
        }

        if (!ACQUIRED_FREEAIM_DIRECTION)
        {
            float fTargetBeta = pPed->m_fCurrentHeading - HALFPI;
            if (ACQUIRED_FREEAIM_PEDHEADING < FREEAIM_PEDHEADING_SET_MIN)
                ACQUIRED_FREEAIM_PEDHEADING = fTargetBeta;
            else
                fTargetBeta = ACQUIRED_FREEAIM_PEDHEADING;

            if (!(pWeaponInfo->m_nFlags & WEAPONINFO_AIMWITHARM) && pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE)
            {
                pPed->m_fCurrentHeading = pPed->m_fDesiredHeading = fTargetBeta + HALFPI;
                pPed->SetHeading(pPed->m_fCurrentHeading);
                pPed->UpdateRwMatrix();
            }

            fTargetBeta -= fAimAngleBeta;

            float fTargetRate = AIMWEAPON_FREETARGET_SENS * CTimer::GetTimeStep();
            float fCloseEnoughRange = 0.0f;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
            {
                fTargetRate *= AIMWEAPON_DRIVE_SENS_MULT;
                fCloseEnoughRange = AIMWEAPON_DRIVE_CLOSE_ENOUGH;
            }

            if (fTargetBeta - Beta > PI)
                fTargetBeta -= TWOPI;
            else if (fTargetBeta - Beta < -PI)
                fTargetBeta += TWOPI;

            float fTargetDiff = fTargetBeta - Beta;
            if (fCloseEnoughRange > 0.0f)
            {
                if (fTargetDiff > fCloseEnoughRange)
                    fTargetDiff -= fCloseEnoughRange;
                else if (fTargetDiff < -fCloseEnoughRange)
                    fTargetDiff += fCloseEnoughRange;
                else
                    fTargetDiff = 0.0f;
            }

            if (CMaths::Abs(fTargetDiff) < fTargetRate)
            {
                Beta += fTargetDiff;
                ACQUIRED_FREEAIM_DIRECTION = true;
            }
            else if (fTargetDiff < 0.0f)
                Beta -= fTargetRate;
            else
                Beta += fTargetRate;

            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
            {
                float fTargetAlpha =
                    CMaths::ASin(MAX(-1.0f, MIN(1.0f, pPed->m_pMyVehicle->GetMatrix().GetForward().z)));
                fTargetAlpha += AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_ALPHA_DEFAULT];
                if (fTargetAlpha - Alpha > PI)
                    fTargetAlpha -= TWOPI;
                else if (fTargetAlpha - Alpha < -PI)
                    fTargetAlpha += TWOPI;
                fTargetDiff = fTargetAlpha - Alpha;

                if (fTargetDiff > fCloseEnoughRange)
                    fTargetDiff -= fCloseEnoughRange;
                else if (fTargetDiff < -fCloseEnoughRange)
                    fTargetDiff += fCloseEnoughRange;
                else
                    fTargetDiff = 0.0f;

                if (CMaths::Abs(fTargetDiff) < fTargetRate)
                    Alpha += fTargetDiff;
                else if (fTargetDiff < 0.0f)
                    Alpha -= fTargetRate;
                else
                    Alpha += fTargetRate;
            }
            else
            {
                Alpha += StickAlphaOffset;
            }
        }
        else
        {
            ACQUIRED_FREEAIM_PEDHEADING = FREEAIM_PEDHEADING_NONE;
            Beta += StickBetaOffset;
            Alpha += StickAlphaOffset;
        }
    }

    ClipBeta();

    if (Alpha > AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_ALPHA_MAX])
        Alpha = AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_ALPHA_MAX];
    else if (Alpha < -AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_ALPHA_MIN])
        Alpha = -AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_ALPHA_MIN];

    float fDefaultDistFromPed = AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_DIST];
    if (Alpha > 0.0f)
        fDefaultDistFromPed +=
            AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_DIST_ALPHA] *
            CMaths::Cos(MIN(Alpha * AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_ALPHA_DIST_MULT], HALFPI));
    else
        fDefaultDistFromPed += AIMWEAPON_SETTINGS[nAimType][AIMWEAPON_SETTING_DIST_ALPHA] * CMaths::Cos(Alpha);

    Front =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));
    Source = vecTargetCoords - fDefaultDistFromPed * Front;

    TheCamera.HandleCameraMotionForDuckingDuringAim(pPed, &Source, &vecTargetCoords, false);

    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    TheCamera.SetColVarsAimWeapon(nAimType);

    if (DirectionIsLooking == LOOKING_FORWARD)
    {
        TheCamera.CameraGenericModeSpecialCases(pPed);
        TheCamera.CameraPedAimModeSpecialCases(pPed);
        TheCamera.CameraColDetAndReact(&Source, &vecTargetCoords);
        TheCamera.ImproveNearClip(NULL, pPed, &Source, &vecTargetCoords);
    }

    TheCamera.SetCamDirectlyBehind(false);

    if (FIGHT_AIM_TOWARD_TARGET > 0.0f && pPed->GetWeaponLockOnTarget())
    {
        CVector vecTempTarget = (1.0f - FIGHT_AIM_TOWARD_TARGET * 0.5f) * vecTargetCoords +
                                (FIGHT_AIM_TOWARD_TARGET * 0.5f) * vecWeaponTargetPos;
        Front = vecTempTarget - Source;
        Front.Normalise();
    }

    GetVectorsReadyForRW();

    if ((!(pWeaponInfo->m_nFlags & WEAPONINFO_AIMWITHARM) || pPed->m_nPedFlags.bIsDucking) &&
        pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE && !pPed->m_nPedFlags.bInVehicle)
    {
        float CamDirection = AIM_CAM_DIRECTION_NONE;
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_SPRAYCAN)
            CamDirection = CMaths::ATan2(-Front.x, Front.y) - fAimAngleBeta;
        else if (pPed->GetWeaponLockOnTarget())
        {
            CVector vecDelta = pPed->GetWeaponLockOnTarget()->GetPosition() - pPed->GetPosition();
            CamDirection = CMaths::ATan2(-vecDelta.x, vecDelta.y);
        }
        else if (ACQUIRED_FREEAIM_DIRECTION == true)
            CamDirection = CMaths::ATan2(-Front.x, Front.y) - fAimAngleBeta;

        if (CamDirection > AIM_CAM_DIRECTION_SET_MIN)
        {
            pPed->m_fCurrentHeading = CamDirection + fTweakPedAimDirn;
            pPed->m_fDesiredHeading = CamDirection + fTweakPedAimDirn;
            pPed->SetHeading(CamDirection);
            pPed->UpdateRwMatrix();
        }

        ((CPlayerPed *)TheCamera.pTargetEntity)->GetPlayerData()->m_fLookPitch = TheCamera.Find3rdPersonQuickAimPitch();
    }

    ResetStatics = false;
}

float fTestShiftHeliCamTarget = 0.6f;

float CAR_FOV_START_SPEED = 0.4f;

float CAR_FOV_FADE_MULT = 0.98f;

struct CamFollowPedData
{
    float fTargetOffsetZ;
    float fBaseCamDist;
    float fBaseCamZ;
    float fMinDist;
    float fMinFollowDist;
    float fDiffAlphaRate;
    float fDiffAlphaCap;
    float fDiffAlphaSwing;
    float fDiffBetaRate;
    float fDiffBetaCap;
    float fDiffBetaSwing;
    float fDiffBetaSwingCap;
    float fStickMult;
    float fUpLimit;
    float fDownLimit;
};

// PEDCAM_SET's rows: the DWARF's anonymous enum (camera.cpp:2543)
enum
{
    FOLLOW_PED_OUTSIDE,
    FOLLOW_PED_INSIDE,
    FOLLOW_PED_2PLAYER,
    FOLLOW_PED_NUMSETTTINGS,
};

CamFollowPedData PEDCAM_SET[FOLLOW_PED_NUMSETTTINGS] = {
    {0.6f, 2.0f, 0.15f, 2.0f, 4.0f, 0.8f, 0.1f, 0.5f, 0.8f, 0.1f, 0.1f, 0.02f, 1.0f, DEGTORAD(45.0f), DEGTORAD(85.0f)},
    {0.6f, 2.0f, 0.15f, 2.0f, 3.0f, 0.9f, 0.1f, 1.0f, 0.8f, 0.1f, 0.3f, 0.05f, 1.0f, DEGTORAD(45.0f), DEGTORAD(45.0f)},
    {0.6f, 2.0f, 0.15f, 2.0f, 4.0f, 0.8f, 0.1f, 0.5f, 0.8f, 0.1f, 0.1f, 0.02f, 1.0f, DEGTORAD(45.0f), DEGTORAD(85.0f)},
};

float gLastCamDist;

bool gForceCamBehindPlayer;

void CIdleCam::IdleCamGeneralProcess()
{
    // IsItTimeForIdleCam() always returns false, so what this did with it (lines 2574-2581) was compiled away; the call
    // itself is known from the function order: IsItTimeForIdleCam is emitted right before Init, so this body, the
    // last one before Init's, is the first to mention it
    if (IsItTimeForIdleCam())
        g_InterestingEvents.SetActive(true);
    else
        g_InterestingEvents.SetActive(false);

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_FOLLOWPED)
    {
        g_InterestingEvents.SetActive(false);
        gIdleCam.idleTickerFrames = 0;
    }
}

void CIdleCam::Init()
{
    slerpDuration = 2000.0f;

    timeControlsIdleForIdleToKickIn = 90000.0f;

    timeToConsiderNonVisibleEntityAsOccluded = 3000.0f;
    distTooClose = 4.0f;
    distStartFOVZoom = 15.0f;
    distTooFar = 80.0f;

    degreeShakeIdleCam = 1.0f;

    shakeBuildUpTime = 3000.0f;

    zoomNearest = 15.0f;
    zoomFarthest = CAM_DEFAULT_FOV;
    durationFOVZoom = 1000.0f;
    targetLOSFramestoReject = 14;
    timeBeforeNewZoomIn = 12000.0f;
    timeMinimumToLookAtSomething = 5000.0f;
    increaseMinimumTimeFactorforZoomedIn = 2.0f;
    lastTimePadTouched = 0;
    idleTickerFrames = 0;

    Reset(false);
}

void CIdleCam::Reset(bool bResetControls)
{
    pTarget = NULL;
    positionToSlerpFrom = CVector(0.0f, 0.0f, 0.0f);
    lastIdlePos = CVector(0.0f, 0.0f, 0.0f);
    timeSlerpStarted = -1.0f;
    timeIdleCamStarted = -1.0f;
    timeLastTargetSelected = -1.0f;

    zoomState = ZOOMED_OUT;
    zoomFrom = -1.0f;
    zoomTo = -1.0f;
    timeZoomStarted = -1.0f;

    timeTargetEntityWasLastVisible = -1.0f;
    bForceAZoomOut = false;
    curFOV = CAM_DEFAULT_FOV;

    targetLOSCounter = 0;
    bHasZoomedIn = false;

    timeLastZoomIn = -1.0f;
    slerpTime = 1.0f;

    if (bResetControls)
    {
        GetCurrentCameraPad()->LastTimeTouched = CTimer::GetTimeInMilliseconds();
    }
}

bool CIdleCam::Process()
{
    ProcessIdleCamTicker();

    if (IsItTimeForIdleCam())
    {
        // NOTE: IsItTimeForIdleCam() always returns false, so the original compiled this block away;
        // only its two locals survive in the DWARF (time at line 2662, bIsFirstFrame at 2666). Body unrecoverable,
        // but it calls SetTargetPlayer before Run: the function order has SetTargetPlayer between
        // ProcessIdleCamTicker and Run, so this body is the first to mention it.
        float time = CTimer::GetTimeInMilliseconds();
        bool bIsFirstFrame = timeIdleCamStarted < 0.0f;
        if (bIsFirstFrame)
        {
            timeIdleCamStarted = time;
            SetTargetPlayer();
        }
        Run();
        return true;
    }

    return false;
}

bool CIdleCam::IsTargetValid(CEntity *pTest)
{
    if (pTest)
    {
        CEntity *pPlayer = FindPlayerPed(-1);

        if (pTest == pPlayer)
            return true;

        CVector target;
        GetLookAtPositionOnTarget(pTest, &target);
        CVector delta = pCam->Source - target;
        float dist = delta.Magnitude();

        if (dist < distTooClose)
            return false;

        if (dist > distTooFar)
            return false;

        if (slerpTime >= 1.0f)
        {
            CEntity *pOldIgnore = CWorld::pIgnoreEntity;
            CWorld::pIgnoreEntity = pTest;
            bool bLOSClear =
                CWorld::GetIsLineOfSightClear(pCam->Source, target, true, false, false, true, false, false, true);
            CWorld::pIgnoreEntity = pOldIgnore;

            if (!bLOSClear)
            {
                if (targetLOSCounter++ > targetLOSFramestoReject)
                    return false;
            }
        }

        return true;
    }

    return false;
}

void CIdleCam::ProcessTargetSelection()
{
    CEntity *pPlayer = FindPlayerPed(-1);

    float time = CTimer::GetTimeInMilliseconds();
    float tDelta = time - timeLastTargetSelected;
    if (zoomState != ZOOMED_OUT && targetLOSCounter <= 0)
        tDelta /= increaseMinimumTimeFactorforZoomedIn;

    if (tDelta > timeMinimumToLookAtSomething)
    {
        g_InterestingEvents.InvalidateNonVisibleEvents();
        const TInterestingEvent *pLatestEvent = g_InterestingEvents.GetInterestingEvent();
        if (pLatestEvent == NULL)
        {
            if (pTarget == NULL || !IsTargetValid(pTarget))
            {
                if (pTarget != pPlayer)
                {
                    if (zoomState == ZOOMED_OUT)
                        SetTargetPlayer();
                    else
                        bForceAZoomOut = true;
                }
            }
        }
        else
        {
            CEntity *pEntity = pLatestEvent->m_pEntity;

            if (pTarget == pEntity)
            {
                if (!IsTargetValid(pEntity))
                {
                    g_InterestingEvents.InvalidateEvent(pLatestEvent);
                }
            }
            else
            {
                if (IsTargetValid(pEntity) == true)
                {
                    if (zoomState == ZOOMED_OUT)
                        SetTarget(pEntity);
                    else
                        bForceAZoomOut = true;
                }
            }
        }
    }

    if (pTarget == NULL)
    {
        bForceAZoomOut = true;
        pTarget = pPlayer;
        SetTargetPlayer();
    }

    if (!IsTargetValid(pTarget) && tDelta > timeMinimumToLookAtSomething)
    {
        if (zoomState == ZOOMED_OUT)
            SetTargetPlayer();
        else
            bForceAZoomOut = true;

        if (targetLOSCounter > 0)
            SetTargetPlayer();
    }

    if (targetLOSCounter > targetLOSFramestoReject)
    {
        SetTargetPlayer();
        bForceAZoomOut = true;
    }
}

void CIdleCam::Run()
{
    float time = CTimer::GetTimeInMilliseconds();

    ProcessTargetSelection();

    float shakeDegree = 1.0f;
    float timeRunning = time - timeIdleCamStarted;
    if (timeRunning < shakeBuildUpTime)
        shakeDegree = timeRunning / shakeBuildUpTime;

    float curAngleX, curAngleZ;
    slerpTime = ProcessSlerp(&curAngleX, &curAngleZ);
    ProcessFOVZoom(slerpTime);

    FinaliseIdleCamera(curAngleX, curAngleZ, shakeDegree);
}

void CIdleCam::FinaliseIdleCamera(float curAngleX, float curAngleZ, float shakeDegree)
{
    pCam->Front = CVector(-CMaths::Cos(curAngleZ) * CMaths::Cos(curAngleX),
                          -CMaths::Cos(curAngleX) * CMaths::Sin(curAngleZ), CMaths::Sin(curAngleX));
    pCam->Front.Normalise();

    lastIdlePos = pCam->Source + pCam->Front;

    CHandShaker *pS = &gHandShaker[0];
    pS->Process(degreeShakeIdleCam * shakeDegree);
    float roll = pS->ang.z * degreeShakeIdleCam * shakeDegree;
    CVector temp = Multiply3x3(pCam->Front, pS->resultMat);
    pCam->Front = temp;

    pCam->Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    CVector TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);

    if (pCam->Front.x == 0.0f && pCam->Front.y == 0.0f)
    {
        pCam->Front.x = CAM_FRONT_MIN_XY;
        pCam->Front.y = CAM_FRONT_MIN_XY;
    }

    TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);

    pCam->Up = CVector(0.0f, 0.0f, 1.0f);
    pCam->Front.Normalise();
    if (pCam->Front.x == 0.0f && pCam->Front.y == 0.0f)
    {
        pCam->Front.x = CAM_FRONT_MIN_XY;
        pCam->Front.y = CAM_FRONT_MIN_XY;
    }

    TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);
}

float CIdleCam::ProcessSlerp(float *pAngX, float *pAngZ)
{
    float time = CTimer::GetTimeInMilliseconds();

    CVector targetToLookAtPos;
    GetLookAtPositionOnTarget(pTarget, &targetToLookAtPos);

    if (targetLOSCounter >= targetLOSFramestoReject)
    {
        targetToLookAtPos = lastIdlePos;
    }

    CVector rvFrom = positionToSlerpFrom - pCam->Source;
    CVector rvTo = targetToLookAtPos - pCam->Source;
    float SlerpToRotAngX, SlerpToRotAngZ;
    float SlerpFromRotAngX, SlerpFromRotAngZ;
    VectorToAnglesRotXRotZ(&rvFrom, &SlerpFromRotAngX, &SlerpFromRotAngZ);
    VectorToAnglesRotXRotZ(&rvTo, &SlerpToRotAngX, &SlerpToRotAngZ);

    if (SlerpToRotAngX - SlerpFromRotAngX > PI)
        SlerpToRotAngX -= TWOPI;
    else if (SlerpToRotAngX - SlerpFromRotAngX < -PI)
        SlerpToRotAngX += TWOPI;
    if (SlerpToRotAngZ - SlerpFromRotAngZ > PI)
        SlerpToRotAngZ -= TWOPI;
    else if (SlerpToRotAngZ - SlerpFromRotAngZ < -PI)
        SlerpToRotAngZ += TWOPI;

    float timeDeltaSlerp = time - timeLastTargetSelected;
    float t = timeDeltaSlerp / slerpDuration;

    if (t > 1.0f)
        t = 1.0f;

    *pAngX = SlerpFromRotAngX +
             (0.5f * (CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f)) * (SlerpToRotAngX - SlerpFromRotAngX);
    *pAngZ = SlerpFromRotAngZ +
             (0.5f * (CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f)) * (SlerpToRotAngZ - SlerpFromRotAngZ);

    return t;
}

void CIdleCam::ProcessFOVZoom(float t)
{
    float time = CTimer::GetTimeInMilliseconds();

    bool bInFOVZoomRange = false;

    bool bWeHaveAFemale = false;
    float localZoomNearest = zoomNearest;

    if (pTarget)
    {
        CVector target;
        GetLookAtPositionOnTarget(pTarget, &target);
        CVector delta = pCam->Source - target;
        float dist = delta.Magnitude();

        if (pTarget->GetIsTypePed())
        {
            CPed *pPed = (CPed *)pTarget;
            if (CPedType::IsFemaleType(pPed->GetPedType()))
            {
                bWeHaveAFemale = true;
                localZoomNearest = localZoomNearest * 0.5f;
            }

            if (bWeHaveAFemale && dist < 8.0f)
            {
                bForceAZoomOut = true;
            }
        }

        if (dist > distStartFOVZoom || bWeHaveAFemale)
            bInFOVZoomRange = true;
    }

    if (t >= 1.0f)
    {
        int32 origZoomState = zoomState;
        if (bInFOVZoomRange)
        {
            float tDelta = time - timeLastZoomIn;
            if (tDelta > timeBeforeNewZoomIn)
            {
                bool bLOSClear = true;

                if (pTarget)
                {
                    CEntity *pOldIgnore = CWorld::pIgnoreEntity;
                    CWorld::pIgnoreEntity = pTarget;
                    CVector target;
                    GetLookAtPositionOnTarget(pTarget, &target);
                    bLOSClear = CWorld::GetIsLineOfSightClear(pCam->Source, target, true, false, false, true, false,
                                                              false, true);
                    CWorld::pIgnoreEntity = pOldIgnore;
                }

                if (targetLOSCounter > 10 && zoomState == ZOOMED_IN)
                {
                    zoomState = ZOOMING_OUT;
                }
                else if (zoomState == ZOOMED_OUT && !bHasZoomedIn && bLOSClear)
                {
                    zoomState = ZOOMING_IN;
                    zoomTo = localZoomNearest;

                    if (zoomState != origZoomState)
                    {
                        timeZoomStarted = time;
                        zoomFrom = curFOV;
                    }
                }
            }
        }
        else if (zoomState == ZOOMED_IN)
        {
            zoomState = ZOOMING_OUT;
            zoomTo = zoomFarthest;

            if (zoomState != origZoomState)
            {
                timeZoomStarted = time;
                zoomFrom = curFOV;
            }
        }
    }

    if (zoomState == ZOOMED_IN)
    {
        timeLastZoomIn = time;
    }

    if (bForceAZoomOut && zoomState == ZOOMED_IN)
    {
        timeZoomStarted = time;
        zoomFrom = curFOV;
        zoomState = ZOOMING_OUT;
        zoomTo = zoomFarthest;
    }
    bForceAZoomOut = false;

    switch (zoomState)
    {
    case ZOOMING_IN:
        if (CMaths::Abs(curFOV - localZoomNearest) < 1.0f)
        {
            zoomState = ZOOMED_IN;
            curFOV = localZoomNearest;
            bHasZoomedIn = true;
        }
        else
        {
            float t = (time - timeZoomStarted) / durationFOVZoom;
            curFOV =
                zoomFrom + (0.5f * (CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f)) * (zoomTo - zoomFrom);
        }
        break;
    case ZOOMING_OUT:
        if (CMaths::Abs(curFOV - zoomFarthest) < 1.0f)
        {
            zoomState = ZOOMED_OUT;
            curFOV = zoomFarthest;
        }
        else
        {
            float t = (time - timeZoomStarted) / durationFOVZoom;
            curFOV =
                zoomFrom + (0.5f * (CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f)) * (zoomTo - zoomFrom);
        }
        break;
    case ZOOMED_IN:
        curFOV = localZoomNearest;
        break;
    case ZOOMED_OUT:
        curFOV = zoomFarthest;
        break;
    }

    pCam->FOV = curFOV;
}

void CIdleCam::ProcessIdleCamTicker()
{
    if (lastTimePadTouched == GetCurrentCameraPad()->LastTimeTouched)
    {
        idleTickerFrames += CTimer::GetTimeElapsedInMilliseconds();
    }
    else
    {
        lastTimePadTouched = GetCurrentCameraPad()->LastTimeTouched;
        idleTickerFrames = 0;
    }
}

bool CIdleCam::IsItTimeForIdleCam()
{
    return false;
}

void CIdleCam::GetLookAtPositionOnTarget(CEntity *pTest, CVector *pVec)
{
    *pVec = pTest->GetPosition();

    if (pTest->GetIsTypePed())
    {
        CPed *pPed = (CPed *)pTest;
        if (CPedType::IsFemaleType(pPed->GetPedType()))
        {
            static float femalePartsOffset = 0.1f;
            pVec->z += femalePartsOffset;
        }
        else
            pVec->z += 0.5f;
    }
}

void CIdleCam::SetTargetPlayer()
{
    float time = CTimer::GetTimeInMilliseconds();

    CEntity *pPlayer = FindPlayerPed(-1);

    SetTarget(pPlayer);

    bForceAZoomOut = true;
}

void CIdleCam::SetTarget(CEntity *pEntity)
{
    float time = CTimer::GetTimeInMilliseconds();

    if (pTarget)
    {
        positionToSlerpFrom = lastIdlePos;
    }
    else
    {
        positionToSlerpFrom = pCam->Source + pCam->Front;
    }

    if (pEntity)
    {
        TIDYREF(pTarget, &pTarget);

        pTarget = pEntity;
        REGREF(pTarget, &pTarget);
    }
    else if (pTarget)
    {
        pTarget->CleanUpOldReference(&pTarget);
        pTarget = NULL;
    }

    timeSlerpStarted = time;
    timeLastTargetSelected = time;

    targetLOSCounter = 0;
    bHasZoomedIn = false;
}

void CIdleCam::VectorToAnglesRotXRotZ(CVector *pV, float *pA, float *pB)
{
    *pB = CGeneral::GetATanOfXY(pV->x, pV->y) + PI;
    float gd = CMaths::Sqrt(pV->x * pV->x + pV->y * pV->y);
    *pA = CGeneral::GetATanOfXY(gd, pV->z);
}

CVector LookatOffset(0.0f, 0.0f, 0.326f);

static TweakFloat SWIM_CAM_ALPHA_FORCE = 0.5f;

static TweakFloat SWIM_CAM_ALPHA_EXTRA = -0.2617994f;

static TweakFloat JETPACK_CAM_ALPHA_FORCE = 3.0f;

static TweakFloat JETPACK_CAM_ALPHA_EXTRA = -0.34906587f;

void CCam::Process_FollowPed_SA(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                float SpeedVarDesired, bool bScriptSetAngles)
{
    if (!CamTargetEntity->GetIsTypePed())
        return;

    if (!((CPed *)CamTargetEntity)->IsPlayer())
        return;

    CPed *pPed = (CPed *)CamTargetEntity;
    CPad *pPad = CPad::GetPad(0);
    CPedIntelligence *pIntelligence = pPed->GetPedIntelligence();

    if (pPed->GetPedType() == PEDTYPE_PLAYER2)
        pPad = CPad::GetPad(1);

    CVector vecTargetCoords = ThisCamsTarget;
    bool bIsGettingIntoCar = false;

    int32 nType = FOLLOW_PED_OUTSIDE;
    if (CGame::currArea != AREA_MAIN_MAP)
        nType = FOLLOW_PED_INSIDE;

    float distToPlayer = PEDCAM_SET[nType].fBaseCamDist;

    if (!pPed->GetIsStanding() && TheCamera.m_nPedZoom == ZOOM_THREE)
    {
        bool bIsParachuting = pIntelligence->GetUsingParachute();
        if (bIsParachuting)
        {
            distToPlayer *= 2.0f;
        }
    }

    float fCamDistance = distToPlayer + TheCamera.m_fPedZoomSmoothed;
    float fMinDistance = PEDCAM_SET[nType].fMinDist;
    float fMinFollowDist = PEDCAM_SET[nType].fMinFollowDist;

    float fUpLimit = PEDCAM_SET[nType].fUpLimit;
    float fDownLimit = PEDCAM_SET[nType].fDownLimit;

    if (fCamDistance > gLastCamDist)
        fMinDistance = fCamDistance;

    gLastCamDist = fCamDistance;

    float fCamAlpha = PEDCAM_SET[nType].fBaseCamZ;
    if (TheCamera.m_nPedZoom == ZOOM_ONE)
        fCamAlpha += m_fTargetZoomOneZExtra;
    else if (TheCamera.m_nPedZoom == ZOOM_TWO)
    {
        if (nType != FOLLOW_PED_OUTSIDE)
            fCamAlpha += m_fTargetZoomTwoInteriorZExtra;
        else
            fCamAlpha += m_fTargetZoomTwoZExtra;
    }
    else if (TheCamera.m_nPedZoom == ZOOM_THREE)
        fCamAlpha += m_fTargetZoomThreeZExtra;

    float fForceCamAlphaMult = 0.0f;
    float fForceCamBetaMult = 0.0f;

    if (pIntelligence->GetTaskSwim())
    {
        if (pIntelligence->GetTaskSwim()->m_nSwimState != SWIM_IDLE)
            fForceCamBetaMult = 1.0f;

        if (pIntelligence->GetTaskSwim()->m_nSwimState != SWIM_UNDERWATER)
            fForceCamAlphaMult = SWIM_CAM_ALPHA_FORCE;
    }
    else if (pIntelligence->GetTaskJetPack())
    {
        if (!pPed->GetIsStanding() && !pPad->GetJetpackHover())
        {
            fForceCamAlphaMult = JETPACK_CAM_ALPHA_FORCE;
            fForceCamBetaMult = 0.5f;
        }
    }

    if (!TheCamera.m_uiTransitionState)
    {
        float fDesiredFOV = CAM_DEFAULT_FOV;
        if (ResetStatics)
            FOV = fDesiredFOV;
        else
        {
            float fRate = CTimer::GetTimeStep();
            if (FOV + fRate < fDesiredFOV)
                FOV += fRate;
            else if (FOV - fRate > fDesiredFOV)
                FOV -= fRate;
            else
                FOV = fDesiredFOV;
        }
    }

    vecTargetCoords.z += PEDCAM_SET[nType].fTargetOffsetZ;
    float fFollowDist = MAX(fCamDistance, fMinFollowDist);

    if (ResetStatics || TheCamera.GetCamDirectlyBehind() || TheCamera.m_bCamDirectlyInFront || bScriptSetAngles)
    {
        if (bScriptSetAngles)
        {
            vecPedPosEst = pPed->GetPosition();
            vecPedPosTrend = CVector(0.0f, 0.0f, 0.0f);

            vecTargetCoords = pPed->GetPosition();
            vecTargetCoords.z += PEDCAM_SET[nType].fTargetOffsetZ;
        }

        TheCamera.ResetDuckingSystem(pPed);

        Rotating = false;
        gForceCamBehindPlayer = false;
        m_bCollisionChecksOn = true;
        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Beta = pPed->GetHeading() - HALFPI;
            if (TheCamera.m_bCamDirectlyInFront)
                Beta += PI;
        }

        BetaSpeed = 0.0f;
        AlphaSpeed = 0.0f;
        Distance = CAM_DISTANCE_RESET;

        if (fCamDistance == TheCamera.m_fPedZoomBase)
            fCamDistance = TheCamera.m_fPedZoomSmoothed = TheCamera.m_fPedZoomTotal;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Alpha = 0.0f;
            if (pPed->GetIsStanding())
            {
                float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
                Alpha -= CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));
            }
        }

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha),
                        CMaths::Sin(Alpha));

        m_aTargetHistoryPos[0] = vecTargetCoords - fFollowDist * Front;
        m_nTargetHistoryTime[0] = CTimer::GetTimeInMilliseconds();
        m_aTargetHistoryPos[1] = vecTargetCoords - fCamDistance * Front;
        m_nCurrentHistoryPoints = 0;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
            Alpha = -fCamAlpha;

        if (pIntelligence->GetTaskSwim() && pIntelligence->GetTaskSwim()->m_nSwimState != SWIM_UNDERWATER)
            Alpha += SWIM_CAM_ALPHA_EXTRA;
        else if (pIntelligence->GetTaskJetPack())
            Alpha += JETPACK_CAM_ALPHA_EXTRA;

        CPad::GetPad(0)->ClearMouseHistory();
    }
    else if (pPed->m_pGroundPhysical)
    {
        if ((pPed->m_pGroundPhysical->GetIsTypeVehicle() &&
             ((CVehicle *)pPed->m_pGroundPhysical)->GetVehicleType() == VEHICLE_TYPE_TRAIN) ||
            (pPed->m_pGroundPhysical->m_pAttachToEntity &&
             pPed->m_pGroundPhysical->m_pAttachToEntity->GetIsTypeVehicle() &&
             ((CVehicle *)pPed->m_pGroundPhysical->m_pAttachToEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
        {
            static float AMOUNT_OF_SPEED_TO_ADD = 0.01f;
            float fMagnitude = pPed->m_pGroundPhysical->GetMoveSpeed().Magnitude();
            fMagnitude = CMaths::Max(0.0f, fMagnitude - AMOUNT_OF_SPEED_TO_ADD) /
                         CMaths::Max(AMOUNT_OF_SPEED_TO_ADD, fMagnitude);
            m_aTargetHistoryPos[0] += fMagnitude * pPed->m_pGroundPhysical->GetMoveSpeed() * CTimer::GetTimeStep();
            m_aTargetHistoryPos[1] += fMagnitude * pPed->m_pGroundPhysical->GetMoveSpeed() * CTimer::GetTimeStep();
        }
    }

    Front = vecTargetCoords - m_aTargetHistoryPos[0];
    Front.Normalise();
    float fTempLength = (vecTargetCoords - m_aTargetHistoryPos[1]).Magnitude();
    if (fTempLength < fCamDistance && fCamDistance > PEDCAM_SET[nType].fMinDist)
        fCamDistance = MAX(fMinDistance, fTempLength);

    float fTargetBeta = CMaths::ATan2(-Front.x, Front.y) - HALFPI;
    if (fTargetBeta < -PI)
        fTargetBeta += TWOPI;

    float fHeadingBeta = pPed->GetHeading() - HALFPI;
    if (fHeadingBeta - fTargetBeta > PI)
        fHeadingBeta -= TWOPI;
    else if (fHeadingBeta - fTargetBeta < -PI)
        fHeadingBeta += TWOPI;

    if (pPad->GetForceCameraBehindPlayer())
        gForceCamBehindPlayer = true;
    else if (gForceCamBehindPlayer)
    {
        if (pPed->GetMoveSpeed().MagnitudeSqr() > 0.001f || CMaths::Abs(fHeadingBeta - fTargetBeta) < 0.01f ||
            pPad->AimWeaponLeftRight(pPed, NULL) != 0.0f || pPad->AimWeaponUpDown(pPed, NULL))
            gForceCamBehindPlayer = false;
    }

    static float HEADING_TOWARD_PLAYER_BETA_LIMIT = 2.96705961f;
    float fTargetDiff = 0.0f;
    float fDiffMult = 0.0f;
    float fDiffCap = 0.0f;
    // gForceCamBehindPlayer before fForceCamBetaMult here and below: the line table's || columns (3478:80/105,
    // 3482:28) fit that order; the other one tests the two the other way round
    if (CMaths::Abs(fHeadingBeta - fTargetBeta) < HEADING_TOWARD_PLAYER_BETA_LIMIT || gForceCamBehindPlayer ||
        fForceCamBetaMult != 0.0f)
    {
        fDiffMult = PEDCAM_SET[nType].fDiffBetaSwing * CTimer::GetTimeStep();
        fDiffCap = CTimer::GetTimeStep() * PEDCAM_SET[nType].fDiffBetaSwingCap;
        if (gForceCamBehindPlayer || fForceCamBetaMult != 0.0f)
        {
            static float FORCE_CAM_SPEED_MULT = 0.5f;
            fDiffMult = MIN(fDiffMult * FORCE_CAM_SPEED_MULT, 1.0f);
            static float FORCE_CAM_CAP_MULT = 2.0f;
            fDiffCap *= FORCE_CAM_CAP_MULT;

            if (fForceCamBetaMult != 0.0f)
            {
                fDiffMult = fForceCamBetaMult * fDiffMult;
                fDiffCap = fForceCamBetaMult * fDiffCap;
            }
        }
        else
        {
            if (pPed->m_pGroundPhysical)
                fDiffMult = CMaths::Min(
                    1.0f, fDiffMult * (pPed->GetMoveSpeed() - pPed->m_pGroundPhysical->GetMoveSpeed()).Magnitude());
            else
                fDiffMult = CMaths::Min(1.0f, fDiffMult * pPed->GetMoveSpeed().Magnitude());
        }

        fTargetDiff = CMaths::Max(CMaths::Min((fHeadingBeta - fTargetBeta) * fDiffMult, fDiffCap), -fDiffCap);
    }

    fTargetBeta += fTargetDiff;

    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    float fCamControlBetaSpeed = (fTargetBeta - Beta) / CMaths::Max(1.0f, CTimer::GetTimeStep());

    float fTargetAlpha = CMaths::ASin(MAX(-1.0f, MIN(1.0f, Front.z)));
    static float HEADING_TOWARD_PLAYER_FOR_ALPHA = HALFPI;
    static float HEADING_TOWARD_PLAYER_ALPHA_MAX = 1.22173047f;
    if (CMaths::Abs(fHeadingBeta - fTargetBeta) > HEADING_TOWARD_PLAYER_FOR_ALPHA &&
        pPed->GetMoveSpeed().MagnitudeSqr() > 0.002f)
    {
        float fAlphaLimit = CMaths::Abs(fHeadingBeta - fTargetBeta) - HEADING_TOWARD_PLAYER_FOR_ALPHA;
        fAlphaLimit = CMaths::Min(1.0f, fAlphaLimit * 1.2f / HEADING_TOWARD_PLAYER_FOR_ALPHA);
        fAlphaLimit = HALFPI - fAlphaLimit * HEADING_TOWARD_PLAYER_ALPHA_MAX;
        static float HEADING_TOWARD_PLAYER_ALPHA_RATE = 0.9f;
        float fRate = CMaths::Pow(HEADING_TOWARD_PLAYER_ALPHA_RATE, CTimer::GetTimeStep());

        if (fTargetAlpha > fAlphaLimit)
            fTargetAlpha = fTargetAlpha * fRate + fAlphaLimit * (1.0f - fRate);
        else if (fTargetAlpha < -fAlphaLimit)
            fTargetAlpha = fTargetAlpha * fRate - fAlphaLimit * (1.0f - fRate);
    }

    fTargetDiff = 0.0f;
    if (fForceCamAlphaMult != 0.0f || (gForceCamBehindPlayer && pPed->GetIsStanding()))
    {
        float fGroundAlpha = 0.0f;
        if (pIntelligence->GetTaskJetPack())
            fGroundAlpha = JETPACK_CAM_ALPHA_EXTRA;
        else if (pIntelligence->GetTaskSwim())
            fGroundAlpha = SWIM_CAM_ALPHA_EXTRA;
        else if (!pPed->GetIsStanding())
            fGroundAlpha = 0.0f;
        else
        {
            float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
            fGroundAlpha = -CMaths::ASin(MIN(MAX(fGroundNormalFwd, -1.0f), 1.0f));
        }

        static float FORCE_CAM_ALPHA_SPEED_MULT = 1.0f;
        fDiffMult = MIN(fDiffMult * FORCE_CAM_ALPHA_SPEED_MULT, 1.0f);
        static float FORCE_CAM_ALPHA_CAP_MULT = 4.0f;
        fDiffCap = fDiffCap * FORCE_CAM_ALPHA_CAP_MULT;

        if (fForceCamAlphaMult != 0.0f)
        {
            fDiffMult = fForceCamAlphaMult * fDiffMult;
            fDiffCap = fForceCamAlphaMult * fDiffCap;
        }

        fTargetDiff = CMaths::Max(CMaths::Min(fDiffMult * (fGroundAlpha - fTargetAlpha), fDiffCap), -fDiffCap);
    }

    fTargetAlpha += fTargetDiff;
    fTargetAlpha -= fCamAlpha;

    if (fTargetAlpha > fUpLimit)
        fTargetAlpha = fUpLimit;
    else if (fTargetAlpha < -fDownLimit)
        fTargetAlpha = -fDownLimit;

    fDiffMult = CMaths::Pow(PEDCAM_SET[nType].fDiffAlphaRate, CTimer::GetTimeStep());
    fDiffCap = CTimer::GetTimeStep() * PEDCAM_SET[nType].fDiffAlphaCap;

    fTargetDiff = CMaths::Max(CMaths::Min((1.0f - fDiffMult) * (fTargetAlpha - Alpha), fDiffCap), -fDiffCap);

    bool bTouchInputX = false;
    bool bTouchInputY = false;

    float StickBetaOffset = pPad->AimWeaponLeftRight(pPed, &bTouchInputX) * -2.6f;
    float StickAlphaOffset = pPad->AimWeaponUpDown(pPed, &bTouchInputY) * 1.95f;

    if (pIntelligence->GetTaskUseGun() && pIntelligence->GetTaskUseGun()->GetIsFiring() &&
        pIntelligence->GetTaskUseGun()->GetWeaponInfo() &&
        !pIntelligence->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        if (CMaths::Abs(pPad->GetPedWalkLeftRight()) > CMaths::Abs(StickBetaOffset))
            StickBetaOffset = -pPad->GetPedWalkLeftRight();
    }

    // both offsets tested as bools, alpha first: each load and compare carries its variable's column (3606:7, 3606:27)
    if ((StickAlphaOffset || StickBetaOffset) && !pPad->GetPedWalkLeftRight() && !pPad->GetPedWalkUpDown())
    {
        CPed *pPlayerPed = FindPlayerPed(0);
        CVector playerForward = pPlayerPed->GetMatrix().GetForward();
        CVector cameraForward = TheCamera.GetForward();

        if (DotProduct(playerForward, cameraForward) > 0.3f)
        {
            CVector lookAtPos = pPlayerPed->GetPosition() + 5.0f * cameraForward;
            g_ikChainMan.LookAt("FollowPedSA", pPlayerPed, NULL, 1500, -1, &lookAtPos, false, IK_LOOK_AT_SPEED,
                                IK_LOOK_AT_BLEND_TIME, IK_LOOK_AT_PRIORITY, false);
        }
    }

    // the right-hand sides start with the sensitivity (its load at 3619:21, the two multiplies at :42 and :65)
    StickBetaOffset = AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * CMaths::Abs(StickBetaOffset) * StickBetaOffset *
                      (FOV / CAM_STICK_FOV * 0.0714285746f);
    StickAlphaOffset = AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * CMaths::Abs(StickAlphaOffset) * StickAlphaOffset *
                       (FOV / CAM_STICK_FOV * 0.042857144f);

    if (pIntelligence->GetTaskClimb())
    {
        pIntelligence->GetTaskClimb()->GetCameraStickModifier(pPed, Alpha, Beta, StickAlphaOffset, StickBetaOffset);
    }
    else if (pIntelligence->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
    {
        ((CTaskComplexEnterCar *)pIntelligence->GetTaskActive())
            ->GetCameraStickModifier(pPed, fCamDistance, Alpha, Beta, StickAlphaOffset, StickBetaOffset);
    }

    fDiffMult = CMaths::Pow(PEDCAM_SET[nType].fDiffBetaRate, CTimer::GetTimeStep());
    fDiffCap = PEDCAM_SET[nType].fDiffBetaCap;

    fCamControlBetaSpeed += StickBetaOffset;

    if (fCamControlBetaSpeed > fDiffCap)
        fCamControlBetaSpeed = fDiffCap;
    else if (fCamControlBetaSpeed < -fDiffCap)
        fCamControlBetaSpeed = -fDiffCap;

    BetaSpeed = (1.0f - fDiffMult) * fCamControlBetaSpeed + fDiffMult * BetaSpeed;

    if (CMaths::Abs(BetaSpeed) < CAM_ANGLE_SPEED_MIN)
        BetaSpeed = 0.0f;

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && !pPad->DisablePlayerControls)
    {
        float fStickX = pPad->GetAmountMouseMoved().x;
#ifdef GTASA_WINDOWS
        // True SA-MP PC raw mouse look: zero exponential smoothing lag, 0.0025 rad/px at 50%
        float fSensitivityX = MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.0040f + 0.0005f;
        StickBetaOffset = -FOV / CAM_STICK_FOV * (fStickX * fSensitivityX);
        Beta += StickBetaOffset;
        BetaSpeed = 0.0f;
#else
        float fSensitivityX = MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.02f + 0.0005f;

        StickBetaOffset = -FOV / CAM_STICK_FOV * (fStickX * fSensitivityX);

        static float fPedTargetBeta = Beta;

        if (ResetKeyboardStatics)
        {
            fPedTargetBeta = Beta;
        }

        fPedTargetBeta += StickBetaOffset;

        if (fPedTargetBeta > PI)
            fPedTargetBeta -= TWOPI;
        else if (fPedTargetBeta < -PI)
            fPedTargetBeta += TWOPI;

        float fDiff = fPedTargetBeta - Beta;

        if (fDiff > PI)
            fDiff -= TWOPI;

        if (fDiff < -PI)
            fDiff += TWOPI;

        Beta += fDiff * MIN(CTimer::GetTimeElapsedInSeconds() * 12.5f, 1.0f);
        BetaSpeed = 0.0f;
#endif
    }
    else if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        float fStickX = pPad->AimWeaponLeftRight(pPed, &bTouchInputX);
        float fStickY = pPad->AimWeaponUpDown(pPed, &bTouchInputY);

        float fSensitivityX = 0.00025f + MobileSettings::Get(MS_JoypadLookX) / 100.0f * 0.0008f;
        float fSensitivityY = 0.00025f + MobileSettings::Get(MS_JoypadLookY) / 100.0f * 0.0006f;

        StickBetaOffset = fSensitivityX * fStickX * (FOV / CAM_STICK_FOV) * -CTimer::GetTimeStep();
        StickAlphaOffset = fSensitivityY * fStickY * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();

        if (StickBetaOffset != 0.0f)
        {
            Beta += StickBetaOffset;
            BetaSpeed = 0.0f;
        }
        else
            Beta += BetaSpeed * (bTouchInputX ? 1.0f : CTimer::GetTimeStep());
    }
    else if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
    {
        Beta += BetaSpeed * (bTouchInputX ? 1.0f : CTimer::GetTimeStep());
    }

    ClipBeta();

    AlphaSpeed = fDiffMult * StickAlphaOffset + (1.0f - fDiffMult) * AlphaSpeed;

    if (AlphaSpeed > fDiffCap)
        AlphaSpeed = fDiffCap;
    else if (AlphaSpeed < -fDiffCap)
        AlphaSpeed = -fDiffCap;

    if (CMaths::Abs(AlphaSpeed) < CAM_ANGLE_SPEED_MIN)
        AlphaSpeed = 0.0f;

    fTargetAlpha += AlphaSpeed * (bTouchInputY ? 1.0f : CTimer::GetTimeStep());

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && !pPad->DisablePlayerControls)
    {
        float fStickY = pPad->GetAmountMouseMoved().y;
#ifdef GTASA_WINDOWS
        float fSensitivityY = MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.0040f + 0.0005f;
#else
        float fSensitivityY = MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.0175f + 0.0005f;
#endif

        StickAlphaOffset = -(FOV / CAM_STICK_FOV * (fStickY * fSensitivityY));

        if (MobileSettings::Get(MS_InvertLook))
            StickAlphaOffset = -StickAlphaOffset;

        if ((TheCamera.GetFading() && TheCamera.GetFadingDirection() == FADING_IN && CDraw::FadeValue > 45) ||
            CDraw::FadeValue > 200)
        {
            float fDefaultAlphaOrient = -fCamAlpha;

            if (Alpha < fDefaultAlphaOrient - 0.05f)
                StickAlphaOffset = 0.05f;
            else if (Alpha < fDefaultAlphaOrient)
                StickAlphaOffset = fDefaultAlphaOrient - Alpha;
            else if (Alpha > fDefaultAlphaOrient + 0.05f)
                StickAlphaOffset = -0.05f;
            else if (Alpha > fDefaultAlphaOrient)
                StickAlphaOffset = fDefaultAlphaOrient - Alpha;
            else
                StickAlphaOffset = 0.0f;
        }

#ifdef GTASA_WINDOWS
        // True SA-MP PC raw mouse pitch: zero smoothing lag
        Alpha += StickAlphaOffset;
        AlphaSpeed = 0.0f;
        ResetKeyboardStatics = false;
#else
        static float fPedTargetAlpha = Alpha;

        if (ResetKeyboardStatics)
        {
            fPedTargetAlpha = Alpha;
            ResetKeyboardStatics = false;
        }

        fPedTargetAlpha += StickAlphaOffset;

        if (fPedTargetAlpha > PI)
            fPedTargetAlpha -= TWOPI;
        else if (fPedTargetAlpha < -PI)
            fPedTargetAlpha += TWOPI;

        float fDiff = fPedTargetAlpha - Alpha;

        if (fDiff > PI)
            fDiff -= TWOPI;

        if (fDiff < -PI)
            fDiff += TWOPI;

        Alpha += fDiff * MIN(CTimer::GetTimeElapsedInSeconds() * 12.5f, 1.0f);
        AlphaSpeed = 0.0f;
#endif
    }
    else
    {
        Alpha += fTargetDiff;
    }

    if (Alpha > fUpLimit)
    {
        Alpha = fUpLimit;
        AlphaSpeed = 0.0f;
    }
    else if (Alpha < -fDownLimit)
    {
        Alpha = -fDownLimit;
        AlphaSpeed = 0.0f;
    }

    static float gOldAlpha = -9999.0f;
    static float gOldBeta = -9999.0f;
    static float gAlphaTol = 0.0001f;
    static float gBetaTol = 0.0001f;

    float dA = gOldAlpha - Alpha;
    if (CMaths::Abs(dA) < gAlphaTol)
        Alpha = gOldAlpha;
    gOldAlpha = Alpha;

    float dB = gOldBeta - Beta;
    if (CMaths::Abs(dB) < gBetaTol)
        Beta = gOldBeta;
    gOldBeta = Beta;

    Front =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Cos(Alpha) * CMaths::Sin(Beta), CMaths::Sin(Alpha));

    GetVectorsReadyForRW();

    TheCamera.SetCamDirectlyBehind(false);

    Source = vecTargetCoords - Front * fCamDistance;

    VecTrunc(&Source, 4);

    fTargetAlpha += fCamAlpha;
    m_aTargetHistoryPos[0] = vecTargetCoords - fFollowDist * CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha),
                                                                     -CMaths::Cos(fTargetAlpha) * CMaths::Sin(Beta),
                                                                     CMaths::Sin(fTargetAlpha));
    m_aTargetHistoryPos[1] = vecTargetCoords - fCamDistance * CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha),
                                                                      -CMaths::Cos(fTargetAlpha) * CMaths::Sin(Beta),
                                                                      CMaths::Sin(fTargetAlpha));

    if (pPad->GetForceCameraBehindPlayer() && pPad->AimWeaponLeftRight(NULL, NULL) != 0.0f)
    {
        float fHeadingDiff = Beta - (pPed->GetCurrentHeading() - HALFPI);

        if (fHeadingDiff > PI)
            fHeadingDiff -= TWOPI;
        else if (fHeadingDiff < -PI)
            fHeadingDiff += TWOPI;

        if (CMaths::Abs(fHeadingDiff) < CTimer::GetTimeStep() * 0.1f)
            pPed->SetDesiredHeading(Beta + HALFPI);
    }

    TheCamera.HandleCameraMotionForDucking(pPed, &Source, &vecTargetCoords, false);

    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    VecTrunc(&Source, 4);

    TheCamera.SetColVarsPed(nType, TheCamera.m_nPedZoom);

    if (DirectionIsLooking == LOOKING_FORWARD)
    {
        TheCamera.CameraGenericModeSpecialCases(pPed);
        TheCamera.CameraPedModeSpecialCases(pPed);
        TheCamera.CameraColDetAndReact(&Source, &vecTargetCoords);
        TheCamera.ImproveNearClip(NULL, pPed, &Source, &vecTargetCoords);
        VecTrunc(&Source, 4);
    }

    TheCamera.SetCamDirectlyBehind(false);

    VecTrunc(&Source, 4);

    GetVectorsReadyForRW();

    bool bProcessedIdleCam = false;
    // the nType test comes first (WhoIsInControlOfTheCamera at 3902:47, after a 28-character first operand whose
    // spelling is unknown: `!nType` is equivalent)
    if (!nType && TheCamera.WhoIsInControlOfTheCamera != SCRIPT_CAM_CONTROL && pPed->GetIsStanding() &&
        !CGameLogic::IsCoopGameGoingOn() && !TheCamera.m_bFOVScript && !TheCamera.m_bVectorMoveScript &&
        !TheCamera.m_bVectorTrackScript)
    {
        float v = pPed->GetMoveSpeed().MagnitudeSqr();
        if (v <= 0.0001f)
            bProcessedIdleCam = gIdleCam.Process();
        else
            gIdleCam.idleTickerFrames = 0;
    }
    else
        gIdleCam.idleTickerFrames = 0;

    ResetStatics = false;
}

void CCamera::InitCameraVehicleTweaks()
{
    m_VehicleTweakLenMod = 1.0f;
    m_VehicleTweakTargetZMod = 1.0f;
    m_VehicleTweakPitchMod = 0.0f;
    m_VehicleTweakLastModelId = -1;

    if (!m_bInitedVehicleCamTweaks)
    {
        for (int32 i = 0; i < 5; i++)
            m_VehicleTweaks[i].Set(-1, 1.0f, 1.0f, 0.0f);

        m_VehicleTweaks[0].Set(MODEL_RCGOBLIN, 1.0f, 1.0f, 0.178997f);

        m_bInitedVehicleCamTweaks = true;
    }
}

void CCamera::ApplyVehicleCameraTweaks(CVehicle *pVehicle)
{
    if (pVehicle->GetModelIndex() != m_VehicleTweakLastModelId)
    {
        InitCameraVehicleTweaks();

        CVehicleCamTweak *pTweak = m_VehicleTweaks;
        for (int32 i = 0; i < 5; i++, pTweak++)
        {
            if (pTweak->m_ModelId < 0)
                continue;

            if (pTweak->m_ModelId == pVehicle->GetModelIndex())
            {
                m_VehicleTweakLenMod = pTweak->m_LenMod;
                m_VehicleTweakLastModelId = pTweak->m_ModelId;
                m_VehicleTweakTargetZMod = pTweak->m_TargetZMod;
                m_VehicleTweakPitchMod = pTweak->m_PitchMod;
                return;
            }
        }
    }
}

// CARCAM_SET's rows: the DWARF's anonymous enum (camera.cpp:4078)
enum
{
    FOLLOW_CAR_INCAR,
    FOLLOW_CAR_ONBIKE,
    FOLLOW_CAR_INHELI,
    FOLLOW_CAR_INPLANE,
    FOLLOW_CAR_INBOAT,
    FOLLOW_CAR_RCCAR,
    FOLLOW_CAR_RCHELI,
};

CamFollowPedData CARCAM_SET[7] = {
    {1.3f, 1.0f, 0.4f, 10.0f, 15.0f, 0.5f, 1.0f, 1.0f, 0.85f, 0.2f, 0.075f, 0.05f, 0.8f, 0.7853982f, 1.553343f},
    {1.1f, 1.0f, 0.1f, 10.0f, 11.0f, 0.5f, 1.0f, 1.0f, 0.85f, 0.2f, 0.075f, 0.05f, 0.75f, 0.7853982f, 1.553343f},
    {1.1f, 1.0f, 0.2f, 10.0f, 15.0f, 0.05f, 0.05f, 0.0f, 0.9f, 0.05f, 0.01f, 0.05f, 1.0f, 0.17453294f, 1.2217306f},
    {1.1f, 3.5f, 0.2f, 10.0f, 25.0f, 0.5f, 1.0f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 1.553343f, 1.553343f},
    {1.3f, 1.0f, 0.4f, 10.0f, 15.0f, 0.5f, 1.0f, 0.0f, 0.9f, 0.05f, 0.005f, 0.05f, 1.0f, 0.34906587f, 1.2217306f},
    {1.1f, 1.0f, 0.2f, 10.0f, 5.0f, 0.5f, 1.0f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 0.7853982f, 1.553343f},
    {1.1f, 1.0f, 0.2f, 10.0f, 5.0f, 0.5f, 1.0f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 0.34906587f, 1.2217306f},
};

extern bool gTopSphereCastTest;

void CCam::Process_FollowCar_SA(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                float SpeedVarDesired, bool bScriptSetAngles)
{
    if (CamTargetEntity == NULL || !CamTargetEntity->GetIsTypeVehicle())
        return;

    CVehicle *pVehicle = (CVehicle *)CamTargetEntity;
    CVector vecTargetCoords = ThisCamsTarget;
    CPad *pPad = CPad::GetPad(0);

    if (MobileSettings::Get(MS_CamHeight))
        CARCAM_SET[FOLLOW_CAR_INCAR].fTargetOffsetZ =
            pVehicle->CanUseCameraHeightSetting() ? CAR_CAM_TARGET_HEIGHT_RAISED : CAR_CAM_TARGET_HEIGHT;
    else
        CARCAM_SET[FOLLOW_CAR_INCAR].fTargetOffsetZ = CAR_CAM_TARGET_HEIGHT;

    if (pVehicle->pDriver && pVehicle->pDriver->GetPedType() == PEDTYPE_PLAYER2)
        pPad = CPad::GetPad(1);

    int32 nType = FOLLOW_CAR_INCAR;

    TheCamera.ApplyVehicleCameraTweaks(pVehicle);

    if (pVehicle->GetModelIndex() == MODEL_RCBANDIT || pVehicle->GetModelIndex() == MODEL_RCBARON ||
        pVehicle->GetModelIndex() == MODEL_RCCAM || pVehicle->GetModelIndex() == MODEL_RCTIGER)
        nType = FOLLOW_CAR_RCCAR;
    else if (pVehicle->GetModelIndex() == MODEL_RCRAIDER || pVehicle->GetModelIndex() == MODEL_RCGOBLIN)
        nType = FOLLOW_CAR_RCHELI;
    else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        nType = FOLLOW_CAR_ONBIKE;
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        nType = FOLLOW_CAR_INHELI;
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        if (pVehicle->GetModelIndex() == MODEL_VORTEX)
            nType = FOLLOW_CAR_INCAR;
        else
            nType = FOLLOW_CAR_INPLANE;
    }
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT)
        nType = FOLLOW_CAR_INBOAT;

    float fCamDistance = TheCamera.m_fCarZoomSmoothed + CARCAM_SET[nType].fBaseCamDist;

    int PositionInArray = 0;
    TheCamera.GetArrPosForVehicleType(pVehicle->GetVehicleAppearance(), PositionInArray);
    float fCamAlpha = 0.0f;
    if (pVehicle->GetStatus() == STATUS_PLAYER_REMOTE)
        fCamAlpha += ZmTwoAlphaOffset[PositionInArray];
    else
    {
        switch (TheCamera.m_nCarZoom)
        {
        case ZOOM_ONE:
            fCamAlpha += ZmOneAlphaOffset[PositionInArray];
            break;
        case ZOOM_TWO:
            fCamAlpha += ZmTwoAlphaOffset[PositionInArray];
            break;
        case ZOOM_THREE:
            fCamAlpha += ZmThreeAlphaOffset[PositionInArray];
            break;
        }
    }

    float CarHeight = pVehicle->GetColModel().GetBoundBoxMax().z;
    float CarLength = 2.0f * CMaths::Abs(pVehicle->GetColModel().GetBoundBoxMin().y);

    static float sBlendExtraPos = 0.0f;
    static float BLEND_EXTRA_POS_RATE = 0.02f;
    if (pVehicle->m_pVehicleBeingTowed)
    {
        if (sBlendExtraPos < 1.0f)
            sBlendExtraPos = CMaths::Min(1.0f, sBlendExtraPos + BLEND_EXTRA_POS_RATE * CTimer::GetTimeStep());

        static float TRAILER_CAMDIST_MULT = 0.5f;
        CarLength += sBlendExtraPos * TRAILER_CAMDIST_MULT *
                     (pVehicle->m_pVehicleBeingTowed->GetColModel().GetBoundBoxMax() -
                      pVehicle->m_pVehicleBeingTowed->GetColModel().GetBoundBoxMin())
                         .Magnitude();
        CarHeight +=
            sBlendExtraPos *
            (CMaths::Max(CarHeight, pVehicle->m_pVehicleBeingTowed->GetColModel().GetBoundBoxMax().z) - CarHeight);

        vecTargetCoords = (1.0f - sBlendExtraPos * TRAILER_CAMDIST_MULT) * vecTargetCoords +
                          (sBlendExtraPos * TRAILER_CAMDIST_MULT) * pVehicle->m_pVehicleBeingTowed->GetPosition();
    }
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE || pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
    {
        if (pVehicle->pPassengers[0])
        {
            if (sBlendExtraPos < 1.0f)
                sBlendExtraPos = CMaths::Min(1.0f, sBlendExtraPos + BLEND_EXTRA_POS_RATE * CTimer::GetTimeStep());
        }
        else if (sBlendExtraPos > 0.0f)
            sBlendExtraPos = CMaths::Max(0.0f, sBlendExtraPos - BLEND_EXTRA_POS_RATE * CTimer::GetTimeStep());

        static float BIKE_WITH_PASSENGER_HEIGHT_ADD = 0.4f;
        CarHeight += sBlendExtraPos * BIKE_WITH_PASSENGER_HEIGHT_ADD;
    }
    else
    {
        sBlendExtraPos = 0.0f;
    }

    CarLength *= TheCamera.m_VehicleTweakLenMod;

    fCamDistance += CarLength;
    float fMinDistance = CARCAM_SET[nType].fMinDist * CarLength;

    if (pVehicle->GetVehicleAppearance() == APR_HELI && pVehicle->GetStatus() != STATUS_PLAYER_REMOTE)
        vecTargetCoords += pVehicle->GetMatrix().GetUp() * fTestShiftHeliCamTarget * CarHeight;
    else
    {
        float fTargetZMod = CarHeight * CARCAM_SET[nType].fTargetOffsetZ - CARCAM_SET[nType].fBaseCamZ;

        if (fTargetZMod > 0.0f)
        {
            vecTargetCoords.z += fTargetZMod;
            fCamDistance += fTargetZMod;
            static float TEST_CAM_ALPHA_RAISE_MULT = 0.3f;
            fCamAlpha += fTargetZMod * TEST_CAM_ALPHA_RAISE_MULT / fCamDistance;
        }
    }

    vecTargetCoords.z *= TheCamera.m_VehicleTweakTargetZMod;
    fCamAlpha += TheCamera.m_VehicleTweakPitchMod;

    float fTempMinFollowDist = CARCAM_SET[nType].fMinFollowDist;
    if (TheCamera.m_nCarZoom == ZOOM_ONE && (nType == FOLLOW_CAR_INCAR || nType == FOLLOW_CAR_ONBIKE))
        fTempMinFollowDist *= CAR_CAM_ZOOM_ONE_FOLLOW_MULT;
    float fFollowDist = MAX(fCamDistance, fTempMinFollowDist);

    CA_MAX_DISTANCE = fCamDistance;
    CA_MIN_DISTANCE = CAR_CAM_MIN_DISTANCE;

    if (ResetStatics)
    {
        FOV = CAM_DEFAULT_FOV;
    }
    else
    {
        if ((pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR || pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE) &&
            DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) > CAR_FOV_START_SPEED)
            FOV += (DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) - CAR_FOV_START_SPEED) *
                   CTimer::GetTimeStep();

        if (FOV > CAM_DEFAULT_FOV)
            FOV = CAM_DEFAULT_FOV + (FOV - CAM_DEFAULT_FOV) * CMaths::Pow(CAR_FOV_FADE_MULT, CTimer::GetTimeStep());

        if (FOV > CAR_CAM_MAX_FOV)
            FOV = CAR_CAM_MAX_FOV;
        else if (FOV < CAM_DEFAULT_FOV)
            FOV = CAM_DEFAULT_FOV;
    }

    if (ResetStatics || TheCamera.GetCamDirectlyBehind() || TheCamera.m_bCamDirectlyInFront)
    {
        ResetStatics = false;
        Rotating = false;
        m_bCollisionChecksOn = true;
        TheCamera.m_bResetOldMatrix = true;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Alpha = 0.0f;
            Beta = pVehicle->GetHeading() - HALFPI;
            if (TheCamera.m_bCamDirectlyInFront)
                Beta += PI;
        }

        BetaSpeed = 0.0f;
        AlphaSpeed = 0.0f;
        Distance = CAM_DISTANCE_RESET;

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha),
                        CMaths::Sin(Alpha));

        m_aTargetHistoryPos[0] = vecTargetCoords - fFollowDist * Front;
        m_nTargetHistoryTime[0] = CTimer::GetTimeInMilliseconds();
        m_aTargetHistoryPos[1] = vecTargetCoords - fCamDistance * Front;
        m_nCurrentHistoryPoints = 0;

        if (!TheCamera.m_bJustCameOutOfGarage && !bScriptSetAngles)
        {
            Alpha = -fCamAlpha;
        }
    }

    Front = vecTargetCoords - m_aTargetHistoryPos[0];
    Front.Normalise();

    float fTempLength = (vecTargetCoords - m_aTargetHistoryPos[1]).Magnitude();
    float fTargetDiff = 0.0f;
    float fDiffMult = 0.0f;
    float fDiffCap = 0.0f;

    float fTargetBeta = CMaths::ATan2(-Front.x, Front.y) - HALFPI;
    if (fTargetBeta < -PI)
        fTargetBeta += TWOPI;

    float fHeadingBeta = 0.0f;
    if (pVehicle->GetMoveSpeed().Magnitude2D() > CAR_CAM_HEADING_MIN_SPEED)
        fHeadingBeta = CMaths::ATan2(-pVehicle->GetMoveSpeed().x, pVehicle->GetMoveSpeed().y) - HALFPI;
    else
        fHeadingBeta = fTargetBeta;

    if (fHeadingBeta > fTargetBeta + PI)
        fHeadingBeta -= TWOPI;
    else if (fHeadingBeta < fTargetBeta - PI)
        fHeadingBeta += TWOPI;

    {
        fDiffMult = CARCAM_SET[nType].fDiffBetaSwing * CTimer::GetTimeStep();
        fDiffCap = CARCAM_SET[nType].fDiffBetaSwingCap * CTimer::GetTimeStep();

        float fAltSpeed = DotProduct(Front, pVehicle->GetMoveSpeed());
        fAltSpeed = (pVehicle->GetMoveSpeed() - fAltSpeed * Front).Magnitude();
        // the PC 1.0 build has MIN here (#2445); Android's DWARF has the inlined CMaths::Min
        fDiffMult = CMaths::Min(1.0f, fDiffMult * fAltSpeed);
    }

    fTargetDiff = CMaths::Max(CMaths::Min(fDiffMult * (fHeadingBeta - fTargetBeta), fDiffCap), -fDiffCap);

    fTargetBeta += fTargetDiff;

    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    float fCamControlBetaSpeed = (fTargetBeta - Beta) / CMaths::Max(1.0f, CTimer::GetTimeStep());

    float fTargetAlpha = CMaths::ASin(MAX(-1.0f, MIN(1.0f, Front.z)));

    if (fTempLength < fCamDistance && fCamDistance > fMinDistance)
        fCamDistance = CMaths::Max(fMinDistance, fTempLength);

    float fAlphaUpLimit = CARCAM_SET[nType].fUpLimit;

    if (pVehicle->GetMoveSpeed().MagnitudeSqr() < CAR_CAM_SLOW_SPEED * CAR_CAM_SLOW_SPEED &&
        (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE || ((CBike *)pVehicle)->nNoOfContactWheels >= 4) &&
        pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
        (pVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE || ((CAutomobile *)pVehicle)->nNoOfContactWheels != 0))
    {
        CVector vecTempRight = CrossProduct(pVehicle->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTempRight.Normalise();
        CVector vecTempUp = CrossProduct(vecTempRight, pVehicle->GetMatrix().GetForward());
        vecTempUp.Normalise();

        if (DotProduct(Front, vecTempUp) > 0.0f)
        {
            CColModel &vehCol = pVehicle->GetColModel();
            float fVehicleHeight = pVehicle->GetHeightAboveRoad();
            fVehicleHeight += vecTargetCoords.z - pVehicle->GetPosition().z;
            float fCornerAngle = CMaths::ATan2(vehCol.GetBoundBoxMax().x, -vehCol.GetBoundBoxMin().y);

            float fBetaDiff = CMaths::ASin(fabsf(CMaths::Sin(Beta - (pVehicle->GetHeading() - HALFPI))));

            static float STICK_DOWN_LENGTH_ADD = 1.5f;
            static float STICK_DOWN_WIDTH_ADD = 1.2f;
            static float STICK_DOWN_DIST_LIMIT_MULT = 1.2f;

            float fVehicleDist;
            if (fBetaDiff > fCornerAngle)
                fVehicleDist = (vehCol.GetBoundBoxMax().x + STICK_DOWN_WIDTH_ADD) /
                               CMaths::Cos(CMaths::Max(0.0f, HALFPI - fBetaDiff));
            else
                fVehicleDist = (STICK_DOWN_LENGTH_ADD - vehCol.GetBoundBoxMin().y) / CMaths::Cos(fBetaDiff);

            fVehicleDist *= STICK_DOWN_DIST_LIMIT_MULT;
            float fAngleLimit = CMaths::ATan2(fVehicleHeight, fVehicleDist);

            fAngleLimit +=
                CMaths::Cos(Beta - (pVehicle->GetHeading() - HALFPI)) *
                CMaths::ATan2(pVehicle->GetMatrix().GetForward().z, pVehicle->GetMatrix().GetForward().Magnitude2D());

            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                ((CAutomobile *)pVehicle)->nNoOfContactWheels >= 2 &&
                CMaths::Abs(DotProduct(pVehicle->GetMatrix().GetForward(), pVehicle->GetTurnSpeed())) < 0.05f)
                fAngleLimit +=
                    CMaths::Cos(Beta - (pVehicle->GetHeading() - HALFPI) + HALFPI) *
                    CMaths::ATan2(pVehicle->GetMatrix().GetRight().z, pVehicle->GetMatrix().GetRight().Magnitude2D());

            fAlphaUpLimit = fAngleLimit;
        }
    }

    fTargetAlpha -= fCamAlpha;

    if (fTargetAlpha > fAlphaUpLimit)
        fTargetAlpha = fAlphaUpLimit;
    else if (fTargetAlpha < -CARCAM_SET[nType].fDownLimit)
        fTargetAlpha = -CARCAM_SET[nType].fDownLimit;

    fDiffMult = CMaths::Pow(CARCAM_SET[nType].fDiffAlphaRate, CTimer::GetTimeStep());
    fDiffCap = CARCAM_SET[nType].fDiffAlphaCap * CTimer::GetTimeStep();

    fTargetDiff = CMaths::Max(CMaths::Min((1.0f - fDiffMult) * (fTargetAlpha - Alpha), fDiffCap), -fDiffCap);

    float StickBetaOffset = -1.6f * pPad->AimWeaponLeftRight(NULL, NULL);
    float StickAlphaOffset = 1.2f * pPad->AimWeaponUpDown(NULL, NULL);

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        StickAlphaOffset = 0.0f;

    StickBetaOffset *= CAR_CAM_STICK_SENS;
    StickAlphaOffset *= CAR_CAM_STICK_SENS;

    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        float fStickX = pPad->AimWeaponLeftRight(NULL, NULL);
        float fStickY = pPad->AimWeaponUpDown(NULL, NULL);

        float fSensitivityX = 0.000175f + MobileSettings::Get(MS_JoypadLookX) / 100.0f * 0.0005f;
        float fSensitivityY = 0.000175f + MobileSettings::Get(MS_JoypadLookY) / 100.0f * 0.0004f;

        StickBetaOffset = -(fStickX * fSensitivityX * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep());
        StickAlphaOffset = fStickY * fSensitivityY * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
    }

    uint32 ModelIndex = pVehicle->GetModelIndex();
    bool bFixAlphaAngle;
    if (ModelIndex == MODEL_DUMPER || ModelIndex == MODEL_PACKER || ModelIndex == MODEL_DOZER ||
        ModelIndex == MODEL_HYDRA || ModelIndex == MODEL_CEMENT || ModelIndex == MODEL_TOWTRUCK ||
        ModelIndex == MODEL_FORKLIFT || ModelIndex == MODEL_TRACTOR || ModelIndex == MODEL_RCTIGER ||
        ModelIndex == MODEL_ANDROM)
        bFixAlphaAngle = true;
    else
        bFixAlphaAngle =
            pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && (pVehicle->hFlagsLocal & HF_HYDRAULICS_INSTALLED);

    if (DirectionIsLooking != LOOKING_FORWARD)
    {
        StickAlphaOffset = 0.0f;
        StickBetaOffset = 0.0f;
    }

    if (StickAlphaOffset > 0.0f)
        StickAlphaOffset *= 0.5f;

    bool bUsingMouse = false;
    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && !pPad->DisablePlayerControls)
    {
        float fStickX = -pPad->GetAmountMouseMoved().x;
        float fStickY = -pPad->GetAmountMouseMoved().y;

#ifdef GTASA_WINDOWS
        float fSensitivityX = MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.0040f + 0.0005f;
        float fSensitivityY = MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.0040f + 0.0005f;
#else
        float fSensitivityX = MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.02f + 0.0005f;
        float fSensitivityY = MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.015f + 0.0005f;
#endif

        if (MobileSettings::Get(MS_InvertLook))
            fStickY = -fStickY;

        if (TheCamera.GetCamDirectlyBehind())
        {
            fStickX = 0.0f;
            fStickY = 0.0f;
        }

        StickBetaOffset = fSensitivityX * fStickX * (FOV / CAM_STICK_FOV);
        StickAlphaOffset = fSensitivityY * fStickY * (FOV / CAM_STICK_FOV);
        bUsingMouse = true;
        AlphaSpeed = 0.0f;
        BetaSpeed = 0.0f;
        fTargetAlpha = Alpha;
    }

    if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0]->GetPedIntelligence()->GetTaskActive() &&
        pVehicle->pPassengers[0]->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
            CTaskTypes::TASK_COMPLEX_PROSTITUTE_SOLICIT)
    {
        if (((CTaskComplexProstituteSolicit *)pVehicle->pPassengers[0]->GetPedIntelligence()->GetTaskActive())
                ->IsInSexCamMode())
        {
            static float PROSTITUTE_CAM_ALPHA_ANGLE = -0.1f;
            static float PROSTITUTE_CAM_ALPHA_RATE = 0.0035f;
            if (Alpha < fAlphaUpLimit + PROSTITUTE_CAM_ALPHA_ANGLE)
                StickAlphaOffset = CTimer::GetTimeStep() * PROSTITUTE_CAM_ALPHA_RATE;
            else
                StickAlphaOffset = 0.0f;
        }
    }

    if (bFixAlphaAngle)
    {
        static float gStickAlphaFix = 0.05f;
        static bool gAcquiredAlpha = false;

        if (gLastCamMode != MODE_CAM_ON_A_STRING)
            gAcquiredAlpha = false;

        if (!gAcquiredAlpha && CMaths::Abs(fCamAlpha + Alpha) > gStickAlphaFix)
            StickAlphaOffset = (-fCamAlpha - Alpha) * gStickAlphaFix;
        else
            gAcquiredAlpha = true;
    }

    StickAlphaOffset *= CARCAM_SET[nType].fStickMult;
    StickBetaOffset *= CARCAM_SET[nType].fStickMult;

    fDiffMult = CMaths::Pow(CARCAM_SET[nType].fDiffBetaRate, CTimer::GetTimeStep());
    fDiffCap = CARCAM_SET[nType].fDiffBetaCap;

#ifdef GTASA_WINDOWS
    if (!bUsingMouse)
        fCamControlBetaSpeed += StickBetaOffset;
    else if (StickBetaOffset != 0.0f)
        fCamControlBetaSpeed = 0.0f;
#else
    fCamControlBetaSpeed += StickBetaOffset;
#endif

    if (fCamControlBetaSpeed > fDiffCap)
        fCamControlBetaSpeed = fDiffCap;
    else if (fCamControlBetaSpeed < -fDiffCap)
        fCamControlBetaSpeed = -fDiffCap;

    BetaSpeed = (1.0f - fDiffMult) * fCamControlBetaSpeed + fDiffMult * BetaSpeed;

    if (CMaths::Abs(BetaSpeed) < CAM_ANGLE_SPEED_MIN)
        BetaSpeed = 0.0f;

    if (bUsingMouse)
    {
#ifdef GTASA_WINDOWS
        // True SA-MP PC in-car mouse look: 1:1 immediate rotation with zero smoothing/drift
        if (!TheCamera.GetCamDirectlyBehind())
        {
            StickBetaOffset = StickBetaOffset + BetaSpeed * CTimer::GetTimeStep();
        }
        else
        {
            StickBetaOffset = 0.0f;
        }
#else
        static float fVehicleTargetBeta = Beta;

        if (ResetKeyboardStatics)
            fVehicleTargetBeta = Beta;

        if (!TheCamera.GetCamDirectlyBehind())
        {
            fVehicleTargetBeta += StickBetaOffset + BetaSpeed * MIN(CTimer::GetTimeElapsedInSeconds() * 100.0f, 1.0f);

            if (fVehicleTargetBeta > PI)
                fVehicleTargetBeta -= TWOPI;
            else if (fVehicleTargetBeta < -PI)
                fVehicleTargetBeta += TWOPI;

            float fDiff = fVehicleTargetBeta - Beta;

            if (fDiff > PI)
                fDiff -= TWOPI;
            if (fDiff < -PI)
                fDiff += TWOPI;

            StickBetaOffset = fDiff * MIN(CTimer::GetTimeElapsedInSeconds() * 12.5f, 1.0f);
        }
#endif
    }
    else
    {
        StickBetaOffset = BetaSpeed * CTimer::GetTimeStep();
    }

    Beta += StickBetaOffset;
    if (TheCamera.m_bJustCameOutOfGarage)
        Beta = CGeneral::GetATanOfXY(Front.x, Front.y) + PI;

    ClipBeta();

    if ((nType == FOLLOW_CAR_INCAR || nType == FOLLOW_CAR_ONBIKE) && fTargetAlpha < Alpha &&
        fTempLength >= fCamDistance)
    {
        int nWheelsOnGround = 0;
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            nWheelsOnGround = ((CAutomobile *)pVehicle)->nNoOfContactWheels;
        else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            nWheelsOnGround = ((CBike *)pVehicle)->nNoOfContactWheels;

        if (nWheelsOnGround > 1)
        {
            static float CREST_HILL_STICK_MULT = 0.075f;
            StickAlphaOffset += (fTargetAlpha - Alpha) * CREST_HILL_STICK_MULT;
        }
    }

    AlphaSpeed = (1.0f - fDiffMult) * StickAlphaOffset + fDiffMult * AlphaSpeed;

    if (StickAlphaOffset > 0.0f)
        fDiffCap *= 0.5f;

    if (AlphaSpeed > fDiffCap)
        AlphaSpeed = fDiffCap;
    else if (AlphaSpeed < -fDiffCap)
        AlphaSpeed = -fDiffCap;

    if (CMaths::Abs(AlphaSpeed) < CAM_ANGLE_SPEED_MIN)
        AlphaSpeed = 0.0f;

    if (bUsingMouse)
    {
#ifdef GTASA_WINDOWS
        // True SA-MP PC in-car pitch: 1:1 immediate vertical look with zero smoothing lag
        if (!TheCamera.GetCamDirectlyBehind())
        {
            Alpha += StickAlphaOffset + fTargetDiff;
        }
        ResetKeyboardStatics = false;
#else
        static float fVehicleTargetAlpha = Alpha;

        if (ResetKeyboardStatics)
        {
            fVehicleTargetAlpha = Alpha;
            ResetKeyboardStatics = false;
        }

        fVehicleTargetAlpha += StickAlphaOffset + fTargetDiff * MIN(CTimer::GetTimeElapsedInSeconds() * 45.0f, 1.0f);

        if (fVehicleTargetAlpha > PI)
            fVehicleTargetAlpha -= TWOPI;
        else if (fVehicleTargetAlpha < -PI)
            fVehicleTargetAlpha += TWOPI;

        if (!TheCamera.GetCamDirectlyBehind())
        {
            float fDiff = fVehicleTargetAlpha - Alpha;

            if (fDiff > PI)
                fDiff -= TWOPI;
            if (fDiff < -PI)
                fDiff += TWOPI;

            Alpha += fDiff * MIN(CTimer::GetTimeElapsedInSeconds() * 12.5f, 1.0f);
        }
#endif
    }
    else
    {
        fTargetAlpha += AlphaSpeed * CTimer::GetTimeStep();
        Alpha += fTargetDiff;
    }

    if (Alpha > fAlphaUpLimit)
    {
        Alpha = fAlphaUpLimit;
        AlphaSpeed = 0.0f;
    }
    else if (Alpha < -CARCAM_SET[nType].fDownLimit)
    {
        Alpha = -CARCAM_SET[nType].fDownLimit;
        AlphaSpeed = 0.0f;
    }

    static float gOldAlpha = -9999.0f;
    static float gOldBeta = -9999.0f;
    static float gAlphaTol = 0.0001f;
    static float gBetaTol = 0.0001f;

    float dA = gOldAlpha - Alpha;
    if (CMaths::Abs(dA) < gAlphaTol)
        Alpha = gOldAlpha;
    gOldAlpha = Alpha;

    float dB = gOldBeta - Beta;
    if (CMaths::Abs(dB) < gBetaTol)
        Beta = gOldBeta;
    gOldBeta = Beta;

    Front =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));

    VecTrunc(&Source, 4);
    GetVectorsReadyForRW();
    TheCamera.SetCamDirectlyBehind(false);

    Source = vecTargetCoords - Front * fCamDistance;
    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    fTargetAlpha += fCamAlpha;
    m_aTargetHistoryPos[2] = m_aTargetHistoryPos[0];
    m_aTargetHistoryPos[0] = vecTargetCoords - fFollowDist * CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha),
                                                                     -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha),
                                                                     CMaths::Sin(fTargetAlpha));
    m_aTargetHistoryPos[1] = vecTargetCoords - fCamDistance * CVector(-CMaths::Cos(Beta) * CMaths::Cos(fTargetAlpha),
                                                                      -CMaths::Sin(Beta) * CMaths::Cos(fTargetAlpha),
                                                                      CMaths::Sin(fTargetAlpha));

    TheCamera.SetColVarsVehicle(nType, TheCamera.m_nCarZoom);

    if (DirectionIsLooking == LOOKING_FORWARD)
    {
        CWorld::pIgnoreEntity = pVehicle;

        TheCamera.CameraGenericModeSpecialCases(NULL);
        TheCamera.CameraVehicleModeSpecialCases(pVehicle);

        bool bTopCast = false;
        if (pVehicle->m_nVehicleFlags.bIsBig)
        {
            gTopSphereCastTest = true;
            bTopCast = true;
        }

        bool bChangeBack = false;
        if (pVehicle->CanUseCameraHeightSetting() && MobileSettings::Get(MS_CamHeight))
        {
            vecTargetCoords.z += -CAR_CAM_HEIGHT_SETTING_COL_DROP;
            bChangeBack = true;
        }

        TheCamera.CameraColDetAndReact(&Source, &vecTargetCoords);

        if (bChangeBack && MobileSettings::Get(MS_CamHeight))
            vecTargetCoords.z += CAR_CAM_HEIGHT_SETTING_COL_DROP;

        TheCamera.ImproveNearClip(pVehicle, NULL, &Source, &vecTargetCoords);
        CWorld::pIgnoreEntity = NULL;
        VecTrunc(&Source, 4);
    }

    TheCamera.SetCamDirectlyBehind(false);
    VecTrunc(&Source, 4);
    GetVectorsReadyForRW();
    gTargetCoordsForLookingBehind = vecTargetCoords;
}

int BOAT_UNDERWATER_CAM_BLUR = 20;

float BOAT_UNDERWATER_CAM_COLORMAG_LIMIT = 10.0f;

int BOAT_UNDERWATER_CAM_ALPHA_LIMIT = 200;

float BOAT_UNDERWATER_CAM_DEPTH_SCALE = 1.0f;

float fBike1stPersonOffsetZ = 0.15f;

float fDuckingRightOffset = 0.18f;

float fDuckingBackOffset = 0.5f;

void CCam::Process_1stPerson(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                             float SpeedVarDesired)
{
    gbFirstPersonRunThisFrame = true;

    CVector TargetCoors;
    float MaxHorizontalAngle = DEGTORAD(70.0f);
    float MaxVerticalRotation = DEGTORAD(89.5f);
    float MaxRotationUp = DEGTORAD(60.0f);
    float MaxRotationDown = DEGTORAD(89.5f);
    float fStickX = 0.0f;
    float fStickY = 0.0f;
    float StickBetaOffset = 0.0f;
    float StickAlphaOffset = 0.0f;
    float DistBack = 0.3f;
    float HeightToNose = 0.1f;
    float DistToNose = 0.19f;
    float AlphaStep = 0.015f, AlphaMultiplier = 0.1f, BetaStep = 0.015f, BetaMultiplier = 0.1f, ReqSpeed = 0.0f,
          DeltaAlpha = 0.0f, DeltaBeta = 0.0f;
    static float DontLookThroughWorldFixer = 0.0f;

    FOV = CAM_DEFAULT_FOV;
    // dead (TargetCoors has no location in the DWARF), but ThisCamsTarget had a use when dead argument elimination
    // ran: CCam::Process still passes it (`add r1, sp, #0x10`), while the unused SpeedVar and SpeedVarDesired get
    // undef. Which statement read it is unknown; this local's copy is the likeliest
    TargetCoors = ThisCamsTarget;

    if (CamTargetEntity->GetRwObject() == NULL)
        return;

    if (ResetStatics)
    {
        Beta = TargetOrientation;
        Alpha = 0.0f;
        m_fInitialPlayerOrientation = TargetOrientation;
        if (CamTargetEntity->GetIsTypePed())
        {
            Beta = ((CPed *)CamTargetEntity)->m_fCurrentHeading + HALFPI;
            Alpha = 0.0f;
            m_fInitialPlayerOrientation = ((CPed *)CamTargetEntity)->m_fCurrentHeading + HALFPI;
        }
        DontLookThroughWorldFixer = 0.0f;
        TheCamera.m_fAvoidTheGeometryProbsTimer = 0.0f;
    }

    if (CamTargetEntity->GetIsTypePed())
    {
    }
    else
    {
        static float timeLastWheelieWheelCam = -1.0f;
        static float timeMinimumForWheelieWheelCam = 3000.0f;

        float time = CTimer::GetTimeInMilliseconds();

        if (timeLastWheelieWheelCam > time)
            timeLastWheelieWheelCam = 0.0f;

        float dTime = time - timeLastWheelieWheelCam;
        if (dTime < timeMinimumForWheelieWheelCam ||
            (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
             (((CBike *)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera ||
              TheCamera.m_fAvoidTheGeometryProbsTimer > 0.0f)))
        {
            if (dTime >= timeMinimumForWheelieWheelCam)
                timeLastWheelieWheelCam = time;

            if (!CPad::GetPad(0)->GetLeftShoulder2() && !CPad::GetPad(0)->GetRightShoulder2())
            {
                if (Process_WheelCam(ThisCamsTarget, TargetOrientation, SpeedVar, SpeedVarDesired) == true)
                {
                    if (((CBike *)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera)
                    {
                        TheCamera.m_fAvoidTheGeometryProbsTimer = 50.0f;
                    }
                    else
                    {
                        TheCamera.m_fAvoidTheGeometryProbsTimer -= CTimer::GetTimeStep();
                        ((CBike *)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera = true;
                    }
                    return;
                }

                timeLastWheelieWheelCam = 0.0f;
                TheCamera.m_fAvoidTheGeometryProbsTimer = 0.0f;
                ((CBike *)CamTargetEntity)->m_nBikeFlags.bWheelieForCamera = false;
            }
        }

        CVector TempRight;
        float HeightOffSet = 0.62f;
        float DoorDepthOffSet = 0.08f;
        CVehicle *pVehicle;
        CVector vecDoorPosition;

        const CMatrix *pTargetMatrix = &CamTargetEntity->GetMatrix();
        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            ((CBike *)CamTargetEntity)->CalculateLeanMatrix();
            pTargetMatrix = &((CBike *)CamTargetEntity)->m_LeanMatrix;
        }

        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(CamTargetEntity->GetModelIndex());
        vecDoorPosition = pModelInfo->GetFrontSeatPosn();

        vecDoorPosition.x = 0.0f;
        vecDoorPosition.y += DoorDepthOffSet;
        vecDoorPosition.z += HeightOffSet;
        FOV = 60.0f;

        Source = Multiply3x3(*pTargetMatrix, vecDoorPosition);
        Source += CamTargetEntity->GetPosition();

        if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            Source.z += 0.5f;
        }
        else if (((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (((CVehicle *)CamTargetEntity)->pDriver)
            {
                CVector vecShoulderHeight(0.0f, 0.0f, 0.0f);
                ((CVehicle *)CamTargetEntity)->pDriver->GetBonePosition(vecShoulderHeight, BONETAG_NECK, true);
                vecShoulderHeight += ((CVehicle *)CamTargetEntity)->m_vecMoveSpeed * CTimer::GetTimeStep();
                Source.z = vecShoulderHeight.z + fBike1stPersonOffsetZ;

                CVector right = CrossProduct(Front, Up);
                static float scaleSideVec = 1.0f;
                CVector a = Source + right;
                CVector b = Source - right;
                if (CWorld::GetIsLineOfSightClear(a, b, true, false, false, false, false, false, false) == false)
                {
                    Source = CamTargetEntity->GetPosition();
                    Source.z = vecShoulderHeight.z + 0.62f + fBike1stPersonOffsetZ;
                }
            }
        }

        if (((CVehicle *)CamTargetEntity)->IsUpsideDown())
        {
            if (DontLookThroughWorldFixer < 0.5f)
                DontLookThroughWorldFixer += 0.03f;
            else
                DontLookThroughWorldFixer = 0.5f;
        }
        else
        {
            if (DontLookThroughWorldFixer < 0.0f)
                DontLookThroughWorldFixer -= 0.03f;
            else
                DontLookThroughWorldFixer = 0.0f;
        }

        Source.z += DontLookThroughWorldFixer;

        Front = pTargetMatrix->GetForward();
        Front.Normalise();

        Up = pTargetMatrix->GetUp();

        Up.Normalise();
        TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();
        Up = CrossProduct(TempRight, Front);
        Up.Normalise();

        float fCamWaterLevel = 0.0f;
        if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL) == true)
        {
            if (Source.z < fCamWaterLevel - 0.3f)
            {
                float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() +
                                                     CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                     CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
                if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
                {
                    fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                    TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag,
                                            CTimeCycle::GetWaterGreen() * fWaterColourMag,
                                            CTimeCycle::GetWaterBlue() * fWaterColourMag, BOAT_UNDERWATER_CAM_BLUR, 2);
                }
                else
                {
                    TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(),
                                            CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
                }
            }
        }
    }

    ResetStatics = false;
}

static CVector vecHeadCamOffset(0.06f, 0.05f, 0.0f);

// (needed here: these have no declaration in the headers Camera.cpp includes yet)
int32 ConvertPedNode2BoneTag(int32 nPedNode);
void TestMatrix(RwMatrix *pTempMatrix);

void CCam::Process_1rstPersonPedOnPC(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                     float SpeedVarDesired)
{
    {
        CVector TargetCoors;
        float MaxHorizontalAngle = DEGTORAD(70.0f);
        float MaxVerticalRotation = DEGTORAD(89.5f);
        float MaxRotationUp = DEGTORAD(60.0f);
        float MaxRotationDown = DEGTORAD(89.5f);
        float fStickX = 0.0f;
        float fStickY = 0.0f;
        float StickBetaOffset = 0.0f;
        float StickAlphaOffset = 0.0f;
        float DistBack = 0.13f;
        const float CloseDistCamToWall = 0.75f;  // unused: the value is the DWARF's location
        float AlphaStep = 0.0f, AlphaMultiplier = 0.0f, BetaStep = 0.0f, BetaMultiplier = 0.0f, ReqSpeed = 0.0f,
              DeltaAlpha = 0.0f, DeltaBeta = 0.0f;
        static float DontLookThroughWorldFixer = 0.0f;
        float HeadToWallDist = 0.0f;
        CColPoint colPoint;
        static CVector InitialHeadPos;

        // dead (TargetCoors has no location in the DWARF), but ThisCamsTarget had a use when dead argument elimination
        // ran: CCam::Process still passes it (`add r1, sp, #0x10`). Which statement read it is unknown; this local's
        // copy is the likeliest
        TargetCoors = ThisCamsTarget;
        if (Mode != MODE_SNIPER_RUNABOUT)
            FOV = CAM_DEFAULT_FOV;
        AlphaStep = 0.015f;
        AlphaMultiplier = 0.1f;
        BetaStep = 0.015f;
        BetaMultiplier = 0.1f;
        TheCamera.m_1rstPersonRunCloseToAWall = false;
        if (CamTargetEntity->GetRwObject() == NULL)
            return;

        static bool FailedTestTwelveFramesAgo = false;

        if (CamTargetEntity->GetIsTypePed())
        {
            CVector posn = vecHeadCamOffset;
            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)CamTargetEntity->GetRwObject());
            int32 nBone = ConvertPedNode2BoneTag(PED_HEAD);

            nBone = RpHAnimIDGetIndex(pHierarchy, nBone);

            RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
            TestMatrix(pMatrix);
            RwV3dTransformPoints(&posn, &posn, 1, pMatrix);

            RwV3d vecScale;
            vecScale.x = 0.0f;
            vecScale.y = 0.0f;
            vecScale.z = 0.0f;
            RwMatrixScale(pMatrix, &vecScale, rwCOMBINEPRECONCAT);
            if (ResetStatics)
            {
                Beta = TargetOrientation;
                Alpha = 0.0f;
                m_fInitialPlayerOrientation = TargetOrientation;
                if (CamTargetEntity->GetIsTypePed())
                {
                    Beta = ((CPed *)CamTargetEntity)->m_fCurrentHeading + HALFPI;
                    Alpha = 0.0f;
                    m_fInitialPlayerOrientation = ((CPed *)CamTargetEntity)->m_fCurrentHeading + HALFPI;
                    m_bCollisionChecksOn = true;
                }

                m_vecBufferedPlayerBodyOffset = posn;
                InitialHeadPos = posn;
            }

            m_vecBufferedPlayerBodyOffset.y = posn.y;

            if (TheCamera.m_bHeadBob)
            {
                // clang-format off: each sum on one line, as the original's rows have it
                m_vecBufferedPlayerBodyOffset.x =
                    TheCamera.GetGaitSway() * m_vecBufferedPlayerBodyOffset.x + (1.0f - TheCamera.GetGaitSway()) * posn.x;
                m_vecBufferedPlayerBodyOffset.z =
                    TheCamera.GetGaitSway() * m_vecBufferedPlayerBodyOffset.z + (1.0f - TheCamera.GetGaitSway()) * posn.z;
                // clang-format on
                posn = CamTargetEntity->GetMatrix() * m_vecBufferedPlayerBodyOffset;
            }
            else
            {
                CVector HeadDiff = posn - InitialHeadPos;
                CVector PlayHead = CamTargetEntity->GetMatrix().GetForward();

                HeadDiff.z = PlayHead.z = 0.0f;
                PlayHead.Normalise();
                posn = CamTargetEntity->GetPosition() + PlayHead * HeadDiff.Magnitude() * 1.23f;
                posn.z += 0.59f;
            }

            Source = posn;
            RwV3d TorsoPos;
            ((CPed *)CamTargetEntity)->GetBonePosition(TorsoPos, BONETAG_SPINE1, true);
            // Dead, but its reads leave Source.y's and .z's GEPs in this block, so CodeGenPrepare gives the += below flat
            // addresses, and with those the DAG combiner lays out that +='s stores as the original's (armv7). The DWARF
            // lists both locals (5102, 5103, no location). Whether TorsoLength was given TempTorsoVec.Magnitude() as well
            // can't be read: it gives the same objects, DWARF and rows on both builds (#2196)
            CVector TempTorsoVec = TorsoPos - Source;
            float TorsoLength;
            bool bUsingMouse = false;

            RwV2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();

            // the same test twice, threaded into one (the line table's 5111-5112 and 5116-5117 then 5123-5135). `&`: the
            // two compares have to be in one block on armv7 for the second test to thread before Reassociate sorts the
            // scale factors (the spelling is unconfirmed: no bool local in the DWARF)
            if ((vecMouseMovement.x == 0.0f) & (vecMouseMovement.y == 0.0f))
            {
                fStickX = -CPad::GetPad(0)->LookAroundLeftRight();
                fStickY = CPad::GetPad(0)->LookAroundUpDown();
            }
            else
            {
                fStickX = -vecMouseMovement.x * 3.0f;
                fStickY = vecMouseMovement.y * 4.0f;
            }

            if (!((vecMouseMovement.x == 0.0f) & (vecMouseMovement.y == 0.0f)))
            {
                StickBetaOffset = fStickX * 0.0025f * (FOV / CAM_STICK_FOV);
                StickAlphaOffset = fStickY * 0.0015f * (FOV / CAM_STICK_FOV);
            }
            else
            {
                float X_Sign = 1.0f;
                float Y_Sign = 1.0f;

                if (fStickX < 0.0f)
                    X_Sign = -1.0f;
                if (fStickY < 0.0f)
                    Y_Sign = -1.0f;

                StickBetaOffset = X_Sign * (fStickX / 100.0f * fStickX / 100.0f) *
                                  (0.8f / 14.0f * (FOV / CAM_STICK_FOV)) * CTimer::GetTimeStep();
                StickAlphaOffset = Y_Sign * (fStickY / 150.0f * fStickY / 150.0f) *
                                   (1.0f / 14.0f * (FOV / CAM_STICK_FOV)) * CTimer::GetTimeStep();
            }

            Beta += StickBetaOffset;
            Alpha += StickAlphaOffset;
            ClipBeta();

            if (Alpha > 1.0471976f)
                Alpha = 1.0471976f;
            else if (Alpha < -1.5620697f)
                Alpha = -1.5620697f;

            if (((CPed *)CamTargetEntity)->IsPlayer() == true && ((CPed *)CamTargetEntity)->m_pAttachToEntity)
            {
                CPlayerPed *pPlayerPed = (CPlayerPed *)CamTargetEntity;
                float fDefaultHeading;
                switch (pPlayerPed->m_nAttachLookDirn)
                {
                case 0:
                    fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading() + HALFPI;
                    break;
                case 1:
                    fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading() + PI;
                    break;
                case 2:
                    fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading() - HALFPI;
                    break;
                case 3:
                    fDefaultHeading = pPlayerPed->m_pAttachToEntity->GetHeading();
                    break;
                }

                float fCamDelta = Beta - fDefaultHeading;

                if (fCamDelta > PI)
                    fCamDelta -= TWOPI;
                else if (fCamDelta < -PI)
                    fCamDelta += TWOPI;

                if (fCamDelta > pPlayerPed->m_fAttachHeadingLimit)
                    fCamDelta = pPlayerPed->m_fAttachHeadingLimit;
                else if (fCamDelta < -pPlayerPed->m_fAttachHeadingLimit)
                    fCamDelta = -pPlayerPed->m_fAttachHeadingLimit;

                Beta = fDefaultHeading + fCamDelta;
            }

            TargetCoors = Source + 3.0f * CVector(CMaths::Cos(Beta) * CMaths::Cos(Alpha),
                                                  CMaths::Cos(Alpha) * CMaths::Sin(Beta), CMaths::Sin(Alpha));

            Front = TargetCoors - Source;
            Front.Normalise();
            Source += 0.4f * Front;

            TheCamera.m_AlphaForPlayerAnim1rstPerson = Alpha;
            GetVectorsReadyForRW();

            float CamDirection;
            CamDirection = CMaths::ATan2(-Front.x, Front.y);
            ((CPed *)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
            ((CPed *)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;

            TheCamera.pTargetEntity->SetHeading(CamDirection);
            TheCamera.pTargetEntity->UpdateRwMatrix();

            if (Mode == MODE_SNIPER_RUNABOUT)
            {
                bool bZoomOut = CPad::GetPad(0)->SniperZoomOut();
                bool bZoomIn = CPad::GetPad(0)->SniperZoomIn();

                if (bZoomOut || bZoomIn)
                {
                    if (bZoomOut == true)
                    {
                        FOV *= (255.0f * CTimer::GetTimeStep() + 10000.0f) / 10000.0f;
                    }
                    else if (bZoomIn == true)
                    {
                        FOV /= (255.0f * CTimer::GetTimeStep() + 10000.0f) / 10000.0f;
                    }
                }

                TheCamera.SetMotionBlur(180, 255, 180, 120, 1);

                FOV = CMaths::Max(CMaths::Min(FOV, CAM_DEFAULT_FOV), Mode == MODE_CAMERA ? 3.0f : 12.0f);
            }
        }

        ResetStatics = false;

        RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_CLOSE);
    }
}

extern bool gbBigWhiteDebugLightSwitchedOn;

void CCam::Process_Editor(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    float Distance = 7.0f;
    static float Speed = 0.0f;
    int16 XValues;
    int16 YValues;
    bool ChangeHeight = true;
    CVector TargetCoors;

    if (ResetStatics)
    {
        Source = CVector(796.0f, -937.0f, 40.0f);
        TIDYREF(CamTargetEntity, &CamTargetEntity);
        CamTargetEntity = NULL;
    }
    ResetStatics = false;

    RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_DEFAULT);
    FOV = CAM_DEFAULT_FOV;

    XValues = CPad::GetPad(1)->GetLeftStickX();
    YValues = CPad::GetPad(1)->GetLeftStickY();

    // the PC 1.0 build has DEGTORAD(YValues) / 50.0f (#2443); Android's code multiplies by the folded degree once,
    // constant first (5276's vmul at :22 and the conversion at :24, 5277's at :25 and :27). The original spelled the
    // constants in 11 and 15 characters (π/180 and 1.5·π/180), not recovered
    Alpha += 0.017453292f * YValues / 50.0f;
    Beta += 0.02617994f * XValues / 19.0f;

    if (CamTargetEntity)
    {
        TargetCoors = CamTargetEntity->GetPosition();
    }
    else
    {
        // the PC 1.0 build assigns the three members (#2443); Android's DWARF has the inlined CVector::operator+=
        TargetCoors = Source;
        TargetCoors += CVector(0.0f, 0.0f, 0.0f);
    }

    if (Alpha > 1.5620697f)
        Alpha = 1.5620697f;

    if (Alpha < -1.5620697f)
        Alpha = -1.5620697f;
    else
    {
        if (CPad::GetPad(1)->GetButtonSquare())
            Speed += 0.1f;
        else if (CPad::GetPad(1)->GetButtonCross())
            Speed -= 0.1f;
        else
            Speed = 0.0f;
    }

    if (Speed > 70.0f)
        Speed = 70.0f;
    else if (Speed < -70.0f)
        Speed = -70.0f;

    Front = TargetCoors - Source;
    Front.Normalise();

    Source += Speed * Front;

    if (Source.z < -450.0f)
        Source.z = -450.0f;

    if (CPad::GetPad(1)->RightShoulder2JustDown())
    {
        if (FindPlayerVehicle(-1, false))
            FindPlayerVehicle(-1, false)->Teleport(Source, false);
        else
            CWorld::Players[CWorld::PlayerInFocus].pPed->SetPosition(Source.x, Source.y, Source.z);
    }

    while (Source.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET > 115.0f)
        Source.x -= 1.0f;
    while (Source.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET < 5.0f)
        Source.x += 1.0f;
    while (Source.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET > 115.0f)
        Source.y -= 1.0f;
    while (Source.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET < 5.0f)
        Source.y += 1.0f;

    GetVectorsReadyForRW();

    if (!CPad::GetPad(1)->ShockButtonLJustDown() && gbBigWhiteDebugLightSwitchedOn)
    {
        CShadows::StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &Source, 12.0f, 0.0f, 0.0f, -12.0f,
                                          128, 128, 128, 128, 1000.0f, false, 1.0f, NULL, false);
    }

    char Str[250];

    if (CHud::m_Wants_To_Draw_Hud)
    {
        sprintf(Str, "CamX: %0.3f CamY: %0.3f  CamZ:  %0.3f", Source.x, Source.y, Source.z);
        sprintf(Str, "Frontx: %0.3f, Fronty: %0.3f, Frontz: %0.3f ", Front.x, Front.y, Front.z);
        sprintf(Str, "LookAT: %0.3f, LookAT: %0.3f, LookAT: %0.3f ", Front.x + Source.x, Front.y + Source.y,
                Front.z + Source.z);
    }
}

void CCam::Process_Fixed(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    if (DirectionWasLooking != LOOKING_FORWARD)
        DirectionWasLooking = LOOKING_FORWARD;

    Source = m_cvecCamFixedModeSource;
    Front = ThisCamsTarget - Source;
    Front.Normalise();
    m_cvecTargetCoorsForFudgeInter = ThisCamsTarget;
    GetVectorsReadyForRW();

    Up = CVector(0.0f, 0.0f, 1.0f);
    Up += m_cvecCamFixedModeUpOffSet;
    Up.Normalise();
    CVector TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    FOV = CAM_DEFAULT_FOV;
    if (TheCamera.m_bUseSpecialFovTrain)
    {
        FOV = TheCamera.m_fFovForTrain;
    }

    float fCamWaterLevel = 0.0f;
    if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL) == true)
    {
        if (Source.z < fCamWaterLevel)
        {
            float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() +
                                                 CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                 CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
            if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
            {
                fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag,
                                        CTimeCycle::GetWaterGreen() * fWaterColourMag,
                                        CTimeCycle::GetWaterBlue() * fWaterColourMag, BOAT_UNDERWATER_CAM_BLUR, 2);
            }
            else
            {
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(),
                                        CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
            }
        }
    }

    if (gAllowScriptedFixedCameraCollision)
    {
        float dist = 1.0f;
        float rad = 2.0f;
        float minDist = 0.1f;
        CVector resultPos;

        CVector v = ThisCamsTarget;

        CEntity *pOldEntity = CWorld::pIgnoreEntity;

        CWorld::pIgnoreEntity = FindPlayerVehicle(-1, false);

        // TheCamera's address isn't loaded: ConeCastCollisionResolve doesn't use 'this', so clang passes undef
        if (TheCamera.ConeCastCollisionResolve(&Source, &v, &resultPos, rad, minDist, &dist) == true)
        {
            Source = resultPos;
        }

        CWorld::pIgnoreEntity = pOldEntity;
    }
}

float fBaseDist = 1.7f;

float fAngleDist = 2.0f;

float fFalloff = 3.0f;

float fStickSens = 0.01f;

float fTranslateCamUp = 0.8f;

uint16 nFadeControlThreshhold = 45;

float fDefaultAlphaOrient = -0.22f;

void CCam::Process_FollowPedWithMouse(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                      float SpeedVarDesired)
{
    CVector vecTargetCoords, vecIdealSource;
    float MaxRotationUp = PI / 4.0f;
    float MaxRotationDown = 89.5f * PI / 180.0f;
    float fStickX, fStickY;
    float StickAlphaOffset = 0.0f;
    float StickBetaOffset = 0.0f;
    bool HackPlayerOnStoppingTrain = false;
    bool bUsingMouse = false;

    FOV = CAM_DEFAULT_FOV;

    if (!CamTargetEntity->GetIsTypePed())
        return;

    CPed *pPed = (CPed *)CamTargetEntity;

    if (ResetStatics)
    {
        Rotating = false;
        m_bCollisionChecksOn = true;

        CPad::GetPad(0)->ClearMouseHistory();

        ResetStatics = false;
    }

    if (FindPlayerVehicle(-1, false))
    {
        if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
            HackPlayerOnStoppingTrain = true;
    }

    vecTargetCoords = ThisCamsTarget;
    vecTargetCoords.z += fTranslateCamUp;

    // 0x20: the script has disabled the player's controls (CPad::DisableControlsScript)
    if (CPad::GetPad(0)->DisablePlayerControls & 0x20)
    {
        CVector vecCam2Target = Source - vecTargetCoords;
        vecCam2Target.Normalise();
        float fNewBeta = 0.0f;
        if (vecCam2Target.z < -0.9f)
            fNewBeta = TargetOrientation + PI;
        else
            fNewBeta = CMaths::ATan2(vecCam2Target.y, vecCam2Target.x);

        StickBetaOffset = fNewBeta - Beta;
        StickAlphaOffset = 0.0f;
    }
    else
    {
        RwV2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();

        if ((vecMouseMovement.x != 0.0f || vecMouseMovement.y != 0.0f) && !CPad::GetPad(0)->DisablePlayerControls)
        {
            fStickX = vecMouseMovement.x * -2.5f;
            fStickY = vecMouseMovement.y * 4.0f;

            StickBetaOffset = fStickX * 0.0025f * (FOV / CAM_STICK_FOV);
            StickAlphaOffset = fStickY * 0.0015f * (FOV / CAM_STICK_FOV);
        }
        else
        {
            fStickX = -CPad::GetPad(0)->LookAroundLeftRight();
            fStickY = CPad::GetPad(0)->LookAroundUpDown();

            StickBetaOffset = fStickSens * fStickX * (FOV / CAM_STICK_FOV * (5.0f / 70.0f)) * CTimer::GetTimeStep();
            StickAlphaOffset = fStickSens * fStickY * (FOV / CAM_STICK_FOV * (3.0f / 70.0f)) * CTimer::GetTimeStep();
        }
    }

    if ((TheCamera.GetFading() && TheCamera.GetFadingDirection() == FADING_IN &&
         CDraw::FadeValue > nFadeControlThreshhold) ||
        CDraw::FadeValue > 200 || CPad::GetPad(0)->DisablePlayerControls & 0x20)
    {
        if (Alpha < fDefaultAlphaOrient - MOUSECAM_ALPHA_RETURN_STEP)
            StickAlphaOffset = MOUSECAM_ALPHA_RETURN_STEP;
        else if (Alpha < fDefaultAlphaOrient)
            StickAlphaOffset = fDefaultAlphaOrient - Alpha;
        else if (Alpha > fDefaultAlphaOrient + MOUSECAM_ALPHA_RETURN_STEP)
            StickAlphaOffset = -MOUSECAM_ALPHA_RETURN_STEP;
        else if (Alpha > fDefaultAlphaOrient)
            StickAlphaOffset = fDefaultAlphaOrient - Alpha;
        else
            StickAlphaOffset = 0.0f;
    }

    Beta += StickBetaOffset;
    Alpha += StickAlphaOffset;
    ClipBeta();

    if (Alpha > MaxRotationUp)
        Alpha = MaxRotationUp;
    else if (Alpha < -MaxRotationDown)
        Alpha = -MaxRotationDown;

    float fDefaultDistFromPed;
    if (Alpha > 0.0f)
        fDefaultDistFromPed = fBaseDist + fAngleDist * CMaths::Cos(MIN(Alpha * fFalloff, HALFPI));
    else
        fDefaultDistFromPed = fBaseDist + fAngleDist * CMaths::Cos(Alpha);

    if (TheCamera.m_bUseTransitionBeta)
        Beta = m_fTransitionBeta;

    if (TheCamera.GetCamDirectlyBehind())
        Beta = TheCamera.m_PedOrientForBehindOrInFront + PI;

    if (TheCamera.m_bCamDirectlyInFront)
        Beta = TheCamera.m_PedOrientForBehindOrInFront;

    if (HackPlayerOnStoppingTrain)
        Beta = TargetOrientation;

    Front =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Cos(Alpha) * CMaths::Sin(Beta), CMaths::Sin(Alpha));

    Source = vecTargetCoords - fDefaultDistFromPed * Front;
    m_cvecTargetCoorsForFudgeInter = vecTargetCoords;

    CColPoint colPoint;
    CEntity *pHitEntity = NULL;

    CWorld::pIgnoreEntity = CamTargetEntity;
    if (CWorld::ProcessLineOfSight(vecTargetCoords, Source, colPoint, pHitEntity, true, true, true, true, false, false,
                                   true, false))
    {
        float fDistColToPed = (vecTargetCoords - colPoint.GetPosition()).Magnitude();
        float fDistCamToCol = fDefaultDistFromPed - fDistColToPed;

        if (pHitEntity->GetIsTypePed() && fDistCamToCol > 0.4f)
        {
            if (CWorld::ProcessLineOfSight(colPoint.GetPosition(), Source, colPoint, pHitEntity, true, true, true, true,
                                           false, false, true, false))
            {
                fDistColToPed = (vecTargetCoords - colPoint.GetPosition()).Magnitude();
                Source = colPoint.GetPosition();
                if (fDistColToPed < 0.6f)
                    RwCameraSetNearClipPlane(Scene.camera, MAX(fDistColToPed - 0.3f, CAM_NEAR_CLIP_CLOSE));
            }
            else
            {
                RwCameraSetNearClipPlane(Scene.camera, MIN(fDistCamToCol - 0.35f, 0.9f));
            }
        }
        else
        {
            Source = colPoint.GetPosition();
            if (fDistColToPed < 0.6f)
                RwCameraSetNearClipPlane(Scene.camera, MAX(fDistColToPed - 0.3f, CAM_NEAR_CLIP_CLOSE));
        }
    }

    CWorld::pIgnoreEntity = NULL;

    int32 nCountLoop = 0;
    CVector vecTest;
    float fTanFOV = CMaths::Tan(FOV * PI / 180.0f * 0.5f);
    fTanFOV *= fTweakFOV * CDraw::GetAspectRatio();

    float fNearClip = RwCameraGetNearClipPlane(Scene.camera);
    float fNearClipWidth = fNearClip * fTanFOV;

    CEntity *pFindEntity = CWorld::TestSphereAgainstWorld(Source + fNearClip * Front, fNearClipWidth, NULL, true, true,
                                                          false, true, false, false);
    while (pFindEntity)
    {
        float fTemp1 = DotProduct(gaTempSphereColPoints[0].GetPosition() - Source, Front);
        vecTest = gaTempSphereColPoints[0].GetPosition() - Source - fTemp1 * Front;

        fTemp1 = vecTest.Magnitude() / fTanFOV;
        fTemp1 = MAX(MIN(fNearClip, fTemp1), MOUSECAM_NEAR_CLIP_MIN);

        if (fTemp1 < fNearClip)
            RwCameraSetNearClipPlane(Scene.camera, fTemp1);

        if (fTemp1 == MOUSECAM_NEAR_CLIP_MIN)
            Source = Source + 0.3f * (vecTargetCoords - Source);

        fNearClip = RwCameraGetNearClipPlane(Scene.camera);
        fNearClipWidth = fNearClip * CMaths::Tan(FOV * PI / 180.0f * 0.5f) * fTweakFOV * CDraw::GetAspectRatio();
        pFindEntity = CWorld::TestSphereAgainstWorld(Source + fNearClip * Front, fNearClipWidth, NULL, true, true,
                                                     false, true, false, false);

        if (++nCountLoop > MOUSECAM_NEAR_CLIP_MAX_TESTS)
            pFindEntity = NULL;
    }

    float fNewDistance = (vecTargetCoords - Source).Magnitude();
    if (fNewDistance < Distance)
    {
        Distance = fNewDistance;
    }
    else
    {
        float fTimeRateOfChange = CMaths::Pow(fMouseAvoidGeomReturnRate, CTimer::GetTimeStep());
        Distance = Distance * fTimeRateOfChange + fNewDistance * (1.0f - fTimeRateOfChange);

        if (fNewDistance > 0.05f)
            Source = vecTargetCoords + (Source - vecTargetCoords) * Distance / fNewDistance;

        float PlayCamDistWithCol = Distance - fRangePlayerRadius;
        if (PlayCamDistWithCol < RwCameraGetNearClipPlane(Scene.camera))
            RwCameraSetNearClipPlane(Scene.camera, MAX(PlayCamDistWithCol, MOUSECAM_NEAR_CLIP_MIN));
    }

    TheCamera.SetCamDirectlyBehind(false);
    GetVectorsReadyForRW();

    if (TheCamera.GetFadingDirection() == FADING_IN && CDraw::FadeValue > 128)
    {
        float CamDirection;
        CamDirection = CMaths::ATan2(-Front.x, Front.y);
        ((CPed *)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
        ((CPed *)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;

        TheCamera.pTargetEntity->SetHeading(CamDirection);
        TheCamera.pTargetEntity->UpdateRwMatrix();
    }
}

static TweakFloat M16_1STPERSON_SOFTLIMIT_ANG = 0.75f;

static TweakFloat M16_1STPERSON_SOFTLIMIT_MULT = 0.05f;

static TweakFloat M16_1STPERSON_ROTATETHEHELI_SPEED = 0.1f;

static TweakFloat M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE = 7.0f;

static TweakFloat fCameraNearClipMult = 0.15f;

void CCam::Process_M16_1stPerson(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                 float SpeedVarDesired)
{
    if (CamTargetEntity->GetIsTypePed())
    {
        float MaxRotationUp = 1.04719758f;
        float MaxRotationDown = 1.49225652f;
        float StickBetaOffset = 0.0f;
        float StickAlphaOffset = 0.0f;
        float HeightToNose = 0.1f;
        float DistBack = 0.3f;

        static bool FailedTestTwelveFramesAgo;
        static float TargetFOV;

        bool bAttachedToEntity = false;

        if (((CPed *)CamTargetEntity)->IsPlayer() && ((CPed *)CamTargetEntity)->m_pAttachToEntity)
            bAttachedToEntity = true;

        CVector TargetCoors = ThisCamsTarget;

        if (ResetStatics)
        {
            if (CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD || ((CPed *)CamTargetEntity)->GetWeaponLockOnTarget() ||
                bAttachedToEntity)
            {
                if (bAttachedToEntity)
                    Beta = CTheScripts::fCameraHeadingWhenPlayerIsAttached;
                else
                    Beta = ((CPed *)CamTargetEntity)->m_fCurrentHeading - HALFPI;

                Alpha = 0.0f;
            }

            m_fInitialPlayerOrientation = ((CPed *)CamTargetEntity)->m_fCurrentHeading - HALFPI;
            ResetStatics = false;
            FailedTestTwelveFramesAgo = false;
            m_bCollisionChecksOn = true;
            FOVSpeed = 0.0f;
            TargetFOV = FOV;
            AlphaSpeed = 0.0f;
            BetaSpeed = 0.0f;
        }

        if (Mode == MODE_SNIPER || Mode == MODE_CAMERA)
        {
            bool SniperJustMovedByMouseWheel = false;

            int MsZoomIn = ControlsManager.GetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_IN);
            int MsZoomOut = ControlsManager.GetMouseButtonAssociatedWithAction(PED_SNIPER_ZOOM_OUT);

            if ((CPad::GetPad(0)->GetAmountWheelMoved() > 0.0f && MsZoomOut == WHEEL_MS_UP) ||
                (CPad::GetPad(0)->GetAmountWheelMoved() < 0.0f && MsZoomOut == WHEEL_MS_DOWN))
            {
                // clang-format off: the sum on one line, for the rows
                TargetFOV *=
                    ((CMaths::Abs(CPad::GetPad(0)->GetAmountWheelMoved()) * M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE + 10000.0f) /
                     10000.0f);
                // clang-format on
                SniperJustMovedByMouseWheel = true;
            }
            else if ((CPad::GetPad(0)->GetAmountWheelMoved() > 0.0f && MsZoomIn == WHEEL_MS_UP) ||
                     (CPad::GetPad(0)->GetAmountWheelMoved() < 0.0f && MsZoomIn == WHEEL_MS_DOWN))
            {
                // clang-format off: the sum on one line, for the rows
                TargetFOV /=
                    ((CMaths::Abs(CPad::GetPad(0)->GetAmountWheelMoved()) * M16_1STPERSON_MOUSEWHEEL_ZOOM_RATE + 10000.0f) /
                     10000.0f);
                // clang-format on
                SniperJustMovedByMouseWheel = true;
            }

            bool bZoomOut = CPad::GetPad(0)->SniperZoomOut();
            bool bZoomIn = CPad::GetPad(0)->SniperZoomIn();

            if (!SniperJustMovedByMouseWheel && bZoomOut)
            {
                FOV *= (10000.0f + 255.0f * CTimer::GetTimeStep()) / 10000.0f;
                FOVSpeed = 0.0f;
                TargetFOV = FOV;
            }
            else if (!SniperJustMovedByMouseWheel && bZoomIn)
            {
                FOV /= (10000.0f + 255.0f * CTimer::GetTimeStep()) / 10000.0f;
                FOVSpeed = 0.0f;
                TargetFOV = FOV;
            }
            else
            {
                if (CMaths::Abs(TargetFOV - FOV) > 0.5f)
                    WellBufferMe(TargetFOV, &FOV, &FOVSpeed, 0.5f, 0.25f, false);
                else
                    FOVSpeed = 0.0f;
            }

            FOV = CMaths::Max(CMaths::Min(FOV, CAM_DEFAULT_FOV), Mode == MODE_CAMERA ? 3.0f : 12.0f);
            TheCamera.SetMotionBlur(180, 255, 180, 120, 1);
        }
        else
        {
            FOV = CAM_DEFAULT_FOV;
        }

        if (bAttachedToEntity && CTheScripts::fCameraHeadingStepWhenPlayerIsAttached > 0.0f)
        {
            float fDiff = Beta - CTheScripts::fCameraHeadingWhenPlayerIsAttached;

            if (fDiff < 0.0f)
                fDiff += TWOPI;

            float fDiff2 = TWOPI - fDiff;

            if (fDiff < CTheScripts::fCameraHeadingStepWhenPlayerIsAttached ||
                fDiff2 < CTheScripts::fCameraHeadingStepWhenPlayerIsAttached)
            {
                Beta = CTheScripts::fCameraHeadingWhenPlayerIsAttached;
                CTheScripts::fCameraHeadingStepWhenPlayerIsAttached = 0.0f;
            }
            else
            {
                Beta += fDiff > fDiff2 ? CTheScripts::fCameraHeadingStepWhenPlayerIsAttached
                                       : -CTheScripts::fCameraHeadingStepWhenPlayerIsAttached;
            }
        }

        float fStickX = 0.0f;
        float fStickY = 0.0f;

        bool bUsingMouseOrTouch = false;

        RwV2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();

        CVector2D vecTouch(0.0f, 0.0f);

        if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_LOOK, &vecTouch, 1))
            {
                fStickX = vecTouch.x * -0.5f;
                fStickY = vecTouch.y * -0.5f;
                bUsingMouseOrTouch = true;
            }
        }
        else if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1))
            {
                if (CHID::IsPressed(HID_MAPPING_PED_MOVE_X, NULL) || CHID::IsPressed(HID_MAPPING_PED_MOVE_Y, NULL))
                {
                    fStickX = -vecTouch.x * (MobileSettings::Get(MS_JoypadLookX) / 100.0f + 0.3f);
                    fStickY = -vecTouch.y * (MobileSettings::Get(MS_JoypadLookY) / 100.0f + 0.3f);
                }
            }

            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_LOOK, &vecTouch, 1))
            {
                if (CHID::IsPressed(HID_MAPPING_LOOK_X, NULL) || CHID::IsPressed(HID_MAPPING_LOOK_Y, NULL))
                {
                    fStickX = -vecTouch.x * (MobileSettings::Get(MS_JoypadLookX) / 100.0f + 0.3f);
                    fStickY = -vecTouch.y * (MobileSettings::Get(MS_JoypadLookY) / 100.0f + 0.3f);
                }
            }
        }
        else if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        {
            bUsingMouseOrTouch = true;

            fStickX = -vecMouseMovement.x;
            fStickY = -vecMouseMovement.y;

            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1))
            {
                fStickX = vecTouch.x * CAM_TOUCH_STICK_SCALE;
                fStickY = vecTouch.y * CAM_TOUCH_STICK_SCALE;
            }

            if (CPad::GetPad(0)->IsDisabled() || CPad::GetPad(0)->JustOutOfFrontEnd || CTimer::GetTimeStep() <= 0.0f)
            {
                fStickX = 0.0f;
                fStickY = 0.0f;
            }
        }

        if (MobileSettings::Get(MS_InvertLook))
        {
            fStickY = -fStickY;
        }

        if (bUsingMouseOrTouch)
        {
            float fSensitivityX = 0.0025f;
            float fSensitivityY = 0.0015f;

            if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
            {
                fSensitivityX = 0.0005f + MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.008f;
                fSensitivityY = 0.0005f + MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.006f;
            }

            StickBetaOffset = fStickX * fSensitivityX * (FOV / CAM_STICK_FOV);
            StickAlphaOffset = fSensitivityY * fStickY * (FOV / CAM_STICK_FOV);

            AlphaSpeed = 0.0f;
            BetaSpeed = 0.0f;
        }
        else
        {
            if (bAttachedToEntity)
            {
                StickBetaOffset = fStickX / 128.0f;
                StickBetaOffset = StickBetaOffset * CMaths::Abs(StickBetaOffset) * (0.04f * (FOV / CAM_STICK_FOV)) *
                                  CTimer::GetTimeStep();
                StickAlphaOffset = fStickY / 128.0f;
                StickAlphaOffset = StickAlphaOffset * CMaths::Abs(StickAlphaOffset) *
                                   (0.034285713f * (FOV / CAM_STICK_FOV)) * CTimer::GetTimeStep();
            }
            else
            {
                float fSensitivityX = 0.00015f + MobileSettings::Get(MS_JoypadLookX) / 100.0f * 0.001f;
                float fSensitivityY = 0.00015f + MobileSettings::Get(MS_JoypadLookY) / 100.0f * 0.00075;

                StickBetaOffset = fSensitivityX * fStickX * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
                StickAlphaOffset = fSensitivityY * fStickY * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
            }

            static float M16_1STPERSON_STICK_RATE_UP = 0.8f;
            static float M16_1STPERSON_STICK_RATE_DOWN = 0.5f;

            float fRate = M16_1STPERSON_STICK_RATE_UP;

            if (CMaths::Abs(fStickX) < 2.0f && CMaths::Abs(fStickY) < 2.0f)
                fRate = M16_1STPERSON_STICK_RATE_DOWN;

            fRate = CMaths::Pow(fRate, CTimer::GetTimeStep());

            StickBetaOffset = BetaSpeed = fRate * BetaSpeed + StickBetaOffset * (1.0f - fRate);
            StickAlphaOffset = AlphaSpeed = StickAlphaOffset * (1.0f - fRate) + fRate * AlphaSpeed;
        }

        Beta += StickBetaOffset;
        Alpha += StickAlphaOffset;
        ClipBeta();

        if (m_nCamBumpedTime > 0)
        {
            float fAngTime = (CTimer::GetTimeInMilliseconds() - m_nCamBumpedTime) / (float)CAM_BUMPED_SWING_PERIOD;
            fAngTime = CMaths::Cos(fAngTime * TWOPI);
            Beta += fAngTime * CAM_BUMPED_MOVE_MULT * m_fCamBumpedHorz;
            Alpha += fAngTime * CAM_BUMPED_MOVE_MULT * m_fCamBumpedVert;

            m_fCamBumpedHorz *= CMaths::Pow(CAM_BUMPED_DAMP_RATE, CTimer::GetTimeStep());
            m_fCamBumpedVert *= CMaths::Pow(CAM_BUMPED_DAMP_RATE, CTimer::GetTimeStep());

            if (CTimer::GetTimeInMilliseconds() > m_nCamBumpedTime + CAM_BUMPED_END_TIME)
                m_nCamBumpedTime = 0;
        }

        if (((CPed *)CamTargetEntity)->m_nPedFlags.bIsDucking)
            DistBack = 0.8f;

        if (bAttachedToEntity)
        {
            CPlayerPed *pPlayerPed = (CPlayerPed *)CamTargetEntity;
            float fCentreAlpha, fCentreBeta;
            switch (pPlayerPed->m_nAttachLookDirn)
            {
            case 1:
                fCentreAlpha =
                    CMaths::ASin(MAX(-1.0f, MIN(1.0f, -pPlayerPed->m_pAttachToEntity->GetMatrix().GetRight().z)));
                fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading();
                break;
            case 2:
                fCentreAlpha =
                    CMaths::ASin(MAX(-1.0f, MIN(1.0f, -pPlayerPed->m_pAttachToEntity->GetMatrix().GetForward().z)));
                fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading() + HALFPI;
                break;
            case 3:
                fCentreAlpha =
                    CMaths::ASin(MAX(-1.0f, MIN(1.0f, pPlayerPed->m_pAttachToEntity->GetMatrix().GetRight().z)));
                fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading() - PI;
                break;
            default:
                fCentreAlpha =
                    CMaths::ASin(MAX(-1.0f, MIN(1.0f, pPlayerPed->m_pAttachToEntity->GetMatrix().GetForward().z)));
                fCentreBeta = pPlayerPed->m_pAttachToEntity->GetHeading() - HALFPI;
                break;
            }

            pPlayerPed->PositionAttachedPed();
            pPlayerPed->UpdateRwMatrix();
            pPlayerPed->UpdateRwFrame();
            pPlayerPed->UpdateRpHAnim();

            CVector posn(0.0f, 0.0f, 0.0f);

            if (pPlayerPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                ((CVehicle *)pPlayerPed->m_pAttachToEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                DistBack = HeightToNose = 0.0f;
                ((CPed *)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);
                MaxRotationDown = MaxRotationUp = pPlayerPed->m_fAttachVerticalLimit;
            }
            else
            {
                ((CPed *)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);
            }

            Source = posn;
            Source += HeightToNose * CamTargetEntity->GetMatrix().GetUp();
            Source -= DistBack * CamTargetEntity->GetMatrix().GetForward();

            float fSoftMoveRate = CTimer::GetTimeStep() * M16_1STPERSON_SOFTLIMIT_MULT;
            float fSoftLimitAngle = pPlayerPed->m_fAttachHeadingLimit * M16_1STPERSON_SOFTLIMIT_ANG;
            float fSoftLimitRange = pPlayerPed->m_fAttachHeadingLimit * (1.0f - M16_1STPERSON_SOFTLIMIT_ANG);

            if (fCentreBeta - Beta > PI)
                fCentreBeta -= TWOPI;
            else if (fCentreBeta - Beta < -PI)
                fCentreBeta += TWOPI;

            CHeli *pHeli = NULL;
            if (pPlayerPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                ((CVehicle *)pPlayerPed->m_pAttachToEntity)->GetVehicleType() == VEHICLE_TYPE_HELI)
                pHeli = (CHeli *)pPlayerPed->m_pAttachToEntity;

            float fTargetDiff = fCentreBeta - Beta;
            if (fTargetDiff > fSoftLimitAngle)
            {
                fTargetDiff -= fSoftLimitAngle;
                fSoftMoveRate *= CMaths::Abs(fTargetDiff);
                if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftMoveRate)
                    fSoftMoveRate = CMaths::Abs(fTargetDiff) - fSoftLimitRange;

                if (pHeli && pHeli->HeliRequestedOrientation > 0.0f)
                    pHeli->SetHeliOrientation(pHeli->HeliRequestedOrientation -
                                              fTargetDiff * M16_1STPERSON_ROTATETHEHELI_SPEED * CTimer::GetTimeStep());
            }
            else if (fTargetDiff < -fSoftLimitAngle)
            {
                fTargetDiff += fSoftLimitAngle;
                fSoftMoveRate *= CMaths::Abs(fTargetDiff);
                if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftMoveRate)
                    fSoftMoveRate = CMaths::Abs(fTargetDiff) - fSoftLimitRange;

                if (pHeli && pHeli->HeliRequestedOrientation > 0.0f)
                    pHeli->SetHeliOrientation(pHeli->HeliRequestedOrientation -
                                              fTargetDiff * M16_1STPERSON_ROTATETHEHELI_SPEED * CTimer::GetTimeStep());
            }
            else
                fTargetDiff = 0.0f;

            if (fTargetDiff != 0.0f)
                Beta += fTargetDiff < 0.0f ? -fSoftMoveRate : fSoftMoveRate;

            fSoftMoveRate = CTimer::GetTimeStep() * M16_1STPERSON_SOFTLIMIT_MULT;
            fSoftLimitAngle = MaxRotationUp * M16_1STPERSON_SOFTLIMIT_ANG;
            fSoftLimitRange = MaxRotationUp * (1.0f - M16_1STPERSON_SOFTLIMIT_ANG);

            if (Alpha > fCentreAlpha + fSoftLimitAngle)
            {
                fTargetDiff = fCentreAlpha - Alpha;
                if (fTargetDiff < -fSoftLimitAngle)
                {
                    fTargetDiff += fSoftLimitAngle;
                    fSoftMoveRate *= CMaths::Abs(fTargetDiff);
                    if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftMoveRate)
                        fSoftMoveRate = CMaths::Abs(fTargetDiff) - fSoftLimitRange;
                    Alpha -= fSoftMoveRate;
                }
            }

            fSoftMoveRate = CTimer::GetTimeStep() * M16_1STPERSON_SOFTLIMIT_MULT;
            fSoftLimitAngle = MaxRotationDown * M16_1STPERSON_SOFTLIMIT_ANG;
            fSoftLimitRange = MaxRotationDown * (1.0f - M16_1STPERSON_SOFTLIMIT_ANG);

            if (Alpha < fCentreAlpha - fSoftLimitAngle)
            {
                fTargetDiff = fCentreAlpha - Alpha;
                if (fTargetDiff > fSoftLimitAngle)
                {
                    fTargetDiff -= fSoftLimitAngle;
                    fSoftMoveRate *= CMaths::Abs(fTargetDiff);
                    if (CMaths::Abs(fTargetDiff) > fSoftLimitRange + fSoftMoveRate)
                        fSoftMoveRate = CMaths::Abs(fTargetDiff) - fSoftLimitRange;
                    Alpha += fSoftMoveRate;
                }
            }
        }
        else
        {
            if (Alpha > MaxRotationUp)
                Alpha = MaxRotationUp;
            else if (Alpha < -MaxRotationDown)
                Alpha = -MaxRotationDown;

            CamTargetEntity->UpdateRwMatrix();
            CamTargetEntity->UpdateRwFrame();
            CamTargetEntity->UpdateRpHAnim();

            CVector posn(0.0f, 0.0f, 0.0f);
            ((CPed *)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);

            Source = posn;
            Source.z += HeightToNose;

            if (((CPed *)CamTargetEntity)->m_nPedFlags.bIsDucking)
            {
                Source.x -= fDuckingBackOffset * CamTargetEntity->GetMatrix().GetForward().x;
                Source.y -= fDuckingBackOffset * CamTargetEntity->GetMatrix().GetForward().y;
                Source.x -= fDuckingRightOffset * CamTargetEntity->GetMatrix().GetRight().x;
                Source.y -= fDuckingRightOffset * CamTargetEntity->GetMatrix().GetRight().y;
            }
            else
            {
                Source.x -= DistBack * CamTargetEntity->GetMatrix().GetForward().x;
                Source.y -= DistBack * CamTargetEntity->GetMatrix().GetForward().y;
            }
        }

        static float alphaLimHeliCam = 1.2f;

        if (Alpha < -alphaLimHeliCam)
            Alpha = -alphaLimHeliCam;
        else if (Alpha > alphaLimHeliCam)
            Alpha = alphaLimHeliCam;

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha),
                        CMaths::Sin(Alpha));
        TargetCoors = Source + 3.0f * Front;
        Source += 0.4f * Front;

        if (m_bCollisionChecksOn)
        {
            if (!CWorld::GetIsLineOfSightClear(TargetCoors, Source, true, true, false, true, false, true, true))
            {
                RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_DEFAULT);
                FailedTestTwelveFramesAgo = true;
            }
            else
            {
                CVector TestTarget;
                TestTarget =
                    Source + 3.0f * CVector(CMaths::Cos(Beta + 0.610865295f) * CMaths::Cos(Alpha - 0.34906587f),
                                            CMaths::Sin(Beta + 0.610865295f) * CMaths::Cos(Alpha - 0.34906587f),
                                            CMaths::Sin(Alpha - 0.34906587f));
                if (!CWorld::GetIsLineOfSightClear(TestTarget, Source, true, true, false, true, false, true, true))
                {
                    RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_DEFAULT);
                    FailedTestTwelveFramesAgo = true;
                }
                else
                {
                    TestTarget =
                        Source + 3.0f * CVector(CMaths::Cos(Beta - 0.610865295f) * CMaths::Cos(Alpha - 0.34906587f),
                                                CMaths::Sin(Beta - 0.610865295f) * CMaths::Cos(Alpha - 0.34906587f),
                                                CMaths::Sin(Alpha - 0.34906587f));
                    if (!CWorld::GetIsLineOfSightClear(TestTarget, Source, true, true, false, true, false, true, true))
                    {
                        RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_DEFAULT);
                        FailedTestTwelveFramesAgo = true;
                    }
                    else
                        FailedTestTwelveFramesAgo = false;
                }
            }
        }

        if (!FailedTestTwelveFramesAgo)
        {
            if (Mode == MODE_CAMERA)
            {
                float fNearClipScale = 1.0f + (15.0f - MIN(FOV, 15.0f)) * fCameraNearClipMult;
                RwCameraSetNearClipPlane(Scene.camera, fNearClipScale * 0.3f);
            }
        }

        Source -= 0.4f * Front;

        GetVectorsReadyForRW();

        float CamDirection = CMaths::ATan2(-Front.x, Front.y);
        ((CPed *)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
        ((CPed *)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;
    }
}

// The original tests the 31-bit m_LastHSMissileLOSTime as `== 0` and stores `now > 1` into it (it tests the field's
// low 31 bits for zero and stores 0 or 1), as CVehicle::ScanAndMarkTargetForHeatSeekingMissile does with CPlane's
// copy: kept as the binary has it, though it looks like a slip for the plain time; the exact spelling is unconfirmed.
void CCam::Process_Rocket(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired,
                          bool bHeatSeeking)
{
    if (CamTargetEntity->GetIsTypePed())
    {
        FOV = CAM_DEFAULT_FOV;
        static bool FailedTestTwelveFramesAgo = false;

        if (ResetStatics)
        {
            // on the keyboard with a lock-on target, keep the angles
            if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD &&
                ((CPed *)CamTargetEntity)->GetWeaponLockOnTarget() == NULL)
            {
            }
            else
            {
                Beta = ((CPed *)CamTargetEntity)->m_fCurrentHeading - HALFPI;
                Alpha = 0.0f;
            }

            m_fInitialPlayerOrientation = Beta;
            ResetStatics = false;

            m_bCollisionChecksOn = true;
        }

        ((CPed *)CamTargetEntity)->UpdateRwMatrix();
        ((CPed *)CamTargetEntity)->UpdateRwFrame();
        ((CPed *)CamTargetEntity)->UpdateRpHAnim();

        CVector posn;
        ((CPed *)CamTargetEntity)->GetBonePosition(posn, BONETAG_HEAD, true);

        Source = posn;
        Source.z += 0.1f;

        CVector2D vecTouch(0.0f, 0.0f);

        float StickBetaOffset = 0.0f;
        float StickAlphaOffset = 0.0f;

        if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_LOOK, &vecTouch, 1))
            {
                float fStickX = vecTouch.x * -0.001f;
                float fStickY = vecTouch.y * -0.0007f;

                if (MobileSettings::Get(MS_InvertLook))
                    fStickY = -fStickY;

                StickBetaOffset = fStickX * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
                StickAlphaOffset = fStickY * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
            }
        }
        else if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
        {
            float fStickX = 0.0f;
            float fStickY = 0.0f;

            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_LOOK, &vecTouch, 1))
            {
                fStickX = -vecTouch.x;
                fStickY = -vecTouch.y;
            }

            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1))
            {
                fStickX = -vecTouch.x;
                fStickY = -vecTouch.y;
            }

            if (MobileSettings::Get(MS_InvertLook))
                fStickY = -fStickY;

            float fSensitivityX = MobileSettings::Get(MS_JoypadLookX) / 100.0f * 0.0004f + 0.0002f;
            float fSensitivityY = MobileSettings::Get(MS_JoypadLookY) / 100.0f * 0.0003f + 0.0002f;

            StickBetaOffset = fStickX * fSensitivityX * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
            StickAlphaOffset = fStickY * fSensitivityY * (FOV / CAM_STICK_FOV) * CTimer::GetTimeStep();
        }
        else if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        {
            RwV2d vecMouseMovement = CPad::GetPad(0)->GetAmountMouseMoved();

            float fStickX = -vecMouseMovement.x;
            float fStickY = -vecMouseMovement.y;

            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1))
            {
                fStickX = vecTouch.x * CAM_TOUCH_STICK_SCALE;
                fStickY = vecTouch.y * CAM_TOUCH_STICK_SCALE;
            }

            if (MobileSettings::Get(MS_InvertLook))
                fStickY = -fStickY;

#ifdef GTASA_WINDOWS
            float fSensitivityX = MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.0040f + 0.0005f;
            float fSensitivityY = MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.0040f + 0.0005f;
#else
            float fSensitivityX = MobileSettings::Get(MS_MouseSensitivityX) / 100.0f * 0.01f + 0.0005f;
            float fSensitivityY = MobileSettings::Get(MS_MouseSensitivityY) / 100.0f * 0.0075 + 0.0005f;
#endif

            StickBetaOffset = fStickX * fSensitivityX * (FOV / CAM_STICK_FOV);
            StickAlphaOffset = fStickY * fSensitivityY * (FOV / CAM_STICK_FOV);
        }

        Beta += StickBetaOffset;
        Alpha += StickAlphaOffset;
        ClipBeta();

        float MaxRotationUp = 60.0f * PI / 180.0f;
        float MaxRotationDown = 89.5f * PI / 180.0f;

        if (Alpha > MaxRotationUp)
            Alpha = MaxRotationUp;
        else if (Alpha < -MaxRotationDown)
            Alpha = -MaxRotationDown;

        Front = CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Cos(Alpha) * CMaths::Sin(Beta),
                        CMaths::Sin(Alpha));

        GetVectorsReadyForRW();

        float CamDirection;
        CamDirection = CGeneral::GetATanOfXY(Front.x, Front.y) - HALFPI;
        ((CPed *)TheCamera.pTargetEntity)->m_fCurrentHeading = CamDirection;
        ((CPed *)TheCamera.pTargetEntity)->m_fDesiredHeading = CamDirection;

        if (bHeatSeeking)
        {
            CPlayerPed *pPlayerPed = FindPlayerPed(-1);

            CPlayerPedData *pPlayerPedData = pPlayerPed->GetPlayerData();

            if (pPlayerPedData->m_FireHSMissilePressedTime == 0)
                pPlayerPedData->m_FireHSMissilePressedTime = CTimer::GetTimeInMilliseconds();

            CEntity *pTargetEntity = CWeapon::PickTargetForHeatSeekingMissile(Source, Front, 1.2f, pPlayerPed, false,
                                                                              pPlayerPedData->m_LastHSMissileTarget);

            bool bLOS;

            if (pTargetEntity && CTimer::GetTimeInMilliseconds() - (pPlayerPedData->m_LastHSMissileLOSTime == 0) > 1000)
            {
                pPlayerPedData->m_LastHSMissileLOSTime = CTimer::GetTimeInMilliseconds() > 1;

                bool bThisUsesCollision = pPlayerPed->m_nFlags.bUsesCollision;
                bool bTargetUsesCollision = pTargetEntity->m_nFlags.bUsesCollision;

                pPlayerPed->m_nFlags.bUsesCollision = false;
                pTargetEntity->m_nFlags.bUsesCollision = false;

                bLOS = CWorld::GetIsLineOfSightClear(pPlayerPed->GetPosition(), pTargetEntity->GetPosition(), true,
                                                     true, false, true, false, true, false);

                pPlayerPed->m_nFlags.bUsesCollision = bThisUsesCollision;
                pTargetEntity->m_nFlags.bUsesCollision = bTargetUsesCollision;

                pPlayerPedData->m_bLastHSMissileLOS = bLOS;
            }
            else
                bLOS = pPlayerPedData->m_bLastHSMissileLOS;

            if (!bLOS)
                pTargetEntity = NULL;

            if (!pTargetEntity || pTargetEntity != pPlayerPedData->m_LastHSMissileTarget)
                pPlayerPedData->m_FireHSMissilePressedTime = CTimer::GetTimeInMilliseconds();

            if (pTargetEntity)
                CWeaponEffects::MarkTarget(0, pTargetEntity->GetPosition(), 255, 255, 255, 100, 1.3f, TARGET_FLIGHT);

            uint32 delta_ms = CTimer::GetTimeInMilliseconds() - pPlayerPedData->m_FireHSMissilePressedTime;
            if (delta_ms > 1500)
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 0;
                gCrossHair[0].m_blue = 0;
                gCrossHair[0].clearTargetTimer = 0;
                gCrossHair[0].m_bLockedOn = true;
            }
            else
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 255;
                gCrossHair[0].m_blue = 255;
                gCrossHair[0].clearTargetTimer = 0;
                gCrossHair[0].m_bLockedOn = false;
            }

            pPlayerPedData->m_LastHSMissileTarget = pTargetEntity;
        }
    }

    static float rocketNearClip = 0.15f;
    RwCameraSetNearClipPlane(Scene.camera, rocketNearClip);
}

float fWheelCamCarXOffset = 0.33f;

float fWheelCamBikeXOffset = 0.2f;

CVector vecWheelCamBoatOffset(-0.5f, -0.8f, 0.3f);

CVector vecWheelCamBoatOffsetAlt(0.2f, -0.2f, -0.3f);

bool CCam::Process_WheelCam(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                            float SpeedVarDesired)
{
    CVector TempRight, TempUp, ColBoxOffset;
    float Angle = 0.0f;
    FOV = CAM_DEFAULT_FOV;
    if (CamTargetEntity->GetIsTypePed())
    {
        Source = Multiply3x3(CamTargetEntity->GetMatrix(), CVector(-0.3f, -0.5f, 0.1f));

        Source += CamTargetEntity->GetPosition();

        Front = CVector(1.0f, 0.0f, 0.0f);
    }
    else
    {
        ColBoxOffset = CamTargetEntity->GetColModel().GetBoundBoxMin();
        ColBoxOffset.x -= fWheelCamCarXOffset;
        ColBoxOffset.y = -2.3f;
        ColBoxOffset.z = 0.3f;

        Source = CamTargetEntity->GetMatrix() * ColBoxOffset;
        Front = CamTargetEntity->GetMatrix().GetForward();
    }

    if (CamTargetEntity->GetIsTypeVehicle() && (((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_HELI ||
                                                ((CVehicle *)CamTargetEntity)->GetVehicleAppearance() == APR_PLANE))
    {
        TempRight = CamTargetEntity->GetMatrix().GetRight();
        TempUp = CamTargetEntity->GetMatrix().GetUp();

        ColBoxOffset.x = -1.55f;
        Source = CamTargetEntity->GetMatrix() * ColBoxOffset;
    }
    else if (CamTargetEntity->GetIsTypeVehicle() &&
             ((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
    {
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(Front, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, Front);
        TempUp.Normalise();

        CVector vecBoatFwdTemp(0.0f, 0.0f, 0.0f);
        if (((CVehicle *)CamTargetEntity)->pDriver)
        {
            ((CVehicle *)CamTargetEntity)->pDriver->GetBonePosition(vecBoatFwdTemp, BONETAG_HEAD, true);
            vecBoatFwdTemp += ((CVehicle *)CamTargetEntity)->m_vecMoveSpeed * CTimer::GetTimeStep();
            vecBoatFwdTemp += vecWheelCamBoatOffset.x * TempRight;
            vecBoatFwdTemp += vecWheelCamBoatOffset.y * CamTargetEntity->GetMatrix().GetForward();
            vecBoatFwdTemp.z += vecWheelCamBoatOffset.z;

            if (CamTargetEntity->GetModelIndex() == MODEL_PREDATOR)
            {
                static float gThisCameraSucks1 = 0.0f;
                static float gThisCameraSucks2 = 0.0f;
                vecBoatFwdTemp += vecWheelCamBoatOffsetAlt.x * TempRight;
                vecBoatFwdTemp += vecWheelCamBoatOffsetAlt.y * (CamTargetEntity->GetMatrix().GetForward() * -1.0f);
                vecBoatFwdTemp.z += vecWheelCamBoatOffsetAlt.z;
            }

            Source = vecBoatFwdTemp;
        }
        else
            Source.z += 2.0f * vecWheelCamBoatOffset.z;
    }
    else if (CamTargetEntity->GetIsTypeVehicle() &&
             ((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        TempRight = CamTargetEntity->GetMatrix().GetRight();
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        Front = CrossProduct(Up, TempRight);
        Front.Normalise();

        ColBoxOffset.x += fWheelCamCarXOffset - fWheelCamBikeXOffset;
        Source = CamTargetEntity->GetPosition();
        Source += CamTargetEntity->GetMatrix().GetRight() * ColBoxOffset.x;
        Source += Front * ColBoxOffset.y;
        Source += Up * ColBoxOffset.z;
    }
    else if (CamTargetEntity->GetIsTypeVehicle() &&
             ((CVehicle *)CamTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
    {
        bool bTrainInReverse = DotProduct(((CVehicle *)CamTargetEntity)->m_vecMoveSpeed, Front) < 0.0f;

        if (bTrainInReverse)
            Front = -Front;

        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(Front, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, Front);
        TempUp.Normalise();
    }
    else
    {
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(Front, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, Front);
        TempUp.Normalise();
    }

    float fCamWaterLevel = 0.0f;
    if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL))
    {
        if (Source.z < fCamWaterLevel - 0.3f)
        {
            float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() +
                                                 CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                 CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
            if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
            {
                fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag,
                                        CTimeCycle::GetWaterGreen() * fWaterColourMag,
                                        CTimeCycle::GetWaterBlue() * fWaterColourMag, BOAT_UNDERWATER_CAM_BLUR, 2);
            }
            else
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(),
                                        CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
        }
    }

    Angle = CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1FFFF) * (TWOPI / 0x20000)) * 0.4f;
    Up = TempUp * CMaths::Cos(Angle) + TempRight * CMaths::Sin(Angle);

    Up.Normalise();
    Front.Normalise();

    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    bool bReturnOk = true;

    CWorld::pIgnoreEntity = CamTargetEntity;
    if (CWorld::ProcessLineOfSight(Source, CamTargetEntity->GetPosition(), colPoint, pHitEntity, true, false, false,
                                   true, false, false, true, false))
        bReturnOk = false;

    CWorld::pIgnoreEntity = NULL;

    return bReturnOk;
}

void CCam::Process_AttachedCam()
{
    CVector TempLookAt, TempRight, TempUp;
    FOV = CAM_DEFAULT_FOV;
    float tiltAngle = TheCamera.m_fAttachedCamAngle * PI / 180.0f;

    CVector debugSource, debugFront, debugUp;

    Source = Multiply3x3(TheCamera.pAttachedEntity->GetMatrix(), TheCamera.m_vecAttachedCamOffset);

    Source += TheCamera.pAttachedEntity->GetPosition();

    if (TheCamera.m_bLookingAtVector)
    {
        Front = Multiply3x3(TheCamera.pAttachedEntity->GetMatrix(), TheCamera.m_vecAttachedCamLookAt);

        Front += TheCamera.pAttachedEntity->GetPosition();
        Front -= Source;
    }
    else
    {
        Front = TheCamera.pTargetEntity->GetPosition() - Source;
    }

    Front.Normalise();

    TempUp = CVector(0.0f, 0.0f, 1.0f);
    TempRight = CrossProduct(Front, TempUp);
    TempRight.Normalise();
    TempUp = CrossProduct(TempRight, Front);
    TempUp.Normalise();

    float fCamWaterLevel = 0.0f;
    if (CWaterLevel::GetWaterLevel(Source.x, Source.y, Source.z, &fCamWaterLevel, true, NULL))
    {
        if (Source.z < fCamWaterLevel - 0.3f)
        {
            float fWaterColourMag = CMaths::Sqrt(CTimeCycle::GetWaterRed() * CTimeCycle::GetWaterRed() +
                                                 CTimeCycle::GetWaterGreen() * CTimeCycle::GetWaterGreen() +
                                                 CTimeCycle::GetWaterBlue() * CTimeCycle::GetWaterBlue());
            if (fWaterColourMag > BOAT_UNDERWATER_CAM_COLORMAG_LIMIT)
            {
                fWaterColourMag = BOAT_UNDERWATER_CAM_COLORMAG_LIMIT / fWaterColourMag;
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed() * fWaterColourMag,
                                        CTimeCycle::GetWaterGreen() * fWaterColourMag,
                                        CTimeCycle::GetWaterBlue() * fWaterColourMag, BOAT_UNDERWATER_CAM_BLUR, 2);
            }
            else
                TheCamera.SetMotionBlur(CTimeCycle::GetWaterRed(), CTimeCycle::GetWaterGreen(),
                                        CTimeCycle::GetWaterBlue(), BOAT_UNDERWATER_CAM_BLUR, 2);
        }
    }

    Up = TempUp * CMaths::Cos(tiltAngle) + TempRight * CMaths::Sin(tiltAngle);

    CWorld::pIgnoreEntity = NULL;
}

// the arrest camera's shots (nUsingWhichCamera, aTryArrestCamList): the DWARF's enum (camera.cpp:6978)
enum eArrestCam
{
    ARRESTCAM_NONE,
    ARRESTCAM_DW,
    ARRESTCAM_OVERSHOULDER,
    ARRESTCAM_ALONGGROUND,
    ARRESTCAM_ALONGGROUND_RIGHT,
    ARRESTCAM_ALONGGROUND_RIGHT_UP,
    ARRESTCAM_ALONGGROUND_LEFT,
    ARRESTCAM_ALONGGROUND_LEFT_UP,
    ARRESTCAM_FROMLAMPPOST,
};

int32 nUsingWhichCamera;

CPed *pStoredCopPed;

float ARRESTCAM_ROTATION_SPEED = 0.1f;

float ARRESTCAM_ROTATION_UP = 0.05f;

float ARRESTCAM_S_ROTATION_UP = 0.1f;

float ARRESTDIST_ALONG_GROUND = 5.0f;

float ARRESTDIST_SIDE_GROUND = 10.0f;

float ARRESTDIST_ABOVE_GROUND = 0.7f;

float ARRESTCAM_LAMPPOST_ROTATEDIST = 10.0f;

float ARRESTCAM_LAMPPOST_TRANSLATE = 0.1f;

static float gTimeDWBustedCamStarted;

bool CCam::ProcessDWBustedCam1(CPed *pHandyCopPointer, bool bIsFirstTime)
{
    if (bIsFirstTime && CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.65f)
        return false;

    if (!TheCamera.pTargetEntity->GetIsTypePed())
        return false;

    if (pHandyCopPointer && TheCamera.pTargetEntity)
    {
        static float gTimeToStartDWBustedMotion = 0.0f;
        static float gTimeToApplyMotion = 1000.0f;
        float time = CTimer::GetTimeInMilliseconds();
        float timeExpired = time - gTimeDWBustedCamStarted;
        float timeInMotion = timeExpired - gTimeToStartDWBustedMotion;

        {
            float t = timeInMotion / gTimeToApplyMotion;
            if (t > 1.0f)
                t = 1.0f;
            else if (t < 0.0f)
                t = 0.0f;

            static bool bKickOffBustedText = false;
            if (t >= 1.0f && bKickOffBustedText)
                bKickOffBustedText = false;
            else
                bKickOffBustedText = true;

            static CVector offsetLookAt2(0.0f, 0.0f, 0.0f);
            static CVector offsetPosAt2(0.0f, 0.0f, -0.5f);
            static float bustedDWFOV2 = 100.0f;
            static float bustedDWFOV2target = 100.0f;
            static float headZOff = -0.06f;

            CVector lastSource = Source;
            Source = TheCamera.pTargetEntity->GetPosition();
            CVector lookAt;

            FOV = bustedDWFOV2;

            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pHandyCopPointer->m_pRwObject);
            RwMatrix *boneMat =
                &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, BONETAG_HEAD)];
            lookAt = *RwMatrixGetPos(boneMat);
            lookAt.z += headZOff;
            static float tScale = -0.5f;
            lookAt.z += t * tScale;
            Source += offsetPosAt2;

            Front = lookAt - Source;
            Front.Normalise();
            Up = CVector(0.0f, 0.0f, 1.0f);
            CVector TempRight = CrossProduct(Front, Up);
            TempRight.Normalise();
            Up = CrossProduct(TempRight, Front);

            if (bIsFirstTime)
            {
                if (!CWorld::GetIsLineOfSightClear(Source, lookAt, true, true, false, true, false, false, true))
                    return false;
            }
            else if (!CWorld::GetIsLineOfSightClear(Source, lookAt, true, false, false, true, false, false, false))
                Source = lastSource;

            TheCamera.pTargetEntity->SetIsVisible(false);
            return true;
        }
    }
    return false;
}

bool CCam::ProcessArrestCamOne()
{
    bool DoNotAssert = true;
    bool bGotCameraPos = false;
    CVector ArrestCamPos;
    CVector PlayerPosition;
    CVector CopPosition;
    CVector CopToPlayer;

    CPed *pHandyPedPointer = NULL;
    CVehicle *pHandyCarPointer = NULL;
    CPed *pHandyCopPointer = NULL;

    CEntity *pHitEntity;
    CColPoint colPoint;
    FOV = 45.0f;
    int32 aTryArrestCamList[6];

    for (int32 i = 0; i < 6; i++)
        aTryArrestCamList[i] = -1;

    if (ResetStatics)
    {
        nUsingWhichCamera = ARRESTCAM_NONE;

        if (TheCamera.pTargetEntity->GetIsTypePed())
        {
            pHandyPedPointer = (CPed *)TheCamera.pTargetEntity;
            pHandyPedPointer->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
            if (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPlayerData()->m_ArrestingOfficer)
                pHandyCopPointer = FindPlayerPed(-1)->GetPlayerData()->m_ArrestingOfficer;

            if (pHandyCopPointer && CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.5f)
            {
                aTryArrestCamList[0] = ARRESTCAM_DW;
                aTryArrestCamList[1] = ARRESTCAM_OVERSHOULDER;
                aTryArrestCamList[2] = ARRESTCAM_ALONGGROUND;
                aTryArrestCamList[3] = ARRESTCAM_OVERSHOULDER;
                aTryArrestCamList[4] = ARRESTCAM_FROMLAMPPOST;
            }
            else
            {
                aTryArrestCamList[0] = ARRESTCAM_DW;
                aTryArrestCamList[1] = ARRESTCAM_ALONGGROUND;
                aTryArrestCamList[2] = ARRESTCAM_OVERSHOULDER;
                aTryArrestCamList[3] = ARRESTCAM_FROMLAMPPOST;
            }
        }
        else if (TheCamera.pTargetEntity->GetIsTypeVehicle())
        {
            pHandyCarPointer = (CVehicle *)TheCamera.pTargetEntity;
            if (pHandyCarPointer->pDriver && pHandyCarPointer->pDriver->IsPlayer() == true)
            {
                pHandyPedPointer = pHandyCarPointer->pDriver;
                pHandyPedPointer->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
            }
            else
            {
                PlayerPosition = pHandyCarPointer->GetPosition();
            }

            if (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPlayerData()->m_ArrestingOfficer)
                pHandyCopPointer = FindPlayerPed(-1)->GetPlayerData()->m_ArrestingOfficer;

            if (pHandyCopPointer && CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.65f)
            {
                aTryArrestCamList[0] = ARRESTCAM_OVERSHOULDER;
                aTryArrestCamList[1] = ARRESTCAM_FROMLAMPPOST;
                aTryArrestCamList[2] = ARRESTCAM_ALONGGROUND;
                aTryArrestCamList[3] = ARRESTCAM_OVERSHOULDER;
            }
            else
            {
                aTryArrestCamList[0] = ARRESTCAM_FROMLAMPPOST;
                aTryArrestCamList[1] = ARRESTCAM_ALONGGROUND;
                aTryArrestCamList[2] = ARRESTCAM_OVERSHOULDER;
            }
        }
        else
            return false;

        if (CHud::m_BigMessage[BIG_MESSAGE_WASTED][0] == 0)
        {
            GxtChar *pText = TheText.Get("BUSTED");
            CMessages::AddBigMessage(pText, 5000, BIG_MESSAGE_WASTED);
        }

        int32 nTryCam = 0;
        while (nUsingWhichCamera == ARRESTCAM_NONE && nTryCam < 6 && aTryArrestCamList[nTryCam] > 0)
        {
            pStoredCopPed = NULL;

            switch (aTryArrestCamList[nTryCam])
            {
            case ARRESTCAM_DW:
                gTimeDWBustedCamStarted = CTimer::GetTimeInMilliseconds();
                if (ProcessDWBustedCam1(pHandyCopPointer, true))
                {
                    TheCamera.pTargetEntity->SetIsVisible(false);
                    nUsingWhichCamera = ARRESTCAM_DW;
                    ResetStatics = false;
                    return true;
                }
                break;
            case ARRESTCAM_OVERSHOULDER:
                if (pHandyCopPointer)
                {
                    bGotCameraPos =
                        GetLookOverShoulderPos(TheCamera.pTargetEntity, pHandyCopPointer, PlayerPosition, ArrestCamPos);
                    pStoredCopPed = pHandyCopPointer;
                    pHandyCopPointer = NULL;
                }
                else if (pHandyPedPointer)
                {
                    int i;
                    const int N = CEntityScanner::MAX_NUM_ENTITIES;
                    CEntity **ppNearbyEntities = pHandyPedPointer->GetPedIntelligence()->GetNearbyPeds();
                    for (i = 0; i < N; i++)
                    {
                        CEntity *pNearbyEntity = ppNearbyEntities[i];
                        if (pNearbyEntity)
                        {
                            CPed *pNearbyPed = (CPed *)pNearbyEntity;
                            CTaskSimpleArrestPed *pTaskArrest =
                                (CTaskSimpleArrestPed *)pNearbyPed->GetPedIntelligence()->FindTaskActiveByType(
                                    CTaskTypes::TASK_SIMPLE_ARREST_PED);
                            if (pTaskArrest)
                            {
                                if (FindPlayerPed(-1) == pTaskArrest->GetTargetPed())
                                {
                                    bGotCameraPos = GetLookOverShoulderPos(TheCamera.pTargetEntity, pNearbyPed,
                                                                           PlayerPosition, ArrestCamPos);
                                    if (bGotCameraPos)
                                    {
                                        pStoredCopPed = pNearbyPed;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                break;
            case ARRESTCAM_ALONGGROUND:
                if (pHandyCopPointer)
                {
                    bGotCameraPos =
                        GetLookAlongGroundPos(TheCamera.pTargetEntity, pHandyCopPointer, PlayerPosition, ArrestCamPos);
                    pStoredCopPed = pHandyCopPointer;
                    pHandyCopPointer = NULL;
                }
                else if (pHandyPedPointer)
                {
                    int i;
                    const int N = CEntityScanner::MAX_NUM_ENTITIES;
                    CEntity **ppNearbyEntities = pHandyPedPointer->GetPedIntelligence()->GetNearbyPeds();
                    for (i = 0; i < N; i++)
                    {
                        CEntity *pNearbyEntity = ppNearbyEntities[i];
                        if (pNearbyEntity)
                        {
                            CPed *pNearbyPed = (CPed *)pNearbyEntity;
                            CTaskSimpleArrestPed *pTaskArrest =
                                (CTaskSimpleArrestPed *)pNearbyPed->GetPedIntelligence()->FindTaskActiveByType(
                                    CTaskTypes::TASK_SIMPLE_ARREST_PED);
                            if (pTaskArrest)
                            {
                                if (FindPlayerPed(-1) == pTaskArrest->GetTargetPed())
                                {
                                    bGotCameraPos = GetLookOverShoulderPos(TheCamera.pTargetEntity, pNearbyPed,
                                                                           PlayerPosition, ArrestCamPos);
                                    if (bGotCameraPos)
                                    {
                                        pStoredCopPed = pNearbyPed;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                break;
            case ARRESTCAM_FROMLAMPPOST:
                bGotCameraPos =
                    GetLookFromLampPostPos(TheCamera.pTargetEntity, pHandyCopPointer, PlayerPosition, ArrestCamPos);
                break;
            }

            if (bGotCameraPos)
            {
                if (pStoredCopPed)
                    REGREF(pStoredCopPed, (CEntity **)&pStoredCopPed);

                nUsingWhichCamera = aTryArrestCamList[nTryCam];

                if (aTryArrestCamList[nTryCam] == ARRESTCAM_ALONGGROUND)
                {
                    float fChooseCamRotation = CGeneral::GetRandomNumberInRange(0.0f, 5.0f);
                    if (fChooseCamRotation < 1.0f)
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND;
                    else if (fChooseCamRotation < 2.0f)
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND_RIGHT;
                    else if (fChooseCamRotation < 3.0f)
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND_RIGHT_UP;
                    else if (fChooseCamRotation < 4.0f)
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND_LEFT;
                    else
                        nUsingWhichCamera = ARRESTCAM_ALONGGROUND_LEFT_UP;
                }
            }

            nTryCam++;
        }

        Source = ArrestCamPos;
        CVector SourceBeforeChange = ArrestCamPos;
        TheCamera.AvoidTheGeometry(SourceBeforeChange, PlayerPosition, Source, FOV);

        Front = PlayerPosition - Source;
        Front.Normalise();

        Up = CVector(0.0f, 0.0f, 1.0f);
        CVector TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();
        Up = CrossProduct(TempRight, Front);

        if (nUsingWhichCamera != ARRESTCAM_NONE)
            ResetStatics = false;

        return true;
    }

    if (nUsingWhichCamera == ARRESTCAM_DW)
    {
        TheCamera.pTargetEntity->SetIsVisible(false);
        if (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPlayerData()->m_ArrestingOfficer)
            pHandyCopPointer = FindPlayerPed(-1)->GetPlayerData()->m_ArrestingOfficer;

        return ProcessDWBustedCam1(pHandyCopPointer, false);
    }

    if (TheCamera.pTargetEntity->GetIsTypePed())
    {
        ((CPed *)TheCamera.pTargetEntity)->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
    }
    else if (TheCamera.pTargetEntity->GetIsTypeVehicle())
    {
        if (((CVehicle *)TheCamera.pTargetEntity)->pDriver &&
            ((CVehicle *)TheCamera.pTargetEntity)->pDriver->IsPlayer())
        {
            ((CVehicle *)TheCamera.pTargetEntity)->pDriver->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
        }
        else
        {
            PlayerPosition = TheCamera.pTargetEntity->GetPosition();
        }
    }
    else
        return false;

    if (nUsingWhichCamera == ARRESTCAM_OVERSHOULDER && pStoredCopPed)
    {
        bGotCameraPos = GetLookOverShoulderPos(TheCamera.pTargetEntity, pStoredCopPed, PlayerPosition, ArrestCamPos);
        if (ArrestCamPos.z > Source.z + ARRESTCAM_S_ROTATION_UP * CTimer::GetTimeStep())
            ArrestCamPos.z = Source.z + ARRESTCAM_S_ROTATION_UP * CTimer::GetTimeStep();
    }
    else if (nUsingWhichCamera >= ARRESTCAM_ALONGGROUND_RIGHT && nUsingWhichCamera <= ARRESTCAM_ALONGGROUND_LEFT_UP)
    {
        ArrestCamPos = Source;
        Front = PlayerPosition - Source;
        Front.Normalise();

        Up = CVector(0.0f, 0.0f, 1.0f);
        CVector TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();

        if (nUsingWhichCamera == ARRESTCAM_ALONGGROUND_LEFT || nUsingWhichCamera == ARRESTCAM_ALONGGROUND_LEFT_UP)
            TempRight *= -1.0f;

        if (!CWorld::TestSphereAgainstWorld(Source + 0.5f * TempRight, 0.4f, TheCamera.pTargetEntity, true, true, false,
                                            true, false, true))
        {
            bGotCameraPos = true;
            ArrestCamPos += TempRight * ARRESTCAM_ROTATION_SPEED * CTimer::GetTimeStep();

            if (nUsingWhichCamera == ARRESTCAM_ALONGGROUND_RIGHT_UP ||
                nUsingWhichCamera == ARRESTCAM_ALONGGROUND_LEFT_UP)
            {
                ArrestCamPos.z += ARRESTCAM_ROTATION_UP * CTimer::GetTimeStep();
            }
            else
            {
                bool bGroundFound = false;
                float fGroundZ =
                    CWorld::FindGroundZFor3DCoord(ArrestCamPos.x, ArrestCamPos.y, ArrestCamPos.z, &bGroundFound, NULL);
                if (bGroundFound)
                    ArrestCamPos.z = fGroundZ + ARRESTDIST_ABOVE_GROUND;
            }
        }
    }
    else if (nUsingWhichCamera == ARRESTCAM_FROMLAMPPOST)
    {
        ArrestCamPos = Source;
        Front = PlayerPosition - ArrestCamPos;
        Front.z = 0.0f;
        Front.Normalise();

        Up = CVector(0.0f, 0.0f, 1.0f);
        CVector TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();

        Front = PlayerPosition - ArrestCamPos + TempRight * ARRESTCAM_LAMPPOST_ROTATEDIST;
        Front.z = 0.0f;
        Front.Normalise();

        if (!CWorld::TestSphereAgainstWorld(ArrestCamPos + 0.5f * Front, 0.4f, TheCamera.pTargetEntity, true, true,
                                            false, true, false, true))
        {
            bGotCameraPos = true;
            ArrestCamPos += Front * ARRESTCAM_LAMPPOST_TRANSLATE * CTimer::GetTimeStep();
        }
    }

    if (bGotCameraPos)
    {
        Source = ArrestCamPos;
        CVector SourceBeforeChange = ArrestCamPos;
        TheCamera.AvoidTheGeometry(SourceBeforeChange, PlayerPosition, Source, FOV);

        Front = PlayerPosition - Source;
        Front.Normalise();

        Up = CVector(0.0f, 0.0f, 1.0f);
        CVector TempRight = CrossProduct(Front, Up);
        TempRight.Normalise();
        Up = CrossProduct(TempRight, Front);
    }
    else
    {
        CVector SourceBeforeChange = Source;
        TheCamera.AvoidTheGeometry(SourceBeforeChange, PlayerPosition, Source, FOV);
    }

    return true;
}

float DEADCAM_HEIGHT_START = 2.0f;

float DEADCAM_HEIGHT_RATE = 0.04f;

float DEADCAM_WAFT_AMPLITUDE = 2.0f;

float DEADCAM_WAFT_RATE = 600.0f;

float DEADCAM_WAFT_TILT_AMP = -0.35f;

bool bForceOldWaft;

void CCam::ProcessPedsDeadBaby()
{
    CVector PlayerPosition;
    CVector DeadCamPos;
    CVector vecTempRight;

    if (TheCamera.pTargetEntity->GetIsTypePed())
    {
        ((CPed *)TheCamera.pTargetEntity)->GetBonePosition(PlayerPosition, BONETAG_SPINE1, true);
    }
    else if (TheCamera.pTargetEntity->GetIsTypeVehicle())
    {
        PlayerPosition = TheCamera.pTargetEntity->GetPosition();
        PlayerPosition.z += TheCamera.pTargetEntity->GetColModel().GetBoundBoxMax().z;
    }
    else
        return;

    static float startTimeDWDeadCam;
    static float cameraRot;

    if (ResetStatics)
    {
        TheCamera.m_uiTimeLastChange = CTimer::GetTimeInMilliseconds();
        DeadCamPos = PlayerPosition;
        DeadCamPos.z += DEADCAM_HEIGHT_START;

        float fCamWaterLevel = 0.0f;
        if (CWaterLevel::GetWaterLevelNoWaves(DeadCamPos.x, DeadCamPos.y, DeadCamPos.z, &fCamWaterLevel, NULL, NULL))
        {
            if (fCamWaterLevel + 1.5f > DeadCamPos.z)
                DeadCamPos.z = fCamWaterLevel + 1.5f;
        }

        vecTempRight = CrossProduct(TheCamera.pTargetEntity->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTempRight.z = 0.0f;
        vecTempRight.Normalise();

        Front = PlayerPosition - DeadCamPos;
        Front.Normalise();

        Up = CrossProduct(vecTempRight, Front);
        Up.Normalise();

        ResetStatics = false;
    }
    else
    {
        DeadCamPos = Source;

        if (!CWorld::TestSphereAgainstWorld(DeadCamPos + CVector(0.0f, 0.0f, 0.2f), 0.3f, TheCamera.pTargetEntity, true,
                                            true, false, true, false, true))
            DeadCamPos.z += DEADCAM_HEIGHT_RATE * CTimer::GetTimeStep();

        vecTempRight = CrossProduct(TheCamera.pTargetEntity->GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTempRight.z = 0.0f;
        vecTempRight.Normalise();

        float fTimeOffset = CTimer::GetTimeInMilliseconds() - TheCamera.m_uiTimeLastChange;
        float fWaftOffset = (MIN(fTimeOffset, 1000.0f) / 1000.0f) * CMaths::Sin(fTimeOffset / DEADCAM_WAFT_RATE);
        CVector vecWaftPos = vecTempRight * DEADCAM_WAFT_AMPLITUDE * fWaftOffset;
        vecWaftPos.x += PlayerPosition.x;
        vecWaftPos.y += PlayerPosition.y;
        vecWaftPos.z = DeadCamPos.z;

        CVector vecTempTest = vecWaftPos - DeadCamPos;
        vecTempTest.Normalise();

        if (!CWorld::TestSphereAgainstWorld(DeadCamPos + 0.2f * vecTempTest, 0.3f, TheCamera.pTargetEntity, true, true,
                                            false, true, false, true))
        {
            DeadCamPos = vecWaftPos;
        }

        Front = CVector(0.0f, 0.0f, -1.0f);

        Front += vecTempRight * DEADCAM_WAFT_TILT_AMP * (MIN(fTimeOffset, 2000.0f) / 2000.0f) *
                 CMaths::Cos(fTimeOffset / DEADCAM_WAFT_RATE);

        Front.Normalise();

        Up = CrossProduct(vecTempRight, Front);
        Up.Normalise();
    }

    Source = DeadCamPos;
    CVector SourceBeforeChange = Source;
    TheCamera.AvoidTheGeometry(SourceBeforeChange, PlayerPosition, Source, FOV);

    TheCamera.m_bMoveCamToAvoidGeom = false;
}

static TweakUInt32 gTimeBeforeEmergency2PlayerModeKicksIn = 500;

static TweakUInt32 CAM_2PLAYER_STOP_MOVEMENT_INPUT_TIME = 1000;

static TweakUInt32 CAM_2PLAYER_STOP_STICK_INPUT_TIME = 1000;

static TweakFloat CAM_2PLAYER_COLSWING_MULT = 0.2f;

static TweakFloat CAM_2PLAYER_COLSWING_CAP = 0.1f;

extern uint8 gCurCamColVars;

void CCam::Process_Cam_TwoPlayer()
{
    CVector TempSource, TempFront;

    Int32 TestCount;

    float origAlpha;
    float origBeta;

    // n2PlayerPedInFocus: 0 or 1 when the camera follows that player alone, 2 (the default) for both
    switch (CGameLogic::n2PlayerPedInFocus)
    {
    case 0:
        if (CWorld::Players[0].pPed->m_nPedFlags.bInVehicle && CWorld::Players[0].pPed->m_pMyVehicle)
        {
            CamTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
            Process_FollowCar_SA(CamTargetEntity->GetPosition(), origAlpha, origBeta, origBeta, false);
            CamTargetEntity = CWorld::Players[0].pPed;
        }
        else
        {
            Process_FollowPed_SA(CWorld::Players[0].pPed->GetPosition(), origAlpha, origBeta, origBeta, false);
        }
        ResetStatics = false;
        return;
    case 1:
        if (CWorld::Players[1].pPed->m_nPedFlags.bInVehicle && CWorld::Players[1].pPed->m_pMyVehicle)
        {
            CamTargetEntity = CWorld::Players[1].pPed->m_pMyVehicle;
            Process_FollowCar_SA(CamTargetEntity->GetPosition(), origAlpha, origBeta, origBeta, false);
            CamTargetEntity = CWorld::Players[0].pPed;
        }
        else
        {
            CamTargetEntity = CWorld::Players[1].pPed;
            Process_FollowPed_SA(CWorld::Players[1].pPed->GetPosition(), origAlpha, origBeta, origBeta, false);
            CamTargetEntity = CWorld::Players[0].pPed;
        }
        ResetStatics = false;
        return;
    }

    Alpha = TWOPLAYER_CAM_ALPHA;
    AlphaSpeed = 0.0f;

    float TestBeta = Beta;

    TestCount = 0;
    while (TestCount < TWOPLAYER_CAM_NUM_BETA_TESTS)
    {
        if (TestCount & 1)
            TestBeta = Beta + ((TestCount + 1) / 2) * TWOPLAYER_CAM_BETA_TEST_STEP;
        else
            TestBeta = Beta - ((TestCount + 1) / 2) * TWOPLAYER_CAM_BETA_TEST_STEP;

        Process_Cam_TwoPlayer_CalcSource(TestBeta, &TempSource, &TempFront, &m_cvecTargetCoorsForFudgeInter);
        if (Process_Cam_TwoPlayer_TestLOSs(TempSource))
        {
            gLastTime2PlayerCameraWasOK = CTimer::GetTimeInMilliseconds();
            break;
        }
        TestCount++;
    }

    if (TestCount == TWOPLAYER_CAM_NUM_BETA_TESTS)
    {
        TestBeta = Beta;
    }

    if (TestCount > 0)
        gLastTime2PlayerCameraCollided = CTimer::GetTimeInMilliseconds();

    if (ResetStatics)
    {
        Beta = TestBeta;
    }

    float fTargetBeta = TestBeta;
    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    fTargetBeta = (fTargetBeta - Beta) * CAM_2PLAYER_COLSWING_MULT;
    if (fTargetBeta > CAM_2PLAYER_COLSWING_CAP)
        fTargetBeta = CAM_2PLAYER_COLSWING_CAP;
    else if (fTargetBeta < -CAM_2PLAYER_COLSWING_CAP)
        fTargetBeta = -CAM_2PLAYER_COLSWING_CAP;
    fTargetBeta += Beta;

    uint32 nType = FOLLOW_PED_2PLAYER;
    float fDiffMult, fDiffCap;
    float fTargetDiff = 0.0f;
    if (TestCount == 0 &&
        CTimer::GetTimeInMilliseconds() >= gLastTime2PlayerCameraCollided + CAM_2PLAYER_STOP_MOVEMENT_INPUT_TIME)
    {
        CVector vecAveSpeed = CWorld::Players[0].pPed->m_vecMoveSpeed + CWorld::Players[1].pPed->m_vecMoveSpeed;
        if (vecAveSpeed.MagnitudeSqr() > 0.01f)
        {
            fDiffMult = PEDCAM_SET[nType].fDiffBetaSwing * CTimer::GetTimeStep();
            fDiffCap = CTimer::GetTimeStep() * PEDCAM_SET[nType].fDiffBetaSwingCap;

            float fHeadingBeta = CMaths::ATan2(-vecAveSpeed.x, vecAveSpeed.y) - HALFPI;
            if (fHeadingBeta - fTargetBeta > PI)
                fHeadingBeta -= TWOPI;
            else if (fHeadingBeta - fTargetBeta < -PI)
                fHeadingBeta += TWOPI;

            fDiffMult = MIN(1.0f, vecAveSpeed.Magnitude() * fDiffMult);

            fTargetDiff = fDiffMult * (fHeadingBeta - fTargetBeta);
            if (fTargetDiff > fDiffCap)
                fTargetDiff = fDiffCap;
            else if (fTargetDiff < -fDiffCap)
                fTargetDiff = -fDiffCap;
        }

        if (fTargetDiff > TWOPLAYER_CAM_BETA_TEST_MIN)
            TestBeta += TWOPLAYER_CAM_BETA_TEST_STEP;
        else if (fTargetDiff < TWOPLAYER_CAM_BETA_TEST_MIN)
            TestBeta -= TWOPLAYER_CAM_BETA_TEST_STEP;

        if (CMaths::Abs(fTargetDiff) > TWOPLAYER_CAM_BETA_TEST_MIN)
        {
            Process_Cam_TwoPlayer_CalcSource(TestBeta, &TempSource, &TempFront, &m_cvecTargetCoorsForFudgeInter);
            if (!Process_Cam_TwoPlayer_TestLOSs(TempSource))
            {
                if (fTargetDiff > 0.0f && BetaSpeed > 0.0f)
                    BetaSpeed = 0.0f;
                else if (fTargetDiff < 0.0f && BetaSpeed < 0.0f)
                    BetaSpeed = 0.0f;

                gLastTime2PlayerCameraCollided = CTimer::GetTimeInMilliseconds();
                fTargetDiff = 0.0f;
            }
        }
    }

    fTargetBeta += fTargetDiff;
    if (fTargetBeta > Beta + PI)
        fTargetBeta -= TWOPI;
    else if (fTargetBeta < Beta - PI)
        fTargetBeta += TWOPI;

    float fCamControlBetaSpeed = (fTargetBeta - Beta) / CMaths::Max(1.0f, CTimer::GetTimeStep());

    fDiffMult = CMaths::Pow(PEDCAM_SET[nType].fDiffBetaRate, CTimer::GetTimeStep());
    fDiffCap = PEDCAM_SET[nType].fDiffBetaCap;
    if (TestCount == 0 &&
        CTimer::GetTimeInMilliseconds() >= gLastTime2PlayerCameraCollided + CAM_2PLAYER_STOP_STICK_INPUT_TIME)
    {
        float StickBetaOffset = CPad::GetPad(0)->AimWeaponLeftRight(CWorld::Players[0].pPed, NULL);
        CHID::SetInstanceIndex(1);
        StickBetaOffset = -CPad::GetPad(1)->AimWeaponLeftRight(CWorld::Players[1].pPed, NULL) - StickBetaOffset;
        CHID::SetInstanceIndex(0);

        if (StickBetaOffset > 128.0f)
            StickBetaOffset = 128.0f;
        else if (StickBetaOffset < -128.0f)
            StickBetaOffset = -128.0f;

        StickBetaOffset = AIMWEAPON_STICK_SENS * AIMWEAPON_STICK_SENS * CMaths::Abs(StickBetaOffset) * StickBetaOffset *
                          ((1.0f / 14.0f) * (FOV / CAM_STICK_FOV));

        if (StickBetaOffset > TWOPLAYER_CAM_BETA_TEST_MIN)
            TestBeta += TWOPLAYER_CAM_BETA_TEST_STEP;
        else if (StickBetaOffset < TWOPLAYER_CAM_BETA_TEST_MIN)
            TestBeta -= TWOPLAYER_CAM_BETA_TEST_STEP;

        if (CMaths::Abs(StickBetaOffset) > TWOPLAYER_CAM_BETA_TEST_MIN)
        {
            Process_Cam_TwoPlayer_CalcSource(TestBeta, &TempSource, &TempFront, &m_cvecTargetCoorsForFudgeInter);
            if (!Process_Cam_TwoPlayer_TestLOSs(TempSource))
            {
                if (StickBetaOffset > 0.0f && BetaSpeed > 0.0f)
                    BetaSpeed = 0.0f;
                else if (StickBetaOffset < 0.0f && BetaSpeed < 0.0f)
                    BetaSpeed = 0.0f;

                gLastTime2PlayerCameraCollided = CTimer::GetTimeInMilliseconds();
                StickBetaOffset = 0.0f;
            }
        }

        fCamControlBetaSpeed += StickBetaOffset;
    }

    if (fCamControlBetaSpeed > fDiffCap)
        fCamControlBetaSpeed = fDiffCap;
    else if (fCamControlBetaSpeed < -fDiffCap)
        fCamControlBetaSpeed = -fDiffCap;

    BetaSpeed = (1.0f - fDiffMult) * fCamControlBetaSpeed + fDiffMult * BetaSpeed;
    Beta += BetaSpeed * CTimer::GetTimeStep();

    Process_Cam_TwoPlayer_CalcSource(Beta, &Source, &Front, &m_cvecTargetCoorsForFudgeInter);

    if (TestCount == TWOPLAYER_CAM_NUM_BETA_TESTS)
    {
        if (CTimer::GetTimeInMilliseconds() - gLastTime2PlayerCameraWasOK > gTimeBeforeEmergency2PlayerModeKicksIn)
        {
            CColPoint colPoint;
            CEntity *pHitEntity = NULL;
            gCurCamColVars = CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE;

            if (CWorld::ProcessLineOfSight(m_cvecTargetCoorsForFudgeInter, Source, colPoint, pHitEntity, true, false,
                                           false, false, false, true, true, false))
            {
                Source = colPoint.GetPosition();
            }

            if (CTimer::GetTimeInMilliseconds() > CGameLogic::nPrintFocusHelpTimer &&
                CGameLogic::nPrintFocusHelpCounter < TWOPLAYER_FOCUS_HELP_MAX_TIMES)
            {
                CHud::SetHelpMessage("WRN2_2P", TheText.Get("WRN2_2P"), false, false, false, 0);
                CGameLogic::nPrintFocusHelpTimer = CTimer::GetTimeInMilliseconds() + TWOPLAYER_FOCUS_HELP_INTERVAL_MS;
                CGameLogic::nPrintFocusHelpCounter++;
            }
        }
    }

    Up = CVector(0.0f, 0.0f, 1.0f);
    Up.Normalise();
    CVector TempRight = CrossProduct(Up, Front);
    TempRight.Normalise();
    Up = CrossProduct(Front, TempRight);
    Up.Normalise();

    FOV = CAM_DEFAULT_FOV;

    ResetStatics = false;
}

extern uint8 gCurCamColVars;

bool CCam::Process_Cam_TwoPlayer_TestLOSs(CVector TempSource)
{
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    gCurCamColVars = CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE;

    if (CWorld::ProcessLineOfSight(TempSource, CWorld::Players[0].pPed->GetPosition(), colPoint, pHitEntity, true,
                                   false, false, false, false, true, true, false))
        return false;
    if (CWorld::ProcessLineOfSight(TempSource, CWorld::Players[1].pPed->GetPosition(), colPoint, pHitEntity, true,
                                   false, false, false, false, true, true, false))
        return false;

    return true;
}

void CCam::Process_Cam_TwoPlayer_CalcSource(float Beta, CVector *pSource, CVector *pLookAt, CVector *pTarget)
{
    float Player0Weight, PlayersApart, CamDist;

    *pLookAt =
        CVector(-CMaths::Cos(Beta) * CMaths::Cos(Alpha), -CMaths::Sin(Beta) * CMaths::Cos(Alpha), CMaths::Sin(Alpha));
    CVector CamLookAtHor = CVector(pLookAt->x, pLookAt->y, 0.0f);
    CamLookAtHor.Normalise();

    PlayersApart = (CWorld::Players[0].pPed->GetPosition() - CWorld::Players[1].pPed->GetPosition()).Magnitude();
    CamDist = PlayersApart * TWOPLAYER_CAM_DIST_MULT + TWOPLAYER_CAM_DIST_MIN;

    CVector Vec1To2 = CWorld::Players[0].pPed->GetPosition() - CWorld::Players[1].pPed->GetPosition();
    Vec1To2.z = 0.0f;
    Vec1To2.Normalise();

    Player0Weight = 0.5f - DotProduct(Vec1To2, CamLookAtHor) * 0.25f;

    *pTarget = CWorld::Players[0].pPed->GetPosition() * Player0Weight +
               CWorld::Players[1].pPed->GetPosition() * (1.0f - Player0Weight);

    *pSource = *pTarget - CamDist * *pLookAt;

    pSource->z += CamDist * TWOPLAYER_CAM_HEIGHT_MULT;
}

static TweakFloat TWOPLAYER_INCARANDSHOOTING_DIST = 0.5f;

static TweakFloat TWOPLAYER_INCARANDSHOOTING_DIST_MAX_ADD = 2.0f;

static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_DEFAULT = -0.34906587f;

static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_STICK_RATE = 0.5f;

static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_MIN = -1.0471976f;

static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_MAX = 0.5235988f;

static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_RATE = 0.96f;

static TweakFloat TWOPLAYER_INCARANDSHOOTING_ALPHA_SPEED_MULT = 5.0f;

static TweakFloat TWOPLAYER_INHELIANDSHOOTING_ALPHA_MIN = -1.0471976f;

static TweakFloat TWOPLAYER_INHELIANDSHOOTING_ALPHA_MAX = 0.17453294f;

static TweakFloat TWOPLAYER_INHELIANDSHOOTING_ALPHA_SPEED_MULT = 3.0f;

static TweakFloat TWOPLAYER_AIM_STICK_SENS = 0.006f;

static TweakFloat TWOPLAYER_LOCKON_TRACKRATE = 0.85f;

static TweakFloat TWOPLAYER_LOCKON_TRACKCAP = 0.01f;

void CCam::Process_Cam_TwoPlayer_InCarAndShooting()
{
    float RotateCam;
    CPad *p2ndPad;
    CPed *p2ndPed;

    if (!CamTargetEntity->GetIsTypeVehicle())
        return;

    CVehicle *pVehicle = CWorld::Players[0].pPed->m_pMyVehicle;

    CVector VecDistance;
    float DistMagnitude = 0.0f;

    CVector TargetCoors = CWorld::Players[0].pPed->m_pMyVehicle->GetPosition();
    float TargetOrientation = pVehicle->GetHeading() - HALFPI;

    bool is2ndPlayer = false;

    if (pVehicle->pDriver == CWorld::Players[0].pPed)
    {
        is2ndPlayer = true;
    }

    p2ndPad = CPad::GetPad(is2ndPlayer);
    p2ndPed = is2ndPlayer ? CWorld::Players[1].pPed : CWorld::Players[0].pPed;
    CHID::SetInstanceIndex(is2ndPlayer);
    currentPad = p2ndPad;

    if ((pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR || pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE) &&
        DotProduct(pVehicle->m_vecMoveSpeed, pVehicle->GetMatrix().GetForward()) > CAR_FOV_START_SPEED)
    {
        FOV += (DotProduct(pVehicle->m_vecMoveSpeed, pVehicle->GetMatrix().GetForward()) - CAR_FOV_START_SPEED) *
               CTimer::GetTimeStep();
    }

    if (FOV > CAM_DEFAULT_FOV)
        FOV = CAM_DEFAULT_FOV + (FOV - CAM_DEFAULT_FOV) * CMaths::Pow(CAR_FOV_FADE_MULT, CTimer::GetTimeStep());

    if (FOV > CAR_CAM_MAX_FOV)
        FOV = CAR_CAM_MAX_FOV;
    else if (FOV < CAM_DEFAULT_FOV)
        FOV = CAM_DEFAULT_FOV;

    CVector2D vec(0.0f, 0.0f);
    p2ndPad->GetLeftAnalogue(&vec);

    float fStickX = vec.x;
    float fStickY = vec.y;

    // the stick's squared response: the sensitivity squared (the spelling is ours, unconfirmed)
    X_Targetting += fStickX * (CMaths::Abs(fStickX) * (TWOPLAYER_AIM_STICK_SENS * TWOPLAYER_AIM_STICK_SENS)) *
                    ((FOV / CAM_STICK_FOV) * (1.0f / 14.0f)) * CTimer::GetTimeStep();
    Y_Targetting += fStickY * (CMaths::Abs(fStickY) * (TWOPLAYER_AIM_STICK_SENS * TWOPLAYER_AIM_STICK_SENS)) *
                    ((FOV / CAM_STICK_FOV) * (0.6f / 14.0f)) * CTimer::GetTimeStep();

    float X_TargettingLockOn, Y_TargettingLockOn;
    CWeaponInfo *pWeaponInfo =
        CWeaponInfo::GetWeaponInfo(p2ndPed->GetWeapon()->GetWeaponType(), p2ndPed->GetWeaponSkill());
    CEntity *pLockOnTarget = CWeapon::FindNearestTargetEntityWithScreenCoors(
        X_Targetting, Y_Targetting, 2.0f * pWeaponInfo->GetWeaponRange(), p2ndPed->GetPosition(), &X_TargettingLockOn,
        &Y_TargettingLockOn);

    if (CMaths::Abs(fStickX) > TWOPLAYER_LOCKON_STICK_DEADZONE ||
        CMaths::Abs(fStickY) > TWOPLAYER_LOCKON_STICK_DEADZONE)
        pLockOnTarget = NULL;

    if (p2ndPed->GetWeapon()->GetWeaponAmmoTotal() == 0 && p2ndPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_UNARMED)
        p2ndPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);

    if (pLockOnTarget && CMaths::Abs(fStickX) < 120.0f && CMaths::Abs(fStickY) < 120.0f)
    {
        float fDiff = X_TargettingLockOn - X_Targetting;
        fDiff *= 1.0f - CMaths::Pow(TWOPLAYER_LOCKON_TRACKRATE, CTimer::GetTimeStep());
        if (fDiff > TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep())
            fDiff = TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep();
        else if (fDiff < -TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep())
            fDiff = -TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep();
        X_Targetting += fDiff;

        fDiff = Y_TargettingLockOn - Y_Targetting;
        fDiff *= 1.0f - CMaths::Pow(TWOPLAYER_LOCKON_TRACKRATE, CTimer::GetTimeStep());
        if (fDiff > TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep())
            fDiff = TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep();
        else if (fDiff < -TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep())
            fDiff = -TWOPLAYER_LOCKON_TRACKCAP * CTimer::GetTimeStep();
        Y_Targetting += fDiff;
    }

    RotateCam = 0.0f;
    if (X_Targetting > TWOPLAYER_TARGETTING_LIMIT)
    {
        RotateCam = X_Targetting - TWOPLAYER_TARGETTING_LIMIT;
        X_Targetting = TWOPLAYER_TARGETTING_LIMIT;
    }
    else if (X_Targetting < -TWOPLAYER_TARGETTING_LIMIT)
    {
        RotateCam = X_Targetting + TWOPLAYER_TARGETTING_LIMIT;
        X_Targetting = -TWOPLAYER_TARGETTING_LIMIT;
    }

    if (Y_Targetting > TWOPLAYER_TARGETTING_LIMIT)
    {
        Alpha += (Y_Targetting - TWOPLAYER_TARGETTING_LIMIT) * -TWOPLAYER_INCARANDSHOOTING_ALPHA_STICK_RATE *
                 CTimer::GetTimeStep();
        Y_Targetting = TWOPLAYER_TARGETTING_LIMIT;
    }
    else if (Y_Targetting < -TWOPLAYER_TARGETTING_LIMIT)
    {
        Alpha += (Y_Targetting + TWOPLAYER_TARGETTING_LIMIT) * -TWOPLAYER_INCARANDSHOOTING_ALPHA_STICK_RATE *
                 CTimer::GetTimeStep();
        Y_Targetting = -TWOPLAYER_TARGETTING_LIMIT;
    }

    if (CMaths::Abs(fStickX) < 1.0f && CMaths::Abs(fStickY) < 1.0f && !pLockOnTarget)
    {
        float deltaX = X_Targetting;
        float deltaY = Y_Targetting + TWOPLAYER_TARGETTING_Y_REST;
        float Diff = CMaths::Sqrt(deltaX * deltaX + deltaY * deltaY);
        float Step = TWOPLAYER_TARGETTING_RETURN_RATE * CTimer::GetTimeStep();

        if (Diff < Step)
        {
            X_Targetting = 0.0f;
            Y_Targetting = -TWOPLAYER_TARGETTING_Y_REST;
        }
        else
        {
            X_Targetting -= deltaX * Step / Diff;
            Y_Targetting -= deltaY * Step / Diff;
        }
    }

    float CarHeight = pVehicle->GetColModel().GetBoundBoxMax().z;
    float CarLength = 2.0f * CMaths::Abs(pVehicle->GetColModel().GetBoundBoxMin().y);

    float fTargetAlpha = TWOPLAYER_INCARANDSHOOTING_ALPHA_DEFAULT;
    float fCamDistance;
    fCamDistance = CarLength + TWOPLAYER_INCARANDSHOOTING_DIST;

    if (pVehicle->GetVehicleAppearance() == APR_HELI && pVehicle->GetStatus() != STATUS_PLAYER_REMOTE)
        TargetCoors += pVehicle->GetMatrix().GetUp() * fTestShiftHeliCamTarget * CarHeight;
    else
    {
        float fTargetZMod =
            CarHeight * CARCAM_SET[FOLLOW_CAR_INCAR].fTargetOffsetZ - CARCAM_SET[FOLLOW_CAR_INCAR].fBaseCamZ;
        if (fTargetZMod > 0.0f)
        {
            TargetCoors.z += fTargetZMod;
            fCamDistance += fTargetZMod;

            static float TEST_CAM_ALPHA_RAISE_MULT = 0.3f;
            fTargetAlpha += TEST_CAM_ALPHA_RAISE_MULT * fTargetZMod / fCamDistance;
        }
    }

    CA_MIN_DISTANCE = fCamDistance * 0.9f;
    CA_MAX_DISTANCE = fCamDistance + TWOPLAYER_INCARANDSHOOTING_DIST_MAX_ADD;

    VecDistance = Source - TargetCoors;
    DistMagnitude = CMaths::Sqrt(VecDistance.x * VecDistance.x + VecDistance.y * VecDistance.y);
    m_fDistanceBeforeChanges = DistMagnitude;
    if (DistMagnitude < 0.002)
        DistMagnitude = 0.002f;

    Beta = CMaths::ATan2(-(TargetCoors.x - Source.x), TargetCoors.y - Source.y) - HALFPI;

    if (DistMagnitude > CA_MAX_DISTANCE)
    {
        Source.x = TargetCoors.x + VecDistance.x * (CA_MAX_DISTANCE / DistMagnitude);
        Source.y = TargetCoors.y + VecDistance.y * (CA_MAX_DISTANCE / DistMagnitude);
    }
    else if (DistMagnitude < CA_MIN_DISTANCE)
    {
        Source.x = TargetCoors.x + VecDistance.x * (CA_MIN_DISTANCE / DistMagnitude);
        Source.y = TargetCoors.y + VecDistance.y * (CA_MIN_DISTANCE / DistMagnitude);
    }

    if (pVehicle->m_vecMoveSpeed.MagnitudeSqr() > 0.0001f)
    {
        float fSpeedAlpha = CMaths::ATan2(pVehicle->m_vecMoveSpeed.z, pVehicle->m_vecMoveSpeed.Magnitude2D());
        float fSpeedAlphaMult = TWOPLAYER_INCARANDSHOOTING_ALPHA_SPEED_MULT;
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
            fSpeedAlphaMult = TWOPLAYER_INHELIANDSHOOTING_ALPHA_SPEED_MULT;

        fSpeedAlpha *= CMaths::Min(1.0f, (pVehicle->m_vecMoveSpeed.Magnitude() - 0.01f) * fSpeedAlphaMult);

        fTargetAlpha += fSpeedAlpha;
        float fAlphaRate = CMaths::Pow(TWOPLAYER_INCARANDSHOOTING_ALPHA_RATE, CTimer::GetTimeStep());
        Alpha = fAlphaRate * Alpha + (1.0f - fAlphaRate) * fTargetAlpha;
    }

    float fAlphaMin = TWOPLAYER_INCARANDSHOOTING_ALPHA_MIN, fAlphaMax = TWOPLAYER_INCARANDSHOOTING_ALPHA_MAX;
    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
    {
        fAlphaMin = TWOPLAYER_INHELIANDSHOOTING_ALPHA_MIN;
        fAlphaMax = TWOPLAYER_INHELIANDSHOOTING_ALPHA_MAX;
    }

    if (Alpha < fAlphaMin)
        Alpha = fAlphaMin;
    else if (Alpha > fAlphaMax)
        Alpha = fAlphaMax;

    Source.z = TargetCoors.z - CA_MAX_DISTANCE * CMaths::Sin(Alpha);
    RotCamIfInFrontCar(TargetCoors, TargetOrientation);
    m_cvecTargetCoorsForFudgeInter = TargetCoors;
    CVector TempSource = Source;
    TheCamera.AvoidTheGeometry(TempSource, m_cvecTargetCoorsForFudgeInter, Source, FOV);

    float DiffX, DiffY, NewDiffX, NewDiffY;
    DiffX = Source.x - TargetCoors.x;
    DiffY = Source.y - TargetCoors.y;
    NewDiffX = DiffX * CMaths::Cos(RotateCam) + DiffY * CMaths::Sin(RotateCam);
    NewDiffY = DiffY * CMaths::Cos(RotateCam) - DiffX * CMaths::Sin(RotateCam);
    Source.x = TargetCoors.x + NewDiffX;
    Source.y = TargetCoors.y + NewDiffY;

    Front = TargetCoors - Source;
    ResetStatics = false;
    GetVectorsReadyForRW();

    if (!pVehicle->CanPedLeanOut(p2ndPed))
        p2ndPed->GetWeapon()->Update(p2ndPed);

    bool flying = pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE;

    if (p2ndPad->GetCarGunFired(flying, flying))
    {
        static float gCam2PlayerGunFireShake = 0.03f;

        if (!pVehicle->CanPedLeanOut(p2ndPed) && !p2ndPed->GetWeapon()->IsTypeMelee() &&
            p2ndPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_READY)
        {
            CVector TargetCoors;

            if (pLockOnTarget)
            {
                TargetCoors = pLockOnTarget->GetPosition();
            }
            else
            {
                CVector TempRight = CrossProduct(Front, Up);

                TargetCoors = Front + TempRight * X_Targetting * CMaths::Tan(FOV * 0.017453292f * 0.5f) -
                              Up * (Y_Targetting * CMaths::Tan(FOV * 0.017453292f * 0.5f) / CDraw::GetAspectRatio());

                TargetCoors *= (pWeaponInfo->GetWeaponRange() * 3.0f);
                TargetCoors += Source;
            }

            bool bRhsSeat = p2ndPed != pVehicle->pPassengers[1];

            float fCameraAngle = CMaths::ATan2(-(TargetCoors - Source).x, (TargetCoors - Source).y);
            fCameraAngle -= pVehicle->GetHeading();
            if (fCameraAngle > PI)
                fCameraAngle -= TWOPI;
            else if (fCameraAngle < -PI)
                fCameraAngle += TWOPI;

            float fAngle = fCameraAngle + PI / 4.0f;
            if (fAngle < 0.0f)
                fAngle += TWOPI;
            int nChosenFireDirection = fAngle / HALFPI;

            CTaskSimpleGangDriveBy tempTask(NULL, NULL, 100.0f, 100, DRIVEBY_AI_ALL_DIRN, bRhsSeat);
            tempTask.SetUpForCameraFire(
                CWeaponInfo::GetWeaponInfo(p2ndPed->GetWeapon()->GetWeaponType(), p2ndPed->GetWeaponSkill()),
                nChosenFireDirection);
            tempTask.FireGun(p2ndPed);

            CamShakeNoPos(&TheCamera, gCam2PlayerGunFireShake);
        }
    }

    currentPad = CPad::GetPad(0);
    CHID::SetInstanceIndex(0);
}

void CCam::Process_Cam_TwoPlayer_Separate_Cars()
{
    CVector Front0, Front1, InterSide, Source0, Source1;

    FOV = TWOPLAYER_SEPARATE_CARS_FOV;

    CVehicle *pCar0 = CWorld::Players[0].pPed->m_pMyVehicle;
    CVehicle *pCar1 = CWorld::Players[1].pPed->m_pMyVehicle;

    CVector VecTo2ndCar = pCar1->GetPosition() - pCar0->GetPosition();
    VecTo2ndCar.Normalise();

    Source0 = pCar0->GetPosition();
    Source0.z += CModelInfo::GetBoundingBox(pCar0->GetModelIndex()).GetBoundBoxMax().z + 1.0f;
    Source0 -= VecTo2ndCar * TWOPLAYER_SEPARATE_CARS_DIST_BEHIND;

    Source1 = pCar1->GetPosition();
    Source1.z += CModelInfo::GetBoundingBox(pCar1->GetModelIndex()).GetBoundBoxMax().z + 1.0f;
    Source1 += VecTo2ndCar * TWOPLAYER_SEPARATE_CARS_DIST_BEHIND;

    Front0 = pCar1->GetPosition() - Source0;
    Front0.Normalise();

    Front1 = pCar0->GetPosition() - Source1;
    Front1.Normalise();

    InterSide.x = Source0.y - Source1.y;
    InterSide.y = Source1.x - Source0.x;
    InterSide.z = 0.0f;
    InterSide.Normalise();
    InterSide.z = -0.1f;
    InterSide.Normalise();

    float InterVal = CMaths::Sin(CarWeAreFocussingOnI * PI);
    float InterVal2 = CMaths::Cos(CarWeAreFocussingOnI * PI) * 0.5f + 0.5f;

    float DistApart = (pCar0->GetPosition() - pCar1->GetPosition()).Magnitude();
    Source = Source0 * InterVal2 + Source1 * (1.0f - InterVal2) - InterSide * InterVal * DistApart * 0.75f;
    Front = (Front0 * InterVal2 + Front1 * (1.0f - InterVal2)) * (1.0f - InterVal) + InterSide * InterVal;
    Front.Normalise();

    if (CarWeAreFocussingOn)
    {
        m_cvecTargetCoorsForFudgeInter = pCar0->GetPosition();
    }
    else
    {
        m_cvecTargetCoorsForFudgeInter = pCar1->GetPosition();
    }

    Up = CVector(0.0f, 0.0f, 1.0f);
    Up.Normalise();
    CVector TempRight = CrossProduct(Up, Front);
    TempRight.Normalise();
    Up = CrossProduct(Front, TempRight);
    Up.Normalise();

    CVehicle *pMainCar = CWorld::Players[CarWeAreFocussingOn].pPed->m_pMyVehicle;
    CVehicle *p2ndCar = CWorld::Players[(CarWeAreFocussingOn + 1) & 1].pPed->m_pMyVehicle;
    CVector MainSpeed = pMainCar->m_vecMoveSpeed;
    CVector FrontHor = Front;
    FrontHor.z = 0.0f;
    FrontHor.Normalise();
    float DotPr = DotProduct(MainSpeed, FrontHor);
    if (DotPr < -0.13f)
    {
        CVector OtherSpeed = p2ndCar->m_vecMoveSpeed;
        FrontHor = -FrontHor;
        float DotPr2 = DotProduct(OtherSpeed, FrontHor);
        if (DotPr < DotPr2)
        {
            CarWeAreFocussingOn = (CarWeAreFocussingOn + 1) & 1;
        }
    }

    // the DWARF's TimeS (line 8454) has no location: the time step is read in each arm (inlined at 8457)
    float TimeS;
    if (CarWeAreFocussingOn)
    {
        CarWeAreFocussingOnI = MIN(CarWeAreFocussingOnI + CTimer::GetTimeStep() * 0.04f, 1.0f);
    }
    else
    {
        CarWeAreFocussingOnI = MAX(CarWeAreFocussingOnI - CTimer::GetTimeStep() * 0.04f, 0.0f);
    }
}

void CCam::Process_Cam_TwoPlayer_Separate_Cars_TopDown()
{
    CVector TopDownVec;

    FOV = TWOPLAYER_SEPARATE_CARS_FOV;

    CPhysical *pCar0, *pCar1;

    if (CWorld::Players[0].pPed->m_pMyVehicle)
    {
        pCar0 = CWorld::Players[0].pPed->m_pMyVehicle;
    }
    else
    {
        pCar0 = CWorld::Players[0].pPed;
    }

    if (CWorld::Players[1].pPed->m_pMyVehicle)
    {
        pCar1 = CWorld::Players[1].pPed->m_pMyVehicle;
    }
    else
    {
        pCar1 = CWorld::Players[1].pPed;
    }

    CVector LookAtCoors = (pCar0->GetPosition() + pCar1->GetPosition()) * 0.5f;
    float DistApart = (pCar0->GetPosition() - pCar1->GetPosition()).Magnitude();
    const float MINHEIGHT = 30.0f;
    float WantedCameraHeightMultiplier, CameraHeight;

    if (CWorld::Players[0].pPed->m_pMyVehicle && CWorld::Players[1].pPed->m_pMyVehicle)
    {
        WantedCameraHeightMultiplier = 1.0f;
    }
    else if (!CWorld::Players[0].pPed->m_pMyVehicle && !CWorld::Players[1].pPed->m_pMyVehicle)
    {
        WantedCameraHeightMultiplier = 0.45f;
    }
    else
    {
        WantedCameraHeightMultiplier = 0.75f;
    }

    float HeightMultDiff = WantedCameraHeightMultiplier - m_fCameraHeightMultiplier;
    float MaxChange = CTimer::GetTimeStep() * 0.005f;
    if (ABS(HeightMultDiff) < MaxChange)
    {
        m_fCameraHeightMultiplier = WantedCameraHeightMultiplier;
    }
    else
    {
        if (HeightMultDiff < 0.0f)
            MaxChange = -MaxChange;
        m_fCameraHeightMultiplier += MaxChange;
    }

    CameraHeight = MAX(DistApart + 10.0f, MINHEIGHT);
    CameraHeight *= m_fCameraHeightMultiplier;

    static float TOPDOWNANGLE = 0.4f;
    TopDownVec = CVector(0.0f, CMaths::Sin(TOPDOWNANGLE), -CMaths::Cos(TOPDOWNANGLE));
    Source = LookAtCoors - CameraHeight * TopDownVec;
    Front = TopDownVec;
    Up = CVector(0.0f, CMaths::Cos(TOPDOWNANGLE), CMaths::Sin(TOPDOWNANGLE));

    m_cvecTargetCoorsForFudgeInter = Source;
}

CEntity *CCam::Get_TwoPlayer_AimVector(CVector &vecFront)
{
    CPed *p2ndPed = CWorld::Players[0].pPed;
    if (p2ndPed->m_pMyVehicle && p2ndPed->m_pMyVehicle->pDriver != p2ndPed)
        p2ndPed = CWorld::Players[1].pPed;

    CWeaponInfo *pWeaponInfo =
        CWeaponInfo::GetWeaponInfo(p2ndPed->GetWeapon()->GetWeaponType(), p2ndPed->GetWeaponSkill());
    CEntity *pLockOnTarget = CWeapon::FindNearestTargetEntityWithScreenCoors(
        X_Targetting, Y_Targetting, 2.0f * pWeaponInfo->GetWeaponRange(), p2ndPed->GetPosition(), NULL, NULL);

    if (pLockOnTarget)
    {
        vecFront = pLockOnTarget->GetPosition() - Source;
    }
    else
    {
        CVector TempRight = CrossProduct(Front, Up);
        vecFront = Front + TempRight * X_Targetting * CMaths::Tan(FOV * (PI / 180.0f) * 0.5f) -
                   Up * (CMaths::Tan(FOV * (PI / 180.0f) * 0.5f) * Y_Targetting / CDraw::GetAspectRatio());
    }
    vecFront.Normalise();

    return pLockOnTarget;
}

bool CCam::RotCamIfInFrontCar(const CVector &TargetCoors, float TargetOrientation)
{
    Bool GoingForward = false;
    float AcceptableRange = DEGTORAD(160.0f);
    float DistMagnitude = 0.0f, DeltaBeta = 0.0f, ReqSpeed = 0.0f;
    float ForwardResult = 0.0f;
    float BetaTopSpeed = 0.15f;
    float BetaSpeedStep = 0.007f;
    CVector VecDistance, FrontVect;

    if (!CamTargetEntity->GetIsTypeVehicle())
        return false;

    CVehicle *pVehicle = (CVehicle *)CamTargetEntity;

    ForwardResult = DotProduct(CamTargetEntity->GetMatrix().GetForward(), pVehicle->m_vecMoveSpeed);
    if (ForwardResult > 0.1f)
        GoingForward = true;

    BetaTopSpeed = 0.1f;
    BetaSpeedStep = 0.003f;

    {
        CVector HeliDir = pVehicle->m_vecMoveSpeed;
        HeliDir.z = 0.0f;
        if (HeliDir.MagnitudeSqr() > 0.06f * 0.06f)
            TargetOrientation = CMaths::ATan2(-HeliDir.x, HeliDir.y) - HALFPI;
    }

    VecDistance = Source - TargetCoors;
    DistMagnitude = CMaths::Sqrt(VecDistance.x * VecDistance.x + VecDistance.y * VecDistance.y);

    DeltaBeta = TargetOrientation - Beta;

    while (DeltaBeta > PI)
        DeltaBeta -= TWOPI;
    while (DeltaBeta < -PI)
        DeltaBeta += TWOPI;

    if (CMaths::Abs(DeltaBeta) > 0.34906578f && GoingForward && TheCamera.m_uiTransitionState == 0)
        m_bFixingBeta = true;

    bool bLookLeft = GetCurrentCameraPad()->GetLookLeft(true);
    bool bLookRight = GetCurrentCameraPad()->GetLookRight(true);

    if (!GetCurrentCameraPad()->GetLookBehindForCar() && !GetCurrentCameraPad()->GetLookBehindForPed() && !bLookLeft &&
        !bLookRight)
    {
        if (DirectionWasLooking != LOOKING_FORWARD)
            TheCamera.SetCamDirectlyBehind(true);
    }

    bool GotToRotateAndIsSafe = false;
    if (m_bFixingBeta || TheCamera.m_bUseTransitionBeta || TheCamera.GetCamDirectlyBehind() ||
        TheCamera.m_bCamDirectlyInFront)
    {
        if (TheCamera.GetCamDirectlyBehind() || TheCamera.m_bCamDirectlyInFront || TheCamera.m_bUseTransitionBeta)
        {
            if (&TheCamera.Cams[TheCamera.ActiveCam] == this)
                GotToRotateAndIsSafe = true;
        }

        if (m_bFixingBeta || GotToRotateAndIsSafe)
        {
            WellBufferMe(TargetOrientation, &Beta, &BetaSpeed, BetaTopSpeed, BetaSpeedStep, true);

            if (TheCamera.GetCamDirectlyBehind() && &TheCamera.Cams[TheCamera.ActiveCam] == this)
                Beta = TargetOrientation;

            if (TheCamera.m_bCamDirectlyInFront && &TheCamera.Cams[TheCamera.ActiveCam] == this)
                Beta = TargetOrientation + PI;

            if (TheCamera.m_bUseTransitionBeta && &TheCamera.Cams[TheCamera.ActiveCam] == this)
                Beta = m_fTransitionBeta;

            VecDistance.x = DistMagnitude * CMaths::Cos(Beta);
            VecDistance.y = DistMagnitude * CMaths::Sin(Beta);

            Source.x = VecDistance.x + TargetCoors.x;
            Source.y = VecDistance.y + TargetCoors.y;

            DeltaBeta = TargetOrientation - Beta;

            while (DeltaBeta > PI)
                DeltaBeta -= TWOPI;
            while (DeltaBeta < -PI)
                DeltaBeta += TWOPI;

            if (CMaths::Abs(DeltaBeta) < (2.0f * PI / 180.0f))
                m_bFixingBeta = false;
        }
        TheCamera.SetCamDirectlyBehind(false);
        return true;
    }
    return false;
}

bool CCam::Using3rdPersonMouseCam()
{
    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && Mode == MODE_FOLLOWPED)
        return true;
    return false;
}

CCamera::CCamera()
{
    m_CurShakeCam = 1;
    m_bMusicFadedOut = false;
    m_pMat = &m_cameraMatrix;
    ResetDuckingSystem(NULL);
    InitialiseScriptableComponents();
    m_sphereMapRadius = 0.0f;
}

CCamera::~CCamera()
{
    m_pMat = NULL;
}

// ?? CCamera::~CCamera()

bool CCamera::GetCamDirectlyBehind()
{
    if (FindPlayerPed(-1))
    {
        if (CVehicle *pVeh = FindPlayerVehicle(-1, false))
        {
            if (pVeh->GetVehicleType() == VEHICLE_TYPE_HELI || pVeh->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                GetCurrentCameraPad()->IsFlyingRCVehicle())
                return true;
        }
    }
    return m_bCamDirectlyBehind;
}

float fAvoidProbTimerDamp = 0.9f;

float fAvoidTweakFOV = 1.15f;

bool bAvoidTest1;

void CCamera::AvoidTheGeometry(const CVector &TheCamPos, const CVector &TheTargetPos, CVector &ResultantCameraPos,
                               float fFOV)
{
    float TempBeta = 0.0f;
    float TempAlpha = 0.0f;
    float fDefaultDistFromPlayer = 0.0f;
    float fGroundDistance = 0.0f;

    CVector PlayerToCam = TheTargetPos - TheCamPos;
    m_vecClearGeometryVec = CVector(0.0f, 0.0f, 0.0f);

    fDefaultDistFromPlayer = PlayerToCam.Magnitude();
    fGroundDistance = PlayerToCam.Magnitude2D();

    if (PlayerToCam.x == 0.0f && PlayerToCam.y == 0.0f)
    {
        PlayerToCam.x = m_cameraMatrix.xy;  // the camera's forward vector (no GetForward() in the DWARF)
        PlayerToCam.y = m_cameraMatrix.yy;
    }
    TempBeta = CGeneral::GetATanOfXY(PlayerToCam.x, PlayerToCam.y);

    if (fGroundDistance == 0.0f && PlayerToCam.z == 0.0f)
        TempAlpha = 0.0f;
    else
        TempAlpha = CGeneral::GetATanOfXY(fGroundDistance, PlayerToCam.z);

    CVector Front(CMaths::Cos(TempBeta) * CMaths::Cos(TempAlpha), CMaths::Sin(TempBeta) * CMaths::Cos(TempAlpha),
                  CMaths::Sin(TempAlpha));
    ResultantCameraPos = TheTargetPos - fDefaultDistFromPlayer * Front;
    Front.Normalise();

    CColPoint colPoint;
    CEntity *pHitEntity = NULL;

    CWorld::pIgnoreEntity = pTargetEntity;

    if (CWorld::ProcessLineOfSight(TheTargetPos, ResultantCameraPos, colPoint, pHitEntity, true, false, false, true,
                                   false, false, true, false))
    {
        CVector ColPointTagToCam = colPoint.m_vecPosition;

        ResultantCameraPos = colPoint.m_vecPosition;

        if (bAvoidTest1)
        {
            if (CWorld::ProcessLineOfSight(ResultantCameraPos, TheTargetPos, colPoint, pHitEntity, false, true, true,
                                           true, false, false, true, false))
            {
                if ((ResultantCameraPos - colPoint.m_vecPosition).Magnitude() < RwCameraGetNearClipPlane(Scene.camera))
                {
                    ResultantCameraPos = colPoint.m_vecPosition;
                }
                else if ((ResultantCameraPos - ColPointTagToCam).Magnitude() < RwCameraGetNearClipPlane(Scene.camera))
                {
                    ResultantCameraPos = ColPointTagToCam;
                }
            }
        }
    }

    CWorld::pIgnoreEntity = NULL;

    float PlayCamDist = (TheTargetPos - ResultantCameraPos).Magnitude();
    if (FindPlayerPed(-1))
    {
        float PlayCamDistWithCol = PlayCamDist - fRangePlayerRadius;
        if (PlayCamDistWithCol < RwCameraGetNearClipPlane(Scene.camera))
        {
            RwCameraSetNearClipPlane(Scene.camera, MAX(PlayCamDistWithCol, fCloseNearClipLimit));
        }
    }

    int32 nCountLoop = 0;
    CVector vecTest;
    float fTanFOV = CMaths::Tan(fFOV * PI / 180.0f * 0.5f);
    fTanFOV *= fAvoidTweakFOV * CDraw::GetAspectRatio();

    float fNearClip = RwCameraGetNearClipPlane(Scene.camera);
    float fNearClipWidth = fNearClip * fTanFOV;

    CVector CenterOfCircle = ResultantCameraPos + fNearClip * Front;
    CEntity *pFindEntity =
        CWorld::TestSphereAgainstWorld(CenterOfCircle, fNearClipWidth, NULL, true, false, false, true, false, true);
    float AvoidTheWallTargetFraction;

    if (pFindEntity)
    {
        CVector CentreToCol = gaTempSphereColPoints[0].m_vecPosition - CenterOfCircle;
        CVector CameraSphereEdgeToCol = gaTempSphereColPoints[0].m_vecPosition - ResultantCameraPos;

        float NearClipDepthForNoClip = DotProduct(CameraSphereEdgeToCol, Front);

        if (NearClipDepthForNoClip > fCloseNearClipLimit && NearClipDepthForNoClip < 0.9f)
        {
            if (NearClipDepthForNoClip < RwCameraGetNearClipPlane(Scene.camera))
                RwCameraSetNearClipPlane(Scene.camera, NearClipDepthForNoClip);
        }
        else if (NearClipDepthForNoClip < fCloseNearClipLimit)
        {
            RwCameraSetNearClipPlane(Scene.camera, fCloseNearClipLimit);
        }

        float DistOuterSphereToColPoint = fNearClipWidth - CentreToCol.Magnitude();
        CentreToCol.Normalise();
        CVector ColNormal = gaTempSphereColPoints[0].m_vecNormal;
        ColNormal.Normalise();
        CVector ColPointSphereOuter = DistOuterSphereToColPoint * CentreToCol;

        if (DotProduct(ColNormal, -CentreToCol) < 0.0f)
        {
            ColNormal = -ColNormal;
        }

        m_vecClearGeometryVec = ColNormal * DotProduct(-ColPointSphereOuter, ColNormal);

        if (pTargetEntity && pTargetEntity->GetIsTypePed() &&
            RwCameraGetNearClipPlane(Scene.camera) < fCloseNearClipLimit * 2.0f)
        {
            if (DotProduct(ColNormal, pTargetEntity->GetMatrix().GetForward()) < 0.0f)
            {
                if (m_fAvoidTheGeometryProbsTimer < 0.0f)
                    m_fAvoidTheGeometryProbsTimer = 0.0f;
                m_fAvoidTheGeometryProbsTimer += CTimer::GetTimeStep();
            }
            else if (DotProduct(ColNormal, pTargetEntity->GetMatrix().GetForward()) > 0.5f)
            {
                if (m_fAvoidTheGeometryProbsTimer > 0.0f)
                    m_fAvoidTheGeometryProbsTimer = 0.0f;
                m_fAvoidTheGeometryProbsTimer -= CTimer::GetTimeStep();
            }

            if (m_nAvoidTheGeometryProbsDirn == 0)
            {
                if (CrossProduct(pTargetEntity->GetPosition() - ResultantCameraPos, ColNormal).z > 0.0f)
                    m_nAvoidTheGeometryProbsDirn = -1;
                else
                    m_nAvoidTheGeometryProbsDirn = 1;
            }
        }
        AvoidTheWallTargetFraction = 1.0f;
    }
    else
    {
        AvoidTheWallTargetFraction = 0.0f;
    }

    m_fAvoidTheGeometryProbsTimer *= CMaths::Pow(fAvoidProbTimerDamp, CTimer::GetTimeStep());

    WellBufferMe(AvoidTheWallTargetFraction, &AvoidTheWallsFraction, &AvoidTheWallsFractionSpeed, 0.2f, 0.05f, false);
    m_vecClearGeometryVec = AvoidTheWallsFraction * m_vecClearGeometryVec;
    m_bMoveCamToAvoidGeom = true;
}

// int CamModeToRestore; (in the DWARF without a location or value: unused, or folded away)

extern bool gbModelViewer;

void CCamera::CamControl()
{
    static Int16 ReqMode;
    static int LastPedState;
    static int ThePickedArrestMode;
    static bool PlaceForFixedWhenSniperFound;
    bool NeedToDoAJumpCutForGameCam = false;
    bool PretendPlayerInAGarage = false;
    CVector CenterOfGarage;
    CVector CenterOfDoorOne;
    CVector CenterOfDoorTwo;
    CVector PlayerPosition;
    CVector DoorFront;
    CVector TheCamPosition;
    int DoorWeAreUnder = 0;
    float DistanceCarToDoorOne = 0.0f;
    float DistanceCarToDoorTwo = 0.0f;
    float CamDistanceAwayForGarage = 13.0f;

    m_bObbeCinematicPedCamOn = false;
    m_bObbeCinematicCarCamOn = false;
    m_bUseTransitionBeta = false;
    m_bUseSpecialFovTrain = false;
    m_bJustCameOutOfGarage = false;
    m_bTargetJustCameOffTrain = false;
    m_bInATunnelAndABigVehicle = false;

    if (Cams[ActiveCam].CamTargetEntity == NULL && pTargetEntity == NULL)
    {
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }

    m_iZoneCullFrameNumWereAt =
        m_iZoneCullFrameNumWereAt < m_iCheckCullZoneThisNumFrames ? m_iZoneCullFrameNumWereAt + 1 : 1;
    m_bCullZoneChecksOn = m_iZoneCullFrameNumWereAt == m_iCheckCullZoneThisNumFrames;
    if (m_bCullZoneChecksOn)
        m_bFailedCullZoneTestPreviously = CCullZones::CamCloseInForPlayer();

    if (!GetCurrentCameraPad()->bUsingDebugCamera && m_bLookingAtPlayer)
    {
        GetCurrentCameraPad()->EnableControlsCamera();
        FindPlayerPed(-1)->m_nFlags.bIsVisible = true;
    }

    if (!(CTimer::m_UserPause || CTimer::m_CodePause))
    {
        // the original's load, compare and branch are all at the condition's first column (9051:7), as
        // `m_bIdleOn == false` gives and `!m_bIdleOn` doesn't (load one column later)
        if (m_bIdleOn == false)
        {
            float CarTargetCloseHeightOffset = 0.0f;
            float PedTargetCloseHeightOffset;
            if (m_bTargetJustBeenOnTrain)
            {
                bool NeedToRestoreCamera = false;
                float TrainSpeed = 0.0f;
                bool ComingToAStopAStation = true;
                if (!pTargetEntity->GetIsTypeVehicle() ||
                    ((CVehicle *)pTargetEntity)->GetBaseVehicleType() != VEHICLE_TYPE_TRAIN)
                {
                    Restore();
                    m_bTargetJustCameOffTrain = true;
                    m_bTargetJustBeenOnTrain = false;
                    SetWideScreenOff();
                }
            }

            if (pTargetEntity->GetIsTypeVehicle())
            {
                if (((CVehicle *)pTargetEntity)->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
                {
                    ReqMode = CCam::MODE_BEHINDCAR;
                }
                else
                {
                    if (!m_WideScreenOn && !m_bFailedCullZoneTestPreviously &&
                        (m_bLookingAtPlayer || WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL) &&
                        !CGameLogic::IsCoopGameGoingOn())
                    {
                        int nMaxZoom = ZOOM_FOUR;
                        static int nZoomDir = 1;
                        if ((CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD ||
                             CHID::GetInputType() == HID_INPUT_TYPE_TOUCH) &&
                            GetCurrentCameraPad()->CycleCameraModeDownJustDown())
                        {
                            m_nCarZoom += nZoomDir;
                            if (m_nCarZoom >= nMaxZoom)
                            {
                                m_nCarZoom = ZOOM_TWO;
                                nZoomDir = -nZoomDir;
                            }
                            else if (m_nCarZoom <= -1)
                            {
                                m_nCarZoom = ZOOM_ONE;
                                nZoomDir = -nZoomDir;
                            }
                        }
                        static float fCarClicks;
                        if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
                        {
                            if (CHID::IsReleased(HID_MAPPING_CAMERA_CLOSER))
                            {
                                fCarClicks += CHID::GetMappingWeight(HID_MAPPING_CAMERA_CLOSER);
                                if (fCarClicks >= 1.0f)
                                {
#ifdef SAMP_BUILD
                                    int minZoom = m_bDisableFirstPersonInCar ? 1 : 0;
                                    m_nCarZoom = (m_nCarZoom <= minZoom) ? 3 : (m_nCarZoom - 1);
#else
                                    m_nCarZoom = CMaths::Max(m_nCarZoom - 1, 0.0f);
#endif
                                    fCarClicks = 0.0f;
                                }
                            }
                            if (CHID::IsReleased(HID_MAPPING_CAMERA_FARTHER))
                            {
                                fCarClicks -= CHID::GetMappingWeight(HID_MAPPING_CAMERA_FARTHER);
                                if (fCarClicks <= -1.0f)
                                {
                                    m_nCarZoom = CMaths::Min(m_nCarZoom + 1, 3.0f);
                                    fCarClicks = 0.0f;
                                }
                            }
                        }
                        if (m_nCarZoom == ZOOM_ZERO && m_bDisableFirstPersonInCar)
                        {
                            if (GetCurrentCameraPad()->CycleCameraModeDownJustDown())
                                m_nCarZoom = ZOOM_ONE;
                        }
                        static float fInitialDistance = 0.0f;
                        static int nInitialZoom = m_nCarZoom;
                        if (CTouchInterface::IsPinchZooming(CTouchInterface::WIDGET_LOOK, NULL, 1))
                        {
                            if (!CHID::Implements(HID_MAPPING_CAMERA_CLOSER))
                            {
                                CWidgetRegionLook *pWidgetRegionLook =
                                    (CWidgetRegionLook *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_LOOK);
                                if (pWidgetRegionLook)
                                {
                                    if (fInitialDistance == 0.0f)
                                    {
                                        fInitialDistance = pWidgetRegionLook->GetPinchDistance();
                                        nInitialZoom = m_nCarZoom;
                                    }
                                    if (pWidgetRegionLook->GetPinchDistance() - fInitialDistance > 250.0f)
                                        m_nCarZoom = nInitialZoom - 2;
                                    else if (pWidgetRegionLook->GetPinchDistance() - fInitialDistance > 125.0f)
                                        m_nCarZoom = nInitialZoom - 1;
                                    else if (pWidgetRegionLook->GetPinchDistance() - fInitialDistance < -250.0f)
                                        m_nCarZoom = nInitialZoom + 2;
                                    else if (pWidgetRegionLook->GetPinchDistance() - fInitialDistance < -125.0f)
                                        m_nCarZoom = nInitialZoom + 1;
                                    m_nCarZoom = CMaths::Min(CMaths::Max(m_nCarZoom, 1.0f), 3.0f);
                                }
                            }
                        }
                        else
                        {
                            fInitialDistance = 0.0f;
                        }
                    }
                    if (m_bFailedCullZoneTestPreviously)
                    {
                        if (m_nCarZoom != ZOOM_ZERO && m_nCarZoom != ZOOM_FOUR)
                            ReqMode = CCam::MODE_CAM_ON_A_STRING;
                    }
                    int32 iVehicleType = ((CVehicle *)pTargetEntity)->GetBaseVehicleType();
                    if (iVehicleType == VEHICLE_TYPE_BOAT)
                    {
                        if (pTargetEntity->GetModelIndex() == MODEL_SKIMMER /* the skimmer */)
                            iVehicleType = VEHICLE_TYPE_CAR;
                    }
                    switch (iVehicleType)
                    {
                    case VEHICLE_TYPE_CAR:
                    case VEHICLE_TYPE_BIKE:
                    {
                        CAttributeZone *pZoneLikeAGarage = NULL;
                        if (iVehicleType == VEHICLE_TYPE_BIKE && CCullZones::CamStairsForPlayer())
                        {
                            if ((pZoneLikeAGarage = CCullZones::FindZoneWithStairsAttributeForPlayer()) != NULL)
                                PretendPlayerInAGarage = true;
                        }
                        if (CGarages::IsPointInAGarageCameraZone(pTargetEntity->GetPosition()) ||
                            PretendPlayerInAGarage)
                        {
                            CObject *pDoor1 = NULL, *pDoor2 = NULL;
                            if ((!m_bGarageFixedCamPositionSet && m_bLookingAtPlayer) ||
                                WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
                            {
                                if (pToGarageWeAreIn || pZoneLikeAGarage)
                                {
                                    PlayerPosition = pTargetEntity->GetPosition();
                                    // the original holds the player's position (z included, loaded here) as the
                                    // garage centre on the zone path below, and vecTestExitDirn folds to zero
                                    CenterOfGarage = PlayerPosition;
                                    if (pToGarageWeAreIn)
                                    {
                                        pToGarageWeAreIn->FindDoorsWithGarage(&pDoor1, &pDoor2);
                                        if (pDoor1)
                                        {
                                            // x and y only, as integer copies (ldrd; CenterOfDoorOne's x and y
                                            // stay i32 through SROA)
                                            CenterOfDoorOne.x = pDoor1->GetPosition().x;
                                            CenterOfDoorOne.y = pDoor1->GetPosition().y;
                                            CenterOfDoorOne.z = 0.0f;
                                            DoorWeAreUnder = 1;
                                        }
                                        else if (pDoor2)
                                        {
                                            // CenterOfDoorTwo stays unset here, in both garage cameras: DoorFront
                                            // takes undefined x and y on this path (the last path's z, 0, folds in
                                            // on armv7)
                                            DoorWeAreUnder = 2;
                                        }
                                        else
                                        {
                                            CenterOfDoorOne.x = pTargetEntity->GetPosition().x;
                                            CenterOfDoorOne.y = pTargetEntity->GetPosition().y;
                                            CenterOfDoorTwo.z = 0.0f;
                                            DoorWeAreUnder = 1;
                                        }
                                    }
                                    else
                                    {
                                        CenterOfDoorOne = Cams[ActiveCam].Source;
                                        if ((PlayerPosition - CenterOfDoorOne).Magnitude2D() > 15.0f)
                                        {
                                            bool bFoundExitDirn = true;
                                            // the original stores (0, 0, 0): its operator-'s v1 is the
                                            // GetPosition() reference (r3) and CenterOfGarage is PlayerPosition
                                            CVector vecTestExitDirn = pTargetEntity->GetPosition() - CenterOfGarage;
                                            vecTestExitDirn.z = 0.0f;
                                            vecTestExitDirn.Normalise();
                                            float fMaxZoneDim = MAX(ABS(pZoneLikeAGarage->ZoneDef.Vec1X) +
                                                                        ABS(pZoneLikeAGarage->ZoneDef.Vec2X),
                                                                    ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) +
                                                                        ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));
                                            CVector vecTestExitPos =
                                                pTargetEntity->GetPosition() + (2.0f * fMaxZoneDim) * vecTestExitDirn;
                                            // one assignment for both tests (9317, the first test's cbnz jumps to it); bFoundExitDirn's DWARF is
                                            // const 1: the threaded `= false` leaves no location
                                            if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(),
                                                                               vecTestExitPos, true, false, false,
                                                                               false, false, false, true))
                                            {
                                                vecTestExitPos = pTargetEntity->GetPosition() -
                                                                 (2.0f * fMaxZoneDim) * vecTestExitDirn;
                                                if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(),
                                                                                   vecTestExitPos, true, false, false,
                                                                                   false, false, false, true))
                                                    bFoundExitDirn = false;
                                            }
                                            if (bFoundExitDirn)
                                                CenterOfDoorOne = vecTestExitPos;
                                        }
                                        DoorWeAreUnder = 1;
                                    }

                                    if (pToGarageWeAreIn)
                                    {
                                        CenterOfGarage =
                                            CVector((pToGarageWeAreIn->MinX + pToGarageWeAreIn->MaxX) * 0.5f,
                                                    (pToGarageWeAreIn->MinY + pToGarageWeAreIn->MaxY) * 0.5f, 0.0f);
                                    }
                                    else if (pZoneLikeAGarage)
                                    {
                                        CenterOfDoorOne.z = 0.0f;
                                    }
                                    else
                                    {
                                        CenterOfDoorOne.z = 0.0f;
                                        CenterOfGarage = CVector(pTargetEntity->GetPosition().x,
                                                                 pTargetEntity->GetPosition().y, 0.0f);
                                    }

                                    if (DoorWeAreUnder == 1)
                                        DoorFront = CenterOfDoorOne - CenterOfGarage;
                                    else
                                        DoorFront = CenterOfDoorTwo - CenterOfGarage;

                                    bool GroundFound;
                                    float GroundZ = 0.0f;
                                    float HeightUp = 3.1f;
                                    PlayerPosition = pTargetEntity->GetPosition();
                                    GroundZ = CWorld::FindGroundZFor3DCoord(PlayerPosition.x, PlayerPosition.y,
                                                                            PlayerPosition.z, &GroundFound, NULL);
                                    DoorFront.z = 0.0f;
                                    DoorFront.Normalise();

                                    CVector door1(0.0f, 0.0f, 0.0f);
                                    CVector door2(0.0f, 0.0f, 0.0f);
                                    CVector directionOfDoor1;
                                    CVector directionOfDoor2;
                                    CVector doorDir;
                                    if (pDoor1)
                                    {
                                        door1 = pDoor1->GetRelatedDummy()->GetPosition();
                                        directionOfDoor1 = pDoor1->GetRelatedDummy()->GetMatrix().GetRight();
                                        doorDir = directionOfDoor1;
                                    }
                                    if (pDoor2)
                                    {
                                        door2 = pDoor2->GetRelatedDummy()->GetPosition();
                                        directionOfDoor2 = pDoor2->GetRelatedDummy()->GetMatrix().GetRight();
                                        doorDir = directionOfDoor2;
                                    }
                                    CVector posForCamera;
                                    if (pDoor1)
                                    {
                                        if (pDoor2)
                                            posForCamera = door1 + (door2 - door1) * 0.5f;
                                        else
                                            posForCamera = door1;
                                    }
                                    else if (pDoor2)
                                    {
                                        posForCamera = door2;
                                    }
                                    else
                                    {
                                        doorDir = PlayerPosition - CenterOfGarage;
                                        doorDir.z = 0.0f;
                                        doorDir.Normalise();
                                        posForCamera = PlayerPosition;
                                    }
                                    static float gLenFromDoor = 10.0f;
                                    static float gHeightFromDoor = 2.0f;
                                    posForCamera += doorDir * -gLenFromDoor;
                                    posForCamera.z += gHeightFromDoor;
                                    SetCamPositionForFixedMode(posForCamera, CVector(0.0f, 0.0f, 0.0f));
                                    m_bGarageFixedCamPositionSet = true;
                                }
                            }

                            if ((CGarages::CameraShouldBeOutside() || PretendPlayerInAGarage) &&
                                m_bGarageFixedCamPositionSet &&
                                (m_bLookingAtPlayer || WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL))
                            {
                                if (pToGarageWeAreIn || pZoneLikeAGarage)
                                {
                                    ReqMode = CCam::MODE_FIXED;
                                    m_bPlayerIsInGarage = true;
                                }
                            }
                            else
                            {
                                if (m_bPlayerIsInGarage)
                                {
                                    m_bJustCameOutOfGarage = true;
                                    m_bPlayerIsInGarage = false;
                                }
                                ReqMode = CCam::MODE_CAM_ON_A_STRING;
                            }
                        }
                        else
                        {
                            if (m_bPlayerIsInGarage)
                            {
                                m_bJustCameOutOfGarage = true;
                                m_bPlayerIsInGarage = false;
                            }
                            m_bGarageFixedCamPositionSet = false;
                            ReqMode = CCam::MODE_CAM_ON_A_STRING;
                        }
                        break;
                    }
                    case VEHICLE_TYPE_BOAT:
                        ReqMode = CCam::MODE_BEHINDBOAT;
                        break;
                    }

                    eVehicleAppearance VehicleApperance = ((CVehicle *)pTargetEntity)->GetVehicleAppearance();
                    int PositionInArray = 0;
                    GetArrPosForVehicleType(VehicleApperance, PositionInArray);
                    switch (m_nCarZoom)
                    {
                    case ZOOM_ZERO:
                        if (!m_bPlayerIsInGarage)
                        {
                            m_fCarZoomBase = 0.0f;
                            ReqMode = CCam::MODE_1STPERSON;
                        }
                        break;
                    case ZOOM_ONE:
                        m_fCarZoomBase = ZOOM_ONE_DISTANCE[PositionInArray];
                        break;
                    case ZOOM_TWO:
                        m_fCarZoomBase = ZOOM_TWO_DISTANCE[PositionInArray];
                        break;
                    case ZOOM_THREE:
                        m_fCarZoomBase = ZOOM_THREE_DISTANCE[PositionInArray];
                        break;
                    case ZOOM_FOUR:
                        if (!m_bPlayerIsInGarage)
                            m_fCarZoomBase = 1.0f;
                        break;
                    }
                    if (m_fCarZoomTotal == 0.0f)
                        m_fCarZoomTotal = m_fCarZoomBase;

                    if (m_bUseScriptZoomValueCar)
                    {
                        if (m_fCarZoomSmoothed < m_fCarZoomValueScript)
                        {
                            m_fCarZoomSmoothed =
                                MIN(m_fCarZoomValueScript,
                                    m_fCarZoomSmoothed + CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                        }
                        else
                        {
                            m_fCarZoomSmoothed =
                                MAX(m_fCarZoomValueScript,
                                    m_fCarZoomSmoothed - CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                        }
                        CarTargetCloseHeightOffset = 0.0f;
                    }
                    else if (m_bFailedCullZoneTestPreviously)
                    {
                        float ZoomedInVal = -0.65f;
                        if (m_fCarZoomSmoothed < ZoomedInVal)
                        {
                            m_fCarZoomSmoothed =
                                MIN(ZoomedInVal, m_fCarZoomSmoothed + CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                        }
                        else
                        {
                            m_fCarZoomSmoothed =
                                MAX(ZoomedInVal, m_fCarZoomSmoothed - CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                        }
                        CarTargetCloseHeightOffset = 0.65f;
                    }
                    else
                    {
                        if (m_fCarZoomSmoothed < m_fCarZoomBase)
                        {
                            m_fCarZoomSmoothed =
                                MIN(m_fCarZoomBase, m_fCarZoomSmoothed + CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                        }
                        else
                        {
                            m_fCarZoomSmoothed =
                                MAX(m_fCarZoomBase, m_fCarZoomSmoothed - CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                        }
                        if (m_nCarZoom == ZOOM_THREE && m_fCarZoomBase == 0.0f)
                            m_fCarZoomSmoothed = m_fCarZoomBase;
                        CarTargetCloseHeightOffset = 0.0f;
                    }
                    WellBufferMe(CarTargetCloseHeightOffset, &Cams[ActiveCam].m_fCloseInCarHeightOffset,
                                 &Cams[ActiveCam].m_fCloseInCarHeightOffsetSpeed, 0.1f, 0.25f, false);
                }
            }
            else if (pTargetEntity->GetIsTypePed())
            {
                if (!m_WideScreenOn && !m_bFailedCullZoneTestPreviously &&
                    (m_bLookingAtPlayer || WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL) &&
                    !CGameLogic::IsCoopGameGoingOn() && ((CPed *)pTargetEntity)->IsAlive() == true &&
                    !TheCamera.Using1stPersonWeaponMode() && TheCamera.PlayerWeaponMode.Mode != CCam::MODE_AIMWEAPON)
                {
                    if (m_nPedZoom > ZOOM_THREE)
                        m_nPedZoom = ZOOM_ONE;
                    else if (m_nPedZoom < ZOOM_ONE)
                        m_nPedZoom = ZOOM_THREE;

                    static float fInitialDistance = 0.0f;
                    static int nInitialZoom = m_nPedZoom;
                    static float fClicks;
                    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
                    {
                        if (CHID::IsReleased(HID_MAPPING_CAMERA_CLOSER))
                        {
                            fClicks += CHID::GetMappingWeight(HID_MAPPING_CAMERA_CLOSER);
                            if (fClicks >= 1.0f)
                            {
#ifdef SAMP_BUILD
                                m_nPedZoom = (m_nPedZoom <= 1) ? 3 : (m_nPedZoom - 1);
#else
                                m_nPedZoom = CMaths::Max(m_nPedZoom - 1, 1.0f);
#endif
                                fClicks = 0.0f;
                            }
                        }
                        if (CHID::IsReleased(HID_MAPPING_CAMERA_FARTHER))
                        {
                            fClicks -= CHID::GetMappingWeight(HID_MAPPING_CAMERA_FARTHER);
                            if (fClicks <= -1.0f)
                            {
                                m_nPedZoom = CMaths::Min(m_nPedZoom + 1, 3.0f);
                                fClicks = 0.0f;
                            }
                        }
                    }
                    if (CTouchInterface::IsPinchZooming(CTouchInterface::WIDGET_LOOK, NULL, 1))
                    {
                        if (CHID::Implements(HID_MAPPING_CAMERA_CLOSER) &&
                            CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
                        {
                            m_nPedZoom = (m_nPedZoom + 1) % 3 + 1;
                        }
                        else
                        {
                            CWidgetRegionLook *pWidgetRegionLook =
                                (CWidgetRegionLook *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_LOOK);
                            if (pWidgetRegionLook)
                            {
                                if (fInitialDistance == 0.0f)
                                {
                                    fInitialDistance = pWidgetRegionLook->GetPinchDistance();
                                    nInitialZoom = m_nPedZoom;
                                }
                                if (pWidgetRegionLook->GetPinchDistance() - fInitialDistance > 250.0f)
                                    m_nPedZoom = nInitialZoom - 2;
                                else if (pWidgetRegionLook->GetPinchDistance() - fInitialDistance > 125.0f)
                                    m_nPedZoom = nInitialZoom - 1;
                                else if (pWidgetRegionLook->GetPinchDistance() - fInitialDistance < -250.0f)
                                    m_nPedZoom = nInitialZoom + 2;
                                else if (pWidgetRegionLook->GetPinchDistance() - fInitialDistance < -125.0f)
                                    m_nPedZoom = nInitialZoom + 1;
                                m_nPedZoom = CMaths::Min(CMaths::Max(m_nPedZoom, 1.0f), 3.0f);
                            }
                        }
                    }
                    else
                    {
                        fInitialDistance = 0.0f;
                    }
                }

                ReqMode = CCam::MODE_FOLLOWPED;

                switch (m_nPedZoom)
                {
                case ZOOM_ONE:
                    m_fPedZoomBase = Cams[ActiveCam].m_fTargetZoomGroundOne;
                    break;
                case ZOOM_THREE:
                    m_fPedZoomBase = Cams[ActiveCam].m_fTargetZoomGroundThree;
                    break;
                default:
                    m_fPedZoomBase = Cams[ActiveCam].m_fTargetZoomGroundTwo;
                    break;
                }

                if (m_bUseScriptZoomValuePed)
                {
                    if (m_fPedZoomSmoothed < m_fPedZoomValueScript)
                    {
                        m_fPedZoomSmoothed = MIN(m_fPedZoomValueScript,
                                                 m_fPedZoomSmoothed + CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                    }
                    else
                    {
                        m_fPedZoomSmoothed = MAX(m_fPedZoomValueScript,
                                                 m_fPedZoomSmoothed - CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                    }
                    PedTargetCloseHeightOffset = 0.0f;
                }
                else if (m_bFailedCullZoneTestPreviously)
                {
                    static float PedZoomedInVal = 0.5f;
                    if (m_fPedZoomSmoothed < PedZoomedInVal)
                    {
                        m_fPedZoomSmoothed =
                            MIN(PedZoomedInVal, m_fPedZoomSmoothed + CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                    }
                    else
                    {
                        m_fPedZoomSmoothed =
                            MAX(PedZoomedInVal, m_fPedZoomSmoothed - CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                    }
                    PedTargetCloseHeightOffset = 0.7f;
                }
                else
                {
                    if (m_fPedZoomSmoothed < m_fPedZoomBase)
                    {
                        m_fPedZoomSmoothed =
                            MIN(m_fPedZoomBase, m_fPedZoomSmoothed + CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                    }
                    else
                    {
                        m_fPedZoomSmoothed =
                            MAX(m_fPedZoomBase, m_fPedZoomSmoothed - CTimer::GetTimeStep() * CAM_ZOOM_SMOOTH_SPEED);
                    }
                    if (m_nPedZoom == ZOOM_THREE && m_fPedZoomBase == 0.0f)
                        m_fPedZoomSmoothed = m_fPedZoomBase;
                    PedTargetCloseHeightOffset = 0.0f;
                }
                WellBufferMe(PedTargetCloseHeightOffset, &Cams[ActiveCam].m_fCloseInPedHeightOffset,
                             &Cams[ActiveCam].m_fCloseInPedHeightOffsetSpeed, 0.1f, 0.025f, false);

                CAttributeZone *pZoneLikeAGarage = NULL;
                if (CCullZones::CamStairsForPlayer())
                {
                    if ((pZoneLikeAGarage = CCullZones::FindZoneWithStairsAttributeForPlayer()) != NULL)
                        PretendPlayerInAGarage = true;
                }
                if (CGarages::IsPointInAGarageCameraZone(pTargetEntity->GetPosition()) || PretendPlayerInAGarage)
                {
                    if (!m_bGarageFixedCamPositionSet && m_bLookingAtPlayer)
                    {
                        if (pToGarageWeAreIn || PretendPlayerInAGarage)
                        {
                            if (pToGarageWeAreIn)
                            {
                                CObject *pDoor1, *pDoor2;
                                pToGarageWeAreIn->FindDoorsWithGarage(&pDoor1, &pDoor2);
                                if (pDoor1)
                                {
                                    CenterOfDoorOne.x = pDoor1->GetPosition().x;
                                    CenterOfDoorOne.y = pDoor1->GetPosition().y;
                                    CenterOfDoorOne.z = 0.0f;
                                    DoorWeAreUnder = 1;
                                }
                                else if (pDoor2)
                                {
                                    // 9709-9730 have no code in either binary, but something is here: an empty block
                                    // lets the pre-inlining SimplifyCFG sink the z stores (armv7's frame then grows
                                    // from 0x78 to 0xa0) and arm64's inlined GetPosition at 9732 loses its `this`
                                    // unless this path reads the position. What read it can't be told (#2196): a
                                    // CVector local, a reference or one float give the same objects, DWARF and rows
                                    // on both builds
                                    pDoor2->GetPosition();
                                    DoorWeAreUnder = 2;
                                }
                                else
                                {
                                    CenterOfDoorOne.x = pTargetEntity->GetPosition().x;
                                    CenterOfDoorOne.y = pTargetEntity->GetPosition().y;
                                    CenterOfDoorTwo.z = 0.0f;
                                    DoorWeAreUnder = 1;
                                }
                            }
                            else
                            {
                                CenterOfDoorOne = Cams[ActiveCam].Source;
                                if (pZoneLikeAGarage)
                                {
                                    CenterOfGarage = pZoneLikeAGarage->ZoneDef.FindCenter();
                                    bool bFoundExitDirn = true;
                                    CVector vecTestExitDirn = pTargetEntity->GetPosition() - CenterOfGarage;
                                    vecTestExitDirn.z = 0.0f;
                                    vecTestExitDirn.Normalise();
                                    float fMaxZoneDim = MAX(
                                        ABS(pZoneLikeAGarage->ZoneDef.Vec1X) + ABS(pZoneLikeAGarage->ZoneDef.Vec2X),
                                        ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) + ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));
                                    CVector vecTestExitPos =
                                        pTargetEntity->GetPosition() + (2.0f * fMaxZoneDim) * vecTestExitDirn;
                                    if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos,
                                                                       true, false, false, false, false, false, true))
                                    {
                                        vecTestExitPos =
                                            pTargetEntity->GetPosition() - (2.0f * fMaxZoneDim) * vecTestExitDirn;
                                        if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), vecTestExitPos,
                                                                           true, false, false, false, false, false,
                                                                           true))
                                            bFoundExitDirn = false;
                                    }
                                    if (bFoundExitDirn)
                                        CenterOfDoorOne = vecTestExitPos;
                                }
                                DoorWeAreUnder = 1;
                            }

                            if (pToGarageWeAreIn)
                            {
                                CenterOfGarage =
                                    CVector((pToGarageWeAreIn->MinX + pToGarageWeAreIn->MaxX) * 0.5f,
                                            (pToGarageWeAreIn->MinY + pToGarageWeAreIn->MaxY) * 0.5f, 0.0f);
                            }
                            else if (pZoneLikeAGarage)
                            {
                                CenterOfDoorOne.z = 0.0f;
                            }
                            else
                            {
                                CenterOfDoorOne.z = 0.0f;
                                CenterOfGarage =
                                    CVector(pTargetEntity->GetPosition().x, pTargetEntity->GetPosition().y, 0.0f);
                            }

                            if (DoorWeAreUnder == 1)
                                DoorFront = CenterOfDoorOne - CenterOfGarage;
                            else
                                DoorFront = CenterOfDoorTwo - CenterOfGarage;

                            bool GroundFound;
                            float GroundZ = 0.0f;
                            float HeightUp = 3.1f;
                            PlayerPosition = pTargetEntity->GetPosition();
                            GroundZ = CWorld::FindGroundZFor3DCoord(PlayerPosition.x, PlayerPosition.y,
                                                                    PlayerPosition.z, &GroundFound, NULL);
                            if (!GroundFound)
                                GroundZ = PlayerPosition.z - 0.2f;
                            DoorFront.z = 0.0f;

                            if (DoorWeAreUnder == 1)
                            {
                                if (!pToGarageWeAreIn && PretendPlayerInAGarage)
                                {
                                    DoorFront.Normalise();
                                    if (pZoneLikeAGarage)
                                    {
                                        // `3.75f +` at 9813:44, `0.7f *` at :50, the MAX at :51
                                        CamDistanceAwayForGarage =
                                            3.75f + 0.7f * MAX(ABS(pZoneLikeAGarage->ZoneDef.Vec1X) +
                                                                   ABS(pZoneLikeAGarage->ZoneDef.Vec2X),
                                                               ABS(pZoneLikeAGarage->ZoneDef.Vec1Y) +
                                                                   ABS(pZoneLikeAGarage->ZoneDef.Vec2Y));
                                        // the other order than the other three arms: SimplifyCFG then sinks only their
                                        // products (CamDistanceAwayForGarage's location list keeps its `= 3.75f`)
                                        TheCamPosition = CamDistanceAwayForGarage * DoorFront + CenterOfGarage;
                                    }
                                    else
                                    {
                                        CamDistanceAwayForGarage = 3.75f;
                                        TheCamPosition = CenterOfDoorOne + CamDistanceAwayForGarage * DoorFront;
                                    }
                                }
                                else
                                {
                                    DoorFront.Normalise();
                                    TheCamPosition = CenterOfDoorOne + CamDistanceAwayForGarage * DoorFront;
                                }
                            }
                            else
                            {
                                DoorFront.Normalise();
                                TheCamPosition = CenterOfDoorTwo + CamDistanceAwayForGarage * DoorFront;
                            }

                            // m_nPedZoom at 9835:13, the `&&` at :35
                            if (m_nPedZoom == ZOOM_FOUR && !PretendPlayerInAGarage)
                            {
                                TheCamPosition = CenterOfGarage;
                                TheCamPosition.z += FindPlayerPed(-1)->GetPosition().z + 2.1f;
                                // compares with MaxX (0x2c) as the original does
                                if (pToGarageWeAreIn)
                                {
                                    if (TheCamPosition.z > pToGarageWeAreIn->MaxX)
                                        TheCamPosition.z = pToGarageWeAreIn->MaxX;
                                }
                            }
                            else
                            {
                                TheCamPosition.z = GroundZ + HeightUp;
                            }
                            SetCamPositionForFixedMode(TheCamPosition, CVector(0.0f, 0.0f, 0.0f));
                            m_bGarageFixedCamPositionSet = true;
                        }
                        CVector player = PlayerPosition;
                        CVector door1(0.0f, 0.0f, 0.0f);
                        CVector door2(0.0f, 0.0f, 0.0f);
                        CVector directionOfDoor1;
                        CVector directionOfDoor2;
                        CVector doorDir;
                        if (pToGarageWeAreIn)
                        {
                            CObject *pDoor1, *pDoor2;
                            pToGarageWeAreIn->FindDoorsWithGarage(&pDoor1, &pDoor2);
                            if (pDoor1)
                            {
                                door1 = pDoor1->GetRelatedDummy()->GetPosition();
                                directionOfDoor1 = pDoor1->GetRelatedDummy()->GetMatrix().GetRight();
                                doorDir = directionOfDoor1;
                            }
                            if (pDoor2)
                            {
                                door2 = pDoor2->GetRelatedDummy()->GetPosition();
                                directionOfDoor2 = pDoor2->GetRelatedDummy()->GetMatrix().GetRight();
                                doorDir = directionOfDoor2;
                            }
                            CVector posForCamera;
                            if (pDoor1)
                            {
                                if (pDoor2)
                                    posForCamera = door1 + (door2 - door1) * 0.5f;
                                else
                                    posForCamera = door1;
                            }
                            else if (pDoor2)
                            {
                                posForCamera = door2;
                            }
                            else
                            {
                                doorDir = player - CenterOfGarage;
                                doorDir.z = 0.0f;
                                doorDir.Normalise();
                                posForCamera = player;
                            }
                            static float gLenFromDoor = 10.0f;
                            static float gHeightFromDoor = 2.0f;
                            posForCamera += doorDir * -gLenFromDoor;
                            posForCamera.z += gHeightFromDoor;
                            SetCamPositionForFixedMode(posForCamera, CVector(0.0f, 0.0f, 0.0f));
                            m_bGarageFixedCamPositionSet = true;
                        }
                    }

                    if ((CGarages::CameraShouldBeOutside() || PretendPlayerInAGarage) && m_bLookingAtPlayer &&
                        m_bGarageFixedCamPositionSet)
                    {
                        if (pToGarageWeAreIn || PretendPlayerInAGarage)
                        {
                            ReqMode = CCam::MODE_FIXED;
                            m_bPlayerIsInGarage = true;
                        }
                    }
                    else
                    {
                        if (m_bPlayerIsInGarage)
                        {
                            m_bJustCameOutOfGarage = true;
                            m_bPlayerIsInGarage = false;
                        }
                        ReqMode = CCam::MODE_FOLLOWPED;
                    }
                }
                else
                {
                    if (m_bPlayerIsInGarage)
                    {
                        m_bJustCameOutOfGarage = true;
                        m_bPlayerIsInGarage = false;
                    }
                    m_bGarageFixedCamPositionSet = false;
                }

                {
                    Int32 ndx;
                    for (ndx = 0; ndx < 2; ndx++)
                    {
                        if (CWorld::Players[ndx].pPed)
                        {
                            CHID::SetInstanceIndex(ndx);
                            if (PlayerWeaponMode.Mode != CCam::MODE_NONE &&
                                PlayerWeaponMode.Mode != CCam::MODE_HELICANNON_1STPERSON &&
                                PlayerWeaponMode.Mode != CCam::MODE_AIMWEAPON_FROMCAR &&
                                PlayerWeaponMode.Mode != CCam::MODE_AIMWEAPON_ATTACHED &&
                                (PlayerWeaponMode.Mode != CCam::MODE_CAMERA || !FindPlayerPed(-1)->m_pAttachToEntity) &&
                                IsTargetingActive() && GetCurrentCameraPad()->GetExitTargeting())
                            {
                                ClearPlayerWeaponMode();
                            }
                        }
                    }
                    CHID::SetInstanceIndex(0);
                }

                if (FindPlayerPed(-1) && !FindPlayerPed(-1)->m_pAttachToEntity)
                {
                    if ((GetCurrentCameraPad()->CycleWeaponLeftJustDown() &&
                         !CHID::Implements(HID_MAPPING_PREV_WEAPON)) ||
                        (GetCurrentCameraPad()->CycleWeaponRightJustDown() &&
                         !CHID::Implements(HID_MAPPING_NEXT_WEAPON)))
                    {
                        ((CPlayerPed *)FindPlayerPed(-1))->ClearWeaponTarget();
                        FindPlayerPed(-1)->GetPlayerData()->m_bFreeAiming = false;
                    }
                }

                if (m_PlayerMode.Mode != CCam::MODE_NONE)
                    ReqMode = m_PlayerMode.Mode;

                if (PlayerWeaponMode.Mode != CCam::MODE_NONE && PretendPlayerInAGarage == false)
                {
                    if (PlayerWeaponMode.Mode == CCam::MODE_SNIPER ||
                        PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER ||
                        PlayerWeaponMode.Mode == CCam::MODE_M16_1STPERSON ||
                        PlayerWeaponMode.Mode == CCam::MODE_HELICANNON_1STPERSON ||
                        PlayerWeaponMode.Mode == CCam::MODE_CAMERA ||
                        PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
                        Cams[ActiveCam].GetWeaponFirstPersonOn())
                    {
                        ReqMode = PlayerWeaponMode.Mode;
                        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_SEEK_CAR &&
                            ReqMode != CCam::MODE_TOP_DOWN_PED && !Cams[ActiveCam].GetWeaponFirstPersonOn())
                            ReqMode = CCam::MODE_FOLLOWPED;
                    }
                    else if (ReqMode != CCam::MODE_TOP_DOWN_PED)
                    {
                        float Crim_Player_Cam_Angle = 0.0f;
                        float CurrentDistOnGround = 0.0f;
                        float DistanceOnGround = 0.0f;
                        float Length = 0.0f;
                        float CrimToPlayerDist = 0.0f;
                        float PlayerToCamDistance = 0.0f;
                        float PlayerToCrimAngle = 0.0f;
                        float PlayerToCamAngle = 0.0f;
                        bool TargetDyingOrDead;
                        CVector PlayerPos = pTargetEntity->GetPosition();
                        CVector PlayerToCrimVector = m_cvecAimingTargetCoors - PlayerPos;
                        CVector PlayerToCamVector = Cams[ActiveCam].Source - PlayerPos;
                        if (!m_bPlayerIsInGarage || !PretendPlayerInAGarage)
                        {
                            float DistToUseRePedStatus = 0.0f;
                            CPed *pTarget = FindPlayerPed(-1)->GetWeaponLockOnTarget() &&
                                                    FindPlayerPed(-1)->GetWeaponLockOnTarget()->GetIsTypePed()
                                                ? (CPed *)FindPlayerPed(-1)->GetWeaponLockOnTarget()
                                                : NULL;
                            if (FindPlayerPed(-1)->GetWeaponLockOnTarget() ||
                                FindPlayerPed(-1)->GetPlayerData()->m_bFreeAiming ||
                                CHID::IsReleased(HID_MAPPING_ATTACK))
                            {
                                TargetDyingOrDead = false;
                                if (pTarget &&
                                    (pTarget->GetPedState() == PED_DIE || pTarget->GetPedState() == PED_DEAD))
                                {
                                    DistToUseRePedStatus = 3.0f;
                                    TargetDyingOrDead = true;
                                }
                                CrimToPlayerDist = CMaths::Sqrt(PlayerToCrimVector.x * PlayerToCrimVector.x +
                                                                PlayerToCrimVector.y * PlayerToCrimVector.y);
                                PlayerToCamAngle = CGeneral::GetATanOfXY(PlayerToCamVector.x, PlayerToCamVector.y);
                                PlayerToCrimAngle = CGeneral::GetATanOfXY(PlayerToCrimVector.x, PlayerToCrimVector.y);
                                ReqMode = PlayerWeaponMode.Mode;
                                {
                                    float SpecialFixedSyphonDist = 0.0f;
                                    if (ReqMode == CCam::MODE_AIMWEAPON && TargetDyingOrDead &&
                                        FindPlayerPed(-1)->GetWeaponLockOnTarget())
                                    {
                                        if (m_uiTransitionState == 0 ||
                                            Cams[ActiveCam].Mode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
                                        {
                                            if (Cams[ActiveCam].Mode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON &&
                                                FindPlayerPed(-1)->GetWeaponLockOnTarget()->GetIsTypePed())
                                                DistToUseRePedStatus = 4.0f;
                                            if (CrimToPlayerDist < DistToUseRePedStatus)
                                            {
                                                SpecialFixedSyphonDist = 5.6f;
                                                ReqMode = CCam::MODE_SPECIAL_FIXED_FOR_SYPHON;
                                            }
                                        }
                                    }
                                    if (ReqMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
                                    {
                                        if (!PlaceForFixedWhenSniperFound)
                                        {
                                            CVector TheFixedCamPositionToGoTo;
                                            CColPoint TempCol;
                                            CEntity *TempHit = NULL;
                                            TheFixedCamPositionToGoTo = pTargetEntity->GetPosition();
                                            TheFixedCamPositionToGoTo.x +=
                                                SpecialFixedSyphonDist * CMaths::Cos(PlayerToCamAngle);
                                            TheFixedCamPositionToGoTo.y +=
                                                SpecialFixedSyphonDist * CMaths::Sin(PlayerToCamAngle);
                                            TheFixedCamPositionToGoTo.z += 1.15f;
                                            if (CWorld::ProcessLineOfSight(
                                                    pTargetEntity->GetPosition(), TheFixedCamPositionToGoTo, TempCol,
                                                    TempHit, true, false, false, true, false, true, true, false))
                                                SetCamPositionForFixedMode(TempCol.GetPosition(),
                                                                           CVector(0.0f, 0.0f, 0.0f));
                                            else
                                                SetCamPositionForFixedMode(TheFixedCamPositionToGoTo,
                                                                           CVector(0.0f, 0.0f, 0.0f));
                                            PlaceForFixedWhenSniperFound = true;
                                        }
                                    }
                                    else
                                    {
                                        PlaceForFixedWhenSniperFound = false;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (m_bCooperativeCamMode && CWorld::Players[0].pPed && CWorld::Players[1].pPed)
    {
        if (CWorld::Players[0].pPed->m_nPedFlags.bInVehicle && CWorld::Players[1].pPed->m_nPedFlags.bInVehicle &&
            CWorld::Players[0].pPed->m_pMyVehicle && CWorld::Players[1].pPed->m_pMyVehicle)
        {
            if (CWorld::Players[0].pPed->m_pMyVehicle == CWorld::Players[1].pPed->m_pMyVehicle)
            {
                if (m_bAllowShootingWith2PlayersInCar)
                    ReqMode = m_ModeForTwoPlayersSameCarShootingAllowed;
                else
                    ReqMode = m_ModeForTwoPlayersSameCarShootingNotAllowed;
            }
            else
            {
                ReqMode = m_ModeForTwoPlayersSeparateCars;
            }
            pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
        }
        else
        {
            ReqMode = m_ModeForTwoPlayersNotBothInCar;
        }
    }

    bool bJustArrested = false;
    static bool bPreviouslyArrested;
    bool bJustNotArrested = false;
    CPed *PlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;
    if (PlayerPed->GetPedState() == PED_ARRESTED)
    {
        bPreviouslyArrested = true;
    }
    else if (bPreviouslyArrested)
    {
        bJustNotArrested = true;
        bPreviouslyArrested = false;
    }

    if (LastPedState != PED_ARRESTED && PlayerPed->GetPedState() == PED_ARRESTED)
    {
        if (m_nCarZoom != ZOOM_ZERO || !pTargetEntity->GetIsTypeVehicle())
            bJustArrested = true;
    }
    LastPedState = PlayerPed->GetPedState();
    if (bJustArrested)
    {
        // two statements (ResetStatics is at 10190, two lines after ReqMode's store at 10188): ReqMode's store comes
        // first in the IR, and the original stores the shrunk ThePickedArrestMode flag before it
        ReqMode = CCam::MODE_ARRESTCAM_ONE;
        ThePickedArrestMode = CCam::MODE_ARRESTCAM_ONE;
        Cams[ActiveCam].ResetStatics = true;
    }
    else if (PlayerPed->GetPedState() == PED_ARRESTED)
    {
        ReqMode = ThePickedArrestMode;
    }

    // read through CWorld::Players again, not PlayerPed: the original reloads the pointer after the arrest stores, and
    // PlayerPed's DWARF location ends at its first GetPedState
    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_DEAD)
    {
        m_bObbeCinematicCarCamOn = false;
        if (Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY)
        {
            ReqMode = CCam::MODE_PED_DEAD_BABY;
        }
        else if (Cams[ActiveCam].Mode == CCam::MODE_ARRESTCAM_ONE)
        {
            ReqMode = CCam::MODE_ARRESTCAM_ONE;
        }
        else
        {
            bool bUseArrestCam = false;
            if (pTargetEntity->GetIsTypePed())
            {
                CPed *pTempTargetPed = (CPed *)pTargetEntity;
                int i;
                const int N = CEntityScanner::MAX_NUM_ENTITIES;
                CEntity **ppNearbyEntities = pTempTargetPed->GetPedIntelligence()->GetNearbyPeds();
                for (i = 0; i < N; i++)
                {
                    CEntity *pNearbyEntity = ppNearbyEntities[i];
                    if (pNearbyEntity)
                    {
                        CPed *pNearbyPed = (CPed *)pNearbyEntity;
                        CTaskSimpleArrestPed *pTaskArrest =
                            (CTaskSimpleArrestPed *)pNearbyPed->GetPedIntelligence()->FindTaskActiveByType(
                                CTaskTypes::TASK_SIMPLE_ARREST_PED);
                        if (pTaskArrest && pTaskArrest->GetTargetPed() == FindPlayerPed(-1) &&
                            (pNearbyPed->GetPosition() - pTempTargetPed->GetPosition()).Magnitude() < 4.0f)
                        {
                            bUseArrestCam = true;
                            ReqMode = CCam::MODE_ARRESTCAM_ONE;
                            Cams[ActiveCam].ResetStatics = true;
                            break;
                        }
                    }
                }
            }
            if (!bUseArrestCam)
            {
                ReqMode = CCam::MODE_PED_DEAD_BABY;
                Cams[ActiveCam].ResetStatics = true;
            }
        }
    }

    if (m_bRestoreByJumpCut)
    {
        if (ReqMode != CCam::MODE_BEHINDCAR && ReqMode != CCam::MODE_FOLLOWPED && ReqMode != CCam::MODE_SNIPER &&
            ReqMode != CCam::MODE_ROCKETLAUNCHER && ReqMode != CCam::MODE_SYPHON &&
            ReqMode != CCam::MODE_CAM_ON_A_STRING && ReqMode != CCam::MODE_SYPHON_CRIM_IN_FRONT &&
            ReqMode != CCam::MODE_M16_1STPERSON && ReqMode != CCam::MODE_SPECIAL_FIXED_FOR_SYPHON &&
            ReqMode != CCam::MODE_CAMERA && ReqMode != CCam::MODE_ROCKETLAUNCHER_HS &&
            CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
            SetCameraDirectlyBehindForFollowPed_CamOnAString();

        ReqMode = m_iModeToGoTo;
        Cams[ActiveCam].Mode = ReqMode;
        m_bJust_Switched = true;
        Cams[ActiveCam].ResetStatics = true;
        Cams[ActiveCam].ResetKeyboardStatics = true;
        Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
        TIDYREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
        Cams[ActiveCam].CamTargetEntity = pTargetEntity;
        REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
        Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
        Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
        Cams[ActiveCam].m_bCamLookingAtVector = false;
        Cams[ActiveCam].m_vecLastAboveWaterCamPosition = Cams[(ActiveCam + 1) % 2].m_vecLastAboveWaterCamPosition;
        m_bRestoreByJumpCut = false;
        Cams[ActiveCam].ResetStatics = true;
        m_fCarZoomSmoothed = m_fCarZoomBase;
        m_fPedZoomSmoothed = m_fPedZoomBase;
        m_uiTransitionState = 0;
        m_vecDoingSpecialInterPolation = false;
    }

    if (gbModelViewer)
        ReqMode = CCam::MODE_MODELVIEW;

    bool CanTryObbeCam = true;
    if (pTargetEntity)
    {
        if (!pTargetEntity->GetIsTypeVehicle())
        {
            if (m_nPedZoom == ZOOM_FIVE)
                m_bObbeCinematicPedCamOn = true;
        }
        else
        {
            if (m_nCarZoom == ZOOM_FIVE)
                m_bObbeCinematicCarCamOn = true;
        }
    }

    if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        m_bObbeCinematicCarCamOn = true;

    if (pTargetEntity && pTargetEntity->GetIsTypeVehicle())
    {
        CPlayerPed *PlayerPed = FindPlayerPed(-1);
        if (PlayerPed && (PlayerPed->GetPedState() == PED_DEAD || PlayerPed->GetPedState() == PED_ARRESTED))
        {
            CanTryObbeCam = false;
            m_bObbeCinematicPedCamOn = false;
            if (PlayerPed->GetPedState() == PED_ARRESTED)
                ReqMode = CCam::MODE_ARRESTCAM_ONE;
            else if (PlayerPed->GetPedState() == PED_DEAD)
                ReqMode = CCam::MODE_PED_DEAD_BABY;
        }
    }

    if (m_bTargetJustBeenOnTrain || ReqMode == CCam::MODE_SNIPER || ReqMode == CCam::MODE_ROCKETLAUNCHER ||
        ReqMode == CCam::MODE_SYPHON || ReqMode == CCam::MODE_PLAYER_FALLEN_WATER ||
        ReqMode == CCam::MODE_SYPHON_CRIM_IN_FRONT || ReqMode == CCam::MODE_PED_DEAD_BABY ||
        ReqMode == CCam::MODE_ARRESTCAM_ONE || ReqMode == CCam::MODE_ARRESTCAM_TWO ||
        ReqMode == CCam::MODE_M16_1STPERSON || ReqMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON ||
        ReqMode == CCam::MODE_FIGHT_CAM || ReqMode == CCam::MODE_SNIPER_RUNABOUT ||
        ReqMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT || ReqMode == CCam::MODE_1STPERSON_RUNABOUT ||
        ReqMode == CCam::MODE_M16_1STPERSON_RUNABOUT || ReqMode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
        ReqMode == CCam::MODE_HELICANNON_1STPERSON || ReqMode == CCam::MODE_CAMERA ||
        ReqMode == CCam::MODE_ROCKETLAUNCHER_HS || ReqMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS ||
        WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL || m_bJustCameOutOfGarage || m_bPlayerIsInGarage ||
        Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY)
        CanTryObbeCam = false;

    if (m_bForceCinemaCam)
    {
        CanTryObbeCam = true;
        m_bObbeCinematicCarCamOn = true;
    }

    if (m_bObbeCinematicPedCamOn && CanTryObbeCam)
    {
    }
    else if (m_bObbeCinematicCarCamOn && CanTryObbeCam)
    {
        CPostEffects::SpeedFXDisableForThisFrame();
        if (pTargetEntity->GetIsTypeVehicle())
        {
            int32 vehicleType = ((CVehicle *)pTargetEntity)->GetVehicleType();
            if (vehicleType == VEHICLE_TYPE_PLANE)
                ProcessObbeCinemaCameraPlane();
            else if (((CVehicle *)pTargetEntity)->GetVehicleAppearance() == APR_HELI)
                ProcessObbeCinemaCameraHeli();
            else if (vehicleType == VEHICLE_TYPE_BOAT)
                ProcessObbeCinemaCameraBoat();
            else if (vehicleType == VEHICLE_TYPE_TRAIN)
                ProcessObbeCinemaCameraTrain();
            else
                ProcessObbeCinemaCameraCar();
        }
    }
    else
    {
        CanTryObbeCam = false;
        // before the call (inlined from 10432, after this test at 10421): the original reads m_bPlayerIsInGarage
        // ahead of the call's store; nested ifs give the `ands` the outer condition's column
        if (m_bPlayerIsInGarage)
            if (m_bObbeCinematicCarCamOn)
                NeedToDoAJumpCutForGameCam = true;
        DontProcessObbeCinemaCamera();
    }

    if (m_bLookingAtPlayer)
    {
        if (ReqMode == CCam::MODE_TOPDOWN || ReqMode == CCam::MODE_1STPERSON || ReqMode == CCam::MODE_TOP_DOWN_PED)
        {
            NeedToDoAJumpCutForGameCam = true;
        }
        else if (ReqMode == CCam::MODE_CAM_ON_A_STRING || ReqMode == CCam::MODE_BEHINDBOAT)
        {
            // a switch: its compares sit at 10445:4 (the statement) with the mode at :12, and its load is an ldrsh
            switch (Cams[ActiveCam].Mode)
            {
            case CCam::MODE_TOPDOWN:
            case CCam::MODE_TOP_DOWN_PED:
            case CCam::MODE_1STPERSON:
                NeedToDoAJumpCutForGameCam = true;
                break;
            }
        }
        else if (ReqMode == CCam::MODE_FIXED)
        {
            if (Cams[ActiveCam].Mode == CCam::MODE_TOPDOWN)
                NeedToDoAJumpCutForGameCam = true;
        }

        if ((ReqMode == CCam::MODE_AIMWEAPON || ReqMode == CCam::MODE_AIMWEAPON_FROMCAR ||
             ReqMode == CCam::MODE_AIMWEAPON_ATTACHED) &&
            pTargetEntity && pTargetEntity->GetIsTypePed())
        {
            // the DWARF has bIsUsingJetPack as const 0 throughout (its `= true` block folded into a select), the call is
            // at 10466:88 (after `if (pTargetEntity->GetIsTypePed() && `), and the original goes on only without a
            // jetpack and in FOLLOWPED
            bool bIsUsingJetPack = false;
            if (pTargetEntity->GetIsTypePed() && ((CPed *)pTargetEntity)->GetPedIntelligence()->GetTaskJetPack())
                bIsUsingJetPack = true;
            if (ReqMode == CCam::MODE_AIMWEAPON && Cams[ActiveCam].Mode == CCam::MODE_FOLLOWPED && !bIsUsingJetPack)
            {
                float fTargetBeta = 0.0f;
                if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
                    NeedToDoAJumpCutForGameCam = false;
            }
        }

        if ((ReqMode == CCam::MODE_TWOPLAYER && Cams[ActiveCam].Mode != CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING) ||
            (ReqMode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING && Cams[ActiveCam].Mode != CCam::MODE_TWOPLAYER) ||
            (Cams[ActiveCam].Mode == CCam::MODE_TWOPLAYER && ReqMode != CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING) ||
            (Cams[ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING && ReqMode != CCam::MODE_TWOPLAYER))
            NeedToDoAJumpCutForGameCam = true;

        if (ReqMode == CCam::MODE_TOPDOWN)
        {
            if (Cams[ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED || Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY)
                NeedToDoAJumpCutForGameCam = false;
        }
        else if (ReqMode == CCam::MODE_TOP_DOWN_PED)
        {
            if (Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY || Cams[ActiveCam].Mode == CCam::MODE_TOPDOWN)
                NeedToDoAJumpCutForGameCam = false;
        }
        if ((ReqMode == CCam::MODE_SNIPER || ReqMode == CCam::MODE_ROCKETLAUNCHER || ReqMode == CCam::MODE_1STPERSON ||
             ReqMode == CCam::MODE_ARRESTCAM_ONE || ReqMode == CCam::MODE_ARRESTCAM_TWO ||
             ReqMode == CCam::MODE_M16_1STPERSON || ReqMode == CCam::MODE_SNIPER_RUNABOUT ||
             ReqMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT || ReqMode == CCam::MODE_1STPERSON_RUNABOUT ||
             ReqMode == CCam::MODE_M16_1STPERSON_RUNABOUT || ReqMode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
             ReqMode == CCam::MODE_HELICANNON_1STPERSON || ReqMode == CCam::MODE_CAMERA ||
             ReqMode == CCam::MODE_ROCKETLAUNCHER_HS || ReqMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS) &&
            pTargetEntity->GetIsTypePed())
        {
            NeedToDoAJumpCutForGameCam = true;
        }
        else if (ReqMode == CCam::MODE_FIXED && m_bPlayerIsInGarage)
        {
            if (Cams[ActiveCam].Mode == CCam::MODE_SNIPER || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
                Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED ||
                Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON ||
                Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS || PretendPlayerInAGarage ||
                Cams[ActiveCam].Mode == CCam::MODE_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
                Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
                Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT ||
                Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
                Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT || Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
                Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
            {
                if (pTargetEntity && pTargetEntity->GetIsTypeVehicle())
                    NeedToDoAJumpCutForGameCam = true;
            }
        }
        else if (ReqMode == CCam::MODE_FOLLOWPED)
        {
            bool JumpCutForSyphons = false;
            if (Cams[ActiveCam].Mode == CCam::MODE_AIMWEAPON)
            {
                if (((CPed *)pTargetEntity)->CanWeRunAndFireWithWeapon() &&
                    !((CPed *)pTargetEntity)->m_nPedFlags.bIsDucking)
                {
                    float fPedHeading;
                    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
                        m_bJustCameOutOfGarage = true;
                }
            }
            if (Cams[ActiveCam].Mode == CCam::MODE_TOPDOWN || Cams[ActiveCam].Mode == CCam::MODE_SNIPER ||
                Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER || Cams[ActiveCam].Mode == CCam::MODE_1STPERSON ||
                Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY || Cams[ActiveCam].Mode == CCam::MODE_PILLOWS_PAPS ||
                Cams[ActiveCam].Mode == CCam::MODE_ARRESTCAM_ONE || Cams[ActiveCam].Mode == CCam::MODE_ARRESTCAM_TWO ||
                Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED ||
                Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
                Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
                Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT ||
                Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
                Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
                Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
                Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
                Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS || bJustNotArrested)
            {
                if (!m_bJustCameOutOfGarage)
                {
                    if (Cams[ActiveCam].Mode == CCam::MODE_SNIPER ||
                        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
                        Cams[ActiveCam].Mode == CCam::MODE_1STPERSON ||
                        Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
                        Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
                        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
                        Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT ||
                        Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
                        Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
                        Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON ||
                        Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
                        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
                        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
                    {
                        float CamDirection =
                            CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) - HALFPI;
                        ((CPed *)pTargetEntity)->m_fCurrentHeading = CamDirection;
                        ((CPed *)pTargetEntity)->m_fDesiredHeading = CamDirection;
                    }
                    m_bUseTransitionBeta = true;
                    if (Cams[ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED)
                    {
                        CVector CamToPlayer = Cams[ActiveCam].Source - FindPlayerPed(-1)->GetPosition();
                        CamToPlayer.z = 0.0f;
                        CamToPlayer.Normalise();
                        if (CamToPlayer.x == 0.001f && CamToPlayer.y == 0.001f)
                            CamToPlayer.y = 1.0f;
                        Cams[ActiveCam].m_fTransitionBeta = CGeneral::GetATanOfXY(CamToPlayer.x, CamToPlayer.y);
                    }
                    else
                    {
                        Cams[ActiveCam].m_fTransitionBeta =
                            CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) + PI;
                    }
                    NeedToDoAJumpCutForGameCam = true;
                }
            }
        }
        else if (ReqMode == CCam::MODE_PED_DEAD_BABY || ReqMode == CCam::MODE_ARRESTCAM_ONE ||
                 ReqMode == CCam::MODE_ARRESTCAM_TWO || ReqMode == CCam::MODE_LIGHTHOUSE ||
                 // one `= true` block for all five (NeedToDoAJumpCutForGameCam's location list, the shared
                 // `mov r10, #1`); the mode test is the `&&`'s first operand (10622:64)
                 (Cams[ActiveCam].Mode == CCam::MODE_PED_DEAD_BABY && ReqMode != CCam::MODE_PED_DEAD_BABY))
        {
            NeedToDoAJumpCutForGameCam = true;
        }

        if (ReqMode != Cams[ActiveCam].Mode && Cams[ActiveCam].CamTargetEntity == NULL)
            NeedToDoAJumpCutForGameCam = true;

        if (m_bPlayerIsInGarage)
        {
            if (pToGarageWeAreIn && (pToGarageWeAreIn->Type == CGarage::GARAGE_BOMBSHOP1 ||
                                     pToGarageWeAreIn->Type == CGarage::GARAGE_BOMBSHOP2 ||
                                     pToGarageWeAreIn->Type == CGarage::GARAGE_BOMBSHOP3))
            {
                if (pTargetEntity->GetIsTypeVehicle() && pTargetEntity->GetModelIndex() == MODEL_MRWHOOP)
                {
                    if (ReqMode != Cams[ActiveCam].Mode)
                        NeedToDoAJumpCutForGameCam = true;
                }
            }
            if (Cams[ActiveCam].CamTargetEntity)
            {
                CVector v1 = Cams[ActiveCam].CamTargetEntity->GetPosition() - m_vecFixedModeSource;
                CVector v2 = Cams[ActiveCam].CamTargetEntity->GetPosition() - Cams[ActiveCam].Source;
                if (DotProduct(v1, v2) < 0.0f)
                    NeedToDoAJumpCutForGameCam = true;
            }
        }

        if (ReqMode != Cams[ActiveCam].Mode && (m_uiTransitionState == 0 || NeedToDoAJumpCutForGameCam))
        {
            if (NeedToDoAJumpCutForGameCam)
            {
                if (!m_bPlayerIsInGarage || m_bJustCameOutOfGarage)
                {
                    if (ReqMode != CCam::MODE_FOLLOWPED && ReqMode != CCam::MODE_SNIPER &&
                        ReqMode != CCam::MODE_ROCKETLAUNCHER && ReqMode != CCam::MODE_SYPHON &&
                        ReqMode != CCam::MODE_1STPERSON && ReqMode != CCam::MODE_SYPHON_CRIM_IN_FRONT &&
                        ReqMode != CCam::MODE_M16_1STPERSON && ReqMode != CCam::MODE_SPECIAL_FIXED_FOR_SYPHON &&
                        ReqMode != CCam::MODE_CAMERA && ReqMode != CCam::MODE_ROCKETLAUNCHER_HS &&
                        CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
                        SetCameraDirectlyBehindForFollowPed_CamOnAString();
                }
                Cams[ActiveCam].Mode = ReqMode;
                m_bJust_Switched = true;
                Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
                TIDYREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
                Cams[ActiveCam].CamTargetEntity = pTargetEntity;
                REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
                Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
                Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
                Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;
                Cams[ActiveCam].m_vecLastAboveWaterCamPosition =
                    Cams[(ActiveCam + 1) % 2].m_vecLastAboveWaterCamPosition;
                m_fCarZoomSmoothed = m_fCarZoomBase;
                m_fPedZoomSmoothed = m_fPedZoomBase;
                m_uiTransitionState = 0;
                m_vecDoingSpecialInterPolation = false;
                m_bStartInterScript = false;
                Cams[ActiveCam].ResetStatics = true;
            }
            else if (!m_bWaitForInterpolToFinish)
            {
                StartTransition(ReqMode);
            }
        }
        else if (m_uiTransitionState != 0 && ReqMode != Cams[ActiveCam].Mode)
        {
            bool SafeToInterpolate = true;
            CVector PlayerFarAway;
            if (!m_bWaitForInterpolToFinish)
            {
                if (m_bLookingAtPlayer)
                {
                    PlayerFarAway.x = FindPlayerPed(-1)->GetPosition().x - m_cameraMatrix.tx;
                    PlayerFarAway.y = FindPlayerPed(-1)->GetPosition().y - m_cameraMatrix.ty;
                    PlayerFarAway.z = FindPlayerPed(-1)->GetPosition().z - m_cameraMatrix.tz;
                    if (pTargetEntity && pTargetEntity->GetIsTypePed() && PlayerFarAway.Magnitude() > 17.5f &&
                        (ReqMode == CCam::MODE_SYPHON || ReqMode == CCam::MODE_SYPHON_CRIM_IN_FRONT))
                        m_bWaitForInterpolToFinish = true;
                }
                if (m_bWaitForInterpolToFinish)
                    SafeToInterpolate = false;
                if (SafeToInterpolate)
                    StartTransitionWhenNotFinishedInter(ReqMode);
            }
        }
        else if (ReqMode == CCam::MODE_FIXED && pTargetEntity != Cams[ActiveCam].CamTargetEntity && m_bPlayerIsInGarage)
        {
            if (m_uiTransitionState != 0)
                StartTransitionWhenNotFinishedInter(ReqMode);
            else
                StartTransition(ReqMode);
        }
    }
    else
    {
        bool bJumpToFirstPerson = false;
        bool bFirstPersonWeaponActive = false;
        if (m_bEnable1rstPersonCamCntrlsScript || m_bAllow1rstPersonWeaponsCamera)
        {
            if (ReqMode == CCam::MODE_1STPERSON)
            {
                if (Cams[ActiveCam].Mode != CCam::MODE_1STPERSON)
                    bJumpToFirstPerson = true;
            }
            else if ((PlayerWeaponMode.Mode == CCam::MODE_SNIPER ||
                      PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER ||
                      PlayerWeaponMode.Mode == CCam::MODE_1STPERSON ||
                      PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER_HS) &&
                     GetCurrentCameraPad()->GetTarget(false) && m_bAllow1rstPersonWeaponsCamera)
            {
                bJumpToFirstPerson = true;
                bFirstPersonWeaponActive = true;
            }
            else if (Cams[ActiveCam].Mode != m_iModeToGoTo)
            {
                m_bStartInterScript = true;
                m_iTypeOfSwitch = TRANS_JUMP_CUT;
                GetCurrentCameraPad()->EnableControlsCamera();
            }
        }

        if (m_uiTransitionState == 0 && m_bStartInterScript && m_iTypeOfSwitch == TRANS_INTERPOLATION)
        {
            ReqMode = m_iModeToGoTo;
            StartTransition(ReqMode);
        }
        else if (m_uiTransitionState != 0 && m_bStartInterScript && m_iTypeOfSwitch == TRANS_INTERPOLATION)
        {
            ReqMode = m_iModeToGoTo;
            StartTransitionWhenNotFinishedInter(ReqMode);
        }
        else if ((m_bStartInterScript && m_iTypeOfSwitch == TRANS_JUMP_CUT) || bJumpToFirstPerson)
        {
            m_uiTransitionState = 0;
            m_vecDoingSpecialInterPolation = false;
            if (m_bEnable1rstPersonCamCntrlsScript && ReqMode == CCam::MODE_1STPERSON)
                Cams[ActiveCam].Mode = ReqMode;
            else if (bFirstPersonWeaponActive)
                Cams[ActiveCam].Mode = PlayerWeaponMode.Mode;
            else
                Cams[ActiveCam].Mode = m_iModeToGoTo;
            m_bJust_Switched = true;
            Cams[ActiveCam].ResetStatics = true;
            Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
            TIDYREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
            Cams[ActiveCam].CamTargetEntity = pTargetEntity;
            REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
            Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
            Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
            Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;
            Cams[ActiveCam].m_vecLastAboveWaterCamPosition = Cams[(ActiveCam + 1) % 2].m_vecLastAboveWaterCamPosition;
            m_bJust_Switched = true;
            m_fCarZoomSmoothed = m_fCarZoomBase;
            m_fPedZoomSmoothed = m_fPedZoomBase;
        }
    }

    m_bStartInterScript = false;
    if (Cams[ActiveCam].CamTargetEntity == NULL)
    {
        Cams[ActiveCam].CamTargetEntity = pTargetEntity;
        REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    }

    if (Cams[ActiveCam].Mode == CCam::MODE_FLYBY ||
        (pTargetEntity->GetIsTypePed() &&
         (Cams[ActiveCam].Mode == CCam::MODE_SNIPER || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
          Cams[ActiveCam].Mode == CCam::MODE_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
          Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
          Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS)))
    {
        if (FindPlayerPed(-1)->m_nFlags.bIsVisible)
        {
            FindPlayerPed(-1)->m_nFlags.bIsVisible = false;
            CTaskSimpleHoldEntity *pTask = FindPlayerPed(-1)->GetPedIntelligence()->GetTaskHold(false);
            if (pTask && pTask->GetEntityBeingHeld())
                pTask->GetEntityBeingHeld()->m_nFlags.bIsVisible = false;
        }
    }
    else
    {
        FindPlayerPed(-1)->m_nFlags.bIsVisible = true;
    }

    if (Cams[ActiveCam].Mode == CCam::MODE_FIXED)
        FindPlayerPed(-1)->m_nFlags.bIsVisible = gPlayerPedVisible;

    bool JustGoneOutOfObbeCam = false;
    if (!CanTryObbeCam)
    {
        if (WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
        {
            RestoreWithJumpCut();
            JustGoneOutOfObbeCam = true;
            SetCameraDirectlyBehindForFollowPed_CamOnAString();
        }
    }
}

void CamShakeNoPos(CCamera *pCam, float Power)
{
    float CurrentShakeForce =
        pCam->m_fCamShakeForce - (CTimer::GetTimeInMilliseconds() - pCam->m_uiCamShakeStart) * 0.001f;
    CurrentShakeForce = MIN(CurrentShakeForce, 2.0f);
    CurrentShakeForce = MAX(CurrentShakeForce, 0.0f);
    if (Power > CurrentShakeForce)
    {
        pCam->m_fCamShakeForce = Power;
        pCam->m_uiCamShakeStart = CTimer::GetTimeInMilliseconds();
    }
}

void CCamera::CamShake(float Power, float xCoor, float yCoor, float zCoor)
{
    CVector WorkingDist;
    float DistOnGround = 0.0f;
    float DistFromCam = 0.0f;
    WorkingDist.x = Cams[ActiveCam].Source.x - xCoor;
    WorkingDist.y = Cams[ActiveCam].Source.y - yCoor;
    WorkingDist.z = Cams[ActiveCam].Source.z - zCoor;

    DistOnGround = CMaths::Sqrt(WorkingDist.x * WorkingDist.x + WorkingDist.y * WorkingDist.y);
    DistFromCam = CMaths::Sqrt(DistOnGround * DistOnGround + WorkingDist.z * WorkingDist.z);

    DistFromCam = MIN(DistFromCam, 100.0f);

    float CurrentShakeForce = 0.0f;
    float DistanceFactor = 1.0 - DistFromCam * 0.01;

    CurrentShakeForce = m_fCamShakeForce - (CTimer::GetTimeInMilliseconds() - m_uiCamShakeStart) * 0.001f;
    CurrentShakeForce *= DistanceFactor;
    CurrentShakeForce = MIN(CurrentShakeForce, 2.0f);
    CurrentShakeForce = MAX(CurrentShakeForce, 0.0f);

    Power = DistanceFactor * 0.35f * Power;
    if (Power > CurrentShakeForce)
    {
        m_fCamShakeForce = Power;
        m_uiCamShakeStart = CTimer::GetTimeInMilliseconds();
    }
}

void CCamera::ClearPlayerWeaponMode()
{
    PlayerWeaponMode.Mode = CCam::MODE_NONE;
    PlayerWeaponMode.MaxZoom = CCam::PED_MAX_ZOOM_OUT;
    PlayerWeaponMode.MinZoom = CCam::PED_MAX_ZOOM_IN;
    PlayerWeaponMode.Duration = 0.0f;

    if (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPedState() == PED_SNIPER_MODE)
    {
        FindPlayerPed(-1)->SetPedState(PED_IDLE);
    }
}

void CCamera::DontProcessObbeCinemaCamera()
{
    bDidWeProcessAnyCinemaCam = false;
}

void CCamera::GetScreenRect(CRect &rect)
{
    rect.left = 0.0f;
    rect.right = RsGlobal.screenWidth;
    if (m_WideScreenOn)
    {
        rect.top = m_ScreenReductionPercentage / 100.0f * (RsGlobal.screenHeight / 2) - SCALE_HUD_Y(22.0f);
        rect.bottom = RsGlobal.screenHeight - m_ScreenReductionPercentage / 100.0f * (RsGlobal.screenHeight / 2) -
                      SCALE_HUD_Y(14.0f);
    }
    else
    {
        rect.top = 0.0f;
        rect.bottom = RsGlobal.screenHeight;
    }
}

void CCamera::DrawBordersForWideScreen()
{
    CRect screenRect;  // unused (in the DWARF without a location)

    if (GetBlurType() == 0 || GetBlurType() == 2)
        SetMotionBlurAlpha(80);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    float fBarHeight = GetCutsceneBarHeight();
    if (fBarHeight > 0.0f)
    {
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, fBarHeight), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(
            CRect(0.0f, RsGlobal.screenHeight, RsGlobal.screenWidth, RsGlobal.screenHeight - fBarHeight),
            CRGBA(0, 0, 0, 255));
    }
}

float CCamera::GetCutsceneBarHeight()
{
    return CMaths::Max((RsGlobal.screenHeight - RsGlobal.screenWidth * 0.5625f) * 0.5f, 0.0f);
}

void CCamera::Enable1rstPersonCamCntrlsScript()
{
    m_bEnable1rstPersonCamCntrlsScript = true;
}

void CCamera::Enable1rstPersonWeaponsCamera()
{
    m_bAllow1rstPersonWeaponsCamera = true;
}

void CCamera::Fade(float FadeOutTime, Int16 OutOrIn)
{
    m_bFading = true;
    m_iFadingDirection = OutOrIn;
    m_fTimeToFadeOut = FadeOutTime;
    m_uiFadeTimeStarted = CTimer::GetTimeInMilliseconds();

    if (!m_bIgnoreFadingStuffForMusic || OutOrIn == FADE_IN)
    {
        m_bMusicFading = true;
        m_iMusicFadingDirection = OutOrIn;
        m_fTimeToFadeMusic = MIN(MAX(FadeOutTime * 0.3f, 0.3f), FadeOutTime);

        if (OutOrIn == FADE_OUT)
        {
            m_fTimeToWaitToFadeMusic = FadeOutTime - m_fTimeToFadeMusic;
            m_fTimeToFadeMusic = MAX(m_fTimeToFadeMusic - 0.1f, 0.0f);
        }
        else
        {
            m_fTimeToWaitToFadeMusic = 0.0f;
        }
        m_uiFadeTimeStartedMusic = CTimer::GetTimeInMilliseconds();
    }
}

void CCamera::FinishCutscene()
{
    SetPercentAlongCutScene(100.0f);
    m_fPositionAlongSpline = 1.0f;
    m_bcutsceneFinished = true;
}

float CCamera::FindCamFOV()
{
    return Cams[ActiveCam].FOV;
}

bool CCamera::Find3rdPersonCamTargetVector(float fRange, CVector vecGunMuzzle, CVector &vecSource, CVector &vecTarget)
{
    float fScreenAngle, fScreenPosMult;

    fScreenAngle = Cams[ActiveCam].FOV * 0.5f * PI / 180.0f;
    fScreenPosMult = (m_f3rdPersonCHairMultX - 0.5f) * 2.0f;
    float fRightMult = CMaths::Tan(fScreenAngle) * fScreenPosMult;

    fScreenPosMult = (0.5f - m_f3rdPersonCHairMultY) * 2.0f;
    float fUpMult = fScreenPosMult * (1.0f / CDraw::GetAspectRatio()) * CMaths::Tan(fScreenAngle);

    vecSource = Cams[ActiveCam].Source;
    vecTarget = Cams[ActiveCam].Front;

    if (Cams[ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        Cams[ActiveCam].Get_TwoPlayer_AimVector(vecTarget);
    }
    else
    {
        vecTarget += Cams[ActiveCam].Up * fUpMult;
        vecTarget += CrossProduct(Cams[ActiveCam].Front, Cams[ActiveCam].Up) * fRightMult;
        vecTarget.Normalise();
    }

    float fGunVec = DotProduct(vecGunMuzzle - vecSource, vecTarget);
    vecSource += fGunVec * vecTarget;

    vecTarget = vecSource + fRange * vecTarget;

    return true;
}

float CCamera::Find3rdPersonQuickAimPitch()
{
    float fScreenAngle = Cams[ActiveCam].FOV * 0.5f * PI / 180.0f;
    float fScreenPosMult = (0.5f - m_f3rdPersonCHairMultY) * 2.0f;
    float fUpMult = fScreenPosMult * (1.0f / CDraw::GetAspectRatio()) * CMaths::Tan(fScreenAngle);

    float fPitch = Cams[ActiveCam].Alpha + CMaths::ATan(fUpMult);
    return -fPitch;
}

UInt32 CCamera::GetCutSceneFinishTime()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_FLYBY)
        return Cams[ActiveCam].m_uiFinishTime;

    if (Cams[(ActiveCam + 1) % 2].Mode == CCam::MODE_FLYBY)
        return Cams[(ActiveCam + 1) % 2].m_uiFinishTime;

    return 0;
}

Bool8 CCamera::GetFading()
{
    return m_bFading;
}

int CCamera::GetFadingDirection()
{
    if (m_bFading)
    {
        if (m_iFadingDirection == FADE_IN)
            return FADING_IN;
        else
            return FADING_OUT;
    }
    else
        return NOT_FADING;
}

bool8 CCamera::Get_Just_Switched_Status()
{
    return m_bJust_Switched;
}

int CCamera::GetScreenFadeStatus()
{
    if (m_fFloatingFade == 0.0f)
        return CLEAR_SCREEN;
    else if (m_fFloatingFade == 255.0f)
        return DARK_SCREEN;
    else
        return IN_MIDDLE_OF_FADING;
}

CVector *CCamera::GetGameCamPosition()
{
    return &m_vecGameCamPos;
}

bool CCamera::GetLookingLRBFirstPerson()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON && Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
        return true;
    return false;
}

int CCamera::GetLookDirection()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING || Cams[ActiveCam].Mode == CCam::MODE_1STPERSON ||
        Cams[ActiveCam].Mode == CCam::MODE_BEHINDBOAT || Cams[ActiveCam].Mode == CCam::MODE_FOLLOWPED)
    {
        if (Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
            return Cams[ActiveCam].DirectionWasLooking;
    }
    return LOOKING_FORWARD;
}

bool CCamera::GetLookingForwardFirstPerson()
{
    if (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON && Cams[ActiveCam].DirectionWasLooking == LOOKING_FORWARD)
        return true;
    return false;
}

bool CCamera::GetArrPosForVehicleType(int eTypeOfVehicle, int &ArrPosResult)
{
    switch (eTypeOfVehicle)
    {
    case APR_CAR:
        ArrPosResult = 0;
        break;
    case APR_BIKE:
        ArrPosResult = 1;
        break;
    case APR_HELI:
        ArrPosResult = 2;
        break;
    case APR_BOAT:
        ArrPosResult = 4;
        break;
    case APR_PLANE:
        ArrPosResult = 3;
        break;
    default:
        return false;
    }
    return true;
}

float CCamera::GetPositionAlongSpline()
{
    return m_fPositionAlongSpline;
}

void CCamera::InitialiseCameraForDebugMode()
{
}

bool CCamera::IsItTimeForNewcam(Int32 MovieCamMode, Int32 TimeWhenStarted)
{
    CVector Diff;
    float NearClipWheelCam = 0.6f;
    float NearClipCarOnFloor = 0.0f;

    if (MovieCamMode < 0)
        return true;

    static float maxTimeForAnyCam = 20000.0f;
    static float aNewReasonableMaxTimeForSomeCams = 15000.0f;

    float t = CTimer::GetTimeInMilliseconds();
    float tExpired = t - TimeWhenStarted;

    if (tExpired > maxTimeForAnyCam)
        return true;

    float fStickX = CPad::GetPad(0)->CinemaCamera();

    static bool gRightStickCinematicCameraSwitchReturnedToZero;
    float stickXAbs = CMaths::Abs(fStickX);
    float stickRange = 128.0f;
    if (stickXAbs > stickRange * 0.25f)
    {
        if (stickXAbs > stickRange * 0.75f && !gRightStickCinematicCameraSwitchReturnedToZero)
        {
            if (fStickX > 0.0f)
                gCinematicModeSwitchDir = 1;
            else
                gCinematicModeSwitchDir = -1;
            gRightStickCinematicCameraSwitchReturnedToZero = true;
            return true;
        }
    }
    else
    {
        gRightStickCinematicCameraSwitchReturnedToZero = false;
    }

    switch (MovieCamMode)
    {
    case MOVIECAM0:
    {
        CVehicle *pVehicle = FindPlayerVehicle(-1, false);
        if (pVehicle)
        {
            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }

            if (pVehicle->GetModelIndex() == MODEL_RHINO)
                return true;

            if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), Cams[ActiveCam].Source, true, false, false,
                                               false, false, false, false))
                return true;
        }
        if (CTimer::GetTimeInMilliseconds() > TimeWhenStarted + MOVIECAM0_DURATION_MS)
            return true;

        RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_SMALL);
        break;
    }
    case MOVIECAM1:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (FindPlayerVehicle(-1, false))
        {
            if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }
        }
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors(-1) - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if ((Diff.Magnitude() > MOVIECAM1_MAX_DIST && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f) ||
            Diff.Magnitude() < MOVIECAM1_MIN_DIST)
            return true;
        break;
    case MOVIECAM2:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (FindPlayerVehicle(-1, false))
        {
            if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }
        }
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors(-1) - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() < MOVIECAM2_MIN_DIST)
        {
            float TempNearClip = Diff.Magnitude() * 0.5f;
            TempNearClip = MAX(TempNearClip, CAM_NEAR_CLIP_CLOSE);
            SetNearClipScript(TempNearClip);
        }
        if ((Diff.Magnitude() > MOVIECAM2_MAX_DIST && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f) ||
            Diff.Magnitude() < MOVIECAM2_MIN_DIST)
            return true;
        RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_SMALL);
        break;
    case MOVIECAM3:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors(-1) - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > MOVIECAM3_MAX_DIST && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f)
            return true;
        RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_SMALL);
        break;
    case MOVIECAM4:
        if (CTimer::GetTimeInMilliseconds() > TimeWhenStarted + MOVIECAM4_DURATION_MS)
            return true;
        break;
    case MOVIECAM5:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (FindPlayerVehicle(-1, false))
        {
            if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }
        }
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors(-1) - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > MOVIECAM5_MAX_DIST && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f)
            return true;
        break;
    case MOVIECAM6:
        if (CTimer::GetTimeInMilliseconds() > TimeWhenStarted + MOVIECAM6_DURATION_MS)
            return true;
        break;
    case MOVIECAM7:
        if (CTimer::GetTimeInMilliseconds() > TimeWhenStarted + MOVIECAM7_MIN_DURATION_MS &&
            !FindPlayerVehicle(-1, false)->GetIsOnScreen())
            return true;
        break;
    case MOVIECAM8:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (FindPlayerVehicle(-1, false))
        {
            if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return true;
            }
        }
        if (!CWorld::GetIsLineOfSightClear(pTargetEntity->GetPosition(), Cams[ActiveCam].Source, true, false, false,
                                           false, false, false, false))
            return true;
        if (CTimer::GetTimeInMilliseconds() > TimeWhenStarted + MOVIECAM8_DURATION_MS)
            return true;
        SetNearClipScript(NearClipWheelCam);
        break;
    // five empty labels, from the line table's gap between case 8 and case 15 (the values are unknowable; any five
    // the switch doesn't handle do): SimplifyCFG drops them and moves cases 29..25 into their slots, which puts case
    // 24 (its inlined TheCamera load) first in instruction selection's order, as the literal pool has it. Six labels
    // would move 24 too.
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
        break;
    case MOVIECAM15:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!FindPlayerVehicle(-1, false))
            break;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors(-1) - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if ((Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_ONE && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f) ||
            Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_ONE)
            return true;
        break;
    case MOVIECAM16:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!FindPlayerVehicle(-1, false))
            break;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors(-1) - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_TWO || Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_TWO)
            return true;
        break;
    case MOVIECAM17:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!FindPlayerVehicle(-1, false))
            break;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors(-1) - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if ((Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_THREE && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f) ||
            Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_THREE)
            return true;
        break;
    case MOVIECAM18:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors(-1) - m_vecFixedModeSource;
        if (Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FOUR || Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FOUR)
            return true;
        break;
    case MOVIECAM19:
        if (tExpired > aNewReasonableMaxTimeForSomeCams)
            return true;
        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), m_vecFixedModeSource, true, false, false, false, false,
                                           false, false))
            return true;
        Diff = FindPlayerCoors(-1) - m_vecFixedModeSource;
        Diff.z = 0.0f;
        if (Diff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FIVE || Diff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FIVE)
            return true;
        break;
    case MOVIECAM20:
        if (!Cams[ActiveCam].Process_DW_HeliChaseCam(false))
            return true;
        break;
    case MOVIECAM21:
        if (!Cams[ActiveCam].Process_DW_CamManCam(false))
            return true;
        break;
    case MOVIECAM22:
        if (!Cams[ActiveCam].Process_DW_BirdyCam(false))
            return true;
        break;
    case MOVIECAM23:
        if (!Cams[ActiveCam].Process_DW_PlaneSpotterCam(false))
            return true;
        break;
    case MOVIECAM24:
        if (!Cams[ActiveCam].Process_DW_DogFightCam(false))
            return true;
        break;
    case MOVIECAM25:
        if (!Cams[ActiveCam].Process_DW_FishCam(false))
            return true;
        break;
    case MOVIECAMPLANE1:
        if (!Cams[ActiveCam].Process_DW_PlaneCam1(false))
            return true;
        break;
    case MOVIECAMPLANE2:
        if (!Cams[ActiveCam].Process_DW_PlaneCam2(false))
            return true;
        break;
    case MOVIECAMPLANE3:
        if (!Cams[ActiveCam].Process_DW_PlaneCam3(false))
            return true;
        break;
    case CAM_ON_A_STRING_LAST_RESORT:
        if (CTimer::GetTimeInMilliseconds() > TimeWhenStarted + MOVIECAM_LAST_RESORT_DURATION_MS)
            return true;
        break;
    }
    return false;
}

float CCamera::CalculateGroundHeight(uint32 nBoundBoxPos)
{
    static float fGroundHeight;
    static float fGroundHeightBase;
    static float fGroundHeightTop;
    static CVector fLastPosnCalcuation(0.0f, 0.0f, 0.0f);
    CVector camPosn = GetPosition();

    if (CMaths::Abs(fLastPosnCalcuation.x - camPosn.x) > 20.0f ||
        CMaths::Abs(fLastPosnCalcuation.y - camPosn.y) > 20.0f ||
        CMaths::Abs(fLastPosnCalcuation.z - camPosn.z) > 20.0f)
    {
        CColPoint TestColPoint;
        CEntity *pTestEntity;

        camPosn.z = 1000.0f;
        if (CWorld::ProcessVerticalLine(camPosn, -1000.0f, TestColPoint, pTestEntity, true, false, false, false, true,
                                        false, NULL))
        {
            fGroundHeight = TestColPoint.m_vecPosition.z;
            fGroundHeightTop = pTestEntity->GetPosition().z +
                               CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMax.z;

            if (CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMax.x -
                        CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMin.x >
                    120.0f ||
                CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMax.y -
                        CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMin.y >
                    120.0f)
            {
                fGroundHeightBase = TestColPoint.m_vecPosition.z;
            }
            else
            {
                fGroundHeightBase = pTestEntity->GetPosition().z;
                fGroundHeightBase += CModelInfo::GetColModel(pTestEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
            }

            if (fGroundHeightBase < 0.0f)
                fGroundHeightBase = 0.0f;
        }
        fLastPosnCalcuation = GetPosition();
    }

    switch (nBoundBoxPos)
    {
    case 0:
        return fGroundHeightBase;
    case 1:
        return fGroundHeight;
    case 2:
        return fGroundHeightTop;
    default:
        return fGroundHeightBase;
    }
}

void ResetMadeInvisibleObjects();

void CCamera::Process()
{
    ResetMadeInvisibleObjects();

    CVector Right;
    CVector FinalSource, FinalFront, FinalUp, DebugFinalSource, DebugFinalFront, DebugFinalUp, FudgedTargetCoors;
    CVector TestTempRight;
    CVector TempTargetWhenInterPol;
    UInt16 Random;
    UInt32 TimeInInterpolation;
    float InterValue = 0.0f, CurrentShakeForce = 0.0f;
    float FinalFOV = 1.0f, DebugFinalFOV = 1.0f;
    float BetaBefore = 0.0f;
    float BetaAfter = 0.0f;
    float BetaDiff = 0.0f;
    static float MinDistCamAwayFromPlayWhenInter = 1.3f;
    float Length = 0.0f;
    bool WasDoingACarLookThingy = false;
    static bool WasPreviouslyInterSyhonFollowPed = false;

    m_bJust_Switched = false;

    m_RealPreviousCameraPosition = GetPosition();

    if (m_bLookingAtPlayer || m_bTargetJustBeenOnTrain || WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
        UpdateTargetEntity();

    if (pTargetEntity == NULL)
    {
        pTargetEntity = FindPlayerPed(-1);
        REGREF(pTargetEntity, &pTargetEntity);
    }
    if (Cams[ActiveCam].CamTargetEntity == NULL)
    {
        Cams[ActiveCam].CamTargetEntity = pTargetEntity;
        REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    }
    if (Cams[(ActiveCam + 1) % 2].CamTargetEntity == NULL)
    {
        Cams[(ActiveCam + 1) % 2].CamTargetEntity = pTargetEntity;
        REGREF(Cams[(ActiveCam + 1) % 2].CamTargetEntity, &Cams[(ActiveCam + 1) % 2].CamTargetEntity);
    }

    CamControl();

    TheCamera.ProcessScriptedCommands();

    ProcessFade();
    if (m_bMusicFading)
        ProcessMusicFade();
    if (m_WideScreenOn)
        ProcessWideScreenOn();

    RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_DEFAULT);

    if (Cams[ActiveCam].Front.x == 0.0f && Cams[ActiveCam].Front.y == 0.0f)
        BetaBefore = 0.0f;
    else
        BetaBefore = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);

    Cams[ActiveCam].Process();

    if (Cams[ActiveCam].Front.x == 0.0f && Cams[ActiveCam].Front.y == 0.0f)
        BetaAfter = 0.0f;
    else
        BetaAfter = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);

    if (m_uiTransitionState)
    {
        if (CTimer::GetTimeInMilliseconds() > m_uiTimeTransitionStart + m_uiTransitionDuration)
        {
            m_uiTransitionState = 0;
            m_vecDoingSpecialInterPolation = false;
            m_bWaitForInterpolToFinish = false;
        }
    }

    if (m_bUseNearClipScript)
        RwCameraSetNearClipPlane(Scene.camera, m_fNearClipScript);

    BetaDiff = BetaAfter - BetaBefore;
    while (BetaDiff >= PI)
        BetaDiff -= TWOPI;
    while (BetaDiff < -PI)
        BetaDiff += TWOPI;

    if (CMaths::Abs(BetaDiff) > 0.3f)
        m_bJust_Switched = true;

    if (Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD && pTargetEntity->GetIsTypeVehicle())
        WasDoingACarLookThingy = true;

    ProcessShake();

    if (m_uiTransitionState == 0 || WasDoingACarLookThingy)
    {
        FinalSource = Cams[ActiveCam].Source;
        FinalUp = Cams[ActiveCam].Up;
        if (m_bMoveCamToAvoidGeom)
        {
            FinalSource += m_vecClearGeometryVec;
            FinalFront = Cams[ActiveCam].m_cvecTargetCoorsForFudgeInter - FinalSource;
            FinalFront.Normalise();
            CVector TempRight = CrossProduct(FinalFront, FinalUp);
            TempRight.Normalise();
            FinalUp = CrossProduct(TempRight, FinalFront);
            FinalUp.Normalise();
        }
        else
        {
            FinalFront = Cams[ActiveCam].Front;
            FinalUp = Cams[ActiveCam].Up;
        }
        FinalFOV = Cams[ActiveCam].FOV;
    }
    else
    {
        float InterFraction = 0.0f;
        float TargetInterFraction = 0.0f;
        float TempBeta = 0.0f;
        float TemporaryDistanceGround = 0.0f;
        CVector TempDistanceVec;

        TimeInInterpolation = CTimer::GetTimeInMilliseconds() - m_uiTimeTransitionStart;
        if (TimeInInterpolation >= m_uiTransitionDuration)
            TimeInInterpolation = m_uiTransitionDuration;
        InterFraction = (float)TimeInInterpolation / m_uiTransitionDuration;

        float TempInterValue = (float)TimeInInterpolation / m_uiTransitionDurationTargetCoors;
        TargetInterFraction = MIN(TempInterValue, 1.0f);

        if (TargetInterFraction <= m_fFractionInterToStopMovingTarget)
        {
            if (m_fFractionInterToStopMovingTarget == 0.0f)
                TempInterValue = 0.0f;
            else
                TempInterValue =
                    (m_fFractionInterToStopMovingTarget - TargetInterFraction) / m_fFractionInterToStopMovingTarget;
            InterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);
            m_vecTargetWhenInterPol = m_cvecStartingTargetForInterPol + m_cvecTargetSpeedAtStartInter * InterValue;
            TempTargetWhenInterPol = m_vecTargetWhenInterPol;
        }
        else if (TargetInterFraction > m_fFractionInterToStopMovingTarget)
        {
            if (m_fFractionInterToStopCatchUpTarget == 0.0f)
                TempInterValue = 1.0f;
            else
                TempInterValue =
                    (TargetInterFraction - m_fFractionInterToStopMovingTarget) / m_fFractionInterToStopCatchUpTarget;
            InterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);
            if (m_fFractionInterToStopMovingTarget == 0.0f)
                m_vecTargetWhenInterPol = m_cvecStartingTargetForInterPol;
            TempTargetWhenInterPol =
                m_vecTargetWhenInterPol +
                (Cams[ActiveCam].m_cvecTargetCoorsForFudgeInter - m_vecTargetWhenInterPol) * InterValue;
        }

        if (InterFraction <= m_fFractionInterToStopMoving)
        {
            if (m_fFractionInterToStopMoving == 0.0f)
                TempInterValue = 0.0f;
            else
                TempInterValue = (m_fFractionInterToStopMoving - InterFraction) / m_fFractionInterToStopMoving;
            InterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);
            m_vecSourceWhenInterPol = m_cvecStartingSourceForInterPol + m_cvecSourceSpeedAtStartInter * InterValue;
            if (m_bLookingAtPlayer)
            {
                CVector TempForGroundDist = m_vecSourceWhenInterPol - TempTargetWhenInterPol;
                if (TempForGroundDist.Magnitude2D() < MinDistCamAwayFromPlayWhenInter)
                {
                    float VecAngle = CGeneral::GetATanOfXY(TempForGroundDist.x, TempForGroundDist.y);
                    m_vecSourceWhenInterPol.x =
                        TempTargetWhenInterPol.x + CMaths::Cos(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                    m_vecSourceWhenInterPol.y =
                        TempTargetWhenInterPol.y + CMaths::Sin(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                }
            }
            m_vecUpWhenInterPol = m_cvecStartingUpForInterPol + m_cvecUpSpeedAtStartInter * InterValue;
            m_fFOVWhenInterPol = m_fStartingFOVForInterPol + InterValue * m_fFOVSpeedAtStartInter;
            if (m_fFOVWhenInterPol == 0.0f)
                m_fFOVWhenInterPol = 1.0f;

            FinalSource = m_vecSourceWhenInterPol;
            FinalFront = TempTargetWhenInterPol - FinalSource;
            StoreValuesDuringInterPol(FinalSource, m_vecTargetWhenInterPol, m_vecUpWhenInterPol, m_fFOVWhenInterPol);
            FinalFront.Normalise();
            if (m_bLookingAtPlayer)
                FinalUp = CVector(0.0f, 0.0f, 1.0f);
            else
                FinalUp = m_vecUpWhenInterPol;
            FinalUp.Normalise();

            if (Cams[ActiveCam].Mode != CCam::MODE_TOPDOWN && Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
            {
                FinalFront.Normalise();
                FinalUp.Normalise();
                TestTempRight = CrossProduct(FinalFront, FinalUp);
                TestTempRight.Normalise();
                FinalUp = CrossProduct(TestTempRight, FinalFront);
                FinalUp.Normalise();
            }
            else
            {
                FinalFront.Normalise();
                TestTempRight = CVector(-1.0f, 0.0f, 0.0f);
                FinalUp = CrossProduct(FinalFront, TestTempRight);
                FinalUp.Normalise();
            }
            FinalFOV = m_fFOVWhenInterPol;
        }
        else if (InterFraction <= 1.0f && InterFraction > m_fFractionInterToStopMoving)
        {
            if (m_fFractionInterToStopCatchUp == 0.0f)
                TempInterValue = 1.0f;
            else
                TempInterValue = (InterFraction - m_fFractionInterToStopMoving) / m_fFractionInterToStopCatchUp;
            InterValue = 0.5f - 0.5f * CMaths::Cos(TempInterValue * PI);

            FinalSource = m_vecSourceWhenInterPol + (Cams[ActiveCam].Source - m_vecSourceWhenInterPol) * InterValue;
            if (m_bLookingAtPlayer)
            {
                CVector TempForGroundDist = FinalSource - TempTargetWhenInterPol;
                if (TempForGroundDist.Magnitude2D() < MinDistCamAwayFromPlayWhenInter)
                {
                    float VecAngle = CGeneral::GetATanOfXY(TempForGroundDist.x, TempForGroundDist.y);
                    FinalSource.x = TempTargetWhenInterPol.x + CMaths::Cos(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                    FinalSource.y = TempTargetWhenInterPol.y + CMaths::Sin(VecAngle) * MinDistCamAwayFromPlayWhenInter;
                }
            }
            FinalFOV = m_fFOVWhenInterPol + InterValue * (Cams[ActiveCam].FOV - m_fFOVWhenInterPol);
            FinalUp = m_vecUpWhenInterPol + (Cams[ActiveCam].Up - m_vecUpWhenInterPol) * InterValue;
            TempBeta = Cams[ActiveCam].m_fTrueBeta - m_fBetaWhenInterPol;
            MakeAngleLessThan180(TempBeta);

            FinalFront = TempTargetWhenInterPol - FinalSource;
            StoreValuesDuringInterPol(FinalSource, TempTargetWhenInterPol, FinalUp, FinalFOV);
            FinalFront.Normalise();
            if (m_bLookingAtPlayer)
                FinalUp = CVector(0.0f, 0.0f, 1.0f);

            if (Cams[ActiveCam].Mode != CCam::MODE_TOPDOWN && Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
            {
                FinalFront.Normalise();
                FinalUp.Normalise();
                TestTempRight = CrossProduct(FinalFront, FinalUp);
                TestTempRight.Normalise();
                FinalUp = CrossProduct(TestTempRight, FinalFront);
                FinalUp.Normalise();
            }
            else
            {
                FinalFront.Normalise();
                TestTempRight = CVector(-1.0f, 0.0f, 0.0f);
                FinalUp = CrossProduct(FinalFront, TestTempRight);
                FinalUp.Normalise();
            }
            FinalFOV = m_fFOVWhenInterPol;
        }

        CVector VecForBetaAlpha = FinalSource - TempTargetWhenInterPol;
        float DistOnGround =
            CMaths::Sqrt(VecForBetaAlpha.x * VecForBetaAlpha.x + VecForBetaAlpha.y * VecForBetaAlpha.y);
        float TempTrueAlpha = CGeneral::GetATanOfXY(DistOnGround, VecForBetaAlpha.z);
        float TempTrueBeta = CGeneral::GetATanOfXY(VecForBetaAlpha.x, VecForBetaAlpha.y);

        Cams[ActiveCam].KeepTrackOfTheSpeed(FinalSource, TempTargetWhenInterPol, FinalUp, TempTrueAlpha, TempTrueBeta,
                                            FinalFOV);
    }

    if (m_uiTransitionState && !m_bLookingAtVector && m_bLookingAtPlayer && !CCullZones::CamStairsForPlayer() &&
        !m_bPlayerIsInGarage)
    {
        CColPoint CollisionPoint;
        CEntity *pHitEntity = NULL;
        if (CWorld::ProcessLineOfSight(pTargetEntity->GetPosition(), FinalSource, CollisionPoint, pHitEntity, true,
                                       false, false, true, false, true, true, false) == true)
        {
            FinalSource = CollisionPoint.GetPosition();
            RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_CLOSE);
        }
    }

    if (CMBlur::Drunkness > 0.0f)
    {
        float drunk;
        drunk = CMBlur::Drunkness * -0.02f;
        float angle = DrunkRotation * PI / 180.0f;
        FinalSource.x += drunk * CMaths::Cos(angle);
        FinalSource.z += drunk * CMaths::Sin(angle);

        FinalUp.Normalise();
        drunk = CMBlur::Drunkness * 0.05f;
        FinalUp.x += CMaths::Cos(angle) * drunk;
        FinalUp.y += CMaths::Sin(angle) * drunk;
        FinalUp.Normalise();

        FinalFront.Normalise();
        drunk = CMBlur::Drunkness * -0.1f;
        FinalFront.x += CMaths::Cos(angle) * drunk;
        FinalFront.y += CMaths::Sin(angle) * drunk;
        FinalFront.Normalise();

        TestTempRight = CrossProduct(FinalFront, FinalUp);
        TestTempRight.Normalise();
        FinalUp = CrossProduct(TestTempRight, FinalFront);
        FinalUp.Normalise();

        DrunkRotation += 5.0f;
    }

    Right = CrossProduct(FinalUp, FinalFront);

    m_cameraMatrix.xx = Right.x;
    m_cameraMatrix.xy = FinalFront.x;
    m_cameraMatrix.xz = FinalUp.x;
    m_cameraMatrix.yx = Right.y;
    m_cameraMatrix.yy = FinalFront.y;
    m_cameraMatrix.yz = FinalUp.y;
    m_cameraMatrix.zx = Right.z;
    m_cameraMatrix.zy = FinalFront.z;
    m_cameraMatrix.zz = FinalUp.z;
    m_cameraMatrix.tx = FinalSource.x;
    m_cameraMatrix.ty = FinalSource.y;
    m_cameraMatrix.tz = FinalSource.z;

    CurrentShakeForce = m_fCamShakeForce - (CTimer::GetTimeInMilliseconds() - m_uiCamShakeStart) * 0.00028f;
    CurrentShakeForce = MIN(CurrentShakeForce, 2.0f);
    CurrentShakeForce = MAX(CurrentShakeForce, 0.0f);
    const float blur_delta = CurrentShakeForce;
    Random = CGeneral::GetRandomNumber();
    InterValue = CurrentShakeForce * 0.1f;
    m_cameraMatrix.tx += InterValue * ((Random & 0xF) - 7);
    m_cameraMatrix.ty += InterValue * (((Random & 0xF0) >> 4) - 7);
    m_cameraMatrix.tz += InterValue * (((Random & 0xF00) >> 8) - 7);

    if (InterValue > 0.0f && GetBlurType() != 1)
    {
        int32 alpha = (int32)(blur_delta * 255.0f) + 25;
        if (alpha > 150)
            alpha = 150;
        SetMotionBlurAlpha(alpha);
    }

    static bool bBlurSet = false;
    if (Cams[ActiveCam].Mode == CCam::MODE_1STPERSON && FindPlayerVehicle(-1, false) &&
        FindPlayerVehicle(-1, false)->GetMatrix().zz < 0.2f)
    {
        SetMotionBlur(255, 255, 255, 240, 1);
        bBlurSet = true;
    }
    else if (bBlurSet)
    {
        bBlurSet = false;
    }

    CDraw::SetFOV(FinalFOV, m_WideScreenOn);

    CalculateDerivedValues(false, true);

    CopyCameraMatrixToRWCam(false);

    m_vecGameCamPos.x = m_cameraMatrix.tx;
    m_vecGameCamPos.y = m_cameraMatrix.ty;
    m_vecGameCamPos.z = m_cameraMatrix.tz;

    UpdateSoundDistances();

    if (CCutsceneMgr::IsCutsceneRunning() && !CCutsceneMgr::UsesLodMultiplier())
        LODDistMultiplier = 1.0f;
    else
        LODDistMultiplier = CAM_DEFAULT_FOV / CDraw::GetFOV();
    GenerationDistMultiplier = LODDistMultiplier;
    LODDistMultiplier *= CRenderer::GetLodDistanceScale() * 0.8f;
    GenerationDistMultiplier *= 0.875f;

    float farclip = Scene.camera->farPlane;
    farclip *= 100.0f;
    int32 nd = farclip;
    farclip = nd / 100.0f;
    RwCameraSetFarClipPlane(Scene.camera, farclip);

    CDraw::SetNearClipZ(m_pRwCamera->nearPlane);
    CDraw::SetFarClipZ(m_pRwCamera->farPlane);

    if (m_bJustInitalised || m_bJust_Switched == true)
    {
        m_PreviousCameraPosition.x = m_cameraMatrix.tx;
        m_PreviousCameraPosition.y = m_cameraMatrix.ty;
        m_PreviousCameraPosition.z = m_cameraMatrix.tz;
        m_bJustInitalised = false;
    }

    CVector DistDiff(m_cameraMatrix.tx - m_PreviousCameraPosition.x, m_cameraMatrix.ty - m_PreviousCameraPosition.y,
                     m_cameraMatrix.tz - m_PreviousCameraPosition.z);
    m_CameraSpeedSoFar += CMaths::Sqrt(DistDiff.x * DistDiff.x + DistDiff.y * DistDiff.y + DistDiff.z * DistDiff.z);
    m_iNumFramesSoFar++;
    if (m_iNumFramesSoFar == m_iWorkOutSpeedThisNumFrames)
    {
        m_CameraAverageSpeed = m_CameraSpeedSoFar / m_iNumFramesSoFar;
        m_CameraSpeedSoFar = 0.0f;
        m_iNumFramesSoFar = 0;
    }
    m_PreviousCameraPosition.x = m_cameraMatrix.tx;
    m_PreviousCameraPosition.y = m_cameraMatrix.ty;
    m_PreviousCameraPosition.z = m_cameraMatrix.tz;

    float OrientPlusPi = Orientation + PI;
    if (Cams[ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
    {
        if (Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
        {
            Cams[ActiveCam].Source = Cams[ActiveCam].SourceBeforeLookBehind;
            Orientation = OrientPlusPi;
        }
    }

    if (m_uiTransitionState)
    {
        if (Cams[(ActiveCam + 1) % 2].CamTargetEntity && pTargetEntity)
        {
            if (pTargetEntity->GetIsTypePed() && !Cams[(ActiveCam + 1) % 2].CamTargetEntity->GetIsTypeVehicle() &&
                Cams[ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED)
            {
                if (Cams[(ActiveCam + 1) % 2].DirectionWasLooking != LOOKING_FORWARD)
                {
                    Cams[(ActiveCam + 1) % 2].Source = Cams[ActiveCam % 2].SourceBeforeLookBehind;
                    Orientation = OrientPlusPi;
                }
            }
        }
    }

    m_bCameraJustRestored = false;
    m_bMoveCamToAvoidGeom = false;

    float LocalWaterHeight;
    CVector TestPos = GetPosition() + 0.4f * GetForward();
    bool bWaterFound = CWaterLevel::GetWaterLevel(TestPos.x, TestPos.y, TestPos.z, &LocalWaterHeight, true, NULL);

    if (bWaterFound && LocalWaterHeight >= TestPos.z - 0.6f)
    {
        CWeather::WaterDepth = MAX(LocalWaterHeight - TestPos.z, 0.0f);
        if (LocalWaterHeight > TestPos.z + 0.6f)
            CWeather::UnderWaterness = 1.0f;
        else
            CWeather::UnderWaterness = 1.0f - (TestPos.z - (LocalWaterHeight - 0.6f)) / 1.2f;
    }
    else
        CWeather::UnderWaterness = 0.0f;
}

void CCamera::CopyCameraMatrixToRWCam(bool bMirrorCam)
{
    RwFrame *cameraFrame = RwCameraGetFrame(m_pRwCamera);
    RwMatrix *cameraMatrix = RwFrameGetMatrix(cameraFrame);

    if (!bMirrorCam)
        m_cameraMatrixOld.UpdateMatrix(cameraMatrix);

    cameraMatrix->pos.x = m_cameraMatrix.tx;
    cameraMatrix->pos.y = m_cameraMatrix.ty;
    cameraMatrix->pos.z = m_cameraMatrix.tz;

    cameraMatrix->at.x = m_cameraMatrix.xy;
    cameraMatrix->at.y = m_cameraMatrix.yy;
    cameraMatrix->at.z = m_cameraMatrix.zy;

    cameraMatrix->up.x = m_cameraMatrix.xz;
    cameraMatrix->up.y = m_cameraMatrix.yz;
    cameraMatrix->up.z = m_cameraMatrix.zz;

    cameraMatrix->right.x = m_cameraMatrix.xx;
    cameraMatrix->right.y = m_cameraMatrix.yx;
    cameraMatrix->right.z = m_cameraMatrix.zx;

    static CVector gLastRWCameraTrans(-99999.0f, -99999.0f, -99999.0f);
    static CVector gLastRWCameraAt(-99999.0f, -99999.0f, -99999.0f);
    static CVector gLastRWCameraUp(-99999.0f, -99999.0f, -99999.0f);
    static CVector gLastRWCameraRight(-99999.0f, -99999.0f, -99999.0f);

    static float clampTrans = 0.00001f;
    static float clampRot = 0.00001f;
    {
        CVector d;
        d = gLastRWCameraTrans - CVector(*RwMatrixGetPos(cameraMatrix));
        if (d.MagnitudeSqr() < clampTrans * clampTrans)
            cameraMatrix->pos = gLastRWCameraTrans;

        d = gLastRWCameraAt - CVector(*RwMatrixGetAt(cameraMatrix));
        if (d.MagnitudeSqr() < clampRot * clampRot)
            cameraMatrix->at = gLastRWCameraAt;

        d = gLastRWCameraUp - CVector(*RwMatrixGetUp(cameraMatrix));
        if (d.MagnitudeSqr() < clampRot * clampRot)
            cameraMatrix->up = gLastRWCameraUp;

        d = gLastRWCameraRight - CVector(*RwMatrixGetRight(cameraMatrix));
        if (d.MagnitudeSqr() < clampRot * clampRot)
            cameraMatrix->right = gLastRWCameraRight;

        gLastRWCameraTrans = *RwMatrixGetPos(cameraMatrix);
        gLastRWCameraAt = *RwMatrixGetAt(cameraMatrix);
        gLastRWCameraUp = *RwMatrixGetUp(cameraMatrix);
        gLastRWCameraRight = *RwMatrixGetRight(cameraMatrix);
    }

    RwMatrixUpdate(cameraMatrix);

    RwFrameUpdateObjects(cameraFrame);

    RwFrameOrthoNormalize(cameraFrame);

    if (m_bResetOldMatrix && !bMirrorCam)
    {
        m_cameraMatrixOld.UpdateMatrix(cameraMatrix);
        m_bResetOldMatrix = false;
    }
}

void CCamera::CalculateMirroredMatrix(CVector MirrorNormal, float MirrorV, CMatrix *pMat, CMatrix *pResult)
{
    CVector CamPos = pMat->GetTranslate();
    float DistanceOut = DotProduct(CamPos, MirrorNormal) - MirrorV;
    CVector NewCameraPos = CamPos - 2.0f * DistanceOut * MirrorNormal;

    pResult->GetTranslate().x = NewCameraPos.x;
    pResult->GetTranslate().y = NewCameraPos.y;
    pResult->GetTranslate().z = NewCameraPos.z;

    CVector OldAt = pMat->GetForward();
    float InMirrorDir = DotProduct(OldAt, MirrorNormal);
    CVector NewAt = OldAt - 2.0f * InMirrorDir * MirrorNormal;

    pResult->GetForward().x = NewAt.x;
    pResult->GetForward().y = NewAt.y;
    pResult->GetForward().z = NewAt.z;

    CVector OldUp = pMat->GetUp();
    float InMirrorDirUp = DotProduct(OldUp, MirrorNormal);
    CVector NewUp = OldUp - 2.0f * InMirrorDirUp * MirrorNormal;

    pResult->GetUp().x = NewUp.x;
    pResult->GetUp().y = NewUp.y;
    pResult->GetUp().z = NewUp.z;

    pResult->xx = pResult->GetForward().z * pResult->GetUp().y - pResult->GetForward().y * pResult->GetUp().z;
    pResult->yx = pResult->GetForward().x * pResult->GetUp().z - pResult->GetForward().z * pResult->GetUp().x;
    pResult->zx = pResult->GetForward().y * pResult->GetUp().x - pResult->GetForward().x * pResult->GetUp().y;
}

CMatrix StoreMatrixForMirror;

#define RQ_QUEUE1(cmd, a) \
    renderQueue->QueueCommand(cmd); \
    { \
        const unsigned int send = a; \
        renderQueue->QueueData(&send, sizeof(send)); \
    } \
    renderQueue->ApplyQueued();

void CCamera::SetCameraUpForMirror()
{
    CMatrix *pMat;
    StoreMatrixForMirror = GetMatrix();

    GetMatrix() = m_matMirror;

    CopyCameraMatrixToRWCam(true);

    CalculateDerivedValues(true, false);

    RQ_QUEUE1(rqSetWindingOrder, WO_CW)
}

void CCamera::RestoreCameraAfterMirror()
{
    SetMatrix(StoreMatrixForMirror);

    CopyCameraMatrixToRWCam(true);

    CalculateDerivedValues(false, false);

    RQ_QUEUE1(rqSetWindingOrder, WO_CCW)
}

void CCamera::DealWithMirrorBeforeConstructRenderList(bool bMirrorActive, CVector MirrorNormal, float MirrorV,
                                                      CMatrix *pMatrix)
{
    m_bMirrorActive = bMirrorActive;

    if (bMirrorActive)
    {
        if (pMatrix)
        {
            m_matMirror = *pMatrix;
        }
        else
        {
            CalculateMirroredMatrix(MirrorNormal, MirrorV, &m_cameraMatrix, &m_matMirror);
        }

        m_matMirrorInverse = Invert(m_matMirror);
    }
}

void CCamera::SetToSphereMap(float radius)
{
    m_sphereMapRadius = radius * radius;
}

void CCamera::CalculateFrustumPlanes(bool bMirrored)
{
    float fov = CDraw::GetFOV() * (3.1415f / 180.0f) * 0.5f;
    float fCos = CMaths::Cos(fov);
    float fSin = CMaths::Sin(fov);

    m_vecFrustumNormals[FRUSTUM_LEFT] = CVector(fCos, -fSin, 0.0f);
    m_vecFrustumNormals[FRUSTUM_RIGHT] = CVector(-fCos, -fSin, 0.0f);

    fCos *= SCREEN_HEIGHT / SCREEN_WIDTH;
    fSin *= SCREEN_HEIGHT / SCREEN_WIDTH;

    m_vecFrustumNormals[FRUSTUM_BOTTOM] = CVector(0.0f, -fSin, -fCos);
    m_vecFrustumNormals[FRUSTUM_TOP] = CVector(0.0f, -fSin, fCos);

    if (!bMirrored)
    {
        TransformVectors(m_vecFrustumWorldNormals, 4, GetMatrix(), m_vecFrustumNormals);
        for (int32 i = 0; i < 4; i++)
            m_fFrustumPlaneOffsets[i] = DotProduct(CVector(m_vecFrustumWorldNormals[i]), GetPosition());
    }
    else
    {
        TransformVectors(m_vecFrustumWorldNormals_Mirror, 4, GetMatrix(), m_vecFrustumNormals);
        for (int32 i = 0; i < 4; i++)
            m_fFrustumPlaneOffsets_Mirror[i] = DotProduct(CVector(m_vecFrustumWorldNormals_Mirror[i]), GetPosition());
    }
}

void CCamera::CalculateDerivedValues(bool bMirror, bool bUpdateOrientation)
{
    m_matInverse = Invert(GetMatrix());

    CalculateFrustumPlanes(bMirror);

    if (m_cameraMatrix.xy == 0.0f && m_cameraMatrix.yy == 0.0f)
    {
        m_cameraMatrix.xy = 0.0001f;
    }
    else if (bUpdateOrientation)
    {
        Orientation = CMaths::ATan2(m_cameraMatrix.xy, m_cameraMatrix.yy);
    }

    CamFrontXNorm = m_cameraMatrix.GetForward().x;
    CamFrontYNorm = m_cameraMatrix.GetForward().y;
    float Length = CMaths::Sqrt(CamFrontXNorm * CamFrontXNorm + CamFrontYNorm * CamFrontYNorm);
    if (Length == 0.0f)
    {
        CamFrontXNorm = 1.0f;
    }
    else
    {
        CamFrontXNorm /= Length;
        CamFrontYNorm /= Length;
    }
}

void CCamera::ProcessFade()
{
    if (m_bFading)
    {
        if (m_iFadingDirection == FADE_IN)
        {
            if (m_fTimeToFadeOut == 0.0f)
                m_fFloatingFade = 0.0f;
            else
                m_fFloatingFade -= CTimer::GetTimeStepInSeconds() * 255.0f / m_fTimeToFadeOut;
            if (m_fFloatingFade <= 0.0f)
            {
                m_bFading = false;
                m_fFloatingFade = 0.0f;
            }
        }
        else if (m_iFadingDirection == FADE_OUT)
        {
            if (m_fFloatingFade >= 255.0f)
                m_bFading = false;
            if (m_fTimeToFadeOut == 0.0f)
                m_fFloatingFade = 255.0f;
            else
                m_fFloatingFade += CTimer::GetTimeStepInSeconds() * 255.0f / m_fTimeToFadeOut;
            if (m_fFloatingFade >= 255.0f)
            {
                m_fFloatingFade = 255.0f;
            }
        }

        CDraw::FadeValue = m_fFloatingFade;
    }
}

void CCamera::ProcessMusicFade()
{
    if (m_bMusicFading)
    {
        if (m_fTimeToWaitToFadeMusic > 0.0f)
        {
            m_fTimeToWaitToFadeMusic -= CTimer::GetTimeStepInSeconds();
        }
        else if (m_iMusicFadingDirection == FADE_IN)
        {
            if (m_fTimeToFadeMusic <= 0.0f)
                m_fFloatingFadeMusic = 1.0f;
            else
                m_fFloatingFadeMusic += CTimer::GetTimeStepInSeconds() / m_fTimeToFadeMusic;
            if (m_fFloatingFadeMusic >= 1.0f)
            {
                m_bMusicFading = false;
                m_bMusicFadedOut = false;
                m_fFloatingFadeMusic = 1.0f;
            }
        }
        else if (m_iFadingDirection == FADE_OUT)
        {
            if (m_fFloatingFadeMusic <= 0.0f)
            {
                m_bMusicFading = false;
                m_bMusicFadedOut = true;
                m_fFloatingFadeMusic = 0.0f;
            }
            if (m_fTimeToFadeMusic <= 0.0f)
                m_fFloatingFadeMusic = 0.0f;
            else
                m_fFloatingFadeMusic -= CTimer::GetTimeStepInSeconds() / m_fTimeToFadeMusic;
            if (m_fFloatingFadeMusic <= 0.0f)
            {
                m_fFloatingFadeMusic = 0.0f;
            }
        }

        if (AudioEngine.IsLoadingTuneActive())
            return;

        AudioEngine.SetMusicFaderScalingFactor(m_fFloatingFadeMusic);
        AudioEngine.SetEffectsFaderScalingFactor(m_fFloatingFadeMusic);
    }
}

// the cinema camera's shot sequences, one per vehicle kind, cycled through by the ProcessObbeCinemaCamera* functions
// below; the entry after the cycle is where they end up when no shot can start (the car and train cameras then try
// that shot, the others MODE_PED_DEAD_BABY)
Int32 SequenceOfCarCams[12] = {MOVIECAM20, MOVIECAM22, MOVIECAM7, MOVIECAM3,  MOVIECAM22, MOVIECAM1,
                               MOVIECAM21, MOVIECAM8,  MOVIECAM2, MOVIECAM22, MOVIECAM5,  MOVIECAM6};

Int32 SequenceOfTrainCams[7] = {MOVIECAM20, MOVIECAM22, MOVIECAM2, MOVIECAM21, MOVIECAM3, MOVIECAM0, MOVIECAM0};

static const int NUM_CAMS_HELI = 7;

int32 SequenceOfHeliCams[8] = {MOVIECAMPLANE1, MOVIECAMPLANE2, MOVIECAM23, MOVIECAM20,
                               MOVIECAM22,     MOVIECAMPLANE3, MOVIECAM23, MOVIECAM0};

static const int NUM_CAMS_PLANE = 6;

int32 SequenceOfPlaneCams[7] = {MOVIECAMPLANE1, MOVIECAMPLANE2, MOVIECAM20, MOVIECAM22,
                                MOVIECAMPLANE3, MOVIECAM23,     MOVIECAM0};

static const int NUM_CAMS_BOAT = 3;

int32 SequenceOfBoatCams[4] = {MOVIECAM20, MOVIECAM3, MOVIECAM18, MOVIECAM0};

void CCamera::ProcessObbeCinemaCameraCar()
{
    static Int32 OldMode = -1;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(CINCAM, TheText.Get(CINCAM), true, false, false, 0);
        }
    }

    if (!bDidWeProcessAnyCinemaCam || IsItTimeForNewcam(SequenceOfCarCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % 11;
        if (OldMode < 0)
            OldMode = 10;

        while (!TryToStartNewCamMode(SequenceOfCarCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= 11)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % 11;
            if (OldMode < 0)
                OldMode = 10;
            InfiniteLoopSafetyCounterTwo++;
        }

        TimeForNext = CTimer::GetTimeInMilliseconds();
        if (InfiniteLoopSafetyCounterTwo >= 11)
        {
            OldMode = 11;
            TryToStartNewCamMode(SequenceOfCarCams[OldMode]);
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraTrain()
{
    static Int32 OldMode = -1;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(CINCAM, TheText.Get(CINCAM), true, false, false, 0);
        }
    }

    if (!bDidWeProcessAnyCinemaCam || IsItTimeForNewcam(SequenceOfTrainCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % 6;
        if (OldMode < 0)
            OldMode = 5;

        while (!TryToStartNewCamMode(SequenceOfTrainCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= 6)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % 6;
            if (OldMode < 0)
                OldMode = 5;
            InfiniteLoopSafetyCounterTwo++;
        }

        TimeForNext = CTimer::GetTimeInMilliseconds();
        if (InfiniteLoopSafetyCounterTwo >= 6)
        {
            OldMode = 6;
            TryToStartNewCamMode(SequenceOfTrainCams[OldMode]);
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

bool CameraObscuredByWaterLevel()
{
    CVector *pCamPos = &TheCamera.Cams[TheCamera.ActiveCam].Source;
    float LocalWaterHeight;
    bool bWaterFound = CWaterLevel::GetWaterLevel(pCamPos->x, pCamPos->y, pCamPos->z, &LocalWaterHeight, true, NULL);
    if (bWaterFound)
    {
        return !(LocalWaterHeight < pCamPos->z);
    }
    return false;
}

void CCamera::ProcessObbeCinemaCameraHeli()
{
    static Int32 OldMode = 14;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(CINCAM, TheText.Get(CINCAM), true, false, false, 0);
        }
    }

    if (!bDidWeProcessAnyCinemaCam || CameraObscuredByWaterLevel() ||
        IsItTimeForNewcam(SequenceOfHeliCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_HELI;
        if (OldMode < 0)
            OldMode = NUM_CAMS_HELI - 1;

        while (!TryToStartNewCamMode(SequenceOfHeliCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_HELI)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_HELI;
            if (OldMode < 0)
                OldMode = NUM_CAMS_HELI - 1;
            InfiniteLoopSafetyCounterTwo++;
        }

        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_HELI)
        {
            OldMode = NUM_CAMS_HELI;
            if (Cams[ActiveCam].Mode != CCam::MODE_CAM_ON_A_STRING)
            {
                TryToStartNewCamMode(CCam::MODE_PED_DEAD_BABY);
                TimeForNext = CTimer::GetTimeInMilliseconds();
            }
        }
        else
        {
            TimeForNext = CTimer::GetTimeInMilliseconds();
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraPlane()
{
    static Int32 OldMode = -1;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(CINCAM, TheText.Get(CINCAM), true, false, false, 0);
        }
    }

    if (!bDidWeProcessAnyCinemaCam || CameraObscuredByWaterLevel() ||
        IsItTimeForNewcam(SequenceOfPlaneCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_PLANE;
        if (OldMode < 0)
            OldMode = NUM_CAMS_PLANE - 1;

        while (!TryToStartNewCamMode(SequenceOfPlaneCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_PLANE)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_PLANE;
            if (OldMode < 0)
                OldMode = NUM_CAMS_PLANE - 1;
            InfiniteLoopSafetyCounterTwo++;
        }

        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_PLANE)
        {
            OldMode = NUM_CAMS_PLANE;
            if (Cams[ActiveCam].Mode != CCam::MODE_CAM_ON_A_STRING)
            {
                TryToStartNewCamMode(CCam::MODE_PED_DEAD_BABY);
                TimeForNext = CTimer::GetTimeInMilliseconds();
            }
        }
        else
        {
            TimeForNext = CTimer::GetTimeInMilliseconds();
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraBoat()
{
    static Int32 OldMode = 14;
    static Int32 TimeForNext = 0;
    Int32 InfiniteLoopSafetyCounterTwo = 0;

    if (!bDidWeProcessAnyCinemaCam)
    {
        OldMode = -1;

        if (gbCineyCamMessageDisplayed > 0 && !m_bForceCinemaCam)
        {
            gbCineyCamMessageDisplayed--;
            CHud::SetHelpMessage(CINCAM, TheText.Get(CINCAM), true, false, false, 0);
        }
    }

    if (!bDidWeProcessAnyCinemaCam || IsItTimeForNewcam(SequenceOfBoatCams[OldMode], TimeForNext))
    {
        OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_BOAT;
        if (OldMode < 0)
            OldMode = NUM_CAMS_BOAT - 1;

        while (!TryToStartNewCamMode(SequenceOfBoatCams[OldMode]) && InfiniteLoopSafetyCounterTwo <= NUM_CAMS_BOAT)
        {
            OldMode = (OldMode + gCinematicModeSwitchDir) % NUM_CAMS_BOAT;
            if (OldMode < 0)
                OldMode = NUM_CAMS_BOAT - 1;
            InfiniteLoopSafetyCounterTwo++;
        }

        if (InfiniteLoopSafetyCounterTwo >= NUM_CAMS_BOAT)
        {
            OldMode = NUM_CAMS_BOAT;
            if (Cams[ActiveCam].Mode != CCam::MODE_CAM_ON_A_STRING)
            {
                TryToStartNewCamMode(CCam::MODE_PED_DEAD_BABY);
                TimeForNext = CTimer::GetTimeInMilliseconds();
            }
        }
        else
        {
            TimeForNext = CTimer::GetTimeInMilliseconds();
        }
    }

    m_iModeObbeCamIsInForCar = OldMode;

    bDidWeProcessAnyCinemaCam = true;
}

void CCamera::ProcessObbeCinemaCameraPed()
{
}

void CCamera::ProcessWideScreenOn()
{
    if (!m_bWantsToSwitchWidescreenOff)
    {
        m_ScreenReductionPercentage = 30.0f;
        m_fFOV_Wide_Screen = 0.3f * Cams[ActiveCam].FOV;
        m_fWideScreenReductionAmount = 1.0f;
    }
    else
    {
        m_bWantsToSwitchWidescreenOff = false;
        m_WideScreenOn = false;
        m_ScreenReductionPercentage = 0.0f;
        m_fFOV_Wide_Screen = 0.0f;
        m_fWideScreenReductionAmount = 0.0f;
    }
}

void CCamera::RenderMotionBlur()
{
    if (m_BlurType != 0)
    {
        CMBlur::MotionBlurRender(m_pRwCamera, m_BlurRed, m_BlurGreen, m_BlurBlue, m_motionBlur, m_BlurType,
                                 m_imotionBlurAddAlpha);
    }
}

void CCamera::Restore()
{
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;
    m_iTypeOfSwitch = TRANS_INTERPOLATION;

    m_bUseNearClipScript = false;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_fPositionAlongSpline = 0.0f;
    m_bStartingSpline = false;
    m_bScriptParametersSetForInterPol = false;

    WhoIsInControlOfTheCamera = NO_ONE;
    if (FindPlayerVehicle(-1, false) == NULL)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        TIDYREF(pTargetEntity, &pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }
    else
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
        TIDYREF(pTargetEntity, &pTargetEntity);
        pTargetEntity = FindPlayerVehicle(-1, false);
        REGREF(pTargetEntity, &pTargetEntity);
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_ENTER_CAR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_CARJACK ||
        CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_OPEN_DOOR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_EXIT_CAR)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        TIDYREF(pTargetEntity, &pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }

    if (pAttachedEntity)
    {
        pAttachedEntity->CleanUpOldReference(&pAttachedEntity);
        pAttachedEntity = NULL;
    }

    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;

    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
    m_bStartInterScript = true;
    m_bCameraJustRestored = true;
    m_fAvoidTheGeometryProbsTimer = 0.0f;
}

void CCamera::RestoreWithJumpCut()
{
    m_bRestoreByJumpCut = true;
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;
    m_iTypeOfSwitch = TRANS_JUMP_CUT;
    WhoIsInControlOfTheCamera = NO_ONE;
    m_fPositionAlongSpline = 0.0f;
    m_bStartingSpline = false;
    m_bUseNearClipScript = false;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_bScriptParametersSetForInterPol = false;
    m_bCameraJustRestored = true;

    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;

    if (FindPlayerVehicle(-1, false) == NULL)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        TIDYREF(pTargetEntity, &pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }
    else
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
        TIDYREF(pTargetEntity, &pTargetEntity);
        pTargetEntity = FindPlayerVehicle(-1, false);
        REGREF(pTargetEntity, &pTargetEntity);
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_ENTER_CAR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_CARJACK ||
        CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_OPEN_DOOR)
    {
        m_iModeToGoTo = CCam::MODE_CAM_ON_A_STRING;
    }

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_EXIT_CAR)
    {
        m_iModeToGoTo = CCam::MODE_FOLLOWPED;
        TIDYREF(pTargetEntity, &pTargetEntity);
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        REGREF(pTargetEntity, &pTargetEntity);
    }

    if (m_bCooperativeCamMode && CWorld::Players[0].pPed && CWorld::Players[1].pPed)
    {
        TIDYREF(pTargetEntity, &pTargetEntity);

        if (CWorld::Players[0].pPed->m_nPedFlags.bInVehicle && CWorld::Players[1].pPed->m_nPedFlags.bInVehicle &&
            CWorld::Players[0].pPed->m_pMyVehicle && CWorld::Players[1].pPed->m_pMyVehicle)
        {
            if (CWorld::Players[0].pPed->m_pMyVehicle == CWorld::Players[1].pPed->m_pMyVehicle)
            {
                if (m_bAllowShootingWith2PlayersInCar)
                {
                    m_iModeToGoTo = m_ModeForTwoPlayersSameCarShootingAllowed;
                    pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
                }
                else
                {
                    m_iModeToGoTo = m_ModeForTwoPlayersSameCarShootingNotAllowed;
                    pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
                }
            }
            else
            {
                m_iModeToGoTo = m_ModeForTwoPlayersSeparateCars;
                pTargetEntity = CWorld::Players[0].pPed->m_pMyVehicle;
            }
        }
        else
        {
            m_iModeToGoTo = m_ModeForTwoPlayersNotBothInCar;
            pTargetEntity = CWorld::Players[0].pPed;
        }

        REGREF(pTargetEntity, &pTargetEntity);
    }

    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
}

void CCamera::SetCamCutSceneOffSet(const CVector &CamCutSceneOffset)
{
    m_vecCutSceneOffset = CamCutSceneOffset;
}

void CCamera::SetCameraDirectlyBehindForFollowPed_CamOnAString()
{
    TheCamera.SetCamDirectlyBehind(true);

    CPlayerPed *ThePlayer = FindPlayerPed(-1);
    if (ThePlayer)
    {
        m_PedOrientForBehindOrInFront =
            CGeneral::GetATanOfXY(ThePlayer->GetMatrix().GetForward().x, ThePlayer->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCameraDirectlyInFrontForFollowPed_CamOnAString()
{
    m_bCamDirectlyInFront = true;

    CPlayerPed *ThePlayer = FindPlayerPed(-1);
    if (ThePlayer)
    {
        m_PedOrientForBehindOrInFront =
            CGeneral::GetATanOfXY(ThePlayer->GetMatrix().GetForward().x, ThePlayer->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCameraDirectlyBehindForFollowPed_ForAPed_CamOnAString(CPed *pPed)
{
    if (pPed)
    {
        SetCamDirectlyBehind(true);
        m_bLookingAtPlayer = false;

        TheCamera.pTargetEntity = pPed;
        TIDYREF(TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity,
                &TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);
        TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity = pPed;
        REGREF(pPed, &TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);

        m_PedOrientForBehindOrInFront =
            CGeneral::GetATanOfXY(pPed->GetMatrix().GetForward().x, pPed->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCameraDirectlyInFrontForFollowPed_ForAPed_CamOnAString(CPed *pPed)
{
    if (pPed)
    {
        m_bLookingAtPlayer = false;

        TheCamera.pTargetEntity = pPed;
        TIDYREF(TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity,
                &TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);
        TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity = pPed;
        REGREF(pPed, &TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity);

        m_bCamDirectlyInFront = true;
        m_PedOrientForBehindOrInFront =
            CGeneral::GetATanOfXY(pPed->GetMatrix().GetForward().x, pPed->GetMatrix().GetForward().y);
    }
}

void CCamera::SetCamPositionForFixedMode(const CVector &CamPosToGoTo, const CVector &UpOffsets)
{
    m_vecFixedModeSource = CamPosToGoTo;
    m_vecFixedModeUpOffSet = UpOffsets;

    m_bGarageFixedCamPositionSet = false;
}

void CCamera::SetFadeColour(UInt8 RedFade, UInt8 GreenFade, UInt8 BlueFade)
{
    m_FadeTargetIsSplashScreen = false;
    if (RedFade == 2 && GreenFade == 2 && BlueFade == 2)
        m_FadeTargetIsSplashScreen = true;

    CDraw::FadeRed = RedFade;
    CDraw::FadeGreen = GreenFade;
    CDraw::FadeBlue = BlueFade;
}

void CCamera::SetMotionBlur(int Red, int Green, int Blue, int blur, int Type)
{
    m_BlurRed = Red;
    m_BlurGreen = Green;
    m_BlurBlue = Blue;
    m_BlurType = Type;
    m_motionBlur = blur;
}

void CCamera::SetMotionBlurAlpha(int blur)
{
    m_imotionBlurAddAlpha = blur;
}

void CCamera::SetNearClipScript(float NearClipValue)
{
    m_fNearClipScript = NearClipValue;
    m_bUseNearClipScript = true;
}

void CCamera::SetNewPlayerWeaponMode(Int16 Mode, Int16 MinZoom, Int16 MaxZoom)
{
    PlayerWeaponMode.Mode = Mode;
    PlayerWeaponMode.MaxZoom = MaxZoom;
    PlayerWeaponMode.MinZoom = MinZoom;
    PlayerWeaponMode.Duration = 0.0f;
}

bool CCamera::Using1stPersonWeaponMode()
{
    if (PlayerWeaponMode.Mode == CCam::MODE_SNIPER || PlayerWeaponMode.Mode == CCam::MODE_M16_1STPERSON ||
        PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER ||
        PlayerWeaponMode.Mode == CCam::MODE_HELICANNON_1STPERSON || PlayerWeaponMode.Mode == CCam::MODE_CAMERA ||
        PlayerWeaponMode.Mode == CCam::MODE_ROCKETLAUNCHER_HS || PlayerWeaponMode.Mode == CCam::MODE_AIMWEAPON_ATTACHED)
        return true;
    return false;
}

bool CCamera::IsTargetingActive()
{
    return (FindPlayerPed(-1) &&
            (FindPlayerPed(-1)->GetPlayerData()->m_bFreeAiming || FindPlayerPed(-1)->GetWeaponLockOnTarget())) ||
           Using1stPersonWeaponMode();
}

bool CCamera::IsTargetingActive(CPlayerPed *pPlayerPed)
{
    return (pPlayerPed && (pPlayerPed->GetPlayerData()->m_bFreeAiming || pPlayerPed->GetWeaponLockOnTarget())) ||
           Using1stPersonWeaponMode();
}

void CCamera::SetParametersForScriptInterpolation(float PercentageInterToStopMoving, float PercentageInterToCatchUp,
                                                  UInt32 TimeForInterPolation)
{
    m_fScriptPercentageInterToStopMoving = PercentageInterToStopMoving / 100.0f;
    m_fScriptPercentageInterToCatchUp = PercentageInterToCatchUp / 100.0f;
    m_fScriptTimeForInterPolation = TimeForInterPolation;
    m_bScriptParametersSetForInterPol = true;
}

void CCamera::SetPercentAlongCutScene(float Percentage)
{
    if (Cams[ActiveCam].Mode == CCam::MODE_FLYBY)
    {
        Cams[ActiveCam].m_fTimeElapsedFloat = Percentage / 100.0f * Cams[ActiveCam].m_uiFinishTime;
    }
    else if (Cams[(ActiveCam + 1) % 2].Mode == CCam::MODE_FLYBY)
    {
        Cams[(ActiveCam + 1) % 2].m_fTimeElapsedFloat = Percentage / 100.0f * Cams[(ActiveCam + 1) % 2].m_uiFinishTime;
    }
}

void CCamera::SetRwCamera(RwCamera *pRwCamera)
{
    m_pRwCamera = pRwCamera;
    m_viewMatrix.Attach(&pRwCamera->viewMatrix, false);

    CMBlur::MotionBlurOpen(m_pRwCamera);
}

void CCamera::SetWideScreenOn()
{
    m_WideScreenOn = true;
    m_bWantsToSwitchWidescreenOff = false;
}

void CCamera::SetWideScreenOff()
{
    m_bWantsToSwitchWidescreenOff = m_WideScreenOn;
}

void CCamera::SetZoomValueFollowPedScript(Int16 ZoomVal)
{
    switch (ZoomVal)
    {
    case SCRIPT_ZOOM_ONE:
        m_fPedZoomValueScript = 0.25f;
        break;
    case SCRIPT_ZOOM_TWO:
        m_fPedZoomValueScript = 1.5f;
        break;
    case SCRIPT_ZOOM_THREE:
        m_fPedZoomValueScript = 2.9f;
        break;
    }

    m_bUseScriptZoomValuePed = true;
}

void CCamera::SetZoomValueCamStringScript(Int16 ZoomVal)
{
    // the ped arm first: the inlined SetZoomValueFollowPedScript is at line 14534, GetArrPosForVehicleType at 14540,
    // which also puts the float switch table before the int one in .rodata
    if (!Cams[0].CamTargetEntity->GetIsTypeVehicle())
    {
        SetZoomValueFollowPedScript(ZoomVal);
        return;
    }

    eVehicleAppearance VehicleApperance = ((CVehicle *)Cams[0].CamTargetEntity)->GetVehicleAppearance();
    int PositionInArray = 0;
    GetArrPosForVehicleType(VehicleApperance, PositionInArray);

    switch (ZoomVal)
    {
    case SCRIPT_ZOOM_ONE:
        m_fCarZoomValueScript = ZOOM_ONE_DISTANCE[PositionInArray];
        break;
    case SCRIPT_ZOOM_TWO:
        m_fCarZoomValueScript = ZOOM_TWO_DISTANCE[PositionInArray];
        break;
    case SCRIPT_ZOOM_THREE:
        m_fCarZoomValueScript = ZOOM_THREE_DISTANCE[PositionInArray];
        break;
    }

    m_bUseScriptZoomValueCar = true;
}

void CCamera::StartTransition(Int16 Mode)
{
    Int16 nOldMode = Cams[ActiveCam].Mode;

    m_bItsOkToLookJustAtThePlayer = false;
    m_bUseTransitionBeta = false;

    m_fFractionInterToStopMoving = 0.25f;
    m_fFractionInterToStopCatchUp = 0.75f;

    // make the ped face the way the camera was looking when leaving an aiming mode
    if (Cams[ActiveCam].Mode == CCam::MODE_SNIPER || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
        Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
        Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
        Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
    {
        if (pTargetEntity->GetIsTypePed())
        {
            float CamDirection;
            CamDirection = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) - HALFPI;
            ((CPed *)pTargetEntity)->m_fCurrentHeading = CamDirection;
            ((CPed *)pTargetEntity)->m_fDesiredHeading = CamDirection;
        }
    }

    Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
    TIDYREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    Cams[ActiveCam].CamTargetEntity = pTargetEntity;
    REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
    Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
    Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;

    switch (Mode)
    {
    case CCam::MODE_SNIPER:
    case CCam::MODE_ROCKETLAUNCHER:
    case CCam::MODE_M16_1STPERSON:
    case CCam::MODE_SNIPER_RUNABOUT:
    case CCam::MODE_ROCKETLAUNCHER_RUNABOUT:
    case CCam::MODE_1STPERSON_RUNABOUT:
    case CCam::MODE_M16_1STPERSON_RUNABOUT:
    case CCam::MODE_FIGHT_CAM_RUNABOUT:
    case CCam::MODE_HELICANNON_1STPERSON:
    case CCam::MODE_CAMERA:
    case CCam::MODE_ROCKETLAUNCHER_HS:
    case CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS:
        if (FindPlayerVehicle(-1, false))
            Cams[ActiveCam].Beta = CMaths::ATan2(FindPlayerVehicle(-1, false)->GetMatrix().GetForward().x,
                                                 FindPlayerVehicle(-1, false)->GetMatrix().GetForward().y);
        else
            Cams[ActiveCam].Beta =
                CMaths::ATan2(CWorld::Players[CWorld::PlayerInFocus].pPed->GetMatrix().GetForward().x,
                              CWorld::Players[CWorld::PlayerInFocus].pPed->GetMatrix().GetForward().y);
        Cams[ActiveCam].Alpha = 0.0f;
        break;
    case CCam::MODE_FOLLOWPED:
    {
        float CamOffsetForHack = 55.0f * PI / 180.0f;
        float CamOffsetHackNormalDoorBlocked = 95.0f * PI / 180.0f;

        if (m_bJustCameOutOfGarage)
        {
            Cams[ActiveCam].Beta = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y) + PI;
            Cams[ActiveCam].m_fTransitionBeta = 0.0f;
        }

        if (m_bTargetJustCameOffTrain)
            m_bCamDirectlyInFront = true;

        if (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING)
        {
            m_bUseTransitionBeta = true;
            bool MatrixWouldCauseCrash = false;
            if (!MatrixWouldCauseCrash)
            {
                bool infront = false;
                float TargetOrientation = 0.0f;
                float TempBeta = 0.0f;
                TempBeta = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);
                TargetOrientation = TempBeta;
                float CamDiff = TempBeta - TargetOrientation;
                Cams[ActiveCam].m_fTransitionBeta = TempBeta + PI + CamOffsetForHack;
            }
        }
        break;
    }
    case CCam::MODE_CAM_ON_A_STRING:
    {
        float CamOffsetForCarHack = 57.0f * PI / 180.0f;
        float CamOffsetHackCarNormalDoorBlocked = 57.0f * PI / 180.0f;

        if (m_bLookingAtPlayer && !m_bJustCameOutOfGarage)
        {
            m_bUseTransitionBeta = true;
            bool FixedModeSpecialCaseActive = false;
            float CurrentCamBeta;
            Cams[ActiveCam].m_fTransitionBeta = CGeneral::GetATanOfXY(Cams[ActiveCam].Front.x, Cams[ActiveCam].Front.y);
        }
        break;
    }
    case CCam::MODE_BEHINDCAR:
    case CCam::MODE_BEHINDBOAT:
        Cams[ActiveCam].BetaSpeed = 0.0f;
        break;
    case CCam::MODE_PED_DEAD_BABY:
        Cams[ActiveCam].Alpha = 15.0f * PI / 180.0f;
        break;
    }

    float fTempBeta = Cams[ActiveCam].Beta;
    if ((Cams[ActiveCam].Mode == CCam::MODE_FOLLOWPED && Mode == CCam::MODE_CAM_ON_A_STRING) ||
        (Cams[ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING && Mode == CCam::MODE_FOLLOWPED))
    {
        Cams[ActiveCam].Mode = Mode;
    }
    else
    {
        Cams[ActiveCam].Init();
        Cams[ActiveCam].Mode = Mode;
        Cams[ActiveCam].Beta = fTempBeta;
    }

    Cams[ActiveCam].ResetKeyboardStatics = true;

    m_uiTransitionDuration = 1350;

    bool bGoingFromSyphonToPed = false;
    if (Mode == CCam::MODE_SYPHON && nOldMode == CCam::MODE_SYPHON_CRIM_IN_FRONT)
    {
        m_uiTransitionDuration = 1800;
    }
    else if (Mode == CCam::MODE_CAM_ON_A_STRING &&
             (nOldMode == CCam::MODE_FOLLOWPED || nOldMode == CCam::MODE_SYPHON ||
              nOldMode == CCam::MODE_SYPHON_CRIM_IN_FRONT || nOldMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON ||
              nOldMode == CCam::MODE_AIMWEAPON))
    {
        m_fFractionInterToStopMoving = 0.1f;
        m_fFractionInterToStopCatchUp = 0.9f;
        m_uiTransitionDuration = 750;
    }
    else if (nOldMode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON)
    {
        static float fTestFixedSyphonPedMoving = 0.2f;
        static float fTestFixedSyphonPedCatchUp = 0.8f;
        static uint32 fTestFixedSyphonPedDuration = 1000;

        m_fFractionInterToStopMoving = fTestFixedSyphonPedMoving;
        m_fFractionInterToStopCatchUp = fTestFixedSyphonPedCatchUp;
        m_uiTransitionDuration = fTestFixedSyphonPedDuration;
    }
    else if (nOldMode == CCam::MODE_FIXED)
    {
        m_fFractionInterToStopMoving = 0.05f;
        m_fFractionInterToStopCatchUp = 0.95f;
    }
    else if (m_bPlayerWasOnBike && Mode == CCam::MODE_FOLLOWPED && nOldMode == CCam::MODE_CAM_ON_A_STRING)
    {
        m_uiTransitionDuration = 800;
        m_fFractionInterToStopMoving = 0.02f;
        m_fFractionInterToStopCatchUp = 0.98f;
    }
    else if ((Mode == CCam::MODE_CAM_ON_A_STRING || Mode == CCam::MODE_BEHINDBOAT) &&
             (nOldMode == CCam::MODE_SNIPER_RUNABOUT || nOldMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
              nOldMode == CCam::MODE_1STPERSON_RUNABOUT || nOldMode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
              nOldMode == CCam::MODE_FIGHT_CAM_RUNABOUT || nOldMode == CCam::MODE_CAMERA ||
              nOldMode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS))
    {
        m_fFractionInterToStopMoving = 0.0f;
        m_fFractionInterToStopCatchUp = 1.0f;
        m_uiTransitionDuration = 1;
    }
    else if (Mode == CCam::MODE_AIMWEAPON)
    {
        static float fTestSyphonPedMoving = 0.0f;
        static float fTestSyphonPedCatchUp = 1.0f;
        static uint32 fTestSyphonPedDuration = 400;

        m_fFractionInterToStopMoving = fTestSyphonPedMoving;
        m_fFractionInterToStopCatchUp = fTestSyphonPedCatchUp;
        m_uiTransitionDuration = fTestSyphonPedDuration;
        bGoingFromSyphonToPed = true;
    }
    else if ((Mode == CCam::MODE_FOLLOWPED || Mode == CCam::MODE_SYPHON || Mode == CCam::MODE_SYPHON_CRIM_IN_FRONT ||
              Mode == CCam::MODE_SPECIAL_FIXED_FOR_SYPHON) &&
             (nOldMode == CCam::MODE_FOLLOWPED || nOldMode == CCam::MODE_SYPHON ||
              nOldMode == CCam::MODE_SYPHON_CRIM_IN_FRONT || nOldMode == CCam::MODE_AIMWEAPON))
    {
        m_fFractionInterToStopMoving = 0.1f;
        m_fFractionInterToStopCatchUp = 0.9f;
        m_uiTransitionDuration = 350;
        bGoingFromSyphonToPed = true;
    }
    else
    {
        m_uiTransitionDuration = 1350;
    }

    m_uiTransitionState = 1;
    m_uiTimeTransitionStart = CTimer::GetTimeInMilliseconds();
    m_uiTransitionJUSTStarted = 1;

    if (m_vecDoingSpecialInterPolation)
    {
        m_cvecStartingSourceForInterPol = SourceDuringInter;
        m_cvecStartingTargetForInterPol = TargetDuringInter;
        m_cvecStartingUpForInterPol = UpDuringInter;
        m_fStartingAlphaForInterPol = m_fAlphaDuringInterPol;
        m_fStartingBetaForInterPol = m_fBetaDuringInterPol;
    }
    else
    {
        m_cvecStartingSourceForInterPol = Cams[ActiveCam].Source;
        m_cvecStartingTargetForInterPol = Cams[ActiveCam].m_cvecTargetCoorsForFudgeInter;
        m_cvecStartingUpForInterPol = Cams[ActiveCam].Up;
        m_fStartingAlphaForInterPol = Cams[ActiveCam].m_fTrueAlpha;
        m_fStartingBetaForInterPol = Cams[ActiveCam].m_fTrueBeta;
    }

    Cams[ActiveCam].m_bCamLookingAtVector = m_bLookingAtVector;
    Cams[ActiveCam].m_cvecCamFixedModeVector = m_vecFixedModeVector;
    Cams[ActiveCam].m_cvecCamFixedModeSource = m_vecFixedModeSource;
    Cams[ActiveCam].m_cvecCamFixedModeUpOffSet = m_vecFixedModeUpOffSet;
    Cams[ActiveCam].Mode = Mode;
    TIDYREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    Cams[ActiveCam].CamTargetEntity = pTargetEntity;
    REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
    m_uiTransitionState = 1;
    m_uiTimeTransitionStart = CTimer::GetTimeInMilliseconds();
    m_uiTransitionJUSTStarted = 1;
    m_fStartingFOVForInterPol = Cams[ActiveCam].FOV;
    m_cvecSourceSpeedAtStartInter = Cams[ActiveCam].m_cvecSourceSpeedOverOneFrame;
    m_cvecTargetSpeedAtStartInter = Cams[ActiveCam].m_cvecTargetSpeedOverOneFrame;
    m_cvecUpSpeedAtStartInter = Cams[ActiveCam].m_cvecUpOverOneFrame;
    m_fAlphaSpeedAtStartInter = Cams[ActiveCam].m_fAlphaSpeedOverOneFrame;
    m_fBetaSpeedAtStartInter = Cams[ActiveCam].m_fBetaSpeedOverOneFrame;
    m_fFOVSpeedAtStartInter = Cams[ActiveCam].m_fFovSpeedOverOneFrame;

    if (!m_bLookingAtPlayer)
    {
        if (m_bScriptParametersSetForInterPol)
        {
            m_fFractionInterToStopMoving = m_fScriptPercentageInterToStopMoving;
            m_fFractionInterToStopCatchUp = m_fScriptPercentageInterToCatchUp;
            m_uiTransitionDuration = m_fScriptTimeForInterPolation;
        }
        m_uiTransitionDurationTargetCoors = m_uiTransitionDuration;
        m_fFractionInterToStopMovingTarget = m_fFractionInterToStopMoving;
        m_fFractionInterToStopCatchUpTarget = m_fFractionInterToStopCatchUp;
    }
    else
    {
        m_uiTransitionDurationTargetCoors = bGoingFromSyphonToPed ? 350 : 600;
        m_fFractionInterToStopMovingTarget = 0.0f;
        m_fFractionInterToStopCatchUpTarget = 1.0f;
    }
}

void CCamera::StartTransitionWhenNotFinishedInter(Int16 Mode)
{
    m_vecDoingSpecialInterPolation = true;
    StartTransition(Mode);
}

void CCamera::StartCooperativeCamMode()
{
    m_bCooperativeCamMode = true;
    CGameLogic::n2PlayerPedInFocus = 2;
}

void CCamera::StopCooperativeCamMode()
{
    m_bCooperativeCamMode = false;
    CGameLogic::n2PlayerPedInFocus = 2;
}

void CCamera::AllowShootingWith2PlayersInCar(bool bArg)
{
    m_bAllowShootingWith2PlayersInCar = bArg;
}

void CCamera::StoreValuesDuringInterPol(CVector &TheSource, CVector &TheTarget, CVector &TheUp, float &TheFOV)
{
    SourceDuringInter = TheSource;
    TargetDuringInter = TheTarget;
    UpDuringInter = TheUp;
    FOVDuringInter = TheFOV;

    CVector VecForBetaAlpha = TheSource - TargetDuringInter;
    float DistOnGround = CMaths::Sqrt(VecForBetaAlpha.x * VecForBetaAlpha.x + VecForBetaAlpha.y * VecForBetaAlpha.y);
    m_fBetaDuringInterPol = CGeneral::GetATanOfXY(VecForBetaAlpha.x, VecForBetaAlpha.y);
    m_fAlphaDuringInterPol = CGeneral::GetATanOfXY(DistOnGround, VecForBetaAlpha.z);
}

void CCamera::UpdateSoundDistances()
{
    CVector ScanStart, TempVec;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    Int16 Count;
    float Inter;

    Inter = 5.0f;
    if ((Cams[ActiveCam].Mode == CCam::MODE_SNIPER || Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
         Cams[ActiveCam].Mode == CCam::MODE_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
         Cams[ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_FIGHT_CAM_RUNABOUT ||
         Cams[ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON || Cams[ActiveCam].Mode == CCam::MODE_CAMERA ||
         Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
         Cams[ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS) &&
        pTargetEntity->GetIsTypePed())
        Inter = 0.5f;

    ScanStart = GetPosition() + m_cameraMatrix.GetForward() * Inter;

    Count = CTimer::m_FrameCounter % 12;
    if (Count == 0)
    {
        SoundDistUpAsReadOld = SoundDistUpAsRead;
        if (CWorld::ProcessVerticalLine(ScanStart, ScanStart.z + 20.0f, TestColPoint, TestEntity, true, false, false,
                                        false, true, false, NULL))
            SoundDistUpAsRead = TestColPoint.m_vecPosition.z - ScanStart.z;
        else
            SoundDistUpAsRead = 20.0f;
    }

    Inter = (Count + 1) / 6.0f;
    SoundDistUp = Inter * SoundDistUpAsRead + (1.0f - Inter) * SoundDistUpAsReadOld;
}

void CCamera::UpdateTargetEntity()
{
    bool InObbeCamCanGoIntoUpdateLoop = false;
    bool PedInMidWayGettingIntoCarState = false;
    CEntity *pTargetB4Update;

    m_bPlayerWasOnBike = false;
    if (pTargetEntity)
    {
        if (pTargetEntity->GetIsTypeVehicle())
        {
            static float USE_BIKE_TRANSITION_SPEED = 0.3f;
            if (((CVehicle *)pTargetEntity)->m_vecMoveSpeed.MagnitudeSqr() > USE_BIKE_TRANSITION_SPEED)
                m_bPlayerWasOnBike = true;
        }
    }

    if (WhoIsInControlOfTheCamera == OBBE_CAM_CONTROL)
    {
        if (m_iModeObbeCamIsInForCar == MOVIECAM7 || m_iModeObbeCamIsInForCar == MOVIECAM8)
        {
            if (FindPlayerPed(-1)->GetPedState() == PED_ARRESTED)
                InObbeCamCanGoIntoUpdateLoop = true;

            if (FindPlayerVehicle(-1, false) == NULL)
            {
                TIDYREF(pTargetEntity, &pTargetEntity);
                pTargetEntity = FindPlayerPed(-1);
                REGREF(pTargetEntity, &pTargetEntity);
            }
        }
        else
            InObbeCamCanGoIntoUpdateLoop = true;
    }

    if (((m_bLookingAtPlayer || InObbeCamCanGoIntoUpdateLoop) && m_uiTransitionState == 0) || pTargetEntity == NULL ||
        m_bTargetJustBeenOnTrain)
    {
        if (FindPlayerVehicle(-1, false) == NULL ||
            (!CGameLogic::IsCoopGameGoingOn() && FindPlayerPed(-1)->GetPedIntelligence()->GetTaskActiveSimplest() &&
             FindPlayerPed(-1)->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() ==
                 CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
        {
            TIDYREF(pTargetEntity, &pTargetEntity);
            pTargetEntity = FindPlayerPed(-1);
            REGREF(pTargetEntity, &pTargetEntity);

            if (FindPlayerPed(-1)->GetPedState() == PED_ENTER_CAR || FindPlayerPed(-1)->GetPedState() == PED_CARJACK ||
                FindPlayerPed(-1)->GetPedState() == PED_OPEN_DOOR)
            {
                PedInMidWayGettingIntoCarState = true;
            }
            else if (pTargetEntity != Cams[ActiveCam].CamTargetEntity)
            {
                TIDYREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
                Cams[ActiveCam].CamTargetEntity = pTargetEntity;
                REGREF(Cams[ActiveCam].CamTargetEntity, &Cams[ActiveCam].CamTargetEntity);
            }
        }
        else
        {
            TIDYREF(pTargetEntity, &pTargetEntity);
            pTargetEntity = FindPlayerVehicle(-1, false);
            REGREF(pTargetEntity, &pTargetEntity);
        }

        bool bTargetCarIsLocked = true;
        if (CWorld::Players[CWorld::PlayerInFocus].pPed)
        {
            if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle)
            {
                bTargetCarIsLocked = !CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle->CanPedOpenLocks(
                    CWorld::Players[CWorld::PlayerInFocus].pPed);
            }
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_ENTER_CAR &&
            bTargetCarIsLocked == false && !PedInMidWayGettingIntoCarState && m_nCarZoom != ZOOM_ZERO)
        {
            TIDYREF(pTargetEntity, &pTargetEntity);
            pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
            if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle == NULL)
                pTargetEntity = FindPlayerPed(-1);
            REGREF(pTargetEntity, &pTargetEntity);
        }

        if ((CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_CARJACK ||
             CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_OPEN_DOOR) &&
            bTargetCarIsLocked == false)
        {
            if (!PedInMidWayGettingIntoCarState && m_nCarZoom != ZOOM_ZERO)
            {
                TIDYREF(pTargetEntity, &pTargetEntity);
                pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle;
                REGREF(pTargetEntity, &pTargetEntity);
            }

            if (CWorld::Players[CWorld::PlayerInFocus].pPed->m_pMyVehicle == NULL)
            {
                TIDYREF(pTargetEntity, &pTargetEntity);
                pTargetEntity = FindPlayerPed(-1);
                REGREF(pTargetEntity, &pTargetEntity);
            }
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_EXIT_CAR)
        {
            TIDYREF(pTargetEntity, &pTargetEntity);
            pTargetEntity = FindPlayerPed(-1);
            REGREF(pTargetEntity, &pTargetEntity);
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedState() == PED_DRAGGED_FROM_CAR)
        {
            TIDYREF(pTargetEntity, &pTargetEntity);
            pTargetEntity = FindPlayerPed(-1);
            REGREF(pTargetEntity, &pTargetEntity);
        }

        if (pTargetEntity->GetIsTypeVehicle())
        {
            if (m_nCarZoom == ZOOM_ZERO && FindPlayerPed(-1)->GetPedState() == PED_ARRESTED)
            {
                TIDYREF(pTargetEntity, &pTargetEntity);
                pTargetEntity = FindPlayerPed(-1);
                REGREF(pTargetEntity, &pTargetEntity);
            }
        }
    }
}

void CCamera::TakeControl(CEntity *NewTarget, Int16 CamMode, Int16 CamSwitchStyle, int WhoIsTakingControl)
{
    bool SafeToTakeControl = true;

    if (WhoIsTakingControl == OBBE_CAM_CONTROL)
    {
        if (WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
            SafeToTakeControl = false;
    }

    if (m_bForceCinemaCam)
        SafeToTakeControl = true;

    if (!SafeToTakeControl)
        return;

    WhoIsInControlOfTheCamera = WhoIsTakingControl;
    if (NewTarget == NULL)
    {
        if (FindPlayerVehicle(-1, false))
            NewTarget = FindPlayerVehicle(-1, false);
        else
            NewTarget = CWorld::Players[CWorld::PlayerInFocus].pPed;
    }
    else if (CamMode == CCam::MODE_NONE)
    {
        if (pTargetEntity->GetIsTypePed())
            CamMode = CCam::MODE_FOLLOWPED;
        else if (pTargetEntity->GetIsTypeVehicle())
            CamMode = CCam::MODE_CAM_ON_A_STRING;
    }

    m_bLookingAtVector = false;

    TIDYREF(pTargetEntity, &pTargetEntity);
    pTargetEntity = NewTarget;
    REGREF(NewTarget, &pTargetEntity);
    m_iModeToGoTo = CamMode;
    m_iTypeOfSwitch = CamSwitchStyle;
    m_bLookingAtPlayer = false;
    m_bStartInterScript = true;
    {
        CPlayerPed *pPlayer = FindPlayerPed(-1);
    }
}

void CCamera::TakeControlNoEntity(const CVector &TargetCoors, Int16 CamSwitchStyle, int WhoIsTakingControl)
{
    bool SafeToTakeControl = true;

    if (WhoIsTakingControl == OBBE_CAM_CONTROL)
    {
        if (WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
            SafeToTakeControl = false;
    }

    if (SafeToTakeControl)
    {
        WhoIsInControlOfTheCamera = WhoIsTakingControl;
        m_bLookingAtVector = true;
        m_iModeToGoTo = CCam::MODE_FIXED;
        m_bLookingAtPlayer = false;
        m_vecFixedModeVector = TargetCoors;
        m_iTypeOfSwitch = CamSwitchStyle;
        m_bStartInterScript = true;
    }
}

void CCamera::TakeControlAttachToEntity(CEntity *NewTarget, CEntity *AttachEntity, CVector &vecOffset,
                                        CVector &vecLookAt, float fTilt, Int16 CamSwitchStyle, int WhoIsTakingControl)
{
    bool SafeToTakeControl = true;

    if (WhoIsTakingControl == OBBE_CAM_CONTROL)
    {
        if (WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL)
            SafeToTakeControl = false;
    }

    if (SafeToTakeControl)
    {
        WhoIsInControlOfTheCamera = WhoIsTakingControl;

        if (AttachEntity == NULL)
        {
            if (FindPlayerVehicle(-1, false))
                AttachEntity = FindPlayerVehicle(-1, false);
            else
                AttachEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
        }

        if (NewTarget)
        {
            TIDYREF(pTargetEntity, &pTargetEntity);
            pTargetEntity = NewTarget;
            REGREF(NewTarget, &pTargetEntity);
            m_bLookingAtVector = false;
        }
        else
        {
            m_bLookingAtVector = true;
            if (vecLookAt != vecOffset)
            {
                m_vecAttachedCamLookAt = vecLookAt;
            }
            else
            {
                m_vecAttachedCamLookAt = CVector(0.0f, 0.0f, 0.0f);
            }
        }

        if (vecOffset != CVector(0.0f, 0.0f, 0.0f))
        {
            m_vecAttachedCamOffset = vecOffset;
        }
        else
        {
            m_vecAttachedCamOffset = CVector(0.0f, 0.0f, 2.0f);
        }

        m_fAttachedCamAngle = fTilt;
        TIDYREF(pAttachedEntity, &pAttachedEntity);
        pAttachedEntity = AttachEntity;
        REGREF(AttachEntity, &pAttachedEntity);
        m_iModeToGoTo = CCam::MODE_ATTACHCAM;
        m_iTypeOfSwitch = CamSwitchStyle;
        m_bLookingAtPlayer = false;
        m_bStartInterScript = true;
        {
            CPlayerPed *pPlayer = FindPlayerPed(-1);
        }
    }
}

void CCamera::TakeControlWithSpline(Int16 CamSwitchStyle)
{
    m_iModeToGoTo = CCam::MODE_FLYBY;
    m_bLookingAtPlayer = false;
    m_bLookingAtVector = false;
    m_bcutsceneFinished = false;
    m_iTypeOfSwitch = CamSwitchStyle;
    m_bStartInterScript = true;
}

float fHeliMinHeightAboveWater = 1.0f;

float fSeaplaneMinHeightAboveWater = -2.0f;

bool CCamera::TryToStartNewCamMode(Int32 MovieCamMode)
{
    CVector FixedCoors, Speed;
    float NewZ;
    bool bIs;
    CVector Diff;
    Int32 i;
    CVehicle *pVeh;
    CAutomobile *pCar;
    float HorizontalAng;
    bool GroundFound;
    float GroundPosZ;
    CVector CamDiff;

    switch (MovieCamMode)
    {
    case MOVIECAM0:
    {
        CVehicle *pVehicle = FindPlayerVehicle(-1, false);
        if (!pVehicle)
            return false;

        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                return false;
        }

        if (pVehicle->GetModelIndex() == MODEL_RHINO)
            return false;

        {
            CVector TempSource, TempFront;
            float Angle = 0.0f;
            TempSource = Multiply3x3(FindPlayerVehicle(-1, false)->GetMatrix(), CVector(-1.4f, -2.3f, 0.3f));
            TempSource += FindPlayerVehicle(-1, false)->GetPosition();
            // a statement whose only trace is this call (its result is unused)
            TempFront = FindPlayerVehicle(-1, false)->GetMatrix().GetForward();

            if (!CWorld::GetIsLineOfSightClear(pVehicle->GetPosition(), TempSource, true, false, false, false, false,
                                               false, false))
                return false;
        }
        TakeControl(pVehicle, CCam::MODE_WHEELCAM, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
        return true;
    }
    case MOVIECAM1:
        FixedCoors = FindPlayerCoors(-1);
        Speed = FindPlayerSpeed(-1);
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * MOVIECAM1_DIST_AHEAD;
        FixedCoors += CVector(Speed.y * MOVIECAM1_DIST_SIDE, -Speed.x * MOVIECAM1_DIST_SIDE, 0.0f);
        if (FindPlayerVehicle(-1, false))
        {
            if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return false;
            }
        }
        NewZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z + MOVIECAM_GROUND_PROBE_HEIGHT,
                                             &bIs, NULL);
        if (!bIs)
        {
            NewZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z - MOVIECAM_GROUND_PROBE_HEIGHT,
                                               &bIs);
        }
        if (bIs)
            FixedCoors.z = NewZ + MOVIECAM1_HEIGHT;

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;
        Diff = FindPlayerCoors(-1) - FixedCoors;
        Diff.z = 0.0f;
        if ((Diff.Magnitude() > MOVIECAM1_MAX_DIST && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f) ||
            Diff.Magnitude() < MOVIECAM1_MIN_DIST)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(-1), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    case MOVIECAM2:
        if (FindPlayerVehicle(-1, false))
        {
            if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return false;
            }
        }
        FixedCoors = FindPlayerCoors(-1);
        Speed = FindPlayerSpeed(-1);
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * MOVIECAM2_DIST_AHEAD;
        FixedCoors += CVector(Speed.y * MOVIECAM2_DIST_SIDE, -Speed.x * MOVIECAM2_DIST_SIDE, 0.0f);
        NewZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z + MOVIECAM_GROUND_PROBE_HEIGHT,
                                             &bIs, NULL);
        if (!bIs)
        {
            NewZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z - MOVIECAM_GROUND_PROBE_HEIGHT,
                                               &bIs);
        }
        if (bIs)
            FixedCoors.z = NewZ + MOVIECAM2_HEIGHT;

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;
        Diff = FindPlayerCoors(-1) - FixedCoors;
        Diff.z = 0.0f;
        if ((Diff.Magnitude() > MOVIECAM2_MAX_DIST && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f) ||
            Diff.Magnitude() < MOVIECAM2_MIN_DIST)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(-1), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
        RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_SMALL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    case MOVIECAM3:
        FixedCoors = FindPlayerCoors(-1);
        Speed = FindPlayerSpeed(-1);
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * MOVIECAM3_DIST_AHEAD;
        FixedCoors += CVector(Speed.y * MOVIECAM3_DIST_SIDE, -Speed.x * MOVIECAM3_DIST_SIDE, 0.0f);
        FixedCoors.z += MOVIECAM3_HEIGHT;

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(-1), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;

        RwCameraSetNearClipPlane(Scene.camera, CAM_NEAR_CLIP_SMALL);
        return true;
    case MOVIECAM5:
        FixedCoors = FindPlayerCoors(-1);
        Speed = FindPlayerSpeed(-1);
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * MOVIECAM5_DIST_AHEAD;
        FixedCoors += CVector(-Speed.y * MOVIECAM5_DIST_SIDE, Speed.x * MOVIECAM5_DIST_SIDE, 0.0f);
        NewZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z + MOVIECAM_GROUND_PROBE_HEIGHT,
                                             &bIs, NULL);
        if (!bIs)
        {
            NewZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z - MOVIECAM_GROUND_PROBE_HEIGHT,
                                               &bIs);
        }
        if (bIs)
            FixedCoors.z = NewZ + MOVIECAM5_HEIGHT;

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(-1), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    case MOVIECAM6:
        TakeControl(FindPlayerEntity(-1), CCam::MODE_1STPERSON, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
        return true;
    case MOVIECAM7:
    {
        if (FindPlayerPed(-1)->GetWantedLevel() < 1)
            return false;
        if (!FindPlayerVehicle(-1, false))
            return false;

        if (FindPlayerVehicle(-1, false))
        {
            if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return false;
            }
        }

        CVehiclePool &VehiclePool = CPools::GetVehiclePool();
        i = VehiclePool.GetSize();

        while (i--)
        {
            pVeh = VehiclePool.GetSlot(i);
            if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR && pVeh != FindPlayerVehicle(-1, false) &&
                pVeh->GetIsLawEnforcer() && pVeh->GetStatus() == STATUS_PHYSICS)
            {
                float DiffX, DiffY;
                DiffX = pVeh->GetPosition().x - FindPlayerCoors(-1).x;
                DiffY = pVeh->GetPosition().y - FindPlayerCoors(-1).y;

                if ((FindPlayerCoors(-1) - pVeh->GetPosition()).Magnitude() < MOVIECAM_COP_CAR_RANGE &&
                    DiffX * FindPlayerVehicle(-1, false)->GetMatrix().GetForward().x +
                            DiffY * FindPlayerVehicle(-1, false)->GetMatrix().GetForward().y <
                        0.0f &&
                    pVeh->GetMatrix().GetForward().x * FindPlayerVehicle(-1, false)->GetMatrix().GetForward().x +
                            pVeh->GetMatrix().GetForward().y *
                                FindPlayerVehicle(-1, false)->GetMatrix().GetForward().y >
                        MOVIECAM_COP_CAR_MIN_ALIGNMENT)
                {
                    TakeControl(pVeh, CCam::MODE_CAM_ON_A_STRING, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

                    if (!CameraObscuredByWaterLevel())
                        return true;
                }
            }
        }
        return false;
    }
    case MOVIECAM8:
    {
        if (FindPlayerPed(-1)->GetWantedLevel() < 1)
            return false;
        if (!FindPlayerVehicle(-1, false))
            return false;

        CVehiclePool &VehiclePool2 = CPools::GetVehiclePool();
        i = VehiclePool2.GetSize();

        if (FindPlayerVehicle(-1, false))
        {
            if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                if (pTargetEntity->GetModelIndex() != MODEL_SKIMMER)
                    return false;
            }
        }

        while (i--)
        {
            pVeh = VehiclePool2.GetSlot(i);
            if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR && pVeh != FindPlayerVehicle(-1, false) &&
                pVeh->GetIsLawEnforcer())
            {
                float DiffX, DiffY;
                DiffX = pVeh->GetPosition().x - FindPlayerCoors(-1).x;
                DiffY = pVeh->GetPosition().y - FindPlayerCoors(-1).y;

                if ((FindPlayerCoors(-1) - pVeh->GetPosition()).Magnitude() < MOVIECAM_COP_CAR_RANGE)
                    if (DiffX * FindPlayerVehicle(-1, false)->GetMatrix().GetForward().x +
                            DiffY * FindPlayerVehicle(-1, false)->GetMatrix().GetForward().y <
                        0.0f)
                        if (pVeh->GetMatrix().GetForward().x *
                                    FindPlayerVehicle(-1, false)->GetMatrix().GetForward().x +
                                pVeh->GetMatrix().GetForward().y *
                                    FindPlayerVehicle(-1, false)->GetMatrix().GetForward().y >
                            MOVIECAM_COP_CAR_MIN_ALIGNMENT)
                        {
                            CVector TempSource, TempFront;
                            float Angle = 0.0f;
                            TempSource = Multiply3x3(pVeh->GetMatrix(), CVector(-1.4f, -2.3f, 0.3f));
                            TempSource += pVeh->GetPosition();

                            if (!CWorld::GetIsLineOfSightClear(pVeh->GetPosition(), TempSource, true, false, false,
                                                               false, false, false, false))
                                return false;

                            TakeControl(pVeh, CCam::MODE_WHEELCAM, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

                            if (!CameraObscuredByWaterLevel())
                                return true;
                        }
            }
        }
        return false;
    }
    case MOVIECAM15:
    {
        if (!FindPlayerVehicle(-1, false))
            return false;
        FixedCoors = FindPlayerCoors(-1);
        Speed = FindPlayerSpeed(-1);
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * HELI_CAM_DIST_AWAY_ONE;
        FixedCoors.z = FindPlayerCoors(-1).z + 0.5f;
        if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            FixedCoors.z += 1.0f;

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CVector CamDiff = FindPlayerCoors(-1) - FixedCoors;
        Diff = FindPlayerCoors(-1) - FixedCoors;
        Diff.z = 0.0f;
        if ((CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_ONE && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f) ||
            CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_ONE)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(-1), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    }
    case MOVIECAM16:
    {
        if (!FindPlayerVehicle(-1, false))
            return false;
        FixedCoors = FindPlayerCoors(-1);
        Speed = FindPlayerSpeed(-1);
        Speed.z = 0.0f;
        Speed.Normalise();
        float HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(60.0f);
        Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
        Speed.Normalise();
        FixedCoors += Speed * HELI_CAM_DIST_AWAY_TWO;
        FixedCoors.z = FindPlayerCoors(-1).z - 5.5f;

        bool RoofFound = false;
        float RoofPosZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofFound);
        if (RoofFound)
        {
            FixedCoors.z = RoofPosZ + 0.5f;
        }
        else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofPosZ, NULL, NULL))
        {
            float fMinHeightAboveWater = fHeliMinHeightAboveWater;
            if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

            if (FixedCoors.z < RoofPosZ + fMinHeightAboveWater)
                FixedCoors.z = RoofPosZ + fMinHeightAboveWater;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CVector CamDiff = FindPlayerCoors(-1) - FixedCoors;
        if (CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_TWO || CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_TWO)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(-1), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    }
    case MOVIECAM17:
    {
        if (!FindPlayerVehicle(-1, false))
            return false;
        FixedCoors = FindPlayerCoors(-1);
        Speed = FindPlayerSpeed(-1);
        Speed.z = 0.0f;
        Speed.Normalise();
        float HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(190.0f);
        Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
        Speed.Normalise();
        FixedCoors += Speed * HELI_CAM_DIST_AWAY_THREE;
        FixedCoors.z = FindPlayerCoors(-1).z - 1.0f;

        bool RoofFound = false;
        float RoofPosZ = CWorld::FindRoofZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofFound);
        if (RoofFound)
        {
            FixedCoors.z = RoofPosZ + 0.5f;
        }
        else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &RoofPosZ, NULL, NULL))
        {
            float fMinHeightAboveWater = fHeliMinHeightAboveWater;
            if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

            if (FixedCoors.z < RoofPosZ + fMinHeightAboveWater)
                FixedCoors.z = RoofPosZ + fMinHeightAboveWater;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CamDiff = FindPlayerCoors(-1) - FixedCoors;
        Diff = FindPlayerCoors(-1) - FixedCoors;
        Diff.z = 0.0f;
        if ((CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_THREE && DotProduct(FindPlayerSpeed(-1), Diff) > 0.0f) ||
            CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_THREE)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(-1), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    }
    case MOVIECAM18:
    {
        FixedCoors = FindPlayerCoors(-1);
        if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            FixedCoors.z += HELI_CAM_DIST_AWAY_FOUR;
        else
            FixedCoors.z -= HELI_CAM_DIST_AWAY_FOUR;

        Speed = FindPlayerSpeed(-1);
        HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(145.0f);
        Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * 15.0f;

        GroundFound = false;
        GroundPosZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundFound, NULL);
        if (GroundPosZ == 1.0f)
        {
            if (FixedCoors.z < 1.0f)
                FixedCoors.z = 1.5f;
        }
        else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundPosZ, NULL, NULL))
        {
            float fMinHeightAboveWater = fHeliMinHeightAboveWater;
            if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

            if (FixedCoors.z < GroundPosZ + fMinHeightAboveWater)
                FixedCoors.z = GroundPosZ + fMinHeightAboveWater;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CVector CamDiff = FindPlayerCoors(-1) - FixedCoors;
        if (CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FOUR || CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FOUR)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(-1), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    }
    case MOVIECAM19:
        FixedCoors = FindPlayerCoors(-1);
        if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            FixedCoors.z += 4.0f;
        else
            FixedCoors.z -= 1.0f;

        Speed = FindPlayerSpeed(-1);
        HorizontalAng = CGeneral::GetATanOfXY(Speed.x, Speed.y) + DEGTORAD(28.0f);
        Speed += CVector(CMaths::Cos(HorizontalAng), CMaths::Sin(HorizontalAng), 0.0f);
        Speed.z = 0.0f;
        Speed.Normalise();
        FixedCoors += Speed * 12.5f;

        GroundFound = false;
        GroundPosZ = CWorld::FindGroundZFor3DCoord(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundFound, NULL);
        if (GroundPosZ == 1.0f)
        {
            if (FixedCoors.z < 1.0f)
                FixedCoors.z = 1.5f;
        }
        else if (CWaterLevel::GetWaterLevelNoWaves(FixedCoors.x, FixedCoors.y, FixedCoors.z, &GroundPosZ, NULL, NULL))
        {
            float fMinHeightAboveWater = fHeliMinHeightAboveWater;
            if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                fMinHeightAboveWater = fSeaplaneMinHeightAboveWater;

            if (FixedCoors.z < GroundPosZ + fMinHeightAboveWater)
                FixedCoors.z = GroundPosZ + fMinHeightAboveWater;
        }

        if (!CWorld::GetIsLineOfSightClear(FindPlayerCoors(-1), FixedCoors, true, false, false, false, false, false,
                                           false))
            return false;

        CamDiff = FindPlayerCoors(-1) - FixedCoors;
        if (CamDiff.Magnitude() > HELI_CAM_MAX_DIST_AWAY_FIVE || CamDiff.Magnitude() < HELI_CAM_DIST_TOO_CLOSE_FIVE)
            return false;

        SetCamPositionForFixedMode(FixedCoors, CVector(0.0f, 0.0f, 0.0f));
        TakeControl(FindPlayerEntity(-1), CCam::MODE_FIXED, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);

        if (CameraObscuredByWaterLevel())
            return false;
        return true;
    case MOVIECAM20:
        if (Cams[ActiveCam].Process_DW_HeliChaseCam(false))
        {
            TakeControl(FindPlayerEntity(-1), CCam::MODE_DW_HELI_CHASE, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM21:
        if (Cams[ActiveCam].Process_DW_CamManCam(false))
        {
            TakeControl(FindPlayerEntity(-1), CCam::MODE_DW_CAM_MAN, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM22:
        if (Cams[ActiveCam].Process_DW_BirdyCam(false))
        {
            TakeControl(FindPlayerEntity(-1), CCam::MODE_DW_BIRDY, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM23:
        if (Cams[ActiveCam].Process_DW_PlaneSpotterCam(false))
        {
            TakeControl(FindPlayerEntity(-1), CCam::MODE_DW_PLANE_SPOTTER, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM24:
        if (Cams[ActiveCam].Process_DW_DogFightCam(false))
        {
            TakeControl(FindPlayerEntity(-1), CCam::MODE_DW_DOG_FIGHT, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAM25:
        if (Cams[ActiveCam].Process_DW_FishCam(false))
        {
            TakeControl(FindPlayerEntity(-1), CCam::MODE_DW_FISH, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAMPLANE1:
        if (Cams[ActiveCam].Process_DW_PlaneCam1(false))
        {
            TakeControl(FindPlayerEntity(-1), CCam::MODE_DW_PLANECAM1, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAMPLANE2:
        if (Cams[ActiveCam].Process_DW_PlaneCam2(false))
        {
            TakeControl(FindPlayerEntity(-1), CCam::MODE_DW_PLANECAM2, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case MOVIECAMPLANE3:
        if (Cams[ActiveCam].Process_DW_PlaneCam3(false))
        {
            TakeControl(FindPlayerEntity(-1), CCam::MODE_DW_PLANECAM3, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
            if (CameraObscuredByWaterLevel())
                return false;
            return true;
        }
        return false;
    case CAM_ON_A_STRING_LAST_RESORT:
        TakeControl(FindPlayerEntity(-1), CCam::MODE_CAM_ON_A_STRING, TRANS_JUMP_CUT, OBBE_CAM_CONTROL);
        return true;
    }
    return false;
}

void CCamera::UpdateAimingCoors(const CVector &NewAimingCoors)
{
    m_cvecAimingTargetCoors = NewAimingCoors;
}

float ARRESTDIST_BEHIND_COP = 5.0f;

float ARRESTDIST_RIGHTOF_COP = 3.0f;

float ARRESTDIST_ABOVE_COP = 1.4f;

float ARRESTDIST_MINFROM_PLAYER = 8.0f;

bool CCam::GetLookOverShoulderPos(CEntity *pTargetEntity, CPed *pCopPed, CVector &vecTarget, CVector &vecSource)
{
    if (pTargetEntity == NULL || pCopPed == NULL)
        return false;

    float fTempMagnitude = 0.0f;
    CVector CopPosition = pCopPed->GetPosition();
    CVector CopToPlayer = vecTarget - CopPosition;

    CVector vecTempDirn = CrossProduct(CopToPlayer, CVector(0.0f, 0.0f, 1.0f));
    vecTempDirn.Normalise();

    CopPosition += vecTempDirn * ARRESTDIST_RIGHTOF_COP;

    CopToPlayer.Normalise();
    if (CopToPlayer.z < -0.7071f)
    {
        CopToPlayer.z = -0.7071f;
        float fTempScale2d = CopToPlayer.Magnitude2D() / 0.7071f;
        if (fTempScale2d > 0.0f)
        {
            CopToPlayer.x /= fTempScale2d;
            CopToPlayer.y /= fTempScale2d;
        }
        CopToPlayer.Normalise();
    }
    else if (CopToPlayer.z > 0.0f)
    {
        CopToPlayer.z = 0.0f;
        CopToPlayer.Normalise();
    }

    CopPosition -= ARRESTDIST_BEHIND_COP * CopToPlayer;

    CopToPlayer = vecTarget - CopPosition;

    fTempMagnitude = CopToPlayer.Magnitude();
    if (fTempMagnitude < ARRESTDIST_MINFROM_PLAYER && fTempMagnitude > 0.0f)
        CopToPlayer *= ARRESTDIST_MINFROM_PLAYER / fTempMagnitude;

    vecSource = vecTarget - CopToPlayer;

    return true;
}

bool CCam::GetLookAlongGroundPos(CEntity *pTargetEntity, CPed *pCopPed, CVector &vecTarget, CVector &vecSource)
{
    if (pTargetEntity == NULL || pCopPed == NULL)
        return false;

    float fTempMagnitude = 0.0f;
    CVector CopPosition = pCopPed->GetPosition();
    CVector CopToPlayer = vecTarget - CopPosition;
    CopToPlayer.z = 0.0f;
    CopToPlayer.Normalise();

    vecSource = vecTarget + ARRESTDIST_ALONG_GROUND * CopToPlayer;
    vecSource += ARRESTDIST_SIDE_GROUND * CrossProduct(CopToPlayer, CVector(0.0f, 0.0f, 1.0f));
    vecSource.z = vecTarget.z + 5.0f;

    bool bGroundFound = false;
    float fGroundZ = CWorld::FindGroundZFor3DCoord(vecSource.x, vecSource.y, vecSource.z, &bGroundFound, NULL);
    if (bGroundFound)
        vecSource.z = fGroundZ + ARRESTDIST_ABOVE_GROUND;

    return true;
}

float ARRESTCAM_LAMP_BEST_DIST = 17.0f;

bool CCam::GetLookFromLampPostPos(CEntity *pTargetEntity, CPed *pCopPed, CVector &vecTarget, CVector &vecSource)
{
    CEntity *ppResults[16];
    CEntity *pFoundEntity = NULL;
    int16 nNum, i;
    float BestDist = 10000.0f, Dist;
    CVector vecTestLosTarget, vecTestLosStart;

    CWorld::FindObjectsInRange(vecTarget, 30.0f, true, &nNum, 15, ppResults, false, false, false, true, true);

    for (i = 0; i < nNum; i++)
    {
        if (ppResults[i]->GetIsStatic() && ppResults[i]->GetMatrix().GetUp().z > CAM_LAMPPOST_MIN_UP_Z &&
            bIsLampPost(ppResults[i]->GetModelIndex()))
        {
            Dist = (ppResults[i]->GetPosition() - vecTarget).Magnitude2D();
            if (Dist > 5.0f && CMaths::Abs(ARRESTCAM_LAMP_BEST_DIST - Dist) < BestDist)
            {
                vecTestLosStart = ppResults[i]->GetColModel().GetBoundBox().m_vecMax;
                vecTestLosStart = ppResults[i]->GetMatrix() * vecTestLosStart;

                vecTestLosTarget = vecTestLosStart - vecTarget;
                vecTestLosTarget.Normalise();
                vecTestLosTarget += vecTarget;

                if (CWorld::GetIsLineOfSightClear(vecTestLosStart, vecTestLosTarget, true, false, false, false, false,
                                                  true, true))
                {
                    BestDist = CMaths::Abs(ARRESTCAM_LAMP_BEST_DIST - Dist);
                    pFoundEntity = ppResults[i];
                    vecSource = vecTestLosStart;
                }
            }
        }
    }

    if (pFoundEntity)
        return true;
    else
        return false;
}

void CCam::DoCamBump(float fBumpHorz, float fBumpVert)
{
    m_fCamBumpedHorz = fBumpHorz;
    m_fCamBumpedVert = fBumpVert;
    m_nCamBumpedTime = CTimer::GetTimeInMilliseconds();
}

SCamColVars gCamColVars[CAM_COL_VARS_MAX] = {
    {1.0f, 3.0f, 0.1f, 0.75f, 0.04f, 0.2f},   {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},   {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.1f, 0.5f, 0.05f, 0.2f},   {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.05f, 0.3f, 0.05f, 0.2f},  {0.65f, 3.0f, 0.1f, 0.5f, 0.05f, 0.2f},
    {0.65f, 3.0f, 0.1f, 0.3f, 0.05f, 0.2f},   {0.65f, 3.0f, 0.05f, 0.3f, 0.05f, 0.2f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.07f, 0.3f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.05f, 0.3f, 0.05f, 0.1f}, {0.65f, 0.65f, 0.02f, 0.3f, 0.05f, 0.1f},
    {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},   {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},   {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},   {0.65f, 3.0f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.25f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
    {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},  {0.65f, 0.65f, 0.1f, 0.1f, 0.05f, 0.1f},
};

uint8 gCurCamColVars = CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE;

float gCurDistForCam = 1.0f;

SCamColVars *gpCamColVars = &gCamColVars[gCurCamColVars];

float gPedMaxHeight = 2.0f;

float gPedCylinderWidth = 1.0f;

float gPedClipDist;

void CCamera::SetCamCollisionVarDataSet(int32 id)
{
    if (gCurCamColVars == id)
        return;

    gCurDistForCam = 1.0f;
    gCurCamColVars = id;
    gpCamColVars = &gCamColVars[id];
}

void CCamera::SetNearClipBasedOnPedCollision(float nearestDist)
{
    float len = CMaths::Sqrt(nearestDist);

    len /= gPedClipDist;
    float clipMax = 0.3f;
    float clipMin = gpCamColVars->clippingDistance;
    float clipRange = clipMax - clipMin;

    static float gScalePedClipping = 0.25f;
    float newClip = clipMin + len * gScalePedClipping * clipRange;

    newClip = MAX(newClip, clipMin);

    RwCameraSetNearClipPlane(Scene.camera, newClip);
}

float gRadiusScalarForLengthToVehicle = 0.2939f;

float gLastRadiusUsedInCollisionPreventionOfCamera;

bool CCamera::CameraColDetAndReact(CVector *pSource, CVector *pVecTargetCoords)
{
    bool bCollided = false;
    CVector dest;
    float dist;
    CVector delta = *pSource - *pVecTargetCoords;

    bool bClippingIsSetNear = false;

    // the camera's radius grows with its distance from the target
    float len = delta.Magnitude();
    float radius = gRadiusScalarForLengthToVehicle * len * gpCamColVars->camRad;

    // stay out of the entity the camera ignores (the player's vehicle)
    if (gCurCamColVars >= CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE)
    {
        CEntity *pEntity = CWorld::pIgnoreEntity;
        if (pEntity && pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_CAR)
        {
            static uint32 DIST_LOWEST_Z_STORED;
            static float DIST_LOWEST_Z;
            if (pEntity->GetModelIndex() != DIST_LOWEST_Z_STORED)
            {
                CColModel &colModel = pEntity->GetColModel();
                CCollisionData *pColData = colModel.GetCollisionData();
                DIST_LOWEST_Z = 100.0f;
                if (pColData)
                {
                    for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
                    {
                        if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius <
                            DIST_LOWEST_Z)
                            DIST_LOWEST_Z =
                                pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius;
                    }
                }
                DIST_LOWEST_Z_STORED = pEntity->GetModelIndex();
            }

            float fCamPosZ = DotProduct(*pVecTargetCoords - pEntity->GetPosition(), pEntity->GetMatrix().GetUp());
            fCamPosZ = CMaths::Max(0.2f, fCamPosZ - DIST_LOWEST_Z);
            fCamPosZ = MIN(gpCamColVars->maxCamRad, fCamPosZ);
            radius = MIN(fCamPosZ, radius);
        }
        else if (pEntity)
        {
            CVector d = CModelInfo::GetBoundingBox(pEntity->m_nModelIndex).GetBoundBox().m_vecMax -
                        CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBox().m_vecMin;
            d *= 0.5f;
            // the smallest of the three, written out (MIN(MIN(d.x, d.y), d.z) is promoted to registers; this keeps d's
            // components on the stack and selects their addresses, as the original does)
            float smallestDim = d.x < d.y ? (d.x < d.z ? d.x : d.z) : (d.y < d.z ? d.y : d.z);
            smallestDim = MIN(gpCamColVars->maxCamRad, smallestDim);
            radius = MIN(smallestDim, radius);
        }
    }

    radius = MIN(radius, gpCamColVars->maxCamRad);

    static float gThinnestCollisionRadiusAllowed = 0.65f;
    float thinRad = gThinnestCollisionRadiusAllowed;

    radius = MAX(radius, thinRad);

    float minDist = gpCamColVars->camMinDist;

    if (gCurCamColVars < CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE)
    {
        static float minDistAllowedToPlayer = 0.3f;
        static float minDistAllowedToPlayer2 = 0.18f;

        float minDistAllowed = minDistAllowedToPlayer;
        if (gCurCamColVars < CAM_COL_VARS_PLAYER_OUTSIDE_NEAR_RANGE)
            minDistAllowed = minDistAllowedToPlayer2;

        CVector delta = *pSource - *pVecTargetCoords;
        float len = delta.Magnitude();

        minDist = minDistAllowed / len;
    }

    bool bIsABike = false;
    static float gNearestDistToBikeAllowed = 0.05f;
    if (gCurCamColVars >= CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE)
    {
        CEntity *pEntity = CWorld::pIgnoreEntity;
        if (pEntity && pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            minDist = gNearestDistToBikeAllowed;
            bIsABike = true;
        }
    }

    gLastRadiusUsedInCollisionPreventionOfCamera = radius;

    if (TheCamera.ConeCastCollisionResolve(pSource, pVecTargetCoords, &dest, radius, minDist, &dist))
    {
        bCollided = true;
        if (dist <= gpCamColVars->distToModClipping)
        {
            RwCameraSetNearClipPlane(Scene.camera, gpCamColVars->clippingDistance);
        }
    }

    if (dist < gCurDistForCam)
    {
        gCurDistForCam = dist;
    }
    else
    {
        static CVector gCamPosCached(0.0f, 0.0f, 0.0f);
        static float gSpeedToConsiderZoomOut = 0.0001f;
        static float gMaxAmountToZoomOutCurDistTForCamCollision = 0.05f;
        CVector d = *pSource - gCamPosCached;
        float len = d.MagnitudeSqr();

        if (len > gSpeedToConsiderZoomOut)
        {
            float moveDelta = gpCamColVars->speedZoomOut * CTimer::GetTimeStep();
            float amountToMove = moveDelta * (dist - gCurDistForCam);
            amountToMove = MIN(amountToMove, gMaxAmountToZoomOutCurDistTForCamCollision);

            gCurDistForCam += amountToMove;
        }

        gCamPosCached = *pSource;
    }

    if (gCurDistForCam > 1.0f)
        gCurDistForCam = 1.0f;

    *pSource = *pVecTargetCoords + delta * gCurDistForCam;

    if (bIsABike)
    {
        static float gCollisionTriggerForNearerClipOnBikes = 0.5f;
        if (gCurDistForCam < gCollisionTriggerForNearerClipOnBikes)
        {
            static float gBikeNearClip = 0.05f;
            RwCameraSetNearClipPlane(Scene.camera, gBikeNearClip);
        }
    }

    return bCollided;
}

bool CCamera::ConeCastCollisionResolve(CVector *pPos, CVector *pLookAt, CVector *pDest, float rad, float minDist,
                                       float *pDist)
{
    if (*pPos == *pLookAt)
        return false;

    CColSphere lookAt;
    lookAt.Set(rad, *pLookAt, 0, 0, 255);

    CColSphere cam;
    cam.Set(rad, *pPos, 0, 0, 255);

    bool bCollided = CCollision::CameraConeCastVsWorldCollision(&lookAt, &cam, pDist, minDist);

    if (bCollided)
    {
        CVector d = *pPos - *pLookAt;
        *pDest = *pLookAt + *pDist * d;
    }
    else
    {
        *pDest = *pPos;
        *pDist = 1.0f;
    }

    return bCollided;
}

void CCamera::SetColVarsAimWeapon(int32 nAimType)
{
    switch (nAimType)
    {
    case AIMWEAPON_ONFOOT:
        SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_ONFOOT);
        break;
    case AIMWEAPON_ONBIKE:
        SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_ONBIKE);
        break;
    case AIMWEAPON_INCAR:
        SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_INCAR);
        break;
    case AIMWEAPON_MELEE:
        SetCamCollisionVarDataSet(CAM_COL_VARS_PLAYER_AIM_WEAP_MELEE);
        break;
    }
}

void CCamera::SetColVarsPed(int32 nType, int32 nPedZoom)
{
    // zooms ZOOM_ONE..ZOOM_THREE pick each set's near, medium and far range
    switch (nType)
    {
    case FOLLOW_PED_OUTSIDE:
        SetCamCollisionVarDataSet(nPedZoom + CAM_COL_VARS_PLAYER_OUTSIDE_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_PED_INSIDE:
        SetCamCollisionVarDataSet(nPedZoom + CAM_COL_VARS_PLAYER_INSIDE_NEAR_RANGE - ZOOM_ONE);
        break;
    }
}

void CCamera::SetColVarsVehicle(int32 nType, int32 nCarZoom)
{
    // zooms ZOOM_ONE..ZOOM_THREE pick each set's near, medium and far range; boats use the cars' sets
    switch (nType)
    {
    case FOLLOW_CAR_INCAR:
    case FOLLOW_CAR_INBOAT:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_ONBIKE:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_BIKE_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_INHELI:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_HELI_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_INPLANE:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_PLANE_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_RCCAR:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_RCCAR_NEAR_RANGE - ZOOM_ONE);
        break;
    case FOLLOW_CAR_RCHELI:
        SetCamCollisionVarDataSet(nCarZoom + CAM_COL_VARS_FOLLOW_RCHELI_NEAR_RANGE - ZOOM_ONE);
        break;
    }
}

void CCamera::CameraGenericModeSpecialCases(CPed *pPed)
{
    m_numExtrasEntitysToIgnore = 0;

    if (!pPed)
        return;

    CTaskSimpleHoldEntity *pTaskHold = pPed->GetPedIntelligence()->GetTaskHold(false);
    if (pTaskHold)
    {
        CEntity *pEnt = pTaskHold->GetEntityBeingHeld();
        if (pEnt)
        {
            m_pExtrasEntitysToIgnore[m_numExtrasEntitysToIgnore++] = pEnt;
        }
    }
}

void CCamera::CameraPedModeSpecialCases(CPed *pPed)
{
    CCollision::bCamCollideWithVehicles = true;
    CCollision::bCamCollideWithObjects = true;
    CCollision::bCamCollideWithPeds = true;
}

void CCamera::CameraPedAimModeSpecialCases(CPed *pPed)
{
    CCollision::bCamCollideWithVehicles = true;
    CCollision::bCamCollideWithObjects = true;
    CCollision::bCamCollideWithPeds = true;

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        m_pExtrasEntitysToIgnore[m_numExtrasEntitysToIgnore++] = pPed->m_pMyVehicle;
    }
}

void CCamera::CameraVehicleModeSpecialCases(CVehicle *pVehicle)
{
    static float SPEED_FOR_CAMERA_TO_IGNORE_VECHICLES = 0.2f;

    float speedSqr = pVehicle->m_vecMoveSpeed.MagnitudeSqr();

    // every store is merged from both arms (line 0 in LookBehind's inlined copy, the if's line here); this order of
    // the arms' statements is the one that puts the Peds and Objects stores in the original's order both here and in
    // the inlined copies (the line count, 16620-16636, fits four statements per arm). relVelCamCollisionVehiclesSqr
    // comes first: arm64 loads its GOT entry before bCamCollideWithVehicles' (here, LookBehind and LookRight)
    if (speedSqr > SPEED_FOR_CAMERA_TO_IGNORE_VECHICLES * SPEED_FOR_CAMERA_TO_IGNORE_VECHICLES)
    {
        CCollision::relVelCamCollisionVehiclesSqr = 1.0f * 1.0f;
        CCollision::bCamCollideWithVehicles = true;
        CCollision::bCamCollideWithPeds = false;
        CCollision::bCamCollideWithObjects = false;
    }
    else
    {
        CCollision::relVelCamCollisionVehiclesSqr = 0.1f * 0.1f;
        CCollision::bCamCollideWithVehicles = true;
        CCollision::bCamCollideWithPeds = true;
        CCollision::bCamCollideWithObjects = true;
    }

    CEntity *pTrailer = pVehicle->m_pVehicleBeingTowed;
    if (pTrailer)
    {
        m_pExtrasEntitysToIgnore[m_numExtrasEntitysToIgnore++] = pTrailer;
    }
}

bool CCamera::IsExtraEntityToIgnore(CEntity *pEntity)
{
    for (int32 i = 0; i < m_numExtrasEntitysToIgnore; i++)
    {
        if (m_pExtrasEntitysToIgnore[i] == pEntity)
            return true;
    }

    return false;
}

bool CCamera::ConsiderPedAsDucking(CPed *pPed)
{
    CTaskSimpleDuck *pTask = pPed->GetPedIntelligence()->GetTaskDuck(true);
    return pTask && pPed->m_nPedFlags.bIsDucking && !pTask->GetIsAborting();
}

// the values are unconfirmed (folded: the code only shows -0.7f and 0xbe4ccccc, which is -0.7f + 0.5f)
static float gDuckBugFixLo = -0.7f;

static float gDuckBugFixMed = -0.7f + 0.5f;

void CCamera::ResetDuckingSystem(CPed *pPed)
{
    m_duckZMod = 0.0f;
    m_duckZMod_Aim = 0.0f;

    if (pPed && ConsiderPedAsDucking(pPed))
    {
        float speedSqr = pPed->GetMoveSpeed().MagnitudeSqr();
        {
            bool bPedIsMoving = speedSqr > 0.001f * 0.001f;

            m_duckZMod = gDuckBugFixLo;
            if (bPedIsMoving)
                m_duckZMod = gDuckBugFixMed;
            m_duckZMod_Aim = -0.35f;
        }
    }
}

void CCamera::HandleCameraMotionForDucking(CPed *pPed, CVector *pSource, CVector *pTarget, bool bIsLookingBehind)
{
    CTaskSimpleDuck *pTask = pPed->GetPedIntelligence()->GetTaskDuck(true);
    float duckZModTo = 0.0f;

    if (ConsiderPedAsDucking(pPed))
    {
        bool bPedIsMoving = pPed->GetMoveSpeed().MagnitudeSqr() > 0.001f * 0.001f;

        if (bPedIsMoving)
            duckZModTo = gDuckBugFixMed;
        else
            duckZModTo = gDuckBugFixLo;
    }

    float speed = 0.1f * CTimer::GetTimeStep();
    float delta = duckZModTo - m_duckZMod;

    if (!bIsLookingBehind)
        m_duckZMod += delta * speed;

    if (pSource)
        pSource->z += m_duckZMod;

    if (pTarget)
        pTarget->z += m_duckZMod;
}

void CCamera::HandleCameraMotionForDuckingDuringAim(CPed *pPed, CVector *pSource, CVector *pTarget,
                                                    bool bIsLookingBehind)
{
    CTaskSimpleDuck *pTask = pPed->GetPedIntelligence()->GetTaskDuck(true);
    float duckZModTo = 0.0f;

    if (ConsiderPedAsDucking(pPed))
    {
        bool bPedIsMoving = pPed->GetMoveSpeed().MagnitudeSqr() > 0.001f * 0.001f;

        duckZModTo = -0.35f;
    }

    float speed = 0.13f * CTimer::GetTimeStep();
    float delta = duckZModTo - m_duckZMod_Aim;

    if (!bIsLookingBehind)
        m_duckZMod_Aim += delta * speed;

    if (pSource)
        pSource->z += m_duckZMod_Aim;

    if (pTarget)
        pTarget->z += m_duckZMod_Aim;
}

void CCamera::VectorMoveLinear(CVector *pTo, CVector *pFrom, float time, bool bSetSmoothEnds)
{
    m_vectorMoveStartTime = CTimer::GetTimeInMilliseconds();
    m_vectorMoveEndTime = m_vectorMoveStartTime + time;
    m_vectorMoveFrom = *pFrom;
    m_vectorMoveTo = *pTo;
    m_bVectorMoveSmoothEnds = bSetSmoothEnds;
}

void CCamera::VectorTrackLinear(CVector *pTo, CVector *pFrom, float time, bool bSetSmoothEnds)
{
    m_vectorTrackStartTime = CTimer::GetTimeInMilliseconds();
    m_vectorTrackEndTime = m_vectorTrackStartTime + time;
    m_vectorTrackFrom = *pFrom;
    m_vectorTrackTo = *pTo;
    m_bVectorTrackSmoothEnds = bSetSmoothEnds;
}

void CCamera::AddShake(float durationMs, float scaleShake, float twitchFreq, float twitchScale, float dummy)
{
    AddShakeSimple(durationMs, 1, 1.0f);
}

void CCamera::AddShakeSimple(float durationMs, int32 shakeCamId, float degreeOfShake)
{
    m_DegreeHandShake = degreeOfShake;
    m_CurShakeCam = shakeCamId;
    m_shakeStartTime = CTimer::GetTimeInMilliseconds();
    m_shakeEndTime = m_shakeStartTime + durationMs;
}

void CCamera::LerpFOV(float from, float to, float time, bool bSetSmoothEnds)
{
    m_FOVLerpStartTime = CTimer::GetTimeInMilliseconds();
    m_FOVLerpEndTime = m_FOVLerpStartTime + time;
    m_FOVLerpStart = from;
    m_FOVLerpEnd = to;
    m_bFOVLerpSmoothEnds = bSetSmoothEnds;
}

void CCamera::InitialiseScriptableComponents()
{
    m_vectorTrackStartTime = -1.0f;
    m_vectorTrackEndTime = -1.0f;

    m_shakeStartTime = -1.0f;
    m_shakeEndTime = -1.0f;

    m_FOVLerpStartTime = -1.0f;
    m_FOVLerpEndTime = -1.0f;
    m_FOVLerpStart = 0.0f;
    m_FOVLerpEnd = 0.0f;

    m_bVectorTrackSmoothEnds = true;
    m_bFOVLerpSmoothEnds = true;
    m_bVectorMoveSmoothEnds = true;

    m_vectorMoveStartTime = -1.0f;
    m_vectorMoveEndTime = -1.0f;

    m_bPersistFOV = false;
    m_bPersistCamPos = false;
    m_bPersistCamLookAt = false;

    m_bVectorTrackScript = false;
    m_bVectorMoveScript = false;
    m_bFOVScript = false;
}

void CCamera::ProcessVectorTrackLinear()
{
    float curTime = CTimer::GetTimeInMilliseconds();
    if (curTime <= m_vectorTrackEndTime)
    {
        float t = (curTime - m_vectorTrackStartTime) / (m_vectorTrackEndTime - m_vectorTrackStartTime);
        ProcessVectorTrackLinear(t);
    }
    else if (m_bPersistCamLookAt)
    {
        m_bVectorTrackScript = true;
    }
}

void CCamera::ProcessVectorMoveLinear()
{
    float curTime = CTimer::GetTimeInMilliseconds();
    if (curTime <= m_vectorMoveEndTime)
    {
        float t = (curTime - m_vectorMoveStartTime) / (m_vectorMoveEndTime - m_vectorMoveStartTime);
        ProcessVectorMoveLinear(t);
    }
    else if (m_bPersistCamPos)
    {
        m_bVectorMoveScript = true;
    }
}

void CCamera::ProcessShake()
{
    float curTime = CTimer::GetTimeInMilliseconds();
    if (curTime <= m_shakeEndTime)
    {
        float t = (curTime - m_shakeStartTime) / (m_shakeEndTime - m_shakeStartTime);
        ProcessShake(t);
    }
}

void CCamera::ProcessFOVLerp()
{
    float curTime = CTimer::GetTimeInMilliseconds();
    if (curTime <= m_FOVLerpEndTime)
    {
        float t = (curTime - m_FOVLerpStartTime) / (m_FOVLerpEndTime - m_FOVLerpStartTime);
        ProcessFOVLerp(t);
    }
    else if (m_bPersistFOV)
    {
        m_bFOVScript = true;
    }
}

void CCamera::ProcessVectorTrackLinear(float t)
{
    m_bVectorTrackScript = true;

    if (m_bVectorTrackSmoothEnds)
    {
        m_VectorTrackScript.x =
            m_vectorTrackFrom.x + ((CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) *
                                      (m_vectorTrackTo.x - m_vectorTrackFrom.x);
        m_VectorTrackScript.y =
            m_vectorTrackFrom.y + ((CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) *
                                      (m_vectorTrackTo.y - m_vectorTrackFrom.y);
        m_VectorTrackScript.z =
            m_vectorTrackFrom.z + ((CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) *
                                      (m_vectorTrackTo.z - m_vectorTrackFrom.z);
    }
    else
    {
        m_VectorTrackScript.x = m_vectorTrackFrom.x + t * (m_vectorTrackTo.x - m_vectorTrackFrom.x);
        m_VectorTrackScript.y = m_vectorTrackFrom.y + t * (m_vectorTrackTo.y - m_vectorTrackFrom.y);
        m_VectorTrackScript.z = m_vectorTrackFrom.z + t * (m_vectorTrackTo.z - m_vectorTrackFrom.z);
    }
}

void CCamera::ProcessVectorMoveLinear(float t)
{
    m_bVectorMoveScript = true;

    if (m_bVectorMoveSmoothEnds)
    {
        m_VectorMoveScript.x = m_vectorMoveFrom.x + ((CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) *
                                                        (m_vectorMoveTo.x - m_vectorMoveFrom.x);
        m_VectorMoveScript.y = m_vectorMoveFrom.y + ((CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) *
                                                        (m_vectorMoveTo.y - m_vectorMoveFrom.y);
        m_VectorMoveScript.z = m_vectorMoveFrom.z + ((CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) *
                                                        (m_vectorMoveTo.z - m_vectorMoveFrom.z);
    }
    else
    {
        m_VectorMoveScript.x = m_vectorMoveFrom.x + t * (m_vectorMoveTo.x - m_vectorMoveFrom.x);
        m_VectorMoveScript.y = m_vectorMoveFrom.y + t * (m_vectorMoveTo.y - m_vectorMoveFrom.y);
        m_VectorMoveScript.z = m_vectorMoveFrom.z + t * (m_vectorMoveTo.z - m_vectorMoveFrom.z);
    }
}

// The sine-eased lerp from a to b: a macro in the original, as every operator of each use is at one column
// (16968:13, 18040:17, 18047:12, 18247:18, 18382:12, 18389:13). The name is the PC repository's placeholder, not the
// original's (unconfirmed)
// clang-format off
#define UNK_MACRO_51B850(a, b, t) ((a) + ((CMaths::Sin((270.0f - (t) * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) * ((b) - (a)))
// clang-format on

void CCamera::ProcessFOVLerp(float t)
{
    m_bFOVScript = true;

    if (m_bFOVLerpSmoothEnds)
        m_MyFOV = UNK_MACRO_51B850(m_FOVLerpStart, m_FOVLerpEnd, t);
    else
        m_MyFOV = m_FOVLerpStart + t * (m_FOVLerpEnd - m_FOVLerpStart);
}

void CCamera::ProcessShake(float time)
{
    CCam *pCam = &Cams[ActiveCam];

    // the shakers' settings, set up once
    static bool gInitShakeCams = false;
    if (!gInitShakeCams)
    {
        gInitShakeCams = true;
        gHandShaker[1].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[1].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[1].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[1].scaleReactionMin = 0.3f;
        gHandShaker[1].scaleReactionMax = 1.0f;
        gHandShaker[1].twitchFreq = 15;
        gHandShaker[1].twitchVel = 0.001f;

        gHandShaker[2].lim = CVector(0.02f, 0.02f, 0.04f);
        gHandShaker[2].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[2].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[2].scaleReactionMin = 0.3f;
        gHandShaker[2].scaleReactionMax = 1.0f;
        gHandShaker[2].twitchFreq = 20;
        gHandShaker[2].twitchVel = 0.001f;

        gHandShaker[3].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[3].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[3].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[3].scaleReactionMin = 0.3f;
        gHandShaker[3].scaleReactionMax = 1.0f;
        gHandShaker[3].twitchFreq = 10;
        gHandShaker[3].twitchVel = 0.0005f;

        gHandShaker[4].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[4].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[4].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[4].scaleReactionMin = 0.3f;
        gHandShaker[4].scaleReactionMax = 1.0f;
        gHandShaker[4].twitchFreq = 20;
        gHandShaker[4].twitchVel = 0.002f;

        gHandShaker[5].lim = CVector(0.02f, 0.02f, 0.01f);
        gHandShaker[5].motion = CVector(0.0002f, 0.0002f, 0.0001f);
        gHandShaker[5].slow = CVector(1.3f, 1.3f, 1.4f);

        gHandShaker[5].scaleReactionMin = 0.3f;
        gHandShaker[5].scaleReactionMax = 1.0f;
        gHandShaker[5].twitchFreq = 2;
        gHandShaker[5].twitchVel = 0.003f;
    }

    CHandShaker *pS = &gHandShaker[m_CurShakeCam];
    pS->Process(m_DegreeHandShake);
    float roll = pS->ang.z * m_DegreeHandShake;
    CVector temp = Multiply3x3(pCam->Front, pS->resultMat);
    pCam->Front = temp;
    pCam->Front.Normalise();

    pCam->Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    CVector TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);

    if (pCam->Front.x == 0.0f && pCam->Front.y == 0.0f)
    {
        pCam->Front.x = CAM_FRONT_MIN_XY;
        pCam->Front.y = CAM_FRONT_MIN_XY;
    }

    TempRight = CrossProduct(pCam->Front, pCam->Up);
    TempRight.Normalise();
    pCam->Up = CrossProduct(TempRight, pCam->Front);
}

void CCamera::ProcessScriptedCommands()
{
    ProcessVectorMoveLinear();
    ProcessVectorTrackLinear();
    ProcessFOVLerp();
}

float CCamera::GetRoughDistanceToGround()
{
    float heightOfGround = CalculateGroundHeight(0);
    float heightOfCam = Cams[ActiveCam].Source.z;
    return heightOfCam - heightOfGround;
}

float GetNearestDistanceOfPedSphereToCameraNearClip(CPed *pPed)
{
    float nearestDist = 999999.0f;
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(pPed->GetModelIndex());
    pModelInfo->AnimatePedColModelSkinnedWorld((RpClump *)pPed->m_pRwObject);
    CColModel *pColModel = pModelInfo->GetHitColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    CCam *pCam = &TheCamera.Cams[TheCamera.ActiveCam];

    float planeD = DotProduct(pCam->Front, pCam->Source);
    float nearClip = RwCameraGetNearClipPlane(Scene.camera);
    for (int32 i = 0; i < 12; i++)
    {
        CColSphere *pSphere = &pColData->m_pSphereArray[i];
        float pdtp = DotProduct(pSphere->m_vecCentre, pCam->Front) - planeD;
        pdtp -= pSphere->m_fRadius;
        pdtp -= nearClip;
        nearestDist = MIN(pdtp, nearestDist);
    }

    return nearestDist;
}

void CCamera::ImproveNearClip(CVehicle *pVehicle, CPed *pPed, CVector *pSource, CVector *pTarget)
{
    static float gDistToImproveNonVerticalClip = 10.0f;
    static float gNonVerticalNearClipTarget = 1.0f;

    static float gFlyingVehicleNearClip = 5.0f;
    static float gFlyingPedNearClip = 2.0f;
    static float gScaleOfDistToVehicleClip = 0.1f;
    static float gScaleOfDistToPedClip = 0.3f;
    static float gIgnoreThisCollisionDist = 0.3f;
    static float gDist2GroundHeightTrigger = 10.0f;

    // the camera is far enough from its target: no need for a close near clip
    float dist = (*pSource - *pTarget).Magnitude();
    if (dist > gDistToImproveNonVerticalClip)
    {
        float curClip = RwCameraGetNearClipPlane(Scene.camera);
        float proposedClip = gNonVerticalNearClipTarget * gCurDistForCam;
        if (proposedClip > curClip)
        {
            RwCameraSetNearClipPlane(Scene.camera, proposedClip);
        }
    }

    if (pVehicle)
    {
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
        {
            if (gCurDistForCam > gIgnoreThisCollisionDist)
            {
                float h = GetRoughDistanceToGround();
                if (h > gDist2GroundHeightTrigger)
                {
                    float curClip = RwCameraGetNearClipPlane(Scene.camera);
                    float dist = (*pSource - *pTarget).Magnitude();
                    float proposedClip = gCurDistForCam * gFlyingVehicleNearClip;
                    float distToVehicleClip = dist * gScaleOfDistToVehicleClip;
                    proposedClip = CMaths::Min(distToVehicleClip, proposedClip);
                    if (proposedClip > curClip)
                        RwCameraSetNearClipPlane(Scene.camera, proposedClip);
                }
            }
            else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
            {
                static float gCloseHeliClip = 0.1f;
                RwCameraSetNearClipPlane(Scene.camera, gCloseHeliClip);
            }
        }
    }
    else if (pPed)
    {
        if (!pPed->GetIsStanding())
        {
            bool bIsParachuting = pPed->GetPedIntelligence()->GetUsingParachute();

            CTaskSimpleSwim *pSwimTask = pPed->GetPedIntelligence()->GetTaskSwim();
            if (pSwimTask)
            {
                bool bUnderWater = pSwimTask->m_nSwimState == SWIM_UNDERWATER;
                float waterZ = 0.0f;
                bool bWater = CWaterLevel::GetWaterLevel(pSource->x, pSource->y, pSource->z, &waterZ, false, NULL);
                float waterSurfaceDelta = waterZ - pSource->z;
                static float gWaterSurfaceDeltaTolerance = 0.3f;
                static float gSwimClipCloseToWater = 0.1f;
                static float gSwimClipUnderWater = 0.1f;
                float absWaterDelta = CMaths::Abs(waterSurfaceDelta);
                bool bReallyCloseToWater = absWaterDelta < gWaterSurfaceDeltaTolerance;

                if (bWater && bReallyCloseToWater)
                {
                    RwCameraSetNearClipPlane(Scene.camera, gSwimClipCloseToWater);
                }
                else if (bUnderWater && TheCamera.m_nPedZoom == ZOOM_ONE)
                    RwCameraSetNearClipPlane(Scene.camera, gSwimClipUnderWater);
            }
            else if (bIsParachuting || pPed->GetPedIntelligence()->GetTaskJetPack())
            {
                float h = GetRoughDistanceToGround();
                if (h > gDist2GroundHeightTrigger)
                {
                    float curClip = RwCameraGetNearClipPlane(Scene.camera);
                    float dist = (*pSource - *pTarget).Magnitude();
                    float proposedClip = gCurDistForCam * gFlyingPedNearClip;
                    float distToPedClip = dist * gScaleOfDistToPedClip;
                    proposedClip = CMaths::Min(distToPedClip, proposedClip);
                    if (proposedClip > curClip)
                        RwCameraSetNearClipPlane(Scene.camera, proposedClip);
                }
            }
        }
        else
        {
            float radiusOfCameraUnderNoCollision = gLastRadiusUsedInCollisionPreventionOfCamera;
            float fov = TheCamera.Cams[TheCamera.ActiveCam].FOV * 0.5f;
            float ang = 90.0f - fov;
            float furthestClip = radiusOfCameraUnderNoCollision * CMaths::Sin(DEGTORAD(ang));

            float nearestDist = 999999.0f;
            CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(pPed->GetModelIndex());
            pModelInfo->AnimatePedColModelSkinnedWorld((RpClump *)pPed->m_pRwObject);
            CColModel *pColModel = pModelInfo->GetHitColModel();
            CCollisionData *pColData = pColModel->GetCollisionData();

            CCam *pCam = &TheCamera.Cams[ActiveCam];

            float planeD = DotProduct(pCam->Front, pCam->Source);
            for (int32 i = 0; i < 12; i++)
            {
                CColSphere *pSphere = &pColData->m_pSphereArray[i];
                float pdtp = DotProduct(pSphere->m_vecCentre, pCam->Front) - planeD;
                pdtp -= pSphere->m_fRadius;

                if (pSphere->m_data.m_nPieceType == 9)
                {
                    static float gAfroScaler = 1.0f;
                    pdtp -= pSphere->m_fRadius * gAfroScaler;
                }

                nearestDist = MIN(pdtp, nearestDist);
            }

            static float nearestMinClipDist = 0.02f;
            if (nearestDist <= furthestClip)
            {
                furthestClip = nearestDist;
                if (furthestClip < nearestMinClipDist)
                    furthestClip = nearestMinClipDist;
            }

            static float neverMoreThanThisClip = 0.3f;
            furthestClip = MIN(furthestClip, neverMoreThanThisClip);

            // round to a hundredth
            furthestClip *= 100.0f;
            int32 nd = furthestClip;
            furthestClip = nd / 100.0f;

            RwCameraSetNearClipPlane(Scene.camera, furthestClip);
        }
    }

    {
        float nearestDist = 999999.0f;
        CCollision::CheckPeds(pSource, &Cams[ActiveCam].Front, &nearestDist);
    }
}

CVector DWCineyCamLastPos;

CVector DWCineyCamLastUp;

CVector DWCineyCamLastRight;

CVector DWCineyCamLastFwd;

float DWCineyCamLastFov;

float DWCineyCamLastNearClip;

int32 gLastFrameProcessedDWCineyCam = -1;

int32 gDWCineyCamStartTime = -1;

int32 gDWCineyCamEndTime = -1;

int32 gDWCamMaxDurationMs[9] = {20000, 10000, 5000, 10000, 1, 1, 12000, 7000, 5000};

float gMovieCamMinDist[9] = {3.0f, 3.0f, 1.0f, 3.0f, 5.0f, 3.0f, 3.0f, 3.0f, 3.0f};

float gMovieCamMaxDist[9] = {185.0f, 100.0f, 100.0f, 100.0f, 30.0f, 30.0f, 100.0f, 100.0f, 100.0f};

bool gbExitCam[9];

void CCam::GetCoreDataForDWCineyCamMode(CEntity **pEntity, CVehicle **pVehicle, CVector *dst, CVector *src,
                                        CVector *targetUp, CVector *targetRight, CVector *targetForward,
                                        CVector *targetMotion, float *targetVel, CVector *targetAngMotion,
                                        float *targetAngVel, CColSphere *sph)
{
    *pEntity = CamTargetEntity;
    *pVehicle = (CVehicle *)*pEntity;
    *dst = (*pVehicle)->GetPosition();
    *src = DWCineyCamLastPos;

    *targetUp = (*pVehicle)->GetUp();
    *targetRight = (*pVehicle)->GetRight();
    *targetForward = (*pVehicle)->GetForward();

    *targetMotion = (*pVehicle)->m_vecMoveSpeed;
    *targetVel = targetMotion->Magnitude();

    *targetAngMotion = (*pVehicle)->m_vecTurnSpeed;
    *targetAngVel = targetAngMotion->Magnitude();

    sph->Set((*pVehicle)->GetBoundRadius(), (*pVehicle)->GetBoundCentre(), 0, 0, 255);
}

void CCam::CacheLastSettingsDWCineyCam()
{
    DWCineyCamLastUp = Up;
    CVector TempRight = CrossProduct(Front, Up);
    DWCineyCamLastRight = TempRight;
    DWCineyCamLastFwd = Front;
    DWCineyCamLastFov = FOV;
    DWCineyCamLastNearClip = RwCameraGetNearClipPlane(Scene.camera);
    DWCineyCamLastPos = Source;
}

void CHandShaker::SetDefaults()
{
    lim = CVector(0.02f, 0.02f, 0.01f);
    motion = CVector(0.0002f, 0.0002f, 0.0001f);
    slow = CVector(1.3f, 1.3f, 1.4f);

    scaleReactionMin = 0.3f;
    scaleReactionMax = 1.0f;
    twitchFreq = 20;
    twitchVel = 0.001f;

    Reset();
}

void CHandShaker::Reset()
{
    ang = CVector(0.0f, 0.0f, 0.0f);
    vel = CVector(CGeneral::GetRandomNumberInRange(0.0f, motion.x), CGeneral::GetRandomNumberInRange(0.0f, motion.y),
                  CGeneral::GetRandomNumberInRange(0.0f, motion.z));
}

void CHandShaker::Process(float degree)
{
    CVector scaleReaction;
    scaleReaction.x = scaleReactionMin + CMaths::Abs(ang.x / lim.x) * (scaleReactionMax - scaleReactionMin);
    scaleReaction.y = scaleReactionMin + (scaleReactionMax - scaleReactionMin) * CMaths::Abs(ang.y / lim.y);
    scaleReaction.z = scaleReactionMin + (scaleReactionMax - scaleReactionMin) * CMaths::Abs(ang.z / lim.z);

    if ((ang.x > 0.0f && vel.x > 0.0f) || (ang.x < 0.0f && vel.x < 0.0f))
        scaleReaction.x *= slow.x;
    if ((ang.y > 0.0f && vel.y > 0.0f) || (ang.y < 0.0f && vel.y < 0.0f))
        scaleReaction.y *= slow.y;
    if ((ang.z > 0.0f && vel.z > 0.0f) || (ang.z < 0.0f && vel.z < 0.0f))
        scaleReaction.z *= slow.z;

    CVector rDelta;
    rDelta.x = scaleReaction.x * CGeneral::GetRandomNumberInRange(0.0f, motion.x);
    rDelta.y = scaleReaction.y * CGeneral::GetRandomNumberInRange(0.0f, motion.y);
    rDelta.z = scaleReaction.z * CGeneral::GetRandomNumberInRange(0.0f, motion.z);

    if (ang.x > 0.0f)
        rDelta.x = -rDelta.x;
    if (ang.y > 0.0f)
        rDelta.y = -rDelta.y;
    if (ang.z > 0.0f)
        rDelta.z = -rDelta.z;

    vel += rDelta;

    float timeExpiredScale = CTimer::GetTimeElapsedInMillisecondsNonClipped() / 33.333333f;
    int32 twitch = CGeneral::GetRandomNumberInRange(1, (int32)(timeExpiredScale * twitchFreq));

    if (twitch == 2)
    {
        vel += CVector(CGeneral::GetRandomNumberInRange(-twitchVel, twitchVel),
                       CGeneral::GetRandomNumberInRange(-twitchVel, twitchVel),
                       CGeneral::GetRandomNumberInRange(-twitchVel, twitchVel));
    }

    ang += vel * timeExpiredScale;

    if (ang.x > lim.x)
        ang.x = lim.x;
    else if (ang.x < -lim.x)
        ang.x = -lim.x;
    if (ang.y > lim.y)
        ang.y = lim.y;
    else if (ang.y < -lim.y)
        ang.y = -lim.y;
    if (ang.z > lim.z)
        ang.z = lim.z;
    else if (ang.z < -lim.z)
        ang.z = -lim.z;

    resultMat.SetRotate(ang.x * degree, ang.y * degree, ang.z * degree);
}

void CCam::Finalise_DW_CineyCams(CVector *pSrc, CVector *pDst, float roll, float fov, float nearClip, float degreeShake)
{
    Front = *pDst - *pSrc;
    Front.Normalise();

    Source = *pSrc;

    Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    CVector TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    if (Front.x == 0.0f && Front.y == 0.0f)
    {
        Front.x = Front.y = CAM_FRONT_MIN_XY;
    }

    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    FOV = fov;

    RwCameraSetNearClipPlane(Scene.camera, 0.4f);

    CacheLastSettingsDWCineyCam();

    gLastFrameProcessedDWCineyCam = CTimer::m_FrameCounter;

    CHandShaker *pS = &gHandShaker[0];
    pS->Process(degreeShake);
    roll = pS->ang.z * degreeShake;
    CVector temp = Multiply3x3(Front, pS->resultMat);
    Front = temp;

    Front.Normalise();

    Source = *pSrc;

    Up = CVector(CMaths::Sin(roll), 0.0f, CMaths::Cos(roll));
    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);

    if (Front.x == 0.0f && Front.y == 0.0f)
    {
        Front.x = Front.y = CAM_FRONT_MIN_XY;
    }

    TempRight = CrossProduct(Front, Up);
    TempRight.Normalise();
    Up = CrossProduct(TempRight, Front);
}

class CHeliCamSettings
{
public:
    CVector heliMoveTo;
    CVector heliMoveFrom;
    float heliSpeed;
    float behindStart;
    float heliHeight;
    float heliOutSideOfVehicle;
    float zoomInTime;
    float zoomFOVStart;
    float zoomFOVEnd;
    float heliSpeedLookInFrontMul;
    float heliRollScale;
    float heliClip;
    bool gbLockDest;
    int32 gLockDestTimeOut;
    int32 gLockDestHeliTimeoutDefault;
    CVector gLockedDest;
    int32 numAttemptsToFindAValidOne;
    bool gbHeliCollided;
    int32 gDefaultFramesOutOfSightBeforeWeLoseTheCar;
    int32 gFramesBeenOutOfSight;
    float gHeliDistFOVZoomMore;
    float gHeliDistFOVZoomMoreMax;
    float gLessFOV;
    float gLenToCarToPushCameraOut;
    float gRadiusOfSphereAroundHeli;
    float gZoomOutFOV;
    bool gbWeLostTheCar;
    bool gbNoZoom;
    float gFOVZoomBackOutFrom;
    bool gZoomBackOut;
    int32 gZoomBackOutTimeStart;
    int32 gZoomBackOutTimeEnd;
    float timeToZoomOut;
    int32 gZoomBackOutSpeed;
    CHeliCamSettings() { SetDefault(); }
    ~CHeliCamSettings() {}
    void SetDefault();
    void Reset();
    void RandomiseABit();
};

void CHeliCamSettings::RandomiseABit()
{
    heliSpeed *= CGeneral::GetRandomNumberInRange(0.1f, 1.5f);
    behindStart *= CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
    heliHeight *= CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
    heliOutSideOfVehicle *= CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
    zoomInTime *= CGeneral::GetRandomNumberInRange(0.5f, 2.0f);
}

void CHeliCamSettings::Reset()
{
    gbLockDest = false;

    gbHeliCollided = false;
    gbWeLostTheCar = false;
    gbNoZoom = false;
    gZoomOutFOV = zoomFOVStart - zoomFOVEnd;
    gFramesBeenOutOfSight = gDefaultFramesOutOfSightBeforeWeLoseTheCar;
    gLockDestTimeOut = gLockDestHeliTimeoutDefault;
    gZoomBackOut = false;
}

void CHeliCamSettings::SetDefault()
{
    heliSpeed = 50.0f;
    behindStart = 30.0f;
    heliHeight = 55.0f;
    heliOutSideOfVehicle = 50.0f;
    zoomInTime = 0.05f;
    zoomFOVStart = CAM_DEFAULT_FOV;
    zoomFOVEnd = 22.0f;
    heliSpeedLookInFrontMul = 1.0f;
    heliRollScale = 0.0f;
    heliClip = 10.0f;
    gLockDestHeliTimeoutDefault = 30;
    numAttemptsToFindAValidOne = 8;
    gDefaultFramesOutOfSightBeforeWeLoseTheCar = 60;
    gHeliDistFOVZoomMore = 100.0f;
    gHeliDistFOVZoomMoreMax = 110.0f;
    gLessFOV = 10.0f;
    gLenToCarToPushCameraOut = 5.0f;
    gRadiusOfSphereAroundHeli = 12.0f;
    timeToZoomOut = 0.75f;
    gZoomBackOutSpeed = 4000;

    Reset();
}

CHeliCamSettings gHCM[1];

// ?? __cxx_global_array_dtor.24
// compiler-generated: the destructor of gHCM[1] (CHeliCamSettings has an empty inline destructor)

#ifndef CLAMP
#define CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#endif

// The plain lerp from a to b: a macro in the original (17760:17 and 17762:6 hold every load and operator of the
// three components). The name is the PC repository's placeholder, not the original's (unconfirmed)
#define UNK_MACRO_51A740(a, b, t) ((a) + ((b) - (a)) * (t))

bool CCam::Process_DW_HeliChaseCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    int32 selectSettings = CGeneral::GetRandomNumberInRange(0, 0);

    CHeliCamSettings *pS = &gHCM[selectSettings];

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    int32 camId = MODE_DW_HELI_CHASE - MODE_DW_HELI_CHASE;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();

    if (gDWLastModeForCineyCam != MODE_DW_HELI_CHASE || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        bool bIsValid = false;

        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_HELI_CHASE;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        pS->SetDefault();
        pS->Reset();  // again: SetDefault() already ends with it
        pS->RandomiseABit();

        gHandShaker[0].Reset();

        for (int32 i = 0; i < pS->numAttemptsToFindAValidOne; i++)
        {
            CVector fwd = targetForward;

            pS->heliMoveFrom = dst - fwd * pS->behindStart;
            pS->heliMoveTo = dst + fwd * pS->heliSpeed;
            pS->heliMoveFrom.z += pS->heliHeight;
            pS->heliMoveTo.z += pS->heliHeight;

            bool bSign1 = CGeneral::GetRandomTrueFalse();
            bool bSign2 = CGeneral::GetRandomTrueFalse();
            float mul1 = 1.0f;
            float mul2 = 1.0f;

            if (bSign1)
                mul1 = -1.0f;
            if (bSign2)
                mul2 = -1.0f;

            CVector sideVec = targetRight;
            sideVec.z = 0.0f;

            pS->heliMoveFrom += sideVec * pS->heliOutSideOfVehicle * mul1;
            pS->heliMoveTo += sideVec * pS->heliOutSideOfVehicle * mul2;

            if (!CWorld::TestSphereAgainstWorld(pS->heliMoveFrom, pS->gRadiusOfSphereAroundHeli, NULL, true, true,
                                                false, false, false, false))
            {
                CColPoint colPoint;
                CEntity *pHitEntity;

                CWorld::pIgnoreEntity = pEntity;
                bool bLineOfSightToVehicleIsClear = CWorld::ProcessLineOfSight(
                    dst, pS->heliMoveFrom, colPoint, pHitEntity, true, true, false, false, false, false, false, false);
                CWorld::pIgnoreEntity = NULL;

                if (!bLineOfSightToVehicleIsClear)
                {
                    bIsValid = true;
                    break;
                }
            }
        }

        if (!bIsValid)
        {
            pS->Reset();
            gbExitCam[camId] = true;
            return false;
        }

        pS->gbNoZoom = CGeneral::GetRandomTrueFalse();
        pS->gZoomBackOut = CGeneral::GetRandomTrueFalse();
    }

    if (gbExitCam[camId])
        return false;

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    src = CVector(UNK_MACRO_51A740(pS->heliMoveFrom.x, pS->heliMoveTo.x, t),
                  UNK_MACRO_51A740(pS->heliMoveFrom.y, pS->heliMoveTo.y, t),
                  UNK_MACRO_51A740(pS->heliMoveFrom.z, pS->heliMoveTo.z, t));

    dst += targetForward + targetForward * targetVel * pS->heliSpeedLookInFrontMul;

    CVector toCar = dst - src;
    float lenToCar = toCar.Magnitude2D();
    toCar /= lenToCar;

    if (lenToCar < pS->gLenToCarToPushCameraOut)
    {
        src.x = dst.x - toCar.x * pS->gLenToCarToPushCameraOut;
        src.y = dst.y - toCar.y * pS->gLenToCarToPushCameraOut;
    }

    float newFOV = pS->zoomFOVEnd;
    if (t < pS->zoomInTime && !pS->gbNoZoom)
    {
        newFOV = pS->zoomFOVStart +
                 ((CMaths::Sin((270.0f - t * (1.0f / pS->zoomInTime) * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) *
                     (newFOV - pS->zoomFOVStart);
    }

    float lessFOV = 0.0f;

    float dist = (src - dst).Magnitude();
    if (dist > pS->gHeliDistFOVZoomMore)
    {
        float t = CLAMP((dist - pS->gHeliDistFOVZoomMore) / (pS->gHeliDistFOVZoomMoreMax - pS->gHeliDistFOVZoomMore),
                        0.0f, 1.0f);
        lessFOV += ((CMaths::Sin((270.0f - t * 180.0f) * PI / 180.0f) + 1.0f) * 0.5f) * pS->gLessFOV;
    }

    newFOV -= lessFOV;

    float roll = t * pS->heliRollScale;

    static float buildingCheckRadius = 15.0f;
    if (pS->gbHeliCollided ||
        CWorld::TestSphereAgainstWorld(src, buildingCheckRadius, NULL, true, true, false, false, false, false))
    {
        static CVector SlowPos;
        static float slowDownDegree = 0.5f;
        static int32 gTimeSlowTime = 100;

        if (!pS->gbHeliCollided)
        {
            pS->gbHeliCollided = true;

            SlowPos = src;
            gTimeSlowTime = 100;
        }

        if (gTimeSlowTime-- < 0)
        {
            src = DWCineyCamLastPos;
            gbExitCam[camId] = true;
            return false;
        }

        {
            CVector d = src - SlowPos;
            src = SlowPos + d * slowDownDegree;
        }
    }

    if (!pS->gbLockDest)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bool bLineOfSightToVehicleIsClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true,
                                                                       false, false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsClear)
        {
            pS->gbWeLostTheCar = true;

            if (!pS->gZoomBackOut && pS->gFramesBeenOutOfSight < pS->gDefaultFramesOutOfSightBeforeWeLoseTheCar / 4)
            {
                pS->gFOVZoomBackOutFrom = newFOV;
                pS->gZoomBackOut = true;
                pS->gZoomBackOutTimeStart = curTime;
                pS->gZoomBackOutTimeEnd = curTime + pS->gZoomBackOutSpeed;
            }

            if (pS->gFramesBeenOutOfSight-- == 0)
            {
                pS->gLockedDest = dst;
                pS->gbLockDest = true;
            }
        }
        else
        {
            pS->gFramesBeenOutOfSight = pS->gFramesBeenOutOfSight < pS->gDefaultFramesOutOfSightBeforeWeLoseTheCar
                                            ? pS->gFramesBeenOutOfSight + 1
                                            : pS->gDefaultFramesOutOfSightBeforeWeLoseTheCar;
        }
    }
    else
    {
        dst = pS->gLockedDest;
        if (pS->gLockDestTimeOut-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }

    if (!pS->gZoomBackOut && t >= pS->timeToZoomOut)
    {
        pS->gFOVZoomBackOutFrom = newFOV;
        pS->gZoomBackOut = true;
        pS->gZoomBackOutTimeStart = curTime;
        pS->gZoomBackOutTimeEnd = curTime + pS->gZoomBackOutSpeed;
    }

    if (pS->gZoomBackOut)
    {
        float zt = CLAMP(((float)curTime - (float)pS->gZoomBackOutTimeStart) /
                             ((float)pS->gZoomBackOutTimeEnd - (float)pS->gZoomBackOutTimeStart),
                         0.0f, 1.0f) *
                   180.0f;
        newFOV = pS->gFOVZoomBackOutFrom + ((CMaths::Sin((270.0f - zt) * PI / 180.0f) + 1.0f) * 0.5f) *
                                               (pS->zoomFOVStart - pS->gFOVZoomBackOutFrom);
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    float nearClip;

    Finalise_DW_CineyCams(&src, &dst, roll, newFOV, nearClip, 1.0f);
    return true;
}

bool CCam::Process_DW_CamManCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();

    int32 camId = MODE_DW_CAM_MAN - MODE_DW_HELI_CHASE;
    static CVector persistantLampPostPos;
    static int32 gTimeOutDefault = 100;
    static int32 timeout = gTimeOutDefault;

    if (gDWLastModeForCineyCam != MODE_DW_CAM_MAN || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_CAM_MAN;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        timeout = gTimeOutDefault;

        gHandShaker[0].Reset();

        static float distToScanForLampPosts = 50.0f;
        static float distToAcceptLampPosts = 5.0f;

        {
            CEntity *ppResults[16];
            CEntity *pFoundEntity = NULL;
            int16 nNum, i;
            float BestDist = 10000.0f, Dist;
            CVector vecTestLosTarget, vecTestLosStart;

            CVector scanPos = dst + targetForward * distToScanForLampPosts;

            CWorld::FindObjectsInRange(scanPos, distToScanForLampPosts, true, &nNum, 15, ppResults, false, false, false,
                                       true, true);

            for (i = 0; i < nNum; i++)
            {
                if (ppResults[i]->GetIsStatic() && ppResults[i]->GetMatrix().GetUp().z > CAM_LAMPPOST_MIN_UP_Z &&
                    bIsLampPost(ppResults[i]->GetModelIndex()))
                {
                    Dist = (ppResults[i]->GetPosition() - dst).Magnitude2D();

                    if (Dist < BestDist && Dist > distToAcceptLampPosts)
                    {
                        vecTestLosStart = ppResults[i]->GetColModel().GetBoundBoxMax();
                        vecTestLosStart = ppResults[i]->GetMatrix() * vecTestLosStart;

                        vecTestLosStart.z -= ppResults[i]->GetColModel().GetBoundBoxMax().z;
                        vecTestLosStart.z += ppResults[i]->GetColModel().GetBoundBoxMin().z * 0.5f;

                        vecTestLosTarget = vecTestLosStart - dst;
                        vecTestLosTarget.Normalise();
                        vecTestLosTarget += dst;

                        static float heightToleranceToAcceptLampPosts = 1.0f;  // unused; value unknown

                        if (CWorld::GetIsLineOfSightClear(vecTestLosStart, vecTestLosTarget, true, false, false, false,
                                                          false, true, true))
                        {
                            BestDist = Dist;
                            pFoundEntity = ppResults[i];
                            src = vecTestLosStart;
                            persistantLampPostPos = vecTestLosStart;
                        }
                    }
                }
            }

            if (!pFoundEntity)
            {
                gbExitCam[camId] = true;
                return false;
            }
        }
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    if (!gbExitCam[camId])
    {
        static float gRadiusAroundLampost = 1.0f;
        src = persistantLampPostPos;
        CVector toCar = dst - src;
        toCar.Normalise();
        src += toCar * gRadiusAroundLampost;
    }

    CVector distVec = dst - src;
    float len = distVec.Magnitude();
    static float lenDiv = 30.0f;
    static float nearFOV = CAM_DEFAULT_FOV;
    static float farFOV = 15.0f;

    float nt = CLAMP(len / lenDiv, 0.0f, 1.0f);
    float newFOV = UNK_MACRO_51B850(nearFOV, farFOV, nt);

    static float timeToZoomInAtStart = 0.1f;
    if (t < timeToZoomInAtStart)
    {
        static float startFOV = CAM_DEFAULT_FOV;
        float tToZoom = CLAMP(t / timeToZoomInAtStart, 0.0f, 1.0f);
        newFOV = UNK_MACRO_51B850(startFOV, newFOV, tToZoom);
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                   false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    if (bLineOfSightToVehicleIsClear)
    {
        if (timeout-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeout++ > gTimeOutDefault)
            timeout = gTimeOutDefault;
    }

    float tmLen = targetMotion.Magnitude();
    static float tmMul = 8.0f;
    static float minTmLen = 0.2f;
    float degree = MIN(CMaths::Max(tmLen * tmMul, minTmLen), 1.0f);

    float nearClip;

    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, nearClip, degree);

    return true;
}

bool CCam::Process_DW_BirdyCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();

    int32 camId = MODE_DW_BIRDY - MODE_DW_HELI_CHASE;
    static CVector persistantLampPostPosBirdy[2];
    static int32 gTimeOutDefault = 30;
    static int32 timeout = gTimeOutDefault;

    if (gDWLastModeForCineyCam != MODE_DW_BIRDY || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_BIRDY;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        timeout = gTimeOutDefault;

        gHandShaker[0].Reset();

        {
            static float distToScanForLampPostsBirdy1 = 50.0f;
            static float distToScanForLampPostsBirdy2 = 50.0f;
            static float distToAcceptLampPostsBirdy = 0.9f;

            CEntity *ppResults1[128];
            CEntity *ppResults2[128];
            CEntity *ppResultsLamp1[128];
            CEntity *ppResultsLamp2[128];
            CEntity *pFoundEntity[2];
            int16 nNum1, nNum2;
            int16 nNumLamp1 = 0, nNumLamp2 = 0;

            CVector vecTestLosTarget;
            CVector vecTestLosStart1, vecTestLosStart2;
            static float range1 = 50.0f;
            static float range2 = 50.0f;

            CVector scanPos1 = dst + targetForward * distToScanForLampPostsBirdy1 * 2.0f;
            CWorld::FindObjectsInRange(scanPos1, range1, true, &nNum1, 127, ppResults1, false, false, false, true,
                                       true);

            CVector scanPos2 = dst - targetForward * distToScanForLampPostsBirdy2;
            CWorld::FindObjectsInRange(scanPos2, range2, true, &nNum2, 127, ppResults2, false, false, false, true,
                                       true);

            for (int32 i = 0; i < nNum1; i++)
            {
                if (ppResults1[i]->GetIsStatic() && ppResults1[i]->GetMatrix().GetUp().z > distToAcceptLampPostsBirdy &&
                    bIsLampPost(ppResults1[i]->GetModelIndex()))
                    ppResultsLamp1[nNumLamp1++] = ppResults1[i];
            }

            for (int32 i = 0; i < nNum2; i++)
            {
                if (ppResults2[i]->GetIsStatic() && ppResults2[i]->GetMatrix().GetUp().z > distToAcceptLampPostsBirdy &&
                    bIsLampPost(ppResults2[i]->GetModelIndex()))
                    ppResultsLamp2[nNumLamp2++] = ppResults2[i];
            }

            bool bOK = false;

            for (int32 i = 0; i < nNumLamp1; i++)
            {
                if (bOK)
                    break;

                if (ppResultsLamp1[i]->GetIsStatic() &&
                    ppResultsLamp1[i]->GetMatrix().GetUp().z > distToAcceptLampPostsBirdy &&
                    bIsLampPost(ppResultsLamp1[i]->GetModelIndex()))
                {
                    vecTestLosStart1 = ppResultsLamp1[i]->GetColModel().GetBoundBoxMax();
                    vecTestLosStart1 = ppResultsLamp1[i]->GetMatrix() * vecTestLosStart1;

                    float heightScope = ppResultsLamp1[i]->GetColModel().GetBoundBoxMax().z -
                                        ppResultsLamp1[i]->GetColModel().GetBoundBoxMin().z * 0.5f;
                    vecTestLosStart1.z -= CGeneral::GetRandomNumberInRange(1.0f, heightScope);

                    vecTestLosTarget = vecTestLosStart1 - dst;
                    vecTestLosTarget.Normalise();
                    vecTestLosTarget += dst;

                    static float heightToleranceToAcceptLampPosts = 0.0f;  // NOTE: unused, value unknown

                    for (int32 j = i; j < nNumLamp2; j++)
                    {
                        if (ppResultsLamp2[j]->GetIsStatic() &&
                            ppResultsLamp2[j]->GetMatrix().GetUp().z > distToAcceptLampPostsBirdy &&
                            bIsLampPost(ppResultsLamp2[j]->GetModelIndex()))
                        {
                            vecTestLosStart2 = ppResultsLamp2[j]->GetColModel().GetBoundBoxMax();
                            vecTestLosStart2 = ppResultsLamp2[j]->GetMatrix() * vecTestLosStart2;

                            float heightScope = ppResultsLamp2[j]->GetColModel().GetBoundBoxMax().z -
                                                ppResultsLamp2[j]->GetColModel().GetBoundBoxMin().z * 0.5f;
                            vecTestLosStart2.z -= CGeneral::GetRandomNumberInRange(1.0f, heightScope);

                            if (CWorld::GetIsLineOfSightClear(vecTestLosStart1, vecTestLosStart2, true, false, false,
                                                              false, false, true, true))
                            {
                                if (CWorld::GetIsLineOfSightClear(vecTestLosStart2, vecTestLosTarget, true, false,
                                                                  false, false, false, true, true))
                                {
                                    src = vecTestLosStart1;
                                    persistantLampPostPosBirdy[0] = vecTestLosStart1;
                                    persistantLampPostPosBirdy[1] = vecTestLosStart2;
                                    bOK = true;
                                    break;
                                }
                            }
                        }
                    }
                }
            }

            if (!bOK)
            {
                gbExitCam[camId] = true;
                return false;
            }
        }
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    static float toOtherScale = 2.0f;
    CVector goingFrom = persistantLampPostPosBirdy[1];
    CVector goingTo = persistantLampPostPosBirdy[0];
    CVector toOther = goingFrom - goingTo;
    toOther.Normalise();

    goingFrom -= toOther * 1.0f;
    goingTo += toOther * toOtherScale;

    if (!gbExitCam[camId])
    {
        // y and z on the second line: their paired (vectorised) operations are at 18248:7, y's first column
        // clang-format off
        src = CVector(UNK_MACRO_51B850(goingFrom.x, goingTo.x, t),
                      UNK_MACRO_51B850(goingFrom.y, goingTo.y, t), UNK_MACRO_51B850(goingFrom.z, goingTo.z, t));
        // clang-format on
    }

    float newFOV = CAM_DEFAULT_FOV;

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                   false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    if (bLineOfSightToVehicleIsClear)
    {
        if (timeout-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeout++ > gTimeOutDefault)
            timeout = gTimeOutDefault;
    }

    // the original's DWARF has no nearClip local here: a constant, which the slot loses as Finalise_DW_CineyCams
    // ignores nearClip (dead argument elimination passes undef). 0.3f is PC's value (Android's binary can't show it).
    // Without the local, the lamp-post loop's phis come out in the original's order
    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 0.3f, 0.0f);
    return true;
}

bool CCam::Process_DW_PlaneSpotterCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANE_SPOTTER - MODE_DW_HELI_CHASE;

    static int32 numAttemptsForPlaneSpotter = 8;
    static CVector planeSpotterLocation;
    static float gMaxHeightDiffForPlaneSpotter = 0.0f;  // NOTE: unused, value unknown
    static float planeSpotterTrans = 0.0f;  // NOTE: unused, value unknown
    static bool gbFOVZoomPlaneSpotter;

    if (gDWLastModeForCineyCam != MODE_DW_PLANE_SPOTTER || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANE_SPOTTER;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsClear = false;
        for (int32 i = 0; i < numAttemptsForPlaneSpotter; i++)
        {
            src = dst;
            src.z -= PLANESPOTTER_PROBE_DEPTH;
            src.x += CGeneral::GetRandomNumberInRange(PLANESPOTTER_PROBE_OFFSET_MIN, PLANESPOTTER_PROBE_OFFSET_MAX);
            src.y += CGeneral::GetRandomNumberInRange(PLANESPOTTER_PROBE_OFFSET_MIN, PLANESPOTTER_PROBE_OFFSET_MAX);

            CColPoint colPoint;
            CEntity *pHitEntity;

            CWorld::pIgnoreEntity = pEntity;
            bLineOfSightToVehicleIsClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                      false, false, false, false, false);
            CWorld::pIgnoreEntity = NULL;

            if (bLineOfSightToVehicleIsClear)
            {
                planeSpotterLocation = colPoint.GetPosition();
                planeSpotterLocation.z += PLANESPOTTER_HEIGHT;
                break;
            }
        }

        if (!bLineOfSightToVehicleIsClear)
        {
            gbExitCam[camId] = true;
            return false;
        }

        gbFOVZoomPlaneSpotter = CGeneral::GetRandomTrueFalse();
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    src = planeSpotterLocation;

    float newFOV = CAM_DEFAULT_FOV;

    CVector d = src - dst;
    if (d.Magnitude2D() < PLANESPOTTER_MIN_DIST)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gbFOVZoomPlaneSpotter)
    {
        CVector distVec = dst - src;
        float len = distVec.Magnitude();
        static float lenDivPlane = 100.0f;
        static float nearFOVPlane = CAM_DEFAULT_FOV;
        static float farFOVPlane = 12.0f;

        float nt = CLAMP(len / lenDivPlane, 0.0f, 1.0f);
        newFOV = UNK_MACRO_51B850(nearFOVPlane, farFOVPlane, nt);

        static float timeToZoomInAtStart = 0.1f;
        if (t < timeToZoomInAtStart)
        {
            static float startFOV = nearFOVPlane;
            float tToZoom = CLAMP(t / timeToZoomInAtStart, 0.0f, 1.0f);
            newFOV = UNK_MACRO_51B850(startFOV, newFOV, tToZoom);
        }
    }

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                   false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static int32 gTimeOutDefaultPlaneSpotter = 100;
    static int32 timeoutPlaneSpotter = gTimeOutDefaultPlaneSpotter;

    if (bLineOfSightToVehicleIsClear)
    {
        if (timeoutPlaneSpotter-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneSpotter++ > gTimeOutDefaultPlaneSpotter)
            timeoutPlaneSpotter = gTimeOutDefaultPlaneSpotter;
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    float nearClip;
    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, nearClip, 1.0f);
    return true;
}

bool CCam::Process_DW_DogFightCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;
    return false;
}

bool CCam::Process_DW_FishCam(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;
    return false;
}

float WaveFunc(float val, float min, float max, float freq)
{
    float dx = max - min;
    float x = val - min;
    float t = x / dx;
    float tBig = t * freq * 360.0f;
    float y = CMaths::Sin(DEGTORAD(tBig));
    return y;
}

bool CCam::Process_DW_PlaneCam1(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANECAM1 - MODE_DW_HELI_CHASE;

    static float dirMove;
    static float randSign = 1.0f;
    float distanceToGround = dst.z;
    static float gDistanceToGroundToDoThisCam = 80.0f;

    if (distanceToGround < gDistanceToGroundToDoThisCam)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gDWLastModeForCineyCam != MODE_DW_PLANECAM1 || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANECAM1;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsNotClear = false;

        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsNotClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                     false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsNotClear)
        {
            gbExitCam[camId] = true;
            return false;
        }

        dirMove = 1.0f;
        if (CGeneral::GetRandomTrueFalse())
            dirMove = -dirMove;

        if (CGeneral::GetRandomTrueFalse())
            randSign = -1.0f;
    }
    else
    {
        float theCameraRoughDistToGround = TheCamera.GetRoughDistanceToGround();
        if (theCameraRoughDistToGround < DW_PLANECAM1_MIN_DIST_TO_GROUND)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    static float planeCamDistForward = 10.0f;
    static float planeCamDistSide = 30.0f;
    static float planeCamDistUp = 15.0f;
    static float planeAirWaveFloating = 0.5f;
    static int planeAirWaveFloatingNumWaves = 4;
    static float planePitchYFactor = -150.0f;
    CVector fwd = targetForward;
    CVector right = targetRight;

    fwd.Normalise();
    right.Normalise();

    right *= randSign;

    src = dst + fwd * planeCamDistForward;
    src += right * planeCamDistSide;
    src += targetUp * planeCamDistUp;
    src += targetUp * planePitchYFactor * (t - 0.5f) * dirMove;

    float waveHeight = WaveFunc(curTime, gDWCineyCamStartTime, gDWCineyCamEndTime, planeAirWaveFloatingNumWaves);
    src += targetUp * planeAirWaveFloating * waveHeight;

    float newFOV = CAM_DEFAULT_FOV;

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                   false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static int32 gTimeOutDefaultPlaneCam1 = 100;
    static int32 timeoutPlaneCam1 = gTimeOutDefaultPlaneCam1;

    if (bLineOfSightToVehicleIsClear)
    {
        if (timeoutPlaneCam1-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneCam1++ > gTimeOutDefaultPlaneCam1)
            timeoutPlaneCam1 = gTimeOutDefaultPlaneCam1;
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    float nearClip;  // uninitialised: the original passes nothing in the nearClip slot
    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, nearClip, 1.0f);
    return true;
}

// 18674's vmul by -2, vmov and vadd of 1 are all at one column (:10, after `fwd *= `): a macro in the original. The
// name is the PC repository's placeholder, not the original's (unconfirmed)
#define UNK_MACRO_51CC30(t) (1.0f - 2.0f * (t))

bool CCam::Process_DW_PlaneCam2(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANECAM2 - MODE_DW_HELI_CHASE;

    static float dirMove2, dirMove3;
    static float randSign2 = 1.0f;
    float distanceToGround = dst.z;
    static float gDistanceToGroundToDoThisCam = 80.0f;

    if (distanceToGround < gDistanceToGroundToDoThisCam)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gDWLastModeForCineyCam != MODE_DW_PLANECAM2 || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANECAM2;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsNotClear = false;

        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsNotClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                     false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsNotClear)
        {
            gbExitCam[camId] = true;
            return false;
        }

        dirMove2 = 1.0f;
        if (CGeneral::GetRandomTrueFalse())
            dirMove2 = -dirMove2;

        dirMove3 = 1.0f;
        if (CGeneral::GetRandomTrueFalse())
            dirMove3 = -dirMove3;

        if (CGeneral::GetRandomTrueFalse())
            randSign2 = -1.0f;
    }

    float t = (float)(curTime - gDWCineyCamStartTime) / (float)(gDWCineyCamEndTime - gDWCineyCamStartTime);

    static float planeCamDistForward2 = 30.0f;
    static float planeCamDistSide2 = 30.0f;
    static float planeCamDistUp2 = 5.0f;
    static float planeAirWaveFloating2 = 0.5f;
    static int planeAirWaveFloatingNumWaves2 = 4;
    CVector fwd = targetForward;
    CVector right = targetRight;

    fwd.Normalise();
    right.Normalise();

    right *= 1.0f - t;
    fwd *= UNK_MACRO_51CC30(t);
    fwd *= dirMove3;

    right *= randSign2;

    src = dst + fwd * planeCamDistForward2;
    src += right * planeCamDistSide2;
    src += targetUp * planeCamDistUp2;

    float waveHeight = WaveFunc(curTime, gDWCineyCamStartTime, gDWCineyCamEndTime, planeAirWaveFloatingNumWaves2);
    src += targetUp * planeAirWaveFloating2 * waveHeight;

    float newFOV = CAM_DEFAULT_FOV;

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                   false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static int32 gTimeOutDefaultPlaneCam2 = 100;
    static int32 timeoutPlaneCam2 = gTimeOutDefaultPlaneCam2;

    if (bLineOfSightToVehicleIsClear)
    {
        if (timeoutPlaneCam2-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneCam2++ > gTimeOutDefaultPlaneCam2)
            timeoutPlaneCam2 = gTimeOutDefaultPlaneCam2;
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    // the original's DWARF has no nearClip local here: a constant, which the slot loses as Finalise_DW_CineyCams
    // ignores nearClip (dead argument elimination passes undef). 5.0f is PC's value (Android's binary can't show it)
    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, 5.0f, 1.0f);
    return true;
}

bool CCam::Process_DW_PlaneCam3(bool bCheckValid)
{
    TheCamera.m_bUseNearClipScript = false;

    if (!CamTargetEntity || !CamTargetEntity->GetIsTypeVehicle())
        return false;

    CEntity *pEntity;
    CVehicle *pVehicle;
    CVector dst, src, targetUp, targetRight, targetForward, targetMotion, targetAngMotion;
    float targetVel, targetAngVel;
    CColSphere sph;
    GetCoreDataForDWCineyCamMode(&pEntity, &pVehicle, &dst, &src, &targetUp, &targetRight, &targetForward,
                                 &targetMotion, &targetVel, &targetAngMotion, &targetAngVel, &sph);
    int32 curTime = CTimer::GetTimeInMilliseconds();
    int32 camId = MODE_DW_PLANECAM3 - MODE_DW_HELI_CHASE;

    float distanceToGround = dst.z;
    static float gDistanceToGroundToDoThisCam = 80.0f;
    if (distanceToGround < gDistanceToGroundToDoThisCam)
    {
        gbExitCam[camId] = true;
        return false;
    }

    if (gDWLastModeForCineyCam != MODE_DW_PLANECAM3 || gLastFrameProcessedDWCineyCam < CTimer::m_FrameCounter - 1)
    {
        gbExitCam[camId] = false;
        gDWLastModeForCineyCam = MODE_DW_PLANECAM3;
        gDWCineyCamStartTime = curTime;
        gDWCineyCamEndTime = curTime + gDWCamMaxDurationMs[camId];

        bool bLineOfSightToVehicleIsNotClear = false;

        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsNotClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                     false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;

        if (bLineOfSightToVehicleIsNotClear)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }

    float t;

    static float fwd1 = 15.0f;
    static float up1 = 5.0f;

    CVector d = CModelInfo::GetBoundingBox(pEntity->m_nModelIndex).GetBoundBoxMax() -
                CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBoxMin();
    d *= 0.5f;
    fwd1 = d.y * 2.0f;

    src = dst + targetForward * fwd1;
    src += targetUp * up1;

    float newFOV = CAM_DEFAULT_FOV;

    CColPoint colPoint;
    CEntity *pHitEntity;

    CWorld::pIgnoreEntity = pEntity;
    bool bLineOfSightToVehicleIsClear = CWorld::ProcessLineOfSight(dst, src, colPoint, pHitEntity, true, true, false,
                                                                   false, false, false, false, false);
    CWorld::pIgnoreEntity = NULL;

    static int32 gTimeOutDefaultPlaneCam3 = 100;
    static int32 timeoutPlaneCam3 = gTimeOutDefaultPlaneCam3;

    if (bLineOfSightToVehicleIsClear)
    {
        if (timeoutPlaneCam3-- == 0)
        {
            gbExitCam[camId] = true;
            return false;
        }
    }
    else
    {
        if (timeoutPlaneCam3++ > gTimeOutDefaultPlaneCam3)
            timeoutPlaneCam3 = gTimeOutDefaultPlaneCam3;
    }

    if (IsTimeToExitThisDWCineyCamMode(camId + MOVIECAM20, &src, &dst, t, false))
    {
        gbExitCam[camId] = true;
        return false;
    }

    // t is never set in this camera; neither IsTimeToExitThisDWCineyCamMode nor Finalise_DW_CineyCams reads it
    Finalise_DW_CineyCams(&src, &dst, 0.0f, newFOV, t, 1.0f);
    return true;
}

bool CCam::IsTimeToExitThisDWCineyCamMode(int32 camId, CVector *pSrc, CVector *pDst, float t, bool bLineOfSightCheck)
{
    // camId: the shot, MOVIECAM20 (heli chase) to MOVIECAMPLANE3 (plane cam 3), not the CCam mode (DWARF: the inlined
    // copies' camId ends as 0..8). The subtraction is unsigned: arm64 subtracts in 32 bits and sign-extends the result
    // (a signed one would have nsw and be widened first). How the original spells the unsigned 20 is unconfirmed:
    // `camId -= MOVIECAM20` is signed (the enum promotes to int) and changes arm64's code
    camId -= 20u;

    if (gbExitCam[camId])
        return true;

    float *pMin = &gMovieCamMinDist[camId];
    float *pMax = &gMovieCamMaxDist[camId];

    CVector Diff = *pDst - *pSrc;
    float len = Diff.Magnitude();
    bool bLenInDistLimits = len >= *pMin && len <= *pMax;

    CEntity *pEntity = CamTargetEntity;
    CVehicle *pVehicle = (CVehicle *)pEntity;

    bool bLineOfSightToVehicleIsClear = true;

    if (bLineOfSightCheck)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        CWorld::pIgnoreEntity = pEntity;
        bLineOfSightToVehicleIsClear = !CWorld::ProcessLineOfSight(*pDst, *pSrc, colPoint, pHitEntity, true, true,
                                                                   false, false, false, false, false, false);
        CWorld::pIgnoreEntity = NULL;
    }

    bool bTimeExpired = CTimer::GetTimeInMilliseconds() > gDWCineyCamEndTime;

    switch (camId)
    {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
        if (!bLenInDistLimits || !bLineOfSightToVehicleIsClear || bTimeExpired)
            return true;
        break;
    }

    return false;
}

bool CCam::IsTargetInWater(const CVector &CamPos)
{
    return false;
}

CVector CCam::DoAverageOnVector(const CVector &ThingToAverage)
{
    CVector AveragedVector(0.0f, 0.0f, 0.0f);
    return AveragedVector;
}

void CCam::Process_SpecialFixedForSyphon(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                         float SpeedVarDesired)
{
    Source = m_cvecCamFixedModeSource;

    m_cvecTargetCoorsForFudgeInter = ThisCamsTarget;
    m_cvecTargetCoorsForFudgeInter.z += m_fSyphonModeTargetZOffSet;
    Front = ThisCamsTarget - Source;
    CVector SourceBeforeChange = Source;
    TheCamera.AvoidTheGeometry(SourceBeforeChange, m_cvecTargetCoorsForFudgeInter, Source, FOV);
    Front.z += m_fSyphonModeTargetZOffSet;

    GetVectorsReadyForRW();

    Up += m_cvecCamFixedModeUpOffSet;
    Up.Normalise();
    CVector TempRight = CrossProduct(Up, Front);
    TempRight.Normalise();
    Front = CrossProduct(TempRight, Up);
    Front.Normalise();
    FOV = CAM_DEFAULT_FOV;

    if (CamTargetEntity && CamTargetEntity->GetIsTypePed() && ((CPed *)CamTargetEntity)->GetWeaponLockOnTarget())
    {
        CPed *pPed = (CPed *)CamTargetEntity;
        CWeaponInfo *pWeaponInfo =
            CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());

        if (pWeaponInfo && (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) || pPed->m_nPedFlags.bIsDucking) &&
            pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE)
        {
            CVector vecDelta = pPed->GetWeaponLockOnTarget()->GetPosition() - pPed->GetPosition();
            pPed->m_fCurrentHeading = pPed->m_fDesiredHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
            pPed->SetHeading(pPed->m_fCurrentHeading);
            pPed->UpdateRwMatrix();
        }
    }
}

void CCam::Process_BehindCar(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                             float SpeedVarDesired)
{
}

Int8 CCamera::ShouldPedControlsBeRelative()
{
    return true;
}

bool CCam::ProcessArrestCamTwo()
{
    return true;
}
