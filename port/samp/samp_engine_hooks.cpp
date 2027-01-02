#include "samp_engine_hooks.h"

#if defined(__ANDROID__)
#include <android/log.h>
#define SAMP_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASASamp", __VA_ARGS__)
#else
#include <stdio.h>
#define SAMP_LOGI(...) do { printf("[GTASASamp] " __VA_ARGS__); printf("\n"); } while (0)
#endif

static const char *DefaultGtaDatPath() { return "SAMP\\gta.dat"; }
static const char *DefaultMainScmDir() { return "SAMP"; }
static const char *DefaultMainScmFile() { return "main.scm"; }
static const char *DefaultScriptImgPath() { return "SAMP\\script.img"; }
static bool DefaultWantSkipFrontend() { return true; }
#if defined(_WIN32)
static int DefaultGetMaxFps() { return 0; }  // 0 = unlocked FPS on PC
#else
static int DefaultGetMaxFps() { return 60; }
#endif

static void DefaultOnGameInitOnce() {
    SAMP_LOGI("OnGameInitOnce: core engine initialized, skipping frontend straight to SAMP world");
}

static void DefaultOnGameInitialised() {
    SAMP_LOGI("OnGameInitialised: SAMP/gta.dat + SAMP/main.scm loaded, entering 3D world");
}

static uint32_t g_processFrames = 0;
static void DefaultOnGameProcess() {
    g_processFrames++;
    if (g_processFrames == 1 || g_processFrames == 60 || (g_processFrames % 300) == 0) {
        SAMP_LOGI("OnGameProcess: alive frame=%u", g_processFrames);
    }
}

static SampEngineHooks g_hooks = []() {
    SampEngineHooks h;
    h.get_gta_dat_path = DefaultGtaDatPath;
    h.get_main_scm_dir = DefaultMainScmDir;
    h.get_main_scm_file = DefaultMainScmFile;
    h.get_script_img_path = DefaultScriptImgPath;
    h.want_skip_frontend = DefaultWantSkipFrontend;
    h.get_max_fps = DefaultGetMaxFps;
    h.on_game_init_once = DefaultOnGameInitOnce;
    h.on_game_initialised = DefaultOnGameInitialised;
    h.on_game_process = DefaultOnGameProcess;
    return h;
}();

SampEngineHooks &SampGetEngineHooks() {
    return g_hooks;
}

const char *SampHook_GetGtaDatPath() {
    const char *p = g_hooks.get_gta_dat_path ? g_hooks.get_gta_dat_path() : nullptr;
    return p ? p : "DATA\\GTA.DAT";
}

const char *SampHook_GetMainScmDir() {
    const char *p = g_hooks.get_main_scm_dir ? g_hooks.get_main_scm_dir() : nullptr;
    return p ? p : "data\\script";
}

const char *SampHook_GetMainScmFile() {
    const char *p = g_hooks.get_main_scm_file ? g_hooks.get_main_scm_file() : nullptr;
    return p ? p : "mainV1.scm";
}

const char *SampHook_GetScriptImgPath() {
    const char *p = g_hooks.get_script_img_path ? g_hooks.get_script_img_path() : nullptr;
    return p ? p : "DATA\\SCRIPT\\SCRIPTV1.IMG";
}

bool SampHook_WantSkipFrontend() {
    return g_hooks.want_skip_frontend ? g_hooks.want_skip_frontend() : false;
}

int SampHook_GetMaxFps(int fallbackFps) {
    if (g_hooks.get_max_fps) {
        int fps = g_hooks.get_max_fps();
        if (fps >= 0) return fps;
    }
    return fallbackFps;
}

void SampHook_OnGameInitOnce() {
    if (g_hooks.on_game_init_once) g_hooks.on_game_init_once();
}

void SampHook_OnGameInitialised() {
    if (g_hooks.on_game_initialised) g_hooks.on_game_initialised();
}

void SampHook_OnGameProcess() {
    if (g_hooks.on_game_process) g_hooks.on_game_process();
}

void SampHook_OnGameShutdown() {
    if (g_hooks.on_game_shutdown) g_hooks.on_game_shutdown();
}

void SampHook_OnRenderWorld() {
    if (g_hooks.on_render_world) g_hooks.on_render_world();
}

void SampHook_OnRender2D() {
    if (g_hooks.on_render_2d) g_hooks.on_render_2d();
}

void SampHook_OnRenderCef2D(int screenW, int screenH) {
    if (g_hooks.on_render_cef_2d) g_hooks.on_render_cef_2d(screenW, screenH);
}

void SampHook_OnRenderRadarGangOverlay(bool fullMap) {
    if (g_hooks.on_render_radar_gang_overlay) g_hooks.on_render_radar_gang_overlay(fullMap);
}

bool SampHook_OnRenderPed(void *ped) {
    return g_hooks.on_render_ped ? g_hooks.on_render_ped(ped) : false;
}

bool SampHook_OnRenderWeapon(void *ped, void *weaponClump, void *weaponMatrix) {
    return g_hooks.on_render_weapon ? g_hooks.on_render_weapon(ped, weaponClump, weaponMatrix) : false;
}

bool SampHook_OnRenderPedShadow(void *ped) {
    return g_hooks.on_render_ped_shadow ? g_hooks.on_render_ped_shadow(ped) : false;
}

void SampHook_OnPreRenderObject(void *obj) {
    if (g_hooks.on_pre_render_object) g_hooks.on_pre_render_object(obj);
}

void SampHook_OnPostRenderObject(void *obj) {
    if (g_hooks.on_post_render_object) g_hooks.on_post_render_object(obj);
}

bool SampHook_OnTouchEvent(int type, int pointer_id, int x, int y) {
    return g_hooks.on_touch_event ? g_hooks.on_touch_event(type, pointer_id, x, y) : false;
}

void SampHook_OnAdjustableHudAction(int action) {
    if (g_hooks.on_adjustable_hud_action) g_hooks.on_adjustable_hud_action(action);
}

bool SampHook_OnPauseMenuRequest() {
    return g_hooks.on_pause_menu_request ? g_hooks.on_pause_menu_request() : false;
}

void *SampHook_GetMobileIconTexture(const char *spriteName) {
    return g_hooks.get_mobile_icon_texture ? g_hooks.get_mobile_icon_texture(spriteName) : nullptr;
}

void *SampHook_GetLoadingScreenTexture() {
    return g_hooks.get_loading_screen_texture ? g_hooks.get_loading_screen_texture() : nullptr;
}

void SampHook_OnBulletImpact(void *hitEntity, int weaponId,
                             float ox, float oy, float oz,
                             float hx, float hy, float hz) {
    if (g_hooks.on_bullet_impact) {
        g_hooks.on_bullet_impact(hitEntity, weaponId, ox, oy, oz, hx, hy, hz);
    }
}

void SampHook_OnPedDamage(void *victimPed, void *inflictorEntity,
                          int weaponId, int hitZone, float damageFactor) {
    if (g_hooks.on_ped_damage) {
        g_hooks.on_ped_damage(victimPed, inflictorEntity, weaponId, hitZone, damageFactor);
    }
}

void SampHook_OnVehicleTireBurst(void *vehicle) {
    if (g_hooks.on_vehicle_tire_burst) {
        g_hooks.on_vehicle_tire_burst(vehicle);
    }
}

static bool g_sampUseCJWalk = false;
static float g_sampGravity = 0.008f;

bool SampHook_UseCJWalk() {
    return g_sampUseCJWalk;
}

void SampHook_SetUseCJWalk(bool useCJWalk) {
    g_sampUseCJWalk = useCJWalk;
}

float SampHook_GetGravity() {
    return g_sampGravity;
}

void SampHook_SetGravity(float gravity) {
    g_sampGravity = gravity;
}
