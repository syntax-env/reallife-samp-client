#pragma once

// Hookless SA-MP 0.3.7 client core built directly on top of the decompiled
// GTA:SA engine via SampEngineHooks (no inline hooks, no hardcoded offsets).

#include <stdint.h>

namespace samp {

void RegisterClientHooks();
void OnRawKey(int vkCode, bool pressed);
uint16_t GetLocalPlayerId();
uint8_t GetLocalPlayerTeam();
void SetLocalPlayerTeam(uint8_t team);

}  // namespace samp
