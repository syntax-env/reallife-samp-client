// CHID::IsPressed is called with one argument on lines 2269-2270 (the columns), so the original header likely
// declares `float *pfValueOut = NULL`; our header has no default, so the calls pass NULL.
#include "Pad.h"
#include "Camera.h"
#include "Timer.h"
#include "controllerconfig.h"
#include "../Animation/CutsceneMgr.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/HIDJoystick.h"
#include "../FrontEnd/WidgetButtonEnterCar.h"
#include "../FrontEnd/WidgetButtonHydraulics.h"
#include "../FrontEnd/MobileMenu.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/Widget.h"
#include "../FrontEnd/WidgetRegionFlick.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../skeleton/skeleton.h"
#include "Haptics.h"
#include "Physical.h"
#include "Stats.h"
#include "Wanted.h"
#include "World.h"
#include "../Control/carctrl.h"
#include "../Control/gangwars.h"
#include "../Control/script.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/WidgetHelpText.h"
#include "../FrontEnd/WidgetPlayerInfo.h"
#include "../FrontEnd/WidgetRegionLook.h"
#include "../FrontEnd/WidgetRegionMove.h"
#include "../FrontEnd/WidgetRegionResponse.h"
#include "ropes.h"
#include "player.h"
#include "../Vehicles/Planes.h"
#include "../Collision/ColPoint.h"
#include "../FrontEnd/WidgetRegionSteeringSelection.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Weapons/WeaponInfo.h"
#include "../Renderer/Sprite.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/handlingMgr.h"
#include "../Task/TaskManager.h"
#include "../Task/TaskTypes.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"
#include <string.h>
#include "ModelIds.h"

#define MAX_PADS 2

// defined in osw_input.cpp
void CapturePad(unsigned int nPad);
// defined in OSPointer.cpp
void OS_PointerLock(bool bLock);
// defined in OSGamepad.cpp
void OS_GamepadAccelerometer(float *pX, float *pY, float *pZ);
// defined in MobileMenuImpl.cpp
void Menu_SaveSettings();
// defined in GameState.cpp
bool SaveGameForPause(eSaveTypes state, char *Scriptname);
extern "C" int AllowMissionReplay;

extern MobileMenu gMobileMenu;

int currentActivePadID;
bool8 CPad::m_bMapPadOneToPadTwo;
bool8 CPad::m_bDebugCamPCOn;
bool8 CPad::bSniperAllowMovement;
bool8 CPad::bSniperAimWithRightStick = true;
CVector2D CPad::vecMouseDelta(0.0f, 0.0f);
CVector2D CPad::vecLastMouse(0.0f, 0.0f);
CMouseControllerState CPad::PCTempMouseControllerState;
CMouseControllerState CPad::NewMouseControllerState;
CMouseControllerState CPad::OldMouseControllerState;
CPad Pads[MAX_PADS];

inline CPad::CPad()
{
    Clear(true, true);
}

inline CPad::~CPad()
{
}

void CPad::Initialise()
{
    for (Int32 C = 0; C < MAX_PADS; C++)
    {
        Pads[C].Clear(true, true);
        Pads[C].currentPadId = C;
    }

    SetMapPadOneToPadTwo(false);
    SetDebugCamPC(false);
}

void CControllerState::Clear()
{
    LeftStickX = 0;
    LeftStickY = 0;
    RightStickX = 0;
    RightStickY = 0;
    LeftShoulder1 = 0;
    LeftShoulder2 = 0;
    RightShoulder1 = 0;
    RightShoulder2 = 0;
    DPadUp = 0;
    DPadDown = 0;
    DPadLeft = 0;
    DPadRight = 0;
    Start = 0;
    Select = 0;
    ButtonSquare = 0;
    ButtonTriangle = 0;
    ButtonCross = 0;
    ButtonCircle = 0;
    ShockButtonL = 0;
    ShockButtonR = 0;
    m_bChatIndicated = 0;
    m_bPedWalk = 0;
    m_bVehicleMouseLook = 0;
    m_bRadioTrackSkip = 0;
}

bool CControllerState::CheckForInput()
{
    // an if over six lines (the arm64 line table: 206-211, the function ends at 214)
    // clang-format off
    if (RightStickX || RightStickY || LeftStickX || LeftStickY ||
        DPadUp || DPadDown || DPadLeft || DPadRight ||
        ButtonTriangle || ButtonCross || ButtonCircle || ButtonSquare ||
        Start || Select ||
        LeftShoulder1 || LeftShoulder2 || RightShoulder1 || RightShoulder2 ||
        ShockButtonL || ShockButtonR)
        return true;
    // clang-format on
    return false;
}

void CKeyboardState::Clear()
{
    int16 i;

    for (i = 0; i < 12; i++)
        kFunc[i] = 0;
    for (i = 0; i < 256; i++)
        kAscii[i] = 0;
    kESC = 0;
    kINS = 0;
    kDEL = 0;
    kHOME = 0;
    kEND = 0;
    kPGUP = 0;
    kPGDN = 0;
    kUP = 0;
    kDOWN = 0;
    kLEFT = 0;
    kRIGHT = 0;
    kSCROLL_LOCK = 0;
    kPAUSE_BREAK = 0;
    kNUMPAD_NUMLOCK = 0;
    kNUMPAD_DIVIDE = 0;
    kNUMPAD_TIMES = 0;
    kNUMPAD_MINUS = 0;
    kNUMPAD_PLUS = 0;
    kNUMPAD_DOT = 0;
    kNUMPAD_ONE = 0;
    kNUMPAD_TWO = 0;
    kNUMPAD_THREE = 0;
    kNUMPAD_FOUR = 0;
    kNUMPAD_FIVE = 0;
    kNUMPAD_SIX = 0;
    kNUMPAD_SEVEN = 0;
    kNUMPAD_EIGHT = 0;
    kNUMPAD_NINE = 0;
    kNUMPAD_ZERO = 0;
    kBACKSP = 0;
    kTAB = 0;
    kCAPSLK = 0;
    kENTER = 0;
    kLSHIFT = 0;
    kRSHIFT = 0;
    k98_SHIFT = 0;
    kLCTRL = 0;
    kRCTRL = 0;
    kLALT = 0;
    kRALT = 0;
    kLEFT_WINDOW_KEY = 0;
    kRIGHT_WINDOW_KEY = 0;
    kWINDOW_RIGHT_CLICK_KEY = 0;
}

void CPad::ClearKeyBoardHistory()
{
}

void CPad::Clear(bool bOkToClearTheDisableFlag, bool bReinit)
{
    NewState.Clear();
    OldState.Clear();
    PCTempKeyState.Clear();
    PCTempJoyState.Clear();
    PCTempMouseState.Clear();

    NewMouseControllerState.Clear();
    OldMouseControllerState.Clear();
    PCTempMouseControllerState.Clear();

    if (bReinit)
        Phase = PAD_PHASE_START;

    ShakeFreq = 0;
    ShakeDur = 0;

    for (Int32 C = 0; C < 10; C++)
        SteeringLeftRightBuffer[C] = 0;
    DrunkDrivingBufferUsed = 0;

    if (bOkToClearTheDisableFlag)
    {
        DisablePlayerControls = 0;
        bDisablePlayerEnterCar = bDisablePlayerDuck = bDisablePlayerFireWeapon = bDisablePlayerFireWeaponWithL1 =
            bDisablePlayerCycleWeapon = bDisablePlayerJump = bDisablePlayerDisplayVitalStats = false;
    }

    JustOutOfFrontEnd = 0;
    fCruisingSpeed = 0.0f;
    bRhythm = false;
    bWheelie = false;
    bStoppie = false;
    bApplyGas = false;
    bApplyBrakes = false;
    bLaneCorrection = false;
    bUsingDebugCamera = false;
    bUsingDebugPlayerFreeze = false;
    bStopRhythmSprites = false;
    fBikeStickY = 0.0f;

    if (!bReinit)
    {
        // separate statements (columns 15 and 16 at lines 329-330); arm64 merges each pair of adjacent flags into one
        // store, placed where the pair's later flag is set: bRegainControl before bDisableForbiddenTerr (unconfirmed:
        // both merged) puts bHasCheated's pair first on arm64 and bDoorsLocked's first on armv7, as in the originals
        bHasCheated = false;
        bDoorsLocked = false;
        bRegainControl = false;
        bDisableForbiddenTerr = false;
        bHasJetPack = false;
        bRocketLocked = false;
        bTrainPassenger = false;
        bSavedForTrain = false;
    }

    SetInputOccured();
    LastTimeTouched = 0;
    AverageWeapon = 0;
    AverageEntries = 0;
    NoShakeBeforeThis = 0;
    NoShakeFreq = 0;

    bSetSteeringMode = false;
    bSetTouchLayout = false;
    m_fAccelX = m_fAccelY = 0.0f;
    m_fAccelZ = 0.0f;
}

void CPad::ClearMouseHistory()
{
    PCTempMouseControllerState.Clear();
    NewMouseControllerState.Clear();
    OldMouseControllerState.Clear();
}

CMouseControllerState::CMouseControllerState()
{
    // not Clear(): the DWARF has no inlined call here, and the line table puts the flags' (merged) stores on one
    // line, 379, four lines before the floats'. A chain fits both, on both builds; the column (379:16, the first `=`,
    // where ours gets the sixth's) leaves the exact spelling unconfirmed
    m_bLeftButton = m_bRightButton = m_bMiddleButton = m_bWheelMovedUp = m_bWheelMovedDown = m_bMsFirstXButton =
        m_bMsSecondXButton = false;

    m_fWheelMoved = 0.0f;
    m_AmountMoved.x = 0.0f;
    m_AmountMoved.y = 0.0f;
}

void CMouseControllerState::Clear()
{
    m_bLeftButton = false;
    m_bRightButton = false;
    m_bMiddleButton = false;
    m_bWheelMovedUp = false;
    m_bWheelMovedDown = false;
    m_bMsFirstXButton = false;
    m_bMsSecondXButton = false;
}

bool CMouseControllerState::CheckForInput()
{
    return m_bLeftButton || m_bRightButton || m_bMiddleButton || m_bWheelMovedUp || m_bWheelMovedDown ||
           m_bMsFirstXButton || m_bMsSecondXButton || m_AmountMoved.x != 0.0f || m_AmountMoved.y != 0.0f;
}

CMouseControllerState CMousePointerStateHelper::GetMouseSetUp()
{
    CMouseControllerState MouseStuffSupported;
    return MouseStuffSupported;
}

bool IsPointerDown(uint32 deviceIdx, uint32 buttonIdx)
{
    OSPointerState state = LIB_PointerGetButton(deviceIdx, buttonIdx);
    return state == OSPS_ButtonPressed || state == OSPS_ButtonDown;
}

void CPad::UpdateMouse()
{
    // locals the DWARF lists with constant values (lines 472-473 and 541-542, around code this build leaves out):
    // nothing here uses them
    bool ClearMouseWheelUp = false;
    bool ClearMouseWheelDown = false;
    int HorizontalSign = 1;
    int VerticalSign = 1;

    PCTempMouseControllerState.Clear();
    PCTempMouseControllerState.m_AmountMoved.x = vecMouseDelta.x;
    PCTempMouseControllerState.m_AmountMoved.y = vecMouseDelta.y;
    PCTempMouseControllerState.m_bLeftButton = IsPointerDown(0, 0) || IsPointerDown(1, 0);
    PCTempMouseControllerState.m_bRightButton = IsPointerDown(0, 1);
    PCTempMouseControllerState.m_bMiddleButton = IsPointerDown(0, 2);
    PCTempMouseControllerState.m_bMsFirstXButton = false;
    PCTempMouseControllerState.m_bMsSecondXButton = false;
    PCTempMouseControllerState.m_fWheelMoved = 0.0f;

    OldMouseControllerState = NewMouseControllerState;
    NewMouseControllerState = PCTempMouseControllerState;

    if (NewMouseControllerState.CheckForInput())
        SetInputOccured();
}

CControllerState CPad::ReconcileTwoControllersInput(const CControllerState &From1rstController,
                                                    const CControllerState &From2ndController)
{
    static CControllerState ReconState;

    ReconState.Clear();

    if (From1rstController.LeftShoulder1 || From2ndController.LeftShoulder1)
        ReconState.LeftShoulder1 = PAD_BUTTON_PRESSED;
    if (From1rstController.LeftShoulder2 || From2ndController.LeftShoulder2)
        ReconState.LeftShoulder2 = PAD_BUTTON_PRESSED;
    if (From1rstController.RightShoulder1 || From2ndController.RightShoulder1)
        ReconState.RightShoulder1 = PAD_BUTTON_PRESSED;
    if (From1rstController.RightShoulder2 || From2ndController.RightShoulder2)
        ReconState.RightShoulder2 = PAD_BUTTON_PRESSED;
    if (From1rstController.Start || From2ndController.Start)
        ReconState.Start = PAD_BUTTON_PRESSED;
    if (From1rstController.Select || From2ndController.Select)
        ReconState.Select = PAD_BUTTON_PRESSED;
    if (From1rstController.ButtonSquare || From2ndController.ButtonSquare)
        ReconState.ButtonSquare = PAD_BUTTON_PRESSED;
    if (From1rstController.ButtonTriangle || From2ndController.ButtonTriangle)
        ReconState.ButtonTriangle = PAD_BUTTON_PRESSED;
    if (From1rstController.ButtonCross || From2ndController.ButtonCross)
        ReconState.ButtonCross = PAD_BUTTON_PRESSED;
    if (From1rstController.ButtonCircle || From2ndController.ButtonCircle)
        ReconState.ButtonCircle = PAD_BUTTON_PRESSED;
    if (From1rstController.ShockButtonL || From2ndController.ShockButtonL)
        ReconState.ShockButtonL = PAD_BUTTON_PRESSED;
    if (From1rstController.ShockButtonR || From2ndController.ShockButtonR)
        ReconState.ShockButtonR = PAD_BUTTON_PRESSED;
    if (From1rstController.m_bChatIndicated || From2ndController.m_bChatIndicated)
        ReconState.m_bChatIndicated = PAD_BUTTON_PRESSED;
    if (From1rstController.m_bPedWalk || From2ndController.m_bPedWalk)
        ReconState.m_bPedWalk = PAD_BUTTON_PRESSED;
    if (From1rstController.m_bRadioTrackSkip || From2ndController.m_bRadioTrackSkip)
        ReconState.m_bRadioTrackSkip = PAD_BUTTON_PRESSED;
    if (From1rstController.m_bVehicleMouseLook || From2ndController.m_bVehicleMouseLook)
        ReconState.m_bVehicleMouseLook = PAD_BUTTON_PRESSED;

    if (From1rstController.LeftStickX >= 0 && From2ndController.LeftStickX >= 0)
        ReconState.LeftStickX = MAX(From1rstController.LeftStickX, From2ndController.LeftStickX);
    if (From1rstController.LeftStickX <= 0 && From2ndController.LeftStickX <= 0)
        ReconState.LeftStickX = MIN(From1rstController.LeftStickX, From2ndController.LeftStickX);
    if (From1rstController.LeftStickY >= 0 && From2ndController.LeftStickY >= 0)
        ReconState.LeftStickY = MAX(From1rstController.LeftStickY, From2ndController.LeftStickY);
    if (From1rstController.LeftStickY <= 0 && From2ndController.LeftStickY <= 0)
        ReconState.LeftStickY = MIN(From1rstController.LeftStickY, From2ndController.LeftStickY);

    if ((From1rstController.LeftStickX > 0 && From2ndController.LeftStickX < 0) ||
        (From1rstController.LeftStickX < 0 && From2ndController.LeftStickX > 0))
        ReconState.LeftStickX = 0;
    if ((From1rstController.LeftStickY > 0 && From2ndController.LeftStickY < 0) ||
        (From1rstController.LeftStickY < 0 && From2ndController.LeftStickY > 0))
        ReconState.LeftStickY = 0;

    if (From1rstController.RightStickX >= 0 && From2ndController.RightStickX >= 0)
        ReconState.RightStickX = MAX(From1rstController.RightStickX, From2ndController.RightStickX);
    if (From1rstController.RightStickX <= 0 && From2ndController.RightStickX <= 0)
        ReconState.RightStickX = MIN(From1rstController.RightStickX, From2ndController.RightStickX);
    if (From1rstController.RightStickY >= 0 && From2ndController.RightStickY >= 0)
        ReconState.RightStickY = MAX(From1rstController.RightStickY, From2ndController.RightStickY);
    if (From1rstController.RightStickY <= 0 && From2ndController.RightStickY <= 0)
        ReconState.RightStickY = MIN(From1rstController.RightStickY, From2ndController.RightStickY);

    if ((From1rstController.RightStickX > 0 && From2ndController.RightStickX < 0) ||
        (From1rstController.RightStickX < 0 && From2ndController.RightStickX > 0))
        ReconState.RightStickX = 0;
    if ((From1rstController.RightStickY > 0 && From2ndController.RightStickY < 0) ||
        (From1rstController.RightStickY < 0 && From2ndController.RightStickY > 0))
        ReconState.RightStickY = 0;

    if (From1rstController.DPadUp || From2ndController.DPadUp)
        ReconState.DPadUp = PAD_BUTTON_PRESSED;
    if (From1rstController.DPadDown || From2ndController.DPadDown)
        ReconState.DPadDown = PAD_BUTTON_PRESSED;
    if (From1rstController.DPadLeft || From2ndController.DPadLeft)
        ReconState.DPadLeft = PAD_BUTTON_PRESSED;
    if (From1rstController.DPadRight || From2ndController.DPadRight)
        ReconState.DPadRight = PAD_BUTTON_PRESSED;

    if ((ReconState.DPadUp || ReconState.LeftStickY < 0) && (ReconState.DPadDown || ReconState.LeftStickY > 0))
    {
        ReconState.DPadUp = 0;
        ReconState.DPadDown = 0;
        ReconState.LeftStickY = 0;
    }
    if ((ReconState.DPadLeft || ReconState.LeftStickX < 0) && (ReconState.DPadRight || ReconState.LeftStickX > 0))
    {
        ReconState.DPadLeft = 0;
        ReconState.DPadRight = 0;
        ReconState.LeftStickX = 0;
    }

    return ReconState;
}

void CPad::SetDrunkInputDelay(Int32 FrameDelay)
{
    DrunkDrivingBufferUsed = FrameDelay;
}

void CPad::StartShake(Int16 Duration, UInt8 Frequency, UInt32 DelayAfterThisOne)
{
    if (!MobileSettings::Get(MS_VibrationFeedback))
        return;
    if (CCutsceneMgr::IsCutsceneRunning())
        return;

    if (Frequency == 0)
    {
        ShakeDur = 0;
        ShakeFreq = 0;
        return;
    }

    if (CTimer::GetTimeInMilliseconds() < NoShakeBeforeThis && Frequency <= NoShakeFreq)
        return;

    Duration = Duration / 2;
    if (Duration > ShakeDur)
    {
        ShakeDur = Duration;
        ShakeFreq = Frequency;
    }
    NoShakeBeforeThis = CTimer::GetTimeInMilliseconds() + DelayAfterThisOne;
    NoShakeFreq = Frequency;
}

void CPad::StartShake_Distance(Int16 Duration, UInt8 Frequency, float X, float Y, float Z)
{
    // the DWARF: one local, Distance (line 842); the sum spans three lines (847-849), the test is on 851
    float Distance = 0.0f;

    if (!MobileSettings::Get(MS_VibrationFeedback) || CCutsceneMgr::IsCutsceneRunning())
        return;

    Distance = CMaths::Sqrt((TheCamera.GetPosition().x - X) * (TheCamera.GetPosition().x - X) +
                            (TheCamera.GetPosition().y - Y) * (TheCamera.GetPosition().y - Y) +
                            (TheCamera.GetPosition().z - Z) * (TheCamera.GetPosition().z - Z));

    if (Distance < 70.0f)
    {
        if (Frequency == 0)
        {
            ShakeDur = 0;
            ShakeFreq = 0;
        }
        else if (Duration > ShakeDur)
        {
            ShakeDur = Duration;
            ShakeFreq = Frequency;
        }
    }
}

void CPad::UpdatePads()
{
    // the lowrider game's rhythm widget (its exit button) or the steering selection on screen: the keyboard player
    // needs the pointer, so it isn't locked for mouse look
    bool bLoriderGame = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RHYTHM_EXIT) &&
                        CTouchInterface::GetWidget(CTouchInterface::WIDGET_RHYTHM_EXIT)->GetEnabled();
    bool bSteeringSelection = CTouchInterface::GetWidget(CTouchInterface::WIDGET_STEERING_SELECTION) &&
                              CTouchInterface::GetWidget(CTouchInterface::WIDGET_STEERING_SELECTION)->GetEnabled();
    static bool bLastLock;

    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD &&
        !(GetPad(0)->DisablePlayerControls || bLoriderGame || gMobileMenu.IsActive() || bSteeringSelection))
    {
        OS_PointerLock(true);
        vecLastMouse = CVector2D(RsGlobal.screenWidth / 2, RsGlobal.screenHeight / 2);
        int nTempX = 0;
        int nTempY = 0;
        LIB_PointerGetCoordinates(0, &nTempX, &nTempY, NULL);
        if (bLastLock)
            vecMouseDelta = CVector2D(nTempX - vecLastMouse.x, nTempY - vecLastMouse.y);
        else
            vecMouseDelta = CVector2D(0.0f, 0.0f);
        bLastLock = true;
    }
    else
    {
        OS_PointerLock(false);
        vecMouseDelta = CVector2D(0.0f, 0.0f);
        bLastLock = false;
    }

    // the DWARF's constant local (line 944): nothing in this build tests it
    bool OkToUpdatePad = true;

    GetPad(0)->UpdateMouse();
    CapturePad(0);
    CapturePad(1);
    ControlsManager.ClearSimButtonPressCheckers();
    ControlsManager.AffectPadFromKeyBoard();
    ControlsManager.AffectPadFromMouse();
    GetPad(0)->Update(0);
    GetPad(1)->Update(1);
}

CPad *CPad::GetPad(int32 nPadNumber)
{
    return &Pads[nPadNumber];
}

void CPad::ProcessPCSpecificStuff()
{
}

static float fStartWheelieTimer;
static float fWheelieResetTimer;
static float fStartStoppieTimer;

void CPad::ProcessWheelie(float fSpeed)
{
    if ((fSpeed > 15.0f && CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_ACCELERATE, false, 1)) ||
        CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_DRIVE_HYBRID, false, 1) == true)
    {
        bWheelie = true;
        fStartWheelieTimer = 0.0f;
    }

    if (bWheelie)
        fStartWheelieTimer += CTimer::GetTimeElapsedInSeconds();

    if (bWheelie && (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ACCELERATE, NULL, 1) ||
                     CTouchInterface::IsTouched(CTouchInterface::WIDGET_DRIVE_HYBRID, NULL, 1) == true))
    {
        if (FindPlayerPed(-1)->GetMatrix().GetForward().z < 0.5f)
            fBikeStickY = 255.0f;

        if (FindPlayerPed(-1)->GetMatrix().GetForward().z < 0.2f)
        {
            fWheelieResetTimer += CTimer::GetTimeStepInSeconds();
            if (fWheelieResetTimer > 1.5f)
            {
                bWheelie = false;
                NewState.LeftStickY = 0;
            }
        }
        else
        {
            fWheelieResetTimer = 0.0f;
        }
    }
    else if (fStartWheelieTimer > 0.2f)
    {
        bWheelie = false;
        fWheelieResetTimer = 0.0f;
    }
}

void CPad::ProcessStoppie()
{
    if (CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_BRAKE, false, 1) == true)
    {
        bStoppie = true;
        fStartStoppieTimer = 0.0f;
    }

    if (bStoppie)
        fStartStoppieTimer += CTimer::GetTimeElapsedInSeconds();

    if (bStoppie && CTouchInterface::IsTouched(CTouchInterface::WIDGET_BRAKE, NULL, 1) == true)
    {
        if (FindPlayerPed(-1)->GetMatrix().GetForward().z > -0.5f)
            fBikeStickY = -255.0f;
    }
    else if (fStartStoppieTimer > 0.2f)
    {
        bStoppie = false;
    }
}

void CPad::Update(Int16 PadNum)
{
    OldState = NewState;
    NewState = ReconcileTwoControllersInput(PCTempKeyState, PCTempJoyState);
    NewState = ReconcileTwoControllersInput(PCTempMouseState, NewState);
    PCTempKeyState.Clear();
    PCTempJoyState.Clear();
    PCTempMouseState.Clear();

    if (NewState.CheckForInput() == true)
        SetInputOccured();

    OS_GamepadAccelerometer(&m_fAccelX, &m_fAccelY, &m_fAccelZ);

    // the accelerometer setting: off, then two sensitivities (a dead zone of 0.05, then scaled down)
    switch (MobileSettings::Get(MS_Accelerometer))
    {
    case 0:
        m_fAccelX = 0.0f;
        m_fAccelY = 0.0f;
        m_fAccelZ = 0.0f;
        break;
    case 1:
        m_fAccelX = ABS(m_fAccelX) > 0.05f ? m_fAccelX / 11.0f : 0.0f;
        m_fAccelY = ABS(m_fAccelY) > 0.05f ? m_fAccelY / 11.0f : 0.0f;
        m_fAccelZ = ABS(m_fAccelZ) > 0.05f ? m_fAccelZ / 11.0f : 0.0f;
        break;
    case 2:
        m_fAccelX = ABS(m_fAccelX) > 0.05f ? m_fAccelX / 7.0f : 0.0f;
        m_fAccelY = ABS(m_fAccelY) > 0.05f ? m_fAccelY / 7.0f : 0.0f;
        m_fAccelZ = ABS(m_fAccelZ) > 0.05f ? m_fAccelZ / 7.0f : 0.0f;
        break;
    }

    m_fAccelX = MAX(MIN(m_fAccelX, 1.0f), -1.0f);
    m_fAccelY = MAX(MIN(m_fAccelY, 1.0f), -1.0f);
    m_fAccelZ = MAX(MIN(m_fAccelZ, 1.0f), -1.0f);

    if (PadNum == 0)
    {
        if (FindPlayerVehicle(-1, false) &&
            (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BMX ||
             FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BIKE) &&
            MobileSettings::Get(MS_SteerType))
        {
            float m_fVehicleSpeed = DotProduct(FindPlayerVehicle(-1, false)->GetSpeed(0.0f, 0.0f, 0.0f),
                                               FindPlayerVehicle(-1, false)->GetMatrix().GetForward()) /
                                    GAME_VELOCITY_CONST;
            m_fVehicleSpeed = (ABS(m_fVehicleSpeed) < 0.42) ? 0.0f : m_fVehicleSpeed;

            fBikeStickY = 0.0f;
            ProcessWheelie(m_fVehicleSpeed);
            ProcessStoppie();
        }

        bHasJetPack = FindPlayerPed(-1) && FindPlayerPed(-1)->GetPedIntelligence()->GetTaskJetPack();

        // a checkpoint save once the player gets on a train: the freight or streak train, or a streak carriage,
        // which also makes the player a passenger (no accelerating or braking)
        if (CVehicle *pVeh = FindPlayerVehicle(-1, false))
        {
            if (pVeh->GetModelIndex() == MODEL_FREIGHT || pVeh->GetModelIndex() == MODEL_STREAK)
            {
                if (!bSavedForTrain)
                {
                    bSavedForTrain = true;
                    CheckPointSave();
                }
            }
            else if (pVeh->GetModelIndex() == MODEL_STREAKC)
            {
                if (!bSavedForTrain)
                {
                    bSavedForTrain = true;
                    CheckPointSave();
                }
                bTrainPassenger = true;
            }
            else
            {
                bSavedForTrain = false;
            }
        }
        else
        {
            bTrainPassenger = false;
            bSavedForTrain = false;
        }

        if (CTheScripts::pActiveScripts && strcmp(CTheScripts::pActiveScripts->ScriptName, "bcour") == 0)
            GetCarGunFired(false, false);

        if (CTheScripts::pActiveScripts && strcmp(CTheScripts::pActiveScripts->ScriptName, "zero1") == 0 &&
            !DisablePlayerControls)
        {
            if (TheCamera.PlayerWeaponMode.Mode != CCam::MODE_NONE &&
                TheCamera.PlayerWeaponMode.Mode != CCam::MODE_HELICANNON_1STPERSON)
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_HELICANNON_1STPERSON, 0, 0);
        }

        static bool DisplayReleaseLog;
        if (!bHasCheated && FindPlayerVehicle(-1, false) &&
            FindPlayerVehicle(-1, false)->IsDriver(FindPlayerPed(-1)) == true && !TheCamera.m_WideScreenOn &&
            bSetSteeringMode && CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
        {
            if (!DisplayReleaseLog)
                DisplayReleaseLog = true;
            CTimer::StartUserPause();

            if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_STEERING_SELECTION, NULL, 2) == true)
            {
                CWidgetRegionSteeringSelection *pWidget = (CWidgetRegionSteeringSelection *)CTouchInterface::GetWidget(
                    CTouchInterface::WIDGET_STEERING_SELECTION);
                if (pWidget->GetCurrentSelection() != -1)
                {
                    MobileSettings::Set(MS_SteerType, pWidget->GetCurrentSelection());
                    Menu_SaveSettings();
                    CTimer::EndUserPause();

                    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
                    {
                        CHud::SetHelpMessage("HLPMAPT", TheText.Get("HLPMAPT"), false, false, false, 0);
                        CMessages::AddToPreviousBriefArray("HLPMAPT", TheText.Get("HLPMAPT"), -1, -1, -1, -1, -1, -1,
                                                           NULL);
                    }
                    else if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
                    {
                        CHud::SetHelpMessage("HLPMAPK", TheText.Get("HLPMAPK"), false, false, false, 0);
                        CMessages::AddToPreviousBriefArray("HLPMAPK", TheText.Get("HLPMAPK"), -1, -1, -1, -1, -1, -1,
                                                           NULL);
                    }
                    else
                    {
                        CHud::SetHelpMessage("HLPMAPH", TheText.Get("HLPMAPH"), false, false, false, 0);
                        CMessages::AddToPreviousBriefArray("HLPMAPH", TheText.Get("HLPMAPH"), -1, -1, -1, -1, -1, -1,
                                                           NULL);
                    }

                    CHud::SetHelpMessage("HELP_44", TheText.Get("HELP_44"), false, false, false, 0);
                    CMessages::AddToPreviousBriefArray("HELP_44", TheText.Get("HELP_44"), -1, -1, -1, -1, -1, -1, NULL);

                    CHud::SetHelpMessage("HELP22", TheText.Get("HELP22"), false, false, false, 0);
                    CMessages::AddToPreviousBriefArray("HELP22", TheText.Get("HELP22"), -1, -1, -1, -1, -1, -1, NULL);

                    bSetSteeringMode = false;
                    DisplayReleaseLog = false;
                }
            }
        }

        bDoorsLocked = false;
        if (CTheScripts::pActiveScripts && strcmp(CTheScripts::pActiveScripts->ScriptName, "plchute") == 0 &&
            FindPlayerVehicle(-1, false) &&
            FindPlayerVehicle(-1, false)->m_eDoorLockState == CARLOCK_LOCKED_PLAYER_INSIDE)
            bDoorsLocked = true;

        if (FindPlayerPed(-1))
        {
            static bool bStopWantedForGangWars;
            if (CGangWars::GangWarGoingOn() == true)
            {
                if (!bStopWantedForGangWars)
                {
                    CWanted::SetMaximumWantedLevel(0);
                    FindPlayerPed(-1)->SetWantedLevel(0);
                    bStopWantedForGangWars = true;
                }
            }
            else if (bStopWantedForGangWars == true)
            {
                CWanted::SetMaximumWantedLevel(6);
                FindPlayerPed(-1)->SetWantedLevel(0);
                bStopWantedForGangWars = false;
            }

            if (bRegainControl)
            {
                DisablePlayerControls = 0;
                bRegainControl = false;
            }
        }

        static float fRhythmSpriteTimer;
        if (bStopRhythmSprites)
        {
            fRhythmSpriteTimer += CTimer::GetTimeStepInSeconds();
            if (fRhythmSpriteTimer > 4.2f)
            {
                fRhythmSpriteTimer = 0.0f;
                bStopRhythmSprites = false;
            }
        }

        static bool bIsMTBikerActive;
        if (CTheScripts::pActiveScripts && strcmp(CTheScripts::pActiveScripts->ScriptName, "mtbiker") == 0)
        {
            bIsMTBikerActive = true;
        }
        else if (bIsMTBikerActive && AllowMissionReplay == 0)
        {
            // the mountain bike race (mtbiker) just ended without a replay: a mountain bike at the top
            // of Mount Chiliad
            CVector vecPosition(-2309.23f, -1651.22f, 483.09f);
            CStreaming::RequestModel(MODEL_MTBIKE, STRFLAG_FORCE_LOAD);
            CStreaming::LoadAllRequestedModels(false);
            CVehicle *pVehicle = CCarCtrl::CreateCarForScript(MODEL_MTBIKE, vecPosition, false);
            pVehicle->SetHeading(-2.6528976f);
            bIsMTBikerActive = false;
        }

        if (CTheScripts::pActiveScripts && strcmp(CTheScripts::pActiveScripts->ScriptName, "barb") == 0 &&
            TheCamera.m_nPedZoom != ZOOM_TWO)
            TheCamera.m_nPedZoom = ZOOM_TWO;

        CHaptics::SetLevel(MobileSettings::Get(MS_VibrationFeedback) ? 2 : 0);
    }

    if (CWidgetButton *pWidget = (CWidgetButton *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_RHYTHM_EXIT))
        bRhythm = pWidget->GetEnabled();

    // The DWARF's C counts down from 8
    for (Int32 C = 8; C >= 0; C--)
        SteeringLeftRightBuffer[C + 1] = SteeringLeftRightBuffer[C];

    if (JustOutOfFrontEnd)
        JustOutOfFrontEnd--;
}

void CPad::CheckPointSave()
{
    SaveGameForPause(eOddjobSave, CTheScripts::pActiveScripts->ScriptName);
}

// 0: not fired; 1: a drive-by button, or the car shoot button for the vehicle's gun; 2: an aircraft's gun (bAir)
Int16 CPad::GetCarGunFired(bool bCanShootFwd, bool bAir)
{
    if (DisablePlayerControls)
        return 0;
    if (!bRhythm)
    {
        if (!bAir)
        {
            // the drive-by buttons, but not in the fire truck (407) or the SWAT van (601), which have water cannons
            if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetModelIndex() != MODEL_FIRETRUK &&
                FindPlayerVehicle(-1, false)->GetModelIndex() != MODEL_SWATVAN && FindPlayerPed(-1) &&
                FindPlayerPed(-1)->GetWeapon()->m_nAmmoTotal > 0)
            {
                bool bLeft = CTouchInterface::IsHeldDown(CTouchInterface::WIDGET_VEHICLE_SHOOT_LEFT, 1);
                bool bRight = CTouchInterface::IsHeldDown(CTouchInterface::WIDGET_VEHICLE_SHOOT_RIGHT, 1);

                if (bLeft || bRight)
                    return 1;
            }
        }
        if (bCanShootFwd == true)
        {
            CPlayerPed *pPlayerPed = FindPlayerPed(-1);
            if (bAir && CTouchInterface::IsTouched(CTouchInterface::WIDGET_AIR_GUN, NULL, 1))
                return 2;
            else if (!bAir && (((pPlayerPed && pPlayerPed->GetWeapon()->m_nAmmoTotal > 0) ||
                                (FindPlayerVehicle(-1, false) &&
                                 FindPlayerVehicle(-1, false)->GetModelIndex() == MODEL_FIRETRUK)) &&
                               CTouchInterface::IsTouched(CTouchInterface::WIDGET_CAR_SHOOT, NULL, 1) == true))
            {
                if (pPlayerPed->m_pMyVehicle && pPlayerPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BMX &&
                    CHID::IsPressed(HID_MAPPING_BUNNY_HOP, NULL))
                    return 0;
                return 1;
            }
        }
    }
    return 0;
}

void CPad::FixPadsAfterSave()
{
    UpdatePads();
}

void CPad::StopPadsShaking()
{
}

void CPad::StopShaking(Int16 PadNum)
{
}

bool CPad::IsFlyingRCVehicle()
{
    // the DWARF: a block with nVehicleType at line 2009, under the null test
    if (CWorld::Players[0].pRemoteVehicle)
    {
        int nVehicleType = CWorld::Players[0].pRemoteVehicle->GetVehicleType();
        if (nVehicleType == VEHICLE_TYPE_HELI || nVehicleType == VEHICLE_TYPE_PLANE)
            return true;
    }

    return false;
}

int32 CPad::GetSteeringMode()
{
    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
        return MobileSettings::SM_ANALOG;

    if (MobileSettings::Get(MS_BikeControl) && FindPlayerVehicle(-1, false) &&
        (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BIKE ||
         FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BMX))
        return MobileSettings::SM_ANALOG;

    if (bHasJetPack || (FindPlayerVehicle(-1, false) &&
                        (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                         FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_HELI || IsFlyingRCVehicle())))
        return MobileSettings::SM_ANALOG;

    return MobileSettings::Get(MS_SteerType);
}

int16 CPad::GetSteeringLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    if (bRhythm)
        return 0;

    Int16 nAccelerometerModifier = m_fAccelX * 128.0f;
    Int16 FinalVal = nAccelerometerModifier;

    CVector2D vecTouch(0.0f, 0.0f);

    switch (GetSteeringMode())
    {
    case MobileSettings::SM_DIGITAL:
    {
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_STEER_RIGHT, NULL, 1);
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_STEER_LEFT, NULL, 1);

        if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_STEER_LEFT, NULL, 1) == true)
        {
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_MOVE_CARL);
            FinalVal -= 128;
        }
        if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_STEER_RIGHT, NULL, 1) == true)
        {
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_MOVE_CARL);
            FinalVal += 128;
        }
        break;
    }
    case MobileSettings::SM_ANALOG:
        if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_STEER_ANALOG, &vecTouch, 1) == true)
        {
            if (ABS(vecTouch.x) > PAD_TOUCH_STICK_DEADZONE)
                CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_MOVE_CARL);

            float fLowRange = MobileSettings::Get(MS_TweakAnalogLow) / 100.0f;
            float fLowRangeMaxVal = MobileSettings::Get(MS_TweakAnalogLowMax) / 100.0f;
            float fLowRangeMult = fLowRangeMaxVal / fLowRange;

            float fHighRangeVal1 = 1.0f - fLowRangeMaxVal;
            float fHighRangeVal2 = 1.0f - fLowRange;

            float fHighRangeMult = fHighRangeVal1 / fHighRangeVal2;
            float fHighRangeVal3 = fHighRangeMult - 1.0f;

            float amt = fabs(vecTouch.x) / 128.0f;
            FinalVal = vecTouch.x * (amt < fLowRange ? amt * fLowRangeMult : amt * fHighRangeMult - fHighRangeVal3) +
                       nAccelerometerModifier;
        }
        break;
    case MobileSettings::SM_FLICK:
        if (MobileSettings::Get(MS_SteerType) == MobileSettings::SM_FLICK)
        {
            CWidgetRegionFlick *pWidget =
                (CWidgetRegionFlick *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_VEHICLE_FLICK);
            if (pWidget && CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_FLICK, &vecTouch, 1) == true)
            {
                if (ABS(vecTouch.x) > PAD_TOUCH_STICK_DEADZONE)
                    CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_MOVE_CARL);
                FinalVal = vecTouch.x + nAccelerometerModifier;
            }
        }
        break;
    }

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH && GetLeftStickX())
        FinalVal = GetLeftStickX();

    FinalVal = MAX(-PAD_STICK_MAX, MIN(FinalVal, PAD_STICK_MAX));

    return FinalVal;
}

int16 CPad::GetSteeringUpDown()
{
    if (DisablePlayerControls)
        return 0;

    Int16 nAccelerometerModifier = 0;
    Int16 FinalVal = 0;

    if (GetSteeringMode() == MobileSettings::SM_ANALOG)
    {
        CVector2D vecTouch(0.0f, 0.0f);

        if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_STEER_ANALOG, &vecTouch, 1) == true)
        {
            if (ABS(vecTouch.y) > PAD_TOUCH_STICK_DEADZONE)
                CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_MOVE_CARL);

            float fLowRange = MobileSettings::Get(MS_TweakAnalogLow) / 100.0f;
            float fLowRangeMaxVal = MobileSettings::Get(MS_TweakAnalogLowMax) / 100.0f;
            float fLowRangeMult = fLowRangeMaxVal / fLowRange;

            float fHighRangeVal1 = 1.0f - fLowRangeMaxVal;
            float fHighRangeVal2 = 1.0f - fLowRange;

            float fHighRangeMult = fHighRangeVal1 / fHighRangeVal2;
            float fHighRangeVal3 = fHighRangeMult - 1.0f;

            float amt = fabs(vecTouch.y) / 128.0f;
            FinalVal = vecTouch.y * (amt < fLowRange ? amt * fLowRangeMult : amt * fHighRangeMult - fHighRangeVal3) +
                       nAccelerometerModifier;
        }
    }
    else
    {
        FinalVal = fBikeStickY + nAccelerometerModifier;
    }

    FinalVal = MAX(-PAD_STICK_MAX, MIN(FinalVal, PAD_STICK_MAX));

    return FinalVal;
}

int16 CPad::GetCarGunUpDown(bool bCheckHydraulics, CAutomobile *pAutomobile, float fLimit, bool bPoop)
{
    if (bRhythm)
    {
        if (CHID::MappingIsAnalog(HID_MAPPING_RHYTHM_UP) == true)
        {
            if (CHID::IsPressedPositive(HID_MAPPING_RHYTHM_UP))
                return PAD_STICK_MAX;
            if (CHID::IsPressedNegative(HID_MAPPING_RHYTHM_UP))
                return -PAD_STICK_MAX;
        }
        else
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_RHYTHM_UP, NULL, 1))
                return -PAD_STICK_MAX;
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_RHYTHM_DOWN, NULL, 1))
                return PAD_STICK_MAX;
        }
    }

    if (DisablePlayerControls)
        return 0;

    if (bCheckHydraulics && FindPlayerPed(-1) && FindPlayerPed(-1)->m_nPedFlags.bInVehicle)
    {
        if (pAutomobile)
        {
            // the vehicles whose special part the hydraulics button moves: the dumper, packer, dozer, tow truck,
            // forklift and tractor
            uint32 nModelIndex = pAutomobile->GetModelIndex();
            switch (nModelIndex)
            {
            case MODEL_DUMPER:
            case MODEL_PACKER:
            case MODEL_DOZER:
            case MODEL_TOWTRUCK:
            case MODEL_FORKLIFT:
            case MODEL_TRACTOR:
                if (CWidgetButton *pWidgetButton =
                        (CWidgetButton *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_AUTO_HYDRAULICS))
                {
                    bool bDriveByButtonPresssed = false;

                    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD && CHID::GetInstance() &&
                        ((CHIDJoystick *)CHID::GetInstance())->GetButtonID(HID_MAPPING_ATTACK) ==
                            ((CHIDJoystick *)CHID::GetInstance())->GetButtonID(HID_MAPPING_AUTO_HYDRAULICS) &&
                        !(CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_LEFT, NULL) &&
                          CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_RIGHT, NULL)) &&
                        (CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_LEFT, NULL) ||
                         CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_RIGHT, NULL)))
                    {
                        bDriveByButtonPresssed = true;
                    }

                    if (!bDriveByButtonPresssed &&
                        CTouchInterface::IsReleased(CTouchInterface::WIDGET_AUTO_HYDRAULICS, NULL, 2) == true)
                        pWidgetButton->SetWidgetValue(pWidgetButton->GetWidgetValue() > 0.0f ? 0.0f : fLimit);

                    // always 0: the part moves until it reaches the button's value
                    float fThreshold = fLimit * 0.0f;
                    if (pAutomobile->m_nSuspensionHydraulics > pWidgetButton->GetWidgetValue() + fThreshold)
                        return -PAD_STICK_MAX;
                    else if (pAutomobile->m_nSuspensionHydraulics < pWidgetButton->GetWidgetValue() - fThreshold)
                        return PAD_STICK_MAX;
                    return 0;
                }
                break;
            default:
                if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
                    return -GetRightStickY();
                break;
            }
        }
        else
        {
            CTouchInterface::IsTouched(CTouchInterface::WIDGET_HYDRAULICS, NULL, 2);
            if (CWidgetButtonHydraulics *pWidgetButtonHydraulics =
                    (CWidgetButtonHydraulics *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_HYDRAULICS))
            {
                // ifs, not a switch: the unit's DWARF has CWidgetButtonHydraulics::HydraulicStates, which case labels
                // don't put there, and GetCarGunLeftRight's line table has the first || (2376:67)
                int eSuspensionState = pWidgetButtonHydraulics->GetHydraulicState();
                if (eSuspensionState == CWidgetButtonHydraulics::FRONT_2_ACTIVE ||
                    eSuspensionState == CWidgetButtonHydraulics::FRONT_LEFT_ACTIVE ||
                    eSuspensionState == CWidgetButtonHydraulics::FRONT_RIGHT_ACTIVE)
                    return -PAD_STICK_MAX;
                else if (eSuspensionState == CWidgetButtonHydraulics::BACK_2_ACTIVE ||
                         eSuspensionState == CWidgetButtonHydraulics::BACK_LEFT_ACTIVE ||
                         eSuspensionState == CWidgetButtonHydraulics::BACK_RIGHT_ACTIVE)
                    return PAD_STICK_MAX;
            }
        }
    }

    if (bPoop && CHID::GetInputType() != HID_INPUT_TYPE_JOYPAD)
        return 0;

    return -GetRightStickY();
}

int16 CPad::GetCarGunLeftRight(bool bCheckHydraulics, bool bPoop)
{
    if (bRhythm)
    {
        if (CHID::MappingIsAnalog(HID_MAPPING_RHYTHM_LEFT) == true)
        {
            if (CHID::IsPressedPositive(HID_MAPPING_RHYTHM_LEFT))
                return PAD_STICK_MAX;
            if (CHID::IsPressedNegative(HID_MAPPING_RHYTHM_LEFT))
                return -PAD_STICK_MAX;
        }
        else
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_RHYTHM_LEFT, NULL, 1))
                return -PAD_STICK_MAX;
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_RHYTHM_RIGHT, NULL, 1))
                return PAD_STICK_MAX;
        }
    }

    if (DisablePlayerControls)
        return 0;

    if (bCheckHydraulics == true && FindPlayerPed(-1) && FindPlayerPed(-1)->m_nPedFlags.bInVehicle)
    {
        if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
            return GetRightStickX();

        CTouchInterface::IsTouched(CTouchInterface::WIDGET_HYDRAULICS, NULL, 2);
        if (CWidgetButtonHydraulics *pWidgetButtonHydraulics =
                (CWidgetButtonHydraulics *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_HYDRAULICS))
        {
            int eSuspensionState = pWidgetButtonHydraulics->GetHydraulicState();
            if (eSuspensionState == CWidgetButtonHydraulics::LEFT_2_ACTIVE ||
                eSuspensionState == CWidgetButtonHydraulics::FRONT_LEFT_ACTIVE ||
                eSuspensionState == CWidgetButtonHydraulics::BACK_LEFT_ACTIVE)
                return -PAD_STICK_MAX;
            else if (eSuspensionState == CWidgetButtonHydraulics::RIGHT_2_ACTIVE ||
                     eSuspensionState == CWidgetButtonHydraulics::FRONT_RIGHT_ACTIVE ||
                     eSuspensionState == CWidgetButtonHydraulics::BACK_RIGHT_ACTIVE)
                return PAD_STICK_MAX;
        }
    }

    return bPoop ? 0 : GetRightStickX();
}

void CPad::GetLeftAnalogue(CVector2D *pVecOut)
{
    CVector2D vecTouch(0.0f, 0.0f);

    if (!FindPlayerVehicle(-1, false) &&
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1) == true)
    {
        pVecOut->x = vecTouch.x;
        pVecOut->y = vecTouch.y;
        return;
    }

    pVecOut->x = GetLeftStickX();
    pVecOut->y = GetLeftStickY();
}

void CPad::GetRightAnalogue(CVector2D *pVecOut)
{
    CVector2D vecTouch;
    bool bHasHydraulics = false;

    // original bug: it tests the type (GetType() is inlined here, DWARF), not the status, against 0, which a vehicle
    // never is, so the right stick never works the hydraulics here. 0 is a number: the unit's DWARF has no STATUS_*
    // enum, so the source didn't write STATUS_PLAYER
    if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetType() == 0 &&
        (FindPlayerVehicle(-1, false)->hFlagsLocal & HF_HYDRAULICS_INSTALLED))
        bHasHydraulics = true;

    pVecOut->x = GetCarGunLeftRight(bHasHydraulics, false);
    pVecOut->y = GetCarGunUpDown(bHasHydraulics, NULL, 2500.0f, false);
}

int16 CPad::GetPedWalkLeftRight()
{
    if (DisablePlayerControls || bUsingDebugPlayerFreeze)
        return 0;

    if (TheCamera.Using1stPersonWeaponMode())
        return 0;

    CVector2D vecTouch(0.0f, 0.0f);
    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1) == true)
    {
        if (ABS(vecTouch.x) > PAD_TOUCH_STICK_DEADZONE)
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_MOVE_CARL);
#ifdef GTASA_WINDOWS
        if (LIB_KeyboardIsDown(KK_LEFTALT))
            return (int16)(vecTouch.x * 0.45f);
#endif
        return vecTouch.x;
    }

#ifdef GTASA_WINDOWS
    {
        int16 kbX = 0;
        if (LIB_KeyboardIsDown(KK_D) || LIB_KeyboardIsDown(KK_ARROWRIGHT))
            kbX += 128;
        if (LIB_KeyboardIsDown(KK_A) || LIB_KeyboardIsDown(KK_ARROWLEFT))
            kbX -= 128;
        if (kbX != 0)
        {
            if (LIB_KeyboardIsDown(KK_LEFTALT))
                return (int16)(kbX * 0.45f);
            return kbX;
        }
    }
#endif

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
        return GetLeftStickX();

    return 0;
}

int16 CPad::GetPedWalkUpDown()
{
    if (DisablePlayerControls || bUsingDebugPlayerFreeze)
        return 0;

    if (TheCamera.Using1stPersonWeaponMode())
        return 0;

    CVector2D vecTouch(0.0f, 0.0f);
    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1) == true)
    {
        if (ABS(vecTouch.y) > PAD_TOUCH_STICK_DEADZONE)
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_MOVE_CARL);
#ifdef GTASA_WINDOWS
        if (LIB_KeyboardIsDown(KK_LEFTALT))
            return (int16)(vecTouch.y * 0.45f);
#endif
        return vecTouch.y;
    }

#ifdef GTASA_WINDOWS
    {
        int16 kbY = 0;
        if (LIB_KeyboardIsDown(KK_S) || LIB_KeyboardIsDown(KK_ARROWDOWN))
            kbY += 128;
        if (LIB_KeyboardIsDown(KK_W) || LIB_KeyboardIsDown(KK_ARROWUP))
            kbY -= 128;
        if (kbY != 0)
        {
            if (LIB_KeyboardIsDown(KK_LEFTALT))
                return (int16)(kbY * 0.45f);
            return kbY;
        }
    }
#endif

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
        return GetLeftStickY();

    return 0;
}

bool CPad::GetLookLeft(bool bCheckWidget)
{
    if (DisablePlayerControls || CTimer::m_UserPause || CTimer::m_CodePause)
        return false;

    CWeapon *pWeapon = FindPlayerPed(-1)->GetWeapon();

    if (!bHasJetPack && bCheckWidget)
    {
        if ((CWeaponInfo::GetWeaponInfo(pWeapon->m_eWeaponType, 1)->m_nWeaponSlot == WEAPONSLOT_TYPE_SMG &&
             FindPlayerPed(-1) && FindPlayerPed(-1)->GetWeapon()->m_nAmmoTotal > 0) ||
            CHID::Implements(HID_MAPPING_VEHICLE_LOOK_LEFT) == true)
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_SHOOT_LEFT, NULL, 1))
                return true;
        }
    }

    if (bHasJetPack && CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD &&
        CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_LEFT, NULL))
        return true;

    return false;
}

bool CPad::GetLookRight(bool bCheckWidget)
{
    if (DisablePlayerControls || CTimer::m_UserPause || CTimer::m_CodePause)
        return false;

    CWeapon *pWeapon = FindPlayerPed(-1)->GetWeapon();

    if (!bHasJetPack && bCheckWidget)
    {
        if ((CWeaponInfo::GetWeaponInfo(pWeapon->m_eWeaponType, 1)->m_nWeaponSlot == WEAPONSLOT_TYPE_SMG &&
             FindPlayerPed(-1) && FindPlayerPed(-1)->GetWeapon()->m_nAmmoTotal > 0) ||
            CHID::Implements(HID_MAPPING_VEHICLE_LOOK_RIGHT) == true)
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_SHOOT_RIGHT, NULL, 1))
                return true;
        }
    }

    if (bHasJetPack && CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD &&
        CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_RIGHT, NULL))
        return true;

    return false;
}

bool CPad::GetTurretLeft()
{
    if (DisablePlayerControls)
        return false;
    return CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_TURRET_LEFT, NULL, 1);
}

bool CPad::GetTurretRight()
{
    if (DisablePlayerControls)
        return false;
    return CTouchInterface::IsTouched(CTouchInterface::WIDGET_VEHICLE_TURRET_RIGHT, NULL, 1);
}

bool CPad::GetJetpackHover()
{
    if (DisablePlayerControls)
        return false;

    if (!bHasJetPack)
        return false;

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH && CTouchInterface::IsHeldDown(CTouchInterface::WIDGET_LOOK, 1))
        return true;

    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ACCELERATE, NULL, 1) == true &&
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_BRAKE, NULL, 1))
        return true;

    if (CHID::IsPressed(HID_MAPPING_FLIGHT_ASCEND, NULL) == true && CHID::IsPressed(HID_MAPPING_FLIGHT_DESCEND, NULL))
        return true;

    if (CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_LEFT, NULL) == true)
        return CHID::IsPressed(HID_MAPPING_VEHICLE_LOOK_RIGHT, NULL);

    return false;
}

bool CPad::GetLookBehindForCar()
{
    if (DisablePlayerControls)
        return false;

    if (FindPlayerPed(-1) && !FindPlayerPed(-1)->m_nPedFlags.bInVehicle)
        return false;

    return CTouchInterface::IsHeldDown(CTouchInterface::WIDGET_LOOK, 1);
}

bool CPad::GetLookBehindForPed()
{
    if (DisablePlayerControls)
        return false;

    if (bHasJetPack && CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
        return false;

    return CTouchInterface::IsHeldDown(CTouchInterface::WIDGET_LOOK, 1);
}

bool DisableHorn()
{
    if (CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false))
    {
        if (FindPlayerPed(-1)->m_pMyVehicle && (pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                                                pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                                                pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN ||
                                                pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT))
            return true;
        if (CWorld::Players[0].pRemoteVehicle != NULL || pPlayerVehicle->IsDriver(FindPlayerPed(-1)) == false)
            return true;
    }

    return false;
}

bool CPad::GetHorn(bool bEnableTouch)
{
    if (DisablePlayerControls || bRhythm)
        return false;

    if (DisableHorn())
        return false;

    return CTouchInterface::IsTouched(CTouchInterface::WIDGET_HORN, NULL, 2);
}

bool CPad::HornJustDown()
{
    if (DisablePlayerControls || bRhythm)
        return false;

    if (DisableHorn())
        return false;

    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_HORN, NULL, 1);
}

bool CPad::GetHydraulicJump()
{
    if (DisablePlayerControls)
        return false;
    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_HYDRAULICS, NULL, 1);
}

int16 CPad::GetNitroFired()
{
    if (DisablePlayerControls || bRhythm)
        return 0;
    return CTouchInterface::IsTouched(CTouchInterface::WIDGET_NITRO, NULL, 1);
}

int16 CPad::CarGunJustDown()
{
    if (DisablePlayerControls)
        return 0;
    return CTouchInterface::IsTouched(CTouchInterface::WIDGET_CAR_SHOOT, NULL, 1);
}

bool CPad::FlareJustDown()
{
    if (DisablePlayerControls)
        return false;
    return CHID::IsPressed(HID_MAPPING_FLIGHT_PRIMARY_ATTACK, NULL);
}

int16 CPad::CraneReleaseJustDown()
{
    if (DisablePlayerControls)
        return 0;
    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_DROP_CRANE, NULL, 2);
}

bool CPad::UseBomb()
{
    if (DisablePlayerControls)
        return false;
    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_VEHICLE_BOMB, NULL, 1);
}

bool CPad::UseRocket()
{
    if (DisablePlayerControls)
        return false;
    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_ROCKET, NULL, 1);
}

static bool8 bUsingOverride;

// The override test is written type, bool, speed: the `and` tree SimplifyCFG builds is then canonicalised by
// Reassociate (lower rank on the left) into and(speed, and(!bool, type)), the original's test order; with the
// speed test second it comes out and(!bool, and(speed, type)). The line table only has the first && (2808:64).
int16 CPad::GetHandBrake()
{
    if (DisablePlayerControls)
        return 0;

    if (!FindPlayerVehicle(-1, false))
        return 0;

    if (bRhythm)
        return 0;

    if (FindPlayerVehicle(-1, false)->m_nVehicleFlags.bIsDrowning)
    {
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_HANDBRAKE, NULL, 1);
        bApplyGas = false;
        bApplyBrake = false;
        bUsingOverride = false;
        return 0;
    }

    if (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_PLANE ||
        FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_HELI)
        return 0;

    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_HANDBRAKE, NULL, 1) == true)
    {
        float fVehicleSpeed = DotProduct(FindPlayerVehicle(-1, false)->GetSpeed(0.0f, 0.0f, 0.0f),
                                         FindPlayerVehicle(-1, false)->GetMatrix().GetForward()) /
                              GAME_VELOCITY_CONST;
        fVehicleSpeed = (ABS(fVehicleSpeed) < 0.42) ? 0.0f : fVehicleSpeed;

        bool bIsFrontWheelDrive =
            (FindPlayerVehicle(-1, false)->hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER) &&
            mod_HandlingManager.IsFrontWheelDrive(FindPlayerVehicle(-1, false)->pHandling->nVehicleID);

        if (FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_BMX && !bIsFrontWheelDrive &&
            fVehicleSpeed == 0.0f)
        {
            bApplyGas = true;
            bApplyBrake = true;
            bUsingOverride = true;
            return 0;
        }

        return PAD_BUTTON_PRESSED;
    }

    if (bUsingOverride == true)
    {
        bApplyGas = false;
        bApplyBrake = false;
        bUsingOverride = false;
    }

    return 0;
}

int16 CPad::GetBrake()
{
    if (DisablePlayerControls || bTrainPassenger)
        return 0;

    if (bRhythm)
        return 0;

    float fValue = 0.0f;
    if (CHID::IsPressed(HID_MAPPING_BRAKE, &fValue) == true)
        return fValue * 255.0f;

    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_BRAKE, NULL, 1) || bApplyBrake)
    {
        CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_BRAKE);
        return PAD_BUTTON_PRESSED;
    }

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH && GetButtonSquare())
        return PAD_BUTTON_PRESSED;

    return 0;
}

bool CPad::GetExitVehicle()
{
    if (DisablePlayerControls || bDisablePlayerEnterCar)
        return false;

    if (bRhythm || bDoorsLocked)
        return false;

    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_DROP_CRANE) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_DROP_CRANE)->GetEnabled())
        return false;

    return CTouchInterface::IsTouched(CTouchInterface::WIDGET_ENTER_CAR, NULL, 1);
}

bool CPad::ExitVehicleJustDown(bool bCheckTouch, CVehicle *pVehicle, bool bEntering, const CVector &vecVehicle)
{
    if (DisablePlayerControls || bDisablePlayerEnterCar || bRhythm || bDoorsLocked)
        return false;

    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_DROP_CRANE) &&
        CTouchInterface::GetWidget(CTouchInterface::WIDGET_DROP_CRANE)->GetEnabled())
        return false;

    if (bCheckTouch == true)
    {
        // the remote-controlled vehicle the player drives, if any, gives the button its vehicle type
        int nVehicleType = pVehicle ? pVehicle->GetVehicleType() : -1;
        if (CWorld::Players[0].pRemoteVehicle)
            nVehicleType = CWorld::Players[0].pRemoteVehicle->GetVehicleType();

        if (CWidgetButtonEnterCar *pWidgetButtonEnterCar =
                (CWidgetButtonEnterCar *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_ENTER_CAR))
            pWidgetButtonEnterCar->SetEnterCarVehicleType(nVehicleType, pVehicle ? pVehicle->hFlagsLocal : 0, bEntering,
                                                          vecVehicle, pVehicle ? pVehicle->GetModelIndex() : -1);

        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_ENTER_CAR, NULL, 1) == true)
        {
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_ENTER_CAR);
            return true;
        }
    }

    return false;
}

bool CPad::DropItemJustDown()
{
    if (DisablePlayerControls || bDisablePlayerEnterCar)
        return false;
    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_DROP_ITEM, NULL, 1);
}

bool PlayerIsEnteringCar()
{
    if (!FindPlayerPed(-1))
        return false;

    return FindPlayerPed(-1)->GetPedIntelligence()->FindTaskActiveByType(
               CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) ||
           FindPlayerPed(-1)->GetPedIntelligence()->FindTaskActiveByType(
               CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
}

Int32 CPad::GetWeapon(CPed *pPed, bool bShoulderPossible)
{
    if (DisablePlayerControls || bDisablePlayerFireWeapon || PlayerIsEnteringCar())
        return 0;

    if (pPed && pPed->GetWeapon())
    {
        int nUsesAttackButton = WeaponUsesAttackButton(pPed);
        bool bCarryingItem =
            pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY) != NULL;

        if (nUsesAttackButton && !bCarryingItem)
        {
            if (nUsesAttackButton == 1)
            {
                if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1))
                    return PAD_BUTTON_PRESSED;
            }
            else if (nUsesAttackButton == 2)
            {
                if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_ATTACK, NULL, 1))
                    return PAD_BUTTON_PRESSED;
            }
        }
        else if (TheCamera.IsTargetingActive() == true)
        {
            if (MobileSettings::IsLockOnMode() || CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
            {
                if (pPed->GetWeaponLockOnTarget() || !WeaponUsesTargetingButton())
                {
                    bool bJetpackButton = false;
                    if (pPed->GetPedIntelligence()->GetTaskJetPack() &&
                        CTouchInterface::IsTouched(CTouchInterface::WIDGET_VC_SHOOT_ALT, NULL, 1))
                        bJetpackButton = true;

                    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1) || bJetpackButton)
                        return PAD_BUTTON_PRESSED;
                }
                else if (WeaponUsesTargetingButton())
                {
                    bool bVCPressed = CTouchInterface::IsReleased(CTouchInterface::WIDGET_VC_SHOOT, NULL, 1);
                    bool bVCAltPressed = CTouchInterface::IsReleased(CTouchInterface::WIDGET_VC_SHOOT_ALT, NULL, 1);
                    if (bVCPressed || bVCAltPressed)
                        return PAD_BUTTON_PRESSED;
                }
            }
            else if (MobileSettings::IsFreeAimMode() == true)
            {
#ifdef SAMP_BUILD
                // Allow direct hold-to-fire on WIDGET_ATTACK for standard free-aim guns on mobile
                // (zero aimlock), alongside ADS shoot buttons WIDGET_VC_SHOOT / WIDGET_VC_SHOOT_ALT.
                if (!WeaponUsesTargetingButton() &&
                    CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1))
                    return PAD_BUTTON_PRESSED;
#endif
                bool bVCPressed = WeaponUsesTargetingButton()
                                      ? CTouchInterface::IsReleased(CTouchInterface::WIDGET_VC_SHOOT, NULL, 1)
                                      : CTouchInterface::IsTouched(CTouchInterface::WIDGET_VC_SHOOT, NULL, 1);
                bool bVCAltPressed = WeaponUsesTargetingButton()
                                         ? CTouchInterface::IsReleased(CTouchInterface::WIDGET_VC_SHOOT_ALT, NULL, 1)
                                         : CTouchInterface::IsTouched(CTouchInterface::WIDGET_VC_SHOOT_ALT, NULL, 1);
                if ((bVCPressed | bVCAltPressed) == true)
                    return PAD_BUTTON_PRESSED;
            }
        }
    }

    return 0;
}

int CPad::WeaponUsesAttackButton(CPed *pPlayerPed)
{
    // 1: the weapon fires with the attack button (thrown weapons, sprays, satchel charges); 2: it's used with it
    // (detonator, goggles)
    if (pPlayerPed && pPlayerPed->GetWeapon())
    {
        eWeaponType WeaponType = pPlayerPed->GetWeapon()->GetWeaponType();
        switch (WeaponType)
        {
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_TEARGAS:
        case WEAPONTYPE_MOLOTOV:
        case WEAPONTYPE_FLAMETHROWER:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        case WEAPONTYPE_SPRAYCAN:
        case WEAPONTYPE_EXTINGUISHER:
            return 1;
        case WEAPONTYPE_DETONATOR:
        case WEAPONTYPE_NIGHTVISION:
        case WEAPONTYPE_INFRARED:
            return 2;
        }
    }

    return 0;
}

bool CPad::WeaponUsesTargetingButton()
{
    if (FindPlayerPed(-1))
    {
        eWeaponType WeaponType = FindPlayerPed(-1)->GetWeapon()->GetWeaponType();
        switch (WeaponType)
        {
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_ROCKETLAUNCHER:
        case WEAPONTYPE_ROCKETLAUNCHER_HS:
        case WEAPONTYPE_CAMERA:
        case WEAPONTYPE_NIGHTVISION:
        case WEAPONTYPE_INFRARED:
            return true;
        }
    }

    return false;
}

bool CPad::WeaponJustDown(CPed *pPed, bool bShoulderPossible, bool bEnableTouch)
{
    if (DisablePlayerControls || bDisablePlayerFireWeapon || PlayerIsEnteringCar())
        return false;

    if (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPedIntelligence()->GetUsingParachute())
        return false;

    if (bEnableTouch == true)
    {
        int nUsesAttackButton = WeaponUsesAttackButton(pPed);

        bool bCarryingItem =
            pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY) != NULL;

        if (nUsesAttackButton && !bCarryingItem)
        {
            if (nUsesAttackButton == 1 && CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1))
                return true;
            else if (nUsesAttackButton == 2 && CTouchInterface::IsReleased(CTouchInterface::WIDGET_ATTACK, NULL, 1))
                return true;
        }
        else if (TheCamera.IsTargetingActive() == true)
        {
            bool bVCPressed = CTouchInterface::IsReleased(CTouchInterface::WIDGET_VC_SHOOT, NULL, 1);
            bool bVCAltPressed = CTouchInterface::IsReleased(CTouchInterface::WIDGET_VC_SHOOT_ALT, NULL, 1);
            if (bVCPressed || bVCAltPressed == true)
                return true;
        }
    }

    return false;
}

Int8 CPad::GetMeleeAttack()
{
    if (DisablePlayerControls)
        return 0;
    return CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1);
}

static float fStopAttackTimer;

// 0: none; 1: the attack button; 2: a double tap on it (touch) or the alternative attack (joypad)
Int8 CPad::MeleeAttackJustDown()
{
    if (DisablePlayerControls)
        return 0;

    if (PlayerIsEnteringCar())
        return 0;

    if (FindPlayerPed(-1) && FindPlayerPed(-1)->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW &&
        (CycleWeaponLeftJustDown() || CycleWeaponRightJustDown()))
        fStopAttackTimer = FindPlayerPed(-1)->GetPlayerData()->m_bStoppedMoving ? 1.3f : 0.3f;

    if (fStopAttackTimer > 0.0f)
    {
        fStopAttackTimer = MAX(fStopAttackTimer - CTimer::GetTimeStepInSeconds(), 0.0f);
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1);
        return 0;
    }

    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1))
        return 1;

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH &&
        CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_ATTACK, true, 1) == true)
    {
        CTouchInterface::ClearTapHistory(CTouchInterface::WIDGET_ATTACK);
        return 2;
    }

    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD &&
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_ENTER_TARGETING, NULL, 1) == true &&
        CHID::IsPressed(HID_MAPPING_ALT_ATTACK, NULL) == true)
    {
        CTouchInterface::ClearTapHistory(CTouchInterface::WIDGET_ATTACK);
        return 2;
    }

    return 0;
}

bool CPad::CycleWeaponLeftJustDown()
{
    if (DisablePlayerControls || bDisablePlayerCycleWeapon || CTimer::m_UserPause || CTimer::m_CodePause)
        return false;

#ifdef GTASA_WINDOWS
    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && CHID::IsJustPressed(HID_MAPPING_PREV_WEAPON))
        return true;
#endif

    // a swipe across the weapon icon, unless it's being held down for the stats
    if (CWidgetPlayerInfo *pWidgetPlayerInfo =
            (CWidgetPlayerInfo *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_PLAYER_INFO))
    {
        if (pWidgetPlayerInfo->GetTapHoldTime() < pWidgetPlayerInfo->GetHoldEffectPeriod() &&
            pWidgetPlayerInfo->PassesDisplayConditions() == true &&
            CTouchInterface::IsSwipedLeft(CTouchInterface::WIDGET_PLAYER_INFO, 1))
            return true;
    }

    return false;
}

bool CPad::CycleWeaponRightJustDown()
{
    if (DisablePlayerControls || bDisablePlayerCycleWeapon || CTimer::m_UserPause || CTimer::m_CodePause)
        return false;

#ifdef GTASA_WINDOWS
    if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && CHID::IsJustPressed(HID_MAPPING_NEXT_WEAPON))
        return true;
#endif

    // a swipe across the weapon icon, unless it's being held down for the stats
    if (CWidgetPlayerInfo *pWidgetPlayerInfo =
            (CWidgetPlayerInfo *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_PLAYER_INFO))
    {
        if (pWidgetPlayerInfo->GetTapHoldTime() < pWidgetPlayerInfo->GetHoldEffectPeriod() &&
            pWidgetPlayerInfo->PassesDisplayConditions() == true &&
            CTouchInterface::IsSwipedRight(CTouchInterface::WIDGET_PLAYER_INFO, 1))
            return true;
    }

    return false;
}

bool CPad::GetBlock()
{
    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD &&
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_ENTER_TARGETING, NULL, 1) == true &&
        CHID::IsPressed(HID_MAPPING_BLOCK, NULL))
        return true;

    return false;
}

int16 CPad::GetAccelerate()
{
    if (DisablePlayerControls || bTrainPassenger)
        return 0;

    if (bRhythm)
        return 0;

    float fValue = 0.0f;
    if (CHID::IsPressed(HID_MAPPING_ACCELERATE, &fValue) == true)
        return fValue * 255.0f;

    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ACCELERATE, NULL, 1) ||
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_DRIVE_HYBRID, NULL, 1) == true)
    {
        CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_ACCELERATE);
        return PAD_BUTTON_PRESSED;
    }

    if (FindPlayerVehicle(-1, false) && FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_PLANE &&
        bApplyGas)
    {
        CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_ACCELERATE);
        return PAD_BUTTON_PRESSED;
    }

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH && GetButtonCross())
        return PAD_BUTTON_PRESSED;

    return 0;
}

bool CPad::GetAccelerateJustDown()
{
    if (DisablePlayerControls)
        return false;

    if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_ACCELERATE, NULL, 1))
        return true;

    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_DRIVE_HYBRID, NULL, 1);
}

bool CPad::CycleCameraModeDownJustDown()
{
    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_CAM_TOGGLE, NULL, 1);
}

bool CPad::NextStationJustUp()
{
    if (DisablePlayerControls)
        return false;
    return CTouchInterface::IsSwipedRight(CTouchInterface::WIDGET_SWIPE_RADIO, 1);
}

bool CPad::LastStationJustUp()
{
    if (DisablePlayerControls)
        return false;
    return CTouchInterface::IsSwipedLeft(CTouchInterface::WIDGET_SWIPE_RADIO, 1);
}

bool CPad::WillBulletHitSomething(CPed *pPed)
{
    CVector vecBarrelPos(0.0f, 0.0f, 0.0f);
    pPed->GetTransformedBonePosition(vecBarrelPos, BONETAG_R_HAND, false);

    CVector vecSource(0.0f, 0.0f, 0.0f);
    CVector vecTarget(0.0f, 0.0f, 0.0f);
    TheCamera.Find3rdPersonCamTargetVector(
        CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), 1)->m_fWeaponRange, vecBarrelPos, vecSource,
        vecTarget);

    CEntity *pHitEntity = NULL;
    CColPoint colPoint;
    return CWorld::ProcessLineOfSight(vecSource, vecTarget, colPoint, pHitEntity, false, true, true, false, false,
                                      false, false, false);
}

static float m_fKeyboardEnterTargetingTime;
#ifdef SAMP_BUILD
static bool s_bFreeAimHoldFire = false;
#endif

int CPad::GetEnterTargeting()
{
    if (DisablePlayerControls)
        return 0;

    CPlayerPed *pPlayer = FindPlayerPed(-1);

    bool bCarryingItem =
        pPlayer->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY) != NULL;

    if (MobileSettings::IsLockOnMode() || CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        if (!bCarryingItem)
        {
            if (WeaponUsesTargetingButton())
            {
                if ((CHID::GetInputType() == HID_INPUT_TYPE_TOUCH || CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD) &&
                    CTouchInterface::IsReleased(CTouchInterface::WIDGET_ENTER_TARGETING, NULL, 1) == true)
                {
                    m_fKeyboardEnterTargetingTime = OS_TimeAccurate();
                    return 1;
                }

                if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD &&
                    CTouchInterface::IsTouched(CTouchInterface::WIDGET_ENTER_TARGETING, NULL, 1))
                    return 1;
            }
            else if (pPlayer->GetWeapon()->GetWeaponType() != WEAPONTYPE_KNIFE &&
                     pPlayer->GetWeapon()->GetWeaponType() != WEAPONTYPE_KATANA)
            {
                bool bJetpackButton = false;
                if (pPlayer->GetPedIntelligence()->GetTaskJetPack() &&
                    CTouchInterface::IsTouched(CTouchInterface::WIDGET_VC_SHOOT_ALT, NULL, 1))
                    bJetpackButton = true;

                if (CHID::IsPressed(HID_MAPPING_ENTER_AND_EXIT_TARGETING, NULL) == true &&
                    !pPlayer->GetWeaponLockOnTarget() &&
                    !(CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD && pPlayer->GetPedIntelligence()->GetTaskJetPack()))
                    return 1;

                if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1) || bJetpackButton)
                    return 1;
            }
        }
    }
    else if (MobileSettings::IsFreeAimMode() == true)
    {
        eWeaponType WeaponType = pPlayer->GetWeapon()->GetWeaponType();
        if (WeaponType != WEAPONTYPE_KNIFE && WeaponType != WEAPONTYPE_KATANA &&
            WeaponType != WEAPONTYPE_FLAMETHROWER && WeaponType != WEAPONTYPE_SPRAYCAN &&
            WeaponType != WEAPONTYPE_EXTINGUISHER && !bCarryingItem)
        {
#ifdef SAMP_BUILD
            // On mobile touch + PC keyboard, holding WIDGET_ATTACK enters free-aim and fires
            // immediately with zero lock-on (releasing auto-exits free-aim in GetExitTargeting).
            if (!WeaponUsesTargetingButton())
            {
                if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1))
                {
                    s_bFreeAimHoldFire = (CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD);
                    return 1;
                }
                if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD &&
                    CTouchInterface::IsTouched(CTouchInterface::WIDGET_ENTER_TARGETING, NULL, 1))
                {
                    s_bFreeAimHoldFire = false;
                    return 1;
                }
            }
#else
            if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && !WeaponUsesTargetingButton())
            {
                if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1) ||
                    CTouchInterface::IsTouched(CTouchInterface::WIDGET_ENTER_TARGETING, NULL, 1))
                    return 1;
            }
#endif

            if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_ENTER_TARGETING, NULL, 1) == true)
            {
#ifdef SAMP_BUILD
                s_bFreeAimHoldFire = false;
#endif
                m_fKeyboardEnterTargetingTime = OS_TimeAccurate();
                return 1;
            }
        }
    }
    return 0;
}

bool CPad::GetTarget(bool bCheckWidget)
{
    if (DisablePlayerControls || !bCheckWidget)
        return false;

    if (!FindPlayerVehicle(-1, false) || FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_PLANE)
        return false;

    if (bRocketLocked)
    {
        if (((CPlane *)FindPlayerVehicle(-1, false))->m_pLastMissileTarget)
            return true;

        bRocketLocked = false;
        return false;
    }

    ((CPlane *)FindPlayerVehicle(-1, false))->m_FireMissilePressedTime = 0;
    ((CPlane *)FindPlayerVehicle(-1, false))->m_pLastMissileTarget = NULL;
    bRocketLocked = true;
    return true;
}

bool CPad::GetExitTargeting()
{
    if (DisablePlayerControls)
        return false;

    if (CPlayerPed *pPlayer = FindPlayerPed(-1))
    {
        if (MobileSettings::IsLockOnMode() || CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
        {
            if (WeaponUsesTargetingButton())
            {
                if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH &&
                    CTouchInterface::IsReleased(CTouchInterface::WIDGET_EXIT_TARGETING, NULL, 1) == true)
                {
                    pPlayer->ClearWeaponTarget();
                    pPlayer->GetPlayerData()->m_bFreeAiming = false;
                    return true;
                }

                if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
                {
                    if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_EXIT_TARGETING, NULL, 1) == true &&
                        OS_TimeAccurate() - m_fKeyboardEnterTargetingTime > 0.25)
                    {
                        pPlayer->ClearWeaponTarget();
                        pPlayer->GetPlayerData()->m_bFreeAiming = false;
                        return true;
                    }
                    return false;
                }

                if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD &&
                    !CTouchInterface::IsTouched(CTouchInterface::WIDGET_EXIT_TARGETING, NULL, 1))
                {
                    pPlayer->ClearWeaponTarget();
                    pPlayer->GetPlayerData()->m_bFreeAiming = false;
                    return true;
                }
                return false;
            }

            if (CHID::IsReleased(HID_MAPPING_ENTER_AND_EXIT_TARGETING) == true &&
                !CHID::IsPressed(HID_MAPPING_ATTACK, NULL))
            {
                pPlayer->ClearWeaponTarget();
                pPlayer->GetPlayerData()->m_bFreeAiming = false;
                return true;
            }
            return false;
        }

        if (MobileSettings::IsFreeAimMode() != true)
            return false;

#ifdef GTASA_WINDOWS
        // On PC, aiming is hold-to-aim (RMB). Never leave m_bFreeAiming stuck true after
        // a quick RMB tap (<0.25s) or after releasing RMB, otherwise CPlayerPed::ProcessWeaponSwitch
        // blocks cycling back to fist or other weapons.
        if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        {
            if (CHID::IsPressed(HID_MAPPING_ENTER_AND_EXIT_TARGETING, NULL) ||
                CHID::IsPressed(HID_MAPPING_ATTACK, NULL))
                return false;
            pPlayer->ClearWeaponTarget();
            pPlayer->GetPlayerData()->m_bFreeAiming = false;
            return true;
        }
#endif

#ifdef SAMP_BUILD
        // On mobile touch:
        // 1. If entered via hold-to-fire WIDGET_ATTACK, exit free-aim immediately on finger release.
        // 2. If in toggled ADS and the player taps/holds Sprint, break out of ADS cleanly so
        //    they are never trapped unable to sprint/jump during PvP.
        if (CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
        {
            if (s_bFreeAimHoldFire && !CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1))
            {
                s_bFreeAimHoldFire = false;
                pPlayer->ClearWeaponTarget();
                pPlayer->GetPlayerData()->m_bFreeAiming = false;
                return true;
            }
            if (!s_bFreeAimHoldFire &&
                ((CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_SPRINT) &&
                  CTouchInterface::IsTouched(CTouchInterface::WIDGET_BUTTON_SPRINT, NULL, 1)) ||
                 (!CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_SPRINT) &&
                  CTouchInterface::IsTouched(CTouchInterface::WIDGET_SPRINT, NULL, 1))))
            {
                pPlayer->ClearWeaponTarget();
                pPlayer->GetPlayerData()->m_bFreeAiming = false;
                return true;
            }
        }
#endif

        if (CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD ||
            CTouchInterface::IsTouched(CTouchInterface::WIDGET_ATTACK, NULL, 1) ||
            CTouchInterface::IsTouched(CTouchInterface::WIDGET_ENTER_TARGETING, NULL, 1) || WeaponUsesTargetingButton())
        {
            // the swipe's and release's frame count: 1 for a weapon that fires, 0 for a melee one
            bool bShowWidget = true;
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(pPlayer->GetWeapon()->GetWeaponType(), pPlayer->GetWeaponSkill());
            bShowWidget = pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE;

#ifndef SAMP_BUILD
            if (CTouchInterface::IsSwiped(CTouchInterface::WIDGET_EXIT_TARGETING, bShowWidget))
                return false;
#endif
            if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_EXIT_TARGETING, NULL, bShowWidget) != true)
                return false;

            if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD &&
                !(OS_TimeAccurate() - m_fKeyboardEnterTargetingTime > 0.25))
                return false;
        }

#ifdef SAMP_BUILD
        s_bFreeAimHoldFire = false;
#endif
        pPlayer->ClearWeaponTarget();
        pPlayer->GetPlayerData()->m_bFreeAiming = false;
        return true;
    }
    else  // an else, not a return after the block: it keeps the original's block order
        return false;
}

bool CPad::ShiftTargetLeftJustDown()
{
    CPlayerPed *pPlayer = FindPlayerPed(-1);

    if (!DisablePlayerControls && pPlayer)
    {
        if (!CHID::Implements(HID_MAPPING_ALT_ATTACK))
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(pPlayer->GetWeapon()->GetWeaponType(), pPlayer->GetWeaponSkill());
            if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
                return false;
        }

        if (!pPlayer->GetPlayerData()->m_bFreeAiming &&
            CTouchInterface::IsSwipedLeft(CTouchInterface::WIDGET_LOOK, 1) == true)
        {
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_CYCLE_TARGETS);
            return true;
        }
    }

    return false;
}

bool CPad::ShiftTargetRightJustDown()
{
    CPlayerPed *pPlayer = FindPlayerPed(-1);

    if (!DisablePlayerControls && pPlayer)
    {
        if (!CHID::Implements(HID_MAPPING_ALT_ATTACK))
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(pPlayer->GetWeapon()->GetWeaponType(), pPlayer->GetWeaponSkill());
            if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
                return false;
        }

        if (!pPlayer->GetPlayerData()->m_bFreeAiming &&
            CTouchInterface::IsSwipedRight(CTouchInterface::WIDGET_LOOK, 1) == true)
        {
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_CYCLE_TARGETS);
            return true;
        }
    }

    return false;
}

bool CPad::GetDuck()
{
    if (DisablePlayerControls || bDisablePlayerDuck)
        return false;

    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_CROUCH))
    {
        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_BUTTON_CROUCH, NULL, 1) == true)
        {
            CTouchInterface::ClearTapHistory(CTouchInterface::WIDGET_BUTTON_CROUCH);
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_CROUCH);
            return true;
        }
    }
    else if (CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_PED_MOVE, true, 1) == true)
    {
        CTouchInterface::ClearTapHistory(CTouchInterface::WIDGET_PED_MOVE);
        CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_CROUCH);
        return true;
    }

    return false;
}

bool CPad::DuckJustDown(CPed *pPed)
{
    if (DisablePlayerControls || bDisablePlayerDuck || !pPed)
        return false;

    if (pPed->m_pAttachToEntity)
        return false;

    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_CROUCH))
    {
        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_BUTTON_CROUCH, NULL, 1) == true)
        {
            CTouchInterface::ClearTapHistory(CTouchInterface::WIDGET_BUTTON_CROUCH);
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_CROUCH);
            return true;
        }
    }
    else if (CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_PED_MOVE, true, 0) == true)
    {
        CTouchInterface::ClearTapHistory(CTouchInterface::WIDGET_PED_MOVE);
        CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_CROUCH);
        return true;
    }

    return false;
}

bool CPad::GetAutoClimb()
{
    if (!MobileSettings::Get(MS_AutoClimb))
        return false;

    if (GetLeftStickY() < -64)
        return true;

    CVector2D vecTouch(0.0f, 0.0f);

    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1) == true)
    {
        if (vecTouch.y < -32.0f)
        {
            if (CWidgetRegionMove *pWidgetMove =
                    (CWidgetRegionMove *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_PED_MOVE))
            {
                float fRadians = pWidgetMove->GetRadians();
                float fThreshold = 0.4f;

                if ((fRadians > 0.0f && fRadians < fThreshold) || fRadians > TWOPI - fThreshold)
                    return true;
            }
        }
    }

    return false;
}

bool CPad::GetAbortClimb()
{
    if (GetLeftStickY() > 64)
        return true;

    CVector2D vecTouch(0.0f, 0.0f);
    return CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1) && vecTouch.y > 32.0f;
}

bool CPad::GetBunnyHop()
{
    if (DisablePlayerControls || bDisablePlayerJump)
        return false;

    if (CHID::Implements(HID_MAPPING_BUNNY_HOP))
        return false;

    if (CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_ACCELERATE, true, 1))
        return true;

    return CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_DRIVE_HYBRID, true, 1);
}

bool CPad::GetBunnyHopDown()
{
    if (DisablePlayerControls || bDisablePlayerJump)
        return false;

    return CHID::IsPressed(HID_MAPPING_BUNNY_HOP, NULL);
}

bool CPad::GetJump()
{
    if (DisablePlayerControls || bDisablePlayerJump)
        return false;

    if (!TheCamera.IsTargetingActive() &&
        (CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_SPRINT, true, 1) ||
         CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_BUTTON_SPRINT, true, 1)))
        return true;

    return false;
}

bool CPad::JumpJustDown()
{
    if (DisablePlayerControls || bDisablePlayerJump || CRopes::IsPlayerControllingACrane())
        return false;

    if (!TheCamera.IsTargetingActive() &&
        (CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_SPRINT, true, 1) ||
         CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_BUTTON_SPRINT, false, 1)))
        return true;

    return false;
}

bool CPad::DiveJustDown()
{
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_DIVE))
    {
        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_BUTTON_DIVE, NULL, 1))
            return true;
    }
    else if (CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_PED_MOVE, true, 1) == true)
    {
        CTouchInterface::ClearTapHistory(CTouchInterface::WIDGET_PED_MOVE);
        return true;
    }

    return false;
}

bool CPad::SwimJumpJustDown()
{
    if (DisablePlayerControls)
        return false;

    if (TheCamera.IsTargetingActive())
        return false;

    if (CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_SPRINT, true, 1))
        return true;

    if (CHID::IsReleased(HID_MAPPING_JUMP))
        return true;

    if (CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_BUTTON_SWIM, false, 1) == true &&
        CHID::GetInputType() == HID_INPUT_TYPE_TOUCH)
        return true;

    return false;
}

bool CPad::GetSprint(int nSprintType)
{
    if (DisablePlayerControls)
        return false;

    if (CRopes::IsPlayerControllingACrane())
        return false;

    if (FindPlayerPed(-1) && FindPlayerPed(-1)->m_nPedFlags.bIsDucking &&
        FindPlayerPed(-1)->m_vecMoveSpeed.Magnitude2D() == 0.0f)
        return false;

    if (TheCamera.IsTargetingActive())
        return false;

    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_BUTTON_SPRINT))
    {
        if (nSprintType == SPRINT_ON_FOOT)
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_BUTTON_SPRINT, NULL, 1))
                return true;
        }
        else if ((nSprintType == SPRINT_ON_WATER || nSprintType == SPRINT_UNDER_WATER) &&
                 CTouchInterface::IsTouched(CTouchInterface::WIDGET_BUTTON_SWIM, NULL, 1))
            return true;
    }
    else if (nSprintType != SPRINT_ON_BMX && CTouchInterface::IsTouched(CTouchInterface::WIDGET_SPRINT, NULL, 1))
        return true;

    return false;
}

bool CPad::SprintJustDown()
{
    if (DisablePlayerControls || FindPlayerVehicle(-1, false) ||
        (FindPlayerPed(-1) && FindPlayerPed(-1)->GetPedIntelligence()->GetTaskSwim()) ||
        CRopes::IsPlayerControllingACrane())
        return false;

    if (!TheCamera.IsTargetingActive() && (CTouchInterface::IsReleased(CTouchInterface::WIDGET_SPRINT, NULL, 1) ||
                                           CTouchInterface::IsReleased(CTouchInterface::WIDGET_BUTTON_SPRINT, NULL, 1)))
        return true;

    return false;
}

int16 CPad::GetDisplayScreenRecord()
{
    if (DisablePlayerControls)
        return 0;

    if (bDisablePlayerDisplayVitalStats || CTimer::m_UserPause || CTimer::m_CodePause)
        return 0;

    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_REPLAY, NULL, 1);
}

int16 CPad::GetDisplayVitalStats(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;

    if (bDisablePlayerDisplayVitalStats || CTimer::m_UserPause || CTimer::m_CodePause)
        return 0;

    if (CHID::Use360ClassicVitalStatsHack())
        return 0;

    if (CTouchInterface::IsHeldDown(CTouchInterface::WIDGET_PLAYER_INFO, 1) == true)
    {
        CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_VIEW_STATS);
        return 1;
    }

    return 0;
}

bool CPad::CollectPickupJustDown()
{
    if (DisablePlayerControls)
        return false;

    CVector2D vecOut(0.0f, 0.0f);
    if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_SWAP_WEAPONS, &vecOut, -1))
        return true;

    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_PURCHASE, &vecOut, -1);
}

bool CPad::GetForceCameraBehindPlayer()
{
    if (DisablePlayerControls)
        return false;

    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD && CHID::Implements(HID_MAPPING_PHONE) == true &&
        CHID::IsPressed(HID_MAPPING_PHONE, NULL) == true &&
        CHID::IsPressed(HID_MAPPING_ENTER_AND_EXIT_TARGETING, NULL) != true)
        return true;

    return false;
}

static bool bZooming;
static float fLastDistance;

bool IsPinchZooming(bool bZoomIn)
{
    if (CWidgetRegionLook *pWidgetRegionLook =
            (CWidgetRegionLook *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_LOOK))
    {
        if (CTouchInterface::GetNumTouches() <= 1)
        {
            bZooming = false;
            return false;
        }
        if (CTouchInterface::GetNumTouches() >= 2)
        {
            float fCurrentDistance = pWidgetRegionLook->GetPinchDistance();
            if (bZooming == false)
            {
                bZooming = true;
                fLastDistance = fCurrentDistance;
            }
            if ((bZoomIn == true && fLastDistance - fCurrentDistance < -RsGlobal.screenWidth * 0.005f) ||
                (bZoomIn == false && fLastDistance - fCurrentDistance > RsGlobal.screenWidth * 0.005f))
            {
                fLastDistance = fCurrentDistance;
                return true;
            }
        }
    }

    return false;
}

bool CPad::SniperZoomIn()
{
    if (DisablePlayerControls)
        return false;

    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ZOOM_IN, NULL, 1) || IsPinchZooming(true))
        return true;

    return false;
}

bool CPad::SniperZoomOut()
{
    if (DisablePlayerControls)
        return false;

    if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_ZOOM_OUT, NULL, 1) || IsPinchZooming(false))
        return true;

    return false;
}

Int16 CPad::CinemaCamera()
{
    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_CAM_TOGGLE, NULL, 1) ? 128 : 0;
}

Int16 CPad::LookAroundLeftRight()
{
    if (DisablePlayerControls || CTimer::m_UserPause || CTimer::m_CodePause)
        return 0;

    float StickX = GetPad(0)->GetRightStickX();

    if (ABS(StickX) > 100.0f && !GetLookBehindForPed())
    {
        if (StickX > 0.0f)
            return (StickX - 100.0f) + 50.0f;
        else
            return (StickX + 100.0f) - 50.0f;
    }

    if (TheCamera.Cams[0].Using3rdPersonMouseCam() == true && ABS(StickX) > 50.0f)
    {
        if (StickX > 0.0f)
            return (StickX - 50.0f) * 0.5f;
        return (StickX + 50.0f) * 0.5f;
    }

    return 0;
}

Int16 CPad::LookAroundUpDown()
{
    Int16 StickY = GetPad(0)->GetRightStickY();

    if (MobileSettings::Get(MS_InvertLook))
        StickY = -StickY;

    if (ABS(StickY) > 100 && !GetLookBehindForPed())
    {
        if (StickY > 0)
            return StickY - 50;
        return StickY + 50;
    }

    if (TheCamera.Cams[0].Using3rdPersonMouseCam() == true && ABS(StickY) > 50)
    {
        if (StickY > 0)
            return (StickY - 50) * 0.5f;
        return (StickY + 50) * 0.5f;
    }

    return 0;
}

float CPad::AimWeaponLeftRight(CPed *pPed, bool *pbTouchInputX)
{
    if (DisablePlayerControls)
        return 0.0f;

    // a driver of an aircraft (or of a flying remote-controlled vehicle) doesn't aim
    if (CVehicle *playerVehicle = FindPlayerVehicle(-1, false))
    {
        if (!playerVehicle->IsPassenger(pPed))
        {
            if (playerVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                playerVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                return 0.0f;
            if (IsFlyingRCVehicle())
                return 0.0f;
        }
    }

    // on a joypad, the right stick works the hydraulics (GetCarGunUpDown, GetCarGunLeftRight)
    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        if (CVehicle *pVeh = FindPlayerVehicle(-1, false))
        {
            if (pVeh->hFlagsLocal & HF_HYDRAULICS_INSTALLED)
                return 0.0f;
        }
    }

    CVector2D vecTouch(0.0f, 0.0f);

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH || CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
    {
        if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_LOOK, &vecTouch, 1) != true)
            return 0.0f;
        if (pbTouchInputX && !CHID::IsPressed(HID_MAPPING_LOOK_X, NULL))
            *pbTouchInputX = true;
        return vecTouch.x;
    }

    else if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        if (CHID::IsPressed(HID_MAPPING_LOOK_X, NULL) == true)
            CTouchInterface::IsTouched(CTouchInterface::WIDGET_LOOK, &vecTouch, 1);

        if (CHID::IsPressed(HID_MAPPING_ENTER_AND_EXIT_TARGETING, NULL) ||
            CHID::IsPressed(HID_MAPPING_ATTACK, NULL) == true)
            vecTouch.x += GetFreeAimAssistance(pPed).x;

        if ((TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_ATTACHED ||
             TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR) &&
            CHID::IsPressed(HID_MAPPING_PED_MOVE_X, NULL) == true)
            CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1);

        float fSensitivity = MobileSettings::Get(MS_JoypadLookX) / 100.0f + 0.3f;

        return vecTouch.x * fSensitivity;
    }

    return 0.0f;
}

static CVector2D vecDebug(0.0f, 0.0f);

CVector2D CPad::GetFreeAimAssistance(CPed *pPlayerPed)
{
    // pulls a joypad's free aim towards the magnetised target while it's near the screen's centre, and drops the
    // lock-on target once it isn't
    CVector2D vecReturn(0.0f, 0.0f);

    if (pPlayerPed && pPlayerPed->GetMagnetizeTarget())
    {
        CEntity *pTarget = pPlayerPed->GetMagnetizeTarget();
        CVector vecTarget = pTarget->GetPosition();

        if (pTarget->GetIsTypePed())
        {
            CVector vecPedHead(0.0f, 0.0f, 0.0f);
            CVector vecPedFeet(0.0f, 0.0f, 0.0f);
            // computed and never used
            ((CPed *)pTarget)->GetHeadAndFootPositions(vecPedHead, vecPedFeet, true);
        }

        CVector vecScreen(0.0f, 0.0f, 0.0f);
        if (CSprite::CalcScreenCoors(vecTarget, &vecScreen, NULL, NULL, true, true) == true)
        {
            vecDebug = vecScreen;
            vecScreen.x = vecScreen.x / RsGlobal.screenWidth - 0.5f;
            vecScreen.y = vecScreen.y / RsGlobal.screenHeight - 0.5f;
            vecScreen.x += -0.025f;
            vecScreen.y += 0.085f;

            if (ABS(vecScreen.x) < 0.1f)
            {
                vecReturn.x = vecScreen.x * 512.0f;
                if ((pTarget->GetPosition() - pPlayerPed->GetPosition()).MagnitudeSqr() > 100.0f)
                    vecReturn.y = vecScreen.y * 512.0f;
            }
            else if (ABS(vecScreen.x) >= 0.1f)
                pPlayerPed->SetWeaponLockOnTarget(NULL);
        }
        else
            pPlayerPed->SetWeaponLockOnTarget(NULL);
    }

    return vecReturn;
}

Int16 CPad::AimWeaponUpDown(CPed *pPed, bool *pbTouchInputY)
{
    if (DisablePlayerControls)
        return 0;

    // a driver of an aircraft (or of a flying remote-controlled vehicle) doesn't aim
    if (CVehicle *playerVehicle = FindPlayerVehicle(-1, false))
    {
        if (!playerVehicle->IsPassenger(pPed))
        {
            if (playerVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                playerVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                return 0;
            if (IsFlyingRCVehicle())
                return 0;
        }
    }

    // on a joypad, the right stick works the hydraulics (GetCarGunUpDown, GetCarGunLeftRight)
    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        if (CVehicle *pVeh = FindPlayerVehicle(-1, false))
        {
            if (pVeh->hFlagsLocal & HF_HYDRAULICS_INSTALLED)
                return 0;
        }
    }

    CVector2D vecTouch(0.0f, 0.0f);

    if (CHID::GetInputType() == HID_INPUT_TYPE_TOUCH || CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD)
    {
        if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_LOOK, &vecTouch, 1) != true)
            return 0;
        if (pbTouchInputY && !CHID::IsPressed(HID_MAPPING_LOOK_Y, NULL))
            *pbTouchInputY = true;
        return MobileSettings::Get(MS_InvertLook) ? vecTouch.y : -vecTouch.y;
    }

    else if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        if (CHID::IsPressed(HID_MAPPING_LOOK_Y, NULL) == true)
            CTouchInterface::IsTouched(CTouchInterface::WIDGET_LOOK, &vecTouch, 1);

        if (CHID::IsPressed(HID_MAPPING_ENTER_AND_EXIT_TARGETING, NULL) ||
            CHID::IsPressed(HID_MAPPING_ATTACK, NULL) == true)
        {
            float freeAimY = GetFreeAimAssistance(pPed).y;
            vecTouch.y += MobileSettings::Get(MS_InvertLook) ? -freeAimY : freeAimY;
        }

        if ((TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_ATTACHED ||
             TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR) &&
            CHID::IsPressed(HID_MAPPING_PED_MOVE_Y, NULL) == true)
            CTouchInterface::IsTouched(CTouchInterface::WIDGET_PED_MOVE, &vecTouch, 1);

        float fSensitivity = MobileSettings::Get(MS_JoypadLookY) / 100.0f + 0.3f;

        return (MobileSettings::Get(MS_InvertLook) ? vecTouch.y : -vecTouch.y) * fSensitivity;
    }

    return 0;
}

void CPad::DebugFreeAim()
{
}

bool CPad::ConversationYesJustDown()
{
    if (DisablePlayerControls)
        return false;

    if (CWidgetRegionResponse *pWidget =
            (CWidgetRegionResponse *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_RESPONSE))
    {
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_RESPONSE, NULL, 1);
        if (pWidget->GetTapped())
            return true;
    }

    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_POSITIVE, NULL, 1);
}

bool CPad::ConversationNoJustDown()
{
    if (DisablePlayerControls)
        return false;

    if (CWidgetRegionResponse *pWidget =
            (CWidgetRegionResponse *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_RESPONSE))
    {
        CTouchInterface::IsTouched(CTouchInterface::WIDGET_RESPONSE, NULL, 1);
        if (pWidget->GetDoubleTapped())
            return true;
    }

    return CTouchInterface::IsReleased(CTouchInterface::WIDGET_NEGATIVE, NULL, 1);
}

bool CPad::GetGroupControlForward(bool bCheckWidget, bool bCheckAlt)
{
    if (DisablePlayerControls)
        return false;

    if (!CHud::bDrawingVitalStats && bCheckWidget)
    {
        if (bCheckAlt == true)
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_GANG_FOLLOW, NULL, 1))
                return true;
        }
        else if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_GANG_RECRUIT, NULL, 1) == true)
        {
            CWidgetHelpText::ConditionSatisfied(CWidgetHelpText::CONDITION_FLAG_RECRUIT_GANG_MEMBER);
            if (FindPlayerPed(-1))
                FindPlayerPed(-1)->ClearWeaponTarget();
            return true;
        }
    }

    return false;
}

bool CPad::GetGroupControlBack(bool bCheckWidget, bool bCheckAlt)
{
    if (DisablePlayerControls)
        return false;

    if (!CHud::bDrawingVitalStats && bCheckWidget)
    {
        if (bCheckAlt == true)
        {
            if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_GANG_HOLD_POSITION, NULL, 1))
                return true;
        }
        else if (CTouchInterface::IsTouched(CTouchInterface::WIDGET_GANG_IGNORE, NULL, 1))
            return true;
    }

    return false;
}

bool CPad::GroupControlForwardJustDown(bool bCheckWidget)
{
    if (DisablePlayerControls)
        return false;

    if (!CHud::bDrawingVitalStats && bCheckWidget &&
        CTouchInterface::IsReleased(CTouchInterface::WIDGET_GANG_FOLLOW, NULL, 1))
        return true;

    return false;
}

bool CPad::GroupControlBackJustDown(bool bCheckWidget)
{
    if (DisablePlayerControls)
        return false;

    if (!CHud::bDrawingVitalStats && bCheckWidget &&
        CTouchInterface::IsReleased(CTouchInterface::WIDGET_GANG_HOLD_POSITION, NULL, 1))
        return true;

    return false;
}

void LittleTest()
{
    static UInt32 Cunt;
    Cunt++;
}

char *CPad::EditString(char *pString, Int32 MaxStringLength)
{
    return NULL;
}

RwInt32 *CPad::EditCodesForControls(RwInt32 *pRwKeyCode, Int32 MaxCodeLength)
{
    Int32 Key;

    *pRwKeyCode = rsNULL;

    // the last key (then function key) pressed this frame
    for (Key = 0; Key < 255; Key++)
    {
        if (GetPad(0)->GetKeyJustDown(Key))
            *pRwKeyCode = Key;
    }

    int FunctionKeyCheck;
    for (FunctionKeyCheck = 0; FunctionKeyCheck < 12; FunctionKeyCheck++)
    {
        if (GetPad(0)->GetFunctionKeyJustDown(FunctionKeyCheck))
            *pRwKeyCode = rsF1 + FunctionKeyCheck;
    }

    // the DWARF: a table of OS keys and their RenderWare key codes (lines 4493-4497) that leaves no code; its 36
    // entries, and whatever read them, are unknown
    struct KeyMapping
    {
        OSKeyboardKey oskey;
        RwInt32 keyCode;
    };
    KeyMapping mappings[36];

    return pRwKeyCode;
}

bool CPad::UpdatePadsTillStable()
{
    return true;
}

bool CPad::GetEscapeJustDown()
{
#ifdef GTASA_WINDOWS
    if (LIB_KeyboardState(KK_ESCAPE) == OSPS_ButtonReleased)
        return true;
#endif

    if (!CTimer::m_UserPause && !CTimer::m_CodePause && !gMobileMenu.IsActive() &&
        CTouchInterface::IsReleased(CTouchInterface::WIDGET_RADAR, NULL, 1))
        return true;

    CWidget *pWidgetRadar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_RADAR);
    if (CTouchInterface::AnyWidgetsUsingAltBack() == true && (!pWidgetRadar || pWidgetRadar->GetEnabled() != true))
        return false;

    if (CHID::IsReleased(HID_MAPPING_RADAR))
        return true;

    return LIB_KeyboardState(KK_ESCAPE) == OSPS_ButtonReleased;
}
