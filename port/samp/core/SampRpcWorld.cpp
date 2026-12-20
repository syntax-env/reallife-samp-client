// Additional SA-MP 0.3.7 world/player RPCs for the hookless client.
// Pure engine C++ calls (no binary hooks), shared by Windows / Android / iOS.
#include "SampRpcWorld.h"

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
#include "SAMP/SAMPRPC.h"

#include "Code/Audio/AudioEngine.h"
#include "Code/Buildings/Building.h"
#include "Code/Core/Dummy.h"
#include "Code/Core/Pools.h"
#include "Code/Core/Timer.h"
#include "Code/Core/Wanted.h"
#include "Code/Core/World.h"
#include "Code/Core/player.h"
#include "Code/FrontEnd/Radar.h"
#include "Code/Objects/CutsceneObject.h"
#include "Code/Objects/Object.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Vehicles/Vehicle.h"
#include "Code/Weapons/Explosion.h"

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

// ---------------- Special action ----------------

bool g_handsUp = false;

void RPC_OnSetSpecialAction(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint8_t action = 0;
    bs.Read(action);
    CPlayerPed *ped = LocalPed();
    if (!ped) return;
    if (action == 10) {  // SPECIAL_ACTION_HANDSUP
        SampWorldPools::ApplyPlayerAnimation(ped, "PED", "handsup", 4.1f, false, false, false, true, 0);
        g_handsUp = true;
    } else if (action == 0 && g_handsUp) {
        SampWorldPools::ClearPlayerAnimations(ped);
        g_handsUp = false;
    }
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
    AudioEngine.ReportFrontendAudioEvent((tAudioEvent)soundId, 0.0f, 1.0f);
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
    ClearMapIcon(iconId);
    int32_t blip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(x, y, z), type == 0 ? color : 0,
                                        BLIPDISPLAY_BLIPONLY, g_blipScriptName);
    if (blip >= 0 && type != 0) CRadar::SetBlipSprite(blip, type);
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
    m.startRot[0] = m.startRot[1] = m.startRot[2] = 0.0f;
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
        if (m.hasRot && !m.active) {
            SampWorldPools::SetObjectRot((uint16_t)i, m.targetRot[0], m.targetRot[1], m.targetRot[2]);
        }
    }
}

// ---------------- Vehicle params / remote enter-exit ----------------

void RPC_OnVehicleParamsEx(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t vehId = 0;
    uint8_t engine = 0xFF, lights = 0xFF, alarm = 0xFF, doors = 0xFF, bonnet = 0xFF, boot = 0xFF, objective = 0xFF;
    bs.Read(vehId);
    bs.Read(engine);
    bs.Read(lights);
    bs.Read(alarm);
    bs.Read(doors);
    bs.Read(bonnet);
    bs.Read(boot);
    bs.Read(objective);
    CVehicle *veh = SampWorldPools::GetVehicle(vehId);
    if (!veh) return;
    if (engine <= 1) veh->m_nVehicleFlags.bEngineOn = (engine == 1);
    if (lights <= 1) veh->OverrideLights = (lights == 1) ? FORCE_CAR_LIGHTS_ON : FORCE_CAR_LIGHTS_OFF;
    if (doors <= 1) veh->SetCarDoorLocks(doors == 1 ? CARLOCK_LOCKED : CARLOCK_UNLOCKED);
}

void RPC_OnRemoteEnterVehicle(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0, vehId = 0;
    uint8_t isPassenger = 0;
    bs.Read(playerId);
    bs.Read(vehId);
    bs.Read(isPassenger);
    if (CPed *ped = SampWorldPools::GetRemotePlayerPed(playerId)) {
        SampWorldPools::PutPedInVehicle(ped, vehId, isPassenger ? 1 : 0);
    }
}

void RPC_OnRemoteExitVehicle(RPCParameters *params) {
    if (!params || !params->input) return;
    RW_BS(params);
    uint16_t playerId = 0, vehId = 0;
    bs.Read(playerId);
    bs.Read(vehId);
    if (CPed *ped = SampWorldPools::GetRemotePlayerPed(playerId)) {
        SampWorldPools::RemovePedFromVehicle(ped);
    }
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
    SampWorldPools::CreateTextLabel3D(labelId, color, 0.0f, 0.0f, 0.45f, dist, playerId, 0xFFFF, text);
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

    // Match local or remote ped
    CPed *ped = SampWorldPools::GetRemotePlayerPed(playerId);
    if (!ped) ped = (CPed *)LocalPed();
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
    SampWorldPools::SetPedAttachedObject(ped, slot, true, (int)modelId, (int)boneId, offset, rot, scale);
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

}  // namespace

void RegisterWorldRpcs(RakClientInterface *rak) {
    if (!rak) return;
    InitMapIcons();
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrHaveSomeMoney, RPC_OnGiveMoney);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrResetMoney, RPC_OnResetMoney);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerWantedLevel, RPC_OnSetWantedLevel);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetWeaponAmmo, RPC_OnSetWeaponAmmo);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetSpecialAction, RPC_OnSetSpecialAction);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerName, RPC_OnSetPlayerName);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrCreateExplosion, RPC_OnCreateExplosion);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrPlaySound, RPC_OnPlaySound);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetMapIcon, RPC_OnSetMapIcon);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrDisableMapIcon, RPC_OnDisableMapIcon);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrRemoveBuilding, RPC_OnRemoveBuilding);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrMoveObject, RPC_OnMoveObject);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrStopObject, RPC_OnStopObject);
    rak->RegisterAsRemoteProcedureCall(&RPC_VehicleParamsEx, RPC_OnVehicleParamsEx);
    rak->RegisterAsRemoteProcedureCall(&RPC_EnterVehicle, RPC_OnRemoteEnterVehicle);
    rak->RegisterAsRemoteProcedureCall(&RPC_ExitVehicle, RPC_OnRemoteExitVehicle);
    rak->RegisterAsRemoteProcedureCall(&RPC_ChatBubble, RPC_OnChatBubble);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetWorldBounds, RPC_OnSetWorldBounds);
    rak->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerAttachedObject, RPC_OnSetPlayerAttachedObject);
    rak->RegisterAsRemoteProcedureCall(&RPC_ConnectionRejected, RPC_OnConnectionRejected);
}

void TickWorldRpcs(uint32_t frame) {
    TickMovingObjects();
    TickChatBubbles();
    TickWorldBounds();
    // Re-hide removed map objects that streamed back in from dummies (~1 Hz).
    if ((frame % 60) == 0) {
        for (int i = 0; i < g_removedCount; ++i) ApplyRemovalToWorld(g_removed[i], true);
    }
}

void ResetWorldRpcs() {
    InitMapIcons();
    for (int i = 0; i < kMaxMapIcons; ++i) ClearMapIcon(i);
    for (int i = 0; i < SampWorldPools::kMaxObjects; ++i) g_moving[i].active = false;
    for (int i = 0; i < SampWorldPools::kMaxPlayers; ++i) g_bubbleExpire[i] = 0;
    g_boundsActive = false;
    g_handsUp = false;
    g_removedCount = 0;
}

}  // namespace samp
