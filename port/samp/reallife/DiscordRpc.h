#pragma once

#include <stdint.h>

// Platform-independent Discord Rich Presence (RPC) interface.
// Implemented natively on Windows via Discord's \\.\pipe\discord-ipc-0..9 named pipe
// (zero external SDK or extra DLLs); no-op stub on Android/iOS.

namespace DiscordRpc {

void Init(const char *appId);
void Update(bool connected, bool spawned, const char *playerName,
            uint16_t playerId, const char *serverName, int onlinePlayers);
void Shutdown();

} // namespace DiscordRpc
