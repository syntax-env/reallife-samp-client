#pragma once

#include <stddef.h>
#include <stdint.h>

namespace WeaponSkinSystem {

// Wire protocol constants (Packet 248 — shared with server rl_weaponskins.inc)
constexpr uint8_t kPacketId         = 248;
constexpr uint8_t kSubSetSkin       = 1;
constexpr uint8_t kSubClearWeapon   = 2;
constexpr uint8_t kSubClearAll      = 3;

constexpr uint8_t kFlagCustomModel  = 0x01; // Swap 3D weapon clump with custom modelId
constexpr uint8_t kFlagTexture      = 0x02; // Apply custom PNG/TXD texture override
constexpr uint8_t kFlagColor        = 0x04; // Apply metallic/neon RGBA material finish
constexpr uint8_t kFlagTransform    = 0x08; // Apply custom grip offset (x,y,z) + scale

constexpr int kMaxWeaponId          = 47;

struct WeaponSkinEntry {
    bool active = false;
    uint8_t flags = 0;
    int32_t modelId = 0;
    uint32_t colorRGBA = 0xFFFFFFFFu;
    char texName[32] = {};
    float offX = 0.0f;
    float offY = 0.0f;
    float offZ = 0.0f;
    float scale = 1.0f;
};

// Apply or update a weapon skin on a player (playerId = 0xFFFF for local player).
void SetWeaponSkin(uint16_t playerId, uint8_t weaponId, const WeaponSkinEntry &entry);

// Clear a single weapon skin on a player (playerId = 0xFFFF for local player).
void ClearWeaponSkin(uint16_t playerId, uint8_t weaponId);

// Clear all weapon skins on a player (0xFFFE clears all players).
void ClearAllWeaponSkins(uint16_t playerId);

// Cleanup when a remote player quits.
void OnRemotePlayerQuit(uint16_t playerId);

// Handle server-synced Packet 248 from open.mp rl_weaponskins.inc.
void OnWeaponSkinPacket(const uint8_t *data, size_t len, uint16_t localPlayerId);

// Hookless engine callback invoked from CVisibilityPlugins::RenderWeaponPedsForPC().
// Returns true if this system rendered the weapon (suppressing default RpClumpRender).
bool OnRenderWeapon(void *pedPtr, void *weaponClumpPtr, void *weaponMatrixPtr);

// Optional helper for matching bullet tracer color to a player's equipped weapon skin.
// Returns true and writes 0xRRGGBBAA into outRgba if the player has a color skin on weaponId.
bool GetWeaponSkinColor(uint16_t playerId, uint8_t weaponId, uint32_t &outRgba);

// Reset all active weapon skin states (on reconnect / gamemode restart).
void ResetAll();

// Release cached RenderWare clumps & textures (on game shutdown).
void Shutdown();

} // namespace WeaponSkinSystem
