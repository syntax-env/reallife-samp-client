#include "VoiceAec.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace VoiceAec {
namespace {

constexpr int kBlock = 64;           // 4 ms @ 16 kHz (divides 1600-sample / 100 ms frame evenly: 25 blocks)
constexpr int kFftSize = kBlock * 2; // 128-point radix-2 FFT
constexpr int kBins = kBlock + 1;    // 65 non-negative frequency bins
constexpr int kPartitions = 80;      // 80 * 4 ms = 320 ms echo tail (covers OpenAL + OS audio latency)
constexpr uint32_t kRefCap = 16384;  // 1024 ms @ 16 kHz (power of 2)
constexpr uint32_t kRefMask = kRefCap - 1;
constexpr float kPi = 3.14159265358979323846f;

struct Complex {
    float r = 0.0f;
    float i = 0.0f;
};

// In-place radix-2 Cooley-Tukey FFT (inverse=false: forward, inverse=true: 1/N inverse)
static void Fft256(Complex *a, bool inverse) {
    // Bit-reversal permutation
    for (int i = 1, j = 0; i < kFftSize; ++i) {
        int bit = kFftSize >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            Complex tmp = a[i];
            a[i] = a[j];
            a[j] = tmp;
        }
    }

    for (int len = 2; len <= kFftSize; len <<= 1) {
        float ang = (inverse ? 2.0f : -2.0f) * kPi / (float)len;
        float wlenR = cosf(ang);
        float wlenI = sinf(ang);
        int half = len >> 1;
        for (int i = 0; i < kFftSize; i += len) {
            float wR = 1.0f, wI = 0.0f;
            for (int j = 0; j < half; ++j) {
                Complex u = a[i + j];
                Complex v;
                v.r = a[i + j + half].r * wR - a[i + j + half].i * wI;
                v.i = a[i + j + half].r * wI + a[i + j + half].i * wR;
                a[i + j].r = u.r + v.r;
                a[i + j].i = u.i + v.i;
                a[i + j + half].r = u.r - v.r;
                a[i + j + half].i = u.i - v.i;
                float nextR = wR * wlenR - wI * wlenI;
                wI = wR * wlenI + wI * wlenR;
                wR = nextR;
            }
        }
    }

    if (inverse) {
        constexpr float kInvN = 1.0f / (float)kFftSize;
        for (int i = 0; i < kFftSize; ++i) {
            a[i].r *= kInvN;
            a[i].i *= kInvN;
        }
    }
}

static inline float ClampSample(float v) {
    if (v > 32767.0f) return 32767.0f;
    if (v < -32768.0f) return -32768.0f;
    return v;
}

struct AecState {
    // Lock-free SPSC ring buffer for 16 kHz far-end speaker reference
    float refRing[kRefCap] = {};
    std::atomic<uint32_t> refWrite{0};
    std::atomic<uint32_t> refRead{0};
    std::atomic<bool> hasHardwareSpeakerRef{false};

    // 44.1 kHz -> 16 kHz resampler state (owned exclusively by OpenSL callback thread)
    double resampPhase44k = 0.0;
    float prevMono44k = 0.0f;

    // PBFDAF state (owned exclusively by VoiceLoop thread)
    float refOverlap[kFftSize] = {};
    Complex X[kPartitions][kBins] = {};
    Complex W[kPartitions][kBins] = {};
    float powerX[kBins] = {};
    float resGainSmooth[kBins] = {};
    float resPrevErr[kBlock] = {};
    float resOutOverlap[kBlock] = {};
    float hannWin[kFftSize] = {};
    bool winInit = false;

    int curPart = 0;
    uint32_t blockCount = 0;
    float leakEst = 0.30f;

    // 16 kHz -> 48 kHz upsampling continuity state
    float prevClean16 = 0.0f;

    void EnsureWindow() {
        if (winInit) return;
        for (int i = 0; i < kFftSize; ++i) {
            hannWin[i] = 0.5f * (1.0f - cosf(2.0f * kPi * (float)i / (float)kFftSize));
        }
        for (int k = 0; k < kBins; ++k) {
            resGainSmooth[k] = 1.0f;
        }
        winInit = true;
    }

    void PushRef16k(float sample) {
        uint32_t w = refWrite.load(std::memory_order_relaxed);
        uint32_t r = refRead.load(std::memory_order_acquire);
        if ((w - r) >= kRefCap - 1) {
            // Ring full (mic not running): drop oldest by advancing read isn't SPSC-safe from producer,
            // so just overwrite only if space; consumer trims stale audio on wakeup.
            return;
        }
        refRing[w & kRefMask] = sample;
        refWrite.store(w + 1, std::memory_order_release);
    }

    uint32_t RefAvail() const {
        uint32_t w = refWrite.load(std::memory_order_acquire);
        uint32_t r = refRead.load(std::memory_order_relaxed);
        return w - r;
    }

    void PopRef16k(float *out, int count) {
        uint32_t w = refWrite.load(std::memory_order_acquire);
        uint32_t r = refRead.load(std::memory_order_relaxed);
        uint32_t avail = w - r;

        // Only fast-forward when stale reference piled up while mic was idle (>100 ms excess);
        // avoid tiny per-frame trims that shift acoustic delay and break adaptive filter alignment.
        const uint32_t trimTrigger = (uint32_t)count + 1600u;
        const uint32_t targetKeep = (uint32_t)count + 320u; // ~20 ms jitter cushion
        if (avail > trimTrigger) {
            r = w - targetKeep;
            avail = targetKeep;
        }

        int take = (int)std::min<uint32_t>(avail, (uint32_t)count);
        for (int i = 0; i < take; ++i) {
            out[i] = refRing[(r + (uint32_t)i) & kRefMask];
        }
        for (int i = take; i < count; ++i) {
            out[i] = 0.0f;
        }
        refRead.store(r + (uint32_t)take, std::memory_order_release);
    }

    void ProcessBlock128(const float *micIn, const float *refIn, float *outClean) {
        EnsureWindow();

        // 1. Shift reference overlap buffer and compute forward FFT of X[curPart]
        std::memmove(refOverlap, refOverlap + kBlock, sizeof(float) * kBlock);
        std::memcpy(refOverlap + kBlock, refIn, sizeof(float) * kBlock);

        Complex fftBuf[kFftSize];
        for (int i = 0; i < kFftSize; ++i) {
            fftBuf[i].r = refOverlap[i];
            fftBuf[i].i = 0.0f;
        }
        Fft256(fftBuf, false);

        curPart = (curPart + 1) % kPartitions;
        for (int k = 0; k < kBins; ++k) {
            X[curPart][k] = fftBuf[k];
        }

        // 2. Compute estimated echo spectrum Y_hat = sum_p W[p] * X[curPart - p]
        //    and total far-end power spectrum across all partitions
        Complex yHatFreq[kFftSize] = {};
        float totalFarPower = 0.0f;
        for (int k = 0; k < kBins; ++k) {
            float yr = 0.0f, yi = 0.0f;
            float pk = 0.0f;
            for (int p = 0; p < kPartitions; ++p) {
                int idx = curPart - p;
                if (idx < 0) idx += kPartitions;
                const Complex &x = X[idx][k];
                const Complex &w = W[p][k];
                yr += w.r * x.r - w.i * x.i;
                yi += w.r * x.i + w.i * x.r;
                pk += x.r * x.r + x.i * x.i;
            }
            yHatFreq[k].r = yr;
            yHatFreq[k].i = yi;
            powerX[k] = powerX[k] * 0.80f + pk * 0.20f;
            totalFarPower += pk;
        }
        // Mirror Hermitian symmetry for real-valued IFFT
        for (int k = 1; k < kBlock; ++k) {
            yHatFreq[kFftSize - k].r = yHatFreq[k].r;
            yHatFreq[kFftSize - k].i = -yHatFreq[k].i;
        }
        Fft256(yHatFreq, true);

        // 3. Time-domain echo subtraction (overlap-save uses second half [kBlock..kFftSize-1])
        float errTime[kBlock];
        float micEnergy = 0.0f;
        float errEnergy = 0.0f;
        float echoEnergy = 0.0f;
        float refEnergy = 0.0f;

        for (int i = 0; i < kBlock; ++i) {
            float d = micIn[i];
            float y = yHatFreq[kBlock + i].r;
            float e = d - y;
            errTime[i] = e;
            micEnergy += d * d;
            errEnergy += e * e;
            echoEnergy += y * y;
            refEnergy += refIn[i] * refIn[i];
        }

        // Divergence safety guard: never allow the linear filter to amplify the mic signal
        bool diverged = (errEnergy > micEnergy * 1.15f + 1e4f);
        if (diverged) {
            for (int i = 0; i < kBlock; ++i) {
                errTime[i] = micIn[i];
            }
            errEnergy = micEnergy;
            // Gently damp weights back toward zero so filter recovers cleanly
            for (int p = 0; p < kPartitions; ++p) {
                for (int k = 0; k < kBins; ++k) {
                    W[p][k].r *= 0.85f;
                    W[p][k].i *= 0.85f;
                }
            }
        }

        // 4. Double-Talk Detector (DTD) & Normalized LMS weight update
        const bool farEndActive = (totalFarPower > 5e5f) || (refEnergy > (float)kBlock * 150.0f * 150.0f);
        const bool doubleTalk = (errEnergy > micEnergy * 0.35f) && (micEnergy > echoEnergy * 1.6f + 5e4f);

        if (farEndActive && !diverged) {
            // Compute FFT of zero-padded error [0..0 | errTime[0..127]]
            for (int i = 0; i < kBlock; ++i) {
                fftBuf[i].r = 0.0f;
                fftBuf[i].i = 0.0f;
                fftBuf[kBlock + i].r = errTime[i];
                fftBuf[kBlock + i].i = 0.0f;
            }
            Fft256(fftBuf, false);

            // Fast convergence during single-talk echo, gentle tracking during double-talk
            const float mu = doubleTalk ? 0.05f : 0.42f;
            constexpr float kReg = 1e6f;

            for (int k = 0; k < kBins; ++k) {
                float norm = mu / (powerX[k] + kReg);
                const Complex &ek = fftBuf[k];
                for (int p = 0; p < kPartitions; ++p) {
                    int idx = curPart - p;
                    if (idx < 0) idx += kPartitions;
                    const Complex &x = X[idx][k];
                    // conj(X) * E
                    float gr = (x.r * ek.r + x.i * ek.i) * norm;
                    float gi = (x.r * ek.i - x.i * ek.r) * norm;
                    W[p][k].r = W[p][k].r * 0.9996f + gr;
                    W[p][k].i = W[p][k].i * 0.9996f + gi;
                }
            }

            // Amortized gradient constraint: project 1 partition per block onto causal first half
            // so circular convolution aliasing never builds up.
            int cp = (int)(blockCount % (uint32_t)kPartitions);
            for (int k = 0; k < kBins; ++k) {
                fftBuf[k] = W[cp][k];
            }
            for (int k = 1; k < kBlock; ++k) {
                fftBuf[kFftSize - k].r = W[cp][k].r;
                fftBuf[kFftSize - k].i = -W[cp][k].i;
            }
            Fft256(fftBuf, true);
            for (int i = kBlock; i < kFftSize; ++i) {
                fftBuf[i].r = 0.0f;
                fftBuf[i].i = 0.0f;
            }
            Fft256(fftBuf, false);
            for (int k = 0; k < kBins; ++k) {
                W[cp][k] = fftBuf[k];
            }
        }

        // 5. Residual Echo Suppressor (RES — smooth overlap-add Wiener post-filter)
        //    Removes non-linear phone speaker distortion left over after linear PBFDAF.
        if (farEndActive && echoEnergy > 1e4f) {
            float ratio = errEnergy / (echoEnergy + 1e4f);
            if (!doubleTalk && ratio < 1.5f) {
                leakEst = leakEst * 0.95f + std::max(0.10f, std::min(0.65f, ratio)) * 0.05f;
            }
        }

        // Windowed 50%-overlap FFT of [resPrevErr | errTime]
        Complex resSpec[kFftSize];
        for (int i = 0; i < kBlock; ++i) {
            resSpec[i].r = resPrevErr[i] * hannWin[i];
            resSpec[i].i = 0.0f;
            resSpec[kBlock + i].r = errTime[i] * hannWin[kBlock + i];
            resSpec[kBlock + i].i = 0.0f;
        }
        std::memcpy(resPrevErr, errTime, sizeof(float) * kBlock);
        Fft256(resSpec, false);

        // Compute echo spectrum magnitude for RES (reuse yHatFreq after forward FFT of [0 | yHat])
        Complex echoSpec[kFftSize];
        for (int i = 0; i < kBlock; ++i) {
            echoSpec[i].r = 0.0f;
            echoSpec[i].i = 0.0f;
            echoSpec[kBlock + i].r = yHatFreq[kBlock + i].r * hannWin[kBlock + i];
            echoSpec[kBlock + i].i = 0.0f;
        }
        Fft256(echoSpec, false);

        const float minResGain = doubleTalk ? 0.14f : 0.015f;
        const float invPartitions = 1.0f / (float)kPartitions;
        const float overSub = doubleTalk ? 1.45f : 2.10f;
        for (int k = 0; k < kBins; ++k) {
            float ePow = resSpec[k].r * resSpec[k].r + resSpec[k].i * resSpec[k].i;
            float yPow = (echoSpec[k].r * echoSpec[k].r + echoSpec[k].i * echoSpec[k].i) * leakEst;
            // Normalized per-partition far-end leakage (only meaningful before filter converges)
            float refLeak = (powerX[k] * invPartitions) * (doubleTalk ? 0.003f : 0.035f);
            float resEchoPow = farEndActive ? std::max(yPow, refLeak) : 0.0f;

            float g = 1.0f;
            if (resEchoPow > 1.0f && ePow > 1.0f) {
                float cleanPow = std::max(0.0f, ePow - resEchoPow * overSub);
                g = cleanPow / (ePow + 1e-3f);
                g = std::max(minResGain, std::min(1.0f, g));
            }
            // Smooth gain across blocks to prevent musical noise
            float alpha = (g < resGainSmooth[k]) ? 0.65f : 0.25f;
            resGainSmooth[k] += (g - resGainSmooth[k]) * alpha;

            resSpec[k].r *= resGainSmooth[k];
            resSpec[k].i *= resGainSmooth[k];
        }
        for (int k = 1; k < kBlock; ++k) {
            resSpec[kFftSize - k].r = resSpec[k].r;
            resSpec[kFftSize - k].i = -resSpec[k].i;
        }
        Fft256(resSpec, true);

        // Overlap-add output (50% Hann overlap sums cleanly to 1.0)
        for (int i = 0; i < kBlock; ++i) {
            outClean[i] = resOutOverlap[i] + resSpec[i].r;
            resOutOverlap[i] = resSpec[kBlock + i].r;
        }

        blockCount++;
    }
};

AecState g_aec;

} // namespace

void Reset() {
    g_aec.refRead.store(g_aec.refWrite.load(std::memory_order_acquire), std::memory_order_release);
    std::memset(g_aec.refOverlap, 0, sizeof(g_aec.refOverlap));
    std::memset(g_aec.X, 0, sizeof(g_aec.X));
    std::memset(g_aec.W, 0, sizeof(g_aec.W));
    std::memset(g_aec.powerX, 0, sizeof(g_aec.powerX));
    std::memset(g_aec.resPrevErr, 0, sizeof(g_aec.resPrevErr));
    std::memset(g_aec.resOutOverlap, 0, sizeof(g_aec.resOutOverlap));
    for (int k = 0; k < kBins; ++k) {
        g_aec.resGainSmooth[k] = 1.0f;
    }
    g_aec.curPart = 0;
    g_aec.blockCount = 0;
    g_aec.leakEst = 0.30f;
    g_aec.prevClean16 = 0.0f;
}

void ResetTransient() {
    g_aec.refRead.store(g_aec.refWrite.load(std::memory_order_acquire), std::memory_order_release);
    std::memset(g_aec.refOverlap, 0, sizeof(g_aec.refOverlap));
    std::memset(g_aec.resPrevErr, 0, sizeof(g_aec.resPrevErr));
    std::memset(g_aec.resOutOverlap, 0, sizeof(g_aec.resOutOverlap));
    for (int k = 0; k < kBins; ++k) {
        g_aec.resGainSmooth[k] = 1.0f;
    }
    g_aec.prevClean16 = 0.0f;
}

void FeedSpeakerStereo44k(const int16_t *stereoPcm, int frames) {
    if (!stereoPcm || frames <= 0) return;
    g_aec.hasHardwareSpeakerRef.store(true, std::memory_order_relaxed);

    // Exact 44100 Hz -> 16000 Hz linear resampler (step = 2.75625)
    constexpr double kStep = 44100.0 / 16000.0;
    double phase = g_aec.resampPhase44k;
    float prev = g_aec.prevMono44k;

    for (int i = 0; i < frames; ++i) {
        float cur = 0.5f * ((float)stereoPcm[i * 2] + (float)stereoPcm[i * 2 + 1]);
        while (phase < 1.0) {
            float sample = prev + (cur - prev) * (float)phase;
            g_aec.PushRef16k(sample);
            phase += kStep;
        }
        phase -= 1.0;
        prev = cur;
    }

    g_aec.resampPhase44k = phase;
    g_aec.prevMono44k = prev;
}

void FeedSpeakerMono16k(const float *mono16k, int samples) {
    if (!mono16k || samples <= 0) return;
    g_aec.hasHardwareSpeakerRef.store(true, std::memory_order_relaxed);
    for (int i = 0; i < samples; ++i) {
        g_aec.PushRef16k(mono16k[i]);
    }
}

bool HasHardwareSpeakerRef() {
    return g_aec.hasHardwareSpeakerRef.load(std::memory_order_relaxed);
}

void FeedFarEndMono48k(const int16_t *monoPcm, int samples, float gain) {
    if (!monoPcm || samples < 3 || gain <= 0.005f) return;
    // When Android OpenSL speaker mix or Windows WASAPI loopback is active, it already
    // supplies the exact combined speaker output (SFX + all voices).
    if (g_aec.hasHardwareSpeakerRef.load(std::memory_order_relaxed)) return;

    // Exact 48000 Hz -> 16000 Hz 3:1 boxcar downsample (scaled by AL_GAIN * 0.5 listener gain)
    const float scale = (gain * 0.5f) / 3.0f;
    const int n16 = samples / 3;
    for (int i = 0; i < n16; ++i) {
        float s = ((float)monoPcm[i * 3] + (float)monoPcm[i * 3 + 1] + (float)monoPcm[i * 3 + 2]) * scale;
        g_aec.PushRef16k(s);
    }
}

void ProcessMicFrame48k(int16_t *micPcm48k, int samples48k) {
    if (!micPcm48k || samples48k < 3) return;
    const int n16 = samples48k / 3;
    if (n16 <= 0) return;

    // Stack buffers for 100 ms (1600 samples @ 16 kHz = 25 exact 64-sample blocks)
    constexpr int kMaxChunk16 = 1600;
    float mic16[kMaxChunk16];
    float ref16[kMaxChunk16];
    float clean16[kMaxChunk16];

    // If no reference audio is available at all, leave mic untouched and keep state clean
    if (g_aec.RefAvail() == 0) {
        return;
    }

    int offset16 = 0;
    while (offset16 < n16) {
        int chunk16 = std::min(kMaxChunk16, n16 - offset16);

        // Downsample 48 kHz -> 16 kHz (3:1 anti-aliased average)
        for (int i = 0; i < chunk16; ++i) {
            int base = (offset16 + i) * 3;
            mic16[i] = ((float)micPcm48k[base] + (float)micPcm48k[base + 1] + (float)micPcm48k[base + 2]) * (1.0f / 3.0f);
        }

        g_aec.PopRef16k(ref16, chunk16);

        // Process in exact 64-sample PBFDAF blocks (zero padding for 4800-sample / 100 ms frames)
        int pos = 0;
        while (pos + kBlock <= chunk16) {
            g_aec.ProcessBlock128(mic16 + pos, ref16 + pos, clean16 + pos);
            pos += kBlock;
        }
        if (pos < chunk16) {
            float micPad[kBlock] = {};
            float refPad[kBlock] = {};
            float cleanPad[kBlock] = {};
            int rem = chunk16 - pos;
            std::memcpy(micPad, mic16 + pos, sizeof(float) * rem);
            std::memcpy(refPad, ref16 + pos, sizeof(float) * rem);
            g_aec.ProcessBlock128(micPad, refPad, cleanPad);
            std::memcpy(clean16 + pos, cleanPad, sizeof(float) * rem);
        }

        // Upsample echo-cancelled 16 kHz wideband voice cleanly back to 48 kHz (zero phase mismatch)
        float prevOut = g_aec.prevClean16;
        for (int i = 0; i < chunk16; ++i) {
            float curOut = clean16[i];
            int base = (offset16 + i) * 3;
            micPcm48k[base]     = (int16_t)ClampSample(prevOut + (curOut - prevOut) * (1.0f / 3.0f));
            micPcm48k[base + 1] = (int16_t)ClampSample(prevOut + (curOut - prevOut) * (2.0f / 3.0f));
            micPcm48k[base + 2] = (int16_t)ClampSample(curOut);
            prevOut = curOut;
        }
        g_aec.prevClean16 = prevOut;

        offset16 += chunk16;
    }
}

} // namespace VoiceAec
