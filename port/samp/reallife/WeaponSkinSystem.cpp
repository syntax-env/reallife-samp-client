#include "WeaponSkinSystem.h"
#include "RealLifeProtocols.h"
#include "pools/SampWorldPools.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "Code/Core/World.h"
#include "Code/Core/fileMgr.h"
#include "Code/ModelInfo/ModelInfo.h"
#include "Code/Peds/Ped.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Renderer/Streaming.h"
#include "Code/RwStuff/handy.h"
#include "RWMBR/SDK/src/baimage.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/baraster.h"
#include "RWMBR/SDK/src/batextur.h"
#include "RWMBR/SDK/src/plcore/bamatrix.h"
#include "RWMBR/SDK/world/baclump.h"
#include "RWMBR/SDK/world/bageomet.h"
#include "RWMBR/SDK/world/bamateri.h"

namespace WeaponSkinSystem {
namespace {

struct PlayerWeaponSkins {
    bool hasAny = false;
    WeaponSkinEntry slots[kMaxWeaponId]{};
};

PlayerWeaponSkins g_localSkins{};
PlayerWeaponSkins g_remoteSkins[SampWorldPools::kMaxPlayers]{};

// Cached custom PNG textures (loaded from reallife/weaponskins/<name>.png)
std::unordered_map<std::string, RwTexture *> g_texCache;

// Cached cloned RpClump* instances for custom 3D model swaps (modelId -> RpClump*)
std::unordered_map<int32_t, RpClump *> g_clumpCache;

std::string SanitizeName(const char *raw) {
    if (!raw) return {};
    std::string out;
    for (const char *p = raw; *p && out.size() < 31; ++p) {
        unsigned char c = (unsigned char)*p;
        if (std::isalnum(c) || c == '_' || c == '-' || c == '.') {
            if (c == '.' && !out.empty() && out.back() == '.') continue;
            out.push_back((char)std::tolower(c));
        }
    }
    return out;
}

bool ReadWholeFile(const std::string &relPath, std::vector<uint8_t> &out) {
    CFileMgr::SetDir("");
    u_native fd = CFileMgr::OpenFile(relPath.c_str(), "rb");
    if (fd == 0) return false;
    int32 sz = CFileMgr::GetTotalSize(fd);
    if (sz <= 0 || sz > 4 * 1024 * 1024) {
        CFileMgr::CloseFile(fd);
        return false;
    }
    out.resize((size_t)sz);
    int32 got = CFileMgr::ReadBytes(fd, reinterpret_cast<char *>(out.data()), sz);
    CFileMgr::CloseFile(fd);
    return got == sz;
}

RwTexture *CreateRwTextureFromRgba(const uint8_t *rgba, int width, int height, const char *name) {
    if (!rgba || width <= 0 || height <= 0) return nullptr;
    auto toPotDown = [](int v) -> int {
        int p = 1;
        while ((p << 1) <= v && (p << 1) <= 512) p <<= 1;
        return p;
    };
    int potW = toPotDown(width);
    int potH = toPotDown(height);
    std::vector<uint8_t> resized;
    const uint8_t *src = rgba;
    if (potW != width || potH != height) {
        resized.resize((size_t)potW * (size_t)potH * 4u);
        for (int y = 0; y < potH; ++y) {
            int sy = std::min(height - 1, (y * height) / potH);
            const uint8_t *sRow = rgba + (size_t)sy * (size_t)width * 4u;
            uint8_t *dRow = resized.data() + (size_t)y * (size_t)potW * 4u;
            for (int x = 0; x < potW; ++x) {
                int sx = std::min(width - 1, (x * width) / potW);
                memcpy(dRow + (size_t)x * 4u, sRow + (size_t)sx * 4u, 4);
            }
        }
        src = resized.data();
        width = potW;
        height = potH;
    }

    RwImage *img = RwImageCreate(width, height, 32);
    if (!img) return nullptr;
    if (!RwImageAllocatePixels(img)) {
        RwImageDestroy(img);
        return nullptr;
    }
    for (int y = 0; y < height; ++y) {
        memcpy(img->cpPixels + y * img->stride, src + (size_t)y * (size_t)width * 4u, (size_t)width * 4u);
    }

    RwInt32 rwW = width, rwH = height, rwD = 32, rwFlags = 0;
    RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &rwW, &rwH, &rwD, &rwFlags);
    if (rwW != width || rwH != height) {
        RwImageDestroy(img);
        return nullptr;
    }
    RwRaster *raster = RwRasterCreate(rwW, rwH, rwD, rwFlags);
    if (!raster) {
        RwImageDestroy(img);
        return nullptr;
    }
    RwRasterSetFromImage(raster, img);
    RwImageDestroy(img);

    RwTexture *tex = RwTextureCreate(raster);
    if (!tex) {
        RwRasterDestroy(raster);
        return nullptr;
    }
    if (name && name[0]) RwTextureSetName(tex, name);
    tex->filterAddressing = 0x00001102u; // Linear + UV wrap
    return tex;
}

RwTexture *GetOrLoadSkinTexture(const char *rawName) {
    std::string key = SanitizeName(rawName);
    if (key.empty()) return nullptr;
    auto it = g_texCache.find(key);
    if (it != g_texCache.end()) return it->second;

    RwTexture *tex = nullptr;
    std::string fname = key;
    if (fname.size() < 4 || fname.substr(fname.size() - 4) != ".png") {
        fname += ".png";
    }
    std::vector<uint8_t> raw;
    if (ReadWholeFile("reallife/weaponskins/" + fname, raw)) {
        int w = 0, h = 0;
        std::vector<uint8_t> rgba;
        if (RealLifeProtocols::DecodePngRgba(raw.data(), raw.size(), w, h, rgba)) {
            tex = CreateRwTextureFromRgba(rgba.data(), w, h, key.c_str());
        }
    }
    g_texCache[key] = tex;
    return tex;
}

RpClump *GetOrCreateCustomWeaponClump(int32_t modelId) {
    if (modelId <= 0 || modelId >= 20000) return nullptr;
    auto it = g_clumpCache.find(modelId);
    if (it != g_clumpCache.end()) return it->second;

    CBaseModelInfo *mi = CModelInfo::GetModelInfo(modelId);
    if (!mi) return nullptr;
    if (!mi->GetRwObject()) {
        CStreaming::RequestModel(modelId, 0);
        return nullptr;
    }

    RwObject *inst = mi->CreateInstance();
    if (!inst) return nullptr;

    RpClump *clump = nullptr;
    if (RwObjectGetType(inst) == rpCLUMP) {
        clump = reinterpret_cast<RpClump *>(inst);
    } else if (RwObjectGetType(inst) == rpATOMIC) {
        // Wrap standalone RpAtomic weapon/object models in an RpClump so RpClumpRender works uniformly
        RpAtomic *atomic = reinterpret_cast<RpAtomic *>(inst);
        clump = RpClumpCreate();
        if (clump) {
            RwFrame *frame = RwFrameCreate();
            if (frame) {
                RpClumpSetFrame(clump, frame);
                RpAtomicSetFrame(atomic, frame);
                RpClumpAddAtomic(clump, atomic);
            } else {
                RpClumpDestroy(clump);
                RpAtomicDestroy(atomic);
                clump = nullptr;
            }
        } else {
            RpAtomicDestroy(atomic);
        }
    }

    if (clump) {
        g_clumpCache[modelId] = clump;
    }
    return clump;
}

// Temporary material override save/restore (so other peds holding the same weapon stay untouched)
struct SavedMaterialState {
    RpMaterial *mat = nullptr;
    RwRGBA origColor{};
    RwTexture *origTex = nullptr;
    RwSurfaceProperties origSurf{};
};

struct SavedGeometryState {
    RpGeometry *geom = nullptr;
    RwUInt32 origFlags = 0;
};

struct MaterialOverrideCtx {
    bool applyColor = false;
    RwRGBA tintColor;
    RwTexture *overrideTex = nullptr;
    std::vector<SavedMaterialState> savedMats;
    std::vector<SavedGeometryState> savedGeoms;
};

RpMaterial *ApplyMaterialCallback(RpMaterial *mat, void *data) {
    if (!mat || !data) return mat;
    auto *ctx = reinterpret_cast<MaterialOverrideCtx *>(data);

    // Skip muzzle-flash additive/alpha quads (typically named "gunflash" or transparent)
    if (mat->texture && mat->texture->name[0]) {
        if (strstr(mat->texture->name, "flash") || strstr(mat->texture->name, "FLASH")) {
            return mat;
        }
    }

    SavedMaterialState st{};
    st.mat = mat;
    st.origColor = mat->color;
    st.origTex = mat->texture;
    st.origSurf = mat->surfaceProps;
    ctx->savedMats.push_back(st);

    if (ctx->overrideTex) {
        mat->texture = ctx->overrideTex;
    }
    if (ctx->applyColor) {
        mat->color = ctx->tintColor;
        // Slight metallic sheen boost so gold/neon/cobalt finishes pop nicely under GTA lighting
        mat->surfaceProps.ambient = std::max(mat->surfaceProps.ambient, 0.72f);
        mat->surfaceProps.diffuse = std::max(mat->surfaceProps.diffuse, 1.0f);
    }
    return mat;
}

RpAtomic *ApplyAtomicCallback(RpAtomic *atomic, void *data) {
    if (!atomic || !data) return atomic;
    RpGeometry *geom = RpAtomicGetGeometry(atomic);
    if (!geom) return atomic;
    auto *ctx = reinterpret_cast<MaterialOverrideCtx *>(data);

    if (ctx->applyColor) {
        RwUInt32 flags = RpGeometryGetFlags(geom);
        if ((flags & rpGEOMETRYMODULATEMATERIALCOLOR) == 0) {
            ctx->savedGeoms.push_back({geom, flags});
            RpGeometrySetFlags(geom, flags | rpGEOMETRYMODULATEMATERIALCOLOR);
        }
    }
    RpGeometryForAllMaterials(geom, ApplyMaterialCallback, data);
    return atomic;
}

void RestoreOverrides(const MaterialOverrideCtx &ctx) {
    for (const auto &st : ctx.savedMats) {
        if (!st.mat) continue;
        st.mat->color = st.origColor;
        st.mat->texture = st.origTex;
        st.mat->surfaceProps = st.origSurf;
    }
    for (const auto &gs : ctx.savedGeoms) {
        if (!gs.geom) continue;
        RpGeometrySetFlags(gs.geom, gs.origFlags);
    }
}

PlayerWeaponSkins *GetPlayerSkins(uint16_t playerId) {
    if (playerId == 0xFFFF) return &g_localSkins;
    if (playerId < SampWorldPools::kMaxPlayers) return &g_remoteSkins[playerId];
    return nullptr;
}

void RecomputeHasAny(PlayerWeaponSkins &ps) {
    ps.hasAny = false;
    for (int i = 0; i < kMaxWeaponId; ++i) {
        if (ps.slots[i].active) {
            ps.hasAny = true;
            return;
        }
    }
}

} // namespace

void SetWeaponSkin(uint16_t playerId, uint8_t weaponId, const WeaponSkinEntry &entry) {
    if (weaponId == 0 || weaponId >= kMaxWeaponId) return;
    PlayerWeaponSkins *ps = GetPlayerSkins(playerId);
    if (!ps) return;
    ps->slots[weaponId] = entry;
    ps->slots[weaponId].active = true;
    ps->hasAny = true;
}

void ClearWeaponSkin(uint16_t playerId, uint8_t weaponId) {
    if (weaponId == 0 || weaponId >= kMaxWeaponId) return;
    PlayerWeaponSkins *ps = GetPlayerSkins(playerId);
    if (!ps) return;
    ps->slots[weaponId] = WeaponSkinEntry{};
    RecomputeHasAny(*ps);
}

void ClearAllWeaponSkins(uint16_t playerId) {
    if (playerId == 0xFFFE) {
        g_localSkins = PlayerWeaponSkins{};
        for (int i = 0; i < SampWorldPools::kMaxPlayers; ++i) {
            g_remoteSkins[i] = PlayerWeaponSkins{};
        }
        return;
    }
    if (PlayerWeaponSkins *ps = GetPlayerSkins(playerId)) {
        *ps = PlayerWeaponSkins{};
    }
}

void OnRemotePlayerQuit(uint16_t playerId) {
    ClearAllWeaponSkins(playerId);
}

void OnWeaponSkinPacket(const uint8_t *data, size_t len, uint16_t localPlayerId) {
    if (!data || len < 2 || data[0] != kPacketId) return;
    const uint8_t sub = data[1];
    size_t off = 2;

    auto readU8 = [&](uint8_t &v) -> bool {
        if (off + 1 > len) return false;
        v = data[off++];
        return true;
    };
    auto readU16 = [&](uint16_t &v) -> bool {
        if (off + 2 > len) return false;
        memcpy(&v, data + off, 2);
        off += 2;
        return true;
    };
    auto readI32 = [&](int32_t &v) -> bool {
        if (off + 4 > len) return false;
        memcpy(&v, data + off, 4);
        off += 4;
        return true;
    };
    auto readU32 = [&](uint32_t &v) -> bool {
        if (off + 4 > len) return false;
        memcpy(&v, data + off, 4);
        off += 4;
        return true;
    };
    auto readF32 = [&](float &v) -> bool {
        if (off + 4 > len) return false;
        memcpy(&v, data + off, 4);
        off += 4;
        return true;
    };
    auto normalizePid = [&](uint16_t pid) -> uint16_t {
        if (pid == localPlayerId) return 0xFFFF;
        return pid;
    };

    switch (sub) {
        case kSubSetSkin: {
            uint16_t pid = 0xFFFF;
            uint8_t wid = 0, flags = 0, texLen = 0;
            int32_t modelId = 0;
            uint32_t colorRGBA = 0xFFFFFFFFu;
            if (!readU16(pid) || !readU8(wid) || !readU8(flags)) return;
            if (!readI32(modelId) || !readU32(colorRGBA) || !readU8(texLen)) return;
            if (off + texLen > len) return;

            WeaponSkinEntry entry{};
            entry.active = true;
            entry.flags = flags;
            entry.modelId = modelId;
            entry.colorRGBA = colorRGBA;
            size_t copyLen = std::min<size_t>(texLen, sizeof(entry.texName) - 1);
            if (copyLen > 0) memcpy(entry.texName, data + off, copyLen);
            entry.texName[copyLen] = '\0';
            off += texLen;

            if ((flags & kFlagTransform) != 0) {
                float ox = 0.0f, oy = 0.0f, oz = 0.0f, sc = 1.0f;
                if (readF32(ox) && readF32(oy) && readF32(oz) && readF32(sc)) {
                    if (std::isfinite(ox) && std::isfinite(oy) && std::isfinite(oz)) {
                        entry.offX = std::max(-1.0f, std::min(1.0f, ox));
                        entry.offY = std::max(-1.0f, std::min(1.0f, oy));
                        entry.offZ = std::max(-1.0f, std::min(1.0f, oz));
                    }
                    if (std::isfinite(sc) && sc >= 0.25f && sc <= 3.0f) {
                        entry.scale = sc;
                    }
                }
            }
            SetWeaponSkin(normalizePid(pid), wid, entry);
            break;
        }
        case kSubClearWeapon: {
            uint16_t pid = 0xFFFF;
            uint8_t wid = 0;
            if (!readU16(pid) || !readU8(wid)) return;
            ClearWeaponSkin(normalizePid(pid), wid);
            break;
        }
        case kSubClearAll: {
            uint16_t pid = 0xFFFF;
            if (!readU16(pid)) return;
            if (pid == 0xFFFE) {
                ClearAllWeaponSkins(0xFFFE);
            } else {
                ClearAllWeaponSkins(normalizePid(pid));
            }
            break;
        }
        default:
            break;
    }
}

bool OnRenderWeapon(void *pedPtr, void *weaponClumpPtr, void *weaponMatrixPtr) {
    if (!pedPtr || !weaponClumpPtr || !weaponMatrixPtr) return false;
    CPed *ped = reinterpret_cast<CPed *>(pedPtr);

    // Fast path: check if this ped has ANY active weapon skins
    const PlayerWeaponSkins *ps = nullptr;
    if (ped == CWorld::Players[0].pPed) {
        if (!g_localSkins.hasAny) return false;
        ps = &g_localSkins;
    } else {
        uint16_t pid = SampWorldPools::FindPlayerId(ped);
        if (pid >= SampWorldPools::kMaxPlayers || !g_remoteSkins[pid].hasAny) return false;
        ps = &g_remoteSkins[pid];
    }

    int wid = (int)ped->GetWeapon()->GetWeaponType();
    if (wid <= 0 || wid >= kMaxWeaponId) return false;
    const WeaponSkinEntry &skin = ps->slots[wid];
    if (!skin.active) return false;

    RpClump *stockClump = reinterpret_cast<RpClump *>(weaponClumpPtr);
    RwMatrix *handMatrix = reinterpret_cast<RwMatrix *>(weaponMatrixPtr);
    RpClump *renderClump = stockClump;
    bool usingCustomClump = false;

    if ((skin.flags & kFlagCustomModel) != 0 && skin.modelId > 0) {
        if (RpClump *customClump = GetOrCreateCustomWeaponClump(skin.modelId)) {
            renderClump = customClump;
            usingCustomClump = true;
        }
    }

    RwFrame *targetFrame = RpClumpGetFrame(renderClump);
    if (!targetFrame) return false;
    RwMatrix *targetMat = RwFrameGetMatrix(targetFrame);
    RwMatrix savedMat = *targetMat;

    if (usingCustomClump) {
        *targetMat = *handMatrix;
    }
    if ((skin.flags & kFlagTransform) != 0) {
        if (skin.offX != 0.0f || skin.offY != 0.0f || skin.offZ != 0.0f) {
            RwV3d tr = {skin.offX, skin.offY, skin.offZ};
            RwMatrixTranslate(targetMat, &tr, rwCOMBINEPRECONCAT);
        }
        if (fabsf(skin.scale - 1.0f) > 0.001f) {
            RwV3d sc = {skin.scale, skin.scale, skin.scale};
            RwMatrixScale(targetMat, &sc, rwCOMBINEPRECONCAT);
        }
    }
    if (usingCustomClump || (skin.flags & kFlagTransform) != 0) {
        RwFrameUpdateObjects(targetFrame);
    }

    MaterialOverrideCtx ctx{};
    if ((skin.flags & kFlagColor) != 0) {
        ctx.applyColor = true;
        ctx.tintColor.red   = (RwUInt8)((skin.colorRGBA >> 24) & 0xFFu);
        ctx.tintColor.green = (RwUInt8)((skin.colorRGBA >> 16) & 0xFFu);
        ctx.tintColor.blue  = (RwUInt8)((skin.colorRGBA >> 8)  & 0xFFu);
        ctx.tintColor.alpha = (RwUInt8)(skin.colorRGBA & 0xFFu);
        if (ctx.tintColor.alpha == 0) ctx.tintColor.alpha = 255;
    }
    if ((skin.flags & kFlagTexture) != 0 && skin.texName[0] != '\0') {
        ctx.overrideTex = GetOrLoadSkinTexture(skin.texName);
    }

    if (ctx.applyColor || ctx.overrideTex) {
        RpClumpForAllAtomics(renderClump, ApplyAtomicCallback, &ctx);
    }

    RpClumpRender(renderClump);

    if (!ctx.savedMats.empty() || !ctx.savedGeoms.empty()) {
        RestoreOverrides(ctx);
    }
    if (!usingCustomClump && (skin.flags & kFlagTransform) != 0) {
        *targetMat = savedMat;
        RwFrameUpdateObjects(targetFrame);
    }

    return true;
}

bool GetWeaponSkinColor(uint16_t playerId, uint8_t weaponId, uint32_t &outRgba) {
    if (weaponId == 0 || weaponId >= kMaxWeaponId) return false;
    const PlayerWeaponSkins *ps = GetPlayerSkins(playerId);
    if (!ps || !ps->hasAny) return false;
    const WeaponSkinEntry &s = ps->slots[weaponId];
    if (!s.active || (s.flags & kFlagColor) == 0) return false;
    outRgba = s.colorRGBA;
    return true;
}

void ResetAll() {
    ClearAllWeaponSkins(0xFFFE);
}

void Shutdown() {
    ResetAll();
    for (auto &kv : g_clumpCache) {
        if (kv.second) RpClumpDestroy(kv.second);
    }
    g_clumpCache.clear();
    for (auto &kv : g_texCache) {
        if (kv.second) RwTextureDestroy(kv.second);
    }
    g_texCache.clear();
}

} // namespace WeaponSkinSystem
