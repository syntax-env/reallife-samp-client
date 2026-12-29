#include "reallife/ClientIntegrity.h"

#include <cctype>
#include <cstdio>
#include <cstring>

#if defined(__ANDROID__)
#include <android/log.h>
#define IC_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "SampClient", __VA_ARGS__)
#else
#define IC_LOGW(...) do { fprintf(stderr, "[SampClient] " __VA_ARGS__); fprintf(stderr, "\n"); } while (0)
#endif

namespace samp {
namespace integrity {

namespace {

IntegrityReport g_lastReport{};
bool g_hasScanned = false;

// Runtime-obfuscated encoding of the Packet 251 client auth secret.
// Decoded on the stack only for the microsecond SHA-256 runs, then wiped.
// Prevents trivial `strings` / Hopper / IDA extraction of the plaintext literal.
// Formula: enc[i] = plain[i] ^ (0x5A ^ ((i * 13 + 7) & 0xFF))
// Plain: "RL26_Clnt#7k2P9nX4vR6jT1yH8wZ3bM" (32 chars)
constexpr uint8_t kEncAuthSecret[32] = {
    0x0F, 0x02, 0x49, 0x42, 0x3E, 0x51, 0x63, 0x56,
    0x41, 0x05, 0xE4, 0xA7, 0xCB, 0xBA, 0xDE, 0xFE,
    0xD5, 0x8A, 0xDD, 0xF6, 0x67, 0x28, 0x2B, 0x59,
    0x1C, 0x5E, 0x3B, 0x4B, 0x73, 0xE9, 0xB5, 0x8D
};

} // namespace

void SecureZero(void *ptr, size_t len) {
    if (!ptr || len == 0) return;
    volatile uint8_t *p = reinterpret_cast<volatile uint8_t *>(ptr);
    while (len--) {
        *p++ = 0;
    }
}

void GetAuthSecret(char *outBuf, size_t outSize) {
    if (!outBuf || outSize == 0) return;
    const size_t n = sizeof(kEncAuthSecret);
    if (outSize <= n) {
        outBuf[0] = '\0';
        return;
    }
    for (size_t i = 0; i < n; ++i) {
        uint8_t mask = static_cast<uint8_t>(0x5Au ^ static_cast<uint8_t>((i * 13u + 7u) & 0xFFu));
        outBuf[i] = static_cast<char>(kEncAuthSecret[i] ^ mask);
    }
    outBuf[n] = '\0';
}

const char *BaseName(const char *path) {
    if (!path) return "";
    const char *last = path;
    for (const char *p = path; *p; ++p) {
        if (*p == '/' || *p == '\\') {
            last = p + 1;
        }
    }
    return last;
}

bool ContainsIgnoreCase(const char *haystack, const char *needle) {
    if (!haystack || !needle || !needle[0]) return false;
    size_t nLen = strlen(needle);
    for (const char *h = haystack; *h; ++h) {
        size_t i = 0;
        while (i < nLen && h[i] &&
               tolower(static_cast<unsigned char>(h[i])) ==
                   tolower(static_cast<unsigned char>(needle[i]))) {
            ++i;
        }
        if (i == nLen) return true;
    }
    return false;
}

void SanitizeDetail(const char *src, char *dst, size_t dstSize) {
    if (!dst || dstSize == 0) return;
    dst[0] = '\0';
    if (!src) return;
    size_t out = 0;
    for (const char *p = src; *p && out + 1 < dstSize; ++p) {
        unsigned char c = static_cast<unsigned char>(*p);
        if (isalnum(c) || c == '.' || c == '_' || c == '-') {
            dst[out++] = static_cast<char>(c);
        } else {
            dst[out++] = '_';
        }
    }
    dst[out] = '\0';
}

const IntegrityReport &RunScan() {
    IntegrityReport report{};
    PlatformIntegrityScan(report);
    g_lastReport = report;
    g_hasScanned = true;

    if (report.flags != IC_OK) {
        IC_LOGW("ClientIntegrity: TAMPER DETECTED flags=0x%08X modules=%u detail='%s'",
                (unsigned)report.flags, (unsigned)report.moduleCount, report.detail);
    }
    return g_lastReport;
}

const IntegrityReport &GetLastReport() {
    if (!g_hasScanned) {
        return RunScan();
    }
    return g_lastReport;
}

bool IsTampered() {
    const IntegrityReport &r = GetLastReport();
    return (r.flags & kIntegrityCriticalMask) != 0;
}

} // namespace integrity
} // namespace samp
