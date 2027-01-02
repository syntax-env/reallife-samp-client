#include "OmpCefHandshake.h"
#include "CinematicCam.h"
#include "OmpCefCrypto.h"
#include "OmpCefKcp.h"
#include "../ui/SampOverlay.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#if defined(__APPLE__)
#include <compression.h>
#else
#include "zlib.h"
#endif

#include <sys/stat.h>
#if defined(_WIN32)
#include <direct.h>
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketHandle = SOCKET;
static constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
static void CloseSock(SocketHandle s) { if (s != INVALID_SOCKET) closesocket(s); }
static void MakeDirSingle(const char *p) { _mkdir(p); }
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
static constexpr SocketHandle kInvalidSocket = -1;
static void CloseSock(SocketHandle s) { if (s >= 0) close(s); }
static void MakeDirSingle(const char *p) { mkdir(p, 0755); }
#endif

#if defined(__ANDROID__)
#include <android/log.h>
#define CEF_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASAOmpCef", __VA_ARGS__)
#define CEF_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "GTASAOmpCef", __VA_ARGS__)
#elif defined(_WIN32)
#include <cstdarg>
#include <windows.h>
static std::mutex g_cefLogMutex;
static FILE *g_cefLogFile = nullptr;
static void CefWinLog(const char *tag, const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    SYSTEMTIME st{};
    GetLocalTime(&st);
    printf("[%02u:%02u:%02u.%03u][%s] %s\n",
           st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, tag, buf);
    std::lock_guard<std::mutex> lk(g_cefLogMutex);
    if (!g_cefLogFile) {
        const char *dataDir = getenv("GTASA_DATA");
        std::string path = (dataDir && dataDir[0]) ? (std::string(dataDir) + "\\cef_debug.log") : "cef_debug.log";
        g_cefLogFile = fopen(path.c_str(), "wb");
    }
    if (g_cefLogFile) {
        fprintf(g_cefLogFile, "[%02u:%02u:%02u.%03u][%s] %s\n",
                st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, tag, buf);
        fflush(g_cefLogFile);
    }
}
#define CEF_LOGI(...) CefWinLog("GTASAOmpCef", __VA_ARGS__)
#define CEF_LOGW(...) CefWinLog("GTASAOmpCef][W", __VA_ARGS__)
#else
#define CEF_LOGI(...) do { printf("[GTASAOmpCef] " __VA_ARGS__); printf("\n"); } while (0)
#define CEF_LOGW(...) do { printf("[GTASAOmpCef][W] " __VA_ARGS__); printf("\n"); } while (0)
#endif

namespace OmpCefHandshake {
namespace {

using namespace zonaapple::ompcef;

constexpr uint8_t kTypeRequestJoin = 0;
constexpr uint8_t kTypeHandshakeChallenge = 1;
constexpr uint8_t kTypeHandshakeFinalize = 2;
constexpr uint8_t kTypeJoinResponse = 3;
constexpr uint8_t kTypeServerConfig = 4;
constexpr uint8_t kTypeRequestFiles = 5;
constexpr uint8_t kTypeFileData = 6;
constexpr uint8_t kTypeDownloadComplete = 7;
constexpr uint8_t kTypeEmitEvent = 9;
constexpr uint8_t kTypeEmitBrowserEvent = 10;
constexpr uint8_t kTypeClientEmitEvent = 11;

constexpr uint8_t kArgString = 0;
constexpr uint8_t kArgInt = 1;
constexpr uint8_t kArgFloat = 2;
constexpr uint8_t kArgBool = 3;

constexpr uint32_t kDefaultClientVersion = (1u << 24) | (4u << 16) | (2u << 8) | 0u; // 1.4.2.0
constexpr int kCefPortOffset = 2;
constexpr int kMaxJoinAttempts = 36;

struct OmpArg {
    uint8_t type = kArgString;
    std::string strVal;
    int32_t intVal = 0;
    float floatVal = 0.0f;
    bool boolVal = false;
};

struct ManifestItem {
    std::string resource;
    std::string path;
    uint64_t size = 0;
    std::string hash;
};

struct AssemblingFile {
    ManifestItem meta;
    std::vector<std::vector<uint8_t>> chunks;
    std::vector<bool> present;
    int32_t totalChunks = 0;
    uint64_t receivedBytes = 0;
};

static uint64_t NowMs() {
    using namespace std::chrono;
    return (uint64_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static bool EqualsIgnoreCase(const std::string &a, const std::string &b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char ca = a[i]; if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + 32);
        char cb = b[i]; if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + 32);
        if (ca != cb) return false;
    }
    return true;
}

static void WriteU8(std::vector<uint8_t> &out, uint8_t v) { out.push_back(v); }
static void WriteU16(std::vector<uint8_t> &out, uint16_t v) {
    out.push_back((uint8_t)(v & 0xFF));
    out.push_back((uint8_t)((v >> 8) & 0xFF));
}
static void WriteU32(std::vector<uint8_t> &out, uint32_t v) {
    out.push_back((uint8_t)(v & 0xFF));
    out.push_back((uint8_t)((v >> 8) & 0xFF));
    out.push_back((uint8_t)((v >> 16) & 0xFF));
    out.push_back((uint8_t)((v >> 24) & 0xFF));
}
static void WriteI32(std::vector<uint8_t> &out, int32_t v) { WriteU32(out, (uint32_t)v); }
static void WriteF32(std::vector<uint8_t> &out, float v) {
    uint32_t bits = 0; std::memcpy(&bits, &v, 4); WriteU32(out, bits);
}
static void WriteStr(std::vector<uint8_t> &out, const std::string &s) {
    uint16_t n = (uint16_t)std::min<size_t>(s.size(), 4096);
    WriteU16(out, n);
    if (n > 0) out.insert(out.end(), s.data(), s.data() + n);
}
static void WriteBytes(std::vector<uint8_t> &out, const uint8_t *p, uint32_t n) {
    WriteU32(out, n);
    if (n > 0) out.insert(out.end(), p, p + n);
}

struct Reader {
    const uint8_t *ptr = nullptr;
    size_t len = 0;
    size_t pos = 0;
    bool Has(size_t n) const { return pos <= len && (len - pos) >= n; }
    bool U8(uint8_t &v) { if (!Has(1)) return false; v = ptr[pos++]; return true; }
    bool U16(uint16_t &v) {
        if (!Has(2)) return false;
        v = (uint16_t)ptr[pos] | ((uint16_t)ptr[pos + 1] << 8);
        pos += 2;
        return true;
    }
    bool U32(uint32_t &v) {
        if (!Has(4)) return false;
        v = (uint32_t)ptr[pos] | ((uint32_t)ptr[pos + 1] << 8) |
            ((uint32_t)ptr[pos + 2] << 16) | ((uint32_t)ptr[pos + 3] << 24);
        pos += 4;
        return true;
    }
    bool I32(int32_t &v) { uint32_t u = 0; if (!U32(u)) return false; v = (int32_t)u; return true; }
    bool F32(float &v) { uint32_t u = 0; if (!U32(u)) return false; std::memcpy(&v, &u, 4); return true; }
    bool Str(std::string &s) {
        uint16_t n = 0;
        if (!U16(n) || !Has(n)) return false;
        s.assign((const char *)(ptr + pos), n);
        pos += n;
        return true;
    }
    bool Bytes(std::vector<uint8_t> &out, uint32_t maxLen) {
        uint32_t n = 0;
        if (!U32(n) || n > maxLen || !Has(n)) return false;
        out.assign(ptr + pos, ptr + pos + n);
        pos += n;
        return true;
    }
};

static std::string JsonEscape(const std::string &s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back((char)c);
                }
        }
    }
    return out;
}

static std::string ArgsToJson(const std::vector<OmpArg> &args) {
    std::string out = "[";
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) out += ",";
        const OmpArg &a = args[i];
        char num[64];
        switch (a.type) {
            case kArgString:
                out += "\"";
                out += JsonEscape(a.strVal);
                out += "\"";
                break;
            case kArgInt:
                snprintf(num, sizeof(num), "%d", a.intVal);
                out += num;
                break;
            case kArgFloat:
                if (std::isfinite(a.floatVal)) {
                    snprintf(num, sizeof(num), "%.6g", a.floatVal);
                    out += num;
                } else {
                    out += "0";
                }
                break;
            case kArgBool:
                out += a.boolVal ? "true" : "false";
                break;
            default:
                out += "null";
                break;
        }
    }
    out += "]";
    return out;
}

// Minimal ZIP central directory unpacker + OCEF2/AES-CBC entry decoder
static inline uint16_t ZipU16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static inline uint32_t ZipU32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static std::mutex g_vfsErrMutex;
static std::string g_lastVfsErr;
static void SetLastVfsErr(const std::string &err) {
    std::lock_guard<std::mutex> lk(g_vfsErrMutex);
    g_lastVfsErr = err;
}

static bool UnpackZip(const uint8_t *pak, size_t len,
                      std::unordered_map<std::string, std::vector<uint8_t>> &entries) {
    if (!pak || len < 22) { SetLastVfsErr("zip_short"); return false; }
    size_t scanStart = (len > 22 + 65536) ? (len - 22 - 65536) : 0;
    size_t eocd = len;
    for (size_t i = len - 22; ; --i) {
        if (pak[i] == 0x50 && pak[i + 1] == 0x4B && pak[i + 2] == 0x05 && pak[i + 3] == 0x06) {
            eocd = i;
            break;
        }
        if (i == scanStart) break;
    }
    if (eocd == len) { SetLastVfsErr("zip_eocd"); return false; }

    uint16_t cdCount = ZipU16(pak + eocd + 10);
    uint32_t cdOffset = ZipU32(pak + eocd + 16);
    if (cdOffset >= len) { SetLastVfsErr("zip_cdoff"); return false; }

    size_t p = cdOffset;
    for (uint16_t n = 0; n < cdCount; ++n) {
        if (p + 46 > len) { SetLastVfsErr("zip_cdhdr"); return false; }
        if (!(pak[p] == 0x50 && pak[p + 1] == 0x4B && pak[p + 2] == 0x01 && pak[p + 3] == 0x02)) {
            SetLastVfsErr("zip_cdsig");
            return false;
        }
        uint16_t method = ZipU16(pak + p + 10);
        uint32_t compSize = ZipU32(pak + p + 20);
        uint32_t uncompSize = ZipU32(pak + p + 24);
        uint16_t nameLen = ZipU16(pak + p + 28);
        uint16_t extraLen = ZipU16(pak + p + 30);
        uint16_t commentLen = ZipU16(pak + p + 32);
        uint32_t localOffset = ZipU32(pak + p + 42);
        if (p + 46 + nameLen + extraLen + commentLen > len) { SetLastVfsErr("zip_cdlen"); return false; }

        std::string name((const char *)(pak + p + 46), nameLen);
        p += 46 + nameLen + extraLen + commentLen;
        if (!name.empty() && name.back() == '/') continue;

        if (localOffset + 30 > len) { SetLastVfsErr("zip_lochoff"); return false; }
        if (!(pak[localOffset] == 0x50 && pak[localOffset + 1] == 0x4B &&
              pak[localOffset + 2] == 0x03 && pak[localOffset + 3] == 0x04)) {
            SetLastVfsErr("zip_locsig");
            return false;
        }
        uint16_t lNameLen = ZipU16(pak + localOffset + 26);
        uint16_t lExtraLen = ZipU16(pak + localOffset + 28);
        size_t dataStart = (size_t)localOffset + 30 + lNameLen + lExtraLen;
        if (dataStart + compSize > len) { SetLastVfsErr("zip_datalen"); return false; }

        if (method == 0) {
            entries[name] = std::vector<uint8_t>(pak + dataStart, pak + dataStart + compSize);
        } else if (method == 8) {
            if (uncompSize > 64u * 1024u * 1024u) { SetLastVfsErr("zip_big"); return false; }
            if (uncompSize == 0) {
                entries[name].clear();
                continue;
            }
            std::vector<uint8_t> inflated(uncompSize);
#if defined(__APPLE__)
            size_t dec = compression_decode_buffer(
                inflated.data(), uncompSize,
                pak + dataStart, compSize,
                nullptr, COMPRESSION_ZLIB);
            if (dec != uncompSize) {
                SetLastVfsErr("zip_apple_dec=" + std::to_string(dec) + "/" + std::to_string(uncompSize));
                return false;
            }
#else
            z_stream zs{};
            zs.next_in = (Bytef *)(pak + dataStart);
            zs.avail_in = compSize;
            zs.next_out = inflated.data();
            zs.avail_out = uncompSize;
            int initRc = inflateInit2(&zs, -MAX_WBITS);
            if (initRc != Z_OK) { SetLastVfsErr("zip_init=" + std::to_string(initRc)); return false; }
            int rc = inflate(&zs, Z_FINISH);
            inflateEnd(&zs);
            if (rc != Z_STREAM_END || zs.total_out != uncompSize) {
                SetLastVfsErr("zip_inf=" + std::to_string(rc));
                return false;
            }
#endif
            entries[name] = std::move(inflated);
        }
    }
    return true;
}

static bool DecodeResourceEntry(const std::vector<uint8_t> &input,
                                const std::vector<uint8_t> &masterKey,
                                std::vector<uint8_t> &out) {
    if (input.size() >= 6 &&
        input[0] == 'O' && input[1] == 'C' && input[2] == 'E' && input[3] == 'F' && input[4] == '2') {
        uint8_t flags = input[5];
        if ((flags & 1u) == 0) {
            out.assign(input.begin() + 6, input.end());
            return true;
        }
        if (input.size() < 6 + 16) return false;
        return aesCbcDecrypt(input.data() + 22, input.size() - 22,
                             masterKey.data(), masterKey.size(),
                             input.data() + 6, out);
    }
    if (input.size() < 16) return false;
    return aesCbcDecrypt(input.data() + 16, input.size() - 16,
                         masterKey.data(), masterKey.size(),
                         input.data(), out);
}

// Lightweight manifest JSON parser for {"res":[{"path":"...","size":123,"hash":"..."}]}
static void ParseManifestJson(const std::string &json,
                              std::unordered_map<std::string, ManifestItem> &outMap) {
    outMap.clear();
    size_t i = 0, n = json.size();
    auto skipWs = [&]() { while (i < n && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n')) ++i; };
    auto readStr = [&](std::string &s) -> bool {
        skipWs();
        if (i >= n || json[i] != '\"') return false;
        ++i;
        s.clear();
        while (i < n && json[i] != '\"') {
            if (json[i] == '\\' && i + 1 < n) {
                ++i;
                if (json[i] == 'n') s.push_back('\n');
                else if (json[i] == 't') s.push_back('\t');
                else s.push_back(json[i]);
            } else {
                s.push_back(json[i]);
            }
            ++i;
        }
        if (i < n && json[i] == '\"') ++i;
        return true;
    };
    auto readU64 = [&](uint64_t &v) -> bool {
        skipWs();
        if (i >= n || json[i] < '0' || json[i] > '9') return false;
        v = 0;
        while (i < n && json[i] >= '0' && json[i] <= '9') {
            v = v * 10 + (uint64_t)(json[i++] - '0');
        }
        return true;
    };

    skipWs();
    if (i >= n || json[i] != '{') return;
    ++i;
    while (i < n) {
        skipWs();
        if (i >= n || json[i] == '}') break;
        if (json[i] == ',') { ++i; continue; }
        std::string resName;
        if (!readStr(resName)) break;
        skipWs();
        if (i >= n || json[i] != ':') break;
        ++i;
        skipWs();
        if (i >= n || json[i] != '[') break;
        ++i;
        while (i < n) {
            skipWs();
            if (i >= n || json[i] == ']') { if (i < n) ++i; break; }
            if (json[i] == ',') { ++i; continue; }
            if (json[i] != '{') { ++i; continue; }
            ++i;
            ManifestItem mi;
            mi.resource = resName;
            while (i < n) {
                skipWs();
                if (i >= n || json[i] == '}') { if (i < n) ++i; break; }
                if (json[i] == ',') { ++i; continue; }
                std::string k;
                if (!readStr(k)) break;
                skipWs();
                if (i >= n || json[i] != ':') break;
                ++i;
                skipWs();
                if (k == "path") readStr(mi.path);
                else if (k == "hash") readStr(mi.hash);
                else if (k == "size") readU64(mi.size);
                else {
                    if (i < n && json[i] == '\"') { std::string dummy; readStr(dummy); }
                    else { while (i < n && json[i] != ',' && json[i] != '}') ++i; }
                }
            }
            if (!mi.path.empty() && !mi.hash.empty() && mi.size > 0) {
                outMap[mi.resource + "/" + mi.path] = std::move(mi);
            }
        }
    }
}

struct Session {
    std::mutex mutex;
    SocketHandle sock = kInvalidSocket;
    sockaddr_in remote{};
    std::atomic<bool> running{false};
    std::atomic<bool> connected{false};
    std::atomic<bool> resourcesReady{false};
    std::thread worker;

    // Localhost HTTP bridge server
    SocketHandle httpListen = kInvalidSocket;
    std::atomic<uint16_t> httpPort{0};
    std::thread httpThread;
    ReadyCallback readyCb = nullptr;

    int32_t playerId = 0;
    uint32_t clientVersion = kDefaultClientVersion;
    bool versionAdapted = false;
    int state = 0;
    int joinAttempts = 0;
    int finalizeAttempts = 0;
    uint64_t nextActionMs = 0;

    std::vector<uint8_t> cookie;
    uint8_t clientPk[32] = {};
    uint8_t clientSk[32] = {};
    uint8_t rxKey[32] = {};
    uint8_t txKey[32] = {};
    bool hasKeys = false;
    std::unique_ptr<Kcp> kcp;

    std::vector<uint8_t> masterKey;
    std::unordered_map<std::string, ManifestItem> manifest;
    std::unordered_map<std::string, ManifestItem> expectedFiles;
    std::unordered_map<std::string, AssemblingFile> assembling;
    std::unordered_set<std::string> completed;
    bool downloadStarted = false;
    uint64_t lastFileDataMs = 0;
    uint64_t lastRetryMs = 0;
    uint64_t lastRxMs = 0;
    uint64_t lastKcpMsgMs = 0;
    uint64_t lastProbeMs = 0;
    uint64_t lastHealthLogMs = 0;
    uint64_t udpRxPackets = 0;
    uint64_t kcpMsgsDelivered = 0;
    int downloadRetries = 0;
    uint64_t totalManifestBytes = 0;
    uint64_t completedBytes = 0;
    uint64_t speedWindowStartMs = 0;
    uint64_t speedWindowBytes = 0;
    double speedBytesPerSec = 0.0;
    std::string activeFileName;
    uint64_t activeFileReceived = 0;
    uint64_t activeFileTotal = 0;
    std::mutex progressMutex;
    DownloadProgress progressSnapshot;
    std::vector<std::pair<int32_t, std::string>> pendingBrowserAcks;

    std::mutex vfsMutex;
    std::unordered_map<std::string, std::unordered_map<std::string, std::vector<uint8_t>>> vfs;

    // Queued JSON server events for /__cef_poll (non-blocking WSAPoll/poll HTTP server)
    struct ActiveBrowserRec {
        std::string url;
        bool visible = true;
        bool focused = false;
        bool controlsChat = false;
    };
    std::mutex evMutex;
    std::condition_variable evCv;
    std::deque<std::string> eventQueue;
    std::unordered_map<int32_t, ActiveBrowserRec> activeBrowsers;
    std::atomic<uint64_t> lastHttpPollMs{0};
    std::atomic<uint64_t> resourcesReadyMs{0};
    std::atomic<uint32_t> hostLoadCount{0};
    std::atomic<uint32_t> activeHttpConns{0};
    std::unordered_set<int32_t> focusedBrowsers;
    std::atomic<bool> hasFocusedBrowser{false};
    std::atomic<bool> gameMenuActive{false};
    bool keyCaptureEnabled = false;
    std::unordered_set<int32_t> enabledKeys;
};

Session g_sess;

static void PushServerEventJson(int32_t browserId, const std::string &eventName, const std::vector<OmpArg> &args) {
    std::string j = "{\"browserId\":" + std::to_string(browserId) +
                    ",\"event\":\"" + JsonEscape(eventName) +
                    "\",\"args\":" + ArgsToJson(args) + "}";
    {
        std::lock_guard<std::mutex> lk(g_sess.evMutex);
        if (g_sess.eventQueue.size() > 4096) g_sess.eventQueue.pop_front();
        g_sess.eventQueue.push_back(std::move(j));
    }
    g_sess.evCv.notify_all();
}

static std::mutex g_cacheDirMutex;
static std::string g_cacheDir = "cef_cache";

static std::string GetCacheFilePath(const std::string &hash) {
    if (hash.empty()) return "";
    std::lock_guard<std::mutex> lk(g_cacheDirMutex);
    if (g_cacheDir.empty()) return "";
    std::string dir = g_cacheDir;
    while (!dir.empty() && (dir.back() == '/' || dir.back() == '\\')) dir.pop_back();
    return dir + "/" + hash + ".pak";
}

static bool ReadCachedPak(const std::string &hash, uint64_t expectedSize, std::vector<uint8_t> &out) {
    std::string path = GetCacheFilePath(hash);
    if (path.empty()) return false;
    FILE *fp = fopen(path.c_str(), "rb");
    if (!fp) return false;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    if (sz <= 0 || (uint64_t)sz != expectedSize) {
        fclose(fp);
        return false;
    }
    fseek(fp, 0, SEEK_SET);
    out.resize((size_t)sz);
    size_t got = fread(out.data(), 1, (size_t)sz, fp);
    fclose(fp);
    return got == (size_t)sz;
}

static void WriteCachedPak(const std::string &hash, const uint8_t *data, size_t len) {
    if (!data || len == 0 || hash.empty()) return;
    std::string dir;
    {
        std::lock_guard<std::mutex> lk(g_cacheDirMutex);
        dir = g_cacheDir;
    }
    if (dir.empty()) return;
    MakeDirSingle(dir.c_str());
    std::string path = GetCacheFilePath(hash);
    if (path.empty()) return;
    FILE *fp = fopen(path.c_str(), "wb");
    if (!fp) return;
    fwrite(data, 1, len, fp);
    fclose(fp);
}

static SocketHandle CreateNonBlockingUdp() {
    SocketHandle s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == kInvalidSocket) return kInvalidSocket;
    static const int kBufSizes[] = {2 * 1024 * 1024, 1024 * 1024, 512 * 1024, 256 * 1024};
    for (int sz : kBufSizes) {
        if (setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char *)&sz, sizeof(sz)) == 0) break;
    }
#if defined(_WIN32)
    u_long mode = 1;
    ioctlsocket(s, FIONBIO, &mode);
    // Disable Windows SIO_UDP_CONNRESET (0x9800000C) so stray ICMP Port Unreachable
    // packets never interrupt recvfrom() with WSAECONNRESET (10054).
    BOOL connReset = FALSE;
    DWORD bytesRet = 0;
    WSAIoctl(s, 0x9800000Cu, &connReset, sizeof(connReset), nullptr, 0, &bytesRet, nullptr, nullptr);
#else
    int flags = fcntl(s, F_GETFL, 0);
    if (flags >= 0) fcntl(s, F_SETFL, flags | O_NONBLOCK);
#endif
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = htons(0);
    bind(s, (const sockaddr *)&local, sizeof(local));
    return s;
}

static void SendRawLocked(const uint8_t *data, size_t len) {
    if (g_sess.sock == kInvalidSocket || !data || len == 0) return;
    sendto(g_sess.sock, (const char *)data, (int)len, 0,
           (const sockaddr *)&g_sess.remote, sizeof(g_sess.remote));
}

static void SendKcpLocked(const std::vector<uint8_t> &plain) {
    if (!g_sess.kcp || !g_sess.hasKeys) return;
    uint8_t nonce[24];
    randomBytes(nonce, sizeof(nonce));
    std::vector<uint8_t> boxed = secretboxEncrypt(plain.data(), plain.size(), nonce, g_sess.txKey);
    std::vector<uint8_t> msg;
    msg.reserve(sizeof(nonce) + boxed.size());
    msg.insert(msg.end(), nonce, nonce + sizeof(nonce));
    msg.insert(msg.end(), boxed.begin(), boxed.end());
    g_sess.kcp->send(msg.data(), msg.size());
    g_sess.kcp->flush();
}

static std::vector<uint8_t> EncodeClientEmit(int32_t browserId, const std::string &name,
                                             const std::vector<OmpArg> &args) {
    std::vector<uint8_t> out;
    WriteU8(out, kTypeClientEmitEvent);
    WriteI32(out, browserId);
    WriteStr(out, name);
    WriteU8(out, (uint8_t)std::min<size_t>(args.size(), 255));
    for (size_t i = 0; i < args.size() && i < 255; ++i) {
        const auto &a = args[i];
        WriteU8(out, a.type);
        switch (a.type) {
            case kArgString: WriteStr(out, a.strVal); break;
            case kArgInt:    WriteI32(out, a.intVal); break;
            case kArgFloat:  WriteF32(out, a.floatVal); break;
            case kArgBool:   WriteU8(out, a.boolVal ? 1 : 0); break;
            default: break;
        }
    }
    return out;
}

static bool LoadPakIntoVfsLocked(const std::string &resource, const uint8_t *bytes, size_t len) {
    if (g_sess.masterKey.empty()) { SetLastVfsErr("no_mkey"); return false; }
    std::unordered_map<std::string, std::vector<uint8_t>> rawEntries;
    if (!UnpackZip(bytes, len, rawEntries)) return false;

    std::unordered_map<std::string, std::vector<uint8_t>> decoded;
    for (const auto &kv : rawEntries) {
        std::vector<uint8_t> plain;
        if (DecodeResourceEntry(kv.second, g_sess.masterKey, plain)) {
            decoded[kv.first] = std::move(plain);
        }
    }
    if (decoded.empty()) {
        SetLastVfsErr("dec_0/" + std::to_string(rawEntries.size()) + " mk=" + std::to_string(g_sess.masterKey.size()));
        return false;
    }
    {
        std::lock_guard<std::mutex> vl(g_sess.vfsMutex);
        g_sess.vfs[resource] = std::move(decoded);
    }
    CEF_LOGI("Loaded VFS resource '%s' (%zu file(s))", resource.c_str(), rawEntries.size());
    return true;
}

static void UpdateProgressSnapshotLocked(bool active) {
    uint64_t inFlight = 0;
    for (const auto &kv : g_sess.assembling) {
        inFlight += kv.second.receivedBytes;
    }
    DownloadProgress p{};
    p.active = active;
    p.fileDownloaded = g_sess.activeFileReceived;
    p.fileTotal = g_sess.activeFileTotal;
    p.totalDownloaded = g_sess.completedBytes + inFlight;
    p.totalSize = g_sess.totalManifestBytes;
    if (p.totalSize > 0 && p.totalDownloaded > p.totalSize) {
        p.totalDownloaded = p.totalSize;
    }
    p.bytesPerSec = g_sess.speedBytesPerSec;
    p.filesDone = (uint32_t)g_sess.completed.size();
    p.filesTotal = (uint32_t)g_sess.manifest.size();
    snprintf(p.currentFile, sizeof(p.currentFile), "%s", g_sess.activeFileName.c_str());

    std::lock_guard<std::mutex> lk(g_sess.progressMutex);
    g_sess.progressSnapshot = p;
}

static void FinishResourcesLocked() {
    if (g_sess.downloadStarted) {
        SendKcpLocked(EncodeClientEmit(0, "DownloadFinish", {}));
        g_sess.downloadStarted = false;
    }
    UpdateProgressSnapshotLocked(false);
    std::vector<uint8_t> dc = {kTypeDownloadComplete};
    SendKcpLocked(dc);
    g_sess.resourcesReady = true;
    g_sess.resourcesReadyMs.store(NowMs(), std::memory_order_relaxed);

    // Flush any CreateBrowser acks that arrived while downloading
    for (const auto &ack : g_sess.pendingBrowserAcks) {
        std::vector<OmpArg> reply(3);
        reply[0].type = kArgBool;   reply[0].boolVal = true;
        reply[1].type = kArgInt;    reply[1].intVal = 0;
        reply[2].type = kArgString; reply[2].strVal = "Successfully created";
        SendKcpLocked(EncodeClientEmit(ack.first, "BrowserCreateResult", reply));
    }
    g_sess.pendingBrowserAcks.clear();

    CEF_LOGI("Aurora CEF resources READY (%zu/%zu)! Local bridge: %s",
             g_sess.completed.size(), g_sess.manifest.size(), GetLocalHostUrl().c_str());
    if (g_sess.readyCb) {
        std::string url = GetLocalHostUrl();
        g_sess.readyCb(url.c_str());
    }
}

static void DrainKcpLocked() {
    if (!g_sess.kcp) return;
    std::vector<uint8_t> msg;
    while (g_sess.kcp->recv(msg)) {
        g_sess.kcpMsgsDelivered++;
        g_sess.lastKcpMsgMs = NowMs();
        if (msg.size() < 24 + 16) continue;
        std::vector<uint8_t> plain;
        if (!secretboxDecrypt(plain, msg.data() + 24, msg.size() - 24, msg.data(), g_sess.rxKey)) {
            CEF_LOGW("KCP secretboxDecrypt failed (msgLen=%zu)", msg.size());
            continue;
        }
        Reader r{plain.data(), plain.size(), 0};
        uint8_t type = 0;
        if (!r.U8(type)) continue;

        if (type == kTypeServerConfig) {
            std::vector<uint8_t> mkey;
            uint8_t loaderUi = 0;
            if (!r.Bytes(mkey, 64) || !r.U8(loaderUi)) continue;
            g_sess.masterKey = std::move(mkey);
            g_sess.expectedFiles.clear();

            std::vector<std::pair<std::string, std::string>> toReq;
            g_sess.totalManifestBytes = 0;
            g_sess.completedBytes = 0;
            g_sess.speedWindowStartMs = NowMs();
            g_sess.speedWindowBytes = 0;
            g_sess.speedBytesPerSec = 0.0;
            g_sess.activeFileName.clear();
            g_sess.activeFileReceived = 0;
            g_sess.activeFileTotal = 0;
            size_t cachedHits = 0;
            for (const auto &kv : g_sess.manifest) {
                g_sess.totalManifestBytes += kv.second.size;
                std::vector<uint8_t> cachedBytes;
                if (ReadCachedPak(kv.second.hash, kv.second.size, cachedBytes) &&
                    LoadPakIntoVfsLocked(kv.second.resource, cachedBytes.data(), cachedBytes.size())) {
                    g_sess.completed.insert(kv.first);
                    g_sess.completedBytes += kv.second.size;
                    cachedHits++;
                    continue;
                }
                g_sess.expectedFiles[kv.first] = kv.second;
                toReq.emplace_back(kv.second.resource, kv.second.path);
                if (g_sess.activeFileName.empty()) {
                    g_sess.activeFileName = kv.second.path.empty() ? kv.second.resource : kv.second.path;
                    g_sess.activeFileTotal = kv.second.size;
                }
            }
            if (cachedHits > 0) {
                CEF_LOGI("Loaded %zu/%zu CEF UI pack(s) from disk cache!", cachedHits, g_sess.manifest.size());
            }

            if (toReq.empty()) {
                if (g_sess.manifest.empty()) SetLastVfsErr("manifest_0");
                FinishResourcesLocked();
            } else {
                g_sess.downloadStarted = true;
                g_sess.lastFileDataMs = NowMs();
                g_sess.lastRetryMs = g_sess.lastFileDataMs;
                g_sess.downloadRetries = 0;
                UpdateProgressSnapshotLocked(true);
                SendKcpLocked(EncodeClientEmit(0, "DownloadStart", {}));
                std::vector<uint8_t> req;
                WriteU8(req, kTypeRequestFiles);
                WriteU16(req, (uint16_t)toReq.size());
                for (const auto &f : toReq) {
                    WriteStr(req, f.first);
                    WriteStr(req, f.second);
                }
                SendKcpLocked(req);
                CEF_LOGI("Requesting %zu CEF UI pack(s) from server...", toReq.size());
            }
        } else if (type == kTypeFileData) {
            std::string resName, relPath, fileHash;
            int32_t chunkIdx = 0, totalChunks = 0;
            std::vector<uint8_t> data;
            if (!r.Str(resName) || !r.Str(relPath) || !r.Str(fileHash) ||
                !r.I32(chunkIdx) || !r.I32(totalChunks) || !r.Bytes(data, 64 * 1024)) {
                continue;
            }
            std::string key = resName + "/" + relPath;
            auto it = g_sess.expectedFiles.find(key);
            if (it == g_sess.expectedFiles.end()) continue;
            if (totalChunks <= 0 || chunkIdx < 0 || chunkIdx >= totalChunks) continue;

            AssemblingFile &af = g_sess.assembling[key];
            if (af.totalChunks == 0) {
                af.meta = it->second;
                af.totalChunks = totalChunks;
                af.chunks.resize((size_t)totalChunks);
                af.present.assign((size_t)totalChunks, false);
            }
            uint64_t now = NowMs();
            g_sess.lastFileDataMs = now;
            if (!af.present[(size_t)chunkIdx]) {
                size_t chunkSz = data.size();
                af.chunks[(size_t)chunkIdx] = std::move(data);
                af.present[(size_t)chunkIdx] = true;
                af.receivedBytes += chunkSz;
                g_sess.speedWindowBytes += chunkSz;
                if (now >= g_sess.speedWindowStartMs + 500) {
                    double dt = (double)(now - g_sess.speedWindowStartMs) / 1000.0;
                    if (dt > 0.0) {
                        double inst = (double)g_sess.speedWindowBytes / dt;
                        g_sess.speedBytesPerSec = (g_sess.speedBytesPerSec > 0.0)
                            ? (g_sess.speedBytesPerSec * 0.4 + inst * 0.6)
                            : inst;
                    }
                    g_sess.speedWindowStartMs = now;
                    g_sess.speedWindowBytes = 0;
                }
                const char *slash = strrchr(relPath.c_str(), '/');
                g_sess.activeFileName = (slash && slash[1]) ? std::string(slash + 1)
                                      : (!relPath.empty() ? relPath : resName);
                g_sess.activeFileReceived = af.receivedBytes;
                g_sess.activeFileTotal = af.meta.size;
                UpdateProgressSnapshotLocked(true);
            }
            bool allPresent = true;
            for (bool ok : af.present) { if (!ok) { allPresent = false; break; } }
            if (!allPresent) continue;

            std::vector<uint8_t> complete;
            complete.reserve((size_t)af.meta.size);
            for (const auto &c : af.chunks) complete.insert(complete.end(), c.begin(), c.end());
            uint64_t metaSize = af.meta.size;
            std::string metaHash = af.meta.hash;
            g_sess.assembling.erase(key);

            if (complete.size() == metaSize &&
                EqualsIgnoreCase(sha256Hex(complete.data(), complete.size()), metaHash)) {
                if (LoadPakIntoVfsLocked(resName, complete.data(), complete.size())) {
                    WriteCachedPak(metaHash, complete.data(), complete.size());
                }
                g_sess.completed.insert(key);
                g_sess.completedBytes += metaSize;
                g_sess.expectedFiles.erase(key);
                UpdateProgressSnapshotLocked(g_sess.completed.size() < g_sess.manifest.size());
                if (g_sess.completed.size() >= g_sess.manifest.size()) {
                    FinishResourcesLocked();
                }
            } else {
                SetLastVfsErr("hash_" + std::to_string(complete.size()) + "/" + std::to_string(metaSize));
            }
        } else if (type == kTypeEmitEvent || type == kTypeEmitBrowserEvent) {
            int32_t browserId = 0;
            std::string evName;
            uint8_t argc = 0;
            if (!r.I32(browserId) || !r.Str(evName) || !r.U8(argc)) continue;
            std::vector<OmpArg> args;
            args.reserve(argc);
            bool ok = true;
            for (uint8_t i = 0; i < argc && ok; ++i) {
                uint8_t t = 0;
                if (!r.U8(t)) { ok = false; break; }
                OmpArg a; a.type = t;
                if (t == kArgString) ok = r.Str(a.strVal);
                else if (t == kArgInt) ok = r.I32(a.intVal);
                else if (t == kArgFloat) ok = r.F32(a.floatVal);
                else if (t == kArgBool) { uint8_t b = 0; ok = r.U8(b); a.boolVal = (b != 0); }
                else ok = false;
                if (ok) args.push_back(std::move(a));
            }
            if (ok) {
                CEF_LOGI("Server CEF event: browser=%d event='%s' args=%u",
                         browserId, evName.c_str(), argc);
                // Extract real browserId from args[0] for CreateBrowser and reply BrowserCreateResult
                if (evName == "SetBrowserVisible" || evName == "FocusBrowser") {
                    CEF_LOGI("  -> %s args=%s", evName.c_str(), ArgsToJson(args).c_str());
                }
                if (evName == "SetKeyCapture" && !args.empty()) {
                    bool en = (args[0].type == kArgBool) ? args[0].boolVal : (args[0].intVal != 0);
                    g_sess.keyCaptureEnabled = en;
                    CEF_LOGI("  -> SetKeyCapture=%d", en ? 1 : 0);
                } else if (evName == "EnableKey" && args.size() >= 2 && args[0].type == kArgInt) {
                    int32_t vk = args[0].intVal;
                    bool en = (args[1].type == kArgBool) ? args[1].boolVal : (args[1].intVal != 0);
                    if (en) g_sess.enabledKeys.insert(vk);
                    else g_sess.enabledKeys.erase(vk);
                    CEF_LOGI("  -> EnableKey vk=0x%X (%d) enabled=%d", vk, vk, en ? 1 : 0);
                } else if (evName == "hud:qbSlot" && args.size() >= 4 &&
                           args[0].type == kArgInt && args[1].type == kArgString &&
                           args[2].type == kArgInt && args[3].type == kArgInt) {
                    SampOverlay::SetQuickbarSlot(args[0].intVal, args[1].strVal.c_str(),
                                                 args[2].intVal, args[3].intVal);
                } else if (evName == "hud:qbState" && args.size() >= 3 &&
                           args[0].type == kArgInt && args[1].type == kArgInt &&
                           args[2].type == kArgInt) {
                    SampOverlay::SetQuickbarState(args[0].intVal != 0, args[1].intVal != 0,
                                                  args[2].intVal);
                } else if (evName == "cam:open") {
                    float maxR = 20.0f;
                    bool isAdm = false;
                    if (!args.empty()) {
                        maxR = (args[0].type == kArgFloat) ? args[0].floatVal : (float)args[0].intVal;
                    }
                    if (args.size() >= 2) {
                        isAdm = (args[1].type == kArgBool) ? args[1].boolVal : (args[1].intVal != 0);
                    }
                    CinematicCam::Enter(maxR, isAdm);
                } else if (evName == "cam:close") {
                    CinematicCam::Exit();
                }
                if (evName == "FocusBrowser" && args.size() >= 2 && args[0].type == kArgInt && args[1].type == kArgBool) {
                    {
                        std::lock_guard<std::mutex> elk(g_sess.evMutex);
                        auto it = g_sess.activeBrowsers.find(args[0].intVal);
                        if (it != g_sess.activeBrowsers.end()) {
                            it->second.focused = args[1].boolVal;
                            if (args[1].boolVal) it->second.visible = true;
                        }
                    }
                    if (args[1].boolVal) g_sess.focusedBrowsers.insert(args[0].intVal);
                    else g_sess.focusedBrowsers.erase(args[0].intVal);
                    bool nowFocused = !g_sess.focusedBrowsers.empty();
                    if (nowFocused != g_sess.hasFocusedBrowser.load()) {
                        g_sess.hasFocusedBrowser = nowFocused;
                        CEF_LOGI("CEF interactive focus -> %s (active=%zu)", nowFocused ? "ON" : "OFF", g_sess.focusedBrowsers.size());
                    }
                } else if (evName == "DestroyBrowser" && !args.empty() && args[0].type == kArgInt) {
                    {
                        std::lock_guard<std::mutex> elk(g_sess.evMutex);
                        g_sess.activeBrowsers.erase(args[0].intVal);
                    }
                    g_sess.focusedBrowsers.erase(args[0].intVal);
                    bool nowFocused = !g_sess.focusedBrowsers.empty();
                    if (nowFocused != g_sess.hasFocusedBrowser.load()) {
                        g_sess.hasFocusedBrowser = nowFocused;
                        CEF_LOGI("CEF interactive focus -> %s (active=%zu)", nowFocused ? "ON" : "OFF", g_sess.focusedBrowsers.size());
                    }
                } else if (evName == "SetBrowserVisible" && args.size() >= 2 && args[0].type == kArgInt &&
                           args[1].type == kArgBool) {
                    {
                        std::lock_guard<std::mutex> elk(g_sess.evMutex);
                        auto it = g_sess.activeBrowsers.find(args[0].intVal);
                        if (it != g_sess.activeBrowsers.end()) {
                            it->second.visible = args[1].boolVal;
                            if (!args[1].boolVal) it->second.focused = false;
                        }
                    }
                    if (!args[1].boolVal) {
                        g_sess.focusedBrowsers.erase(args[0].intVal);
                        bool nowFocused = !g_sess.focusedBrowsers.empty();
                        if (nowFocused != g_sess.hasFocusedBrowser.load()) {
                            g_sess.hasFocusedBrowser = nowFocused;
                            CEF_LOGI("CEF interactive focus -> %s (active=%zu)", nowFocused ? "ON" : "OFF", g_sess.focusedBrowsers.size());
                        }
                    }
                } else if (evName == "LoadUrl" && args.size() >= 2 && args[0].type == kArgInt && args[1].type == kArgString) {
                    std::lock_guard<std::mutex> elk(g_sess.evMutex);
                    auto it = g_sess.activeBrowsers.find(args[0].intVal);
                    if (it != g_sess.activeBrowsers.end()) {
                        it->second.url = args[1].strVal;
                    }
                }
                if (evName == "CreateBrowser" && !args.empty() && args[0].type == kArgInt) {
                    int32_t realBid = args[0].intVal;
                    const char *urlStr = (args.size() >= 2 && args[1].type == kArgString) ? args[1].strVal.c_str() : "";
                    // aurora-mp/omp-cef CreateBrowser args: [browserId, url, focused, controls_chat]
                    // NOTE: args[3] is controls_chat, NOT hidden!
                    bool focused = (args.size() >= 3 && args[2].type == kArgBool) ? args[2].boolVal : false;
                    bool controlsChat = (args.size() >= 4 && args[3].type == kArgBool) ? args[3].boolVal : false;
                    {
                        std::lock_guard<std::mutex> elk(g_sess.evMutex);
                        Session::ActiveBrowserRec rec;
                        rec.url = urlStr;
                        rec.visible = true;
                        rec.focused = focused;
                        rec.controlsChat = controlsChat;
                        g_sess.activeBrowsers[realBid] = std::move(rec);
                    }
                    if (focused) {
                        g_sess.focusedBrowsers.insert(realBid);
                        if (!g_sess.hasFocusedBrowser.load()) {
                            g_sess.hasFocusedBrowser = true;
                            CEF_LOGI("CEF interactive focus -> ON (via CreateBrowser id=%d)", realBid);
                        }
                    }
                    CEF_LOGI("  -> CreateBrowser id=%d url='%s' focused=%d controlsChat=%d",
                             realBid, urlStr, focused ? 1 : 0, controlsChat ? 1 : 0);
                    if (g_sess.resourcesReady) {
                        std::vector<OmpArg> reply(3);
                        reply[0].type = kArgBool;   reply[0].boolVal = true;
                        reply[1].type = kArgInt;    reply[1].intVal = 0;
                        reply[2].type = kArgString; reply[2].strVal = "Successfully created";
                        SendKcpLocked(EncodeClientEmit(realBid, "BrowserCreateResult", reply));
                    } else {
                        g_sess.pendingBrowserAcks.emplace_back(realBid, evName);
                    }
                }
                PushServerEventJson(browserId, evName, args);
            }
        }
    }
}

static void HandleUdpLocked(const uint8_t *data, size_t len) {
    if (g_sess.state == 3 && g_sess.kcp) {
        g_sess.udpRxPackets++;
        int rc = g_sess.kcp->input(data, len);
        if (rc < 0) {
            CEF_LOGW("KCP input error rc=%d len=%zu conv=%u", rc, len, g_sess.kcp->conv());
            return;
        }
        g_sess.lastRxMs = NowMs();
        DrainKcpLocked();
        return;
    }

    Reader r{data, len, 0};
    uint8_t type = 0;
    if (!r.U8(type)) return;

    if (type == kTypeHandshakeChallenge && (g_sess.state == 1 || g_sess.state == 2)) {
        std::vector<uint8_t> cookie, serverPk;
        if (!r.Bytes(cookie, 64) || !r.Bytes(serverPk, 32) || serverPk.size() != 32) return;

        g_sess.cookie = std::move(cookie);
        generateKeypair(g_sess.clientPk, g_sess.clientSk);
        if (!kxClientSessionKeys(g_sess.rxKey, g_sess.txKey,
                                 g_sess.clientPk, g_sess.clientSk, serverPk.data())) {
            std::memset(g_sess.clientSk, 0, sizeof(g_sess.clientSk));
            return;
        }
        std::memset(g_sess.clientSk, 0, sizeof(g_sess.clientSk));
        g_sess.hasKeys = true;
        g_sess.state = 2;
        g_sess.finalizeAttempts = 0;
        g_sess.nextActionMs = NowMs() + 800;

        std::vector<uint8_t> fin;
        WriteU8(fin, kTypeHandshakeFinalize);
        WriteBytes(fin, g_sess.cookie.data(), (uint32_t)g_sess.cookie.size());
        WriteBytes(fin, g_sess.clientPk, 32);
        SendRawLocked(fin.data(), fin.size());
        CEF_LOGI("HandshakeChallenge received -> sent HandshakeFinalize");
    } else if (type == kTypeJoinResponse && (g_sess.state == 2 || g_sess.state == 1)) {
        uint8_t acc = 0;
        uint32_t convId = 0;
        std::string manifestJson;
        if (!r.U8(acc) || !r.U32(convId) || !r.Str(manifestJson)) return;

        if (!acc) {
            uint8_t reason = 0;
            uint32_t srvVer = 0, cliVer = 0;
            std::string msg;
            if (r.Has(1)) r.U8(reason);
            if (r.Has(4)) r.U32(srvVer);
            if (r.Has(4)) r.U32(cliVer);
            if (r.Has(2)) r.Str(msg);
            if (srvVer != 0 && srvVer != g_sess.clientVersion && !g_sess.versionAdapted) {
                g_sess.clientVersion = srvVer;
                g_sess.versionAdapted = true;
                g_sess.state = 1;
                g_sess.hasKeys = false;
                g_sess.nextActionMs = NowMs();
                return;
            }
            g_sess.running = false;
            return;
        }

        if (!g_sess.hasKeys) return;
        g_sess.kcp.reset(new Kcp(convId, [](const uint8_t *d, size_t l) {
            SendRawLocked(d, l);
        }));
        g_sess.kcp->setNodelay(true, 10, 2, true);
        g_sess.kcp->setWindowSize(256, 256);
        g_sess.state = 3;
        g_sess.connected = true;
        uint64_t now = NowMs();
        g_sess.lastRxMs = now;
        g_sess.lastKcpMsgMs = now;
        g_sess.lastProbeMs = now;
        g_sess.lastHealthLogMs = now;
        g_sess.udpRxPackets = 0;
        g_sess.kcpMsgsDelivered = 0;
        ParseManifestJson(manifestJson, g_sess.manifest);
        CEF_LOGI("Aurora CEF CONNECTED! kcpConv=%u manifestFiles=%zu", convId, g_sess.manifest.size());
    }
}

static void WorkerLoop() {
    uint8_t buf[8192];
    while (g_sess.running) {
        {
            std::lock_guard<std::mutex> lock(g_sess.mutex);
            if (!g_sess.running || g_sess.sock == kInvalidSocket) break;

            for (;;) {
                sockaddr_in from{};
                socklen_t fromLen = sizeof(from);
                int n = (int)recvfrom(g_sess.sock, (char *)buf, sizeof(buf), 0,
                                      (sockaddr *)&from, &fromLen);
                if (n <= 0) break;
                HandleUdpLocked(buf, (size_t)n);
            }

            uint64_t now = NowMs();
            if (g_sess.state == 1 && now >= g_sess.nextActionMs) {
                g_sess.joinAttempts++;
                if (g_sess.joinAttempts > kMaxJoinAttempts) {
                    CEF_LOGW("Aurora CEF handshake timed out after %d RequestJoin attempts", kMaxJoinAttempts);
                    g_sess.running = false;
                    break;
                }
                // Keep the SAME UDP socket across normal retries so in-flight HandshakeChallenge
                // replies are never dropped by the OS; only rotate every 6th attempt for stale NAT.
                if (g_sess.joinAttempts > 1 && (g_sess.joinAttempts % 6) == 0) {
                    SocketHandle ns = CreateNonBlockingUdp();
                    if (ns != kInvalidSocket) {
                        CloseSock(g_sess.sock);
                        g_sess.sock = ns;
                    }
                }
                std::vector<uint8_t> req;
                WriteU8(req, kTypeRequestJoin);
                WriteI32(req, g_sess.playerId);
                WriteU32(req, g_sess.clientVersion);
                SendRawLocked(req.data(), req.size());
                uint64_t retryDelay = (g_sess.joinAttempts <= 4) ? 350 : ((g_sess.joinAttempts <= 12) ? 600 : 900);
                g_sess.nextActionMs = now + retryDelay;
            } else if (g_sess.state == 2 && now >= g_sess.nextActionMs) {
                g_sess.finalizeAttempts++;
                if (g_sess.finalizeAttempts <= 4 && g_sess.hasKeys && !g_sess.cookie.empty()) {
                    std::vector<uint8_t> fin;
                    WriteU8(fin, kTypeHandshakeFinalize);
                    WriteBytes(fin, g_sess.cookie.data(), (uint32_t)g_sess.cookie.size());
                    WriteBytes(fin, g_sess.clientPk, 32);
                    SendRawLocked(fin.data(), fin.size());
                    g_sess.nextActionMs = now + 800;
                } else {
                    g_sess.state = 1;
                    g_sess.hasKeys = false;
                    g_sess.nextActionMs = now + 200;
                }
            } else if (g_sess.state == 3 && g_sess.kcp) {
                g_sess.kcp->update((uint32_t)now);
                DrainKcpLocked();

                // Standard KCP keepalive probe (kCmdWask -> server replies kCmdWins):
                // Keeps router/NAT/CGNAT UDP mappings alive during multi-hour sessions AND
                // proves liveness even when waitSnd() == 0 (no outbound client events).
                if (g_sess.lastRxMs != 0 && (now - g_sess.lastRxMs) >= 10000 &&
                    (now - g_sess.lastProbeMs) >= 5000) {
                    g_sess.lastProbeMs = now;
                    g_sess.kcp->sendProbe();
                }

                // Periodic 60s health telemetry for long-session diagnostics
                if (g_sess.lastHealthLogMs != 0 && (now - g_sess.lastHealthLogMs) >= 60000) {
                    g_sess.lastHealthLogMs = now;
                    CEF_LOGI("KCP health: udpRx=%llu msgs=%llu rcvNxt=%u rcvBuf=%zu rcvQ=%zu waitSnd=%zu rmtWnd=%u lastRxAgo=%llums",
                             (unsigned long long)g_sess.udpRxPackets,
                             (unsigned long long)g_sess.kcpMsgsDelivered,
                             g_sess.kcp->rcvNxt(),
                             g_sess.kcp->rcvBufSize(),
                             g_sess.kcp->rcvQueueSize(),
                             g_sess.kcp->waitSnd(),
                             g_sess.kcp->rmtWnd(),
                             (unsigned long long)(now - g_sess.lastRxMs));
                }

                // Auto-recover if KCP hits dead-link (20 unacked retransmits), receives ZERO
                // responses to keepalive probes for >25s (NAT timeout / server drop), OR
                // rcvBuf_ is wedged waiting on a missing segment for >15s.
                bool kcpDead = g_sess.kcp->isDead();
                bool kcpSilent = (g_sess.lastRxMs != 0 && (now - g_sess.lastRxMs) > 25000);
                bool kcpRcvWedged = (g_sess.kcp->rcvBufSize() > 0 && g_sess.lastKcpMsgMs != 0 &&
                                     (now - g_sess.lastKcpMsgMs) > 15000);
                if (kcpDead || kcpSilent || kcpRcvWedged) {
                    const char *reason = kcpDead ? "dead" : (kcpRcvWedged ? "rcv_wedged" : "silent_timeout");
                    CEF_LOGW("Aurora CEF KCP link %s (udpRx=%llu msgs=%llu rcvNxt=%u rcvBuf=%zu rcvQ=%zu waitSnd=%zu rmtWnd=%u lastRxAgo=%llums) -> auto-reconnecting (fresh UDP socket, VFS cached)",
                             reason,
                             (unsigned long long)g_sess.udpRxPackets,
                             (unsigned long long)g_sess.kcpMsgsDelivered,
                             g_sess.kcp->rcvNxt(),
                             g_sess.kcp->rcvBufSize(),
                             g_sess.kcp->rcvQueueSize(),
                             g_sess.kcp->waitSnd(),
                             g_sess.kcp->rmtWnd(),
                             (unsigned long long)(now - g_sess.lastRxMs));
                    g_sess.kcp.reset();
                    g_sess.hasKeys = false;
                    g_sess.connected = false;
                    g_sess.focusedBrowsers.clear();
                    g_sess.hasFocusedBrowser = false;
                    g_sess.assembling.clear();
                    g_sess.pendingBrowserAcks.clear();
                    g_sess.downloadStarted = false;
                    {
                        std::lock_guard<std::mutex> elk(g_sess.evMutex);
                        g_sess.eventQueue.clear();
                        g_sess.activeBrowsers.clear();
                        g_sess.eventQueue.push_back("{\"browserId\":0,\"event\":\"__ResetAllBrowsers\",\"args\":[]}");
                    }
                    // Open a fresh UDP socket immediately so aurora-mp/omp-cef cleanly accepts RequestJoin rejoin
                    SocketHandle ns = CreateNonBlockingUdp();
                    if (ns != kInvalidSocket) {
                        CloseSock(g_sess.sock);
                        g_sess.sock = ns;
                    }
                    g_sess.state = 1;
                    g_sess.joinAttempts = 0;
                    g_sess.finalizeAttempts = 0;
                    g_sess.nextActionMs = now + 200;
                    continue;
                }
                if (g_sess.downloadStarted && !g_sess.resourcesReady && g_sess.lastFileDataMs != 0) {
                    uint64_t idleMs = now - g_sess.lastFileDataMs;
                    if (idleMs > 4000 && (now - g_sess.lastRetryMs) > 4000 && g_sess.downloadRetries < 4) {
                        std::vector<std::pair<std::string, std::string>> missing;
                        for (const auto &kv : g_sess.manifest) {
                            if (g_sess.completed.find(kv.first) == g_sess.completed.end()) {
                                missing.emplace_back(kv.second.resource, kv.second.path);
                            }
                        }
                        if (!missing.empty()) {
                            g_sess.downloadRetries++;
                            g_sess.lastRetryMs = now;
                            std::vector<uint8_t> req;
                            WriteU8(req, kTypeRequestFiles);
                            WriteU16(req, (uint16_t)missing.size());
                            for (const auto &f : missing) {
                                WriteStr(req, f.first);
                                WriteStr(req, f.second);
                            }
                            SendKcpLocked(req);
                            CEF_LOGI("Re-requesting %zu missing CEF UI pack(s) (retry %d/4)...",
                                     missing.size(), g_sess.downloadRetries);
                        }
                    } else if (idleMs > 30000) {
                        CEF_LOGW("CEF download stall timeout (%zu/%zu loaded) -> proceeding",
                                 g_sess.completed.size(), g_sess.manifest.size());
                        if (GetLastVfsError().empty()) {
                            SetLastVfsErr("stall_" + std::to_string(g_sess.completed.size()) + "/" + std::to_string(g_sess.manifest.size()));
                        }
                        FinishResourcesLocked();
                    }
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(g_sess.downloadStarted ? 2 : 10));
    }
}

// ---------------------------------------------------------------------------
// Localhost HTTP + JS Bridge Server (serves decrypted VFS + /__cef_host.html)
// ---------------------------------------------------------------------------

static const char *GuessMime(const std::string &path) {
    auto endsWith = [&](const char *ext) {
        size_t el = strlen(ext);
        return path.size() >= el && EqualsIgnoreCase(path.substr(path.size() - el), ext);
    };
    if (endsWith(".html") || endsWith(".htm")) return "text/html; charset=utf-8";
    if (endsWith(".js") || endsWith(".mjs")) return "application/javascript; charset=utf-8";
    if (endsWith(".css")) return "text/css; charset=utf-8";
    if (endsWith(".json")) return "application/json; charset=utf-8";
    if (endsWith(".svg")) return "image/svg+xml";
    if (endsWith(".png")) return "image/png";
    if (endsWith(".jpg") || endsWith(".jpeg")) return "image/jpeg";
    if (endsWith(".webp")) return "image/webp";
    if (endsWith(".woff2")) return "font/woff2";
    if (endsWith(".woff")) return "font/woff";
    if (endsWith(".ttf")) return "font/ttf";
    if (endsWith(".mp3")) return "audio/mpeg";
    if (endsWith(".ogg")) return "audio/ogg";
    return "application/octet-stream";
}

static const char *kCefBridgeJs = R"JS(
(function(){
  if (window.cef && window.cef.__rlInit) return;
  const __qsBid = parseInt(new URLSearchParams(window.location.search).get('__bid') || '0', 10);
  if (!isNaN(__qsBid) && __qsBid !== 0) window.__cefBrowserId = __qsBid;
  const listeners = {};
  const earlyQueue = [];
  const api = {
    __rlInit: true,
    emit: function(name) {
      const args = Array.prototype.slice.call(arguments, 1);
      const bid = window.__cefBrowserId || 0;
      fetch('/__cef_emit', {
        method: 'POST',
        headers: {'Content-Type':'application/json'},
        body: JSON.stringify({ browserId: bid, event: name, args: args })
      }).catch(function(){});
    },
    on: function(name, cb) {
      if (!listeners[name]) listeners[name] = [];
      listeners[name].push(cb);
      // Replay any early server events that arrived before React/Vue mounted its listener
      const now = Date.now();
      for (var i = earlyQueue.length - 1; i >= 0; --i) {
        if (now - earlyQueue[i].ts > 5000) { earlyQueue.splice(i, 1); continue; }
      }
      for (var i = 0; i < earlyQueue.length; ) {
        if (earlyQueue[i].event === name) {
          var item = earlyQueue.splice(i, 1)[0];
          try { cb.apply(null, item.args || []); } catch(e) {}
        } else {
          ++i;
        }
      }
    },
    off: function(name, cb) {
      if (!listeners[name]) return;
      listeners[name] = listeners[name].filter(function(f){ return f !== cb; });
    },
    set_focus: function(f) {},
    hide: function(h) {},
    isChatInputOpen: function() { return false; },
    exitGame: function() {}
  };
  window.cef = api;
  window.gecko = api;
  window.addEventListener('message', function(ev) {
    if (!ev.data || ev.data.__ompCef !== true) return;
    if (typeof ev.data.browserId === 'number') window.__cefBrowserId = ev.data.browserId;
    const cbs = listeners[ev.data.event];
    if (cbs && cbs.length > 0) {
      for (var i = 0; i < cbs.length; ++i) {
        try { cbs[i].apply(null, ev.data.args || []); } catch(e) {}
      }
    } else {
      if (earlyQueue.length >= 64) earlyQueue.shift();
      earlyQueue.push({ event: ev.data.event, args: ev.data.args || [], ts: Date.now() });
    }
  });
})();
)JS";

static const char *kCefHostHtml = R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1.0, minimum-scale=1.0, maximum-scale=1.0, user-scalable=no, viewport-fit=cover"><style>
html,body{margin:0;padding:0;width:100%;height:100%;overflow:hidden;background:transparent;}
iframe{position:fixed;inset:0;width:100%;height:100%;border:0;background:transparent;contain:layout style paint;transform:translateZ(0);backface-visibility:hidden;}
</style></head><body>
<script>
const browsers = new Map();
let hudZ = 10;
let focusZ = 1000000000;
function nextHudZ() {
  if (++hudZ >= 999999000) hudZ = 10;
  return String(hudZ);
}
function nextFocusZ() {
  if (++focusZ >= 2000000000) focusZ = 1000000000;
  return String(focusZ);
}
function rewriteUrl(url) {
  if (!url) return '';
  const low = url.toLowerCase();
  if (low.startsWith('http://cef/')) return '/vfs/' + url.slice(11);
  if (low.startsWith('https://cef/')) return '/vfs/' + url.slice(12);
  if (low.startsWith('cef://')) return '/vfs/' + url.slice(6);
  if (low.startsWith('http://') || low.startsWith('https://')) return url;
  return '/vfs/' + url.replace(/^\/+/, '');
}
function disposeIframe(el) {
  try { el.src = 'about:blank'; } catch(e) {}
  try { el.remove(); } catch(e) {}
}
function handleCmd(msg) {
  try {
    const ev = msg.event, args = msg.args || [];
    if (ev === '__SetOverlayHidden') {
      document.body.style.display = args[0] ? 'none' : '';
      return;
    }
    if (ev === '__ResetAllBrowsers') {
      browsers.forEach((rec) => disposeIframe(rec.el));
      browsers.clear();
      return;
    }
    if (ev === 'CreateBrowser') {
      const id = args[0] ?? msg.browserId;
      const url = rewriteUrl(args[1] || '');
      // aurora-mp/omp-cef CreateBrowser args: [browserId, url, focused, controls_chat]
      // args[3] is controls_chat, NOT hidden — CreateBrowser is always created visible!
      const focused = !!args[2];
      if (browsers.has(id)) disposeIframe(browsers.get(id).el);
      const f = document.createElement('iframe');
      const rec = { el: f, loaded: false, focused: focused, queue: [] };
      f.style.display = '';
      f.style.pointerEvents = focused ? 'auto' : 'none';
      f.style.zIndex = focused ? nextFocusZ() : nextHudZ();
      f.src = url + (url.includes('?') ? '&' : '?') + '__bid=' + encodeURIComponent(id);
      f.allow = 'autoplay';
      f.onload = () => {
        rec.loaded = true;
        try { f.contentWindow.__cefBrowserId = id; } catch(e){}
        if (f.style.pointerEvents === 'auto') {
          try { f.focus(); if (f.contentWindow) f.contentWindow.focus(); } catch(e){}
        }
        while (rec.queue.length > 0) {
          const m = rec.queue.shift();
          try { f.contentWindow.postMessage(m, '*'); } catch(e){}
        }
      };
      document.body.appendChild(f);
      browsers.set(id, rec);
    } else if (ev === 'DestroyBrowser') {
      const id = args[0] ?? msg.browserId;
      if (browsers.has(id)) { disposeIframe(browsers.get(id).el); browsers.delete(id); }
    } else if (ev === 'ReloadBrowser') {
      const id = args[0] ?? msg.browserId;
      if (browsers.has(id)) {
        const rec = browsers.get(id);
        rec.loaded = false;
        try { rec.el.contentWindow.location.reload(); } catch(e) { rec.el.src = rec.el.src; }
      }
    } else if (ev === 'SetBrowserVisible') {
      const id = args[0] ?? msg.browserId;
      const vis = !!args[1];
      if (browsers.has(id)) {
        const rec = browsers.get(id);
        rec.el.style.display = vis ? '' : 'none';
        if (vis) {
          rec.el.style.zIndex = rec.focused ? nextFocusZ() : nextHudZ();
        } else {
          rec.focused = false;
          rec.el.style.pointerEvents = 'none';
        }
      }
    } else if (ev === 'FocusBrowser') {
      const id = args[0] ?? msg.browserId;
      const foc = !!args[1];
      if (browsers.has(id)) {
        const rec = browsers.get(id);
        rec.focused = foc;
        rec.el.style.pointerEvents = foc ? 'auto' : 'none';
        if (foc) {
          rec.el.style.display = '';
          rec.el.style.zIndex = nextFocusZ();
          try { rec.el.focus(); if (rec.el.contentWindow) rec.el.contentWindow.focus(); } catch(e){}
        } else {
          rec.el.style.zIndex = nextHudZ();
        }
      }
    } else if (ev === 'SetBrowserLayer') {
      const id = args[0] ?? msg.browserId;
      const z = Number(args[1] || 0);
      if (browsers.has(id)) {
        const rec = browsers.get(id);
        if (!rec.focused) {
          const clamped = Math.max(1, Math.min(999999000, isNaN(z) ? 1 : z));
          rec.el.style.zIndex = String(clamped);
        }
      }
    } else if (ev === 'LoadUrl') {
      const id = args[0] ?? msg.browserId;
      if (browsers.has(id)) {
        const rec = browsers.get(id);
        rec.loaded = false;
        const u = rewriteUrl(args[1] || '');
        rec.el.src = u + (u.includes('?') ? '&' : '?') + '__bid=' + encodeURIComponent(id);
      }
    } else {
      const target = browsers.get(msg.browserId);
      const payload = { __ompCef: true, browserId: msg.browserId, event: ev, args: args };
      if (target) {
        if (target.loaded && target.el.contentWindow) target.el.contentWindow.postMessage(payload, '*');
        else target.queue.push(payload);
      } else {
        browsers.forEach((rec, id) => {
          const p = { __ompCef: true, browserId: id, event: ev, args: args };
          if (rec.loaded && rec.el.contentWindow) rec.el.contentWindow.postMessage(p, '*');
          else rec.queue.push(p);
        });
      }
    }
  } catch(e) {
    console.error('[CEF-Host] handleCmd error:', e && e.message ? e.message : String(e));
  }
}
async function poll() {
  let ok = false;
  let ctrl = null;
  let timer = null;
  try {
    if (typeof AbortController !== 'undefined') {
      ctrl = new AbortController();
      timer = setTimeout(() => { try { ctrl.abort(); } catch(e) {} }, 8000);
    }
    const r = await fetch('/__cef_poll', {
      cache: 'no-store',
      signal: ctrl ? ctrl.signal : undefined
    });
    if (r.ok) {
      ok = true;
      const list = await r.json();
      if (list.length > 0) {
        for (const m of list) handleCmd(m);
      }
    } else {
      console.error('[CEF-Host] poll HTTP status:', r.status);
    }
  } catch(e) {
    console.error('[CEF-Host] poll error:', e && e.message ? e.message : String(e));
  } finally {
    if (timer) clearTimeout(timer);
  }
  setTimeout(poll, ok ? 0 : 80);
}
poll();
</script></body></html>)HTML";

static void AppendHttpResponse(std::string &out, const char *status, const char *mime,
                               const void *body, size_t bodyLen, bool cacheable = false,
                               bool keepAlive = true) {
    char hdr[512];
    int hlen = snprintf(hdr, sizeof(hdr),
                        "HTTP/1.1 %s\r\n"
                        "Content-Type: %s\r\n"
                        "Content-Length: %zu\r\n"
                        "Access-Control-Allow-Origin: *\r\n"
                        "Cache-Control: %s\r\n"
                        "Connection: %s\r\n"
                        "%s\r\n",
                        status, mime, bodyLen,
                        cacheable ? "public, max-age=86400, immutable" : "no-store",
                        keepAlive ? "keep-alive" : "close",
                        keepAlive ? "Keep-Alive: timeout=30\r\n" : "");
    out.reserve(out.size() + (size_t)hlen + bodyLen);
    out.append(hdr, (size_t)hlen);
    if (body && bodyLen > 0) {
        out.append((const char *)body, bodyLen);
    }
}

struct HttpConn {
    SocketHandle fd = kInvalidSocket;
    std::string readBuf;
    std::string writeBuf;
    size_t writeOff = 0;
    bool closeAfterWrite = false;
    bool waitingPoll = false;
    bool pollKeepAlive = true;
    uint64_t pollStartMs = 0;
    uint64_t lastActivityMs = 0;
};

static bool IsWouldBlock() {
#if defined(_WIN32)
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINTR;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
#endif
}

static bool FlushHttpConn(HttpConn &conn) {
    while (conn.writeOff < conn.writeBuf.size()) {
        size_t rem = conn.writeBuf.size() - conn.writeOff;
#ifdef MSG_NOSIGNAL
        int sendFlags = MSG_NOSIGNAL;
#else
        int sendFlags = 0;
#endif
        int n = (int)send(conn.fd, conn.writeBuf.data() + conn.writeOff,
                          (int)std::min<size_t>(rem, 65536), sendFlags);
        if (n > 0) {
            conn.writeOff += (size_t)n;
        } else {
            if (n < 0 && IsWouldBlock()) return true;
            return false;
        }
    }
    conn.writeBuf.clear();
    conn.writeOff = 0;
    return !conn.closeAfterWrite;
}

static void ProcessHttpRequest(HttpConn &conn, const std::string &hdrs, const std::string &bodyStr, uint64_t now) {
    char method[16] = {}, rawPath[1024] = {}, httpVer[16] = {};
    if (sscanf(hdrs.c_str(), "%15s %1023s %15s", method, rawPath, httpVer) < 2) {
        conn.closeAfterWrite = true;
        return;
    }

    bool clientWantsClose = (hdrs.find("Connection: close") != std::string::npos ||
                             hdrs.find("connection: close") != std::string::npos ||
                             strcmp(httpVer, "HTTP/1.0") == 0);
    bool keepAlive = !clientWantsClose && g_sess.running;
    if (!keepAlive) conn.closeAfterWrite = true;

    std::string path(rawPath);
    size_t qpos = path.find('?');
    if (qpos != std::string::npos) path.resize(qpos);

    if (path == "/__cef_host.html") {
        uint32_t loadNum = g_sess.hostLoadCount.fetch_add(1, std::memory_order_relaxed) + 1;
        g_sess.lastHttpPollMs.store(now, std::memory_order_relaxed);
        if (loadNum > 1) {
            std::lock_guard<std::mutex> lk(g_sess.evMutex);
            if (!g_sess.activeBrowsers.empty()) {
                CEF_LOGI("CEF host reloaded (#%u) -> replaying %zu active browser(s)",
                         loadNum, g_sess.activeBrowsers.size());
                std::deque<std::string> replay;
                for (const auto &kv : g_sess.activeBrowsers) {
                    int32_t bid = kv.first;
                    const auto &rec = kv.second;
                    replay.push_back("{\"browserId\":0,\"event\":\"CreateBrowser\",\"args\":[" +
                                     std::to_string(bid) + ",\"" + JsonEscape(rec.url) + "\"," +
                                     (rec.focused ? "true" : "false") + "," +
                                     (rec.controlsChat ? "true" : "false") + "]}");
                    if (!rec.visible) {
                        replay.push_back("{\"browserId\":0,\"event\":\"SetBrowserVisible\",\"args\":[" +
                                         std::to_string(bid) + ",false]}");
                    }
                    if (rec.focused) {
                        replay.push_back("{\"browserId\":0,\"event\":\"FocusBrowser\",\"args\":[" +
                                         std::to_string(bid) + ",true]}");
                    }
                }
                for (size_t ri = replay.size(); ri-- > 0; ) {
                    g_sess.eventQueue.push_front(std::move(replay[ri]));
                }
            }
        }
        AppendHttpResponse(conn.writeBuf, "200 OK", "text/html; charset=utf-8",
                           kCefHostHtml, strlen(kCefHostHtml), false, keepAlive);
    } else if (path == "/__cef_bridge.js") {
        AppendHttpResponse(conn.writeBuf, "200 OK", "application/javascript; charset=utf-8",
                           kCefBridgeJs, strlen(kCefBridgeJs), true, keepAlive);
    } else if (path == "/__cef_poll") {
        g_sess.lastHttpPollMs.store(now, std::memory_order_relaxed);
        // Always route through HttpServerLoop's zero-loss FlushHttpConn + batch-restore path
        // so an aborted keep-alive socket can NEVER drop CreateBrowser / SetBrowserVisible events.
        conn.waitingPoll = true;
        conn.pollKeepAlive = keepAlive;
        conn.pollStartMs = now;
    } else if (path == "/__cef_emit" && strcmp(method, "POST") == 0) {
        if (!bodyStr.empty()) {
            const char *body = bodyStr.c_str();
            int32_t bid = 0;
            const char *bp = strstr(body, "\"browserId\":");
            if (bp) bid = atoi(bp + 12);
            std::string evName;
            const char *ep = strstr(body, "\"event\":\"");
            if (ep) {
                ep += 9;
                const char *ee = strchr(ep, '\"');
                if (ee) evName.assign(ep, ee - ep);
            }
            std::string argsJson = "[]";
            const char *ap = strstr(body, "\"args\":");
            if (ap) argsJson = ap + 7;
            if (!evName.empty()) {
                CEF_LOGI("Client CEF emit: browser=%d event='%s' args=%s", bid, evName.c_str(), argsJson.c_str());
                SendClientEventJson(bid, evName, argsJson);
            }
        }
        AppendHttpResponse(conn.writeBuf, "200 OK", "application/json", "{\"ok\":true}", 11, false, keepAlive);
    } else if (path.compare(0, 5, "/vfs/") == 0) {
        std::string rest = path.substr(5);
        size_t slash = rest.find('/');
        std::string res = (slash == std::string::npos) ? rest : rest.substr(0, slash);
        std::string inner = (slash == std::string::npos) ? "index.html" : rest.substr(slash + 1);
        std::vector<uint8_t> data;
        if (LookupVfs(res, inner, data)) {
            const char *mime = GuessMime(inner);
            if (strstr(mime, "text/html") != nullptr) {
                CEF_LOGI("HTTP 200 HTML: /vfs/%s/%s (%zu bytes)", res.c_str(), inner.c_str(), data.size());
            }
            bool isText = (strstr(mime, "text/") != nullptr || strstr(mime, "javascript") != nullptr);
            if (isText) {
                std::string text((const char *)data.data(), data.size());
                auto replaceAll = [](std::string &s, const char *from, const char *to) {
                    size_t flen = strlen(from), tlen = strlen(to), p = 0;
                    while ((p = s.find(from, p)) != std::string::npos) {
                        s.replace(p, flen, to);
                        p += tlen;
                    }
                };
                replaceAll(text, "http://cef/", "/vfs/");
                replaceAll(text, "https://cef/", "/vfs/");
                replaceAll(text, "cef://", "/vfs/");
                if (strstr(mime, "text/html") != nullptr) {
                    const char *inject = "<script src=\"/__cef_bridge.js\"></script>";
                    size_t hpos = text.find("<head>");
                    if (hpos != std::string::npos) text.insert(hpos + 6, inject);
                    else text.insert(0, inject);
                }
                AppendHttpResponse(conn.writeBuf, "200 OK", mime, text.data(), text.size(), true, keepAlive);
            } else {
                AppendHttpResponse(conn.writeBuf, "200 OK", mime, data.data(), data.size(), true, keepAlive);
            }
        } else {
            CEF_LOGW("VFS miss: /vfs/%s/%s", res.c_str(), inner.c_str());
            const char *emptyHtml = "<!DOCTYPE html><html><body style=\"margin:0;background:transparent;\"></body></html>";
            AppendHttpResponse(conn.writeBuf, "200 OK", "text/html; charset=utf-8",
                               emptyHtml, strlen(emptyHtml), false, keepAlive);
        }
    } else {
        std::vector<uint8_t> data;
        bool served = false;
        const char *ref = strstr(hdrs.c_str(), "Referer:");
        if (!ref) ref = strstr(hdrs.c_str(), "referer:");
        if (ref) {
            const char *vp = strstr(ref, "/vfs/");
            const char *eol = strstr(ref, "\r\n");
            if (vp && (!eol || vp < eol)) {
                vp += 5;
                const char *sl = strchr(vp, '/');
                if (sl && (!eol || sl < eol)) {
                    std::string res(vp, sl - vp);
                    std::string inner = path;
                    while (!inner.empty() && inner.front() == '/') inner.erase(inner.begin());
                    if (LookupVfs(res, inner, data)) {
                        const char *mime = GuessMime(inner);
                        AppendHttpResponse(conn.writeBuf, "200 OK", mime, data.data(), data.size(), true, keepAlive);
                        served = true;
                    }
                }
            }
        }
        if (!served) {
            CEF_LOGW("HTTP 404: %s %s", method, path.c_str());
            AppendHttpResponse(conn.writeBuf, "404 Not Found", "text/plain", "Not Found", 9, false, keepAlive);
        }
    }
}

static bool TryConsumeRequests(HttpConn &conn, uint64_t now) {
    while (!conn.waitingPoll && !conn.closeAfterWrite) {
        size_t he = conn.readBuf.find("\r\n\r\n");
        if (he == std::string::npos) break;
        size_t headerEnd = he + 4;
        size_t contentLength = 0;
        size_t clPos = conn.readBuf.find("Content-Length:");
        if (clPos == std::string::npos || clPos >= headerEnd) {
            clPos = conn.readBuf.find("content-length:");
        }
        if (clPos != std::string::npos && clPos < headerEnd) {
            int clv = atoi(conn.readBuf.c_str() + clPos + 15);
            if (clv > 0) contentLength = (size_t)clv;
            if (contentLength > 512 * 1024) return false;
        }
        if (conn.readBuf.size() < headerEnd + contentLength) break;

        std::string hdrs = conn.readBuf.substr(0, headerEnd);
        std::string bodyStr = (contentLength > 0) ? conn.readBuf.substr(headerEnd, contentLength) : std::string();
        conn.readBuf.erase(0, headerEnd + contentLength);
        ProcessHttpRequest(conn, hdrs, bodyStr, now);
    }
    return true;
}

// Single-threaded non-blocking WSAPoll/poll HTTP/1.1 Keep-Alive server.
// Handles up to 256 concurrent persistent connections with ZERO worker-thread starvation,
// ZERO 12-second blocking waits, and ZERO TIME_WAIT port exhaustion over multi-hour sessions.
static void HttpServerLoop() {
    std::vector<HttpConn> conns;
    conns.reserve(32);
    char chunk[16384];
    uint64_t lastWatchdogLogMs = 0;

    while (g_sess.running && g_sess.httpListen != kInvalidSocket) {
        uint64_t now = NowMs();

        // Wake any parked /__cef_poll connections immediately when events are queued or 250ms passed
        bool anyWaitingPoll = false;
        bool hasQueuedEvents = false;
        {
            std::lock_guard<std::mutex> lk(g_sess.evMutex);
            hasQueuedEvents = !g_sess.eventQueue.empty();
        }

        for (size_t i = 0; i < conns.size(); ) {
            HttpConn &c = conns[i];
            if (c.waitingPoll) {
                if (hasQueuedEvents) {
                    std::vector<std::string> batch;
                    std::string json = "[";
                    {
                        std::lock_guard<std::mutex> lk(g_sess.evMutex);
                        bool first = true;
                        while (!g_sess.eventQueue.empty()) {
                            if (!first) json += ",";
                            first = false;
                            json += g_sess.eventQueue.front();
                            batch.push_back(std::move(g_sess.eventQueue.front()));
                            g_sess.eventQueue.pop_front();
                        }
                        hasQueuedEvents = !g_sess.eventQueue.empty();
                    }
                    json += "]";
                    c.waitingPoll = false;
                    c.lastActivityMs = now;
                    AppendHttpResponse(c.writeBuf, "200 OK", "application/json; charset=utf-8",
                                       json.data(), json.size(), false, c.pollKeepAlive);
                    if (!FlushHttpConn(c)) {
                        // If zero bytes were written (aborted/dead poll socket), restore batch so no
                        // CreateBrowser / FocusBrowser / UI events are lost.
                        if (c.writeOff == 0 && !batch.empty()) {
                            std::lock_guard<std::mutex> lk(g_sess.evMutex);
                            for (size_t b = batch.size(); b-- > 0; ) {
                                g_sess.eventQueue.push_front(std::move(batch[b]));
                            }
                            hasQueuedEvents = true;
                        }
                        CloseSock(c.fd);
                        conns.erase(conns.begin() + (ptrdiff_t)i);
                        continue;
                    }
                } else if (now - c.pollStartMs >= 2000) {
                    c.waitingPoll = false;
                    c.lastActivityMs = now;
                    AppendHttpResponse(c.writeBuf, "200 OK", "application/json; charset=utf-8",
                                       "[]", 2, false, c.pollKeepAlive);
                    if (!FlushHttpConn(c)) {
                        CloseSock(c.fd);
                        conns.erase(conns.begin() + (ptrdiff_t)i);
                        continue;
                    }
                } else {
                    anyWaitingPoll = true;
                }
            }
            ++i;
        }

        // Diagnostic watchdog: log if Chromium stops polling for >5s while resources are ready
        uint64_t lastPoll = g_sess.lastHttpPollMs.load(std::memory_order_relaxed);
        if (g_sess.resourcesReady.load(std::memory_order_relaxed) && lastPoll != 0 &&
            (now - lastPoll) > 5000 && (now - lastWatchdogLogMs) > 5000) {
            size_t qsz = 0;
            {
                std::lock_guard<std::mutex> lk(g_sess.evMutex);
                qsz = g_sess.eventQueue.size();
            }
            lastWatchdogLogMs = now;
            CEF_LOGW("CEF HTTP poll stalled! lastPollAgo=%llums eventQueue=%zu activeConns=%zu",
                     (unsigned long long)(now - lastPoll), qsz, conns.size());
        }

        g_sess.activeHttpConns.store((uint32_t)conns.size(), std::memory_order_relaxed);

#if defined(_WIN32)
        std::vector<WSAPOLLFD> pfds;
        pfds.reserve(1 + conns.size());
        WSAPOLLFD lfd{};
        lfd.fd = g_sess.httpListen;
        lfd.events = POLLRDNORM;
        pfds.push_back(lfd);
        for (const auto &c : conns) {
            WSAPOLLFD p{};
            p.fd = c.fd;
            p.events = POLLRDNORM;
            if (c.writeOff < c.writeBuf.size()) p.events |= POLLWRNORM;
            pfds.push_back(p);
        }
        int timeoutMs = anyWaitingPoll ? 5 : 15;
        int rc = WSAPoll(pfds.data(), (ULONG)pfds.size(), timeoutMs);
#else
        std::vector<struct pollfd> pfds;
        pfds.reserve(1 + conns.size());
        struct pollfd lfd{};
        lfd.fd = g_sess.httpListen;
        lfd.events = POLLIN;
        pfds.push_back(lfd);
        for (const auto &c : conns) {
            struct pollfd p{};
            p.fd = c.fd;
            p.events = POLLIN;
            if (c.writeOff < c.writeBuf.size()) p.events |= POLLOUT;
            pfds.push_back(p);
        }
        int timeoutMs = anyWaitingPoll ? 5 : 15;
        int rc = poll(pfds.data(), (nfds_t)pfds.size(), timeoutMs);
#endif
        now = NowMs();

        if (rc > 0) {
            // Service existing connections FIRST so pfds[1..polledCount] stays 1:1 with conns[0..polledCount-1]
            // even if accepting new connections later triggers eviction at the 256-socket cap.
            size_t polledCount = pfds.size() - 1;
            for (size_t i = polledCount; i-- > 0; ) {
                short rev = pfds[i + 1].revents;
                if (rev == 0) continue;
                HttpConn &c = conns[i];
                bool dead = false;
                bool peerHup = (rev & POLLHUP) != 0;

                if (rev & (POLLERR | POLLNVAL)) {
                    dead = true;
                }

                // Always drain readable data BEFORE honoring POLLHUP (handles Connection: close half-close)
                if (!dead && (rev & (
#if defined(_WIN32)
                        POLLRDNORM
#else
                        POLLIN
#endif
                    ))) {
                    bool sawEof = false;
                    for (;;) {
                        int n = (int)recv(c.fd, chunk, sizeof(chunk), 0);
                        if (n > 0) {
                            c.readBuf.append(chunk, (size_t)n);
                            c.lastActivityMs = now;
                            if (c.readBuf.size() > 540 * 1024) { dead = true; break; }
                        } else if (n == 0) {
                            sawEof = true;
                            break;
                        } else {
                            if (!IsWouldBlock()) dead = true;
                            break;
                        }
                    }
                    if (!dead && !c.readBuf.empty()) {
                        if (!TryConsumeRequests(c, now)) {
                            dead = true;
                        } else if (c.writeOff < c.writeBuf.size()) {
                            if (!FlushHttpConn(c)) dead = true;
                        }
                    }
                    if (sawEof && c.writeOff >= c.writeBuf.size()) {
                        dead = true;
                    }
                }

                if (!dead && (rev & (
#if defined(_WIN32)
                        POLLWRNORM
#else
                        POLLOUT
#endif
                    ))) {
                    c.lastActivityMs = now;
                    if (!FlushHttpConn(c)) dead = true;
                }

                if (!dead && peerHup && c.writeOff >= c.writeBuf.size()) {
                    dead = true;
                }

                if (dead) {
                    CloseSock(c.fd);
                    conns.erase(conns.begin() + (ptrdiff_t)i);
                }
            }

            // Accept pending incoming connections AFTER servicing pfds[1..polledCount]
            if (pfds[0].revents & (
#if defined(_WIN32)
                    POLLRDNORM
#else
                    POLLIN
#endif
                )) {
                for (;;) {
                    sockaddr_in cli{};
                    socklen_t clen = sizeof(cli);
                    SocketHandle ns = accept(g_sess.httpListen, (sockaddr *)&cli, &clen);
                    if (ns == kInvalidSocket) break;

                    int nodelay = 1;
                    setsockopt(ns, IPPROTO_TCP, TCP_NODELAY, (const char *)&nodelay, sizeof(nodelay));
#if defined(_WIN32)
                    u_long nb = 1;
                    ioctlsocket(ns, FIONBIO, &nb);
#else
                    int fl = fcntl(ns, F_GETFL, 0);
                    if (fl >= 0) fcntl(ns, F_SETFL, fl | O_NONBLOCK);
#ifdef SO_NOSIGPIPE
                    int noSigPipe = 1;
                    setsockopt(ns, SOL_SOCKET, SO_NOSIGPIPE, &noSigPipe, sizeof(noSigPipe));
#endif
#endif
                    if (conns.size() >= 256) {
                        for (size_t k = 0; k < conns.size(); ++k) {
                            if (!conns[k].waitingPoll && conns[k].writeOff >= conns[k].writeBuf.size()) {
                                CloseSock(conns[k].fd);
                                conns.erase(conns.begin() + (ptrdiff_t)k);
                                break;
                            }
                        }
                    }
                    HttpConn hc;
                    hc.fd = ns;
                    hc.lastActivityMs = now;
                    conns.push_back(std::move(hc));
                }
            }
        }

        // Sweep idle Keep-Alive sockets (>30s with no traffic)
        for (size_t i = conns.size(); i-- > 0; ) {
            HttpConn &c = conns[i];
            if (!c.waitingPoll && c.writeOff >= c.writeBuf.size() && (now - c.lastActivityMs) > 30000) {
                CloseSock(c.fd);
                conns.erase(conns.begin() + (ptrdiff_t)i);
            }
        }
    }

    for (auto &c : conns) {
        CloseSock(c.fd);
    }
    conns.clear();
    g_sess.activeHttpConns.store(0, std::memory_order_relaxed);
}

static void StartHttpBridge() {
    SocketHandle ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ls == kInvalidSocket) return;
    int reuse = 1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, (const char *)&reuse, sizeof(reuse));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(0);
    if (bind(ls, (const sockaddr *)&addr, sizeof(addr)) != 0 || listen(ls, 128) != 0) {
        CloseSock(ls);
        return;
    }
    socklen_t alen = sizeof(addr);
    if (getsockname(ls, (sockaddr *)&addr, &alen) == 0) {
        g_sess.httpPort = ntohs(addr.sin_port);
    }
#if defined(_WIN32)
    u_long mode = 1;
    ioctlsocket(ls, FIONBIO, &mode);
#else
    int flags = fcntl(ls, F_GETFL, 0);
    if (flags >= 0) fcntl(ls, F_SETFL, flags | O_NONBLOCK);
#endif
    g_sess.httpListen = ls;
    g_sess.lastHttpPollMs.store(0, std::memory_order_relaxed);
    g_sess.httpThread = std::thread(HttpServerLoop);
    CEF_LOGI("Local CEF HTTP/VFS bridge listening on http://127.0.0.1:%u/__cef_host.html (non-blocking poll)",
             g_sess.httpPort.load());
}

} // namespace

void SetReadyCallback(ReadyCallback cb) {
    g_sess.readyCb = cb;
}

void SetCacheDir(const char *dir) {
    std::lock_guard<std::mutex> lk(g_cacheDirMutex);
    g_cacheDir = (dir && dir[0]) ? std::string(dir) : std::string();
}

void Start(const char *host, uint16_t gamePort, int32_t playerId) {
    Stop();
    if (!host || !host[0] || gamePort == 0) return;

    uint16_t cefPort = (uint16_t)(gamePort + kCefPortOffset);
    sockaddr_in remote{};
    remote.sin_family = AF_INET;
    remote.sin_port = htons(cefPort);

    if (inet_pton(AF_INET, host, &remote.sin_addr) != 1) {
        struct addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        struct addrinfo *res = nullptr;
        if (getaddrinfo(host, nullptr, &hints, &res) != 0 || !res) {
            CEF_LOGW("Failed to resolve CEF host %s", host);
            return;
        }
        remote.sin_addr = ((sockaddr_in *)res->ai_addr)->sin_addr;
        freeaddrinfo(res);
    }

    SocketHandle s = CreateNonBlockingUdp();
    if (s == kInvalidSocket) return;

    {
        std::lock_guard<std::mutex> lock(g_sess.mutex);
        g_sess.sock = s;
        g_sess.remote = remote;
        g_sess.playerId = playerId;
        g_sess.clientVersion = kDefaultClientVersion;
        g_sess.versionAdapted = false;
        g_sess.state = 1;
        g_sess.joinAttempts = 0;
        g_sess.finalizeAttempts = 0;
        g_sess.nextActionMs = NowMs() + 100;
        g_sess.hasKeys = false;
        g_sess.kcp.reset();
        g_sess.connected = false;
        g_sess.resourcesReady = false;
        g_sess.manifest.clear();
        g_sess.expectedFiles.clear();
        g_sess.assembling.clear();
        g_sess.completed.clear();
        g_sess.downloadStarted = false;
        g_sess.pendingBrowserAcks.clear();
        g_sess.focusedBrowsers.clear();
        g_sess.hasFocusedBrowser = false;
        g_sess.keyCaptureEnabled = false;
        g_sess.enabledKeys.clear();
        {
            std::lock_guard<std::mutex> elk(g_sess.evMutex);
            g_sess.eventQueue.clear();
            g_sess.activeBrowsers.clear();
        }
        g_sess.resourcesReadyMs.store(0, std::memory_order_relaxed);
        g_sess.hostLoadCount.store(0, std::memory_order_relaxed);
        g_sess.running = true;
    }

    StartHttpBridge();
    CEF_LOGI("Starting Aurora CEF handshake to %s:%u (playerId=%d)", host, cefPort, playerId);
    g_sess.worker = std::thread(WorkerLoop);
}

void Stop() {
    SocketHandle toClose = kInvalidSocket;
    SocketHandle httpClose = kInvalidSocket;
    {
        std::lock_guard<std::mutex> lock(g_sess.mutex);
        g_sess.running = false;
        g_sess.connected = false;
        g_sess.resourcesReady = false;
        g_sess.state = 0;
        g_sess.kcp.reset();
        g_sess.pendingBrowserAcks.clear();
        g_sess.focusedBrowsers.clear();
        g_sess.hasFocusedBrowser = false;
        g_sess.httpPort = 0;
    }
    g_sess.evCv.notify_all();
    // Join both non-blocking loops BEFORE closing sockets to prevent FD-reuse races.
    if (g_sess.worker.joinable()) g_sess.worker.join();
    if (g_sess.httpThread.joinable()) g_sess.httpThread.join();
    {
        std::lock_guard<std::mutex> lock(g_sess.mutex);
        toClose = g_sess.sock;
        g_sess.sock = kInvalidSocket;
        httpClose = g_sess.httpListen;
        g_sess.httpListen = kInvalidSocket;
    }
    if (toClose != kInvalidSocket) CloseSock(toClose);
    if (httpClose != kInvalidSocket) CloseSock(httpClose);
    {
        std::lock_guard<std::mutex> elk(g_sess.evMutex);
        g_sess.eventQueue.clear();
        g_sess.activeBrowsers.clear();
    }
    g_sess.resourcesReadyMs.store(0, std::memory_order_relaxed);
    g_sess.hostLoadCount.store(0, std::memory_order_relaxed);
    CEF_LOGI("Aurora CEF stopped cleanly");
}

bool IsConnected() { return g_sess.connected.load(); }
bool IsResourcesReady() { return g_sess.resourcesReady.load(); }
bool IsHttpPollStalled() {
    if (!g_sess.resourcesReady.load(std::memory_order_relaxed)) return false;
    uint64_t now = NowMs();
    uint64_t lastPoll = g_sess.lastHttpPollMs.load(std::memory_order_relaxed);
    if (lastPoll == 0) {
        uint64_t readyAt = g_sess.resourcesReadyMs.load(std::memory_order_relaxed);
        return (readyAt != 0 && (now - readyAt) > 6500);
    }
    return (now - lastPoll) > 6500;
}
bool HasFocusedBrowser() { return g_sess.hasFocusedBrowser.load(); }
void SetGameMenuActive(bool active) {
    bool prev = g_sess.gameMenuActive.exchange(active);
    if (prev != active) {
        std::string item = std::string("{\"browserId\":0,\"event\":\"__SetOverlayHidden\",\"args\":[") +
                           (active ? "true" : "false") + "]}";
        {
            std::lock_guard<std::mutex> lk(g_sess.evMutex);
            g_sess.eventQueue.push_back(std::move(item));
        }
        g_sess.evCv.notify_all();
    }
}
bool IsGameMenuActive() { return g_sess.gameMenuActive.load(); }

DownloadProgress GetDownloadProgress() {
    std::lock_guard<std::mutex> lk(g_sess.progressMutex);
    return g_sess.progressSnapshot;
}
uint16_t GetHttpPort() { return g_sess.httpPort.load(); }
int GetVfsResourceCount() {
    std::lock_guard<std::mutex> vl(g_sess.vfsMutex);
    return (int)g_sess.vfs.size();
}
std::string GetLastVfsError() {
    std::lock_guard<std::mutex> lk(g_vfsErrMutex);
    return g_lastVfsErr;
}

bool OnKeyEvent(int32_t vkCode, int32_t scancode, bool isDown, int32_t modifiers) {
    if (vkCode <= 0) return false;
    std::lock_guard<std::mutex> lock(g_sess.mutex);
    if (g_sess.state != 3 || !g_sess.kcp || !g_sess.keyCaptureEnabled) return false;
    if (g_sess.enabledKeys.find(vkCode) == g_sess.enabledKeys.end()) return false;

    // Emit PressKey packet (aurora-mp/omp-cef ClientEmitEvent format: 5 args: key, scancode, modifiers, isDown, repeat)
    std::vector<OmpArg> args(5);
    args[0].type = kArgInt;  args[0].intVal = vkCode;
    args[1].type = kArgInt;  args[1].intVal = scancode;
    args[2].type = kArgInt;  args[2].intVal = modifiers;
    args[3].type = kArgBool; args[3].boolVal = isDown;
    args[4].type = kArgBool; args[4].boolVal = false;
    SendKcpLocked(EncodeClientEmit(0, "PressKey", args));
    if (isDown) {
        CEF_LOGI("Forwarded CEF hotkey: vk=0x%X (%d)", vkCode, vkCode);
    }
    return true;
}

std::string GetLocalHostUrl() {
    uint16_t p = g_sess.httpPort.load();
    if (p == 0) return "";
    return "http://127.0.0.1:" + std::to_string(p) + "/__cef_host.html";
}

bool LookupVfs(const std::string &resource, const std::string &internalPath, std::vector<uint8_t> &out) {
    std::string path = internalPath;
    while (!path.empty() && path.front() == '/') path.erase(path.begin());
    std::lock_guard<std::mutex> vl(g_sess.vfsMutex);
    auto rit = g_sess.vfs.find(resource);
    if (rit == g_sess.vfs.end()) {
        for (const auto &kv : g_sess.vfs) {
            if (EqualsIgnoreCase(kv.first, resource)) { rit = g_sess.vfs.find(kv.first); break; }
        }
    }
    if (rit == g_sess.vfs.end()) return false;
    auto fit = rit->second.find(path);
    if (fit == rit->second.end()) {
        for (const auto &kv : rit->second) {
            if (EqualsIgnoreCase(kv.first, path)) { fit = rit->second.find(kv.first); break; }
        }
    }
    if (fit == rit->second.end()) return false;
    out = fit->second;
    return true;
}

void SendClientEventJson(int32_t browserId, const std::string &eventName, const std::string &argsJson) {
    std::vector<OmpArg> args;
    // Minimal JSON array parser for strings/numbers/booleans
    size_t i = 0, n = argsJson.size();
    while (i < n && argsJson[i] != '[') ++i;
    if (i < n && argsJson[i] == '[') ++i;
    while (i < n) {
        while (i < n && (argsJson[i] == ' ' || argsJson[i] == ',' || argsJson[i] == '\t' || argsJson[i] == '\r' || argsJson[i] == '\n')) ++i;
        if (i >= n || argsJson[i] == ']') break;
        if (argsJson[i] == '\"') {
            ++i;
            OmpArg a; a.type = kArgString;
            while (i < n && argsJson[i] != '\"') {
                if (argsJson[i] == '\\' && i + 1 < n) { ++i; a.strVal.push_back(argsJson[i++]); }
                else a.strVal.push_back(argsJson[i++]);
            }
            if (i < n) ++i;
            args.push_back(std::move(a));
        } else if (argsJson.compare(i, 4, "true") == 0) {
            OmpArg a; a.type = kArgBool; a.boolVal = true;
            args.push_back(a); i += 4;
        } else if (argsJson.compare(i, 5, "false") == 0) {
            OmpArg a; a.type = kArgBool; a.boolVal = false;
            args.push_back(a); i += 5;
        } else {
            size_t start = i;
            bool isFloat = false;
            while (i < n && argsJson[i] != ',' && argsJson[i] != ']' && argsJson[i] != ' ') {
                if (argsJson[i] == '.' || argsJson[i] == 'e' || argsJson[i] == 'E') isFloat = true;
                ++i;
            }
            std::string tok = argsJson.substr(start, i - start);
            OmpArg a;
            if (isFloat) { a.type = kArgFloat; a.floatVal = strtof(tok.c_str(), nullptr); }
            else { a.type = kArgInt; a.intVal = (int32_t)strtol(tok.c_str(), nullptr, 10); }
            args.push_back(a);
        }
    }

    if (eventName == "hud:hitboxes" && !args.empty() && args[0].type == kArgString) {
        SampOverlay::SetHudHitboxesNormalized(args[0].strVal.c_str());
        return;
    }

    if (eventName == "cam:cmd" && !args.empty() && args[0].type == kArgString) {
        float fVal = 0.0f;
        int iVal = 0;
        if (args.size() >= 2) {
            fVal = (args[1].type == kArgFloat) ? args[1].floatVal : (float)args[1].intVal;
            iVal = (args[1].type == kArgInt) ? args[1].intVal : (int)fVal;
        }
        if (args.size() >= 3) {
            iVal = (args[2].type == kArgInt) ? args[2].intVal : (args[2].type == kArgBool ? (args[2].boolVal ? 1 : 0) : iVal);
        }
        CinematicCam::HandleCefCommand(args[0].strVal.c_str(), fVal, iVal);
        if (args[0].strVal == "fly") {
            std::lock_guard<std::mutex> lock(g_sess.mutex);
            if (iVal != 0) {
                g_sess.focusedBrowsers.erase(browserId);
            } else {
                g_sess.focusedBrowsers.insert(browserId);
            }
            g_sess.hasFocusedBrowser = !g_sess.focusedBrowsers.empty();
        }
        return;
    }

    std::lock_guard<std::mutex> lock(g_sess.mutex);
    if (g_sess.state == 3 && g_sess.kcp) {
        SendKcpLocked(EncodeClientEmit(browserId, eventName, args));
    }
}

void LogDiagnostic(const char *tag, const char *msg) {
    if (!msg) return;
    CEF_LOGI("[%s] %s", (tag && tag[0]) ? tag : "Diag", msg);
}

} // namespace OmpCefHandshake
