// Native iOS Apple Hardware VoiceProcessingIO (VPIO) Full-Duplex Voice Engine.
// Provides FaceTime/Discord-grade hardware Acoustic Echo Cancellation (AEC),
// noise suppression, and automatic loudspeaker / AirPods / wired headset routing
// so iPhone players can talk open-mic simultaneously at 100% volume with zero echo.

#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace {

constexpr int kSampleRate = 48000;
constexpr int kMaxSpeakers = 8;
constexpr int kPlayRingCap = 48000;    // 1.0 s per speaker
constexpr int kMicRingCap = 4800 * 4;  // 400 ms mic capture ring
constexpr int kMaxRenderFrames = 4096;

static int64_t NowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static inline int16_t SoftClip(float v) {
    constexpr float kKnee = 28000.0f;
    constexpr float kHead = 4700.0f;
    float av = fabsf(v);
    if (av > kKnee) {
        float excess = av - kKnee;
        av = kKnee + (kHead * excess) / (kHead + excess);
        v = (v >= 0.0f) ? av : -av;
    }
    if (v > 32767.0f) return 32767;
    if (v < -32768.0f) return -32768;
    return (int16_t)v;
}

struct SpeakerChannel {
    uint64_t ownerKey = 0;
    uint32_t streamId = 0;
    float gain = 1.0f;
    int64_t lastUsedMs = 0;
    int16_t ring[kPlayRingCap] = {};
    int readPos = 0;
    int writePos = 0;
    int avail = 0;
};

struct VpioState {
    AudioUnit unit = nullptr;
    bool initialized = false;
    bool running = false;
    std::atomic<bool> micActive{false};
    int64_t retryAfterMs = 0;

    std::mutex playMutex;
    SpeakerChannel channels[kMaxSpeakers];

    std::mutex micMutex;
    int16_t micRing[kMicRingCap] = {};
    int micRead = 0;
    int micWrite = 0;
    int micAvail = 0;

    // Pre-allocated capture scratch buffer (real-time audio thread safe — zero malloc)
    int16_t capScratch[kMaxRenderFrames] = {};
};

VpioState g_vpio;

// VPIO Playback Render Callback (Bus 0 Input): mixes all active remote speakers at 100% volume.
// Because this feeds directly into VPIO Bus 0, Apple's hardware AEC uses this exact audio
// as its zero-latency reference signal to cancel speaker bleed from Bus 1 mic capture!
static OSStatus VpioRenderCallback(void *inRefCon,
                                   AudioUnitRenderActionFlags *ioActionFlags,
                                   const AudioTimeStamp * /*inTimeStamp*/,
                                   UInt32 /*inBusNumber*/,
                                   UInt32 inNumberFrames,
                                   AudioBufferList *ioData) {
    auto *st = static_cast<VpioState *>(inRefCon);
    if (!ioData || ioData->mNumberBuffers < 1 || !ioData->mBuffers[0].mData) {
        return noErr;
    }

    int16_t *out = static_cast<int16_t *>(ioData->mBuffers[0].mData);
    const int n = std::min<int>((int)inNumberFrames, (int)(ioData->mBuffers[0].mDataByteSize / sizeof(int16_t)));
    if (n <= 0) return noErr;

    bool anyAudio = false;
    std::unique_lock<std::mutex> lk(st->playMutex, std::try_to_lock);
    if (lk.owns_lock()) {
        for (int i = 0; i < n; ++i) {
            float mix = 0.0f;
            for (int c = 0; c < kMaxSpeakers; ++c) {
                auto &ch = st->channels[c];
                if (ch.avail <= 0) continue;
                int16_t s = ch.ring[ch.readPos];
                ch.readPos = (ch.readPos + 1) % kPlayRingCap;
                ch.avail--;
                mix += (float)s * ch.gain;
                anyAudio = true;
            }
            out[i] = anyAudio ? SoftClip(mix) : 0;
        }
    } else {
        std::memset(out, 0, (size_t)n * sizeof(int16_t));
    }

    if (!anyAudio && ioActionFlags) {
        *ioActionFlags |= kAudioUnitRenderAction_OutputIsSilence;
    }
    return noErr;
}

// VPIO Mic Input Callback (Bus 1 Output): pulls Apple hardware AEC-processed 48 kHz mono PCM.
static OSStatus VpioInputCallback(void *inRefCon,
                                  AudioUnitRenderActionFlags *ioActionFlags,
                                  const AudioTimeStamp *inTimeStamp,
                                  UInt32 inBusNumber,
                                  UInt32 inNumberFrames,
                                  AudioBufferList * /*ioData*/) {
    auto *st = static_cast<VpioState *>(inRefCon);
    if (!st || !st->unit || !st->running) return noErr;

    UInt32 frames = inNumberFrames;
    if (frames == 0 || frames > (UInt32)kMaxRenderFrames) return noErr;

    AudioBufferList abl{};
    abl.mNumberBuffers = 1;
    abl.mBuffers[0].mNumberChannels = 1;
    abl.mBuffers[0].mDataByteSize = frames * (UInt32)sizeof(int16_t);
    abl.mBuffers[0].mData = st->capScratch;

    OSStatus err = AudioUnitRender(st->unit, ioActionFlags, inTimeStamp, inBusNumber, frames, &abl);
    if (err != noErr) return err;

    if (!st->micActive.load(std::memory_order_relaxed)) {
        return noErr;
    }

    std::unique_lock<std::mutex> lk(st->micMutex, std::try_to_lock);
    if (lk.owns_lock()) {
        const int n = (int)frames;
        for (int i = 0; i < n; ++i) {
            if (st->micAvail >= kMicRingCap) {
                st->micRead = (st->micRead + 1) % kMicRingCap;
                st->micAvail--;
            }
            st->micRing[st->micWrite] = st->capScratch[i];
            st->micWrite = (st->micWrite + 1) % kMicRingCap;
            st->micAvail++;
        }
    }
    return noErr;
}

static void EnsureVoiceAudioSession() {
    @autoreleasepool {
        AVAudioSession *session = [AVAudioSession sharedInstance];
        NSError *err = nil;
        [session setCategory:AVAudioSessionCategoryPlayAndRecord
                        mode:AVAudioSessionModeVideoChat
                     options:(AVAudioSessionCategoryOptionDefaultToSpeaker |
                              AVAudioSessionCategoryOptionAllowBluetooth |
                              AVAudioSessionCategoryOptionAllowBluetoothA2DP |
                              AVAudioSessionCategoryOptionMixWithOthers)
                       error:&err];
        [session setPreferredSampleRate:(double)kSampleRate error:&err];
        [session setPreferredIOBufferDuration:0.020 error:&err];
        [session setActive:YES error:&err];
    }
}

static bool InitVpioInternal() {
    if (g_vpio.initialized && g_vpio.running) return true;
    int64_t now = NowMs();
    if (now < g_vpio.retryAfterMs) return false;

    EnsureVoiceAudioSession();

    AudioComponentDescription desc{};
    desc.componentType = kAudioUnitType_Output;
    desc.componentSubType = kAudioUnitSubType_VoiceProcessingIO;
    desc.componentManufacturer = kAudioUnitManufacturer_Apple;
    desc.componentFlags = 0;
    desc.componentFlagsMask = 0;

    AudioComponent comp = AudioComponentFindNext(nullptr, &desc);
    if (!comp) {
        printf("[GTASASampVoice][iOS] VoiceProcessingIO component not found\n");
        g_vpio.retryAfterMs = now + 5000;
        return false;
    }

    AudioUnit unit = nullptr;
    OSStatus st = AudioComponentInstanceNew(comp, &unit);
    if (st != noErr || !unit) {
        printf("[GTASASampVoice][iOS] AudioComponentInstanceNew(VPIO) failed (%d)\n", (int)st);
        g_vpio.retryAfterMs = now + 5000;
        return false;
    }

    // Enable both output (Bus 0) and input (Bus 1) for full-duplex hardware AEC
    UInt32 enable = 1;
    st = AudioUnitSetProperty(unit, kAudioOutputUnitProperty_EnableIO,
                              kAudioUnitScope_Input, 1, &enable, sizeof(enable));
    if (st != noErr) {
        printf("[GTASASampVoice][iOS] VPIO EnableIO(input) failed (%d)\n", (int)st);
        AudioComponentInstanceDispose(unit);
        g_vpio.retryAfterMs = now + 5000;
        return false;
    }
    st = AudioUnitSetProperty(unit, kAudioOutputUnitProperty_EnableIO,
                              kAudioUnitScope_Output, 0, &enable, sizeof(enable));
    if (st != noErr) {
        printf("[GTASASampVoice][iOS] VPIO EnableIO(output) failed (%d)\n", (int)st);
        AudioComponentInstanceDispose(unit);
        g_vpio.retryAfterMs = now + 5000;
        return false;
    }

    // 48 kHz mono 16-bit signed linear PCM on both render input (Bus 0) and capture output (Bus 1)
    AudioStreamBasicDescription asbd{};
    asbd.mSampleRate = (Float64)kSampleRate;
    asbd.mFormatID = kAudioFormatLinearPCM;
    asbd.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
    asbd.mFramesPerPacket = 1;
    asbd.mChannelsPerFrame = 1;
    asbd.mBitsPerChannel = 16;
    asbd.mBytesPerPacket = 2;
    asbd.mBytesPerFrame = 2;

    st = AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat,
                              kAudioUnitScope_Input, 0, &asbd, sizeof(asbd));
    if (st == noErr) {
        st = AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat,
                                  kAudioUnitScope_Output, 1, &asbd, sizeof(asbd));
    }
    if (st != noErr) {
        printf("[GTASASampVoice][iOS] VPIO StreamFormat failed (%d)\n", (int)st);
        AudioComponentInstanceDispose(unit);
        g_vpio.retryAfterMs = now + 5000;
        return false;
    }

    // Enable Apple Hardware AEC + Hardware AGC
    UInt32 bypassVoiceProc = 0;
    AudioUnitSetProperty(unit, kAUVoiceIOProperty_BypassVoiceProcessing,
                         kAudioUnitScope_Global, 0, &bypassVoiceProc, sizeof(bypassVoiceProc));
    UInt32 enableAgc = 1;
    AudioUnitSetProperty(unit, kAUVoiceIOProperty_VoiceProcessingEnableAGC,
                         kAudioUnitScope_Global, 0, &enableAgc, sizeof(enableAgc));

    // Register render callback (Bus 0 Input) and mic capture callback (Bus 1 Output)
    AURenderCallbackStruct renderCb{};
    renderCb.inputProc = VpioRenderCallback;
    renderCb.inputProcRefCon = &g_vpio;
    st = AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback,
                              kAudioUnitScope_Input, 0, &renderCb, sizeof(renderCb));
    if (st != noErr) {
        printf("[GTASASampVoice][iOS] VPIO SetRenderCallback failed (%d)\n", (int)st);
        AudioComponentInstanceDispose(unit);
        g_vpio.retryAfterMs = now + 5000;
        return false;
    }

    AURenderCallbackStruct inputCb{};
    inputCb.inputProc = VpioInputCallback;
    inputCb.inputProcRefCon = &g_vpio;
    st = AudioUnitSetProperty(unit, kAudioOutputUnitProperty_SetInputCallback,
                              kAudioUnitScope_Global, 0, &inputCb, sizeof(inputCb));
    if (st != noErr) {
        printf("[GTASASampVoice][iOS] VPIO SetInputCallback failed (%d)\n", (int)st);
        AudioComponentInstanceDispose(unit);
        g_vpio.retryAfterMs = now + 5000;
        return false;
    }

    st = AudioUnitInitialize(unit);
    if (st != noErr) {
        printf("[GTASASampVoice][iOS] VPIO AudioUnitInitialize failed (%d)\n", (int)st);
        AudioComponentInstanceDispose(unit);
        g_vpio.retryAfterMs = now + 5000;
        return false;
    }

    g_vpio.unit = unit;
    g_vpio.initialized = true;
    g_vpio.running = true;

    st = AudioOutputUnitStart(unit);
    if (st != noErr) {
        printf("[GTASASampVoice][iOS] VPIO AudioOutputUnitStart failed (%d)\n", (int)st);
        g_vpio.running = false;
        AudioUnitUninitialize(unit);
        AudioComponentInstanceDispose(unit);
        g_vpio.unit = nullptr;
        g_vpio.initialized = false;
        g_vpio.retryAfterMs = now + 5000;
        return false;
    }

    printf("[GTASASampVoice][iOS] Apple Hardware VoiceProcessingIO (VPIO) 48 kHz full-duplex AEC started!\n");
    return true;
}

} // namespace

extern "C" {

bool IosVoice_EnsureStarted() {
    return InitVpioInternal();
}

void IosVoice_SetMicActive(bool active) {
    if (active) {
        InitVpioInternal();
    }
    bool prev = g_vpio.micActive.exchange(active, std::memory_order_acq_rel);
    if (prev != active && !active) {
        std::lock_guard<std::mutex> lk(g_vpio.micMutex);
        g_vpio.micRead = g_vpio.micWrite = g_vpio.micAvail = 0;
    }
}

bool IosVoice_PopMicFrame(int16_t *out, int samples) {
    if (!out || samples <= 0 || !g_vpio.running) return false;
    std::lock_guard<std::mutex> lk(g_vpio.micMutex);
    if (g_vpio.micAvail < samples) return false;
    for (int i = 0; i < samples; ++i) {
        out[i] = g_vpio.micRing[g_vpio.micRead];
        g_vpio.micRead = (g_vpio.micRead + 1) % kMicRingCap;
    }
    g_vpio.micAvail -= samples;
    return true;
}

bool IosVoice_QueuePlayback(uint64_t channelKey, uint32_t streamId, const int16_t *samples, int count, float gain) {
    if (!samples || count <= 0 || gain <= 0.005f) return true;
    if (!InitVpioInternal()) return false;

    int64_t now = NowMs();
    std::lock_guard<std::mutex> lk(g_vpio.playMutex);

    int matchIdx = -1;
    int freeIdx = -1;
    int lruIdx = 0;
    int64_t lruTime = g_vpio.channels[0].lastUsedMs;

    for (int i = 0; i < kMaxSpeakers; ++i) {
        auto &ch = g_vpio.channels[i];
        if (ch.avail == 0 && ch.ownerKey != 0 && (now - ch.lastUsedMs) > 600) {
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
    auto &ch = g_vpio.channels[targetIdx];
    if (ch.ownerKey != channelKey) {
        ch.ownerKey = channelKey;
        ch.readPos = ch.writePos = ch.avail = 0;
    }
    ch.streamId = streamId;
    ch.gain = std::max(0.0f, std::min(1.5f, gain));
    ch.lastUsedMs = now;

    // Keep latency tight (<250 ms) if packets arrive in a burst
    constexpr int kMaxQueued = 4800 * 3; // 300 ms max cushion
    if (ch.avail + count > kMaxQueued) {
        int drop = (ch.avail + count) - kMaxQueued;
        if (drop > ch.avail) drop = ch.avail;
        ch.readPos = (ch.readPos + drop) % kPlayRingCap;
        ch.avail -= drop;
    }

    for (int i = 0; i < count; ++i) {
        if (ch.avail >= kPlayRingCap) {
            ch.readPos = (ch.readPos + 1) % kPlayRingCap;
            ch.avail--;
        }
        ch.ring[ch.writePos] = samples[i];
        ch.writePos = (ch.writePos + 1) % kPlayRingCap;
        ch.avail++;
    }
    return true;
}

void IosVoice_UpdateStreamGain(uint32_t streamId, float gain) {
    if (!g_vpio.running) return;
    std::unique_lock<std::mutex> lk(g_vpio.playMutex, std::try_to_lock);
    if (!lk.owns_lock()) return;
    float clamped = std::max(0.0f, std::min(1.5f, gain));
    for (int i = 0; i < kMaxSpeakers; ++i) {
        auto &ch = g_vpio.channels[i];
        if (ch.ownerKey != 0 && ch.streamId == streamId) {
            ch.gain = clamped;
        }
    }
}

bool IosVoice_IsActive() {
    return g_vpio.running;
}

void IosVoice_Shutdown() {
    g_vpio.micActive.store(false, std::memory_order_release);
    if (g_vpio.unit) {
        g_vpio.running = false;
        AudioOutputUnitStop(g_vpio.unit);
        AudioUnitUninitialize(g_vpio.unit);
        AudioComponentInstanceDispose(g_vpio.unit);
        g_vpio.unit = nullptr;
    }
    g_vpio.initialized = false;
    g_vpio.retryAfterMs = 0;
    {
        std::lock_guard<std::mutex> lk(g_vpio.playMutex);
        for (int i = 0; i < kMaxSpeakers; ++i) {
            g_vpio.channels[i].ownerKey = 0;
            g_vpio.channels[i].streamId = 0;
            g_vpio.channels[i].readPos = g_vpio.channels[i].writePos = g_vpio.channels[i].avail = 0;
        }
    }
    {
        std::lock_guard<std::mutex> lk(g_vpio.micMutex);
        g_vpio.micRead = g_vpio.micWrite = g_vpio.micAvail = 0;
    }
}

} // extern "C"
