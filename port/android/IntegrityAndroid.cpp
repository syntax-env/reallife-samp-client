// Android runtime anti-injection scanner.
// Scans /proc/self/maps and LD_PRELOAD for injected cheat/hook libraries
// (Frida, GameGuardian, CLEO, MonetLoader, AML, CCPS, Xposed/LSPosed, /data/local/tmp/*.so).

#include "reallife/ClientIntegrity.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace samp {

namespace {

const char *const kKnownCheatSubstrings[] = {
    "frida",
    "gadget",
    "gum-js-loop",
    "gameguardian",
    "gg_daemon",
    "libcleo",
    "cleo_mod",
    "monetloader",
    "moonloader",
    "libaml",
    "ccps",
    "sampcheat",
    "modmenu",
    "speedhack",
    "libsubstrate",
    "libxposed",
    "lsposed",
    "edxposed",
    "libshadowhook",
    "libinlinehook",
    "libdobby",
    "libsandhook",
    "libpine",
    nullptr
};

bool StartsWith(const char *str, const char *prefix) {
    if (!str || !prefix) return false;
    return strncmp(str, prefix, strlen(prefix)) == 0;
}

void RecordFinding(IntegrityReport &out, uint32_t flag, const char *path) {
    out.flags |= flag;
    if (out.detail[0] == '\0' && path && path[0]) {
        integrity::SanitizeDetail(integrity::BaseName(path), out.detail, sizeof(out.detail));
    }
}

} // namespace

void PlatformIntegrityScan(IntegrityReport &outReport) {
    outReport = IntegrityReport{};

    // 1. LD_PRELOAD check
    const char *ldPreload = getenv("LD_PRELOAD");
    if (ldPreload && ldPreload[0] != '\0') {
        RecordFinding(outReport, IC_ENV_INJECTION, ldPreload);
    }

    // 2. Scan /proc/self/maps for mapped shared objects
    FILE *fp = fopen("/proc/self/maps", "r");
    if (!fp) return;

    char line[1024];
    uint32_t soCount = 0;
    while (fgets(line, sizeof(line), fp)) {
        // Strip newline
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }

        // Find path column (starts with '/')
        const char *path = strchr(line, '/');
        if (!path) continue;

        bool isSharedObj = integrity::ContainsIgnoreCase(path, ".so");
        if (isSharedObj) {
            soCount++;
        }

        // Check known cheat/hook substrings
        for (int i = 0; kKnownCheatSubstrings[i] != nullptr; ++i) {
            if (integrity::ContainsIgnoreCase(path, kKnownCheatSubstrings[i])) {
                RecordFinding(outReport, IC_KNOWN_CHEAT_MODULE | IC_INJECTED_MODULE, path);
                break;
            }
        }

        // Legitimate Android apps never load .so libraries from writable tmp/sdcard paths
        if (isSharedObj &&
            (StartsWith(path, "/data/local/tmp/") ||
             StartsWith(path, "/sdcard/") ||
             StartsWith(path, "/storage/emulated/"))) {
            RecordFinding(outReport, IC_INJECTED_MODULE, path);
        }
    }

    fclose(fp);
    outReport.moduleCount = soCount;
}

} // namespace samp
