// Zero-dependency native Windows Discord Rich Presence + Voice Channel Overlay (IPC Named Pipe).
// Talks directly to \\.\pipe\discord-ipc-0..9 on a background thread (zero FPS impact),
// handles OAuth2 token persistence in SAMP/discord_vc.ini, subscribes to Discord VC events
// (VOICE_CHANNEL_SELECT, VOICE_STATE_*, SPEAKING_START/STOP), and downloads circular-masked
// 64x64 Discord avatars via WinHTTP + libpng.

#include "reallife/DiscordRpc.h"

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#include "png.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace DiscordRpc {

namespace {

// ---------------------------------------------------------------------------
// Minimal -fno-exceptions JSON Parser (supports UTF-8 \uXXXX escapes)
// ---------------------------------------------------------------------------
struct JsonVal {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool b = false;
    double n = 0.0;
    std::string s;
    std::vector<JsonVal> arr;
    std::vector<std::pair<std::string, JsonVal>> obj;

    const JsonVal *Get(const char *key) const {
        if (type != Object) return nullptr;
        for (const auto &kv : obj) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }

    std::string GetString(const char *key, const char *def = "") const {
        const JsonVal *v = Get(key);
        if (!v || v->type != String) return def;
        return v->s;
    }

    bool GetBool(const char *key, bool def = false) const {
        const JsonVal *v = Get(key);
        if (!v || v->type != Bool) return def;
        return v->b;
    }

    bool IsNull() const { return type == Null; }
};

struct JsonParser {
    const char *p = nullptr;
    const char *end = nullptr;

    void SkipWs() {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
    }

    static void AppendUtf8(std::string &out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back((char)cp);
        } else if (cp <= 0x7FF) {
            out.push_back((char)(0xC0 | ((cp >> 6) & 0x1F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back((char)(0xE0 | ((cp >> 12) & 0x0F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp <= 0x10FFFF) {
            out.push_back((char)(0xF0 | ((cp >> 18) & 0x07)));
            out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
    }

    bool ParseHex4(uint32_t &out) {
        if (p + 4 > end) return false;
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = p[i];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= (uint32_t)(c - '0');
            else if (c >= 'a' && c <= 'f') v |= (uint32_t)(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= (uint32_t)(c - 'A' + 10);
            else return false;
        }
        p += 4;
        out = v;
        return true;
    }

    bool ParseString(std::string &out) {
        if (p >= end || *p != '"') return false;
        ++p;
        out.clear();
        while (p < end) {
            char c = *p++;
            if (c == '"') return true;
            if (c == '\\') {
                if (p >= end) return false;
                char e = *p++;
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        uint32_t cp = 0;
                        if (!ParseHex4(cp)) return false;
                        if (cp >= 0xD800 && cp <= 0xDBFF && p + 6 <= end && p[0] == '\\' && p[1] == 'u') {
                            p += 2;
                            uint32_t lo = 0;
                            if (ParseHex4(lo) && lo >= 0xDC00 && lo <= 0xDFFF) {
                                cp = 0x10000 + (((cp - 0xD800) << 10) | (lo - 0xDC00));
                            }
                        }
                        AppendUtf8(out, cp);
                        break;
                    }
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool ParseValue(JsonVal &out, int depth = 0) {
        if (depth > 32) return false;
        SkipWs();
        if (p >= end) return false;
        char c = *p;
        if (c == '"') {
            out.type = JsonVal::String;
            return ParseString(out.s);
        }
        if (c == '{') {
            ++p;
            out.type = JsonVal::Object;
            SkipWs();
            if (p < end && *p == '}') { ++p; return true; }
            while (p < end) {
                SkipWs();
                std::string k;
                if (!ParseString(k)) return false;
                SkipWs();
                if (p >= end || *p != ':') return false;
                ++p;
                JsonVal v;
                if (!ParseValue(v, depth + 1)) return false;
                out.obj.emplace_back(std::move(k), std::move(v));
                SkipWs();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == '}') { ++p; return true; }
                return false;
            }
            return false;
        }
        if (c == '[') {
            ++p;
            out.type = JsonVal::Array;
            SkipWs();
            if (p < end && *p == ']') { ++p; return true; }
            while (p < end) {
                JsonVal v;
                if (!ParseValue(v, depth + 1)) return false;
                out.arr.emplace_back(std::move(v));
                SkipWs();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == ']') { ++p; return true; }
                return false;
            }
            return false;
        }
        if (p + 4 <= end && memcmp(p, "true", 4) == 0) {
            p += 4; out.type = JsonVal::Bool; out.b = true; return true;
        }
        if (p + 5 <= end && memcmp(p, "false", 5) == 0) {
            p += 5; out.type = JsonVal::Bool; out.b = false; return true;
        }
        if (p + 4 <= end && memcmp(p, "null", 4) == 0) {
            p += 4; out.type = JsonVal::Null; return true;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            char *numEnd = nullptr;
            out.n = strtod(p, &numEnd);
            if (!numEnd || numEnd == p) return false;
            p = numEnd;
            out.type = JsonVal::Number;
            return true;
        }
        return false;
    }
};

static bool ParseJson(const std::string &str, JsonVal &out) {
    JsonParser jp;
    jp.p = str.data();
    jp.end = str.data() + str.size();
    return jp.ParseValue(out);
}

static std::string JsonEscape(const std::string &s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c < 0x20) out += ' ';
        else out += (char)c;
    }
    return out;
}

static std::string UrlEncode(const std::string &s) {
    static const char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back((char)c);
        } else {
            out.push_back('%');
            out.push_back(kHex[(c >> 4) & 0xF]);
            out.push_back(kHex[c & 0xF]);
        }
    }
    return out;
}

static uint32_t HashFallbackColor(const std::string &userId) {
    static const uint32_t kPalette[] = {
        0x5865F2FF, // Blurple
        0x57F287FF, // Green
        0xFEE75CFF, // Yellow
        0xEB459EFF, // Fuchsia
        0xED4245FF, // Red
        0x3BA55DFF, // Emerald
        0xFAA61AFF, // Amber
        0x00AFF4FF, // Cyan
    };
    uint32_t h = 2166136261u;
    for (unsigned char c : userId) {
        h ^= c;
        h *= 16777619u;
    }
    return kPalette[h % (sizeof(kPalette) / sizeof(kPalette[0]))];
}

// ---------------------------------------------------------------------------
// Config Persistence (SAMP/discord_vc.ini)
// ---------------------------------------------------------------------------
struct DiscordVcIni {
    bool enabled = true;
    std::string clientId;
    std::string clientSecret;
    std::string redirectUri = "http://127.0.0.1";
    std::string tokenExchangeUrl; // optional backend endpoint instead of local client_secret
    std::string accessToken;
    std::string refreshToken;
    float posX = 0.014f;
    float posY = 0.36f;
    float scale = 1.0f;
    int maxUsers = 8;
};

static std::string GetDiscordVcIniPath() {
    std::string base;
    if (const char *envData = getenv("GTASA_DATA")) {
        if (envData[0]) base = envData;
    }
    if (base.empty()) {
        if (const char *localApp = getenv("LOCALAPPDATA")) {
            if (localApp[0]) {
                base = std::string(localApp) + "\\RealLifeRoleplay";
            }
        }
    }
    if (base.empty()) base = ".";
    std::string sampDir = base + "\\SAMP";
    CreateDirectoryA(base.c_str(), nullptr);
    CreateDirectoryA(sampDir.c_str(), nullptr);
    return sampDir + "\\discord_vc.ini";
}

static std::string TrimStr(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}

static void SaveDiscordVcIni(const DiscordVcIni &cfg) {
    std::string path = GetDiscordVcIniPath();
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return;
    fprintf(f,
            "# Real Life Roleplay — PC Discord Voice Channel Overlay\n"
            "# Set client_secret from your Discord Developer Application (with redirect_uri=http://127.0.0.1)\n"
            "# then type /dvc auth in-game once to authorize. Tokens are cached automatically.\n"
            "enabled=%d\n"
            "client_id=%s\n"
            "client_secret=%s\n"
            "redirect_uri=%s\n"
            "token_exchange_url=%s\n"
            "access_token=%s\n"
            "refresh_token=%s\n"
            "pos_x=%.4f\n"
            "pos_y=%.4f\n"
            "scale=%.2f\n"
            "max_users=%d\n",
            cfg.enabled ? 1 : 0,
            cfg.clientId.c_str(),
            cfg.clientSecret.c_str(),
            cfg.redirectUri.c_str(),
            cfg.tokenExchangeUrl.c_str(),
            cfg.accessToken.c_str(),
            cfg.refreshToken.c_str(),
            cfg.posX,
            cfg.posY,
            cfg.scale,
            cfg.maxUsers);
    fclose(f);
}

static void LoadDiscordVcIni(DiscordVcIni &cfg, const std::string &defaultAppId) {
    cfg.clientId = defaultAppId;
    std::string path = GetDiscordVcIniPath();
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) {
        SaveDiscordVcIni(cfg);
        return;
    }
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        std::string s = TrimStr(line);
        if (s.empty() || s[0] == '#' || s[0] == ';') continue;
        size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string k = TrimStr(s.substr(0, eq));
        std::string v = TrimStr(s.substr(eq + 1));
        if (k == "enabled") cfg.enabled = (atoi(v.c_str()) != 0);
        else if (k == "client_id" && !v.empty()) cfg.clientId = v;
        else if (k == "client_secret") cfg.clientSecret = v;
        else if (k == "redirect_uri" && !v.empty()) cfg.redirectUri = v;
        else if (k == "token_exchange_url") cfg.tokenExchangeUrl = v;
        else if (k == "access_token") cfg.accessToken = v;
        else if (k == "refresh_token") cfg.refreshToken = v;
        else if (k == "pos_x") cfg.posX = std::max(0.0f, std::min(0.95f, (float)atof(v.c_str())));
        else if (k == "pos_y") cfg.posY = std::max(0.0f, std::min(0.95f, (float)atof(v.c_str())));
        else if (k == "scale") cfg.scale = std::max(0.6f, std::min(2.0f, (float)atof(v.c_str())));
        else if (k == "max_users") cfg.maxUsers = std::max(1, std::min(kMaxVoiceMembers, atoi(v.c_str())));
    }
    fclose(f);
}

// ---------------------------------------------------------------------------
// WinHTTP helpers (HTTPS GET for Discord CDN avatars & POST for OAuth2 token)
// ---------------------------------------------------------------------------
static bool HttpRequest(const wchar_t *method, const std::string &url,
                        const std::string &contentType, const std::string &body,
                        std::vector<uint8_t> &outResp, int &outStatus) {
    outResp.clear();
    outStatus = 0;

    int wlen = MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, nullptr, 0);
    if (wlen <= 1) return false;
    std::wstring wurl((size_t)wlen - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, &wurl[0], wlen);

    URL_COMPONENTS uc = {};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {};
    wchar_t path[1024] = {};
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(wurl.c_str(), (DWORD)wurl.size(), 0, &uc)) return false;

    HINTERNET hSession = WinHttpOpen(L"RealLifeSA-DiscordVC/1.0",
                                     WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return false;

    WinHttpSetTimeouts(hSession, 4000, 4000, 5000, 6000);

    HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hReq = WinHttpOpenRequest(hConnect, method, path, nullptr,
                                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hReq) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    std::wstring hdrs;
    if (!contentType.empty()) {
        int clen = MultiByteToWideChar(CP_UTF8, 0, contentType.c_str(), -1, nullptr, 0);
        if (clen > 1) {
            std::wstring wct((size_t)clen - 1, L'\0');
            MultiByteToWideChar(CP_UTF8, 0, contentType.c_str(), -1, &wct[0], clen);
            hdrs = L"Content-Type: " + wct + L"\r\n";
        }
    }

    BOOL ok = WinHttpSendRequest(
        hReq,
        hdrs.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : hdrs.c_str(),
        hdrs.empty() ? 0 : (DWORD)hdrs.size(),
        body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.data(),
        (DWORD)body.size(),
        (DWORD)body.size(),
        0);

    if (ok) ok = WinHttpReceiveResponse(hReq, nullptr);
    if (ok) {
        DWORD status = 0;
        DWORD statusSize = sizeof(status);
        if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
            outStatus = (int)status;
        }
        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
            if (outResp.size() + avail > 2 * 1024 * 1024) break;
            size_t oldSz = outResp.size();
            outResp.resize(oldSz + avail);
            DWORD read = 0;
            if (!WinHttpReadData(hReq, outResp.data() + oldSz, avail, &read) || read == 0) {
                outResp.resize(oldSz);
                break;
            }
            outResp.resize(oldSz + read);
        }
    }

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return ok != FALSE && outStatus >= 200 && outStatus < 300;
}

// ---------------------------------------------------------------------------
// PNG Memory Decoder (libpng) -> 64x64 Circular-Masked RGBA
// ---------------------------------------------------------------------------
struct PngMemReader {
    const uint8_t *data = nullptr;
    size_t size = 0;
    size_t offset = 0;
};

static void PngReadCallback(png_structp pngPtr, png_bytep dst, png_size_t len) {
    PngMemReader *r = (PngMemReader *)png_get_io_ptr(pngPtr);
    if (!r || r->offset + len > r->size) {
        png_error(pngPtr, "EOF");
        return;
    }
    memcpy(dst, r->data + r->offset, len);
    r->offset += len;
}

static bool DecodePngToCircular64(const std::vector<uint8_t> &pngBytes, std::vector<uint8_t> &outRgba) {
    if (pngBytes.size() < 8 || png_sig_cmp(pngBytes.data(), 0, 8) != 0) return false;

    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png) return false;
    png_infop info = png_create_info_struct(png);
    if (!info) {
        png_destroy_read_struct(&png, nullptr, nullptr);
        return false;
    }

    std::vector<uint8_t> raw;
    png_uint_32 srcW = 0, srcH = 0;

    if (setjmp(png_jmpbuf(png))) {
        png_destroy_read_struct(&png, &info, nullptr);
        return false;
    }

    PngMemReader reader{ pngBytes.data(), pngBytes.size(), 0 };
    png_set_read_fn(png, &reader, PngReadCallback);
    png_read_info(png, info);

    int bitDepth = 0, colorType = 0;
    png_get_IHDR(png, info, &srcW, &srcH, &bitDepth, &colorType, nullptr, nullptr, nullptr);
    if (srcW == 0 || srcH == 0 || srcW > 1024 || srcH > 1024) {
        png_destroy_read_struct(&png, &info, nullptr);
        return false;
    }

    if (bitDepth == 16) png_set_strip_16(png);
    if (colorType == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
    if (colorType == PNG_COLOR_TYPE_GRAY && bitDepth < 8) png_set_expand_gray_1_2_4_to_8(png);
    if (png_get_valid(png, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
    if (colorType == PNG_COLOR_TYPE_RGB || colorType == PNG_COLOR_TYPE_GRAY || colorType == PNG_COLOR_TYPE_PALETTE) {
        png_set_filler(png, 0xFF, PNG_FILLER_AFTER);
    }
    if (colorType == PNG_COLOR_TYPE_GRAY || colorType == PNG_COLOR_TYPE_GRAY_ALPHA) {
        png_set_gray_to_rgb(png);
    }
    png_read_update_info(png, info);

    raw.resize((size_t)srcW * (size_t)srcH * 4);
    std::vector<png_bytep> rows(srcH);
    for (png_uint_32 y = 0; y < srcH; ++y) {
        rows[y] = raw.data() + (size_t)y * srcW * 4;
    }
    png_read_image(png, rows.data());
    png_destroy_read_struct(&png, &info, nullptr);

    // Bilinear resample to kAvatarSize x kAvatarSize + smooth anti-aliased circular mask
    outRgba.resize((size_t)kAvatarSize * kAvatarSize * 4);
    const float half = (float)kAvatarSize * 0.5f;
    const float radius = half - 1.0f;

    for (int y = 0; y < kAvatarSize; ++y) {
        float sy = ((float)y + 0.5f) * (float)srcH / (float)kAvatarSize - 0.5f;
        int y0 = std::max(0, std::min((int)srcH - 1, (int)floorf(sy)));
        int y1 = std::max(0, std::min((int)srcH - 1, y0 + 1));
        float fy = std::max(0.0f, std::min(1.0f, sy - (float)y0));

        for (int x = 0; x < kAvatarSize; ++x) {
            float sx = ((float)x + 0.5f) * (float)srcW / (float)kAvatarSize - 0.5f;
            int x0 = std::max(0, std::min((int)srcW - 1, (int)floorf(sx)));
            int x1 = std::max(0, std::min((int)srcW - 1, x0 + 1));
            float fx = std::max(0.0f, std::min(1.0f, sx - (float)x0));

            const uint8_t *p00 = &raw[((size_t)y0 * srcW + x0) * 4];
            const uint8_t *p10 = &raw[((size_t)y0 * srcW + x1) * 4];
            const uint8_t *p01 = &raw[((size_t)y1 * srcW + x0) * 4];
            const uint8_t *p11 = &raw[((size_t)y1 * srcW + x1) * 4];

            float rgba[4];
            for (int c = 0; c < 4; ++c) {
                float top = p00[c] * (1.0f - fx) + p10[c] * fx;
                float bot = p01[c] * (1.0f - fx) + p11[c] * fx;
                rgba[c] = top * (1.0f - fy) + bot * fy;
            }

            float dx = ((float)x + 0.5f) - half;
            float dy = ((float)y + 0.5f) - half;
            float dist = sqrtf(dx * dx + dy * dy);
            float mask = 1.0f;
            if (dist >= radius + 0.75f) mask = 0.0f;
            else if (dist > radius - 0.75f) mask = (radius + 0.75f - dist) / 1.5f;

            uint8_t *dst = &outRgba[((size_t)y * kAvatarSize + x) * 4];
            dst[0] = (uint8_t)std::max(0.0f, std::min(255.0f, rgba[0]));
            dst[1] = (uint8_t)std::max(0.0f, std::min(255.0f, rgba[1]));
            dst[2] = (uint8_t)std::max(0.0f, std::min(255.0f, rgba[2]));
            dst[3] = (uint8_t)std::max(0.0f, std::min(255.0f, rgba[3] * mask));
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Shared State
// ---------------------------------------------------------------------------
struct PresenceState {
    bool connected = false;
    bool spawned = false;
    std::string playerName;
    uint16_t playerId = 0;
    std::string serverName;
    int onlinePlayers = 0;
    uint64_t version = 0;
};

struct InternalVcMember {
    std::string userId;
    std::string displayName;
    std::string avatarHash;
    std::string avatarKey;
    bool speaking = false;
    bool muted = false;
    bool deafened = false;
};

static std::mutex g_mtx;
static std::string g_appId;
static DiscordVcIni g_vcCfg;
static PresenceState g_state;
static int64_t g_startTimestamp = 0;
static std::atomic<bool> g_running{false};
static std::atomic<bool> g_previewMode{false};
static std::atomic<bool> g_forceAuthReq{false};
static std::thread g_worker;
static std::thread g_avatarWorker;

static std::vector<InternalVcMember> g_vcMembers;
static std::string g_vcStatus = "Idle";

// Avatar download queue & cache
static std::mutex g_avatarMtx;
static std::unordered_map<std::string, std::vector<uint8_t>> g_avatarCache;
static std::unordered_set<std::string> g_avatarRequested;
struct AvatarJob {
    std::string key;
    std::string url;
};
static std::deque<AvatarJob> g_avatarQueue;

static void QueueAvatarDownload(const std::string &userId, const std::string &avatarHash) {
    std::string key = userId + ":" + avatarHash;
    std::lock_guard<std::mutex> lock(g_avatarMtx);
    if (g_avatarRequested.count(key)) return;
    g_avatarRequested.insert(key);

    std::string url;
    if (!avatarHash.empty()) {
        url = "https://cdn.discordapp.com/avatars/" + userId + "/" + avatarHash + ".png?size=64";
    } else {
        uint64_t idNum = strtoull(userId.c_str(), nullptr, 10);
        unsigned idx = (unsigned)((idNum >> 22) % 6ULL);
        url = "https://cdn.discordapp.com/embed/avatars/" + std::to_string(idx) + ".png";
    }
    g_avatarQueue.push_back({key, url});
}

static void AvatarWorkerLoop() {
    while (g_running.load()) {
        AvatarJob job;
        bool hasJob = false;
        {
            std::lock_guard<std::mutex> lock(g_avatarMtx);
            if (!g_avatarQueue.empty()) {
                job = std::move(g_avatarQueue.front());
                g_avatarQueue.pop_front();
                hasJob = true;
            }
        }
        if (!hasJob) {
            Sleep(120);
            continue;
        }
        std::vector<uint8_t> pngData;
        int status = 0;
        if (HttpRequest(L"GET", job.url, "", "", pngData, status)) {
            std::vector<uint8_t> rgba;
            if (DecodePngToCircular64(pngData, rgba)) {
                std::lock_guard<std::mutex> lock(g_avatarMtx);
                g_avatarCache[job.key] = std::move(rgba);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// IPC Framing & OAuth2 Token Exchange
// ---------------------------------------------------------------------------
static bool WriteIpcFrame(HANDLE pipe, uint32_t opcode, const std::string &payload) {
    if (pipe == INVALID_HANDLE_VALUE) return false;
    uint32_t hdr[2] = { opcode, (uint32_t)payload.size() };
    DWORD written = 0;
    if (!WriteFile(pipe, hdr, sizeof(hdr), &written, nullptr) || written != sizeof(hdr)) {
        return false;
    }
    if (!payload.empty()) {
        if (!WriteFile(pipe, payload.data(), (DWORD)payload.size(), &written, nullptr) ||
            written != (DWORD)payload.size()) {
            return false;
        }
    }
    return true;
}

static bool ReadAvailableIpc(HANDLE pipe, std::vector<uint8_t> &rxBuf) {
    if (pipe == INVALID_HANDLE_VALUE) return false;
    DWORD avail = 0;
    while (PeekNamedPipe(pipe, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
        size_t oldSz = rxBuf.size();
        DWORD toRead = (avail > 65536) ? 65536 : avail;
        rxBuf.resize(oldSz + toRead);
        DWORD got = 0;
        if (!ReadFile(pipe, rxBuf.data() + oldSz, toRead, &got, nullptr) || got == 0) {
            rxBuf.resize(oldSz);
            return false;
        }
        rxBuf.resize(oldSz + got);
    }
    return true;
}

static bool PopIpcFrame(std::vector<uint8_t> &rxBuf, uint32_t &outOp, std::string &outPayload) {
    if (rxBuf.size() < 8) return false;
    uint32_t op = 0, len = 0;
    memcpy(&op, rxBuf.data(), 4);
    memcpy(&len, rxBuf.data() + 4, 4);
    if (len > 2 * 1024 * 1024) {
        rxBuf.clear();
        return false;
    }
    if (rxBuf.size() < 8 + (size_t)len) return false;
    outOp = op;
    outPayload.assign((const char *)(rxBuf.data() + 8), len);
    rxBuf.erase(rxBuf.begin(), rxBuf.begin() + 8 + len);
    return true;
}

static bool ExchangeOAuthToken(DiscordVcIni &cfg, const std::string &code, bool isRefresh) {
    std::string url = cfg.tokenExchangeUrl.empty()
                          ? "https://discord.com/api/oauth2/token"
                          : cfg.tokenExchangeUrl;
    std::string body;
    std::string ct;
    if (cfg.tokenExchangeUrl.empty()) {
        if (cfg.clientSecret.empty()) return false;
        ct = "application/x-www-form-urlencoded";
        body = "client_id=" + UrlEncode(cfg.clientId) +
               "&client_secret=" + UrlEncode(cfg.clientSecret) +
               "&redirect_uri=" + UrlEncode(cfg.redirectUri);
        if (isRefresh) {
            body += "&grant_type=refresh_token&refresh_token=" + UrlEncode(code);
        } else {
            body += "&grant_type=authorization_code&code=" + UrlEncode(code);
        }
    } else {
        ct = "application/json";
        if (isRefresh) {
            body = "{\"grant_type\":\"refresh_token\",\"refresh_token\":\"" + JsonEscape(code) + "\"}";
        } else {
            body = "{\"grant_type\":\"authorization_code\",\"code\":\"" + JsonEscape(code) +
                   "\",\"redirect_uri\":\"" + JsonEscape(cfg.redirectUri) + "\"}";
        }
    }

    std::vector<uint8_t> respBytes;
    int status = 0;
    if (!HttpRequest(L"POST", url, ct, body, respBytes, status)) {
        printf("[DiscordVC] OAuth2 token request failed (HTTP %d)\n", status);
        return false;
    }
    std::string respStr(respBytes.begin(), respBytes.end());
    JsonVal root;
    if (!ParseJson(respStr, root)) return false;
    std::string at = root.GetString("access_token");
    if (at.empty()) return false;
    cfg.accessToken = at;
    std::string rt = root.GetString("refresh_token");
    if (!rt.empty()) cfg.refreshToken = rt;
    SaveDiscordVcIni(cfg);
    return true;
}

static HANDLE ConnectDiscordPipe(const std::string &appId) {
    for (int i = 0; i < 10; ++i) {
        char pipeName[64];
        snprintf(pipeName, sizeof(pipeName), "\\\\.\\pipe\\discord-ipc-%d", i);
        HANDLE h = CreateFileA(pipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                               OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;

        DWORD mode = PIPE_READMODE_BYTE;
        SetNamedPipeHandleState(h, &mode, nullptr, nullptr);

        std::string hs = "{\"v\":1,\"client_id\":\"" + JsonEscape(appId) + "\"}";
        if (!WriteIpcFrame(h, 0, hs)) {
            CloseHandle(h);
            continue;
        }
        return h;
    }
    return INVALID_HANDLE_VALUE;
}

static bool SendActivity(HANDLE pipe, const PresenceState &st, uint32_t nonce) {
    std::string details;
    std::string state;
    const std::string srv = st.serverName.empty() ? "Real Life Roleplay" : st.serverName;

    if (st.connected && st.spawned) {
        details = st.playerName.empty()
                      ? ("In-Game (ID " + std::to_string(st.playerId) + ")")
                      : (st.playerName + " (ID " + std::to_string(st.playerId) + ")");
        if (st.onlinePlayers > 0) {
            state = srv + "  |  " + std::to_string(st.onlinePlayers) + " Nearby";
        } else {
            state = srv;
        }
    } else if (st.connected) {
        details = st.playerName.empty() ? "Logging in..." : (st.playerName + " · Logging in...");
        state = srv;
    } else {
        details = "Connecting to server...";
        state = srv;
    }

    DWORD pid = GetCurrentProcessId();
    char json[1536];
    snprintf(json, sizeof(json),
             "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":%lu,\"activity\":{"
             "\"details\":\"%s\","
             "\"state\":\"%s\","
             "\"timestamps\":{\"start\":%lld},"
             "\"assets\":{\"large_image\":\"rl_logo\",\"large_text\":\"Real Life Roleplay\"}"
             "}},\"nonce\":\"act_%u\"}",
             (unsigned long)pid,
             JsonEscape(details).c_str(),
             JsonEscape(state).c_str(),
             (long long)g_startTimestamp,
             nonce);

    return WriteIpcFrame(pipe, 1, json);
}

static bool SendChannelSub(HANDLE pipe, const char *cmd, const char *evt,
                           const std::string &channelId, uint32_t &nonce) {
    std::string json;
    if (channelId.empty()) {
        json = std::string("{\"cmd\":\"") + cmd + "\",\"evt\":\"" + evt +
               "\",\"nonce\":\"vc_" + std::to_string(nonce++) + "\"}";
    } else {
        json = std::string("{\"cmd\":\"") + cmd + "\",\"evt\":\"" + evt +
               "\",\"args\":{\"channel_id\":\"" + JsonEscape(channelId) +
               "\"},\"nonce\":\"vc_" + std::to_string(nonce++) + "\"}";
    }
    return WriteIpcFrame(pipe, 1, json);
}

static void SubscribeChannelEvents(HANDLE pipe, const std::string &channelId, uint32_t &nonce) {
    if (channelId.empty()) return;
    SendChannelSub(pipe, "SUBSCRIBE", "VOICE_STATE_CREATE", channelId, nonce);
    SendChannelSub(pipe, "SUBSCRIBE", "VOICE_STATE_UPDATE", channelId, nonce);
    SendChannelSub(pipe, "SUBSCRIBE", "VOICE_STATE_DELETE", channelId, nonce);
    SendChannelSub(pipe, "SUBSCRIBE", "SPEAKING_START", channelId, nonce);
    SendChannelSub(pipe, "SUBSCRIBE", "SPEAKING_STOP", channelId, nonce);
}

static void UnsubscribeChannelEvents(HANDLE pipe, const std::string &channelId, uint32_t &nonce) {
    if (channelId.empty()) return;
    SendChannelSub(pipe, "UNSUBSCRIBE", "VOICE_STATE_CREATE", channelId, nonce);
    SendChannelSub(pipe, "UNSUBSCRIBE", "VOICE_STATE_UPDATE", channelId, nonce);
    SendChannelSub(pipe, "UNSUBSCRIBE", "VOICE_STATE_DELETE", channelId, nonce);
    SendChannelSub(pipe, "UNSUBSCRIBE", "SPEAKING_START", channelId, nonce);
    SendChannelSub(pipe, "UNSUBSCRIBE", "SPEAKING_STOP", channelId, nonce);
}

static bool ParseVoiceStateEntry(const JsonVal &vs, InternalVcMember &out) {
    const JsonVal *user = vs.Get("user");
    if (!user || user->type != JsonVal::Object) return false;
    out.userId = user->GetString("id");
    if (out.userId.empty()) return false;

    std::string nick = vs.GetString("nick");
    std::string globalName = user->GetString("global_name");
    std::string username = user->GetString("username");
    if (!nick.empty()) out.displayName = nick;
    else if (!globalName.empty()) out.displayName = globalName;
    else out.displayName = username;

    out.avatarHash = user->GetString("avatar");
    out.avatarKey = out.userId + ":" + out.avatarHash;

    const JsonVal *stateObj = vs.Get("voice_state");
    if (stateObj && stateObj->type == JsonVal::Object) {
        out.muted = stateObj->GetBool("mute") || stateObj->GetBool("self_mute");
        out.deafened = stateObj->GetBool("deaf") || stateObj->GetBool("self_deaf");
    }
    return true;
}

static void WorkerLoop() {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    std::vector<uint8_t> rxBuf;
    uint64_t lastSentVer = 0;
    uint32_t nonce = 1;
    bool handshakeReady = false;
    bool vcAuthenticated = false;
    bool authInFlight = false;
    bool triedRefresh = false;
    bool autoAuthAttempted = false;
    std::string subscribedChannelId;

    auto lastHeartbeat = std::chrono::steady_clock::now() - std::chrono::seconds(20);
    auto lastRetry = std::chrono::steady_clock::now() - std::chrono::seconds(10);

    auto resetConnState = [&]() {
        if (pipe != INVALID_HANDLE_VALUE) {
            CloseHandle(pipe);
            pipe = INVALID_HANDLE_VALUE;
        }
        rxBuf.clear();
        handshakeReady = false;
        vcAuthenticated = false;
        authInFlight = false;
        triedRefresh = false;
        subscribedChannelId.clear();
        std::lock_guard<std::mutex> lock(g_mtx);
        g_vcMembers.clear();
        g_vcStatus = "Disconnected from Discord";
    };

    auto startVcAuth = [&](DiscordVcIni &cfg, bool allowAuthorizePrompt) {
        if (pipe == INVALID_HANDLE_VALUE || !handshakeReady || vcAuthenticated || authInFlight) return;
        if (!cfg.enabled) return;

        if (!cfg.accessToken.empty()) {
            authInFlight = true;
            std::string req = "{\"cmd\":\"AUTHENTICATE\",\"args\":{\"access_token\":\"" +
                              JsonEscape(cfg.accessToken) + "\"},\"nonce\":\"vc_auth_" +
                              std::to_string(nonce++) + "\"}";
            WriteIpcFrame(pipe, 1, req);
            std::lock_guard<std::mutex> lock(g_mtx);
            g_vcStatus = "Authenticating with Discord...";
            return;
        }

        bool canExchange = !cfg.clientSecret.empty() || !cfg.tokenExchangeUrl.empty();
        if (allowAuthorizePrompt && canExchange) {
            authInFlight = true;
            autoAuthAttempted = true;
            std::string req = "{\"cmd\":\"AUTHORIZE\",\"args\":{\"client_id\":\"" +
                              JsonEscape(cfg.clientId) +
                              "\",\"scopes\":[\"rpc\",\"rpc.voice.read\",\"identify\"]},\"nonce\":\"vc_authorize_" +
                              std::to_string(nonce++) + "\"}";
            WriteIpcFrame(pipe, 1, req);
            std::lock_guard<std::mutex> lock(g_mtx);
            g_vcStatus = "Waiting for Discord Authorize click...";
        } else if (!canExchange) {
            std::lock_guard<std::mutex> lock(g_mtx);
            g_vcStatus = "Set client_secret in SAMP/discord_vc.ini, then /dvc auth";
        }
    };

    while (g_running.load()) {
        std::string appId;
        PresenceState snap;
        DiscordVcIni cfgCopy;
        {
            std::lock_guard<std::mutex> lock(g_mtx);
            appId = g_vcCfg.clientId.empty() ? g_appId : g_vcCfg.clientId;
            snap = g_state;
            cfgCopy = g_vcCfg;
        }

        auto now = std::chrono::steady_clock::now();
        if (g_forceAuthReq.exchange(false)) {
            LoadDiscordVcIni(cfgCopy, g_appId);
            if (!cfgCopy.enabled) {
                cfgCopy.enabled = true;
                SaveDiscordVcIni(cfgCopy);
            }
            {
                std::lock_guard<std::mutex> lock(g_mtx);
                g_vcCfg = cfgCopy;
            }
            vcAuthenticated = false;
            authInFlight = false;
            triedRefresh = false;
            if (pipe == INVALID_HANDLE_VALUE) {
                lastRetry = now - std::chrono::seconds(10);
                std::lock_guard<std::mutex> lock(g_mtx);
                g_vcStatus = "Searching for Discord Desktop...";
            } else {
                startVcAuth(cfgCopy, true);
            }
        }

        if (pipe == INVALID_HANDLE_VALUE) {
            if (!appId.empty() &&
                std::chrono::duration_cast<std::chrono::seconds>(now - lastRetry).count() >= 5) {
                lastRetry = now;
                pipe = ConnectDiscordPipe(appId);
                if (pipe != INVALID_HANDLE_VALUE) {
                    lastSentVer = 0;
                    std::lock_guard<std::mutex> lock(g_mtx);
                    g_vcStatus = "Connected to Discord IPC";
                } else {
                    std::lock_guard<std::mutex> lock(g_mtx);
                    g_vcStatus = "Discord Desktop not detected (open Discord)";
                }
            }
        } else {
            if (!ReadAvailableIpc(pipe, rxBuf)) {
                resetConnState();
                lastRetry = now;
                continue;
            }

            uint32_t op = 0;
            std::string payload;
            while (PopIpcFrame(rxBuf, op, payload)) {
                if (op == 3) { // PING -> PONG
                    WriteIpcFrame(pipe, 4, payload);
                    continue;
                }
                if (op == 2) { // CLOSE
                    resetConnState();
                    lastRetry = now;
                    break;
                }
                if (op != 1) continue;

                JsonVal root;
                if (!ParseJson(payload, root)) continue;
                std::string cmd = root.GetString("cmd");
                std::string evt = root.GetString("evt");
                const JsonVal *data = root.Get("data");

                if (evt == "READY") {
                    handshakeReady = true;
                    lastSentVer = 0;
                    if (cfgCopy.enabled) {
                        startVcAuth(cfgCopy, !autoAuthAttempted);
                    }
                } else if (cmd == "AUTHORIZE") {
                    authInFlight = false;
                    if (evt == "ERROR") {
                        std::string msg = data ? data->GetString("message") : "Authorization declined";
                        printf("[DiscordVC] AUTHORIZE failed: %s\n", msg.c_str());
                        std::lock_guard<std::mutex> lock(g_mtx);
                        g_vcStatus = "Authorize failed: " + msg;
                    } else if (data) {
                        std::string code = data->GetString("code");
                        if (!code.empty() && ExchangeOAuthToken(cfgCopy, code, false)) {
                            {
                                std::lock_guard<std::mutex> lock(g_mtx);
                                g_vcCfg.accessToken = cfgCopy.accessToken;
                                g_vcCfg.refreshToken = cfgCopy.refreshToken;
                            }
                            startVcAuth(cfgCopy, false);
                        } else {
                            std::lock_guard<std::mutex> lock(g_mtx);
                            g_vcStatus = "Token exchange failed (check client_secret & redirect_uri)";
                        }
                    }
                } else if (cmd == "AUTHENTICATE") {
                    authInFlight = false;
                    if (evt == "ERROR") {
                        if (!triedRefresh && !cfgCopy.refreshToken.empty() &&
                            ExchangeOAuthToken(cfgCopy, cfgCopy.refreshToken, true)) {
                            triedRefresh = true;
                            {
                                std::lock_guard<std::mutex> lock(g_mtx);
                                g_vcCfg.accessToken = cfgCopy.accessToken;
                                g_vcCfg.refreshToken = cfgCopy.refreshToken;
                            }
                            startVcAuth(cfgCopy, false);
                        } else {
                            cfgCopy.accessToken.clear();
                            {
                                std::lock_guard<std::mutex> lock(g_mtx);
                                g_vcCfg.accessToken.clear();
                                g_vcStatus = "Token expired; run /dvc auth";
                            }
                            if (!autoAuthAttempted) {
                                startVcAuth(cfgCopy, true);
                            }
                        }
                    } else {
                        vcAuthenticated = true;
                        {
                            std::lock_guard<std::mutex> lock(g_mtx);
                            g_vcStatus = "Connected (waiting for Voice Channel)";
                        }
                        SendChannelSub(pipe, "SUBSCRIBE", "VOICE_CHANNEL_SELECT", "", nonce);
                        std::string getVc = "{\"cmd\":\"GET_SELECTED_VOICE_CHANNEL\",\"nonce\":\"vc_get_" +
                                            std::to_string(nonce++) + "\"}";
                        WriteIpcFrame(pipe, 1, getVc);
                    }
                } else if (cmd == "GET_SELECTED_VOICE_CHANNEL") {
                    if (evt == "ERROR" || !data || data->IsNull()) {
                        if (!subscribedChannelId.empty()) {
                            UnsubscribeChannelEvents(pipe, subscribedChannelId, nonce);
                            subscribedChannelId.clear();
                        }
                        std::lock_guard<std::mutex> lock(g_mtx);
                        g_vcMembers.clear();
                        g_vcStatus = "Connected (not in a Voice Channel)";
                    } else {
                        std::string newChanId = data->GetString("id");
                        std::string chanName = data->GetString("name");
                        if (newChanId != subscribedChannelId) {
                            if (!subscribedChannelId.empty()) {
                                UnsubscribeChannelEvents(pipe, subscribedChannelId, nonce);
                            }
                            subscribedChannelId = newChanId;
                            SubscribeChannelEvents(pipe, subscribedChannelId, nonce);
                        }
                        std::vector<InternalVcMember> nextMembers;
                        const JsonVal *states = data->Get("voice_states");
                        if (states && states->type == JsonVal::Array) {
                            for (const auto &vs : states->arr) {
                                InternalVcMember m;
                                if (ParseVoiceStateEntry(vs, m)) {
                                    QueueAvatarDownload(m.userId, m.avatarHash);
                                    nextMembers.push_back(std::move(m));
                                }
                            }
                        }
                        std::lock_guard<std::mutex> lock(g_mtx);
                        g_vcMembers = std::move(nextMembers);
                        g_vcStatus = chanName.empty() ? "In Voice Channel" : ("VC: " + chanName);
                    }
                } else if (evt == "VOICE_CHANNEL_SELECT") {
                    std::string newChanId = data ? data->GetString("channel_id") : "";
                    if (!subscribedChannelId.empty()) {
                        UnsubscribeChannelEvents(pipe, subscribedChannelId, nonce);
                        subscribedChannelId.clear();
                    }
                    {
                        std::lock_guard<std::mutex> lock(g_mtx);
                        g_vcMembers.clear();
                        g_vcStatus = newChanId.empty() ? "Connected (not in a Voice Channel)" : "Joining Voice Channel...";
                    }
                    if (!newChanId.empty()) {
                        std::string getVc = "{\"cmd\":\"GET_SELECTED_VOICE_CHANNEL\",\"nonce\":\"vc_get_" +
                                            std::to_string(nonce++) + "\"}";
                        WriteIpcFrame(pipe, 1, getVc);
                    }
                } else if ((evt == "VOICE_STATE_CREATE" || evt == "VOICE_STATE_UPDATE") && data) {
                    InternalVcMember m;
                    if (ParseVoiceStateEntry(*data, m)) {
                        QueueAvatarDownload(m.userId, m.avatarHash);
                        std::lock_guard<std::mutex> lock(g_mtx);
                        bool found = false;
                        for (auto &cur : g_vcMembers) {
                            if (cur.userId == m.userId) {
                                bool prevSpeak = cur.speaking;
                                cur = m;
                                cur.speaking = prevSpeak;
                                found = true;
                                break;
                            }
                        }
                        if (!found) g_vcMembers.push_back(std::move(m));
                    }
                } else if (evt == "VOICE_STATE_DELETE" && data) {
                    const JsonVal *user = data->Get("user");
                    std::string uid = user ? user->GetString("id") : "";
                    if (!uid.empty()) {
                        std::lock_guard<std::mutex> lock(g_mtx);
                        g_vcMembers.erase(
                            std::remove_if(g_vcMembers.begin(), g_vcMembers.end(),
                                           [&](const InternalVcMember &m) { return m.userId == uid; }),
                            g_vcMembers.end());
                    }
                } else if ((evt == "SPEAKING_START" || evt == "SPEAKING_STOP") && data) {
                    std::string uid = data->GetString("user_id");
                    bool spk = (evt == "SPEAKING_START");
                    if (!uid.empty()) {
                        std::lock_guard<std::mutex> lock(g_mtx);
                        for (auto &cur : g_vcMembers) {
                            if (cur.userId == uid) {
                                cur.speaking = spk;
                                break;
                            }
                        }
                    }
                }
            }

            if (pipe == INVALID_HANDLE_VALUE) continue;

            bool needSend = handshakeReady &&
                            ((snap.version != lastSentVer) ||
                             (std::chrono::duration_cast<std::chrono::seconds>(now - lastHeartbeat).count() >= 15));
            if (needSend) {
                if (SendActivity(pipe, snap, nonce++)) {
                    lastSentVer = snap.version;
                    lastHeartbeat = now;
                } else {
                    resetConnState();
                    lastRetry = now;
                }
            }
        }

        // Fast 50 ms poll so SPEAKING_START / SPEAKING_STOP reacts immediately (~50 ms latency)
        Sleep(50);
    }

    if (pipe != INVALID_HANDLE_VALUE) {
        DWORD pid = GetCurrentProcessId();
        char clr[160];
        snprintf(clr, sizeof(clr),
                 "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":%lu},\"nonce\":\"clr_%u\"}",
                 (unsigned long)pid, nonce++);
        WriteIpcFrame(pipe, 1, clr);
        CloseHandle(pipe);
    }
}

} // namespace

void Init(const char *appId) {
    if (!appId || !appId[0]) return;
    if (g_running.exchange(true)) return;
    {
        std::lock_guard<std::mutex> lock(g_mtx);
        g_appId = appId;
        LoadDiscordVcIni(g_vcCfg, g_appId);
        g_startTimestamp = (int64_t)time(nullptr);
        g_state.version = 1;
    }
    g_worker = std::thread(WorkerLoop);
    g_avatarWorker = std::thread(AvatarWorkerLoop);
}

void Update(bool connected, bool spawned, const char *playerName,
            uint16_t playerId, const char *serverName, int onlinePlayers) {
    if (!g_running.load()) return;
    std::lock_guard<std::mutex> lock(g_mtx);
    std::string pName = playerName ? playerName : "";
    std::string sName = serverName ? serverName : "";
    if (g_state.connected != connected || g_state.spawned != spawned ||
        g_state.playerId != playerId || g_state.onlinePlayers != onlinePlayers ||
        g_state.playerName != pName || g_state.serverName != sName) {
        g_state.connected = connected;
        g_state.spawned = spawned;
        g_state.playerName = std::move(pName);
        g_state.playerId = playerId;
        g_state.serverName = std::move(sName);
        g_state.onlinePlayers = onlinePlayers;
        g_state.version++;
    }
}

void Shutdown() {
    if (!g_running.exchange(false)) return;
    if (g_worker.joinable()) g_worker.join();
    if (g_avatarWorker.joinable()) g_avatarWorker.join();
}

int GetVoiceMembers(VoiceMember *outMembers, int maxCount) {
    if (!outMembers || maxCount <= 0) return 0;

    if (g_previewMode.load(std::memory_order_relaxed)) {
        struct Sample { const char *id; const char *name; bool speaking; bool muted; uint32_t col; };
        static const Sample kSamples[] = {
            { "1", "H3angDev", true,  false, 0x3BA55DFF },
            { "2", "Heng",     false, false, 0x5865F2FF },
            { "3", "Lyhean",   false, false, 0xEB459EFF },
            { "4", "Ma_Pronh", false, true,  0xFAA61AFF },
        };
        int n = std::min(maxCount, (int)(sizeof(kSamples) / sizeof(kSamples[0])));
        for (int i = 0; i < n; ++i) {
            VoiceMember &dst = outMembers[i];
            dst = VoiceMember{};
            snprintf(dst.userId, sizeof(dst.userId), "%s", kSamples[i].id);
            snprintf(dst.displayName, sizeof(dst.displayName), "%s", kSamples[i].name);
            dst.speaking = kSamples[i].speaking;
            dst.muted = kSamples[i].muted;
            dst.hasAvatar = false;
            dst.fallbackColorRgba = kSamples[i].col;
        }
        return n;
    }

    std::vector<InternalVcMember> snap;
    int maxUsers = kMaxVoiceMembers;
    {
        std::lock_guard<std::mutex> lock(g_mtx);
        if (!g_vcCfg.enabled || g_vcMembers.empty()) return 0;
        snap = g_vcMembers;
        maxUsers = g_vcCfg.maxUsers;
    }

    // Sort: speaking members rise smoothly to the top (just like Discord's voice overlay)
    std::stable_sort(snap.begin(), snap.end(),
                     [](const InternalVcMember &a, const InternalVcMember &b) {
                         return a.speaking && !b.speaking;
                     });

    int count = std::min(maxCount, std::min(maxUsers, (int)snap.size()));
    std::lock_guard<std::mutex> avLock(g_avatarMtx);
    for (int i = 0; i < count; ++i) {
        const auto &src = snap[i];
        VoiceMember &dst = outMembers[i];
        dst = VoiceMember{};
        snprintf(dst.userId, sizeof(dst.userId), "%s", src.userId.c_str());
        snprintf(dst.displayName, sizeof(dst.displayName), "%s", src.displayName.c_str());
        snprintf(dst.avatarKey, sizeof(dst.avatarKey), "%s", src.avatarKey.c_str());
        dst.speaking = src.speaking;
        dst.muted = src.muted;
        dst.deafened = src.deafened;
        dst.hasAvatar = (g_avatarCache.find(src.avatarKey) != g_avatarCache.end());
        dst.fallbackColorRgba = HashFallbackColor(src.userId);
    }
    return count;
}

bool CopyAvatarRgba(const char *avatarKey, uint8_t *outRgba64x64) {
    if (!avatarKey || !avatarKey[0] || !outRgba64x64) return false;
    std::lock_guard<std::mutex> lock(g_avatarMtx);
    auto it = g_avatarCache.find(avatarKey);
    if (it == g_avatarCache.end()) return false;
    const size_t expected = (size_t)kAvatarSize * kAvatarSize * 4;
    if (it->second.size() != expected) return false;
    memcpy(outRgba64x64, it->second.data(), expected);
    return true;
}

VoiceOverlayConfig GetVoiceOverlayConfig() {
    std::lock_guard<std::mutex> lock(g_mtx);
    VoiceOverlayConfig out;
    out.enabled = g_vcCfg.enabled || g_previewMode.load(std::memory_order_relaxed);
    out.posX = g_vcCfg.posX;
    out.posY = g_vcCfg.posY;
    out.scale = g_vcCfg.scale;
    out.maxUsers = g_vcCfg.maxUsers;
    return out;
}

bool ToggleVoiceOverlay() {
    std::lock_guard<std::mutex> lock(g_mtx);
    bool wasEnabled = g_vcCfg.enabled;
    // Reload INI first so any edits to client_secret/pos made while running are preserved
    LoadDiscordVcIni(g_vcCfg, g_appId);
    g_vcCfg.enabled = !wasEnabled;
    SaveDiscordVcIni(g_vcCfg);
    return g_vcCfg.enabled;
}

bool ToggleVoicePreview() {
    bool next = !g_previewMode.load(std::memory_order_relaxed);
    g_previewMode.store(next, std::memory_order_relaxed);
    return next;
}

void TriggerVoiceAuthorize() {
    g_forceAuthReq.store(true, std::memory_order_relaxed);
}

void GetVoiceStatusText(char *outBuf, int outBufSize) {
    if (!outBuf || outBufSize <= 0) return;
    std::lock_guard<std::mutex> lock(g_mtx);
    snprintf(outBuf, (size_t)outBufSize, "%s", g_vcStatus.c_str());
}

} // namespace DiscordRpc
#endif
