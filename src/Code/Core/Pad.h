#pragma once

#include "Endianness.h"
#include "dma.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"
#include "../../OSWrapper/OS_BASE/OS/OSKeyboard.h"
#include "../../OSWrapper/OS_BASE/OS/OSPointer.h"
#include "../skeleton/skeleton.h"
#include "Timer.h"

// names ours, not the original's (unconfirmed):
#define PAD_BUTTON_PRESSED 255  // a button's value while it's down
#define PAD_STICK_MAX 128  // a stick's value pushed all the way (-PAD_STICK_MAX the other way)
#define PAD_TOUCH_STICK_DEADZONE 64.0f  // a touch stick's offset that starts to count
#define PAD_WALK_STICK_THRESHOLD 50  // a walk stick pushed this far moves the aiming or fighting player

class CAutomobile;
class CControllerState;
class CKeyboardState;
class CMouseControllerState;
class CPad;
class CPed;
class CVector;
class CVector2D;
class CVehicle;

// defined in osw_input.cpp
OSKeyboardKey RsKeyToOSWKey(RsKeyCodes code);
// defined in LIBInput.cpp
int LIB_KeyboardPressed(OSKeyboardKey key);
OSPointerState LIB_KeyboardState(OSKeyboardKey key);

class CMouseControllerState
{
public:
    bool8 m_bLeftButton;
    bool8 m_bRightButton;
    bool8 m_bMiddleButton;
    bool8 m_bWheelMovedUp;
    bool8 m_bWheelMovedDown;
    bool8 m_bMsFirstXButton;
    bool8 m_bMsSecondXButton;
    float m_fWheelMoved;
    RwV2d m_AmountMoved;
    CMouseControllerState();
    void Clear();
    bool CheckForInput();
};

class CMousePointerStateHelper
{
public:
    bool m_bLeftAndRightInverted;
    bool m_bUpAndDownInverted;
    CMousePointerStateHelper() {}
    void Init();
    CMouseControllerState GetMouseSetUp();
    bool GetLeftAndRightInverted();
    bool GetUpAndDownInverted();
    void SetLeftAndRightInverted(bool);
    void SetUpAndDownInverted(bool InvertedOrNot) { m_bUpAndDownInverted = InvertedOrNot; }
};

class CControllerState
{
public:
    int16 LeftStickX;
    int16 LeftStickY;
    int16 RightStickX;
    int16 RightStickY;
    int16 LeftShoulder1;
    int16 LeftShoulder2;
    int16 RightShoulder1;
    int16 RightShoulder2;
    int16 DPadUp;
    int16 DPadDown;
    int16 DPadLeft;
    int16 DPadRight;
    int16 Start;
    int16 Select;
    int16 ButtonSquare;
    int16 ButtonTriangle;
    int16 ButtonCross;
    int16 ButtonCircle;
    int16 ShockButtonL;
    int16 ShockButtonR;
    int16 m_bChatIndicated;
    int16 m_bPedWalk;
    int16 m_bVehicleMouseLook;
    int16 m_bRadioTrackSkip;
    void Clear();
    bool CheckForInput();
};

class CKeyboardState
{
public:
    int16 kFunc[12];
    int16 kAscii[256];
    int16 kESC;
    int16 kINS;
    int16 kDEL;
    int16 kHOME;
    int16 kEND;
    int16 kPGUP;
    int16 kPGDN;
    int16 kUP;
    int16 kDOWN;
    int16 kLEFT;
    int16 kRIGHT;
    int16 kSCROLL_LOCK;
    int16 kPAUSE_BREAK;
    int16 kNUMPAD_NUMLOCK;
    int16 kNUMPAD_DIVIDE;
    int16 kNUMPAD_TIMES;
    int16 kNUMPAD_MINUS;
    int16 kNUMPAD_PLUS;
    int16 kNUMPAD_ENTER;
    int16 kNUMPAD_DOT;
    int16 kNUMPAD_ONE;
    int16 kNUMPAD_TWO;
    int16 kNUMPAD_THREE;
    int16 kNUMPAD_FOUR;
    int16 kNUMPAD_FIVE;
    int16 kNUMPAD_SIX;
    int16 kNUMPAD_SEVEN;
    int16 kNUMPAD_EIGHT;
    int16 kNUMPAD_NINE;
    int16 kNUMPAD_ZERO;
    int16 kBACKSP;
    int16 kTAB;
    int16 kCAPSLK;
    int16 kENTER;
    int16 kLSHIFT;
    int16 kRSHIFT;
    int16 k98_SHIFT;
    int16 kLCTRL;
    int16 kRCTRL;
    int16 kLALT;
    int16 kRALT;
    int16 kLEFT_WINDOW_KEY;
    int16 kRIGHT_WINDOW_KEY;
    int16 kWINDOW_RIGHT_CLICK_KEY;
    void Clear();
};

// CPad::Phase, the DWARF's anonymous enum (Pad.h:35): the PS2 pad's initialisation steps
enum
{
    PAD_PHASE_START,
    PAD_PHASE_GET_INFO,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_2ND_PASS,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK_2ND_PASS,
    PAD_PHASE_FIND_DUALSHOCK_2,
    PAD_PHASE_SET_PRESSURE_SENSITIVE,
    PAD_PHASE_SET_PRESSURE_SENSITIVE_CHECK,
    PAD_PHASE_SET_VIBRATION,
    PAD_PHASE_GET_FINAL_STATE,
    PAD_PHASE_END,
};

class CPad
{
public:
    static float m_fLastCarCheatScroll;
    static float m_fLastMissionSkipScroll;
    static float m_fLastCheatScroll;
    CControllerState NewState;
    CControllerState OldState;
    int currentPadId;
    int16 SteeringLeftRightBuffer[10];
    Int32 DrunkDrivingBufferUsed;
    CControllerState PCTempKeyState;
    CControllerState PCTempJoyState;
    CControllerState PCTempMouseState;
    static CKeyboardState NewKeyState;
    static CKeyboardState OldKeyState;
    static CKeyboardState TempKeyState;
    static CMouseControllerState PCTempMouseControllerState;
    static CMouseControllerState NewMouseControllerState;
    static CMouseControllerState OldMouseControllerState;
    static CVector2D vecMouseDelta;
    static CVector2D vecLastMouse;
    UInt8 Phase;
    Int16 ShakeDur;
    UInt16 DisablePlayerControls;
    UInt8 ShakeFreq;
    UInt8 JustOutOfFrontEnd;
    float fCruisingSpeed;
    Bool8 bRhythm;
    Bool8 bWheelie;
    Bool8 bStoppie;
    Bool8 bApplyGas;
    Bool8 bApplyBrake;
    Bool8 bLaneCorrection;
    Bool8 bUsingDebugCamera;
    Bool8 bUsingDebugPlayerFreeze;
    Bool8 bHasCheated;
    Bool8 bDisableForbiddenTerr;
    Bool8 bStopRhythmSprites;
    Bool8 bDoorsLocked;
    Bool8 bRegainControl;
    float fBikeStickY;
    Bool8 bApplyBrakes;
    Bool8 bDisablePlayerEnterCar;
    Bool8 bDisablePlayerDuck;
    Bool8 bDisablePlayerFireWeapon;
    Bool8 bDisablePlayerFireWeaponWithL1;
    Bool8 bDisablePlayerCycleWeapon;
    Bool8 bDisablePlayerJump;
    Bool8 bDisablePlayerDisplayVitalStats;
    UInt32 LastTimeTouched;
    int32 AverageWeapon;
    int32 AverageEntries;
    UInt32 NoShakeBeforeThis;
    UInt8 NoShakeFreq;
    Bool8 bHasJetPack;
    Bool8 bRocketLocked;
    Bool8 bTrainPassenger;
    Bool8 bSavedForTrain;
    Bool8 bSetSteeringMode;
    Bool8 bSetTouchLayout;
    float m_fAccelX;
    float m_fAccelY;
    float m_fAccelZ;
    static bool8 m_bMapPadOneToPadTwo;
    static bool8 m_bDebugCamPCOn;
    static bool8 bSniperAimWithRightStick;
    static bool8 bSniperAllowMovement;
    CControllerState ReconcileTwoControllersInput(const CControllerState &From1rstController,
                                                  const CControllerState &From2ndController);
    static void ClearKeyBoardHistory();
    bool GetEscapeJustDown();
    bool GetReturnJustDown() { return LIB_KeyboardPressed(KK_ENTER); }
    bool GetReturnJustUp() { return LIB_KeyboardState(KK_ENTER) == OSPS_ButtonReleased; }
    bool GetBackspaceJustDown() { return LIB_KeyboardPressed(KK_BACKSPACE); }
    bool GetFunctionKeyJustDown(int FunctionKeyNumOneLess)
    {
        return LIB_KeyboardPressed((OSKeyboardKey)(KK_F1 + FunctionKeyNumOneLess));
    }
    bool GetUpArrowJustDown() { return LIB_KeyboardPressed(KK_ARROWUP); }
    bool GetDownArrowJustDown() { return LIB_KeyboardPressed(KK_ARROWDOWN); }
    bool GetLeftArrowJustDown() { return LIB_KeyboardPressed(KK_ARROWLEFT); }
    bool GetRightArrowJustDown() { return LIB_KeyboardPressed(KK_ARROWRIGHT); }
    bool GetLeftArrowJustUp();
    bool GetRightArrowJustUp();
    bool GetAltJustDown() { return LIB_KeyboardPressed(KK_LEFTALT) || LIB_KeyboardPressed(KK_RIGHTALT); }
    bool GetTabJustDown() { return LIB_KeyboardPressed(KK_TAB); }
    bool GetKeyJustDown(char key)
    {
        OSKeyboardKey osKey = RsKeyToOSWKey((RsKeyCodes)key);
        if (osKey == KK_MAX)
            return false;
        return LIB_KeyboardPressed(osKey);
    }
    bool GetLeftArrow();
    CPad();
    ~CPad();
    static void Initialise();
    static CPad *GetPad(int32 nPadNumber);
    static void UpdatePads();
    static void FixPadsAfterSave();
    static void StopPadsShaking();
    static char *EditString(char *pString, Int32 MaxStringLength);
    static RwInt32 *EditCodesForControls(RwInt32 *pRwKeyCode, Int32 MaxCodeLength);
    static void SetMapPadOneToPadTwo(bool OnOrOff) { m_bMapPadOneToPadTwo = OnOrOff; }
    static void SetDebugCamPC(bool OnOrOff) { m_bDebugCamPCOn = OnOrOff; }
    static bool GetMapPadOneToPadTwo() { return m_bMapPadOneToPadTwo; }
    static bool GetDebugCamPCOn();
    static void CheckPointSave();
    void Update(Int16 PadNum);
    void StopShaking(Int16 PadNum);
    void Clear(bool bOkToClearTheDisableFlag, bool bReinit);
    UInt32 InputHowLongAgo() { return CTimer::GetTimeInMilliseconds() - LastTimeTouched; }
    void SetInputOccured() { LastTimeTouched = CTimer::GetTimeInMilliseconds(); }
    void SetDrunkInputDelay(Int32 FrameDelay);
    void StartShake(Int16 Duration, UInt8 Frequency, UInt32 DelayAfterThisOne);
    void StartShake_Distance(Int16 Duration, UInt8 Frequency, float X, float Y, float Z);
    void ProcessPCSpecificStuff();
    void ProcessWheelie(float fSpeed);
    void ProcessStoppie();
    int16 GetLeftStickX() { return NewState.LeftStickX; }
    int16 GetLeftStickY() { return NewState.LeftStickY; }
    int16 GetRightStickX() { return NewState.RightStickX; }
    int16 GetRightStickY() { return NewState.RightStickY; }
    int16 GetLeftShoulder1() { return NewState.LeftShoulder1; }
    int16 GetLeftShoulder2() { return NewState.LeftShoulder2; }
    int16 GetRightShoulder1() { return NewState.RightShoulder1; }
    int16 GetRightShoulder2() { return NewState.RightShoulder2; }
    int32 GetDPadUp() { return NewState.DPadUp; }
    int32 GetDPadDown() { return NewState.DPadDown; }
    int32 GetDPadLeft() { return NewState.DPadLeft; }
    int32 GetDPadRight() { return NewState.DPadRight; }
    int32 GetStart() { return NewState.Start; }
    int32 GetSelect() { return NewState.Select; }
    int32 GetButtonSquare() { return NewState.ButtonSquare; }
    int32 GetButtonTriangle() { return NewState.ButtonTriangle; }
    int32 GetButtonCross() { return NewState.ButtonCross; }
    int32 GetButtonCircle() { return NewState.ButtonCircle; }
    int32 GetShockButtonL() { return NewState.ShockButtonL; }
    int32 GetShockButtonR() { return NewState.ShockButtonR; }
    bool StartButtonJustDown();
    bool StartButtonJustUp();
    bool LeftStickXJustActivated();
    bool LeftStickYJustActivated();
    bool RightStickXJustActivated();
    bool RightStickYJustActivated();
    bool LeftShoulder1Down();
    bool RightShoulder1Down();
    bool LeftShoulder1JustDown() { return NewState.LeftShoulder1 && !OldState.LeftShoulder1; }
    bool LeftShoulder1JustUp();
    bool LeftShoulder2JustDown();
    bool LeftShoulder2JustUp();
    bool RightShoulder1JustDown() { return NewState.RightShoulder1 && !OldState.RightShoulder1; }
    bool RightShoulder1JustUp();
    bool RightShoulder2JustDown() { return !!(NewState.RightShoulder2 && !OldState.RightShoulder2); }
    bool RightShoulder2JustUp();
    bool DPadUpJustDown() { return NewState.DPadUp && !OldState.DPadUp; }
    bool DPadUpJustUp();
    bool DPadDownJustDown()
    {
        if (NewState.DPadDown && !OldState.DPadDown)
            return true;
        return false;
    }
    bool DPadDownJustUp();
    bool DPadLeftJustDown() { return NewState.DPadLeft && !OldState.DPadLeft; }
    bool DPadLeftJustUp();
    bool DPadRightJustDown() { return NewState.DPadRight && !OldState.DPadRight; }
    bool DPadRightJustUp();
    bool DPadUpDown();
    bool DPadDownDown();
    bool DPadLeftDown() { return NewState.DPadLeft != 0; }
    bool DPadRightDown() { return NewState.DPadRight != 0; }
    bool StartJustDown();
    bool StartJustUp();
    bool SelectJustDown();
    bool SelectJustUp();
    bool ButtonSquareJustDown();
    bool ButtonSquareJustUp();
    bool ButtonTriangleJustDown() { return NewState.ButtonTriangle && !OldState.ButtonTriangle; }
    bool ButtonTriangleJustUp();
    bool ButtonCrossJustDown() { return NewState.ButtonCross && !OldState.ButtonCross; }
    bool ButtonCrossJustUp() { return !NewState.ButtonCross && OldState.ButtonCross; }
    bool ButtonCircleJustDown();
    bool ButtonCircleJustUp();
    bool ShockButtonLJustDown() { return !!(NewState.ShockButtonL && !OldState.ShockButtonL); }
    bool ShockButtonLJustUp();
    bool ShockButtonRJustDown();
    bool ShockButtonRJustUp();
    bool ChatIndicatedJustUp();
    bool ChatIndicatedJustDown();
    bool GetPedWalk() { return NewState.m_bPedWalk != 0; }
    bool PedWalkJustDown();
    bool GetRadioTrackSkip();
    bool RadioTrackSkipJustDown();
    bool GetVehicleMouseLook();
    bool VehicleMouseLookJustDown();
    UInt32 GetButtonJustDown();
    UInt32 GetButtonJustUp();
    bool8 GetLeftMouseButtonOn() { return NewMouseControllerState.m_bLeftButton; }
    bool8 GetRightMouseButtonOn() { return NewMouseControllerState.m_bRightButton; }
    bool8 GetFirstXButtonMouseButtonOn();
    bool8 GetSecondXButtonMouseButtonOn();
    bool8 GetMsWheelBackward();
    bool8 GetMsWheelForward();
    float GetAmountWheelMoved() { return NewMouseControllerState.m_fWheelMoved; }
    bool8 GetLeftMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bLeftButton && !OldMouseControllerState.m_bLeftButton;
    }
    bool8 GetLeftMouseButtonJustUp()
    {
        return !NewMouseControllerState.m_bLeftButton && OldMouseControllerState.m_bLeftButton;
    }
    bool8 GetRightMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bRightButton && !OldMouseControllerState.m_bRightButton;
    }
    bool8 GetRightMouseButtonJustUp();
    bool8 GetMiddleMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMiddleButton && !OldMouseControllerState.m_bMiddleButton;
    }
    bool8 GetMiddleMouseButtonJustUp();
    bool8 GetMouseWheelForwardJustDown()
    {
        return NewMouseControllerState.m_bWheelMovedUp && !OldMouseControllerState.m_bWheelMovedUp;
    }
    bool8 GetMouseWheelForwardJustUp();
    bool8 GetMouseWheelBackwardJustDown()
    {
        return NewMouseControllerState.m_bWheelMovedDown && !OldMouseControllerState.m_bWheelMovedDown;
    }
    bool8 GetMouseWheelBackwardJustUp();
    bool8 GetFirstXButtonMouseButtonJustUp();
    bool8 GetFirstXButtonMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMsFirstXButton && !OldMouseControllerState.m_bMsFirstXButton;
    }
    bool8 GetSecondXButtonMouseButtonJustUp();
    bool8 GetSecondXButtonMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMsSecondXButton && !OldMouseControllerState.m_bMsSecondXButton;
    }
    RwV2d GetAmountMouseMoved() { return NewMouseControllerState.m_AmountMoved; }
    void ClearMouseHistory();
    void UpdateMouse();
    bool IsFlyingRCVehicle();
    int32 GetSteeringMode();
    int16 GetSteeringLeftRight();
    int16 GetSteeringUpDown();
    int16 GetCarGunLeftRight(bool bCheckHydraulics, bool bPoop);
    int16 GetCarGunUpDown(bool bCheckHydraulics, CAutomobile *pAutomobile, float fLimit, bool bPoop);
    int16 GetPedWalkLeftRight();
    int16 GetPedWalkUpDown();
    bool GetLookLeft(bool bCheckWidget);
    bool GetLookRight(bool bCheckWidget);
    bool GetTurretLeft();
    bool GetTurretRight();
    bool GetLookBehindForCar();
    bool GetLookBehindForPed();
    bool GetJetpackHover();
    bool GetHorn(bool bEnableTouch);
    bool HornJustDown();
    bool GetHydraulicJump();
    int16 GetNitroFired();
    int16 GetCarGunFired(bool bCanShootFwd, bool bAir);
    int16 CarGunJustDown();
    bool FlareJustDown();
    int16 CraneReleaseJustDown();
    bool UseBomb();
    bool UseRocket();
    int16 GetHandBrake();
    int16 GetBrake();
    bool GetExitVehicle();
    bool ExitVehicleJustDown(bool bCheckTouch, CVehicle *pVehicle, bool bEntering, const CVector &vecVehicle);
    bool DropItemJustDown();
    Int32 GetWeapon(CPed *pPed, bool bShoulderPossible);
    bool WeaponJustDown(CPed *pPed, bool bShoulderPossible, bool bEnableTouch);
    Int8 GetMeleeAttack();
    Int8 MeleeAttackJustDown();
    bool GetBlock();
    Bool8 LaneCorrection();
    Bool8 GetWheelie();
    Bool8 GetStoppie();
    int16 GetAccelerate();
    bool GetAccelerateJustDown();
    bool CycleCameraModeDownJustDown();
    bool NextStationJustUp();
    bool LastStationJustUp();
    bool CycleWeaponLeftJustDown();
    bool CycleWeaponRightJustDown();
    int GetEnterTargeting();
    bool GetExitTargeting();
    static int WeaponUsesAttackButton(CPed *pPlayerPed);
    static bool WeaponUsesTargetingButton();
    static bool WillBulletHitSomething(CPed *pPed);
    bool GetTarget(bool bCheckWidget);
    bool GetDuck();
    bool DuckJustDown(CPed *pPed);
    bool GetAutoClimb();
    bool GetAbortClimb();
    bool GetJump();
    bool GetBunnyHopDown();
    bool GetBunnyHop();
    bool DiveJustDown();
    bool JumpJustDown();
    bool SwimJumpJustDown();
    bool GetSprint(int nSprintType);
    bool SprintJustDown();
    bool ShiftTargetLeftJustDown();
    bool ShiftTargetRightJustDown();
    int16 GetDisplayVitalStats(CPed *pPed);
    int16 GetDisplayScreenRecord();
    void GetLeftAnalogue(CVector2D *pVecOut);
    void GetRightAnalogue(CVector2D *pVecOut);
    bool CollectPickupJustDown();
    bool GetForceCameraBehindPlayer();
    bool SniperZoomIn();
    bool SniperZoomOut();
    Int16 CinemaCamera();
    Int16 LookAroundLeftRight();
    Int16 LookAroundUpDown();
    float AimWeaponLeftRight(CPed *pPed, bool *pbTouchInputX);
    Int16 AimWeaponUpDown(CPed *pPed, bool *pbTouchInputY);
    CVector2D GetFreeAimAssistance(CPed *pPlayerPed);
    static void DebugFreeAim();
    bool ConversationYesJustDown();
    bool ConversationNoJustDown();
    bool GetGroupControlForward(bool bCheckWidget, bool bCheckAlt);
    bool GetGroupControlBack(bool bCheckWidget, bool bCheckAlt);
    bool GroupControlForwardJustDown(bool bCheckWidget);
    bool GroupControlBackJustDown(bool bCheckWidget);
    bool IsDisabled() { return DisablePlayerControls != 0 ? true : false; }
    void DisableControlsCamera();
    void EnableControlsCamera() { DisablePlayerControls &= ~0x1; }
    void DisableControlsCranes();
    void EnableControlsCranes();
    void DisableControlsGarages() { DisablePlayerControls |= 0x4; }
    void EnableControlsGarages() { DisablePlayerControls &= ~0x4; }
    void DisableControlsPedCode() { DisablePlayerControls |= 0x8; }
    void EnableControlsPedCode() { DisablePlayerControls &= ~0x8; }
    void DisableControlsFadeOut();
    void EnableControlsFadeOut();
    // the body is from its inlined copy (CPlayerInfo::MakePlayerSafe)
    void DisableControlsScript() { DisablePlayerControls |= 0x20; }
    void EnableControlsScript() { DisablePlayerControls &= ~0x20; }
    void DisableControlsPhones() { DisablePlayerControls |= 0x40; }
    void EnableControlsPhones() { DisablePlayerControls &= ~0x40; }
    void DisableControlsCutscenes() { DisablePlayerControls |= 0x80; }
    void EnableControlsCutscenes() { DisablePlayerControls &= ~0x80; }
    void DisableControlsShortCut();
    void EnableControlsShortCut() { DisablePlayerControls &= ~0x100; }
    static bool UpdatePadsTillStable();
};

// defined in Frontend.cpp
extern CMousePointerStateHelper MousePointerStateHelper;

// defined in Pad.cpp
extern CPad Pads[];
