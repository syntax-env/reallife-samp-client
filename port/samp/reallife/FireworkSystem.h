#pragma once

#include <stdint.h>

class CPed;

namespace FireworkSystem {

enum class Pattern : uint8_t {
    Willow = 0,        // Golden brocade / drooping long trails + glitter
    Saturn = 1,        // Tilted 3D ring + contrasting bright inner core
    Chrysanthemum = 2, // Dense 3D sphere with long streak tails + pistil + crackle
    Palm = 3,          // 10 thick curved comet branches with heavy trailing embers
    Heart = 4,         // Parametric 3D heart oriented toward the viewer
    Star = 5,          // Parametric 5-point star oriented toward the viewer
    Finale = 6,        // Choreographed multi-shell Grand Finale barrage
};

// Launch a single firework shell from ground/origin (x, y, z) rising to height `climbHeight`.
// primaryRgb / secondaryRgb are 0xRRGGBB (pass 0 to use curated signature palette).
void Launch(float x, float y, float z,
            Pattern pattern = Pattern::Chrysanthemum,
            uint32_t primaryRgb = 0,
            uint32_t secondaryRgb = 0,
            float climbHeight = 36.0f);

// Launch a choreographed Grand Finale fan barrage centered around (x, y, z),
// oriented perpendicular to (dirX, dirY) so the fan spreads cleanly across the viewer's sky.
void LaunchFinale(float x, float y, float z, float dirX, float dirY);

// Give a ped a handheld lit firework in their right hand with crackling sparks,
// visible 3D tube, and flickering dynamic point light illuminating their face.
// If `romanCandleShots > 0`, launches glowing signature shells upward from the hand.
void AttachHandheld(CPed *ped,
                    float durationSec = 15.0f,
                    int romanCandleShots = 5,
                    Pattern shotPattern = Pattern::Finale,
                    uint32_t sparkRgb = 0xFFD26A);

// Extinguish / remove any handheld firework from a ped (pass nullptr to clear all).
void ClearHandheld(CPed *ped = nullptr);

// Loy Krathong: ped kneels (REALLIFE:lkd_kr_a -> lkd_kr_b) holding a glowing lotus krathong
// (modelId 15216..15220 = vkrathong1..5) and floats it onto the water.
void FloatKrathong(CPed *ped, int modelId = 15216);

// Floating Sky Lantern (Kom Loi): ped plays REALLIFE:lkd_khom holding a glowing sky lantern
// (modelId 15574 = hlk_lantern) with warm face lighting, then releases it into the night sky.
void ReleaseSkyLantern(CPed *ped, int modelId = 15574);

// Spawn an ambient floating sky lantern directly at (x, y, z) rising into the night sky.
void SpawnSkyLanternAt(float x, float y, float z, int modelId = 15574);

// Handle server-synced Real Life Festival Packet 249 (Fireworks, Handheld, Krathong, Lantern).
void OnFestivalPacket(const uint8_t *data, size_t len, uint16_t localPlayerId);

// Per-frame physics & audio update (call from OnGameProcess).
void Update(float dtSeconds);

// 3D RenderWare pass (call from OnRenderWorld).
void Render3D();

// Clear active shells/particles and release RenderWare raster (call from OnGameShutdown).
void Shutdown();

// Clear active shells/particles without destroying GPU resources (e.g., on disconnect).
void ResetAll();

} // namespace FireworkSystem
