#pragma once

#include "Endianness.h"
#include "Placeable.h"
#include "dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/bacamera.h"
#include "../../RWMBR/SDK/src/plcore/bavector.h"
#include "../Renderer/Draw.h"
#include "Timer.h"

class CAutomobile;
class CColSphere;
class CEntity;
class CGarage;
class CMatrix;
class CPed;
class CPlayerPed;
class CRect;
class CVector;
class CVehicle;

// SetZoomValueCamStringScript's ZoomVal: the DWARF's anonymous enum (camera.h:48)
enum
{
    SCRIPT_ZOOM_ONE,
    SCRIPT_ZOOM_TWO,
    SCRIPT_ZOOM_THREE,
};

// CCamera::GetLookDirection()'s directions: the DWARF's anonymous enum (camera.h:49)
enum
{
    LOOKING_BEHIND,
    LOOKING_LEFT,
    LOOKING_RIGHT,
    LOOKING_FORWARD,
};

// CCamera::GetFadingDirection's results: the DWARF's anonymous enum (camera.h:52)
enum
{
    FADING_OUT,
    FADING_IN,
    NOT_FADING,
};

// CCamera::GetScreenFadeStatus's results: the DWARF's anonymous enum (camera.h:53)
enum
{
    CLEAR_SCREEN,
    IN_MIDDLE_OF_FADING,
    DARK_SCREEN,
};

// CCamera::WhoIsInControlOfTheCamera and TakeControl's WhoIsTakingControl: the DWARF's anonymous enum (camera.h:54)
enum
{
    NO_ONE,
    SCRIPT_CAM_CONTROL,
    OBBE_CAM_CONTROL,
};

// CCamera::m_fMouseAccelHorzntl's range (the mouse sensitivity slider), from the DWARF (camera.h:57 and 59)
const float MAX_HORIZ_MOUSE_ACCEL = 0.005f;
const float MIN_HORIZONTAL_ACCEL = 0.0003125f;

enum CarZoomLevel
{
    ZOOM_ZERO,
    ZOOM_ONE,
    ZOOM_TWO,
    ZOOM_THREE,
    ZOOM_FOUR,
    ZOOM_FIVE,
};

// CCamera::m_iModeObbeCamIsInForCar, the cinema camera's shots: the DWARF's anonymous enum (camera.h:66)
enum
{
    MOVIECAM0,
    MOVIECAM1,
    MOVIECAM2,
    MOVIECAM3,
    MOVIECAM4,
    MOVIECAM5,
    MOVIECAM6,
    MOVIECAM7,
    MOVIECAM8,
    MOVIECAM9,
    MOVIECAM10,
    MOVIECAM11,
    MOVIECAM12,
    MOVIECAM13,
    MOVIECAM14,
    MOVIECAM15,
    MOVIECAM16,
    MOVIECAM17,
    MOVIECAM18,
    MOVIECAM19,
    MOVIECAM20,
    MOVIECAM21,
    MOVIECAM22,
    MOVIECAM23,
    MOVIECAM24,
    MOVIECAM25,
    MOVIECAMPLANE1,
    MOVIECAMPLANE2,
    MOVIECAMPLANE3,
    CAM_ON_A_STRING_LAST_RESORT,
    NOT_IN_OBBE_MODE_YET,
};

class CCamPathSplines
{
public:
    float *m_arr_PathData;
    CCamPathSplines() { m_arr_PathData = NULL; }
    ~CCamPathSplines() {}
};

class CCam
{
    // the script commands read m_fIdealAlpha (protected in the DWARF); the DWARF records no friends
    friend class CRunningScript;

public:
    // the camera modes (an anonymous enum in the DWARF, Camera.h:101)
    enum
    {
        MODE_NONE,
        MODE_TOPDOWN,
        MODE_GTACLASSIC,
        MODE_BEHINDCAR,
        MODE_FOLLOWPED,
        MODE_AIMING,
        MODE_DEBUG,
        MODE_SNIPER,
        MODE_ROCKETLAUNCHER,
        MODE_MODELVIEW,
        MODE_BILL,
        MODE_SYPHON,
        MODE_CIRCLE,
        MODE_CHEESYZOOM,
        MODE_WHEELCAM,
        MODE_FIXED,
        MODE_1STPERSON,
        MODE_FLYBY,
        MODE_CAM_ON_A_STRING,
        MODE_REACTION,
        MODE_FOLLOW_PED_WITH_BIND,
        MODE_CHRIS,
        MODE_BEHINDBOAT,
        MODE_PLAYER_FALLEN_WATER,
        MODE_CAM_ON_TRAIN_ROOF,
        MODE_CAM_RUNNING_SIDE_TRAIN,
        MODE_BLOOD_ON_THE_TRACKS,
        MODE_IM_THE_PASSENGER_WOOWOO,
        MODE_SYPHON_CRIM_IN_FRONT,
        MODE_PED_DEAD_BABY,
        MODE_PILLOWS_PAPS,
        MODE_LOOK_AT_CARS,
        MODE_ARRESTCAM_ONE,
        MODE_ARRESTCAM_TWO,
        MODE_M16_1STPERSON,
        MODE_SPECIAL_FIXED_FOR_SYPHON,
        MODE_FIGHT_CAM,
        MODE_TOP_DOWN_PED,
        MODE_LIGHTHOUSE,
        MODE_SNIPER_RUNABOUT,
        MODE_ROCKETLAUNCHER_RUNABOUT,
        MODE_1STPERSON_RUNABOUT,
        MODE_M16_1STPERSON_RUNABOUT,
        MODE_FIGHT_CAM_RUNABOUT,
        MODE_EDITOR,
        MODE_HELICANNON_1STPERSON,
        MODE_CAMERA,
        MODE_ATTACHCAM,
        MODE_TWOPLAYER,
        MODE_TWOPLAYER_IN_CAR_AND_SHOOTING,
        MODE_TWOPLAYER_SEPARATE_CARS,
        MODE_ROCKETLAUNCHER_HS,
        MODE_ROCKETLAUNCHER_RUNABOUT_HS,
        MODE_AIMWEAPON,
        MODE_TWOPLAYER_SEPARATE_CARS_TOPDOWN,
        MODE_AIMWEAPON_FROMCAR,
        MODE_DW_HELI_CHASE,
        MODE_DW_CAM_MAN,
        MODE_DW_BIRDY,
        MODE_DW_PLANE_SPOTTER,
        MODE_DW_DOG_FIGHT,
        MODE_DW_FISH,
        MODE_DW_PLANECAM1,
        MODE_DW_PLANECAM2,
        MODE_DW_PLANECAM3,
        MODE_AIMWEAPON_ATTACHED,
    };
    // CQueuedMode's zoom limits (CCamera::ClearPlayerWeaponMode's MinZoom and MaxZoom): two anonymous enums in the
    // DWARF (Camera.h:170 and 171)
    enum
    {
        PED_MAX_ZOOM_IN = -1,
    };
    enum
    {
        PED_MAX_ZOOM_OUT = 1,
    };
    bool bBelowMinDist;
    bool bBehindPlayerDesired;
    bool m_bCamLookingAtVector;
    bool m_bCollisionChecksOn;
    bool m_bFixingBeta;
    bool m_bTheHeightFixerVehicleIsATrain;
    bool LookBehindCamWasInFront;
    bool LookingBehind;
    bool LookingLeft;
    bool LookingRight;
    bool ResetStatics;
    bool ResetKeyboardStatics;
    bool Rotating;
    Int16 Mode;
    UInt32 m_uiFinishTime;
    int m_iDoCollisionChecksOnFrameNum;
    int m_iDoCollisionCheckEveryNumOfFrames;
    int m_iFrameNumWereAt;
    int DirectionWasLooking;
    float m_fSyphonModeTargetZOffSet;
    float m_fAlphaSpeedOverOneFrame;
    float m_fBetaSpeedOverOneFrame;
    float m_fCamBufferedHeight;
    float m_fCamBufferedHeightSpeed;
    float m_fCloseInPedHeightOffset;
    float m_fCloseInPedHeightOffsetSpeed;
    float m_fCloseInCarHeightOffset;
    float m_fCloseInCarHeightOffsetSpeed;
    float m_fDimensionOfHighestNearCar;
    float m_fDistanceBeforeChanges;
    float m_fFovSpeedOverOneFrame;
    float m_fMinDistAwayFromCamWhenInterPolating;
    float m_fPedBetweenCameraHeightOffset;
    float m_fPlayerInFrontSyphonAngleOffSet;
    float m_fRadiusForDead;
    float m_fRealGroundDist;
    float m_fTimeElapsedFloat;
    float m_fTilt;
    float m_fTiltSpeed;
    float m_fTransitionBeta;
    float m_fTrueBeta;
    float m_fTrueAlpha;
    float m_fInitialPlayerOrientation;
    float Alpha;
    float AlphaSpeed;
    float FOV;
    float FOVSpeed;
    float Beta;
    float BetaSpeed;
    float Distance;
    float DistanceSpeed;
    float CA_MIN_DISTANCE;
    float CA_MAX_DISTANCE;
    float SpeedVar;
    float m_fCameraHeightMultiplier;
    float m_fTargetZoomGroundOne;
    float m_fTargetZoomGroundTwo;
    float m_fTargetZoomGroundThree;
    float m_fTargetZoomOneZExtra;
    float m_fTargetZoomTwoZExtra;
    float m_fTargetZoomTwoInteriorZExtra;
    float m_fTargetZoomThreeZExtra;
    float m_fTargetZoomZCloseIn;
    float m_fMinRealGroundDist;
    float m_fTargetCloseInDist;
    float Beta_Targeting;
    float X_Targetting;
    float Y_Targetting;
    Int32 CarWeAreFocussingOn;
    float CarWeAreFocussingOnI;
    float m_fCamBumpedHorz;
    float m_fCamBumpedVert;
    Int32 m_nCamBumpedTime;
    static Int32 CAM_BUMPED_SWING_PERIOD;
    static Int32 CAM_BUMPED_END_TIME;
    static float CAM_BUMPED_DAMP_RATE;
    static float CAM_BUMPED_MOVE_MULT;
    CVector m_cvecSourceSpeedOverOneFrame;
    CVector m_cvecTargetSpeedOverOneFrame;
    CVector m_cvecUpOverOneFrame;
    CVector m_cvecTargetCoorsForFudgeInter;
    CVector m_cvecCamFixedModeVector;
    CVector m_cvecCamFixedModeSource;
    CVector m_cvecCamFixedModeUpOffSet;
    CVector m_vecLastAboveWaterCamPosition;
    CVector m_vecBufferedPlayerBodyOffset;
    CVector Front;
    CVector Source;
    CVector SourceBeforeLookBehind;
    CVector Up;
    CVector m_arrPreviousVectors[2];
    CVector m_aTargetHistoryPos[4];
    uint32 m_nTargetHistoryTime[4];
    int32 m_nCurrentHistoryPoints;
    CEntity *CamTargetEntity;
protected:
    float m_fCameraDistance;
    float m_fIdealAlpha;
    float m_fPlayerVelocity;
    CAutomobile *m_pLastCarEntered;
    CPed *m_pLastPedLookedAt;
    bool m_bFirstPersonRunAboutActive;
public:
    CCam() { Init(); }
    ~CCam() {}
    void AvoidWallsTopDownPed(const CVector &, const CVector &, float *, float *, float);
    bool Using3rdPersonMouseCam();
    bool CollisionPointsVerticalLineCheck(const CVector &, const float &, const CVector &, const float, const float,
                                          float &, bool, const CVector &);
    bool GetWeaponFirstPersonOn();
    bool GetBoatLook_L_R_HeightOffset(float &HeightOffset);
    float GetPlayerVelocityFor1stPerson();
    void Init();
    void KeepTrackOfTheSpeed(const CVector &TheSource, const CVector &TheTargetToLookAt, const CVector &TheUpVector,
                             const float &TrueAlpha, const float &TrueBeta, const float &TheFOV);
    void LoadRoutine(UInt8 *, UInt32);
    void Process();
    void PrintMode();
    void Process_AimWeapon(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                           float SpeedVarDesired);
    void Process_FollowPed_SA(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                              float SpeedVarDesired, bool bScriptSetAngles);
    void Process_FollowCar_SA(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                              float SpeedVarDesired, bool bScriptSetAngles);
    void Process_1stPerson(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                           float SpeedVarDesired);
    void Process_1rstPersonPedOnPC(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                   float SpeedVarDesired);
    void Process_BehindCar(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                           float SpeedVarDesired);
    void Process_Circle(const CVector &, float, float, float);
    void Process_Editor(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired);
    void Process_Debug(const CVector &, float, float, float);
    void Process_Fixed(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired);
    void Process_FlyBy(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired);
    void Process_FollowPedWithMouse(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                    float SpeedVarDesired);
    void Process_M16_1stPerson(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                               float SpeedVarDesired);
    void Process_ModelView(const CVector &, float, float, float);
    bool Process_CushyPillows_Arse();
    void Process_Rocket(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired,
                        bool bHeatSeeking);
    void Process_SpecialFixedForSyphon(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                                       float SpeedVarDesired);
    void Process_TopDown(const CVector &, float, float, float);
    void Process_TopDownPed(const CVector &, float, float, float);
    bool Process_WheelCam(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar,
                          float SpeedVarDesired);
    void Process_AttachedCam();
    void ProcessPedsDeadBaby();
    void Process_Cam_TwoPlayer();
    void Process_Cam_TwoPlayer_CalcSource(float Beta, CVector *pSource, CVector *pLookAt, CVector *pTarget);
    bool Process_Cam_TwoPlayer_TestLOSs(CVector TempSource);
    void Process_Cam_TwoPlayer_InCarAndShooting();
    void Process_Cam_TwoPlayer_Separate_Cars();
    void Process_Cam_TwoPlayer_Separate_Cars_TopDown();
    CEntity *Get_TwoPlayer_AimVector(CVector &vecFront);
    void SetPlayerVelocityFor1stPerson(float ThePlayersVel) { m_fPlayerVelocity = ThePlayersVel; }
    void SaveRoutine(UInt8 **, UInt32 *);
    void WorkOutCamHeightWeeCar(const CVector &, float);
    CVector WorkOutHeadDisplacement1rstPerson(float);
    bool IsTargetInWater(const CVector &CamPos);
    bool ProcessArrestCamOne();
    bool ProcessArrestCamTwo();
    bool GetLookOverShoulderPos(CEntity *pTargetEntity, CPed *pCopPed, CVector &vecTarget, CVector &vecSource);
    bool GetLookAlongGroundPos(CEntity *pTargetEntity, CPed *pCopPed, CVector &vecTarget, CVector &vecSource);
    bool GetLookFromLampPostPos(CEntity *pTargetEntity, CPed *pCopPed, CVector &vecTarget, CVector &vecSource);
    void DoCamBump(float fBumpHorz, float fBumpVert);
    bool RotCamIfInFrontCar(const CVector &TargetCoors, float TargetOrientation);
    CVector DoAverageOnVector(const CVector &ThingToAverage);
    bool CheckCollisionAboveVehicle(CVehicle *, CVector *);
    void ResetFirstPersonUpCastFixer();
protected:
    void ClipBeta();
    void ClipAlpha();
    bool LookBehind();
    bool LookLeft();
    bool LookRight(bool bIsRight);
    void GetVectorsReadyForRW();
    void ProcessBetaForCar(const CVector &, float, float);
public:
    void CacheLastSettingsDWCineyCam();
    void Finalise_DW_CineyCams(CVector *pSrc, CVector *pDst, float roll, float fov, float nearClip, float degreeShake);
    bool Process_DW_HeliChaseCam(bool bCheckValid);
    bool Process_DW_CamManCam(bool bCheckValid);
    bool Process_DW_BirdyCam(bool bCheckValid);
    bool Process_DW_PlaneSpotterCam(bool bCheckValid);
    bool Process_DW_DogFightCam(bool bCheckValid);
    bool Process_DW_FishCam(bool bCheckValid);
    bool Process_DW_PlaneCam1(bool bCheckValid);
    bool Process_DW_PlaneCam2(bool bCheckValid);
    bool Process_DW_PlaneCam3(bool bCheckValid);
    void GetCoreDataForDWCineyCamMode(CEntity **pEntity, CVehicle **pVehicle, CVector *dst, CVector *src,
                                      CVector *targetUp, CVector *targetRight, CVector *targetForward,
                                      CVector *targetMotion, float *targetVel, CVector *targetAngMotion,
                                      float *targetAngVel, CColSphere *sph);
    bool IsTimeToExitThisDWCineyCamMode(int32 camId, CVector *pSrc, CVector *pDst, float t, bool bLineOfSightCheck);
    bool ProcessDWBustedCam1(CPed *pHandyCopPointer, bool bIsFirstTime);
    bool PossiblyProcessIdleCam();
    bool SelectNewIdleTarget();
    void StartSlerp(CPed *, CVehicle *);
    void GetLookAtPos(CVector *);
    void ProcessIdleFOVZooms();
    bool IsItTimeForNewIdleTarget();
    bool IsItTimeForIdleCam();
    void VectorToAnglesRotXRotZ(CVector *, float *, float *);
    void RemoveEntRefs();
};

class CQueuedMode
{
public:
    Int16 Mode;
    float Duration;
    Int16 MinZoom;
    Int16 MaxZoom;
};

class CCamera : public CPlaceable
{
    // CGlass::CalcAlphaWithNormal reads m_cameraMatrix (protected in the DWARF); the DWARF records no friends
    friend class CGlass;
    // CEntity::GetIsBoundingBoxOnScreen reads the frustum normals and plane offsets (protected in the DWARF)
    friend class CEntity;
    // CClouds::VolumetricCloudsRender reads m_cameraMatrix too
    friend class CClouds;
    friend class CRenderer;
    // CSprite::CalcScreenCoors and CalcHorizonCoors read m_viewMatrix (protected in the DWARF)
    friend class CSprite;
    // occlusion.cpp's CalcScreenCoors and COccluder::ProcessLineSegment read m_viewMatrix too
    friend bool CalcScreenCoors(const CVector &In, CVector *pResult, float *pScaleX, float *pScaleY);
    friend bool CalcScreenCoors(const CVector &In, CVector *pResult);
    friend class COccluder;
    // FxEmitterBP_c::Render's trails read m_cameraMatrixOld
    friend class FxEmitterBP_c;
    // CBoat::FillBoatList reads m_cameraMatrix's forward vector
    friend class CBoat;
    // CPlane::FindPlaneCreationCoors too
    friend class CPlane;
    // CPlayerCrossHair::Update aims along m_cameraMatrix
    friend class CPlayerCrossHair;
    // CRadar::ShowRadarMarker draws along m_cameraMatrix's right and up vectors
    friend class CRadar;
    // CWeather::RenderRainStreaks places the streaks along m_cameraMatrix's forward vector
    friend class CWeather;
    // CCollision::SortOutCollisionAfterLoad loads the collision around m_cameraMatrix's position
    friend class CCollision;
    // CBulletTraces::AddTrace puts a trace in camera space with m_cameraMatrix's vectors
    friend class CBulletTraces;
    // CPlayerPed::FindPedToAttack looks along m_cameraMatrix's forward vector
    friend class CPlayerPed;
    // CStreaming::DeleteRwObjectsBehindCamera walks the sectors along m_cameraMatrix's forward vector
    friend class CStreaming;
    // CWeapon::TakePhotograph tests the line of sight from in front of the camera, along m_cameraMatrix's forward vector
    friend class CWeapon;
    // CPed::GetHeadAndFootPositions offsets the head and feet along m_cameraMatrix
    friend class CPed;
    // CTimeCycle::CalcColoursForPoint raises the fog reduction while m_cameraMatrix's forward vector looks down
    friend class CTimeCycle;

public:
    // From the DWARF: an anonymous enum in the original's CCamera (Camera.h line 453), m_vecFrustumNormals' planes
    enum
    {
        FRUSTUM_LEFT,
        FRUSTUM_RIGHT,
        FRUSTUM_BOTTOM,
        FRUSTUM_TOP,
    };
    // From the DWARF: an anonymous enum in the original's CCamera (Camera.h line 455), TakeControl's CamSwitchStyle
    enum
    {
        TRANS_NONE,
        TRANS_INTERPOLATION,
        TRANS_JUMP_CUT,
    };
    // From the DWARF: an anonymous enum in the original's CCamera (Camera.h line 457), Fade's OutOrIn
    enum
    {
        FADE_OUT,
        FADE_IN,
    };

    bool m_bAboveGroundTrainNodesLoaded;
    bool m_bBelowGroundTrainNodesLoaded;
    bool m_bCamDirectlyBehind;
    bool m_bCamDirectlyInFront;
    bool m_bCameraJustRestored;
    bool m_bcutsceneFinished;
    bool m_bCullZoneChecksOn;
    bool m_bIdleOn;
    bool m_bInATunnelAndABigVehicle;
    bool m_bInitialNodeFound;
    bool m_bInitialNoNodeStaticsSet;
    bool m_bIgnoreFadingStuffForMusic;
    bool m_bPlayerIsInGarage;
    bool m_bPlayerWasOnBike;
    bool m_bJustCameOutOfGarage;
    bool m_bJustInitalised;
    bool8 m_bJust_Switched;
    bool m_bLookingAtPlayer;
    bool m_bLookingAtVector;
    bool m_bMoveCamToAvoidGeom;
    bool m_bObbeCinematicPedCamOn;
    bool m_bObbeCinematicCarCamOn;
    bool m_bRestoreByJumpCut;
    bool m_bUseNearClipScript;
    bool m_bStartInterScript;
    bool8 m_bStartingSpline;
    bool m_bTargetJustBeenOnTrain;
    bool m_bTargetJustCameOffTrain;
    bool m_bUseSpecialFovTrain;
    bool m_bUseTransitionBeta;
    bool m_bUseScriptZoomValuePed;
    bool m_bUseScriptZoomValueCar;
    bool m_bWaitForInterpolToFinish;
    bool m_bItsOkToLookJustAtThePlayer;
    bool m_bWantsToSwitchWidescreenOff;
    bool m_WideScreenOn;
    bool m_1rstPersonRunCloseToAWall;
    bool m_bHeadBob;
    bool m_bVehicleSuspenHigh;
    bool m_bEnable1rstPersonCamCntrlsScript;
    bool m_bAllow1rstPersonWeaponsCamera;
    bool m_bCooperativeCamMode;
    bool m_bAllowShootingWith2PlayersInCar;
    bool m_bDisableFirstPersonInCar;
    Int16 m_ModeForTwoPlayersSeparateCars;
    Int16 m_ModeForTwoPlayersSameCarShootingAllowed;
    Int16 m_ModeForTwoPlayersSameCarShootingNotAllowed;
    Int16 m_ModeForTwoPlayersNotBothInCar;
    bool m_bGarageFixedCamPositionSet;
    bool m_vecDoingSpecialInterPolation;
    bool m_bScriptParametersSetForInterPol;
    bool m_bFading;
    bool m_bMusicFading;
    bool m_bMusicFadedOut;
    bool m_bFailedCullZoneTestPreviously;
    bool m_FadeTargetIsSplashScreen;
    bool WorldViewerBeingUsed;
    UInt8 m_uiTransitionJUSTStarted;
    UInt8 m_uiTransitionState;
    UInt8 ActiveCam;
    UInt32 m_uiCamShakeStart;
    UInt32 m_uiFirstPersonCamLastInputTime;
    UInt32 m_uiLongestTimeInMill;
    UInt32 m_uiNumberOfTrainCamNodes;
    UInt32 m_uiTimeLastChange;
    UInt32 m_uiTimeWeLeftIdle_StillNoInput;
    UInt32 m_uiTimeWeEnteredIdle;
    UInt32 m_uiTimeTransitionStart;
    UInt32 m_uiTransitionDuration;
    UInt32 m_uiTransitionDurationTargetCoors;
    int m_BlurBlue;
    int m_BlurGreen;
    int m_BlurRed;
    int m_BlurType;
    int m_iWorkOutSpeedThisNumFrames;
    int m_iNumFramesSoFar;
    int m_iCurrentTrainCamNode;
    int m_motionBlur;
    int m_imotionBlurAddAlpha;
    int m_iCheckCullZoneThisNumFrames;
    int m_iZoneCullFrameNumWereAt;
    int WhoIsInControlOfTheCamera;
    int32 m_nCarZoom;
    float m_fCarZoomBase;
    float m_fCarZoomTotal;
    float m_fCarZoomSmoothed;
    float m_fCarZoomValueScript;
    int32 m_nPedZoom;
    float m_fPedZoomBase;
    float m_fPedZoomTotal;
    float m_fPedZoomSmoothed;
    float m_fPedZoomValueScript;
    float CamFrontXNorm;
    float CamFrontYNorm;
    float DistanceToWater;
    float HeightOfNearestWater;
    float FOVDuringInter;
    float LODDistMultiplier;
    float GenerationDistMultiplier;
    float m_fAlphaSpeedAtStartInter;
    float m_fAlphaWhenInterPol;
    float m_fAlphaDuringInterPol;
    float m_fBetaDuringInterPol;
    float m_fBetaSpeedAtStartInter;
    float m_fBetaWhenInterPol;
    float m_fFOVWhenInterPol;
    float m_fFOVSpeedAtStartInter;
    float m_fStartingBetaForInterPol;
    float m_fStartingAlphaForInterPol;
    float m_PedOrientForBehindOrInFront;
    float m_CameraAverageSpeed;
    float m_CameraSpeedSoFar;
    float m_fCamShakeForce;
    float m_fFovForTrain;
    float m_fFOV_Wide_Screen;
    float m_fNearClipScript;
    float m_fOldBetaDiff;
    float m_fPositionAlongSpline;
    float m_ScreenReductionPercentage;
    float m_ScreenReductionSpeed;
    float m_AlphaForPlayerAnim1rstPerson;
    float Orientation;
    float PlayerExhaustion;
    float SoundDistUp;
    float SoundDistUpAsRead;
    float SoundDistUpAsReadOld;
    float m_fAvoidTheGeometryProbsTimer;
    int16 m_nAvoidTheGeometryProbsDirn;
    float m_fWideScreenReductionAmount;
    float m_fStartingFOVForInterPol;
    static float m_fMouseAccelHorzntl;
    static float m_fMouseAccelVertical;
    static float m_f3rdPersonCHairMultX;
    static float m_f3rdPersonCHairMultY;
    CCam Cams[3];
    CGarage *pToGarageWeAreIn;
    CGarage *pToGarageWeAreInForHackAvoidFirstPerson;
    CQueuedMode m_PlayerMode;
    CQueuedMode PlayerWeaponMode;
    CVector m_PreviousCameraPosition;
    CVector m_RealPreviousCameraPosition;
    CVector m_cvecAimingTargetCoors;
    CVector m_vecFixedModeVector;
    CVector m_vecFixedModeSource;
    CVector m_vecFixedModeUpOffSet;
    CVector m_vecCutSceneOffset;
    CVector m_cvecStartingSourceForInterPol;
    CVector m_cvecStartingTargetForInterPol;
    CVector m_cvecStartingUpForInterPol;
    CVector m_cvecSourceSpeedAtStartInter;
    CVector m_cvecTargetSpeedAtStartInter;
    CVector m_cvecUpSpeedAtStartInter;
    CVector m_vecSourceWhenInterPol;
    CVector m_vecTargetWhenInterPol;
    CVector m_vecUpWhenInterPol;
    CVector m_vecClearGeometryVec;
    CVector m_vecGameCamPos;
    CVector SourceDuringInter;
    CVector TargetDuringInter;
    CVector UpDuringInter;
    CVector m_vecAttachedCamOffset;
    CVector m_vecAttachedCamLookAt;
    float m_fAttachedCamAngle;
    RwCamera *m_pRwCamera;
    CEntity *pTargetEntity;
    CEntity *pAttachedEntity;
    CCamPathSplines m_arrPathArray[4];
    bool m_bMirrorActive;
    bool m_bResetOldMatrix;
    float m_sphereMapRadius;
protected:
    CMatrix m_cameraMatrix;
    CMatrix m_cameraMatrixOld;
    CMatrix m_viewMatrix;
    CMatrix m_matInverse;
    CMatrix m_matMirrorInverse;
    CMatrix m_matMirror;
    CVector m_vecFrustumNormals[4];
    CVector m_vecFrustumWorldNormals[4];
    CVector m_vecFrustumWorldNormals_Mirror[4];
    float m_fFrustumPlaneOffsets[4];
    float m_fFrustumPlaneOffsets_Mirror[4];
    CVector m_vecOldSourceForInter;
    CVector m_vecOldFrontForInter;
    CVector m_vecOldUpForInter;
    float m_vecOldFOVForInter;
    float m_fFloatingFade;
    float m_fFloatingFadeMusic;
    float m_fTimeToFadeOut;
    float m_fTimeToFadeMusic;
    float m_fTimeToWaitToFadeMusic;
    float m_fFractionInterToStopMoving;
    float m_fFractionInterToStopCatchUp;
    float m_fFractionInterToStopMovingTarget;
    float m_fFractionInterToStopCatchUpTarget;
    float m_fGaitSwayBuffer;
    float m_fScriptPercentageInterToStopMoving;
    float m_fScriptPercentageInterToCatchUp;
    UInt32 m_fScriptTimeForInterPolation;
    Int16 m_iFadingDirection;
    int m_iModeObbeCamIsInForCar;
    Int16 m_iModeToGoTo;
    Int16 m_iMusicFadingDirection;
    Int16 m_iTypeOfSwitch;
    UInt32 m_uiFadeTimeStarted;
    UInt32 m_uiFadeTimeStartedMusic;
public:
    int32 m_numExtrasEntitysToIgnore;
    CEntity *m_pExtrasEntitysToIgnore[2];
    float m_duckZMod;
    float m_duckZMod_Aim;
    float m_vectorTrackStartTime;
    float m_vectorTrackEndTime;
    CVector m_vectorTrackFrom;
    CVector m_vectorTrackTo;
    bool m_bVectorTrackSmoothEnds;
    CVector m_VectorTrackScript;
    bool m_bVectorTrackScript;
    float m_DegreeHandShake;
    float m_shakeStartTime;
    float m_shakeEndTime;
    bool m_bShakeScript;
    int32 m_CurShakeCam;
    float m_FOVLerpStartTime;
    float m_FOVLerpEndTime;
    float m_FOVLerpStart;
    float m_FOVLerpEnd;
    bool m_bFOVLerpSmoothEnds;
    bool m_bFOVScript;
    float m_MyFOV;
    float m_vectorMoveStartTime;
    float m_vectorMoveEndTime;
    CVector m_vectorMoveFrom;
    CVector m_vectorMoveTo;
    bool m_bVectorMoveSmoothEnds;
    CVector m_VectorMoveScript;
    bool m_bVectorMoveScript;
    bool m_bPersistFOV;
    bool m_bPersistCamPos;
    bool m_bPersistCamLookAt;
    bool m_bForceCinemaCam;
    class CVehicleCamTweak
    {
    public:
        int32 m_ModelId;
        float m_LenMod;
        float m_TargetZMod;
        float m_PitchMod;
        CVehicleCamTweak() { Reset(); }
        ~CVehicleCamTweak() {}
        void Reset()
        {
            m_ModelId = -1;
            m_LenMod = 1.0f;
            m_TargetZMod = 1.0f;
            m_PitchMod = 0.0f;
        }
        void Set(int32 mid, float len, float targetZMod, float pitchMod)
        {
            m_ModelId = mid;
            m_LenMod = len;
            m_TargetZMod = targetZMod;
            m_PitchMod = pitchMod;
        }
    };
    CCamera::CVehicleCamTweak m_VehicleTweaks[5];
    bool m_bInitedVehicleCamTweaks;
    float m_VehicleTweakLenMod;
    float m_VehicleTweakTargetZMod;
    float m_VehicleTweakPitchMod;
    int32 m_VehicleTweakLastModelId;
    float m_TimeStartFOVLO;
    float m_TimeEndFOVLO;
    float m_FOVStartFOVLO;
    CVector m_StartPositionFOVLO;
    float m_FOVTargetFOVLO;
    bool m_bSmoothLerpFOVLO;
    bool m_bInitLockOnCam;
    CCamera();
    virtual ~CCamera();  // vtable 0
    CMatrix &GetMatrix() { return m_cameraMatrix; }
    const CMatrix &GetMatrix() const;
    void SetCamDirectlyBehind(bool bCamBehind)
    {
        m_bCamDirectlyBehind = bCamBehind;
        if (!bCamBehind)
            m_bCamDirectlyInFront = false;
    }
    bool GetCamDirectlyBehind();
    void AvoidTheGeometry(const CVector &TheCamPos, const CVector &TheTargetPos, CVector &ResultantCameraPos,
                          float fFOV);
    bool CanWeBeInIdleMode();
    bool IsItTimeForNewcam(Int32 MovieCamMode, Int32 TimeWhenStarted);
    bool8 Get_Just_Switched_Status();
    Bool8 GetFading();
    bool GetLookingLRBFirstPerson();
    bool GetLookingForwardFirstPerson();
    float GetGaitSway() { return m_fGaitSwayBuffer; }
    void SetGaitSway(float);
    bool TryToStartNewCamMode(Int32 MovieCamMode);
    void DeleteCutSceneCamDataMemory();
    int GetFadingDirection();
    int GetScreenFadeStatus();
    int GetBlurType() { return m_BlurType; }
    int GetMotionBlur();
    int GetLookDirection();
    bool GetArrPosForVehicleType(int eTypeOfVehicle, int &ArrPosResult);
    UInt32 GetCutSceneFinishTime();
    void InitialiseCameraForDebugMode();
    Int8 ShouldPedControlsBeRelative();
    bool GetIsSurfaceTypeSteepHill(int);
    float GetPositionAlongSpline();
    float GetAverageCameraSpeed() { return m_CameraAverageSpeed; }
    float FindCamOrientation();
    float FindCamFOV();
    bool Find3rdPersonCamTargetVector(float fRange, CVector vecGunMuzzle, CVector &vecSource, CVector &vecTarget);
    float Find3rdPersonQuickAimPitch();
    const CMatrix &GetInverseMatrix() const { return m_matInverse; }
    const CMatrix &GetMirrorInverseMatrix() const { return m_matMirrorInverse; }
    const CMatrix &GetViewMatrix() const;
    const CMatrix &GetOldMatrix() const;
    const CVector &GetLeftFrustumNormal() const;
    const CVector &GetRightFrustumNormal() const;
    const CVector &GetBottomFrustumNormal() const;
    const CVector &GetTopFrustumNormal() const;
    const CVector *GetFrustumNormals() const;
    const CVector *GetFrustumWorldNormals() const;
    const CVector *GetFrustumWorldNormals_Mirror() const;
    const float *GetFrustumPlaneOffsets() const;
    const float *GetFrustumPlaneOffsets_Mirror() const;
    bool GetBetaAngleAmendmentForClearView(const CVector &, float, float, const float, float *, float, bool, bool, bool,
                                           bool, bool);
    void GetScreenRect(CRect &rect);
    void DrawBordersForWideScreen();
    float GetCutsceneBarHeight();
    void SetNearClipScript(float NearClipValue);
    void SetPercentAlongCutScene(float Percentage);
    void SetParametersForScriptInterpolation(float PercentageInterToStopMoving, float PercentageInterToCatchUp,
                                             UInt32 TimeForInterPolation);
    void FinishCutscene();
    void LoadPathSplines(u_native fid);
    void RestoreWithJumpCut();
    void Process();
    float CalculateGroundHeight(uint32 nBoundBoxPos);
    void CopyCameraMatrixToRWCam(bool bMirrorCam);
    void CalculateMirroredMatrix(CVector MirrorNormal, float MirrorV, CMatrix *pMat, CMatrix *pResult);
    void SetCameraUpForMirror();
    void RestoreCameraAfterMirror();
    void DealWithMirrorBeforeConstructRenderList(bool bMirrorActive, CVector MirrorNormal, float MirrorV,
                                                 CMatrix *pMatrix);
    void SetToSphereMap(float radius);
    void UpdateViewMatrix() { m_viewMatrix.Update(); }
    void StartCooperativeCamMode();
    void StopCooperativeCamMode();
    void AllowShootingWith2PlayersInCar(bool bArg);
    void StoreValuesDuringInterPol(CVector &TheSource, CVector &TheTarget, CVector &TheUp, float &TheFOV);
    void ResetCamShakeForce() { m_fCamShakeForce = 0.0f; }
    void CamControl();
    void SetWideScreenOn();
    void SetWideScreenOff();
    void ProcessWideScreenOn();
    void StartTransition(Int16 Mode);
    void StartTransitionWhenNotFinishedInter(Int16 Mode);
    void Init();
    void SetRwCamera(RwCamera *pRwCamera);
    void CamShake(float Power, float xCoor, float yCoor, float zCoor);
    void UpdateAimingCoors(const CVector &NewAimingCoors);
    void SetNewPlayerWeaponMode(Int16 Mode, Int16 MinZoom, Int16 MaxZoom);
    void ClearPlayerWeaponMode();
    bool Using1stPersonWeaponMode();
    bool IsTargetingActive();
    bool IsTargetingActive(CPlayerPed *pPlayerPed);
    void UpdateSoundDistances();
    void SetCamPositionForFixedMode(const CVector &CamPosToGoTo, const CVector &UpOffsets);
    void SetCamCutSceneOffSet(const CVector &CamCutSceneOffset);
    void TakeControl(CEntity *NewTarget, Int16 CamMode, Int16 CamSwitchStyle, int WhoIsTakingControl);
    void TakeControlNoEntity(const CVector &TargetCoors, Int16 CamSwitchStyle, int WhoIsTakingControl);
    void TakeControlAttachToEntity(CEntity *NewTarget, CEntity *AttachEntity, CVector &vecOffset, CVector &vecLookAt,
                                   float fTilt, Int16 CamSwitchStyle, int WhoIsTakingControl);
    void TakeControlWithSpline(Int16 CamSwitchStyle);
    void Enable1rstPersonCamCntrlsScript();
    void Enable1rstPersonWeaponsCamera();
    void Restore();
    void SetFadeColour(UInt8 RedFade, UInt8 GreenFade, UInt8 BlueFade);
    void Fade(float FadeOutTime, Int16 OutOrIn);
    void CalculateDerivedValues(bool bMirror, bool bUpdateOrientation);
    void CalculateFrustumPlanes(bool bMirrored);
    void ProcessFade();
    void ProcessMusicFade();
    void SetIgnoreFadingForMusic(bool IgnoreTrueOrFalse) { m_bIgnoreFadingStuffForMusic = IgnoreTrueOrFalse; }
    void Process_Train_Camera_Control();
    void LoadTrainCamNodes(const char *);
    void NoTrainNodeFoundDefaults();
    void SetZoomValueFollowPedScript(Int16 ZoomVal);
    void SetZoomValueCamStringScript(Int16 ZoomVal);
    void RenderMotionBlur();
    void SetMotionBlur(int Red, int Green, int Blue, int blur, int Type);
    void SetMotionBlurAlpha(int blur);
    void SetCameraDirectlyBehindForFollowPed_CamOnAString();
    void SetCameraDirectlyInFrontForFollowPed_CamOnAString();
    void ProcessObbeCinemaCameraPed();
    void ProcessObbeCinemaCameraCar();
    void ProcessObbeCinemaCameraHeli();
    void ProcessObbeCinemaCameraBoat();
    void ProcessObbeCinemaCameraPlane();
    void ProcessObbeCinemaCameraTrain();
    void DontProcessObbeCinemaCamera();
    CVector FindCamFrontVector();
    CVector *GetGameCamPosition();
    operator RwCamera *() { return m_pRwCamera; }
    // explicitly inline: an in-class definition only gets clang's higher inline-hint threshold with the keyword,
    // which the original needed to inline this into IsSphereVisible(posn, radius) twice
    inline bool IsSphereVisible(const CVector &posn, float radius, const CMatrix *pMat)
    {
        CVector vecCentre(posn.x, posn.y, posn.z);
        RwV3dTransformPoints(&vecCentre, &vecCentre, 1, (const RwMatrix *)pMat);
        if (vecCentre.y + radius < CDraw::GetNearClipZ())
            return false;
        if (vecCentre.y - radius > CDraw::GetFarClipZ())
            return false;
        if (vecCentre.x * m_vecFrustumNormals[FRUSTUM_LEFT].x + vecCentre.y * m_vecFrustumNormals[FRUSTUM_LEFT].y >
            radius)
            return false;
        if (vecCentre.x * m_vecFrustumNormals[FRUSTUM_RIGHT].x + vecCentre.y * m_vecFrustumNormals[FRUSTUM_RIGHT].y >
            radius)
            return false;
        if (vecCentre.y * m_vecFrustumNormals[FRUSTUM_BOTTOM].y + vecCentre.z * m_vecFrustumNormals[FRUSTUM_BOTTOM].z >
            radius)
            return false;
        if (vecCentre.y * m_vecFrustumNormals[FRUSTUM_TOP].y + vecCentre.z * m_vecFrustumNormals[FRUSTUM_TOP].z >
            radius)
            return false;
        return true;
    }
    bool IsSphereVisible(const CVector &posn, float radius)
    {
        if (m_sphereMapRadius != 0.0f)
            return (posn - GetPosition()).MagnitudeSqr() < radius * radius + m_sphereMapRadius;
        if (IsSphereVisible(posn, radius, &GetInverseMatrix()))
            return true;
        if (m_bMirrorActive)
            return IsSphereVisible(posn, radius, &GetMirrorInverseMatrix());
        return false;
    }
    bool IsSphereVisible2d(const CVector &, float, const CMatrix *);
    // explicitly inline too: C3dMarkers::Render inlines it
    inline bool IsSphereVisible2d(const CVector &posn, float radius)
    {
        return IsSphereVisible(posn, radius, &m_matInverse);
    }
    int32 GetFadeTimeLeftMS();
protected:
    void UpdateTargetEntity();
public:
    bool CameraColDetAndReact(CVector *pSource, CVector *pVecTargetCoords);
    bool ConeCastCollisionResolve(CVector *pPos, CVector *pLookAt, CVector *pDest, float rad, float minDist,
                                  float *pDist);
    void SetNearClipBasedOnPedCollision(float nearestDist);
    void CameraGenericModeSpecialCases(CPed *pPed);
    void CameraVehicleModeSpecialCases(CVehicle *pVehicle);
    void CameraPedAimModeSpecialCases(CPed *pPed);
    void CameraPedModeSpecialCases(CPed *pPed);
    static void SetCamCollisionVarDataSet(int32 id);
    static void SetColVarsAimWeapon(int32 nAimType);
    static void SetColVarsPed(int32 nType, int32 nPedZoom);
    static void SetColVarsVehicle(int32 nType, int32 nCarZoom);
    bool RayCastForNastyCollisionRightAboveCar(CVector *, CVector *);
    bool IsExtraEntityToIgnore(CEntity *pEntity);
    void HandleCameraMotionForDucking(CPed *pPed, CVector *pSource, CVector *pTarget, bool bIsLookingBehind);
    void HandleCameraMotionForDuckingDuringAim(CPed *pPed, CVector *pSource, CVector *pTarget, bool bIsLookingBehind);
    void ResetDuckingSystem(CPed *pPed);
    bool ConsiderPedAsDucking(CPed *pPed);
    void VectorTrackLinear(CVector *pTo, CVector *pFrom, float time, bool bSetSmoothEnds);
    void ProcessVectorTrackLinear();
    void ProcessVectorTrackLinear(float t);
    bool IsCamTrackScriptRunning() { return (CTimer::GetTimeInMilliseconds() <= m_vectorTrackEndTime); }
    void AddShake(float durationMs, float scaleShake, float twitchFreq, float twitchScale, float dummy);
    void AddShakeSimple(float durationMs, int32 shakeCamId, float degreeOfShake);
    void ProcessShake();
    void ProcessShake(float time);
    bool IsCamShakeScriptRunning();
    void LerpFOV(float from, float to, float time, bool bSetSmoothEnds);
    void ProcessFOVLerp();
    void ProcessFOVLerp(float t);
    bool IsFOVScriptRunning();
    void VectorMoveLinear(CVector *pTo, CVector *pFrom, float time, bool bSetSmoothEnds);
    void ProcessVectorMoveLinear();
    void ProcessVectorMoveLinear(float t);
    bool IsCamMoveScriptRunning() { return (CTimer::GetTimeInMilliseconds() <= m_vectorMoveEndTime); }
    void PersistLookAt(bool bSet) { m_bPersistCamLookAt = bSet; }
    void PersistPosition(bool bSet) { m_bPersistCamPos = bSet; }
    void PersistFOV(bool bSet) { m_bPersistFOV = bSet; }
    void ProcessTestBed();
    void InitialiseScriptableComponents();
    void ProcessScriptedCommands();
    void ForceCinemaCam(bool bSet) { m_bForceCinemaCam = bSet; }
    void InitCameraVehicleTweaks();
    void ApplyVehicleCameraTweaks(CVehicle *pVehicle);
    void ImproveNearClip(CVehicle *pVehicle, CPed *pPed, CVector *pSource, CVector *pTarget);
    float GetRoughDistanceToGround();
    void CameraRunFOVLockOnLerp(CVector *);
    void CameraSetupFOVLockOn(CVector *, CVector *, float, float, bool);
    void ProcessFOVLockOnCam(CVector *, float, float, bool);
    void SetCameraDirectlyBehindForFollowPed_ForAPed_CamOnAString(CPed *pPed);
    void SetCameraDirectlyInFrontForFollowPed_ForAPed_CamOnAString(CPed *pPed);
};

// gCurCamColVars, the camera collision settings in use: the DWARF's anonymous enum (camera.h:1146); the first ten
// are the player's on foot
enum
{
    CAM_COL_VARS_PLAYER_AIM_WEAP_ONFOOT,
    CAM_COL_VARS_PLAYER_AIM_WEAP_ONBIKE,
    CAM_COL_VARS_PLAYER_AIM_WEAP_INCAR,
    CAM_COL_VARS_PLAYER_AIM_WEAP_MELEE,
    CAM_COL_VARS_PLAYER_OUTSIDE_NEAR_RANGE,
    CAM_COL_VARS_PLAYER_OUTSIDE_MED_RANGE,
    CAM_COL_VARS_PLAYER_OUTSIDE_FAR_RANGE,
    CAM_COL_VARS_PLAYER_INSIDE_NEAR_RANGE,
    CAM_COL_VARS_PLAYER_INSIDE_MED_RANGE,
    CAM_COL_VARS_PLAYER_INSIDE_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_CAR_MED_RANGE,
    CAM_COL_VARS_FOLLOW_CAR_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_BIKE_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_BIKE_MED_RANGE,
    CAM_COL_VARS_FOLLOW_BIKE_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_HELI_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_HELI_MED_RANGE,
    CAM_COL_VARS_FOLLOW_HELI_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_PLANE_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_PLANE_MED_RANGE,
    CAM_COL_VARS_FOLLOW_PLANE_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCCAR_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCCAR_MED_RANGE,
    CAM_COL_VARS_FOLLOW_RCCAR_FAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCHELI_NEAR_RANGE,
    CAM_COL_VARS_FOLLOW_RCHELI_MED_RANGE,
    CAM_COL_VARS_FOLLOW_RCHELI_FAR_RANGE,
    CAM_COL_VARS_MAX,
};

struct SCamColVars
{
    float camRad;
    float maxCamRad;
    float camMinDist;
    float distToModClipping;
    float clippingDistance;
    float speedZoomOut;
};

class CHandShaker
{
public:
    CVector ang;
    CVector lim;
    CVector motion;
    CVector vel;
    CVector slow;
    CMatrix resultMat;
    float scaleReactionMin;
    float scaleReactionMax;
    int32 twitchFreq;
    float twitchVel;
    CHandShaker() { SetDefaults(); }
    ~CHandShaker() {}
    void Reset();
    void SetDefaults();
    void Process(float degree);
};

extern CCamera TheCamera;

// defined in Camera.cpp
void CamShakeNoPos(CCamera *pCam, float Power);

// defined in Camera.cpp
extern "C" int32 gbCineyCamProcessedOnFrame;

// defined in Camera.cpp
extern "C" float gPedCylinderWidth;

// defined in Camera.cpp
float GetNearestDistanceOfPedSphereToCameraNearClip(CPed *pPed);

// defined in Camera.cpp
extern "C" float gLastRadiusUsedInCollisionPreventionOfCamera;
