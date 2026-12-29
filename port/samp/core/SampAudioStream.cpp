#include "SampAudioStream.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#if defined(__ANDROID__)
#include <android/log.h>
#include "AL/al.h"
#include "AL/alc.h"
#define AS_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASAAudioStream", __VA_ARGS__)
#define AS_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "GTASAAudioStream", __VA_ARGS__)
#elif defined(__APPLE__)
#include "AL/al.h"
#include "AL/alc.h"
#define AS_LOGI(...) do { printf("[GTASAAudioStream] " __VA_ARGS__); printf("\n"); } while (0)
#define AS_LOGW(...) do { fprintf(stderr, "[GTASAAudioStream] " __VA_ARGS__); fprintf(stderr, "\n"); } while (0)
#else
#include <AL/al.h>
#include <AL/alc.h>
#define AS_LOGI(...) do { printf("[GTASAAudioStream] " __VA_ARGS__); printf("\n"); } while (0)
#define AS_LOGW(...) do { fprintf(stderr, "[GTASAAudioStream] " __VA_ARGS__); fprintf(stderr, "\n"); } while (0)
#endif

#include "../../../thirdparty/mpg123-1.13.3/Mobile/mpg123.h"
#include "Code/Core/World.h"
#include "Code/Core/player.h"
#include "reallife/SampVoiceClient.h"

namespace samp {

namespace {

#if defined(_WIN32)
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
inline void CloseSocket(SocketHandle s) {
    if (s != INVALID_SOCKET) closesocket(s);
}
#else
using SocketHandle = int;
constexpr SocketHandle kInvalidSocket = -1;
inline void CloseSocket(SocketHandle s) {
    if (s >= 0) close(s);
}
#endif

constexpr int kNumStreamBuffers = 16;
constexpr int kMaxRedirects = 5;

std::mutex g_streamCtrlMutex;
std::thread g_streamThread;
std::atomic<bool> g_stopRequested{false};
std::atomic<uint32_t> g_streamGen{0};

std::atomic<bool> g_usePos{false};
std::atomic<float> g_posX{0.0f};
std::atomic<float> g_posY{0.0f};
std::atomic<float> g_posZ{0.0f};
std::atomic<float> g_radius{0.0f};
std::atomic<float> g_targetGain{1.0f};

std::once_flag g_mpg123InitOnce;

bool StartsWithCaseInsensitive(const char *s, const char *prefix) {
    while (*prefix) {
        if (!*s) return false;
        if (std::tolower((unsigned char)*s) != std::tolower((unsigned char)*prefix)) return false;
        ++s;
        ++prefix;
    }
    return true;
}

std::string TrimWhitespace(const std::string &s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        --end;
    }
    return s.substr(start, end - start);
}

bool ParseHttpUrl(const std::string &url, std::string &host, std::string &port, std::string &path) {
    if (StartsWithCaseInsensitive(url.c_str(), "https://")) {
        AS_LOGW("HTTPS audio stream URL not supported natively: %s", url.c_str());
        return false;
    }
    std::string rest = url;
    if (StartsWithCaseInsensitive(rest.c_str(), "http://")) {
        rest = rest.substr(7);
    } else if (rest.find("://") != std::string::npos) {
        AS_LOGW("Unsupported audio stream scheme: %s", url.c_str());
        return false;
    }

    size_t slashPos = rest.find('/');
    std::string authority = (slashPos == std::string::npos) ? rest : rest.substr(0, slashPos);
    path = (slashPos == std::string::npos) ? "/" : rest.substr(slashPos);
    if (authority.empty()) return false;

    size_t colonPos = authority.rfind(':');
    if (colonPos != std::string::npos && authority.find(']') == std::string::npos) {
        host = authority.substr(0, colonPos);
        port = authority.substr(colonPos + 1);
    } else {
        host = authority;
        port = "80";
    }
    if (port.empty()) port = "80";
    return !host.empty();
}

SocketHandle ConnectTcp(const std::string &host, const std::string &port) {
#if defined(_WIN32)
    static std::once_flag wsaOnce;
    std::call_once(wsaOnce, []() {
        WSADATA wsa{};
        WSAStartup(MAKEWORD(2, 2), &wsa);
    });
#endif

    struct addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *res = nullptr;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &res) != 0 || !res) {
        return kInvalidSocket;
    }

    SocketHandle sock = kInvalidSocket;
    for (struct addrinfo *p = res; p != nullptr; p = p->ai_next) {
        sock = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sock == kInvalidSocket) continue;

#if defined(_WIN32)
        DWORD timeoutMs = 4000;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&timeoutMs), sizeof(timeoutMs));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char *>(&timeoutMs), sizeof(timeoutMs));
#else
        struct timeval tv{4, 0};
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif

        if (connect(sock, p->ai_addr, static_cast<int>(p->ai_addrlen)) == 0) {
            break;
        }
        CloseSocket(sock);
        sock = kInvalidSocket;
    }
    freeaddrinfo(res);
    return sock;
}

class StreamDecoder {
public:
    ~StreamDecoder() { Cleanup(); }

    bool Init() {
        std::call_once(g_mpg123InitOnce, []() { mpg123_init(); });
        mh_ = mpg123_new(nullptr, nullptr);
        if (!mh_) return false;
        mpg123_param(mh_, MPG123_ADD_FLAGS, MPG123_QUIET, 0.0);
        mpg123_format_all(mh_);
        if (mpg123_open_feed(mh_) != MPG123_OK) {
            mpg123_delete(mh_);
            mh_ = nullptr;
            return false;
        }

        alGenSources(1, &source_);
        alGenBuffers(kNumStreamBuffers, buffers_);
        for (int i = 0; i < kNumStreamBuffers; ++i) {
            freeBuffers_.push_back(buffers_[i]);
        }
        alSourcef(source_, AL_GAIN, g_targetGain.load());
        return true;
    }

    void Feed(const uint8_t *data, size_t len, uint32_t gen) {
        if (!mh_ || len == 0) return;
        mpg123_feed(mh_, data, len);

        uint8_t pcm[8192];
        for (;;) {
            if (g_stopRequested.load() || g_streamGen.load() != gen) return;

            size_t done = 0;
            int err = mpg123_read(mh_, pcm, sizeof(pcm), &done);
            if (err == MPG123_NEW_FORMAT) {
                long rate = 0;
                int channels = 0, encoding = 0;
                if (mpg123_getformat(mh_, &rate, &channels, &encoding) == MPG123_OK) {
                    sampleRate_ = (ALsizei)rate;
                    alFormat_ = (channels == 1) ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16;
                }
            }
            if (done > 0 && sampleRate_ > 0 && alFormat_ != 0) {
                QueuePcm(pcm, done, gen);
            }
            if (err == MPG123_NEED_MORE || err == MPG123_DONE || (err != MPG123_OK && err != MPG123_NEW_FORMAT)) {
                break;
            }
        }
    }

    void UpdateGain() {
        if (source_) {
            alSourcef(source_, AL_GAIN, g_targetGain.load());
        }
    }

    void DrainAndCleanup(uint32_t gen) {
        while (source_ && !g_stopRequested.load() && g_streamGen.load() == gen) {
            UpdateGain();
            ALint state = 0;
            alGetSourcei(source_, AL_SOURCE_STATE, &state);
            if (state != AL_PLAYING) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
        }
        Cleanup();
    }

    void Cleanup() {
        if (source_) {
            alSourceStop(source_);
            alSourcei(source_, AL_BUFFER, 0);
            alDeleteSources(1, &source_);
            source_ = 0;
        }
        if (buffers_[0]) {
            alDeleteBuffers(kNumStreamBuffers, buffers_);
            std::memset(buffers_, 0, sizeof(buffers_));
        }
        freeBuffers_.clear();
        if (mh_) {
            mpg123_delete(mh_);
            mh_ = nullptr;
        }
    }

private:
    void ReclaimBuffers() {
        ALint processed = 0;
        alGetSourcei(source_, AL_BUFFERS_PROCESSED, &processed);
        while (processed > 0) {
            ALuint buf = 0;
            alSourceUnqueueBuffers(source_, 1, &buf);
            if (buf) freeBuffers_.push_back(buf);
            --processed;
        }
    }

    void QueuePcm(const uint8_t *pcm, size_t bytes, uint32_t gen) {
        while (freeBuffers_.empty()) {
            if (g_stopRequested.load() || g_streamGen.load() != gen) return;
            UpdateGain();
            ReclaimBuffers();
            if (freeBuffers_.empty()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }

        ALuint buf = freeBuffers_.back();
        freeBuffers_.pop_back();
        alBufferData(buf, alFormat_, pcm, (ALsizei)bytes, sampleRate_);
        alSourceQueueBuffers(source_, 1, &buf);
        UpdateGain();

        ALint state = 0;
        alGetSourcei(source_, AL_SOURCE_STATE, &state);
        if (state != AL_PLAYING) {
            alSourcePlay(source_);
        }
    }

    mpg123_handle *mh_ = nullptr;
    ALuint source_ = 0;
    ALuint buffers_[kNumStreamBuffers] = {};
    std::vector<ALuint> freeBuffers_;
    ALsizei sampleRate_ = 0;
    ALenum alFormat_ = 0;
};

void StreamWorker(std::string initialUrl, uint32_t gen) {
    std::string currentUrl = initialUrl;
    SocketHandle sock = kInvalidSocket;
    int icyMetaInt = 0;
    bool isChunked = false;
    std::vector<uint8_t> initialBody;

    for (int hop = 0; hop <= kMaxRedirects; ++hop) {
        if (g_stopRequested.load() || g_streamGen.load() != gen) return;

        std::string host, port, path;
        if (!ParseHttpUrl(currentUrl, host, port, path)) return;

        sock = ConnectTcp(host, port);
        if (sock == kInvalidSocket) {
            AS_LOGW("Failed to connect to %s:%s", host.c_str(), port.c_str());
            return;
        }

        std::string req = "GET " + path + " HTTP/1.1\r\n"
                          "Host: " + host + "\r\n"
                          "User-Agent: SA-MP/0.3.7\r\n"
                          "Icy-MetaData: 1\r\n"
                          "Connection: close\r\n\r\n";

        size_t sent = 0;
        while (sent < req.size()) {
            int n = send(sock, req.data() + sent, static_cast<int>(req.size() - sent), 0);
            if (n <= 0) {
                CloseSocket(sock);
                return;
            }
            sent += static_cast<size_t>(n);
        }

        std::string headerBuf;
        headerBuf.reserve(2048);
        char tmp[1024];
        size_t headerEnd = std::string::npos;
        while (headerEnd == std::string::npos && headerBuf.size() < 16384) {
            if (g_stopRequested.load() || g_streamGen.load() != gen) {
                CloseSocket(sock);
                return;
            }
            int n = recv(sock, tmp, sizeof(tmp), 0);
            if (n <= 0) break;
            headerBuf.append(tmp, static_cast<size_t>(n));
            headerEnd = headerBuf.find("\r\n\r\n");
        }

        if (headerEnd == std::string::npos) {
            CloseSocket(sock);
            return;
        }

        std::string headersStr = headerBuf.substr(0, headerEnd);
        if (headerEnd + 4 < headerBuf.size()) {
            initialBody.assign(headerBuf.begin() + headerEnd + 4, headerBuf.end());
        } else {
            initialBody.clear();
        }

        int statusCode = 0;
        size_t firstLineEnd = headersStr.find("\r\n");
        std::string statusLine = (firstLineEnd == std::string::npos) ? headersStr : headersStr.substr(0, firstLineEnd);
        size_t sp = statusLine.find(' ');
        if (sp != std::string::npos) {
            statusCode = std::atoi(statusLine.c_str() + sp + 1);
        }

        std::string location;
        icyMetaInt = 0;
        isChunked = false;

        size_t pos = (firstLineEnd == std::string::npos) ? headersStr.size() : firstLineEnd + 2;
        while (pos < headersStr.size()) {
            size_t next = headersStr.find("\r\n", pos);
            std::string line = (next == std::string::npos) ? headersStr.substr(pos) : headersStr.substr(pos, next - pos);
            pos = (next == std::string::npos) ? headersStr.size() : next + 2;

            size_t colon = line.find(':');
            if (colon == std::string::npos) continue;
            std::string key = TrimWhitespace(line.substr(0, colon));
            std::string val = TrimWhitespace(line.substr(colon + 1));
            if (StartsWithCaseInsensitive(key.c_str(), "location") && key.size() == 8) {
                location = val;
            } else if (StartsWithCaseInsensitive(key.c_str(), "icy-metaint") && key.size() == 11) {
                icyMetaInt = std::atoi(val.c_str());
            } else if (StartsWithCaseInsensitive(key.c_str(), "transfer-encoding") &&
                       StartsWithCaseInsensitive(val.c_str(), "chunked")) {
                isChunked = true;
            }
        }

        if ((statusCode == 301 || statusCode == 302 || statusCode == 303 || statusCode == 307 || statusCode == 308) &&
            !location.empty()) {
            CloseSocket(sock);
            sock = kInvalidSocket;
            if (StartsWithCaseInsensitive(location.c_str(), "http://") ||
                StartsWithCaseInsensitive(location.c_str(), "https://")) {
                currentUrl = location;
            } else if (location[0] == '/') {
                currentUrl = "http://" + host + ":" + port + location;
            } else {
                currentUrl = "http://" + host + ":" + port + "/" + location;
            }
            continue;
        }

        if (statusCode < 200 || statusCode >= 300) {
            AS_LOGW("Audio stream HTTP status %d for %s", statusCode, currentUrl.c_str());
            CloseSocket(sock);
            return;
        }
        break;
    }

    if (sock == kInvalidSocket) return;

    StreamDecoder decoder;
    if (!decoder.Init()) {
        CloseSocket(sock);
        return;
    }

    // ICY metadata state
    int icyAudioRem = icyMetaInt;
    int icySkipMeta = -1;

    // Chunked transfer state
    enum ChunkState { CHUNK_SIZE_LINE, CHUNK_DATA, CHUNK_CRLF, CHUNK_DONE };
    ChunkState chunkState = CHUNK_SIZE_LINE;
    std::string chunkLine;
    size_t chunkRem = 0;

    std::vector<uint8_t> audioOut;
    audioOut.reserve(8192);

    auto emitAudioByte = [&](uint8_t b) {
        if (icyMetaInt > 0) {
            if (icySkipMeta > 0) {
                --icySkipMeta;
                return;
            }
            if (icyAudioRem == 0) {
                icySkipMeta = static_cast<int>(b) * 16;
                icyAudioRem = icyMetaInt;
                return;
            }
            --icyAudioRem;
        }
        audioOut.push_back(b);
    };

    auto processRawBytes = [&](const uint8_t *buf, size_t len) {
        audioOut.clear();
        if (!isChunked) {
            for (size_t i = 0; i < len; ++i) {
                emitAudioByte(buf[i]);
            }
        } else {
            for (size_t i = 0; i < len; ++i) {
                uint8_t b = buf[i];
                if (chunkState == CHUNK_SIZE_LINE) {
                    if (b == '\n') {
                        chunkRem = static_cast<size_t>(std::strtoul(chunkLine.c_str(), nullptr, 16));
                        chunkLine.clear();
                        chunkState = (chunkRem == 0) ? CHUNK_DONE : CHUNK_DATA;
                    } else if (b != '\r') {
                        chunkLine.push_back(static_cast<char>(b));
                    }
                } else if (chunkState == CHUNK_DATA) {
                    emitAudioByte(b);
                    if (--chunkRem == 0) chunkState = CHUNK_CRLF;
                } else if (chunkState == CHUNK_CRLF) {
                    if (b == '\n') chunkState = CHUNK_SIZE_LINE;
                }
            }
        }
        if (!audioOut.empty()) {
            decoder.Feed(audioOut.data(), audioOut.size(), gen);
        }
    };

    if (!initialBody.empty()) {
        processRawBytes(initialBody.data(), initialBody.size());
    }

    uint8_t netBuf[4096];
    while (!g_stopRequested.load() && g_streamGen.load() == gen && chunkState != CHUNK_DONE) {
        decoder.UpdateGain();
        int n = recv(sock, reinterpret_cast<char *>(netBuf), sizeof(netBuf), 0);
        if (n > 0) {
            processRawBytes(netBuf, static_cast<size_t>(n));
        } else if (n == 0) {
            break;
        } else {
            // Timeout or error: if stop wasn't requested, check if it's just a recv timeout
#if defined(_WIN32)
            int werr = WSAGetLastError();
            if (werr == WSAETIMEDOUT) continue;
#else
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
#endif
            break;
        }
    }

    CloseSocket(sock);
    decoder.DrainAndCleanup(gen);
}

}  // namespace

void PlayAudioStream(const char *url, float x, float y, float z, float radius, bool usePos) {
    StopAudioStream();
    if (!url || !url[0]) return;

    g_usePos.store(usePos);
    g_posX.store(x);
    g_posY.store(y);
    g_posZ.store(z);
    g_radius.store(radius);
    TickAudioStream();

    std::lock_guard<std::mutex> lk(g_streamCtrlMutex);
    g_stopRequested.store(false);
    uint32_t gen = g_streamGen.fetch_add(1) + 1;
    AS_LOGI("Starting audio stream (gen=%u, usePos=%d, r=%.1f): %s", gen, usePos ? 1 : 0, radius, url);
    g_streamThread = std::thread(StreamWorker, std::string(url), gen);
}

void StopAudioStream() {
    std::lock_guard<std::mutex> lk(g_streamCtrlMutex);
    g_stopRequested.store(true);
    g_streamGen.fetch_add(1);
    if (g_streamThread.joinable()) {
        g_streamThread.join();
    }
}

void TickAudioStream() {
    const float duck = SampVoice_GetGameAudioDuckFactor();
    if (!g_usePos.load()) {
        g_targetGain.store(duck);
        return;
    }
    float radius = g_radius.load();
    if (radius <= 0.0f) {
        g_targetGain.store(0.0f);
        return;
    }
    CVector pos = FindPlayerCoors(-1);
    float dx = pos.x - g_posX.load();
    float dy = pos.y - g_posY.load();
    float dz = pos.z - g_posZ.load();
    float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    float gain = (dist >= radius) ? 0.0f : (1.0f - (dist / radius));
    g_targetGain.store(std::max(0.0f, std::min(1.0f, gain * duck)));
}

}  // namespace samp
