// What the Android build's nv_event, nv_util, nv_apk_file, nv_thread, war_gamepad, war_media and ANDPointing/ANDKeyboard
// did, on SDL and the filesystem. Part of OSWrapperLinux.cpp.
#include <SDL.h>
#include <sys/stat.h>

#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_apk_file/nv_apk_file.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"

// The game's data: the extracted APK assets, and the OBBs (port/linux/setup-data.sh). main() changes to its directory
// and this is how it's reached: absolute for NvFOpen, and short, since ZIPFile and NvFOpen copy paths to small buffers
#define DataPath "/proc/self/cwd/"

bool DoInitGraphics = true;
char StorageRootBuffer[512];
char StorageBaseRootBuffer[512];

static SDL_Window *Window;
static SDL_GLContext Context;
static SDL_GameController *Controllers[4];

// Window

bool NVEventEGLInit()
{
    if (Window)
        return true;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    Window = SDL_CreateWindow("gtasa", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, windowSize[0], windowSize[1],
                              SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!Window || !(Context = SDL_GL_CreateContext(Window)))
    {
        fprintf(stderr, "couldn't create the window: %s\n", SDL_GetError());
        exit(1);
    }
    SDL_GL_MakeCurrent(Window, NULL);
    return true;
}

void NVEventEGLMakeCurrent()
{
    SDL_GL_MakeCurrent(Window, Context);
}

void NVEventEGLUnmakeCurrent()
{
    SDL_GL_MakeCurrent(Window, NULL);
}

void NVEventEGLSwapBuffers()
{
    SDL_GL_SwapWindow(Window);
}

extern "C" void *eglGetProcAddress(const char *name)
{
    return SDL_GL_GetProcAddress(name);
}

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

static void SendKey(const SDL_KeyboardEvent &key)
{
    if (key.repeat)
        return;
    OS_KeyboardEventInfo info;
    info.key = KeyFromScancode(key.keysym.scancode);
    if (info.key == KK_MAX)
        return;
    info.keyChar = key.keysym.sym < 128 ? key.keysym.sym : 0;
    LIB_InputEvent(key.state == SDL_PRESSED ? OSET_KeyboardDown : OSET_KeyboardUp, &info);
}

void OS_KeyboardRequest(int show)
{
}

bool OS_KeyboardIsSoftVisible()
{
    return false;
}

// Pointer: one mouse, reported as such so that CHID::CheckForInputChange takes it for the PC keyboard's

static int MouseX, MouseY;
static volatile bool PointerLocked;
static volatile int LockedMoveX, LockedMoveY;

static void SendMouseMove(int x, int y)
{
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
    OS_PointerButtonEventInfo info;
    info.deviceId = 0;
    // MouseButtons' order: left, right, middle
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

void AND_TouchInitialize()
{
}

int OS_PointerGetNumber()
{
    return 1;
}

// CPad calls this every frame, right before taking the pointer's distance to the middle of the screen as the mouse's
// movement: when locked, report what moved since the last call from there
void OS_PointerLock(bool bLock)
{
    PointerLocked = bLock;
    if (bLock)
    {
        int x = __sync_lock_test_and_set(&LockedMoveX, 0);
        int y = __sync_lock_test_and_set(&LockedMoveY, 0);
        SendMouseMove(OS_ScreenGetWidth() / 2 + x, OS_ScreenGetHeight() / 2 + y);
    }
}

OSPointingDevice OS_PointerGetType(int deviceIndex)
{
    return deviceIndex == 0 ? OSPD_Mouse : OSPD_Invalid;
}

void AND_KeyboardInitialize()
{
}

void AND_KeyboardEvent(bool pressed, int keyCode, int metaState, bool forceHandle)
{
}

void AND_TouchEvent(int actionType, int trackNum, int x, int y)
{
}

// Gamepads, in the numbering the CHIDJoystick classes use: buttons A B X Y start back L1 R1 up down left right L3 R3,
// and axes (OS_GamepadAxis's 64...) left x, left y, right x, right y, left trigger, right trigger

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

// Events: input goes straight to the LIB_ layer; only what ANDMain's ProcessEvents has to act on comes back as NVEvents

static int StartupEvent;

// There's no touch screen: while the game is on its touch input type (at startup, or after a gamepad is unplugged),
// tap a key nothing is mapped to, which CHID::CheckForInputChange takes as the PC keyboard being used
bool LinuxInputIsTouch();

static void UpdateInputMode()
{
    static bool down;
    if (down || LinuxInputIsTouch())
    {
        down = !down;
        OS_KeyboardEventInfo info;
        info.key = KK_PAUSE;
        info.keyChar = 0;
        LIB_InputEvent(down ? OSET_KeyboardDown : OSET_KeyboardUp, &info);
    }

    static bool relative;
    if (PointerLocked != relative)
    {
        relative = PointerLocked;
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
            ev->m_type = NV_EVENT_QUIT;
            return true;
        case SDL_WINDOWEVENT:
            if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
            {
                ev->m_type = NV_EVENT_WINDOW_SIZE;
                ev->m_data.m_size.m_w = event.window.data1;
                ev->m_data.m_size.m_h = event.window.data2;
                return true;
            }
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            SendKey(event.key);
            break;
        case SDL_MOUSEMOTION:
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
            SendMouseButton(event.button);
            break;
        case SDL_MOUSEWHEEL:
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

void nv_shader_init()
{
}

void NvUtilInit()
{
}

// Files: the APK's assets as plain files

// assetfile.txt lists the assets: the game asks for them in any case, as on Android (nv_apk_file's FindFileName),
// and without their folder ("AMERICAN.GXT" is Text/american.gxt)
static OSArray<char *> AssetNames;

static void LoadAssetNames()
{
    FILE *list = fopen("assets/assetfile.txt", "rb");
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
    const char *name = normal[0] == '.' && normal[1] == '/' ? normal + 2 : normal;
    char full[1024];
    snprintf(full, sizeof(full), DataPath "assets/%s", FindAsset(name));
    return (NvAPKFile *)fopen(full, "rb");
}

void NvAPKClose(NvAPKFile *file)
{
    fclose((FILE *)file);
}

int NvAPKGetc(NvAPKFile *stream)
{
    return fgetc((FILE *)stream);
}

char *NvAPKGets(char *s, int size, NvAPKFile *stream)
{
    return fgets(s, size, (FILE *)stream);
}

size_t NvAPKSize(NvAPKFile *stream)
{
    FILE *file = (FILE *)stream;
    long position = ftell(file);
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, position, SEEK_SET);
    return size;
}

long int NvAPKSeek(NvAPKFile *stream, long int offset, int type)
{
    return fseek((FILE *)stream, offset, type);
}

long int NvAPKTell(NvAPKFile *stream)
{
    return ftell((FILE *)stream);
}

size_t NvAPKRead(void *ptr, size_t size, size_t nmemb, NvAPKFile *stream)
{
    return fread(ptr, size, nmemb, (FILE *)stream);
}

int NvAPKEOF(NvAPKFile *stream)
{
    return feof((FILE *)stream);
}

int AND_FileDelete(const char *filename)
{
    return remove(filename) == 0;
}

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
        strcpy(name, DataPath "main.obb");
        break;
    case OSFA_DataPatch:
        strcpy(name, DataPath "patch.obb");
        break;
    default:
        name[0] = 0;
        break;
    }
    return name;
}

// Threads: no JNI to attach to

int NVThreadSpawnJNIThread(pthread_t *thread, const pthread_attr_t *attr, const char *name,
                           void *(*start_routine)(void *), void *arg)
{
    return pthread_create(thread, attr, start_routine, arg);
}

// Device

int AND_DeviceType()
{
    // a tablet (bit 0), several cores (bit 1), memory in the upper bits: well above isLowMemoryDevice's threshold
    return (4096 << 6) | 2 | 1;
}

int AND_GetDeviceInfo(int index)
{
    return 0;
}

const char *AND_GetAndroidBuildinfo(int index)
{
    return "Linux";
}

const char *AND_GetDeviceID()
{
    return "linux";
}

const char *AND_GetAppId()
{
    return "gtasa-linux";
}

bool AND_DeviceIsTV()
{
    return false;
}

int AND_DeviceLocale()
{
    return 0;
}

int AND_GetSpecialBuildType()
{
    return 0;
}

void AND_ScreenSetWakeLock(bool enabled)
{
    if (enabled)
        SDL_DisableScreenSaver();
    else
        SDL_EnableScreenSaver();
}

void nvGetSystemCapabilities(NvSysCaps *syscaps, bool getGLESFeatures)
{
    memset(syscaps, 0, sizeof(*syscaps));
    syscaps->cpu_num_cores = SDL_GetCPUCount();
    syscaps->mem_total_mb = SDL_GetSystemRAM();
}

// main

int main(int argc, char **argv)
{
    const char *home = getenv("XDG_DATA_HOME");
    const char *root = getenv("GTASA_DATA");
    if (chdir(root ? root : "gamedata") != 0)
    {
        fprintf(stderr, "no game data in %s: see port/linux/README.md\n", root ? root : "gamedata");
        return 1;
    }
    if (home)
        snprintf(StorageRootBuffer, sizeof(StorageRootBuffer), "%s/gtasa/", home);
    else
        snprintf(StorageRootBuffer, sizeof(StorageRootBuffer), "%s/.local/share/gtasa/", getenv("HOME"));
    // NvFOpen puts this in front of absolute paths (the archives'), which were relative to it on Android
    StorageBaseRootBuffer[0] = 0;
    mkdir(StorageRootBuffer, 0755);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0)
    {
        fprintf(stderr, "couldn't initialise SDL: %s\n", SDL_GetError());
        return 1;
    }
    OpenControllers();
    LoadAssetNames();
    windowSize[0] = 1280;
    windowSize[1] = 720;

    NVEventAppMain(1, argv);

    SDL_Quit();
    return 0;
}
