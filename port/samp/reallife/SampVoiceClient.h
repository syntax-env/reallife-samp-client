#pragma once

#include <stdint.h>

// Cross-platform SampVoice v3.1 client (CyberMor/sampvoice wire-compatible):
// - RakNet Packet 222 control channel
// - 48 kHz mono Opus UDP voice packets with CRC32C header
// - OpenAL streaming playback with jitter pre-buffering, Opus FEC/PLC, and proximity attenuation
// - Cross-platform mic capture (OpenAL capture on Windows/iOS, OpenSL ES on Android) with AGC

namespace SampVoiceClient {

enum class EntityType : uint8_t {
    Player = 0,
    Vehicle = 1,
    Object = 2,
};

using SendControlFn = void (*)(uint16_t packetType, const void *data, uint16_t len);
using EntityPosFn = bool (*)(EntityType type, uint32_t entityId, float &outX, float &outY, float &outZ);

void SetSendControlCallback(SendControlFn fn);
void SetEntityPosCallback(EntityPosFn fn);
void OnConnect(const char *host, uint16_t gamePort);
void OnDisconnect();
void OnControlPacket(const uint8_t *payload, uint32_t length);

void UpdateListener(float x, float y, float z);
void SetLocalPlayerId(uint16_t playerId);
void SetTalking(bool talking);
bool IsTalking();
bool IsConnected();
bool IsServerMuted();

// Lock-free real-time voice loudness [0.0..1.0] for jaw lip-sync & HUD meter (safe on render thread)
float GetLocalVoiceLevel();
float GetRemoteVoiceLevel(uint16_t playerId);
// Returns true if the 3D ground voice-range ring should be drawn (with radius in meters and alpha [0..1])
bool GetLocalVoiceRange(float &outRadius, float &outAlpha);
// Notify client that the server changed the local player's voice distance (flashes 3D range ring for ~1.8s)
void NotifyLocalVoiceRange(float distanceMeters);

} // namespace SampVoiceClient

extern "C" {
// Returns [0.20..1.0] smooth game-audio ducking multiplier (1.0 on PC, ducks on mobile while talking)
float SampVoice_GetGameAudioDuckFactor();
// Lock-free speaker output reference hook called from Android OpenSL ES mixer callback
void SampVoice_OnAndroidSpeakerMix(const short *stereoPcm, int frames);
}
