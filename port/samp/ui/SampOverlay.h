#pragma once

#include <stdint.h>

// Platform-independent SA-MP 2D Overlay (Dear ImGui + OpenGL ES 2.0).
// Renders live SA-MP chat (with {RRGGBB} color parsing), interactive SA-MP dialogs
// (all 6 styles: MSGBOX, INPUT, LIST, PASSWORD, TABLIST, TABLIST_HEADERS),
// and a compact live sync status HUD.

struct SampOverlayStats {
    bool connected = false;
    bool spawned = false;
    char hostName[128] = {};
    uint16_t localPlayerId = 0;
    int remotePlayers = 0;
    int vehicles = 0;
    int objects = 0;
    int32_t money = 0;
    float posX = 0.0f;
    float posY = 0.0f;
    float posZ = 0.0f;
};

struct SampDialogData {
    bool active = false;
    int16_t dialogId = -1;
    uint8_t style = 0;
    char title[128] = {};
    char button1[64] = {};
    char button2[64] = {};
    char info[4096] = {};
};

struct SampNametagEntry {
    uint16_t playerId = 0;
    char name[32] = {};
    uint32_t rgbaColor = 0xFFFFFFFF;
    float screenX = 0.0f;
    float screenY = 0.0f;
    float distance = 0.0f;
    float health = 100.0f;
    float armour = 0.0f;
    bool showNametag = true;
    bool isAfk = false;
    bool isDead = false;
};

struct SampScoreboardEntry {
    uint16_t playerId = 0;
    char name[32] = {};
    uint32_t rgbaColor = 0xFFFFFFFF;
    int32_t score = 0;
    uint32_t ping = 0;
};

struct SampTextLabel3DEntry {
    float screenX = 0.0f;
    float screenY = 0.0f;
    uint32_t rgbaColor = 0xFFFFFFFF;
    char text[384] = {};
};

struct SampTextDrawEntry {
    uint16_t id = 0;
    bool active = false;
    bool useBox = false;
    bool selectable = false;
    uint8_t align = 0; // 0=left, 1=center, 2=right
    uint8_t style = 0;
    float x = 0.0f;
    float y = 0.0f;
    float letterW = 0.4f;
    float letterH = 1.0f;
    float lineW = 640.0f;
    float lineH = 0.0f;
    uint32_t letterColor = 0xFFFFFFFF; // ABGR (SA-MP wire format)
    uint32_t boxColor = 0x80000000;
    uint32_t bgColor = 0xFF000000;
    uint16_t modelId = 0;
    float rotX = 0.0f;
    float rotY = 0.0f;
    float rotZ = 0.0f;
    float zoom = 1.0f;
    uint16_t color1 = 0xFFFF;
    uint16_t color2 = 0xFFFF;
    char text[512] = {};
};

enum SampKey {
    SAMP_KEY_NONE = 0,
    SAMP_KEY_ENTER,
    SAMP_KEY_ESCAPE,
    SAMP_KEY_BACKSPACE,
    SAMP_KEY_DELETE,
    SAMP_KEY_LEFT,
    SAMP_KEY_RIGHT,
    SAMP_KEY_UP,
    SAMP_KEY_DOWN,
    SAMP_KEY_HOME,
    SAMP_KEY_END,
    SAMP_KEY_TAB,
    SAMP_KEY_F6,
    SAMP_KEY_F7,
    SAMP_KEY_F9,
    SAMP_KEY_F10,
    SAMP_KEY_T,
    SAMP_KEY_SLASH,
    SAMP_KEY_B,
    SAMP_KEY_Q,
    SAMP_KEY_E,
};

using SampDialogResponseFn = void (*)(int16_t dialogId, uint8_t response, int16_t listItem, const char *inputText);
using SampChatSubmitFn = void (*)(const char *text);
using SampTextDrawClickFn = void (*)(uint16_t textDrawId);
using SampPlayerClickFn = void (*)(uint16_t playerId);
using SampObjectEditFn = void (*)(bool playerObject, uint16_t objectId, uint32_t response,
                                  float x, float y, float z, float rx, float ry, float rz);
using SampAttachedObjectEditFn = void (*)(uint32_t response, uint32_t slot, int modelId, int boneId,
                                          const float off[3], const float rot[3], const float scale[3],
                                          uint32_t col1, uint32_t col2);
using SampClassSelectFn = void (*)(int action); // -1 = prev, 0 = spawn, 1 = next

namespace SampOverlay {

void Init();
void Shutdown();

void SetCallbacks(SampDialogResponseFn onDialogResponse, SampChatSubmitFn onChatSubmit);
void SetTextDrawClickCallback(SampTextDrawClickFn onClick);
void SetPlayerClickCallback(SampPlayerClickFn onClick);
void SetObjectEditCallbacks(SampObjectEditFn onObjEdit, SampAttachedObjectEditFn onAttachEdit);
void SetClassSelectCallback(SampClassSelectFn onClassAction);

void OpenObjectEditor(bool playerObject, uint16_t objectId,
                      float x, float y, float z, float rx, float ry, float rz);
void OpenAttachedObjectEditor(uint32_t slot, int modelId, int boneId,
                              const float off[3], const float rot[3], const float scale[3],
                              uint32_t col1, uint32_t col2);
void CloseObjectEditor();
void SetClassSelectionActive(bool active);

void AddChatMessage(uint32_t rgbaColor, const char *text);
void ShowDialog(int16_t dialogId, uint8_t style, const char *title,
                const char *button1, const char *button2, const char *info);
void CloseDialog();
bool IsDialogActive();
bool IsChatInputOpen();
bool NeedsSoftKeyboard();
bool IsInputCaptured();
void ReleaseAllQuickKeys();

void UpdateStats(const SampOverlayStats &stats);
void SetNametags(const SampNametagEntry *entries, int count);
void SetTextLabels3D(const SampTextLabel3DEntry *entries, int count);
void SetScoreboard(const SampScoreboardEntry *entries, int count);
void AddKillFeedEntry(const char *killer, uint32_t killerRgba,
                      const char *victim, uint32_t victimRgba, uint8_t weaponId);
bool IsScoreboardOpen();

void ShowTextDraw(const SampTextDrawEntry &td);
void HideTextDraw(uint16_t id);
void SetTextDrawString(uint16_t id, const char *text);
void SetTextDrawSelectionMode(bool active, uint32_t hoverColorAbgr);
void ClearAllTextDraws();
void ShowGameText(int style, int timeMs, const char *text);
void TriggerHitmarker(bool heavy = false);
void SetQuickbarSlot(int slotIdx, const char *itemName, int modelId, int qty);
void SetQuickbarState(bool visible, bool expanded, int activeSlot);
void SetHudHitboxesNormalized(const char *csv);
bool ToggleDebugHud();
bool IsDebugHudVisible();

// Called from SampHook_OnRender2D (inside RenderWare's 2D pass, valid GLES2 context).
void Render(int screenWidth, int screenHeight);

// Called from SampHook_OnTouchEvent (type: 1=up, 2=down, 3=move, 4=cancel).
// Returns true if the overlay consumed the touch event.
bool OnTouch(int actionType, int pointerId, int x, int y);

// Platform-independent keyboard & UTF-8 text input (SDL2 on PC, soft keyboard on Android/iOS).
// Returns true if the overlay consumed the key event.
bool OnKeyEvent(int sampKey, bool pressed);
void OnTextInput(const char *utf8);

// Returns a cached custom RwTexture* for a native mobile touch button sprite (from
// texdb/mobile_icons/<name>.png or embedded GTA V Tactical pack), or nullptr if none.
void *GetMobileIconTexture(const char *spriteName);

// Creates a fresh RwTexture* (caller owns ref) for the Real Life Roleplay loading screen
// (checks reallife/loading_screen.png on disk first, falls back to embedded PNG).
void *GetLoadingScreenTexture();

} // namespace SampOverlay
