#include "SampShapedText.h"

#include "RWMBR/SDK/src/baimage.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/baraster.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace SampShapedText {

namespace {

constexpr int kCacheSize = 512;

struct CacheEntry {
    uint64_t key = 0;
    uint32_t lastUse = 0;
    RwRaster *raster = nullptr;
    int width = 0;
    int height = 0;
    float uMax = 1.0f;
    float vMax = 1.0f;
    bool valid = false;
};

static CacheEntry g_cache[kCacheSize];
static uint32_t g_useClock = 1;

static uint64_t HashKey(const char *text, int fontSizePx, int maxWidthPx, bool bold) {
    // FNV-1a 64-bit
    uint64_t h = 14695981039346656037ULL;
    auto mix = [&](uint8_t b) {
        h ^= b;
        h *= 1099511628211ULL;
    };
    if (text) {
        for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
            mix(*p);
        }
    }
    mix(0xFF);
    mix((uint8_t)(fontSizePx & 0xFF));
    mix((uint8_t)((fontSizePx >> 8) & 0xFF));
    mix((uint8_t)(maxWidthPx & 0xFF));
    mix((uint8_t)((maxWidthPx >> 8) & 0xFF));
    mix(bold ? 1 : 0);
    return h ? h : 1;
}

static int NextPow2(int v) {
    int p = 8;
    while (p < v && p < 2048) p <<= 1;
    return p;
}

static RwRaster *CreateRasterFromRGBA(const uint8_t *rgba, int width, int height,
                                      float &outUMax, float &outVMax) {
    if (!rgba || width <= 0 || height <= 0) return nullptr;
    const int texW = NextPow2(width);
    const int texH = NextPow2(height);
    const int copyW = (width <= texW) ? width : texW;
    const int copyH = (height <= texH) ? height : texH;

    RwImage *img = RwImageCreate(texW, texH, 32);
    if (!img) return nullptr;
    RwImageAllocatePixels(img);
    memset(img->cpPixels, 0, (size_t)img->stride * (size_t)img->height);

    RwUInt8 *dst = img->cpPixels;
    const int srcStride = width * 4;
    const int copyBytes = copyW * 4;
    for (int y = 0; y < copyH; ++y) {
        memcpy(dst, rgba + srcStride * y, (size_t)copyBytes);
        dst += img->stride;
    }

    RwInt32 w = 0, h = 0, d = 0, flags = 0;
    RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &w, &h, &d, &flags);
    if (w != texW || h != texH) {
        RwImageDestroy(img);
        return nullptr;
    }
    RwRaster *raster = RwRasterCreate(w, h, d, flags);
    if (raster) {
        raster = RwRasterSetFromImage(raster, img);
    }
    RwImageDestroy(img);
    outUMax = (float)copyW / (float)texW;
    outVMax = (float)copyH / (float)texH;
    return raster;
}

static CacheEntry *GetOrCreate(const char *utf8Text, float fontSize, float wrapWidth, bool bold) {
    if (!utf8Text || !utf8Text[0]) return nullptr;
    int px = (int)lroundf(fontSize);
    if (px < 10) px = 10;
    if (px > 72) px = 72;
    int maxW = (wrapWidth > 4.0f) ? ((int)lroundf(wrapWidth) & ~3) : 0;

    uint64_t key = HashKey(utf8Text, px, maxW, bold);
    int freeIdx = -1;
    int oldestIdx = 0;
    uint32_t oldestUse = 0xFFFFFFFFu;

    for (int i = 0; i < kCacheSize; ++i) {
        if (g_cache[i].valid && g_cache[i].key == key) {
            g_cache[i].lastUse = ++g_useClock;
            return &g_cache[i];
        }
        if (!g_cache[i].valid && freeIdx < 0) {
            freeIdx = i;
        }
        if (g_cache[i].lastUse < oldestUse) {
            oldestUse = g_cache[i].lastUse;
            oldestIdx = i;
        }
    }

    int outW = 0, outH = 0;
    uint8_t *rgba = SampPlatform_RasterizeText(utf8Text, px, maxW, bold, &outW, &outH);
    if (!rgba || outW <= 0 || outH <= 0) {
        if (rgba) free(rgba);
        return nullptr;
    }

    float uMax = 1.0f, vMax = 1.0f;
    RwRaster *raster = CreateRasterFromRGBA(rgba, outW, outH, uMax, vMax);
    free(rgba);
    if (!raster) return nullptr;

    int slot = (freeIdx >= 0) ? freeIdx : oldestIdx;
    if (g_cache[slot].raster) {
        RwRasterDestroy(g_cache[slot].raster);
    }
    g_cache[slot].key = key;
    g_cache[slot].lastUse = ++g_useClock;
    g_cache[slot].raster = raster;
    g_cache[slot].width = outW;
    g_cache[slot].height = outH;
    g_cache[slot].uMax = uMax;
    g_cache[slot].vMax = vMax;
    g_cache[slot].valid = true;
    return &g_cache[slot];
}

} // namespace

bool HasComplexScript(const char *utf8Text) {
    if (!utf8Text) return false;
    for (const unsigned char *p = (const unsigned char *)utf8Text; *p; ++p) {
        if (*p >= 0x80) return true;
    }
    return false;
}

ImVec2 CalcSize(ImFont *fallbackFont, float fontSize, const char *utf8Text,
                float wrapWidth, bool bold) {
    if (!utf8Text || !utf8Text[0]) return ImVec2(0.0f, 0.0f);
    if (HasComplexScript(utf8Text)) {
        if (CacheEntry *e = GetOrCreate(utf8Text, fontSize, wrapWidth, bold)) {
            return ImVec2((float)e->width, (float)e->height);
        }
    }
    if (fallbackFont) {
        return fallbackFont->CalcTextSizeA(fontSize, FLT_MAX, wrapWidth, utf8Text);
    }
    return ImGui::CalcTextSize(utf8Text);
}

void Draw(ImDrawList *dl, ImFont *fallbackFont, float fontSize, ImVec2 pos, ImU32 col,
          const char *utf8Text, float wrapWidth, bool bold) {
    if (!dl || !utf8Text || !utf8Text[0]) return;
    if (HasComplexScript(utf8Text)) {
        if (CacheEntry *e = GetOrCreate(utf8Text, fontSize, wrapWidth, bold)) {
            ImVec2 p0(floorf(pos.x), floorf(pos.y));
            ImVec2 p1(p0.x + (float)e->width, p0.y + (float)e->height);
            dl->AddImage((ImTextureID)e->raster, p0, p1, ImVec2(0.0f, 0.0f), ImVec2(e->uMax, e->vMax), col);
            return;
        }
    }
    dl->AddText(fallbackFont, fontSize, pos, col, utf8Text, nullptr, wrapWidth);
}

void DrawShadowed(ImDrawList *dl, ImFont *fallbackFont, float fontSize, ImVec2 pos,
                  ImU32 col, ImU32 shadowCol, const char *utf8Text,
                  float wrapWidth, bool bold) {
    if (!dl || !utf8Text || !utf8Text[0]) return;
    if (HasComplexScript(utf8Text)) {
        if (CacheEntry *e = GetOrCreate(utf8Text, fontSize, wrapWidth, bold)) {
            ImVec2 p0(floorf(pos.x), floorf(pos.y));
            ImVec2 p1(p0.x + (float)e->width, p0.y + (float)e->height);
            dl->AddImage((ImTextureID)e->raster, ImVec2(p0.x + 1.0f, p0.y + 1.0f),
                         ImVec2(p1.x + 1.0f, p1.y + 1.0f),
                         ImVec2(0.0f, 0.0f), ImVec2(e->uMax, e->vMax), shadowCol);
            dl->AddImage((ImTextureID)e->raster, p0, p1, ImVec2(0.0f, 0.0f), ImVec2(e->uMax, e->vMax), col);
            return;
        }
    }
    dl->AddText(fallbackFont, fontSize, ImVec2(pos.x + 1.0f, pos.y + 1.0f), shadowCol, utf8Text, nullptr, wrapWidth);
    dl->AddText(fallbackFont, fontSize, pos, col, utf8Text, nullptr, wrapWidth);
}

void Shutdown() {
    for (int i = 0; i < kCacheSize; ++i) {
        if (g_cache[i].raster) {
            RwRasterDestroy(g_cache[i].raster);
            g_cache[i].raster = nullptr;
        }
        g_cache[i].valid = false;
        g_cache[i].key = 0;
        g_cache[i].lastUse = 0;
    }
}

} // namespace SampShapedText
