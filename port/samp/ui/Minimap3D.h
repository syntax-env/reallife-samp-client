#pragma once

// Brand-new GTA V / FiveM-style 3D Perspective Minimap (pure RenderWare RwIm2D).
// 100% platform-independent (Windows PC, Android, iOS) — zero raw OpenGL calls.

namespace Minimap3D {

// Render the 3D tilted perspective minimap, blips, player arrow, compass North,
// and integrated Health / Armour / Breath bars in the bottom-left corner.
// Call from the 2D render pass (valid RenderWare camera/frame).
void Render(int screenWidth, int screenHeight);

// Toggle visibility (e.g. F10 hide HUD).
void SetHidden(bool hidden);
bool IsHidden();

} // namespace Minimap3D
