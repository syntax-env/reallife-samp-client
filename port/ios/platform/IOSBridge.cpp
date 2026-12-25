// iOS C++ bridge for OSWrapper (included by OSWrapperIOS.cpp).
// Connects GTA:SA's NVEvent/EGL/APK/Keyboard/Device APIs to IOSApp.mm (UIKit + EAGL + WKWebView).

#include <dirent.h>
#include <dlfcn.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_apk_file/nv_apk_file.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"

#ifdef SAMP_BUILD
#include "../../../port/samp/core/SampClient.h"
#include "../../../port/samp/ui/SampOverlay.h"
#endif

// Implemented in IOSApp.mm
extern "C" {
bool IOS_EGLInit(int *outW, int *outH);
void IOS_EGLMakeCurrent();
void IOS_EGLUnmakeCurrent();
void IOS_EGLSwapBuffers();
void IOS_SetIdleTimerDisabled(bool disabled);
void IOS_ShowSoftKeyboard(bool show);
bool IOS_IsSoftKeyboardVisible();
}

bool DoInitGraphics = true;
char StorageRootBuffer[512];
char StorageBaseRootBuffer[512];
static char g_iosDataDir[512] = "";

// Thread-safe event queue fed by UIKit main thread, drained by game thread
constexpr int kIosEventQueueCap = 512;
struct IosEventNode {
    NVEvent ev;
};
static pthread_mutex_t g_evMutex = PTHREAD_MUTEX_INITIALIZER;
static IosEventNode g_evQueue[kIosEventQueueCap];
static int g_evHead = 0;
static int g_evTail = 0;
static int g_startupEvent = 0;

extern "C" void IOS_PushEvent(int type, int a, int b)
{
    pthread_mutex_lock(&g_evMutex);
    int next = (g_evTail + 1) % kIosEventQueueCap;
    if (next != g_evHead) {
        NVEvent &ev = g_evQueue[g_evTail].ev;
        memset(&ev, 0, sizeof(ev));
        ev.m_type = (NVEventType)type;
        if (type == NV_EVENT_WINDOW_SIZE) {
            ev.m_data.m_size.m_w = a;
            ev.m_data.m_size.m_h = b;
        }
        g_evTail = next;
    }
    pthread_mutex_unlock(&g_evMutex);
}

extern "C" void IOS_DispatchTouch(int actionType, int trackNum, int x, int y)
{
    if (trackNum < 0 || trackNum >= 10) return;
#ifdef SAMP_BUILD
    // Enqueue onto game-thread event queue so UIKit main thread never races
    // AND_TouchEvent / LIBInput / SampOverlay::OnTouch against the game thread.
    pthread_mutex_lock(&g_evMutex);
    int used = (g_evTail - g_evHead + kIosEventQueueCap) % kIosEventQueueCap;
    // Reserve the last 32 slots exclusively for DOWN/UP/CANCEL so rapid MOVE bursts never drop UP/CANCEL
    bool allowEnqueue = (actionType != 3) ? (used < kIosEventQueueCap - 1) : (used < kIosEventQueueCap - 32);
    if (allowEnqueue) {
        NVEvent &ev = g_evQueue[g_evTail].ev;
        memset(&ev, 0, sizeof(ev));
        ev.m_type = NV_EVENT_TOUCH_SLOT;
        ev.m_data.m_touchSlot.m_action = actionType;
        ev.m_data.m_touchSlot.m_slot = trackNum;
        ev.m_data.m_touchSlot.m_x = x;
        ev.m_data.m_touchSlot.m_y = y;
        g_evTail = (g_evTail + 1) % kIosEventQueueCap;
    }
    pthread_mutex_unlock(&g_evMutex);
#else
    AND_TouchEvent(actionType, trackNum, x, y);
#endif
}

extern "C" void IOS_DispatchTextUtf8(const char *utf8)
{
#ifdef SAMP_BUILD
    if (utf8 && utf8[0]) {
        SampOverlay::OnTextInput(utf8);
    }
#else
    (void)utf8;
#endif
}

extern "C" void IOS_DispatchSpecialKey(int keyKind)
{
    // keyKind: 1 = backspace, 2 = enter
#ifdef SAMP_BUILD
    if (keyKind == 1) {
        SampOverlay::OnKeyEvent(SAMP_KEY_BACKSPACE, true);
        SampOverlay::OnKeyEvent(SAMP_KEY_BACKSPACE, false);
    } else if (keyKind == 2) {
        SampOverlay::OnKeyEvent(SAMP_KEY_ENTER, true);
        SampOverlay::OnKeyEvent(SAMP_KEY_ENTER, false);
    }
#else
    (void)keyKind;
#endif
}

// --- EAGL / OpenGLES2 ---

bool NVEventEGLInit()
{
    int w = 0, h = 0;
    if (!IOS_EGLInit(&w, &h))
        return false;
    if (w > 0 && h > 0) {
        windowSize[0] = w;
        windowSize[1] = h;
    }
    return true;
}

void NVEventEGLMakeCurrent()
{
    IOS_EGLMakeCurrent();
}

void NVEventEGLUnmakeCurrent()
{
    IOS_EGLUnmakeCurrent();
}

void NVEventEGLSwapBuffers()
{
    IOS_EGLSwapBuffers();
}

extern "C" void *eglGetProcAddress(const char *name)
{
    if (!name || !name[0]) return NULL;
    return dlsym(RTLD_DEFAULT, name);
}

// --- Keyboard ---

void OS_KeyboardRequest(int show)
{
    IOS_ShowSoftKeyboard(show != 0);
}

bool OS_KeyboardIsSoftVisible()
{
    return IOS_IsSoftKeyboardVisible();
}

void AND_KeyboardInitialize()
{
}

void AND_KeyboardEvent(bool pressed, int keyCode, int metaState, bool forceHandle)
{
    (void)pressed; (void)keyCode; (void)metaState; (void)forceHandle;
}

// --- Gamepad (basic stub; touch is primary on iOS) ---

int WarGamepad_GetGamepadType(int padId) { (void)padId; return -1; }
int WarGamepad_GetGamepadButtons(int padId) { (void)padId; return 0; }
float WarGamepad_GetGamepadAxis(int padId, int axisID) { (void)padId; (void)axisID; return 0.0f; }
void WarGamepad_GetGamepadTrack(int padId, int trackId, int *x, int *y)
{
    (void)padId; (void)trackId;
    if (x) *x = 0;
    if (y) *y = 0;
}

// --- Events ---

int32_t NVEventGetNextEvent(NVEvent *ev, int waitMSecs)
{
    (void)waitMSecs;
    if (g_startupEvent < 2) {
        memset(ev, 0, sizeof(*ev));
        if (g_startupEvent++ == 0) {
            ev->m_type = NV_EVENT_WINDOW_SIZE;
            ev->m_data.m_size.m_w = windowSize[0];
            ev->m_data.m_size.m_h = windowSize[1];
        } else {
            ev->m_type = NV_EVENT_RESUME;
        }
        return true;
    }

    pthread_mutex_lock(&g_evMutex);
    if (g_evHead != g_evTail) {
        *ev = g_evQueue[g_evHead].ev;
        g_evHead = (g_evHead + 1) % kIosEventQueueCap;
        pthread_mutex_unlock(&g_evMutex);
        return true;
    }
    pthread_mutex_unlock(&g_evMutex);
    return false;
}

void nv_shader_init() {}
void NvUtilInit() {}

// --- Case-insensitive APFS file resolver for NvAPKOpen ---

static OSArray<char *> AssetNames;

static void LoadAssetNames()
{
    char listPath[1024];
    snprintf(listPath, sizeof(listPath), "%sassets/assetfile.txt", g_iosDataDir);
    FILE *list = fopen(listPath, "rb");
    if (!list) return;
    char line[512];
    while (fgets(line, sizeof(line), list)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0]) AssetNames.Add(strdup(line));
    }
    fclose(list);
}

static const char *FindAsset(const char *path)
{
    for (unsigned int i = 0; i < AssetNames.n(); i++) {
        if (!strcasecmp(path, AssetNames[i])) return AssetNames[i];
    }
    for (unsigned int i = 0; i < AssetNames.n(); i++) {
        const char *name = strrchr(AssetNames[i], '/');
        if (name && !strcasecmp(path, name + 1)) return AssetNames[i];
    }
    return path;
}

// Resolve a path component-by-component case-insensitively on APFS.
// Also normalizes Windows backslashes '\' -> '/'.
extern "C" FILE *gtasa_ios_fopen(const char *path, const char *mode)
{
    if (!path || !path[0] || !mode) return NULL;

    // Normalize backslashes
    char norm[1024];
    size_t n = 0;
    for (; path[n] && n + 1 < sizeof(norm); ++n) {
        norm[n] = (path[n] == '\\') ? '/' : path[n];
    }
    norm[n] = '\0';

    // Fast path: exact match
#undef fopen
    FILE *fp = fopen(norm, mode);
    if (fp) return fp;

    // Split into starting root and relative components.
    // CRITICAL on iOS: App Sandbox forbids stat()/opendir() on parent container dirs
    // like /var/mobile/Containers/Data/Application, so never walk from '/' if the path
    // is already rooted under g_iosDataDir (start directly at g_iosDataDir instead!).
    char current[1024];
    const char *p = norm;
    size_t dataLen = strlen(g_iosDataDir);
    if (dataLen > 0 && strncmp(norm, g_iosDataDir, dataLen) == 0) {
        size_t copyLen = dataLen;
        while (copyLen > 1 && g_iosDataDir[copyLen - 1] == '/') --copyLen;
        memcpy(current, g_iosDataDir, copyLen);
        current[copyLen] = '\0';
        p = norm + dataLen;
        while (*p == '/') ++p;
    } else if (p[0] == '/') {
        current[0] = '/';
        current[1] = '\0';
        while (*p == '/') ++p;
    } else {
        current[0] = '.';
        current[1] = '\0';
    }

    char copy[1024];
    snprintf(copy, sizeof(copy), "%s", p);
    bool isWrite = (strchr(mode, 'w') != NULL || strchr(mode, 'a') != NULL || strchr(mode, '+') != NULL);

    char *saveptr = NULL;
    char *tok = strtok_r(copy, "/", &saveptr);
    while (tok) {
        char *nextTok = strtok_r(NULL, "/", &saveptr);
        if (strcmp(tok, ".") == 0) {
            tok = nextTok;
            continue;
        }
        if (strcmp(tok, "..") == 0) {
            size_t len = strlen(current);
            snprintf(current + len, sizeof(current) - len, "%s..",
                     (len > 0 && current[len - 1] == '/') ? "" : "/");
            tok = nextTok;
            continue;
        }

        // Try exact component first before scanning directory
        char exact[1024];
        size_t clen = strlen(current);
        snprintf(exact, sizeof(exact), "%s%s%s", current,
                 (clen > 0 && current[clen - 1] == '/') ? "" : "/", tok);
        struct stat st;
        if (stat(exact, &st) == 0) {
            snprintf(current, sizeof(current), "%s", exact);
            tok = nextTok;
            continue;
        }

        // Case-insensitive directory scan
        DIR *dir = opendir(current);
        char matched[256] = "";
        if (dir) {
            struct dirent *ent;
            while ((ent = readdir(dir)) != NULL) {
                if (strcasecmp(ent->d_name, tok) == 0) {
                    snprintf(matched, sizeof(matched), "%s", ent->d_name);
                    break;
                }
            }
            closedir(dir);
        }

        if (matched[0]) {
            snprintf(current + clen, sizeof(current) - clen, "%s%s",
                     (clen > 0 && current[clen - 1] == '/') ? "" : "/", matched);
        } else if (isWrite && !nextTok) {
            // Creating a new file in an existing resolved directory
            snprintf(current + clen, sizeof(current) - clen, "%s%s",
                     (clen > 0 && current[clen - 1] == '/') ? "" : "/", tok);
        } else {
            return NULL;
        }
        tok = nextTok;
    }

    return fopen(current, mode);
#define fopen gtasa_ios_fopen
}

static FILE *OpenCaseInsensitive(const char *baseDir, const char *relPath)
{
    char full[1024];
    snprintf(full, sizeof(full), "%s%s", baseDir, relPath);
    return gtasa_ios_fopen(full, "rb");
}

NvAPKFile *NvAPKOpen(const char *path)
{
    if (!path) return NULL;
    char normal[512];
    snprintf(normal, sizeof(normal), "%s", path);
    for (char *c = normal; *c; c++) {
        if (*c == '\\') *c = '/';
    }
    const char *name = (normal[0] == '.' && normal[1] == '/') ? normal + 2 : normal;

    FILE *fp = OpenCaseInsensitive(g_iosDataDir, name);
    if (fp) return (NvAPKFile *)fp;

    char sub[768];
    snprintf(sub, sizeof(sub), "assets/%s", FindAsset(name));
    fp = OpenCaseInsensitive(g_iosDataDir, sub);
    if (fp) return (NvAPKFile *)fp;

    snprintf(sub, sizeof(sub), "Text/%s", name);
    fp = OpenCaseInsensitive(g_iosDataDir, sub);
    return (NvAPKFile *)fp;
}

void NvAPKClose(NvAPKFile *file) { if (file) fclose((FILE *)file); }
int NvAPKGetc(NvAPKFile *stream) { return fgetc((FILE *)stream); }
char *NvAPKGets(char *s, int size, NvAPKFile *stream) { return fgets(s, size, (FILE *)stream); }

size_t NvAPKSize(NvAPKFile *stream)
{
    FILE *file = (FILE *)stream;
    long pos = ftell(file);
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, pos, SEEK_SET);
    return (size_t)(size > 0 ? size : 0);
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
    switch (type) {
    case OSFA_DataMain:
        snprintf(name, 1024, "%smain.obb", g_iosDataDir);
        break;
    case OSFA_DataPatch:
        snprintf(name, 1024, "%spatch.obb", g_iosDataDir);
        break;
    default:
        name[0] = 0;
        break;
    }
    return name;
}

// --- Threads ---

int NVThreadSpawnJNIThread(pthread_t *thread, const pthread_attr_t *attr, const char *name,
                           void *(*start_routine)(void *), void *arg)
{
    (void)name;
    return pthread_create(thread, attr, start_routine, arg);
}

// --- Device ---

int AND_DeviceType()
{
    // High-memory mobile device with multi-core CPU
    return (4096 << 6) | 2 | 1;
}

int AND_GetDeviceInfo(int index) { (void)index; return 0; }
const char *AND_GetAndroidBuildinfo(int index) { (void)index; return "iOS"; }
const char *AND_GetDeviceID() { return "ios-arm64"; }
const char *AND_GetAppId() { return "com.reallife.samp"; }
bool AND_DeviceIsTV() { return false; }
int AND_DeviceLocale() { return 0; }
int AND_GetSpecialBuildType() { return 0; }

void AND_ScreenSetWakeLock(bool enabled)
{
    IOS_SetIdleTimerDisabled(enabled);
}

void nvGetSystemCapabilities(NvSysCaps *syscaps, bool getGLESFeatures)
{
    (void)getGLESFeatures;
    memset(syscaps, 0, sizeof(*syscaps));
    int cores = 4;
    size_t sz = sizeof(cores);
    sysctlbyname("hw.ncpu", &cores, &sz, NULL, 0);
    uint64_t mem = 4ULL * 1024 * 1024 * 1024;
    sz = sizeof(mem);
    sysctlbyname("hw.memsize", &mem, &sz, NULL, 0);
    syscaps->cpu_num_cores = cores;
    syscaps->mem_total_mb = (int)(mem / (1024ULL * 1024ULL));
}

// --- Game thread entry point called by IOSApp.mm ---

extern "C" void IOS_RunGameThread(const char *dataDir, int width, int height)
{
    snprintf(g_iosDataDir, sizeof(g_iosDataDir), "%s", dataDir);
    size_t len = strlen(g_iosDataDir);
    if (len > 0 && g_iosDataDir[len - 1] != '/' && len + 1 < sizeof(g_iosDataDir)) {
        g_iosDataDir[len] = '/';
        g_iosDataDir[len + 1] = '\0';
    }

    chdir(g_iosDataDir);
    snprintf(StorageRootBuffer, sizeof(StorageRootBuffer), "%s", g_iosDataDir);
    StorageBaseRootBuffer[0] = '\0';

    LoadAssetNames();
    windowSize[0] = width > 0 ? width : 1280;
    windowSize[1] = height > 0 ? height : 720;

    printf("[GTASA-iOS] Starting engine: data=%s viewport=%dx%d\n",
           g_iosDataDir, windowSize[0], windowSize[1]);

#ifdef SAMP_BUILD
    samp::RegisterClientHooks();
    printf("[GTASA-iOS] Registered hookless SA-MP client hooks\n");
#endif

    char arg0[] = "RealLifeSA";
    char *argv[] = { arg0, NULL };
    NVEventAppMain(1, argv);
}
