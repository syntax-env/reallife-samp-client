#include "SampOverlay.h"
#include "Minimap3D.h"
#include "../core/SampClient.h"
#include "reallife/OmpCefHandshake.h"
#include "reallife/OmpCefHandshake.h"
#include "reallife/RealLifeProtocols.h"
#include "reallife/SampVoiceClient.h"
#if defined(_WIN32)
#include <windows.h>
#endif

#include "imgui.h"

#include "Code/Renderer/Sprite2d.h"
#include "RWMBR/SDK/src/baimage.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/baraster.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"

#include <ctype.h>
#include <math.h>
#include <mutex>
#include <stdio.h>
#include <string.h>

#if defined(__ANDROID__)
#include <android/log.h>
#define UI_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASASampUI", __VA_ARGS__)
#define UI_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "GTASASampUI", __VA_ARGS__)
#else
#define UI_LOGI(...) do { printf("[GTASASampUI] " __VA_ARGS__); printf("\n"); } while (0)
#define UI_LOGE(...) do { fprintf(stderr, "[GTASASampUI] " __VA_ARGS__); fprintf(stderr, "\n"); } while (0)
#endif

namespace {

constexpr int kMaxChatLines = 48;
constexpr int kMaxDialogRows = 128;

struct ChatLine {
    uint32_t rgba = 0xFFFFFFFF;
    char text[256] = {};
};

struct RwState {
    bool initialized = false;
    RwRaster *fontRaster = nullptr;
    RwIm2DVertex *vtxBuf = nullptr;
    int vtxBufSize = 0;
};

RwState g_rw;
bool g_imguiCreated = false;
int g_screenW = 1280;
int g_screenH = 720;

ChatLine g_chat[kMaxChatLines];
int g_chatCount = 0;
int g_chatHead = 0;

SampDialogData g_dialog;
int g_selectedListItem = 0;
char g_dialogInput[256] = {};
bool g_dialogFocusInputNext = false;
char g_dialogRows[kMaxDialogRows][256];
int g_dialogRowCount = 0;
char g_dialogHeader[256] = {};

SampOverlayStats g_stats;
SampDialogResponseFn g_onDialogResp = nullptr;
SampChatSubmitFn g_onChatSubmit = nullptr;

// Touch state (from engine thread -> ImGui)
bool g_touchDown = false;
bool g_pendingClickDown = false;
bool g_pendingClickUp = false;
float g_touchX = -1.0f;
float g_touchY = -1.0f;
bool g_wantCaptureMouse = false;
bool g_showChatControls = false;

// Chat input state
bool g_chatInputOpen = false;
bool g_chatInputFocusNext = false;
char g_chatInputBuf[256] = {};

// Thread-safe keyboard & UTF-8 text queues (SDL main thread -> RenderWare thread)
constexpr int kMaxQueuedKeys = 64;
constexpr int kMaxQueuedText = 512;
struct QueuedKey {
    int sampKey;
    bool pressed;
};
std::mutex g_inputMutex;
QueuedKey g_keyQueue[kMaxQueuedKeys];
int g_keyQueueCount = 0;
char g_textQueue[kMaxQueuedText];
int g_textQueueLen = 0;

// 3D Nametags snapshot
constexpr int kMaxNametags = 128;
SampNametagEntry g_nametags[kMaxNametags];
int g_nametagCount = 0;

SampTextDrawClickFn g_onTextDrawClick = nullptr;
constexpr int kMaxTextDraws = 2304;
SampTextDrawEntry g_textDraws[kMaxTextDraws];
bool g_tdSelectActive = false;
uint32_t g_tdHoverColorAbgr = 0xFF00AAFF;

bool g_gameTextActive = false;
int g_gameTextStyle = 3;
float g_gameTextTimer = 0.0f;
char g_gameTextBuf[256] = {};
bool g_loadedTtfFont = false;

// 3D Text Labels snapshot
constexpr int kMaxTextLabels3D = 128;
SampTextLabel3DEntry g_labels3D[kMaxTextLabels3D];
int g_label3DCount = 0;

// Scoreboard snapshot
constexpr int kMaxScoreboard = 256;
SampScoreboardEntry g_scoreboard[kMaxScoreboard];
int g_scoreboardCount = 0;
bool g_scoreboardOpen = false;

// Kill Feed (top-right, last 5 kills)
constexpr int kMaxKillFeed = 5;
struct KillFeedRow {
    char killer[32] = {};
    uint32_t killerRgba = 0xFFFFFFFF;
    char victim[32] = {};
    uint32_t victimRgba = 0xFFFFFFFF;
    uint8_t weaponId = 0;
};
KillFeedRow g_killFeed[kMaxKillFeed];
int g_killFeedCount = 0;

static const char *WeaponShortName(uint8_t id) {
    switch (id) {
        case 0: return "Fist"; case 4: return "Knife"; case 5: return "Bat";
        case 22: return "9mm"; case 23: return "Silenced"; case 24: return "Deagle";
        case 25: return "Shotgun"; case 26: return "Sawnoff"; case 27: return "SPAZ";
        case 28: return "Uzi"; case 29: return "MP5"; case 30: return "AK-47";
        case 31: return "M4"; case 32: return "Tec-9"; case 33: return "Rifle";
        case 34: return "Sniper"; case 35: return "RPG"; case 38: return "Minigun";
        case 49: return "Vehicle"; case 51: return "Explosion"; case 53: return "Drowned";
        case 54: return "Splat"; default: return "Killed";
    }
}

static bool IsHexChar(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static int HexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return 0;
}

static bool ParseSampColorTag(const char *p, ImVec4 &outCol) {
    if (!p || p[0] != '{') return false;
    for (int i = 1; i <= 6; ++i) {
        if (!IsHexChar(p[i])) return false;
    }
    if (p[7] != '}') return false;
    int r = (HexVal(p[1]) << 4) | HexVal(p[2]);
    int g = (HexVal(p[3]) << 4) | HexVal(p[4]);
    int b = (HexVal(p[5]) << 4) | HexVal(p[6]);
    outCol = ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, 1.0f);
    return true;
}

static void StripSampColorTags(const char *src, char *dst, size_t dstSize) {
    if (!dst || dstSize == 0) return;
    size_t out = 0;
    ImVec4 dummy;
    for (size_t i = 0; src && src[i] != '\0' && out + 1 < dstSize; ) {
        if (ParseSampColorTag(src + i, dummy)) {
            i += 8;
            continue;
        }
        dst[out++] = src[i++];
    }
    dst[out] = '\0';
}

// Renders a single line of SA-MP text with inline {RRGGBB} color tags.
static void RenderColoredLine(const char *text, ImVec4 baseColor) {
    if (!text || text[0] == '\0') {
        ImGui::NewLine();
        return;
    }
    ImVec4 curColor = baseColor;
    const char *segStart = text;
    const char *p = text;
    bool firstSegment = true;

    while (*p != '\0') {
        ImVec4 nextColor;
        if (ParseSampColorTag(p, nextColor)) {
            if (p > segStart) {
                if (!firstSegment) ImGui::SameLine(0.0f, 0.0f);
                ImGui::PushStyleColor(ImGuiCol_Text, curColor);
                ImGui::TextUnformatted(segStart, p);
                ImGui::PopStyleColor();
                firstSegment = false;
            }
            curColor = nextColor;
            p += 8;
            segStart = p;
        } else {
            ++p;
        }
    }

    if (p > segStart || firstSegment) {
        if (!firstSegment) ImGui::SameLine(0.0f, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, curColor);
        ImGui::TextUnformatted(segStart, p);
        ImGui::PopStyleColor();
    }
}

static void ParseDialogRows() {
    g_dialogRowCount = 0;
    g_dialogHeader[0] = '\0';
    g_selectedListItem = 0;

    const char *p = g_dialog.info;
    bool isFirstLine = true;
    while (*p != '\0' && g_dialogRowCount < kMaxDialogRows) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        while (len > 0 && (p[len - 1] == '\r' || p[len - 1] == '\n')) --len;

        if (isFirstLine && g_dialog.style == 5) {
            // DIALOG_STYLE_TABLIST_HEADERS: first line is header
            size_t copyLen = len < sizeof(g_dialogHeader) - 1 ? len : sizeof(g_dialogHeader) - 1;
            memcpy(g_dialogHeader, p, copyLen);
            g_dialogHeader[copyLen] = '\0';
            isFirstLine = false;
        } else {
            isFirstLine = false;
            size_t copyLen = len < sizeof(g_dialogRows[0]) - 1 ? len : sizeof(g_dialogRows[0]) - 1;
            memcpy(g_dialogRows[g_dialogRowCount], p, copyLen);
            g_dialogRows[g_dialogRowCount][copyLen] = '\0';
            g_dialogRowCount++;
        }

        if (!nl) break;
        p = nl + 1;
    }
}

static bool InitRwObjects() {
    if (g_rw.initialized) return true;

    ImGuiIO &io = ImGui::GetIO();
    unsigned char *pixels = nullptr;
    int width = 0, height = 0, bpp = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height, &bpp);
    if (!pixels || width <= 0 || height <= 0) {
        UI_LOGE("ImGui font atlas generation failed");
        return false;
    }

    RwImage *fontImg = RwImageCreate(width, height, bpp * 8);
    if (!fontImg) return false;
    RwImageAllocatePixels(fontImg);

    RwUInt8 *dst = fontImg->cpPixels;
    for (int y = 0; y < fontImg->height; ++y) {
        memcpy(dst, pixels + fontImg->stride * y, fontImg->stride);
        dst += fontImg->stride;
    }

    RwInt32 w = 0, h = 0, d = 0, flags = 0;
    RwImageFindRasterFormat(fontImg, rwRASTERTYPETEXTURE, &w, &h, &d, &flags);
    g_rw.fontRaster = RwRasterCreate(w, h, d, flags);
    if (!g_rw.fontRaster) {
        RwImageDestroy(fontImg);
        UI_LOGE("RwRasterCreate failed for ImGui font atlas");
        return false;
    }

    g_rw.fontRaster = RwRasterSetFromImage(g_rw.fontRaster, fontImg);
    RwImageDestroy(fontImg);

    io.Fonts->TexID = (ImTextureID)g_rw.fontRaster;
    g_rw.initialized = true;
    UI_LOGI("ImGui RenderWare RwIm2D renderer initialized (font atlas %dx%d)", width, height);
    return true;
}

static void RenderDrawDataRW(ImDrawData *drawData) {
    if (!drawData || drawData->CmdListsCount == 0 || !g_rw.initialized) return;

    if (!g_rw.vtxBuf || g_rw.vtxBufSize < drawData->TotalVtxCount) {
        delete[] g_rw.vtxBuf;
        g_rw.vtxBufSize = drawData->TotalVtxCount + 4096;
        g_rw.vtxBuf = new RwIm2DVertex[g_rw.vtxBufSize];
        if (!g_rw.vtxBuf) {
            g_rw.vtxBufSize = 0;
            return;
        }
    }

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)0);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)0);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)1);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)0);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEBORDERCOLOR, (void *)0);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)2);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    const RwReal nearScreenZ = CSprite2d::NearScreenZ;
    const RwReal recipNearClip = CSprite2d::RecipNearClip;

    RwIm2DVertex *vtxDst = g_rw.vtxBuf;
    int vtxOffset = 0;

    for (int n = 0; n < drawData->CmdListsCount; ++n) {
        const ImDrawList *cmdList = drawData->CmdLists[n];
        const ImDrawVert *vtxSrc = cmdList->VtxBuffer.Data;

        for (int i = 0; i < cmdList->VtxBuffer.Size; ++i) {
            RwIm2DVertexSetScreenX(vtxDst, vtxSrc->pos.x);
            RwIm2DVertexSetScreenY(vtxDst, vtxSrc->pos.y);
            RwIm2DVertexSetScreenZ(vtxDst, nearScreenZ);
            RwIm2DVertexSetRecipCameraZ(vtxDst, recipNearClip);
            RwIm2DVertexSetIntRGBA(vtxDst,
                                   (vtxSrc->col >> 0) & 0xFF,
                                   (vtxSrc->col >> 8) & 0xFF,
                                   (vtxSrc->col >> 16) & 0xFF,
                                   (vtxSrc->col >> 24) & 0xFF);
            RwIm2DVertexSetU(vtxDst, vtxSrc->uv.x, recipNearClip);
            RwIm2DVertexSetV(vtxDst, vtxSrc->uv.y, recipNearClip);
            ++vtxDst;
            ++vtxSrc;
        }

        const ImDrawIdx *idxBuf = cmdList->IdxBuffer.Data;
        for (int cmdIdx = 0; cmdIdx < cmdList->CmdBuffer.Size; ++cmdIdx) {
            const ImDrawCmd *pcmd = &cmdList->CmdBuffer[cmdIdx];
            if (pcmd->UserCallback) {
                pcmd->UserCallback(cmdList, pcmd);
            } else {
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)pcmd->TextureId);
                RwIm2DRenderIndexedPrimitive(
                    rwPRIMTYPETRILIST,
                    &g_rw.vtxBuf[vtxOffset],
                    (RwInt32)cmdList->VtxBuffer.Size,
                    (RwImVertexIndex *)idxBuf,
                    (RwInt32)pcmd->ElemCount);
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)0);
            }
            idxBuf += pcmd->ElemCount;
        }
        vtxOffset += cmdList->VtxBuffer.Size;
    }
}

static void SendDialogResp(uint8_t response) {
    if (!g_dialog.active) return;
    int16_t id = g_dialog.dialogId;
    int16_t item = (g_dialog.style == 2 || g_dialog.style == 4 || g_dialog.style == 5)
                       ? (int16_t)g_selectedListItem
                       : 0;
    char inputCopy[256] = {};
    strncpy(inputCopy, g_dialogInput, sizeof(inputCopy) - 1);
    g_dialog.active = false;
    if (g_onDialogResp) {
        g_onDialogResp(id, response, item, inputCopy);
    }
}

static int g_chatVisMode = 0; // 0 = full, 1 = no background, 2 = hidden (SA-MP F7)
static bool g_killFeedVisible = true; // SA-MP F9 toggle
static bool g_hideHudHeld = false; // SA-MP F10 hold to hide HUD

#if defined(__ANDROID__) || defined(__APPLE__)
// Architectural Tactical Quick-Keys Deck (Android & iOS only, pure RenderWare RwIm2D).
// Anchored pixel-flush beneath the top-left Minimap3D + HP/Armour frame (exact mapW width)
// so it never intrudes into the center viewport or collides with chat/CEF UI.
// - Collapsible compact header strip ("KEYS" + 2x2 grid glyph + animated chevron)
// - 3x3 mechanical keycap grid: [Y N F] / [H ALT C] / [SPC TAB ESC]
// - Physical keyswitch bevel that compresses on press + expanding rounded-rect pulse
// - Single desaturated warm amber accent (#E89A3C) + muted crimson-slate ESC key
enum QuickKeyGroup : uint8_t {
    QKG_INTERACT = 0,
    QKG_MOVEMENT = 1,
    QKG_SYSTEM = 2,
};

struct QuickKeyBtn {
    const char *label;
    int vkCode;          // passed to samp::OnRawKey
    QuickKeyGroup group;
    bool isScoreboard;   // TAB scoreboard toggle
    bool isEscape;       // ESC overlay/dialog cancel
    bool pressed;
    int activePointer;
    float x0, y0, x1, y1;
    float pressAnim;     // 0..1 smooth push-down state
    float rippleAnim;    // 0..1 expanding tap pulse (0 = inactive)
};

static bool g_quickKeysExpanded = true;
static float g_quickKeysAnim = 1.0f; // 0 = collapsed, 1 = expanded
static bool g_quickHeaderPressed = false;
static int g_quickHeaderPointer = -1;
static float g_quickHeaderPressAnim = 0.0f;
static float g_deckLeft = 0.0f, g_deckTop = 0.0f, g_deckRight = 0.0f, g_deckBottom = 0.0f;
static float g_headerBottom = 0.0f;
static float g_deckGridH = 0.0f;

static QuickKeyBtn g_quickKeys[] = {
    // Row 0 — Core interaction
    { "Y",   'Y',  QKG_INTERACT, false, false, false, -1, 0, 0, 0, 0, 0, 0 },
    { "N",   'N',  QKG_INTERACT, false, false, false, -1, 0, 0, 0, 0, 0, 0 },
    { "F",   'F',  QKG_INTERACT, false, false, false, -1, 0, 0, 0, 0, 0, 0 },
    // Row 1 — Vehicle & movement modifiers
    { "H",   'H',  QKG_INTERACT, false, false, false, -1, 0, 0, 0, 0, 0, 0 },
    { "ALT", 0x12, QKG_MOVEMENT, false, false, false, -1, 0, 0, 0, 0, 0, 0 },
    { "C",   'C',  QKG_MOVEMENT, false, false, false, -1, 0, 0, 0, 0, 0, 0 },
    // Row 2 — Action & system
    { "SPC", 0x20, QKG_MOVEMENT, false, false, false, -1, 0, 0, 0, 0, 0, 0 },
    { "TAB", 0x09, QKG_SYSTEM,   true,  false, false, -1, 0, 0, 0, 0, 0, 0 },
    { "ESC", 0x1B, QKG_SYSTEM,   false, true,  false, -1, 0, 0, 0, 0, 0, 0 },
};
static constexpr int kQuickKeyCols = 3;
static constexpr int kQuickKeyRows = 3;
static constexpr int kQuickKeyCount = (int)(sizeof(g_quickKeys) / sizeof(g_quickKeys[0]));

static inline float ClampQk(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static void LayoutQuickKeys(float sw, float sh) {
    // Anchored beneath Minimap3D's top-left outer frame with generous thumb-friendly sizing
    float mapW = ClampQk(sw * 0.155f, 190.0f, 340.0f);
    float mapH = ClampQk(mapW * 0.62f, 118.0f, 210.0f);
    float barH = ClampQk(sh * 0.011f, 8.0f, 13.0f);
    float barGap = 4.0f;
    float framePad = 4.0f;
    float marginX = ClampQk(sw * 0.026f, 22.0f, 56.0f);
    float marginY = ClampQk(sh * 0.028f, 18.0f, 36.0f);

    // Ensure at least ~244-356px deck width so each of the 3 columns is >= 72px wide
    float minComfortW = ClampQk(sw * 0.21f, 244.0f, 356.0f);
    float deckW = (mapW + framePad * 2.0f) > minComfortW ? (mapW + framePad * 2.0f) : minComfortW;

    g_deckLeft = marginX - framePad;
    g_deckRight = g_deckLeft + deckW;

    g_deckTop = marginY + mapH + barGap + barH + framePad + 9.0f;
    float headerH = ClampQk(sh * 0.038f, 34.0f, 44.0f);
    g_headerBottom = g_deckTop + headerH;

    float padX = 8.0f;
    float padY = 8.0f;
    float gapX = 7.0f;
    float gapY = 7.0f;

    float keyW = (deckW - padX * 2.0f - gapX * (float)(kQuickKeyCols - 1)) / (float)kQuickKeyCols;
    float keyH = ClampQk(sh * 0.054f, 48.0f, 60.0f);

    // Keep deck clear of bottom-left virtual analog stick while preserving >= 44px touch targets
    float maxDeckBottom = sh * 0.58f;
    float rawGridH = padY * 2.0f + keyH * (float)kQuickKeyRows + gapY * (float)(kQuickKeyRows - 1);
    if (g_headerBottom + rawGridH > maxDeckBottom) {
        float avail = maxDeckBottom - g_headerBottom - padY * 2.0f - gapY * (float)(kQuickKeyRows - 1);
        keyH = ClampQk(avail / (float)kQuickKeyRows, 44.0f, keyH);
        rawGridH = padY * 2.0f + keyH * (float)kQuickKeyRows + gapY * (float)(kQuickKeyRows - 1);
    }

    g_deckGridH = rawGridH;
    g_deckBottom = g_headerBottom + g_deckGridH * g_quickKeysAnim;

    for (int i = 0; i < kQuickKeyCount; ++i) {
        int row = i / kQuickKeyCols;
        int col = i % kQuickKeyCols;
        float x0 = g_deckLeft + padX + (float)col * (keyW + gapX);
        float y0 = g_headerBottom + padY + (float)row * (keyH + gapY);
        g_quickKeys[i].x0 = x0;
        g_quickKeys[i].y0 = y0;
        g_quickKeys[i].x1 = x0 + keyW;
        g_quickKeys[i].y1 = y0 + keyH;
    }
}

static void DrawQuickKeysBar(float sw, float sh) {
    if (g_dialog.active || g_chatInputOpen) return;

    // Smooth ~170ms exponential spring easing for accordion & tactile keyswitch physics
    float dt = ImGui::GetIO().DeltaTime;
    if (dt <= 0.0f || dt > 0.1f) dt = 1.0f / 60.0f;
    float targetExp = g_quickKeysExpanded ? 1.0f : 0.0f;
    float expLerp = 1.0f - expf(-18.0f * dt);
    g_quickKeysAnim += (targetExp - g_quickKeysAnim) * expLerp;
    if (fabsf(targetExp - g_quickKeysAnim) < 0.002f) g_quickKeysAnim = targetExp;

    float hTarget = g_quickHeaderPressed ? 1.0f : 0.0f;
    g_quickHeaderPressAnim += (hTarget - g_quickHeaderPressAnim) * (1.0f - expf(-28.0f * dt));

    for (int i = 0; i < kQuickKeyCount; ++i) {
        QuickKeyBtn &b = g_quickKeys[i];
        float targetPress = b.pressed ? 1.0f : 0.0f;
        float pLerp = 1.0f - expf((b.pressed ? -34.0f : -20.0f) * dt);
        b.pressAnim += (targetPress - b.pressAnim) * pLerp;
        if (b.rippleAnim > 0.0f) {
            b.rippleAnim += dt * 4.5f;
            if (b.rippleAnim >= 1.0f) b.rippleAnim = 0.0f;
        }
    }

    LayoutQuickKeys(sw, sh);

    ImDrawList *dl = ImGui::GetForegroundDrawList();
    if (!dl) return;
    ImFont *font = ImGui::GetFont();
    float baseFontSz = ImGui::GetFontSize();

    float headerH = g_headerBottom - g_deckTop;
    float deckRad = ClampQk(headerH * 0.48f, 15.0f, 20.0f);
    float keyHBase = g_quickKeys[0].y1 - g_quickKeys[0].y0;
    float keyRad = ClampQk(keyHBase * 0.36f, 13.0f, 20.0f);

    // 1. Rounded Obsidian-Slate Glass Deck Frame
    ImVec2 dMin(g_deckLeft, g_deckTop);
    ImVec2 dMax(g_deckRight, g_deckBottom);

    // Soft grounded shadow (tinted dark slate, never pure black)
    dl->AddRectFilled(ImVec2(dMin.x, dMin.y + 3.0f), ImVec2(dMax.x, dMax.y + 4.5f),
                      IM_COL32(5, 8, 14, 128), deckRad);
    // Translucent obsidian-slate surface
    dl->AddRectFilled(dMin, dMax, IM_COL32(14, 18, 27, 188), deckRad);
    // 1px top inner specular refraction highlight
    dl->AddLine(ImVec2(dMin.x + deckRad, dMin.y + 1.0f),
                ImVec2(dMax.x - deckRad, dMin.y + 1.0f),
                IM_COL32(255, 255, 255, 46), 1.0f);
    // Hairline outer frame border
    dl->AddRect(dMin, dMax, IM_COL32(255, 255, 255, 34), deckRad, ImDrawCornerFlags_All, 1.1f);

    // 2. Rounded Header Strip (Easy-to-tap Toggle Handle)
    {
        float hMidY = (g_deckTop + g_headerBottom) * 0.5f;
        if (g_quickHeaderPressAnim > 0.01f) {
            uint8_t hTintA = (uint8_t)(g_quickHeaderPressAnim * 40.0f);
            dl->AddRectFilled(dMin, ImVec2(dMax.x, g_headerBottom),
                              IM_COL32(232, 154, 60, hTintA), deckRad,
                              g_quickKeysAnim > 0.1f ? ImDrawCornerFlags_Top : ImDrawCornerFlags_All);
        }

        // Crisp 2x2 rounded dot-grid glyph on the left
        float gx = g_deckLeft + 15.0f;
        float gy = hMidY - 3.2f;
        float dotR = 1.9f;
        float dg = 6.4f;
        ImU32 glyphCol = g_quickKeysExpanded ? IM_COL32(232, 154, 60, 230) : IM_COL32(172, 184, 202, 205);
        dl->AddCircleFilled(ImVec2(gx, gy), dotR, glyphCol, 10);
        dl->AddCircleFilled(ImVec2(gx + dg, gy), dotR, glyphCol, 10);
        dl->AddCircleFilled(ImVec2(gx, gy + dg), dotR, glyphCol, 10);
        dl->AddCircleFilled(ImVec2(gx + dg, gy + dg), dotR, glyphCol, 10);

        // Micro-label "KEYS"
        if (font) {
            float labelSz = ClampQk(headerH * 0.36f, 12.0f, 14.5f);
            if (labelSz > baseFontSz) labelSz = baseFontSz;
            const char *title = "KEYS";
            ImVec2 tsz = font->CalcTextSizeA(labelSz, FLT_MAX, 0.0f, title);
            ImU32 titleCol = g_quickKeysExpanded ? IM_COL32(240, 244, 250, 230) : IM_COL32(186, 196, 212, 215);
            dl->AddText(font, labelSz, ImVec2(gx + 15.0f, hMidY - tsz.y * 0.5f), titleCol, title);
        }

        // Right-side circular chevron pill badge
        float pillR = ClampQk(headerH * 0.32f, 10.0f, 13.0f);
        float cx = g_deckRight - 14.0f - pillR * 0.4f;
        dl->AddCircleFilled(ImVec2(cx, hMidY), pillR, IM_COL32(255, 255, 255, 18), 20);
        dl->AddCircle(ImVec2(cx, hMidY), pillR, IM_COL32(255, 255, 255, 32), 20, 1.0f);

        float chevW = pillR * 0.42f;
        float chevH = pillR * 0.28f * (2.0f * g_quickKeysAnim - 1.0f); // + = up (^), - = down (v)
        ImU32 chevCol = IM_COL32(226, 234, 246, 230);
        dl->AddLine(ImVec2(cx - chevW, hMidY + chevH * 0.5f), ImVec2(cx, hMidY - chevH * 0.5f), chevCol, 1.8f);
        dl->AddLine(ImVec2(cx, hMidY - chevH * 0.5f), ImVec2(cx + chevW, hMidY + chevH * 0.5f), chevCol, 1.8f);

        // Active TAB indicator dot in header when collapsed and scoreboard is open
        if (g_scoreboardOpen && g_quickKeysAnim < 0.5f) {
            dl->AddCircleFilled(ImVec2(cx - pillR - 9.0f, hMidY), 3.2f, IM_COL32(232, 154, 60, 245), 12);
        }

        // Subtle hairline divider below header when expanded
        if (g_quickKeysAnim > 0.12f) {
            uint8_t divA = (uint8_t)(ClampQk((g_quickKeysAnim - 0.12f) / 0.88f, 0.0f, 1.0f) * 28.0f);
            dl->AddLine(ImVec2(g_deckLeft + 10.0f, g_headerBottom),
                        ImVec2(g_deckRight - 10.0f, g_headerBottom),
                        IM_COL32(255, 255, 255, divA), 1.0f);
        }
    }

    // 3. 3x3 Deeply-Rounded Tactile Keycaps (staggered row reveal)
    if (g_quickKeysAnim <= 0.05f) return;

    for (int i = 0; i < kQuickKeyCount; ++i) {
        const QuickKeyBtn &b = g_quickKeys[i];
        int row = i / kQuickKeyCols;

        float rowDelay = (float)row * 0.18f;
        float reveal = ClampQk((g_quickKeysAnim - rowDelay) / (1.0f - rowDelay * 0.7f), 0.0f, 1.0f);
        if (reveal <= 0.02f) continue;

        float slideY = (1.0f - reveal) * -6.0f;
        float pressY = b.pressAnim * 1.8f;
        float pressInset = b.pressAnim * 1.2f;
        float lipH = (1.0f - b.pressAnim) * 2.4f;

        ImVec2 kMin(b.x0 + pressInset, b.y0 + slideY + pressY + pressInset * 0.5f);
        ImVec2 kMax(b.x1 - pressInset, b.y1 + slideY + pressY - lipH - pressInset * 0.5f);

        // Guard against any overflow past the animating deck bottom (RwIm2D has no scissor)
        if (kMax.y > g_deckBottom - 2.0f) continue;

        bool isActive = b.pressed || (b.isScoreboard && g_scoreboardOpen);
        float alphaF = reveal;

        // Expanding rounded-squircle tap pulse
        if (b.rippleAnim > 0.0f && b.rippleAnim < 1.0f) {
            float expand = 4.5f * b.rippleAnim;
            uint8_t ripA = (uint8_t)((1.0f - b.rippleAnim) * 120.0f * alphaF);
            ImU32 ripCol = b.isEscape ? IM_COL32(217, 91, 91, ripA) : IM_COL32(232, 154, 60, ripA);
            dl->AddRect(ImVec2(kMin.x - expand, kMin.y - expand),
                        ImVec2(kMax.x + expand, kMax.y + expand),
                        ripCol, keyRad + expand * 0.45f, ImDrawCornerFlags_All, 1.4f);
        }

        // Keyswitch physical base/lip (compresses away when pressed)
        if (lipH > 0.25f) {
            dl->AddRectFilled(ImVec2(b.x0, b.y0 + slideY + 2.5f),
                              ImVec2(b.x1, b.y1 + slideY),
                              IM_COL32(5, 8, 14, (uint8_t)(165.0f * alphaF)), keyRad);
        }

        // Keycap face fill
        ImU32 fillCol;
        if (b.isEscape) {
            fillCol = isActive ? IM_COL32(196, 66, 66, (uint8_t)(165.0f * alphaF))
                               : IM_COL32(46, 25, 31, (uint8_t)(218.0f * alphaF));
        } else if (isActive) {
            fillCol = IM_COL32(232, 154, 60, (uint8_t)(70.0f * alphaF));
        } else if (b.group == QKG_INTERACT) {
            fillCol = IM_COL32(30, 38, 54, (uint8_t)(224.0f * alphaF));
        } else {
            fillCol = IM_COL32(23, 30, 42, (uint8_t)(216.0f * alphaF));
        }
        dl->AddRectFilled(kMin, kMax, fillCol, keyRad);

        // Top 1px inner edge highlight on keycap face
        ImU32 topSpec = isActive
            ? (b.isEscape ? IM_COL32(255, 195, 195, (uint8_t)(86.0f * alphaF))
                          : IM_COL32(255, 224, 178, (uint8_t)(88.0f * alphaF)))
            : IM_COL32(255, 255, 255, (uint8_t)(34.0f * alphaF));
        if (kMax.x - kMin.x > keyRad * 2.0f) {
            dl->AddLine(ImVec2(kMin.x + keyRad, kMin.y + 1.0f),
                        ImVec2(kMax.x - keyRad, kMin.y + 1.0f),
                        topSpec, 1.0f);
        }

        // Hairline keycap border
        ImU32 borderCol;
        float borderThick = isActive ? 1.6f : 1.1f;
        if (b.isEscape) {
            borderCol = isActive ? IM_COL32(238, 112, 112, (uint8_t)(248.0f * alphaF))
                                 : IM_COL32(217, 91, 91, (uint8_t)(122.0f * alphaF));
        } else if (isActive) {
            borderCol = IM_COL32(232, 154, 60, (uint8_t)(245.0f * alphaF));
        } else {
            borderCol = IM_COL32(255, 255, 255, (uint8_t)(34.0f * alphaF));
        }
        dl->AddRect(kMin, kMax, borderCol, keyRad, ImDrawCornerFlags_All, borderThick);

        // Crisp, bold, easy-to-read centered keycap legend
        if (font) {
            float kh = kMax.y - kMin.y;
            size_t len = strlen(b.label);
            float fontSz = ClampQk(kh * (len >= 3 ? 0.34f : 0.42f), 13.5f, 20.0f);
            if (fontSz > baseFontSz * 1.45f) fontSz = baseFontSz * 1.45f;
            ImVec2 sz = font->CalcTextSizeA(fontSz, FLT_MAX, 0.0f, b.label);
            ImVec2 pos((kMin.x + kMax.x - sz.x) * 0.5f, (kMin.y + kMax.y - sz.y) * 0.5f);

            ImU32 textCol;
            if (isActive) {
                textCol = b.isEscape ? IM_COL32(255, 238, 238, (uint8_t)(255.0f * alphaF))
                                     : IM_COL32(255, 228, 186, (uint8_t)(255.0f * alphaF));
            } else if (b.isEscape) {
                textCol = IM_COL32(246, 182, 182, (uint8_t)(240.0f * alphaF));
            } else if (b.group == QKG_INTERACT) {
                textCol = IM_COL32(246, 249, 254, (uint8_t)(248.0f * alphaF));
            } else {
                textCol = IM_COL32(214, 224, 238, (uint8_t)(238.0f * alphaF));
            }

            dl->AddText(font, fontSz, ImVec2(pos.x, pos.y + 1.1f),
                        IM_COL32(5, 8, 14, (uint8_t)(180.0f * alphaF)), b.label);
            dl->AddText(font, fontSz, pos, textCol, b.label);
        }

        // Subtle active status pill on TAB when scoreboard is open
        if (b.isScoreboard && g_scoreboardOpen) {
            float barW = (kMax.x - kMin.x) * 0.30f;
            float bx = (kMin.x + kMax.x) * 0.5f;
            float by = kMax.y - 4.5f;
            dl->AddRectFilled(ImVec2(bx - barW * 0.5f, by - 1.2f),
                              ImVec2(bx + barW * 0.5f, by + 1.2f),
                              IM_COL32(232, 154, 60, (uint8_t)(245.0f * alphaF)), 1.2f);
        }
    }
}

static bool HandleQuickKeysTouch(int actionType, int pointerId, int x, int y) {
    if (g_dialog.active || g_chatInputOpen || g_hideHudHeld) return false;
    if (g_screenW <= 0 || g_screenH <= 0) return false;
    LayoutQuickKeys((float)g_screenW, (float)g_screenH);

    float fx = (float)x;
    float fy = (float)y;

    // Release / cancel any control owned by this pointer
    if (actionType == 1 || actionType == 4) {
        if (g_quickHeaderPointer == pointerId) {
            g_quickHeaderPointer = -1;
            g_quickHeaderPressed = false;
            return true;
        }
        for (int i = 0; i < kQuickKeyCount; ++i) {
            QuickKeyBtn &b = g_quickKeys[i];
            if (b.activePointer == pointerId) {
                b.activePointer = -1;
                b.pressed = false;
                if (b.isEscape) {
                    SampOverlay::OnKeyEvent(SAMP_KEY_ESCAPE, false);
                } else if (b.vkCode != 0) {
                    samp::OnRawKey(b.vkCode, false);
                }
                return true;
            }
        }
        return false;
    }

    // Move: keep consuming touches owned by an active header or keycap
    if (actionType == 3) {
        if (g_quickHeaderPointer == pointerId) return true;
        for (int i = 0; i < kQuickKeyCount; ++i) {
            if (g_quickKeys[i].activePointer == pointerId) {
                return true;
            }
        }
        return false;
    }

    // Down: hit-test header bar first, then nearest keycap with generous +4px touch slop
    if (actionType == 2) {
        if (fx >= g_deckLeft - 4.0f && fx <= g_deckRight + 4.0f &&
            fy >= g_deckTop - 4.0f && fy <= g_headerBottom + 3.0f) {
            g_quickHeaderPointer = pointerId;
            g_quickHeaderPressed = true;
            g_quickKeysExpanded = !g_quickKeysExpanded;
            return true;
        }

        if (g_quickKeysExpanded && g_quickKeysAnim > 0.35f) {
            int bestIdx = -1;
            float bestDistSq = 1e30f;
            for (int i = 0; i < kQuickKeyCount; ++i) {
                QuickKeyBtn &b = g_quickKeys[i];
                if (fx >= b.x0 - 4.0f && fx <= b.x1 + 4.0f &&
                    fy >= b.y0 - 4.0f && fy <= b.y1 + 4.0f) {
                    float cx = (b.x0 + b.x1) * 0.5f;
                    float cy = (b.y0 + b.y1) * 0.5f;
                    float dx = fx - cx;
                    float dy = fy - cy;
                    float d2 = dx * dx + dy * dy;
                    if (d2 < bestDistSq) {
                        bestDistSq = d2;
                        bestIdx = i;
                    }
                }
            }
            if (bestIdx >= 0) {
                QuickKeyBtn &b = g_quickKeys[bestIdx];
                b.activePointer = pointerId;
                b.pressed = true;
                b.rippleAnim = 0.01f;
                if (b.isScoreboard) {
                    g_scoreboardOpen = !g_scoreboardOpen;
                    samp::OnRawKey(b.vkCode, true);
                } else if (b.isEscape) {
                    SampOverlay::OnKeyEvent(SAMP_KEY_ESCAPE, true);
                } else if (b.vkCode != 0) {
                    samp::OnRawKey(b.vkCode, true);
                }
                return true;
            }
            // Swallow taps on the deck padding between keys so they don't trigger camera/fire
            if (fx >= g_deckLeft && fx <= g_deckRight &&
                fy >= g_deckTop && fy <= g_deckBottom) {
                return true;
            }
        }
    }
    return false;
}
#endif

static void DrawChatWindow(float sw, float sh) {
    // When Aurora CEF UI is active, hide fallback ImGui chat unless chat input is open
    if (OmpCefHandshake::IsResourcesReady() && !g_chatInputOpen) {
        return;
    }
    if ((g_chatVisMode == 2 || g_hideHudHeld) && !g_chatInputOpen) {
        return;
    }
    float chatW = sw * 0.44f;
    if (chatW < 360.0f) chatW = 360.0f;
    if (chatW > 640.0f) chatW = 640.0f;
    float chatH = sh * 0.34f;
    if (chatH < 180.0f) chatH = 180.0f;

    ImGui::SetNextWindowPos(ImVec2(14.0f, 12.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(chatW, chatH), ImGuiCond_Always);
    float bgAlpha = (g_chatVisMode == 1 && !g_chatInputOpen) ? 0.0f : 0.48f;
    float borderAlpha = (g_chatVisMode == 1 && !g_chatInputOpen) ? 0.0f : 0.12f;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.03f, 0.04f, 0.06f, bgAlpha));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, borderAlpha));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("##SampChat", nullptr, flags)) {
#if !defined(_WIN32)
        // Quick action bar (mobile / touch only; PC uses keyboard bindings T/F6/TAB/F8)
        if (ImGui::SmallButton(g_showChatControls ? "Hide Cmds" : "Cmds")) {
            g_showChatControls = !g_showChatControls;
        }
        if (g_showChatControls) {
            ImGui::SameLine();
            if (ImGui::SmallButton("/help") && g_onChatSubmit) g_onChatSubmit("/help");
            ImGui::SameLine();
            if (ImGui::SmallButton("/spawn") && g_onChatSubmit) g_onChatSubmit("/spawn");
            ImGui::SameLine();
            if (ImGui::SmallButton("/kill") && g_onChatSubmit) g_onChatSubmit("/kill");
            ImGui::SameLine();
            if (ImGui::SmallButton("Hi!") && g_onChatSubmit) g_onChatSubmit("Hello from hookless SA-MP!");
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(g_chatInputOpen ? "Close" : "Chat [T]")) {
            g_chatInputOpen = !g_chatInputOpen;
            if (g_chatInputOpen) {
                g_chatInputFocusNext = true;
            }
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("TAB")) {
            g_scoreboardOpen = !g_scoreboardOpen;
        }
        if (SampVoiceClient::IsConnected()) {
            ImGui::SameLine();
            const bool talking = SampVoiceClient::IsTalking();
            const bool muted = SampVoiceClient::IsServerMuted();
            ImGui::PushStyleColor(ImGuiCol_Button,
                muted   ? ImVec4(0.45f, 0.20f, 0.20f, 0.90f) :
                talking ? ImVec4(0.15f, 0.70f, 0.25f, 0.95f) :
                          ImVec4(0.25f, 0.30f, 0.38f, 0.85f));
            if (ImGui::SmallButton(muted ? "Mic (Muted)" : (talking ? "Mic: ON" : "Mic"))) {
                if (!muted) {
                    SampVoiceClient::SetTalking(!talking);
                }
            }
            ImGui::PopStyleColor();
        }
        if (OmpCefHandshake::IsResourcesReady()) {
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.55f, 0.78f, 0.90f));
            if (ImGui::SmallButton("CEF UI")) {
            }
            ImGui::PopStyleColor();
        }
#endif

        float chatChildH = g_chatInputOpen ? -34.0f : 0.0f;
        ImGui::BeginChild("##ChatScroll", ImVec2(0, chatChildH), false, ImGuiWindowFlags_None);
        int startIdx = (g_chatHead - g_chatCount + kMaxChatLines) % kMaxChatLines;
        for (int i = 0; i < g_chatCount; ++i) {
            const ChatLine &line = g_chat[(startIdx + i) % kMaxChatLines];
            float r = ((line.rgba >> 24) & 0xFF) / 255.0f;
            float g = ((line.rgba >> 16) & 0xFF) / 255.0f;
            float b = ((line.rgba >> 8) & 0xFF) / 255.0f;
            float a = (line.rgba & 0xFF) / 255.0f;
            if (a < 0.2f) a = 1.0f;
            RenderColoredLine(line.text, ImVec4(r, g, b, a));
        }
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20.0f) {
            ImGui::SetScrollHereY(1.0f);
        }
        ImGui::EndChild();

        if (g_chatInputOpen) {
            static bool s_moveCursorEnd = false;
            if (g_chatInputFocusNext) {
                ImGui::SetKeyboardFocusHere();
                g_chatInputFocusNext = false;
                s_moveCursorEnd = (g_chatInputBuf[0] != '\0');
            }
            auto cursorEndCb = [](ImGuiInputTextCallbackData *data) -> int {
                bool *flag = (bool *)data->UserData;
                if (flag && *flag) {
                    data->CursorPos = data->BufTextLen;
                    data->SelectionStart = data->BufTextLen;
                    data->SelectionEnd = data->BufTextLen;
                    *flag = false;
                }
                return 0;
            };
            ImGui::SetNextItemWidth(-64.0f);
            bool submitted = ImGui::InputText("##ChatInput", g_chatInputBuf, sizeof(g_chatInputBuf),
                                              ImGuiInputTextFlags_EnterReturnsTrue |
                                                  ImGuiInputTextFlags_CallbackAlways,
                                              cursorEndCb, &s_moveCursorEnd);
            ImGui::SameLine();
            if (ImGui::Button("Send", ImVec2(56.0f, 0.0f))) {
                submitted = true;
            }
            if (submitted) {
                if (g_chatInputBuf[0] != '\0' && g_onChatSubmit) {
                    g_onChatSubmit(g_chatInputBuf);
                }
                g_chatInputBuf[0] = '\0';
                g_chatInputOpen = false;
                ImGui::GetIO().KeysDown[SAMP_KEY_ENTER] = false;
            }
        }
    }
    ImGui::End();

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

static void DrawNametags() {
    if (g_nametagCount <= 0) return;
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    if (!dl) return;

    for (int i = 0; i < g_nametagCount; ++i) {
        const SampNametagEntry &e = g_nametags[i];
        char label[64];
        snprintf(label, sizeof(label), "%s (%u)", e.name[0] ? e.name : "Player", e.playerId);

        ImVec2 textSz = ImGui::CalcTextSize(label);
        float tx = e.screenX - textSz.x * 0.5f;
        float ty = e.screenY - textSz.y - 14.0f;

        uint8_t r = (e.rgbaColor >> 24) & 0xFF;
        uint8_t g = (e.rgbaColor >> 16) & 0xFF;
        uint8_t b = (e.rgbaColor >> 8) & 0xFF;
        ImU32 textCol = IM_COL32(r, g, b, 255);
        ImU32 shadowCol = IM_COL32(0, 0, 0, 210);

        dl->AddText(ImVec2(tx + 1.0f, ty + 1.0f), shadowCol, label);
        dl->AddText(ImVec2(tx, ty), textCol, label);

        // Health bar
        float barW = 54.0f;
        float barH = 5.0f;
        float bx = e.screenX - barW * 0.5f;
        float by = ty + textSz.y + 3.0f;
        float hpFrac = e.health / 100.0f;
        if (hpFrac < 0.0f) hpFrac = 0.0f;
        if (hpFrac > 1.0f) hpFrac = 1.0f;

        dl->AddRectFilled(ImVec2(bx - 1.0f, by - 1.0f), ImVec2(bx + barW + 1.0f, by + barH + 1.0f),
                          IM_COL32(0, 0, 0, 190), 2.0f);
        dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + barW, by + barH), IM_COL32(70, 20, 20, 210), 1.0f);
        dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + barW * hpFrac, by + barH),
                          IM_COL32(220, 50, 50, 240), 1.0f);

        // Armour bar (if > 0)
        if (e.armour > 0.5f) {
            float armFrac = e.armour / 100.0f;
            if (armFrac > 1.0f) armFrac = 1.0f;
            float ay = by - barH - 2.0f;
            dl->AddRectFilled(ImVec2(bx - 1.0f, ay - 1.0f), ImVec2(bx + barW + 1.0f, ay + barH + 1.0f),
                              IM_COL32(0, 0, 0, 190), 2.0f);
            dl->AddRectFilled(ImVec2(bx, ay), ImVec2(bx + barW * armFrac, ay + barH),
                              IM_COL32(215, 225, 240, 240), 1.0f);
        }
    }
}

static void DrawTextLabels3D() {
    if (g_label3DCount <= 0) return;
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    if (!dl) return;

    for (int i = 0; i < g_label3DCount; ++i) {
        const SampTextLabel3DEntry &e = g_labels3D[i];
        char clean[160];
        StripSampColorTags(e.text, clean, sizeof(clean));
        if (!clean[0]) continue;

        uint8_t r = (e.rgbaColor >> 24) & 0xFF;
        uint8_t g = (e.rgbaColor >> 16) & 0xFF;
        uint8_t b = (e.rgbaColor >> 8) & 0xFF;
        ImU32 col = IM_COL32(r, g, b, 245);
        ImU32 shd = IM_COL32(0, 0, 0, 210);

        ImVec2 sz = ImGui::CalcTextSize(clean);
        float tx = e.screenX - sz.x * 0.5f;
        float ty = e.screenY - sz.y * 0.5f;
        dl->AddText(ImVec2(tx + 1.0f, ty + 1.0f), shd, clean);
        dl->AddText(ImVec2(tx, ty), col, clean);
    }
}

static void DrawKillFeed(float sw) {
    if (g_killFeedCount <= 0) return;
    ImGui::SetNextWindowPos(ImVec2(sw - 14.0f, 96.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.03f, 0.05f, 0.08f, 0.52f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 5.0f));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs |
                             ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##SampKillFeed", nullptr, flags)) {
        for (int i = 0; i < g_killFeedCount; ++i) {
            const KillFeedRow &k = g_killFeed[i];
            if (k.killer[0]) {
                ImVec4 kc(((k.killerRgba >> 24) & 0xFF) / 255.0f,
                          ((k.killerRgba >> 16) & 0xFF) / 255.0f,
                          ((k.killerRgba >> 8) & 0xFF) / 255.0f, 1.0f);
                ImGui::TextColored(kc, "%s", k.killer);
                ImGui::SameLine();
            }
            ImGui::TextColored(ImVec4(0.85f, 0.85f, 0.85f, 0.9f), "[%s]", WeaponShortName(k.weaponId));
            ImGui::SameLine();
            ImVec4 vc(((k.victimRgba >> 24) & 0xFF) / 255.0f,
                      ((k.victimRgba >> 16) & 0xFF) / 255.0f,
                      ((k.victimRgba >> 8) & 0xFF) / 255.0f, 1.0f);
            ImGui::TextColored(vc, "%s", k.victim[0] ? k.victim : "Player");
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(1);
}

static void DrawScoreboard(float sw, float sh) {
    if (!g_scoreboardOpen) return;

    float w = sw * 0.52f;
    if (w < 420.0f) w = 420.0f;
    if (w > 680.0f) w = 680.0f;
    float h = sh * 0.68f;
    if (h < 280.0f) h = 280.0f;

    ImGui::SetNextWindowPos(ImVec2(sw * 0.5f, sh * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.07f, 0.11f, 0.90f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.28f, 0.68f, 1.0f, 0.65f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##SampScoreboard", nullptr, flags)) {
        ImGui::TextColored(ImVec4(0.45f, 0.82f, 1.0f, 1.0f), "%s  (%d players)",
                           g_stats.hostName[0] ? g_stats.hostName : "SA-MP Scoreboard", g_scoreboardCount);
        ImGui::SameLine(w - 92.0f);
        if (ImGui::SmallButton("Close")) g_scoreboardOpen = false;
        ImGui::Separator();

        ImGui::Columns(4, "##SBCols", false);
        ImGui::SetColumnWidth(0, 64.0f);
        ImGui::SetColumnWidth(1, w - 230.0f);
        ImGui::SetColumnWidth(2, 84.0f);
        ImGui::TextDisabled("ID"); ImGui::NextColumn();
        ImGui::TextDisabled("Name"); ImGui::NextColumn();
        ImGui::TextDisabled("Score"); ImGui::NextColumn();
        ImGui::TextDisabled("Ping"); ImGui::NextColumn();
        ImGui::Columns(1);
        ImGui::Separator();

        ImGui::BeginChild("##SBScroll", ImVec2(0, 0), false);
        ImGui::Columns(4, "##SBRows", false);
        ImGui::SetColumnWidth(0, 64.0f);
        ImGui::SetColumnWidth(1, w - 230.0f);
        ImGui::SetColumnWidth(2, 84.0f);
        for (int i = 0; i < g_scoreboardCount; ++i) {
            const SampScoreboardEntry &e = g_scoreboard[i];
            ImVec4 col(((e.rgbaColor >> 24) & 0xFF) / 255.0f,
                       ((e.rgbaColor >> 16) & 0xFF) / 255.0f,
                       ((e.rgbaColor >> 8) & 0xFF) / 255.0f, 1.0f);
            ImGui::TextColored(col, "%u", e.playerId); ImGui::NextColumn();
            ImGui::TextColored(col, "%s", e.name); ImGui::NextColumn();
            ImGui::Text("%d", e.score); ImGui::NextColumn();
            ImGui::Text("%u", e.ping); ImGui::NextColumn();
        }
        ImGui::Columns(1);
        ImGui::EndChild();
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

static ImU32 AbgrToImCol(uint32_t abgr) {
    uint8_t a = (abgr >> 24) & 0xFF;
    uint8_t b = (abgr >> 16) & 0xFF;
    uint8_t g = (abgr >> 8) & 0xFF;
    uint8_t r = (abgr) & 0xFF;
    return IM_COL32(r, g, b, a);
}

static void StripGtaFormatTags(const char *src, char *dst, size_t dstSize) {
    if (!dst || dstSize == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t out = 0;
    for (const char *p = src; *p && out + 1 < dstSize; ) {
        if (*p == '~' && p[1] && p[2] == '~') {
            if (p[1] == 'n' || p[1] == 'N') {
                dst[out++] = '\n';
            }
            p += 3;
            continue;
        }
        dst[out++] = *p++;
    }
    dst[out] = '\0';
}

static void DrawGtaFormattedText(ImDrawList *dl, ImFont *font, float fontSize,
                                 float x, float y, uint8_t align,
                                 ImU32 defaultCol, const char *text) {
    if (!dl || !text || !text[0]) return;
    char clean[512];
    StripGtaFormatTags(text, clean, sizeof(clean));

    const char *lineStart = clean;
    float curY = y;
    float lineStep = fontSize * 1.12f;
    ImU32 shadowCol = IM_COL32(0, 0, 0, (defaultCol >> 24) & 0xFF);

    while (*lineStart) {
        const char *nl = strchr(lineStart, '\n');
        size_t len = nl ? (size_t)(nl - lineStart) : strlen(lineStart);
        char lineBuf[256];
        if (len >= sizeof(lineBuf)) len = sizeof(lineBuf) - 1;
        memcpy(lineBuf, lineStart, len);
        lineBuf[len] = '\0';

        if (len > 0) {
            ImVec2 sz = font ? font->CalcTextSizeA(fontSize, 2000.0f, 0.0f, lineBuf)
                             : ImGui::CalcTextSize(lineBuf);
            float drawX = x;
            if (align == 1) drawX -= sz.x * 0.5f;
            else if (align == 2) drawX -= sz.x;

            dl->AddText(font, fontSize, ImVec2(drawX + 1.0f, curY + 1.0f), shadowCol, lineBuf);
            dl->AddText(font, fontSize, ImVec2(drawX, curY), defaultCol, lineBuf);
        }
        curY += lineStep;
        if (!nl) break;
        lineStart = nl + 1;
    }
}

static void DrawTextDraws(float sw, float sh) {
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    if (!dl) return;
    ImFont *font = ImGui::GetFont();
    float sx = sw / 640.0f;
    float sy = sh / 480.0f;
    ImGuiIO &io = ImGui::GetIO();
    bool clicked = g_tdSelectActive && ImGui::IsMouseClicked(0);

    for (int i = 0; i < kMaxTextDraws; ++i) {
        const SampTextDrawEntry &td = g_textDraws[i];
        if (!td.active) continue;

        bool isSprite = (td.style == 4 || td.style == 5);
        float px = td.x * sx;
        float py = td.y * sy;
        float fontSize = td.letterH * 11.5f * sy;
        if (fontSize < 11.0f) fontSize = 11.0f;
        if (fontSize > 44.0f) fontSize = 44.0f;

        float boxMinX = px, boxMinY = py, boxMaxX = px + 60.0f * sx, boxMaxY = py + fontSize + 4.0f;
        if (td.useBox || isSprite) {
            float bw = (td.lineW > 0.0f) ? (td.lineW * sx) : (80.0f * sx);
            float bh = (td.lineH > 0.0f) ? (td.lineH * sy) : (fontSize + 6.0f);
            if (isSprite) {
                boxMinX = px;
                boxMinY = py;
                boxMaxX = px + bw;
                boxMaxY = py + bh;
            } else if (td.align == 1) {
                boxMinX = px - bw * 0.5f;
                boxMaxX = px + bw * 0.5f;
                boxMinY = py - 2.0f;
                boxMaxY = py + bh;
            } else {
                boxMinX = px - 2.0f;
                boxMaxX = (bw > px) ? bw : (px + bw);
                boxMinY = py - 2.0f;
                boxMaxY = py + bh;
            }
            if (td.useBox) {
                dl->AddRectFilled(ImVec2(boxMinX, boxMinY), ImVec2(boxMaxX, boxMaxY),
                                  AbgrToImCol(td.boxColor), 2.0f);
            } else if (isSprite) {
                dl->AddRectFilled(ImVec2(boxMinX, boxMinY), ImVec2(boxMaxX, boxMaxY),
                                  AbgrToImCol(td.bgColor), 2.0f);
            }
        }

        bool hovered = false;
        if (g_tdSelectActive && td.selectable) {
            ImVec2 mp = io.MousePos;
            if (mp.x >= boxMinX && mp.x <= boxMaxX && mp.y >= boxMinY && mp.y <= boxMaxY) {
                hovered = true;
                dl->AddRect(ImVec2(boxMinX, boxMinY), ImVec2(boxMaxX, boxMaxY),
                            AbgrToImCol(g_tdHoverColorAbgr), 2.0f, 0, 2.0f);
                if (clicked && g_onTextDrawClick) {
                    g_onTextDrawClick(td.id);
                }
            }
        }

        if (!isSprite && td.text[0] != '\0') {
            ImU32 col = hovered ? AbgrToImCol(g_tdHoverColorAbgr) : AbgrToImCol(td.letterColor);
            DrawGtaFormattedText(dl, font, fontSize, px, py, td.align, col, td.text);
        }
    }
}

static void DrawGameText(float sw, float sh) {
    if (!g_gameTextActive || g_gameTextBuf[0] == '\0') return;
    g_gameTextTimer -= (1.0f / 60.0f);
    if (g_gameTextTimer <= 0.0f) {
        g_gameTextActive = false;
        return;
    }

    ImDrawList *dl = ImGui::GetForegroundDrawList();
    if (!dl) return;
    ImFont *font = ImGui::GetFont();

    float alpha = (g_gameTextTimer < 0.4f) ? (g_gameTextTimer / 0.4f) : 1.0f;
    float fontSize = (g_gameTextStyle == 0 || g_gameTextStyle == 1 || g_gameTextStyle == 2) ? 32.0f : 24.0f;
    float cy = (g_gameTextStyle == 4 || g_gameTextStyle == 5) ? (sh * 0.25f)
             : (g_gameTextStyle == 3) ? (sh * 0.65f) : (sh * 0.42f);

    ImU32 col = IM_COL32(245, 225, 130, (uint8_t)(alpha * 255.0f));
    DrawGtaFormattedText(dl, font, fontSize, sw * 0.5f, cy, 1, col, g_gameTextBuf);
}

static void DrawStatusPill(float sw) {
    ImGui::SetNextWindowPos(ImVec2(sw - 14.0f, 12.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.06f, 0.10f, 0.68f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.25f, 0.65f, 1.0f, 0.35f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs |
                             ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("##SampStatus", nullptr, flags)) {
        ImVec4 stateCol = g_stats.spawned ? ImVec4(0.25f, 1.0f, 0.45f, 1.0f)
                                          : (g_stats.connected ? ImVec4(1.0f, 0.82f, 0.25f, 1.0f)
                                                               : ImVec4(1.0f, 0.35f, 0.35f, 1.0f));
        const char *stateTxt = g_stats.spawned ? "IN-WORLD" : (g_stats.connected ? "CONNECTED" : "CONNECTING");
        ImGui::TextColored(stateCol, "[%s]", stateTxt);
        ImGui::SameLine();
        ImGui::Text("ID:%u | %.0f FPS", g_stats.localPlayerId, ImGui::GetIO().Framerate);

        ImGui::Text("Peds:%d  Vehs:%d  Objs:%d", g_stats.remotePlayers, g_stats.vehicles, g_stats.objects);
        ImGui::TextColored(ImVec4(0.75f, 0.85f, 0.95f, 1.0f),
                           "Pos: %.1f, %.1f, %.1f", g_stats.posX, g_stats.posY, g_stats.posZ);
        if (!g_stats.spawned) {
            int vfsCount = OmpCefHandshake::GetVfsResourceCount();
            ImGui::TextColored(ImVec4(0.85f, 0.85f, 0.65f, 1.0f),
                               "CEF: c=%d r=%d f=%d v=%d p=%u",
                               OmpCefHandshake::IsConnected() ? 1 : 0,
                               OmpCefHandshake::IsResourcesReady() ? 1 : 0,
                               OmpCefHandshake::HasFocusedBrowser() ? 1 : 0,
                               vfsCount,
                               (unsigned)OmpCefHandshake::GetHttpPort());
            if (OmpCefHandshake::IsResourcesReady() && vfsCount == 0) {
                std::string verr = OmpCefHandshake::GetLastVfsError();
                if (!verr.empty()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "VFS: %s", verr.c_str());
                }
            }
        }
    }
    ImGui::End();

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

static void DrawDialogModal(float sw, float sh) {
    if (!g_dialog.active) return;

    float dlgW = sw * 0.56f;
    if (dlgW < 420.0f) dlgW = 420.0f;
    if (dlgW > 760.0f) dlgW = 760.0f;
    float dlgH = sh * 0.64f;
    if (dlgH < 260.0f) dlgH = 260.0f;

    ImGui::SetNextWindowPos(ImVec2(sw * 0.5f, sh * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(dlgW, dlgH), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.12f, 0.92f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.30f, 0.70f, 1.0f, 0.65f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("##SampDialog", nullptr, flags)) {
        // Title bar with SA-MP color tags
        RenderColoredLine(g_dialog.title[0] ? g_dialog.title : "Server Dialog", ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::Separator();

        float footerH = 48.0f;
        if (g_dialog.style == 1 || g_dialog.style == 3) {
            footerH += 40.0f;
        }

        if (g_dialog.style == 2 || g_dialog.style == 4 || g_dialog.style == 5) {
            // LIST / TABLIST / TABLIST_HEADERS
            if (g_dialog.style == 5 && g_dialogHeader[0] != '\0') {
                RenderColoredLine(g_dialogHeader, ImVec4(0.70f, 0.85f, 1.0f, 1.0f));
                ImGui::Separator();
            }
            ImGui::BeginChild("##DlgList", ImVec2(0, -footerH), true);
            for (int i = 0; i < g_dialogRowCount; ++i) {
                char cleanRow[256];
                StripSampColorTags(g_dialogRows[i], cleanRow, sizeof(cleanRow));
                // Replace tabs with spacing for clean tablist display
                for (char *c = cleanRow; *c; ++c) {
                    if (*c == '\t') *c = ' ';
                }
                char label[280];
                snprintf(label, sizeof(label), "%s##row_%d", cleanRow[0] ? cleanRow : " ", i);
                bool selected = (g_selectedListItem == i);
                if (ImGui::Selectable(label, selected, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, 30.0f))) {
                    g_selectedListItem = i;
                    if (ImGui::IsMouseDoubleClicked(0)) {
                        SendDialogResp(1);
                    }
                }
            }
            ImGui::EndChild();
        } else {
            // MSGBOX / INPUT / PASSWORD
            ImGui::BeginChild("##DlgBody", ImVec2(0, -footerH), false);
            for (int i = 0; i < g_dialogRowCount; ++i) {
                RenderColoredLine(g_dialogRows[i], ImVec4(0.92f, 0.94f, 0.98f, 1.0f));
            }
            ImGui::EndChild();

            if (g_dialog.style == 1 || g_dialog.style == 3) {
                if (g_dialogFocusInputNext) {
                    ImGui::SetKeyboardFocusHere();
                    g_dialogFocusInputNext = false;
                }
                ImGui::SetNextItemWidth(-1.0f);
                ImGuiInputTextFlags inFlags = ImGuiInputTextFlags_EnterReturnsTrue;
                if (g_dialog.style == 3) inFlags |= ImGuiInputTextFlags_Password;
                if (ImGui::InputText("##DlgInput", g_dialogInput, sizeof(g_dialogInput), inFlags)) {
                    SendDialogResp(1);
                    ImGui::GetIO().KeysDown[SAMP_KEY_ENTER] = false;
                }
            }
        }

        ImGui::Separator();
        float btnW = 140.0f;
        float btnH = 34.0f;
        bool hasBtn2 = (g_dialog.button2[0] != '\0');
        float totalW = hasBtn2 ? (btnW * 2.0f + 16.0f) : btnW;
        ImGui::SetCursorPosX((dlgW - totalW) * 0.5f);

        const char *b1 = g_dialog.button1[0] ? g_dialog.button1 : "OK";
        if (ImGui::Button(b1, ImVec2(btnW, btnH))) {
            SendDialogResp(1);
        }
        if (hasBtn2) {
            ImGui::SameLine(0.0f, 16.0f);
            if (ImGui::Button(g_dialog.button2, ImVec2(btnW, btnH))) {
                SendDialogResp(0);
            }
        }
    }
    ImGui::End();

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

} // namespace

namespace SampOverlay {

void Init() {
    if (g_imguiCreated) return;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_IsTouchScreen;

    ImGui::StyleColorsDark();
    ImGuiStyle &style = ImGui::GetStyle();
    style.ScrollbarSize = 18.0f;
    style.FrameRounding = 5.0f;
    style.GrabRounding = 5.0f;
    style.ScaleAllSizes(1.15f);

    io.FontGlobalScale = 1.35f;

    // Load crisp TTF UI font + merge Khmer Unicode glyph ranges (U+1780..U+17FF, U+19E0..U+19FF)
    {
        static const ImWchar kLatinRanges[] = {
            0x0020, 0x00FF, // Basic Latin + Latin Supplement
            0x0100, 0x024F, // Latin Extended
            0x2000, 0x206F, // General Punctuation
            0,
        };
        static const ImWchar kKhmerRanges[] = {
            0x1780, 0x17FF, // Khmer
            0x19E0, 0x19FF, // Khmer Symbols
            0,
        };

        auto fileExists = [](const char *p) -> bool {
            FILE *f = fopen(p, "rb");
            if (!f) return false;
            fclose(f);
            return true;
        };

#if defined(_WIN32)
        const char *baseCandidates[] = {
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/arial.ttf",
        };
        const char *khmerCandidates[] = {
            "C:/Windows/Fonts/KhmerUI.ttf",
            "C:/Windows/Fonts/LeelawUI.ttf",
        };
#elif defined(__ANDROID__)
        const char *baseCandidates[] = {
            "/system/fonts/Roboto-Regular.ttf",
            "/system/fonts/DroidSans.ttf",
        };
        const char *khmerCandidates[] = {
            "/system/fonts/NotoSansKhmer-Regular.ttf",
            "/system/fonts/NotoSansKhmerUI-Regular.ttf",
        };
#elif defined(__APPLE__)
        const char *baseCandidates[] = {
            "/System/Library/Fonts/Core/SFUI.ttf",
            "/System/Library/Fonts/CoreUI/SFUI.ttf",
            "/System/Library/Fonts/Core/Helvetica.ttc",
        };
        const char *khmerCandidates[] = {
            "/System/Library/Fonts/LanguageSupport/KhmerSangamMN.ttf",
            "/System/Library/Fonts/CoreAddition/KhmerSangamMN.ttf",
        };
#else
        const char *baseCandidates[] = { "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf" };
        const char *khmerCandidates[] = { "/usr/share/fonts/truetype/noto/NotoSansKhmer-Regular.ttf" };
#endif

        ImFont *loaded = nullptr;
        for (const char *path : baseCandidates) {
            if (fileExists(path)) {
                loaded = io.Fonts->AddFontFromFileTTF(path, 17.0f, nullptr, kLatinRanges);
                if (loaded) {
                    g_loadedTtfFont = true;
                    UI_LOGI("Loaded base UI font: %s", path);
                    break;
                }
            }
        }
        if (loaded) {
            for (const char *kpath : khmerCandidates) {
                if (fileExists(kpath)) {
                    ImFontConfig mergeCfg;
                    mergeCfg.MergeMode = true;
                    mergeCfg.PixelSnapH = true;
                    if (io.Fonts->AddFontFromFileTTF(kpath, 19.0f, &mergeCfg, kKhmerRanges)) {
                        UI_LOGI("Merged Khmer font: %s", kpath);
                        break;
                    }
                }
            }
        }
    }

    // Map portable SampKey indices to ImGuiKey for keyboard navigation & text editing
    io.KeyMap[ImGuiKey_Tab] = SAMP_KEY_TAB;
    io.KeyMap[ImGuiKey_LeftArrow] = SAMP_KEY_LEFT;
    io.KeyMap[ImGuiKey_RightArrow] = SAMP_KEY_RIGHT;
    io.KeyMap[ImGuiKey_UpArrow] = SAMP_KEY_UP;
    io.KeyMap[ImGuiKey_DownArrow] = SAMP_KEY_DOWN;
    io.KeyMap[ImGuiKey_Home] = SAMP_KEY_HOME;
    io.KeyMap[ImGuiKey_End] = SAMP_KEY_END;
    io.KeyMap[ImGuiKey_Delete] = SAMP_KEY_DELETE;
    io.KeyMap[ImGuiKey_Backspace] = SAMP_KEY_BACKSPACE;
    io.KeyMap[ImGuiKey_Enter] = SAMP_KEY_ENTER;
    io.KeyMap[ImGuiKey_Escape] = SAMP_KEY_ESCAPE;

    g_imguiCreated = true;
    UI_LOGI("SampOverlay::Init complete");
}

void Shutdown() {
    if (g_rw.initialized) {
        if (g_rw.fontRaster) {
            RwRasterDestroy(g_rw.fontRaster);
            g_rw.fontRaster = nullptr;
        }
        delete[] g_rw.vtxBuf;
        g_rw = RwState{};
    }
    if (g_imguiCreated) {
        ImGui::DestroyContext();
        g_imguiCreated = false;
    }
}

void SetCallbacks(SampDialogResponseFn onDialogResponse, SampChatSubmitFn onChatSubmit) {
    g_onDialogResp = onDialogResponse;
    g_onChatSubmit = onChatSubmit;
}

void SetTextDrawClickCallback(SampTextDrawClickFn onClick) {
    g_onTextDrawClick = onClick;
}

void ShowTextDraw(const SampTextDrawEntry &td) {
    if (td.id >= kMaxTextDraws) return;
    g_textDraws[td.id] = td;
    g_textDraws[td.id].active = true;
}

void HideTextDraw(uint16_t id) {
    if (id >= kMaxTextDraws) return;
    g_textDraws[id].active = false;
}

void SetTextDrawString(uint16_t id, const char *text) {
    if (id >= kMaxTextDraws || !g_textDraws[id].active) return;
    strncpy(g_textDraws[id].text, text ? text : "", sizeof(g_textDraws[id].text) - 1);
    g_textDraws[id].text[sizeof(g_textDraws[id].text) - 1] = '\0';
}

void SetTextDrawSelectionMode(bool active, uint32_t hoverColorAbgr) {
    g_tdSelectActive = active;
    if (active) g_tdHoverColorAbgr = hoverColorAbgr ? hoverColorAbgr : 0xFF00AAFF;
}

void ClearAllTextDraws() {
    for (int i = 0; i < kMaxTextDraws; ++i) {
        g_textDraws[i].active = false;
    }
    g_tdSelectActive = false;
    g_gameTextActive = false;
}

void ShowGameText(int style, int timeMs, const char *text) {
    if (!text || !text[0] || timeMs <= 0) {
        g_gameTextActive = false;
        return;
    }
    g_gameTextStyle = style;
    g_gameTextTimer = (float)timeMs / 1000.0f;
    if (g_gameTextTimer > 15.0f) g_gameTextTimer = 15.0f;
    strncpy(g_gameTextBuf, text, sizeof(g_gameTextBuf) - 1);
    g_gameTextBuf[sizeof(g_gameTextBuf) - 1] = '\0';
    g_gameTextActive = true;
}

void AddChatMessage(uint32_t rgbaColor, const char *text) {
    if (!text) return;
    ChatLine &slot = g_chat[g_chatHead];
    slot.rgba = rgbaColor;
    strncpy(slot.text, text, sizeof(slot.text) - 1);
    slot.text[sizeof(slot.text) - 1] = '\0';
    g_chatHead = (g_chatHead + 1) % kMaxChatLines;
    if (g_chatCount < kMaxChatLines) g_chatCount++;
}

void ShowDialog(int16_t dialogId, uint8_t style, const char *title,
                const char *button1, const char *button2, const char *info) {
    if (dialogId < 0) {
        g_dialog.active = false;
        return;
    }
    g_dialog.active = true;
    g_dialog.dialogId = dialogId;
    g_dialog.style = style;
    strncpy(g_dialog.title, title ? title : "", sizeof(g_dialog.title) - 1);
    g_dialog.title[sizeof(g_dialog.title) - 1] = '\0';
    strncpy(g_dialog.button1, button1 ? button1 : "OK", sizeof(g_dialog.button1) - 1);
    g_dialog.button1[sizeof(g_dialog.button1) - 1] = '\0';
    strncpy(g_dialog.button2, button2 ? button2 : "", sizeof(g_dialog.button2) - 1);
    g_dialog.button2[sizeof(g_dialog.button2) - 1] = '\0';
    strncpy(g_dialog.info, info ? info : "", sizeof(g_dialog.info) - 1);
    g_dialog.info[sizeof(g_dialog.info) - 1] = '\0';
    g_dialogInput[0] = '\0';
    g_dialogFocusInputNext = (style == 1 || style == 3);
    ParseDialogRows();
}

void CloseDialog() {
    g_dialog.active = false;
}

bool IsDialogActive() {
    return g_dialog.active;
}

bool IsChatInputOpen() {
    return g_chatInputOpen;
}

bool IsInputCaptured() {
    return g_dialog.active || g_chatInputOpen;
}

void UpdateStats(const SampOverlayStats &stats) {
    g_stats = stats;
}

void SetNametags(const SampNametagEntry *entries, int count) {
    if (!entries || count <= 0) {
        g_nametagCount = 0;
        return;
    }
    if (count > kMaxNametags) count = kMaxNametags;
    memcpy(g_nametags, entries, sizeof(SampNametagEntry) * count);
    g_nametagCount = count;
}

void SetTextLabels3D(const SampTextLabel3DEntry *entries, int count) {
    if (!entries || count <= 0) {
        g_label3DCount = 0;
        return;
    }
    if (count > kMaxTextLabels3D) count = kMaxTextLabels3D;
    memcpy(g_labels3D, entries, sizeof(SampTextLabel3DEntry) * count);
    g_label3DCount = count;
}

void SetScoreboard(const SampScoreboardEntry *entries, int count) {
    if (!entries || count <= 0) {
        g_scoreboardCount = 0;
        return;
    }
    if (count > kMaxScoreboard) count = kMaxScoreboard;
    memcpy(g_scoreboard, entries, sizeof(SampScoreboardEntry) * count);
    g_scoreboardCount = count;
}

void AddKillFeedEntry(const char *killer, uint32_t killerRgba,
                      const char *victim, uint32_t victimRgba, uint8_t weaponId) {
    if (g_killFeedCount == kMaxKillFeed) {
        memmove(&g_killFeed[0], &g_killFeed[1], sizeof(KillFeedRow) * (kMaxKillFeed - 1));
        g_killFeedCount = kMaxKillFeed - 1;
    }
    KillFeedRow &row = g_killFeed[g_killFeedCount++];
    strncpy(row.killer, killer ? killer : "", sizeof(row.killer) - 1);
    row.killer[sizeof(row.killer) - 1] = '\0';
    row.killerRgba = killerRgba ? killerRgba : 0xFFFFFFFF;
    strncpy(row.victim, victim ? victim : "", sizeof(row.victim) - 1);
    row.victim[sizeof(row.victim) - 1] = '\0';
    row.victimRgba = victimRgba ? victimRgba : 0xFFFFFFFF;
    row.weaponId = weaponId;
}

bool IsScoreboardOpen() {
    return g_scoreboardOpen;
}

static void FormatByteSize(uint64_t bytes, char *out, size_t outSz) {
    if (bytes >= 1024ULL * 1024ULL) {
        snprintf(out, outSz, "%.2f MB", (double)bytes / (1024.0 * 1024.0));
    } else if (bytes >= 1024ULL) {
        snprintf(out, outSz, "%.2f KB", (double)bytes / 1024.0);
    } else {
        snprintf(out, outSz, "%llu B", (unsigned long long)bytes);
    }
}

static void DrawCefDownloadCard(float screenW, float screenH) {
    OmpCefHandshake::DownloadProgress dp = OmpCefHandshake::GetDownloadProgress();
    if (!dp.active) return;

    float scale = screenH / 720.0f;
    if (scale < 0.85f) scale = 0.85f;
    if (scale > 1.35f) scale = 1.35f;

    float cardW = screenW * 0.42f;
    if (cardW < 360.0f * scale) cardW = 360.0f * scale;
    if (cardW > 520.0f * scale) cardW = 520.0f * scale;
    if (cardW > screenW - 32.0f) cardW = screenW - 32.0f;
    float cardH = 148.0f * scale;

    float x0 = (screenW - cardW) * 0.5f;
    float y0 = (screenH - cardH) * 0.5f;
    float x1 = x0 + cardW;
    float y1 = y0 + cardH;
    float pad = 20.0f * scale;
    float rounding = 12.0f * scale;

    ImDrawList *dl = ImGui::GetForegroundDrawList();
    ImFont *font = ImGui::GetFont();
    float baseFontSz = ImGui::GetFontSize();

    // Subtle drop shadow + dark rounded card matching reference UI
    dl->AddRectFilled(ImVec2(x0 + 2.0f, y0 + 4.0f), ImVec2(x1 + 2.0f, y1 + 6.0f),
                      IM_COL32(0, 0, 0, 110), rounding);
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1),
                      IM_COL32(22, 22, 25, 242), rounding);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1),
                IM_COL32(255, 255, 255, 28), rounding, ImDrawCornerFlags_All, 1.0f);

    float curY = y0 + 18.0f * scale;

    // Title: "Downloading resources ..."
    float titleSz = baseFontSz * 1.25f * scale;
    dl->AddText(font, titleSz, ImVec2(x0 + pad, curY), IM_COL32(255, 255, 255, 255),
                "Downloading resources ...");
    curY += titleSz + 8.0f * scale;

    // Subtitle: "12.34 MB / 33.63 MB  *  Total 12.34 MB / 33.63 MB"
    char fileDoneBuf[32], fileTotBuf[32], totDoneBuf[32], totSzBuf[32];
    FormatByteSize(dp.fileDownloaded, fileDoneBuf, sizeof(fileDoneBuf));
    FormatByteSize(dp.fileTotal, fileTotBuf, sizeof(fileTotBuf));
    FormatByteSize(dp.totalDownloaded, totDoneBuf, sizeof(totDoneBuf));
    FormatByteSize(dp.totalSize, totSzBuf, sizeof(totSzBuf));

    char subLine[160];
    snprintf(subLine, sizeof(subLine), "%s / %s  \xE2\x80\xA2  Total %s / %s",
             fileDoneBuf, fileTotBuf, totDoneBuf, totSzBuf);
    float subSz = baseFontSz * 0.90f * scale;
    dl->AddText(font, subSz, ImVec2(x0 + pad, curY), IM_COL32(195, 195, 204, 255), subLine);
    curY += subSz + 14.0f * scale;

    // Rounded orange progress bar
    float barW = cardW - pad * 2.0f;
    float barH = 10.0f * scale;
    float barR = barH * 0.5f;
    float frac = (dp.totalSize > 0) ? (float)((double)dp.totalDownloaded / (double)dp.totalSize) : 0.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    dl->AddRectFilled(ImVec2(x0 + pad, curY), ImVec2(x0 + pad + barW, curY + barH),
                      IM_COL32(54, 54, 60, 255), barR);
    if (frac > 0.005f) {
        float fillW = barW * frac;
        if (fillW < barH) fillW = barH;
        dl->AddRectFilled(ImVec2(x0 + pad, curY), ImVec2(x0 + pad + fillW, curY + barH),
                          IM_COL32(245, 130, 31, 255), barR);
    }
    curY += barH + 12.0f * scale;

    // Bottom row: current filename left, percentage right
    const char *fname = dp.currentFile[0] ? dp.currentFile : "Connecting to CEF...";
    char pctBuf[16];
    snprintf(pctBuf, sizeof(pctBuf), "%d%%", (int)(frac * 100.0f + 0.5f));
    float smallSz = baseFontSz * 0.88f * scale;
    dl->AddText(font, smallSz, ImVec2(x0 + pad, curY), IM_COL32(195, 195, 204, 255), fname);
    ImVec2 pctSz = font->CalcTextSizeA(smallSz, FLT_MAX, 0.0f, pctBuf);
    dl->AddText(font, smallSz, ImVec2(x1 - pad - pctSz.x, curY), IM_COL32(215, 215, 222, 255), pctBuf);
    curY += smallSz + 6.0f * scale;

    // Speed line: "129.10 KB/s" or "1.45 MB/s"
    char speedBuf[48];
    if (dp.bytesPerSec >= 1024.0 * 1024.0) {
        snprintf(speedBuf, sizeof(speedBuf), "%.2f MB/s", dp.bytesPerSec / (1024.0 * 1024.0));
    } else if (dp.bytesPerSec >= 1024.0) {
        snprintf(speedBuf, sizeof(speedBuf), "%.2f KB/s", dp.bytesPerSec / 1024.0);
    } else {
        snprintf(speedBuf, sizeof(speedBuf), "%.0f B/s", dp.bytesPerSec);
    }
    dl->AddText(font, smallSz * 0.94f, ImVec2(x0 + pad, curY), IM_COL32(155, 155, 166, 255), speedBuf);
}

void Render(int screenWidth, int screenHeight) {
    if (screenWidth <= 0 || screenHeight <= 0) return;
    if (!g_imguiCreated) Init();
    if (!InitRwObjects()) return;

    g_screenW = screenWidth;
    g_screenH = screenHeight;

    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)screenWidth, (float)screenHeight);
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
    io.DeltaTime = 1.0f / 60.0f;

    // Scale font nicely for high-DPI screens
    float scale = (float)screenHeight / 720.0f;
    if (scale < 1.0f) scale = 1.0f;
    if (scale > 2.2f) scale = 2.2f;
    io.FontGlobalScale = (g_loadedTtfFont ? 1.0f : 1.25f) * scale;

    if (g_touchX >= 0.0f && g_touchY >= 0.0f) {
        io.MousePos = ImVec2(g_touchX, g_touchY);
    }
    if (g_pendingClickDown) {
        io.MouseDown[0] = true;
        g_pendingClickDown = false;
    } else if (g_pendingClickUp) {
        io.MouseDown[0] = false;
        g_pendingClickUp = false;
    } else {
        io.MouseDown[0] = g_touchDown;
    }

    // Drain thread-safe keyboard & UTF-8 text input queues into ImGui
    {
        std::lock_guard<std::mutex> lock(g_inputMutex);
        for (int i = 0; i < g_keyQueueCount; ++i) {
            int k = g_keyQueue[i].sampKey;
            bool down = g_keyQueue[i].pressed;
            if (k > 0 && k < 512) {
                io.KeysDown[k] = down;
            }
            if (down) {
                if (g_dialog.active) {
                    if (k == SAMP_KEY_ESCAPE) {
                        SendDialogResp(0);
                        io.KeysDown[SAMP_KEY_ESCAPE] = false;
                    } else if (k == SAMP_KEY_ENTER && g_dialog.style != 1 && g_dialog.style != 3) {
                        SendDialogResp(1);
                        io.KeysDown[SAMP_KEY_ENTER] = false;
                    } else if (k == SAMP_KEY_UP && g_selectedListItem > 0) {
                        g_selectedListItem--;
                    } else if (k == SAMP_KEY_DOWN && g_selectedListItem + 1 < g_dialogRowCount) {
                        g_selectedListItem++;
                    }
                } else if (g_chatInputOpen) {
                    if (k == SAMP_KEY_ESCAPE || k == SAMP_KEY_F6) {
                        g_chatInputOpen = false;
                        g_chatInputBuf[0] = '\0';
                        io.KeysDown[SAMP_KEY_ESCAPE] = false;
                    }
                }
            }
        }
        g_keyQueueCount = 0;

        if (g_textQueueLen > 0) {
            g_textQueue[g_textQueueLen] = '\0';
            io.AddInputCharactersUTF8(g_textQueue);
            g_textQueueLen = 0;
        }
    }

    ImGui::NewFrame();

    if (!g_hideHudHeld) {
        DrawNametags();
        DrawTextLabels3D();
        DrawTextDraws((float)screenWidth, (float)screenHeight);
        DrawGameText((float)screenWidth, (float)screenHeight);
    }
    {
        KillFxHudBanner kb = RealLifeProtocols::GetKillFxBanner();
        if (kb.active && kb.alpha > 0.01f) {
            ImDrawList *dl = ImGui::GetForegroundDrawList();
            if (dl) {
                ImVec2 sz = ImGui::CalcTextSize(kb.title);
                float cx = screenWidth * 0.5f;
                float cy = screenHeight * 0.80f;
                uint8_t r = (kb.rgbaColor >> 24) & 0xFF;
                uint8_t g = (kb.rgbaColor >> 16) & 0xFF;
                uint8_t b = (kb.rgbaColor >> 8) & 0xFF;
                uint8_t a = (uint8_t)(kb.alpha * 255.0f);
                dl->AddRectFilled(ImVec2(cx - sz.x * 0.65f - 18.0f, cy - sz.y * 0.6f - 10.0f),
                                  ImVec2(cx + sz.x * 0.65f + 18.0f, cy + sz.y * 0.6f + 10.0f),
                                  IM_COL32(8, 12, 20, (uint8_t)(a * 0.78f)), 10.0f);
                dl->AddRect(ImVec2(cx - sz.x * 0.65f - 18.0f, cy - sz.y * 0.6f - 10.0f),
                            ImVec2(cx + sz.x * 0.65f + 18.0f, cy + sz.y * 0.6f + 10.0f),
                            IM_COL32(r, g, b, a), 10.0f, 0, 2.0f);
                dl->AddText(ImVec2(cx - sz.x * 0.5f + 1.0f, cy - sz.y * 0.5f + 1.0f),
                            IM_COL32(0, 0, 0, a), kb.title);
                dl->AddText(ImVec2(cx - sz.x * 0.5f, cy - sz.y * 0.5f),
                            IM_COL32(r, g, b, a), kb.title);
            }
        }
    }
    DrawChatWindow((float)screenWidth, (float)screenHeight);
    if (!g_hideHudHeld) {
        DrawStatusPill((float)screenWidth);
        if (g_killFeedVisible) {
            DrawKillFeed((float)screenWidth);
        }
    }
    DrawScoreboard((float)screenWidth, (float)screenHeight);
    DrawDialogModal((float)screenWidth, (float)screenHeight);
    DrawCefDownloadCard((float)screenWidth, (float)screenHeight);

    if (!g_hideHudHeld) {
        Minimap3D::Render(screenWidth, screenHeight);
#if defined(__ANDROID__) || defined(__APPLE__)
        DrawQuickKeysBar((float)screenWidth, (float)screenHeight);
#endif
    }

    ImGui::Render();
    g_wantCaptureMouse = io.WantCaptureMouse || g_dialog.active || g_chatInputOpen;

    RenderDrawDataRW(ImGui::GetDrawData());
}

bool OnTouch(int actionType, int pointerId, int x, int y) {
#if defined(__ANDROID__) || defined(__APPLE__)
    if (HandleQuickKeysTouch(actionType, pointerId, x, y)) {
        return true;
    }
#endif
    if (pointerId != 0) return g_dialog.active;

    g_touchX = (float)x;
    g_touchY = (float)y;

    // actionType: 2=down, 3=move, 1=up, 4=cancel
    if (actionType == 2) {
        g_touchDown = true;
        g_pendingClickDown = true;
    } else if (actionType == 1 || actionType == 4) {
        g_touchDown = false;
        g_pendingClickUp = true;
    }

    if (g_dialog.active) {
        return true; // Modal dialog captures all touches
    }

    // Check if touch is inside the top-left chat control area
    if (x < (int)(g_screenW * 0.45f) && y < (int)(g_screenH * 0.36f)) {
        return g_wantCaptureMouse;
    }
    return false;
}

bool OnKeyEvent(int sampKey, bool pressed) {
    if (sampKey == SAMP_KEY_NONE) return false;

    // F10: hide HUD while held (SA-MP PC)
    if (sampKey == SAMP_KEY_F10) {
        g_hideHudHeld = pressed;
        return true;
    }

    // TAB: hold-to-view scoreboard (SA-MP PC) when not in dialog/chat
    if (sampKey == SAMP_KEY_TAB && !g_dialog.active && !g_chatInputOpen) {
        g_scoreboardOpen = pressed;
        return true;
    }

    // Hotkeys to open chat or toggle HUD elements when not already in a dialog or typing
    if (pressed && !g_dialog.active && !g_chatInputOpen) {
        if (sampKey == SAMP_KEY_F7) {
            g_chatVisMode = (g_chatVisMode + 1) % 3;
            return true;
        }
        if (sampKey == SAMP_KEY_F9) {
            g_killFeedVisible = !g_killFeedVisible;
            return true;
        }
        if (sampKey == SAMP_KEY_ESCAPE && g_tdSelectActive) {
            g_tdSelectActive = false;
            if (g_onTextDrawClick) g_onTextDrawClick(0xFFFF);
            return true;
        }
        if (sampKey == SAMP_KEY_ESCAPE && g_scoreboardOpen) {
            g_scoreboardOpen = false;
            return true;
        }
        if (sampKey == SAMP_KEY_T || sampKey == SAMP_KEY_F6 || sampKey == SAMP_KEY_SLASH) {
            g_chatInputOpen = true;
            g_chatInputFocusNext = true;
            if (sampKey == SAMP_KEY_SLASH) {
                g_chatInputBuf[0] = '/';
                g_chatInputBuf[1] = '\0';
            } else {
                g_chatInputBuf[0] = '\0';
            }
            return true;
        }
        return false;
    }

    if (!g_dialog.active && !g_chatInputOpen) {
        // Always drain key-up events so io.KeysDown never gets stuck after closing chat/dialogs
        if (!pressed) {
            std::lock_guard<std::mutex> lock(g_inputMutex);
            if (g_keyQueueCount < kMaxQueuedKeys) {
                g_keyQueue[g_keyQueueCount++] = {sampKey, false};
            }
        }
        return false;
    }

    std::lock_guard<std::mutex> lock(g_inputMutex);
    if (g_keyQueueCount < kMaxQueuedKeys) {
        g_keyQueue[g_keyQueueCount++] = {sampKey, pressed};
    }
    return true;
}

void OnTextInput(const char *utf8) {
    if (!utf8 || !utf8[0]) return;
    if (!g_dialog.active && !g_chatInputOpen) return;

    std::lock_guard<std::mutex> lock(g_inputMutex);
    size_t len = strlen(utf8);
    if (g_textQueueLen + (int)len + 1 < kMaxQueuedText) {
        memcpy(g_textQueue + g_textQueueLen, utf8, len);
        g_textQueueLen += (int)len;
    }
}

} // namespace SampOverlay
