// Android services stubbed out on Windows (Social Club, billing, haptics, movies).
#include <stddef.h>
#include "OSWrapper/OS_BASE/OS/OSFile.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/immersion/TouchSenseImm.h"

extern "C"
{
bool SigningOutfromApp;
bool hasTouchScreen;
void *EnterGameFromSCFunc;
bool IsProfileStatsBusy() { return false; }
const char *GetRockstarID() { return ""; }
int GetCloudUploadResult() { return 0; }
void AudioSetHRTF(void *device, int value) {}
void PauseOpenSLES(void *device, int value) {}
bool cloudIsBusy() { return false; }
void cloudGetFree() {}
void *cloudGetBufferPtr() { return NULL; }
int cloudGetBufferLen() { return 0; }
void *cloudModFind(const char *name) { return NULL; }
void cloudModReset(const char *name) {}
void cloudModAddWatch(const char *name) {}
void cloudStartCheckMod(const char *name) {}
bool cloudStartDownload(const char *name) { return false; }
void cloudStartUpload(const char *name, const char *type, void *data, int size) {}
void scmainUpdate() {}
}

TouchSense *TouchSense::instance()
{
    static char storage[sizeof(TouchSense)];
    return (TouchSense *)storage;
}
bool TouchSense::playBuiltinEffect(int level, int effectIndex, int delay, int priority) { return false; }
bool TouchSense::startContinuousBuiltinEffect(int level, int effectIndex, int delay, int priority) { return false; }
void TouchSense::stopContinuousEffect() {}
void TouchSense::setHapticsLevel(int level) {}

int OS_ServiceAppCommand(const char *cmd, const char *args) { return 0; }
int OS_ServiceAppCommandValue(const char *cmd, const char *args) { return 0; }
void OS_ServiceRateApp(const char *appId) {}
void OS_ServiceOpenLink(const char *link) {}
bool OS_ServiceIsWifiAvailable() { return true; }
bool OS_ServiceIsNetworkAvailable() { return true; }

bool IsSCSignedIn() { return false; }
void EnterSocialCLub() {}
void SetJNEEnvFunc(void *(*func)()) {}
void *AND_GetJNIFunc() { return NULL; }
void TelemetryDataSend(const char *a, const char *b) {}
void TelemetryDataFlush() {}
void ProfileStatsSend(const char *a, int b) {}

void AND_BillingInit() {}
void AND_BillingUpdate(bool force) {}
void AND_BillingShutdown() {}
void AND_GameServiceInit() {}
void AND_GameServiceShutdown() {}

void AND_PlayMovie(const char *filename, bool skippable, bool looping, float volume) {}
void AND_PlayMovie(const char *filename, bool skippable, bool looping, int offset, int length, float volume) {}
void AND_MoviePlayInWindow(const char *filename, int x, int y, int width, int height, bool skippable, bool looping,
                           int offset, int length, float volume) {}
void AND_MovieIsSkippable(bool skippable) {}
void AND_StopMovie() {}
int AND_IsMoviePlaying() { return 0; }
void AND_MovieSetText(const char *text, bool displayNow, bool isSubtitle) {}
void AND_MovieClearText(bool isSubtitle) {}
void AND_MovieDisplayText(bool display) {}
void AND_MovieTextScale(int textScale) {}

bool resetPointer;

#ifdef _WIN32
#include <windows.h>
#include <stdlib.h>

static bool g_winKhmerFontInit = false;
static wchar_t g_winMoulFace[64] = L"MoolBoran";
static bool g_winMoulIsMoolBoran = true;

static int CALLBACK CheckFontFaceProc(const LOGFONTW *, const TEXTMETRICW *, DWORD, LPARAM lParam) {
    *(bool *)lParam = true;
    return 0;
}

static bool HasWinFontFace(HDC hdc, const wchar_t *face) {
    LOGFONTW lf = {};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy(lf.lfFaceName, face, LF_FACESIZE - 1);
    bool found = false;
    EnumFontFamiliesExW(hdc, &lf, CheckFontFaceProc, (LPARAM)&found, 0);
    return found;
}

static void EnsureWinKhmerMoulFont(HDC hdc) {
    if (g_winKhmerFontInit) return;
    g_winKhmerFontInit = true;

    // Load bundled SAMP\fonts\Moul.ttf (private to this process)
    wchar_t pathBuf[MAX_PATH] = {};
    DWORD envLen = GetEnvironmentVariableW(L"GTASA_DATA", pathBuf, MAX_PATH - 32);
    if (envLen > 0 && envLen < MAX_PATH - 32) {
        wcscat(pathBuf, L"\\SAMP\\fonts\\Moul.ttf");
        AddFontResourceExW(pathBuf, FR_PRIVATE, nullptr);
    }
    AddFontResourceExW(L"SAMP\\fonts\\Moul.ttf", FR_PRIVATE, nullptr);

    const wchar_t *candidates[] = {
        L"Moul",
        L"Khmer OS Muol Light",
        L"Khmer OS Muol",
        L"MoolBoran",
        L"Leelawadee UI",
    };
    for (const wchar_t *c : candidates) {
        if (HasWinFontFace(hdc, c)) {
            wcsncpy(g_winMoulFace, c, 63);
            g_winMoulFace[63] = 0;
            g_winMoulIsMoolBoran = (wcscmp(c, L"MoolBoran") == 0);
            break;
        }
    }
}

extern "C" uint8_t *SampPlatform_RasterizeText(const char *utf8Text, int fontSizePx,
                                               int maxWidthPx, bool bold,
                                               int *outW, int *outH) {
    if (!utf8Text || !utf8Text[0] || fontSizePx <= 0 || !outW || !outH) return nullptr;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8Text, -1, nullptr, 0);
    if (wlen <= 1) return nullptr;
    wchar_t *wbuf = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
    if (!wbuf) return nullptr;
    MultiByteToWideChar(CP_UTF8, 0, utf8Text, -1, wbuf, wlen);

    HDC hdc = CreateCompatibleDC(nullptr);
    if (!hdc) {
        free(wbuf);
        return nullptr;
    }

    EnsureWinKhmerMoulFont(hdc);

    // Use Khmer Moul font (Moul / Khmer OS Muol Light / MoolBoran) for titles, headers, tabs & cards;
    // use clean Leelawadee UI for small body descriptions so everything is razor sharp.
    const wchar_t *face = bold ? g_winMoulFace : L"Leelawadee UI";
    int actualPx = fontSizePx;
    if (bold && g_winMoulIsMoolBoran) {
        actualPx = (int)(fontSizePx * 1.42f);
    }
    int weight = (bold && wcscmp(face, L"Leelawadee UI") == 0) ? FW_SEMIBOLD : FW_NORMAL;

    HFONT hFont = CreateFontW(
        -actualPx, 0, 0, 0,
        weight,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS,
        face);
    if (!hFont) {
        hFont = CreateFontW(
            -fontSizePx, 0, 0, 0,
            bold ? FW_SEMIBOLD : FW_NORMAL,
            FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
            ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS,
            L"Khmer UI");
    }
    HGDIOBJ oldFont = SelectObject(hdc, hFont);

    RECT rc = { 0, 0, maxWidthPx > 0 ? maxWidthPx : 2048, 0 };
    UINT fmt = DT_LEFT | DT_TOP | DT_NOPREFIX | (maxWidthPx > 0 ? DT_WORDBREAK : DT_SINGLELINE);
    DrawTextW(hdc, wbuf, wlen - 1, &rc, fmt | DT_CALCRECT);

    int w = (rc.right - rc.left) + 6;
    int h = (rc.bottom - rc.top) + 4;
    if (w < 4) w = 4;
    if (h < 4) h = 4;
    if (w > 2048) w = 2048;
    if (h > 1024) h = 1024;
    // Align width to 4 pixels for clean RenderWare raster upload
    w = (w + 3) & ~3;

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h; // top-down DIB
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void *bits = nullptr;
    HBITMAP hBmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hBmp || !bits) {
        if (hBmp) DeleteObject(hBmp);
        SelectObject(hdc, oldFont);
        if (hFont) DeleteObject(hFont);
        DeleteDC(hdc);
        free(wbuf);
        return nullptr;
    }

    HGDIOBJ oldBmp = SelectObject(hdc, hBmp);
    memset(bits, 0, (size_t)w * (size_t)h * 4);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));

    RECT drawRc = { 2, 1, w - 2, h - 1 };
    DrawTextW(hdc, wbuf, wlen - 1, &drawRc, fmt);
    GdiFlush();

    uint8_t *rgba = (uint8_t *)malloc((size_t)w * (size_t)h * 4);
    if (rgba) {
        const uint8_t *src = (const uint8_t *)bits;
        int total = w * h;
        for (int i = 0; i < total; ++i) {
            // Grayscale anti-aliased luminance -> alpha channel, pure white RGB so ImGui tint color works cleanly
            uint8_t b = src[i * 4 + 0];
            uint8_t g = src[i * 4 + 1];
            uint8_t r = src[i * 4 + 2];
            uint8_t a = (r > g) ? (r > b ? r : b) : (g > b ? g : b);
            rgba[i * 4 + 0] = 255;
            rgba[i * 4 + 1] = 255;
            rgba[i * 4 + 2] = 255;
            rgba[i * 4 + 3] = a;
        }
        *outW = w;
        *outH = h;
    }

    SelectObject(hdc, oldBmp);
    DeleteObject(hBmp);
    SelectObject(hdc, oldFont);
    if (hFont) DeleteObject(hFont);
    DeleteDC(hdc);
    free(wbuf);
    return rgba;
}
#endif
