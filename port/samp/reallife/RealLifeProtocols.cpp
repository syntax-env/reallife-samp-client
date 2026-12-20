#include "RealLifeProtocols.h"
#include "OutfitSystem.h"
#include "SampVoiceClient.h"
#include "pools/SampWorldPools.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#if defined(__ANDROID__)
#include <android/log.h>
#define RL_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASARealLife", __VA_ARGS__)
#else
#define RL_LOGI(...) do { printf("[GTASARealLife] " __VA_ARGS__); printf("\n"); } while (0)
#endif

// Decompiled GTA:SA & RenderWare headers (zero binary hooks)
#include "Code/Clothes/clothes.h"
#include "Code/Core/World.h"
#include "Code/Core/fileMgr.h"
#include "Code/Core/player.h"
#include "Code/Peds/PlayerPed.h"
#include "RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"
#include "RWMBR/SDK/src/plcore/bavector.h"
#include "AL/al.h"
#include "AL/alc.h"
#include "../../../thirdparty/mpg123-1.13.3/Mobile/mpg123.h"
#include <zlib.h>

extern void DefinedState();

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
const auto g_epoch = std::chrono::steady_clock::now();

inline double NowSec() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - g_epoch).count();
}

template <typename T>
inline bool ReadLE(const uint8_t *data, size_t len, size_t &off, T &out) {
    if (off + sizeof(T) > len) return false;
    memcpy(&out, data + off, sizeof(T));
    off += sizeof(T);
    return true;
}

inline bool ReadStr8(const uint8_t *data, size_t len, size_t &off, char *out, size_t cap) {
    uint8_t slen = 0;
    if (!ReadLE(data, len, off, slen)) return false;
    if (off + slen > len) return false;
    size_t n = (slen < cap - 1) ? slen : (cap - 1);
    if (n > 0) memcpy(out, data + off, n);
    out[n] = '\0';
    off += slen;
    return true;
}

inline RwRGBA UnpackRGBA(uint32_t c, uint8_t alphaOverride = 0, bool useOverride = false) {
    RwRGBA r;
    r.red   = (RwUInt8)((c >> 24) & 0xFF);
    r.green = (RwUInt8)((c >> 16) & 0xFF);
    r.blue  = (RwUInt8)((c >> 8) & 0xFF);
    r.alpha = useOverride ? alphaOverride : (RwUInt8)(c & 0xFF);
    return r;
}

inline void SetIm3DVert(RwIm3DVertex &v, float x, float y, float z, RwRGBA col) {
    RwIm3DVertexSetPos(&v, x, y, z);
    RwIm3DVertexSetRGBA(&v, col.red, col.green, col.blue, col.alpha);
    RwIm3DVertexSetU(&v, 0.0f);
    RwIm3DVertexSetV(&v, 0.0f);
}

// ---------------------------------------------------------------------------
// Platform Callbacks (220 CEF / 222 SampVoice)
// ---------------------------------------------------------------------------
CefPacketCallbackFn g_onCef = nullptr;
VoicePacketCallbackFn g_onVoice = nullptr;

// ---------------------------------------------------------------------------
// Packet 252: KillFx (3D ground rings + spark pillars + 2D tier banner)
// ---------------------------------------------------------------------------
struct KillBurst {
    bool active = false;
    float x = 0, y = 0, z = 0;
    uint32_t rgba = 0x6EC8FFFF;
    double startSec = 0.0;
};

constexpr int kKillFxMaxFrames = 203;
constexpr double kKillFxFps = 60.0;

struct KillBannerState {
    bool active = false;
    uint8_t tier = 1;
    uint32_t rgba = 0x6EC8FFFF;
    float scale = 1.0f;
    double startSec = 0.0;
    uint32_t generation = 0;
};

constexpr int kMaxBursts = 16;
std::mutex g_fxMutex;
KillBurst g_bursts[kMaxBursts];
KillBannerState g_banner;
uint8_t g_pendingKillFxSoundTier = 0;
float g_pendingKillFxSoundVol = 1.0f;
ALuint g_killFxAlSource = 0;
ALuint g_killFxAlBuffers[5] = {};
bool g_killFxSoundMissing[5] = {};

static bool EnsureKillFxSoundLoaded(uint8_t tier) {
    if (tier < 1 || tier > 5) return false;
    int idx = (int)tier - 1;
    if (g_killFxAlBuffers[idx] != 0) return true;
    if (g_killFxSoundMissing[idx]) return false;
#if !defined(__ANDROID__)
    if (!alcGetCurrentContext()) return false;
#endif

    char relPath[128];
    snprintf(relPath, sizeof(relPath), "reallife/resource/sounds/kill_%u.mp3", (unsigned)tier);
    CFileMgr::SetDir("");
    u_native fd = CFileMgr::OpenFile(relPath, "rb");
    if (fd == 0) {
        g_killFxSoundMissing[idx] = true;
        RL_LOGI("KillFx sound not found: %s", relPath);
        return false;
    }
    int32 fileSize = CFileMgr::GetTotalSize(fd);
    if (fileSize <= 0 || fileSize > 8 * 1024 * 1024) {
        CFileMgr::CloseFile(fd);
        g_killFxSoundMissing[idx] = true;
        return false;
    }
    std::vector<uint8_t> mp3Data((size_t)fileSize);
    int32 nread = CFileMgr::ReadBytes(fd, (char *)mp3Data.data(), fileSize);
    CFileMgr::CloseFile(fd);
    if (nread != fileSize) {
        g_killFxSoundMissing[idx] = true;
        return false;
    }

    mpg123_handle *mh = mpg123_new(NULL, NULL);
    if (!mh) return false;
    mpg123_param(mh, MPG123_ADD_FLAGS, MPG123_QUIET, 0.0);
    mpg123_format_all(mh);
    if (mpg123_open_feed(mh) != MPG123_OK) {
        mpg123_delete(mh);
        return false;
    }

    mpg123_feed(mh, mp3Data.data(), mp3Data.size());
    long rate = 44100;
    int channels = 2;
    int encoding = 0;
    std::vector<uint8_t> pcm;
    uint8_t chunk[8192];
    size_t done = 0;
    bool gotFormat = false;

    while (true) {
        int err = mpg123_read(mh, chunk, sizeof(chunk), &done);
        if (done > 0) {
            if (!gotFormat) {
                if (mpg123_getformat(mh, &rate, &channels, &encoding) == MPG123_OK) {
                    gotFormat = true;
                }
            }
            pcm.insert(pcm.end(), chunk, chunk + done);
        }
        if (err == MPG123_NEW_FORMAT) {
            if (mpg123_getformat(mh, &rate, &channels, &encoding) == MPG123_OK) {
                gotFormat = true;
            }
            continue;
        }
        if (err != MPG123_OK) break;
    }
    mpg123_delete(mh);

    if (pcm.empty() || rate <= 0 || (channels != 1 && channels != 2)) {
        g_killFxSoundMissing[idx] = true;
        return false;
    }

    ALuint buf = 0;
    alGenBuffers(1, &buf);
    if (buf == 0) return false;
    ALenum fmt = (channels == 2) ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16;
    alBufferData(buf, fmt, pcm.data(), (ALsizei)pcm.size(), (ALsizei)rate);
    g_killFxAlBuffers[idx] = buf;
    RL_LOGI("KillFx sound loaded: %s (%ld Hz, %d ch, %zu bytes PCM)", relPath, rate, channels, pcm.size());
    return true;
}

static void PlayKillFxSoundMainThread(uint8_t tier, float vol) {
    if (!EnsureKillFxSoundLoaded(tier)) return;
    if (g_killFxAlSource == 0) {
        alGenSources(1, &g_killFxAlSource);
        if (g_killFxAlSource == 0) return;
#if !defined(__ANDROID__)
        alSourcei(g_killFxAlSource, AL_SOURCE_RELATIVE, AL_TRUE);
        alSourcef(g_killFxAlSource, AL_ROLLOFF_FACTOR, 0.0f);
#endif
        alSource3f(g_killFxAlSource, AL_POSITION, 0.0f, 0.0f, 0.0f);
    }
    if (vol < 0.05f) vol = 0.05f;
    if (vol > 1.0f) vol = 1.0f;
    alSourceStop(g_killFxAlSource);
    alSourcei(g_killFxAlSource, AL_BUFFER, (ALint)g_killFxAlBuffers[tier - 1]);
    alSourcef(g_killFxAlSource, AL_GAIN, vol);
    alSourcePlay(g_killFxAlSource);
}

inline uint32_t TierDefaultColor(uint8_t tier) {
    switch (tier) {
        case 1:  return 0x6EC8FFFF;
        case 2:  return 0x32FF78FF;
        case 3:  return 0x8A64FFFF;
        case 4:  return 0xFF3CC8FF;
        case 5:  return 0xFF283CFF;
        default: return 0x6EC8FFFF;
    }
}

inline const char *TierTitle(uint8_t tier) {
    switch (tier) {
        case 1:  return "FIRST BLOOD";
        case 2:  return "DOUBLE KILL";
        case 3:  return "TRIPLE KILL";
        case 4:  return "QUAD KILL";
        case 5:  return "ACE!";
        default: return "KILL!";
    }
}

// ---------------------------------------------------------------------------
// Packet 253: ZoneDome (up to 64 glowing 3D domes/cylinders/spheres)
// ---------------------------------------------------------------------------
constexpr int kMaxZones = 64;
struct ZoneState {
    bool active = false;
    uint8_t style = 0;
    uint8_t flags = 0x02;
    float x = 0, y = 0, z = 0;
    float radius = 10.0f;
    float startRadius = 10.0f;
    float targetRadius = 10.0f;
    float height = 30.0f;
    uint32_t rgba = 0x1E90FF58;
    float shrinkDuration = 0.0f;
    double shrinkStartSec = 0.0;
    float pulseSpeed = 1.0f;
};
ZoneState g_zones[kMaxZones];

// ---------------------------------------------------------------------------
// Bullet Tracers (3D lines for ID_BULLET_SYNC)
// ---------------------------------------------------------------------------
struct BulletTracer {
    bool active = false;
    float ox, oy, oz;
    float hx, hy, hz;
    uint32_t rgba;
    double startSec;
};
constexpr int kMaxTracers = 32;
BulletTracer g_tracers[kMaxTracers];

// ---------------------------------------------------------------------------
// Packet 254: PedClothes (native CJ clothes queue on main thread)
// ---------------------------------------------------------------------------
struct PendingCjPart {
    bool dirty = false;
    char tex[32] = {};
    char model[32] = {};
};
std::mutex g_clothesMutex;
PendingCjPart g_cjParts[18];
bool g_cjRebuildPending = false;
bool g_cjResetPending = false;
PlayerOutfitState g_localOutfit{};
PlayerOutfitState g_remoteOutfits[SampWorldPools::kMaxPlayers]{};

// ---------------------------------------------------------------------------
// 3D RenderWare RwIm3D Helpers
// ---------------------------------------------------------------------------
static void RenderZoneRing(float cx, float cy, float cz, float radius, float thickness, RwRGBA col) {
    constexpr int kSegs = 48;
    RwIm3DVertex verts[(kSegs + 1) * 2];
    float rIn = (radius > thickness) ? (radius - thickness) : 0.1f;
    float rOut = radius + thickness;
    for (int i = 0; i <= kSegs; ++i) {
        float a = (float)i / (float)kSegs * kTwoPi;
        float ca = cosf(a), sa = sinf(a);
        SetIm3DVert(verts[i * 2 + 0], cx + ca * rIn,  cy + sa * rIn,  cz + 0.08f, col);
        SetIm3DVert(verts[i * 2 + 1], cx + ca * rOut, cy + sa * rOut, cz + 0.08f, col);
    }
    if (RwIm3DTransform(verts, (kSegs + 1) * 2, nullptr, rwIM3D_VERTEXRGBA)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRISTRIP);
        RwIm3DEnd();
    }
}

static void RenderZoneCylinder(const ZoneState &zn, float curR, RwRGBA baseCol) {
    constexpr int kSegs = 40;
    RwIm3DVertex verts[(kSegs + 1) * 2];
    RwRGBA topCol = baseCol;
    if (zn.flags & 0x04) topCol.alpha = (RwUInt8)(baseCol.alpha / 4);
    float zBot = zn.z - 2.0f;
    float zTop = zn.z + ((zn.height > 1.0f) ? zn.height : 30.0f);

    for (int i = 0; i <= kSegs; ++i) {
        float a = (float)i / (float)kSegs * kTwoPi;
        float ca = cosf(a), sa = sinf(a);
        SetIm3DVert(verts[i * 2 + 0], zn.x + ca * curR, zn.y + sa * curR, zBot, baseCol);
        SetIm3DVert(verts[i * 2 + 1], zn.x + ca * curR, zn.y + sa * curR, zTop, topCol);
    }
    if (RwIm3DTransform(verts, (kSegs + 1) * 2, nullptr, rwIM3D_VERTEXRGBA)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRISTRIP);
        RwIm3DEnd();
    }
}

static void RenderZoneDome(const ZoneState &zn, float curR, RwRGBA baseCol, bool fullSphere) {
    constexpr int kLon = 32;
    constexpr int kLat = 10;
    float latMin = fullSphere ? (-kPi * 0.5f) : 0.0f;
    float latMax = kPi * 0.5f;

    RwIm3DVertex strip[(kLon + 1) * 2];
    for (int j = 0; j < kLat; ++j) {
        float t0 = (float)j / (float)kLat;
        float t1 = (float)(j + 1) / (float)kLat;
        float phi0 = latMin + (latMax - latMin) * t0;
        float phi1 = latMin + (latMax - latMin) * t1;
        float cp0 = cosf(phi0), sp0 = sinf(phi0);
        float cp1 = cosf(phi1), sp1 = sinf(phi1);

        RwRGBA c0 = baseCol, c1 = baseCol;
        if (zn.flags & 0x04) {
            c0.alpha = (RwUInt8)(baseCol.alpha * (1.0f - 0.7f * t0));
            c1.alpha = (RwUInt8)(baseCol.alpha * (1.0f - 0.7f * t1));
        }

        for (int i = 0; i <= kLon; ++i) {
            float theta = (float)i / (float)kLon * kTwoPi;
            float ct = cosf(theta), st = sinf(theta);
            SetIm3DVert(strip[i * 2 + 0], zn.x + curR * cp0 * ct, zn.y + curR * cp0 * st, zn.z + curR * sp0, c0);
            SetIm3DVert(strip[i * 2 + 1], zn.x + curR * cp1 * ct, zn.y + curR * cp1 * st, zn.z + curR * sp1, c1);
        }
        if (RwIm3DTransform(strip, (kLon + 1) * 2, nullptr, rwIM3D_VERTEXRGBA)) {
            RwIm3DRenderPrimitive(rwPRIMTYPETRISTRIP);
            RwIm3DEnd();
        }
    }
}

} // namespace

namespace RealLifeProtocols {

void ResetAll() {
    {
        std::lock_guard<std::mutex> lk(g_fxMutex);
        for (int i = 0; i < kMaxBursts; ++i) g_bursts[i].active = false;
        g_banner.active = false;
        g_pendingKillFxSoundTier = 0;
        for (int i = 0; i < kMaxZones; ++i) g_zones[i].active = false;
        for (int i = 0; i < kMaxTracers; ++i) g_tracers[i].active = false;
    }
    {
        std::lock_guard<std::mutex> lk(g_clothesMutex);
        for (int i = 0; i < 18; ++i) g_cjParts[i].dirty = false;
        g_cjRebuildPending = false;
        g_cjResetPending = false;
        g_localOutfit = PlayerOutfitState{};
        for (int i = 0; i < SampWorldPools::kMaxPlayers; ++i) g_remoteOutfits[i] = PlayerOutfitState{};
    }
    COutfitSystem::ClearCaches();
}

void SetPlatformCallbacks(CefPacketCallbackFn onCef, VoicePacketCallbackFn onVoice) {
    g_onCef = onCef;
    g_onVoice = onVoice;
}

void OnCefPacket(const uint8_t *data, size_t len) {
    if (!data || len < 2) return;
    if (g_onCef) {
        g_onCef(data, len);
    } else {
        RL_LOGI("Packet 220 (Aurora CEF): %zu bytes (no platform WebView bridge attached yet)", len);
    }
}

void OnVoicePacket(const uint8_t *data, size_t len) {
    if (!data || len < 2) return;
    if (g_onVoice) {
        g_onVoice(data, len);
    } else {
        SampVoiceClient::OnControlPacket(data + 1, (uint32_t)(len - 1));
    }
}

void OnKillFxPacket(const uint8_t *data, size_t len) {
    if (!data || len < 2 || data[0] != 252) return;
    size_t off = 1;
    uint8_t sub = 0;
    if (!ReadLE(data, len, off, sub)) return;

    std::lock_guard<std::mutex> lk(g_fxMutex);
    const double now = NowSec();

    if (sub == 1) { // SUB_TRIGGER
        uint8_t tier = 1, flags = 0x07;
        float x = 0, y = 0, z = 0, scale = 1.0f, vol = 1.0f;
        uint32_t col = 0;
        if (!ReadLE(data, len, off, tier) || !ReadLE(data, len, off, flags) ||
            !ReadLE(data, len, off, x) || !ReadLE(data, len, off, y) || !ReadLE(data, len, off, z) ||
            !ReadLE(data, len, off, col) || !ReadLE(data, len, off, scale) || !ReadLE(data, len, off, vol)) {
            return;
        }
        if (tier < 1) tier = 1;
        if (tier > 5) tier = 5;
        uint32_t resolvedCol = (col != 0) ? col : TierDefaultColor(tier);

        if (flags & 0x01) {
            g_banner.active = true;
            g_banner.tier = tier;
            g_banner.rgba = resolvedCol;
            g_banner.scale = (scale > 0.1f && scale < 3.0f) ? scale : 1.0f;
            g_banner.startSec = now;
            g_banner.generation++;
        }
        if (flags & 0x02) {
            g_pendingKillFxSoundTier = tier;
            g_pendingKillFxSoundVol = (vol > 0.01f && vol <= 2.0f) ? vol : 1.0f;
        }
        if (flags & 0x04) {
            int slot = 0;
            for (int i = 0; i < kMaxBursts; ++i) {
                if (!g_bursts[i].active) { slot = i; break; }
            }
            g_bursts[slot] = {true, x, y, z, resolvedCol, now};
        }
        RL_LOGI("KillFx TRIGGER: tier=%u flags=0x%02X pos=(%.1f, %.1f, %.1f)", tier, flags, x, y, z);
    } else if (sub == 2) { // SUB_STOP
        g_banner.active = false;
    } else if (sub == 3) { // SUB_CLEAR_ALL
        g_banner.active = false;
        for (int i = 0; i < kMaxBursts; ++i) g_bursts[i].active = false;
    } else if (sub == 4) { // SUB_OVERHEAD
        uint16_t target = 0xFFFF;
        uint8_t tier = 5;
        float scale = 1.0f, zOff = 0.55f;
        if (ReadLE(data, len, off, target) && ReadLE(data, len, off, tier) &&
            ReadLE(data, len, off, scale) && ReadLE(data, len, off, zOff)) {
            g_banner.active = true;
            g_banner.tier = (tier >= 1 && tier <= 5) ? tier : 5;
            g_banner.generation++;
            g_banner.rgba = TierDefaultColor(g_banner.tier);
            g_banner.scale = scale;
            g_banner.startSec = now;
        }
    }
}

void OnZoneDomePacket(const uint8_t *data, size_t len) {
    if (!data || len < 2) return;
    size_t off = 0;
    uint8_t pktId = 0;
    if (!ReadLE(data, len, off, pktId)) return;
    if (pktId == 40) {
        uint32_t ts = 0;
        if (!ReadLE(data, len, off, ts) || !ReadLE(data, len, off, pktId)) return;
    }
    if (pktId != 253) return;

    uint8_t sub = 0;
    if (!ReadLE(data, len, off, sub)) return;

    std::lock_guard<std::mutex> lk(g_fxMutex);
    const double now = NowSec();

    switch (sub) {
        case 1: { // SUB_UPSERT
            uint16_t id = 0;
            uint8_t style = 0, flags = 0;
            float x = 0, y = 0, z = 0, r = 0, h = 0, targetR = 0, shrinkDur = 0, pulse = 1.0f;
            uint32_t col = 0;
            if (!ReadLE(data, len, off, id) || !ReadLE(data, len, off, style) || !ReadLE(data, len, off, flags) ||
                !ReadLE(data, len, off, x) || !ReadLE(data, len, off, y) || !ReadLE(data, len, off, z) ||
                !ReadLE(data, len, off, r) || !ReadLE(data, len, off, h) || !ReadLE(data, len, off, col) ||
                !ReadLE(data, len, off, targetR) || !ReadLE(data, len, off, shrinkDur) || !ReadLE(data, len, off, pulse)) {
                return;
            }
            if (id >= kMaxZones) return;
            ZoneState &zn = g_zones[id];
            zn.active = true;
            zn.style = style;
            zn.flags = flags;
            zn.x = x; zn.y = y; zn.z = z;
            zn.radius = r;
            zn.startRadius = r;
            zn.targetRadius = (targetR > 0.0f) ? targetR : r;
            zn.height = h;
            zn.rgba = col;
            zn.shrinkDuration = (shrinkDur > 0.0f) ? shrinkDur : 0.0f;
            zn.shrinkStartSec = now;
            zn.pulseSpeed = pulse;
            RL_LOGI("ZoneDome UPSERT: id=%u style=%u pos=(%.1f,%.1f,%.1f) r=%.1f", id, style, x, y, z, r);
            break;
        }
        case 2: { // SUB_SHRINK
            uint16_t id = 0;
            float targetR = 0, shrinkDur = 0;
            if (!ReadLE(data, len, off, id) || !ReadLE(data, len, off, targetR) || !ReadLE(data, len, off, shrinkDur)) return;
            if (id >= kMaxZones || !g_zones[id].active) return;
            ZoneState &zn = g_zones[id];
            if (zn.shrinkDuration > 0.001f) {
                float t = (float)((now - zn.shrinkStartSec) / zn.shrinkDuration);
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
                zn.radius = zn.startRadius + (zn.targetRadius - zn.startRadius) * t;
            }
            zn.startRadius = zn.radius;
            zn.targetRadius = targetR;
            zn.shrinkDuration = (shrinkDur > 0.0f) ? shrinkDur : 0.0f;
            zn.shrinkStartSec = now;
            break;
        }
        case 3: { // SUB_SET_COLOR
            uint16_t id = 0;
            uint32_t col = 0;
            if (!ReadLE(data, len, off, id) || !ReadLE(data, len, off, col)) return;
            if (id < kMaxZones && g_zones[id].active) g_zones[id].rgba = col;
            break;
        }
        case 4: { // SUB_DESTROY
            uint16_t id = 0;
            if (ReadLE(data, len, off, id) && id < kMaxZones) g_zones[id].active = false;
            break;
        }
        case 5: { // SUB_CLEAR_ALL
            for (int i = 0; i < kMaxZones; ++i) g_zones[i].active = false;
            break;
        }
        default: break;
    }
}

void OnPedClothesPacket(const uint8_t *data, size_t len) {
    if (!data || len < 4 || data[0] != 254) return;
    size_t off = 1;
    uint8_t sub = 0;
    uint16_t targetId = 0xFFFF;
    if (!ReadLE(data, len, off, sub) || !ReadLE(data, len, off, targetId)) return;

    std::lock_guard<std::mutex> lk(g_clothesMutex);
    if (sub == 1) { // SUB_SET_CJ_PART
        uint8_t part = 0;
        char tex[32] = {}, mdl[32] = {};
        if (!ReadLE(data, len, off, part) || part >= 18) return;
        if (!ReadStr8(data, len, off, tex, sizeof(tex)) || !ReadStr8(data, len, off, mdl, sizeof(mdl))) return;
        uint8_t rebuildNow = (off < len) ? data[off++] : 1;
        if (targetId == 0xFFFF) {
            g_cjParts[part].dirty = true;
            strncpy(g_cjParts[part].tex, tex, sizeof(g_cjParts[part].tex) - 1);
            strncpy(g_cjParts[part].model, mdl, sizeof(g_cjParts[part].model) - 1);
            if (rebuildNow) g_cjRebuildPending = true;
        }
    } else if (sub == 2) { // SUB_REBUILD_CJ
        if (targetId == 0xFFFF) g_cjRebuildPending = true;
    } else if (sub == 5) { // SUB_RESET_ALL
        if (targetId == 0xFFFF) {
            g_cjResetPending = true;
            g_localOutfit = PlayerOutfitState{};
        } else if (targetId < SampWorldPools::kMaxPlayers) {
            g_remoteOutfits[targetId] = PlayerOutfitState{};
        }
    } else if (sub == 7) { // SUB_SET_OUTFIT
        if (off + 6 > len) return;
        uint8_t genderMode = data[off++];
        uint8_t skinTone = data[off++];
        uint32_t hairRGBA = 0xFFFFFFFFu;
        if (!ReadLE(data, len, off, hairRGBA)) return;
        PlayerOutfitState *dst = (targetId == 0xFFFF) ? &g_localOutfit
            : (targetId < SampWorldPools::kMaxPlayers ? &g_remoteOutfits[targetId] : nullptr);
        if (!dst) return;
        PlayerOutfitState next{};
        next.genderMode = genderMode;
        next.skinTone = skinTone;
        next.hairColorRGBA = hairRGBA;
        for (uint8_t s = 0; s < OutfitProtocol::SLOT_COUNT; ++s) {
            if (off + 3 > len) break;
            ReadLE(data, len, off, next.slots[s].itemId);
            next.slots[s].colorIdx = data[off++];
        }
        for (uint8_t t = 0; t < OutfitProtocol::TATTOO_COUNT; ++t) {
            if (off + 2 > len) break;
            ReadLE(data, len, off, next.tattoos[t]);
        }
        for (uint8_t m = 0; m < OutfitProtocol::MAKEUP_COUNT; ++m) next.makeup[m] = dst->makeup[m];
        *dst = next;
    } else if (sub == 8) { // SUB_SET_FACE_MAKEUP
        PlayerOutfitState *dst = (targetId == 0xFFFF) ? &g_localOutfit
            : (targetId < SampWorldPools::kMaxPlayers ? &g_remoteOutfits[targetId] : nullptr);
        if (!dst) return;
        for (uint8_t m = 0; m < OutfitProtocol::MAKEUP_COUNT; ++m) {
            if (off + 7 > len) break;
            ReadLE(data, len, off, dst->makeup[m].itemId);
            ReadLE(data, len, off, dst->makeup[m].colorRGBA);
            dst->makeup[m].opacity = data[off++];
        }
    }
}

bool OnRenderPed(void *pedPtr) {
    if (!pedPtr) return false;
    CPed *ped = reinterpret_cast<CPed *>(pedPtr);
    PlayerOutfitState outfitCopy{};
    bool active = false;
    if (ped == CWorld::Players[0].pPed) {
        std::lock_guard<std::mutex> lk(g_clothesMutex);
        if (g_localOutfit.IsActive()) {
            outfitCopy = g_localOutfit;
            active = true;
        }
    } else {
        uint16_t pid = SampWorldPools::FindPlayerId(ped);
        if (pid < SampWorldPools::kMaxPlayers) {
            std::lock_guard<std::mutex> lk(g_clothesMutex);
            if (g_remoteOutfits[pid].IsActive()) {
                outfitCopy = g_remoteOutfits[pid];
                active = true;
            }
        }
    }
    return active ? COutfitSystem::RenderOutfitOnPed(ped, outfitCopy) : false;
}

void AddBulletTracer(float ox, float oy, float oz, float hx, float hy, float hz, uint32_t rgbaColor) {
    std::lock_guard<std::mutex> lk(g_fxMutex);
    int slot = 0;
    double oldest = 1e30;
    for (int i = 0; i < kMaxTracers; ++i) {
        if (!g_tracers[i].active) { slot = i; break; }
        if (g_tracers[i].startSec < oldest) { oldest = g_tracers[i].startSec; slot = i; }
    }
    g_tracers[slot] = {true, ox, oy, oz, hx, hy, hz, rgbaColor, NowSec()};
}

void Process() {
    uint8_t soundTier = 0;
    float soundVol = 1.0f;
    {
        std::lock_guard<std::mutex> lk(g_fxMutex);
        if (g_pendingKillFxSoundTier != 0) {
            soundTier = g_pendingKillFxSoundTier;
            soundVol = g_pendingKillFxSoundVol;
            g_pendingKillFxSoundTier = 0;
        }
    }
    if (soundTier != 0) {
        PlayKillFxSoundMainThread(soundTier, soundVol);
    }

    std::lock_guard<std::mutex> lk(g_clothesMutex);
    if (!g_cjResetPending && !g_cjRebuildPending) return;

    CPlayerPed *ped = CWorld::Players[0].pPed;
    if (!ped || !ped->GetPlayerData() || !ped->GetPlayerData()->m_pClothes) return;

    CPedClothesDesc *desc = ped->GetPlayerData()->m_pClothes;
    if (g_cjResetPending) {
        desc->Initialise();
        g_cjResetPending = false;
        g_cjRebuildPending = true;
    }
    for (int i = 0; i < 18; ++i) {
        if (g_cjParts[i].dirty) {
            desc->SetTextureAndModel(g_cjParts[i].tex[0] ? g_cjParts[i].tex : nullptr,
                                     g_cjParts[i].model[0] ? g_cjParts[i].model : nullptr, i);
            g_cjParts[i].dirty = false;
        }
    }
    if (g_cjRebuildPending) {
        CClothes::RebuildPlayer(ped, false);
        g_cjRebuildPending = false;
        RL_LOGI("PedClothes: Rebuilt local CJ player model");
    }
}

void Render3D() {
    std::lock_guard<std::mutex> lk(g_fxMutex);
    const double now = NowSec();

    bool anyWork = false;
    for (int i = 0; i < kMaxZones; ++i) if (g_zones[i].active) { anyWork = true; break; }
    if (!anyWork) {
        for (int i = 0; i < kMaxBursts; ++i) if (g_bursts[i].active) { anyWork = true; break; }
    }
    if (!anyWork) {
        for (int i = 0; i < kMaxTracers; ++i) if (g_tracers[i].active) { anyWork = true; break; }
    }
    if (!anyWork) return;

    DefinedState();
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    // 1. ZoneDomes (Packet 253)
    for (int i = 0; i < kMaxZones; ++i) {
        ZoneState &zn = g_zones[i];
        if (!zn.active) continue;

        float curR = zn.radius;
        if (zn.shrinkDuration > 0.001f) {
            float t = (float)((now - zn.shrinkStartSec) / zn.shrinkDuration);
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            curR = zn.startRadius + (zn.targetRadius - zn.startRadius) * t;
        }
        if (curR < 0.25f) continue;

        RwRGBA col = UnpackRGBA(zn.rgba);
        if (zn.style == 3 || zn.style == 4) {
            float pulse = 0.72f + 0.28f * sinf((float)now * zn.pulseSpeed * 3.0f);
            col.alpha = (RwUInt8)(col.alpha * pulse);
        }

        RwRenderStateSet(rwRENDERSTATEDESTBLEND,
                         (void *)((zn.flags & 0x01) ? rwBLENDONE : rwBLENDINVSRCALPHA));

        if (zn.style == 1 || zn.style == 4) {
            RenderZoneCylinder(zn, curR, col);
        } else {
            RenderZoneDome(zn, curR, col, zn.style == 2);
        }
        if (zn.flags & 0x08) {
            RwRGBA ringCol = col;
            ringCol.alpha = 220;
            RenderZoneRing(zn.x, zn.y, zn.z, curR, 0.35f, ringCol);
        }
    }

    // 2. KillFx 3D Bursts (Packet 252)
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    for (int i = 0; i < kMaxBursts; ++i) {
        KillBurst &b = g_bursts[i];
        if (!b.active) continue;
        float age = (float)(now - b.startSec);
        if (age > 1.8f) { b.active = false; continue; }

        float t = age / 1.8f;
        uint8_t a = (uint8_t)((1.0f - t) * 230.0f);
        RwRGBA col = UnpackRGBA(b.rgba, a, true);
        RenderZoneRing(b.x, b.y, b.z, 0.5f + t * 4.5f, 0.25f * (1.0f - t * 0.5f), col);
        RenderZoneRing(b.x, b.y, b.z + t * 2.4f, 0.3f + t * 2.2f, 0.15f, col);
    }

    // 3. Bullet Tracers (ID_BULLET_SYNC)
    for (int i = 0; i < kMaxTracers; ++i) {
        BulletTracer &tr = g_tracers[i];
        if (!tr.active) continue;
        float age = (float)(now - tr.startSec);
        if (age > 0.22f) { tr.active = false; continue; }
        uint8_t a = (uint8_t)((1.0f - age / 0.22f) * 230.0f);
        RwRGBA col = UnpackRGBA(tr.rgba, a, true);
        RwIm3DVertex line[2];
        SetIm3DVert(line[0], tr.ox, tr.oy, tr.oz, col);
        SetIm3DVert(line[1], tr.hx, tr.hy, tr.hz, col);
        if (RwIm3DTransform(line, 2, nullptr, rwIM3D_VERTEXRGBA)) {
            RwIm3DRenderPrimitive(rwPRIMTYPELINELIST);
            RwIm3DEnd();
        }
    }

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

KillFxHudBanner GetKillFxBanner() {
    KillFxHudBanner out{};
    std::lock_guard<std::mutex> lk(g_fxMutex);
    if (!g_banner.active) return out;
    double age = NowSec() - g_banner.startSec;
    const double maxDur = (double)kKillFxMaxFrames / kKillFxFps;
    if (age < 0.0) age = 0.0;
    if (age > maxDur) {
        g_banner.active = false;
        return out;
    }
    int frameIdx = 1 + (int)(age * kKillFxFps);
    if (frameIdx < 1) frameIdx = 1;
    if (frameIdx > kKillFxMaxFrames) frameIdx = kKillFxMaxFrames;
    float alpha = 1.0f;
    if (age < 0.2) alpha = (float)(age / 0.2);
    else if (age > maxDur - 0.5) alpha = (float)((maxDur - age) / 0.5);
    out.active = true;
    out.tier = g_banner.tier;
    out.rgbaColor = g_banner.rgba;
    out.alpha = alpha;
    out.scale = g_banner.scale;
    out.frameIndex = frameIdx;
    out.generation = g_banner.generation;
    out.title = TierTitle(g_banner.tier);
    return out;
}

static inline uint32_t ReadBE32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline uint8_t PaethPred(int a, int b, int c) {
    int p = a + b - c;
    int pa = std::abs(p - a);
    int pb = std::abs(p - b);
    int pc = std::abs(p - c);
    if (pa <= pb && pa <= pc) return (uint8_t)a;
    if (pb <= pc) return (uint8_t)b;
    return (uint8_t)c;
}

bool DecodeKillFxFrameRgba(uint8_t tier, int frameIndex, int &outW, int &outH, std::vector<uint8_t> &outRgba) {
    if (tier < 1 || tier > 5 || frameIndex < 1 || frameIndex > kKillFxMaxFrames) return false;
    char relPath[128];
    snprintf(relPath, sizeof(relPath), "reallife/resource/killstack/%u/frame_%03d.png", (unsigned)tier, frameIndex);

    CFileMgr::SetDir("");
    u_native fd = CFileMgr::OpenFile(relPath, "rb");
    if (fd == 0) return false;
    int32 fileSize = CFileMgr::GetTotalSize(fd);
    if (fileSize < 33 || fileSize > 8 * 1024 * 1024) {
        CFileMgr::CloseFile(fd);
        return false;
    }
    std::vector<uint8_t> raw((size_t)fileSize);
    int32 nread = CFileMgr::ReadBytes(fd, (char *)raw.data(), fileSize);
    CFileMgr::CloseFile(fd);
    if (nread != fileSize) return false;

    static constexpr uint8_t kPngSig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (memcmp(raw.data(), kPngSig, 8) != 0) return false;

    uint32_t width = 0, height = 0;
    uint8_t bitDepth = 0, colorType = 0, comp = 0, filt = 0, interlace = 0;
    bool hasIHDR = false;
    std::vector<uint8_t> idat, plte, trns;

    size_t pos = 8;
    while (pos + 12 <= raw.size()) {
        uint32_t chunkLen = ReadBE32(raw.data() + pos);
        const uint8_t *type = raw.data() + pos + 4;
        pos += 8;
        if (pos + chunkLen + 4 > raw.size()) return false;
        const uint8_t *cd = raw.data() + pos;
        if (memcmp(type, "IHDR", 4) == 0) {
            if (chunkLen < 13) return false;
            width = ReadBE32(cd);
            height = ReadBE32(cd + 4);
            bitDepth = cd[8];
            colorType = cd[9];
            comp = cd[10];
            filt = cd[11];
            interlace = cd[12];
            hasIHDR = true;
        } else if (memcmp(type, "PLTE", 4) == 0) {
            plte.assign(cd, cd + chunkLen);
        } else if (memcmp(type, "tRNS", 4) == 0) {
            trns.assign(cd, cd + chunkLen);
        } else if (memcmp(type, "IDAT", 4) == 0) {
            idat.insert(idat.end(), cd, cd + chunkLen);
        } else if (memcmp(type, "IEND", 4) == 0) {
            break;
        }
        pos += chunkLen + 4;
    }

    if (!hasIHDR || width == 0 || height == 0 || width > 2048 || height > 2048 ||
        bitDepth != 8 || comp != 0 || filt != 0 || interlace != 0 || idat.empty()) {
        return false;
    }

    size_t bpp = 0;
    switch (colorType) {
        case 0: bpp = 1; break;
        case 2: bpp = 3; break;
        case 3: bpp = 1; break;
        case 4: bpp = 2; break;
        case 6: bpp = 4; break;
        default: return false;
    }

    const size_t stride = (size_t)width * bpp;
    const size_t rawInflatedLen = (stride + 1) * (size_t)height;
    std::vector<uint8_t> inflated(rawInflatedLen);
    uLongf destLen = (uLongf)rawInflatedLen;
    if (uncompress(inflated.data(), &destLen, idat.data(), (uLong)idat.size()) != Z_OK ||
        destLen != rawInflatedLen) {
        return false;
    }

    std::vector<uint8_t> recon(stride * (size_t)height);
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t filterType = inflated[y * (stride + 1)];
        const uint8_t *src = &inflated[y * (stride + 1) + 1];
        uint8_t *dst = &recon[y * stride];
        const uint8_t *prev = (y > 0) ? &recon[(y - 1) * stride] : nullptr;

        for (size_t i = 0; i < stride; ++i) {
            uint8_t a = (i >= bpp) ? dst[i - bpp] : 0;
            uint8_t b = prev ? prev[i] : 0;
            uint8_t c = (prev && i >= bpp) ? prev[i - bpp] : 0;
            switch (filterType) {
                case 0: dst[i] = src[i]; break;
                case 1: dst[i] = (uint8_t)(src[i] + a); break;
                case 2: dst[i] = (uint8_t)(src[i] + b); break;
                case 3: dst[i] = (uint8_t)(src[i] + ((a + b) >> 1)); break;
                case 4: dst[i] = (uint8_t)(src[i] + PaethPred(a, b, c)); break;
                default: return false;
            }
        }
    }

    outW = (int)width;
    outH = (int)height;
    outRgba.resize((size_t)width * (size_t)height * 4);
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *row = &recon[y * stride];
        uint8_t *outRow = &outRgba[(size_t)y * (size_t)width * 4];
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t r = 0, g = 0, b = 0, a = 255;
            if (colorType == 6) {
                r = row[x * 4 + 0]; g = row[x * 4 + 1]; b = row[x * 4 + 2]; a = row[x * 4 + 3];
            } else if (colorType == 2) {
                r = row[x * 3 + 0]; g = row[x * 3 + 1]; b = row[x * 3 + 2];
            } else if (colorType == 4) {
                r = g = b = row[x * 2 + 0]; a = row[x * 2 + 1];
            } else if (colorType == 0) {
                r = g = b = row[x];
            } else if (colorType == 3) {
                size_t idx = row[x];
                if (idx * 3 + 2 < plte.size()) {
                    r = plte[idx * 3 + 0]; g = plte[idx * 3 + 1]; b = plte[idx * 3 + 2];
                }
                if (idx < trns.size()) a = trns[idx];
            }
            outRow[x * 4 + 0] = r;
            outRow[x * 4 + 1] = g;
            outRow[x * 4 + 2] = b;
            outRow[x * 4 + 3] = a;
        }
    }
    return true;
}

} // namespace RealLifeProtocols
