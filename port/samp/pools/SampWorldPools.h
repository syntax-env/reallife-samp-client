#pragma once

#include <stdint.h>

// Platform-independent SA-MP 0.3.7 World Pools (Remote Players, Vehicles, Objects)
// built directly on top of decompiled GTA:SA C++ classes (CCivilianPed, CVehicle,
// CObject, CCarCtrl, CWorld, CStreaming) with zero binary hooks.

class CPed;
class CVehicle;
class CObject;
struct SampNametagEntry;
struct SampScoreboardEntry;
struct SampTextLabel3DEntry;

#pragma pack(push, 1)
struct SampOnFootSyncData {
    uint16_t lrAnalog;
    uint16_t udAnalog;
    uint16_t keys;
    float pos[3];
    float quat[4];
    uint8_t health;
    uint8_t armour;
    uint8_t currentWeapon;
    uint8_t specialAction;
    float moveSpeed[3];
    float surfOffsets[3];
    uint16_t surfInfo;
    uint16_t animId;
    uint16_t animFlags;
};
static_assert(sizeof(SampOnFootSyncData) == 68, "SampOnFootSyncData must be 68 bytes");

struct SampInCarSyncData {
    uint16_t vehicleId;
    uint16_t lrAnalog;
    uint16_t udAnalog;
    uint16_t keys;
    float quat[4];
    float pos[3];
    float moveSpeed[3];
    float carHealth;
    uint8_t playerHealth;
    uint8_t playerArmour;
    uint8_t currentWeapon;
    uint8_t sirenOn;
    uint8_t landingGearState;
    uint16_t trailerId;
    float trainSpeed;
};
static_assert(sizeof(SampInCarSyncData) == 63, "SampInCarSyncData must be 63 bytes");

struct SampPassengerSyncData {
    uint16_t vehicleId;
    uint8_t seatFlags;
    uint8_t currentWeapon;
    uint8_t playerHealth;
    uint8_t playerArmour;
    uint16_t lrAnalog;
    uint16_t udAnalog;
    uint16_t keys;
    float pos[3];
};
static_assert(sizeof(SampPassengerSyncData) == 24, "SampPassengerSyncData must be 24 bytes");

struct SampUnoccupiedSyncData {
    uint16_t vehicleId;
    uint8_t seatId;
    float roll[3];
    float direction[3];
    float pos[3];
    float moveSpeed[3];
    float turnSpeed[3];
    float health;
};
static_assert(sizeof(SampUnoccupiedSyncData) == 67, "SampUnoccupiedSyncData must be 67 bytes");

struct SampTrailerSyncData {
    uint16_t trailerId;
    float pos[3];
    float quat[4];
    float moveSpeed[3];
    float turnSpeed[3];
};
static_assert(sizeof(SampTrailerSyncData) == 54, "SampTrailerSyncData must be 54 bytes");

struct SampAimSyncData {
    uint8_t byteCamMode;
    float vecAimf1[3];
    float vecAimPos[3];
    float fAimZ;
    uint8_t byteCamExtZoom : 6;
    uint8_t byteWeaponState : 2;
    uint8_t bAspectRatio;
};
static_assert(sizeof(SampAimSyncData) == 31, "SampAimSyncData must be 31 bytes");
#pragma pack(pop)

namespace SampWorldPools {

constexpr int kMaxPlayers = 1004;
constexpr int kMaxVehicles = 2000;
constexpr int kMaxObjects = 2000;
constexpr int kMaxActors = 1000;
constexpr int kMaxGangZones = 1024;

void ResetAll();

// Remote Player Pool
void OnServerJoin(uint16_t playerId, uint32_t color, bool isNpc, const char *name);
void OnServerQuit(uint16_t playerId);
void SetPlayerName(uint16_t playerId, const char *name);
void AddRemotePlayer(uint16_t playerId, uint8_t team, uint32_t skin,
                     float x, float y, float z, float rotZ, uint32_t color);
void RemoveRemotePlayer(uint16_t playerId);
void SetRemotePlayerSkin(uint16_t playerId, uint32_t skin);
void SetRemotePlayerColor(uint16_t playerId, uint32_t color);
uint8_t GetRemotePlayerTeam(uint16_t playerId);
void SetRemotePlayerTeam(uint16_t playerId, uint8_t team);
void SetRemotePlayerShowNameTag(uint16_t playerId, bool show);
void OnRemotePlayerDeath(uint16_t playerId);
void ApplyRemoteOnFootSync(uint16_t playerId, const SampOnFootSyncData &sync, bool hasAnim = true);
void ApplyRemoteInCarSync(uint16_t playerId, const SampInCarSyncData &sync);
void ApplyRemotePassengerSync(uint16_t playerId, const SampPassengerSyncData &sync);
void ApplyRemoteAimSync(uint16_t playerId, const SampAimSyncData &aim);
void NotifyRemoteGunShot(uint16_t playerId, float hx, float hy, float hz);
void StartRemoteEnterVehicle(uint16_t playerId, uint16_t vehicleId, bool isPassenger);
void StartRemoteExitVehicle(uint16_t playerId, uint16_t vehicleId);
void SetPlayerMarker(uint16_t playerId, bool active, float x, float y, float z);
const char *GetPlayerName(uint16_t playerId);
uint32_t GetPlayerColor(uint16_t playerId);
void UpdatePlayerScorePing(uint16_t playerId, int32_t score, uint32_t ping);
int GatherScoreboard(SampScoreboardEntry *out, int maxCount,
                     uint16_t localPlayerId, const char *localName, int32_t localScore, uint32_t localPing);
uint16_t FindPlayerId(CPed *ped);
uint16_t FindNearestKnifeTarget(float px, float py, float pz, float fwdX, float fwdY,
                                float maxRange, float minDot, CPed **outPed);
int GetStreamedPlayerCount();

// Shared ped/vehicle seating helpers (used for both remote and local players)
void PutPedInVehicle(CPed *ped, uint16_t vehicleId, uint8_t seatId);
void RemovePedFromVehicle(CPed *ped);

// Vehicle Pool
void AddVehicle(uint16_t vehicleId, int modelId, float x, float y, float z, float rotZ,
                int color1, int color2, float health, uint8_t interior,
                uint32_t doorDamage = 0, uint32_t panelDamage = 0,
                uint8_t lightDamage = 0, uint8_t tireDamage = 0,
                uint8_t addSiren = 0, const uint8_t *modSlots = nullptr,
                uint8_t paintJob = 0);
void RemoveVehicle(uint16_t vehicleId);
void SetVehiclePos(uint16_t vehicleId, float x, float y, float z);
void SetVehicleZAngle(uint16_t vehicleId, float rotZ);
void SetVehicleHealth(uint16_t vehicleId, float health);
void SetVehicleInterior(uint16_t vehicleId, uint8_t interior);
void SetVehicleColor(uint16_t vehicleId, int color1, int color2);
void SetVehiclePaintJob(uint16_t vehicleId, uint8_t paintJob);
void SetVehicleNumberPlate(uint16_t vehicleId, const char *plate);
void SetVehicleParamsEx(uint16_t vehicleId, int engine, int lights, int alarm, int doors,
                        int bonnet, int boot, int objective, int siren,
                        int doorDriver, int doorPassenger, int doorBackLeft, int doorBackRight,
                        int winDriver, int winPassenger, int winBackLeft, int winBackRight);
void SetRemoteVehicleCollisionsDisabled(bool disabled);
void AddVehicleComponent(uint16_t vehicleId, int componentId);
void RemoveVehicleComponent(uint16_t vehicleId, int componentId);
void ApplyVehicleDamage(uint16_t vehicleId, uint32_t panels, uint32_t doors, uint8_t lights, uint8_t tires);
void SetVehicleTireStatus(uint16_t vehicleId, uint8_t tires);
void GetVehicleDamage(CVehicle *veh, uint32_t &panels, uint32_t &doors, uint8_t &lights, uint8_t &tires);
bool TryBurstVehicleTireAtLocalOffset(uint16_t vehicleId, float ox, float oy, float oz,
                                      float hx, float hy, float hz);
void AttachTrailerToVehicle(uint16_t trailerId, uint16_t vehicleId);
void DetachTrailerFromVehicle(uint16_t vehicleId);
void RespawnVehicle(uint16_t vehicleId);
void ApplyUnoccupiedSync(const SampUnoccupiedSyncData &sync);
void ApplyTrailerSync(const SampTrailerSyncData &sync);
CVehicle *GetVehicle(uint16_t vehicleId);
uint16_t FindVehicleId(CVehicle *veh);
int GetVehicleCount();

// Object Pool
void CreateObject(uint16_t objectId, int modelId, float x, float y, float z,
                  float rxDeg, float ryDeg, float rzDeg);
void DestroyObject(uint16_t objectId);
void SetObjectPos(uint16_t objectId, float x, float y, float z);
bool GetObjectPos(uint16_t objectId, float &x, float &y, float &z);
int GetObjectModelId(uint16_t objectId);
void SetObjectRot(uint16_t objectId, float rxDeg, float ryDeg, float rzDeg);
bool GetObjectRot(uint16_t objectId, float &rxDeg, float &ryDeg, float &rzDeg);
void SetObjectNoCameraCol(uint16_t objectId, bool noCol);
void SetObjectDrawDistance(uint16_t objectId, float drawDist);
void AttachObjectToPlayer(uint16_t objectId, uint16_t playerId, bool isLocal,
                          float ox, float oy, float oz, float rx, float ry, float rz);
void AttachObjectToVehicle(uint16_t objectId, uint16_t vehicleId,
                           float ox, float oy, float oz, float rx, float ry, float rz);
void AttachObjectToObject(uint16_t objectId, uint16_t parentObjectId,
                          float ox, float oy, float oz, float rx, float ry, float rz, bool syncRot);
void SetObjectMaterial(uint16_t objectId, uint8_t matIndex, int16_t modelId,
                       const char *txdName, const char *texName, uint32_t materialColor);
void SetObjectMaterialText(uint16_t objectId, uint8_t matIndex, uint8_t matSize,
                           const char *fontName, uint8_t fontSize, uint8_t bold,
                           uint32_t fontColor, uint32_t backColor, uint8_t align,
                           const char *text);
void OnPreRenderObject(void *obj);
void OnPostRenderObject(void *obj);
CObject *GetObject(uint16_t objectId);
uint16_t FindObjectId(CObject *obj);
int GetObjectCount();

// Actor Pool (up to 1000 static NPC actors)
void CreateActor(uint16_t actorId, int skinId, float x, float y, float z, float rotZ, float health, bool invulnerable);
void DestroyActor(uint16_t actorId);
void SetActorPos(uint16_t actorId, float x, float y, float z);
void SetActorFacingAngle(uint16_t actorId, float rotZ);
void SetActorHealth(uint16_t actorId, float health);
void ApplyActorAnimation(uint16_t actorId, const char *lib, const char *name,
                         float fDelta, bool loop, bool lockX, bool lockY, bool freeze, uint32_t timeMs);
void ClearActorAnimations(uint16_t actorId);
uint16_t FindActorId(CPed *ped);

// GangZone Pool (up to 1024 zones)
void AddGangZone(uint16_t zoneId, float minX, float minY, float maxX, float maxY, uint32_t color);
void RemoveGangZone(uint16_t zoneId);
void FlashGangZone(uint16_t zoneId, uint32_t flashColor);
void StopFlashGangZone(uint16_t zoneId);
void RenderGangZones(bool bFullMap);

// Lookup RwRaster* from loaded TXD for TextDraw sprite rendering ("txd:tex")
void *FindTextureRaster(const char *txdName, const char *texName);

// 3D Text Label Pool (up to 2048 labels)
void CreateTextLabel3D(uint16_t labelId, uint32_t rgbaColor, float x, float y, float z,
                       float drawDistance, bool testLOS, uint16_t attachedPlayerId, uint16_t attachedVehicleId,
                       const char *text);
void DeleteTextLabel3D(uint16_t labelId);
int GatherTextLabels3D(SampTextLabel3DEntry *out, int maxCount);

// Checkpoints & Race Checkpoints (rendered via RenderWare RwIm3D)
void SetCheckpoint(float x, float y, float z, float radius);
void DisableCheckpoint();
void SetRaceCheckpoint(uint8_t type, float x, float y, float z,
                       float nextX, float nextY, float nextZ, float radius);
void DisableRaceCheckpoint();

// Pickups (up to 4096 slots)
using SampPickupTriggerFn = void (*)(int32_t pickupId);
void SetPickupCallback(SampPickupTriggerFn fn);
void CreatePickup(int32_t pickupId, int32_t modelId, int32_t type, float x, float y, float z);
void DestroyPickup(int32_t pickupId);

// Remote player melee hit callback (notifies SampClient when a remote player's melee swing hits local player)
using RemoteMeleeHitCallback = void (*)(uint16_t attackerId, uint8_t weaponId);
void SetRemoteMeleeHitCallback(RemoteMeleeHitCallback cb);

// Player Animations (direct CAnimManager + CTaskSimpleRunNamedAnim)
void ApplyPlayerAnimation(CPed *ped, const char *animLib, const char *animName,
                          float fDelta, bool loop, bool lockX, bool lockY, bool freeze, uint32_t timeMs);
void ClearPlayerAnimations(CPed *ped);
void SetPedAttachedObject(CPed *ped, uint32_t slot, bool create, int modelId, int sampBone,
                          const float offset[3], const float rot[3], const float scale[3],
                          uint32_t materialColor1 = 0, uint32_t materialColor2 = 0);
bool GetPedAttachedObject(CPed *ped, uint32_t slot, int &modelId, int &sampBone,
                          float offset[3], float rot[3], float scale[3],
                          uint32_t &materialColor1, uint32_t &materialColor2);
void RenderAttachedObjectsForPed(CPed *ped);
CPed *GetRemotePlayerPed(uint16_t playerId);

// Per-frame interpolation & cleanup (called from SampClient::OnGameProcess)
void UpdateAll(float dt);

// 3D world-pass rendering for checkpoints & pickup markers (called from OnRenderWorld)
void Render3D();

// Project visible streamed remote players to screen space for 3D nametags
int GatherNametags(SampNametagEntry *out, int maxCount, float maxDist = 70.0f, bool testLOS = false);

} // namespace SampWorldPools
