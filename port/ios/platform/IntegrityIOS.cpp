// iOS runtime anti-injection & Mach-O integrity scanner.
// Detects sideloaded/jailbreak dylib tweaks (CCPS, ElleKit, Substrate, Substitute,
// Frida, iGameGod, H5GG, etc.) via:
//   1. Strict allowlist over _dyld_image_count() / _dyld_get_image_name()
//   2. Mach-O LC_LOAD_DYLIB / LC_LOAD_WEAK_DYLIB inspection on main binary
//   3. DYLD_INSERT_LIBRARIES environment check

#include "reallife/ClientIntegrity.h"

#include <cstdlib>
#include <cstring>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>

namespace samp {

namespace {

const char *const kKnownCheatSubstrings[] = {
    "ccps",
    "substrate",
    "substitute",
    "ellekit",
    "tweakinject",
    "libhooker",
    "frida",
    "igamegod",
    "h5gg",
    "dlgmemor",
    "modmenu",
    "sampcheat",
    "aimbot",
    "wallhack",
    "speedhack",
    "shadow.dylib",
    "choicy",
    "fishhook",
    "dobby",
    "cycript",
    "libreveal",
    nullptr
};

bool StartsWith(const char *str, const char *prefix) {
    if (!str || !prefix) return false;
    return strncmp(str, prefix, strlen(prefix)) == 0;
}

bool MatchesKnownCheat(const char *path) {
    for (int i = 0; kKnownCheatSubstrings[i] != nullptr; ++i) {
        if (integrity::ContainsIgnoreCase(path, kKnownCheatSubstrings[i])) {
            return true;
        }
    }
    return false;
}

bool IsAllowedSystemImage(const char *path) {
    // Apple system frameworks under /System/Library/ and Cryptexes are read-only OS images.
    if (StartsWith(path, "/System/Library/")) return true;
    if (StartsWith(path, "/private/preboot/Cryptexes/OS/System/Library/")) return true;
    if (StartsWith(path, "/private/preboot/Cryptexes/OS/usr/lib/")) return true;
    if (StartsWith(path, "/Developer/")) return true;
    if (StartsWith(path, "/Library/Developer/")) return true;

    // Under /usr/lib/, allow Apple system dylibs but still reject injected hook frameworks.
    if (StartsWith(path, "/usr/lib/")) {
        return !MatchesKnownCheat(path);
    }
    return false;
}

bool IsAllowedBundleImage(const char *path, const char *appDir, size_t appDirLen) {
    if (!appDir || appDirLen == 0) return false;
    if (strncmp(path, appDir, appDirLen) != 0) return false;

    const char *rel = path + appDirLen;
    // Allow our own embedded Flutter / Swift runtime frameworks only.
    // Any injected .dylib inside .app/ or .app/Frameworks/ (e.g. CCPS.dylib) is rejected.
    if (StartsWith(rel, "Frameworks/Flutter.framework/")) return true;
    if (StartsWith(rel, "Frameworks/App.framework/")) return true;
    if (StartsWith(rel, "Frameworks/libswift")) return true;
    return false;
}

void RecordFinding(IntegrityReport &out, uint32_t flag, const char *path) {
    out.flags |= flag;
    if (out.detail[0] == '\0' && path && path[0]) {
        integrity::SanitizeDetail(integrity::BaseName(path), out.detail, sizeof(out.detail));
    }
}

void ScanMainMachOLoadCommands(IntegrityReport &out) {
    const struct mach_header *hdr = _dyld_get_image_header(0);
    if (!hdr) return;

    const uint8_t *cmdPtr = nullptr;
    uint32_t ncmds = 0;
    if (hdr->magic == MH_MAGIC_64) {
        const auto *hdr64 = reinterpret_cast<const struct mach_header_64 *>(hdr);
        ncmds = hdr64->ncmds;
        cmdPtr = reinterpret_cast<const uint8_t *>(hdr64) + sizeof(struct mach_header_64);
    } else if (hdr->magic == MH_MAGIC) {
        ncmds = hdr->ncmds;
        cmdPtr = reinterpret_cast<const uint8_t *>(hdr) + sizeof(struct mach_header);
    } else {
        return;
    }

    for (uint32_t i = 0; i < ncmds; ++i) {
        const auto *lc = reinterpret_cast<const struct load_command *>(cmdPtr);
        if (lc->cmdsize < sizeof(struct load_command)) break;

        if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB ||
            lc->cmd == LC_REEXPORT_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
            const auto *dc = reinterpret_cast<const struct dylib_command *>(cmdPtr);
            if (dc->dylib.name.offset < lc->cmdsize) {
                const char *dylibPath = reinterpret_cast<const char *>(cmdPtr) + dc->dylib.name.offset;
                bool allowed =
                    StartsWith(dylibPath, "/System/Library/") ||
                    StartsWith(dylibPath, "/usr/lib/") ||
                    StartsWith(dylibPath, "@rpath/Flutter.framework/") ||
                    StartsWith(dylibPath, "@rpath/App.framework/") ||
                    StartsWith(dylibPath, "@rpath/libswift");

                if (!allowed || MatchesKnownCheat(dylibPath)) {
                    RecordFinding(out, IC_MACHO_LOAD_CMD, dylibPath);
                    if (MatchesKnownCheat(dylibPath)) {
                        RecordFinding(out, IC_KNOWN_CHEAT_MODULE, dylibPath);
                    }
                }
            }
        }
        cmdPtr += lc->cmdsize;
    }
}

} // namespace

void PlatformIntegrityScan(IntegrityReport &outReport) {
    outReport = IntegrityReport{};

    // 1. Environment injection check
    const char *dyldInsert = getenv("DYLD_INSERT_LIBRARIES");
    if (dyldInsert && dyldInsert[0] != '\0') {
        RecordFinding(outReport, IC_ENV_INJECTION, dyldInsert);
    }

    // 2. Mach-O LC_LOAD_DYLIB check (catches optool / insert_dylib / ESign dylib injection)
    ScanMainMachOLoadCommands(outReport);

    // 3. Strict allowlist over all loaded dyld images
    uint32_t count = _dyld_image_count();
    outReport.moduleCount = count;

    // Determine our own .app/ directory prefix from image 0
    char appDir[512] = "";
    size_t appDirLen = 0;
    if (count > 0) {
        const char *mainPath = _dyld_get_image_name(0);
        if (mainPath) {
            const char *lastSlash = strrchr(mainPath, '/');
            if (lastSlash) {
                appDirLen = static_cast<size_t>((lastSlash - mainPath) + 1);
                if (appDirLen < sizeof(appDir)) {
                    memcpy(appDir, mainPath, appDirLen);
                    appDir[appDirLen] = '\0';
                } else {
                    appDirLen = 0;
                }
            }
        }
    }

    for (uint32_t i = 1; i < count; ++i) {
        const char *imgPath = _dyld_get_image_name(i);
        if (!imgPath || !imgPath[0]) continue;

        if (IsAllowedSystemImage(imgPath)) continue;
        if (IsAllowedBundleImage(imgPath, appDir, appDirLen)) continue;

        if (MatchesKnownCheat(imgPath)) {
            RecordFinding(outReport, IC_KNOWN_CHEAT_MODULE | IC_INJECTED_MODULE, imgPath);
            continue;
        }

        // Any other loaded dylib/framework is unauthorized injection (catches renamed CCPS/tweaks)
        RecordFinding(outReport, IC_INJECTED_MODULE, imgPath);
    }
}

} // namespace samp
