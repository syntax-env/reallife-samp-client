// Zero-dependency native Windows Discord Rich Presence (IPC Named Pipe) client.
// Talks directly to \\.\pipe\discord-ipc-0..9 on a background thread (zero FPS impact).

#include "reallife/DiscordRpc.h"

#ifdef _WIN32
#include <windows.h>
#include <atomic>
#include <chrono>
#include <ctime>
#include <mutex>
#include <stdio.h>
#include <string>
#include <thread>

namespace DiscordRpc {

namespace {

struct PresenceState {
    bool connected = false;
    bool spawned = false;
    std::string playerName;
    uint16_t playerId = 0;
    std::string serverName;
    int onlinePlayers = 0;
    uint64_t version = 0;
};

static std::mutex g_mtx;
static std::string g_appId;
static PresenceState g_state;
static int64_t g_startTimestamp = 0;
static std::atomic<bool> g_running{false};
static std::thread g_worker;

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

static void DrainIpcReadable(HANDLE pipe) {
    if (pipe == INVALID_HANDLE_VALUE) return;
    DWORD avail = 0;
    char buf[1024];
    while (PeekNamedPipe(pipe, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
        DWORD toRead = (avail > sizeof(buf)) ? (DWORD)sizeof(buf) : avail;
        DWORD got = 0;
        if (!ReadFile(pipe, buf, toRead, &got, nullptr) || got == 0) break;
    }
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

        // Wait briefly for READY frame without blocking shutdown
        for (int w = 0; w < 20 && g_running.load(); ++w) {
            DWORD avail = 0;
            if (PeekNamedPipe(h, nullptr, 0, nullptr, &avail, nullptr) && avail >= 8) {
                DrainIpcReadable(h);
                return h;
            }
            Sleep(25);
        }
        // Even if READY was slow, keep pipe open and drain on next tick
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
             "}},\"nonce\":\"%u\"}",
             (unsigned long)pid,
             JsonEscape(details).c_str(),
             JsonEscape(state).c_str(),
             (long long)g_startTimestamp,
             nonce);

    return WriteIpcFrame(pipe, 1, json);
}

static void WorkerLoop() {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    uint64_t lastSentVer = 0;
    uint32_t nonce = 1;
    auto lastHeartbeat = std::chrono::steady_clock::now() - std::chrono::seconds(20);
    auto lastRetry = std::chrono::steady_clock::now() - std::chrono::seconds(10);

    while (g_running.load()) {
        std::string appId;
        PresenceState snap;
        {
            std::lock_guard<std::mutex> lock(g_mtx);
            appId = g_appId;
            snap = g_state;
        }

        auto now = std::chrono::steady_clock::now();
        if (pipe == INVALID_HANDLE_VALUE) {
            if (!appId.empty() &&
                std::chrono::duration_cast<std::chrono::seconds>(now - lastRetry).count() >= 5) {
                lastRetry = now;
                pipe = ConnectDiscordPipe(appId);
                if (pipe != INVALID_HANDLE_VALUE) {
                    lastSentVer = 0; // force immediate SET_ACTIVITY
                }
            }
        } else {
            DrainIpcReadable(pipe);
            bool needSend = (snap.version != lastSentVer) ||
                            (std::chrono::duration_cast<std::chrono::seconds>(now - lastHeartbeat).count() >= 15);
            if (needSend) {
                if (SendActivity(pipe, snap, nonce++)) {
                    lastSentVer = snap.version;
                    lastHeartbeat = now;
                } else {
                    CloseHandle(pipe);
                    pipe = INVALID_HANDLE_VALUE;
                    lastRetry = now;
                }
            }
        }

        for (int i = 0; i < 10 && g_running.load(); ++i) {
            Sleep(50);
        }
    }

    if (pipe != INVALID_HANDLE_VALUE) {
        // Clear presence cleanly on exit
        DWORD pid = GetCurrentProcessId();
        char clr[160];
        snprintf(clr, sizeof(clr),
                 "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":%lu},\"nonce\":\"%u\"}",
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
        g_startTimestamp = (int64_t)time(nullptr);
        g_state.version = 1;
    }
    g_worker = std::thread(WorkerLoop);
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
    if (g_worker.joinable()) {
        g_worker.join();
    }
}

} // namespace DiscordRpc
#endif
