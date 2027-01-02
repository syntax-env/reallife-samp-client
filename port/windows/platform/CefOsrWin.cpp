#include "CefOsrWin.h"

#ifdef _WIN32

#include <atomic>
#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <EGL/eglext_angle.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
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
#include "include/capi/cef_request_handler_capi.h"

#include "Code/Renderer/sprite2d.h"
#include "RWMBR/SDK/driver/mbr/baintogl.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"
#include "reallife/OmpCefHandshake.h"

namespace CefOsrWin {
namespace {

// Dynamic libcef.dll C-API function pointers (zero MSVC/MinGW C++ ABI coupling)
using FnCefApiHash = const char *(*)(int version, int entry);
using FnCefInitialize = int (*)(const cef_main_args_t *, const cef_settings_t *, cef_app_t *, void *);
using FnCefShutdown = void (*)();
using FnCefCreateBrowser = int (*)(const cef_window_info_t *, cef_client_t *, const cef_string_t *,
                                   const cef_browser_settings_t *, cef_dictionary_value_t *, cef_request_context_t *);
using FnCefUtf8ToUtf16 = int (*)(const char *, size_t, cef_string_utf16_t *);
using FnCefUtf16Clear = void (*)(cef_string_utf16_t *);

HMODULE g_libcef = nullptr;
FnCefApiHash p_api_hash = nullptr;
FnCefInitialize p_initialize = nullptr;
FnCefShutdown p_shutdown = nullptr;
FnCefCreateBrowser p_create_browser = nullptr;
FnCefUtf8ToUtf16 p_utf8_to_utf16 = nullptr;
FnCefUtf16Clear p_utf16_clear = nullptr;

HWND g_parentHwnd = nullptr;
std::atomic<bool> g_active{false};
std::string g_navigatedUrl;
std::atomic<bool> g_visible{true};
std::atomic<bool> g_focused{false};
std::atomic<bool> g_closing{false};
std::atomic<bool> g_closed{false};
std::atomic<bool> g_needReloadHost{false};
DWORD g_lastReloadTick = 0;
std::atomic<int> g_viewW{1920};
std::atomic<int> g_viewH{1080};

std::mutex g_browserMutex;
cef_browser_t *g_browser = nullptr;

static cef_browser_t *AddRefBrowser() {
    std::lock_guard<std::mutex> lk(g_browserMutex);
    if (!g_browser) return nullptr;
    g_browser->base.add_ref(&g_browser->base);
    return g_browser;
}

// ============================================================================
// Path A: True Zero-Copy GPU Shared Texture (CEF D3D11 -> ANGLE EGLImage)
// ============================================================================
using FnD3D11CreateDevice = HRESULT(WINAPI *)(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT,
                                              const D3D_FEATURE_LEVEL *, UINT, UINT, ID3D11Device **,
                                              D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);

HMODULE g_d3d11Dll = nullptr;
ID3D11Device *g_cefD3DDevice = nullptr;
ID3D11Device1 *g_cefD3DDevice1 = nullptr;
ID3D11DeviceContext *g_cefD3DCtx = nullptr;
bool g_cefD3DInitTried = false;

// Graphics-thread ANGLE interop pointers (initialized lazily on Graphics Thread)
bool g_angleInteropTried = false;
bool g_angleInteropOk = false;
EGLDisplay g_eglDisplay = EGL_NO_DISPLAY;
ID3D11Device *g_angleD3DDevice = nullptr;
PFNEGLCREATEIMAGEKHRPROC p_eglCreateImageKHR = nullptr;
PFNEGLDESTROYIMAGEKHRPROC p_eglDestroyImageKHR = nullptr;
PFNGLEGLIMAGETARGETTEXTURE2DOESPROC p_glEGLImageTargetTexture2DOES = nullptr;

struct GpuSlot {
    ID3D11Texture2D *cefCopyTex = nullptr;   // owned by CEF private D3D11 device (MISC_SHARED)
    HANDLE sharedHandle = nullptr;            // DXGI legacy shared handle for ANGLE
    ID3D11Texture2D *angleTex = nullptr;      // opened on ANGLE D3D11 device (Graphics Thread)
    EGLImageKHR eglImage = EGL_NO_IMAGE_KHR;  // bound to GL texture (Graphics Thread)
    int w = 0;
    int h = 0;
    DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN;
    std::atomic<uint32_t> gen{0};
    std::atomic<uint32_t> boundGen{0};
    RwRaster *raster = nullptr;
    std::atomic<const void *> rqTex{nullptr};
};

std::mutex g_gpuMutex;
GpuSlot g_gpuSlots[2];
std::atomic<int> g_frontGpuSlot{0};
std::atomic<bool> g_hasGpuFrame{false};
std::atomic<bool> g_gpuPopupVisible{false};
cef_rect_t g_popupRect = {};
GpuSlot g_popupGpuSlot;
std::atomic<bool> g_hasPopupGpuFrame{false};

// ============================================================================
// Path B: Software on_paint fallback (Dirty-Rect glTexSubImage2D on Graphics Thread)
// ============================================================================
std::mutex g_swMutex;
std::vector<uint8_t> g_swRgba;
std::vector<uint8_t> g_swSubScratch;
int g_swW = 0;
int g_swH = 0;
int g_swUploadedW = 0;
int g_swUploadedH = 0;
bool g_swFullUpload = false;
int g_swDirtyX0 = 0, g_swDirtyY0 = 0, g_swDirtyX1 = 0, g_swDirtyY1 = 0;
std::atomic<bool> g_swDirty{false};
std::atomic<bool> g_hasSwFrame{false};
RwRaster *g_swRaster = nullptr;
std::atomic<const void *> g_swRqTex{nullptr};

std::vector<uint8_t> g_swPopupRgba;
int g_swPopupW = 0, g_swPopupH = 0;
int g_swPopupUploadedW = 0, g_swPopupUploadedH = 0;
std::atomic<bool> g_swPopupDirty{false};
RwRaster *g_swPopupRaster = nullptr;
std::atomic<const void *> g_swPopupRqTex{nullptr};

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

static int QueryDisplayRefreshRate() {
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency >= 60) {
        int hz = (int)dm.dmDisplayFrequency;
        if (hz > 144) hz = 144;
        return hz;
    }
    return 60;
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

// ---------------- Private D3D11 Device for CEF Accelerated Paint ----------------
static bool EnsureCefD3D11() {
    if (g_cefD3DInitTried) return (g_cefD3DDevice1 != nullptr && g_cefD3DCtx != nullptr);
    g_cefD3DInitTried = true;

    g_d3d11Dll = LoadLibraryW(L"d3d11.dll");
    if (!g_d3d11Dll) {
        printf("[GTASA-Win] CEF OSR: failed to load d3d11.dll\n");
        return false;
    }
    auto fnCreate = (FnD3D11CreateDevice)GetProcAddress(g_d3d11Dll, "D3D11CreateDevice");
    if (!fnCreate) return false;

    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1};
    D3D_FEATURE_LEVEL gotLevel{};
    HRESULT hr = fnCreate(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                          levels, 3, D3D11_SDK_VERSION, &g_cefD3DDevice, &gotLevel, &g_cefD3DCtx);
    if (FAILED(hr) || !g_cefD3DDevice || !g_cefD3DCtx) {
        printf("[GTASA-Win] CEF OSR: D3D11CreateDevice failed (hr=0x%08lX)\n", hr);
        return false;
    }
    hr = g_cefD3DDevice->QueryInterface(__uuidof(ID3D11Device1), (void **)&g_cefD3DDevice1);
    if (FAILED(hr) || !g_cefD3DDevice1) {
        printf("[GTASA-Win] CEF OSR: QueryInterface(ID3D11Device1) failed (hr=0x%08lX)\n", hr);
        return false;
    }
    return true;
}

static bool CopyAcceleratedIntoSlot(GpuSlot &slot, HANDLE srcHandle) {
    if (!srcHandle || !EnsureCefD3D11()) return false;

    ID3D11Texture2D *srcTex = nullptr;
    HRESULT hr = g_cefD3DDevice1->OpenSharedResource1(srcHandle, __uuidof(ID3D11Texture2D), (void **)&srcTex);
    if (FAILED(hr) || !srcTex) {
        hr = g_cefD3DDevice->OpenSharedResource(srcHandle, __uuidof(ID3D11Texture2D), (void **)&srcTex);
    }
    if (FAILED(hr) || !srcTex) {
        static bool s_loggedOpenErr = false;
        if (!s_loggedOpenErr) {
            s_loggedOpenErr = true;
            printf("[GTASA-Win] CEF OSR: OpenSharedResource1 failed (hr=0x%08lX)\n", hr);
        }
        return false;
    }

    D3D11_TEXTURE2D_DESC desc{};
    srcTex->GetDesc(&desc);
    if (desc.Width == 0 || desc.Height == 0) {
        srcTex->Release();
        return false;
    }

    {
        std::lock_guard<std::mutex> lk(g_gpuMutex);
        if (!slot.cefCopyTex || slot.w != (int)desc.Width || slot.h != (int)desc.Height || slot.fmt != desc.Format) {
            if (slot.cefCopyTex) {
                slot.cefCopyTex->Release();
                slot.cefCopyTex = nullptr;
            }
            slot.sharedHandle = nullptr;

            D3D11_TEXTURE2D_DESC dstDesc{};
            dstDesc.Width = desc.Width;
            dstDesc.Height = desc.Height;
            dstDesc.MipLevels = 1;
            dstDesc.ArraySize = 1;
            dstDesc.Format = desc.Format;
            dstDesc.SampleDesc.Count = 1;
            dstDesc.SampleDesc.Quality = 0;
            dstDesc.Usage = D3D11_USAGE_DEFAULT;
            dstDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            dstDesc.CPUAccessFlags = 0;
            dstDesc.MiscFlags = D3D11_RESOURCE_MISC_SHARED;

            hr = g_cefD3DDevice->CreateTexture2D(&dstDesc, nullptr, &slot.cefCopyTex);
            if (FAILED(hr) || !slot.cefCopyTex) {
                printf("[GTASA-Win] CEF OSR: CreateTexture2D(%ux%u) failed (hr=0x%08lX)\n",
                       desc.Width, desc.Height, hr);
                srcTex->Release();
                return false;
            }
            IDXGIResource *dxgiRes = nullptr;
            hr = slot.cefCopyTex->QueryInterface(__uuidof(IDXGIResource), (void **)&dxgiRes);
            if (FAILED(hr) || !dxgiRes) {
                slot.cefCopyTex->Release();
                slot.cefCopyTex = nullptr;
                srcTex->Release();
                return false;
            }
            hr = dxgiRes->GetSharedHandle(&slot.sharedHandle);
            dxgiRes->Release();
            if (FAILED(hr) || !slot.sharedHandle) {
                slot.cefCopyTex->Release();
                slot.cefCopyTex = nullptr;
                srcTex->Release();
                return false;
            }
            slot.w = (int)desc.Width;
            slot.h = (int)desc.Height;
            slot.fmt = desc.Format;
            slot.gen.fetch_add(1, std::memory_order_release);
        }

        // Pure GPU-to-GPU VRAM copy (~0.05 ms, zero CPU readback)
        g_cefD3DCtx->CopyResource(slot.cefCopyTex, srcTex);
        g_cefD3DCtx->Flush();
    }

    srcTex->Release();
    return true;
}

// ---------------- ANGLE Graphics Thread Interop ----------------
static bool EnsureAngleInteropOnGraphicsThread() {
    if (g_angleInteropTried) return g_angleInteropOk;
    g_angleInteropTried = true;

    g_eglDisplay = eglGetCurrentDisplay();
    if (g_eglDisplay == EGL_NO_DISPLAY) {
        printf("[GTASA-Win] CEF OSR: eglGetCurrentDisplay() returned EGL_NO_DISPLAY\n");
        return false;
    }

    auto fnQueryDpy = (PFNEGLQUERYDISPLAYATTRIBEXTPROC)eglGetProcAddress("eglQueryDisplayAttribEXT");
    auto fnQueryDev = (PFNEGLQUERYDEVICEATTRIBEXTPROC)eglGetProcAddress("eglQueryDeviceAttribEXT");
    p_eglCreateImageKHR = (PFNEGLCREATEIMAGEKHRPROC)eglGetProcAddress("eglCreateImageKHR");
    p_eglDestroyImageKHR = (PFNEGLDESTROYIMAGEKHRPROC)eglGetProcAddress("eglDestroyImageKHR");
    p_glEGLImageTargetTexture2DOES =
        (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)eglGetProcAddress("glEGLImageTargetTexture2DOES");

    if (!fnQueryDpy || !fnQueryDev || !p_eglCreateImageKHR || !p_eglDestroyImageKHR || !p_glEGLImageTargetTexture2DOES) {
        printf("[GTASA-Win] CEF OSR: missing ANGLE EGL/D3D11 interop entry points\n");
        return false;
    }

    EGLAttrib eglDev = 0;
    if (!fnQueryDpy(g_eglDisplay, EGL_DEVICE_EXT, &eglDev) || !eglDev) {
        printf("[GTASA-Win] CEF OSR: eglQueryDisplayAttribEXT(EGL_DEVICE_EXT) failed\n");
        return false;
    }
    EGLAttrib d3dPtr = 0;
    if (!fnQueryDev((EGLDeviceEXT)eglDev, EGL_D3D11_DEVICE_ANGLE, &d3dPtr) || !d3dPtr) {
        printf("[GTASA-Win] CEF OSR: eglQueryDeviceAttribEXT(EGL_D3D11_DEVICE_ANGLE) failed\n");
        return false;
    }
    g_angleD3DDevice = reinterpret_cast<ID3D11Device *>(d3dPtr);
    g_angleInteropOk = true;
    printf("[GTASA-Win] CEF OSR: ANGLE D3D11 zero-copy interop ready (d3d11=%p)\n", (void *)g_angleD3DDevice);
    return true;
}

static void SyncGpuSlotOnGraphicsThread(GpuSlot &slot, const char *label, unsigned int glTexId) {
    uint32_t wantGen = slot.gen.load(std::memory_order_acquire);
    if (wantGen == 0 || slot.boundGen.load(std::memory_order_relaxed) == wantGen) return;
    if (!EnsureAngleInteropOnGraphicsThread()) return;

    if (slot.eglImage != EGL_NO_IMAGE_KHR) {
        p_eglDestroyImageKHR(g_eglDisplay, slot.eglImage);
        slot.eglImage = EGL_NO_IMAGE_KHR;
    }
    if (slot.angleTex) {
        slot.angleTex->Release();
        slot.angleTex = nullptr;
    }

    // Hold g_gpuMutex across OpenSharedResource so CopyAcceleratedIntoSlot cannot release
    // slot.cefCopyTex (invalidating hShare) while ANGLE is opening the shared handle.
    HRESULT hr = E_FAIL;
    int w = 0, h = 0;
    {
        std::lock_guard<std::mutex> lk(g_gpuMutex);
        HANDLE hShare = slot.sharedHandle;
        w = slot.w;
        h = slot.h;
        if (!hShare) return;
        hr = g_angleD3DDevice->OpenSharedResource(hShare, __uuidof(ID3D11Texture2D), (void **)&slot.angleTex);
    }
    if (FAILED(hr) || !slot.angleTex) {
        printf("[GTASA-Win] CEF OSR: ANGLE OpenSharedResource(%s) failed (hr=0x%08lX)\n", label, hr);
        return;
    }

    EGLImageKHR img = p_eglCreateImageKHR(g_eglDisplay, EGL_NO_CONTEXT, EGL_D3D11_TEXTURE_ANGLE,
                                          (EGLClientBuffer)slot.angleTex, nullptr);
    if (img == EGL_NO_IMAGE_KHR) {
        printf("[GTASA-Win] CEF OSR: eglCreateImageKHR(%s) failed (err=0x%04X)\n", label, eglGetError());
        slot.angleTex->Release();
        slot.angleTex = nullptr;
        return;
    }

    slot.eglImage = img;
    p_glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, slot.eglImage);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    slot.boundGen.store(wantGen, std::memory_order_release);

    printf("[GTASA-Win] CEF OSR zero-copy GPU EGLImage bound (%s, %dx%d, glTex=%u)\n", label, w, h, glTexId);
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
    {
        std::lock_guard<std::mutex> lk(g_browserMutex);
        if (g_browser) {
            g_browser->base.release(&g_browser->base);
        }
        g_browser = browser;
        g_browser->base.add_ref(&g_browser->base);
    }
    printf("[GTASA-Win] CEF OSR browser created (%dx%d)\n", g_viewW.load(), g_viewH.load());
    if (cef_browser_host_t *host = browser->get_host(browser)) {
        host->was_resized(host);
        host->base.release(&host->base);
    }
}

static void CEF_CALLBACK LifeSpanOnBeforeClose(cef_life_span_handler_t *, cef_browser_t *) {
    {
        std::lock_guard<std::mutex> lk(g_browserMutex);
        if (g_browser) {
            g_browser->base.release(&g_browser->base);
            g_browser = nullptr;
        }
    }
    g_closed.store(true, std::memory_order_release);
}

// ---------------- cef_render_handler_t ----------------
static void CEF_CALLBACK RenderGetViewRect(cef_render_handler_t *, cef_browser_t *, cef_rect_t *rect) {
    if (!rect) return;
    int w = g_viewW.load(std::memory_order_relaxed);
    int h = g_viewH.load(std::memory_order_relaxed);
    rect->x = 0;
    rect->y = 0;
    rect->width = (w > 0) ? w : 1280;
    rect->height = (h > 0) ? h : 720;
}

static int CEF_CALLBACK RenderGetScreenInfo(cef_render_handler_t *, cef_browser_t *, cef_screen_info_t *info) {
    if (!info) return 0;
    int w = g_viewW.load(std::memory_order_relaxed);
    int h = g_viewH.load(std::memory_order_relaxed);
    info->device_scale_factor = 1.0f;
    info->depth = 32;
    info->depth_per_component = 8;
    info->is_monochrome = 0;
    info->rect = {0, 0, (w > 0) ? w : 1280, (h > 0) ? h : 720};
    info->available_rect = info->rect;
    return 1;
}

static void CEF_CALLBACK RenderOnPopupShow(cef_render_handler_t *, cef_browser_t *, int show) {
    g_gpuPopupVisible.store(show != 0, std::memory_order_release);
}

static void CEF_CALLBACK RenderOnPopupSize(cef_render_handler_t *, cef_browser_t *, const cef_rect_t *rect) {
    if (!rect) return;
    std::lock_guard<std::mutex> lk(g_gpuMutex);
    g_popupRect = *rect;
}

static void CEF_CALLBACK RenderOnAcceleratedPaint(cef_render_handler_t *, cef_browser_t *,
                                                  cef_paint_element_type_t type,
                                                  size_t, const cef_rect_t *,
                                                  const cef_accelerated_paint_info_t *info) {
    if (!info || !info->shared_texture_handle || g_closing.load(std::memory_order_relaxed)) return;

    if (type == PET_POPUP) {
        if (CopyAcceleratedIntoSlot(g_popupGpuSlot, info->shared_texture_handle)) {
            g_hasPopupGpuFrame.store(true, std::memory_order_release);
        }
        return;
    }

    int writeIdx = 1 - g_frontGpuSlot.load(std::memory_order_acquire);
    if (CopyAcceleratedIntoSlot(g_gpuSlots[writeIdx], info->shared_texture_handle)) {
        g_frontGpuSlot.store(writeIdx, std::memory_order_release);
        if (!g_hasGpuFrame.exchange(true, std::memory_order_release)) {
            printf("[GTASA-Win] CEF OSR first OnAcceleratedPaint frame: %dx%d (zero-copy GPU)\n",
                   g_gpuSlots[writeIdx].w, g_gpuSlots[writeIdx].h);
        }
    }
}

// Fast 32-bit SWAR BGRA -> RGBA conversion (auto-vectorized by Clang -O2)
static inline void CopyBgraRectToRgba(const uint8_t *srcBase, uint8_t *dstBase, int strideW,
                                      int rx, int ry, int rw, int rh, int maxW, int maxH) {
    if (rx < 0) { rw += rx; rx = 0; }
    if (ry < 0) { rh += ry; ry = 0; }
    if (rx + rw > maxW) rw = maxW - rx;
    if (ry + rh > maxH) rh = maxH - ry;
    if (rw <= 0 || rh <= 0) return;

    for (int y = ry; y < ry + rh; ++y) {
        const uint32_t *s = reinterpret_cast<const uint32_t *>(srcBase) + (size_t)y * (size_t)strideW + (size_t)rx;
        uint32_t *d = reinterpret_cast<uint32_t *>(dstBase) + (size_t)y * (size_t)strideW + (size_t)rx;
        for (int x = 0; x < rw; ++x) {
            uint32_t p = s[x];
            d[x] = (p & 0xFF00FF00u) | ((p & 0x00FF0000u) >> 16) | ((p & 0x000000FFu) << 16);
        }
    }
}

static void CEF_CALLBACK RenderOnPaint(cef_render_handler_t *, cef_browser_t *,
                                       cef_paint_element_type_t type,
                                       size_t dirtyRectsCount, const cef_rect_t *dirtyRects,
                                       const void *buffer, int width, int height) {
    if (!buffer || width <= 0 || height <= 0 || g_closing.load(std::memory_order_relaxed)) return;
    const uint8_t *src = static_cast<const uint8_t *>(buffer);

    std::lock_guard<std::mutex> lk(g_swMutex);
    if (type == PET_POPUP) {
        g_swPopupW = width;
        g_swPopupH = height;
        g_swPopupRgba.resize((size_t)width * (size_t)height * 4u);
        CopyBgraRectToRgba(src, g_swPopupRgba.data(), width, 0, 0, width, height, width, height);
        g_swPopupDirty.store(true, std::memory_order_release);
        return;
    }

    bool fullCopy = (width != g_swW || height != g_swH || !g_hasSwFrame.load() ||
                     dirtyRectsCount == 0 || !dirtyRects);
    if (width != g_swW || height != g_swH) {
        g_swW = width;
        g_swH = height;
        g_swRgba.resize((size_t)width * (size_t)height * 4u);
        fullCopy = true;
    }

    if (fullCopy) {
        CopyBgraRectToRgba(src, g_swRgba.data(), width, 0, 0, width, height, width, height);
        g_swFullUpload = true;
        g_swDirtyX0 = 0; g_swDirtyY0 = 0; g_swDirtyX1 = width; g_swDirtyY1 = height;
    } else {
        int x0 = g_swDirty.load() ? g_swDirtyX0 : width;
        int y0 = g_swDirty.load() ? g_swDirtyY0 : height;
        int x1 = g_swDirty.load() ? g_swDirtyX1 : 0;
        int y1 = g_swDirty.load() ? g_swDirtyY1 : 0;
        for (size_t i = 0; i < dirtyRectsCount; ++i) {
            const cef_rect_t &r = dirtyRects[i];
            CopyBgraRectToRgba(src, g_swRgba.data(), width, r.x, r.y, r.width, r.height, width, height);
            int rx0 = (r.x < 0) ? 0 : r.x;
            int ry0 = (r.y < 0) ? 0 : r.y;
            int rx1 = (r.x + r.width > width) ? width : (r.x + r.width);
            int ry1 = (r.y + r.height > height) ? height : (r.y + r.height);
            if (rx0 < x0) x0 = rx0;
            if (ry0 < y0) y0 = ry0;
            if (rx1 > x1) x1 = rx1;
            if (ry1 > y1) y1 = ry1;
        }
        g_swDirtyX0 = x0; g_swDirtyY0 = y0; g_swDirtyX1 = x1; g_swDirtyY1 = y1;
    }
    g_swDirty.store(true, std::memory_order_release);
    if (!g_hasSwFrame.exchange(true, std::memory_order_release)) {
        printf("[GTASA-Win] CEF OSR first software OnPaint frame: %dx%d (dirty-rect GL upload)\n", width, height);
    }
}

// ---------------- cef_load_handler_t & cef_display_handler_t ----------------
static void CEF_CALLBACK LoadOnLoadEnd(cef_load_handler_t *, cef_browser_t *browser,
                                       cef_frame_t *, int) {
    if (browser && g_focused.load(std::memory_order_relaxed)) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
            host->set_focus(host, 1);
            host->base.release(&host->base);
        }
    }
}

static void CEF_CALLBACK LoadOnLoadError(cef_load_handler_t *, cef_browser_t *,
                                         cef_frame_t *frame, cef_errorcode_t errorCode,
                                         const cef_string_t *, const cef_string_t *failedUrl) {
    if (errorCode == ERR_ABORTED) return;
    if (frame && frame->is_main(frame)) {
        std::string u = (failedUrl && failedUrl->str) ? WideToUtf8(reinterpret_cast<const wchar_t *>(failedUrl->str)) : "";
        char buf[384];
        snprintf(buf, sizeof(buf), "Main-frame load error (%d) on '%s' -> scheduling auto-reload", (int)errorCode, u.c_str());
        printf("[GTASA-Win] CEF %s\n", buf);
        OmpCefHandshake::LogDiagnostic("CefOsr", buf);
        g_needReloadHost.store(true, std::memory_order_release);
    }
}

static void CEF_CALLBACK RequestOnRenderProcessTerminated(cef_request_handler_t *, cef_browser_t *,
                                                          cef_termination_status_t status,
                                                          int error_code,
                                                          const cef_string_t *) {
    char buf[256];
    snprintf(buf, sizeof(buf), "Renderer process terminated (status=%d err=%d) -> auto-reloading CEF host",
             (int)status, error_code);
    printf("[GTASA-Win] CEF %s\n", buf);
    OmpCefHandshake::LogDiagnostic("CefOsr", buf);
    g_needReloadHost.store(true, std::memory_order_release);
}

static int CEF_CALLBACK DisplayOnConsoleMessage(cef_display_handler_t *, cef_browser_t *,
                                              cef_log_severity_t level,
                                              const cef_string_t *message,
                                              const cef_string_t *source, int line) {
    if (level >= LOGSEVERITY_WARNING && message && message->str && message->length > 0) {
        std::string msg = WideToUtf8(reinterpret_cast<const wchar_t *>(message->str));
        std::string src = (source && source->str) ? WideToUtf8(reinterpret_cast<const wchar_t *>(source->str)) : "";
        char buf[1024];
        snprintf(buf, sizeof(buf), "console(%d) %s:%d: %s", (int)level, src.c_str(), line, msg.c_str());
        printf("[GTASA-Win] CEF %s\n", buf);
        OmpCefHandshake::LogDiagnostic("CefOsr", buf);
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
cef_request_handler_t g_requestHandler;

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
static cef_request_handler_t *CEF_CALLBACK ClientGetRequestHandler(cef_client_t *) {
    return &g_requestHandler;
}

static RwRaster *EnsurePlaceholderRaster(RwRaster *&raster, std::atomic<const void *> &rqTexOut) {
    if (!raster) {
        raster = RwRasterCreate(4, 4, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
        if (raster) {
            // RWMBR lazily creates rasExt->tex inside RwRasterUnlock; seed 4x4 (64B) once.
            if (RwUInt8 *px = RwRasterLock(raster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH)) {
                memset(px, 0, (size_t)raster->stride * (size_t)raster->height);
                RwRasterUnlock(raster);
            }
            rqTexOut.store(RASTEREXTFROMRASTER(raster)->tex, std::memory_order_release);
        }
    }
    return raster;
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
    if (!OmpCefHandshake::IsResourcesReady()) {
        if (!g_navigatedUrl.empty()) {
            g_navigatedUrl.clear();
            if (cef_browser_t *browser = AddRefBrowser()) {
                if (cef_frame_t *frame = browser->get_main_frame(browser)) {
                    CefStr blank("about:blank");
                    frame->load_url(frame, &blank.s);
                    frame->base.release(&frame->base);
                }
                browser->base.release(&browser->base);
            }
        }
        return;
    }
    std::string url = OmpCefHandshake::GetLocalHostUrl();
    if (url.empty() || url == g_navigatedUrl) return;

    cef_browser_t *browser = AddRefBrowser();
    if (!browser) return;

    if (cef_frame_t *frame = browser->get_main_frame(browser)) {
        CefStr urlStr(url.c_str());
        frame->load_url(frame, &urlStr.s);
        frame->base.release(&frame->base);
        g_navigatedUrl = url;
        g_visible.store(true, std::memory_order_release);
        printf("[GTASA-Win] CEF OSR navigating to %s\n", url.c_str());
        OmpCefHandshake::LogDiagnostic("CefOsr", ("Navigating to " + url).c_str());
    }
    browser->base.release(&browser->base);
}

static void DestroySlotRasters() {
    for (int i = 0; i < 2; ++i) {
        g_gpuSlots[i].rqTex.store(nullptr, std::memory_order_release);
        g_gpuSlots[i].boundGen.store(0, std::memory_order_release);
        if (g_gpuSlots[i].raster) {
            RwRasterDestroy(g_gpuSlots[i].raster);
            g_gpuSlots[i].raster = nullptr;
        }
    }
    g_popupGpuSlot.rqTex.store(nullptr, std::memory_order_release);
    g_popupGpuSlot.boundGen.store(0, std::memory_order_release);
    if (g_popupGpuSlot.raster) {
        RwRasterDestroy(g_popupGpuSlot.raster);
        g_popupGpuSlot.raster = nullptr;
    }
    g_swRqTex.store(nullptr, std::memory_order_release);
    if (g_swRaster) {
        RwRasterDestroy(g_swRaster);
        g_swRaster = nullptr;
    }
    g_swPopupRqTex.store(nullptr, std::memory_order_release);
    if (g_swPopupRaster) {
        RwRasterDestroy(g_swPopupRaster);
        g_swPopupRaster = nullptr;
    }
}

} // namespace

bool Init(HWND parentHwnd, int width, int height) {
    if (g_active.load() || !parentHwnd) return g_active.load();
    g_parentHwnd = parentHwnd;
    g_viewW.store((width > 0) ? width : 1920);
    g_viewH.store((height > 0) ? height : 1080);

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
    p_create_browser = (FnCefCreateBrowser)GetProcAddress(g_libcef, "cef_browser_host_create_browser");
    p_utf8_to_utf16 = (FnCefUtf8ToUtf16)GetProcAddress(g_libcef, "cef_string_utf8_to_utf16");
    p_utf16_clear = (FnCefUtf16Clear)GetProcAddress(g_libcef, "cef_string_utf16_clear");
    if (!p_api_hash || !p_initialize || !p_shutdown ||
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
    g_renderHandler.on_accelerated_paint = RenderOnAcceleratedPaint;

    InitStaticBase(g_loadHandler);
    g_loadHandler.on_load_end = LoadOnLoadEnd;
    g_loadHandler.on_load_error = LoadOnLoadError;

    InitStaticBase(g_displayHandler);
    g_displayHandler.on_console_message = DisplayOnConsoleMessage;

    InitStaticBase(g_requestHandler);
    g_requestHandler.on_render_process_terminated = RequestOnRenderProcessTerminated;

    InitStaticBase(g_client);
    g_client.get_life_span_handler = ClientGetLifeSpanHandler;
    g_client.get_render_handler = ClientGetRenderHandler;
    g_client.get_load_handler = ClientGetLoadHandler;
    g_client.get_display_handler = ClientGetDisplayHandler;
    g_client.get_request_handler = ClientGetRequestHandler;

    wchar_t tempDirW[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tempDirW);
    wchar_t cacheDirW[MAX_PATH] = {};
    const char *envName = getenv("SAMP_NAME");
    const char *envWin = getenv("GTASA_WINDOWED");
    if ((envName && envName[0]) || (envWin && envWin[0] == '1')) {
        _snwprintf(cacheDirW, MAX_PATH - 1, L"%sRealLifeSampCefCache_%lu", tempDirW, (unsigned long)GetCurrentProcessId());
    } else {
        _snwprintf(cacheDirW, MAX_PATH - 1, L"%sRealLifeSampCefCache", tempDirW);
    }
    CreateDirectoryW(cacheDirW, nullptr);

    std::string helperUtf8 = WideToUtf8(helperPathW);
    std::string resUtf8 = WideToUtf8(cefDirW);
    std::string locUtf8 = WideToUtf8(localesDirW);
    std::string cacheUtf8 = WideToUtf8(cacheDirW);

    cef_settings_t settings{};
    settings.size = sizeof(cef_settings_t);
    settings.no_sandbox = 1;
    settings.windowless_rendering_enabled = 1;
    // Dedicated native Windows UI thread for Chromium: zero game-loop stalls & full-speed animations
    settings.multi_threaded_message_loop = 1;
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

    bool gpuAccelAvailable = EnsureCefD3D11();
    int targetFps = QueryDisplayRefreshRate();

    cef_window_info_t winInfo{};
    winInfo.size = sizeof(cef_window_info_t);
    winInfo.windowless_rendering_enabled = 1;
    winInfo.shared_texture_enabled = gpuAccelAvailable ? 1 : 0;
    winInfo.parent_window = g_parentHwnd;
    winInfo.runtime_style = CEF_RUNTIME_STYLE_ALLOY;

    cef_browser_settings_t bSettings{};
    bSettings.size = sizeof(cef_browser_settings_t);
    bSettings.windowless_frame_rate = targetFps;
    bSettings.background_color = 0x00000000;

    CefStr blankUrl("about:blank");
    p_create_browser(&winInfo, &g_client, &blankUrl.s, &bSettings, nullptr, nullptr);

    g_active.store(true, std::memory_order_release);
    printf("[GTASA-Win] True CEF OSR initialized (MT-loop=1, GPU-shared=%d, %dHz, in-swapchain compositing)\n",
           winInfo.shared_texture_enabled, targetFps);
    return true;
}

bool IsActive() {
    return g_active.load(std::memory_order_acquire);
}

void Tick() {
    if (!g_active.load(std::memory_order_acquire) || g_closing.load(std::memory_order_relaxed)) return;

    // Self-heal if Chromium main-frame failed to load, renderer crashed, or JS poll stalled
    DWORD nowTick = GetTickCount();
    if (g_needReloadHost.load(std::memory_order_acquire) && (nowTick - g_lastReloadTick >= 1500)) {
        g_needReloadHost.store(false, std::memory_order_release);
        g_lastReloadTick = nowTick;
        g_navigatedUrl.clear();
    } else if (!g_navigatedUrl.empty() && OmpCefHandshake::IsHttpPollStalled() &&
               (nowTick - g_lastReloadTick >= 8000)) {
        g_lastReloadTick = nowTick;
        OmpCefHandshake::LogDiagnostic("CefOsr", "HTTP poll stalled -> auto-reloading CEF host");
        g_navigatedUrl.clear();
    }

    NavigateIfReady();
    bool wantFocus = g_visible.load(std::memory_order_relaxed) &&
                     !OmpCefHandshake::IsGameMenuActive() &&
                     OmpCefHandshake::HasFocusedBrowser();
    if (wantFocus != g_focused.load(std::memory_order_relaxed)) {
        g_focused.store(wantFocus, std::memory_order_release);
        if (cef_browser_t *browser = AddRefBrowser()) {
            if (cef_browser_host_t *host = browser->get_host(browser)) {
                host->set_focus(host, wantFocus ? 1 : 0);
                host->base.release(&host->base);
            }
            browser->base.release(&browser->base);
        }
        printf("[GTASA-Win] CEF OSR input -> %s\n", wantFocus ? "CEF (interactive)" : "GAME");
    }
}

void Resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    g_viewW.store(width, std::memory_order_relaxed);
    g_viewH.store(height, std::memory_order_relaxed);
    if (cef_browser_t *browser = AddRefBrowser()) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
            host->was_resized(host);
            host->base.release(&host->base);
        }
        browser->base.release(&browser->base);
    }
}

void ToggleVisible() {
    bool vis = !g_visible.load(std::memory_order_relaxed);
    g_visible.store(vis, std::memory_order_release);
    if (!vis && g_focused.exchange(false, std::memory_order_release)) {
        if (cef_browser_t *browser = AddRefBrowser()) {
            if (cef_browser_host_t *host = browser->get_host(browser)) {
                host->set_focus(host, 0);
                host->base.release(&host->base);
            }
            browser->base.release(&browser->base);
        }
    }
}

bool IsInteractive() {
    return g_active.load(std::memory_order_relaxed) &&
           g_visible.load(std::memory_order_relaxed) &&
           g_focused.load(std::memory_order_relaxed) &&
           !OmpCefHandshake::IsGameMenuActive();
}

void RenderRW(int screenW, int screenH) {
    if (screenW < 0 || screenH < 0 || g_wantDestroyRasters.exchange(false)) {
        DestroySlotRasters();
        return;
    }
    if (!g_active.load(std::memory_order_relaxed) ||
        !g_visible.load(std::memory_order_relaxed) ||
        OmpCefHandshake::IsGameMenuActive()) {
        return;
    }

    RwRaster *mainRaster = nullptr;
    RwRaster *popupRaster = nullptr;
    bool useGpu = g_hasGpuFrame.load(std::memory_order_acquire);

    if (useGpu) {
        int idx = g_frontGpuSlot.load(std::memory_order_acquire);
        mainRaster = EnsurePlaceholderRaster(g_gpuSlots[idx].raster, g_gpuSlots[idx].rqTex);
        if (g_gpuPopupVisible.load(std::memory_order_acquire) && g_hasPopupGpuFrame.load(std::memory_order_acquire)) {
            popupRaster = EnsurePlaceholderRaster(g_popupGpuSlot.raster, g_popupGpuSlot.rqTex);
        }
    } else if (g_hasSwFrame.load(std::memory_order_acquire)) {
        mainRaster = EnsurePlaceholderRaster(g_swRaster, g_swRqTex);
        if (g_gpuPopupVisible.load(std::memory_order_acquire) && g_swPopupW > 0 && g_swPopupH > 0) {
            popupRaster = EnsurePlaceholderRaster(g_swPopupRaster, g_swPopupRqTex);
        }
    } else {
        return;
    }

    if (!mainRaster) return;

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    // Premultiplied RGBA compositing (ONE + INVSRCALPHA)
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    DrawQuadRW(mainRaster, 0.0f, 0.0f, (float)screenW, (float)screenH);

    static bool s_loggedFirstDraw = false;
    if (!s_loggedFirstDraw) {
        s_loggedFirstDraw = true;
        printf("[GTASA-Win] CEF OSR first RenderRW quad drawn: %dx%d (mode=%s)\n",
               screenW, screenH, useGpu ? "GPU-ZeroCopy" : "SW-DirtyRect");
    }

    if (popupRaster) {
        cef_rect_t pr{};
        {
            std::lock_guard<std::mutex> lk(g_gpuMutex);
            pr = g_popupRect;
        }
        int vw = g_viewW.load(std::memory_order_relaxed);
        int vh = g_viewH.load(std::memory_order_relaxed);
        if (pr.width > 0 && pr.height > 0) {
            float sx = (vw > 0) ? ((float)screenW / (float)vw) : 1.0f;
            float sy = (vh > 0) ? ((float)screenH / (float)vh) : 1.0f;
            DrawQuadRW(popupRaster, pr.x * sx, pr.y * sy, (pr.x + pr.width) * sx, (pr.y + pr.height) * sy);
        }
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
}

void OnMouseMove(int x, int y, uint32_t cefMods) {
    if (!IsInteractive()) return;
    if (cef_browser_t *browser = AddRefBrowser()) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
            cef_mouse_event_t ev{};
            ev.x = x;
            ev.y = y;
            ev.modifiers = cefMods;
            host->send_mouse_move_event(host, &ev, 0);
            host->base.release(&host->base);
        }
        browser->base.release(&browser->base);
    }
}

void OnMouseButton(int x, int y, int button, bool down, uint32_t cefMods, int clickCount) {
    if (!IsInteractive()) return;
    if (cef_browser_t *browser = AddRefBrowser()) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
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
        browser->base.release(&browser->base);
    }
}

void OnMouseWheel(int x, int y, int deltaX, int deltaY, uint32_t cefMods) {
    if (!IsInteractive()) return;
    if (cef_browser_t *browser = AddRefBrowser()) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
            cef_mouse_event_t ev{};
            ev.x = x;
            ev.y = y;
            ev.modifiers = cefMods;
            host->send_mouse_wheel_event(host, &ev, deltaX, deltaY);
            host->base.release(&host->base);
        }
        browser->base.release(&browser->base);
    }
}

void OnKeyEvent(int vkCode, int scanCode, bool down, uint32_t cefMods) {
    if (!IsInteractive()) return;
    if (cef_browser_t *browser = AddRefBrowser()) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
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
        browser->base.release(&browser->base);
    }
}

void OnTextInput(const char *utf8) {
    if (!IsInteractive() || !utf8 || !utf8[0]) return;
    wchar_t wbuf[64] = {};
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wbuf, 64);
    if (wlen <= 1) return;
    if (cef_browser_t *browser = AddRefBrowser()) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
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
        browser->base.release(&browser->base);
    }
}

void OnWindowFocusChanged(bool focused) {
    if (!g_active.load(std::memory_order_relaxed)) return;
    if (cef_browser_t *browser = AddRefBrowser()) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
            host->set_focus(host, (focused && IsInteractive()) ? 1 : 0);
            host->base.release(&host->base);
        }
        browser->base.release(&browser->base);
    }
}

void Shutdown() {
    if (!g_active.exchange(false, std::memory_order_acq_rel)) return;
    g_closing.store(true, std::memory_order_release);
    g_wantDestroyRasters.store(true, std::memory_order_release);

    if (cef_browser_t *browser = AddRefBrowser()) {
        if (cef_browser_host_t *host = browser->get_host(browser)) {
            host->close_browser(host, 1);
            host->base.release(&host->base);
        }
        browser->base.release(&browser->base);
        for (int i = 0; i < 120 && !g_closed.load(std::memory_order_acquire); ++i) {
            Sleep(5);
        }
    }

    {
        std::lock_guard<std::mutex> lk(g_browserMutex);
        if (g_browser) {
            g_browser->base.release(&g_browser->base);
            g_browser = nullptr;
        }
    }

    if (p_shutdown) {
        p_shutdown();
    }

    {
        std::lock_guard<std::mutex> lk(g_gpuMutex);
        for (int i = 0; i < 2; ++i) {
            if (g_gpuSlots[i].cefCopyTex) { g_gpuSlots[i].cefCopyTex->Release(); g_gpuSlots[i].cefCopyTex = nullptr; }
        }
        if (g_popupGpuSlot.cefCopyTex) { g_popupGpuSlot.cefCopyTex->Release(); g_popupGpuSlot.cefCopyTex = nullptr; }
        if (g_cefD3DDevice1) { g_cefD3DDevice1->Release(); g_cefD3DDevice1 = nullptr; }
        if (g_cefD3DCtx) { g_cefD3DCtx->Release(); g_cefD3DCtx = nullptr; }
        if (g_cefD3DDevice) { g_cefD3DDevice->Release(); g_cefD3DDevice = nullptr; }
    }

    g_navigatedUrl.clear();
    g_focused.store(false);
    printf("[GTASA-Win] CEF OSR shut down cleanly\n");
}

} // namespace CefOsrWin

// ============================================================================
// Graphics-thread hooks called from RQ_Command_rqSelectTexture (RQES2Texture.cpp)
// Zero overhead for non-CEF textures; zero RenderQueue flushes!
// ============================================================================
bool CefOsrWin_NeedsGraphicsSync(const void *rqTex) {
    if (!rqTex || !CefOsrWin::g_active.load(std::memory_order_relaxed)) return false;

    for (int i = 0; i < 2; ++i) {
        if (rqTex == CefOsrWin::g_gpuSlots[i].rqTex.load(std::memory_order_acquire)) {
            uint32_t g = CefOsrWin::g_gpuSlots[i].gen.load(std::memory_order_acquire);
            return g != 0 && CefOsrWin::g_gpuSlots[i].boundGen.load(std::memory_order_relaxed) != g;
        }
    }
    if (rqTex == CefOsrWin::g_popupGpuSlot.rqTex.load(std::memory_order_acquire)) {
        uint32_t g = CefOsrWin::g_popupGpuSlot.gen.load(std::memory_order_acquire);
        return g != 0 && CefOsrWin::g_popupGpuSlot.boundGen.load(std::memory_order_relaxed) != g;
    }
    if (rqTex == CefOsrWin::g_swRqTex.load(std::memory_order_acquire)) {
        return CefOsrWin::g_swDirty.load(std::memory_order_acquire);
    }
    if (rqTex == CefOsrWin::g_swPopupRqTex.load(std::memory_order_acquire)) {
        return CefOsrWin::g_swPopupDirty.load(std::memory_order_acquire);
    }
    return false;
}

void CefOsrWin_GraphicsSyncTexture(const void *rqTex, unsigned int glTexId) {
    if (!rqTex) return;

    // Path A: Zero-copy GPU D3D11 -> EGLImage binding (runs ONLY once per resize!)
    for (int i = 0; i < 2; ++i) {
        if (rqTex == CefOsrWin::g_gpuSlots[i].rqTex.load(std::memory_order_acquire)) {
            CefOsrWin::SyncGpuSlotOnGraphicsThread(CefOsrWin::g_gpuSlots[i], i == 0 ? "view0" : "view1", glTexId);
            return;
        }
    }
    if (rqTex == CefOsrWin::g_popupGpuSlot.rqTex.load(std::memory_order_acquire)) {
        CefOsrWin::SyncGpuSlotOnGraphicsThread(CefOsrWin::g_popupGpuSlot, "popup", glTexId);
        return;
    }

    // Path B: Software fallback — partial dirty-rect glTexSubImage2D (no full 8MB upload!)
    if (rqTex == CefOsrWin::g_swRqTex.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> lk(CefOsrWin::g_swMutex);
        if (!CefOsrWin::g_swDirty.exchange(false, std::memory_order_acq_rel)) return;
        int w = CefOsrWin::g_swW;
        int h = CefOsrWin::g_swH;
        if (w <= 0 || h <= 0 || CefOsrWin::g_swRgba.size() < (size_t)w * (size_t)h * 4u) return;

        if (CefOsrWin::g_swFullUpload || w != CefOsrWin::g_swUploadedW || h != CefOsrWin::g_swUploadedH) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, CefOsrWin::g_swRgba.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            CefOsrWin::g_swUploadedW = w;
            CefOsrWin::g_swUploadedH = h;
            CefOsrWin::g_swFullUpload = false;
        } else {
            int x0 = CefOsrWin::g_swDirtyX0;
            int y0 = CefOsrWin::g_swDirtyY0;
            int rw = CefOsrWin::g_swDirtyX1 - x0;
            int rh = CefOsrWin::g_swDirtyY1 - y0;
            if (rw > 0 && rh > 0) {
                if (x0 == 0 && rw == w) {
                    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y0, w, rh, GL_RGBA, GL_UNSIGNED_BYTE,
                                    CefOsrWin::g_swRgba.data() + (size_t)y0 * (size_t)w * 4u);
                } else {
                    CefOsrWin::g_swSubScratch.resize((size_t)rw * (size_t)rh * 4u);
                    const size_t rowBytes = (size_t)rw * 4u;
                    for (int row = 0; row < rh; ++row) {
                        memcpy(CefOsrWin::g_swSubScratch.data() + (size_t)row * rowBytes,
                               CefOsrWin::g_swRgba.data() + ((size_t)(y0 + row) * (size_t)w + (size_t)x0) * 4u,
                               rowBytes);
                    }
                    glTexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, rw, rh, GL_RGBA, GL_UNSIGNED_BYTE,
                                    CefOsrWin::g_swSubScratch.data());
                }
            }
        }
        return;
    }

    if (rqTex == CefOsrWin::g_swPopupRqTex.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> lk(CefOsrWin::g_swMutex);
        if (!CefOsrWin::g_swPopupDirty.exchange(false, std::memory_order_acq_rel)) return;
        int w = CefOsrWin::g_swPopupW;
        int h = CefOsrWin::g_swPopupH;
        if (w <= 0 || h <= 0 || CefOsrWin::g_swPopupRgba.size() < (size_t)w * (size_t)h * 4u) return;
        if (w != CefOsrWin::g_swPopupUploadedW || h != CefOsrWin::g_swPopupUploadedH) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, CefOsrWin::g_swPopupRgba.data());
            CefOsrWin::g_swPopupUploadedW = w;
            CefOsrWin::g_swPopupUploadedH = h;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, CefOsrWin::g_swPopupRgba.data());
        }
    }
}
#endif
