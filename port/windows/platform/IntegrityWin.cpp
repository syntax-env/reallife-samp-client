// Windows runtime anti-injection scanner.
// Uses lightweight K32EnumProcessModules (avoids CreateToolhelp32Snapshot heap/loader stalls)
// to detect unauthorized SA-MP/GTA:SA cheats (S0beit, CLEO, MoonLoader, SAMPFUNCS, .asi/.sf, etc.).

#include "reallife/ClientIntegrity.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>

#include <cstring>

namespace samp {

namespace {

const char *const kKnownCheatSubstrings[] = {
    "mod_sa",
    "s0beit",
    "sobeit",
    "cleo",
    "moonloader",
    "sampfuncs",
    "ultrawh",
    "aimbot",
    "wallhack",
    "silentaim",
    "airbreak",
    "ccps",
    "cheatengine",
    "speedhack",
    "vehdebug",
    "frida",
    "samp_cheat",
    "renko",
    "op_hax",
    "rampage",
    "extremecheats",
    nullptr
};

bool EndsWithIgnoreCase(const char *str, const char *suffix) {
    if (!str || !suffix) return false;
    size_t sLen = strlen(str);
    size_t sufLen = strlen(suffix);
    if (sLen < sufLen) return false;
    return integrity::ContainsIgnoreCase(str + (sLen - sufLen), suffix);
}

void RecordFinding(IntegrityReport &out, uint32_t flag, const char *name) {
    out.flags |= flag;
    if (out.detail[0] == '\0' && name && name[0]) {
        integrity::SanitizeDetail(integrity::BaseName(name), out.detail, sizeof(out.detail));
    }
}

} // namespace

void PlatformIntegrityScan(IntegrityReport &outReport) {
    outReport = IntegrityReport{};

    HMODULE mods[512];
    DWORD needed = 0;
    HANDLE proc = GetCurrentProcess();
    if (!K32EnumProcessModules(proc, mods, sizeof(mods), &needed)) {
        return;
    }

    DWORD count = needed / sizeof(HMODULE);
    if (count > 512) count = 512;
    outReport.moduleCount = static_cast<uint32_t>(count);

    for (DWORD i = 0; i < count; ++i) {
        char modPath[512] = "";
        DWORD len = GetModuleFileNameA(mods[i], modPath, sizeof(modPath) - 1);
        if (len == 0) continue;
        modPath[len] = '\0';

        const char *modName = integrity::BaseName(modPath);

        // Hookless client never loads .asi or .sf plugins
        if (EndsWithIgnoreCase(modName, ".asi") || EndsWithIgnoreCase(modName, ".sf")) {
            RecordFinding(outReport, IC_INJECTED_MODULE, modName);
        }

        for (int k = 0; kKnownCheatSubstrings[k] != nullptr; ++k) {
            if (integrity::ContainsIgnoreCase(modName, kKnownCheatSubstrings[k])) {
                RecordFinding(outReport, IC_KNOWN_CHEAT_MODULE | IC_INJECTED_MODULE, modName);
                break;
            }
        }
    }
}

} // namespace samp
