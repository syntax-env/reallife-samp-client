#pragma once

#include <stdint.h>

// Cross-platform Partitioned Block Frequency-Domain Adaptive Filter (PBFDAF)
// Acoustic Echo Canceller (AEC) + Residual Echo Suppressor (RES).
// - 16 kHz wideband internal processing (128-sample / 8 ms blocks, 20 partitions = 160 ms echo tail)
// - Lock-free SPSC speaker reference ring buffer (safe to call from real-time OpenSL/OpenAL threads)
// - Double-Talk Detector (DTD) freezes/slows filter adaptation when both players speak simultaneously
// - 100% platform-independent C++ (Windows, Android, iOS) with zero external dependencies.

namespace VoiceAec {

// Reset adaptive filter weights and ring buffers (call on connect/disconnect or mic restart).
void Reset();

// Push stereo speaker PCM from Android OpenSL ES mixer (44.1 kHz stereo int16).
// Lock-free: safe to call directly from the real-time audio callback thread.
void FeedSpeakerStereo44k(const int16_t *stereoPcm, int frames);

// Push mono far-end voice PCM (48 kHz mono int16, already scaled or with gain applied).
// Used on platforms without a raw speaker-mix hook (Windows/iOS). Lock-free.
void FeedFarEndMono48k(const int16_t *monoPcm, int samples, float gain);

// Cancel acoustic echo in-place on a 48 kHz mono mic capture frame (e.g. 4800 samples = 100 ms).
// Call on the voice processing thread before mic gate/AGC and Opus encoding.
void ProcessMicFrame48k(int16_t *micPcm48k, int samples48k);

} // namespace VoiceAec
