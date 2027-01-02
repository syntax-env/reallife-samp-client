#include "CinematicCam.h"

#include <algorithm>
#include <math.h>
#include <mutex>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "Code/Core/Camera.h"
#include "Code/Core/World.h"
#include "Code/Peds/PlayerPed.h"
#include "reallife/OmpCefHandshake.h"

namespace CinematicCam {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr int kMaxKeyframes = 16;

struct State {
    bool active = false;
    bool isAdmin = false;
    bool flyControl = true;       // true = WASD+Mouse flies camera, false = mouse clicks CEF toolbar
    bool cleanHide = false;       // true = hide all ImGui/HUD overlays for 100% clean recording/photo
    float maxRadius = 20.0f;      // 0.0f = unlimited (Admin)

    Mode mode = Mode::FreeFly;

    // Anchor (player pos on Enter, used for radius clamping)
    float anchorX = 0.0f, anchorY = 0.0f, anchorZ = 0.0f;

    // Target (desired) camera state
    float tgtX = 0.0f, tgtY = 0.0f, tgtZ = 0.0f;
    float tgtYaw = 0.0f;    // radians, 0 = +Y (GTA north)
    float tgtPitch = -0.10f; // radians
    float tgtFov = 68.0f;   // degrees (25..95)
    float tgtRoll = 0.0f;   // degrees (-35..35)

    // Smoothed (rendered) camera state
    float curX = 0.0f, curY = 0.0f, curZ = 0.0f;
    float curYaw = 0.0f;
    float curPitch = -0.10f;
    float curFov = 68.0f;
    float curRoll = 0.0f;

    // Controls
    float moveSpeed = 10.0f;      // m/s
    float smoothness = 0.72f;     // 0.0 (snappy) .. 0.95 (cinematic gimbal)
    float orbitAngle = 0.0f;      // radians
    float orbitSpeed = 0.55f;     // rad/s
    float orbitRadius = 4.2f;     // meters
    float orbitHeight = 0.55f;    // meters above target

    // Key states (WASD + Q/E + Shift/Alt)
    bool kW = false, kS = false, kA = false, kD = false;
    bool kQ = false, kE = false, kShift = false, kAlt = false;

    // Spline Keyframe Rail
    std::vector<Keyframe> keyframes;
    bool railPlaying = false;
    bool railLoop = false;
    float railDuration = 8.0f;
    float railElapsed = 0.0f;
};

std::mutex g_mtx;
State g_st;

static float ClampF(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static float WrapAngle(float a) {
    while (a > kPi) a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    return a;
}

static float LerpAngle(float a, float b, float t) {
    float diff = WrapAngle(b - a);
    return a + diff * t;
}

// Catmull-Rom cubic spline interpolation for silky curved fight-movie camera rails
static float CatmullRom(float p0, float p1, float p2, float p3, float t) {
    float t2 = t * t;
    float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

static float SmoothStep01(float u) {
    u = ClampF(u, 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

static bool GetLocalPlayerPos(float &x, float &y, float &z, float &heading) {
    CPlayerPed *ped = CWorld::Players[0].pPed;
    if (!ped) return false;
    CVector p = ped->GetPosition();
    x = p.x;
    y = p.y;
    z = p.z;
    heading = ped->m_fCurrentHeading;
    return true;
}

static void ClampToAnchorRadius(State &st) {
    if (st.maxRadius <= 0.0f) return;
    float px = st.anchorX, py = st.anchorY, pz = st.anchorZ, h = 0.0f;
    if (GetLocalPlayerPos(px, py, pz, h)) {
        st.anchorX = px;
        st.anchorY = py;
        st.anchorZ = pz;
    }
    float dx = st.tgtX - st.anchorX;
    float dy = st.tgtY - st.anchorY;
    float dz = st.tgtZ - st.anchorZ;
    float d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d > st.maxRadius && d > 0.001f) {
        float k = st.maxRadius / d;
        st.tgtX = st.anchorX + dx * k;
        st.tgtY = st.anchorY + dy * k;
        st.tgtZ = st.anchorZ + dz * k;
    }
}

static void ClearKeysLocked(State &st) {
    st.kW = st.kS = st.kA = st.kD = false;
    st.kQ = st.kE = st.kShift = st.kAlt = false;
}

} // namespace

void Enter(float maxRadius, bool isAdmin) {
    std::lock_guard<std::mutex> lk(g_mtx);
    float px = 0.0f, py = 0.0f, pz = 0.0f, heading = 0.0f;
    if (!GetLocalPlayerPos(px, py, pz, heading)) {
        CVector cp = TheCamera.GetPosition();
        px = cp.x; py = cp.y; pz = cp.z;
    }

    g_st.active = true;
    g_st.isAdmin = isAdmin;
    g_st.maxRadius = isAdmin ? 0.0f : (maxRadius > 1.0f ? maxRadius : 20.0f);
    g_st.flyControl = false; // Start with toolbar interactive so user can click presets/sliders immediately
    g_st.cleanHide = false;
    g_st.mode = Mode::FreeFly;
    g_st.anchorX = px;
    g_st.anchorY = py;
    g_st.anchorZ = pz;

    // Position camera nicely 3.6m in front-right of player looking at player for immediate hero shot
    float fwdX = -sinf(heading);
    float fwdY = cosf(heading);
    float sideX = cosf(heading);
    float sideY = sinf(heading);
    g_st.tgtX = px + fwdX * 3.2f + sideX * 1.4f;
    g_st.tgtY = py + fwdY * 3.2f + sideY * 1.4f;
    g_st.tgtZ = pz + 0.75f;

    float ldx = px - g_st.tgtX;
    float ldy = py - g_st.tgtY;
    float ldz = (pz + 0.35f) - g_st.tgtZ;
    float horiz = sqrtf(ldx * ldx + ldy * ldy);
    g_st.tgtYaw = atan2f(-ldx, ldy);
    g_st.tgtPitch = atan2f(ldz, horiz > 0.01f ? horiz : 0.01f);
    g_st.tgtFov = 62.0f;
    g_st.tgtRoll = 0.0f;

    g_st.curX = g_st.tgtX;
    g_st.curY = g_st.tgtY;
    g_st.curZ = g_st.tgtZ;
    g_st.curYaw = g_st.tgtYaw;
    g_st.curPitch = g_st.tgtPitch;
    g_st.curFov = g_st.tgtFov;
    g_st.curRoll = g_st.tgtRoll;

    g_st.orbitAngle = atan2f(g_st.tgtY - py, g_st.tgtX - px);
    g_st.railPlaying = false;
    g_st.railElapsed = 0.0f;
    ClearKeysLocked(g_st);
}

void Exit() {
    bool wasActive = false;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        wasActive = g_st.active;
        g_st.active = false;
        g_st.flyControl = false;
        g_st.cleanHide = false;
        g_st.railPlaying = false;
        ClearKeysLocked(g_st);
    }
    if (wasActive) {
        TheCamera.RestoreWithJumpCut();
        TheCamera.Cams[TheCamera.ActiveCam].FOV = 70.0f;
    }
}

void Reset() {
    std::lock_guard<std::mutex> lk(g_mtx);
    g_st.active = false;
    g_st.flyControl = false;
    g_st.cleanHide = false;
    g_st.railPlaying = false;
    g_st.keyframes.clear();
    ClearKeysLocked(g_st);
}

bool IsActive() {
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_st.active;
}

bool IsCleanHideEnabled() {
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_st.active && g_st.cleanHide;
}

bool IsFlyControlActive() {
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_st.active && g_st.flyControl;
}

void HandleCefCommand(const char *cmd, float fVal, int iVal) {
    if (!cmd || !cmd[0]) return;
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_st.active) return;

    if (strcmp(cmd, "mode") == 0) {
        int m = (iVal >= 0 && iVal <= 2) ? iVal : 0;
        g_st.mode = (Mode)m;
        g_st.railPlaying = false;
    } else if (strcmp(cmd, "fov") == 0) {
        g_st.tgtFov = ClampF(fVal, 22.0f, 100.0f);
    } else if (strcmp(cmd, "roll") == 0) {
        g_st.tgtRoll = ClampF(fVal, -35.0f, 35.0f);
    } else if (strcmp(cmd, "speed") == 0) {
        g_st.moveSpeed = ClampF(fVal, 1.0f, 45.0f);
    } else if (strcmp(cmd, "smooth") == 0) {
        g_st.smoothness = ClampF(fVal, 0.0f, 0.95f);
    } else if (strcmp(cmd, "orbitSpeed") == 0) {
        g_st.orbitSpeed = ClampF(fVal, -2.5f, 2.5f);
    } else if (strcmp(cmd, "orbitRadius") == 0) {
        g_st.orbitRadius = ClampF(fVal, 1.5f, 18.0f);
    } else if (strcmp(cmd, "orbitHeight") == 0) {
        g_st.orbitHeight = ClampF(fVal, -1.2f, 8.0f);
    } else if (strcmp(cmd, "fly") == 0) {
        g_st.flyControl = (iVal != 0);
        ClearKeysLocked(g_st);
    } else if (strcmp(cmd, "hideUi") == 0) {
        g_st.cleanHide = (iVal != 0);
    } else if (strcmp(cmd, "addKey") == 0) {
        if ((int)g_st.keyframes.size() < kMaxKeyframes) {
            Keyframe kf;
            kf.x = g_st.curX; kf.y = g_st.curY; kf.z = g_st.curZ;
            kf.yaw = g_st.curYaw; kf.pitch = g_st.curPitch;
            kf.fov = g_st.curFov; kf.roll = g_st.curRoll;
            g_st.keyframes.push_back(kf);
        }
    } else if (strcmp(cmd, "clearKeys") == 0) {
        g_st.keyframes.clear();
        g_st.railPlaying = false;
        g_st.railElapsed = 0.0f;
    } else if (strcmp(cmd, "playRail") == 0) {
        if (g_st.keyframes.size() >= 2) {
            g_st.railPlaying = true;
            g_st.railElapsed = 0.0f;
            g_st.mode = Mode::FreeFly;
        }
    } else if (strcmp(cmd, "stopRail") == 0) {
        g_st.railPlaying = false;
    } else if (strcmp(cmd, "loop") == 0) {
        g_st.railLoop = (iVal != 0);
    } else if (strcmp(cmd, "duration") == 0) {
        g_st.railDuration = ClampF(fVal, 1.5f, 35.0f);
    } else if (strcmp(cmd, "preset") == 0) {
        float px = g_st.anchorX, py = g_st.anchorY, pz = g_st.anchorZ, h = 0.0f;
        GetLocalPlayerPos(px, py, pz, h);
        float fwdX = -sinf(h), fwdY = cosf(h);
        float sideX = cosf(h), sideY = sinf(h);
        g_st.railPlaying = false;
        if (iVal == 1) {
            // Low-Angle Fight Hero Shot
            g_st.mode = Mode::Track;
            g_st.tgtX = px + fwdX * 2.5f + sideX * 1.1f;
            g_st.tgtY = py + fwdY * 2.5f + sideY * 1.1f;
            g_st.tgtZ = pz - 0.35f;
            g_st.tgtFov = 54.0f;
            g_st.tgtRoll = -8.0f;
        } else if (iVal == 2) {
            // Portrait Telephoto (38 deg lens)
            g_st.mode = Mode::Track;
            g_st.tgtX = px + fwdX * 2.8f + sideX * 0.45f;
            g_st.tgtY = py + fwdY * 2.8f + sideY * 0.45f;
            g_st.tgtZ = pz + 0.55f;
            g_st.tgtFov = 38.0f;
            g_st.tgtRoll = 0.0f;
        } else if (iVal == 3) {
            // 360 Action Orbit
            g_st.mode = Mode::Orbit;
            g_st.orbitRadius = 3.8f;
            g_st.orbitHeight = 0.45f;
            g_st.orbitSpeed = 0.65f;
            g_st.tgtFov = 62.0f;
            g_st.tgtRoll = 4.0f;
        } else if (iVal == 4) {
            // Overhead Crane Fight Shot
            g_st.mode = Mode::Track;
            g_st.tgtX = px - fwdX * 3.8f + sideX * 2.2f;
            g_st.tgtY = py - fwdY * 3.8f + sideY * 2.2f;
            g_st.tgtZ = pz + 4.4f;
            g_st.tgtFov = 72.0f;
            g_st.tgtRoll = 0.0f;
        }
    } else if (strcmp(cmd, "reset") == 0) {
        g_st.tgtFov = 68.0f;
        g_st.tgtRoll = 0.0f;
        g_st.railPlaying = false;
        g_st.mode = Mode::FreeFly;
    }
}

void OnMouseDelta(float dx, float dy) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_st.active || !g_st.flyControl || g_st.railPlaying) return;
    const float sens = 0.0026f;
    g_st.tgtYaw = WrapAngle(g_st.tgtYaw - dx * sens);
    g_st.tgtPitch = ClampF(g_st.tgtPitch - dy * sens, -1.42f, 1.42f);
}

void OnMouseWheel(float deltaY) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_st.active || !g_st.flyControl) return;
    g_st.tgtFov = ClampF(g_st.tgtFov - deltaY * 2.5f, 22.0f, 100.0f);
}

void OnRawKey(int vkCode, bool down) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_st.active) return;
    switch (vkCode) {
        case 'W': g_st.kW = down; break;
        case 'S': g_st.kS = down; break;
        case 'A': g_st.kA = down; break;
        case 'D': g_st.kD = down; break;
        case 'Q': g_st.kQ = down; break;
        case 'E': g_st.kE = down; break;
        case 0x10: g_st.kShift = down; break; // VK_SHIFT
        case 0x12: g_st.kAlt = down; break;   // VK_MENU
        default: break;
    }
}

void Update(float dt) {
    if (dt <= 0.0f || dt > 0.1f) dt = 0.016f;

    float outX = 0.0f, outY = 0.0f, outZ = 0.0f;
    float lookX = 0.0f, lookY = 0.0f, lookZ = 0.0f;
    float outFov = 68.0f, outRoll = 0.0f;
    float upOffX = 0.0f, upOffY = 0.0f, upOffZ = 0.0f;

    {
        std::lock_guard<std::mutex> lk(g_mtx);
        if (!g_st.active) return;

        float px = g_st.anchorX, py = g_st.anchorY, pz = g_st.anchorZ, pHead = 0.0f;
        bool hasPlayer = GetLocalPlayerPos(px, py, pz, pHead);

        if (g_st.railPlaying && g_st.keyframes.size() >= 2) {
            g_st.railElapsed += dt;
            float u = g_st.railElapsed / g_st.railDuration;
            if (u >= 1.0f) {
                if (g_st.railLoop) {
                    g_st.railElapsed = fmodf(g_st.railElapsed, g_st.railDuration);
                    u = g_st.railElapsed / g_st.railDuration;
                } else {
                    u = 1.0f;
                    g_st.railPlaying = false;
                }
            }
            float eased = g_st.railLoop ? u : SmoothStep01(u);
            size_t n = g_st.keyframes.size();
            float segF = eased * (float)(n - 1);
            int i1 = (int)floorf(segF);
            if (i1 >= (int)n - 1) i1 = (int)n - 2;
            float lt = segF - (float)i1;
            int i0 = (i1 > 0) ? (i1 - 1) : 0;
            int i2 = i1 + 1;
            int i3 = (i2 + 1 < (int)n) ? (i2 + 1) : (int)n - 1;

            const Keyframe &k0 = g_st.keyframes[i0];
            const Keyframe &k1 = g_st.keyframes[i1];
            const Keyframe &k2 = g_st.keyframes[i2];
            const Keyframe &k3 = g_st.keyframes[i3];

            g_st.curX = CatmullRom(k0.x, k1.x, k2.x, k3.x, lt);
            g_st.curY = CatmullRom(k0.y, k1.y, k2.y, k3.y, lt);
            g_st.curZ = CatmullRom(k0.z, k1.z, k2.z, k3.z, lt);
            g_st.curYaw = LerpAngle(k1.yaw, k2.yaw, lt);
            g_st.curPitch = k1.pitch + (k2.pitch - k1.pitch) * lt;
            g_st.curFov = ClampF(CatmullRom(k0.fov, k1.fov, k2.fov, k3.fov, lt), 22.0f, 100.0f);
            g_st.curRoll = ClampF(CatmullRom(k0.roll, k1.roll, k2.roll, k3.roll, lt), -35.0f, 35.0f);

            g_st.tgtX = g_st.curX; g_st.tgtY = g_st.curY; g_st.tgtZ = g_st.curZ;
            g_st.tgtYaw = g_st.curYaw; g_st.tgtPitch = g_st.curPitch;
            g_st.tgtFov = g_st.curFov; g_st.tgtRoll = g_st.curRoll;
        } else {
            if (g_st.mode == Mode::Orbit && hasPlayer) {
                g_st.orbitAngle += g_st.orbitSpeed * dt;
                g_st.tgtX = px + cosf(g_st.orbitAngle) * g_st.orbitRadius;
                g_st.tgtY = py + sinf(g_st.orbitAngle) * g_st.orbitRadius;
                g_st.tgtZ = pz + g_st.orbitHeight;
                float ldx = px - g_st.tgtX;
                float ldy = py - g_st.tgtY;
                float ldz = (pz + 0.35f) - g_st.tgtZ;
                float horiz = sqrtf(ldx * ldx + ldy * ldy);
                g_st.tgtYaw = atan2f(-ldx, ldy);
                g_st.tgtPitch = atan2f(ldz, horiz > 0.01f ? horiz : 0.01f);
            } else {
                // WASD + Q/E smooth 3D flight
                if (g_st.flyControl) {
                    float spd = g_st.moveSpeed;
                    if (g_st.kShift) spd *= 2.4f;
                    if (g_st.kAlt) spd *= 0.28f;

                    float cp = cosf(g_st.tgtPitch);
                    float fx = -sinf(g_st.tgtYaw) * cp;
                    float fy = cosf(g_st.tgtYaw) * cp;
                    float fz = sinf(g_st.tgtPitch);
                    float rx = cosf(g_st.tgtYaw);
                    float ry = sinf(g_st.tgtYaw);

                    float mx = 0.0f, my = 0.0f, mz = 0.0f;
                    if (g_st.kW) { mx += fx; my += fy; mz += fz; }
                    if (g_st.kS) { mx -= fx; my -= fy; mz -= fz; }
                    if (g_st.kD) { mx += rx; my += ry; }
                    if (g_st.kA) { mx -= rx; my -= ry; }
                    if (g_st.kE) { mz += 1.0f; }
                    if (g_st.kQ) { mz -= 1.0f; }

                    float mlen = sqrtf(mx * mx + my * my + mz * mz);
                    if (mlen > 0.01f) {
                        float step = (spd * dt) / mlen;
                        g_st.tgtX += mx * step;
                        g_st.tgtY += my * step;
                        g_st.tgtZ += mz * step;
                    }
                }
                ClampToAnchorRadius(g_st);

                if (g_st.mode == Mode::Track && hasPlayer) {
                    float ldx = px - g_st.tgtX;
                    float ldy = py - g_st.tgtY;
                    float ldz = (pz + 0.35f) - g_st.tgtZ;
                    float horiz = sqrtf(ldx * ldx + ldy * ldy);
                    g_st.tgtYaw = atan2f(-ldx, ldy);
                    g_st.tgtPitch = atan2f(ldz, horiz > 0.01f ? horiz : 0.01f);
                }
            }

            // Exponential gimbal damping (frame-rate independent 60-144 FPS)
            float stiffness = 24.0f * (1.0f - g_st.smoothness * 0.88f);
            float alpha = 1.0f - expf(-stiffness * dt);
            g_st.curX += (g_st.tgtX - g_st.curX) * alpha;
            g_st.curY += (g_st.tgtY - g_st.curY) * alpha;
            g_st.curZ += (g_st.tgtZ - g_st.curZ) * alpha;
            g_st.curYaw = LerpAngle(g_st.curYaw, g_st.tgtYaw, alpha);
            g_st.curPitch += (g_st.tgtPitch - g_st.curPitch) * alpha;
            g_st.curFov += (g_st.tgtFov - g_st.curFov) * alpha;
            g_st.curRoll += (g_st.tgtRoll - g_st.curRoll) * alpha;
        }

        outX = g_st.curX; outY = g_st.curY; outZ = g_st.curZ;
        float cp = cosf(g_st.curPitch);
        float fx = -sinf(g_st.curYaw) * cp;
        float fy = cosf(g_st.curYaw) * cp;
        float fz = sinf(g_st.curPitch);
        lookX = outX + fx * 10.0f;
        lookY = outY + fy * 10.0f;
        lookZ = outZ + fz * 10.0f;
        outFov = g_st.curFov;
        outRoll = g_st.curRoll;

        // Compute Dutch-tilt Up-vector offset for GTA:SA's fixed camera mode
        float rx = cosf(g_st.curYaw);
        float ry = sinf(g_st.curYaw);
        float rollRad = outRoll * kDegToRad;
        float sinR = sinf(rollRad);
        float cosR = cosf(rollRad);
        upOffX = rx * sinR;
        upOffY = ry * sinR;
        upOffZ = cosR - 1.0f;
    }

    TheCamera.SetCamPositionForFixedMode(CVector(outX, outY, outZ), CVector(upOffX, upOffY, upOffZ));
    TheCamera.TakeControlNoEntity(CVector(lookX, lookY, lookZ), 2, 1);
    TheCamera.Cams[TheCamera.ActiveCam].FOV = outFov;
}

} // namespace CinematicCam
