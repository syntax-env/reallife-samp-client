#include "SampOverlay.h"
#include "SampPauseMenu.h"
#include "SampShapedText.h"
#include "MicIconsData.h"
#include "MobileIconsData.h"
#include "LoadingScreenData.h"
#include "Minimap3D.h"
#include "pools/SampWorldPools.h"
#include "../samp_engine_hooks.h"
#include "../core/SampClient.h"
#include "reallife/OmpCefHandshake.h"
#include "reallife/CinematicCam.h"
#include "reallife/RealLifeProtocols.h"
#include "reallife/SampVoiceClient.h"
#if defined(_WIN32)
#include <windows.h>
#endif

#include "imgui.h"

#include "Code/Core/fileMgr.h"
#include "Code/FrontEnd/AdjustableHUD.h"
#include "Code/FrontEnd/MobileMenu.h"
#if defined(__ANDROID__) || defined(__APPLE__)
#include "Code/Core/World.h"
#include "Code/FrontEnd/TouchInterface.h"
#include "Code/FrontEnd/Widget.h"
#include "Code/Peds/PlayerPed.h"
#endif
#include "Code/Renderer/sprite2d.h"
#include "OSWrapper/OS_BASE/OS/OSKeyboard.h"
#include "RWMBR/SDK/src/baimage.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/baraster.h"
#include "RWMBR/SDK/src/batextur.h"
#include "RWMBR/SDK/src/plcore/baimmedi.h"

#include <chrono>
#include <ctype.h>
#include <math.h>
#include <atomic>
#include <mutex>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unordered_map>
#include <vector>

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
    char text[384] = {};
};

static std::unordered_map<std::string, RwTexture *> g_mobileIconCache;

struct RwState {
    bool initialized = false;
    RwRaster *fontRaster = nullptr;
    RwRaster *micDefaultRaster = nullptr;
    RwRaster *micActiveRaster = nullptr;
    RwRaster *micMutedRaster = nullptr;
    RwRaster *killFxRaster = nullptr;
    int killFxW = 0;       // content width
    int killFxH = 0;       // content height
    int killFxTexW = 0;    // power-of-two raster width
    int killFxTexH = 0;    // power-of-two raster height
    uint8_t killFxTier = 0;
    int killFxFrame = 0;
    uint32_t killFxGen = 0;
    bool killFxMissing = false;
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
char g_dialogRows[kMaxDialogRows][384];
int g_dialogRowCount = 0;
char g_dialogHeader[384] = {};
bool g_dialogScrollToSelected = false;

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
bool g_softKeyboardRequested = false;

static void SyncSoftKeyboard(bool wantOpen) {
    if (wantOpen != g_softKeyboardRequested) {
        g_softKeyboardRequested = wantOpen;
        OS_KeyboardRequest(wantOpen ? 1 : 0);
    }
}

// Thread-safe keyboard & UTF-8 text queues (SDL main thread -> RenderWare thread)
constexpr int kMaxQueuedKeys = 64;
constexpr int kMaxQueuedText = 512;
struct QueuedKey {
    int sampKey;
    bool pressed;
};
std::mutex g_inputMutex;
static std::atomic<bool> g_pendingCancelTdSelect{false};
static std::atomic<bool> g_pendingSaveMicHud{false};
QueuedKey g_keyQueue[kMaxQueuedKeys];
int g_keyQueueCount = 0;
char g_textQueue[kMaxQueuedText];
int g_textQueueLen = 0;

// 3D Nametags snapshot
constexpr int kMaxNametags = 128;
SampNametagEntry g_nametags[kMaxNametags];
int g_nametagCount = 0;

SampTextDrawClickFn g_onTextDrawClick = nullptr;
SampPlayerClickFn g_onPlayerClick = nullptr;
SampObjectEditFn g_onObjectEdit = nullptr;
SampAttachedObjectEditFn g_onAttachedEdit = nullptr;
SampClassSelectFn g_onClassSelect = nullptr;

struct ObjectEditorState {
    bool active = false;
    bool isAttached = false;
    bool playerObject = false;
    uint16_t objectId = 0xFFFF;
    uint32_t attachSlot = 0;
    int attachModel = 0;
    int attachBone = 1;
    uint32_t attachCol1 = 0;
    uint32_t attachCol2 = 0;
    float pos[3] = {};
    float rot[3] = {};
    float scale[3] = {1.0f, 1.0f, 1.0f};
};
ObjectEditorState g_objEdit;
bool g_classSelectActive = false;

constexpr int kMaxTextDraws = 2304;
SampTextDrawEntry g_textDraws[kMaxTextDraws];
bool g_tdSelectActive = false;
uint32_t g_tdHoverColorAbgr = 0xFF00AAFF;

bool g_gameTextActive = false;
int g_gameTextStyle = 3;
float g_gameTextTimer = 0.0f;
char g_gameTextBuf[256] = {};
bool g_loadedTtfFont = false;
ImFont *g_dialogFont = nullptr;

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

static ImU32 Vec4ToImCol(const ImVec4 &c) {
    auto clampByte = [](float v) -> uint8_t {
        if (v <= 0.0f) return 0;
        if (v >= 1.0f) return 255;
        return (uint8_t)(v * 255.0f + 0.5f);
    };
    return IM_COL32(clampByte(c.x), clampByte(c.y), clampByte(c.z), clampByte(c.w));
}

// Measures a single plain (no color tags) UTF-8 line with native OpenType shaping when non-ASCII is present.
static ImVec2 MeasureTextSmart(ImFont *font, float fontSize, const char *text, float wrapWidth = 0.0f) {
    if (!text || !text[0]) return ImVec2(0.0f, fontSize);
    if (SampShapedText::HasComplexScript(text)) {
        return SampShapedText::CalcSize(font, fontSize, text, wrapWidth, false);
    }
    if (font) {
        return font->CalcTextSizeA(fontSize, FLT_MAX, wrapWidth, text);
    }
    return ImGui::CalcTextSize(text);
}

// Renders a single line of SA-MP text with inline {RRGGBB} color tags.
// Uses native OpenType shaping (SampShapedText) automatically whenever Khmer/non-ASCII is present.
static void RenderColoredLine(const char *text, ImVec4 baseColor, bool shadowed = false) {
    if (!text || text[0] == '\0') {
        ImGui::NewLine();
        return;
    }

    if (!SampShapedText::HasComplexScript(text)) {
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
        return;
    }

    // Shaped path: split only on {RRGGBB} boundaries so Khmer syllables/coengs stay intact
    ImFont *font = ImGui::GetFont();
    float fontSize = ImGui::GetFontSize();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 startPos = ImGui::GetCursorScreenPos();

    struct Span {
        std::string text;
        ImU32 col;
        ImVec2 sz;
        bool complex;
    };
    std::vector<Span> spans;
    spans.reserve(8);

    ImVec4 curColor = baseColor;
    const char *segStart = text;
    const char *p = text;
    auto pushSpan = [&](const char *a, const char *b, const ImVec4 &col) {
        if (b <= a) return;
        Span s;
        s.text.assign(a, (size_t)(b - a));
        s.col = Vec4ToImCol(col);
        s.complex = SampShapedText::HasComplexScript(s.text.c_str());
        s.sz = MeasureTextSmart(font, fontSize, s.text.c_str(), 0.0f);
        spans.push_back(std::move(s));
    };

    while (*p != '\0') {
        ImVec4 nextColor;
        if (ParseSampColorTag(p, nextColor)) {
            pushSpan(segStart, p, curColor);
            curColor = nextColor;
            p += 8;
            segStart = p;
        } else {
            ++p;
        }
    }
    pushSpan(segStart, p, curColor);

    float totalW = 0.0f;
    float maxH = fontSize;
    for (size_t i = 0; i < spans.size(); ++i) {
        float advance = spans[i].sz.x;
        if (spans[i].complex && i + 1 < spans.size() && advance > 4.0f) {
            advance -= 4.0f; // trim rasterizer right padding between adjacent colored spans
        }
        totalW += advance;
        if (spans[i].sz.y > maxH) maxH = spans[i].sz.y;
    }

    ImGui::Dummy(ImVec2(totalW, maxH));
    if (dl) {
        ImU32 shd = IM_COL32(0, 0, 0, 210);
        float curX = 0.0f;
        for (size_t i = 0; i < spans.size(); ++i) {
            const Span &s = spans[i];
            float yOff = (maxH - s.sz.y) * 0.5f;
            ImVec2 pos(startPos.x + curX, startPos.y + yOff);
            if (shadowed) {
                SampShapedText::DrawShadowed(dl, font, fontSize, pos, s.col, shd, s.text.c_str(), 0.0f, false);
            } else {
                SampShapedText::Draw(dl, font, fontSize, pos, s.col, s.text.c_str(), 0.0f, false);
            }
            float advance = s.sz.x;
            if (s.complex && i + 1 < spans.size() && advance > 4.0f) {
                advance -= 4.0f;
            }
            curX += advance;
        }
    }
}

static void RenderColoredLineWrapped(const char *text, ImVec4 baseColor, float maxWidth) {
    if (!text || text[0] == '\0') {
        ImGui::NewLine();
        return;
    }
    if (maxWidth <= 40.0f) {
        RenderColoredLine(text, baseColor);
        return;
    }

    if (SampShapedText::HasComplexScript(text)) {
        // Check if there are any inline color tags after the start of the string.
        // If single-color (or only a leading color tag), pass the whole string to the OS
        // shaper with wrapWidth so native Khmer word-breaking & line wrapping is used!
        ImVec4 leadCol = baseColor;
        const char *body = text;
        while (ParseSampColorTag(body, leadCol)) {
            body += 8;
        }
        bool hasInlineTags = false;
        ImVec4 dummy;
        for (const char *q = body; *q != '\0'; ++q) {
            if (ParseSampColorTag(q, dummy)) {
                hasInlineTags = true;
                break;
            }
        }
        if (!hasInlineTags) {
            if (!body[0]) {
                ImGui::NewLine();
                return;
            }
            ImFont *font = ImGui::GetFont();
            float fontSize = ImGui::GetFontSize();
            ImVec2 sz = SampShapedText::CalcSize(font, fontSize, body, maxWidth, false);
            ImVec2 pos = ImGui::GetCursorScreenPos();
            ImGui::Dummy(sz);
            if (ImDrawList *dl = ImGui::GetWindowDrawList()) {
                SampShapedText::Draw(dl, font, fontSize, pos, Vec4ToImCol(leadCol), body, maxWidth, false);
            }
            return;
        }
        // Multi-color complex line: render colored segments cleanly via RenderColoredLine
        RenderColoredLine(text, baseColor);
        return;
    }

    ImVec4 curColor = baseColor;
    const char *p = text;
    float curX = 0.0f;
    bool lineHasSegment = false;

    while (*p != '\0') {
        ImVec4 nextColor;
        if (ParseSampColorTag(p, nextColor)) {
            curColor = nextColor;
            p += 8;
            continue;
        }
        // Read next word (plus trailing spaces) or up to next color tag
        const char *segStart = p;
        while (*p != '\0' && !ParseSampColorTag(p, nextColor)) {
            if (*p == ' ' && p > segStart) {
                ++p;
                break;
            }
            ++p;
        }
        float segW = ImGui::CalcTextSize(segStart, p).x;
        if (lineHasSegment && curX + segW > maxWidth) {
            curX = 0.0f;
            lineHasSegment = false;
            while (segStart < p && *segStart == ' ') ++segStart;
            if (segStart >= p) continue;
            segW = ImGui::CalcTextSize(segStart, p).x;
        }
        if (lineHasSegment) ImGui::SameLine(0.0f, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, curColor);
        ImGui::TextUnformatted(segStart, p);
        ImGui::PopStyleColor();
        curX += segW;
        lineHasSegment = true;
    }
}

// Renders ImGui::InputText (or InputTextWithHint) with native OpenType Khmer shaping overlaid
// whenever the buffer contains non-ASCII/Khmer characters. Plain ASCII uses stock ImGui rendering.
static bool RenderShapedInputText(const char *label, const char *hint, char *buf, size_t bufSize,
                                  ImGuiInputTextFlags flags, ImGuiInputTextCallback cb = nullptr) {
    const bool isPassword = (flags & ImGuiInputTextFlags_Password) != 0;
    const bool useShaped = !isPassword && buf && buf[0] != '\0' && SampShapedText::HasComplexScript(buf);

    if (useShaped) {
        // Hide ImGui's unshaped/fallback '?' glyphs while keeping InputText active for focus/IME/editing
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    }
    bool submitted = hint
        ? ImGui::InputTextWithHint(label, hint, buf, bufSize, flags, cb)
        : ImGui::InputText(label, buf, bufSize, flags, cb);
    if (useShaped) {
        ImGui::PopStyleColor();
    }

    if (useShaped && buf[0] != '\0') {
        ImVec2 rMin = ImGui::GetItemRectMin();
        ImVec2 rMax = ImGui::GetItemRectMax();
        const ImGuiStyle &st = ImGui::GetStyle();
        ImVec2 clipMin(rMin.x + st.FramePadding.x, rMin.y + 1.0f);
        ImVec2 clipMax(rMax.x - st.FramePadding.x, rMax.y - 1.0f);
        float innerW = clipMax.x - clipMin.x;
        if (innerW > 4.0f) {
            ImFont *font = ImGui::GetFont();
            float fontSize = ImGui::GetFontSize();
            ImVec2 sz = SampShapedText::CalcSize(font, fontSize, buf, 0.0f, false);
            float scrollX = (sz.x > innerW - 6.0f) ? (sz.x - (innerW - 6.0f)) : 0.0f;
            float drawX = clipMin.x - scrollX;
            float drawY = rMin.y + ((rMax.y - rMin.y) - sz.y) * 0.5f;

            ImDrawList *dl = ImGui::GetWindowDrawList();
            if (dl) {
                dl->PushClipRect(clipMin, clipMax, true);
                SampShapedText::Draw(dl, font, fontSize, ImVec2(drawX, drawY),
                                     IM_COL32(245, 247, 252, 255), buf, 0.0f, false);
                // Blinking caret at the end of shaped text when input is focused
                if (ImGui::IsItemActive()) {
                    double t = ImGui::GetTime();
                    if (fmod(t, 1.0) < 0.55) {
                        float caretX = drawX + sz.x - 3.0f;
                        if (caretX > clipMax.x - 2.0f) caretX = clipMax.x - 2.0f;
                        dl->AddLine(ImVec2(caretX, rMin.y + st.FramePadding.y * 0.65f),
                                    ImVec2(caretX, rMax.y - st.FramePadding.y * 0.65f),
                                    IM_COL32(255, 255, 255, 235), 1.5f);
                    }
                }
                dl->PopClipRect();
            }
        }
    }
    return submitted;
}

static void RenderTablistRow(const char *row, ImVec4 baseColor, const float *colOffsets, int colCount) {
    if (!row) return;
    const char *p = row;
    float baseX = ImGui::GetCursorPosX();
    for (int col = 0; col < colCount && *p != '\0'; ++col) {
        const char *tab = strchr(p, '\t');
        size_t len = tab ? (size_t)(tab - p) : strlen(p);
        char cell[384];
        size_t cpy = len < sizeof(cell) - 1 ? len : sizeof(cell) - 1;
        memcpy(cell, p, cpy);
        cell[cpy] = '\0';

        if (col > 0) ImGui::SameLine(0.0f, 0.0f);
        ImGui::SetCursorPosX(baseX + colOffsets[col]);
        RenderColoredLine(cell, baseColor);

        if (!tab) break;
        p = tab + 1;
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

static RwRaster *CreateRwRasterFromRgba(const uint8_t *rgba, int width, int height) {
    if (!rgba || width <= 0 || height <= 0) return nullptr;
    RwImage *img = RwImageCreate(width, height, 32);
    if (!img) return nullptr;
    RwImageAllocatePixels(img);

    RwUInt8 *dst = img->cpPixels;
    const int rowBytes = width * 4;
    for (int y = 0; y < img->height; ++y) {
        memcpy(dst, rgba + rowBytes * y, rowBytes);
        dst += img->stride;
    }

    RwInt32 w = 0, h = 0, d = 0, flags = 0;
    RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &w, &h, &d, &flags);
    RwRaster *raster = RwRasterCreate(w, h, d, flags);
    if (raster) {
        raster = RwRasterSetFromImage(raster, img);
    }
    RwImageDestroy(img);
    return raster;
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

    g_rw.micDefaultRaster = CreateRwRasterFromRgba(SampMicIcons::kDefaultRgba, SampMicIcons::kSize, SampMicIcons::kSize);
    g_rw.micActiveRaster  = CreateRwRasterFromRgba(SampMicIcons::kActiveRgba,  SampMicIcons::kSize, SampMicIcons::kSize);
    g_rw.micMutedRaster   = CreateRwRasterFromRgba(SampMicIcons::kMutedRgba,   SampMicIcons::kSize, SampMicIcons::kSize);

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

static inline float ClampHudVal(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// Floating Voice Mic HUD button (icon-only, no circle, default/active/muted states)
// Supports real-time drag positioning & live resizing via long-press (~0.45s) or /micedit,
// persisted automatically to SAMP/mic_hud.ini.
struct VoiceMicHudState {
    float cx = 0.0f;
    float cy = 0.0f;
    float iconSize = 52.0f;
    float normX = -1.0f;      // < 0 means default right-edge anchor
    float normY = 0.24f;      // above right-side combat/enter-car buttons so mic never overlaps
    float sizeScale = 1.0f;   // 0.50 .. 2.20
    float savedNormX = -1.0f; // snapshot when GTA:SA AdjustableHUD opens (for Cancel)
    float savedNormY = 0.24f;
    float savedSizeScale = 1.0f;
    bool configLoaded = false;
    bool inAdjustableHud = false;
    bool editMode = false;
    bool dragging = false;
    float dragOffX = 0.0f;
    float dragOffY = 0.0f;
    float holdTime = 0.0f;
    bool pressed = false;
    int activePointer = -1;
    float pressAnim = 0.0f;
    float editPulse = 0.0f;
    bool panelOpen = false;
    float panelMinX = 0.0f;
    float panelMinY = 0.0f;
    float panelMaxX = 0.0f;
    float panelMaxY = 0.0f;
};
static VoiceMicHudState g_voiceMicHud;

static void LoadVoiceMicHudConfig() {
    if (g_voiceMicHud.configLoaded) return;
    g_voiceMicHud.configLoaded = true;

    CFileMgr::SetDir("SAMP");
    u_native fd = CFileMgr::OpenFile("mic_hud.ini", "r");
    CFileMgr::SetDir("");
    if (fd == 0) return;

    char buf[256];
    int32 sz = CFileMgr::GetTotalSize(fd);
    if (sz <= 0) {
        CFileMgr::CloseFile(fd);
        return;
    }
    if (sz > (int32)(sizeof(buf) - 1)) sz = (int32)(sizeof(buf) - 1);
    CFileMgr::ReadBytes(fd, buf, sz);
    CFileMgr::CloseFile(fd);
    buf[sz] = '\0';

    float nx = g_voiceMicHud.normX;
    float ny = g_voiceMicHud.normY;
    float sc = g_voiceMicHud.sizeScale;
    const char *p = buf;
    while (*p) {
        if (strncmp(p, "normX=", 6) == 0) {
            nx = (float)atof(p + 6);
        } else if (strncmp(p, "normY=", 6) == 0) {
            ny = (float)atof(p + 6);
        } else if (strncmp(p, "sizeScale=", 10) == 0) {
            sc = (float)atof(p + 10);
        }
        while (*p && *p != '\n' && *p != '\r') p++;
        while (*p == '\n' || *p == '\r') p++;
    }
    if (nx >= 0.0f) g_voiceMicHud.normX = ClampHudVal(nx, 0.03f, 0.97f);
    g_voiceMicHud.normY = ClampHudVal(ny, 0.05f, 0.95f);
    g_voiceMicHud.sizeScale = ClampHudVal(sc, 0.50f, 2.20f);
}

static void SaveVoiceMicHudConfig() {
    char buf[160];
    int len = snprintf(buf, sizeof(buf), "normX=%.4f\nnormY=%.4f\nsizeScale=%.3f\n",
                       g_voiceMicHud.normX, g_voiceMicHud.normY, g_voiceMicHud.sizeScale);
    if (len <= 0) return;
    CFileMgr::SetDir("SAMP");
    u_native fd = CFileMgr::OpenFileForWriting("mic_hud.ini");
    CFileMgr::SetDir("");
    if (fd == 0) return;
    CFileMgr::Write(fd, buf, len);
    CFileMgr::CloseFile(fd);
}

static void ResetVoiceMicHudLayout() {
    g_voiceMicHud.normX = -1.0f;
    g_voiceMicHud.normY = 0.56f;
    g_voiceMicHud.sizeScale = 1.0f;
    SaveVoiceMicHudConfig();
}

static void SyncAdjustableHudState() {
    const bool active = (CAdjustableHUD::GetInstance() != nullptr);
    if (active && !g_voiceMicHud.inAdjustableHud) {
        LoadVoiceMicHudConfig();
        g_voiceMicHud.savedNormX = g_voiceMicHud.normX;
        g_voiceMicHud.savedNormY = g_voiceMicHud.normY;
        g_voiceMicHud.savedSizeScale = g_voiceMicHud.sizeScale;
        g_voiceMicHud.inAdjustableHud = true;
    } else if (!active && g_voiceMicHud.inAdjustableHud) {
        g_voiceMicHud.inAdjustableHud = false;
        g_voiceMicHud.dragging = false;
        g_voiceMicHud.pressed = false;
        g_voiceMicHud.activePointer = -1;
        g_voiceMicHud.panelOpen = false;
    }
}

static void OnAdjustableHudAction(int action) {
    if (action == 0) {
        // Save
        SaveVoiceMicHudConfig();
    } else if (action == 1) {
        // Cancel -> restore snapshot from when AdjustableHUD opened
        g_voiceMicHud.normX = g_voiceMicHud.savedNormX;
        g_voiceMicHud.normY = g_voiceMicHud.savedNormY;
        g_voiceMicHud.sizeScale = g_voiceMicHud.savedSizeScale;
    } else if (action == 2) {
        // Restore Defaults
        ResetVoiceMicHudLayout();
    }
}

static inline bool IsMicHudEditing() {
    return g_voiceMicHud.editMode || (CAdjustableHUD::GetInstance() != nullptr);
}

static void LayoutVoiceMicHud(float sw, float sh) {
    LoadVoiceMicHudConfig();
    float baseSize = ClampHudVal(sh * 0.072f, 44.0f, 68.0f);
    float size = ClampHudVal(baseSize * g_voiceMicHud.sizeScale, 24.0f, 160.0f);
    float half = size * 0.5f;
    g_voiceMicHud.iconSize = size;

    if (g_voiceMicHud.normX < 0.0f) {
        float marginX = ClampHudVal(sw * 0.026f, 22.0f, 56.0f);
        g_voiceMicHud.cx = sw - marginX - half;
    } else {
        g_voiceMicHud.cx = ClampHudVal(g_voiceMicHud.normX * sw, half + 6.0f, sw - half - 6.0f);
    }
    g_voiceMicHud.cy = ClampHudVal(g_voiceMicHud.normY * sh, half + 6.0f, sh - half - 6.0f);
}

static bool HandleVoiceMicTouch(int actionType, int pointerId, int x, int y) {
    SyncAdjustableHudState();
    const bool editing = IsMicHudEditing();
    const bool visible = editing ||
                         (SampVoiceClient::IsConnected() && !g_hideHudHeld && !g_dialog.active && !g_chatInputOpen);
    if (!visible) {
        g_voiceMicHud.pressed = false;
        g_voiceMicHud.dragging = false;
        g_voiceMicHud.holdTime = 0.0f;
        g_voiceMicHud.activePointer = -1;
        return false;
    }

    const float sw = (float)g_screenW;
    const float sh = (float)g_screenH;
    LayoutVoiceMicHud(sw, sh);
    const float hitR = g_voiceMicHud.iconSize * (editing ? 0.85f : 0.68f);
    const float dx = (float)x - g_voiceMicHud.cx;
    const float dy = (float)y - g_voiceMicHud.cy;
    const bool inside = (dx * dx + dy * dy) <= (hitR * hitR);

    if (actionType == 2) { // down
        if (inside && g_voiceMicHud.activePointer < 0) {
            g_voiceMicHud.pressed = true;
            g_voiceMicHud.activePointer = pointerId;
            g_voiceMicHud.holdTime = 0.0f;
            if (editing) {
                g_voiceMicHud.dragging = true;
                g_voiceMicHud.dragOffX = g_voiceMicHud.cx - (float)x;
                g_voiceMicHud.dragOffY = g_voiceMicHud.cy - (float)y;
            }
            return true;
        }
    } else if (actionType == 3) { // move
        if (g_voiceMicHud.activePointer == pointerId) {
            if (editing && g_voiceMicHud.dragging && sw > 1.0f && sh > 1.0f) {
                float half = g_voiceMicHud.iconSize * 0.5f;
                float minY = g_voiceMicHud.inAdjustableHud
                                 ? (CAdjustableHUD::GetTopAreaHeight() + half + 6.0f)
                                 : (half + 6.0f);
                float nx = ClampHudVal((float)x + g_voiceMicHud.dragOffX, half + 6.0f, sw - half - 6.0f);
                float ny = ClampHudVal((float)y + g_voiceMicHud.dragOffY, minY, sh - half - 6.0f);
                g_voiceMicHud.cx = nx;
                g_voiceMicHud.cy = ny;
                g_voiceMicHud.normX = nx / sw;
                g_voiceMicHud.normY = ny / sh;
                return true;
            }
            g_voiceMicHud.pressed = inside;
            return true;
        }
    } else if (actionType == 1 || actionType == 4) { // up / cancel
        if (g_voiceMicHud.activePointer == pointerId) {
            const bool wasDragging = g_voiceMicHud.dragging;
            const bool fire = (actionType == 1 && inside && !editing && !wasDragging);
            g_voiceMicHud.pressed = false;
            g_voiceMicHud.dragging = false;
            g_voiceMicHud.holdTime = 0.0f;
            g_voiceMicHud.activePointer = -1;
            if (wasDragging && !g_voiceMicHud.inAdjustableHud) {
                SaveVoiceMicHudConfig();
            } else if (fire && !SampVoiceClient::IsServerMuted()) {
                SampVoiceClient::SetTalking(!SampVoiceClient::IsTalking());
            }
            return true;
        }
    }
    return false;
}

static void DrawVoiceMicHud(float sw, float sh) {
    SyncAdjustableHudState();
    const bool editing = IsMicHudEditing();
    const bool showIcon = editing ||
                          (SampVoiceClient::IsConnected() && !g_dialog.active && !g_chatInputOpen);
    if (!showIcon) {
        g_voiceMicHud.panelOpen = false;
        return;
    }

    LayoutVoiceMicHud(sw, sh);

    float dt = ImGui::GetIO().DeltaTime;
    if (dt <= 0.0f || dt > 0.1f) dt = 1.0f / 60.0f;

    // Long-press (~0.45s) enters real-time edit/drag mode automatically
    if (g_voiceMicHud.pressed && !editing) {
        g_voiceMicHud.holdTime += dt;
        if (g_voiceMicHud.holdTime >= 0.45f) {
            g_voiceMicHud.editMode = true;
            g_voiceMicHud.dragging = true;
            g_voiceMicHud.dragOffX = 0.0f;
            g_voiceMicHud.dragOffY = 0.0f;
            if (g_voiceMicHud.normX < 0.0f && sw > 1.0f) {
                g_voiceMicHud.normX = g_voiceMicHud.cx / sw;
            }
        }
    }

    float targetPress = (g_voiceMicHud.pressed && !g_voiceMicHud.dragging) ? 1.0f : 0.0f;
    float pLerp = 1.0f - expf((targetPress > 0.5f ? -34.0f : -20.0f) * dt);
    g_voiceMicHud.pressAnim += (targetPress - g_voiceMicHud.pressAnim) * pLerp;

    const bool muted = SampVoiceClient::IsServerMuted();
    const bool talking = SampVoiceClient::IsTalking();
    RwRaster *raster = muted   ? g_rw.micMutedRaster :
                       talking ? g_rw.micActiveRaster :
                                 g_rw.micDefaultRaster;
    if (!raster) return;

    ImDrawList *dl = ImGui::GetForegroundDrawList();
    if (!dl) return;

    const float drawSz = g_voiceMicHud.iconSize * (1.0f - 0.12f * g_voiceMicHud.pressAnim);
    const float half = drawSz * 0.5f;
    const float cy = g_voiceMicHud.cy + g_voiceMicHud.pressAnim * 1.5f;
    const ImVec2 pMin(g_voiceMicHud.cx - half, cy - half);
    const ImVec2 pMax(g_voiceMicHud.cx + half, cy + half);

    // Soft drop shadow for readability over bright sky/surfaces (no circle badge)
    dl->AddImage((ImTextureID)raster,
                 ImVec2(pMin.x + 1.5f, pMin.y + 2.0f),
                 ImVec2(pMax.x + 1.5f, pMax.y + 2.0f),
                 ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                 IM_COL32(0, 0, 0, 140));
    dl->AddImage((ImTextureID)raster,
                 pMin, pMax,
                 ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                 IM_COL32(255, 255, 255, 255));

    // Live 5-bar local mic equalizer + voice range tag right below the mic icon while talking
    if (talking && !muted && !editing) {
        const float lvl = SampVoiceClient::GetLocalVoiceLevel();
        float rangeM = 15.0f, rangeA = 0.0f;
        SampVoiceClient::GetLocalVoiceRange(rangeM, rangeA);

        const float eqW = std::max(34.0f, drawSz * 0.72f);
        const float eqH = 11.0f;
        const float eqX = g_voiceMicHud.cx - eqW * 0.5f;
        const float eqY = pMax.y + 4.0f;

        dl->AddRectFilled(ImVec2(eqX - 4.0f, eqY - 2.0f), ImVec2(eqX + eqW + 4.0f, eqY + eqH + 2.0f),
                          IM_COL32(10, 14, 21, 185), 4.0f);
        static constexpr float kBarWeights[5] = {0.55f, 0.85f, 1.0f, 0.82f, 0.58f};
        const float bw = (eqW - 8.0f) / 5.0f;
        const float tNow = (float)ImGui::GetTime();
        for (int b = 0; b < 5; ++b) {
            float wave = 0.78f + 0.22f * sinf(tNow * 14.0f + (float)b * 1.35f);
            float hFrac = std::max(0.18f, std::min(1.0f, lvl * kBarWeights[b] * wave + 0.14f));
            float bh = eqH * hFrac;
            float bx0 = eqX + (float)b * (bw + 2.0f);
            float by0 = eqY + (eqH - bh);
            ImU32 barCol = (lvl > 0.05f) ? IM_COL32(72, 248, 158, 245) : IM_COL32(110, 145, 130, 165);
            dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + bw, eqY + eqH), barCol, 1.5f);
        }

        // Tiny voice range tag ("15m") below equalizer
        char rBuf[16];
        snprintf(rBuf, sizeof(rBuf), "%.0fm", rangeM);
        ImFont *fnt = ImGui::GetFont();
        if (fnt) {
            float fSz = ImGui::GetFontSize() * 0.75f;
            ImVec2 rSz = fnt->CalcTextSizeA(fSz, FLT_MAX, 0.0f, rBuf);
            float rx = g_voiceMicHud.cx - rSz.x * 0.5f;
            float ry = eqY + eqH + 3.0f;
            dl->AddText(fnt, fSz, ImVec2(rx + 1.0f, ry + 1.0f), IM_COL32(0, 0, 0, 200), rBuf);
            dl->AddText(fnt, fSz, ImVec2(rx, ry), IM_COL32(175, 245, 210, 235), rBuf);
        }
    }

    // Real-time Edit Mode overlay: selection guide around icon + live Size / X / Y panel
    g_voiceMicHud.panelOpen = false;
    if (editing) {
        g_voiceMicHud.editPulse += dt * 4.0f;
        uint8_t pulseA = (uint8_t)(165.0f + 75.0f * sinf(g_voiceMicHud.editPulse));
        const float pad = 6.0f;
        dl->AddRect(ImVec2(pMin.x - pad, pMin.y - pad),
                    ImVec2(pMax.x + pad, pMax.y + pad),
                    IM_COL32(56, 189, 248, pulseA), 8.0f, 0, 2.0f);

        float panelW = ClampHudVal(sw * 0.28f, 260.0f, 340.0f);
        float topSafeY = g_voiceMicHud.inAdjustableHud
                             ? (CAdjustableHUD::GetTopAreaHeight() + 10.0f)
                             : 24.0f;
        float panelY = (g_voiceMicHud.cy > sh * 0.55f) ? topSafeY : (sh - 156.0f);
        ImGui::SetNextWindowPos(ImVec2(sw * 0.5f, panelY), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(panelW, 0.0f), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.12f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.22f, 0.74f, 0.97f, 0.65f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));

        ImGuiWindowFlags eFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                  ImGuiWindowFlags_NoSavedSettings;
        if (ImGui::Begin("##VoiceMicEditor", nullptr, eFlags)) {
            ImVec2 wPos = ImGui::GetWindowPos();
            ImVec2 wSz = ImGui::GetWindowSize();
            g_voiceMicHud.panelOpen = true;
            g_voiceMicHud.panelMinX = wPos.x;
            g_voiceMicHud.panelMinY = wPos.y;
            g_voiceMicHud.panelMaxX = wPos.x + wSz.x;
            g_voiceMicHud.panelMaxY = wPos.y + wSz.y;

            ImGui::TextColored(ImVec4(0.22f, 0.74f, 0.97f, 1.0f), "Mic HUD (Drag icon to move)");
            ImGui::Separator();

            bool changed = false;
            if (ImGui::Button("-", ImVec2(28.0f, 0.0f))) {
                g_voiceMicHud.sizeScale = ClampHudVal(g_voiceMicHud.sizeScale - 0.10f, 0.50f, 2.20f);
                changed = true;
            }
            ImGui::SameLine();
            float sizePct = g_voiceMicHud.sizeScale * 100.0f;
            ImGui::SetNextItemWidth(-40.0f);
            if (ImGui::SliderFloat("##MicSize", &sizePct, 50.0f, 220.0f, "Size %.0f%%")) {
                g_voiceMicHud.sizeScale = ClampHudVal(sizePct * 0.01f, 0.50f, 2.20f);
                changed = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("+", ImVec2(28.0f, 0.0f))) {
                g_voiceMicHud.sizeScale = ClampHudVal(g_voiceMicHud.sizeScale + 0.10f, 0.50f, 2.20f);
                changed = true;
            }

            float pctX = (g_voiceMicHud.normX < 0.0f ? (g_voiceMicHud.cx / sw) : g_voiceMicHud.normX) * 100.0f;
            float pctY = g_voiceMicHud.normY * 100.0f;
            ImGui::SetNextItemWidth(panelW * 0.43f);
            if (ImGui::SliderFloat("##MicX", &pctX, 3.0f, 97.0f, "X %.0f%%")) {
                g_voiceMicHud.normX = ClampHudVal(pctX * 0.01f, 0.03f, 0.97f);
                changed = true;
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(panelW * 0.43f);
            if (ImGui::SliderFloat("##MicY", &pctY, 5.0f, 95.0f, "Y %.0f%%")) {
                g_voiceMicHud.normY = ClampHudVal(pctY * 0.01f, 0.05f, 0.95f);
                changed = true;
            }

            if (changed && !g_voiceMicHud.inAdjustableHud) {
                SaveVoiceMicHudConfig();
            }

            if (!g_voiceMicHud.inAdjustableHud) {
                if (ImGui::Button("Reset", ImVec2(panelW * 0.44f, 0.0f))) {
                    ResetVoiceMicHudLayout();
                }
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.13f, 0.65f, 0.34f, 0.92f));
                if (ImGui::Button("Done", ImVec2(panelW * 0.44f, 0.0f))) {
                    SaveVoiceMicHudConfig();
                    g_voiceMicHud.editMode = false;
                    g_voiceMicHud.dragging = false;
                }
                ImGui::PopStyleColor();
            }
        }
        ImGui::End();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
    }
}

#if defined(__ANDROID__) || defined(__APPLE__)
// Modern Floating Circular Glass Quick-Keys (Android & iOS only, pure RenderWare RwIm2D).
// Zero outer background container — shows ONLY the single "..." circle by default,
// and expands into two aligned lines when tapped:
//   Normal (collapsed): [...]
//   Expanded (2 lines): [^]   [Y] [N] [F]   [H]
//                       [ALT] [C] [SPC] [TAB] [ESC]
// - Multi-layer glass lens materiality (ambient shadow, frosted body, inner lens sheen,
//   top specular refraction arc, subtle bottom group bounce light, crisp metallic hairline rim)
// - Big, easy-to-touch 64-88px diameter circles with +6px slop & nearest-center resolution
// - Smooth staggered vertical drop-down cascade when toggling Line 2 + dual concentric tap ripple
enum QuickKeyGroup : uint8_t {
    QKG_TOGGLE = 0,
    QKG_INTERACT = 1,
    QKG_MOVEMENT = 2,
    QKG_SYSTEM = 3,
};

struct QuickKeyBtn {
    const char *label;
    int vkCode;          // passed to samp::OnRawKey (0 for toggle)
    QuickKeyGroup group;
    bool isToggle;       // toggle 2nd line ("..." / "^")
    bool isScoreboard;   // TAB scoreboard toggle
    bool isEscape;       // ESC overlay/dialog cancel
    bool isChatCmd;      // "/" mobile chat/command input opener
    bool pressed;
    int activePointer;
    float cx, cy, radius;
    float pressAnim;     // 0..1 smooth push-down state
    float rippleAnim;    // 0..1 expanding concentric tap wave (0 = inactive)
};

static bool g_quickKeysExpanded = false; // false = clean 1 line, true = 2 lines
static float g_quickKeysAnim = 0.0f;     // 0 = 1 line, 1 = 2 lines

static QuickKeyBtn g_quickKeys[] = {
    // Line 1: "..." (toggle) and "CMD" (chat/command) are always visible even when collapsed
    { "...", 0,    QKG_TOGGLE,   true,  false, false, false, false, -1, 0, 0, 0, 0, 0 },
    { "CMD", 0,    QKG_SYSTEM,   false, false, false, true,  false, -1, 0, 0, 0, 0, 0 },
    { "Y",   'Y',  QKG_INTERACT, false, false, false, false, false, -1, 0, 0, 0, 0, 0 },
    { "N",   'N',  QKG_INTERACT, false, false, false, false, false, -1, 0, 0, 0, 0, 0 },
    { "F",   'F',  QKG_INTERACT, false, false, false, false, false, -1, 0, 0, 0, 0, 0 },
    { "H",   'H',  QKG_INTERACT, false, false, false, false, false, -1, 0, 0, 0, 0, 0 },
    // Line 2 (drops down when tapping "...")
    { "ALT", 0x12, QKG_MOVEMENT, false, false, false, false, false, -1, 0, 0, 0, 0, 0 },
    { "C",   'C',  QKG_MOVEMENT, false, false, false, false, false, -1, 0, 0, 0, 0, 0 },
    { "SPC", 0x20, QKG_MOVEMENT, false, false, false, false, false, -1, 0, 0, 0, 0, 0 },
    { "TAB", 0x09, QKG_SYSTEM,   false, true,  false, false, false, -1, 0, 0, 0, 0, 0 },
    { "ESC", 0x1B, QKG_SYSTEM,   false, false, true,  false, false, -1, 0, 0, 0, 0, 0 },
};
static constexpr int kQuickKeyCols = 6;
static constexpr int kQuickKeyCount = (int)(sizeof(g_quickKeys) / sizeof(g_quickKeys[0]));

static inline float ClampQk(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static void DrawCircleArc(ImDrawList *dl, ImVec2 center, float r, float a0, float a1,
                          ImU32 col, float thickness, int segs = 14) {
    for (int s = 0; s < segs; ++s) {
        float t0 = a0 + (a1 - a0) * ((float)s / (float)segs);
        float t1 = a0 + (a1 - a0) * ((float)(s + 1) / (float)segs);
        dl->AddLine(ImVec2(center.x + cosf(t0) * r, center.y + sinf(t0) * r),
                    ImVec2(center.x + cosf(t1) * r, center.y + sinf(t1) * r),
                    col, thickness);
    }
}

static void LayoutQuickKeys(float sw, float sh) {
    // Align left edge with Minimap3D's top-left anchor, sitting cleanly below the HP/Armour bar
    float mapW = ClampQk(sw * 0.155f, 190.0f, 340.0f);
    float mapH = ClampQk(mapW * 0.62f, 118.0f, 210.0f);
    float barH = ClampQk(sh * 0.011f, 8.0f, 13.0f);
    float barGap = 4.0f;
    float framePad = 4.0f;
    float marginX = ClampQk(sw * 0.026f, 22.0f, 56.0f);
    float marginY = ClampQk(sh * 0.028f, 18.0f, 36.0f);

    // Big, easy-to-touch 64-88px diameter circles (5 per line)
    float radius = ClampQk(sh * 0.044f, 32.0f, 44.0f);
    float gapX = radius * 0.26f;
    float gapY = radius * 0.28f;

    float maxRowW = sw - (marginX - framePad) * 2.0f;
    float rawW = kQuickKeyCols * (radius * 2.0f) + (kQuickKeyCols - 1) * gapX;
    if (rawW > maxRowW && maxRowW > 200.0f) {
        float shrink = maxRowW / rawW;
        radius *= shrink;
        gapX *= shrink;
        gapY *= shrink;
    }

    float startX = (marginX - framePad) + radius;
    float startY = marginY + mapH + barGap + barH + framePad + 14.0f + radius;
    float stepX = radius * 2.0f + gapX;
    float stepY = radius * 2.0f + gapY;

    for (int i = 0; i < kQuickKeyCount; ++i) {
        int row = i / kQuickKeyCols;
        int col = i % kQuickKeyCols;
        g_quickKeys[i].cx = startX + (float)col * stepX;
        g_quickKeys[i].cy = startY + (float)row * stepY;
        g_quickKeys[i].radius = radius;
    }
}

static void DrawQuickKeysBar(float sw, float sh) {
    if (g_dialog.active || g_chatInputOpen) return;

    // Smooth ~170ms spring-like easing for Line 2 reveal & tactile press physics
    float dt = ImGui::GetIO().DeltaTime;
    if (dt <= 0.0f || dt > 0.1f) dt = 1.0f / 60.0f;
    float targetExp = g_quickKeysExpanded ? 1.0f : 0.0f;
    float expLerp = 1.0f - expf(-18.0f * dt);
    g_quickKeysAnim += (targetExp - g_quickKeysAnim) * expLerp;
    if (fabsf(targetExp - g_quickKeysAnim) < 0.002f) g_quickKeysAnim = targetExp;

    for (int i = 0; i < kQuickKeyCount; ++i) {
        QuickKeyBtn &b = g_quickKeys[i];
        float targetPress = b.pressed ? 1.0f : 0.0f;
        float pLerp = 1.0f - expf((b.pressed ? -34.0f : -20.0f) * dt);
        b.pressAnim += (targetPress - b.pressAnim) * pLerp;
        if (b.rippleAnim > 0.0f) {
            b.rippleAnim += dt * 4.2f;
            if (b.rippleAnim >= 1.0f) b.rippleAnim = 0.0f;
        }
    }

    LayoutQuickKeys(sw, sh);

    ImDrawList *dl = ImGui::GetForegroundDrawList();
    if (!dl) return;
    ImFont *font = ImGui::GetFont();
    float baseFontSz = ImGui::GetFontSize();

    const float originX = g_quickKeys[0].cx;
    const float originY = g_quickKeys[0].cy;

    // Draw modern multi-layer circular glass buttons (only "..." when collapsed, 2 lines when tapped)
    for (int i = 0; i < kQuickKeyCount; ++i) {
        const QuickKeyBtn &b = g_quickKeys[i];
        int row = i / kQuickKeyCols;
        int col = i % kQuickKeyCols;

        float reveal = 1.0f;
        float px = b.cx;
        float py = b.cy;
        float easeScale = 1.0f;
        if (!b.isToggle && !b.isChatCmd) {
            float delay = (float)(col + row) * 0.055f;
            reveal = ClampQk((g_quickKeysAnim - delay) / (1.0f - delay * 0.6f), 0.0f, 1.0f);
            if (reveal <= 0.02f) continue;
            float ease = 1.0f - (1.0f - reveal) * (1.0f - reveal);
            px = originX + (b.cx - originX) * ease;
            py = originY + (b.cy - originY) * ease;
            easeScale = 0.68f + 0.32f * ease;
        }

        float drawR = b.radius * easeScale * (1.0f - 0.13f * b.pressAnim);
        ImVec2 center(px, py + b.pressAnim * 1.8f);

        bool isActive = b.pressed || (b.isScoreboard && g_scoreboardOpen);
        float alphaF = reveal;

        // Dual concentric tap ripple wave
        if (b.rippleAnim > 0.0f && b.rippleAnim < 1.0f) {
            float ripR1 = drawR * (1.0f + 0.44f * b.rippleAnim);
            uint8_t ripA1 = (uint8_t)((1.0f - b.rippleAnim) * 145.0f * alphaF);
            ImU32 ripCol1 = b.isEscape ? IM_COL32(235, 96, 96, ripA1) : IM_COL32(232, 154, 60, ripA1);
            dl->AddCircle(center, ripR1, ripCol1, 40, 1.7f);

            if (b.rippleAnim > 0.14f) {
                float t2 = (b.rippleAnim - 0.14f) / 0.86f;
                float ripR2 = drawR * (1.0f + 0.28f * t2);
                uint8_t ripA2 = (uint8_t)((1.0f - t2) * 85.0f * alphaF);
                ImU32 ripCol2 = b.isEscape ? IM_COL32(235, 96, 96, ripA2) : IM_COL32(232, 154, 60, ripA2);
                dl->AddCircle(center, ripR2, ripCol2, 40, 1.1f);
            }
        }

        // Layer 1: Soft floating drop shadow (tinted dark slate, never pure black)
        dl->AddCircleFilled(ImVec2(center.x, center.y + 2.5f), drawR + 0.6f,
                            IM_COL32(4, 7, 14, (uint8_t)(95.0f * alphaF)), 40);

        // Layer 2: Outer contrast micro-ring + translucent smoked-glass body
        dl->AddCircle(center, drawR + 0.8f, IM_COL32(6, 10, 18, (uint8_t)(120.0f * alphaF)), 40, 1.2f);

        ImU32 fillCol;
        if (b.isEscape) {
            fillCol = isActive ? IM_COL32(204, 66, 66, (uint8_t)(185.0f * alphaF))
                               : IM_COL32(52, 22, 28, (uint8_t)(152.0f * alphaF));
        } else if (isActive) {
            fillCol = IM_COL32(232, 154, 60, (uint8_t)(108.0f * alphaF));
        } else if (b.isToggle) {
            fillCol = IM_COL32(20, 27, 40, (uint8_t)(164.0f * alphaF));
        } else {
            fillCol = IM_COL32(16, 22, 34, (uint8_t)(148.0f * alphaF));
        }
        dl->AddCircleFilled(center, drawR, fillCol, 40);

        // Layer 3: Subtle inner glass lens depth (top-shifted glossy sheen)
        dl->AddCircleFilled(ImVec2(center.x, center.y - drawR * 0.14f), drawR * 0.78f,
                            IM_COL32(255, 255, 255, (uint8_t)((isActive ? 22.0f : 12.0f) * alphaF)), 36);

        // Layer 4: Curved top specular refraction arc + subtle bottom group rim bounce light
        DrawCircleArc(dl, center, drawR - 1.5f, -2.50f, -0.64f,
                      IM_COL32(255, 255, 255, (uint8_t)((isActive ? 135.0f : 86.0f) * alphaF)), 1.25f, 14);

        ImU32 bottomBounceCol;
        if (b.isEscape) {
            bottomBounceCol = IM_COL32(238, 102, 102, (uint8_t)((isActive ? 150.0f : 88.0f) * alphaF));
        } else if (isActive || b.group == QKG_INTERACT || b.isToggle) {
            bottomBounceCol = IM_COL32(232, 154, 60, (uint8_t)((isActive ? 165.0f : 68.0f) * alphaF));
        } else {
            bottomBounceCol = IM_COL32(158, 196, 255, (uint8_t)(58.0f * alphaF));
        }
        DrawCircleArc(dl, center, drawR - 1.5f, 0.85f, 2.29f, bottomBounceCol, 1.25f, 12);

        // Layer 5: Crisp outer metallic hairline rim
        ImU32 borderCol;
        float borderThick = isActive ? 2.2f : 1.6f;
        if (b.isEscape) {
            borderCol = isActive ? IM_COL32(246, 124, 124, (uint8_t)(250.0f * alphaF))
                                 : IM_COL32(228, 98, 98, (uint8_t)(185.0f * alphaF));
        } else if (isActive) {
            borderCol = IM_COL32(232, 154, 60, (uint8_t)(250.0f * alphaF));
        } else if (b.isToggle && g_quickKeysExpanded) {
            borderCol = IM_COL32(232, 154, 60, (uint8_t)(185.0f * alphaF));
        } else {
            borderCol = IM_COL32(255, 255, 255, (uint8_t)(102.0f * alphaF));
        }
        dl->AddCircle(center, drawR, borderCol, 40, borderThick);

        // Glyph / Label
        if (b.isToggle) {
            if (g_quickKeysAnim > 0.55f) {
                // Crisp minimal upward chevron "^" to collapse Line 2
                float chevW = drawR * 0.28f;
                float chevH = drawR * 0.18f;
                ImU32 chevCol = IM_COL32(246, 249, 254, (uint8_t)(245.0f * alphaF));
                ImVec2 pLeft(center.x - chevW, center.y + chevH * 0.5f);
                ImVec2 pTop(center.x, center.y - chevH * 0.7f);
                ImVec2 pRight(center.x + chevW, center.y + chevH * 0.5f);
                dl->AddLine(pLeft, pTop, chevCol, 2.6f);
                dl->AddLine(pTop, pRight, chevCol, 2.6f);
            } else {
                // Three crisp horizontal dots "..." to expand Line 2
                float dotR = ClampQk(drawR * 0.11f, 3.2f, 4.5f);
                float dotSp = drawR * 0.34f;
                ImU32 dotCol = IM_COL32(246, 249, 254, (uint8_t)(245.0f * alphaF));
                dl->AddCircleFilled(ImVec2(center.x - dotSp, center.y), dotR, dotCol, 14);
                dl->AddCircleFilled(ImVec2(center.x, center.y), dotR, dotCol, 14);
                dl->AddCircleFilled(ImVec2(center.x + dotSp, center.y), dotR, dotCol, 14);
                if (g_scoreboardOpen) {
                    dl->AddCircleFilled(ImVec2(center.x + drawR * 0.64f, center.y - drawR * 0.64f),
                                        4.2f, IM_COL32(232, 154, 60, 248), 12);
                }
            }
        } else if (font) {
            size_t len = strlen(b.label);
            float fontSz = drawR * (len >= 3 ? 0.54f : 0.74f);
            fontSz = ClampQk(fontSz, 17.0f, 30.0f);
            if (fontSz > baseFontSz * 2.0f) fontSz = baseFontSz * 2.0f;
            ImVec2 sz = font->CalcTextSizeA(fontSz, FLT_MAX, 0.0f, b.label);
            ImVec2 pos(center.x - sz.x * 0.5f, center.y - sz.y * 0.5f);

            ImU32 textCol;
            if (isActive) {
                textCol = b.isEscape ? IM_COL32(255, 240, 240, (uint8_t)(255.0f * alphaF))
                                     : IM_COL32(255, 232, 194, (uint8_t)(255.0f * alphaF));
            } else if (b.isEscape) {
                textCol = IM_COL32(252, 196, 196, (uint8_t)(248.0f * alphaF));
            } else {
                textCol = IM_COL32(248, 250, 255, (uint8_t)(248.0f * alphaF));
            }

            dl->AddText(font, fontSz, ImVec2(pos.x, pos.y + 1.4f),
                        IM_COL32(4, 7, 14, (uint8_t)(210.0f * alphaF)), b.label);
            dl->AddText(font, fontSz, pos, textCol, b.label);
        }

        // Active status dot at bottom of TAB when scoreboard is open
        if (b.isScoreboard && g_scoreboardOpen) {
            dl->AddCircleFilled(ImVec2(center.x, center.y + drawR * 0.68f), 3.2f,
                                IM_COL32(232, 154, 60, (uint8_t)(250.0f * alphaF)), 12);
        }
    }
}

static bool HandleQuickKeysTouch(int actionType, int pointerId, int x, int y) {
    // Always process UP/CANCEL for buttons currently held by this pointer, EVEN if a dialog,
    // chat bar, or HUD hide opened mid-press (prevents leaked activePointer / stuck g_rawHeldKeys).
    if (actionType == 1 || actionType == 4) {
        for (int i = 0; i < kQuickKeyCount; ++i) {
            QuickKeyBtn &b = g_quickKeys[i];
            if (b.activePointer == pointerId) {
                b.activePointer = -1;
                b.pressed = false;
                if (b.isEscape) {
                    SampOverlay::OnKeyEvent(SAMP_KEY_ESCAPE, false);
                } else if (!b.isToggle && !b.isChatCmd && b.vkCode != 0) {
                    samp::OnRawKey(b.vkCode, false);
                }
                return true;
            }
        }
        return false;
    }

    if (g_dialog.active || g_chatInputOpen || g_hideHudHeld) return false;
    if (g_screenW <= 0 || g_screenH <= 0) return false;
    LayoutQuickKeys((float)g_screenW, (float)g_screenH);

    // Collapsed shows "..." (0) and "/" cmd/chat (1); expanded shows all keys across 2 lines
    int visibleCount = g_quickKeysExpanded ? kQuickKeyCount : 2;
    float fx = (float)x;
    float fy = (float)y;

    // Move: keep consuming touches owned by an active circular button
    if (actionType == 3) {
        for (int i = 0; i < kQuickKeyCount; ++i) {
            if (g_quickKeys[i].activePointer == pointerId) {
                return true;
            }
        }
        return false;
    }

    // Down: hit-test visible circular buttons with generous +6px slop & nearest-center tiebreak
    if (actionType == 2) {
        int bestIdx = -1;
        float bestDistSq = 1e30f;
        for (int i = 0; i < visibleCount; ++i) {
            const QuickKeyBtn &b = g_quickKeys[i];
            float dx = fx - b.cx;
            float dy = fy - b.cy;
            float hitR = b.radius + 6.0f;
            float d2 = dx * dx + dy * dy;
            if (d2 <= hitR * hitR && d2 < bestDistSq) {
                bestDistSq = d2;
                bestIdx = i;
            }
        }
        if (bestIdx >= 0) {
            QuickKeyBtn &b = g_quickKeys[bestIdx];
            b.rippleAnim = 0.01f;
            if (b.isChatCmd) {
                // One-shot trigger: do NOT hold activePointer while chat input opens
                b.activePointer = -1;
                b.pressed = false;
                g_chatInputOpen = true;
                g_chatInputFocusNext = true;
                g_chatInputBuf[0] = '\0';
                SyncSoftKeyboard(true);
            } else {
                b.activePointer = pointerId;
                b.pressed = true;
                if (b.isToggle) {
                    g_quickKeysExpanded = !g_quickKeysExpanded;
                } else if (b.isScoreboard) {
                    g_scoreboardOpen = !g_scoreboardOpen;
                    samp::OnRawKey(b.vkCode, true);
                } else if (b.isEscape) {
                    SampOverlay::OnKeyEvent(SAMP_KEY_ESCAPE, true);
                } else if (b.vkCode != 0) {
                    samp::OnRawKey(b.vkCode, true);
                }
            }
            return true;
        }
    }
    return false;
}

// --- Contextual Mobile Passenger ("Ride" / G) Button beside WIDGET_ENTER_CAR ---
struct PassengerBtnState {
    bool visible = false;
    bool pressed = false;
    int activePointer = -1;
    float cx = 0.0f;
    float cy = 0.0f;
    float radius = 34.0f;
    float fadeAnim = 0.0f;
    float rippleAnim = 0.0f;
};
static PassengerBtnState g_passengerBtn;

static void DrawPassengerRideButton(float sw, float sh) {
    bool shouldShow = false;
    float targetCx = 0.0f, targetCy = 0.0f, targetR = 34.0f;
    RwRaster *vehRaster = nullptr;

    if (!g_dialog.active && !g_chatInputOpen && !g_voiceMicHud.editMode &&
        !g_scoreboardOpen && !g_objEdit.active && !g_classSelectActive &&
        !SampPauseMenu::IsOpen() && !gMobileMenu.IsActive() &&
        !OmpCefHandshake::HasFocusedBrowser()) {
        CPlayerPed *ped = CWorld::Players[0].pPed;
        if (ped && ped->m_nHealth > 0.0f && !ped->m_nPedFlags.bInVehicle) {
            CWidget *enterCar = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ENTER_CAR);
            if (enterCar && (enterCar->GetEnabled() || enterCar->GetAlpha() > 24)) {
                CRect r = enterCar->GetScreenRect();
                float rw = fabsf(r.right - r.left);
                float rh = fabsf(r.bottom - r.top);
                float er = ((rw > rh ? rw : rh) * 0.5f);
                if (er < 24.0f) er = 34.0f;
                if (er > 64.0f) er = 64.0f;
                float ecx = (r.left + r.right) * 0.5f;
                float ecy = (r.top + r.bottom) * 0.5f;
                targetR = er;
                // Place cleanly to the left of the native Driver button (or right if near left edge)
                float offset = er * 2.15f + 10.0f;
                targetCx = (ecx - offset > targetR + 12.0f) ? (ecx - offset) : (ecx + offset);
                targetCy = ecy;
                if (targetCx > sw - targetR - 12.0f) targetCx = sw - targetR - 12.0f;
                if (targetCy < targetR + 12.0f) targetCy = targetR + 12.0f;
                if (targetCy > sh - targetR - 12.0f) targetCy = sh - targetR - 12.0f;
                CSprite2d &spr = enterCar->GetSprite();
                if (spr.mpTexture && spr.mpTexture->raster) {
                    vehRaster = spr.mpTexture->raster;
                }
                shouldShow = true;
            }
        }
    }

    float dt = ImGui::GetIO().DeltaTime;
    if (dt <= 0.0f || dt > 0.2f) dt = 0.016f;
    if (shouldShow) {
        g_passengerBtn.cx = targetCx;
        g_passengerBtn.cy = targetCy;
        g_passengerBtn.radius = targetR;
        g_passengerBtn.fadeAnim = ClampQk(g_passengerBtn.fadeAnim + dt * 9.0f, 0.0f, 1.0f);
    } else {
        g_passengerBtn.fadeAnim = ClampQk(g_passengerBtn.fadeAnim - dt * 9.0f, 0.0f, 1.0f);
        if (g_passengerBtn.fadeAnim <= 0.01f) {
            g_passengerBtn.pressed = false;
            g_passengerBtn.activePointer = -1;
        }
    }
    g_passengerBtn.visible = (g_passengerBtn.fadeAnim > 0.05f);
    if (!g_passengerBtn.visible) return;

    if (g_passengerBtn.rippleAnim > 0.0f) {
        g_passengerBtn.rippleAnim += dt * 3.8f;
        if (g_passengerBtn.rippleAnim >= 1.0f) g_passengerBtn.rippleAnim = 0.0f;
    }

    ImDrawList *dl = ImGui::GetForegroundDrawList();
    if (!dl) return;

    float a = g_passengerBtn.fadeAnim;
    float r = g_passengerBtn.radius * (g_passengerBtn.pressed ? 0.92f : 1.0f);
    ImVec2 c(g_passengerBtn.cx, g_passengerBtn.cy);

    // Draw the exact original GTA:SA Mobile vehicle sprite (hud_car / hud_bike / hud_chopper / etc.)
    if (vehRaster) {
        ImU32 tint = g_passengerBtn.pressed ? IM_COL32(255, 190, 120, (int)(255 * a))
                                            : IM_COL32(255, 255, 255, (int)(235 * a));
        dl->AddImage((ImTextureID)vehRaster,
                     ImVec2(c.x - r, c.y - r),
                     ImVec2(c.x + r, c.y + r),
                     ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), tint);
    } else {
        // Fallback disc if mobile texture DB is not yet loaded
        dl->AddCircleFilled(c, r, IM_COL32(15, 20, 30, (int)(210 * a)), 32);
        dl->AddCircle(c, r, IM_COL32(255, 255, 255, (int)(200 * a)), 32, 2.0f);
    }

    // Small classic "G" passenger badge in the bottom-right corner so it is clearly distinct from Driver
    ImFont *font = ImGui::GetFont();
    float badgeR = r * 0.30f;
    ImVec2 bc(c.x + r * 0.62f, c.y + r * 0.62f);
    dl->AddCircleFilled(bc, badgeR, IM_COL32(20, 20, 20, (int)(230 * a)), 16);
    dl->AddCircle(bc, badgeR, IM_COL32(255, 255, 255, (int)(220 * a)), 16, 1.5f);
    if (font) {
        float gSz = badgeR * 1.45f;
        ImVec2 gts = font->CalcTextSizeA(gSz, FLT_MAX, 0.0f, "G");
        dl->AddText(font, gSz, ImVec2(bc.x - gts.x * 0.5f, bc.y - gts.y * 0.5f),
                    IM_COL32(255, 255, 255, (int)(255 * a)), "G");
    }
}

static bool HandlePassengerBtnTouch(int actionType, int pointerId, int x, int y) {
    if (actionType == 1 || actionType == 4) {
        if (g_passengerBtn.activePointer == pointerId) {
            g_passengerBtn.activePointer = -1;
            g_passengerBtn.pressed = false;
            return true;
        }
        return false;
    }

    if (!g_passengerBtn.visible || g_dialog.active || g_chatInputOpen || g_hideHudHeld) {
        return false;
    }

    if (actionType == 3) {
        return (g_passengerBtn.activePointer == pointerId);
    }

    if (actionType == 2) {
        float dx = (float)x - g_passengerBtn.cx;
        float dy = (float)y - g_passengerBtn.cy;
        float hitR = g_passengerBtn.radius + 10.0f;
        if (dx * dx + dy * dy <= hitR * hitR) {
            g_passengerBtn.activePointer = pointerId;
            g_passengerBtn.pressed = true;
            g_passengerBtn.rippleAnim = 0.01f;
            samp::OnRawKey('G', true);
            return true;
        }
    }
    return false;
}
#endif

// ============================================================================
// Top-Right "Liquid Glass" Overlay HUD (Cross-Platform ImGui / RenderWare)
// Row 1: Cash Pill ($ 40,542)
// Row 2: 4-Icon Quick Dock (Inventory, Animations, Phone, Server Menu)
// Row 3: Quick Action Circles (N Interact + Gear Settings)
// Direct multi-touch passthrough: touches outside the 6 buttons pass straight
// to GTA:SA movement/camera so players can walk/drive & tap freely.
// ============================================================================
struct TopRightBtn {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    bool pressed = false;
    int activePointer = -1;
};

struct TopRightHudState {
    bool visible = false;
    float scale = 1.0f;
    // Row 1: Cash pill rect
    float cashX = 0.0f, cashY = 0.0f, cashW = 0.0f, cashH = 0.0f;
    // Row 2: 4-icon dock pill rect
    float dockX = 0.0f, dockY = 0.0f, dockW = 0.0f, dockH = 0.0f;
    // 6 interactive buttons: 0=inv, 1=anim, 2=phone, 3=menu, 4=N, 5=settings
    TopRightBtn btns[6];
    // Cash change flash animation
    int32_t lastMoney = 0;
    bool moneyInit = false;
    float cashFlashTimer = 0.0f;
    int cashFlashDir = 0; // +1 gain, -1 loss
};
static TopRightHudState g_topRightHud;

static void FormatCommaMoney(int32_t val, char *out, size_t outSize) {
    if (!out || outSize == 0) return;
    bool neg = (val < 0);
    uint64_t absVal = neg ? (uint64_t)(-(int64_t)val) : (uint64_t)val;
    char digits[32];
    snprintf(digits, sizeof(digits), "%llu", (unsigned long long)absVal);
    size_t len = strlen(digits);
    size_t pos = 0;
    if (neg && pos + 1 < outSize) out[pos++] = '-';
    for (size_t i = 0; i < len && pos + 1 < outSize; ++i) {
        if (i > 0 && ((len - i) % 3) == 0 && pos + 1 < outSize) {
            out[pos++] = ',';
        }
        out[pos++] = digits[i];
    }
    out[pos] = '\0';
}

struct NormHudRect {
    bool valid = false;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
};
static std::mutex g_cefHitboxMtx;
// 0..5 = Top-Right buttons (inv, anim, phone, menu, interact, settings), 6 = QB toggle, 7..13 = QB slots 0..6
static NormHudRect g_cefHitboxes[14];

static bool ShouldShowTopRightHud() {
    if (!g_stats.connected || !g_stats.spawned) return false;
    if (g_hideHudHeld || g_dialog.active || g_chatInputOpen || g_scoreboardOpen ||
        g_objEdit.active || g_classSelectActive || g_voiceMicHud.editMode ||
        SampPauseMenu::IsOpen() || gMobileMenu.IsActive() ||
        OmpCefHandshake::HasFocusedBrowser()) {
        return false;
    }
    return true;
}

static void LayoutTopRightHud(float sw, float sh, const char *cashStr) {
    // Match scriptfiles/cef/hud/style.css (.top-right-root & .top-right-cluster) 1:1
    // so invisible mobile touch hitboxes align pixel-for-pixel with CEF frosted-glass buttons.
    float s = 0.94f;
    float marginR = 22.0f;
    float marginT = 18.0f;
    if (sw >= 2200.0f) {
        s = 1.12f;
    } else if (sw <= 860.0f || sh <= 460.0f) {
        s = 0.64f;
        marginR = 10.0f;
        marginT = 8.0f;
    } else if (sw <= 1024.0f || sh <= 600.0f) {
        s = 0.74f;
        marginR = 14.0f;
        marginT = 12.0f;
    } else if (sw <= 1366.0f || sh <= 768.0f) {
        s = 0.84f;
    }
    g_topRightHud.scale = s;

    const float rowGap = 10.0f * s;

    // Row 1: Cash Pill (height: 44px)
    const float cashH = 44.0f * s;
    const float fontPx = 20.0f * s;
    ImFont *font = ImGui::GetFont();
    float textW = font ? font->CalcTextSizeA(fontPx, 1000.0f, 0.0f, cashStr).x : (strlen(cashStr) * 11.0f * s);
    float cashW = textW + 58.0f * s;
    if (cashW < 126.0f * s) cashW = 126.0f * s;
    g_topRightHud.cashW = cashW;
    g_topRightHud.cashH = cashH;
    g_topRightHud.cashX = sw - marginR - cashW;
    g_topRightHud.cashY = marginT;

    // Row 2: 4-Icon Dock Pill (height: 54px, padding: 0 12px, gap: 6px, btn: 44x44)
    const float dockH = 54.0f * s;
    const float btnW = 44.0f * s;
    const float btnGap = 6.0f * s;
    const float dockPadX = 12.0f * s;
    const float dockW = dockPadX * 2.0f + btnW * 4.0f + btnGap * 3.0f;
    g_topRightHud.dockW = dockW;
    g_topRightHud.dockH = dockH;
    g_topRightHud.dockX = sw - marginR - dockW;
    g_topRightHud.dockY = g_topRightHud.cashY + cashH + rowGap;

    for (int i = 0; i < 4; ++i) {
        TopRightBtn &b = g_topRightHud.btns[i];
        b.x = g_topRightHud.dockX + dockPadX + i * (btnW + btnGap);
        b.y = g_topRightHud.dockY + (dockH - btnW) * 0.5f;
        b.w = btnW;
        b.h = btnW;
    }

    // Row 3: Two action buttons (N pill + Settings circle) right-aligned with padding-right: 4px
    const float actH = 38.0f * s;
    const float gearW = 38.0f * s;
    const float nW = 46.0f * s;
    const float actGap = 10.0f * s;
    const float actY = g_topRightHud.dockY + dockH + rowGap;
    const float rightEdge = sw - marginR - 4.0f * s;

    // Button 5: Settings Gear (rightmost)
    g_topRightHud.btns[5].w = gearW;
    g_topRightHud.btns[5].h = actH;
    g_topRightHud.btns[5].x = rightEdge - gearW;
    g_topRightHud.btns[5].y = actY;

    // Button 4: N Interact (left of gear)
    g_topRightHud.btns[4].w = nW;
    g_topRightHud.btns[4].h = actH;
    g_topRightHud.btns[4].x = g_topRightHud.btns[5].x - actGap - nW;
    g_topRightHud.btns[4].y = actY;

    // Override with exact DPI-independent normalized rects reported by CEF hud/app.js when available
    {
        std::lock_guard<std::mutex> lk(g_cefHitboxMtx);
        for (int i = 0; i < 6; ++i) {
            const NormHudRect &nr = g_cefHitboxes[i];
            if (nr.valid && nr.x1 > nr.x0 && nr.y1 > nr.y0) {
                g_topRightHud.btns[i].x = nr.x0 * sw;
                g_topRightHud.btns[i].y = nr.y0 * sh;
                g_topRightHud.btns[i].w = (nr.x1 - nr.x0) * sw;
                g_topRightHud.btns[i].h = (nr.y1 - nr.y0) * sh;
            }
        }
    }
}

static void DrawGlassPill(ImDrawList *dl, float x, float y, float w, float h,
                          bool highlighted, ImU32 customBorder = 0) {
    float r = h * 0.5f;
    bool isCircle = (fabsf(w - h) < 1.5f);
    ImVec2 p0(x, y);
    ImVec2 p1(x + w, y + h);
    ImVec2 center(x + w * 0.5f, y + h * 0.5f);

    ImU32 shadowCol = IM_COL32(0, 0, 0, 68);
    ImU32 fillCol = highlighted ? IM_COL32(0, 148, 240, 142) : IM_COL32(14, 24, 38, 124);
    ImU32 topSheenCol = highlighted ? IM_COL32(140, 238, 255, 48) : IM_COL32(255, 255, 255, 34);
    ImU32 borderCol = customBorder != 0
                          ? customBorder
                          : (highlighted ? IM_COL32(72, 220, 255, 230) : IM_COL32(255, 255, 255, 102));

    if (isCircle) {
        // Razor-smooth true circle for circular glass buttons (e.g. Settings Gear)
        dl->AddCircleFilled(ImVec2(center.x, center.y + 2.5f), r + 0.5f, shadowCol, 36);
        dl->AddCircleFilled(center, r, fillCol, 36);
        // Subtle upper specular highlight inside circle
        dl->AddCircleFilled(ImVec2(center.x, center.y - r * 0.22f), r * 0.68f,
                            IM_COL32(255, 255, 255, highlighted ? 34 : 22), 28);
        dl->AddCircle(center, r, borderCol, 36, highlighted ? 1.75f : 1.25f);
        return;
    }

    // Outer soft drop shadow
    dl->AddRectFilled(ImVec2(x, y + 2.5f), ImVec2(x + w, y + h + 3.5f),
                      shadowCol, r, ImDrawCornerFlags_All);

    // Frosted dark-tinted liquid glass fill (matches CEF .glass-pill)
    dl->AddRectFilled(p0, p1, fillCol, r, ImDrawCornerFlags_All);

    // Subtle upper specular glass sheen (inset cleanly inside top half)
    float insetX = r * 0.28f;
    if (w > insetX * 2.0f + 4.0f) {
        dl->AddRectFilled(ImVec2(x + insetX, y + 1.5f),
                          ImVec2(x + w - insetX, y + h * 0.44f),
                          topSheenCol, r * 0.45f, ImDrawCornerFlags_Top);
    }

    // Crisp specular glass rim border with full pill rounding
    dl->AddRect(p0, p1, borderCol, r, ImDrawCornerFlags_All, highlighted ? 1.75f : 1.25f);
}

static void DrawIconBackpack(ImDrawList *dl, float cx, float cy, float sz, ImU32 col) {
    float u = sz / 24.0f;
    // Top handle
    dl->AddRect(ImVec2(cx - 3.2f * u, cy - 9.2f * u), ImVec2(cx + 3.2f * u, cy - 5.2f * u),
                col, 2.5f * u, ImDrawCornerFlags_All, 1.8f * u);
    // Main bag body
    dl->AddRectFilled(ImVec2(cx - 6.8f * u, cy - 6.2f * u), ImVec2(cx + 6.8f * u, cy + 8.5f * u),
                      col, 3.6f * u, ImDrawCornerFlags_All);
    // Side pouches
    dl->AddRectFilled(ImVec2(cx - 9.2f * u, cy - 0.5f * u), ImVec2(cx - 6.8f * u, cy + 6.5f * u),
                      col, 1.6f * u, ImDrawCornerFlags_All);
    dl->AddRectFilled(ImVec2(cx + 6.8f * u, cy - 0.5f * u), ImVec2(cx + 9.2f * u, cy + 6.5f * u),
                      col, 1.6f * u, ImDrawCornerFlags_All);
    // Front pocket cutout + zipper line
    dl->AddRect(ImVec2(cx - 4.4f * u, cy + 1.2f * u), ImVec2(cx + 4.4f * u, cy + 6.6f * u),
                IM_COL32(12, 22, 36, 185), 1.6f * u, ImDrawCornerFlags_All, 1.5f * u);
    dl->AddLine(ImVec2(cx - 3.6f * u, cy - 2.4f * u), ImVec2(cx + 3.6f * u, cy - 2.4f * u),
                IM_COL32(12, 22, 36, 190), 1.6f * u);
}

static void DrawIconEmote(ImDrawList *dl, float cx, float cy, float sz, ImU32 col) {
    float u = sz / 24.0f;
    // Head
    dl->AddCircleFilled(ImVec2(cx, cy - 6.6f * u), 2.3f * u, col, 14);
    // Torso
    dl->AddLine(ImVec2(cx, cy - 3.8f * u), ImVec2(cx, cy + 2.6f * u), col, 2.8f * u);
    // Raised celebrating arms
    dl->AddLine(ImVec2(cx, cy - 2.4f * u), ImVec2(cx - 5.2f * u, cy - 6.2f * u), col, 2.2f * u);
    dl->AddLine(ImVec2(cx, cy - 2.4f * u), ImVec2(cx + 5.2f * u, cy - 6.2f * u), col, 2.2f * u);
    // Jumping legs
    dl->AddLine(ImVec2(cx, cy + 2.4f * u), ImVec2(cx - 3.8f * u, cy + 8.2f * u), col, 2.3f * u);
    dl->AddLine(ImVec2(cx, cy + 2.4f * u), ImVec2(cx + 4.2f * u, cy + 7.2f * u), col, 2.3f * u);
    // Sparkle dots
    dl->AddCircleFilled(ImVec2(cx - 7.6f * u, cy + 0.5f * u), 1.2f * u, col, 8);
    dl->AddCircleFilled(ImVec2(cx + 7.6f * u, cy - 1.2f * u), 1.2f * u, col, 8);
}

static void DrawIconPhone(ImDrawList *dl, float cx, float cy, float sz, ImU32 col) {
    float u = sz / 24.0f;
    // Phone outline
    dl->AddRect(ImVec2(cx - 5.2f * u, cy - 9.0f * u), ImVec2(cx + 5.2f * u, cy + 9.0f * u),
                col, 2.4f * u, ImDrawCornerFlags_All, 1.9f * u);
    // Top speaker notch
    dl->AddLine(ImVec2(cx - 1.8f * u, cy - 6.6f * u), ImVec2(cx + 1.8f * u, cy - 6.6f * u),
                col, 1.4f * u);
    // Bottom home indicator
    dl->AddLine(ImVec2(cx - 2.0f * u, cy + 6.6f * u), ImVec2(cx + 2.0f * u, cy + 6.6f * u),
                col, 1.5f * u);
}

static void DrawIconMenuGrid(ImDrawList *dl, float cx, float cy, float sz, ImU32 col) {
    float u = sz / 24.0f;
    float r = 1.6f * u;
    // Top-Left square
    dl->AddRectFilled(ImVec2(cx - 7.8f * u, cy - 7.8f * u), ImVec2(cx - 1.2f * u, cy - 1.2f * u), col, r, ImDrawCornerFlags_All);
    // Bottom-Left square
    dl->AddRectFilled(ImVec2(cx - 7.8f * u, cy + 1.2f * u), ImVec2(cx - 1.2f * u, cy + 7.8f * u), col, r, ImDrawCornerFlags_All);
    // Bottom-Right square
    dl->AddRectFilled(ImVec2(cx + 1.2f * u, cy + 1.2f * u), ImVec2(cx + 7.8f * u, cy + 7.8f * u), col, r, ImDrawCornerFlags_All);
    // Top-Right rotated diamond
    float dcx = cx + 4.5f * u;
    float dcy = cy - 4.5f * u;
    float dr = 4.2f * u;
    ImVec2 diamond[4] = {
        ImVec2(dcx, dcy - dr),
        ImVec2(dcx + dr, dcy),
        ImVec2(dcx, dcy + dr),
        ImVec2(dcx - dr, dcy),
    };
    dl->AddConvexPolyFilled(diamond, 4, col);
}

static void DrawIconGear(ImDrawList *dl, float cx, float cy, float sz, ImU32 col) {
    float u = sz / 24.0f;
    const int teeth = 8;
    float rOuter = 8.4f * u;
    float rInner = 6.2f * u;
    for (int i = 0; i < teeth; ++i) {
        float ang = (float)i * (6.2831853f / (float)teeth);
        float tx = cx + cosf(ang) * rOuter;
        float ty = cy + sinf(ang) * rOuter;
        dl->AddCircleFilled(ImVec2(tx, ty), 2.0f * u, col, 10);
    }
    dl->AddCircleFilled(ImVec2(cx, cy), rInner, col, 20);
    dl->AddCircleFilled(ImVec2(cx, cy), 3.0f * u, IM_COL32(12, 22, 36, 220), 16);
}

static void DrawTopRightHud(float sw, float sh) {
    g_topRightHud.visible = ShouldShowTopRightHud();
    if (!g_topRightHud.visible) return;

    int32_t money = g_stats.money;
    if (g_topRightHud.moneyInit && money != g_topRightHud.lastMoney) {
        g_topRightHud.cashFlashDir = (money > g_topRightHud.lastMoney) ? 1 : -1;
        g_topRightHud.cashFlashTimer = 0.65f;
    }
    g_topRightHud.lastMoney = money;
    g_topRightHud.moneyInit = true;

    float dt = ImGui::GetIO().DeltaTime;
    if (g_topRightHud.cashFlashTimer > 0.0f) {
        g_topRightHud.cashFlashTimer -= dt;
        if (g_topRightHud.cashFlashTimer < 0.0f) g_topRightHud.cashFlashTimer = 0.0f;
    }

    char cashStr[32];
    FormatCommaMoney(money, cashStr, sizeof(cashStr));
    LayoutTopRightHud(sw, sh, cashStr);

    // When Aurora CEF is active, CEF renders the frosted-glass Top-Right HUD visuals
    // and ImGui acts purely as an invisible direct multi-touch hitbox layer.
    if (OmpCefHandshake::IsResourcesReady()) return;

    ImDrawList *dl = ImGui::GetForegroundDrawList();
    if (!dl) return;

    const float s = g_topRightHud.scale;
    ImFont *font = ImGui::GetFont();

    // --- Row 1: Cash Pill ---
    ImU32 cashBorder = 0;
    if (g_topRightHud.cashFlashTimer > 0.0f) {
        cashBorder = (g_topRightHud.cashFlashDir > 0)
                         ? IM_COL32(25, 255, 102, 215)
                         : IM_COL32(255, 49, 68, 215);
    }
    DrawGlassPill(dl, g_topRightHud.cashX, g_topRightHud.cashY,
                  g_topRightHud.cashW, g_topRightHud.cashH, false, cashBorder);

    // Emerald-green glowing '$'
    float dollarCx = g_topRightHud.cashX + 20.0f * s;
    float dollarCy = g_topRightHud.cashY + g_topRightHud.cashH * 0.5f;
    dl->AddCircleFilled(ImVec2(dollarCx, dollarCy), 13.0f * s, IM_COL32(25, 255, 102, 42), 18);
    dl->AddCircleFilled(ImVec2(dollarCx, dollarCy), 8.5f * s, IM_COL32(25, 255, 102, 58), 16);
    float cashFontPx = 19.5f * s;
    ImVec2 dSz = font ? font->CalcTextSizeA(cashFontPx, 200.0f, 0.0f, "$") : ImVec2(11.0f * s, cashFontPx);
    dl->AddText(font, cashFontPx, ImVec2(dollarCx - dSz.x * 0.5f, dollarCy - dSz.y * 0.5f),
                IM_COL32(25, 255, 102, 255), "$");

    // Bold white cash digits
    ImVec2 valSz = font ? font->CalcTextSizeA(cashFontPx, 400.0f, 0.0f, cashStr) : ImVec2(60.0f * s, cashFontPx);
    float valX = g_topRightHud.cashX + 37.0f * s;
    float valY = dollarCy - valSz.y * 0.5f;
    dl->AddText(font, cashFontPx, ImVec2(valX + 1.0f, valY + 1.5f), IM_COL32(0, 0, 0, 150), cashStr);
    dl->AddText(font, cashFontPx, ImVec2(valX, valY), IM_COL32(255, 255, 255, 255), cashStr);

    // --- Row 2: 4-Icon Quick Dock Pill ---
    DrawGlassPill(dl, g_topRightHud.dockX, g_topRightHud.dockY,
                  g_topRightHud.dockW, g_topRightHud.dockH, false);

    for (int i = 0; i < 4; ++i) {
        const TopRightBtn &b = g_topRightHud.btns[i];
        float cx = b.x + b.w * 0.5f;
        float cy = b.y + b.h * 0.5f;
        if (b.pressed) {
            dl->AddCircleFilled(ImVec2(cx, cy), b.w * 0.46f, IM_COL32(0, 162, 255, 115), 24);
            dl->AddCircle(ImVec2(cx, cy), b.w * 0.46f, IM_COL32(72, 220, 255, 210), 24, 1.4f);
        }
        float iconSz = 23.0f * s * (b.pressed ? 0.92f : 1.0f);
        ImU32 iconCol = b.pressed ? IM_COL32(180, 245, 255, 255) : IM_COL32(255, 255, 255, 245);
        switch (i) {
            case 0: DrawIconBackpack(dl, cx, cy, iconSz, iconCol); break;
            case 1: DrawIconEmote(dl, cx, cy, iconSz, iconCol); break;
            case 2: DrawIconPhone(dl, cx, cy, iconSz, iconCol); break;
            case 3: DrawIconMenuGrid(dl, cx, cy, iconSz, iconCol); break;
        }
    }

    // --- Row 3: N Button + Gear Settings Button ---
    {
        const TopRightBtn &bn = g_topRightHud.btns[4];
        DrawGlassPill(dl, bn.x, bn.y, bn.w, bn.h, bn.pressed);
        float nFontPx = 17.5f * s;
        ImVec2 nSz = font ? font->CalcTextSizeA(nFontPx, 100.0f, 0.0f, "N") : ImVec2(12.0f * s, nFontPx);
        float nx = bn.x + (bn.w - nSz.x) * 0.5f;
        float ny = bn.y + (bn.h - nSz.y) * 0.5f;
        dl->AddText(font, nFontPx, ImVec2(nx + 1.0f, ny + 1.0f), IM_COL32(0, 0, 0, 150), "N");
        dl->AddText(font, nFontPx, ImVec2(nx, ny), IM_COL32(255, 255, 255, 255), "N");
    }
    {
        const TopRightBtn &bg = g_topRightHud.btns[5];
        DrawGlassPill(dl, bg.x, bg.y, bg.w, bg.h, bg.pressed);
        float gcx = bg.x + bg.w * 0.5f;
        float gcy = bg.y + bg.h * 0.5f;
        DrawIconGear(dl, gcx, gcy, 19.0f * s * (bg.pressed ? 0.92f : 1.0f),
                     IM_COL32(255, 255, 255, 245));
    }
}

static bool HandleTopRightHudTouch(int actionType, int pointerId, int x, int y) {
    // Always release owned pointers on UP / CANCEL even if a modal opened mid-press
    if (actionType == 1 || actionType == 4) {
        for (int i = 0; i < 6; ++i) {
            TopRightBtn &b = g_topRightHud.btns[i];
            if (b.activePointer == pointerId) {
                b.activePointer = -1;
                b.pressed = false;
                if (i == 4) {
                    samp::OnRawKey('N', false);
                }
                return true;
            }
        }
        return false;
    }

    // Keep consuming MOVE events for an already-captured button pointer
    if (actionType == 3) {
        for (int i = 0; i < 6; ++i) {
            if (g_topRightHud.btns[i].activePointer == pointerId) {
                return true;
            }
        }
        return false;
    }

    if (!g_topRightHud.visible || g_screenW <= 0 || g_screenH <= 0) return false;

    // DOWN: hit-test the 6 buttons with +6px touch slop
    if (actionType == 2) {
        float fx = (float)x;
        float fy = (float)y;
        const float slop = 6.0f;
        for (int i = 0; i < 6; ++i) {
            TopRightBtn &b = g_topRightHud.btns[i];
            if (fx >= b.x - slop && fx <= b.x + b.w + slop &&
                fy >= b.y - slop && fy <= b.y + b.h + slop) {
                if (i == 4) {
                    // Holdable N interact key
                    b.activePointer = pointerId;
                    b.pressed = true;
                    samp::OnRawKey('N', true);
                } else {
                    // Commandless direct KCP CEF events (HUD_BROWSER_ID = 1100)
                    b.activePointer = -1;
                    b.pressed = false;
                    if (i == 0) OmpCefHandshake::SendClientEventJson(1100, "hud:quickAction", "[\"inventory\"]");
                    else if (i == 1) OmpCefHandshake::SendClientEventJson(1100, "hud:quickAction", "[\"animations\"]");
                    else if (i == 2) OmpCefHandshake::SendClientEventJson(1100, "hud:quickAction", "[\"phone\"]");
                    else if (i == 3) OmpCefHandshake::SendClientEventJson(1100, "hud:quickAction", "[\"menu\"]");
                    else if (i == 5) SampPauseMenu::Open();
                }
                return true;
            }
        }
    }
    return false;
}

// ============================================================================
// Bottom-Center 7-Slot Quickbar HUD (Cross-Platform ImGui / RenderWare)
// Receives live slots & state from server `hud:qbSlot` / `hud:qbState` events.
// Direct multi-touch passthrough: tap slots 1..7 or H toggle while walking!
// ============================================================================
struct QuickbarSlotData {
    char name[48] = {};
    int modelId = 0;
    int qty = 0;
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    bool pressed = false;
    int activePointer = -1;
};

struct QuickbarHudState {
    std::mutex mtx;
    bool serverVisible = false;
    bool expanded = true;
    int activeSlot = -1;
    bool renderVisible = false;
    float scale = 1.0f;
    // Toggle pill rect ("H  QUICKBAR")
    float togX = 0.0f, togY = 0.0f, togW = 0.0f, togH = 0.0f;
    bool togPressed = false;
    int togPointer = -1;
    // Dock container rect
    float dockX = 0.0f, dockY = 0.0f, dockW = 0.0f, dockH = 0.0f;
    QuickbarSlotData slots[7];
};
static QuickbarHudState g_quickbarHud;

static bool StrContainsCI(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return false;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; ++p) {
        size_t i = 0;
        while (i < nlen && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            ++i;
        }
        if (i == nlen) return true;
    }
    return false;
}

static void DrawQuickbarItemIcon(ImDrawList *dl, const char *name, float cx, float cy, float sz, ImU32 col) {
    float u = sz / 24.0f;
    if (StrContainsCI(name, "phone")) {
        DrawIconPhone(dl, cx, cy, sz, col);
        return;
    }
    if (StrContainsCI(name, "backpack")) {
        DrawIconBackpack(dl, cx, cy, sz, col);
        return;
    }
    if (StrContainsCI(name, "first aid") || StrContainsCI(name, "med") || StrContainsCI(name, "bandag")) {
        // Medkit cross
        dl->AddRectFilled(ImVec2(cx - 8.5f * u, cy - 6.5f * u), ImVec2(cx + 8.5f * u, cy + 7.5f * u),
                          IM_COL32(255, 49, 68, 220), 2.5f * u);
        dl->AddRectFilled(ImVec2(cx - 4.2f * u, cy - 1.3f * u), ImVec2(cx + 4.2f * u, cy + 2.3f * u),
                          IM_COL32(255, 255, 255, 255), 0.8f * u);
        dl->AddRectFilled(ImVec2(cx - 1.8f * u, cy - 3.7f * u), ImVec2(cx + 1.8f * u, cy + 4.7f * u),
                          IM_COL32(255, 255, 255, 255), 0.8f * u);
        return;
    }
    if (StrContainsCI(name, "water") || StrContainsCI(name, "soda") || StrContainsCI(name, "bottle")) {
        // Water / drink bottle
        dl->AddRectFilled(ImVec2(cx - 2.4f * u, cy - 9.5f * u), ImVec2(cx + 2.4f * u, cy - 6.2f * u),
                          IM_COL32(72, 220, 255, 240), 1.0f * u);
        dl->AddRectFilled(ImVec2(cx - 4.6f * u, cy - 6.2f * u), ImVec2(cx + 4.6f * u, cy + 9.0f * u),
                          IM_COL32(0, 162, 255, 210), 2.5f * u);
        dl->AddRect(ImVec2(cx - 4.6f * u, cy - 6.2f * u), ImVec2(cx + 4.6f * u, cy + 9.0f * u),
                    IM_COL32(180, 240, 255, 230), 2.5f * u, ImDrawCornerFlags_All, 1.3f * u);
        return;
    }
    if (StrContainsCI(name, "pizza") || StrContainsCI(name, "burger") || StrContainsCI(name, "chicken") ||
        StrContainsCI(name, "food")) {
        // Food burger/meal icon
        ImU32 bun = IM_COL32(255, 190, 72, 240);
        dl->AddRectFilled(ImVec2(cx - 7.8f * u, cy - 6.2f * u), ImVec2(cx + 7.8f * u, cy - 1.0f * u), bun, 4.0f * u);
        dl->AddRectFilled(ImVec2(cx - 8.2f * u, cy - 0.5f * u), ImVec2(cx + 8.2f * u, cy + 2.6f * u),
                          IM_COL32(160, 82, 45, 245), 1.4f * u);
        dl->AddRectFilled(ImVec2(cx - 7.4f * u, cy + 3.2f * u), ImVec2(cx + 7.4f * u, cy + 6.8f * u), bun, 2.5f * u);
        return;
    }
    if (StrContainsCI(name, "ak") || StrContainsCI(name, "m4") || StrContainsCI(name, "rifle") ||
        StrContainsCI(name, "sniper") || StrContainsCI(name, "shotgun") || StrContainsCI(name, "mp5") ||
        StrContainsCI(name, "smg") || StrContainsCI(name, "tec")) {
        // Rifle silhouette
        dl->AddLine(ImVec2(cx - 9.0f * u, cy + 3.2f * u), ImVec2(cx + 9.2f * u, cy - 4.2f * u), col, 3.0f * u);
        dl->AddLine(ImVec2(cx - 2.0f * u, cy + 0.5f * u), ImVec2(cx - 0.2f * u, cy + 6.8f * u), col, 2.4f * u);
        dl->AddLine(ImVec2(cx - 5.5f * u, cy + 2.2f * u), ImVec2(cx - 6.8f * u, cy + 6.5f * u), col, 2.2f * u);
        return;
    }
    if (StrContainsCI(name, "eagle") || StrContainsCI(name, "colt") || StrContainsCI(name, "pistol") ||
        StrContainsCI(name, "deagle")) {
        // Pistol silhouette
        dl->AddRectFilled(ImVec2(cx - 6.8f * u, cy - 4.8f * u), ImVec2(cx + 7.8f * u, cy - 0.2f * u), col, 1.4f * u);
        ImVec2 grip[4] = {
            ImVec2(cx - 6.0f * u, cy - 0.5f * u),
            ImVec2(cx - 1.4f * u, cy - 0.5f * u),
            ImVec2(cx - 3.4f * u, cy + 7.6f * u),
            ImVec2(cx - 7.8f * u, cy + 7.6f * u),
        };
        dl->AddConvexPolyFilled(grip, 4, col);
        return;
    }
    if (StrContainsCI(name, "knife") || StrContainsCI(name, "katana") || StrContainsCI(name, "bat") ||
        StrContainsCI(name, "club") || StrContainsCI(name, "shovel")) {
        // Melee blade
        dl->AddLine(ImVec2(cx - 6.8f * u, cy + 6.8f * u), ImVec2(cx + 7.4f * u, cy - 7.4f * u), col, 2.6f * u);
        dl->AddLine(ImVec2(cx - 4.8f * u, cy + 1.4f * u), ImVec2(cx - 1.4f * u, cy + 4.8f * u),
                    IM_COL32(72, 220, 255, 235), 2.0f * u);
        return;
    }
    // Generic sleek sky-blue item cube
    dl->AddQuad(ImVec2(cx, cy - 8.2f * u), ImVec2(cx + 7.5f * u, cy - 3.8f * u),
                ImVec2(cx, cy + 0.6f * u), ImVec2(cx - 7.5f * u, cy - 3.8f * u), col, 1.6f * u);
    dl->AddLine(ImVec2(cx - 7.5f * u, cy - 3.8f * u), ImVec2(cx - 7.5f * u, cy + 4.6f * u), col, 1.6f * u);
    dl->AddLine(ImVec2(cx + 7.5f * u, cy - 3.8f * u), ImVec2(cx + 7.5f * u, cy + 4.6f * u), col, 1.6f * u);
    dl->AddLine(ImVec2(cx, cy + 0.6f * u), ImVec2(cx, cy + 8.6f * u), col, 1.6f * u);
    dl->AddLine(ImVec2(cx - 7.5f * u, cy + 4.6f * u), ImVec2(cx, cy + 8.6f * u), col, 1.6f * u);
    dl->AddLine(ImVec2(cx + 7.5f * u, cy + 4.6f * u), ImVec2(cx, cy + 8.6f * u), col, 1.6f * u);
}

static bool ShouldShowQuickbarHud(bool serverVisible) {
    if (!serverVisible) return false;
    if (!g_stats.connected || !g_stats.spawned) return false;
    if (g_hideHudHeld || g_dialog.active || g_chatInputOpen || g_scoreboardOpen ||
        g_objEdit.active || g_classSelectActive || g_voiceMicHud.editMode ||
        SampPauseMenu::IsOpen() || gMobileMenu.IsActive() ||
        OmpCefHandshake::HasFocusedBrowser()) {
        return false;
    }
    return true;
}

static void LayoutQuickbarHud(float sw, float sh, bool expanded) {
    // Match scriptfiles/cef/hud/style.css (.quickbar-root & .quickbar-cluster) 1:1
    float s = 0.94f;
    float marginB = 18.0f;
    if (sw >= 2200.0f) {
        s = 1.12f;
    } else if (sw <= 860.0f || sh <= 460.0f) {
        s = 0.64f;
        marginB = 8.0f;
    } else if (sw <= 1024.0f || sh <= 600.0f) {
        s = 0.74f;
        marginB = 10.0f;
    } else if (sw <= 1366.0f || sh <= 768.0f) {
        s = 0.84f;
    }
    g_quickbarHud.scale = s;

    const float slotSz = 60.0f * s;
    const float slotGap = 6.0f * s;
    const float dockPadX = 8.0f * s;
    const float dockPadY = 7.0f * s;
    const float dockW = dockPadX * 2.0f + slotSz * 7.0f + slotGap * 6.0f;
    const float dockH = dockPadY * 2.0f + slotSz;

    g_quickbarHud.dockW = dockW;
    g_quickbarHud.dockH = dockH;
    g_quickbarHud.dockX = (sw - dockW) * 0.5f;
    g_quickbarHud.dockY = sh - marginB - dockH;

    for (int i = 0; i < 7; ++i) {
        QuickbarSlotData &sl = g_quickbarHud.slots[i];
        sl.x = g_quickbarHud.dockX + dockPadX + i * (slotSz + slotGap);
        sl.y = g_quickbarHud.dockY + dockPadY;
        sl.w = slotSz;
        sl.h = slotSz;
    }

    const float togW = 108.0f * s;
    const float togH = 24.0f * s;
    g_quickbarHud.togW = togW;
    g_quickbarHud.togH = togH;
    g_quickbarHud.togX = (sw - togW) * 0.5f;
    g_quickbarHud.togY = expanded ? (g_quickbarHud.dockY - 6.0f * s - togH) : (sh - marginB - togH);

    // Override with exact DPI-independent normalized rects reported by CEF hud/app.js when available
    {
        std::lock_guard<std::mutex> lk(g_cefHitboxMtx);
        const NormHudRect &tr = g_cefHitboxes[6];
        if (tr.valid && tr.x1 > tr.x0 && tr.y1 > tr.y0) {
            g_quickbarHud.togX = tr.x0 * sw;
            g_quickbarHud.togY = tr.y0 * sh;
            g_quickbarHud.togW = (tr.x1 - tr.x0) * sw;
            g_quickbarHud.togH = (tr.y1 - tr.y0) * sh;
        }
        for (int i = 0; i < 7; ++i) {
            const NormHudRect &sr = g_cefHitboxes[7 + i];
            if (sr.valid && sr.x1 > sr.x0 && sr.y1 > sr.y0) {
                g_quickbarHud.slots[i].x = sr.x0 * sw;
                g_quickbarHud.slots[i].y = sr.y0 * sh;
                g_quickbarHud.slots[i].w = (sr.x1 - sr.x0) * sw;
                g_quickbarHud.slots[i].h = (sr.y1 - sr.y0) * sh;
            }
        }
    }
}

static void DrawQuickbarHud(float sw, float sh) {
    bool serverVis = false;
    bool expanded = true;
    int activeSlot = -1;
    char slotNames[7][48] = {};
    int slotQtys[7] = {};
    {
        std::lock_guard<std::mutex> lk(g_quickbarHud.mtx);
        serverVis = g_quickbarHud.serverVisible;
        expanded = g_quickbarHud.expanded;
        activeSlot = g_quickbarHud.activeSlot;
        for (int i = 0; i < 7; ++i) {
            strncpy(slotNames[i], g_quickbarHud.slots[i].name, sizeof(slotNames[i]) - 1);
            slotQtys[i] = g_quickbarHud.slots[i].qty;
        }
    }

    bool vis = ShouldShowQuickbarHud(serverVis);
    g_quickbarHud.renderVisible = vis;
    if (!vis) return;

    LayoutQuickbarHud(sw, sh, expanded);

    // When Aurora CEF is active, CEF renders the Sky Blue Dark Glass Quickbar visuals
    // and ImGui acts purely as an invisible direct multi-touch hitbox layer.
    if (OmpCefHandshake::IsResourcesReady()) return;

    ImDrawList *dl = ImGui::GetForegroundDrawList();
    if (!dl) return;

    const float s = g_quickbarHud.scale;
    ImFont *font = ImGui::GetFont();

    // --- Toggle Pill ("H  QUICKBAR" + vector chevron) ---
    {
        float togR = g_quickbarHud.togH * 0.5f;
        ImVec2 tp0(g_quickbarHud.togX, g_quickbarHud.togY);
        ImVec2 tp1(g_quickbarHud.togX + g_quickbarHud.togW, g_quickbarHud.togY + g_quickbarHud.togH);
        dl->AddRectFilled(ImVec2(tp0.x, tp0.y + 2.0f), ImVec2(tp1.x, tp1.y + 3.0f),
                          IM_COL32(0, 0, 0, 80), togR, ImDrawCornerFlags_All);
        dl->AddRectFilled(tp0, tp1,
                          g_quickbarHud.togPressed ? IM_COL32(0, 140, 230, 175) : IM_COL32(10, 15, 24, 224),
                          togR, ImDrawCornerFlags_All);
        dl->AddRect(tp0, tp1,
                    g_quickbarHud.togPressed ? IM_COL32(72, 220, 255, 245) : IM_COL32(72, 220, 255, 96),
                    togR, ImDrawCornerFlags_All, 1.2f);

        float tx = g_quickbarHud.togX + 9.0f * s;
        float tcy = g_quickbarHud.togY + g_quickbarHud.togH * 0.5f;
        float keySz = 15.0f * s;
        dl->AddRectFilled(ImVec2(tx, tcy - keySz * 0.5f), ImVec2(tx + keySz, tcy + keySz * 0.5f),
                          IM_COL32(0, 162, 255, 88), 4.0f * s, ImDrawCornerFlags_All);
        dl->AddRect(ImVec2(tx, tcy - keySz * 0.5f), ImVec2(tx + keySz, tcy + keySz * 0.5f),
                    IM_COL32(72, 220, 255, 195), 4.0f * s, ImDrawCornerFlags_All, 1.0f);
        float kFont = 10.0f * s;
        ImVec2 hSz = font ? font->CalcTextSizeA(kFont, 50.0f, 0.0f, "H") : ImVec2(7.0f * s, kFont);
        dl->AddText(font, kFont, ImVec2(tx + (keySz - hSz.x) * 0.5f, tcy - hSz.y * 0.5f),
                    IM_COL32(72, 220, 255, 255), "H");

        float lFont = 10.2f * s;
        const char *lbl = "QUICKBAR";
        ImVec2 lSz = font ? font->CalcTextSizeA(lFont, 120.0f, 0.0f, lbl) : ImVec2(54.0f * s, lFont);
        float lx = tx + keySz + 6.0f * s;
        dl->AddText(font, lFont, ImVec2(lx, tcy - lSz.y * 0.5f),
                    IM_COL32(235, 246, 255, 235), lbl);

        // Crisp vector chevron instead of ASCII 'v' / '^'
        float chX = lx + lSz.x + 7.5f * s;
        float chW = 3.2f * s;
        float chH = 2.0f * s;
        ImU32 chCol = IM_COL32(72, 220, 255, 220);
        if (expanded) {
            dl->AddLine(ImVec2(chX - chW, tcy - chH), ImVec2(chX, tcy + chH), chCol, 1.5f * s);
            dl->AddLine(ImVec2(chX, tcy + chH), ImVec2(chX + chW, tcy - chH), chCol, 1.5f * s);
        } else {
            dl->AddLine(ImVec2(chX - chW, tcy + chH), ImVec2(chX, tcy - chH), chCol, 1.5f * s);
            dl->AddLine(ImVec2(chX, tcy - chH), ImVec2(chX + chW, tcy + chH), chCol, 1.5f * s);
        }
    }

    if (!expanded) return;

    // --- 7-Slot Sky Blue Dark Glass Dock (matches CEF .quickbar-dock 1:1) ---
    float dockR = 13.0f * s;
    ImVec2 dp0(g_quickbarHud.dockX, g_quickbarHud.dockY);
    ImVec2 dp1(g_quickbarHud.dockX + g_quickbarHud.dockW, g_quickbarHud.dockY + g_quickbarHud.dockH);
    dl->AddRectFilled(ImVec2(dp0.x, dp0.y + 3.0f), ImVec2(dp1.x, dp1.y + 4.5f),
                      IM_COL32(0, 0, 0, 105), dockR, ImDrawCornerFlags_All);
    dl->AddRectFilled(dp0, dp1, IM_COL32(10, 15, 24, 224), dockR, ImDrawCornerFlags_All);
    // Subtle cyan top accent hairline inside dock
    dl->AddLine(ImVec2(dp0.x + dockR, dp0.y + 1.0f), ImVec2(dp1.x - dockR, dp0.y + 1.0f),
                IM_COL32(72, 220, 255, 64), 1.0f);
    dl->AddRect(dp0, dp1, IM_COL32(72, 220, 255, 86), dockR, ImDrawCornerFlags_All, 1.25f);

    for (int i = 0; i < 7; ++i) {
        const QuickbarSlotData &sl = g_quickbarHud.slots[i];
        bool hasItem = (slotNames[i][0] != '\0' && slotQtys[i] > 0);
        bool isActive = (hasItem && activeSlot == i);
        float sr = 9.5f * s;
        ImVec2 sp0(sl.x, sl.y);
        ImVec2 sp1(sl.x + sl.w, sl.y + sl.h);

        ImU32 bgCol = isActive ? IM_COL32(0, 130, 220, 118)
                               : (sl.pressed ? IM_COL32(0, 162, 255, 90)
                                             : (hasItem ? IM_COL32(6, 10, 17, 215) : IM_COL32(6, 10, 17, 155)));
        ImU32 bdCol = isActive ? IM_COL32(72, 220, 255, 240)
                               : (sl.pressed ? IM_COL32(72, 220, 255, 200)
                                             : (hasItem ? IM_COL32(255, 255, 255, 40) : IM_COL32(255, 255, 255, 24)));
        dl->AddRectFilled(sp0, sp1, bgCol, sr, ImDrawCornerFlags_All);
        dl->AddRect(sp0, sp1, bdCol, sr, ImDrawCornerFlags_All, isActive ? 1.6f : 1.05f);

        // Keycap badge (1..7)
        float kbSz = 15.0f * s;
        ImVec2 kb0(sl.x + 4.0f * s, sl.y + 4.0f * s);
        ImVec2 kb1(kb0.x + kbSz, kb0.y + kbSz);
        dl->AddRectFilled(kb0, kb1, isActive ? IM_COL32(0, 162, 255, 235) : IM_COL32(10, 15, 24, 220),
                          4.0f * s, ImDrawCornerFlags_All);
        dl->AddRect(kb0, kb1, isActive ? IM_COL32(72, 220, 255, 255) : IM_COL32(255, 255, 255, 38),
                    4.0f * s, ImDrawCornerFlags_All, 1.0f);
        char keyStr[4];
        snprintf(keyStr, sizeof(keyStr), "%d", i + 1);
        float kPx = 10.0f * s;
        ImVec2 kSz = font ? font->CalcTextSizeA(kPx, 30.0f, 0.0f, keyStr) : ImVec2(6.0f * s, kPx);
        dl->AddText(font, kPx, ImVec2(kb0.x + (kbSz - kSz.x) * 0.5f, kb0.y + (kbSz - kSz.y) * 0.5f),
                    isActive ? IM_COL32(255, 255, 255, 255) : IM_COL32(210, 232, 255, 195), keyStr);

        if (hasItem) {
            // Quantity badge (top-right when qty > 1)
            if (slotQtys[i] > 1) {
                char qStr[16];
                snprintf(qStr, sizeof(qStr), "x%d", slotQtys[i]);
                float qPx = 10.0f * s;
                ImVec2 qSz = font ? font->CalcTextSizeA(qPx, 50.0f, 0.0f, qStr) : ImVec2(14.0f * s, qPx);
                dl->AddText(font, qPx, ImVec2(sl.x + sl.w - qSz.x - 4.0f * s, sl.y + 3.5f * s),
                            IM_COL32(72, 220, 255, 255), qStr);
            }

            // Center vector icon
            float icx = sl.x + sl.w * 0.5f;
            float icy = sl.y + sl.h * 0.46f;
            DrawQuickbarItemIcon(dl, slotNames[i], icx, icy, 24.0f * s * (sl.pressed ? 0.92f : 1.0f),
                                 isActive ? IM_COL32(190, 246, 255, 255) : IM_COL32(240, 248, 255, 240));

            // Truncated item label at bottom
            char shortName[12];
            strncpy(shortName, slotNames[i], 10);
            shortName[10] = '\0';
            float nPx = 9.2f * s;
            ImVec2 nSz = font ? font->CalcTextSizeA(nPx, sl.w - 4.0f * s, 0.0f, shortName) : ImVec2(32.0f * s, nPx);
            float nx = sl.x + (sl.w - nSz.x) * 0.5f;
            if (nx < sl.x + 2.0f * s) nx = sl.x + 2.0f * s;
            float ny = sl.y + sl.h - nSz.y - 3.0f * s;
            dl->AddText(font, nPx, ImVec2(nx, ny), IM_COL32(235, 246, 255, 225), shortName);
        }
    }
}

static bool HandleQuickbarTouch(int actionType, int pointerId, int x, int y) {
    if (actionType == 1 || actionType == 4) {
        if (g_quickbarHud.togPointer == pointerId) {
            g_quickbarHud.togPointer = -1;
            g_quickbarHud.togPressed = false;
            return true;
        }
        for (int i = 0; i < 7; ++i) {
            if (g_quickbarHud.slots[i].activePointer == pointerId) {
                g_quickbarHud.slots[i].activePointer = -1;
                g_quickbarHud.slots[i].pressed = false;
                return true;
            }
        }
        return false;
    }

    if (actionType == 3) {
        if (g_quickbarHud.togPointer == pointerId) return true;
        for (int i = 0; i < 7; ++i) {
            if (g_quickbarHud.slots[i].activePointer == pointerId) return true;
        }
        return false;
    }

    if (!g_quickbarHud.renderVisible || g_screenW <= 0 || g_screenH <= 0) return false;

    if (actionType == 2) {
        float fx = (float)x;
        float fy = (float)y;
        const float slop = 6.0f;

        // Toggle pill hit-test
        if (fx >= g_quickbarHud.togX - slop && fx <= g_quickbarHud.togX + g_quickbarHud.togW + slop &&
            fy >= g_quickbarHud.togY - slop && fy <= g_quickbarHud.togY + g_quickbarHud.togH + slop) {
            g_quickbarHud.togPointer = pointerId;
            g_quickbarHud.togPressed = true;
            {
                std::lock_guard<std::mutex> lk(g_quickbarHud.mtx);
                g_quickbarHud.expanded = !g_quickbarHud.expanded;
            }
            OmpCefHandshake::SendClientEventJson(1100, "hud:qbToggle", "[]");
            return true;
        }

        bool expanded = false;
        {
            std::lock_guard<std::mutex> lk(g_quickbarHud.mtx);
            expanded = g_quickbarHud.expanded;
        }
        if (!expanded) return false;

        // 7 slots hit-test
        for (int i = 0; i < 7; ++i) {
            QuickbarSlotData &sl = g_quickbarHud.slots[i];
            if (fx >= sl.x - 2.0f && fx <= sl.x + sl.w + 2.0f &&
                fy >= sl.y - slop && fy <= sl.y + sl.h + slop) {
                bool hasItem = false;
                {
                    std::lock_guard<std::mutex> lk(g_quickbarHud.mtx);
                    hasItem = (sl.name[0] != '\0' && sl.qty > 0);
                }
                sl.activePointer = pointerId;
                sl.pressed = true;
                if (hasItem) {
                    char jsonArgs[16];
                    snprintf(jsonArgs, sizeof(jsonArgs), "[%d]", i);
                    OmpCefHandshake::SendClientEventJson(1100, "hud:qbUse", jsonArgs);
                } else {
                    OmpCefHandshake::SendClientEventJson(1100, "hud:quickAction", "[\"quickbar\"]");
                }
                return true;
            }
        }
    }
    return false;
}

// --- Chat / Command History (PC Up/Down arrows + Mobile Prev/Next buttons) ---
static constexpr int kMaxChatHistory = 32;
static char g_chatHistory[kMaxChatHistory][256] = {};
static int g_chatHistoryCount = 0;
static int g_chatHistoryIdx = -1; // -1 = typing fresh/draft, 0 = most recent, 1 = 2nd most recent, ...
static char g_chatDraftBuf[256] = {};
static bool g_chatMoveCursorEnd = false;
static bool g_chatSubmitFromKey = false;

static void PushChatHistory(const char *msg) {
    if (!msg || !msg[0]) return;
    if (g_chatHistoryCount > 0 && strcmp(g_chatHistory[0], msg) == 0) {
        g_chatHistoryIdx = -1;
        g_chatDraftBuf[0] = '\0';
        return;
    }
    int shiftMax = (g_chatHistoryCount < kMaxChatHistory) ? g_chatHistoryCount : (kMaxChatHistory - 1);
    for (int i = shiftMax; i > 0; --i) {
        memcpy(g_chatHistory[i], g_chatHistory[i - 1], sizeof(g_chatHistory[0]));
    }
    strncpy(g_chatHistory[0], msg, sizeof(g_chatHistory[0]) - 1);
    g_chatHistory[0][sizeof(g_chatHistory[0]) - 1] = '\0';
    if (g_chatHistoryCount < kMaxChatHistory) g_chatHistoryCount++;
    g_chatHistoryIdx = -1;
    g_chatDraftBuf[0] = '\0';
}

static void StepChatHistory(int dir) {
    // dir = +1 (Up / Prev -> older), dir = -1 (Down / Next -> newer / draft)
    if (g_chatHistoryCount <= 0) return;
    if (dir > 0) {
        if (g_chatHistoryIdx == -1) {
            strncpy(g_chatDraftBuf, g_chatInputBuf, sizeof(g_chatDraftBuf) - 1);
            g_chatDraftBuf[sizeof(g_chatDraftBuf) - 1] = '\0';
            g_chatHistoryIdx = 0;
        } else if (g_chatHistoryIdx + 1 < g_chatHistoryCount) {
            g_chatHistoryIdx++;
        }
        strncpy(g_chatInputBuf, g_chatHistory[g_chatHistoryIdx], sizeof(g_chatInputBuf) - 1);
        g_chatInputBuf[sizeof(g_chatInputBuf) - 1] = '\0';
        g_chatMoveCursorEnd = true;
    } else if (dir < 0 && g_chatHistoryIdx >= 0) {
        g_chatHistoryIdx--;
        if (g_chatHistoryIdx < 0) {
            strncpy(g_chatInputBuf, g_chatDraftBuf, sizeof(g_chatInputBuf) - 1);
            g_chatInputBuf[sizeof(g_chatInputBuf) - 1] = '\0';
        } else {
            strncpy(g_chatInputBuf, g_chatHistory[g_chatHistoryIdx], sizeof(g_chatInputBuf) - 1);
            g_chatInputBuf[sizeof(g_chatInputBuf) - 1] = '\0';
        }
        g_chatMoveCursorEnd = true;
    }
}

static void DrawChatWindow(float sw, float sh) {
    const bool cefActive = OmpCefHandshake::IsResourcesReady();
    // When Aurora CEF UI is active, hide fallback ImGui chat unless chat/CMD input is open
    if (cefActive && !g_chatInputOpen) {
        return;
    }
    if ((g_chatVisMode == 2 || g_hideHudHeld) && !g_chatInputOpen) {
        return;
    }

    // Compact, sleek single-row CMD/Chat input bar fitted directly underneath the CEF chat
    // (no duplicate ImGui chat history overlapping CEF chat, and stays above mobile soft keyboard).
    if (cefActive && g_chatInputOpen) {
#if defined(__ANDROID__) || defined(__APPLE__)
        float barX = sw * 0.026f;
        if (barX < 18.0f) barX = 18.0f;
        if (barX > 52.0f) barX = 52.0f;
        float barY = sh * 0.28f;
        if (barY < 155.0f) barY = 155.0f;
        if (barY > 270.0f) barY = 270.0f;
        float barW = sw * 0.48f;
        if (barW < 340.0f) barW = 340.0f;
        if (barW > 580.0f) barW = 580.0f;
        if (barW > sw - barX * 2.0f) barW = sw - barX * 2.0f;
#else
        float barX = 14.0f;
        float barY = sh * 0.27f;
        if (barY < 175.0f) barY = 175.0f;
        if (barY > 300.0f) barY = 300.0f;
        float barW = sw * 0.36f;
        if (barW < 340.0f) barW = 340.0f;
        if (barW > 520.0f) barW = 520.0f;
#endif
        ImGui::SetNextWindowPos(ImVec2(barX, barY), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(barW, 0.0f), ImGuiCond_Always);

        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.07f, 0.09f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 0.16f));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.11f, 0.12f, 0.16f, 0.95f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.14f, 0.16f, 0.20f, 0.98f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.16f, 0.18f, 0.24f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 7.0f));

        ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize;

        if (ImGui::Begin("##SampCefCmdBar", nullptr, flags)) {
            if (g_chatInputFocusNext) {
                ImGui::SetKeyboardFocusHere();
                g_chatInputFocusNext = false;
                g_chatHistoryIdx = -1;
                g_chatDraftBuf[0] = '\0';
                g_chatMoveCursorEnd = (g_chatInputBuf[0] != '\0');
            }
            auto cursorEndCb = [](ImGuiInputTextCallbackData *data) -> int {
                if (g_chatMoveCursorEnd) {
                    int len = (int)strlen(g_chatInputBuf);
                    if (data->BufTextLen != len || memcmp(data->Buf, g_chatInputBuf, (size_t)len) != 0) {
                        data->DeleteChars(0, data->BufTextLen);
                        data->InsertChars(0, g_chatInputBuf);
                    }
                    data->CursorPos = data->BufTextLen;
                    data->SelectionStart = data->BufTextLen;
                    data->SelectionEnd = data->BufTextLen;
                    g_chatMoveCursorEnd = false;
                }
                return 0;
            };

#if defined(__ANDROID__) || defined(__APPLE__)
            const float histW = 32.0f;
            const float sendW = 64.0f;
            const float closeW = 32.0f;
            const float btnGap = 5.0f;
            ImGui::SetNextItemWidth(-(histW * 2.0f + sendW + closeW + btnGap * 4.0f));
#else
            const float sendW = 68.0f;
            const float closeW = 34.0f;
            const float btnGap = 6.0f;
            ImGui::SetNextItemWidth(-(sendW + closeW + btnGap * 2.0f));
#endif
            bool submitted = RenderShapedInputText("##ChatInput", "Type message or /cmd...",
                                                   g_chatInputBuf, sizeof(g_chatInputBuf),
                                                   ImGuiInputTextFlags_EnterReturnsTrue |
                                                       ImGuiInputTextFlags_CallbackAlways,
                                                   cursorEndCb);
            if (g_chatSubmitFromKey) {
                g_chatSubmitFromKey = false;
                submitted = true;
            }

#if defined(__ANDROID__) || defined(__APPLE__)
            ImGui::SameLine(0.0f, btnGap);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.17f, 0.23f, 0.94f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.26f, 0.34f, 0.98f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.23f, 0.51f, 0.96f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.90f, 0.93f, 0.98f, 1.0f));
            if (ImGui::Button("<##HistPrev", ImVec2(histW, 0.0f))) {
                StepChatHistory(1);
                ImGui::SetKeyboardFocusHere(-1);
            }
            ImGui::SameLine(0.0f, btnGap);
            if (ImGui::Button(">##HistNext", ImVec2(histW, 0.0f))) {
                StepChatHistory(-1);
                ImGui::SetKeyboardFocusHere(-1);
            }
            ImGui::PopStyleColor(4);
#endif

            ImGui::SameLine(0.0f, btnGap);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.96f, 0.98f, 0.96f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.84f, 0.86f, 0.90f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.06f, 0.07f, 0.09f, 1.0f));
            if (ImGui::Button("Send", ImVec2(sendW, 0.0f))) {
                submitted = true;
            }
            ImGui::PopStyleColor(4);

            ImGui::SameLine(0.0f, btnGap);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.18f, 0.22f, 0.92f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.26f, 0.32f, 0.96f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.20f, 0.22f, 0.28f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.86f, 0.88f, 0.92f, 1.0f));
            if (ImGui::Button("X", ImVec2(closeW, 0.0f))) {
                g_chatInputBuf[0] = '\0';
                g_chatHistoryIdx = -1;
                g_chatInputOpen = false;
                submitted = false;
            }
            ImGui::PopStyleColor(4);

            if (submitted) {
                if (g_chatInputBuf[0] != '\0') {
                    PushChatHistory(g_chatInputBuf);
                }
                if (strcmp(g_chatInputBuf, "/micedit") == 0 || strcmp(g_chatInputBuf, "/michud") == 0) {
                    g_voiceMicHud.editMode = !g_voiceMicHud.editMode;
                    if (!g_voiceMicHud.editMode) {
                        SaveVoiceMicHudConfig();
                    }
                } else if (g_chatInputBuf[0] != '\0' && g_onChatSubmit) {
                    g_onChatSubmit(g_chatInputBuf);
                }
                g_chatInputBuf[0] = '\0';
                g_chatHistoryIdx = -1;
                g_chatInputOpen = false;
                ImGui::GetIO().KeysDown[SAMP_KEY_ENTER] = false;
            }
        }
        ImGui::End();

        ImGui::PopStyleVar(4);
        ImGui::PopStyleColor(5);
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
            RenderColoredLine(line.text, ImVec4(r, g, b, a), true);
        }
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20.0f) {
            ImGui::SetScrollHereY(1.0f);
        }
        ImGui::EndChild();

        if (g_chatInputOpen) {
            if (g_chatInputFocusNext) {
                ImGui::SetKeyboardFocusHere();
                g_chatInputFocusNext = false;
                g_chatHistoryIdx = -1;
                g_chatDraftBuf[0] = '\0';
                g_chatMoveCursorEnd = (g_chatInputBuf[0] != '\0');
            }
            auto cursorEndCb = [](ImGuiInputTextCallbackData *data) -> int {
                if (g_chatMoveCursorEnd) {
                    int len = (int)strlen(g_chatInputBuf);
                    if (data->BufTextLen != len || memcmp(data->Buf, g_chatInputBuf, (size_t)len) != 0) {
                        data->DeleteChars(0, data->BufTextLen);
                        data->InsertChars(0, g_chatInputBuf);
                    }
                    data->CursorPos = data->BufTextLen;
                    data->SelectionStart = data->BufTextLen;
                    data->SelectionEnd = data->BufTextLen;
                    g_chatMoveCursorEnd = false;
                }
                return 0;
            };
#if defined(__ANDROID__) || defined(__APPLE__)
            ImGui::SetNextItemWidth(-128.0f);
#else
            ImGui::SetNextItemWidth(-64.0f);
#endif
            bool submitted = RenderShapedInputText("##ChatInput", nullptr,
                                                   g_chatInputBuf, sizeof(g_chatInputBuf),
                                                   ImGuiInputTextFlags_EnterReturnsTrue |
                                                       ImGuiInputTextFlags_CallbackAlways,
                                                   cursorEndCb);
            if (g_chatSubmitFromKey) {
                g_chatSubmitFromKey = false;
                submitted = true;
            }
#if defined(__ANDROID__) || defined(__APPLE__)
            ImGui::SameLine();
            if (ImGui::Button("<##HistPrev2", ImVec2(28.0f, 0.0f))) {
                StepChatHistory(1);
                ImGui::SetKeyboardFocusHere(-1);
            }
            ImGui::SameLine();
            if (ImGui::Button(">##HistNext2", ImVec2(28.0f, 0.0f))) {
                StepChatHistory(-1);
                ImGui::SetKeyboardFocusHere(-1);
            }
#endif
            ImGui::SameLine();
            if (ImGui::Button("Send", ImVec2(56.0f, 0.0f))) {
                submitted = true;
            }
            if (submitted) {
                if (g_chatInputBuf[0] != '\0') {
                    PushChatHistory(g_chatInputBuf);
                }
                if (strcmp(g_chatInputBuf, "/micedit") == 0 || strcmp(g_chatInputBuf, "/michud") == 0) {
                    g_voiceMicHud.editMode = !g_voiceMicHud.editMode;
                    if (!g_voiceMicHud.editMode) {
                        SaveVoiceMicHudConfig();
                    }
                } else if (g_chatInputBuf[0] != '\0' && g_onChatSubmit) {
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

// Pure RenderWare/ImGui vector pulsing microphone icon (mic capsule + cradle + live pulse rings)
static void DrawVoiceSpeakerIcon(ImDrawList *dl, float cx, float cy, float level, float scale = 1.0f, float alphaMul = 1.0f) {
    const float r = (10.0f + level * 1.6f) * scale;
    const auto a = [&](int v) -> int { return std::max(0, std::min(255, (int)(v * alphaMul))); };
    const ImU32 bgCol = IM_COL32(10, 15, 22, a(220));
    const ImU32 ringCol = IM_COL32(56, 232, 140, a((int)(185 + level * 70)));
    const ImU32 iconCol = IM_COL32(82, 250, 162, a(255));

    // Dual pulsing outer glow rings driven by live voice loudness
    if (level > 0.08f) {
        dl->AddCircle(ImVec2(cx, cy), r + (2.0f + level * 3.8f) * scale,
                      IM_COL32(56, 232, 140, a((int)(55 + level * 95))), 24, 1.5f * scale);
    }
    if (level > 0.35f) {
        dl->AddCircle(ImVec2(cx, cy), r + (4.5f + level * 5.2f) * scale,
                      IM_COL32(56, 232, 140, a((int)(25 + level * 55))), 24, 1.1f * scale);
    }
    dl->AddCircleFilled(ImVec2(cx, cy), r, bgCol, 24);
    dl->AddCircle(ImVec2(cx, cy), r, ringCol, 24, 1.3f * scale);

    // Microphone capsule (rounded pill centered slightly above midpoint)
    const float capW = 2.3f * scale;
    const float capTop = cy - 5.4f * scale;
    const float capBot = cy + 0.6f * scale;
    dl->AddRectFilled(ImVec2(cx - capW, capTop), ImVec2(cx + capW, capBot), iconCol, capW);

    // U-shaped mic cradle arc around lower half of capsule
    constexpr float kArcStart = 0.20f;
    constexpr float kArcEnd   = 3.14159265f - 0.20f;
    dl->PathArcTo(ImVec2(cx, cy - 1.2f * scale), 4.0f * scale, kArcStart, kArcEnd, 12);
    dl->PathStroke(iconCol, 0, 1.35f * scale);

    // Mic stem + base
    dl->AddLine(ImVec2(cx, cy + 2.8f * scale), ImVec2(cx, cy + 5.2f * scale), iconCol, 1.35f * scale);
    dl->AddLine(ImVec2(cx - 2.6f * scale, cy + 5.2f * scale),
                ImVec2(cx + 2.6f * scale, cy + 5.2f * scale), iconCol, 1.4f * scale);
}

static void DrawNametags() {
    if (g_nametagCount <= 0) return;
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    ImFont *font = ImGui::GetFont();
    if (!dl || !font) return;

    const float baseFontSize = ImGui::GetFontSize();
#if defined(__ANDROID__) || defined(__APPLE__)
    const float sh = ImGui::GetIO().DisplaySize.y;
    const float platformScale = std::max(1.20f, std::min(1.55f, (sh / 1080.0f) * 1.34f));
#else
    const float platformScale = 1.0f;
#endif

    for (int i = 0; i < g_nametagCount; ++i) {
        const SampNametagEntry &e = g_nametags[i];
        const float voiceLvl = SampVoiceClient::GetRemoteVoiceLevel(e.playerId);
        const bool isSpeaking = (voiceLvl > 0.02f);

        // Smooth distance-based scale (DPI-boosted on mobile phones) & gentle far-edge alpha fade
        const float scale = std::max(0.76f, std::min(1.04f, 1.04f - e.distance * 0.0085f)) * platformScale;
        const float alphaMul = (e.distance > 28.0f)
                                   ? std::max(0.35f, 1.0f - (e.distance - 28.0f) / 35.0f)
                                   : 1.0f;
        const auto a = [&](int v) -> int { return std::max(0, std::min(255, (int)(v * alphaMul))); };

        if (!e.showNametag) {
            if (isSpeaking) {
                DrawVoiceSpeakerIcon(dl, e.screenX, e.screenY - 26.0f * scale, voiceLvl, scale, alphaMul);
            }
            continue;
        }

        const char *nameStr = e.name[0] ? e.name : "Player";
        char idStr[16];
        snprintf(idStr, sizeof(idStr), "ID %u", (unsigned)e.playerId);
        const char *statusStr = e.isDead ? "INJURED" : (e.isAfk ? "AFK" : nullptr);

        const float nameFontSz = baseFontSize * scale;
        const float idFontSz   = baseFontSize * scale * 0.80f;
        ImVec2 nameSz = font->CalcTextSizeA(nameFontSz, FLT_MAX, 0.0f, nameStr);
        ImVec2 idSz   = font->CalcTextSizeA(idFontSz,   FLT_MAX, 0.0f, idStr);
        ImVec2 stSz   = statusStr ? font->CalcTextSizeA(idFontSz, FLT_MAX, 0.0f, statusStr) : ImVec2(0, 0);

        const float padX = 7.0f * scale;
        const float padY = 3.5f * scale;
        const float idPadX = 5.0f * scale;
        const float idPadY = 1.5f * scale;
        const float gapNameId = 5.5f * scale;
        const float idBadgeW = idSz.x + idPadX * 2.0f;
        const float idBadgeH = idSz.y + idPadY * 2.0f;
        const float stBadgeW = statusStr ? (stSz.x + idPadX * 2.0f) : 0.0f;
        const float gapIdSt  = statusStr ? (4.0f * scale) : 0.0f;

        const float pillW = padX + nameSz.x + gapNameId + idBadgeW + gapIdSt + stBadgeW + padX;
        const float pillH = std::max(nameSz.y, idBadgeH) + padY * 2.0f;

        // Health + Armour bars layout below the name capsule
        const float barW = std::max(68.0f * scale, pillW * 0.72f);
        const float barH = 4.5f * scale;
        const float barGap = 2.5f * scale;
        const bool hasArmour = (e.armour > 0.5f);
        const float barsTotalH = hasArmour ? (barH * 2.0f + barGap) : barH;

        const float pillX = e.screenX - pillW * 0.5f;
        const float pillY = e.screenY - pillH - barsTotalH - 12.0f * scale;

        // Obsidian glass name capsule
        const ImU32 pillBg = IM_COL32(10, 14, 21, a(168));
        const ImU32 pillBorder = IM_COL32(255, 255, 255, a(38));
        const float rounding = 5.5f * scale;

        // Soft drop shadow behind capsule
        dl->AddRectFilled(ImVec2(pillX + 1.0f, pillY + 2.0f),
                          ImVec2(pillX + pillW + 1.0f, pillY + pillH + 2.0f),
                          IM_COL32(0, 0, 0, a(95)), rounding);
        dl->AddRectFilled(ImVec2(pillX, pillY), ImVec2(pillX + pillW, pillY + pillH), pillBg, rounding);
        // Subtle top glass sheen
        dl->AddRectFilled(ImVec2(pillX + 2.0f, pillY + 1.0f),
                          ImVec2(pillX + pillW - 2.0f, pillY + pillH * 0.42f),
                          IM_COL32(255, 255, 255, a(14)), rounding * 0.7f);
        dl->AddRect(ImVec2(pillX, pillY), ImVec2(pillX + pillW, pillY + pillH),
                    pillBorder, rounding, 0, 1.0f * scale);

        // Player name (SA-MP color with subtle drop shadow)
        uint8_t r = (e.rgbaColor >> 24) & 0xFF;
        uint8_t g = (e.rgbaColor >> 16) & 0xFF;
        uint8_t b = (e.rgbaColor >> 8) & 0xFF;
        // Lift very dark player colors slightly so names stay legible on dark obsidian pill
        if (r < 55 && g < 55 && b < 55) { r = 235; g = 240; b = 248; }
        const float nameX = pillX + padX;
        const float nameY = pillY + (pillH - nameSz.y) * 0.5f;
        dl->AddText(font, nameFontSz, ImVec2(nameX + 1.0f, nameY + 1.0f), IM_COL32(0, 0, 0, a(210)), nameStr);
        dl->AddText(font, nameFontSz, ImVec2(nameX, nameY), IM_COL32(r, g, b, a(255)), nameStr);

        // Compact frosted ID badge on the right side of the capsule
        const float idBoxX = nameX + nameSz.x + gapNameId;
        const float idBoxY = pillY + (pillH - idBadgeH) * 0.5f;
        dl->AddRectFilled(ImVec2(idBoxX, idBoxY), ImVec2(idBoxX + idBadgeW, idBoxY + idBadgeH),
                          isSpeaking ? IM_COL32(36, 130, 82, a(165)) : IM_COL32(255, 255, 255, a(24)),
                          3.5f * scale);
        dl->AddText(font, idFontSz, ImVec2(idBoxX + idPadX, idBoxY + idPadY),
                    isSpeaking ? IM_COL32(195, 255, 222, a(255)) : IM_COL32(205, 218, 235, a(235)), idStr);

        // Optional AFK (amber) or INJURED (crimson) status pill
        if (statusStr) {
            const float stBoxX = idBoxX + idBadgeW + gapIdSt;
            const ImU32 stBg = e.isDead ? IM_COL32(165, 32, 42, a(190)) : IM_COL32(180, 125, 24, a(185));
            const ImU32 stFg = e.isDead ? IM_COL32(255, 210, 215, a(255)) : IM_COL32(255, 240, 195, a(255));
            dl->AddRectFilled(ImVec2(stBoxX, idBoxY), ImVec2(stBoxX + stBadgeW, idBoxY + idBadgeH),
                              stBg, 3.5f * scale);
            dl->AddText(font, idFontSz, ImVec2(stBoxX + idPadX, idBoxY + idPadY), stFg, statusStr);
        }

        // Live pulsing speaking icon badge cleanly anchored to the left of the capsule
        if (isSpeaking) {
            DrawVoiceSpeakerIcon(dl, pillX - 13.0f * scale, pillY + pillH * 0.5f, voiceLvl, scale, alphaMul);
        }

        // Helper for sleek recessed gradient bars with top highlight
        auto drawBar = [&](float bx, float by, float bw, float bh, float frac,
                           ImU32 colLeft, ImU32 colRight, ImU32 trackBg) {
            frac = std::max(0.0f, std::min(1.0f, frac));
            const float br = bh * 0.45f;
            dl->AddRectFilled(ImVec2(bx - 1.0f, by - 1.0f), ImVec2(bx + bw + 1.0f, by + bh + 1.0f),
                              IM_COL32(6, 9, 14, a(215)), br + 1.0f);
            dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), trackBg, br);
            if (frac > 0.005f) {
                float fillW = std::max(bh, bw * frac);
                if (fillW > bw) fillW = bw;
                dl->AddRectFilledMultiColor(ImVec2(bx, by), ImVec2(bx + fillW, by + bh),
                                            colLeft, colRight, colRight, colLeft);
                // Crisp top specular sheen
                dl->AddLine(ImVec2(bx + 1.0f, by + 0.8f), ImVec2(bx + fillW - 1.0f, by + 0.8f),
                            IM_COL32(255, 255, 255, a(60)), 1.0f);
            }
        };

        const float bx = e.screenX - barW * 0.5f;
        float curBarY = pillY + pillH + 4.0f * scale;

        // Armour bar (top, ice-blue / silver gradient)
        if (hasArmour && isfinite(e.armour)) {
            drawBar(bx, curBarY, barW, barH, e.armour / 100.0f,
                    IM_COL32(130, 195, 255, a(245)),
                    IM_COL32(220, 240, 255, a(250)),
                    IM_COL32(22, 34, 48, a(205)));
            curBarY += barH + barGap;
        }

        // Health bar (rich crimson -> coral red, shifts warm amber + subtle pulse glow when < 25% HP)
        const float safeHp = isfinite(e.health) ? e.health : 100.0f;
        const float hpFrac = e.isDead ? 0.0f : std::max(0.0f, std::min(1.0f, safeHp / 100.0f));
        if (!e.isDead && hpFrac < 0.25f) {
            float hpPulse = 0.5f + 0.5f * sinf((float)ImGui::GetTime() * 7.0f);
            dl->AddRect(ImVec2(bx - 2.0f, curBarY - 2.0f), ImVec2(bx + barW + 2.0f, curBarY + barH + 2.0f),
                        IM_COL32(255, 70, 55, a((int)(85 + hpPulse * 145))), barH * 0.6f, 0, 1.4f * scale);
        }
        const ImU32 hpLeft  = (hpFrac < 0.35f) ? IM_COL32(215, 70, 35, a(245)) : IM_COL32(195, 38, 52, a(245));
        const ImU32 hpRight = (hpFrac < 0.35f) ? IM_COL32(255, 145, 55, a(250)) : IM_COL32(248, 82, 92, a(250));
        drawBar(bx, curBarY, barW, barH, hpFrac, hpLeft, hpRight, IM_COL32(55, 18, 22, a(205)));
    }
}

static void DrawTextLabels3D() {
    if (g_label3DCount <= 0) return;
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    if (!dl) return;
    ImFont *font = ImGui::GetFont();
    float fontSize = ImGui::GetFontSize();

    struct LabelSpan {
        std::string text;
        ImU32 col;
        ImVec2 sz;
        bool complex;
    };
    struct LabelLine {
        std::vector<LabelSpan> spans;
        float width = 0.0f;
        float height = 0.0f;
    };

    for (int i = 0; i < g_label3DCount; ++i) {
        const SampTextLabel3DEntry &e = g_labels3D[i];
        if (!e.text[0]) continue;

        uint8_t r = (e.rgbaColor >> 24) & 0xFF;
        uint8_t g = (e.rgbaColor >> 16) & 0xFF;
        uint8_t b = (e.rgbaColor >> 8) & 0xFF;
        ImVec4 curCol(r / 255.0f, g / 255.0f, b / 255.0f, 245.0f / 255.0f);
        ImU32 shd = IM_COL32(0, 0, 0, 210);

        std::vector<LabelLine> lines;
        const char *p = e.text;
        while (*p != '\0') {
            const char *nl = strchr(p, '\n');
            const char *lineEnd = nl ? nl : (p + strlen(p));
            while (lineEnd > p && *(lineEnd - 1) == '\r') --lineEnd;

            LabelLine line;
            line.height = fontSize;
            const char *segStart = p;
            const char *q = p;
            auto pushSpan = [&](const char *a, const char *b, const ImVec4 &c) {
                if (b <= a) return;
                LabelSpan sp;
                sp.text.assign(a, (size_t)(b - a));
                sp.col = Vec4ToImCol(c);
                sp.complex = SampShapedText::HasComplexScript(sp.text.c_str());
                sp.sz = MeasureTextSmart(font, fontSize, sp.text.c_str(), 0.0f);
                line.spans.push_back(std::move(sp));
            };

            while (q < lineEnd) {
                ImVec4 nextCol;
                if ((lineEnd - q) >= 8 && ParseSampColorTag(q, nextCol)) {
                    pushSpan(segStart, q, curCol);
                    curCol = ImVec4(nextCol.x, nextCol.y, nextCol.z, 245.0f / 255.0f);
                    q += 8;
                    segStart = q;
                } else {
                    ++q;
                }
            }
            pushSpan(segStart, lineEnd, curCol);

            for (size_t s = 0; s < line.spans.size(); ++s) {
                float adv = line.spans[s].sz.x;
                if (line.spans[s].complex && s + 1 < line.spans.size() && adv > 4.0f) adv -= 4.0f;
                line.width += adv;
                if (line.spans[s].sz.y > line.height) line.height = line.spans[s].sz.y;
            }
            lines.push_back(std::move(line));

            if (!nl) break;
            p = nl + 1;
        }

        if (lines.empty()) continue;
        float totalH = 0.0f;
        for (size_t li = 0; li < lines.size(); ++li) {
            totalH += lines[li].height;
            if (li + 1 < lines.size()) totalH += 2.0f;
        }

        float curY = e.screenY - totalH * 0.5f;
        for (size_t li = 0; li < lines.size(); ++li) {
            const LabelLine &line = lines[li];
            float curX = e.screenX - line.width * 0.5f;
            for (size_t s = 0; s < line.spans.size(); ++s) {
                const LabelSpan &sp = line.spans[s];
                float yOff = (line.height - sp.sz.y) * 0.5f;
                SampShapedText::DrawShadowed(dl, font, fontSize, ImVec2(curX, curY + yOff),
                                             sp.col, shd, sp.text.c_str(), 0.0f, false);
                float adv = sp.sz.x;
                if (sp.complex && s + 1 < line.spans.size() && adv > 4.0f) adv -= 4.0f;
                curX += adv;
            }
            curY += line.height + 2.0f;
        }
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
            char rowLabel[32];
            snprintf(rowLabel, sizeof(rowLabel), "%u##sb_%d", e.playerId, i);
            ImGui::PushStyleColor(ImGuiCol_Text, col);
            if (ImGui::Selectable(rowLabel, false, ImGuiSelectableFlags_SpanAllColumns)) {
                if (g_onPlayerClick) {
                    g_onPlayerClick(e.playerId);
                }
            }
            ImGui::PopStyleColor();
            ImGui::NextColumn();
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

    const bool cefHudActive = OmpCefHandshake::IsResourcesReady();
    for (int i = 0; i < kMaxTextDraws; ++i) {
        const SampTextDrawEntry &td = g_textDraws[i];
        if (!td.active) continue;

        // Hide weapon-config's legacy top-right GTA health bar sprites ("LD_SPAC:white" at ~547,67)
        // when the custom Real Life CEF HUD is active (prevents an empty black bar in the top-right).
        if (cefHudActive && td.style == 4 && strcasecmp(td.text, "LD_SPAC:white") == 0 &&
            td.x >= 535.0f && td.x <= 565.0f && td.y >= 60.0f && td.y <= 82.0f &&
            td.lineW <= 75.0f && td.lineH <= 18.0f) {
            continue;
        }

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
                if (td.style == 4) {
                    const char *colon = strchr(td.text, ':');
                    void *raster = nullptr;
                    if (colon && colon != td.text && colon[1] != '\0') {
                        char txd[64] = {}, tex[64] = {};
                        size_t tl = (size_t)(colon - td.text);
                        if (tl >= sizeof(txd)) tl = sizeof(txd) - 1;
                        memcpy(txd, td.text, tl);
                        txd[tl] = '\0';
                        strncpy(tex, colon + 1, sizeof(tex) - 1);
                        raster = SampWorldPools::FindTextureRaster(txd, tex);
                    }
                    if (raster) {
                        dl->AddImage((ImTextureID)raster, ImVec2(boxMinX, boxMinY), ImVec2(boxMaxX, boxMaxY),
                                     ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), AbgrToImCol(td.letterColor));
                    } else {
                        dl->AddRectFilled(ImVec2(boxMinX, boxMinY), ImVec2(boxMaxX, boxMaxY),
                                          AbgrToImCol(td.bgColor), 2.0f);
                    }
                } else {
                    // style == 5: 3D model preview card
                    dl->AddRectFilled(ImVec2(boxMinX, boxMinY), ImVec2(boxMaxX, boxMaxY),
                                      AbgrToImCol(td.bgColor), 3.0f);
                    dl->AddRect(ImVec2(boxMinX, boxMinY), ImVec2(boxMaxX, boxMaxY),
                                IM_COL32(255, 255, 255, 55), 3.0f);
                    if (td.modelId > 0) {
                        char mlabel[24];
                        snprintf(mlabel, sizeof(mlabel), "#%u", (unsigned)td.modelId);
                        ImVec2 msz = font ? font->CalcTextSizeA(12.0f, 200.0f, 0.0f, mlabel)
                                          : ImGui::CalcTextSize(mlabel);
                        dl->AddText(font, 12.0f,
                                    ImVec2((boxMinX + boxMaxX - msz.x) * 0.5f, (boxMinY + boxMaxY - msz.y) * 0.5f),
                                    IM_COL32(220, 230, 245, 200), mlabel);
                    }
                }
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

static void DrawObjectEditorPanel(float sw, float sh) {
    if (!g_objEdit.active) return;
    ImGui::SetNextWindowPos(ImVec2(sw - 310.0f, sh * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.0f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(296.0f, 0.0f), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.12f, 0.92f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.30f, 0.70f, 1.0f, 0.65f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;
    const char *title = g_objEdit.isAttached ? "Edit Attached Object" : "Edit Object";
    if (ImGui::Begin(title, nullptr, flags)) {
        bool changed = false;
        float posStep = g_objEdit.isAttached ? 0.005f : 0.05f;
        changed |= ImGui::DragFloat3(g_objEdit.isAttached ? "Offset" : "Pos", g_objEdit.pos, posStep, -20000.0f, 20000.0f, "%.3f");
        changed |= ImGui::DragFloat3("Rot", g_objEdit.rot, 0.5f, -360.0f, 360.0f, "%.2f");
        if (g_objEdit.isAttached) {
            changed |= ImGui::DragFloat3("Scale", g_objEdit.scale, 0.01f, 0.05f, 5.0f, "%.3f");
        }
        if (changed) {
            if (!g_objEdit.isAttached && g_onObjectEdit) {
                g_onObjectEdit(g_objEdit.playerObject, g_objEdit.objectId, 2,
                               g_objEdit.pos[0], g_objEdit.pos[1], g_objEdit.pos[2],
                               g_objEdit.rot[0], g_objEdit.rot[1], g_objEdit.rot[2]);
            } else if (g_objEdit.isAttached && g_onAttachedEdit) {
                g_onAttachedEdit(2, g_objEdit.attachSlot, g_objEdit.attachModel, g_objEdit.attachBone,
                                 g_objEdit.pos, g_objEdit.rot, g_objEdit.scale,
                                 g_objEdit.attachCol1, g_objEdit.attachCol2);
            }
        }
        ImGui::Separator();
        if (ImGui::Button("Save", ImVec2(130.0f, 32.0f))) {
            g_objEdit.active = false;
            if (!g_objEdit.isAttached && g_onObjectEdit) {
                g_onObjectEdit(g_objEdit.playerObject, g_objEdit.objectId, 1,
                               g_objEdit.pos[0], g_objEdit.pos[1], g_objEdit.pos[2],
                               g_objEdit.rot[0], g_objEdit.rot[1], g_objEdit.rot[2]);
            } else if (g_objEdit.isAttached && g_onAttachedEdit) {
                g_onAttachedEdit(1, g_objEdit.attachSlot, g_objEdit.attachModel, g_objEdit.attachBone,
                                 g_objEdit.pos, g_objEdit.rot, g_objEdit.scale,
                                 g_objEdit.attachCol1, g_objEdit.attachCol2);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(130.0f, 32.0f))) {
            g_objEdit.active = false;
            if (!g_objEdit.isAttached && g_onObjectEdit) {
                g_onObjectEdit(g_objEdit.playerObject, g_objEdit.objectId, 0,
                               g_objEdit.pos[0], g_objEdit.pos[1], g_objEdit.pos[2],
                               g_objEdit.rot[0], g_objEdit.rot[1], g_objEdit.rot[2]);
            } else if (g_objEdit.isAttached && g_onAttachedEdit) {
                g_onAttachedEdit(0, g_objEdit.attachSlot, g_objEdit.attachModel, g_objEdit.attachBone,
                                 g_objEdit.pos, g_objEdit.rot, g_objEdit.scale,
                                 g_objEdit.attachCol1, g_objEdit.attachCol2);
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(1);
    ImGui::PopStyleColor(2);
}

static void DrawClassSelectionBar(float sw, float sh) {
    if (!g_classSelectActive || g_dialog.active || OmpCefHandshake::HasFocusedBrowser()) return;
    ImGui::SetNextWindowPos(ImVec2(sw * 0.5f, sh - 68.0f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.07f, 0.11f, 0.86f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.30f, 0.72f, 1.0f, 0.65f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##SampClassSelect", nullptr, flags)) {
        if (ImGui::Button("<< Prev", ImVec2(96.0f, 36.0f)) && g_onClassSelect) g_onClassSelect(-1);
        ImGui::SameLine();
        if (ImGui::Button("Spawn", ImVec2(120.0f, 36.0f)) && g_onClassSelect) g_onClassSelect(0);
        ImGui::SameLine();
        if (ImGui::Button("Next >>", ImVec2(96.0f, 36.0f)) && g_onClassSelect) g_onClassSelect(1);
    }
    ImGui::End();
    ImGui::PopStyleVar(1);
    ImGui::PopStyleColor(2);
}

static void DrawGameText(float sw, float sh) {
    if (!g_gameTextActive || g_gameTextBuf[0] == '\0') return;
    g_gameTextTimer -= ImGui::GetIO().DeltaTime;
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

static bool g_debugHudVisible = false;

static void DrawStatusPill(float sw) {
    if (!g_debugHudVisible) return;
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

    if (g_dialogFont) ImGui::PushFont(g_dialogFont);
    float invScale = (ImGui::GetIO().FontGlobalScale > 0.1f) ? (1.0f / ImGui::GetIO().FontGlobalScale) : 1.0f;
    float uiScale = (sh / 1080.0f) * 1.42f;
    if (uiScale < 1.05f) uiScale = 1.05f;
    if (uiScale > 1.75f) uiScale = 1.75f;

    // Measure content to auto-size the dialog to medium proportions
    ImFont *dlgFont = ImGui::GetFont();
    float dlgFontSz = ImGui::GetFontSize() * invScale * uiScale;
    auto measureCleanW = [&](const char *raw) -> float {
        if (!raw || !raw[0]) return 0.0f;
        char clean[384];
        StripSampColorTags(raw, clean, sizeof(clean));
        if (!clean[0]) return 0.0f;
        if (SampShapedText::HasComplexScript(clean)) {
            return SampShapedText::CalcSize(dlgFont, dlgFontSz, clean, 0.0f, false).x;
        }
        return ImGui::CalcTextSize(clean).x * invScale * uiScale;
    };

    float maxContentW = measureCleanW(g_dialog.title[0] ? g_dialog.title : "Server Dialog") + 56.0f;
    constexpr int kMaxCols = 4;
    float colWidths[kMaxCols] = {};
    int colCount = 1;
    auto measureTabRow = [&](const char *row) {
        if (!row || !row[0]) return;
        const char *p = row;
        for (int c = 0; c < kMaxCols && *p != '\0'; ++c) {
            const char *tab = strchr(p, '\t');
            size_t len = tab ? (size_t)(tab - p) : strlen(p);
            char cell[384];
            size_t cpy = len < sizeof(cell) - 1 ? len : sizeof(cell) - 1;
            memcpy(cell, p, cpy);
            cell[cpy] = '\0';
            float w = measureCleanW(cell);
            if (w > colWidths[c]) colWidths[c] = w;
            if (c + 1 > colCount) colCount = c + 1;
            if (!tab) break;
            p = tab + 1;
        }
    };

    if (g_dialog.style == 2 || g_dialog.style == 4 || g_dialog.style == 5) {
        if (g_dialog.style == 5 && g_dialogHeader[0] != '\0') measureTabRow(g_dialogHeader);
        for (int i = 0; i < g_dialogRowCount; ++i) measureTabRow(g_dialogRows[i]);
        float rowTotalW = 48.0f;
        for (int c = 0; c < colCount; ++c) {
            rowTotalW += colWidths[c] + (c > 0 ? 22.0f : 0.0f);
        }
        if (rowTotalW > maxContentW) maxContentW = rowTotalW;
    } else {
        for (int i = 0; i < g_dialogRowCount; ++i) {
            float w = measureCleanW(g_dialogRows[i]) + 44.0f;
            if (w > maxContentW) maxContentW = w;
        }
    }

    float dlgW = maxContentW;
    if (dlgW < 480.0f) dlgW = 480.0f;
    if (dlgW > 720.0f) dlgW = 720.0f;

    float footerH = 52.0f;
    if (g_dialog.style == 1 || g_dialog.style == 3) {
        footerH += 42.0f;
    }
    float rowH = (dlgFontSz + 10.0f > 32.0f) ? (dlgFontSz + 10.0f) : 32.0f;
    float bodyH = 0.0f;
    if (g_dialog.style == 2 || g_dialog.style == 4 || g_dialog.style == 5) {
        int visRows = g_dialogRowCount > 0 ? g_dialogRowCount : 1;
        bodyH = visRows * rowH + 16.0f;
        if (g_dialog.style == 5 && g_dialogHeader[0] != '\0') bodyH += 34.0f;
    } else {
        int visLines = g_dialogRowCount > 0 ? g_dialogRowCount : 1;
        bodyH = visLines * 28.0f + 18.0f;
    }
    float dlgH = 58.0f + bodyH + footerH;
    float maxDlgH = sh * 0.65f;
    if (dlgH < 200.0f) dlgH = 200.0f;
    if (dlgH > maxDlgH) dlgH = maxDlgH;

    ImGui::SetNextWindowPos(ImVec2(sw * 0.5f, sh * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(dlgW, dlgH), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.07f, 0.08f, 0.10f, 0.88f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 0.12f));
    ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(1.0f, 1.0f, 1.0f, 0.10f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.04f, 0.05f, 0.07f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(1.0f, 1.0f, 1.0f, 0.12f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(1.0f, 1.0f, 1.0f, 0.17f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(1.0f, 1.0f, 1.0f, 0.22f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0f);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("##SampDialog", nullptr, flags)) {
        ImGui::SetWindowFontScale(invScale * uiScale);
        // Title bar with SA-MP color tags
        RenderColoredLine(g_dialog.title[0] ? g_dialog.title : "Server Dialog", ImVec4(1.0f, 1.0f, 1.0f, 0.96f));
        ImGui::Separator();

        if (g_dialog.style == 2 || g_dialog.style == 4 || g_dialog.style == 5) {
            float colOffsets[kMaxCols] = {};
            for (int c = 1; c < colCount; ++c) {
                colOffsets[c] = colOffsets[c - 1] + colWidths[c - 1] + 22.0f;
            }

            if (g_dialog.style == 5 && g_dialogHeader[0] != '\0') {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 6.0f);
                RenderTablistRow(g_dialogHeader, ImVec4(0.70f, 0.85f, 1.0f, 1.0f), colOffsets, colCount);
                ImGui::Separator();
            }
            ImGui::BeginChild("##DlgList", ImVec2(0, -footerH), false);
            for (int i = 0; i < g_dialogRowCount; ++i) {
                char label[32];
                snprintf(label, sizeof(label), "##row_%d", i);
                bool selected = (g_selectedListItem == i);
                float rowY = ImGui::GetCursorPosY();
                if (ImGui::Selectable(label, selected, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, rowH))) {
                    g_selectedListItem = i;
                    if (ImGui::IsMouseDoubleClicked(0)) {
                        SendDialogResp(1);
                    }
                }
                if (selected && g_dialogScrollToSelected) {
                    ImGui::SetScrollHereY(0.5f);
                    g_dialogScrollToSelected = false;
                }
                float afterY = ImGui::GetCursorPosY();
                ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + 6.0f, rowY + 3.0f));
                RenderTablistRow(g_dialogRows[i], ImVec4(0.92f, 0.94f, 0.98f, 1.0f), colOffsets, colCount);
                ImGui::SetCursorPosY(afterY);
            }
            ImGui::EndChild();
        } else {
            // MSGBOX / INPUT / PASSWORD
            ImGui::BeginChild("##DlgBody", ImVec2(0, -footerH), false);
            float wrapW = ImGui::GetContentRegionAvail().x;
            for (int i = 0; i < g_dialogRowCount; ++i) {
                RenderColoredLineWrapped(g_dialogRows[i], ImVec4(0.90f, 0.92f, 0.96f, 1.0f), wrapW);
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
                if (RenderShapedInputText("##DlgInput", nullptr, g_dialogInput, sizeof(g_dialogInput), inFlags)) {
                    SendDialogResp(1);
                    ImGui::GetIO().KeysDown[SAMP_KEY_ENTER] = false;
                }
            }
        }

        ImGui::Separator();
        float btnW = 136.0f;
        float btnH = 36.0f;
        bool hasBtn2 = (g_dialog.button2[0] != '\0');
        float totalW = hasBtn2 ? (btnW * 2.0f + 16.0f) : btnW;
        ImGui::SetCursorPosX((dlgW - totalW) * 0.5f);

        const char *b1 = g_dialog.button1[0] ? g_dialog.button1 : "OK";
        auto drawDialogButton = [&](const char *id, const char *label, ImU32 textCol) -> bool {
            bool complex = SampShapedText::HasComplexScript(label);
            bool clicked = ImGui::Button(complex ? id : label, ImVec2(btnW, btnH));
            if (complex) {
                ImVec2 bMin = ImGui::GetItemRectMin();
                ImVec2 bMax = ImGui::GetItemRectMax();
                ImFont *f = ImGui::GetFont();
                float fSz = ImGui::GetFontSize();
                ImVec2 sz = SampShapedText::CalcSize(f, fSz, label, 0.0f, false);
                ImVec2 pos(bMin.x + ((bMax.x - bMin.x) - sz.x) * 0.5f,
                           bMin.y + ((bMax.y - bMin.y) - sz.y) * 0.5f);
                if (ImDrawList *dl = ImGui::GetWindowDrawList()) {
                    SampShapedText::Draw(dl, f, fSz, pos, textCol, label, 0.0f, false);
                }
            }
            return clicked;
        };

        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 18.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.96f, 0.98f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.84f, 0.86f, 0.90f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.07f, 0.08f, 0.10f, 1.0f));
        if (drawDialogButton("##DlgBtn1", b1, IM_COL32(18, 20, 26, 255))) {
            SendDialogResp(1);
        }
        ImGui::PopStyleColor(4);
        ImGui::PopStyleVar(1);

        if (hasBtn2) {
            ImGui::SameLine(0.0f, 16.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 18.0f);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.15f, 0.18f, 0.85f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.22f, 0.26f, 0.95f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.10f, 0.11f, 0.14f, 0.95f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.90f, 0.92f, 0.95f, 1.0f));
            if (drawDialogButton("##DlgBtn2", g_dialog.button2, IM_COL32(230, 235, 242, 255))) {
                SendDialogResp(0);
            }
            ImGui::PopStyleColor(4);
            ImGui::PopStyleVar(1);
        }
    }
    ImGui::End();

    ImGui::PopStyleVar(5);
    ImGui::PopStyleColor(8);
    if (g_dialogFont) ImGui::PopFont();
}

} // namespace

namespace SampOverlay {

void Init() {
    if (g_imguiCreated) return;
    SampGetEngineHooks().on_adjustable_hud_action = OnAdjustableHudAction;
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
            "/System/Library/Fonts/LanguageSupport/KhmerSangamMN.ttc",
            "/System/Library/Fonts/CoreAddition/KhmerSangamMN.ttc",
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
        // Dedicated crisp geometric font for SA-MP dialogs
        const char *dlgCandidates[] = {
#if defined(_WIN32)
            "C:/Windows/Fonts/bahnschrift.ttf",
            "C:/Windows/Fonts/calibri.ttf",
            "C:/Windows/Fonts/tahoma.ttf",
#elif defined(__ANDROID__)
            "/system/fonts/Roboto-Regular.ttf",
            "/system/fonts/DroidSans.ttf",
#else
            "/System/Library/Fonts/Core/SFUI.ttf",
#endif
        };
        for (const char *dpath : dlgCandidates) {
            if (fileExists(dpath)) {
                g_dialogFont = io.Fonts->AddFontFromFileTTF(dpath, 16.0f, nullptr, kLatinRanges);
                if (g_dialogFont) {
                    for (const char *kpath : khmerCandidates) {
                        if (fileExists(kpath)) {
                            ImFontConfig mergeCfg;
                            mergeCfg.MergeMode = true;
                            mergeCfg.PixelSnapH = true;
                            if (io.Fonts->AddFontFromFileTTF(kpath, 17.0f, &mergeCfg, kKhmerRanges)) break;
                        }
                    }
                    UI_LOGI("Loaded dialog font: %s", dpath);
                    break;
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
    SampHook_OnRenderCef2D(-1, -1);
    SampShapedText::Shutdown();
    for (auto &kv : g_mobileIconCache) {
        if (kv.second) {
            RwTextureDestroy(kv.second);
        }
    }
    g_mobileIconCache.clear();
    if (g_rw.initialized) {
        if (g_rw.fontRaster) {
            RwRasterDestroy(g_rw.fontRaster);
            g_rw.fontRaster = nullptr;
        }
        if (g_rw.micDefaultRaster) {
            RwRasterDestroy(g_rw.micDefaultRaster);
            g_rw.micDefaultRaster = nullptr;
        }
        if (g_rw.micActiveRaster) {
            RwRasterDestroy(g_rw.micActiveRaster);
            g_rw.micActiveRaster = nullptr;
        }
        if (g_rw.micMutedRaster) {
            RwRasterDestroy(g_rw.micMutedRaster);
            g_rw.micMutedRaster = nullptr;
        }
        if (g_rw.killFxRaster) {
            RwRasterDestroy(g_rw.killFxRaster);
            g_rw.killFxRaster = nullptr;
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

void SetPlayerClickCallback(SampPlayerClickFn onClick) {
    g_onPlayerClick = onClick;
}

void SetObjectEditCallbacks(SampObjectEditFn onObjEdit, SampAttachedObjectEditFn onAttachEdit) {
    g_onObjectEdit = onObjEdit;
    g_onAttachedEdit = onAttachEdit;
}

void SetClassSelectCallback(SampClassSelectFn onClassAction) {
    g_onClassSelect = onClassAction;
}

void OpenObjectEditor(bool playerObject, uint16_t objectId,
                      float x, float y, float z, float rx, float ry, float rz) {
    g_objEdit = ObjectEditorState{};
    g_objEdit.active = true;
    g_objEdit.isAttached = false;
    g_objEdit.playerObject = playerObject;
    g_objEdit.objectId = objectId;
    g_objEdit.pos[0] = x; g_objEdit.pos[1] = y; g_objEdit.pos[2] = z;
    g_objEdit.rot[0] = rx; g_objEdit.rot[1] = ry; g_objEdit.rot[2] = rz;
}

void OpenAttachedObjectEditor(uint32_t slot, int modelId, int boneId,
                              const float off[3], const float rot[3], const float scale[3],
                              uint32_t col1, uint32_t col2) {
    g_objEdit = ObjectEditorState{};
    g_objEdit.active = true;
    g_objEdit.isAttached = true;
    g_objEdit.attachSlot = slot;
    g_objEdit.attachModel = modelId;
    g_objEdit.attachBone = boneId;
    g_objEdit.attachCol1 = col1;
    g_objEdit.attachCol2 = col2;
    for (int k = 0; k < 3; ++k) {
        g_objEdit.pos[k] = off ? off[k] : 0.0f;
        g_objEdit.rot[k] = rot ? rot[k] : 0.0f;
        g_objEdit.scale[k] = (scale && scale[k] != 0.0f) ? scale[k] : 1.0f;
    }
}

void CloseObjectEditor() {
    g_objEdit.active = false;
}

void SetClassSelectionActive(bool active) {
    g_classSelectActive = active;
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
    if (dialogId == -1) {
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

bool NeedsSoftKeyboard() {
    return g_chatInputOpen ||
           (g_dialog.active && (g_dialog.style == 1 || g_dialog.style == 3));
}

bool IsInputCaptured() {
    bool classSel = g_classSelectActive && !OmpCefHandshake::HasFocusedBrowser();
    return g_dialog.active || g_chatInputOpen || g_voiceMicHud.editMode || g_objEdit.active ||
           SampPauseMenu::IsOpen() || classSel;
}

void ReleaseAllQuickKeys() {
#if defined(__ANDROID__) || defined(__APPLE__)
    g_passengerBtn.activePointer = -1;
    g_passengerBtn.pressed = false;
    for (int i = 0; i < kQuickKeyCount; ++i) {
        QuickKeyBtn &b = g_quickKeys[i];
        if (b.activePointer != -1 || b.pressed) {
            b.activePointer = -1;
            b.pressed = false;
            if (b.isEscape) {
                SampOverlay::OnKeyEvent(SAMP_KEY_ESCAPE, false);
            } else if (!b.isToggle && !b.isChatCmd && b.vkCode != 0) {
                samp::OnRawKey(b.vkCode, false);
            }
        }
    }
#endif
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

static float g_hitmarkerTimer = 0.0f;
static bool g_hitmarkerHeavy = false;

void TriggerHitmarker(bool heavy) {
    g_hitmarkerTimer = heavy ? 0.22f : 0.16f;
    g_hitmarkerHeavy = heavy;
}

void SetQuickbarSlot(int slotIdx, const char *itemName, int modelId, int qty) {
    if (slotIdx < 0 || slotIdx >= 7) return;
    std::lock_guard<std::mutex> lk(g_quickbarHud.mtx);
    QuickbarSlotData &sl = g_quickbarHud.slots[slotIdx];
    if (itemName && itemName[0] && qty > 0) {
        strncpy(sl.name, itemName, sizeof(sl.name) - 1);
        sl.name[sizeof(sl.name) - 1] = '\0';
        sl.modelId = modelId;
        sl.qty = qty;
    } else {
        sl.name[0] = '\0';
        sl.modelId = 0;
        sl.qty = 0;
    }
}

void SetQuickbarState(bool visible, bool expanded, int activeSlot) {
    std::lock_guard<std::mutex> lk(g_quickbarHud.mtx);
    g_quickbarHud.serverVisible = visible;
    g_quickbarHud.expanded = expanded;
    g_quickbarHud.activeSlot = activeSlot;
}

void SetHudHitboxesNormalized(const char *csv) {
    if (!csv || !csv[0]) return;
    std::lock_guard<std::mutex> lk(g_cefHitboxMtx);
    const char *p = csv;
    while (*p) {
        int id = -1;
        float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
        if (sscanf(p, "%d,%f,%f,%f,%f", &id, &x0, &y0, &x1, &y1) == 5) {
            if (id >= 0 && id < 14 && x1 > x0 && y1 > y0) {
                g_cefHitboxes[id].valid = true;
                g_cefHitboxes[id].x0 = x0;
                g_cefHitboxes[id].y0 = y0;
                g_cefHitboxes[id].x1 = x1;
                g_cefHitboxes[id].y1 = y1;
            }
        }
        const char *semi = strchr(p, ';');
        if (!semi) break;
        p = semi + 1;
    }
}

static void DrawHitmarker(float sw, float sh, float dt) {
    if (g_hitmarkerTimer <= 0.0f) return;
    g_hitmarkerTimer -= dt;
    if (g_hitmarkerTimer <= 0.0f) {
        g_hitmarkerTimer = 0.0f;
        return;
    }
    float maxT = g_hitmarkerHeavy ? 0.22f : 0.16f;
    float alpha = g_hitmarkerTimer / maxT;
    if (alpha > 1.0f) alpha = 1.0f;
    uint8_t a = (uint8_t)(alpha * 235.0f);
    uint8_t sa = (uint8_t)(alpha * 165.0f);

    float scale = sh / 1080.0f;
    if (scale < 0.7f) scale = 0.7f;
    float cx = sw * 0.5f;
    float cy = sh * 0.5f;
    float inner = (g_hitmarkerHeavy ? 6.0f : 5.0f) * scale;
    float outer = (g_hitmarkerHeavy ? 15.0f : 12.0f) * scale;
    float thick = (g_hitmarkerHeavy ? 2.6f : 2.0f) * scale;

    ImU32 col = g_hitmarkerHeavy ? IM_COL32(255, 200, 64, a) : IM_COL32(255, 255, 255, a);
    ImU32 shadow = IM_COL32(0, 0, 0, sa);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    const float dirs[4][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}};
    for (int i = 0; i < 4; ++i) {
        ImVec2 p0(cx + dirs[i][0] * inner, cy + dirs[i][1] * inner);
        ImVec2 p1(cx + dirs[i][0] * outer, cy + dirs[i][1] * outer);
        dl->AddLine(ImVec2(p0.x + 1.0f, p0.y + 1.0f), ImVec2(p1.x + 1.0f, p1.y + 1.0f), shadow, thick + 1.0f);
        dl->AddLine(p0, p1, col, thick);
    }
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
    {
        static auto s_lastFrameTime = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - s_lastFrameTime).count();
        s_lastFrameTime = now;
        if (dt < 0.0001f) dt = 0.0001f;
        if (dt > 0.25f) dt = 0.25f;
        io.DeltaTime = dt;
    }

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

    // Drain thread-safe keyboard & UTF-8 text input queues into ImGui.
    // If a key receives down+up in the same frame (e.g. iOS/Android soft keyboard Backspace/Enter),
    // defer the key-up to the next frame so ImGui always observes at least 1 frame of KeysDown=true.
    {
        std::lock_guard<std::mutex> lock(g_inputMutex);
        bool pressedThisFrame[512] = {};
        int deferredCount = 0;
        QueuedKey deferred[64];
        for (int i = 0; i < g_keyQueueCount; ++i) {
            int k = g_keyQueue[i].sampKey;
            bool down = g_keyQueue[i].pressed;
            if (!down && k > 0 && k < 512 && pressedThisFrame[k]) {
                if (deferredCount < 64) {
                    deferred[deferredCount++] = g_keyQueue[i];
                }
                continue;
            }
            if (k > 0 && k < 512) {
                io.KeysDown[k] = down;
                if (down) pressedThisFrame[k] = true;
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
                        g_dialogScrollToSelected = true;
                    } else if (k == SAMP_KEY_DOWN && g_selectedListItem + 1 < g_dialogRowCount) {
                        g_selectedListItem++;
                        g_dialogScrollToSelected = true;
                    }
                } else if (g_chatInputOpen) {
                    if (k == SAMP_KEY_ESCAPE || k == SAMP_KEY_F6) {
                        g_chatInputOpen = false;
                        g_chatInputBuf[0] = '\0';
                        g_chatHistoryIdx = -1;
                        io.KeysDown[SAMP_KEY_ESCAPE] = false;
                    } else if (k == SAMP_KEY_UP) {
                        StepChatHistory(1);
                    } else if (k == SAMP_KEY_DOWN) {
                        StepChatHistory(-1);
                    } else if (k == SAMP_KEY_ENTER) {
                        g_chatSubmitFromKey = true;
                        io.KeysDown[SAMP_KEY_ENTER] = false;
                    }
                }
            }
        }
        g_keyQueueCount = deferredCount;
        for (int i = 0; i < deferredCount; ++i) {
            g_keyQueue[i] = deferred[i];
        }

        if (g_textQueueLen > 0) {
            g_textQueue[g_textQueueLen] = '\0';
            io.AddInputCharactersUTF8(g_textQueue);
            g_textQueueLen = 0;
        }
    }

    // Execute UI-thread deferred RakNet / CFileMgr actions safely on the game thread
    if (g_pendingCancelTdSelect.exchange(false, std::memory_order_acq_rel)) {
        if (g_onTextDrawClick) g_onTextDrawClick(0xFFFF);
    }
    if (g_pendingSaveMicHud.exchange(false, std::memory_order_acq_rel)) {
        SaveVoiceMicHudConfig();
    }

    ImGui::NewFrame();

    if (CAdjustableHUD::GetInstance() != nullptr) {
        // Inside GTA:SA Pause -> Options -> Controls -> Change Button Position:
        // render ONLY the Mic HUD icon & live size/position editor on top of AdjustableHUD.
        DrawVoiceMicHud((float)screenWidth, (float)screenHeight);
        ImGui::Render();
        g_wantCaptureMouse = io.WantCaptureMouse;
        RenderDrawDataRW(ImGui::GetDrawData());
        return;
    }

    const bool hideAllOverlay = g_hideHudHeld || CinematicCam::IsCleanHideEnabled();
    if (!hideAllOverlay) {
        DrawNametags();
        DrawTextLabels3D();
        DrawTextDraws((float)screenWidth, (float)screenHeight);
        DrawGameText((float)screenWidth, (float)screenHeight);
        DrawHitmarker((float)screenWidth, (float)screenHeight, io.DeltaTime);
    }
    {
        KillFxHudBanner kb = RealLifeProtocols::GetKillFxBanner();
        if (kb.active) {
            if (kb.generation != g_rw.killFxGen) {
                g_rw.killFxGen = kb.generation;
                g_rw.killFxTier = 0;
                g_rw.killFxFrame = 0;
                g_rw.killFxMissing = false;
            }
            if (!g_rw.killFxMissing && (kb.tier != g_rw.killFxTier || kb.frameIndex != g_rw.killFxFrame)) {
                static std::vector<uint8_t> s_killFxRgba;
                int fw = 0, fh = 0;
                if (RealLifeProtocols::DecodeKillFxFrameRgba(kb.tier, kb.frameIndex, fw, fh, s_killFxRgba)) {
                    auto nextPow2 = [](int v) -> int {
                        int p = 1;
                        while (p < v && p < 2048) p <<= 1;
                        return p;
                    };
                    const int texW = nextPow2(fw);
                    const int texH = nextPow2(fh);
                    RwImage *img = RwImageCreate(texW, texH, 32);
                    if (img) {
                        if (RwImageAllocatePixels(img) && img->cpPixels) {
                            memset(img->cpPixels, 0, (size_t)img->stride * (size_t)img->height);
                            RwUInt8 *dst = img->cpPixels;
                            const int copyW = (fw < texW) ? fw : texW;
                            const int copyH = (fh < texH) ? fh : texH;
                            const int srcRowBytes = fw * 4;
                            const int copyRowBytes = copyW * 4;
                            for (int y = 0; y < copyH; ++y) {
                                memcpy(dst, s_killFxRgba.data() + srcRowBytes * y, copyRowBytes);
                                dst += img->stride;
                            }
                            if (!g_rw.killFxRaster || g_rw.killFxTexW != texW || g_rw.killFxTexH != texH) {
                                if (g_rw.killFxRaster) {
                                    RwRasterDestroy(g_rw.killFxRaster);
                                    g_rw.killFxRaster = nullptr;
                                }
                                RwInt32 rw = 0, rh = 0, rd = 0, rflags = 0;
                                RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &rw, &rh, &rd, &rflags);
                                if (rw == texW && rh == texH) {
                                    g_rw.killFxRaster = RwRasterCreate(rw, rh, rd, rflags);
                                    g_rw.killFxTexW = texW;
                                    g_rw.killFxTexH = texH;
                                }
                            }
                            if (g_rw.killFxRaster) {
                                g_rw.killFxRaster = RwRasterSetFromImage(g_rw.killFxRaster, img);
                            }
                        }
                        RwImageDestroy(img);
                    }
                    g_rw.killFxW = fw;
                    g_rw.killFxH = fh;
                    g_rw.killFxTier = kb.tier;
                    g_rw.killFxFrame = kb.frameIndex;
                } else if (kb.frameIndex <= 1) {
                    g_rw.killFxMissing = true;
                }
            }

            ImDrawList *dl = ImGui::GetForegroundDrawList();
            if (dl) {
                if (g_rw.killFxRaster && !g_rw.killFxMissing && g_rw.killFxW > 0 && g_rw.killFxH > 0) {
                    const float aspect = (float)g_rw.killFxW / (float)g_rw.killFxH;
                    const float drawH = (float)screenHeight * 0.22f * kb.scale;
                    const float drawW = drawH * aspect;
                    const float cx = (float)screenWidth * 0.50f;
                    const float cy = (float)screenHeight * 0.84f;
                    const ImVec2 topLeft(cx - drawW * 0.5f, cy - drawH * 0.5f);
                    const ImVec2 botRight(cx + drawW * 0.5f, cy + drawH * 0.5f);
                    const ImVec2 uv1(
                        g_rw.killFxTexW > 0 ? (float)g_rw.killFxW / (float)g_rw.killFxTexW : 1.0f,
                        g_rw.killFxTexH > 0 ? (float)g_rw.killFxH / (float)g_rw.killFxTexH : 1.0f);
                    dl->AddImage((ImTextureID)g_rw.killFxRaster, topLeft, botRight,
                                 ImVec2(0.0f, 0.0f), uv1,
                                 IM_COL32(255, 255, 255, 255));
                } else if (kb.alpha > 0.01f) {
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
    }
    if (!SampPauseMenu::IsOpen()) {
        if (!CinematicCam::IsCleanHideEnabled()) {
            DrawChatWindow((float)screenWidth, (float)screenHeight);
        }
        if (!g_hideHudHeld && !CinematicCam::IsCleanHideEnabled()) {
            DrawStatusPill((float)screenWidth);
            if (g_killFeedVisible) {
                DrawKillFeed((float)screenWidth);
            }
        }
    }
    DrawScoreboard((float)screenWidth, (float)screenHeight);
    DrawDialogModal((float)screenWidth, (float)screenHeight);
    DrawObjectEditorPanel((float)screenWidth, (float)screenHeight);
    DrawClassSelectionBar((float)screenWidth, (float)screenHeight);
    DrawCefDownloadCard((float)screenWidth, (float)screenHeight);

    if (!g_hideHudHeld && !SampPauseMenu::IsOpen()) {
        Minimap3D::Render(screenWidth, screenHeight);
        DrawVoiceMicHud((float)screenWidth, (float)screenHeight);
        DrawTopRightHud((float)screenWidth, (float)screenHeight);
        DrawQuickbarHud((float)screenWidth, (float)screenHeight);
#if defined(__ANDROID__) || defined(__APPLE__)
        DrawQuickKeysBar((float)screenWidth, (float)screenHeight);
        DrawPassengerRideButton((float)screenWidth, (float)screenHeight);
#endif
    }

    if (SampPauseMenu::IsOpen()) {
        SampPauseMenu::Render((float)screenWidth, (float)screenHeight,
                              g_stats.hostName, g_stats.localPlayerId);
    }

    ImGui::Render();
    g_wantCaptureMouse = io.WantCaptureMouse || g_dialog.active || g_chatInputOpen || SampPauseMenu::IsOpen();
    bool needSoftKb = g_chatInputOpen ||
                      (g_dialog.active && (g_dialog.style == 1 || g_dialog.style == 3));
    SyncSoftKeyboard(needSoftKb);

    bool imguiOnTop = g_dialog.active || g_chatInputOpen || g_scoreboardOpen || g_objEdit.active ||
                      SampPauseMenu::IsOpen();
    if (imguiOnTop) {
        SampHook_OnRenderCef2D(screenWidth, screenHeight);
        RenderDrawDataRW(ImGui::GetDrawData());
    } else {
        RenderDrawDataRW(ImGui::GetDrawData());
        SampHook_OnRenderCef2D(screenWidth, screenHeight);
    }
}

static bool g_overlayOwnsPointer[10] = {};

bool OnTouch(int actionType, int pointerId, int x, int y) {
    if (!SampPauseMenu::IsOpen()) {
        if (HandleVoiceMicTouch(actionType, pointerId, x, y)) {
            return true;
        }
        if (HandleTopRightHudTouch(actionType, pointerId, x, y)) {
            return true;
        }
        if (HandleQuickbarTouch(actionType, pointerId, x, y)) {
            return true;
        }
#if defined(__ANDROID__) || defined(__APPLE__)
        if (HandlePassengerBtnTouch(actionType, pointerId, x, y)) {
            return true;
        }
        if (HandleQuickKeysTouch(actionType, pointerId, x, y)) {
            return true;
        }
#endif
    }
    bool validSlot = (pointerId >= 0 && pointerId < 10);
    bool modalActive = (g_dialog.active || g_chatInputOpen || g_voiceMicHud.editMode ||
                        g_scoreboardOpen || g_objEdit.active || g_tdSelectActive ||
                        SampPauseMenu::IsOpen() ||
                        (g_classSelectActive && !OmpCefHandshake::HasFocusedBrowser()));

    // If a touch started on the game world before a modal opened, let its UP/CANCEL pass through
    // to GTA:SA's touch layer so the touch slot never stays stuck DOWN forever.
    if (validSlot && (actionType == 1 || actionType == 4)) {
        bool owned = g_overlayOwnsPointer[pointerId];
        g_overlayOwnsPointer[pointerId] = false;
        if (pointerId == 0) {
            g_touchX = (float)x;
            g_touchY = (float)y;
            g_touchDown = false;
            g_pendingClickUp = true;
        }
        return owned;
    }

    if (pointerId != 0) {
        if (actionType == 2 && validSlot) {
            g_overlayOwnsPointer[pointerId] = modalActive;
        }
        return validSlot ? g_overlayOwnsPointer[pointerId] : modalActive;
    }

    g_touchX = (float)x;
    g_touchY = (float)y;

    // actionType: 2=down, 3=move, 1=up, 4=cancel
    if (actionType == 2) {
        g_touchDown = true;
        g_pendingClickDown = true;
    }

    bool consume = false;
    if (CAdjustableHUD::GetInstance() != nullptr) {
        // Let GTA:SA's AdjustableHUD handle all touches outside our Mic Size/X/Y panel.
        bool insidePanel = g_voiceMicHud.panelOpen &&
                           (float)x >= g_voiceMicHud.panelMinX && (float)x <= g_voiceMicHud.panelMaxX &&
                           (float)y >= g_voiceMicHud.panelMinY && (float)y <= g_voiceMicHud.panelMaxY;
        consume = insidePanel || g_wantCaptureMouse;
    } else if (modalActive) {
        consume = true; // Modal dialog, chat/cmd input, or Mic HUD editor captures touches
    } else if (x < (int)(g_screenW * 0.45f) && y < (int)(g_screenH * 0.36f)) {
        // Check if touch is inside the top-left chat control area
        consume = g_wantCaptureMouse;
    }

    if (actionType == 2 && validSlot) {
        g_overlayOwnsPointer[pointerId] = consume;
    } else if (actionType == 3 && validSlot) {
        consume = g_overlayOwnsPointer[pointerId];
    }
    return consume;
}

bool OnKeyEvent(int sampKey, bool pressed) {
    if (sampKey == SAMP_KEY_NONE) return false;

    // Route all keys directly to the Khmer Pause Menu while it is open
    if (SampPauseMenu::IsOpen()) {
        return SampPauseMenu::OnKeyEvent(sampKey, pressed);
    }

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

    // B: push-to-talk for SampVoice on PC (hold B to speak, release to stop)
    if (sampKey == SAMP_KEY_B && !g_dialog.active && !g_chatInputOpen && !IsMicHudEditing()) {
        if (SampVoiceClient::IsConnected() && !SampVoiceClient::IsServerMuted()) {
            SampVoiceClient::SetTalking(pressed);
            return true;
        }
        return false;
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
            g_pendingCancelTdSelect.store(true, std::memory_order_release);
            return true;
        }
        if (sampKey == SAMP_KEY_ESCAPE && g_voiceMicHud.editMode) {
            g_pendingSaveMicHud.store(true, std::memory_order_release);
            g_voiceMicHud.editMode = false;
            g_voiceMicHud.dragging = false;
            return true;
        }
        if (sampKey == SAMP_KEY_ESCAPE && g_scoreboardOpen) {
            g_scoreboardOpen = false;
            return true;
        }
        if (sampKey == SAMP_KEY_ESCAPE && !gMobileMenu.IsActive() && !OmpCefHandshake::HasFocusedBrowser()) {
            SampPauseMenu::Open();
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

void *GetMobileIconTexture(const char *spriteName) {
    if (!spriteName || !spriteName[0]) return nullptr;

    std::string key;
    key.reserve(32);
    for (const char *p = spriteName; *p; ++p) {
        key.push_back((char)tolower((unsigned char)*p));
    }

    auto it = g_mobileIconCache.find(key);
    if (it != g_mobileIconCache.end()) {
        return it->second;
    }

    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    bool decoded = false;

    // 1. Check optional runtime PNG override on disk: texdb/mobile_icons/<name>.png
    {
        char relPath[160];
        snprintf(relPath, sizeof(relPath), "texdb/mobile_icons/%s.png", spriteName);
        CFileMgr::SetDir("");
        u_native fd = CFileMgr::OpenFile(relPath, "rb");
        if (fd == 0 && strcmp(spriteName, key.c_str()) != 0) {
            snprintf(relPath, sizeof(relPath), "texdb/mobile_icons/%s.png", key.c_str());
            fd = CFileMgr::OpenFile(relPath, "rb");
        }
        if (fd != 0) {
            int32 fileSize = CFileMgr::GetTotalSize(fd);
            if (fileSize >= 33 && fileSize <= 4 * 1024 * 1024) {
                std::vector<uint8_t> raw((size_t)fileSize);
                int32 nread = CFileMgr::ReadBytes(fd, (char *)raw.data(), fileSize);
                if (nread == fileSize) {
                    decoded = RealLifeProtocols::DecodePngRgba(raw.data(), raw.size(), w, h, rgba);
                }
            }
            CFileMgr::CloseFile(fd);
        }
    }

    // 2. Fall back to embedded GTA V / FiveM Tactical icon pack
    if (!decoded) {
        for (size_t i = 0; i < samp_mobile_icons::kEmbeddedIconCount; ++i) {
            const auto &entry = samp_mobile_icons::kEmbeddedIcons[i];
            if (strcasecmp(entry.name, spriteName) == 0) {
                decoded = RealLifeProtocols::DecodePngRgba(entry.data, entry.size, w, h, rgba);
                break;
            }
        }
    }

    RwTexture *tex = nullptr;
    if (decoded && w > 0 && h > 0 && rgba.size() == (size_t)w * (size_t)h * 4) {
        RwImage *img = RwImageCreate(w, h, 32);
        if (img) {
            if (RwImageAllocatePixels(img) && img->cpPixels) {
                const size_t rowBytes = (size_t)w * 4;
                for (int y = 0; y < h; ++y) {
                    memcpy(img->cpPixels + (size_t)y * (size_t)img->stride,
                           rgba.data() + (size_t)y * rowBytes, rowBytes);
                }
                RwInt32 rw = 0, rh = 0, rd = 0, rflags = 0;
                RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &rw, &rh, &rd, &rflags);
                if (RwRaster *raster = RwRasterCreate(rw, rh, rd, rflags)) {
                    raster = RwRasterSetFromImage(raster, img);
                    if (raster) {
                        tex = RwTextureCreate(raster);
                        if (tex) {
                            RwTextureSetName(tex, spriteName);
                            RwTextureSetFilterMode(tex, rwFILTERLINEAR);
                            RwTextureSetAddressing(tex, rwTEXTUREADDRESSCLAMP);
                        } else {
                            RwRasterDestroy(raster);
                        }
                    }
                }
            }
            RwImageDestroy(img);
        }
    }

    g_mobileIconCache.emplace(std::move(key), tex);
    return tex;
}

void *GetLoadingScreenTexture() {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    bool decoded = false;

    // 1. Check optional runtime override on disk: reallife/loading_screen.png
    {
        CFileMgr::SetDir("");
        u_native fd = CFileMgr::OpenFile("reallife/loading_screen.png", "rb");
        if (fd != 0) {
            int32 fileSize = CFileMgr::GetTotalSize(fd);
            if (fileSize >= 33 && fileSize <= 8 * 1024 * 1024) {
                std::vector<uint8_t> raw((size_t)fileSize);
                int32 nread = CFileMgr::ReadBytes(fd, (char *)raw.data(), fileSize);
                if (nread == fileSize) {
                    decoded = RealLifeProtocols::DecodePngRgba(raw.data(), raw.size(), w, h, rgba);
                }
            }
            CFileMgr::CloseFile(fd);
        }
    }

    // 2. Fall back to embedded Real Life Roleplay loading screen PNG
    if (!decoded) {
        decoded = RealLifeProtocols::DecodePngRgba(
            samp_loading_screen::kLoadingScreenPng,
            samp_loading_screen::kLoadingScreenPngSize, w, h, rgba);
    }

    if (!decoded || w <= 0 || h <= 0 || rgba.size() != (size_t)w * (size_t)h * 4) {
        return nullptr;
    }

    RwTexture *tex = nullptr;
    RwImage *img = RwImageCreate(w, h, 32);
    if (img) {
        if (RwImageAllocatePixels(img) && img->cpPixels) {
            const size_t rowBytes = (size_t)w * 4;
            for (int y = 0; y < h; ++y) {
                memcpy(img->cpPixels + (size_t)y * (size_t)img->stride,
                       rgba.data() + (size_t)y * rowBytes, rowBytes);
            }
            RwInt32 rw = 0, rh = 0, rd = 0, rflags = 0;
            RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &rw, &rh, &rd, &rflags);
            if (RwRaster *raster = RwRasterCreate(rw, rh, rd, rflags)) {
                raster = RwRasterSetFromImage(raster, img);
                if (raster) {
                    tex = RwTextureCreate(raster);
                    if (tex) {
                        RwTextureSetName(tex, "rl_loadsc");
                        RwTextureSetFilterMode(tex, rwFILTERLINEAR);
                        RwTextureSetAddressing(tex, rwTEXTUREADDRESSCLAMP);
                    } else {
                        RwRasterDestroy(raster);
                    }
                }
            }
        }
        RwImageDestroy(img);
    }
    return tex;
}

bool ToggleDebugHud() {
    g_debugHudVisible = !g_debugHudVisible;
    return g_debugHudVisible;
}

bool IsDebugHudVisible() {
    return g_debugHudVisible;
}

} // namespace SampOverlay
