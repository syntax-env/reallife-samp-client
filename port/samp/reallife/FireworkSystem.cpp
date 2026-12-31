#include "FireworkSystem.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "Code/Audio/AudioEngine.h"
#include "Code/Core/Camera.h"
#include "Code/Core/World.h"
#include "Code/Maths/Vector.h"
#include "Code/Renderer/pointlights.h"
#include "Code/RwStuff/handy.h"
#include "RWMBR/SDK/src/baimage.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/baraster.h"
#include "RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"

extern void DefinedState();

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

Particle g_particles[kMaxParticles];
int g_particleCursor = 0;
RocketShell g_shells[kMaxShells];
DetonationFlash g_flashes[kMaxFlashes];
PendingSound g_sounds[kMaxPendingSounds];
ScheduledLaunch g_scheduled[kMaxScheduled];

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

} // namespace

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

    // 4. Detonation flashes + real dynamic world point lights
    for (int i = 0; i < kMaxFlashes; ++i) {
        DetonationFlash &f = g_flashes[i];
        if (!f.alive) continue;
        f.age += dtSeconds;
        if (f.age >= f.duration) {
            f.alive = false;
            continue;
        }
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

    // 5. Sparks & ribbons physics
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
    if (!anyActive) return;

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

    // 2. Ascending rocket heads
    for (int i = 0; i < kMaxShells; ++i) {
        const RocketShell &s = g_shells[i];
        if (!s.alive) continue;
        pushBillboard(s.pos, 1.35f, 255, 225, 160, 210);
        pushBillboard(s.pos, 0.65f, 255, 255, 255, 255);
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

} // namespace FireworkSystem
