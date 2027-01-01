#include "SampWorldPools.h"
#include "SampAnimTable.h"
#include "samp_engine_hooks.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "../../../thirdparty/imgui/imstb_truetype.h"

#if defined(__ANDROID__)
#include <android/log.h>
#define POOL_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASASampPools", __VA_ARGS__)
#define POOL_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "GTASASampPools", __VA_ARGS__)
#else
#define POOL_LOGI(...) do { printf("[GTASASampPools] " __VA_ARGS__); printf("\n"); } while (0)
#define POOL_LOGW(...) do { fprintf(stderr, "[GTASASampPools] " __VA_ARGS__); fprintf(stderr, "\n"); } while (0)
#endif

#include "Code/Animation/AnimManager.h"
#include "Code/Animation/RpAnimBlend.h"
#include "Code/Collision/ColModel.h"
#include "Code/Control/carctrl.h"
#include "Code/Core/Camera.h"
#include "Code/Core/ModelIds.h"
#include "Code/Core/Pools.h"
#include "Code/Core/World.h"
#include "Code/Event/Events.h"
#include "Code/FrontEnd/Radar.h"
#include "Code/Effects/fx.h"
#include "Code/Maths/Quaternion.h"
#include "Code/ModelInfo/ModelInfo.h"
#include "Code/ModelInfo/VehicleModelInfo.h"
#include "Code/Objects/CutsceneObject.h"
#include "Code/Objects/Object.h"
#include "Code/Objects/ObjectData.h"
#include "Code/RwStuff/handy.h"
#include "Code/RwStuff/TxdStore.h"
#include "Code/Peds/CivilianPed.h"
#include "Code/Peds/Ped.h"
#include "Code/Peds/PedIntelligence.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Renderer/Sprite.h"
#include "Code/Renderer/Streaming.h"
#include "Code/Task/TaskAnims.h"
#include "Code/Task/TaskAttack.h"
#include "Code/Task/TaskCar.h"
#include "Code/Task/TaskCarAccessories.h"
#include "Code/Task/TaskJumpFall.h"
#include "Code/Task/TaskSecondary.h"
#include "Code/Vehicles/Automobile.h"
#include "Code/Vehicles/Bike.h"
#include "Code/Vehicles/Heli.h"
#include "Code/Vehicles/Planes.h"
#include "Code/Vehicles/train.h"
#include "Code/Vehicles/Vehicle.h"
#include "Code/Weapons/WeaponInfo.h"
#include "RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "RWMBR/SDK/src/baimras.h"
#include "RWMBR/SDK/src/plcore/bamatrix.h"
#include "RWMBR/SDK/plugin/hanim/rphanim.h"
#include "RWMBR/SDK/include/mbr/rpskin.h"

#include "ui/SampOverlay.h"

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;

struct RemotePlayerSlot {
    bool connected = false;
    bool isNpc = false;
    bool streamedIn = false;
    char name[32] = {};
    uint32_t color = 0xFFFFFFFF;
    uint32_t skin = 0;
    uint8_t team = 255;
    bool showNameTag = true;
    int32_t score = 0;
    uint32_t ping = 0;
    CPed *ped = nullptr;
    int32 pedHandle = -1;

    // Sync state for smooth interpolation
    bool hasSync = false;
    bool isDead = false;
    float deathTime = 0.0f;
    float lastSyncTime = 0.0f;
    float syncedPos[3] = {};
    float targetPos[3] = {};
    float lastSectorPos[3] = {};
    float moveSpeed[3] = {};
    float targetHeading = 0.0f;
    float smoothSpeed = 0.0f;
    uint16_t inVehicleId = 0xFFFF;
    uint8_t seatId = 0;
    uint16_t surfVehicleId = 0xFFFF;
    float surfOffsets[3] = {};
    uint8_t currentWeapon = 0;
    uint16_t lastKeys = 0;
    bool hasMoveInput = false;
    uint8_t specialAction = 0;
    uint16_t lastAnimId = 0;
    uint16_t lastAnimFlags = 0;
    bool playingSyncedAnim = false;
    bool playingPartialAnim = false;
    bool isDucking = false;
    bool isDriveBy = false;
    bool aimingGun = false;
    float lastMeleeTime = 0.0f;
    float lastSyncedMeleeAnimTime = -10.0f;
    float lastMeleeHitTime = -10.0f;
    float meleeSwingUntil = -10.0f;
    bool meleeSwingHitConsumed = true;
    uint8_t meleeComboIdx = 0;
    bool hasAim = false;
    SampAimSyncData aim{};
    int lastMoveState = PEDMOVE_STILL;
    float enteringVehicleUntil = -10.0f;
    float exitingVehicleUntil = -10.0f;
    float lastGunFireTime = -10.0f;
    int32_t radarBlip = -1;
};

struct VehicleSlot {
    bool active = false;
    int modelId = 0;
    CVehicle *veh = nullptr;
    int32 vehHandle = -1;
    bool hasSync = false;
    float spawnPos[3] = {};
    float spawnRotZ = 0.0f;
    float targetPos[3] = {};
    float targetQuat[4] = {1.0f, 0.0f, 0.0f, 0.0f}; // w, x, y, z (SA-MP wire order)
    float moveSpeed[3] = {};
    float steerAngle = 0.0f;
    float bikeLeanFwd = 0.0f;
    float gasPedal = 0.0f;
    float brakePedal = 0.0f;
    bool nitroActive = false;
    float lastSyncTime = 0.0f;
    float lastSectorPos[3] = {};
    bool hornOn = false;
    bool reportedDestroyed = false;
};

constexpr int kMaxObjectMaterials = 16;

struct ObjectMaterialOverride {
    bool active = false;
    bool ownedTex = false;
    RwTexture *tex = nullptr;
    bool hasColor = false;
    RwRGBA color;
};

struct ObjectSlot {
    bool active = false;
    int modelId = 0;
    CObject *obj = nullptr;
    int32 objHandle = -1;
    float currentRot[3] = {};
    float drawDistance = 0.0f;
    bool noCameraCol = false;
    bool attachedToPlayer = false;
    bool attachedToLocal = false;
    uint16_t attachPlayerId = 0xFFFF;
    uint16_t attachVehicleId = 0xFFFF;
    uint16_t attachObjectId = 0xFFFF;
    bool attachSyncRot = true;
    float attachOffset[3] = {};
    float attachRot[3] = {};
    bool hasAnyMaterial = false;
    ObjectMaterialOverride materials[kMaxObjectMaterials];
};

struct ActorSlot {
    bool active = false;
    int skinId = 0;
    bool invulnerable = true;
    CPed *ped = nullptr;
    int32 pedHandle = -1;
};

struct GangZoneSlot {
    bool active = false;
    float minX = 0.0f, minY = 0.0f, maxX = 0.0f, maxY = 0.0f;
    uint32_t color = 0;
    bool flashing = false;
    uint32_t flashColor = 0;
};

static CPed *GetValidActorPed(ActorSlot &s) {
    if (!s.ped || s.pedHandle < 0) return nullptr;
    CPed *p = CPools::GetPed(s.pedHandle);
    if (p != s.ped) {
        s.ped = nullptr;
        s.pedHandle = -1;
        return nullptr;
    }
    return p;
}

static CPed *GetValidPed(RemotePlayerSlot &s) {
    if (!s.ped || s.pedHandle < 0) return nullptr;
    CPed *p = CPools::GetPed(s.pedHandle);
    if (p != s.ped) {
        s.ped = nullptr;
        s.pedHandle = -1;
        return nullptr;
    }
    return p;
}

static CVehicle *GetValidVehicle(VehicleSlot &s) {
    if (!s.veh || s.vehHandle < 0) return nullptr;
    CVehicle *v = CPools::GetVehicle(s.vehHandle);
    if (v != s.veh) {
        s.veh = nullptr;
        s.vehHandle = -1;
        return nullptr;
    }
    return v;
}

static CObject *GetValidObject(ObjectSlot &s) {
    if (!s.obj || s.objHandle < 0) return nullptr;
    CObject *o = CPools::GetObject(s.objHandle);
    if (o != s.obj) {
        s.obj = nullptr;
        s.objHandle = -1;
        return nullptr;
    }
    return o;
}

struct TextLabel3DSlot {
    bool active = false;
    uint32_t color = 0xFFFFFFFF;
    float pos[3] = {};
    float drawDist = 50.0f;
    bool testLOS = false;
    uint16_t attachPlayerId = 0xFFFF;
    uint16_t attachVehicleId = 0xFFFF;
    char text[384] = {};
};

constexpr int kMaxTextLabels3D = 2048 + SampWorldPools::kMaxPlayers;  // 0..2047 server labels, 2048+playerId chat bubbles
constexpr int kMaxPickups = 4096;
constexpr int kMaxAttachedObjects = 256;

struct AttachedObjectSlot {
    bool active = false;
    CPed *ped = nullptr;
    int32 pedHandle = -1;
    uint32_t slot = 0;
    int modelId = 0;
    int sampBone = 1;
    int internalBone = 3;
    float offset[3] = {};
    float rot[3] = {};
    float scale[3] = {1.0f, 1.0f, 1.0f};
    uint32_t materialColor1 = 0;
    uint32_t materialColor2 = 0;
    CObject *obj = nullptr;
    int32 objHandle = -1;
};

struct CheckpointState {
    bool active = false;
    float pos[3] = {};
    float radius = 3.0f;
};

struct RaceCheckpointState {
    bool active = false;
    uint8_t type = 0;
    float pos[3] = {};
    float nextPos[3] = {};
    float radius = 5.0f;
};

struct PickupSlot {
    bool active = false;
    int32_t modelId = 0;
    int32_t type = 0;
    float pos[3] = {};
    CObject *obj = nullptr;
    int32 objHandle = -1;
    float cooldown = 0.0f;
};

static CObject *GetValidPickupObj(PickupSlot &s) {
    if (!s.obj || s.objHandle < 0) return nullptr;
    CObject *o = CPools::GetObject(s.objHandle);
    if (o != s.obj) {
        s.obj = nullptr;
        s.objHandle = -1;
        return nullptr;
    }
    return o;
}

RemotePlayerSlot g_players[SampWorldPools::kMaxPlayers];
VehicleSlot g_vehicles[SampWorldPools::kMaxVehicles];
ObjectSlot g_objects[SampWorldPools::kMaxObjects];
ActorSlot g_actors[SampWorldPools::kMaxActors];
GangZoneSlot g_gangZones[SampWorldPools::kMaxGangZones];
TextLabel3DSlot g_labels3D[kMaxTextLabels3D];
PickupSlot g_pickups[kMaxPickups];
AttachedObjectSlot g_attached[kMaxAttachedObjects];
CheckpointState g_checkpoint;
RaceCheckpointState g_raceCheckpoint;
SampWorldPools::SampPickupTriggerFn g_onPickupTrigger = nullptr;
float g_worldAnimTime = 0.0f;
SampWorldPools::RemoteMeleeHitCallback g_onRemoteMeleeHit = nullptr;
bool g_disableRemoteVehCollisions = false;

int g_streamedPlayerCount = 0;
int g_vehicleCount = 0;
int g_objectCount = 0;

static bool IsFinitePos(float x, float y, float z) {
    return isfinite(x) && isfinite(y) && isfinite(z) &&
           fabsf(x) < 20000.0f && fabsf(y) < 20000.0f && fabsf(z) < 20000.0f;
}

static bool EnsureModelLoaded(int modelId, bool requireColModel = false) {
    if (modelId < 0 || modelId >= 20000) return false;
    CBaseModelInfo *mi = CModelInfo::GetModelInfo(modelId);
    if (!mi) return false;

    if (!CStreaming::HasModelLoaded(modelId)) {
        if (!CStreaming::HasValidStreamEntry(modelId)) {
            return false;
        }
        // Animated clumps (e.g. reallife.ide `anim` entries like prop_clover -> animobj.ifp)
        // cannot load until their IFP is loaded, and GetNextFileOnCd blocks all IFPs until MODEL_MALE01 (0) is loaded.
        int32 animIdx = (int32)mi->GetAnimFileIndex();
        if (animIdx >= 0 && animIdx < (RESOURCE_ID_RRR - RESOURCE_ID_IFP)) {
            if (!CStreaming::HasModelLoaded(0) && CStreaming::HasValidStreamEntry(0)) {
                CStreaming::RequestModel(0, STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
                CStreaming::LoadAllRequestedModels(true);
            }
            if (!CStreaming::HasModelLoaded(animIdx + RESOURCE_ID_IFP) &&
                CStreaming::HasValidStreamEntry(animIdx + RESOURCE_ID_IFP)) {
                CStreaming::RequestAnimations(animIdx, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                CStreaming::LoadAllRequestedModels(true);
            }
        }
        CStreaming::RequestModel(modelId, STRFLAG_MISSION_REQUIRED | STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(true);
    }
    if (!CStreaming::HasModelLoaded(modelId)) {
        return false;
    }
    if (requireColModel && !mi->HasColModel()) {
        // Visual-only custom objects (e.g. garage marker model 15391 mn_deposit_anim)
        // have a valid DFF/TXD/IFP but no .col entry. Attach a shared non-collidable
        // bounding-box CColModel so CWorld::Add / GetBoundCentre never null-deref and
        // the object renders normally in-world.
        static CColModel s_fallbackVisualCol;
        static bool s_fallbackColInited = false;
        if (!s_fallbackColInited) {
            s_fallbackColInited = true;
            s_fallbackVisualCol.SetBoundBoxMin(CVector(-2.0f, -2.0f, -2.0f));
            s_fallbackVisualCol.SetBoundBoxMax(CVector(2.0f, 2.0f, 2.0f));
            s_fallbackVisualCol.SetBoundOffset(CVector(0.0f, 0.0f, 0.0f));
            s_fallbackVisualCol.SetBoundRadius(3.5f);
            s_fallbackVisualCol.m_hasCollisionVolumes = 0;
            s_fallbackVisualCol.m_pColData = nullptr;
        }
        mi->SetColModel(&s_fallbackVisualCol, false);
        POOL_LOGI("EnsureModelLoaded: attached fallback visual CColModel for model %d", modelId);
    }
    return true;
}

static float QuatToHeadingRad(const float q[4]) {
    // SA-MP wire quaternion is (w, x, y, z) conjugate of GTA CQuaternion
    float w = q[0], x = -q[1], y = -q[2], z = -q[3];
    float sinyCosp = 2.0f * (w * z + x * y);
    float cosyCosp = 1.0f - 2.0f * (y * y + z * z);
    return atan2f(sinyCosp, cosyCosp);
}

static void ApplySampQuatToMatrix(CMatrix &mat, const float sampQ[4]) {
    // SA-MP wire quaternion (w, x, y, z) is the conjugate of GTA's CQuaternion (x, y, z, w)
    CQuaternion q(-sampQ[1], -sampQ[2], -sampQ[3], sampQ[0]);
    if (q.GetLengthSquared() < 0.0001f) return;
    q.Normalise();
    RwMatrix rwMat;
    q.Get(&rwMat);
    mat.xx = rwMat.right.x; mat.yx = rwMat.right.y; mat.zx = rwMat.right.z;
    mat.xy = rwMat.up.x;    mat.yy = rwMat.up.y;    mat.zy = rwMat.up.z;
    mat.xz = rwMat.at.x;    mat.yz = rwMat.at.y;    mat.zz = rwMat.at.z;
}

} // namespace

namespace SampWorldPools {

void ResetAll() {
    for (int i = 0; i < kMaxPlayers; ++i) {
        if (g_players[i].radarBlip >= 0) CRadar::ClearBlip(g_players[i].radarBlip);
        RemoveRemotePlayer((uint16_t)i);
        g_players[i] = RemotePlayerSlot{};
    }
    for (int i = 0; i < kMaxVehicles; ++i) {
        RemoveVehicle((uint16_t)i);
        g_vehicles[i] = VehicleSlot{};
    }
    for (int i = 0; i < kMaxObjects; ++i) {
        DestroyObject((uint16_t)i);
        g_objects[i] = ObjectSlot{};
    }
    for (int i = 0; i < kMaxActors; ++i) {
        DestroyActor((uint16_t)i);
        g_actors[i] = ActorSlot{};
    }
    for (int i = 0; i < kMaxGangZones; ++i) {
        g_gangZones[i] = GangZoneSlot{};
    }
    for (int i = 0; i < kMaxTextLabels3D; ++i) {
        g_labels3D[i] = TextLabel3DSlot{};
    }
    for (int i = 0; i < kMaxPickups; ++i) {
        DestroyPickup(i);
        g_pickups[i] = PickupSlot{};
    }
    for (int i = 0; i < kMaxAttachedObjects; ++i) {
        if (g_attached[i].obj) {
            if (CObject *o = CPools::GetObjectPool().GetAt(g_attached[i].objHandle)) {
                CWorld::Remove(o);
                o->RemoveFromMovingList();
                delete o;
            }
        }
        g_attached[i] = AttachedObjectSlot{};
    }
    g_checkpoint = CheckpointState{};
    g_raceCheckpoint = RaceCheckpointState{};
    g_disableRemoteVehCollisions = false;
    g_streamedPlayerCount = 0;
    g_vehicleCount = 0;
    g_objectCount = 0;
}

void OnServerJoin(uint16_t playerId, uint32_t color, bool isNpc, const char *name) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &slot = g_players[playerId];
    slot.connected = true;
    slot.isNpc = isNpc;
    slot.color = color;
    if (name) {
        strncpy(slot.name, name, sizeof(slot.name) - 1);
        slot.name[sizeof(slot.name) - 1] = '\0';
    }
}

void SetPlayerName(uint16_t playerId, const char *name) {
    if (playerId >= kMaxPlayers || !name) return;
    RemotePlayerSlot &slot = g_players[playerId];
    strncpy(slot.name, name, sizeof(slot.name) - 1);
    slot.name[sizeof(slot.name) - 1] = '\0';
}

void OnServerQuit(uint16_t playerId) {
    if (playerId >= kMaxPlayers) return;
    if (g_players[playerId].radarBlip >= 0) {
        CRadar::ClearBlip(g_players[playerId].radarBlip);
        g_players[playerId].radarBlip = -1;
    }
    RemoveRemotePlayer(playerId);
    g_players[playerId].connected = false;
    g_players[playerId].name[0] = '\0';
}

void AddRemotePlayer(uint16_t playerId, uint8_t team, uint32_t skin,
                     float x, float y, float z, float rotZ, uint32_t color) {
    if (playerId >= kMaxPlayers) return;
    if (!IsFinitePos(x, y, z)) return;

    // Clean up existing ped if re-streaming
    RemoveRemotePlayer(playerId);

    if (skin == 74 || skin > 311) skin = 0;
    auto isSafePedModel = [](int id) -> bool {
        if (!EnsureModelLoaded(id)) return false;
        CBaseModelInfo *mi = CModelInfo::GetModelInfo(id);
        return mi && mi->GetModelType() == 7 && mi->GetRwObject() != nullptr;
    };
    if (!isSafePedModel((int)skin)) {
        skin = 0;
        if (!isSafePedModel(0)) return;
    }

    CPed *ped = new CCivilianPed(PEDTYPE_CIVMALE, skin);
    if (!ped) return;
    if (SampHook_UseCJWalk()) {
        ped->m_motionAnimGroup = ANIM_PLAYER_PED;
    }
    ped->m_nWeaponSkill = WEAPONSKILL_PRO;

    ped->SetCharCreatedBy(2); // MISSION_CHAR (prevent GTA traffic AI from despawning)
    // Disable GTA:SA civilian AI event reactions (cower/flee/react/attractor) so remote
    // players never play random ambient animations while walking or standing near events.
    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        intel->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
        intel->SetPedDecisionMakerTypeInGroup(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
    }
    // Remote players are 100% server-authoritative: never let local GTA:SA physics,
    // collisions, fire, explosions, melee, or drowning kill a remote player ped.
    ped->m_nHealth = 100.0f;
    ped->m_nPhysicalFlags.bNotDamagedByBullets = 1;
    ped->m_nPhysicalFlags.bNotDamagedByFlames = 1;
    ped->m_nPhysicalFlags.bNotDamagedByCollisions = 1;
    ped->m_nPhysicalFlags.bNotDamagedByMelee = 1;
    ped->m_nPhysicalFlags.bIgnoresExplosions = 1;
    ped->m_nPedFlags.bDrownsInWater = 0;
    ped->m_nPedFlags.bNoCriticalHits = 1;
    ped->m_nPedFlags.bStayInSamePlace = 1;
    ped->Teleport(CVector(x, y, z), false);
    float rad = rotZ * kDegToRad;
    ped->SetHeading(rad);
    ped->m_fCurrentHeading = rad;
    ped->m_fDesiredHeading = rad;
    CWorld::Add(ped);

    RemotePlayerSlot &slot = g_players[playerId];
    slot.connected = true;
    slot.streamedIn = true;
    slot.isDead = false;
    slot.deathTime = 0.0f;
    slot.lastSyncTime = g_worldAnimTime;
    slot.team = team;
    slot.showNameTag = true;
    slot.skin = skin;
    slot.color = color;
    slot.ped = ped;
    slot.pedHandle = CPools::GetPedRef(ped);
    slot.hasSync = true;
    slot.syncedPos[0] = x;
    slot.syncedPos[1] = y;
    slot.syncedPos[2] = z;
    slot.targetPos[0] = x;
    slot.targetPos[1] = y;
    slot.targetPos[2] = z;
    slot.lastSectorPos[0] = x;
    slot.lastSectorPos[1] = y;
    slot.lastSectorPos[2] = z;
    slot.moveSpeed[0] = 0.0f;
    slot.moveSpeed[1] = 0.0f;
    slot.moveSpeed[2] = 0.0f;
    slot.targetHeading = rad;
    slot.smoothSpeed = 0.0f;
    slot.inVehicleId = 0xFFFF;
    slot.currentWeapon = 0;
    slot.lastKeys = 0;
    slot.hasMoveInput = false;
    slot.specialAction = 0;
    slot.lastAnimId = 0;
    slot.lastAnimFlags = 0;
    slot.playingSyncedAnim = false;
    slot.playingPartialAnim = false;
    slot.isDucking = false;
    slot.isDriveBy = false;
    slot.aimingGun = false;
    slot.lastMeleeTime = -10.0f;
    slot.lastSyncedMeleeAnimTime = -10.0f;
    slot.lastMeleeHitTime = -10.0f;
    slot.meleeSwingUntil = -10.0f;
    slot.meleeSwingHitConsumed = true;
    slot.lastMoveState = PEDMOVE_STILL;
    slot.enteringVehicleUntil = -10.0f;
    slot.exitingVehicleUntil = -10.0f;
    slot.lastGunFireTime = -10.0f;
    g_streamedPlayerCount++;

    POOL_LOGI("Streamed IN player %u ('%s') skin=%u at (%.1f, %.1f, %.1f) [total=%d]",
              playerId, slot.name, skin, x, y, z, g_streamedPlayerCount);
}

static void ClearPedAttachedObjects(CPed *ped) {
    if (!ped) return;
    for (int i = 0; i < kMaxAttachedObjects; ++i) {
        if (g_attached[i].active && g_attached[i].ped == ped) {
            if (g_attached[i].objHandle >= 0) {
                if (CObject *o = CPools::GetObject(g_attached[i].objHandle)) {
                    CWorld::Remove(o);
                    o->RemoveFromMovingList();
                    delete o;
                }
            }
            g_attached[i] = AttachedObjectSlot{};
        }
    }
}

void RemoveRemotePlayer(uint16_t playerId) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &slot = g_players[playerId];
    if (slot.ped) {
        ClearPedAttachedObjects(slot.ped);
        CPed *validPed = GetValidPed(slot);
        if (validPed) {
            if (slot.inVehicleId < kMaxVehicles) {
                CVehicle *v = GetValidVehicle(g_vehicles[slot.inVehicleId]);
                if (v) {
                    if (v->pDriver == validPed) v->RemoveDriver(false);
                    else v->RemovePassenger(validPed);
                }
            }
            CWorld::Remove(validPed);
            delete validPed;
        }
        slot.ped = nullptr;
        slot.pedHandle = -1;
        if (g_streamedPlayerCount > 0) g_streamedPlayerCount--;
    }
    slot.streamedIn = false;
    slot.isDead = false;
    slot.hasSync = false;
    slot.inVehicleId = 0xFFFF;
}

static void EquipPedWeapon(CPed *ped, uint8_t weaponId) {
    if (!ped) return;
    if (weaponId == 0 || weaponId > 46) {
        ped->SetCurrentWeapon(WEAPONTYPE_UNARMED);
        return;
    }
    CWeaponInfo *wi = CWeaponInfo::GetWeaponInfo((eWeaponType)weaponId, 1);
    if (wi) {
        int m1 = wi->GetModelId();
        int m2 = wi->GetModelId2();
        if (m1 > 0) EnsureModelLoaded(m1);
        if (m2 > 0) EnsureModelLoaded(m2);
    }
    ped->GiveWeapon((eWeaponType)weaponId, 9999, true);
    ped->SetCurrentWeapon((eWeaponType)weaponId);
}

void PutPedInVehicle(CPed *ped, uint16_t vehicleId, uint8_t seatId) {
    if (!ped || vehicleId >= kMaxVehicles) return;
    CVehicle *veh = GetValidVehicle(g_vehicles[vehicleId]);
    if (!veh) return;

    if (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle == veh) {
        bool alreadyRightRole = (seatId == 0) ? (veh->pDriver == ped) : (veh->pDriver != ped);
        if (alreadyRightRole) return;
    }
    if (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle) {
        RemovePedFromVehicle(ped);
    }

    // Clear any in-progress enter-car / walk / run tasks & locomotion before warping into seat
    // so remote drivers/passengers never stay stuck running inside the vehicle.
    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        intel->FlushImmediately(false);
    }
    ClearPlayerAnimations(ped);
    ped->SetMoveState(PEDMOVE_STILL);
    ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);

    if (seatId == 0) {
        if (veh->pDriver && veh->pDriver != ped && veh->pDriver != CWorld::Players[0].pPed) {
            RemovePedFromVehicle(veh->pDriver);
        }
        CTaskSimpleCarSetPedInAsDriver task(veh, nullptr);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(ped);
    } else {
        // Door IDs for passenger seats: 8=front-right, 11=rear-left, 9=rear-right
        static const int kSeatDoors[3] = {8, 11, 9};
        int door = (seatId >= 1 && seatId <= 3) ? kSeatDoors[seatId - 1] : 8;
        CTaskSimpleCarSetPedInAsPassenger task(veh, door, nullptr);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(ped);
    }
}

void RemovePedFromVehicle(CPed *ped) {
    if (!ped || !ped->m_nPedFlags.bInVehicle || !ped->m_pMyVehicle) return;
    CVehicle *veh = ped->m_pMyVehicle;
    CTaskSimpleCarSetPedOut task(veh, 0, false);
    task.ProcessPed(ped);
    if (veh->pDriver == nullptr && veh != FindPlayerVehicle(-1, false)) {
        veh->SetEngineOn(false);
        veh->SetStatus(STATUS_ABANDONED);
    }
}

void SetRemotePlayerSkin(uint16_t playerId, uint32_t skin) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &slot = g_players[playerId];
    slot.skin = skin;
    CPed *ped = GetValidPed(slot);
    if (ped && skin <= 311 && skin != 74) {
        if (ped->GetModelIndex() == (int)skin && ped->m_pRwObject) {
            if (SampHook_UseCJWalk()) ped->m_motionAnimGroup = ANIM_PLAYER_PED;
            return;
        }
        if (EnsureModelLoaded((int)skin)) {
            CBaseModelInfo *mi = CModelInfo::GetModelInfo((int)skin);
            if (mi && mi->GetModelType() == 7 && mi->GetRwObject() != nullptr) {
                uint8_t curWpn = slot.currentWeapon;
                ped->RemoveWeaponModel(-1);
                ped->DeleteRwObject();
                ped->m_nModelIndex = -1;
                ped->SetModelIndex(skin);
                if (SampHook_UseCJWalk()) {
                    ped->m_motionAnimGroup = ANIM_PLAYER_PED;
                }
                if (curWpn > 0 && curWpn <= 46) {
                    EquipPedWeapon(ped, curWpn);
                }
            }
        }
    }
}

void SetRemotePlayerColor(uint16_t playerId, uint32_t color) {
    if (playerId >= kMaxPlayers) return;
    g_players[playerId].color = color;
}

uint8_t GetRemotePlayerTeam(uint16_t playerId) {
    if (playerId >= kMaxPlayers) return 255;
    return g_players[playerId].team;
}

void SetRemotePlayerTeam(uint16_t playerId, uint8_t team) {
    if (playerId >= kMaxPlayers) return;
    g_players[playerId].team = team;
}

void SetRemotePlayerShowNameTag(uint16_t playerId, bool show) {
    if (playerId >= kMaxPlayers) return;
    g_players[playerId].showNameTag = show;
}

static bool IsPartialAnimation(const char *lib, const char *name) {
    if (!name || !name[0]) return false;
    size_t nlen = strlen(name);
    if ((nlen >= 5 && strcasecmp(name + nlen - 5, "_part") == 0) ||
        (nlen >= 7 && strcasecmp(name + nlen - 7, "_prtial") == 0) ||
        strncasecmp(name, "prtial_", 7) == 0) {
        return true;
    }
    if (strcasecmp(name, "fighta_m") == 0 ||
        strcasecmp(name, "fightb_m") == 0 ||
        strcasecmp(name, "fightc_m") == 0 ||
        strcasecmp(name, "fightd_m") == 0 ||
        strcasecmp(name, "handsup") == 0 ||
        strcasecmp(name, "phone_in") == 0 ||
        strcasecmp(name, "phone_out") == 0 ||
        strcasecmp(name, "phone_talk") == 0 ||
        strcasecmp(name, "shp_handsup_scr") == 0 ||
        strcasecmp(name, "dnk_stndM_loop") == 0 ||
        strncasecmp(name, "M_smk_", 6) == 0 ||
        strcasecmp(name, "fucku") == 0 ||
        strcasecmp(name, "xpressscratch") == 0) {
        return true;
    }
    (void)lib;
    return false;
}

static void AbortSecondaryTask(CPed *ped, int slotIdx) {
    if (!ped || !ped->GetPedIntelligence()) return;
    CTaskManager *tm = ped->GetPedIntelligence()->GetTaskManager();
    if (CTask *sec = tm->GetTaskSecondary(slotIdx)) {
        sec->MakeAbortable(ped, CTask::ABORT_PRIORITY_IMMEDIATE, nullptr);
    }
    tm->SetTaskSecondary(nullptr, slotIdx);
}

void OnRemotePlayerDeath(uint16_t playerId) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &slot = g_players[playerId];
    slot.isDead = true;
    slot.deathTime = g_worldAnimTime;
    slot.aimingGun = false;
    slot.isDucking = false;
    slot.isDriveBy = false;
    slot.playingSyncedAnim = false;
    slot.playingPartialAnim = false;
    CPed *ped = GetValidPed(slot);
    if (ped) {
        if (ped->m_nPedFlags.bInVehicle) {
            RemovePedFromVehicle(ped);
            slot.inVehicleId = 0xFFFF;
        }
        AbortSecondaryTask(ped, CTaskManager::TASK_SECONDARY_ATTACK);
        AbortSecondaryTask(ped, CTaskManager::TASK_SECONDARY_DUCK);
        ped->m_nPedFlags.bIsDucking = 0;
        ped->m_nHealth = 0.0f;
        ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        ped->m_nPhysicalFlags.bDoGravity = 1;
        ApplyPlayerAnimation(ped, "PED", "KO_shot_front", 4.0f, false, false, false, true, 0);
    }
}

void ApplyRemoteOnFootSync(uint16_t playerId, const SampOnFootSyncData &sync, bool hasAnim) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &slot = g_players[playerId];
    CPed *ped = GetValidPed(slot);
    if (!ped || !IsFinitePos(sync.pos[0], sync.pos[1], sync.pos[2])) return;

    // Keep dead remote corpses down instead of letting stale in-flight OnFootSync packets
    // resurrect them upright. Only auto-revive if the player healed/respawned >= 1.0s after death.
    if (slot.isDead) {
        float dx = sync.pos[0] - slot.syncedPos[0];
        float dy = sync.pos[1] - slot.syncedPos[1];
        float dz = sync.pos[2] - slot.syncedPos[2];
        bool warpedAway = (dx * dx + dy * dy + dz * dz) > 9.0f;
        if ((g_worldAnimTime - slot.deathTime) >= 1.0f && (sync.health >= 25 || warpedAway)) {
            slot.isDead = false;
            ClearPlayerAnimations(ped);
        } else {
            return;
        }
    }

    if (slot.inVehicleId != 0xFFFF || ped->m_nPedFlags.bInVehicle) {
        if (g_worldAnimTime > slot.exitingVehicleUntil) {
            RemovePedFromVehicle(ped);
            slot.inVehicleId = 0xFFFF;
        }
    }

    slot.hasSync = true;
    slot.lastSyncTime = g_worldAnimTime;
    slot.syncedPos[0] = sync.pos[0];
    slot.syncedPos[1] = sync.pos[1];
    slot.syncedPos[2] = sync.pos[2];
    slot.targetPos[0] = sync.pos[0];
    slot.targetPos[1] = sync.pos[1];
    slot.targetPos[2] = sync.pos[2];
    slot.moveSpeed[0] = sync.moveSpeed[0];
    slot.moveSpeed[1] = sync.moveSpeed[1];
    slot.moveSpeed[2] = sync.moveSpeed[2];
    slot.targetHeading = QuatToHeadingRad(sync.quat);
    bool validSurf = (sync.surfInfo >= 1 && sync.surfInfo < kMaxVehicles + kMaxObjects) &&
                     isfinite(sync.surfOffsets[0]) && isfinite(sync.surfOffsets[1]) && isfinite(sync.surfOffsets[2]) &&
                     fabsf(sync.surfOffsets[0]) <= 15.0f && fabsf(sync.surfOffsets[1]) <= 15.0f &&
                     fabsf(sync.surfOffsets[2]) <= 15.0f;
    slot.surfVehicleId = validSurf ? sync.surfInfo : 0xFFFF;
    if (validSurf) {
        slot.surfOffsets[0] = sync.surfOffsets[0];
        slot.surfOffsets[1] = sync.surfOffsets[1];
        slot.surfOffsets[2] = sync.surfOffsets[2];
    } else {
        slot.surfOffsets[0] = slot.surfOffsets[1] = slot.surfOffsets[2] = 0.0f;
    }

    // Only RPC_WorldPlayerDeath (OnRemotePlayerDeath) should kill a remote ped;
    // avoid killing them locally if compressed health nibble rounds down to 0.
    ped->m_nHealth = (sync.health > 0) ? (float)sync.health : 1.0f;
    ped->m_nArmour = (float)sync.armour;

    if (sync.currentWeapon != slot.currentWeapon) {
        slot.currentWeapon = sync.currentWeapon;
        EquipPedWeapon(ped, sync.currentWeapon);
    }

    // Apply special actions (jetpack, handsup, dance, cuffed, carry, drink/smoke, crouch)
    if (sync.specialAction != slot.specialAction) {
        uint8_t prevAct = slot.specialAction;
        slot.specialAction = sync.specialAction;
        if (prevAct == 2 && sync.specialAction != 2) {
            if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
                if (CTaskSimpleJetPack *jp = intel->GetTaskJetPack()) {
                    jp->MakeAbortable(ped, CTask::ABORT_PRIORITY_IMMEDIATE, nullptr);
                    intel->GetTaskManager()->SetTask(nullptr, CTaskManager::TASK_PRIORITY_PRIMARY, true);
                }
            }
            ClearPlayerAnimations(ped);
        }
        switch (sync.specialAction) {
            case 2: // SPECIAL_ACTION_USEJETPACK
                CStreaming::RequestModel(MODEL_JETPACK, STRFLAG_FORCE_LOAD);
                if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
                    if (!intel->GetTaskJetPack()) {
                        intel->AddTaskPrimary(new CTaskSimpleJetPack(nullptr, 10.0f, 0, nullptr), true);
                    }
                }
                break;
            case 5:  ApplyPlayerAnimation(ped, "DANCING", "DAN_LOOP_A", 4.0f, true, false, false, false, 0); break;
            case 6:  ApplyPlayerAnimation(ped, "DANCING", "DAN_LEFT_A", 4.0f, true, false, false, false, 0); break;
            case 7:  ApplyPlayerAnimation(ped, "DANCING", "DAN_RIGHT_A", 4.0f, true, false, false, false, 0); break;
            case 8:  ApplyPlayerAnimation(ped, "DANCING", "DNCE_M_A", 4.0f, true, false, false, false, 0); break;
            case 10: ApplyPlayerAnimation(ped, "PED", "handsup", 4.1f, false, false, false, true, 0); break;
            case 11: ApplyPlayerAnimation(ped, "PED", "phone_in", 4.0f, false, false, false, true, 0); break;
            case 20:
            case 22:
            case 23: ApplyPlayerAnimation(ped, "BAR", "dnk_stndM_loop", 4.0f, true, false, false, false, 0); break;
            case 21: ApplyPlayerAnimation(ped, "SMOKING", "M_smk_in", 4.0f, true, false, false, false, 0); break;
            case 24: ApplyPlayerAnimation(ped, "ROB_BANK", "shp_handsup_scr", 4.0f, false, false, false, true, 0); break;
            case 25: ApplyPlayerAnimation(ped, "CARRY", "crry_prtial", 4.1f, false, false, false, true, 0); break;
            case 0:
                if (prevAct >= 5) ClearPlayerAnimations(ped);
                break;
            default: break;
        }
    }

    // Apply crouch (SPECIAL_ACTION_DUCK = 1 or crouch anim IDs: weapon_crouch=1274,
    // guncrouchbwd=1158, guncrouchfwd=1159, crouch_roll_l=1069, crouch_roll_r=1070).
    // NOTE: Must use DUCK_SCRIPT_CONTROLLED (not 0/DUCK_STANDALONE which plays ANIM_STD_DUCK_COWER "hide"!).
    uint16_t effectiveAnimId = hasAnim ? sync.animId : slot.lastAnimId;
    bool isCrouchAnim = (effectiveAnimId == 1274 || effectiveAnimId == 1158 || effectiveAnimId == 1159 ||
                         effectiveAnimId == 1069 || effectiveAnimId == 1070);
    bool wantDuck = (sync.specialAction == 1) || isCrouchAnim;
    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        CTaskManager *tm = intel->GetTaskManager();
        CTask *curDuck = tm->GetTaskSecondary(CTaskManager::TASK_SECONDARY_DUCK);
        if (wantDuck) {
            if (!slot.isDucking || !curDuck || curDuck->GetTaskType() != CTaskTypes::TASK_SIMPLE_DUCK) {
                slot.isDucking = true;
                tm->SetTaskSecondary(new CTaskSimpleDuck(DUCK_SCRIPT_CONTROLLED, 0, -1),
                                     CTaskManager::TASK_SECONDARY_DUCK);
                curDuck = tm->GetTaskSecondary(CTaskManager::TASK_SECONDARY_DUCK);
            }
            // Trigger crouch-roll left/right if synced anim explicitly indicates a roll
            if (hasAnim && (sync.animId == 1069 || sync.animId == 1070) && sync.animId != slot.lastAnimId &&
                curDuck && curDuck->GetTaskType() == CTaskTypes::TASK_SIMPLE_DUCK) {
                ((CTaskSimpleDuck *)curDuck)->ControlDuckMove(
                    CVector2D(sync.animId == 1070 ? 1.0f : -1.0f, 0.0f));
            }
        } else if (slot.isDucking || curDuck != nullptr) {
            slot.isDucking = false;
            AbortSecondaryTask(ped, CTaskManager::TASK_SECONDARY_DUCK);
            ped->m_nPedFlags.bIsDucking = 0;
        }
    }

    // Apply jump edge trigger (KEY_JUMP = 32)
    if ((sync.keys & 32) && !(slot.lastKeys & 32) && !wantDuck) {
        if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
            if (!intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_JUMP)) {
                intel->AddTaskPrimary(new CTaskComplexJump(0), false);
            }
        }
    }

    // Synced SA-MP 1..1844 on-foot animations (skip standard locomotion/idle/facial/fall handled by engine)
    bool playedSyncedAttackAnim = false;
    bool fireJustPressed = ((sync.keys & 4) != 0) && ((slot.lastKeys & 4) == 0);
    auto isExplicitPedEmote = [](const char *n) -> bool {
        return strcasecmp(n, "handsup") == 0 ||
               strcasecmp(n, "cower") == 0 ||
               strcasecmp(n, "duck_cower") == 0 ||
               strcasecmp(n, "fucku") == 0 ||
               strcasecmp(n, "phone_in") == 0 ||
               strcasecmp(n, "phone_out") == 0 ||
               strcasecmp(n, "phone_talk") == 0 ||
               strcasecmp(n, "seat_down") == 0 ||
               strcasecmp(n, "seat_up") == 0 ||
               strcasecmp(n, "seat_idle") == 0 ||
               strcasecmp(n, "xpressscratch") == 0 ||
               strncasecmp(n, "climb_", 6) == 0 ||
               strncasecmp(n, "swim_", 5) == 0 ||
               strncasecmp(n, "KO_", 3) == 0 ||
               strncasecmp(n, "floor_hit", 9) == 0 ||
               strcasecmp(n, "fall_collapse") == 0 ||
               strncasecmp(n, "hit_", 4) == 0 ||
               strncasecmp(n, "getup", 5) == 0 ||
               strcasecmp(n, "fall_fall") == 0 ||
               strcasecmp(n, "fall_glide") == 0 ||
               strcasecmp(n, "fall_skydive") == 0 ||
               strncasecmp(n, "FightA_", 7) == 0;
    };
    // Strictly match offensive melee attack swings — NEVER treat stagger (*_hit_*),
    // guard/block (*_block), idle (*_idle), or knife stealth-ready (knife_part) as attacks!
    // NOTE: sword_part & bat_part ARE legitimate moving melee slashes (MATTACK_MOVING)!
    // NOTE: Normal fist fighting (FIGHT_STYLE_NORMAL) lives in PED:fighta_1/2/3/m!
    auto isMeleeAttackAnim = [](const char *l, const char *n) -> bool {
        bool isPedNormalFight = (strcasecmp(l, "PED") == 0 && strncasecmp(n, "fighta_", 7) == 0);
        bool isMeleeLib =
            isPedNormalFight ||
            strcasecmp(l, "SWORD") == 0 || strcasecmp(l, "KNIFE") == 0 ||
            strcasecmp(l, "BASEBALL") == 0 || strcasecmp(l, "CHAINSAW") == 0 ||
            strcasecmp(l, "DILDO") == 0 || strcasecmp(l, "FLOWERS") == 0 ||
            strncasecmp(l, "FIGHT_", 6) == 0;
        if (!isMeleeLib) return false;
        // KNIFE:knife_part is the knife ready/aim stance (NOT a swing); never classify as an attack!
        if (strcasecmp(n, "knife_part") == 0) return false;
        auto hasSub = [](const char *hay, const char *needle) -> bool {
            size_t nlen = strlen(needle);
            for (const char *p = hay; *p; ++p) {
                if (strncasecmp(p, needle, nlen) == 0) return true;
            }
            return false;
        };
        if (hasSub(n, "hit") || hasSub(n, "block") || hasSub(n, "idle") ||
            hasSub(n, "getup") || hasSub(n, "start") ||
            hasSub(n, "end") || hasSub(n, "_g")) {
            return false;
        }
        return true;
    };
    auto isMeleeIdleOrNonLoco = [](const char *l, const char *n) -> bool {
        if (strcasecmp(l, "PLAYIDLES") == 0 ||
            strcasecmp(l, "FAT") == 0 ||
            strcasecmp(l, "MUSCULAR") == 0) {
            return true;
        }
        return strcasecmp(n, "sword_idle") == 0 ||
               strcasecmp(n, "bat_idle") == 0 ||
               strcasecmp(n, "fightb_idle") == 0 ||
               strcasecmp(n, "fightc_idle") == 0 ||
               strcasecmp(n, "fightd_idle") == 0 ||
               strcasecmp(n, "fighte_idle") == 0 ||
               strcasecmp(n, "knife_idle") == 0 ||
               strcasecmp(n, "knife_part") == 0 ||
               strcasecmp(n, "weapon_knifeidle") == 0 ||
               strcasecmp(n, "idle_csaw") == 0 ||
               strcasecmp(n, "idle_rocket") == 0 ||
               strcasecmp(n, "walk_start_rocket") == 0 ||
               strcasecmp(n, "run_rocket") == 0 ||
               strcasecmp(n, "camstnd_idleloop") == 0 ||
               strcasecmp(n, "camcrch_idleloop") == 0 ||
               strcasecmp(n, "fightidle") == 0;
    };

    bool meleeAttackKey = ((sync.keys & 4) != 0) || ((sync.keys & (128 | 16)) == (128 | 16));
    bool hasActiveNamedAnimPre = false;
    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        hasActiveNamedAnimPre = (intel->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_NAMED_ANIM) != nullptr);
    }

    bool sameAnimFireRetrigger = false;
    if (hasAnim && sync.animId != 0 && meleeAttackKey &&
        ((fireJustPressed && (g_worldAnimTime - slot.lastMeleeTime) >= 0.36f) ||
         (!hasActiveNamedAnimPre && (g_worldAnimTime - slot.lastMeleeTime) >= 0.48f))) {
        char rLib[64] = {}, rName[64] = {};
        if (samp::LookupSampAnimById(sync.animId, rLib, sizeof(rLib), rName, sizeof(rName))) {
            sameAnimFireRetrigger = isMeleeAttackAnim(rLib, rName);
        }
    }
    // When hasAnim == false, the SA-MP server delta-omitted unchanged animation bits:
    // keep the currently playing animation running instead of clearing it!
    if (hasAnim && (sync.animId != slot.lastAnimId || sameAnimFireRetrigger)) {
        if (sync.animId != 0) {
            char lib[64] = {}, name[64] = {};
            if (samp::LookupSampAnimById(sync.animId, lib, sizeof(lib), name, sizeof(name))) {
                bool isDefaultLoco = false;
                if (strcasecmp(lib, "PED") == 0) {
                    isDefaultLoco = !isExplicitPedEmote(name);
                } else if (isMeleeIdleOrNonLoco(lib, name)) {
                    isDefaultLoco = true;
                }

                if (!isDefaultLoco) {
                    bool isMeleeAtk = isMeleeAttackAnim(lib, name);
                    // SA-MP 0.3.7 wire animFlags: low byte = frameDelta,
                    // 0x0100 = loop, 0x0200 = lockX, 0x0400 = lockY, 0x0800 = freeze.
                    // Never freeze from OnFootSync (only RPC_ApplyAnimation / specialAction freezes),
                    // and never loop melee attack swings.
                    bool loop = !isMeleeAtk && ((sync.animFlags & 0x0100) != 0);
                    bool lockX = !isMeleeAtk && ((sync.animFlags & 0x0200) != 0);
                    bool lockY = !isMeleeAtk && ((sync.animFlags & 0x0400) != 0);
                    // Preserve freeze (0x0800) for downed/KO/floor-death/emote animations so
                    // remote players stay lying on the floor instead of standing back up.
                    bool freeze = !isMeleeAtk && ((sync.animFlags & 0x0800) != 0);
                    uint8_t rawDelta = (uint8_t)(sync.animFlags & 0x00FF);
                    float delta = isMeleeAtk ? 8.0f
                                             : ((rawDelta >= 1 && rawDelta <= 12) ? (float)rawDelta : 4.0f);
                    ApplyPlayerAnimation(ped, lib, name, delta, loop, lockX, lockY, freeze, 0);
                    slot.playingSyncedAnim = true;
                    slot.playingPartialAnim = IsPartialAnimation(lib, name);
                    if (isMeleeAtk) {
                        playedSyncedAttackAnim = true;
                        slot.lastMeleeTime = g_worldAnimTime;
                        slot.lastSyncedMeleeAnimTime = g_worldAnimTime;
                    }
                } else if (slot.playingSyncedAnim && slot.specialAction < 5) {
                    // Don't prematurely chop off a non-looped melee swing's follow-through when a
                    // brief idle/stance packet arrives between combo swings; let it finish naturally.
                    bool recentMeleeSwing = (g_worldAnimTime - slot.lastMeleeTime) < 0.30f;
                    bool jumped = (sync.keys & 32) != 0;
                    if (!recentMeleeSwing || jumped) {
                        ClearPlayerAnimations(ped);
                        slot.playingSyncedAnim = false;
                        slot.playingPartialAnim = false;
                    }
                }
            }
        } else if (slot.playingSyncedAnim && slot.specialAction < 5) {
            bool recentMeleeSwing = (g_worldAnimTime - slot.lastMeleeTime) < 0.30f;
            if (!recentMeleeSwing) {
                ClearPlayerAnimations(ped);
                slot.playingSyncedAnim = false;
                slot.playingPartialAnim = false;
            }
        }
    }

    // Fallback melee swing animation ONLY when remote player presses melee attack with melee/unarmed
    // weapon and is NOT already playing a real synced animation (ignore default locomotion animIds!).
    bool isEffectiveMeleeAnim = false;
    if (effectiveAnimId != 0) {
        char eLib[64] = {}, eName[64] = {};
        if (samp::LookupSampAnimById(effectiveAnimId, eLib, sizeof(eLib), eName, sizeof(eName))) {
            isEffectiveMeleeAnim = isMeleeAttackAnim(eLib, eName);
        }
    }
    // Fallback melee swing animation ONLY for remote clients that aren't sending real synced
    // melee animations (prevents stuttering a fake fallback anim 40ms before the real anim arrives),
    // and never overwrite an active named/downed animation (e.g. RPC_ApplyAnim KO_shot_front / FLOOR_hit_f).
    bool hasActiveNamedAnim = false;
    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        hasActiveNamedAnim = (intel->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_NAMED_ANIM) != nullptr);
    }
    bool recentlySyncedMelee = (g_worldAnimTime - slot.lastSyncedMeleeAnimTime) < 2.0f;
    bool triggeredFallbackMelee = false;
    if (!playedSyncedAttackAnim && !slot.playingSyncedAnim && !hasActiveNamedAnim &&
        !recentlySyncedMelee && sync.health > 0 &&
        slot.currentWeapon <= 15 && meleeAttackKey && !wantDuck &&
        (g_worldAnimTime - slot.lastMeleeTime) >= 0.42f) {
        slot.lastMeleeTime = g_worldAnimTime;
        triggeredFallbackMelee = true;
        uint8_t idx = slot.meleeComboIdx++;
        const char *lib = "PED";
        const char *anim = "fighta_1";
        switch (slot.currentWeapon) {
            case 8: { // WEAPONTYPE_KATANA
                static const char *kSwordAnims[4] = {"sword_1", "sword_2", "sword_3", "sword_4"};
                lib = "SWORD";
                anim = kSwordAnims[idx & 3];
                break;
            }
            case 4: { // WEAPONTYPE_KNIFE
                static const char *kKnifeAnims[3] = {"knife_1", "knife_2", "knife_3"};
                lib = "KNIFE";
                anim = kKnifeAnims[idx % 3];
                break;
            }
            case 9: { // WEAPONTYPE_CHAINSAW
                static const char *kCsawAnims[3] = {"csaw_1", "csaw_2", "csaw_3"};
                lib = "CHAINSAW";
                anim = kCsawAnims[idx % 3];
                break;
            }
            case 2: case 5: case 6: case 7: case 15: { // Golf club, Bat, Shovel, Pool cue, Cane
                static const char *kBatAnims[3] = {"bat_1", "bat_2", "bat_3"};
                lib = "BASEBALL";
                anim = kBatAnims[idx % 3];
                break;
            }
            case 10: case 11: case 12: case 13: { // Dildos / Vibes
                static const char *kDildoAnims[3] = {"dildo_1", "dildo_2", "dildo_3"};
                lib = "DILDO";
                anim = kDildoAnims[idx % 3];
                break;
            }
            case 14: // Flowers
                lib = "FLOWERS";
                anim = "flower_attack";
                break;
            default: { // Fist, Brass Knuckles, Nightstick — match ped's SA-MP fighting style
                switch (ped->m_nExtraMeleeCombo) {
                    case 5: { // FIGHT_STYLE_BOXING
                        static const char *kBoxAnims[3] = {"fightb_1", "fightb_2", "fightb_3"};
                        lib = "FIGHT_B";
                        anim = kBoxAnims[idx % 3];
                        break;
                    }
                    case 6: { // FIGHT_STYLE_KUNGFU
                        static const char *kKungAnims[3] = {"fightc_1", "fightc_2", "fightc_3"};
                        lib = "FIGHT_C";
                        anim = kKungAnims[idx % 3];
                        break;
                    }
                    case 7: { // FIGHT_STYLE_KNEEHEAD
                        static const char *kKneeAnims[3] = {"fightd_1", "fightd_2", "fightd_3"};
                        lib = "FIGHT_D";
                        anim = kKneeAnims[idx % 3];
                        break;
                    }
                    case 15: // FIGHT_STYLE_GRABKICK
                        lib = "FIGHT_E";
                        anim = "fightkick";
                        break;
                    case 16: // FIGHT_STYLE_ELBOW
                        lib = "FIGHT_E";
                        anim = "fightkick_b";
                        break;
                    default: { // FIGHT_STYLE_NORMAL (4)
                        static const char *kNormAnims[3] = {"fighta_1", "fighta_2", "fighta_3"};
                        lib = "PED";
                        anim = kNormAnims[idx % 3];
                        break;
                    }
                }
                break;
            }
        }
        ApplyPlayerAnimation(ped, lib, anim, 8.0f, false, false, false, false, 0);
        slot.playingPartialAnim = IsPartialAnimation(lib, anim);
    }

    // Open a 0.34s active melee strike window on every remote melee swing.
    // Never re-open from a lingering melee animation (isEffectiveMeleeAnim) after a swing
    // already connected — only from a fresh swing or a held attack key past full combo cooldown.
    bool continuousMeleeSwing = meleeAttackKey && !wantDuck &&
                                g_worldAnimTime > slot.meleeSwingUntil &&
                                (g_worldAnimTime - slot.lastMeleeHitTime) >= 0.55f;
    if ((playedSyncedAttackAnim || triggeredFallbackMelee || continuousMeleeSwing) &&
        slot.currentWeapon <= 15) {
        slot.meleeSwingUntil = g_worldAnimTime + 0.34f;
        slot.meleeSwingHitConsumed = false;
    }

    // Immediate frame-0 victim-side melee hit check (UpdateAll also checks every frame
    // during the 0.34s active swing window).
    if (!slot.meleeSwingHitConsumed && g_worldAnimTime <= slot.meleeSwingUntil &&
        slot.currentWeapon <= 15 && g_onRemoteMeleeHit &&
        (g_worldAnimTime - slot.lastMeleeHitTime) >= 0.52f) {
        if (CPlayerPed *localPed = CWorld::Players[0].pPed) {
            if (localPed->m_nHealth > 0.0f && !localPed->m_nPedFlags.bInVehicle) {
                CVector ap = ped->GetPosition();
                CVector lp = localPed->GetPosition();
                float dx = lp.x - ap.x;
                float dy = lp.y - ap.y;
                float dz = lp.z - ap.z;
                float dist2D = sqrtf(dx * dx + dy * dy);
                float sdx = lp.x - slot.syncedPos[0];
                float sdy = lp.y - slot.syncedPos[1];
                float sDist2D = sqrtf(sdx * sdx + sdy * sdy);
                float reach = (slot.currentWeapon == 8 || slot.currentWeapon == 2 || slot.currentWeapon == 5 ||
                               slot.currentWeapon == 6 || slot.currentWeapon == 7 || slot.currentWeapon == 9 ||
                               slot.currentWeapon == 15)
                                  ? 1.85f
                                  : ((slot.currentWeapon == 3 || slot.currentWeapon == 4) ? 1.60f : 1.35f);
                if (dist2D <= reach && sDist2D <= (reach + 0.35f) && fabsf(dz) < 1.35f) {
                    float fwdX = -sinf(slot.targetHeading);
                    float fwdY = cosf(slot.targetHeading);
                    float dot = (dist2D > 0.05f) ? ((dx * fwdX + dy * fwdY) / dist2D) : 1.0f;
                    if ((dot >= 0.40f || dist2D < 0.85f) &&
                        CWorld::GetIsLineOfSightClear(CVector(ap.x, ap.y, ap.z + 0.5f),
                                                      CVector(lp.x, lp.y, lp.z + 0.5f),
                                                      true, true, false, true, false, false, false)) {
                        slot.meleeSwingHitConsumed = true;
                        slot.lastMeleeHitTime = g_worldAnimTime;
                        g_onRemoteMeleeHit(playerId, slot.currentWeapon);
                    }
                }
            }
        }
    }

    // Update or clear remote gun aiming stance if keys stopped aiming/firing OR switched to non-gun
    bool holdingGun = (slot.currentWeapon >= 22 && slot.currentWeapon <= 38);
    if (slot.aimingGun && (!holdingGun || (!(sync.keys & 128) && !(sync.keys & 4)))) {
        slot.aimingGun = false;
        AbortSecondaryTask(ped, CTaskManager::TASK_SECONDARY_ATTACK);
    }

    slot.lastKeys = sync.keys;
    slot.hasMoveInput = (sync.lrAnalog != 0 || sync.udAnalog != 0);
    if (hasAnim) {
        slot.lastAnimId = sync.animId;
        slot.lastAnimFlags = sync.animFlags;
    }
}

void ApplyRemoteInCarSync(uint16_t playerId, const SampInCarSyncData &sync) {
    if (playerId >= kMaxPlayers || sync.vehicleId >= kMaxVehicles) return;
    RemotePlayerSlot &pSlot = g_players[playerId];
    VehicleSlot &vSlot = g_vehicles[sync.vehicleId];
    if (!IsFinitePos(sync.pos[0], sync.pos[1], sync.pos[2])) return;

    if (vSlot.active && GetValidVehicle(vSlot)) {
        vSlot.hasSync = true;
        vSlot.lastSyncTime = g_worldAnimTime;
        vSlot.targetPos[0] = sync.pos[0];
        vSlot.targetPos[1] = sync.pos[1];
        vSlot.targetPos[2] = sync.pos[2];
        vSlot.targetQuat[0] = sync.quat[0];
        vSlot.targetQuat[1] = sync.quat[1];
        vSlot.targetQuat[2] = sync.quat[2];
        vSlot.targetQuat[3] = sync.quat[3];
        vSlot.moveSpeed[0] = sync.moveSpeed[0];
        vSlot.moveSpeed[1] = sync.moveSpeed[1];
        vSlot.moveSpeed[2] = sync.moveSpeed[2];
        int16_t lr = (int16_t)sync.lrAnalog;
        int16_t ud = (int16_t)sync.udAnalog;
        vSlot.steerAngle = -(float)lr / 128.0f * 0.55f;
        vSlot.bikeLeanFwd = -(float)ud / 128.0f;
        // Detect reversing so reverse lights & backward wheel spin activate accurately
        const CVector &vehFwd = vSlot.veh->GetMatrix().GetForward();
        float fwdDot = sync.moveSpeed[0] * vehFwd.x + sync.moveSpeed[1] * vehFwd.y;
        bool reversing = ((sync.keys & 32) != 0) && (fwdDot < -0.015f);
        vSlot.gasPedal = reversing ? -1.0f : ((sync.keys & 8) ? 1.0f : 0.0f);
        vSlot.brakePedal = (!reversing && (sync.keys & 32)) ? 1.0f : 0.0f;
        vSlot.nitroActive = ((sync.keys & 4) != 0) && (vSlot.veh->m_nNitroBoosts != 0);
        pSlot.enteringVehicleUntil = -10.0f;
        pSlot.exitingVehicleUntil = -10.0f;
        if (sync.carHealth > 0.0f && sync.carHealth <= 10000.0f) {
            vSlot.veh->m_nHealth = sync.carHealth;
        }
        vSlot.veh->m_nVehicleFlags.bSirenOrAlarm = (sync.sirenOn != 0);
        vSlot.hornOn = (sync.keys & 2) != 0;
        float speedSq = sync.moveSpeed[0] * sync.moveSpeed[0] +
                        sync.moveSpeed[1] * sync.moveSpeed[1] +
                        sync.moveSpeed[2] * sync.moveSpeed[2];
        if (vSlot.gasPedal > 0.0f || speedSq > 0.002f) {
            vSlot.veh->SetEngineOn(true);
            if (vSlot.veh->GetStatus() == STATUS_ABANDONED) {
                vSlot.veh->SetStatus(STATUS_PHYSICS);
            }
        }
        if (vSlot.veh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE) {
            CBike *bike = (CBike *)vSlot.veh;
            bike->m_nBikeFlags.bOnSideStand = false;
            bike->m_nBikeFlags.bGettingPickedUp = false;
        }
        if (vSlot.veh->GetVehicleType() == VEHICLE_TYPE_PLANE) {
            CPlane *plane = (CPlane *)vSlot.veh;
            plane->m_fLGearAngle = (sync.landingGearState != 0) ? 1.0f : 0.0f;
            if (vSlot.veh->GetModelIndex() == 520) {
                uint32_t thrustRaw = 0;
                memcpy(&thrustRaw, &sync.trainSpeed, sizeof(uint32_t));
                if (thrustRaw <= 5000) {
                    plane->m_fTransformPosition = (float)thrustRaw / 5000.0f;
                    plane->m_nTransformState = (int16)thrustRaw;
                }
            }
        } else if (vSlot.veh->GetVehicleType() == VEHICLE_TYPE_TRAIN) {
            CTrain *train = (CTrain *)vSlot.veh;
            train->LinearSpeed = sync.trainSpeed;
        }
        if (sync.trailerId != 0 && sync.trailerId != 0xFFFF && sync.trailerId < kMaxVehicles) {
            if (CVehicle *tr = GetValidVehicle(g_vehicles[sync.trailerId])) {
                if (vSlot.veh->m_pVehicleBeingTowed != tr) {
                    tr->SetTowLink(vSlot.veh, true);
                }
            }
        } else if (vSlot.veh->m_pVehicleBeingTowed) {
            vSlot.veh->m_pVehicleBeingTowed->BreakTowLink();
        }
    }

    if (CPed *ped = GetValidPed(pSlot)) {
        if (pSlot.isDead) {
            pSlot.isDead = false;
            ClearPlayerAnimations(ped);
        }
        if (vSlot.active && GetValidVehicle(vSlot) &&
            (pSlot.inVehicleId != sync.vehicleId || !ped->m_nPedFlags.bInVehicle)) {
            PutPedInVehicle(ped, sync.vehicleId, 0);
        }
        pSlot.inVehicleId = sync.vehicleId;
        pSlot.seatId = 0;
        pSlot.hasSync = true;
        pSlot.lastSyncTime = g_worldAnimTime;
        pSlot.syncedPos[0] = sync.pos[0];
        pSlot.syncedPos[1] = sync.pos[1];
        pSlot.syncedPos[2] = sync.pos[2];
        pSlot.targetPos[0] = sync.pos[0];
        pSlot.targetPos[1] = sync.pos[1];
        pSlot.targetPos[2] = sync.pos[2];
        ped->m_nHealth = (sync.playerHealth > 0) ? (float)sync.playerHealth : 1.0f;
        ped->m_nArmour = (float)sync.playerArmour;
        if (sync.currentWeapon != pSlot.currentWeapon) {
            pSlot.currentWeapon = sync.currentWeapon;
            EquipPedWeapon(ped, sync.currentWeapon);
        }
    }
}

void ApplyRemotePassengerSync(uint16_t playerId, const SampPassengerSyncData &sync) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &pSlot = g_players[playerId];
    CPed *ped = GetValidPed(pSlot);
    if (!ped || !IsFinitePos(sync.pos[0], sync.pos[1], sync.pos[2])) return;

    if (pSlot.isDead) {
        pSlot.isDead = false;
        ClearPlayerAnimations(ped);
    }

    // SA-MP 0.3.7 PASSENGER_SYNC_DATA wire bit layout:
    //   seatFlags:     bits 0..5 = seatId (6b), bit 6 = driveBy (1b), bit 7 = cuffed (1b)
    //   currentWeapon: bits 0..5 = weaponId (6b), bits 6..7 = additionalKey (2b)
    uint8_t seat = (uint8_t)(sync.seatFlags & 0x3F);
    uint8_t driveBy = (uint8_t)((sync.seatFlags >> 6) & 0x01);
    uint8_t weapon = (uint8_t)(sync.currentWeapon & 0x3F);
    if (seat == 0) seat = 1;
    if (sync.vehicleId < kMaxVehicles && GetValidVehicle(g_vehicles[sync.vehicleId]) &&
        (pSlot.inVehicleId != sync.vehicleId || !ped->m_nPedFlags.bInVehicle)) {
        PutPedInVehicle(ped, sync.vehicleId, seat);
    }

    pSlot.inVehicleId = sync.vehicleId;
    pSlot.seatId = seat;
    pSlot.lastKeys = sync.keys;
    pSlot.hasSync = true;
    pSlot.lastSyncTime = g_worldAnimTime;
    pSlot.syncedPos[0] = sync.pos[0];
    pSlot.syncedPos[1] = sync.pos[1];
    pSlot.syncedPos[2] = sync.pos[2];
    pSlot.targetPos[0] = sync.pos[0];
    pSlot.targetPos[1] = sync.pos[1];
    pSlot.targetPos[2] = sync.pos[2];
    ped->m_nHealth = (sync.playerHealth > 0) ? (float)sync.playerHealth : 1.0f;
    ped->m_nArmour = (float)sync.playerArmour;
    if (weapon != pSlot.currentWeapon) {
        pSlot.currentWeapon = weapon;
        EquipPedWeapon(ped, weapon);
    }

    // Passenger drive-by lean-out stance
    bool wantDriveBy = (driveBy != 0) && ped->m_nPedFlags.bInVehicle;
    if (wantDriveBy != pSlot.isDriveBy) {
        pSlot.isDriveBy = wantDriveBy;
        if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
            CTaskManager *tm = intel->GetTaskManager();
            if (wantDriveBy) {
                CVector tgt(sync.pos[0] + pSlot.aim.vecAimf1[0] * 25.0f,
                            sync.pos[1] + pSlot.aim.vecAimf1[1] * 25.0f,
                            sync.pos[2] + pSlot.aim.vecAimf1[2] * 25.0f);
                bool rhs = (seat == 1 || seat == 3);
                tm->SetTaskSecondary(new CTaskSimpleGangDriveBy(nullptr, &tgt, 60.0f, 0, 8, rhs),
                                     CTaskManager::TASK_SECONDARY_ATTACK);
            } else {
                AbortSecondaryTask(ped, CTaskManager::TASK_SECONDARY_ATTACK);
            }
        }
    }
}

void ApplyRemoteAimSync(uint16_t playerId, const SampAimSyncData &aim) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &slot = g_players[playerId];
    slot.hasAim = true;
    slot.aim = aim;
    CPed *ped = GetValidPed(slot);
    if (!slot.streamedIn || !ped || slot.isDead) return;

    // Sync tank/firetruck/SWAT turret angle for vehicle drivers
    if (slot.inVehicleId < kMaxVehicles && slot.seatId == 0) {
        if (CVehicle *v = GetValidVehicle(g_vehicles[slot.inVehicleId])) {
            int mid = v->GetModelIndex();
            if (mid == 432 || mid == 407 || mid == 601) { // Rhino, Firetruck, SWAT
                CAutomobile *car = (CAutomobile *)v;
                float worldYaw = atan2f(-aim.vecAimf1[0], aim.vecAimf1[1]);
                float vehYaw = atan2f(-v->GetMatrix().xy, v->GetMatrix().yy);
                car->GunOrientation = worldYaw - vehYaw;
                car->GunElevation = aim.fAimZ;
            }
        }
        return;
    }

    // Passenger drive-by live aim update & firing
    if (slot.inVehicleId < kMaxVehicles && slot.isDriveBy && ped->m_nPedFlags.bInVehicle) {
        if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
            CTaskManager *tm = intel->GetTaskManager();
            CVector pedPos = ped->GetPosition();
            CVector aimTarget(pedPos.x + aim.vecAimf1[0] * 30.0f,
                              pedPos.y + aim.vecAimf1[1] * 30.0f,
                              pedPos.z + 0.5f + aim.vecAimf1[2] * 30.0f);
            CTask *sec = tm->GetTaskSecondary(CTaskManager::TASK_SECONDARY_ATTACK);
            if (sec && sec->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY) {
                auto *db = static_cast<CTaskSimpleGangDriveBy *>(sec);
                db->SetTargetCoords(aimTarget);
                if ((slot.lastKeys & 4) != 0 || (g_worldAnimTime - slot.lastGunFireTime) < 0.14f) {
                    db->FireGun(ped);
                }
            }
        }
        return;
    }

    // On-foot aiming / reloading visual stance
    if (slot.inVehicleId == 0xFFFF) {
        bool isAimCam = (aim.byteCamMode == 7 || aim.byteCamMode == 8 || aim.byteCamMode == 51 ||
                         aim.byteCamMode == 53 || aim.byteCamMode == 55 || aim.byteCamMode == 65);
        bool wantAim = ((slot.lastKeys & 128) || (slot.lastKeys & 4) || isAimCam) &&
                       (slot.currentWeapon >= 22 && slot.currentWeapon <= 38);
        if (wantAim) {
            float ax = aim.vecAimf1[0];
            float ay = aim.vecAimf1[1];
            if (ax * ax + ay * ay > 0.001f) {
                slot.targetHeading = atan2f(-ax, ay);
            }
            if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
                CTaskManager *tm = intel->GetTaskManager();
                CVector pedPos = ped->GetPosition();
                CVector aimTarget(pedPos.x + aim.vecAimf1[0] * 30.0f,
                                  pedPos.y + aim.vecAimf1[1] * 30.0f,
                                  pedPos.z + 0.5f + aim.vecAimf1[2] * 30.0f);
                int8 cmd = (aim.byteWeaponState == 3)
                               ? GCOMMAND_RELOAD
                               : (((slot.lastKeys & 4) != 0 || (g_worldAnimTime - slot.lastGunFireTime) < 0.14f)
                                      ? GCOMMAND_FIRE
                                      : GCOMMAND_AIM);
                CTask *sec = tm->GetTaskSecondary(CTaskManager::TASK_SECONDARY_ATTACK);
                if (sec && sec->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN) {
                    static_cast<CTaskSimpleUseGun *>(sec)->Reset(ped, nullptr, aimTarget, cmd, 1);
                } else {
                    tm->SetTaskSecondary(new CTaskSimpleUseGun(nullptr, aimTarget, cmd, 1, true),
                                         CTaskManager::TASK_SECONDARY_ATTACK);
                }
                slot.aimingGun = true;
            }
        } else if (slot.aimingGun) {
            slot.aimingGun = false;
            AbortSecondaryTask(ped, CTaskManager::TASK_SECONDARY_ATTACK);
        }
    }
}

void NotifyRemoteGunShot(uint16_t playerId, float hx, float hy, float hz) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &slot = g_players[playerId];
    CPed *ped = GetValidPed(slot);
    if (!slot.streamedIn || !ped || slot.isDead) return;
    if (slot.currentWeapon < 22 || slot.currentWeapon > 38) return;
    slot.lastGunFireTime = g_worldAnimTime;

    // Passenger drive-by shot: aim & fire active CTaskSimpleGangDriveBy
    if (slot.inVehicleId < kMaxVehicles && ped->m_nPedFlags.bInVehicle) {
        if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
            CTaskManager *tm = intel->GetTaskManager();
            CVector target(hx, hy, hz);
            CTask *sec = tm->GetTaskSecondary(CTaskManager::TASK_SECONDARY_ATTACK);
            if (sec && sec->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY) {
                auto *db = static_cast<CTaskSimpleGangDriveBy *>(sec);
                db->SetTargetCoords(target);
                db->FireGun(ped);
            } else if (slot.isDriveBy) {
                bool rhs = (slot.seatId == 1 || slot.seatId == 3);
                auto *db = new CTaskSimpleGangDriveBy(nullptr, &target, 60.0f, 100, 8, rhs);
                tm->SetTaskSecondary(db, CTaskManager::TASK_SECONDARY_ATTACK);
            }
        }
        return;
    }

    if (slot.inVehicleId != 0xFFFF) return;
    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        CTaskManager *tm = intel->GetTaskManager();
        CVector target(hx, hy, hz);
        CTask *sec = tm->GetTaskSecondary(CTaskManager::TASK_SECONDARY_ATTACK);
        if (sec && sec->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN) {
            static_cast<CTaskSimpleUseGun *>(sec)->Reset(ped, nullptr, target, GCOMMAND_FIRE, 1);
        } else {
            tm->SetTaskSecondary(new CTaskSimpleUseGun(nullptr, target, GCOMMAND_FIRE, 1, true),
                                 CTaskManager::TASK_SECONDARY_ATTACK);
        }
        slot.aimingGun = true;
    }
}

void StartRemoteEnterVehicle(uint16_t playerId, uint16_t vehicleId, bool isPassenger) {
    if (playerId >= kMaxPlayers || vehicleId >= kMaxVehicles) return;
    RemotePlayerSlot &pSlot = g_players[playerId];
    VehicleSlot &vSlot = g_vehicles[vehicleId];
    CPed *ped = GetValidPed(pSlot);
    CVehicle *veh = GetValidVehicle(vSlot);
    if (!ped || !veh || pSlot.isDead || ped->m_nPedFlags.bInVehicle) return;

    CVector d = veh->GetPosition() - ped->GetPosition();
    if (d.MagnitudeSqr() > 64.0f) return; // Ignore if > 8m away

    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        CTask *task = isPassenger
                          ? (CTask *)new CTaskComplexEnterCarAsPassenger(veh, 1, false)
                          : (CTask *)new CTaskComplexEnterCarAsDriver(veh);
        intel->AddTaskPrimary(task, true);
        pSlot.enteringVehicleUntil = g_worldAnimTime + 2.2f;
    }
}

void StartRemoteExitVehicle(uint16_t playerId, uint16_t vehicleId) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &pSlot = g_players[playerId];
    CPed *ped = GetValidPed(pSlot);
    if (!ped) return;
    CVehicle *veh = (vehicleId < kMaxVehicles) ? GetValidVehicle(g_vehicles[vehicleId]) : ped->m_pMyVehicle;
    if (veh && ped->m_nPedFlags.bInVehicle) {
        if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
            intel->AddTaskPrimary(new CTaskComplexLeaveCar(veh, 0, 0, true, false), true);
            pSlot.exitingVehicleUntil = g_worldAnimTime + 1.1f;
            return;
        }
    }
    RemovePedFromVehicle(ped);
    pSlot.inVehicleId = 0xFFFF;
}

static char g_markerScriptName[8] = "SAMP";

void SetPlayerMarker(uint16_t playerId, bool active, float x, float y, float z) {
    if (playerId >= kMaxPlayers) return;
    RemotePlayerSlot &slot = g_players[playerId];
    if (!active || !IsFinitePos(x, y, z)) {
        if (slot.radarBlip >= 0) {
            CRadar::ClearBlip(slot.radarBlip);
            slot.radarBlip = -1;
        }
        return;
    }
    if (slot.radarBlip >= 0) {
        CRadar::ClearBlip(slot.radarBlip);
        slot.radarBlip = -1;
    }
    uint32_t col = slot.color ? slot.color : 0xFFFFFFFF;
    slot.radarBlip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(x, y, z), col,
                                          BLIPDISPLAY_BLIPONLY, g_markerScriptName);
}

const char *GetPlayerName(uint16_t playerId) {
    if (playerId >= kMaxPlayers) return "";
    return g_players[playerId].name;
}

int GetStreamedPlayerCount() {
    return g_streamedPlayerCount;
}

uint16_t FindPlayerId(CPed *ped) {
    if (!ped) return 0xFFFF;
    for (int i = 0; i < kMaxPlayers; ++i) {
        if (g_players[i].streamedIn && g_players[i].ped == ped) {
            return (uint16_t)i;
        }
    }
    return 0xFFFF;
}

uint16_t FindNearestKnifeTarget(float px, float py, float pz, float fwdX, float fwdY,
                                float maxRange, float minDot, CPed **outPed) {
    if (outPed) *outPed = nullptr;
    uint16_t bestId = 0xFFFF;
    CPed *bestPed = nullptr;
    float bestScore = 1e9f;
    float maxRangeSq = maxRange * maxRange;

    for (int i = 0; i < kMaxPlayers; ++i) {
        RemotePlayerSlot &s = g_players[i];
        if (!s.streamedIn || s.isDead || !s.ped || s.pedHandle < 0 || s.inVehicleId != 0xFFFF) continue;
        CPed *p = CPools::GetPed(s.pedHandle);
        if (p != s.ped || p->m_nHealth <= 0.0f) continue;

        CVector tp = p->GetPosition();
        float dx = tp.x - px;
        float dy = tp.y - py;
        float dz = tp.z - pz;
        if (fabsf(dz) > 1.35f) continue;

        float distSq = dx * dx + dy * dy;
        if (distSq > maxRangeSq) continue;

        float dist = sqrtf(distSq);
        float dot = 1.0f;
        if (dist > 0.15f) {
            dot = (dx / dist) * fwdX + (dy / dist) * fwdY;
            if (dot < minDot) continue;
        }

        // Prevent stabbing/melee through walls, buildings, vehicles, or solid map objects
        if (!CWorld::GetIsLineOfSightClear(CVector(px, py, pz + 0.5f),
                                           CVector(tp.x, tp.y, tp.z + 0.5f),
                                           true, true, false, true, false, false, false)) {
            continue;
        }

        // Prefer targets closer and more centered in front of the attacker
        float score = dist - (dot * 0.45f);
        if (score < bestScore) {
            bestScore = score;
            bestId = (uint16_t)i;
            bestPed = p;
        }
    }

    if (outPed) *outPed = bestPed;
    return bestId;
}

// ---------------------------------------------------------------------------
// Vehicle Pool
// ---------------------------------------------------------------------------

void AddVehicle(uint16_t vehicleId, int modelId, float x, float y, float z, float rotZ,
                int color1, int color2, float health, uint8_t interior,
                uint32_t doorDamage, uint32_t panelDamage,
                uint8_t lightDamage, uint8_t tireDamage,
                uint8_t addSiren, const uint8_t *modSlots, uint8_t paintJob) {
    if (vehicleId >= kMaxVehicles) return;
    if (modelId < 400 || modelId > 611) return;
    if (!IsFinitePos(x, y, z)) return;

    RemoveVehicle(vehicleId);

    if (!EnsureModelLoaded(modelId)) {
        POOL_LOGW("AddVehicle(%u): failed to load vehicle model %d", vehicleId, modelId);
        return;
    }

    CVehicle *veh = CCarCtrl::CreateCarForScript(modelId, CVector(x, y, z), false);
    if (!veh) {
        POOL_LOGW("AddVehicle(%u): CreateCarForScript(%d) returned null", vehicleId, modelId);
        return;
    }

    veh->SetHeading(rotZ * kDegToRad);
    veh->SetAreaCode(interior);
    if (color1 >= 0 && color1 <= 255) veh->m_colour1 = (uint8_t)color1;
    if (color2 >= 0 && color2 <= 255) veh->m_colour2 = (uint8_t)color2;
    if (health > 0.0f && health <= 10000.0f) veh->m_nHealth = health;
    // NOTE: addSiren indicates siren hardware capability, NOT active siren state
    // (siren on/off is controlled by RPC_VehicleParamsEx and ID_VEHICLE_SYNC).
    (void)addSiren;

    VehicleSlot &slot = g_vehicles[vehicleId];
    slot.active = true;
    slot.modelId = modelId;
    slot.veh = veh;
    slot.vehHandle = CPools::GetVehicleRef(veh);
    slot.hasSync = false;
    slot.reportedDestroyed = false;
    slot.spawnPos[0] = x; slot.spawnPos[1] = y; slot.spawnPos[2] = z;
    slot.spawnRotZ = rotZ;
    slot.targetPos[0] = x;
    slot.targetPos[1] = y;
    slot.targetPos[2] = z;
    g_vehicleCount++;

    if (doorDamage || panelDamage || lightDamage || tireDamage) {
        ApplyVehicleDamage(vehicleId, panelDamage, doorDamage, lightDamage, tireDamage);
    }
    if (paintJob > 0 && paintJob <= 3) {
        veh->SetRemap((int32)(paintJob - 1));
    }
    if (modSlots) {
        for (int s = 0; s < 14; ++s) {
            if (modSlots[s] != 0) {
                int compId = (int)modSlots[s] + 999;
                if (compId >= 1000 && compId <= 1193 && EnsureModelLoaded(compId)) {
                    veh->AddVehicleUpgrade(compId);
                }
            }
        }
    }

    POOL_LOGI("Streamed IN vehicle %u model=%d at (%.1f, %.1f, %.1f) [total=%d]",
              vehicleId, modelId, x, y, z, g_vehicleCount);
}

void RemoveVehicle(uint16_t vehicleId) {
    if (vehicleId >= kMaxVehicles) return;
    VehicleSlot &slot = g_vehicles[vehicleId];
    if (slot.veh) {
        // Clear any remote player references to this vehicle
        for (int i = 0; i < kMaxPlayers; ++i) {
            if (g_players[i].inVehicleId == vehicleId) {
                g_players[i].inVehicleId = 0xFFFF;
            }
        }
        CVehicle *validVeh = GetValidVehicle(slot);
        if (validVeh) {
            // Eject driver, all passengers, and break tow links BEFORE deleting the vehicle;
            // CVehicle::~CVehicle() otherwise flags occupied peds for destruction & leaves dangling m_pMyVehicle!
            if (validVeh->pDriver) RemovePedFromVehicle(validVeh->pDriver);
            for (int p = 0; p < 8; ++p) {
                if (validVeh->pPassengers[p]) RemovePedFromVehicle(validVeh->pPassengers[p]);
            }
            if (validVeh->m_pVehicleBeingTowed) validVeh->m_pVehicleBeingTowed->BreakTowLink();
            if (validVeh->m_pTowingVehicle) validVeh->BreakTowLink();
            CWorld::Remove(validVeh);
            delete validVeh;
        }
        slot.veh = nullptr;
        slot.vehHandle = -1;
        if (g_vehicleCount > 0) g_vehicleCount--;
    }
    slot.active = false;
    slot.hasSync = false;
}

void SetVehiclePos(uint16_t vehicleId, float x, float y, float z) {
    if (vehicleId >= kMaxVehicles) return;
    CVehicle *v = GetValidVehicle(g_vehicles[vehicleId]);
    if (!v || !IsFinitePos(x, y, z)) return;
    v->Teleport(CVector(x, y, z), false);
    g_vehicles[vehicleId].targetPos[0] = x;
    g_vehicles[vehicleId].targetPos[1] = y;
    g_vehicles[vehicleId].targetPos[2] = z;
}

void SetVehicleZAngle(uint16_t vehicleId, float rotZ) {
    if (vehicleId >= kMaxVehicles || !isfinite(rotZ)) return;
    CVehicle *v = GetValidVehicle(g_vehicles[vehicleId]);
    if (!v) return;
    v->SetHeading(rotZ * kDegToRad);
}

void SetVehicleHealth(uint16_t vehicleId, float health) {
    if (vehicleId >= kMaxVehicles || !isfinite(health)) return;
    CVehicle *v = GetValidVehicle(g_vehicles[vehicleId]);
    if (!v) return;
    v->m_nHealth = health;
}

void SetVehicleInterior(uint16_t vehicleId, uint8_t interior) {
    if (vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[vehicleId])) return;
    g_vehicles[vehicleId].veh->SetAreaCode(interior);
}

void SetVehicleColor(uint16_t vehicleId, int color1, int color2) {
    if (vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[vehicleId])) return;
    CVehicle *v = g_vehicles[vehicleId].veh;
    if (color1 >= 0 && color1 <= 255) v->m_colour1 = (uint8_t)color1;
    if (color2 >= 0 && color2 <= 255) v->m_colour2 = (uint8_t)color2;
}

void SetVehiclePaintJob(uint16_t vehicleId, uint8_t paintJob) {
    if (vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[vehicleId])) return;
    g_vehicles[vehicleId].veh->SetRemap((int32)paintJob);
}

struct VehiclePlateAccessor : public CVehicle {
    void RebuildPlate(CVehicleModelInfo *vmi) {
        CustomCarPlate_TextureDestroy();
        CustomCarPlate_TextureCreate(vmi);
    }
};

void SetVehicleNumberPlate(uint16_t vehicleId, const char *plate) {
    if (vehicleId >= kMaxVehicles || !plate || !GetValidVehicle(g_vehicles[vehicleId])) return;
    CVehicle *v = g_vehicles[vehicleId].veh;
    CBaseModelInfo *bmi = CModelInfo::GetModelInfo(v->GetModelIndex());
    if (!bmi || bmi->GetModelType() != 6) return;
    CVehicleModelInfo *vmi = static_cast<CVehicleModelInfo *>(bmi);
    char plateBuf[32] = {};
    strncpy(plateBuf, plate, sizeof(plateBuf) - 1);
    vmi->SetCustomCarPlateText(plateBuf);
    static_cast<VehiclePlateAccessor *>(v)->RebuildPlate(vmi);
}

static bool IsAutomobileType(CVehicle *v);

void SetVehicleParamsEx(uint16_t vehicleId, int engine, int lights, int alarm, int doors,
                        int bonnet, int boot, int objective, int siren,
                        int doorDriver, int doorPassenger, int doorBackLeft, int doorBackRight,
                        int winDriver, int winPassenger, int winBackLeft, int winBackRight) {
    (void)objective;
    if (vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[vehicleId])) return;
    CVehicle *veh = g_vehicles[vehicleId].veh;
    if (engine >= 0 && engine <= 1) veh->m_nVehicleFlags.bEngineOn = (engine == 1);
    if (lights >= 0 && lights <= 1) veh->OverrideLights = (lights == 1) ? FORCE_CAR_LIGHTS_ON : FORCE_CAR_LIGHTS_OFF;
    if (alarm >= 0 && alarm <= 1) veh->CarAlarmState = (alarm == 1) ? 0xFFFF : 0;
    if (doors >= 0 && doors <= 1) veh->SetCarDoorLocks(doors == 1 ? CARLOCK_LOCKED : CARLOCK_UNLOCKED);
    if (siren >= 0 && siren <= 1) veh->m_nVehicleFlags.bSirenOrAlarm = (siren == 1);

    if (IsAutomobileType(veh)) {
        auto applyDoor = [&](int state, int nodeIdx, eDoors doorId) {
            if (state == 0 || state == 1) {
                veh->OpenDoor(nullptr, nodeIdx, doorId, state ? 1.0f : 0.0f, false);
            }
        };
        applyDoor(bonnet, CAR_BONNET, BONNET);
        applyDoor(boot, CAR_BOOT, BOOT);
        applyDoor(doorDriver, CAR_DOOR_LF, FRONT_LEFT_DOOR);
        applyDoor(doorPassenger, CAR_DOOR_RF, FRONT_RIGHT_DOOR);
        applyDoor(doorBackLeft, CAR_DOOR_LR, REAR_LEFT_DOOR);
        applyDoor(doorBackRight, CAR_DOOR_RR, REAR_RIGHT_DOOR);
    }

    auto applyWindow = [&](int state, uint8 nodeIdx) {
        if (state == 0) veh->SetWindowOpenFlag(nodeIdx);
        else if (state == 1) veh->ClearWindowOpenFlag(nodeIdx);
    };
    if (winDriver == 0 || winDriver == 1) applyWindow(winDriver, CAR_DOOR_LF);
    if (winPassenger == 0 || winPassenger == 1) applyWindow(winPassenger, CAR_DOOR_RF);
    if (winBackLeft == 0 || winBackLeft == 1) applyWindow(winBackLeft, CAR_DOOR_LR);
    if (winBackRight == 0 || winBackRight == 1) applyWindow(winBackRight, CAR_DOOR_RR);
}

void SetRemoteVehicleCollisionsDisabled(bool disabled) {
    g_disableRemoteVehCollisions = disabled;
}

void AddVehicleComponent(uint16_t vehicleId, int componentId) {
    if (vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[vehicleId])) return;
    if (componentId < 1000 || componentId > 1193) return;
    if (EnsureModelLoaded(componentId)) {
        g_vehicles[vehicleId].veh->AddVehicleUpgrade(componentId);
    }
}

void RemoveVehicleComponent(uint16_t vehicleId, int componentId) {
    if (vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[vehicleId])) return;
    g_vehicles[vehicleId].veh->RemoveVehicleUpgrade(componentId);
}

static bool IsAutomobileType(CVehicle *v) {
    int t = v->GetVehicleType();
    return t == VEHICLE_TYPE_CAR || t == VEHICLE_TYPE_MONSTERTRUCK || t == VEHICLE_TYPE_QUADBIKE ||
           t == VEHICLE_TYPE_HELI || t == VEHICLE_TYPE_PLANE || t == VEHICLE_TYPE_TRAILER;
}

void ApplyVehicleDamage(uint16_t vehicleId, uint32_t panels, uint32_t doors, uint8_t lights, uint8_t tires) {
    if (vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[vehicleId])) return;
    CVehicle *v = g_vehicles[vehicleId].veh;
    if (!IsAutomobileType(v)) return;
    CAutomobile *car = (CAutomobile *)v;
    car->Damage.m_Panels = panels;
    car->Damage.m_Lights = lights;
    car->Damage.SetDoorStatus(BONNET, doors & 0xFF);
    car->Damage.SetDoorStatus(BOOT, (doors >> 8) & 0xFF);
    car->Damage.SetDoorStatus(FRONT_LEFT_DOOR, (doors >> 16) & 0xFF);
    car->Damage.SetDoorStatus(FRONT_RIGHT_DOOR, (doors >> 24) & 0xFF);
    SetVehicleTireStatus(vehicleId, tires);
}

void SetVehicleTireStatus(uint16_t vehicleId, uint8_t tires) {
    if (vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[vehicleId])) return;
    CVehicle *v = g_vehicles[vehicleId].veh;
    if (IsAutomobileType(v)) {
        CAutomobile *car = (CAutomobile *)v;
        car->Damage.SetWheelStatus(REAR_RIGHT_WHEEL, (tires & 1) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
        car->Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, (tires & 2) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
        car->Damage.SetWheelStatus(REAR_LEFT_WHEEL, (tires & 4) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
        car->Damage.SetWheelStatus(FRONT_LEFT_WHEEL, (tires & 8) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
    } else if (v->GetVehicleType() == VEHICLE_TYPE_BIKE) {
        CBike *bike = (CBike *)v;
        bike->m_nWheelStatus[1] = (tires & 1) ? DT_WHEEL_BURST : DT_WHEEL_INTACT; // rear
        bike->m_nWheelStatus[0] = (tires & 2) ? DT_WHEEL_BURST : DT_WHEEL_INTACT; // front
    }
}

void GetVehicleDamage(CVehicle *veh, uint32_t &panels, uint32_t &doors, uint8_t &lights, uint8_t &tires) {
    panels = 0; doors = 0; lights = 0; tires = 0;
    if (!veh) return;
    if (IsAutomobileType(veh)) {
        CAutomobile *car = (CAutomobile *)veh;
        panels = car->Damage.m_Panels;
        lights = (uint8_t)(car->Damage.m_Lights & 0xFF);
        doors = (car->Damage.GetDoorStatus(BONNET) & 0xFF) |
                ((car->Damage.GetDoorStatus(BOOT) & 0xFF) << 8) |
                ((car->Damage.GetDoorStatus(FRONT_LEFT_DOOR) & 0xFF) << 16) |
                ((car->Damage.GetDoorStatus(FRONT_RIGHT_DOOR) & 0xFF) << 24);
        if (car->Damage.GetWheelStatus(REAR_RIGHT_WHEEL)) tires |= 1;
        if (car->Damage.GetWheelStatus(FRONT_RIGHT_WHEEL)) tires |= 2;
        if (car->Damage.GetWheelStatus(REAR_LEFT_WHEEL)) tires |= 4;
        if (car->Damage.GetWheelStatus(FRONT_LEFT_WHEEL)) tires |= 8;
    } else if (veh->GetVehicleType() == VEHICLE_TYPE_BIKE) {
        CBike *bike = (CBike *)veh;
        if (bike->m_nWheelStatus[1]) tires |= 1; // rear
        if (bike->m_nWheelStatus[0]) tires |= 2; // front
    }
}

bool TryBurstVehicleTireAtLocalOffset(uint16_t vehicleId, float ox, float oy, float oz,
                                      float hx, float hy, float hz) {
    if (vehicleId >= kMaxVehicles) return false;
    CVehicle *v = GetValidVehicle(g_vehicles[vehicleId]);
    if (!v || v->m_nVehicleFlags.bTyresDontBurst) return false;
    CVehicleModelInfo *mi = (CVehicleModelInfo *)CModelInfo::GetModelInfo(v->GetModelIndex());
    if (!mi) return false;

    uint8_t bestPiece = 0;
    float bestDistSq = 1e9f;

    if (IsAutomobileType(v)) {
        static const uint8_t kCarWheelPieces[4] = {
            COLPOINT_PIECETYPE_FRONTLEFTWHEEL,
            COLPOINT_PIECETYPE_REARLEFTWHEEL,
            COLPOINT_PIECETYPE_FRONTRIGHTWHEEL,
            COLPOINT_PIECETYPE_REARRIGHTWHEEL
        };
        for (int w = 0; w < 4; ++w) {
            CVector wp;
            mi->GetWheelPosn(w, wp, false);
            bool isFront = (w == 0 || w == 2);
            float rad = mi->GetWheelScale(isFront) * 0.5f;
            if (rad < 0.35f) rad = 0.35f;
            if (rad > 0.85f) rad = 0.85f;
            float thresh = rad + 0.35f;
            float dx = ox - wp.x, dy = oy - wp.y, dz = oz - wp.z;
            float dSq = dx * dx + dy * dy + dz * dz;
            if (dSq <= thresh * thresh && dSq < bestDistSq) {
                bestDistSq = dSq;
                bestPiece = kCarWheelPieces[w];
            }
        }
    } else if (v->GetVehicleType() == VEHICLE_TYPE_BIKE) {
        static const uint8_t kBikeWheelPieces[2] = {
            COLPOINT_PIECETYPE_FRONTLEFTWHEEL,
            COLPOINT_PIECETYPE_REARLEFTWHEEL
        };
        for (int w = 0; w < 2; ++w) {
            CVector wp;
            mi->GetWheelPosn(w, wp, false);
            float rad = mi->GetWheelScale(w == 0) * 0.5f;
            if (rad < 0.30f) rad = 0.30f;
            if (rad > 0.75f) rad = 0.75f;
            float thresh = rad + 0.35f;
            float dx = ox - wp.x, dy = oy - wp.y, dz = oz - wp.z;
            float dSq = dx * dx + dy * dy + dz * dz;
            if (dSq <= thresh * thresh && dSq < bestDistSq) {
                bestDistSq = dSq;
                bestPiece = kBikeWheelPieces[w];
            }
        }
    }

    if (bestPiece != 0 && v->BurstTyre(bestPiece, true)) {
        CVector hitPos(hx, hy, hz);
        CVector normal(0.0f, 0.0f, 1.0f);
        g_fx.AddTyreBurst(hitPos, normal);
        return true;
    }
    return false;
}

void AttachTrailerToVehicle(uint16_t trailerId, uint16_t vehicleId) {
    if (trailerId >= kMaxVehicles || vehicleId >= kMaxVehicles) return;
    CVehicle *tr = GetValidVehicle(g_vehicles[trailerId]);
    CVehicle *cab = GetValidVehicle(g_vehicles[vehicleId]);
    if (tr && cab) {
        tr->SetTowLink(cab, true);
    }
}

void DetachTrailerFromVehicle(uint16_t vehicleId) {
    if (vehicleId >= kMaxVehicles) return;
    CVehicle *cab = GetValidVehicle(g_vehicles[vehicleId]);
    if (cab && cab->m_pVehicleBeingTowed) {
        cab->m_pVehicleBeingTowed->BreakTowLink();
    }
}

void RespawnVehicle(uint16_t vehicleId) {
    if (vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[vehicleId])) return;
    VehicleSlot &slot = g_vehicles[vehicleId];
    slot.veh->Teleport(CVector(slot.spawnPos[0], slot.spawnPos[1], slot.spawnPos[2]), false);
    slot.veh->SetHeading(slot.spawnRotZ * kDegToRad);
    slot.veh->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    slot.veh->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
    slot.veh->m_nHealth = 1000.0f;
    slot.reportedDestroyed = false;
    if (IsAutomobileType(slot.veh)) {
        ((CAutomobile *)slot.veh)->Damage.ResetDamageStatus();
    }
}

void ApplyUnoccupiedSync(const SampUnoccupiedSyncData &sync) {
    if (sync.vehicleId >= kMaxVehicles || !GetValidVehicle(g_vehicles[sync.vehicleId])) return;
    if (!IsFinitePos(sync.pos[0], sync.pos[1], sync.pos[2])) return;
    VehicleSlot &slot = g_vehicles[sync.vehicleId];
    // Clear stale InCarSync interpolation so UpdateAll() doesn't overwrite unoccupied updates
    slot.hasSync = false;
    slot.targetPos[0] = sync.pos[0];
    slot.targetPos[1] = sync.pos[1];
    slot.targetPos[2] = sync.pos[2];
    CMatrix &m = slot.veh->GetMatrix();
    // roll = right, direction = up, at = cross(right, up)
    CVector r(sync.roll[0], sync.roll[1], sync.roll[2]);
    CVector u(sync.direction[0], sync.direction[1], sync.direction[2]);
    if (r.MagnitudeSqr() > 0.1f && u.MagnitudeSqr() > 0.1f) {
        CVector a(r.y * u.z - r.z * u.y, r.z * u.x - r.x * u.z, r.x * u.y - r.y * u.x);
        m.xx = r.x; m.yx = r.y; m.zx = r.z;
        m.xy = u.x; m.yy = u.y; m.zy = u.z;
        m.xz = a.x; m.yz = a.y; m.zz = a.z;
    }
    CVector prevPos = slot.veh->GetPosition();
    slot.veh->SetPosition(CVector(sync.pos[0], sync.pos[1], sync.pos[2]));
    slot.veh->m_vecMoveSpeed = CVector(sync.moveSpeed[0], sync.moveSpeed[1], sync.moveSpeed[2]);
    slot.veh->m_vecTurnSpeed = CVector(sync.turnSpeed[0], sync.turnSpeed[1], sync.turnSpeed[2]);
    if (sync.health > 0.0f && sync.health <= 10000.0f) {
        slot.veh->m_nHealth = sync.health;
    }
    slot.veh->UpdateRwMatrix();
    slot.veh->UpdateRwFrame();
    float sdx = sync.pos[0] - prevPos.x;
    float sdy = sync.pos[1] - prevPos.y;
    if (sdx * sdx + sdy * sdy > 4.0f) {
        CWorld::Remove(slot.veh);
        CWorld::Add(slot.veh);
    }
}

void ApplyTrailerSync(const SampTrailerSyncData &sync) {
    if (sync.trailerId >= kMaxVehicles || !GetValidVehicle(g_vehicles[sync.trailerId])) return;
    if (!IsFinitePos(sync.pos[0], sync.pos[1], sync.pos[2])) return;
    VehicleSlot &slot = g_vehicles[sync.trailerId];
    slot.hasSync = true;
    slot.lastSyncTime = g_worldAnimTime;
    slot.targetPos[0] = sync.pos[0];
    slot.targetPos[1] = sync.pos[1];
    slot.targetPos[2] = sync.pos[2];
    slot.targetQuat[0] = sync.quat[0];
    slot.targetQuat[1] = sync.quat[1];
    slot.targetQuat[2] = sync.quat[2];
    slot.targetQuat[3] = sync.quat[3];
    slot.moveSpeed[0] = sync.moveSpeed[0];
    slot.moveSpeed[1] = sync.moveSpeed[1];
    slot.moveSpeed[2] = sync.moveSpeed[2];
    slot.veh->m_vecTurnSpeed = CVector(sync.turnSpeed[0], sync.turnSpeed[1], sync.turnSpeed[2]);
}

CVehicle *GetVehicle(uint16_t vehicleId) {
    if (vehicleId >= kMaxVehicles) return nullptr;
    return GetValidVehicle(g_vehicles[vehicleId]);
}

uint16_t FindVehicleId(CVehicle *veh) {
    if (!veh) return 0xFFFF;
    for (int i = 0; i < kMaxVehicles; ++i) {
        if (g_vehicles[i].active && g_vehicles[i].veh == veh) {
            return (uint16_t)i;
        }
    }
    return 0xFFFF;
}

int GetVehicleCount() {
    return g_vehicleCount;
}

// ---------------------------------------------------------------------------
// Object Pool
// ---------------------------------------------------------------------------

void CreateObject(uint16_t objectId, int modelId, float x, float y, float z,
                  float rxDeg, float ryDeg, float rzDeg) {
    if (objectId >= kMaxObjects) return;
    if (modelId <= 0 || modelId >= 20000) return;
    if (!IsFinitePos(x, y, z)) return;

    DestroyObject(objectId);

    // Require valid ColModel before CWorld::Add to prevent GetBoundCentre null deref
    if (!EnsureModelLoaded(modelId, true)) {
        CBaseModelInfo *mi = CModelInfo::GetModelInfo(modelId);
        POOL_LOGW("CreateObject FAILED: obj=%u model=%d mi=%p stream=%d loaded=%d hasCol=%d",
                objectId, modelId, (void *)mi,
                CStreaming::HasValidStreamEntry(modelId) ? 1 : 0,
                CStreaming::HasModelLoaded(modelId) ? 1 : 0,
                mi ? (mi->HasColModel() ? 1 : 0) : -1);
        return;
    }

    CObject *obj = CObject::Create(modelId, true);
    if (!obj) return;

    obj->ObjectCreatedBy = MISSION_OBJECT;
    obj->Teleport(CVector(x, y, z), false);
    obj->SetOrientation(rxDeg * kDegToRad, ryDeg * kDegToRad, rzDeg * kDegToRad);
    CWorld::Add(obj);

    ObjectSlot &slot = g_objects[objectId];
    slot.active = true;
    slot.modelId = modelId;
    slot.obj = obj;
    slot.objHandle = CPools::GetObjectRef(obj);
    slot.currentRot[0] = rxDeg;
    slot.currentRot[1] = ryDeg;
    slot.currentRot[2] = rzDeg;
    slot.drawDistance = 0.0f;
    slot.noCameraCol = false;
    slot.attachedToPlayer = false;
    slot.attachPlayerId = 0xFFFF;
    slot.attachVehicleId = 0xFFFF;
    slot.attachObjectId = 0xFFFF;
    slot.attachSyncRot = true;
    g_objectCount++;
}

void DestroyObject(uint16_t objectId) {
    if (objectId >= kMaxObjects) return;
    ObjectSlot &slot = g_objects[objectId];
    for (int i = 0; i < kMaxObjectMaterials; ++i) {
        if (slot.materials[i].ownedTex && slot.materials[i].tex) {
            RwTextureDestroy(slot.materials[i].tex);
        }
        slot.materials[i] = ObjectMaterialOverride{};
    }
    slot.hasAnyMaterial = false;
    if (slot.obj) {
        CObject *validObj = GetValidObject(slot);
        if (validObj) {
            CWorld::Remove(validObj);
            delete validObj;
        }
        slot.obj = nullptr;
        slot.objHandle = -1;
        if (g_objectCount > 0) g_objectCount--;
    }
    slot.active = false;
}

void SetObjectPos(uint16_t objectId, float x, float y, float z) {
    if (objectId >= kMaxObjects || !IsFinitePos(x, y, z)) return;
    CObject *o = GetValidObject(g_objects[objectId]);
    if (!o) return;
    o->Teleport(CVector(x, y, z), false);
}

bool GetObjectPos(uint16_t objectId, float &x, float &y, float &z) {
    if (objectId >= kMaxObjects || !g_objects[objectId].active) return false;
    CObject *o = GetValidObject(g_objects[objectId]);
    if (!o) return false;
    const CVector &p = o->GetPosition();
    x = p.x; y = p.y; z = p.z;
    return true;
}

int GetObjectModelId(uint16_t objectId) {
    if (objectId >= kMaxObjects || !g_objects[objectId].active) return 0;
    return g_objects[objectId].modelId;
}

void SetObjectRot(uint16_t objectId, float rxDeg, float ryDeg, float rzDeg) {
    if (objectId >= kMaxObjects || !isfinite(rxDeg) || !isfinite(ryDeg) || !isfinite(rzDeg)) return;
    CObject *o = GetValidObject(g_objects[objectId]);
    if (!o) return;
    g_objects[objectId].currentRot[0] = rxDeg;
    g_objects[objectId].currentRot[1] = ryDeg;
    g_objects[objectId].currentRot[2] = rzDeg;
    g_objects[objectId].obj->SetOrientation(rxDeg * kDegToRad, ryDeg * kDegToRad, rzDeg * kDegToRad);
}

bool GetObjectRot(uint16_t objectId, float &rxDeg, float &ryDeg, float &rzDeg) {
    if (objectId >= kMaxObjects || !g_objects[objectId].active) return false;
    rxDeg = g_objects[objectId].currentRot[0];
    ryDeg = g_objects[objectId].currentRot[1];
    rzDeg = g_objects[objectId].currentRot[2];
    return true;
}

void SetObjectNoCameraCol(uint16_t objectId, bool noCol) {
    if (objectId >= kMaxObjects || !g_objects[objectId].active) return;
    g_objects[objectId].noCameraCol = noCol;
    if (CObject *o = GetValidObject(g_objects[objectId])) {
        o->m_pObjectInfo = &CObjectData::ms_aObjectInfo[noCol ? 1 : 0];
    }
}

void SetObjectDrawDistance(uint16_t objectId, float drawDist) {
    if (objectId >= kMaxObjects || !g_objects[objectId].active) return;
    g_objects[objectId].drawDistance = drawDist;
}

void AttachObjectToPlayer(uint16_t objectId, uint16_t playerId, bool isLocal,
                          float ox, float oy, float oz, float rx, float ry, float rz) {
    if (objectId >= kMaxObjects || !g_objects[objectId].active) return;
    ObjectSlot &slot = g_objects[objectId];
    slot.attachedToPlayer = (playerId != 0xFFFF);
    slot.attachedToLocal = isLocal;
    slot.attachPlayerId = playerId;
    slot.attachVehicleId = 0xFFFF;
    slot.attachObjectId = 0xFFFF;
    slot.attachOffset[0] = ox; slot.attachOffset[1] = oy; slot.attachOffset[2] = oz;
    slot.attachRot[0] = rx; slot.attachRot[1] = ry; slot.attachRot[2] = rz;
    if (CObject *o = GetValidObject(slot)) {
        o->SetUsesCollision(!slot.attachedToPlayer);
    }
}

void AttachObjectToVehicle(uint16_t objectId, uint16_t vehicleId,
                           float ox, float oy, float oz, float rx, float ry, float rz) {
    if (objectId >= kMaxObjects || !g_objects[objectId].active) return;
    ObjectSlot &slot = g_objects[objectId];
    slot.attachedToPlayer = false;
    slot.attachPlayerId = 0xFFFF;
    slot.attachObjectId = 0xFFFF;
    slot.attachVehicleId = vehicleId;
    slot.attachSyncRot = true;
    slot.attachOffset[0] = ox; slot.attachOffset[1] = oy; slot.attachOffset[2] = oz;
    slot.attachRot[0] = rx; slot.attachRot[1] = ry; slot.attachRot[2] = rz;
    if (CObject *o = GetValidObject(slot)) {
        o->SetUsesCollision(vehicleId == 0xFFFF);
    }
}

void AttachObjectToObject(uint16_t objectId, uint16_t parentObjectId,
                          float ox, float oy, float oz, float rx, float ry, float rz, bool syncRot) {
    if (objectId >= kMaxObjects || !g_objects[objectId].active) return;
    ObjectSlot &slot = g_objects[objectId];
    slot.attachedToPlayer = false;
    slot.attachPlayerId = 0xFFFF;
    slot.attachVehicleId = 0xFFFF;
    slot.attachObjectId = parentObjectId;
    slot.attachSyncRot = syncRot;
    slot.attachOffset[0] = ox; slot.attachOffset[1] = oy; slot.attachOffset[2] = oz;
    slot.attachRot[0] = rx; slot.attachRot[1] = ry; slot.attachRot[2] = rz;
    if (CObject *o = GetValidObject(slot)) {
        o->SetUsesCollision(parentObjectId == 0xFFFF);
    }
}

static bool g_matFontInitAttempted = false;
static bool g_matFontReady = false;
static std::vector<uint8_t> g_matFontBytes;
static stbtt_fontinfo g_matFontInfo{};

static bool EnsureMaterialTextFont() {
    if (g_matFontInitAttempted) return g_matFontReady;
    g_matFontInitAttempted = true;

    static const char *const kFontPaths[] = {
#if defined(_WIN32)
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
#elif defined(__ANDROID__)
        "/system/fonts/Roboto-Regular.ttf",
        "/system/fonts/DroidSans.ttf",
        "/system/fonts/NotoSans-Regular.ttf",
#elif defined(__APPLE__)
        "/System/Library/Fonts/Core/SFUI.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Helvetica.ttc",
#endif
    };
    for (const char *path : kFontPaths) {
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz > 0 && sz < 32 * 1024 * 1024) {
            g_matFontBytes.resize((size_t)sz);
            if (fread(g_matFontBytes.data(), 1, (size_t)sz, f) == (size_t)sz) {
                if (stbtt_InitFont(&g_matFontInfo, g_matFontBytes.data(),
                                   stbtt_GetFontOffsetForIndex(g_matFontBytes.data(), 0))) {
                    g_matFontReady = true;
                    fclose(f);
                    return true;
                }
            }
        }
        fclose(f);
        g_matFontBytes.clear();
    }
    return false;
}

static RwTexture *CreateRwTextureFromRGBA(const uint8_t *rgba, int width, int height, const char *name) {
    if (!rgba || width <= 0 || height <= 0) return nullptr;
    RwImage *img = RwImageCreate(width, height, 32);
    if (!img) return nullptr;
    RwImageSetPixels(img, (RwUInt8 *)rgba);
    RwImageSetStride(img, width * 4);

    RwInt32 rwW = width, rwH = height, rwD = 32, rwFlags = rwRASTERTYPETEXTURE;
    RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &rwW, &rwH, &rwD, &rwFlags);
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
    RwTextureSetFilterMode(tex, rwFILTERLINEAR);
    return tex;
}

static void MatSizeToDimensions(uint8_t matSize, int &w, int &h) {
    switch (matSize) {
    case 10:  w = 32;  h = 32;  break;
    case 20:  w = 64;  h = 32;  break;
    case 30:  w = 64;  h = 64;  break;
    case 40:  w = 128; h = 32;  break;
    case 50:  w = 128; h = 64;  break;
    case 60:  w = 128; h = 128; break;
    case 70:  w = 256; h = 32;  break;
    case 80:  w = 256; h = 64;  break;
    case 90:  w = 256; h = 128; break;
    case 100: w = 256; h = 256; break;
    case 110: w = 512; h = 64;  break;
    case 120: w = 512; h = 128; break;
    case 130: w = 512; h = 256; break;
    case 140: w = 512; h = 512; break;
    default:  w = 256; h = 128; break;
    }
}

void SetObjectMaterial(uint16_t objectId, uint8_t matIndex, int16_t modelId,
                       const char *txdName, const char *texName, uint32_t materialColor) {
    if (objectId >= kMaxObjects || matIndex >= kMaxObjectMaterials) return;
    ObjectSlot &slot = g_objects[objectId];
    if (!slot.active) return;

    ObjectMaterialOverride &ov = slot.materials[matIndex];
    if (ov.ownedTex && ov.tex) {
        RwTextureDestroy(ov.tex);
    }
    ov = ObjectMaterialOverride{};

    RwTexture *foundTex = nullptr;
    if (txdName && txdName[0] && texName && texName[0]) {
        int32 txdSlot = CTxdStore::FindTxdSlot(txdName);
        if (txdSlot < 0 && modelId > 0 && modelId < 20000) {
            EnsureModelLoaded(modelId, false);
            CBaseModelInfo *mi = CModelInfo::GetModelInfo(modelId);
            if (mi) txdSlot = mi->GetTexDictionary();
        }
        if (txdSlot >= 0) {
            if (!CTxdStore::GetTxd(txdSlot) && modelId > 0 && modelId < 20000) {
                EnsureModelLoaded(modelId, false);
            }
            if (RwTexDictionary *txd = CTxdStore::GetTxd(txdSlot)) {
                foundTex = RwTexDictionaryFindNamedTexture(txd, texName);
            }
            if (!foundTex) {
                CTxdStore::PushCurrentTxd();
                CTxdStore::SetCurrentTxd(txdSlot, nullptr);
                foundTex = CTxdStore::TxdStoreFindCB(texName);
                CTxdStore::PopCurrentTxd();
            }
        }
    }

    if (foundTex) {
        RwTextureAddRef(foundTex);
        ov.tex = foundTex;
        ov.ownedTex = true;
    }

    if (materialColor != 0) {
        ov.hasColor = true;
        ov.color.alpha = (RwUInt8)((materialColor >> 24) & 0xFF);
        ov.color.red   = (RwUInt8)((materialColor >> 16) & 0xFF);
        ov.color.green = (RwUInt8)((materialColor >> 8) & 0xFF);
        ov.color.blue  = (RwUInt8)(materialColor & 0xFF);
    }

    ov.active = (ov.tex != nullptr || ov.hasColor);
    slot.hasAnyMaterial = false;
    for (int i = 0; i < kMaxObjectMaterials; ++i) {
        if (slot.materials[i].active) {
            slot.hasAnyMaterial = true;
            break;
        }
    }
}

void SetObjectMaterialText(uint16_t objectId, uint8_t matIndex, uint8_t matSize,
                           const char *fontName, uint8_t fontSize, uint8_t bold,
                           uint32_t fontColor, uint32_t backColor, uint8_t align,
                           const char *text) {
    (void)fontName;
    if (objectId >= kMaxObjects || matIndex >= kMaxObjectMaterials) return;
    ObjectSlot &slot = g_objects[objectId];
    if (!slot.active) return;

    ObjectMaterialOverride &ov = slot.materials[matIndex];
    if (ov.ownedTex && ov.tex) {
        RwTextureDestroy(ov.tex);
    }
    ov = ObjectMaterialOverride{};

    int w = 256, h = 128;
    MatSizeToDimensions(matSize, w, h);

    std::vector<uint8_t> rgba((size_t)w * (size_t)h * 4, 0);
    uint8_t bgA = (uint8_t)((backColor >> 24) & 0xFF);
    uint8_t bgR = (uint8_t)((backColor >> 16) & 0xFF);
    uint8_t bgG = (uint8_t)((backColor >> 8) & 0xFF);
    uint8_t bgB = (uint8_t)(backColor & 0xFF);
    for (int i = 0; i < w * h; ++i) {
        rgba[i * 4 + 0] = bgR;
        rgba[i * 4 + 1] = bgG;
        rgba[i * 4 + 2] = bgB;
        rgba[i * 4 + 3] = bgA;
    }

    if (text && text[0] && EnsureMaterialTextFont()) {
        float pxSize = (fontSize > 0) ? (float)fontSize : 24.0f;
        float scale = stbtt_ScaleForPixelHeight(&g_matFontInfo, pxSize);
        int ascent = 0, descent = 0, lineGap = 0;
        stbtt_GetFontVMetrics(&g_matFontInfo, &ascent, &descent, &lineGap);
        float lineHeight = (float)(ascent - descent + lineGap) * scale;
        if (lineHeight < 4.0f) lineHeight = pxSize;

        // Parse lines and {RRGGBB} inline color tags
        struct TextSpan {
            uint32_t codepoint;
            uint8_t r, g, b, a;
        };
        std::vector<std::vector<TextSpan>> lines(1);
        uint8_t curR = (uint8_t)((fontColor >> 16) & 0xFF);
        uint8_t curG = (uint8_t)((fontColor >> 8) & 0xFF);
        uint8_t curB = (uint8_t)(fontColor & 0xFF);
        uint8_t curA = (uint8_t)((fontColor >> 24) & 0xFF);
        if (curA == 0 && (fontColor & 0x00FFFFFF) != 0) curA = 255;

        const char *p = text;
        while (*p) {
            if (*p == '\n') {
                lines.emplace_back();
                ++p;
                continue;
            }
            if (*p == '{' && std::strlen(p) >= 8 && p[7] == '}') {
                bool hexOk = true;
                for (int k = 1; k <= 6; ++k) {
                    char c = p[k];
                    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
                        hexOk = false;
                        break;
                    }
                }
                if (hexOk) {
                    unsigned int rgb = 0;
                    sscanf(p + 1, "%6x", &rgb);
                    curR = (uint8_t)((rgb >> 16) & 0xFF);
                    curG = (uint8_t)((rgb >> 8) & 0xFF);
                    curB = (uint8_t)(rgb & 0xFF);
                    p += 8;
                    continue;
                }
            }
            // Minimal UTF-8 decode
            uint32_t cp = (uint8_t)*p++;
            if ((cp & 0xE0) == 0xC0 && (*p & 0xC0) == 0x80) {
                cp = ((cp & 0x1F) << 6) | ((uint8_t)*p++ & 0x3F);
            } else if ((cp & 0xF0) == 0xE0 && (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) {
                cp = ((cp & 0x0F) << 12) | (((uint8_t)p[0] & 0x3F) << 6) | ((uint8_t)p[1] & 0x3F);
                p += 2;
            }
            if (cp != '\r') {
                lines.back().push_back({cp, curR, curG, curB, curA});
            }
        }

        float totalH = (float)lines.size() * lineHeight;
        float startY = ((float)h - totalH) * 0.5f + (float)ascent * scale;

        for (size_t li = 0; li < lines.size(); ++li) {
            const auto &line = lines[li];
            float lineW = 0.0f;
            for (const auto &sp : line) {
                int adv = 0, lsb = 0;
                stbtt_GetCodepointHMetrics(&g_matFontInfo, (int)sp.codepoint, &adv, &lsb);
                lineW += (float)adv * scale;
            }
            float penX = 4.0f;
            if (align == 1) penX = ((float)w - lineW) * 0.5f;
            else if (align == 2) penX = (float)w - lineW - 4.0f;
            float penY = startY + (float)li * lineHeight;

            for (const auto &sp : line) {
                int adv = 0, lsb = 0;
                stbtt_GetCodepointHMetrics(&g_matFontInfo, (int)sp.codepoint, &adv, &lsb);
                int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
                stbtt_GetCodepointBitmapBox(&g_matFontInfo, (int)sp.codepoint, scale, scale, &x0, &y0, &x1, &y1);
                int gw = x1 - x0;
                int gh = y1 - y0;
                if (gw > 0 && gh > 0) {
                    std::vector<uint8_t> glyph((size_t)gw * (size_t)gh, 0);
                    stbtt_MakeCodepointBitmap(&g_matFontInfo, glyph.data(), gw, gh, gw, scale, scale, (int)sp.codepoint);

                    int passes = bold ? 2 : 1;
                    for (int pass = 0; pass < passes; ++pass) {
                        int baseX = (int)penX + x0 + pass;
                        int baseY = (int)penY + y0;
                        for (int gy = 0; gy < gh; ++gy) {
                            int dy = baseY + gy;
                            if (dy < 0 || dy >= h) continue;
                            for (int gx = 0; gx < gw; ++gx) {
                                int dx = baseX + gx;
                                if (dx < 0 || dx >= w) continue;
                                uint8_t cov = glyph[gy * gw + gx];
                                if (cov == 0) continue;
                                uint32_t alpha = ((uint32_t)cov * (uint32_t)sp.a) / 255u;
                                uint8_t *dst = &rgba[(dy * w + dx) * 4];
                                uint32_t inv = 255u - alpha;
                                dst[0] = (uint8_t)((sp.r * alpha + dst[0] * inv) / 255u);
                                dst[1] = (uint8_t)((sp.g * alpha + dst[1] * inv) / 255u);
                                dst[2] = (uint8_t)((sp.b * alpha + dst[2] * inv) / 255u);
                                dst[3] = (uint8_t)std::min(255u, (unsigned)(alpha + (dst[3] * inv) / 255u));
                            }
                        }
                    }
                }
                penX += (float)adv * scale;
            }
        }
    }

    char texName[32];
    snprintf(texName, sizeof(texName), "samp_mat_%u_%u", objectId, matIndex);
    ov.tex = CreateRwTextureFromRGBA(rgba.data(), w, h, texName);
    ov.ownedTex = (ov.tex != nullptr);
    ov.active = (ov.tex != nullptr);

    slot.hasAnyMaterial = false;
    for (int i = 0; i < kMaxObjectMaterials; ++i) {
        if (slot.materials[i].active) {
            slot.hasAnyMaterial = true;
            break;
        }
    }
}

struct SavedObjMat {
    RpMaterial *mat;
    RwTexture *tex;
    RwRGBA color;
};
static SavedObjMat g_savedObjMats[512];
static int g_savedObjMatCount = 0;

struct ApplyObjMatCtx {
    const ObjectSlot *slot;
    int matIdx;
};

static RpMaterial *ApplyObjMatCB(RpMaterial *mat, void *data) {
    auto *ctx = static_cast<ApplyObjMatCtx *>(data);
    int idx = ctx->matIdx++;
    if (idx < kMaxObjectMaterials && ctx->slot->materials[idx].active && g_savedObjMatCount < 512) {
        const ObjectMaterialOverride &ov = ctx->slot->materials[idx];
        RwTexture *origTex = RpMaterialGetTexture(mat);
        // AddRef original texture so RpMaterialSetTexture(mat, ov.tex) cannot destroy a refCount==1 texture
        if (origTex) RwTextureAddRef(origTex);
        g_savedObjMats[g_savedObjMatCount++] = {mat, origTex, *RpMaterialGetColor(mat)};
        if (ov.tex) {
            RpMaterialSetTexture(mat, ov.tex);
        }
        if (ov.hasColor) {
            RpMaterialSetColor(mat, &ov.color);
        }
    }
    return mat;
}

static RpAtomic *ApplyObjAtomicCB(RpAtomic *atomic, void *data) {
    if (RpGeometry *geom = RpAtomicGetGeometry(atomic)) {
        RpGeometryForAllMaterials(geom, ApplyObjMatCB, data);
    }
    return atomic;
}

void OnPreRenderObject(void *objPtr) {
    g_savedObjMatCount = 0;
    CObject *obj = static_cast<CObject *>(objPtr);
    if (!obj || !obj->m_pRwObject) return;

    const ObjectSlot *found = nullptr;
    for (int i = 0; i < kMaxObjects; ++i) {
        if (g_objects[i].active && g_objects[i].hasAnyMaterial && g_objects[i].obj == obj) {
            found = &g_objects[i];
            break;
        }
    }
    if (!found) return;

    ApplyObjMatCtx ctx{found, 0};
    RwUInt8 rwType = RwObjectGetType(obj->m_pRwObject);
    if (rwType == rpATOMIC) {
        ApplyObjAtomicCB(reinterpret_cast<RpAtomic *>(obj->m_pRwObject), &ctx);
    } else if (rwType == rpCLUMP) {
        RpClumpForAllAtomics(reinterpret_cast<RpClump *>(obj->m_pRwObject), ApplyObjAtomicCB, &ctx);
    }
}

void OnPostRenderObject(void *objPtr) {
    (void)objPtr;
    for (int i = 0; i < g_savedObjMatCount; ++i) {
        RpMaterial *mat = g_savedObjMats[i].mat;
        RwTexture *origTex = g_savedObjMats[i].tex;
        RpMaterialSetTexture(mat, origTex);
        if (origTex) RwTextureDestroy(origTex); // release our temporary AddRef
        RpMaterialSetColor(mat, &g_savedObjMats[i].color);
    }
    g_savedObjMatCount = 0;
}

CObject *GetObject(uint16_t objectId) {
    if (objectId >= kMaxObjects) return nullptr;
    return GetValidObject(g_objects[objectId]);
}

uint16_t FindObjectId(CObject *obj) {
    if (!obj) return 0xFFFF;
    for (int i = 0; i < kMaxObjects; ++i) {
        if (g_objects[i].active && g_objects[i].obj == obj) {
            return (uint16_t)i;
        }
    }
    return 0xFFFF;
}

int GetObjectCount() {
    return g_objectCount;
}

// ---------------------------------------------------------------------------
// Actor Pool
// ---------------------------------------------------------------------------

void CreateActor(uint16_t actorId, int skinId, float x, float y, float z, float rotZ, float health, bool invulnerable) {
    if (actorId >= kMaxActors || !IsFinitePos(x, y, z)) return;
    DestroyActor(actorId);
    if (skinId < 0 || skinId > 311 || skinId == 74) skinId = 0;
    if (!EnsureModelLoaded(skinId)) {
        skinId = 0;
        if (!EnsureModelLoaded(0)) return;
    }
    CPed *ped = new CCivilianPed(PEDTYPE_CIVMALE, (uint32)skinId);
    if (!ped) return;
    ped->SetCharCreatedBy(2);
    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        intel->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
        intel->SetPedDecisionMakerTypeInGroup(CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
    }
    ped->Teleport(CVector(x, y, z), false);
    float rad = rotZ * kDegToRad;
    ped->SetHeading(rad);
    ped->m_fCurrentHeading = rad;
    ped->m_fDesiredHeading = rad;
    ped->m_nHealth = (health > 0.0f) ? health : 100.0f;
    if (invulnerable) {
        ped->m_nPhysicalFlags.bNotDamagedByBullets = 1;
        ped->m_nPhysicalFlags.bNotDamagedByFlames = 1;
        ped->m_nPhysicalFlags.bNotDamagedByCollisions = 1;
        ped->m_nPhysicalFlags.bNotDamagedByMelee = 1;
        ped->m_nPhysicalFlags.bIgnoresExplosions = 1;
    }
    CWorld::Add(ped);

    ActorSlot &s = g_actors[actorId];
    s.active = true;
    s.skinId = skinId;
    s.invulnerable = invulnerable;
    s.ped = ped;
    s.pedHandle = CPools::GetPedRef(ped);
    POOL_LOGI("Streamed IN actor %u skin=%d at (%.1f, %.1f, %.1f)", actorId, skinId, x, y, z);
}

void DestroyActor(uint16_t actorId) {
    if (actorId >= kMaxActors) return;
    ActorSlot &s = g_actors[actorId];
    if (CPed *p = GetValidActorPed(s)) {
        CWorld::Remove(p);
        delete p;
    }
    s.ped = nullptr;
    s.pedHandle = -1;
    s.active = false;
}

void SetActorPos(uint16_t actorId, float x, float y, float z) {
    if (actorId >= kMaxActors || !IsFinitePos(x, y, z)) return;
    if (CPed *p = GetValidActorPed(g_actors[actorId])) {
        p->Teleport(CVector(x, y, z), false);
    }
}

void SetActorFacingAngle(uint16_t actorId, float rotZ) {
    if (actorId >= kMaxActors) return;
    if (CPed *p = GetValidActorPed(g_actors[actorId])) {
        float rad = rotZ * kDegToRad;
        p->SetHeading(rad);
        p->m_fCurrentHeading = rad;
        p->m_fDesiredHeading = rad;
    }
}

void SetActorHealth(uint16_t actorId, float health) {
    if (actorId >= kMaxActors) return;
    if (CPed *p = GetValidActorPed(g_actors[actorId])) {
        p->m_nHealth = health;
    }
}

void ApplyActorAnimation(uint16_t actorId, const char *lib, const char *name,
                         float fDelta, bool loop, bool lockX, bool lockY, bool freeze, uint32_t timeMs) {
    if (actorId >= kMaxActors) return;
    if (CPed *p = GetValidActorPed(g_actors[actorId])) {
        ApplyPlayerAnimation(p, lib, name, fDelta, loop, lockX, lockY, freeze, timeMs);
    }
}

void ClearActorAnimations(uint16_t actorId) {
    if (actorId >= kMaxActors) return;
    if (CPed *p = GetValidActorPed(g_actors[actorId])) {
        ClearPlayerAnimations(p);
    }
}

uint16_t FindActorId(CPed *ped) {
    if (!ped) return 0xFFFF;
    for (int i = 0; i < kMaxActors; ++i) {
        if (g_actors[i].active && g_actors[i].ped == ped) return (uint16_t)i;
    }
    return 0xFFFF;
}

// ---------------------------------------------------------------------------
// GangZone Pool
// ---------------------------------------------------------------------------

void AddGangZone(uint16_t zoneId, float minX, float minY, float maxX, float maxY, uint32_t color) {
    if (zoneId >= kMaxGangZones) return;
    GangZoneSlot &z = g_gangZones[zoneId];
    z.active = true;
    z.minX = minX; z.minY = minY; z.maxX = maxX; z.maxY = maxY;
    z.color = color;
    z.flashing = false;
    z.flashColor = 0;
}

void RemoveGangZone(uint16_t zoneId) {
    if (zoneId >= kMaxGangZones) return;
    g_gangZones[zoneId].active = false;
    g_gangZones[zoneId].flashing = false;
}

void FlashGangZone(uint16_t zoneId, uint32_t flashColor) {
    if (zoneId >= kMaxGangZones || !g_gangZones[zoneId].active) return;
    g_gangZones[zoneId].flashing = true;
    g_gangZones[zoneId].flashColor = flashColor;
}

void StopFlashGangZone(uint16_t zoneId) {
    if (zoneId >= kMaxGangZones) return;
    g_gangZones[zoneId].flashing = false;
}

void RenderGangZones(bool bFullMap) {
    bool flashAlt = (((int)(g_worldAnimTime * 2.0f)) & 1) != 0;
    for (int i = 0; i < kMaxGangZones; ++i) {
        const GangZoneSlot &z = g_gangZones[i];
        if (!z.active) continue;
        uint32_t col = (z.flashing && flashAlt) ? z.flashColor : z.color;
        // SA-MP wire gangzone color is ABGR
        uint8_t r = (uint8_t)(col & 0xFF);
        uint8_t g = (uint8_t)((col >> 8) & 0xFF);
        uint8_t b = (uint8_t)((col >> 16) & 0xFF);
        uint8_t a = (uint8_t)((col >> 24) & 0xFF);
        if (a == 0) continue;
        CRect rect;
        rect.left = z.minX;
        rect.right = z.maxX;
        rect.top = z.maxY;
        rect.bottom = z.minY;
        CRadar::DrawAreaOnRadar(rect, CRGBA(r, g, b, a), bFullMap);
    }
}

void *FindTextureRaster(const char *txdName, const char *texName) {
    if (!txdName || !txdName[0] || !texName || !texName[0]) return nullptr;
    int32 slot = CTxdStore::FindTxdSlot(txdName);
    if (slot < 0) return nullptr;
    RwTexDictionary *txd = CTxdStore::GetTxd(slot);
    if (!txd) {
        int32 resId = slot + RESOURCE_ID_TXD;
        if (CStreaming::HasValidStreamEntry(resId)) {
            CStreaming::RequestModel(resId, STRFLAG_PRIORITY_LOAD);
            CStreaming::LoadAllRequestedModels(true);
            txd = CTxdStore::GetTxd(slot);
        }
    }
    if (!txd) return nullptr;
    RwTexture *tex = RwTexDictionaryFindNamedTexture(txd, texName);
    if (!tex) {
        CTxdStore::PushCurrentTxd();
        CTxdStore::SetCurrentTxd(slot, nullptr);
        tex = CTxdStore::TxdStoreFindCB(texName);
        CTxdStore::PopCurrentTxd();
    }
    return tex ? (void *)RwTextureGetRaster(tex) : nullptr;
}

// ---------------------------------------------------------------------------
// Per-frame smooth interpolation for all remote entities
// ---------------------------------------------------------------------------

void UpdateAll(float dt) {
    float alpha = dt * 12.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    if (alpha < 0.05f) alpha = 0.05f;

    // 1. Update synced vehicles first (smooth dead-reckoning + slerp, zero per-frame Teleport stutter)
    CPlayerPed *myPed = CWorld::Players[0].pPed;
    CVehicle *localOccupiedVeh = (myPed && myPed->m_nPedFlags.bInVehicle) ? myPed->m_pMyVehicle : nullptr;
    // Only skip remote sync on a vehicle the local player is actually DRIVING.
    // When the local player is a PASSENGER (pDriver != myPed), we MUST apply the
    // remote driver's vehicle sync so the car moves smoothly with the driver!
    CVehicle *localDrivenVeh = (localOccupiedVeh && localOccupiedVeh->pDriver == myPed)
                                   ? localOccupiedVeh
                                   : nullptr;
    float posAlpha = 1.0f - expf(-dt * 14.0f);
    float rotAlpha = 1.0f - expf(-dt * 16.0f);
    if (posAlpha > 1.0f) posAlpha = 1.0f;
    if (rotAlpha > 1.0f) rotAlpha = 1.0f;
    float gtaTickStep = dt * 50.0f;
    if (gtaTickStep > 2.5f) gtaTickStep = 2.5f;

    for (int i = 0; i < kMaxVehicles; ++i) {
        VehicleSlot &slot = g_vehicles[i];
        if (!slot.active || !slot.hasSync) continue;
        if (!GetValidVehicle(slot)) { slot.active = false; continue; }

        // Never fight the local player's own DRIVEN vehicle
        if (slot.veh == localDrivenVeh) {
            slot.hasSync = false;
            continue;
        }

        // DisableRemoteVehicleCollisions: toggle collision on occupied remote vehicles
        if (g_disableRemoteVehCollisions && slot.veh->pDriver != nullptr &&
            slot.veh->pDriver != myPed && slot.veh != localOccupiedVeh) {
            slot.veh->SetUsesCollision(false);
        } else if (!g_disableRemoteVehCollisions && !slot.veh->GetUsesCollision()) {
            slot.veh->SetUsesCollision(true);
        }

        // Expire stale sync cleanly when remote driver exits or stops syncing
        float sinceSync = g_worldAnimTime - slot.lastSyncTime;
        if (sinceSync > 1.5f) {
            slot.hasSync = false;
            continue;
        }

        // Dead-reckoning: advance targetPos smoothly by synced velocity between 30Hz packets
        if (sinceSync < 0.25f) {
            slot.targetPos[0] += slot.moveSpeed[0] * gtaTickStep;
            slot.targetPos[1] += slot.moveSpeed[1] * gtaTickStep;
            slot.targetPos[2] += slot.moveSpeed[2] * gtaTickStep;
        }

        CVector cur = slot.veh->GetPosition();
        float dx = slot.targetPos[0] - cur.x;
        float dy = slot.targetPos[1] - cur.y;
        float dz = slot.targetPos[2] - cur.z;
        float distSq = dx * dx + dy * dy + dz * dz;

        if (distSq > 36.0f) {
            // Large teleport/warp (> 6m): snap cleanly
            slot.veh->Teleport(CVector(slot.targetPos[0], slot.targetPos[1], slot.targetPos[2]), false);
            ApplySampQuatToMatrix(slot.veh->GetMatrix(), slot.targetQuat);
            slot.lastSectorPos[0] = slot.targetPos[0];
            slot.lastSectorPos[1] = slot.targetPos[1];
            slot.lastSectorPos[2] = slot.targetPos[2];
        } else {
            // Smooth position blend directly on matrix (no Teleport physics reset!)
            CVector newPos(cur.x + dx * posAlpha, cur.y + dy * posAlpha, cur.z + dz * posAlpha);
            slot.veh->SetPosition(newPos);

            // Smooth Slerp orientation from current matrix to targetQuat
            RwMatrix curRwMat;
            slot.veh->GetMatrix().CopyToRwMatrix(&curRwMat);
            CQuaternion curQ;
            curQ.Set(curRwMat);
            curQ.Normalise();

            CQuaternion tgtQ(-slot.targetQuat[1], -slot.targetQuat[2], -slot.targetQuat[3], slot.targetQuat[0]);
            if (tgtQ.GetLengthSquared() > 0.0001f) {
                tgtQ.Normalise();
                CQuaternion blended;
                blended.Slerp(curQ, tgtQ, rotAlpha);
                blended.Normalise();
                RwMatrix outMat;
                blended.Get(&outMat);
                CMatrix &m = slot.veh->GetMatrix();
                m.xx = outMat.right.x; m.yx = outMat.right.y; m.zx = outMat.right.z;
                m.xy = outMat.up.x;    m.yy = outMat.up.y;    m.zy = outMat.up.z;
                m.xz = outMat.at.x;    m.yz = outMat.at.y;    m.zz = outMat.at.z;
            }

            // Refresh CWorld sector lists when vehicle moves > 2m so collisions & culling stay accurate
            float sdx = newPos.x - slot.lastSectorPos[0];
            float sdy = newPos.y - slot.lastSectorPos[1];
            if (sdx * sdx + sdy * sdy > 4.0f) {
                CWorld::Remove(slot.veh);
                CWorld::Add(slot.veh);
                slot.lastSectorPos[0] = newPos.x;
                slot.lastSectorPos[1] = newPos.y;
                slot.lastSectorPos[2] = newPos.z;
            }
        }

        slot.veh->m_vecMoveSpeed = CVector(slot.moveSpeed[0], slot.moveSpeed[1], slot.moveSpeed[2]);
        slot.veh->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        slot.veh->m_fSteerAngle = slot.steerAngle;
        slot.veh->m_fGasPedal = slot.gasPedal;
        slot.veh->m_fBrakePedal = slot.brakePedal;
        if (slot.veh->pDriver && slot.veh->pDriver != FindPlayerPed(-1)) {
            if (slot.veh->GetStatus() == STATUS_ABANDONED) {
                slot.veh->SetStatus(STATUS_PHYSICS);
            }
            if (slot.veh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE) {
                CBike *bike = (CBike *)slot.veh;
                bike->m_nBikeFlags.bOnSideStand = false;
                bike->m_nBikeFlags.bGettingPickedUp = false;
                // Only lean the bike body when moving; when stopped, A/D only turns the front wheel/bars.
                float bikeSpd = hypotf(slot.moveSpeed[0], slot.moveSpeed[1]);
                float leanScale = (bikeSpd > 0.03f) ? ((bikeSpd - 0.03f) / 0.22f) : 0.0f;
                if (leanScale > 1.0f) leanScale = 1.0f;
                float targetLean = -slot.steerAngle * 0.45f * leanScale;
                bike->RideAnimData.m_fDesiredLeanAngle = targetLean;
                bike->RideAnimData.m_fLeanAngle += (targetLean - bike->RideAnimData.m_fLeanAngle) * rotAlpha;
                bike->RideAnimData.m_fLeanFwd += (slot.bikeLeanFwd - bike->RideAnimData.m_fLeanFwd) * rotAlpha;
                bike->m_bLeanMatrix = false;
            } else if (slot.veh->GetVehicleType() == VEHICLE_TYPE_HELI) {
                CHeli *heli = (CHeli *)slot.veh;
                if (slot.veh->m_nVehicleFlags.bEngineOn || hypotf(slot.moveSpeed[0], slot.moveSpeed[1]) > 0.01f) {
                    heli->m_fMainRotorAngle += dt * 18.0f;
                    heli->m_fRearRotorAngle += dt * 24.0f;
                }
            } else if (slot.veh->GetVehicleType() == VEHICLE_TYPE_PLANE) {
                CPlane *plane = (CPlane *)slot.veh;
                if (slot.veh->m_nVehicleFlags.bEngineOn || hypotf(slot.moveSpeed[0], slot.moveSpeed[1]) > 0.01f) {
                    plane->m_fPropellerAngle += dt * 22.0f;
                }
            } else if (IsAutomobileType(slot.veh)) {
                CAutomobile *car = (CAutomobile *)slot.veh;
                if (slot.nitroActive && slot.veh->m_nNitroBoosts != 0) {
                    car->DoNitroEffect(dt);
                } else if (car->m_pFxSysNitro1 || car->m_pFxSysNitro2) {
                    car->StopNitroEffect();
                }
            }
        }
        if (slot.hornOn) {
            slot.veh->m_nHornPattern = 0;
            slot.veh->m_cHorn = 15; // HornPattern[0][44 - 15] == 1
        } else if (slot.veh->m_cHorn > 0 && slot.veh->pDriver != FindPlayerPed(-1)) {
            slot.veh->m_cHorn = 0;
        }
        slot.veh->UpdateRwMatrix();
        slot.veh->UpdateRwFrame();
    }

    // 2. Update synced remote players (frame-rate independent tight melee PvP interpolation)
    float pedPosAlpha = 1.0f - expf(-dt * 24.0f);
    float pedRotAlpha = 1.0f - expf(-dt * 28.0f);
    float spdAlpha = 1.0f - expf(-dt * 14.0f);
    if (pedPosAlpha > 1.0f) pedPosAlpha = 1.0f;
    if (pedRotAlpha > 1.0f) pedRotAlpha = 1.0f;
    if (spdAlpha > 1.0f) spdAlpha = 1.0f;

    for (int i = 0; i < kMaxPlayers; ++i) {
        RemotePlayerSlot &slot = g_players[i];
        if (!slot.streamedIn || !slot.hasSync) continue;
        CPed *ped = GetValidPed(slot);
        if (!ped) { slot.streamedIn = false; continue; }

        // Keep dead remote corpses grounded & still until respawn
        if (slot.isDead) {
            ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            continue;
        }

        // If seated in a streamed vehicle, let GTA:SA keep the ped attached to the seat
        if (slot.inVehicleId != 0xFFFF && ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle) {
            continue;
        }

        // Vehicle or object surfing: track relative offset on top of moving vehicle/object
        bool isSurfing = false;
        if (slot.surfVehicleId >= 1 && slot.surfVehicleId < kMaxVehicles) {
            if (CVehicle *surfVeh = GetValidVehicle(g_vehicles[slot.surfVehicleId])) {
                const CMatrix &m = surfVeh->GetMatrix();
                const CVector &vp = surfVeh->GetPosition();
                const float *o = slot.surfOffsets;
                slot.targetPos[0] = vp.x + m.xx * o[0] + m.xy * o[1] + m.xz * o[2];
                slot.targetPos[1] = vp.y + m.yx * o[0] + m.yy * o[1] + m.yz * o[2];
                slot.targetPos[2] = vp.z + m.zx * o[0] + m.zy * o[1] + m.zz * o[2];
                isSurfing = true;
            }
        } else if (slot.surfVehicleId >= kMaxVehicles && slot.surfVehicleId < kMaxVehicles + kMaxObjects) {
            uint16_t oid = (uint16_t)(slot.surfVehicleId - kMaxVehicles);
            if (CObject *surfObj = GetValidObject(g_objects[oid])) {
                const CMatrix &m = surfObj->GetMatrix();
                const CVector &op = surfObj->GetPosition();
                const float *o = slot.surfOffsets;
                slot.targetPos[0] = op.x + m.xx * o[0] + m.xy * o[1] + m.xz * o[2];
                slot.targetPos[1] = op.y + m.yx * o[0] + m.yy * o[1] + m.yz * o[2];
                slot.targetPos[2] = op.z + m.zx * o[0] + m.zy * o[1] + m.zz * o[2];
                isSurfing = true;
            }
        }
        if (!isSurfing) {
            // Bounded dead-reckoning using GTA's 50Hz velocity units (m per 20ms tick).
            // During close-quarters melee PvP, tighten extrapolation so a remote fighter
            // never overshoots past the local player and flips sides when separated.
            float sinceSync = g_worldAnimTime - slot.lastSyncTime;
            if (sinceSync < 0.0f) sinceSync = 0.0f;
            bool inMeleeClose = (g_worldAnimTime <= slot.meleeSwingUntil) ||
                                ((g_worldAnimTime - slot.lastMeleeTime) < 0.35f);
            CPlayerPed *localPedCheck = CWorld::Players[0].pPed;
            bool nearLocal = false;
            CVector lpCheck(0.0f, 0.0f, 0.0f);
            if (localPedCheck && !localPedCheck->m_nPedFlags.bInVehicle && localPedCheck->m_nHealth > 0.0f) {
                lpCheck = localPedCheck->GetPosition();
                float ldx = slot.syncedPos[0] - lpCheck.x;
                float ldy = slot.syncedPos[1] - lpCheck.y;
                if (fabsf(slot.syncedPos[2] - lpCheck.z) < 1.5f && (ldx * ldx + ldy * ldy) < 2.2f * 2.2f) {
                    nearLocal = true;
                }
            }
            float maxExtrapSec = (inMeleeClose || nearLocal) ? 0.04f : 0.10f;
            float maxExtrapDist = (inMeleeClose || nearLocal) ? 0.14f : 0.45f;
            float extrapTicks = (sinceSync < maxExtrapSec ? sinceSync : maxExtrapSec) * 50.0f;
            float ex = slot.moveSpeed[0] * extrapTicks;
            float ey = slot.moveSpeed[1] * extrapTicks;
            float ez = slot.moveSpeed[2] * extrapTicks;
            float eLenSq = ex * ex + ey * ey + ez * ez;
            if (eLenSq > maxExtrapDist * maxExtrapDist) {
                float sc = maxExtrapDist / sqrtf(eLenSq);
                ex *= sc; ey *= sc; ez *= sc;
            }
            float tx = slot.syncedPos[0] + ex;
            float ty = slot.syncedPos[1] + ey;
            float tz = slot.syncedPos[2] + ez;
            // Never let dead-reckoning project a remote fighter into/past the local player's capsule
            if (nearLocal) {
                float tdx = tx - lpCheck.x;
                float tdy = ty - lpCheck.y;
                if (tdx * tdx + tdy * tdy < 0.62f * 0.62f) {
                    tx = slot.syncedPos[0];
                    ty = slot.syncedPos[1];
                }
            }
            slot.targetPos[0] = tx;
            slot.targetPos[1] = ty;
            slot.targetPos[2] = tz;
        }

        CVector cur = ped->GetPosition();
        float dx = slot.targetPos[0] - cur.x;
        float dy = slot.targetPos[1] - cur.y;
        float dz = slot.targetPos[2] - cur.z;
        float distSq = dx * dx + dy * dy + dz * dz;

        CVector finalPos = cur;
        bool posChanged = false;
        if (isSurfing) {
            // Lock directly onto the moving vehicle/object surface with zero lerp lag
            // and suppress gravity so the ped never sinks through the roof.
            finalPos = CVector(slot.targetPos[0], slot.targetPos[1], slot.targetPos[2]);
            posChanged = true;
            ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        }
        if (!isSurfing && distSq > 25.0f) {
            finalPos = CVector(slot.targetPos[0], slot.targetPos[1], slot.targetPos[2]);
            ped->Teleport(finalPos, false);
            slot.lastSectorPos[0] = finalPos.x;
            slot.lastSectorPos[1] = finalPos.y;
            slot.lastSectorPos[2] = finalPos.z;
        } else {
            if (!isSurfing && distSq > 0.0001f) {
                // Smooth position update without Teleport() resetting tasks/ground state
                finalPos = CVector(cur.x + dx * pedPosAlpha, cur.y + dy * pedPosAlpha, cur.z + dz * pedPosAlpha);
                posChanged = true;
            }

            // Enforce solid ped-vs-ped capsule separation against local player using the
            // server-synced side normal so fighters never clip through OR flip to the wrong side.
            if (CPlayerPed *localPed = CWorld::Players[0].pPed) {
                if (!localPed->m_nPedFlags.bInVehicle && localPed->m_nHealth > 0.0f) {
                    CVector lp = localPed->GetPosition();
                    if (fabsf(finalPos.z - lp.z) < 1.35f) {
                        float rx = finalPos.x - lp.x;
                        float ry = finalPos.y - lp.y;
                        float rDist = sqrtf(rx * rx + ry * ry);
                        constexpr float kMinPedSep = 0.62f;
                        if (rDist < kMinPedSep) {
                            float srx = slot.syncedPos[0] - lp.x;
                            float sry = slot.syncedPos[1] - lp.y;
                            float srDist = sqrtf(srx * srx + sry * sry);
                            if (srDist > 0.05f) {
                                rx = srx / srDist;
                                ry = sry / srDist;
                            } else if (rDist > 0.01f) {
                                rx /= rDist;
                                ry /= rDist;
                            } else {
                                rx = sinf(slot.targetHeading);
                                ry = -cosf(slot.targetHeading);
                            }
                            finalPos.x = lp.x + rx * kMinPedSep;
                            finalPos.y = lp.y + ry * kMinPedSep;
                            posChanged = true;
                        }
                    }
                }
            }

            if (posChanged) {
                ped->SetPosition(finalPos);

                // Refresh CWorld sector lists frequently (every 0.5m) so ped-to-ped & melee collision stay solid
                float sdx = finalPos.x - slot.lastSectorPos[0];
                float sdy = finalPos.y - slot.lastSectorPos[1];
                if (sdx * sdx + sdy * sdy > 0.25f) {
                    CWorld::Remove(ped);
                    CWorld::Add(ped);
                    slot.lastSectorPos[0] = finalPos.x;
                    slot.lastSectorPos[1] = finalPos.y;
                    slot.lastSectorPos[2] = finalPos.z;
                }
            }
        }

        // Smooth shortest-angle heading interpolation BEFORE syncing RenderWare matrix/frame
        float curH = ped->m_fCurrentHeading;
        float diffH = slot.targetHeading - curH;
        while (diffH > kPi) diffH -= 2.0f * kPi;
        while (diffH < -kPi) diffH += 2.0f * kPi;
        float nextH = curH + diffH * pedRotAlpha;
        ped->m_fCurrentHeading = nextH;
        ped->m_fDesiredHeading = slot.targetHeading;
        ped->SetHeading(nextH);

        if (posChanged || fabsf(diffH) > 0.001f) {
            ped->UpdateRwMatrix();
            ped->UpdateRwFrame();
        }

        // Disable gravity & zero physics velocity so GTA physics don't fight synced interpolation
        ped->m_nPhysicalFlags.bDoGravity = 0;
        ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);

        // Per-frame active melee strike window check (handles mid-swing lunges & moving targets)
        if (!slot.meleeSwingHitConsumed && g_worldAnimTime <= slot.meleeSwingUntil &&
            !slot.isDead && slot.currentWeapon <= 15 && g_onRemoteMeleeHit &&
            (g_worldAnimTime - slot.lastSyncTime) < 0.5f &&
            (g_worldAnimTime - slot.lastMeleeHitTime) >= 0.52f) {
            if (CPlayerPed *localPed = CWorld::Players[0].pPed) {
                if (localPed->m_nHealth > 0.0f && !localPed->m_nPedFlags.bInVehicle) {
                    CVector ap = ped->GetPosition();
                    CVector lp = localPed->GetPosition();
                    float mdx = lp.x - ap.x;
                    float mdy = lp.y - ap.y;
                    float mdz = lp.z - ap.z;
                    float dist2D = sqrtf(mdx * mdx + mdy * mdy);
                    float sdx = lp.x - slot.syncedPos[0];
                    float sdy = lp.y - slot.syncedPos[1];
                    float sDist2D = sqrtf(sdx * sdx + sdy * sdy);
                    float reach = (slot.currentWeapon == 8 || slot.currentWeapon == 2 || slot.currentWeapon == 5 ||
                                   slot.currentWeapon == 6 || slot.currentWeapon == 7 || slot.currentWeapon == 9 ||
                                   slot.currentWeapon == 15)
                                      ? 1.85f
                                      : ((slot.currentWeapon == 3 || slot.currentWeapon == 4) ? 1.60f : 1.35f);
                    if (dist2D <= reach && sDist2D <= (reach + 0.35f) && fabsf(mdz) < 1.35f) {
                        float fwdX = -sinf(slot.targetHeading);
                        float fwdY = cosf(slot.targetHeading);
                        float dot = (dist2D > 0.05f) ? ((mdx * fwdX + mdy * fwdY) / dist2D) : 1.0f;
                        if ((dot >= 0.40f || dist2D < 0.85f) &&
                            CWorld::GetIsLineOfSightClear(CVector(ap.x, ap.y, ap.z + 0.5f),
                                                          CVector(lp.x, lp.y, lp.z + 0.5f),
                                                          true, true, false, true, false, false, false)) {
                            slot.meleeSwingHitConsumed = true;
                            slot.lastMeleeHitTime = g_worldAnimTime;
                            g_onRemoteMeleeHit((uint16_t)i, slot.currentWeapon);
                        }
                    }
                }
            }
        }

        // Drive native GTA:SA locomotion directly from synced keys (KEY_WALK/KEY_SPRINT) + speed
        // so players never flicker through WALK while starting/stopping a RUN or SPRINT.
        if (ped->m_pRwObject && ped->m_nHealth > 0.0f) {
            float rawSpd = hypotf(slot.moveSpeed[0], slot.moveSpeed[1]);
            slot.smoothSpeed = slot.smoothSpeed + (rawSpd - slot.smoothSpeed) * spdAlpha;
            float s = slot.smoothSpeed;

            bool keyWalk = (slot.lastKeys & 1024) != 0;   // KEY_WALK (Alt)
            bool keySprint = (slot.lastKeys & 8) != 0;    // KEY_SPRINT (Space)
            bool isMoving = (slot.lastMoveState == PEDMOVE_STILL)
                                ? (s > 0.018f || (slot.hasMoveInput && rawSpd > 0.008f))
                                : (s > 0.010f || (slot.hasMoveInput && rawSpd > 0.005f));

            int desired = PEDMOVE_STILL;
            if (isMoving) {
                if (keyWalk) {
                    desired = PEDMOVE_WALK;
                } else if (keySprint || s > 0.155f) {
                    desired = PEDMOVE_SPRINT;
                } else if (slot.lastMoveState == PEDMOVE_SPRINT && s > 0.125f) {
                    desired = PEDMOVE_SPRINT;
                } else if (!slot.hasMoveInput && s < 0.055f) {
                    desired = PEDMOVE_WALK;
                } else {
                    desired = PEDMOVE_RUN;
                }
            }

            bool moveStateChanged = (desired != slot.lastMoveState);
            slot.lastMoveState = desired;
            // Don't stomp over an active synced/melee attack animation (e.g. Katana slash) with SetMoveAnim.
            // Auto-clear playingSyncedAnim once the non-looped named anim task finishes naturally.
            bool hasNamedAnimTask = false;
            if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
                CTaskManager *tm = intel->GetTaskManager();
                // Abort any accidental GTA:SA civilian AI event-response tasks on remote players
                for (int prio : {CTaskManager::TASK_PRIORITY_PHYSICAL_RESPONSE,
                                 CTaskManager::TASK_PRIORITY_EVENT_RESPONSE_TEMP,
                                 CTaskManager::TASK_PRIORITY_EVENT_RESPONSE_NONTEMP}) {
                    if (CTask *evTask = tm->GetTask(prio)) {
                        evTask->MakeAbortable(ped, CTask::ABORT_PRIORITY_IMMEDIATE, nullptr);
                        tm->SetTask(nullptr, prio, true);
                    }
                }
                CTask *prim = tm->GetTask(CTaskManager::TASK_PRIORITY_PRIMARY);
                hasNamedAnimTask = (prim && prim->GetTaskType() == CTaskTypes::TASK_SIMPLE_NAMED_ANIM) ||
                                   (intel->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_NAMED_ANIM) != nullptr);
            }
            if (slot.playingSyncedAnim && !hasNamedAnimTask && slot.specialAction < 5 &&
                (g_worldAnimTime - slot.lastMeleeTime) >= 0.45f) {
                slot.playingSyncedAnim = false;
                slot.playingPartialAnim = false;
            }
            if (!hasNamedAnimTask && slot.playingPartialAnim &&
                (g_worldAnimTime - slot.lastMeleeTime) >= 0.35f) {
                slot.playingPartialAnim = false;
            }
            // Only suppress lower-body locomotion during FULL-BODY named/melee animations;
            // partial upper-body animations (sword_part, bat_part, fighta_m, handsup, carry)
            // intentionally blend over live walk/run/sprint locomotion!
            bool inNamedAnim = (!slot.playingPartialAnim &&
                                (hasNamedAnimTask || ((g_worldAnimTime - slot.lastMeleeTime) < 0.35f))) ||
                               (g_worldAnimTime < slot.enteringVehicleUntil) ||
                               (g_worldAnimTime < slot.exitingVehicleUntil) ||
                               (slot.specialAction == 2);
            if (slot.specialAction == 2) {
                if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
                    CTaskSimpleJetPack *jp = intel->GetTaskJetPack();
                    if (!jp) {
                        CStreaming::RequestModel(MODEL_JETPACK, STRFLAG_FORCE_LOAD);
                        intel->AddTaskPrimary(new CTaskSimpleJetPack(nullptr, 10.0f, 0, nullptr), true);
                        jp = intel->GetTaskJetPack();
                    }
                    if (jp) {
                        float fwdX = -sinf(slot.targetHeading);
                        float fwdY = cosf(slot.targetHeading);
                        float rightX = cosf(slot.targetHeading);
                        float rightY = sinf(slot.targetHeading);
                        float fwdSpd = slot.moveSpeed[0] * fwdX + slot.moveSpeed[1] * fwdY;
                        float rightSpd = slot.moveSpeed[0] * rightX + slot.moveSpeed[1] * rightY;
                        float vz = slot.moveSpeed[2];
                        bool airborne = (rawSpd > 0.025f || fabsf(vz) > 0.015f);
                        ped->SetIsStanding(!airborne);
                        int8 thrustFwd = (vz > 0.015f || rawSpd > 0.03f) ? 1 : ((vz < -0.025f) ? -1 : 0);
                        float thrustAngle = 0.0f;
                        if (rawSpd > 0.02f) {
                            thrustAngle = -fwdSpd * 3.0f;
                            if (thrustAngle > 1.0f) thrustAngle = 1.0f;
                            if (thrustAngle < -1.0f) thrustAngle = -1.0f;
                        }
                        float strafe = rightSpd * 4.0f;
                        if (strafe > 1.0f) strafe = 1.0f;
                        if (strafe < -1.0f) strafe = -1.0f;
                        jp->SetRemoteThrust(thrustFwd, thrustAngle, strafe);
                    }
                }
            }
            if (slot.isDucking) {
                // Drive CTaskSimpleDuck forward/backward crouch-walk from synced horizontal velocity
                if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
                    CTask *secDuck = intel->GetTaskManager()->GetTaskSecondary(CTaskManager::TASK_SECONDARY_DUCK);
                    if (secDuck && secDuck->GetTaskType() == CTaskTypes::TASK_SIMPLE_DUCK) {
                        float duckMoveY = 0.0f;
                        if (rawSpd > 0.015f) {
                            float fwdX = -sinf(slot.targetHeading);
                            float fwdY = cosf(slot.targetHeading);
                            float fwdDot = slot.moveSpeed[0] * fwdX + slot.moveSpeed[1] * fwdY;
                            // CTaskSimpleDuck::SetMoveAnim: y < 0 => guncrouchfwd, y > 0 => guncrouchbwd
                            duckMoveY = (fwdDot >= -0.005f) ? -1.0f : 1.0f;
                        }
                        ((CTaskSimpleDuck *)secDuck)->ControlDuckMove(CVector2D(0.0f, duckMoveY));
                    }
                }
            } else if (!inNamedAnim) {
                ped->SetMoveState((eMoveState)desired);
                ped->SetMoveAnim();
                if (moveStateChanged) {
                    // CPed::SetMoveAnim uses a slow 1.0f blend delta; speed it up to 6.0f so
                    // walk/run/sprint never overlap into two simultaneous animations.
                    AnimationId targetAid = ANIM_STD_IDLE;
                    if (desired == PEDMOVE_WALK) targetAid = ANIM_STD_WALK;
                    else if (desired == PEDMOVE_RUN) targetAid = ANIM_STD_RUN;
                    else if (desired == PEDMOVE_SPRINT) targetAid = ANIM_STD_RUNFAST;
                    if (CAnimBlendAssociation *a =
                            RpAnimBlendClumpGetAssociation((RpClump *)ped->m_pRwObject, targetAid)) {
                        if (a->GetBlendDelta() > 0.0f && a->GetBlendDelta() < 6.0f) {
                            a->SetBlendDelta(6.0f);
                        }
                    }
                }
            }
        }
    }

    // Update pickups (gentle spin + proximity trigger for local player)
    g_worldAnimTime += dt;
    CPlayerPed *localPed = CWorld::Players[0].pPed;
    CVector localPos = localPed ? localPed->GetPosition() : CVector(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < kMaxPickups; ++i) {
        PickupSlot &p = g_pickups[i];
        if (!p.active) continue;
        if (p.cooldown > 0.0f) p.cooldown -= dt;
        if (CObject *obj = GetValidPickupObj(p)) {
            obj->SetHeading(g_worldAnimTime * 1.8f);
            obj->UpdateRwMatrix();
            obj->UpdateRwFrame();
        }
        if (localPed && p.cooldown <= 0.0f && g_onPickupTrigger) {
            float dx = localPos.x - p.pos[0];
            float dy = localPos.y - p.pos[1];
            float dz = localPos.z - p.pos[2];
            if (dx * dx + dy * dy + dz * dz < (1.75f * 1.75f)) {
                p.cooldown = 3.0f;
                g_onPickupTrigger(i);
            }
        }
    }

    // Update objects attached to players, vehicles, or parent objects
    for (int i = 0; i < kMaxObjects; ++i) {
        ObjectSlot &o = g_objects[i];
        if (!o.active) continue;
        bool hasAttach = o.attachedToPlayer || (o.attachVehicleId != 0xFFFF) || (o.attachObjectId != 0xFFFF);
        if (!hasAttach) continue;
        CObject *obj = GetValidObject(o);
        if (!obj) continue;

        CEntity *parent = nullptr;
        bool syncRot = true;
        if (o.attachedToPlayer) {
            parent = o.attachedToLocal ? (CEntity *)localPed : (CEntity *)GetRemotePlayerPed(o.attachPlayerId);
        } else if (o.attachVehicleId < kMaxVehicles) {
            parent = GetValidVehicle(g_vehicles[o.attachVehicleId]);
        } else if (o.attachObjectId < kMaxObjects && o.attachObjectId != (uint16_t)i) {
            parent = GetValidObject(g_objects[o.attachObjectId]);
            syncRot = o.attachSyncRot;
        }
        if (!parent) continue;

        const CMatrix &pm = parent->GetMatrix();
        const CVector &pp = parent->GetPosition();
        CVector wp(pp.x + pm.xx * o.attachOffset[0] + pm.xy * o.attachOffset[1] + pm.xz * o.attachOffset[2],
                   pp.y + pm.yx * o.attachOffset[0] + pm.yy * o.attachOffset[1] + pm.yz * o.attachOffset[2],
                   pp.z + pm.zx * o.attachOffset[0] + pm.zy * o.attachOffset[1] + pm.zz * o.attachOffset[2]);
        if (syncRot) {
            CMatrix rotLocal;
            rotLocal.SetRotate(o.attachRot[0] * kDegToRad, o.attachRot[1] * kDegToRad, o.attachRot[2] * kDegToRad);
            CMatrix finalMat = pm * rotLocal;
            finalMat.SetTranslateOnly(wp);
            obj->GetMatrix() = finalMat;
        } else {
            obj->SetPosition(wp);
            obj->SetOrientation(o.attachRot[0] * kDegToRad, o.attachRot[1] * kDegToRad, o.attachRot[2] * kDegToRad);
        }
        obj->UpdateRwMatrix();
        obj->UpdateRwFrame();
    }
}

struct AttachTintCtx {
    uint32_t col1;
    uint32_t col2;
    int matIdx;
    RpMaterial *mats[32];
    RwRGBA origCols[32];
    int savedCount;
};

static RpMaterial *AttachTintMatCB(RpMaterial *mat, void *data) {
    auto *ctx = static_cast<AttachTintCtx *>(data);
    uint32_t c = (ctx->matIdx == 0) ? ctx->col1 : (ctx->matIdx == 1 ? ctx->col2 : 0);
    ctx->matIdx++;
    if (c != 0 && ctx->savedCount < 32) {
        ctx->mats[ctx->savedCount] = mat;
        ctx->origCols[ctx->savedCount] = *RpMaterialGetColor(mat);
        ctx->savedCount++;
        // SA-MP SetPlayerAttachedObject materialcolor is ARGB (0xAARRGGBB)
        RwRGBA tint;
        tint.alpha = (RwUInt8)((c >> 24) & 0xFF);
        tint.red   = (RwUInt8)((c >> 16) & 0xFF);
        tint.green = (RwUInt8)((c >> 8) & 0xFF);
        tint.blue  = (RwUInt8)(c & 0xFF);
        if (tint.alpha == 0) tint.alpha = 255;
        RpMaterialSetColor(mat, &tint);
    }
    return mat;
}

static RpAtomic *AttachTintAtomicCB(RpAtomic *atomic, void *data) {
    if (RpGeometry *geom = RpAtomicGetGeometry(atomic)) {
        RpGeometryForAllMaterials(geom, AttachTintMatCB, data);
    }
    return atomic;
}

void RenderAttachedObjectsForPed(CPed *ped) {
    if (!ped || !ped->m_pRwObject || !ped->m_nFlags.bIsVisible) return;
    int32 pedRef = CPools::GetPedRef(ped);
    bool any = false;
    for (int i = 0; i < kMaxAttachedObjects; ++i) {
        if (g_attached[i].active && g_attached[i].ped == ped && g_attached[i].pedHandle == pedRef) { any = true; break; }
    }
    if (!any) return;

    ped->UpdateRpHAnim();
    RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump((RpClump *)ped->m_pRwObject);
    if (!hier) return;
    RwMatrix *boneMats = RpHAnimHierarchyGetMatrixArray(hier);
    if (!boneMats) return;

    for (int i = 0; i < kMaxAttachedObjects; ++i) {
        AttachedObjectSlot &a = g_attached[i];
        if (!a.active || a.ped != ped || a.pedHandle != pedRef) continue;
        CObject *obj = (a.objHandle >= 0) ? CPools::GetObject(a.objHandle) : nullptr;
        if (!obj) {
            a.active = false;
            a.obj = nullptr;
            a.objHandle = -1;
            continue;
        }
        if (!obj->m_pRwObject) {
            obj->CreateRwObject();
            if (!obj->m_pRwObject) continue;
        }
        int idx = RpHAnimIDGetIndex(hier, a.internalBone);
        if (idx < 0) continue;

        RwMatrix *bm = &boneMats[idx];
        RwMatrix fm = *bm;
        RwV3d finalPos;
        finalPos.x = bm->pos.x + bm->right.x * a.offset[0] + bm->up.x * a.offset[1] + bm->at.x * a.offset[2];
        finalPos.y = bm->pos.y + bm->right.y * a.offset[0] + bm->up.y * a.offset[1] + bm->at.y * a.offset[2];
        finalPos.z = bm->pos.z + bm->right.z * a.offset[0] + bm->up.z * a.offset[1] + bm->at.z * a.offset[2];

        RwV3d axX = {1.0f, 0.0f, 0.0f}, axY = {0.0f, 1.0f, 0.0f}, axZ = {0.0f, 0.0f, 1.0f};
        if (a.rot[0] != 0.0f) RwMatrixRotate(&fm, &axX, a.rot[0], rwCOMBINEPRECONCAT);
        if (a.rot[1] != 0.0f) RwMatrixRotate(&fm, &axY, a.rot[1], rwCOMBINEPRECONCAT);
        if (a.rot[2] != 0.0f) RwMatrixRotate(&fm, &axZ, a.rot[2], rwCOMBINEPRECONCAT);
        fm.pos = finalPos;

        CMatrix &om = obj->GetMatrix();
        om.xx = fm.right.x * a.scale[0]; om.yx = fm.right.y * a.scale[0]; om.zx = fm.right.z * a.scale[0];
        om.xy = fm.up.x * a.scale[1];    om.yy = fm.up.y * a.scale[1];    om.zy = fm.up.z * a.scale[1];
        om.xz = fm.at.x * a.scale[2];    om.yz = fm.at.y * a.scale[2];    om.zz = fm.at.z * a.scale[2];
        om.tx = fm.pos.x;                om.ty = fm.pos.y;                om.tz = fm.pos.z;
        obj->m_nFlags.bIsVisible = true;
        obj->UpdateRwMatrix();
        obj->UpdateRwFrame();
        AttachTintCtx tintCtx{a.materialColor1, a.materialColor2, 0, {}, {}, 0};
        if ((a.materialColor1 != 0 || a.materialColor2 != 0) && obj->m_pRwObject) {
            RwUInt8 rwType = RwObjectGetType(obj->m_pRwObject);
            if (rwType == rpATOMIC) {
                AttachTintAtomicCB(reinterpret_cast<RpAtomic *>(obj->m_pRwObject), &tintCtx);
            } else if (rwType == rpCLUMP) {
                RpClumpForAllAtomics(reinterpret_cast<RpClump *>(obj->m_pRwObject), AttachTintAtomicCB, &tintCtx);
            }
        }
        obj->Render();
        for (int k = 0; k < tintCtx.savedCount; ++k) {
            RpMaterialSetColor(tintCtx.mats[k], &tintCtx.origCols[k]);
        }
    }
}

int GatherNametags(SampNametagEntry *out, int maxCount, float maxDist, bool testLOS) {
    if (!out || maxCount <= 0) return 0;

    CVector camPos = TheCamera.GetPosition();
    float maxDistSq = maxDist * maxDist;
    int count = 0;

    for (int i = 0; i < kMaxPlayers && count < maxCount; ++i) {
        RemotePlayerSlot &slot = g_players[i];
        if (!slot.streamedIn || !slot.showNameTag) continue;
        CPed *ped = GetValidPed(slot);
        if (!ped) { slot.streamedIn = false; continue; }

        CVector pos = ped->GetPosition();
        float dx = pos.x - camPos.x;
        float dy = pos.y - camPos.y;
        float dz = pos.z - camPos.z;
        float distSq = dx * dx + dy * dy + dz * dz;
        if (distSq > maxDistSq || distSq < 0.01f) continue;

        if (testLOS) {
            CVector headPos(pos.x, pos.y, pos.z + 0.85f);
            if (!CWorld::GetIsLineOfSightClear(camPos, headPos, true, false, false, true, false, false, false)) {
                continue;
            }
        }

        RwV3d worldPos = {pos.x, pos.y, pos.z + 1.15f};
        RwV3d screenPos = {0.0f, 0.0f, 0.0f};
        float sx = 0.0f, sy = 0.0f;
        if (!CSprite::CalcScreenCoors(worldPos, &screenPos, &sx, &sy, true, true)) continue;
        if (screenPos.z <= 0.1f) continue;

        SampNametagEntry &e = out[count++];
        e.playerId = (uint16_t)i;
        strncpy(e.name, slot.name[0] ? slot.name : "Player", sizeof(e.name) - 1);
        e.name[sizeof(e.name) - 1] = '\0';
        e.rgbaColor = (slot.color != 0) ? slot.color : 0xFFFFFFFF;
        e.screenX = screenPos.x;
        e.screenY = screenPos.y;
        e.distance = sqrtf(distSq);
        e.health = ped->m_nHealth;
        e.armour = ped->m_nArmour;
        e.isAfk = (!slot.isNpc && slot.hasSync && (g_worldAnimTime - slot.lastSyncTime) > 5.0f);
        e.isDead = slot.isDead || (ped->m_nHealth <= 0.5f);
    }
    return count;
}

uint32_t GetPlayerColor(uint16_t playerId) {
    if (playerId >= kMaxPlayers) return 0xFFFFFFFF;
    uint32_t c = g_players[playerId].color;
    return (c != 0) ? c : 0xFFFFFFFF;
}

void UpdatePlayerScorePing(uint16_t playerId, int32_t score, uint32_t ping) {
    if (playerId >= kMaxPlayers) return;
    g_players[playerId].score = score;
    g_players[playerId].ping = ping;
}

int GatherScoreboard(SampScoreboardEntry *out, int maxCount,
                     uint16_t localId, const char *localName,
                     int32_t localScore, uint32_t localPing) {
    if (!out || maxCount <= 0) return 0;
    int count = 0;

    // Local player first
    if (localId < kMaxPlayers && count < maxCount) {
        SampScoreboardEntry &e = out[count++];
        e.playerId = localId;
        strncpy(e.name, (localName && localName[0]) ? localName : "Player", sizeof(e.name) - 1);
        e.name[sizeof(e.name) - 1] = '\0';
        e.rgbaColor = 0x66EEAAFF;
        e.score = localScore;
        e.ping = localPing;
    }

    for (int i = 0; i < kMaxPlayers && count < maxCount; ++i) {
        if ((uint16_t)i == localId) continue;
        const RemotePlayerSlot &slot = g_players[i];
        if (!slot.connected) continue;
        SampScoreboardEntry &e = out[count++];
        e.playerId = (uint16_t)i;
        strncpy(e.name, slot.name[0] ? slot.name : "Player", sizeof(e.name) - 1);
        e.name[sizeof(e.name) - 1] = '\0';
        e.rgbaColor = (slot.color != 0) ? slot.color : 0xFFFFFFFF;
        e.score = slot.score;
        e.ping = slot.ping;
    }
    return count;
}

void CreateTextLabel3D(uint16_t labelId, uint32_t color, float x, float y, float z,
                       float drawDist, bool testLOS, uint16_t attachPlayerId,
                       uint16_t attachVehicleId, const char *text) {
    if (labelId >= kMaxTextLabels3D) return;
    TextLabel3DSlot &slot = g_labels3D[labelId];
    slot.active = true;
    slot.color = (color != 0) ? color : 0xFFFFFFFF;
    slot.pos[0] = x;
    slot.pos[1] = y;
    slot.pos[2] = z;
    slot.drawDist = (drawDist > 1.0f && drawDist < 500.0f) ? drawDist : 50.0f;
    slot.testLOS = testLOS;
    slot.attachPlayerId = attachPlayerId;
    slot.attachVehicleId = attachVehicleId;
    if (text) {
        strncpy(slot.text, text, sizeof(slot.text) - 1);
        slot.text[sizeof(slot.text) - 1] = '\0';
    } else {
        slot.text[0] = '\0';
    }
}

void DeleteTextLabel3D(uint16_t labelId) {
    if (labelId >= kMaxTextLabels3D) return;
    g_labels3D[labelId].active = false;
}

int GatherTextLabels3D(SampTextLabel3DEntry *out, int maxCount) {
    if (!out || maxCount <= 0) return 0;

    CVector camPos = TheCamera.GetPosition();
    int count = 0;

    for (int i = 0; i < kMaxTextLabels3D && count < maxCount; ++i) {
        const TextLabel3DSlot &slot = g_labels3D[i];
        if (!slot.active || slot.text[0] == '\0') continue;

        float wx = slot.pos[0];
        float wy = slot.pos[1];
        float wz = slot.pos[2];

        if (slot.attachPlayerId != 0xFFFF) {
            if (slot.attachPlayerId >= kMaxPlayers) continue;
            CPed *p = GetValidPed(g_players[slot.attachPlayerId]);
            if (!p) continue;
            CVector base = p->GetPosition();
            wx += base.x;
            wy += base.y;
            wz += base.z;
        } else if (slot.attachVehicleId != 0xFFFF) {
            if (slot.attachVehicleId >= kMaxVehicles) continue;
            CVehicle *v = GetValidVehicle(g_vehicles[slot.attachVehicleId]);
            if (!v) continue;
            CVector base = v->GetPosition();
            wx += base.x;
            wy += base.y;
            wz += base.z;
        }

        if (!IsFinitePos(wx, wy, wz)) continue;

        float dx = wx - camPos.x;
        float dy = wy - camPos.y;
        float dz = wz - camPos.z;
        float distSq = dx * dx + dy * dy + dz * dz;
        float maxDistSq = slot.drawDist * slot.drawDist;
        if (distSq > maxDistSq || distSq < 0.01f) continue;

        if (slot.testLOS) {
            if (!CWorld::GetIsLineOfSightClear(camPos, CVector(wx, wy, wz), true, false, false, true, false, false, false)) {
                continue;
            }
        }

        RwV3d worldPos = {wx, wy, wz};
        RwV3d screenPos = {0.0f, 0.0f, 0.0f};
        float sx = 0.0f, sy = 0.0f;
        if (!CSprite::CalcScreenCoors(worldPos, &screenPos, &sx, &sy, true, true)) continue;
        if (screenPos.z <= 0.1f) continue;

        SampTextLabel3DEntry &e = out[count++];
        e.screenX = screenPos.x;
        e.screenY = screenPos.y;
        e.rgbaColor = slot.color;
        strncpy(e.text, slot.text, sizeof(e.text) - 1);
        e.text[sizeof(e.text) - 1] = '\0';
    }
    return count;
}

void SetCheckpoint(float x, float y, float z, float radius) {
    if (!IsFinitePos(x, y, z)) return;
    g_checkpoint.active = true;
    g_checkpoint.pos[0] = x;
    g_checkpoint.pos[1] = y;
    g_checkpoint.pos[2] = z;
    g_checkpoint.radius = (radius > 0.5f && radius < 100.0f) ? radius : 3.0f;
}

void DisableCheckpoint() {
    g_checkpoint.active = false;
}

void SetRaceCheckpoint(uint8_t type, float x, float y, float z,
                       float nextX, float nextY, float nextZ, float radius) {
    if (!IsFinitePos(x, y, z)) return;
    g_raceCheckpoint.active = true;
    g_raceCheckpoint.type = type;
    g_raceCheckpoint.pos[0] = x;
    g_raceCheckpoint.pos[1] = y;
    g_raceCheckpoint.pos[2] = z;
    g_raceCheckpoint.nextPos[0] = nextX;
    g_raceCheckpoint.nextPos[1] = nextY;
    g_raceCheckpoint.nextPos[2] = nextZ;
    g_raceCheckpoint.radius = (radius > 0.5f && radius < 100.0f) ? radius : 5.0f;
}

void DisableRaceCheckpoint() {
    g_raceCheckpoint.active = false;
}

void SetPickupCallback(SampPickupTriggerFn fn) {
    g_onPickupTrigger = fn;
}

void CreatePickup(int32_t pickupId, int32_t modelId, int32_t type, float x, float y, float z) {
    if (pickupId < 0 || pickupId >= kMaxPickups) return;
    if (!IsFinitePos(x, y, z)) return;
    DestroyPickup(pickupId);

    PickupSlot &slot = g_pickups[pickupId];
    slot.active = true;
    slot.modelId = modelId;
    slot.type = type;
    slot.pos[0] = x;
    slot.pos[1] = y;
    slot.pos[2] = z;
    slot.cooldown = 0.5f;

    if (modelId > 0 && modelId < 20000) {
        CBaseModelInfo *mi = CModelInfo::GetModelInfo(modelId);
        if (mi && mi->GetModelType() != 6 && mi->GetModelType() != 7 && EnsureModelLoaded(modelId, false)) {
            CObject *obj = CObject::Create(modelId, false);
            if (obj) {
                obj->SetPosition(CVector(x, y, z));
                obj->SetUsesCollision(false);
                obj->UpdateRwMatrix();
                obj->UpdateRwFrame();
                CWorld::Add(obj);
                slot.obj = obj;
                slot.objHandle = CPools::GetObjectRef(obj);
            }
        }
    }
}

void DestroyPickup(int32_t pickupId) {
    if (pickupId < 0 || pickupId >= kMaxPickups) return;
    PickupSlot &slot = g_pickups[pickupId];
    if (CObject *obj = GetValidPickupObj(slot)) {
        CWorld::Remove(obj);
        delete obj;
    }
    slot.obj = nullptr;
    slot.objHandle = -1;
    slot.active = false;
}

CPed *GetRemotePlayerPed(uint16_t playerId) {
    if (playerId >= kMaxPlayers) return nullptr;
    return GetValidPed(g_players[playerId]);
}

void SetRemoteMeleeHitCallback(RemoteMeleeHitCallback cb) {
    g_onRemoteMeleeHit = cb;
}

void ApplyPlayerAnimation(CPed *ped, const char *animLib, const char *animName,
                          float fDelta, bool loop, bool lockX, bool lockY, bool freeze, uint32_t timeMs) {
    if (!ped || !ped->m_pRwObject || !animLib || !animLib[0] || !animName || !animName[0]) return;

    // SA-MP servers call ApplyAnimation(pid, lib, "null", ...) for 130+ libraries on spawn to preload IFPs.
    // Our client streams each IFP on demand synchronously when an actual animation plays; skipping "null"
    // prevents pinning 130+ IFPs in streaming memory and starving large custom IFPs (e.g. REALLIFE.ifp).
    if (strcasecmp(animName, "null") == 0) return;

    int32 blockIdx = CAnimManager::GetAnimationBlockIndex(animLib);
    if (blockIdx >= 0) {
        CAnimBlock *blk = CAnimManager::GetAnimationBlock(blockIdx);
        if (blk && !blk->m_loaded) {
            // GTA:SA CStreaming::GetNextFileOnCd blocks all IFP loads until MODEL_MALE01 (0) is loaded
            if (!CStreaming::HasModelLoaded(0) && CStreaming::HasValidStreamEntry(0)) {
                CStreaming::RequestModel(0, STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
                CStreaming::LoadAllRequestedModels(true);
            }
            CStreaming::RequestAnimations(blockIdx, STRFLAG_PRIORITY_LOAD | STRFLAG_FORCE_LOAD);
            CStreaming::LoadAllRequestedModels(true);
            if (!blk->m_loaded) {
                CStreaming::LoadAllRequestedModels(false);
            }
        }
        if (!blk || !blk->m_loaded) {
            POOL_LOGW("ApplyPlayerAnimation: block '%s' (idx=%d) failed to load", animLib, blockIdx);
            return;
        }
    } else {
        POOL_LOGW("ApplyPlayerAnimation: unknown block '%s'", animLib);
        return;
    }

    // Guard fixed buffers in CTaskSimpleRunNamedAnim (m_animName[24], m_animGroupName[16])
    if (strlen(animName) >= 24 || strlen(animLib) >= 16) {
        POOL_LOGW("ApplyPlayerAnimation: rejected oversized name '%s:%s'", animLib, animName);
        return;
    }

    bool isRemote = (ped != (CPed *)CWorld::Players[0].pPed);
    bool isUpperBodyPartial = IsPartialAnimation(animLib, animName);
    // Automatically detect upper-body-only (partial) animations from their bone sequences:
    // if a hierarchy has bone-tagged sequences but animates neither Root/Pelvis (0/1/2) nor
    // either Thigh (41/51), lower-body locomotion may continue underneath.
    CAnimBlock *animBlk = CAnimManager::GetAnimationBlock(blockIdx);
    CAnimBlendHierarchy *animHier = animBlk ? CAnimManager::GetAnimation(animName, animBlk) : nullptr;
    if (!isUpperBodyPartial && animHier) {
        int32 numSeq = animHier->GetNumSequences();
        bool anyBoneTag = false;
        bool hasLowerOrRoot = false;
        for (int32 si = 0; si < numSeq; ++si) {
            CAnimBlendSequence *seq = animHier->GetAnimSequence(si);
            if (!seq || !seq->HasBoneTag()) continue;
            anyBoneTag = true;
            int32 tag = seq->GetBoneTag();
            if (tag == 0 || tag == 1 || tag == 2 || tag == 41 || tag == 51) {
                hasLowerOrRoot = true;
                break;
            }
        }
        if (anyBoneTag && !hasLowerOrRoot) {
            isUpperBodyPartial = true;
        }
    }

    // Match GTA:SA's CRunningScript::PlayAnimScriptCommand (script11.cpp, opcode 0x0812
    // TASK_PLAY_ANIM_NON_INTERRUPTABLE): scripted animations ALWAYS carry ABA_FLAG_ISPARTIAL so
    // CAnimManager::BlendAnimation never strips the underlying idle_stance base pose. Full-body
    // animations override 100% of bones once blend reaches 1.0 (partialBlend == 1.0), while
    // upper-body-only animations (e.g. GANGS:prtial_gngtlkA) keep the legs/root anchored to
    // idle_stance instead of collapsing the ped flat onto the ground.
    int32 flags = ABA_FLAG_ISPARTIAL;
    if (loop) flags |= ABA_FLAG_ISLOOPED;
    if (lockX) flags |= ABA_FLAG_CANEXTRACTVELOCITY;
    if (lockY) flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
    if (!freeze) flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
    // Remote ped world positions are server-synced: extract horizontal (X/Y) root-bone velocity
    // so AnimBlendUpdate subtracts X/Y root translation (preventing melee lunges from visually
    // sliding the 3D mesh away from the ped's synced position) while preserving vertical (Z) motion!
    if (isRemote) {
        flags |= ABA_FLAG_CANEXTRACTVELOCITY | ABA_FLAG_CANEXTRACTXVELOCITY;
    }
    if (!isUpperBodyPartial) {
        ped->SetMoveState(PEDMOVE_STILL);
        ped->m_eMoveStateAnim = PEDMOVE_STILL;
    }

    // SA-MP scripts (e.g. /walk 1-16) commonly pass time=1 as a boolean-style "keep playing" flag
    // (no script ever intends a 1ms animation timer). Treat time <= 1 as no timer (-1).
    int duration = (timeMs > 1) ? (int)timeMs : -1;
    float blend = (fDelta > 0.1f && fDelta < 20.0f) ? fDelta : 4.0f;

    if (!ped->GetPedIntelligence()) return;

    CTaskManager *tm = ped->GetPedIntelligence()->GetTaskManager();
    // Unconditionally abort any existing primary task before replacing it so its
    // CAnimBlendAssociation finish/delete callbacks are detached cleanly (prevents UAF).
    if (CTask *cur = tm->GetTask(CTaskManager::TASK_PRIORITY_PRIMARY)) {
        cur->MakeAbortable(ped, CTask::ABORT_PRIORITY_IMMEDIATE, nullptr);
        tm->SetTask(nullptr, CTaskManager::TASK_PRIORITY_PRIMARY, true);
    }

    // Ensure a non-partial base pose (idle_stance) is present on the clump so partial/upper-body
    // animations (e.g. GANGS:prtial_gngtlkA right after another anim) never have an empty base.
    if (ped->m_pRwObject && !ped->m_nPedFlags.bIsDucking) {
        RpClump *clump = (RpClump *)ped->m_pRwObject;
        bool hasNonPartialBase = false;
        for (CAnimBlendAssociation *a = RpAnimBlendClumpGetFirstAssociation(clump);
             a != nullptr;
             a = RpAnimBlendGetNextAssociation(a)) {
            if (!a->IsFlagSet(ABA_FLAG_ISPARTIAL) && !a->IsFlagSet(ABA_FLAG_FACIAL) &&
                a->GetAnimHierarchy() != animHier && a->GetBlendDelta() >= 0.0f) {
                hasNonPartialBase = true;
                break;
            }
        }
        if (!hasNonPartialBase) {
            CAnimManager::BlendAnimation(clump, ped->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
        }
    }

    // Install CTaskSimpleRunNamedAnim directly on TASK_PRIORITY_PRIMARY and run ProcessPed(ped)
    // immediately on this frame instead of going through GTA:SA's low-priority CEventScriptCommand
    // AI queue (which was getting dropped/deferred on remote CCivilianPed instances and stomped by
    // UpdateAll() -> SetMoveAnim() on the very same frame).
    // Match opcode 0x0812 (TASK_PLAY_ANIM_NON_INTERRUPTABLE): bDontInterrupt=true so ambient
    // ped/collision events don't immediately cancel /walk or scripted anims, and bHoldLastFrame=false
    // (freeze is controlled via !ABA_FLAG_ISFINISHAUTOREMOVE; bHoldLastFrame=true makes MakeAbortable
    // return true even on ABORT_PRIORITY_LEISURE).
    CTaskSimpleRunNamedAnim *task = new CTaskSimpleRunNamedAnim(
        animName, animLib, flags, blend, duration, true, false, false, false);
    if (!task) return;

    tm->SetTask(task, CTaskManager::TASK_PRIORITY_PRIMARY, true);
    task->ProcessPed(ped);

    // If CAnimManager::BlendAnimation reused an existing/fading-out association of the exact same
    // hierarchy (common for PED:WALK_* which CPlayerPed also creates for locomotion), BlendAnimation
    // does NOT update its flags — so explicitly restore partial/loop/freeze/velocity flags and rewind to t=0.
    if (animHier) {
        if (CAnimBlendAssociation *assoc =
                RpAnimBlendClumpGetAssociation((RpClump *)ped->m_pRwObject, true, animHier)) {
            assoc->Start(0.0f);
            if (assoc->GetBlendAmount() < 0.05f) {
                assoc->SetBlendAmount(0.05f);
            }
            assoc->SetBlendDelta(blend);
            assoc->SetFlag(ABA_FLAG_ISPARTIAL);
            if (loop) assoc->SetFlag(ABA_FLAG_ISLOOPED);
            else assoc->ClearFlag(ABA_FLAG_ISLOOPED);
            if (freeze || loop) assoc->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
            else assoc->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
            if (lockX || isRemote) assoc->SetFlag(ABA_FLAG_CANEXTRACTVELOCITY);
            if (lockY || isRemote) assoc->SetFlag(ABA_FLAG_CANEXTRACTXVELOCITY);
            if (isRemote) {
                assoc->ClearFlag(ABA_FLAG_IGNORE_ROOT_TRANSLATION);
            }
        }
        // Fade out any OTHER partial non-facial associations so only this scripted anim plays
        if (ped->m_pRwObject) {
            RpClump *clump = (RpClump *)ped->m_pRwObject;
            for (CAnimBlendAssociation *a = RpAnimBlendClumpGetFirstAssociation(clump);
                 a != nullptr;
                 a = RpAnimBlendGetNextAssociation(a)) {
                if (a->GetAnimHierarchy() == animHier || a->IsFlagSet(ABA_FLAG_FACIAL) ||
                    !a->IsFlagSet(ABA_FLAG_ISPARTIAL)) {
                    continue;
                }
                a->SetBlendDelta(-blend);
                a->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
        }
    }
    if (!isRemote) {
        POOL_LOGI("ApplyPlayerAnimation: started %s:%s (flags=0x%X dur=%d remote=0)",
                  animLib, animName, flags, duration);
    }
}

void ClearPlayerAnimations(CPed *ped) {
    if (!ped || !ped->GetPedIntelligence()) return;
    CTaskManager *tm = ped->GetPedIntelligence()->GetTaskManager();
    if (CTask *prim = tm->GetTask(CTaskManager::TASK_PRIORITY_PRIMARY)) {
        prim->MakeAbortable(ped, CTask::ABORT_PRIORITY_IMMEDIATE, nullptr);
    }
    tm->SetTask(nullptr, CTaskManager::TASK_PRIORITY_PRIMARY, true);

    // Fade out any leftover frozen/partial associations glued to the clump
    if (ped->m_pRwObject) {
        RpClump *clump = (RpClump *)ped->m_pRwObject;
        bool keepDuck = (ped->m_nPedFlags.bIsDucking != 0);
        for (CAnimBlendAssociation *a = RpAnimBlendClumpGetFirstAssociation(clump);
             a != nullptr;
             a = RpAnimBlendGetNextAssociation(a)) {
            if (a->IsFlagSet(ABA_FLAG_FACIAL)) continue;
            if (keepDuck) {
                int32 aid = a->GetAnimId();
                if (aid == ANIM_STD_WEAPON_CROUCH || aid == ANIM_STD_WEAPON_CROUCH_FWD ||
                    aid == ANIM_STD_WEAPON_CROUCH_BACK || aid == ANIM_STD_WEAPON_CROUCH_LEFT ||
                    aid == ANIM_STD_WEAPON_CROUCH_RIGHT) {
                    continue;
                }
            }
            if (a->IsFlagSet(ABA_FLAG_ISPARTIAL) || !a->IsFlagSet(ABA_FLAG_ISPLAYING) ||
                a->GetAnimId() != ANIM_STD_IDLE) {
                a->SetBlendDelta(-8.0f);
                a->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE | ABA_FLAG_ISFINISHAUTOREMOVE);
            }
        }
        if (!keepDuck) {
            CAnimManager::BlendAnimation(clump, ped->m_motionAnimGroup, ANIM_STD_IDLE, 8.0f);
        }
    }
}

static int SampBoneToInternalBone(int sampBone) {
    static const int kBoneMap[19] = {
        3, 3, 5, 22, 32, 34, 24, 41, 51, 43, 53, 52, 42, 33, 23, 31, 21, 4, 8
    };
    return (sampBone >= 0 && sampBone <= 18) ? kBoneMap[sampBone] : 3;
}

void SetPedAttachedObject(CPed *ped, uint32_t slot, bool create, int modelId, int sampBone,
                          const float offset[3], const float rot[3], const float scale[3],
                          uint32_t materialColor1, uint32_t materialColor2) {
    if (!ped) return;
    int freeIdx = -1;
    for (int i = 0; i < kMaxAttachedObjects; ++i) {
        if (g_attached[i].active && g_attached[i].ped == ped && g_attached[i].slot == slot) {
            if (CObject *o = CPools::GetObjectPool().GetAt(g_attached[i].objHandle)) {
                CWorld::Remove(o);
                o->RemoveFromMovingList();
                delete o;
            }
            g_attached[i] = AttachedObjectSlot{};
            freeIdx = i;
            break;
        }
        if (!g_attached[i].active && freeIdx < 0) freeIdx = i;
    }
    if (!create || freeIdx < 0 || modelId <= 0 || modelId >= 20000) return;
    CBaseModelInfo *attMi = CModelInfo::GetModelInfo(modelId);
    if (!attMi || attMi->GetModelType() == 6 || attMi->GetModelType() == 7) return;
    if (!EnsureModelLoaded(modelId)) return;

    CObject *obj = CObject::Create(modelId, false);
    if (!obj) return;
    obj->ObjectCreatedBy = MISSION_OBJECT;
    obj->SetUsesCollision(false);
    CVector pos = ped->GetPosition();
    obj->SetPosition(pos);
    if (!obj->m_pRwObject) {
        obj->CreateRwObject();
    }
    // Do NOT add to CWorld — rendered directly in RenderAttachedObjectsForPed() so
    // stale CWorld sectors never cull attached objects when the player moves/rotates camera.

    AttachedObjectSlot &a = g_attached[freeIdx];
    a.active = true;
    a.ped = ped;
    a.pedHandle = CPools::GetPedRef(ped);
    a.slot = slot;
    a.modelId = modelId;
    a.sampBone = sampBone;
    a.internalBone = SampBoneToInternalBone(sampBone);
    for (int k = 0; k < 3; ++k) {
        a.offset[k] = offset ? offset[k] : 0.0f;
        a.rot[k] = rot ? rot[k] : 0.0f;
        a.scale[k] = (scale && scale[k] != 0.0f) ? scale[k] : 1.0f;
    }
    a.materialColor1 = materialColor1;
    a.materialColor2 = materialColor2;
    a.obj = obj;
    a.objHandle = CPools::GetObjectRef(obj);
    POOL_LOGI("SetPedAttachedObject: slot=%u model=%d bone=%d handle=0x%X", slot, modelId, a.internalBone, a.objHandle);
}

bool GetPedAttachedObject(CPed *ped, uint32_t slot, int &modelId, int &sampBone,
                          float offset[3], float rot[3], float scale[3],
                          uint32_t &materialColor1, uint32_t &materialColor2) {
    if (!ped) return false;
    for (int i = 0; i < kMaxAttachedObjects; ++i) {
        const AttachedObjectSlot &a = g_attached[i];
        if (a.active && a.ped == ped && a.slot == slot) {
            modelId = a.modelId;
            sampBone = a.sampBone;
            for (int k = 0; k < 3; ++k) {
                if (offset) offset[k] = a.offset[k];
                if (rot) rot[k] = a.rot[k];
                if (scale) scale[k] = a.scale[k];
            }
            materialColor1 = a.materialColor1;
            materialColor2 = a.materialColor2;
            return true;
        }
    }
    return false;
}

static void DrawCylinder3D(float cx, float cy, float cz, float radius, float height,
                           uint8_t r, uint8_t g, uint8_t b, uint8_t alpha) {
    constexpr int kSegs = 28;
    RwIm3DVertex verts[kSegs * 2 + 2];
    for (int i = 0; i <= kSegs; ++i) {
        float ang = (float)i * (2.0f * kPi / (float)kSegs);
        float vx = cx + cosf(ang) * radius;
        float vy = cy + sinf(ang) * radius;

        RwIm3DVertex &vb = verts[i * 2];
        RwIm3DVertexSetPos(&vb, vx, vy, cz - 0.5f);
        RwIm3DVertexSetRGBA(&vb, r, g, b, alpha);
        RwIm3DVertexSetU(&vb, 0.0f);
        RwIm3DVertexSetV(&vb, 0.0f);

        RwIm3DVertex &vt = verts[i * 2 + 1];
        RwIm3DVertexSetPos(&vt, vx, vy, cz + height);
        RwIm3DVertexSetRGBA(&vt, r, g, b, (uint8_t)(alpha / 5));
        RwIm3DVertexSetU(&vt, 0.0f);
        RwIm3DVertexSetV(&vt, 1.0f);
    }
    if (RwIm3DTransform(verts, kSegs * 2 + 2, nullptr, rwIM3D_VERTEXRGBA)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRISTRIP);
        RwIm3DEnd();
    }
}

void Render3D() {
    if (!g_checkpoint.active && !g_raceCheckpoint.active) return;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    float pulse = 0.85f + 0.15f * sinf(g_worldAnimTime * 4.0f);
    if (g_checkpoint.active) {
        DrawCylinder3D(g_checkpoint.pos[0], g_checkpoint.pos[1], g_checkpoint.pos[2],
                       g_checkpoint.radius, 6.0f, 230, 35, 35, (uint8_t)(135.0f * pulse));
    }
    if (g_raceCheckpoint.active) {
        uint8_t r = (g_raceCheckpoint.type == 1 || g_raceCheckpoint.type == 4) ? 255 : 230;
        uint8_t g = (g_raceCheckpoint.type == 1 || g_raceCheckpoint.type == 4) ? 210 : 40;
        uint8_t b = 40;
        DrawCylinder3D(g_raceCheckpoint.pos[0], g_raceCheckpoint.pos[1], g_raceCheckpoint.pos[2],
                       g_raceCheckpoint.radius, 8.0f, r, g, b, (uint8_t)(150.0f * pulse));
    }

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
}

} // namespace SampWorldPools
