#pragma once

#include <stdint.h>
#include "imgui.h"

// Platform-provided native OpenType text rasterizer (Windows GDI/Uniscribe, Android StaticLayout, iOS CoreText).
// Returns a malloc()-allocated RGBA8888 buffer (white RGB, anti-aliased alpha) of size (*outW * *outH * 4),
// or nullptr if unavailable (caller falls back to ImGui font rendering).
extern "C" uint8_t *SampPlatform_RasterizeText(const char *utf8Text, int fontSizePx,
                                               int maxWidthPx, bool bold,
                                               int *outW, int *outH);

namespace SampShapedText {

// Draws OpenType-shaped UTF-8 text (full Khmer coengs & split vowels) via cached RenderWare RwRaster.
void Draw(ImDrawList *dl, ImFont *fallbackFont, float fontSize, ImVec2 pos, ImU32 col,
          const char *utf8Text, float wrapWidth = 0.0f, bool bold = false);

// Measures OpenType-shaped UTF-8 text (returns cached raster dimensions).
ImVec2 CalcSize(ImFont *fallbackFont, float fontSize, const char *utf8Text,
                float wrapWidth = 0.0f, bool bold = false);

// Releases all cached RwRaster textures (call on shutdown).
void Shutdown();

} // namespace SampShapedText
