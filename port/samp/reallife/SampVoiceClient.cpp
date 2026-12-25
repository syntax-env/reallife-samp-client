#include "SampVoiceClient.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "AL/al.h"
#include "AL/alc.h"
#include "opus.h"

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
using SvSocket = SOCKET;
static constexpr SvSocket kInvalidSvSock = INVALID_SOCKET;
static void CloseSvSock(SvSocket s) { if (s != INVALID_SOCKET) closesocket(s); }
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SvSocket = int;
static constexpr SvSocket kInvalidSvSock = -1;
static void CloseSvSock(SvSocket s) { if (s >= 0) close(s); }
#endif

#if defined(__ANDROID__)
#include <android/log.h>
#define SV_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASASampVoice", __VA_ARGS__)
#define SV_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "GTASASampVoice", __VA_ARGS__)
#else
#define SV_LOGI(...) do { printf("[GTASASampVoice] " __VA_ARGS__); printf("\n"); } while (0)
#define SV_LOGW(...) do { printf("[GTASASampVoice][W] " __VA_ARGS__); printf("\n"); } while (0)
#endif

namespace SampVoiceClient {
namespace {

constexpr uint32_t kFrequency = 48000;
constexpr uint32_t kVoiceRateMs = 100;
constexpr int kFrameSamples = (kFrequency / 1000) * kVoiceRateMs; // 4800 samples (100 ms)
constexpr int kMaxVoicePacketSize = 1400;
constexpr int64_t kKeepAliveIntervalMs = 2000;
constexpr int kAlNumBuffers = 24;

enum SVControlType : uint16_t {
    kCtrlServerInfo = 0,
    kCtrlPluginInit = 1,
    kCtrlMuteEnable = 2,
    kCtrlMuteDisable = 3,
    kCtrlStartRecord = 4,
    kCtrlStopRecord = 5,
    kCtrlAddKey = 6,
    kCtrlRemoveKey = 7,
    kCtrlRemoveAllKeys = 8,
    kCtrlCreateGStream = 9,
    kCtrlCreateLPStream = 10,
    kCtrlCreateLStreamAtVehicle = 11,
    kCtrlCreateLStreamAtPlayer = 12,
    kCtrlCreateLStreamAtObject = 13,
    kCtrlUpdateLStreamDistance = 14,
    kCtrlUpdateLPStreamPosition = 15,
    kCtrlDeleteStream = 16,
    kCtrlPressKey = 17,
    kCtrlReleaseKey = 18,
};

enum SVVoiceType : uint32_t {
    kVoiceKeepAlive = 0,
    kVoiceAudioPacket = 1,
};

#pragma pack(push, 1)
struct SVControlHeader {
    uint16_t packet;
    uint16_t length;
};

struct SVServerInfo {
    uint32_t serverKey;
    uint16_t serverPort;
};

struct SVPluginInit {
    uint32_t bitrate;
    uint8_t mute;
};

struct SVVoiceHeader {
    uint32_t hash;
    uint32_t svrkey;
    uint32_t packet;
    uint32_t stream;
    uint16_t sender;
    uint16_t length;
    uint32_t packid;
};
#pragma pack(pop)
static_assert(sizeof(SVVoiceHeader) == 24, "SVVoiceHeader must be 24 bytes");

static uint32_t CalcCrc32c(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    while (len--) {
        crc ^= *data++;
        for (int k = 0; k < 8; ++k) {
            crc = (crc & 1u) ? ((crc >> 1) ^ 0x82f63b78u) : (crc >> 1);
        }
    }
    return ~crc;
}

static uint32_t ComputeVoiceHash(const SVVoiceHeader &hdr) {
    const uint8_t *body = reinterpret_cast<const uint8_t *>(&hdr) + sizeof(hdr.hash);
    return CalcCrc32c(body, sizeof(hdr) - sizeof(hdr.hash));
}

static int64_t NowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

struct SpeakerDecoder {
    OpusDecoder *decoder = nullptr;
    uint32_t expectedPackId = 0;
    int64_t lastUsedMs = 0;
    bool initialized = false;
};

struct VoiceStreamInfo {
    bool isLocal = false;
    float distance = 30.0f;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool hasPosition = false;
};

struct State {
    std::mutex mutex;
    SendControlFn sendControl = nullptr;
    std::string serverHost;
    uint32_t serverKey = 0;
    uint16_t voicePort = 0;
    uint32_t bitrate = 24000;

    std::atomic<bool> running{false};
    std::atomic<bool> connected{false};
    std::atomic<bool> serverMuted{false};
    std::atomic<bool> talking{false};
    std::atomic<bool> serverRecording{false};

    SvSocket udpSock = kInvalidSvSock;
    std::thread voiceThread;
    std::atomic<uint32_t> outPackId{0};
    std::vector<uint8_t> activeKeys;
    uint8_t pressedKey = 0x42; // 'B'

    OpusEncoder *encoder = nullptr;
    std::unordered_map<uint64_t, SpeakerDecoder> decoders;
    std::unordered_map<uint32_t, VoiceStreamInfo> streams;
    float listenerX = 0.0f, listenerY = 0.0f, listenerZ = 0.0f;

    // Multi-speaker OpenAL playback pool (up to 8 simultaneous speakers mixed natively by OpenAL)
    static constexpr int kMaxVoiceSources = 8;
    static constexpr int kBuffersPerSource = 8;
    struct VoiceChannel {
        ALuint source = 0;
        ALuint buffers[kBuffersPerSource] = {};
        std::vector<ALuint> freeBuffers;
        uint64_t ownerKey = 0;
        int64_t lastUsedMs = 0;
        bool valid = false;
    };

    std::mutex alMutex;
    bool alPlayInit = false;
    VoiceChannel alChannels[kMaxVoiceSources];
    int alChannelCount = 0;
    ALCdevice *alCaptureDev = nullptr;
};

State g_sv;

static void EnsureAlPlaybackLocked() {
    if (g_sv.alPlayInit) return;
#if !defined(__ANDROID__)
    if (!alcGetCurrentContext()) return; // GTA:SA OpenAL context not ready yet
    alGetError();
#endif
    int created = 0;
    for (int i = 0; i < State::kMaxVoiceSources; ++i) {
        auto &ch = g_sv.alChannels[i];
        ch.valid = false;
        ch.ownerKey = 0;
        ch.lastUsedMs = 0;
        ch.source = 0;
        alGenSources(1, &ch.source);
#if !defined(__ANDROID__)
        if (alGetError() != AL_NO_ERROR || ch.source == 0) {
#else
        if (ch.source == 0) {
#endif
            ch.source = 0;
            break;
        }
        alSourcef(ch.source, AL_GAIN, 1.0f);
#if !defined(__ANDROID__)
        alSourcei(ch.source, AL_SOURCE_RELATIVE, AL_TRUE);
#endif
        alSource3f(ch.source, AL_POSITION, 0.0f, 0.0f, 0.0f);

        alGenBuffers(State::kBuffersPerSource, ch.buffers);
#if !defined(__ANDROID__)
        if (alGetError() != AL_NO_ERROR) {
            alDeleteSources(1, &ch.source);
            ch.source = 0;
            break;
        }
#endif
        ch.freeBuffers.assign(ch.buffers, ch.buffers + State::kBuffersPerSource);
        ch.valid = true;
        created++;
    }
    if (created == 0) return;
    g_sv.alChannelCount = created;
    g_sv.alPlayInit = true;
    SV_LOGI("OpenAL 48 kHz multi-speaker voice pool initialized (%d simultaneous channels x %d buffers)",
            created, State::kBuffersPerSource);
}

static void TeardownAlPlaybackLocked() {
    if (!g_sv.alPlayInit) return;
    for (int i = 0; i < g_sv.alChannelCount; ++i) {
        auto &ch = g_sv.alChannels[i];
        if (!ch.valid) continue;
        if (ch.source) {
            alSourceStop(ch.source);
            alSourcei(ch.source, AL_BUFFER, 0);
            alDeleteSources(1, &ch.source);
            ch.source = 0;
        }
        alDeleteBuffers(State::kBuffersPerSource, ch.buffers);
        std::memset(ch.buffers, 0, sizeof(ch.buffers));
        ch.freeBuffers.clear();
        ch.ownerKey = 0;
        ch.lastUsedMs = 0;
        ch.valid = false;
    }
    g_sv.alChannelCount = 0;
    g_sv.alPlayInit = false;
}

static void QueuePcmToOpenAL(uint64_t channelKey, const int16_t *samples, int count, float gain) {
    if (!samples || count <= 0 || gain <= 0.01f) return;
    std::lock_guard<std::mutex> alLock(g_sv.alMutex);
    EnsureAlPlaybackLocked();
    if (!g_sv.alPlayInit || g_sv.alChannelCount <= 0) return;

    int64_t nowMs = NowMs();

    // First reclaim processed buffers across all channels and find matching/free/LRU channel
    int matchIdx = -1;
    int freeIdx = -1;
    int lruIdx = 0;
    int64_t lruTime = g_sv.alChannels[0].lastUsedMs;

    for (int i = 0; i < g_sv.alChannelCount; ++i) {
        auto &ch = g_sv.alChannels[i];
        if (!ch.valid) continue;
        ALint processed = 0;
        alGetSourcei(ch.source, AL_BUFFERS_PROCESSED, &processed);
        while (processed-- > 0) {
            ALuint b = 0;
            alSourceUnqueueBuffers(ch.source, 1, &b);
            if (b) ch.freeBuffers.push_back(b);
        }
        ALint st = 0;
        alGetSourcei(ch.source, AL_SOURCE_STATE, &st);
        if (st != AL_PLAYING && ch.freeBuffers.size() == (size_t)State::kBuffersPerSource) {
            ch.ownerKey = 0;
        }
        if (ch.ownerKey == channelKey && channelKey != 0) {
            matchIdx = i;
        } else if (ch.ownerKey == 0 && freeIdx < 0) {
            freeIdx = i;
        }
        if (ch.lastUsedMs < lruTime) {
            lruTime = ch.lastUsedMs;
            lruIdx = i;
        }
    }

    int targetIdx = (matchIdx >= 0) ? matchIdx : ((freeIdx >= 0) ? freeIdx : lruIdx);
    auto &ch = g_sv.alChannels[targetIdx];
    if (ch.ownerKey != channelKey) {
        // Evicting an LRU channel for a new speaker: stop and detach all queued buffers cleanly
        if (ch.ownerKey != 0) {
            alSourceStop(ch.source);
            alSourcei(ch.source, AL_BUFFER, 0);
            ch.freeBuffers.assign(ch.buffers, ch.buffers + State::kBuffersPerSource);
        }
        ch.ownerKey = channelKey;
    }
    ch.lastUsedMs = nowMs;

    if (ch.freeBuffers.empty()) return;
    ALuint buf = ch.freeBuffers.back();
    ch.freeBuffers.pop_back();

    float g = std::max(0.0f, std::min(1.0f, gain));
    alSourcef(ch.source, AL_GAIN, g);
    alBufferData(buf, AL_FORMAT_MONO16, samples, count * (int)sizeof(int16_t), kFrequency);
    alSourceQueueBuffers(ch.source, 1, &buf);

    ALint state = 0;
    alGetSourcei(ch.source, AL_SOURCE_STATE, &state);
    if (state != AL_PLAYING) {
        alSourcePlay(ch.source);
    }
}

static void StopMicCaptureLocked() {
#if !defined(__ANDROID__)
    if (g_sv.alCaptureDev) {
        alcCaptureStop(g_sv.alCaptureDev);
        alcCaptureCloseDevice(g_sv.alCaptureDev);
        g_sv.alCaptureDev = nullptr;
    }
#endif
    g_sv.outPackId = 0;
}

static void PumpMicCapture() {
#if defined(__ANDROID__)
    // GTA:SA Android uses a minimal OpenAL Soft playback wrapper without alcCapture*.
    return;
#else
    bool wantCap = g_sv.running && g_sv.connected && !g_sv.serverMuted &&
                   (g_sv.talking || g_sv.serverRecording);
    if (!wantCap) {
        std::lock_guard<std::mutex> alLock(g_sv.alMutex);
        if (g_sv.alCaptureDev) StopMicCaptureLocked();
        return;
    }

    int16_t pcm[kFrameSamples];
    bool haveFrame = false;
    {
        std::lock_guard<std::mutex> alLock(g_sv.alMutex);
        if (!g_sv.alCaptureDev) {
            g_sv.alCaptureDev = alcCaptureOpenDevice(nullptr, kFrequency, AL_FORMAT_MONO16, kFrameSamples * 4);
            if (g_sv.alCaptureDev) {
                alcCaptureStart(g_sv.alCaptureDev);
                SV_LOGI("OpenAL 48 kHz mic capture started");
            }
        }
        if (g_sv.alCaptureDev) {
            ALCint avail = 0;
            alcGetIntegerv(g_sv.alCaptureDev, ALC_CAPTURE_SAMPLES, 1, &avail);
            if (avail >= kFrameSamples) {
                alcCaptureSamples(g_sv.alCaptureDev, pcm, kFrameSamples);
                haveFrame = true;
            }
        }
    }
    if (!haveFrame) return;

    uint8_t pktBuf[kMaxVoicePacketSize];
    int encodedLen = 0;
    SvSocket sock = kInvalidSvSock;
    uint32_t key = 0;
    uint32_t packId = 0;
    {
        std::lock_guard<std::mutex> lock(g_sv.mutex);
        if (!g_sv.running || !g_sv.connected || !g_sv.encoder || g_sv.udpSock == kInvalidSvSock) return;
        encodedLen = opus_encode(g_sv.encoder, pcm, kFrameSamples,
                                 pktBuf + sizeof(SVVoiceHeader),
                                 (opus_int32)(kMaxVoicePacketSize - sizeof(SVVoiceHeader)));
        if (encodedLen <= 0) return;
        sock = g_sv.udpSock;
        key = g_sv.serverKey;
        packId = g_sv.outPackId++;
    }

    SVVoiceHeader hdr{};
    hdr.svrkey = key;
    hdr.packet = kVoiceAudioPacket;
    hdr.stream = 0;
    hdr.sender = 0;
    hdr.length = (uint16_t)encodedLen;
    hdr.packid = packId;
    hdr.hash = ComputeVoiceHash(hdr);
    std::memcpy(pktBuf, &hdr, sizeof(hdr));
    send(sock, (const char *)pktBuf, (int)(sizeof(hdr) + encodedLen), 0);
#endif
}

static void HandleIncomingVoicePacket(const SVVoiceHeader &hdr, const uint8_t *opusData, uint16_t opusLen) {
    if (opusLen == 0) return;
    const uint64_t channelKey = ((uint64_t)hdr.sender << 32) | (uint64_t)hdr.stream;
    int16_t pcmOut[kFrameSamples];
    int decoded = 0;
    float gain = 1.0f;

    {
        std::lock_guard<std::mutex> lock(g_sv.mutex);
        auto sit = g_sv.streams.find(hdr.stream);
        if (sit != g_sv.streams.end() && sit->second.isLocal && sit->second.hasPosition) {
            float dx = sit->second.x - g_sv.listenerX;
            float dy = sit->second.y - g_sv.listenerY;
            float dz = sit->second.z - g_sv.listenerZ;
            float dist = sqrtf(dx * dx + dy * dy + dz * dz);
            float maxD = std::max(1.0f, sit->second.distance);
            gain = std::max(0.0f, std::min(1.0f, 1.0f - (dist / maxD)));
        }

        int64_t nowMs = NowMs();
        SpeakerDecoder &spk = g_sv.decoders[channelKey];
        if (!spk.decoder) {
            int err = 0;
            spk.decoder = opus_decoder_create(kFrequency, 1, &err);
            if (!spk.decoder || err != OPUS_OK) return;
        }
        spk.lastUsedMs = nowMs;
        if (!spk.initialized || hdr.packid == 0) {
            opus_decoder_ctl(spk.decoder, OPUS_RESET_STATE);
            spk.initialized = true;
            spk.expectedPackId = hdr.packid;
        } else if (hdr.packid < spk.expectedPackId) {
            return;
        }
        int fec = (hdr.packid > spk.expectedPackId) ? 1 : 0;
        decoded = opus_decode(spk.decoder, opusData, opusLen, pcmOut, kFrameSamples, fec);
        spk.expectedPackId = hdr.packid + 1;
    }

    if (decoded > 0) {
        QueuePcmToOpenAL(channelKey, pcmOut, decoded, gain);
    }
}

static void VoiceLoop() {
    SVVoiceHeader keepAlive{};
    {
        std::lock_guard<std::mutex> lock(g_sv.mutex);
        keepAlive.svrkey = g_sv.serverKey;
        keepAlive.packet = kVoiceKeepAlive;
        keepAlive.hash = ComputeVoiceHash(keepAlive);
    }
    int64_t lastKeepAlive = 0;
    uint8_t recvBuf[2048];

    while (g_sv.running) {
        SvSocket sock = kInvalidSvSock;
        {
            std::lock_guard<std::mutex> lock(g_sv.mutex);
            sock = g_sv.udpSock;
        }
        if (sock == kInvalidSvSock) break;

        int64_t now = NowMs();
        if (now - lastKeepAlive >= kKeepAliveIntervalMs) {
            send(sock, (const char *)&keepAlive, sizeof(keepAlive), 0);
            lastKeepAlive = now;
            // Prune OpusDecoders idle > 60s so multi-hour sessions never leak heap
            std::lock_guard<std::mutex> lock(g_sv.mutex);
            for (auto it = g_sv.decoders.begin(); it != g_sv.decoders.end(); ) {
                if (it->second.lastUsedMs > 0 && (now - it->second.lastUsedMs) > 60000) {
                    if (it->second.decoder) opus_decoder_destroy(it->second.decoder);
                    it = g_sv.decoders.erase(it);
                } else {
                    ++it;
                }
            }
        }

        PumpMicCapture();

        // Drain incoming UDP voice packets (non-blocking)
        for (;;) {
            int n = (int)recv(sock, (char *)recvBuf, sizeof(recvBuf), 0);
            if (n < (int)sizeof(SVVoiceHeader)) break;
            SVVoiceHeader hdr{};
            std::memcpy(&hdr, recvBuf, sizeof(hdr));
            if (hdr.hash != ComputeVoiceHash(hdr)) continue;
            if ((size_t)n != sizeof(SVVoiceHeader) + hdr.length) continue;
            if (hdr.packet == kVoiceKeepAlive || !g_sv.connected) continue;
            HandleIncomingVoicePacket(hdr, recvBuf + sizeof(SVVoiceHeader), hdr.length);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
}

static void DestroyCodecsLocked() {
    if (g_sv.encoder) {
        opus_encoder_destroy(g_sv.encoder);
        g_sv.encoder = nullptr;
    }
    for (auto &kv : g_sv.decoders) {
        if (kv.second.decoder) opus_decoder_destroy(kv.second.decoder);
    }
    g_sv.decoders.clear();
    g_sv.streams.clear();
}

static void StopAll() {
    g_sv.running = false;
    g_sv.connected = false;
    g_sv.talking = false;
    g_sv.serverRecording = false;
    g_sv.serverMuted = false;

    // Join non-blocking voiceThread BEFORE closing udpSock to avoid FD-reuse race
    if (g_sv.voiceThread.joinable()) g_sv.voiceThread.join();

    SvSocket toClose = kInvalidSvSock;
    {
        std::lock_guard<std::mutex> lock(g_sv.mutex);
        toClose = g_sv.udpSock;
        g_sv.udpSock = kInvalidSvSock;
        g_sv.activeKeys.clear();
        g_sv.outPackId = 0;
    }
    if (toClose != kInvalidSvSock) CloseSvSock(toClose);

    {
        std::lock_guard<std::mutex> alLock(g_sv.alMutex);
        StopMicCaptureLocked();
        TeardownAlPlaybackLocked();
    }

    std::lock_guard<std::mutex> lock(g_sv.mutex);
    DestroyCodecsLocked();
}

} // namespace

void SetSendControlCallback(SendControlFn fn) {
    std::lock_guard<std::mutex> lock(g_sv.mutex);
    g_sv.sendControl = fn;
}

void OnConnect(const char *host, uint16_t /*gamePort*/) {
    StopAll();
    std::lock_guard<std::mutex> lock(g_sv.mutex);
    g_sv.serverHost = host ? host : "";
    g_sv.pressedKey = 0x42;
}

void OnDisconnect() {
    StopAll();
}

void OnControlPacket(const uint8_t *payload, uint32_t length) {
    if (!payload || length < sizeof(SVControlHeader)) return;
    SVControlHeader ch{};
    std::memcpy(&ch, payload, sizeof(ch));
    if (sizeof(ch) + ch.length > length) return;
    const uint8_t *data = payload + sizeof(ch);

    switch (ch.packet) {
        case kCtrlServerInfo: {
            if (ch.length < sizeof(SVServerInfo)) return;
            SVServerInfo info{};
            std::memcpy(&info, data, sizeof(info));

            StopAll();
            std::string host;
            {
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                host = g_sv.serverHost;
            }
            if (host.empty() || info.serverPort == 0) return;

            struct addrinfo hints{}, *res = nullptr;
            hints.ai_family = AF_INET;
            hints.ai_socktype = SOCK_DGRAM;
            char portStr[16];
            snprintf(portStr, sizeof(portStr), "%u", info.serverPort);
            if (getaddrinfo(host.c_str(), portStr, &hints, &res) != 0 || !res) return;

            SvSocket sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (sock == kInvalidSvSock) { freeaddrinfo(res); return; }
            int rcvBuf = 512 * 1024;
            setsockopt(sock, SOL_SOCKET, SO_RCVBUF, (const char *)&rcvBuf, sizeof(rcvBuf));
            if (connect(sock, res->ai_addr, (int)res->ai_addrlen) != 0) {
                CloseSvSock(sock);
                freeaddrinfo(res);
                return;
            }
            freeaddrinfo(res);

#if defined(_WIN32)
            u_long nb = 1;
            ioctlsocket(sock, FIONBIO, &nb);
#else
            int fl = fcntl(sock, F_GETFL, 0);
            if (fl >= 0) fcntl(sock, F_SETFL, fl | O_NONBLOCK);
#endif

            {
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                g_sv.udpSock = sock;
                g_sv.serverKey = info.serverKey;
                g_sv.voicePort = info.serverPort;
                g_sv.outPackId = 0;
                g_sv.running = true;
            }
            SV_LOGI("Connecting SampVoice UDP to %s:%u (key=0x%08X)", host.c_str(), info.serverPort, info.serverKey);
            g_sv.voiceThread = std::thread(VoiceLoop);
            break;
        }
        case kCtrlPluginInit: {
            if (ch.length < sizeof(SVPluginInit)) return;
            SVPluginInit init{};
            std::memcpy(&init, data, sizeof(init));
            {
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                g_sv.bitrate = init.bitrate > 0 ? init.bitrate : 24000;
                g_sv.serverMuted = (init.mute != 0);
                if (g_sv.encoder) { opus_encoder_destroy(g_sv.encoder); g_sv.encoder = nullptr; }
                int err = 0;
                g_sv.encoder = opus_encoder_create(kFrequency, 1, OPUS_APPLICATION_VOIP, &err);
                if (g_sv.encoder && err == OPUS_OK) {
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_BITRATE(g_sv.bitrate));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_COMPLEXITY(6));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_FORCE_CHANNELS(1));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_INBAND_FEC(1));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_PACKET_LOSS_PERC(10));
                }
                g_sv.connected = true;
            }
            SV_LOGI("SampVoice CONNECTED! (Opus 48 kHz active, bitrate=%u, mute=%u)",
                    init.bitrate, init.mute);
            break;
        }
        case kCtrlMuteEnable:
            g_sv.serverMuted = true;
            break;
        case kCtrlMuteDisable:
            g_sv.serverMuted = false;
            break;
        case kCtrlStartRecord:
            g_sv.serverRecording = true;
            break;
        case kCtrlStopRecord:
            g_sv.serverRecording = false;
            break;
        case kCtrlAddKey:
            if (ch.length >= 1) {
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                uint8_t key = data[0];
                if (std::find(g_sv.activeKeys.begin(), g_sv.activeKeys.end(), key) == g_sv.activeKeys.end()) {
                    g_sv.activeKeys.push_back(key);
                }
                g_sv.pressedKey = g_sv.activeKeys.front();
            }
            break;
        case kCtrlRemoveKey:
            if (ch.length >= 1) {
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                uint8_t key = data[0];
                g_sv.activeKeys.erase(std::remove(g_sv.activeKeys.begin(), g_sv.activeKeys.end(), key),
                                      g_sv.activeKeys.end());
                if (!g_sv.activeKeys.empty()) g_sv.pressedKey = g_sv.activeKeys.front();
            }
            break;
        case kCtrlRemoveAllKeys: {
            std::lock_guard<std::mutex> lock(g_sv.mutex);
            g_sv.activeKeys.clear();
            break;
        }
        case kCtrlCreateGStream:
            if (ch.length >= 4) {
                uint32_t sid = 0; std::memcpy(&sid, data, 4);
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                VoiceStreamInfo si{}; si.isLocal = false;
                g_sv.streams[sid] = si;
            }
            break;
        case kCtrlCreateLPStream:
            if (ch.length >= 20) {
                uint32_t sid = 0; float dist = 30.0f, px = 0, py = 0, pz = 0;
                std::memcpy(&sid, data, 4);
                std::memcpy(&dist, data + 4, 4);
                std::memcpy(&px, data + 8, 4);
                std::memcpy(&py, data + 12, 4);
                std::memcpy(&pz, data + 16, 4);
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                VoiceStreamInfo si{}; si.isLocal = true; si.distance = dist;
                si.x = px; si.y = py; si.z = pz; si.hasPosition = true;
                g_sv.streams[sid] = si;
            }
            break;
        case kCtrlCreateLStreamAtVehicle:
        case kCtrlCreateLStreamAtPlayer:
        case kCtrlCreateLStreamAtObject:
            if (ch.length >= 12) {
                uint32_t sid = 0; float dist = 30.0f;
                std::memcpy(&sid, data, 4);
                std::memcpy(&dist, data + 4, 4);
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                VoiceStreamInfo si{}; si.isLocal = true; si.distance = dist;
                g_sv.streams[sid] = si;
            }
            break;
        case kCtrlUpdateLStreamDistance:
            if (ch.length >= 8) {
                uint32_t sid = 0; float dist = 30.0f;
                std::memcpy(&sid, data, 4);
                std::memcpy(&dist, data + 4, 4);
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                auto it = g_sv.streams.find(sid);
                if (it != g_sv.streams.end()) it->second.distance = dist;
            }
            break;
        case kCtrlUpdateLPStreamPosition:
            if (ch.length >= 16) {
                uint32_t sid = 0; float px = 0, py = 0, pz = 0;
                std::memcpy(&sid, data, 4);
                std::memcpy(&px, data + 4, 4);
                std::memcpy(&py, data + 8, 4);
                std::memcpy(&pz, data + 12, 4);
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                auto it = g_sv.streams.find(sid);
                if (it != g_sv.streams.end()) {
                    it->second.x = px; it->second.y = py; it->second.z = pz;
                    it->second.hasPosition = true;
                }
            }
            break;
        case kCtrlDeleteStream:
            if (ch.length >= 4) {
                uint32_t sid = 0; std::memcpy(&sid, data, 4);
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                g_sv.streams.erase(sid);
                for (auto it = g_sv.decoders.begin(); it != g_sv.decoders.end(); ) {
                    if ((uint32_t)(it->first & 0xFFFFFFFFu) == sid) {
                        if (it->second.decoder) opus_decoder_destroy(it->second.decoder);
                        it = g_sv.decoders.erase(it);
                    } else {
                        ++it;
                    }
                }
            }
            break;
        default:
            break;
    }
}

void UpdateListener(float x, float y, float z) {
    std::lock_guard<std::mutex> lock(g_sv.mutex);
    g_sv.listenerX = x;
    g_sv.listenerY = y;
    g_sv.listenerZ = z;
}

void SetTalking(bool talking) {
    if (talking == g_sv.talking.load()) return;
    g_sv.talking = talking;
    SendControlFn cb = nullptr;
    uint8_t key = 0x42;
    {
        std::lock_guard<std::mutex> lock(g_sv.mutex);
        cb = g_sv.sendControl;
        key = g_sv.pressedKey;
    }
    if (cb && g_sv.connected) {
        cb(talking ? kCtrlPressKey : kCtrlReleaseKey, &key, 1);
    }
}

bool IsTalking() { return g_sv.talking.load(); }
bool IsConnected() { return g_sv.connected.load(); }
bool IsServerMuted() { return g_sv.serverMuted.load(); }

} // namespace SampVoiceClient
