#include "FireworkSystem.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "Code/Audio/AudioEngine.h"
#include "Code/Collision/ColModel.h"
#include "Code/Core/Camera.h"
#include "Code/Core/World.h"
#include "Code/Core/pools.h"
#include "Code/Maths/Vector.h"
#include "Code/ModelInfo/ModelInfo.h"
#include "Code/Objects/Object.h"
#include "Code/Peds/Ped.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Renderer/Streaming.h"
#include "Code/Renderer/pointlights.h"
#include "Code/RwStuff/handy.h"
#include "Code/Vehicles/WaterLevel.h"
#include "pools/SampWorldPools.h"
#include "RWMBR/SDK/plugin/hanim/rphanim.h"
#include "RWMBR/SDK/src/baimage.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/baraster.h"
#include "RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"

extern void DefinedState();
extern RpHAnimHierarchy *GetAnimHierarchyFromSkinClump(RpClump *pClump);

namespace FireworkSystem {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr int kMaxTrailPts = 6;
constexpr int kMaxParticles = 2800;
constexpr int kMaxShells = 48;
constexpr int kMaxFlashes = 24;
constexpr int kMaxPendingSounds = 32;
constexpr int kMaxScheduled = 32;
constexpr int kMaxHandhelds = 16;
constexpr int kMaxKrathongs = 48;
constexpr int kMaxLanterns = 64;
constexpr int kBatchMaxQuads = 512;

struct Vec3 {
    float x, y, z;
};

struct Rgb {
    float r, g, b; // 0..1
};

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

inline float Clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

inline bool IsFiniteCoord(float x, float y, float z) {
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
           fabsf(x) < 20000.0f && fabsf(y) < 20000.0f && fabsf(z) < 20000.0f;
}

inline uint8_t FloatToByte(float v) {
    int i = (int)(Clamp01(v) * 255.0f + 0.5f);
    return (uint8_t)(i < 0 ? 0 : (i > 255 ? 255 : i));
}

// Fast deterministic xorshift32 RNG
uint32_t g_rngState = 0x5A17F19Eu;

inline uint32_t NextU32() {
    uint32_t x = g_rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rngState = x;
    return x;
}

inline float Rand01() {
    return (float)(NextU32() & 0x00FFFFFFu) / 16777216.0f;
}

inline float RandRange(float lo, float hi) {
    return lo + (hi - lo) * Rand01();
}

struct Particle {
    bool alive = false;
    Vec3 pos{};
    Vec3 vel{};
    Vec3 trail[kMaxTrailPts]{};
    int trailCount = 0;
    float trailTimer = 0.0f;
    float trailSampleInterval = 0.025f;

    Rgb color{};
    float age = 0.0f;
    float maxLife = 1.0f;
    float size = 0.5f;
    float drag = 1.4f;
    float gravity = 2.4f;
    float ribbonWidth = 0.0f; // 0 = dot only, >0 = tapered streak ribbon
    bool twinkle = false;
    bool crackleOnEnd = false;
    bool hasCrackled = false;
    bool coolToEmber = true;
    float phase = 0.0f;
};

struct RocketShell {
    bool alive = false;
    Vec3 pos{};
    Vec3 vel{};
    float age = 0.0f;
    float fuseTime = 1.4f;
    float wobblePhase = 0.0f;
    float wobbleAmp = 1.2f;
    float trailAccum = 0.0f;
    Pattern pattern = Pattern::Chrysanthemum;
    Rgb primary{};
    Rgb secondary{};
};

struct DetonationFlash {
    bool alive = false;
    Vec3 pos{};
    Rgb color{};
    float age = 0.0f;
    float duration = 0.30f;
    float maxRadius = 11.0f;
    float lightRange = 95.0f;
};

struct PendingSound {
    bool alive = false;
    float delay = 0.0f;
    uint16_t soundId = 1159;
    Vec3 pos{};
};

struct ScheduledLaunch {
    bool alive = false;
    float delay = 0.0f;
    Vec3 pos{};
    Pattern pattern = Pattern::Chrysanthemum;
    uint32_t primaryHex = 0;
    uint32_t secondaryHex = 0;
    float climbHeight = 36.0f;
};

struct HandheldFirework {
    bool alive = false;
    CPed *ped = nullptr;
    int32 pedHandle = -1;
    float age = 0.0f;
    float duration = 15.0f;
    float sparkAccum = 0.0f;
    int shotsRemaining = 0;
    float shotTimer = 0.0f;
    float shotInterval = 2.2f;
    Pattern shotPattern = Pattern::Finale;
    Rgb sparkColor{1.0f, 0.82f, 0.42f};
    Rgb pulseColor{1.0f, 0.82f, 0.42f};
    float pulseTimer = 0.0f;

    // Cached world positions updated each frame for rendering
    bool hasPose = false;
    Vec3 gripPos{};
    Vec3 tipPos{};
    Vec3 tubeDir{0.0f, 0.0f, 1.0f};
    Vec3 faceLightPos{};
};

struct FloatingKrathong {
    bool alive = false;
    int modelId = 15573;
    CObject *obj = nullptr;
    int32 objHandle = -1;

    // Ped releasing state (phase 0 = holding lkd_kr_a, 1 = releasing lkd_kr_b, 2 = floating on water)
    int phase = 2;
    CPed *ped = nullptr;
    int32 pedHandle = -1;
    bool switchedToB = false;

    float age = 0.0f;
    float maxLife = 120.0f;
    Vec3 pos{};
    Vec3 startPos{};
    Vec3 targetWaterPos{};
    Vec3 driftDir{0.0f, 1.0f, 0.0f};
    float driftSpeed = 0.42f;
    float phaseSeed = 0.0f;
    float heading = 0.0f;
};

struct FloatingLantern {
    bool alive = false;
    int modelId = 15574;
    CObject *obj = nullptr;
    int32 objHandle = -1;

    // phase 0 = holding (REALLIFE:lkd_khom), 1 = rising in night sky
    int phase = 1;
    CPed *ped = nullptr;
    int32 pedHandle = -1;

    float age = 0.0f;
    float maxLife = 85.0f;
    Vec3 pos{};
    float riseSpeed = 1.85f;
    float swayAmp = 0.65f;
    float swayFreq = 0.75f;
    float phaseSeed = 0.0f;
    float heading = 0.0f;
};

Particle g_particles[kMaxParticles];
int g_particleCursor = 0;
RocketShell g_shells[kMaxShells];
DetonationFlash g_flashes[kMaxFlashes];
PendingSound g_sounds[kMaxPendingSounds];
ScheduledLaunch g_scheduled[kMaxScheduled];
HandheldFirework g_handhelds[kMaxHandhelds];
FloatingKrathong g_krathongs[kMaxKrathongs];
FloatingLantern g_lanterns[kMaxLanterns];

RwRaster *g_glowRaster = nullptr;
bool g_glowInitTried = false;

// Subtle night breeze so drooping willows & embers drift naturally
constexpr Vec3 kWind = {0.85f, 0.35f, 0.0f};

// Procedural 64x64 Gaussian radial glow with white-hot core (no external texture needed)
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
                // Soft outer halo + crisp bright core
                float halo = expf(-r2 * 5.2f);
                float core = expf(-r2 * 24.0f);
                float edgeMask = 1.0f - r;
                edgeMask = edgeMask * edgeMask * (3.0f - 2.0f * edgeMask);
                alpha = Clamp01((halo * 0.68f + core * 0.72f) * (r > 0.78f ? edgeMask * 4.5f : 1.0f));
            }

            uint8_t a = FloatToByte(alpha);
            row[x * 4 + 0] = 255;
            row[x * 4 + 1] = 255;
            row[x * 4 + 2] = 255;
            row[x * 4 + 3] = a;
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
            Particle &p = g_particles[idx];
            p = Particle{};
            p.alive = true;
            return &p;
        }
    }
    // Overwrite oldest slot cleanly if saturated
    Particle &p = g_particles[g_particleCursor];
    g_particleCursor = (g_particleCursor + 1) % kMaxParticles;
    p = Particle{};
    p.alive = true;
    return &p;
}

void InitParticleTrail(Particle &p, const Vec3 &pos) {
    p.pos = pos;
    p.trail[0] = pos;
    p.trailCount = 1;
    p.trailTimer = 0.0f;
}

void QueueSound(uint16_t soundId, const Vec3 &pos, float extraDelay = 0.0f) {
    // Speed-of-sound delay (~343 m/s), capped so it always feels responsive
    CVector camPos = TheCamera.GetPosition();
    float dx = pos.x - camPos.x;
    float dy = pos.y - camPos.y;
    float dz = pos.z - camPos.z;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    float acousticDelay = std::min(0.32f, dist / 343.0f);

    for (int i = 0; i < kMaxPendingSounds; ++i) {
        if (!g_sounds[i].alive) {
            g_sounds[i].alive = true;
            g_sounds[i].delay = extraDelay + acousticDelay;
            g_sounds[i].soundId = soundId;
            g_sounds[i].pos = pos;
            return;
        }
    }
}

void SpawnFlash(const Vec3 &pos, const Rgb &color, float duration, float maxRadius, float lightRange) {
    for (int i = 0; i < kMaxFlashes; ++i) {
        if (!g_flashes[i].alive) {
            DetonationFlash &f = g_flashes[i];
            f.alive = true;
            f.pos = pos;
            f.color = color;
            f.age = 0.0f;
            f.duration = duration;
            f.maxRadius = maxRadius;
            f.lightRange = lightRange;
            return;
        }
    }
}

void GetSignaturePalette(Pattern pattern, uint32_t primaryHex, uint32_t secondaryHex,
                         Rgb &outPrimary, Rgb &outSecondary) {
    if (primaryHex != 0) {
        outPrimary = RgbFromHex(primaryHex);
        outSecondary = (secondaryHex != 0) ? RgbFromHex(secondaryHex) : Rgb{1.0f, 0.96f, 0.85f};
        return;
    }

    static const uint32_t kChrysPalettes[][2] = {
        {0xFF2E54, 0xFFE699}, // Ruby Red + Warm Gold
        {0x2BE7FF, 0xFFFFFF}, // Electric Cyan + Silver
        {0xB84DFF, 0x66F0FF}, // Royal Violet + Ice Blue
        {0x3DFF88, 0xFFF29A}, // Emerald + Champagne
    };
    static const uint32_t kSaturnPalettes[][2] = {
        {0x2CE8FF, 0xFFCC4D}, // Cyan Ring + Gold Core
        {0xFF47C2, 0x8CF6FF}, // Magenta Ring + Ice Core
        {0xFFD966, 0xB96BFF}, // Gold Ring + Violet Core
    };

    switch (pattern) {
        case Pattern::Willow:
            outPrimary = RgbFromHex(0xFFD266);   // Rich Brocade Gold
            outSecondary = RgbFromHex(0xFFF3C4); // Champagne Shimmer
            break;
        case Pattern::Saturn: {
            int pick = (int)(NextU32() % 3u);
            outPrimary = RgbFromHex(kSaturnPalettes[pick][0]);
            outSecondary = RgbFromHex(kSaturnPalettes[pick][1]);
            break;
        }
        case Pattern::Palm:
            outPrimary = RgbFromHex(0xFFBE44);   // Warm Comet Gold
            outSecondary = RgbFromHex(0xFF6A2B); // Amber Embers
            break;
        case Pattern::Heart:
            outPrimary = RgbFromHex(0xFF2D75);   // Vivid Rose Pink
            outSecondary = RgbFromHex(0xFFB3D9); // Soft Pink Core
            break;
        case Pattern::Star:
            outPrimary = RgbFromHex(0xFFE055);   // Starlight Gold
            outSecondary = RgbFromHex(0x7EE8FF); // Diamond Blue Core
            break;
        case Pattern::Chrysanthemum:
        default: {
            int pick = (int)(NextU32() % 4u);
            outPrimary = RgbFromHex(kChrysPalettes[pick][0]);
            outSecondary = RgbFromHex(kChrysPalettes[pick][1]);
            break;
        }
    }
}

Vec3 RandomUnitSphere() {
    float u = RandRange(-1.0f, 1.0f);
    float theta = RandRange(0.0f, kTwoPi);
    float s = sqrtf(std::max(0.0f, 1.0f - u * u));
    return {s * cosf(theta), s * sinf(theta), u};
}

void GetCameraPlaneBasis(const Vec3 &origin, Vec3 &outRight, Vec3 &outUp) {
    CVector camPos = TheCamera.GetPosition();
    Vec3 toCam = {camPos.x - origin.x, camPos.y - origin.y, 0.0f};
    float len = sqrtf(toCam.x * toCam.x + toCam.y * toCam.y);
    if (len < 0.001f) {
        outRight = {1.0f, 0.0f, 0.0f};
    } else {
        // Horizontal right vector facing the camera
        outRight = {-toCam.y / len, toCam.x / len, 0.0f};
    }
    outUp = {0.0f, 0.0f, 1.0f};
}

void SpawnCrackleBurst(const Vec3 &pos) {
    for (int i = 0; i < 4; ++i) {
        Particle *p = AllocParticle();
        InitParticleTrail(*p, pos);
        Vec3 dir = RandomUnitSphere();
        float spd = RandRange(3.0f, 7.5f);
        p->vel = {dir.x * spd, dir.y * spd, dir.z * spd};
        p->color = {1.0f, 0.96f, 0.85f};
        p->maxLife = RandRange(0.16f, 0.30f);
        p->size = RandRange(0.45f, 0.85f);
        p->drag = 3.2f;
        p->gravity = 2.0f;
        p->ribbonWidth = 0.0f;
        p->twinkle = true;
        p->coolToEmber = false;
        p->phase = RandRange(0.0f, kTwoPi);
    }
}

void DetonateShell(const RocketShell &shell) {
    const Vec3 &pos = shell.pos;
    SpawnFlash(pos, shell.primary, 0.32f, 13.5f, 110.0f);
    QueueSound(1159, pos, 0.0f); // Punchy distant boom

    switch (shell.pattern) {
        case Pattern::Willow: {
            // Golden Brocade / Willow: long drooping arcs with lingering glitter
            const int count = 135;
            for (int i = 0; i < count; ++i) {
                Particle *p = AllocParticle();
                InitParticleTrail(*p, pos);
                Vec3 dir = RandomUnitSphere();
                float spd = RandRange(16.0f, 24.5f);
                p->vel = {dir.x * spd, dir.y * spd, dir.z * spd + 1.5f};
                p->color = (i % 4 == 0) ? shell.secondary : shell.primary;
                p->maxLife = RandRange(2.4f, 3.6f);
                p->size = RandRange(0.55f, 0.88f);
                p->drag = 1.45f;
                p->gravity = 3.6f; // Pronounced graceful willow droop
                p->ribbonWidth = 0.24f;
                p->trailSampleInterval = 0.040f;
                p->twinkle = true;
                p->crackleOnEnd = (Rand01() < 0.14f);
                p->coolToEmber = true;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            // Inner warm glitter core
            for (int i = 0; i < 36; ++i) {
                Particle *p = AllocParticle();
                InitParticleTrail(*p, pos);
                Vec3 dir = RandomUnitSphere();
                float spd = RandRange(6.0f, 11.0f);
                p->vel = {dir.x * spd, dir.y * spd, dir.z * spd};
                p->color = shell.secondary;
                p->maxLife = RandRange(1.4f, 2.2f);
                p->size = RandRange(0.45f, 0.72f);
                p->drag = 1.9f;
                p->gravity = 2.0f;
                p->ribbonWidth = 0.10f;
                p->twinkle = true;
                p->coolToEmber = true;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            break;
        }

        case Pattern::Saturn: {
            // Tilted 3D outer ring + bright contrasting inner sphere
            float tiltX = RandRange(0.32f, 0.62f) * (Rand01() < 0.5f ? 1.0f : -1.0f);
            float tiltY = RandRange(0.20f, 0.50f) * (Rand01() < 0.5f ? 1.0f : -1.0f);
            float cx = cosf(tiltX), sx = sinf(tiltX);
            float cy = cosf(tiltY), sy = sinf(tiltY);

            const int ringCount = 84;
            for (int i = 0; i < ringCount; ++i) {
                float a = (kTwoPi * (float)i) / (float)ringCount + RandRange(-0.02f, 0.02f);
                float rx = cosf(a);
                float ry = sinf(a);
                float rz = RandRange(-0.04f, 0.04f);

                // Rotate around X then Y
                float y1 = ry * cx - rz * sx;
                float z1 = ry * sx + rz * cx;
                float x2 = rx * cy + z1 * sy;
                float z2 = -rx * sy + z1 * cy;

                Particle *p = AllocParticle();
                InitParticleTrail(*p, pos);
                float spd = RandRange(24.0f, 27.5f);
                p->vel = {x2 * spd, y1 * spd, z2 * spd};
                p->color = shell.primary;
                p->maxLife = RandRange(1.75f, 2.35f);
                p->size = RandRange(0.65f, 0.92f);
                p->drag = 1.65f;
                p->gravity = 1.8f;
                p->ribbonWidth = 0.22f;
                p->trailSampleInterval = 0.028f;
                p->twinkle = true;
                p->coolToEmber = false;
                p->phase = RandRange(0.0f, kTwoPi);
            }

            // Inner planet core sphere
            const int coreCount = 72;
            for (int i = 0; i < coreCount; ++i) {
                Particle *p = AllocParticle();
                InitParticleTrail(*p, pos);
                Vec3 dir = RandomUnitSphere();
                float spd = RandRange(9.5f, 13.5f);
                p->vel = {dir.x * spd, dir.y * spd, dir.z * spd};
                p->color = shell.secondary;
                p->maxLife = RandRange(1.55f, 2.15f);
                p->size = RandRange(0.55f, 0.85f);
                p->drag = 1.75f;
                p->gravity = 1.9f;
                p->ribbonWidth = 0.14f;
                p->trailSampleInterval = 0.025f;
                p->twinkle = true;
                p->coolToEmber = true;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            break;
        }

        case Pattern::Palm: {
            // 10 thick bright comet branches with trailing spark clusters
            const int branches = 10;
            for (int b = 0; b < branches; ++b) {
                float az = (kTwoPi * (float)b) / (float)branches + RandRange(-0.18f, 0.18f);
                float el = RandRange(0.18f, 0.95f); // Arching upward like palm fronds
                Vec3 bDir = {cosf(el) * cosf(az), cosf(el) * sinf(az), sinf(el)};
                float baseSpd = RandRange(22.0f, 28.0f);

                // Thick comet cluster per branch (head + 5 tight companion embers)
                for (int k = 0; k < 6; ++k) {
                    Particle *p = AllocParticle();
                    InitParticleTrail(*p, pos);
                    float spread = (k == 0) ? 0.0f : 0.08f;
                    Vec3 jitter = RandomUnitSphere();
                    float spd = baseSpd * (k == 0 ? 1.0f : RandRange(0.82f, 0.97f));
                    p->vel = {
                        (bDir.x + jitter.x * spread) * spd,
                        (bDir.y + jitter.y * spread) * spd,
                        (bDir.z + jitter.z * spread) * spd,
                    };
                    p->color = (k == 0) ? Rgb{1.0f, 0.96f, 0.82f} : ((k % 2 == 0) ? shell.primary : shell.secondary);
                    p->maxLife = RandRange(2.1f, 2.9f);
                    p->size = (k == 0) ? 1.15f : RandRange(0.55f, 0.85f);
                    p->drag = 1.25f;
                    p->gravity = 4.4f; // Heavy graceful palm frond bend
                    p->ribbonWidth = (k == 0) ? 0.34f : 0.20f;
                    p->trailSampleInterval = 0.035f;
                    p->twinkle = (k > 0);
                    p->crackleOnEnd = (k == 0);
                    p->coolToEmber = true;
                    p->phase = RandRange(0.0f, kTwoPi);
                }
            }
            break;
        }

        case Pattern::Heart: {
            // Parametric heart facing the viewer's camera
            Vec3 right, up;
            GetCameraPlaneBasis(pos, right, up);
            const int count = 96;
            for (int i = 0; i < count; ++i) {
                float t = (kTwoPi * (float)i) / (float)count;
                float s = sinf(t);
                float hx = 16.0f * s * s * s;
                float hy = 13.0f * cosf(t) - 5.0f * cosf(2.0f * t) - 2.0f * cosf(3.0f * t) - cosf(4.0f * t);
                // Normalize scale (~16 units)
                float scale = 1.38f;
                float vx = (right.x * hx + up.x * hy) * scale;
                float vy = (right.y * hx + up.y * hy) * scale;
                float vz = (right.z * hx + up.z * hy) * scale;

                Particle *p = AllocParticle();
                InitParticleTrail(*p, pos);
                p->vel = {vx + RandRange(-0.6f, 0.6f), vy + RandRange(-0.6f, 0.6f), vz + RandRange(-0.6f, 0.6f)};
                p->color = (i % 5 == 0) ? shell.secondary : shell.primary;
                p->maxLife = RandRange(2.1f, 2.7f);
                p->size = RandRange(0.75f, 1.05f);
                p->drag = 1.85f;
                p->gravity = 1.35f; // Low gravity so the heart holds its crisp shape
                p->ribbonWidth = 0.16f;
                p->trailSampleInterval = 0.025f;
                p->twinkle = true;
                p->coolToEmber = false;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            // Soft shimmering inner fill
            for (int i = 0; i < 28; ++i) {
                Particle *p = AllocParticle();
                InitParticleTrail(*p, pos);
                Vec3 dir = RandomUnitSphere();
                float spd = RandRange(4.0f, 8.5f);
                p->vel = {dir.x * spd, dir.y * spd, dir.z * spd};
                p->color = shell.secondary;
                p->maxLife = RandRange(1.2f, 1.9f);
                p->size = RandRange(0.45f, 0.72f);
                p->drag = 2.0f;
                p->gravity = 1.4f;
                p->twinkle = true;
                p->coolToEmber = false;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            break;
        }

        case Pattern::Star: {
            // Crisp 5-point star outline facing the viewer's camera
            Vec3 right, up;
            GetCameraPlaneBasis(pos, right, up);
            const int spikes = 5;
            const int verts = spikes * 2;
            const float outerR = 23.0f;
            const float innerR = 9.5f;
            const int segSteps = 9;

            for (int v = 0; v < verts; ++v) {
                float a0 = kPi * 0.5f + (kTwoPi * (float)v) / (float)verts;
                float a1 = kPi * 0.5f + (kTwoPi * (float)(v + 1)) / (float)verts;
                float r0 = (v % 2 == 0) ? outerR : innerR;
                float r1 = ((v + 1) % 2 == 0) ? outerR : innerR;
                float x0 = cosf(a0) * r0, y0 = sinf(a0) * r0;
                float x1 = cosf(a1) * r1, y1 = sinf(a1) * r1;

                for (int s = 0; s < segSteps; ++s) {
                    float f = (float)s / (float)segSteps;
                    float sx = x0 + (x1 - x0) * f;
                    float sy = y0 + (y1 - y0) * f;

                    Particle *p = AllocParticle();
                    InitParticleTrail(*p, pos);
                    p->vel = {
                        right.x * sx + up.x * sy + RandRange(-0.4f, 0.4f),
                        right.y * sx + up.y * sy + RandRange(-0.4f, 0.4f),
                        right.z * sx + up.z * sy + RandRange(-0.4f, 0.4f),
                    };
                    p->color = (s == 0 && v % 2 == 0) ? Rgb{1.0f, 1.0f, 1.0f} : shell.primary;
                    p->maxLife = RandRange(2.0f, 2.6f);
                    p->size = (s == 0 && v % 2 == 0) ? 1.15f : RandRange(0.70f, 0.95f);
                    p->drag = 1.85f;
                    p->gravity = 1.35f;
                    p->ribbonWidth = 0.16f;
                    p->trailSampleInterval = 0.025f;
                    p->twinkle = true;
                    p->coolToEmber = false;
                    p->phase = RandRange(0.0f, kTwoPi);
                }
            }
            // Inner diamond sparkle core
            for (int i = 0; i < 32; ++i) {
                Particle *p = AllocParticle();
                InitParticleTrail(*p, pos);
                Vec3 dir = RandomUnitSphere();
                float spd = RandRange(4.0f, 8.5f);
                p->vel = {dir.x * spd, dir.y * spd, dir.z * spd};
                p->color = shell.secondary;
                p->maxLife = RandRange(1.3f, 2.0f);
                p->size = RandRange(0.45f, 0.72f);
                p->drag = 2.0f;
                p->gravity = 1.4f;
                p->twinkle = true;
                p->coolToEmber = false;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            break;
        }

        case Pattern::Chrysanthemum:
        default: {
            // Dense outer sphere with long bright streak tails + crackle tips
            const int outerCount = 130;
            for (int i = 0; i < outerCount; ++i) {
                Particle *p = AllocParticle();
                InitParticleTrail(*p, pos);
                Vec3 dir = RandomUnitSphere();
                float spd = RandRange(21.0f, 27.5f);
                p->vel = {dir.x * spd, dir.y * spd, dir.z * spd};
                p->color = shell.primary;
                p->maxLife = RandRange(1.85f, 2.55f);
                p->size = RandRange(0.65f, 0.95f);
                p->drag = 1.60f;
                p->gravity = 2.3f;
                p->ribbonWidth = 0.24f;
                p->trailSampleInterval = 0.026f;
                p->twinkle = true;
                p->crackleOnEnd = (Rand01() < 0.22f);
                p->coolToEmber = true;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            // Inner contrasting pistil
            const int innerCount = 48;
            for (int i = 0; i < innerCount; ++i) {
                Particle *p = AllocParticle();
                InitParticleTrail(*p, pos);
                Vec3 dir = RandomUnitSphere();
                float spd = RandRange(9.5f, 13.5f);
                p->vel = {dir.x * spd, dir.y * spd, dir.z * spd};
                p->color = shell.secondary;
                p->maxLife = RandRange(1.35f, 1.95f);
                p->size = RandRange(0.55f, 0.80f);
                p->drag = 1.85f;
                p->gravity = 1.9f;
                p->ribbonWidth = 0.14f;
                p->trailSampleInterval = 0.024f;
                p->twinkle = true;
                p->coolToEmber = false;
                p->phase = RandRange(0.0f, kTwoPi);
            }
            break;
        }
    }
}

void ScheduleLaunch(float delay, float x, float y, float z,
                    Pattern pattern, uint32_t primaryHex, uint32_t secondaryHex, float climbHeight) {
    for (int i = 0; i < kMaxScheduled; ++i) {
        if (!g_scheduled[i].alive) {
            ScheduledLaunch &s = g_scheduled[i];
            s.alive = true;
            s.delay = delay;
            s.pos = {x, y, z};
            s.pattern = pattern;
            s.primaryHex = primaryHex;
            s.secondaryHex = secondaryHex;
            s.climbHeight = climbHeight;
            return;
        }
    }
}

struct QuadBatch {
    RwIm3DVertex verts[kBatchMaxQuads * 6];
    int quadCount = 0;

    void Flush() {
        if (quadCount <= 0) return;
        if (RwIm3DTransform(verts, (RwUInt32)(quadCount * 6), nullptr,
                            rwIM3D_VERTEXRGBA | rwIM3D_VERTEXUV)) {
            RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
            RwIm3DEnd();
        }
        quadCount = 0;
    }

    void PushQuad(const Vec3 &p0, const Vec3 &p1, const Vec3 &p2, const Vec3 &p3,
                  uint8_t r0, uint8_t g0, uint8_t b0, uint8_t a0,
                  uint8_t r1, uint8_t g1, uint8_t b1, uint8_t a1) {
        if (quadCount >= kBatchMaxQuads) Flush();
        RwIm3DVertex *v = &verts[quadCount * 6];

        // Tri 1: p0, p1, p2
        RwIm3DVertexSetPos(&v[0], p0.x, p0.y, p0.z);
        RwIm3DVertexSetRGBA(&v[0], r0, g0, b0, a0);
        RwIm3DVertexSetU(&v[0], 0.0f); RwIm3DVertexSetV(&v[0], 0.0f);

        RwIm3DVertexSetPos(&v[1], p1.x, p1.y, p1.z);
        RwIm3DVertexSetRGBA(&v[1], r0, g0, b0, a0);
        RwIm3DVertexSetU(&v[1], 1.0f); RwIm3DVertexSetV(&v[1], 0.0f);

        RwIm3DVertexSetPos(&v[2], p2.x, p2.y, p2.z);
        RwIm3DVertexSetRGBA(&v[2], r1, g1, b1, a1);
        RwIm3DVertexSetU(&v[2], 1.0f); RwIm3DVertexSetV(&v[2], 1.0f);

        // Tri 2: p0, p2, p3
        v[3] = v[0];
        v[4] = v[2];
        RwIm3DVertexSetPos(&v[5], p3.x, p3.y, p3.z);
        RwIm3DVertexSetRGBA(&v[5], r1, g1, b1, a1);
        RwIm3DVertexSetU(&v[5], 0.0f); RwIm3DVertexSetV(&v[5], 1.0f);

        quadCount++;
    }
};

QuadBatch g_batch;

bool ComputeHandheldPose(CPed *ped, Vec3 &outGrip, Vec3 &outTip, Vec3 &outDir, Vec3 &outFaceLight) {
    if (!ped || !ped->m_pRwObject || !ped->m_nFlags.bIsVisible) return false;

    ped->UpdateRpHAnim();
    RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump((RpClump *)ped->m_pRwObject);
    if (!hier) return false;
    RwMatrix *boneMats = RpHAnimHierarchyGetMatrixArray(hier);
    if (!boneMats) return false;

    // Right hand (24), Left hand (34), Head (8, fallback 5)
    int rHandIdx = RpHAnimIDGetIndex(hier, 24);
    int lHandIdx = RpHAnimIDGetIndex(hier, 34);
    if (rHandIdx < 0 && lHandIdx < 0) return false;

    const CMatrix &pm = ped->GetMatrix();
    Vec3 pedFwd = {pm.xy, pm.yy, pm.zy};
    float pfLen = sqrtf(pedFwd.x * pedFwd.x + pedFwd.y * pedFwd.y + pedFwd.z * pedFwd.z);
    if (pfLen > 0.001f) { pedFwd.x /= pfLen; pedFwd.y /= pfLen; pedFwd.z /= pfLen; }
    else { pedFwd = {0.0f, 1.0f, 0.0f}; }

    // Anchor right between BOTH hands (real-life two-handed grip in front of torso)
    Vec3 handCenter{};
    if (rHandIdx >= 0 && lHandIdx >= 0) {
        const RwMatrix &rm = boneMats[rHandIdx];
        const RwMatrix &lm = boneMats[lHandIdx];
        handCenter = {
            (rm.pos.x + lm.pos.x) * 0.5f + pedFwd.x * 0.04f,
            (rm.pos.y + lm.pos.y) * 0.5f + pedFwd.y * 0.04f,
            (rm.pos.z + lm.pos.z) * 0.5f,
        };
    } else {
        const RwMatrix &hm = boneMats[rHandIdx >= 0 ? rHandIdx : lHandIdx];
        handCenter = {hm.pos.x + pedFwd.x * 0.05f, hm.pos.y + pedFwd.y * 0.05f, hm.pos.z};
    }

    // Aim firework cleanly upward toward the sky (~74 degrees elevation, slightly forward away from face)
    Vec3 dir = {
        pedFwd.x * 0.28f,
        pedFwd.y * 0.28f,
        0.96f,
    };
    float dLen = sqrtf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (dLen > 0.001f) { dir.x /= dLen; dir.y /= dLen; dir.z /= dLen; }
    else { dir = {0.0f, 0.0f, 1.0f}; }
    outDir = dir;

    // Substantial real-life Roman candle / mortar tube held with both hands:
    // extends 0.20m below grip and 0.58m above grip (total 0.78m) pointing to the sky
    constexpr float kBelowGrip = 0.20f;
    constexpr float kAboveGrip = 0.58f;
    outGrip = {
        handCenter.x - dir.x * kBelowGrip,
        handCenter.y - dir.y * kBelowGrip,
        handCenter.z - dir.z * kBelowGrip,
    };
    outTip = {
        handCenter.x + dir.x * kAboveGrip,
        handCenter.y + dir.y * kAboveGrip,
        handCenter.z + dir.z * kAboveGrip,
    };

    // Place the warm flickering face light right in front of the player's face,
    // blended toward the glowing muzzle so face, chin, eyes, and both hands are lit up.
    int headIdx = RpHAnimIDGetIndex(hier, 8);
    if (headIdx < 0) headIdx = RpHAnimIDGetIndex(hier, 5);
    if (headIdx >= 0) {
        const RwMatrix &headM = boneMats[headIdx];
        Vec3 frontOfFace = {
            headM.pos.x + pedFwd.x * 0.40f,
            headM.pos.y + pedFwd.y * 0.40f,
            headM.pos.z + 0.06f,
        };
        outFaceLight = {
            outTip.x * 0.40f + frontOfFace.x * 0.60f,
            outTip.y * 0.40f + frontOfFace.y * 0.60f,
            outTip.z * 0.40f + frontOfFace.z * 0.60f,
        };
    } else {
        outFaceLight = {
            outTip.x - pedFwd.x * 0.05f,
            outTip.y - pedFwd.y * 0.05f,
            outTip.z + 0.15f,
        };
    }
    return true;
}

void RenderHandheldTube(const Vec3 &basePos, const Vec3 &tipPos, const Vec3 &dir) {
    Vec3 ref = (fabsf(dir.z) < 0.9f) ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{1.0f, 0.0f, 0.0f};
    Vec3 u = {
        dir.y * ref.z - dir.z * ref.y,
        dir.z * ref.x - dir.x * ref.z,
        dir.x * ref.y - dir.y * ref.x,
    };
    float uLen = sqrtf(u.x * u.x + u.y * u.y + u.z * u.z);
    if (uLen < 0.0001f) return;
    u.x /= uLen; u.y /= uLen; u.z /= uLen;
    Vec3 v = {
        dir.y * u.z - dir.z * u.y,
        dir.z * u.x - dir.x * u.z,
        dir.x * u.y - dir.y * u.x,
    };

    constexpr int kSides = 10;
    constexpr float kRadius = 0.026f;
    RwIm3DVertex strip[(kSides + 1) * 2];

    for (int i = 0; i <= kSides; ++i) {
        float ang = (kTwoPi * (float)i) / (float)kSides;
        float ca = cosf(ang) * kRadius;
        float sa = sinf(ang) * kRadius;
        Vec3 off = {u.x * ca + v.x * sa, u.y * ca + v.y * sa, u.z * ca + v.z * sa};

        // Festive crimson body -> warm gold glowing collar near the burning tip
        bool stripe = (i % 2 == 0);
        uint8_t br = stripe ? 210 : 145;
        uint8_t bg = stripe ? 32  : 20;
        uint8_t bb = stripe ? 42  : 28;

        RwIm3DVertexSetPos(&strip[i * 2],     basePos.x + off.x, basePos.y + off.y, basePos.z + off.z);
        RwIm3DVertexSetRGBA(&strip[i * 2],    br, bg, bb, 255);
        RwIm3DVertexSetU(&strip[i * 2], 0.0f); RwIm3DVertexSetV(&strip[i * 2], 0.0f);

        RwIm3DVertexSetPos(&strip[i * 2 + 1], tipPos.x + off.x, tipPos.y + off.y, tipPos.z + off.z);
        RwIm3DVertexSetRGBA(&strip[i * 2 + 1], 255, 205, 95, 255);
        RwIm3DVertexSetU(&strip[i * 2 + 1], 0.0f); RwIm3DVertexSetV(&strip[i * 2 + 1], 1.0f);
    }

    if (RwIm3DTransform(strip, (kSides + 1) * 2, nullptr, rwIM3D_VERTEXRGBA)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRISTRIP);
        RwIm3DEnd();
    }
}

CObject *SpawnVisualObject(int modelId, const Vec3 &pos) {
    if (modelId <= 0 || modelId >= 20000) return nullptr;
    CBaseModelInfo *mi = CModelInfo::GetModelInfo(modelId);
    if (!mi) return nullptr;
    if (!CStreaming::HasModelLoaded(modelId)) {
        if (!CStreaming::HasValidStreamEntry(modelId)) return nullptr;
        CStreaming::RequestModel(modelId, STRFLAG_MISSION_REQUIRED | STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(true);
    }
    if (!CStreaming::HasModelLoaded(modelId)) return nullptr;

    // Attach a shared non-collidable bounding-box CColModel for visual-only custom models
    // (hlk_krathong / hlk_lantern / vkrathong1..5) so CWorld::Add renders them through GTA:SA's
    // full world lighting & alpha pipeline without null CColModel derefs.
    if (!mi->HasColModel()) {
        static CColModel s_fallbackVisualCol;
        static bool s_fallbackColInited = false;
        if (!s_fallbackColInited) {
            s_fallbackColInited = true;
            s_fallbackVisualCol.SetBoundBoxMin(CVector(-1.5f, -1.5f, -1.5f));
            s_fallbackVisualCol.SetBoundBoxMax(CVector(1.5f, 1.5f, 1.5f));
            s_fallbackVisualCol.SetBoundOffset(CVector(0.0f, 0.0f, 0.0f));
            s_fallbackVisualCol.SetBoundRadius(2.6f);
            s_fallbackVisualCol.m_hasCollisionVolumes = 0;
            s_fallbackVisualCol.m_pColData = nullptr;
        }
        mi->SetColModel(&s_fallbackVisualCol, false);
    }

    CObject *obj = CObject::Create(modelId, false);
    if (!obj) return nullptr;
    obj->ObjectCreatedBy = MISSION_OBJECT;
    obj->SetUsesCollision(false);
    obj->m_nFlags.bIsVisible = true;
    obj->Teleport(CVector(pos.x, pos.y, pos.z), false);
    obj->SetOrientation(0.0f, 0.0f, 0.0f);
    if (!obj->m_pRwObject) {
        obj->CreateRwObject();
    }
    if (!obj->m_pRwObject) {
        delete obj;
        return nullptr;
    }
    CWorld::Add(obj);
    return obj;
}

void RenderSkyLanternMesh(const Vec3 &pos, float heading, float swayTilt, float flick) {
    // 3D glowing Thai Paper Sky Lantern (Kom Loi):
    // Narrow glowing bottom opening -> wide golden middle -> softly rounded warm amber dome top
    constexpr int kSides = 8;
    const float rBot = 0.16f, zBot = 0.00f;
    const float rMid = 0.30f, zMid = 0.36f;
    const float rTop = 0.24f, zTop = 0.66f;
    const float zCap = 0.74f;

    float cs = cosf(swayTilt), sn = sinf(swayTilt);
    auto makePt = [&](float lx, float ly, float lz) -> Vec3 {
        // Rotate around Z by heading, slight X tilt by sway
        float ch = cosf(heading), sh = sinf(heading);
        float rx = lx * ch - ly * sh;
        float ry = lx * sh + ly * ch;
        float rz = lz * cs - ry * sn;
        float ry2 = lz * sn + ry * cs;
        return {pos.x + rx, pos.y + ry2, pos.z + rz};
    };

    RwIm3DVertex lower[(kSides + 1) * 2];
    RwIm3DVertex upper[(kSides + 1) * 2];
    RwIm3DVertex cap[kSides * 3];

    uint8_t botR = 255, botG = FloatToByte(0.95f * flick), botB = FloatToByte(0.58f * flick);
    uint8_t midR = 255, midG = FloatToByte(0.78f * flick), midB = FloatToByte(0.24f * flick);
    uint8_t topR = FloatToByte(0.96f * flick), topG = FloatToByte(0.54f * flick), topB = FloatToByte(0.10f * flick);

    Vec3 apex = makePt(0.0f, 0.0f, zCap);
    for (int i = 0; i <= kSides; ++i) {
        float a = (kTwoPi * (float)i) / (float)kSides;
        float ca = cosf(a), sa = sinf(a);
        Vec3 pb = makePt(ca * rBot, sa * rBot, zBot);
        Vec3 pm = makePt(ca * rMid, sa * rMid, zMid);
        Vec3 pt = makePt(ca * rTop, sa * rTop, zTop);

        RwIm3DVertexSetPos(&lower[i * 2],     pb.x, pb.y, pb.z);
        RwIm3DVertexSetRGBA(&lower[i * 2],    botR, botG, botB, 235);
        RwIm3DVertexSetPos(&lower[i * 2 + 1], pm.x, pm.y, pm.z);
        RwIm3DVertexSetRGBA(&lower[i * 2 + 1], midR, midG, midB, 240);

        RwIm3DVertexSetPos(&upper[i * 2],     pm.x, pm.y, pm.z);
        RwIm3DVertexSetRGBA(&upper[i * 2],    midR, midG, midB, 240);
        RwIm3DVertexSetPos(&upper[i * 2 + 1], pt.x, pt.y, pt.z);
        RwIm3DVertexSetRGBA(&upper[i * 2 + 1], topR, topG, topB, 230);

        if (i < kSides) {
            float aNext = (kTwoPi * (float)(i + 1)) / (float)kSides;
            Vec3 pt2 = makePt(cosf(aNext) * rTop, sinf(aNext) * rTop, zTop);
            RwIm3DVertexSetPos(&cap[i * 3 + 0], apex.x, apex.y, apex.z);
            RwIm3DVertexSetRGBA(&cap[i * 3 + 0], topR, topG, topB, 225);
            RwIm3DVertexSetPos(&cap[i * 3 + 1], pt.x, pt.y, pt.z);
            RwIm3DVertexSetRGBA(&cap[i * 3 + 1], topR, topG, topB, 230);
            RwIm3DVertexSetPos(&cap[i * 3 + 2], pt2.x, pt2.y, pt2.z);
            RwIm3DVertexSetRGBA(&cap[i * 3 + 2], topR, topG, topB, 230);
        }
    }

    if (RwIm3DTransform(lower, (kSides + 1) * 2, nullptr, rwIM3D_VERTEXRGBA)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRISTRIP);
        RwIm3DEnd();
    }
    if (RwIm3DTransform(upper, (kSides + 1) * 2, nullptr, rwIM3D_VERTEXRGBA)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRISTRIP);
        RwIm3DEnd();
    }
    if (RwIm3DTransform(cap, kSides * 3, nullptr, rwIM3D_VERTEXRGBA)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
        RwIm3DEnd();
    }
}

void DestroyVisualObject(CObject *&obj, int32 &handle) {
    if (handle >= 0) {
        if (CObject *cur = CPools::GetObject(handle)) {
            if (cur == obj) {
                CWorld::Remove(cur);
                cur->RemoveFromMovingList();
                delete cur;
            }
        }
    }
    obj = nullptr;
    handle = -1;
}

bool GetPedHandsMidpoint(CPed *ped, Vec3 &outMid, Vec3 &outFwd, Vec3 &outHead) {
    if (!ped || !ped->m_pRwObject || !ped->m_nFlags.bIsVisible) return false;
    ped->UpdateRpHAnim();
    RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump((RpClump *)ped->m_pRwObject);
    if (!hier) return false;
    RwMatrix *boneMats = RpHAnimHierarchyGetMatrixArray(hier);
    if (!boneMats) return false;

    const CMatrix &pm = ped->GetMatrix();
    outFwd = {pm.xy, pm.yy, 0.0f};
    float fl = sqrtf(outFwd.x * outFwd.x + outFwd.y * outFwd.y);
    if (fl > 0.001f) { outFwd.x /= fl; outFwd.y /= fl; }
    else { outFwd = {0.0f, 1.0f, 0.0f}; }

    int rIdx = RpHAnimIDGetIndex(hier, 24);
    int lIdx = RpHAnimIDGetIndex(hier, 34);
    if (rIdx >= 0 && lIdx >= 0) {
        outMid = {
            (boneMats[rIdx].pos.x + boneMats[lIdx].pos.x) * 0.5f,
            (boneMats[rIdx].pos.y + boneMats[lIdx].pos.y) * 0.5f,
            (boneMats[rIdx].pos.z + boneMats[lIdx].pos.z) * 0.5f,
        };
    } else if (rIdx >= 0) {
        outMid = {boneMats[rIdx].pos.x, boneMats[rIdx].pos.y, boneMats[rIdx].pos.z};
    } else {
        CVector p = ped->GetPosition();
        outMid = {p.x + outFwd.x * 0.45f, p.y + outFwd.y * 0.45f, p.z + 0.1f};
    }

    int hIdx = RpHAnimIDGetIndex(hier, 8);
    if (hIdx < 0) hIdx = RpHAnimIDGetIndex(hier, 5);
    if (hIdx >= 0) {
        outHead = {boneMats[hIdx].pos.x, boneMats[hIdx].pos.y, boneMats[hIdx].pos.z};
    } else {
        CVector p = ped->GetPosition();
        outHead = {p.x, p.y, p.z + 0.65f};
    }
    return true;
}

} // namespace

void FloatKrathong(CPed *ped, int modelId) {
    if (!ped) return;
    int32 pedRef = CPools::GetPedRef(ped);
    if (pedRef < 0) return;

    int slot = -1;
    for (int i = 0; i < kMaxKrathongs; ++i) {
        if (!g_krathongs[i].alive) { slot = i; break; }
    }
    if (slot < 0) {
        slot = 0;
        DestroyVisualObject(g_krathongs[0].obj, g_krathongs[0].objHandle);
    }

    Vec3 mid{}, fwd{}, head{};
    if (!GetPedHandsMidpoint(ped, mid, fwd, head)) {
        CVector p = ped->GetPosition();
        mid = {p.x, p.y, p.z};
        fwd = {0.0f, 1.0f, 0.0f};
    }

    FloatingKrathong &k = g_krathongs[slot];
    k = FloatingKrathong{};
    k.alive = true;
    k.modelId = (modelId > 0) ? modelId : 15216;
    k.phase = 0;
    k.ped = ped;
    k.pedHandle = pedRef;
    k.pos = mid;
    k.driftDir = fwd;
    k.driftSpeed = RandRange(0.32f, 0.52f);
    k.phaseSeed = RandRange(0.0f, kTwoPi);
    k.heading = atan2f(-fwd.x, fwd.y);
    k.obj = SpawnVisualObject(k.modelId, mid);
    k.objHandle = k.obj ? CPools::GetObjectRef(k.obj) : -1;

    // Play Loy Krathong kneeling & holding animation from REALLIFE.ifp
    SampWorldPools::ApplyPlayerAnimation(ped, "REALLIFE", "lkd_kr_a", 4.1f, true, false, false, true, 0);
}

void ReleaseSkyLantern(CPed *ped, int modelId) {
    if (!ped) return;
    int32 pedRef = CPools::GetPedRef(ped);
    if (pedRef < 0) return;

    int slot = -1;
    for (int i = 0; i < kMaxLanterns; ++i) {
        if (!g_lanterns[i].alive) { slot = i; break; }
    }
    if (slot < 0) {
        slot = 0;
        DestroyVisualObject(g_lanterns[0].obj, g_lanterns[0].objHandle);
    }

    Vec3 mid{}, fwd{}, head{};
    if (!GetPedHandsMidpoint(ped, mid, fwd, head)) {
        CVector p = ped->GetPosition();
        mid = {p.x, p.y, p.z + 0.5f};
    }

    FloatingLantern &l = g_lanterns[slot];
    l = FloatingLantern{};
    l.alive = true;
    l.modelId = (modelId > 0) ? modelId : 15574;
    l.phase = 0;
    l.ped = ped;
    l.pedHandle = pedRef;
    l.pos = {mid.x, mid.y, mid.z + 0.18f};
    l.riseSpeed = RandRange(1.45f, 2.25f);
    l.swayAmp = RandRange(0.45f, 0.95f);
    l.swayFreq = RandRange(0.55f, 0.95f);
    l.phaseSeed = RandRange(0.0f, kTwoPi);
    l.heading = RandRange(0.0f, kTwoPi);
    l.obj = SpawnVisualObject(l.modelId, l.pos);
    l.objHandle = l.obj ? CPools::GetObjectRef(l.obj) : -1;

    // Play Loy Krathong sky lantern release animation from REALLIFE.ifp
    SampWorldPools::ApplyPlayerAnimation(ped, "REALLIFE", "lkd_khom", 4.1f, false, false, false, true, 0);
}

void SpawnSkyLanternAt(float x, float y, float z, int modelId) {
    int slot = -1;
    for (int i = 0; i < kMaxLanterns; ++i) {
        if (!g_lanterns[i].alive) { slot = i; break; }
    }
    if (slot < 0) {
        slot = 0;
        DestroyVisualObject(g_lanterns[0].obj, g_lanterns[0].objHandle);
    }
    FloatingLantern &l = g_lanterns[slot];
    l = FloatingLantern{};
    l.alive = true;
    l.modelId = (modelId > 0) ? modelId : 15574;
    l.phase = 1;
    l.pos = {x, y, z};
    l.riseSpeed = RandRange(1.35f, 2.35f);
    l.swayAmp = RandRange(0.55f, 1.15f);
    l.swayFreq = RandRange(0.45f, 0.90f);
    l.phaseSeed = RandRange(0.0f, kTwoPi);
    l.heading = RandRange(0.0f, kTwoPi);
    l.obj = SpawnVisualObject(l.modelId, l.pos);
    l.objHandle = l.obj ? CPools::GetObjectRef(l.obj) : -1;
}

void AttachHandheld(CPed *ped,
                    float durationSec,
                    int romanCandleShots,
                    Pattern shotPattern,
                    uint32_t sparkRgb) {
    if (!ped) return;
    int32 handle = CPools::GetPedRef(ped);
    if (handle < 0) return;

    // Reuse existing slot for this ped if present
    int slot = -1;
    for (int i = 0; i < kMaxHandhelds; ++i) {
        if (g_handhelds[i].alive && g_handhelds[i].pedHandle == handle) {
            slot = i;
            break;
        }
        if (!g_handhelds[i].alive && slot < 0) slot = i;
    }
    if (slot < 0) slot = 0;

    HandheldFirework &h = g_handhelds[slot];
    h = HandheldFirework{};
    h.alive = true;
    h.ped = ped;
    h.pedHandle = handle;
    h.duration = std::max(1.0f, durationSec);
    h.shotsRemaining = std::max(0, romanCandleShots);
    h.shotInterval = (romanCandleShots > 0) ? std::max(1.1f, (h.duration - 1.5f) / (float)romanCandleShots) : 999.0f;
    h.shotTimer = (romanCandleShots > 0) ? 1.4f : 999.0f;
    h.shotPattern = shotPattern;
    h.sparkColor = (sparkRgb != 0) ? RgbFromHex(sparkRgb) : Rgb{1.0f, 0.82f, 0.42f};
    h.pulseColor = h.sparkColor;

    // Two-handed front-carry upper-body pose (allows walking/turning while holding with both hands)
    SampWorldPools::ApplyPlayerAnimation(ped, "CARRY", "crry_prtial", 4.1f, true, false, false, true, 0);
}

void ClearHandheld(CPed *ped) {
    if (!ped) {
        for (int i = 0; i < kMaxHandhelds; ++i) {
            if (g_handhelds[i].alive) {
                if (CPed *p = CPools::GetPed(g_handhelds[i].pedHandle)) {
                    if (p == g_handhelds[i].ped) SampWorldPools::ClearPlayerAnimations(p);
                }
                g_handhelds[i].alive = false;
            }
        }
        return;
    }
    int32 handle = CPools::GetPedRef(ped);
    for (int i = 0; i < kMaxHandhelds; ++i) {
        if (g_handhelds[i].alive && g_handhelds[i].pedHandle == handle) {
            g_handhelds[i].alive = false;
            SampWorldPools::ClearPlayerAnimations(ped);
        }
    }
}

void Launch(float x, float y, float z,
            Pattern pattern,
            uint32_t primaryRgb,
            uint32_t secondaryRgb,
            float climbHeight) {
    if (pattern == Pattern::Finale) {
        const CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
        LaunchFinale(x, y, z, cam.Front.x, cam.Front.y);
        return;
    }

    for (int i = 0; i < kMaxShells; ++i) {
        if (!g_shells[i].alive) {
            RocketShell &s = g_shells[i];
            s = RocketShell{};
            s.alive = true;
            s.pos = {x, y, z + 0.4f};
            s.fuseTime = RandRange(1.15f, 1.55f);
            float avgVz = climbHeight / s.fuseTime;
            // Launch slightly faster than average so gravity slows it cleanly into the apex
            s.vel = {
                RandRange(-1.4f, 1.4f),
                RandRange(-1.4f, 1.4f),
                avgVz + 0.5f * 6.0f * s.fuseTime,
            };
            s.wobblePhase = RandRange(0.0f, kTwoPi);
            s.wobbleAmp = RandRange(0.9f, 1.8f);
            s.pattern = pattern;
            GetSignaturePalette(pattern, primaryRgb, secondaryRgb, s.primary, s.secondary);
            QueueSound(1095, s.pos, 0.0f); // Subtle launch pop
            return;
        }
    }
}

void LaunchFinale(float x, float y, float z, float dirX, float dirY) {
    float len = sqrtf(dirX * dirX + dirY * dirY);
    float rx = 1.0f, ry = 0.0f;
    if (len > 0.001f) {
        rx = -dirY / len;
        ry = dirX / len;
    }

    // Wave 1: Left -> Right Chrysanthemum fan
    ScheduleLaunch(0.00f, x - rx * 18.0f, y - ry * 18.0f, z, Pattern::Chrysanthemum, 0xFF2E54, 0xFFE699, 32.0f);
    ScheduleLaunch(0.28f, x,              y,              z, Pattern::Chrysanthemum, 0x2BE7FF, 0xFFFFFF, 37.0f);
    ScheduleLaunch(0.56f, x + rx * 18.0f, y + ry * 18.0f, z, Pattern::Chrysanthemum, 0xB84DFF, 0x66F0FF, 32.0f);

    // Wave 2: Twin Saturn rings flanking a central Heart
    ScheduleLaunch(1.65f, x - rx * 20.0f, y - ry * 20.0f, z, Pattern::Saturn, 0x2CE8FF, 0xFFCC4D, 35.0f);
    ScheduleLaunch(1.85f, x + rx * 20.0f, y + ry * 20.0f, z, Pattern::Saturn, 0xFF47C2, 0x8CF6FF, 35.0f);
    ScheduleLaunch(2.15f, x,              y,              z, Pattern::Heart,  0xFF2D75, 0xFFB3D9, 40.0f);

    // Wave 3: Golden Palm pair + Star centerpiece
    ScheduleLaunch(3.30f, x - rx * 14.0f, y - ry * 14.0f, z, Pattern::Palm, 0xFFBE44, 0xFF6A2B, 34.0f);
    ScheduleLaunch(3.45f, x + rx * 14.0f, y + ry * 14.0f, z, Pattern::Palm, 0xFFBE44, 0xFF6A2B, 34.0f);
    ScheduleLaunch(3.75f, x,              y,              z, Pattern::Star, 0xFFE055, 0x7EE8FF, 42.0f);

    // Wave 4: High Grand Finale Golden Brocade / Willow + Multicolor Climax
    ScheduleLaunch(4.90f, x - rx * 22.0f, y - ry * 22.0f, z, Pattern::Willow,        0xFFD266, 0xFFF3C4, 38.0f);
    ScheduleLaunch(5.05f, x + rx * 22.0f, y + ry * 22.0f, z, Pattern::Willow,        0xFFD266, 0xFFF3C4, 38.0f);
    ScheduleLaunch(5.20f, x - rx * 10.0f, y - ry * 10.0f, z, Pattern::Chrysanthemum, 0x3DFF88, 0xFFF29A, 42.0f);
    ScheduleLaunch(5.30f, x + rx * 10.0f, y + ry * 10.0f, z, Pattern::Chrysanthemum, 0xFF3864, 0xFFFFFF, 42.0f);
    ScheduleLaunch(5.45f, x,              y,              z, Pattern::Willow,        0xFFD966, 0xFFFFFF, 48.0f);
}

void Update(float dtSeconds) {
    if (dtSeconds <= 0.0f) return;
    if (dtSeconds > 0.05f) dtSeconds = 0.05f; // Clamp lag spikes

    // 1. Scheduled finale launches
    for (int i = 0; i < kMaxScheduled; ++i) {
        if (!g_scheduled[i].alive) continue;
        g_scheduled[i].delay -= dtSeconds;
        if (g_scheduled[i].delay <= 0.0f) {
            ScheduledLaunch s = g_scheduled[i];
            g_scheduled[i].alive = false;
            Launch(s.pos.x, s.pos.y, s.pos.z, s.pattern, s.primaryHex, s.secondaryHex, s.climbHeight);
        }
    }

    // 2. Speed-of-sound delayed audio events
    for (int i = 0; i < kMaxPendingSounds; ++i) {
        if (!g_sounds[i].alive) continue;
        g_sounds[i].delay -= dtSeconds;
        if (g_sounds[i].delay <= 0.0f) {
            PendingSound snd = g_sounds[i];
            g_sounds[i].alive = false;
            CVector p(snd.pos.x, snd.pos.y, snd.pos.z);
            AudioEngine.ReportMissionAudioEvent(snd.soundId, p);
        }
    }

    // 3. Ascending rocket shells
    for (int i = 0; i < kMaxShells; ++i) {
        RocketShell &s = g_shells[i];
        if (!s.alive) continue;

        s.age += dtSeconds;
        s.vel.z -= 6.0f * dtSeconds;
        float sway = sinf(s.age * 11.0f + s.wobblePhase) * s.wobbleAmp;
        float swayY = cosf(s.age * 9.5f + s.wobblePhase) * s.wobbleAmp;
        s.pos.x += (s.vel.x + sway) * dtSeconds;
        s.pos.y += (s.vel.y + swayY) * dtSeconds;
        s.pos.z += s.vel.z * dtSeconds;

        // Emit warm golden ascending ember trail
        s.trailAccum += dtSeconds;
        while (s.trailAccum >= 0.018f) {
            s.trailAccum -= 0.018f;
            Particle *p = AllocParticle();
            InitParticleTrail(*p, s.pos);
            p->vel = {
                RandRange(-1.1f, 1.1f),
                RandRange(-1.1f, 1.1f),
                RandRange(-2.5f, -0.5f),
            };
            p->color = {1.0f, 0.85f, 0.48f};
            p->maxLife = RandRange(0.35f, 0.65f);
            p->size = RandRange(0.38f, 0.62f);
            p->drag = 2.0f;
            p->gravity = 1.8f;
            p->ribbonWidth = 0.0f;
            p->twinkle = false;
            p->coolToEmber = true;
            p->phase = RandRange(0.0f, kTwoPi);
        }

        if (s.age >= s.fuseTime) {
            RocketShell copy = s;
            s.alive = false;
            DetonateShell(copy);
        }
    }

    // 4. Detonation flashes + real dynamic world point lights (distance-gated to protect 32-light budget)
    const CVector camPosNow = TheCamera.GetPosition();
    for (int i = 0; i < kMaxFlashes; ++i) {
        DetonationFlash &f = g_flashes[i];
        if (!f.alive) continue;
        f.age += dtSeconds;
        if (f.age >= f.duration) {
            f.alive = false;
            continue;
        }
        float dx = f.pos.x - camPosNow.x;
        float dy = f.pos.y - camPosNow.y;
        float dz = f.pos.z - camPosNow.z;
        if (dx * dx + dy * dy + dz * dz > 190.0f * 190.0f) continue;

        float t = f.age / f.duration;
        float intensity = (1.0f - t) * (1.0f - t);
        // Light up surrounding buildings, trees, ground, and players in the firework's color
        CPointLights::AddLight(
            CPointLights::PLTYPE_POINTLIGHT,
            CVector(f.pos.x, f.pos.y, f.pos.z),
            CVector(0.0f, 0.0f, 0.0f),
            f.lightRange * (0.65f + 0.35f * (1.0f - t)),
            f.color.r * intensity,
            f.color.g * intensity,
            f.color.b * intensity,
            CPointLights::FOGEFF_OFF,
            false,
            nullptr);
    }

    // 5. Handheld fireworks (sparkler spray + face dynamic point light + Roman candle launches)
    static const Pattern kCyclePatterns[5] = {
        Pattern::Chrysanthemum, Pattern::Saturn, Pattern::Willow, Pattern::Heart, Pattern::Star
    };
    for (int i = 0; i < kMaxHandhelds; ++i) {
        HandheldFirework &h = g_handhelds[i];
        if (!h.alive) continue;

        CPed *ped = CPools::GetPed(h.pedHandle);
        if (!ped || ped != h.ped) {
            h.alive = false;
            continue;
        }

        h.age += dtSeconds;
        if (h.age >= h.duration) {
            h.alive = false;
            SampWorldPools::ClearPlayerAnimations(ped);
            continue;
        }

        h.hasPose = ComputeHandheldPose(ped, h.gripPos, h.tipPos, h.tubeDir, h.faceLightPos);
        if (!h.hasPose) continue;

        // Flickering warm glow illuminating the player's face, chest, and nearby ground
        float fadeOut = (h.duration - h.age < 0.8f) ? Clamp01((h.duration - h.age) / 0.8f) : 1.0f;
        float flicker = 0.82f + 0.16f * sinf(h.age * 47.0f) + 0.12f * sinf(h.age * 79.0f + 1.3f);
        if (h.pulseTimer > 0.0f) {
            h.pulseTimer = std::max(0.0f, h.pulseTimer - dtSeconds);
        }
        float pulseMix = Clamp01(h.pulseTimer / 0.35f);
        Rgb lightCol = LerpRgb(h.sparkColor, h.pulseColor, pulseMix);
        float intensity = (0.95f + 0.55f * pulseMix) * flicker * fadeOut;

        // Primary face-illuminating point light placed slightly in front of the player's face
        CPointLights::AddLight(
            CPointLights::PLTYPE_POINTLIGHT,
            CVector(h.faceLightPos.x, h.faceLightPos.y, h.faceLightPos.z),
            CVector(0.0f, 0.0f, 0.0f),
            7.5f + 3.5f * pulseMix,
            std::min(1.0f, lightCol.r * intensity),
            std::min(1.0f, lightCol.g * intensity),
            std::min(1.0f, lightCol.b * intensity),
            CPointLights::FOGEFF_OFF,
            false,
            nullptr);

        // Continuous crackling sparkler spray from the burning tip
        h.sparkAccum += dtSeconds;
        while (h.sparkAccum >= 0.014f) {
            h.sparkAccum -= 0.014f;
            Particle *p = AllocParticle();
            InitParticleTrail(*p, h.tipPos);
            Vec3 rnd = RandomUnitSphere();
            float spd = RandRange(1.4f, 4.2f);
            p->vel = {
                h.tubeDir.x * 1.8f + rnd.x * spd,
                h.tubeDir.y * 1.8f + rnd.y * spd,
                h.tubeDir.z * 1.8f + rnd.z * spd,
            };
            p->color = (Rand01() < 0.25f) ? Rgb{1.0f, 0.98f, 0.92f} : lightCol;
            p->maxLife = RandRange(0.22f, 0.52f);
            p->size = RandRange(0.11f, 0.22f);
            p->drag = 2.6f;
            p->gravity = 4.2f;
            p->ribbonWidth = 0.045f;
            p->trailSampleInterval = 0.018f;
            p->twinkle = true;
            p->coolToEmber = true;
            p->phase = RandRange(0.0f, kTwoPi);
        }

        // Roman candle shot launched straight from the burning tip in the player's hand
        if (h.shotsRemaining > 0) {
            h.shotTimer -= dtSeconds;
            if (h.shotTimer <= 0.0f) {
                h.shotTimer = h.shotInterval;
                Pattern nextPat = (h.shotPattern == Pattern::Finale)
                                      ? kCyclePatterns[(5 - h.shotsRemaining) % 5]
                                      : h.shotPattern;
                h.shotsRemaining--;

                Rgb pCol, sCol;
                GetSignaturePalette(nextPat, 0, 0, pCol, sCol);
                h.pulseColor = pCol;
                h.pulseTimer = 0.35f;

                Launch(h.tipPos.x, h.tipPos.y, h.tipPos.z, nextPat, 0, 0, RandRange(28.0f, 36.0f));
                // Aim the newly spawned shell along the skyward firework tube direction
                for (int sIdx = kMaxShells - 1; sIdx >= 0; --sIdx) {
                    if (g_shells[sIdx].alive && g_shells[sIdx].age == 0.0f) {
                        float spd = sqrtf(g_shells[sIdx].vel.x * g_shells[sIdx].vel.x +
                                          g_shells[sIdx].vel.y * g_shells[sIdx].vel.y +
                                          g_shells[sIdx].vel.z * g_shells[sIdx].vel.z);
                        g_shells[sIdx].pos = h.tipPos;
                        g_shells[sIdx].vel = {
                            h.tubeDir.x * spd + RandRange(-1.0f, 1.0f),
                            h.tubeDir.y * spd + RandRange(-1.0f, 1.0f),
                            h.tubeDir.z * spd,
                        };
                        break;
                    }
                }
                SpawnFlash(h.tipPos, pCol, 0.16f, 1.8f, 16.0f);
            }
        }
    }

    // 6. Floating Krathongs (kneeling hold -> water release -> smooth wave bobbing & drift)
    int krathongLightsUsed = 0;
    for (int i = 0; i < kMaxKrathongs; ++i) {
        FloatingKrathong &k = g_krathongs[i];
        if (!k.alive) continue;
        k.age += dtSeconds;
        if (k.age >= k.maxLife) {
            DestroyVisualObject(k.obj, k.objHandle);
            k.alive = false;
            continue;
        }

        CObject *obj = (k.objHandle >= 0) ? CPools::GetObject(k.objHandle) : nullptr;
        if (obj != k.obj) obj = nullptr;

        if (k.phase == 0 || k.phase == 1) {
            CPed *ped = (k.pedHandle >= 0) ? CPools::GetPed(k.pedHandle) : nullptr;
            if (!ped || ped != k.ped) {
                k.phase = 2;
            } else {
                Vec3 mid{}, fwd{}, head{};
                if (GetPedHandsMidpoint(ped, mid, fwd, head)) {
                    k.driftDir = fwd;
                    if (k.phase == 0) {
                        // Holding krathong between both hands while kneeling (0..2.2s)
                        k.pos = {mid.x + fwd.x * 0.14f, mid.y + fwd.y * 0.14f, mid.z + 0.05f};
                        if (k.age >= 2.2f) {
                            k.phase = 1;
                            k.startPos = k.pos;
                            float tx = mid.x + fwd.x * 1.15f;
                            float ty = mid.y + fwd.y * 1.15f;
                            float wz = 0.0f;
                            if (!CWaterLevel::GetWaterLevel(tx, ty, ped->GetPosition().z, &wz, true, nullptr)) {
                                wz = ped->GetPosition().z - 0.88f;
                            }
                            k.targetWaterPos = {tx, ty, wz};
                            if (!k.switchedToB) {
                                k.switchedToB = true;
                                SampWorldPools::ApplyPlayerAnimation(ped, "REALLIFE", "lkd_kr_b", 4.1f, false, false, false, false, 0);
                            }
                        }
                    } else {
                        // Smoothly lowering onto the water surface (2.2s..3.3s)
                        float u = Clamp01((k.age - 2.2f) / 1.1f);
                        float ease = u * u * (3.0f - 2.0f * u);
                        k.pos = {
                            k.startPos.x + (k.targetWaterPos.x - k.startPos.x) * ease,
                            k.startPos.y + (k.targetWaterPos.y - k.startPos.y) * ease,
                            k.startPos.z + (k.targetWaterPos.z - k.startPos.z) * ease,
                        };
                        if (u >= 1.0f) {
                            k.phase = 2;
                            SampWorldPools::ClearPlayerAnimations(ped);
                            k.ped = nullptr;
                            k.pedHandle = -1;
                        }
                    }

                    // Warm candlelight glow illuminating the krathong petals, player's hands & face
                    float flick = 0.88f + 0.12f * sinf(k.age * 29.0f + k.phaseSeed);
                    CPointLights::AddLight(
                        CPointLights::PLTYPE_POINTLIGHT,
                        CVector(k.pos.x, k.pos.y, k.pos.z + 0.24f),
                        CVector(0.0f, 0.0f, 0.0f),
                        5.2f,
                        1.0f * flick, 0.78f * flick, 0.34f * flick,
                        CPointLights::FOGEFF_OFF,
                        false,
                        nullptr);
                }
            }
        } else {
            // Gently drifting outward & bobbing on the water surface
            k.pos.x += (k.driftDir.x * k.driftSpeed + kWind.x * 0.12f) * dtSeconds;
            k.pos.y += (k.driftDir.y * k.driftSpeed + kWind.y * 0.12f) * dtSeconds;
            float kdx = k.pos.x - camPosNow.x;
            float kdy = k.pos.y - camPosNow.y;
            float distSq = kdx * kdx + kdy * kdy;
            if (distSq < 140.0f * 140.0f) {
                float wz = 0.0f;
                if (CWaterLevel::GetWaterLevel(k.pos.x, k.pos.y, k.pos.z + 1.0f, &wz, true, nullptr)) {
                    k.pos.z = wz + 0.03f + sinf(k.age * 2.4f + k.phaseSeed) * 0.035f;
                }
            }
            k.heading += 0.12f * dtSeconds;

            // Cap floating water point lights (max 4 within 24m) so car headlights/streetlights aren't starved
            if (krathongLightsUsed < 4 && distSq < 24.0f * 24.0f) {
                krathongLightsUsed++;
                float flick = 0.86f + 0.14f * sinf(k.age * 23.0f + k.phaseSeed);
                CPointLights::AddLight(
                    CPointLights::PLTYPE_POINTLIGHT,
                    CVector(k.pos.x, k.pos.y, k.pos.z + 0.22f),
                    CVector(0.0f, 0.0f, 0.0f),
                    4.0f,
                    0.95f * flick, 0.72f * flick, 0.28f * flick,
                    CPointLights::FOGEFF_OFF,
                    false,
                    nullptr);
            }
        }

        if (obj) {
            obj->Teleport(CVector(k.pos.x, k.pos.y, k.pos.z), false);
            float tiltX = (k.phase == 2) ? sinf(k.age * 1.9f + k.phaseSeed) * 0.06f : 0.0f;
            float tiltY = (k.phase == 2) ? cosf(k.age * 1.5f + k.phaseSeed) * 0.06f : 0.0f;
            obj->SetOrientation(tiltX, tiltY, k.heading);
            obj->UpdateRwMatrix();
            obj->UpdateRwFrame();
        }
    }

    // 7. Floating Sky Lanterns (REALLIFE:lkd_khom hold -> warm rise into the night sky)
    for (int i = 0; i < kMaxLanterns; ++i) {
        FloatingLantern &l = g_lanterns[i];
        if (!l.alive) continue;
        l.age += dtSeconds;
        if (l.age >= l.maxLife) {
            DestroyVisualObject(l.obj, l.objHandle);
            l.alive = false;
            continue;
        }

        CObject *obj = (l.objHandle >= 0) ? CPools::GetObject(l.objHandle) : nullptr;
        if (obj != l.obj) obj = nullptr;

        if (l.phase == 0) {
            CPed *ped = (l.pedHandle >= 0) ? CPools::GetPed(l.pedHandle) : nullptr;
            if (!ped || ped != l.ped) {
                l.phase = 1;
            } else {
                Vec3 mid{}, fwd{}, head{};
                if (GetPedHandsMidpoint(ped, mid, fwd, head)) {
                    l.pos = {mid.x + fwd.x * 0.16f, mid.y + fwd.y * 0.16f, mid.z + 0.24f};
                    // Warm golden lantern glow lighting up the player's face & hands
                    float flick = 0.88f + 0.12f * sinf(l.age * 21.0f + l.phaseSeed);
                    CPointLights::AddLight(
                        CPointLights::PLTYPE_POINTLIGHT,
                        CVector(l.pos.x, l.pos.y, l.pos.z + 0.10f),
                        CVector(0.0f, 0.0f, 0.0f),
                        6.8f,
                        1.0f * flick, 0.74f * flick, 0.26f * flick,
                        CPointLights::FOGEFF_OFF,
                        false,
                        nullptr);
                }
                if (l.age >= 2.2f) {
                    l.phase = 1;
                    SampWorldPools::ClearPlayerAnimations(ped);
                    l.ped = nullptr;
                    l.pedHandle = -1;
                }
            }
        } else {
            l.pos.x += (kWind.x * 0.55f + sinf(l.age * l.swayFreq + l.phaseSeed) * l.swayAmp) * dtSeconds;
            l.pos.y += (kWind.y * 0.55f + cosf(l.age * l.swayFreq * 0.85f + l.phaseSeed) * l.swayAmp) * dtSeconds;
            l.pos.z += l.riseSpeed * dtSeconds;
            l.heading += 0.22f * dtSeconds;
        }

        if (obj) {
            obj->Teleport(CVector(l.pos.x, l.pos.y, l.pos.z), false);
            float swayTilt = (l.phase == 1) ? sinf(l.age * l.swayFreq + l.phaseSeed) * 0.08f : 0.0f;
            obj->SetOrientation(swayTilt, 0.0f, l.heading);
            obj->UpdateRwMatrix();
            obj->UpdateRwFrame();
        }
    }

    // 8. Sparks & ribbons physics
    for (int i = 0; i < kMaxParticles; ++i) {
        Particle &p = g_particles[i];
        if (!p.alive) continue;

        p.age += dtSeconds;
        if (p.age >= p.maxLife) {
            p.alive = false;
            continue;
        }

        // Secondary crackle pop near end of life
        if (p.crackleOnEnd && !p.hasCrackled && (p.age / p.maxLife) >= 0.82f) {
            p.hasCrackled = true;
            SpawnCrackleBurst(p.pos);
        }

        float damp = expf(-p.drag * dtSeconds);
        p.vel.x *= damp;
        p.vel.y *= damp;
        p.vel.z = p.vel.z * damp - p.gravity * dtSeconds;

        p.pos.x += (p.vel.x + kWind.x) * dtSeconds;
        p.pos.y += (p.vel.y + kWind.y) * dtSeconds;
        p.pos.z += p.vel.z * dtSeconds;

        if (p.ribbonWidth > 0.0f) {
            p.trailTimer += dtSeconds;
            if (p.trailTimer >= p.trailSampleInterval) {
                p.trailTimer = 0.0f;
                int shiftCount = std::min(p.trailCount, kMaxTrailPts - 1);
                for (int k = shiftCount; k > 0; --k) {
                    p.trail[k] = p.trail[k - 1];
                }
                p.trail[0] = p.pos;
                if (p.trailCount < kMaxTrailPts) p.trailCount++;
            } else {
                p.trail[0] = p.pos;
            }
        }
    }
}

void Render3D() {
    // Early out if nothing active
    bool anyActive = false;
    for (int i = 0; i < kMaxParticles; ++i) {
        if (g_particles[i].alive) { anyActive = true; break; }
    }
    if (!anyActive) {
        for (int i = 0; i < kMaxShells; ++i) {
            if (g_shells[i].alive) { anyActive = true; break; }
        }
    }
    if (!anyActive) {
        for (int i = 0; i < kMaxFlashes; ++i) {
            if (g_flashes[i].alive) { anyActive = true; break; }
        }
    }
    if (!anyActive) {
        for (int i = 0; i < kMaxHandhelds; ++i) {
            if (g_handhelds[i].alive && g_handhelds[i].hasPose) { anyActive = true; break; }
        }
    }
    if (!anyActive) {
        for (int i = 0; i < kMaxKrathongs; ++i) {
            if (g_krathongs[i].alive) { anyActive = true; break; }
        }
    }
    if (!anyActive) {
        for (int i = 0; i < kMaxLanterns; ++i) {
            if (g_lanterns[i].alive) { anyActive = true; break; }
        }
    }
    if (!anyActive) return;

    // 0. Draw opaque 3D handheld firework tubes first (with depth write enabled)
    bool anyHandheld = false;
    for (int i = 0; i < kMaxHandhelds; ++i) {
        if (g_handhelds[i].alive && g_handhelds[i].hasPose) { anyHandheld = true; break; }
    }
    if (anyHandheld) {
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
        for (int i = 0; i < kMaxHandhelds; ++i) {
            if (g_handhelds[i].alive && g_handhelds[i].hasPose) {
                RenderHandheldTube(g_handhelds[i].gripPos, g_handhelds[i].tipPos, g_handhelds[i].tubeDir);
            }
        }
    }

    // 0b. Draw procedural glowing 3D Sky Lantern bodies when custom DFF wasn't loaded
    bool anyProcLantern = false;
    for (int i = 0; i < kMaxLanterns; ++i) {
        if (g_lanterns[i].alive && !g_lanterns[i].obj) { anyProcLantern = true; break; }
    }
    if (anyProcLantern) {
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
        for (int i = 0; i < kMaxLanterns; ++i) {
            const FloatingLantern &l = g_lanterns[i];
            if (!l.alive || l.obj) continue;
            float flick = 0.90f + 0.10f * sinf(l.age * 18.0f + l.phaseSeed);
            float swayTilt = (l.phase == 1) ? sinf(l.age * l.swayFreq + l.phaseSeed) * 0.08f : 0.0f;
            RenderSkyLanternMesh(l.pos, l.heading, swayTilt, flick);
        }
    }

    RwRaster *glowRaster = EnsureGlowRaster();
    if (!glowRaster) return;

    // Build orthonormal camera billboard basis
    const CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
    Vec3 camPos = {cam.Source.x, cam.Source.y, cam.Source.z};
    Vec3 fwd = {cam.Front.x, cam.Front.y, cam.Front.z};
    float fLen = sqrtf(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z);
    if (fLen < 0.0001f) return;
    fwd.x /= fLen; fwd.y /= fLen; fwd.z /= fLen;

    Vec3 upRef = {0.0f, 0.0f, 1.0f};
    if (fabsf(fwd.z) > 0.98f) upRef = {0.0f, 1.0f, 0.0f};

    // right = normalize(cross(fwd, upRef))
    Vec3 right = {
        fwd.y * upRef.z - fwd.z * upRef.y,
        fwd.z * upRef.x - fwd.x * upRef.z,
        fwd.x * upRef.y - fwd.y * upRef.x,
    };
    float rLen = sqrtf(right.x * right.x + right.y * right.y + right.z * right.z);
    if (rLen < 0.0001f) return;
    right.x /= rLen; right.y /= rLen; right.z /= rLen;

    // up = cross(right, fwd)
    Vec3 up = {
        right.y * fwd.z - right.z * fwd.y,
        right.z * fwd.x - right.x * fwd.z,
        right.x * fwd.y - right.y * fwd.x,
    };

    // Pure RenderWare additive glow state
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)glowRaster);

    g_batch.quadCount = 0;

    auto pushBillboard = [&](const Vec3 &center, float radius,
                             uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        // Behind-camera frustum cull (saves GPU vertex work when looking away from fireworks)
        float vx = center.x - camPos.x;
        float vy = center.y - camPos.y;
        float vz = center.z - camPos.z;
        if (vx * fwd.x + vy * fwd.y + vz * fwd.z < -radius) return;

        Vec3 rx = {right.x * radius, right.y * radius, right.z * radius};
        Vec3 uy = {up.x * radius, up.y * radius, up.z * radius};
        Vec3 p0 = {center.x - rx.x + uy.x, center.y - rx.y + uy.y, center.z - rx.z + uy.z};
        Vec3 p1 = {center.x + rx.x + uy.x, center.y + rx.y + uy.y, center.z + rx.z + uy.z};
        Vec3 p2 = {center.x + rx.x - uy.x, center.y + rx.y - uy.y, center.z + rx.z - uy.z};
        Vec3 p3 = {center.x - rx.x - uy.x, center.y - rx.y - uy.y, center.z - rx.z - uy.z};
        g_batch.PushQuad(p0, p1, p2, p3, r, g, b, a, r, g, b, a);
    };

    // 1. Detonation core flashes
    for (int i = 0; i < kMaxFlashes; ++i) {
        const DetonationFlash &f = g_flashes[i];
        if (!f.alive) continue;
        float t = Clamp01(f.age / f.duration);
        float rad = f.maxRadius * (0.25f + 0.75f * sqrtf(t));
        float alpha = (1.0f - t) * (1.0f - t);
        // Outer colored bloom
        pushBillboard(f.pos, rad,
                      FloatToByte(f.color.r), FloatToByte(f.color.g), FloatToByte(f.color.b),
                      FloatToByte(alpha * 0.78f));
        // Inner white-hot flash
        pushBillboard(f.pos, rad * 0.48f, 255, 255, 255, FloatToByte(alpha));
    }

    // 2. Ascending rocket heads & handheld burning tips
    for (int i = 0; i < kMaxShells; ++i) {
        const RocketShell &s = g_shells[i];
        if (!s.alive) continue;
        pushBillboard(s.pos, 1.35f, 255, 225, 160, 210);
        pushBillboard(s.pos, 0.65f, 255, 255, 255, 255);
    }
    for (int i = 0; i < kMaxHandhelds; ++i) {
        const HandheldFirework &h = g_handhelds[i];
        if (!h.alive || !h.hasPose) continue;
        float flick = 0.85f + 0.15f * sinf(h.age * 61.0f);
        float pulseMix = Clamp01(h.pulseTimer / 0.35f);
        Rgb c = LerpRgb(h.sparkColor, h.pulseColor, pulseMix);
        // Soft warm outer halo + blinding white sparkler core at the tip
        pushBillboard(h.tipPos, (0.62f + 0.25f * pulseMix) * flick,
                      FloatToByte(c.r), FloatToByte(c.g), FloatToByte(c.b), 220);
        pushBillboard(h.tipPos, 0.26f * flick, 255, 255, 255, 255);
    }

    // 2b. Warm additive candle halos on floating Krathongs & Sky Lanterns
    for (int i = 0; i < kMaxKrathongs; ++i) {
        const FloatingKrathong &k = g_krathongs[i];
        if (!k.alive) continue;
        float flick = 0.88f + 0.12f * sinf(k.age * 27.0f + k.phaseSeed);
        Vec3 candlePos = {k.pos.x, k.pos.y, k.pos.z + 0.24f};
        pushBillboard(candlePos, 0.65f * flick, 255, 200, 90, 175);
        pushBillboard(candlePos, 0.22f * flick, 255, 250, 225, 235);
    }
    for (int i = 0; i < kMaxLanterns; ++i) {
        const FloatingLantern &l = g_lanterns[i];
        if (!l.alive) continue;
        float flick = 0.90f + 0.10f * sinf(l.age * 18.0f + l.phaseSeed);
        Vec3 flamePos = {l.pos.x, l.pos.y, l.pos.z + 0.18f};
        pushBillboard(flamePos, 1.35f * flick, 255, 195, 70, 160);
        pushBillboard(flamePos, 0.55f * flick, 255, 240, 165, 220);
    }

    // 3. Particles (tapered ribbons + glowing heads)
    const Rgb kWhiteHot = {1.0f, 0.99f, 0.95f};
    const Rgb kDeepEmber = {1.0f, 0.34f, 0.06f};

    for (int i = 0; i < kMaxParticles; ++i) {
        const Particle &p = g_particles[i];
        if (!p.alive) continue;

        float t = Clamp01(p.age / p.maxLife);

        // 3-Stage color temperature curve: White-Hot -> Vivid Color -> Cooling Ember
        Rgb col;
        if (t < 0.14f) {
            col = LerpRgb(kWhiteHot, p.color, t / 0.14f);
        } else if (p.coolToEmber && t > 0.70f) {
            col = LerpRgb(p.color, kDeepEmber, (t - 0.70f) / 0.30f);
        } else {
            col = p.color;
        }

        // Smooth fade-out + late-life twinkle shimmer
        float alpha = (t < 0.55f) ? 1.0f : Clamp01(1.0f - (t - 0.55f) / 0.45f);
        alpha *= alpha;
        if (p.twinkle && t > 0.42f) {
            float shimmer = 0.55f + 0.45f * sinf(p.age * 34.0f + p.phase);
            alpha *= shimmer;
        }
        if (alpha < 0.015f) continue;

        // Tapered streak ribbon behind spark
        if (p.ribbonWidth > 0.0f && p.trailCount >= 2) {
            for (int k = 0; k < p.trailCount - 1; ++k) {
                const Vec3 &aPos = p.trail[k];
                const Vec3 &bPos = p.trail[k + 1];
                Vec3 seg = {bPos.x - aPos.x, bPos.y - aPos.y, bPos.z - aPos.z};
                float segLen = sqrtf(seg.x * seg.x + seg.y * seg.y + seg.z * seg.z);
                if (segLen < 0.01f) continue;

                // Camera-facing perpendicular vector for the ribbon segment
                Vec3 view = {aPos.x - camPos.x, aPos.y - camPos.y, aPos.z - camPos.z};
                Vec3 side = {
                    seg.y * view.z - seg.z * view.y,
                    seg.z * view.x - seg.x * view.z,
                    seg.x * view.y - seg.y * view.x,
                };
                float sLen = sqrtf(side.x * side.x + side.y * side.y + side.z * side.z);
                if (sLen < 0.0001f) continue;
                side.x /= sLen; side.y /= sLen; side.z /= sLen;

                float f0 = 1.0f - (float)k / (float)(p.trailCount - 1);
                float f1 = 1.0f - (float)(k + 1) / (float)(p.trailCount - 1);
                float w0 = p.ribbonWidth * f0 * (0.4f + 0.6f * (1.0f - t));
                float w1 = p.ribbonWidth * f1 * (0.4f + 0.6f * (1.0f - t));

                Vec3 q0 = {aPos.x - side.x * w0, aPos.y - side.y * w0, aPos.z - side.z * w0};
                Vec3 q1 = {aPos.x + side.x * w0, aPos.y + side.y * w0, aPos.z + side.z * w0};
                Vec3 q2 = {bPos.x + side.x * w1, bPos.y + side.y * w1, bPos.z + side.z * w1};
                Vec3 q3 = {bPos.x - side.x * w1, bPos.y - side.y * w1, bPos.z - side.z * w1};

                uint8_t cr = FloatToByte(col.r);
                uint8_t cg = FloatToByte(col.g);
                uint8_t cb = FloatToByte(col.b);
                uint8_t a0 = FloatToByte(alpha * f0 * 0.72f);
                uint8_t a1 = FloatToByte(alpha * f1 * 0.72f);
                g_batch.PushQuad(q0, q1, q2, q3, cr, cg, cb, a0, cr, cg, cb, a1);
            }
        }

        // Soft glowing star head (colored halo + bright core)
        float rad = p.size * (1.0f - 0.35f * t);
        uint8_t cr = FloatToByte(col.r);
        uint8_t cg = FloatToByte(col.g);
        uint8_t cb = FloatToByte(col.b);
        pushBillboard(p.pos, rad, cr, cg, cb, FloatToByte(alpha));
        if (rad >= 0.45f) {
            pushBillboard(p.pos, rad * 0.42f, 255, 255, 255, FloatToByte(alpha * 0.75f));
        }
    }

    g_batch.Flush();

    // Restore default RenderWare state
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    DefinedState();
}

void ResetAll() {
    for (int i = 0; i < kMaxParticles; ++i) g_particles[i].alive = false;
    for (int i = 0; i < kMaxShells; ++i) g_shells[i].alive = false;
    for (int i = 0; i < kMaxFlashes; ++i) g_flashes[i].alive = false;
    for (int i = 0; i < kMaxPendingSounds; ++i) g_sounds[i].alive = false;
    for (int i = 0; i < kMaxScheduled; ++i) g_scheduled[i].alive = false;
    for (int i = 0; i < kMaxHandhelds; ++i) g_handhelds[i].alive = false;
    for (int i = 0; i < kMaxKrathongs; ++i) {
        if (g_krathongs[i].alive) {
            DestroyVisualObject(g_krathongs[i].obj, g_krathongs[i].objHandle);
            g_krathongs[i].alive = false;
        }
    }
    for (int i = 0; i < kMaxLanterns; ++i) {
        if (g_lanterns[i].alive) {
            DestroyVisualObject(g_lanterns[i].obj, g_lanterns[i].objHandle);
            g_lanterns[i].alive = false;
        }
    }
    g_particleCursor = 0;
}

void Shutdown() {
    ResetAll();
    if (g_glowRaster) {
        RwRasterDestroy(g_glowRaster);
        g_glowRaster = nullptr;
    }
    g_glowInitTried = false;
}

void OnFestivalPacket(const uint8_t *data, size_t len, uint16_t localPlayerId) {
    if (!data || len < 2 || data[0] != 249) return;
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
    auto resolvePed = [&](uint16_t playerId) -> CPed * {
        if (playerId == 0xFFFF || playerId == localPlayerId) {
            return FindPlayerPed(-1);
        }
        return SampWorldPools::GetRemotePlayerPed(playerId);
    };

    switch (sub) {
        case 1: { // FEST_SUB_LAUNCH_FW
            uint8_t pat = 2;
            float x = 0, y = 0, z = 0, climb = 36.0f;
            uint32_t c1 = 0, c2 = 0;
            if (!readU8(pat) || !readF32(x) || !readF32(y) || !readF32(z)) return;
            if (!IsFiniteCoord(x, y, z)) return;
            readU32(c1);
            readU32(c2);
            readF32(climb);
            if (pat > (uint8_t)Pattern::Finale) pat = (uint8_t)Pattern::Chrysanthemum;
            if (!std::isfinite(climb) || climb < 8.0f || climb > 120.0f) climb = 36.0f;
            Launch(x, y, z, (Pattern)pat, c1, c2, climb);
            break;
        }
        case 2: { // FEST_SUB_LAUNCH_FINALE
            float x = 0, y = 0, z = 0, dx = 0, dy = 1.0f;
            if (!readF32(x) || !readF32(y) || !readF32(z)) return;
            if (!IsFiniteCoord(x, y, z)) return;
            readF32(dx);
            readF32(dy);
            if (!std::isfinite(dx) || !std::isfinite(dy)) { dx = 0.0f; dy = 1.0f; }
            LaunchFinale(x, y, z, dx, dy);
            break;
        }
        case 3: { // FEST_SUB_HANDHELD_FW
            uint16_t pid = 0xFFFF;
            float dur = 16.0f;
            uint8_t shots = 5, pat = (uint8_t)Pattern::Finale;
            uint32_t rgb = 0xFFD26A;
            if (!readU16(pid)) return;
            readF32(dur);
            readU8(shots);
            readU8(pat);
            readU32(rgb);
            if (!std::isfinite(dur) || dur < 1.0f || dur > 60.0f) dur = 16.0f;
            if (shots > 20) shots = 20;
            if (pat > (uint8_t)Pattern::Finale) pat = (uint8_t)Pattern::Finale;
            if (CPed *ped = resolvePed(pid)) {
                AttachHandheld(ped, dur, (int)shots, (Pattern)pat, rgb);
            }
            break;
        }
        case 4: { // FEST_SUB_CLEAR_HANDHELD
            uint16_t pid = 0xFFFF;
            if (!readU16(pid)) return;
            if (pid == 0xFFFE) {
                ClearHandheld(nullptr);
            } else if (CPed *ped = resolvePed(pid)) {
                ClearHandheld(ped);
            }
            break;
        }
        case 5: { // FEST_SUB_FLOAT_KRATHONG
            uint16_t pid = 0xFFFF, modelId = 15216;
            if (!readU16(pid)) return;
            readU16(modelId);
            if (CPed *ped = resolvePed(pid)) {
                FloatKrathong(ped, (int)modelId);
            }
            break;
        }
        case 6: { // FEST_SUB_RELEASE_LANTERN
            uint16_t pid = 0xFFFF, modelId = 15574;
            if (!readU16(pid)) return;
            readU16(modelId);
            if (CPed *ped = resolvePed(pid)) {
                ReleaseSkyLantern(ped, (int)modelId);
            }
            break;
        }
        case 7: { // FEST_SUB_SPAWN_LANTERN_AT
            float x = 0, y = 0, z = 0;
            uint16_t modelId = 15574;
            if (!readF32(x) || !readF32(y) || !readF32(z)) return;
            if (!IsFiniteCoord(x, y, z)) return;
            readU16(modelId);
            SpawnSkyLanternAt(x, y, z, (int)modelId);
            break;
        }
        case 8: { // FEST_SUB_CLEAR_ALL
            ResetAll();
            break;
        }
        default:
            break;
    }
}

} // namespace FireworkSystem
