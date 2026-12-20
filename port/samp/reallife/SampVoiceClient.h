#pragma once

#include <stdint.h>

// Cross-platform SampVoice v3.1 client (CyberMor/sampvoice wire-compatible):
// - RakNet Packet 222 control channel
// - 48 kHz mono Opus UDP voice packets with CRC32C header
// - OpenAL streaming playback & OpenAL capture mic (Windows + Android)

namespace SampVoiceClient {

using SendControlFn = void (*)(uint16_t packetType, const void *data, uint16_t len);

void SetSendControlCallback(SendControlFn fn);
void OnConnect(const char *host, uint16_t gamePort);
void OnDisconnect();
void OnControlPacket(const uint8_t *payload, uint32_t length);

void UpdateListener(float x, float y, float z);
void SetTalking(bool talking);
bool IsTalking();
bool IsConnected();
bool IsServerMuted();

} // namespace SampVoiceClient
