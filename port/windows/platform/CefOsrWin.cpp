#include "CefOsrWin.h"

#ifdef _WIN32

#include <atomic>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "include/cef_api_hash.h"
#include "include/capi/cef_app_capi.h"
#include "include/capi/cef_browser_capi.h"
#include "include/capi/cef_client_capi.h"
#include "include/capi/cef_command_line_capi.h"
#include "include/capi/cef_display_handler_capi.h"
#include "include/capi/cef_frame_capi.h"
#include "include/capi/cef_life_span_handler_capi.h"
#include "include/capi/cef_load_handler_capi.h"
#include "include/capi/cef_render_handler_capi.h"

#include "Code/Renderer/Sprite2d.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"
#include "reallife/OmpCefHandshake.h"

namespace CefOsrWin {
namespace {

// Dynamic libcef.dll C-API function pointers (zero MSVC/MinGW C++ ABI coupling)
using FnCefApiHash = const char *(*)(int version, int entry);
using FnCefInitialize = int (*)(const cef_main_args_t *, const cef_settings_t *, cef_app_t *, void *);
using FnCefShutdown = void (*)();
using FnCefDoMessageLoopWork = void (*)();
using FnCefCreateBrowser = int (*)(const cef_window_info_t *, cef_client_t *, const cef_string_t *,
                                   const cef_browser_settings_t *, cef_dictionary_value_t *, cef_request_context_t *);
using FnCefUtf8ToUtf16 = int (*)(const char *, size_t, cef_string_utf16_t *);
using FnCefUtf16Clear = void (*)(cef_string_utf16_t *);

HMODULE g_libcef = nullptr;
FnCefApiHash p_api_hash = nullptr;
FnCefInitialize p_initialize = nullptr;
FnCefShutdown p_shutdown = nullptr;
FnCefDoMessageLoopWork p_do_work = nullptr;
FnCefCreateBrowser p_create_browser = nullptr;
FnCefUtf8ToUtf16 p_utf8_to_utf16 = nullptr;
FnCefUtf16Clear p_utf16_clear = nullptr;

HWND g_parentHwnd = nullptr;
bool g_active = false;
bool g_navigated = false;
bool g_visible = true;
bool g_focused = false;
bool g_closing = false;
bool g_closed = false;
int g_viewW = 1920;
int g_viewH = 1080;

cef_browser_t *g_browser = nullptr;

// Thread-safe RGBA frame buffer updated in on_paint (UI thread) and uploaded in RenderRW (render thread)
std::mutex g_frameMutex;
std::vector<uint8_t> g_rgbaBuf;
int g_bufW = 0;
int g_bufH = 0;
bool g_frameDirty = false;
bool g_hasFrame = false;

bool g_popupVisible = false;
cef_rect_t g_popupRect = {};
std::vector<uint8_t> g_popupRgba;
int g_popupW = 0;
int g_popupH = 0;

// RenderWare GPU raster (created/updated/destroyed ONLY on RenderWare render thread!)
RwRaster *g_raster = nullptr;
int g_rasterW = 0;
int g_rasterH = 0;
RwRaster *g_popupRaster = nullptr;
int g_popupRasterW = 0;
int g_popupRasterH = 0;
bool g_popupDirty = false;
std::atomic<bool> g_wantDestroyRasters{false};

// Helper: RAII UTF-16 cef_string_t from UTF-8
struct CefStr {
    cef_string_t s{};
    explicit CefStr(const char *utf8) {
        if (utf8 && utf8[0] && p_utf8_to_utf16) {
            p_utf8_to_utf16(utf8, strlen(utf8), &s);
        }
    }
    ~CefStr() {
        if (p_utf16_clear) p_utf16_clear(&s);
    }
    CefStr(const CefStr &) = delete;
    CefStr &operator=(const CefStr &) = delete;
};

static std::string WideToUtf8(const wchar_t *ws) {
    if (!ws || !ws[0]) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, ws, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string out((size_t)(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws, -1, &out[0], n, nullptr, nullptr);
    return out;
}

// Static no-op refcount callbacks for singleton handler structs (owned for process lifetime)
static void CEF_CALLBACK StaticAddRef(cef_base_ref_counted_t *) {}
static int CEF_CALLBACK StaticRelease(cef_base_ref_counted_t *) { return 0; }
static int CEF_CALLBACK StaticHasOneRef(cef_base_ref_counted_t *) { return 1; }
static int CEF_CALLBACK StaticHasAtLeastOneRef(cef_base_ref_counted_t *) { return 1; }

template <typename T>
static void InitStaticBase(T &obj) {
    memset(&obj, 0, sizeof(T));
    obj.base.size = sizeof(T);
    obj.base.add_ref = StaticAddRef;
    obj.base.release = StaticRelease;
    obj.base.has_one_ref = StaticHasOneRef;
    obj.base.has_at_least_one_ref = StaticHasAtLeastOneRef;
}

// ---------------- cef_app_t ----------------
static void CEF_CALLBACK AppOnBeforeCommandLine(cef_app_t *, const cef_string_t *, cef_command_line_t *cmd) {
    if (!cmd) return;
    auto addSw = [&](const char *k) {
        CefStr ks(k);
        cmd->append_switch(cmd, &ks.s);
    };
    auto addSwVal = [&](const char *k, const char *v) {
        CefStr ks(k), vs(v);
        cmd->append_switch_with_value(cmd, &ks.s, &vs.s);
    };
    addSw("disable-gpu-vsync");
    addSw("disable-renderer-backgrounding");
    addSw("disable-background-timer-throttling");
    addSwVal("autoplay-policy", "no-user-gesture-required");
    addSwVal("force-color-profile", "srgb");
    addSwVal("disable-features", "CalculateNativeWinOcclusion");
}

// ---------------- cef_life_span_handler_t ----------------
static void CEF_CALLBACK LifeSpanOnAfterCreated(cef_life_span_handler_t *, cef_browser_t *browser) {
    if (!browser) return;
    if (g_browser) {
        g_browser->base.release(&g_browser->base);
    }
    g_browser = browser;
    g_browser->base.add_ref(&g_browser->base);
    printf("[GTASA-Win] CEF OSR browser created (%dx%d)\n", g_viewW, g_viewH);
    if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
        host->was_resized(host);
        host->base.release(&host->base);
    }
}

static void CEF_CALLBACK LifeSpanOnBeforeClose(cef_life_span_handler_t *, cef_browser_t *) {
    if (g_browser) {
        g_browser->base.release(&g_browser->base);
        g_browser = nullptr;
    }
    g_closed = true;
}

// ---------------- cef_render_handler_t ----------------
static void CEF_CALLBACK RenderGetViewRect(cef_render_handler_t *, cef_browser_t *, cef_rect_t *rect) {
    if (!rect) return;
    rect->x = 0;
    rect->y = 0;
    rect->width = (g_viewW > 0) ? g_viewW : 1280;
    rect->height = (g_viewH > 0) ? g_viewH : 720;
}

static int CEF_CALLBACK RenderGetScreenInfo(cef_render_handler_t *, cef_browser_t *, cef_screen_info_t *info) {
    if (!info) return 0;
    info->device_scale_factor = 1.0f; // 1:1 native PC pixel scale
    info->depth = 32;
    info->depth_per_component = 8;
    info->is_monochrome = 0;
    info->rect = {0, 0, (g_viewW > 0) ? g_viewW : 1280, (g_viewH > 0) ? g_viewH : 720};
    info->available_rect = info->rect;
    return 1;
}

static void CEF_CALLBACK RenderOnPopupShow(cef_render_handler_t *, cef_browser_t *, int show) {
    std::lock_guard<std::mutex> lk(g_frameMutex);
    g_popupVisible = (show != 0);
}

static void CEF_CALLBACK RenderOnPopupSize(cef_render_handler_t *, cef_browser_t *, const cef_rect_t *rect) {
    if (!rect) return;
    std::lock_guard<std::mutex> lk(g_frameMutex);
    g_popupRect = *rect;
}

static inline void CopyBgraRectToRgba(const uint8_t *srcBase, uint8_t *dstBase, int strideW,
                                      int rx, int ry, int rw, int rh, int maxW, int maxH) {
    if (rx < 0) { rw += rx; rx = 0; }
    if (ry < 0) { rh += ry; ry = 0; }
    if (rx + rw > maxW) rw = maxW - rx;
    if (ry + rh > maxH) rh = maxH - ry;
    if (rw <= 0 || rh <= 0) return;

    for (int y = ry; y < ry + rh; ++y) {
        const uint8_t *s = srcBase + ((size_t)y * (size_t)strideW + (size_t)rx) * 4u;
        uint8_t *d = dstBase + ((size_t)y * (size_t)strideW + (size_t)rx) * 4u;
        for (int x = 0; x < rw; ++x) {
            d[0] = s[2]; // R <- B
            d[1] = s[1]; // G <- G
            d[2] = s[0]; // B <- R
            d[3] = s[3]; // A <- A (premultiplied)
            s += 4;
            d += 4;
        }
    }
}

static void CEF_CALLBACK RenderOnPaint(cef_render_handler_t *, cef_browser_t *,
                                       cef_paint_element_type_t type,
                                       size_t dirtyRectsCount, const cef_rect_t *dirtyRects,
                                       const void *buffer, int width, int height) {
    if (!buffer || width <= 0 || height <= 0) return;
    const uint8_t *src = static_cast<const uint8_t *>(buffer);

    std::lock_guard<std::mutex> lk(g_frameMutex);
    if (type == PET_POPUP) {
        g_popupW = width;
        g_popupH = height;
        g_popupRgba.resize((size_t)width * (size_t)height * 4u);
        CopyBgraRectToRgba(src, g_popupRgba.data(), width, 0, 0, width, height, width, height);
        g_popupDirty = true;
        return;
    }

    bool fullCopy = (width != g_bufW || height != g_bufH || !g_hasFrame || dirtyRectsCount == 0 || !dirtyRects);
    if (width != g_bufW || height != g_bufH) {
        g_bufW = width;
        g_bufH = height;
        g_rgbaBuf.resize((size_t)width * (size_t)height * 4u);
        fullCopy = true;
    }

    if (fullCopy) {
        CopyBgraRectToRgba(src, g_rgbaBuf.data(), width, 0, 0, width, height, width, height);
    } else {
        for (size_t i = 0; i < dirtyRectsCount; ++i) {
            CopyBgraRectToRgba(src, g_rgbaBuf.data(), width,
                               dirtyRects[i].x, dirtyRects[i].y,
                               dirtyRects[i].width, dirtyRects[i].height,
                               width, height);
        }
    }
    g_frameDirty = true;
    if (!g_hasFrame) {
        printf("[GTASA-Win] CEF OSR first OnPaint frame: %dx%d\n", width, height);
    }
    g_hasFrame = true;
}

// ---------------- cef_load_handler_t & cef_display_handler_t ----------------
static void CEF_CALLBACK LoadOnLoadEnd(cef_load_handler_t *, cef_browser_t *browser,
                                       cef_frame_t *, int) {
    if (browser && g_focused) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
            host->set_focus(host, 1);
            host->base.release(&host->base);
        }
    }
}

static int CEF_CALLBACK DisplayOnConsoleMessage(cef_display_handler_t *, cef_browser_t *,
                                              cef_log_severity_t level,
                                              const cef_string_t *message,
                                              const cef_string_t *source, int line) {
    if (level >= LOGSEVERITY_WARNING && message && message->str && message->length > 0) {
        std::string msg = WideToUtf8(reinterpret_cast<const wchar_t *>(message->str));
        std::string src = (source && source->str) ? WideToUtf8(reinterpret_cast<const wchar_t *>(source->str)) : "";
        printf("[GTASA-Win] CEF console(%d) %s:%d: %s\n", (int)level, src.c_str(), line, msg.c_str());
    }
    return 0;
}

// ---------------- cef_client_t ----------------
cef_app_t g_app;
cef_client_t g_client;
cef_life_span_handler_t g_lifeSpan;
cef_render_handler_t g_renderHandler;
cef_load_handler_t g_loadHandler;
cef_display_handler_t g_displayHandler;

static cef_life_span_handler_t *CEF_CALLBACK ClientGetLifeSpanHandler(cef_client_t *) {
    return &g_lifeSpan;
}
static cef_render_handler_t *CEF_CALLBACK ClientGetRenderHandler(cef_client_t *) {
    return &g_renderHandler;
}
static cef_load_handler_t *CEF_CALLBACK ClientGetLoadHandler(cef_client_t *) {
    return &g_loadHandler;
}
static cef_display_handler_t *CEF_CALLBACK ClientGetDisplayHandler(cef_client_t *) {
    return &g_displayHandler;
}

static void UploadBufferToRaster(RwRaster *&raster, int &rwW, int &rwH,
                                 const std::vector<uint8_t> &rgba, int w, int h) {
    if (w <= 0 || h <= 0 || rgba.size() < (size_t)w * (size_t)h * 4u) return;
    if (!raster || rwW != w || rwH != h) {
        if (raster) {
            RwRasterDestroy(raster);
            raster = nullptr;
        }
        raster = RwRasterCreate(w, h, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
        rwW = w;
        rwH = h;
    }
    if (!raster) return;
    RwUInt8 *dst = RwRasterLock(raster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
    if (dst) {
        const size_t rowBytes = (size_t)w * 4u;
        const int stride = raster->stride;
        if (stride == (int)rowBytes) {
            memcpy(dst, rgba.data(), rowBytes * (size_t)h);
        } else {
            for (int y = 0; y < h; ++y) {
                memcpy(dst + (size_t)y * (size_t)stride, rgba.data() + (size_t)y * rowBytes, rowBytes);
            }
        }
        RwRasterUnlock(raster);
    }
}

static void DrawQuadRW(RwRaster *raster, float x0, float y0, float x1, float y1) {
    if (!raster) return;
    const RwReal nearZ = CSprite2d::NearScreenZ;
    const RwReal rhw = CSprite2d::RecipNearClip;

    RwIm2DVertex verts[4];
    auto setV = [&](int i, float x, float y, float u, float v) {
        RwIm2DVertexSetScreenX(&verts[i], x);
        RwIm2DVertexSetScreenY(&verts[i], y);
        RwIm2DVertexSetScreenZ(&verts[i], nearZ);
        RwIm2DVertexSetRecipCameraZ(&verts[i], rhw);
        RwIm2DVertexSetIntRGBA(&verts[i], 255, 255, 255, 255);
        RwIm2DVertexSetU(&verts[i], u, rhw);
        RwIm2DVertexSetV(&verts[i], v, rhw);
    };
    setV(0, x0, y0, 0.0f, 0.0f);
    setV(1, x1, y0, 1.0f, 0.0f);
    setV(2, x1, y1, 1.0f, 1.0f);
    setV(3, x0, y1, 0.0f, 1.0f);

    static const RwImVertexIndex idx[6] = {0, 1, 2, 0, 2, 3};
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)raster);
    RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST, verts, 4, (RwImVertexIndex *)idx, 6);
}

static void NavigateIfReady() {
    if (!g_browser || g_navigated) return;
    if (!OmpCefHandshake::IsResourcesReady()) return;
    std::string url = OmpCefHandshake::GetLocalHostUrl();
    if (url.empty()) return;

    if (cef_frame_t *frame = g_browser->get_main_frame(g_browser)) {
        CefStr urlStr(url.c_str());
        frame->load_url(frame, &urlStr.s);
        frame->base.release(&frame->base);
        g_navigated = true;
        g_visible = true;
        printf("[GTASA-Win] CEF OSR navigating to %s\n", url.c_str());
    }
}

} // namespace

bool Init(HWND parentHwnd, int width, int height) {
    if (g_active || !parentHwnd) return g_active;
    g_parentHwnd = parentHwnd;
    g_viewW = (width > 0) ? width : 1920;
    g_viewH = (height > 0) ? height : 1080;

    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    wchar_t *slash = wcsrchr(exePath, L'\\');
    if (slash) *(slash + 1) = L'\0';

    wchar_t cefDirW[MAX_PATH] = {};
    wchar_t libcefPathW[MAX_PATH] = {};
    wchar_t helperPathW[MAX_PATH] = {};
    wchar_t localesDirW[MAX_PATH] = {};
    _snwprintf(cefDirW, MAX_PATH - 1, L"%scef", exePath);
    _snwprintf(libcefPathW, MAX_PATH - 1, L"%scef\\libcef.dll", exePath);
    _snwprintf(helperPathW, MAX_PATH - 1, L"%scef\\cef_helper.exe", exePath);
    _snwprintf(localesDirW, MAX_PATH - 1, L"%scef\\locales", exePath);

    if (GetFileAttributesW(libcefPathW) == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(helperPathW) == INVALID_FILE_ATTRIBUTES) {
        printf("[GTASA-Win] CEF OSR runtime not found in <exeDir>\\cef\\ — falling back to WebView2\n");
        return false;
    }

    g_libcef = LoadLibraryExW(libcefPathW, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!g_libcef) {
        printf("[GTASA-Win] LoadLibraryExW(cef\\libcef.dll) failed (err=%lu) — falling back to WebView2\n",
               GetLastError());
        return false;
    }

    p_api_hash = (FnCefApiHash)GetProcAddress(g_libcef, "cef_api_hash");
    p_initialize = (FnCefInitialize)GetProcAddress(g_libcef, "cef_initialize");
    p_shutdown = (FnCefShutdown)GetProcAddress(g_libcef, "cef_shutdown");
    p_do_work = (FnCefDoMessageLoopWork)GetProcAddress(g_libcef, "cef_do_message_loop_work");
    p_create_browser = (FnCefCreateBrowser)GetProcAddress(g_libcef, "cef_browser_host_create_browser");
    p_utf8_to_utf16 = (FnCefUtf8ToUtf16)GetProcAddress(g_libcef, "cef_string_utf8_to_utf16");
    p_utf16_clear = (FnCefUtf16Clear)GetProcAddress(g_libcef, "cef_string_utf16_clear");
    if (!p_api_hash || !p_initialize || !p_shutdown || !p_do_work ||
        !p_create_browser || !p_utf8_to_utf16 || !p_utf16_clear) {
        printf("[GTASA-Win] Missing required CEF C-API exports in libcef.dll\n");
        FreeLibrary(g_libcef);
        g_libcef = nullptr;
        return false;
    }

    const char *apiHash = p_api_hash(CEF_API_VERSION, 0);
    printf("[GTASA-Win] Loaded CEF OSR libcef.dll (apiHash=%s)\n", apiHash ? apiHash : "null");

    InitStaticBase(g_app);
    g_app.on_before_command_line_processing = AppOnBeforeCommandLine;

    InitStaticBase(g_lifeSpan);
    g_lifeSpan.on_after_created = LifeSpanOnAfterCreated;
    g_lifeSpan.on_before_close = LifeSpanOnBeforeClose;

    InitStaticBase(g_renderHandler);
    g_renderHandler.get_view_rect = RenderGetViewRect;
    g_renderHandler.get_screen_info = RenderGetScreenInfo;
    g_renderHandler.on_popup_show = RenderOnPopupShow;
    g_renderHandler.on_popup_size = RenderOnPopupSize;
    g_renderHandler.on_paint = RenderOnPaint;

    InitStaticBase(g_loadHandler);
    g_loadHandler.on_load_end = LoadOnLoadEnd;

    InitStaticBase(g_displayHandler);
    g_displayHandler.on_console_message = DisplayOnConsoleMessage;

    InitStaticBase(g_client);
    g_client.get_life_span_handler = ClientGetLifeSpanHandler;
    g_client.get_render_handler = ClientGetRenderHandler;
    g_client.get_load_handler = ClientGetLoadHandler;
    g_client.get_display_handler = ClientGetDisplayHandler;

    wchar_t tempDirW[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tempDirW);
    wchar_t cacheDirW[MAX_PATH] = {};
    _snwprintf(cacheDirW, MAX_PATH - 1, L"%sRealLifeSampCefCache", tempDirW);
    CreateDirectoryW(cacheDirW, nullptr);

    std::string helperUtf8 = WideToUtf8(helperPathW);
    std::string resUtf8 = WideToUtf8(cefDirW);
    std::string locUtf8 = WideToUtf8(localesDirW);
    std::string cacheUtf8 = WideToUtf8(cacheDirW);

    cef_settings_t settings{};
    settings.size = sizeof(cef_settings_t);
    settings.no_sandbox = 1;
    settings.windowless_rendering_enabled = 1;
    settings.multi_threaded_message_loop = 0;
    settings.external_message_pump = 0;
    settings.background_color = 0x00000000;
    settings.log_severity = LOGSEVERITY_WARNING;

    CefStr sHelper(helperUtf8.c_str());
    CefStr sRes(resUtf8.c_str());
    CefStr sLoc(locUtf8.c_str());
    CefStr sCache(cacheUtf8.c_str());
    settings.browser_subprocess_path = sHelper.s;
    settings.resources_dir_path = sRes.s;
    settings.locales_dir_path = sLoc.s;
    settings.root_cache_path = sCache.s;

    cef_main_args_t mainArgs{};
    mainArgs.instance = GetModuleHandleA(nullptr);
    if (!p_initialize(&mainArgs, &settings, &g_app, nullptr)) {
        printf("[GTASA-Win] cef_initialize() failed — falling back to WebView2\n");
        FreeLibrary(g_libcef);
        g_libcef = nullptr;
        return false;
    }

    cef_window_info_t winInfo{};
    winInfo.size = sizeof(cef_window_info_t);
    winInfo.windowless_rendering_enabled = 1;
    winInfo.shared_texture_enabled = 0;
    winInfo.parent_window = g_parentHwnd;
    winInfo.runtime_style = CEF_RUNTIME_STYLE_ALLOY;

    cef_browser_settings_t bSettings{};
    bSettings.size = sizeof(cef_browser_settings_t);
    bSettings.windowless_frame_rate = 60;
    bSettings.background_color = 0x00000000;

    CefStr blankUrl("about:blank");
    p_create_browser(&winInfo, &g_client, &blankUrl.s, &bSettings, nullptr, nullptr);

    g_active = true;
    printf("[GTASA-Win] True CEF OSR initialized (RenderWare in-swapchain compositing active!)\n");
    return true;
}

bool IsActive() {
    return g_active;
}

void Tick() {
    if (!g_active || g_closing) return;
    if (p_do_work) {
        p_do_work();
    }
    if (!g_navigated) {
        NavigateIfReady();
    }
    if (g_browser) {
        bool wantFocus = g_visible && !OmpCefHandshake::IsGameMenuActive() &&
                         OmpCefHandshake::HasFocusedBrowser();
        if (wantFocus != g_focused) {
            g_focused = wantFocus;
            if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
                host->set_focus(host, g_focused ? 1 : 0);
                host->base.release(&host->base);
            }
            printf("[GTASA-Win] CEF OSR input -> %s\n", g_focused ? "CEF (interactive)" : "GAME");
        }
    }
}

void Resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    g_viewW = width;
    g_viewH = height;
    if (g_browser) {
        if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
            host->was_resized(host);
            host->base.release(&host->base);
        }
    }
}

void ToggleVisible() {
    g_visible = !g_visible;
    if (!g_visible && g_focused && g_browser) {
        g_focused = false;
        if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
            host->set_focus(host, 0);
            host->base.release(&host->base);
        }
    }
}

bool IsInteractive() {
    return g_active && g_visible && g_focused && !OmpCefHandshake::IsGameMenuActive();
}

void RenderRW(int screenW, int screenH) {
    if (screenW < 0 || screenH < 0 || g_wantDestroyRasters.exchange(false)) {
        if (g_raster) { RwRasterDestroy(g_raster); g_raster = nullptr; }
        if (g_popupRaster) { RwRasterDestroy(g_popupRaster); g_popupRaster = nullptr; }
        g_rasterW = g_rasterH = g_popupRasterW = g_popupRasterH = 0;
        return;
    }
    if (!g_active || !g_visible || OmpCefHandshake::IsGameMenuActive()) return;

    bool drawPopup = false;
    cef_rect_t popRect{};
    {
        std::lock_guard<std::mutex> lk(g_frameMutex);
        if (!g_hasFrame) return;
        if (g_frameDirty) {
            UploadBufferToRaster(g_raster, g_rasterW, g_rasterH, g_rgbaBuf, g_bufW, g_bufH);
            g_frameDirty = false;
        }
        drawPopup = g_popupVisible;
        popRect = g_popupRect;
        if (drawPopup && g_popupDirty) {
            UploadBufferToRaster(g_popupRaster, g_popupRasterW, g_popupRasterH, g_popupRgba, g_popupW, g_popupH);
            g_popupDirty = false;
        }
    }

    if (!g_raster) return;

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    // CEF OSR on_paint pixels are premultiplied RGBA -> ONE + INVSRCALPHA avoids dark fringes
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONALWAYS);

    DrawQuadRW(g_raster, 0.0f, 0.0f, (float)screenW, (float)screenH);
    static bool s_loggedFirstDraw = false;
    if (!s_loggedFirstDraw) {
        s_loggedFirstDraw = true;
        printf("[GTASA-Win] CEF OSR first RenderRW quad drawn: %dx%d (raster %dx%d)\n",
               screenW, screenH, g_rasterW, g_rasterH);
    }

    if (drawPopup && g_popupRaster && popRect.width > 0 && popRect.height > 0) {
        float sx = (g_viewW > 0) ? ((float)screenW / (float)g_viewW) : 1.0f;
        float sy = (g_viewH > 0) ? ((float)screenH / (float)g_viewH) : 1.0f;
        DrawQuadRW(g_popupRaster,
                   popRect.x * sx, popRect.y * sy,
                   (popRect.x + popRect.width) * sx, (popRect.y + popRect.height) * sy);
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
}

void OnMouseMove(int x, int y, uint32_t cefMods) {
    if (!IsInteractive() || !g_browser) return;
    if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
        cef_mouse_event_t ev{};
        ev.x = x;
        ev.y = y;
        ev.modifiers = cefMods;
        host->send_mouse_move_event(host, &ev, 0);
        host->base.release(&host->base);
    }
}

void OnMouseButton(int x, int y, int button, bool down, uint32_t cefMods, int clickCount) {
    if (!IsInteractive() || !g_browser) return;
    if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
        if (down) {
            host->set_focus(host, 1);
        }
        cef_mouse_event_t ev{};
        ev.x = x;
        ev.y = y;
        ev.modifiers = cefMods;
        cef_mouse_button_type_t btn = MBT_LEFT;
        if (button == 1) btn = MBT_RIGHT;
        else if (button == 2) btn = MBT_MIDDLE;
        host->send_mouse_click_event(host, &ev, btn, down ? 0 : 1, (clickCount > 0) ? clickCount : 1);
        host->base.release(&host->base);
    }
}

void OnMouseWheel(int x, int y, int deltaX, int deltaY, uint32_t cefMods) {
    if (!IsInteractive() || !g_browser) return;
    if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
        cef_mouse_event_t ev{};
        ev.x = x;
        ev.y = y;
        ev.modifiers = cefMods;
        host->send_mouse_wheel_event(host, &ev, deltaX, deltaY);
        host->base.release(&host->base);
    }
}

void OnKeyEvent(int vkCode, int scanCode, bool down, uint32_t cefMods) {
    if (!IsInteractive() || !g_browser) return;
    if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
        UINT winScan = MapVirtualKeyW((UINT)vkCode, MAPVK_VK_TO_VSC);
        if (winScan == 0 && scanCode > 0) winScan = (UINT)scanCode;
        cef_key_event_t ev{};
        ev.size = sizeof(cef_key_event_t);
        ev.type = down ? KEYEVENT_RAWKEYDOWN : KEYEVENT_KEYUP;
        ev.modifiers = cefMods;
        ev.windows_key_code = vkCode;
        ev.native_key_code = (int)((winScan << 16) | 1);
        if (!down) ev.native_key_code |= (1 << 30) | (1 << 31);
        ev.is_system_key = 0;
        host->send_key_event(host, &ev);

        // Send KEYEVENT_CHAR for Enter so HTML forms/chat inputs submit properly
        if (down && vkCode == VK_RETURN) {
            cef_key_event_t ch{};
            ch.size = sizeof(cef_key_event_t);
            ch.type = KEYEVENT_CHAR;
            ch.modifiers = cefMods;
            ch.windows_key_code = '\r';
            ch.native_key_code = (int)((winScan << 16) | 1);
            ch.is_system_key = 0;
            ch.character = L'\r';
            ch.unmodified_character = L'\r';
            host->send_key_event(host, &ch);
        }
        host->base.release(&host->base);
    }
}

void OnTextInput(const char *utf8) {
    if (!IsInteractive() || !g_browser || !utf8 || !utf8[0]) return;
    wchar_t wbuf[64] = {};
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wbuf, 64);
    if (wlen <= 1) return;
    if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
        for (int i = 0; i < wlen - 1; ++i) {
            cef_key_event_t ev{};
            ev.size = sizeof(cef_key_event_t);
            ev.type = KEYEVENT_CHAR;
            ev.windows_key_code = (int)wbuf[i];
            ev.character = (char16_t)wbuf[i];
            ev.unmodified_character = (char16_t)wbuf[i];
            ev.is_system_key = 0;
            host->send_key_event(host, &ev);
        }
        host->base.release(&host->base);
    }
}

void OnWindowFocusChanged(bool focused) {
    if (!g_active || !g_browser) return;
    if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
        host->set_focus(host, (focused && IsInteractive()) ? 1 : 0);
        host->base.release(&host->base);
    }
}

void Shutdown() {
    if (!g_active) return;
    g_closing = true;
    g_wantDestroyRasters.store(true);

    if (g_browser) {
        if (cef_browser_host_t *host = g_browser->get_host(g_browser)) {
            host->close_browser(host, 1);
            host->base.release(&host->base);
        }
        for (int i = 0; i < 60 && !g_closed; ++i) {
            if (p_do_work) p_do_work();
            Sleep(5);
        }
        if (g_browser) {
            g_browser->base.release(&g_browser->base);
            g_browser = nullptr;
        }
    }
    if (p_shutdown) {
        p_shutdown();
    }
    g_active = false;
    g_navigated = false;
    g_focused = false;
    printf("[GTASA-Win] CEF OSR shut down cleanly\n");
}

} // namespace CefOsrWin
#endif
