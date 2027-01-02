#pragma once

#include <stddef.h>
#include <stdint.h>

namespace FashionFxSystem {

enum class Style : uint8_t {
    None            = 0,
    NeonRibbon      = 1, // Dual ankle + speed-stream neon cyber ribbon trail
    FireFootsteps   = 2, // Molten lava footstep rings + rising flame & ember sparks
    IceFootsteps    = 3, // Crystalline 6-point frost star footsteps + icy shimmer mist
    SakuraFootsteps = 4, // Blooming cherry blossom footsteps + fluttering petals
    GroundRune      = 5, // Rotating 3D arcane magic circle + hexagram + rising mana wisps
    RainbowTrail    = 6, // Prismatic HSV-cycling neon ribbon + rainbow footstep rings
    LightningAura   = 7, // Crackling 3D electric arcs around body + shockwave footsteps
    ShadowPhantom   = 8, // Dark violet/crimson void wisps + ghost shadow ribbon trail
    GoldenVip       = 9, // Floating 3D royal crown + golden carpet trail + gold sparks
    DragonAura      = 10, // Super Aura / Dragon Energy: roaring flames + dual helix + pressure rings
    Butterflies     = 11, // 3D flapping glowing butterflies orbiting the body + fairy dust
    CustomJson      = 12, // Data-driven FX loaded from reallife/fx/<name>.json (+ optional .png sprite)
};

// Optional bitmask flags for SetPlayerFx (0 = default: dynamic light on, visible while idle)
constexpr uint8_t kFlagNoLight      = 0x01; // Disable CPointLights dynamic ground glow
constexpr uint8_t kFlagMoveOnly     = 0x02; // Only emit while moving (suppress idle aura)

// Apply or update a Fashion FX style on a player (playerId = 0xFFFF for local player).
// primaryRgb / secondaryRgb are 0x00RRGGBB (pass 0 to use curated signature palette).
void SetPlayerFx(uint16_t playerId,
                 Style style,
                 uint32_t primaryRgb = 0,
                 uint32_t secondaryRgb = 0,
                 float scale = 1.0f,
                 uint8_t flags = 0);

// Apply a data-driven custom FX defined in reallife/fx/<fxName>.json (zero app rebuild needed).
void SetPlayerCustomFxName(uint16_t playerId, const char *fxName);

// Remove Fashion FX from a player (pass 0xFFFE to clear all players).
void ClearPlayerFx(uint16_t playerId);

// Remove a remote player's Fashion FX when they disconnect.
void OnRemotePlayerQuit(uint16_t playerId);

// Handle server-synced Real Life Fashion FX Packet 250.
void OnFashionFxPacket(const uint8_t *data, size_t len, uint16_t localPlayerId);

// Per-frame physics, bone tracking, and point-light update (call from OnGameProcess).
void Update(float dtSeconds);

// 3D RenderWare RwIm3D pass (call from OnRenderWorld).
void Render3D();

// Clear active effects without destroying GPU resources (e.g. on disconnect).
void ResetAll();

// Clear active effects and release RenderWare raster (call from OnGameShutdown).
void Shutdown();

} // namespace FashionFxSystem
