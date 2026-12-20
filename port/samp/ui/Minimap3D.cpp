#include "Minimap3D.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "Code/Core/Camera.h"
#include "Code/Core/Game.h"
#include "Code/Core/Pools.h"
#include "Code/Core/Timer.h"
#include "Code/Core/World.h"
#include "Code/FrontEnd/MobileMenu.h"
#include "Code/FrontEnd/Radar.h"
#include "Code/FrontEnd/loadingscreen.h"
#include "Code/Animation/CutsceneMgr.h"
#include "Code/Objects/CutsceneObject.h"
#include "Code/Peds/CopPed.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Renderer/sprite2d.h"
#include "Code/Vehicles/Heli.h"
#include "Code/Vehicles/Planes.h"
#include "Code/Vehicles/Vehicle.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"

extern RwTexture *gRadarTextures[RADAR_NUM_TILES * RADAR_NUM_TILES];

namespace Minimap3D {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;

bool g_hidden = false;
float g_smoothRange = 175.0f;
float g_smoothTiltDeg = 34.0f;

struct ClipVert {
    float x, y;
    float u, v;
    float r, g, b, a;
};

static inline float ClampF(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline uint8_t ToU8(float v) {
    int iv = (int)(ClampF(v, 0.0f, 1.0f) * 255.0f + 0.5f);
    return (uint8_t)iv;
}

static void SetRw2DState() {
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)0);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)0);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)1);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)0);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
}

static void DrawPolyRW(const ClipVert *verts, int count, RwRaster *raster) {
    if (count < 3 || count > 16) return;

    const RwReal nearZ = CSprite2d::NearScreenZ;
    const RwReal rhw = CSprite2d::RecipNearClip;

    RwIm2DVertex rwVerts[16];
    RwImVertexIndex indices[48];
    for (int i = 0; i < count; ++i) {
        RwIm2DVertexSetScreenX(&rwVerts[i], verts[i].x);
        RwIm2DVertexSetScreenY(&rwVerts[i], verts[i].y);
        RwIm2DVertexSetScreenZ(&rwVerts[i], nearZ);
        RwIm2DVertexSetRecipCameraZ(&rwVerts[i], rhw);
        RwIm2DVertexSetIntRGBA(&rwVerts[i],
                               ToU8(verts[i].r), ToU8(verts[i].g),
                               ToU8(verts[i].b), ToU8(verts[i].a));
        RwIm2DVertexSetU(&rwVerts[i], verts[i].u, rhw);
        RwIm2DVertexSetV(&rwVerts[i], verts[i].v, rhw);
    }

    int idxCount = 0;
    for (int i = 1; i + 1 < count; ++i) {
        indices[idxCount++] = 0;
        indices[idxCount++] = (RwImVertexIndex)i;
        indices[idxCount++] = (RwImVertexIndex)(i + 1);
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)raster);
    RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST, rwVerts, count, indices, idxCount);
}

static void DrawSolidRect(float x0, float y0, float x1, float y1,
                          float r, float g, float b, float a) {
    ClipVert v[4] = {
        {x0, y0, 0.0f, 0.0f, r, g, b, a},
        {x1, y0, 0.0f, 0.0f, r, g, b, a},
        {x1, y1, 0.0f, 0.0f, r, g, b, a},
        {x0, y1, 0.0f, 0.0f, r, g, b, a},
    };
    DrawPolyRW(v, 4, nullptr);
}

static void DrawGradientRectV(float x0, float y0, float x1, float y1,
                              float rTop, float gTop, float bTop, float aTop,
                              float rBot, float gBot, float bBot, float aBot) {
    ClipVert v[4] = {
        {x0, y0, 0.0f, 0.0f, rTop, gTop, bTop, aTop},
        {x1, y0, 0.0f, 0.0f, rTop, gTop, bTop, aTop},
        {x1, y1, 0.0f, 0.0f, rBot, gBot, bBot, aBot},
        {x0, y1, 0.0f, 0.0f, rBot, gBot, bBot, aBot},
    };
    DrawPolyRW(v, 4, nullptr);
}

static void DrawBorderRect(float x0, float y0, float x1, float y1, float thick,
                           float r, float g, float b, float a) {
    DrawSolidRect(x0, y0, x1, y0 + thick, r, g, b, a);
    DrawSolidRect(x0, y1 - thick, x1, y1, r, g, b, a);
    DrawSolidRect(x0, y0 + thick, x0 + thick, y1 - thick, r, g, b, a);
    DrawSolidRect(x1 - thick, y0 + thick, x1, y1 - thick, r, g, b, a);
}

static void DrawTexturedQuad(float cx, float cy, float halfW, float halfH,
                             RwRaster *raster, float r, float g, float b, float a) {
    ClipVert v[4] = {
        {cx - halfW, cy - halfH, 0.0f, 0.0f, r, g, b, a},
        {cx + halfW, cy - halfH, 1.0f, 0.0f, r, g, b, a},
        {cx + halfW, cy + halfH, 1.0f, 1.0f, r, g, b, a},
        {cx - halfW, cy + halfH, 0.0f, 1.0f, r, g, b, a},
    };
    DrawPolyRW(v, 4, raster);
}

// Sutherland-Hodgman polygon clip against a 2D half-space
static int ClipAgainstEdge(const ClipVert *in, int inCount, ClipVert *out,
                           int edge, float bound) {
    if (inCount <= 0) return 0;
    auto inside = [&](const ClipVert &v) -> bool {
        switch (edge) {
        case 0: return v.x >= bound; // left
        case 1: return v.x <= bound; // right
        case 2: return v.y >= bound; // top
        default: return v.y <= bound; // bottom
        }
    };
    auto intersect = [&](const ClipVert &a, const ClipVert &b) -> ClipVert {
        float da = 0.0f, db = 0.0f;
        if (edge == 0 || edge == 1) {
            da = a.x - bound;
            db = b.x - bound;
        } else {
            da = a.y - bound;
            db = b.y - bound;
        }
        float denom = da - db;
        float t = (fabsf(denom) > 1e-6f) ? ClampF(da / denom, 0.0f, 1.0f) : 0.0f;
        ClipVert res;
        res.x = a.x + (b.x - a.x) * t;
        res.y = a.y + (b.y - a.y) * t;
        res.u = a.u + (b.u - a.u) * t;
        res.v = a.v + (b.v - a.v) * t;
        res.r = a.r + (b.r - a.r) * t;
        res.g = a.g + (b.g - a.g) * t;
        res.b = a.b + (b.b - a.b) * t;
        res.a = a.a + (b.a - a.a) * t;
        return res;
    };

    int outCount = 0;
    ClipVert prev = in[inCount - 1];
    bool prevIn = inside(prev);
    for (int i = 0; i < inCount; ++i) {
        const ClipVert &cur = in[i];
        bool curIn = inside(cur);
        if (curIn) {
            if (!prevIn && outCount < 16) out[outCount++] = intersect(prev, cur);
            if (outCount < 16) out[outCount++] = cur;
        } else if (prevIn) {
            if (outCount < 16) out[outCount++] = intersect(prev, cur);
        }
        prev = cur;
        prevIn = curIn;
    }
    return outCount;
}

static int ClipPolyToRect(const ClipVert *in, int inCount, ClipVert *out,
                          float minX, float minY, float maxX, float maxY) {
    ClipVert tmpA[16], tmpB[16];
    int n = ClipAgainstEdge(in, inCount, tmpA, 0, minX);
    n = ClipAgainstEdge(tmpA, n, tmpB, 1, maxX);
    n = ClipAgainstEdge(tmpB, n, tmpA, 2, minY);
    return ClipAgainstEdge(tmpA, n, out, 3, maxY);
}

// 3D Perspective Minimap Projection Parameters
struct PerspectiveMap {
    float playerX = 0.0f;
    float playerY = 0.0f;
    float camSin = 0.0f;
    float camCos = 1.0f;
    float range = 180.0f;

    // 3D camera tilt
    float sinTilt = 0.56f;
    float cosTilt = 0.83f;
    float camDist = 2.6f; // perspective distance in normalized radar units

    // Screen-space viewport rectangle
    float left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
    float width = 0.0f, height = 0.0f;
    float anchorX = 0.0f; // screen X of player (center)
    float anchorY = 0.0f; // screen Y of player (~63% down for forward road view)

    // Project a world (wx, wy) coordinate onto the tilted 3D minimap plane.
    // Returns false if behind the perspective near plane.
    bool Project(float wx, float wy, float &outSx, float &outSy, float &outScale) const {
        float dx = (wx - playerX) / range;
        float dy = (wy - playerY) / range;

        // Rotate into camera-aligned space:
        // camFwd = (-camSin, camCos), camRight = (camCos, camSin)
        // lx = right on screen, ly = forward (up on screen)
        float lx = dx * camCos + dy * camSin;
        float ly = -dx * camSin + dy * camCos;

        // Tilt plane backward around X-axis:
        // Forward points (ly > 0) recede deeper (z increases -> perspective foreshortening!)
        float z = camDist + ly * sinTilt;
        if (z < 0.25f) return false;

        float persp = camDist / z;
        float projX = lx * persp;
        float projY = ly * cosTilt * persp;

        // Map normalized coords onto the screen rectangle
        float scaleX = width * 0.52f;
        float scaleY = height * 0.62f;
        outSx = anchorX + projX * scaleX;
        outSy = anchorY - projY * scaleY;
        outScale = persp;
        return true;
    }
};

static void DrawPlayerArrow(float cx, float cy, float size, float relAngleRad) {
    // Crisp GTA V directional chevron arrow with dark shadow outline
    const float c = cosf(relAngleRad);
    const float s = sinf(relAngleRad);
    auto rot = [&](float x, float y, float &ox, float &oy) {
        ox = cx + x * c - y * s;
        oy = cy + x * s + y * c;
    };

    auto drawChevron = [&](float sc, float r, float g, float b, float a) {
        float tx, ty, rx, ry, bx, by, lx, ly;
        rot(0.0f, -size * 1.15f * sc, tx, ty);       // tip
        rot(size * 0.85f * sc, size * 0.85f * sc, rx, ry);  // right wing
        rot(0.0f, size * 0.35f * sc, bx, by);        // notch
        rot(-size * 0.85f * sc, size * 0.85f * sc, lx, ly); // left wing

        // Left triangle
        ClipVert t1[3] = {
            {tx, ty, 0, 0, r, g, b, a},
            {bx, by, 0, 0, r, g, b, a},
            {lx, ly, 0, 0, r, g, b, a},
        };
        // Right triangle
        ClipVert t2[3] = {
            {tx, ty, 0, 0, r, g, b, a},
            {rx, ry, 0, 0, r, g, b, a},
            {bx, by, 0, 0, r, g, b, a},
        };
        DrawPolyRW(t1, 3, nullptr);
        DrawPolyRW(t2, 3, nullptr);
    };

    drawChevron(1.28f, 0.04f, 0.05f, 0.07f, 0.92f); // dark outline
    drawChevron(1.00f, 1.00f, 1.00f, 1.00f, 1.00f); // bright white arrow
}

static void DrawColoredMarker(float sx, float sy, float halfSize,
                              uint32_t rgba, int heightDiff) {
    float r = ((rgba >> 24) & 0xFF) / 255.0f;
    float g = ((rgba >> 16) & 0xFF) / 255.0f;
    float b = ((rgba >> 8) & 0xFF) / 255.0f;
    float a = (rgba & 0xFF) / 255.0f;
    if (a < 0.25f) a = 1.0f;

    if (heightDiff == BLIP_HEIGHER_THAN_PLAYER) {
        // Upward triangle with dark border
        float o = halfSize * 1.35f;
        ClipVert bg[3] = {
            {sx, sy - o, 0, 0, 0, 0, 0, 0.9f},
            {sx + o, sy + o, 0, 0, 0, 0, 0, 0.9f},
            {sx - o, sy + o, 0, 0, 0, 0, 0, 0.9f},
        };
        ClipVert fg[3] = {
            {sx, sy - halfSize, 0, 0, r, g, b, a},
            {sx + halfSize, sy + halfSize, 0, 0, r, g, b, a},
            {sx - halfSize, sy + halfSize, 0, 0, r, g, b, a},
        };
        DrawPolyRW(bg, 3, nullptr);
        DrawPolyRW(fg, 3, nullptr);
    } else if (heightDiff == BLIP_LOWER_THAN_PLAYER) {
        // Downward triangle with dark border
        float o = halfSize * 1.35f;
        ClipVert bg[3] = {
            {sx - o, sy - o, 0, 0, 0, 0, 0, 0.9f},
            {sx + o, sy - o, 0, 0, 0, 0, 0, 0.9f},
            {sx, sy + o, 0, 0, 0, 0, 0, 0.9f},
        };
        ClipVert fg[3] = {
            {sx - halfSize, sy - halfSize, 0, 0, r, g, b, a},
            {sx + halfSize, sy - halfSize, 0, 0, r, g, b, a},
            {sx, sy + halfSize, 0, 0, r, g, b, a},
        };
        DrawPolyRW(bg, 3, nullptr);
        DrawPolyRW(fg, 3, nullptr);
    } else {
        float o = halfSize + 1.5f;
        DrawSolidRect(sx - o, sy - o, sx + o, sy + o, 0.0f, 0.0f, 0.0f, 0.90f);
        DrawSolidRect(sx - halfSize, sy - halfSize, sx + halfSize, sy + halfSize, r, g, b, a);
    }
}

} // namespace

void SetHidden(bool hidden) {
    g_hidden = hidden;
}

bool IsHidden() {
    return g_hidden;
}

void Render(int screenWidth, int screenHeight) {
    if (g_hidden || screenWidth <= 0 || screenHeight <= 0) return;
    if (gMobileMenu.IsActive() || CLoadingScreen::IsActive() || CCutsceneMgr::IsCutsceneRunning()) return;
    if (CTimer::m_UserPause || CTimer::m_CodePause) return;

    CPlayerPed *ped = FindPlayerPed(-1);
    if (!ped) return;

    CVector playerPos = FindPlayerCentreOfWorldForMap(0);
    CVehicle *veh = FindPlayerVehicle(-1, false);

    // Keep the 3x3 GTA:SA radar tiles around the player streamed in
    CRadar::StreamRadarSections(playerPos);

    // Compute target zoom range and 3D tilt angle (GTA V style: tilts & zooms out smoothly when driving fast)
    float targetRange = 165.0f;
    float targetTiltDeg = 32.0f;
    if (veh) {
        float speed = FindPlayerSpeed(-1).Magnitude(); // GTA units (~0.0 to ~1.2)
        float t = ClampF((speed - 0.12f) / 0.75f, 0.0f, 1.0f);
        targetRange = 185.0f + t * 145.0f;
        targetTiltDeg = 36.0f + t * 14.0f;
    }
    float dt = ClampF(CTimer::GetTimeElapsedInSeconds(), 0.001f, 0.1f);
    float lerp = ClampF(dt * 6.0f, 0.0f, 1.0f);
    g_smoothRange += (targetRange - g_smoothRange) * lerp;
    g_smoothTiltDeg += (targetTiltDeg - g_smoothTiltDeg) * lerp;

    // Camera heading (matches CRadar::CalculateCachedSinCos)
    CVector camFwd = TheCamera.GetMatrix().GetForward();
    float camAngle = atan2f(-camFwd.x, camFwd.y); // 0 = North (+Y), CCW positive

    // Responsive GTA V rectangle sizing:
    // - Windows PC: bottom-left (classic GTA V / FiveM PC)
    // - Android & iOS: top-left (clear of bottom-left touch joystick & safe from notch)
    float sw = (float)screenWidth;
    float sh = (float)screenHeight;
    float mapW = ClampF(sw * 0.155f, 190.0f, 340.0f);
    float mapH = ClampF(mapW * 0.62f, 118.0f, 210.0f);
    float barH = ClampF(sh * 0.011f, 8.0f, 13.0f);
    float barGap = 4.0f;
    float framePad = 4.0f;
    float totalH = mapH + barGap + barH;

#if defined(GTASA_WINDOWS) || defined(_WIN32)
    float marginX = ClampF(sw * 0.016f, 16.0f, 36.0f);
    float marginY = ClampF(sh * 0.022f, 16.0f, 34.0f);
    float mapLeft = marginX;
    float mapBottom = sh - marginY - barH - barGap;
    float mapTop = mapBottom - mapH;
#else
    float marginX = ClampF(sw * 0.026f, 22.0f, 56.0f);
    float marginY = ClampF(sh * 0.028f, 18.0f, 36.0f);
    float mapLeft = marginX;
    float mapTop = marginY;
    float mapBottom = mapTop + mapH;
#endif
    float mapRight = mapLeft + mapW;

    PerspectiveMap pm;
    pm.playerX = playerPos.x;
    pm.playerY = playerPos.y;
    pm.camSin = sinf(camAngle);
    pm.camCos = cosf(camAngle);
    pm.range = g_smoothRange;
    pm.sinTilt = sinf(g_smoothTiltDeg * kDegToRad);
    pm.cosTilt = cosf(g_smoothTiltDeg * kDegToRad);
    pm.camDist = 2.45f;
    pm.left = mapLeft;
    pm.top = mapTop;
    pm.right = mapRight;
    pm.bottom = mapBottom;
    pm.width = mapW;
    pm.height = mapH;
    pm.anchorX = mapLeft + mapW * 0.50f;
    pm.anchorY = mapTop + mapH * 0.63f; // GTA V offset: more road visible ahead

    SetRw2DState();

    // 1. Sleek dark outer bezel frame (covers map + health/armour bars)
    DrawSolidRect(mapLeft - framePad, mapTop - framePad,
                  mapRight + framePad, mapTop + totalH + framePad,
                  0.04f, 0.05f, 0.08f, 0.84f);

    // 2. Ocean / background fill inside minimap viewport
    DrawGradientRectV(mapLeft, mapTop, mapRight, mapBottom,
                      0.22f, 0.34f, 0.48f, 0.96f,
                      0.31f, 0.45f, 0.60f, 0.96f);

    // 3. Perspective-projected 3D radar map tiles (only in main exterior world)
    if (CGame::currArea == AREA_MAIN_MAP && ped->GetAreaCode() == AREA_MAIN_MAP) {
        int centerTx = (int)floorf((playerPos.x + (float)RADAR_MAP_HALF_SIZE) / (float)RADAR_TILE_SIZE);
        int centerTy = (int)floorf(((float)RADAR_MAP_HALF_SIZE - playerPos.y) / (float)RADAR_TILE_SIZE);

        // Subdivide each tile into 4x4 sub-quads for rock-solid perspective-correct UVs on GLES2
        constexpr int kSub = 4;
        for (int ty = centerTy - 1; ty <= centerTy + 1; ++ty) {
            if (ty < 0 || ty >= RADAR_NUM_TILES) continue;
            for (int tx = centerTx - 1; tx <= centerTx + 1; ++tx) {
                if (tx < 0 || tx >= RADAR_NUM_TILES) continue;
                RwTexture *tex = gRadarTextures[tx + ty * RADAR_NUM_TILES];
                if (!tex) continue;
                RwRaster *raster = RwTextureGetRaster(tex);
                if (!raster) continue;

                float tileMinX = -(float)RADAR_MAP_HALF_SIZE + (float)(tx * RADAR_TILE_SIZE);
                float tileMaxY = (float)RADAR_MAP_HALF_SIZE - (float)(ty * RADAR_TILE_SIZE);
                float step = (float)RADAR_TILE_SIZE / (float)kSub;
                float uvStep = 1.0f / (float)kSub;

                for (int syIdx = 0; syIdx < kSub; ++syIdx) {
                    float wy0 = tileMaxY - syIdx * step;
                    float wy1 = wy0 - step;
                    float v0 = syIdx * uvStep;
                    float v1 = v0 + uvStep;

                    for (int sxIdx = 0; sxIdx < kSub; ++sxIdx) {
                        float wx0 = tileMinX + sxIdx * step;
                        float wx1 = wx0 + step;
                        float u0 = sxIdx * uvStep;
                        float u1 = u0 + uvStep;

                        float px[4], py[4], ps[4];
                        const float wxs[4] = {wx0, wx1, wx1, wx0};
                        const float wys[4] = {wy0, wy0, wy1, wy1};
                        const float us[4] = {u0, u1, u1, u0};
                        const float vs[4] = {v0, v0, v1, v1};

                        bool ok = true;
                        for (int k = 0; k < 4; ++k) {
                            if (!pm.Project(wxs[k], wys[k], px[k], py[k], ps[k])) {
                                ok = false;
                                break;
                            }
                        }
                        if (!ok) continue;

                        // Quick bounding-box reject before clipping
                        float minX = px[0], maxX = px[0], minY = py[0], maxY = py[0];
                        for (int k = 1; k < 4; ++k) {
                            if (px[k] < minX) minX = px[k];
                            if (px[k] > maxX) maxX = px[k];
                            if (py[k] < minY) minY = py[k];
                            if (py[k] > maxY) maxY = py[k];
                        }
                        if (maxX < mapLeft || minX > mapRight || maxY < mapTop || minY > mapBottom)
                            continue;

                        ClipVert quad[4];
                        for (int k = 0; k < 4; ++k) {
                            // Subtle depth brightness modulation for 3D feel
                            float shade = ClampF(0.76f + 0.24f * ps[k], 0.72f, 1.0f);
                            quad[k] = {px[k], py[k], us[k], vs[k], shade, shade, shade, 0.96f};
                        }

                        ClipVert clipped[16];
                        int num = ClipPolyToRect(quad, 4, clipped, mapLeft, mapTop, mapRight, mapBottom);
                        if (num >= 3) {
                            DrawPolyRW(clipped, num, raster);
                        }
                    }
                }
            }
        }
    }

    // 4. Subtle top-edge horizon vignette (enhances GTA V 3D perspective depth)
    DrawGradientRectV(mapLeft, mapTop, mapRight, mapTop + mapH * 0.22f,
                      0.03f, 0.05f, 0.09f, 0.58f,
                      0.03f, 0.05f, 0.09f, 0.00f);

    // 5. Crisp inner border around map viewport
    DrawBorderRect(mapLeft, mapTop, mapRight, mapBottom, 1.5f, 0.90f, 0.95f, 1.0f, 0.22f);

    // 6. Blips from CRadar::ms_RadarTrace (server MapIcons, player markers, waypoints, pickups)
    float blipBaseSize = ClampF(mapW * 0.032f, 6.0f, 10.5f);
    for (int i = 0; i < MAX_RADAR_TRACES; ++i) {
        const sRadarTrace &tr = CRadar::ms_RadarTrace[i];
        if (!tr.bTrackingBlip) continue;
        if (tr.nBlipDisplayFlag != BLIPDISPLAY_BLIPONLY && tr.nBlipDisplayFlag != BLIPDISPLAY_BOTH) continue;

        CVector pos = tr.position;
        if (tr.BlipType == BLIPTYPE_CAR) {
            CVehicle *v = CPools::GetVehiclePool().GetAt(tr.PoolIndex);
            if (!v) continue;
            pos = v->GetPosition();
        } else if (tr.BlipType == BLIPTYPE_CHAR) {
            CPed *p = CPools::GetPedPool().GetAt(tr.PoolIndex);
            if (!p) continue;
            pos = p->GetPosition();
        } else if (tr.BlipType == BLIPTYPE_OBJECT) {
            CObject *o = CPools::GetObjectPool().GetAt(tr.PoolIndex);
            if (!o) continue;
            pos = o->GetPosition();
        } else if (tr.BlipType != BLIPTYPE_COORDS && tr.BlipType != BLIPTYPE_CONTACT) {
            continue;
        }

        float sx = 0.0f, sy = 0.0f, scale = 1.0f;
        bool projected = pm.Project(pos.x, pos.y, sx, sy, scale);

        // Check if outside viewport
        bool outside = !projected || sx < mapLeft + 4.0f || sx > mapRight - 4.0f ||
                       sy < mapTop + 4.0f || sy > mapBottom - 4.0f;
        if (outside) {
            if (tr.bShortRange) continue;
            // Clamp long-range blips cleanly to the minimap perimeter
            float dx = pos.x - playerPos.x;
            float dy = pos.y - playerPos.y;
            float lx = dx * pm.camCos + dy * pm.camSin;
            float ly = -dx * pm.camSin + dy * pm.camCos;
            float len = sqrtf(lx * lx + ly * ly);
            if (len < 1e-4f) continue;
            float nx = lx / len;
            float ny = -ly / len;
            float halfW = (mapRight - mapLeft) * 0.5f - 6.0f;
            float halfH = (mapBottom - mapTop) * 0.5f - 6.0f;
            float tx = fabsf(nx) > 1e-4f ? halfW / fabsf(nx) : 1e9f;
            float ty = fabsf(ny) > 1e-4f ? halfH / fabsf(ny) : 1e9f;
            float t = tx < ty ? tx : ty;
            sx = (mapLeft + mapRight) * 0.5f + nx * t;
            sy = (mapTop + mapBottom) * 0.5f + ny * t;
            scale = 0.85f;
        }

        float drawSz = blipBaseSize * ClampF(0.75f + 0.25f * scale, 0.72f, 1.15f);
        if (tr.nBlipSprite > RADAR_SPRITE_NONE && tr.nBlipSprite < MAX_RADAR_SPRITE_BLIPS &&
            CRadar::RadarBlipSprites[tr.nBlipSprite].mpTexture) {
            RwRaster *br = RwTextureGetRaster(CRadar::RadarBlipSprites[tr.nBlipSprite].mpTexture);
            if (br) {
                DrawTexturedQuad(sx, sy, drawSz * 1.15f, drawSz * 1.15f, br, 1.0f, 1.0f, 1.0f, 1.0f);
                continue;
            }
        }

        uint32_t col = CRadar::GetRadarTraceColour(tr.nColour, tr.bBright, tr.bFriendly);
        float dz = pos.z - playerPos.z;
        int hDiff = BLIP_LEVEL_TO_PLAYER;
        if (dz > 4.0f) hDiff = BLIP_HEIGHER_THAN_PLAYER;
        else if (dz < -4.0f) hDiff = BLIP_LOWER_THAN_PLAYER;
        DrawColoredMarker(sx, sy, drawSz * 0.65f, col, hDiff);
    }

    // 7. North ("N") indicator clamped to minimap edge
    {
        // North (dx=0, dy=+1) -> lx = camSin, ly = camCos -> screen (lx, -ly)
        float nx = pm.camSin;
        float ny = -pm.camCos;
        float halfW = (mapRight - mapLeft) * 0.5f - 2.0f;
        float halfH = (mapBottom - mapTop) * 0.5f - 2.0f;
        float tx = fabsf(nx) > 1e-4f ? halfW / fabsf(nx) : 1e9f;
        float ty = fabsf(ny) > 1e-4f ? halfH / fabsf(ny) : 1e9f;
        float t = tx < ty ? tx : ty;
        float cx = (mapLeft + mapRight) * 0.5f + nx * t;
        float cy = (mapTop + mapBottom) * 0.5f + ny * t;
        if (CRadar::RadarBlipSprites[RADAR_SPRITE_NORTH].mpTexture) {
            RwRaster *nr = RwTextureGetRaster(CRadar::RadarBlipSprites[RADAR_SPRITE_NORTH].mpTexture);
            if (nr) {
                DrawTexturedQuad(cx, cy, blipBaseSize * 1.1f, blipBaseSize * 1.1f, nr, 1.0f, 1.0f, 1.0f, 1.0f);
            }
        }
    }

    // 8. Directional Player Arrow (offset at 63% down, rotating relative to camera)
    {
        float pedHeading = veh ? veh->GetHeading() : ped->m_fCurrentHeading;
        // Relative heading on screen: 0 = pointing straight up
        float relAngle = -(pedHeading - camAngle);
        DrawPlayerArrow(pm.anchorX, pm.anchorY, ClampF(mapW * 0.030f, 6.0f, 9.5f), relAngle);
    }

    // 9. GTA V style Health & Armour (and Breath when underwater) bars directly below the minimap
    {
        float barTop = mapBottom + barGap;
        float barBot = barTop + barH;
        float midGap = 3.0f;
        float halfBarW = (mapW - midGap) * 0.5f;

        // Health (left half)
        float hp = ClampF(ped->m_nHealth / 100.0f, 0.0f, 1.0f);
        bool lowHp = hp < 0.25f;
        float hpR = lowHp ? 0.90f : 0.26f;
        float hpG = lowHp ? 0.24f : 0.78f;
        float hpB = lowHp ? 0.24f : 0.38f;
        DrawSolidRect(mapLeft, barTop, mapLeft + halfBarW, barBot,
                      hpR * 0.30f, hpG * 0.30f, hpB * 0.30f, 0.78f);
        if (hp > 0.005f) {
            DrawSolidRect(mapLeft, barTop, mapLeft + halfBarW * hp, barBot, hpR, hpG, hpB, 0.96f);
        }

        // Armour (right half — splits with Breath if underwater)
        float ar = ClampF(ped->m_nArmour / 100.0f, 0.0f, 1.0f);
        float rightStart = mapLeft + halfBarW + midGap;
        float breathVal = ped->GetPlayerData() ? ped->GetPlayerData()->m_fBreath : 1000.0f;
        bool inWater = breathVal < 995.0f;
        if (inWater) {
            float subW = (halfBarW - midGap) * 0.5f;
            // Armour
            DrawSolidRect(rightStart, barTop, rightStart + subW, barBot, 0.10f, 0.26f, 0.40f, 0.78f);
            if (ar > 0.005f) {
                DrawSolidRect(rightStart, barTop, rightStart + subW * ar, barBot, 0.22f, 0.64f, 0.94f, 0.96f);
            }
            // Breath / Oxygen
            float bx0 = rightStart + subW + midGap;
            float breath = ClampF(breathVal / 1000.0f, 0.0f, 1.0f);
            DrawSolidRect(bx0, barTop, bx0 + subW, barBot, 0.12f, 0.32f, 0.38f, 0.78f);
            if (breath > 0.005f) {
                DrawSolidRect(bx0, barTop, bx0 + subW * breath, barBot, 0.34f, 0.85f, 1.00f, 0.96f);
            }
        } else {
            DrawSolidRect(rightStart, barTop, mapRight, barBot, 0.10f, 0.26f, 0.40f, 0.78f);
            if (ar > 0.005f) {
                DrawSolidRect(rightStart, barTop, rightStart + halfBarW * ar, barBot, 0.22f, 0.64f, 0.94f, 0.96f);
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)0);
}

} // namespace Minimap3D
