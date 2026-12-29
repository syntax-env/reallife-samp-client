#pragma once

#include <cstddef>
#include <cstdint>

namespace samp {

enum IntegrityFlags : uint32_t {
    IC_OK                 = 0u,
    IC_INJECTED_MODULE    = 1u << 0, // Unexpected .dylib / .so / .asi / .sf loaded in process
    IC_KNOWN_CHEAT_MODULE = 1u << 1, // Known cheat/hook module name (CCPS, Frida, Substrate, S0beit, CLEO, etc.)
    IC_ENV_INJECTION      = 1u << 2, // DYLD_INSERT_LIBRARIES / LD_PRELOAD set
    IC_MACHO_LOAD_CMD     = 1u << 3, // Injected LC_LOAD_DYLIB / LC_LOAD_WEAK_DYLIB in main binary (iOS)
    IC_BUNDLE_TAMPERED    = 1u << 4, // Main executable / bundle tampering
};

// Critical flags that indicate active cheat/tweak injection (triggers auth rejection & server report)
constexpr uint32_t kIntegrityCriticalMask =
    IC_INJECTED_MODULE | IC_KNOWN_CHEAT_MODULE | IC_ENV_INJECTION | IC_MACHO_LOAD_CMD | IC_BUNDLE_TAMPERED;

struct IntegrityReport {
    uint32_t flags = 0;
    uint32_t moduleCount = 0;
    char detail[48] = ""; // Sanitized basename of first offending module (e.g. "CCPS.dylib")
};

// Platform-specific scan implemented in:
//   port/ios/platform/IntegrityIOS.cpp
//   port/android/IntegrityAndroid.cpp
//   port/windows/platform/IntegrityWin.cpp
void PlatformIntegrityScan(IntegrityReport &outReport);

// Cross-platform helpers (in port/samp/reallife/ClientIntegrity.cpp)
namespace integrity {

// Starts the low-priority background integrity scanner thread (idempotent, non-blocking).
// Scans immediately on startup and then periodically in the background without ever
// blocking the main game/render thread.
void StartBackgroundScanner();

// Stops the background scanner cleanly on game shutdown.
void StopBackgroundScanner();

// Non-blocking: copies the latest cached IntegrityReport from the background scanner.
// Safe to call from OnGameProcess / packet handlers at 0ms cost.
IntegrityReport GetCachedReport();

// Non-blocking fast check: returns true if any critical tamper/injection flag is set.
bool IsTampered();

// Deobfuscates the Packet 251 client auth secret into outBuf (must be >= 40 bytes).
// Caller must wipe outBuf with SecureZero() immediately after hashing.
void GetAuthSecret(char *outBuf, size_t outSize);

// Constant-time-style volatile memory wipe so secrets don't linger on stack.
void SecureZero(void *ptr, size_t len);

// Sanitizes a module basename into safe alphanumeric/._- ASCII for server reporting.
void SanitizeDetail(const char *src, char *dst, size_t dstSize);

// Case-insensitive substring helper (ASCII).
bool ContainsIgnoreCase(const char *haystack, const char *needle);

// Returns pointer to basename after last '/' or '\\'.
const char *BaseName(const char *path);

} // namespace integrity
} // namespace samp
