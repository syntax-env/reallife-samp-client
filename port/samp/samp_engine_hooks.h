#pragma once

#include <stdint.h>

// Clean, hookless engine callback interface compiled directly into the decompiled
// GTA:SA engine (no inline hooks, no GlossHook/ShadowHook, no hardcoded RVAs).
// Platform-independent: shared across Android (arm64/armv7), Windows, Linux, and iOS.

struct SampEngineHooks {
    // Data & script path overrides (return nullptr to keep stock GTA:SA path)
    const char *(*get_gta_dat_path)() = nullptr;
    const char *(*get_main_scm_dir)() = nullptr;
    const char *(*get_main_scm_file)() = nullptr;
    const char *(*get_script_img_path)() = nullptr;

    // Boot & frame-rate control
    bool (*want_skip_frontend)() = nullptr;
    int (*get_max_fps)() = nullptr;

    // Lifecycle & per-frame hooks
    void (*on_game_init_once)() = nullptr;
    void (*on_game_initialised)() = nullptr;
    void (*on_game_process)() = nullptr;
    void (*on_game_shutdown)() = nullptr;

    // Render hooks
    void (*on_render_world)() = nullptr;
    void (*on_render_2d)() = nullptr;
    void (*on_render_cef_2d)(int screenW, int screenH) = nullptr;
    void (*on_render_radar_gang_overlay)(bool fullMap) = nullptr;
    bool (*on_render_ped)(void *ped) = nullptr;
    bool (*on_render_ped_shadow)(void *ped) = nullptr;
    bool (*on_render_weapon)(void *ped, void *weaponClump, void *weaponMatrix) = nullptr;
    void (*on_pre_render_object)(void *obj) = nullptr;
    void (*on_post_render_object)(void *obj) = nullptr;

    // Input hook (return true to consume event so GTA:SA ignores it)
    bool (*on_touch_event)(int type, int pointer_id, int x, int y) = nullptr;

    // Adjustable HUD (Pause -> Options -> Controls -> Change Button Position)
    // action: 0 = Save, 1 = Cancel, 2 = Restore Defaults
    void (*on_adjustable_hud_action)(int action) = nullptr;

    // Pause menu interception (return true to open custom SA-MP pause menu instead of stock MobileMenu)
    bool (*on_pause_menu_request)() = nullptr;

    // Optional mobile touch button icon override (returns RwTexture* or nullptr to use stock mobile.txd)
    void *(*get_mobile_icon_texture)(const char *spriteName) = nullptr;

    // Optional custom loading screen texture override (returns new RwTexture* with refCount=1 or nullptr)
    void *(*get_loading_screen_texture)() = nullptr;

    // Combat & damage hooks (called directly from CWeapon::DoBulletImpact / CPedDamageResponseCalculator)
    void (*on_bullet_impact)(void *hitEntity, int weaponId,
                             float ox, float oy, float oz,
                             float hx, float hy, float hz) = nullptr;
    void (*on_ped_damage)(void *victimPed, void *inflictorEntity,
                          int weaponId, int hitZone, float damageFactor) = nullptr;
    void (*on_vehicle_tire_burst)(void *vehicle) = nullptr;
};

// Returns mutable global hook table (SA-MP client registers its callbacks here).
SampEngineHooks &SampGetEngineHooks();

// Engine-side dispatch helpers (fast null-checked wrappers called from src/Code/).
const char *SampHook_GetGtaDatPath();
const char *SampHook_GetMainScmDir();
const char *SampHook_GetMainScmFile();
const char *SampHook_GetScriptImgPath();
bool SampHook_WantSkipFrontend();
int SampHook_GetMaxFps(int fallbackFps);
void SampHook_OnGameInitOnce();
void SampHook_OnGameInitialised();
void SampHook_OnGameProcess();
void SampHook_OnGameShutdown();
void SampHook_OnRenderWorld();
void SampHook_OnRender2D();
void SampHook_OnRenderCef2D(int screenW, int screenH);
void SampHook_OnRenderRadarGangOverlay(bool fullMap);
bool SampHook_OnRenderPed(void *ped);
bool SampHook_OnRenderPedShadow(void *ped);
bool SampHook_OnRenderWeapon(void *ped, void *weaponClump, void *weaponMatrix);
void SampHook_OnPreRenderObject(void *obj);
void SampHook_OnPostRenderObject(void *obj);
bool SampHook_OnTouchEvent(int type, int pointer_id, int x, int y);
void SampHook_OnAdjustableHudAction(int action);
bool SampHook_OnPauseMenuRequest();
void *SampHook_GetMobileIconTexture(const char *spriteName);
void *SampHook_GetLoadingScreenTexture();
void SampHook_OnBulletImpact(void *hitEntity, int weaponId,
                             float ox, float oy, float oz,
                             float hx, float hy, float hz);
void SampHook_OnPedDamage(void *victimPed, void *inflictorEntity,
                          int weaponId, int hitZone, float damageFactor);
void SampHook_OnVehicleTireBurst(void *vehicle);
bool SampHook_UseCJWalk();
void SampHook_SetUseCJWalk(bool useCJWalk);
float SampHook_GetGravity();
void SampHook_SetGravity(float gravity);
