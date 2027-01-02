#include "SampVoiceClient.h"
#include "VoiceAec.h"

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
#include "rnnoise.h"

#if defined(__ANDROID__)
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#endif

#if defined(__APPLE__)
extern "C" {
bool IosVoice_EnsureStarted();
void IosVoice_SetMicActive(bool active);
bool IosVoice_PopMicFrame(int16_t *out, int samples);
bool IosVoice_QueuePlayback(uint64_t channelKey, uint32_t streamId, const int16_t *samples, int count, float gain);
void IosVoice_UpdateStreamGain(uint32_t streamId, float gain);
bool IosVoice_IsActive();
void IosVoice_Shutdown();
}
#endif

#if defined(_WIN32)
extern "C" {
void WinVoice_StartLoopback();
void WinVoice_StopLoopback();
}
#endif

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

// Low-latency jitter pre-buffering: start on the first 100 ms frame so AEC delay stays
// tightly aligned and conversational latency is minimal.
constexpr int kPreBufferFrames = 1;
constexpr int64_t kPreBufferMaxWaitMs = 80;

// Clean conversational loudness (Discord / PUBG level) without clipping or TX*RX feedback loops.
constexpr float kRxDefaultGain = 1.20f;
constexpr float kRxMinGain = 0.75f;
constexpr float kRxMaxGain = 1.65f;
constexpr float kRxTargetRms = 4200.0f;
constexpr float kRxSpeechFloorRms = 500.0f;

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
    kCtrlSetStreamParameter = 19,
    kCtrlSlideStreamParameter = 20,
    kCtrlCreateEffect = 21,
    kCtrlDeleteEffect = 22,
};

enum SVStreamParameter : uint32_t {
    kParamFrequency = 0,
    kParamPanning = 1,
    kParamVolume = 2,
};

enum SVVoiceType : uint32_t {
    kVoiceKeepAlive = 0,
    kVoiceAudioPacket = 1,
};

enum class StreamAttach : uint8_t {
    None = 0,
    Point = 1,
    Player = 2,
    Vehicle = 3,
    Object = 4,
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

// Soft-knee limiter: linear up to 28000, smoothly compresses peaks into [28000, 32700)
// so boosted voice audio never harsh-clips.
static inline int16_t SoftClipSample(float v) {
    constexpr float kKnee = 28000.0f;
    constexpr float kHead = 4700.0f;
    float av = fabsf(v);
    if (av > kKnee) {
        float excess = av - kKnee;
        av = kKnee + (kHead * excess) / (kHead + excess);
        v = (v >= 0.0f) ? av : -av;
    }
    if (v > 32767.0f) v = 32767.0f;
    else if (v < -32768.0f) v = -32768.0f;
    return (int16_t)v;
}

static void ProcessRxVoicePcm(int16_t *pcm, int count, float &rxAgcGain, float &prevRxGain, float extraBoost) {
    if (!pcm || count <= 0) return;

    double sumSq = 0.0;
    for (int i = 0; i < count; ++i) {
        double s = (double)pcm[i];
        sumSq += s * s;
    }
    float rms = (float)sqrt(sumSq / (double)count);

    if (rms >= kRxSpeechFloorRms) {
        float desired = std::max(kRxMinGain, std::min(kRxMaxGain, kRxTargetRms / rms));
        float alpha = (desired < rxAgcGain) ? 0.45f : 0.30f;
        rxAgcGain += (desired - rxAgcGain) * alpha;
    } else {
        rxAgcGain += (kRxDefaultGain - rxAgcGain) * 0.08f;
    }

    float startGain = prevRxGain * extraBoost;
    float endGain = rxAgcGain * extraBoost;
    float step = (endGain - startGain) / (float)count;
    float cur = startGain;
    for (int i = 0; i < count; ++i) {
        pcm[i] = SoftClipSample((float)pcm[i] * cur);
        cur += step;
    }
    prevRxGain = rxAgcGain;
}

struct SpeakerDecoder {
    OpusDecoder *decoder = nullptr;
    uint32_t expectedPackId = 0;
    int64_t lastUsedMs = 0;
    float rxAgcGain = kRxDefaultGain;
    float prevRxGain = kRxDefaultGain;
    bool initialized = false;
};

struct VoiceStreamInfo {
    bool isLocal = false;
    StreamAttach attach = StreamAttach::None;
    uint32_t targetId = 0;
    float distance = 30.0f;
    float volume = 1.0f;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool hasPosition = false;
};

#if defined(__ANDROID__)
// Native Android OpenSL ES 48 kHz mono 16-bit PCM microphone capture
struct AndroidMicCapture {
    static constexpr int kBufSamples = 960; // 20 ms at 48 kHz
    static constexpr int kNumBufs = 4;
    static constexpr int kRingCap = kFrameSamples * 4; // 400 ms ring buffer

    SLObjectItf engineObj = nullptr;
    SLEngineItf engineItf = nullptr;
    SLObjectItf recorderObj = nullptr;
    SLRecordItf recordItf = nullptr;
    SLAndroidSimpleBufferQueueItf bqItf = nullptr;

    int16_t recBufs[kNumBufs][kBufSamples] = {};
    int nextBufIdx = 0;

    std::mutex ringMutex;
    int16_t ring[kRingCap] = {};
    int ringRead = 0;
    int ringWrite = 0;
    int ringAvail = 0;

    bool initialized = false;
    bool recording = false;
    int64_t retryAfterMs = 0;

    static void BufferQueueCallback(SLAndroidSimpleBufferQueueItf bq, void *ctx) {
        auto *self = static_cast<AndroidMicCapture *>(ctx);
        if (!self || !self->recording) return;

        int completedIdx = self->nextBufIdx;
        const int16_t *src = self->recBufs[completedIdx];
        {
            std::lock_guard<std::mutex> lk(self->ringMutex);
            for (int i = 0; i < kBufSamples; ++i) {
                if (self->ringAvail >= kRingCap) {
                    self->ringRead = (self->ringRead + 1) % kRingCap;
                    self->ringAvail--;
                }
                self->ring[self->ringWrite] = src[i];
                self->ringWrite = (self->ringWrite + 1) % kRingCap;
                self->ringAvail++;
            }
        }
        (*bq)->Enqueue(bq, self->recBufs[completedIdx], sizeof(self->recBufs[completedIdx]));
        self->nextBufIdx = (self->nextBufIdx + 1) % kNumBufs;
    }

    bool Init() {
        if (initialized) return true;
        int64_t now = NowMs();
        if (now < retryAfterMs) return false;

        SLresult res = slCreateEngine(&engineObj, 0, nullptr, 0, nullptr, nullptr);
        if (res != SL_RESULT_SUCCESS || !engineObj) {
            SV_LOGW("OpenSL ES slCreateEngine failed (%u)", (unsigned)res);
            retryAfterMs = now + 3000;
            return false;
        }
        res = (*engineObj)->Realize(engineObj, SL_BOOLEAN_FALSE);
        if (res != SL_RESULT_SUCCESS) {
            Destroy();
            retryAfterMs = now + 3000;
            return false;
        }
        res = (*engineObj)->GetInterface(engineObj, SL_IID_ENGINE, &engineItf);
        if (res != SL_RESULT_SUCCESS || !engineItf) {
            Destroy();
            retryAfterMs = now + 3000;
            return false;
        }

        SLDataLocator_IODevice locDev = {
            SL_DATALOCATOR_IODEVICE,
            SL_IODEVICE_AUDIOINPUT,
            SL_DEFAULTDEVICEID_AUDIOINPUT,
            nullptr
        };
        SLDataSource audioSrc = { &locDev, nullptr };

        SLDataLocator_AndroidSimpleBufferQueue locBq = {
            SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE,
            (SLuint32)kNumBufs
        };
        SLDataFormat_PCM fmtPcm = {
            SL_DATAFORMAT_PCM,
            1,
            SL_SAMPLINGRATE_48,
            SL_PCMSAMPLEFORMAT_FIXED_16,
            SL_PCMSAMPLEFORMAT_FIXED_16,
            SL_SPEAKER_FRONT_CENTER,
            SL_BYTEORDER_LITTLEENDIAN
        };
        SLDataSink audioSnk = { &locBq, &fmtPcm };

        const SLInterfaceID ids[2] = { SL_IID_ANDROIDSIMPLEBUFFERQUEUE, SL_IID_ANDROIDCONFIGURATION };
        const SLboolean req[2] = { SL_BOOLEAN_TRUE, SL_BOOLEAN_FALSE };
        res = (*engineItf)->CreateAudioRecorder(engineItf, &recorderObj, &audioSrc, &audioSnk, 2, ids, req);
        if (res != SL_RESULT_SUCCESS || !recorderObj) {
            SV_LOGW("OpenSL ES CreateAudioRecorder failed (%u) — check RECORD_AUDIO permission", (unsigned)res);
            Destroy();
            retryAfterMs = now + 3000;
            return false;
        }

        // Request VOICE_COMMUNICATION preset for Android hardware AEC/NS/AGC
        SLAndroidConfigurationItf cfgItf = nullptr;
        if ((*recorderObj)->GetInterface(recorderObj, SL_IID_ANDROIDCONFIGURATION, &cfgItf) == SL_RESULT_SUCCESS && cfgItf) {
            SLint32 preset = SL_ANDROID_RECORDING_PRESET_VOICE_COMMUNICATION;
            (*cfgItf)->SetConfiguration(cfgItf, SL_ANDROID_KEY_RECORDING_PRESET, &preset, sizeof(preset));
        }

        res = (*recorderObj)->Realize(recorderObj, SL_BOOLEAN_FALSE);
        if (res != SL_RESULT_SUCCESS) {
            SV_LOGW("OpenSL ES recorder Realize failed (%u)", (unsigned)res);
            Destroy();
            retryAfterMs = now + 3000;
            return false;
        }

        res = (*recorderObj)->GetInterface(recorderObj, SL_IID_RECORD, &recordItf);
        if (res != SL_RESULT_SUCCESS || !recordItf) {
            Destroy();
            retryAfterMs = now + 3000;
            return false;
        }

        res = (*recorderObj)->GetInterface(recorderObj, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &bqItf);
        if (res != SL_RESULT_SUCCESS || !bqItf) {
            Destroy();
            retryAfterMs = now + 3000;
            return false;
        }

        res = (*bqItf)->RegisterCallback(bqItf, BufferQueueCallback, this);
        if (res != SL_RESULT_SUCCESS) {
            Destroy();
            retryAfterMs = now + 3000;
            return false;
        }

        initialized = true;
        SV_LOGI("Android OpenSL ES 48 kHz mic capture initialized (VOICE_COMMUNICATION)");
        return true;
    }

    bool Start() {
        if (!initialized && !Init()) return false;
        if (recording) return true;

        (*recordItf)->SetRecordState(recordItf, SL_RECORDSTATE_STOPPED);
        (*bqItf)->Clear(bqItf);
        {
            std::lock_guard<std::mutex> lk(ringMutex);
            ringRead = ringWrite = ringAvail = 0;
        }
        nextBufIdx = 0;
        recording = true;
        for (int i = 0; i < kNumBufs; ++i) {
            std::memset(recBufs[i], 0, sizeof(recBufs[i]));
            (*bqItf)->Enqueue(bqItf, recBufs[i], sizeof(recBufs[i]));
        }
        SLresult res = (*recordItf)->SetRecordState(recordItf, SL_RECORDSTATE_RECORDING);
        if (res != SL_RESULT_SUCCESS) {
            SV_LOGW("OpenSL ES SetRecordState(RECORDING) failed (%u)", (unsigned)res);
            recording = false;
            return false;
        }
        SV_LOGI("Android OpenSL ES mic capture started");
        return true;
    }

    void Stop() {
        if (!initialized || !recording) return;
        recording = false;
        if (recordItf) (*recordItf)->SetRecordState(recordItf, SL_RECORDSTATE_STOPPED);
        if (bqItf) (*bqItf)->Clear(bqItf);
        std::lock_guard<std::mutex> lk(ringMutex);
        ringRead = ringWrite = ringAvail = 0;
    }

    bool PopFrame(int16_t *out, int samples) {
        std::lock_guard<std::mutex> lk(ringMutex);
        if (ringAvail < samples) return false;
        for (int i = 0; i < samples; ++i) {
            out[i] = ring[ringRead];
            ringRead = (ringRead + 1) % kRingCap;
        }
        ringAvail -= samples;
        return true;
    }

    void Destroy() {
        recording = false;
        if (recordItf) {
            (*recordItf)->SetRecordState(recordItf, SL_RECORDSTATE_STOPPED);
            recordItf = nullptr;
        }
        if (bqItf) {
            (*bqItf)->Clear(bqItf);
            bqItf = nullptr;
        }
        if (recorderObj) {
            (*recorderObj)->Destroy(recorderObj);
            recorderObj = nullptr;
        }
        if (engineObj) {
            (*engineObj)->Destroy(engineObj);
            engineObj = nullptr;
            engineItf = nullptr;
        }
        initialized = false;
        std::lock_guard<std::mutex> lk(ringMutex);
        ringRead = ringWrite = ringAvail = 0;
    }
};
#endif

struct State {
    std::mutex mutex;
    SendControlFn sendControl = nullptr;
    EntityPosFn entityPosFn = nullptr;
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
    DenoiseState *rnnoiseState = nullptr;

    // 20 ms sub-frame mic DSP state (HPF + adaptive noise floor + echo-aware VAD/gate + AGC)
    float hpfX1 = 0.0f, hpfX2 = 0.0f;
    float hpfY1 = 0.0f, hpfY2 = 0.0f;
    float noiseFloorRms = 200.0f;
    float farEndEnvRms = 0.0f;
    float gateGain = 0.0f;
    float prevOutGain = 1.0f;
    int gateHangoverFrames = 0;
    float micAgcGain = 1.8f;

    // Lock-free far-end speaker energy references (updated by audio threads, read by voice thread)
    std::atomic<float> farEndSpeakerRms{0.0f};
    std::atomic<int64_t> farEndSpeakerMs{0};
    std::atomic<float> farEndVoiceRms{0.0f};
    std::atomic<int64_t> farEndVoiceMs{0};

    // Smooth mobile game-audio ducking state (1.0 = full volume, 0.20 = ducked while talking)
    std::atomic<float> gameAudioDuck{1.0f};
    std::atomic<int64_t> lastDuckUpdateMs{0};

    // Lock-free 50 Hz (5 x 20 ms sub-frame) per-player live voice envelope for real syllable lip-sync
    static constexpr int kMaxVoicePlayers = 1004;
    static constexpr int kVoiceEnvSubFrames = 5;
    struct VoiceEnvelope {
        std::atomic<float> sub[kVoiceEnvSubFrames];
        std::atomic<int64_t> startMs{0};
    };
    VoiceEnvelope localVoiceEnv;
    VoiceEnvelope remoteVoiceEnv[kMaxVoicePlayers];

    // Local player voice range tracking for 3D ground ring & HUD badge
    std::atomic<uint16_t> localPlayerId{0xFFFF};
    uint32_t localStreamId = 0;
    std::atomic<float> localVoiceRange{15.0f};
    std::atomic<int64_t> voiceRangeChangedMs{0};

    std::unordered_map<uint64_t, SpeakerDecoder> decoders;
    std::unordered_map<uint32_t, VoiceStreamInfo> streams;
    float listenerX = 0.0f, listenerY = 0.0f, listenerZ = 0.0f;

    // Multi-speaker OpenAL playback pool (up to 8 simultaneous speakers mixed natively by OpenAL)
    static constexpr int kMaxVoiceSources = 8;
    static constexpr int kBuffersPerSource = 16;
    struct VoiceChannel {
        ALuint source = 0;
        ALuint buffers[kBuffersPerSource] = {};
        std::vector<ALuint> freeBuffers;
        uint64_t ownerKey = 0;
        uint32_t streamId = 0;
        int64_t lastUsedMs = 0;
        int64_t firstQueuedMs = 0;
        bool pendingStart = false;
        bool valid = false;
    };

    std::mutex alMutex;
    bool alPlayInit = false;
    VoiceChannel alChannels[kMaxVoiceSources];
    int alChannelCount = 0;
    int16_t stereoScratch[kFrameSamples * 2] = {};

#if !defined(__ANDROID__)
    ALCdevice *alCaptureDev = nullptr;
    bool alCapturing = false;
    int64_t alCaptureRetryAfterMs = 0;
#else
    AndroidMicCapture androidMic;
#endif
};

State g_sv;

// Compute proximity + server volume gain for a stream (caller holds g_sv.mutex).
// Returns [0.0 .. 2.0]; caller applies min(1.0, gain) to AL_GAIN and any excess (>1.0) to PCM.
static float ComputeStreamGainLocked(uint32_t streamId) {
    auto sit = g_sv.streams.find(streamId);
    if (sit == g_sv.streams.end()) return 1.0f;
    const VoiceStreamInfo &si = sit->second;
    float baseVol = std::max(0.0f, std::min(2.0f, si.volume));
    if (!si.isLocal) {
        return baseVol;
    }
    if (!si.hasPosition) {
        // Local stream attached to an entity that is not streamed in (out of range): mute it
        // instead of blasting at full volume.
        return (si.attach == StreamAttach::None) ? baseVol : 0.0f;
    }
    float dx = si.x - g_sv.listenerX;
    float dy = si.y - g_sv.listenerY;
    float dz = si.z - g_sv.listenerZ;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    float maxD = std::max(1.0f, si.distance);
    if (dist >= maxD) return 0.0f;

    // Generous conversational proximity curve: full volume within 25% of maxDist,
    // then smooth linear rolloff to 0 at maxDist so nearby speech stays loud and clear.
    float innerD = maxD * 0.25f;
    float atten = 1.0f;
    if (dist > innerD) {
        float t = (dist - innerD) / (maxD - innerD);
        atten = 1.0f - t;
    }
    return std::max(0.0f, std::min(2.0f, atten * baseVol));
}

static void ResetMicDspState(bool fullAecReset = false) {
    g_sv.hpfX1 = g_sv.hpfX2 = 0.0f;
    g_sv.hpfY1 = g_sv.hpfY2 = 0.0f;
#if defined(__ANDROID__) || defined(__APPLE__)
    g_sv.noiseFloorRms = 110.0f;
#else
    g_sv.noiseFloorRms = 80.0f;
#endif
    g_sv.farEndEnvRms = 0.0f;
    g_sv.gateGain = 0.05f;
    g_sv.prevOutGain = 1.5f;
    g_sv.gateHangoverFrames = 0;
    g_sv.micAgcGain = 1.8f;
    if (g_sv.rnnoiseState) {
        rnnoise_init(g_sv.rnnoiseState, nullptr);
    }
    if (fullAecReset) {
        VoiceAec::Reset();
    } else {
        // Keep learned room echo weights W converged across utterances
        VoiceAec::ResetTransient();
    }
}

static void FeedFarEndVoicePcm(const int16_t *pcm, int count, float gain) {
    if (!pcm || count <= 0 || gain <= 0.005f) return;
    VoiceAec::FeedFarEndMono48k(pcm, count, gain);
    double sumSq = 0.0;
    for (int i = 0; i < count; i += 2) {
        double s = (double)pcm[i] * (double)gain;
        sumSq += s * s;
    }
    int n = (count + 1) / 2;
    float rms = (n > 0) ? (float)sqrt(sumSq / (double)n) : 0.0f;
    // Account for GTA:SA's alListenerf(AL_GAIN, 0.5f) so scale matches speaker output
    rms *= 0.5f;
    int64_t now = NowMs();
    float cur = g_sv.farEndVoiceRms.load(std::memory_order_relaxed);
    int64_t prevMs = g_sv.farEndVoiceMs.load(std::memory_order_relaxed);
    if (now - prevMs > 120 || rms > cur) {
        g_sv.farEndVoiceRms.store(rms, std::memory_order_relaxed);
    } else {
        g_sv.farEndVoiceRms.store(cur * 0.7f + rms * 0.3f, std::memory_order_relaxed);
    }
    g_sv.farEndVoiceMs.store(now, std::memory_order_relaxed);
}

// 20 ms sub-frame voice DSP: 160 Hz Butterworth HPF + RNNoise AI Neural Noise Suppression (48 kHz)
// + neural-VAD echo-aware soft-knee expander + echo-safe AGC + soft-knee limiter.
static void ProcessMicPcm(int16_t *pcm, int count) {
    if (!pcm || count <= 0) return;

    if (!g_sv.rnnoiseState) {
        g_sv.rnnoiseState = rnnoise_create(nullptr);
    }

    // 2nd-order Butterworth high-pass filter @ fc = 160 Hz, fs = 48000 Hz, Q = 0.7071
    // Strips DC offset, wind/fan WHOOSH, breath pops, handling thumps, and bass rumble
    // while keeping 100% of human vocal clarity (telephony/Battle-Royale voice band).
    constexpr float kB0 =  0.9852968f;
    constexpr float kB1 = -1.9705936f;
    constexpr float kB2 =  0.9852968f;
    constexpr float kA1 = -1.9703771f;
    constexpr float kA2 =  0.9708101f;

#if defined(__APPLE__)
    constexpr bool kIsMobile = true;
    constexpr float kBaseNoiseFloor = 130.0f;
    // Apple hardware VPIO already cancels speaker echo before ProcessMicPcm runs
    constexpr float kAcousticCoupling = 0.06f;
    constexpr float kMaxAgcGain = 1.50f;
    constexpr float kDoubleTalkMaxAgc = 1.30f;
#elif defined(__ANDROID__)
    constexpr bool kIsMobile = true;
    constexpr float kBaseNoiseFloor = 150.0f;
    // PBFDAF VoiceAec + OpenSL speaker-mix reference already cancelled linear/residual echo
    constexpr float kAcousticCoupling = 0.14f;
    constexpr float kMaxAgcGain = 1.60f;
    constexpr float kDoubleTalkMaxAgc = 1.25f;
#else
    constexpr bool kIsMobile = false;
    constexpr float kBaseNoiseFloor = 110.0f;
    // PBFDAF VoiceAec + WASAPI speaker loopback already cancelled speaker echo
    constexpr float kAcousticCoupling = 0.12f;
    constexpr float kMaxAgcGain = 1.60f;
    constexpr float kDoubleTalkMaxAgc = 1.25f;
#endif

    constexpr float kTargetRms = 4200.0f;
    constexpr float kMinAgcGain = 0.55f;
    constexpr float kClosedGateFloor = 0.005f; // -46 dB hard silence when not speaking (kills feedback loops)
    constexpr int kHangoverSubFrames = 10;     // 200 ms speech tail hangover (10 x 20 ms)
    constexpr int kSubFrameSamples = 960;      // 20 ms at 48 kHz (= 2 x 480 RNNoise frames)
    constexpr int kRnnoiseFrame = 480;         // 10 ms at 48 kHz

    int64_t nowMs = NowMs();
    float spkRms = (nowMs - g_sv.farEndSpeakerMs.load(std::memory_order_relaxed) <= 180)
                       ? g_sv.farEndSpeakerRms.load(std::memory_order_relaxed)
                       : 0.0f;
    float voxRms = (nowMs - g_sv.farEndVoiceMs.load(std::memory_order_relaxed) <= 180)
                       ? g_sv.farEndVoiceRms.load(std::memory_order_relaxed)
                       : 0.0f;
    float instantFarEnd = std::max(spkRms, voxRms);

    int subIdx = 0;
    for (int off = 0; off < count; off += kSubFrameSamples) {
        int n = std::min(kSubFrameSamples, count - off);

        // 1. Apply 160 Hz HPF in-place
        float x1 = g_sv.hpfX1, x2 = g_sv.hpfX2;
        float y1 = g_sv.hpfY1, y2 = g_sv.hpfY2;
        for (int i = 0; i < n; ++i) {
            float x0 = (float)pcm[off + i];
            float y0 = kB0 * x0 + kB1 * x1 + kB2 * x2 - kA1 * y1 - kA2 * y2;
            x2 = x1; x1 = x0;
            y2 = y1; y1 = y0;
            pcm[off + i] = SoftClipSample(y0);
        }
        g_sv.hpfX1 = x1; g_sv.hpfX2 = x2;
        g_sv.hpfY1 = y1; g_sv.hpfY2 = y2;

        // 1b. Run RNNoise 48 kHz AI Neural Noise Suppressor (2 x 480-sample / 10 ms frames)
        //     Erases fans, wind, rain, traffic, keyboard clicks, and room hiss while preserving speech.
        float maxVadProb = 1.0f;
        if (g_sv.rnnoiseState && n == kSubFrameSamples) {
            float rnnBuf[kRnnoiseFrame];
            maxVadProb = 0.0f;
            for (int r = 0; r < 2; ++r) {
                int rOff = off + r * kRnnoiseFrame;
                for (int i = 0; i < kRnnoiseFrame; ++i) {
                    rnnBuf[i] = (float)pcm[rOff + i];
                }
                float prob = rnnoise_process_frame(g_sv.rnnoiseState, rnnBuf, rnnBuf);
                if (prob > maxVadProb) maxVadProb = prob;
                for (int i = 0; i < kRnnoiseFrame; ++i) {
                    pcm[rOff + i] = SoftClipSample(rnnBuf[i]);
                }
            }
        }

        // Measure post-RNNoise RMS
        double sumSq = 0.0;
        for (int i = 0; i < n; ++i) {
            double s = (double)pcm[off + i];
            sumSq += s * s;
        }
        float rms = (float)sqrt(sumSq / (double)n);

        // 2. Update far-end echo envelope (instant peak attack, ~240 ms reverb/latency decay tail)
        if (instantFarEnd > g_sv.farEndEnvRms) {
            g_sv.farEndEnvRms = instantFarEnd;
        } else {
            g_sv.farEndEnvRms *= 0.91f;
            if (g_sv.farEndEnvRms < 1.0f) g_sv.farEndEnvRms = 0.0f;
        }

        // 3. Adaptive ambient noise floor (tracks quiet frames, ignores speech & loud echo bursts)
        if (g_sv.farEndEnvRms < 400.0f && maxVadProb < 0.45f) {
            if (rms < g_sv.noiseFloorRms) {
                g_sv.noiseFloorRms = g_sv.noiseFloorRms * 0.85f + rms * 0.15f;
            } else if (rms < g_sv.noiseFloorRms * 2.2f) {
                g_sv.noiseFloorRms = g_sv.noiseFloorRms * 0.992f + rms * 0.008f;
            }
        }
        g_sv.noiseFloorRms = std::max(kBaseNoiseFloor * 0.5f,
                                      std::min(kIsMobile ? 350.0f : 250.0f, g_sv.noiseFloorRms));

        // 4. Neural-VAD + Echo-aware hysteresis gate
        float expectedEchoRms = g_sv.farEndEnvRms * kAcousticCoupling;
        float openThresh = std::max(kBaseNoiseFloor,
                                    std::max(g_sv.noiseFloorRms * 1.75f, expectedEchoRms * 1.15f));
        float holdThresh = openThresh * 0.65f;

        // Require RNNoise neural VAD confirmation for non-loud signals so rain/wind/clicks never open the mic
        bool neuralVoiceOk = (maxVadProb >= 0.35f) || (rms >= openThresh * 2.5f);
        bool speechDetected = neuralVoiceOk &&
                              ((g_sv.gateHangoverFrames > 0) ? (rms >= holdThresh) : (rms >= openThresh));
        if (speechDetected) {
            g_sv.gateHangoverFrames = kHangoverSubFrames;
        } else if (g_sv.gateHangoverFrames > 0) {
            g_sv.gateHangoverFrames--;
        }

        bool gateOpen = (g_sv.gateHangoverFrames > 0);
        // Smooth soft-knee expander between holdThresh and openThresh so voice fades in/out
        // naturally like PUBG/Discord instead of abruptly chopping words or pumping background hiss.
        float targetGate = kClosedGateFloor;
        if (gateOpen) {
            targetGate = 1.0f;
        } else if (rms > holdThresh * 0.75f && openThresh > holdThresh * 0.75f) {
            float t = (rms - holdThresh * 0.75f) / (openThresh - holdThresh * 0.75f);
            t = std::max(0.0f, std::min(1.0f, t));
            targetGate = kClosedGateFloor + (0.35f - kClosedGateFloor) * (t * t);
        }
        float gateAlpha = (targetGate > g_sv.gateGain) ? 0.72f : 0.16f;
        g_sv.gateGain += (targetGate - g_sv.gateGain) * gateAlpha;

        // 5. Echo-safe AGC: only adapt when gate is open; cap gain during far-end double-talk
        bool farEndLoud = (expectedEchoRms > kBaseNoiseFloor * 1.2f);
        float maxAllowedAgc = farEndLoud ? kDoubleTalkMaxAgc : kMaxAgcGain;
        if (gateOpen && rms >= holdThresh) {
            float desiredGain = std::max(kMinAgcGain, std::min(maxAllowedAgc, kTargetRms / std::max(1.0f, rms)));
            float agcAlpha = (desiredGain < g_sv.micAgcGain) ? 0.35f : 0.25f;
            g_sv.micAgcGain += (desiredGain - g_sv.micAgcGain) * agcAlpha;
        } else if (g_sv.micAgcGain > maxAllowedAgc) {
            g_sv.micAgcGain += (maxAllowedAgc - g_sv.micAgcGain) * 0.20f;
        }

        // 6. Apply smoothly interpolated combined gain (AGC * Gate) + soft-knee limiter
        float targetOutGain = g_sv.micAgcGain * g_sv.gateGain;
        float startGain = g_sv.prevOutGain;
        float gainStep = (targetOutGain - startGain) / (float)n;
        float curGain = startGain;
        double outSumSq = 0.0;
        for (int i = 0; i < n; ++i) {
            int16_t s = SoftClipSample((float)pcm[off + i] * curGain);
            pcm[off + i] = s;
            outSumSq += (double)s * (double)s;
            curGain += gainStep;
        }
        g_sv.prevOutGain = targetOutGain;

        // Publish true 20 ms sub-frame syllable loudness [0..1] for real-time lip-sync
        float outRms = (float)sqrt(outSumSq / (double)n);
        float lvl = (gateOpen && outRms > 650.0f)
                        ? std::max(0.0f, std::min(1.0f, (outRms - 650.0f) / 5200.0f))
                        : 0.0f;
        if (subIdx < State::kVoiceEnvSubFrames) {
            g_sv.localVoiceEnv.sub[subIdx].store(lvl, std::memory_order_relaxed);
        }
        subIdx++;
    }
    g_sv.localVoiceEnv.startMs.store(nowMs, std::memory_order_release);
}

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
        ch.streamId = 0;
        ch.lastUsedMs = 0;
        ch.firstQueuedMs = 0;
        ch.pendingStart = false;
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
        ch.streamId = 0;
        ch.lastUsedMs = 0;
        ch.firstQueuedMs = 0;
        ch.pendingStart = false;
        ch.valid = false;
    }
    g_sv.alChannelCount = 0;
    g_sv.alPlayInit = false;
}

static void QueuePcmToOpenAL(uint64_t channelKey, uint32_t streamId, const int16_t *samples, int count, float gain) {
    if (!samples || count <= 0 || gain <= 0.005f) return;
#if defined(__APPLE__)
    // On iOS, route voice playback through Apple Hardware VoiceProcessingIO (VPIO) at 100% volume
    // so Apple's hardware AEC cancels speaker bleed cleanly during full-duplex double-talk.
    if (IosVoice_QueuePlayback(channelKey, streamId, samples, count, std::min(1.0f, gain))) {
        return;
    }
#endif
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
        if (st != AL_PLAYING && !ch.pendingStart &&
            ch.freeBuffers.size() == (size_t)State::kBuffersPerSource) {
            ch.ownerKey = 0;
            ch.streamId = 0;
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
        ch.streamId = streamId;
        ch.pendingStart = false;
        ch.firstQueuedMs = 0;
    } else {
        ch.streamId = streamId;
    }
    ch.lastUsedMs = nowMs;

    if (ch.freeBuffers.empty()) return;
    ALuint buf = ch.freeBuffers.back();
    ch.freeBuffers.pop_back();

    // Full-duplex 100% voice playback volume (real AEC on iOS VPIO / Windows WASAPI loopback /
    // Android OpenSL speaker-mix handles echo cancellation without crushing incoming voices).
    float g = std::max(0.0f, std::min(1.0f, gain));
    alSourcef(ch.source, AL_GAIN, g);

    // Duplicate mono to stereo (L=R) to bypass OpenAL's -3 dB mono-to-stereo pan law
    const int clampedCount = std::min(count, kFrameSamples);
    for (int i = 0; i < clampedCount; ++i) {
        int16_t s = samples[i];
        g_sv.stereoScratch[i * 2] = s;
        g_sv.stereoScratch[i * 2 + 1] = s;
    }
    alBufferData(buf, AL_FORMAT_STEREO16, g_sv.stereoScratch, clampedCount * 2 * (int)sizeof(int16_t), kFrequency);
    alSourceQueueBuffers(ch.source, 1, &buf);

    ALint state = 0;
    alGetSourcei(ch.source, AL_SOURCE_STATE, &state);
    if (state != AL_PLAYING) {
        int queued = State::kBuffersPerSource - (int)ch.freeBuffers.size();
        if (!ch.pendingStart) {
            ch.pendingStart = true;
            ch.firstQueuedMs = nowMs;
        }
        if (queued >= kPreBufferFrames) {
            alSourcePlay(ch.source);
            ch.pendingStart = false;
        }
    } else {
        ch.pendingStart = false;
    }
}

static void FlushPreBufferedChannels() {
    std::lock_guard<std::mutex> alLock(g_sv.alMutex);
    if (!g_sv.alPlayInit || g_sv.alChannelCount <= 0) return;
    int64_t nowMs = NowMs();
    for (int i = 0; i < g_sv.alChannelCount; ++i) {
        auto &ch = g_sv.alChannels[i];
        if (!ch.valid || !ch.pendingStart) continue;
        if (nowMs - ch.firstQueuedMs >= kPreBufferMaxWaitMs) {
            ALint state = 0;
            alGetSourcei(ch.source, AL_SOURCE_STATE, &state);
            if (state != AL_PLAYING) {
                int queued = State::kBuffersPerSource - (int)ch.freeBuffers.size();
                if (queued > 0) {
                    alSourcePlay(ch.source);
                }
            }
            ch.pendingStart = false;
        }
    }
}

static void PauseMicCaptureLocked() {
#if defined(__ANDROID__)
    g_sv.androidMic.Stop();
#else
#if defined(__APPLE__)
    IosVoice_SetMicActive(false);
#endif
    if (g_sv.alCaptureDev && g_sv.alCapturing) {
        alcCaptureStop(g_sv.alCaptureDev);
#if !defined(__APPLE__)
        // Drain any leftover samples so next utterance starts fresh.
        // Note: Apple's iOS OpenAL.framework throws an uncaught C++ `int` exception
        // if alcCaptureSamples() is called after alcCaptureStop() — skip on Apple.
        ALCint avail = 0;
        alcGetIntegerv(g_sv.alCaptureDev, ALC_CAPTURE_SAMPLES, 1, &avail);
        if (avail > 0 && avail <= kFrameSamples * 8) {
            std::vector<int16_t> discard((size_t)avail);
            alcCaptureSamples(g_sv.alCaptureDev, discard.data(), avail);
        }
#endif
        g_sv.alCapturing = false;
    }
#endif
    g_sv.outPackId = 0;
}

static void CloseMicCaptureLocked() {
    PauseMicCaptureLocked();
#if defined(__ANDROID__)
    g_sv.androidMic.Destroy();
#else
    if (g_sv.alCaptureDev) {
        alcCaptureCloseDevice(g_sv.alCaptureDev);
        g_sv.alCaptureDev = nullptr;
    }
    g_sv.alCaptureRetryAfterMs = 0;
#endif
}

static void PumpMicCapture() {
    bool wantCap = g_sv.running && g_sv.connected && !g_sv.serverMuted &&
                   (g_sv.talking || g_sv.serverRecording);
    if (!wantCap) {
        bool wasCapturing = false;
        {
            std::lock_guard<std::mutex> alLock(g_sv.alMutex);
#if defined(__ANDROID__)
            wasCapturing = g_sv.androidMic.recording;
#else
            wasCapturing = g_sv.alCapturing;
#endif
            if (wasCapturing) PauseMicCaptureLocked();
        }
        if (wasCapturing) {
            std::lock_guard<std::mutex> lock(g_sv.mutex);
            if (g_sv.encoder) opus_encoder_ctl(g_sv.encoder, OPUS_RESET_STATE);
            ResetMicDspState(false);
        }
        return;
    }

    int16_t pcm[kFrameSamples];
    bool haveFrame = false;
#if defined(__APPLE__)
    // Primary iOS path: Apple Hardware VoiceProcessingIO (VPIO) full-duplex AEC mic capture
    if (IosVoice_EnsureStarted()) {
        IosVoice_SetMicActive(true);
        haveFrame = IosVoice_PopMicFrame(pcm, kFrameSamples);
        if (!haveFrame) return;
    } else
#endif
#if !defined(__ANDROID__)
    {
    // Open mic capture device OUTSIDE alMutex so WASAPI/CoreAudio init never blocks
    // the main render thread or OpenAL playback.
    bool needOpenCapture = false;
    {
        std::lock_guard<std::mutex> alLock(g_sv.alMutex);
        if (!g_sv.alCaptureDev && NowMs() >= g_sv.alCaptureRetryAfterMs) {
            needOpenCapture = true;
            g_sv.alCaptureRetryAfterMs = NowMs() + 3000;
        }
    }
    if (needOpenCapture) {
        ALCdevice *opened = alcCaptureOpenDevice(nullptr, kFrequency, AL_FORMAT_MONO16, kFrameSamples * 4);
        std::lock_guard<std::mutex> alLock(g_sv.alMutex);
        if (opened) {
            if (!g_sv.alCaptureDev) {
                g_sv.alCaptureDev = opened;
                SV_LOGI("OpenAL 48 kHz mic capture device opened");
            } else {
                alcCaptureCloseDevice(opened);
            }
        } else {
            SV_LOGW("OpenAL alcCaptureOpenDevice failed — retrying in 3s");
        }
    }
    {
        std::lock_guard<std::mutex> alLock(g_sv.alMutex);
        if (g_sv.alCaptureDev && !g_sv.alCapturing) {
            alcCaptureStart(g_sv.alCaptureDev);
            g_sv.alCapturing = true;
            SV_LOGI("OpenAL 48 kHz mic capture started");
        }
        if (g_sv.alCaptureDev && g_sv.alCapturing) {
            ALCint avail = 0;
            alcGetIntegerv(g_sv.alCaptureDev, ALC_CAPTURE_SAMPLES, 1, &avail);
            if (avail >= kFrameSamples) {
                alcCaptureSamples(g_sv.alCaptureDev, pcm, kFrameSamples);
                haveFrame = true;
            }
        }
    }
    }
#else
    {
        std::lock_guard<std::mutex> alLock(g_sv.alMutex);
        if (!g_sv.androidMic.recording) {
            g_sv.androidMic.Start();
        }
        if (g_sv.androidMic.recording) {
            haveFrame = g_sv.androidMic.PopFrame(pcm, kFrameSamples);
        }
    }
#endif
    if (!haveFrame) return;

#if defined(__APPLE__)
    // If VPIO is active, Apple's hardware AEC already cancelled speaker echo inside the AudioUnit.
    if (!IosVoice_IsActive()) {
        VoiceAec::ProcessMicFrame48k(pcm, kFrameSamples);
    }
#else
    // 1. Real-time PBFDAF Acoustic Echo Cancellation
    //    - Android: uses exact hardware OpenSL speaker mix (SampVoice_OnAndroidSpeakerMix)
    //    - Windows: uses exact WASAPI speaker loopback (WinVoiceLoopback) or far-end voice ref
    VoiceAec::ProcessMicFrame48k(pcm, kFrameSamples);
#endif
    // 2. 160 Hz HPF + RNNoise 48 kHz AI denoiser + neural-VAD echo gate + balanced AGC + limiter
    ProcessMicPcm(pcm, kFrameSamples);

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
}

static void HandleIncomingVoicePacket(const SVVoiceHeader &hdr, const uint8_t *opusData, uint16_t opusLen) {
    if (opusLen == 0) return;
    // Never play back our own voice if a server stream loops back to sender
    uint16_t localId = g_sv.localPlayerId.load(std::memory_order_relaxed);
    if (localId != 0xFFFF && hdr.sender == localId) return;
    const uint64_t channelKey = ((uint64_t)hdr.sender << 32) | (uint64_t)hdr.stream;

    int16_t recoveryPcm[2][kFrameSamples];
    int recoveryLens[2] = {0, 0};
    int recoveryCount = 0;

    int16_t pcmOut[kFrameSamples];
    int decoded = 0;
    float gain = 1.0f;

    {
        std::lock_guard<std::mutex> lock(g_sv.mutex);
        gain = ComputeStreamGainLocked(hdr.stream);

        int64_t nowMs = NowMs();
        SpeakerDecoder &spk = g_sv.decoders[channelKey];
        if (!spk.decoder) {
            int err = 0;
            spk.decoder = opus_decoder_create(kFrequency, 1, &err);
            if (!spk.decoder || err != OPUS_OK) return;
        }

        // Reset decoder on first packet, new utterance (packid == 0), long pause (>400 ms),
        // or big backwards jump (e.g. packet 0 of a new utterance was dropped).
        bool newSequence = !spk.initialized || hdr.packid == 0 ||
                           (spk.lastUsedMs > 0 && (nowMs - spk.lastUsedMs) > 400) ||
                           (spk.expectedPackId > hdr.packid + 8);
        spk.lastUsedMs = nowMs;

        if (newSequence) {
            opus_decoder_ctl(spk.decoder, OPUS_RESET_STATE);
            spk.initialized = true;
            spk.expectedPackId = hdr.packid;
            spk.rxAgcGain = kRxDefaultGain;
            spk.prevRxGain = kRxDefaultGain;
        } else if (hdr.packid < spk.expectedPackId) {
            // Stale / duplicate / slightly out-of-order packet
            return;
        }

        uint32_t lost = hdr.packid - spk.expectedPackId;
        if (lost == 1) {
            // Recover the 1 lost frame using Opus in-band FEC, then decode current frame below
            int nFec = opus_decode(spk.decoder, opusData, opusLen, recoveryPcm[0], kFrameSamples, 1);
            if (nFec > 0) {
                recoveryLens[0] = nFec;
                recoveryCount = 1;
            }
        } else if (lost > 1) {
            // Conceal up to 2 lost frames via Opus PLC
            int plcFrames = (lost > 2) ? 2 : (int)lost;
            for (int i = 0; i < plcFrames; ++i) {
                int nPlc = opus_decode(spk.decoder, nullptr, 0, recoveryPcm[i], kFrameSamples, 0);
                if (nPlc > 0) {
                    recoveryLens[recoveryCount] = nPlc;
                    recoveryCount++;
                }
            }
        }

        // Always decode the current packet's actual audio with fec=0
        decoded = opus_decode(spk.decoder, opusData, opusLen, pcmOut, kFrameSamples, 0);
        spk.expectedPackId = hdr.packid + 1;

        if (gain > 0.005f) {
            // Do not stack server >1.0 volume boosts on top of RX AGC (prevents +12 dB clipping/howl)
            constexpr float extraBoost = 1.0f;
            for (int i = 0; i < recoveryCount; ++i) {
                ProcessRxVoicePcm(recoveryPcm[i], recoveryLens[i], spk.rxAgcGain, spk.prevRxGain, extraBoost);
            }
            if (decoded > 0) {
                ProcessRxVoicePcm(pcmOut, decoded, spk.rxAgcGain, spk.prevRxGain, extraBoost);
            }
        }
    }

    if (gain <= 0.005f) return;

    const float alGain = std::min(1.0f, gain);
    for (int i = 0; i < recoveryCount; ++i) {
        FeedFarEndVoicePcm(recoveryPcm[i], recoveryLens[i], alGain);
        QueuePcmToOpenAL(channelKey, hdr.stream, recoveryPcm[i], recoveryLens[i], alGain);
    }
    if (decoded > 0) {
        FeedFarEndVoicePcm(pcmOut, decoded, alGain);
        QueuePcmToOpenAL(channelKey, hdr.stream, pcmOut, decoded, alGain);

        // Publish true 50 Hz (5 x 20 ms) syllable envelope for real-time remote lip-sync
        if (hdr.sender < State::kMaxVoicePlayers) {
            auto &env = g_sv.remoteVoiceEnv[hdr.sender];
            const int subLen = std::max(1, decoded / State::kVoiceEnvSubFrames);
            for (int s = 0; s < State::kVoiceEnvSubFrames; ++s) {
                int start = s * subLen;
                int end = (s == State::kVoiceEnvSubFrames - 1) ? decoded : std::min(decoded, start + subLen);
                double sumSq = 0.0;
                int cnt = 0;
                for (int i = start; i < end; i += 2) {
                    double v = (double)pcmOut[i];
                    sumSq += v * v;
                    cnt++;
                }
                float rms = (cnt > 0) ? (float)sqrt(sumSq / (double)cnt) : 0.0f;
                float lvl = (rms > 700.0f)
                                ? std::max(0.0f, std::min(1.0f, (rms - 700.0f) / 6200.0f))
                                : 0.0f;
                env.sub[s].store(lvl, std::memory_order_relaxed);
            }
            env.startMs.store(NowMs(), std::memory_order_release);
        }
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

        FlushPreBufferedChannels();

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

static void DestroyCodecsLocked() {
    if (g_sv.encoder) {
        opus_encoder_destroy(g_sv.encoder);
        g_sv.encoder = nullptr;
    }
    if (g_sv.rnnoiseState) {
        rnnoise_destroy(g_sv.rnnoiseState);
        g_sv.rnnoiseState = nullptr;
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

#if defined(_WIN32)
    WinVoice_StopLoopback();
#elif defined(__APPLE__)
    IosVoice_Shutdown();
#endif

    SvSocket toClose = kInvalidSvSock;
    {
        std::lock_guard<std::mutex> lock(g_sv.mutex);
        toClose = g_sv.udpSock;
        g_sv.udpSock = kInvalidSvSock;
        g_sv.activeKeys.clear();
        g_sv.outPackId = 0;
        ResetMicDspState(true);
        g_sv.farEndSpeakerRms.store(0.0f, std::memory_order_relaxed);
        g_sv.farEndVoiceRms.store(0.0f, std::memory_order_relaxed);
        g_sv.gameAudioDuck.store(1.0f, std::memory_order_relaxed);
        g_sv.localVoiceEnv.startMs.store(0, std::memory_order_relaxed);
        for (int s = 0; s < State::kVoiceEnvSubFrames; ++s) {
            g_sv.localVoiceEnv.sub[s].store(0.0f, std::memory_order_relaxed);
        }
        for (int i = 0; i < State::kMaxVoicePlayers; ++i) {
            g_sv.remoteVoiceEnv[i].startMs.store(0, std::memory_order_relaxed);
            for (int s = 0; s < State::kVoiceEnvSubFrames; ++s) {
                g_sv.remoteVoiceEnv[i].sub[s].store(0.0f, std::memory_order_relaxed);
            }
        }
    }
    if (toClose != kInvalidSvSock) CloseSvSock(toClose);

    {
        std::lock_guard<std::mutex> alLock(g_sv.alMutex);
        CloseMicCaptureLocked();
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

void SetEntityPosCallback(EntityPosFn fn) {
    std::lock_guard<std::mutex> lock(g_sv.mutex);
    g_sv.entityPosFn = fn;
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
#if defined(_WIN32)
            WinVoice_StartLoopback();
#elif defined(__APPLE__)
            IosVoice_EnsureStarted();
#endif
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
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_MAX_BANDWIDTH(OPUS_BANDWIDTH_SUPERWIDEBAND));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_VBR(1));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_VBR_CONSTRAINT(1));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_COMPLEXITY(8));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_PREDICTION_DISABLED(0));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_LSB_DEPTH(16));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_FORCE_CHANNELS(1));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_DTX(0));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_INBAND_FEC(1));
                    opus_encoder_ctl(g_sv.encoder, OPUS_SET_PACKET_LOSS_PERC(15));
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
                VoiceStreamInfo si{};
                si.isLocal = false;
                si.attach = StreamAttach::None;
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
                VoiceStreamInfo si{};
                si.isLocal = true;
                si.attach = StreamAttach::Point;
                si.distance = dist;
                si.x = px; si.y = py; si.z = pz;
                si.hasPosition = true;
                g_sv.streams[sid] = si;
            }
            break;
        case kCtrlCreateLStreamAtVehicle:
        case kCtrlCreateLStreamAtPlayer:
        case kCtrlCreateLStreamAtObject:
            if (ch.length >= 12) {
                uint32_t sid = 0; float dist = 30.0f; uint32_t target = 0;
                std::memcpy(&sid, data, 4);
                std::memcpy(&dist, data + 4, 4);
                std::memcpy(&target, data + 8, 4);
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                VoiceStreamInfo si{};
                si.isLocal = true;
                si.distance = dist;
                si.targetId = target;
                si.attach = (ch.packet == kCtrlCreateLStreamAtPlayer)  ? StreamAttach::Player :
                            (ch.packet == kCtrlCreateLStreamAtVehicle) ? StreamAttach::Vehicle :
                                                                         StreamAttach::Object;
                si.hasPosition = false;
                g_sv.streams[sid] = si;
                if (ch.packet == kCtrlCreateLStreamAtPlayer &&
                    target == (uint32_t)g_sv.localPlayerId.load(std::memory_order_relaxed)) {
                    g_sv.localStreamId = sid;
                    if (dist >= 1.0f && dist <= 150.0f) {
                        g_sv.localVoiceRange.store(dist, std::memory_order_relaxed);
                        g_sv.voiceRangeChangedMs.store(NowMs(), std::memory_order_relaxed);
                    }
                }
            }
            break;
        case kCtrlUpdateLStreamDistance:
            if (ch.length >= 8) {
                uint32_t sid = 0; float dist = 30.0f;
                std::memcpy(&sid, data, 4);
                std::memcpy(&dist, data + 4, 4);
                std::lock_guard<std::mutex> lock(g_sv.mutex);
                auto it = g_sv.streams.find(sid);
                if (it != g_sv.streams.end()) {
                    it->second.distance = dist;
                    bool isLocalStream = (sid == g_sv.localStreamId) ||
                                         (it->second.attach == StreamAttach::Player &&
                                          it->second.targetId == (uint32_t)g_sv.localPlayerId.load(std::memory_order_relaxed));
                    if (isLocalStream && dist >= 1.0f && dist <= 150.0f) {
                        g_sv.localStreamId = sid;
                        g_sv.localVoiceRange.store(dist, std::memory_order_relaxed);
                        g_sv.voiceRangeChangedMs.store(NowMs(), std::memory_order_relaxed);
                    }
                }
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
        case kCtrlSetStreamParameter:
            if (ch.length >= 12) {
                uint32_t sid = 0, param = 0; float val = 1.0f;
                std::memcpy(&sid, data, 4);
                std::memcpy(&param, data + 4, 4);
                std::memcpy(&val, data + 8, 4);
                if (param == kParamVolume) {
                    std::lock_guard<std::mutex> lock(g_sv.mutex);
                    auto it = g_sv.streams.find(sid);
                    if (it != g_sv.streams.end()) {
                        it->second.volume = std::max(0.0f, std::min(2.0f, val));
                    }
                }
            }
            break;
        case kCtrlSlideStreamParameter:
            if (ch.length >= 20) {
                uint32_t sid = 0, param = 0; float endVal = 1.0f;
                std::memcpy(&sid, data, 4);
                std::memcpy(&param, data + 4, 4);
                std::memcpy(&endVal, data + 12, 4);
                if (param == kParamVolume) {
                    std::lock_guard<std::mutex> lock(g_sv.mutex);
                    auto it = g_sv.streams.find(sid);
                    if (it != g_sv.streams.end()) {
                        it->second.volume = std::max(0.0f, std::min(2.0f, endVal));
                    }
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
    // Runs on the main game thread: throttle to 20 Hz and use try_to_lock so the
    // render thread NEVER stalls waiting on OpenAL/WASAPI or voice thread mutexes.
    static int64_t s_lastUpdateMs = 0;
    int64_t now = NowMs();
    if (now - s_lastUpdateMs < 50) return;
    s_lastUpdateMs = now;

    std::unique_lock<std::mutex> lock(g_sv.mutex, std::try_to_lock);
    if (!lock.owns_lock()) return;

    g_sv.listenerX = x;
    g_sv.listenerY = y;
    g_sv.listenerZ = z;

    EntityPosFn resolver = g_sv.entityPosFn;
    if (resolver) {
        for (auto &kv : g_sv.streams) {
            VoiceStreamInfo &si = kv.second;
            if (!si.isLocal) continue;
            if (si.attach == StreamAttach::Player) {
                si.hasPosition = resolver(EntityType::Player, si.targetId, si.x, si.y, si.z);
            } else if (si.attach == StreamAttach::Vehicle) {
                si.hasPosition = resolver(EntityType::Vehicle, si.targetId, si.x, si.y, si.z);
            } else if (si.attach == StreamAttach::Object) {
                si.hasPosition = resolver(EntityType::Object, si.targetId, si.x, si.y, si.z);
            }
        }
    }

#if defined(__APPLE__)
    if (IosVoice_IsActive()) {
        for (const auto &kv : g_sv.streams) {
            float g = std::min(1.0f, ComputeStreamGainLocked(kv.first));
            IosVoice_UpdateStreamGain(kv.first, g);
        }
    }
#endif

    std::unique_lock<std::mutex> alLock(g_sv.alMutex, std::try_to_lock);
    if (alLock.owns_lock() && g_sv.alPlayInit) {
        for (int i = 0; i < g_sv.alChannelCount; ++i) {
            const auto &ch = g_sv.alChannels[i];
            if (!ch.valid || ch.ownerKey == 0 || !ch.source) continue;
            float g = std::min(1.0f, ComputeStreamGainLocked(ch.streamId));
            alSourcef(ch.source, AL_GAIN, g);
        }
    }
}

void SetLocalPlayerId(uint16_t playerId) {
    g_sv.localPlayerId.store(playerId, std::memory_order_relaxed);
}

void SetTalking(bool talking) {
    if (talking == g_sv.talking.load()) return;
    g_sv.talking = talking;
#if defined(__APPLE__)
    if (IosVoice_IsActive()) {
        IosVoice_SetMicActive(talking || g_sv.serverRecording.load(std::memory_order_relaxed));
    }
#endif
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

static float SampleVoiceEnvelope(const State::VoiceEnvelope &env, int64_t nowMs) {
    int64_t startMs = env.startMs.load(std::memory_order_acquire);
    if (startMs <= 0) return 0.0f;
    int64_t age = nowMs - startMs;
    if (age < 0) age = 0;
    if (age >= 180) return 0.0f;

    // Interpolate smoothly across the 5 real 20 ms sub-frames (0..100 ms), then fade out 100..180 ms
    if (age < 100) {
        float pos = (float)age / 20.0f; // [0.0 .. 5.0)
        int i0 = std::min(State::kVoiceEnvSubFrames - 1, (int)pos);
        int i1 = std::min(State::kVoiceEnvSubFrames - 1, i0 + 1);
        float frac = pos - (float)i0;
        float v0 = env.sub[i0].load(std::memory_order_relaxed);
        float v1 = env.sub[i1].load(std::memory_order_relaxed);
        return v0 + (v1 - v0) * frac;
    }
    float tail = env.sub[State::kVoiceEnvSubFrames - 1].load(std::memory_order_relaxed);
    return tail * (1.0f - (float)(age - 100) / 80.0f);
}

float GetLocalVoiceLevel() {
    if (!g_sv.connected.load(std::memory_order_relaxed) ||
        g_sv.serverMuted.load(std::memory_order_relaxed) ||
        (!g_sv.talking.load(std::memory_order_relaxed) && !g_sv.serverRecording.load(std::memory_order_relaxed))) {
        return 0.0f;
    }
    return SampleVoiceEnvelope(g_sv.localVoiceEnv, NowMs());
}

float GetRemoteVoiceLevel(uint16_t playerId) {
    if (playerId >= State::kMaxVoicePlayers || !g_sv.connected.load(std::memory_order_relaxed)) {
        return 0.0f;
    }
    return SampleVoiceEnvelope(g_sv.remoteVoiceEnv[playerId], NowMs());
}

bool GetLocalVoiceRange(float &outRadius, float &outAlpha) {
    outRadius = g_sv.localVoiceRange.load(std::memory_order_relaxed);
    outAlpha = 0.0f;
    if (!g_sv.connected.load(std::memory_order_relaxed)) return false;

    // Only display the 3D voice range ring briefly (~1.8s) when the player changes voice distance,
    // NOT every time they hold PTT (B / Mic) to talk.
    float alpha = 0.0f;
    int64_t changedMs = g_sv.voiceRangeChangedMs.load(std::memory_order_relaxed);
    if (changedMs > 0) {
        int64_t age = NowMs() - changedMs;
        if (age >= 0 && age < 1800) {
            if (age < 150) {
                alpha = (float)age / 150.0f;
            } else if (age < 1150) {
                alpha = 1.0f;
            } else {
                alpha = 1.0f - (float)(age - 1150) / 650.0f;
            }
        }
    }
    outAlpha = std::max(0.0f, std::min(1.0f, alpha));
    return outAlpha > 0.01f;
}

void NotifyLocalVoiceRange(float distanceMeters) {
    if (distanceMeters < 1.0f || distanceMeters > 150.0f) return;
    g_sv.localVoiceRange.store(distanceMeters, std::memory_order_relaxed);
    g_sv.voiceRangeChangedMs.store(NowMs(), std::memory_order_relaxed);
}

} // namespace SampVoiceClient

extern "C" float SampVoice_GetGameAudioDuckFactor() {
    const int64_t now = SampVoiceClient::NowMs();
    const bool connected = SampVoiceClient::g_sv.running.load(std::memory_order_relaxed) &&
                           SampVoiceClient::g_sv.connected.load(std::memory_order_relaxed);
    const bool activeRxVoice = connected &&
                               (now - SampVoiceClient::g_sv.farEndVoiceMs.load(std::memory_order_relaxed) <= 350) &&
                               (SampVoiceClient::g_sv.farEndVoiceRms.load(std::memory_order_relaxed) >= 150.0f);
#if defined(__APPLE__)
    // With Apple Hardware VPIO active, iOS cancels speaker SFX echo in hardware — keep game audio
    // comfortable (0.55x while talking) instead of muting it; fall back to 0.10x only if VPIO failed.
    const bool activeMic = connected &&
                           !SampVoiceClient::g_sv.serverMuted.load(std::memory_order_relaxed) &&
                           (SampVoiceClient::g_sv.talking.load(std::memory_order_relaxed) ||
                            SampVoiceClient::g_sv.serverRecording.load(std::memory_order_relaxed));
    const float micDuck = IosVoice_IsActive() ? 0.55f : 0.10f;
    const float target = activeMic ? micDuck : (activeRxVoice ? 0.75f : 1.0f);
#else
    // On Android (OpenAL Soft speaker-mix hook) & PC (WASAPI loopback), VoiceAec cancels speaker bleed.
    const float target = activeRxVoice ? 0.75f : 1.0f;
#endif
    const int64_t prev = SampVoiceClient::g_sv.lastDuckUpdateMs.exchange(now, std::memory_order_relaxed);
    float cur = SampVoiceClient::g_sv.gameAudioDuck.load(std::memory_order_relaxed);
    if (prev > 0 && now > prev) {
        float dt = (float)(now - prev) * 0.001f;
        if (dt > 0.1f) dt = 0.1f;
        float rate = (target < cur) ? 16.0f : 4.5f;
        float alpha = 1.0f - expf(-rate * dt);
        cur += (target - cur) * alpha;
        if (fabsf(cur - target) < 0.005f) cur = target;
        SampVoiceClient::g_sv.gameAudioDuck.store(cur, std::memory_order_relaxed);
    }
    return cur;
}

extern "C" void SampVoice_OnWinSpeakerRms(float rms) {
    SampVoiceClient::g_sv.farEndSpeakerRms.store(rms, std::memory_order_relaxed);
    SampVoiceClient::g_sv.farEndSpeakerMs.store(SampVoiceClient::NowMs(), std::memory_order_relaxed);
}

extern "C" void SampVoice_OnAndroidSpeakerMix(const short *stereoPcm, int frames) {
    if (!stereoPcm || frames <= 0) return;
    // Feed exact 44.1 kHz mixed OpenAL speaker output (game SFX + all voices) to lock-free AEC reference
    VoiceAec::FeedSpeakerStereo44k(stereoPcm, frames);
    double sumSq = 0.0;
    int count = 0;
    // Stride by 2 stereo frames for ultra-low overhead on real-time OpenSL audio thread
    for (int i = 0; i < frames; i += 2) {
        double m = 0.5 * ((double)stereoPcm[i * 2] + (double)stereoPcm[i * 2 + 1]);
        sumSq += m * m;
        count++;
    }
    float rms = (count > 0) ? (float)sqrt(sumSq / (double)count) : 0.0f;
    SampVoiceClient::g_sv.farEndSpeakerRms.store(rms, std::memory_order_relaxed);
    SampVoiceClient::g_sv.farEndSpeakerMs.store(SampVoiceClient::NowMs(), std::memory_order_relaxed);
}
