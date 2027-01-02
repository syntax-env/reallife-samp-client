#include "FashionFxSystem.h"
#include "RealLifeProtocols.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "Code/Core/Camera.h"
#include "Code/Core/World.h"
#include "Code/Core/fileMgr.h"
#include "Code/Maths/Vector.h"
#include "Code/Peds/Ped.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Renderer/pointlights.h"
#include "Code/RwStuff/handy.h"
#include "pools/SampWorldPools.h"
#include "RWMBR/SDK/plugin/hanim/rphanim.h"
#include "RWMBR/SDK/src/baimage.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/baraster.h"
#include "RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"

extern void DefinedState();
extern RpHAnimHierarchy *GetAnimHierarchyFromSkinClump(RpClump *pClump);

namespace FashionFxSystem {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

constexpr int kMaxActivePlayers = 64;
constexpr int kMaxRibbonNodes   = 24;
constexpr int kMaxParticles     = 1800;
constexpr int kMaxGroundMarks   = 256;
constexpr int kBatchMaxQuads    = 512;
constexpr float kMaxViewDistSq  = 85.0f * 85.0f;
constexpr float kMaxLightDistSq = 28.0f * 28.0f;
constexpr int kMaxPointLights   = 6;

struct Vec3 {
    float x, y, z;
};

struct Rgb {
    float r, g, b; // 0..1
};

inline float Clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

inline uint8_t FloatToByte(float v) {
    int i = (int)(Clamp01(v) * 255.0f + 0.5f);
    return (uint8_t)(i < 0 ? 0 : (i > 255 ? 255 : i));
}

inline Rgb RgbFromHex(uint32_t hex) {
    return {
        (float)((hex >> 16) & 0xFF) / 255.0f,
        (float)((hex >> 8) & 0xFF) / 255.0f,
        (float)(hex & 0xFF) / 255.0f,
    };
}

inline Rgb LerpRgb(const Rgb &a, const Rgb &b, float t) {
    return {
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
    };
}

inline Rgb HsvToRgb(float h, float s, float v) {
    h = h - floorf(h);
    float f = h * 6.0f;
    int i = (int)f;
    float frac = f - (float)i;
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * frac);
    float t = v * (1.0f - s * (1.0f - frac));
    switch (i % 6) {
        case 0: return {v, t, p};
        case 1: return {q, v, p};
        case 2: return {p, v, t};
        case 3: return {p, q, v};
        case 4: return {t, p, v};
        default: return {v, p, q};
    }
}

uint32_t g_rng = 0x9E3779B9u;
inline uint32_t NextU32() {
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}
inline float Rand01() {
    return (float)(NextU32() & 0x00FFFFFFu) / 16777216.0f;
}
inline float RandRange(float lo, float hi) {
    return lo + (hi - lo) * Rand01();
}

void GetSignaturePalette(Style style, uint32_t pHex, uint32_t sHex, Rgb &outP, Rgb &outS) {
    if (pHex != 0) {
        outP = RgbFromHex(pHex);
        outS = (sHex != 0) ? RgbFromHex(sHex) : Rgb{1.0f, 0.96f, 0.92f};
        return;
    }
    switch (style) {
        case Style::NeonRibbon:
            outP = RgbFromHex(0x00F0FF); // Electric Cyan
            outS = RgbFromHex(0xFF2EDB); // Cyber Magenta
            break;
        case Style::FireFootsteps:
            outP = RgbFromHex(0xFF5A14); // Molten Blaze Orange
            outS = RgbFromHex(0xFFD84D); // Incandescent Gold
            break;
        case Style::IceFootsteps:
            outP = RgbFromHex(0x5EEBFF); // Glacial Cyan
            outS = RgbFromHex(0xD8F8FF); // Diamond Frost White
            break;
        case Style::SakuraFootsteps:
            outP = RgbFromHex(0xFF7EB8); // Cherry Blossom Pink
            outS = RgbFromHex(0xFFE0F0); // Soft Petal Blush
            break;
        case Style::GroundRune:
            outP = RgbFromHex(0xA44DFF); // Arcane Royal Violet
            outS = RgbFromHex(0x38F2FF); // Astral Cyan
            break;
        case Style::RainbowTrail:
            outP = RgbFromHex(0xFF4D88);
            outS = RgbFromHex(0x3DF5FF);
            break;
        case Style::LightningAura:
            outP = RgbFromHex(0x38D9FF); // High-Voltage Electric Blue
            outS = RgbFromHex(0xE0F9FF); // Arc-Flash White-Cyan
            break;
        case Style::ShadowPhantom:
            outP = RgbFromHex(0x7A1FFF); // Abyssal Void Violet
            outS = RgbFromHex(0xFF1A5E); // Phantom Crimson
            break;
        case Style::GoldenVip:
            outP = RgbFromHex(0xFFD447); // Royal Sovereign Gold
            outS = RgbFromHex(0xFFF4B8); // Champagne Starlight
            break;
        case Style::DragonAura:
            outP = RgbFromHex(0xFFAE00); // Super Solar Gold
            outS = RgbFromHex(0xFFF5B8); // White-Hot Core Energy
            break;
        case Style::Butterflies:
            outP = RgbFromHex(0x5EE8FF); // Iridescent Fairy Cyan
            outS = RgbFromHex(0xFF77E9); // Luminous Monarch Pink
            break;
        case Style::CustomJson:
            outP = RgbFromHex(0x66E8FF);
            outS = RgbFromHex(0xFFFFFF);
            break;
        default:
            outP = {1.0f, 1.0f, 1.0f};
            outS = {1.0f, 1.0f, 1.0f};
            break;
    }
}

struct RibbonNode {
    Vec3 pos{};
    float age = 0.0f;
    float maxAge = 0.55f;
    Rgb color{};
};

struct RibbonStrip {
    RibbonNode nodes[kMaxRibbonNodes]{};
    int count = 0; // index 0 = newest, count-1 = oldest
    float sampleAccum = 0.0f;

    void Clear() {
        count = 0;
        sampleAccum = 0.0f;
    }

    void Push(const Vec3 &pos, float maxAge, const Rgb &col) {
        if (count < kMaxRibbonNodes) {
            for (int i = count; i > 0; --i) nodes[i] = nodes[i - 1];
            count++;
        } else {
            for (int i = kMaxRibbonNodes - 1; i > 0; --i) nodes[i] = nodes[i - 1];
        }
        nodes[0] = {pos, 0.0f, maxAge, col};
    }

    void Age(float dt) {
        int write = 0;
        for (int i = 0; i < count; ++i) {
            nodes[i].age += dt;
            if (nodes[i].age < nodes[i].maxAge) {
                if (write != i) nodes[write] = nodes[i];
                write++;
            }
        }
        count = write;
    }
};

enum class ParticleKind : uint8_t {
    Spark = 0,
    Flame = 1,
    Snow  = 2,
    Petal = 3,
    Wisp  = 4,
};

struct Particle {
    bool alive = false;
    ParticleKind kind = ParticleKind::Spark;
    Vec3 pos{};
    Vec3 vel{};
    Rgb color{};
    Rgb colorEnd{};
    float age = 0.0f;
    float maxLife = 1.0f;
    float size = 0.18f;
    float drag = 1.5f;
    float gravity = 0.0f; // positive = downward, negative = upward
    float swayAmp = 0.0f;
    float swayFreq = 0.0f;
    float phase = 0.0f;
    bool twinkle = false;
};

enum class GroundMarkKind : uint8_t {
    FireRing      = 0,
    IceStar       = 1,
    SakuraRing    = 2,
    MiniRune      = 3,
    NeonRing      = 4,
    ShockwaveRing = 5,
    VoidVortex    = 6,
    GoldenCrest   = 7,
    DragonSurge   = 8,
};

struct GroundMark {
    bool alive = false;
    GroundMarkKind kind = GroundMarkKind::FireRing;
    Vec3 pos{};
    float yaw = 0.0f;
    float radius = 0.42f;
    float age = 0.0f;
    float maxLife = 1.35f;
    Rgb primary{};
    Rgb secondary{};
};

struct CustomFxConfig {
    bool loaded = false;
    std::string spriteFile;
    std::string attach = "body"; // "body", "head", "feet", "ground"
    Rgb primary{0.4f, 0.9f, 1.0f};
    Rgb secondary{1.0f, 0.55f, 0.92f};
    float size = 0.22f;
    int count = 10;
    bool orbit = true;
    float orbitRadius = 0.78f;
    float orbitSpeed = 1.6f;
    float riseSpeed = 0.45f;
    float sway = 0.65f;
    bool flap = false;
    bool groundRing = true;
    bool trail = true;
    bool light = true;
    RwRaster *spriteRaster = nullptr;
    bool spriteLoadTried = false;
};

struct PlayerFxSlot {
    bool active = false;
    uint16_t playerId = 0xFFFF; // 0xFFFF = local player
    Style style = Style::None;
    uint32_t primaryHex = 0;
    uint32_t secondaryHex = 0;
    Rgb primary{};
    Rgb secondary{};
    float scale = 1.0f;
    uint8_t flags = 0;
    char customName[48] = {};

    float time = 0.0f;
    bool hasLastPos = false;
    Vec3 lastPos{};
    float distAccum = 0.0f;
    bool nextRightFoot = false;
    float idleAccum = 0.0f;

    // Live cached pose for Render3D
    bool visibleThisFrame = false;
    bool movingThisFrame = false;
    Vec3 groundPos{};
    Vec3 torsoPos{};
    Vec3 headPos{};
    float pedYaw = 0.0f;
    float speed = 0.0f;

    // Smooth dual foot ribbons (+ optional waist/back speed ribbon)
    RibbonStrip leftRibbon;
    RibbonStrip rightRibbon;
    RibbonStrip coreRibbon;
};

PlayerFxSlot g_slots[kMaxActivePlayers];
Particle g_particles[kMaxParticles];
int g_particleCursor = 0;
GroundMark g_marks[kMaxGroundMarks];
int g_markCursor = 0;

RwRaster *g_glowRaster = nullptr;
bool g_glowInitTried = false;
std::unordered_map<std::string, CustomFxConfig> g_customConfigs;
std::unordered_map<std::string, RwRaster *> g_customRasters;

// Sanitize custom FX / sprite filename (prevent path traversal)
std::string SanitizeFxName(const char *raw) {
    if (!raw) return {};
    std::string out;
    for (const char *p = raw; *p && out.size() < 44; ++p) {
        unsigned char c = (unsigned char)*p;
        if (std::isalnum(c) || c == '_' || c == '-' || c == '.') {
            if (c == '.' && !out.empty() && out.back() == '.') continue;
            out.push_back((char)std::tolower(c));
        }
    }
    return out;
}

bool ReadWholeGameFile(const std::string &relPath, std::vector<uint8_t> &out) {
    CFileMgr::SetDir("");
    u_native fd = CFileMgr::OpenFile(relPath.c_str(), "rb");
    if (fd == 0) return false;
    int32 sz = CFileMgr::GetTotalSize(fd);
    if (sz <= 0 || sz > 4 * 1024 * 1024) {
        CFileMgr::CloseFile(fd);
        return false;
    }
    out.resize((size_t)sz);
    int32 got = CFileMgr::ReadBytes(fd, reinterpret_cast<char *>(out.data()), sz);
    CFileMgr::CloseFile(fd);
    return got == sz;
}

RwRaster *CreatePotRasterFromRgba(const uint8_t *rgba, int width, int height) {
    if (!rgba || width <= 0 || height <= 0) return nullptr;
    auto toPotDown = [](int v) -> int {
        int p = 1;
        while ((p << 1) <= v && (p << 1) <= 256) p <<= 1;
        return p;
    };
    int potW = toPotDown(width);
    int potH = toPotDown(height);
    std::vector<uint8_t> resized;
    const uint8_t *src = rgba;
    if (potW != width || potH != height) {
        resized.resize((size_t)potW * (size_t)potH * 4u);
        for (int y = 0; y < potH; ++y) {
            int sy = std::min(height - 1, (y * height) / potH);
            const uint8_t *sRow = rgba + (size_t)sy * (size_t)width * 4u;
            uint8_t *dRow = resized.data() + (size_t)y * (size_t)potW * 4u;
            for (int x = 0; x < potW; ++x) {
                int sx = std::min(width - 1, (x * width) / potW);
                memcpy(dRow + (size_t)x * 4u, sRow + (size_t)sx * 4u, 4);
            }
        }
        src = resized.data();
        width = potW;
        height = potH;
    }
    RwImage *img = RwImageCreate(width, height, 32);
    if (!img) return nullptr;
    if (!RwImageAllocatePixels(img)) {
        RwImageDestroy(img);
        return nullptr;
    }
    for (int y = 0; y < height; ++y) {
        memcpy(img->cpPixels + y * img->stride, src + (size_t)y * (size_t)width * 4u, (size_t)width * 4u);
    }
    RwInt32 w = 0, h = 0, d = 0, flags = 0;
    RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &w, &h, &d, &flags);
    RwRaster *raster = (w == width && h == height) ? RwRasterCreate(w, h, d, flags) : nullptr;
    if (raster) {
        raster = RwRasterSetFromImage(raster, img);
    }
    RwImageDestroy(img);
    return raster;
}

RwRaster *GetOrLoadCustomSprite(const std::string &spriteFile) {
    if (spriteFile.empty()) return nullptr;
    auto it = g_customRasters.find(spriteFile);
    if (it != g_customRasters.end()) return it->second;

    RwRaster *raster = nullptr;
    std::vector<uint8_t> raw;
    if (ReadWholeGameFile("reallife/fx/" + spriteFile, raw)) {
        int w = 0, h = 0;
        std::vector<uint8_t> rgba;
        if (RealLifeProtocols::DecodePngRgba(raw.data(), raw.size(), w, h, rgba)) {
            raster = CreatePotRasterFromRgba(rgba.data(), w, h);
        }
    }
    g_customRasters[spriteFile] = raster;
    return raster;
}

bool JsonFindValuePos(const std::string &json, const char *key, size_t &outValPos) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < json.size() && std::isspace((unsigned char)json[pos])) pos++;
    if (pos >= json.size()) return false;
    outValPos = pos;
    return true;
}

bool JsonReadString(const std::string &json, const char *key, std::string &out) {
    size_t pos = 0;
    if (!JsonFindValuePos(json, key, pos) || json[pos] != '"') return false;
    pos++;
    size_t end = json.find('"', pos);
    if (end == std::string::npos) return false;
    out = json.substr(pos, end - pos);
    return true;
}

bool JsonReadFloat(const std::string &json, const char *key, float &out) {
    size_t pos = 0;
    if (!JsonFindValuePos(json, key, pos)) return false;
    char *endPtr = nullptr;
    float v = strtof(json.c_str() + pos, &endPtr);
    if (endPtr == json.c_str() + pos || !std::isfinite(v)) return false;
    out = v;
    return true;
}

bool JsonReadBool(const std::string &json, const char *key, bool &out) {
    size_t pos = 0;
    if (!JsonFindValuePos(json, key, pos)) return false;
    if (json.compare(pos, 4, "true") == 0) { out = true; return true; }
    if (json.compare(pos, 5, "false") == 0) { out = false; return true; }
    return false;
}

bool ParseHexColorString(const std::string &s, Rgb &out) {
    if (s.empty()) return false;
    const char *p = s.c_str();
    if (*p == '#') p++;
    else if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
    if (!*p) return false;
    uint32_t hex = (uint32_t)strtoul(p, nullptr, 16) & 0x00FFFFFFu;
    out = RgbFromHex(hex);
    return true;
}

const CustomFxConfig *GetOrLoadCustomConfig(const char *rawName) {
    std::string key = SanitizeFxName(rawName);
    if (key.empty()) return nullptr;
    auto it = g_customConfigs.find(key);
    if (it != g_customConfigs.end()) {
        return it->second.loaded ? &it->second : nullptr;
    }

    CustomFxConfig cfg{};
    std::vector<uint8_t> raw;
    std::string path = "reallife/fx/" + key + ".json";
    if (ReadWholeGameFile(path, raw)) {
        std::string json(reinterpret_cast<const char *>(raw.data()), raw.size());
        std::string sVal;
        float fVal = 0.0f;
        bool bVal = false;
        if (JsonReadString(json, "sprite", sVal)) cfg.spriteFile = SanitizeFxName(sVal.c_str());
        if (JsonReadString(json, "attach", sVal)) cfg.attach = sVal;
        if (JsonReadString(json, "color", sVal)) ParseHexColorString(sVal, cfg.primary);
        if (JsonReadString(json, "secondaryColor", sVal)) ParseHexColorString(sVal, cfg.secondary);
        if (JsonReadFloat(json, "size", fVal)) cfg.size = std::max(0.05f, std::min(1.5f, fVal));
        if (JsonReadFloat(json, "count", fVal)) cfg.count = std::max(1, std::min(20, (int)fVal));
        if (JsonReadBool(json, "orbit", bVal)) cfg.orbit = bVal;
        if (JsonReadFloat(json, "orbitRadius", fVal)) cfg.orbitRadius = std::max(0.25f, std::min(2.5f, fVal));
        if (JsonReadFloat(json, "orbitSpeed", fVal)) cfg.orbitSpeed = std::max(0.1f, std::min(8.0f, fVal));
        if (JsonReadFloat(json, "riseSpeed", fVal)) cfg.riseSpeed = std::max(-1.0f, std::min(3.5f, fVal));
        if (JsonReadFloat(json, "sway", fVal)) cfg.sway = std::max(0.0f, std::min(2.0f, fVal));
        if (JsonReadBool(json, "flap", bVal)) cfg.flap = bVal;
        if (JsonReadBool(json, "groundRing", bVal)) cfg.groundRing = bVal;
        if (JsonReadBool(json, "trail", bVal)) cfg.trail = bVal;
        if (JsonReadBool(json, "light", bVal)) cfg.light = bVal;
        cfg.loaded = true;
    }

    auto inserted = g_customConfigs.emplace(key, std::move(cfg));
    return inserted.first->second.loaded ? &inserted.first->second : nullptr;
}

// Procedural 64x64 Gaussian radial glow raster (pure RenderWare, zero external assets)
RwRaster *EnsureGlowRaster() {
    if (g_glowRaster || g_glowInitTried) return g_glowRaster;
    g_glowInitTried = true;

    constexpr int kSize = 64;
    RwImage *img = RwImageCreate(kSize, kSize, 32);
    if (!img) return nullptr;
    RwImageAllocatePixels(img);

    const float half = (float)(kSize - 1) * 0.5f;
    for (int y = 0; y < kSize; ++y) {
        RwUInt8 *row = img->cpPixels + y * img->stride;
        float dy = ((float)y - half) / half;
        for (int x = 0; x < kSize; ++x) {
            float dx = ((float)x - half) / half;
            float r2 = dx * dx + dy * dy;
            float r = sqrtf(r2);

            float alpha = 0.0f;
            if (r < 1.0f) {
                float halo = expf(-r2 * 4.8f);
                float core = expf(-r2 * 22.0f);
                float edgeMask = 1.0f - r;
                edgeMask = edgeMask * edgeMask * (3.0f - 2.0f * edgeMask);
                alpha = Clamp01((halo * 0.70f + core * 0.70f) * (r > 0.75f ? edgeMask * 4.0f : 1.0f));
            }

            row[x * 4 + 0] = 255;
            row[x * 4 + 1] = 255;
            row[x * 4 + 2] = 255;
            row[x * 4 + 3] = FloatToByte(alpha);
        }
    }

    RwInt32 w = 0, h = 0, d = 0, flags = 0;
    RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &w, &h, &d, &flags);
    RwRaster *raster = RwRasterCreate(w, h, d, flags);
    if (raster) {
        raster = RwRasterSetFromImage(raster, img);
    }
    RwImageDestroy(img);
    g_glowRaster = raster;
    return g_glowRaster;
}

Particle *AllocParticle() {
    for (int i = 0; i < kMaxParticles; ++i) {
        int idx = (g_particleCursor + i) % kMaxParticles;
        if (!g_particles[idx].alive) {
            g_particleCursor = (idx + 1) % kMaxParticles;
            g_particles[idx] = Particle{};
            g_particles[idx].alive = true;
            return &g_particles[idx];
        }
    }
    Particle &p = g_particles[g_particleCursor];
    g_particleCursor = (g_particleCursor + 1) % kMaxParticles;
    p = Particle{};
    p.alive = true;
    return &p;
}

GroundMark *AllocGroundMark() {
    for (int i = 0; i < kMaxGroundMarks; ++i) {
        int idx = (g_markCursor + i) % kMaxGroundMarks;
        if (!g_marks[idx].alive) {
            g_markCursor = (idx + 1) % kMaxGroundMarks;
            g_marks[idx] = GroundMark{};
            g_marks[idx].alive = true;
            return &g_marks[idx];
        }
    }
    GroundMark &m = g_marks[g_markCursor];
    g_markCursor = (g_markCursor + 1) % kMaxGroundMarks;
    m = GroundMark{};
    m.alive = true;
    return &m;
}

CPed *ResolvePed(uint16_t playerId) {
    if (playerId == 0xFFFF) {
        return FindPlayerPed(-1);
    }
    return SampWorldPools::GetRemotePlayerPed(playerId);
}

// Extract live left/right ankle, waist, torso & head world positions using RpHAnim bones
bool GetPedTrackPoints(CPed *ped, Vec3 &outLeftFoot, Vec3 &outRightFoot, Vec3 &outWaist,
                       Vec3 &outTorso, Vec3 &outHead, Vec3 &outGround, float &outYaw) {
    if (!ped || !ped->m_pRwObject || !ped->m_nFlags.bIsVisible) return false;
    if (ped->m_nPedFlags.bInVehicle || ped->m_nHealth <= 0.0f) return false;

    const CVector pos = ped->GetPosition();
    const CMatrix &pm = ped->GetMatrix();
    Vec3 right = {pm.xx, pm.yx, pm.zx};
    Vec3 fwd = {pm.xy, pm.yy, pm.zy};
    outYaw = atan2f(fwd.y, fwd.x);

    // Default fallback positions derived from ped transform
    float baseGroundZ = pos.z - 0.96f;
    outLeftFoot  = {pos.x - right.x * 0.16f, pos.y - right.y * 0.16f, baseGroundZ + 0.10f};
    outRightFoot = {pos.x + right.x * 0.16f, pos.y + right.y * 0.16f, baseGroundZ + 0.10f};
    outWaist     = {pos.x - fwd.x * 0.12f, pos.y - fwd.y * 0.12f, pos.z + 0.06f};
    outTorso     = {pos.x, pos.y, pos.z + 0.25f};
    outHead      = {pos.x, pos.y, pos.z + 0.68f};
    outGround    = {pos.x, pos.y, baseGroundZ + 0.035f};

    ped->UpdateRpHAnim();
    RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump((RpClump *)ped->m_pRwObject);
    if (hier) {
        RwMatrix *mats = RpHAnimHierarchyGetMatrixArray(hier);
        if (mats) {
            // GTA:SA bone IDs: Left Foot = 43/44, Right Foot = 53/54, Spine = 2/3, Head = 8/5
            int lIdx = RpHAnimIDGetIndex(hier, 43);
            if (lIdx < 0) lIdx = RpHAnimIDGetIndex(hier, 44);
            int rIdx = RpHAnimIDGetIndex(hier, 53);
            if (rIdx < 0) rIdx = RpHAnimIDGetIndex(hier, 54);
            int sIdx = RpHAnimIDGetIndex(hier, 2);
            int tIdx = RpHAnimIDGetIndex(hier, 3);
            int hIdx = RpHAnimIDGetIndex(hier, 8);
            if (hIdx < 0) hIdx = RpHAnimIDGetIndex(hier, 5);

            if (lIdx >= 0) {
                const RwMatrix &m = mats[lIdx];
                outLeftFoot = {m.pos.x, m.pos.y, m.pos.z};
            }
            if (rIdx >= 0) {
                const RwMatrix &m = mats[rIdx];
                outRightFoot = {m.pos.x, m.pos.y, m.pos.z};
            }
            if (sIdx >= 0) {
                const RwMatrix &m = mats[sIdx];
                outWaist = {m.pos.x - fwd.x * 0.14f, m.pos.y - fwd.y * 0.14f, m.pos.z};
            }
            if (tIdx >= 0) {
                const RwMatrix &m = mats[tIdx];
                outTorso = {m.pos.x, m.pos.y, m.pos.z};
            }
            if (hIdx >= 0) {
                const RwMatrix &m = mats[hIdx];
                outHead = {m.pos.x, m.pos.y, m.pos.z};
            }
            if (lIdx >= 0 && rIdx >= 0) {
                float lowFootZ = std::min(outLeftFoot.z, outRightFoot.z) - 0.06f;
                // Keep ground projection tightly anchored to feet without snapping mid-jump
                if (lowFootZ > pos.z - 1.25f && lowFootZ < pos.z - 0.45f) {
                    outGround.z = lowFootZ + 0.035f;
                }
            }
        }
    }
    return true;
}

void SpawnFootstepBurst(const PlayerFxSlot &slot, const Vec3 &footPos, float groundZ) {
    const float sc = slot.scale;
    Vec3 gPos = {footPos.x, footPos.y, groundZ};

    Rgb pCol = slot.primary;
    Rgb sCol = slot.secondary;
    if (slot.style == Style::RainbowTrail) {
        pCol = HsvToRgb(slot.time * 0.42f, 0.92f, 1.0f);
        sCol = HsvToRgb(slot.time * 0.42f + 0.18f, 0.85f, 1.0f);
    }

    // 1. Stamp a fading ground mark
    GroundMark *m = AllocGroundMark();
    m->pos = gPos;
    m->yaw = slot.pedYaw + RandRange(-0.25f, 0.25f);
    m->primary = pCol;
    m->secondary = sCol;

    switch (slot.style) {
        case Style::FireFootsteps: {
            m->kind = GroundMarkKind::FireRing;
            m->radius = 0.36f * sc;
            m->maxLife = 1.45f;

            // Rising flame tongues + hot embers
            for (int i = 0; i < 9; ++i) {
                Particle *p = AllocParticle();
                p->kind = (i < 4) ? ParticleKind::Flame : ParticleKind::Spark;
                float a = RandRange(0.0f, kTwoPi);
                float r = RandRange(0.03f, 0.22f * sc);
                p->pos = {gPos.x + cosf(a) * r, gPos.y + sinf(a) * r, gPos.z + 0.04f};
                p->vel = {cosf(a) * RandRange(0.2f, 0.85f), sinf(a) * RandRange(0.2f, 0.85f), RandRange(0.85f, 2.15f)};
                p->color = (i < 4) ? sCol : pCol;
                p->colorEnd = Rgb{0.85f, 0.14f, 0.02f};
                p->maxLife = RandRange(0.38f, 0.82f);
                p->size = ((i < 4) ? RandRange(0.18f, 0.30f) : RandRange(0.07f, 0.13f)) * sc;
                p->drag = 1.6f;
                p->gravity = (i < 4) ? -0.9f : 1.1f;
                p->swayAmp = 0.35f;
                p->swayFreq = RandRange(6.0f, 11.0f);
                p->phase = RandRange(0.0f, kTwoPi);
                p->twinkle = (i >= 4);
            }
            break;
        }
        case Style::IceFootsteps: {
            m->kind = GroundMarkKind::IceStar;
            m->radius = 0.44f * sc;
            m->maxLife = 1.80f;

            // Sublimating frost mist + diamond ice crystals
            for (int i = 0; i < 8; ++i) {
                Particle *p = AllocParticle();
                p->kind = ParticleKind::Snow;
                float a = RandRange(0.0f, kTwoPi);
                float r = RandRange(0.04f, 0.28f * sc);
                p->pos = {gPos.x + cosf(a) * r, gPos.y + sinf(a) * r, gPos.z + 0.06f};
                p->vel = {cosf(a) * RandRange(0.25f, 0.90f), sinf(a) * RandRange(0.25f, 0.90f), RandRange(0.35f, 1.05f)};
                p->color = (i % 2 == 0) ? sCol : pCol;
                p->colorEnd = pCol;
                p->maxLife = RandRange(0.55f, 1.15f);
                p->size = ((i < 3) ? RandRange(0.20f, 0.32f) : RandRange(0.07f, 0.14f)) * sc;
                p->drag = 2.2f;
                p->gravity = 0.25f;
                p->swayAmp = 0.28f;
                p->swayFreq = RandRange(3.0f, 6.0f);
                p->phase = RandRange(0.0f, kTwoPi);
                p->twinkle = true;
            }
            break;
        }
        case Style::SakuraFootsteps: {
            m->kind = GroundMarkKind::SakuraRing;
            m->radius = 0.40f * sc;
            m->maxLife = 1.60f;

            // Fluttering cherry blossom petals
            for (int i = 0; i < 8; ++i) {
                Particle *p = AllocParticle();
                p->kind = ParticleKind::Petal;
                float a = RandRange(0.0f, kTwoPi);
                float r = RandRange(0.04f, 0.24f * sc);
                p->pos = {gPos.x + cosf(a) * r, gPos.y + sinf(a) * r, gPos.z + RandRange(0.05f, 0.22f)};
                p->vel = {cosf(a) * RandRange(0.35f, 1.05f) + 0.28f, sinf(a) * RandRange(0.35f, 1.05f) + 0.15f, RandRange(0.65f, 1.45f)};
                p->color = (i % 3 == 0) ? sCol : pCol;
                p->colorEnd = sCol;
                p->maxLife = RandRange(0.95f, 1.75f);
                p->size = RandRange(0.11f, 0.19f) * sc;
                p->drag = 1.35f;
                p->gravity = 0.42f;
                p->swayAmp = 0.65f;
                p->swayFreq = RandRange(3.5f, 6.5f);
                p->phase = RandRange(0.0f, kTwoPi);
                p->twinkle = (i % 2 == 0);
            }
            break;
        }
        case Style::GroundRune: {
            m->kind = GroundMarkKind::MiniRune;
            m->radius = 0.48f * sc;
            m->maxLife = 1.35f;

            for (int i = 0; i < 5; ++i) {
                Particle *p = AllocParticle();
                p->kind = ParticleKind::Wisp;
                float a = RandRange(0.0f, kTwoPi);
                float r = RandRange(0.15f, 0.45f * sc);
                p->pos = {gPos.x + cosf(a) * r, gPos.y + sinf(a) * r, gPos.z + 0.05f};
                p->vel = {0.0f, 0.0f, RandRange(0.85f, 1.65f)};
                p->color = (i % 2 == 0) ? pCol : sCol;
                p->colorEnd = sCol;
                p->maxLife = RandRange(0.55f, 0.95f);
                p->size = RandRange(0.09f, 0.16f) * sc;
                p->drag = 0.8f;
                p->gravity = -0.35f;
                p->swayAmp = 0.25f;
                p->swayFreq = 4.5f;
                p->phase = RandRange(0.0f, kTwoPi);
                p->twinkle = true;
            }
            break;
        }
        case Style::LightningAura: {
            m->kind = GroundMarkKind::ShockwaveRing;
            m->radius = 0.50f * sc;
            m->maxLife = 0.85f;

            for (int i = 0; i < 9; ++i) {
                Particle *p = AllocParticle();
                p->kind = ParticleKind::Spark;
                float a = RandRange(0.0f, kTwoPi);
                p->pos = {gPos.x + cosf(a) * 0.14f * sc, gPos.y + sinf(a) * 0.14f * sc, gPos.z + 0.08f};
                p->vel = {cosf(a) * RandRange(0.9f, 2.3f), sinf(a) * RandRange(0.9f, 2.3f), RandRange(0.6f, 1.9f)};
                p->color = (i % 3 == 0) ? sCol : pCol;
                p->colorEnd = pCol;
                p->maxLife = RandRange(0.22f, 0.48f);
                p->size = RandRange(0.08f, 0.16f) * sc;
                p->drag = 3.2f;
                p->gravity = 1.6f;
                p->twinkle = true;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            break;
        }
        case Style::ShadowPhantom: {
            m->kind = GroundMarkKind::VoidVortex;
            m->radius = 0.46f * sc;
            m->maxLife = 1.50f;

            for (int i = 0; i < 8; ++i) {
                Particle *p = AllocParticle();
                p->kind = ParticleKind::Wisp;
                float a = RandRange(0.0f, kTwoPi);
                float r = RandRange(0.06f, 0.30f * sc);
                p->pos = {gPos.x + cosf(a) * r, gPos.y + sinf(a) * r, gPos.z + RandRange(0.06f, 0.25f)};
                p->vel = {-sinf(a) * 0.55f, cosf(a) * 0.55f, RandRange(0.55f, 1.35f)};
                p->color = (i % 3 == 0) ? sCol : pCol;
                p->colorEnd = Rgb{0.18f, 0.02f, 0.32f};
                p->maxLife = RandRange(0.70f, 1.25f);
                p->size = RandRange(0.14f, 0.26f) * sc;
                p->drag = 1.4f;
                p->gravity = -0.25f;
                p->swayAmp = 0.40f;
                p->swayFreq = RandRange(4.0f, 7.0f);
                p->phase = RandRange(0.0f, kTwoPi);
                p->twinkle = (i % 2 == 0);
            }
            break;
        }
        case Style::GoldenVip: {
            m->kind = GroundMarkKind::GoldenCrest;
            m->radius = 0.44f * sc;
            m->maxLife = 1.55f;

            for (int i = 0; i < 8; ++i) {
                Particle *p = AllocParticle();
                p->kind = ParticleKind::Spark;
                float a = RandRange(0.0f, kTwoPi);
                float r = RandRange(0.05f, 0.26f * sc);
                p->pos = {gPos.x + cosf(a) * r, gPos.y + sinf(a) * r, gPos.z + 0.06f};
                p->vel = {cosf(a) * RandRange(0.18f, 0.65f), sinf(a) * RandRange(0.18f, 0.65f), RandRange(0.65f, 1.55f)};
                p->color = (i % 2 == 0) ? sCol : pCol;
                p->colorEnd = pCol;
                p->maxLife = RandRange(0.65f, 1.25f);
                p->size = RandRange(0.09f, 0.16f) * sc;
                p->drag = 1.3f;
                p->gravity = -0.15f;
                p->swayAmp = 0.22f;
                p->swayFreq = 4.0f;
                p->phase = RandRange(0.0f, kTwoPi);
                p->twinkle = true;
            }
            break;
        }
        case Style::DragonAura: {
            m->kind = GroundMarkKind::DragonSurge;
            m->radius = 0.58f * sc;
            m->maxLife = 0.90f;

            for (int i = 0; i < 10; ++i) {
                Particle *p = AllocParticle();
                p->kind = (i < 4) ? ParticleKind::Flame : ParticleKind::Spark;
                float a = RandRange(0.0f, kTwoPi);
                float r = RandRange(0.08f, 0.34f * sc);
                p->pos = {gPos.x + cosf(a) * r, gPos.y + sinf(a) * r, gPos.z + 0.06f};
                p->vel = {cosf(a) * RandRange(0.45f, 1.35f), sinf(a) * RandRange(0.45f, 1.35f), RandRange(1.8f, 3.6f)};
                p->color = (i % 2 == 0) ? sCol : pCol;
                p->colorEnd = pCol;
                p->maxLife = RandRange(0.32f, 0.68f);
                p->size = ((i < 4) ? RandRange(0.18f, 0.30f) : RandRange(0.08f, 0.15f)) * sc;
                p->drag = 1.5f;
                p->gravity = -1.4f;
                p->swayAmp = 0.25f;
                p->swayFreq = 9.0f;
                p->phase = RandRange(0.0f, kTwoPi);
                p->twinkle = true;
            }
            break;
        }
        case Style::Butterflies: {
            m->kind = GroundMarkKind::SakuraRing;
            m->radius = 0.38f * sc;
            m->maxLife = 1.45f;

            for (int i = 0; i < 6; ++i) {
                Particle *p = AllocParticle();
                p->kind = ParticleKind::Spark;
                float a = RandRange(0.0f, kTwoPi);
                float r = RandRange(0.05f, 0.24f * sc);
                p->pos = {gPos.x + cosf(a) * r, gPos.y + sinf(a) * r, gPos.z + RandRange(0.06f, 0.28f)};
                p->vel = {cosf(a) * RandRange(0.25f, 0.80f), sinf(a) * RandRange(0.25f, 0.80f), RandRange(0.55f, 1.30f)};
                p->color = (i % 2 == 0) ? pCol : sCol;
                p->colorEnd = sCol;
                p->maxLife = RandRange(0.70f, 1.30f);
                p->size = RandRange(0.08f, 0.14f) * sc;
                p->drag = 1.5f;
                p->gravity = 0.15f;
                p->swayAmp = 0.45f;
                p->swayFreq = RandRange(3.5f, 6.0f);
                p->phase = RandRange(0.0f, kTwoPi);
                p->twinkle = true;
            }
            break;
        }
        case Style::CustomJson: {
            const CustomFxConfig *cfg = GetOrLoadCustomConfig(slot.customName);
            m->kind = GroundMarkKind::NeonRing;
            m->radius = 0.36f * sc;
            m->maxLife = 1.10f;
            if (cfg) {
                m->primary = cfg->primary;
                m->secondary = cfg->secondary;
            }
            for (int i = 0; i < 5; ++i) {
                Particle *p = AllocParticle();
                p->kind = ParticleKind::Spark;
                float a = RandRange(0.0f, kTwoPi);
                p->pos = {gPos.x + cosf(a) * 0.14f * sc, gPos.y + sinf(a) * 0.14f * sc, gPos.z + 0.08f};
                p->vel = {cosf(a) * RandRange(0.25f, 0.8f), sinf(a) * RandRange(0.25f, 0.8f), RandRange(0.4f, 1.1f)};
                p->color = cfg ? cfg->primary : pCol;
                p->colorEnd = cfg ? cfg->secondary : sCol;
                p->maxLife = RandRange(0.50f, 0.95f);
                p->size = (cfg ? cfg->size * 0.45f : 0.10f) * sc;
                p->drag = 1.5f;
                p->gravity = 0.25f;
                p->twinkle = true;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            break;
        }
        case Style::NeonRibbon:
        case Style::RainbowTrail:
        default: {
            m->kind = GroundMarkKind::NeonRing;
            m->radius = 0.34f * sc;
            m->maxLife = 0.95f;

            for (int i = 0; i < 5; ++i) {
                Particle *p = AllocParticle();
                p->kind = ParticleKind::Spark;
                float a = RandRange(0.0f, kTwoPi);
                p->pos = {gPos.x + cosf(a) * 0.10f, gPos.y + sinf(a) * 0.10f, gPos.z + 0.08f};
                p->vel = {cosf(a) * RandRange(0.4f, 1.1f), sinf(a) * RandRange(0.4f, 1.1f), RandRange(0.4f, 1.2f)};
                p->color = (i % 2 == 0) ? pCol : sCol;
                p->colorEnd = sCol;
                p->maxLife = RandRange(0.35f, 0.72f);
                p->size = RandRange(0.08f, 0.14f) * sc;
                p->drag = 2.0f;
                p->gravity = 0.6f;
                p->twinkle = true;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            break;
        }
    }
}

void SpawnIdleAmbient(const PlayerFxSlot &slot) {
    const float sc = slot.scale;
    const Vec3 &g = slot.groundPos;
    Rgb pCol = slot.primary;
    Rgb sCol = slot.secondary;
    if (slot.style == Style::RainbowTrail) {
        pCol = HsvToRgb(slot.time * 0.42f, 0.92f, 1.0f);
        sCol = HsvToRgb(slot.time * 0.42f + 0.25f, 0.85f, 1.0f);
    }

    Particle *p = AllocParticle();
    float a = RandRange(0.0f, kTwoPi);
    float rad = (slot.style == Style::GroundRune ? RandRange(0.65f, 1.10f) : RandRange(0.20f, 0.55f)) * sc;
    p->pos = {g.x + cosf(a) * rad, g.y + sinf(a) * rad, g.z + RandRange(0.03f, 0.20f)};

    switch (slot.style) {
        case Style::FireFootsteps:
            p->kind = ParticleKind::Flame;
            p->vel = {cosf(a) * 0.15f, sinf(a) * 0.15f, RandRange(0.75f, 1.45f)};
            p->color = sCol;
            p->colorEnd = pCol;
            p->maxLife = RandRange(0.55f, 0.95f);
            p->size = RandRange(0.11f, 0.19f) * sc;
            p->gravity = -0.45f;
            p->swayAmp = 0.30f;
            p->swayFreq = 6.5f;
            break;
        case Style::IceFootsteps:
            p->kind = ParticleKind::Snow;
            p->vel = {cosf(a) * 0.18f, sinf(a) * 0.18f, RandRange(0.25f, 0.65f)};
            p->color = sCol;
            p->colorEnd = pCol;
            p->maxLife = RandRange(0.80f, 1.35f);
            p->size = RandRange(0.08f, 0.15f) * sc;
            p->gravity = 0.12f;
            p->swayAmp = 0.22f;
            p->swayFreq = 3.5f;
            p->twinkle = true;
            break;
        case Style::SakuraFootsteps:
            p->kind = ParticleKind::Petal;
            p->vel = {0.25f + cosf(a) * 0.25f, 0.12f + sinf(a) * 0.25f, RandRange(0.45f, 0.95f)};
            p->color = (Rand01() < 0.35f) ? sCol : pCol;
            p->colorEnd = sCol;
            p->maxLife = RandRange(1.1f, 1.85f);
            p->size = RandRange(0.11f, 0.17f) * sc;
            p->gravity = 0.25f;
            p->swayAmp = 0.55f;
            p->swayFreq = 4.2f;
            p->twinkle = true;
            break;
        case Style::GroundRune:
            p->kind = ParticleKind::Wisp;
            p->vel = {0.0f, 0.0f, RandRange(0.85f, 1.55f)};
            p->color = (Rand01() < 0.5f) ? pCol : sCol;
            p->colorEnd = sCol;
            p->maxLife = RandRange(0.75f, 1.25f);
            p->size = RandRange(0.10f, 0.18f) * sc;
            p->gravity = -0.25f;
            p->swayAmp = 0.22f;
            p->swayFreq = 5.0f;
            p->twinkle = true;
            break;
        case Style::LightningAura:
            p->kind = ParticleKind::Spark;
            p->pos = {slot.torsoPos.x + cosf(a) * 0.42f * sc, slot.torsoPos.y + sinf(a) * 0.42f * sc,
                      slot.torsoPos.z + RandRange(-0.55f, 0.48f) * sc};
            p->vel = {cosf(a) * RandRange(0.6f, 1.6f), sinf(a) * RandRange(0.6f, 1.6f), RandRange(-0.4f, 1.2f)};
            p->color = (Rand01() < 0.45f) ? sCol : pCol;
            p->colorEnd = pCol;
            p->maxLife = RandRange(0.18f, 0.42f);
            p->size = RandRange(0.08f, 0.15f) * sc;
            p->gravity = 0.8f;
            p->twinkle = true;
            break;
        case Style::ShadowPhantom:
            p->kind = ParticleKind::Wisp;
            p->pos = {slot.torsoPos.x + cosf(a) * 0.50f * sc, slot.torsoPos.y + sinf(a) * 0.50f * sc,
                      g.z + RandRange(0.15f, 1.35f) * sc};
            p->vel = {-sinf(a) * 0.45f, cosf(a) * 0.45f, RandRange(0.35f, 0.95f)};
            p->color = (Rand01() < 0.35f) ? sCol : pCol;
            p->colorEnd = Rgb{0.18f, 0.02f, 0.32f};
            p->maxLife = RandRange(0.85f, 1.45f);
            p->size = RandRange(0.15f, 0.27f) * sc;
            p->gravity = -0.18f;
            p->swayAmp = 0.38f;
            p->swayFreq = 4.6f;
            p->twinkle = true;
            break;
        case Style::GoldenVip:
            p->kind = ParticleKind::Spark;
            p->pos = {g.x + cosf(a) * RandRange(0.28f, 0.72f) * sc,
                      g.y + sinf(a) * RandRange(0.28f, 0.72f) * sc,
                      g.z + RandRange(0.10f, 1.65f) * sc};
            p->vel = {cosf(a) * 0.12f, sinf(a) * 0.12f, RandRange(0.40f, 0.95f)};
            p->color = (Rand01() < 0.50f) ? sCol : pCol;
            p->colorEnd = pCol;
            p->maxLife = RandRange(0.80f, 1.45f);
            p->size = RandRange(0.09f, 0.16f) * sc;
            p->gravity = -0.12f;
            p->swayAmp = 0.18f;
            p->swayFreq = 3.2f;
            p->twinkle = true;
            break;
        case Style::DragonAura:
            p->kind = (Rand01() < 0.45f) ? ParticleKind::Flame : ParticleKind::Spark;
            p->pos = {g.x + cosf(a) * RandRange(0.30f, 0.72f) * sc,
                      g.y + sinf(a) * RandRange(0.30f, 0.72f) * sc,
                      g.z + RandRange(0.05f, 0.65f) * sc};
            p->vel = {cosf(a) * 0.22f, sinf(a) * 0.22f, RandRange(2.0f, 3.8f)};
            p->color = (Rand01() < 0.45f) ? sCol : pCol;
            p->colorEnd = pCol;
            p->maxLife = RandRange(0.38f, 0.75f);
            p->size = RandRange(0.11f, 0.22f) * sc;
            p->gravity = -1.6f;
            p->swayAmp = 0.24f;
            p->swayFreq = 9.5f;
            p->twinkle = true;
            break;
        case Style::Butterflies:
            p->kind = ParticleKind::Spark;
            p->pos = {slot.torsoPos.x + cosf(a) * RandRange(0.45f, 0.95f) * sc,
                      slot.torsoPos.y + sinf(a) * RandRange(0.45f, 0.95f) * sc,
                      g.z + RandRange(0.25f, 1.75f) * sc};
            p->vel = {-sinf(a) * 0.35f, cosf(a) * 0.35f, RandRange(-0.15f, 0.45f)};
            p->color = (Rand01() < 0.5f) ? pCol : sCol;
            p->colorEnd = Rgb{1.0f, 0.96f, 0.80f};
            p->maxLife = RandRange(0.75f, 1.40f);
            p->size = RandRange(0.06f, 0.12f) * sc;
            p->gravity = 0.12f;
            p->swayAmp = 0.35f;
            p->swayFreq = 4.2f;
            p->twinkle = true;
            break;
        case Style::CustomJson: {
            const CustomFxConfig *cfg = GetOrLoadCustomConfig(slot.customName);
            p->kind = ParticleKind::Spark;
            float baseZ = (cfg && cfg->attach == "head") ? slot.headPos.z : (cfg && cfg->attach == "feet") ? g.z + 0.12f : g.z + RandRange(0.20f, 1.50f) * sc;
            p->pos = {g.x + cosf(a) * RandRange(0.28f, cfg ? cfg->orbitRadius : 0.72f) * sc,
                      g.y + sinf(a) * RandRange(0.28f, cfg ? cfg->orbitRadius : 0.72f) * sc,
                      baseZ};
            p->vel = {cosf(a) * 0.18f, sinf(a) * 0.18f, cfg ? cfg->riseSpeed : 0.45f};
            p->color = cfg ? cfg->primary : pCol;
            p->colorEnd = cfg ? cfg->secondary : sCol;
            p->maxLife = RandRange(0.75f, 1.35f);
            p->size = (cfg ? cfg->size * 0.48f : 0.10f) * sc;
            p->gravity = 0.10f;
            p->swayAmp = cfg ? cfg->sway * 0.45f : 0.30f;
            p->swayFreq = 4.0f;
            p->twinkle = true;
            break;
        }
        case Style::NeonRibbon:
        case Style::RainbowTrail:
        default:
            p->kind = ParticleKind::Spark;
            p->vel = {cosf(a) * 0.22f, sinf(a) * 0.22f, RandRange(0.45f, 1.05f)};
            p->color = pCol;
            p->colorEnd = sCol;
            p->maxLife = RandRange(0.55f, 0.95f);
            p->size = RandRange(0.08f, 0.14f) * sc;
            p->gravity = 0.15f;
            p->twinkle = true;
            break;
    }
    p->drag = 1.1f;
    p->phase = RandRange(0.0f, kTwoPi);
}

// Batched RwIm3D quad renderer (additive blending, 100% pure RenderWare)
struct QuadBatch {
    RwIm3DVertex verts[kBatchMaxQuads * 4];
    RwImVertexIndex indices[kBatchMaxQuads * 6];
    int quadCount = 0;

    void Flush() {
        if (quadCount <= 0) return;
        if (RwIm3DTransform(verts, quadCount * 4, nullptr,
                            rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA | rwIM3D_VERTEXUV)) {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, indices, quadCount * 6);
            RwIm3DEnd();
        }
        quadCount = 0;
    }

    void PushQuad(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2, const Vec3 &p3,
                  uint8_t r0, uint8_t g0, uint8_t b0, uint8_t a0,
                  uint8_t r1, uint8_t g1, uint8_t b1, uint8_t a1) {
        if (quadCount >= kBatchMaxQuads) Flush();
        const int vBase = quadCount * 4;
        const int iBase = quadCount * 6;

        RwIm3DVertexSetPos(&verts[vBase + 0], p0.x, p0.y, p0.z);
        RwIm3DVertexSetRGBA(&verts[vBase + 0], r0, g0, b0, a0);
        RwIm3DVertexSetU(&verts[vBase + 0], 0.0f);
        RwIm3DVertexSetV(&verts[vBase + 0], 0.0f);

        RwIm3DVertexSetPos(&verts[vBase + 1], p1.x, p1.y, p1.z);
        RwIm3DVertexSetRGBA(&verts[vBase + 1], r0, g0, b0, a0);
        RwIm3DVertexSetU(&verts[vBase + 1], 1.0f);
        RwIm3DVertexSetV(&verts[vBase + 1], 0.0f);

        RwIm3DVertexSetPos(&verts[vBase + 2], p2.x, p2.y, p2.z);
        RwIm3DVertexSetRGBA(&verts[vBase + 2], r1, g1, b1, a1);
        RwIm3DVertexSetU(&verts[vBase + 2], 1.0f);
        RwIm3DVertexSetV(&verts[vBase + 2], 1.0f);

        RwIm3DVertexSetPos(&verts[vBase + 3], p3.x, p3.y, p3.z);
        RwIm3DVertexSetRGBA(&verts[vBase + 3], r1, g1, b1, a1);
        RwIm3DVertexSetU(&verts[vBase + 3], 0.0f);
        RwIm3DVertexSetV(&verts[vBase + 3], 1.0f);

        indices[iBase + 0] = (RwImVertexIndex)(vBase + 0);
        indices[iBase + 1] = (RwImVertexIndex)(vBase + 1);
        indices[iBase + 2] = (RwImVertexIndex)(vBase + 2);
        indices[iBase + 3] = (RwImVertexIndex)(vBase + 0);
        indices[iBase + 4] = (RwImVertexIndex)(vBase + 2);
        indices[iBase + 5] = (RwImVertexIndex)(vBase + 3);
        quadCount++;
    }
};

QuadBatch g_batch;

// Push a flat horizontal glowing line segment on the XY plane (width = radial thickness)
void PushFlatSegment(const Vec3 &a, const Vec3 &b, float halfWidth,
                     uint8_t r, uint8_t g, uint8_t bl, uint8_t al) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.0005f) return;
    float nx = (-dy / len) * halfWidth;
    float ny = (dx / len) * halfWidth;
    Vec3 p0 = {a.x - nx, a.y - ny, a.z};
    Vec3 p1 = {a.x + nx, a.y + ny, a.z};
    Vec3 p2 = {b.x + nx, b.y + ny, b.z};
    Vec3 p3 = {b.x - nx, b.y - ny, b.z};
    g_batch.PushQuad(p0, p1, p2, p3, r, g, bl, al, r, g, bl, al);
}

void PushFlatRing(const Vec3 &center, float radius, float thickness, int segments,
                  float rotOffset, uint8_t r, uint8_t g, uint8_t b, uint8_t a, bool dashed = false) {
    float innerR = std::max(0.01f, radius - thickness * 0.5f);
    float outerR = radius + thickness * 0.5f;
    for (int i = 0; i < segments; ++i) {
        if (dashed && (i & 1)) continue;
        float a0 = rotOffset + (kTwoPi * (float)i) / (float)segments;
        float a1 = rotOffset + (kTwoPi * (float)(i + 1)) / (float)segments;
        float c0 = cosf(a0), s0 = sinf(a0);
        float c1 = cosf(a1), s1 = sinf(a1);
        Vec3 p0 = {center.x + c0 * innerR, center.y + s0 * innerR, center.z};
        Vec3 p1 = {center.x + c0 * outerR, center.y + s0 * outerR, center.z};
        Vec3 p2 = {center.x + c1 * outerR, center.y + s1 * outerR, center.z};
        Vec3 p3 = {center.x + c1 * innerR, center.y + s1 * innerR, center.z};
        g_batch.PushQuad(p0, p1, p2, p3, r, g, b, a, r, g, b, a);
    }
}

void PushFlatPolygon(const Vec3 &center, float radius, float halfWidth, int sides,
                     float rotOffset, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    for (int i = 0; i < sides; ++i) {
        float a0 = rotOffset + (kTwoPi * (float)i) / (float)sides;
        float a1 = rotOffset + (kTwoPi * (float)(i + 1)) / (float)sides;
        Vec3 p0 = {center.x + cosf(a0) * radius, center.y + sinf(a0) * radius, center.z};
        Vec3 p1 = {center.x + cosf(a1) * radius, center.y + sinf(a1) * radius, center.z};
        PushFlatSegment(p0, p1, halfWidth, r, g, b, a);
    }
}

void PushFlatGlowDisc(const Vec3 &center, float radius, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    Vec3 p0 = {center.x - radius, center.y - radius, center.z};
    Vec3 p1 = {center.x + radius, center.y - radius, center.z};
    Vec3 p2 = {center.x + radius, center.y + radius, center.z};
    Vec3 p3 = {center.x - radius, center.y + radius, center.z};
    g_batch.PushQuad(p0, p1, p2, p3, r, g, b, a, r, g, b, a);
}

void RenderRibbonStrip(const RibbonStrip &strip, float baseWidth, const Vec3 &camPos, bool drawCore) {
    if (strip.count < 2) return;
    for (int i = 0; i < strip.count - 1; ++i) {
        const RibbonNode &a = strip.nodes[i];
        const RibbonNode &b = strip.nodes[i + 1];

        Vec3 seg = {b.pos.x - a.pos.x, b.pos.y - a.pos.y, b.pos.z - a.pos.z};
        float segLen = sqrtf(seg.x * seg.x + seg.y * seg.y + seg.z * seg.z);
        if (segLen < 0.004f || segLen > 4.0f) continue;

        Vec3 view = {a.pos.x - camPos.x, a.pos.y - camPos.y, a.pos.z - camPos.z};
        Vec3 side = {
            seg.y * view.z - seg.z * view.y,
            seg.z * view.x - seg.x * view.z,
            seg.x * view.y - seg.y * view.x,
        };
        float sLen = sqrtf(side.x * side.x + side.y * side.y + side.z * side.z);
        if (sLen < 0.0001f) continue;
        side.x /= sLen; side.y /= sLen; side.z /= sLen;

        float lifeA = Clamp01(1.0f - a.age / a.maxAge);
        float lifeB = Clamp01(1.0f - b.age / b.maxAge);
        float taperA = 1.0f - (float)i / (float)(strip.count - 1);
        float taperB = 1.0f - (float)(i + 1) / (float)(strip.count - 1);
        float fA = lifeA * taperA;
        float fB = lifeB * taperB;

        float wA = baseWidth * (0.25f + 0.75f * fA);
        float wB = baseWidth * (0.25f + 0.75f * fB);

        Vec3 q0 = {a.pos.x - side.x * wA, a.pos.y - side.y * wA, a.pos.z - side.z * wA};
        Vec3 q1 = {a.pos.x + side.x * wA, a.pos.y + side.y * wA, a.pos.z + side.z * wA};
        Vec3 q2 = {b.pos.x + side.x * wB, b.pos.y + side.y * wB, b.pos.z + side.z * wB};
        Vec3 q3 = {b.pos.x - side.x * wB, b.pos.y - side.y * wB, b.pos.z - side.z * wB};

        g_batch.PushQuad(q0, q1, q2, q3,
                         FloatToByte(a.color.r), FloatToByte(a.color.g), FloatToByte(a.color.b), FloatToByte(fA * 0.85f),
                         FloatToByte(b.color.r), FloatToByte(b.color.g), FloatToByte(b.color.b), FloatToByte(fB * 0.85f));

        if (drawCore) {
            float cwA = wA * 0.36f;
            float cwB = wB * 0.36f;
            Vec3 c0 = {a.pos.x - side.x * cwA, a.pos.y - side.y * cwA, a.pos.z - side.z * cwA};
            Vec3 c1 = {a.pos.x + side.x * cwA, a.pos.y + side.y * cwA, a.pos.z + side.z * cwA};
            Vec3 c2 = {b.pos.x + side.x * cwB, b.pos.y + side.y * cwB, b.pos.z + side.z * cwB};
            Vec3 c3 = {b.pos.x - side.x * cwB, b.pos.y - side.y * cwB, b.pos.z - side.z * cwB};
            g_batch.PushQuad(c0, c1, c2, c3,
                             255, 255, 255, FloatToByte(fA * 0.72f),
                             255, 255, 255, FloatToByte(fB * 0.72f));
        }
    }
}

void RenderGroundRuneCircle(const PlayerFxSlot &slot) {
    const float sc = slot.scale;
    const Vec3 &c = slot.groundPos;
    const float t = slot.time;
    const float pulse = 0.86f + 0.14f * sinf(t * 3.4f);

    const uint8_t pr = FloatToByte(slot.primary.r);
    const uint8_t pg = FloatToByte(slot.primary.g);
    const uint8_t pb = FloatToByte(slot.primary.b);
    const uint8_t sr = FloatToByte(slot.secondary.r);
    const uint8_t sg = FloatToByte(slot.secondary.g);
    const uint8_t sb = FloatToByte(slot.secondary.b);

    // 1. Soft center aura glow
    PushFlatGlowDisc(c, 1.38f * sc * (0.95f + 0.05f * pulse), pr, pg, pb, FloatToByte(0.32f * pulse));

    // 2. Outer solid magic ring + counter-rotating dashed rune ring
    PushFlatRing(c, 1.18f * sc, 0.085f * sc, 36, t * 0.55f, pr, pg, pb, FloatToByte(0.88f * pulse), false);
    PushFlatRing(c, 1.04f * sc, 0.075f * sc, 24, -t * 0.90f, sr, sg, sb, FloatToByte(0.80f * pulse), true);

    // 3. Rotating dual-triangle Arcane Hexagram (Star of Magic)
    const float hexR = 0.98f * sc;
    PushFlatPolygon(c, hexR, 0.032f * sc, 3, t * 0.65f, sr, sg, sb, FloatToByte(0.78f * pulse));
    PushFlatPolygon(c, hexR, 0.032f * sc, 3, t * 0.65f + kPi / 3.0f, pr, pg, pb, FloatToByte(0.78f * pulse));

    // 4. Inner sanctum ring
    PushFlatRing(c, 0.52f * sc, 0.055f * sc, 24, -t * 1.2f, sr, sg, sb, FloatToByte(0.85f * pulse), false);

    // 5. 6 glowing perimeter rune nodes
    for (int i = 0; i < 6; ++i) {
        float ang = t * 0.65f + (kTwoPi * (float)i) / 6.0f;
        Vec3 nodePos = {c.x + cosf(ang) * hexR, c.y + sinf(ang) * hexR, c.z + 0.01f};
        PushFlatGlowDisc(nodePos, 0.16f * sc, 255, 255, 255, FloatToByte(0.75f * pulse));
    }
}

// Camera-facing 3D glowing beam segment between two arbitrary 3D points
void Push3DBeamSegment(const Vec3 &a, const Vec3 &b, float halfWidth, const Vec3 &camPos,
                       uint8_t r, uint8_t g, uint8_t bl, uint8_t al) {
    Vec3 seg = {b.x - a.x, b.y - a.y, b.z - a.z};
    float segLen = sqrtf(seg.x * seg.x + seg.y * seg.y + seg.z * seg.z);
    if (segLen < 0.002f) return;
    Vec3 view = {a.x - camPos.x, a.y - camPos.y, a.z - camPos.z};
    Vec3 side = {
        seg.y * view.z - seg.z * view.y,
        seg.z * view.x - seg.x * view.z,
        seg.x * view.y - seg.y * view.x,
    };
    float sLen = sqrtf(side.x * side.x + side.y * side.y + side.z * side.z);
    if (sLen < 0.0001f) return;
    side.x = (side.x / sLen) * halfWidth;
    side.y = (side.y / sLen) * halfWidth;
    side.z = (side.z / sLen) * halfWidth;
    Vec3 q0 = {a.x - side.x, a.y - side.y, a.z - side.z};
    Vec3 q1 = {a.x + side.x, a.y + side.y, a.z + side.z};
    Vec3 q2 = {b.x + side.x, b.y + side.y, b.z + side.z};
    Vec3 q3 = {b.x - side.x, b.y - side.y, b.z - side.z};
    g_batch.PushQuad(q0, q1, q2, q3, r, g, bl, al, r, g, bl, al);
}

// Deterministic hash for snappy crackling lightning jitter
inline float HashSigned(uint32_t seed) {
    seed ^= seed >> 16;
    seed *= 0x7FEB352Du;
    seed ^= seed >> 15;
    seed *= 0x846CA68Bu;
    seed ^= seed >> 16;
    return ((float)(seed & 0xFFFFu) / 32767.5f) - 1.0f;
}

void Push3DLightningBolt(const Vec3 &start, const Vec3 &end, int segs, float jitter,
                         float width, uint32_t seed, const Vec3 &camPos,
                         const Rgb &outerCol, const Rgb &coreCol, float alpha) {
    Vec3 prev = start;
    const uint8_t pr = FloatToByte(outerCol.r);
    const uint8_t pg = FloatToByte(outerCol.g);
    const uint8_t pb = FloatToByte(outerCol.b);
    const uint8_t sr = FloatToByte(coreCol.r);
    const uint8_t sg = FloatToByte(coreCol.g);
    const uint8_t sb = FloatToByte(coreCol.b);
    const uint8_t aOuter = FloatToByte(alpha * 0.82f);
    const uint8_t aCore  = FloatToByte(alpha);

    for (int s = 1; s <= segs; ++s) {
        float u = (float)s / (float)segs;
        Vec3 cur = {
            start.x + (end.x - start.x) * u,
            start.y + (end.y - start.y) * u,
            start.z + (end.z - start.z) * u,
        };
        if (s < segs) {
            float env = sinf(u * kPi);
            cur.x += HashSigned(seed + (uint32_t)s * 31u + 1u) * jitter * env;
            cur.y += HashSigned(seed + (uint32_t)s * 31u + 7u) * jitter * env;
            cur.z += HashSigned(seed + (uint32_t)s * 31u + 19u) * jitter * env;
        }
        Push3DBeamSegment(prev, cur, width, camPos, pr, pg, pb, aOuter);
        Push3DBeamSegment(prev, cur, width * 0.36f, camPos, sr, sg, sb, aCore);
        prev = cur;
    }
}

void RenderLightningAura(const PlayerFxSlot &slot, const Vec3 &camPos) {
    const float sc = slot.scale;
    const float t = slot.time;
    // Snap lightning geometry ~14 times/sec for crisp electric crackle
    const uint32_t tick = (uint32_t)(t * 14.0f);
    const uint8_t pr = FloatToByte(slot.primary.r);
    const uint8_t pg = FloatToByte(slot.primary.g);
    const uint8_t pb = FloatToByte(slot.primary.b);

    // Subtle electric charge ring under feet
    float pulse = 0.72f + 0.28f * sinf(t * 21.0f);
    PushFlatRing(slot.groundPos, 0.72f * sc, 0.055f * sc, 24, t * 2.2f, pr, pg, pb, FloatToByte(0.55f * pulse), true);

    // 5 dynamic 3D electric arcs wrapping around the character's body (ankles -> torso -> shoulders -> head)
    for (int b = 0; b < 5; ++b) {
        uint32_t seed = tick * 197u + (uint32_t)b * 7919u + (uint32_t)slot.playerId * 13u;
        float a0 = HashSigned(seed + 3u) * kPi;
        float a1 = a0 + 0.9f + HashSigned(seed + 9u) * 0.9f;
        float r0 = (0.34f + 0.24f * fabsf(HashSigned(seed + 17u))) * sc;
        float r1 = (0.34f + 0.24f * fabsf(HashSigned(seed + 23u))) * sc;

        float zLow  = slot.groundPos.z + (0.08f + 0.55f * fabsf(HashSigned(seed + 29u))) * sc;
        float zHigh = slot.torsoPos.z  + (0.10f + 0.55f * fabsf(HashSigned(seed + 37u))) * sc;

        Vec3 pStart = {slot.torsoPos.x + cosf(a0) * r0, slot.torsoPos.y + sinf(a0) * r0, zLow};
        Vec3 pEnd   = {slot.torsoPos.x + cosf(a1) * r1, slot.torsoPos.y + sinf(a1) * r1, zHigh};
        float boltAlpha = (b == 4) ? 0.65f : 0.92f;
        Push3DLightningBolt(pStart, pEnd, 6, 0.22f * sc, 0.048f * sc, seed, camPos,
                            slot.primary, slot.secondary, boltAlpha);
    }
}

void RenderShadowPhantom(const PlayerFxSlot &slot, const Vec3 &camPos,
                         const Vec3 &camRight, const Vec3 &camUp) {
    const float sc = slot.scale;
    const float t = slot.time;
    const uint8_t pr = FloatToByte(slot.primary.r);
    const uint8_t pg = FloatToByte(slot.primary.g);
    const uint8_t pb = FloatToByte(slot.primary.b);
    const uint8_t sr = FloatToByte(slot.secondary.r);
    const uint8_t sg = FloatToByte(slot.secondary.g);
    const uint8_t sb = FloatToByte(slot.secondary.b);

    // Swirling abyssal shadow vortex under feet
    float pulse = 0.80f + 0.20f * sinf(t * 4.2f);
    PushFlatGlowDisc(slot.groundPos, 1.05f * sc, pr, pg, pb, FloatToByte(0.32f * pulse));
    PushFlatRing(slot.groundPos, 0.88f * sc, 0.075f * sc, 24, -t * 1.4f, pr, pg, pb, FloatToByte(0.75f * pulse), true);
    PushFlatRing(slot.groundPos, 0.54f * sc, 0.055f * sc, 18, t * 2.1f, sr, sg, sb, FloatToByte(0.68f * pulse), true);

    // 4 orbiting phantom wisps spiraling around torso & shoulders
    for (int i = 0; i < 4; ++i) {
        float ang = t * (i % 2 == 0 ? 2.4f : -1.9f) + (kTwoPi * (float)i) / 4.0f;
        float rad = (0.58f + 0.14f * sinf(t * 3.1f + (float)i)) * sc;
        float zOff = sinf(t * 2.7f + (float)i * 1.57f) * 0.36f * sc;
        Vec3 orb = {
            slot.torsoPos.x + cosf(ang) * rad,
            slot.torsoPos.y + sinf(ang) * rad,
            slot.torsoPos.z + zOff,
        };
        float rOrb = 0.22f * sc;
        const Vec3 rx = {camRight.x * rOrb, camRight.y * rOrb, camRight.z * rOrb};
        const Vec3 uy = {camUp.x * rOrb, camUp.y * rOrb, camUp.z * rOrb};
        Vec3 p0 = {orb.x - rx.x - uy.x, orb.y - rx.y - uy.y, orb.z - rx.z - uy.z};
        Vec3 p1 = {orb.x + rx.x - uy.x, orb.y + rx.y - uy.y, orb.z + rx.z - uy.z};
        Vec3 p2 = {orb.x + rx.x + uy.x, orb.y + rx.y + uy.y, orb.z + rx.z + uy.z};
        Vec3 p3 = {orb.x - rx.x + uy.x, orb.y - rx.y + uy.y, orb.z - rx.z + uy.z};
        bool isCrimson = (i % 2 == 1);
        g_batch.PushQuad(p0, p1, p2, p3,
                         isCrimson ? sr : pr, isCrimson ? sg : pg, isCrimson ? sb : pb, 210,
                         isCrimson ? sr : pr, isCrimson ? sg : pg, isCrimson ? sb : pb, 210);

        // Short trailing arc behind each orbiting phantom orb
        float prevAng = ang - (i % 2 == 0 ? 0.55f : -0.55f);
        Vec3 tail = {
            slot.torsoPos.x + cosf(prevAng) * rad,
            slot.torsoPos.y + sinf(prevAng) * rad,
            slot.torsoPos.z + sinf(t * 2.7f - 0.35f + (float)i * 1.57f) * 0.36f * sc,
        };
        Push3DBeamSegment(orb, tail, 0.065f * sc, camPos,
                          isCrimson ? sr : pr, isCrimson ? sg : pg, isCrimson ? sb : pb, 165);
    }
}

void RenderGoldenVipCrown(const PlayerFxSlot &slot, const Vec3 &camPos,
                          const Vec3 &camRight, const Vec3 &camUp) {
    const float sc = slot.scale;
    const float t = slot.time;
    const float bob = sinf(t * 3.0f) * 0.035f * sc;
    const Vec3 crownCenter = {slot.headPos.x, slot.headPos.y, slot.headPos.z + 0.30f * sc + bob};

    const uint8_t pr = FloatToByte(slot.primary.r);
    const uint8_t pg = FloatToByte(slot.primary.g);
    const uint8_t pb = FloatToByte(slot.primary.b);
    const uint8_t sr = FloatToByte(slot.secondary.r);
    const uint8_t sg = FloatToByte(slot.secondary.g);
    const uint8_t sb = FloatToByte(slot.secondary.b);

    // 1. Floating Golden Royal Halo Band
    const float crownR = 0.24f * sc;
    const int segs = 20;
    for (int i = 0; i < segs; ++i) {
        float a0 = t * 1.1f + (kTwoPi * (float)i) / (float)segs;
        float a1 = t * 1.1f + (kTwoPi * (float)(i + 1)) / (float)segs;
        Vec3 p0 = {crownCenter.x + cosf(a0) * crownR, crownCenter.y + sinf(a0) * crownR, crownCenter.z};
        Vec3 p1 = {crownCenter.x + cosf(a1) * crownR, crownCenter.y + sinf(a1) * crownR, crownCenter.z};
        Push3DBeamSegment(p0, p1, 0.030f * sc, camPos, pr, pg, pb, 225);
        Push3DBeamSegment(p0, p1, 0.013f * sc, camPos, sr, sg, sb, 235);
    }

    // 2. 5 Royal Crown Peaks + Shimmering Starlight Jewels at the tips
    const int peaks = 5;
    for (int i = 0; i < peaks; ++i) {
        float aMid = t * 1.1f + (kTwoPi * (float)i) / (float)peaks;
        float aL = aMid - (kPi / (float)peaks) * 0.72f;
        float aR = aMid + (kPi / (float)peaks) * 0.72f;
        Vec3 baseL = {crownCenter.x + cosf(aL) * crownR, crownCenter.y + sinf(aL) * crownR, crownCenter.z};
        Vec3 baseR = {crownCenter.x + cosf(aR) * crownR, crownCenter.y + sinf(aR) * crownR, crownCenter.z};
        Vec3 tip   = {crownCenter.x + cosf(aMid) * (crownR * 1.08f),
                      crownCenter.y + sinf(aMid) * (crownR * 1.08f),
                      crownCenter.z + 0.14f * sc};

        Push3DBeamSegment(baseL, tip, 0.024f * sc, camPos, pr, pg, pb, 220);
        Push3DBeamSegment(baseR, tip, 0.024f * sc, camPos, pr, pg, pb, 220);

        // Glowing jewel billboard at each crown tip
        float jRad = (0.065f + 0.015f * sinf(t * 7.0f + (float)i * 1.2f)) * sc;
        const Vec3 rx = {camRight.x * jRad, camRight.y * jRad, camRight.z * jRad};
        const Vec3 uy = {camUp.x * jRad, camUp.y * jRad, camUp.z * jRad};
        Vec3 q0 = {tip.x - rx.x - uy.x, tip.y - rx.y - uy.y, tip.z - rx.z - uy.z};
        Vec3 q1 = {tip.x + rx.x - uy.x, tip.y + rx.y - uy.y, tip.z + rx.z - uy.z};
        Vec3 q2 = {tip.x + rx.x + uy.x, tip.y + rx.y + uy.y, tip.z + rx.z + uy.z};
        Vec3 q3 = {tip.x - rx.x + uy.x, tip.y - rx.y + uy.y, tip.z - rx.z + uy.z};
        g_batch.PushQuad(q0, q1, q2, q3, 255, 250, 220, 240, 255, 250, 220, 240);
    }

    // 3. Soft royal gold aura ring on the ground
    float pulse = 0.85f + 0.15f * sinf(t * 2.8f);
    PushFlatRing(slot.groundPos, 0.78f * sc, 0.060f * sc, 28, t * 0.6f, pr, pg, pb, FloatToByte(0.65f * pulse), false);
    PushFlatGlowDisc(slot.groundPos, 0.90f * sc, pr, pg, pb, FloatToByte(0.22f * pulse));
}

void RenderDragonAura(const PlayerFxSlot &slot, const Vec3 &camPos) {
    const float sc = slot.scale;
    const float t = slot.time;
    const Vec3 &g = slot.groundPos;
    const float totalH = std::max(1.65f, (slot.headPos.z - g.z) + 0.58f) * sc;

    const uint8_t pr = FloatToByte(slot.primary.r);
    const uint8_t pg = FloatToByte(slot.primary.g);
    const uint8_t pb = FloatToByte(slot.primary.b);
    const uint8_t sr = FloatToByte(slot.secondary.r);
    const uint8_t sg = FloatToByte(slot.secondary.g);
    const uint8_t sb = FloatToByte(slot.secondary.b);

    // 1. Pulsing Ground Wind-Pressure Shockwave Rings (2 staggered expanding waves)
    const float basePulse = 0.82f + 0.18f * sinf(t * 14.0f);
    PushFlatGlowDisc(g, 1.32f * sc, pr, pg, pb, FloatToByte(0.36f * basePulse));
    PushFlatRing(g, 0.88f * sc, 0.095f * sc, 32, t * 2.4f, pr, pg, pb, FloatToByte(0.85f * basePulse), false);
    for (int w = 0; w < 2; ++w) {
        float phase = fmodf(t * 1.45f + (float)w * 0.5f, 1.0f);
        float waveR = (0.58f + phase * 1.12f) * sc;
        float waveA = (1.0f - phase) * (1.0f - phase) * 0.82f;
        PushFlatRing(g, waveR, (0.10f * (1.0f - 0.5f * phase)) * sc, 28,
                     t * (w == 0 ? 1.8f : -1.8f),
                     w == 0 ? pr : sr, w == 0 ? pg : sg, w == 0 ? pb : sb,
                     FloatToByte(waveA), false);
    }

    // 2. 10 Roaring Vertical Energy Flame Columns enveloping the body
    const int flameCount = 10;
    const int flameSegs = 4;
    for (int f = 0; f < flameCount; ++f) {
        float baseAng = (kTwoPi * (float)f) / (float)flameCount + t * 0.55f;
        float fPhase = (float)f * 1.37f;
        float flameH = totalH * (0.76f + 0.24f * sinf(t * 8.5f + fPhase));
        float baseR = (0.48f + 0.12f * sinf(t * 6.0f + fPhase)) * sc;

        Vec3 prev{};
        for (int s = 0; s <= flameSegs; ++s) {
            float u = (float)s / (float)flameSegs;
            // Taper inward above shoulders like a blazing Super Saiyan flame shell
            float radEnv = (u < 0.55f) ? (1.0f + 0.18f * sinf(u * kPi)) : (1.08f - 0.62f * ((u - 0.55f) / 0.45f));
            float sway = sinf(t * 11.0f - u * 4.2f + fPhase) * 0.11f * u * sc;
            float ang = baseAng + sway * 1.4f;
            float r = baseR * radEnv;
            Vec3 cur = {
                slot.torsoPos.x + cosf(ang) * r,
                slot.torsoPos.y + sinf(ang) * r,
                g.z + 0.04f + u * flameH,
            };
            if (s > 0) {
                float fade = sinf(u * kPi);
                float wOuter = (0.19f * (1.0f - 0.55f * u)) * sc;
                float wCore  = wOuter * 0.40f;
                Push3DBeamSegment(prev, cur, wOuter, camPos, pr, pg, pb, FloatToByte(0.68f * fade * basePulse));
                Push3DBeamSegment(prev, cur, wCore,  camPos, sr, sg, sb, FloatToByte(0.86f * fade * basePulse));
            }
            prev = cur;
        }
    }

    // 3. Dual 3D Spiraling Dragon Energy Helices coiling rapidly upward around the character
    const int helixSteps = 18;
    for (int h = 0; h < 2; ++h) {
        float hOff = (h == 0) ? 0.0f : kPi;
        Vec3 prev{};
        for (int s = 0; s <= helixSteps; ++s) {
            float u = (float)s / (float)helixSteps;
            float ang = hOff + t * 5.2f + u * kTwoPi * 1.65f;
            float rad = (0.72f - 0.24f * u + 0.06f * sinf(t * 9.0f + u * 6.0f)) * sc;
            Vec3 cur = {
                slot.torsoPos.x + cosf(ang) * rad,
                slot.torsoPos.y + sinf(ang) * rad,
                g.z + 0.06f + u * (totalH * 1.05f),
            };
            if (s > 0) {
                float env = sinf(u * kPi);
                float w = (0.085f * (0.45f + 0.55f * env)) * sc;
                Push3DBeamSegment(prev, cur, w, camPos,
                                  h == 0 ? pr : sr, h == 0 ? pg : sg, h == 0 ? pb : sb,
                                  FloatToByte(0.82f * env));
                Push3DBeamSegment(prev, cur, w * 0.38f, camPos,
                                  255, 255, 255, FloatToByte(0.76f * env));
            }
            prev = cur;
        }
    }
}

// Render a single 3D animated flapping butterfly oriented along its velocity vector `fwd`
void Push3DFlappingButterfly(const Vec3 &pos, const Vec3 &fwdIn, float wingSpan, float flapAngle,
                             const Rgb &wingOuter, const Rgb &wingInner, uint8_t alpha) {
    // Build local orthonormal frame (fwd, right, up)
    float fLen = sqrtf(fwdIn.x * fwdIn.x + fwdIn.y * fwdIn.y + fwdIn.z * fwdIn.z);
    Vec3 fwd = (fLen > 0.001f) ? Vec3{fwdIn.x / fLen, fwdIn.y / fLen, fwdIn.z / fLen} : Vec3{1.0f, 0.0f, 0.0f};
    Vec3 worldUp = {0.0f, 0.0f, 1.0f};
    Vec3 right = {
        fwd.y * worldUp.z - fwd.z * worldUp.y,
        fwd.z * worldUp.x - fwd.x * worldUp.z,
        fwd.x * worldUp.y - fwd.y * worldUp.x,
    };
    float rLen = sqrtf(right.x * right.x + right.y * right.y + right.z * right.z);
    if (rLen > 0.001f) { right.x /= rLen; right.y /= rLen; right.z /= rLen; }
    else { right = {0.0f, 1.0f, 0.0f}; }
    Vec3 up = {
        right.y * fwd.z - right.z * fwd.y,
        right.z * fwd.x - right.x * fwd.z,
        right.x * fwd.y - right.y * fwd.x,
    };

    const float cFlap = cosf(flapAngle);
    const float sFlap = sinf(flapAngle);

    // Wing directions for left (-1) and right (+1)
    const uint8_t orR = FloatToByte(wingOuter.r), orG = FloatToByte(wingOuter.g), orB = FloatToByte(wingOuter.b);
    const uint8_t inR = FloatToByte(wingInner.r), inG = FloatToByte(wingInner.g), inB = FloatToByte(wingInner.b);

    for (int side = -1; side <= 1; side += 2) {
        float sgn = (float)side;
        Vec3 wOut = {
            right.x * (sgn * cFlap) + up.x * sFlap,
            right.y * (sgn * cFlap) + up.y * sFlap,
            right.z * (sgn * cFlap) + up.z * sFlap,
        };

        // Forewing (larger upper wing swept slightly forward)
        Vec3 fRoot0 = {pos.x + fwd.x * (0.14f * wingSpan), pos.y + fwd.y * (0.14f * wingSpan), pos.z + fwd.z * (0.14f * wingSpan)};
        Vec3 fRoot1 = {pos.x - fwd.x * (0.18f * wingSpan), pos.y - fwd.y * (0.18f * wingSpan), pos.z - fwd.z * (0.18f * wingSpan)};
        Vec3 fTip0  = {
            pos.x + fwd.x * (0.62f * wingSpan) + wOut.x * (1.05f * wingSpan),
            pos.y + fwd.y * (0.62f * wingSpan) + wOut.y * (1.05f * wingSpan),
            pos.z + fwd.z * (0.62f * wingSpan) + wOut.z * (1.05f * wingSpan),
        };
        Vec3 fTip1  = {
            pos.x - fwd.x * (0.12f * wingSpan) + wOut.x * (0.85f * wingSpan),
            pos.y - fwd.y * (0.12f * wingSpan) + wOut.y * (0.85f * wingSpan),
            pos.z - fwd.z * (0.12f * wingSpan) + wOut.z * (0.85f * wingSpan),
        };
        g_batch.PushQuad(fRoot0, fTip0, fTip1, fRoot1, inR, inG, inB, alpha, orR, orG, orB, alpha);

        // Hindwing (delicate rounded lower wing swept backward)
        Vec3 hRoot0 = fRoot1;
        Vec3 hRoot1 = {pos.x - fwd.x * (0.52f * wingSpan), pos.y - fwd.y * (0.52f * wingSpan), pos.z - fwd.z * (0.52f * wingSpan)};
        Vec3 hTip0  = {
            pos.x - fwd.x * (0.16f * wingSpan) + wOut.x * (0.72f * wingSpan),
            pos.y - fwd.y * (0.16f * wingSpan) + wOut.y * (0.72f * wingSpan),
            pos.z - fwd.z * (0.16f * wingSpan) + wOut.z * (0.72f * wingSpan),
        };
        Vec3 hTip1  = {
            pos.x - fwd.x * (0.68f * wingSpan) + wOut.x * (0.48f * wingSpan),
            pos.y - fwd.y * (0.68f * wingSpan) + wOut.y * (0.48f * wingSpan),
            pos.z - fwd.z * (0.68f * wingSpan) + wOut.z * (0.48f * wingSpan),
        };
        g_batch.PushQuad(hRoot0, hTip0, hTip1, hRoot1, inR, inG, inB, (uint8_t)(alpha * 0.88f), orR, orG, orB, (uint8_t)(alpha * 0.85f));
    }
}

void RenderButterfliesAura(const PlayerFxSlot &slot, const Vec3 &camPos,
                           const Vec3 &camRight, const Vec3 &camUp,
                           int countOverride = 12, float radiusOverride = 0.0f,
                           float speedOverride = 0.0f, float sizeOverride = 0.0f,
                           bool drawGroundRing = true) {
    const float sc = slot.scale;
    const float t = slot.time;
    const Vec3 &g = slot.groundPos;
    const float prF = slot.primary.r, pgF = slot.primary.g, pbF = slot.primary.b;

    // 1. Delicate glowing fairy ring on the ground
    if (drawGroundRing) {
        float pulse = 0.82f + 0.18f * sinf(t * 2.6f);
        PushFlatRing(g, 0.82f * sc, 0.055f * sc, 28, t * 0.55f,
                     FloatToByte(prF), FloatToByte(pgF), FloatToByte(pbF), FloatToByte(0.55f * pulse), false);
        PushFlatGlowDisc(g, 0.92f * sc, FloatToByte(prF), FloatToByte(pgF), FloatToByte(pbF), FloatToByte(0.18f * pulse));
    }

    // 2. Orbiting 3D Flapping Butterflies circling all around the body (knees -> torso -> head)
    const int nButterflies = std::max(1, std::min(20, countOverride));
    const float baseRad = (radiusOverride > 0.01f) ? radiusOverride : 0.82f;
    const float baseSpd = (speedOverride > 0.01f) ? speedOverride : 1.55f;
    const float baseSpan = (sizeOverride > 0.01f) ? sizeOverride : 0.19f;

    for (int i = 0; i < nButterflies; ++i) {
        float fi = (float)i;
        float dir = (i % 3 == 0) ? -1.0f : 1.0f;
        float spd = baseSpd * (0.72f + 0.45f * fmodf(fi * 0.37f, 1.0f)) * dir;
        float phase = fi * 2.39996f; // golden-angle distribution around the player
        float ang = t * spd + phase;

        // Organic radial breathing + vertical figure-8 bobbing from waist to above shoulders
        float rad = (baseRad * (0.68f + 0.44f * fmodf(fi * 0.53f, 1.0f)) + 0.14f * sinf(t * 2.3f + phase)) * sc;
        float zBase = 0.30f + 1.38f * fmodf(fi * 0.29f + 0.17f, 1.0f);
        float zBob = 0.24f * sinf(t * 1.9f + phase * 1.3f);

        Vec3 bPos = {
            slot.torsoPos.x + cosf(ang) * rad,
            slot.torsoPos.y + sinf(ang) * rad,
            g.z + (zBase + zBob) * sc,
        };

        // Velocity tangent so each butterfly faces its flight direction naturally
        Vec3 bFwd = {
            -sinf(ang) * rad * spd,
             cosf(ang) * rad * spd,
             0.24f * 1.9f * cosf(t * 1.9f + phase * 1.3f) * sc,
        };

        // Crisp rapid wing flap with slight pause at top/bottom
        float flapSpeed = 16.0f + 5.0f * fmodf(fi * 0.41f, 1.0f);
        float flapAngle = 0.15f + sinf(t * flapSpeed + phase) * 0.92f;
        float span = baseSpan * (0.82f + 0.36f * fmodf(fi * 0.61f, 1.0f)) * sc;

        // Iridescent color mix between primary, secondary, and soft gold shimmer
        float colorMix = 0.5f + 0.5f * sinf(fi * 1.7f + t * 0.9f);
        Rgb outerCol = LerpRgb(slot.primary, slot.secondary, colorMix);
        Rgb innerCol = LerpRgb(outerCol, Rgb{1.0f, 0.98f, 0.90f}, 0.55f);

        Push3DFlappingButterfly(bPos, bFwd, span, flapAngle, outerCol, innerCol, 232);

        // Soft glowing fairy-halo around each butterfly's body
        float hRad = span * 0.72f;
        const Vec3 rx = {camRight.x * hRad, camRight.y * hRad, camRight.z * hRad};
        const Vec3 uy = {camUp.x * hRad, camUp.y * hRad, camUp.z * hRad};
        Vec3 q0 = {bPos.x - rx.x - uy.x, bPos.y - rx.y - uy.y, bPos.z - rx.z - uy.z};
        Vec3 q1 = {bPos.x + rx.x - uy.x, bPos.y + rx.y - uy.y, bPos.z + rx.z - uy.z};
        Vec3 q2 = {bPos.x + rx.x + uy.x, bPos.y + rx.y + uy.y, bPos.z + rx.z + uy.z};
        Vec3 q3 = {bPos.x - rx.x + uy.x, bPos.y - rx.y + uy.y, bPos.z - rx.z + uy.z};
        g_batch.PushQuad(q0, q1, q2, q3,
                         FloatToByte(outerCol.r), FloatToByte(outerCol.g), FloatToByte(outerCol.b), 125,
                         FloatToByte(outerCol.r), FloatToByte(outerCol.g), FloatToByte(outerCol.b), 125);
    }
}

void RenderGroundMark(const GroundMark &m) {
    float u = Clamp01(m.age / m.maxLife);
    float fade = (u < 0.12f) ? (u / 0.12f) : Clamp01(1.0f - (u - 0.12f) / 0.88f);
    fade *= fade;
    if (fade < 0.015f) return;

    const uint8_t pr = FloatToByte(m.primary.r);
    const uint8_t pg = FloatToByte(m.primary.g);
    const uint8_t pb = FloatToByte(m.primary.b);
    const uint8_t sr = FloatToByte(m.secondary.r);
    const uint8_t sg = FloatToByte(m.secondary.g);
    const uint8_t sb = FloatToByte(m.secondary.b);

    switch (m.kind) {
        case GroundMarkKind::FireRing: {
            float rad = m.radius * (0.72f + 0.52f * u);
            PushFlatGlowDisc(m.pos, rad * 1.15f, pr, pg, pb, FloatToByte(fade * 0.52f));
            PushFlatRing(m.pos, rad, 0.08f, 18, m.yaw, sr, sg, sb, FloatToByte(fade * 0.88f), false);
            break;
        }
        case GroundMarkKind::IceStar: {
            float rad = m.radius * (0.85f + 0.28f * u);
            PushFlatGlowDisc(m.pos, rad * 0.95f, pr, pg, pb, FloatToByte(fade * 0.38f));
            PushFlatRing(m.pos, rad, 0.055f, 6, m.yaw, sr, sg, sb, FloatToByte(fade * 0.85f), false);
            // 6-point crystal star spokes
            for (int k = 0; k < 3; ++k) {
                float a = m.yaw + (kPi * (float)k) / 3.0f;
                Vec3 pA = {m.pos.x - cosf(a) * rad, m.pos.y - sinf(a) * rad, m.pos.z};
                Vec3 pB = {m.pos.x + cosf(a) * rad, m.pos.y + sinf(a) * rad, m.pos.z};
                PushFlatSegment(pA, pB, 0.026f, sr, sg, sb, FloatToByte(fade * 0.88f));
            }
            break;
        }
        case GroundMarkKind::SakuraRing: {
            float rad = m.radius * (0.65f + 0.60f * u);
            PushFlatGlowDisc(m.pos, rad * 0.90f, pr, pg, pb, FloatToByte(fade * 0.42f));
            PushFlatRing(m.pos, rad, 0.065f, 15, m.yaw + u * 0.8f, sr, sg, sb, FloatToByte(fade * 0.82f), false);
            // 5-petal blossom dots around ring
            for (int k = 0; k < 5; ++k) {
                float a = m.yaw + u * 0.8f + (kTwoPi * (float)k) / 5.0f;
                Vec3 pet = {m.pos.x + cosf(a) * rad * 0.78f, m.pos.y + sinf(a) * rad * 0.78f, m.pos.z + 0.005f};
                PushFlatGlowDisc(pet, 0.11f, pr, pg, pb, FloatToByte(fade * 0.82f));
            }
            break;
        }
        case GroundMarkKind::MiniRune: {
            float rad = m.radius * (0.85f + 0.25f * u);
            PushFlatRing(m.pos, rad, 0.055f, 16, m.yaw + u * 1.4f, pr, pg, pb, FloatToByte(fade * 0.78f), true);
            PushFlatPolygon(m.pos, rad * 0.82f, 0.022f, 3, m.yaw - u * 1.2f, sr, sg, sb, FloatToByte(fade * 0.75f));
            break;
        }
        case GroundMarkKind::ShockwaveRing: {
            float rad = m.radius * (0.45f + 1.05f * u);
            PushFlatRing(m.pos, rad, 0.085f, 20, m.yaw + u * 2.0f, pr, pg, pb, FloatToByte(fade * 0.92f), false);
            PushFlatRing(m.pos, rad * 0.68f, 0.045f, 12, m.yaw - u * 3.0f, sr, sg, sb, FloatToByte(fade * 0.85f), true);
            break;
        }
        case GroundMarkKind::VoidVortex: {
            float rad = m.radius * (0.75f + 0.45f * u);
            PushFlatGlowDisc(m.pos, rad * 0.95f, pr, pg, pb, FloatToByte(fade * 0.44f));
            PushFlatRing(m.pos, rad, 0.075f, 18, m.yaw - u * 2.4f, pr, pg, pb, FloatToByte(fade * 0.82f), true);
            PushFlatRing(m.pos, rad * 0.62f, 0.050f, 14, m.yaw + u * 3.1f, sr, sg, sb, FloatToByte(fade * 0.76f), true);
            break;
        }
        case GroundMarkKind::GoldenCrest: {
            float rad = m.radius * (0.70f + 0.55f * u);
            PushFlatGlowDisc(m.pos, rad * 0.85f, pr, pg, pb, FloatToByte(fade * 0.36f));
            PushFlatRing(m.pos, rad, 0.070f, 24, m.yaw + u * 0.7f, pr, pg, pb, FloatToByte(fade * 0.88f), false);
            PushFlatPolygon(m.pos, rad * 0.78f, 0.024f, 4, m.yaw + u * 0.9f, sr, sg, sb, FloatToByte(fade * 0.80f));
            break;
        }
        case GroundMarkKind::DragonSurge: {
            float rad = m.radius * (0.48f + 1.15f * u);
            PushFlatGlowDisc(m.pos, rad * 0.82f, pr, pg, pb, FloatToByte(fade * 0.45f));
            PushFlatRing(m.pos, rad, 0.095f, 22, m.yaw + u * 1.8f, pr, pg, pb, FloatToByte(fade * 0.92f), false);
            PushFlatRing(m.pos, rad * 0.65f, 0.055f, 16, m.yaw - u * 2.4f, sr, sg, sb, FloatToByte(fade * 0.85f), true);
            break;
        }
        case GroundMarkKind::NeonRing:
        default: {
            float rad = m.radius * (0.60f + 0.70f * u);
            PushFlatRing(m.pos, rad, 0.065f, 18, m.yaw, pr, pg, pb, FloatToByte(fade * 0.85f), false);
            PushFlatGlowDisc(m.pos, rad * 0.55f, sr, sg, sb, FloatToByte(fade * 0.35f));
            break;
        }
    }
}

PlayerFxSlot *FindOrAllocSlot(uint16_t playerId, bool allocateIfMissing) {
    PlayerFxSlot *freeSlot = nullptr;
    for (int i = 0; i < kMaxActivePlayers; ++i) {
        if (g_slots[i].active && g_slots[i].playerId == playerId) {
            return &g_slots[i];
        }
        if (!g_slots[i].active && !freeSlot) {
            freeSlot = &g_slots[i];
        }
    }
    if (allocateIfMissing && freeSlot) {
        *freeSlot = PlayerFxSlot{};
        freeSlot->active = true;
        freeSlot->playerId = playerId;
        return freeSlot;
    }
    return nullptr;
}

} // namespace

void SetPlayerFx(uint16_t playerId, Style style, uint32_t primaryRgb, uint32_t secondaryRgb, float scale, uint8_t flags) {
    if (style == Style::None) {
        ClearPlayerFx(playerId);
        return;
    }
    if (!std::isfinite(scale) || scale < 0.4f || scale > 2.5f) scale = 1.0f;

    PlayerFxSlot *slot = FindOrAllocSlot(playerId, true);
    if (!slot) return;

    bool styleChanged = (slot->style != style);
    slot->style = style;
    slot->primaryHex = primaryRgb & 0x00FFFFFFu;
    slot->secondaryHex = secondaryRgb & 0x00FFFFFFu;
    GetSignaturePalette(style, slot->primaryHex, slot->secondaryHex, slot->primary, slot->secondary);
    slot->scale = scale;
    slot->flags = flags;
    slot->customName[0] = '\0';
    if (styleChanged) {
        slot->leftRibbon.Clear();
        slot->rightRibbon.Clear();
        slot->coreRibbon.Clear();
        slot->distAccum = 0.0f;
    }
}

void SetPlayerCustomFxName(uint16_t playerId, const char *fxName) {
    std::string clean = SanitizeFxName(fxName);
    if (clean.empty()) {
        ClearPlayerFx(playerId);
        return;
    }
    PlayerFxSlot *slot = FindOrAllocSlot(playerId, true);
    if (!slot) return;
    slot->style = Style::CustomJson;
    snprintf(slot->customName, sizeof(slot->customName), "%s", clean.c_str());
    slot->scale = 1.0f;
    slot->flags = 0;
    const CustomFxConfig *cfg = GetOrLoadCustomConfig(slot->customName);
    if (cfg) {
        slot->primary = cfg->primary;
        slot->secondary = cfg->secondary;
        if (!cfg->light) slot->flags |= kFlagNoLight;
    } else {
        GetSignaturePalette(Style::CustomJson, 0, 0, slot->primary, slot->secondary);
    }
    slot->leftRibbon.Clear();
    slot->rightRibbon.Clear();
    slot->coreRibbon.Clear();
    slot->distAccum = 0.0f;
}

void ClearPlayerFx(uint16_t playerId) {
    if (playerId == 0xFFFE) {
        for (int i = 0; i < kMaxActivePlayers; ++i) {
            g_slots[i].active = false;
            g_slots[i].leftRibbon.Clear();
            g_slots[i].rightRibbon.Clear();
            g_slots[i].coreRibbon.Clear();
        }
        return;
    }
    if (PlayerFxSlot *slot = FindOrAllocSlot(playerId, false)) {
        slot->active = false;
        slot->leftRibbon.Clear();
        slot->rightRibbon.Clear();
        slot->coreRibbon.Clear();
    }
}

void OnRemotePlayerQuit(uint16_t playerId) {
    ClearPlayerFx(playerId);
}

void OnFashionFxPacket(const uint8_t *data, size_t len, uint16_t localPlayerId) {
    if (!data || len < 2 || data[0] != 250) return;
    const uint8_t sub = data[1];
    size_t off = 2;

    auto readU8 = [&](uint8_t &v) -> bool {
        if (off + 1 > len) return false;
        v = data[off++];
        return true;
    };
    auto readU16 = [&](uint16_t &v) -> bool {
        if (off + 2 > len) return false;
        memcpy(&v, data + off, 2);
        off += 2;
        return true;
    };
    auto readU32 = [&](uint32_t &v) -> bool {
        if (off + 4 > len) return false;
        memcpy(&v, data + off, 4);
        off += 4;
        return true;
    };
    auto readF32 = [&](float &v) -> bool {
        if (off + 4 > len) return false;
        memcpy(&v, data + off, 4);
        off += 4;
        return true;
    };

    auto normalizePid = [&](uint16_t pid) -> uint16_t {
        if (pid == localPlayerId) return 0xFFFF;
        return pid;
    };

    switch (sub) {
        case 1: { // FASHION_SUB_SET_PLAYER_FX
            uint16_t pid = 0xFFFF;
            uint8_t styleU8 = 0;
            uint32_t pRgb = 0, sRgb = 0;
            float scale = 1.0f;
            uint8_t flags = 0;
            if (!readU16(pid) || !readU8(styleU8)) return;
            readU32(pRgb);
            readU32(sRgb);
            readF32(scale);
            readU8(flags);
            if (styleU8 > (uint8_t)Style::Butterflies) styleU8 = 0;
            SetPlayerFx(normalizePid(pid), (Style)styleU8, pRgb, sRgb, scale, flags);
            break;
        }
        case 2: { // FASHION_SUB_CLEAR_PLAYER_FX
            uint16_t pid = 0xFFFF;
            if (!readU16(pid)) return;
            if (pid == 0xFFFE) {
                ClearPlayerFx(0xFFFE);
            } else {
                ClearPlayerFx(normalizePid(pid));
            }
            break;
        }
        case 3: { // FASHION_SUB_CLEAR_ALL
            ResetAll();
            break;
        }
        case 4: { // FASHION_SUB_SET_CUSTOM_NAME (reallife/fx/<name>.json + optional .png)
            uint16_t pid = 0xFFFF;
            uint8_t nameLen = 0;
            if (!readU16(pid) || !readU8(nameLen)) return;
            if (nameLen == 0 || nameLen > 44 || off + nameLen > len) return;
            char nameBuf[48] = {};
            memcpy(nameBuf, data + off, nameLen);
            nameBuf[nameLen] = '\0';
            SetPlayerCustomFxName(normalizePid(pid), nameBuf);
            break;
        }
        default:
            break;
    }
}

void Update(float dtSeconds) {
    if (dtSeconds <= 0.0f) return;
    if (dtSeconds > 0.1f) dtSeconds = 0.1f;

    const CVector camPos = TheCamera.GetPosition();
    int pointLightsUsed = 0;

    // 1. Update active player slots (bone tracking, ribbon emission, footstep detection, dynamic lighting)
    for (int i = 0; i < kMaxActivePlayers; ++i) {
        PlayerFxSlot &slot = g_slots[i];
        if (!slot.active) continue;

        slot.time += dtSeconds;
        slot.leftRibbon.Age(dtSeconds);
        slot.rightRibbon.Age(dtSeconds);
        slot.coreRibbon.Age(dtSeconds);
        slot.visibleThisFrame = false;
        slot.movingThisFrame = false;

        CPed *ped = ResolvePed(slot.playerId);
        Vec3 leftFoot{}, rightFoot{}, waist{}, torso{}, head{}, ground{};
        float yaw = 0.0f;
        if (!GetPedTrackPoints(ped, leftFoot, rightFoot, waist, torso, head, ground, yaw)) {
            slot.hasLastPos = false;
            continue;
        }

        float dxCam = ground.x - camPos.x;
        float dyCam = ground.y - camPos.y;
        float dzCam = ground.z - camPos.z;
        float distSq = dxCam * dxCam + dyCam * dyCam + dzCam * dzCam;
        if (distSq > kMaxViewDistSq) {
            slot.hasLastPos = false;
            continue;
        }

        slot.visibleThisFrame = true;
        slot.groundPos = ground;
        slot.torsoPos = torso;
        slot.headPos = head;
        slot.pedYaw = yaw;

        float moved = 0.0f;
        if (slot.hasLastPos) {
            float dx = ground.x - slot.lastPos.x;
            float dy = ground.y - slot.lastPos.y;
            float dz = ground.z - slot.lastPos.z;
            moved = sqrtf(dx * dx + dy * dy + dz * dz);
            if (moved > 8.0f) {
                // Teleport guard — don't stretch ribbon across the map
                slot.leftRibbon.Clear();
                slot.rightRibbon.Clear();
                slot.coreRibbon.Clear();
                moved = 0.0f;
            }
        }
        slot.lastPos = ground;
        slot.hasLastPos = true;
        slot.speed = moved / dtSeconds;
        slot.movingThisFrame = (slot.speed > 0.35f);

        // Ribbon emission for trail-based styles
        const CustomFxConfig *customCfg = (slot.style == Style::CustomJson) ? GetOrLoadCustomConfig(slot.customName) : nullptr;
        const bool hasFootRibbons =
            (slot.style == Style::NeonRibbon ||
             slot.style == Style::RainbowTrail ||
             slot.style == Style::IceFootsteps ||
             slot.style == Style::SakuraFootsteps ||
             slot.style == Style::ShadowPhantom ||
             slot.style == Style::GoldenVip ||
             slot.style == Style::DragonAura ||
             slot.style == Style::Butterflies ||
             (customCfg && customCfg->trail));

        if (hasFootRibbons && slot.movingThisFrame) {
            slot.leftRibbon.sampleAccum += dtSeconds;
            if (slot.leftRibbon.sampleAccum >= 0.022f) {
                slot.leftRibbon.sampleAccum = 0.0f;
                float ribbonLife = (slot.style == Style::NeonRibbon ||
                                    slot.style == Style::RainbowTrail ||
                                    slot.style == Style::ShadowPhantom ||
                                    slot.style == Style::GoldenVip ||
                                    slot.style == Style::DragonAura) ? 0.65f : 0.42f;
                Rgb lCol = slot.primary;
                Rgb rCol = slot.secondary;
                if (slot.style == Style::RainbowTrail) {
                    lCol = HsvToRgb(slot.time * 0.55f, 0.94f, 1.0f);
                    rCol = HsvToRgb(slot.time * 0.55f + 0.33f, 0.94f, 1.0f);
                }
                slot.leftRibbon.Push(leftFoot, ribbonLife, lCol);
                slot.rightRibbon.Push(rightFoot, ribbonLife, rCol);

                // Extra sleek waist speed-stream / golden carpet / phantom shadow / dragon wake ribbon
                const bool wantCore =
                    ((slot.style == Style::NeonRibbon || slot.style == Style::RainbowTrail) && slot.speed > 3.2f) ||
                    (slot.style == Style::ShadowPhantom && slot.speed > 1.2f) ||
                    (slot.style == Style::GoldenVip && slot.speed > 1.2f) ||
                    (slot.style == Style::DragonAura && slot.speed > 1.4f);
                if (wantCore) {
                    Rgb cCol = (slot.style == Style::RainbowTrail)
                                   ? HsvToRgb(slot.time * 0.55f + 0.66f, 0.92f, 1.0f)
                                   : LerpRgb(slot.primary, slot.secondary, 0.5f);
                    Vec3 corePt = (slot.style == Style::GoldenVip)
                                      ? Vec3{ground.x, ground.y, ground.z + 0.06f}
                                      : waist;
                    slot.coreRibbon.Push(corePt, 0.52f, cCol);
                }
            }
        }

        // Footstep distance trigger (~0.82m per stride)
        if (slot.movingThisFrame) {
            slot.distAccum += moved;
            const float strideDist = (slot.style == Style::GroundRune) ? 1.05f : 0.78f;
            if (slot.distAccum >= strideDist) {
                slot.distAccum -= strideDist;
                if (slot.distAccum > strideDist) slot.distAccum = 0.0f;
                slot.nextRightFoot = !slot.nextRightFoot;
                const Vec3 &stepFoot = slot.nextRightFoot ? rightFoot : leftFoot;
                SpawnFootstepBurst(slot, stepFoot, ground.z);
            }
        }

        // Subtle idle ambient particles (unless kFlagMoveOnly is set)
        if ((slot.flags & kFlagMoveOnly) == 0) {
            slot.idleAccum += dtSeconds;
            const float idleRate = (slot.style == Style::GroundRune) ? 0.09f : 0.14f;
            if (slot.idleAccum >= idleRate) {
                slot.idleAccum = 0.0f;
                SpawnIdleAmbient(slot);
            }
        }

        // Dynamic ground/ped point light (budget-capped to preserve car headlights & streetlights)
        const bool wantLight = ((slot.flags & kFlagNoLight) == 0) &&
                               (slot.movingThisFrame || (slot.flags & kFlagMoveOnly) == 0);
        if (wantLight && pointLightsUsed < kMaxPointLights && distSq < kMaxLightDistSq) {
            pointLightsUsed++;
            Rgb lCol = (slot.style == Style::RainbowTrail)
                           ? HsvToRgb(slot.time * 0.42f, 0.90f, 1.0f)
                           : slot.primary;
            float flick = 0.88f + 0.12f * sinf(slot.time * 11.0f + (float)i * 1.7f);
            float intensity = (slot.style == Style::GroundRune ? 0.72f : 0.58f) * flick;
            CPointLights::AddLight(
                CPointLights::PLTYPE_POINTLIGHT,
                CVector(ground.x, ground.y, ground.z + 0.35f),
                CVector(0.0f, 0.0f, 0.0f),
                4.2f * slot.scale,
                lCol.r * intensity,
                lCol.g * intensity,
                lCol.b * intensity,
                CPointLights::FOGEFF_OFF,
                false,
                nullptr);
        }
    }

    // 2. Age ground marks
    for (int i = 0; i < kMaxGroundMarks; ++i) {
        GroundMark &m = g_marks[i];
        if (!m.alive) continue;
        m.age += dtSeconds;
        if (m.age >= m.maxLife) m.alive = false;
    }

    // 3. Simulate particles
    for (int i = 0; i < kMaxParticles; ++i) {
        Particle &p = g_particles[i];
        if (!p.alive) continue;
        p.age += dtSeconds;
        if (p.age >= p.maxLife) {
            p.alive = false;
            continue;
        }
        float damp = expf(-p.drag * dtSeconds);
        p.vel.x *= damp;
        p.vel.y *= damp;
        p.vel.z = p.vel.z * damp - p.gravity * dtSeconds;

        float swayX = (p.swayAmp > 0.0f) ? sinf(p.age * p.swayFreq + p.phase) * p.swayAmp : 0.0f;
        float swayY = (p.swayAmp > 0.0f) ? cosf(p.age * p.swayFreq * 0.82f + p.phase) * p.swayAmp : 0.0f;

        p.pos.x += (p.vel.x + swayX) * dtSeconds;
        p.pos.y += (p.vel.y + swayY) * dtSeconds;
        p.pos.z += p.vel.z * dtSeconds;
    }
}

void Render3D() {
    // Fast early-out if nothing is active
    bool anyActive = false;
    for (int i = 0; i < kMaxActivePlayers && !anyActive; ++i) {
        if (g_slots[i].active) anyActive = true;
    }
    for (int i = 0; i < kMaxGroundMarks && !anyActive; ++i) {
        if (g_marks[i].alive) anyActive = true;
    }
    for (int i = 0; i < kMaxParticles && !anyActive; ++i) {
        if (g_particles[i].alive) anyActive = true;
    }
    if (!anyActive) return;

    RwRaster *glowRaster = EnsureGlowRaster();
    if (!glowRaster) return;

    const CMatrix &camMat = TheCamera.GetMatrix();
    const CVector camPosVec = TheCamera.GetPosition();
    const Vec3 camPos = {camPosVec.x, camPosVec.y, camPosVec.z};
    const Vec3 camRight = {camMat.xx, camMat.yx, camMat.zx};
    const Vec3 camFwd = {camMat.xy, camMat.yy, camMat.zy};
    const Vec3 camUp = {camMat.xz, camMat.yz, camMat.zz};

    auto isInFront = [&](const Vec3 &pos, float margin) -> bool {
        float vx = pos.x - camPos.x;
        float vy = pos.y - camPos.y;
        float vz = pos.z - camPos.z;
        float fwdDot = vx * camFwd.x + vy * camFwd.y + vz * camFwd.z;
        if (fwdDot < -margin) return false;
        return (vx * vx + vy * vy + vz * vz) < kMaxViewDistSq;
    };

    auto pushBillboard = [&](const Vec3 &pos, float radius, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        if (a < 2 || !isInFront(pos, radius + 0.5f)) return;
        const Vec3 rx = {camRight.x * radius, camRight.y * radius, camRight.z * radius};
        const Vec3 uy = {camUp.x * radius, camUp.y * radius, camUp.z * radius};
        Vec3 p0 = {pos.x - rx.x - uy.x, pos.y - rx.y - uy.y, pos.z - rx.z - uy.z};
        Vec3 p1 = {pos.x + rx.x - uy.x, pos.y + rx.y - uy.y, pos.z + rx.z - uy.z};
        Vec3 p2 = {pos.x + rx.x + uy.x, pos.y + rx.y + uy.y, pos.z + rx.z + uy.z};
        Vec3 p3 = {pos.x - rx.x + uy.x, pos.y - rx.y + uy.y, pos.z - rx.z + uy.z};
        g_batch.PushQuad(p0, p1, p2, p3, r, g, b, a, r, g, b, a);
    };

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)glowRaster);

    // 1. Live Per-Player 3D Auras (GroundRune, LightningAura, ShadowPhantom, GoldenVip)
    for (int i = 0; i < kMaxActivePlayers; ++i) {
        const PlayerFxSlot &slot = g_slots[i];
        if (!slot.active || !slot.visibleThisFrame) continue;
        if ((slot.flags & kFlagMoveOnly) != 0 && !slot.movingThisFrame) continue;
        if (!isInFront(slot.groundPos, 2.5f)) continue;

        if (slot.style == Style::GroundRune) {
            RenderGroundRuneCircle(slot);
        } else if (slot.style == Style::LightningAura) {
            RenderLightningAura(slot, camPos);
        } else if (slot.style == Style::ShadowPhantom) {
            RenderShadowPhantom(slot, camPos, camRight, camUp);
        } else if (slot.style == Style::GoldenVip) {
            RenderGoldenVipCrown(slot, camPos, camRight, camUp);
        } else if (slot.style == Style::DragonAura) {
            RenderDragonAura(slot, camPos);
        } else if (slot.style == Style::Butterflies) {
            RenderButterfliesAura(slot, camPos, camRight, camUp);
        } else if (slot.style == Style::CustomJson) {
            const CustomFxConfig *cfg = GetOrLoadCustomConfig(slot.customName);
            if (cfg && cfg->flap) {
                RenderButterfliesAura(slot, camPos, camRight, camUp,
                                      cfg->count, cfg->orbitRadius, cfg->orbitSpeed, cfg->size, cfg->groundRing);
            } else if (cfg && cfg->groundRing) {
                float pulse = 0.84f + 0.16f * sinf(slot.time * 2.8f);
                PushFlatRing(slot.groundPos, cfg->orbitRadius * slot.scale, 0.06f * slot.scale, 28,
                             slot.time * 0.7f,
                             FloatToByte(cfg->primary.r), FloatToByte(cfg->primary.g), FloatToByte(cfg->primary.b),
                             FloatToByte(0.65f * pulse), false);
            }
        }
    }

    // 2. Fading Ground Footstep Marks
    for (int i = 0; i < kMaxGroundMarks; ++i) {
        const GroundMark &m = g_marks[i];
        if (!m.alive || !isInFront(m.pos, m.radius + 0.5f)) continue;
        RenderGroundMark(m);
    }

    // 3. Smooth Energy Ribbons
    for (int i = 0; i < kMaxActivePlayers; ++i) {
        const PlayerFxSlot &slot = g_slots[i];
        if (!slot.active) continue;
        const bool isNeon = (slot.style == Style::NeonRibbon ||
                             slot.style == Style::RainbowTrail ||
                             slot.style == Style::GoldenVip ||
                             slot.style == Style::DragonAura);
        const bool hasCore = (isNeon || slot.style == Style::ShadowPhantom);
        const float footWidth = (isNeon ? 0.14f : (slot.style == Style::ShadowPhantom ? 0.13f : 0.085f)) * slot.scale;
        RenderRibbonStrip(slot.leftRibbon, footWidth, camPos, isNeon);
        RenderRibbonStrip(slot.rightRibbon, footWidth, camPos, isNeon);
        if (hasCore) {
            float coreW = (slot.style == Style::GoldenVip || slot.style == Style::DragonAura ? 0.28f : 0.20f) * slot.scale;
            RenderRibbonStrip(slot.coreRibbon, coreW, camPos, isNeon);
        }
    }

    // 4. Floating Particles (flames, embers, snowflakes, sakura petals, mana wisps, neon sparks)
    for (int i = 0; i < kMaxParticles; ++i) {
        const Particle &p = g_particles[i];
        if (!p.alive) continue;

        float t = Clamp01(p.age / p.maxLife);
        Rgb col = LerpRgb(p.color, p.colorEnd, t);
        float alpha = (t < 0.15f) ? (t / 0.15f) : Clamp01(1.0f - (t - 0.15f) / 0.85f);
        alpha *= alpha;
        if (p.twinkle) {
            alpha *= (0.60f + 0.40f * sinf(p.age * 24.0f + p.phase));
        }
        if (alpha < 0.02f) continue;

        float rad = p.size * (p.kind == ParticleKind::Flame ? (1.0f - 0.45f * t) : (0.85f + 0.25f * sinf(t * kPi)));
        uint8_t cr = FloatToByte(col.r);
        uint8_t cg = FloatToByte(col.g);
        uint8_t cb = FloatToByte(col.b);
        pushBillboard(p.pos, rad, cr, cg, cb, FloatToByte(alpha));
        if (p.kind == ParticleKind::Spark || p.kind == ParticleKind::Wisp) {
            pushBillboard(p.pos, rad * 0.42f, 255, 255, 255, FloatToByte(alpha * 0.72f));
        }
    }

    g_batch.Flush();

    // 5. Custom JSON + PNG Sprite Orbiters (reallife/fx/<name>.json + <sprite>.png)
    for (int i = 0; i < kMaxActivePlayers; ++i) {
        const PlayerFxSlot &slot = g_slots[i];
        if (!slot.active || !slot.visibleThisFrame || slot.style != Style::CustomJson) continue;
        if ((slot.flags & kFlagMoveOnly) != 0 && !slot.movingThisFrame) continue;
        if (!isInFront(slot.groundPos, 2.5f)) continue;

        const CustomFxConfig *cfg = GetOrLoadCustomConfig(slot.customName);
        if (!cfg || cfg->flap) continue;

        RwRaster *spr = GetOrLoadCustomSprite(cfg->spriteFile);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)(spr ? spr : glowRaster));

        const float sc = slot.scale;
        const float t = slot.time;
        const uint8_t cr = FloatToByte(cfg->primary.r);
        const uint8_t cg = FloatToByte(cfg->primary.g);
        const uint8_t cb = FloatToByte(cfg->primary.b);

        for (int k = 0; k < cfg->count; ++k) {
            float fk = (float)k;
            float phase = fk * 2.39996f;
            float dir = (k % 2 == 0) ? 1.0f : -1.0f;
            float ang = (cfg->orbit ? t * cfg->orbitSpeed * dir : 0.0f) + phase;
            float rad = cfg->orbitRadius * (0.70f + 0.40f * fmodf(fk * 0.47f, 1.0f)) * sc;
            float zOff = 0.0f;
            if (cfg->attach == "head") {
                zOff = (slot.headPos.z - slot.groundPos.z) + 0.25f * sc + sinf(t * 2.2f + phase) * 0.14f * sc;
            } else if (cfg->attach == "feet" || cfg->attach == "ground") {
                zOff = 0.16f * sc + fabsf(sinf(t * 2.0f + phase)) * 0.22f * sc;
            } else {
                zOff = (0.30f + 1.35f * fmodf(fk * 0.31f + 0.13f, 1.0f) + cfg->sway * 0.28f * sinf(t * 2.1f + phase)) * sc;
            }
            Vec3 pos = {
                slot.torsoPos.x + cosf(ang) * rad,
                slot.torsoPos.y + sinf(ang) * rad,
                slot.groundPos.z + zOff,
            };
            pushBillboard(pos, cfg->size * sc, cr, cg, cb, 235);
        }
        g_batch.Flush();
    }

    // Restore default RenderWare state
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    DefinedState();
}

void ResetAll() {
    ClearPlayerFx(0xFFFE);
    for (int i = 0; i < kMaxParticles; ++i) g_particles[i].alive = false;
    for (int i = 0; i < kMaxGroundMarks; ++i) g_marks[i].alive = false;
    g_particleCursor = 0;
    g_markCursor = 0;
}

void Shutdown() {
    ResetAll();
    if (g_glowRaster) {
        RwRasterDestroy(g_glowRaster);
        g_glowRaster = nullptr;
    }
    for (auto &kv : g_customRasters) {
        if (kv.second) RwRasterDestroy(kv.second);
    }
    g_customRasters.clear();
    g_customConfigs.clear();
    g_glowInitTried = false;
}

} // namespace FashionFxSystem
