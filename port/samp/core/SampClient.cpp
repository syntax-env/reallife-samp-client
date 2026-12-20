#include "SampClient.h"
#include "SampRpcWorld.h"
#include "samp_engine_hooks.h"

#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__ANDROID__)
#include <android/log.h>
#define SAMP_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASASamp", __VA_ARGS__)
#define SAMP_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "GTASASamp", __VA_ARGS__)
#define SAMP_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "GTASASamp", __VA_ARGS__)
#else
#define SAMP_LOGI(...) do { printf("[GTASASamp] " __VA_ARGS__); printf("\n"); } while (0)
#define SAMP_LOGW(...) do { printf("[GTASASamp][W] " __VA_ARGS__); printf("\n"); } while (0)
#define SAMP_LOGE(...) do { printf("[GTASASamp][E] " __VA_ARGS__); printf("\n"); } while (0)
#endif

// RakNet (SA-MP 0.3.7)
#include "BitStream.h"
#include "PacketEnumerations.h"
#include "RakClientInterface.h"
#include "RakNetworkFactory.h"
#include "StringCompressor.h"
#include "SAMP/SAMPRPC.h"
extern void gen_auth_key(char *buf, char *auth_in);

// Decompiled GTA:SA engine headers (direct C++ access, zero binary hooking!)
#include "Code/Collision/ColPoint.h"
#include "Code/Core/Camera.h"
#include "Code/Core/Clock.h"
#include "Code/Core/Game.h"
#include "Code/FrontEnd/MobileMenu.h"
#include "Code/Core/Pad.h"
#include "Code/Core/Pools.h"
#include "Code/Core/Timer.h"
#include "Code/Core/World.h"
#include "Code/Core/fileMgr.h"
#include "Code/FrontEnd/TouchInterface.h"
#include "Code/Maths/Quaternion.h"
#include "Code/Peds/PedIntelligence.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Renderer/Streaming.h"
#include "Code/Renderer/Weather.h"
#include "Code/Task/TaskCar.h"
#include "Code/Vehicles/Heli.h"
#include "Code/Vehicles/Planes.h"
#include "Code/Vehicles/Vehicle.h"
#include "Code/Weapons/WeaponInfo.h"
#include "Code/skeleton/skeleton.h"

#include "pools/SampWorldPools.h"
#include "reallife/OmpCefHandshake.h"
#include "reallife/RealLifeProtocols.h"
#include "reallife/SampVoiceClient.h"
#include "ui/SampOverlay.h"

namespace samp {

namespace {

constexpr uint32_t kNetGameVersion = 4057;  // SA-MP 0.3.7
constexpr const char *kClientVersion = "0.3.7";
constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;

struct ClientConfig {
    char host[128] = "127.0.0.1";
    int port = 7777;
    char name[32] = "RealLife_Player";
    char password[64] = "";
    bool online = true;
};

#pragma pack(push, 1)
struct PlayerSpawnInfo {
    uint8_t byteTeam = 255;
    int32_t iSkin = 0;
    uint8_t unk = 0;
    float vecPos[3] = {0.0f, 0.0f, 5.0f};
    float fRotation = 0.0f;
    int32_t iSpawnWeapons[3] = {0, 0, 0};
    int32_t iSpawnWeaponsAmmo[3] = {0, 0, 0};
};

struct OnFootSyncData {
    uint16_t lrAnalog;
    uint16_t udAnalog;
    uint16_t wKeys;
    float vecPos[3];
    float quat[4];  // w, x, y, z
    uint8_t byteHealth;
    uint8_t byteArmour;
    uint8_t byteCurrentWeapon;
    uint8_t byteSpecialAction;
    float vecMoveSpeed[3];
    float vecSurfOffsets[3];
    uint16_t wSurfInfo;
    uint32_t dwAnimation;
};

struct SampAimSyncData {
    uint8_t byteCamMode;
    float vecAimf1[3];
    float vecAimPos[3];
    float fAimZ;
    uint8_t byteCamExtZoom : 6;
    uint8_t byteWeaponState : 2;
    uint8_t bAspectRatio;
};

struct SampBulletSyncData {
    uint8_t byteHitType;
    uint16_t wHitID;
    float vecOrigin[3];
    float vecHitPos[3];
    float vecOffsets[3];
    uint8_t byteWeaponID;
};
#pragma pack(pop)
static_assert(sizeof(OnFootSyncData) == 68, "ONFOOT_SYNC_DATA must be 68 bytes");
static_assert(sizeof(SampAimSyncData) == 31, "SampAimSyncData must be 31 bytes");
static_assert(sizeof(SampBulletSyncData) == 40, "SampBulletSyncData must be 40 bytes");

ClientConfig g_cfg;
RakClientInterface *g_rakClient = nullptr;
bool g_connected = false;
bool g_inited = false;
bool g_hasSpawnInfo = false;
bool g_spawned = false;
int32_t g_spawnsAvailable = 0;
uint16_t g_localPlayerId = 0xFFFF;
char g_hostName[128] = {};
int32_t g_localScore = 0;
uint32_t g_localPing = 0;
uint32_t g_lastScoreReqFrame = 0;
uint32_t g_frameCount = 0;
uint32_t g_syncCounter = 0;
uint16_t g_lastVehicleId = 0xFFFF;
bool g_wasDead = false;
uint32_t g_deathFrame = 0;
bool g_serverControllable = true;
bool g_cefControlsLocked = false;
uint8_t g_lastWeaponId = 0;
uint32_t g_lastWeaponAmmo = 0;
PlayerSpawnInfo g_spawnInfo;
CVector g_camPos(0.0f, 0.0f, 0.0f);

static void trimInPlace(char *s) {
    if (!s) return;
    char *start = s;
    while (*start && isspace((unsigned char)*start)) start++;
    if (start != s) memmove(s, start, strlen(start) + 1);
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
}

static void LoadSettingsIni() {
    CFileMgr::SetDir("SAMP");
    u_native fd = CFileMgr::OpenFile("settings.ini", "r");
    CFileMgr::SetDir("");
    if (fd == 0) {
        SAMP_LOGW("SAMP/settings.ini not found; using defaults (%s:%d as %s)",
                  g_cfg.host, g_cfg.port, g_cfg.name);
        return;
    }

    char buf[4096];
    int32 sz = CFileMgr::GetTotalSize(fd);
    if (sz <= 0) {
        CFileMgr::CloseFile(fd);
        return;
    }
    if (sz > (int32)(sizeof(buf) - 1)) sz = (int32)(sizeof(buf) - 1);
    CFileMgr::ReadBytes(fd, buf, sz);
    CFileMgr::CloseFile(fd);
    buf[sz] = '\0';

    char *saveptr = nullptr;
    for (char *line = strtok_r(buf, "\r\n", &saveptr); line != nullptr;
         line = strtok_r(nullptr, "\r\n", &saveptr)) {
        trimInPlace(line);
        if (line[0] == '\0' || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = line;
        char *val = eq + 1;
        trimInPlace(key);
        trimInPlace(val);

        if (strcasecmp(key, "host") == 0) {
            snprintf(g_cfg.host, sizeof(g_cfg.host), "%s", val);
        } else if (strcasecmp(key, "port") == 0) {
            g_cfg.port = atoi(val);
        } else if (strcasecmp(key, "name") == 0) {
            snprintf(g_cfg.name, sizeof(g_cfg.name), "%s", val);
        } else if (strcasecmp(key, "password") == 0) {
            snprintf(g_cfg.password, sizeof(g_cfg.password), "%s", val);
        } else if (strcasecmp(key, "online") == 0) {
            g_cfg.online = (strcasecmp(val, "true") == 0 || strcmp(val, "1") == 0);
        }
    }

    SAMP_LOGI("Loaded SAMP/settings.ini: host=%s port=%d name=%s online=%d",
              g_cfg.host, g_cfg.port, g_cfg.name, g_cfg.online ? 1 : 0);
}

// --- Direct Engine Helpers (zero hooks!) ---

static CPlayerPed *GetLocalPed() {
    return CWorld::Players[0].pPed;
}

static void ApplyPlayerSkin(int32_t skinId) {
    CPlayerPed *ped = GetLocalPed();
    if (!ped || skinId < 0 || skinId > 311) return;
    if (skinId == 74) skinId = 0;  // invalid GTA:SA ped slot
    if (!CStreaming::HasModelLoaded(skinId)) {
        if (!CStreaming::HasValidStreamEntry(skinId)) {
            SAMP_LOGW("Skin model %d has no valid stream entry, keeping current skin", skinId);
            return;
        }
        CStreaming::RequestModel(skinId, STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(true);
    }
    if (CStreaming::HasModelLoaded(skinId)) {
        ped->SetModelIndex((uint32)skinId);
        SAMP_LOGI("Applied local player skin=%d", skinId);
    } else {
        SAMP_LOGW("Skin model %d failed to stream", skinId);
    }
}

static void ApplyPlayerPos(float x, float y, float z) {
    CPlayerPed *ped = GetLocalPed();
    if (!ped) return;
    CVector pos(x, y, z);
    CStreaming::LoadScene(pos);
    ped->Teleport(pos, false);
}

static void ApplyPlayerHeadingDeg(float deg) {
    CPlayerPed *ped = GetLocalPed();
    if (!ped) return;
    float rad = deg * kDegToRad;
    ped->m_fCurrentHeading = rad;
    ped->m_fDesiredHeading = rad;
    ped->SetHeading(rad);
}

static void GiveLocalWeapon(int weaponId, int ammo) {
    CPlayerPed *ped = GetLocalPed();
    if (!ped || weaponId <= 0 || weaponId > 46) return;
    if (ammo <= 0) ammo = 1;
    CWeaponInfo *wi = CWeaponInfo::GetWeaponInfo((eWeaponType)weaponId, 1);
    if (wi) {
        int m1 = wi->GetModelId();
        int m2 = wi->GetModelId2();
        if (m1 > 0 && !CStreaming::HasModelLoaded(m1) && CStreaming::HasValidStreamEntry(m1)) {
            CStreaming::RequestModel(m1, 2);
            CStreaming::LoadAllRequestedModels(false);
        }
        if (m2 > 0 && !CStreaming::HasModelLoaded(m2) && CStreaming::HasValidStreamEntry(m2)) {
            CStreaming::RequestModel(m2, 2);
            CStreaming::LoadAllRequestedModels(false);
        }
    }
    ped->GiveWeapon((eWeaponType)weaponId, (UInt32)ammo, true);
}

static void UnlockGameControls() {
    static bool s_touchWidgetsReady = false;
    if (!s_touchWidgetsReady) {
        CTouchInterface::CreateAll();
        s_touchWidgetsReady = true;
    }
    CTimer::EndUserPause();
    if (CPad *pad = CPad::GetPad(0)) {
        pad->Clear(false, true);
        pad->ClearKeyBoardHistory();
        pad->ClearMouseHistory();
        pad->bUsingDebugPlayerFreeze = false;
        pad->JustOutOfFrontEnd = true;
        pad->DisablePlayerControls = 0;
    }
}

static void PerformLocalSpawn() {
    CPlayerPed *ped = GetLocalPed();
    if (!ped) {
        SAMP_LOGW("PerformLocalSpawn: CWorld::Players[0].pPed is null");
        return;
    }

    ApplyPlayerSkin(g_spawnInfo.iSkin);
    ApplyPlayerPos(g_spawnInfo.vecPos[0], g_spawnInfo.vecPos[1], g_spawnInfo.vecPos[2] + 0.5f);
    ApplyPlayerHeadingDeg(g_spawnInfo.fRotation);
    ped->m_nHealth = 100.0f;
    ped->m_nArmour = 0.0f;
    ped->ClearWeapons();
    for (int i = 0; i < 3; ++i) {
        if (g_spawnInfo.iSpawnWeapons[i] > 0) {
            GiveLocalWeapon(g_spawnInfo.iSpawnWeapons[i], g_spawnInfo.iSpawnWeaponsAmmo[i]);
        }
    }
    TheCamera.RestoreWithJumpCut();

    g_serverControllable = true;
    g_cefControlsLocked = OmpCefHandshake::HasFocusedBrowser() || SampOverlay::IsInputCaptured();
    if (!g_cefControlsLocked) {
        UnlockGameControls();
    } else if (CPad *pad = CPad::GetPad(0)) {
        pad->Clear(false, true);
        pad->DisablePlayerControls = 1;
    }

    g_wasDead = false;
    g_lastVehicleId = 0xFFFF;
    g_spawned = true;
    if (g_rakClient) {
        RakNet::BitStream bsSpawn;
        g_rakClient->RPC(&RPC_Spawn, &bsSpawn, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                         UNASSIGNED_NETWORK_ID, nullptr);
    }
    SAMP_LOGI("LOCAL PLAYER SPAWNED! skin=%d pos=(%.2f, %.2f, %.2f) rot=%.1f",
              g_spawnInfo.iSkin, g_spawnInfo.vecPos[0], g_spawnInfo.vecPos[1],
              g_spawnInfo.vecPos[2], g_spawnInfo.fRotation);
}

static volatile bool g_pendingPassengerEnter = false;

static void SendEnterVehicleRpc(uint16_t vehicleId, bool isPassenger) {
    if (!g_rakClient || !g_connected) return;
    RakNet::BitStream bs;
    bs.Write(vehicleId);
    bs.Write((uint8_t)(isPassenger ? 1 : 0));
    g_rakClient->RPC(&RPC_EnterVehicle, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
    SAMP_LOGI("Sent RPC_EnterVehicle: vehId=%u passenger=%d", vehicleId, isPassenger ? 1 : 0);
}

static void TryEnterNearestVehicleAsPassenger() {
    CPlayerPed *ped = GetLocalPed();
    if (!ped || ped->m_nPedFlags.bInVehicle) return;
    CPedIntelligence *intel = ped->GetPedIntelligence();
    if (!intel) return;
    if (intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) ||
        intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)) {
        return;
    }

    CVehiclePool &vpool = CPools::GetVehiclePool();

    const CVector &ppos = ped->GetPosition();
    CVehicle *bestVeh = nullptr;
    float bestDistSq = 10.0f * 10.0f;
    int size = vpool.GetSize();
    for (int i = 0; i < size; ++i) {
        CVehicle *v = vpool.GetSlot(i);
        if (!v || !v->GetRwObject()) continue;
        if (v->m_eDoorLockState == 2 || v->m_eDoorLockState == 4) continue;
        const CVector &vpos = v->GetPosition();
        float dx = vpos.x - ppos.x;
        float dy = vpos.y - ppos.y;
        float dz = vpos.z - ppos.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < bestDistSq) {
            bestDistSq = d2;
            bestVeh = v;
        }
    }
    if (!bestVeh) return;

    intel->AddTaskPrimary(new CTaskComplexEnterCarAsPassenger(bestVeh, 0, false), false);
    uint16_t vehId = SampWorldPools::FindVehicleId(bestVeh);
    if (vehId != 0xFFFF && g_rakClient && g_connected) {
        SendEnterVehicleRpc(vehId, true);
    }
    SAMP_LOGI("Key G: entering vehicle id=%u as passenger", vehId);
}

static void SendExitVehicleRpc(uint16_t vehicleId) {
    if (!g_rakClient || !g_connected) return;
    RakNet::BitStream bs;
    bs.Write(vehicleId);
    g_rakClient->RPC(&RPC_ExitVehicle, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
    SAMP_LOGI("Sent RPC_ExitVehicle: vehId=%u", vehicleId);
}

static void SendDeathRpc(uint8_t reason, uint16_t killerId) {
    if (!g_rakClient || !g_connected) return;
    RakNet::BitStream bs;
    bs.Write(reason);
    bs.Write(killerId);
    g_rakClient->RPC(&RPC_Death, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
    SAMP_LOGI("Sent RPC_Death: reason=%u killer=%u", reason, killerId);
}

static uint16_t g_rawHeldKeys = 0;
static uint16_t g_rawLatchedKeys = 0;
static uint8_t  g_pendingExKey = 0; // 1=Y (KEY_YES), 2=N (KEY_NO), 3=H (KEY_CTRL_BACK)

static void PackOnFootKeys(CPed *ped, uint16_t &lr, uint16_t &ud, uint16_t &keys) {
    lr = 0;
    ud = 0;
    keys = 0;
    CPad *pad = CPad::GetPad(0);
    if (!pad || pad->DisablePlayerControls) {
        g_rawLatchedKeys = 0;
        return;
    }

    lr = (uint16_t)pad->GetPedWalkLeftRight();
    ud = (uint16_t)pad->GetPedWalkUpDown();
    if (pad->GetWeapon(ped, true) > 0) keys |= 4;       // KEY_FIRE
    if (pad->GetSprint(0)) keys |= 8;                   // KEY_SPRINT
    if (pad->GetExitVehicle()) keys |= 16;              // KEY_SECONDARY_ATTACK
    if (pad->GetJump()) keys |= 32;                     // KEY_JUMP
    if (pad->GetTarget(false)) keys |= 128;             // KEY_HANDBRAKE / AIM
    if (pad->GetDuck()) keys |= 2;                      // KEY_CROUCH
    if (pad->GetPedWalk()) keys |= 1024;                // KEY_WALK
    keys |= (g_rawHeldKeys | g_rawLatchedKeys);
    g_rawLatchedKeys = 0;
}

static void PackInCarKeys(uint16_t &lr, uint16_t &ud, uint16_t &keys) {
    lr = 0;
    ud = 0;
    keys = 0;
    CPad *pad = CPad::GetPad(0);
    if (!pad || pad->DisablePlayerControls) {
        g_rawLatchedKeys = 0;
        return;
    }

    lr = (uint16_t)pad->GetSteeringLeftRight();
    ud = (uint16_t)pad->GetSteeringUpDown();
    if (pad->GetCarGunFired(false, false)) keys |= 4;   // KEY_FIRE (vehicle attack / nitro)
    if (pad->GetAccelerate() > 0) keys |= 8;            // KEY_SPRINT (accelerate)
    if (pad->GetExitVehicle()) keys |= 16;              // KEY_SECONDARY_ATTACK
    if (pad->GetBrake() > 0) keys |= 32;                // KEY_JUMP (brake/reverse)
    if (pad->GetHandBrake()) keys |= 128;               // KEY_HANDBRAKE
    if (pad->GetHorn(false)) keys |= 2;                 // KEY_CROUCH (horn)
    keys |= (g_rawHeldKeys | g_rawLatchedKeys);
    g_rawLatchedKeys = 0;
}

static uint8_t ConsumeAdditionalKeys() {
    CPad *pad = CPad::GetPad(0);
    if (!pad || pad->DisablePlayerControls) {
        g_pendingExKey = 0;
        return 0;
    }
    uint8_t ex = g_pendingExKey;
    g_pendingExKey = 0;
    if (ex == 0) {
        if (pad->ConversationYesJustDown()) ex = 1;
        else if (pad->ConversationNoJustDown()) ex = 2;
        else if (pad->GroupControlBackJustDown(false)) ex = 3;
    }
    return ex;
}

static void SendInCarSync(CPlayerPed *ped, CVehicle *veh, uint16_t vehId) {
    SampInCarSyncData sync{};
    sync.vehicleId = vehId;
    PackInCarKeys(sync.lrAnalog, sync.udAnalog, sync.keys);

    const CVector &pos = veh->GetPosition();
    sync.pos[0] = pos.x;
    sync.pos[1] = pos.y;
    sync.pos[2] = pos.z;

    CQuaternion q;
    RwMatrix rwMat;
    veh->GetMatrix().CopyToRwMatrix(&rwMat);
    q.Set(rwMat);
    q.Normalise();
    // SA-MP wire quaternion uses conjugate sign convention vs GTA CQuaternion::Set(RwMatrix)
    sync.quat[0] = q.w;
    sync.quat[1] = -q.x;
    sync.quat[2] = -q.y;
    sync.quat[3] = -q.z;

    sync.moveSpeed[0] = veh->m_vecMoveSpeed.x;
    sync.moveSpeed[1] = veh->m_vecMoveSpeed.y;
    sync.moveSpeed[2] = veh->m_vecMoveSpeed.z;
    sync.carHealth = veh->m_nHealth;

    float hp = ped->m_nHealth;
    float ar = ped->m_nArmour;
    if (hp < 0.0f) hp = 0.0f;
    if (hp > 255.0f) hp = 255.0f;
    if (ar < 0.0f) ar = 0.0f;
    if (ar > 255.0f) ar = 255.0f;
    sync.playerHealth = (uint8_t)hp;
    sync.playerArmour = (uint8_t)ar;

    CWeapon *wpn = ped->GetWeapon();
    uint8_t wpnType = wpn ? (uint8_t)wpn->m_eWeaponType : 0;
    uint8_t exKeys = ConsumeAdditionalKeys();
    sync.currentWeapon = (uint8_t)((wpnType & 0x3F) | ((exKeys & 0x03) << 6));
    sync.trailerId = 0xFFFF;

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_VEHICLE_SYNC);
    bs.Write((const char *)&sync, sizeof(SampInCarSyncData));
    g_rakClient->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);

    g_syncCounter++;
    if (g_syncCounter == 1 || (g_syncCounter % 150) == 0) {
        SAMP_LOGI("Sent InCarSync #%u vehId=%u pos=(%.1f, %.1f, %.1f) carHp=%.0f",
                  g_syncCounter, vehId, pos.x, pos.y, pos.z, sync.carHealth);
    }
}

static void SendPassengerSync(CPlayerPed *ped, CVehicle *veh, uint16_t vehId, uint8_t seatId) {
    SampPassengerSyncData sync{};
    sync.vehicleId = vehId;

    CWeapon *wpn = ped->GetWeapon();
    uint8_t wpnType = wpn ? (uint8_t)wpn->m_eWeaponType : 0;
    uint8_t exKeys = ConsumeAdditionalKeys();
    // SA-MP PASSENGER_SYNC_DATA: 16-bit packed (seat:2 | driveBy:2 | weapon:6 | exKey:2)
    uint16_t packed = (uint16_t)((seatId & 0x03) | ((wpnType & 0x3F) << 4) | ((exKeys & 0x03) << 10));
    sync.seatFlags = (uint8_t)(packed & 0xFF);
    sync.currentWeapon = (uint8_t)((packed >> 8) & 0xFF);
    PackOnFootKeys(ped, sync.lrAnalog, sync.udAnalog, sync.keys);

    float hp = ped->m_nHealth;
    float ar = ped->m_nArmour;
    if (hp < 0.0f) hp = 0.0f;
    if (hp > 255.0f) hp = 255.0f;
    if (ar < 0.0f) ar = 0.0f;
    if (ar > 255.0f) ar = 255.0f;
    sync.playerHealth = (uint8_t)hp;
    sync.playerArmour = (uint8_t)ar;

    const CVector &pos = veh->GetPosition();
    sync.pos[0] = pos.x;
    sync.pos[1] = pos.y;
    sync.pos[2] = pos.z;

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_PASSENGER_SYNC);
    bs.Write((const char *)&sync, sizeof(SampPassengerSyncData));
    g_rakClient->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
    g_syncCounter++;
}

static void SendLocalSync() {
    if (!g_rakClient || !g_connected || !g_spawned) return;
    CPlayerPed *ped = GetLocalPed();
    if (!ped) return;

    // Detect vehicle enter / exit transitions
    CVehicle *veh = (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle) ? ped->m_pMyVehicle : nullptr;
    uint16_t curVehId = veh ? SampWorldPools::FindVehicleId(veh) : 0xFFFF;
    if (curVehId != g_lastVehicleId) {
        if (g_lastVehicleId != 0xFFFF) {
            SendExitVehicleRpc(g_lastVehicleId);
        }
        if (curVehId != 0xFFFF && veh) {
            bool isPassenger = (veh->pDriver != (CPed *)ped);
            SendEnterVehicleRpc(curVehId, isPassenger);
        }
        g_lastVehicleId = curVehId;
    }

    if (veh && curVehId != 0xFFFF) {
        if (veh->pDriver == (CPed *)ped) {
            SendInCarSync(ped, veh, curVehId);
        } else {
            uint8_t seat = 1;
            for (int i = 0; i < 8; ++i) {
                if (veh->pPassengers[i] == (CPed *)ped) {
                    seat = (uint8_t)(i + 1);
                    break;
                }
            }
            SendPassengerSync(ped, veh, curVehId, seat);
        }
        return;
    }

    OnFootSyncData sync{};
    PackOnFootKeys(ped, sync.lrAnalog, sync.udAnalog, sync.wKeys);
    const CVector &pos = ped->GetPosition();
    sync.vecPos[0] = pos.x;
    sync.vecPos[1] = pos.y;
    sync.vecPos[2] = pos.z;

    // Heading -> SA-MP wire Z-axis quaternion (w, x, y, z) = (cos(a/2), 0, 0, -sin(a/2))
    float halfAngle = ped->m_fCurrentHeading * 0.5f;
    sync.quat[0] = cosf(halfAngle);
    sync.quat[1] = 0.0f;
    sync.quat[2] = 0.0f;
    sync.quat[3] = -sinf(halfAngle);

    float hp = ped->m_nHealth;
    float ar = ped->m_nArmour;
    if (hp < 0.0f) hp = 0.0f;
    if (hp > 255.0f) hp = 255.0f;
    if (ar < 0.0f) ar = 0.0f;
    if (ar > 255.0f) ar = 255.0f;
    sync.byteHealth = (uint8_t)hp;
    sync.byteArmour = (uint8_t)ar;

    CWeapon *wpn = ped->GetWeapon();
    uint8_t wpnType = wpn ? (uint8_t)wpn->m_eWeaponType : 0;
    uint8_t exKeys = ConsumeAdditionalKeys();
    sync.byteCurrentWeapon = (uint8_t)((wpnType & 0x3F) | ((exKeys & 0x03) << 6));

    sync.vecMoveSpeed[0] = ped->m_vecMoveSpeed.x;
    sync.vecMoveSpeed[1] = ped->m_vecMoveSpeed.y;
    sync.vecMoveSpeed[2] = ped->m_vecMoveSpeed.z;

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_PLAYER_SYNC);
    bs.Write((const char *)&sync, sizeof(OnFootSyncData));
    g_rakClient->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);

    g_syncCounter++;
    if (g_syncCounter == 1 || (g_syncCounter % 150) == 0) {
        SAMP_LOGI("Sent OnFootSync #%u pos=(%.1f, %.1f, %.1f) hp=%u",
                  g_syncCounter, pos.x, pos.y, pos.z, sync.byteHealth);
    }
}

static void SendAimSync() {
    if (!g_rakClient || !g_connected || !g_spawned) return;
    const CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
    SampAimSyncData aim{};
    aim.byteCamMode = (uint8_t)cam.Mode;
    aim.vecAimf1[0] = cam.Front.x;
    aim.vecAimf1[1] = cam.Front.y;
    aim.vecAimf1[2] = cam.Front.z;
    aim.vecAimPos[0] = cam.Source.x;
    aim.vecAimPos[1] = cam.Source.y;
    aim.vecAimPos[2] = cam.Source.z;
    aim.fAimZ = asinf(cam.Front.z < -1.0f ? -1.0f : (cam.Front.z > 1.0f ? 1.0f : cam.Front.z));
    float fov = cam.FOV;
    if (fov < 35.0f) fov = 35.0f;
    if (fov > 70.0f) fov = 70.0f;
    aim.byteCamExtZoom = (uint8_t)((fov - 35.0f) / 35.0f * 63.0f);
    aim.byteWeaponState = 2; // WS_MORE_BULLETS
    aim.bAspectRatio = 0x55;

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_AIM_SYNC);
    bs.Write((const char *)&aim, sizeof(SampAimSyncData));
    g_rakClient->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
}

static void CheckAndSendBulletSync() {
    if (!g_rakClient || !g_connected || !g_spawned) return;
    CPlayerPed *ped = GetLocalPed();
    if (!ped) return;
    CWeapon *wpn = ped->GetWeapon();
    if (!wpn) return;

    uint8_t wid = (uint8_t)wpn->m_eWeaponType;
    uint32_t ammo = (wpn->m_nAmmoTotal > 0) ? (uint32_t)wpn->m_nAmmoTotal : 0;
    bool fired = (wid == g_lastWeaponId && wid >= 22 && wid <= 34 && g_lastWeaponAmmo > 0 && ammo < g_lastWeaponAmmo);
    g_lastWeaponId = wid;
    g_lastWeaponAmmo = ammo;
    if (!fired) return;

    const CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
    CVector origin = cam.Source;
    CVector dir = cam.Front;
    float len = dir.Magnitude();
    if (len < 0.001f) return;
    dir.x /= len; dir.y /= len; dir.z /= len;
    CVector end(origin.x + dir.x * 120.0f, origin.y + dir.y * 120.0f, origin.z + dir.z * 120.0f);

    CColPoint colPt;
    CEntity *hitEnt = nullptr;
    bool hit = CWorld::ProcessLineOfSight(origin, end, colPt, hitEnt, true, true, true, true, false, false, false, false);
    CVector hitPos = hit ? colPt.GetPosition() : end;

    SampBulletSyncData bul{};
    bul.byteHitType = 0; // BULLET_HIT_TYPE_NONE
    bul.wHitID = 0xFFFF;
    bul.vecOrigin[0] = origin.x; bul.vecOrigin[1] = origin.y; bul.vecOrigin[2] = origin.z;
    bul.vecHitPos[0] = hitPos.x; bul.vecHitPos[1] = hitPos.y; bul.vecHitPos[2] = hitPos.z;
    bul.vecOffsets[0] = hitPos.x; bul.vecOffsets[1] = hitPos.y; bul.vecOffsets[2] = hitPos.z;
    bul.byteWeaponID = wid;

    if (hit && hitEnt) {
        if (hitEnt->GetType() == ENTITY_TYPE_PED) {
            uint16_t pid = SampWorldPools::FindPlayerId((CPed *)hitEnt);
            if (pid != 0xFFFF) {
                bul.byteHitType = 1; // BULLET_HIT_TYPE_PLAYER
                bul.wHitID = pid;
                CVector ep = hitEnt->GetPosition();
                bul.vecOffsets[0] = hitPos.x - ep.x;
                bul.vecOffsets[1] = hitPos.y - ep.y;
                bul.vecOffsets[2] = hitPos.z - ep.z;
            }
        } else if (hitEnt->GetType() == ENTITY_TYPE_VEHICLE) {
            uint16_t vid = SampWorldPools::FindVehicleId((CVehicle *)hitEnt);
            if (vid != 0xFFFF) {
                bul.byteHitType = 2; // BULLET_HIT_TYPE_VEHICLE
                bul.wHitID = vid;
                CVector ep = hitEnt->GetPosition();
                bul.vecOffsets[0] = hitPos.x - ep.x;
                bul.vecOffsets[1] = hitPos.y - ep.y;
                bul.vecOffsets[2] = hitPos.z - ep.z;
            }
        }
    }

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_BULLET_SYNC);
    bs.Write((const char *)&bul, sizeof(SampBulletSyncData));
    g_rakClient->Send(&bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);

    RealLifeProtocols::AddBulletTracer(origin.x, origin.y, origin.z, hitPos.x, hitPos.y, hitPos.z, 0xFFDD55FF);
}

static void HandleIncomingBulletSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 3 + sizeof(SampBulletSyncData)) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    uint16_t shooterId = 0;
    SampBulletSyncData bul{};
    bs.Read(pktId);
    bs.Read(shooterId);
    bs.Read((char *)&bul, sizeof(SampBulletSyncData));
    RealLifeProtocols::AddBulletTracer(bul.vecOrigin[0], bul.vecOrigin[1], bul.vecOrigin[2],
                                       bul.vecHitPos[0], bul.vecHitPos[1], bul.vecHitPos[2], 0xFF5533FF);
}

// --- Core SA-MP 0.3.7 RPC Handlers ---

static void RPC_OnClientMessage(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint32_t color = 0;
    uint32_t len = 0;
    bs.Read(color);
    bs.Read(len);
    if (len > 511) len = 511;
    char msg[512];
    if (len > 0) bs.Read(msg, len);
    msg[len] = '\0';
    SAMP_LOGI("[CHAT #%08X] %s", color, msg);
    SampOverlay::AddChatMessage(color, msg);
}

static void RPC_OnInitGame(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);

    bool bZoneNames = false, bUseCJWalk = false, bAllowWeapons = false;
    bool bLimitGlobalChatRadius = false;
    float fGlobalChatRadius = 0.0f;
    bool bStuntBonus = false;
    float fNameTagDrawDistance = 0.0f;
    bool bDisableEnterExits = false, bNameTagLOS = false;
    bool bManualVehicleEngineAndLight = false;
    int32_t iSpawnsAvailable = 0;
    uint16_t playerId = 0;
    bool bShowPlayerTags = false;
    int32_t iShowPlayerMarkers = 0;
    uint8_t byteWorldTime = 12, byteWeather = 0;
    float fGravity = 0.008f;
    bool bLanMode = false;
    int32_t iDeathDropMoney = 0;
    bool bInstagib = false;
    int32_t iNetModeNormalOnfootSendRate = 40;
    int32_t iNetModeNormalIncarSendRate = 40;
    int32_t iNetModeFiringSendRate = 40;
    int32_t iNetModeSendMultiplier = 1;
    int32_t iLagCompMode = 0;
    uint8_t hostLen = 0;
    char hostName[256] = {};

    bs.ReadCompressed(bZoneNames);
    bs.ReadCompressed(bUseCJWalk);
    bs.ReadCompressed(bAllowWeapons);
    bs.ReadCompressed(bLimitGlobalChatRadius);
    bs.Read(fGlobalChatRadius);
    bs.ReadCompressed(bStuntBonus);
    bs.Read(fNameTagDrawDistance);
    bs.ReadCompressed(bDisableEnterExits);
    bs.ReadCompressed(bNameTagLOS);
    bs.ReadCompressed(bManualVehicleEngineAndLight);
    bs.Read(iSpawnsAvailable);
    bs.Read(playerId);
    bs.ReadCompressed(bShowPlayerTags);
    bs.Read(iShowPlayerMarkers);
    bs.Read(byteWorldTime);
    bs.Read(byteWeather);
    bs.Read(fGravity);
    bs.ReadCompressed(bLanMode);
    bs.Read(iDeathDropMoney);
    bs.ReadCompressed(bInstagib);
    bs.Read(iNetModeNormalOnfootSendRate);
    bs.Read(iNetModeNormalIncarSendRate);
    bs.Read(iNetModeFiringSendRate);
    bs.Read(iNetModeSendMultiplier);
    bs.Read(iLagCompMode);
    bs.Read(hostLen);
    if (hostLen > 0) {
        bs.Read(hostName, hostLen);
        hostName[hostLen] = '\0';
    }

    g_localPlayerId = playerId;
    g_inited = true;
    g_spawnsAvailable = iSpawnsAvailable;
    SampHook_SetUseCJWalk(bUseCJWalk);
    strncpy(g_hostName, hostName, sizeof(g_hostName) - 1);
    g_hostName[sizeof(g_hostName) - 1] = '\0';

    CClock::SetGameClock(byteWorldTime, 0, 0);
    CWeather::ForceWeatherNow((Int16)byteWeather);

    SAMP_LOGI("RPC_InitGame: '%s' playerId=%u weather=%u time=%u spawns=%d",
              hostName, playerId, byteWeather, byteWorldTime, iSpawnsAvailable);

    if (g_rakClient) {
        RakNet::BitStream bsReq;
        int32_t classId = 0;
        bsReq.Write(classId);
        g_rakClient->RPC(&RPC_RequestClass, &bsReq, HIGH_PRIORITY, RELIABLE, 0, false,
                         UNASSIGNED_NETWORK_ID, nullptr);
        SAMP_LOGI("Sent RPC_RequestClass(0)");
    }
}

static void RPC_OnRequestClass(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t requestOutcome = 0;
    bs.Read(requestOutcome);
    bs.Read((char *)&g_spawnInfo, sizeof(PlayerSpawnInfo));
    g_hasSpawnInfo = (requestOutcome != 0);
    SAMP_LOGI("RPC_RequestClass reply: outcome=%u skin=%d pos=(%.1f, %.1f, %.1f)",
              requestOutcome, g_spawnInfo.iSkin, g_spawnInfo.vecPos[0],
              g_spawnInfo.vecPos[1], g_spawnInfo.vecPos[2]);

    if (g_hasSpawnInfo && g_rakClient && !g_spawned && g_spawnsAvailable > 0) {
        RakNet::BitStream bsReqSpawn;
        g_rakClient->RPC(&RPC_RequestSpawn, &bsReqSpawn, HIGH_PRIORITY, RELIABLE, 0, false,
                         UNASSIGNED_NETWORK_ID, nullptr);
        SAMP_LOGI("Sent RPC_RequestSpawn()");
    }
}

static void RPC_OnRequestSpawn(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t response = 0;
    bs.Read(response);
    SAMP_LOGI("RPC_RequestSpawn reply: response=%u", response);
    if (response == 1 || response == 2) {
        PerformLocalSpawn();
    }
}

static void RPC_OnSetSpawnInfo(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    bs.Read((char *)&g_spawnInfo, sizeof(PlayerSpawnInfo));
    g_hasSpawnInfo = true;
    SAMP_LOGI("RPC_ScrSetSpawnInfo: skin=%d pos=(%.1f, %.1f, %.1f)",
              g_spawnInfo.iSkin, g_spawnInfo.vecPos[0], g_spawnInfo.vecPos[1], g_spawnInfo.vecPos[2]);
}

static void RPC_OnSpawnPlayer(RPCParameters *) {
    SAMP_LOGI("RPC_ScrSpawnPlayer");
    PerformLocalSpawn();
}

static void RPC_OnTogglePlayerSpectating(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint32_t spectating = 0;
    bs.Read(spectating);
    SAMP_LOGI("RPC_ScrTogglePlayerSpectating: %u", spectating);
    if (!spectating && g_hasSpawnInfo) {
        PerformLocalSpawn();
    }
}

static void RPC_OnSetPlayerPos(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float x = 0, y = 0, z = 0;
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    ApplyPlayerPos(x, y, z);
    SAMP_LOGI("RPC_ScrSetPlayerPos: (%.2f, %.2f, %.2f)", x, y, z);
}

static void RPC_OnSetPlayerFacingAngle(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float angle = 0.0f;
    bs.Read(angle);
    ApplyPlayerHeadingDeg(angle);
}

static void RPC_OnSetPlayerSkin(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    int32_t playerId = -1;
    uint32_t skinId = 0;
    bs.Read(playerId);
    bs.Read(skinId);
    if (playerId == (int32_t)g_localPlayerId) {
        ApplyPlayerSkin((int32_t)skinId);
    } else if (playerId >= 0 && playerId < SampWorldPools::kMaxPlayers) {
        SampWorldPools::SetRemotePlayerSkin((uint16_t)playerId, skinId);
    }
}

static void RPC_OnSetPlayerHealth(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float hp = 100.0f;
    bs.Read(hp);
    if (CPlayerPed *ped = GetLocalPed()) ped->m_nHealth = hp;
}

static void RPC_OnSetPlayerArmour(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float ar = 0.0f;
    bs.Read(ar);
    if (CPlayerPed *ped = GetLocalPed()) ped->m_nArmour = ar;
}

static void RPC_OnSetCameraPos(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float x = 0, y = 0, z = 0;
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    g_camPos = CVector(x, y, z);
    TheCamera.SetCamPositionForFixedMode(g_camPos, CVector(0.0f, 0.0f, 0.0f));
}

static void RPC_OnSetCameraLookAt(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float x = 0, y = 0, z = 0;
    uint8_t cutType = 2;
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    bs.Read(cutType);
    TheCamera.TakeControlNoEntity(CVector(x, y, z), (Int16)cutType, 1);
}

static void RPC_OnSetCameraBehindPlayer(RPCParameters *) {
    TheCamera.RestoreWithJumpCut();
}

static void RPC_OnInterpolateCamera(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    bool bSetPos = true;
    float fx = 0, fy = 0, fz = 0, tx = 0, ty = 0, tz = 0;
    int32_t timeMs = 0;
    uint8_t cutType = 2;
    bs.Read(bSetPos);
    bs.Read(fx); bs.Read(fy); bs.Read(fz);
    bs.Read(tx); bs.Read(ty); bs.Read(tz);
    bs.Read(timeMs);
    bs.Read(cutType);
    if (bSetPos) {
        g_camPos = CVector(tx, ty, tz);
        TheCamera.SetCamPositionForFixedMode(g_camPos, CVector(0.0f, 0.0f, 0.0f));
    } else {
        TheCamera.TakeControlNoEntity(CVector(tx, ty, tz), (Int16)cutType, 1);
    }
}

static void RPC_OnTogglePlayerControllable(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t controllable = 1;
    bs.Read(controllable);
    g_serverControllable = (controllable != 0);
    if (CPad *pad = CPad::GetPad(0)) {
        if (g_serverControllable && !g_cefControlsLocked) {
            UnlockGameControls();
        } else {
            pad->DisablePlayerControls = 0x20; // PLAYERCONTROL_SCRIPT
        }
        SAMP_LOGI("RPC_ScrTogglePlayerControllable: %u -> DisablePlayerControls=0x%X cefLocked=%d",
                  controllable, (unsigned)pad->DisablePlayerControls, g_cefControlsLocked ? 1 : 0);
    }
}

static void RPC_OnSetWeather(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t weather = 0;
    bs.Read(weather);
    CWeather::ForceWeatherNow((Int16)weather);
}

static void RPC_OnSetWorldTime(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t hour = 12;
    bs.Read(hour);
    CClock::SetGameClock(hour, 0, 0);
}

static void RPC_OnSetPlayerTime(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t hour = 12, minute = 0;
    bs.Read(hour);
    bs.Read(minute);
    CClock::SetGameClock(hour, minute, 0);
}

static void RPC_OnShowDialog(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    int16_t dialogId = -1;
    uint8_t style = 0, len = 0;
    char title[128] = {};
    char button1[64] = {};
    char button2[64] = {};
    char info[4096] = {};

    bs.Read(dialogId);
    bs.Read(style);

    bs.Read(len);
    if (len > 0) {
        uint8_t readLen = len < sizeof(title) - 1 ? len : (uint8_t)(sizeof(title) - 1);
        bs.Read(title, readLen);
        if (len > readLen) bs.IgnoreBits((int)(len - readLen) * 8);
        title[readLen] = '\0';
    }

    bs.Read(len);
    if (len > 0) {
        uint8_t readLen = len < sizeof(button1) - 1 ? len : (uint8_t)(sizeof(button1) - 1);
        bs.Read(button1, readLen);
        if (len > readLen) bs.IgnoreBits((int)(len - readLen) * 8);
        button1[readLen] = '\0';
    }

    bs.Read(len);
    if (len > 0) {
        uint8_t readLen = len < sizeof(button2) - 1 ? len : (uint8_t)(sizeof(button2) - 1);
        bs.Read(button2, readLen);
        if (len > readLen) bs.IgnoreBits((int)(len - readLen) * 8);
        button2[readLen] = '\0';
    }

    StringCompressor::Instance()->DecodeString(info, sizeof(info), &bs);
    SAMP_LOGI("RPC_DialogBox: id=%d style=%u title='%s' btn1='%s' btn2='%s'",
              dialogId, style, title, button1, button2);
    SampOverlay::ShowDialog(dialogId, style, title, button1, button2, info);
}

static void SendDialogResponse(int16_t dialogId, uint8_t response, int16_t listItem, const char *inputText) {
    if (!g_rakClient) return;
    const char *txt = inputText ? inputText : "";
    uint8_t txtLen = (uint8_t)strlen(txt);
    if (txtLen > 128) txtLen = 128;

    RakNet::BitStream bs;
    bs.Write(dialogId);
    bs.Write(response);
    bs.Write(listItem);
    bs.Write(txtLen);
    if (txtLen > 0) bs.Write(txt, txtLen);
    g_rakClient->RPC(&RPC_DialogResponse, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
    SAMP_LOGI("Sent RPC_DialogResponse: id=%d resp=%u item=%d input='%s'", dialogId, response, listItem, txt);
}

static void SendChatOrCommand(const char *text) {
    if (!g_rakClient || !text || text[0] == '\0') return;
    if (text[0] == '/') {
        uint32_t len = (uint32_t)strlen(text);
        RakNet::BitStream bs;
        bs.Write(len);
        bs.Write(text, len);
        g_rakClient->RPC(&RPC_ServerCommand, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
        SAMP_LOGI("Sent RPC_ServerCommand: %s", text);
    } else {
        uint8_t len = (uint8_t)strlen(text);
        RakNet::BitStream bs;
        bs.Write(len);
        bs.Write(text, len);
        g_rakClient->RPC(&RPC_Chat, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
        SAMP_LOGI("Sent RPC_Chat: %s", text);
    }
}

// --- World Pool RPC Handlers (Remote Players, Vehicles, Objects) ---

static void RPC_OnChat(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0;
    uint8_t len = 0;
    char msg[256] = {};
    bs.Read(playerId);
    bs.Read(len);
    if (len > 0) bs.Read(msg, len);
    msg[len] = '\0';

    char formatted[300];
    const char *name = SampWorldPools::GetPlayerName(playerId);
    snprintf(formatted, sizeof(formatted), "%s (%u): %s",
             (name && name[0]) ? name : "Player", playerId, msg);
    SampOverlay::AddChatMessage(0xFFFFFFFF, formatted);
}

static void RPC_OnServerJoin(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0;
    uint32_t color = 0xFFFFFFFF;
    uint8_t isNpc = 0, nameLen = 0;
    char name[64] = {};
    bs.Read(playerId);
    bs.Read(color);
    bs.Read(isNpc);
    bs.Read(nameLen);
    if (nameLen > 63) nameLen = 63;
    if (nameLen > 0) bs.Read(name, nameLen);
    name[nameLen] = '\0';
    SampWorldPools::OnServerJoin(playerId, color, isNpc != 0, name);
}

static void RPC_OnServerQuit(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0;
    uint8_t reason = 0;
    bs.Read(playerId);
    bs.Read(reason);
    SampWorldPools::OnServerQuit(playerId);
}

static void RPC_OnWorldPlayerAdd(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0;
    uint8_t team = 255;
    uint32_t skin = 0;
    float x = 0, y = 0, z = 0, rotZ = 0;
    uint32_t color = 0xFFFFFFFF;
    bs.Read(playerId);
    bs.Read(team);
    bs.Read(skin);
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    bs.Read(rotZ);
    bs.Read(color);
    if (playerId != g_localPlayerId) {
        SampWorldPools::AddRemotePlayer(playerId, team, skin, x, y, z, rotZ, color);
    }
}

static void RPC_OnWorldPlayerRemove(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0;
    bs.Read(playerId);
    SampWorldPools::RemoveRemotePlayer(playerId);
}

#pragma pack(push, 1)
struct NewVehicleWire {
    uint16_t vehicleId;
    int32_t modelId;
    float pos[3];
    float rotZ;
    uint8_t color1;
    uint8_t color2;
    float health;
    uint8_t interior;
    uint32_t doorDamage;
    uint32_t panelDamage;
    uint8_t lightDamage;
    uint8_t tireDamage;
    uint8_t addSiren;
    uint8_t modSlots[14];
    uint8_t paintJob;
    int32_t bodyColor1;
    int32_t bodyColor2;
};
#pragma pack(pop)

static void RPC_OnWorldVehicleAdd(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    NewVehicleWire nv{};
    bs.Read((char *)&nv, sizeof(NewVehicleWire));
    int c1 = (nv.bodyColor1 >= 0 && nv.bodyColor1 <= 255) ? nv.bodyColor1 : (int)nv.color1;
    int c2 = (nv.bodyColor2 >= 0 && nv.bodyColor2 <= 255) ? nv.bodyColor2 : (int)nv.color2;
    SampWorldPools::AddVehicle(nv.vehicleId, nv.modelId, nv.pos[0], nv.pos[1], nv.pos[2],
                               nv.rotZ, c1, c2, nv.health, nv.interior);
}

static void RPC_OnWorldVehicleRemove(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t vehId = 0;
    bs.Read(vehId);
    SampWorldPools::RemoveVehicle(vehId);
}

static void RPC_OnSetVehiclePos(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t vehId = 0;
    float x = 0, y = 0, z = 0;
    bs.Read(vehId);
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    SampWorldPools::SetVehiclePos(vehId, x, y, z);
}

static void RPC_OnSetVehicleZAngle(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t vehId = 0;
    float angle = 0;
    bs.Read(vehId);
    bs.Read(angle);
    SampWorldPools::SetVehicleZAngle(vehId, angle);
}

static void RPC_OnSetVehicleHealth(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t vehId = 0;
    float hp = 1000.0f;
    bs.Read(vehId);
    bs.Read(hp);
    SampWorldPools::SetVehicleHealth(vehId, hp);
}

static void RPC_OnCreateObject(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t objId = 0;
    uint32_t modelId = 0;
    float x = 0, y = 0, z = 0, rx = 0, ry = 0, rz = 0;
    bs.Read(objId);
    bs.Read(modelId);
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    bs.Read(rx);
    bs.Read(ry);
    bs.Read(rz);
    SampWorldPools::CreateObject(objId, (int)modelId, x, y, z, rx, ry, rz);
}

static void RPC_OnDestroyObject(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t objId = 0;
    bs.Read(objId);
    SampWorldPools::DestroyObject(objId);
}

static void RPC_OnSetObjectPos(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t objId = 0;
    float x = 0, y = 0, z = 0;
    bs.Read(objId);
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    SampWorldPools::SetObjectPos(objId, x, y, z);
}

static void RPC_OnSetObjectRot(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t objId = 0;
    float rx = 0, ry = 0, rz = 0;
    bs.Read(objId);
    bs.Read(rx);
    bs.Read(ry);
    bs.Read(rz);
    SampWorldPools::SetObjectRot(objId, rx, ry, rz);
}

static void RPC_OnGivePlayerWeapon(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    int32_t weaponId = 0, ammo = 0;
    bs.Read(weaponId);
    bs.Read(ammo);
    GiveLocalWeapon(weaponId, ammo);
    SAMP_LOGI("RPC_ScrGivePlayerWeapon: id=%d ammo=%d", weaponId, ammo);
}

static void RPC_OnResetPlayerWeapons(RPCParameters *) {
    if (CPlayerPed *ped = GetLocalPed()) {
        ped->ClearWeapons();
    }
}

static void RPC_OnSetArmedWeapon(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    int32_t weaponId = 0;
    bs.Read(weaponId);
    if (CPlayerPed *ped = GetLocalPed()) {
        if (weaponId >= 0 && weaponId <= 46) {
            ped->SetCurrentWeapon((eWeaponType)weaponId);
        }
    }
}

static void RPC_OnRemovePlayerFromVehicle(RPCParameters *) {
    if (CPlayerPed *ped = GetLocalPed()) {
        SampWorldPools::RemovePedFromVehicle(ped);
    }
}

static void RPC_OnPutPlayerInVehicle(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t vehId = 0;
    uint8_t seatId = 0;
    bs.Read(vehId);
    bs.Read(seatId);
    if (CPlayerPed *ped = GetLocalPed()) {
        SampWorldPools::PutPedInVehicle(ped, vehId, seatId);
        SAMP_LOGI("RPC_ScrPutPlayerInVehicle: vehId=%u seat=%u", vehId, seatId);
    }
}

static void RPC_OnWorldPlayerDeath(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0;
    bs.Read(playerId);
    SampWorldPools::OnRemotePlayerDeath(playerId);
}

static void RPC_OnSetPlayerColor(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0;
    uint32_t color = 0xFFFFFFFF;
    bs.Read(playerId);
    bs.Read(color);
    SampWorldPools::SetRemotePlayerColor(playerId, color);
}

static void RPC_OnSetInterior(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t interior = 0;
    bs.Read(interior);
    CGame::currArea = (eVisibleArea)interior;
    if (CPlayerPed *ped = GetLocalPed()) {
        ped->SetAreaCode(interior);
    }
}

static void RPC_OnSetPlayerVelocity(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float vx = 0, vy = 0, vz = 0;
    bs.Read(vx);
    bs.Read(vy);
    bs.Read(vz);
    if (CPlayerPed *ped = GetLocalPed()) {
        ped->m_vecMoveSpeed = CVector(vx, vy, vz);
    }
}

static void RPC_OnSetVehicleVelocity(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t turn = 0;
    float vx = 0, vy = 0, vz = 0;
    bs.Read(turn);
    bs.Read(vx);
    bs.Read(vy);
    bs.Read(vz);
    CPlayerPed *ped = GetLocalPed();
    if (ped && ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle) {
        if (turn) ped->m_pMyVehicle->m_vecTurnSpeed = CVector(vx, vy, vz);
        else ped->m_pMyVehicle->m_vecMoveSpeed = CVector(vx, vy, vz);
    }
}

static void RPC_OnUpdateScoresPingsIPs(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    while (bs.GetNumberOfUnreadBits() >= 80) {
        uint16_t pid = 0;
        int32_t score = 0;
        uint32_t ping = 0;
        bs.Read(pid);
        bs.Read(score);
        bs.Read(ping);
        if (pid == g_localPlayerId) {
            g_localScore = score;
            g_localPing = ping;
        } else {
            SampWorldPools::UpdatePlayerScorePing(pid, score, ping);
        }
    }
}

static void RPC_OnDeathMessage(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t killerId = 0xFFFF;
    uint16_t victimId = 0xFFFF;
    uint8_t reason = 0;
    bs.Read(killerId);
    bs.Read(victimId);
    bs.Read(reason);

    const char *killerName = "";
    uint32_t killerColor = 0xFFFFFFFF;
    if (killerId != 0xFFFF) {
        if (killerId == g_localPlayerId) {
            killerName = g_cfg.name;
            killerColor = 0x66EEAAFF;
        } else {
            killerName = SampWorldPools::GetPlayerName(killerId);
            killerColor = SampWorldPools::GetPlayerColor(killerId);
        }
    }

    const char *victimName = "";
    uint32_t victimColor = 0xFFFFFFFF;
    if (victimId != 0xFFFF) {
        if (victimId == g_localPlayerId) {
            victimName = g_cfg.name;
            victimColor = 0x66EEAAFF;
        } else {
            victimName = SampWorldPools::GetPlayerName(victimId);
            victimColor = SampWorldPools::GetPlayerColor(victimId);
        }
    }

    SampOverlay::AddKillFeedEntry(killerName, killerColor, victimName, victimColor, reason);
}

static void RPC_OnCreate3DTextLabel(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t id = 0;
    uint32_t color = 0xFFFFFFFF;
    float x = 0, y = 0, z = 0, drawDist = 50.0f;
    uint8_t testLOS = 0;
    uint16_t attachPlayer = 0xFFFF, attachVeh = 0xFFFF;
    char text[256] = {};

    bs.Read(id);
    bs.Read(color);
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    bs.Read(drawDist);
    bs.Read(testLOS);
    bs.Read(attachPlayer);
    bs.Read(attachVeh);
    StringCompressor::Instance()->DecodeString(text, sizeof(text), &bs);

    SampWorldPools::CreateTextLabel3D(id, color, x, y, z, drawDist,
                                      attachPlayer, attachVeh, text);
}

static void RPC_OnUpdate3DTextLabel(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t id = 0;
    bs.Read(id);
    SampWorldPools::DeleteTextLabel3D(id);
}

#pragma pack(push, 1)
struct WireTextDrawTransmit {
    uint8_t byteFlags;
    float fLetterWidth;
    float fLetterHeight;
    uint32_t dwLetterColor;
    float fLineWidth;
    float fLineHeight;
    uint32_t dwBoxColor;
    uint8_t byteShadow;
    uint8_t byteOutline;
    uint32_t dwBackgroundColor;
    uint8_t byteStyle;
    uint8_t byteSelectable;
    float fX;
    float fY;
    uint16_t wModelID;
    float fRotX;
    float fRotY;
    float fRotZ;
    float fZoom;
    uint16_t wColor1;
    uint16_t wColor2;
};

struct WirePickup {
    int32_t model;
    int32_t type;
    float x;
    float y;
    float z;
};
#pragma pack(pop)

static void RPC_OnShowTextDraw(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t id = 0;
    WireTextDrawTransmit tx{};
    uint16_t textLen = 0;
    bs.Read(id);
    bs.Read((char *)&tx, sizeof(tx));
    bs.Read(textLen);

    char text[512] = {};
    if (textLen > 0) {
        uint16_t readLen = textLen < (sizeof(text) - 1) ? textLen : (uint16_t)(sizeof(text) - 1);
        bs.Read(text, readLen);
        text[readLen] = '\0';
    }

    SampTextDrawEntry td{};
    td.id = id;
    td.active = true;
    td.useBox = (tx.byteFlags & 1) != 0;
    if (tx.byteFlags & 8) td.align = 1;       // center
    else if (tx.byteFlags & 4) td.align = 2;  // right
    else td.align = 0;                        // left
    td.selectable = tx.byteSelectable != 0;
    td.style = tx.byteStyle;
    td.x = tx.fX;
    td.y = tx.fY;
    td.letterW = tx.fLetterWidth;
    td.letterH = tx.fLetterHeight;
    td.lineW = tx.fLineWidth;
    td.lineH = tx.fLineHeight;
    td.letterColor = tx.dwLetterColor;
    td.boxColor = tx.dwBoxColor;
    td.bgColor = tx.dwBackgroundColor;
    strncpy(td.text, text, sizeof(td.text) - 1);
    td.text[sizeof(td.text) - 1] = '\0';
    SampOverlay::ShowTextDraw(td);
}

static void RPC_OnHideTextDraw(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t id = 0;
    bs.Read(id);
    SampOverlay::HideTextDraw(id);
}

static void RPC_OnTextDrawSetString(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t id = 0;
    uint16_t textLen = 0;
    bs.Read(id);
    bs.Read(textLen);
    char text[512] = {};
    if (textLen > 0) {
        uint16_t readLen = textLen < (sizeof(text) - 1) ? textLen : (uint16_t)(sizeof(text) - 1);
        bs.Read(text, readLen);
        text[readLen] = '\0';
    }
    SampOverlay::SetTextDrawString(id, text);
}

static void RPC_OnSelectTextDraw(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    bool enable = false;
    uint32_t hoverColor = 0xFF00AAFF;
    bs.Read(enable);
    bs.Read(hoverColor);
    SampOverlay::SetTextDrawSelectionMode(enable, hoverColor);
}

static void SendClickTextDraw(uint16_t textDrawId) {
    if (!g_rakClient || !g_connected) return;
    RakNet::BitStream bs;
    bs.Write(textDrawId);
    g_rakClient->RPC(&RPC_ClickTextDraw, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
}

static void RPC_OnDisplayGameText(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    int32_t style = 3, timeMs = 3000, len = 0;
    bs.Read(style);
    bs.Read(timeMs);
    bs.Read(len);
    if (len <= 0 || len > 250) return;
    char text[256] = {};
    bs.Read(text, len);
    text[len] = '\0';
    SampOverlay::ShowGameText(style, timeMs, text);
}

static void RPC_OnSetCheckpoint(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float x = 0, y = 0, z = 0, radius = 3.0f;
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    bs.Read(radius);
    SampWorldPools::SetCheckpoint(x, y, z, radius);
}

static void RPC_OnDisableCheckpoint(RPCParameters *) {
    SampWorldPools::DisableCheckpoint();
}

static void RPC_OnSetRaceCheckpoint(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t type = 0;
    float x = 0, y = 0, z = 0, nx = 0, ny = 0, nz = 0, radius = 5.0f;
    bs.Read(type);
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    bs.Read(nx);
    bs.Read(ny);
    bs.Read(nz);
    bs.Read(radius);
    SampWorldPools::SetRaceCheckpoint(type, x, y, z, nx, ny, nz, radius);
}

static void RPC_OnDisableRaceCheckpoint(RPCParameters *) {
    SampWorldPools::DisableRaceCheckpoint();
}

static void RPC_OnPickup(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    int32_t id = -1;
    WirePickup p{};
    bs.Read(id);
    bs.Read((char *)&p, sizeof(p));
    SampWorldPools::CreatePickup(id, p.model, p.type, p.x, p.y, p.z);
}

static void RPC_OnDestroyPickup(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    int32_t id = -1;
    bs.Read(id);
    SampWorldPools::DestroyPickup(id);
}

static void SendPickedUpPickup(int32_t pickupId) {
    if (!g_rakClient || !g_connected) return;
    RakNet::BitStream bs;
    bs.Write(pickupId);
    g_rakClient->RPC(&RPC_PickedUpPickup, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
}

static void RPC_OnApplyPlayerAnimation(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0xFFFF;
    uint8_t libLen = 0, nameLen = 0;
    char lib[64] = {}, name[64] = {};
    float fDelta = 4.0f;
    bool loop = false, lockX = false, lockY = false, freeze = false;
    uint32_t timeMs = 0;

    bs.Read(playerId);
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
    bs.Read(fDelta);
    bs.Read(loop);
    bs.Read(lockX);
    bs.Read(lockY);
    bs.Read(freeze);
    bs.Read(timeMs);

    CPed *ped = (playerId == g_localPlayerId) ? (CPed *)GetLocalPed()
                                              : SampWorldPools::GetRemotePlayerPed(playerId);
    SAMP_LOGI("RPC_ApplyAnim: pid=%u %s:%s delta=%.1f loop=%d lock=(%d,%d) freeze=%d time=%u ped=%p",
              playerId, lib, name, fDelta, loop ? 1 : 0, lockX ? 1 : 0, lockY ? 1 : 0, freeze ? 1 : 0, timeMs, ped);
    if (ped) {
        SampWorldPools::ApplyPlayerAnimation(ped, lib, name, fDelta, loop, lockX, lockY, freeze, timeMs);
    }
}

static void RPC_OnClearPlayerAnimations(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0xFFFF;
    bs.Read(playerId);
    CPed *ped = (playerId == g_localPlayerId) ? (CPed *)GetLocalPed()
                                              : SampWorldPools::GetRemotePlayerPed(playerId);
    if (ped) {
        SampWorldPools::ClearPlayerAnimations(ped);
    }
}

// --- Incoming Sync Packet Decoders (SA-MP 0.3.7 compressed wire format) ---

static uint8_t UnpackHealthNibble(uint8_t nibble) {
    if (nibble == 0xF) return 100;
    if (nibble == 0) return 0;
    return (uint8_t)(nibble * 7);
}

static void HandleIncomingPlayerSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 4) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    uint16_t playerId = 0;
    SampOnFootSyncData sync{};

    bs.Read(pktId);
    bs.Read(playerId);

    bool hasLR = false, hasUD = false;
    bs.Read(hasLR);
    if (hasLR) bs.Read(sync.lrAnalog);
    bs.Read(hasUD);
    if (hasUD) bs.Read(sync.udAnalog);

    bs.Read(sync.keys);
    bs.Read((char *)sync.pos, sizeof(sync.pos));

    float w = 1.0f, x = 0.0f, y = 0.0f, z = 0.0f;
    bs.ReadNormQuat(w, x, y, z);
    sync.quat[0] = w;
    sync.quat[1] = x;
    sync.quat[2] = y;
    sync.quat[3] = z;

    uint8_t hpAr = 0;
    bs.Read(hpAr);
    sync.health = UnpackHealthNibble(hpAr >> 4);
    sync.armour = UnpackHealthNibble(hpAr & 0x0F);

    uint8_t wpnByte = 0;
    bs.Read(wpnByte);
    sync.currentWeapon = wpnByte & 0x3F;
    bs.Read(sync.specialAction);
    bs.ReadVector(sync.moveSpeed[0], sync.moveSpeed[1], sync.moveSpeed[2]);

    bool hasSurf = false;
    bs.Read(hasSurf);
    if (hasSurf) {
        bs.Read(sync.surfInfo);
        bs.Read(sync.surfOffsets[0]);
        bs.Read(sync.surfOffsets[1]);
        bs.Read(sync.surfOffsets[2]);
    } else {
        sync.surfInfo = 0xFFFF;
    }

    bool hasAnim = false;
    bs.Read(hasAnim);
    if (hasAnim) {
        uint32_t dwAnim = 0;
        bs.Read(dwAnim);
        sync.animId = (uint16_t)(dwAnim & 0xFFFF);
        sync.animFlags = (uint16_t)((dwAnim >> 16) & 0xFFFF);
    }

    SampWorldPools::ApplyRemoteOnFootSync(playerId, sync);
}

static void HandleIncomingVehicleSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 8) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    uint16_t playerId = 0;
    SampInCarSyncData sync{};

    bs.Read(pktId);
    bs.Read(playerId);
    bs.Read(sync.vehicleId);
    bs.Read(sync.lrAnalog);
    bs.Read(sync.udAnalog);
    bs.Read(sync.keys);

    float w = 1.0f, x = 0.0f, y = 0.0f, z = 0.0f;
    bs.ReadNormQuat(w, x, y, z);
    sync.quat[0] = w;
    sync.quat[1] = x;
    sync.quat[2] = y;
    sync.quat[3] = z;

    bs.Read((char *)sync.pos, sizeof(sync.pos));
    bs.ReadVector(sync.moveSpeed[0], sync.moveSpeed[1], sync.moveSpeed[2]);

    uint16_t vehHp = 1000;
    bs.Read(vehHp);
    sync.carHealth = (float)vehHp;

    uint8_t hpAr = 0;
    bs.Read(hpAr);
    sync.playerHealth = UnpackHealthNibble(hpAr >> 4);
    sync.playerArmour = UnpackHealthNibble(hpAr & 0x0F);

    uint8_t wpnByte = 0;
    bs.Read(wpnByte);
    sync.currentWeapon = wpnByte & 0x3F;

    bool bCheck = false;
    bs.Read(bCheck);
    if (bCheck) sync.sirenOn = 1;
    bs.Read(bCheck);
    if (bCheck) sync.landingGearState = 1;
    bs.Read(bCheck);
    if (bCheck) bs.Read(sync.trainSpeed);
    bs.Read(bCheck);
    if (bCheck) bs.Read(sync.trailerId);
    else sync.trailerId = 0xFFFF;

    SampWorldPools::ApplyRemoteInCarSync(playerId, sync);
}

static void HandleIncomingPassengerSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 3 + sizeof(SampPassengerSyncData)) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    uint16_t playerId = 0;
    SampPassengerSyncData sync{};
    bs.Read(pktId);
    bs.Read(playerId);
    bs.Read((char *)&sync, sizeof(sync));
    SampWorldPools::ApplyRemotePassengerSync(playerId, sync);
}

static void HandleIncomingUnoccupiedSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 3 + sizeof(SampUnoccupiedSyncData)) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    uint16_t playerId = 0;
    SampUnoccupiedSyncData sync{};
    bs.Read(pktId);
    bs.Read(playerId);
    bs.Read((char *)&sync, sizeof(sync));
    SampWorldPools::ApplyUnoccupiedSync(sync);
}

static void HandleIncomingAimSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 3 + sizeof(SampAimSyncData)) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    uint16_t playerId = 0;
    SampAimSyncData aim{};
    bs.Read(pktId);
    bs.Read(playerId);
    bs.Read((char *)&aim, sizeof(aim));
}

static void HandleIncomingMarkersSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 5) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    int32_t count = 0;
    bs.Read(pktId);
    bs.Read(count);
    if (count <= 0 || count > SampWorldPools::kMaxPlayers) return;
    for (int32_t i = 0; i < count; ++i) {
        uint16_t playerId = 0xFFFF;
        bool active = false;
        if (!bs.Read(playerId) || !bs.ReadCompressed(active)) break;
        int16_t sx = 0, sy = 0, sz = 0;
        if (active) {
            if (!bs.Read(sx) || !bs.Read(sy) || !bs.Read(sz)) break;
        }
        SampWorldPools::SetPlayerMarker(playerId, active, (float)sx, (float)sy, (float)sz);
    }
}

static void SendClientJoin(uint16_t playerId, uint32_t challenge) {
    if (!g_rakClient) return;
    uint32_t version = kNetGameVersion;
    uint8_t mod = 1;
    uint8_t nameLen = (uint8_t)strlen(g_cfg.name);
    uint32_t challengeResp = challenge ^ version;

    const char *authBs = "15121F6F18550C00AC4B4F8A167D0379BB0ACA99043";
    uint8_t authLen = (uint8_t)strlen(authBs);
    uint8_t verLen = (uint8_t)strlen(kClientVersion);

    RakNet::BitStream bs;
    bs.Write(version);
    bs.Write(mod);
    bs.Write(nameLen);
    bs.Write(g_cfg.name, nameLen);
    bs.Write(challengeResp);
    bs.Write(authLen);
    bs.Write(authBs, authLen);
    bs.Write(verLen);
    bs.Write(kClientVersion, verLen);

    // Append SampVoice v3.1 ConnectPacket trailer (0xDeadBeef, v11, micro=1)
    {
        const uint32_t svSig = 0xDeadBeef;
        const uint8_t svVer = 11;
        const uint8_t svMicro = 1;
        bs.Write(svSig);
        bs.Write(svVer);
        bs.Write(svMicro);
    }

    g_rakClient->RPC(&RPC_ClientJoin, &bs, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
    SAMP_LOGI("Sent RPC_ClientJoin: name=%s playerId=%u challenge=0x%08X (SampVoice v11)", g_cfg.name, playerId, challenge);

    // Start Aurora/OMP CEF UDP+KCP+X25519 handshake on gamePort + 2
    OmpCefHandshake::Start(g_cfg.host, (uint16_t)g_cfg.port, (int32_t)playerId);

    // Prepare SampVoice v3.1 client (connects UDP once server sends Packet 222 kCtrlServerInfo)
    SampVoiceClient::OnConnect(g_cfg.host, (uint16_t)g_cfg.port);
}

static void HandleAuthKey(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 2) return;
    char authIn[260] = {};
    char authOut[269] = {};
    uint8_t len = pkt->data[1];
    if (len > 255) len = 255;
    if (pkt->length >= (unsigned int)(2 + len)) {
        memcpy(authIn, pkt->data + 2, len);
        authIn[len] = '\0';
    }

    gen_auth_key(authOut, authIn);
    uint8_t outLen = (uint8_t)strlen(authOut);

    RakNet::BitStream bs;
    uint8_t pktId = ID_AUTH_KEY;
    bs.Write(pktId);
    bs.Write(outLen);
    bs.Write(authOut, outLen);
    g_rakClient->Send(&bs, SYSTEM_PRIORITY, RELIABLE, 0);
    SAMP_LOGI("ID_AUTH_KEY: challenge='%s' -> sent dynamic key (len=%u)", authIn, outLen);
}

static void RegisterCoreRpcs() {
    if (!g_rakClient) return;
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_InitGame, RPC_OnInitGame);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ClientMessage, RPC_OnClientMessage);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_RequestClass, RPC_OnRequestClass);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_RequestSpawn, RPC_OnRequestSpawn);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetSpawnInfo, RPC_OnSetSpawnInfo);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_Spawn, RPC_OnSpawnPlayer);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrTogglePlayerSpectating, RPC_OnTogglePlayerSpectating);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerPos, RPC_OnSetPlayerPos);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerPosFindZ, RPC_OnSetPlayerPos);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerFacingAngle, RPC_OnSetPlayerFacingAngle);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerSkin, RPC_OnSetPlayerSkin);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerHealth, RPC_OnSetPlayerHealth);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerArmour, RPC_OnSetPlayerArmour);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetCameraPos, RPC_OnSetCameraPos);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetCameraLookAt, RPC_OnSetCameraLookAt);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetCameraBehindPlayer, RPC_OnSetCameraBehindPlayer);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrInterpolateCamera, RPC_OnInterpolateCamera);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrTogglePlayerControllable, RPC_OnTogglePlayerControllable);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_Weather, RPC_OnSetWeather);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_WorldTime, RPC_OnSetWorldTime);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_SetTimeEx, RPC_OnSetPlayerTime);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_DialogBox, RPC_OnShowDialog);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_Chat, RPC_OnChat);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ServerJoin, RPC_OnServerJoin);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ServerQuit, RPC_OnServerQuit);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_WorldPlayerAdd, RPC_OnWorldPlayerAdd);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_WorldPlayerRemove, RPC_OnWorldPlayerRemove);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_WorldVehicleAdd, RPC_OnWorldVehicleAdd);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_WorldVehicleRemove, RPC_OnWorldVehicleRemove);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetVehiclePos, RPC_OnSetVehiclePos);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetVehicleZAngle, RPC_OnSetVehicleZAngle);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetVehicleHealth, RPC_OnSetVehicleHealth);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrCreateObject, RPC_OnCreateObject);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrDestroyObject, RPC_OnDestroyObject);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetObjectPos, RPC_OnSetObjectPos);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetObjectRotation, RPC_OnSetObjectRot);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrGivePlayerWeapon, RPC_OnGivePlayerWeapon);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrResetPlayerWeapons, RPC_OnResetPlayerWeapons);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetArmedWeapon, RPC_OnSetArmedWeapon);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrPutPlayerInVehicle, RPC_OnPutPlayerInVehicle);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrRemovePlayerFromVehicle, RPC_OnRemovePlayerFromVehicle);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_WorldPlayerDeath, RPC_OnWorldPlayerDeath);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerColor, RPC_OnSetPlayerColor);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetInterior, RPC_OnSetInterior);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerVelocity, RPC_OnSetPlayerVelocity);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetVehicleVelocity, RPC_OnSetVehicleVelocity);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_UpdateScoresPingsIPs, RPC_OnUpdateScoresPingsIPs);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrDeathMessage, RPC_OnDeathMessage);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrCreate3DTextLabel, RPC_OnCreate3DTextLabel);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrUpdate3DTextLabel, RPC_OnUpdate3DTextLabel);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrShowTextDraw, RPC_OnShowTextDraw);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrHideTextDraw, RPC_OnHideTextDraw);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrTextDrawSetString, RPC_OnTextDrawSetString);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ClickTextDraw, RPC_OnSelectTextDraw);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrDisplayGameText, RPC_OnDisplayGameText);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_SetCheckpoint, RPC_OnSetCheckpoint);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_DisableCheckpoint, RPC_OnDisableCheckpoint);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_SetRaceCheckpoint, RPC_OnSetRaceCheckpoint);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_DisableRaceCheckpoint, RPC_OnDisableRaceCheckpoint);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_Pickup, RPC_OnPickup);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_DestroyPickup, RPC_OnDestroyPickup);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrApplyPlayerAnimation, RPC_OnApplyPlayerAnimation);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrClearPlayerAnimations, RPC_OnClearPlayerAnimations);
    RegisterWorldRpcs(g_rakClient);
}

static void SendSampVoiceControl(uint16_t packetType, const void *data, uint16_t len) {
    if (!g_rakClient || !g_connected) return;
    RakNet::BitStream bs;
    bs.Write((uint8_t)222);
    bs.Write(packetType);
    bs.Write(len);
    if (data && len > 0) {
        bs.Write((const char *)data, len);
    }
    g_rakClient->Send(&bs, HIGH_PRIORITY, RELIABLE, 0);
}

static void OnGameInitOnce() {
    SAMP_LOGI("SampClient::OnGameInitOnce");
    LoadSettingsIni();
    SampOverlay::SetCallbacks(SendDialogResponse, SendChatOrCommand);
    SampOverlay::SetTextDrawClickCallback(SendClickTextDraw);
    SampWorldPools::SetPickupCallback(SendPickedUpPickup);
    SampVoiceClient::SetSendControlCallback(SendSampVoiceControl);
    SampOverlay::AddChatMessage(0x88CCFFFF, "Hookless SA-MP 0.3.7 Client (Decompiled GTA:SA v2.10)");
}

static void OnGameInitialised() {
    SAMP_LOGI("SampClient::OnGameInitialised: world ready");
    if (!g_cfg.online) {
        SAMP_LOGI("SampClient: online=false in settings.ini, skipping RakNet connect");
        return;
    }

    g_rakClient = RakNetworkFactory::GetRakClientInterface();
    if (!g_rakClient) {
        SAMP_LOGE("RakNetworkFactory::GetRakClientInterface() returned null!");
        return;
    }

    RegisterCoreRpcs();
    if (g_cfg.password[0] != '\0') {
        g_rakClient->SetPassword(g_cfg.password);
    }

    bool ok = g_rakClient->Connect(g_cfg.host, (unsigned short)g_cfg.port, 0, 0, 5);
    SAMP_LOGI("RakClient::Connect(%s:%d) -> %s", g_cfg.host, g_cfg.port, ok ? "OK" : "FAILED");
}

static void OnGameProcess() {
    g_frameCount++;
    if (g_frameCount == 1 || g_frameCount == 60 || (g_frameCount % 600) == 0) {
        SAMP_LOGI("SampClient::OnGameProcess frame=%u connected=%d spawned=%d",
                  g_frameCount, g_connected ? 1 : 0, g_spawned ? 1 : 0);
    }

    if (!g_rakClient) return;

    Packet *pkt = nullptr;
    while ((pkt = g_rakClient->Receive()) != nullptr) {
        uint8_t id = pkt->data[0];
        switch (id) {
            case ID_AUTH_KEY:
                HandleAuthKey(pkt);
                break;

            case ID_CONNECTION_REQUEST_ACCEPTED: {
                g_connected = true;
                RakNet::BitStream bs(pkt->data, pkt->length, false);
                uint8_t pidByte = 0;
                uint32_t ip = 0;
                uint16_t port = 0;
                uint16_t playerId = 0;
                uint32_t challenge = 0;
                bs.Read(pidByte);
                bs.Read(ip);
                bs.Read(port);
                bs.Read(playerId);
                bs.Read(challenge);
                g_localPlayerId = playerId;
                SAMP_LOGI("ID_CONNECTION_REQUEST_ACCEPTED: playerId=%u challenge=0x%08X", playerId, challenge);
                SendClientJoin(playerId, challenge);
                break;
            }

            case ID_CONNECTION_ATTEMPT_FAILED:
                SAMP_LOGW("RakNet: ID_CONNECTION_ATTEMPT_FAILED (%s:%d)", g_cfg.host, g_cfg.port);
                break;
            case ID_NO_FREE_INCOMING_CONNECTIONS:
                SAMP_LOGW("RakNet: Server is full (ID_NO_FREE_INCOMING_CONNECTIONS)");
                break;
            case ID_DISCONNECTION_NOTIFICATION:
                g_connected = false;
                g_spawned = false;
                SAMP_LOGW("RakNet: Disconnected by server");
                break;
            case ID_CONNECTION_LOST:
                g_connected = false;
                g_spawned = false;
                SAMP_LOGW("RakNet: Connection lost");
                break;
            case ID_INVALID_PASSWORD:
                SAMP_LOGW("RakNet: Wrong server password");
                break;
            case ID_CONNECTION_BANNED:
                SAMP_LOGW("RakNet: Banned from server");
                break;

            case ID_PLAYER_SYNC:
                HandleIncomingPlayerSync(pkt);
                break;
            case ID_VEHICLE_SYNC:
                HandleIncomingVehicleSync(pkt);
                break;
            case ID_PASSENGER_SYNC:
                HandleIncomingPassengerSync(pkt);
                break;
            case ID_UNOCCUPIED_SYNC:
                HandleIncomingUnoccupiedSync(pkt);
                break;
            case ID_AIM_SYNC:
                HandleIncomingAimSync(pkt);
                break;
            case ID_MARKERS_SYNC:
                HandleIncomingMarkersSync(pkt);
                break;
            case ID_BULLET_SYNC:
                HandleIncomingBulletSync(pkt);
                break;

            // Real Life Roleplay custom protocols
            case 220:
                RealLifeProtocols::OnCefPacket(pkt->data, pkt->length);
                break;
            case 222:
                RealLifeProtocols::OnVoicePacket(pkt->data, pkt->length);
                break;
            case 252:
                RealLifeProtocols::OnKillFxPacket(pkt->data, pkt->length);
                break;
            case 253:
                RealLifeProtocols::OnZoneDomePacket(pkt->data, pkt->length);
                break;
            case 254:
                RealLifeProtocols::OnPedClothesPacket(pkt->data, pkt->length);
                break;

            default:
                break;
        }
        g_rakClient->DeallocatePacket(pkt);
    }

    if (g_pendingPassengerEnter) {
        g_pendingPassengerEnter = false;
        if (g_spawned && g_serverControllable && !g_cefControlsLocked) {
            TryEnterNearestVehicleAsPassenger();
        }
    }

    // Smoothly interpolate all streamed remote players & vehicles
    SampWorldPools::UpdateAll(1.0f / 60.0f);
    TickWorldRpcs(g_frameCount);
    RealLifeProtocols::Process();

    // Lock GTA player controls whenever an interactive CEF UI or ImGui dialog/chat is focused
    {
        bool wantLock = OmpCefHandshake::HasFocusedBrowser() || SampOverlay::IsInputCaptured();
        if (wantLock != g_cefControlsLocked) {
            g_cefControlsLocked = wantLock;
            if (g_serverControllable && !g_cefControlsLocked) {
                UnlockGameControls();
            } else if (CPad *pad = CPad::GetPad(0)) {
                pad->DisablePlayerControls = 0x20;
            }
        }
    }

    // Project 3D nametags & 3D text labels
    SampNametagEntry nametags[64];
    int ntCount = SampWorldPools::GatherNametags(nametags, 64, 70.0f);
    SampOverlay::SetNametags(nametags, ntCount);

    SampTextLabel3DEntry labels3D[64];
    int lblCount = SampWorldPools::GatherTextLabels3D(labels3D, 64);
    SampOverlay::SetTextLabels3D(labels3D, lblCount);

    // Refresh scoreboard while TAB is open
    if (SampOverlay::IsScoreboardOpen()) {
        if (g_connected && (g_lastScoreReqFrame == 0 || (g_frameCount - g_lastScoreReqFrame) >= 120)) {
            g_lastScoreReqFrame = g_frameCount;
            RakNet::BitStream bsReq;
            g_rakClient->RPC(&RPC_UpdateScoresPingsIPs, &bsReq, LOW_PRIORITY, RELIABLE, 0, false,
                             UNASSIGNED_NETWORK_ID, nullptr);
        }
        SampScoreboardEntry sb[128];
        int sbCount = SampWorldPools::GatherScoreboard(sb, 128, g_localPlayerId, g_cfg.name,
                                                       g_localScore, g_localPing);
        SampOverlay::SetScoreboard(sb, sbCount);
    }

    // Detect local player death and respawn cleanly without singleplayer hospital freeze
    if (g_spawned) {
        if (CPlayerPed *ped = GetLocalPed()) {
            if (!g_wasDead && ped->m_nHealth <= 0.0f) {
                g_wasDead = true;
                g_deathFrame = g_frameCount;
                SendDeathRpc(255, 0xFFFF);
                SampOverlay::AddChatMessage(0xFF6666FF, "* You died — respawning...");
            } else if (g_wasDead && (g_frameCount - g_deathFrame) >= 120) {
                g_wasDead = false;
                if (g_hasSpawnInfo) {
                    PerformLocalSpawn();
                } else if (g_rakClient) {
                    RakNet::BitStream bsReq;
                    g_rakClient->RPC(&RPC_RequestSpawn, &bsReq, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                                     UNASSIGNED_NETWORK_ID, nullptr);
                }
            }
        }
    }

    // Update overlay stats pill
    SampOverlayStats stats{};
    stats.connected = g_connected;
    stats.spawned = g_spawned;
    strncpy(stats.hostName, g_hostName, sizeof(stats.hostName) - 1);
    stats.hostName[sizeof(stats.hostName) - 1] = '\0';
    stats.localPlayerId = g_localPlayerId;
    stats.remotePlayers = SampWorldPools::GetStreamedPlayerCount();
    stats.vehicles = SampWorldPools::GetVehicleCount();
    stats.objects = SampWorldPools::GetObjectCount();
    if (CPlayerPed *ped = GetLocalPed()) {
        CVector p = ped->GetPosition();
        stats.posX = p.x;
        stats.posY = p.y;
        stats.posZ = p.z;
        SampVoiceClient::UpdateListener(p.x, p.y, p.z);
    }
    SampOverlay::UpdateStats(stats);

    // Send On-Foot / In-Car / Passenger sync every 2 frames (~30 Hz at 60 FPS) or immediately on discrete key tap
    if (g_spawned) {
        if ((g_frameCount % 2) == 0 || g_rawLatchedKeys != 0 || g_pendingExKey != 0) {
            SendLocalSync();
        }
        if ((g_frameCount % 6) == 0) {
            SendAimSync();
        }
        CheckAndSendBulletSync();
    }
}

static void OnRenderWorld() {
    SampWorldPools::Render3D();
    RealLifeProtocols::Render3D();
}

static void OnRender2D() {
    OmpCefHandshake::SetGameMenuActive(gMobileMenu.IsActive() || gMobileMenu.DisplayingMap || gMobileMenu.isMapMode);
    SampOverlay::Render(RsGlobal.screenWidth, RsGlobal.screenHeight);
}

static bool OnTouchEvent(int actionType, int pointerId, int x, int y) {
    return SampOverlay::OnTouch(actionType, pointerId, x, y);
}

static void OnGameShutdown() {
    SAMP_LOGI("SampClient::OnGameShutdown: cleaning up world pools & RakNet");
    SampVoiceClient::OnDisconnect();
    OmpCefHandshake::Stop();
    SampOverlay::ClearAllTextDraws();
    ResetWorldRpcs();
    SampWorldPools::ResetAll();
    RealLifeProtocols::ResetAll();
    if (g_rakClient) {
        g_rakClient->Disconnect(0);
        RakNetworkFactory::DestroyRakClientInterface(g_rakClient);
        g_rakClient = nullptr;
    }
    g_connected = false;
    g_spawned = false;
    g_rawHeldKeys = 0;
    g_rawLatchedKeys = 0;
    g_pendingExKey = 0;
}

}  // namespace

void RegisterClientHooks() {
    SampEngineHooks &h = SampGetEngineHooks();
    h.on_game_init_once = OnGameInitOnce;
    h.on_game_initialised = OnGameInitialised;
    h.on_game_process = OnGameProcess;
    h.on_render_world = OnRenderWorld;
    h.on_render_2d = OnRender2D;
    h.on_render_ped = RealLifeProtocols::OnRenderPed;
    h.on_touch_event = OnTouchEvent;
    h.on_game_shutdown = OnGameShutdown;
}

void OnRawKey(int vkCode, bool pressed) {
    uint16_t mask = 0;
    switch (vkCode) {
    case 0x09: mask = 1; break;     // TAB -> KEY_ACTION
    case 'C':
    case 0x14: mask = 2; break;     // C / CapsLock -> KEY_CROUCH / KEY_HORN
    case 0x11: mask = 4; break;     // Ctrl -> KEY_FIRE
    case 'F':
    case 0x0D: mask = 16; break;    // F / Enter -> KEY_SECONDARY_ATTACK
    case 'E':  mask = 64; break;    // E -> KEY_LOOK_RIGHT
    case 'Q':  mask = 256; break;   // Q -> KEY_LOOK_LEFT
    case '2':
    case 0x6B: mask = 512; break;   // 2 / Num+ -> KEY_SUBMISSION
    case 0x12: mask = 1024; break;  // Alt -> KEY_WALK
    case 0x68: mask = 2048; break;  // Num8 -> KEY_ANALOG_UP
    case 0x62: mask = 4096; break;  // Num2 -> KEY_ANALOG_DOWN
    case 0x64: mask = 8192; break;  // Num4 -> KEY_ANALOG_LEFT
    case 0x66: mask = 16384; break; // Num6 -> KEY_ANALOG_RIGHT
    default: break;
    }
    if (mask != 0) {
        if (pressed) {
            g_rawHeldKeys |= mask;
            g_rawLatchedKeys |= mask;
        } else {
            g_rawHeldKeys &= (uint16_t)~mask;
        }
    }
    if (pressed) {
        if (vkCode == 'Y') g_pendingExKey = 1;      // KEY_YES
        else if (vkCode == 'N') g_pendingExKey = 2; // KEY_NO
        else if (vkCode == 'H') g_pendingExKey = 3; // KEY_CTRL_BACK
        else if (vkCode == 'G') g_pendingPassengerEnter = true; // G -> SA-MP Enter Vehicle as Passenger
    }
}

}  // namespace samp

// Automatically register hookless SA-MP client callbacks when libGTASA.so loads.
__attribute__((constructor)) static void SampClientAutoRegister() {
    samp::RegisterClientHooks();
}
