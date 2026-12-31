#pragma once

#include <stdint.h>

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

// Per-frame physics & audio update (call from OnGameProcess).
void Update(float dtSeconds);

// 3D RenderWare pass (call from OnRenderWorld).
void Render3D();

// Clear active shells/particles and release RenderWare raster (call from OnGameShutdown).
void Shutdown();

// Clear active shells/particles without destroying GPU resources (e.g., on disconnect).
void ResetAll();

} // namespace FireworkSystem
