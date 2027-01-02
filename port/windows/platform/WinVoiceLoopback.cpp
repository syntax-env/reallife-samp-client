// Native Windows WASAPI Loopback Speaker Reference Capture for Full-Duplex Voice AEC.
// Captures the exact live speaker output (incoming SA-MP voices + GTA:SA SFX) at ~10 ms
// latency, downsamples to 16 kHz mono, and feeds VoiceAec::FeedSpeakerMono16k() so
// laptop/desktop speakers cancel echo cleanly even when both players talk at the same time.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <vector>

#include "reallife/VoiceAec.h"

extern "C" void SampVoice_OnWinSpeakerRms(float rms);

namespace {

// Explicit GUIDs so MinGW/CLANG64 links cleanly with only ole32 (zero extra uuid lib issues)
static const CLSID kClsidMMDeviceEnumerator = {
    0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}
};
static const IID kIidIMMDeviceEnumerator = {
    0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}
};
static const IID kIidIAudioClient = {
    0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}
};
static const IID kIidIAudioCaptureClient = {
    0xC8ADBD64, 0xE71E, 0x48A0, {0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17}
};
static const GUID kSubFormatIeeeFloat = {
    0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}
};
static const GUID kSubFormatPcm = {
    0x00000001, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}
};

std::atomic<bool> g_loopRunning{false};
std::thread g_loopThread;

static bool IsFloatFormat(const WAVEFORMATEX *wf) {
    if (!wf) return false;
    if (wf->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) return true;
    if (wf->wFormatTag == WAVE_FORMAT_EXTENSIBLE && wf->cbSize >= 22) {
        const auto *wfe = reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(wf);
        return memcmp(&wfe->SubFormat, &kSubFormatIeeeFloat, sizeof(GUID)) == 0;
    }
    return false;
}

static bool IsPcm16Format(const WAVEFORMATEX *wf) {
    if (!wf || wf->wBitsPerSample != 16) return false;
    if (wf->wFormatTag == WAVE_FORMAT_PCM) return true;
    if (wf->wFormatTag == WAVE_FORMAT_EXTENSIBLE && wf->cbSize >= 22) {
        const auto *wfe = reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(wf);
        return memcmp(&wfe->SubFormat, &kSubFormatPcm, sizeof(GUID)) == 0;
    }
    return false;
}

static void LoopbackThreadMain() {
    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool comOwned = (hrCom == S_OK || hrCom == S_FALSE);

    std::vector<float> out16k;
    out16k.reserve(2048);

    while (g_loopRunning.load(std::memory_order_acquire)) {
        IMMDeviceEnumerator *enumerator = nullptr;
        IMMDevice *device = nullptr;
        IAudioClient *audioClient = nullptr;
        IAudioCaptureClient *captureClient = nullptr;
        WAVEFORMATEX *mixFmt = nullptr;

        HRESULT hr = CoCreateInstance(kClsidMMDeviceEnumerator, nullptr, CLSCTX_ALL,
                                      kIidIMMDeviceEnumerator, reinterpret_cast<void **>(&enumerator));
        if (FAILED(hr) || !enumerator) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
            continue;
        }

        hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
        if (SUCCEEDED(hr) && device) {
            hr = device->Activate(kIidIAudioClient, CLSCTX_ALL, nullptr, reinterpret_cast<void **>(&audioClient));
        }
        if (SUCCEEDED(hr) && audioClient) {
            hr = audioClient->GetMixFormat(&mixFmt);
        }
        if (SUCCEEDED(hr) && mixFmt) {
            // 40 ms shared-mode loopback buffer (400000 * 100ns units)
            hr = audioClient->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                         AUDCLNT_STREAMFLAGS_LOOPBACK,
                                         400000, 0, mixFmt, nullptr);
        }
        if (SUCCEEDED(hr) && audioClient) {
            hr = audioClient->GetService(kIidIAudioCaptureClient, reinterpret_cast<void **>(&captureClient));
        }
        if (SUCCEEDED(hr) && audioClient && captureClient && mixFmt) {
            hr = audioClient->Start();
        }

        if (SUCCEEDED(hr) && audioClient && captureClient && mixFmt) {
            const uint32_t sampleRate = mixFmt->nSamplesPerSec;
            const uint16_t channels = mixFmt->nChannels;
            const bool isFloat = IsFloatFormat(mixFmt);
            const bool isPcm16 = IsPcm16Format(mixFmt);

            printf("[GTASASampVoice][Win] WASAPI speaker loopback started (%u Hz, %u ch, %s)\n",
                   (unsigned)sampleRate, (unsigned)channels,
                   isFloat ? "float32" : (isPcm16 ? "pcm16" : "unsupported"));

            if ((isFloat || isPcm16) && sampleRate >= 16000 && channels >= 1) {
                const double step = (double)sampleRate / 16000.0;
                double phase = 0.0;
                float prevMono = 0.0f;

                while (g_loopRunning.load(std::memory_order_acquire)) {
                    UINT32 packetFrames = 0;
                    hr = captureClient->GetNextPacketSize(&packetFrames);
                    if (FAILED(hr)) {
                        // Device changed (e.g. headphones plugged/unplugged) — re-open cleanly
                        VoiceAec::Reset();
                        break;
                    }

                    if (packetFrames == 0) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(5));
                        continue;
                    }

                    while (packetFrames > 0 && g_loopRunning.load(std::memory_order_acquire)) {
                        BYTE *data = nullptr;
                        UINT32 numFrames = 0;
                        DWORD flags = 0;
                        hr = captureClient->GetBuffer(&data, &numFrames, &flags, nullptr, nullptr);
                        if (FAILED(hr)) break;

                        out16k.clear();
                        double sumSq = 0.0;
                        const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || !data;

                        for (UINT32 f = 0; f < numFrames; ++f) {
                            float mono = 0.0f;
                            if (!silent) {
                                if (isFloat) {
                                    const float *pf = reinterpret_cast<const float *>(data) + (size_t)f * channels;
                                    float acc = 0.0f;
                                    for (uint16_t c = 0; c < channels; ++c) acc += pf[c];
                                    mono = (acc / (float)channels) * 32767.0f;
                                } else {
                                    const int16_t *pi = reinterpret_cast<const int16_t *>(data) + (size_t)f * channels;
                                    float acc = 0.0f;
                                    for (uint16_t c = 0; c < channels; ++c) acc += (float)pi[c];
                                    mono = acc / (float)channels;
                                }
                            }
                            sumSq += (double)mono * (double)mono;

                            while (phase < 1.0) {
                                float s = prevMono + (mono - prevMono) * (float)phase;
                                out16k.push_back(s);
                                phase += step;
                            }
                            phase -= 1.0;
                            prevMono = mono;
                        }

                        captureClient->ReleaseBuffer(numFrames);

                        if (!out16k.empty()) {
                            VoiceAec::FeedSpeakerMono16k(out16k.data(), (int)out16k.size());
                        }
                        if (numFrames > 0) {
                            float rms = (float)sqrt(sumSq / (double)numFrames);
                            SampVoice_OnWinSpeakerRms(rms);
                        }

                        hr = captureClient->GetNextPacketSize(&packetFrames);
                        if (FAILED(hr)) break;
                    }
                    if (FAILED(hr)) {
                        VoiceAec::Reset();
                        break;
                    }
                }
            }
            audioClient->Stop();
        }

        if (mixFmt) CoTaskMemFree(mixFmt);
        if (captureClient) captureClient->Release();
        if (audioClient) audioClient->Release();
        if (device) device->Release();
        if (enumerator) enumerator->Release();

        if (g_loopRunning.load(std::memory_order_acquire)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }

    if (comOwned) CoUninitialize();
}

} // namespace

extern "C" {

void WinVoice_StartLoopback() {
    bool expected = false;
    if (!g_loopRunning.compare_exchange_strong(expected, true)) return;
    g_loopThread = std::thread(LoopbackThreadMain);
}

void WinVoice_StopLoopback() {
    if (!g_loopRunning.exchange(false)) return;
    if (g_loopThread.joinable()) {
        g_loopThread.join();
    }
}

} // extern "C"
