#pragma once

#include <stddef.h>
#include <stdint.h>
#include <vector>

// Platform-independent Real Life Roleplay custom protocol suite built directly on
// RenderWare RwIm3D + decompiled GTA:SA C++ (shared across Windows PC, Android, iOS).
//
// Packets supported (100% wire-compatible with open.mp Real Life Roleplay server):
//   220 — Aurora / OMP CEF (hookable platform bridge)
//   222 — SampVoice v3.1   (hookable platform bridge + 0xDeadBeef v11 ClientJoin trailer)
//   252 — KillFx / KillStack (3D world burst rings + sparks, 2D animated tier HUD banner)
//   253 — ZoneDome (3D geodesic translucent domes, cylinders, spheres, shrink & pulse)
//   254 — PedClothes / OutfitSystem (native CJ clothes + modular/material state)

struct KillFxHudBanner {
    bool active = false;
    uint8_t tier = 1;
    uint32_t rgbaColor = 0x6EC8FFFF;
    float alpha = 1.0f;
    float scale = 1.0f;
    int frameIndex = 1;
    uint32_t generation = 0;
    const char *title = "";
};

using CefPacketCallbackFn = void (*)(const uint8_t *data, size_t len);
using VoicePacketCallbackFn = void (*)(const uint8_t *data, size_t len);

namespace RealLifeProtocols {

void ResetAll();
void OnRemotePlayerQuit(uint16_t playerId);

// Packet dispatchers called from SampClient::OnGameProcess()
void OnCefPacket(const uint8_t *data, size_t len);          // Packet 220
void OnVoicePacket(const uint8_t *data, size_t len);        // Packet 222
void OnKillFxPacket(const uint8_t *data, size_t len);       // Packet 252
void OnZoneDomePacket(const uint8_t *data, size_t len);     // Packet 253
void OnPedClothesPacket(const uint8_t *data, size_t len);   // Packet 254

// Optional platform bridges for CEF WebView and SampVoice Opus audio
void SetPlatformCallbacks(CefPacketCallbackFn onCef, VoicePacketCallbackFn onVoice);

// Bullet tracer 3D line (used by incoming/outgoing ID_BULLET_SYNC)
void AddBulletTracer(float ox, float oy, float oz, float hx, float hy, float hz, uint32_t rgbaColor);

// Per-frame processing (applies pending CJ clothes rebuilds on main thread)
void Process();
bool OnRenderPed(void *ped);
bool OnRenderPedShadow(void *ped);
void ApplyVoiceLipSyncOnPed(void *ped, bool isOutfitHead = false);

// Called from SampHook_OnRenderWorld() — renders ZoneDomes, KillFx 3D bursts, and bullet tracers
void Render3D();

// Queried by SampOverlay::Render() for the 2D bottom-center KillFx banner
KillFxHudBanner GetKillFxBanner();

// Decodes an in-memory PNG buffer into RGBA32 pixels.
bool DecodePngRgba(const uint8_t *raw, size_t rawSize, int &outW, int &outH, std::vector<uint8_t> &outRgba);

// Decodes reallife/resource/killstack/<tier>/frame_<NNN>.png into RGBA32 pixels.
bool DecodeKillFxFrameRgba(uint8_t tier, int frameIndex, int &outW, int &outH, std::vector<uint8_t> &outRgba);

} // namespace RealLifeProtocols
