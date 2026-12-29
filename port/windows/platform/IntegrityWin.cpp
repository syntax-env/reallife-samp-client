// Windows runtime anti-injection scanner.
// Scans loaded modules via Toolhelp32 for unauthorized SA-MP/GTA:SA cheats
// (S0beit, CLEO, MoonLoader, SAMPFUNCS, .asi/.sf plugins, Frida, Cheat Engine, etc.).

#include "reallife/ClientIntegrity.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>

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

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) return;

    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    uint32_t modCount = 0;

    if (Module32FirstW(snap, &me)) {
        do {
            modCount++;
            char modName[260] = "";
            WideCharToMultiByte(CP_UTF8, 0, me.szModule, -1, modName, sizeof(modName), nullptr, nullptr);

            // Hookless client never loads .asi or .sf plugins
            if (EndsWithIgnoreCase(modName, ".asi") || EndsWithIgnoreCase(modName, ".sf")) {
                RecordFinding(outReport, IC_INJECTED_MODULE, modName);
            }

            for (int i = 0; kKnownCheatSubstrings[i] != nullptr; ++i) {
                if (integrity::ContainsIgnoreCase(modName, kKnownCheatSubstrings[i])) {
                    RecordFinding(outReport, IC_KNOWN_CHEAT_MODULE | IC_INJECTED_MODULE, modName);
                    break;
                }
            }
        } while (Module32NextW(snap, &me));
    }

    CloseHandle(snap);
    outReport.moduleCount = modCount;
}

} // namespace samp
