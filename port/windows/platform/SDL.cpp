// Native Windows SDL2 + ANGLE (GLES2) platform layer for GTA:SA + Hookless SA-MP.
// Included by OSWrapperWindows.cpp.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_syswm.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "CefOsrWin.h"
#include "CefWebView2Win.h"

#ifdef _WIN32
// Force discrete NVIDIA / AMD GPU on dual-GPU (Optimus) systems so ANGLE D3D11
// runs on the NVIDIA GPU and NVIDIA ShadowPlay (Alt+F9 / Alt+F10 / Alt+Z) attaches cleanly.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_apk_file/nv_apk_file.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"

#ifdef SAMP_BUILD
#include "../../../port/samp/samp_engine_hooks.h"
#include "../../../port/samp/core/SampClient.h"
#include "../../../port/samp/reallife/OmpCefHandshake.h"
#include "../../../port/samp/reallife/CinematicCam.h"
#include "../../../port/samp/reallife/SampVoiceClient.h"
#include "../../../port/samp/ui/SampOverlay.h"
#include "../../../port/samp/ui/SampPauseMenu.h"
#endif
#include "../../../src/Code/Core/fileMgr.h"

bool DoInitGraphics = true;
char StorageRootBuffer[512];
char StorageBaseRootBuffer[512];

static char g_dataDir[512] = "./";
static SDL_Window *Window = NULL;
static SDL_GLContext Context = NULL;
static SDL_GameController *Controllers[4];

static bool g_isBorderlessFullscreen = true;

// Window & GLES2 (via ANGLE Direct3D 11)

bool NVEventEGLInit()
{
    if (Window)
        return true;

#ifdef _WIN32
    _putenv_s("ANGLE_DEFAULT_PLATFORM", "d3d11");
#endif
    SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_MODE_WARP, "0");
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);

    SDL_Rect displayBounds{0, 0, windowSize[0], windowSize[1]};
    SDL_GetDisplayBounds(0, &displayBounds);

    const char *envWin = getenv("GTASA_WINDOWED");
    bool startWindowed = (envWin && envWin[0] == '1');
    const char *envName = getenv("SAMP_NAME");
    char title[160];
    if (envName && envName[0]) {
        snprintf(title, sizeof(title), "Real Life Roleplay - %s", envName);
    } else {
        snprintf(title, sizeof(title), "Real Life Roleplay - Hookless SA-MP (PC)");
    }

    if (startWindowed) {
        int wx = SDL_WINDOWPOS_CENTERED;
        int wy = SDL_WINDOWPOS_CENTERED;
        int ww = 940;
        int wh = 540;
        const char *sx = getenv("GTASA_WIN_X");
        const char *sy = getenv("GTASA_WIN_Y");
        const char *sw = getenv("GTASA_WIN_W");
        const char *sh = getenv("GTASA_WIN_H");
        if (sx && sx[0]) wx = atoi(sx);
        if (sy && sy[0]) wy = atoi(sy);
        if (sw && sw[0]) ww = atoi(sw);
        if (sh && sh[0]) wh = atoi(sh);
        windowSize[0] = ww;
        windowSize[1] = wh;
        Window = SDL_CreateWindow(title, wx, wy, ww, wh, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
        g_isBorderlessFullscreen = false;
    } else {
        windowSize[0] = displayBounds.w;
        windowSize[1] = displayBounds.h;
        Window = SDL_CreateWindow(title,
                                  displayBounds.x, displayBounds.y,
                                  windowSize[0], windowSize[1],
                                  SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP);
        g_isBorderlessFullscreen = true;
    }
    if (Window && !(Context = SDL_GL_CreateContext(Window)))
    {
        // Fallback cleanly to non-MSAA if the GPU/driver rejects 4x MSAA on ANGLE GLES2
        SDL_DestroyWindow(Window);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
        Window = SDL_CreateWindow(title,
                                  startWindowed ? SDL_WINDOWPOS_CENTERED : displayBounds.x,
                                  startWindowed ? SDL_WINDOWPOS_CENTERED : displayBounds.y,
                                  windowSize[0], windowSize[1],
                                  startWindowed ? (SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE)
                                                : (SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP));
        if (Window) Context = SDL_GL_CreateContext(Window);
    }
    if (!Window || !Context)
    {
        fprintf(stderr, "couldn't create SDL/ANGLE window: %s\n", SDL_GetError());
        exit(1);
    }
    SDL_GetWindowSize(Window, &windowSize[0], &windowSize[1]);
    SDL_GL_SetSwapInterval(0);
    SDL_GL_MakeCurrent(Window, NULL);
    printf("[GTASA-Win] SDL/ANGLE borderless fullscreen window + GLES2 context created (%dx%d)\n", windowSize[0], windowSize[1]);
#if defined(_WIN32) && defined(SAMP_BUILD)
    {
        SDL_SysWMinfo wmInfo;
        SDL_VERSION(&wmInfo.version);
        if (SDL_GetWindowWMInfo(Window, &wmInfo))
        {
            if (CefOsrWin::Init(wmInfo.info.win.window, windowSize[0], windowSize[1]))
            {
                SampGetEngineHooks().on_render_cef_2d = CefOsrWin::RenderRW;
            }
            else
            {
                CefWebView2Win::Init(wmInfo.info.win.window);
            }
        }
    }
#endif
    return true;
}

void NVEventEGLMakeCurrent()
{
    SDL_GL_MakeCurrent(Window, Context);
    SDL_GL_SetSwapInterval(0);
}

void NVEventEGLUnmakeCurrent()
{
    SDL_GL_MakeCurrent(Window, NULL);
}

void NVEventEGLSwapBuffers()
{
    SDL_GL_SwapWindow(Window);
}

// eglGetProcAddress is provided directly by ANGLE's libEGL.dll.

// Keyboard

static OSKeyboardKey KeyFromScancode(SDL_Scancode code)
{
    if (code >= SDL_SCANCODE_F1 && code <= SDL_SCANCODE_F12)
        return (OSKeyboardKey)(KK_F1 + (code - SDL_SCANCODE_F1));
    if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_9)
        return (OSKeyboardKey)(KK_1 + (code - SDL_SCANCODE_1));
    switch (code)
    {
#define KEY(sdl, kk) case SDL_SCANCODE_##sdl: return KK_##kk
    KEY(ESCAPE, ESCAPE); KEY(GRAVE, TILDE); KEY(0, 0); KEY(MINUS, MINUS); KEY(EQUALS, EQUALS);
    KEY(BACKSPACE, BACKSPACE); KEY(TAB, TAB); KEY(Q, Q); KEY(W, W); KEY(E, E); KEY(R, R); KEY(T, T); KEY(Y, Y);
    KEY(U, U); KEY(I, I); KEY(O, O); KEY(P, P); KEY(LEFTBRACKET, LEFTBRACKET); KEY(RIGHTBRACKET, RIGHTBRACKET);
    KEY(BACKSLASH, BACKSLASH); KEY(CAPSLOCK, CAPSLOCK); KEY(A, A); KEY(S, S); KEY(D, D); KEY(F, F); KEY(G, G);
    KEY(H, H); KEY(J, J); KEY(K, K); KEY(L, L); KEY(SEMICOLON, SEMICOLON); KEY(APOSTROPHE, APOSTROPHE);
    KEY(RETURN, ENTER); KEY(LSHIFT, LEFTSHIFT); KEY(Z, Z); KEY(X, X); KEY(C, C); KEY(V, V); KEY(B, B); KEY(N, N);
    KEY(M, M); KEY(COMMA, COMMA); KEY(PERIOD, PERIOD); KEY(SLASH, FORWARDSLASH); KEY(RSHIFT, RIGHTSHIFT);
    KEY(LCTRL, LEFTCONTROL); KEY(LALT, LEFTALT); KEY(SPACE, SPACE); KEY(RALT, RIGHTALT); KEY(RCTRL, RIGHTCONTROL);
    KEY(PRINTSCREEN, PRINTSCREEN); KEY(PAUSE, PAUSE); KEY(INSERT, INSERT); KEY(DELETE, DELETE); KEY(HOME, HOME);
    KEY(END, END); KEY(PAGEUP, PAGEUP); KEY(PAGEDOWN, PAGEDOWN); KEY(UP, ARROWUP); KEY(DOWN, ARROWDOWN);
    KEY(LEFT, ARROWLEFT); KEY(RIGHT, ARROWRIGHT); KEY(KP_DIVIDE, NPDIVIDE); KEY(KP_MULTIPLY, NPMULTIPLY);
    KEY(KP_MINUS, NPMINUS); KEY(KP_7, NP7); KEY(KP_8, NP8); KEY(KP_9, NP9); KEY(KP_PLUS, PLUS); KEY(KP_4, NP4);
    KEY(KP_5, NP5); KEY(KP_6, NP6); KEY(KP_1, NP1); KEY(KP_2, NP2); KEY(KP_3, NP3); KEY(KP_0, NP0);
    KEY(KP_PERIOD, NPPERIOD); KEY(KP_ENTER, ENTER);
#undef KEY
    default:
        return KK_MAX;
    }
}

static int32_t SdlScancodeToWinVk(SDL_Scancode sc)
{
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return 'A' + (sc - SDL_SCANCODE_A);
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return '1' + (sc - SDL_SCANCODE_1);
    if (sc == SDL_SCANCODE_0) return '0';
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return 0x70 + (sc - SDL_SCANCODE_F1);
    switch (sc)
    {
    case SDL_SCANCODE_TAB: return 0x09;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER: return 0x0D;
    case SDL_SCANCODE_ESCAPE: return 0x1B;
    case SDL_SCANCODE_SPACE: return 0x20;
    case SDL_SCANCODE_BACKSPACE: return 0x08;
    case SDL_SCANCODE_PAGEUP: return 0x21;
    case SDL_SCANCODE_PAGEDOWN: return 0x22;
    case SDL_SCANCODE_END: return 0x23;
    case SDL_SCANCODE_HOME: return 0x24;
    case SDL_SCANCODE_LEFT: return 0x25;
    case SDL_SCANCODE_UP: return 0x26;
    case SDL_SCANCODE_RIGHT: return 0x27;
    case SDL_SCANCODE_DOWN: return 0x28;
    case SDL_SCANCODE_INSERT: return 0x2D;
    case SDL_SCANCODE_DELETE: return 0x2E;
    case SDL_SCANCODE_SEMICOLON: return 0xBA;
    case SDL_SCANCODE_EQUALS: return 0xBB;
    case SDL_SCANCODE_COMMA: return 0xBC;
    case SDL_SCANCODE_MINUS: return 0xBD;
    case SDL_SCANCODE_PERIOD: return 0xBE;
    case SDL_SCANCODE_SLASH: return 0xBF;
    case SDL_SCANCODE_GRAVE: return 0xC0;
    case SDL_SCANCODE_LEFTBRACKET: return 0xDB;
    case SDL_SCANCODE_BACKSLASH: return 0xDC;
    case SDL_SCANCODE_RIGHTBRACKET: return 0xDD;
    case SDL_SCANCODE_APOSTROPHE: return 0xDE;
    case SDL_SCANCODE_LSHIFT:
    case SDL_SCANCODE_RSHIFT: return 0x10;
    case SDL_SCANCODE_LCTRL:
    case SDL_SCANCODE_RCTRL: return 0x11;
    case SDL_SCANCODE_LALT:
    case SDL_SCANCODE_RALT: return 0x12;
    case SDL_SCANCODE_CAPSLOCK: return 0x14;
    case SDL_SCANCODE_KP_0: return 0x60;
    case SDL_SCANCODE_KP_1: return 0x61;
    case SDL_SCANCODE_KP_2: return 0x62;
    case SDL_SCANCODE_KP_3: return 0x63;
    case SDL_SCANCODE_KP_4: return 0x64;
    case SDL_SCANCODE_KP_5: return 0x65;
    case SDL_SCANCODE_KP_6: return 0x66;
    case SDL_SCANCODE_KP_7: return 0x67;
    case SDL_SCANCODE_KP_8: return 0x68;
    case SDL_SCANCODE_KP_9: return 0x69;
    case SDL_SCANCODE_KP_MULTIPLY: return 0x6A;
    case SDL_SCANCODE_KP_PLUS: return 0x6B;
    case SDL_SCANCODE_KP_MINUS: return 0x6D;
    case SDL_SCANCODE_KP_PERIOD: return 0x6E;
    case SDL_SCANCODE_KP_DIVIDE: return 0x6F;
    default: return 0;
    }
}

static uint32_t BuildCefModifiers(uint16_t sdlMod, uint32_t mouseMask)
{
    uint32_t m = 0;
    if (sdlMod & KMOD_CAPS)  m |= (1u << 0);  // EVENTFLAG_CAPS_LOCK_ON
    if (sdlMod & KMOD_SHIFT) m |= (1u << 1);  // EVENTFLAG_SHIFT_DOWN
    if (sdlMod & KMOD_CTRL)  m |= (1u << 2);  // EVENTFLAG_CONTROL_DOWN
    if (sdlMod & KMOD_ALT)   m |= (1u << 3);  // EVENTFLAG_ALT_DOWN
    if (mouseMask & SDL_BUTTON_LMASK) m |= (1u << 4); // EVENTFLAG_LEFT_MOUSE_BUTTON
    if (mouseMask & SDL_BUTTON_MMASK) m |= (1u << 5); // EVENTFLAG_MIDDLE_MOUSE_BUTTON
    if (mouseMask & SDL_BUTTON_RMASK) m |= (1u << 6); // EVENTFLAG_RIGHT_MOUSE_BUTTON
    if (sdlMod & KMOD_NUM)   m |= (1u << 8);  // EVENTFLAG_NUM_LOCK_ON
    return m;
}

static bool g_gameKeyDown[KK_MAX] = {};

static void ReleaseGameKey(OSKeyboardKey kk)
{
    if (kk >= 0 && kk < KK_MAX && g_gameKeyDown[kk])
    {
        g_gameKeyDown[kk] = false;
        OS_KeyboardEventInfo info{};
        info.key = kk;
        info.keyChar = 0;
        LIB_InputEvent(OSET_KeyboardUp, &info);
    }
}

static void ReleaseAllGameKeys()
{
    for (int k = 0; k < KK_MAX; ++k)
    {
        if (g_gameKeyDown[k])
        {
            g_gameKeyDown[k] = false;
            OS_KeyboardEventInfo info{};
            info.key = (OSKeyboardKey)k;
            info.keyChar = 0;
            LIB_InputEvent(OSET_KeyboardUp, &info);
        }
    }
#ifdef SAMP_BUILD
    // Release any latched raw SA-MP keys (Ctrl/Space/Alt/Shift/C/F/Q/E/Tab)
    static const int kRawVks[] = {0x09, 'C', 0x14, 0x11, 0x20, 'F', 0x0D, 'E', 'Q', '2', 0x6B, 0x12, 0x10, 0x68, 0x62, 0x64, 0x66};
    for (int vk : kRawVks)
        samp::OnRawKey(vk, false);
#endif
}

static void SendKey(const SDL_KeyboardEvent &key)
{
    if (key.repeat)
        return;
    OS_KeyboardEventInfo info;
    info.key = KeyFromScancode(key.keysym.scancode);
    if (info.key == KK_MAX)
        return;
    info.keyChar = key.keysym.sym < 128 ? key.keysym.sym : 0;
    if (key.state == SDL_PRESSED)
    {
        g_gameKeyDown[info.key] = true;
        LIB_InputEvent(OSET_KeyboardDown, &info);
    }
    else
    {
        g_gameKeyDown[info.key] = false;
        LIB_InputEvent(OSET_KeyboardUp, &info);
    }
}

void OS_KeyboardRequest(int show) {}
bool OS_KeyboardIsSoftVisible() { return false; }

// Pointer / Mouse

static int MouseX, MouseY;
static volatile bool PointerLocked;
static volatile int LockedMoveX, LockedMoveY;

static void SendMouseMove(int x, int y)
{
#ifdef SAMP_BUILD
    SampHook_OnTouchEvent(3, 0, x, y);
#endif
    OS_PointerMoveEventInfo info;
    info.deviceId = 0;
    info.lastX = MouseX;
    info.lastY = MouseY;
    info.x = MouseX = x;
    info.y = MouseY = y;
    info.time = OS_TimeAccurate();
    info.force = 0.0f;
    LIB_InputEvent(OSET_PointerMove, &info);
}

static void SendMouseButton(const SDL_MouseButtonEvent &button)
{
#ifdef SAMP_BUILD
    if (button.button == SDL_BUTTON_LEFT)
    {
        int action = (button.state == SDL_PRESSED) ? 2 : 1;
        if (SampHook_OnTouchEvent(action, 0, button.x, button.y))
            return;
    }
#endif
    OS_PointerButtonEventInfo info;
    info.deviceId = 0;
    switch (button.button)
    {
    case SDL_BUTTON_LEFT: info.buttonId = 0; break;
    case SDL_BUTTON_RIGHT: info.buttonId = 1; break;
    case SDL_BUTTON_MIDDLE: info.buttonId = 2; break;
    default: return;
    }
    info.x = MouseX;
    info.y = MouseY;
    info.time = OS_TimeAccurate();
    info.force = 0.0f;
    info.state = button.state == SDL_PRESSED ? OSPS_ButtonPressed : OSPS_ButtonReleased;
    LIB_InputEvent(OSET_PointerButton, &info);
}

static void SendMouseWheel(int amount)
{
    OS_PointerWheelInfo info;
    info.deviceId = 0;
    info.time = OS_TimeAccurate();
    info.fWheelDelta = amount;
    LIB_InputEvent(OSET_PointerWheel, &info);
}

void AND_TouchInitialize() {}
int OS_PointerGetNumber() { return 1; }

#ifdef GTASA_WINDOWS
extern void LIB_PointerSyncImmediate(int deviceIndex, int x, int y);
#endif

void OS_PointerLock(bool bLock)
{
#ifdef SAMP_BUILD
    if (SampOverlay::IsInputCaptured())
        bLock = false;
#ifdef _WIN32
    if (CefOsrWin::IsInteractive())
        bLock = false;
#endif
#endif
    PointerLocked = bLock;
    if (bLock)
    {
        int x = __sync_lock_test_and_set(&LockedMoveX, 0);
        int y = __sync_lock_test_and_set(&LockedMoveY, 0);
        int targetX = OS_ScreenGetWidth() / 2 + x;
        int targetY = OS_ScreenGetHeight() / 2 + y;
        MouseX = targetX;
        MouseY = targetY;
#ifdef GTASA_WINDOWS
        LIB_PointerSyncImmediate(0, targetX, targetY);
#else
        SendMouseMove(targetX, targetY);
#endif
    }
}

OSPointingDevice OS_PointerGetType(int deviceIndex)
{
    return deviceIndex == 0 ? OSPD_Mouse : OSPD_Invalid;
}

void AND_KeyboardInitialize() {}
void AND_KeyboardEvent(bool pressed, int keyCode, int metaState, bool forceHandle) {}
void AND_TouchEvent(int actionType, int trackNum, int x, int y) {}

// Gamepads

static void OpenControllers()
{
    for (int i = 0; i < 4; i++)
    {
        if (Controllers[i] && !SDL_GameControllerGetAttached(Controllers[i]))
        {
            SDL_GameControllerClose(Controllers[i]);
            Controllers[i] = NULL;
        }
    }
    for (int joystick = 0; joystick < SDL_NumJoysticks(); joystick++)
    {
        if (!SDL_IsGameController(joystick))
            continue;
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(joystick);
        int slot = -1;
        for (int i = 3; i >= 0; i--)
        {
            if (Controllers[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(Controllers[i])) == id)
            {
                slot = -2;
                break;
            }
            if (!Controllers[i])
                slot = i;
        }
        if (slot >= 0)
            Controllers[slot] = SDL_GameControllerOpen(joystick);
    }
}

int WarGamepad_GetGamepadType(int padId)
{
    return Controllers[padId] ? OSGT_Xbox360 : -1;
}

int WarGamepad_GetGamepadButtons(int padId)
{
    static const SDL_GameControllerButton buttons[] = {
        SDL_CONTROLLER_BUTTON_A,          SDL_CONTROLLER_BUTTON_B,           SDL_CONTROLLER_BUTTON_X,
        SDL_CONTROLLER_BUTTON_Y,          SDL_CONTROLLER_BUTTON_START,       SDL_CONTROLLER_BUTTON_BACK,
        SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_DPAD_UP,
        SDL_CONTROLLER_BUTTON_DPAD_DOWN,  SDL_CONTROLLER_BUTTON_DPAD_LEFT,   SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
        SDL_CONTROLLER_BUTTON_LEFTSTICK,  SDL_CONTROLLER_BUTTON_RIGHTSTICK,
    };
    int mask = 0;
    if (Controllers[padId])
    {
        for (int i = 0; i < 14; i++)
        {
            if (SDL_GameControllerGetButton(Controllers[padId], buttons[i]))
                mask |= 1 << i;
        }
    }
    return mask;
}

float WarGamepad_GetGamepadAxis(int padId, int axisID)
{
    static const SDL_GameControllerAxis axes[] = {
        SDL_CONTROLLER_AXIS_LEFTX,       SDL_CONTROLLER_AXIS_LEFTY,        SDL_CONTROLLER_AXIS_RIGHTX,
        SDL_CONTROLLER_AXIS_RIGHTY,      SDL_CONTROLLER_AXIS_TRIGGERLEFT,  SDL_CONTROLLER_AXIS_TRIGGERRIGHT,
    };
    if (!Controllers[padId] || axisID < 0 || axisID >= 6)
        return 0.0f;
    return SDL_GameControllerGetAxis(Controllers[padId], axes[axisID]) / 32767.0f;
}

void WarGamepad_GetGamepadTrack(int padId, int trackId, int *x, int *y)
{
    *x = *y = 0;
}

// Events

static int StartupEvent = 0;
bool WindowsInputIsTouch();

static void UpdateInputMode()
{
    static bool relative;
    bool wantRelative = PointerLocked;
#ifdef SAMP_BUILD
    bool uiCaptured = SampOverlay::IsInputCaptured();
#ifdef _WIN32
    static bool prevCefInteractive = false;
    bool cefInteractive = false;
    if (CefOsrWin::IsActive())
    {
        CefOsrWin::Tick();
        cefInteractive = CefOsrWin::IsInteractive();
    }
    else
    {
        CefWebView2Win::Tick();
        cefInteractive = CefWebView2Win::IsVisible();
        if (prevCefInteractive && !cefInteractive && Window)
        {
            SDL_RaiseWindow(Window);
        }
    }
    if (cefInteractive)
        uiCaptured = true;
    prevCefInteractive = cefInteractive;
#endif
    static bool prevUiCaptured = false;
    if (uiCaptured && !prevUiCaptured)
    {
        // Flush any held movement/driving keys when chat, dialog, pause menu, or CEF opens
        ReleaseAllGameKeys();
    }
    prevUiCaptured = uiCaptured;
    if (uiCaptured)
    {
        wantRelative = false;
        if (!SDL_IsTextInputActive()) SDL_StartTextInput();
        SDL_ShowCursor(SDL_ENABLE);
    }
    else
    {
        if (SDL_IsTextInputActive()) SDL_StopTextInput();
    }
#endif
    if (wantRelative != relative)
    {
        relative = wantRelative;
        SDL_SetRelativeMouseMode(relative ? SDL_TRUE : SDL_FALSE);
    }
}

int32_t NVEventGetNextEvent(NVEvent *ev, int waitMSecs)
{
    if (StartupEvent < 2)
    {
        if (StartupEvent++ == 0)
        {
            ev->m_type = NV_EVENT_WINDOW_SIZE;
            ev->m_data.m_size.m_w = windowSize[0];
            ev->m_data.m_size.m_h = windowSize[1];
        }
        else
            ev->m_type = NV_EVENT_RESUME;
        return true;
    }

    UpdateInputMode();

    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        switch (event.type)
        {
        case SDL_QUIT:
#if defined(_WIN32) && defined(SAMP_BUILD)
            if (CefOsrWin::IsActive()) CefOsrWin::Shutdown();
            else CefWebView2Win::Shutdown();
#endif
            ev->m_type = NV_EVENT_QUIT;
            return true;
        case SDL_WINDOWEVENT:
#if defined(_WIN32) && defined(SAMP_BUILD)
            if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED && CefOsrWin::IsActive())
            {
                CefOsrWin::OnWindowFocusChanged(true);
            }
            else if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            {
                if (CefOsrWin::IsActive()) CefOsrWin::OnWindowFocusChanged(false);
                // Release all held game & modifier keys on Alt+Tab / focus loss so WASD never stick
                ReleaseAllGameKeys();
                SampVoiceClient::SetTalking(false);
            }
#endif
            if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
            {
#if defined(_WIN32) && defined(SAMP_BUILD)
                if (CefOsrWin::IsActive()) CefOsrWin::Resize(event.window.data1, event.window.data2);
                else CefWebView2Win::Resize(event.window.data1, event.window.data2);
#endif
                ev->m_type = NV_EVENT_WINDOW_SIZE;
                ev->m_data.m_size.m_w = event.window.data1;
                ev->m_data.m_size.m_h = event.window.data2;
                return true;
            }
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            if (event.type == SDL_KEYDOWN && !event.key.repeat &&
                event.key.keysym.scancode == SDL_SCANCODE_RETURN &&
                (event.key.keysym.mod & KMOD_ALT) && Window)
            {
                g_isBorderlessFullscreen = !g_isBorderlessFullscreen;
                if (g_isBorderlessFullscreen)
                {
                    SDL_SetWindowFullscreen(Window, SDL_WINDOW_FULLSCREEN_DESKTOP);
                }
                else
                {
                    SDL_SetWindowFullscreen(Window, 0);
                    SDL_SetWindowBordered(Window, SDL_TRUE);
                    SDL_SetWindowResizable(Window, SDL_TRUE);
                    SDL_SetWindowSize(Window, 1280, 720);
                    SDL_SetWindowPosition(Window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
                }
                SDL_GL_SetSwapInterval(0);
#if defined(_WIN32) && defined(SAMP_BUILD)
                int curW = 0, curH = 0;
                SDL_GetWindowSize(Window, &curW, &curH);
                if (CefOsrWin::IsActive()) CefOsrWin::Resize(curW, curH);
                else CefWebView2Win::Resize(curW, curH);
#endif
                break;
            }
            // Always release a key from GTA:SA on KEYUP if it was previously pressed in-game,
            // even if Alt, Chat, Pause Menu, or CEF became active while the key was held.
            if (event.type == SDL_KEYUP)
            {
                OSKeyboardKey upKk = KeyFromScancode(event.key.keysym.scancode);
                if (upKk < KK_MAX && g_gameKeyDown[upKk])
                {
                    ReleaseGameKey(upKk);
                }
            }
            // Let Alt+<key> system/overlay hotkeys (NVIDIA Alt+F9 Record, Alt+F10 Instant Replay,
            // Alt+Z Overlay, Alt+R Perf HUD) pass through on KEYDOWN without triggering SA-MP keys.
            // Plain Alt press/release still reaches samp::OnRawKey (KEY_WALK), and KEYUP always releases.
            if (event.type == SDL_KEYDOWN && (event.key.keysym.mod & KMOD_ALT) &&
                event.key.keysym.scancode != SDL_SCANCODE_LALT &&
                event.key.keysym.scancode != SDL_SCANCODE_RALT &&
                event.key.keysym.scancode != SDL_SCANCODE_W &&
                event.key.keysym.scancode != SDL_SCANCODE_A &&
                event.key.keysym.scancode != SDL_SCANCODE_S &&
                event.key.keysym.scancode != SDL_SCANCODE_D)
            {
                break;
            }
#if defined(_WIN32) && defined(SAMP_BUILD)
            if (event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.scancode == SDL_SCANCODE_F11)
            {
                if (CefOsrWin::IsActive()) CefOsrWin::ToggleVisible();
                else CefWebView2Win::ToggleVisible();
                SampOverlay::AddChatMessage(0x33CCFFFF, "[CEF] Toggled CEF overlay visibility (press F11 again to toggle back).");
                break;
            }
            if (CinematicCam::IsFlyControlActive())
            {
                int32_t vk = SdlScancodeToWinVk(event.key.keysym.scancode);
                if (event.type == SDL_KEYDOWN && !event.key.repeat &&
                    (event.key.keysym.scancode == SDL_SCANCODE_TAB || event.key.keysym.scancode == SDL_SCANCODE_ESCAPE))
                {
                    OmpCefHandshake::SendClientEventJson(1975, "cam:cmd", "[\"fly\",0,0]");
                    break;
                }
                if (vk != 0)
                {
                    CinematicCam::OnRawKey(vk, event.type == SDL_KEYDOWN);
                }
                break;
            }
            if (CefOsrWin::IsActive())
            {
                if (CefOsrWin::IsInteractive() && !SampOverlay::IsInputCaptured())
                {
                    int32_t vk = SdlScancodeToWinVk(event.key.keysym.scancode);
                    uint32_t cefMods = BuildCefModifiers(event.key.keysym.mod, SDL_GetMouseState(NULL, NULL));
                    if (event.key.repeat) cefMods |= (1u << 13); // EVENTFLAG_IS_REPEAT
                    if (event.key.keysym.scancode >= SDL_SCANCODE_KP_DIVIDE &&
                        event.key.keysym.scancode <= SDL_SCANCODE_KP_PERIOD)
                        cefMods |= (1u << 9); // EVENTFLAG_IS_KEY_PAD
                    if (!event.key.repeat && vk != 0)
                    {
                        int32_t ompMods = ((event.key.keysym.mod & KMOD_SHIFT) ? 1 : 0) |
                                          ((event.key.keysym.mod & KMOD_CTRL) ? 2 : 0) |
                                          ((event.key.keysym.mod & KMOD_ALT) ? 4 : 0);
                        OmpCefHandshake::OnKeyEvent(vk, (int32_t)event.key.keysym.scancode,
                                                    event.type == SDL_KEYDOWN, ompMods);
                    }
                    if (vk != 0)
                    {
                        CefOsrWin::OnKeyEvent(vk, (int)event.key.keysym.scancode,
                                              event.type == SDL_KEYDOWN, cefMods);
                    }
                    break;
                }
            }
            else if (CefWebView2Win::IsVisible())
            {
                break;
            }
            if (!event.key.repeat && !SampOverlay::IsInputCaptured())
            {
                int32_t vk = SdlScancodeToWinVk(event.key.keysym.scancode);
                if (vk != 0)
                {
                    int32_t mods = 0;
                    if (event.key.keysym.mod & KMOD_SHIFT) mods |= 1;
                    if (event.key.keysym.mod & KMOD_CTRL) mods |= 2;
                    if (event.key.keysym.mod & KMOD_ALT) mods |= 4;
                    if (OmpCefHandshake::OnKeyEvent(vk, (int32_t)event.key.keysym.scancode,
                                                    event.type == SDL_KEYDOWN, mods))
                    {
                        break;
                    }
                }
            }
#endif
#ifdef SAMP_BUILD
        {
            bool pressed = (event.type == SDL_KEYDOWN);
            if (SampPauseMenu::IsWaitingForKeybind())
            {
                OSKeyboardKey kk = KeyFromScancode(event.key.keysym.scancode);
                if (SampPauseMenu::OnRawOSKey((int)kk, pressed))
                    break;
            }
            int sk = SAMP_KEY_NONE;
            switch (event.key.keysym.scancode)
            {
            case SDL_SCANCODE_RETURN:
            case SDL_SCANCODE_KP_ENTER: sk = SAMP_KEY_ENTER; break;
            case SDL_SCANCODE_ESCAPE: sk = SAMP_KEY_ESCAPE; break;
            case SDL_SCANCODE_BACKSPACE: sk = SAMP_KEY_BACKSPACE; break;
            case SDL_SCANCODE_DELETE: sk = SAMP_KEY_DELETE; break;
            case SDL_SCANCODE_LEFT: sk = SAMP_KEY_LEFT; break;
            case SDL_SCANCODE_RIGHT: sk = SAMP_KEY_RIGHT; break;
            case SDL_SCANCODE_UP: sk = SAMP_KEY_UP; break;
            case SDL_SCANCODE_DOWN: sk = SAMP_KEY_DOWN; break;
            case SDL_SCANCODE_HOME: sk = SAMP_KEY_HOME; break;
            case SDL_SCANCODE_END: sk = SAMP_KEY_END; break;
            case SDL_SCANCODE_TAB: sk = SAMP_KEY_TAB; break;
            case SDL_SCANCODE_F6: sk = SAMP_KEY_F6; break;
            case SDL_SCANCODE_F7: sk = SAMP_KEY_F7; break;
            case SDL_SCANCODE_F9: sk = SAMP_KEY_F9; break;
            case SDL_SCANCODE_F10: sk = SAMP_KEY_F10; break;
            case SDL_SCANCODE_T:
            case SDL_SCANCODE_GRAVE: sk = SAMP_KEY_T; break;
            case SDL_SCANCODE_SLASH: sk = SAMP_KEY_SLASH; break;
            case SDL_SCANCODE_B: sk = SAMP_KEY_B; break;
            case SDL_SCANCODE_Q: sk = SAMP_KEY_Q; break;
            case SDL_SCANCODE_E: sk = SAMP_KEY_E; break;
            default: break;
            }
            if (SampOverlay::OnKeyEvent(sk, pressed) || SampOverlay::IsInputCaptured())
                break;
            if (!event.key.repeat)
            {
                int32_t vk = SdlScancodeToWinVk(event.key.keysym.scancode);
                if (vk != 0)
                    samp::OnRawKey(vk, pressed);
            }
        }
#endif
            SendKey(event.key);
            break;
#ifdef SAMP_BUILD
        case SDL_TEXTINPUT:
#ifdef _WIN32
            if (CefOsrWin::IsInteractive() && !SampOverlay::IsInputCaptured())
            {
                CefOsrWin::OnTextInput(event.text.text);
                break;
            }
#endif
            SampOverlay::OnTextInput(event.text.text);
            break;
#endif
        case SDL_MOUSEMOTION:
#if defined(_WIN32) && defined(SAMP_BUILD)
            if (CinematicCam::IsFlyControlActive())
            {
                CinematicCam::OnMouseDelta((float)event.motion.xrel, (float)event.motion.yrel);
                break;
            }
            if (CefOsrWin::IsInteractive() && !SampOverlay::IsInputCaptured())
            {
                MouseX = event.motion.x;
                MouseY = event.motion.y;
                uint32_t mods = BuildCefModifiers(SDL_GetModState(), event.motion.state);
                CefOsrWin::OnMouseMove(event.motion.x, event.motion.y, mods);
                break;
            }
#endif
            if (SDL_GetRelativeMouseMode())
            {
                __sync_fetch_and_add(&LockedMoveX, event.motion.xrel);
                __sync_fetch_and_add(&LockedMoveY, event.motion.yrel);
            }
            else
                SendMouseMove(event.motion.x, event.motion.y);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
#if defined(_WIN32) && defined(SAMP_BUILD)
            if (event.type == SDL_MOUSEBUTTONDOWN && SampPauseMenu::IsWaitingForKeybind())
            {
                int mb = -1;
                if (event.button.button == SDL_BUTTON_LEFT) mb = 0;       // LEFT_MOUSE_BUTTON
                else if (event.button.button == SDL_BUTTON_RIGHT) mb = 1; // RIGHT_MOUSE_BUTTON
                else if (event.button.button == SDL_BUTTON_MIDDLE) mb = 2;// MIDDLE_MOUSE_BUTTON
                if (mb >= 0 && SampPauseMenu::OnRawMouseBind(mb))
                    break;
            }
            if (CefOsrWin::IsInteractive() && !SampOverlay::IsInputCaptured())
            {
                MouseX = event.button.x;
                MouseY = event.button.y;
                int btn = 0;
                if (event.button.button == SDL_BUTTON_RIGHT) btn = 1;
                else if (event.button.button == SDL_BUTTON_MIDDLE) btn = 2;
                else if (event.button.button != SDL_BUTTON_LEFT) break;
                uint32_t mods = BuildCefModifiers(SDL_GetModState(), SDL_GetMouseState(NULL, NULL));
                CefOsrWin::OnMouseButton(event.button.x, event.button.y, btn,
                                         event.type == SDL_MOUSEBUTTONDOWN, mods,
                                         event.button.clicks > 0 ? event.button.clicks : 1);
                break;
            }
#endif
            SendMouseButton(event.button);
            break;
        case SDL_MOUSEWHEEL:
#if defined(_WIN32) && defined(SAMP_BUILD)
            if (CinematicCam::IsFlyControlActive() && event.wheel.y != 0)
            {
                CinematicCam::OnMouseWheel((float)event.wheel.y);
                break;
            }
            if (SampPauseMenu::IsWaitingForKeybind() && event.wheel.y != 0)
            {
                int mb = (event.wheel.y > 0) ? 3 : 4; // MOUSE_WHEEL_FORWARD / MOUSE_WHEEL_BACKWARD
                if (SampPauseMenu::OnRawMouseBind(mb))
                    break;
            }
            if (CefOsrWin::IsInteractive() && !SampOverlay::IsInputCaptured())
            {
                uint32_t mods = BuildCefModifiers(SDL_GetModState(), SDL_GetMouseState(NULL, NULL));
                CefOsrWin::OnMouseWheel(MouseX, MouseY, event.wheel.x * 120, event.wheel.y * 120, mods);
                break;
            }
#endif
            SendMouseWheel(event.wheel.y);
            break;
        case SDL_CONTROLLERDEVICEADDED:
        case SDL_CONTROLLERDEVICEREMOVED:
            OpenControllers();
            break;
        }
    }
    return false;
}

void nv_shader_init() {}
void NvUtilInit() {}

// Files: resolve loose files directly from g_dataDir (plus optional assets/ fallback)

static OSArray<char *> AssetNames;

static void LoadAssetNames()
{
    char listPath[1024];
    snprintf(listPath, sizeof(listPath), "%sassets/assetfile.txt", g_dataDir);
    FILE *list = fopen(listPath, "rb");
    if (!list)
        return;
    char line[512];
    while (fgets(line, sizeof(line), list))
    {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0])
            AssetNames.Add(strdup(line));
    }
    fclose(list);
}

static const char *FindAsset(const char *path)
{
    for (unsigned int i = 0; i < AssetNames.n(); i++)
    {
        if (!strcasecmp(path, AssetNames[i]))
            return AssetNames[i];
    }
    for (unsigned int i = 0; i < AssetNames.n(); i++)
    {
        const char *name = strrchr(AssetNames[i], '/');
        if (name && !strcasecmp(path, name + 1))
            return AssetNames[i];
    }
    return path;
}

NvAPKFile *NvAPKOpen(const char *path)
{
    char normal[512];
    snprintf(normal, sizeof(normal), "%s", path);
    for (char *c = normal; *c; c++)
    {
        if (*c == '\\')
            *c = '/';
    }
    const char *name = (normal[0] == '.' && normal[1] == '/') ? normal + 2 : normal;
    char full[1024];
    // Try direct file in data dir first, then assets/ subfolder
    snprintf(full, sizeof(full), "%s%s", g_dataDir, name);
    FILE *fp = fopen(full, "rb");
    if (fp) return (NvAPKFile *)fp;

    snprintf(full, sizeof(full), "%sassets/%s", g_dataDir, FindAsset(name));
    fp = fopen(full, "rb");
    if (fp) return (NvAPKFile *)fp;

    snprintf(full, sizeof(full), "%sText/%s", g_dataDir, name);
    fp = fopen(full, "rb");
    return (NvAPKFile *)fp;
}

void NvAPKClose(NvAPKFile *file) { fclose((FILE *)file); }
int NvAPKGetc(NvAPKFile *stream) { return fgetc((FILE *)stream); }
char *NvAPKGets(char *s, int size, NvAPKFile *stream) { return fgets(s, size, (FILE *)stream); }

size_t NvAPKSize(NvAPKFile *stream)
{
    FILE *file = (FILE *)stream;
    long position = ftell(file);
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, position, SEEK_SET);
    return (size_t)size;
}

long int NvAPKSeek(NvAPKFile *stream, long int offset, int type) { return fseek((FILE *)stream, offset, type); }
long int NvAPKTell(NvAPKFile *stream) { return ftell((FILE *)stream); }
size_t NvAPKRead(void *ptr, size_t size, size_t nmemb, NvAPKFile *stream) { return fread(ptr, size, nmemb, (FILE *)stream); }
int NvAPKEOF(NvAPKFile *stream) { return feof((FILE *)stream); }
int AND_FileDelete(const char *filename) { return remove(filename) == 0; }

int AND_FileRename(const char *oldFilename, const char *newFilename, int overWrite)
{
    if (!overWrite && access(newFilename, F_OK) == 0)
        return 0;
    return rename(oldFilename, newFilename) == 0;
}

char *AND_FileGetArchiveName(OSFileArchive type)
{
    char *name = (char *)malloc(1024);
    switch (type)
    {
    case OSFA_DataMain:
        snprintf(name, 1024, "%smain.obb", g_dataDir);
        break;
    case OSFA_DataPatch:
        snprintf(name, 1024, "%spatch.obb", g_dataDir);
        break;
    default:
        name[0] = 0;
        break;
    }
    return name;
}

// Threads

int NVThreadSpawnJNIThread(pthread_t *thread, const pthread_attr_t *attr, const char *name,
                           void *(*start_routine)(void *), void *arg)
{
    return pthread_create(thread, attr, start_routine, arg);
}

// Device

int AND_DeviceType() { return (4096 << 6) | 2 | 1; }
int AND_GetDeviceInfo(int index) { return 0; }
const char *AND_GetAndroidBuildinfo(int index) { return "Windows"; }
const char *AND_GetDeviceID() { return "windows-pc"; }
const char *AND_GetAppId() { return "gtasa-windows"; }
bool AND_DeviceIsTV() { return false; }
int AND_DeviceLocale() { return 0; }
int AND_GetSpecialBuildType() { return 0; }

void AND_ScreenSetWakeLock(bool enabled)
{
    if (enabled) SDL_DisableScreenSaver();
    else SDL_EnableScreenSaver();
}

void nvGetSystemCapabilities(NvSysCaps *syscaps, bool getGLESFeatures)
{
    memset(syscaps, 0, sizeof(*syscaps));
    syscaps->cpu_num_cores = SDL_GetCPUCount();
    syscaps->mem_total_mb = SDL_GetSystemRAM();
}

// Entry point

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
static void WriteWinCrashReport(EXCEPTION_POINTERS *ep, const char *source)
{
    uintptr_t base = (uintptr_t)GetModuleHandleA(NULL);
    uintptr_t addr = (uintptr_t)ep->ExceptionRecord->ExceptionAddress;
    uintptr_t fault = ep->ExceptionRecord->NumberParameters >= 2 ? ep->ExceptionRecord->ExceptionInformation[1] : 0;
    const CONTEXT *ctx = ep->ContextRecord;

    char buf[8192];
    int pos = 0;
    int rem = (int)sizeof(buf) - 1;
    auto appendf = [&](const char *fmt, ...) {
        if (rem <= 0) return;
        va_list ap;
        va_start(ap, fmt);
        int n = vsnprintf(buf + pos, (size_t)rem + 1, fmt, ap);
        va_end(ap);
        if (n > 0) {
            if (n > rem) n = rem;
            pos += n;
            rem -= n;
        }
    };

    appendf("[GTASA-Win] CRASH (%s) exception=0x%08lX addr=%p base=%p rva=0x%llX fault=0x%llX\n",
            source ? source : "?",
            ep->ExceptionRecord->ExceptionCode, (void *)addr, (void *)base,
            (unsigned long long)(addr - base), (unsigned long long)fault);
    if (ctx)
    {
        appendf("  RIP=0x%016llX RSP=0x%016llX RBP=0x%016llX RAX=0x%016llX\n",
                (unsigned long long)ctx->Rip, (unsigned long long)ctx->Rsp,
                (unsigned long long)ctx->Rbp, (unsigned long long)ctx->Rax);
        appendf("  RCX=0x%016llX RDX=0x%016llX RBX=0x%016llX RSI=0x%016llX RDI=0x%016llX\n",
                (unsigned long long)ctx->Rcx, (unsigned long long)ctx->Rdx,
                (unsigned long long)ctx->Rbx, (unsigned long long)ctx->Rsi,
                (unsigned long long)ctx->Rdi);
    }

    void *frames[32];
    USHORT n = CaptureStackBackTrace(0, 32, frames, NULL);
    for (USHORT i = 0; i < n; ++i)
    {
        HMODULE mod = NULL;
        char modName[260] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCSTR)frames[i], &mod) && mod)
        {
            GetModuleFileNameA(mod, modName, sizeof(modName));
            const char *slash = strrchr(modName, '\\');
            appendf("  #%02u %s+0x%llX (%p)\n", i, slash ? slash + 1 : modName,
                    (unsigned long long)((uintptr_t)frames[i] - (uintptr_t)mod), frames[i]);
        }
        else
        {
            appendf("  #%02u %p\n", i, frames[i]);
        }
    }
    buf[pos] = '\0';

    fwrite(buf, 1, (size_t)pos, stderr);
    fflush(stderr);

    // Also persist directly to <dataDir>/samp_crash.log via Win32 API (heap-safe)
    char crashPath[512];
    if (g_dataDir[0])
        snprintf(crashPath, sizeof(crashPath), "%ssamp_crash.log", g_dataDir);
    else
        snprintf(crashPath, sizeof(crashPath), "samp_crash.log");

    HANDLE hFile = CreateFileA(crashPath, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        WriteFile(hFile, buf, (DWORD)pos, &written, NULL);
        FlushFileBuffers(hFile);
        CloseHandle(hFile);
    }
}

static LONG WINAPI GtasaWinCrashFilter(EXCEPTION_POINTERS *ep)
{
    WriteWinCrashReport(ep, "UEF");
    return EXCEPTION_EXECUTE_HANDLER;
}

static LONG WINAPI GtasaWinVectoredFilter(EXCEPTION_POINTERS *ep)
{
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    // Only record genuinely fatal hardware/memory faults here (ignore benign C++/RPC/COM first-chance SEH).
    bool isFatal = (code == EXCEPTION_ACCESS_VIOLATION ||
                    code == EXCEPTION_ARRAY_BOUNDS_EXCEEDED ||
                    code == EXCEPTION_DATATYPE_MISALIGNMENT ||
                    code == EXCEPTION_ILLEGAL_INSTRUCTION ||
                    code == EXCEPTION_IN_PAGE_ERROR ||
                    code == EXCEPTION_INT_DIVIDE_BY_ZERO ||
                    code == EXCEPTION_PRIV_INSTRUCTION ||
                    code == EXCEPTION_STACK_OVERFLOW ||
                    code == 0xC0000374u /* STATUS_HEAP_CORRUPTION */ ||
                    code == 0xC0000409u /* STATUS_STACK_BUFFER_OVERRUN */);
    if (!isFatal)
    {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    static volatile LONG logged = 0;
    if (InterlockedCompareExchange(&logged, 1, 0) == 0)
    {
        WriteWinCrashReport(ep, "VEH");
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
#ifdef _WIN32
    timeBeginPeriod(1);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter(GtasaWinCrashFilter);
    AddVectoredExceptionHandler(1, GtasaWinVectoredFilter);
#endif

    const char *root = getenv("GTASA_DATA");
    if (!root || !root[0])
        root = "gamedata";

    if (chdir(root) != 0)
    {
        fprintf(stderr, "GTASA_DATA directory not found: %s\n", root);
        return 1;
    }

    if (getcwd(g_dataDir, sizeof(g_dataDir) - 2))
    {
        for (char *c = g_dataDir; *c; ++c)
        {
            if (*c == '\\') *c = '/';
        }
        size_t len = strlen(g_dataDir);
        if (len > 0 && g_dataDir[len - 1] != '/')
        {
            g_dataDir[len] = '/';
            g_dataDir[len + 1] = '\0';
        }
    }

    snprintf(StorageRootBuffer, sizeof(StorageRootBuffer), "%s", g_dataDir);
    StorageBaseRootBuffer[0] = '\0';

#ifdef _WIN32
    {
        char oldCrashPath[512];
        snprintf(oldCrashPath, sizeof(oldCrashPath), "%ssamp_crash.log", g_dataDir);
        DeleteFileA(oldCrashPath);
    }
#endif

    printf("[GTASA-Win] Data root: %s\n", StorageRootBuffer);
    fflush(stdout);

#if defined(_WIN32)
    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0)
    {
        fprintf(stderr, "couldn't initialise SDL: %s\n", SDL_GetError());
        return 1;
    }
    OpenControllers();
    LoadAssetNames();
    SDL_DisplayMode dm{};
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0 && dm.h > 0)
    {
        windowSize[0] = dm.w;
        windowSize[1] = dm.h;
    }
    else
    {
        windowSize[0] = 1920;
        windowSize[1] = 1080;
    }

#ifdef SAMP_BUILD
    samp::RegisterClientHooks();
    printf("[GTASA-Win] Registered hookless SA-MP client hooks\n");
#endif

    NVEventAppMain(1, argv);

    SDL_Quit();
#ifdef _WIN32
    timeEndPeriod(1);
#endif
    return 0;
}
