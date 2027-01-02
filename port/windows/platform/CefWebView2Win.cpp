#include "CefWebView2Win.h"

#ifdef _WIN32

#include <dwmapi.h>
#include <objbase.h>
#include <stdio.h>
#include <string>

#include "WebView2.h"
#include "reallife/OmpCefHandshake.h"
#include "ui/SampOverlay.h"

namespace CefWebView2Win {
namespace {

using CreateEnvFn = HRESULT(STDAPICALLTYPE *)(
    PCWSTR browserExecutableFolder,
    PCWSTR userDataFolder,
    ICoreWebView2EnvironmentOptions *environmentOptions,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *environmentCreatedHandler);

HMODULE g_loaderDll = nullptr;
HWND g_parentHwnd = nullptr;
HWND g_overlayHwnd = nullptr;
ICoreWebView2Environment *g_env = nullptr;
ICoreWebView2Controller *g_controller = nullptr;
ICoreWebView2 *g_webview = nullptr;
bool g_initializing = false;
bool g_ready = false;
bool g_navigated = false;
bool g_visible = false;
bool g_inputEnabled = false;
RECT g_lastScreenRect = {};

static LRESULT CALLBACK OverlayWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEACTIVATE && !g_inputEnabled) {
        return MA_NOACTIVATE;
    }
    if (msg == WM_NCHITTEST && !g_inputEnabled) {
        return HTTRANSPARENT;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static void SyncOverlayGeometry(bool force = false) {
    if (!g_parentHwnd || !g_overlayHwnd) return;

    if (IsIconic(g_parentHwnd) || !IsWindowVisible(g_parentHwnd)) {
        if (IsWindowVisible(g_overlayHwnd)) ShowWindow(g_overlayHwnd, SW_HIDE);
        return;
    }

    RECT rc{};
    GetClientRect(g_parentHwnd, &rc);
    POINT tl{rc.left, rc.top};
    POINT br{rc.right, rc.bottom};
    ClientToScreen(g_parentHwnd, &tl);
    ClientToScreen(g_parentHwnd, &br);

    RECT sr{tl.x, tl.y, br.x, br.y};
    if (force || memcmp(&sr, &g_lastScreenRect, sizeof(RECT)) != 0) {
        g_lastScreenRect = sr;
        int w = sr.right - sr.left;
        int h = sr.bottom - sr.top;
        if (w > 0 && h > 0) {
            printf("[GTASA-Win] WebView2 SyncOverlayGeometry: (%ld,%ld) %dx%d\n", sr.left, sr.top, w, h);
            SetWindowPos(g_overlayHwnd, HWND_TOP, sr.left, sr.top, w, h,
                         SWP_NOACTIVATE | (g_visible ? SWP_SHOWWINDOW : 0));
            if (g_controller) {
                RECT bounds{0, 0, w, h};
                g_controller->put_Bounds(bounds);
            }
        }
    }
}

static void ReclaimFocusToGame() {
    if (!g_parentHwnd) return;
    HWND fg = GetForegroundWindow();
    DWORD curTid = GetCurrentThreadId();
    DWORD fgTid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    if (fgTid && fgTid != curTid) AttachThreadInput(fgTid, curTid, TRUE);
    SetForegroundWindow(g_parentHwnd);
    SetActiveWindow(g_parentHwnd);
    SetFocus(g_parentHwnd);
    if (fgTid && fgTid != curTid) AttachThreadInput(fgTid, curTid, FALSE);
    printf("[GTASA-Win] Reclaimed focus to SDL HWND: %s\n",
           (GetFocus() == g_parentHwnd) ? "OK" : "FAILED");
}

static void SetWebViewInputEnabled(bool enabled) {
    if (!g_overlayHwnd || enabled == g_inputEnabled) return;
    g_inputEnabled = enabled;
    printf("[GTASA-Win] WebView2 overlay input -> %s\n", enabled ? "CEF (interactive)" : "GAME (click-through)");

    LONG_PTR ex = GetWindowLongPtrA(g_overlayHwnd, GWL_EXSTYLE);
    // Keep WS_EX_LAYERED + DWM glass sheet intact so toggling CEF input never forces a
    // full DWM swapchain rebuild hitch; only toggle click-through & activation flags.
    if (enabled) {
        ex &= ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
    } else {
        ex |= (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
    }
    SetWindowLongPtrA(g_overlayHwnd, GWL_EXSTYLE, ex);
    if (enabled) {
        SetWindowPos(g_overlayHwnd, HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        SetForegroundWindow(g_overlayHwnd);
        if (g_controller) {
            g_controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        }
    } else {
        SetWindowPos(g_overlayHwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        ReclaimFocusToGame();
    }
}

static std::string g_navigatedUrl;

static void NavigateIfReady() {
    if (!g_webview) return;
    if (!OmpCefHandshake::IsResourcesReady()) {
        if (!g_navigatedUrl.empty()) {
            g_navigatedUrl.clear();
            g_navigated = false;
            g_webview->Navigate(L"about:blank");
        }
        return;
    }
    std::string url = OmpCefHandshake::GetLocalHostUrl();
    if (url.empty() || url == g_navigatedUrl) return;

    int wlen = MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, nullptr, 0);
    std::wstring wurl(wlen > 0 ? wlen - 1 : 0, L'\0');
    if (wlen > 1) MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, &wurl[0], wlen);

    g_navigatedUrl = url;
    g_navigated = true;
    g_visible = true;
    SyncOverlayGeometry(true);
    ShowWindow(g_overlayHwnd, SW_SHOWNOACTIVATE);
    if (g_controller) {
        g_controller->put_IsVisible(TRUE);
    }
    g_webview->Navigate(wurl.c_str());
    printf("[GTASA-Win] Embedded WebView2 navigating to %s\n", url.c_str());
    OmpCefHandshake::LogDiagnostic("WebView2", ("Navigating to " + url).c_str());
}

class ControllerCompletedHandler final : public ICoreWebView2CreateCoreWebView2ControllerCompletedHandler {
public:
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Controller *controller) override {
        if (FAILED(result) || !controller) {
            char msg[160];
            snprintf(msg, sizeof(msg), "Controller creation failed: HRESULT=0x%08lX", (unsigned long)result);
            printf("[GTASA-Win] WebView2 %s\n", msg);
            OmpCefHandshake::LogDiagnostic("WebView2", msg);
            SampOverlay::AddChatMessage(0xFF6666FF, "[CEF Error] WebView2 failed to start. Please install Microsoft Edge WebView2 Runtime.");
            return S_OK;
        }
        g_controller = controller;
        g_controller->AddRef();
        g_controller->get_CoreWebView2(&g_webview);

        ICoreWebView2Controller2 *ctrl2 = nullptr;
        if (SUCCEEDED(g_controller->QueryInterface(IID_ICoreWebView2Controller2, (void **)&ctrl2)) && ctrl2) {
            COREWEBVIEW2_COLOR transparent = {0, 0, 0, 0};
            ctrl2->put_DefaultBackgroundColor(transparent);
            ctrl2->Release();
        }
        ICoreWebView2Controller3 *ctrl3 = nullptr;
        if (SUCCEEDED(g_controller->QueryInterface(IID_ICoreWebView2Controller3, (void **)&ctrl3)) && ctrl3) {
            // Render CEF at 1:1 native PC pixel scale (matching SA-MP PC CEF regardless of Windows DPI scaling)
            ctrl3->put_ShouldDetectMonitorScaleChanges(FALSE);
            ctrl3->put_RasterizationScale(1.0);
            ctrl3->Release();
        }

        if (g_webview) {
            ICoreWebView2Settings *settings = nullptr;
            if (SUCCEEDED(g_webview->get_Settings(&settings)) && settings) {
                settings->put_AreDefaultContextMenusEnabled(FALSE);
                settings->put_IsStatusBarEnabled(FALSE);
                settings->put_IsZoomControlEnabled(FALSE);
                settings->Release();
            }
        }

        g_controller->put_IsVisible(FALSE);
        SyncOverlayGeometry(true);
        g_ready = true;
        printf("[GTASA-Win] Embedded transparent WebView2 overlay ready!\n");
        OmpCefHandshake::LogDiagnostic("WebView2", "Controller ready!");
        NavigateIfReady();
        return S_OK;
    }

private:
    LONG ref_ = 1;
};

class EnvOptions final : public ICoreWebView2EnvironmentOptions {
public:
    explicit EnvOptions(const wchar_t *args) : args_(args ? args : L"") {}
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2EnvironmentOptions) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE get_AdditionalBrowserArguments(LPWSTR *value) override {
        if (!value) return E_POINTER;
        size_t bytes = (args_.size() + 1) * sizeof(wchar_t);
        *value = (LPWSTR)CoTaskMemAlloc(bytes);
        if (!*value) return E_OUTOFMEMORY;
        memcpy(*value, args_.c_str(), bytes);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE put_AdditionalBrowserArguments(LPCWSTR value) override {
        args_ = value ? value : L"";
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Language(LPWSTR *value) override {
        if (!value) return E_POINTER;
        *value = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE put_Language(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE get_TargetCompatibleBrowserVersion(LPWSTR *value) override {
        if (!value) return E_POINTER;
        static const wchar_t kVer[] = L"100.0.1185.0";
        size_t bytes = sizeof(kVer);
        *value = (LPWSTR)CoTaskMemAlloc(bytes);
        if (!*value) return E_OUTOFMEMORY;
        memcpy(*value, kVer, bytes);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE put_TargetCompatibleBrowserVersion(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE get_AllowSingleSignOnUsingOSPrimaryAccount(BOOL *allow) override {
        if (!allow) return E_POINTER;
        *allow = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE put_AllowSingleSignOnUsingOSPrimaryAccount(BOOL) override { return S_OK; }

private:
    LONG ref_ = 1;
    std::wstring args_;
};

class EnvCompletedHandler final : public ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler {
public:
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Environment *env) override {
        if (FAILED(result) || !env || !g_overlayHwnd) {
            char msg[160];
            snprintf(msg, sizeof(msg), "Env creation failed: HRESULT=0x%08lX", (unsigned long)result);
            printf("[GTASA-Win] WebView2 %s\n", msg);
            OmpCefHandshake::LogDiagnostic("WebView2", msg);
            SampOverlay::AddChatMessage(0xFF6666FF, "[CEF Error] Microsoft Edge WebView2 Runtime is missing or blocked. Install WebView2 Runtime and restart.");
            return S_OK;
        }
        OmpCefHandshake::LogDiagnostic("WebView2", "Env created, creating controller...");
        g_env = env;
        g_env->AddRef();
        g_env->CreateCoreWebView2Controller(g_overlayHwnd, new ControllerCompletedHandler());
        return S_OK;
    }

private:
    LONG ref_ = 1;
};

} // namespace

void Init(HWND parentHwnd) {
    if (g_initializing || !parentHwnd) return;
    g_initializing = true;
    g_parentHwnd = parentHwnd;

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    WNDCLASSA wc{};
    wc.lpfnWndProc = OverlayWndProc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "RealLifeSampCefOverlay";
    RegisterClassA(&wc);

    // Owned WS_POPUP + WS_EX_LAYERED + WS_EX_TRANSPARENT + DWM glass sheet gives true per-pixel
    // alpha transparency + kernel-level click-through when passive HUD/Chat is displayed.
    DWORD exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    g_overlayHwnd = CreateWindowExA(exStyle, wc.lpszClassName, "", WS_POPUP,
                                    0, 0, 1280, 720, g_parentHwnd, nullptr, wc.hInstance, nullptr);
    if (!g_overlayHwnd) {
        printf("[GTASA-Win] Failed to create CEF overlay HWND\n");
        return;
    }
    // WS_EX_LAYERED windows default to 0 alpha (completely invisible) until
    // SetLayeredWindowAttributes is called!
    SetLayeredWindowAttributes(g_overlayHwnd, 0, 255, LWA_ALPHA);
    MARGINS margins = {-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(g_overlayHwnd, &margins);
    g_inputEnabled = false;

    wchar_t exePath[MAX_PATH] = {};
    DWORD exeLen = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::wstring exeDir;
    if (exeLen > 0 && exeLen < MAX_PATH) {
        std::wstring full(exePath, exeLen);
        size_t slash = full.find_last_of(L"\\/");
        if (slash != std::wstring::npos) exeDir = full.substr(0, slash + 1);
    }

    if (!exeDir.empty()) {
        std::wstring loaderPath = exeDir + L"WebView2Loader.dll";
        g_loaderDll = LoadLibraryW(loaderPath.c_str());
    }
    if (!g_loaderDll) {
        g_loaderDll = LoadLibraryA("WebView2Loader.dll");
    }
    if (!g_loaderDll) {
        char msg[160];
        snprintf(msg, sizeof(msg), "WebView2Loader.dll load failed (err=%lu)", (unsigned long)GetLastError());
        printf("[GTASA-Win] %s — embedded CEF disabled\n", msg);
        OmpCefHandshake::LogDiagnostic("WebView2", msg);
        SampOverlay::AddChatMessage(0xFF6666FF, "[CEF Error] WebView2Loader.dll is missing. Re-run the launcher to repair files.");
        return;
    }

    auto createEnv = (CreateEnvFn)GetProcAddress(g_loaderDll, "CreateCoreWebView2EnvironmentWithOptions");
    if (!createEnv) {
        OmpCefHandshake::LogDiagnostic("WebView2", "Missing CreateCoreWebView2EnvironmentWithOptions export");
        return;
    }

    std::wstring userData;
    if (!exeDir.empty()) {
        userData = exeDir + L"WebView2Data";
    } else {
        wchar_t tempDir[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, tempDir);
        userData = std::wstring(tempDir) + L"RealLifeSampWebView2";
    }
    auto *opts = new EnvOptions(
        L"--enable-gpu-rasterization "
        L"--enable-zero-copy "
        L"--disable-background-timer-throttling "
        L"--disable-renderer-backgrounding "
        L"--disable-backgrounding-occluded-windows "
        L"--autoplay-policy=no-user-gesture-required");
    OmpCefHandshake::LogDiagnostic("WebView2", "Calling CreateCoreWebView2EnvironmentWithOptions...");
    HRESULT hr = createEnv(nullptr, userData.c_str(), opts, new EnvCompletedHandler());
    opts->Release();
    if (FAILED(hr)) {
        char msg[160];
        snprintf(msg, sizeof(msg), "CreateCoreWebView2EnvironmentWithOptions(opts) failed: HRESULT=0x%08lX -> retrying with default options", (unsigned long)hr);
        printf("[GTASA-Win] WebView2 %s\n", msg);
        OmpCefHandshake::LogDiagnostic("WebView2", msg);
        hr = createEnv(nullptr, userData.c_str(), nullptr, new EnvCompletedHandler());
    }
    if (FAILED(hr)) {
        char msg[160];
        snprintf(msg, sizeof(msg), "CreateCoreWebView2EnvironmentWithOptions(default) failed: HRESULT=0x%08lX", (unsigned long)hr);
        printf("[GTASA-Win] WebView2 %s\n", msg);
        OmpCefHandshake::LogDiagnostic("WebView2", msg);
        SampOverlay::AddChatMessage(0xFF6666FF, "[CEF Error] Microsoft Edge WebView2 Runtime is not installed. Please install WebView2 Runtime.");
    }
}

void Tick() {
    if (g_ready) {
        static DWORD s_lastStallReloadTick = 0;
        DWORD nowStallTick = GetTickCount();
        if (g_navigated && OmpCefHandshake::IsHttpPollStalled() &&
            (nowStallTick - s_lastStallReloadTick >= 8000)) {
            s_lastStallReloadTick = nowStallTick;
            OmpCefHandshake::LogDiagnostic("WebView2", "HTTP poll stalled -> auto-reloading CEF host");
            g_navigatedUrl.clear();
            g_navigated = false;
        }
        NavigateIfReady();
    }
    if (g_ready && g_navigated && g_visible) {
        static bool s_hiddenByMenu = false;
        bool menuOpen = OmpCefHandshake::IsGameMenuActive();
        if (menuOpen != s_hiddenByMenu) {
            s_hiddenByMenu = menuOpen;
            if (g_overlayHwnd) ShowWindow(g_overlayHwnd, menuOpen ? SW_HIDE : SW_SHOWNOACTIVATE);
            if (g_controller) g_controller->put_IsVisible(menuOpen ? FALSE : TRUE);
            if (menuOpen && g_parentHwnd) SetFocus(g_parentHwnd);
        }
        if (!menuOpen) {
            bool wantFocus = OmpCefHandshake::HasFocusedBrowser();
            SetWebViewInputEnabled(wantFocus);

            // Throttle Win32 geometry & focus-steal checks to ~15 Hz instead of 200+ Hz per game frame
            static DWORD s_lastGeoCheckTick = 0;
            DWORD nowTick = GetTickCount();
            if (nowTick - s_lastGeoCheckTick >= 66) {
                s_lastGeoCheckTick = nowTick;
                SyncOverlayGeometry(false);
                if (g_overlayHwnd && !IsWindowVisible(g_overlayHwnd) && !IsIconic(g_parentHwnd) && IsWindowVisible(g_parentHwnd)) {
                    ShowWindow(g_overlayHwnd, SW_SHOWNOACTIVATE);
                    if (g_controller) g_controller->put_IsVisible(TRUE);
                }
                // Guard against WebView2 stealing keyboard focus asynchronously when a
                // hidden/passive CEF iframe loads (e.g. inventory/HUD right after spawn).
                if (!wantFocus && g_overlayHwnd && g_parentHwnd) {
                    HWND fg = GetForegroundWindow();
                    HWND foc = GetFocus();
                    if (fg == g_overlayHwnd || foc == g_overlayHwnd ||
                        (foc && IsChild(g_overlayHwnd, foc))) {
                        ReclaimFocusToGame();
                    }
                }
            }
        }
    }
}

void Resize(int, int) {
    SyncOverlayGeometry(true);
}

void ToggleVisible() {
    if (!g_controller || !g_overlayHwnd) return;
    g_visible = !g_visible;
    ShowWindow(g_overlayHwnd, g_visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    g_controller->put_IsVisible(g_visible ? TRUE : FALSE);
    if (!g_visible && g_parentHwnd) {
        SetFocus(g_parentHwnd);
    }
}

bool IsVisible() {
    return g_visible && g_controller != nullptr && g_inputEnabled;
}

void Shutdown() {
    if (g_controller) {
        g_controller->Close();
        g_controller->Release();
        g_controller = nullptr;
    }
    if (g_webview) {
        g_webview->Release();
        g_webview = nullptr;
    }
    if (g_env) {
        g_env->Release();
        g_env = nullptr;
    }
    if (g_overlayHwnd) {
        DestroyWindow(g_overlayHwnd);
        g_overlayHwnd = nullptr;
    }
    if (g_loaderDll) {
        FreeLibrary(g_loaderDll);
        g_loaderDll = nullptr;
    }
    g_ready = false;
    g_navigated = false;
    g_visible = false;
    g_inputEnabled = false;
    g_initializing = false;
}

} // namespace CefWebView2Win
#endif
