#include "OutfitSystem.h"
#include "RealLifeProtocols.h"
#include "Code/Core/fileMgr.h"
#include "Code/Peds/Ped.h"
#include "Code/RwStuff/handy.h"
#include "RWMBR/SDK/src/baimage.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/baraster.h"
#include "RWMBR/SDK/src/batextur.h"
#include "RWMBR/SDK/src/plcore/babinary.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"
#include "RWMBR/SDK/src/plcore/bastream.h"
#include "RWMBR/SDK/plugin/hanim/rphanim.h"
#include "RWMBR/SDK/include/mbr/rpskin.h"
#include "RWMBR/SDK/world/baclump.h"
#include "RWMBR/SDK/world/bageomet.h"
#include "RWMBR/SDK/world/bamateri.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <list>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#if defined(__ANDROID__)
#include <android/log.h>
#define FLog(...) __android_log_print(ANDROID_LOG_INFO, "GTASAOutfit", __VA_ARGS__)
#else
#define FLog(...) do { printf("[GTASAOutfit] " __VA_ARGS__); printf("\n"); } while (0)
#endif

#ifndef RWRSTATE
#define RWRSTATE(x) ((void*)(uintptr_t)(x))
#endif

namespace {

constexpr size_t kMaxCachedClumps   = 128;
constexpr size_t kMaxCachedTextures = 256;
constexpr uint32_t kRwChunkClump       = 0x00000010u;
constexpr uint32_t kRwChunkMaterialList= 0x00000008u;
constexpr uint32_t kRwChunkMaterial    = 0x00000007u;
constexpr uint32_t kRwChunkTexture     = 0x00000006u;
constexpr uint32_t kRwChunkString      = 0x00000002u;
constexpr uint32_t kRwVersionGTASA     = 0x1803FFFFu;

// Skin tone names matching tex/of_{m,f}skin_{up,lo,ft}_<tone>.tdb
const char* kToneNames[7] = {
    "", "whi", "lat", "ara", "chi", "pak", "bla"
};

// Subtle fallback tint if a generic tone=0 head is paired with a custom body tone
const uint32_t kGenericHeadToneTint[7] = {
    0xFFFFFFFFu, // 0: original
    0xFFF2E8FFu, // 1: whi
    0xECC3A2FFu, // 2: lat
    0xDCA882FFu, // 3: ara
    0xF6D9BEFFu, // 4: chi
    0xC48B62FFu, // 5: pak
    0x8C5D41FFu  // 6: bla
};

struct CatalogItem {
    uint16_t id = 0;
    std::string name;
    uint8_t colours = 1;
    uint16_t bodyId = 0;
    uint16_t legsId = 0;
    bool hidesLegs = false;
    bool hidesFeet = false;
    std::string texOverride;
    std::string modelOverride;
    std::string txdOverride;
    std::string faceName;
    uint8_t tone = 0;
};

struct GenderCatalog {
    std::unordered_map<uint16_t, CatalogItem> top;
    std::unordered_map<uint16_t, CatalogItem> undershirt;
    std::unordered_map<uint16_t, CatalogItem> legs;
    std::unordered_map<uint16_t, CatalogItem> feet;
    std::unordered_map<uint16_t, CatalogItem> glasses;
    std::unordered_map<uint16_t, CatalogItem> mask;
    std::unordered_map<uint16_t, CatalogItem> bag;
    std::unordered_map<uint16_t, CatalogItem> necklace;
    std::unordered_map<uint16_t, CatalogItem> body;
    std::unordered_map<uint16_t, CatalogItem> bodylegs;
    std::unordered_map<uint16_t, CatalogItem> hair;
    std::unordered_map<uint16_t, CatalogItem> head;
};

struct CachedClump {
    RpClump* clump = nullptr;
    RpAtomic* atomic = nullptr;
    RwFrame* origFrame = nullptr;
    bool isSkinned = false;
    std::vector<std::string> matTexNames;
    bool failed = false;
};

struct CachedTexture {
    RwTexture* tex = nullptr;
    bool failed = false;
};

bool g_catalogAttempted = false;
bool g_catalogLoaded = false;
std::string g_outfitRoot; // ends with '/'
GenderCatalog g_maleCat;
GenderCatalog g_femaleCat;

// LRU caches (front = most recently used)
std::list<std::string> g_clumpLru;
std::unordered_map<std::string, std::pair<CachedClump, std::list<std::string>::iterator>> g_clumpCache;

std::list<std::string> g_texLru;
std::unordered_map<std::string, std::pair<CachedTexture, std::list<std::string>::iterator>> g_texCache;

// ---------------------------------------------------------------------------
// String & Path Helpers
// ---------------------------------------------------------------------------
std::string ToLower(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = (char)std::tolower((unsigned char)c);
    return out;
}

std::string Trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace((unsigned char)s[a])) ++a;
    size_t b = s.size();
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

bool FileExists(const std::string& path) {
    CFileMgr::SetDir("");
    u_native fd = CFileMgr::OpenFile(path.c_str(), "rb");
    if (fd == 0) return false;
    CFileMgr::CloseFile(fd);
    return true;
}

bool ReadWholeFile(const std::string& path, std::vector<uint8_t>& out) {
    CFileMgr::SetDir("");
    u_native fd = CFileMgr::OpenFile(path.c_str(), "rb");
    if (fd == 0) return false;
    int32 sz = CFileMgr::GetTotalSize(fd);
    if (sz <= 0 || sz > 32 * 1024 * 1024) {
        CFileMgr::CloseFile(fd);
        return false;
    }
    out.resize((size_t)sz);
    int32 got = CFileMgr::ReadBytes(fd, reinterpret_cast<char*>(out.data()), sz);
    CFileMgr::CloseFile(fd);
    return got == sz;
}

std::string FormatZeroPad2OrRaw(const char* prefix, uint16_t id, const char* suffix) {
    char buf[96]{};
    if (id < 100) snprintf(buf, sizeof(buf), "%s%02u%s", prefix, (unsigned)id, suffix);
    else          snprintf(buf, sizeof(buf), "%s%u%s", prefix, (unsigned)id, suffix);
    return std::string(buf);
}

// Converts "of_hair_boy_105" -> "of_hb105", "of_hair_girl_33" -> "of_hg033"
std::string ResolveHairTxdToTdbName(const std::string& txd) {
    std::string low = ToLower(txd);
    if (low.rfind("of_hair_boy_", 0) == 0) {
        int n = std::atoi(low.c_str() + 12);
        char buf[32]{};
        snprintf(buf, sizeof(buf), "of_hb%03d", n);
        return std::string(buf);
    }
    if (low.rfind("of_hair_girl_", 0) == 0) {
        int n = std::atoi(low.c_str() + 13);
        char buf[32]{};
        snprintf(buf, sizeof(buf), "of_hg%03d", n);
        return std::string(buf);
    }
    return low;
}

// ---------------------------------------------------------------------------
// Catalog Parser (reallife/outfit/outfit_catalog.txt)
// ---------------------------------------------------------------------------
std::unordered_map<uint16_t, CatalogItem>* SelectSectionMap(const std::string& section) {
    std::string low = ToLower(Trim(section));
    size_t sp = low.find(' ');
    if (sp == std::string::npos) return nullptr;
    std::string gender = low.substr(0, sp);
    std::string slot   = Trim(low.substr(sp + 1));

    GenderCatalog* gc = nullptr;
    if (gender == "male") gc = &g_maleCat;
    else if (gender == "female") gc = &g_femaleCat;
    else return nullptr;

    if (slot == "top")        return &gc->top;
    if (slot == "undershirt") return &gc->undershirt;
    if (slot == "legs")       return &gc->legs;
    if (slot == "feet")       return &gc->feet;
    if (slot == "glasses")    return &gc->glasses;
    if (slot == "mask")       return &gc->mask;
    if (slot == "bag")        return &gc->bag;
    if (slot == "necklace")   return &gc->necklace;
    if (slot == "body")       return &gc->body;
    if (slot == "bodylegs")   return &gc->bodylegs;
    if (slot == "hair")       return &gc->hair;
    if (slot == "head")       return &gc->head;
    return nullptr;
}

bool ParseCatalogFile(const std::string& catPath) {
    std::vector<uint8_t> rawBytes;
    if (!ReadWholeFile(catPath, rawBytes)) return false;
    std::string rawText(reinterpret_cast<const char*>(rawBytes.data()), rawBytes.size());
    std::istringstream catStream(rawText);

    std::unordered_map<uint16_t, CatalogItem>* curMap = nullptr;
    bool curIsHairOrHead = false;
    std::string lineStr;
    char lineBuf[1024]{};
    size_t totalItems = 0;

    while (std::getline(catStream, lineStr)) {
        std::snprintf(lineBuf, sizeof(lineBuf), "%s", lineStr.c_str());
        // Strip UTF-8 BOM if present on first line
        char* p = lineBuf;
        if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) {
            p += 3;
        }
        // Strip comments
        if (char* hash = strchr(p, '#')) *hash = '\0';
        std::string line = Trim(p);
        if (line.empty()) continue;

        if (line.front() == '[' && line.back() == ']') {
            std::string sec = Trim(line.substr(1, line.size() - 2));
            if (ToLower(sec) == "user") {
                curMap = nullptr;
                curIsHairOrHead = false;
                continue;
            }
            curMap = SelectSectionMap(sec);
            std::string lowSec = ToLower(sec);
            curIsHairOrHead = (lowSec.find("hair") != std::string::npos ||
                               lowSec.find("head") != std::string::npos);
            continue;
        }

        if (!curMap) continue;

        // Split whitespace tokens
        std::vector<std::string> toks;
        size_t i = 0;
        while (i < line.size()) {
            while (i < line.size() && std::isspace((unsigned char)line[i])) ++i;
            size_t start = i;
            while (i < line.size() && !std::isspace((unsigned char)line[i])) ++i;
            if (i > start) toks.push_back(line.substr(start, i - start));
        }
        if (toks.empty()) continue;

        long idVal = std::strtol(toks[0].c_str(), nullptr, 10);
        if (idVal <= 0 || idVal > 65534) continue;

        CatalogItem item{};
        item.id = (uint16_t)idVal;
        size_t kvStart = 1;
        if (toks.size() >= 2 && toks[1].find('=') == std::string::npos) {
            item.name = toks[1];
            kvStart = 2;
        }

        for (size_t k = kvStart; k < toks.size(); ++k) {
            size_t eq = toks[k].find('=');
            if (eq == std::string::npos) continue;
            std::string key = ToLower(toks[k].substr(0, eq));
            std::string val = toks[k].substr(eq + 1);
            if (key == "colours" || key == "colors") {
                int c = std::atoi(val.c_str());
                item.colours = (uint8_t)std::max(1, std::min(26, c));
            } else if (key == "body") {
                item.bodyId = (uint16_t)std::max(0, std::atoi(val.c_str()));
            } else if (key == "legs") {
                item.legsId = (uint16_t)std::max(0, std::atoi(val.c_str()));
            } else if (key == "hides") {
                std::string lowVal = ToLower(val);
                if (lowVal.find("legs") != std::string::npos) item.hidesLegs = true;
                if (lowVal.find("feet") != std::string::npos) item.hidesFeet = true;
            } else if (key == "tex") {
                item.texOverride = val;
            } else if (key == "model") {
                item.modelOverride = val;
            } else if (key == "txd") {
                item.txdOverride = val;
            } else if (key == "face") {
                item.faceName = val;
            } else if (key == "tone") {
                int t = std::atoi(val.c_str());
                item.tone = (uint8_t)((t >= 0 && t <= 6) ? t : 0);
            }
        }

        if (!curIsHairOrHead && item.name.empty()) continue;
        (*curMap)[item.id] = std::move(item);
        ++totalItems;
    }

    FLog("OutfitSystem: loaded outfit_catalog.txt (%zu entries, M top=%zu legs=%zu hair=%zu, F top=%zu legs=%zu hair=%zu)",
         totalItems,
         g_maleCat.top.size(), g_maleCat.legs.size(), g_maleCat.hair.size(),
         g_femaleCat.top.size(), g_femaleCat.legs.size(), g_femaleCat.hair.size());
    return totalItems > 0;
}

// ---------------------------------------------------------------------------
// DXT1 / DXT5 Software Decoder -> RGBA8888 (100% GPU-independent on mobile!)
// ---------------------------------------------------------------------------
inline void UnpackRGB565(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) {
    uint8_t r5 = (uint8_t)((c >> 11) & 0x1Fu);
    uint8_t g6 = (uint8_t)((c >> 5)  & 0x3Fu);
    uint8_t b5 = (uint8_t)(c & 0x1Fu);
    r = (uint8_t)((r5 << 3) | (r5 >> 2));
    g = (uint8_t)((g6 << 2) | (g6 >> 4));
    b = (uint8_t)((b5 << 3) | (b5 >> 2));
}

void DecodeDXT1Block(const uint8_t* src, uint8_t* dstRgba, int dstStride, int maxW, int maxH, bool hasAlpha) {
    uint16_t c0 = (uint16_t)(src[0] | (src[1] << 8));
    uint16_t c1 = (uint16_t)(src[2] | (src[3] << 8));
    uint32_t bits = (uint32_t)src[4] | ((uint32_t)src[5] << 8) | ((uint32_t)src[6] << 16) | ((uint32_t)src[7] << 24);

    uint8_t pal[4][4]{};
    UnpackRGB565(c0, pal[0][0], pal[0][1], pal[0][2]); pal[0][3] = 255;
    UnpackRGB565(c1, pal[1][0], pal[1][1], pal[1][2]); pal[1][3] = 255;

    if (c0 > c1 || !hasAlpha) {
        pal[2][0] = (uint8_t)((2 * pal[0][0] + pal[1][0]) / 3);
        pal[2][1] = (uint8_t)((2 * pal[0][1] + pal[1][1]) / 3);
        pal[2][2] = (uint8_t)((2 * pal[0][2] + pal[1][2]) / 3);
        pal[2][3] = 255;
        pal[3][0] = (uint8_t)((pal[0][0] + 2 * pal[1][0]) / 3);
        pal[3][1] = (uint8_t)((pal[0][1] + 2 * pal[1][1]) / 3);
        pal[3][2] = (uint8_t)((pal[0][2] + 2 * pal[1][2]) / 3);
        pal[3][3] = 255;
    } else {
        pal[2][0] = (uint8_t)((pal[0][0] + pal[1][0]) / 2);
        pal[2][1] = (uint8_t)((pal[0][1] + pal[1][1]) / 2);
        pal[2][2] = (uint8_t)((pal[0][2] + pal[1][2]) / 2);
        pal[2][3] = 255;
        pal[3][0] = 0; pal[3][1] = 0; pal[3][2] = 0; pal[3][3] = 0;
    }

    for (int py = 0; py < 4 && py < maxH; ++py) {
        uint8_t* row = dstRgba + py * dstStride;
        for (int px = 0; px < 4 && px < maxW; ++px) {
            uint32_t code = (bits >> (2 * (py * 4 + px))) & 3u;
            row[px * 4 + 0] = pal[code][0];
            row[px * 4 + 1] = pal[code][1];
            row[px * 4 + 2] = pal[code][2];
            row[px * 4 + 3] = pal[code][3];
        }
    }
}

void DecodeDXT5Block(const uint8_t* src, uint8_t* dstRgba, int dstStride, int maxW, int maxH) {
    uint8_t a0 = src[0];
    uint8_t a1 = src[1];
    uint8_t apal[8]{};
    apal[0] = a0;
    apal[1] = a1;
    if (a0 > a1) {
        for (int i = 1; i <= 6; ++i) apal[i + 1] = (uint8_t)(((7 - i) * a0 + i * a1) / 7);
    } else {
        for (int i = 1; i <= 4; ++i) apal[i + 1] = (uint8_t)(((5 - i) * a0 + i * a1) / 5);
        apal[6] = 0;
        apal[7] = 255;
    }

    uint64_t abits = 0;
    for (int i = 0; i < 6; ++i) abits |= ((uint64_t)src[2 + i]) << (8 * i);

    // Color block at src + 8 (always 4-color opaque mode in DXT5)
    DecodeDXT1Block(src + 8, dstRgba, dstStride, maxW, maxH, false);

    for (int py = 0; py < 4 && py < maxH; ++py) {
        uint8_t* row = dstRgba + py * dstStride;
        for (int px = 0; px < 4 && px < maxW; ++px) {
            uint32_t acode = (uint32_t)((abits >> (3 * (py * 4 + px))) & 7u);
            row[px * 4 + 3] = apal[acode];
        }
    }
}

RwTexture* CreateRwTextureFromRGBA(const uint8_t* rgba, int width, int height, const char* texName) {
    if (!rgba || width <= 0 || height <= 0 || !RwImageCreate || !RwImageAllocatePixels ||
        !RwImageFindRasterFormat || !RwRasterCreate || !RwRasterSetFromImage || !RwImageDestroy) {
        return nullptr;
    }

    // RenderWare's _rwOpenGLImageFindRasterFormat rounds non-power-of-two dimensions DOWN to POT,
    // and OpenGLRasterNormalSetImage writes image->width * image->height bytes into raster->cpPixels
    // without clamping. Ensure width & height are power-of-two <= 512 BEFORE creating the RwImage/RwRaster
    // so image and raster dimensions always match 1:1 (zero heap buffer overflow).
    auto toPotDown = [](int v) -> int {
        int p = 1;
        while ((p << 1) <= v && (p << 1) <= 512) p <<= 1;
        return p;
    };
    int potW = toPotDown(width);
    int potH = toPotDown(height);

    std::vector<uint8_t> resized;
    const uint8_t* uploadSrc = rgba;
    if (potW != width || potH != height) {
        resized.resize((size_t)potW * (size_t)potH * 4u);
        for (int y = 0; y < potH; ++y) {
            int sy = (y * height) / potH;
            if (sy >= height) sy = height - 1;
            const uint8_t* srcRow = rgba + (size_t)sy * (size_t)width * 4u;
            uint8_t* dstRow = resized.data() + (size_t)y * (size_t)potW * 4u;
            for (int x = 0; x < potW; ++x) {
                int sx = (x * width) / potW;
                if (sx >= width) sx = width - 1;
                memcpy(dstRow + (size_t)x * 4u, srcRow + (size_t)sx * 4u, 4);
            }
        }
        uploadSrc = resized.data();
        width = potW;
        height = potH;
    }

    RwImage* img = RwImageCreate(width, height, 32);
    if (!img) return nullptr;
    if (!RwImageAllocatePixels(img)) {
        RwImageDestroy(img);
        return nullptr;
    }

    const int rowBytes = width * 4;
    for (int y = 0; y < height; ++y) {
        memcpy(img->cpPixels + y * img->stride, uploadSrc + y * rowBytes, (size_t)rowBytes);
    }

    RwInt32 rwW = width, rwH = height, rwD = 32, rwFlags = 0;
    RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &rwW, &rwH, &rwD, &rwFlags);
    if (rwW != width || rwH != height) {
        RwImageDestroy(img);
        return nullptr;
    }
    RwRaster* raster = RwRasterCreate(rwW, rwH, rwD, rwFlags);
    if (!raster) {
        RwImageDestroy(img);
        return nullptr;
    }
    RwRasterSetFromImage(raster, img);
    RwImageDestroy(img);

    RwTexture* tex = RwTextureCreate(raster);
    if (!tex) {
        RwRasterDestroy(raster);
        return nullptr;
    }
    if (texName && texName[0]) {
        RwTextureSetName(tex, texName);
    }
    // Linear filtering + UV wrap (0x00001102 = v=1, u=1, filter=2)
    tex->filterAddressing = 0x00001102u;
    return tex;
}

// Decode a .tdb texture to RGBA8888 (follows TDBALIAS up to 4 hops, decodes DXT1/DXT5)
bool DecodeTdbToRGBA(const std::string& texName, std::vector<uint8_t>& outRgba, int& outW, int& outH) {
    std::string curName = texName;
    std::vector<uint8_t> data;

    for (int hop = 0; hop < 4; ++hop) {
        std::string path = g_outfitRoot + "tex/" + curName + ".tdb";
        if (!ReadWholeFile(path, data)) {
            // Try lowercase variant
            std::string lowPath = g_outfitRoot + "tex/" + ToLower(curName) + ".tdb";
            if (lowPath == path || !ReadWholeFile(lowPath, data)) return false;
        }
        if (data.size() >= 9 && memcmp(data.data(), "TDBALIAS", 8) == 0) {
            std::string txt((const char*)data.data(), data.size());
            size_t nl = txt.find('\n');
            if (nl == std::string::npos) return false;
            curName = Trim(txt.substr(nl + 1));
            if (curName.empty()) return false;
            continue;
        }
        break;
    }

    if (data.size() < 24) return false;

    uint16_t glFmt = (uint16_t)(data[2] | (data[3] << 8));
    uint16_t width = (uint16_t)(data[4] | (data[5] << 8));
    uint16_t hRaw  = (uint16_t)(data[6] | (data[7] << 8));
    uint16_t height = (uint16_t)(hRaw & 0x7FFFu);

    if (width == 0 || height == 0 || width > 2048 || height > 2048) return false;

    const bool isDxt5 = (glFmt == 0x83F3u);
    const bool isDxt1 = (glFmt == 0x83F0u || glFmt == 0x83F1u);
    if (!isDxt1 && !isDxt5) return false;

    const size_t bx = (width + 3u) / 4u;
    const size_t by = (height + 3u) / 4u;
    const size_t blockSize = isDxt5 ? 16u : 8u;
    const size_t needBytes = 16u + bx * by * blockSize;
    if (data.size() < needBytes) return false;

    // Cap decoded upload resolution to 512x512 on mobile for fast upload & low VRAM
    std::vector<uint8_t> rgba((size_t)width * (size_t)height * 4u);
    const uint8_t* src = data.data() + 16u;
    const int stride = (int)width * 4;

    for (size_t y = 0; y < by; ++y) {
        for (size_t x = 0; x < bx; ++x) {
            int maxW = std::min(4, (int)width  - (int)(x * 4));
            int maxH = std::min(4, (int)height - (int)(y * 4));
            uint8_t* dst = rgba.data() + (y * 4) * (size_t)stride + (x * 4) * 4u;
            if (isDxt5) {
                DecodeDXT5Block(src, dst, stride, maxW, maxH);
            } else {
                DecodeDXT1Block(src, dst, stride, maxW, maxH, (glFmt == 0x83F1u));
            }
            src += blockSize;
        }
    }

    int w = width;
    int h = height;
    if (w > 512 || h > 512) {
        // Fast 2x box downsample to keep VRAM light on mobile
        int nw = std::max(1, w / 2);
        int nh = std::max(1, h / 2);
        std::vector<uint8_t> down((size_t)nw * (size_t)nh * 4u);
        for (int y = 0; y < nh; ++y) {
            for (int x = 0; x < nw; ++x) {
                int sx = std::min(x * 2, w - 1);
                int sy = std::min(y * 2, h - 1);
                int sx1 = std::min(sx + 1, w - 1);
                int sy1 = std::min(sy + 1, h - 1);
                const uint8_t* p00 = &rgba[(sy  * w + sx ) * 4];
                const uint8_t* p10 = &rgba[(sy  * w + sx1) * 4];
                const uint8_t* p01 = &rgba[(sy1 * w + sx ) * 4];
                const uint8_t* p11 = &rgba[(sy1 * w + sx1) * 4];
                uint8_t* d = &down[(y * nw + x) * 4];
                for (int c = 0; c < 4; ++c) {
                    d[c] = (uint8_t)((p00[c] + p10[c] + p01[c] + p11[c]) >> 2);
                }
            }
        }
        rgba.swap(down);
        w = nw;
        h = nh;
    }

    outRgba.swap(rgba);
    outW = w;
    outH = h;
    return true;
}

RwTexture* LoadTdbTextureUncached(const std::string& texName) {
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    if (!DecodeTdbToRGBA(texName, rgba, w, h)) return nullptr;
    return CreateRwTextureFromRGBA(rgba.data(), w, h, texName.c_str());
}

// ---------------------------------------------------------------------------
// Tattoo Compositor (reallife/outfit/tattoo/{tattoos.txt, tatmap_*.bin, *.ott})
// ---------------------------------------------------------------------------
struct TattooDef {
    uint16_t id = 0;
    char     gender = 'B';
    uint8_t  zone = 0; // 0=torso, 2=head, 4=larm, 6=rarm, 8=lleg, 10=rleg
    float    u = 0.5f;
    float    v = 0.5f;
    float    scaleU = 0.2f;
    float    scaleV = 0.2f;
    float    rotation = 0.0f;
    std::string file;
};

#pragma pack(push, 1)
struct TatMapTri {
    uint8_t  texType; // 0=up, 1=lo, 2=ft, 3=head
    uint8_t  side;
    uint8_t  zone;
    uint8_t  pad;
    uint16_t du0, dv0, du1, dv1, du2, dv2;
    int16_t  su0, sv0, su1, sv1, su2, sv2;
};
#pragma pack(pop)
static_assert(sizeof(TatMapTri) == 28, "TatMapTri must be 28 bytes");

struct TattooSpec {
    uint8_t               texType = 0; // 0=up, 1=lo, 2=ft, 3=head
    bool                  isFemale = false;
    const uint16_t*       tattooIds = nullptr;
    const FaceMakeupLayer* makeupLayers = nullptr; // OutfitProtocol::MAKEUP_COUNT entries (head only)
};

// Composite an OFM1 face makeup overlay (blush, eyeshadow, eyebrows, eyecolor, lipstick, beard)
// onto the decoded head RGBA buffer. OFM1 coordinates are in 1024x1024 head UV space.
void CompositeOfmMakeupOnFace(std::vector<uint8_t>& dstRgba, int dstW, int dstH,
                              uint8_t layerIdx, const FaceMakeupLayer& layer) {
    if (layer.itemId == 0 || layer.opacity == 0 || layerIdx >= OutfitProtocol::MAKEUP_COUNT) return;
    static const char* kPfx[OutfitProtocol::MAKEUP_COUNT] = {
        "of_lay_blush_", "of_lay_eyeshadow_", "of_lay_eyebrows_",
        "of_lay_eyecolor_", "of_lay_lipstick_", "of_lay_beard_"
    };
    char fname[64]{};
    snprintf(fname, sizeof(fname), "face/%s%02u.ofm", kPfx[layerIdx], (unsigned)layer.itemId);
    std::vector<uint8_t> raw;
    if (!ReadWholeFile(g_outfitRoot + fname, raw)) return;
    if (raw.size() < 16 || memcmp(raw.data(), "OFM1", 4) != 0) return;

    uint16_t cropX = 0, cropY = 0, cropW = 0, cropH = 0;
    uint32_t fmt = 0;
    memcpy(&cropX, raw.data() + 4, 2);
    memcpy(&cropY, raw.data() + 6, 2);
    memcpy(&cropW, raw.data() + 8, 2);
    memcpy(&cropH, raw.data() + 10, 2);
    memcpy(&fmt,   raw.data() + 12, 4);
    if (cropW == 0 || cropH == 0 || cropW > 2048 || cropH > 2048) return;

    const size_t bpp = (fmt == 0) ? 3u : (fmt == 1) ? 2u : (fmt == 2) ? 4u : 0u;
    if (bpp == 0 || 16u + (size_t)cropW * (size_t)cropH * bpp > raw.size()) return;

    const uint8_t* src = raw.data() + 16u;
    const bool hasColor = (layer.colorRGBA != 0u);
    const uint32_t tr = hasColor ? ((layer.colorRGBA >> 24) & 0xFFu) : 255u;
    const uint32_t tg = hasColor ? ((layer.colorRGBA >> 16) & 0xFFu) : 255u;
    const uint32_t tb = hasColor ? ((layer.colorRGBA >> 8)  & 0xFFu) : 255u;
    const bool tintRgba = hasColor && (layer.colorRGBA != 0xFFFFFFFFu);
    const uint32_t op = layer.opacity;

    const float scaleX = (float)dstW / 1024.0f;
    const float scaleY = (float)dstH / 1024.0f;
    const int x0 = std::max(0, (int)std::floor(cropX * scaleX));
    const int y0 = std::max(0, (int)std::floor(cropY * scaleY));
    const int x1 = std::min(dstW, (int)std::ceil((cropX + cropW) * scaleX));
    const int y1 = std::min(dstH, (int)std::ceil((cropY + cropH) * scaleY));
    const float invScaleX = 1024.0f / (float)dstW;
    const float invScaleY = 1024.0f / (float)dstH;

    for (int py = y0; py < y1; ++py) {
        const int sy = (int)(((float)py + 0.5f) * invScaleY) - (int)cropY;
        if (sy < 0 || sy >= (int)cropH) continue;
        for (int px = x0; px < x1; ++px) {
            const int sx = (int)(((float)px + 0.5f) * invScaleX) - (int)cropX;
            if (sx < 0 || sx >= (int)cropW) continue;
            const uint8_t* sp = src + ((size_t)sy * cropW + (size_t)sx) * bpp;
            uint32_t sr = 0, sg = 0, sb = 0, sa = 0;
            if (fmt == 1) {
                // OFM1 fmt=1 is AL (byte 0 = alpha, byte 1 = luminance)
                sa = (sp[0] * op) / 255u;
                const uint32_t lum = sp[1];
                sr = (lum * tr) / 255u;
                sg = (lum * tg) / 255u;
                sb = (lum * tb) / 255u;
            } else if (fmt == 2) {
                sa = (sp[3] * op) / 255u;
                sr = tintRgba ? (sp[0] * tr) / 255u : sp[0];
                sg = tintRgba ? (sp[1] * tg) / 255u : sp[1];
                sb = tintRgba ? (sp[2] * tb) / 255u : sp[2];
            } else {
                sr = sp[0]; sg = sp[1]; sb = sp[2]; sa = op;
            }
            if (sa < 2u) continue;
            uint8_t* dp = &dstRgba[((size_t)py * (size_t)dstW + (size_t)px) * 4u];
            const uint32_t invA = 255u - sa;
            dp[0] = (uint8_t)((sr * sa + dp[0] * invA) / 255u);
            dp[1] = (uint8_t)((sg * sa + dp[1] * invA) / 255u);
            dp[2] = (uint8_t)((sb * sa + dp[2] * invA) / 255u);
        }
    }
}

std::unordered_map<uint16_t, TattooDef> g_tattooDefs;
bool g_tattooDefsLoaded = false;
std::vector<TatMapTri> g_tatMapM;
std::vector<TatMapTri> g_tatMapF;
bool g_tatMapMLoaded = false;
bool g_tatMapFLoaded = false;

void EnsureTattooDefsLoaded() {
    if (g_tattooDefsLoaded) return;
    g_tattooDefsLoaded = true;
    std::vector<uint8_t> raw;
    if (!ReadWholeFile(g_outfitRoot + "tattoo/tattoos.txt", raw)) return;
    std::string text((const char*)raw.data(), raw.size());
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> cols;
        size_t start = 0;
        while (start <= line.size()) {
            size_t tab = line.find('\t', start);
            if (tab == std::string::npos) {
                cols.push_back(Trim(line.substr(start)));
                break;
            }
            cols.push_back(Trim(line.substr(start, tab - start)));
            start = tab + 1;
        }
        if (cols.size() < 9) continue;
        TattooDef td;
        td.id       = (uint16_t)std::strtoul(cols[0].c_str(), nullptr, 10);
        td.gender   = cols[1].empty() ? 'B' : (char)std::toupper((unsigned char)cols[1][0]);
        td.zone     = (uint8_t)std::strtoul(cols[2].c_str(), nullptr, 10);
        td.u        = std::strtof(cols[3].c_str(), nullptr);
        td.v        = std::strtof(cols[4].c_str(), nullptr);
        td.scaleU   = std::strtof(cols[5].c_str(), nullptr);
        td.scaleV   = std::strtof(cols[6].c_str(), nullptr);
        td.rotation = std::strtof(cols[7].c_str(), nullptr);
        td.file     = cols[8];
        if (td.id > 0 && !td.file.empty() && std::fabs(td.scaleU) > 1e-4f && std::fabs(td.scaleV) > 1e-4f) {
            if (td.file.size() < 4 || ToLower(td.file.substr(td.file.size() - 4)) != ".ott") {
                td.file += ".ott";
            }
            g_tattooDefs[td.id] = std::move(td);
        }
    }
    FLog("[OutfitSystem] Loaded %zu tattoo definitions", g_tattooDefs.size());
}

const std::vector<TatMapTri>& GetTatMap(bool isFemale) {
    bool& loaded = isFemale ? g_tatMapFLoaded : g_tatMapMLoaded;
    auto& tris   = isFemale ? g_tatMapF : g_tatMapM;
    if (!loaded) {
        loaded = true;
        std::vector<uint8_t> raw;
        std::string path = g_outfitRoot + (isFemale ? "tattoo/tatmap_f.bin" : "tattoo/tatmap_m.bin");
        if (ReadWholeFile(path, raw) && raw.size() >= 12 && memcmp(raw.data(), "TMAP", 4) == 0) {
            uint32_t ver = 0, count = 0;
            memcpy(&ver, raw.data() + 4, 4);
            memcpy(&count, raw.data() + 8, 4);
            if (ver == 1 && count > 0 && 12u + (size_t)count * sizeof(TatMapTri) <= raw.size()) {
                tris.resize(count);
                memcpy(tris.data(), raw.data() + 12, (size_t)count * sizeof(TatMapTri));
            }
        }
    }
    return tris;
}

bool DecodeOttRgba(const std::string& fileName, std::vector<uint8_t>& outRgba,
                   uint16_t& fullW, uint16_t& fullH,
                   uint16_t& cropX, uint16_t& cropY,
                   uint16_t& cropW, uint16_t& cropH) {
    std::vector<uint8_t> raw;
    if (!ReadWholeFile(g_outfitRoot + "tattoo/" + fileName, raw)) return false;
    if (raw.size() < 18 || memcmp(raw.data(), "OTT1", 4) != 0) return false;
    uint16_t ver = 0;
    memcpy(&ver,   raw.data() + 4,  2);
    memcpy(&fullW, raw.data() + 6,  2);
    memcpy(&fullH, raw.data() + 8,  2);
    memcpy(&cropX, raw.data() + 10, 2);
    memcpy(&cropY, raw.data() + 12, 2);
    memcpy(&cropW, raw.data() + 14, 2);
    memcpy(&cropH, raw.data() + 16, 2);
    if (ver != 1 || fullW == 0 || fullH == 0 || cropW == 0 || cropH == 0) return false;
    size_t bx = (cropW + 3u) / 4u;
    size_t by = (cropH + 3u) / 4u;
    if (18u + bx * by * 16u > raw.size()) return false;

    outRgba.assign((size_t)cropW * (size_t)cropH * 4u, 0);
    const uint8_t* src = raw.data() + 18u;
    const int stride = (int)cropW * 4;
    for (size_t y = 0; y < by; ++y) {
        for (size_t x = 0; x < bx; ++x) {
            int maxW = std::min(4, (int)cropW - (int)(x * 4));
            int maxH = std::min(4, (int)cropH - (int)(y * 4));
            uint8_t* dst = outRgba.data() + (y * 4) * (size_t)stride + (x * 4) * 4u;
            DecodeDXT5Block(src, dst, stride, maxW, maxH);
            src += 16;
        }
    }
    return true;
}

bool TattooAffectsTexType(uint8_t texType, uint8_t zone) {
    if (texType == 0) return (zone == 0 || zone == 4 || zone == 6); // up: torso, arms
    if (texType == 1) return (zone == 0 || zone == 8 || zone == 10); // lo: torso, legs
    if (texType == 2) return (zone == 8 || zone == 10); // ft: legs
    if (texType == 3) return (zone == 2); // head
    return false;
}

void CompositeTattooOnSkin(std::vector<uint8_t>& dstRgba, int dstW, int dstH,
                           uint8_t texType, bool isFemale, const TattooDef& td) {
    const auto& tris = GetTatMap(isFemale);
    if (tris.empty()) return;

    std::vector<uint8_t> ottRgba;
    uint16_t fullW = 0, fullH = 0, cropX = 0, cropY = 0, cropW = 0, cropH = 0;
    if (!DecodeOttRgba(td.file, ottRgba, fullW, fullH, cropX, cropY, cropW, cropH)) return;

    const float rad = td.rotation * (3.14159265f / 180.0f);
    const float cosR = std::cos(rad);
    const float sinR = std::sin(rad);
    const float invScaleU = 1.0f / td.scaleU;
    const float invScaleV = 1.0f / td.scaleV;
    const float minCropU = (float)cropX / (float)fullW;
    const float maxCropU = (float)(cropX + cropW) / (float)fullW;
    const float minCropV = (float)cropY / (float)fullH;
    const float maxCropV = (float)(cropY + cropH) / (float)fullH;
    const float fW1 = (float)(dstW - 1);
    const float fH1 = (float)(dstH - 1);

    for (const auto& t : tris) {
        if (t.texType != texType || t.zone != td.zone) continue;

        const float x0 = (t.du0 / 65535.0f) * fW1, y0 = (t.dv0 / 65535.0f) * fH1;
        const float x1 = (t.du1 / 65535.0f) * fW1, y1 = (t.dv1 / 65535.0f) * fH1;
        const float x2 = (t.du2 / 65535.0f) * fW1, y2 = (t.dv2 / 65535.0f) * fH1;

        const float denom = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2);
        if (std::fabs(denom) < 1e-4f) continue;
        const float invDenom = 1.0f / denom;

        const float su0 = t.su0 / 16384.0f, sv0 = t.sv0 / 16384.0f;
        const float su1 = t.su1 / 16384.0f, sv1 = t.sv1 / 16384.0f;
        const float su2 = t.su2 / 16384.0f, sv2 = t.sv2 / 16384.0f;

        int minX = std::max(0, (int)std::floor(std::min({ x0, x1, x2 })));
        int maxX = std::min(dstW - 1, (int)std::ceil(std::max({ x0, x1, x2 })));
        int minY = std::max(0, (int)std::floor(std::min({ y0, y1, y2 })));
        int maxY = std::min(dstH - 1, (int)std::ceil(std::max({ y0, y1, y2 })));

        for (int py = minY; py <= maxY; ++py) {
            const float fy = (float)py + 0.5f;
            for (int px = minX; px <= maxX; ++px) {
                const float fx = (float)px + 0.5f;
                const float w0 = ((y1 - y2) * (fx - x2) + (x2 - x1) * (fy - y2)) * invDenom;
                const float w1 = ((y2 - y0) * (fx - x2) + (x0 - x2) * (fy - y2)) * invDenom;
                const float w2 = 1.0f - w0 - w1;
                if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;

                const float su = w0 * su0 + w1 * su1 + w2 * su2;
                const float sv = w0 * sv0 + w1 * sv1 + w2 * sv2;

                float dx = su - td.u;
                while (dx > 0.5f) dx -= 1.0f;
                while (dx < -0.5f) dx += 1.0f;
                const float dy = sv - td.v;

                const float rx = dx * cosR + dy * sinR;
                const float ry = -dx * sinR + dy * cosR;
                const float tu = 0.5f + rx * invScaleU;
                const float tv = 0.5f - ry * invScaleV;

                if (tu < minCropU || tu >= maxCropU || tv < minCropV || tv >= maxCropV) continue;

                const float ftx = tu * (float)fullW - (float)cropX;
                const float fty = tv * (float)fullH - (float)cropY;
                const int tx = std::max(0, std::min((int)cropW - 1, (int)ftx));
                const int ty = std::max(0, std::min((int)cropH - 1, (int)fty));

                const uint8_t* sp = &ottRgba[((size_t)ty * cropW + (size_t)tx) * 4u];
                const uint32_t a = sp[3];
                if (a < 4u) continue;

                uint8_t* dp = &dstRgba[((size_t)py * (size_t)dstW + (size_t)px) * 4u];
                const uint32_t invA = 255u - a;
                dp[0] = (uint8_t)((sp[0] * a + dp[0] * invA) / 255u);
                dp[1] = (uint8_t)((sp[1] * a + dp[1] * invA) / 255u);
                dp[2] = (uint8_t)((sp[2] * a + dp[2] * invA) / 255u);
            }
        }
    }
}

RwTexture* GetCachedTdbTexture(const std::string& texName) {
    if (texName.empty()) return nullptr;
    std::string key = ToLower(texName);
    auto it = g_texCache.find(key);
    if (it != g_texCache.end()) {
        g_texLru.splice(g_texLru.begin(), g_texLru, it->second.second);
        return it->second.first.tex;
    }

    while (g_texCache.size() >= kMaxCachedTextures && !g_texLru.empty()) {
        std::string victim = g_texLru.back();
        g_texLru.pop_back();
        auto vit = g_texCache.find(victim);
        if (vit != g_texCache.end()) {
            if (vit->second.first.tex && RwTextureDestroy) {
                RwTextureDestroy(vit->second.first.tex);
            }
            g_texCache.erase(vit);
        }
    }

    RwTexture* tex = LoadTdbTextureUncached(texName);
    g_texLru.push_front(key);
    g_texCache[key] = { CachedTexture{ tex, tex == nullptr }, g_texLru.begin() };
    return tex;
}

// ---------------------------------------------------------------------------
// DFF Clump Loader + Embedded Material Texture Name Scanner
// ---------------------------------------------------------------------------
void ExtractMaterialTexNamesFromDff(const std::vector<uint8_t>& data, std::vector<std::string>& outNames) {
    outNames.clear();
    const size_t n = data.size();
    auto readU32 = [&](size_t off) -> uint32_t {
        uint32_t v = 0;
        memcpy(&v, data.data() + off, 4);
        return v;
    };

    // Walk chunk tree looking for Material -> Texture -> first String chunk
    size_t i = 0;
    while (i + 12 <= n) {
        uint32_t cid  = readU32(i);
        uint32_t csz  = readU32(i + 4);
        uint32_t cver = readU32(i + 8);
        if (cver == kRwVersionGTASA && csz <= n - i - 12) {
            if (cid == kRwChunkMaterial) {
                // Scan inside this material for a Texture chunk (0x06) -> first String chunk (0x02)
                std::string foundTex;
                size_t mEnd = i + 12 + csz;
                size_t j = i + 12;
                while (j + 12 <= mEnd) {
                    uint32_t mcid = readU32(j);
                    uint32_t mcsz = readU32(j + 4);
                    uint32_t mcver = readU32(j + 8);
                    if (mcver != kRwVersionGTASA || mcsz > mEnd - j - 12) break;
                    if (mcid == kRwChunkTexture) {
                        size_t tEnd = j + 12 + mcsz;
                        size_t k = j + 12;
                        while (k + 12 <= tEnd) {
                            uint32_t tcid = readU32(k);
                            uint32_t tcsz = readU32(k + 4);
                            uint32_t tcver = readU32(k + 8);
                            if (tcver != kRwVersionGTASA || tcsz > tEnd - k - 12) break;
                            if (tcid == kRwChunkString && tcsz > 0 && tcsz <= 64) {
                                size_t slen = strnlen((const char*)(data.data() + k + 12), tcsz);
                                foundTex.assign((const char*)(data.data() + k + 12), slen);
                                break;
                            }
                            k += 12 + tcsz;
                        }
                        break;
                    }
                    j += 12 + mcsz;
                }
                outNames.push_back(foundTex);
                i = mEnd;
                continue;
            }
            // Step into container chunks that enclose MaterialList / Material
            if (cid == 0x10u || cid == 0x1Au || cid == 0x0Fu || cid == 0x08u) {
                i += 12;
            } else {
                i += 12 + csz;
            }
        } else {
            ++i;
        }
    }
}

RpAtomic* GrabFirstAtomicCallback(RpAtomic* atomic, void* data) {
    auto** out = static_cast<RpAtomic**>(data);
    if (!*out) *out = atomic;
    return atomic;
}

// Topology-aware runtime jaw rigging for GTA V / FiveM-style OutfitSystem head DFFs.
// These head meshes already contain an open lip seam, upper teeth, lower teeth, tongue,
// and inner mouth cavity, plus a valid BONETAG_JAW (index 6) inverse bind matrix —
// they were simply exported with 100% BONETAG_HEAD (index 5) weights.
// This weights ONLY the lower lip, chin, lower teeth, tongue, and lower mouth cavity
// to BONETAG_JAW while keeping the upper lip, upper teeth, nose, cheeks, and neck untouched.
static void EnsureHeadJawSkinWeights(RpGeometry* geom, const std::string& keyLower) {
    if (!geom || !geom->morphTarget || !geom->morphTarget[0].verts || !geom->triangles) return;
    if (keyLower.find("head") == std::string::npos || keyLower.find("hair") != std::string::npos) return;
    RpSkin* skin = RpSkinGeometryGetSkin(geom);
    if (!skin || RpSkinIsSplit(skin)) return;
    if (RpSkinGetNumBones(skin) < 7) return;

    const int numVerts = geom->numVertices;
    const int numTris  = geom->numTriangles;
    if (numVerts <= 0 || numTris <= 0) return;

    auto* indices = const_cast<RwUInt32*>(RpSkinGetVertexBoneIndices(skin));
    auto* weights = const_cast<RwMatrixWeights*>(RpSkinGetVertexBoneWeights(skin));
    if (!indices || !weights) return;

    constexpr uint32_t kHeadBoneIdx = 5; // BONETAG_HEAD
    constexpr uint32_t kJawBoneIdx  = 6; // BONETAG_JAW (bone ID 8)

    // Respect artist-rigged heads that already weight BONETAG_JAW
    for (int i = 0; i < numVerts; ++i) {
        uint32_t idx = indices[i];
        const RwMatrixWeights& w = weights[i];
        if (((idx & 0xFFu) == kJawBoneIdx && w.w0 > 0.05f) ||
            (((idx >> 8) & 0xFFu) == kJawBoneIdx && w.w1 > 0.05f) ||
            (((idx >> 16) & 0xFFu) == kJawBoneIdx && w.w2 > 0.05f) ||
            (((idx >> 24) & 0xFFu) == kJawBoneIdx && w.w3 > 0.05f)) {
            return;
        }
    }

    const RwV3d* verts = geom->morphTarget[0].verts;

    // 1. Build vertex adjacency and edge counts to find connected components & open lip seam
    std::vector<std::vector<int>> adj((size_t)numVerts);
    std::unordered_map<uint64_t, int> edgeCount;
    edgeCount.reserve((size_t)numTris * 2);

    auto addEdge = [&](int a, int b) {
        if (a < 0 || b < 0 || a >= numVerts || b >= numVerts || a == b) return;
        adj[(size_t)a].push_back(b);
        adj[(size_t)b].push_back(a);
        uint32_t lo = (uint32_t)(a < b ? a : b);
        uint32_t hi = (uint32_t)(a < b ? b : a);
        edgeCount[((uint64_t)lo << 32) | (uint64_t)hi]++;
    };

    for (int t = 0; t < numTris; ++t) {
        int a = geom->triangles[t].vertIndex[0];
        int b = geom->triangles[t].vertIndex[1];
        int c = geom->triangles[t].vertIndex[2];
        addEdge(a, b);
        addEdge(b, c);
        addEdge(c, a);
    }

    // Connected components
    std::vector<int> compId((size_t)numVerts, -1);
    std::vector<int> compSize;
    std::vector<float> compMinX, compMaxX, compMinY, compMaxY;
    std::vector<int> stack;
    stack.reserve(256);

    for (int i = 0; i < numVerts; ++i) {
        if (compId[(size_t)i] != -1) continue;
        int cid = (int)compSize.size();
        int sz = 0;
        float mnX = 1e9f, mxX = -1e9f, mnY = 1e9f, mxY = -1e9f;
        compId[(size_t)i] = cid;
        stack.push_back(i);
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            sz++;
            mnX = std::min(mnX, verts[u].x);
            mxX = std::max(mxX, verts[u].x);
            mnY = std::min(mnY, verts[u].y);
            mxY = std::max(mxY, verts[u].y);
            for (int nb : adj[(size_t)u]) {
                if (compId[(size_t)nb] == -1) {
                    compId[(size_t)nb] = cid;
                    stack.push_back(nb);
                }
            }
        }
        compSize.push_back(sz);
        compMinX.push_back(mnX);
        compMaxX.push_back(mxX);
        compMinY.push_back(mnY);
        compMaxY.push_back(mxY);
    }

    int mainComp = 0;
    for (int c = 1; c < (int)compSize.size(); ++c) {
        if (compSize[(size_t)c] > compSize[(size_t)mainComp]) mainComp = c;
    }

    // 2. Locate open lip boundary loop on mainComp (only proceed if mesh actually has an open lip seam)
    std::vector<uint8_t> isBoundary((size_t)numVerts, 0);
    for (const auto& kv : edgeCount) {
        if (kv.second == 1) {
            int a = (int)(kv.first >> 32);
            int b = (int)(kv.first & 0xFFFFFFFFu);
            isBoundary[(size_t)a] = 1;
            isBoundary[(size_t)b] = 1;
        }
    }

    float lipSumX = 0.0f;
    int lipCount = 0;
    float headMinX = compMinX[(size_t)mainComp];
    float headMaxX = compMaxX[(size_t)mainComp];
    float headSpanX = headMaxX - headMinX;
    if (headSpanX < 0.15f) return;

    for (int i = 0; i < numVerts; ++i) {
        if (compId[(size_t)i] != mainComp || !isBoundary[(size_t)i]) continue;
        const RwV3d& v = verts[i];
        float nx = (v.x - headMinX) / headSpanX;
        if (nx > 0.25f && nx < 0.55f && v.y > 0.075f && fabsf(v.z) < 0.038f) {
            lipSumX += v.x;
            lipCount++;
        }
    }
    // Require a real open lip seam (>= 10 boundary vertices) so sealed meshes are never distorted
    if (lipCount < 10) return;
    const float lipMidX = lipSumX / (float)lipCount;

    auto assignJawWeight = [&](int i, float jawFrac) {
        if (jawFrac < 0.02f) return false;
        if (jawFrac > 1.0f) jawFrac = 1.0f;
        uint32_t idx = indices[i];
        RwMatrixWeights& w = weights[i];
        if ((idx & 0xFFu) != kHeadBoneIdx || w.w0 < 0.4f) return false;

        float jawW = w.w0 * jawFrac;
        w.w0 -= jawW;
        if (w.w1 < 0.001f) {
            w.w1 = jawW;
            indices[i] = (idx & 0xFFFF00FFu) | (kJawBoneIdx << 8);
            return true;
        } else if (w.w2 < 0.001f) {
            w.w2 = jawW;
            indices[i] = (idx & 0xFF00FFFFu) | (kJawBoneIdx << 16);
            return true;
        } else if (w.w3 < 0.001f) {
            w.w3 = jawW;
            indices[i] = (idx & 0x00FFFFFFu) | (kJawBoneIdx << 24);
            return true;
        }
        w.w0 += jawW;
        return false;
    };

    int modified = 0;

    RwV3d* vertsMut = geom->morphTarget[0].verts;

    // 3. Hide low-poly jagged teeth sub-meshes (collapse to zero-area point inside head),
    //    keep the clean dark inner mouth cavity, and weight the lower lip + chin to BONETAG_JAW.
    for (int i = 0; i < numVerts; ++i) {
        int cid = compId[(size_t)i];
        const RwV3d& v = verts[i];

        if (cid != mainComp) {
            // Skip eyes / lashes (well above mouth)
            if (compMinX[(size_t)cid] > lipMidX + 0.025f) continue;

            int sz = compSize[(size_t)cid];
            if (sz >= 30 && sz <= 70) {
                // Upper & lower teeth sub-meshes: collapse inside head so mouth opens cleanly without jagged teeth
                vertsMut[i].x = lipMidX;
                vertsMut[i].y = 0.020f;
                vertsMut[i].z = 0.0f;
                continue;
            }
            if (compMaxX[(size_t)cid] <= lipMidX + 0.012f && sz >= 8 && sz <= 28) {
                // Tongue: tuck cleanly with jaw
                if (assignJawWeight(i, 0.85f)) modified++;
            } else if (sz >= 50 && sz <= 140) {
                // Inner mouth cavity: only lower floor moves with jaw
                float t = (lipMidX + 0.002f - v.x) / 0.010f;
                t = std::max(0.0f, std::min(1.0f, t));
                if (assignJawWeight(i, t * 0.95f)) modified++;
            }
            continue;
        }

        // Outer head skin (mainComp): keep upper lip (above lipMidX) 100% locked to HEAD
        if (v.x > lipMidX + 0.0025f) continue;
        if (v.x <= headMinX + 0.042f) continue; // keep neck seam locked
        if (v.y <= 0.025f) continue;            // keep ears / back of head locked

        // For vertices right on the lip seam, use neighbor average X to separate upper vs lower lip
        if (v.x >= lipMidX - 0.0035f && !adj[(size_t)i].empty()) {
            float nbrSumX = 0.0f;
            for (int nb : adj[(size_t)i]) nbrSumX += verts[nb].x;
            float nbrAvgX = nbrSumX / (float)adj[(size_t)i].size();
            if (nbrAvgX > v.x + 0.0003f) {
                // Upper lip edge vertex — keep 100% on HEAD!
                continue;
            }
        }

        // Smoothstep taper so skin bends smoothly at mouth corners, cheeks, and neck
        auto smoothstep01 = [](float x) {
            x = std::max(0.0f, std::min(1.0f, x));
            return x * x * (3.0f - 2.0f * x);
        };
        float belowLip = std::max(0.0f, lipMidX - v.x);
        float zRadius = (belowLip < 0.016f)
                            ? (0.026f + (belowLip / 0.016f) * 0.022f)
                            : 0.048f;
        float zMask = smoothstep01((zRadius - fabsf(v.z)) / (zRadius * 0.55f));
        float neckFade = smoothstep01((v.x - (headMinX + 0.044f)) / 0.045f);
        float frontFade = smoothstep01((v.y - 0.028f) / 0.045f);
        float jawFrac = zMask * neckFade * frontFade * 0.95f;

        if (assignJawWeight(i, jawFrac)) modified++;
    }

    if (modified > 0) {
        // Align BONETAG_JAW inverse bind matrix with BONETAG_HEAD so that at rest (angle = 0)
        // mats[jaw] == mats[head] produces a 100% closed mouth with zero rest-pose offset.
        auto* invMats = const_cast<RwMatrixTag*>(RpSkinGetSkinToBoneMatrices(skin));
        if (invMats) {
            invMats[kJawBoneIdx] = invMats[kHeadBoneIdx];
        }
        FLog("OutfitSystem: rigged %d jaw/lip/teeth vertices on '%s' (lipMidX=%.4f)",
             modified, keyLower.c_str(), lipMidX);
    }
}

CachedClump* GetCachedClump(const std::string& relPath) {
    std::string key = ToLower(relPath);
    auto it = g_clumpCache.find(key);
    if (it != g_clumpCache.end()) {
        g_clumpLru.splice(g_clumpLru.begin(), g_clumpLru, it->second.second);
        return it->second.first.failed ? nullptr : &it->second.first;
    }

    while (g_clumpCache.size() >= kMaxCachedClumps && !g_clumpLru.empty()) {
        std::string victim = g_clumpLru.back();
        g_clumpLru.pop_back();
        auto vit = g_clumpCache.find(victim);
        if (vit != g_clumpCache.end()) {
            auto& entry = vit->second.first;
            if (entry.atomic && entry.origFrame) {
                RpAtomicSetFrame(entry.atomic, entry.origFrame);
            }
            if (entry.clump) {
                RpClumpDestroy(entry.clump);
            }
            g_clumpCache.erase(vit);
        }
    }

    CachedClump entry{};
    std::vector<uint8_t> dffBytes;
    std::string fullPath = g_outfitRoot + relPath;
    if (!ReadWholeFile(fullPath, dffBytes)) {
        entry.failed = true;
        g_clumpLru.push_front(key);
        g_clumpCache[key] = { std::move(entry), g_clumpLru.begin() };
        return nullptr;
    }

    ExtractMaterialTexNamesFromDff(dffBytes, entry.matTexNames);

    RwMemory mem{};
    mem.start = dffBytes.data();
    mem.length = (RwUInt32)dffBytes.size();

    RwStream* stream = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &mem);
    if (stream) {
        RwBool found = RwStreamFindChunk(stream, kRwChunkClump, (RwUInt32*)nullptr, (RwUInt32*)nullptr);
        if (found) {
            entry.clump = RpClumpStreamRead(stream);
        }
        RwStreamClose(stream, &mem);
    }

    if (entry.clump) {
        RpClumpForAllAtomics(entry.clump, &GrabFirstAtomicCallback, &entry.atomic);
        if (entry.atomic) {
            entry.origFrame = reinterpret_cast<RwFrame*>(entry.atomic->object.object.parent);
            entry.isSkinned = (entry.atomic->geometry &&
                               RpSkinGeometryGetSkin(entry.atomic->geometry) != nullptr);
            if (entry.isSkinned) {
                EnsureHeadJawSkinWeights(entry.atomic->geometry, key);
            }
        }
    }

    if (!entry.clump || !entry.atomic) {
        FLog("OutfitSystem: FAILED to load clump '%s' (bytes=%zu, clump=%p, atomic=%p)",
             relPath.c_str(), dffBytes.size(), entry.clump, entry.atomic);
        if (entry.clump) RpClumpDestroy(entry.clump);
        entry.clump = nullptr;
        entry.atomic = nullptr;
        entry.failed = true;
    } else if (g_clumpCache.size() < 8) {
        FLog("OutfitSystem: loaded clump '%s' (skinned=%d, mats=%zu)",
             relPath.c_str(), entry.isSkinned ? 1 : 0, entry.matTexNames.size());
    }

    g_clumpLru.push_front(key);
    auto& inserted = g_clumpCache[key];
    inserted = { std::move(entry), g_clumpLru.begin() };
    return inserted.first.failed ? nullptr : &inserted.first;
}

// ---------------------------------------------------------------------------
// Per-Layer Render Helper (binds RpSkin hierarchy, applies TDB + tint, draws)
// ---------------------------------------------------------------------------
struct LayerMatCtx {
    const CachedClump* clumpEntry;
    std::string primaryTexOverride;
    bool applyTint;
    RwRGBA tintColor;
    RpGeometry* geom;
    uint32_t matIdx;
    const TattooSpec* tatSpec;
};

RwTexture* GetCachedTattooedTexture(const std::string& baseName, const TattooSpec* spec) {
    if (baseName.empty()) return nullptr;
    if (!spec) return GetCachedTdbTexture(baseName);

    std::vector<const TattooDef*> activeTats;
    if (spec->tattooIds) {
        EnsureTattooDefsLoaded();
        activeTats.reserve(4);
        for (uint8_t i = 0; i < OutfitProtocol::TATTOO_COUNT; ++i) {
            uint16_t tid = spec->tattooIds[i];
            if (!tid) continue;
            auto it = g_tattooDefs.find(tid);
            if (it != g_tattooDefs.end() && TattooAffectsTexType(spec->texType, it->second.zone)) {
                activeTats.push_back(&it->second);
            }
        }
    }
    bool hasMakeup = false;
    if (spec->texType == 3 && spec->makeupLayers) {
        for (uint8_t m = 0; m < OutfitProtocol::MAKEUP_COUNT; ++m) {
            if (spec->makeupLayers[m].itemId != 0 && spec->makeupLayers[m].opacity > 0) {
                hasMakeup = true;
                break;
            }
        }
    }
    if (activeTats.empty() && !hasMakeup) return GetCachedTdbTexture(baseName);

    std::string key = "tat|" + ToLower(baseName) + "|" + (spec->isFemale ? "f" : "m") + "|" + std::to_string(spec->texType);
    for (const auto* td : activeTats) {
        key += "_" + std::to_string(td->id);
    }
    if (hasMakeup) {
        key += "|mk";
        for (uint8_t m = 0; m < OutfitProtocol::MAKEUP_COUNT; ++m) {
            const auto& ml = spec->makeupLayers[m];
            if (ml.itemId != 0 && ml.opacity > 0) {
                char mbuf[32]{};
                snprintf(mbuf, sizeof(mbuf), "_%u:%u:%x:%u", (unsigned)m, (unsigned)ml.itemId, ml.colorRGBA, (unsigned)ml.opacity);
                key += mbuf;
            }
        }
    }
    auto it = g_texCache.find(key);
    if (it != g_texCache.end()) {
        g_texLru.splice(g_texLru.begin(), g_texLru, it->second.second);
        return it->second.first.tex;
    }

    while (g_texCache.size() >= kMaxCachedTextures && !g_texLru.empty()) {
        std::string victim = g_texLru.back();
        g_texLru.pop_back();
        auto vit = g_texCache.find(victim);
        if (vit != g_texCache.end()) {
            if (vit->second.first.tex && RwTextureDestroy) {
                RwTextureDestroy(vit->second.first.tex);
            }
            g_texCache.erase(vit);
        }
    }

    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    RwTexture* tex = nullptr;
    if (DecodeTdbToRGBA(baseName, rgba, w, h)) {
        if (hasMakeup) {
            for (uint8_t m = 0; m < OutfitProtocol::MAKEUP_COUNT; ++m) {
                CompositeOfmMakeupOnFace(rgba, w, h, m, spec->makeupLayers[m]);
            }
        }
        for (const auto* td : activeTats) {
            CompositeTattooOnSkin(rgba, w, h, spec->texType, spec->isFemale, *td);
        }
        tex = CreateRwTextureFromRGBA(rgba.data(), w, h, baseName.c_str());
    }
    g_texLru.push_front(key);
    g_texCache[key] = { CachedTexture{ tex, tex == nullptr }, g_texLru.begin() };
    return tex;
}

inline RwRGBA UnpackRGBA(uint32_t rgba) {
    RwRGBA c;
    c.red   = (uint8_t)((rgba >> 24) & 0xFFu);
    c.green = (uint8_t)((rgba >> 16) & 0xFFu);
    c.blue  = (uint8_t)((rgba >> 8)  & 0xFFu);
    c.alpha = (uint8_t)(rgba & 0xFFu);
    return c;
}

RpMaterial* ApplyLayerMaterialCB(RpMaterial* mat, void* data) {
    auto* ctx = static_cast<LayerMatCtx*>(data);
    if (!mat || !ctx) return mat;
    const uint32_t idx = ctx->matIdx++;

    std::string chosenName;
    if (idx == 0 && !ctx->primaryTexOverride.empty()) {
        chosenName = ctx->primaryTexOverride;
    } else if (ctx->clumpEntry && idx < ctx->clumpEntry->matTexNames.size() && !ctx->clumpEntry->matTexNames[idx].empty()) {
        chosenName = ctx->clumpEntry->matTexNames[idx];
    } else if (!ctx->primaryTexOverride.empty()) {
        chosenName = ctx->primaryTexOverride;
    }

    RwTexture* tex = nullptr;
    if (!chosenName.empty()) {
        tex = (ctx->tatSpec && idx == 0) ? GetCachedTattooedTexture(chosenName, ctx->tatSpec) : GetCachedTdbTexture(chosenName);
    }
    if (!tex && ctx->clumpEntry && idx < ctx->clumpEntry->matTexNames.size() && !ctx->clumpEntry->matTexNames[idx].empty() && chosenName != ctx->clumpEntry->matTexNames[idx]) {
        const std::string& embedded = ctx->clumpEntry->matTexNames[idx];
        tex = (ctx->tatSpec && idx == 0) ? GetCachedTattooedTexture(embedded, ctx->tatSpec) : GetCachedTdbTexture(embedded);
    }
    if (tex && mat->texture != tex) {
        RpMaterialSetTexture(mat, tex);
    }

    if (ctx->applyTint && idx == 0) {
        mat->color = ctx->tintColor;
        if (ctx->geom) ctx->geom->flags |= rpGEOMETRYMODULATEMATERIALCOLOR;
    } else {
        mat->color = UnpackRGBA(0xFFFFFFFFu);
    }

    // Balance PC/FiveM outfit DFF materials against GTA:SA Mobile's 1.5x EMU_LIGHT_BRIGHTNESS_SCALE
    // so skin tones keep natural 3D shading instead of clipping to flat white in daylight.
    mat->surfaceProps.ambient = 0.90f;
    mat->surfaceProps.diffuse = 0.56f;
    mat->surfaceProps.specular = 0.0f;
    return mat;
}

static bool g_outfitShadowPass = false;
static RwFrame* g_headAttachFrame = nullptr;

bool RenderLayer(const std::string& relDffPath,
                 const std::string& primaryTexName,
                 RpHAnimHierarchy* hierarchy,
                 RwFrame* pedFrame,
                 bool alphaBlend,
                 bool doubleSided,
                 uint32_t tintRGBA = 0xFFFFFFFFu,
                 const TattooSpec* tatSpec = nullptr,
                 bool attachUnskinnedToHead = false) {
    CachedClump* cc = GetCachedClump(relDffPath);
    if (!cc || !cc->atomic || !cc->atomic->renderCallBack) return false;

    if (cc->isSkinned) {
        RpSkinAtomicSetHAnimHierarchy(cc->atomic, hierarchy);
        RpAtomicSetFrame(cc->atomic, pedFrame);
    } else if (attachUnskinnedToHead && hierarchy) {
        int headIdx = RpHAnimIDGetIndex(hierarchy, 5); // BONETAG_HEAD = 5
        RwMatrix* mats = RpHAnimHierarchyGetMatrixArray(hierarchy);
        if (headIdx >= 0 && mats) {
            if (!g_headAttachFrame) {
                g_headAttachFrame = RwFrameCreate();
            }
            if (g_headAttachFrame) {
                *RwFrameGetMatrix(g_headAttachFrame) = mats[headIdx];
                RwFrameUpdateObjects(g_headAttachFrame);
                RpAtomicSetFrame(cc->atomic, g_headAttachFrame);
            } else {
                RpAtomicSetFrame(cc->atomic, pedFrame);
            }
        } else {
            RpAtomicSetFrame(cc->atomic, pedFrame);
        }
    } else {
        RpAtomicSetFrame(cc->atomic, pedFrame);
    }

    if (g_outfitShadowPass) {
        RpGeometry* geom = cc->atomic->geometry;
        RwUInt32 oldFlags = geom ? RpGeometryGetFlags(geom) : 0;
        if (geom) {
            RwUInt32 shadowFlags = oldFlags & ~(rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYLIGHT |
                                                rpGEOMETRYMODULATEMATERIALCOLOR | rpGEOMETRYTEXTURED2);
            RpGeometrySetFlags(geom, shadowFlags);
        }
        if (doubleSided) {
            RwRenderStateSet(rwRENDERSTATECULLMODE, RWRSTATE(rwCULLMODECULLNONE));
        }
        AtomicDefaultRenderCallBack(cc->atomic);
        if (doubleSided) {
            RwRenderStateSet(rwRENDERSTATECULLMODE, RWRSTATE(rwCULLMODECULLBACK));
        }
        if (geom) {
            RpGeometrySetFlags(geom, oldFlags);
        }
        if (cc->isSkinned) {
            RpSkinAtomicSetHAnimHierarchy(cc->atomic, nullptr);
        }
        RpAtomicSetFrame(cc->atomic, cc->origFrame);
        return true;
    }

    if (cc->atomic->geometry) {
        LayerMatCtx ctx{};
        ctx.clumpEntry = cc;
        ctx.primaryTexOverride = primaryTexName;
        ctx.applyTint = (tintRGBA != 0xFFFFFFFFu && tintRGBA != 0u);
        ctx.tintColor = UnpackRGBA(tintRGBA);
        ctx.tatSpec = tatSpec;
        ctx.geom = cc->atomic->geometry;
        ctx.matIdx = 0;
        RpGeometryForAllMaterials(cc->atomic->geometry, &ApplyLayerMaterialCB, &ctx);
    }

    if (doubleSided) {
        RwRenderStateSet(rwRENDERSTATECULLMODE, RWRSTATE(rwCULLMODECULLNONE));
    }
    if (alphaBlend) {
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, RWRSTATE(TRUE));
        RwRenderStateSet(rwRENDERSTATESRCBLEND, RWRSTATE(rwBLENDSRCALPHA));
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, RWRSTATE(rwBLENDINVSRCALPHA));
    }

    cc->atomic->renderCallBack(cc->atomic);

    if (doubleSided) {
        RwRenderStateSet(rwRENDERSTATECULLMODE, RWRSTATE(rwCULLMODECULLBACK));
    }
    if (alphaBlend) {
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, RWRSTATE(FALSE));
    }

    // Restore original frame and detach ped HAnim hierarchy immediately so cached atomic
    // never holds a dangling ped frame or freed RpHAnimHierarchy across frames/player quits.
    if (cc->isSkinned) {
        RpSkinAtomicSetHAnimHierarchy(cc->atomic, nullptr);
    }
    RpAtomicSetFrame(cc->atomic, cc->origFrame);
    return true;
}

const CatalogItem* FindItem(const std::unordered_map<uint16_t, CatalogItem>& m, uint16_t id) {
    if (id == 0) return nullptr;
    auto it = m.find(id);
    return (it == m.end()) ? nullptr : &it->second;
}

std::string MakeVariantTexName(const CatalogItem& item, uint8_t colorIdx) {
    const std::string& base = item.texOverride.empty() ? item.name : item.texOverride;
    if (base.empty()) return "";
    uint8_t maxC = item.colours > 0 ? item.colours : 1;
    uint8_t idx = (uint8_t)(colorIdx % maxC);
    if (idx >= 26) idx = 0;
    return base + "_" + (char)('a' + idx);
}

std::string ResolveBodyDff(const GenderCatalog& cat, bool isFemale, uint16_t bodyId) {
    if (bodyId == 0) bodyId = 1;
    if (const CatalogItem* bi = FindItem(cat.body, bodyId)) {
        if (!bi->name.empty()) {
            return std::string(isFemale ? "fbody/" : "body/") + bi->name + ".dff";
        }
    }
    std::string rel = FormatZeroPad2OrRaw(isFemale ? "fbody/of_fbodyt_" : "body/of_bodyt_", bodyId, ".dff");
    if (GetCachedClump(rel)) return rel;
    return isFemale ? "fbody/of_fbodyt_01.dff" : "body/of_bodyt_01.dff";
}

std::string ResolveLegsBodyDff(const GenderCatalog& cat, bool isFemale, uint16_t legsId) {
    if (legsId == 0) legsId = 1;
    if (const CatalogItem* li = FindItem(cat.bodylegs, legsId)) {
        if (!li->name.empty()) {
            return std::string(isFemale ? "fbody/" : "body/") + li->name + ".dff";
        }
    }
    std::string rel = FormatZeroPad2OrRaw(isFemale ? "fbody/of_fbodyl_" : "body/of_bodyl_", legsId, ".dff");
    if (GetCachedClump(rel)) return rel;
    return isFemale ? "fbody/of_fbodyl_01.dff" : "body/of_bodyl_01.dff";
}

} // namespace

bool COutfitSystem::EnsureCatalogLoaded() {
    if (g_catalogAttempted) return g_catalogLoaded;
    g_catalogAttempted = true;

    const char* roots[] = { "reallife/outfit/", "outfit/" };
    for (const char* r : roots) {
        std::string root(r);
        std::string catPath = root + "outfit_catalog.txt";
        if (FileExists(catPath)) {
            g_outfitRoot = root;
            g_catalogLoaded = ParseCatalogFile(catPath);
            if (g_catalogLoaded) return true;
        }
    }

    FLog("OutfitSystem: reallife/outfit/outfit_catalog.txt not found");
    return false;
}

bool COutfitSystem::IsAvailable() {
    return EnsureCatalogLoaded();
}

bool COutfitSystem::RenderOutfitShadowOnPed(CPed* ped, const PlayerOutfitState& outfit) {
    g_outfitShadowPass = true;
    bool ok = RenderOutfitOnPed(ped, outfit);
    g_outfitShadowPass = false;
    return ok;
}

bool COutfitSystem::RenderOutfitOnPed(CPed* ped, const PlayerOutfitState& outfit) {
    if (!ped || !ped->m_pRwObject || !outfit.IsActive()) return false;
    if (!EnsureCatalogLoaded()) return false;

    ped->UpdateRpHAnim();
    if (!g_outfitShadowPass) {
        RealLifeProtocols::ApplyVoiceLipSyncOnPed(ped, true);
    }
    RpClump* clump = reinterpret_cast<RpClump*>(ped->m_pRwObject);
    RpHAnimHierarchy* hierarchy = GetAnimHierarchyFromSkinClump(clump);
    RwFrame* pedFrame = reinterpret_cast<RwFrame*>(clump->object.parent);
    if (!hierarchy || !pedFrame) return false;

    const bool isFemale = (outfit.genderMode == OutfitProtocol::GENDER_FEMALE);
    const GenderCatalog& cat = isFemale ? g_femaleCat : g_maleCat;

    // Resolve equipped items
    uint16_t headId = outfit.slots[OutfitProtocol::SLOT_HEAD].itemId;
    if (headId == 0) headId = isFemale ? 47 : 4;
    const CatalogItem* headItem  = FindItem(cat.head, headId);
    const CatalogItem* hairItem  = FindItem(cat.hair, outfit.slots[OutfitProtocol::SLOT_HAIR].itemId);
    const CatalogItem* topItem   = FindItem(cat.top, outfit.slots[OutfitProtocol::SLOT_TOP].itemId);
    const CatalogItem* underItem = FindItem(cat.undershirt, outfit.slots[OutfitProtocol::SLOT_UNDERSHIRT].itemId);
    const CatalogItem* legsItem  = FindItem(cat.legs, outfit.slots[OutfitProtocol::SLOT_LEGS].itemId);
    const CatalogItem* feetItem  = FindItem(cat.feet, outfit.slots[OutfitProtocol::SLOT_FEET].itemId);
    const CatalogItem* glassItem = FindItem(cat.glasses, outfit.slots[OutfitProtocol::SLOT_GLASSES].itemId);
    const CatalogItem* maskItem  = FindItem(cat.mask, outfit.slots[OutfitProtocol::SLOT_MASK].itemId);
    if (!maskItem && !isFemale) maskItem = FindItem(g_femaleCat.mask, outfit.slots[OutfitProtocol::SLOT_MASK].itemId);
    const CatalogItem* bagItem   = FindItem(cat.bag, outfit.slots[OutfitProtocol::SLOT_BAG].itemId);
    const CatalogItem* neckItem  = FindItem(cat.necklace, outfit.slots[OutfitProtocol::SLOT_NECKLACE].itemId);

    // Effective skin tone (1..6 = whi/lat/ara/chi/pak/bla, 0 = default)
    uint8_t tone = outfit.skinTone;
    if (tone == 0 && headItem && headItem->tone >= 1 && headItem->tone <= 6) {
        tone = headItem->tone;
    }
    if (tone > 6) tone = 0;

    std::string upSkinTex, loSkinTex, ftSkinTex;
    if (tone >= 1 && tone <= 6) {
        const char* pfx = isFemale ? "of_fskin_" : "of_mskin_";
        upSkinTex = std::string(pfx) + "up_" + kToneNames[tone];
        loSkinTex = std::string(pfx) + "lo_" + kToneNames[tone];
        ftSkinTex = std::string(pfx) + "ft_" + kToneNames[tone];
    }

    const bool hasTat    = outfit.HasAnyTattoo();
    const bool hasMakeup = outfit.HasAnyMakeup();
    const TattooSpec tatHead{ 3, isFemale, hasTat ? outfit.tattoos : nullptr, hasMakeup ? outfit.makeup : nullptr };
    const TattooSpec tatUp  { 0, isFemale, outfit.tattoos, nullptr };
    const TattooSpec tatLo  { 1, isFemale, outfit.tattoos, nullptr };
    const TattooSpec tatFt  { 2, isFemale, outfit.tattoos, nullptr };

    bool renderedAny = false;

    // 1. Head
    {
        std::string headDff = FormatZeroPad2OrRaw(isFemale ? "fhead/of_fhead_" : "head/of_head_", headId, ".dff");
        if (!GetCachedClump(headDff)) {
            headDff = isFemale ? "fhead/of_fhead_47.dff" : "head/of_head_04.dff";
        }
        std::string headTex;
        uint32_t headTint = 0xFFFFFFFFu;
        if (headItem && !headItem->txdOverride.empty()) {
            headTex = isFemale ? "of_fbody_head" : "of_body_head";
            if (outfit.skinTone >= 1 && outfit.skinTone <= 6) {
                headTint = kGenericHeadToneTint[outfit.skinTone];
            }
        }
        renderedAny |= RenderLayer(headDff, headTex, hierarchy, pedFrame, false, false, headTint, (hasTat || hasMakeup) ? &tatHead : nullptr);
    }

    // 2. Upper Body (matched to Top or Undershirt `body=` cut so zero clipping!)
    {
        uint16_t bodyCut = 1;
        if (topItem && topItem->bodyId > 0) bodyCut = topItem->bodyId;
        else if (underItem && underItem->bodyId > 0) bodyCut = underItem->bodyId;
        std::string bodyDff = ResolveBodyDff(cat, isFemale, bodyCut);
        renderedAny |= RenderLayer(bodyDff, upSkinTex, hierarchy, pedFrame, false, false, 0xFFFFFFFFu, hasTat ? &tatUp : nullptr);
    }

    // 3. Lower Body (skipped when pants cover entire legs with hides=legs and no cut)
    {
        bool skipLower = (legsItem && legsItem->hidesLegs && legsItem->legsId == 0);
        if (!skipLower) {
            uint16_t legsCut = (legsItem && legsItem->legsId > 0) ? legsItem->legsId : 1;
            std::string legsBodyDff = ResolveLegsBodyDff(cat, isFemale, legsCut);
            renderedAny |= RenderLayer(legsBodyDff, loSkinTex, hierarchy, pedFrame, false, false, 0xFFFFFFFFu, hasTat ? &tatLo : nullptr);
        }
    }

    // 4. Bare Feet (skipped when shoes have hides=feet)
    {
        bool skipFeet = (feetItem && feetItem->hidesFeet);
        if (!skipFeet) {
            std::string feetBodyDff = isFemale ? "fbody/of_fbodyf_01.dff" : "body/of_bodyf_01.dff";
            renderedAny |= RenderLayer(feetBodyDff, ftSkinTex, hierarchy, pedFrame, false, false, 0xFFFFFFFFu, hasTat ? &tatFt : nullptr);
        }
    }

    // 5. Undershirt
    if (underItem) {
        const std::string& mdl = underItem->modelOverride.empty() ? underItem->name : underItem->modelOverride;
        std::string tex = MakeVariantTexName(*underItem, outfit.slots[OutfitProtocol::SLOT_UNDERSHIRT].colorIdx);
        renderedAny |= RenderLayer("undershirt/" + mdl + ".dff", tex, hierarchy, pedFrame, false, true);
    }

    // 6. Top
    if (topItem) {
        const std::string& mdl = topItem->modelOverride.empty() ? topItem->name : topItem->modelOverride;
        std::string tex = MakeVariantTexName(*topItem, outfit.slots[OutfitProtocol::SLOT_TOP].colorIdx);
        renderedAny |= RenderLayer("top/" + mdl + ".dff", tex, hierarchy, pedFrame, false, true);
    }

    // 7. Legs / Pants / Skirt
    if (legsItem) {
        const std::string& mdl = legsItem->modelOverride.empty() ? legsItem->name : legsItem->modelOverride;
        std::string tex = MakeVariantTexName(*legsItem, outfit.slots[OutfitProtocol::SLOT_LEGS].colorIdx);
        renderedAny |= RenderLayer("legs/" + mdl + ".dff", tex, hierarchy, pedFrame, false, true);
    }

    // 8. Feet / Shoes
    if (feetItem) {
        const std::string& mdl = feetItem->modelOverride.empty() ? feetItem->name : feetItem->modelOverride;
        std::string tex = MakeVariantTexName(*feetItem, outfit.slots[OutfitProtocol::SLOT_FEET].colorIdx);
        renderedAny |= RenderLayer("feet/" + mdl + ".dff", tex, hierarchy, pedFrame, false, false);
    }

    // 9. Accessories (Necklace, Bag, Glasses, Mask)
    if (neckItem) {
        const std::string& mdl = neckItem->modelOverride.empty() ? neckItem->name : neckItem->modelOverride;
        std::string tex = MakeVariantTexName(*neckItem, outfit.slots[OutfitProtocol::SLOT_NECKLACE].colorIdx);
        renderedAny |= RenderLayer("necklace/" + mdl + ".dff", tex, hierarchy, pedFrame, true, true);
    }
    if (bagItem) {
        const std::string& mdl = bagItem->modelOverride.empty() ? bagItem->name : bagItem->modelOverride;
        std::string tex = MakeVariantTexName(*bagItem, outfit.slots[OutfitProtocol::SLOT_BAG].colorIdx);
        renderedAny |= RenderLayer("bag/" + mdl + ".dff", tex, hierarchy, pedFrame, false, true);
    }
    if (glassItem) {
        const std::string& mdl = glassItem->modelOverride.empty() ? glassItem->name : glassItem->modelOverride;
        std::string tex = MakeVariantTexName(*glassItem, outfit.slots[OutfitProtocol::SLOT_GLASSES].colorIdx);
        renderedAny |= RenderLayer("glasses/" + mdl + ".dff", tex, hierarchy, pedFrame, true, true);
    }
    if (maskItem) {
        const std::string& mdl = maskItem->modelOverride.empty() ? maskItem->name : maskItem->modelOverride;
        std::string tex = MakeVariantTexName(*maskItem, outfit.slots[OutfitProtocol::SLOT_MASK].colorIdx);
        renderedAny |= RenderLayer("mask/" + mdl + ".dff", tex, hierarchy, pedFrame, true, true);
    }

    // 10. Hair (rendered LAST with alpha blend + double-sided + Hair Color dye)
    if (hairItem) {
        std::string hairDff = FormatZeroPad2OrRaw(
            isFemale ? "hair/of_hair_girl_" : "hair/of_hair_boy_",
            hairItem->id, ".dff");
        std::string hairTex;
        if (!hairItem->txdOverride.empty()) {
            hairTex = ResolveHairTxdToTdbName(hairItem->txdOverride);
        }
        renderedAny |= RenderLayer(hairDff, hairTex, hierarchy, pedFrame, true, true, outfit.hairColorRGBA, nullptr, true);
    }

    return renderedAny;
}

void COutfitSystem::ClearCaches() {
    for (auto& kv : g_clumpCache) {
        auto& entry = kv.second.first;
        if (entry.atomic && entry.origFrame) {
            RpAtomicSetFrame(entry.atomic, entry.origFrame);
        }
        if (entry.clump) RpClumpDestroy(entry.clump);
    }
    g_clumpCache.clear();
    g_clumpLru.clear();

    for (auto& kv : g_texCache) {
        if (kv.second.first.tex && RwTextureDestroy) {
            RwTextureDestroy(kv.second.first.tex);
        }
    }
    g_texCache.clear();
    g_texLru.clear();

    if (g_headAttachFrame) {
        RwFrameDestroy(g_headAttachFrame);
        g_headAttachFrame = nullptr;
    }
}
