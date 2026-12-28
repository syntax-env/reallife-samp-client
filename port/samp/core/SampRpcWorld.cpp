// Additional SA-MP 0.3.7 world/player RPCs for the hookless client.
// Pure engine C++ calls (no binary hooks), shared by Windows / Android / iOS.
#include "SampRpcWorld.h"
#include "SampAudioStream.h"
#include "SampClient.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(__ANDROID__)
#include <android/log.h>
#define RW_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASASamp", __VA_ARGS__)
#else
#define RW_LOGI(...) do { printf("[GTASASamp] " __VA_ARGS__); printf("\n"); } while (0)
#endif

#include "BitStream.h"
#include "RakClientInterface.h"
#include "StringCompressor.h"
#include "SAMP/SAMPRPC.h"

#include "Code/Audio/AudioEngine.h"
#include "Code/Buildings/Building.h"
#include "Code/Control/stuntjump.h"
#include "Code/Core/Camera.h"
#include "Code/Core/Clock.h"
#include "Code/Core/Dummy.h"
#include "Code/Core/ModelIds.h"
#include "Code/Core/Pools.h"
#include "Code/Core/Stats.h"
#include "Code/Core/Timer.h"
#include "Code/Core/Wanted.h"
#include "Code/Core/World.h"
#include "Code/Core/player.h"
#include "Code/FrontEnd/hud.h"
#include "Code/FrontEnd/Radar.h"
#include "Code/Objects/CutsceneObject.h"
#include "Code/Objects/Object.h"
#include "Code/Peds/PedIntelligence.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Renderer/Streaming.h"
#include "Code/Task/TaskJumpFall.h"
#include "Code/Vehicles/Vehicle.h"
#include "Code/Weapons/explosion.h"

#include "pools/SampWorldPools.h"
#include "ui/SampOverlay.h"

namespace samp {
namespace {

#define RW_BS(params) RakNet::BitStream bs((params)->input, ((params)->numberOfBitsOfData / 8) + 1, false)

CPlayerPed *LocalPed() { return CWorld::Players[0].pPed; }

// ---------------- Money / wanted / ammo ----------------

void RPC_OnGiveMoney(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    int32_t amount = 0;
    bs.Read(amount);
    CWorld::Players[0].Score += amount;
}

void RPC_OnResetMoney(RPCParameters *) {
    CWorld::Players[0].Score = 0;
    CWorld::Players[0].DisplayScore = 0;
}

void RPC_OnSetWantedLevel(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t level = 0;
    bs.Read(level);
    if (level > 6) level = 6;
    if (CWanted *w = FindPlayerWanted(-1)) w->SetWantedLevel(level);
}

void RPC_OnSetWeaponAmmo(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t weaponId = 0;
    uint16_t ammo = 0;
    bs.Read(weaponId);
    bs.Read(ammo);
    if (CPlayerPed *ped = LocalPed()) {
        if (weaponId > 0 && weaponId <= 46) ped->SetAmmo((eWeaponType)weaponId, ammo);
    }
}

// ---------------- Special action / fighting / skill / team / nametag ----------------

uint8_t g_localSpecialAction = 0;

void RPC_OnSetSpecialAction(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t action = 0;
    bs.Read(action);
    CPlayerPed *ped = LocalPed();
    if (!ped) return;
    uint8_t prev = g_localSpecialAction;
    g_localSpecialAction = action;
    if (action != 2) {
        if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
            if (CTaskSimpleJetPack *jp = intel->GetTaskJetPack()) {
                jp->MakeAbortable(ped, CTask::ABORT_PRIORITY_IMMEDIATE, nullptr);
                intel->GetTaskManager()->SetTask(nullptr, CTaskManager::TASK_PRIORITY_PRIMARY, true);
            }
        }
    }
    switch (action) {
        case 2: // SPECIAL_ACTION_USEJETPACK
            if (!ped->m_nPedFlags.bInVehicle) {
                CStreaming::RequestModel(MODEL_JETPACK, STRFLAG_FORCE_LOAD);
                if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
                    if (!intel->GetTaskJetPack()) {
                        intel->AddTaskPrimary(new CTaskSimpleJetPack(nullptr, 10.0f, 0, nullptr), false);
                    }
                }
            }
            break;
        case 5:  SampWorldPools::ApplyPlayerAnimation(ped, "DANCING", "DAN_LOOP_A", 4.0f, true, false, false, false, 0); break;
        case 6:  SampWorldPools::ApplyPlayerAnimation(ped, "DANCING", "DAN_LEFT_A", 4.0f, true, false, false, false, 0); break;
        case 7:  SampWorldPools::ApplyPlayerAnimation(ped, "DANCING", "DAN_RIGHT_A", 4.0f, true, false, false, false, 0); break;
        case 8:  SampWorldPools::ApplyPlayerAnimation(ped, "DANCING", "DNCE_M_A", 4.0f, true, false, false, false, 0); break;
        case 10: SampWorldPools::ApplyPlayerAnimation(ped, "PED", "handsup", 4.1f, false, false, false, true, 0); break;
        case 11: SampWorldPools::ApplyPlayerAnimation(ped, "PED", "phone_in", 4.0f, false, false, false, true, 0); break;
        case 13: SampWorldPools::ApplyPlayerAnimation(ped, "PED", "phone_out", 4.0f, false, false, false, false, 800); g_localSpecialAction = 0; break;
        case 20:
        case 22:
        case 23: SampWorldPools::ApplyPlayerAnimation(ped, "BAR", "dnk_stndM_loop", 4.0f, true, false, false, false, 0); break;
        case 21: SampWorldPools::ApplyPlayerAnimation(ped, "SMOKING", "M_smk_in", 4.0f, true, false, false, false, 0); break;
        case 24: SampWorldPools::ApplyPlayerAnimation(ped, "ROB_BANK", "shp_handsup_scr", 4.0f, false, false, false, true, 0); break;
        case 25: SampWorldPools::ApplyPlayerAnimation(ped, "CARRY", "crry_prtial", 4.1f, false, false, false, true, 0); break;
        case 0:
            if (prev != 0) SampWorldPools::ClearPlayerAnimations(ped);
            break;
        default: break;
    }
}

void RPC_OnSetFightingStyle(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0xFFFF;
    uint8_t style = 4;
    bs.Read(playerId);
    bs.Read(style);
    CPed *ped = (playerId == samp::GetLocalPlayerId())
                    ? (CPed *)LocalPed()
                    : SampWorldPools::GetRemotePlayerPed(playerId);
    if (ped) ped->m_nExtraMeleeCombo = style;
}

void RPC_OnSetPlayerSkillLevel(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0xFFFF;
    uint32_t skillId = 0;
    uint16_t level = 0;
    bs.Read(playerId);
    bs.Read(skillId);
    bs.Read(level);
    // Apply to local player stats (SA-MP skillId 0..10 maps directly to WEAPONTYPE_PISTOL_SKILL..SNIPERRIFLE_SKILL)
    if (playerId == samp::GetLocalPlayerId()) {
        if (skillId <= 10) {
            CStats::SetStatValue((UInt16)(WEAPONTYPE_PISTOL_SKILL + skillId), (float)level);
        }
    } else if (CPed *remotePed = SampWorldPools::GetRemotePlayerPed(playerId)) {
        remotePed->m_nWeaponSkill = (level >= 999) ? WEAPONSKILL_PRO
                                  : (level >= 200) ? WEAPONSKILL_STD
                                                   : WEAPONSKILL_POOR;
    }
}

void RPC_OnSetPlayerTeam(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0xFFFF;
    uint8_t team = 255;
    bs.Read(playerId);
    bs.Read(team);
    if (playerId == samp::GetLocalPlayerId()) {
        samp::SetLocalPlayerTeam(team);
    } else {
        SampWorldPools::SetRemotePlayerTeam(playerId, team);
    }
}

void RPC_OnShowNameTag(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0xFFFF;
    uint8_t show = 1;
    bs.Read(playerId);
    bs.Read(show);
    SampWorldPools::SetRemotePlayerShowNameTag(playerId, show != 0);
}

// ---------------- Player name ----------------

void RPC_OnSetPlayerName(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0;
    uint8_t len = 0;
    char name[32] = {};
    bs.Read(playerId);
    bs.Read(len);
    if (len > 24) len = 24;
    bs.Read(name, len);
    name[len] = '\0';
    SampWorldPools::SetPlayerName(playerId, name);
}

// ---------------- Explosion / sound ----------------

void RPC_OnCreateExplosion(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    float x = 0, y = 0, z = 0, radius = 0;
    int32_t type = 0;
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    bs.Read(type);
    bs.Read(radius);
    if (type < 0 || type > 12) type = 0;
    CExplosion::AddExplosion(nullptr, nullptr, (eExplosionType)type, CVector(x, y, z), 0, true, -1.0f, false);
}

void RPC_OnPlaySound(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint32_t soundId = 0;
    float x = 0, y = 0, z = 0;
    bs.Read(soundId);
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    if (soundId == 0 || soundId > 0xFFFF) return;
    if (!isfinite(x) || !isfinite(y) || !isfinite(z)) { x = 0.0f; y = 0.0f; z = 0.0f; }
    CVector pos(x, y, z);
    if (x == 0.0f && y == 0.0f && z == 0.0f) {
        if (CPlayerPed *ped = CWorld::Players[0].pPed) {
            pos = ped->GetPosition();
        }
    }
    AudioEngine.ReportMissionAudioEvent((UInt16)soundId, pos);
}

// ---------------- Map icons ----------------

constexpr int kMaxMapIcons = 100;
int32_t g_mapIconBlip[kMaxMapIcons];
bool g_mapIconsInit = false;
char g_blipScriptName[8] = "SAMP";

void InitMapIcons() {
    if (g_mapIconsInit) return;
    for (int i = 0; i < kMaxMapIcons; ++i) g_mapIconBlip[i] = -1;
    g_mapIconsInit = true;
}

void ClearMapIcon(int id) {
    if (id < 0 || id >= kMaxMapIcons) return;
    if (g_mapIconBlip[id] >= 0) {
        CRadar::ClearBlip(g_mapIconBlip[id]);
        g_mapIconBlip[id] = -1;
    }
}

void RPC_OnSetMapIcon(RPCParameters *params) {
    if (!params || !params->input) return;
    InitMapIcons();
    RW_BS(params);
    uint8_t iconId = 0, type = 0, style = 0;
    float x = 0, y = 0, z = 0;
    uint32_t color = 0;
    bs.Read(iconId);
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    bs.Read(type);
    bs.Read(color);
    bs.Read(style);
    if (iconId >= kMaxMapIcons) return;
    if (!isfinite(x) || !isfinite(y) || !isfinite(z)) return;
    ClearMapIcon(iconId);
    int32_t blip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(x, y, z), type == 0 ? color : 0,
                                        BLIPDISPLAY_BLIPONLY, g_blipScriptName);
    if (blip >= 0 && type > 0 && type < MAX_RADAR_SPRITE_BLIPS) CRadar::SetBlipSprite(blip, type);
    g_mapIconBlip[iconId] = blip;
}

void RPC_OnDisableMapIcon(RPCParameters *params) {
    if (!params || !params->input) return;
    InitMapIcons();
    RW_BS(params);
    uint8_t iconId = 0;
    bs.Read(iconId);
    ClearMapIcon(iconId);
}

// ---------------- RemoveBuildingForPlayer ----------------

struct RemovedBuilding {
    int32_t model;
    float x, y, z, radius;
};
constexpr int kMaxRemovedBuildings = 1000;
RemovedBuilding g_removed[kMaxRemovedBuildings];
int g_removedCount = 0;

bool MatchesRemoval(CEntity *e, const RemovedBuilding &r) {
    if (!e) return false;
    if (r.model != -1 && e->m_nModelIndex != r.model) return false;
    const CVector &p = e->GetPosition();
    float dx = p.x - r.x, dy = p.y - r.y, dz = p.z - r.z;
    return (dx * dx + dy * dy + dz * dz) <= r.radius * r.radius;
}

void HideEntity(CEntity *e) {
    e->m_nFlags.bIsVisible = false;
    e->m_nFlags.bUsesCollision = false;
}

void ApplyRemovalToWorld(const RemovedBuilding &r, bool objectsOnly) {
    if (!objectsOnly) {
        CBuildingPool &bp = CPools::GetBuildingPool();
        for (int32 i = 0; i < bp.GetSize(); ++i) {
            CBuilding *b = bp.GetSlot(i);
            if (b && MatchesRemoval(b, r)) HideEntity(b);
        }
        CDummyPool &dp = CPools::GetDummyPool();
        for (int32 i = 0; i < dp.GetSize(); ++i) {
            CDummy *d = dp.GetSlot(i);
            if (d && MatchesRemoval(d, r)) HideEntity(d);
        }
    }
    // Map objects streamed in from dummies (default RANDOM_OBJECT); never touch SA-MP script objects.
    CObjectPool &op = CPools::GetObjectPool();
    for (int32 i = 0; i < op.GetSize(); ++i) {
        CObject *o = op.GetSlot(i);
        if (o && o->ObjectCreatedBy == RANDOM_OBJECT && MatchesRemoval(o, r)) HideEntity(o);
    }
}

void SweepRemovedBuildings() {
    if (g_removedCount <= 0) return;

    CBuildingPool &bp = CPools::GetBuildingPool();
    for (int32 i = 0; i < bp.GetSize(); ++i) {
        CBuilding *b = bp.GetSlot(i);
        if (!b || (!b->m_nFlags.bIsVisible && !b->m_nFlags.bUsesCollision)) continue;
        for (int j = 0; j < g_removedCount; ++j) {
            if (MatchesRemoval(b, g_removed[j])) { HideEntity(b); break; }
        }
    }

    CDummyPool &dp = CPools::GetDummyPool();
    for (int32 i = 0; i < dp.GetSize(); ++i) {
        CDummy *d = dp.GetSlot(i);
        if (!d || (!d->m_nFlags.bIsVisible && !d->m_nFlags.bUsesCollision)) continue;
        for (int j = 0; j < g_removedCount; ++j) {
            if (MatchesRemoval(d, g_removed[j])) { HideEntity(d); break; }
        }
    }

    // Map objects streamed in from dummies (default RANDOM_OBJECT); never touch SA-MP script objects.
    CObjectPool &op = CPools::GetObjectPool();
    for (int32 i = 0; i < op.GetSize(); ++i) {
        CObject *o = op.GetSlot(i);
        if (!o || o->ObjectCreatedBy != RANDOM_OBJECT) continue;
        if (!o->m_nFlags.bIsVisible && !o->m_nFlags.bUsesCollision) continue;
        for (int j = 0; j < g_removedCount; ++j) {
            if (MatchesRemoval(o, g_removed[j])) { HideEntity(o); break; }
        }
    }
}

void RPC_OnRemoveBuilding(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    RemovedBuilding r{};
    bs.Read(r.model);
    bs.Read(r.x);
    bs.Read(r.y);
    bs.Read(r.z);
    bs.Read(r.radius);
    if (g_removedCount < kMaxRemovedBuildings) g_removed[g_removedCount++] = r;
    ApplyRemovalToWorld(r, false);
}

// ---------------- Moving objects ----------------

struct MovingObject {
    bool active = false;
    float start[3];
    float target[3];
    float startRot[3];
    float targetRot[3];
    bool hasRot = false;
    uint32_t startMs = 0;
    uint32_t durationMs = 0;
};
MovingObject g_moving[SampWorldPools::kMaxObjects];

void RPC_OnMoveObject(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t objId = 0;
    float cur[3] = {}, dst[3] = {}, speed = 1.0f, rot[3] = {-1000.0f, -1000.0f, -1000.0f};
    bs.Read(objId);
    bs.Read(cur[0]);
    bs.Read(cur[1]);
    bs.Read(cur[2]);
    bs.Read(dst[0]);
    bs.Read(dst[1]);
    bs.Read(dst[2]);
    bs.Read(speed);
    bs.Read(rot[0]);
    bs.Read(rot[1]);
    bs.Read(rot[2]);
    if (objId >= SampWorldPools::kMaxObjects) return;
    MovingObject &m = g_moving[objId];
    float dx = dst[0] - cur[0], dy = dst[1] - cur[1], dz = dst[2] - cur[2];
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    if (speed <= 0.001f) speed = 0.001f;
    m.active = true;
    memcpy(m.start, cur, sizeof(cur));
    memcpy(m.target, dst, sizeof(dst));
    m.hasRot = (rot[0] > -999.0f || rot[1] > -999.0f || rot[2] > -999.0f);
    memcpy(m.targetRot, rot, sizeof(rot));
    float srx = 0.0f, sry = 0.0f, srz = 0.0f;
    if (SampWorldPools::GetObjectRot(objId, srx, sry, srz)) {
        m.startRot[0] = srx; m.startRot[1] = sry; m.startRot[2] = srz;
    } else {
        m.startRot[0] = m.startRot[1] = m.startRot[2] = 0.0f;
    }
    m.startMs = CTimer::m_snTimeInMilliseconds;
    m.durationMs = (uint32_t)((dist / speed) * 1000.0f);
    if (m.durationMs == 0) m.durationMs = 1;
    SampWorldPools::SetObjectPos(objId, cur[0], cur[1], cur[2]);
}

void RPC_OnStopObject(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t objId = 0;
    bs.Read(objId);
    if (objId < SampWorldPools::kMaxObjects) g_moving[objId].active = false;
}

void TickMovingObjects() {
    uint32_t now = CTimer::m_snTimeInMilliseconds;
    for (int i = 0; i < SampWorldPools::kMaxObjects; ++i) {
        MovingObject &m = g_moving[i];
        if (!m.active) continue;
        float t = (float)(now - m.startMs) / (float)m.durationMs;
        if (t >= 1.0f) {
            t = 1.0f;
            m.active = false;
        }
        SampWorldPools::SetObjectPos((uint16_t)i,
                                     m.start[0] + (m.target[0] - m.start[0]) * t,
                                     m.start[1] + (m.target[1] - m.start[1]) * t,
                                     m.start[2] + (m.target[2] - m.start[2]) * t);
        if (m.hasRot) {
            float rx = (m.targetRot[0] > -999.0f) ? (m.startRot[0] + (m.targetRot[0] - m.startRot[0]) * t) : m.startRot[0];
            float ry = (m.targetRot[1] > -999.0f) ? (m.startRot[1] + (m.targetRot[1] - m.startRot[1]) * t) : m.startRot[1];
            float rz = (m.targetRot[2] > -999.0f) ? (m.startRot[2] + (m.targetRot[2] - m.startRot[2]) * t) : m.startRot[2];
            SampWorldPools::SetObjectRot((uint16_t)i, rx, ry, rz);
        }
    }
}

// ---------------- Vehicle params / remote enter-exit ----------------

void RPC_OnVehicleParamsEx(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0;
    uint8_t engine = 0xFF, lights = 0xFF, alarm = 0xFF, doors = 0xFF, bonnet = 0xFF, boot = 0xFF, objective = 0xFF;
    uint8_t siren = 0xFF;
    uint8_t doorDriver = 0xFF, doorPassenger = 0xFF, doorBackLeft = 0xFF, doorBackRight = 0xFF;
    uint8_t winDriver = 0xFF, winPassenger = 0xFF, winBackLeft = 0xFF, winBackRight = 0xFF;
    if (!bs.Read(vehId)) return;
    bs.Read(engine);
    bs.Read(lights);
    bs.Read(alarm);
    bs.Read(doors);
    bs.Read(bonnet);
    bs.Read(boot);
    bs.Read(objective);
    if (bs.GetNumberOfUnreadBits() >= 8) bs.Read(siren);
    if (bs.GetNumberOfUnreadBits() >= 32) {
        bs.Read(doorDriver);
        bs.Read(doorPassenger);
        bs.Read(doorBackLeft);
        bs.Read(doorBackRight);
    }
    if (bs.GetNumberOfUnreadBits() >= 32) {
        bs.Read(winDriver);
        bs.Read(winPassenger);
        bs.Read(winBackLeft);
        bs.Read(winBackRight);
    }
    auto norm = [](uint8_t v) -> int { return (v == 0 || v == 1) ? (int)v : -1; };
    SampWorldPools::SetVehicleParamsEx(vehId, norm(engine), norm(lights), norm(alarm), norm(doors),
                                       norm(bonnet), norm(boot), norm(objective), norm(siren),
                                       norm(doorDriver), norm(doorPassenger), norm(doorBackLeft), norm(doorBackRight),
                                       norm(winDriver), norm(winPassenger), norm(winBackLeft), norm(winBackRight));
}

void RPC_OnRemoteEnterVehicle(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0, vehId = 0;
    uint8_t isPassenger = 0;
    bs.Read(playerId);
    bs.Read(vehId);
    bs.Read(isPassenger);
    SampWorldPools::StartRemoteEnterVehicle(playerId, vehId, isPassenger != 0);
}

void RPC_OnRemoteExitVehicle(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0, vehId = 0;
    bs.Read(playerId);
    bs.Read(vehId);
    SampWorldPools::StartRemoteExitVehicle(playerId, vehId);
}

void RPC_OnVehicleParamsOld(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0;
    uint8_t objective = 0, doorsLocked = 0;
    bs.Read(vehId);
    bs.Read(objective);
    bs.Read(doorsLocked);
    if (CVehicle *veh = SampWorldPools::GetVehicle(vehId)) {
        veh->SetCarDoorLocks(doorsLocked ? CARLOCK_LOCKED : CARLOCK_UNLOCKED);
    }
}

void RPC_OnDamageVehicle(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0;
    uint32_t panels = 0, doors = 0;
    uint8_t lights = 0, tires = 0;
    bs.Read(vehId);
    bs.Read(panels);
    bs.Read(doors);
    bs.Read(lights);
    bs.Read(tires);
    SampWorldPools::ApplyVehicleDamage(vehId, panels, doors, lights, tires);
}

void RPC_OnSetVehicleTireStatus(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0;
    uint8_t tires = 0;
    bs.Read(vehId);
    bs.Read(tires);
    SampWorldPools::SetVehicleTireStatus(vehId, tires);
}

void RPC_OnAttachTrailer(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t trailerId = 0, vehId = 0;
    bs.Read(trailerId);
    bs.Read(vehId);
    SampWorldPools::AttachTrailerToVehicle(trailerId, vehId);
}

void RPC_OnDetachTrailer(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0;
    bs.Read(vehId);
    SampWorldPools::DetachTrailerFromVehicle(vehId);
}

void RPC_OnLinkVehicle(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0;
    uint8_t interior = 0;
    bs.Read(vehId);
    bs.Read(interior);
    SampWorldPools::SetVehicleInterior(vehId, interior);
}

void RPC_OnScmEvent(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0;
    int32_t eventId = 0;
    uint32_t p1 = 0, p2 = 0, p3 = 0;
    bs.Read(playerId);
    bs.Read(eventId);
    bs.Read(p1);
    bs.Read(p2);
    bs.Read(p3);
    if (eventId == 1) { // EVENT_TYPE_PAINTJOB
        SampWorldPools::SetVehiclePaintJob((uint16_t)p1, (uint8_t)p2);
    } else if (eventId == 2) { // EVENT_TYPE_CARCOMPONENT
        SampWorldPools::AddVehicleComponent((uint16_t)p1, (int)p2);
    } else if (eventId == 3) { // EVENT_TYPE_CARCOLOR
        SampWorldPools::SetVehicleColor((uint16_t)p1, (int)p2, (int)p3);
    }
}

void RPC_OnRemoveComponent(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0, compId = 0;
    bs.Read(vehId);
    bs.Read(compId);
    SampWorldPools::RemoveVehicleComponent(vehId, (int)compId);
}

void RPC_OnRespawnVehicle(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0;
    bs.Read(vehId);
    SampWorldPools::RespawnVehicle(vehId);
}

void RPC_OnNumberPlate(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0;
    uint8_t len = 0;
    char plate[36] = {};
    bs.Read(vehId);
    bs.Read(len);
    if (len > 32) len = 32;
    if (len > 0) bs.Read(plate, len);
    plate[len] = '\0';
    SampWorldPools::SetVehicleNumberPlate(vehId, plate);
    RW_LOGI("RPC_ScrNumberPlate: vehId=%u plate='%s'", vehId, plate);
}

void RPC_OnDisableRemoteVehicleCollisions(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t disable = 0;
    if (!bs.Read(disable)) return;
    SampWorldPools::SetRemoteVehicleCollisionsDisabled(disable != 0);
    RW_LOGI("RPC_DisableRemoteVehicleCollisions: %u", disable);
}

void RPC_OnSetObjectNoCameraCol(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t objId = 0;
    if (!bs.Read(objId)) return;
    SampWorldPools::SetObjectNoCameraCol(objId, true);
}

// ---------------- Chat bubbles ----------------

uint32_t g_bubbleExpire[SampWorldPools::kMaxPlayers];

void RPC_OnChatBubble(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0;
    uint32_t color = 0xFFFFFFFF;
    float dist = 30.0f;
    int32_t duration = 3000;
    uint8_t len = 0;
    char text[160] = {};
    bs.Read(playerId);
    bs.Read(color);
    bs.Read(dist);
    bs.Read(duration);
    bs.Read(len);
    if (len >= sizeof(text)) len = sizeof(text) - 1;
    bs.Read(text, len);
    text[len] = '\0';
    if (playerId >= SampWorldPools::kMaxPlayers) return;
    uint16_t labelId = (uint16_t)(2048 + playerId);
    SampWorldPools::DeleteTextLabel3D(labelId);
    SampWorldPools::CreateTextLabel3D(labelId, color, 0.0f, 0.0f, 0.45f, dist, true, playerId, 0xFFFF, text);
    g_bubbleExpire[playerId] = CTimer::m_snTimeInMilliseconds + (uint32_t)(duration > 0 ? duration : 3000);
}

void TickChatBubbles() {
    uint32_t now = CTimer::m_snTimeInMilliseconds;
    for (int i = 0; i < SampWorldPools::kMaxPlayers; ++i) {
        if (g_bubbleExpire[i] != 0 && (int32_t)(now - g_bubbleExpire[i]) >= 0) {
            SampWorldPools::DeleteTextLabel3D((uint16_t)(2048 + i));
            g_bubbleExpire[i] = 0;
        }
    }
}

// ---------------- World bounds ----------------

bool g_boundsActive = false;
float g_bMaxX = 20000.0f, g_bMinX = -20000.0f, g_bMaxY = 20000.0f, g_bMinY = -20000.0f;

void RPC_OnSetWorldBounds(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    bs.Read(g_bMaxX);
    bs.Read(g_bMinX);
    bs.Read(g_bMaxY);
    bs.Read(g_bMinY);
    g_boundsActive = !(g_bMaxX >= 20000.0f && g_bMinX <= -20000.0f && g_bMaxY >= 20000.0f && g_bMinY <= -20000.0f);
}

void TickWorldBounds() {
    if (!g_boundsActive) return;
    CPlayerPed *ped = LocalPed();
    if (!ped || ped->m_nPedFlags.bInVehicle) return;
    CVector p = ped->GetPosition();
    bool out = false;
    if (p.x > g_bMaxX) { p.x = g_bMaxX - 0.5f; out = true; }
    if (p.x < g_bMinX) { p.x = g_bMinX + 0.5f; out = true; }
    if (p.y > g_bMaxY) { p.y = g_bMaxY - 0.5f; out = true; }
    if (p.y < g_bMinY) { p.y = g_bMinY + 0.5f; out = true; }
    if (out) {
        ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        ped->Teleport(p, false);
    }
}

// ---------------- Attached objects ----------------

void RPC_OnSetPlayerAttachedObject(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0xFFFF;
    uint32_t slot = 0;
    bool create = false;
    bs.Read(playerId);
    bs.Read(slot);
    bs.Read(create);

    // Match local or remote ped strictly (never fall back to local ped for unstreamed remote players)
    CPed *ped = (playerId == samp::GetLocalPlayerId())
                    ? (CPed *)LocalPed()
                    : SampWorldPools::GetRemotePlayerPed(playerId);
    if (!ped) return;

    if (!create) {
        SampWorldPools::SetPedAttachedObject(ped, slot, false, 0, 0, nullptr, nullptr, nullptr);
        return;
    }
    uint32_t modelId = 0, boneId = 0;
    float offset[3] = {}, rot[3] = {}, scale[3] = {1.0f, 1.0f, 1.0f};
    uint32_t col[2] = {};
    bs.Read(modelId);
    bs.Read(boneId);
    bs.Read((char *)offset, sizeof(offset));
    bs.Read((char *)rot, sizeof(rot));
    bs.Read((char *)scale, sizeof(scale));
    bs.Read((char *)col, sizeof(col));
    RW_LOGI("RPC_SetPlayerAttachedObject: pid=%u slot=%u model=%u bone=%u", playerId, slot, modelId, boneId);
    SampWorldPools::SetPedAttachedObject(ped, slot, true, (int)modelId, (int)boneId, offset, rot, scale, col[0], col[1]);
}

// ---------------- Actors / GangZones / Object Attach & Material / AudioStream ----------------

void RPC_OnShowActor(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t actorId = 0;
    int32_t skin = 0;
    float x = 0, y = 0, z = 0, rotZ = 0, health = 100.0f;
    uint8_t invuln = 1;
    bool is03DL = (bs.GetNumberOfUnreadBits() >= 31 * 8);
    bs.Read(actorId);
    bs.Read(skin);
    if (is03DL) {
        uint32_t customSkin = 0;
        bs.Read(customSkin);
    }
    bs.Read(x); bs.Read(y); bs.Read(z);
    bs.Read(rotZ);
    bs.Read(health);
    bs.Read(invuln);
    SampWorldPools::CreateActor(actorId, skin, x, y, z, rotZ, health, invuln != 0);
}

void RPC_OnHideActor(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t actorId = 0;
    bs.Read(actorId);
    SampWorldPools::DestroyActor(actorId);
}

void RPC_OnSetActorPos(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t actorId = 0;
    float x = 0, y = 0, z = 0;
    bs.Read(actorId); bs.Read(x); bs.Read(y); bs.Read(z);
    SampWorldPools::SetActorPos(actorId, x, y, z);
}

void RPC_OnSetActorFacingAngle(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t actorId = 0;
    float rotZ = 0;
    bs.Read(actorId); bs.Read(rotZ);
    SampWorldPools::SetActorFacingAngle(actorId, rotZ);
}

void RPC_OnSetActorHealth(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t actorId = 0;
    float hp = 100.0f;
    bs.Read(actorId); bs.Read(hp);
    SampWorldPools::SetActorHealth(actorId, hp);
}

void RPC_OnApplyActorAnimation(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t actorId = 0;
    uint8_t libLen = 0, nameLen = 0;
    char lib[64] = {}, name[64] = {};
    float fDelta = 4.0f;
    bool loop = false, lockX = false, lockY = false, freeze = false;
    uint32_t timeMs = 0;
    bs.Read(actorId);
    bs.Read(libLen);
    if (libLen > 0) {
        uint8_t r = libLen < sizeof(lib) - 1 ? libLen : (uint8_t)(sizeof(lib) - 1);
        bs.Read(lib, r);
        if (libLen > r) bs.IgnoreBits((int)(libLen - r) * 8);
        lib[r] = '\0';
    }
    bs.Read(nameLen);
    if (nameLen > 0) {
        uint8_t r = nameLen < sizeof(name) - 1 ? nameLen : (uint8_t)(sizeof(name) - 1);
        bs.Read(name, r);
        if (nameLen > r) bs.IgnoreBits((int)(nameLen - r) * 8);
        name[r] = '\0';
    }
    bs.Read(fDelta); bs.Read(loop); bs.Read(lockX); bs.Read(lockY); bs.Read(freeze); bs.Read(timeMs);
    SampWorldPools::ApplyActorAnimation(actorId, lib, name, fDelta, loop, lockX, lockY, freeze, timeMs);
}

void RPC_OnClearActorAnimations(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t actorId = 0;
    bs.Read(actorId);
    SampWorldPools::ClearActorAnimations(actorId);
}

void RPC_OnAddGangZone(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t zoneId = 0;
    float minX = 0, minY = 0, maxX = 0, maxY = 0;
    uint32_t color = 0;
    bs.Read(zoneId); bs.Read(minX); bs.Read(minY); bs.Read(maxX); bs.Read(maxY); bs.Read(color);
    SampWorldPools::AddGangZone(zoneId, minX, minY, maxX, maxY, color);
}

void RPC_OnRemoveGangZone(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t zoneId = 0;
    bs.Read(zoneId);
    SampWorldPools::RemoveGangZone(zoneId);
}

void RPC_OnFlashGangZone(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t zoneId = 0;
    uint32_t color = 0;
    bs.Read(zoneId); bs.Read(color);
    SampWorldPools::FlashGangZone(zoneId, color);
}

void RPC_OnStopFlashGangZone(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t zoneId = 0;
    bs.Read(zoneId);
    SampWorldPools::StopFlashGangZone(zoneId);
}

void RPC_OnAttachObjectToPlayer(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t objectId = 0, playerId = 0xFFFF;
    float ox = 0, oy = 0, oz = 0, rx = 0, ry = 0, rz = 0;
    bs.Read(objectId); bs.Read(playerId);
    bs.Read(ox); bs.Read(oy); bs.Read(oz);
    bs.Read(rx); bs.Read(ry); bs.Read(rz);
    bool isLocal = (playerId == samp::GetLocalPlayerId());
    if (!isLocal && playerId != 0xFFFF && SampWorldPools::GetRemotePlayerPed(playerId) == nullptr) return;
    SampWorldPools::AttachObjectToPlayer(objectId, playerId, isLocal, ox, oy, oz, rx, ry, rz);
}

void RPC_OnSetObjectMaterial(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t objectId = 0;
    uint8_t matType = 0, matIndex = 0;
    if (!bs.Read(objectId) || !bs.Read(matType) || !bs.Read(matIndex)) return;

    if (matType == 1) {
        int16_t modelId = 0;
        uint8_t txdLen = 0, texLen = 0;
        char txdName[64] = {};
        char texName[64] = {};
        uint32_t materialColor = 0;

        if (!bs.Read(modelId) || !bs.Read(txdLen)) return;
        if (txdLen > 0) {
            uint8_t r = txdLen < sizeof(txdName) - 1 ? txdLen : (uint8_t)(sizeof(txdName) - 1);
            bs.Read(txdName, r);
            if (txdLen > r) bs.IgnoreBits((int)(txdLen - r) * 8);
            txdName[r] = '\0';
        }
        if (!bs.Read(texLen)) return;
        if (texLen > 0) {
            uint8_t r = texLen < sizeof(texName) - 1 ? texLen : (uint8_t)(sizeof(texName) - 1);
            bs.Read(texName, r);
            if (texLen > r) bs.IgnoreBits((int)(texLen - r) * 8);
            texName[r] = '\0';
        }
        bs.Read(materialColor);
        RW_LOGI("RPC_ScrSetObjectMaterial: obj=%u idx=%u model=%d txd='%s' tex='%s' col=0x%08X",
                objectId, matIndex, modelId, txdName, texName, materialColor);
        SampWorldPools::SetObjectMaterial(objectId, matIndex, modelId, txdName, texName, materialColor);
    } else if (matType == 2) {
        uint8_t matSize = 0, fontLen = 0, fontSize = 0, bold = 0, align = 0;
        char fontName[64] = {};
        uint32_t fontColor = 0, backColor = 0;
        char text[2048] = {};

        if (!bs.Read(matSize) || !bs.Read(fontLen)) return;
        if (fontLen > 0) {
            uint8_t r = fontLen < sizeof(fontName) - 1 ? fontLen : (uint8_t)(sizeof(fontName) - 1);
            bs.Read(fontName, r);
            if (fontLen > r) bs.IgnoreBits((int)(fontLen - r) * 8);
            fontName[r] = '\0';
        }
        if (!bs.Read(fontSize) || !bs.Read(bold) || !bs.Read(fontColor) || !bs.Read(backColor) || !bs.Read(align)) {
            return;
        }
        StringCompressor::Instance()->DecodeString(text, sizeof(text), &bs);
        RW_LOGI("RPC_ScrSetObjectMaterialText: obj=%u idx=%u size=%u font='%s' text='%s'",
                objectId, matIndex, matSize, fontName, text);
        SampWorldPools::SetObjectMaterialText(objectId, matIndex, matSize, fontName, fontSize, bold,
                                              fontColor, backColor, align, text);
    }
}

void RPC_OnPlayAudioStream(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t urlLen = 0;
    char url[256] = {};
    bs.Read(urlLen);
    if (urlLen > 0) {
        uint8_t r = urlLen < sizeof(url) - 1 ? urlLen : (uint8_t)(sizeof(url) - 1);
        bs.Read(url, r);
        if (urlLen > r) bs.IgnoreBits((int)(urlLen - r) * 8);
        url[r] = '\0';
    }
    float x = 0.0f, y = 0.0f, z = 0.0f, radius = 0.0f;
    uint8_t usePos = 0;
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    bs.Read(radius);
    bs.Read(usePos);
    RW_LOGI("RPC_ScrPlayAudioStream: %s (pos=%.1f,%.1f,%.1f r=%.1f usePos=%u)", url, x, y, z, radius, usePos);
    PlayAudioStream(url, x, y, z, radius, usePos != 0);
}

void RPC_OnStopAudioStream(RPCParameters *) {
    RW_LOGI("RPC_ScrStopAudioStream");
    StopAudioStream();
}

// ---------------- Misc ----------------

void RPC_OnConnectionRejected(RPCParameters *params) {
    uint8_t reason = 0;
    if (params && params->input) {
        RW_BS(params);
        bs.Read(reason);
    }
    char msg[96];
    snprintf(msg, sizeof(msg), "Connection rejected by server (reason %u).", reason);
    SampOverlay::AddChatMessage(0xFF4040FF, msg);
    RW_LOGI("RPC_ConnectionRejected: reason=%u", reason);
}

static bool g_clockEnabled = false;

void RPC_OnToggleClock(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t toggle = 0;
    if (!bs.Read(toggle)) return;
    g_clockEnabled = (toggle != 0);
    RW_LOGI("RPC_ToggleClock: %u", toggle);
}

void RPC_OnToggleWidescreen(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t enable = 0;
    if (!bs.Read(enable)) return;
    if (enable) {
        TheCamera.SetWideScreenOn();
    } else {
        TheCamera.m_bWantsToSwitchWidescreenOff = true;
        TheCamera.m_WideScreenOn = false;
    }
    RW_LOGI("RPC_ScrToggleWidescreen: %u", enable);
}

void RPC_OnEnableStuntBonus(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t enable = 0;
    if (!bs.Read(enable)) return;
    CStuntJumpManager::SetActive(enable != 0);
    RW_LOGI("RPC_ScrEnableStuntBonus: %u", enable);
}

// ---------------- SA-MP Menu Pool ----------------

constexpr int kMaxSampMenus = 128;
constexpr int kMaxMenuItems = 12;
constexpr int16_t kMenuDialogId = -2;

struct SampMenuSlot {
    bool valid = false;
    bool twoColumns = false;
    char title[33] = {};
    char col1Header[33] = {};
    char col2Header[33] = {};
    uint8_t itemCount = 0;
    char col1Items[kMaxMenuItems][33] = {};
    char col2Items[kMaxMenuItems][33] = {};
};

SampMenuSlot g_menus[kMaxSampMenus];
int g_activeMenuId = -1;

void RPC_OnInitMenu(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t menuId = 0;
    uint32_t twoColumns = 0;
    char title[32] = {};
    float x = 0.0f, y = 0.0f, colW1 = 0.0f, colW2 = 0.0f;
    int32_t interaction[13] = {};

    if (!bs.Read(menuId) || !bs.Read(twoColumns)) return;
    if (menuId >= kMaxSampMenus) return;
    if (!bs.Read(title, 32)) return;
    bs.Read(x);
    bs.Read(y);
    bs.Read(colW1);
    if (twoColumns) bs.Read(colW2);
    bs.Read(reinterpret_cast<char *>(interaction), sizeof(interaction));

    SampMenuSlot &m = g_menus[menuId];
    m = SampMenuSlot{};
    m.valid = true;
    m.twoColumns = (twoColumns != 0);
    memcpy(m.title, title, 32);
    m.title[32] = '\0';

    char header1[32] = {};
    if (bs.Read(header1, 32)) {
        memcpy(m.col1Header, header1, 32);
        m.col1Header[32] = '\0';
    }
    uint8_t count1 = 0;
    if (bs.Read(count1)) {
        if (count1 > kMaxMenuItems) count1 = kMaxMenuItems;
        m.itemCount = count1;
        for (uint8_t i = 0; i < count1; ++i) {
            char item[32] = {};
            if (!bs.Read(item, 32)) break;
            memcpy(m.col1Items[i], item, 32);
            m.col1Items[i][32] = '\0';
        }
    }

    if (m.twoColumns && bs.GetNumberOfUnreadBits() >= 32 * 8) {
        char header2[32] = {};
        if (bs.Read(header2, 32)) {
            memcpy(m.col2Header, header2, 32);
            m.col2Header[32] = '\0';
        }
        uint8_t count2 = 0;
        if (bs.Read(count2)) {
            if (count2 > kMaxMenuItems) count2 = kMaxMenuItems;
            if (count2 > m.itemCount) m.itemCount = count2;
            for (uint8_t i = 0; i < count2; ++i) {
                char item[32] = {};
                if (!bs.Read(item, 32)) break;
                memcpy(m.col2Items[i], item, 32);
                m.col2Items[i][32] = '\0';
            }
        }
    }
    RW_LOGI("RPC_ScrInitMenu: id=%u title='%s' items=%u twoCols=%d",
            menuId, m.title, m.itemCount, m.twoColumns ? 1 : 0);
}

void RPC_OnShowMenu(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t menuId = 0;
    if (!bs.Read(menuId) || menuId >= kMaxSampMenus) return;
    const SampMenuSlot &m = g_menus[menuId];
    if (!m.valid) return;

    g_activeMenuId = menuId;
    char body[2048] = {};
    size_t pos = 0;
    uint8_t style = 2;  // DIALOG_STYLE_LIST
    if (m.twoColumns) {
        style = 5;  // DIALOG_STYLE_TABLIST_HEADERS
        pos += (size_t)snprintf(body + pos, sizeof(body) - pos, "%s\t%s\n", m.col1Header, m.col2Header);
    }
    for (uint8_t i = 0; i < m.itemCount && pos + 80 < sizeof(body); ++i) {
        if (m.twoColumns) {
            pos += (size_t)snprintf(body + pos, sizeof(body) - pos, "%s\t%s\n", m.col1Items[i], m.col2Items[i]);
        } else {
            pos += (size_t)snprintf(body + pos, sizeof(body) - pos, "%s\n", m.col1Items[i]);
        }
    }
    SampOverlay::ShowDialog(kMenuDialogId, style, m.title[0] ? m.title : "Menu", "Select", "Close", body);
    RW_LOGI("RPC_ScrShowMenu: id=%u", menuId);
}

void RPC_OnHideMenu(RPCParameters *params) {
    uint8_t menuId = 0;
    if (params && params->input) {
        RW_BS(params);
        bs.Read(menuId);
    }
    if (g_activeMenuId == menuId || !params) {
        g_activeMenuId = -1;
        SampOverlay::CloseDialog();
    }
    RW_LOGI("RPC_ScrHideMenu: id=%u", menuId);
}

}  // namespace

void RegisterWorldRpcs(RakClientInterface *rak) {
    if (!rak) return;
    InitMapIcons();
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrHaveSomeMoney, RPC_OnGiveMoney);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrResetMoney, RPC_OnResetMoney);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerWantedLevel, RPC_OnSetWantedLevel);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetWeaponAmmo, RPC_OnSetWeaponAmmo);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetSpecialAction, RPC_OnSetSpecialAction);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetFightingStyle, RPC_OnSetFightingStyle);
    rak->RegisterAsRemoteProcedureCall(&RPC_SetPlayerSkillLevel, RPC_OnSetPlayerSkillLevel);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerTeam, RPC_OnSetPlayerTeam);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrShowNameTag, RPC_OnShowNameTag);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerName, RPC_OnSetPlayerName);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrCreateExplosion, RPC_OnCreateExplosion);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrPlaySound, RPC_OnPlaySound);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetMapIcon, RPC_OnSetMapIcon);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrDisableMapIcon, RPC_OnDisableMapIcon);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrRemoveBuilding, RPC_OnRemoveBuilding);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrMoveObject, RPC_OnMoveObject);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrStopObject, RPC_OnStopObject);
    rak->RegisterAsRemoteProcedureCall(&RPC_VehicleParamsEx, RPC_OnVehicleParamsEx);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrVehicleParams, RPC_OnVehicleParamsOld);
    rak->RegisterAsRemoteProcedureCall(&RPC_DamageVehicle, RPC_OnDamageVehicle);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetVehicleTireStatus, RPC_OnSetVehicleTireStatus);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrAttachTrailerToVehicle, RPC_OnAttachTrailer);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrDetachTrailerFromVehicle, RPC_OnDetachTrailer);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrLinkVehicle, RPC_OnLinkVehicle);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScmEvent, RPC_OnScmEvent);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrRemoveComponent, RPC_OnRemoveComponent);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrRespawnVehicle, RPC_OnRespawnVehicle);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrNumberPlate, RPC_OnNumberPlate);
    rak->RegisterAsRemoteProcedureCall(&RPC_DisableRemoteVehicleCollisions, RPC_OnDisableRemoteVehicleCollisions);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetObjectNoCameraCol, RPC_OnSetObjectNoCameraCol);
    rak->RegisterAsRemoteProcedureCall(&RPC_EnterVehicle, RPC_OnRemoteEnterVehicle);
    rak->RegisterAsRemoteProcedureCall(&RPC_ExitVehicle, RPC_OnRemoteExitVehicle);
    rak->RegisterAsRemoteProcedureCall(&RPC_ChatBubble, RPC_OnChatBubble);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetWorldBounds, RPC_OnSetWorldBounds);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerAttachedObject, RPC_OnSetPlayerAttachedObject);
    rak->RegisterAsRemoteProcedureCall(&RPC_ShowActor, RPC_OnShowActor);
    rak->RegisterAsRemoteProcedureCall(&RPC_HideActor, RPC_OnHideActor);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetActorPos, RPC_OnSetActorPos);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetActorFacingAngle, RPC_OnSetActorFacingAngle);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetActorHealth, RPC_OnSetActorHealth);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrApplyActorAnimation, RPC_OnApplyActorAnimation);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrClearActorAnimations, RPC_OnClearActorAnimations);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrAddGangZone, RPC_OnAddGangZone);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrRemoveGangZone, RPC_OnRemoveGangZone);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrFlashGangZone, RPC_OnFlashGangZone);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrStopFlashGangZone, RPC_OnStopFlashGangZone);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrAttachObjectToPlayer, RPC_OnAttachObjectToPlayer);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetObjectMaterial, RPC_OnSetObjectMaterial);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrPlayAudioStream, RPC_OnPlayAudioStream);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrStopAudioStream, RPC_OnStopAudioStream);
    rak->RegisterAsRemoteProcedureCall(&RPC_ConnectionRejected, RPC_OnConnectionRejected);
    rak->RegisterAsRemoteProcedureCall(&RPC_ToggleClock, RPC_OnToggleClock);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrToggleWidescreen, RPC_OnToggleWidescreen);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrEnableStuntBonus, RPC_OnEnableStuntBonus);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrInitMenu, RPC_OnInitMenu);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrShowMenu, RPC_OnShowMenu);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrHideMenu, RPC_OnHideMenu);
}

void TickWorldRpcs(uint32_t frame) {
    if (!g_clockEnabled) {
        CClock::ms_nLastClockTick = CTimer::GetTimeInMilliseconds();
    }
    TickMovingObjects();
    TickChatBubbles();
    TickWorldBounds();
    TickAudioStream();
    // Re-hide removed streamed IPL buildings, dummies, and map objects (~2 Hz).
    if ((frame % 30) == 0) {
        SweepRemovedBuildings();
    }
}

void ResetWorldRpcs() {
    StopAudioStream();
    InitMapIcons();
    for (int i = 0; i < kMaxMapIcons; ++i) ClearMapIcon(i);
    for (int i = 0; i < SampWorldPools::kMaxObjects; ++i) g_moving[i].active = false;
    for (int i = 0; i < SampWorldPools::kMaxPlayers; ++i) g_bubbleExpire[i] = 0;
    for (int i = 0; i < kMaxSampMenus; ++i) g_menus[i] = SampMenuSlot{};
    g_activeMenuId = -1;
    g_boundsActive = false;
    g_localSpecialAction = 0;
    g_removedCount = 0;
    g_clockEnabled = false;
}

uint8_t GetLocalSpecialAction() {
    return g_localSpecialAction;
}

void SetLocalSpecialActionState(uint8_t action) {
    g_localSpecialAction = action;
}

bool IsClockEnabled() {
    return g_clockEnabled;
}

}  // namespace samp
