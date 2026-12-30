#pragma once

#include <stdint.h>

// Platform-independent Discord Rich Presence + PC Voice Channel Overlay interface.
// Implemented natively on Windows via Discord's \\.\pipe\discord-ipc-0..9 named pipe
// (zero external SDK or extra DLLs); no-op stub on Android/iOS.

namespace DiscordRpc {

constexpr int kMaxVoiceMembers = 16;
constexpr int kAvatarSize = 64; // 64x64 RGBA circular-masked avatar

struct VoiceMember {
    char userId[32] = {};
    char displayName[64] = {};
    char avatarKey[96] = {}; // unique key for RwRaster cache (userId + ":" + avatarHash)
    bool speaking = false;
    bool muted = false;
    bool deafened = false;
    bool hasAvatar = false;
    uint32_t fallbackColorRgba = 0x5865F2FF;
};

struct VoiceOverlayConfig {
    bool enabled = true;
    float posX = 0.014f; // normalized screen X [0..1]
    float posY = 0.36f;  // normalized screen Y [0..1]
    float scale = 1.0f;
    int maxUsers = 8;
};

void Init(const char *appId);
void Update(bool connected, bool spawned, const char *playerName,
            uint16_t playerId, const char *serverName, int onlinePlayers);
void Shutdown();

// Returns number of active Discord VC members copied into `outMembers` (0 when not in a VC or disabled).
int GetVoiceMembers(VoiceMember *outMembers, int maxCount);

// Copies 64x64x4 (16384 bytes) circular-masked RGBA avatar pixels for `avatarKey` if downloaded.
bool CopyAvatarRgba(const char *avatarKey, uint8_t *outRgba64x64);

// Overlay layout/visibility helpers (PC chat commands: /dvc, /dvc test, /dvc auth).
VoiceOverlayConfig GetVoiceOverlayConfig();
bool ToggleVoiceOverlay();
bool ToggleVoicePreview();
void TriggerVoiceAuthorize();
void GetVoiceStatusText(char *outBuf, int outBufSize);

} // namespace DiscordRpc
